"""Generate MooncakeUI asset headers from 8-bit PAM images."""

import argparse
import itertools
from pathlib import Path


def load_image(path):
    formats = {"GRAYSCALE": 1, "RGB": 3, "RGB_ALPHA": 4}
    with path.open("rb") as file:
        if file.readline().strip() != b"P7":
            raise ValueError("expected a PAM (P7) image")
        fields = {}
        for line in file:
            line = line.partition(b"#")[0].strip()
            if line == b"ENDHDR":
                break
            if line:
                key, value = line.decode("ascii").split(maxsplit=1)
                fields[key] = value
        else:
            raise ValueError("missing PAM ENDHDR")

        width, height, depth = (int(fields[key]) for key in ("WIDTH", "HEIGHT", "DEPTH"))
        if not (0 < width <= 32767 and 0 < height <= 32767):
            raise ValueError("image dimensions exceed SurfaceView bounds")
        if fields["MAXVAL"] != "255" or formats.get(fields["TUPLTYPE"]) != depth:
            raise ValueError("expected 8-bit GRAYSCALE, RGB or RGB_ALPHA")
        payload = file.read()
    if len(payload) != width * height * depth:
        raise ValueError("PAM payload size does not match dimensions")
    return width, height, depth, payload


def rgb565(red, green, blue, swapped):
    value = ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)
    return ((value << 8) & 0xFFFF) | (value >> 8) if swapped else value


def premul_argb(red, green, blue, alpha):
    return (alpha << 24) | (((red * alpha + 127) // 255) << 16) | (
        ((green * alpha + 127) // 255) << 8
    ) | ((blue * alpha + 127) // 255)


def bake_image(source, output, swapped):
    width, height, depth, payload = load_image(source)
    name = source.stem
    if depth == 1:
        name += "_mask"
        include, cpp_type, digits = "canvas", "uint8_t", 2
        values = iter(payload)
        definition = (
            f"inline constexpr mcui::render::AlphaMaskAsset {name}"
            f"{{{name}_pixels, {width}, {height}, {width}, 8}};"
        )
    else:
        include = "surface"
        pixels = zip(*[iter(payload)] * depth)
        if depth == 4:
            cpp_type, digits = "uint32_t", 8
            pixel_format = "kArgb8888"
            values = (premul_argb(*pixel) for pixel in pixels)
        else:
            cpp_type, digits = "uint16_t", 4
            pixel_format = "kRgb565Swapped" if swapped else "kRgb565"
            values = (rgb565(*pixel, swapped) for pixel in pixels)
        definition = (
            f"inline constexpr mcui::render::SurfaceView {name}{{{name}_pixels, {width}, {height}, "
            f"{width * (4 if depth == 4 else 2)}, mcui::render::PixelFormat::{pixel_format}}};"
        )
    with output.open("w", encoding="utf-8") as file:
        file.write(f"// Generated from {source.name} by bake_image.py.\n#pragma once\n\n"
                   f"#include <mooncake_ui/render/{include}.h>\n\nnamespace stopwatch_assets {{\n\n"
                   f"inline constexpr {cpp_type} {name}_pixels[] = {{\n")
        for line in iter(lambda: list(itertools.islice(values, 12)), []):
            file.write("    " + ", ".join(f"0x{value:0{digits}x}" for value in line) + ",\n")
        file.write(f"}};\n\n{definition}\n\n}}  // namespace stopwatch_assets\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rgb565-swapped", action="store_true")
    args = parser.parse_args()
    try:
        bake_image(args.source, args.output, args.rgb565_swapped)
    except (KeyError, OSError, ValueError) as error:
        parser.error(f"{args.source}: {error}")
