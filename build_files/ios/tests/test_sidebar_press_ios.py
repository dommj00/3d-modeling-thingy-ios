#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Press the iPad sidebar, toolbar and arrows through Blender's real handlers, with memory checkers.

Only what draws on the GPU or looks things up in the rest of Blender is stubbed: the functions in
`sidebar_press_ios_quiet.txt` do nothing and return zero, any other one that is missing fails the
case with its name.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import platform
import re
import subprocess
import tempfile
import unittest

from test_swipe_ios_runtime import write_missing

TESTS = Path(__file__).resolve().parent
REPOSITORY = TESTS.parents[2]
BLENDER = REPOSITORY / 'source' / 'blender'
EDITORS = BLENDER / 'editors'
GUARDED = REPOSITORY / 'intern' / 'guardedalloc'
INTERFACE = ('interface.cc', 'interface_panel.cc', 'interface_layout.cc', 'interface_query.cc',
             'interface_utils.cc', 'interface_tabs_ios.cc', 'view2d/view2d.cc', 'interface_button_group.cc',
             'interface_align.cc')
BLENLIB = (r'(rct|listbase|string|string_utf8|string_utils|string_ref|BLI_memarena|BLI_ghash|BLI_ghash_utils|'
           r'BLI_linklist|BLI_mempool|math_vector|math_color|math_base|math_vector_inline|hash_mm2a)\.(c|cc)$')
SANITIZE = ('-fsanitize=address,undefined', '-fno-sanitize=alignment', '-fno-sanitize=vptr',
            '-fno-sanitize-recover=all')


def quieten(path, patterns):
    """Stubs matching a pattern return zero instead of failing."""
    blocks = re.split(r'(?=^\.globl )', path.read_text(encoding='utf-8'), flags=re.M)
    tail = ''
    if '.cstring' in blocks[-1]:
        blocks[-1], tail = blocks[-1].split('.cstring', 1)
        tail = '.cstring' + tail
    names = [block.split()[1] for block in blocks if block.startswith('.globl')]
    plain = subprocess.run(['xcrun', 'c++filt'], input='\n'.join(names), capture_output=True, text=True,
                           check=True).stdout.split('\n')
    quiet = {name for name, full in zip(names, plain) if any(re.search(p, full) for p in patterns)}
    out = []
    for block in blocks:
        if block.startswith('.globl') and block.split()[1] in quiet:
            name = block.split()[1]
            block = f'.globl {name}\n.p2align 2\n{name}:\nmov x0, #0\nfmov d0, xzr\nret\n'
        out.append(block)
    path.write_text(''.join(out) + tail, encoding='utf-8')


def fmt_include():
    """The `fmt` headers are a dependency of the build, not a part of the checkout."""
    roots = [os.environ.get('BLENDER_IOS_ROOT'), '/Users/Shared/blender-ios', REPOSITORY.parent / 'build']
    for root in filter(None, roots):
        for include in Path(root).glob('*/deps-install/fmt/include'):
            return include
    return None


def run(command):
    result = subprocess.run(command, capture_output=True, text=True, timeout=600)
    if result.returncode:
        raise RuntimeError(result.stdout[-4000:] + result.stderr[:4000])


def write_rna_names(path, sources):
    """The generated RNA header only exists in a build: declare what these files name."""
    named, props = set(), {'rna_ID_name', 'rna_Object_active_shape_key_index'}
    for source in sources:
        text = source.read_text(encoding='utf-8')
        named |= set(re.findall(r'\bRNA_([A-Z][A-Za-z0-9]*)\b', text))
        props |= set(re.findall(r'\b(rna_[A-Z][A-Za-z0-9]*_[a-z_]+)\b', text))
        for struct, prop in re.findall(
                r'WM_msg_(?:subscribe|publish)_rna_prop\(\s*[^,]+,[^,]+,[^,]+,\s*(\w+),\s*(\w+)', text):
            named.add(struct)
            props.add(f'rna_{struct}_{prop}')
    path.write_text('#pragma once\nnamespace blender {\n' +
                    ''.join(f'extern struct StructRNA *RNA_{name};\n' for name in sorted(named)) +
                    ''.join(f'extern struct PropertyRNA {name};\n' for name in sorted(props)) + '}\n',
                    encoding='utf-8')


