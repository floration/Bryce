# Bryce

A first-person survival and industry game in raw C++, Vulkan and Win32 (no third-party libraries). You wake on a
riverbank with nothing. From flint, sticks and clay you climb fifteen stages of technology, from the Stone Age to a
self-replicating seed that you send to another world aboard a ship you build. The game is won when that seed takes
root on the far world.

Made by q, with Claude (Anthropic).

## Playing

Run `Bryce.exe` (Windows 10 or 11, a Vulkan graphics driver). Saves, settings and the field guide's sightings live in
`%APPDATA%\Bryce\` (Settings > About shows the folder and opens it). The stage tracker (H) always says what to do
next and where to find it; the recipe book (E) lists what you can make from what you have found so far.

The climb: Stone Age, Homestead, Pottery and Fuel, Copper and Bronze, Mechanical Power, Ironworks, Precision
Machining, Steam, Local DC, AC and Electrical Control, Electronics, Computing, Chips and Automated Construction,
Self-Replicating Industry, and the Interstellar Seed Mission. Along the way you keep warm, fed, watered and rested
through the seasons, deal with weather, sickness, wildlife and the dark, and build whatever you like with the
blocks, paint and canvas the climb gives you. Five difficulties, from Peaceful to Master.

## Controls

WASD move, Space jump or swim up, Shift sprint, C or Ctrl crouch (won't walk off edges). Mouse look.
Hold the left button to break what you aim at; the right button uses a station, places a block, reads a document or
fills a pot. 1-9 or the wheel: hotbar. E: pack and recipe book. Q: drop one. J: field guide. M: map. H: goals and
the stage tracker. Esc: pause and settings. F11: fullscreen. Settings > Controls rebinds the keys.

Controller (XInput: Xbox pads and pads that act like one): left stick walk, right stick look, A jump, B crouch,
left stick click sprint, RT break/strike, LT use/place, LB/RB hotbar, Y pack, X drop one, d-pad up field guide,
d-pad down goals, View map, Menu pause. On screens the left stick moves the pointer and the d-pad jumps between
buttons and slots; A clicks, X right-clicks, Y shift-clicks, B goes back, the right stick scrolls. Settings >
Controller rebinds the buttons and sets look speed, invert look and vibration.

## Building

Windows: MinGW-w64 `g++` on PATH and the Vulkan SDK (`VULKAN_SDK`). `build.bat` makes a development build
(with the headless self-test); `build.bat -Release` makes the build players get.

Linux (cross-compile to Windows): `tools/build_linux.sh` (or `tools/build_linux.sh release`); needs
`g++-mingw-w64-x86-64`, `glslang-tools` and the Vulkan headers.

```
build\Bryce.exe -selftest [section]   headless self-test of the whole climb (dev builds; report in selftest_report.txt)
build\Bryce.exe -dev                  debug keys
tests\run_tests.bat                   unit tests: world generation, pack, crafting, pottery, save/reload
build/pacing                          the pacing tool (tools/pacing.cpp): how long each stage takes
```

The self-test sections are catalog, craft, process, research, blocks, items, start, climb, canvas, save and voyage.
Every build is checked with it before it goes out; `notice/NOTICE.txt` says what changed in each build and what to
playtest.

## Layout

- `src/blocks.*` block and item ids (stable, append only); `src/voxel.*` chunks, ray casts, saves of edited chunks;
  `src/gen.cpp` terrain; `src/pack.*` the inventory; `src/recipes.*` crafting; `src/pottery_core.*` pottery rules.
  These need no window or GPU and are tested in `tests/`.
- `src/mesh.cpp` greedy chunk meshing with classic light (`src/lightmap.*`); `src/play.cpp` the player;
  `src/station.cpp` pottery in the world; `src/ui.cpp` HUD and screens; `src/save.cpp`; `src/app.cpp` window and loop.
- `src/vkr.*` renderer, `src/sky.cpp` + `shaders/` sky and lighting.
- `src/lang.*` the string table: text the player reads is written `TR("English")` (or `TRF`, `TRN`); `lang/<code>.txt`
  translates it (built in via `src/bryce.rc`, or dropped in a `lang\` folder next to the exe). `python tools/strings.py`
  lists every string into `lang/template.txt` and updates the language files. Fonts carry Latin, Latin Extended-A and
  Cyrillic (`src/glyphs.h`, `tools/hudfont.py`).
- `tools/atlas.py` builds `src/atlas_data.h` from the 16x16 textures in `assets/tex/` plus provisional tiles and icons.
