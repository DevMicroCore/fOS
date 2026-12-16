# fOS 4.2.0 — Release notes

Date: 2026-11-15

## Native Clock migrated to fScript

- Removed the previous hard-coded Clock dashboard and its platform-specific UI and timer code from both main sketches. The regular home-screen clock is unaffected.
- New installable fScript `apps/clock` with 3 tabs (Current Time/calendar, Stopwatch, Timer), matching the previous Clock interactions.
- The same percent-based positions and sizes in `layout.ui` support 800×480 CrowPanel S3 and 1024×600 Waveshare P4. Font sizes are fixed LVGL font sizes, as in other fScript layouts.
- Included precompiled `main.fapp`, editable `main.fscript`, app manifest and source alarm audio at `apps/clock/src/timer.mp3`. On countdown expiry, the fApp calls `audio_play("./src/timer.mp3")` with app-local `audio` permission. No dependence on `/system/timer.mp3`.
- The stopwatch and timer use monotonic time rather than wall-clock timestamps, so system/NTP clock changes do not modify elapsed durations.

## Generic fScript APIs added to BOTH boards

- UI widget `type=calendar` with automatic month-navigation header; `.set_date(year, month)` and `.set_today(year, month, day)`.
- Roller method `.set_numbers(first, last)` to populate zero-padded numeric options; `rows=3` supported.
- System date/time: `time_hms()`, `time_year()`, `time_month()`, `time_day()`.
- Duration handling: `time_millis()`, `time_elapsed(previous_timestamp)`, `time_format_hms(seconds)`.
- Compiler, VM permissions, bytecode verifier, native LVGL adapters and desktop fosrun simulator updated to understand the new methods/functions.

## Compatibility and verification

- `fOSVersion.h` updated to 4.2.0 on both boards. New Clock requires firmware 4.2.0: earlier firmware does not implement these APIs.
- fosc check/build/verify for Clock succeeded. Nine host CTest groups passed. fosrun successfully executed the Clock at both screen sizes. These are NOT full board-level integration tests.
- Arduino/ESP32 firmware builds and on-device tests were not executed in this environment. Compile/flash the proper sketch on the board and verify calendar navigation, timer alarm and tab appearance on the physical display before release.
- Any inherited images in the GitHub OTA folders are from older releases; **do not publish them as 4.2.0**, and do not install them expecting these changes.

## Installation

1. Compile and flash `fOS4.0/fOS4.0.ino` (CrowPanel) or `fOS_Waveshare_P4/fOS_Waveshare_P4.ino` (P4) with the matching board libraries and settings.
2. Copy `apps/clock` completely to `/apps/clock` on the SD card; keep `src/timer.mp3` inside it.
3. If migrating an existing SD card, remove the obsolete `/apps/clock_demo` entry and reassign any old launcher tile to `/apps/clock`. Launch Clock via the usual fApp launcher or install the indexed Clock 1.0.0 AppStore package on fOS 4.2.0.

For API reference, see `docs/FSCRIPT_FOSC_VM_MANUAL_EN.md` and `docs/FSCRIPT_FOSC_VM_HANDBUCH_DE.md`.


## 4.2.0 source cleanup: only Email remains native

- Removed all remaining hard-coded application renderers, events, state and
  business logic for Calculator, Radio, Weather, Text and the legacy button
  demo from **both** main sketches. The Clock migration above remains intact.
- Kept the native Email UI and mail/POP3/IMAP/SMTP implementation unchanged.
- Extracted the Audio engine controls into a generic fScript audio backend.
  On CrowPanel it continues to use SD; on Waveshare it uses SD_MMC and checks
  codec readiness. Clock's `./src/timer.mp3` and the fScript Radio app keep their
  existing APIs.
- Kept the OS-level Home clock, launcher, AppContent, AppStore, Wi-Fi, display,
  settings, storage manager, OTA/recovery, NTP/RTC and platform-specific features.
- Removed the three nonfunctional legacy `calculator_demo`, `radio_demo` and
  `weather_demo` entries from packaged SD examples and repository staging.
  All real fScript app packages, including their data, are unchanged.
