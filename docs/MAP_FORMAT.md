# Dead Arrival map format

Maps are plain text files with the `.map` extension in `assets/maps/`.
Every `.map` file in that folder appears automatically in the map selection menu —
the game never hardcodes a map list.

The parser is line based: `key = value`, `#` starts a comment.
Coordinates are metres; **X** is east, **Z** is south, **Y** is up.
Box positions are the **bottom center** of the box; sizes are full extents.

## Header keys

| Key | Meaning |
| --- | --- |
| `name` | Display name in the menu |
| `desc` | Short description shown under the name |
| `author` | Your name |
| `spawn_mode` | `barriers`, `graves` or `drop` (see below) |
| `ambient` | `r g b` (0-255) tint over all world textures — the lighting mood |
| `sky` | `r g b` sky and distance fog colour |
| `lamp` | `x y z radius r g b` point light position, radius in metres and colour channels from 0 to 255. Up to 32 per map. |
| `snow` | Set to `1` for snowfall, winter ambience and gradual frost. |
| `player_spawn` | `x y z yaw_degrees` — where the player starts, yaw 0 faces -X, 90 faces -Z |

## Geometry

```
box = x y z width height depth texture
```

An axis-aligned solid box. Boxes can overlap (the engine does not care).
Boxes are collision (players and zombies) and rendering in one. Textures tile
automatically every 2 metres, so make textures that look good repeated.
The texture name is a file in `assets/textures/` without the extension.
If the texture is missing the game draws a magenta checker and keeps running.

Tip: build floors as thin boxes (`height 0.5`) just below y=0, and walls as
boxes from y=0 upward. Walls with openings are just several boxes plus a
lintel box above the gap — see `theater.map` for examples.

## Zombie entry points

Which of the following you use is decided by `spawn_mode`:

### `barriers` — boarded windows (theater style)

```
barrier = x y z face width
```

- Position: center of the opening (at floor level, the opening is 2.1 m tall)
- `face`: the side the zombies come **from**: `0` +Z, `1` -Z, `2` +X, `3` -X
- `width`: opening width in metres

Each window admits one zombie at a time. The zombie pulls off the top remaining plank
every 1.33 seconds. It lowers its hands for the next plank and steps through when the last one breaks. The barrier blocks the **player** permanently (even with all boards
gone), so put it in a gap of your wall boxes. Rebuild boards with `F` (+10
points each).

### `graves` — rise from the ground (cemetery style)

```
grave = x y z
```

A point where a zombie claws out of the earth over 1.8 s. Place a low mound
box under it (`grave_dirt` texture) so it reads visually.

### `drop` — fall in from above (trenches style)

```
drop = x y z
```

A point on elevated ground (a parapet, a ledge). Zombies spawn in the air
above it, land, then chase — and happily walk off edges, which is how they
get down into trenches.

## Equipment

```
wallbuy = x y z face weapon_id [price]
```

A chalk gun outline on a wall. `face` is the direction the icon faces
(into the room): `0` +Z, `1` -Z, `2` +X, `3` -X. `weapon_id` must exist in
`assets/weapons.cfg`. `price` is optional — 0 means "use the weapon's default".
If the player already owns the weapon, the buy becomes an ammo refill at half
price.

```
mysterybox = x y z
```

A mystery box (950 points, random weapon, 10 s to take it). Position is the
**center** of the box (for a 0.7 m tall box on a floor at y=0 use y=0.35).
Multiple boxes are allowed.

Only an active location can charge the player. Fire Sale temporarily opens every site. Keep about 2.3 m clear across the X axis and allow the hinged lid to swing back toward negative Z.

## Rooms and buyable doors

```
room = name x1 y1 z1 x2 y2 z2
```

A named axis-aligned area. Rooms are optional — a map without `room` lines
behaves like before (all barriers/spawns eligible). When rooms exist:

- Barriers are assigned to the room that contains them automatically.
- Zombies strongly prefer to spawn from barriers in the room the player is
  currently in; otherwise from any room the player has already visited
  (i.e. opened). Barriers outside all rooms are always eligible.

```
door = x y z face width cost
```

