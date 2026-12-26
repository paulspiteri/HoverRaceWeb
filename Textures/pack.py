"""Compile RGB and RGBA PNG replacements into an HD texture archive."""
import argparse
import io
import json
from pathlib import Path
import struct
import zlib

from PIL import Image

HERE = Path(__file__).resolve().parent
KINDS = {'bitmap': 1, 'sprite': 2, 'sky': 3}
HEADER = struct.Struct('<4sII')
ENTRY = struct.Struct('<5I')


def pack(source, output):
    manifest = json.loads((HERE/'manifest.json').read_text())
    files = {p.name: p for p in source.glob('*.png')}
    unknown = files.keys() - {item['file'] for item in manifest}
    if unknown or not files:
        raise ValueError(f'Unknown files: {unknown}' if unknown else 'No replacements found')
    entries = []
    for item in manifest:
        path = files.get(item['file'])
        if not path:
            continue
        kind = item['kind']
        png = path.read_bytes()
        with Image.open(io.BytesIO(png), formats=['PNG']) as image:
            w, h = image.size
            ow, oh = item['width'], item['height']
            if (image.mode not in ('RGB', 'RGBA') or w < ow or h < oh or w*oh != h*ow
                    or (kind == 'bitmap' and (max(w,h) > 1024 or (w == h and w % 32)))
                    or (kind == 'sprite' and (w > 512 or h > 16384 or h % item['frames']))
                    or (kind == 'sky' and w > 4096) or len(png) > 16*1024*1024):
                raise ValueError(f'Invalid replacement {path} ({w}x{h}, {image.mode})')
            image.verify()
        blob = png
        if kind != 'sprite':
            with Image.open(io.BytesIO(png)) as image:
                opaque = ('transparency' not in image.info and
                          (image.mode == 'RGB' or image.getextrema()[3] == (255, 255)))
                if opaque:
                    encoded = io.BytesIO()
                    # Keep full chroma resolution for colored lines and lettering.
                    image.convert('RGB').save(encoded, 'JPEG', quality=89, subsampling=0, optimize=True)
                    blob = min(png, encoded.getvalue(), key=len)
        entries.append((KINDS[kind], item['id'], blob))
    write_pack(entries, output)


def write_pack(entries, output):
    offset = HEADER.size + ENTRY.size * len(entries)
    index = bytearray(HEADER.pack(b'HRHD', 1, len(entries)))
    payload = bytearray()
    for kind, key, blob in entries:
        index.extend(ENTRY.pack(kind, key, offset, len(blob), zlib.crc32(blob)))
        payload.extend(blob)
        offset += len(blob)
    if output.suffix != '.dathd':
        raise ValueError('Choose a .dathd output file')
    output.parent.mkdir(parents=True, exist_ok=True)
    tmp = output.with_suffix('.dathd.tmp')
    tmp.write_bytes(index + payload)
    tmp.replace(output)
    print(f'{output}: {len(entries)} entries, {offset:,} bytes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, default=HERE/'HD')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    pack(args.source, args.output)
