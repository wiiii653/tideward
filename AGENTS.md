# Tideward

Tideward is a single-player C++17 and SDL2 action game for Linux, Windows, and macOS. Artwork and music are generated in code. Keep additions consistent with the existing visual style and the offline runtime.

## Code map

- `src/game.hpp` declares the simulation. Combat is in `src/game.cpp`, routes and expedition progression in `src/routes.cpp`, and persistence in `src/save.cpp`. Keep simulation independent of SDL and frame rate.
- `src/main.cpp` runs the fixed 120 Hz SDL loop. `src/screens.cpp` handles screen transitions and mouse hit areas, and `src/input.cpp` maps keyboard and controller input. Use the same actions for equivalent controls and exercise navigation through `Game`.
- `src/view.cpp` composes arenas on a 960 × 540 logical canvas. The scenery, figures, effects, and menus live in separate `view_*.cpp` files. Share hit areas through `src/view_layout.hpp` and common colors through `src/view_palette.hpp`.
- `src/view_backdrop.cpp` paints each place once, in layers, and `src/view_scene.cpp` lights and scrolls them. `src/view_map.cpp` paints the region maps. Both are slow enough to notice, so prepare a layer at a time before it is needed.
- Draw shapes through `Canvas`, which puts them on whole art pixels. SDL clips its own lines against the unscaled viewport and drops most of them on the pixel-art stage.
- `src/sound.cpp` synthesizes music and effects. `src/options.hpp` defines preferences, which are saved separately from the expedition.

## Build and verify

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Use CMake 3.20 or newer and SDL2 2.0.18 or newer. The `expedition` test checks rules and checkpoint loading. The `renderer` test uses SDL's dummy drivers and exercises menus, training, every strike on every input device, a full campaign, and replays. For visual changes, capture and inspect the relevant frames on Linux.

```sh
mkdir -p /tmp/tideward-captures
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/Tideward --smoke /tmp/tideward-captures
```

Preserve loading of earlier checkpoint formats when changing persistence. `TIDEWARD-8` stores combat style. Versions 4 through 7 retain the character choice and default to Balanced style. Versions 1 through 3 load as the Knight. Cover any new format or migration in the expedition test. Keep tests isolated from the player's real checkpoint.

Use `cmake --install build --config Release --prefix ./package` to stage a distributable build. Verify the Windows package includes `SDL2.dll` alongside `Tideward.exe` when using shared SDL2. Keep generated build directories and packages out of source control.

## GitHub releases

Set the version in `CMakeLists.txt`, then tag the release commit with the matching `vMAJOR.MINOR.PATCH` tag. The Release workflow builds and tests the Linux and Windows x86-64 packages and the universal macOS app, then attaches them to the GitHub release. To rebuild an existing tag or fill in missing downloads, run Release manually with that tag. Leave the tag blank to build the selected branch and get the macOS ZIP as a workflow artifact. Published downloads keep their original contents on reruns.
