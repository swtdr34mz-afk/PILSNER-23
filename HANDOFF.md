# HANDOFF – PILSNER-23

## Stand (23.12.2026, Branch `classic-back`)
Zwei Oberflächen: CLASSIC (rot, bis 1.8, wieder Standard) und NEW (aus 1.9). Kippschalter unten rechts neben dem Logo, dazu SETUP, PANEL.
- `src/ui/PanelBase.h`: gemeinsame Schnittstelle, Schalter `GuiSwitch`, gemerkte Wahl (`panel.txt` neben `window.txt`), Gesten (`hand::`).
- `src/ui/Classic.*` (Namespace `plclassic`, Fira Sans, 1600 x 900), `src/ui/Panel.*` (`plui`, Orbitron, 1600 x 1080). Beide zeigen dieselben Parameter.
- `PilsnerEditor::showGui` tauscht das Panel und passt die Fensterform an. Fehler an Reglern/Kabeln immer in beiden Panels beheben.
- Homepage-Karte und Manual zeigen CLASSIC.
- Bilder: `PilsnerShot out.png scale preset farbe sektion`, farbe -1 = CLASSIC. Das Werkzeug klickt den Schalter auch durch (Test).

## Die neue Oberfläche
- `tools/parts/render_parts.py` (Blender Cycles, `pip install bpy`) rendert Regler, Pins, Kippschalter, Stahltasten, LEDs und
  Klemmen; `pack_parts.py` legt sie nach `res/parts`. Nichts davon von Hand zeichnen.
- `src/ui/Look.*`: Farben (GRAPHITE als Standard, DARK GREEN, MINT, WHITE; der helle Stand war zu hell), Lack und schwarzer Rahmen (`renderPanel`), Zeichnen der Teile. Weiße Regler und Pins
  gibt es in 5 x 3 Blickwinkeln, schwarze Regler in 31 Stellungen (dazwischen übergeblendet), Klemmen in 24 Richtungen
  (schwarz + weiß gerendert, daraus jede Kabelfarbe).
- `src/ui/Panel.cpp`: Raster ganz oben (`ROW`, `COL`, `sections()`, `controls()`, `pins()`); Teile nur dort setzen.
  `overlaps()` prüft Überlappungen und den Rahmen.

## Offen
1. `tools/edit_teaser.py` rechnet noch mit dem alten Panel (1600 x 900), `film.cpp` filmt NEW
