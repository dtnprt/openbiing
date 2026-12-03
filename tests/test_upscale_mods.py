"""The batch upscaler on generated pictures, with a stand-in for the model."""
from pathlib import Path
import sys

import pytest

pytest.importorskip('PIL')
from PIL import Image  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import upscale_mods  # noqa: E402


def test_shape_and_colours_of_a_transparent_picture_survive(tmp_path, monkeypatch):
    export, mods = tmp_path / 'export', tmp_path / 'mods'
    (export / 'images').mkdir(parents=True)
    picture = Image.new('RGBA', (4, 2), (255, 0, 255, 0))  # a loud colour under the transparency
    picture.paste((10, 200, 30, 255), (0, 0, 2, 2))
    picture.save(export / 'images' / '0001.png')
    Image.new('RGBA', (2, 2)).save(export / 'images' / '0000.png')
    (export / 'manifest.csv').write_text('file\nimages/0000.png\nimages/0001.png\nfonts/A.png\n')

    def model(program, name, models, source, target, tile=0):
        for path in source.iterdir():
            image = Image.open(path)
            image.resize((image.width * 4, image.height * 4), Image.BILINEAR).save(target / path.name)

    monkeypatch.setattr(upscale_mods, 'run_model', model)
    jobs = upscale_mods.wanted(export, mods, None, False)
    assert [t.name for _, t in jobs] == ['0001.png']  # not the pointer, not the fonts
    assert upscale_mods.upscale(jobs, 2, 'x', 'y', None, progress=lambda _: None) == 1
    out = Image.open(mods / 'images' / '0001.png')
    assert out.size == (8, 4) and out.mode == 'RGBA'
    assert out.getpixel((3, 1))[3] == 255 and out.getpixel((4, 1))[3] == 0
    red, green, blue, _ = out.getpixel((3, 1))
    assert red < 40 and green > 180 and blue < 60  # no magenta at the edge
    assert upscale_mods.wanted(export, mods, None, False) == []  # existing pictures are kept
    assert len(upscale_mods.wanted(export, mods, '1', True)) == 1
