# Radio cast

The Warden hears one local survivor on each map. The first call plays shortly after spawn. The second follows the end of round two. Both have captions and use the sound effects volume.

## Silas Bell

St. Aldric's sexton. Silas fixes things with his hands and trusts what he can touch. He wants a witness to the impossible.

* [Arrival](../assets/sounds/radio_cemetery_0.wav) — I took the rope off that bell last winter. Tell me you heard it too.
* [After round two](../assets/sounds/radio_cemetery_1.wav) — The crypt gate's shaking. Keep an eye on those stairs.

Fish Audio Jordan (`79d0bd3e4e5444b18f7b6d89b5927bf1`)

## Nell Ward

The Orpheum projectionist. Nell keeps the reel running to see what the audience will do. Curiosity gives way to fear.

* [Arrival](../assets/sounds/radio_theater_0.wav) — I'm up in the booth. Every seat was empty when I started the reel.
* [After round two](../assets/sounds/radio_theater_1.wav) — I killed the projector. Those shadows are still moving.

Fish Audio Sarah (`933563129e564b19a115bedd57b7406a`)

## Otis Reed

A field telegraphist at Relay 07. Otis taught his crew a private knock. He has to decide whether to answer it.

* [Arrival](../assets/sounds/radio_trenches_0.wav) — Relay seven here. Someone's tapping out my name on a dead wire.
* [After round two](../assets/sounds/radio_trenches_1.wav) — Three short taps. That's our signal. How do they know it?

Fish Audio Adrian (`bf322df2096a46f18c579d0baa36f41d`)

## Vera Pike

North Junction dispatcher. Vera keeps issuing platform warnings long after the last passengers left. She still answers every call.

* [Arrival](../assets/sounds/radio_frozen_railroad_0.wav) — North Junction dispatch. I sent that train out empty. Stand clear.
* [After round two](../assets/sounds/radio_frozen_railroad_1.wav) — I just got a call from the cab. That train has no driver.

Fish Audio Laura (`e3cd384158934cc9a01029cd7d278634`)

## Recording notes

Use Fish Audio s3-pro in English with the direction `[tense, speaking quietly over a radio]`. Apply a 250 Hz high-pass and 3900 Hz low-pass, then normalize to -16 LUFS with a -2 dB true peak ceiling. Export mono 32 kHz WAV. Keep takes under five seconds to fit the captions in `src/assets.c`.
