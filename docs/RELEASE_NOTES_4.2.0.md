# fOS 4.2.0

[Board-specific firmware and recovery](FIRMWARE_RECOVERY.md) · [App installation](APPS.md) · [Checksums and tests](VALIDATION.md)

## Added

- **[Clock 2.0.0](../apps/clock/2.0.0/clock)** runs as a shared fScript app. It includes a calendar, stopwatch and countdown with an app-local alarm. The clock on the home screen remains part of fOS.
- **[Photos 1.0.0](PHOTOS.md)** reads JPEG and BMP images from its own data folder and plays a slideshow on both displays. The Waveshare port adds a CSI camera option.
- **[Wired keyboards on Waveshare](WAVESHARE.md#external-usb-keyboard)** support German, US, UK and French layouts, lock LEDs and the Super key for returning Home.
- **fScript** gains calendar and roller methods, local and monotonic time functions, device identification, directory enumeration, image loading and camera controls. [English reference](FSCRIPT_FOSC_VM_MANUAL_EN.md) · [Deutsches Handbuch](FSCRIPT_FOSC_VM_HANDBUCH_DE.md)

## Changed

- E-Mail is the only built-in user app. Assign it directly in **App Store → Assign Apps**. Calculator, Radio, Weather, Text and Clock run from microSD.
- The launcher and App Store read `app.json`. Older apps that only provide `app.cfg` need a manifest. Existing Store updates preserve the app’s `appdata` folder. Back up user files before a manual migration.
- Both displays use updated SquareLine interfaces. Shared relative layouts adapt to both screen sizes. On Waveshare, wired keyboard and USB storage modes share a port and are mutually exclusive.

## Fixed

- App launches are queued until the LVGL click callback returns. Large manifest and layout buffers move off the loop stack. Waveshare uses a 16 KiB loop stack. The serial log reports minimum free stack after launch.
- Waveshare restores SD ownership callbacks and the USB storage overlay. Its [RTC recovery](RTC.md) checks retained time against a live counter. After counter loss the board needs a new time sync.
- The stopwatch and countdown use monotonic time so an NTP correction leaves elapsed time intact.
- Embedded Latin glyphs remove the external font include dependency. [Explicit Arduino prototypes](ARDUINO_AUTOPROTOTYPE_FIX_4.2.0.md) resolve declaration-order errors.

## Updating

On a configured device, open **Settings → Updater** and choose `fOS4.2.0.bin`. The two board images are different. Install Clock and Photos through the App Store after updating fOS. For a manual installation copy the entire inner app directory, including `clock/src/timer.mp3`. Reassign any old demo tiles.
