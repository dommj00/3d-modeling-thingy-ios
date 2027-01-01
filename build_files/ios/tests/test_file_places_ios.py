#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Saving only where iPadOS allows it. The up arrow, the start folder of a file screen, the remembered
paths and the report pop-up are cut out of Blender and run against a made up app container, whose root
is locked as on the iPad."""
import os
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

from test_keys_names_and_selection_ios import PRELUDE, between

REPOSITORY = Path(__file__).resolve().parents[3]
EDITORS = REPOSITORY / 'source' / 'blender' / 'editors'
SHIM = EDITORS / 'space_file' / 'file_places_ios.cc'
FILE_OPS = EDITORS / 'space_file' / 'file_ops.cc'
FILESEL = EDITORS / 'space_file' / 'filesel.cc'
FSMENU = EDITORS / 'space_file' / 'fsmenu.cc'
HISTORY = REPOSITORY / 'source' / 'blender' / 'windowmanager' / 'intern' / 'wm_files.cc'
POPUP = EDITORS / 'interface' / 'regions' / 'interface_region_menu_popup.cc'

PROGRAM = PRELUDE + r'''
#include <cstdlib>
#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>
namespace fs = std::filesystem;
#include "ED_file_places_ios.hh"
#define FILE_MAX 1024
#define FILE_MAXDIR 768
#define FILE_MAXFILE 256
#define FILE_MAXFILE_STR 256
#define STRNCPY(dst, src) snprintf(dst, sizeof(dst), "%s", std::string(src).c_str())
#define STRPREFIX(a, b) (strncmp(a, b, strlen(b)) == 0)

static std::string documents, locked, old_documents, granted;
namespace blender {
std::vector<IOSGrantedFolder> ED_fsmenu_ios_granted_folders()
{
  return {{granted, "3D characters", true}};
}
const char *BKE_appdir_folder_default() { return documents.c_str(); }
}
''' 

SHIM_PART = lambda: ('#include "%s"\n' % SHIM) if SHIM.exists() else ''

STUBS = r'''
namespace blender {
static const char *blendfile = "";
static const char *BKE_main_blendfile_path_from_global() { return blendfile; }
static void BLI_path_split_dir_part(const char *path, char *dir, size_t size)
{
  snprintf(dir, size, "%s/", fs::path(path).parent_path().c_str());
}
static bool BLI_path_parent_dir(char *path)
{
  std::string s = path;
  while (s.size() > 1 && s.back() == '/') s.pop_back();
  if (s == "/") return false;
  s = fs::path(s).parent_path().string() + "/";
  snprintf(path, FILE_MAX, "%s", s.c_str());
  return true;
}
static void BLI_path_abs(char *, const char *) {}
static void BLI_path_normalize_dir(char *, size_t) {}
enum eFileSelectType { FILE_UNIX = 0, FILE_SPECIAL = 9 };
enum { FILE_CHECK_EXISTING = 1 << 13 };
struct FileLayout { bool dirty; };
struct FileSelectParams { int active_file = 0; char dir[FILE_MAX] = ""; int type = FILE_UNIX, flag = 0,
                          recursion_level = 0; };
struct wmOperator {};
struct SpaceFile { wmOperator *op = nullptr; FileSelectParams params; FileLayout *layout = nullptr;
                   void *folders_prev = nullptr; void *files = nullptr; };
static std::string pushed;
static void folder_history_list_ensure_for_active_browse_mode(SpaceFile *) {}
static void folderlist_pushdir(void *, const char *dir) { pushed = dir; }
struct Main {};
struct bContext { SpaceFile *sfile; };
typedef int wmOperatorStatus;
enum { OPERATOR_CANCELLED = 2, OPERATOR_FINISHED = 4 };
static Main *CTX_data_main(bContext *) { static Main main; return &main; }
static SpaceFile *CTX_wm_space_file(bContext *C) { return C->sfile; }
static FileSelectParams *ED_fileselect_get_active_params(SpaceFile *sfile) { return &sfile->params; }
static const char *BKE_main_blendfile_path(Main *) { return blendfile; }
static int changes = 0;
static void ED_file_change_dir(bContext *) { changes++; }
static void filelist_setrecursion(void *, int) {}
#define NC_SPACE 0
#define ND_SPACE_FILE_LIST 0
static void WM_event_add_notifier(bContext *, int, void *) {}
/* Recent files. */
#define BLENDER_HISTORY_FILE "recent-files.txt"
struct LinkNode { LinkNode *next; void *link; };
struct RecentFile { RecentFile *next, *prev; char *filepath; };
static std::vector<std::string> recent, history_lines;
static std::vector<RecentFile *> recent_entries;
struct { std::vector<RecentFile *> &recent_files = recent_entries; } G;
struct { int recent_files = 20; } U;
static const char *cfg = "/cfg";
static std::optional<std::string> BKE_appdir_folder_id(int, const char *) { return std::string(cfg); }
#define BLENDER_USER_CONFIG 0
static void BLI_path_join(char *out, size_t size, const char *a, const char *b) { snprintf(out, size, "%s/%s", a, b); }
static LinkNode *BLI_file_read_as_lines(const char *)
{
  LinkNode *first = nullptr, **at = &first;
  for (std::string &line : history_lines) { *at = new LinkNode{nullptr, line.data()}; at = &(*at)->next; }
  return first;
}
static void BLI_file_free_lines(LinkNode *) {}
static void wm_history_files_free() { recent_entries.clear(); }
static void BLI_addtail(std::vector<RecentFile *> *list, RecentFile *item) { list->push_back(item); }
static char *BLI_strdup(const char *s) { return strdup(s); }
template<typename T> static T *MEM_new_uninitialized(const char *) { return new T(); }
/* Bookmarks. */
enum FSMenuCategory { FS_CATEGORY_BOOKMARKS, FS_CATEGORY_RECENT };
enum { ICON_FILE_FOLDER, FS_INSERT_SAVE };
struct FSMenu { std::vector<std::string> paths; };
static FILE *BLI_fopen(const char *path, const char *mode) { return fopen(path, mode); }
static void fsmenu_insert_entry(FSMenu *menu, FSMenuCategory, const char *path, const char *, int, int)
{
  menu->paths.push_back(path);
}
}
'''

POPUP_STUBS = r'''
namespace blender {
namespace ui {
#define UI_MAX_DRAW_STR 1024
#define SNPRINTF_UTF8(dst, ...) snprintf(dst, sizeof(dst), __VA_ARGS__)
#define RPT_(s) s
#define ICON_NONE 0
struct Report { int type; const char *typestr, *message; };
struct ReportList { std::vector<Report> list; int printlevel = 0; };
struct Layout { std::vector<std::string> labels; void label(const char *text, int) { labels.push_back(text); }
                void separator() {} };
struct PopupMenu {};
static Layout shown;
static std::string title_shown;
static void *CTX_wm_window(bContext *) { static int win; return &win; }
static void BKE_reports_lock(ReportList *) {}
static void BKE_reports_unlock(ReportList *) {}
static int icon_from_report_type(int) { return 1; }
static PopupMenu *popup_menu_begin_ex(bContext *, const char *title, const char *, int)
{
  static PopupMenu menu; title_shown = title; return &menu;
}
static Layout *popup_menu_layout(PopupMenu *) { return &shown; }
static void popup_menu_end(bContext *, PopupMenu *) {}
static void BLI_strncpy_utf8(char *d, const char *s, size_t n) { snprintf(d, n, "%s", s); }
/* What the iPad's font does with 40 letters of room. */
static std::string report_wrap_ios(bContext *, const char *message)
{
  std::string out, text = message;
  int column = 0;
  for (char c : text) {
    if (column == 40 && c != '\n') { out += '\n'; column = 0; }
    out += c;
    column = c == '\n' ? 0 : column + 1;
  }
  return out;
}
static void report_popup_shown_ios(const char *) {}
}
}
'''

MAIN = r'''
using namespace blender;

static std::string slash(std::string s) { return s + "/"; }

static std::string up(const std::string &from)
{
  SpaceFile sfile;
  STRNCPY(sfile.params.dir, slash(from));
  bContext C = {&sfile};
  file_parent_exec(&C, nullptr);
  return sfile.params.dir;
}

#undef CHECK
#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static std::string start(const std::string &dir, const bool saving)
{
  SpaceFile sfile;
  wmOperator op;
  sfile.op = &op;
  /* Blender's exporters and Python's `ExportHelper` both set this when they save. */
  sfile.params.flag = saving ? FILE_CHECK_EXISTING : 0;
  if (!dir.empty()) {
    STRNCPY(sfile.params.dir, slash(dir));
  }
  fileselect_initialize_params_common(&sfile, &sfile.params);
  CHECK(pushed == sfile.params.dir);
  return sfile.params.dir;
}
#define CHECK_DIR(what, expected) \
  do { const std::string got = what; if (got != expected) { \
    printf("FAIL line %d: %s\n  got      %s\n  expected %s\n", __LINE__, #what, got.c_str(), \
           std::string(expected).c_str()); exit(1); } } while (0)

int main(int argc, char **argv)
{
  const std::string root = argv[1], which = argv[2];
  locked = root + "/Containers/Data/Application/NEW-ID";
  documents = locked + "/Documents";
  old_documents = root + "/Containers/Data/Application/OLD-ID/Documents";
  granted = root + "/provider/3D characters";
  fs::create_directories(documents + "/models");
  fs::create_directories(granted + "/sub");
  std::ofstream(documents + "/models/cat.blend") << "x";
  chmod(locked.c_str(), 0555);

  if (which == "up") {
    CHECK_DIR(up(documents), slash(documents));
    CHECK_DIR(up(documents + "/models"), slash(documents));
    CHECK_DIR(up(granted), slash(granted));
    CHECK_DIR(up(granted + "/sub"), slash(granted));
  }
  if (which == "start") {
    /* The container, where the failed export went, and a folder that is gone. */
    CHECK_DIR(start(locked, true), slash(documents));
    CHECK_DIR(start(root + "/nowhere", true), slash(documents));
    /* Nothing is changed where it can be saved, or when nothing is saved. */
    CHECK_DIR(start(documents + "/models", true), slash(documents + "/models"));
    CHECK_DIR(start(granted + "/sub", true), slash(granted + "/sub"));
    CHECK_DIR(start(locked, false), slash(locked));
    /* A first export, of a file that was never saved, has no folder. */
    CHECK_DIR(start("", true), documents);
  }
  if (which == "stale") {
    CHECK_DIR(start(old_documents + "/models", true), slash(documents + "/models"));
    CHECK_DIR(start(old_documents + "/models", false), slash(documents + "/models"));
    history_lines = {old_documents + "/models/cat.blend", granted + "/dog.blend",
                     root + "/Containers/Data/Application/OTHER-ID/Documents/not-ours.blend"};
    wm_history_file_read();
    CHECK(recent_entries.size() == 3);
    CHECK_DIR(std::string(recent_entries[0]->filepath), documents + "/models/cat.blend");
    CHECK_DIR(std::string(recent_entries[1]->filepath), history_lines[1]);
    CHECK_DIR(std::string(recent_entries[2]->filepath), history_lines[2]);
    const std::string bookmarks = root + "/bookmarks.txt";
    std::ofstream(bookmarks) << "[Bookmarks]\n" << old_documents << "/models/\n[Recent]\n"
                             << old_documents << "\n";
    FSMenu menu;
    fsmenu_read_bookmarks(&menu, bookmarks.c_str());
    CHECK(menu.paths.size() == 2);
    CHECK_DIR(menu.paths[0], documents + "/models/");
    CHECK_DIR(menu.paths[1], documents);
  }
  if (which == "popup") {
    using namespace blender::ui;
    ReportList reports;
    reports.list.push_back({1, "Error", "STL Export: Cannot open file '/var/mobile/Containers/Data/"
                                       "Application/ECDD887B-1111-2222-3333-444455556666/Untitled.stl'"});
    blender::bContext C = {};
    popup_menu_reports(&C, &reports);
    CHECK(shown.labels.size() > 1);
    for (const std::string &label : shown.labels) {
      CHECK(label.size() <= 41);
    }
  }
  if (which == "once") {
    /* Asked on every pass of the main loop, tried only once for a folder. */
    const std::string folder = documents + "/models";
    CHECK(ED_file_place_writable_once_ios(folder.c_str()));
    chmod(folder.c_str(), 0555);
    CHECK(ED_file_place_writable_once_ios(folder.c_str()));
    /* Another folder is tried, and this one again after that. */
    CHECK(ED_file_place_writable_once_ios(documents.c_str()));
    CHECK(!ED_file_place_writable_once_ios(folder.c_str()));
    chmod(folder.c_str(), 0755);
    CHECK(!ED_file_place_writable_once_ios(folder.c_str()));
    /* After an action it is tried again. */
    ED_file_place_writable_again_ios();
    CHECK(ED_file_place_writable_once_ios(folder.c_str()));
  }
  if (which == "claim") {
    /* The folder picked with "Add a folder" is gone to once it is listed. */
    CHECK(ED_file_place_claim_ios((root + "/provider/other").c_str()) == IOSClaim::Waiting);
    CHECK(ED_file_place_claim_ios((granted + "/").c_str()) == IOSClaim::Ready);
    chmod(granted.c_str(), 0000);
    CHECK(ED_file_place_claim_ios(granted.c_str()) == IOSClaim::Unreadable);
    chmod(granted.c_str(), 0755);
  }
  if (which == "open") {
    /* Whether there is something for "Open" to open. */
    const std::string models = documents + "/models/";
    CHECK(!ED_file_place_has_file_ios(models.c_str(), ""));
    CHECK(!ED_file_place_has_file_ios(models.c_str(), "gone.blend"));
    CHECK(!ED_file_place_has_file_ios((documents + "/").c_str(), "models"));
    CHECK(ED_file_place_has_file_ios(models.c_str(), "cat.blend"));
    /* Inside a .blend file, for Append, the name is not a file on its own. */
    CHECK(ED_file_place_has_file_ios((models + "cat.blend/Object/").c_str(), "Cube"));
    CHECK(!ED_file_place_has_file_ios((models + "cat.blend/Object/").c_str(), ""));
  }
  chmod(locked.c_str(), 0755);
  return 0;
}
'''


def source():
    header = '#include "BLI_build_config.hh"\n#include <optional>\n#include <fstream>\n'
    return (header + PROGRAM + SHIM_PART() + STUBS +
            'namespace blender {\n'
            + between(FILE_OPS, 'static wmOperatorStatus file_parent_exec(', 'void FILE_OT_parent(')
            + between(FILESEL, 'static void fileselect_initialize_params_common(',
                      'static void fileselect_ensure_updated_asset_params(')
            + between(HISTORY, 'void wm_history_file_read()', 'static RecentFile *wm_history_file_new(')
            + between(FSMENU, 'void fsmenu_read_bookmarks(', 'static void fsmenu_free_category(')
            + '}\n' + POPUP_STUBS + 'namespace blender::ui {\n'
            + between(POPUP, 'void popup_menu_reports(', 'static void popup_menu_create_from_menutype(')
            + '}\n' + MAIN)


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Apple toolchain')
class FilePlacesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-places-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name).resolve()
        (root / 'main.cc').write_text(source(), encoding='utf-8')
        (root / 'BLI_build_config.hh').write_text('#pragma once\n#define OS_IOS 1\n', encoding='utf-8')
        cls.program = root / 'main'
        build = subprocess.run(['xcrun', 'clang++', '-std=c++20', '-w', '-g', '-fsanitize=address,undefined',
                                '-fno-sanitize-recover=all', '-I', str(root), '-I', str(EDITORS / 'include'),
                                '-I', str(EDITORS.parents[2] / 'intern' / 'ghost'),
                                str(root / 'main.cc'), '-o', str(cls.program)],
                               capture_output=True, text=True, timeout=300)
        if build.returncode:
            raise RuntimeError(build.stderr[-6000:])
        cls.root = root

    def run_case(self, case):
        folder = self.root / case
        folder.mkdir()
        try:
            result = subprocess.run([str(self.program), str(folder), case], capture_output=True, text=True,
                                    timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr[-3000:])
        finally:
            for path in folder.glob('Containers/Data/Application/*'):
                os.chmod(path, 0o755)

    def test_the_up_arrow_stops_at_documents_and_at_a_granted_folder(self):
        self.run_case('up')

    def test_saving_starts_in_a_folder_that_can_be_written(self):
        self.run_case('start')

    def test_paths_from_before_an_update_point_to_todays_documents(self):
        self.run_case('stale')

    def test_a_folder_is_tried_once_not_on_every_pass(self):
        self.run_case('once')

    def test_a_picked_folder_is_known_once_claimed(self):
        self.run_case('claim')

    def test_open_needs_a_file(self):
        self.run_case('open')

    def test_a_long_report_wraps(self):
        self.run_case('popup')


if __name__ == '__main__':
    unittest.main()
