/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * iPad tool buttons: icon above the name, and a tappable corner for tool groups.
 */

#pragma once

#include <algorithm>
#include <string>
#include <string_view>

#include "BLI_build_config.hh"
#include "BLI_rect.hh"
#include "BLI_utildefines.hh"

#include "UI_interface_c.hh"
#include "UI_interface_icons.hh"

#include "interface_intern.hh"

namespace blender::ui {

/** Only plain rules, so they can be tested without a window or a font. */
namespace tool_ios {

/** In points on the screen, at the default resolution scale. */
constexpr float ICON_SIZE = 24.0f;
constexpr float SIDEBAR_ICON_SIZE = 20.0f;
constexpr float LINE_HEIGHT = 13.0f;
/** Between the icon and the name. */
constexpr float NAME_GAP = 3.0f;
/** On both sides of the name. */
constexpr float NAME_MARGIN = 2.0f;
constexpr float TICK_SIZE = 11.0f;
/** Around the buttons of a list beside the toolbar, which is 78 points wide with it. */
constexpr float TOOL_LIST_BORDER = 7.0f;
/** Between such a list and the toolbar. */
constexpr float TOOL_LIST_GAP = 6.0f;

struct Name {
  std::string lines[2];
  int lines_num = 1;
  /** The text is made smaller by this, so that nothing is cut off. */
  float scale = 1.0f;
};

/** Where a long word can be broken, see `space_toolsystem_ios.py`. */
constexpr std::string_view SOFT_HYPHEN = "\xc2\xad";

inline std::string without_soft_hyphens(std::string_view text)
{
  std::string result(text);
  for (size_t at; (at = result.find(SOFT_HYPHEN)) != std::string::npos;) {
    result.erase(at, SOFT_HYPHEN.size());
  }
  return result;
}

/**
 * One line if the name fits. Otherwise two lines, broken where they are the shortest, and smaller
 * text if that is still too long.
 *
 * \param width_of: The width of a text, in the same unit as `available`.
 */
template<typename WidthFn>
inline Name fit_name(const std::string_view text, const float available, const WidthFn &width_of)
{
  Name name;
  name.lines[0] = without_soft_hyphens(text);
  float width = width_of(name.lines[0]);
  if (width > available) {
    for (size_t i = 1; i + 1 < text.size(); i++) {
      std::string first(text.substr(0, i));
      std::string_view second = text.substr(i);
      if (text[i] == ' ') {
        second.remove_prefix(1);
      }
      else if (second.substr(0, SOFT_HYPHEN.size()) == SOFT_HYPHEN) {
        first += '-';
        second.remove_prefix(SOFT_HYPHEN.size());
      }
      else if (text[i - 1] != '/') {
        continue;
      }
      if (second.empty()) {
        continue;
      }
      first = without_soft_hyphens(first);
      const std::string last = without_soft_hyphens(second);
      const float lines_width = std::max(width_of(first), width_of(last));
      if (lines_width < width) {
        width = lines_width;
        name.lines[0] = first;
        name.lines[1] = last;
        name.lines_num = 2;
      }
    }
  }
  if (width > available && width > 0.0f) {
    /* A bit less than what fits exactly, since the width of letters is rounded. */
    name.scale = std::max(available, 0.0f) / width * 0.98f;
  }
  return name;
}

/** From the bottom of the button up, with the icon and the name together in the middle. */
struct Stack {
  float icon_ymin, name_ymax;
};
inline Stack stack(const float height, const int lines_num, const float point)
{
  const float name_height = float(lines_num) * LINE_HEIGHT * point;
  const float all = ICON_SIZE * point + NAME_GAP * point + name_height;
  const float bottom = (height - all) / 2.0f;
  return {bottom + name_height + NAME_GAP * point, bottom + name_height};
}

}  // namespace tool_ios

#if OS_IOS
/**
 * The buttons of a list beside the toolbar get the size of the toolbar's buttons. The usual rule
 * for menus makes every button as wide as the longest name in the text size of menu rows.
 *
 * \return false for every other menu, which keeps that rule.
 */
bool tool_list_fit_ios(Block *block);
/** Whether a button of the toolbar does something at once, and is no tool that stays active. */
bool tool_is_action_ios(const Button *but);
/** Draws the icon with the name below, both in the middle, and the tick of the current tool. */
void tool_stacked_draw_ios(Button *but,
                           const uiFontStyle *fstyle,
                           const rcti *rect,
                           const uchar color[4],
                           void (*icon_draw)(const Button *but,
                                             BIFIconID icon,
                                             float alpha,
                                             const rcti *rect,
                                             const uchar mono_color[4]));
#endif

/** A named tool button tall enough to hold its icon above its name. */
inline bool tool_is_stacked_ios(const Button *but, const rcti *rect)
{
#if OS_IOS
  if (but->is_sidebar_tab_ios) {
    return true;
  }
  return but->icon != ICON_NONE && but_is_tool(but) && !but->drawstr.empty() &&
         BLI_rcti_size_y(rect) >= 2.2f * UI_UNIT_Y / but->block->aspect;
#else
  UNUSED_VARS(but, rect);
  return false;
#endif
}

/** True when a point (in block space) is on the corner arrow of a tool group. */
inline bool tool_group_corner_hit_ios(const Button *but, const float x, const float y)
{
#if OS_IOS
  if (but->hold_func == nullptr || but->drawstr.empty() || !but_is_tool(but)) {
    return false;
  }
  /* These only have a list, so all of the button opens it. */
  if (tool_is_action_ios(but)) {
    return true;
  }
  /* Much larger than the drawn arrow, so it is easy to hit with a finger or Pencil. */
  return x >= but->rect.xmax - 0.4f * BLI_rctf_size_x(&but->rect) &&
         x <= but->rect.xmax && y >= but->rect.ymin &&
         y <= but->rect.ymin + 0.45f * BLI_rctf_size_y(&but->rect);
#else
  UNUSED_VARS(but, x, y);
  return false;
#endif
}

}  // namespace blender::ui
