#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Draw a marked button of a menu with Blender's own steps, and look at the pixels around it.

The blue button has a see-through edge. It has to be mixed with the background of the menu, or the
3D viewport shows through there.
"""
import os
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

from test_menu_events_ios_runtime import BLENDER, cut

INTERFACE = BLENDER / 'editors' / 'interface'
DROPDOWN = Path(os.environ.get('IOS_DROPDOWN_SOURCE', INTERFACE / 'interface_dropdown_ios.cc'))

PROGRAM = r'''
#include <algorithm>
#include <cstdio>
#include <cstring>
using uchar = unsigned char;
struct rcti { int xmin, xmax, ymin, ymax; };
static float BLI_rcti_cent_y_fl(const rcti *r) { return (r->ymin + r->ymax) / 2.0f; }
enum { GPU_BLEND_NONE, GPU_BLEND_ALPHA };
static int blend = GPU_BLEND_NONE;
static void GPU_blend(int value) { blend = value; }
namespace gpu { struct Batch {}; }
static gpu::Batch batch_data;
static gpu::Batch *batch_roundbox_widget_get() { return &batch_data; }
enum { GPU_SHADER_2D_WIDGET_BASE, GPU_SHADER_2D_WIDGET_BASE_INST };
static void GPU_batch_program_set_builtin(gpu::Batch *, int) {}
static const float (*drawn)[4];
static void GPU_batch_uniform_4fv_array(gpu::Batch *, const char *, int, const float (*data)[4]) { drawn = data; }
static void GPU_batch_uniform_3fv(gpu::Batch *, const char *, const float *) {}
#define UI_ALPHA_CHECKER_DARK 100
#define UI_ALPHA_CHECKER_LIGHT 150
struct Vec4 { float r, g, b, a; };
struct WidgetBaseParameters { Vec4 edge, inner; float rest[40]; };
static_assert(sizeof(WidgetBaseParameters) == 48 * sizeof(float));

/* The edge and the middle of the button, in an image that is black and not see-through. */
static float edge_alpha = 1.0f, inner_alpha = 1.0f;
static void put(float &pixel, float alpha)
{
  /* The factors of `mtl_state.mm`. */
  pixel = blend == GPU_BLEND_NONE ? alpha : alpha + pixel * (1.0f - alpha);
}
static void draw_all(int num)
{
  const auto *params = reinterpret_cast<const WidgetBaseParameters *>(drawn);
  for (int i = 0; i < num; i++) {
    put(edge_alpha, params[i].edge.a);
    put(inner_alpha, params[i].inner.a);
  }
}
static void GPU_batch_draw(gpu::Batch *) { draw_all(1); }
static void GPU_batch_draw_instance_range(gpu::Batch *, int, int num) { draw_all(num); }

struct Tria { int type; float size; float center[2]; };
static void copy_v2_v2(float *, const float *) {}
struct WidgetParams : WidgetBaseParameters {
  int tria_type; float tria1_size, tria2_size, tria1_center[2], tria2_center[2];
};
struct WidgetBase { WidgetParams uniform_params; Tria tria1, tria2; };
void widgetbase_draw_cache_flush();
@WIDGETS@

struct Block { float aspect = 1.0f; };
struct Button { Block *block; };
static bool tool_is_stacked_ios(const Button *, const rcti *) { return false; }
#define UI_INV_SCALE_FAC 1.0f
#define ICON_DEFAULT_HEIGHT 16
#define ICON_CHECKMARK 1
#define UI_NO_ICON_OVERLAY_TEXT nullptr
static void icon_draw_ex(float, float, int, float, float, float, const uchar *, bool, void *)
{
  widgetbase_draw_cache_flush();
}
@TICK@

int main()
{
  Block block;
  Button but{&block};
  WidgetBase wtb{};
  wtb.uniform_params.edge = {0.2f, 0.2f, 0.2f, 0.0f};
  wtb.uniform_params.inner = {0.3f, 0.4f, 0.7f, 1.0f};
  rcti rect = {0, 200, 0, 40};
  const uchar color[4] = {255, 255, 255, 255};
  widgetbase_draw_cache_begin();
  WidgetBase *wtb_p = &wtb;
  { WidgetBase *wtb = wtb_p; @SEQUENCE@ }
  dropdown_tick_draw_ios(&but, color, &rect);
  widgetbase_draw_cache_end();
  std::printf("edge %.2f, middle %.2f\n", edge_alpha, inner_alpha);
  return edge_alpha == 1.0f && inner_alpha == 1.0f ? 0 : 1;
}
'''


class MenuTickDrawingTests(unittest.TestCase):
    @unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
    def test_nothing_shows_through_around_the_marked_button(self):
        widgets = (INTERFACE / 'interface_widgets.cc').read_text(encoding='utf-8')
        parts = cut(widgets, '#define MAX_WIDGET_BASE_BATCH', 'g_widget_base_batch = {{{{0}}}};\n')
        parts += ''.join(cut(widgets, start) for start in (
            'void widgetbase_draw_cache_flush()', 'void widgetbase_draw_cache_begin()',
            'void widgetbase_draw_cache_end()', 'static void draw_widgetbase_batch('))
        parts = parts.replace('BLI_assert', '(void)').replace('{{{{0}}}}', '{}')
        body = cut(widgets, 'static void widgetbase_draw(')
        sequence = cut(body, '    GPU_blend(GPU_BLEND_ALPHA);', 'GPU_blend(GPU_BLEND_NONE);\n')
        source = (PROGRAM.replace('@WIDGETS@', parts).replace('@SEQUENCE@', sequence)
                  .replace('@TICK@', cut(DROPDOWN.read_text(encoding='utf-8'), 'void dropdown_tick_draw_ios(')))
        with tempfile.TemporaryDirectory(prefix='blender-menu-tick-') as directory:
            file = Path(directory) / 'tick.cc'
            file.write_text(source, encoding='utf-8')
            result = subprocess.run(['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', str(file), '-o',
                                     str(file.with_suffix(''))], capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stderr)
            result = subprocess.run([str(file.with_suffix(''))], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, 'Not covered: ' + result.stdout)

    def test_an_icon_draws_what_waits_behind_it_first(self):
        # What `icon_draw_ex` stands for in the program.
        icons = (INTERFACE / 'interface_icons.cc').read_text(encoding='utf-8')
        body = cut(icons, 'static void icon_draw_size(')
        self.assertLess(body.index('widgetbase_draw_cache_flush();'), body.index('GPU_blend('))

    def test_icons_of_the_ipad_are_drawn_with_blending(self):
        found = 0
        for path in sorted(INTERFACE.glob('*_ios.cc')):
            text = path.read_text(encoding='utf-8')
            for match in re.finditer(r'\n +icon_draw_ex\(', text):
                found += 1
                before = re.findall(r'GPU_blend\((\w+)\)', text[:match.start()])
                self.assertTrue(before and before[-1] == 'GPU_BLEND_ALPHA', path.name)
        self.assertGreaterEqual(found, 3)


if __name__ == '__main__':
    unittest.main()
