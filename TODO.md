# TODO

## Wünsche

- [x] **Asset-Extraktor:** `biing-export` schreibt Bilder, Sprites, Vorspannbilder, Animationen und Schriften als PNG
  mit `manifest.csv`. Noch ohne Tutorial-Videos, Texte und Ton.
- [ ] **Mods:** Stufe 1 ist da (`game/mods/images/NNNN.png` in Originalgröße und Spielfarben). Offen: hochskalierte
  oder mit KI hochgerechnete Bilder in Echtfarben, dazu Vorspannbilder und Schriften. Dafür muss das Fensterbild in
  höherer Auflösung als 640 × 480 aufgebaut werden können; ohne Mod bleibt alles wie bisher.
  Ziel: eigene oder mit KI erzeugte Bilder und Breitbild. Hintergründe in zwei- bis vierfacher Größe und breiter
  gehen. `tools/upscale_mods.py` rechnet einen ganzen Export mit Real-ESRGAN hoch; `tools/widescreen_mods.py` erzeugt die Breitbild-Hintergründe lokal aus dem eigenen Export (Weg A: nur Werkzeug, keine Bilder weitergeben). Offen: Vorspannbilder, Schriften, Mauszeiger, Breitbild ohne eigenes breites Bild, Speicherbedarf großer
  Mod-Sätze.
- [ ] **Editor für Skripte und Engine,** lauffähig unter Linux und Windows.

## Offen aus den portablen Versionen

- [ ] macOS-Paket bauen (Mac oder GitHub-Workflow; dafür muss `portable.yml` auf `main` liegen).
- [ ] Switch-Paket auf einem Gerät testen.
- [x] MIDI-Musik unter Linux, Android und Switch: TinySoundFont mit SoundFont aus `game/mods` (`midi_sf2.c`). Offen: ein freies Standard-Soundfont mitliefern (Lizenz von TimGM6mb prüfen), Hörprobe, MT-32-Modus.
- [ ] Menüs mit den englischen und deutschen CD-Fassungen prüfen.

Exportierte Grafiken und darauf aufbauende Mod-Bilder sind Spieldaten: Sie gehören nicht ins Git (siehe AGENTS.md).
