#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Which windows get the Keys button, and where the floating strip goes in them. The choice and the state
that is sent are cut out of `wm_keys_ios.cc` and `wm_strip_ios.cc` and run on made up screens."""
from pathlib import Path
import unittest

from test_keys_names_and_selection_ios import PRELUDE, between, run

WM = Path(__file__).resolve().parents[3] / 'source' / 'blender' / 'windowmanager' / 'intern'
KEYS = WM / 'wm_keys_ios.cc'
STRIP = WM / 'wm_strip_ios.cc'

PROGRAM = PRELUDE + r'''
#include <set>
enum { SPACE_EMPTY, SPACE_VIEW3D, SPACE_GRAPH, SPACE_OUTLINER, SPACE_PROPERTIES, SPACE_FILE, SPACE_IMAGE,
       SPACE_INFO, SPACE_SEQ, SPACE_TEXT, SPACE_ACTION = 12, SPACE_NLA, SPACE_NODE = 16, SPACE_CONSOLE = 18,
       SPACE_USERPREF, SPACE_CLIP, SPACE_TOPBAR, SPACE_STATUSBAR, SPACE_SPREADSHEET, SPACE_PROJECT };
enum { RGN_TYPE_WINDOW, RGN_TYPE_HEADER, RGN_TYPE_TOOLS = 4, RGN_TYPE_UI, RGN_TYPE_TOOL_HEADER };
enum { RGN_ALIGN_LEFT = 3, RGN_ALIGN_RIGHT = 4, RGN_ALIGN_BOTTOM = 2 };
enum { RGN_FLAG_HIDDEN = 1, RGN_FLAG_TOO_SMALL = 2 };
#define RGN_ALIGN_ENUM_FROM_MASK(a) (a)
struct rcti { int xmin, xmax, ymin, ymax; };
struct RegionRuntime { bool visible = true; };
struct ARegion { int regiontype, alignment, winx; rcti winrct; int flag = 0;
                 RegionRuntime storage; RegionRuntime *runtime = &storage;
                 ARegion(const ARegion &o) : regiontype(o.regiontype), alignment(o.alignment), winx(o.winx),
                                             winrct(o.winrct), flag(o.flag), storage(o.storage) {}
                 ARegion(int type, int align, int w, rcti r) : regiontype(type), alignment(align), winx(w), winrct(r) {} };
struct bToolRef {};
struct ScrAreaRuntime { bToolRef *tool = nullptr; };
struct ScrArea { int spacetype; short winx, winy; rcti totrct; std::vector<ARegion> regionbase; ScrAreaRuntime runtime; };
struct bScreen { std::vector<ScrArea> areabase; char temp = 0; };
struct WindowRuntime { void *ghostwin = nullptr; };
struct wmWindow { bScreen *screen; WindowRuntime storage; WindowRuntime *runtime = &storage; };
struct bContext {};
struct wmOperatorType { const char *idname; };
struct wmOperator { wmOperatorType *type; };
struct wmEventHandler_Op { wmOperator *op; };
struct GHOST_IOSKeysState {
  const char *title = nullptr; const char *names[6] = {}; bool undo_enabled = false, undo_with_control = false;
  int corner_x = 0, bottom_y = 0; bool on_left = false; int width = 0; unsigned long long context = 0;
  bool hidden = false;
};
struct GHOST_IOSKeysShown { bool panel = false; int toolbar_reserve = 0, sidebar_reserve = 0; };
struct GHOST_IOSStripState { int center_x = 0, top_y = 0, max_width = 0; };
enum { GHOST_IOS_KEYS_UNDO = 3, GHOST_IOS_KEYS_CANCEL, GHOST_IOS_KEYS_DONE };

static GHOST_IOSKeysState sent;
static int updates = 0;
static const ScrArea *reserved = nullptr;
static int reserved_toolbar = 0;
static bool panel_open = true;
static GHOST_IOSKeysShown GHOST_IOSKeys_update(void *, const GHOST_IOSKeysState &state)
{
  sent = state; updates++;
  GHOST_IOSKeysShown shown;
  if (!state.hidden) { shown.panel = panel_open; shown.toolbar_reserve = 76; }
  return shown;
}
struct WindowSet { std::set<const wmWindow *> all; void add(const wmWindow *w) { all.insert(w); }
                   void remove(const wmWindow *w) { all.erase(w); } bool contains(const wmWindow *w) const { return all.count(w); } };
static WindowSet open_panels;
static uint64_t files_read = 1;
static bScreen *WM_window_get_active_screen(const wmWindow *win) { return win->screen; }
static void CTX_wm_window_set(bContext *, wmWindow *) {}
static void CTX_wm_area_set(bContext *, ScrArea *) {}
static void CTX_wm_region_set(bContext *, ARegion *) {}
static int CTX_data_mode_enum(const bContext *) { return 0; }
static ARegion *BKE_area_find_region_type(const ScrArea *area, int type)
{
  for (const ARegion &region : area->regionbase) {
    if (region.regiontype == type) return const_cast<ARegion *>(&region);
  }
  return nullptr;
}
static void WM_window_native_pixel_coords(const wmWindow *, int *, int *) {}
static const wmEventHandler_Op *running_tool(const wmWindow *) { return nullptr; }
static void names_of_running(const bContext *, const wmEventHandler_Op &, GHOST_IOSKeysState &) {}
static void names_of_tool(const bContext *, const ScrArea &, GHOST_IOSKeysState &) {}
static wmOperatorType *WM_operatortype_find(const char *, bool) { return nullptr; }
static bool WM_operator_poll(bContext *, wmOperatorType *) { return false; }
static bool ED_keys_reserve_set_ios(const void *, const ScrArea *area, int toolbar, int)
{
  reserved = area; reserved_toolbar = toolbar; return false;
}
static void ED_area_tag_region_size_update(ScrArea *, ARegion *) {}
static void ED_file_screen_message_top_ios(const ScrArea *, int *) {}
'''

FUNCTIONS = lambda: (between(STRIP, 'ScrArea *strip_area_ios(', '/** Below the headers')
                     + between(STRIP, 'static void strip_place(', '/** The scene or file')
                     + between(KEYS, '/** Where the editor ends below', 'void wm_keys_update_ios('))

MAIN = r'''
static ScrArea editor(int spacetype, int width, int height, int side = 0, int align = RGN_ALIGN_RIGHT)
{
  ScrArea area = {spacetype, short(width), short(height), {0, width - 1, 0, height - 1}, {}, {}};
  area.regionbase.emplace_back(RGN_TYPE_WINDOW, 0, width, rcti{0, width - 1, 0, height - 1});
  if (side) {
    area.regionbase.emplace_back(RGN_TYPE_TOOLS, align, side, rcti{0, side - 1, 0, height - 1});
  }
  return area;
}

int main()
{
  bContext C;
  /* The file window: the file list, with the folder list on the left. */
  bScreen files = {{editor(SPACE_FILE, 1640, 2000, 480, RGN_ALIGN_LEFT)}, 1};
  bScreen preferences = {{editor(SPACE_USERPREF, 1640, 2000, 300, RGN_ALIGN_LEFT)}, 1};
  bScreen view = {{editor(SPACE_VIEW3D, 1640, 2000, 144)}};
  bScreen both = {{editor(SPACE_FILE, 1640, 1500, 480, RGN_ALIGN_LEFT), editor(SPACE_VIEW3D, 1640, 500, 144)}};
  /* A File Browser that fills the screen of the main window, and a render in its own window. */
  bScreen full_files = {{editor(SPACE_FILE, 1640, 2000, 480, RGN_ALIGN_LEFT)}};
  bScreen render = {{editor(SPACE_IMAGE, 1640, 2000, 144)}, 1};
  /* Painting in an image editor, and only lists and settings. */
  bScreen paint = {{editor(SPACE_PROPERTIES, 1640, 1500), editor(SPACE_IMAGE, 1640, 500, 144)}};
  bScreen lists = {{editor(SPACE_OUTLINER, 1640, 1500), editor(SPACE_PROPERTIES, 1640, 500)}};

  wmWindow win = {&files};
  win.runtime->ghostwin = &win;
  auto send = [&](bScreen &screen) {
    win.screen = &screen;
    sent = GHOST_IOSKeysState();
    const int before = updates;
    reserved = nullptr;
    window_update(&C, &win);
    return updates == before + 1;
  };

  for (bScreen *none : {&files, &preferences, &full_files, &render, &lists}) {
    open_panels.add(&win);
    CHECK(send(*none));
    CHECK(sent.hidden);
    CHECK(!open_panels.contains(&win));
    CHECK(reserved == nullptr && reserved_toolbar == 0);
  }
  CHECK(send(view));
  CHECK(!sent.hidden && !sent.on_left && sent.width == 144 && sent.corner_x == 1640);
  CHECK(open_panels.contains(&win) && reserved == &view.areabase[0]);
  CHECK(send(both));
  CHECK(!sent.hidden && !sent.on_left && sent.width == 144 && reserved == &both.areabase[1]);
  CHECK(send(paint));
  CHECK(!sent.hidden && reserved == &paint.areabase[1]);

  /* The strip stays in every window, and the lists beside a file or preference editor do not squeeze it. */
  for (bScreen *screen : {&files, &preferences, &view}) {
    win.screen = screen;
    GHOST_IOSStripState state;
    strip_place(&win, state);
    CHECK(state.center_x == 819 && state.top_y == 1999);
    CHECK(state.max_width == (screen == &view ? 1639 - 2 * 144 : 1639));
  }
  return 0;
}
'''


class KeysWindowTest(unittest.TestCase):
    def test_keys_only_where_there_is_something_to_paint_or_edit(self):
        run(self, PROGRAM + FUNCTIONS() + MAIN)


if __name__ == '__main__':
    unittest.main()
