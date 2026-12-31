#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""What the on-screen keys say, checked against the real key maps, and what Shift and Control do to the
selection. The C++ is cut out of Blender and run with stand-ins."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import types
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
NAMES = BLENDER / 'windowmanager' / 'intern' / 'wm_keys_ios.cc'
SELECT = BLENDER / 'editors' / 'space_view3d' / 'view3d_select.cc'
KEYS = BLENDER / 'editors' / 'space_view3d' / 'view3d_select_keys_ios.cc'
KEYMAPS = REPOSITORY / 'scripts' / 'presets' / 'keyconfig' / 'keymap_data'


def between(path, start, end):
    text = path.read_text(encoding='utf-8')
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


def run(test, source):
    with tempfile.TemporaryDirectory(prefix='blender-names-') as directory:
        root = Path(directory)
        (root / 'main.cc').write_text(source, encoding='utf-8')
        build = subprocess.run(['xcrun', 'clang++', '-std=c++20', '-w', '-g', '-fsanitize=address,undefined',
                                '-fno-sanitize-recover=all', str(root / 'main.cc'), '-o', str(root / 'main')],
                               capture_output=True, text=True, timeout=300)
        test.assertEqual(build.returncode, 0, build.stderr)
        result = subprocess.run([str(root / 'main')], capture_output=True, text=True, timeout=60)
        test.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result.stdout


PRELUDE = r'''
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define STREQ(a, b) (strcmp(a, b) == 0)
#define IFACE_(s) s
template<typename T, typename... A> bool ELEM(T value, A... choices) { return ((value == choices) || ...); }
'''

NAME_PROGRAM = PRELUDE + r'''
enum eContextObjectMode { CTX_MODE_OBJECT, CTX_MODE_EDIT_MESH, CTX_MODE_EDIT_CURVE, CTX_MODE_SCULPT,
                          CTX_MODE_PAINT_WEIGHT, CTX_MODE_PAINT_VERTEX, CTX_MODE_PAINT_TEXTURE };
enum { SPACE_VIEW3D = 1, SPACE_IMAGE, TOOLREF_FLAG_USE_BRUSHES = 2, SCE_SNAP = 1 };
enum { GHOST_IOS_KEYS_SHIFT, GHOST_IOS_KEYS_CONTROL, GHOST_IOS_KEYS_OPTION };
struct GHOST_IOSKeysState { const char *names[6] = {}; };
struct ToolRuntime { int flag; };
struct bToolRef { char idname[64]; ToolRuntime *runtime; };
struct ScrAreaRuntime { bToolRef *tool; };
struct ScrArea { int spacetype; ScrAreaRuntime runtime; };
struct ToolSettings { int snap_flag; };
struct wmOperatorType { const char *idname; };
struct wmOperator { wmOperatorType *type; wmOperator *opm; };
struct wmEventHandler_Op { wmOperator *op; struct { ScrArea *area; } context; };
struct bContext { eContextObjectMode mode; ToolSettings settings; };
static eContextObjectMode CTX_data_mode_enum(const bContext *C) { return C->mode; }
static ToolSettings *CTX_data_tool_settings(const bContext *C) { return const_cast<ToolSettings *>(&C->settings); }
'''

