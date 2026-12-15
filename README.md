# Noire 六

An optional six-string electric guitar for Ayaori. Its native AyPlug 2
processor models excited strings and pickups rather than playing a sample
collection. A separately approved Qt companion shows the same six voices
on a real runtime mesh. Notes still sound with no editor or OpenGL context.

[Release downloads](https://github.com/Nyan33/ayaori-noire-roku/releases) · [Install](INSTALL.md) · [First Take demo](demo/README.md) · [Licenses](NOTICE)

![Noire Roku editor with Muted Power active on three strings](https://raw.githubusercontent.com/Nyan33/ayaori-noire-roku/main/docs/screenshots/noire-roku.png)

> **Host compatibility:** The current public Ayaori release (alpha.2) cannot load external AyPlug 2 instruments. Use a Studio build that explicitly supports them. Noire Roku is an optional instrument, not a VST3 and not bundled with Studio.

Each full ZIP includes **Demo/First-Take.ayaori**. Open it in Studio after
installation for two bars of muted and open notes, power shapes and a bend
on one string over a held second string. There is no separate sound library.

## Play it

Standard tuning E2 A2 D3 G3 B3 E4, 24 frets, MIDI 40–88. Six physical
strings are the limit, not six voices per key. A group at the same timestamp
is voiced together. Strum delays are per adjacent string. A new strike can
replace an occupied string. Above six simultaneous roots the lowest six
are considered. Some shapes are impossible on this tuning; Power falls
back to the fifth or root where all three contacts cannot fit.

| MIDI | Ayaori | Technique | Articulation (8307) |
| ---: | :--- | :--- | ---: |
| 12 | C0  | Sustain | 0 |
| 13 | C♯0 | Palm Mute | 1 |
| 14 | D0  | Staccato | 2 |
| 15 | D♯0 | Power | 3 |
| 16 | E0  | Muted Power | 4 |
| 17 | F0  | Short Power | 5 |

A short low note changes **subsequent attacks** until the next command.
Releasing it does not switch back. At the same sample the command applies
before the audible onset, regardless of input order. If two commands land
together the higher number wins. The window shows the latest choice; it
does not add notes. Save the default articulation in a patch, but keep
performance switches **in the song**. Use MIDI numbers if your controller
labels octaves differently.

- **Clean DI:** Amp off, Cab off and Delay Mix 0. Start around −8 dB.
- **Muted rhythm:** Amp and Cab on, Gain 86%, Palm depth 18%. Try MIDI 16
  and a short low E2, then MIDI 15 with a longer E2. Leave space between attacks.
- **Lead:** Sustain, Legato Auto, Gain 35%, Delay 310 ms, Mix 14%. Play
  D5 (74) and slide that same note to E5 (76) for a whole-step bend. With
  the first string free the editor shows S1 fret 10. Bend is limited to ±2
  semitones relative to the original pitch. Power bends move the voices
  attached to that root, not an unrelated note. Auto legato connects a
  single overlapping sustain on the same lane and string within four
  semitones. Use separate tracks for independent guitar parts.

The pickup control runs bridge to neck. Pick point is a percentage of the
speaking length. Direction is Down, Up or Alternate. Palm depth affects the
muted techniques. The Amp stage has its own gain and bass/mid/treble
controls. Cab is independent. A feedback delay follows, then output level
(−60 dB mutes). `dsp/controls.hpp` lists all 18 IDs, ranges and defaults.
Key map 8308 is fixed at MIDI 12 and is not automatable.

## Build from this tree

Use CMake ≥3.20, C++20 and Qt 6.5+ Widgets. The editor needs a desktop
host using a compatible Qt runtime, architecture and compiler ABI.
For tests add Qt Test; for ZIP packaging add Python 3.9+. No download
during configuration. The default SDK subset is documented in
[ORIGIN.md](sdk/vendor/ORIGIN.md). Set `CMAKE_PREFIX_PATH` to your Qt kit.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 tools/package.py build/NoireSix.ayplug linux-x86_64 dist
```

For Windows x64, use the matching 64-bit Qt toolchain and pass
`windows-x86_64` to the last command. With a multi-config generator add
`--config Release` to the build, `-C Release` to CTest and use
`build/Release/NoireSix.ayplug`. The package script refuses existing output,
unknown files, mismatched identities and the CI-only graphics backend.
New release ZIPs contain one runtime model and the installed license notices,
not a source tree. Open **Source code** on the matching
[GitHub release](https://github.com/Nyan33/ayaori-noire-roku/releases), or use
the exact commit archive linked in the release notes and installed NOTICE.
Build from that checkout. If packaging an extracted source archive without
Git metadata, set NOIRE_SOURCE_COMMIT to its full commit SHA.

`NOIRE_SYSTEM_SDK=ON` selects an installed Ayaori SDK v2 (set `AyaoriSDK_DIR`).
`NOIRE_EDITOR=OFF` builds just the processor and permits a build without
Qt or the model. Use **fresh, separate build directories** for these
configurations. The processor-only target is `NoireSix_bundle`; the complete
one is `NoireSix_package`. A headless SDK probe cannot display the guitar.

The [release checks](RELEASING.md) also test an independently unpacked
processor and editor against a pinned SDK host. A local checkout can be
built offline with the bundled SDK instead.

## Integration notes

- The stable technical name is `Noire Six` and ID is `org.ayaori.noire-six`.
  `ayaori_plugin_v2` exposes a stereo instrument (8–192 kHz) with sample-offset
  events, isolated note IDs and MIDI lanes. A host should normalize positive
  note-on velocity to (0, 1] and translate zero velocity to note-off. Use
  absolute target pitch and positive frame duration for `AY_GLIDE`.
- `ayaori_keys_v1` and `ayaori_telemetry_v1` are optional extensions in the
  processor. An ABI 2 host need not use either. The editor is a separate
  native module, not part of the processor. Its optional `ayaori_editor_v1`
  entry uses a C contract, not Qt object pointers. See `sdk/ayeditor.h`.
  Trust all executable files separately. The matching mesh bytes are passed
  from the host, not resolved from arbitrary paths in a project.
- The processing callback never opens a file, decodes a mesh or calls Qt.
  Capture at most 256 bytes of opaque telemetry **on the processing thread**
  after processing. Publish the snapshot by value. Call UI functions on
  the application's GUI thread. Destroy the window and end previews before
  unloading the companion. Native code is not sandboxed.
- The 156-byte ABI 2 patch contains the 18 controls (tag `NIS6`), not held
  voices, delay memory or latched performance changes. A seek or loop must
  account for past switches, sustains and tails. A host can prepare audio
  from the start on a worker; replaying only still-held notes is insufficient.
- OpenGL 3.3 core is optional. A CPU path uses the same geometry and string
  motion. `NOIRE_TEST_EGL=ON` is only for Linux surfaceless software-GL
  testing with Mesa; it is not the shipped editor. This instrument targets
  desktop x86-64. No Android, VST or standalone executable is included.

Original instrument code is AGPL-3.0-only. See [NOTICE](NOTICE) for SDK and
bridge terms. The separately supplied **NoireSix.glb only** is licensed under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). See the
[asset credit and source](resources/noire-six/NOTICE).
