/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup wm
 *
 * iPad: saving and exporting, see `wm_save_sheet_ios.hh` and `GHOST_IOSSaveSheet.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <cstring>
#  include <string>
#  include <utility>
#  include <vector>

#  include "CLG_log.h"

#  include "BLI_fileops.hh"
#  include "BLI_listbase.hh"
#  include "BLI_path_utils.hh"
#  include "BLI_string.hh"

#  include "BLT_translation.hh"

#  include "BKE_appdir.hh"
#  include "BKE_context.hh"
#  include "BKE_main.hh"
#  include "BKE_report.hh"
#  include "BKE_wm_runtime.hh"

#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "RNA_access.hh"

#  include "ED_file_places_ios.hh"
#  include "ED_file_screen_ios.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "GHOST_IOSPlainPath.hh"
#  include "GHOST_IOSSaveSheet.hh"

#  include "wm_event_system.hh"
#  include "wm_event_types.hh"
#  include "wm_save_sheet_ios.hh"

namespace blender {

static CLG_LogRef LOG = {"wm.save"};

/** One save at a time is waited for: a file screen or sheet replaces an older one. */
struct SaveSheet {
  wmOperator *op = nullptr;
  wmWindow *win = nullptr;
  /** The sheet stands in for the file screen. */
  bool by_sheet = false;
  /** "More options" was tapped, the file screen of this operator comes next. */
  bool more = false;
  std::string extension;
  /** The folder of the file, when that is neither Documents nor granted. */
  std::string other_folder;
  /** To run when the file is saved. */
  wmGenericCallback *after = nullptr;
};

static SaveSheet sheet;
/** Of an operator whose file screen is not open yet. */
static wmGenericCallback *after_next = nullptr;
/** To run on the next pass, out of the event handlers: it may read another file. */
static wmGenericCallback *after_now = nullptr;
static bool quick_save_waits = false;

static void callback_free(wmGenericCallback *&callback)
{
  if (callback) {
    WM_generic_callback_free(callback);
    callback = nullptr;
  }
}

static std::string without_slash(std::string path)
{
  while (path.size() > 1 && path.back() == '/') {
    path.pop_back();
  }
  return path;
}

static std::string parent_of(const std::string &path)
{
  const size_t slash = path.rfind('/');
  return slash == std::string::npos || slash == 0 ? std::string() : path.substr(0, slash);
}

static const char *name_of(const std::string &path)
{
  const size_t slash = path.rfind('/');
  return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}

static std::string documents_folder()
{
  const char *documents = BKE_appdir_folder_default();
  return documents ? without_slash(documents) : std::string();
}

/* -------------------------------------------------------------------- */
/** \name The Folders of "Save In"
 * \{ */

/** Whether a name is the ID that iOS gives a container, which says nothing to anyone. */
static bool is_container_id(const std::string &name)
{
  if (name.size() != 36) {
    return false;
  }
  for (size_t i = 0; i < name.size(); i++) {
    const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
    if (dash ? name[i] != '-' : !isxdigit(uchar(name[i]))) {
      return false;
    }
  }
  return true;
}

static const GHOST_IOSSaveFolder *find_folder(const std::vector<GHOST_IOSSaveFolder> &folders,
                                              const std::string &path)
{
  for (const GHOST_IOSSaveFolder &folder : folders) {
    if (GHOST_IOS_plainPath(folder.path) == GHOST_IOS_plainPath(path)) {
      return &folder;
    }
  }
  return nullptr;
}

static std::vector<GHOST_IOSSaveFolder> save_folders()
{
  std::vector<GHOST_IOSSaveFolder> folders;
  folders.push_back({documents_folder(), IFACE_("Blender folder"), IFACE_("On My iPad")});
  for (const IOSGrantedFolder &granted : ED_fsmenu_ios_granted_folders()) {
    GHOST_IOSSaveFolder folder = {without_slash(granted.path), granted.name, ""};
    /* Documents, when it was also picked in Apple's picker, has its row already. */
    if (find_folder(folders, folder.path)) {
      continue;
    }
    if (is_container_id(folder.name)) {
      folder.name = IFACE_("Folder");
    }
    if (folder.path.find("/Mobile Documents/") != std::string::npos) {
      folder.detail = "iCloud Drive";
      folder.cloud = true;
    }
    else if (folder.path.find("/Library/CloudStorage/") != std::string::npos) {
      folder.detail = IFACE_("Cloud storage");
      folder.cloud = true;
    }
    else if (folder.path.find("/Containers/") != std::string::npos) {
      folder.detail = IFACE_("On My iPad");
    }
    else {
      folder.detail = IFACE_("Files");
    }
    folder.writable = granted.writable;
    folders.push_back(folder);
  }
  /* A folder inside one of these, where the file is. */
  if (!sheet.other_folder.empty() && !find_folder(folders, sheet.other_folder)) {
    const std::string path = GHOST_IOS_plainPath(sheet.other_folder);
    const std::string parent = name_of(parent_of(path));
    GHOST_IOSSaveFolder other = {sheet.other_folder, name_of(sheet.other_folder), ""};
    other.detail = is_container_id(parent) ? std::string(IFACE_("On My iPad")) : parent;
    for (const GHOST_IOSSaveFolder &folder : folders) {
      const std::string above = GHOST_IOS_plainPath(folder.path) + "/";
      if (path.compare(0, above.size(), above) == 0) {
        other.detail = folder.name;
        other.cloud = folder.cloud;
      }
    }
    if (is_container_id(other.name)) {
      other.name = IFACE_("Folder");
    }
    folders.insert(folders.begin() + 1, other);
  }
  return folders;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Opening
 * \{ */

static bool bool_property(wmOperator *op, const char *name)
{
  PropertyRNA *prop = RNA_struct_find_property(op->ptr, name);
  return prop && RNA_property_type(prop) == PROP_BOOLEAN &&
         RNA_property_boolean_get(op->ptr, prop);
}

static bool saves_one_file(wmOperator *op)
{
  /* The browse buttons beside a path ask about existing files for output paths, they save nothing. */
  if (STREQ(op->type->idname, "BUTTONS_OT_file_browse") ||
      STREQ(op->type->idname, "BUTTONS_OT_directory_browse"))
  {
    return false;
  }
  if (!bool_property(op, "check_existing") || !RNA_struct_find_property(op->ptr, "filepath") ||
      RNA_struct_find_property(op->ptr, "files") || bool_property(op, "use_batch"))
  {
    return false;
  }
  /* Python exporters that can write a file for every object, collection and the like. */
  PropertyRNA *batch = RNA_struct_find_property(op->ptr, "batch_mode");
  if (batch && RNA_property_type(batch) == PROP_ENUM) {
    const char *identifier = nullptr;
    RNA_property_enum_identifier(
        nullptr, op->ptr, batch, RNA_property_enum_get(op->ptr, batch), &identifier);
    if (identifier && !STREQ(identifier, "OFF")) {
      return false;
    }
  }
  return true;
}

/** The extension of the files an operator writes, with its point. */
static std::string extension_of(wmOperator *op, const std::string &file)
{
  const char *extension = BLI_path_extension(file.c_str());
  if (extension) {
    return extension;
  }
  if (bool_property(op, "filter_blender")) {
    return ".blend";
  }
  if (RNA_struct_find_property(op->ptr, "filter_glob")) {
    const std::string glob = RNA_string_get(op->ptr, "filter_glob");
    if (glob.size() > 2 && glob.compare(0, 2, "*.") == 0) {
      return glob.substr(1, glob.find(';') == std::string::npos ? std::string::npos :
                                                                  glob.find(';') - 1);
    }
  }
  return "";
}

/** The path the operator proposes, absolute. Empty when it has none. */
static std::string proposed_path(bContext *C, wmOperator *op)
{
  if (!RNA_struct_property_is_set_ex(op->ptr, "filepath", false)) {
    return "";
  }
  char path[FILE_MAX];
  STRNCPY(path, RNA_string_get(op->ptr, "filepath").c_str());
  if (BLI_path_is_rel(path)) {
    BLI_path_abs(path, BKE_main_blendfile_path(CTX_data_main(C)));
  }
  return path;
}

static bool sheet_open(bContext *C, wmEventHandler_Op *handler)
{
  wmOperator *op = handler->op;
  wmWindow *win = handler->context.win;
  if (win == nullptr || win->runtime->ghostwin == nullptr) {
    return false;
  }

  const std::string path = proposed_path(C, op);
  std::string file = path.empty() ? "" : name_of(path);
  std::string folder = parent_of(path);
  if (file.empty() && RNA_struct_find_property(op->ptr, "filename")) {
    file = RNA_string_get(op->ptr, "filename");
  }
  sheet.extension = extension_of(op, file);
  std::string name = file.substr(0, file.size() - (BLI_path_extension(file.c_str()) ?
                                                       strlen(BLI_path_extension(file.c_str())) :
                                                       0));
  if (name.empty()) {
    name = DATA_("Untitled");
  }

  /* A `.blend` file stays where it is, an export goes where the last one went. */
  const bool is_blend = sheet.extension == ".blend";
  const std::string last = GHOST_IOSSaveSheet_lastFolder(is_blend);
  std::string start = is_blend ? (folder.empty() ? last : folder) :
                                 (last.empty() ? folder : last);
  if (!start.empty()) {
    char remapped[FILE_MAX];
    STRNCPY(remapped, start.c_str());
    ED_file_place_remap_ios(remapped, sizeof(remapped));
    start = without_slash(remapped);
  }
  if (start.empty() || !ED_file_place_writable_ios(start.c_str())) {
    start = documents_folder();
  }
  sheet.other_folder = start;

  GHOST_IOSSaveSheetState state;
  state.title = STREQ(op->type->idname, "WM_OT_save_mainfile") ?
                    std::string(IFACE_("Save")) :
                    WM_operatortype_name(op->type, op->ptr);
  state.name = name;
  state.extension = sheet.extension;
  state.folders = save_folders();
  state.folder = start;
  PropertyRNA *compress = RNA_struct_find_property(op->ptr, "compress");
  if (compress && is_blend) {
    state.has_smaller = true;
    state.smaller = RNA_property_is_set(op->ptr, compress) ?
                        RNA_property_boolean_get(op->ptr, compress) :
                        (U.flag & USER_FILECOMPRESS) != 0;
  }
  GHOST_IOSSaveLabels &labels = state.labels;
  labels.cancel = IFACE_("Cancel");
  labels.save = IFACE_("Save");
  labels.replace = IFACE_("Replace");
  labels.name = IFACE_("Name");
  labels.save_in = IFACE_("Save in");
  labels.options = IFACE_("Options");
  labels.smaller = IFACE_("Make the file smaller");
  labels.more = IFACE_("More options");
  labels.choose = IFACE_("Choose another folder\xe2\x80\xa6");
  labels.choose_detail = IFACE_("iPad, iCloud Drive, USB drive\xe2\x80\xa6");
  labels.exists = TIP_("This folder already has a file with this name.");
  labels.unreachable = IFACE_("Not reachable");
  labels.read_only = IFACE_("Can't save here");
  return GHOST_IOSSaveSheet_open(win->runtime->ghostwin, state);
}

static void sheet_close()
{
  if (sheet.by_sheet && sheet.win && sheet.win->runtime->ghostwin) {
    GHOST_IOSSaveSheet_close(sheet.win->runtime->ghostwin);
  }
  sheet.by_sheet = false;
}

bool wm_save_sheet_take_ios(bContext *C, wmEventHandler_Op *handler)
{
  if (sheet.more && sheet.op == handler->op) {
    sheet.more = false;
    return false;
  }
  sheet_close();
  callback_free(sheet.after);
  sheet = SaveSheet();
  sheet.op = handler->op;
  sheet.win = handler->context.win;
  sheet.after = std::exchange(after_next, nullptr);
  if (!saves_one_file(handler->op) || !sheet_open(C, handler)) {
    return false;
  }
  sheet.by_sheet = true;
  return true;
}

bool wm_save_sheet_owns_ios(const wmOperator *op)
{
  return sheet.by_sheet && sheet.op == op;
}

void wm_save_sheet_done_ios(const wmOperator *op, const bool finished)
{
  if (sheet.op != op) {
    return;
  }
  sheet_close();
  if (finished) {
    callback_free(after_now);
    after_now = std::exchange(sheet.after, nullptr);
  }
  callback_free(sheet.after);
  sheet = SaveSheet();
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Saving
 * \{ */

/** Whether the operator that the sheet stands in for is still waiting. */
static wmEventHandler_Op *waiting_handler(const wmWindowManager *wm)
{
  for (wmWindow &win : wm->windows) {
    if (&win != sheet.win) {
      continue;
    }
    for (wmEventHandler &handler_base : win.runtime->modalhandlers) {
      if (handler_base.type == WM_HANDLER_TYPE_OP) {
        wmEventHandler_Op &handler = reinterpret_cast<wmEventHandler_Op &>(handler_base);
        if (handler.is_fileselect && handler.op == sheet.op) {
          return &handler;
        }
      }
    }
  }
  return nullptr;
}

static void string_property_set(bContext *C, wmOperator *op, const char *name, const char *value)
{
  PropertyRNA *prop = RNA_struct_find_property(op->ptr, name);
  if (prop == nullptr) {
    return;
  }
  char before[FILE_MAX];
  RNA_property_string_get(op->ptr, prop, before);
  RNA_property_string_set(op->ptr, prop, value);
  if (RNA_property_update_check(prop) && !STREQ(value, before)) {
    RNA_property_update(C, op->ptr, prop);
  }
}

/** Set the path of the operator, as the file screen does. */
static void operator_path_set(bContext *C, wmOperator *op, const std::string &folder,
                              const std::string &file)
{
  char dir[FILE_MAX], filepath[FILE_MAX];
  STRNCPY(dir, folder.c_str());
  BLI_path_slash_ensure(dir, sizeof(dir));
  BLI_path_join(filepath, sizeof(filepath), dir, file.c_str());
  PropertyRNA *relative = RNA_struct_find_property(op->ptr, "relative_path");
  if (relative && RNA_property_boolean_get(op->ptr, relative)) {
    BLI_path_rel(filepath, BKE_main_blendfile_path(CTX_data_main(C)));
    BLI_path_rel(dir, BKE_main_blendfile_path(CTX_data_main(C)));
  }
  string_property_set(C, op, "filename", file.c_str());
  string_property_set(C, op, "directory", dir);
  string_property_set(C, op, "filepath", filepath);
}

/** \return false if the sheet is to stay, with another name. */
static bool apply(bContext *C, wmEventHandler_Op *handler, const GHOST_IOSSaveResult &result)
{
  wmOperator *op = handler->op;
  operator_path_set(C, op, result.folder, result.name + sheet.extension);
  PropertyRNA *compress = RNA_struct_find_property(op->ptr, "compress");
  if (compress && sheet.extension == ".blend") {
    RNA_property_boolean_set(op->ptr, compress, result.smaller);
  }
  if (op->type->check) {
    op->type->check(C, op);
  }
  /* The operator may change the extension. Never write over a file that was not asked about. */
  const std::string checked = proposed_path(C, op);
  const char *file = name_of(checked);
  if (!checked.empty() && result.name + sheet.extension != file && BLI_exists(checked.c_str())) {
    const char *extension = BLI_path_extension(file);
    sheet.extension = extension ? extension : "";
    GHOST_IOSSaveSheet_setName(sheet.win->runtime->ghostwin,
                               std::string(file).substr(0, strlen(file) - sheet.extension.size()),
                               sheet.extension);
    return false;
  }
  return true;
}

static void context_set(bContext *C, const wmEventHandler_Op *handler)
{
  CTX_wm_window_set(C, handler->context.win);
  CTX_wm_area_set(C, handler->context.area);
  CTX_wm_region_set(C, handler->context.region);
}

static void sheet_update(bContext *C, wmWindowManager *wm)
{
  wmEventHandler_Op *handler = waiting_handler(wm);
  if (handler == nullptr) {
    /* Another file was opened, or the window closed. The operator is gone: don't touch it. */
    bool has_window = false;
    for (wmWindow &win : wm->windows) {
      has_window |= &win == sheet.win;
    }
    if (!has_window) {
      sheet.win = nullptr;
    }
    sheet_close();
    callback_free(sheet.after);
    sheet = SaveSheet();
    return;
  }
  if (!sheet.by_sheet) {
    return;
  }
  const GHOST_IOSSaveResult result = GHOST_IOSSaveSheet_update(sheet.win->runtime->ghostwin,
                                                               save_folders());
  for (const std::string &folder : result.writable_again) {
    ED_file_place_set_writable_ios(folder.c_str());
  }
  if (result.action == GHOST_IOSSaveAction::None) {
    return;
  }
  wmOperator *op = handler->op;
  context_set(C, handler);
  if (result.action == GHOST_IOSSaveAction::Cancel) {
    GHOST_IOSSaveSheet_close(sheet.win->runtime->ghostwin);
    WM_event_fileselect_event(wm, op, EVT_FILESELECT_CANCEL);
  }
  else if (result.action == GHOST_IOSSaveAction::More) {
    GHOST_IOSSaveSheet_close(sheet.win->runtime->ghostwin);
    if (!result.name.empty()) {
      operator_path_set(C, op, result.folder, result.name + sheet.extension);
    }
    PropertyRNA *compress = RNA_struct_find_property(op->ptr, "compress");
    if (compress && sheet.extension == ".blend") {
      RNA_property_boolean_set(op->ptr, compress, result.smaller);
    }
    /* Its settings are what was asked for. */
    PropertyRNA *hide = RNA_struct_find_property(op->ptr, "hide_props_region");
    if (hide) {
      RNA_property_boolean_set(op->ptr, hide, false);
    }
    ED_file_screen_settings_next_ios(op);
    sheet.by_sheet = false;
    sheet.more = true;
    WM_event_fileselect_event(wm, op, EVT_FILESELECT_FULL_OPEN);
  }
  else if (apply(C, handler, result)) {
    ED_file_recent_folder_add_ios(result.folder.c_str());
    GHOST_IOSSaveSheet_rememberFolder(sheet.extension == ".blend", result.folder);
    GHOST_IOSSaveSheet_close(sheet.win->runtime->ghostwin);
    WM_event_fileselect_event(wm, op, EVT_FILESELECT_EXEC);
  }
}

void wm_save_sheet_update_ios(bContext *C)
{
  wmWindowManager *wm = CTX_wm_manager(C);
  if (wm == nullptr) {
    return;
  }
  wmWindow *window_before = CTX_wm_window(C);
  ScrArea *area_before = CTX_wm_area(C);
  ARegion *region_before = CTX_wm_region(C);
  if (sheet.op) {
    sheet_update(C, wm);
    CTX_wm_window_set(C, window_before);
    CTX_wm_area_set(C, area_before);
    CTX_wm_region_set(C, region_before);
  }
  if (quick_save_waits && ED_file_places_restored_ios()) {
    quick_save_waits = false;
    CTX_wm_window_set(C, static_cast<wmWindow *>(wm->windows.first()));
    WM_operator_name_call(
        C, "WM_OT_save_mainfile", wm::OpCallContext::InvokeDefault, nullptr, nullptr);
    CTX_wm_window_set(C, window_before);
  }
  if (after_now) {
    wmGenericCallback *callback = std::exchange(after_now, nullptr);
    /* It may quit or read another file, so nothing of the old context is put back. */
    CTX_wm_window_set(C, static_cast<wmWindow *>(wm->windows.first()));
    callback->exec(C, callback->user_data);
    WM_generic_callback_free(callback);
  }
}

void wm_save_sheet_wait_for_save_ios(wmGenericCallback *callback)
{
  callback_free(after_next);
  after_next = callback;
}

bool wm_save_place_ok_ios(const char *filepath)
{
  const std::string folder = parent_of(filepath);
  return folder.empty() || ED_file_place_writable_ios(folder.c_str());
}

bool wm_save_wait_for_folders_ios(const char *filepath)
{
  const std::string folder = parent_of(filepath);
  if (folder.empty() || ED_file_places_restored_ios() || ED_file_place_probe_ios(folder.c_str())) {
    return false;
  }
  quick_save_waits = true;
  return true;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Errors
 * \{ */

/** The folder an operator writes to, or nothing for one that does not save. */
static std::string save_folder_of(wmOperator *op)
{
  if (!bool_property(op, "check_existing")) {
    return "";
  }
  if (RNA_struct_find_property(op->ptr, "filepath")) {
    const std::string folder = parent_of(RNA_string_get(op->ptr, "filepath"));
    if (!folder.empty()) {
      return folder;
    }
  }
  if (RNA_struct_find_property(op->ptr, "directory")) {
    return without_slash(RNA_string_get(op->ptr, "directory"));
  }
  return "";
}

void wm_save_reports_ios(wmOperator *op)
{
  if (op->reports == nullptr || op->reports->list.is_empty()) {
    return;
  }
  const std::string folder = save_folder_of(op);
  if (folder.empty() || folder.front() != '/') {
    return;
  }
  const bool writable = ED_file_place_writable_ios(folder.c_str());

  bool cannot_write = false;
  for (Report &report : op->reports->list.items_mutable()) {
    /* Errors about writing there, an error about the scene stays as it is. */
    if ((report.type & RPT_ERROR_ALL) &&
        (!writable || strstr(report.message, (folder + "/").c_str())))
    {
      CLOG_ERROR(&LOG, "%s", report.message);
      BLI_remlink(&op->reports->list, &report);
      MEM_delete(report.message);
      MEM_delete(&report);
      cannot_write = true;
    }
  }
  if (cannot_write) {
    BKE_report(op->reports, RPT_ERROR, RPT_("Can't save here. Choose another folder."));
  }
}

/** \} */

}  // namespace blender

#endif /* OS_IOS */
