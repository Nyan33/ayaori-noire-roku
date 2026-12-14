# First Take

The original two-bar instrument check used in [the processor test](../tests/events.hpp).
No audio recording or third-party composition is required.

- **Ayaori:** take the matching Windows or Linux [release ZIP](https://github.com/Nyan33/ayaori-noire-roku/releases).
  Install the folder as described in [INSTALL.md](../INSTALL.md), then open
  `Demo/First-Take.ayaori` from that ZIP and play the first two bars.
  The project stores a patch and the matching processor digest, **never**
  an executable path or an execution grant. Review the trusted install in
  **Project → AYPLUG → Relink / review trust…** if necessary.
- **Other MIDI software:** the [notes-only MIDI file](https://github.com/Nyan33/ayaori-noire-roku/blob/main/demo/First-Take.mid)
  is provided for inspection. Notes 12–17 are silent commands on this
  instrument, but may be audible on others. Standard MIDI here omits the
  patch and isolated slides. Use the Ayaori project to hear the intended result.
- **Developers:** `First-Take.ayaori.in` is the unbound source fixture, not a
  session to open. The package builder substitutes the actual processor
  SHA-256, so a fresh build never points at a different operating system's
  binary. It does not silently trust either module.

## Listen for

120 BPM · 4/4 · 960 ticks per beat. The first bar alternates muted E2,
open G2 and power voicings. The second runs through Short Power and
Staccato, then holds B3 while D5 bends to E5 and back. The next palm-mute
command arrives before those notes finish; it affects the next strike,
not the held pair.

**Patch:** Gain 86%, Mid 62%, Auto legato, 310 ms delay at 17% mix, other
controls at their defaults. All six techniques are ordinary MIDI notes.

© 2026 Ayaori contributors. This original example and its test fixture
are provided under [AGPL-3.0-only](https://github.com/Nyan33/ayaori-noire-roku/blob/main/LICENSE).
