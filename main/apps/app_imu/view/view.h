/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "imu_scene.h"
#include <array>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <mooncake_ui/core/animator.h>
#include <vector>

namespace view {

class ImuView {
public:
    ImuView();
    void update();
    void setBallOffset(float normalizedX, float normalizedY);
    void setBallSize(float normalizedValue);
    void setOrbitBallAngle(float angle);
    void setAccelLabelValues(float accelX, float accelY, float accelZ);

private:
    static constexpr int16_t StripRows = 16;

    mcui::core::SpringState _anim_x;
    mcui::core::SpringState _anim_y;
    mcui::core::SpringState _anim_size;
    mcui::core::SpringState _anim_orbit_angle;
    uint32_t _last_animation;
    bool _touch_down              = false;
    bool _orbit_angle_initialized = false;
    float _orbit_angle_unwrapped  = 0.0f;
    ImuScene _scene;

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, ImuSceneCommands> _commands{};
    std::array<mcui::render::DrawCmd, ImuSceneCommands> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
