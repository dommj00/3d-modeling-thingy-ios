/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Runs the real rules of the Properties editor's tab grid. See `test_tabs_grid_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <string>

#include "buttons_tabs_grid_ios.hh"

using namespace blender;
using namespace blender::ed::buttons;

static std::string current;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

void _BLI_assert_print_pos(const char *file, int line, const char * /*function*/, const char *id)
{
  printf("FAIL: %s: assert %s:%d: %s\n", current.c_str(), file, line, id);
  exit(1);
}
void _BLI_assert_print_backtrace() {}

/* Default iPad scale. Two pixels are one point. */
constexpr float SCALE = 2.475f;
/* "Bone Constraints" in Blender's font at normal text size: measured at 11, now 11.31. */
constexpr int LONGEST_NAME = 215;
constexpr int HEADER = 64;
constexpr int SEPARATOR = -1;

struct Panel {
  const char *name;
  int width, height;
};
/* Properties editor below the object list on an 11-inch iPad. */
static const Panel panels[] = {{"landscape", 792, 1300}, {"portrait", 750, 1750}};
static const int tab_counts[] = {0, 1, 4, 5, 14, 15, 21};

static TabsGridInput input_for(const Panel &panel, const int tabs, const bool was_grid = false)
{
  TabsGridInput input;
  input.area_width = panel.width;
  input.area_height = panel.height;
  input.header_height = HEADER;
  input.cells_num = tabs + 1;
  input.name_width = LONGEST_NAME;
  input.ui_scale = SCALE;
  input.was_grid = was_grid;
  return input;
}

static void check_valid(const TabsGridInput &input, const TabsGrid &grid)
{
  CHECK(grid.rows >= 1);
  CHECK(grid.region_height > 0);
  CHECK(grid.region_height <= grid.content_height);
  CHECK(grid.region_height >= grid.gap + grid.tile_height);
  CHECK(grid.region_height <= input.area_height * TABS_GRID_HEIGHT_FACTOR_ALL);
  CHECK(input.area_height - input.header_height - grid.region_height >=
        int(TABS_GRID_SETTINGS_MIN_UNITS * input.ui_scale));
  /* The longest name fits. */
  CHECK(grid.text_scale * input.name_width <= grid.tile_width);
  for (int cell = 0; cell < input.cells_num; cell++) {
    const TabsGridTile tile = tabs_grid_tile(grid, cell);
    CHECK(tile.left >= grid.gap && tile.right <= input.area_width - grid.gap);
    CHECK(tile.top >= grid.gap && tile.bottom <= grid.content_height - grid.gap);
    CHECK(tile.right - tile.left == grid.tile_width);
    CHECK(tile.bottom - tile.top == grid.tile_height);
    if (cell % TABS_GRID_COLUMNS) {
      const TabsGridTile previous = tabs_grid_tile(grid, cell - 1);
      CHECK(tile.left - previous.right == grid.gap && tile.top == previous.top);
    }
    else if (cell) {
      CHECK(tile.left == tabs_grid_tile(grid, 0).left);
      CHECK(tile.top - tabs_grid_tile(grid, cell - 1).bottom == grid.gap);
    }
  }
}

static void test_sizes()
{
  const int expected_rows[] = {1, 1, 2, 2, 4, 4, 6};
  for (const Panel &panel : panels) {
    for (int i = 0; i < 7; i++) {
      const TabsGridInput input = input_for(panel, tab_counts[i]);
      const TabsGrid grid = tabs_grid_calc(input);
      CHECK(grid.use_grid);
      CHECK(grid.rows == expected_rows[i]);
      check_valid(input, grid);
      /* About 52 points high, never less than 44, and 4 points apart. */
      CHECK(grid.tile_height == 104 && grid.tile_height >= 88 && grid.gap == 8);
      /* Everything is visible at normal sizes. */
      CHECK(grid.region_height == grid.content_height);
      /* 11 points, or almost: a bit less in portrait, so the longest name fits. */
      CHECK(grid.text_scale * 14.0f <= 11.001f && grid.text_scale * 14.0f >= 10.8f);
    }
  }
}

static void test_width()
{
  /* Going narrower and wider again: one change each way, at different widths. */
  bool was_grid = true;
  int changes = 0, to_column = 0, to_grid = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int step = 0; step <= 700; step++) {
      TabsGridInput input = input_for({"", pass ? 100 + step : 800 - step, 1300}, 15, was_grid);
      const TabsGrid grid = tabs_grid_calc(input);
      if (grid.use_grid) {
        check_valid(input, grid);
      }
      if (grid.use_grid != was_grid) {
        changes++;
        (was_grid ? to_column : to_grid) = input.area_width;
      }
      was_grid = grid.use_grid;
      /* Asking again gives the same answer, so there is no refresh loop. */
      input.was_grid = was_grid;
      const TabsGrid again = tabs_grid_calc(input);
      CHECK(again.use_grid == was_grid && again.region_height == grid.region_height);
    }
  }
  CHECK(changes == 2);
  CHECK(to_grid - to_column >= 10);
  CHECK(to_grid < 750);
}

