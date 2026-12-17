#!/usr/bin/env python3
"""
gen_assets.py - procedural asset generator for Dead Arrival.

Creates Blender textures and mixes synthesis with the bundled CC0 audio.
Rebuilding sound requires SoX and FFmpeg. Checking files only needs Python.

Usage:
    python3 tools/gen_assets.py            # rebuild textures and sound with Blender
    python3 tools/gen_assets.py --sounds   # audio only, no Blender required
    python3 tools/gen_assets.py --check    # verify installed files
    python3 tools/gen_assets.py --force    # regenerate all (overwrites)
"""

import argparse
import math
import os
import random
import struct
import subprocess
import foley
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TEX_DIR = os.path.join(ROOT, "assets", "textures")
SND_DIR = os.path.join(ROOT, "assets", "sounds")

def gen_textures():
    subprocess.run(["blender", "-b", "--factory-startup", "--python-exit-code", "1",
                    "-P", os.path.join(HERE, "bake_winter.py")], check=True)

# SOUNDS (pure stdlib synthesis, 22050 Hz 16-bit mono WAV)
# ============================================================================

SR = 22050

def env_exp(t, dur, attack=0.002):
    if t < attack:
        return t / attack
    tau = max(dur / 5.0, 0.001)
    return math.exp(-(t - attack) / tau)

def lowpass(samples, a):
    out, y = [], 0.0
    for s in samples:
        y += a * (s - y)
        out.append(y)
    return out

def normalize(samples, peak=0.85):
    m = max(1e-9, max(abs(s) for s in samples))
    k = peak / m
    return [s * k for s in samples]