A buyable door blocking an opening in a wall. `face` is the outward normal
(`0` +Z, `1` -Z, `2` +X, `3` -X), like barriers. Press F near it to buy;
it then opens permanently (the slab disappears and the way is free for you
and the zombies). Doors block the player exactly like boarded barriers.

## Perk machines and Pack-a-Punch

```
perk = x y z type
```

Use an ID from `assets/perks.cfg`. The shipped maps each include `mend`, `twin`, `quicks`, `bulwark`, `stams`, `crater`, `lucky`, `wind`, `hoarder` and `hawkeye` once. The position is at floor level. Leave room to stand on a dispensing side along Z.

```
pap = x y z
```

The Pack-a-Punch machine (one per map, 5000 points): upgrades your current
weapon — 2.5x damage, +50% magazine size, shown with a `*` prefix.

## Complete example

```
name = Tiny Yard
desc = Two windows and a box
author = you
spawn_mode = barriers
ambient = 190 190 180
sky = 10 10 14
player_spawn = 0 0 0 90

box = 0 -0.5 0 12 0.5 10 floor_grass
# walls (east wall has the window gap z -1.2..1.2)
box = 0 0 -5.25 12 3 0.5 wall_stone
box = -6.25 0 0 0.5 3 10 wall_stone
box = 6.25 0 -3.1 0.5 3 3.8 wall_stone
box = 6.25 0 3.1 0.5 3 3.8 wall_stone
box = 6.25 2.1 0 0.5 0.9 2.4 wall_stone
barrier = 6.25 0 0 2 2.4

wallbuy = -6 1.6 0 2 kar98k 200
mysterybox = 0 0.35 -3
```

Drop it in `assets/maps/tiny_yard.map` and it shows up in the menu.

## Authoring notes for zombie navigation

Zombies path-find on a 0.5 m walkability grid (`src/nav.c`) built from your
boxes. A few rules of thumb so the horde can actually reach the player:

- **Corridors and door gaps: at least 1.0 m wide.** Zombies are 0.8 m wide;
  a 0.75 m gap between an altar and a wall is a pocket they can enter but
  never leave (and the 0.76 m player cannot pass either).
- **Every spawn point needs a route to the player** that never steps up more
  than 0.62 m. Zombies happily drop off any ledge (parapets, bunkers roofs),
  but they cannot climb back up - a spawn area only reachable by climbing is
  a round that never ends.
- Doorway thresholds: if the floor changes between two slabs across a door,
  keep the gap between them under 0.6 m (the nav grid bridges small gaps,
  the collision AABB lets bodies cross them).
- Box `y` is the **bottom** of the box (see the format table). Mixing
  "centre" and "bottom" thinking in one map shifts geometry by half a box
  and embeds the spawn point in the floor.

## Train service

The following two lines define Frozen Railroad's passenger service. Put the junction after the two-stop line.

```
ride_train = 3.4 -11 -15.6 -51 7.5 8
junction = 22.4 -3 -51
```

The first four values give the X and Z boarding points for Central and Foundry. In junction mode the final two values give travel and dwell time in seconds. The junction row adds the Rime Basin boarding point in XYZ, with a shared Y for all stops. The physical track centre is 3.4 metres west of each boarding point. The car follows a smooth turnout and opens doors on both sides. Match the route in `tools/build_scenery.py` and `tools/build_transfer.py` if you move a platform. The reserved box material `platform_guard` supplies collision behind the open railings.

`track = x0 z0 x1 z1 [max_y]` defines the separate express hazard. Only players with feet at or below the optional Y limit are caught. The freight spur uses `track = -37 -73.7 37 -69.2 -3.4`. Omitting the last value keeps the original all-heights behaviour.

## Scenery and previews

For a map named `mymap.map`, the engine looks for an optional `assets/models/mymap.glb` and an optional `assets/ui/mymap.png` menu preview. The GLB is decorative. Define solid surfaces with map boxes. Use vertex colours, metres, Y up, applied transforms and meshes with fewer than 65,536 vertices after export. See the [Blender guide](../art/README.md) for examples.
