/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "arc_clock_surface.h"
#include "draw_status_bar.h"
#include <algorithm>
#include <cstdlib>
#include <LauncherTitleFont.h>
#include <icon_indicator_left.h>
#include <icon_indicator_right.h>
#include <mooncake.h>
#include <span>

namespace view {

inline constexpr int IconSize              = 200;
inline constexpr int IconStep              = 350;
inline constexpr int ArrowOffset           = 200;
inline constexpr int LauncherFixedCommands = 23;

struct LauncherScene {
    std::span<const mooncake::AppProps_t> apps;
    int page;
    int offset;
    int minute;
    int status_y;
    int battery_level;
    bool charging;
    stopwatch::WifiMode wifi             = stopwatch::WifiMode::Off;
    const ArcClockSurface* clock_surface = nullptr;
};

inline void draw_launcher_scene(mcui::render::Canvas& canvas, const mcui::render::Rect& screen,
                                const LauncherScene& scene)
{
    using namespace mcui::render;
    using namespace stopwatch_assets;
    const int cx    = screen.width / 2;
    const int cy    = screen.height / 2;
    const int count = scene.apps.size();
    if (count) {
        const int16_t icon_y = cy - 15 - IconSize / 2;
        for (int i = -1; i <= 1; ++i) {
            const auto& app   = scene.apps[(scene.page + i + count) % count];
            const auto* image = static_cast<const SurfaceView*>(app.info.icon);
            const int16_t x   = cx + i * IconStep - scene.offset - IconSize / 2;
            if (image && x + IconSize > 0 && x < screen.width) {
                canvas.BlitSurface(i + 2, *image, {x, icon_y});
            }
        }
        if (count > 1) {
            canvas.BlitSurface(4, icon_indicator_left,
                               {int16_t(cx - ArrowOffset - icon_indicator_left.width / 2),
                                int16_t(cy - icon_indicator_left.height / 2)});
            canvas.BlitSurface(5, icon_indicator_right,
                               {int16_t(cx + ArrowOffset - icon_indicator_right.width / 2),
                                int16_t(cy - icon_indicator_right.height / 2)});
        }

        constexpr int fade_width = IconStep / 2 - 115;
        const int level          = 255 * std::clamp(IconStep / 2 - std::abs(scene.offset), 0, fade_width) / fade_width;
        if (level > 0) {
            const auto& text = scene.apps[scene.page].info.name;
            const auto width = LauncherTitleFont.MeasureText(text.c_str(), text.size()).width;
            const auto color = Color::FromHex(level * 0x010101U);
            canvas.Text(6, {int16_t(cx - width / 2), int16_t(cy + 155 - LauncherTitleFont.line_height / 2)},
                        text.c_str(), LauncherTitleFont, color);
        }
        for (int i = 0; i < count; ++i) {
            const bool active      = i == scene.page;
            const int16_t radius   = active ? 7 : 4;
            const int16_t diameter = radius * 2;
            const int x            = cx + i * 16 - (count - 1) * 16 / 2;
            canvas.RoundRect(LauncherFixedCommands + 1 + i,
                             {int16_t(x - radius), int16_t(cy + 200 - radius), diameter, diameter}, radius,
                             Color::FromHex(0xffffff, active ? 255 : 127));
        }
    }

    const float radius = screen.height / 2.0F;
    if (scene.clock_surface && scene.clock_surface->View().Valid()) {
        canvas.BlitSurface(7, scene.clock_surface->View(), scene.clock_surface->Position(), scene.minute);
    } else {
        draw_arc_clock(canvas, 7, {float(cx), radius}, radius, scene.minute, Color::FromHex(0xffffff));
    }
    if (scene.status_y + StatusBarHeight > 0) {
        draw_status_bar(canvas, 12, {int16_t(cx - StatusBarWidth / 2), int16_t(scene.status_y)}, scene.battery_level,
                        scene.charging, scene.wifi);
    }
}

}  // namespace view
