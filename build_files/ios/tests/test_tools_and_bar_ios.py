#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Cut real functions out of Blender and run them with made up data: the width of the list beside the toolbar,
which tools get Cancel and Done, what Esc does in both steps of adding a shape, and the hidden bottom bar."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
EDITORS = BLENDER / 'editors'
COMPILER = shutil.which('clang++') or shutil.which('c++')

PRELUDE = '''
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#define OS_IOS 1
#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\\n", __LINE__, #expr); return 1; } } while (0)
#define ELEM(v, a, ...) elem(v, a, ##__VA_ARGS__)
template<typename T, typename... A> bool elem(const T &v, const A &...a) { return ((v == a) || ...); }
#define STREQ(a, b) (strcmp(a, b) == 0)
#define STRPREFIX(a, b) (strncmp(a, b, strlen(b)) == 0)
'''


def cut(path, start, end='\n}\n'):
    text = path.read_text(encoding='utf-8')
    begin = text.index(start)
    return text[begin:text.index(end, begin) + len(end)]


def run_program(test, source):
    with tempfile.TemporaryDirectory(prefix='blender-step09-') as directory:
        root = Path(directory)
        (root / 'main.cc').write_text(source, encoding='utf-8')
        build = subprocess.run([COMPILER, '-std=c++20', '-w', '-g', '-fsanitize=address,undefined',
                                '-fno-sanitize-recover=all', str(root / 'main.cc'), '-o', str(root / 'main')],
                               capture_output=True, text=True, timeout=300)
        test.assertEqual(build.returncode, 0, build.stderr)
        result = subprocess.run([str(root / 'main')], capture_output=True, text=True, timeout=60)
        test.assertEqual(result.returncode, 0, result.stdout + result.stderr)


def longest_tool_names():
    """The longest names the toolbar of any mode can show."""
    source = (REPOSITORY / 'scripts/startup/bl_ui/space_toolsystem_toolbar.py').read_text(encoding='utf-8')
    return sorted(set(re.findall(r'label="([^"\\]+)"', source)), key=len)[-12:]


