/**
 * @file dfplayer.h
 * @brief Library to control a DFPlayer mini (or clone) with Raspberry Pi Pico.
 * @author Turi Scandurra – https://turiscandurra.com/circuits (original)
 * @author Hampus Hessel – hhampush fork: https://github.com/hhampush/RP2040-DFPlayer
 */

#ifndef INC_DFPLAYER_H_
#define INC_DFPLAYER_H_

#include <pico/stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup dfplayer DFPlayer Library
 * @{
 */

/**
 * @def BAUDRATE
 * @brief The baud rate for the DFPlayer serial communication.
 */
#define BAUDRATE 9600

/**
 * @defgroup commands DFPlayer Commands
 * @{
 */

/**
 * @def CMD_NEXT
 * @brief Command to play the next track.
 */
#define CMD_NEXT 0x01

/**
 * @def CMD_PREV
 * @brief Command to play the previous track.
 */
#define CMD_PREV 0x02

/**
 * @def CMD_PLAY_TRACK
 * @brief Command to play a specific track.
 */
#define CMD_PLAY_TRACK 0x03

/**
 * @def CMD_VOL_INC
 * @brief Command to increase the volume.
 */
#define CMD_VOL_INC 0x04

/**
 * @def CMD_VOL_DEC
 * @brief Command to decrease the volume.
 */
#define CMD_VOL_DEC 0x05

/**
 * @def CMD_VOL
 * @brief Command to set the volume.
 */
#define CMD_VOL 0x06

/**
 * @def CMD_EQ
 * @brief Command to set the equalization preset.
 */
#define CMD_EQ 0x07

/**
 * @def CMD_PLAYBACK_MODE
 * @brief Command to set the playback mode.
 */
#define CMD_PLAYBACK_MODE 0x08

/**
 * @def CMD_SPECIFY_DEVICE
 * @brief Command to specify the playback device (see DEV_* defines).
 */
#define CMD_SPECIFY_DEVICE 0x09

/**
 * @def CMD_STANDBY
 * @brief Command to enter standby (low power loss).
 */
#define CMD_STANDBY 0x0A

/**
 * @def CMD_WAKEUP
 * @brief Command to return to normal working mode from standby.
 */
#define CMD_WAKEUP 0x0B

/**
 * @def CMD_PLAY_FOLDER_FILE
 * @brief Command to play a file in a folder (DH = folder 1-99, DL = file
 * 1-255).
 */
#define CMD_PLAY_FOLDER_FILE 0x0F

/**
 * @def CMD_VOLUME_ADJUST
 * @brief Command to set the volume adjust gain (DH=1 opens adjust,
 * DL = gain 0-31).
 */
#define CMD_VOLUME_ADJUST 0x10

/**
 * @def CMD_REPEAT_PLAY
 * @brief Command to start/stop repeat play of the current track
 * (1 = start, 0 = stop).
 */
#define CMD_REPEAT_PLAY 0x11

/**
 * @def CMD_RESUME
 * @brief Command to resume playback.
 */
#define CMD_RESUME 0x0D

/**
 * @def CMD_PAUSE
 * @brief Command to pause playback.
 */
#define CMD_PAUSE 0x0E

/**
 * @def CMD_STOP
 * @brief Command to stop playback.
 */
#define CMD_STOP 0x16

/**
 * @def CMD_RESET
 * @brief Command to reset the DFPlayer.
 */
#define CMD_RESET 0x0C

/**
 * @def QUERY_STATUS
 * @brief Command to query the player status.
 */
#define QUERY_STATUS 0x42

/**
 * @def QUERY_VOLUME
 * @brief Command to query the current volume.
 */
#define QUERY_VOLUME 0x43

/**
 * @def QUERY_SD_TRACK
 * @brief Command to query the current track ID.
 */
#define QUERY_SD_TRACK 0x4C

/**
 * @def QUERY_NUM_SD_TRACKS
 * @brief Command to query the number of tracks on the SD card.
 */
#define QUERY_NUM_SD_TRACKS 0x47

/**
 * @def QUERY_TF_TRACK
 * @brief Query the current track of the TF card.
 *
 * Per both datasheets (DFR0299, MP3-TF-16P) this is 0x4B; many clone chips
 * answer 0x4C (= QUERY_SD_TRACK) instead. dfplayer_get_track_id() tries
 * both, so either variant works.
 */
#define QUERY_TF_TRACK 0x4B

/**
 * @def QUERY_EQ
 * @brief Command to query the current EQ preset.
 */
#define QUERY_EQ 0x44

/**
 * @def QUERY_VERSION
 * @brief Command to query the software version.
 */
#define QUERY_VERSION 0x46

/**
 * @def QUERY_NUM_UDISK_TRACKS
 * @brief Command to query the number of tracks on the U-disk.
 */
#define QUERY_NUM_UDISK_TRACKS 0x48

/**
 * @def QUERY_NUM_FLASH_TRACKS
 * @brief Command to query the number of tracks on the internal flash.
 */
#define QUERY_NUM_FLASH_TRACKS 0x49

/**
 * @def QUERY_FLASH_TRACK
 * @brief Query the current track of the internal flash (0x4C = U-disk).
 */
#define QUERY_FLASH_TRACK 0x4D

/**
 * @}
 */

/**
 * @defgroup devices Playback devices (argument for CMD_SPECIFY_DEVICE)
 * @{
 */

#define DEV_UDISK 0x0001  /**< USB disk */
#define DEV_TF_CARD 0x0002 /**< TF (microSD) card */
#define DEV_AUX 0x0003     /**< AUX */
#define DEV_SLEEP 0x0004   /**< Sleep */
#define DEV_FLASH 0x0005   /**< NOR flash */

/**
 * @}
 */

/**
 * @defgroup messages Unsolicited messages sent by the module
 * @{
 */

#define MSG_CARD_INSERTED 0x3A         /**< Device pushed in, param = DEV_* */
#define MSG_CARD_REMOVED 0x3B          /**< Device pulled out, param = DEV_* */
#define MSG_TRACK_FINISHED_UDISK 0x3C  /**< U-disk track finished, param = track */
#define MSG_TRACK_FINISHED_TF 0x3D     /**< TF card track finished, param = track */
#define MSG_TRACK_FINISHED_FLASH 0x3E  /**< Flash track finished, param = track */
#define MSG_ONLINE_DEVICES 0x3F        /**< Power-on init done, param = device bitmask */
#define MSG_ERROR 0x40                 /**< Error, see MSG_ERROR_* params */
#define MSG_ACK 0x41                   /**< Command acknowledged (if feedback requested) */

#define MSG_ERROR_BUSY 0x00       /**< Module busy (e.g. during power-on init) */
#define MSG_ERROR_INCOMPLETE 0x01 /**< Frame not fully received */
#define MSG_ERROR_CHECKSUM 0x02   /**< Checksum verification error */

/**
 * @}
 */

/**
 * @defgroup playback_modes Playback Modes
 * @{
 */

/**
 * @enum dfplayer_mode_t
 * @brief Enumerates the playback modes.
 */
typedef enum {
  /**
   * @brief Repeat mode (value 0 per datasheet).
   */
  MODE_REPEAT_ALL = 0x0000,
  /**
   * @brief Folder repeat mode.
   */
  MODE_FOLDER_REPEAT = 0x0001,
  /**
   * @brief Single repeat mode.
   */
  MODE_SINGLE_REPEAT = 0x0002,
  /**
   * @brief Random mode.
   */
  MODE_RANDOM = 0x0003
} dfplayer_mode_t;

/**
 * @}
 */

/**
 * @defgroup equalization_presets Equalization Presets
 * @{
 */

/**
 * @enum dfplayer_eq_t
 * @brief Enumerates the equalization presets.
 */
typedef enum {
  /**
   * @brief Normal equalization preset.
   */
  EQ_NORMAL = 0,
  /**
   * @brief Pop equalization preset.
   */
  EQ_POP = 1,
  /**
   * @brief Rock equalization preset.
   */
  EQ_ROCK = 2,
  /**
   * @brief Jazz equalization preset.
   */
  EQ_JAZZ = 3,
  /**
   * @brief Classic equalization preset.
   */
  EQ_CLASSIC = 4,
  /**
   * @brief Bass equalization preset.
   */
  EQ_BASS = 5
} dfplayer_eq_t;

/**
 * @}
 */

/**
 * @struct dfplayer_t
 * @brief Structure representing a DFPlayer instance.
 */
typedef struct {
  /**
   * @brief UART instance used for communication with the DFPlayer.
   */
  uart_inst_t *uart;
  /**
   * @brief Maximum allowed volume.
   */
  uint8_t max_volume;
} dfplayer_t;

/**
 * @struct dfplayer_msg_t
 * @brief An unsolicited message received from the module (see MSG_* defines).
 */
typedef struct {
  /**
   * @brief Message command, e.g. MSG_ERROR or MSG_TRACK_FINISHED_TF.
   */
  uint8_t cmd;
  /**
   * @brief Message parameter (DH << 8 | DL).
   */
  uint16_t param;
} dfplayer_msg_t;

/**
 * @defgroup functions Functions
 * @{
 */

/**
 * @brief Calculates the checksum for a given buffer.
 *
 * @param buffer The buffer to calculate the checksum for.
 * @return The calculated checksum.
 */
int16_t calculate_checksum(uint8_t *buffer);

/**
 * @brief Enables or disables the transmission of checksums.
 *
 * @param flag True to enable checksum transmission, false to disable.
 */
void dfplayer_set_checksum_tx(bool flag);

/**
 * @brief Detects whether the connected module expects command frames with
 * or without a checksum.
 *
 * The many players on the market come with different chips: some (like
 * MH2024K-24K) require a checksum, some (like MH2024K-16SS) reject it.
 * This probes with a harmless query and keeps whichever gets an answer.
 * The result is cached, so later calls just re-apply it (useful after the
 * module was power-cycled).
 *
 * @param dfplayer The DFPlayer instance.
 * @param retry_count The number of times to retry each probe query.
 * @return True if a variant was detected (or was already known), false if
 * the module answered neither way.
 */
bool dfplayer_detect_checksum(dfplayer_t *dfplayer, uint16_t retry_count);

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
bool dfplayer_wait_ready(dfplayer_t *dfplayer, uint32_t timeout_ms,
                         uint8_t *devices);

/**
 * @brief Discards any stale bytes sitting in the UART RX FIFO.
 *
 * Call once before a sequence of dfplayer_poll_ready() slices if stale bytes
 * may be pending; do NOT call between slices, or a partially received
 * frame would be discarded.
 *
 * @param dfplayer The DFPlayer instance.
 */
void dfplayer_drain_rx(dfplayer_t *dfplayer);

/**
 * @brief Polls for the module's power-on init frame (MSG_ONLINE_DEVICES,
 * 0x3F) without draining the RX FIFO first.
 *
 * Same as dfplayer_wait_ready() but sliceable: call it in a loop with a
 * short timeout_ms (e.g. 100 ms) to animate LEDs or poll buttons while
 * waiting for the module. The 32-byte UART FIFO holds a full 10-byte frame,
 * so a frame split across slices is still received whole.
 *
 * @param dfplayer The DFPlayer instance.
 * @param timeout_ms How long to poll in this slice.
 * @param devices If not NULL, filled with the online-devices bitmask (DL of
 * the 0x3F frame) when the frame is received.
 * @return True if the 0x3F frame was received, false on timeout.
 */
bool dfplayer_poll_ready(dfplayer_t *dfplayer, uint32_t timeout_ms,
                        uint8_t *devices);

/**
 * @brief Reads one unsolicited message frame from the module.
 *
 * The module sends frames on its own for events like track finished
 * (MSG_TRACK_FINISHED_*), card insert/remove (MSG_CARD_*), errors
 * (MSG_ERROR) and power-on init done (MSG_ONLINE_DEVICES).
 *
 * @param dfplayer The DFPlayer instance.
 * @param msg Filled with the received command and parameter on success.
 * @param timeout_ms How long to wait for a frame.
 * @return True if a complete, well-formed frame was received.
 */
bool dfplayer_read_message(dfplayer_t *dfplayer, dfplayer_msg_t *msg,
                           uint32_t timeout_ms);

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
                                  uint32_t timeout_ms);

