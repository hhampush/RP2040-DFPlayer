/**
 * @file dfplayer.c
 * @brief Library to control a DFPlayer mini (or clone) with Raspberry Pi Pico.
 * @author Turi Scandurra – https://turiscandurra.com/circuits (original)
 * @author Hampus Hessel – hhampush fork: https://github.com/hhampush/RP2040-DFPlayer
 */

#include "dfplayer.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief The current status of the DFPlayer.
 */
uint16_t dfplayer_status;

/**
 * @brief The current volume of the DFPlayer.
 */
uint8_t dfplayer_volume;

/**
 * @brief The current track ID of the DFPlayer.
 */
uint16_t dfplayer_current_track;

/**
 * @brief The number of tracks on the SD card.
 */
uint16_t dfplayer_num_tracks;

/**
 * @brief The current EQ preset.
 */
uint8_t dfplayer_eq;

/**
 * @brief The software version of the module.
 */
uint16_t dfplayer_version;

/**
 * @brief Whether to transmit checksums.
 */
bool dfplayer_checksum_tx = true;

/**
 * @brief The initial command buffer.
 */
uint8_t init_cmd_buf[10] = {
    0x7e, // start byte
    0xff, // version
    0x06, // data length
    0x00, // command
    0x00, // feedback
    0x00, // parameter, high byte
    0x00, // parameter, low byte
    0x00, // checksum, MSB
    0x00, // checksum, LSB
    0xef  // end byte
};

/**
 * @brief Sets whether to transmit checksums.
 *
 * @param flag True to transmit checksums, false to not transmit.
 * @note The many players on the market come with different chips.
 * Some of them require a checksum as part of the control message,
 * some don't.
 */
void dfplayer_set_checksum_tx(bool flag) { dfplayer_checksum_tx = flag; }

/**
 * @brief Calculates the checksum for a given buffer.
 *
 * @param buffer The buffer to calculate the checksum for.
 * @return The calculated checksum.
 */
int16_t calculate_checksum(uint8_t *buffer) {
  int16_t checksum;
  checksum = 0 - (buffer[1] + buffer[2] + buffer[3] + buffer[4] + buffer[5] +
                  buffer[6]);
  return checksum;
}

/**
 * @brief Writes a command to the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to write to.
 * @param cmd The command to write.
 * @param arg The argument for the command.
 */
void dfplayer_write(dfplayer_t *dfplayer, uint8_t cmd, uint16_t arg) {
  if (!dfplayer)
    return;

  uint8_t buffer[10];
  int16_t checksum;
  memcpy(buffer, init_cmd_buf, 10);
  buffer[3] = cmd;
  buffer[5] = (uint8_t)(arg >> 8);
  buffer[6] = (uint8_t)arg;
  checksum = calculate_checksum(buffer);
  buffer[7] = (uint8_t)(checksum >> 8);
  buffer[8] = (uint8_t)checksum;

  if (!dfplayer_checksum_tx) {
    buffer[7] = 0xef; // End byte
  }

#if defined(DEBUG) && DEBUG
  if (dfplayer_checksum_tx) {
    printf("DFPlayer TX cmd=0x%02X arg=%u: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n",
           cmd, arg, buffer[0], buffer[1], buffer[2], buffer[3], buffer[4],
           buffer[5], buffer[6], buffer[7], buffer[8], buffer[9]);
  } else {
    printf("DFPlayer TX cmd=0x%02X arg=%u (no cksum): %02X %02X %02X %02X %02X %02X %02X %02X\n",
           cmd, arg, buffer[0], buffer[1], buffer[2], buffer[3], buffer[4],
           buffer[5], buffer[6], buffer[7]);
  }
#endif

  if (dfplayer_checksum_tx) {
    uart_write_blocking(dfplayer->uart, buffer, 10);
  } else {
    uart_write_blocking(dfplayer->uart, buffer, 8);
  }
}

/**
 * @brief Discards any stale bytes sitting in the UART RX FIFO (e.g. a partial
 * response from a previous query), so they cannot corrupt the next frame.
 */
