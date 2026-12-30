# Earth terrain import

Run from the Clanker-Box root with a C++23 compiler, pkg-config, libpng and libtiff. The last command overwrites both terrain files.

```sh
w=work/20261228-1838-globe
mkdir -p "$w/bake"
export TMPDIR="$PWD/$w/bake"
g++ -std=c++23 -O3 -Wall -Wextra -Wpedantic Projekt/Globe-Game/import/bake.cpp \
  $(pkg-config --cflags --libs libpng libtiff-4) -o "$w/bake/bake"
"$w/bake/bake" "$w/input" Projekt/Globe-Game/assets/earth
```

The two 32768 × 32768 inputs must already align in equirectangular coordinates. Longitude increases eastward from −180°, latitude decreases southward from +90°. The first byte belongs to the northwest pixel. The importer streams scanlines and assumes the original map orientation.

* `squarecolormap.tif` supplies the mask. Its ocean is RGB (0, 0, 255). On blended shores the importer classifies a sample as water when blue exceeds both other channels. This rule depends on the source palette.
* `heightmap.png` supplies raw grayscale codes. The importer reserves zero for water and raises any land code of zero to one. Heights have no conversion to metres.
* `detail.bin` contains those masked codes as unsigned bytes, 32768 per row, with no header or padding.
* `atlas.png` contains 8192 × 4096 RGBA8 data. Each texel summarizes a 4 × 8 source block. Read all four channels unchanged. Disable sRGB conversion, premultiplication and transparency processing. Zero alpha over oceans still carries meaningful green data.

| Channel | Meaning |
| --- | --- |
| R | Rounded mean height including water |
| G | Approximate distance to the nearest block containing land, scaled to 0–255 and capped at 160 atlas pixels |
| B | Rounded land fraction multiplied by 255 |
| A | Maximum masked height |

The distance transform uses two sweeps with cardinal cost 1 and diagonal cost 1.4. Longitude wraps. Latitude stops at the poles. This provides a shading approximation in texture space. Distances vary with latitude and encode no measured bathymetry.

## Pack the optional 32K map

In the game folder, run `make detail-pack` with the original `assets/earth/detail.bin` present. The tool writes a fresh temporary pack, verifies every decoded tile against the original and replaces the local `assets/earth/detail.pack` only on success. Run `make verify-detail` for the whole-file comparison, corruption checks, seam and pole tests, and a short CPU read benchmark. Both files are ignored by Git. Keep the original as the import source. A pack alone is sufficient on a second machine with the same atlas.

The eight-byte header starts with `GLB32K` and contains the format version. Each of 16,384 directory entries stores the little-endian payload length and an Adler-32 checksum. Constant tiles store a byte. A nonuniform tile can store raw bytes or independent 8 × 8 blocks of minimum values and bit-packed differences. The loader bounds-checks the directory and validates tiles when requested. An unreadable tile disables the pack and retries the complete window from the raw map if present. Otherwise the base atlas remains available. A checksum catches corruption and cannot detect a valid pack from another planet. Regenerate or reverify the pack after replacing its source.

## Import the earlier hex provinces

Set `EXPORT` to the directory containing the original July 25 `landprovinces.txt` and `seaprovinces.txt`. From the game root, run

```sh
mkdir -p .obj
TMPDIR="$PWD/.obj" g++ -O3 -std=c++23 import/provinces.cpp -o .obj/provinces
.obj/provinces "$EXPORT" assets/earth/land.txt
```

The importer checks coverage and rejects duplicate or out-of-range IDs. It writes one land range per line with first ID and length. Every other ID is sea. The 6,309 by 3,643 grid includes the old generator's padding. The display calculates hex geometry in the original 65,536 by 32,768 space. A hex touching land counted as land in the original classification. It can span both sides of today's rendered shore.

## Ocean relief

The game uses the [GEBCO 2024 surface grid](https://doi.org/10.5285/1c44ce99-0a0d-5f4f-e063-7086abc0ea0f). The repository includes the reduced grid. A normal build does not need GDAL or the original 7 GiB file.

To regenerate the data from a local copy with GDAL, use `bash import/ocean.sh /path/to/GEBCO_2024.nc`. This replaces `assets/earth/gebco.png`. Run `make` afterwards.

- The source covers 86,400 × 43,200 cells. GDAL averages 20 × 20 blocks and outputs 4,320 × 2,160 north-first samples.
- The 16-bit PNG uses an unsigned bias of 32,768. Subtract it to recover the signed grid elevation in meters. The loader checks a Pacific site, the Himalayas and a Polish lowland.
- The build retains the original atlas's height and coverage channels. It replaces the distance approximation in the GPU copy of the green channel with a square-root encoding of depths from 0 to 11,000 m, interpolated from the new grid. The cursor reads signed values from the separate 16-bit array. A mixed coastal sample may differ from the higher-resolution shoreline.
- GEBCO bathymetry includes estimates. This derived product must not be used for marine navigation. See [NOTICE](../NOTICE.md).
