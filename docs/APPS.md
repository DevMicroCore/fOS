# Apps auf der SD-Karte

Den gewünschten Ordner aus `apps` nach `/apps` auf die SD kopieren. Die
enthaltenen `main.fapp`-Dateien sind fertig kompiliert; ein eigener Build ist
nur nach Änderungen an `main.fscript` nötig. Eigene `appdata`-Ordner beibehalten.

Relative Layouts: [UI_LAYOUTS.md](UI_LAYOUTS.md). Ordnerrechte und Updates:
[APP_RUNTIME.md](APP_RUNTIME.md). Compiler: [FOSC_FOSRUN.md](FOSC_FOSRUN.md).

| Ordner | Funktion |
| --- | --- |
| `fscript_calculator` | Taschenrechner |
| `fscript_counter` | Zähler |
| `fscript_drawing` | Zeichnen über Touch |
| `fscript_weather` | Wetter und Standortsuche; WLAN erforderlich |
| `clock` | Uhr, Monatskalender, Stoppuhr und Countdown; eigener Alarmton in `src/timer.mp3`, erfordert fOS 4.2.0 |
| `radio` | fScript-Radio mit lokalen Dateien und Webradio |
| `text` | Texteditor mit Zugriff auf `/text` |
| `button_demo`, `hello_fos`, `ui_demo` | UI-Beispiele |
| weitere Demo-Ordner | UI- und Textbeispiele ohne fest einprogrammierte App-Logik |

## Native Anwendungen entfernt

Die E-Mail-App (`type=email`) bleibt als einzige native Anwendung erhalten.
Die zuvor fest codierten Calculator-, Radio-, Wetter- und Texteditor-Oberflächen
sowie die zugehörige Logik und der native Button-Demo-Renderer wurden in
**beiden** Hauptsketches entfernt. fScript-Laufzeit, AppContent, System-UI,
AppStore, Dateimanager, Einstellungen, Themen und Audio-/HTTP-APIs bleiben.
Die nicht mehr lauffähigen Demo-Einträge `calculator_demo`, `radio_demo` und
`weather_demo` sind nicht mehr Teil der Auslieferung.

Ältere SD-Installationen mit `type=calculator`, `type=radio`, `type=weather`
oder `type=sd` auf eine entsprechende aktuelle fScript-App umstellen; eigene
Dateien und `appdata` dabei nicht überschreiben.

## Clock (fScript, fOS 4.2.0)

Die bisher fest einprogrammierte Clock-App wurde vollständig in `apps/clock`
übertragen. `layout.ui` verwendet prozentuale Positionen und Abmessungen, auch
innerhalb der Registerkarten und des Timer-Panels, für CrowPanel (800×480) und
Waveshare (1024×600). Die Schriftgrößen entsprechen den bisherigen LVGL-Fonts;
Schriftgrößen selbst sind nicht prozentbasiert.

Die App umfasst drei Registerkarten: **Current Time** mit Uhrzeit, navigierbarem
Monatskalender und Markierung des heutigen Tages; **Stopwatch** mit Start/Pause
und Reset; **Timer** mit Stunden-/Minuten-/Sekunden-Rollern, Start/Stop,
Reset und Klingelton bei Ablauf. Timer und Stoppuhr nutzen einen monotonen
Millisekundenzähler und reagieren deshalb nicht auf NTP-Korrekturen.

Der Klingelton gehört ausdrücklich zur App selbst:

```text
/apps/clock/src/timer.mp3
```

Im fScript-Quelltext lautet der Aufruf `audio_play("./src/timer.mp3")`.
Er benötigt nur die App-Berechtigung `audio`; der Ordner `/system` wird
nicht verwendet. Zum Ändern des Tons dieselbe Datei in der App ersetzen.

Die App (`app.json`, `layout.ui`, `main.fapp`, `main.fscript` und
`src/timer.mp3`) als vollständigen Ordner `/apps/clock` auf die SD-Karte
kopieren. fOS 4.2.0 auf dem jeweiligen Gerät zuvor aus den Quelltexten
kompilieren und flashen: ältere Firmwares kennen die neuen Befehle nicht.