static void uart_drain_rx(uart_inst_t *uart) {
  while (uart_is_readable(uart)) {
    (void)uart_get_hw(uart)->dr;
  }
}

/**
 * @brief Reads up to len bytes from the UART, giving up after timeout_ms.
 *
 * Unlike uart_read_blocking(), this never hangs forever when the DFPlayer
 * stops responding mid-frame.
 *
 * @return The number of bytes actually read.
 */
static size_t uart_read_timeout(uart_inst_t *uart, uint8_t *dst, size_t len,
                                uint32_t timeout_ms) {
  size_t got = 0;
  const absolute_time_t deadline = make_timeout_time_ms(timeout_ms);
  while (got < len && !time_reached(deadline)) {
    if (uart_is_readable(uart)) {
      dst[got++] = (uint8_t)uart_get_hw(uart)->dr;
    } else {
      tight_loop_contents();
    }
  }
  return got;
}

/**
 * @brief Reads one 10-byte frame from the UART with resync on the 0x7E
 * start byte.
 *
 * @return True if a complete, well-formed frame (start/len/end bytes ok)
 * was received into buf.
 */
static bool uart_read_frame(uart_inst_t *uart, uint8_t *buf,
                            uint32_t timeout_ms) {
  size_t got = 0;
  const absolute_time_t deadline = make_timeout_time_ms(timeout_ms);
  while (!time_reached(deadline)) {
    if (!uart_is_readable(uart)) {
      tight_loop_contents();
      continue;
    }
    const uint8_t b = (uint8_t)uart_get_hw(uart)->dr;
    if (got == 0 && b != init_cmd_buf[0])
      continue; // resync on start byte
    buf[got++] = b;
    if (got < 10)
      continue;
    return buf[2] == init_cmd_buf[2] && buf[9] == init_cmd_buf[9];
  }
  return false;
}

/**
 * @brief Waits for the module's power-on initialization to finish.
 *
 * After power-on/reset the module needs 1.5-3 s to initialize and only
 * then sends the MSG_ONLINE_DEVICES (0x3F) frame; commands sent before
 * that are ignored or answered with a MSG_ERROR (0x40) busy frame
 * (datasheet section 3.3.1).
 *
 * @param dfplayer The DFPlayer instance.
 * @param timeout_ms How long to wait for the 0x3F frame.
 * @param devices If not NULL, filled with the online-devices bitmask (DL of
 * the 0x3F frame) when the frame is received.
 * @return True if the 0x3F frame was received, false on timeout. (A received
 * frame with bitmask 0 is a valid answer, so success and bitmask are
 * reported separately.)
 */
/**
 * @brief Discards any stale bytes sitting in the UART RX FIFO (e.g. a partial
 * response from a previous query), so they cannot corrupt the next frame.
 */
void dfplayer_drain_rx(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  uart_drain_rx(dfplayer->uart);
}

/**
 * @brief Polls for the module's power-on init frame without draining the RX
 * FIFO first, so a caller can poll in short slices (e.g. to animate LEDs
 * while waiting) without risking to discard a partially received 0x3F frame
 * at a slice boundary.
 *
 * @param dfplayer The DFPlayer instance.
 * @param timeout_ms How long to poll for the 0x3F frame.
 * @param devices If not NULL, filled with the online-devices bitmask (DL of
 * the 0x3F frame) when the frame is received.
 * @return True if the 0x3F frame was received, false on timeout.
 */
bool dfplayer_poll_ready(dfplayer_t *dfplayer, uint32_t timeout_ms,
                        uint8_t *devices) {
  if (!dfplayer)
    return false;

  uint8_t buf[10];
  const absolute_time_t deadline = make_timeout_time_ms(timeout_ms);
  while (!time_reached(deadline)) {
    if (!uart_read_frame(dfplayer->uart, buf, 100))
      continue;
    if (buf[3] == MSG_ONLINE_DEVICES) {
      if (devices)
        *devices = buf[6]; // device bitmask
      return true;
    }
    // ignore MSG_ERROR (busy during init) and anything else
  }
  return false;
}

