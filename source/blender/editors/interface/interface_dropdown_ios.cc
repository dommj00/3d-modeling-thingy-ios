/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Menus and pop-overs on the iPad, see `interface_dropdown_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <string>

#  include "BLI_listbase_iterator.hh"
#  include "BLI_map.hh"
#  include "BLI_math_color_c.hh"
#  include "BLI_math_vector_c.hh"
#  include "BLI_rect.hh"
#  include "BLI_string.hh"
#  include "BLI_string_ref.hh"

#  include "BLT_lang.hh"
#  include "BLT_translation.hh"

#  include "GPU_state.hh"

#  include "BKE_character_mode_ios.hh"
#  include "BKE_context.hh"
#  include "BKE_screen.hh"

#  include "DNA_screen_types.h"
#  include "DNA_userdef_types.h"

#  include "ED_file_screen_ios.hh"
#  include "ED_screen.hh"
#  include "ED_toolbar_ios.hh"

#  include "UI_interface_icons.hh"
#  include "UI_interface_layout.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "interface_dropdown_button_ios.hh"
#  include "interface_dropdown_icons_ios.hh"
#  include "interface_dropdown_ios.hh"
#  include "interface_intern.hh"
#  include "interface_tabs_ios.hh"
#  include "interface_tool_ios.hh"

/* In `GHOST_IOSModifierBelt.mm`. */
extern "C" bool GHOST_IOS_HasHardwareKeyboard();

namespace blender::ui {

using namespace dropdown_ios;

static float points_to_pixels(const float points)
{
  return points / text_ios::SCREEN_POINTS * UI_SCALE_FAC;
}

/** Menus and submenus, but not the fly-outs that are used without lifting the finger. */
bool dropdown_is_touch_ios(const Block *block)
{
  return block->is_dropdown_ios && (block->flag & BLOCK_POPUP_HOLD) == 0;
}

/* -------------------------------------------------------------------- */
/** \name Icons
 * \{ */

static StringRef name_without_dots(StringRef name)
{
  if (name.endswith("...")) {
    name = name.drop_suffix(3);
  }
  else if (name.endswith("\xe2\x80\xa6")) {
    name = name.drop_suffix(3);
  }
  return name.trim();
}

BIFIconID dropdown_icon_ios(const StringRef name, const StringRef idname)
{
  /* Names are translated before they get here, so the table has to be as well. */
  static Map<std::string, BIFIconID> icons;
  static std::string language;
  const std::string current = BLT_translate_iface() ? BLT_lang_get() : "";
  if (icons.is_empty() || language != current) {
    icons.clear();
    language = current;
    for (const DropdownIcon &item : dropdown_icons) {
      icons.add(item.name, item.icon);
    }
    if (!current.empty()) {
      for (const char *context : {BLT_I18NCONTEXT_DEFAULT_BPYRNA, BLT_I18NCONTEXT_OPERATOR_DEFAULT})
      {
        for (const DropdownIcon &item : dropdown_icons) {
          const StringRef key = item.name;
          const int64_t name_start = key.find(':') + 1;
          for (const char *dots : {"", "..."}) {
            const std::string english = key.drop_prefix(name_start) + dots;
            icons.add(key.substr(0, name_start) +
                          name_without_dots(CTX_IFACE_(context, english.c_str())),
                      item.icon);
          }
        }
      }
    }
  }
  const StringRef short_name = name_without_dots(name);
  if (!idname.is_empty()) {
    if (const BIFIconID *icon = icons.lookup_ptr(idname + ":" + short_name)) {
      return *icon;
    }
    if (const BIFIconID *icon = icons.lookup_ptr_as(idname)) {
      return *icon;
    }
  }
  return icons.lookup_default_as(short_name, ICON_BLANK1);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Size and Contents
 * \{ */

int dropdown_row_height_ios()
{
  return int(points_to_pixels(ROW_HEIGHT));
}

bool dropdown_shows_shortcuts_ios(const Block *block)
{
  return !block->is_dropdown_ios || GHOST_IOS_HasHardwareKeyboard();
}

void dropdown_rows_stretch_ios(Block *block)
{
  const bool is_popover = block_is_popover(block);
  if (!is_popover && !block->is_dropdown_ios) {
    return;
  }
  std::vector<Range> ranges;
  for (const Button &but : block->buttons()) {
    const bool keep = ELEM(but.type,
                           ButtonType::Label,
                           ButtonType::Sepr,
                           ButtonType::SeprLine,
                           ButtonType::SeprSpacer,
                           ButtonType::Roundbox);
    ranges.push_back({but.rect.ymin, but.rect.ymax, keep ? 0.0f : points_to_pixels(ROW_HEIGHT)});
  }
  if (block->is_dropdown_ios && !dropdown_shows_shortcuts_ios(block)) {
    /* The underlined letters are for the keyboard as well. */
    block->flag |= BLOCK_NO_ACCELERATOR_KEYS;
  }
  const RowStretch stretch(ranges);
  for (Button &but : block->buttons()) {
    but.rect.ymin = stretch(but.rect.ymin);
    but.rect.ymax = stretch(but.rect.ymax);
  }
  if (Panel *panel = block->panel) {
    for (LayoutPanelHeader &header : panel->runtime->layout_panels.headers) {
      header.start_y = stretch(header.start_y);
      header.end_y = stretch(header.end_y);
    }
    for (LayoutPanelBody &body : panel->runtime->layout_panels.bodies) {
      body.start_y = stretch(body.start_y);
      body.end_y = stretch(body.end_y);
    }
  }
}

static void title_add(Block *block, const StringRef title)
{
  if (title.is_empty()) {
    return;
  }
  Button *but = uiDefBut(block,
                         ButtonType::Label,
                         title,
                         0,
                         0,
                         UI_UNIT_X * 5,
                         int(points_to_pixels(TITLE_HEIGHT)),
                         nullptr,
                         0.0f,
                         0.0f,
                         "");
  but->text_role_ios = text_ios::Role::MenuTitle;
  but->is_menu_title_ios = true;
}

void dropdown_header_ios(Block *block, const Button *but, const bool is_submenu)
{
  if (but == nullptr || !block->is_dropdown_ios) {
    return;
  }
  if (is_submenu && dropdown_is_touch_ios(but->block)) {
    Button *back = uiDefIconTextBut(block,
                                    ButtonType::But,
                                    ICON_IOS_ARROW_LEFT,
                                    IFACE_("Back"),
                                    0,
                                    0,
                                    UI_UNIT_X * 5,
                                    UI_UNIT_Y,
                                    nullptr,
                                    std::nullopt);
    back->is_menu_back_ios = true;
  }
  /* Lists of choices start with their name. */
  if (but->type != ButtonType::Pulldown) {
    return;
  }
  std::string title = button_drawstr_without_sep_char(but);
  if (title.empty()) {
    if (const MenuType *mt = button_menutype_get(but)) {
      title = CTX_IFACE_(mt->translation_context, mt->label);
    }
  }
  title_add(block, title);
}

void dropdown_popover_header_ios(Block *block, const PanelType *panel_type)
{
  if (panel_type) {
    title_add(block, CTX_IFACE_(panel_type->translation_context, panel_type->label));
  }
}

void dropdown_header_finish_ios(Block *block)
{
  Button *title = nullptr;
  for (Button &but : block->buttons()) {
    if (ELEM(but.type, ButtonType::Sepr, ButtonType::SeprLine) || but.is_menu_back_ios) {
      continue;
    }
    if (but.is_menu_title_ios) {
      title = &but;
      continue;
    }
    if (title && but.type == ButtonType::Label && BLI_strcasestr(but.str.c_str(), title->str.c_str()))
    {
      but.text_role_ios = text_ios::Role::MenuTitle;
      title->str = "";
      title->rect.ymax = title->rect.ymin;
      button_update(title);
    }
    return;
  }
}

float dropdown_min_width_ios(const Block *block, const Button *but, float width)
{
  /* The lists beside the toolbar are as wide as their buttons. */
  if (!block->is_dropdown_ios || (block->flag & BLOCK_POPUP_HOLD)) {
    return width;
  }
  width = std::max(width, points_to_pixels(MENU_WIDTH));
  /* Cover the menu it was opened from. */
  if (but && dropdown_is_touch_ios(but->block)) {
    width = std::max(width, BLI_rctf_size_x(&but->block->rect));
  }
  return width;
}

float dropdown_popover_width_ios(const float width)
{
  return std::max(width, points_to_pixels(POPOVER_WIDTH));
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Place
 * \{ */

static bool is_menu_or_popover(const Block *block)
{
  return block->is_dropdown_ios || block_is_popover(block);
}

static bool is_in_icon_bar(const Button *but)
{
  for (const Button &other : but->block->buttons()) {
    if (other.is_icon_bar_ios) {
      return true;
    }
  }
  return false;
}

/** Only when it opens: refreshing it doesn't move it to another side. */
static void range_init(const ARegion *butregion,
                       const Button *but,
                       const Block *block,
                       const float gap,
                       const float low[2],
                       const float high[2])
{
  PopupBlockHandle *menu = block->handle;
  const PopupBlockHandle *parent = but->block->handle;
  menu->limit_ios = parent && parent->limit_ios != 0.0f ? parent->limit_ios : high[1];
  if (is_in_icon_bar(but)) {
    menu->limit_ios = std::min(float(butregion->winrct.ymin), high[1]);
    menu->range_ios = {low[1], menu->limit_ios - gap, false};
    menu->prev_dir1 = UI_DIR_DOWN;
    return;
  }
  if (parent && parent->is_covered_ios) {
    menu->range_ios = parent->range_ios;
    return;
  }
  const rctf &button = menu->prev_butrct;
  if (ELEM(menu->prev_dir1, UI_DIR_LEFT, UI_DIR_RIGHT)) {
    /* It is beside the button, unless there was no room for that. */
    const float width = BLI_rctf_size_x(&block->rect);
    const float xmin = std::max(std::min(block->rect.xmin, high[0] - width), low[0]);
    if (xmin + width <= button.xmin + 2.0f * U.pixelsize ||
        xmin >= button.xmax - 2.0f * U.pixelsize)
    {
      const float offset = popup_fit_offset_ios(
          block->rect.ymin, block->rect.ymax, low[1], menu->limit_ios);
      menu->range_ios = {low[1], block->rect.ymax + offset, false};
      return;
    }
  }
  menu->range_ios = popup_range_ios(button.ymin - gap,
                                    button.ymax + gap,
                                    BLI_rctf_size_y(&block->rect),
                                    low[1],
                                    menu->limit_ios);
  menu->prev_dir1 = menu->range_ios.is_above ? UI_DIR_UP : UI_DIR_DOWN;
}

/** The list of a tool group: beside the toolbar, its first button level with the one held. */
static void tool_list_place_ios(
    const ARegion *butregion, const Button *but, Block *block, const float low, const float high)
{
  if (butregion->regiontype == RGN_TYPE_TOOLS) {
    const float unit = UI_SCALE_FAC / toolbar_ios::SCREEN_POINTS;
    const float gap = tool_ios::TOOL_LIST_GAP * unit;
    rctf button;
    block_to_window_rctf(butregion, but->block, &button, &but->rect);
    float x = 0.0f;
    if (block->direction & UI_DIR_LEFT) {
      x = float(butregion->winrct.xmin) - gap - block->rect.xmax;
    }
    else if (block->direction & UI_DIR_RIGHT) {
      x = float(butregion->winrct.xmax) + gap - block->rect.xmin;
    }
    block_translate(
        block, x, button.ymax + tool_ios::TOOL_LIST_BORDER * unit - block->rect.ymax);
  }
  block_translate(block, 0, popup_fit_offset_ios(block->rect.ymin, block->rect.ymax, low, high));
}

void dropdown_place_ios(const wmWindow *window, ARegion *butregion, Button *but, Block *block)
{
  const int2 size = WM_window_native_pixel_size(window);
  PopupBlockHandle *menu = block->handle;
  float low[2] = {float(UI_SCREEN_MARGIN), float(UI_SCREEN_MARGIN)};
  float high[2] = {float(size[0] - UI_SCREEN_MARGIN), float(size[1] - UI_POPUP_MENU_TOP)};
  ED_file_screen_popup_room_ios(window, &low[1], &high[1]);
  if (!menu->refresh) {
    menu->window_size_ios[0] = size[0];
    menu->window_size_ios[1] = size[1];
    /* For submenus of what stays where Blender put it. */
    menu->range_ios = {low[1], high[1], false};
  }
  if (but == nullptr || !is_menu_or_popover(block) || tab_tile_is_ios(but)) {
    return;
  }

  if (block->is_dropdown_ios && !dropdown_is_touch_ios(block)) {
    /* The tools of a group, beside the toolbar. */
    tool_list_place_ios(butregion, but, block, low[1], high[1]);
    return;
  }

  const bool is_submenu = block->is_dropdown_ios && dropdown_is_touch_ios(but->block) &&
                          but->block->handle;
  if (is_submenu) {
    but->block->handle->is_covered_ios = true;
    ED_region_tag_redraw(butregion);
  }
  if (!menu->refresh) {
    /* The arrow of a pop-over is in the gap. */
    const float gap = block->is_dropdown_ios ? 0.0f : 0.5f * U.widget_unit / block->aspect;
    range_init(butregion, but, block, gap, low, high);
  }
  const PopupRangeIOS &range = menu->range_ios;

  if (is_submenu) {
    rctf parent;
    block_to_window_rctf(butregion, but->block, &parent, &but->block->rect);
    const float range_low[2] = {low[0], range.low}, range_high[2] = {high[0], range.high};
    float offset[2];
    submenu_offset(parent, block->rect, range_low, range_high, offset);
    block_translate(block, offset[0], offset[1]);
    block->rect.ymin = std::max(block->rect.ymin, range.low);
    return;
  }

  float ymin = block->rect.ymin, ymax = block->rect.ymax;
  popup_place_in_range_ios(range, ymin, ymax);
  if (menu->refresh && range.is_above) {
    /* It can't grow down over its button, and growing up would move what was just touched. */
    ymin = menu->prev_block_rect.ymin;
    ymax = menu->prev_block_rect.ymax;
  }
  block_translate(block, 0, ymax - block->rect.ymax);
  block->rect.ymin = ymin;
  if (ELEM(menu->prev_dir1, UI_DIR_UP, UI_DIR_DOWN)) {
    /* For the arrow of a pop-over, and which corners are round. */
    block->direction = menu->prev_dir1 | (block->direction & (UI_DIR_LEFT | UI_DIR_RIGHT));
    menu->direction = block->direction;
  }
}

void dropdown_closed_ios(const PopupBlockHandle *handle)
{
  ARegion *region = handle->popup_create_vars.butregion;
  if (region == nullptr) {
    return;
  }
  for (Block &block : region->runtime->uiblocks) {
    if (block.handle && block.handle->is_covered_ios) {
      block.handle->is_covered_ios = false;
      ED_region_tag_redraw(region);
    }
  }
}

bool dropdown_is_covered_ios(const ARegion *region)
{
  const Block *block = region->runtime->uiblocks.first();
  return block && block->handle && block->handle->is_covered_ios;
}

static bool window_was_turned(const wmWindow *window, const PopupBlockHandle *menu)
{
  const int2 size = WM_window_native_pixel_size(window);
  return menu->window_size_ios[0] != 0 &&
         (menu->window_size_ios[0] != size[0] || menu->window_size_ios[1] != size[1]);
}

void dropdown_window_check_ios(const bContext *C, const ARegion *region)
{
  wmWindow *window = CTX_wm_window(C);
  const Block *block = region->runtime->uiblocks.first();
  if (block && block->handle && is_menu_or_popover(block) &&
      window_was_turned(window, block->handle))
  {
    /* Closing is only possible while handling an event. */
    WM_event_add_mousemove(window);
  }
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Events
 * \{ */

bool dropdown_scrolls_by_drag_ios(const Block *block)
{
  return dropdown_is_touch_ios(block) || block_is_popover(block);
}

bool dropdown_has_finger_ios(const PopupBlockHandle *menu, const wmEvent *event)
{
  return menu && (menu->touch_ios.is_down || drag_ended_at(menu->touch_ios, event->xy));
}

bool dropdown_is_popover_row_ios(const Button *but)
{
  return block_is_popover(but->block) && but->extra_op_icons.is_empty() &&
         ELEM(but->type,
              ButtonType::Row,
              ButtonType::Toggle,
              ButtonType::ToggleN,
              ButtonType::IconToggle,
              ButtonType::IconToggleN,
              ButtonType::Checkbox,
              ButtonType::CheckboxN);
}

static int arrow_at_finger(const ARegion *region, const Block *block, const int xy[2])
{
  float x = xy[0], y = xy[1];
  window_to_block_fl(region, block, &x, &y);
  const rctf *row = nullptr;
  for (const Button &but : block->buttons()) {
    if (!ELEM(but.type, ButtonType::Sepr, ButtonType::SeprLine) && BLI_rctf_isect_pt(&but.rect, x, y))
    {
      row = &but.rect;
      break;
    }
  }
  return arrow_at(block->rect,
                  y,
                  block->flag & BLOCK_CLIPTOP,
                  block->flag & BLOCK_CLIPBOTTOM,
                  UI_MENU_SCROLL_MOUSE / block->aspect,
                  points_to_pixels(ARROW_HEIGHT),
                  row);
}

void dropdown_arrow_timer_ios(const bContext *C, PopupBlockHandle *menu)
{
  if (!dropdown_scrolls_by_drag_ios(menu->region->runtime->uiblocks.first())) {
    return;
  }
  wmWindowManager *wm = CTX_wm_manager(C);
  if (menu->touch_ios.arrow && menu->scrolltimer == nullptr) {
    menu->scrolltimer = WM_event_timer_add(wm, CTX_wm_window(C), TIMER, 1.0 / 60.0);
  }
  else if (menu->touch_ios.arrow == 0 && menu->scrolltimer) {
    WM_event_timer_remove(wm, CTX_wm_window(C), menu->scrolltimer);
    menu->scrolltimer = nullptr;
  }
}

bool dropdown_event_ios(const wmWindow *window,
                        const wmEvent *event,
                        PopupBlockHandle *menu,
                        const bool is_modal,
                        const bool inside,
                        int *r_scroll)
{
  *r_scroll = 0;
  const Block *block = menu->region->runtime->uiblocks.first();
  if (!is_menu_or_popover(block)) {
    return false;
  }
  if (menu->is_covered_ios) {
    /* Nothing below the finger can be seen, so it can't be used either. */
    return event->type == MOUSEMOVE || ISMOUSE_BUTTON(event->type);
  }
  if (is_modal) {
    /* A slider or a text field has the finger, and doesn't tell when it is lifted. */
    menu->touch_ios = {};
    return false;
  }
  if (window_was_turned(window, menu)) {
    menu->menuretval = RETURN_CANCEL;
    return true;
  }
  const bool is_popover = !block->is_dropdown_ios;
  if (!is_popover && !dropdown_is_touch_ios(block)) {
    return false;
  }
  if (event->type == TIMER) {
    if (menu->scrolltimer == nullptr || event->customdata != menu->scrolltimer) {
      return false;
    }
    *r_scroll = arrow_hold(menu->touch_ios,
                           menu->scrolltimer->time_duration,
                           menu->scrolltimer->time_delta,
                           points_to_pixels(ARROW_SPEED));
    return true;
  }

  TouchEvent touch_event;
  if (event->type == MOUSEMOVE) {
    touch_event = TouchEvent::Move;
  }
  else if (event->type == LEFTMOUSE && ELEM(event->val, KM_PRESS, KM_DBL_CLICK)) {
    touch_event = TouchEvent::Press;
  }
  else if (event->type == LEFTMOUSE && event->val == KM_RELEASE) {
    touch_event = TouchEvent::Release;
  }
  else {
    return false;
  }

  const float arrow_height = UI_MENU_SCROLL_MOUSE / block->aspect;
  if (touch_event == TouchEvent::Press && inside) {
    if (const int arrow = arrow_at_finger(menu->region, block, event->xy)) {
      arrow_press(menu->touch_ios, event->xy, arrow);
      return true;
    }
  }
  const int tapped_arrow = menu->touch_ios.arrow_is_held ? 0 : menu->touch_ios.arrow;

  const Button *parent = menu->popup_create_vars.but;
  const bool is_submenu = !is_popover && parent && parent->block->handle &&
                          parent->block->handle->is_covered_ios;
  const Button *but = is_popover && touch_event == TouchEvent::Press ?
                          button_find_mouse_over_ex(
                              menu->region, event->xy, false, false, nullptr, nullptr) :
                          nullptr;
  const bool can_drag = but == nullptr || dropdown_is_popover_row_ios(but) ||
                        ELEM(but->type, ButtonType::But, ButtonType::ButMenu);
  const TouchResult result = touch_handle(menu->touch_ios,
                                          touch_event,
                                          event->xy,
                                          inside,
                                          is_submenu,
                                          is_popover,
                                          can_drag,
                                          points_to_pixels(DRAG_DISTANCE),
                                          r_scroll);
  if (result == TouchResult::Close) {
    menu->menuretval = RETURN_CANCEL;
  }
  if (touch_event == TouchEvent::Release && tapped_arrow) {
    *r_scroll = tapped_arrow *
                arrow_page(block->rect, arrow_height, points_to_pixels(ROW_HEIGHT));
  }
  return result != TouchResult::Pass;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Drawing
 * \{ */

bool dropdown_has_tick_ios(const Button *but)
{
  return but->block->is_dropdown_ios && but->emboss == EmbossType::Pulldown &&
         !but->drawstr.empty() && (but->flag & BUT_ICON_PREVIEW) == 0 &&
         ((but->flag & UI_SELECT_DRAW) ||
          (but->type == ButtonType::Row && (but->flag & UI_SELECT)));
}

void dropdown_tick_draw_ios(const Button *but, const uchar color[4], rcti *rect)
{
  if (tool_is_stacked_ios(but, rect)) {
    /* Drawn in the corner, see `tool_stacked_draw_ios`. */
    return;
  }
  const float aspect = but->block->aspect * UI_INV_SCALE_FAC;
  const float size = ICON_DEFAULT_HEIGHT / aspect;
  rect->xmax -= int(0.3f * size);
  /* An icon first draws the button behind it, which is still waiting. Without blending, the
   * see-through edge of that button replaces the background of the menu. */
  GPU_blend(GPU_BLEND_ALPHA);
  icon_draw_ex(rect->xmax - size,
               BLI_rcti_cent_y_fl(rect) - size / 2.0f,
               ICON_CHECKMARK,
               aspect,
               1.0f,
               0.0f,
               color,
               false,
               UI_NO_ICON_OVERLAY_TEXT);
  GPU_blend(GPU_BLEND_NONE);
  rect->xmax -= int(size);
}

void dropdown_switch_draw_ios(const Button *but, const uchar color[4], rcti *rect)
{
  if (!but->block->is_dropdown_ios || !but->optype ||
      !STREQ(but->optype->idname, "SCREEN_OT_ios_character_mode"))
  {
    return;
  }
  const bool is_on = BKE_character_mode_enabled_ios();
  const float zoom = 1.0f / but->block->aspect;
  const float width = points_to_pixels(44.0f) * zoom;
  const float height = points_to_pixels(24.0f) * zoom;
  rect->xmax -= int(points_to_pixels(10.0f) * zoom);

  rctf pill;
  BLI_rctf_init(&pill,
                rect->xmax - width,
                rect->xmax,
                BLI_rcti_cent_y_fl(rect) - height / 2.0f,
                BLI_rcti_cent_y_fl(rect) + height / 2.0f);
  float back[4];
  uchar text[4] = {255, 255, 255, 255};
  if (is_on) {
    /* The blue of the current choice. */
    rgba_uchar_to_float(back, theme::theme_get()->tui.wcol_tool.inner_sel);
    back[3] = 1.0f;
  }
  else {
    rgba_uchar_to_float(back, color);
    back[3] = 0.18f;
    copy_v4_v4_uchar(text, color);
  }
  /* The row behind it is still waiting to be drawn, that would be on top. */
  GPU_blend(GPU_BLEND_ALPHA);
  widgetbase_draw_cache_flush();
  draw_roundbox_corner_set(CNR_ALL);
  draw_roundbox_4fv(&pill, true, height / 2.0f, back);

  uiFontStyle style = style_get()->widget;
  style.points *= 0.8f * text_ios::role_scale(text_ios::Role::MenuRow) * zoom;
  const char *label = is_on ? IFACE_("On") : IFACE_("Off");
  rcti text_rect;
  BLI_rcti_rctf_copy_round(&text_rect, &pill);
  FontStyleDrawParams params{};
  params.align = UI_STYLE_TEXT_CENTER;
  fontstyle_draw(&style, &text_rect, label, strlen(label), text, &params);

  rect->xmax -= int(width);
}

void checkbox_rect_ios(rcti *rect, const float zoom)
{
  const int size = int(1.2f * U.widget_unit * zoom);
  if (BLI_rcti_size_y(rect) > size) {
    BLI_rcti_resize_y(rect, size);
  }
}

/** \} */

}  // namespace blender::ui

#endif /* OS_IOS */
