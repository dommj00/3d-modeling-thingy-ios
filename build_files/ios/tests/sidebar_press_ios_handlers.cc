/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "interface_handlers.cc"
namespace blender {
int test_region_handler(bContext *C, const wmEvent *event)
{
  return ui::region_handler(C, event, nullptr);
}
}