@unittest.skipUnless(platform.system() == 'Darwin' and platform.machine() == 'arm64',
                     'requires the Xcode compiler on Apple silicon')
@unittest.skipUnless(fmt_include(), 'requires the built dependencies, see BLENDER_IOS_ROOT')
class SidebarPressTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-sidebar-press-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)

        screen = EDITORS / 'screen'
        interface = EDITORS / 'interface'
        sources = [TESTS / 'sidebar_press_ios_runtime.cc', TESTS / 'sidebar_press_ios_handlers.cc',
                   TESTS / 'sidebar_press_ios_ops.cc', screen / 'area_query.cc', screen / 'screen_sidebar_ios.cc',
                   screen / 'screen_toolbar_ios.cc', *(interface / name for name in INTERFACE),
                   *(path for path in (BLENDER / 'blenlib/intern').glob('*.c*') if re.match(BLENLIB, path.name)),
                   *sorted((GUARDED / 'intern').glob('*.cc'))]
        write_rna_names(root / 'RNA_prototypes.hh',
                        [screen / 'area.cc', screen / 'screen_ops.cc', interface / 'interface_handlers.cc',
                         *(path for path in sources if path.is_relative_to(EDITORS))])
        (root / 'as_ios.hh').write_text(
            '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')
        includes = [root, screen, interface, *(path for path in EDITORS.iterdir() if path.is_dir()),
                    *(BLENDER / name for name in (
                        'animrig', 'asset_system', 'blenfont', 'blenkernel', 'blenlib', 'blenloader',
                        'blentranslation', 'bmesh', 'depsgraph', 'draw', 'functions', 'geometry', 'gpu', 'imbuf',
                        'makesdna', 'makesrna', 'nodes', 'python', 'render', 'sequencer', 'windowmanager',
                        'ikplugin', 'simulation', 'io')),
                    GUARDED, REPOSITORY / 'extern/wcwidth', fmt_include(),
                    *(REPOSITORY / 'intern' / name for name in ('atomic', 'profile', 'clog', 'ghost', 'eigen'))]

        def compile_one(numbered):
            number, source = numbered
            out = root / f'{number}-{source.stem}.o'
            language = ['clang++', '-std=c++20'] if source.suffix == '.cc' else ['clang']
            run(['xcrun', *language, '-O0', '-g', '-w', '-funsigned-char', '-ffunction-sections',
                 '-DFMT_HEADER_ONLY', '-include', str(root / 'as_ios.hh'), *(f'-I{path}' for path in includes),
                 *SANITIZE, '-c', str(source), '-o', str(out)])
            return out

        with ThreadPoolExecutor(8) as pool:
            objects = list(pool.map(compile_one, enumerate(sources)))
        write_missing(root / 'missing.s', objects)
        quieten(root / 'missing.s', (TESTS / 'sidebar_press_ios_quiet.txt').read_text(encoding='utf-8').split())
        cls.executable = root / 'sidebar-press'
        run(['xcrun', 'clang++', *SANITIZE, '-Wl,-dead_strip', *map(str, objects), str(root / 'missing.s'),
             '-o', str(cls.executable)])

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=300)
        self.assertEqual(result.returncode, 0, result.stdout[-4000:] + result.stderr[-4000:])
        self.assertIn('PASS', result.stdout)

    def test_tabs_title_and_sections(self):
        self.run_case('tabs')

    def test_arrow_and_edge_never_leave_the_sidebar_stuck(self):
        self.run_case('arrow')

    def test_resizing_always_ends(self):
        self.run_case('ends')

    def test_the_hidden_toolbar_keeps_its_width(self):
        self.run_case('toolbar')

    def test_a_double_press_ends_a_border_move(self):
        self.run_case('border')

    def test_sidebar_hidden_beside_the_toolbar(self):
        self.run_case('hide')

    def test_every_control_over_and_over(self):
        self.run_case('stress')


if __name__ == '__main__':
    unittest.main()
