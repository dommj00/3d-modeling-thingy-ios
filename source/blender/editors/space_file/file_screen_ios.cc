/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spfile
 *
 * iPad: the file screen, see `ED_file_screen_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>
#  include <cmath>
#  include <ctime>
#  include <string>

#  include "MEM_guardedalloc.h"

#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "BLI_fileops.hh"
#  include "BLI_listbase.hh"
#  include "BLI_path_utils.hh"
#  include "BLI_rect.hh"
#  include "BLI_string.hh"
#  include "BLI_time.hh"

#  include "BKE_appdir.hh"
#  include "BKE_context.hh"
#  include "BKE_global.hh"
#  include "BKE_report.hh"
#  include "BKE_screen.hh"

#  include "BLT_date_string.hh"
#  include "BLT_lang.hh"
#  include "BLT_translation.hh"

#  include "BLF_api.hh"

#  include "ED_file_places_ios.hh"
#  include "ED_file_screen_ios.hh"
#  include "ED_fileselect.hh"
#  include "ED_screen.hh"

#  include "UI_interface_c.hh"
#  include "UI_interface_icons.hh"
#  include "UI_resources.hh"
#  include "UI_view2d.hh"

#  include "RNA_access.hh"
#  include "RNA_prototypes.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "GHOST_IOSFileScreen.hh"
#  include "GHOST_IOSPlainPath.hh"

#  include "file_intern.hh"
#  include "filelist.hh"
#  include "fsmenu.hh"

namespace blender {

bool ED_file_screen_ios(const SpaceFile *sfile)
{
  return sfile && sfile->op && sfile->browse_mode == FILE_BROWSE_MODE_FILES;
}

bool ED_file_screen_area_ios(const ScrArea *area)
{
  return area && area->spacetype == SPACE_FILE &&
         ED_file_screen_ios(area->spacedata.first_as<SpaceFile>());
}

static float pixels(const float points)
{
  return points * GHOST_IOSFileScreen_scale();
}

/* -------------------------------------------------------------------- */
/** \name Regions
 * \{ */

static const wmOperator *settings_wanted = nullptr;
/** The button that says what it does was tapped, which may write over a file. */
static bool button_tapped = false;
/** The file window's size when last seen, and until when to keep drawing after it changed. */
static int shape_seen[2] = {0, 0};
static double shape_draw_until = 0.0;

void ED_file_screen_settings_next_ios(const wmOperator *op)
{
  settings_wanted = op;
}

bool ED_file_screen_settings_start_closed_ios(const SpaceFile *sfile)
{
  return ED_file_screen_ios(sfile) && sfile->op != settings_wanted;
}

void ED_file_screen_popup_room_ios(const wmWindow *window, float *r_low, float *r_high)
{
  const bScreen *screen = WM_window_get_active_screen(window);
  for (const ScrArea &area : screen->areabase) {
    if (ED_file_screen_area_ios(&area)) {
      *r_low = std::max(*r_low, area.totrct.ymin + pixels(GHOST_IOS_FILE_SCREEN_BOTTOM));
      *r_high = std::min(*r_high, area.totrct.ymax - pixels(GHOST_IOS_FILE_SCREEN_TOP));
    }
  }
}

/** Saving or exporting, not opening or choosing a folder. */
static bool saves_file(const SpaceFile *sfile, const FileSelectParams *params)
{
  if (params->flag & FILE_DIRSEL_ONLY) {
    return false;
  }
  if (params->flag & FILE_CHECK_EXISTING) {
    return true;
  }
  PropertyRNA *filemode = sfile->op ? RNA_struct_find_property(sfile->op->ptr, "filemode") :
                                      nullptr;
  return filemode && RNA_property_int_get(sfile->op->ptr, filemode) == FILE_SAVE;
}

bool ED_file_screen_keeps_file_ios(const SpaceFile *sfile)
{
  if (button_tapped || !ED_file_screen_ios(sfile)) {
    return false;
  }
  const FileSelectParams *params = ED_fileselect_get_active_params(sfile);
  return params && params->file[0] && saves_file(sfile, params) &&
         ED_file_place_has_file_ios(params->dir, params->file);
}

void ED_file_screen_message_top_ios(const ScrArea *area, int *r_top)
{
  if (ED_file_screen_area_ios(area)) {
    *r_top = area->totrct.ymax - int(lroundf(pixels(GHOST_IOS_FILE_SCREEN_TOP)));
  }
}

void ED_file_screen_region_size_ios(const ScrArea *area,
                                    const ARegion *region,
                                    int *r_prefsizex,
                                    int *r_prefsizey)
{
  if (!ED_file_screen_area_ios(area)) {
    return;
  }
  switch (region->regiontype) {
    case RGN_TYPE_HEADER:
      *r_prefsizey = 0;
      break;
    case RGN_TYPE_TOOLS:
      *r_prefsizex = 0;
      break;
    case RGN_TYPE_UI:
      *r_prefsizey = int(lroundf(pixels(GHOST_IOS_FILE_SCREEN_TOP)));
      break;
    case RGN_TYPE_EXECUTE:
      *r_prefsizey = int(lroundf(pixels(GHOST_IOS_FILE_SCREEN_BOTTOM)));
      break;
    case RGN_TYPE_TOOL_PROPS:
      /* As in the picture. A strip of the list stays in sight beside the panel. */
      *r_prefsizex = std::min(int(pixels(400.0f)),
                              BLI_rcti_size_x(&area->totrct) - int(pixels(44.0f)));
      break;
    default:
      break;
  }
}

bool ED_file_screen_region_overlap_ios(const ScrArea *area, const ARegion *region)
{
  return region->regiontype == RGN_TYPE_TOOL_PROPS && ED_file_screen_area_ios(area);
}

bool ED_file_screen_draw_covered_ios(const bContext *C)
{
  if (!ED_file_screen_ios(CTX_wm_space_file(C))) {
    return false;
  }
  ui::theme::frame_buffer_clear(TH_BACK);
  return true;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name The List
 * \{ */

void ED_file_screen_display_ios(const SpaceFile *sfile, FileSelectParams *params)
{
  if (ED_file_screen_ios(sfile)) {
    params->display = GHOST_IOSFileScreen_thumbnails() ? FILE_IMGDISPLAY : FILE_VERTICALDISPLAY;
  }
}

static bool shows_rows(const SpaceFile *sfile, const FileSelectParams *params)
{
  return ED_file_screen_ios(sfile) && params->display == FILE_VERTICALDISPLAY;
}

/** Text and rows grow with an interface scale above the port's usual one, they don't shrink
 * below the picture's. */
static float row_scale()
{
  return GHOST_IOSFileScreen_scale() *
         std::max(1.0f, U.ui_scale / float(BLENDER_PLATFORM_DEFAULT_UI_SCALE));
}

bool ED_file_screen_layout_ios(const SpaceFile *sfile,
                               const FileSelectParams *params,
                               const ARegion *region,
                               const int numfiles,
                               FileLayout *layout)
{
  if (!shows_rows(sfile, params)) {
    return false;
  }
  layout->prv_w = layout->prv_h = int(24.0f * row_scale());
  layout->tile_border_x = layout->tile_border_y = 0;
  layout->prv_border_x = layout->prv_border_y = 0;
  layout->list_padding_top = 0;
  layout->attribute_column_header_h = 0;
  layout->offset_top = 0;
  layout->tile_h = int(lroundf(60.0f * row_scale()));
  layout->width = layout->tile_w = int(BLI_rctf_size_x(&region->v2d.cur));
  layout->flow_columns = 1;
  layout->rows = std::max(numfiles, int(BLI_rctf_size_y(&region->v2d.cur)) / layout->tile_h);
  layout->height = layout->rows * layout->tile_h;
  layout->flag = FILE_LAYOUT_VER;
  /* Only the name is a column, the rest is drawn with the row. */
  for (int i = 0; i < ATTRIBUTE_COLUMN_MAX; i++) {
    layout->attribute_columns[i].width = (i == COLUMN_NAME) ? layout->width : 0.0f;
  }
  return true;
}

static void fill(const float x, const float y, const float w, const float h, const uint rgb)
{
  const float color[4] = {((rgb >> 16) & 0xff) / 255.0f,
                          ((rgb >> 8) & 0xff) / 255.0f,
                          (rgb & 0xff) / 255.0f,
                          1.0f};
  const rctf rect = {x, x + w, y, y + h};
  ui::draw_roundbox_corner_set(ui::CNR_NONE);
  ui::draw_roundbox_4fv(&rect, true, 0.0f, color);
}

bool ED_file_screen_draw_background_ios(const SpaceFile *sfile,
                                        const FileSelectParams *params,
                                        const ARegion *region)
{
  if (!ED_file_screen_ios(sfile) || params->display == FILE_IMGDISPLAY) {
    return false;
  }
  const rctf &view = region->v2d.cur;
  fill(view.xmin, view.ymin, BLI_rctf_size_x(&view), BLI_rctf_size_y(&view), 0x2b2d31);
  return true;
}

/** \return the width drawn. */
static float draw_text(const std::string &text,
                       const float x,
                       const rcti &row,
                       const float width,
                       const float points,
                       const uint rgb,
                       const bool align_right)
{
  if (text.empty() || width < 1.0f) {
    return 0.0f;
  }
  uiFontStyle style = ui::style_get()->widget;
  style.points = points * row_scale() / UI_SCALE_FAC;
  char clipped[FILE_MAXFILE];
  STRNCPY(clipped, text.c_str());
  ui::text_clip_middle_ex(&style, clipped, width, UI_ICON_SIZE, sizeof(clipped), '\0');
  const uchar color[4] = {uchar(rgb >> 16), uchar((rgb >> 8) & 0xff), uchar(rgb & 0xff), 255};
  rcti rect = row;
  rect.xmin = int(align_right ? x - width : x);
  rect.xmax = int(align_right ? x : x + width);
  ui::FontStyleDrawParams draw_params{};
  draw_params.align = align_right ? ui::UI_STYLE_TEXT_RIGHT : ui::UI_STYLE_TEXT_LEFT;
  ui::fontstyle_draw(&style, &rect, clipped, sizeof(clipped), color, &draw_params);
  ui::fontstyle_set(&style);
  return BLF_width(style.uifont_id, clipped, sizeof(clipped));
}

/** "Today 5:10 PM   1.2 MB", what the picture has at the right. */
static std::string details_of(const FileSelectParams *params, const FileDirEntry *file)
{
  std::string details;
  if ((params->details_flags & FILE_DETAILS_DATETIME) && !(file->typeflag & FILE_TYPE_BLENDERLIB) &&
      !(file->typeflag & FILE_TYPE_DIR))
  {
    const std::tm modified = date_string::localtime_safe(time_t(file->time));
    const time_t now_seconds = time(nullptr);
    const std::tm now = date_string::localtime_safe(now_seconds);
    details = date_string::datetime(modified,
                                    BLT_lang_get(),
                                    date_string::DateFormat(U.date_format),
                                    date_string::TimeFormat(U.time_format),
                                    &now,
                                    TIP_("Today"),
                                    TIP_("Yesterday"));
  }
  if ((params->details_flags & FILE_DETAILS_SIZE) &&
      ((file->typeflag & (FILE_TYPE_BLENDER | FILE_TYPE_BLENDER_BACKUP)) ||
       !(file->typeflag & (FILE_TYPE_DIR | FILE_TYPE_BLENDERLIB))))
  {
    char size[32];
    BLI_filelist_entry_size_to_string(nullptr, file->size, false, size);
    details += (details.empty() ? "" : "   ") + std::string(size);
  }
  return details;
}

bool ED_file_screen_draw_row_ios(const SpaceFile *sfile,
                                 const FileSelectParams *params,
                                 FileList *files,
                                 const int index,
                                 FileDirEntry *file,
                                 const rcti *rect,
                                 const bool selected)
{
  if (!shows_rows(sfile, params)) {
    return false;
  }
  const float unit = row_scale();
  const float left = rect->xmin;
  const float right = rect->xmin + sfile->layout->width;
  if (selected) {
    fill(left, rect->ymin, right - left, BLI_rcti_size_y(rect), 0x24365e);
  }
  fill(left, rect->ymin, right - left, std::max(1.0f, unit), 0x3d4047);

  const bool is_folder = (file->typeflag & FILE_TYPE_DIR) != 0;
  const uint tint = is_folder ? 0x6ea8fe : 0xf2f3f5;
  const uchar color[4] = {uchar(tint >> 16), uchar((tint >> 8) & 0xff), uchar(tint & 0xff), 255};
  const float icon = 24.0f * unit;
  ui::icon_draw_ex(left + 20.0f * unit,
                   rect->ymin + (BLI_rcti_size_y(rect) - icon) / 2.0f,
                   filelist_geticon_file_type(files, index, true),
                   ICON_DEFAULT_HEIGHT / icon,
                   1.0f,
                   0.0f,
                   color,
                   false,
                   nullptr);

  const float end = right - 20.0f * unit;
  const std::string details = details_of(params, file);
  const float name_x = left + 58.0f * unit;
  const float details_width = draw_text(
      details, end, *rect, (end - name_x) * 0.55f, 15.0f, 0xc4c7ce, true);
  draw_text(file->name,
            name_x,
            *rect,
            end - name_x - details_width - 14.0f * unit,
            18.0f,
            0xf2f3f5,
            false);
  return true;
}

bool ED_file_screen_row_ios(const wmWindow *win,
                            const int xy[2],
                            std::string &r_row,
                            bool &r_saves)
{
  const bScreen *screen = WM_window_get_active_screen(win);
  ScrArea *area = BKE_screen_find_area_xy(screen, SPACE_TYPE_ANY, xy);
  if (!ED_file_screen_area_ios(area)) {
    return false;
  }
  const ARegion *region = BKE_area_find_region_xy(area, RGN_TYPE_ANY, xy);
  SpaceFile *sfile = area->spacedata.first_as<SpaceFile>();
  const FileSelectParams *params = ED_fileselect_get_active_params(sfile);
  if (!region || region->regiontype != RGN_TYPE_WINDOW || !params || !sfile->files ||
      !sfile->layout)
  {
    return false;
  }
  r_row = params->dir;
  r_saves = saves_file(sfile, params);

  float x, y;
  ui::view2d_region_to_view(
      &region->v2d, xy[0] - region->winrct.xmin, xy[1] - region->winrct.ymin, &x, &y);
  const int index = ED_fileselect_layout_offset(
      sfile->layout, int(region->v2d.tot.xmin + x), int(region->v2d.tot.ymax - y));
  if (index >= 0 && index < filelist_files_ensure(sfile->files)) {
    if (const FileDirEntry *file = filelist_file(sfile->files, index)) {
      r_row += std::string("/") + file->relpath;
    }
  }
  return true;
}

/** \} */

bool ED_file_screen_draw_settings_ios(const bContext *C, ARegion *region)
{
  if (region->regiontype != RGN_TYPE_TOOL_PROPS || !ED_file_screen_ios(CTX_wm_space_file(C))) {
    return false;
  }
  /* The settings are Blender's own, for every operator. Only while this panel is laid out and
   * drawn are the rows 44 points high with 8 between and the text 17, at least. */
  uiStyle *style = const_cast<uiStyle *>(ui::style_get());
  const uiStyle before = *style;
  const short unit_before = U.widget_unit;
  const float unit = row_scale();
  U.widget_unit = short(lroundf(44.0f * unit));
  style->widget.points = 17.0f * unit / UI_SCALE_FAC;
  style->buttonspacex = style->buttonspacey = short(lroundf(8.0f * unit / UI_SCALE_FAC));
  /* 16 points at the sides. The picture has no box around the settings or their sections, which
   * Blender draws around the panel of a region that floats. */
  style->panelspace = short(lroundf(pixels(16.0f) / UI_SCALE_FAC));
  bTheme *theme = const_cast<bTheme *>(ui::theme::theme_get());
  const uchar sections_before = theme->tui.panel_sub_back[3];
  theme->tui.panel_sub_back[3] = 0;
  const bool overlap_before = region->overlap;
  region->overlap = false;
  ED_region_panels(C, region);
  region->overlap = overlap_before;
  theme->tui.panel_sub_back[3] = sections_before;
  U.widget_unit = unit_before;
  *style = before;

  /* The line between the panel and the list. */
  fill(0.0f, 0.0f, std::max(1.0f, pixels(1.0f)), region->winy, 0x5a5e68);
  return true;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name What the Rows Say
 * \{ */

static std::string base_name(std::string path)
{
  path = GHOST_IOS_plainPath(path);
  const size_t slash = path.rfind('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

static bool in_cloud(const std::string &path)
{
  return path.find("/Mobile Documents/") != std::string::npos ||
         path.find("/CloudStorage/") != std::string::npos;
}

static std::string folder_label(const std::string &dir)
{
  const std::string path = GHOST_IOS_plainPath(dir);
  const char *documents = BKE_appdir_folder_default();
  if (documents && path == GHOST_IOS_plainPath(documents)) {
    return IFACE_("Blender folder");
  }
  return base_name(path);
}

static void add_folders(GHOST_IOSFileScreenState &state, const std::string &current)
{
  const std::string here = GHOST_IOS_plainPath(current);
  auto add = [&](std::vector<GHOST_IOSFileScreenItem> &list, const std::string &path,
                 const std::string &label, const bool local) {
    const std::string plain = GHOST_IOS_plainPath(path);
    for (const GHOST_IOSFileScreenItem &item : list) {
      if (GHOST_IOS_plainPath(item.id) == plain) {
        return;
      }
    }
    GHOST_IOSFileScreenItem item;
    item.id = path;
    item.label = label;
    item.checked = plain == here;
    item.cloud = in_cloud(path);
    item.local = local;
    list.push_back(item);
  };
  if (const char *documents = BKE_appdir_folder_default()) {
    add(state.folders, documents, IFACE_("Blender folder"), true);
  }
  for (const IOSGrantedFolder &folder : ED_fsmenu_ios_granted_folders()) {
    add(state.folders, folder.path, folder.name, false);
  }
  FSMenu *fsmenu = ED_fsmenu_get();
  for (const FSMenuEntry *entry = ED_fsmenu_get_category(fsmenu, FS_CATEGORY_BOOKMARKS); entry;
       entry = entry->next)
  {
    add(state.folders, entry->path, entry->name[0] ? entry->name : folder_label(entry->path), false);
  }
  if (U.uiflag & USER_HIDE_RECENT) {
    return;
  }
  for (const FSMenuEntry *entry = ED_fsmenu_get_category(fsmenu, FS_CATEGORY_RECENT); entry;
       entry = entry->next)
  {
    add(state.recent, entry->path, folder_label(entry->path), false);
  }
}

/** The lines of "View and sort": what the display and filter pop-ups have. */
struct ViewMenu {
  std::vector<GHOST_IOSFileScreenItem> &items;
  PointerRNA params;

  void header(const char *label)
  {
    items.push_back({"", label, false, true});
  }
  void toggle(PointerRNA &ptr, const char *prefix, const char *name, const char *label = nullptr)
  {
    PropertyRNA *prop = RNA_struct_find_property(&ptr, name);
    if (prop) {
      items.push_back({std::string(prefix) + name,
                       label ? label : RNA_property_ui_name(prop),
                       RNA_property_boolean_get(&ptr, prop)});
    }
  }
  void choice(bContext *C, const char *name)
  {
    PropertyRNA *prop = RNA_struct_find_property(&params, name);
    if (!prop) {
      return;
    }
    const EnumPropertyItem *enum_items;
    bool free;
    RNA_property_enum_items_gettexted(C, &params, prop, &enum_items, nullptr, &free);
    const int value = RNA_property_enum_get(&params, prop);
    header(RNA_property_ui_name(prop));
    for (const EnumPropertyItem *item = enum_items; item->identifier; item++) {
      if (item->identifier[0]) {
        items.push_back({std::string("e:") + name + ":" + item->identifier,
                         item->name,
                         item->value == value});
      }
    }
    if (free) {
      MEM_delete_void((void *)enum_items);
    }
  }
};

static void add_view_menu(bContext *C,
                          GHOST_IOSFileScreenState &state,
                          bScreen *screen,
                          FileSelectParams *params)
{
  ViewMenu menu = {state.view,
                   RNA_pointer_create_discrete(&screen->id, RNA_FileSelectParams, params)};
  const bool thumbnails = params->display == FILE_IMGDISPLAY;
  menu.header(IFACE_("View"));
  state.view.push_back({"list", IFACE_("List"), !thumbnails});
  state.view.push_back({"thumbnails", IFACE_("Thumbnails"), thumbnails});
  if (thumbnails) {
    menu.header(IFACE_("Size"));
    for (const auto &[size, label] : {std::pair<int, const char *>{64, "Small"},
                                      {128, "Medium"},
                                      {256, "Large"}})
    {
      state.view.push_back(
          {"size:" + std::to_string(size), IFACE_(label), params->thumbnail_size == size});
    }
  }
  else {
    menu.header(IFACE_("Columns"));
    menu.toggle(menu.params, "p:", "show_details_size", IFACE_("Size"));
    menu.toggle(menu.params, "p:", "show_details_datetime", IFACE_("Date"));
  }
  menu.choice(C, "sort_method");
  menu.toggle(menu.params, "p:", "use_sort_invert");
  menu.choice(C, "recursion_level");

  menu.header(IFACE_("Filter"));
  menu.toggle(menu.params, "p:", "use_filter", IFACE_("Filter Files"));
  menu.toggle(menu.params, "p:", "use_filter_folder", IFACE_("Folders"));
  if (params->filter_glob[0]) {
    menu.header(params->filter_glob);
  }
  else {
    for (const auto &[name, label] : {std::pair<const char *, const char *>{"use_filter_blender",
                                                                           ".blend Files"},
                                      {"use_filter_backup", "Backup .blend Files"},
                                      {"use_filter_image", "Image Files"},
                                      {"use_filter_movie", "Movie Files"},
                                      {"use_filter_script", "Script Files"},
                                      {"use_filter_font", "Font Files"},
                                      {"use_filter_sound", "Sound Files"},
                                      {"use_filter_text", "Text Files"},
                                      {"use_filter_volume", "Volume Files"}})
    {
      menu.toggle(menu.params, "p:", name, IFACE_(label));
    }
  }
  if (params->type == FILE_LOADLIB) {
    menu.toggle(menu.params, "p:", "use_filter_blendid", IFACE_("Blender IDs"));
    if (RNA_boolean_get(&menu.params, "use_filter_blendid")) {
      menu.toggle(menu.params, "p:", "use_filter_asset_only");
      PointerRNA ids = RNA_pointer_get(&menu.params, "filter_id");
      RNA_STRUCT_BEGIN (&ids, prop) {
        const std::string name = RNA_property_identifier(prop);
        if (name.rfind("category_", 0) == 0) {
          menu.toggle(ids, "i:", name.c_str());
        }
      }
      RNA_STRUCT_END;
    }
  }
  menu.toggle(menu.params, "p:", "show_hidden");
}

static bool has_settings(const wmOperator *op)
{
  if (op == nullptr) {
    return false;
  }
  PointerRNA ptr = *op->ptr;
  bool found = false;
  RNA_STRUCT_BEGIN (&ptr, prop) {
    const char *name = RNA_property_identifier(prop);
    if (!(RNA_property_flag(prop) & PROP_HIDDEN) &&
        !STR_ELEM(name, "rna_type", "filepath", "directory", "filename", "files"))
    {
      found = true;
    }
  }
  RNA_STRUCT_END;
  return found;
}

static GHOST_IOSFileScreenState state_of(bContext *C, ScrArea *area, SpaceFile *sfile)
{
  FileSelectParams *params = ED_fileselect_get_active_params(sfile);
  GHOST_IOSFileScreenState state;
  state.rect[0] = area->totrct.xmin;
  state.rect[1] = area->totrct.ymin;
  state.rect[2] = BLI_rcti_size_x(&area->totrct) + 1;
  state.rect[3] = BLI_rcti_size_y(&area->totrct) + 1;
  state.title = params->title;
  state.execute = params->title;
  state.cancel = IFACE_("Cancel");
  state.replace = IFACE_("Replace");
  state.search_label = IFACE_("Search");
  state.view_label = IFACE_("View and sort");
  state.recent_label = IFACE_("Recent folders");
  state.add_label = IFACE_("Add a folder\xe2\x80\xa6");

  const ARegion *props = BKE_area_find_region_type(area, RGN_TYPE_TOOL_PROPS);
  state.has_settings = props && has_settings(sfile->op);
  state.settings_open = props && !(props->flag & RGN_FLAG_HIDDEN);

  const bool in_blend = params->type == FILE_LOADLIB && strstr(params->dir, ".blend");
  state.can_back = sfile->folders_prev &&
                   BLI_listbase_count_at_most(sfile->folders_prev, 2) > 1;
  state.can_up = !ED_file_place_is_top_ios(params->dir);
  state.can_new = !in_blend && ED_file_place_writable_once_ios(params->dir);
  state.folder = folder_label(params->dir);
  state.folder_cloud = in_cloud(params->dir);
  add_folders(state, params->dir);
  add_view_menu(C, state, CTX_wm_screen(C), params);
  state.search = params->filter_search;

  state.file_name = params->file;
  state.name_editable = (params->flag & FILE_CHECK_EXISTING) != 0 &&
                        !(params->flag & FILE_DIRSEL_ONLY);
  bool is_file = false;
  if (params->file[0] && !(params->flag & FILE_DIRSEL_ONLY)) {
    /* Looked for once a second, a folder of a cloud provider can be slow to answer. */
    static std::string last_path;
    static double last_time = 0.0;
    static bool last_is_file = false;
    const std::string path = std::string(params->dir) + "/" + params->file;
    if (path != last_path || BLI_time_now_seconds() - last_time > 1.0) {
      last_path = path;
      last_time = BLI_time_now_seconds();
      last_is_file = ED_file_place_has_file_ios(params->dir, params->file);
    }
    is_file = last_is_file;
  }
  const bool saves = saves_file(sfile, params);
  state.exists = saves && is_file;
  /* Saving needs a name, opening a file that is there. A folder is always chosen, and an output
   * path such as the render's may be a folder alone. */
  state.execute_enabled = (params->flag & FILE_DIRSEL_ONLY) ||
                          (sfile->op && STREQ(sfile->op->type->idname, "BUTTONS_OT_file_browse")) ||
                          (saves ? params->file[0] != '\0' : is_file);
  return state;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Taps
 * \{ */

static void changed(bContext *C, ScrArea *area, SpaceFile *sfile)
{
  if (sfile->layout) {
    sfile->layout->dirty = true;
  }
  ED_area_tag_refresh(area);
  ED_area_tag_redraw(area);
  WM_event_add_notifier(C, NC_SPACE | ND_SPACE_FILE_PARAMS, nullptr);
}

static void view_tapped(bContext *C, ScrArea *area, SpaceFile *sfile, const std::string &id)
{
  FileSelectParams *params = ED_fileselect_get_active_params(sfile);
  PointerRNA ptr = RNA_pointer_create_discrete(
      &CTX_wm_screen(C)->id, RNA_FileSelectParams, params);
  if (id == "list" || id == "thumbnails") {
    GHOST_IOSFileScreen_setThumbnails(id == "thumbnails");
    ED_file_screen_display_ios(sfile, params);
  }
  else if (id.rfind("size:", 0) == 0) {
    params->thumbnail_size = short(std::stoi(id.substr(5)));
  }
  else if (id.rfind("e:", 0) == 0) {
    const size_t colon = id.find(':', 2);
    PropertyRNA *prop = RNA_struct_find_property(&ptr, id.substr(2, colon - 2).c_str());
    int value;
    if (prop && RNA_property_enum_value(C, &ptr, prop, id.substr(colon + 1).c_str(), &value)) {
      RNA_property_enum_set(&ptr, prop, value);
      RNA_property_update(C, &ptr, prop);
    }
  }
  else if (id.size() > 2) {
    PointerRNA target = id[0] == 'i' ? RNA_pointer_get(&ptr, "filter_id") : ptr;
    PropertyRNA *prop = RNA_struct_find_property(&target, id.substr(2).c_str());
    if (prop) {
      RNA_property_boolean_set(&target, prop, !RNA_property_boolean_get(&target, prop));
      RNA_property_update(C, &target, prop);
    }
  }
  changed(C, area, sfile);
}

static void run(bContext *C, const char *idname)
{
  WM_operator_name_call(C, idname, wm::OpCallContext::ExecDefault, nullptr, nullptr);
}

static void go_to(bContext *C, ScrArea *area, SpaceFile *sfile, const std::string &folder)
{
  FileSelectParams *params = ED_fileselect_get_active_params(sfile);
  STRNCPY(params->dir, folder.c_str());
  BLI_path_slash_ensure(params->dir, sizeof(params->dir));
  ED_file_change_dir(C);
  changed(C, area, sfile);
}

/** The folder picked with "Add a folder", gone to once it is claimed. */
static std::string added_folder;
static double added_time = 0.0;

static void go_to_added(bContext *C, ScrArea *area, SpaceFile *sfile)
{
  if (added_folder.empty()) {
    return;
  }
  const IOSClaim claim = ED_file_place_claim_ios(added_folder.c_str());
  if (claim == IOSClaim::Ready) {
    ED_file_place_writable_again_ios();
    go_to(C, area, sfile, added_folder);
  }
  else if (claim == IOSClaim::Waiting && BLI_time_now_seconds() - added_time < 15.0) {
    return;
  }
  else {
    WM_global_report(RPT_ERROR, RPT_("Blender can't open that folder. Try another one."));
  }
  added_folder.clear();
}

static void tapped(bContext *C,
                   ScrArea *area,
                   SpaceFile *sfile,
                   const GHOST_IOSFileScreenResult &result)
{
  FileSelectParams *params = ED_fileselect_get_active_params(sfile);
  if (!ELEM(result.action,
            GHOST_IOSFileScreenAction::Name,
            GHOST_IOSFileScreenAction::Search,
            GHOST_IOSFileScreenAction::View))
  {
    ED_file_place_writable_again_ios();
  }
  switch (result.action) {
    case GHOST_IOSFileScreenAction::Cancel:
      settings_wanted = nullptr;
      added_folder.clear();
      run(C, "FILE_OT_cancel");
      break;
    case GHOST_IOSFileScreenAction::Execute:
      settings_wanted = nullptr;
      added_folder.clear();
      button_tapped = true;
      run(C, "FILE_OT_execute");
      button_tapped = false;
      break;
    case GHOST_IOSFileScreenAction::Return:
      /* Without "button_tapped", so a file that is there is left alone. */
      if (params->file[0]) {
        run(C, "FILE_OT_execute");
      }
      break;
    case GHOST_IOSFileScreenAction::Back:
      run(C, "FILE_OT_previous");
      break;
    case GHOST_IOSFileScreenAction::Up:
      run(C, "FILE_OT_parent");
      break;
    case GHOST_IOSFileScreenAction::NewFolder:
      run(C, "FILE_OT_directory_new");
      /* The list is read again now. Run outside the event loop, Blender's scroll timer would come
       * first, not find the folder in the old list, and drop the field for its name. */
      ED_area_do_refresh(C, area);
      break;
    case GHOST_IOSFileScreenAction::Settings: {
      ARegion *props = BKE_area_find_region_type(area, RGN_TYPE_TOOL_PROPS);
      if (props) {
        ED_region_toggle_hidden(C, props);
      }
      break;
    }
    case GHOST_IOSFileScreenAction::Folder:
      added_folder.clear();
      go_to(C, area, sfile, result.value);
      break;
    case GHOST_IOSFileScreenAction::Added:
      added_folder = result.value;
      added_time = BLI_time_now_seconds();
      break;
    case GHOST_IOSFileScreenAction::Search:
      STRNCPY(params->filter_search, result.value.c_str());
      changed(C, area, sfile);
      break;
    case GHOST_IOSFileScreenAction::Name:
      STRNCPY(params->file, result.value.c_str());
      file_draw_check_ex(C, area);
      ED_area_tag_redraw(area);
      break;
    case GHOST_IOSFileScreenAction::View:
      view_tapped(C, area, sfile, result.value);
      break;
    case GHOST_IOSFileScreenAction::None:
      break;
  }
}

void ED_file_screen_update_ios(bContext *C)
{
  wmWindowManager *wm = CTX_wm_manager(C);
  if (wm == nullptr || G.background) {
    return;
  }
  wmWindow *window_before = CTX_wm_window(C);
  ScrArea *area_before = CTX_wm_area(C);
  ARegion *region_before = CTX_wm_region(C);
  for (wmWindow &win : wm->windows) {
    if (win.runtime->ghostwin == nullptr) {
      continue;
    }
    bScreen *screen = WM_window_get_active_screen(&win);
    ScrArea *area = nullptr;
    for (ScrArea &other : screen->areabase) {
      if (ED_file_screen_area_ios(&other)) {
        area = &other;
        break;
      }
    }
    SpaceFile *sfile = area ? area->spacedata.first_as<SpaceFile>() : nullptr;
    if (!area || !ED_fileselect_get_active_params(sfile) || !sfile->files) {
      GHOST_IOSFileScreen_update(win.runtime->ghostwin, nullptr);
      continue;
    }
    CTX_wm_window_set(C, &win);
    CTX_wm_area_set(C, area);
    CTX_wm_region_set(C, BKE_area_find_region_type(area, RGN_TYPE_WINDOW));
    go_to_added(C, area, sfile);
    /* After a turn of the iPad the middle stayed empty until touched: what Blender draws as the
     * window changes shape does not reach the screen. Draw again for a moment. */
    if (win.sizex != shape_seen[0] || win.sizey != shape_seen[1]) {
      shape_seen[0] = win.sizex;
      shape_seen[1] = win.sizey;
      shape_draw_until = BLI_time_now_seconds() + 0.5;
    }
    if (BLI_time_now_seconds() < shape_draw_until) {
      ED_area_tag_redraw(area);
    }
    /* Open is what was asked for once. */
    const ARegion *props = BKE_area_find_region_type(area, RGN_TYPE_TOOL_PROPS);
    if (sfile->op == settings_wanted && props && !(props->flag & RGN_FLAG_HIDDEN) &&
        (props->v2d.flag & V2D_IS_INIT))
    {
      settings_wanted = nullptr;
    }
    const GHOST_IOSFileScreenState state = state_of(C, area, sfile);
    const std::vector<GHOST_IOSFileScreenResult> results = GHOST_IOSFileScreen_update(
        win.runtime->ghostwin, &state);
    for (const GHOST_IOSFileScreenResult &result : results) {
      tapped(C, area, sfile, result);
      if (ELEM(result.action,
               GHOST_IOSFileScreenAction::Cancel,
               GHOST_IOSFileScreenAction::Execute,
               GHOST_IOSFileScreenAction::Return))
      {
        /* The window, the area and the list can all be gone. */
        CTX_wm_window_set(C, nullptr);
        return;
      }
    }
    CTX_wm_window_set(C, window_before);
    CTX_wm_area_set(C, area_before);
    CTX_wm_region_set(C, region_before);
  }
}

/** \} */

}  // namespace blender

#endif
