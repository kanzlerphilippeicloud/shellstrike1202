# Shellstrike: Icefront

> **Native macOS build:** Use `README_NATIVE.md` and build/open `build/macos/Shellstrike.app`. The native edition uses SDL3 + OpenGL and has the settings menu for player name, mouse/gamepad controls and graphics.

A small original 3D first-person arena-shooter prototype built with Three.js. It borrows the fast, compact feel of classic arena shooters and kart battles, but uses original pilots, effects, shell projectiles, and arena geometry.

## Play

Serve this directory locally (ES modules need an HTTP origin) and open the local page:

```sh
python3 -m http.server 8000
```

Then visit `http://localhost:8000`. The browser needs an internet connection to load Three.js from jsDelivr.

- **WASD** or **arrow keys** — move
- **Mouse** — look around
- **Hold left mouse button** — fire green shell projectiles
- **R** — reload
- **Shift** — drift boost
- **Escape** — pause / release mouse
- **Vollbild** — toggle fullscreen

Score five knockouts before the rival team. Shells bounce once off cover and arena walls. Rival pilots respawn after a knockout.

## First arena

**Frost Yard** is an original compact symmetrical ice arena inspired by classic small ice arenas such as fy_iceworld. Its geometry, visuals, pilots, and interface are drawn from scratch; no Counter-Strike or Mario Kart assets are included.

## Blender character workflow

This project includes a project-local OpenCode skill at `.opencode/skills/blender-character-modeling/` and an automated Blender Python generator at `tools/blender/generate_characters.py`. Once Blender is installed, run:

```sh
blender --background --python tools/blender/generate_characters.py
```

The script generates editable `.blend` source files and `.glb` exports for two original pilot characters and the green shell prop in `assets/models/`. The current game loads these GLB exports automatically and keeps its original procedural Three.js pilots and shell as fallbacks.

## Current build

Single-player local prototype; no network multiplayer, accounts, or downloaded game assets. Three.js is loaded from its public CDN at runtime.