static void test_height()
{
  bool any_scrolls = false, any_column = false;
  for (int tabs : tab_counts) {
    bool was_grid = true;
    int changes = 0;
    /* Shorter, then taller again. */
    for (int step = 0; step < 4000; step++) {
      const int height = step < 2000 ? 2000 - step : step - 1999;
      TabsGridInput input = input_for({"", 750, height}, tabs, was_grid);
      const TabsGrid grid = tabs_grid_calc(input);
      if (grid.use_grid) {
        check_valid(input, grid);
        if (grid.region_height < grid.content_height) {
          any_scrolls = true;
          /* Part of a row is visible, so it is clear that there is more. */
          const int rest = (grid.region_height - grid.gap) % (grid.tile_height + grid.gap);
          CHECK(rest > 20 && rest < grid.tile_height - 20);
        }
      }
      else {
        any_column = true;
      }
      input.was_grid = grid.use_grid;
      const TabsGrid again = tabs_grid_calc(input);
      CHECK(again.use_grid == grid.use_grid && again.region_height == grid.region_height);
      changes += grid.use_grid != was_grid;
      was_grid = grid.use_grid;
    }
    CHECK(changes == 2);
  }
  CHECK(any_scrolls && any_column);
  /* Nonsense sizes. */
  CHECK(!tabs_grid_calc(TabsGridInput{}).use_grid);
  CHECK(!tabs_grid_calc(input_for({"", 1, 1}, 21)).use_grid);
}

static void test_scroll()
{
  const TabsGridInput input = input_for({"", 750, 700}, 21);
  const TabsGrid grid = tabs_grid_calc(input);
  CHECK(grid.use_grid && grid.region_height < grid.content_height);
  const int view = grid.region_height;
  const int last = grid.content_height - view;
  for (int start = 0; start <= last; start += 7) {
    for (int cell = 0; cell < input.cells_num; cell++) {
      const int scroll = tabs_grid_scroll_to_cell(grid, view, start, cell);
      const TabsGridTile tile = tabs_grid_tile(grid, cell);
      CHECK(scroll >= 0 && scroll <= last);
      CHECK(tile.top >= scroll && tile.bottom <= scroll + view);
      const TabsGridTile &t = tile;
      if (t.top - grid.gap >= start && t.bottom + grid.gap <= start + view) {
        /* Already visible, so nothing moves. */
        CHECK(scroll == start);
      }
    }
  }
  CHECK(tabs_grid_scroll_clamp(grid, view, -50) == 0);
  CHECK(tabs_grid_scroll_clamp(grid, view, 100000) == last);
  CHECK(tabs_grid_scroll_clamp(grid, grid.content_height + 10, 50) == 0);
}

static void test_mapping()
{
  /* Search results are numbered with the separators included. */
  const Vector<int> tabs = {7, SEPARATOR, 0, 1, SEPARATOR, 5, 4, 3, SEPARATOR};
  const Vector<bool> found = {false, false, true, false, false, false, true, false, false};
  const Vector<TabsGridCell> cells = tabs_grid_cells(tabs, SEPARATOR);
  const int values[] = {7, 0, 1, 5, 4, 3}, indices[] = {0, 2, 3, 5, 6, 7};
  CHECK(cells.size() == 6);
  for (const int i : cells.index_range()) {
    CHECK(cells[i].value == values[i] && cells[i].list_index == indices[i]);
    CHECK(tabs[cells[i].list_index] == cells[i].value);
    CHECK(found[cells[i].list_index] == ELEM(cells[i].value, 0, 4));
    CHECK(tabs_grid_cell_find(cells, values[i]) == int(i));
  }
  CHECK(!tabs_grid_cell_find(cells, 99));
  CHECK(tabs_grid_cells({}, SEPARATOR).is_empty());
  CHECK(tabs_grid_cells(Vector<int>{SEPARATOR}, SEPARATOR).is_empty());

  for (const int count : tab_counts) {
    Vector<int> list;
    for (int i = 0; i < count; i++) {
      if (i && i % 3 == 0) {
        list.append(SEPARATOR);
      }
      list.append(i);
    }
    const Vector<TabsGridCell> many = tabs_grid_cells(list, SEPARATOR);
    CHECK(many.size() == count);
    for (const int i : many.index_range()) {
      CHECK(many[i].value == i && list[many[i].list_index] == i);
    }
  }
}

int main(int argc, char **argv)
{
  current = argc > 1 ? argv[1] : "";
  if (current == "sizes") {
    test_sizes();
  }
  else if (current == "width") {
    test_width();
  }
  else if (current == "height") {
    test_height();
  }
  else if (current == "scroll") {
    test_scroll();
  }
  else if (current == "mapping") {
    test_mapping();
  }
  else if (current == "print") {
    /* The computed tiles, for looking at the grid. */
    const TabsGrid grid = tabs_grid_calc(
        input_for({"", atoi(argv[2]), atoi(argv[3])}, atoi(argv[4])));
    printf("%d %d %f\n", grid.region_height, grid.content_height, grid.text_scale);
    for (int cell = 0; cell <= atoi(argv[4]); cell++) {
      const TabsGridTile tile = tabs_grid_tile(grid, cell);
      printf("%d %d %d %d\n", tile.left, tile.top, tile.right, tile.bottom);
    }
    return 0;
  }
  else {
    printf("FAIL: unknown case\n");
    return 1;
  }
  printf("PASS: %s\n", current.c_str());
  return 0;
}
