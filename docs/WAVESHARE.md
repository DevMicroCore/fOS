# Waveshare 7″ · ESP32-P4

The Waveshare port runs at 1024 × 600 with LVGL 9.2.2. For an existing installation use [Settings → Updater](FIRMWARE_RECOVERY.md). For a first installation, copy the complete [fOS4.x folder](../Waveshare_7%22_esp32p4/fOS4.x) into your Arduino workspace under the name `fOS_Waveshare_P4` so it matches the sketch filename. Open [fOS_Waveshare_P4.ino](../Waveshare_7%22_esp32p4/fOS4.x/fOS_Waveshare_P4.ino).

## Build and first start

Use a new extraction directory. Keep all bundled folders: the sketch includes
LVGL 9.2.2 and ESP32-audioI2S 3.4.7 source, so neither library needs a separate
Library Manager installation. LovyanGFX is no longer used.

| Arduino IDE option | Value |
| --- | --- |
| Board package | esp32 by Espressif Systems **3.3.12** |
| Board | **ESP32P4 Dev Module** |
| Chip Variant | **Before v3.00** for boards reporting ROM `esp32p4-eco2-20240710` |
| PSRAM | **Enabled** |
| Flash Size | **32MB (256Mb)** |
| Flash Mode | **QIO** |
| Flash Frequency | **80MHz** |
| Partition Scheme | **Custom**, using the included `partitions.csv` |
| USB Mode | **USB-OTG (TinyUSB)** |
| MSC On Boot | **Disabled** (fOS implements the SD-card MSC) |
| Upload Mode | **UART0 / Hardware CDC** |
| USB CDC On Boot | **Disabled** when using USB TO UART |

Connect the board's **USB TO UART** Type-C port, select the port and upload the
main sketch. Serial Monitor: **115200 baud**. The selected chip variant must
match the silicon on your board.

Insert the existing FAT32 microSD card. The folder layout, fAPP permissions,
`/system` protection and per-app `appdata` folders are shared with CrowPanel.
See [installing apps](APPS.md) for the versioned repository paths.

**When moving an SD card to another board, re-enter Wi-Fi and email passwords.** The original
project encrypts credentials with a secret bound to the old MCU's eFuse MAC/NVS.
Copying its SD card does not copy that device key. No plaintext credential
migration or security bypass was added.

## Display orientation

Output is rotated **180 degrees**, including recovery. SquareLine still uses
1024 x 600 logical coordinates; its generated screen files are unchanged.
The touch transform is inverted on both axes to match the rotated output.

## Onboard RTC and offline time

**fOS 4.2.0 follow-up:** The retained RTC RAM anchor is now refreshed every
minute; a missing initial NVS anchor can be captured even without a reported
SNTP callback, with subsequent periodic NVS writes limited to six-hour
intervals. On power-on/brownout resets a calendar is restored only if the
RTC RAM anchor and hardware counter both survive and match; NVS alone is never
interpreted as elapsed time. This is not a fix for a battery/RTC hardware
retention failure; see `RTC.md` for a no-Wi-Fi test.


The internal P4 RTC now has explicit **VDDA/VBAT AUTO selection**, with the
coin-cell charger disabled. `src/p4_vbat/FosPmuSleep.c` is a project-local copy of
the ESP-IDF 5.5.5 PMU sleep implementation. It reapplies the documented switchover
immediately before the PMU sleep-enable instruction, after SDK sleep defaults
have overwritten the power banks. The installed Arduino core is unchanged.
The port deliberately requires Arduino-ESP32 3.3.12 / ESP-IDF 5.5.5; revalidate
it before changing either version. Provenance/license are beside the source.

SNTP captures UTC, raw RTC ticks, clock calibration, source and CRC in retained
memory and NVS. Startup restores the calendar **before Wi-Fi**, including elapsed
time from a live counter. No frozen last-known flash date is presented as current
time. Power-on resets, reset counters and damaged records reject stale mappings.
Diagnostics now report both anchors, chip revision and the latched VBAT mode;
`anchor captured` does not imply that battery retention has been hardware tested.

For the documented battery scenario, synchronize once and disable Wi-Fi.
**Hold the board's BOOT button (GPIO0) for 3 seconds and release** to save a fresh
checkpoint and enter VBAT deep sleep. Unload/close apps and audio and unmount SD
before sleeping. USB ownership, Wi-Fi connection and update workers must be idle;
otherwise sleep is cancelled. Remove main power only after sleep entry. Restore
main power before pressing BOOT again. GPIO52 keeps its existing display/light-
sleep behavior: it cannot wake this chip from deep sleep. Follow the detailed
German test in [RTC guide](RTC.md).

