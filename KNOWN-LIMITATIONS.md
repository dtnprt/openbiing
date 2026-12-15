# Known differences and support limits

This experimental engine supports the German disk version 1.4 and the German and
English GOG CD editions. It identifies those builds and refuses unknown versions.
It needs the player's own files; no game or manual download is provided.

## Differences from the original

| Area | What differs |
|---|---|
| Random simulation | The generator uses measured inputs, but individual games do not follow the original's exact random sequence. Statistics and individual actions have been compared; identical outcomes are not promised. |
| Original bugs | Most original behavior, including bugs, is retained by default. `tools/play.py --fixes` enables optional corrections. Guards against hangs, crashes and invalid memory accesses are always active. |
| Manual query and saves | The original's manual question and related rewards/penalties are not implemented. Save files retain associated counters using the disk-edition rule on all editions. Loading an engine save in the original can activate penalties until its manual question is answered. Keep backups and use the same game edition when transferring saves. |
| Extra programs | The external miniature-golf game, its handover, DOS setup/helper programs and the shooter are not implemented. Existing configuration files and defaults supply settings. |
| Intro and DOS behavior | DOS text-mode moments appear black. Hardware setup, DOS error paths and some transition details are not reproduced; CD audio timing has a small lead-in difference. |
| Timing and pointer | The main loop runs at a fixed 50 Hz. Machine-speed-dependent ambience, intro fast-forward and stalls can differ. Mouse movement follows the host pointer rather than DOS relative-motion behavior. |
| Invalid or unsaved original state | Some rare newspaper wording, pathology and torture behavior depends on original memory outside saved records. The engine uses defined fallbacks. An unreachable large one-shot sound-driver bug is also not reproduced. |

## Portable builds

These are new and less tested than the platforms below. Checked on 2026-12-03 with the disk version 1.4: Linux
(tests on Ubuntu 22.04, start of the window build), Windows (under Wine only; one headless picture identical to
Linux), Android (x86-64 emulator, Android 17: start sequence, title, office, desktop and load dialog by touch).
Later the same day
the Android build ran on a Samsung Galaxy A12 (Android 12): start sequence, office, desktop, the window menus and
the save dialog, driven over USB; the player reported hiss in the sound, which led to "Ton entrauschen". Before that,
copied game folders without an empty GAMES lost saves silently; the window build now creates it.
The trainer inside the window build ("Hilfe" > "Trainer") has unit tests and headless pictures, but its mouse, touch
and direction-key handling in the real window has not been tried by hand on a device. It edits the player's hospital,
staff and patients only, with the browser trainer's limits.

The Miyoo Mini Plus (OnionOS) build runs on the firmware's own SDL2 through `engine/compat/sdl2`: it has been
started on a device (picture, sound and direction keys work), but has no pictures from `game/mods` (SDL2 cannot read
PNG) and has not been played through. Handhelds leave the game when Escape is held for one second (the Menu button, if
the device sends Escape; every key pressed is named in the log, `[INFO] key ...`). The Miyoo Flip (Knulli) build has run on a device only briefly.

The Switch build only compiles: it has not run on a console or emulator. The macOS script and workflow have not been
run yet. Sound has not been judged by ear after the changes below, gamepad input has no device test, and MIDI music on Linux, Android and Switch
plays through a SoundFont from game/mods (engine/src/midi_sf2.c; the Linux, Switch and Miyoo Flip packages bring TimGM6mb, found and used in a headless test; the MT-32 setting is only approximate
there, and it has been run only with dummy audio, not listened to; sampled music works). Android and Switch have no game importer: the game
folder is prepared on a computer and copied over.

## Window menus and picture

The window is only drawn again when the game's picture, the menus, the pointer or the window change (and twice a
second), instead of at every pass of its loop. On the Android phone this took the load of the office screen from
about 65 % of a processor core to 10-20 %.

