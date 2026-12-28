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

**Save world** or **F5** writes a separate `saves/world.sav` journal. Successful orders create a checkpoint. While time runs, the game also checkpoints at 30-second intervals. Returning to the title screen saves changed worlds. If saving fails, the game stays in the paused simulation. **Resume world** reloads your last sandbox paused. Starting and saving a new world replaces that slot. Keep the same game version when exchanging saves. The journal recreates the planet from its seed, settings, time and orders.

## Reading the map

| Layer | What to look for |
| --- | --- |
| Terrain | Rivers, forest, elevation and coastlines |
| Realms | Country colors, province boundaries and selected land |
| Weather | Blue to red for temperature, cyan rain, ivory snow, purple storms |
| Goods | Gold grain, green timber, slate iron, orange copper, white salt and blue fish |
| People | Amber population, cyan knowledge, pale cells with both |

Wind and current values are east and south components in simulation units. Cloud and soil are percentages. Weather evolves by simulated day. The economy updates monthly. The Earth mode models fictional countries and conditions on real geography.

## Terrain workshop

Choose **Edit terrain** during world setup or inside the Almanac. The editor works on a copy. Cancel returns to the paused world. **Build new world** generates new rivers, countries, resources and people from your changes. It starts a new simulation. Export the terrain if you want to reuse it independently.

![Terrain workshop](editor.png)

- Paint with the left mouse button or one finger. Rotate with the right mouse button or a two-finger drag. Zoom with the wheel or pinch.
- Choose Raise, Lower, Sea, Land, Hills or Blend. Radius zero edits one hex. Strength affects Raise and Lower. The brush wraps around the date line and spans more longitude near the poles.
- A stroke counts as one operation. Undo and redo retain up to 32 operations. Desktop shortcuts are Ctrl+Z and Ctrl+Y.
- **Save map** writes `saves/terrain.pgm`. **Load map** reads that file and can be undone. Exchange binary PGM (P5) images at 512 × 256, one byte per cell, north first and west on the left. Maximum gray value is 255. Files from the editor record sea level in a comment. A file without that metadata uses the current level.
- A generated campaign save embeds its custom starting heightmap. Loading it does not depend on the exchange file.

## State orders

![Research and an army at the capital](strategy.png)

Each month the simulation resolves growth, trade and migration before advancing your research, military and diplomatic orders. **Countries** or **Tab** pauses time, compares economies and lets you select another capital.

1. Choose a friendly town with at least 48 residents. **Recruit** transfers up to 24 residents into an army of up to 120. **Train** improves a stationary army up to three times. Recruit at its current town to reinforce it.
2. Select another land cell and **March**. The army follows a route that accounts for roads, rivers, forests, mountains and open water. Storms slow travel. Troops need monthly supplies and take losses in storms or when money runs out.
3. **Research** funds one invention at a time. Knowledge and schools at your capital increase study speed. Cartography improves sailing, Logistics improves movement, and Medicine reduces attrition.
4. Choose a foreign power and **Pact** to exchange gold and knowledge. Select **End pact** to withdraw. Only one pact and one war can be active at a time.
5. Declare **War** on another power to enter its territory. Rivals march toward your capital. Combat uses troop numbers, training, home ground and terrain. Occupation and victories increase war score.
6. **Peace** becomes available after three months or at +10 score. Gold changes hands according to the score and available treasury. **Annex** instead requires +10 and a stationary army in the selected non-capital enemy province. Defeat at −30 forces peace. Peace begins a twelve-month truce.

The sandbox is a solo strategy model with one field army per side. It does not simulate a complete historical economy. Version 0.3 reads v0.2 journals. Its new journals include strategy orders and are not readable by older versions.