/**
 * @brief Writes a command to the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to write to.
 * @param cmd The command to write.
 * @param arg The argument for the command.
 */
void dfplayer_write(dfplayer_t *dfplayer, uint8_t cmd, uint16_t arg);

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
                    uint16_t retry_count);

/**
 * @brief Writes a command and confirms it was applied by querying the player.
 *
 * Sends the command, then sends query_cmd and compares the parsed answer
 * against expected, re-sending the command up to attempts times.
 *
 * @note Only queries the library can parse work for confirmation:
 * QUERY_STATUS, QUERY_VOLUME, QUERY_SD_TRACK, QUERY_NUM_SD_TRACKS, QUERY_EQ
 * and QUERY_VERSION. QUERY_STATUS is often ignored by the player while a
 * track is playing, so it is a poor choice to confirm CMD_RESUME.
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
                              uint8_t attempts);

/**
 * @brief Gets the current status of the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to get the status for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The current status of the DFPlayer.
 */
uint16_t dfplayer_get_status(dfplayer_t *dfplayer, uint16_t retry_count);

/**
 * @brief Gets the current volume of the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to get the volume for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The current volume of the DFPlayer.
 */
uint8_t dfplayer_get_volume(dfplayer_t *dfplayer, uint16_t retry_count);

/**
 * @brief Gets the current track ID of the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to get the track ID for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The current track ID of the DFPlayer.
 */