NAME_MAIN = r'''
static void print(const char *what, const GHOST_IOSKeysState &state)
{
  printf("%s|%s|%s|%s\n", what, state.names[0] ? state.names[0] : "-", state.names[1] ? state.names[1] : "-",
         state.names[2] ? state.names[2] : "-");
}
int main()
{
  ToolRuntime plain = {0}, brush = {TOOLREF_FLAG_USE_BRUSHES};
  struct Case { const char *label; eContextObjectMode mode; const char *tool; ToolRuntime *runtime; };
  const Case cases[] = {
      {"object select", CTX_MODE_OBJECT, "builtin.select_box", &plain},
      {"object tweak", CTX_MODE_OBJECT, "builtin.select", &plain},
      {"object move", CTX_MODE_OBJECT, "builtin.move", &plain},
      {"edit mesh select", CTX_MODE_EDIT_MESH, "builtin.select_lasso", &plain},
      {"edit curve select", CTX_MODE_EDIT_CURVE, "builtin.select_box", &plain},
      {"sculpt brush", CTX_MODE_SCULPT, "builtin.brush", &brush},
      {"weight brush", CTX_MODE_PAINT_WEIGHT, "builtin.brush", &brush},
      {"vertex brush", CTX_MODE_PAINT_VERTEX, "builtin.brush", &brush},
      {"texture brush", CTX_MODE_PAINT_TEXTURE, "builtin.brush", &brush},
      {"box mask", CTX_MODE_SCULPT, "builtin.box_mask", &plain},
      {"box hide", CTX_MODE_SCULPT, "builtin.box_hide", &plain},
      {"box trim", CTX_MODE_SCULPT, "builtin.box_trim", &plain},
  };
  for (const Case &c : cases) {
    bToolRef tool = {};
    strcpy(tool.idname, c.tool);
    tool.runtime = c.runtime;
    ScrArea view = {SPACE_VIEW3D, {&tool}};
    bContext C = {c.mode, {0}};
    GHOST_IOSKeysState state;
    names_of_tool(&C, view, state);
    print(c.label, state);
    ScrArea image = {SPACE_IMAGE, {&tool}};
    GHOST_IOSKeysState other;
    names_of_tool(&C, image, other);
    CHECK(!other.names[0] && !other.names[1] && !other.names[2]);
  }
  ScrArea view = {SPACE_VIEW3D, {nullptr}}, image = {SPACE_IMAGE, {nullptr}};
  struct Running { const char *label, *id; ScrArea *area; int snap; };
  const Running running[] = {
      {"move", "TRANSFORM_OT_translate", &view, 0},
      {"rotate snapping", "TRANSFORM_OT_rotate", &view, SCE_SNAP},
      {"scale uv", "TRANSFORM_OT_resize", &image, 0},
      {"knife", "MESH_OT_knife_tool", &view, 0},
      {"bevel", "MESH_OT_bevel", &view, 0},
      {"stroke", "SCULPT_OT_brush_stroke", &view, 0},
  };
  for (const Running &r : running) {
    wmOperatorType type = {r.id};
    wmOperator op = {&type, nullptr};
    wmOperatorType macro_type = {"MESH_OT_macro"};
    wmOperator macro = {&macro_type, &op};
    bContext C = {CTX_MODE_EDIT_MESH, {r.snap}};
    GHOST_IOSKeysState state, inside;
    names_of_running(&C, {&op, {r.area}}, state);
    names_of_running(&C, {&macro, {r.area}}, inside);
    CHECK(state.names[0] == inside.names[0] && state.names[1] == inside.names[1]);
    print(r.label, state);
  }
  return 0;
}
'''

EXPECTED = '''object select|Add to selection|Remove|Pick from list
object tweak|Add to selection|Remove|Pick from list
object move|-|-|-
edit mesh select|Add to selection|Select path|Select loop
edit curve select|-|-|-
sculpt brush|Smooth|Invert brush|Mask
weight brush|Smooth|Invert brush|-
vertex brush|Smooth|Invert brush|-
texture brush|-|-|-
box mask|-|Unmask|-
box hide|-|Show|-
box trim|-|-|-
move|Precise|Snap|-
rotate snapping|Precise|No snap|-
scale uv|Precise|-|-
knife|Midpoint|No snapping|-
bevel|-|-|-
stroke|-|-|-
'''


def keymaps():
    """The default key maps, as with a left button that selects."""
    class Contexts(types.SimpleNamespace):
        def __getattr__(self, name):
            return name
    bpy, app, translations = (types.ModuleType(name) for name in ('bpy', 'bpy.app', 'bpy.app.translations'))
    translations.contexts = Contexts()
    app.translations, app.version, app.build_options = translations, (5, 3, 1), Contexts()
    bpy.app = app
    saved = {name: sys.modules.get(name) for name in ('bpy', 'bpy.app', 'bpy.app.translations')}
    sys.modules.update({'bpy': bpy, 'bpy.app': app, 'bpy.app.translations': translations})
    sys.path.insert(0, str(KEYMAPS))
    write = sys.dont_write_bytecode
    sys.dont_write_bytecode = True
    try:
        import blender_default
        return {name: content['items'] for name, _, content in blender_default.generate_keymaps(
            blender_default.Params(legacy=False, select_mouse='LEFT'))}
    finally:
        sys.dont_write_bytecode = write
        sys.path.remove(str(KEYMAPS))
        for name, module in saved.items():
            if module is None:
                sys.modules.pop(name, None)
            else:
                sys.modules[name] = module


