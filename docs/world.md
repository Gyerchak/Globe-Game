# World sandbox

Choose **World sandbox** on the title screen or press **B**. This mode is a separate solo simulation. The original Age of Sail campaign and its hosted multiplayer rooms still use annual turns.

## Start a world

- **Earth** samples the prepared Earth atlas at the centers of the simulation cells. Changing the seed varies climate and settlement placement while preserving Earth's initial elevation.
- **Generate planet** constructs new continents. Raise the sea level to flood lowlands. Age softens mountain ridges, core activity affects uplift, and radius changes the number of simulated plates. These are game parameters. They do not predict geological history.
- The two options share a 512 × 256 grid with six neighbors per cell and an east-west seam. Drainage gathers over connected slopes. Rivers wear down terrain. Land and sea provinces grow independently from centers spaced by latitude and land area.

![A generated district, settlements and roads](district.png)

## First steps

1. You start at the capital of Aster with the clock paused. Your century charter asks for three schools, five markets and six roads.
2. Build a **School**. Choose another settlement, shown as a diamond, and build a **Market** there. Capitals are stars.
3. Select a town and build a **Road**. It finds the nearest town reachable across land without an existing direct connection. Trade favors different resources and markets at the ends. Long routes carry less.
4. Choose **Play** or press **Space**. Each tick advances ten simulated minutes. The calendar uses 30-day months and twelve months per year. Speed 0 takes one tick per second. Speed 8 advances one day per second, and speed 14 advances one month per second. The menu pauses time.
5. Check the **People** and **Weather** layers. Climate and soil affect growth. Storms and extreme temperatures reduce capacity. People move along roads towards more attractive towns. Schools raise knowledge, which spreads along trade routes.
6. Claim a neighboring province or settle neutral land to expand. Use **Capital** on another owned town to move the seat of government and change that province's center.

Your treasury receives two gold plus a third of trade volume rounded down each month. Other countries invest in their capitals and expand towards productive land. The simulation stops advancing after 100 years. The charter is a goal, not a prerequisite for continued play.

## Controls and saves

Use the mouse or touch to select a cell. Right drag or drag a finger to rotate, then scroll or pinch to zoom. **Orbit** returns to the global view. **Go home** centers the capital. **L** toggles the hex grid, **G** changes layers, and number keys **1–7** issue the orders shown on the left. **Almanac** opens the guide, save and exit controls.

**Save world** or **F5** writes a separate `saves/world.sav` journal. Returning to the title screen saves changed worlds. **Resume world** reloads your last sandbox paused. Starting and saving a new world replaces that slot. Keep the same game version when exchanging saves. The journal recreates the planet from its seed, settings, time and orders.

## Reading the map

| Layer | What to look for |
| --- | --- |
| Terrain | Rivers, forest, elevation and coastlines |
| Realms | Country colors, province boundaries and selected land |
| Weather | Blue to red for temperature, cyan rain, ivory snow, purple storms |
| Goods | Gold grain, green timber, slate iron, orange copper, white salt and blue fish |
| People | Amber population, cyan knowledge, pale cells with both |

Wind and current values are east and south components in simulation units. Cloud and soil are percentages. Weather evolves by simulated day. The economy updates monthly. The Earth mode models fictional countries and conditions on real geography.
