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

## Import the earlier hex provinces

Set `EXPORT` to the directory containing the original July 25 `landprovinces.txt` and `seaprovinces.txt`. From the game root, run

```sh
mkdir -p .obj
TMPDIR="$PWD/.obj" g++ -O3 -std=c++23 import/provinces.cpp -o .obj/provinces
.obj/provinces "$EXPORT" assets/earth/land.txt
```

The importer checks coverage and rejects duplicate or out-of-range IDs. It writes one land range per line with first ID and length. Every other ID is sea. The 6,309 by 3,643 grid includes the old generator's padding. The display calculates hex geometry in the original 65,536 by 32,768 space. A hex touching land counted as land in the original classification. It can span both sides of today's rendered shore.
