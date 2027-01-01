#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later
"""The iPad's file screen, with Blender's real operators.

The library of the save sheet's case presses the native rows from inside the app and measures them.
Pictures are taken on the way, for comparing with `docs/ipad-ui/mockups/save-screens.html`. The list
itself is Blender's own, so its rows are clicked with simulated events rather than fingers.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import plistlib
import struct
import tempfile
import time

from simulator_save_sheet import FIXTURE_SOURCE, SaveSheetFailure, run

# Runs inside the app. Each step is a generator: it yields until what it waits for is true.
PROBE = r'''
import bpy, ctypes, json, os
from pathlib import Path
root = Path(ROOT)
documents = Path.home() / "Documents"
ui = ctypes.CDLL(FIXTURE)
ui.blender_test_title.restype = ctypes.c_char_p
ui.blender_test_frame.restype = ctypes.c_char_p
ui.blender_test_typing.restype = ctypes.c_char_p
done = []
sizes = {}

def control(name): return ui.blender_test_control(("blender_" + name).encode())
def title(name): return ui.blender_test_title(("blender_" + name).encode()).decode()
def tap(name): ui.blender_test_tap(("blender_" + name).encode())
def frame(name): return [float(v) for v in ui.blender_test_frame(("blender_" + name).encode()).split()]
def press_return(name): ui.blender_test_return(("blender_" + name).encode())
def turn(): ui.blender_test_turn(int(file_area()[0].width < file_area()[0].height))
def type_into(name, text): ui.blender_test_type(("blender_" + name).encode(), text.encode())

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

def wait(passes=15):
    for _ in range(passes):
        yield

def picture(name):
    yield from wait()
    (root / "picture").write_text(name)
    yield from until(lambda: not (root / "picture").exists(), "picture " + name)

def file_area():
    for window in bpy.context.window_manager.windows:
        for area in window.screen.areas:
            if area.type == 'FILE_BROWSER':
                return window, area
    return None, None

def region(kind):
    return next(r for r in file_area()[1].regions if r.type == kind)

def opened():
    yield from until(lambda: control("file_execute") and file_area()[1], "the file screen")
    yield from wait()

def closed():
    yield from until(lambda: not control("file_execute") and not file_area()[1], "the file screen to close")

def measured(name):
    """Every control is in the window and no smaller than a finger."""
    window, area = file_area()
    width = frame("file_execute")[0] + frame("file_execute")[2]
    for button in ("child_window_close", "file_back", "file_up", "file_folder", "file_new_folder",
                   "file_search", "file_view", "file_cancel", "file_execute"):
        x, y, w, h = frame(button)
        assert w >= 44 and h >= 44 and x >= 0 and x + w <= width + 20, (button, x, y, w, h)
    sizes[name] = {kind: [region(kind).width, region(kind).height]
                   for kind in ('WINDOW', 'UI', 'EXECUTE', 'TOOL_PROPS', 'TOOLS', 'HEADER')}
    sizes[name]["area"] = [area.width, area.height]
    sizes[name]["execute"] = frame("file_execute")
    (root / "sizes.json").write_text(json.dumps(sizes, indent=2))
    # The list has all the width, and the height between the rows.
    assert region('WINDOW').width >= area.width - 2, sizes[name]
    assert region('TOOLS').width <= 1 and region('HEADER').height <= 1, sizes[name]

def panel_width():
    """400 points, or the window less 44."""
    window, area = file_area()
    wanted = min(800, area.width - 88)
    assert abs(region('TOOL_PROPS').width - wanted) <= 2, (region('TOOL_PROPS').width, wanted)

def click(row):
    """One click on a row of the list, counted from the top. Rows are 60 points."""
    window = file_area()[0]
    main = region('WINDOW')
    x, y = main.x + main.width // 3, main.y + main.height - 120 * row - 60
    window.event_simulate(type='MOUSEMOVE', value='NOTHING', x=x, y=y)
    for _ in range(3):
        yield
    window.event_simulate(type='LEFTMOUSE', value='PRESS', x=x, y=y)
    window.event_simulate(type='LEFTMOUSE', value='RELEASE', x=x, y=y)

def key(name):
    """A key press over the list, as from a hardware keyboard."""
    window = file_area()[0]
    main = region('WINDOW')
    x, y = main.x + main.width // 3, main.y + main.height // 2
    window.event_simulate(type='MOUSEMOVE', value='NOTHING', x=x, y=y)
    for _ in range(3):
        yield
    window.event_simulate(type=name, value='PRESS', x=x, y=y)
    window.event_simulate(type=name, value='RELEASE', x=x, y=y)

def steps():
    second = Path.home() / "tmp" / "3D characters"
    second.mkdir(parents=True, exist_ok=True)
    ui.blender_test_grant(str(second).encode())
    (documents / "Old versions").mkdir(exist_ok=True)
    for name in ("Untitled", "Cat ears test", "Round character"):
        bpy.ops.wm.save_as_mainfile(filepath=str(documents / (name + ".blend")), copy=True)
    yield from wait()

    run(bpy.ops.wm.open_mainfile, filepath=str(documents / "Round character.blend"),
        display_type='DEFAULT')
    yield from opened()
    assert title("file_execute") == "Open", title("file_execute")
    measured("open")
    yield from picture("open")
    done.append("open")

    params = file_area()[1].spaces.active.params
    # The first row is the folder "Old versions": one tap goes in. Files only get selected.
    yield from click(0)
    yield from until(lambda: params.directory.endswith(b"Old versions/"), "one tap to open a folder")
    yield from wait()
    # The folder is empty: nothing to open.
    yield from until(lambda: control("file_execute") == 1, "Open to be dimmed")
    tap("file_back")
    yield from until(lambda: params.directory.endswith(b"Documents/"), "back")
    yield from wait(40)
    yield from click(2)
    yield from until(lambda: params.filename == "Cat ears test.blend", "a tap to select a file")
    yield from wait(40)
    assert file_area()[1], "one tap on a file opened it"
    yield from until(lambda: control("file_execute") == 3, "Open to be ready")
    done.append("taps")

    main = region('WINDOW').width
    assert control("file_settings"), "Open has settings"
    assert region('TOOL_PROPS').width <= 1
    tap("file_settings")
    yield from until(lambda: region('TOOL_PROPS').width > 1, "the settings")
    yield from wait()
    panel_width()
    assert region('WINDOW').width == main, "the settings squeeze the list"
    yield from picture("settings")
    tap("file_settings")
    yield from until(lambda: region('TOOL_PROPS').width <= 1, "the settings to close")
    done.append("settings")

    tap("file_folder")
    yield from until(lambda: control("file_browser_add_location"), "the folders")
    yield from picture("folders")
    tap("file_menu_close")
    yield from until(lambda: not control("file_browser_add_location"), "the folders to close")
    done.append("folders")

    picked = Path.home() / "tmp" / "Picked folder"
    picked.mkdir(parents=True, exist_ok=True)
    back = params.directory
    ui.blender_test_pick(str(picked).encode())
    yield from until(lambda: params.directory.endswith(b"Picked folder/"), "the added folder")
    yield from wait()
    tap("file_back")
    yield from until(lambda: params.directory == back, "back from the added folder")
    done.append("add-folder")

    tap("file_view")
    yield from until(lambda: control("file_menu_close"), "View and sort")
    yield from picture("view-and-sort")
    tap("file_menu_close")
    done.append("view-and-sort")

    params = file_area()[1].spaces.active.params
    type_into("file_search", "Cat")
    yield from until(lambda: params.filter_search == "Cat", "the search")
    type_into("file_search", "")
    yield from until(lambda: params.filter_search == "", "the search to clear")
    done.append("search")

    before = set(p.name for p in documents.iterdir())
    tap("file_new_folder")
    yield from until(lambda: set(p.name for p in documents.iterdir()) - before, "a new folder")
    # Its name can be typed.
    name = (set(p.name for p in documents.iterdir()) - before).pop()
    yield from until(lambda: ui.blender_test_typing().decode() == name, "a field with the new name")
    done.append("new-folder")
    tap("file_cancel")
    yield from closed()
    done.append("cancel")

    run(bpy.ops.wm.stl_export)
    yield from until(lambda: control("save_confirm") == 3, "the sheet")
    tap("save_more")
    yield from opened()
    assert control("file_name"), "no field for the name"
    # The options were asked for.
    assert region('TOOL_PROPS').width > 1, "the settings are closed"
    panel_width()
    type_into("file_name", "From the file screen.stl")
    yield from wait()
    measured("more-options")
    yield from picture("more-options")
    tap("file_execute")
    yield from closed()
    yield from until(lambda: (documents / "From the file screen.stl").exists(), "the export")
    done.append("more-options")

    # Enter never writes over a file: only the red "Replace" button does.
    existing = documents / "From the file screen.stl"
    existing.write_bytes(b"keep me")
    run(bpy.ops.wm.stl_export)
    yield from until(lambda: control("save_confirm") == 3, "the sheet")
    tap("save_more")
    yield from opened()
    type_into("file_name", existing.name)
    yield from until(lambda: title("file_execute") == "Replace", "the Replace button")
    for name in ('RET', 'NUMPAD_ENTER'):
        yield from key(name)
        yield from wait(20)
        assert existing.read_bytes() == b"keep me", name + " wrote over the file"
        assert file_area()[1] and control("file_execute"), name + " closed the screen"
    with bpy.context.temp_override(window=file_area()[0], area=file_area()[1], region=region('WINDOW')):
        assert bpy.ops.file.execute() == {'CANCELLED'}, "the operator wrote over the file"
    assert existing.read_bytes() == b"keep me"
    # Return in the name field neither, even before the button has turned red.
    type_into("file_name", "Free.stl")
    yield from wait()
    type_into("file_name", existing.name)
    press_return("file_name")
    yield from wait(20)
    assert existing.read_bytes() == b"keep me", "Return in the name field wrote over the file"
    assert file_area()[1] and control("file_execute"), "Return closed the screen"
    # Return in Search never saves, Return in the name field saves a new name.
    type_into("file_name", "Saved by Return.stl")
    yield from wait()
    press_return("file_search")
    yield from wait(20)
    assert not (documents / "Saved by Return.stl").exists(), "Return in Search saved"
    press_return("file_name")
    yield from closed()
    yield from until(lambda: (documents / "Saved by Return.stl").exists(), "the export by Return")
    run(bpy.ops.wm.stl_export)
    yield from until(lambda: control("save_confirm") == 3, "the sheet")
    tap("save_more")
    yield from opened()
    type_into("file_name", existing.name)
    yield from until(lambda: title("file_execute") == "Replace", "the Replace button")
    # Under a new name Enter saves.
    type_into("file_name", "Saved by Enter.stl")
    yield from until(lambda: title("file_execute") != "Replace", "a name that is free")
    yield from key('RET')
    yield from closed()
    yield from until(lambda: (documents / "Saved by Enter.stl").exists(), "the export by Enter")
    # And the button still overwrites.
    run(bpy.ops.wm.stl_export)
    yield from until(lambda: control("save_confirm") == 3, "the sheet")
    tap("save_more")
    yield from opened()
    type_into("file_name", existing.name)
    yield from until(lambda: title("file_execute") == "Replace", "the Replace button")
    tap("file_execute")
    yield from closed()
    yield from until(lambda: existing.read_bytes() != b"keep me", "Replace to overwrite")
    done.append("enter-saving")

    # Enter opens a picked file.
    run(bpy.ops.wm.open_mainfile, filepath=str(documents / "Round character.blend"),
        display_type='DEFAULT')
    yield from opened()
    yield from wait(40)
    entries = sorted(p.name for p in documents.iterdir() if p.is_dir())
    yield from click(len(entries))
    yield from until(lambda: control("file_execute") == 3, "a picked file")
    picked_name = file_area()[1].spaces.active.params.filename
    yield from key('RET')
    yield from closed()
    yield from until(lambda: bpy.data.filepath.endswith(picked_name), "Enter to open the file")
    done.append("enter-opens")

    run(bpy.ops.wm.obj_import)
    yield from opened()
    assert region('TOOL_PROPS').width <= 1, "the settings of an import start open"
    yield from picture("message")
    tap("file_settings")
    yield from until(lambda: region('TOOL_PROPS').width > 1, "the settings of the import")
    yield from wait()
    yield from picture("settings-import-obj")
    tap("file_cancel")
    yield from closed()
    done.append("import-settings")

    bpy.context.preferences.view.ui_scale *= 1.5
    yield from wait()
    run(bpy.ops.wm.open_mainfile, display_type='DEFAULT')
    yield from opened()
    measured("open-large")
    yield from picture("open-large")
    tap("child_window_close")
    yield from closed()
    done.append("large-scale")

def turn_steps():
    # A turn changes the window's shape. The list is drawn again without being touched.
    run(bpy.ops.wm.stl_export)
    yield from until(lambda: control("save_confirm") == 3, "the sheet")
    tap("save_more")
    yield from opened()
    yield from wait(30)
    for name in ("turned", "turned-back"):
        shape = file_area()[0].width < file_area()[0].height
        turn()
        yield from until(lambda: (file_area()[0].width < file_area()[0].height) != shape,
                         "the window to change shape")
        yield from wait(30)
        yield from picture(name)
    done.append("turn")

waiting = STEPS()
def tick():
    state = {"done": done, "finished": False, "error": ""}
    again = 0.1
    try:
        next(waiting)
    except StopIteration:
        state["finished"], again = True, None
    except Exception:
        import traceback
        state["error"], again = traceback.format_exc(), None
    (root / "state.tmp").write_text(json.dumps(state))
    (root / "state.tmp").replace(root / "state.json")
    return again
bpy.app.timers.register(tick, first_interval=3.0, persistent=True)
'''

EXPECTED = ["open", "taps", "settings", "folders", "add-folder", "view-and-sort", "search",
            "new-folder", "cancel", "more-options", "enter-saving", "enter-opens", "import-settings",
            "large-scale"]


UNDRAWN = 75


def undrawn_fraction(bmp: bytes) -> float:
    """How much of a screenshot (BMP) is the flat grey of a window that nothing has drawn into."""
    start = struct.unpack_from("<I", bmp, 10)[0]
    width, height = struct.unpack_from("<ii", bmp, 18)
    step = struct.unpack_from("<H", bmp, 28)[0] // 8
    row = (width * step + 3) // 4 * 4
    samples = [bmp[start + y * row + x * step:start + y * row + x * step + 3]
               for y in range(0, abs(height), 8) for x in range(0, width, 8)]
    return sum(all(abs(value - UNDRAWN) <= 1 for value in pixel) for pixel in samples) / len(samples)


def probe_source(directory: Path, fixture: Path, steps: str) -> str:
    return (PROBE.replace("ROOT", repr(str(directory))).replace("FIXTURE", repr(str(fixture)))
            .replace("STEPS", steps))


def exercise(app: Path, udid: str, output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    with (app / "Info.plist").open("rb") as handle:
        bundle_id = plistlib.load(handle)["CFBundleIdentifier"]
    run("xcrun", "simctl", "terminate", udid, bundle_id, check=False)
    run("xcrun", "simctl", "uninstall", udid, bundle_id, check=False)
    run("xcrun", "simctl", "install", udid, str(app))
    container = Path(run("xcrun", "simctl", "get_app_container", udid, bundle_id, "data").stdout.strip())
    directory = Path(tempfile.mkdtemp(prefix="file-screen-", dir=container / "tmp"))
    fixture = directory / "fixture.dylib"
    run("xcrun", "--sdk", "iphonesimulator", "clang++", "-std=c++17", "-fobjc-arc", "-dynamiclib",
        "-target", "arm64-apple-ios18.0-simulator", "-framework", "Foundation",
        "-framework", "UIKit", str(FIXTURE_SOURCE), "-o", str(fixture))
    run("codesign", "-s", "-", str(fixture))
    check(udid, bundle_id, directory, fixture, output, "steps", EXPECTED, "--enable-event-simulate")
    # Simulated events keep the window drawing, so a turn is looked at without them.
    check(udid, bundle_id, directory, fixture, output, "turn_steps", ["turn"])


def check(udid: str, bundle_id: str, directory: Path, fixture: Path, output: Path, steps: str,
          expected: list[str], *switches: str) -> None:
    """One launch of the app, running `steps` of the probe."""
    (directory / "state.json").unlink(missing_ok=True)
    source = probe_source(directory, fixture, steps)
    run("xcrun", "simctl", "launch", "--terminate-running-process",
        f"--stdout={output / f'{steps}-stdout.txt'}", f"--stderr={output / f'{steps}-stderr.txt'}",
        udid, bundle_id, "--factory-startup", *switches, "--python-exit-code", "7",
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
                if name.startswith("turned"):
                    bmp = directory / f"{name}.bmp"
                    run("sips", "-s", "format", "bmp", str(output / f"{name}.png"), "--out", str(bmp))
                    share = undrawn_fraction(bmp.read_bytes())
                    if share > 0.05:
                        raise SaveSheetFailure(f"{name}: {share:.0%} of the screen was not drawn")
                (directory / "picture").unlink()
            if (directory / "state.json").exists():
                state = json.loads((directory / "state.json").read_text())
            time.sleep(0.2)
        if state.get("error") or state.get("done") != expected:
            raise SaveSheetFailure(f"done {state.get('done')}\n{state.get('error')}")
        print(f"PASS: {', '.join(state['done'])}")
    except SaveSheetFailure:
        run("xcrun", "simctl", "io", udid, "screenshot", str(output / "failure.png"), check=False)
        raise
    finally:
        (output / f"state-{steps}.json").write_text(json.dumps(state, indent=2))
        if (directory / "sizes.json").exists():
            (output / "sizes.json").write_text((directory / "sizes.json").read_text())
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
    except Exception as error:
        print(f"FAIL: {error}")
        raise SystemExit(1)
