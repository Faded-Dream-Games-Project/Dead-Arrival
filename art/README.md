# Silas · Yard 17

Open `Silas_Yard17.blend` in Blender 4.3. Press **Space** to play the walk cycle or **F12** for the portrait. The lights, platform and cameras are hidden in the modeling viewport. The mesh, armature and both 2048 × 2048 texture maps are packed into the file.

The game loads the model from `assets/models/yard17.glb`. This file contains one skinned mesh, the color map and eight clips. The smaller `yard17_far.glb` shares its rig, color map and animations at runtime. The original cube renderer remains available if the primary character asset is missing.

## Editing the character

Select the motion rig in the Outliner and choose an action in the Action Editor. Keep the corresponding NLA track names for export.

| Action | Frames at 30 fps | Use |
| --- | --- | --- |
| Stagger | 1–43 | Walker |
| Sprint | 1–23 | Runner |
| Lunge | 1–27 | Reaching or climbing |
| Idle | 1–65 | Sway |
| Collapse | 1–29 | Death and final body pose |
| Unearth | 1–55 | Claw out of a grave |
| TearHigh | 1–41 | Reach for a high board |
| TearLow | 1–41 | Crouch and pull a low board |

The rig stands 1.92 m tall at rest. The walking pose measures roughly 1.85 to 1.89 m as the knees bend. The origin is at the feet. The character faces Blender −Y and exports facing +Z with +Y up. The shader supports up to 32 joints. Keep the color map as a packed PNG named `Yard17_Albedo.png`. Cycles also uses `Yard17_Surface.png` with height in red, roughness in green and eye emission in blue.

## Re-export after editing

Save the scene and run the following command at the project root using Blender with the glTF exporter and NumPy available to its Python interpreter.

```sh
blender -b art/Silas_Yard17.blend --python-exit-code 1 --python tools/export_yard17.py
```

The exporter also checks the project-local `deps/blender-python/` for NumPy if Blender needs it.

The command replaces both GLBs. To preview the files elsewhere, append `-- /path/to/preview`. Restart the game to reload them. No compilation is needed for mesh or texture changes.

## North Junction

Open `North_Junction.blend` in Blender 4.3. The Warden, gloves and equipment are separate vertex-coloured meshes in named collections. The two leg meshes and coat hem start hidden to avoid overlapping the survivor. Solid view with the **Attribute** colour setting shows the palette. The full body is a static mesh for the gallery and results camera. During play, the game moves the separate gloves and legs in `src/crew.c`.

The following command regenerates the original display scene and Warden meshes. The current weapon set is built separately below. Save manual edits under another filename first. The script replaces `art/North_Junction.blend` and the generated files in `assets/models/crew/`.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/build_crew.py
```

The four additional survivors use the same mesh helpers. Rebuild their 24 GLBs separately with Blender 4.3.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/build_survivors.py
```

Each survivor has one full body, two gloves, two legs and a coat hem. File prefixes match the survivor IDs in `src/dialogue.c`. The two pistols share a single GLB. The renderer mirrors the second grip in first person.

The game expects one GLB per equipment ID. Meshes use vertex colour, +Y up and a local origin for the first-person view. Each inventory GLB contains two meshes sharing the same local origin. The shorter mesh along Z is the movable prop, named .Magazine for ordinary items and .Cell for fictional specials. Keep its painted details in that mesh. The gallery computes its pivot from the combined bounds. The animation uses the movable mesh's own centre. Run `./build/dead_arrival --shifttest` to check the model imports and shaders.

## The Last Transfer

Open `Last_Transfer.blend` in Blender 4.3 and press Space. At 24 fps the timeline follows a complete 62-second circuit. The markers at frames 1, 373, 745 and 1117 show the stops at Central, Foundry, Central and Rime Basin. The four door panels have their own animation tracks. Roofs are hidden for overhead inspection. The station uses vertex colours with simple colour blocks for the game collision geometry. The game applies its own textures, snow and lighting.

Rebuild the scenery and set pieces before assembling the Blender study. Save manual edits separately before regenerating. The runtime reads the exported GLBs and uses `src/transit.c` for movement and boarding. The first-person interaction poses live in `src/crew.c`.

