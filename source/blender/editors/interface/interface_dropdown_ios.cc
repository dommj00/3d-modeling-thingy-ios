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
#  include "BLI_rect.hh"
#  include "BLI_string.hh"
#  include "BLI_string_ref.hh"

#  include "BLT_lang.hh"
#  include "BLT_translation.hh"

#  include "BKE_context.hh"
#  include "BKE_screen.hh"

#  include "DNA_screen_types.h"
#  include "DNA_userdef_types.h"

#  include "ED_screen.hh"

#  include "UI_interface_icons.hh"
#  include "UI_interface_layout.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "interface_dropdown_button_ios.hh"
#  include "interface_dropdown_icons_ios.hh"
#  include "interface_dropdown_ios.hh"
#  include "interface_intern.hh"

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

BIFIconID dropdown_icon_ios(const StringRef name)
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
          for (const char *dots : {"", "..."}) {
            const std::string english = std::string(item.name) + dots;
            icons.add(name_without_dots(CTX_IFACE_(context, english.c_str())), item.icon);
          }
        }
      }
    }
  }
  return icons.lookup_default_as(name_without_dots(name), ICON_BLANK1);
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
  if (!block->is_dropdown_ios) {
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

void dropdown_place_ios(const wmWindow *window, ARegion *butregion, Button *but, Block *block)
{
  const int2 size = WM_window_native_pixel_size(window);
  PopupBlockHandle *menu = block->handle;
  if (!menu->refresh) {
    menu->window_size_ios[0] = size[0];
    menu->window_size_ios[1] = size[1];
  }
  if (but == nullptr || !block->is_dropdown_ios) {
    return;
  }
  const float low[2] = {float(UI_SCREEN_MARGIN), float(UI_SCREEN_MARGIN)};
  const float high[2] = {float(size[0] - UI_SCREEN_MARGIN), float(size[1] - UI_POPUP_MENU_TOP)};

  if (dropdown_is_touch_ios(but->block) && but->block->handle) {
    rctf parent;
    block_to_window_rctf(butregion, but->block, &parent, &but->block->rect);
    float offset[2];
    submenu_offset(parent, block->rect, low, high, offset);
    block_translate(block, offset[0], offset[1]);
    but->block->handle->is_covered_ios = true;
    ED_region_tag_redraw(butregion);
    return;
  }
  block_translate(
      block, 0, popup_fit_offset_ios(block->rect.ymin, block->rect.ymax, low[1], high[1]));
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

static bool is_menu_or_popover(const Block *block)
{
  return block->is_dropdown_ios || block_is_popover(block);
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

  const Button *parent = menu->popup_create_vars.but;
  const bool is_submenu = !is_popover && parent && parent->block->handle &&
                          parent->block->handle->is_covered_ios;
  const bool can_drag = touch_event == TouchEvent::Press &&
                        button_find_mouse_over_ex(
                            menu->region, event->xy, false, false, nullptr, nullptr) == nullptr;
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
  const float aspect = but->block->aspect * UI_INV_SCALE_FAC;
  const float size = ICON_DEFAULT_HEIGHT / aspect;
  rect->xmax -= int(0.3f * size);
  icon_draw_ex(rect->xmax - size,
               BLI_rcti_cent_y_fl(rect) - size / 2.0f,
               ICON_CHECKMARK,
               aspect,
               1.0f,
               0.0f,
               color,
               false,
               UI_NO_ICON_OVERLAY_TEXT);
  rect->xmax -= int(size);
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