@unittest.skipUnless(shutil.which('xcrun'), 'requires Apple clang')
class KeyNameTests(unittest.TestCase):
    def test_the_name_of_each_key(self):
        source = NAME_PROGRAM + between(NAMES, 'static bool is_select_tool(', '/** Where the editor ends') + NAME_MAIN
        self.assertEqual(run(self, source), EXPECTED)

    def test_each_name_is_what_the_key_maps_do(self):
        maps = keymaps()

        def bound(name, modifier, button='LEFTMOUSE', values=('PRESS', 'CLICK')):
            """What a tap with just this key does in a key map."""
            found = []
            for operator, item, extra in maps[name]:
                held = {key for key in ('shift', 'ctrl', 'alt') if item.get(key)}
                if item['type'] == button and item['value'] in values and held == {modifier}:
                    found.append((operator, dict((extra or {}).get('properties', []))))
            return found

        picks = lambda m: [p for o, p in bound('3D View', m) if o == 'view3d.select']
        self.assertTrue(picks('shift') and picks('ctrl') and all(p.get('enumerate') for p in picks('alt')))
        self.assertIn('mesh.shortest_path_pick', [o for o, _ in bound('Mesh', 'ctrl')])
        self.assertIn('mesh.loop_select', [o for o, _ in bound('Mesh', 'alt')])
        stroke = lambda m: dict(bound('Sculpt', m))['sculpt.brush_stroke']
        self.assertEqual(stroke('shift'), {'brush_toggle': 'SMOOTH'})
        self.assertEqual(stroke('ctrl'), {'mode': 'INVERT'})
        self.assertEqual(stroke('alt'), {'brush_toggle': 'MASK'})
        for name, operator in (('Weight Paint', 'paint.weight_paint'), ('Vertex Paint', 'paint.vertex_paint')):
            self.assertEqual(dict(bound(name, 'shift'))[operator], {'brush_toggle': 'SMOOTH'})
            self.assertEqual(dict(bound(name, 'ctrl'))[operator], {'mode': 'INVERT'})
            self.assertNotIn(operator, dict(bound(name, 'alt')))
        for tool, operator, without, with_control in (
                ('Box Mask', 'paint.mask_box_gesture', 1.0, 0.0),
                ('Box Hide', 'paint.hide_show', 'HIDE', 'SHOW')):
            drags = {bool(item.get('ctrl')): dict((extra or {}).get('properties', []))
                     for o, item, extra in maps[f'3D View Tool: Sculpt, {tool}'] if o == operator}
            key = 'value' if tool == 'Box Mask' else 'action'
            self.assertEqual((drags[False][key], drags[True][key]), (without, with_control))
        modal = {(item['type'], value) for value, item, _ in maps['Transform Modal Map']}
        self.assertTrue({('LEFT_SHIFT', 'PRECISION'), ('LEFT_CTRL', 'SNAP_INV_ON')} <= modal)
        knife = {(item['type'], value) for value, item, _ in maps['Knife Tool Modal Map']}
        self.assertTrue({('LEFT_SHIFT', 'SNAP_MIDPOINTS_ON'), ('LEFT_CTRL', 'IGNORE_SNAP_ON')} <= knife)
        self.assertIn(('UNDO', {'type': 'Z', 'value': 'PRESS', 'ctrl': True}),
                      [(value, item) for value, item, _ in maps['Knife Tool Modal Map']])


UNDO_PROGRAM = PRELUDE + r"""
struct wmOperatorType { const char *idname; };
struct wmOperator { wmOperatorType *type; wmOperator *opm; };
enum { WM_HANDLER_TYPE_UI = 1, WM_HANDLER_TYPE_OP };
struct wmEventHandler { int type; };
struct wmEventHandler_Op { wmEventHandler head; wmOperator *op; };
struct WindowRuntime { std::vector<wmEventHandler *> list; };
struct Handlers {
  std::vector<wmEventHandler *> items;
  struct It { wmEventHandler **at; wmEventHandler &operator*() { return **at; } void operator++() { at++; }
              bool operator!=(const It &o) const { return at != o.at; } };
  It begin() { return {items.data()}; }
  It end() { return {items.data() + items.size()}; }
};
struct Runtime { Handlers modalhandlers; };
struct wmWindow { Runtime *runtime; };
struct bContext { bool can_undo; };
struct ScrArea {};
struct GHOST_IOSKeysState { const char *names[6] = {}; bool undo_enabled = true, undo_with_control = false; };
enum { GHOST_IOS_KEYS_UNDO = 3, GHOST_IOS_KEYS_CANCEL, GHOST_IOS_KEYS_DONE };
static void names_of_running(const bContext *, const wmEventHandler_Op &, GHOST_IOSKeysState &) {}
static void names_of_tool(const bContext *, const ScrArea &, GHOST_IOSKeysState &) {}
static wmOperatorType undo_type = {"ED_OT_undo"};
static wmOperatorType *WM_operatortype_find(const char *, bool) { return &undo_type; }
static bool WM_operator_poll(bContext *C, wmOperatorType *) { return C->can_undo; }
"""

