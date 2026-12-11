"""Pack replacement pictures into one mod file, NAME.biingmod, for game/mods (docs: packaging/portable/PLAYING.txt).

Usage:
  biing-export game export
  python3 -I tools/make_mod.py PICTURES export game/mods/comic.biingmod [--scale 2] [--place place.json]
                               [--name "Comic"] [NNNN ...]
  python3 -I tools/make_mod.py PICTURES - comic.biingsrc [--scale 2] [--place place.json] [--name "Comic"]
  python3 -I tools/make_mod.py comic.biingsrc export game/mods/comic.biingmod

PICTURES is a folder of pictures named by the number of the game picture they replace (0087.png, 0087.jpg, ...),
in any size and side ratio: new artwork, restyled or widened rooms. Transparency in a picture is kept (the
gaps of overlays, the pictures the game draws over a background). Each is cut and scaled into the form the window
build reads (engine/src/mods.h): --scale times the original's size (1 to 4, default 2), and for a full-width
background up to as wide again, split evenly between the left and right border. The game's original from the export
gives the size; the export itself is not packed.

Where the original sits in a new picture says --place, a JSON file {"0087": {"x": 512, "y": 0, "f": 3.16}, ...}:
the original's top-left corner in the new picture's pixels and how many of them make one original pixel; "fx" and
"fy" in place of "f" for a picture that was stretched more one way than the other (it is squeezed back). Rows the
picture lacks above or below the original are taken from the original, or with "fill": "edge" (a picture in
another style) the picture's edge row is repeated. Without an
entry the picture is taken as the original's rows at full height, centred. The game draws its figures and animations
at the original's places, so a picture that does not line up shows them in the wrong spot.

A source package, NAME.biingsrc, carries everything a mod is made from in one file, to move it to another machine:
the pictures as they are (pictures/NNNN.jpg, ...), where the original sits in them (place.json) and the mod's
details (mod.txt: name, scale). Write one by giving a target ending in .biingsrc (the export is not needed then:
"-"); give one in place of PICTURES to build the mod from it. --name, --scale and --place given with it win over
what it holds. It is a plain ZIP archive too.

The mod file is a plain ZIP archive (images/NNNN.png and mod.txt); any ZIP tool may also make or open one. The
pictures are your own or made from your game: keep them to yourself and out of version control. Needs Pillow.
"""
import argparse
import json
import pathlib
import sys
import tempfile
import zipfile
from io import BytesIO

from PIL import Image

EXTENSIONS = ('.png', '.jpg', '.jpeg', '.webp')
SCREEN_W = 640
MAX_SCALE = 4


def pictures(folder, only):
    """{NNNN: path} of the folder's pictures, the listed numbers only if any are given."""
    found = {}
    for path in sorted(pathlib.Path(folder).iterdir()):
        stem = path.stem
        if path.suffix.lower() in EXTENSIONS and len(stem) == 4 and stem.isdigit() and stem not in found:
            found[stem] = path
    return {k: v for k, v in found.items() if not only or k in only}


