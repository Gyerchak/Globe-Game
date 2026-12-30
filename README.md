# Globe

[Download the latest release](https://github.com/Gyerchak/Globe-Game/releases/latest) · [Grand campaign](docs/world.md) · [Map survey](docs/map-system.md) · [Hosted play](docs/multiplayer.md) · [Notices](NOTICE.md)

## Crowns & Countries

Choose **Grand campaign** or press **Enter**. Begin in 1444, 1836 or 1936. Pick Earth, generate a planet or paint your own terrain. Use **Draw borders** to assign starting provinces and move their centres. The countries and families are fictional. To switch sides, open **Countries**, visit a capital and choose **Rule here** before your first order or clock tick.

Press **L twice** to survey a location. The map shows the original Earth land and sea IDs, province, elevation and estimated local conditions. Follow drainage on Terrain, compare wind and currents on Weather, or inspect monthly migration on People.

![Aster in 1444 with the capital of Norwood selected and the original Earth relief beneath political borders](docs/illustrated-atlas.png)

Click a **year** on the title screen to open setup in that era. Zoom from shields and country names down to towns, roads, fields and river courses. Click the inset map to move the camera. **N** toggles names and **T** toggles routes.

- **Politics** shows the balance of power in the cabinet alongside prices, living conditions and migration.
- Open **Court → Family tree and traits** to compare the [heir and both parents](docs/lineage.png). Select a relative to see which skills came from tutoring.
- Open **Military → Supply map** to [estimate supply on the march](docs/supply.png). Select a friendly counter to switch corps in solo play.

Try building a school at your capital, then forming a cabinet in **Politics**. Teachers gain influence as education spreads. Establish a trade pact to ease migration, marry your heir abroad, or develop the province and tax its surplus. Later, build arsenals and send several corps on planned offensives. Press **Enter** to advance one month, **Space** to play or pause and **Tab** to compare states. Hold first place at the start of 2036 to win. The [campaign guide](docs/world.md) explains the choices and [design notes](docs/design-audit.md) trace their origins.

## Age of Sail

Command one of six maritime powers on a rotating Earth. Settle ports, secure trade goods, negotiate pacts and take territory. You have two orders each year. Reach 160 prestige first or lead the standings at the end of 1550.

![Globe with the Baltic League selected](docs/frontispiece.png)

## First voyage

Run `./Globe` from this folder. The executable finds shaders and data relative to itself. For the first voyage, choose **Baltic League** and **New voyage**.

1. Click **Riga** on the map or in Connected Ports, then **Settle**.
2. Select **Gdansk** and **Build market**. You should have 38 gold remaining.
3. Choose **End year**. You now have 51 gold. Keeping grain and timber through 1503 earns a contract payment.
4. Open **Standings** and click a rival to visit its ports. Or expand west out of the Baltic via Copenhagen.

See the [campaign rules](src/game/RULES.md) for costs, defenses, contracts, trade and victory scoring. Names and borders are stylized. Play solo or share the alternate-history campaign with up to five friends.

## Multiplayer

Press **M**. Choose **Council 1444**, **1836** or **1936** to govern Aster together on a generated planet. Each player takes up to two orders a month. Use **Pass month** when finished. Everyone must pass before time advances. For competitive play, choose **Age of Sail** and take separate maritime powers.

Choose your LAN or private-network address and select **Host new game**. Share **Copy invite** privately. Friends use **Paste invite and join**. Claim a seat and mark ready after everyone joins.

Since v0.4, Android and iOS also include the same private-room multiplayer client as desktop. For mobile play, prefer the dedicated server so phone suspension does not interrupt the room. The separate `GlobeServer` executable runs headlessly. See [hosting, reconnects and turn rules](docs/multiplayer.md) and the [original design checklist](docs/design-audit.md).

![Copenhagen selected after the first year](docs/campaign.png)

## Explore Earth

Press **G** three times in Explore Earth for **Seafloor**. The map uses the GEBCO 2024 grid averaged to five arc minutes. Hover or tap to see signed elevation in meters. Blue contours and shading are a game visualization, unsuitable for navigation.

![Atlantic seafloor](docs/seafloor.png)

Use **Explore Earth** for a free camera without turns. **World** resets to a view that includes both Sweden and South Africa. Press **L** once for geographic lines and the 32K survey grid, twice for the old hex province IDs. Zoom in until individual cells become visible. The campaign uses 99 strategic port regions. The finer legacy hexes are for geographic inspection.

| Control | Action |
| --- | --- |
| Right drag or WASD | Orbit |
| Wheel or Z / X | Zoom |
| Middle drag, Shift + right drag or Ctrl + WASD | Pan |
| Q / E, Shift | Roll, faster keyboard movement |
| Left click, double click | Select, center |
| R, Home, left / right | World, selected port, cycle owned ports |
| G, L, T, N | Map layer, grid, routes, port names |
| 1 through 4, Space | Issue a listed order, end the year |
| M on the title screen | Open multiplayer |
| Tab, H, Esc | Standings, guide, menu or back |
| F or F11, F2, F3 | Fullscreen, hide HUD, performance readout |
| F5, F9 | Write or restore a manual save |

**Continue voyage** opens `saves/voyage.sav`. Starting a new campaign replaces this autosave. The separate manual slot is `saves/charter.sav`. Saves replay the recorded orders, so ruleset changes can affect compatibility. Display preferences live in `settings.cfg`. Installed builds keep saves and preferences under the SDL user data folder for Gyerchak/Globe. A Linux source checkout keeps them beside the game.

## Downloads

| Platform | Package |
| --- | --- |
| Windows x64 | Inno Setup installer |
| Linux x86-64 | AppImage, portable tarball, Arch, DEB, RPM and offline container |
| macOS Apple Silicon | DMG, ad hoc signed and not notarized |
| Android ARM64 | Test APK. A new debug signature may require a reinstall |
| iOS ARM64 | Unsigned IPA. Sign before installation |

The Linux helper verifies its downloads. Run `bash globe-linux.sh portable` for a per-user installation. Native package options are `arch`, `ubuntu`, `debian` and `fedora`. The container helper accepts the downloaded container archive and `client` or `server`. Keep your saves when upgrading.

## Build on Linux

Use Make, a C++23 compiler with `std::format`, SDL 3.4+, Vulkan with a working graphics driver, GLM, FreeType, libpng, pkg-config, glslc, ZeroMQ with CURVE and libsodium. On this Arch-based system the relevant packages are `base-devel sdl3 vulkan-icd-loader glm freetype2 libpng shaderc ttf-dejavu zeromq libsodium`. The standard fonts ship with the game. Tests also use `spirv-tools` and GPU validation uses `vulkan-validation-layers`.

```sh
make -j5
./Globe
make test
./Globe --validate --smoke
./Globe --size 1920 1080 --benchmark 2400
```

Make builds `Globe`, `.obj/`, `.shaders/` and a 157 MiB map cache at `.data/earth.map`. Keep the executable, `.data/`, `.shaders/`, `assets/art/`, `assets/fonts/` and optional local detail file together. If the cache is missing, run `make`. Use `make -B -j5` to replace a damaged cache or switch compilers. Linux, Windows and Android use Vulkan. Apple devices use Metal.

## Display performance

New profiles follow the display refresh rate with VSync. Existing profiles keep their saved settings. For maximum throughput during camera movement, open **Esc → Display**, switch VSync off and cycle the frame limit to **Uncapped**. This can cause tearing and raise GPU power use. The normal static board sleeps between events. F3 keeps the renderer active to sample frame times.

The benchmark disables VSync when supported and exercises rotation, the campaign view, detailed terrain, UI hover, rapid panning and the hex grid. See [measurements and test conditions](docs/performance.md).

The tracked 8K atlas and land ranges suffice for play. Deep zoom can use the optional local `assets/earth/detail.pack`. Run `make detail-pack` when you have the original 1 GiB `assets/earth/detail.bin`. The loader accepts either file. See the [map importer](import/README.md), [design sources](docs/rebuild.md) and [validation report](docs/verification.md). The MIT license covers the code. See [data and font terms](NOTICE.md).
