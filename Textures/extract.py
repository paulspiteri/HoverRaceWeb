"""Export the original HoverRace art and resource manifest for reference."""
from pathlib import Path
import zlib
import io
import json
import re
import struct
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
ASSETS = ROOT / 'Assets'


def record(path, index):
    data = path.read_bytes()
    # MR_RecordFileTable follows a byte-length-prefixed title.
    offset, = struct.unpack_from('<I', data, 1 + data[0] + 32 + index * 4)
    return io.BytesIO(data[offset:])


def read(f, fmt='I'):
    return struct.unpack('<' + fmt, f.read(struct.calcsize('<' + fmt)))


def resources():
    f = record(ASSETS / 'ObjFac1.dat', 0)
    magic, count = read(f, 'II')
    if magic != 12345:
        raise ValueError('Unknown resource library')
    for _ in range(count):
        key, mmw, mmh, width, height, levels, color = read(f, '6IB')
        for level in range(levels):
            w, h, _, _, _ = read(f, '5I')
            pixels = f.read(w*h)
            if level == 0:
                yield 'bitmap', key, w, h, 1, pixels
    # Skip the animated meshes between bitmaps and sprites.
    for _ in range(read(f)[0]):
        actor, sequences = read(f, 'II')
        for _ in range(sequences):
            for _ in range(read(f)[0]):
                for _ in range(read(f)[0]):
                    kind, u, v, bitmap = read(f, '4I')
                    if kind != 0:
                        raise ValueError('Unknown mesh component')
                    f.seek(u*v*12, 1)
    for _ in range(read(f)[0]):
        key, frames, step, height, width = read(f, '5I')
        if frames * step != height:
            raise ValueError('Invalid sprite strip')
        yield 'sprite', key, width, height, frames, f.read(width*height)


def extract():
    out = HERE / 'Original'
    out.mkdir(exist_ok=True)
    header = (ROOT/'ObjFac1/ObjFac1Res.h').read_text()
    def names(section):
        return {int(i): name for name, i in re.findall(r'#define MR_(\w+)\s+(\d+)', section)}
    labels = {'bitmap': names(header.split('#define MR_BALL ')[0]),
              'sprite': names(header.split('// Sprites')[1].split('// Sounds')[0])}
    table = (ROOT/'VideoServices/ColorTab.cpp').read_text().split('double   MR_BasicPalette')[1]
    palette = bytearray(768)
    colors = bytes(min(255, int(float(c)*256)) for c in re.findall(r'\d+\.\d+', table))
    palette[30:30+len(colors)] = colors
    # ETALON also indexes the track palette. Use the default track for its preview.
    default = record(ASSETS/"Tracks/Steeplechase.trk", 2)
    default.seek(4)
    palette[330:714] = default.read(384)
    labels["bitmap"].update({30: "MOTOR_SHELL", 31: "MOTOR_TRIM",
                             **{70+i: f"STRIPED_COCKPIT_{i+1}" for i in range(10)}})
    manifest = []
    for kind, key, w, h, frames, pixels in resources():
        name = labels[kind].get(key, 'UNKNOWN')
        path = f'{kind}_{key:04}_{name}.png'
        image = Image.frombytes('P', (w,h), pixels)
        image.putpalette(palette)
        if kind == 'sprite':
            image.info['transparency'] = 0
        elif w == h:
            image = image.transpose(Image.Transpose.ROTATE_90)
        image.convert('RGBA').save(out/path)
        manifest.append(dict(file=path, kind=kind, id=key, width=w, height=h, frames=frames))
    for track in sorted((ASSETS/'Tracks').glob('*.trk')):
        f = record(track, 2)
        if read(f)[0] != 1:
            continue
        palette[330:714] = f.read(384)
        pixels = f.read(2048*256)
        image = Image.frombytes('P', (256, 2048), pixels)
        image.putpalette(palette)
        path = 'sky_' + track.stem.replace(' ', '_') + '.png'
        image.transpose(Image.Transpose.ROTATE_90).convert('RGB').save(out/path)
        manifest.append(dict(file=path, kind='sky', id=zlib.crc32(pixels),
                             width=2048, height=256, frames=1))
    manifest.sort(key=lambda r: (r['kind'], r['id']))
    (HERE/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print(len(manifest), 'images extracted')


if __name__ == '__main__':
    extract()