**Check physical VBAT retention on your board.** Espressif's documented scenario uses prepared sleep.
Its open issue #18988 reports retention failure on early v1.3 silicon despite
switchover configuration. Arbitrary active power cuts and hardware RESET are not
guaranteed by this package. If retention fails, send boot/sleep/VBAT diagnostics;
a saved NTP timestamp cannot reconstruct an unmeasured power-off interval.

## External USB keyboard

<p align="center"><img src="images/connections-settings.jpg" width="600" alt="Connections on P4 with USB storage on and keyboard off"></p>

The photo shows USB storage enabled. Eject the drive and switch storage off before enabling the keyboard.

**Waveshare P4 only (fOS 4.2.0, source update 2026-12-02).** The native
Type-A USB OTG HS connector supports a standard wired USB HID boot-protocol
keyboard using the ESP-IDF USB Host API bundled with Arduino-ESP32 3.3.12.
No Bluetooth stack or additional Arduino library is required. Keep the existing
board settings, including **USB-OTG (TinyUSB)**, **CDC On Boot disabled**,
**MSC On Boot disabled**, and upload/monitor through **USB TO UART**.

1. Open **Settings > Connections**. Disable USB storage and save Connections if
   it was enabled. Eject the SD drive on the computer before disconnecting it.
2. Turn on the **Keyboard** switch (`uic_KeyboardSwitch`). The layout dropdown
   (`uic_KeyboardSelectorDropdown`) becomes visible. Select **German (QWERTZ)**,
   **English (US QWERTY)**, **English (UK QWERTY)** or **French (AZERTY)**.
   These settings apply immediately and are saved in NVS; German is the default
   layout and the keyboard is off by default. No Save button is needed for them.
3. Plug a standard keyboard directly into the USB-A OTG port. A keyboard already
   plugged in is also detected. Touch the intended textarea, then type. This
   works through LVGL for system fields, native Email, the Storage Manager's
   new-folder dialog and fScript textareas without changing any fAPP files.
4. Turn the Keyboard switch off to discard pending input immediately and request
   logical root-port power-off. The physical connector may still supply 5 V
   depending on the board wiring. The host allocation is retained until reset;
   toggling the switch back on within host mode does not require rebooting.

Supported: letters, digits, punctuation, Shift, Caps Lock, common AltGr
characters (including German `@`, `€`, brackets and backslash), Num Lock/keypad,
Backspace, Delete, Enter, Escape, cursor arrows, Home/End and key repeat.
Caps Lock, Num Lock and Scroll Lock LEDs are synchronized through the HID
boot keyboard `SET_REPORT(Output)` control request (report ID 0, one byte).
Num Lock starts on; Caps and Scroll Lock start off. Lock states are held in
one byte for the current fOS session and synchronized again on reconnection.
They do not require a selected textarea. Scroll Lock controls its indicator
only; it does not change application scrolling. A keyboard rejecting LED
reports can still be used for typing.

Press either Windows/Super key to return directly to the fOS home screen,
including from Settings, the updater screen (while idle), Storage Manager and
apps. The existing app Menu/unload path runs `app.close` and cleanup. A folder
draft or delete confirmation is cancelled without performing a file operation.
Holding Super does not repeat the action. Super is inactive when the keyboard
is disabled, while the display is suspended or when OTA/USB storage blocks input.
German umlauts, ß, accented Latin characters and currency signs have bitmap
fallback glyphs in the bundled 14/16/20/24/26/28/40 px Montserrat fonts. Original
ASCII, symbols and kerning are unchanged. UTF-8 is inserted using LVGL's normal
textarea APIs, so field length/accepted-character constraints and value-change
events are preserved. No keystrokes or passwords are logged.

The first implementation supports one directly connected keyboard exposing a
USB HID boot-keyboard interface (including a composite device with such an
interface). Report-only/NKRO-only devices, hubs, keyboard backlight, multimedia shortcuts,
other global keyboard navigation, dead-key accent
composition and clipboard shortcuts are not implemented. Accents printed on
individual keys can be entered directly; dead-key accents are spacing characters.

### Shared USB-A port: host versus storage

The existing SD-as-USB-drive mode uses the same native HS USB controller as
the keyboard. ESP-IDF 5.5.5 on P4 and this Arduino core must not run both roles
on that controller simultaneously. The UI prevents enabling both modes.
When changing between a USB role that has already initialized and the other
role, fOS saves the requested setting, displays a restart-required message and
waits for the user to restart the display. This deliberately avoids forcing a
restart with unsaved app data or calling TinyUSB against an active host PHY.
After a clean boot with neither role initialized, enabling Keyboard starts
host mode without a reboot. Turning it off disables input immediately.

