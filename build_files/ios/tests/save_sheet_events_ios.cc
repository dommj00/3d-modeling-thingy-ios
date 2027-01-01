/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Stand-ins around `wm_save_sheet_ios.cc` and `wm_handler_fileselect_do()`, which the test pastes in
 * where marked. See `test_save_sheet_events_ios.py`. */

#include "BLI_build_config.hh"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>

#include "ED_file_places_ios.hh"
#include "GHOST_IOSSaveSheet.hh"

namespace fs = std::filesystem;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL line %d: %s\n", __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)
#define FILE_MAX 1024
#define STRNCPY(dst, src) snprintf(dst, sizeof(dst), "%s", std::string(src).c_str())
#define STREQ(a, b) (strcmp(a, b) == 0)
#define IFACE_(s) s
#define TIP_(s) s
#define DATA_(s) s
#define RPT_(s) s
#define BLI_assert(x) assert(x)
#define OPERATOR_RETVAL_CHECK(x)
#define CLOG_ERROR(log, ...) (void)(log)

namespace blender {

typedef unsigned char uchar;

struct CLG_LogRef {
  const char *name;
};

template<typename T> struct ListBaseT {
  std::vector<T *> items;
  struct It {
    T *const *at;
    T &operator*() const { return **at; }
    void operator++() { at++; }
    bool operator!=(const It &other) const { return at != other.at; }
  };
  It begin() const { return {items.data()}; }
  It end() const { return {items.data() + items.size()}; }
  T *first() const { return items.empty() ? nullptr : items.front(); }
  bool is_empty() const { return items.empty(); }
  void add(T *item) { items.push_back(item); }
  struct Copy {
    ListBaseT list;
    It begin() const { return list.begin(); }
    It end() const { return list.end(); }
  };
  Copy items_mutable() const { return {*this}; }
};
template<typename T> void BLI_remlink(ListBaseT<T> *list, void *item)
{
  auto &v = list->items;
  v.erase(std::remove(v.begin(), v.end(), static_cast<T *>(item)), v.end());
}
template<typename T> void MEM_delete(T *value)
{
  delete value;
}

/* Properties of an operator. */
enum PropertyType { PROP_BOOLEAN, PROP_STRING, PROP_ENUM };
struct PropertyRNA {
  PropertyType type;
  bool b = false;
  std::string s;
  bool set = true;
};
struct PointerRNA {
  std::map<std::string, PropertyRNA> *props;
};
static PropertyRNA *RNA_struct_find_property(PointerRNA *ptr, const char *name)
{
  auto found = ptr->props->find(name);
  return found == ptr->props->end() ? nullptr : &found->second;
}
static PropertyType RNA_property_type(PropertyRNA *prop) { return prop->type; }
static bool RNA_property_boolean_get(PointerRNA *, PropertyRNA *prop) { return prop->b; }
static void RNA_property_boolean_set(PointerRNA *, PropertyRNA *prop, bool value) { prop->b = value, prop->set = true; }
static int RNA_property_enum_get(PointerRNA *, PropertyRNA *) { return 0; }
static void RNA_property_enum_identifier(void *, PointerRNA *, PropertyRNA *prop, int, const char **r)
{
  *r = prop->s.c_str();
}
static std::string RNA_string_get(PointerRNA *ptr, const char *name)
{
  PropertyRNA *prop = RNA_struct_find_property(ptr, name);
  return prop ? prop->s : "";
}
static bool RNA_struct_property_is_set_ex(PointerRNA *ptr, const char *name, bool)
{
  PropertyRNA *prop = RNA_struct_find_property(ptr, name);
  return prop && prop->set;
}
static bool RNA_property_is_set(PointerRNA *, PropertyRNA *prop) { return prop->set; }
static void RNA_property_string_get(PointerRNA *, PropertyRNA *prop, char *r) { strcpy(r, prop->s.c_str()); }
static void RNA_property_string_set(PointerRNA *, PropertyRNA *prop, const char *value)
{
  prop->s = value, prop->set = true;
}
static bool RNA_property_update_check(PropertyRNA *) { return false; }
struct bContext;
static void RNA_property_update(bContext *, PointerRNA *, PropertyRNA *) {}

/* Paths. */
static const char *BLI_path_extension(const char *path)
{
  const char *name = strrchr(path, '/');
  return strrchr(name ? name : path, '.');
}
static bool BLI_path_is_rel(const char *path) { return strncmp(path, "//", 2) == 0; }
static void BLI_path_abs(char *, const char *) {}
static void BLI_path_rel(char *, const char *) {}
static void BLI_path_slash_ensure(char *path, size_t) { if (path[strlen(path) - 1] != '/') strcat(path, "/"); }
static void BLI_path_join(char *out, size_t size, const char *a, const char *b) { snprintf(out, size, "%s%s", a, b); }
static bool BLI_exists(const char *path) { return fs::exists(path); }

/* Reports. */
enum { RPT_INFO = 2, RPT_WARNING = 8, RPT_ERROR = 32, RPT_ERROR_ALL = 32 };
template<typename List> static int BLI_findindex(const List *list, const void *item)
{
  for (size_t i = 0; i < list->items.size(); i++) {
    if (static_cast<const void *>(list->items[i]) == item) {
      return int(i);
    }
  }
  return -1;
}
struct Report {
  int type;
  char *message;
};
struct ReportList {
  ListBaseT<Report> list;
};
static void BKE_report(ReportList *reports, int type, const char *message)
{
  reports->list.add(new Report{type, strdup(message)});
}
static void BKE_report_print_level_set(ReportList *, int) {}

/* The window manager. */
struct wmOperator;
struct wmOperatorType {
  const char *idname;
  const char *name;
  int flag = 0;
  bool (*check)(bContext *, wmOperator *) = nullptr;
  int (*exec)(bContext *, wmOperator *) = nullptr;
  void (*cancel)(bContext *, wmOperator *) = nullptr;
};
struct wmOperator {
  wmOperatorType *type;
  PointerRNA *ptr;
  ReportList *reports;
  std::map<std::string, PropertyRNA> props;
  PointerRNA pointer;
  ReportList report_list;
  int ran = 0, cancelled = 0;
};
typedef int wmOperatorStatus;
enum { OPERATOR_RUNNING_MODAL = 1, OPERATOR_CANCELLED = 2, OPERATOR_FINISHED = 4 };
enum { OPTYPE_UNDO = 2, OPTYPE_UNDO_GROUPED = 4 };
enum { EVT_FILESELECT_FULL_OPEN = 1, EVT_FILESELECT_EXEC, EVT_FILESELECT_CANCEL, EVT_FILESELECT_EXTERNAL_CANCEL };
enum eHandlerActionFlag { WM_HANDLER_CONTINUE, WM_HANDLER_BREAK };
enum { WM_HANDLER_TYPE_OP = 2 };
struct wmEventHandler {
  int type = WM_HANDLER_TYPE_OP;
};
struct ScrArea;
struct ARegion {
  int flag = 0, alignment = 0;
};
struct wmWindow;
struct wmEventHandler_Op {
  wmEventHandler head;
  bool is_fileselect = true;
  bool is_fileselect_keep_popup = false;
  wmOperator *op = nullptr;
  struct {
    wmWindow *win = nullptr;
    ScrArea *area = nullptr;
    ARegion *region = nullptr;
  } context;
};
struct SpaceFile {
  wmOperator *op = nullptr;
};
struct SpaceData {
  SpaceFile file;
  template<typename T> T *first_as() { return &file; }
  bool is_single() const { return true; }
};
struct ScrArea {
  int spacetype;
  bool full = false;
  SpaceData spacedata;
};
struct bScreen {
  ListBaseT<ScrArea> areabase;
  bool temp = false;
};
struct wmEvent {
  int xy[2];
};
struct WindowRuntime {
  void *ghostwin;
  ListBaseT<wmEventHandler> modalhandlers;
  wmEvent *eventstate;
};
struct wmWindow {
  WindowRuntime *runtime;
  bScreen *screen;
};
struct WmRuntime {
  ReportList reports;
  wmWindow *winactive = nullptr;
};
struct wmWindowManager {
  ListBaseT<wmWindow> windows;
  WmRuntime *runtime;
  int op_undo_depth = 0;
};
struct Main {};
struct bContext {
  wmWindowManager *wm;
  wmWindow *win = nullptr;
  ScrArea *area = nullptr;
  ARegion *region = nullptr;
};
static wmWindowManager *CTX_wm_manager(const bContext *C) { return C->wm; }
static wmWindow *CTX_wm_window(const bContext *C) { return C->win; }
static ScrArea *CTX_wm_area(const bContext *C) { return C->area; }
static ARegion *CTX_wm_region(const bContext *C) { return C->region; }
static void CTX_wm_window_set(bContext *C, wmWindow *win) { C->win = win; }
static void CTX_wm_area_set(bContext *C, ScrArea *area) { C->area = area; }
static void CTX_wm_region_set(bContext *C, ARegion *region) { C->region = region; }
static Main *CTX_data_main(bContext *) { static Main main; return &main; }
static std::string blendfile;
static const char *BKE_main_blendfile_path(Main *) { return blendfile.c_str(); }

struct UserDef {
  int flag = 0, filebrowser_display_type = 0;
} U;
enum { USER_FILECOMPRESS = 1, USER_TEMP_SPACE_DISPLAY_WINDOW = 1, SPACE_VIEW3D = 1, SPACE_FILE = 5 };
enum { RGN_TYPE_HEADER = 1, RGN_FLAG_HIDDEN = 1, RGN_ALIGN_BOTTOM = 2 };

static std::string WM_operatortype_name(wmOperatorType *type, PointerRNA *) { return type->name; }

/* What the functions under test ask of the rest of Blender, counted. */
static std::vector<std::pair<int, wmOperator *>> events;
static void WM_event_fileselect_event(wmWindowManager *, void *op, int value)
{
  events.push_back({value, static_cast<wmOperator *>(op)});
}
static int file_screens = 0, areas_restored = 0, params_read = 0, frees = 0;
static ScrArea file_area = {SPACE_FILE};
static ARegion file_header;
static ScrArea *ED_screen_temp_space_open(bContext *, const char *, int, int, bool)
{
  file_screens++;
  return &file_area;
}
static ARegion *BKE_area_find_region_type(ScrArea *, int) { return &file_header; }
static void ED_fileselect_set_params_from_userdef(SpaceFile *) {}
static void ED_fileselect_params_to_userdef(SpaceFile *) { params_read++; }
static void ED_screen_full_prevspace(bContext *, ScrArea *) { areas_restored++; }
static void ED_area_prevspace(bContext *, ScrArea *) { areas_restored++; }
static void ED_area_do_refresh(bContext *, ScrArea *) {}
static bScreen *WM_window_get_active_screen(const wmWindow *win) { return win->screen; }
static bool WM_window_is_temp_screen(const wmWindow *win) { return win->screen->temp; }
static void wm_window_close_request(bContext *, wmWindowManager *, wmWindow *) { areas_restored++; }
static void wm_window_make_drawable(wmWindowManager *, wmWindow *) {}
static bool wm_cursor_position_get(wmWindow *, int *, int *) { return false; }
static void copy_v2_v2_int(int *, const int *) {}
static void wm_handler_op_context(bContext *C, wmEventHandler_Op *handler, const wmEvent *)
{
  C->area = handler->context.area;
  C->region = handler->context.region;
}
static void ED_undo_push_op(bContext *, wmOperator *) {}
static void ED_undo_grouped_push_op(bContext *, wmOperator *) {}
namespace ui {
static void popup_menu_reports(bContext *, ReportList *) {}
}
static void WM_reports_from_reports_move(wmWindowManager *, ReportList *) {}
static void wm_operator_reports(bContext *, wmOperator *, int, bool) {}
static void WM_operator_last_properties_store(wmOperator *) {}
static void wm_operator_free_for_fileselect(wmOperator *) { frees++; }
static void wm_event_free_handler(wmEventHandler *handler) { delete reinterpret_cast<wmEventHandler_Op *>(handler); }

struct wmGenericCallback {
  void (*exec)(bContext *, void *);
  void *user_data;
};
static void WM_generic_callback_free(wmGenericCallback *callback) { delete callback; }
namespace wm {
enum class OpCallContext { InvokeDefault };
}
static int quick_saves = 0;
static void WM_operator_name_call(bContext *, const char *, wm::OpCallContext, void *, void *) { quick_saves++; }

/* The folders, and the native sheet. */
static std::string documents, granted;
const char *BKE_appdir_folder_default() { return documents.c_str(); }
static std::vector<IOSGrantedFolder> more_granted;
static bool granted_writable = true;
/* Whether the file screen was told to show the operator's settings. */
static const wmOperator *settings_asked = nullptr;
void ED_file_screen_settings_next_ios(const wmOperator *op)
{
  settings_asked = op;
}
void ED_file_place_set_writable_ios(const char *dir)
{
  if (dir == granted) {
    granted_writable = true;
  }
}
std::vector<IOSGrantedFolder> ED_fsmenu_ios_granted_folders()
{
  std::vector<IOSGrantedFolder> folders = {{granted, "3D characters", granted_writable}};
  folders.insert(folders.end(), more_granted.begin(), more_granted.end());
  return folders;
}
/* `/var` is a link to `/private/var`: the same folder is written both ways. */
static std::string short_spelling(const std::string &path)
{
  CHECK(path.compare(0, 13, "/private/var/") == 0);
  return path.substr(8);
}
bool ED_file_places_restored_ios() { return true; }
static std::vector<std::string> recent_folders;
void ED_file_recent_folder_add_ios(const char *dir) { recent_folders.push_back(dir); }

}  // namespace blender

