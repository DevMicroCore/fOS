# fOS 4.2.0 · Firmware und Recovery

**Für eine Erstinstallation** folge der Anleitung für [CrowPanel](CROWPANEL.md) oder [Waveshare](WAVESHARE.md). Die OTA-Datei enthält nur die Hauptanwendung. Auf einem leeren Board fehlen noch Bootloader und Partitionstabelle.

## Update auf einem eingerichteten Gerät

1. Sichere die SD-Karte. Prüfe in **Settings** das Boardmodell und die installierte Version. Beim Waveshare muss die SD-Karte für fOS verfügbar sein. Wirf ein aktives USB-Laufwerk am Computer aus und deaktiviere die USB-Freigabe.
2. Verbinde das Gerät mit WLAN und öffne **Settings → Updater**. Wähle `fOS4.2.0.bin`.
3. Tippe auf **Install**. Lass Stromversorgung und SD-Karte bis zum Abschluss der Neustarts angeschlossen.
4. Öffne wieder **Settings** und kontrolliere unter **Software information** die fOS-Version.

| Vor dem Start | Nach dem Neustart |
| --- | --- |
| ![Updater mit ausgewählter fOS4.2.0.bin und Install-Taste](images/updater.jpg) | ![Waveshare mit ESP32-P4 und fOS 4.2.0, Chip-ID geschwärzt](images/settings.jpg) |

## Dateien je Board

Beide Hauptanwendungen heißen gleich. Wähle beim manuellen Download das Verzeichnis des richtigen Chips. Die Indizes enthalten Dateinamen und Größen in Byte. Die [SHA-256-Prüfsummen](VALIDATION.md) sind separat aufgeführt.

| Board | Hauptanwendung für app0 | Recovery für app1 |
| --- | --- | --- |
| CrowPanel ESP32-S3 | [fOS4.2.0.bin](../Crowpanel_7%22_esp32s3/ota/fOS4.2.0.bin) · [Index](../Crowpanel_7%22_esp32s3/ota/fos-ota.index) | [recovery.ino.bin](../Crowpanel_7%22_esp32s3/update/recovery.ino.bin) · [Index](../Crowpanel_7%22_esp32s3/update/fos-recovery.index) |
| Waveshare ESP32-P4 | [fOS4.2.0.bin](../Waveshare_7%22_esp32p4/ota/fOS4.2.0.bin) · [Index](../Waveshare_7%22_esp32p4/ota/fos-ota.index) | [recovery.ino.bin](../Waveshare_7%22_esp32p4/update/recovery.ino.bin) · [Index](../Waveshare_7%22_esp32p4/update/fos-recovery.index) |

Der Updater lädt Hauptanwendung und Recovery auf die SD-Karte, prüft die Images und schreibt die Recovery in `app1`. Nach dem Neustart überträgt die Recovery die Hauptanwendung in `app0`. Die Partitionstabelle auf dem Board bleibt dabei erhalten.

## Partitionen prüfen

| Tabelle im Repository | app0 · Start / Größe | app1 · Start / Größe |
| --- | --- | --- |
| [CrowPanel · Hauptsketch](../Crowpanel_7%22_esp32s3/fOS4.0/partitions.csv) | `0x10000` / `0x2D0000` | `0x2E0000` / `0x080000` |
| [Waveshare · Hauptsketch](../Waveshare_7%22_esp32p4/fOS4.x/partitions.csv) | `0x10000` / `0xEF0000` | `0xF00000` / `0x100000` |
| [Waveshare · Recovery-Sketch](../Waveshare_7%22_esp32p4/recovery/partitions.csv) | `0x10000` / `0x1900000` | `0x1910000` / `0x100000` |

> **Achtung beim manuellen Flashen des Waveshare.** Die beiden CSV-Dateien unterscheiden sich. Maßgeblich ist die Partitionstabelle auf dem Gerät. Prüfe dort die tatsächliche Adresse von `app1`. Die jeweils andere Adresse kann innerhalb von `app0` oder SPIFFS liegen. Bei unbekannter Belegung keine Recovery an eine feste Adresse schreiben.

Die normale Upload-Funktion der Arduino IDE ist für den Hauptsketch vorgesehen. Ein gewöhnlicher Upload des Recovery-Sketches kann die Hauptanwendung überschreiben. Für ein bereits in der Recovery festhängendes CrowPanel siehe [Wiederherstellung über USB](../Crowpanel_7%22_esp32s3/recovery/RECOVERY_FLASHING.md).

[Indizes und Veröffentlichung](GITHUB.md) · [Zur Übersicht](INDEX.md)