bool dfplayer_wait_ready(dfplayer_t *dfplayer, uint32_t timeout_ms,
                         uint8_t *devices) {
  if (!dfplayer)
    return false;

  dfplayer_drain_rx(dfplayer);
  return dfplayer_poll_ready(dfplayer, timeout_ms, devices);
}

/**
 * @brief Reads one unsolicited message frame from the module.
 *
 * @param dfplayer The DFPlayer instance.
 * @param msg Filled with the received command and parameter on success.
 * @param timeout_ms How long to wait for a frame.
 * @return True if a complete, well-formed frame was received.
 */
bool dfplayer_read_message(dfplayer_t *dfplayer, dfplayer_msg_t *msg,
                           uint32_t timeout_ms) {
  if (!dfplayer || !msg)
    return false;

  uint8_t buf[10];
  if (!uart_read_frame(dfplayer->uart, buf, timeout_ms))
    return false;
  msg->cmd = buf[3];
  msg->param = ((uint16_t)buf[5] << 8) | buf[6];
  return true;
}

/**
 * @brief Waits for a "track finished" message (0x3C/0x3D/0x3E).
 *
 * Note (datasheet 3.3.2): after a track finishes, the track pointer already
 * advanced to the next one, and the module wants ~100 ms before the next
 * play command for continuous playback.
 *
 * @param dfplayer The DFPlayer instance.
 * @param track If not NULL, filled with the finished track number.
 * @param timeout_ms How long to wait.
 * @return True if a track-finished message was received.
 */
bool dfplayer_wait_track_finished(dfplayer_t *dfplayer, uint16_t *track,
                                  uint32_t timeout_ms) {
  if (!dfplayer)
    return false;

  dfplayer_msg_t msg;
  const absolute_time_t deadline = make_timeout_time_ms(timeout_ms);
  while (!time_reached(deadline)) {
    if (!dfplayer_read_message(dfplayer, &msg, 100))
      continue;
    if (msg.cmd == MSG_TRACK_FINISHED_UDISK ||
        msg.cmd == MSG_TRACK_FINISHED_TF ||
        msg.cmd == MSG_TRACK_FINISHED_FLASH) {
      if (track)
        *track = msg.param;
      return true;
    }
  }
  return false;
}

/**
 * @brief Detects whether the connected module expects command frames with
 * or without a checksum, and applies the result via dfplayer_set_checksum_tx().
 *
 * The result is cached, so later calls just re-apply it (useful after the
 * module was power-cycled).
 *
 * @param dfplayer The DFPlayer instance.
 * @param retry_count The number of times to retry each probe query.
 * @return True if a variant was detected (or was already known), false if
 * the module answered neither way.
 */
bool dfplayer_detect_checksum(dfplayer_t *dfplayer, uint16_t retry_count) {
  static bool detected = false;
  static bool checksum_on = true;

  if (!dfplayer)
    return false;
  if (detected) {
    dfplayer_set_checksum_tx(checksum_on);
    return true;
  }

  dfplayer_set_checksum_tx(true);
  if (dfplayer_query(dfplayer, QUERY_NUM_SD_TRACKS, 0x0000, retry_count)) {
    detected = true;
    checksum_on = true;
    return true;
  }
  dfplayer_set_checksum_tx(false);
  if (dfplayer_query(dfplayer, QUERY_NUM_SD_TRACKS, 0x0000, retry_count)) {
    detected = true;
    checksum_on = false;
    return true;
  }
  return false;
}

/**
 * @brief Queries the DFPlayer for information.
 *
 * @param dfplayer The DFPlayer instance to query.
 * @param cmd The command to query.
 * @param param The parameter for the query.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return True if the query was successful, false otherwise.
 */
