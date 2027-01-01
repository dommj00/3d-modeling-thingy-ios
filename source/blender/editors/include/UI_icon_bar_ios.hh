/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editorui
 *
 * iPad: places the icons of the top bar. The rule only has numbers, so it can be tested without a
 * window.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace blender {
struct ARegion;
}

namespace blender::ui {

namespace icon_bar_ios {

/** In interface units, which are 1.2375 points: 60 points. */
constexpr short HEIGHT_UNITS = 49;
/** In points on the screen. */
constexpr float ICON_SIZE = 24.0f;
constexpr float SLOT_HEIGHT = 44.0f;
/** All 19 icons fit next to each other when an 11 inch iPad is held upright. */
constexpr float SLOT_WIDTH_MIN = 43.0f;
constexpr float SLOT_WIDTH_MAX = 72.0f;

enum class SlotType {
  /** An icon. */
  Icon,
  /** A thin line between two groups, takes no space. */
  Line,
  /** Anything else, such as what an add-on puts in the bar. Keeps its width. */
  Other,
};

struct Slot {
  SlotType type = SlotType::Icon;
  /** The width of #SlotType::Other. The rest is the result, all in pixels. */
  int width = 0;
  int xmin = 0;
};

/**
 * Divides the bar over the icons, or goes on past its end if they don't fit: then it scrolls.
 * \return The width of all items.
 */
inline int place(std::vector<Slot> &items, const int bar_width, const float point)
{
  int slots_num = 0, others_width = 0;
  for (const Slot &item : items) {
    slots_num += item.type == SlotType::Icon;
    others_width += item.type == SlotType::Other ? item.width : 0;
  }
  const int slot = std::clamp((bar_width - others_width) / std::max(slots_num, 1),
                              int(std::lround(SLOT_WIDTH_MIN * point)),
                              int(std::lround(SLOT_WIDTH_MAX * point)));
  int x = 0;
  for (Slot &item : items) {
    if (item.type == SlotType::Line) {
      item.width = 2;
      item.xmin = x - 1;
      continue;
    }
    item.width = item.type == SlotType::Icon ? slot : item.width;
    item.xmin = x;
    x += item.width;
  }
  return x;
}

}  // namespace icon_bar_ios

/**
 * Moves the buttons in the bar to their place, after its layout.
 * \return The width of all of them.
 */
int icon_bar_place_ios(ARegion *region);

}  // namespace blender::ui
