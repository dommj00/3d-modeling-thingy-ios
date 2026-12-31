#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the real code that registers icons, with the list of pictures that the real build rule makes."""
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ElementTree

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
EDITORS = BLENDER / 'editors'
DATAFILES = EDITORS / 'datafiles'
SVG = REPOSITORY / 'release' / 'ios' / 'icons_svg'

PROGRAM = r'''
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "BLI_utildefines.hh"
#include "UI_resources.hh"
#include "interface_icons_ios.hh"
#include "pictures.inc"
#include "svg_icons.cc"

namespace blender {
struct ImBuf {
  std::string picture;
};
}
namespace blender::ui {
#include "types.inc"
static std::map<int, IconType> registered;
static void def_internal_icon(ImBuf *, int id, int, int, int, int type, int color)
{
  if (!registered.insert({id, {type, color}}).second) {
    printf("TWICE %d\n", id);
  }
}
static void init_internal_icons()
{
#include "register.inc"
}
#include "guard.inc"
  static ImBuf result;
  result.picture = blf_get_icon_svg(icon_id);
  return &result;
}
}

int main()
{
  using namespace blender;
  using namespace blender::ui;
  init_internal_icons();
  const struct {
    const char *name;
    int id;
  } names[] = {
#define DEF_ICON(name) {#name, ICON_##name},
#define DEF_ICON_VECTOR(name) {#name, ICON_##name},
#define DEF_ICON_COLOR(name) {#name, ICON_##name},
#define DEF_ICON_BLANK(name) {"BLANK_" #name, ICON_BLANK_##name},
#include "UI_icons.hh"
  };
  for (const auto &item : names) {
    const auto found = registered.find(item.id);
    const char *type = found == registered.end()                  ? "-" :
                       found->second.type == ICON_TYPE_SVG_COLOR ? "color" :
                       found->second.type == ICON_TYPE_SVG_MONO  ? "mono" :
                                                                   "other";
    const ImBuf *bitmap = svg_icon_bitmap(item.id, 20.0f, false);
    printf("%s %d %s %s %s\n",
           item.name,
           item.id,
           type,
           blf_get_icon_svg(item.id),
           bitmap ? bitmap->picture.c_str() : "-");
  }
}
'''


def cut(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin) + len(end)]


@unittest.skipUnless(platform.system() == 'Darwin' and shutil.which('cmake'), 'requires Xcode and CMake')
class IconTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ios, cls.desktop = cls.run_icons(1), cls.run_icons(0)

    @staticmethod
    def run_icons(is_ios):
        with tempfile.TemporaryDirectory(prefix='blender-icons-') as directory:
            root = Path(directory)
            rule = (DATAFILES / 'CMakeLists.txt').read_text(encoding='utf-8')
            begin = rule.index('    set(SVG_FILENAMES_NOEXT')
            end = rule.index('svg_icons.cc"', begin)
            (root / 'rule.cmake').write_text(
                'cmake_minimum_required(VERSION 3.10)\nfunction(data_to_c)\nendfunction()\n'
                'function(data_to_c_simple)\nendfunction()\n' +
                rule[begin:rule.index(')\n', end) + 2], encoding='utf-8')
            for name in ('svg_icons.h.in', 'svg_icons.cc.in'):
                shutil.copy(DATAFILES / name, root)
            subprocess.run(
                ['cmake', f'-DBLENDER_PLATFORM_ICONS_SVG_DIR={SVG if is_ios else ""}',
                 f'-DCMAKE_CURRENT_BINARY_DIR={root}', '-P', 'rule.cmake'],
                cwd=root, check=True, capture_output=True, text=True, timeout=120)
            pictures = re.findall(r'extern const char (datatoc_(\w+)_svg)\[\]', (root / 'svg_icons.h').read_text())
            (root / 'pictures.inc').write_text(
                ''.join(f'extern "C" const char {name}[] = "{picture}";\n' for name, picture in pictures))

            icons = (EDITORS / 'interface' / 'interface_icons.cc').read_text(encoding='utf-8')
            (root / 'types.inc').write_text(
                ''.join(re.findall(r'^#define ICON_TYPE_.*\n', icons, re.M)) +
                cut(icons, 'struct IconType {', '\n};\n') +
                cut(icons, 'static const IconType icontypes[] = {', '\n};\n'))
            function = cut(icons, 'static void init_internal_icons()', '\n}\n')
            (root / 'register.inc').write_text(cut(function, '  for (int x = ICON_NONE;', '\n  }\n'))
            (root / 'guard.inc').write_text(cut(icons, 'ImBuf *svg_icon_bitmap(', 'return nullptr;\n  }\n'))
            (root / 'as_target.hh').write_text(
                f'#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS {is_ios}\n')
            (root / 'icons.cc').write_text(PROGRAM)
            result = subprocess.run(
                ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-w', '-include', 'as_target.hh', '-I.',
                 *(f'-I{path}' for path in (
                     EDITORS / 'include', EDITORS / 'interface', BLENDER / 'blenlib', BLENDER / 'makesdna',
                     REPOSITORY / 'intern' / 'guardedalloc')),
                 'icons.cc', '-o', 'icons'], cwd=root, capture_output=True, text=True, timeout=120)
            if result.returncode:
                raise RuntimeError(result.stderr)
            text = subprocess.run([root / 'icons'], check=True, capture_output=True, text=True, timeout=30).stdout
        if 'TWICE' in text:
            raise RuntimeError(text)
        return {name: (int(number), *rest) for name, number, *rest in map(str.split, text.splitlines())}

    def test_every_icon_of_the_ipad_can_be_drawn(self):
        header = (EDITORS / 'include' / 'UI_icons_ios.hh').read_text(encoding='utf-8')
        listed = re.findall(r'^DEF_ICON(_COLOR)?\((\w+)\)$', header, re.M)
        self.assertGreaterEqual(len(listed), 222)
        for color, name in listed:
            with self.subTest(name):
                picture = name.lower()
                self.assertEqual(self.ios[name][1:], ('color' if color else 'mono', picture, picture))
                # An empty or broken file would be drawn as nothing.
                root = ElementTree.parse(SVG / f'{picture}.svg').getroot()
                self.assertGreater(float(root.get('width').removesuffix('px')), 0)
                self.assertGreater(len(list(root.iter())), 1)

    def test_other_icons_are_as_before(self):
        self.assertEqual({name for name in self.ios if name not in self.desktop},
                         {name for name in self.ios if name.startswith('IOS_')})
        for name, icon in self.desktop.items():
            self.assertEqual(self.ios[name], icon)
        # The icons of keys are registered somewhere else.
        self.assertEqual(self.ios['EVENT_A'][1], '-')
        self.assertEqual(self.ios['ADD'][1:], ('mono', 'add', 'add'))


if __name__ == '__main__':
    unittest.main()