bool dfplayer_query(dfplayer_t *dfplayer, uint8_t cmd, uint16_t param,
                    uint16_t retry_count) {
  if (!dfplayer)
    return false;

  uint16_t attempts = 0;
  while (attempts <= retry_count) {
    if (attempts > 0) {
      sleep_ms(200);
    }

    uint8_t buffer[10] = {0};
    uart_drain_rx(dfplayer->uart); // drop stale bytes from a previous response
    dfplayer_write(dfplayer, cmd, param);
    sleep_ms(50);
    // Bounded read: a hung DFPlayer must not freeze the caller forever.
    // 10 bytes at 9600 baud take ~10 ms, so 100 ms is generous.
    if (uart_read_timeout(dfplayer->uart, buffer, sizeof(buffer), 100) <
        sizeof(buffer)) {
      attempts++;
      continue; // incomplete response -> retry
    }
    if (buffer[0] != init_cmd_buf[0])
      return false;
    if (buffer[2] != init_cmd_buf[2])
      return false;
    if (buffer[9] != init_cmd_buf[9])
      return false;

    switch (buffer[3]) {
    case QUERY_STATUS:
      // datasheet: para1 (buffer[5]) is the high byte, para2 (buffer[6]) the
      // low byte; MSB = media, LSB = status
      dfplayer_status = ((uint16_t)buffer[5] << 8) | buffer[6];
      if (dfplayer_status != 0) {
        return true;
      }
      break;
    case QUERY_VOLUME:
      dfplayer_volume = buffer[6];
      if (dfplayer_volume != 0) {
        return true;
      }
      break;
    case QUERY_SD_TRACK:
      dfplayer_current_track = (buffer[5] << 8 | buffer[6]);
      if (dfplayer_current_track != 0) {
        return true;
      }
      break;
    case QUERY_NUM_SD_TRACKS:
      dfplayer_num_tracks = (buffer[5] << 8 | buffer[6]);
      if (dfplayer_num_tracks != 0) {
        return true;
      }
      break;
    case QUERY_EQ:
      // EQ 0 (Normal) is a valid answer, so accept any value here
      dfplayer_eq = buffer[6];
      return true;
    case QUERY_VERSION:
      dfplayer_version = (buffer[5] << 8 | buffer[6]);
      return true;
    }

    attempts++;
  }
  return false;
}

/**
 * @brief Gets the current status of the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to get the status for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The current status of the DFPlayer.
 */
uint16_t dfplayer_get_status(dfplayer_t *dfplayer, uint16_t retry_count) {
  if (!dfplayer)
    return 0;

  dfplayer_status = 0;
  dfplayer_query(dfplayer, QUERY_STATUS, 0x0000, retry_count);
  return dfplayer_status;
}

/**
 * @brief Gets the current volume of the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to get the volume for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The current volume of the DFPlayer.
 */
uint8_t dfplayer_get_volume(dfplayer_t *dfplayer, uint16_t retry_count) {
  if (!dfplayer)
    return 0;

  dfplayer_volume = 0;
  dfplayer_query(dfplayer, QUERY_VOLUME, 0x0000, retry_count);
  return dfplayer_volume;
}

/**
 * @brief Gets the current track ID of the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to get the track ID for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The current track ID of the DFPlayer.
 */
uint16_t dfplayer_get_track_id(dfplayer_t *dfplayer, uint16_t retry_count) {
  if (!dfplayer)
    return 0;

  // Per both datasheets 0x4B is "current track of TF card", but many clone
  // chips (e.g. MP3-TF-16P V3.0) answer 0x4C instead - try both.
  dfplayer_current_track = 0;
  if (dfplayer_query(dfplayer, QUERY_SD_TRACK, 0x0000, retry_count))
    return dfplayer_current_track;
  dfplayer_query(dfplayer, QUERY_TF_TRACK, 0x0000, retry_count);
  return dfplayer_current_track;
}

/**
 * @brief Gets the number of tracks on the SD card.
 *
 * @param dfplayer The DFPlayer instance to get the number of tracks for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The number of tracks on the SD card.
 */
uint16_t dfplayer_get_num_tracks(dfplayer_t *dfplayer, uint16_t retry_count) {
  if (!dfplayer)
    return 0;

  dfplayer_num_tracks = 0;
  dfplayer_query(dfplayer, QUERY_NUM_SD_TRACKS, 0x0000, retry_count);
  return dfplayer_num_tracks;
}

/**
 * @brief Gets the current EQ preset.
 *
 * @param dfplayer The DFPlayer instance.
 * @param retry_count The number of times to retry the query.
 * @return The current EQ preset (see dfplayer_eq_t).
 */
