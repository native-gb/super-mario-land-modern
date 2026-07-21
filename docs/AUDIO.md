# Audio boundary

The audio implementation consumes the same immutable `content::AudioCatalog`
as the rest of the port. Song headers, sixteen-entry note-length tables,
section commands, loops, pitches, vibrato, stereo programs, wave RAM, and every
effect register program are decoded from the supported ROM with provenance.
Runtime audio code contains no ROM offsets and performs no ROM reads.

`audio::Driver` is deterministic, SDL-free state. It interprets all nineteen
song programs at the original sound-driver cadence and exposes a `gb_audio::State`.
Square, noise, and wave effects retain their original channel ownership,
priority, interruption, pause phrase, and wave restoration behavior.

`audio::Director` translates `GameEvents` and explicit flow state into music
and effect requests. Gameplay publishes semantic facts such as
`player_jumped`, `coin_collected`, and `boss_hit`; audio does not infer them
from pixels or compare player coordinates. Actor bytecode sound and music
commands remain raw cartridge request values because they already are authored
audio instructions.

`audio::Output` is the SDL resource boundary owned directly by `main.cpp`.
It advances the driver at 64 Hz, including the original faster under-100 and
under-50 timer rates, and produces 48 kHz stereo PCM through `gb-audio`.
Music and effects use separate synth/mix paths so host volume controls do not
change driver timing or channel ownership.

Original behavior accepts one effect per hardware channel and applies the
cartridge's square-effect priority. The optional `polyphonic_effects`
enhancement preserves ordered event multiplicity and starts each accepted
effect program in an independent driver/synth voice. It changes neither
gameplay behavior nor the music-driver cadence and is independent of
`WorldPolicy` and `ViewLayout`.
