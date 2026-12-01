/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "fonts.h"
#include <array>
#include <m5gfx_backend.h>
#include <memory>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <new>

namespace boot_logo {

inline bool Show(Hal& hal, const char* version)
{
    using namespace mcui::render;
    constexpr int16_t strip_rows = 32;
    auto& display                = hal.getDisplay();
    mcui::backend::M5GfxBackend backend(display, {.use_dma = false});
    const auto caps = backend.Caps();
    const Rect screen{0, 0, caps.width, caps.height};
    if (screen.Empty()) return false;

    auto pixels = std::unique_ptr<uint16_t[]>(new (std::nothrow) uint16_t[caps.width * strip_rows]);
    if (!pixels) return false;

    std::array<DrawCmd, 4> commands{};
    DisplayList list(commands.data(), commands.size());
    Canvas canvas(list, screen);
    const auto centered = [&](std::string_view text, const BitmapFont& font, int16_t y) {
        // Round the parent and label centers separately to preserve alignment at odd widths.
        return Point{static_cast<int16_t>(screen.width / 2 - font.MeasureText(text.data(), text.size()).width / 2), y};
    };
    constexpr char message[] = "Starting up ...";
    const int16_t title_x    = screen.width / 2 - TitleTextAdvance / 2 + TitleTextOffset.x;
    const int16_t title_y    = (screen.height - TitleLineHeight) / 2 - 14 + TitleTextOffset.y;
    const int16_t message_y  = (screen.height - MessageFont.line_height) / 2 + 14;
    const int16_t version_y  = screen.height - VersionFont.line_height - 12;
    if (!canvas.Clear(1, Color::FromHex(0x000000)) ||
        !canvas.AlphaMask(2, {title_x, title_y}, TitleText, Color::FromHex(0xFFFFFF)) ||
        !canvas.Text(3, centered(message, MessageFont, message_y), message, MessageFont, Color::FromHex(0xBFBFBF)) ||
        !canvas.Text(4, centered(version, VersionFont, version_y), version, VersionFont, Color::FromHex(0x8B8B8B))) {
        return false;
    }

    SoftwareRasterizer rasterizer;
    Compositor compositor(backend, rasterizer,
                          {
                              .mode            = RenderMode::kPartialStrip,
                              .primary_surface = {pixels.get(), caps.width, strip_rows, caps.width, caps.format},
                          });
    const auto swap_bytes = display.getSwapBytes();
    hal.beginDisplayFrame();
    const auto result = compositor.RenderFrame(list);
    hal.presentDisplayFrame();
    display.waitDisplay();
    display.setSwapBytes(swap_bytes);
    return result.status == RenderStatus::kOk;
}

}  // namespace boot_logo