UNDO_MAIN = r"""
int main()
{
  Runtime runtime;
  wmWindow win = {&runtime};
  wmEventHandler button = {WM_HANDLER_TYPE_UI};
  runtime.modalhandlers.items = {&button};
  bContext C = {true};
  GHOST_IOSKeysState state = update(&C, &win);
  CHECK(state.undo_enabled && !state.undo_with_control);
  C.can_undo = false;
  CHECK(!update(&C, &win).undo_enabled);
  C.can_undo = true;
  /* Move, Bevel, adding a shape and a stroke: nothing to undo below them. */
  for (const char *id : {"TRANSFORM_OT_translate", "MESH_OT_bevel", "VIEW3D_OT_interactive_add",
                         "SCULPT_OT_brush_stroke", "PAINT_OT_weight_paint"})
  {
    wmOperatorType type = {id};
    wmOperator op = {&type, nullptr};
    wmEventHandler_Op handler = {{WM_HANDLER_TYPE_OP}, &op};
    runtime.modalhandlers.items = {&button, &handler.head};
    state = update(&C, &win);
    CHECK(!state.undo_enabled && !state.undo_with_control);
  }
  wmOperatorType type = {"MESH_OT_knife_tool"};
  wmOperator op = {&type, nullptr};
  wmEventHandler_Op handler = {{WM_HANDLER_TYPE_OP}, &op};
  runtime.modalhandlers.items = {&handler.head};
  state = update(&C, &win);
  CHECK(state.undo_enabled && state.undo_with_control);
  return 0;
}
"""

