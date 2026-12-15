"""The Windows installer's import step: python import_game.py <source> <dest> <log>

<source> is whatever tools/setup_game.py takes, plus GOG's Windows installer (setup_*.exe), which is unpacked
with the innoextract.exe next to this script first. From GOG's Linux installer (.sh) only the game's folder is taken:
it is called "data", a name setup_game.py does not search inside. The [OK] or [FAIL] line also goes to <log>, so the installer
can show it. Saved games are safe: a <dest> that already holds a game is left as it is.
"""
import pathlib
import shutil
import subprocess
import sys
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))  # the embeddable Python does not add the script's folder
import setup_game  # noqa: E402


LINUX_GAME = "data/noarch/game/data/"  # where GOG's .sh (a script with a ZIP behind it) holds the game


def unpack_sh(src: pathlib.Path, tmp: pathlib.Path) -> pathlib.Path:
    try:
        with zipfile.ZipFile(src) as z:
            names = [n for n in z.namelist() if n.startswith(LINUX_GAME)]
            if not names:
                raise setup_game.SetupError(f"{src} is not GOG's Biing! installer")
            setup_game.check_space(tmp, 2 * sum(z.getinfo(n).file_size for n in names), setup_game.disk_free)
            z.extractall(tmp, names)
    except (zipfile.BadZipFile, EOFError) as e:
        raise setup_game.SetupError(f"{src} cannot be unpacked ({e}): download it again")
    return tmp / LINUX_GAME


def unpack_exe(src: pathlib.Path, tmp: pathlib.Path) -> pathlib.Path:
    p = subprocess.run([str(HERE / "innoextract.exe"), "--extract", "--silent", "--gog", "--output-dir", str(tmp),
                        str(src)], capture_output=True, text=True, errors="replace")
    if p.returncode != 0:
        why = " ".join((p.stderr or p.stdout).split())[:300]
        raise setup_game.SetupError(f"{src} cannot be unpacked ({why}): download the installer again")
    return tmp


def run(src: pathlib.Path, dest: pathlib.Path) -> str:
    if dest.is_dir() and setup_game.child(dest, "BIPRO.EXE"):
        return f"[OK] {dest} already holds a game, left unchanged"
    for stale in dest.parent.glob(".setup_game-*"):  # left by an import that was cut off
        shutil.rmtree(stale, ignore_errors=True)
    kind = src.suffix.lower() if src.is_file() and src.name.upper() != "BIPRO.EXE" else ""
    unpack = {".sh": unpack_sh, ".exe": unpack_exe}.get(kind)
    if unpack is None:
        return setup_game.setup(src, dest)
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp = setup_game.make_temp(dest.parent)
    try:
        return setup_game.setup(unpack(src, tmp), dest)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def main() -> int:
    src, dest, log = (pathlib.Path(a) for a in sys.argv[1:4])
    try:
        line, rc = run(src, dest), 0
    except setup_game.SetupError as e:
        line, rc = f"[FAIL] {e}", 1
    except OSError as e:
        line, rc = f"[FAIL] {e.filename or ''}: {e.strerror or e}", 1
    print(line)
    log.write_text(line, encoding="utf-16")  # NSIS reads UTF-16 with FileReadUTF16LE
    return rc


if __name__ == "__main__":
    sys.exit(main())
