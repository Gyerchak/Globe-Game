# Initial build verification on 28 December 2026

This report covers `aed774e`. See [the performance update](performance.md) for the latest paired measurements, validation and display defaults.

Tested locally on CachyOS, KDE Wayland and NVIDIA GeForce RTX 3060, driver 620.85.02. SDL 3.4.22 selected the Vulkan driver.

## Checks

- A clean Clang 23 C++23 release rebuild and a separate GCC 16 build from the staged sources both passed. The GCC build ran with only the tracked 8K atlas and land ranges. The main build had the local 32K detail cache.
- `make test` checks the Vulkan 1.0 SPIR-V, projection, picking, roll, pan, longitude wrap, graph connectivity, orders, contracts, truce, combat, AI, victory, defeat, save replay and malformed input. The six scripted wins occurred between 1518 and 1522. This tests that each starting position can win under the tested policy. It does not measure human difficulty.
- The campaign suite passed GCC AddressSanitizer and UndefinedBehaviorSanitizer. These checks cover the simulation, not the graphics driver.
- `./Globe --validate --smoke` passed on the RTX 3060 at 1440 by 864 and 960 by 540 without Vulkan validation messages. The test selects Riga on the map, settles it, returns through a route link, buys a market, checks the treasury, opens standings, tests cursor-anchored zoom and loads map modes. In-engine PNG captures were reviewed for the title, campaign, atlas, hex grid, guide, menu, standings and defeat.
- The two source rasters were checked using GDAL and sampled previews. A repeat bake produced identical output and the reduced height and coverage channels were compared against all 33,554,432 source blocks. The province import rejected duplicates and checked full land and sea coverage. REA could not parse the PNG files and rejected the large TIFF and raw grids over 128 MiB. No original executable was launched.

## Local rendering benchmark

```sh
./Globe --size 1920 1080 --benchmark 2400
```

One uncapped run with VSync off, 60 warm-up frames per scene and a GPU idle wait at each measurement boundary. The benchmark checks the submitted frame count. Times include CPU and GPU throughput, not display refresh or input latency.

| Scene | Mean time per submitted frame | 95th percentile submission interval |
| --- | ---: | ---: |
| Rotating atlas | 0.33 ms | 0.50 ms |
| Campaign map with HUD | 0.47 ms | 0.63 ms |
| Local survey grid | 0.42 ms | 0.55 ms |

Peak process resident memory reported by GNU time was 532,352 KiB for this run. This excludes separate device allocations. Actual results vary with driver, window system and load. This build defaulted to VSync and a 120 fps cap. No frame-rate comparison to the old executable was made.
