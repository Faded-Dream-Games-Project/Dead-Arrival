# Dead Arrival

**A round-based survival first-person shooter inspired by the classic Nazi Zombies mode.**
You are alone. Board up the windows, buy weapons off the walls, gamble at the mystery box,
and survive as many rounds as the horde allows.

> Dead Arrival is a free fan project. It is **not** published (or ever planned to be published)
> on Steam or any other store. It is built with [raylib](https://www.raylib.com) **6.2** in
> plain C99 — no engine, no wrappers.
>
## Snow Drop

![Dead Arrival title screen](docs/screenshots/snow-drop.png)

The winter build is free to play. Build it from the `snow-drop-revival` branch, then run
`./build/dead_arrival` from the repository root. Choose **Single Player**, select
Normal, Hard or Nightmare, choose a survivor and pick a map. Local records are saved by map and difficulty.

| St. Aldric's Rest | Theater of the Damned |
| --- | --- |
| ![Bell tower and snow-covered churchyard](assets/ui/cemetery.png) | ![Chandeliers over the aisle at the Grand Orpheum](assets/ui/theater.png) |
| Cross the nave, open the crypts and follow the arches to the north memorial. | Reach the Midnight Salon through the lobby or the projection booth. |
| **Hollow Line** | **Frozen Railroad** |
| ![Trench dugouts and the central signal post](assets/ui/trenches.png) | ![North Junction station](assets/ui/frozen_railroad.png) |
| Follow the duckboards east to the Relay 07 shelter. | Descend from the ticket hall to Central and catch the next train to Foundry or Rime Basin. |

Each map has a [voiced radio contact](docs/RADIO.md). Listen at spawn and after round two. Captions appear automatically.

## Survivors

![The four voiced survivors](docs/screenshots/survivors.png)

Choose Mack Doyle, Ravi Sen, Elias Knox or Ada Cole for voiced weapon reactions.
Press **V** or click **Listen** on the survivor screen to preview a voice.
The original Warden remains available without pickup lines. See the
[recordings and captions](docs/SURVIVORS.md) or [play a short reel](docs/survivors.mp3).

The mystery box can now offer **Twin 1911s**. They alternate shots, take one slot
and share a 16-round ammo counter. The right and left magazines seat separately during a full reload.

## Zombie damage and wave progression

A shotgun pellet can take off the arm or leg it hits. Other guns need 65 damage
to that limb. A lethal headshot bursts the head into fragments. If the zombie
survives the hit, its head stays intact. Bullet holes follow the moving zombie, with the six most
recent hits visible. Impacts on walls and floors last up to 24 seconds.

Loss of an arm slows a zombie. One missing leg causes a limp. With both legs
gone, zombies pull themselves along the floor using whichever arms remain.
They can still lunge and bite even with no arms. A crawling runner moves at
the current round's walking speed, while a crawling walker moves at 28–45%
of its usual speed. Aim low to finish them.

Each wave checks the route from a window, grave or drop landing to the player
before spawning there. Buying a door makes newly connected entrances eligible.
When all usable windows are busy, the remaining zombies wait their turn.
If an empty wave has no usable entrance, a zombie can rise through nearby
reachable ground after three seconds.

## Perk machines and pickups

Each of the ten machines displays its own bottle cap. Look for the same cap
above your points after drinking the perk. A gold **II** marks an upgrade.

Walk over a glowing pickup to collect it. The red-eyed skull grants Instakill,
the blue supply case refills reserve ammo and grenades, and the burning price
tag starts a Fire Sale. Unclaimed pickups disappear after 30 seconds.
The [Blender scene](art/Zombie_Drops.blend) contains all three models.

## Nightmare

Start with one level of Stams 2000. Buy the second level from a Stams machine for
4,000 points. The opening wave includes two runners. Each round adds two more
until the entire wave runs. Runners need six metres of clearance. The game
prefers entries outside your view and can use distant drop points beyond the
blackout when all entries are ahead.

Nightmare inherits Hard's battery and flashlight. World visibility falls to zero
at nine metres. Windblown snow in outdoor zones persists even with cosmetic snow
disabled. The subway concourse and train interior are sheltered.

| Speed in metres per second | No Stams | Stams I | Stams II |
| --- | ---: | ---: | ---: |
| Walk or strafe | 3.60 | 4.00 | 4.40 |
| Sprint | 5.58 | 6.20 | 6.82 |
| Runner | 4.60 | 4.60 | 4.60 |

Runners catch walkers on all difficulties. Hold Shift while moving forward
to escape, even without Stams. The table assumes ordinary carried weight.
Aiming multiplies walking speed by 0.6. Heavy items reduce walking speed and
unboosted sprint speed, with a sprint minimum of 5.10 m/s. Stams removes
the sprint penalty. Movement, storm and runner constants are in
`src/game.h`. Normal keeps its original round schedule and starting perks.

Each of the 27 inventory items has a separate animation track. The 22 regular
items have painted magazine props. The Coldner and four other fictional
specials have luminous cells. Sprint or change slots to cancel. Ammo transfers once at the merge cue. Cancelling
before the cue leaves inventory unchanged, and cancelling afterward keeps the
transfer. The dropped pieces share gravity and contact physics with the 17-joint
ragdolls. Body retention determines how long bodies remain, up to 16 at once.
Tune physics and the body cap in `src/physics.h`.

### Display

Interface size controls the in-game HUD, settings, pause and results screens.
Auto grows more slowly than the display above 720p. Select Compact for
smaller text or Classic to restore the previous scale.

Choose a resolution and window mode under Settings. Borderless fills the current
desktop. The bundled GLFW backend enumerates display modes. Builds with a
private system backend can use fitting window sizes and desktop fullscreen.
VSync suspends the selected FPS cap. Switching it off reactivates the saved cap.
The available caps are 60, 120, 144, 200, 260, 320 and Unlimited. Delete the
display block in `assets/settings.ini` to restore windowed 1280×720 with VSync.
Gameplay updates at 120 Hz independently of rendering.

## The Last Transfer

Frozen Railroad starts in a 56 × 44 metre ticket hall. Mend Tonic is the only soda on this level. Follow the clock and Central signs down the wide stairs to the passenger platforms. The train runs on a 62-second loop independent of the current round.

| Stop | Sodas nearby |
| --- | --- |
| Ticket Exchange | Mend Tonic |
| Central | Quick Fizz, Stams 2000 |
| Foundry and the west promenade | Bulwark Brew, Point Crater, Lucky Time |
| Rime Basin and the east promenade | Second Wind, Hoarder's Hooch, Hawkeye, Twin Trigger |

Stand at the opening in either platform railing. Check the destination on the countdown, then press **F** while the doors are open. The train returns to Central between branches. Riders step off automatically at the next stop. The side galleries also lead to both terminals on foot. Keep clear of the separate freight spur beyond the snow-covered promenade.

Each of the four maps has all ten soda machines. The glove collects a can and lifts it to drink while you keep moving. The long mystery chest opens on a hinge and finishes its last paid offer before relocating.

Open **Model Gallery** from the main menu to inspect all five survivors and 27 equipment models. Use A/D, the arrow buttons or the mouse wheel to browse. Drag to turn a model and press Space to resume automatic rotation. Escape goes back.

See [all 27 weapons and their reloads](docs/screenshots/weapon-review.png) or follow the [weapon inspection and art workflow](art/README.md#weapon-models-and-first-person-hands). The optional inspection gallery uses the game renderer to make a side profile, hip view, sight picture and six reload frames for every gun. Clips include both the single-shell and two-shell double-barrel sequences.

In Hard mode the world outside the flashlight beam is completely black. The light follows your view. Its range and brightness depend on the surface in front of you and the remaining charge. Switch it off with **L** to save charge. Tap **T** to recharge it and turn it back on.

The Coldner freezes the first zombie for 1.6 seconds. Other zombies within 1.65 metres freeze for 1.05 seconds. Solid cover and closed doors block the pulse. Blue frost lingers as zombies thaw. They move at 60% of their usual speed until the tint fades.

## Features

- **Round-based survival** with growing hordes and runners from round 10 in Normal mode
- **Animated enemies** with eight motion clips, four workwear variations and a lower-detail mesh for distant enemies. The [Blender source and export instructions](art/README.md) are included.
- **Winter scenery** with moonlight, fog, coloured lamps, falling snow and gradual frost on exposed ground
- **27 weapons** defined in `assets/weapons.cfg` — pistols, SMGs, rifles, shotguns, LMGs and
  box-only specials; only some are wall-buyable
- **Perks, Hexforge, grenades** — 10 config-driven perk machines (`assets/perks.cfg`,
  single buy + double upgrade at x2): Mend Tonic, Twin Trigger, Quick Fizz, Bulwark
  Brew, Stams 2000, Point Crater, Lucky Time, Second Wind, Hoarder's Hooch, Hawkeye.
  The **Hexforge** (5000) upgrades your gun and rolls Fire Breather / Dead Wire /
  Greedy Devil variants (repack rerolls). Throwable grenades (G), knife (V)
- **Hard mode** brings tougher zombies, runners from round one and a rechargeable flashlight with a narrow bright centre and softer spill.
- **Buyable doors and rooms** — maps can gate areas behind doors; zombie spawning follows
  the room you're in
- **Pathfinding horde** — zombies navigate with a walkability grid + BFS flow field
  (`src/nav.c`): they route around walls, down trenches and through doorways instead of
  grinding into the first obstacle, beeline when they can see you, and slide along walls
  to round corners
- **Hit-based health** — 2 hits down you (Bulwark Brew 4/6); **economy** — 10/hit,
  60/kill; power-up drops (Insta Kill, Max Ammo, Fire Sale), a mystery box that
  moves after a while, and physically simulated falls
- **All content is data-driven** — maps, weapon stats, textures and sounds load from `assets/`
  at runtime; nothing is baked into the binary
- **Art and audio** include 48 Blender-generated materials, 59 sound effects and a music track. The bank combines synthesis and [CC0 recordings](art/foley/README.md), with different footsteps on snow, grass, concrete and wood.

### Roadmap

| Feature | Status |
| --- | --- |
| Multiplayer | **COMING SOON** |
| Custom skins | **COMING SOON** |
| Custom maps (in-game editor) | **PLANNED** — the data format already works, see `docs/MAP_FORMAT.md` |

## Controls

Open **Settings → Controls** from the main menu or pause menu. Select an action and press a key or mouse button to rebind it. If the binding is in use, confirm the swap or press Esc to cancel. Adjust normal and aiming sensitivity independently, choose hold or toggle for crouch, prone and aim, or select **Reset to defaults**. Changes carry over to the next launch.

| Input | Action |
| --- | --- |
| WASD | Move (Shift to sprint) |
| Mouse | Look / Left click toggle aim / Right click fire |
| C | Hold to crouch |
| Z | Toggle prone |
| Space | Jump |
| R | Reload |
| 1 through 4 / Q | Select or cycle unlocked slots |
| F or E | Interact (buy, mystery box, doors, perks, board the train, rebuild boards) |
| V or F3 | Knife |
| G | Throw grenade |
| L | Toggle the flashlight in Hard and Nightmare |
| T | Shake to recharge the flashlight in Hard and Nightmare |
| Ctrl+R | Restart the run instantly (while the end-of-run stats camera is up) |
| Esc | Pause during play, go back in menus, or return focus to Single Player on the main menu |

Lower stances reduce speed, recoil and spread. Prone disables jumping and sprinting. If the HUD shows **NO ROOM**, move clear of the obstacle before changing stance. See the [recoil values and stance modifiers](docs/HANDLING.md) for all weapons.

The results camera tours the map for 30 seconds. Press Ctrl+R to restart early or Enter to return to the menu.

## Building

You need a C compiler, git, and Python 3 (only to regenerate assets — they are committed).
On Linux install the usual X11/GL dev packages, e.g. on Debian/Ubuntu:

```sh
sudo apt install build-essential git python3 \
    libasound2-dev libx11-dev libxcursor-dev libxi-dev \
    libxinerama-dev libxrandr-dev libgl-dev
```

### Option A: plain Make (recommended)

```sh
make deps   # fetches raylib 6.2 and builds the static library (once)
make        # builds build/dead_arrival
./build/dead_arrival
```

**Already have raylib 6.2+ installed system-wide?** You don't need `make deps`:
the Makefile checks for a system raylib (via `pkg-config`, then the standard
`/usr[/local]` prefixes) and uses it automatically — the bundled copy is only
built when no compatible 6.2+ system install exists. Force a specific one with
`make RAYLIB_MODE=bundled` (or `system-pkgconfig` / `system-header`).
CMake behaves the same way (`find_package(raylib 6.2)` first, FetchContent fallback).

### Option B: CMake

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/dead_arrival
```

Run the game from the repository root so the `assets/` folder is found.
On Windows, CMake + the VS developer tools work out of the box (raylib is fetched automatically).

### Display backends on Linux (X11 / Wayland)

The default build uses the X11 backend, which runs everywhere — including
Wayland desktops through XWayland. If you want a **native Wayland** build
(experimental):

```sh
sudo apt install libwayland-dev wayland-protocols libxkbcommon-dev
make deps RAYLIB_WAYLAND=1     # rebuilds raylib with the Wayland backend
make RAYLIB_WAYLAND=1
```

Linux is the primary platform; Windows and macOS compile in CI but are less
tested.

### Headless regression tests

Run `./build/dead_arrival --nighttest` for Nightmare spawning, upgrades, collision,
reload timing and ragdoll checks. Run `./build/dead_arrival --timingtest` for
a two-second pursuit at 60, 144, 320 and Unlimited. The timing check clears
a hidden window between updates to measure simulation consistency separately
from rendering performance. `--rulestest theater.map` covers the settings
controls and persistence.

Additional checks used by CI include

```sh
xvfb-run -a ./build/dead_arrival --autotest theater.map 1800 out.png   # scripted session
xvfb-run -a ./build/dead_arrival --pathtest theater.map 120 out.png     # zombie reachability
./build/dead_arrival --list-maps
```

`--pathtest` freezes the round flow, places one zombie at every spawn point /
barrier (doors open, boards pre-torn) and verifies that every one of them
path-finds its way to the player — the regression test for the navigation
system (grid + BFS flow field in `src/nav.c`).

The winter regression test loads both entrance maps, draws the character
during the animations and checks the grave height, all six plank breaks and
the transition to pursuit.

```sh
./build/dead_arrival --snowtest
```

Run the following test on a desktop or under Xvfb with OpenGL available. It checks the player death and restart sequence, Second Wind, rail capture height, model colours, the rendered flashlight, battery behaviour and freeze timing.

```sh
./build/dead_arrival --shifttest
```

The transfer tests check all 40 vending machines, the stairs, paid chest offers, and the empty and occupied train service. Allow extra simulated time for walkers coming from the farthest station.

```sh
./build/dead_arrival --transfertest
./build/dead_arrival --ridetest frozen_railroad.map
./build/dead_arrival --pathtest frozen_railroad.map 220
```

## Project layout

```
src/            C99 sources (game.h is the single shared header)
assets/
  maps/         .map files — every file here shows up in the map menu
  voices/       survivor pickup lines
  weapons.cfg   all weapon stats
  models/       character, equipment and scenery GLBs
  shaders/      winter lighting and atmosphere
  ui/           title art, in-game map previews and perk badges
  textures/     tiled world materials and interactive props
  sounds/       WAV effects and music
tools/
  gen_assets.py checks assets and generates the sound bank
  bake_winter.py generates 48 game textures in Blender
  build_crew.py builds the Warden and the original equipment gallery
  build_survivors.py builds the four voiced survivors
  armory/       builds weapon meshes, gloves and the local reload gallery
  build_drops.py exports the three Blender pickup models
  build_badges.mjs draws the bottle caps for machines and the HUD
  foley.py     mixes the CC0 sounds using SoX and FFmpeg
  build_scenery.py builds the four map scenery layers
  build_setpieces.py exports the car, doors, can and melee prop
  build_transfer.py assembles the editable train animation
  export_yard17.py exports the rig and distant mesh
art/            Blender scenes, CC0 audio sources and authoring guide
docs/
  MAP_FORMAT.md the map file format specification
  MODDING.md    how to add weapons, maps, textures and sounds
```

## Modding

Everything gameplay-related is data:

- New **map**: copy `assets/maps/theater.map`, edit it (see `docs/MAP_FORMAT.md`), restart the game.
- New **weapon**: add a `[weapon.your_gun]` block to `assets/weapons.cfg` — it is instantly
  placeable as a wall buy and can come out of the mystery box.
- New **texture/sound**: drop a PNG/WAV into `assets/textures` / `assets/sounds` and reference
  it by filename.

See `docs/MODDING.md` for the full guides.

## License

MIT — see [LICENSE](LICENSE). raylib is licensed under zlib (see the raylib repository).
"Dead Arrival" is an original fan work inspired by round-based zombie survival modes;
it is not affiliated with, endorsed by, or connected to any commercial game.
