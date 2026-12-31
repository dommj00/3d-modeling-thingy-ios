#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the real rule for the places of the iPad's icon bar, and check its hooks."""
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

EDITORS = Path(__file__).resolve().parents[3] / 'source/blender/editors'


class IconBarSourceTests(unittest.TestCase):
    def read(self, path):
        return (EDITORS / path).read_text(encoding='utf-8')

    def test_desktop_does_not_get_the_bar(self):
        """Everything but hooks that do nothing on other platforms is inside `#if OS_IOS`."""
        hooks = {'space_topbar/space_topbar.cc': 3, 'space_view3d/space_view3d.cc': 2, 'screen/screen_edit.cc': 1}
        for path, number in hooks.items():
            text = self.read(path)
            blocks = re.findall(r'^#if OS_IOS\n(.*?)^#(?:else|endif)', text, re.M | re.S)
            inside = '\n'.join(blocks)
            names = re.findall(r'\b(?:ED_icon_bar|ED_view3d|topbar_workspaces)_\w*_ios\b(?=[;(])', text)
            self.assertGreaterEqual(len(blocks), number, path)
            self.assertEqual([name for name in names if name not in inside], [], path)

    def test_saved_sizes_of_the_top_bar_stay_as_on_the_desktop(self):
        text = self.read('screen/screen_edit.cc')
        self.assertIn('GLOBAL_AREA_ALIGN_TOP, &rect, size_cur, size, size)', text)
        area = self.read('screen/area.cc')
        self.assertRegex(area, r'if \(icon_bar_height > 0\) \{\n    region->sizey = saved_size\[1\];')

    def test_redraws_for_everything_the_desktop_bar_does(self):
        text = self.read('space_topbar/space_topbar.cc')
        desktop = text[text.index('static void topbar_header_listener('):]
        desktop = set(re.findall(r'\b(?:NC|ND)_\w+', desktop[:desktop.index('\n}\n')]))
        text = self.read('screen/screen_icon_bar_ios.cc')
        bar = text[text.index('void ED_icon_bar_region_listener_ios('):]
        self.assertGreater(len(desktop), 6)
        self.assertLessEqual(desktop, set(re.findall(r'\b(?:NC|ND)_\w+', bar[:bar.index('\n}\n')])))

    def test_only_touches_that_nothing_used_choose_a_viewport(self):
        text = (EDITORS.parent / 'windowmanager/intern/wm_event_system.cc').read_text(encoding='utf-8')
        hook = text.index('ED_view_target_event_ios(C, &win, event)')
        self.assertEqual(text.count('ED_view_target_event_ios('), 1)
        modal = text.rindex('&win.runtime->modalhandlers)', 0, hook)
        self.assertLess(text.index('if ((action & WM_HANDLER_BREAK) == 0) {', modal), hook)


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class IconBarRuntimeTests(unittest.TestCase):
    def test_places(self):
        with tempfile.TemporaryDirectory(prefix='blender-icon-bar-runtime-') as directory:
            executable = Path(directory) / 'icon-bar-runtime'
            result = subprocess.run(
                ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-Wall', '-Wextra', '-Werror',
                 '-fsanitize=address,undefined', '-fno-sanitize-recover=all', f'-I{EDITORS / "include"}',
                 str(Path(__file__).with_name('icon_bar_runtime.cc')), '-o', str(executable)],
                capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
