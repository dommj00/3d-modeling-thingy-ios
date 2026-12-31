#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
Everything in the desktop's top bar and 3D view header can also be reached on the iPad.

Compared for every mode and type of object, with every condition that adds or removes something
turned on and off. See `topbar_inventory.py`.
"""
from concurrent.futures import ThreadPoolExecutor
import json
import subprocess
import sys
import unittest

import topbar_inventory as inventory

DESKTOP_HEADERS = (
    ('TOPBAR_HT_upper_bar', 'TOP'), ('TOPBAR_HT_upper_bar', 'RIGHT'),
    ('VIEW3D_HT_header', 'TOP'), ('VIEW3D_HT_tool_header', 'TOP'))
IOS_HEADERS = (
    ('TOPBAR_HT_upper_bar', 'TOP'), ('TOPBAR_HT_upper_bar', 'RIGHT'), ('VIEW3D_HT_tool_header', 'TOP'))

# The same thing drawn another way.
SAME = {
    'prop ui_type': 'change_editor',
    'operator workspace.ios_activate': 'template_ID_tabs workspace',
    # An app setting on iPad, so that files aren't changed.
    'operator wm.ios_status_bar_toggle': 'prop show_statusbar',
}

# Must stay one tap away, never in a menu. The first column is where the desktop has them.
ONE_TAP = (
    'template_header_3D_mode', 'prop select_mode', 'operator curves.set_selection_domain',
    'operator grease_pencil.set_selection_mode', 'prop use_gpencil_select_mask_point',
    'prop use_gpencil_select_mask_stroke', 'prop use_gpencil_select_mask_segment',
    'prop use_gpencil_vertex_select_mask_point', 'prop use_gpencil_vertex_select_mask_stroke',
    'prop use_gpencil_vertex_select_mask_segment', 'popover VIEW3D_PT_slots_color_attributes',
    'popover VIEW3D_PT_slots_vertex_groups', 'popover VIEW3D_PT_slots_projectpaint', 'popover VIEW3D_PT_mask',
    'popover VIEW3D_PT_mesh_paint_automasking', 'popover VIEW3D_PT_grease_pencil_sculpt_automasking',
    'popover TOPBAR_PT_grease_pencil_layers', 'popover VIEW3D_PT_grease_pencil_origin',
    'popover VIEW3D_PT_grease_pencil_lock', 'prop use_guide', 'popover VIEW3D_PT_grease_pencil_guide',
    'operator ed.undo', 'operator ed.redo', 'operator screen.back_to_previous',
)


# The modes are divided over a few processes, to not take a minute.
PARTS = 5


def all_cases():
    part = int(sys.argv[2])
    for case in inventory.MODES[part::PARTS]:
        for condition in inventory.CONDITIONS:
            yield case, condition


def reach(types, case, condition, headers, **options):
    found = {}
    for name, alignment in headers:
        if name == 'VIEW3D_HT_tool_header' and not condition.get('show_region_tool_header', True) and (
                headers is not IOS_HEADERS):
            # Blender doesn't draw a hidden row. With the bar it stays, for the buttons of the mode.
            continue
        context = inventory.make_context(case, condition, in_topbar=name.startswith('TOPBAR'), **options)
        for entry in inventory.draw_header(types, context, name, alignment):
            entry.name = SAME.get(entry.name, entry.name)
            if entry.name.startswith('template_ID_tabs') or entry.name == 'prop show_statusbar':
                entry.options = {}
            found.setdefault(entry.key(), []).append(entry)
    return found


def summary(found):
    one_tap = {entries[0].name for entries in found.values()
               if entries[0].name in ONE_TAP and any(entry.path == () for entry in entries)}
    # What something runs with, such as whether it asks first.
    contexts = {key: sorted({entry.operator_context or '' for entry in entries})
                for key, entries in found.items() if entries[0].name.startswith('operator ')}
    opened = {step for entries in found.values() for entry in entries for step in entry.path}
    containers = [key for key, entries in found.items()
                  if entries[0].name.partition(' ')[0] in {'menu', 'popover'} and
                  entries[0].name.partition(' ')[2] in opened]
    return {'keys': sorted(found), 'containers': sorted(containers), 'one_tap': sorted(one_tap), 'contexts': contexts}


def child_desktop():
    types = inventory.load('darwin')
    assert 'bl_ui.space_topbar_ios' not in sys.modules or not sys.modules['bl_ui.space_topbar_ios'].classes
    result = []
    for case in all_cases():
        result.append(summary(reach(types, *case, DESKTOP_HEADERS)))
        result[-1]['view'] = sorted(reach(types, *case, DESKTOP_HEADERS[2:]))
    print(json.dumps(result))


def child_ios():
    desktop = json.loads(sys.stdin.read())
    types = inventory.load('ios')
    cases = list(all_cases())
    assert len(cases) == len(desktop)
    has_bar = 'bl_ui.space_topbar_ios' in sys.modules
    total, problems = set(), []
    for case, before in zip(cases, desktop):
        found = reach(types, *case, IOS_HEADERS if has_bar else DESKTOP_HEADERS)
        after = summary(found)
        total.update(before['keys'])
        missing = set(before['keys']) - set(after['keys'])
        # What was in a menu or pop-over may now be directly in another one. That the entries are
        # there is checked for each.
        missing -= set(before['containers'])
        if missing:
            problems.append((case, 'missing', sorted(missing)[:8]))
        if 'template_ID_tabs workspace' in {entries[0].name for entries in found.values()}:
            # These are part of the tabs.
            names = {entries[0].name for entries in found.values()}
            if not {'operator workspace.add', 'menu TOPBAR_MT_workspace_menu'} <= names:
                problems.append((case, 'workspaces can not be changed'))
        hidden = set(before['one_tap']) - set(after['one_tap'])
        if hidden:
            problems.append((case, 'more than one tap', sorted(hidden)))
        for key, contexts in before['contexts'].items():
            if not set(contexts) <= set(after['contexts'].get(key, contexts)):
                problems.append((case, 'runs differently', key, contexts, after['contexts'][key]))

        # In a window without a bar, the 3D view is as on the desktop.
        own = reach(types, *case, DESKTOP_HEADERS[2:], bar=False)
        if set(before['view']) != set(own):
            problems.append((case, 'different without a bar', sorted(set(before['view']) ^ set(own))[:8]))
    for problem in problems[:12]:
        print(*problem, file=sys.stderr)
    assert not problems, f'{len(problems)} problems'
    print(json.dumps(sorted(total)))


class TopbarInventoryTests(unittest.TestCase):
    maxDiff = None

    def run_child(self, name, part, text=''):
        result = subprocess.run([sys.executable, '-B', __file__, name, str(part)], input=text,
                                capture_output=True, text=True, timeout=300)
        self.assertEqual(result.returncode, 0, result.stderr[-6000:])
        return result.stdout

    def test_everything_can_be_reached(self):
        def run_part(part):
            return json.loads(self.run_child('child_ios', part, self.run_child('child_desktop', part)))
        with ThreadPoolExecutor(PARTS) as pool:
            total = set().union(*pool.map(run_part, range(PARTS)))
        # Notice when the stand-in for the program stops opening menus.
        self.assertGreater(len(total), 1400)


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1].startswith('child_'):
        globals()[sys.argv[1]]()
    else:
        unittest.main()
