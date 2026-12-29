# RP2040 DFPlayer

> **Fork notice:** this is a maintained fork of [TuriSc/RP2040-DFPlayer](https://github.com/TuriSc/RP2040-DFPlayer) (original by Turi Scandurra – https://turiscandurra.com/circuits), hosted at [hhampush/RP2040-DFPlayer](https://github.com/hhampush/RP2040-DFPlayer). On top of the original library it adds clone-compatibility and reliability helpers (checksum auto-detection, bounded reads, query retries, unsolicited message API, command confirmation).

A small C library to control a DFPlayer mini (or a clone like MP3-TF-16P) with Raspberry Pi Pico or another RP2040-based microcontroller.

The DFPlayer is an inexpensive audio player capable of playing Mp3 and WAV files at different sampling rates.

This library supports the following operations:
- playback of a specific track
- skip to next or previous track
- set volume, set a maximum volume (range is 1-30)
- increase or decrease volume
- set the equalizer to one of six built-in presets
- set playback mode to single play, folder repeat, single repeat, or random
- pause and resume playback
- query player status, id of current track, volume, and total number of tracks available
- send custom commands
- confirm commands were applied and re-send if not (`dfplayer_write_confirmed()`, `dfplayer_set_volume(..., true)`)
- play a folder file with confirmation (`dfplayer_play_folder_file_confirmed()`) — re-sends 0x0F only when the module confirms it is NOT playing, since a re-send while playing restarts the song
- read unsolicited module messages (track finished, card events, errors, ACK)
- never block forever on a hung or absent module: all UART reads are bounded and queries are retried

The device supports many more commands than this library implements, most of which can be invoked calling dfplayer_write(). For example, to put the device in standby mode you can use:
```c
dfplayer_write(&dfplayer, 0x0A, 0);
```
Please refer to the [DFPlayer datasheet](https://wiki.dfrobot.com/DFPlayer_Mini_SKU_DFR0299) for more info on the available commands.

The many players on the market come with different chips. Some of them (like MH2024K-24K) require a checksum as part of the control message, some (like MH2024K-16SS) require that the checksum is not sent.
Call this function in case your specific player has troubles responding to some commands:
```c
dfplayer_set_checksum_tx(false);
```
Or let the library detect it automatically (probes with a query and caches the result):
```c
dfplayer_detect_checksum(&dfplayer, 2);
```

Other clone-related helpers:
- `dfplayer_wait_ready(&dfplayer, timeout_ms, &devices)` — waits for the 0x3F "online devices" frame the module sends after power-on init (1.5-3 s, datasheet 3.3.1, but clones can be slower); commands sent earlier are ignored. Returns true if the frame was received (with the device bitmask in `devices`, pass NULL to ignore), false on timeout — a received frame with bitmask 0 is a valid answer, so success and bitmask are reported separately. To poll in short slices instead (e.g. animate LEDs while waiting), call `dfplayer_drain_rx(&dfplayer)` once, then loop `dfplayer_poll_ready(&dfplayer, slice_ms, &devices)` — it does not drain between slices, and the 32-byte UART FIFO holds a full frame, so a frame split across slices is still received whole.
- `dfplayer_get_track_id()` — tries both 0x4C and 0x4B for the current TF track, since clones differ (datasheets say 0x4B).
- `dfplayer_select_device(&dfplayer, DEV_TF_CARD)` — sends command 0x09; wait ~200 ms afterwards before sending a track command (datasheet 3.4.3).

The module also sends unsolicited messages (track finished 0x3C/0x3D/0x3E, card insert/remove 0x3A/0x3B, errors 0x40, ACK 0x41, init done 0x3F). Read them with:
```c
dfplayer_msg_t msg;
if (dfplayer_read_message(&dfplayer, &msg, 100)) {
    if (msg.cmd == MSG_ERROR) {
        // msg.param: MSG_ERROR_BUSY / MSG_ERROR_INCOMPLETE / MSG_ERROR_CHECKSUM
    } else if (msg.cmd == MSG_TRACK_FINISHED_TF) {
        // msg.param = finished track; wait ~100 ms before the next play
        // command for continuous playback (datasheet 3.3.2)
    }
}
// or just wait for the next track to finish:
uint16_t track;
dfplayer_wait_track_finished(&dfplayer, &track, 60000);
```

Other helpers: `dfplayer_play_folder_file(&dfplayer, folder, file)` (0x0F), `dfplayer_play_folder_file_confirmed(&dfplayer, folder, file, attempts)` (0x0F + track/status confirmation), `dfplayer_repeat_play(&dfplayer, true)` (0x11), `dfplayer_standby()` / `dfplayer_wakeup()` (0x0A/0x0B), `dfplayer_get_eq()` (0x44), `dfplayer_get_version()` (0x46).


### Usage
A typical setup would have the player read Mp3 files off a microSD card (formatted as FAT-32), with the audio files at the root level and named sequentially starting with four digits. So, for example:
```
- root
    - 0001-intro.mp3
    - 0002.mp3
    - 0003.mp3
```

An example application is provided.


### Wiring
In the example, uart1 is used on GPIOs 8 and 9 on the Pico. Another pair of TX/RX pins can be chosen, just be sure to address the correct uart instance when initializing the DFPlayer.

| RPi Pico | RP2040   | DFPlayer   |
|----------|----------|------------|
| pin 11   | GP8 (TX) | pin 2 (RX) |
| pin 12   | GP9 (RX) | pin 3 (TX) |

Two distinct DFPlayers can be used simultaneously using both uart0 and uart1.


### Projects using this library
- [Jukephone](https://github.com/TuriSc/Jukephone)


### Version history
- 2026.12.29 - hhampush fork - `dfplayer_wait_ready()` now returns bool with a devices out-param (previously the bitmask, where 0 was ambiguous between timeout and a real 0x00 answer); added sliceable `dfplayer_poll_ready()` + `dfplayer_drain_rx()`; bean-speaker retries the 0x3F wait in 100 ms slices up to 15 s overall, chasing the page LEDs while waiting
- 2026.12.28 - hhampush fork - Add dfplayer_play_folder_file_confirmed() (re-sends 0x0F only when the module confirms it is not playing; a re-send while playing restarts the song, audible as the song start repeating); add dfplayer_write_confirmed() and an optional confirm flag on dfplayer_set_volume(); bounded UART reads + query retries so a hung module never blocks forever; unsolicited message API (dfplayer_read_message(), dfplayer_wait_track_finished()); dfplayer_detect_checksum(), dfplayer_wait_ready(), dfplayer_select_device(); track query tries 0x4C and 0x4B; fix status byte order (para1 = high byte); fix playback-mode enum (0=repeat, 1=folder repeat, 2=single repeat, 3=random); add missing command/message defines; fix example call
- 2025.11.22 - v1.2.2 - Add null pointer checks
- 2023.10.23 - v1.2.1 - Add max volume setting, querying current volume
- 2023.09.30 - v1.2.0 - Add support for more clone variants
- 2023.09.29 - v1.1.1 - Remove blocking delay while querying
- 2023.09.03 - v1.1.0 - Add query function
- 2023.08.29 - v1.0.0 - First release