uint16_t dfplayer_get_track_id(dfplayer_t *dfplayer, uint16_t retry_count);

/**
 * @brief Gets the number of tracks on the SD card.
 *
 * @param dfplayer The DFPlayer instance to get the number of tracks for.
 * @param retry_count The number of times to retry the query if no status is
 * received.
 * @return The number of tracks on the SD card.
 */
uint16_t dfplayer_get_num_tracks(dfplayer_t *dfplayer, uint16_t retry_count);

/**
 * @brief Gets the current EQ preset.
 *
 * @param dfplayer The DFPlayer instance.
 * @param retry_count The number of times to retry the query.
 * @return The current EQ preset (see dfplayer_eq_t).
 */
uint8_t dfplayer_get_eq(dfplayer_t *dfplayer, uint16_t retry_count);

/**
 * @brief Gets the software version of the module.
 *
 * @param dfplayer The DFPlayer instance.
 * @param retry_count The number of times to retry the query.
 * @return The software version.
 */
uint16_t dfplayer_get_version(dfplayer_t *dfplayer, uint16_t retry_count);

/**
 * @brief Initializes a DFPlayer instance.
 *
 * @param dfplayer The DFPlayer instance to initialize.
 * @param uart The UART instance to use for communication.
 * @param gpio_tx The GPIO pin to use for transmission.
 * @param gpio_rx The GPIO pin to use for reception.
 */
