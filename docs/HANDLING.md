# Weapon handling

Edit the five numbers on each `kick` line in [weapons.cfg](../assets/weapons.cfg). Vertical kick, random horizontal range, added spread per shot and maximum added spread are degrees. Recovery is degrees per second. Values are for standing hip fire. The first shot follows the current sight line and spread. Its kick changes the aim of subsequent shots.

| Weapon | Up | Side ± | Bloom per shot | Max bloom | Recovery |
|---|---:|---:|---:|---:|---:|
| M1911 | 1.15 | 0.38 | 0.30 | 1.50 | 13 |
| Luger P08 | 1.08 | 0.43 | 0.32 | 1.60 | 14 |
| Walther P38 | 0.98 | 0.34 | 0.27 | 1.35 | 12 |
| Colt Python | 3.10 | 0.70 | 0.52 | 1.65 | 12 |
| MP40 | 0.42 | 0.30 | 0.26 | 2.45 | 6.0 |
| Thompson | 0.46 | 0.37 | 0.30 | 2.80 | 6.5 |
| PPSh-41 | 0.34 | 0.35 | 0.33 | 3.20 | 7.5 |
| Sten Mk II | 0.39 | 0.33 | 0.29 | 2.60 | 5.8 |
| Type 100 | 0.36 | 0.27 | 0.27 | 2.55 | 6.8 |
| STG-44 | 0.78 | 0.31 | 0.17 | 1.95 | 6.0 |
| M1 Garand | 1.92 | 0.44 | 0.25 | 1.65 | 8.5 |
| Gewehr 43 | 1.52 | 0.36 | 0.22 | 1.55 | 8.0 |
| M1 Carbine | 0.92 | 0.29 | 0.18 | 1.45 | 7.5 |
| Kar98k | 4.65 | 0.68 | 0.45 | 1.25 | 6.2 |
| Mosin-Nagant | 5.05 | 0.79 | 0.49 | 1.40 | 6.5 |
| Trench Gun | 4.20 | 1.05 | 0.68 | 2.05 | 8.4 |
| Double-Barrel | 5.45 | 1.40 | 0.95 | 2.50 | 8.0 |
| Browning Auto-5 | 3.65 | 0.96 | 0.63 | 2.15 | 8.8 |
| BAR M1918 | 1.08 | 0.49 | 0.25 | 2.65 | 6.7 |
| FG 42 | 0.82 | 0.53 | 0.30 | 3.10 | 7.0 |
| Browning M1919 | 0.88 | 0.42 | 0.24 | 2.85 | 5.5 |
| Ion Lance | 1.14 | 0.32 | 0.20 | 1.20 | 9.0 |
| Arc Cannon | 2.55 | 0.43 | 0.37 | 1.30 | 6.4 |
| Railgun | 5.80 | 0.32 | 0.40 | 1.00 | 5.8 |
| Decimator 3000 | 0.69 | 0.40 | 0.25 | 2.35 | 6.3 |
| Coldner | 0.65 | 0.20 | 0.14 | 1.10 | 8.3 |
| Twin 1911s | 0.86 | 0.62 | 0.35 | 2.50 | 10 |

Bloom is extra spread on top of each gun's original spread. The crosshair shows the resulting cone at the current field of view. A shotgun applies one kick per shell, with a separate trajectory for each pellet. Accumulated kick is limited to 13° up and 5° to either side. Recovery starts 105–160 ms after the last shot, depending on fire rate.

## Stances

The percentages below are relative to standing at walking speed. Aiming reduces kick by a further 20% and uses the gun's existing aimed spread multiplier.

| Stance | Camera height | Body height | Speed | Kick | Spread |
|---|---:|---:|---:|---:|---:|
| Crouched | 1.04 m | 1.17 m | 56% | 70% | 76% |
| Prone | 0.34 m | 0.48 m | 24% | 42% | 52% |

Going prone requires ground contact and 0.8 m of clearance on each side so the player can turn without clipping into a wall. Both low stances block sprinting. Prone also blocks jumping. To stand up, move to a spot with enough overhead clearance.

## Quick check

Fire at a distant wall without moving the mouse. Compare single pistol shots, a full PPSh burst, a rifle burst and a shotgun blast. Watch the impacts climb, the crosshair widen, then the sights settle after release. Repeat while crouched and prone. From the project root, `./build/dead_arrival --rulestest theater.map` checks recoil and recovery in all three stances, clearance near a wall and under a ceiling, and saved bindings and preferences.