@unittest.skipUnless(COMPILER, 'requires a C++ compiler')
class ListWidthTests(unittest.TestCase):
    def test_the_list_keeps_its_width_however_long_the_names_are(self):
        interface = EDITORS / 'interface/interface.cc'
        names = ', '.join(f'"{name}"' for name in longest_tool_names())
        run_program(self, PRELUDE + '''
#define UI_SCALE_FAC 2.0f
enum class ButtonType { But, Sepr, SeprLine, SeprSpacer };
struct rctf { float xmin, xmax, ymin, ymax; };
static float BLI_rctf_size_x(const rctf *r) { return r->xmax - r->xmin; }
static float BLI_rctf_size_y(const rctf *r) { return r->ymax - r->ymin; }
static void BLI_rctf_init_minmax(rctf *r) { *r = {1e9f, -1e9f, 1e9f, -1e9f}; }
static void BLI_rctf_union(rctf *a, const rctf *b) {
  a->xmin = std::min(a->xmin, b->xmin); a->xmax = std::max(a->xmax, b->xmax);
  a->ymin = std::min(a->ymin, b->ymin); a->ymax = std::max(a->ymax, b->ymax);
}
static float max_ff(float a, float b) { return a > b ? a : b; }
enum { BLOCK_POPUP_HOLD = 1, BLOCK_BOUNDS = 1, BLOCK_BOUNDS_TEXT = 2 };
struct Button { ButtonType type = ButtonType::But; rctf rect = {}; std::string drawstr, str; int alignnr = 0; };
struct Pointers {
  std::vector<std::unique_ptr<Button>> list;
  bool is_empty() const { return list.empty(); }
  std::unique_ptr<Button> *begin() { return list.data(); }
  std::unique_ptr<Button> *end() { return list.data() + list.size(); }
};
struct Panel { float sizex, sizey; };
struct Block {
  Pointers buttons_ptrs;
  rctf rect, safety;
  int flag = 0, bounds_type = 0;
  float bounds = 0, minbounds = 0;
  Panel *panel = nullptr;
  Button *first_but() { return buttons_ptrs.list[0].get(); }
  std::vector<std::reference_wrapper<Button>> buttons() {
    std::vector<std::reference_wrapper<Button>> all;
    for (auto &but : buttons_ptrs.list) { all.push_back(*but); }
    return all;
  }
};
struct Widget { int uifont_id; };
struct uiStyle { Widget widget; };
static const uiStyle *style_get() { static uiStyle style; return &style; }
static void fontstyle_set(const Widget *) {}
static float BLF_width(int, const char *, size_t length) { return 14.0f * length; }
static float dropdown_text_scale_ios(const Block *) { return 1.0f; }
static bool but_is_row_alignment_group(const Button *, const Button *) { return false; }
static void button_update(Button *) {}
''' + cut(interface, 'static void block_bounds_calc_text(') + cut(interface, 'void block_bounds_calc(Block *block)') +
            cut(interface, 'void block_bounds_set_normal(') + cut(interface, 'void block_bounds_set_text(') +
            cut(EDITORS / 'interface/interface_tool_ios.cc', 'bool tool_list_bounds_ios(') + '''
static float width(const int flag, const std::vector<const char *> &names)
{
  Block block;
  block.flag = flag;
  float y = 0;
  for (const char *name : names) {
    auto but = std::make_unique<Button>();
    but->drawstr = but->str = name;
    but->rect = {0, 126, y, y + 120};
    y += 120;
    block.buttons_ptrs.list.push_back(std::move(but));
  }
  /* What `block_func_POPUP` does. */
  block.minbounds = 126;
  block_bounds_set_text(&block, 3 * 40);
  tool_list_bounds_ios(&block);
  if (block.bounds_type == BLOCK_BOUNDS_TEXT) {
    block_bounds_calc_text(&block, 0.0f);
    block.bounds = 0;
  }
  block_bounds_calc(&block);
  return BLI_rctf_size_x(&block.rect);
}
int main()
{
  const std::vector<const char *> names = {''' + names + '''};
  CHECK(width(BLOCK_POPUP_HOLD, names) == 126);
  /* Other menus are as wide as their names, as before. */
  CHECK(width(0, names) > 200);
  return 0;
}
''')


