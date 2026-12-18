# microSD and settings

Open the gear icon on the home screen. **Settings** shows your model and firmware version, plus shortcuts to network, display, time, storage, apps and updates.

| Settings | Storage |
| --- | --- |
| ![Settings on the ESP32-P4 showing fOS 4.2.0 with the chip ID redacted](images/settings.jpg) | ![Storage browser showing SD folders and available capacity](images/storage.jpg) |
| Use **Updater** for [firmware](FIRMWARE_RECOVERY.md) or **App Store** for [apps](APPS.md). | Open a folder to browse it. Check the selection before confirming **Delete**. |

## Display themes

Open **Settings → Display**, adjust **Brightness**, pick a theme from the dropdown and tap **Save**. The three photos show the same home screen with different accent colors. The golden yellow tiles correspond to **Orange Theme** in the menu.

| [![Home screen with blue tiles](images/home-blue.jpg)](images/home-blue.jpg) | [![Home screen with golden yellow tiles](images/home-yellow.jpg)](images/home-yellow.jpg) | [![Home screen with green tiles](images/home-green.jpg)](images/home-green.jpg) |
| :---: | :---: | :---: |
| **Blue Theme** | **Orange Theme** | **Green Theme** |

| Display | Time Zone |
| --- | --- |
| ![Brightness slider and theme selector with Green Theme selected](images/display-settings.jpg) | ![Time Zone list with UTC selected and Europe/Berlin available](images/time-zone.jpg) |
| fOS saves the theme and brightness on the card. | Choose your region and tap **Save**. Europe/Berlin follows local daylight saving time. |

## Connections

Open **Settings → Connections**. Enable **WiFi**, select a network, enter its password and tap **Save**. Wi-Fi provides time synchronization and access to online services.

<p align="center"><img src="images/connections-settings.jpg" width="560" alt="Waveshare connection settings showing Wi-Fi, keyboard and USB storage"></p>

