/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edrend
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <cstring>

#  include "BLT_translation.hh"

#  include "DNA_material_types.h"
#  include "DNA_screen_types.h"
#  include "DNA_vec_types.h"

#  include "BKE_main.hh"
#  include "BKE_preview_image.hh"

#  include "IMB_colormanagement.hh"

#  include "UI_interface_c.hh"
#  include "UI_resources.hh"

#  include "ED_preview_ios.hh"

#  include "render_preview_failed_ios.hh"
#  include "render_preview_ios.hh"

namespace blender {

static preview_ios::FailedThumbnails failed_thumbnails;
static preview_ios::FailedLargePreviews failed_large;

bool preview_dot_ios(const Main *bmain,
                     const ID *id,
                     const PreviewImage *prv_img,
                     const eIconSizes icon_size)
{
  if (id == nullptr || GS(id->name) != ID_MA || prv_img->rect[icon_size] == nullptr ||
      !failed_thumbnails.contains(id->session_uid, BKE_main_blendfile_path(bmain), id->name))
  {
    return false;
  }
  const Material *ma = reinterpret_cast<const Material *>(id);
  const float linear[3] = {ma->r, ma->g, ma->b};
  float color[3];
  IMB_colormanagement_scene_linear_to_srgb_v3(color, linear);
  preview_ios::draw_dot(
      prv_img->rect[icon_size], prv_img->w[icon_size], prv_img->h[icon_size], color);
  return true;
}

void preview_thumbnail_failed_ios(const Main *bmain,
                                  const ID *id,
                                  const PreviewImage *prv_img,
                                  const eIconSizes icon_size)
{
  failed_thumbnails.add(id->session_uid, BKE_main_blendfile_path(bmain), id->name);
  if (!preview_dot_ios(bmain, id, prv_img, icon_size) && prv_img->rect[icon_size]) {
    /* Not a material. Nothing is better than what is left of the render. */
    memset(prv_img->rect[icon_size],
           0,
           sizeof(uint) * size_t(prv_img->w[icon_size]) * prv_img->h[icon_size]);
  }
}

void preview_large_failed_ios(const ID *id)
{
  failed_large.add(id->session_uid);
}

bool preview_large_message_ios(const ID *id, uiPreview *ui_preview, const rcti *rect)
{
  switch (failed_large.draw(id->session_uid)) {
    case preview_ios::LargePreview::Normal:
      return false;
    case preview_ios::LargePreview::Retry:
      ui_preview->tag |= UI_PREVIEW_TAG_DIRTY;
      return false;
    case preview_ios::LargePreview::Message:
      break;
  }
  uchar color[4];
  ui::theme::get_color_4ubv(TH_TEXT, color);
  ui::fontstyle_draw_multiline_clipped(
      &ui::style_get()->widget,
      rect,
      RPT_("The preview could not be rendered. Close and open this panel to try again."),
      color,
      ui::UI_STYLE_TEXT_CENTER);
  ui_preview->tag &= ~UI_PREVIEW_TAG_DIRTY;
  return true;
}

void ED_preview_panel_opened_ios(const char *panel_idname)
{
  if (strstr(panel_idname, "_PT_preview")) {
    failed_large.panel_opened();
  }
}

}  // namespace blender

#endif
