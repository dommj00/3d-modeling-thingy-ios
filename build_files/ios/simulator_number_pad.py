#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later
"""The iPad's number pad, on Blender's real number fields.

Taps and hovering go through the window's own handlers (`save_sheet_fixture.mm`), and the pad's keys
through their own controls, so the text reaches Blender the way it does under a finger. Simulated
events are not used: they would drop what the pad types. A field is found by hovering until Blender
names its property, or by tapping until the pad opens. Pictures are taken for comparing with
`docs/ipad-ui/mockups/number-pad.html`.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import plistlib
import tempfile
import time

from simulator_save_sheet import FIXTURE_SOURCE, SaveSheetFailure, run

# Runs inside the app. Each step is a generator: it yields until what it waits for is true.
PROBE = r'''
import bpy, ctypes, json, math, os
from pathlib import Path
root = Path(ROOT)
ui = ctypes.CDLL(FIXTURE)
for name in ("frame", "value", "window_size"):
    getattr(ui, "blender_test_" + name).restype = ctypes.c_char_p
ui.blender_test_click.argtypes = ui.blender_test_hover.argtypes = [ctypes.c_double] * 2
ui.blender_test_drag.argtypes = [ctypes.c_double] * 4
done = []
frames = {}

def control(name): return ui.blender_test_control(("blender_" + name).encode())
def value(name): return ui.blender_test_value(("blender_" + name).encode()).decode()
def frame(name): return [float(v) for v in ui.blender_test_frame(("blender_" + name).encode()).split()]
def window_size(): return [float(v) for v in ui.blender_test_window_size().split()]
def insert(text): ui.blender_test_insert(b"blender_text_entry", text.encode())
def hardware(usage, text): ui.blender_test_hid(usage, text.encode())

def wait(passes=8):
    for _ in range(passes):
        yield

def until(condition, what):
    for _ in range(200):
        if condition():
            return
        yield
    raise AssertionError("timed out: " + what)

def picture(name):
    yield from wait(15)
    (root / "picture").write_text(name)
    yield from until(lambda: not (root / "picture").exists(), "picture " + name)

def press(name):
    ui.blender_test_press(("blender_" + name).encode())
    yield from wait()

def pad(*keys):
    names = {".": "point", "-": "minus", "<": "delete"}
    for key in keys:
        yield from press("pad_" + names.get(key, key))

def pad_up(): return control("number_pad") != 0
def keyboard_up(): return control("text_entry_done") != 0

def window(): return bpy.context.window_manager.windows[0]
def area(kind): return max((a for a in window().screen.areas if a.type == kind),
                           key=lambda a: a.width * a.height, default=None)
def region(kind, region_type):
    return next(r for r in area(kind).regions if r.type == region_type and r.width > 1)
def cube(): return bpy.data.objects["Cube"]

def to_points(x, y):
    width, height, scale = window_size()
    return x / scale, height - y / scale

def under_pointer(kind, region_type):
    with bpy.context.temp_override(window=window(), area=area(kind), region=region(kind, region_type)):
        return getattr(bpy.context, "property", None)

found = {}
def find(kind, region_type, path, index=0, what=None):
    """The point of the field that shows `path`, by hovering over the region."""
    key = (kind, region_type, path, index, window_size()[0])
    if key not in found:
        r = region(kind, region_type)
        columns = [r.x + r.width * f for f in (0.62, 0.75, 0.45, 0.85, 0.3, 0.15)]
        for x in columns:
            for y in range(r.y + r.height - 6, r.y + 4, -14):
                ui.blender_test_hover(*to_points(x, y))
                yield
                yield
                got = under_pointer(kind, region_type)
                if got and got[1].split('.')[-1] == path and (got[2] == index or got[2] == -1):
                    # A finger taps the middle of a field, not the edge it was first met at.
                    bottom = y
                    while bottom - 4 > r.y:
                        ui.blender_test_hover(*to_points(x, bottom - 4))
                        yield
                        yield
                        if under_pointer(kind, region_type) != got:
                            break
                        bottom -= 4
                    found[key] = to_points(x, (y + bottom) // 2)
                    ui.blender_test_hover(*found[key])
                    yield
                    break
            if key in found:
                break
        assert key in found, "no field for %s %s[%d]" % (kind, path, index)
    return found[key]

def open_at(point, what):
    ui.blender_test_click(*point)
    yield from until(lambda: pad_up() or keyboard_up(), "an editor for " + what)
    yield from wait()

def open_field(*arguments):
    point = yield from find(*arguments)
    yield from open_at(point, arguments[2])
    return point

def done_editing():
    yield from pad("done")
    yield from until(lambda: not pad_up(), "the pad to close")
    yield from wait()

def field_rect():
    return [float(v) for v in value("number_pad").split()]

def meets(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]

def check_place(what):
    """The pad is inside the window and not over the field."""
    p, f = frame("number_pad"), field_rect()
    width, height, _ = window_size()
    frames[what] = {"pad": p, "field": f, "window": [width, height]}
    assert abs(p[2] - 278) < 1 and abs(p[3] - 256) < 1, (what, p)
    assert p[0] >= 0 and p[1] >= 0 and p[0] + p[2] <= width and p[1] + p[3] <= height, (what, p)
    assert not meets(p, f), (what, "covers the field", p, f)

def edit(suffix):
    view = ('VIEW_3D', 'UI', 'location', 0)

    point = yield from open_field(*view)
    assert pad_up() and not keyboard_up(), "a number field opened the keyboard"
    check_place("location" + suffix)
    yield from pad("-", "2", ".", "5")
    yield from picture("1-pad" + suffix)
    yield from done_editing()
    assert cube().location.x == -2.5, cube().location.x
    yield from open_at(point, "location")
    yield from pad("7")
    yield from pad("undo")
    yield from until(lambda: not pad_up(), "the pad to close")
    assert cube().location.x == -2.5, cube().location.x
    # Undo in the pad adds no step: Blender's undo goes back past the -2.5.
    with bpy.context.temp_override(window=window()):
        bpy.ops.ed.undo()
    yield from wait()
    assert cube().location.x == 0.0, ("an undo step was added", cube().location.x)
    done.append("done-and-undo" + suffix)

    yield from open_at(point, "location")
    yield from pad("1", ".", "5", "<", "2")
    yield from done_editing()
    assert abs(cube().location.x - 1.2) < 1e-6, cube().location.x
    done.append("delete" + suffix)

    yield from open_at(point, "location")
    yield from pad("0", ".", "5")
    yield from pad("keyboard")
    yield from until(lambda: keyboard_up() and not pad_up(), "the full keyboard")
    assert control("text_entry_pad"), "no 123 above the keyboard"
    assert value("text_entry_value") == "0.5", value("text_entry_value")
    insert("*3")
    yield from wait()
    yield from picture("3-keyboard" + suffix)
    yield from press("text_entry_pad")
    yield from until(lambda: pad_up() and not keyboard_up(), "the pad again")
    yield from done_editing()
    assert abs(cube().location.x - 1.5) < 1e-6, cube().location.x
    done.append("keyboard-and-back" + suffix)

    yield from open_at(point, "location")
    yield from pad("3")
    ui.blender_test_click(*to_points(*[region('VIEW_3D', 'WINDOW').x + 60,
                                       region('VIEW_3D', 'WINDOW').y + 60]))
    yield from until(lambda: not pad_up(), "a tap outside")
    yield from wait()
    assert cube().location.x == 3.0, cube().location.x
    second = yield from find('VIEW_3D', 'UI', 'location', 1)
    yield from open_at(point, "location")
    yield from pad("6")
    before = frame("number_pad")
    ui.blender_test_click(*second)
    yield
    assert pad_up(), "the pad went away between two fields"
    yield from wait()
    assert cube().location.x == 6.0 and frame("number_pad") == before, (cube().location.x, before)
    yield from pad("4")
    yield from done_editing()
    assert cube().location.y == 4.0, cube().location.y
    done.append("next-field" + suffix)

def dialog_field():
    """A popup opens where the pointer was, at the top here: tap down it until the pad opens."""
    width, height, _ = window_size()
    for y in range(40, int(height * 0.75), 12):
        ui.blender_test_click(width * 0.42, y)
        yield from wait(4)
        if pad_up():
            return width * 0.42, y
        if keyboard_up():
            yield from press("text_entry_done")
    raise AssertionError("no number field in the popup")

class NUMBERPAD_OT_dialog(bpy.types.Operator):
    bl_idname = "wm.number_pad_dialog"
    bl_label = "Number Pad"
    amount: bpy.props.FloatProperty(name="Amount", default=1.0)
    count: bpy.props.IntProperty(name="Count", default=1)
    label: bpy.props.StringProperty(name="Label", default="name")
    def invoke(self, context, event):
        return context.window_manager.invoke_props_dialog(self, width=320)
    def draw(self, context):
        for name in ("amount", "count", "label"):
            self.layout.prop(self, name)
    def execute(self, context):
        return {'FINISHED'}

class NUMBERPAD_MT_menu(bpy.types.Menu):
    bl_idname = "NUMBERPAD_MT_menu"
    bl_label = "Number Pad"
    def draw(self, context):
        self.layout.prop(context.scene.render, "resolution_percentage")
        self.layout.prop(context.scene, "frame_current")

def call(operator, **arguments):
    with bpy.context.temp_override(window=window(), area=area('VIEW_3D'),
                                   region=region('VIEW_3D', 'WINDOW')):
        operator('INVOKE_DEFAULT', **arguments)

def close_popup():
    hardware(41, "\x1b")
    yield from wait(12)

def left_column():
    """Opening the Item panel hides the column on the left in portrait: its button brings it back."""
    if area('PROPERTIES') is None:
        ui.blender_test_click(22, 31)
        yield from until(lambda: area('PROPERTIES'), "the column on the left")
        yield from wait(20)

def elsewhere():
    yield from left_column()
    properties = area('PROPERTIES').spaces.active
    properties.context = 'OBJECT'
    yield from wait()
    yield from open_field('PROPERTIES', 'WINDOW', 'location', 0)
    check_place("settings-on-the-left")
    yield from picture("5-settings")
    yield from done_editing()
    done.append("settings")

    # Sculpting has the brush size in the bar on top of the view. The bar needs the whole width.
    ui.blender_test_click(22, 31)
    yield from until(lambda: area('PROPERTIES') is None, "the column on the left to close")
    yield from wait(20)
    with bpy.context.temp_override(window=window(), area=area('VIEW_3D'),
                                   region=region('VIEW_3D', 'WINDOW')):
        bpy.ops.object.mode_set(mode='SCULPT')
    yield from wait(20)
    yield from open_field('VIEW_3D', 'TOOL_HEADER', 'size', 0)
    check_place("top-bar")
    yield from picture("5-top-bar")
    yield from done_editing()
    with bpy.context.temp_override(window=window(), area=area('VIEW_3D'),
                                   region=region('VIEW_3D', 'WINDOW')):
        bpy.ops.object.mode_set(mode='OBJECT')
    yield from wait(20)
    done.append("top-bar")

    call(bpy.ops.wm.number_pad_dialog)
    yield from wait(20)
    point = yield from dialog_field()
    check_place("dialog")
    assert frame("number_pad")[1] >= 200, ("the pad covers the dialog", frame("number_pad"))
    yield from picture("5-dialog")
    yield from pad("2")
    yield from done_editing()
    yield from open_at(point, "the dialog again")
    assert pad_up(), "the dialog closed"
    yield from done_editing()
    yield from close_popup()
    done.append("dialog")

    call(bpy.ops.wm.call_menu, name="NUMBERPAD_MT_menu")
    yield from wait(20)
    point = yield from dialog_field()
    check_place("menu")
    yield from picture("5-menu")
    yield from pad("5")
    assert pad_up() and bpy.context.scene.render.resolution_percentage == 100, "the menu closed early"
    # Done is Return, and Return in a menu closes it too, with a hardware keyboard as well.
    yield from done_editing()
    assert bpy.context.scene.render.resolution_percentage == 5, bpy.context.scene.render.resolution_percentage
    done.append("menu")

def kinds():
    render = bpy.context.scene.render
    yield from left_column()
    area('PROPERTIES').spaces.active.context = 'OUTPUT'
    yield from wait()
    yield from open_field('PROPERTIES', 'WINDOW', 'resolution_x', 0)
    assert pad_up()
    yield from pad("5", "0", "0", ".", "6")
    yield from done_editing()
    # Blender decides what a point means in a whole number: 500.6 rounds.
    assert render.resolution_x in (500, 501), render.resolution_x
    yield from sidebar()
    yield from open_field('VIEW_3D', 'UI', 'rotation_euler', 0)
    yield from pad("9", "0")
    yield from done_editing()
    assert abs(cube().rotation_euler.x - math.pi / 2) < 1e-5, cube().rotation_euler.x
    done.append("whole-number-and-angle")

    point = yield from open_field('VIEW_3D', 'UI', 'location', 0)
    hardware(36, "7")
    yield from wait()
    yield from pad("8")
    yield from pad("keyboard")
    yield from until(keyboard_up, "the full keyboard")
    assert value("text_entry_value") == "78", value("text_entry_value")
    yield from press("text_entry_done")
    assert cube().location.x == 78.0, cube().location.x
    done.append("hardware-and-pad")

    # Tab on the full keyboard goes to the next field and keeps the full keyboard.
    yield from open_at(point, "location")
    yield from pad("keyboard")
    yield from until(keyboard_up, "the full keyboard")
    insert("5")
    yield from wait()
    insert("\t")
    yield from wait(30)
    assert keyboard_up() and not pad_up(), "Tab brought the pad back"
    assert cube().location.x == 5.0, ("Tab did not leave the field", cube().location.x)
    insert("6")
    yield from wait()
    yield from press("text_entry_done")
    yield from wait()
    assert cube().location.y == 6.0, ("Tab did not reach the next field", tuple(cube().location))
    done.append("tab")

    yield from left_column()
    area('PROPERTIES').spaces.active.context = 'OBJECT'
    yield from wait()
    yield from open_field('PROPERTIES', 'WINDOW', 'name', 0)
    assert keyboard_up() and not pad_up(), "a name field opened the pad"
    assert not control("text_entry_pad"), "123 for a name"
    yield from press("text_entry_cancel")
    done.append("name")

def on_screen_pointer():
    """With the pointer over a key, a tap presses the key, and Blender never sees the click."""
    yield from sidebar()
    point = yield from open_field('VIEW_3D', 'UI', 'location', 2)
    ui.blender_test_touch_mode(0)
    yield from wait()
    x, y, w, h = frame("pad_7")
    ui.blender_test_hover(x + w / 2, y + h / 2)
    yield from wait()
    ui.blender_test_click(40, 300)
    yield from wait()
    assert pad_up(), "the click went through the pad"
    ui.blender_test_touch_mode(1)
    yield from done_editing()
    assert cube().location.z == 7.0, cube().location.z
    done.append("on-screen-pointer")

def nothing_left(what):
    yield from until(lambda: not pad_up() and not keyboard_up(), "the pad to be gone " + what)
    yield from wait(20)
    assert not pad_up() and not keyboard_up(), "something stayed " + what

def interruptions():
    yield from sidebar()
    cube().location = (0, 0, 0)
    yield from wait()
    second = yield from find('VIEW_3D', 'UI', 'location', 1)
    third = yield from find('VIEW_3D', 'UI', 'location', 2)
    # What a sideways drag does when nothing is being edited.
    ui.blender_test_drag(third[0], third[1], third[0] + 60, third[1])
    yield from wait(20)
    usual = cube().location.z
    assert usual > 0.0, "the drag did nothing"
    yield from open_field('VIEW_3D', 'UI', 'location', 0)
    yield from pad("5")
    # Dragging another field sideways keeps what was typed and changes that field.
    ui.blender_test_drag(second[0], second[1], second[0] + 60, second[1])
    yield from nothing_left("after a drag")
    assert cube().location.x == 5.0, ("the typed value was lost", tuple(cube().location))
    assert abs(cube().location.y - usual) < 1e-6, ("Location Y did not drag as usual", usual,
                                                   tuple(cube().location))
    done.append("drag-second-field")

    point = yield from open_field('VIEW_3D', 'UI', 'location', 0)
    yield from pad("4")
    # The runner leaves for another app and comes back; this app sleeps in between.
    (root / "leave").write_text("")
    yield from until(lambda: (root / "returned").exists(), "the app to come back")
    yield from wait(30)
    assert pad_up(), "the edit did not survive leaving the app"
    yield from picture("10-returned")
    yield from pad("2")
    yield from done_editing()
    yield from nothing_left("after coming back")
    assert cube().location.x == 42.0, cube().location.x
    done.append("leave-and-return")

    other = str(root / "other.blend")
    with bpy.context.temp_override(window=window()):
        bpy.ops.wm.save_as_mainfile(filepath=other, copy=True)
    yield from open_field('VIEW_3D', 'UI', 'location', 0)
    yield from pad("9")
    with bpy.context.temp_override(window=window()):
        bpy.ops.wm.open_mainfile(filepath=other)
    yield from wait(30)
    yield from nothing_left("after opening a file")
    assert bpy.data.filepath == other, bpy.data.filepath
    assert cube().location.x == 42.0, cube().location.x
    # The next field works as ever.
    yield from sidebar()
    yield from open_field('VIEW_3D', 'UI', 'location', 0)
    yield from pad("3")
    yield from done_editing()
    assert cube().location.x == 3.0, cube().location.x
    done.append("open-file")

def turning():
    point = yield from open_field('VIEW_3D', 'UI', 'location', 0)
    ui.blender_test_turn(1)
    yield from until(lambda: window_size()[0] > window_size()[1], "landscape")
    yield from wait(30)
    assert pad_up(), "the pad closed with the turn"
    check_place("turned")
    yield from picture("9-turned")
    yield from done_editing()
    done.append("turned")

def item_panel():
    """The sidebar shows only its tabs until one is tapped."""
    narrow = region('VIEW_3D', 'UI').width
    r = region('VIEW_3D', 'UI')
    x, y = to_points(r.x + r.width / 2, r.y + r.height)
    for down in range(20, 120, 20):
        ui.blender_test_click(x, y + down)
        yield from wait(20)
        if region('VIEW_3D', 'UI').width > narrow * 2:
            return
    raise AssertionError("the Item panel did not open")

def sidebar():
    """The column on the left and the Item panel take turns in portrait."""
    if region('VIEW_3D', 'UI').width < 300:
        yield from item_panel()

def steps():
    bpy.utils.register_class(NUMBERPAD_OT_dialog)
    bpy.utils.register_class(NUMBERPAD_MT_menu)
    ui.blender_test_touch_mode(1)
    view = area('VIEW_3D')
    view.spaces.active.show_region_ui = True
    yield from wait(20)
    yield from item_panel()
    with bpy.context.temp_override(window=window()):
        bpy.ops.ed.undo_push(message="start")
    yield from wait(20)
    yield from edit("")
    yield from elsewhere()
    yield from kinds()
    yield from on_screen_pointer()
    yield from interruptions()
    yield from turning()
    yield from wait(20)
    cube().location = (0, 0, 0)
    cube().rotation_euler = (0, 0, 0)
    with bpy.context.temp_override(window=window()):
        bpy.ops.ed.undo_push(message="landscape")
    yield from edit("-landscape")

waiting = steps()
def tick():
    state = {"done": done, "finished": False, "error": "", "frames": frames}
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
bpy.context.preferences.view.show_splash = False
bpy.app.timers.register(tick, first_interval=3.0, persistent=True)
'''

BASE = ["done-and-undo", "delete", "keyboard-and-back", "next-field"]
EXPECTED = (BASE + ["settings", "top-bar", "dialog", "menu", "whole-number-and-angle",
                    "hardware-and-pad", "tab", "name", "on-screen-pointer",
                    "drag-second-field", "leave-and-return", "open-file", "turned"] + [name + "-landscape" for name in BASE])


def exercise(app: Path, udid: str, output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    with (app / "Info.plist").open("rb") as handle:
        bundle_id = plistlib.load(handle)["CFBundleIdentifier"]
    run("xcrun", "simctl", "terminate", udid, bundle_id, check=False)
    run("xcrun", "simctl", "uninstall", udid, bundle_id, check=False)
    run("xcrun", "simctl", "install", udid, str(app))
    container = Path(run("xcrun", "simctl", "get_app_container", udid, bundle_id, "data").stdout.strip())
    directory = Path(tempfile.mkdtemp(prefix="number-pad-", dir=container / "tmp"))
    fixture = directory / "fixture.dylib"
    run("xcrun", "--sdk", "iphonesimulator", "clang++", "-std=c++17", "-fobjc-arc", "-dynamiclib",
        "-target", "arm64-apple-ios18.0-simulator", "-framework", "Foundation",
        "-framework", "UIKit", str(FIXTURE_SOURCE), "-o", str(fixture))
    run("codesign", "-s", "-", str(fixture))
    source = PROBE.replace("ROOT", repr(str(directory))).replace("FIXTURE", repr(str(fixture)))
    run("xcrun", "simctl", "launch", "--terminate-running-process",
        f"--stdout={output / 'app-stdout.txt'}", f"--stderr={output / 'app-stderr.txt'}",
        udid, bundle_id, "--factory-startup", "--python-exit-code", "7",
        "--python-expr", f"exec({source!r}, {{}})")
    state: dict = {}
    try:
        deadline = time.monotonic() + 900
        while not (state.get("finished") or state.get("error")):
            if time.monotonic() > deadline:
                raise SaveSheetFailure(f"timed out: {state}")
            if (directory / "picture").exists():
                name = (directory / "picture").read_text()
                run("xcrun", "simctl", "io", udid, "screenshot", str(output / f"{name}.png"))
                (directory / "picture").unlink()
            if (directory / "leave").exists():
                (directory / "leave").unlink()
                run("xcrun", "simctl", "launch", udid, "com.apple.Preferences")
                time.sleep(4)
                run("xcrun", "simctl", "io", udid, "screenshot", str(output / "10-away.png"))
                # Without ending the app: this brings the running one back.
                run("xcrun", "simctl", "launch", udid, bundle_id)
                time.sleep(2)
                (directory / "returned").write_text("")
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
    except SaveSheetFailure as error:
        print(f"FAIL: {error}")
        raise SystemExit(1)
