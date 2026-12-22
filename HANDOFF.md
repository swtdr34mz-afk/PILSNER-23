# HANDOFF – PILSNER-23

## Stand (22.12.2026, Branch `gui-original`, PR mit `test` + `hold`)
Neue Oberfläche nach zwei Fotos des Originals (mintgrün und weiß), Anordnung im Raster des Originals, Bauteile 3D-gerendert.
Klang, Parameter-IDs, Presets, Kabel und Loops sind unverändert.

- `tools/parts/render_parts.py` (Blender Cycles, `pip install bpy`) rendert Regler, Pins, Kippschalter, Stahltasten, LEDs und
  Klemmen; `pack_parts.py` legt sie nach `res/parts`. Nichts davon von Hand zeichnen.
- `src/ui/Look.*`: Farben (GRAPHITE als Standard, DARK GREEN, MINT, WHITE; der helle Stand war zu hell), Lack und schwarzer Rahmen (`renderPanel`), Zeichnen der Teile. Weiße Regler und Pins
  gibt es in 5 x 3 Blickwinkeln, schwarze Regler in 31 Stellungen (dazwischen übergeblendet), Klemmen in 24 Richtungen
  (schwarz + weiß gerendert, daraus jede Kabelfarbe).
- `src/ui/Panel.cpp`: Raster ganz oben (`ROW`, `COL`, `sections()`, `controls()`, `pins()`); Teile nur dort setzen.
  `overlaps()` prüft Überlappungen und den Rahmen.
- Bilder: `-DPILSNER23_SNAPSHOT=ON`, `PilsnerShot out.png scale preset farbe sektion`.

## Offen
1. Abnahme, danach `test` und `hold` vom PR nehmen
2. Beim Release: Homepage-PR „PILSNER-23: manual and card for the new panel“ (Entwurf) mergen, sobald alle Dateien da sind;
   das Kartenbild zeichnet cards.yml selbst. `TipsText.h`/`ManualText.h` sind schon vom neuen Manual.
3. `tools/edit_teaser.py` rechnet noch mit dem alten Panel (1600 x 900)
