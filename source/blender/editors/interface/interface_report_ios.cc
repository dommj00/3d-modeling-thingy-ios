/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * iPad: report pop-ups, see `interface_report_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>
#  include <cstring>

#  include "BLF_api.hh"

#  include "BKE_context.hh"

#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "ED_report_ios.hh"
#  include "UI_interface.hh"
#  include "UI_interface_c.hh"

#  include "WM_api.hh"

#  include "interface_report_ios.hh"

namespace blender {

/* The report that the last pop-up showed: the same text in the same memory. */
static const char *shown_message = nullptr;
static std::string shown_text;

bool ED_report_has_popup_ios(const char *message)
{
  return message && message == shown_message && shown_text == message;
}

namespace ui {

void report_popup_shown_ios(const char *message)
{
  shown_message = message;
  shown_text = message;
}

std::string report_wrap_ios(const bContext *C, const char *message)
{
  const uiStyle *style = style_get_dpi();
  fontstyle_set(&style->widget);
  /* Room for the icon and the edges of the pop-up. */
  const int window_width = WM_window_native_pixel_x(CTX_wm_window(C));
  const int width = std::max(int(UI_UNIT_X) * 4,
                             std::min(int(UI_UNIT_X) * 16, window_width - int(UI_UNIT_X) * 4));

  std::string wrapped;
  StringRef rest = message;
  while (true) {
    const int64_t end = rest.find('\n');
    const StringRef line = end == StringRef::not_found ? rest : rest.substr(0, end);
    for (const StringRef part : BLF_string_wrap(style->widget.uifont_id,
                                                line,
                                                width,
                                                BLFWrapMode::Typographical | BLFWrapMode::Path |
                                                    BLFWrapMode::HardLimit))
    {
      if (!wrapped.empty()) {
        wrapped += '\n';
      }
      wrapped += std::string(part);
    }
    if (end == StringRef::not_found) {
      break;
    }
    rest = rest.drop_prefix(end + 1);
  }
  return wrapped;
}

}  // namespace ui
}  // namespace blender

#endif /* OS_IOS */
