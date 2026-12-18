# Weather 2.0.1 · Installation und Build

Für die Installation genügt der [App Store](../docs/APPS.md) oder der vollständige [App-Ordner](weather/2.0.1/weather). Das Paket enthält bereits `main.fapp`. Kopiere den inneren Ordner `weather` nach `/apps/weather/`. Die App benötigt WLAN sowie die Rechte `ui` und `network`.

## Eigene Änderungen prüfen

Baue zuerst [fosc und fosrun](../docs/FOSC_FOSRUN.md). Führe die folgenden Befehle im Hauptverzeichnis des Repositorys aus. Die Ausgabe landet im lokalen Build-Ordner, damit das veröffentlichte App-Paket unverändert bleibt.

```sh
APP=apps/weather/2.0.1/weather
BIN=fScript_Development_Environment/fosc/build
"$BIN/fosc" check "$APP/main.fscript" --ui "$APP/layout.ui"
"$BIN/fosc" build "$APP/main.fscript" --ui "$APP/layout.ui" -o "$BIN/weather.fapp"
"$BIN/fosc" verify "$BIN/weather.fapp"
```

Kopiere `weather.fapp` als `/apps/weather/main.fapp` auf die Karte. Übernimm auch deine geänderte `layout.ui` und behalte das Manifest `app.json`. Prüfe auf dem Display über **Search** und **Confirm**, ob der ausgewählte Ort und seine Vorhersage erscheinen.

## Verwendete fOS-HTTP-API

```text
http_get(url)       -> Boolean; führt HTTP/HTTPS GET aus
http_status()       -> Integer; letzter HTTP-Statuscode
http_json(path)     -> String; JSON-Skalar über Pfad, z. B. results[0].name
http_text(offset)   -> String; Antwortabschnitt ab Byteposition
url_encode(text)    -> String; URL-kodierter Text
date_weekday(date)  -> String; Wochentag für YYYY-MM-DD
```

Antworten sind auf 32768 Bytes, einzelne fScript-Strings auf 255 Bytes und
Verbindungs-/Lesezeiten auf 5/7 Sekunden begrenzt. Pro App ist immer nur die
zuletzt geladene HTTP-Antwort verfügbar.
