# FRIDAY — ESP32 DevKit V1 (Dual OLED)

A custom XiaoZhi board for a classic **ESP32-WROOM-32 / ESP32 DevKit V1**
(38-pin breadboard dev kit), built around an already-wired and tested
hardware setup: INMP441 mic, MAX98357A amp + wired speaker, and two
independent SSD1306 OLED displays.

This board keeps the standard XiaoZhi voice/AI pipeline (ASR/LLM/TTS via
the xiaozhi.me service, or your own server) and MCP device-control layer —
only the board bring-up (GPIO map, dual display, audio, output switching)
is FRIDAY-specific.

## GPIO map (do not change without rewiring the hardware)

| Function | GPIO |
|---|---|
| OLED #1 (FRIDAY face) SDA | 21 |
| OLED #1 (FRIDAY face) SCL | 19 |
| OLED #2 (system status) SDA | 27 |
| OLED #2 (system status) SCL | 32 |
| INMP441 BCLK | 26 |
| INMP441 WS/LRCLK | 25 |
| INMP441 SD/DATA | 33 |
| MAX98357A BCLK | 14 |
| MAX98357A LRC/WS | 15 |
| MAX98357A DIN | 22 |
| Boot / user button | 0 (on-board BOOT button) |

INMP441 `L/R` is tied to GND. Both OLEDs are SSD1306 128x64 at I2C address
`0x3C`, on two separate I2C controllers (I2C0 for OLED #1, I2C1 for OLED #2)
so they run fully independently — OLED #2 does not mirror OLED #1.

## What each part does

- **OLED #1 (FRIDAY face)** is the standard XiaoZhi `OledDisplay` /
  `Display` — the application core already drives it automatically
  (idle/listening/thinking/speaking, emotions from the server, chat text).
  `self.friday.set_friday_emotion` additionally lets the assistant set an
  expression directly (e.g. "FRIDAY, look happy").
- **OLED #2 (system status)** is a second, independent LVGL display
  (`status_display.h/.cc`) that is *not* registered as the app's `Display`.
  It's refreshed every 2 seconds by a board-owned timer showing Wi-Fi, AI,
  MCP, mic, audio route, Bluetooth, device state and RSSI. Turn it off with
  `self.friday.set_display_mode(mode="off")`.
- **Audio** uses the stock `NoAudioCodecSimplex` I2S path (I2S0 for the
  MAX98357A speaker, I2S1 for the INMP441 mic — the two independent I2S
  peripherals on classic ESP32), wrapped in `FridayAudioCodec` so playback
  can be redirected to Bluetooth (see below) or muted independently via
  `self.friday.set_amp`.
- **Wake word**: the classic ESP32 build already includes ESP-SR wake word
  detection by default (`CONFIG_SR_WN_WN9_NIHAOXIAOZHI_TTS`, the "你好小智"
  wakenet model bundled with XiaoZhi for the ESP32 target — see
  `sdkconfig.defaults.esp32`). Training a custom "FRIDAY" wakenet model is
  out of scope here; the BOOT button's long-press manually invokes wake
  (`Application::WakeWordInvoke("FRIDAY")`) as a stand-in trigger, and voice
  wake-up works today with the bundled model.
- **MCP tools** added by this board (in addition to the generic
  `self.get_device_status` / `self.audio_speaker.set_volume` every board
  already gets from `McpServer`):
  - `self.friday.get_audio_output` — `"wired"` or `"bluetooth"`.
  - `self.friday.set_bluetooth(enabled)` — toggle Z-BEAT A2DP output.
  - `self.friday.set_amp(enabled)` — mute/unmute the wired MAX98357A path.
  - `self.friday.get_wifi_status` — SSID + RSSI.
  - `self.friday.set_display_mode(mode)` — `"status"` / `"off"` for OLED #2.
  - `self.friday.set_friday_emotion(emotion)` — FRIDAY face expression.

## Bluetooth (Z-BEAT) output — experimental, off by default

`friday_bluetooth.h/.cc` implements a classic-BT (Bluedroid) A2DP **source**
that scans for and connects to a speaker named `Z-BEAT`, and
`FridayAudioCodec` routes speaker PCM there instead of the wired
MAX98357A path while connected — matching the requested output-selection
behavior (BT on → Z-BEAT active, wired disabled; BT off → wired active).

This only compiles in when Bluetooth Classic + A2DP source are enabled in
`menuconfig`, because the exact Kconfig option names can differ across
ESP-IDF releases and this board doesn't force them on by default (getting
that wrong would break the build for everyone using the wired-only path).
Everything else in this board works with Bluetooth left off.

To enable it:
1. `idf.py menuconfig` → `Component config` → `Bluetooth` → enable
   Bluetooth, select **Bluedroid**, enable **Classic Bluetooth**, and
   enable **A2DP** (source).
2. Rebuild. `friday_bluetooth.cc` will now compile the real
   controller/GAP/A2DP wiring instead of the no-op stub.
3. Rename `Z-BEAT` in `board.cc` (`self.friday.set_bluetooth` handler) if
   your speaker advertises a different name.

The included resampler (mono → stereo 44.1kHz linear interpolation) is a
minimal, self-contained implementation for voice/notification audio; treat
it as a starting point to tune once you can test against real hardware,
not a guarantee of hi-fi output.

## Build

```
idf.py set-target esp32
idf.py menuconfig   # Xiaozhi Assistant -> Board Type -> FRIDAY ESP32 DevKit V1
idf.py build flash monitor
```

## Known limitations / next steps

- The "FRIDAY" wake word is cosmetic until a custom ESP-SR wakenet model is
  trained; voice wake-up currently uses the bundled model.
- Bluetooth A2DP source is gated behind a menuconfig option and has not
  been validated against real hardware/IDF version — treat as experimental.
- OLED #2's "AI" and "MCP" fields are static "OK" placeholders (there is no
  dedicated per-subsystem health signal in core XiaoZhi to read from yet);
  wire them to real checks if/when such signals exist.