static bool sheet_is_open = false;
static int sheets_opened = 0;
static GHOST_IOSSaveSheetState shown;
static GHOST_IOSSaveResult tapped;
static std::map<bool, std::string> remembered;
bool GHOST_IOSSaveSheet_open(void *, const GHOST_IOSSaveSheetState &state)
{
  shown = state;
  sheet_is_open = true;
  sheets_opened++;
  return true;
}
GHOST_IOSSaveResult GHOST_IOSSaveSheet_update(void *, const std::vector<GHOST_IOSSaveFolder> &)
{
  CHECK(sheet_is_open);
  GHOST_IOSSaveResult result = tapped;
  tapped = {};
  return result;
}
void GHOST_IOSSaveSheet_setName(void *, const std::string &name, const std::string &extension)
{
  shown.name = name;
  shown.extension = extension;
}
void GHOST_IOSSaveSheet_close(void *) { sheet_is_open = false; }
std::string GHOST_IOSSaveSheet_lastFolder(bool is_blend) { return remembered[is_blend]; }
void GHOST_IOSSaveSheet_rememberFolder(bool is_blend, const std::string &folder) { remembered[is_blend] = folder; }

/* @PLACES */
/* @SHEET */
/* @EVENTS */

using namespace blender;

/** An operator that writes its file, as `WM_OT_save_mainfile` and the exporters do. */
static int write_file(bContext *, wmOperator *op)
{
  op->ran++;
  std::ofstream file(RNA_string_get(op->ptr, "filepath"));
  file << "written";
  return file.good() ? OPERATOR_FINISHED : OPERATOR_CANCELLED;
}
static void note_cancel(bContext *, wmOperator *op) { op->cancelled++; }
static bool ensure_stl(bContext *, wmOperator *op)
{
  std::string &path = op->props["filepath"].s;
  if (path.size() < 4 || path.substr(path.size() - 4) != ".stl") {
    path += ".stl";
    return true;
  }
  return false;
}
/* As saving an image, the format decides the extension. */
static std::string format = ".png";
static bool image_format(bContext *, wmOperator *op)
{
  std::string &path = op->props["filepath"].s;
  path = path.substr(0, path.rfind('.')) + format;
  return true;
}

