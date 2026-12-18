# GitHub · Pakete und Indizes

Die Firmware bezieht die Listen aus dem Branch [main](https://github.com/DevMicroCore/fOS/tree/main). Die Pfade in der folgenden Tabelle beginnen im Repository-Hauptverzeichnis.

| Bereich | Paketverzeichnis | Index |
| --- | --- | --- |
| App Store | [apps](../apps) | [fos-appstore.index](../apps/fos-appstore.index) |
| CrowPanel · fOS | [ota](../Crowpanel_7%22_esp32s3/ota) | [fos-ota.index](../Crowpanel_7%22_esp32s3/ota/fos-ota.index) |
| CrowPanel · Recovery | [update](../Crowpanel_7%22_esp32s3/update) | [fos-recovery.index](../Crowpanel_7%22_esp32s3/update/fos-recovery.index) |
| Waveshare · fOS | [ota](../Waveshare_7%22_esp32p4/ota) | [fos-ota.index](../Waveshare_7%22_esp32p4/ota/fos-ota.index) |
| Waveshare · Recovery | [update](../Waveshare_7%22_esp32p4/update) | [fos-recovery.index](../Waveshare_7%22_esp32p4/update/fos-recovery.index) |

## Apps veröffentlichen

Ein App-Paket liegt in `apps/<Name>/<Version>/<Name>/`. Vergleiche den Ordnernamen, die Version und `min_fos` im Manifest mit dem Katalog. Eine neue Fassung bekommt einen eigenen Versionsordner. Bereits veröffentlichte Pakete können Dateien für ältere fOS-Versionen enthalten. fOS 4.2.0 liest nur `app.json` als Manifest.

Der App-Index enthält je Version einen `A`-Eintrag mit dem relativen Paketpfad sowie `F`-Einträge für die einzelnen Dateien. Auch eine README innerhalb eines versionierten Pakets kann zur Downloadgröße zählen. Lege allgemeine Anleitungen und Fotos unter `docs/` ab.

## Firmware veröffentlichen

1. Prüfe Zielchip und Größe der neuen Anwendungsdatei gegen die [Partitionstabelle des Boards](FIRMWARE_RECOVERY.md#partitionen-prüfen).
2. Aktualisiere den zugehörigen Index. Nach `FOS_OTA_INDEX_V1` folgt je Zeile der Dateiname, ein Tabulator und die Größe in Byte. Die SHA-256-Werte stehen separat in den [Prüfnachweisen](VALIDATION.md).
3. Falls du den separaten Indexgenerator verwendest, rufe ihn aus dem Repository-Hauptverzeichnis mit `python3 /pfad/zu/generate_repository_indexes.py .` auf. Prüfe anschließend die Änderungen beider OTA-Listen und des App-Katalogs.
4. Übernimm Paket und passenden Index gemeinsam. Kontrolliere die Dateien in `main`, bevor du die Version in der Dokumentation als verfügbar ausweist.

Ein lokales Arbeitsverzeichnis namens `github_repository_files` kann ältere Stände enthalten. Für die Verfügbarkeit auf dem Gerät zählen die veröffentlichten Indizes und die darin genannten Dateien.
