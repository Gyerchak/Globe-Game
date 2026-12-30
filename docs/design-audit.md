# Globe design checklist

## Illustrated atlas · 0.9.0

- **Cartography.** The original world plan and camera prompts call for one navigable planet with finer detail as the player approaches. The inset follows the camera. Country names, towns, roads, rivers and local production use campaign cells. Fine survey mode leaves the historical land and sea IDs available for inspection.
- **Politics.** The arc represents the clout of existing occupations and highlights the cabinet. A law can have different support. The People layer continues to map the actual monthly transfers.
- **Dynasty.** Select an heir to trace three abilities and five visible features back to their parents. Lessons appear separately. The household view uses living records kept by the simulation.
- **Operations.** Formation counters display cohesion and supply. The march forecast shares the monthly supply calculation. It uses the current stores and the chosen formation, so it cannot account for intervening production and other units drawing equipment later.

The [reference table](#crowns--countries--30-december-2026) describes which features informed these choices. See the [illustrated campaign guide](world.md) for the controls and examples.

## Map recovery · 30 December 2026

The [world survey](map-system.md) connects strategic provinces to the July land and sea directory. The June plan specifies zoom-dependent, visible sections. The current implementation calculates camera coverage, refreshes the affected sections and streams nearby high-resolution terrain when available. It keeps stable campaign IDs, supports polar and date-line views, and extends the previous maximum camera altitude from 11 to 28. Relief intensity remains adjustable. The sphere uses terrain shading, with a spherical silhouette.

The June 27 source at `10a2b94` contains actual packers for static geography, infrastructure, province and country IDs, social values, daily and hourly climate, monthly population, and river and volcano data. This goes beyond the directory listing in the earlier audit. The proposed X and Y fields in the province packer were initially zero. The active simulation derives coordinates from its cell index. Hourly survey values are computed on demand. No active volcano simulation, historical ethnic census or independently specified lake heights were recovered. The July 25 survey's pixel and colour conventions are verified separately from the grand campaign rules.

## Crowns & Countries · 30 December 2026

The [grand campaign](world.md) is the default starting point. The 0.6 council mode lets two to six players govern Aster together. The final score combines population, territory, trade, resident knowledge and wellbeing. The political map keeps the original globe, hex picking, topography, climate, asymmetric provinces, roads and terrain editor. Country selection, cabinets, families, economic orders, war, research and decisions use one simulation. Dates, fictional houses, the balance numbers and victory goals are game design choices. No files from the reference games were imported.

| Design reference | Globe implementation | Bounds |
| --- | --- | --- |
| [Europa Universalis IV](https://www.paradoxinteractive.com/games/europa-universalis-iv/about) and [Europa Universalis V](https://www.paradoxinteractive.com/media/press-releases/paradox-interactive/rewrite-five-centuries-of-history-in-grandest-strategy-game-yet) | A continuous country campaign, shield markers, political borders, administration, autonomy, power, provincial development, trade influence and negotiated terms. | Up to 24 fictional states. One active war and a limited set of bilateral settlements. |
| [Victoria 3 politics](https://www.paradoxinteractive.com/games/victoria-3/news/dev-diary-46-political-parties) and [migration](https://steamcommunity.com/app/529340/eventcomments/7434949789827938656/) | Four occupational constituencies, cabinet participation, approval, legitimacy, bills, grain and tools, grants and attraction-based movement within or between states. | Occupations are a monthly census. No separate ethnicity, religion, voting district or cultural community simulation. |
| [Crusader Kings III](https://www.paradoxinteractive.com/games/crusader-kings-iii/about) | Inherited facial features and aptitudes, procedural portraits, tutoring, marriages and succession. | Eight paired loci per person. The active court replaces earlier generations as rulers retire. |
| [Hearts of Iron IV](https://www.paradoxinteractive.com/games/hearts-of-iron-iv/add-ons/hearts-of-iron-iv-no-step-back) | Industry, equipment, supply, entrenchment, doctrines, armoured forces and planned offensives. | Up to three independently controlled corps and one enemy army. Plans target individual locations. No continuous front solver, air war or division designer. |
| June prototype and world plan | Local health, prosperity, capacity, comfort, safety, knowledge, market goods, settlement, trade and weather all draw on the original cell data. | The original building-slot count, independent inland-sea levels and hourly climate remain outside this version. National development tracks schools, markets and roads. |

**Verification history.** The first pre-release corps implementation in `04e7106` treated unclaimed land as a partner when both identifiers were -1. It also rewarded every corps stacked on an occupied tile. Both cases were new to that revision. No prior release shipped them. [Operations tests](../tests/operations.cpp) cover unowned ground, allied supplies, occupation scoring, flank interception, annexation and other terms.

## Founding map

The founding editor covers lines 13 and 41 of the world plan. It assigns whole land provinces to a state or releases uninhabited holdings, and moves land and sea centres. Capital regions are protected. The [border tests](../tests/borders.cpp) cover country switching, census updates, limits on ownership, edited terrain and journal compatibility.

## Earlier milestones

The [world sandbox](world.md) adds a separate simulation to the original Age of Sail game. It covers seeded terrain with age, core and radius controls, drainage and erosion, latitude-dependent land and sea provinces, editable capitals, climate, weather, biomes, goods, soil, forests, settlement, population, AI countries, roads, migration, trade and knowledge spread. It uses the prototype clock with ten-minute steps, thirty-day months and fifteen speed settings plus pause. These are simplified gameplay models. Earth uses resampled elevations and generated societies. The generated planets use modeled ocean depths.

**Version 0.3** adds a globe terrain editor, heightmap exchange, a country ledger, army recruitment and movement, military training, pacts, battles, peace payments, annexation and three inventions. The [world guide](world.md) describes the limits. **Version 0.4** adds the GEBCO 2024 ocean grid, signed readings and a seafloor layer. At v0.4, the simulation left custom elevations for inland seas, detailed population identity groups, independent army formations, negotiated multi-party peace terms, historical price markets, hourly weather and the early prototype's full set of province values outside the simulation. The ten-minute clock governs time. Weather evolves by day and the economy by month.

The following table records the state of the original **v0.1.0 maritime campaign** against the historical checklist. It does not rate later sandbox features.

**Age of Sail multiplayer** comes from the current request. The [hosted mode](multiplayer.md) adds two to six people, a dedicated or in-game host, a lobby, rotating turns and consent for player trade pacts. Those decisions are new. No recovered historical specification established the player count or networking rules. The checklist below covers the underlying solo simulation.

## June 29 plan against the original maritime campaign

Line numbers refer to the original Polish `.Ignore/World Gen.txt`, including blank lines. **Implemented** means the named capability exists in the source. **Partial** identifies the narrower behavior available. **Missing** means no corresponding system was found in the reviewed code. These are source checks, not a new playtest.

| Lines | Status | What the player gets and what remains |
| --- | --- | --- |
| 1, 7–8, 14 | Partial | Imported heights shade relief. Water color uses distance to land. Measured GEBCO depths, generated sea levels and generated topography are missing. [Terrain import](../import/README.md) |
| 6, 9–10 | Missing | Planet age, size and core driving tectonics, river generation and subsequent reshaping of terrain. |
| 4, 11–13, 44 | Partial | The survey overlay distinguishes land and sea hexes. Zoom reveals finer detail. Strategic regions use fixed port and sea centers. Missing are province sizing by latitude and land area, editable centers and strategic control of individual hexes. Line 13 ends mid-thought. [Map cache](../import/cache.cpp) · [Globe shader](../src/shaders/planet.frag) |
| 15–18 | Missing | Geography-driven climate, currents, wind, biomes, temperature, pressure, clouds and weather. |
| 19–22, 29 | Partial | Ports have assigned goods, populations grow every third year and six powers have fixed homes. No resource, forest, soil, community, population, country or road generators. No migration. [Campaign setup and annual update](../src/game/game.cpp) |
| 26, 31, 40, 48 | Partial | Gold income, contracts, trade pacts and a truce after breaking a pact. No negotiated peace deals or simulated production and market prices. |
| 27–28, 30, 49, 51 | Partial | Recruit ships, fortify and capture adjacent ports. A shared fleet supplies strength. No unit movement, independent armies or military doctrine development. |
| 32, 38, 42 | Implemented | Campaign controls, AI rivals and settlement of neutral ports. See [UI](../src/ui.cpp) and `Game::ai`, `Game::orders` and `Game::execute` in [game.cpp](../src/game/game.cpp). |
| 33–34, 50 | Partial | Three navigation upgrades unlock routes. No broader invention system. |
| 35, 39 | Missing | Knowledge held by populations and its spread between them. |
| 36–37, 53 | Partial | Upgrade markets and forts. No wider construction or development model. |
| 41, 43 | Partial | Settlement and conquest recolor territory. No direct border editing or separate colony management. |
| 45–47 | Partial | Faction bonuses modify costs, income and combat. The plan leaves “Values”, “Modifiery” and “PowerPointsy” undefined. The campaign score cannot confirm a match. |
| 52 | Partial | End a year to advance time. The earlier adjustable clock, described below, is missing. |
| 57 | Missing | Map editor, listed as a side project. |

**Campaign additions.** The 1500–1550 dates, 99-port network, six powers and their bonuses, two orders per year, delivery contracts and 160-point goal are rebuild choices. See the [rules](../src/game/RULES.md), [constants](../src/game/game.hpp) and [campaign tests](../src/game/tests.cpp).

## What the archive establishes

- **June 27 Windows prototype.** Archived commit `10a2b94`, `.Old/1/CurrentTickCounterClock.cpp`, also exported in `4DeepSeek/OldCode1.txt` lines 1133–1151 and 1260–1283, advances ten simulated minutes per tick, with 30-day months and 12 months per year. Settings 0–14 control delay and 15 pauses. The solo game uses annual turns.
- **Historical data design.** The same export at lines 519–521, 699–704 and 1039–1040 describes 256 building slots per province, province, country and location fields, and maps for comfort, development, prosperity, safety, health, knowledge, capacity and score. An 8-bit country field says nothing about player capacity. `4DeepSeek/OldDir4Deepseek.txt` lines 57–66 suggest hourly climate, daily weather and monthly population updates by filename alone. Lines 194–209 list empty scoreboard, production, trade and planetary tables. Neither filenames nor comments prove a working simulation.
- **Map history.** The July 23 README at `c8053e8` describes a Copernicus mosaic tool. Commit `db0803f` removed that description. The July hex export from `613d870` supplies the survey grid. The archived viewer at `4274f86` shares its source tree with `dc309d9`. See [rebuild sources](rebuild.md).
- **Direct requests.** July 9 OpenCode messages ask for an Arch Linux port. Nearby country-strategy prompts omit the project name. August 6 Code - OSS requests cover Make, terrain alignment, smooth zoom and independent panning. The [Makefile](../Makefile) uses hidden object and shader directories but puts the executable at the root. [Controls](../src/app.cpp) support Ctrl+WASD and middle drag. The [projection test](../tests/map.cpp) checks that Stockholm and Cape Town fit together. A visual judgment of zoom speed remains subjective.
- **Evidence limits.** Browser history preserves the titles “Create Map Game on Globe Guide” and “Globe Game Project Code Review” from July 26 through August 6. Neither transcript was recovered. The separate August 10 OpenCode exchange reviews the viewer. None of these records supplies a full gameplay specification.
