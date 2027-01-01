/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Runs the real rules of the iPad Outliner and of the tab tiles' menus. The function that finds
 * the row under a tap is Blender's own, copied out of `outliner_utils.cc` by
 * `test_outliner_rows_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "DNA_listBase.h"

#include "BLI_listbase_iterator.hh"

#include "interface_popup_fit_ios.hh"
#include "outliner_rows_ios.hh"

using namespace blender;
using namespace blender::ed::outliner;

static std::string current;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

/* Default iPad scale. Two pixels are one point. */
constexpr float SCALE = 2.475f;
constexpr int UNIT = 49;
constexpr int SCROLLBAR = 24;
constexpr int PORTRAIT = 750;
constexpr int LANDSCAPE = 792;

/* Stand-ins for what the copied function uses. */
struct SpaceOutliner {};
struct TreeElement {
  TreeElement *next = nullptr, *prev = nullptr;
  ListBaseT<TreeElement> subtree = {nullptr, nullptr};
  int ys = 0;
  bool open = false;
};
static float scale = SCALE;
#define OL_ROW_HEIGHT row_height_ios(scale)
#define TREESTORE(te) (te)
#define TSELEM_OPEN(te, space) ((te)->open)
#include "find_item_at_y.inc"

static void case_rows()
{
  CHECK(row_height_ios(SCALE) == int(std::lround(36.0f / 1.2375f * SCALE)));
  for (float s = 0.5f; s < 5.0f; s += 0.01f) {
    CHECK(row_height_ios(s) >= 72);
    /* Whole pixels, and never lower than the interface's own row. */
    CHECK(row_height_ios(s) >= int(20 * s));
  }
}

static void place(TreeElement &te, int &y, std::vector<TreeElement *> &visible)
{
  te.ys = y;
  y -= OL_ROW_HEIGHT;
  visible.push_back(&te);
  for (TreeElement *sub = te.subtree.first(); sub; sub = sub->next) {
    if (te.open) {
      place(*sub, y, visible);
    }
    else {
      sub->ys = te.ys;
    }
  }
}

/** The row at the top, middle and end of a long list, wherever it is touched. */
static void case_hit()
{
  for (const float s : {1.0f, 2.0f, SCALE, 3.1f}) {
    scale = s;
    constexpr int num = 600;
    std::vector<TreeElement> items(num * 3);
    ListBaseT<TreeElement> tree = {nullptr, nullptr};
    const auto link = [](ListBaseT<TreeElement> &list, TreeElement &te) {
      te.prev = list.last();
      if (te.prev) {
        te.prev->next = &te;
      }
      else {
        list.first_ = &te;
      }
      list.last_ = &te;
    };
    for (int i = 0; i < num; i++) {
      TreeElement &parent = items[i * 3];
      parent.open = i % 3 != 0;
      items[i * 3 + 1].open = true;
      link(tree, parent);
      link(parent.subtree, items[i * 3 + 1]);
      link(items[i * 3 + 1].subtree, items[i * 3 + 2]);
    }
    std::vector<TreeElement *> visible;
    int y = -OL_ROW_HEIGHT - 2;
    const int top = y;
    for (TreeElement *te = tree.first(); te; te = te->next) {
      place(*te, y, visible);
    }
    const SpaceOutliner space;
    for (size_t i = 0; i < visible.size(); i++) {
      const int height = OL_ROW_HEIGHT;
      CHECK(visible[i]->ys == top - int(i) * height);
      for (const float offset : {0.0f, 1.0f, height * 0.5f, height - 1.0f, height - 0.01f}) {
        CHECK(outliner_find_item_at_y(&space, &tree, visible[i]->ys + offset) == visible[i]);
      }
    }
    /* Above the first and below the last row. */
    CHECK(outliner_find_item_at_y(&space, &tree, top + OL_ROW_HEIGHT) == nullptr);
    CHECK(outliner_find_item_at_y(&space, &tree, visible.back()->ys - 1.0f) == nullptr);
  }
}

static void case_columns()
{
  const auto width = [](const int region, const int num) {
    return column_width_ios(region, num, SCROLLBAR, UNIT, SCALE);
  };
  for (const int region : {PORTRAIT, LANDSCAPE}) {
    for (int num = 1; num <= 3; num++) {
      CHECK(width(region, num) >= 72);
    }
    for (int num = 1; num <= 9; num++) {
      CHECK(width(region, num) >= UNIT);
      CHECK(num == 1 || width(region, num) <= width(region, num - 1));
    }
    /* What is left for the indent, icon and name on the row with the three dots. */
    const int menu = units_to_pixels_ios(MENU_BUTTON_WIDTH_UNITS_IOS, SCALE);
    CHECK(region - SCROLLBAR - 3 * width(region, 3) - menu >= 2 * 200);
    CHECK(region - SCROLLBAR - 8 * width(region, 8) - menu >= 2 * 105);
  }
  /* Not drawn yet, no columns, and an editor without room. */
  CHECK(width(0, 3) == UNIT);
  CHECK(width(PORTRAIT, 0) >= 72);
  CHECK(width(PORTRAIT, -1) >= 72);
  CHECK(width(100, 5) == UNIT);
}

static void case_header()
{
  for (int extra = 0; extra < 4; extra++) {
    HeaderInputIOS input;
    input.ui_scale = SCALE;
    input.has_search = extra & 1;
    input.has_mode_controls = extra & 2;
    const int full = 1 + int(input.has_search) + int(input.has_mode_controls);

    /* The panel's list on both orientations of an 11-inch iPad. */
    for (const int height : {500, 900}) {
      input.area_height = height * 2;
      CHECK(header_rows_ios(input) == full);
    }

    /* Make the editor slowly shorter, then taller again, with some shaking at every height. */
    int changes = 0;
    input.was_multi_row = true;
    int rows = full;
    const auto step = [&](const int height) {
      for (const int shake : {0, 1, -1, 2, 0}) {
        input.area_height = height + shake;
        const int now = header_rows_ios(input);
        CHECK(now == 1 || now == full);
        CHECK(now == 1 || height + shake - header_height_ios(now, SCALE) >=
                              3 * row_height_ios(SCALE) - 3);
        changes += now != rows;
        rows = now;
        input.was_multi_row = now > 1;
      }
    };
    for (int height = 1000; height > 0; height--) {
      step(height);
    }
    CHECK(rows == 1);
    CHECK(changes == (full > 1));
    for (int height = 0; height < 1000; height++) {
      step(height);
    }
    CHECK(rows == full);
    CHECK(changes == 2 * (full > 1));
  }
  CHECK(header_height_ios(2, SCALE) == 2 * 79);
}

/** Blocks of any height at any place end up on screen, those that fit already stay. */
static void case_popup()
{
  constexpr float low = 10, high = 1600;
  for (float size = 50; size <= high - low; size += 77) {
    for (float ymin = -900; ymin < 2000; ymin += 13) {
      const float offset = ui::popup_fit_offset_ios(ymin, ymin + size, low, high);
      CHECK(ymin + offset >= low && ymin + size + offset <= high);
      if (ymin >= low && ymin + size <= high) {
        CHECK(offset == 0.0f);
      }
    }
  }
  /* Taller than the screen: the start is visible, the rest scrolls. */
  CHECK(ui::popup_fit_offset_ios(0, 3000, low, high) == high - 3000);
  CHECK(ui::popup_fit_offset_ios(-2000, 1000, low, high) == high - 1000);
}

int main(int /*argc*/, char **argv)
{
  current = argv[1];
  if (current == "rows") {
    case_rows();
  }
  else if (current == "hit") {
    case_hit();
  }
  else if (current == "columns") {
    case_columns();
  }
  else if (current == "header") {
    case_header();
  }
  else if (current == "popup") {
    case_popup();
  }
  else {
    return 1;
  }
  printf("PASS: %s\n", current.c_str());
  return 0;
}
