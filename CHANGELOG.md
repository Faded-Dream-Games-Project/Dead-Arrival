# Changelog

## The Last Transfer (`snow-drop-revival`)

- Rebuilt Frozen Railroad with a track-free ticket hall, two branching passenger routes and a snowy freight promenade. The car runs through rounds with or without a passenger.
- Added the memorial walk, Midnight Salon and Relay 07. All ten soda types are present on every map.
- Animated the dispenser, drinking gesture, knife and hinged chest. Removed the floating box marker. Paid offers finish before the chest moves.
- Blacked out the world beyond the Hard flashlight beam and kept blue frost visible during the Coldner slowdown.
- Added five sound effects, a Blender transit scene and interaction tests. Removed obsolete map entries that the loader skipped as unknown.

## Snow Drop Update (unreleased, `snow-drop-update` branch)

**Perks — all new, config-driven** (`assets/perks.cfg`, machine ids used by maps):
Mend Tonic (mend, full regen after a delay), Twin Trigger (twin, +30%/+60% RPM),
Quick Fizz (quicks, faster reloads), Bulwark Brew (bulwark, 2 hits to down becomes 4/6),
Stams 2000 (stams, sprint 6.2/7.0 — the only way to outrun runners), Point Crater
(crater, +20/+120 points, double x2), Lucky Time (lucky, box leans rare),
Second Wind (wind, collapse + self-revive), Hoarder's Hooch (hoarder, 3/4 weapon slots),
Hawkeye (hawkeye, headshot +25%/+50%, tighter spread). Single buy then a double
upgrade at x2 the price. **Pack-a-Punch is now Hexforge** (5000): rolls Fire Breather
(auto only: flame cone + burn), Dead Wire (cluster damage share) or Greedy Devil
(points per shot); repack rerolls the variant.

**Hit-based health** — 2 zombie hits down you (Bulwark 4/6); no regen without Mend
Tonic. Points: 10/hit, 60/kill (Point Crater 20/120, x2 on double).

**Weapons** — Ray Gun renamed **Ion Lance**; new box-only specials: **Railgun**
(rpm 12, one-shot pierce), **Decimator 3000** (500-round mags, slows you while held),
**Coldner** (freezes zombies solid, ice-blue thaw tint). Lucky Time shifts box rarity.

**Runners** — red-skinned sprinters from round 10 at 5.8–6.1 speed: faster than your
sprint (5.58), slower than single Stams (6.2).

**Power-up drops** — Insta Kill (30s), Max Ammo, Fire Sale (all box spots live, 10
cost). **Corpses** — Bodies setting (none/tiny/small/medium/high/insane/Your High,
"this will slowly kill your FPS" warning). **Mystery box moves** after N uses.

**Run end** — 30s orbiting stats camera (kills, headshots, max points held), Ctrl+R
restarts instantly. **Hard mode** — difficulty select (saved): x1.5 zombie HP,
runners from round 1, pitch-black night where your **flashlight is the only light**
(drains; shake it with T — rebindable — to recharge; battery HUD); objectives glow
faintly; the run-end camera stays readable.

**Maps** — new **Frozen Railroad**: frozen rail yard over a dead subway, train event
flattens the tracks every 95s, snowfall. Theater gains a projection booth (Hoarder's
Hooch behind a door); cemetery gains two enterable mausoleums (Lucky Time, Point
Crater behind doors).

**Self-tests** — `--reachtest`, `--pathtest`, `--autotest` per map, `--hardtest`
(drain-to-floor, shake-recharge, darkness). CI runs all of them.

### Second pass (this update)
- **On the rails**: jumping down onto the tracks hides the weapon and the whole
  HUD and freezes you to a slow shuffle; after 10 s a visibly fast express
  arrives (arrival roar is the only warning) and the hit ENDS the run - straight
  to the stats camera, Ctrl+R restarts, full reset to round 1 (`--railstest`).
- **Boarding ride**: a shuttle stops at the platform with the arrival sound and
  waits; board with F - weapons and HUD stay on the train; zombies chase it at
  12 (faster than runners 6.1, slower than the train 22) and can never catch
  it; the ride ends at the far station. Non-boarders are left behind unharmed
  (`--ridetest`). The 95 s sweep train STAYS: it runs the east express lane
  while the shuttle stops on the platform walkway - separate lanes, no
  conflict.
- **Run-end camera**: instead of one orbit, the 30 s tour cuts every ~3.75 s
  between POIs (active box, each perk machine, Hexforge, spawn landmarks, the
  death spot) with a slow pan; the run auto-restarts after the tour; hard mode
  keeps the tour lit and readable (`--statcamtest`, `--statcamtesthard`).
- **Winter theme on every map**: outdoor maps build up a snow layer over the
  first ~4 minutes + seeded snowy trees behind windows/openings; enclosed maps
  get white sill drifts; all cheap static draws behind the Snowfall toggle.
- **Rules audit** (`--rulestest`, 0 failures): perk prices (2000/4000, odd
  rounding 1500->3000), double-buy only when owned, base points 10/60, Point
  Crater 20/120/40/240, Stams sprint 6.2/7.0, Second Wind single (consumes
  itself + clears all) vs double (keeps the others), no-wind stays down, corpse
  cap eviction, settings round-trip.

### Unfinished / not implemented (honest list)
- Boarding-ride **station zones**: the spec's "spawn zones switch to the
  destination station" is approximated - the player simply steps off at
  station B and zone-following spawns react to where they are; there is no
  scripted zone-lock event.
- Ride **camera work**: the ride moves the player in first person; no special
  interior view or seat animation.
- Multiplayer, skins, in-game editor - still COMING SOON / planned as before.
- Winter **window scenery is bounds-based**: trees scatter across the outdoor
  band rather than being authored per-window (per-window framing would need
  map authoring support).
