#!/usr/bin/env bash
# From the project root. GLOBE uses the north-up GEBCO_2024 surface grid.
set -euo pipefail
from=${1:?pass GEBCO_2024.nc}
dest=assets/earth/gebco.png
export GDAL_PAM_ENABLED=NO
gdalinfo -nomd "$from" | grep -Fx 'Size is 86400, 43200'
gdal_translate -of PNG -outsize 4320 2160 -ot UInt16 -scale -32768 32767 0 65535 \
    -r average -a_nodata none "$from" "$dest.tmp"
mv "$dest.tmp" "$dest"
