# Bryce

A procedural first-person shooter / base-builder in raw C++, Vulkan and Win32. No third-party libraries:
everything (terrain, meshes, font, music, sound effects) is generated in code.

Theme: **Hearth & Wild**, a handmade frontier homestead in an overgrown wilderness over the ruins of a fallen crystal
civilization. Textures, UI and sound follow the style guide in [docs/THEME.md](docs/THEME.md).

## Build

Requirements: MinGW-w64 `g++` on PATH and the Vulkan SDK (`VULKAN_SDK`, default `C:\VulkanSDK\1.4.363.1`).

```
build.bat
build\Bryce.exe
```

Options: `-validate` turns on Vulkan validation (log in `build\bryce_log.txt`), `-smoke N` runs N frames unattended and exits.

## Controls

WASD move, Shift sprint, C crouch (slow, no falling off edges, always places; dives in water), hold Space to keep jumping, Space jump / swim (double jump with boots), Q dash (boots). Middle click picks the block or object you look at into your hand.
1-9 hotbar (mouse wheel cycles). Every tool fights, mines and digs at its own efficiency; tool tier gates ores. LMB attack / harvest, RMB dig. The Build Hammer places (LMB) and removes (RMB) pieces.
Build mode: Q/E piece, R rotate, Shift+LMB paint. Tab recipe book, E open chest, H eat berry, M music, F11 fullscreen, Esc pause, N (on pause screen) new world.

## Progression

Stick > Workbench: stone axe/pick > Forge: copper gear > **Grove Warden** (forest arena) > iron drill, blaster, jump boots
> gold & crystal > **Dune Colossus** (desert arena) > Arcane Anvil: crystal drill, Prism Lance > ruby > **Prism Tyrant** (snow peak, final boss).
Ruins hold guarded chests with loot and vitality shards. Lamps stop wild spawns near your base. The game autosaves to build\save.dat.

## Layout

- `src/vkr.*` Vulkan renderer (sky, terrain slots, instanced primitives, viewmodel, HUD, GDI-built font atlas)
- `src/world.*` noise terrain, biomes, resources, chunk streaming
- `src/audio.*` waveOut mixer: synthesized SFX and adaptive generative music with reverb
- `src/main.cpp` window, input, player, weapons, mobs, harvesting, HUD
- `shaders/` GLSL compiled with glslc by `build.bat`

## Roadmap

1. Playable FPS on procedural terrain, mobs, harvesting, procedural audio (build 1)
2. Building, digging, crafting, upgrades, ruins, three bosses and the full progression loop (build 2)
3. (merged into 2)
4. Automation (drills, conveyors, smelters)
5. Enemy bases that scout and raid you without destroying your base, and can be farmed
6. Dungeons and boss arenas with unique loot that gates progression
7. Stunning sky pass:
   - Day: raymarched volumetric clouds lit by sun and skylight, physically based atmospheric scattering (Rayleigh/Mie) so colors shift as the sun dips, warm bounce light on cloud undersides, god rays.
   - Night: dense star field, a big galaxy band, distant galaxies and nebulae, drifting asteroids and shooting stars.
