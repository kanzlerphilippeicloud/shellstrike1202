---
name: Blender Character Modeling
description: Generate and revise original low-poly Shellstrike character and shell models in Blender with the project's bpy script.
---

# Blender Character Modeling

Use this project skill when creating or changing 3D pilots, shell props, or other original game models.

## Project workflow

1. Read `tools/blender/generate_characters.py` before changing generated geometry.
2. Keep characters and props original; do not reproduce protected franchise characters, logos, or game assets.
3. Run the generator with Blender in background mode from the project root:
   `blender --background --python tools/blender/generate_characters.py`
4. The script writes editable `.blend` files and runtime `.glb` files under `assets/models/`.
5. Inspect the exported models in Blender before integrating them with the game. Keep the Three.js procedural pilots as a fallback if a model fails to load.
6. Update the Three.js model loader and README when model names or export formats change.

## Model conventions

- Blender scene units are meters, Z is up, and each pilot faces local `-Y`.
- Keep the low-poly style readable at a distance, with separate materials for body, accent, face, and green shell pack.
- Keep the green segmented projectile visually distinct from the pilots' shell backpacks.
- Never put generated `.blend1` backups, temporary renders, or Blender cache files in the repository.
