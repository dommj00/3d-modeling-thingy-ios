/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spoutliner
 *
 * iPad: the Outliner's header with the title and buttons in the first row, search in the second,
 * and the controls of some display modes in a third. What is in each row is defined in
 * `space_outliner_ios.py`. A short editor has everything in a single row that scrolls sideways.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"
#  include "BLI_string.hh"

#  include "BKE_context.hh"
#  include "BKE_screen.hh"

#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"

#  include "ED_outliner.hh"
#  include "ED_outliner_ios.hh"
#  include "ED_screen.hh"

#  include "UI_header_ios.hh"
#  include "UI_interface_c.hh"
#  include "UI_interface_layout.hh"
#  include "UI_view2d.hh"

#  include "outliner_intern.hh"
#  include "outliner_rows_draw_ios.hh"

namespace blender {

using namespace ed::outliner;

static const char *TITLE_MENU = "OUTLINER_MT_ios_display_mode";
static const char *HEADER_MAIN = "OUTLINER_HT_header";
static const char *HEADER_SEARCH = "OUTLINER_HT_ios_search";
static const char *HEADER_MODE = "OUTLINER_HT_ios_mode_controls";

/** Icon buttons are made wider to match their height. */
constexpr float BUTTON_SCALE_X = 1.4f;
/** Free space above and below the buttons of a row. */
constexpr float ROW_MARGIN_UNITS = 2.0f;

/** Keep in sync with `_has_mode_controls` in `space_outliner_ios.py`. */
static bool has_mode_controls(const SpaceOutliner *space_outliner)
{
  return ELEM(space_outliner->outlinevis,
              SO_SEQUENCE,
              SO_LIBRARIES,
              SO_DATA_API,
              SO_ID_ORPHANS,
              SO_OVERRIDES_LIBRARY);
}

static int header_rows_for_area(const ScrArea *area, const SpaceOutliner *space_outliner)
{
  HeaderInputIOS input;
  input.area_height = BLI_rcti_size_y(&area->totrct) + 1;
  input.has_search = ED_outliner_support_searching(space_outliner);
  input.has_mode_controls = has_mode_controls(space_outliner);
  input.was_multi_row = space_outliner->runtime->header_rows_ios > 1;
  input.ui_scale = UI_SCALE_FAC;
  return header_rows_ios(input);
}

int ED_outliner_header_height_ios(const ScrArea *area, const ARegion *region)
{
  if (area->spacetype != SPACE_OUTLINER || region->regiontype != RGN_TYPE_HEADER) {
    return 0;
  }
  SpaceOutliner *space_outliner = area->spacedata.first_as<SpaceOutliner>();
  if (space_outliner == nullptr || space_outliner->spacetype != SPACE_OUTLINER ||
      space_outliner->runtime == nullptr)
  {
    return 0;
  }
  const int rows = header_rows_for_area(area, space_outliner);
  space_outliner->runtime->header_rows_ios = rows;
  return (rows > 1) ? header_height_ios(rows, UI_SCALE_FAC) : 0;
}

namespace ed::outliner {

void outliner_header_region_layout_ios(const bContext *C, ARegion *region)
{
  /* Another display mode can need another number of rows. The regions are placed again before
   * anything is drawn. */
  ScrArea *area = CTX_wm_area(C);
  const SpaceOutliner *space_outliner = CTX_wm_space_outliner(C);
  if (header_rows_for_area(area, space_outliner) != space_outliner->runtime->header_rows_ios) {
    ED_area_tag_region_size_update(area, region);
  }
}

/** \return The right edge of the row. */
static int header_row_layout(const bContext *C,
                             ARegion *region,
                             const char *idname,
                             const rcti &rect,
                             const bool full_width)
{
  HeaderType *header_type = nullptr;
  for (HeaderType &type : region->runtime->type->headertypes) {
    if (STREQ(type.idname, idname)) {
      header_type = &type;
      break;
    }
  }
  if (header_type == nullptr || header_type->draw == nullptr ||
      (header_type->poll && !header_type->poll(C, header_type)))
  {
    return 0;
  }

  const int height = BLI_rcti_size_y(&rect);
  ui::Block *block = block_begin(C, region, idname, ui::EmbossType::Emboss);
  ui::Layout &layout = ui::block_layout(
      block,
      full_width ? ui::LayoutDirection::Vertical : ui::LayoutDirection::Horizontal,
      full_width ? ui::LayoutType::Panel : ui::LayoutType::Header,
      rect.xmin,
      rect.ymax,
      full_width ? BLI_rcti_size_x(&rect) : height,
      full_width ? 0 : 1,
      0,
      ui::style_get_dpi());
  const float scale = float(height) / UI_UNIT_Y;
  if (scale != 1.0f) {
    layout.scale_y_set(scale);
  }
  if (!full_width && scale > 1.0f) {
    layout.scale_x_set(BUTTON_SCALE_X);
  }

  Header header = {nullptr};
  header.type = header_type;
  header.layout = &layout;
  header_type->draw(C, &header);
  const int right = ui::block_layout_resolve(block).x;
  ui::header_title_button_ios(block, TITLE_MENU);
  block_end(C, block);
  return right;
}

void outliner_header_region_draw_ios(const bContext *C, ARegion *region)
{
  const SpaceOutliner *space_outliner = CTX_wm_space_outliner(C);
  const int rows = std::max(space_outliner->runtime->header_rows_ios, 1);
  const int offset = int(UI_HEADER_OFFSET);

  ui::view2d_view_ortho(&region->v2d);
  int right = 0;
  if (rows == 1) {
    const int height = std::min(int(UI_UNIT_Y), int(region->winy - 2 * UI_SCALE_FAC));
    const int bottom = (region->winy - height) / 2;
    right = header_row_layout(
        C, region, HEADER_MAIN, {offset, region->winx - offset, bottom, bottom + height}, false);
  }
  else {
    const int row_height = region->winy / rows;
    const int margin = units_to_pixels_ios(ROW_MARGIN_UNITS, UI_SCALE_FAC);
    int row = 0;
    const auto next_row = [&]() {
      const int top = region->winy - row_height * row++;
      return rcti{offset, region->winx - offset, top - row_height + margin, top - margin};
    };
    right = header_row_layout(C, region, HEADER_MAIN, next_row(), false);
    if (ED_outliner_support_searching(space_outliner)) {
      header_row_layout(C, region, HEADER_SEARCH, next_row(), true);
    }
    if (has_mode_controls(space_outliner)) {
      right = std::max(right, header_row_layout(C, region, HEADER_MODE, next_row(), false));
    }
  }
  ui::view2d_totRect_set(&region->v2d, right + offset, region->winy);
  ui::view2d_view_restore(C);

  ED_region_header_draw(C, region);
}

}  // namespace ed::outliner
}  // namespace blender

#endif /* OS_IOS */