## Snow Drop scenery and sound

The following commands rebuild the shipped assets. Use Blender 4.3 with NumPy and the glTF exporter for the Blender commands. Rebuilding the audio bank requires Python 3, FFmpeg and SoX on the command path. The game plays the committed WAVs directly. See the [foley sources](foley/README.md) for recording credits and licensing.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/bake_winter.py
blender -b --factory-startup --python-exit-code 1 -P tools/build_scenery.py
blender -b --factory-startup --python-exit-code 1 -P tools/build_setpieces.py
blender -b --factory-startup --python-exit-code 1 -P tools/build_transfer.py
blender -b --factory-startup --python-exit-code 1 -P tools/title.py
python3 tools/gen_assets.py --sounds
python3 tools/gen_assets.py --check
```

The scenery script reads the shipped map coordinates. It builds the church roof and belfry, the Orpheum, the signal lines, North Junction, the surrounding treelines and the lamp fixtures. Each level exports a separate vertex-coloured GLB with Y up. Collision and navigation stay in the map file. After moving a lamp or a structure, rebuild the companion scenery and check the new paths.

The title portrait comes from the first camera in the character scene. The map previews in `assets/ui` are stills from the game. Only the title lettering is generated by `tools/title.py`.

## Pickup models and bottle caps

Open [Zombie_Drops.blend](Zombie_Drops.blend) in Blender 4.3 to edit the skull, supply case and sale tag. Each pickup has its own collection. The game reads the exported GLBs in `assets/models/crew/` and lights the vertex colours with the equipment shader. Export each object at the origin with its `Paint` attribute active. The side-by-side arrangement in the Blender scene is for inspection.

The game loads one transparent 256 × 256 PNG from `assets/ui/perks/<id>.png` per perk ID in `assets/perks.cfg`. Both the HUD and the machine use this texture. The vector artwork is in `tools/build_badges.mjs`.

To rebuild the generated assets from the repository root, use Blender and Node with `gdk-pixbuf-thumbnailer` and SVG support. The Blender command replaces the scene and all three pickup GLBs.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/build_drops.py
node tools/build_badges.mjs
```

## Weapon models and first-person hands

The game uses the individual GLBs in `assets/models/crew/` for the inventory, mystery box and foreground camera. Import a GLB in Blender to inspect the named moving parts. The original North Junction display wall still shows the historical props.

From the project root, use Blender 4.3 to generate a single weapon, a list of IDs, or the inventory. The exporter writes the corresponding GLBs and updates `rigs.cfg`. Its Blender pass uses a short-range ray cast for seam shading. Running the Python scripts without Blender produces a quick preview without that bake.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/armory/guns.py -- double_barrel
blender -b --factory-startup --python-exit-code 1 -P tools/armory/guns.py -- all
blender -b --factory-startup --python-exit-code 1 -P tools/armory/hands.py
```

Keep the first five mesh groups in frame, feed, action, trigger and barrel order. Extra groups hold mechanism-specific parts. Artist coordinates run laterally, vertically and forward. The exporter converts them to game coordinates and records grip, sight, action and pivot locations in the rig table. The first UV channel stores baked occlusion and material index. Noise and grain follow the surface in object space. The opaque colour attribute uses alpha 254 to select the weapon shader path.

The front sight's upper edge and rear notch share the same height. At full aim the renderer places that line on the camera ray. Weapon spread still applies around it. Twin 1911s use the right sight. The animation clock in `src/reload.c` drives both the hand poses in `src/crew.c` and the transfer from reserve to loaded ammo. Upgraded double-barrel bonus ammo transfers with the second shell.

### Inspection

Use a built game from the project root. The optional fourth command needs Python 3 and FFmpeg with libx264. It prints a local HTML gallery path. Open it in a browser and use the arrow keys to step between guns. Each clip shows the ammo counter at normal reload speed. To review a nonempty reload directly, pass the amount still loaded as the last argument to the game.

```sh
./build/dead_arrival --armory double_barrel build/both.png
./build/dead_arrival --armory double_barrel build/one.png 1
./build/dead_arrival --armory catalog build/catalog.png
python3 tools/armory/review.py
```
