# CrowPanel 7″ · ESP32-S3

Das CrowPanel verwendet 800 × 480 Pixel und LVGL 8.3.11. Der Ordnername `fOS4.0` bleibt innerhalb der 4.x-Reihe erhalten. Die [Versionsdatei](../Crowpanel_7%22_esp32s3/fOS4.0/src/core/FOSVersion.h) enthält die tatsächliche Firmwareversion.

**Wenn fOS bereits läuft**, öffne [Settings → Updater](FIRMWARE_RECOVERY.md). Für ein neues Board oder einen eigenen Build folge den nächsten Schritten.

## Erstinstallation mit der Arduino IDE

1. Kopiere den vollständigen [Sketchordner fOS4.0](../Crowpanel_7%22_esp32s3/fOS4.0) und öffne darin [fOS4.0.ino](../Crowpanel_7%22_esp32s3/fOS4.0/fOS4.0.ino).
2. Wähle das passende ESP32-S3-Profil mit **OPI PSRAM** und der Flashgröße deines Boards. Verwende Arduino-ESP32 **3.3.12**, LVGL **8.3.11**, LovyanGFX **1.2.29** und ESP32-audioI2S **3.4.7**. Vergleiche deine LVGL-Konfiguration mit der [Projektvorlage](../Crowpanel_7%22_esp32s3/libraries/lv_conf.h).
3. Verwende die [partitions.csv des Hauptsketches](../Crowpanel_7%22_esp32s3/fOS4.0/partitions.csv). Sie reserviert `0x2D0000` Byte für fOS und `0x080000` Byte für die Recovery. Die separate Datei `partitions_ota_recovery.csv` hat andere Grenzen.
4. Kompiliere den Hauptsketch und lade ihn über USB hoch. Lege eine [FAT32-Karte](SD_AND_CONFIGURATION.md) ein und installiere die [erste App](APPS.md).

## Bedienung und Fehlersuche

- Ein kurzer Druck auf den Taster an **GPIO38** schaltet die Anzeige aus oder wieder ein. Langes Drücken fordert Light Sleep an. Das Aufwachen hängt von der Boardrevision ab.
- Die Bildschirmtastatur steht in Textfeldern zur Verfügung. USB-Tastatur, USB-Kartenfreigabe und CSI-Kamera sind Funktionen des [Waveshare-Ports](WAVESHARE.md).
- Bei Problemen mit dem Download helfen die [App-Store-Diagnosen](CROWPANEL_APPSTORE_HTTPS_411.md). Bei einem unterbrochenen Firmwarewechsel siehe [Recovery](../Crowpanel_7%22_esp32s3/recovery/RECOVERY_FLASHING.md).

## Relative App-Layouts

Die Positions- und Größenangaben in `layout.ui` beziehen sich auf die Inhaltsfläche des Elternelements. Bei 800 Pixeln Inhaltsbreite ergeben `w=85%` genau 680 Pixel. Bei verschachtelten Elementen zählt die innere Fläche des jeweiligen Panels. Beim Start einer App zeigt der serielle Monitor die verwendete Größe an.

```text
[FAPP-LAYOUT] Relative units enabled; viewport=800x480
```

[Layouts für beide Displays](UI_LAYOUTS.md) · [Prüfergebnisse](VALIDATION.md) · [Übersicht](INDEX.md)