@unittest.skipUnless(COMPILER, 'requires a C++ compiler')
class ToolButtonTests(unittest.TestCase):
    def test_which_tools_get_cancel_and_done(self):
        strip = BLENDER / 'windowmanager/intern/wm_strip_ios.cc'
        run_program(self, PRELUDE + '''
struct wmOperator;
using Modal = void (*)();
static void WM_gesture_box_modal() {}
static void WM_gesture_lasso_modal() {}
static void WM_gesture_circle_modal() {}
static void WM_gesture_straightline_modal() {}
struct wmOperatorType { const char *idname; Modal modal; };
struct wmOperator { const wmOperatorType *type; wmOperator *opm; };
''' + cut(strip, 'enum class ToolButtons', ';\n') + cut(strip, 'static ToolButtons tool_buttons(') + '''
static ToolButtons of(const char *id, Modal modal = nullptr)
{
  wmOperatorType type = {id, modal};
  wmOperator op = {&type, nullptr};
  return tool_buttons(&op);
}
int main()
{
  for (const char *id : {"TRANSFORM_OT_translate", "TRANSFORM_OT_mirror", "MESH_OT_loopcut",
                         "MESH_OT_knife_tool", "MESH_OT_bevel", "MESH_OT_inset", "GREASE_PENCIL_OT_primitive_arc",
                         "GREASE_PENCIL_OT_primitive_curve", "POSE_OT_breakdown", "UV_OT_stitch"}) {
    CHECK(of(id) == ToolButtons::CancelDone);
  }
  /* Return doesn't finish these. */
  CHECK(of("VIEW3D_OT_interactive_add") == ToolButtons::Cancel);
  CHECK(of("VIEW3D_OT_select_box", WM_gesture_box_modal) == ToolButtons::Cancel);
  /* Renders, bakes and other work never get buttons. */
  for (const char *id : {"RENDER_OT_render", "RENDER_OT_opengl", "OBJECT_OT_bake", "WM_OT_save_mainfile",
                         "SCREEN_OT_animation_step", "VIEW3D_OT_rotate", "PAINT_OT_brush_stroke"}) {
    CHECK(of(id) == ToolButtons::None);
  }
  /* A macro runs one of its tools at a time. */
  wmOperatorType cut = {"MESH_OT_loopcut", nullptr}, macro = {"MESH_OT_loopcut_slide", nullptr};
  wmOperator part = {&cut, nullptr}, whole = {&macro, &part};
  CHECK(tool_buttons(&whole) == ToolButtons::CancelDone);
  return 0;
}
''')

    def test_cancel_works_in_both_steps_of_adding_a_shape_and_return_finishes_neither(self):
        placement = EDITORS / 'space_view3d/view3d_placement.cc'
        keys = cut(placement, '  /* Handle modal key-map. */', '\n  if (ipd->wait_for_input) {')
        keys = keys[:keys.rindex('\n  if (ipd->wait_for_input) {')]
        run_program(self, PRELUDE + '''
#define ATTR_FALLTHROUGH [[fallthrough]]
enum { EVT_MODAL_MAP = 1, EVT_ESCKEY, EVT_RETKEY, RIGHTMOUSE, MOUSEMOVE, LEFTMOUSE };
enum { PLACE_MODAL_FIXED_ASPECT_ON, PLACE_MODAL_FIXED_ASPECT_OFF, PLACE_MODAL_PIVOT_CENTER_ON,
       PLACE_MODAL_PIVOT_CENTER_OFF, PLACE_MODAL_SNAP_ON, PLACE_MODAL_SNAP_OFF };
enum { SCE_SNAP = 1 };
enum wmOperatorStatus { OPERATOR_CANCELLED = 1, OPERATOR_RUNNING_MODAL = 2 };
struct ToolSettings { int snap_flag = 0; };
struct Scene { ToolSettings *toolsettings; };
struct Step { bool is_fixed_aspect, is_fixed_aspect_init, is_centered, is_centered_init; };
struct InteractivePlaceData {
  Step step[2] = {};
  int step_index = 0;
  Scene *scene = nullptr;
  bool is_snap_invert = false, use_snap = false;
  int snap_to_restore = 7;
  int *snap_to_ptr = nullptr;
};
struct wmEvent { int type, val; };
static int exits = 0;
static void view3d_interactive_add_exit(void *, void *) { exits++; }
static wmOperatorStatus keys(InteractivePlaceData *ipd, const wmEvent *event)
{
  void *C = nullptr, *op = nullptr;
  bool do_redraw = false, do_cursor_update = false;
''' + keys + '''
  return OPERATOR_RUNNING_MODAL;
}
int main()
{
  for (const int step : {0, 1}) {
    int snap_to = 0;
    InteractivePlaceData ipd;
    ipd.step_index = step;
    ipd.snap_to_ptr = &snap_to;
    const wmEvent enter = {EVT_RETKEY, 0}, escape = {EVT_ESCKEY, 0};
    CHECK(keys(&ipd, &enter) == OPERATOR_RUNNING_MODAL);
    CHECK(keys(&ipd, &escape) == OPERATOR_CANCELLED);
    CHECK(snap_to == 7);
  }
  CHECK(exits == 2);
  return 0;
}
''')


