#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""`OS_IOS` is always defined, as 0 or 1, so asking whether it is defined is always true."""
from pathlib import Path
import re
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
SUFFIXES = {'.c', '.cc', '.cpp', '.h', '.hh', '.hpp', '.m', '.mm', '.msl', '.metal', '.inl'}
DEFINED_CHECK = re.compile(
    r'^[ \t]*#[ \t]*(?:ifn?def[ \t]+OS_IOS\b|(?:el)?if\b.*\bdefined[ \t]*(?:\([ \t]*OS_IOS[ \t]*\)|OS_IOS\b))')

# The header that defines it, and one use that is recorded as open in `docs/ipad-ui/work-log.md`.
ALLOWED = {
    'source/blender/blenlib/BLI_build_config.hh': 1,
    'source/blender/blenkernel/intern/appdir.cc': 1,
}


def defined_checks(text):
    # Join continued lines, so a condition split over lines is still seen.
    return [line for line in text.replace('\\\n', ' ').splitlines() if DEFINED_CHECK.match(line)]


class PlatformGuardTests(unittest.TestCase):
    def test_pattern(self):
        for line in ('#ifdef OS_IOS', '#ifndef OS_IOS', '#  if !defined(OS_IOS)', '#if defined OS_IOS',
                     '#elif defined( OS_IOS )', '#if A && \\\n  defined(OS_IOS)'):
            self.assertEqual(len(defined_checks(line)), 1, line)
        for line in ('#if OS_IOS', '#if !OS_IOS', '#ifdef OS_IOS_OTHER', '// #ifdef OS_IOS'):
            self.assertEqual(defined_checks(line), [], line)

    def test_source_tests_the_value(self):
        found = {}
        for path in (REPOSITORY / 'source').rglob('*'):
            if path.suffix in SUFFIXES and path.is_file():
                count = len(defined_checks(path.read_text(encoding='utf-8', errors='replace')))
                if count:
                    found[path.relative_to(REPOSITORY).as_posix()] = count
        self.assertEqual(found, ALLOWED, 'use `#if OS_IOS`, not a check for whether it is defined')


if __name__ == '__main__':
    unittest.main()