static wmOperatorType save_type = {"WM_OT_save_mainfile", "Save Blender File", 0, nullptr, write_file, note_cancel};
static wmOperatorType stl_type = {"WM_OT_stl_export", "Export STL", 0, ensure_stl, write_file, note_cancel};
static wmOperatorType image_type = {"IMAGE_OT_save_as", "Save As Image", 0, image_format, write_file, note_cancel};

static wmOperator *new_operator(wmOperatorType &type, const std::string &filepath)
{
  wmOperator *op = new wmOperator();
  op->type = &type;
  op->pointer.props = &op->props;
  op->ptr = &op->pointer;
  op->reports = &op->report_list;
  op->props["check_existing"] = {PROP_BOOLEAN, true};
  op->props["filepath"] = {PROP_STRING, false, filepath};
  if (&type == &save_type) {
    op->props["compress"] = {PROP_BOOLEAN, true};
  }
  return op;
}

static bScreen screen;
static wmEvent eventstate;
static WindowRuntime runtime;
static wmWindow window;
static WmRuntime wm_runtime;
static wmWindowManager manager;
static bContext C;
static ScrArea view = {SPACE_VIEW3D};

/** As `WM_event_add_fileselect()`: an older file screen of the window is cancelled first. */
static void event(wmEventHandler_Op *handler, int value)
{
  wm_handler_fileselect_do(&C, &runtime.modalhandlers, handler, value);
}
static wmEventHandler_Op *add_fileselect(wmOperator *op)
{
  for (wmEventHandler &old : runtime.modalhandlers.items_mutable()) {
    event(reinterpret_cast<wmEventHandler_Op *>(&old), EVT_FILESELECT_EXTERNAL_CANCEL);
  }
  wmEventHandler_Op *handler = new wmEventHandler_Op();
  handler->op = op;
  handler->context.win = &window;
  handler->context.area = &view;
  runtime.modalhandlers.add(&handler->head);
  if (op->type->check) {
    op->type->check(&C, op);
  }
  event(handler, EVT_FILESELECT_FULL_OPEN);
  return handler;
}
/** One pass of the main loop, then the events that it sent. */
static void loop()
{
  wm_save_sheet_update_ios(&C);
  std::vector<std::pair<int, wmOperator *>> sent;
  sent.swap(events);
  for (auto &[value, op] : sent) {
    for (wmEventHandler &handler : runtime.modalhandlers.items_mutable()) {
      wmEventHandler_Op *op_handler = reinterpret_cast<wmEventHandler_Op *>(&handler);
      if (op_handler->op == op) {
        event(op_handler, value);
      }
    }
  }
}
static void tap(GHOST_IOSSaveAction action, const std::string &name = "", const std::string &folder = "")
{
  tapped = {action, name.empty() ? shown.name : name, folder.empty() ? shown.folder : folder, false};
  loop();
}
static std::string read(const std::string &path)
{
  std::ifstream file(path);
  std::string text;
  file >> text;
  return text;
}
static int after_runs = 0;
static void after_save(bContext *, void *) { after_runs++; }