@unittest.skipUnless(COMPILER, 'requires a C++ compiler')
class StripTests(unittest.TestCase):
    def test_messages_and_jobs_show_in_every_window_and_leave_with_the_status_bar(self):
        strip = BLENDER / 'windowmanager/intern/wm_strip_ios.cc'
        run_program(self, PRELUDE + '''
#define IFACE_(s) s
#define RPT_(s) s
enum { SPACE_VIEW3D = 1, SPACE_IMAGE, RGN_TYPE_HEADER, RGN_TYPE_TOOL_HEADER, RGN_TYPE_TOOLS,
       WM_JOB_TYPE_ANY = 0, WM_JOB_TYPE_GENERATE_TEXTURE_CACHE, WM_JOB_TYPE_COMPOSITE,
       WM_JOB_TYPE_SEQ_BUILD_PROXY, WM_JOB_TYPE_SEQ_BUILD_PREVIEW, WM_JOB_TYPE_SEQ_DRAW_THUMBNAIL,
       WM_JOB_TYPE_CLIP_BUILD_PROXY, WM_JOB_TYPE_CLIP_PREFETCH, WM_JOB_TYPE_CLIP_TRACK_MARKERS,
       WM_JOB_TYPE_CLIP_SOLVE_CAMERA, RPT_ERROR_ALL = 4 };
struct rcti { int xmin, xmax, ymin, ymax; };
struct RegionRuntime { bool visible = true; };
struct ARegion { int regiontype; rcti winrct; int winx; RegionRuntime *runtime; };
struct ScrArea { int spacetype; int winx, winy; rcti totrct; std::vector<ARegion> regionbase; };
struct bScreen { std::vector<ScrArea> areabase; };
struct WindowRuntime { void *ghostwin; };
struct wmWindow { bScreen *screen; WindowRuntime *runtime; };
struct Report { const char *message; int type; };
struct ReportList { void *reporttimer = nullptr; };
struct WmRuntime { ReportList reports; };
struct wmWindowManager { std::vector<wmWindow> windows; WmRuntime *runtime; };
struct Scene {};
struct Main { std::vector<Scene> scenes; };
struct bContext { wmWindowManager *wm; Main *bmain; };
static struct { bool background = false, is_break = false; } G;
enum class ToolButtons { None, Cancel, CancelDone };

static Report the_report = {"File saved", 0};
static bool bar_shown = false, job_runs = false, stopped_by_owner = false, tap_stop = false;
static int job_type = WM_JOB_TYPE_ANY;
static ToolButtons buttons_now = ToolButtons::None;
static wmWindowManager *CTX_wm_manager(bContext *C) { return C->wm; }
static Main *CTX_data_main(bContext *C) { return C->bmain; }
static bool ED_statusbar_shown_ios() { return bar_shown; }
static const Report *BKE_reports_last_displayable(ReportList *) { return &the_report; }
static bool WM_jobs_progress_test(const wmWindowManager *, const void *, int type)
{ return job_runs && (type == WM_JOB_TYPE_ANY || type == job_type); }
static bool WM_jobs_is_stopped(const wmWindowManager *, const void *) { return false; }
static const char *WM_jobs_name(const wmWindowManager *, const void *) { return "Render"; }
static float WM_jobs_progress(const wmWindowManager *, const void *) { return 0.5f; }
static void WM_jobs_stop_all_from_owner(wmWindowManager *, const void *) { stopped_by_owner = true; }
static bScreen *WM_window_get_active_screen(wmWindow *win) { return win->screen; }
static void WM_window_native_pixel_coords(wmWindow *, int *, int *) {}
static ToolButtons window_tool_buttons(const wmWindow *) { return buttons_now; }
''' + cut(REPOSITORY / 'intern/ghost/GHOST_IOSStrip.hh', 'struct GHOST_IOSStripState {', '\n};\n') + '''
static std::vector<GHOST_IOSStripState> states;
static bool GHOST_IOSStrip_update(void *, const GHOST_IOSStripState &state)
{ states.push_back(state); return tap_stop; }
''' + cut(strip, 'static const ScrArea *strip_area(') + cut(strip, 'static void strip_place(') +
            cut(strip, 'static const void *job_owner(') + cut(strip, 'static void job_stop(') +
            cut(strip, 'void wm_strip_update_ios(') + '''
int main()
{
  static RegionRuntime visible;
  /* A 3D view with two rows of header and a toolbar, beside a larger image editor. */
  bScreen with_view, only_images;
  ScrArea view = {SPACE_VIEW3D, 1000, 900, {0, 1000, 0, 900},
                  {{RGN_TYPE_HEADER, {0, 1000, 850, 900}, 1000, &visible},
                   {RGN_TYPE_TOOL_HEADER, {0, 1000, 800, 850}, 1000, &visible},
                   {RGN_TYPE_TOOLS, {0, 100, 0, 800}, 100, &visible}}};
  ScrArea image = {SPACE_IMAGE, 2000, 900, {1000, 3000, 0, 900}, {}};
  with_view.areabase = {image, view};
  /* A render window, or one maximized editor. */
  only_images.areabase = {image};
  int ghost = 0;
  WindowRuntime runtime = {&ghost};
  WmRuntime wm_runtime;
  wmWindowManager wm = {{{&with_view, &runtime}, {&only_images, &runtime}}, &wm_runtime};
  Main bmain = {{Scene()}};
  bContext context = {&wm, &bmain};

  /* Nothing to show. */
  wm_strip_update_ios(&context);
  CHECK(states.size() == 2 && !states[0].message && !states[0].job && !states[0].show_cancel);

  /* A message and buttons at once, in both windows. */
  states.clear();
  wm_runtime.reports.reporttimer = &ghost;
  buttons_now = ToolButtons::CancelDone;
  wm_strip_update_ios(&context);
  CHECK(states.size() == 2);
  for (const auto &state : states) {
    CHECK(strcmp(state.message, "File saved") == 0 && state.show_cancel && state.show_done);
  }
  CHECK(states[0].center_x == 500 && states[0].top_y == 800 && states[0].max_width == 800);
  CHECK(states[1].center_x == 2000 && states[1].top_y == 900);

  /* A render can be stopped from the strip. */
  states.clear();
  job_runs = tap_stop = true;
  wm_strip_update_ios(&context);
  CHECK(states[0].job && states[0].progress == 0.5f && states[0].job_can_stop && G.is_break);
  CHECK(!stopped_by_owner);
  G.is_break = false;
  job_type = WM_JOB_TYPE_COMPOSITE;
  wm_strip_update_ios(&context);
  CHECK(stopped_by_owner && !G.is_break);

  /* With the status bar, messages and jobs are there, and only the buttons stay. */
  states.clear();
  tap_stop = false;
  bar_shown = true;
  wm_strip_update_ios(&context);
  CHECK(!states[0].message && !states[0].job && states[0].show_cancel);
  return 0;
}
''')


