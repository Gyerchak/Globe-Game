# Rebuild sources and decisions

The starting point is [Gyerchak/Globe-Game at dc309d9](https://github.com/Gyerchak/Globe-Game/tree/dc309d93faa05eb0cfa441d086475604bfedce52). The SONIC copy at 4274f86 has the same tracked source tree. The old application was a Vulkan globe viewer whose local map inputs were absent from the GitHub checkout. The new branch retains the license and replaces the old build, engine and project scaffolding. The original source and executable remain in the history of main.

## What was recovered

- The June 29 `World Gen.txt` plan describes land and sea provinces, elevation, population, resources, settlement, trade, diplomacy, war, development, time and research. It also sketches much larger systems including tectonics, river formation, climate, weather, migration, roads, detailed peace deals and a map editor. Those larger systems remain outside this campaign.
- July OpenCode requests explicitly identify Globe and the Arch Linux port. Two adjacent conversations ask for a country-based map strategy game with Vulkan. Those conversations do not name Globe. The August 10 named Globe-Game request asks only for examination. No recovered session conclusively identifies a complete DeepSeek game design.
- The [July hex generator](https://github.com/Gyerchak/Globe-Game/blob/613d870/src/GenerateHexProvinces.cpp) uses pointy-top hexes of radius 6, axial rounding and one-based row-major renumbering. The old land and sea tables account for 22,983,687 IDs including margin cells. They supply the fine overlay.
- The August 6 Code - OSS conversation requests a Makefile, a clean shader layout, aligned terrain, smooth zoom, a view containing South Africa and Sweden together, and separate camera panning. A later request puts build products in hidden directories. The desktop conversation and the recovered OpenCode excerpts are different sources.

## Gameplay decisions

The date range, fictional powers, 99-port trade graph, rules, contracts and 160-point target are new design choices. All powers can settle and attack through the same links. The five rivals invest, research and expand using a deterministic policy. AI rivals accept player-proposed trade pacts and do not initiate them. In [hosted multiplayer](multiplayer.md), human players choose whether to accept. Contracts pay for access to actual goods through holdings or pacts.

Strategic land regions use spherical distance to port centers clipped to the imported coast. The 36 ocean labels use separate reference points. Neither approximates a historical border survey. Seaways and land transfers are represented by graph links. The fine hex IDs are separate from strategic ownership.

## Rendering

The fixed lens and analytic ray-sphere intersection share camera math with mouse picking and projected markers. The shader shades relief from aligned height samples on a spherical surface. It does not push a coarse mesh through the camera. The menu controls hill shading. Color, lighting and the atmospheric rim are artistic. The original Copernicus height codes have no assumed conversion to metres. The Earth ocean layer now uses a separate GEBCO 2024 surface grid with elevations in metres.

The renderer draws the globe and sky in one full-screen triangle and sends text, markers, routes and panels in one vertex batch. It uses a mipmapped 8192 by 4096 terrain atlas and a background worker for a 1536 by 1536 byte detail window. A packed mask preserves the old land classes without loading the 8 GiB province raster. The [performance update](performance.md) moves the static map calculations into the build. When only the interface changes, the renderer can reuse the previous map. The game waits for input or notification expiry while still. Moving or zooming resumes drawing.
