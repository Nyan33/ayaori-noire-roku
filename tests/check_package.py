#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Test package validation using a copy of the current, local release build."""
import json
from pathlib import Path
import shutil
import sys
import tempfile
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import package


def rejects(action):
    try:
        action()
    except (ValueError, OSError):
        return
    raise AssertionError("Invalid package accepted")


def check(source, tmp):
    path = tmp / source.name
    shutil.copytree(source, path)
    shutil.copyfile(source.with_suffix(".ayplug.sha256"), path.with_suffix(".ayplug.sha256"))
    target = json.loads((path / "manifest.json").read_bytes())["target"]
    def collect():
        return package.collect(path, target)
    first, a = package.package(path, target, tmp / "first")
    _, b = package.package(path, target, tmp / "second")
    if a != b:
        raise AssertionError("Non-deterministic ZIP")
    rejects(lambda: package.package(path, target, tmp / "first"))
    with zipfile.ZipFile(first, "r") as z:
        names = z.namelist()
        if sum(n.endswith(".glb") for n in names) != 1 or len(names) != len(set(names)):
            raise AssertionError("Duplicate payload")
        if any(n.lower().startswith("source/") or n.lower().endswith((".zip", ".blend")) for n in names):
            raise AssertionError("Source or private artwork in runtime ZIP")
        for key in ["Demo/First-Take.ayaori", "NoireSix.ayplug/NOTICE", "NoireSix.ayplug/LICENSE",
                    "NoireSix.ayplug/LICENSES/GPL-3.0-only.txt", "SHA256SUMS"]:
            if key not in names:
                raise AssertionError(key)
        project = json.loads(z.read("Demo/First-Take.ayaori"))
        pin = z.read("NoireSix.ayplug.sha256").decode().strip()
        if project["ayplug"][0][2] != pin or project["playlist"]["cycle"] != [0, 7680]:
            raise AssertionError("Mismatched example")
        notes = project["tracks"][0]["clips"][0]["notes"]
        commands = [n[3] for n in notes if n[3] < 40]
        if len(notes) != 21 or len(commands) != 9 or set(commands) != set(range(12, 18)):
            raise AssertionError("Wrong note or switch map")
        if project["slides"] != [[24, 480, 480, 76], [24, 1440, 240, 74]]:
            raise AssertionError("Wrong slide fixture")
        template = (package.ROOT / "demo/First-Take.ayaori.in").read_bytes()
        z.extractall(tmp / "installed")
    assert package.collect(tmp / "installed" / source.name, target) == collect()
    rejects(lambda: package.bind_demo(template.replace(b"@NOIRE_DSP_SHA256@", b"old"), pin))
    rejects(lambda: package.bind_demo(template.replace(b"org.ayaori.", b"org.example."), pin))
    rejects(lambda: package.collect(path, "linux-x86_64" if target != "linux-x86_64" else "windows-x86_64"))
    for rel in ["manifest.json", "editor.json", package.MESH, "resources/noire-six/NOTICE",
                json.loads((path / "manifest.json").read_bytes())["module"],
                json.loads((path / "editor.json").read_bytes())["module"]]:
        f = path / rel
        original = f.read_bytes()
        f.write_bytes(original[:len(original) // 2])
        rejects(collect)
        f.write_bytes(original)
    f = path / "editor.json"
    clean = f.read_bytes()
    f.write_bytes(clean.replace(b'{"format"', b'{"abi":1,"format"'))
    rejects(collect)
    data = json.loads(clean)
    data["asset"] = "../NoireSix.glb"
    f.write_text(json.dumps(data), encoding="utf-8")
    rejects(collect)
    f.write_bytes(clean)
    extra = path / "private.tmp"
    extra.write_text("not shipped")
    rejects(collect)
    extra.unlink()
    if sys.platform != "win32":
        extra.symlink_to("editor.json")
        rejects(collect)
        extra.unlink()
    collect()
    path.with_suffix(".ayplug.sha256").write_text("0" * 64)
    rejects(collect)
    print("Two identical ZIPs; interrupted, stale, extra, duplicate and incorrect metadata rejected:", a)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]), Path(work))