@unittest.skipUnless(COMPILER, 'requires a C++ compiler')
class ToolValueTests(unittest.TestCase):
    def test_the_header_names_every_choice_of_a_running_bevel(self):
        mesh = EDITORS / 'mesh/editmesh_bevel.cc'
        values = (EDITORS / 'include/ED_tool_values_ios.hh').read_text(encoding='utf-8')
        add = values[values.index('inline void ED_tool_choice_add_ios('):]
        add = add[:add.index('\n}\n') + 3]
        run_program(self, PRELUDE + '''
#define IFACE_(s) s
#define NUM_STR_REP_LEN 64
#define SNPRINTF_UTF8(d, ...) snprintf(d, sizeof(d), __VA_ARGS__)
#define B_UNIT_LENGTH 0
enum { BEVEL_AMT_PERCENT = 3, OFFSET_VALUE = 0, SEGMENTS_VALUE, PROFILE_VALUE };
enum { BEV_MODAL_CONFIRM, BEV_MODAL_CANCEL, BEV_MODAL_PRECISION_ON, BEV_MODAL_SNAP_ON,
       BEV_MODAL_OFFSET_MODE_CHANGE, BEV_MODAL_VALUE_OFFSET, BEV_MODAL_VALUE_SEGMENTS,
       BEV_MODAL_VALUE_PROFILE, BEV_MODAL_CLAMP_OVERLAP_TOGGLE, BEV_MODAL_HARDEN_NORMALS_TOGGLE,
       BEV_MODAL_MARK_SEAM_TOGGLE, BEV_MODAL_MARK_SHARP_TOGGLE, BEV_MODAL_AFFECT_CHANGE,
       BEV_MODAL_OUTER_MITER_CHANGE, BEV_MODAL_INNER_MITER_CHANGE, BEV_MODAL_PROFILE_TYPE_CHANGE,
       BEV_MODAL_VERTEX_MESH_CHANGE };
/* What `fmt::format` does here: each {} takes the next value. */
namespace fmt {
static std::string text(const std::string &v) { return v; }
static std::string text(const char *v) { return v; }
static std::string text(int v) { return std::to_string(v); }
static std::string text(float v) { return std::to_string(v); }
template<typename... A> std::string format(const char *f, const A &...a) {
  const std::string values[] = {text(a)...};
  std::string out;
  int next = 0;
  for (; *f; f++) {
    if (f[0] == '{' && f[1] == '}') { out += values[next++]; f++; }
    else { out += *f; }
  }
  return out;
}
}
struct Scene { int unit; };
struct PropertyRNA { const char *name; };
struct RNAStruct {};
struct wmOperatorType {};
struct BevelData { float shift_value[3] = {-1, -1, -1}; int value_mode = 0; bool use_precision = false, use_snap = false; };
struct wmOperator { RNAStruct *ptr; BevelData *customdata; wmOperatorType *type; };
struct bContext {};
static std::string header;
static Scene scene;
static Scene *CTX_data_scene(bContext *) { return &scene; }
static void *CTX_wm_area(bContext *) { return nullptr; }
static void ED_area_status_text(void *, const char *text) { header = text; }
static int RNA_enum_get(RNAStruct *, const char *) { return 0; }
static float RNA_float_get(RNAStruct *, const char *) { return 0.5f; }
static int RNA_int_get(RNAStruct *, const char *) { return 2; }
static bool RNA_boolean_get(RNAStruct *, const char *name) { return strcmp(name, "mark_seam") == 0; }
static void BKE_unit_value_as_string_scaled(char *out, int, double, int, int, int, bool, bool) { strcpy(out, "0.1 m"); }
static PropertyRNA *RNA_struct_find_property(RNAStruct *, const char *name) { static PropertyRNA prop; prop.name = name; return &prop; }
static int RNA_property_enum_get(RNAStruct *, PropertyRNA *) { return 0; }
static void RNA_property_enum_name_gettexted(bContext *, RNAStruct *, PropertyRNA *prop, int, const char **out)
{
  const char *name = prop->name;
  *out = !strcmp(name, "offset_type") ? "Offset" : !strcmp(name, "affect") ? "Edges" :
         !strcmp(name, "miter_outer") ? "Arc" : !strcmp(name, "miter_inner") ? "Sharp" :
         !strcmp(name, "vmesh_method") ? "Grid Fill" : "Superellipse";
}
struct WorkspaceStatus {
  WorkspaceStatus(bContext *) {}
  template<typename... A> void opmodal(const A &...) {}
};
''' + add + cut(mesh, 'static void edbm_bevel_update_status_text(') + '''
int main()
{
  RNAStruct rna;
  BevelData data;
  wmOperatorType type;
  wmOperator op = {&rna, &data, &type};
  bContext C;
  edbm_bevel_update_status_text(&C, &op);
  for (const char *part : {"Offset: 0.1 m", "Edges", "Mark Seam", "Arc", "Sharp", "Grid Fill", "Superellipse"}) {
    CHECK(header.find(part) != std::string::npos);
  }
  CHECK(header.find("Clamp") == std::string::npos);
  return 0;
}
''')