```sh
./build/fosc check apps/clock/main.fscript --ui apps/clock/layout.ui
./build/fosc build apps/clock/main.fscript --ui apps/clock/layout.ui -o apps/clock/main.fapp
./build/fosc verify apps/clock/main.fapp
./build/fosrun apps/clock/main.fapp --ui apps/clock/layout.ui --size 800x480
./build/fosrun apps/clock/main.fapp --ui apps/clock/layout.ui --size 1024x600
```

Die Befehle aus dem Projekt-Hauptordner mit der zuvor gebauten Toolchain
`fScript_Development_Environment/fosc/build/` ausführen bzw. `./build/` durch
diesen vollständigen Pfad ersetzen. Die Desktop-Vorschau simuliert das
LVGL-Layout und den Ton, ist aber kein vollständiger Hardwaretest.

## Taschenrechner und Zeichnen

Der Taschenrechner liegt einschließlich Quellcode und kompiliertem Programm
unter `apps/fscript_calculator`. Die Zeichen-App nutzt `canvas`,
`pointer_down`, `pointer_move`, `pointer_up`, `event_x()` und `event_y()`.
Ihr Zeichenpuffer wird während der laufenden App im PSRAM gehalten.

## Radio

Die fScript-Radio-App liegt unter `apps/radio` und verwendet `type=ui`.
Datei-Player und Webradio haben getrennte Tabs; Start/Stopp, Lautstärke,
Unterordnernavigation, Fortschritt und lokales Spulen sind enthalten.
Der alte native Radio-Eintrag `radio_demo` wurde entfernt. Nur die fScript-Radio-App wird ausgeliefert.

| Inhalt | SD-Pfad |
| --- | --- |
| Musikdateien und Unterordner | `/music/files` |
| Senderliste | `/music/webradio/webradio.txt` |

Die Senderliste verwendet pro Zeile `Name|URL`. Vorhandene Musik und
Senderkonfiguration beim Kopieren der Apps beibehalten. Die Radio-App hat die
eigene App-Version 2.0.2; das System bleibt fOS 4.1.0.
[Bedienung und Audio-/UI-APIs](FSCRIPT_RADIO_AUDIO.md).

## Texteditor

- `Open New File` leert den Editor und behält den bisherigen Dateinamen.
- `Save as . . .` öffnet Dateinamenfeld und Tastatur. Eine fehlende `.txt`-Endung
  wird ergänzt; vorhandene Dateien werden überschrieben. Unterordner innerhalb
  von `/text` können beim Speichern angelegt werden.
- `Open file` zeigt Ordner vor Dateien und `..` zum übergeordneten Verzeichnis.
  Der Browser bleibt auf `/text` begrenzt. Erfolgreiches Laden schließt den Dialog.
- `Cancel` schließt den Dialog und führt die Tastatur zum Editor zurück.
- Die App verwendet weiterhin die Dateien unter `/text`; der alte native Texteditor wurde aus der Firmware entfernt.

Die Rechte stehen in `app.json`:

```json
"permissions": ["ui", "storage.read:/text", "storage.write:/text"]
```

Textarea-Dateimethoden laden bis 4000 Byte; größere Texte werden mit
`[Datei gekuerzt]` markiert. Verzeichnislisten können bis zu 16384 Byte an
Optionsnamen aufnehmen und beachten die Manifest-Leserechte.

## Eigene Änderungen kompilieren

Zuerst fosc wie in [FOSC_FOSRUN.md](FOSC_FOSRUN.md) bauen. Danach beispielsweise
im Projekt-Hauptordner die Wetter-App neu erzeugen und verifizieren:

```sh
fScript_Development_Environment/fosc/build/fosc build apps/fscript_weather/main.fscript --ui apps/fscript_weather/layout.ui -o apps/fscript_weather/main.fapp
fScript_Development_Environment/fosc/build/fosc verify apps/fscript_weather/main.fapp
```

Die Wetter-App benötigt WLAN für Standortsuche und Wetterdaten.

### Photos and device/image APIs

Photos 1.0.0 adds a shared photo library and slideshow, with a Waveshare-only native CSI camera mode. See [Photos, permissions, API reference and validation](PHOTOS.md). Firmware rebuild required.