uint8_t dfplayer_get_eq(dfplayer_t *dfplayer, uint16_t retry_count) {
  if (!dfplayer)
    return 0;

  dfplayer_eq = 0;
  dfplayer_query(dfplayer, QUERY_EQ, 0x0000, retry_count);
  return dfplayer_eq;
}

/**
 * @brief Gets the software version of the module.
 *
 * @param dfplayer The DFPlayer instance.
 * @param retry_count The number of times to retry the query.
 * @return The software version.
 */
uint16_t dfplayer_get_version(dfplayer_t *dfplayer, uint16_t retry_count) {
  if (!dfplayer)
    return 0;

  dfplayer_version = 0;
  dfplayer_query(dfplayer, QUERY_VERSION, 0x0000, retry_count);
  return dfplayer_version;
}

/**
 * @brief Writes a command and confirms it was applied by querying the player.
 *
 * Sends the command, then sends query_cmd and compares the parsed answer
 * against expected, re-sending the command up to attempts times.
 *
 * @param dfplayer The DFPlayer instance to write to.
 * @param cmd The command to write.
 * @param arg The argument for the command.
 * @param query_cmd The query command used to verify the command was applied.
 * @param expected The expected value of the query answer.
 * @param attempts How many times to send the command before giving up.
 * @return True if the query confirmed the expected value, false otherwise.
 */
bool dfplayer_write_confirmed(dfplayer_t *dfplayer, uint8_t cmd, uint16_t arg,
                              uint8_t query_cmd, uint16_t expected,
                              uint8_t attempts) {
  if (!dfplayer)
    return false;

  switch (query_cmd) {
  case QUERY_STATUS:
  case QUERY_VOLUME:
  case QUERY_SD_TRACK:
  case QUERY_NUM_SD_TRACKS:
  case QUERY_EQ:
  case QUERY_VERSION:
    break;
  default:
    return false; // no parseable answer for this query
  }

  for (uint8_t attempt = 1; attempt <= attempts; attempt++) {
    dfplayer_write(dfplayer, cmd, arg);
    sleep_ms(200);
    if (!dfplayer_query(dfplayer, query_cmd, 0x0000, 2)) {
      continue; // no answer at all -> just retry
    }

    uint16_t actual;
    switch (query_cmd) {
    case QUERY_STATUS:
      actual = dfplayer_status;
      break;
    case QUERY_VOLUME:
      actual = dfplayer_volume;
      break;
    case QUERY_SD_TRACK:
      actual = dfplayer_current_track;
      break;
    case QUERY_NUM_SD_TRACKS:
      actual = dfplayer_num_tracks;
      break;
    case QUERY_EQ:
      actual = dfplayer_eq;
      break;
    default:
      actual = dfplayer_version;
      break;
    }

#if defined(DEBUG) && DEBUG
    printf("cmd=0x%02X arg=%u: DFPlayer reports %u, expected %u (attempt %u)\n",
           cmd, arg, actual, expected, attempt);
#endif
    if (actual == expected) {
      return true;
    }
  }

#if defined(DEBUG) && DEBUG
  printf("WARNING: could not confirm cmd=0x%02X arg=%u, expected %u\n", cmd,
         arg, expected);
#endif
  return false;
}

/**
 * @brief Initializes a DFPlayer instance.
 *
 * @param dfplayer The DFPlayer instance to initialize.
 * @param uart The UART instance to use for communication.
 * @param gpio_tx The GPIO pin to use for transmission.
 * @param gpio_rx The GPIO pin to use for reception.
 */
void dfplayer_init(dfplayer_t *dfplayer, uart_inst_t *uart, uint8_t gpio_tx,
                   uint8_t gpio_rx) {
  if (!dfplayer || !uart)
    return;

  dfplayer->uart = uart;
  dfplayer->max_volume = 30; // Allowed values are 1 to 30
  uart_init(uart, BAUDRATE);
  gpio_set_function(gpio_tx, GPIO_FUNC_UART);
  gpio_set_function(gpio_rx, GPIO_FUNC_UART);
}

/**
 * @brief Plays the next track.
 *
 * @param dfplayer The DFPlayer instance to play the next track on.
 */
