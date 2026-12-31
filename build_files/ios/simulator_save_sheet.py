#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later
"""Save and export through the iPad's save sheet, with Blender's real operators.

A simulator-only library presses the sheet's own controls from inside the app. Pictures of the sheet
are taken on the way, for comparing with `docs/ipad-ui/mockups/save-screens.html`.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import plistlib
import subprocess
import tempfile
import time

FIXTURE_SOURCE = Path(__file__).with_name("save_sheet_fixture.mm")

# Runs inside the app. Each step is a generator: it yields until what it waits for is true.
PROBE = r'''
import bpy, ctypes, json, os
from pathlib import Path
root = Path(ROOT)
documents = Path.home() / "Documents"
sheet = ctypes.CDLL(FIXTURE)
sheet.blender_test_title.restype = ctypes.c_char_p
done = []

def control(name): return sheet.blender_test_control(("blender_save_" + name).encode())
def title(name): return sheet.blender_test_title(("blender_save_" + name).encode()).decode()
def tap(name): sheet.blender_test_tap(("blender_save_" + name).encode())
def type_name(text): sheet.blender_test_type(b"blender_save_name", text.encode())

def run(operator, **arguments):
    window = bpy.context.window_manager.windows[0]
    area = next(a for a in window.screen.areas if a.type == 'VIEW_3D')
    region = next(r for r in area.regions if r.type == 'WINDOW')
    with bpy.context.temp_override(window=window, area=area, region=region):
        operator('INVOKE_DEFAULT', **arguments)

def until(condition, what):
    for _ in range(300):
        if condition():
            return
        yield
    raise AssertionError("timed out: " + what)

def picture(name):
    for _ in range(10):
        yield
    (root / "picture").write_text(name)
    yield from until(lambda: not (root / "picture").exists(), "picture " + name)

def opened():
    yield from until(lambda: control("confirm") == 3, "the sheet")

def closed(path=None):
    yield from until(lambda: not control("cancel"), "the sheet to close")
    if path:
        yield from until(lambda: path.exists() and path.stat().st_size > 0, str(path))

def steps():
    second = Path.home() / "tmp" / "3D characters"
    second.mkdir(parents=True, exist_ok=True)
    sheet.blender_test_grant(str(second).encode())
    for _ in range(20):
        yield
    windows = len(bpy.context.window_manager.windows)
    run(bpy.ops.wm.save_mainfile)
    yield from opened()
    assert len(bpy.context.window_manager.windows) == windows, "a file window opened"
    type_name("Round character")
    yield from until(lambda: control("confirm") == 3, "Save")
    yield from picture("save-sheet")
    tap("confirm")
    yield from closed(documents / "Round character.blend")
    assert bpy.data.filepath.endswith("Round character.blend"), bpy.data.filepath
    done.append("save")

    run(bpy.ops.wm.save_as_mainfile)
    yield from opened()
    type_name("Saved as")
    yield from until(lambda: control("confirm") == 3, "Save As")
    tap("confirm")
    yield from closed(documents / "Saved as.blend")
    assert bpy.data.filepath.endswith("Saved as.blend"), bpy.data.filepath
    done.append("save-as")

    stl = documents / "Round character.stl"
    run(bpy.ops.wm.stl_export)
    yield from opened()
    type_name("Round character")
    yield from until(lambda: control("confirm") == 3, "Export")
    tap("confirm")
    yield from closed(stl)
    done.append("stl")

    before = stl.stat().st_mtime_ns
    run(bpy.ops.wm.stl_export)
    yield from opened()
    type_name("Round character")
    yield from until(lambda: title("confirm") == "Replace", "Replace")
    yield from picture("save-replace")
    tap("confirm")
    yield from closed()
    yield from until(lambda: stl.stat().st_mtime_ns > before, "the file to be replaced")
    done.append("replace")

    fbx = documents / "From Python.fbx"
    run(bpy.ops.export_scene.fbx)
    yield from opened()
    type_name("From Python")
    yield from until(lambda: control("confirm") == 3, "Export FBX")
    tap("confirm")
    yield from closed(fbx)
    done.append("python-exporter")

    run(bpy.ops.wm.stl_export)
    yield from opened()
    type_name("Cancelled")
    tap("cancel")
    yield from closed()
    for _ in range(10):
        yield
    assert not (documents / "Cancelled.stl").exists()
    done.append("cancel")

    window = bpy.context.window_manager.windows[0]
    area = next(a for a in window.screen.areas if a.type == 'VIEW_3D')
    with bpy.context.temp_override(window=window, area=area):
        bpy.ops.screen.screen_full_area()
    yield
    run(bpy.ops.wm.stl_export)
    yield from opened()
    type_name("Maximized")
    yield from until(lambda: control("confirm") == 3, "Export")
    tap("confirm")
    yield from closed(documents / "Maximized.stl")
    for _ in range(5):
        yield
    areas = window.screen.areas
    assert len(areas) == 1 and areas[0].type == 'VIEW_3D', [a.type for a in areas]
    done.append("maximized")

    run(bpy.ops.wm.stl_export)
    yield from opened()
    tap("more")
    yield from until(lambda: any(a.type == 'FILE_BROWSER' for w in bpy.context.window_manager.windows
                                 for a in w.screen.areas), "the file screen")
    yield from picture("more-options")
    done.append("more-options")

waiting = steps()
def tick():
    state = {"done": done, "finished": False, "error": ""}
    again = 0.1
    try:
        next(waiting)
    except StopIteration:
        state["finished"], again = True, None
    except Exception as error:
        import traceback
        state["error"], again = traceback.format_exc(), None
    (root / "state.tmp").write_text(json.dumps(state))
    (root / "state.tmp").replace(root / "state.json")
    return again
bpy.app.timers.register(tick, first_interval=3.0)
'''

EXPECTED = ["save", "save-as", "stl", "replace", "python-exporter", "cancel", "maximized", "more-options"]


class SaveSheetFailure(RuntimeError):
    pass


def run(*args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(args, check=check, text=True, capture_output=True, timeout=300)


def probe_source(directory: Path, fixture: Path) -> str:
    return PROBE.replace("ROOT", repr(str(directory))).replace("FIXTURE", repr(str(fixture)))


def exercise(app: Path, udid: str, output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    with (app / "Info.plist").open("rb") as handle:
        bundle_id = plistlib.load(handle)["CFBundleIdentifier"]
    run("xcrun", "simctl", "terminate", udid, bundle_id, check=False)
    run("xcrun", "simctl", "uninstall", udid, bundle_id, check=False)
    run("xcrun", "simctl", "install", udid, str(app))
    container = Path(run("xcrun", "simctl", "get_app_container", udid, bundle_id, "data").stdout.strip())
    directory = Path(tempfile.mkdtemp(prefix="save-sheet-", dir=container / "tmp"))
    fixture = directory / "fixture.dylib"
    run("xcrun", "--sdk", "iphonesimulator", "clang++", "-std=c++17", "-fobjc-arc", "-dynamiclib",
        "-target", "arm64-apple-ios18.0-simulator", "-framework", "Foundation",
        "-framework", "UIKit", str(FIXTURE_SOURCE), "-o", str(fixture))
    run("codesign", "-s", "-", str(fixture))
    source = probe_source(directory, fixture)
    run("xcrun", "simctl", "launch", "--terminate-running-process",
        f"--stdout={output / 'app-stdout.txt'}", f"--stderr={output / 'app-stderr.txt'}",
        udid, bundle_id, "--factory-startup", "--python-exit-code", "7",
        "--python-expr", f"exec({source!r}, {{}})")
    state: dict = {}
    try:
        deadline = time.monotonic() + 600
        while not (state.get("finished") or state.get("error")):
            if time.monotonic() > deadline:
                raise SaveSheetFailure(f"timed out: {state}")
            if (directory / "picture").exists():
                name = (directory / "picture").read_text()
                run("xcrun", "simctl", "io", udid, "screenshot", str(output / f"{name}.png"))
                (directory / "picture").unlink()
            if (directory / "state.json").exists():
                state = json.loads((directory / "state.json").read_text())
            time.sleep(0.2)
        if state.get("error") or state.get("done") != EXPECTED:
            raise SaveSheetFailure(f"done {state.get('done')}\n{state.get('error')}")
        print(f"PASS: {', '.join(state['done'])}")
    except SaveSheetFailure:
        run("xcrun", "simctl", "io", udid, "screenshot", str(output / "failure.png"), check=False)
        raise
    finally:
        (output / "state.json").write_text(json.dumps(state, indent=2))
        run("xcrun", "simctl", "terminate", udid, bundle_id, check=False)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--app", required=True, type=Path)
    parser.add_argument("--device", required=True)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    exercise(args.app.resolve(), args.device, args.output.resolve())
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (SaveSheetFailure, subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
        print(f"FAIL: {error}")
        raise SystemExit(1)
