"""Run from the repository root with python3 -m unittest discover -s Textures."""
import io
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
import zlib

from PIL import Image

from extract import resources
from pack import ENTRY, HEADER, HERE, KINDS, pack


class TextureTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.output = self.folder / 'test.dathd'

    def test_manifest(self):
        records = json.loads((HERE / 'manifest.json').read_text())
        ids = {(r['kind'], r['id']) for r in records}
        self.assertEqual(len(ids), len(records))
        self.assertEqual({(k, i) for k, i, *_ in resources()},
                         {key for key in ids if key[0] != 'sky'})
        self.assertEqual(sum(r['kind'] == 'sky' for r in records), 4)
        for item in records:
            with Image.open(HERE / 'Original' / item['file']) as img:
                self.assertEqual(img.size, (item['width'], item['height']))

    def test_full_pack(self):
        pack(HERE / 'HD', self.output)
        data = self.output.read_bytes()
        manifest = json.loads((HERE / 'manifest.json').read_text())
        self.assertEqual(HEADER.unpack_from(data), (b'HRHD', 1, len(manifest)))
        for i, item in enumerate(manifest):
            kind, key, offset, size, crc = ENTRY.unpack_from(data, HEADER.size + i*ENTRY.size)
            self.assertEqual((kind, key), (KINDS[item['kind']], item['id']))
            path = HERE / 'HD' / item['file']
            blob = data[offset:offset+size]
            self.assertEqual(zlib.crc32(blob), crc)
            self.assertLessEqual(size, path.stat().st_size)
            with Image.open(path) as before, Image.open(io.BytesIO(blob)) as after:
                after.load()
                self.assertGreater(after.width, item['width'])
                self.assertEqual(after.size, before.size)
                if kind == KINDS['sprite'] or before.convert('RGBA').getextrema()[3][0] < 255:
                    self.assertEqual(blob, path.read_bytes())

    def test_partial_pack_and_rejected_edit(self):
        path = self.folder / 'bitmap_1051_STD_FLOOR.png'
        Image.new('RGBA', (512, 512), 'red').save(path)
        pack(self.folder, self.output)
        before = self.output.read_bytes()
        self.assertEqual(HEADER.unpack_from(before), (b'HRHD', 1, 1))
        self.assertEqual(ENTRY.unpack_from(before, HEADER.size)[:2], (1, 1051))
        Image.new('RGB', (512, 320)).save(path)
        with self.assertRaises(ValueError):
            pack(self.folder, self.output)
        self.assertEqual(self.output.read_bytes(), before)