Serial diagnostics (through USB TO UART):

```text
[USB-KB] Native USB-A host started; waiting for a boot keyboard.
[USB-KB] Boot-protocol keyboard ready.
[USB-KB] Keyboard released.
```

If a keyboard is enumerated but has no boot interface, the log reports this.
If USB host installation fails, the switch is reset and fOS displays a message.
Host tasks and report queues never call LVGL; UI changes run in the Arduino loop.
Input is suppressed during display suspension, OTA, USB storage and when there is
no valid, visible focused text field.

For hardware checks, try normal typing, lock LEDs and the Super key after reconnecting the keyboard. See the [ESP-IDF USB Host API](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32p4/api-reference/peripherals/usb_host.html).

## USB storage of the microSD card

In **Settings > Connections**, change the USB storage switch and press the existing
**Save** button (`SaveWifiConnection`). It saves the USB setting in
NVS even if Wi-Fi is disabled, no network is selected or no SD card is present.
Default is off. The setting is restored at startup. The USB keyboard must be off; if its host has already started in this boot, restart after saving the USB storage setting.

Arduino options: **USB-OTG (TinyUSB)**, **MSC On Boot disabled**, CDC On Boot
disabled, upload through **USB TO UART**. Core 3.3.12 selects the P4's **native
USB OTG High-Speed port** (TinyUSB RHPORT 1): on LCD-7B this is the **Type-A
USB OTG 2.0 HS connector**, using a suitable USB data connection to the computer.
The Type-C USB TO UART socket is only the programming/debug bridge; neither it
nor the Type-C USB1.1 FS/Serial-JTAG connection provides this HS mass-storage
interface. The port assignment follows the unmodified core's USB implementation.

Insert the FAT32 SD card before enabling USB storage. Once the computer mounts
the USB device, fOS waits for existing Wi-Fi/App Store/OTA workers to finish,
closes the active fAPP and audio, and unmounts its local FAT filesystem. The
computer receives the **whole physical SD card**, including the partition table.
All local SD-dependent work and application timers are paused under a modal
USB screen. Incoming partial and multi-sector USB requests use bounded sector
read/modify/write; a mutex prevents remounting while a transfer is in flight.
The computer has access to the complete SD card, including `/system`; fAPP
permissions still apply only to fAPP access inside fOS.

**Eject the drive on the computer first.** An eject or USB disconnect returns
the card to fOS with a fresh filesystem mount and rebuilt launcher. The USB
setting remains enabled after eject, ready for another connection. The overlay's
**Disable USB storage** button saves off and detaches the USB interface; you can
also disable it in Connections after ejecting. Sleep input is ignored during
USB card ownership. No formatting of the card occurs. If the SD is missing or
remount fails, local storage remains unavailable and diagnostics are printed.

## Sleep button on GPIO52

Wire a normally-open momentary button between **GPIO52 and GND**. Internal
pull-up is enabled; no external voltage is applied to the button input.
The LCD-7B schematic routes GPIO52 to the expansion header and does not assign
it to an onboard peripheral. This firmware does not initialize Ethernet.

The existing button behavior is retained:

- Short press: backlight off and touch suspended; busy audio/update work continues.
- Press again: display on, saved brightness restored.
- Long press: requests light sleep once no audio/update operation is busy; the
  button is configured as the wake source. This remains a hardware test item.
- No deep-sleep mode was added. In display-off mode the MIPI scan engine stays
  active; this is not a minimum-power shutdown of the complete board.

## Hardware mapping

| Function | GPIO / interface |
| --- | --- |
| Display | EK79007, 1024 x 600, two-lane MIPI-DSI |
| LCD reset / backlight | 33 / 32, active low |
| Touch and codec control | Shared I2C: SDA 7, SCL 8 |
| GT911 | Automatic 0x5D / 0x14 detection |
| SDMMC | CLK 43, CMD 44, D0 39, D1 40, D2 41, D3 42 |
| SD power | LDO4 and active-low GPIO45 via ESP32 core 3.3.12 |
| ESP32-C6 Wi-Fi SDIO | CLK 18, CMD 19, D0..D3 14..17, reset 54 |
| ES8311 I2S | BCLK 12, LRCK 10, DOUT 9, MCLK 13 |
| Speaker amplifier | GPIO53 |
| Sleep button | GPIO52 to GND |

