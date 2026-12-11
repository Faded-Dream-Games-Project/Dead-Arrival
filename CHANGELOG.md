# Changelog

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

### Unfinished / not implemented (honest list)
- Train **boarding ride** (handoff's "player boards, rides to another station") — the
  train currently only sweeps and kills; no boarding.
- On-rails **capture** (HUD/weapon hidden, 10s warning) — not implemented; the train
  hits for 2 hits instead.
- Run-end camera "cuts between POIs" — a single orbit is used instead.
- Multiplayer, skins, in-game editor — still COMING SOON / planned as before.
- perk_lucky texture id renamed from legacy ids — legacy aliases still generated.