The keyboard and USB storage switches are specific to [Waveshare](WAVESHARE.md#external-usb-keyboard). While a computer owns the SD card, local file access pauses. Eject the drive on the computer before returning it to fOS.

## Required format

* FAT32
* MBR partition table recommended

Avoid exFAT and NTFS.

fOS creates missing system folders at startup. Create user folders as needed.

### Folders for apps and user files

```
/apps
/email/inbox
/email/outgoing
/text
/music/files
/music/webradio
/system
/system/email
```

Example web radio file:

`/music/webradio/webradio.txt`

```
Station Name|https://stream-url.example
```

Example:

```
SomaFM Groove Salad|http://ice1.somafm.com/groovesalad-128-mp3
ByteFM|https://stream.byte.fm/stream/bytefm_www
```

### Settings and temporary updates managed by fOS

```
/system/wifi/wlans.txt
/system/timezone/timezone.txt
/system/display/brightness.txt
/system/display/theme.txt
/system/email/login.txt
/system/update/update.bin
/system/update/recovery.bin
```

---

## Email setup

E-Mail is built in. It uses `/email/inbox`, `/email/outgoing` and `/system/email`.

Create the following account file on the SD card:

```text
/system/email/login.txt
```

Recommended IMAP configuration:

```ini
protocol=imap
email=your-address@example.com
user=your-login-name
password=your-password
imap_server=imap.example.com
imap_port=993
imap_ssl=true
imap_folder=INBOX
smtp_server=smtp.example.com
smtp_port=465
smtp_ssl=true
from_email=your-address@example.com
reply_to=your-address@example.com
sender_name=fOS
```

For POP3 reception, use:

```ini
protocol=pop3
pop3_server=pop3.example.com
pop3_port=995
pop3_ssl=true
```

The remaining account and SMTP values are the same as in the IMAP example.

Important notes:

* SMTP sending in this release requires direct SSL/TLS, normally on port 465.
* STARTTLS on port 587 is not supported by this build.
* `from_email` must be a real address authorized for the configured SMTP
  account or domain. A technical mail-server hostname can be rejected by DMARC
  checks.
* On the first load, fOS automatically replaces a plain-text `password` value
  with an `enc:v1:...` value encrypted for this ESP32. Newly saved Wi-Fi
  passwords are encrypted immediately as well.
* Encryption uses AES-256-GCM. The device key is derived from a random secret in
  the ESP32's internal NVS and the chip's eFuse MAC, so moving the SD card to a
  different ESP32 does not expose or decrypt the passwords.
* Do not edit an `enc:v1:...` value. To change a password, enter the new value in
  plain text once; fOS encrypts it automatically on the next load.
* Erasing the ESP32's NVS or replacing the board destroys access to existing
  encrypted SD credentials. In that case, enter the passwords again.
* For protection against a physical readout of the ESP32's internal flash,
  enable ESP32 Flash Encryption/NVS Encryption for a production device. The
  device binding described here primarily protects a removed or copied SD card.
* A dedicated email app password is still recommended when supported by the
  mail provider.
* Wi-Fi and valid system time are required for mail transfer.

---

## SD app format

Each application is stored inside:

```
/apps/<app_name>/
```

and must contain a valid `app.json` manifest:

```json
{
  "id": "devmicro.example",
  "name": "Display Name",
  "version": "1.0.0",
  "min_fos": "4.2.0",
  "type": "ui",
  "icon": "APP",
  "layout": "layout.ui",
  "executable": "main.fapp",
  "scrollable": false,
  "permissions": ["ui"]
}
```

UI-only apps may omit the bytecode file. Text-only apps may specify
`"type": "text"`, `"content": "book.txt"` and `"scrollable": true`.
The old `app.cfg` format is no longer supported. Existing appdata and slot
assignments are not deleted. Native E-Mail is registered by the firmware and
requires neither an app folder nor a manifest. See the fScript manual for all
manifest fields and permissions.

---

## layout.ui

Example:

```
type=label;id=lbl_title;x=40;y=40;w=720;h=40;text=Hello
type=button;id=btn_start;x=40;y=100;w=240;h=70;text=Start;bg=0x2095F6;fg=0xFFFFFF
type=textarea;x=40;y=190;w=420;h=140;text=Line1\nLine2
type=switch;x=500;y=120;value=true
type=checkbox;x=500;y=180;text=Option;value=false
type=panel;x=20;y=20;w=760;h=430;bg=0xF2F2F2
```

Theme-aware color values are also supported:

```
bg=theme
bg=surface
fg=contrast
```

If `bg` is omitted for `button`, `panel`, `textarea`, `switch`, or `checkbox`, the default background stays black (`0x000000`).

See [the layout reference](UI_LAYOUTS.md) and [fScript manual](FSCRIPT_FOSC_VM_MANUAL_EN.md) for supported widgets, including calendars, canvases and tabs.

Additional optional fields include `font=20|24|40`, `align=left|center|right`,
`hidden=true`, `radius=`, `border=`, `placeholder=`, `parent=` and `target=`.
`parent` can place an element inside a previously declared panel; `target`
connects a keyboard to a previously declared textarea.
When the target textarea is touched or focused, fOS makes the connected
keyboard visible and moves it to the foreground. Scripts can still control the
keyboard explicitly with `keyboard_id.hidden`.

The optional `id` field makes an element addressable by fScript code.
At runtime, textual IDs are not retained. Named objects receive compact numeric
IDs in declaration order. Elements without `id` remain compatible UI-only
elements and consume no registry entry.

---

# Troubleshooting

## SD card not detected

* Format as FAT32.
* Check SD wiring.
* On CrowPanel check `SD_CS`. On Waveshare check SD_MMC and disable USB storage.

## Apps not visible

* Ensure every app has a valid `app.json`.
* Store apps inside `/apps`.
* The home screen has seven app slots. Use **App Store → Assign Apps** to change them.

## Audio files missing

Place music files inside:

```
/music/files
```

## Web radio stations missing

Verify:

```
/music/webradio/webradio.txt
```

Format:

```
Station|URL
```

## Weather unavailable

* Connect to Wi-Fi.
* Verify internet connectivity.
* Restart the Weather app.

## Email account not loaded

* Verify that `/system/email/login.txt` exists.
* Check that `email`, `user`, `password`, the selected incoming server, and
  `smtp_server` are present.
* Use `protocol=imap` or `protocol=pop3`.

## Email sending fails

* Verify Wi-Fi connectivity and the system time.
* Use the provider's direct SSL/TLS SMTP endpoint, normally port 465.
* Set `smtp_ssl=true`.
* Ensure `from_email` is authorized for the SMTP account and domain.
* Check the Serial Monitor for `[EMAIL]` diagnostics.

## Email body is empty

Open the Email application with Wi-Fi enabled. Cached entries without a usable
body are fetched again automatically. Very large messages can exceed the
embedded mail buffer; plain-text messages and compact HTML messages work best.

## OTA list appears slowly

OTA loading runs asynchronously.

OTA and the official App Store use compact index files instead of repeatedly
listing GitHub directories through the REST API. See [repository indexes](GITHUB.md) for the files used by each board.

Check the Serial Monitor for `[OTA]` messages.

## GPIO38 button not working

* Connect the button between `GPIO38` and `GND`.
* Open the Serial Monitor.
* Verify GPIO state changes.

## Device restarts after Light Sleep

Some CrowPanel revisions reset when waking from Light Sleep.

Short press remains the recommended and most reliable display-off mode.

---