void dfplayer_next(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_NEXT, 0);
}

/**
 * @brief Plays the previous track.
 *
 * @param dfplayer The DFPlayer instance to play the previous track on.
 */
void dfplayer_previous(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_PREV, 0);
}

/**
 * @brief Plays a specific track.
 *
 * @param dfplayer The DFPlayer instance to play the track on.
 * @param track The track ID to play.
 */
void dfplayer_play(dfplayer_t *dfplayer, uint16_t track) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_PLAY_TRACK, track);
}

/**
 * @brief Increases the volume.
 *
 * @param dfplayer The DFPlayer instance to increase the volume on.
 */
void dfplayer_increase_volume(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_VOL_INC, 0);
}

/**
 * @brief Decreases the volume.
 *
 * @param dfplayer The DFPlayer instance to decrease the volume on.
 */
void dfplayer_decrease_volume(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_VOL_DEC, 0);
}

/**
 * @brief How many times to re-send the volume command when confirming it.
 */
#define VOLUME_CONFIRM_ATTEMPTS 3

/**
 * @brief Sets the volume.
 *
 * @param dfplayer The DFPlayer instance to set the volume on.
 * @param volume The volume to set.
 * @param confirm If true, query the volume back after setting and re-send the
 * command until the DFPlayer reports the requested volume. Useful right
 * after power-on, when the player boots at its default (max) volume and may
 * not be ready to receive commands yet.
 */
void dfplayer_set_volume(dfplayer_t *dfplayer, uint16_t volume,
                         bool confirm) {
  if (!dfplayer)
    return;
  if (volume > dfplayer->max_volume) {
    volume = dfplayer->max_volume;
  }

  if (!confirm) {
    dfplayer_write(dfplayer, CMD_VOL, volume);
    return;
  }

  // A set-volume frame can get lost (e.g. player still booting after a
  // power-cycle), which would leave it at the default max volume, so confirm
  // via QUERY_VOLUME and re-send until the player reports the requested
  // volume. A failed query parses as 0, which can never match a valid volume,
  // so it just triggers a retry.
  dfplayer_write_confirmed(dfplayer, CMD_VOL, volume, QUERY_VOLUME, volume,
                           VOLUME_CONFIRM_ATTEMPTS);
}

/**
 * @brief Sets the maximum allowed volume.
 *
 * @param dfplayer The DFPlayer instance to set the maximum volume on.
 * @param volume The maximum volume to set.
 */
void dfplayer_set_max_volume(dfplayer_t *dfplayer, uint16_t volume) {
  if (!dfplayer)
    return;
  if (volume > 30) {
    volume = 30;
  }
  dfplayer->max_volume = volume;
  dfplayer_get_volume(dfplayer, 5);
  if (volume < dfplayer_volume) {
    dfplayer_set_volume(dfplayer, volume, true);
  }
}

/**
 * @brief Sets the equalization preset.
 *
 * @param dfplayer The DFPlayer instance to set the equalization preset on.
 * @param eq The equalization preset to set.
 */
void dfplayer_set_eq(dfplayer_t *dfplayer, dfplayer_eq_t eq) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_EQ, eq);
}

/**
 * @brief Sets the playback mode.
 *
 * @param dfplayer The DFPlayer instance to set the playback mode on.
 * @param mode The playback mode to set.
 */
void dfplayer_set_playback_mode(dfplayer_t *dfplayer, dfplayer_mode_t mode) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_PLAYBACK_MODE, mode);
}

/**
 * @brief Specifies the playback device (see DEV_* defines).
 *
 * After this command the module waits ~200 ms to initialize the file
 * information before it accepts a track command (datasheet 3.4.3).
 *
 * @param dfplayer The DFPlayer instance.
 * @param device The device to select, e.g. DEV_TF_CARD.
 */
void dfplayer_select_device(dfplayer_t *dfplayer, uint16_t device) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_SPECIFY_DEVICE, device);
}