def fit(picture, original_size, scale, place=None, original=None):
    """The picture cut and scaled for the mod: scale x the original, with borders for a full-width one."""
    ow, oh = original_size
    w, h = picture.size
    if place:
        fx = float(place.get('fx', place.get('f')))
        fy = float(place.get('fy', place.get('f')))
        x, y = float(place['x']), float(place['y'])
    else:
        fx = fy = h / oh
        x, y = (w - ow * fx) / 2, 0.0
    side = 0.0
    if ow == SCREEN_W:  # only full-width backgrounds may show beside the game, at most half as wide again per side
        side = max(0.0, min(x, w - x - ow * fx, ow * fx / 2))
    out_side = int(side * scale / fx)
    side = out_side * fx / scale  # whole output pixels: the middle keeps exactly scale x the original
    box = (x - side, y, x + ow * fx + side, y + oh * fy)
    size = (scale * ow + 2 * out_side, scale * oh)
    alpha = picture.mode in ('RGBA', 'LA', 'PA') or 'transparency' in picture.info  # overlays keep their gaps
    picture = picture.convert('RGBA' if alpha else 'RGB')
    top, bottom = max(0, -int(box[1] // 1)), max(0, int(-(-box[3] // 1)) - h)
    if top or bottom:  # rows short above or below: the original's there, beside it the edge row repeated
        tall = Image.new(picture.mode, (w, h + top + bottom))
        if top: tall.paste(picture.crop((0, 0, w, 1)).resize((w, top)), (0, 0))
        if bottom: tall.paste(picture.crop((0, h - 1, w, h)).resize((w, bottom)), (0, top + h))
        if original is not None and (place or {}).get('fill') != 'edge':  # over the middle, the original itself
            under = original.convert(picture.mode).resize((round(ow * fx), round(oh * fy)), Image.LANCZOS)
            tall.paste(under, (round(x), round(y) + top))
        tall.paste(picture, (0, top))
        picture, box = tall, (box[0], box[1] + top, box[2], box[3] + top)
    return picture.resize(size, Image.LANCZOS, box=box)


def make(folder, export, target, scale=2, place=None, name=None, only=None, progress=print):
    if not 1 <= scale <= MAX_SCALE:
        raise SystemExit(f'--scale must be 1 to {MAX_SCALE}')
    place = place or {}
    found = pictures(folder, only)
    if not found:
        raise SystemExit(f'no pictures named NNNN.png or NNNN.jpg in {folder}')
    target = pathlib.Path(target)
    target.parent.mkdir(parents=True, exist_ok=True)
    partial = target.with_name(target.name + '.part')
    written = 0
    with zipfile.ZipFile(partial, 'w') as z:
        info = [f'name {name or target.stem}', f'scale {scale}']
        z.writestr('mod.txt', '\n'.join(info) + '\n', compress_type=zipfile.ZIP_DEFLATED)
        for number, path in found.items():
            original = pathlib.Path(export) / 'images' / f'{number}.png'
            if not original.exists():
                progress(f'{number}: no {original}, skipped')
                continue
            with Image.open(original) as o:
                o.load()
            with Image.open(path) as picture:
                out = fit(picture, o.size, scale, place.get(number), o)
            data = BytesIO()
            out.save(data, 'PNG', compress_level=6)
            z.writestr(f'images/{number}.png', data.getvalue(), compress_type=zipfile.ZIP_STORED)  # PNG is packed
            written += 1
            progress(f'{number}: {out.width}x{out.height}')
    partial.replace(target)
    return written


SOURCE_EXT = '.biingsrc'


def pack_source(folder, target, scale=2, place=None, name=None, only=None):
    """The folder's pictures, unchanged, with place.json and mod.txt in one source package; returns their count."""
    found = pictures(folder, only)
    if not found:
        raise SystemExit(f'no pictures named NNNN.png or NNNN.jpg in {folder}')
    target = pathlib.Path(target)
    target.parent.mkdir(parents=True, exist_ok=True)
    partial = target.with_name(target.name + '.part')
    with zipfile.ZipFile(partial, 'w') as z:
        z.writestr('mod.txt', f'name {name or target.stem}\nscale {scale}\n', compress_type=zipfile.ZIP_DEFLATED)
        z.writestr('place.json', json.dumps({k: v for k, v in (place or {}).items() if k in found}, indent=1,
                                            sort_keys=True), compress_type=zipfile.ZIP_DEFLATED)
        for number, path in found.items():
            z.write(path, f'pictures/{number}{path.suffix.lower()}', compress_type=zipfile.ZIP_STORED)
    partial.replace(target)
    return len(found)


def read_source(package, into):
    """A source package unpacked into the folder into: (pictures folder, place, details from mod.txt)."""
    with zipfile.ZipFile(package) as z:
        names = z.namelist()
        details = {}
        if 'mod.txt' in names:
            for line in z.read('mod.txt').decode('utf-8', 'replace').splitlines():
                key, _, value = line.partition(' ')
                if key and value:
                    details[key] = value.strip()
        place = json.loads(z.read('place.json')) if 'place.json' in names else {}
        folder = pathlib.Path(into) / 'pictures'
        folder.mkdir(parents=True, exist_ok=True)
        for member in names:  # pictures/NNNN.ext only: nothing else, and no path leaves the folder
            stem = pathlib.PurePosixPath(member)
            if len(stem.parts) == 2 and stem.parts[0] == 'pictures' and stem.suffix.lower() in EXTENSIONS:
                (folder / stem.name).write_bytes(z.read(member))
    return folder, place, details


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument('pictures', help='folder of NNNN.png / NNNN.jpg pictures, or a source package NAME.biingsrc')
    p.add_argument('export', help="biing-export's folder (the originals' sizes)")
    p.add_argument('target', help='the mod file to write, NAME.biingmod, or a source package NAME.biingsrc')
    p.add_argument('numbers', nargs='*', help='only these pictures')
    p.add_argument('--scale', type=int, help='times the original size, 1 to 4 (default 2)')
    p.add_argument('--place', help='JSON file: where the original sits in each picture')
    p.add_argument('--name', help="the mod's name in mod.txt (default: the file's name)")
    a = p.parse_args(argv)
    place = json.loads(pathlib.Path(a.place).read_text()) if a.place else None
    if a.target.lower().endswith(SOURCE_EXT):
        n = pack_source(a.pictures, a.target, a.scale or 2, place, a.name, set(a.numbers))
        print(f'{n} pictures in {a.target}')
        return 0
    if not a.target.lower().endswith('.biingmod'):
        p.error('the mod file must end in .biingmod, or the game does not find it')
    with tempfile.TemporaryDirectory() as tmp:
        folder, scale, name = a.pictures, a.scale, a.name
        if a.pictures.lower().endswith(SOURCE_EXT):
            folder, held, details = read_source(a.pictures, tmp)
            place = place if place is not None else held
            name = name or details.get('name')
            scale = scale or int(details.get('scale', 2))
        n = make(folder, a.export, a.target, scale or 2, place, name, set(a.numbers))
    print(f'{n} pictures in {a.target}')
    return 0 if n else 1


if __name__ == '__main__':
    sys.exit(main())
