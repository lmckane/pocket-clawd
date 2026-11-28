# Clawd Pocket

A standalone, offline virtual pet for the **Waveshare ESP32-C6-Touch-AMOLED-2.16**. Experimental build targets also cover the S3 AMOLED-2.16 and LCD-4.

## Build

From the repository root, with PlatformIO installed:

```sh
pio run -d firmware -e pocket_c6
```

See the [README](../README.md) for a save-preserving upload. Use `pocket_s3`
for the S3 AMOLED-2.16 or `pocket_lcd4` for the S3 LCD-4; select the environment
matching the physical board.

## Living with Clawd

Clawd takes up the center of a fixed upright screen. The top row has touchable
Feed, Play, and Nap buttons, aligned with the board's BOOT, PWR, and KEY
buttons. Food, Joy, and Energy meters sit directly below those buttons. His
name, growth stage, age, mood, bond, and battery status sit at the bottom. The
battery icon uses the same empty, low,
medium, full, charging, and USB-only symbols as Clawdmeter. It updates from
the board's power management chip; USB-only power shows a plug when no battery
percentage is available. His current thought sits between Clawd and the
bottom information. Tap Clawd himself to give him attention.

- **Feed:** gives food and a little joy. Clawd refuses when full or within five powered minutes of a meal.
- **Play:** a 15-second chase. Tap Clawd three times as he moves. A completed game adds joy and bond, and costs food and energy. Games have a two-minute cooldown. No reward is given for a timeout.
- **Nap / Wake:** toggles rest. Sleep restores one energy per minute; full energy wakes him. Exhaustion starts a nap automatically. The display dims during sleep. This is animated rest, not MCU deep sleep.
- **Pet:** tap Clawd. He gains affection once per minute. Sleeping Clawd stays asleep.

On the C6 board, short **BOOT**, **PWR**, and **KEY** presses trigger Feed, Play, and Nap/Wake. Holding BOOT for 700 ms shows voice status without feeding. The screen stays upright: a sideways tilt shifts Clawd toward the low side, and a deliberate shake gets a brief reaction.

Food slowly decreases, joy falls without attention, and energy declines while awake. Needs stay within 0–100. Clawd never dies or loses his personality when neglected; care helps him recover. Mood drives sleep, hunger, fatigue, boredom, happy, and content scenes. Feeding, affection, and completed games temporarily show activity animations.

Each first boot chooses one persistent personality quirk: sock collector, tiny astronomer, snack philosopher, or dramatic napper. Each has several idle thoughts. Growth changes both his title and sprite size:

| Stage | Powered time | Successful care actions |
| --- | --- | --- |
| Hatchling | First boot | 0 |
| Little Clawd | 1 day | 5 |
| Growing Clawd | 3 days | 20 |
| Pocket pal | 7 days | 50 |

Age means **powered time**. With no network time or battery-backed clock integration, powered-off time is paused. No offline neglect penalty is invented. State is saved every minute in a separate `clawd-pocket` NVS namespace; unexpected power loss can lose the last minute of progress. No credentials are required.

## Memory and assets

One Clawd is drawn from 68 unique converted Desktop Pet and Mascot Studio
animations, plus the original Clawd catalog. Duplicate frames shared by the
two source projects are stored once. While content or happy, Clawd cycles
through calm idle scenes every 12 seconds; while asleep, he cycles through
sleep scenes. Walking and running are reserved for active play. Animations remain in flash. The RGB565A8 buffer reserves 24,420
bytes and draws each animation at its native crop before LVGL scales it; one
480 × 20 RGB565 LVGL strip is 19,200 bytes. Neither requires PSRAM.

Need-driven defaults are `pet asleep` (sleeping), `pet coffee` (hungry or
feeding), `pet breathe` (tired), `pet waiting` (bored), `pet look around`
(content), and `jumping happy` (happy or a completed chase). Petting uses
`pet greeting`; chase uses `walking`. The complete catalog is generated in
`pet_animations.h` and indexed through `clawd_anim.cpp`.

The optional USB bridge reads Clawdmeter desktop app's local `app-status.json` and sends activity 0–3 every five seconds. Levels 1, 2, and 3 select thinking/reading, typing/writing, and tool/testing scenes. A stale status file or disconnected bridge returns to idle scenes. Care, play, sleep, and need-driven moods take priority. Wireless pairing is not implemented.

See [animation sources](animation-sources.md) for provenance and
redistribution limitations. Keep the derived pet art private.

## Voice status

Holding BOOT for 700 ms displays the voice status and consumes the release, so it does not also feed Clawd. **This build does not record audio, transcribe, call an LLM, or play speech.** The existing speaker driver is not a microphone capture implementation. A functional voice extension needs an audio-input HAL, codec/ADC and I2S capture validation, a bounded streaming transport to a configured speech/assistant service, and response playback. No API key is embedded in this firmware.

## Validation

The pure care model can be checked without PlatformIO:

```sh
clang++ -std=c++17 -Wall -Wextra -pedantic \
  firmware/test/pocket_host/main.cpp -o /tmp/clawd-pocket-test
/tmp/clawd-pocket-test
```

The care-model checks passed before migration. Earlier host touch checks
covered petting, feeding, chase, and nap/wake. Those checks cover the care model; the animation catalog and physical buttons require hardware observation.

The standalone `pocket_c6` PlatformIO build succeeded with Arduino 3.3.8 and
LVGL 9.6.0: about 111 KB RAM (33.9%) and 5.25 MB application flash (80.1% of the app partition). Both `firmware.bin` and the complete
`firmware.factory.bin` are produced under `firmware/.pio/build/pocket_c6/`.

The latest standalone build was flashed as an application-only update at `0x10000`
to a detected ESP32-C6. The write hash verified, boot reached `Clawd Pocket
ready`, and repeated `info` replies showed saved pet state on the C6; the `activity 2` command was also acknowledged by `info`. Only the application partition was written,
preserving NVS. The
physical panel and touch controls were not visually observed; the C6 cannot
capture screenshots over serial because it has no PSRAM. The S3 variants have not been tested on hardware.

The build used `PLATFORMIO_SETTING_ENABLE_TELEMETRY=no`.

The firmware responds to the read-only serial command `info` at 115200 baud with its identity and current pet state.