- fOS version **stays at 4.2.0**. Prebuilt firmware images are inherited from
  older versions and **do not contain this cleanup**. Recompile both boards.
- All nine host compiler/runtime tests, four existing release scripts and the
  new cleanup regression test pass. An Arduino/ESP32 build and board tests are
  not available in this environment.

## fApp launch stack protection fix (Waveshare P4, also safeguards CrowPanel)

- Fixed a likely cause of the `Guru Meditation Error: Stack protection fault`
  when opening a fScript app from the Home screen. The reported `loopTask`
  stack was 8 KiB; an LVGL click event previously launched the app directly,
  including nested SD manifest parsing and UI rendering.
- App-tile clicks now **queue** the selected app. It is launched in `loop()`
  only after LVGL's event stack has fully unwound. The queue is cleared when
  entering AppStore or unloading an app. No separate LVGL worker thread is
  used, so UI calls still execute on the original task.
- Manifest parsing's former 4097-byte local buffer is allocated temporarily
  from PSRAM (or normal heap as a fallback) using automatic cleanup. The
  temporary layout name/object tables are also allocated dynamically.
  Allocation failures are handled without risking a new stack fault.
- Waveshare P4 additionally reserves a 16-KiB Arduino `loopTask` stack through
  `SET_LOOP_TASK_STACK_SIZE(16 * 1024)`. CrowPanel keeps its original stack size
  to preserve scarce internal RAM, while receiving the same stack-saving fixes.
- Serial Monitor logs `[FAPP] Launching app ...` and
  `[FAPP] App launch finished; loop stack minimum free=... bytes` for diagnosis.
- No fScript bytecode format changes, no app.json changes, no apps recompiled,
  no native apps restored, and no changes to the Email implementation.
- All 9 fosc/fosrun CTest groups and the provided AppStore, Clock and native-app
  cleanup tests pass. A new `tools/tests/test_fapp_launch_stack.py` verifies
  this fix's code path. **Physical board build and repeated on-device app-open
  testing have not been performed**. To identify an exact fault PC, decode the
  reported addresses against the matching Arduino `.elf` build file.

## Waveshare P4 RTC time restoration hardening (2026-11-15)

- Refresh valid UTC/RTC tick anchors in retained RAM every minute, rather
  than relying exclusively on the SNTP notification callback.
- Persist a first valid calendar to NVS even when no SNTP callback fired;
  throttle further scheduled flash writes to once per six hours (explicit
  SNTP events still store their fresh calibration promptly).
- On a power-on/brownout reset, permit restoration **only** if a checksum-
  validated retained RTC-RAM anchor and a compatible forward-running RTC
  counter are both available. Never treat a frozen NVS timestamp as current
  time after the hardware RTC counter is lost.
- Added P4 RTC regression tests (warm reset, NVS fallback, simulated
  battery-retained cold reset, lost counter, independent checkpointing).
- The physical VBAT retention of an ESP32-P4, especially early silicon,
  cannot be guaranteed by firmware. Requires board testing; see `docs/RTC.md`.
- No changes to CrowPanel, fScript app files, native Email, USB or Wi-Fi logic.

### Photos and device/image APIs

Photos 1.0.0 adds a shared photo library and slideshow, with a Waveshare-only native CSI camera mode. See [Photos, permissions, API reference and validation](PHOTOS.md). Firmware rebuild required.

## Manifest-only app loading and native E-Mail

- Removed legacy `app.cfg` parsing and catalog entries on both boards.
- Valid `app.json` required; converted bundled UI/text-only demos.
- Launcher retains only name, icon and folder ID; reads launch metadata on demand.
- Native E-Mail is always available in the assignment dropdown without an SD manifest.
- Existing explicit slot assignments and `appdata` preserved; automatic default ordering starts with E-Mail.
- AppStore ignores obsolete root metadata files and validates manifests before replacement.
- All nine host CTest groups and 17 AppStore appdata scenarios passed; target builds and flash/RAM measurements pending.
