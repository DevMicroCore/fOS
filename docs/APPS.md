# Apps installieren und verwenden

Öffne über das Zahnrad auf dem Startbildschirm **Settings → App Store**. Für den Download brauchst du WLAN und eine FAT32-microSD-Karte. E-Mail ist bereits in der Firmware enthalten.

| 1 · App auswählen | 2 · Kachel zuweisen |
| --- | --- |
| ![Download-Ansicht mit den installierten und kompatiblen App-Versionen](images/app-store.jpg) | ![Sieben App-Kacheln und das Zahnrad auf dem grünen Startbildschirm](images/home-green.jpg) |
| Wähle im Reiter **Download** eine kompatible App und tippe auf **Download**. | Unter **Assign Apps** wählst du die App und einen der sieben Plätze. Tippe auf **Confirm**. |

Eine neue App bekommt automatisch einen freien Platz, sofern einer verfügbar ist. Über **Assign Apps** kannst du auch E-Mail wieder auf den Startbildschirm legen.

**Deine Daten** bleiben bei einem App-Update in `/apps/<Name>/appdata/` erhalten. **Delete** entfernt den gesamten App-Ordner einschließlich seiner Daten. Sichere eigene Dateien vor dem Löschen. [So funktionieren App-Updates](APP_RUNTIME.md)

## Installation von der SD-Karte

Kopiere aus dem Repository den **innersten App-Ordner**. Zum Beispiel wird [apps/clock/2.0.0/clock](../apps/clock/2.0.0/clock) auf der Karte zu `/apps/clock/`. Direkt darin müssen `app.json`, `layout.ui`, `main.fapp` und der Unterordner `src` mit dem Alarmton liegen. Starte fOS mit der Karte neu und prüfe die Belegung unter **Assign Apps**.

fOS 4.2.0 benötigt ein gültiges `app.json`. Ältere Pakete mit ausschließlich `app.cfg` erscheinen nicht im Launcher. Übernimm bei manuellen Updates die Programmdateien und behalte deine vorhandenen Benutzerdaten.

| App | Ordner im Repository | Ziel auf der Karte |
| --- | --- | --- |
| Calculator | [2.0.1](../apps/calculator/2.0.1/calculator) | `/apps/calculator/` |
| Clock | [2.0.0](../apps/clock/2.0.0/clock) | `/apps/clock/` |
| Counter | [1.0.1](../apps/counter/1.0.1/counter) | `/apps/counter/` |
| Drawing | [1.0.1](../apps/drawing/1.0.1/drawing) | `/apps/drawing/` |
| Photos | [1.0.0](../apps/photos/1.0.0/photos) | `/apps/photos/` |
| Radio | [2.0.0](../apps/radio/2.0.0/radio) | `/apps/radio/` |
| Text | [2.0.0](../apps/text/2.0.0/text) | `/apps/text/` |
| Weather | [2.0.1](../apps/weather/2.0.1/weather) | `/apps/weather/` |

## Clock

**Current Time** zeigt die lokale Uhrzeit und den Monatskalender. Über die Pfeile wechselst du den Monat. Stelle die Zeitzone unter **Settings → Time Zone** ein und verbinde das Gerät für den Zeitabgleich mit WLAN.

<p align="center"><img src="images/clock.jpg" width="600" alt="Clock mit Uhrzeit und Monatskalender"></p>

| Stopwatch | Timer |
| --- | --- |
| ![Stoppuhr mit Reset und Start](images/stopwatch.jpg) | ![Countdown mit Stunden, Minuten und Sekunden](images/timer.jpg) |
| Starte oder pausiere die Messung mit der rechten Taste. **Reset** setzt sie auf null. | Stelle Stunden, Minuten und Sekunden ein und tippe auf **Start**. Am Ende spielt die App `src/timer.mp3` ab. |

Stoppuhr und Timer messen die verstrichene Zeit unabhängig von Korrekturen der Systemuhr. Clock 2.0.0 benötigt fOS 4.2.0. Wenn nach dem Umstieg noch eine Kachel auf `clock_demo` verweist, weise ihr **Clock** zu.

## Taschenrechner und Zeichnen

Der Taschenrechner funktioniert offline. Die Zeichen-App nutzt eine Touch-Zeichenfläche im PSRAM. Ihr [Quelltext](../apps/drawing/1.0.1/drawing/main.fscript) zeigt, wie fScript auf Berührungen reagiert.

<p align="center"><img src="images/calculator.jpg" width="520" alt="Taschenrechner mit Ergebnisfeld und großen Touch-Tasten"></p>

## Weather

Tippe auf **Search**, gib einen Ort ein, starte die Suche mit dem Häkchen der Tastatur und bestätige den gewünschten Treffer mit **Confirm**. Die Liste unter der aktuellen Temperatur lässt sich durchblättern. Für Standortsuche und Vorhersage ist eine Internetverbindung erforderlich.

<p align="center"><img src="images/weather.jpg" width="600" alt="Wetter für London mit Temperatur, Luftfeuchtigkeit und Vorhersage"></p>

## Radio

**File Player** öffnet die lokalen Titel in `/music/files/`. **Web Radio** liest die Sender aus `/music/webradio/webradio.txt`. Trage pro Zeile `Name|URL` ein und öffne die App anschließend erneut. [Bedienung und Audio-API](FSCRIPT_RADIO_AUDIO.md)

## Photos

Kopiere JPEG- oder BMP-Dateien direkt nach `/apps/photos/appdata/` und tippe in der Mediathek auf **Refresh**. Auf dem CrowPanel öffnet sich die Bibliothek direkt. Am Waveshare wählst du zwischen Bibliothek und CSI-Kamera. [Bildformate und Kamera](PHOTOS.md)

## Texteditor

<p align="center"><img src="images/text-edit.jpg" width="600" alt="Texteditor mit Bildschirmtastatur und den Tasten zum Öffnen und Speichern"></p>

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

## Eigene Apps

[Compiler und Vorschau](FOSC_FOSRUN.md) · [Layout für beide Displays](UI_LAYOUTS.md) · [Wetter-App bauen](../apps/BAUANLEITUNG.md) · [Zur Dokumentation](INDEX.md)
