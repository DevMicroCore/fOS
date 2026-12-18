# Relative App-Oberflächen

Beide Boards unterstützen prozentuale Positionen und Größen in `layout.ui`. So lässt sich dasselbe [Clock-Layout](../apps/clock/2.0.0/clock/layout.ui) für 800 × 480 und 1024 × 600 verwenden. Schriftgrößen bleiben Pixelwerte.

## Prozentangaben bearbeiten

```text
type=button;id=example;x=20%;y=15%;w=60%;h=12%;text=Example
```

- x/w beziehen sich auf die **Inhaltsbreite des jeweiligen Elternobjekts**.
- y/h beziehen sich auf dessen **Inhaltshöhe**, nicht grundsätzlich den Bildschirm.
- Dezimalwerte wie 12.5% sind erlaubt. `tab_height` ist relativ zur Tabview-Höhe.
- Ohne Einheit bleiben Werte Pixel; auch `20px` ist möglich. Bestehende Pixel-
  Layouts funktionieren weiter. Ungültige/überlaufende Angaben fallen auf den
  bisherigen Standard zurück.
- Prozentwerte werden beim Öffnen in Pixel umgerechnet. So erhalten Canvas-
  Puffer ihre echte Größe, und Tastaturen bleiben an das richtige Feld gebunden.
  Bei einem Wechsel der App-Flächengröße die App neu öffnen.
- Schriftgrößen, Farben, Rundungen und Zeichenstiftbreite behalten ihre bisherigen
  Werte; diese Umstellung betrifft Positionen und Elementgrößen.

## Vorschau mit fosrun

Baue zunächst [fosc und fosrun](FOSC_FOSRUN.md). Starte jeweils eine Vorschau im Compilerordner.

```sh
./build/fosrun ../../apps/text/2.0.0/text/main.fapp --ui ../../apps/text/2.0.0/text/layout.ui --size 800x480 --serve
./build/fosrun ../../apps/text/2.0.0/text/main.fapp --ui ../../apps/text/2.0.0/text/layout.ui --size 1024x600 --serve
```

Ohne --size bleiben 800×480 voreingestellt. Die Browser-Vorschau simuliert
Verhalten und Größen; die LVGL-Theme-Paddings können im Browser abweichen.
Die eigentlichen Layouttests verwenden deshalb echtes LVGL.


Die Befehle für fosrun werden im Ordner `fScript_Development_Environment/fosc` ausgeführt.