The window build adds menus of its own under the desktop's "Datei", "Optionen" and "Fenster" (in the original the
bar is only part of the picture). By default the window picture differs from the original: the unused rows are
left out, the sound is mixed in 16 bits with interpolation and clipping instead of the original's 8-bit mix
("Optionen" > "Ton entrauschen" off restores it; not judged by ear); "Hintergrundgeräusche" off silences room
loops and random ambient sounds. The picture is stretched by up to 15 % and enlarged with smoothing; "Fenster" > "Original mit Rand" and
"Harte Pixel" restore the plain picture. Headless pictures are unchanged. The menus were tried by touch with the
German disk version 1.4 on one Android phone; with the English and German GOG CD editions only their headless pictures were checked (all four menus, texts in the edition's language); "Laden" and "Beenden" under "Datei" have not
been confirmed there. After touch input no pointer is drawn.

The window build also saves by itself (GAMES/AUTOSAVE beside the nine slots, "Optionen" > "Autosave jede Minute");
like every save it restores the game records and returns to the office, not the former screen. On the Android phone
it was written when the app was put in the background, and loading the previous one returned to the office.

## Graphics export

`biing-export` (Linux and Windows) writes the numbered images, the start programs' sprites, their two full-screen
pictures with the animations over them and the fonts as PNG with a manifest. Tutorial videos, texts, sounds and
music are not exported. The numbered images are written with the
game screens' palette; where a screen shows one with other colours, the file does not. A sprite without a palette of
its own borrows its group's first picture's (the manifest says which) or is grey. Run on the German disk version 1.4
(every item decoded) and on a synthetic folder in the tests; the pictures were checked by eye only in a sample, the
Windows program has not been run.

The Windows installer (`build.sh installer`) has run only under Wine and without its windows: silent installs from
both GOG Linux installers (German, English) gave a game folder that starts and shows the same picture as the Linux
build; uninstalling keeps the game folder (saved games). GOG's Windows `setup_*.exe` (unpacked with innoextract 1.9),
the choose-a-source page and the search for an installed GOG game in the registry have not been tried.

## Debug window

F12 opens a debug window in the window build. Its room jumps use the original's own routine where one shows the room
in any game; the club, kitchen, garage, reception, bank, pathology, golf and title only draw the background and set
the screen, so what the room shows then depends on the game's state (a room the player has not built stays without
its people). The hour and day are set directly, without the clock's own events. F10 screenshots are not available
in the SDL2 (Miyoo Mini) build.

## Mods

The window build loads `game/mods/images/NNNN.png` in place of numbered image NNNN. At the original size it is shown
in the game's 256 colours (nearest colour; an unchanged colour keeps its index). At 2 to 4 times the size it is shown
in true colour wherever the game's buffer still shows that picture's own pixels; text and objects drawn over it stay
as the game draws them. Its outline stays the original's (gaps and transparent pixels are not refined), a picture is
only known there once the screen layer has drawn it and while a third of it is visible, and it is not used while the
screen is blanked. A 640 wide picture may be wider still: the sides fill the window's borders, without hotspots or
animation, and only where there are borders. The start programs' sprites and pictures, the fonts and the pointer
cannot be replaced at higher resolution. Large pictures stay in memory once loaded, up to 192 MB; beyond that the longest unused are dropped and read
again from their files at the next drawing (a 4x background is about 16 MB).
`tools/upscale_mods.py` makes such a set with Real-ESRGAN on a desktop computer (Pillow needed). The same pictures
may come from one mod file `game/mods/NAME.biingmod` instead, a ZIP archive with stored or deflated entries (no
ZIP64, encryption or split archives; engine/src/modpack.c); "Optionen" > "Mod wählen" picks the folder or one file,
never several at once, and a SoundFont inside a mod file is not looked for. `tools/make_mod.py` packs pictures of any
shape, given where the original sits in each; transparency in a picture is kept, so the images drawn over a
background can be replaced as well. A rejected file is
reported in the log only. Headless pictures and the other command line programs ignore mods. All
1,401 exported images of the German disk version read back identical.

## What has been verified

Automated checks cover synthetic formats, game rules, input adapters, audio-buffer
handling, save operations, the launcher and trainer protocol. Separate local checks
using owned game files cover import and engine output for all three editions on
macOS, and disk-edition import on Windows. The source CI runs on macOS and Windows
without original game files.

The current native build environments are Apple silicon/macOS 27 and Windows 11
x86-64. A macOS disk-edition manual smoke test covered mouse, keyboard, focus return
and digital audio. Native Windows input/focus and MIDI/CD listening have not received
the same acceptance check. Automated audio checks do not establish speaker output.
Older macOS, Intel Macs and Linux are not claimed as tested platforms.

The trainer's German/English labels, named records, validated editing, undo,
checkpoint restore and session reopening have automated coverage. A complete native browser layout/reconnect
acceptance run remains open. Undo reverses one validated field edit; it does not
rewind time or all consequences of that edit.

## Downloads and support

The [0.1.0-rc.1 prerelease](https://github.com/tstone-1/biing-engine/releases/tag/v0.1.0-rc.1)
provides signed Windows 11 x86-64 and notarized macOS 27+ Apple silicon apps, with
dependency notices and matching source archives. Fresh standard-account import,
save/load, update and reinstall preserve saves on both platforms. Native UI and audio
acceptance remain incomplete as described above; these are experimental packages.
The packaging recipe's default macOS build is only ad-hoc signed. Notarization applies
to the explicitly labelled published archive, not every locally built test ZIP.

Back up saves before testing a new version or using the trainer. Report reproducible
problems through this repository's issues with edition, platform and revision.
Original game files and extracted media must stay out of issues and contributions.
