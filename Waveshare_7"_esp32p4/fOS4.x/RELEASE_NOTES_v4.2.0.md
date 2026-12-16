# fOS 4.2.0 — Release notes

Date: 2026-11-15 · Source updates: 2026-12-02 and Photos 1.0.0

## Added

- **Clock 1.0.0 (both boards):** Installable fScript app (`apps/clock`) with Current Time/calendar, Stopwatch and Timer tabs; previous Clock interactions retained.
  - Shared percentage-based `layout.ui` for CrowPanel S3 (800×480) and Waveshare P4 (1024×600); fixed LVGL font sizes.
  - Precompiled `main.fapp`, editable `main.fscript`, manifest and `src/timer.mp3` alarm.
- **Generic fScript APIs (both boards):**
  - `type=calendar`: automatic month navigation, `.set_date(year, month)`, `.set_today(year, month, day)`.
  - Roller: `.set_numbers(first, last)` for zero-padded options; `rows=3` support.
  - Date/time: `time_hms()`, `time_year()`, `time_month()`, `time_day()`.
  - Durations: `time_millis()`, `time_elapsed(previous_timestamp)`, `time_format_hms(seconds)`.
- **Waveshare wired USB keyboard (2026-12-02):**
  - Native ESP32-P4 USB-A boot HID host; no Bluetooth dependency.
  - Connections UI: Keyboard switch and persistent DE/US/UK/FR layout selection.
  - UTF-8 textarea input, cursor editing, keypad and autorepeat.
  - Latin fallback glyphs for seven bundled font sizes.
  - Num, Caps and Scroll Lock LED synchronization on attach and state changes via existing EP0 control transfer; rejected LED reports do not disable typing.
  - Both GUI/Super keys return to Home once per press, even without textarea focus; existing app unload path reused; input blocked during protected OTA/storage operations.
- **Photos 1.0.0:** Shared photo library and slideshow, device/image APIs, Waveshare-only native CSI camera mode. Firmware rebuild required. See [Photos, permissions, API reference and validation](docs/PHOTOS.md).

## Changed

- **App metadata (both boards):** `app.json` required; removed legacy `app.cfg` parsing and catalog entries. Converted bundled demos, preserved text-only content via `content`, and removed redundant launcher metadata caches.
- **Native E-Mail:** Always listed in the app assignment dropdown; no SD registration file, duplicate entry or AppStore installation required. Existing `email` slot IDs retained; automatic default slot ordering starts with E-Mail.
- **AppStore:** Manifest-only discovery, skip obsolete root metadata files, validate downloaded manifests before replacing installed apps; `appdata` preserved.

- **Native app cleanup (both boards):**
  - Clock migrated to fScript; removed native dashboard, platform UI and timer code.
  - Removed native Calculator, Radio, Weather, Text and legacy button demo renderers, events, state and business logic.
  - Email remains the only native app; UI and POP3/IMAP/SMTP implementation unchanged.
  - Removed nonfunctional `calculator_demo`, `radio_demo` and `weather_demo` from SD examples and repository staging; existing real fScript packages and data retained during cleanup.
  - OS Home clock, launcher, AppContent, AppStore, Wi-Fi, display, settings, storage manager, OTA/recovery, NTP/RTC and platform features retained.
- **Audio:** Generic fScript backend; SD on CrowPanel, SD_MMC and codec-readiness checks on Waveshare. Radio and Clock APIs retained. Clock alarm uses `audio_play("./src/timer.mp3")` with app-local `audio` permission; no `/system/timer.mp3` dependency.
- **Clock timing:** Monotonic stopwatch/timer; unaffected by system/NTP clock changes.
- **fScript toolchain:** Compiler, VM permissions, bytecode verifier, native LVGL adapters and desktop fosrun updated for new methods/functions.
- **USB roles:** Keyboard host and SD-as-USB-storage mutually exclusive; restart required only when switching an already initialized role.
- **USB keyboard memory:** Arduino `byte` for one-byte values; one atomic lock-state byte; compile-time `#define` HID masks/timings; 16-bit BMP character tables; 32-bit clocks, LVGL key events and report epochs where required.
- **Dual-display UI:** SquareLine Studio 1.6.3 exports for CrowPanel (LVGL 8.3.11) and Waveshare (LVGL 9.2.2); renamed image assets and regenerated P4 Arduino build adapters.
  - Existing implemented event bridges retained instead of empty generated handlers.
  - P4 Wi-Fi keyboard dismissal, four USB layouts, lock LEDs and Super/Home behavior retained.
  - UI refresh leaves main sketches, recovery, fScript apps and keyboard driver unchanged; USB keyboard remains Waveshare-only.