/**
 * @brief Plays a file in a folder on the SD card (command 0x0F).
 *
 * Folders are named "01"-"99", files "001.mp3"-"255.mp3" (datasheet 3.4.4).
 *
 * @param dfplayer The DFPlayer instance.
 * @param folder Folder number 1-99.
 * @param file File number 1-255.
 */
void dfplayer_play_folder_file(dfplayer_t *dfplayer, uint8_t folder,
                               uint8_t file) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_PLAY_FOLDER_FILE,
                 ((uint16_t)folder << 8) | file);
}

/**
 * @brief Plays a file in a folder and confirms playback actually started.
 *
 * Sends CMD_PLAY_FOLDER_FILE once, then verifies via the current-track query
 * (0x4C/0x4B) and the status query. The play command is only re-sent when
 * the module positively reports it is NOT playing: re-sending 0x0F while a
 * track is already playing restarts it from the beginning, which is audible
 * as the start of the song repeating. Queries are often ignored while
 * playing, so an unknown (0) answer never triggers a re-send.
 *
 * @param dfplayer The DFPlayer instance.
 * @param folder Folder number 1-99.
 * @param file File number 1-255.
 * @param attempts How many times to check (and re-send if confirmed idle)
 * before giving up.
 * @return True if the module reported the requested track or a playing
 * status, false otherwise.
 */
bool dfplayer_play_folder_file_confirmed(dfplayer_t *dfplayer, uint8_t folder,
                                         uint8_t file, uint8_t attempts) {
  if (!dfplayer)
    return false;

  dfplayer_write(dfplayer, CMD_PLAY_FOLDER_FILE,
                 ((uint16_t)folder << 8) | file);

  for (uint8_t attempt = 1; attempt <= attempts; attempt++) {
    sleep_ms(200);

    // the track query returns the file number within the current folder
    if (dfplayer_get_track_id(dfplayer, 1) == file)
      return true; // module is on the requested file

    const uint16_t status = dfplayer_get_status(dfplayer, 1);
    if (status == 0)
      continue; // unknown: queries are often ignored while playing, and an
                 // unknown answer must never trigger a re-send
    // status per datasheet: MSB = media (0x02 = SD), LSB = state
    // (0x01 = playing); some clones return the two bytes swapped
    if (status == 0x0201 || status == 0x0102)
      return true; // confirmed playing, the track query was just unreliable

    // confirmed not playing (paused/idle): the play frame was lost, and
    // re-sending now cannot restart an already audible song
    if (attempt < attempts) {
      dfplayer_write(dfplayer, CMD_PLAY_FOLDER_FILE,
                     ((uint16_t)folder << 8) | file);
    }
  }
  return false;
}

/**
 * @brief Starts or stops repeat play of the current track (command 0x11).
 *
 * @param dfplayer The DFPlayer instance.
 * @param start True to start repeating, false to stop.
 */
void dfplayer_repeat_play(dfplayer_t *dfplayer, bool start) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_REPEAT_PLAY, start ? 1 : 0);
}

/**
 * @brief Puts the module into standby (low power, command 0x0A).
 *
 * Standby current is ~20 mA (datasheet 2.1); cutting VCC saves more.
 *
 * @param dfplayer The DFPlayer instance.
 */
void dfplayer_standby(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_STANDBY, 0);
}

/**
 * @brief Wakes the module from standby (command 0x0B).
 *
 * @param dfplayer The DFPlayer instance.
 */
void dfplayer_wakeup(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_WAKEUP, 0);
}

/**
 * @brief Resumes playback.
 *
 * @param dfplayer The DFPlayer instance to resume playback on.
 */
void dfplayer_resume(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_RESUME, 0);
}

/**
 * @brief Pauses playback.
 *
 * @param dfplayer The DFPlayer instance to pause playback on.
 */
void dfplayer_pause(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_PAUSE, 0);
}

/**
 * @brief Stops playback.
 *
 * @param dfplayer The DFPlayer instance to stop playback on.
 */
void dfplayer_stop(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_STOP, 0);
}

/**
 * @brief Resets the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to reset.
 */
void dfplayer_reset(dfplayer_t *dfplayer) {
  if (!dfplayer)
    return;
  dfplayer_write(dfplayer, CMD_RESET, 0);
}
