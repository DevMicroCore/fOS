# fOS 4.2.0 · Prüfsummen und Tests

Am 18. Dezember 2026 wurde der [Repository-Stand deb2e978](https://github.com/DevMicroCore/fOS/tree/deb2e978c94c1de015c6cd609c5671b448841770) vom 16. Dezember 2026 geprüft. Die folgenden Werte gelten für die Dateien dieses Stands. Die Namen der beiden OTA-Dateien sind identisch.

## Firmware

| Datei | Byte | SHA-256 |
| --- | ---: | --- |
| [S3 · fOS 4.2.0](../Crowpanel_7%22_esp32s3/ota/fOS4.2.0.bin) | 2 838 080 | `5fe6299fd5e5afc59d9c87650dd063d155f6d5fb82513ddf8c9305d6e383c9a4` |
| [P4 · fOS 4.2.0](../Waveshare_7%22_esp32p4/ota/fOS4.2.0.bin) | 3 909 232 | `63f033977012c76b0c1f3e680fb8c059819488d97721f1960c261c2c5c1e04f8` |
| [S3 · Recovery](../Crowpanel_7%22_esp32s3/update/recovery.ino.bin) | 431 120 | `7d4946e74e89a2f02cddab0806a75aa098eddad5a693f78dc38bee3be629e429` |
| [P4 · Recovery](../Waveshare_7%22_esp32p4/update/recovery.ino.bin) | 667 136 | `37f802a7c53d5a431f364a823ae3a54f7ec9c36a956c44d8584007e2f9c5e082` |

Die Dateigrößen stimmen mit den jeweiligen OTA- und Recovery-Indizes überein. Geprüft wurden auch die Git-Objekt-IDs, das ESP-Image-Kennbyte, die Chipkennung im Header und der angehängte SHA-256-Wert über die Image-Daten. Beide Hauptanwendungen enthalten die Zeichenfolge `4.2.0`.

Die Tabelle enthält jeweils den Hash der **vollständigen Datei**. Unter macOS lässt er sich im Downloadordner mit `shasum -a 256 fOS4.2.0.bin` ermitteln. Die Indizes selbst listen Namen und Größen.

## fScript auf dem Rechner

- [fosc und fosrun](FOSC_FOSRUN.md) aus den Repository-Quellen mit Make und einem C++17-Compiler gebaut. Der Test `make fosrun_smoke_test` lieferte `Count: 1`.
- `fosc check` mit dem zugehörigen Layout und `fosc verify` mit dem veröffentlichten Bytecode waren für Calculator 2.0.1, Clock 2.0.0, Photos 1.0.0, Radio 2.0.0, Text 2.0.0 und Weather 2.0.1 erfolgreich.
- Das [Zählerbeispiel](examples/counter) zeigte nach `btn_add.click` in beiden Vorschaugrößen (800 × 480 und 1024 × 600) den Text `Count: 1`.

## Grenzen der Prüfung

Diese Prüfungen belegen die Zuordnung der Dateien und die genannten Tests am Rechner. Die Firmware wurde dafür nicht neu kompiliert. Offen bleiben ein vollständiger OTA-Durchlauf an beiden Boards sowie Tests von Kamera, USB und RTC-Batteriepufferung an der jeweiligen Hardware. Vor manuellen Flash-Vorgängen die [abweichenden P4-Tabellen](FIRMWARE_RECOVERY.md#partitionen-prüfen) beachten.

## Frühere Entwicklungsprüfungen

Die folgenden Einträge stammen aus früheren Entwicklungsständen. Sie dokumentieren die damals ausgeführten Tests.

## Handbuch-Abgleich vom 21.10.2026

- Deutsch- und Englisch-Handbuch anhand Compiler, Semantikprüfung, Firmware-
  Layout-Loader, UI-Adapter, Storage-Policy und Runtime überarbeitet.
- Vollständige Inventare abgeglichen: 35 native Funktionen, 16 UI-Methoden-IDs,
  6 Eigenschaften, 14 Ereignis-IDs und 13 UI-Typen.
- Relative Layouts, Pointer-Snapshots, Canvas, Slider, Tabviews, Audio und
  Konfigurationsdateien in die Hauptreferenz integriert.
- Zählerbeispiel aus beiden Handbüchern geprüft, kompiliert, bytecode-verifiziert
  und bei 800x480 sowie 1024x600 ausgeführt: Ergebnis `Count: 1`.
- Canvas-Beispiel aus beiden Handbüchern kompiliert/verifiziert und bei beiden
  Displaygrößen in fosrun gestartet.
- Sechs mitgelieferte fScript-Apps neu in temporäre Ausgaben kompiliert und
  verifiziert; die vorhandenen App-Dateien bleiben dabei unverändert.
- `make test` bestanden: SD-Ordnerrechte, Lexer, Parser, Semantik, Compiler,
  Optimierer/Verifier, Embedded-Loader, Runtime/Manifest und native APIs sowie
  fosrun-/Browser-/Rechner-Smoke-Tests.
- Kein neuer Board-Firmwarebuild und kein Hardwaretest erforderlich oder
  durchgeführt; nur Dokumentation und das neue Dokumentationsbeispiel geändert.

## Additional source fix for 4.2.0 (15 November 2026): fApp launch stack

- Addressed a reported Waveshare `loopTask` stack protection fault during
  fScript launch by deferring LVGL callback work and moving large manifest and
  layout scratch buffers to dynamically managed memory; P4 loop stack now 16 KiB.
- Executed `ctest` in the host fosc build: **9/9 tests passed**.
- Executed `test_appstore_appdata.py`, `test_appstore_async.py`,
  `test_clock_fscript_420.py`, `test_native_app_cleanup.py`,
  `test_crowpanel_ram_tls_fix.py` and `test_fapp_launch_stack.py`: passed.
- Verified Clock bytecode and executed `fosrun` at 800×480 and 1024×600.
