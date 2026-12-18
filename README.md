# fOS 4.2.0

**A touchscreen desktop for the 7-inch CrowPanel ESP32-S3 and Waveshare ESP32-P4.** Pick seven apps for your home screen, install more from the App Store, or build your own in fScript.

[Get started](#get-started) · [Explore the apps](#explore-the-apps) · [Features](#features) · [Board comparison](#board-comparison) · [Build an app](#build-an-app) · [Documentation](docs/INDEX.md) · [Release notes](docs/RELEASE_NOTES_4.2.0.md)

| [![Home screen with blue tiles](docs/images/home-blue.jpg)](docs/images/home-blue.jpg) | [![Home screen with golden yellow tiles](docs/images/home-yellow.jpg)](docs/images/home-yellow.jpg) | [![Home screen with green tiles](docs/images/home-green.jpg)](docs/images/home-green.jpg) |
| :---: | :---: | :---: |
| **Blue Theme** | **Orange Theme** | **Green Theme** |

Choose your theme in [Settings → Display](docs/SD_AND_CONFIGURATION.md#display-themes) and tap **Save**. **Orange Theme** appears golden yellow on the display.

## Get started

| Board and display | First install | OTA image |
| --- | --- | --- |
| **CrowPanel ESP32-S3**<br>800×480 | [S3 setup](docs/CROWPANEL.md) | [4.2.0 for S3](Crowpanel_7%22_esp32s3/ota/fOS4.2.0.bin) |
| **Waveshare ESP32-P4**<br>1024×600 | [P4 setup](docs/WAVESHARE.md) | [4.2.0 for P4](Waveshare_7%22_esp32p4/ota/fOS4.2.0.bin) |

**Already running fOS?** Back up your microSD card, connect to Wi-Fi and open **Settings → Updater**. Select `fOS4.2.0.bin` for your board. The two files share a name but target different chips. The updater handles the download and recovery restart. [Update procedure and partition layouts](docs/FIRMWARE_RECOVERY.md)

**First boot?** Follow the setup guide for your board, then insert a [FAT32 microSD card](docs/SD_AND_CONFIGURATION.md). Open **Settings → Connections** to join Wi-Fi. In **App Store**, download an app and use **Assign Apps** to choose its home screen position. You can also [copy apps directly to the card](docs/APPS.md#installation-von-der-sd-karte).

## Explore the apps

| [Clock](docs/APPS.md#clock) | [Weather](docs/APPS.md#weather) |
| :--- | :--- |
| [![Clock showing the time and a monthly calendar](docs/images/clock.jpg)](docs/images/clock.jpg) | [![Weather in London with temperature, humidity and daily forecasts](docs/images/weather.jpg)](docs/images/weather.jpg) |
| Browse the calendar, start a stopwatch or set a countdown with an alarm. | Search for a location and scroll through its forecast over Wi-Fi. |
| **[Radio](docs/FSCRIPT_RADIO_AUDIO.md)** | **[Photos](docs/PHOTOS.md)** |
| [![Radio app with a list of web stations and playback controls](docs/images/web-radio.jpg)](docs/images/web-radio.jpg) | [![Photos on Waveshare with a choice of photo library or live camera](docs/images/photos.jpg)](docs/images/photos.jpg) |
| Play files from microSD or switch to a web radio station. | Run a slideshow on either board. Waveshare also offers a CSI camera mode. |

## Features

### System and connectivity

Both boards support the following features in fOS 4.2.0.

| Feature | What you can do |
| --- | --- |
| [Home screen](docs/APPS.md) | Assign seven app tiles, launch apps by touch and enter text with the on-screen keyboard. |
| [Display and settings](docs/SD_AND_CONFIGURATION.md#display-themes) | Choose a theme, save brightness, set the time zone and check the board model and firmware version. |
| [Wi-Fi](docs/SD_AND_CONFIGURATION.md#connections) | Scan for networks, save multiple profiles, switch Wi-Fi on or off and reconnect automatically. |
| [Time](docs/SD_AND_CONFIGURATION.md) | Synchronize the system clock over Wi-Fi using NTP and display local time in the selected time zone. |
| [Storage](docs/SD_AND_CONFIGURATION.md) | Browse a FAT32 microSD card, create folders, check free space and confirm deletions. |
| [App Store](docs/APPS.md) | Install compatible versions, update apps and manage home screen assignments. Updates preserve each app’s `appdata` folder. Uninstalling an app removes its data. |
| [Firmware updates](docs/FIRMWARE_RECOVERY.md) | Download the board-specific OTA image to microSD. A separate recovery application installs the update. |
| [Credentials](docs/SD_AND_CONFIGURATION.md#email-setup) | Store Wi-Fi and email passwords with device-bound encryption. Re-enter them when moving the card to another board. |

### Apps on both boards

E-Mail is built in. The other apps run from microSD as fScript packages.

| App | Features |
| --- | --- |
| [Clock](docs/APPS.md#clock) | Local time, monthly calendar, stopwatch and countdown alarm. Time synchronization leaves elapsed durations unchanged. |
| [Text](docs/APPS.md#texteditor) | Open, edit and save text files in `/text` and its subfolders. |
| [Calculator and Drawing](docs/APPS.md#taschenrechner-und-zeichnen) | Use the touch keypad for calculations or draw directly on a canvas. |
| [Weather](docs/APPS.md#weather) | Search for a location, view current conditions and scroll through daily forecasts. |
| [Radio](docs/FSCRIPT_RADIO_AUDIO.md) | Browse music folders, play local files or internet stations, adjust volume and seek within local tracks. |
| [Photos](docs/PHOTOS.md) | Browse JPEG and BMP images or start a slideshow with five-second intervals. |
| [E-Mail](docs/SD_AND_CONFIGURATION.md#email-setup) | Receive messages via IMAP or POP3, send via SMTP over direct TLS and browse locally cached inbox and outgoing messages. |

**Offline use** includes editing text, calculating, drawing, browsing photos and playing local music. Weather, web radio, mail transfers, Store downloads and online firmware updates require a network connection.

### Board comparison

| Feature | CrowPanel ESP32-S3 | Waveshare ESP32-P4 |
| --- | --- | --- |
| Display and graphics | 800×480 · LVGL 8.3.11 | 1024×600 · LVGL 9.2.2 |
| Display button | GPIO38 | GPIO52 |
| [Keyboard](docs/WAVESHARE.md#external-usb-keyboard) | On-screen | On-screen and USB-A HID with German, US, UK and French layouts, lock LEDs and Super-to-Home |
| [USB storage](docs/WAVESHARE.md#usb-storage-of-the-microsd-card) | Unavailable | Mount the microSD card on a computer. Local SD access pauses while the computer owns the card. |
| [Photos](docs/PHOTOS.md) | Library and slideshow | Library, slideshow, live preview and capture with a compatible CSI camera |
| [Time after restart](docs/RTC.md) | NTP over Wi-Fi | NTP plus offline restoration if the battery-backed RTC counter and saved time reference survive |
| [Battery backup sleep](docs/RTC.md) | Unavailable | Hold BOOT (GPIO0) for three seconds and release to request VBAT deep sleep. Verify retention on your board. |
| [Flash partitions](docs/FIRMWARE_RECOVERY.md#partitionen-prüfen) | Main sketch reserves 512 KiB for recovery | 32 MiB flash with 1 MiB for recovery. The main and recovery sketches specify different offsets. |

On both boards, press the display button briefly to toggle the screen. A long press requests light sleep when running tasks allow it. On Waveshare, USB keyboard and USB storage share one port and operate one at a time.

### fScript development

- **[Runtime](docs/FSCRIPT_FOSC_VM_MANUAL_EN.md)** — Compile app logic to bytecode for the fOS virtual machine. Handle touch events, timers, HTTP requests, JSON responses, files and audio.
- **[Responsive layouts](docs/UI_LAYOUTS.md)** — Use one `layout.ui` for both displays, including nested dialogs, keyboards and canvases.
- **[Permissions](docs/APP_RUNTIME.md)** — Grant read and write access separately for each app and folder. The `/system` directory stays protected.
- **[Development tools](docs/VS_CODE_FSCRIPT.md)** — Use syntax highlighting and completions in VS Code, check and compile with fosc, and preview both screen sizes with fosrun.

## Build an app

Start with the [counter example](docs/examples/counter). Its button calls an event handler in [main.fscript](docs/examples/counter/main.fscript) and updates a label defined in [layout.ui](docs/examples/counter/layout.ui).

```fscript
on btn_add.click
  counter = counter + 1
  show_counter()
end
```

Compile with **fosc**, then use **fosrun** to preview both screen sizes on your computer. Copy the complete app folder to `/apps` on the card. fOS 4.2.0 reads `app.json` for permissions and metadata. App Store updates keep each app’s [data folder](docs/APP_RUNTIME.md).

[Compiler and preview](docs/FOSC_FOSRUN.md) · [VS Code](docs/VS_CODE_FSCRIPT.md) · [fScript manual (EN)](docs/FSCRIPT_FOSC_VM_MANUAL_EN.md) · [Handbuch (DE)](docs/FSCRIPT_FOSC_VM_HANDBUCH_DE.md)

---

[All guides](docs/INDEX.md) · [Firmware checksums](docs/VALIDATION.md) · [Security](SECURITY.md) · [GPLv3](LICENSE)
