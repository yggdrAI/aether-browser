#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
"""Writes the icons of Windows and macOS from resources/aether-browser.svg. Needs rsvg-convert."""
import struct, subprocess
from pathlib import Path

root = Path(__file__).resolve().parent.parent
png = {s: subprocess.run(["rsvg-convert", "-w", str(s), "-h", str(s), root / "resources/aether-browser.svg"],
                         capture_output=True, check=True).stdout for s in (16, 24, 32, 48, 64, 128, 256, 512, 1024)}

sizes = [16, 24, 32, 48, 64, 128, 256]
head, body = struct.pack("<HHH", 0, 1, len(sizes)), b""
for s in sizes:
    head += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(png[s]), 6 + 16 * len(sizes) + len(body))
    body += png[s]
(root / "packaging/windows/aether.ico").write_bytes(head + body)

kinds = {b"icp4": 16, b"icp5": 32, b"icp6": 64, b"ic07": 128, b"ic08": 256, b"ic09": 512, b"ic10": 1024}
parts = b"".join(k + struct.pack(">I", len(png[s]) + 8) + png[s] for k, s in kinds.items())
(root / "packaging/macos/aether.icns").write_bytes(b"icns" + struct.pack(">I", len(parts) + 8) + parts)
