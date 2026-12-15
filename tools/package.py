#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Assemble and verify a local NoireSix.ayplug. Never runs the payload."""
import argparse
from hashlib import sha256
import io
import json
from pathlib import Path
import re
import struct
import subprocess
import os
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PACKAGE = "NoireSix.ayplug"
MESH = "resources/noire-six/NoireSix.glb"
ART = "f6ed793a95571ff1dd71433c756fb2e054a0e13878d370fb832724662672cffe"
ID = "org.ayaori.noire-six"
LIMIT = 32 << 20


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def digest(data):
    return sha256(data).hexdigest()


def read(path):
    require(not path.is_symlink() and path.is_file() and path.stat().st_size <= LIMIT,
            f"Not a bounded regular file: {path.name}")
    return path.read_bytes()


def version():
    value = re.search(rb"^project\(NoireSix VERSION ([0-9]+\.[0-9]+\.[0-9]+) ",
                      read(ROOT / "CMakeLists.txt"), re.M)
    require(value, "Missing product version")
    return value.group(1).decode("ascii")


def sources():
    result = {}
    for name in read(ROOT / "Source.list").decode("ascii").splitlines():
        require(re.fullmatch(r"[a-zA-Z0-9_.-]+(/[a-zA-Z0-9_.-]+)*", name)
                and not any(part.startswith(".") for part in name.split("/"))
                and name not in result, "Invalid source inventory")
        p = ROOT
        for part in name.split("/"):
            p = p / part
            require(not p.is_symlink(), "Do not ship links")
        data = read(p)
        require(b"\x00" not in data and ".blend" not in name, "Only text files in Source/")
        result[name] = data
    require({"LICENSE", "NOTICE", "Source.list", "CMakeLists.txt", "INSTALL.md",
             "LICENSES/GPL-3.0-only.txt", "resources/noire-six/NOTICE"} <= result.keys(),
            "Missing build information")
    return {"Source/" + name: data for name, data in result.items()}


def binary(data, tag):
    if tag == "windows-x86_64":
        require(len(data) > 1024 and data[:2] == b"MZ", "Missing PE header")
        pos = struct.unpack_from("<I", data, 60)[0]
        require(data[pos:pos + 6] == b"PE\0\0\x64\x86", "Not x86_64 Windows")
    else:
        require(data[:6] == b"\x7fELF\x02\x01" and data[16:20] == b"\x03\0\x3e\0",
                "Not x86_64 Linux")
    require(b"eglCreateContext\0" not in data, "Do not ship a CI-only EGL build")


def metadata(data, expected):
    def no_duplicates(pairs):
        require(len(dict(pairs)) == len(pairs), "Duplicate key")
        return dict(pairs)
    require(len(data) <= 8192, "Sidecar too large")
    obj = json.loads(data.decode("utf-8"), object_pairs_hook=no_duplicates)
    require(json.dumps(obj, sort_keys=True) == json.dumps(expected, sort_keys=True),
            "Wrong identity, ABI, platform, version or SHA-256")


def bind_demo(template, pin):
    """Bind the example to this exact build, never to a location or an execution grant."""
    marker = b"@NOIRE_DSP_SHA256@"
    require(template.count(marker) == 1 and re.fullmatch(r"[a-f0-9]{64}", pin),
            "Expected one build fingerprint")
    bound = template.replace(marker, pin.encode("ascii"))
    song = json.loads(bound)
    bindings = song.get("ayplug", [])
    require(song.get("schema") == 15 and len(bindings) == 1 and
            len(bindings[0]) == 7 and bindings[0][:6] == [1, ID, pin, 1, 13, 18] and
            re.fullmatch(r"4e4953360100000012000000[0-9a-f]{288}", bindings[0][-1]) and
            not song.get("vst3") and not song.get("vst3fx") and not song.get("samples"),
            "Unexpected First Take binding")
    return bound