SELECT_PROGRAM = PRELUDE + r'''
using std::intptr_t;
enum { OPERATOR_CANCELLED = 2, OPERATOR_FINISHED = 4, OPERATOR_PASS_THROUGH = 8 };
typedef int wmOperatorStatus;
enum { KM_SHIFT = 1, KM_CTRL = 2, KM_ALT = 4, KM_OSKEY = 8 };
enum { CTX_MODE_OBJECT, CTX_MODE_EDIT_MESH, CTX_MODE_SCULPT };
enum { SEL_OP_ADD = 1, SEL_OP_SUB, SEL_OP_SET, SEL_OP_XOR, SEL_OP_AND };
enum { BASE_SELECTED = 1, OB_MESH = 1, OB_MODE_OBJECT = 0, SCE_OBJECT_MODE_LOCK = 1 };
#define OS_IOS 1
#define BLI_assert_unreachable()
struct Object;
struct Base { int flag; Object *object; };
struct PointerRNA { bool extend, deselect, toggle, deselect_all, select_passthrough, center, object; int mode; };
struct wmOperator { PointerRNA *ptr; };
struct wmEvent { int modifier; };
struct Main {}; struct ToolSettings { int object_flag; }; struct Scene { ToolSettings *toolsettings; }; struct View3D {};
struct ViewLayer { std::vector<Base> bases; Base *active; };
struct Object { int type; };
struct BMEditSelection { void *ele; };
struct History { BMEditSelection *last() const { return nullptr; } };
struct BMesh { int totvertsel, totedgesel, totfacesel; History selected; void *act_face; };
struct BMEditMesh { BMesh *bm; };
struct bContext { int mode; Main main; Scene scene; ViewLayer layer; };
template<typename T> struct Vector : std::vector<T> {
  void append(const T &value) { this->push_back(value); }
  std::vector<T> as_span() const { return *this; }
};
static bool keyboard = false;
bool GHOST_IOS_HasHardwareKeyboard() { return keyboard; }
static int CTX_data_mode_enum(const bContext *C) { return C->mode; }
static Main *CTX_data_main(bContext *C) { return &C->main; }
static Scene *CTX_data_scene(bContext *C) { return &C->scene; }
static ViewLayer *CTX_data_view_layer(bContext *C) { return &C->layer; }
static Object *CTX_data_edit_object(bContext *) { return nullptr; }
static View3D *CTX_wm_view3d(bContext *) { return nullptr; }
static void BKE_view_layer_synced_ensure(const Main &, Scene *, ViewLayer *) {}
static Base *BKE_view_layer_active_base_get(ViewLayer *layer) { return layer->active; }
static std::vector<Base> *BKE_view_layer_object_bases_get(ViewLayer *layer) { return &layer->bases; }
static std::vector<Base *> BKE_view_layer_array_from_bases_in_edit_mode(const Main &, Scene *, ViewLayer *, View3D *) { return {}; }
static BMEditMesh *BKE_editmesh_from_object(Object *) { return nullptr; }
static void RNA_boolean_set(PointerRNA *ptr, const char *name, bool value)
{
  (STREQ(name, "extend") ? ptr->extend : STREQ(name, "deselect") ? ptr->deselect : STREQ(name, "toggle") ? ptr->toggle :
   STREQ(name, "deselect_all") ? ptr->deselect_all : STREQ(name, "select_passthrough") ? ptr->select_passthrough :
   STREQ(name, "center") ? ptr->center : ptr->object) = value;
}
static void RNA_enum_set(PointerRNA *ptr, const char *, int value) { ptr->mode = value; }

/* The end of picking an object, cut out of `view3d_select.cc`. */
struct SelectPick_Params { int sel_op; bool deselect_all, select_passthrough; };
struct V3D {};
#define BASE_SELECTABLE(v3d, base) true
namespace ed::object {
enum { BA_DESELECT, BA_SELECT };
static void base_select(Base *base, int mode) { base->flag = mode == BA_SELECT ? BASE_SELECTED : 0; }
static bContext *context;
static void base_activate(bContext *, Base *base) { context->layer.active = base; }
}
static bool object_deselect_all_except(const Main &, Scene *, ViewLayer *layer, Base *keep)
{
  bool changed = false;
  for (Base &base : layer->bases) {
    if (&base != keep && base.flag) { base.flag = 0; changed = true; }
  }
  return changed;
}
static void WM_toolsystem_update_from_context_view3d(bContext *) {}
static Base *under_finger = nullptr;
'''


