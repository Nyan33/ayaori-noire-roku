#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Exercise the actual ZIP against a pinned SDK host and a native Qt test client."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = "de7101030157652eaa97f754b31d0857cce4505e"
WINDOWS = sys.platform == "win32"
TARGET = "windows-x86_64" if WINDOWS else "linux-x86_64"
SUFFIX = ".exe" if WINDOWS else ""
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
import package


def run(*args):
    print("+", *args, flush=True)
    subprocess.run(args, check=True, cwd=ROOT, timeout=600)


def git(where, *args):
    return subprocess.check_output(["git", "-C", where, *args])


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def preflight(ref):
    require(sys.platform in ("win32", "linux"), "Native x64 host required")
    require(git(ref, "rev-parse", "HEAD").decode().strip() == REFERENCE,
            "Reference SDK revision changed")
    vendor = ROOT / "sdk/vendor"
    pairs = [("include/ayaori", "include/ayaori", "*.h"), ("lib/cmake/AyaoriSDK", "cmake", "*.cmake")]
    count = 0
    for local, original, pattern in pairs:
        for path in (vendor / local).glob(pattern):
            require(path.read_bytes() == git(ref, "show", f"{REFERENCE}:{original}/{path.name}"),
                    f"Vendor drift: {path.name}")
            count += 1
    require(count == 7, "Unexpected SDK inventory")
    version = package.version()
    if os.getenv("GITHUB_ACTIONS") == "true":
        require(git(ROOT, "rev-parse", "HEAD").decode().strip() == os.environ["GITHUB_SHA"],
                "Unexpected checkout")
        gh_ref = os.environ["GITHUB_REF"]
        if gh_ref.startswith("refs/tags/"):
            require(gh_ref == "refs/tags/v" + version, "Tag does not equal project version")
        if os.environ["GITHUB_EVENT_NAME"] == "workflow_dispatch":
            require(gh_ref == "refs/heads/main", "Run manually from main only")
    print("Verified source, vendor and version:", REFERENCE, version)


def build(source, dest, *options):
    args = ["-G", "Visual Studio 17 2022", "-A", "x64"] if WINDOWS else ["-G", "Ninja"]
    run("cmake", "-S", source, "-B", dest, *args, "-DCMAKE_BUILD_TYPE=Release", *options)
    run("cmake", "--build", dest, "--config", "Release", "--parallel", "3")
    return dest / "Release" if WINDOWS else dest


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--sdk", type=Path, required=True)
    cli.add_argument("--work", type=Path, default=ROOT / "build-verified")
    cli.add_argument("--out", type=Path, default=ROOT / "dist")
    cli.add_argument("--qt", type=Path)
    args = cli.parse_args()
    ref, work, dist = (p.resolve() for p in (args.sdk, args.work, args.out))
    preflight(ref)
    work.mkdir(parents=True, exist_ok=False)
    require(not dist.exists(), "Use a fresh destination")
    os.environ["QT_QPA_PLATFORM"] = "offscreen"
    os.environ["NOIRE_SIX_RENDERER"] = "software"
    build(ref, work / "sdk", "-DAY_BUILD_EXAMPLES=ON", "-DBUILD_TESTING=OFF")
    kit = work / "installed"
    run("cmake", "--install", work / "sdk", "--prefix", kit, "--config", "Release")
    options = ["-DNOIRE_EDITOR=ON", "-DNOIRE_TEST_EGL=OFF", "-DBUILD_TESTING=ON",
               "-DNOIRE_SYSTEM_SDK=ON", f"-DAyaoriSDK_DIR={kit / 'lib/cmake/AyaoriSDK'}",
               f"-DPython3_EXECUTABLE={sys.executable}"]
    if args.qt:
        options.append(f"-DQt6_DIR={args.qt.resolve() / 'lib/cmake/Qt6'}")
    built = build(ROOT, work / "plugin", *options)
    run("ctest", "--test-dir", work / "plugin", "-C", "Release", "--output-on-failure",
        "--timeout", "120", "--no-tests=error", "-j", "2")
    folder = built / package.PACKAGE
    run(sys.executable, "-B", ROOT / "tests/check_package.py", folder)
    # The only archive ever opened is the one assembled here from this fresh build.
    archive, digest = package.package(folder, TARGET, work / "archives")
    extracted = work / "clean install"
    with zipfile.ZipFile(archive) as z:
        z.extractall(extracted)
    installed = extracted / package.PACKAGE
    require(package.collect(installed, TARGET) == package.collect(folder, TARGET), "ZIP mismatch")
    manifest = json.loads((installed / "manifest.json").read_bytes())
    # Pin to the processor built here, never a path or digest taken from a project.
    pin = hashlib.sha256((folder / manifest["module"]).read_bytes()).hexdigest()
    example = json.loads((extracted / "Demo/First-Take.ayaori").read_bytes())
    require(example["ayplug"][0][2] == pin, "Incorrect example digest")
    run(built / ("test_module" + SUFFIX), installed)
    run(built / ("test_editor" + SUFFIX), installed)
    host = kit / "bin" / ("ayplug" + SUFFIX)
    run(host, "probe", installed, pin)
    trim = work / "sdk/examples"
    if WINDOWS:
        trim /= "Release"
    trim /= "Trim.ayplug"
    trim_pin = trim.with_suffix(".ayplug.sha256").read_text(encoding="ascii").strip()
    chain = [host, "render", installed, pin, trim, trim_pin]
    audio, restored, state = (work / n for n in ("first.wav", "restored.wav", "preset.aypair"))
    run(*chain, audio, "--set", "source", "8312", "86", "--save", state)
    run(*chain, restored, "--load", state)
    data = audio.read_bytes()
    require(len(data) == 816044 and data[:4] == b"RIFF" and any(data[44:]) and
            data == restored.read_bytes(), "Silent, incomplete or divergent recall")
    require(hashlib.sha256(archive.read_bytes()).hexdigest() == digest, "ZIP changed during testing")
    dist.mkdir(parents=True, exist_ok=False)
    with (dist / archive.name).open("xb") as file:
        file.write(archive.read_bytes())
    require(hashlib.sha256((dist / archive.name).read_bytes()).hexdigest() == digest,
            "Wrong archive copy")
    (dist / (archive.name + ".sha256")).write_bytes(f"{digest}  {archive.name}\n".encode("ascii"))
    print("Verified native package and 204000-frame recall:", digest, archive.name)


if __name__ == "__main__":
    main()
