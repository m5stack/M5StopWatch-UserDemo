"""Bake the fixed Classic dial as opaque RGB565 pixels over black."""

import argparse
import math
from pathlib import Path


def bake(path, swapped):
    radius = 179
    size = radius * 2
    pixels = []
    for y in range(size):
        for x in range(size):
            distance = math.hypot(x + 0.5 - radius, y + 0.5 - radius) - radius
            coverage = int(max(0.0, min(1.0, 0.5 - distance)) * 255 + 0.5)
            shade = (0x1B * coverage + 127) // 255
            pixel = ((shade >> 3) << 11) | ((shade >> 2) << 5) | (shade >> 3)
            pixels.append((pixel >> 8) | ((pixel & 0xFF) << 8) if swapped else pixel)

    format_name = "kRgb565Swapped" if swapped else "kRgb565"
    with path.open("w") as out:
        out.write("#pragma once\n#include <mooncake_ui/render/surface.h>\n\n")
        out.write("namespace stopwatch_assets {\n")
        out.write("inline constexpr uint16_t ClassicDialPixels[] = {\n")
        for i in range(0, len(pixels), 12):
            out.write("    " + ", ".join(f"0x{pixel:04x}" for pixel in pixels[i:i + 12]) + ",\n")
        out.write("};\n")
        out.write("inline constexpr mcui::render::SurfaceView ClassicDial{")
        out.write(f"ClassicDialPixels, {size}, {size}, {size * 2}, mcui::render::PixelFormat::{format_name}")
        out.write("};\n}  // namespace stopwatch_assets\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rgb565-swapped", action="store_true")
    args = parser.parse_args()
    bake(args.output, args.rgb565_swapped)
