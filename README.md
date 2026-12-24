# AARPY

An arpeggiator that works on **audio**. Put it on a mixer track (VST3 / AU effect) and it arps whatever plays there: basses, held notes, pads, chords and drums. No MIDI routing and no latency.

- **Source:** Live (arps the sound as it plays), Grab (restarts from the last note's attack), Hits (finds the drum hits in the last bar and lets the steps choose which one plays).
- **32 steps** with nine lanes: Value, Range, Level, Chance, Ratchet, Glide, Reverse, Filter, Pan. Level, Filter and Pan can have their own loop length.
- **Feedback:** step values can bend the timing (Rate, with Balance, Slowest and Fastest limits), the route (Skip) and the position (Ricochet, with bouncing extra hits). Sound Steers lets the input's loudness push any of them.
- **Change:** Mutate, Variation, Evolve and Keep; Climb.
- Every control and every step can be automated.
- The same song position always plays the same pattern (apart from Sound Steers and Follow Attacks, which listen to the input).

Presets are `.aarpypreset` files in `Documents/AARPY/Presets`.

## Layout
`engine/` portable C++ with no JUCE; `Source/` the plugin; `tools/check.cpp` engine checks; `tools/render.cpp` renders every preset; `Tests/` drives the real plugin and window.
The rate and skip feedback formulas were fitted to a recording of Rainbow Circuit's Hopscotch; `tools/check.cpp` compares against those measurements. No code or assets from it are used.

`PLUGIN_CODE` (Arpy) and `PLUGIN_MANUFACTURER_CODE` (Kdmt) must never change: saved projects find the plugin by them.
