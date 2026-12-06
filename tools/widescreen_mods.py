"""Make widescreen background pictures for game/mods from your own game's pictures (docs: packaging/portable/PLAYING.txt).

Usage:
  biing-export game export
  python3 -I tools/widescreen_mods.py export game/mods --model PATH/TO/stable-diffusion-inpainting [--seed 1]
                                                       [--pick 0087=2] [NNNN ...]

Every listed background (default: all in ROOMS) is widened on both sides with a local Stable Diffusion inpainting model
and written to game/mods/images/NNNN.png, 1780 x 800, the form the window build shows in its black borders. Nothing is
sent anywhere, and no picture or model is part of this project: the model is a diffusers folder you download yourself
(for example stable-diffusion-v1-5/stable-diffusion-inpainting, fp16 files), and the pictures are made from yours.
Keep the results to yourself and out of version control.

The middle 1280 columns are the original picture at double size (an existing 2x picture in the mods folder is used
for it, for example from tools/upscale_mods.py), the sides are new. Needs Pillow, numpy, torch, diffusers and
transformers; realesrgan-ncnn-vulkan is used for the sides when it is installed, otherwise they are scaled plainly.
It runs on the CPU, about 8 to 10 minutes per picture and side. A raw result is kept in --work (default
<mods>/../widescreen-work), so that a run can be stopped and continued, and a picture can be rebuilt with another seed
via --pick. A picture that is already wider than double size in the mods folder is kept unless --force; a 2x one is the middle.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time

from PIL import Image

CROP, SIDE, KEEP, NEW, SC = 3, 128, 6, 168, 1.28   # trim the picture's edge columns; width of the new sides
TAKE, PAD = 134, 8                                  # columns of the raw sides that are enlarged, repeated edge
STYLE = ', hand painted watercolor comic illustration, warm colors, background scenery'
NEG = 'people, person, face, body, hands, nude, text, letters, signature, watermark, frame, border, blurry'

# Backgrounds of the 640 x 400 rooms by their number in the export of the GOG disk edition, with what the sides show.
ROOMS = {
    '0001': 'office interior, plain wall, wooden furniture, window, desk edge',
    '0087': 'office interior with wooden desk, wall, door and window',
    '0104': 'office interior, white table top, wall, wooden door',
    '0123': 'bar counter interior, wall, shelves with bottles',
    '0126': 'dirty hospital kitchen, pots, wall',
    '0133': 'office interior, wall, door, grey desk',
    '0169': 'car garage interior, concrete wall, tools, floor',
    '0172': 'reception hall interior, counter, large window, wall',
    '0178': 'dentist practice interior, wall, shelves with tools',
    '0181': 'messy workshop office, wall, cardboard boxes, door',
    '0184': 'x-ray room interior, wall, cabinets, x-ray pictures',
    '0192': 'dungeon pharmacy, stone wall, wooden shelves with jars',
    '0198': 'hospital corridor, yellow wall, red bench, checkered floor',
    '0201': 'operating theatre interior, wall, medical machines',
    '0210': 'office interior, wall, shelf, wooden desk',
    '0213': 'dark cellar laboratory, stone wall, machines',
    '0219': 'hospital ward corridor, row of beds, orange wall',
    '0225': 'hospital intensive care room, wall, medical equipment',
    '0237': 'hospital autopsy room, wall, cabinets, round window',
    '0243': 'room interior, orange wall, cardboard box, floor',
    '0338': 'plain pale yellow painted backdrop',
    '0547': 'back alley at night, brick wall, trash cans',
}


def need(module, hint):
    try:
        return __import__(module)
    except ImportError:
        sys.exit(f'{module} is missing ({hint}); see the notes at the top of this file')


def load_pipeline(model):
    np = need('numpy', 'pip install numpy')
    torch = need('torch', 'pip install torch')
    diffusers = need('diffusers', 'pip install diffusers transformers safetensors accelerate')
    need('transformers', 'pip install transformers')
    pipe = diffusers.StableDiffusionInpaintPipeline.from_pretrained(
        model, variant='fp16', torch_dtype=torch.float32, safety_checker=None, feature_extractor=None,
        requires_safety_checker=False, local_files_only=True)
    pipe.scheduler = diffusers.DPMSolverMultistepScheduler.from_config(pipe.scheduler.config)
    pipe.set_progress_bar_config(disable=True)
    return np, torch, pipe


def one_side(np, torch, pipe, src, prompt, seed):
    """src: the picture cropped to 400 high; returns SIDE new columns plus KEEP columns that match the picture."""
    big = np.array(Image.fromarray(src).resize((round(src.shape[1] * SC), 512), Image.LANCZOS))
    win = np.concatenate([big[:, :NEW][:, ::-1], big[:, :512 - NEW]], 1)
    mask = np.zeros((512, 512), np.uint8)
    mask[:, :NEW] = 255
    out = pipe(prompt=prompt + STYLE, negative_prompt=NEG, image=Image.fromarray(win),
               mask_image=Image.fromarray(mask), height=512, width=512, num_inference_steps=20,
               guidance_scale=7.5, generator=torch.Generator().manual_seed(seed)).images[0]
    out = np.array(out).astype(np.float32)
    band = slice(NEW, NEW + 32)
    out += win[:, band].reshape(-1, 3).mean(0) - out[:, band].reshape(-1, 3).mean(0)
    out = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))
    return np.array(out.resize((SIDE + KEEP, 400), Image.LANCZOS, box=(NEW - SIDE * SC, 0, NEW + KEEP * SC, 512)))


def outpaint(state, source, path, prompt, seed):
    """Writes the raw widened picture (890 x 400) to path."""
    np, torch, pipe = state
    src = np.array(Image.open(source).convert('RGB'))[:, CROP:-CROP]
    left = one_side(np, torch, pipe, src, prompt, seed)
    right = one_side(np, torch, pipe, src[:, ::-1].copy(), prompt, seed + 1000)[:, ::-1]
    wide = np.concatenate([left[:, :SIDE], src, right[:, KEEP:]], 1)
    Image.fromarray(wide).save(f'{path}.tmp', 'PNG')
    os.replace(f'{path}.tmp', path)


def enlarge_side(strip, tmp, name):
    """A raw side (TAKE x 400 columns) at double size, with Real-ESRGAN when it is installed."""
    padded = Image.new('RGB', (TAKE + 2 * PAD, 400 + 2 * PAD))
    padded.paste(strip, (PAD, PAD))
    for x in range(PAD):          # repeat the edge columns and rows instead of black
        padded.paste(strip.crop((0, 0, 1, 400)), (x, PAD))
        padded.paste(strip.crop((TAKE - 1, 0, TAKE, 400)), (PAD + TAKE + x, PAD))
    for y in range(PAD):
        padded.paste(padded.crop((0, PAD, padded.width, PAD + 1)), (0, y))
        padded.paste(padded.crop((0, PAD + 399, padded.width, PAD + 400)), (0, PAD + 400 + y))
    size = ((TAKE + 2 * PAD) * 2, (400 + 2 * PAD) * 2)
    if shutil.which('realesrgan-ncnn-vulkan'):
        padded.save(f'{tmp}/{name}.png')
        subprocess.run(['realesrgan-ncnn-vulkan', '-i', f'{tmp}/{name}.png', '-o', f'{tmp}/{name}4.png',
                        '-n', 'realesrgan-x4plus-anime', '-t', '128', '-j', '1:1:1'], check=True, capture_output=True)
        big = Image.open(f'{tmp}/{name}4.png').convert('RGB').resize(size, Image.LANCZOS)
    else:
        big = padded.resize(size, Image.LANCZOS)
    return big.crop((2 * PAD, 2 * PAD, size[0] - 2 * PAD, size[1] - 2 * PAD))


def compose(np, raw_path, centre_path, out_path):
    """1780 x 800: the picture at double size in the middle, the new sides fading into it."""
    wide = Image.open(raw_path).convert('RGB')
    centre = Image.open(centre_path).convert('RGB')
    if centre.size != (1280, 800):
        centre = centre.resize((1280, 800), Image.LANCZOS)
    with tempfile.TemporaryDirectory() as tmp:
        left = np.array(enlarge_side(wide.crop((0, 0, TAKE, 400)), tmp, 'l')).astype(np.float32)
        right = np.array(enlarge_side(wide.crop((wide.width - TAKE, 0, wide.width, 400)), tmp, 'r')).astype(np.float32)
    canvas = np.zeros((800, 1780, 3), np.float32)
    canvas[:, 250:1530] = np.array(centre)
    ramp = np.ones(268, np.float32)       # 890 raw columns become 1780: a side covers 268, fading into the middle
    ramp[254:] = np.linspace(1, 0, 14)
    a = ramp[None, :, None]
    canvas[:, :268] = left * a + canvas[:, :268] * (1 - a)
    canvas[:, -268:] = right * a[:, ::-1] + canvas[:, -268:] * (1 - a[:, ::-1])
    Image.fromarray(np.clip(canvas, 0, 255).astype(np.uint8)).save(out_path)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('export', type=pathlib.Path, help="the folder biing-export wrote (with images/)")
    ap.add_argument('mods', type=pathlib.Path, help="the game's mods folder (images/ is written inside)")
    ap.add_argument('--model', type=pathlib.Path, help='diffusers folder of a Stable Diffusion inpainting model')
    ap.add_argument('--seed', type=int, default=1, help='default seed for every picture (default 1)')
    ap.add_argument('--pick', action='append', default=[], metavar='NNNN=SEED', help='another seed for one picture')
    ap.add_argument('--work', type=pathlib.Path, help='where raw results are kept (default <mods>/../widescreen-work)')
    ap.add_argument('--force', action='store_true', help='overwrite pictures that exist in the mods folder')
    ap.add_argument('ids', nargs='*', metavar='NNNN', help=f'only these pictures (default: {len(ROOMS)} rooms)')
    args = ap.parse_args()

    seeds = {k: int(v) for k, v in (p.split('=', 1) for p in args.pick)}
    ids = args.ids or list(ROOMS)
    for n in ids:
        if n not in ROOMS:
            sys.exit(f'no room {n}; known: {" ".join(ROOMS)}')
        if not (args.export / 'images' / f'{n}.png').is_file():
            sys.exit(f'{args.export}/images/{n}.png is missing (run biing-export first)')
    work = args.work or args.mods.parent / 'widescreen-work'
    images = args.mods / 'images'
    work.mkdir(parents=True, exist_ok=True)
    images.mkdir(parents=True, exist_ok=True)
    np = need('numpy', 'pip install numpy')
    state = None
    for n in ids:
        target = images / f'{n}.png'
        seed = seeds.get(n, args.seed)
        raw = work / f'{n}-s{seed}.png'
        have = Image.open(target).size if target.exists() else None
        if have and have[0] > 1280 and not args.force:   # wider than 2x: already widescreen (or your own)
            print(n, 'exists, kept')
            continue
        if not raw.exists():
            if not args.model:
                sys.exit('--model is needed to widen a picture')
            if state is None:
                state = load_pipeline(args.model)
            t = time.time()
            outpaint(state, args.export / 'images' / f'{n}.png', str(raw), ROOMS[n], seed)
            print(n, 'seed', seed, round(time.time() - t), 's', flush=True)
        # an existing 2x picture (tools/upscale_mods.py) is the middle; a wider one is replaced, never reused
        centre = target if have and have[0] <= 1280 else args.export / 'images' / f'{n}.png'
        compose(np, raw, centre, target)
        print(n, 'written', target)


if __name__ == '__main__':
    main()