int main(int, char **argv)
{
  const std::string root = argv[1], which = argv[2];
  documents = root + "/Documents";
  granted = root + "/3D characters";
  fs::create_directories(documents);
  fs::create_directories(granted);
  runtime = {&window, {}, &eventstate};
  window = {&runtime, &screen};
  screen.areabase.add(&view);
  manager.runtime = &wm_runtime;
  manager.windows.add(&window);
  C = {&manager, &window, &view};

  if (which == "save") {
    U.flag = USER_FILECOMPRESS;
    wmOperator *op = new_operator(save_type, "untitled.blend");
    op->props["compress"].set = false;
    add_fileselect(op);
    CHECK(sheet_is_open && file_screens == 0);
    CHECK(shown.title == "Save" && shown.name == "untitled" && shown.extension == ".blend");
    CHECK(shown.folder == documents && shown.has_smaller && shown.smaller);
    CHECK(shown.folders.size() == 2 && shown.folders[0].name == "Blender folder" &&
          shown.folders[1].name == "3D characters");
    loop();
    CHECK(op->ran == 0);
    tap(GHOST_IOSSaveAction::Save, "Round character", granted);
    CHECK(!sheet_is_open && op->ran == 1 && frees == 1 && runtime.modalhandlers.is_empty());
    CHECK(read(granted + "/Round character.blend") == "written");
    CHECK(remembered[true] == granted && recent_folders == std::vector<std::string>{granted});
    CHECK(areas_restored == 0 && params_read == 0);
    /* An export goes where the last export went, a .blend file stays where it is. */
    remembered[false] = granted;
    wmOperator *stl = new_operator(stl_type, "Untitled.stl");
    add_fileselect(stl);
    CHECK(shown.title == "Export STL" && shown.folder == granted && !shown.has_smaller);
    tap(GHOST_IOSSaveAction::Save);
    CHECK(read(granted + "/Untitled.stl") == "written");
    add_fileselect(new_operator(save_type, documents + "/here.blend"));
    CHECK(shown.folder == documents);
  }
  if (which == "cancel") {
    wmOperator *op = new_operator(stl_type, "Untitled.stl");
    add_fileselect(op);
    tap(GHOST_IOSSaveAction::Cancel);
    CHECK(!sheet_is_open && op->cancelled == 1 && op->ran == 0 && frees == 1);
    CHECK(runtime.modalhandlers.is_empty() && !fs::exists(documents + "/Untitled.stl"));
  }
  if (which == "maximized") {
    view.full = true;
    for (const bool save : {true, false}) {
      wmOperator *op = new_operator(stl_type, "Untitled.stl");
      add_fileselect(op);
      tap(save ? GHOST_IOSSaveAction::Save : GHOST_IOSSaveAction::Cancel);
      CHECK(areas_restored == 0 && params_read == 0 && view.full);
      CHECK(op->ran == (save ? 1 : 0));
    }
  }
  if (which == "second") {
    wmOperator *first = new_operator(stl_type, "first.stl");
    add_fileselect(first);
    wmOperator *second = new_operator(save_type, "second.blend");
    add_fileselect(second);
    CHECK(sheet_is_open && shown.name == "second" && sheets_opened == 2);
    CHECK(runtime.modalhandlers.items.size() == 1);
    tap(GHOST_IOSSaveAction::Save);
    CHECK(first->ran == 0 && second->ran == 1 && runtime.modalhandlers.is_empty() && !sheet_is_open);
  }
  if (which == "opened") {
    wmOperator *op = new_operator(save_type, "a.blend");
    /* As in the app: asked for before the file screen's event is handled. */
    wm_save_sheet_wait_for_save_ios(new wmGenericCallback{after_save, nullptr});
    wmEventHandler_Op *handler = add_fileselect(op);
    /* Reading a file frees the handlers and the operator, no event follows. */
    BLI_remlink(&runtime.modalhandlers, &handler->head);
    delete handler;
    delete op;
    tapped = {GHOST_IOSSaveAction::Save, "a", documents, false};
    loop();
    CHECK(!sheet_is_open && events.empty());
    loop();
    add_fileselect(new_operator(stl_type, "b.stl"));
    tap(GHOST_IOSSaveAction::Save);
    loop();
    CHECK(after_runs == 0);
  }
  if (which == "more") {
    wmOperator *op = new_operator(stl_type, "Untitled.stl");
    op->props["hide_props_region"] = {PROP_BOOLEAN, true};
    add_fileselect(op);
    tap(GHOST_IOSSaveAction::More, "part", granted);
    CHECK(!sheet_is_open && file_screens == 1 && op->ran == 0 && !op->props["hide_props_region"].b);
    CHECK(settings_asked == op);
    CHECK(op->props["filepath"].s == granted + "/part.stl" && !wm_save_sheet_owns_ios(op));
  }
  if (which == "extension") {
    std::ofstream(documents + "/picture.jpg") << "old";
    wmOperator *op = new_operator(image_type, documents + "/picture.png");
    add_fileselect(op);
    CHECK(shown.extension == ".png");
    format = ".jpg";
    tap(GHOST_IOSSaveAction::Save);
    CHECK(sheet_is_open && op->ran == 0 && read(documents + "/picture.jpg") == "old");
    /* The sheet has the new extension, so it shows Replace for the file that is there. */
    CHECK(shown.name == "picture" && shown.extension == ".jpg");
    tap(GHOST_IOSSaveAction::Save);
    CHECK(!sheet_is_open && op->ran == 1 && read(documents + "/picture.jpg") == "written");
    CHECK(!fs::exists(documents + "/picture.png"));
  }
  if (which == "spelling") {
    /* A file opened from the Files app is `/private/var/...`, Documents `/var/...`. */
    const std::string here = documents;
    documents = short_spelling(here);
    add_fileselect(new_operator(save_type, here + "/a.blend"));
    CHECK(shown.folders.size() == 2);
    /* Granting Documents itself adds no second row. */
    more_granted = {{here, "Documents", true}};
    add_fileselect(new_operator(save_type, here + "/a.blend"));
    CHECK(shown.folders.size() == 2 && shown.folders[0].name == "Blender folder");
    /* The ID of a container is never shown. */
    const std::string temporary = root + "/Containers/Data/Application/ECDD887B-1234-4321-ABCD-0123456789AB/tmp";
    fs::create_directories(temporary);
    add_fileselect(new_operator(save_type, temporary + "/a.blend"));
    CHECK(shown.folders.size() == 3 && shown.folders[1].name == "tmp");
    CHECK(shown.folders[1].detail.find("ECDD887B") == std::string::npos);
  }
  if (which == "writable") {
    /* The drive was away when the folder was claimed, the open sheet finds it writable. */
    granted_writable = false;
    CHECK(!wm_save_place_ok_ios((granted + "/a.blend").c_str()));
    add_fileselect(new_operator(save_type, granted + "/a.blend"));
    CHECK(shown.folder == documents);
    tapped = {};
    tapped.writable_again = {granted};
    loop();
    CHECK(sheet_is_open);
    /* The next quick save writes there without the sheet, and the next sheet starts there. */
    CHECK(wm_save_place_ok_ios((granted + "/a.blend").c_str()));
    add_fileselect(new_operator(save_type, granted + "/a.blend"));
    CHECK(shown.folder == granted);
  }
  if (which == "waiting") {
    for (const bool save : {false, true}) {
      wm_save_sheet_wait_for_save_ios(new wmGenericCallback{after_save, nullptr});
      add_fileselect(new_operator(save_type, "c.blend"));
      tap(save ? GHOST_IOSSaveAction::Save : GHOST_IOSSaveAction::Cancel);
      CHECK(after_runs == 0);
      loop();
      CHECK(after_runs == (save ? 1 : 0));
    }
    /* It also goes on after the file screen of "More options". */
    wm_save_sheet_wait_for_save_ios(new wmGenericCallback{after_save, nullptr});
    wmOperator *op = new_operator(save_type, "d.blend");
    wmEventHandler_Op *handler = add_fileselect(op);
    tap(GHOST_IOSSaveAction::More);
    C.area = &view;
    event(handler, EVT_FILESELECT_EXEC);
    loop();
    CHECK(after_runs == 2);
  }
  if (which == "several") {
    for (const char *property : {"use_batch", "files", "batch_mode", "check_existing", "filepath"}) {
      wmOperator *op = new_operator(stl_type, "many.stl");
      if (STREQ(property, "check_existing")) {
        op->props[property].b = false;
      }
      else if (STREQ(property, "filepath")) {
        op->props.erase(property);
        op->props["directory"] = {PROP_STRING, false, documents};
        op->type = &save_type;
      }
      else if (STREQ(property, "batch_mode")) {
        op->props[property] = {PROP_ENUM, false, "COLLECTION"};
      }
      else {
        op->props[property] = {PROP_BOOLEAN, true};
      }
      const int before = file_screens;
      add_fileselect(op);
      CHECK(!sheet_is_open && sheets_opened == 0 && file_screens == before + 1);
    }
    /* A button that only picks an output path saves nothing. */
    for (const char *idname : {"BUTTONS_OT_file_browse", "BUTTONS_OT_directory_browse"}) {
      wmOperatorType browse = {idname, "Select File", 0, nullptr, write_file, note_cancel};
      const int before = file_screens;
      add_fileselect(new_operator(browse, documents + "/renders/"));
      CHECK(!sheet_is_open && sheets_opened == 0 && file_screens == before + 1);
      runtime.modalhandlers.items.clear();
    }
  }
  if (which == "errors") {
    const std::string locked = root + "/locked";
    fs::create_directories(locked);
    chmod(locked.c_str(), 0555);
    CHECK(wm_save_place_ok_ios((documents + "/a.blend").c_str()));
    CHECK(!wm_save_place_ok_ios((locked + "/a.blend").c_str()));
    /* The technical text, with the container's path, is replaced by one plain line. */
    wmOperator *op = new_operator(stl_type, locked + "/Untitled.stl");
    BKE_report(op->reports, RPT_ERROR, ("STL Export: Cannot open file '" + locked + "/Untitled.stl'").c_str());
    BKE_report(op->reports, RPT_WARNING, "3 faces were skipped");
    wm_save_reports_ios(op);
    CHECK(op->reports->list.items.size() == 2);
    CHECK(STREQ(op->reports->list.items[0]->message, "3 faces were skipped"));
    CHECK(STREQ(op->reports->list.items[1]->message, "Can't save here. Choose another folder."));
    /* An error about something else, in a folder that can be written, stays. */
    wmOperator *fine = new_operator(stl_type, documents + "/b.stl");
    BKE_report(fine->reports, RPT_ERROR, "Nothing to export");
    wm_save_reports_ios(fine);
    CHECK(STREQ(fine->reports->list.items[0]->message, "Nothing to export"));
    chmod(locked.c_str(), 0755);
  }
  return 0;
}