void dfplayer_init(dfplayer_t *dfplayer, uart_inst_t *uart, uint8_t gpio_tx,
                   uint8_t gpio_rx);

/**
 * @brief Plays the next track.
 *
 * @param dfplayer The DFPlayer instance to play the next track on.
 */
void dfplayer_next(dfplayer_t *dfplayer);

/**
 * @brief Plays the previous track.
 *
 * @param dfplayer The DFPlayer instance to play the previous track on.
 */
void dfplayer_previous(dfplayer_t *dfplayer);

/**
 * @brief Plays a specific track.
 *
 * @param dfplayer The DFPlayer instance to play the track on.
 * @param track The track ID to play.
 */
void dfplayer_play(dfplayer_t *dfplayer, uint16_t track);

/**
 * @brief Increases the volume.
 *
 * @param dfplayer The DFPlayer instance to increase the volume on.
 */
void dfplayer_increase_volume(dfplayer_t *dfplayer);

/**
 * @brief Decreases the volume.
 *
 * @param dfplayer The DFPlayer instance to decrease the volume on.
 */
void dfplayer_decrease_volume(dfplayer_t *dfplayer);

/**
 * @brief Sets the volume.
 *
 * @param dfplayer The DFPlayer instance to set the volume on.
 * @param volume The volume to set.
 * @param confirm If true, query the volume back after setting and re-send the
 * command until the DFPlayer reports the requested volume (up to a fixed
 * number of attempts). Useful right after power-on, when the player boots at
 * its default (max) volume and may not be ready to receive commands yet.
 */
