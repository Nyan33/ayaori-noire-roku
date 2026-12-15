# Noire 六 · first sound

Use a **matching desktop Ayaori build with the optional native instrument host**
and the archive for your OS and CPU. For the demo use a host
with support for project schema 15. This is not a VST, a copy of Studio,
or an instrument that comes preinstalled. Older Ayaori builds without this
host cannot run it. The scanner uses **Noire Six**, the portable ASCII name.

1. Check the ZIP's SHA-256 against a value you already trust. Extract the
   whole archive into its own writable folder on a data drive, for example
   `D:\Music\Instruments\Noire`. Do not copy just a DLL. The archive has
   a `NoireSix.ayplug/` folder, its DSP checksum, `SHA256SUMS` and
   installed license notices. Keep the model **inside** the plug-in.
2. In Studio: **Options → Plug-in folders… → Add folder…**. Select the
   folder **containing** `NoireSix.ayplug`, then **Apply and rescan**.
   Scanning reads the manifest without running native code.
3. Press **Ctrl+Shift+T** (or **+** above the track headers). Search
   **Noire Six** and choose **Add Instrument track**. Verify the path, ID
   `org.ayaori.noire-six` and processor SHA-256. For the interactive guitar,
   also check the editor and model digests against the trusted archive's
   `SHA256SUMS`, then select **Also allow this editor and its artwork**.
   Without this grant Studio uses generic parameter controls. Only choose
   **Trust and load** for a build you trust: both modules are native code
   running **inside Studio**, not in a sandbox. Remembering the exact
   installation is optional. A checksum alone cannot verify the publisher.
4. Double-click the track name to open the editor. In a pattern press
   **F7** and draw **E2 (MIDI 40)**. Press **Play**. Put a short **C♯0 (13)**
   at the same start as the E2 for palm mute. A later short **C0 (12)**
   brings back sustain. These six low notes are ordinary MIDI notes but
   are silent on their own. Never transpose them with the riff.
5. For this track **Project → AYPLUG → Save new preset…** writes next to
   the package, in `NoireSix.ayplug.data/org.ayaori.noire-six/Presets/`.
   Use **Load preset…** for saved patches. The song keeps its own settings
   and MIDI, not a copy of the binary or permission to run it.
6. If the track says **Missing**, install the correct package, then use
   **Project → AYPLUG → Relink / review trust…** and review the exact path
   and digests before **Trust and relink**. Do not replace a running module.
   Use a new folder for an update. A Windows and a Linux build differ.

**Try the included song.** Open `Demo/First-Take.ayaori` from the ZIP for
two bars using all six techniques. The song is bound to this exact processor
build, not to an installation path. Review any missing permissions as in
step 6. The code and the 3D asset remain outside the project.

**Troubleshooting.** For a graphics driver problem, set
`NOIRE_SIX_RENDERER=software` before launching Studio. The editor uses the
host's Qt 6 Widgets runtime and can draw the actual mesh without hardware
acceleration. If no compatible editor can be approved, leave its optional
checkbox clear. No separate app, plug-in download or network connection is
required by the instrument.

For the playing map, build and tests, download **Source code** on the matching
[GitHub release](https://github.com/Nyan33/ayaori-noire-roku/releases). New
bundles give the exact source URL and code terms in `NoireSix.ayplug/NOTICE`.
See also the separate geometry notice in
`NoireSix.ayplug/resources/noire-six/NOTICE` (CC BY-SA 4.0 for the GLB only).
