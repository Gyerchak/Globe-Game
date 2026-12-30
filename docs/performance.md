# Performance update

## Illustrated atlas · 0.9.0

On the same RTX 3060, four runs of each Clang build used the same packed 32K map, 1,600 × 900 Vulkan window, VSync off, 180 warm-up frames and 1,600 measured frames per scene. Run order was new, old, old, new, old, new, new, old. Values are medians of the four mean frame intervals in milliseconds with the campaign clock paused. The benchmark reports to the nearest 0.001 ms. This test measures throughput and includes the final GPU drain.

| Scene | v0.8.0 | v0.9.0 |
| --- | ---: | ---: |
| Political map | 0.318 | 0.342 |
| Parliament | 0.327 | 0.349 |
| Military | 0.327 | 0.351 |
| Survey | 0.304 | 0.315 |
| Pan | 0.296 | 0.300 |

The new campaign views cost about 0.023–0.024 ms more per frame in this test. The shader skips the interiors of opaque panels. River shading visits only connected edges. The renderer reuses visible sections for the resource and terrain markers even when the map needs no upload.

The illustrations use a single 1,254 × 1,254 RGBA texture (6.0 MiB) and the inset uses 128 KiB. Terrain and Realms now transfer a second 512 KiB plane in the same sections as the colour map, doubling the per-section bytes in those two views. The table for 0.8.0 below counts the main colour plane only. The dedicated server has no graphics dependency.

## Map survey · 30 December 2026

Compared with v0.7.0 at `3909168`, the native cell array fell from 88 to 40 bytes per cell. Persistent climate fell from 16 to 3 bytes per cell. At 512 × 256 that saves **7.625 MiB per simulated world** across those arrays. Coast distances are temporary during construction. The host and each client simulate a separate world. The optional packed reader caches up to 4 MiB of decoded terrain in a graphical client.

A GCC 16.2.1 C++23 test on one Ryzen 5 5600G core alternated four runs for each build with five warm-ups and 160 measured updates per scene. These are median CPU map painting times, excluding rendering, input and simulation. The same seed, layer, view, 1,440 × 900 viewport and selection sequence were used in both builds.

| Update | v0.7.0 full redraw | Visible sections | Bytes requested for upload |
| --- | ---: | ---: | ---: |
| Political map | 3.052 ms | 0.676 ms | 111,616 |
| Close survey | 3.034 ms | 0.041 ms | 6,144 |
| Orbit | 3.115 ms | 1.429 ms | 235,520 |
| Weather | 2.460 ms | 0.620 ms | 111,616 |
| Select another hex | 3.047 ms | 0.161 ms | 25,088 average |

The old transfer was 524,288 bytes in every case. The new transfer varies with camera position and visible boundaries. In 125 test views, 675,992 visible rays and their neighbouring samples matched the complete reference map.

The local lossless map packed 1,073,741,824 source bytes into 144,741,123 bytes. All 16,384 tiles matched. In a separate warm-cache test, 64 back-and-forth 321-pixel shifts averaged 241,223 requested payload bytes per window instead of 2,359,296. A raw-only and a packed-only 1,366 × 768 survey capture matched byte-for-byte.

**Frame throughput.** Four alternating runs per build on the RTX 3060 used Clang 23, Vulkan, 1,600 × 900, VSync off, 180 warm-up frames and 1,600 measured frames per scene. Median mean submission time was 0.324 → 0.334 ms on the political map, 0.338 → 0.357 ms on Military, 0.320 → 0.319 ms in the atlas survey and 0.244 → 0.232 ms in orbit. The moving-camera results are mixed. The largest gains came on map changes and memory use. A stationary, running solo world now waits for clock deadlines and input, limiting clock-only redraws to one every 16 ms at high speed. At minimum speed it can sleep for one second between ticks.

## Grand campaign · 30 December 2026

A fixed-seed weather cache stores 512 × 256 signed noise samples, one byte each. The prevailing wind shifts the lookup independently on each latitude. Three interleaved GCC C++23 trials of 1,080 daily steps produced median times of 2.574 seconds before and 1.591 seconds after the change on the Ryzen 5 5600G. All daily weather and economy hashes matched for a full year on seed 19, both with and without route-based migration.

The campaign simulation ran from 1444 to 2036 and replayed the same orders on Earth and a generated planet. Each run covered 592 years and 22 generations for the tested realm on seed 417. At the end, treasury balances were 485 gold on Earth and 562 on generated terrain. The first generated trial had 286,854 gold before the budget and starting territory changes. These runs test replay and long-term growth. A full history takes seconds to rebuild at load time.

