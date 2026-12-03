"""Upscale the exported pictures with Real-ESRGAN into a mods folder (docs: packaging/portable/PLAYING.txt).

Usage:
  biing-export game export
  python3 -I tools/upscale_mods.py export game/mods

Needs Pillow and realesrgan-ncnn-vulkan (https://github.com/xinntao/Real-ESRGAN) on this computer; nothing is sent
anywhere. The model works at four times the size; the result is stored at --scale times (default 2, which phones can
hold). A picture that already exists in the mods folder is kept unless --force, so own artwork is never overwritten.
The results are made from your game's pictures: keep them to yourself and out of version control.

The shapes of transparent pictures stay exactly the original's: the colours are spread into the transparent area
before upscaling, so that no foreign colour bleeds into the edges, and the original outline is put back afterwards.
"""
import argparse
import csv
import pathlib
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageFilter

MODEL_SCALE = 4
PAD = 8          # repeated edge pixels around each picture, cut off again: better edges, no tiny inputs
BATCH = 64
TILE = 128
CURSOR = "images/0000.png"  # the window draws the pointer from the buffer's picture


def spread_colours(rgba):
    """RGB of an RGBA picture with every transparent pixel given a colour of its opaque neighbourhood."""
    solid = rgba.getchannel("A").point(lambda a: 255 if a >= 128 else 0)
    if solid.getextrema() == (255, 255):
        return rgba.convert("RGB")
    filled = Image.new("RGB", rgba.size)
    filled.paste(rgba.convert("RGB"), mask=solid)
    known = solid
    for _ in range(PAD):
        if known.getextrema() == (255, 255):
            break
        # premultiplied blur: average of the known pixels around each unknown one
        colour = filled.filter(ImageFilter.BoxBlur(1))
        weight = known.filter(ImageFilter.BoxBlur(1))
        grown = weight.point(lambda w: 255 if w else 0)
        c, w = colour.tobytes(), weight.tobytes()
        pixels = bytes(min(255, c[i] * 255 // w[i // 3]) if w[i // 3] else 0 for i in range(len(c)))
        spread = Image.frombytes("RGB", rgba.size, pixels)
        spread.paste(filled, mask=known)
        filled, known = spread, grown
    return filled


def padded(image):
    w, h = image.size
    out = Image.new(image.mode, (w + 2 * PAD, h + 2 * PAD))
    xs = ((0, 0, 1, PAD), (PAD, 0, w, w), (PAD + w, w - 1, w, PAD))
    ys = ((0, 0, 1, PAD), (PAD, 0, h, h), (PAD + h, h - 1, h, PAD))
    for to_x, from_x, end_x, width in xs:
        for to_y, from_y, end_y, height in ys:
            part = image.crop((from_x, from_y, end_x, end_y)).resize((width, height), Image.NEAREST)
            out.paste(part, (to_x, to_y))
    return out


def finished(upscaled, original, scale):
    """The model's output cut to the picture, at scale times its size, with the original's outline."""
    w, h = original.size
    cut = upscaled.convert("RGB").crop((PAD * MODEL_SCALE, PAD * MODEL_SCALE,
                                        (PAD + w) * MODEL_SCALE, (PAD + h) * MODEL_SCALE))
    out = cut.resize((w * scale, h * scale), Image.LANCZOS)
    alpha = original.getchannel("A")
    if alpha.getextrema() != (255, 255):
        out = out.convert("RGBA")
        out.putalpha(alpha.resize(out.size, Image.NEAREST))
    return out


def wanted(export, mods, only, force):
    """(source, target) of the numbered images still to do."""
    with open(export / "manifest.csv", newline="") as f:
        names = [row["file"] for row in csv.DictReader(f) if row["file"].startswith("images/")]
    numbers = {int(n) for n in only.split(",")} if only else None
    jobs = []
    for name in names:
        target = mods / name
        if name == CURSOR or (numbers is not None and int(pathlib.Path(name).stem) not in numbers):
            continue
        if force or not target.exists():
            jobs.append((export / name, target))
    return jobs


def run_model(program, model, models, source, target, tile=TILE):
    # one picture at a time in small tiles: small graphics cards run out of memory otherwise
    command = [program, "-i", str(source), "-o", str(target), "-n", model, "-s", str(MODEL_SCALE), "-f", "png",
               "-t", str(tile), "-j", "1:1:1"]
    if models:
        command += ["-m", str(models)]
    done = subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    if done.returncode:
        sys.exit(f"{program} failed:\n{done.stderr[-2000:]}")


def upscale(jobs, scale, program, model, models, progress=print):
    done = 0
    for start in range(0, len(jobs), BATCH):
        batch = jobs[start:start + BATCH]
        with tempfile.TemporaryDirectory() as tmp:
            into, out = pathlib.Path(tmp, "in"), pathlib.Path(tmp, "out")
            into.mkdir()
            out.mkdir()
            originals = {}
            for source, _ in batch:
                originals[source.name] = Image.open(source).convert("RGBA")
                padded(spread_colours(originals[source.name])).save(into / source.name)
            run_model(program, model, models, into, out)
            for source, target in batch:
                if not (out / source.name).exists():
                    progress(f"[FAIL] no output for {source.name}")
                    continue
                target.parent.mkdir(parents=True, exist_ok=True)
                part = target.with_suffix(".part")
                finished(Image.open(out / source.name), originals[source.name], scale).save(part, "PNG")
                part.replace(target)
                done += 1
        progress(f"{min(start + BATCH, len(jobs))}/{len(jobs)}")
    return done


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("export", type=pathlib.Path, help="folder written by biing-export")
    p.add_argument("mods", type=pathlib.Path, help="mods folder, e.g. game/mods")
    p.add_argument("--scale", type=int, choices=(2, 3, 4), default=2)
    p.add_argument("--model", default="realesrgan-x4plus-anime")
    p.add_argument("--models", type=pathlib.Path, help="folder with the model files")
    p.add_argument("--program", default="realesrgan-ncnn-vulkan")
    p.add_argument("--only", help="image numbers, comma separated")
    p.add_argument("--force", action="store_true", help="also replace pictures already in the mods folder")
    a = p.parse_args(argv)
    if not (a.export / "manifest.csv").is_file():
        sys.exit(f"{a.export} is not a folder written by biing-export")
    if not shutil.which(a.program):
        sys.exit(f"{a.program} not found")
    models = a.models
    if not models:
        system = pathlib.Path("/usr/share/realesrgan-ncnn-vulkan/models")
        models = system if system.is_dir() else None
    jobs = wanted(a.export, a.mods, a.only, a.force)
    done = upscale(jobs, a.scale, a.program, a.model, models)
    print(f"{done} of {len(jobs)} pictures written to {a.mods}")
    return 0 if done == len(jobs) else 1


if __name__ == "__main__":
    sys.exit(main())