- **Version:** `fOSVersion.h` set to 4.2.0 on both boards; version unchanged throughout subsequent updates.

## Fixed

- **Waveshare USB/RTC OS block:**
  - Restored USB mass-storage SD ownership callbacks, status overlay, disable button/event and RTC backup-sleep handler.
  - Fixed missing `gUsbOverlayVisible`, `gUsbOverlay` in `loop()` and subsequent implementation/link errors.
  - No native app logic reintroduced; fScript app files unchanged.
- **Waveshare RTC restoration:**
  - Refresh valid UTC/RTC tick anchors in retained RAM every minute; no exclusive SNTP callback dependency.
  - Save first valid calendar to NVS without requiring SNTP callback; scheduled writes limited to every six hours; explicit SNTP calibration saved promptly.
  - Power-on/brownout restoration only with checksum-valid retained RTC-RAM anchor and compatible forward-running RTC counter; never use frozen NVS time after counter loss.
  - CrowPanel, fScript apps, native Email, USB and Wi-Fi logic unchanged by this fix.
- **Font compilation:** Latin glyph data embedded directly in all seven C files; external include dependency removed.

## Compatibility and verification

- Manifest-only update: nine host CTest groups, 17 AppStore appdata scenarios, both-board source regressions and Clock/Photos smoke tests passed. Target firmware size and hardware tests pending.

- Clock requires firmware 4.2.0; earlier versions lack the required APIs. Photos also requires rebuilt firmware.
- Clock fosc check/build/verify passed; nine host CTest groups passed; fosrun tested at both resolutions.
- Native cleanup: nine host compiler/runtime tests, four existing release scripts and cleanup regression test passed; smoke test extended to cover P4 USB/RTC block.
- RTC regression tests: warm reset, NVS fallback, simulated battery-retained cold reset, lost counter and independent checkpointing.
- USB keyboard: host LVGL, keyboard, USB-storage/RTC and Arduino prototype tests passed; other UI callbacks and CrowPanel firmware retained.
- Lock LED/Super tests passed: LED reports, transfer serialization/rejection, held keys, reconnect, disable, text input, actual LVGL navigation, app unload callback and folder cancellation. CrowPanel and recovery sources unchanged by keyboard follow-up.
- Dual UI: actual LVGL 9.2.2 UI and simulated HID host tests passed; CrowPanel declarations and source references checked statically.
- **Limitations:** Host tests are not full board integration tests; USB transfers, NVS and app-side cleanup callbacks mocked where applicable. Arduino/ESP32 firmware builds and physical board, keyboard and LED tests still required.
- Physical ESP32-P4 VBAT retention (especially early silicon) not guaranteed by firmware; board testing required. See [RTC documentation](docs/RTC.md).
- **OTA warning:** Inherited prebuilt OTA images are from older releases and lack these changes. Do not publish or install as 4.2.0. Rebuild both targets before OTA.

## Installation

- Existing apps with only `app.cfg` must be migrated to `app.json`. Copy the updated app files without overwriting `appdata`; remove obsolete root `app.cfg` files manually if desired. E-Mail needs no migration.

1. Compile/flash `fOS4.0/fOS4.0.ino` (CrowPanel) or `fOS_Waveshare_P4/fOS_Waveshare_P4.ino` (P4) with matching board libraries/settings.
2. Copy complete `apps/clock` to `/apps/clock` on SD, including `src/timer.mp3`; alternatively install indexed Clock 1.0.0 via AppStore on fOS 4.2.0.
3. Remove obsolete `/apps/clock_demo` on existing SD cards; reassign old launcher tiles to `/apps/clock`. Launch via the regular fApp launcher.
4. Verify calendar navigation, timer alarm and tab appearance on physical displays before release.

## Documentation

- [fScript API manual (EN)](docs/FSCRIPT_FOSC_VM_MANUAL_EN.md)
- [fScript API manual (DE)](docs/FSCRIPT_FOSC_VM_HANDBUCH_DE.md)
- [Waveshare USB keyboard](docs/WAVESHARE.md#external-usb-keyboard)
- [RTC](docs/RTC.md)
- [Photos](docs/PHOTOS.md)
