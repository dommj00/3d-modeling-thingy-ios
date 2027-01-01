# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later
"""How the file screen's case tells that a turned window was left undrawn."""
from __future__ import annotations

import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from simulator_file_screen import undrawn_fraction  # noqa: E402


def bitmap(width: int, height: int, value) -> bytes:
    """A 32 bit BMP, top row first, with `value(x, y)` as the grey of each pixel."""
    pixels = b"".join(bytes([value(x, y)] * 3 + [255]) for y in range(height) for x in range(width))
    header = bytearray(54)
    struct.pack_into("<I", header, 10, 54)
    struct.pack_into("<ii", header, 18, width, -height)
    struct.pack_into("<H", header, 28, 32)
    return bytes(header) + pixels


class UndrawnTest(unittest.TestCase):
    def test_a_drawn_screen(self):
        self.assertEqual(undrawn_fraction(bitmap(64, 64, lambda x, y: 45)), 0.0)

    def test_a_blank_middle(self):
        self.assertEqual(undrawn_fraction(bitmap(64, 64, lambda x, y: 75 if y >= 32 else 30)), 0.5)


if __name__ == "__main__":
    unittest.main()