The codec uses the same I2C master bus as touch. Audio is resampled to a fixed
48 kHz / 32-bit I2S format, so the codec's clock dividers remain correct when a
file/stream has another sample rate. Mono output is used for the single speaker.
If codec setup fails, audio start requests fail while the rest of fOS remains usable.

Wi-Fi uses Arduino's ESP-Hosted support for the onboard C6. It requires a
compatible ESP-Hosted slave firmware on that C6. This package changes the P4
application; it does not silently reflash the C6. If the main UI/SD work but
ESP-Hosted fails to initialize, retain the Serial diagnostics for that separate
C6 compatibility check.

## UI updates

The complete new export lives in **`fOS_Waveshare_P4/ui/`**, next to the `.ino`.
All supplied export files are byte-identical **except `ui_events.c`**, which
connects the exported events to the real fOS functions.

1. Replace `ui/` with your new SquareLine export (LVGL 9.2.2, RGB565, 1024 x 600).
2. Merge your `ui_events.c` function bodies into the new file.
3. From the sketch directory run `python3 tools/update_ui_build.py` when exported
   source filenames or referenced fonts change. Running it after every export is fine.
4. Recompile in Arduino IDE.

`ui.h`, `lvgl/lvgl.h`, and `src/squareline_*` are separate compatibility/build
adapters. The duplicate exported `uic_Update` custom alias is renamed only
while compiling the StorageManager source. No screen .c/.h patch is required.

The new export does not include the existing App Store and Email designs.
Their retained, LVGL-9-adapted sources are under `native_ui/`, outside `ui/`.
They are instantiated through the existing fOS application functions. Native
full-screen containers use the P4 dimensions; existing 800 x 480 fAPP layouts
retain their own coordinates and can be redesigned independently for 1024 x 600.
Canvas allocation and keyboard bounds support the new resolution.

## Partitions and recovery

The two [partition tables](FIRMWARE_RECOVERY.md#partitionen-prüfen) in this repository differ. Both place `app0` at `0x10000` and reserve 1 MiB for `app1`.

| CSV file | Main slot | Recovery offset | SPIFFS offset and size |
| --- | --- | --- | --- |
| [Main sketch](../Waveshare_7%22_esp32p4/fOS4.x/partitions.csv) | 14.9375 MiB | `0xF00000` | `0x1000000` · 16 MiB |
| [Recovery sketch](../Waveshare_7%22_esp32p4/recovery/partitions.csv) | 25 MiB | `0x1910000` | `0x1A10000` · 5.9375 MiB |

**Check the partition table installed on the board before any manual recovery write.** Writing to the other layout’s address can overwrite the main app or data. An application OTA update leaves the partition table unchanged. A normal Arduino upload of the recovery sketch can replace your main application.

The built-in updater locates `app1` by label. Use the P4 [application index](../Waveshare_7%22_esp32p4/ota/fos-ota.index) and [recovery index](../Waveshare_7%22_esp32p4/update/fos-recovery.index) for this board. Keep the card accessible to fOS during the update.

## Checks after installation

Check display orientation, touch and microSD first. Then try Wi-Fi, playback and the GPIO52 button. Test [RTC battery retention](RTC.md) separately, with Wi-Fi off. See [validation](VALIDATION.md) for the distinction between file checks and hardware tests.

## Source references

- [ESP32-P4 VBAT limitations](https://docs.espressif.com/projects/esp-iot-solution/en/latest/low_power_solution/esp32p4_vbat.html).
- [Core 3.3.12 native USB HS implementation](https://github.com/espressif/arduino-esp32/blob/3.3.12/cores/esp32/esp32-hal-tinyusb.c).
- [Arduino SD-to-USB example](https://github.com/espressif/arduino-esp32/blob/3.3.12/libraries/SD_MMC/examples/SD2USBMSC/SD2USBMSC.ino).
- [Waveshare LCD-7B schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-7B/ESP32-P4-WIFI6-Touch-LCD-7B.pdf).
- [Waveshare Arduino profile](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-7B/tree/main/examples/arduino), commit `9fcd49a8c927a00f5583c22d568b3448addbe51c`.
- [ESP32-audioI2S 3.4.7](https://github.com/schreibfaul1/ESP32-audioI2S/tree/3.4.7), commit `59bf36b214580ad2d1157748cd0268c9376d6640`, license bundled.
- [LVGL 9.2.2](https://github.com/lvgl/lvgl/tree/v9.2.2), MIT license bundled.