def write_wav(name, samples):
    os.makedirs(SND_DIR, exist_ok=True)
    path = os.path.join(SND_DIR, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        # Signed little-endian PCM. Leave headroom for several concurrent voices.
        frames = b"".join(struct.pack("<h", max(-32768, min(32767, round(s * 16200))))
                          for s in samples)
        w.writeframes(frames)

def rnoise(dur, seed):
    r = random.Random(seed)
    n = int(dur * SR)
    return [r.uniform(-1, 1) for _ in range(n)]

def gunshot(dur, boom_amt, crack_amt, seed, hp=False):
    """Layered noise burst + low thump."""
    noise = rnoise(dur, seed)
    if hp:
        noise = [s - p for s, p in zip(noise, lowpass(noise, 0.08))]  # crude highpass
    body = [noise[i] * env_exp(i / SR, dur) * crack_amt for i in range(len(noise))]
    boom = [math.sin(2 * math.pi * 130 * (i / SR)) * env_exp(i / SR, dur, 0.001) * boom_amt
            for i in range(len(noise))]
    return normalize([b + o for b, o in zip(boom, body)])

def pluck(freq, dur, vol=1.0, decay=None):
    n = int(dur * SR)
    decay = decay or dur / 4
    return [math.sin(2 * math.pi * freq * i / SR) *
            math.exp(-(i / SR) / decay) * vol for i in range(n)]

def mix_at(base, add, t_offset):
    off = int(t_offset * SR)
    while len(base) < off + len(add):
        base.append(0.0)
    for i, s in enumerate(add):
        base[off + i] += s
    return base

def snd_shots():
    return {
        "shot_pistol":  gunshot(0.14, 0.7, 0.9, 101),
        "shot_smg":     gunshot(0.10, 0.55, 1.0, 102, hp=True),
        "shot_rifle":   gunshot(0.24, 1.0, 0.95, 103),
        "shot_ar":      gunshot(0.17, 0.85, 0.95, 104),
        "shot_shotgun": gunshot(0.38, 1.2, 1.0, 105),
        "shot_sniper":  gunshot(0.45, 1.1, 1.1, 106),
        "shot_lmg":     gunshot(0.20, 1.0, 0.9, 107),
        "shot_special": normalize(
            [math.sin(2 * math.pi * (900 - 750 * (i / SR) ** 0.7) * i / SR) *
             env_exp(i / SR, 0.3) for i in range(int(0.3 * SR))] +
            [0.05 * s for s in rnoise(0.1, 108)]),
    }

def snd_features():
    """Perks / Pack-a-Punch / doors / grenades / knife sounds."""
    out = {}
    # perk jingle: bright 3-note ding
    jingle = []
    for i, f in enumerate([523, 784, 1047]):
        jingle = mix_at(jingle, pluck(f, 0.35, 0.6, 0.12), i * 0.11)
    out["perk_buy"] = normalize(jingle)
    # pack-a-punch: heavy industrial arpeggio
    pap = []
    for i, f in enumerate([131, 196, 262, 392]):
        pap = mix_at(pap, pluck(f, 0.5, 0.8, 0.2), i * 0.14)
    pap = mix_at(pap, [s * 0.4 for s in lowpass(rnoise(0.5, 301), 0.15)], 0.0)
    out["pap_buy"] = normalize(pap)
    # door opening: creak sweep + thud
    n = int(0.7 * SR)
    creak = [0.35 * math.sin(2 * math.pi * (170 - 70 * i / n) * i / SR)
             * (0.6 + 0.4 * math.sin(2 * math.pi * 26 * i / SR)) * env_exp(i / SR, 0.7)
             for i in range(n)]
    door = mix_at([s * 0.5 for s in creak], pluck(65, 0.25, 0.9, 0.05), 0.5)
    door = mix_at(door, [s * 0.6 for s in lowpass(rnoise(0.3, 302), 0.2)], 0.55)
    out["door_open"] = normalize(door)
    # grenade throw: short whoosh
    out["grenade_throw"] = normalize(
        [s * env_exp(i / SR, 0.25) for i, s in enumerate(lowpass(rnoise(0.25, 303), 0.45))])
    # grenade bounce: small thud
    out["grenade_bounce"] = normalize(
        [s * env_exp(i / SR, 0.07) for i, s in enumerate(lowpass(rnoise(0.07, 304), 0.2))] +
        pluck(130, 0.08, 0.6, 0.02))
    # explosion: big filtered boom + sub thump + crackle
    n = int(1.4 * SR)
    body = [s * env_exp(i / SR, 1.4)
            for i, s in enumerate(lowpass(rnoise(1.4, 305), 0.12))]
    sub = [0.8 * math.sin(2 * math.pi * 48 * i / SR) * env_exp(i / SR, 0.7)
           for i in range(n)]
    crackle = [s * env_exp(i / SR, 0.35) for i, s in enumerate(rnoise(0.35, 306))]
    out["explosion"] = normalize(mix_at(mix_at(body, sub, 0.0),
                                        [s * 0.7 for s in crackle], 0.03))
    # knife hit: wet slice + thump
    out["knife_hit"] = normalize(
        [0.8 * s * env_exp(i / SR, 0.12) for i, s in enumerate(lowpass(rnoise(0.12, 307), 0.3))] +
        pluck(190, 0.1, 0.7, 0.03))
    return out

def snd_ui_and_world():
    out = {}
    # reload: two mechanical ticks
    tick = lambda: [s * 0.8 for s in lowpass(rnoise(0.03, 201), 0.5)]
    out["reload"] = normalize(mix_at(mix_at([], tick(), 0.0), tick(), 0.13))
    out["reload_end"] = normalize(mix_at(mix_at([], tick(), 0.0),
                                         [s * 0.5 for s in lowpass(rnoise(0.05, 202), 0.4)], 0.02))
    out["dry_fire"] = normalize(tick())
    swish = [s * env_exp(i / SR, 0.14) * 0.4
             for i, s in enumerate(rnoise(0.14, 203))]
    out["weapon_switch"] = normalize(swish)
    out["knife"] = normalize([s * env_exp(i / SR, 0.16)
                              for i, s in enumerate(rnoise(0.16, 204))])
    out["hitmarker"] = normalize(pluck(1250, 0.05, 0.6, 0.008))
    # headshot: squish + thump
    out["headshot"] = normalize(
        [0.6 * s * env_exp(i / SR, 0.1) for i, s in enumerate(lowpass(rnoise(0.1, 205), 0.25))] +
        pluck(75, 0.12, 0.9, 0.03))
    out["deny"] = normalize(pluck(110, 0.08, 0.8, 0.02) + pluck(95, 0.10, 0.8, 0.02))
    out["buy"] = normalize(mix_at(mix_at([], pluck(620, 0.1, 0.7, 0.03), 0.0),
                                  pluck(930, 0.14, 0.7, 0.04), 0.09))
    # box jingle: music-box arpeggio
    jingle = []
    for i, f in enumerate([523, 659, 784, 1047, 784, 1047]):
        jingle = mix_at(jingle, pluck(f, 0.5, 0.5, 0.15), i * 0.16)
    out["box_jingle"] = normalize(jingle)
    # box open: rising shimmer
    n = int(0.6 * SR)
    out["box_open"] = normalize(
        [0.4 * math.sin(2 * math.pi * (300 + 900 * i / n) * i / SR) * env_exp(i / SR, 0.6)
         for i in range(n)])
    # wood break / repair
    crack = [s * env_exp(i / SR, 0.16)
             for i, s in enumerate(lowpass(rnoise(0.16, 206), 0.35))]
    crack = mix_at(crack, [s * 0.7 for s in lowpass(rnoise(0.06, 207), 0.5)], 0.05)
    # Dry split, two hollow impacts, then chips landing on the floor.
    for j, t in enumerate([0, .04, .135, .23, .327, .372, .441]):
        body = pluck(99 + j * 57, .15, .55 / (j+1), .053)
        grit = lowpass(rnoise(.12, 424+j), .24+j*.065)
        impact = [a + b*env_exp(i/SR,.11)*.79 for i,(a,b) in enumerate(zip(body,grit))]
        mix_at(crack, impact, t)
    out["board_break"] = normalize(crack)
    knock = [s * env_exp(i / SR, 0.09)
             for i, s in enumerate(lowpass(rnoise(0.09, 208), 0.3))]
    out["board_repair"] = normalize(mix_at(mix_at([], knock, 0.0),
                                           [s * 0.8 for s in knock], 0.12))
    # round stings
    sting = []
    for f in (82, 82, 110, 98):
        sting = mix_at(sting, pluck(f, 1.4, 0.55, 0.5), len(sting) * 0.0 + (0 if not sting else 0))
    # simpler: descending ominous drone
    n = int(2.0 * SR)
    sting = [0.45 * math.sin(2 * math.pi * 65 * i / SR) * env_exp(i / SR, 2.0, 0.25) +
             0.3 * math.sin(2 * math.pi * 97 * i / SR) * env_exp(i / SR, 2.0, 0.3)
             for i in range(n)]
    out["round_start"] = normalize(sting)
    out["round_end"] = normalize(mix_at(mix_at(mix_at([], pluck(392, 0.3, 0.5, 0.1), 0.0),
                                               pluck(311, 0.3, 0.5, 0.1), 0.18),
                                        pluck(233, 0.5, 0.5, 0.15), 0.36))
    return out

def snd_player_zombie():
    out = {}
    # player hurt / death
    n = int(0.25 * SR)
    out["player_hurt"] = normalize(
        [0.5 * math.sin(2 * math.pi * (180 - 60 * i / n) * i / SR) * env_exp(i / SR, 0.25)
         for i in range(n)])
    n = int(0.9 * SR)
    out["player_death"] = normalize(
        [0.5 * math.sin(2 * math.pi * (160 - 100 * i / n) * i / SR) * env_exp(i / SR, 0.9)
         for i in range(n)])

    # Irregular glottal pulses through three moving resonances, with air
    # coming through at the tail of the exhale.
    def groan(dur, f0, f1, seed, breath=0.25):
        r = random.Random(seed)
        phase, jitter = 0., 0.
        waves = []
        for i in range(int(dur * SR)):
            t, u = i/SR, i/(dur*SR)
            jitter = .986*jitter + r.uniform(-.75,.75)
            pitch = .72*(f0+(f1-f0)*u)+4*math.sin(31*t)+jitter
            phase += 2*math.pi*pitch/SR
            air = breath*r.uniform(-1,1)
            throat = math.tanh(2.4*math.sin(phase)+.91*math.sin(phase*.5))
            jaw = math.sin(math.pi*u)**.6
            wave = sum(math.sin(phase*k)*weight for k,weight in [(4,.48),(7,.34),(11,.16)])
            waves.append(jaw*(throat*.41 + wave*.27 + air*(.32+.54*u)))
        return normalize(lowpass(waves,.28),.63)

    out["zombie_groan"]  = groan(1.38, 118, 69, 301)
    out["zombie_attack"] = groan(0.35, 160, 110, 302, breath=0.45)
    out["zombie_death"]  = groan(0.6, 190, 55, 303, breath=0.35)
    out["zombie_hit"] = normalize(
        [0.7 * s * env_exp(i / SR, 0.09)
         for i, s in enumerate(lowpass(rnoise(0.09, 304), 0.2))])
    # Two distinct bursts of loose dirt match the Unearth animation.
    soil = []
    for j,t in enumerate([.09,.17,.248,.72,.79,1.,1.363]):
        crumbs = lowpass(rnoise(.422, 305+j), .094+j*.018)
        mix_at(soil, [s*env_exp(i/SR,.375,.047) for i,s in enumerate(crumbs)], t)
    mix_at(soil, groan(.86,88,124,311),.84)
    out["zombie_rise"] = normalize(soil)
    out["zombie_land"] = normalize(mix_at(
        [s * env_exp(i / SR, 0.15) for i, s in enumerate(lowpass(rnoise(0.15, 306), 0.12))],
        pluck(60, 0.2, 0.8, 0.05), 0.0))
    return out

def snd_menu_theme():
    """Dark ambient loop, ~16s, fade-looped at the ends."""
    dur = 16.0
    n = int(dur * SR)
    r = random.Random(404)
    out = []
    for i in range(n):
        t = i / SR
        s = 0.22 * math.sin(2 * math.pi * 55 * t)
        s += 0.16 * math.sin(2 * math.pi * 82.5 * t + 0.4 * math.sin(2 * math.pi * 0.13 * t))
        s += 0.08 * math.sin(2 * math.pi * 110.3 * t) * (0.5 + 0.5 * math.sin(2 * math.pi * 0.07 * t))
        # sparse deep hits
        for hit_t in (2.0, 6.5, 11.0):
            dt = t - hit_t
            if 0 <= dt < 1.2:
                s += 0.35 * math.sin(2 * math.pi * 42 * dt) * math.exp(-dt / 0.3)
        # vinyl-ish hiss
        s += 0.015 * r.uniform(-1, 1)
        # loop fade
        fade = min(1.0, t / 1.5, (dur - t) / 1.5)
        out.append(s * fade)
    for i, note in enumerate((293.66,349.23,440,415.3,293.66,349.23,233.08,220)):
        cue = .52+i*1.81
        for harmonic, volume in [(1,.18),(2.01,.082),(4.19,.041)]:
            mix_at(out, pluck(note*harmonic,2.25,volume,.73/harmonic),cue)
    return normalize(out[:n])


def winter_wind():
    # Two bands of rumble, gusts and a distant fluctuating whistle.
    raw = rnoise(16, 441)
    bass = lowpass(raw, .044)
    air = lowpass(raw, .17)
    samples = []
    for i,(lo,hi) in enumerate(zip(bass,air)):
        t = i/SR
        gust = .49 + .19*math.sin(t*1.18) + .17*math.sin(t*2.9)
        whistle = .054*math.sin(2*math.pi*164*t+20*math.sin(t*1.7))
        samples.append((lo + .18*hi+whistle*gust)*gust*min(1,t,16-t))
    return normalize(samples,.68)


def junction_sounds():
    bell = [0.] * int(SR*2.15)
    for k,freq in enumerate((740,554.36,880)):
        start = int(k*.32*SR)
        for j in range(int(1.48*SR)):
            t=j/SR
            bell[start+j]+=min(1,t*120)*math.exp(-3.65*t)*(
                math.sin(math.tau*freq*t)+.18*math.sin(math.tau*freq*t*2.004))
    motor = []
    phase=0
    for i,noise in enumerate(lowpass(rnoise(7.5,883),.054)):
        t=i/SR
        u=t/7.5
        speed=math.sin(math.pi*u)
        phase+=math.tau*(39+54*speed)/SR
        clank=(.5+.5*math.cos(197*(1-math.cos(math.pi*u))))**11
        motor.append((noise*(1.9+3.1*clank)+.27*math.sin(phase)+.065*math.sin(3*phase)+
                      .034*math.sin(13*phase))*min(1,t*4,(7.5-t)*4)*(.55+.45*speed))
    sip=[0.]*int(.72*SR)
    randomizer=random.Random(222)
    for k in range(24):
        start=int(randomizer.uniform(.04,.54)*SR)
        pitch=randomizer.uniform(235,1630)
        for j in range(int(.15*SR)):
            t=j/SR
            sip[start+j]+=math.sin(math.tau*t*pitch*(1+t*2))*math.exp(-44*t)*min(1,t*510)
    fizz=[s*math.exp(-i/SR*5) for i,s in enumerate(rnoise(.94,654))]
    return {key:normalize(v,.64) for key,v in
            [('rail_motor',motor),('station_bell',bell),('can_snap',fizz),('soda_sip',sip)]}


def gen_sounds():
    all_sounds = {}
    all_sounds.update(junction_sounds())
    all_sounds.update(snd_shots())
    all_sounds.update(snd_ui_and_world())
    all_sounds.update(snd_player_zombie())
    all_sounds.update(snd_features())
    all_sounds["menu_theme"] = snd_menu_theme()
    all_sounds["winter_wind"] = winter_wind()

    for name, samples in all_sounds.items():
        write_wav(name, samples)
    foley.render()
    bank = sorted(set(all_sounds).union(foley.layers))
    print(f"sounds: wrote {len(bank)} files to {SND_DIR}")
    return bank

# ============================================================================
# entry point
# ============================================================================

def main():
    ap = argparse.ArgumentParser(description="Dead Arrival procedural asset generator")
    ap.add_argument("--check", action="store_true", help="verify installed files")
    ap.add_argument("--sounds", action="store_true", help="rebuild only the audio bank")
    ap.add_argument("--force", action="store_true", help="regenerate everything")
    args = ap.parse_args()

    os.makedirs(TEX_DIR, exist_ok=True)
    os.makedirs(SND_DIR, exist_ok=True)

    texes = ["floor_wood", "roof_wood", "stage_wood", "pew_wood", "cross_wood",
             "crate_wood", "duckboard", "barrier_board", "wall_brick", "wall_stone",
             "roof_stone", "floor_stone", "floor_grass", "floor_mud", "trench_wall",
             "grave_dirt", "sandbag", "curtain_red", "seat_red", "bark_dark",
             "leaves_dark", "headstone", "zombie_skin", "zombie_cloth",
             "wallbuy_chalk", "mystery_box", "perk_mend", "perk_twin",
             "perk_quicks", "perk_bulwark", "perk_stams", "perk_crater",
             "perk_lucky", "perk_wind", "perk_hoarder", "perk_hawkeye",
             "hexforge", "tile_subway", "floor_concrete", "snow",
             "track_bed", "train_side", "pap", "door", "perk_double", "perk_jugg",
             "perk_quick", "perk_speed"]
    snds = ["shot_pistol", "shot_smg", "shot_rifle", "shot_ar", "shot_shotgun",
            "shot_sniper", "shot_lmg", "shot_special", "reload", "reload_end",
            "dry_fire", "weapon_switch", "knife", "knife_hit", "hitmarker",
            "headshot", "deny", "buy", "box_jingle", "box_open", "board_break",
            "board_repair", "round_start", "round_end", "player_hurt",
            "player_death", "zombie_groan", "zombie_attack", "zombie_hit",
            "zombie_death", "zombie_rise", "zombie_land", "perk_buy", "pap_buy",
            "door_open", "grenade_throw", "grenade_bounce", "explosion",
            "menu_theme", "winter_wind"]

    snds = sorted(set(snds).union(foley.layers))
    if args.check and not args.force:
        missing_t = [t for t in texes
                     if not os.path.exists(os.path.join(TEX_DIR, t + ".png"))]
        missing_s = [s for s in snds
                     if not os.path.exists(os.path.join(SND_DIR, s + ".wav"))]
        if not missing_t and not missing_s:
            print("assets: all present, nothing to do")
            return
        print(f"assets: missing textures: {missing_t}")
        print(f"assets: missing sounds: {missing_s}")
        print("run: python3 tools/gen_assets.py")
        raise SystemExit(1)

    if not args.sounds:
        gen_textures()
    gen_sounds()
    print("assets: generation complete")

if __name__ == "__main__":
    main()
