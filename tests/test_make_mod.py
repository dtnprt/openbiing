"""Mod files from generated pictures: cut, scale, borders and the ZIP layout the engine reads."""
from pathlib import Path
import sys
import zipfile

import pytest

pytest.importorskip('PIL')
from PIL import Image  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import make_mod  # noqa: E402


def stripes(width, height, middle):
    """grey borders around a red middle box: where the original sits"""
    picture = Image.new('RGB', (width, height), (128, 128, 128))
    picture.paste((255, 0, 0), middle)
    return picture


def test_full_width_background_gets_even_borders_and_the_middle_lines_up(tmp_path):
    export, pics = tmp_path / 'export' / 'images', tmp_path / 'pics'
    export.mkdir(parents=True), pics.mkdir()
    Image.new('RGB', (640, 400)).save(export / '0087.png')
    Image.new('RGB', (40, 20)).save(export / '0123.png')
    # the original at 3x, 600 columns from the left, 300 to the right: the borders take the smaller side
    stripes(600 + 1920 + 300, 1200, (600, 0, 2520, 1200)).save(pics / '0087.jpg')
    stripes(200, 100, (50, 25, 150, 75)).save(pics / '0123.png')
    (pics / 'notes.txt').write_text('ignored')
    target = tmp_path / 'test.biingmod'
    place = {'0087': {'x': 600, 'y': 0, 'f': 3}, '0123': {'x': 50, 'y': 25, 'f': 2.5}}
    assert make_mod.make(pics, tmp_path / 'export', target, 2, place, 'Test', progress=lambda _: None) == 2
    with zipfile.ZipFile(target) as z:
        assert sorted(z.namelist()) == ['images/0087.png', 'images/0123.png', 'mod.txt']
        assert z.getinfo('images/0087.png').compress_type == zipfile.ZIP_STORED
        assert 'name Test' in z.read('mod.txt').decode()
        z.extractall(tmp_path / 'out')
    wide = Image.open(tmp_path / 'out' / 'images' / '0087.png')
    assert wide.size == (1280 + 2 * 200, 800)  # 300 source columns = 200 at 2x on each side
    assert wide.getpixel((205, 400))[0] > 200 and wide.getpixel((195, 400))[0] < 160
    assert wide.getpixel((1474, 400))[0] > 200 and wide.getpixel((1486, 400))[0] < 160
    small = Image.open(tmp_path / 'out' / 'images' / '0123.png')
    assert small.size == (80, 40)  # not full width: no borders, only the placed box
    assert all(small.getpixel((x, y))[0] > 200 for x in (2, 77) for y in (2, 37))


def test_only_listed_and_bad_scale(tmp_path):
    (tmp_path / 'pics').mkdir()
    Image.new('RGB', (10, 10)).save(tmp_path / 'pics' / '0001.png')
    Image.new('RGB', (10, 10)).save(tmp_path / 'pics' / '0002.png')
    assert list(make_mod.pictures(tmp_path / 'pics', {'0002'})) == ['0002']
    with pytest.raises(SystemExit):
        make_mod.make(tmp_path / 'pics', tmp_path, tmp_path / 'x.biingmod', scale=5)


def test_transparency_is_kept(tmp_path):
    (tmp_path / 'export' / 'images').mkdir(parents=True), (tmp_path / 'pics').mkdir()
    Image.new('RGB', (4, 2)).save(tmp_path / 'export' / 'images' / '0005.png')
    over = Image.new('RGBA', (8, 4), (10, 20, 30, 255))
    over.paste((0, 0, 0, 0), (0, 0, 4, 4))
    over.save(tmp_path / 'pics' / '0005.png')
    make_mod.make(tmp_path / 'pics', tmp_path / 'export', tmp_path / 'o.biingmod', progress=lambda _: None)
    with zipfile.ZipFile(tmp_path / 'o.biingmod') as z:
        z.extractall(tmp_path / 'out')
    out = Image.open(tmp_path / 'out' / 'images' / '0005.png')
    assert out.mode == 'RGBA' and out.getpixel((1, 1))[3] == 0 and out.getpixel((6, 2))[3] == 255


def test_stretched_picture_is_squeezed_back_and_short_rows_come_from_the_original(tmp_path):
    export, pics = tmp_path / 'export' / 'images', tmp_path / 'pics'
    export.mkdir(parents=True), pics.mkdir()
    Image.new('RGB', (640, 400)).save(export / '0087.png')
    # the original 3x wide but 3.6x tall, starting 36 rows (10 of the original's) above the picture's top
    stripes(300 + 1920 + 300, 1404, (300, 0, 2220, 1404)).save(pics / '0087.png')
    place = {'0087': {'x': 300, 'y': -36, 'fx': 3, 'fy': 3.6}}
    make_mod.make(pics, tmp_path / 'export', tmp_path / 't.biingmod', 1, place, progress=lambda _: None)
    with zipfile.ZipFile(tmp_path / 't.biingmod') as z:
        z.extractall(tmp_path / 'out')
    wide = Image.open(tmp_path / 'out' / 'images' / '0087.png')
    assert wide.size == (640 + 2 * 100, 400)
    assert wide.getpixel((105, 200))[0] > 200 and wide.getpixel((95, 200))[0] < 160
    assert wide.getpixel((300, 3)) == (0, 0, 0)  # the black original above the picture
    assert wide.getpixel((300, 14))[0] > 200


def test_source_package_carries_pictures_place_and_name(tmp_path):
    export, pics = tmp_path / 'export' / 'images', tmp_path / 'pics'
    export.mkdir(parents=True), pics.mkdir()
    Image.new('RGB', (640, 400)).save(export / '0087.png')
    stripes(300 + 1920 + 300, 1440, (300, 0, 2220, 1440)).save(pics / '0087.jpg')
    (tmp_path / 'place.json').write_text('{"0087": {"x": 300, "y": 0, "fx": 3, "fy": 3.6}, "0999": {"x": 0}}')
    src = tmp_path / 'Comic.biingsrc'
    assert make_mod.main([str(pics), '-', str(src), '--place', str(tmp_path / 'place.json'),
                          '--name', 'Comic', '--scale', '1']) == 0
    with zipfile.ZipFile(src) as z:
        assert sorted(z.namelist()) == ['mod.txt', 'pictures/0087.jpg', 'place.json']
        assert z.read('pictures/0087.jpg') == (pics / '0087.jpg').read_bytes()  # unchanged
    target = tmp_path / 'c.biingmod'
    assert make_mod.main([str(src), str(tmp_path / 'export'), str(target)]) == 0
    with zipfile.ZipFile(target) as z:
        assert 'name Comic' in z.read('mod.txt').decode() and 'scale 1' in z.read('mod.txt').decode()
        z.extractall(tmp_path / 'out')
    assert Image.open(tmp_path / 'out' / 'images' / '0087.png').size == (640 + 2 * 100, 400)
