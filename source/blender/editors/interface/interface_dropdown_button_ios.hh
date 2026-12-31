/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Hooks for menus and pop-overs on the iPad. The rules are in `interface_dropdown_ios.hh`.
 */

#pragma once

#include "BLI_build_config.hh"
#include "BLI_string_ref.hh"

#include "DNA_vec_types.h"

#include "UI_interface_c.hh"
#include "UI_resources.hh"

namespace blender {
struct ARegion;
struct PanelType;
struct bContext;
struct wmEvent;
struct wmWindow;
}  // namespace blender

namespace blender::ui {

struct Block;
struct Button;
struct Layout;
struct PopupBlockHandle;

#if OS_IOS

/**
 * The icon of a menu entry without one, #ICON_BLANK1 if there is no good match.
 * \param idname: The operator or menu that it is for.
 */
BIFIconID dropdown_icon_ios(StringRef name, StringRef idname = "");
/** Rows are used when the finger is lifted, and nothing opens by pointing at it. */
bool dropdown_is_touch_ios(const Block *block);
/** Menus and pop-overs, which don't scroll by themselves when the pointer is near an end. */
bool dropdown_scrolls_by_drag_ios(const Block *block);
/** Of lists of search results, in pixels. */
int dropdown_row_height_ios();
/** False without a keyboard. */
bool dropdown_shows_shortcuts_ios(const Block *block);

/** After the layout is resolved: rows a finger can hit. */
void dropdown_rows_stretch_ios(Block *block);
/** What is above the entries: the name of the menu, and for submenus the way back. */
void dropdown_header_ios(Block *block, const Button *but, bool is_submenu);
void dropdown_popover_header_ios(Block *block, const PanelType *panel_type);
/** After the entries are added: remove the name again if the menu starts with it by itself. */
void dropdown_header_finish_ios(Block *block);
float dropdown_min_width_ios(const Block *block, const Button *but, float width);
float dropdown_popover_width_ios(float width);

/** After Blender placed a popup next to `but`. */
void dropdown_place_ios(const wmWindow *window, ARegion *butregion, Button *but, Block *block);
void dropdown_closed_ios(const PopupBlockHandle *handle);
/** True if a submenu is drawn over all menus in this region. */
bool dropdown_is_covered_ios(const ARegion *region);
/** Menus don't stay open when the iPad is turned. */
void dropdown_window_check_ios(const bContext *C, const ARegion *region);

/**
 * \param is_modal: Something in the menu is being edited, or a submenu is open. Not for a row that
 * waits for the finger to be lifted.
 * \param r_scroll: How far to move the rows.
 * \return True if the rows and the menu should not handle the event.
 */
bool dropdown_event_ios(const wmWindow *window,
                        const wmEvent *event,
                        PopupBlockHandle *menu,
                        bool is_modal,
                        bool inside,
                        int *r_scroll);

/** After each event: scrolls on while a finger holds an arrow at the end of a long menu. */
void dropdown_arrow_timer_ios(const bContext *C, PopupBlockHandle *menu);

/** The finger scrolls this menu, or was just lifted after that: no other menu opens below it. */
bool dropdown_has_finger_ios(const PopupBlockHandle *menu, const wmEvent *event);
/** A checkbox or choice in a pop-over: used when the finger is lifted, like the rows of menus. */
bool dropdown_is_popover_row_ios(const Button *but);

/** True if a tick is drawn for the current choice, in place of the highlight. */
bool dropdown_has_tick_ios(const Button *but);
/** Draws the tick, and removes its space from `rect`. */
void dropdown_tick_draw_ios(const Button *but, const uchar color[4], rcti *rect);
/** Draws "On" or "Off" at the end of a row that is a switch, and removes its space from `rect`. */
void dropdown_switch_draw_ios(const Button *but, const uchar color[4], rcti *rect);
/** The box of a checkbox isn't larger in a higher row. */
void checkbox_rect_ios(rcti *rect, float zoom);

#else

inline BIFIconID dropdown_icon_ios(const StringRef /*name*/, const StringRef /*idname*/ = "")
{
  return ICON_BLANK1;
}
inline bool dropdown_is_touch_ios(const Block * /*block*/)
{
  return false;
}
inline bool dropdown_scrolls_by_drag_ios(const Block * /*block*/)
{
  return false;
}
inline int dropdown_row_height_ios()
{
  return UI_UNIT_Y;
}

#endif

}  // namespace blender::ui
