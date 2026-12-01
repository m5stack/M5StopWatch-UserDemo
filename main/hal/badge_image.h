/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <cstring>
#include <mooncake_ui/render/codecs.h>
#include <mooncake_ui/render/owned_surface.h>

namespace badge {

inline constexpr int16_t ImagePanelSize = 466;

inline mcui::render::Rect visible_image(int16_t width, int16_t height)
{
    const auto visible_width = std::min(width, ImagePanelSize);
    const auto visible_height = std::min(height, ImagePanelSize);
    return {int16_t(width / 2 - visible_width / 2), int16_t(height / 2 - visible_height / 2),
            visible_width, visible_height};
}

inline mcui::render::CodecStatus decode_jpeg(mcui::render::ReadStream stream,
                                            mcui::render::CodecScratch scratch,
                                            mcui::render::Surface target, mcui::render::Rect crop)
{
    using namespace mcui::render;
    struct Output {
        Surface surface;
        Rect crop;
        int rows = 0;
    } output{target, crop};

    const auto write_row = +[](int16_t y, const uint8_t* data, int16_t width, PixelFormat format, void* state) {
        auto& out = *static_cast<Output*>(state);
        const auto& source = out.crop;
        if (width < source.x + source.width) return false;
        if (y >= source.y && y < source.y + source.height) {
            const auto bytes = BytesPerPixel(format);
            std::memcpy(out.surface.RowBytes(y - source.y), data + source.x * bytes, source.width * bytes);
            ++out.rows;
        }
        return true;
    };

    const auto status = DecodeJpegStream(stream, target.format, scratch, write_row, &output);
    return status == CodecStatus::kOk && output.rows != target.height ? CodecStatus::kInvalidData : status;
}

}  // namespace badge
