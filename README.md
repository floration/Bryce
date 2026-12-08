# Bryce

A first-person industrial survival game in raw C++, Vulkan and Win32 (no third-party libraries). You start on a
riverbank with nothing; the campaign runs from clay and stone to a self-expanding industrial network.

This is a rebuild: none of the earlier Bryce gameplay carries over. Each system is recreated to fit the new design,
one increment at a time. Kept from before: the Vulkan renderer, the sky, the window plumbing and the math.

## Build

Requirements: MinGW-w64 `g++` on PATH and the Vulkan SDK (`VULKAN_SDK`, default `C:\VulkanSDK\1.4.363.1`).

```
build.bat
build\Bryce.exe              play (autosaves to build\world.sav)
build\Bryce.exe -pottery     a new world with the pottery stations and materials in your pack
build\Bryce.exe -smoke 600   unattended run with a pottery self-test; log in build\bryce_log.txt
tests\run_tests.bat          headless tests: world generation, pack, crafting, pottery, save/reload
```

## Controls

WASD move, Space jump/swim up, Shift sprint, C or Ctrl crouch (won't walk off edges). Mouse look.
Hold left button: break the block you aim at. Right button: use a station, place a block, read a document,
fill a pot from water. 1-9 or the wheel: hotbar. E: pack and crafting. Q: drop one. Esc: pause. F11: fullscreen.
Spectator (F6): fly; F5 jumps to the world's east edge and back.

Controller (XInput: Xbox pads and pads that act like one): left stick walk, right stick look, A jump, B crouch,
left stick click sprint, RT break/strike, LT use/place, LB/RB hotbar, Y pack, X drop one, d-pad up field guide,
d-pad down goals, View map, Menu pause. On screens the left stick moves the pointer and the d-pad jumps between
buttons and slots; A clicks, X right-clicks, Y shift-clicks, B goes back, the right stick scrolls. Settings >
Controller rebinds the buttons and sets look speed, invert look and vibration.

## Now in the game (increment A, clay to pot)

- A world 2,000,000 blocks across (X and Z from -1,000,000 to 999,999, with an edge you cannot pass) and 4096 blocks tall (Y -3071 to +1024, ocean at Y 0) stored in sparse 16x32x16 sections: lowland,
  uplands with snow caps, coasts, and a river that steps down to the sea.
- A riverbank start: finite water, a clay bank a few steps away, trees, tall grass, reeds, loose stones and flint.
- Hand crafting from the pack: cordage, flint knife, stone axe and hammer, digging stick, planks, sticks, paper,
  field notebook, and the pottery stations.
- Pottery: study table, potter's bench, drying rack, rough kiln, pin board; a written method enables batches.
- Death leaves everything you carried in a pile where you fell.
- Timings in `build\pottery.cfg` (see `tests\pottery.cfg.example`).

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