def select_main(picking):
    return r'''
static bool pick(bContext *C, const SelectPick_Params params)
{
  Main main_data;
  struct { Main *bmain; } vc = {&main_data};
  V3D v3d_data, *v3d = &v3d_data;
  ViewLayer *view_layer = &C->layer;
  Scene *scene = &C->scene;
  ToolSettings tools = {0};
  C->scene.toolsettings = &tools;
  Base *basact = under_finger;
  const Base *oldbasact = C->layer.active;
  bool changed_object_mode = false, changed_object = false, use_activate_selected_base = false;
  const bool is_obedit = false;
  ed::object::context = C;
  {
''' + picking + r'''
  return changed_object;
}

static wmOperatorStatus exec(bContext *C, wmOperator *op)
{
  const PointerRNA &p = *op->ptr;
  const SelectPick_Params params = {p.extend ? SEL_OP_ADD : p.deselect ? SEL_OP_SUB : p.toggle ? SEL_OP_XOR : SEL_OP_SET,
                                    p.deselect_all, p.select_passthrough};
  /* As the operator does: finished whenever there was something to pick. */
  const bool changed = pick(C, params);
  return OPERATOR_PASS_THROUGH | (changed ? OPERATOR_FINISHED : OPERATOR_CANCELLED);
}

/* An undo step is made for a finished operator only. */
static int tap(bContext &C, const int modifier, Base *on, int &steps)
{
  under_finger = on;
  PointerRNA ptr = {};
  wmOperator op = {&ptr};
  const wmEvent event = {modifier};
  wmOperatorStatus status = 0;
  if (!view3d_select_keys_tap_ios(&C, &op, &event, exec, &status)) {
    return 0;
  }
  steps += (status & OPERATOR_FINISHED) != 0;
  return 1;
}

int main()
{
  bContext C = {CTX_MODE_OBJECT};
  C.layer.bases = {{BASE_SELECTED}, {BASE_SELECTED}, {0}};
  Base *a = &C.layer.bases[0], *b = &C.layer.bases[1], *c = &C.layer.bases[2];
  C.layer.active = a;
  int steps = 0;

  /* Shift on a selected object: it stays selected. */
  CHECK(tap(C, KM_SHIFT, a, steps) && a->flag && b->flag && steps == 0);
  /* Control on an unselected one: nothing changes, not even the active object. */
  CHECK(tap(C, KM_CTRL, c, steps) && a->flag && b->flag && !c->flag && C.layer.active == a && steps == 0);
  /* Control on the active, selected one: only it leaves, in one step. */
  CHECK(tap(C, KM_CTRL, a, steps) && !a->flag && b->flag && C.layer.active == a && steps == 1);
  /* Control on another selected one leaves the active object as it is. */
  CHECK(tap(C, KM_CTRL, b, steps) && !b->flag && C.layer.active == a && steps == 2);
  /* Shift adds, in one step. */
  CHECK(tap(C, KM_SHIFT, c, steps) && c->flag && C.layer.active == c && steps == 3);
  /* Nothing under the finger. */
  CHECK(tap(C, KM_SHIFT, nullptr, steps) && c->flag && steps == 3);

  /* Without the keys, with both, with a keyboard or in another mode: as on the desktop. */
  CHECK(!tap(C, 0, a, steps) && !tap(C, KM_SHIFT | KM_CTRL, a, steps) && !tap(C, KM_ALT, a, steps));
  keyboard = true;
  CHECK(!tap(C, KM_SHIFT, a, steps) && !tap(C, KM_CTRL, a, steps));
  keyboard = false;
  C.mode = CTX_MODE_SCULPT;
  CHECK(!tap(C, KM_SHIFT, a, steps));
  /* In Edit Mode, Control selects a path and Shift adds. */
  C.mode = CTX_MODE_EDIT_MESH;
  CHECK(!tap(C, KM_CTRL, a, steps) && tap(C, KM_SHIFT, a, steps));

  /* Box, circle and lasso. */
  PointerRNA ptr = {};
  wmOperator op = {&ptr};
  wmEvent event = {KM_CTRL};
  for (const int mode : {CTX_MODE_OBJECT, CTX_MODE_EDIT_MESH}) {
    C.mode = mode;
    event.modifier = KM_CTRL;
    ptr.mode = SEL_OP_ADD;
    view3d_select_keys_area_ios(&C, &op, &event);
    CHECK(ptr.mode == SEL_OP_SUB);
    event.modifier = KM_SHIFT;
    view3d_select_keys_area_ios(&C, &op, &event);
    CHECK(ptr.mode == SEL_OP_ADD);
    event.modifier = 0;
    ptr.mode = SEL_OP_SET;
    view3d_select_keys_area_ios(&C, &op, &event);
    CHECK(ptr.mode == SEL_OP_SET);
  }
  return 0;
}
'''


@unittest.skipUnless(shutil.which('xcrun'), 'requires Apple clang')
class KeyUndoTests(unittest.TestCase):
    def test_undo_never_goes_below_a_running_tool(self):
        source = (UNDO_PROGRAM + between(NAMES, '/** The tool that is running in a window', 'static bool is_select_tool') +
                  'static GHOST_IOSKeysState update(bContext *C, wmWindow *win)\n{\n  GHOST_IOSKeysState state;\n'
                  '  ScrArea view, *area = &view;\n' +
                  between(NAMES, '  const wmEventHandler_Op *running = running_tool(win);',
                          '  const GHOST_IOSKeysShown shown') +
                  '  return state;\n}\n' + UNDO_MAIN)
        run(self, source)


@unittest.skipUnless(shutil.which('xcrun'), 'requires Apple clang')
class KeySelectionTests(unittest.TestCase):
    def test_shift_only_adds_and_control_only_removes(self):
        picking = between(SELECT, '    const bool select_passthrough = params.select_passthrough', '  if (changed_object) {\n')
        keys = between(KEYS, '/** #KM_SHIFT or #KM_CTRL', '}  // namespace blender')
        run(self, SELECT_PROGRAM + keys + select_main(picking))


if __name__ == '__main__':
    unittest.main()
