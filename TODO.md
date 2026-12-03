# TODO

## Wünsche

- [x] **Asset-Extraktor:** `biing-export` schreibt Bilder, Sprites, Vorspannbilder, Animationen und Schriften als PNG
  mit `manifest.csv`. Noch ohne Tutorial-Videos, Texte und Ton.
- [ ] **Mods:** Stufe 1 ist da (`game/mods/images/NNNN.png` in Originalgröße und Spielfarben). Offen: hochskalierte
  oder mit KI hochgerechnete Bilder in Echtfarben, dazu Vorspannbilder und Schriften. Dafür muss das Fensterbild in
  höherer Auflösung als 640 × 480 aufgebaut werden können; ohne Mod bleibt alles wie bisher.
  Ziel: eigene oder mit KI erzeugte Bilder und Breitbild. Hintergründe in zwei- bis vierfacher Größe und breiter
  gehen. `tools/upscale_mods.py` rechnet einen ganzen Export mit Real-ESRGAN hoch. Offen: Vorspannbilder, Schriften, Mauszeiger, Breitbild ohne eigenes breites Bild, Speicherbedarf großer
  Mod-Sätze.
- [ ] **Editor für Skripte und Engine,** lauffähig unter Linux und Windows.

## Offen aus den portablen Versionen

- [ ] macOS-Paket bauen (Mac oder GitHub-Workflow; dafür muss `portable.yml` auf `main` liegen).
- [ ] Switch-Paket auf einem Gerät testen.
- [ ] MIDI-Musik unter Linux und Android.
- [ ] Menüs mit den englischen und deutschen CD-Fassungen prüfen.

Exportierte Grafiken und darauf aufbauende Mod-Bilder sind Spieldaten: Sie gehören nicht ins Git (siehe AGENTS.md).
