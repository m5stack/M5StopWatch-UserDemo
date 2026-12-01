/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdio>
#include <UiMontserrat16.h>
#include <mooncake_ui/render/canvas.h>

namespace view {

inline constexpr int ImuReticleLength = 289;
inline constexpr int ImuBallMinSize   = 80;
inline constexpr int ImuBallMaxSize   = 120;
inline constexpr int ImuOrbitRadius   = 214;
inline constexpr int ImuSceneCommands = 9;

struct ImuScene {
    int ball_size = ImuBallMinSize;
    int ball_x    = 0;
    int ball_y    = 0;
    int orbit_x   = 0;
    int orbit_y   = -ImuOrbitRadius;
    std::array<float, 3> acceleration{};
    bool show_readings = true;
};

inline void draw_imu_scene(mcui::render::Canvas& canvas, const mcui::render::Rect& screen, const ImuScene& scene)
{
    using namespace mcui::render;
    const int cx            = screen.x + screen.width / 2;
    const int cy            = screen.y + screen.height / 2;
    constexpr auto Orange   = Color::FromHex(0xffb333);
    constexpr auto Green    = Color::FromHex(0xcbffb1);
    constexpr auto White    = Color::FromHex(0xffffff);
    constexpr int CrossSize = 36;
    constexpr int DotSize   = 18;
    const auto centered     = [](int x, int y, int16_t width, int16_t height) {
        return Rect{int16_t(x - width / 2), int16_t(y - height / 2), width, height};
    };

    const int bx = cx + scene.ball_x;
    const int by = cy + scene.ball_y;
    canvas.RoundRect(1, centered(bx, by, scene.ball_size, scene.ball_size), scene.ball_size / 2, Orange);
    if (scene.show_readings) {
        canvas.RoundRect(2, centered(cx + scene.orbit_x, cy + scene.orbit_y, DotSize, DotSize), DotSize / 2, Green);
    }
    canvas.RoundRect(3, centered(bx, by, CrossSize, 2), 1, White);
    canvas.RoundRect(4, centered(bx, by, 2, CrossSize), 1, White);
    canvas.RoundRect(5, centered(cx, cy, ImuReticleLength, 2), 1, White);
    canvas.RoundRect(6, centered(cx, cy, 2, ImuReticleLength), 1, White);

    if (scene.show_readings) {
        constexpr std::array<Point, 3> Readings{{{11, -139}, {-137, 8}, {11, 119}}};
        for (size_t i = 0; i < Readings.size(); ++i) {
            char label[16];
            std::snprintf(label, sizeof(label), "%c: %.1f", int('X' + i), scene.acceleration[i]);
            canvas.Text(7 + i, {int16_t(cx + Readings[i].x), int16_t(cy + Readings[i].y)}, label, UiMontserrat16,
                        Green);
        }
    }
}

}  // namespace view