def collect(path, target):
    require(path.name == PACKAGE and path.is_dir() and not path.is_symlink(), "Pass the .ayplug folder")
    suffix = ".dll" if target == "windows-x86_64" else ".so"
    dsp, ui = "NoireSix" + suffix, "NoireSixEditor" + suffix
    names = {dsp, ui, "manifest.json", "editor.json", MESH, "resources/noire-six/NOTICE"}
    revision = os.environ.get("NOIRE_SOURCE_COMMIT")
    if (ROOT / ".git").exists():
        head = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
        require(revision in (None, head), "Source revision differs from checkout")
        revision = head
    require(re.fullmatch(r"[a-f0-9]{40}", revision or ""), "Set NOIRE_SOURCE_COMMIT to the exact source archive commit")
    notices = {name: read(ROOT / name) for name in ("LICENSE", "NOTICE", "LICENSES/GPL-3.0-only.txt")}
    notices["NOTICE"] += ("\nCorresponding source: https://github.com/Nyan33/ayaori-noire-roku/archive/"
                          + revision + ".zip\n").encode()
    existing_notices = set()
    expected_dirs = {"resources", "resources/noire-six"}
    actual, dirs = {}, set()
    for entry in path.rglob("*"):
        require(not entry.is_symlink(), "Unexpected link in package")
        name = entry.relative_to(path).as_posix()
        if entry.is_dir():
            dirs.add(name)
        else:
            if name in notices:
                require(read(entry) == notices[name], "Installed license or source notice mismatch")
                existing_notices.add(name)
                continue
            require(name in names, "Unexpected package file")
            actual[name] = read(entry)
    require(not existing_notices or existing_notices == notices.keys(), "Incomplete installed notices")
    if existing_notices:
        expected_dirs.add("LICENSES")
    require(actual.keys() == names and dirs == expected_dirs, "Not a clean, complete .ayplug build")
    for item in (dsp, ui):
        binary(actual[item], target)
    pin = digest(actual[dsp])
    require(digest(actual[MESH]) == ART, "Unrecognized geometry")
    metadata(actual["manifest.json"], dict(format="ayplug", abi=2, id=ID, name="Noire Six",
             vendor="Ayaori", version=version(), role="instrument", target=target,
             module=dsp, sha256=pin, inputs=0, outputs=2, midi=True))
    metadata(actual["editor.json"], dict(format="ayeditor", abi=1, id=ID, backend="qt6-widgets",
             processorSha256=pin, module=ui, sha256=digest(actual[ui]), asset=MESH, assetSha256=ART))
    require(read(path.with_suffix(".ayplug.sha256")).decode("ascii").strip() == pin, "Wrong DSP pin")
    source_inventory = sources()
    require(source_inventory["Source/resources/noire-six/NOTICE"] == actual["resources/noire-six/NOTICE"],
            "Mismatched geometry notice")
    files = {PACKAGE + "/" + key: value for key, value in (actual | notices).items()}
    files[PACKAGE + ".sha256"] = (pin + "\n").encode()
    files["INSTALL.md"] = source_inventory["Source/INSTALL.md"]
    files["Demo/First-Take.ayaori"] = bind_demo(source_inventory["Source/demo/First-Take.ayaori.in"], pin)
    files["SHA256SUMS"] = "".join(f"{digest(blob)}  {n}\n" for n, blob in sorted(files.items())).encode()
    require(sum(map(len, files.values())) <= LIMIT, "Unexpected release size")
    return files


def assemble(files):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", allowZip64=False) as archive:
        for name, content in sorted(files.items()):
            item = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            item.create_system = 3
            item.external_attr = 0o100644 << 16
            archive.writestr(item, content, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(out, "r") as archive:
        require(archive.namelist() == sorted(files) and
                all(archive.read(k) == v for k, v in files.items()), "Archive verification failed")
    return out.getvalue()


def package(folder, target, outdir):
    blob = assemble(collect(folder, target))
    path = outdir / f"NoireSix-{version()}-{target}.zip"
    outdir.mkdir(parents=True, exist_ok=True)
    # Exclusive creation: never overwrite a release or follow an existing file link.
    with path.open("xb") as file:
        file.write(blob)
    require(read(path) == blob, "Written archive does not match")
    return path, digest(blob)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("target", choices=("linux-x86_64", "windows-x86_64"))
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    try:
        path, checksum = package(args.folder, args.target, args.output)
        print(checksum, " ", path.name)
    except (OSError, ValueError, UnicodeError) as error:
        cli.error(str(error))
