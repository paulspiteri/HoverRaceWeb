# HD textures

The game reads the original `ObjFac1.dat` and track files as usual. An optional
`ObjFac1.dathd` supplies full-color pixels. Original resources still determine
physical dimensions, texture repeats, vehicle variants, animation timing and HUD
layout. The same renderer handles OpenGL and WebGL2.

Press **H** with the game focused to switch between SD and HD during a race.
The renderer keeps both versions of changed texture atlases on the GPU, so
switching is local and leaves the race and other players untouched. It starts
in HD when replacements are available. Without any, it stays in SD.

## Change the art

Edit or replace PNGs in `Textures/HD/`, keeping their filenames. Run
`./build-native.sh --run` or `./build-web.sh` as usual. Python 3 and Pillow
are build tools supplied by `nix develop`.

CMake runs `pack.py` when a PNG is added, removed or updated, or when the
manifest or packer changes. Each build tree has its own generated archive
under `Assets/ObjFac1.dathd`. Native builds copy it beside the executable.
Web builds preload it into `hoverrace.data`. Deploy the updated JS, WASM and
data files together. To rebuild just the textures in a configured build, run

```sh
cmake --build build --target hd_textures
```

## Original art

Run `python3 Textures/extract.py` only to refresh `Original/` and
`manifest.json` from the original game data. It leaves `HD/` alone.
The manifest covers 76 base bitmaps, five vertical sprite strips and the four
bundled tracks' skies. The renderer currently uses only a subset of these,
including the three weapon strips. The font strip is legacy artwork. In-game
text uses the existing TrueType font.

## Texture requirements

The HD PNGs are editable masters. Packing leaves the source files unchanged.
Use RGB or RGBA PNG, keep the original aspect ratio and frame order, and match
the orientation in `Original/`. Some text looks upside down in the PNG because
the game flips it when mapping the surface. The extractor applies the same
rotation as the renderer, using Steeplechase's palette for track-dependent
colors in the reference bitmap. It exports the highest-detail level. The
renderer builds smaller mip levels from the new art. HD floor tiles use extra
mip levels to filter distant surfaces. The standard floor grid fades to its
average color at 4×4 to prevent shimmer. Other markings retain their patterns.

Keep square bitmaps a multiple of 32 pixels, up to 1024 per side. Sprite strips
can be up to 512 by 16384, with equal-height frames. Keep HUD artwork transparent
around the icons. Skies are 8:1 panoramas up to 4096 by 512. The loader accepts
images at least as large as the original. Large collections must fit the target
GPU's atlas limits.

## Custom packs

Put just the replacement PNGs in a separate folder. To build a custom pack
with the game, configure the texture source directory once. For example,

```sh
cmake -B build -DHOVERRACE_HD_SOURCE="$PWD/my-skins"
cmake --build build
```

This setting persists in the build tree. Set it back to `$PWD/Textures/HD`
to restore the bundled art. An empty source directory builds the SD game.
To make a standalone pack without changing the build configuration, run

```sh
python3 Textures/pack.py --source my-skins --output build/custom.dathd
```

Install it as `ObjFac1.dathd` beside a native game's `ObjFac1.dat` and restart.
A build can replace files in its output directory, so keep custom source art
outside that directory.

Desktop and web use the same compressed archive. The packer uses JPEG at
quality 89 with full chroma resolution for opaque surfaces and skies when
this saves space. Sprites and transparent artwork stay lossless.

Run `python3 -m unittest discover -s Textures` to check the bundled full pack,
original references, and partial pack workflow.

## Archive format v1

All integers are unsigned 32-bit little-endian. The header contains the four
bytes `HRHD`, version 1 and entry count. Each directory entry has five fields
in order, followed by PNG or JPEG payloads after the entire directory.

| Field | Meaning |
|---|---|
| Kind | 1 bitmap, 2 sprite strip, 3 panorama |
| ID | Original bitmap or sprite resource ID, or CRC-32 of the raw indexed sky pixels |
| Offset | Absolute byte offset of the image |
| Size | Encoded image length in bytes |
| CRC | CRC-32 of the encoded bytes |

The loader reads the index once and decodes requested images on demand. Resource
types have separate ID spaces. Renaming a track preserves its panorama match.
An absent or unsupported archive leaves the legacy path active. Missing entries,
bad checksums, invalid dimensions and decode failures fall back individually.
