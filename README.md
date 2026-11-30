# Bryce

A procedural first-person shooter / base-builder in raw C++, Vulkan and Win32. No third-party libraries:
everything (terrain, meshes, font, music, sound effects) is generated in code.

## Build

Requirements: MinGW-w64 `g++` on PATH and the Vulkan SDK (`VULKAN_SDK`, default `C:\VulkanSDK\1.4.363.1`).

```
build.bat
build\Bryce.exe
```

Options: `-validate` turns on Vulkan validation (log in `build\bryce_log.txt`), `-smoke N` runs N frames unattended and exits.

## Controls

WASD move, Shift sprint, Space jump / swim up, LMB use tool, 1/2 or mouse wheel switch tool,
F11 fullscreen, M music on/off, F1 help, Esc pause.

## Layout

- `src/vkr.*` Vulkan renderer (sky, terrain slots, instanced primitives, viewmodel, HUD, GDI-built font atlas)
- `src/world.*` noise terrain, biomes, resources, chunk streaming
- `src/audio.*` waveOut mixer: synthesized SFX and adaptive generative music with reverb
- `src/main.cpp` window, input, player, weapons, mobs, harvesting, HUD
- `shaders/` GLSL compiled with glslc by `build.bat`

## Roadmap

1. Playable FPS on procedural terrain, mobs, harvesting, procedural audio (build 1)
2. Building and crafting a base
3. Weapon, tool and movement upgrades
4. Automation (drills, conveyors, smelters)
5. Enemy bases that scout and raid you without destroying your base, and can be farmed
6. Dungeons and boss arenas with unique loot that gates progression
7. Stunning sky pass:
   - Day: raymarched volumetric clouds lit by sun and skylight, physically based atmospheric scattering (Rayleigh/Mie) so colors shift as the sun dips, warm bounce light on cloud undersides, god rays.
   - Night: dense star field, a big galaxy band, distant galaxies and nebulae, drifting asteroids and shooting stars.
