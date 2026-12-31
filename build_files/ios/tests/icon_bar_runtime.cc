/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* The real rule for the places of the icons. See `test_icon_bar_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <string>

#include "UI_icon_bar_ios.hh"

using namespace blender::ui::icon_bar_ios;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: line %d: %s\n", __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

/* Layers, then the groups as approved. */
static std::vector<Slot> bar()
{
  std::vector<Slot> slots;
  for (const char c : std::string("iiiiii|iiiii|iiiii|iii")) {
    slots.push_back({c == '|' ? SlotType::Line : SlotType::Icon, 50});
  }
  return slots;
}

static void check_order(const std::vector<Slot> &slots)
{
  int x = 0;
  for (const Slot &slot : slots) {
    if (slot.type == SlotType::Line) {
      CHECK(slot.xmin <= x && slot.xmin + slot.width >= x);
      continue;
    }
    CHECK(slot.xmin == x);
    x += slot.width;
  }
}

int main()
{
  /* Pixels in a point, as it comes out of the interface scale. */
  const float point = 2.475f / 1.2375f;

  /* 11 inch, upright: everything fits, and a finger can hit it. */
  std::vector<Slot> slots = bar();
  int width = place(slots, 1640, point);
  CHECK(width <= 1640 && slots[0].width == 86);
  check_order(slots);

  /* On its side, and 13 inch: spread out over the bar. */
  for (const int bar_width : {2360, 2048, 2732}) {
    slots = bar();
    width = place(slots, bar_width, point);
    CHECK(width <= bar_width && width > bar_width - 19 && slots[0].width > 86);
    check_order(slots);
  }

  /* iPad mini, or next to another app: not smaller, but longer than the bar. */
  for (const int bar_width : {1488, 640, 1}) {
    slots = bar();
    CHECK(place(slots, bar_width, point) == 19 * 86);
    check_order(slots);
  }

  /* Text of an add-on keeps its width, the icons get the rest. */
  slots = bar();
  slots.push_back({SlotType::Other, 300});
  width = place(slots, 2360, point);
  CHECK(slots.back().width == 300 && width <= 2360);
  check_order(slots);

  /* Nothing at all. */
  slots.clear();
  CHECK(place(slots, 1640, point) == 0);

  /* 60 points. */
  CHECK(std::abs(HEIGHT_UNITS * 1.2375f - 60.0f) < 1.0f);
  printf("PASS\n");
  return 0;
}
