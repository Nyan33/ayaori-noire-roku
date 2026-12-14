# Release checks

The [native workflow](https://github.com/Nyan33/ayaori-noire-roku/actions/workflows/noire-six.yml)
uses Windows x64 (MSVC 2022) and Linux x86-64, with Qt 6.8.3. It tests the
full editor, not just the headless processor. The editor uses a CPU renderer
for automated tests. A passing job is not a GPU benchmark, a physical audio
device test or evidence of Android / VST support.

## Reproduce the check

From a **trusted** clone with Python 3.9+, CMake, Qt Widgets/Test and the
native compiler installed, use the same immutable host revision as CI:

```sh
git clone https://github.com/Nyan33/ayaori-plugin-sdk.git reference-sdk
git -C reference-sdk switch --detach de7101030157652eaa97f754b31d0857cce4505e
python -B .github/verify.py --sdk reference-sdk --qt /path/to/your/Qt/kit
```

Use a new checkout or supply fresh `--work` and `--out` directories. This
is a native test: on Windows it selects the VS 2022 x64 generator and on
Linux it uses Ninja. Qt's runtime libraries must be available to the tests.
For Windows add the kit's bin directory to PATH. For Linux set the library
path to the matching kit's lib directory if it is not system-installed.

The check compares the included SDK subset to that revision, builds and
installs the reference host and compiles the instrument with the installed
SDK. It runs CTest, packages twice and checks the ZIP, then loads the
extracted binaries from a fresh location. It exercises the optional editor
and uses the reference host and its Trim example to compare the rendered
audio before and after restoring a saved state. Trim is not shipped with
the instrument. The First Take binding is generated for the packaged
processor; a digest identifies a build, not a publisher.

For each platform the workflow stores a ZIP and a SHA-256 file. The
instrument package, editor, runtime mesh, compatible demo, source and license
notices are **inside** the ZIP. Keep the whole directory together.

## Publish from this repository

1. Merge to `main` and verify both platform jobs. Ordinary pushes, pull
   requests and manual runs without **publish** produce artifacts only.
2. Either **Run workflow** from the current `main` with **publish** checked
   to create a new tag, or push a new tag named exactly `v<project VERSION>`
   pointing at the current main commit. Do not do both. The initial version
   is `v1.0.0`.
3. Both platform jobs run again. A separate job, with no repository
   checkout, verifies archive integrity, names, tag and main revision before
   using GitHub CLI and its job token to create the release. No personal
   token, external publication service or manual binary upload is needed.

Publication refuses an existing release or draft, a mismatched tag, a stale
main revision, or missing or damaged platform assets. The manual path also
refuses an existing tag. If an upload is interrupted, review the draft in
GitHub before taking further action. The workflow never deletes a release,
moves a tag or replaces existing assets.