A Clang 23 release build on the RTX 3060 submitted 1,300 frames per scene after warm-up at 1600 × 900 with VSync off. Mean time including GPU drain was 0.417 ms for the political globe, 0.385 ms for Politics and 0.399 ms for Military. Respective 95th-percentile submission intervals were 0.903, 0.753 and 0.826 ms. These are isolated throughput samples with the clock paused. They do not predict frame time during a full day or month update.

**Build regression.** Reusing simulation objects in the first council test build made Clang reject the LTO object format when the test link command omitted the compilation flags. This was introduced and corrected before release. The Makefile now retains link-time optimisation and explicitly enables test assertions. GCC and Clang both completed the test suites.

## Original campaign

Measured on 28 December 2026 on a Ryzen 5 5600G and NVIDIA GeForce RTX 3060, driver 620.85.02, KDE Wayland, SDL 3.4.22 and Clang 23. The baseline uses the source at `aed774e` with the same benchmark scenarios and live keyboard input disabled during captures. Both builds used the same map, resolution, quality and driver settings.

## Results

Four alternating pairs of fresh processes, with the order reversed on each pair. The table shows medians across the four runs per build. Each scene ran for 180 warm-up frames and 2,600 timed submissions at 1600 × 900 with VSync off. Lower is better.

| Measurement | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| SDL initialization through first frame submission | 673 ms | 232 ms | 66% |
| Peak process resident memory | 520 MiB | 167 MiB | 68% |
| Rotating globe | 0.284 ms | 0.257 ms | 9% |
| Campaign camera movement | 0.387 ms | 0.365 ms | 6% |
| Close survey view | 0.363 ms | 0.327 ms | 10% |
| Moving the pointer on a stationary campaign map | 0.393 ms | 0.234 ms | 40% |
| Fast terrain pan | 0.353 ms | 0.310 ms | 12% |
| Hex grid | 0.350 ms | 0.324 ms | 7% |

Frame times are elapsed throughput per submission, including the final GPU drain. They do not measure display refresh or input latency. The benchmark also reports p95 and p99 submission intervals. Peak memory is GNU time's maximum RSS, excluding dedicated GPU allocations. Startup excludes building the cache, audio, disk cache flushing and the compositor's display delay. Desktop load and GPU clocks varied during testing, so small changes in moving views are less certain than the startup, memory and hover results.

## CPU work

Three paired GCC 16.2.1 `-O3` trials on a pinned CPU measured median process CPU time. In 1,200 campaigns with 31,800 turns and whole-world reachability queries, time fell from 6.97 to 1.19 seconds. Restoring a completed campaign 1,200 times fell from 6.64 to 0.55 seconds. Both builds produced the same checksum and save bytes. Separate differential tests matched 73,531 output lines across 100 randomized edited game states.

## Changes and costs

- Make decodes the atlas and computes the two closest port centers and closest sea for each of 2,097,152 cells. The generated `.data/earth.map` costs 139 MiB of local storage and is rebuilt when inputs or the builder change. Two 8 MiB upload buffers replace the full CPU image and its full-sized staging copy.
- The 32K survey reader fills reusable transfer memory directly on a worker. It wraps at the date line, clamps at the poles and discards requests superseded by a large camera jump.
- A repeated view can reuse a map texture while drawing a fresh interface. This adds one screen-sized GPU image when used, about 8 MiB at 1080p. Moving views render directly. Idle panels and notifications wait for events or expiration. F3 keeps rendering for measurement.
- Shaders skip unused terrain, sky and border work. Routes reuse their spherical samples and skip invisible arcs. Port labels reuse projected positions and priorities.
- The AI computes reachable ports per decision, evaluates faction scores together and checks delivery contracts when due. Gameplay rules and the save format are unchanged.
- New profiles follow VSync without a second 120 fps software limit. Existing frame settings remain respected. To run uncapped, select **VSync off** and **Uncapped** in the game menu.

## Recheck

```sh
make -j5 all test
./Globe --validate --smoke
./Globe --size 960 540 --validate --smoke
./Globe --size 1600 900 --benchmark 2600
```

The main Clang build used the local 32K detail file. A clean GCC build from tracked files passed with the 8K fallback. Smoke tests exercised notification timing, camera jumps, wrapped terrain reads, UI input and campaign progression. Both builds passed without Vulkan validation messages. The simulation tests also passed UBSan.

At 1440 × 864 the title, atlas, campaign and trade captures matched exactly. The survey and hex images had two and three differing pixels respectively, with a maximum RGB difference of one step out of 255. REA identified the original ELF files but could not parse PNG, LLVM bitcode, SPIR-V or C++ inputs and rejected oversized raw map data. Independent checks included `spirv-val`, compiler builds, image comparisons, full atlas byte comparison, mask counts and runtime validation. The original executable was not run.