void dfplayer_set_volume(dfplayer_t *dfplayer, uint16_t volume, bool confirm);

/**
 * @brief Sets the maximum allowed volume.
 *
 * @param dfplayer The DFPlayer instance to set the maximum volume on.
 * @param volume The maximum volume to set.
 */
void dfplayer_set_max_volume(dfplayer_t *dfplayer, uint16_t volume);

/**
 * @param eq The equalization preset to set.
 */
void dfplayer_set_eq(dfplayer_t *dfplayer, dfplayer_eq_t eq);

/**
 * @brief Sets the playback mode.
 *
 * @param dfplayer The DFPlayer instance to set the playback mode on.
 * @param mode The playback mode to set.
 */
void dfplayer_set_playback_mode(dfplayer_t *dfplayer, dfplayer_mode_t mode);

/**
 * @brief Specifies the playback device (see DEV_* defines).
 *
 * After this command the module waits ~200 ms to initialize the file
 * information before it accepts a track command (datasheet 3.4.3).
 *
 * @param dfplayer The DFPlayer instance.
 * @param device The device to select, e.g. DEV_TF_CARD.
 */
void dfplayer_select_device(dfplayer_t *dfplayer, uint16_t device);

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
                               uint8_t file);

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
                                         uint8_t file, uint8_t attempts);

/**
 * @brief Starts or stops repeat play of the current track (command 0x11).
 *
 * @param dfplayer The DFPlayer instance.
 * @param start True to start repeating, false to stop.
 */
void dfplayer_repeat_play(dfplayer_t *dfplayer, bool start);

/**
 * @brief Puts the module into standby (low power, command 0x0A).
 *
 * Standby current is ~20 mA (datasheet 2.1); cutting VCC saves more.
 *
 * @param dfplayer The DFPlayer instance.
 */
void dfplayer_standby(dfplayer_t *dfplayer);

/**
 * @brief Wakes the module from standby (command 0x0B).
 *
 * @param dfplayer The DFPlayer instance.
 */
void dfplayer_wakeup(dfplayer_t *dfplayer);

/**
 * @brief Resumes playback.
 *
 * @param dfplayer The DFPlayer instance to resume playback on.
 */
void dfplayer_resume(dfplayer_t *dfplayer);

/**
 * @brief Pauses playback.
 *
 * @param dfplayer The DFPlayer instance to pause playback on.
 */
void dfplayer_pause(dfplayer_t *dfplayer);

/**
 * @brief Stops playback.
 *
 * @param dfplayer The DFPlayer instance to stop playback on.
 */
void dfplayer_stop(dfplayer_t *dfplayer);

/**
 * @brief Reset the DFPlayer.
 *
 * @param dfplayer The DFPlayer instance to reset.
 */
void dfplayer_reset(dfplayer_t *dfplayer);
/**
 * @}
 */

#ifdef __cplusplus
}
#endif

#endif // INC_DFPLAYER_H_
