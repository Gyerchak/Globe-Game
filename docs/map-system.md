# World survey

In a **Grand campaign** press **L** once for strategic hexes and again for the survey. You can also use the button next to Orbit. Click to pin a point and double-click to zoom in. **Region** and **Detail** keep the same coordinates under the centre of the view.

![The fine land survey and its strategic province in the Eastern Alps](survey.png)

## Which number am I looking at?

- On Earth the upper number identifies the original July survey hex. Amber marks land and blue marks sea. The survey classified a hex touching land as land, even on a mixed coast.
- The next number belongs to the governing province. The editable world has 512 × 256 strategic hexes. Orders, towns, armies and populations use these cells. A fine point off a headland can be sea while the containing strategic hex is land.
- Generated worlds use their own cell IDs, height units and province centres. Imported Earth IDs and metre values stay on Earth.
- GEBCO is the signed elevation of the resampled five-arc-minute grid. The 32K terrain codes represent relative relief. The two grids have different footprints. These game displays are unsuitable for navigation.

The original title used a large raster to identify provinces. The current view computes the hex from the point, then looks up a single bit of land classification. RGB alone repeats after 16,777,216 colours. Integer IDs preserve the original one-based row order. The 6,309 × 3,643 directory has 22,983,687 entries. The July raster actually reaches 22,970,094 of them. The 13,593 padding entries remain reserved.

## Read the living map

- **Terrain** in survey mode draws the selected drainage path in cyan. **Follow water** moves to the next downstream hex until the path reaches the sea. The model traces drainage even where there is too little flow to mark a permanent river.
- **Weather** switches between the base layer, wind and ocean currents. Arrows point where the flow goes. The instrument panel reports where wind comes from. Arrow lengths use game units.
- **People** shows the last month's migration. Gold links stay within one country. Aqua links cross a border. Each number counts residents who moved. Click the number to go to their destination. Lines connect origin and arrival without claiming to show the road taken.
- **Local conditions** uses the solar time of the strategic hex centre, season, latitude, air mass and adjoining water. The clock moves in ten-minute steps. Local temperature, humidity, pressure, precipitation type and daylight are estimates calculated on demand. The daily climate and monthly economy still determine simulation outcomes and saved orders.

![Monthly migration flows](migration.png)

## How the map is stored

The June prototype wrote eight raster layers with different update schedules. Its field layouts would occupy 1,856 MiB for one copy at 8,192 squared. Later experiments used 162 terrain sections and a 65,536 × 32,768 hex reference raster. These are historical design experiments. The rebuild stores each kind of information at the resolution and frequency that needs it.

| Data | Current representation | Update |
| --- | --- | --- |
| Earth relief | 8,192 × 4,096 atlas and distance-filtered mip levels | Static |
| Near terrain | Optional lossless 256 × 256 tiles, up to 64 decoded tiles cached | Read only the active 1,536 × 1,536 window on a background worker |
| Survey | Analytic pointy-top hex lookup and 789 bytes of land bits per row | On demand |
| Campaign | 131,072 cells, 40 bytes per cell and 3 bytes of climate on tested builds | Daily weather and monthly development |
| Map colours | 16 × 16 sections with horizon and camera-plane checks | Upload newly visible and changed sections, merge contiguous runs |
| Borders and water | Extra four bytes per cell on Terrain and Realms for six directions, flow and land use | Upload alongside changed colour sections |
| World inset | 256 × 128 political overview | Refresh when a new world is shown or ownership changes |
| Human movement | Last month's actual transfers, at most one group per source state | Monthly |
| Saves and council play | Seed, settings, optional edits, time and accepted orders | Replay without serializing native object layout |

The camera samples smaller base textures at distance using [Vulkan mipmapping](https://docs.vulkan.org/tutorial/latest/09_Generating_Mipmaps.html). The tile pass retains unmodified texture regions and cycles the staging buffer. It follows [SDL's GPU upload contract](https://wiki.libsdl.org/SDL3/SDL_UploadToGPUTexture). A small per-tile mask tracks possible province membership. Mask collisions only trigger a redundant redraw. The region and fine survey relationship is Globe's own interpretation of the emphasis on geographic detail and population in [Europa Universalis V](https://www.paradoxinteractive.com/media/press-releases/paradox-interactive/europa-universalis-v-announced-be-ambitious).

## Compatibility and checks

The old survey assigned different IDs to the two exact representations of the date line. In v0.7.0 the equator returned 11,488,687 at +180° and 11,482,381 at −180°. The old generator kept separate edge samples. There was no prior normalization for coincident longitudes. Both geographic representations now use the western meridian, while the last in-bounds eastern pixel keeps its own ID. [Survey tests](../tests/survey.cpp) preserve all centre and clipped-edge representatives. The GPU uses floating point, so very close boundary ties may differ from CPU picks. The displayed ID comes from the CPU.

**Polar borders.** The country map in [v0.5.0](https://github.com/Gyerchak/Globe-Game/blob/v0.5.0/src/world_map.cpp) used the same clamped rows for slopes and borders. When the side neighbour had a different province at the top or bottom row, a second line could appear facing the pole. The behaviour persisted through v0.8.0. [The atlas change](https://github.com/Gyerchak/Globe-Game/commit/851a7f7) skips the two missing neighbours at each pole for borders, coasts and channels. Height shading still uses clamped samples. Longitude still wraps.

[Tile tests](../tests/tiles.cpp) compare sampled colour and edge data against a full repaint through camera movement, roll, latitude changes, replacement maps and different projections. [Detail tests](../tests/detail.cpp) cover polar clamping, wrapped reads, malformed and truncated inputs, checksums and raw fallback. The [import guide](../import/README.md) explains how to build a local detail pack. See also [performance measurements](performance.md).