@unittest.skipUnless(COMPILER, 'requires a C++ compiler')
class BottomBarTests(unittest.TestCase):
    def test_the_bar_follows_the_app_setting_and_the_file_keeps_what_it_says(self):
        screen = EDITORS / 'screen/screen_edit.cc'
        run_program(self, PRELUDE + '''
enum { SCREEN_COLLAPSE_STATUSBAR = 2, SPACE_STATUSBAR = 1, GLOBAL_AREA_ALIGN_BOTTOM = 1 };
struct rcti { int xmin, xmax, ymin, ymax; };
struct Global_ { short cur_fixed_height, size_min; };
struct ScrArea { Global_ *global; int spacetype; };
struct bScreen { int flag; };
struct wmWindow { void *workspace_hook; struct { std::vector<ScrArea> areabase; } global_areas; };
static bScreen the_screen;
static bool shown = false;
static short height = 0;
static bool ED_statusbar_shown_ios() { return shown; }
static bScreen *BKE_workspace_active_screen_get(void *) { return &the_screen; }
static int screen_global_header_size() { return 26; }
static void WM_window_rect_calc(wmWindow *, rcti *rect) { *rect = {0, 800, 0, 1200}; }
static void screen_global_area_refresh(wmWindow *, bScreen *, int, int, const rcti *, short size, short, short)
{ height = size; }
''' + cut(screen, 'static void screen_global_statusbar_area_refresh(') +
            cut(screen, 'void ED_screen_global_areas_sync(') + '''
int main()
{
  wmWindow win = {};
  for (const int flag : {0, int(SCREEN_COLLAPSE_STATUSBAR)}) {
    the_screen.flag = flag;
    shown = false;
    screen_global_statusbar_area_refresh(&win, &the_screen);
    CHECK(height == 1);
    shown = true;
    screen_global_statusbar_area_refresh(&win, &the_screen);
    CHECK(height > 10);
    ED_screen_global_areas_sync(&win);
    CHECK(the_screen.flag == flag);
  }
  return 0;
}
''')


    def test_show_status_bar_is_remembered_and_places_every_window_again(self):
        bar = EDITORS / 'screen/screen_icon_bar_ios.cc'
        run_program(self, PRELUDE + '''
#include <map>
using CFStringRef = const char *;
using CFTypeRef = const bool *;
#define CFSTR(s) s
#define STATUSBAR_SETTING CFSTR("BlenderIOSStatusBar")
static const bool kCFBooleanTrue_ = true, kCFBooleanFalse_ = false;
#define kCFBooleanTrue (&kCFBooleanTrue_)
#define kCFBooleanFalse (&kCFBooleanFalse_)
static const char *const kCFPreferencesCurrentApplication = "app";
static std::map<std::string, bool> stored;
static bool CFPreferencesGetAppBooleanValue(CFStringRef key, CFStringRef, void *) { return stored[key]; }
static void CFPreferencesSetAppValue(CFStringRef key, CFTypeRef value, CFStringRef) { stored[key] = *value; }
static void CFPreferencesAppSynchronize(CFStringRef) {}
struct bScreen { bool do_refresh = false; };
struct wmWindow { bScreen screen; };
struct wmWindowManager { std::vector<wmWindow> windows; };
static wmWindowManager wm;
struct Lists { void *first(); };
void *Lists::first() { return &wm; }
static struct MainLists { Lists wm; } the_main;
#define G_MAIN (&the_main)
static bScreen *WM_window_get_active_screen(wmWindow *win) { return &win->screen; }
''' + cut(bar, 'static bool &statusbar_shown_cache()') + cut(bar, 'bool ED_statusbar_shown_ios()') +
            cut(bar, 'void ED_statusbar_set_shown_ios(') + '''
int main()
{
  wm.windows.resize(2);
  CHECK(!ED_statusbar_shown_ios());
  ED_statusbar_set_shown_ios(true);
  CHECK(ED_statusbar_shown_ios() && stored["BlenderIOSStatusBar"]);
  CHECK(wm.windows[0].screen.do_refresh && wm.windows[1].screen.do_refresh);
  ED_statusbar_set_shown_ios(false);
  CHECK(!ED_statusbar_shown_ios() && !stored["BlenderIOSStatusBar"]);
  return 0;
}
''')

if __name__ == '__main__':
    unittest.main()
