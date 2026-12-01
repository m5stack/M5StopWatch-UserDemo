/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <hal/hal.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr float Pi = 3.14159265358979323846f;

constexpr mcui::core::SpringConfig BallPositionSpring{.stiffness = 1600.0F, .damping = 80.0F, .rest_epsilon = 0.001F};
constexpr mcui::core::SpringConfig BallSizeSpring{.stiffness = 169.0F, .damping = 26.0F, .rest_epsilon = 0.001F};
constexpr mcui::core::SpringConfig OrbitSpring{.stiffness = 400.0F, .damping = 40.0F, .rest_epsilon = 0.05F};

float unwrap_angle(float previous, float next)
{
    float previous_angle = std::fmod(previous, 360.0f);
    if (previous_angle < 0.0f) previous_angle += 360.0f;

    float delta = std::fmod(next - previous_angle, 360.0f);
    if (delta < -180.0f)
        delta += 360.0f;
    else if (delta > 180.0f)
        delta -= 360.0f;
    return previous + delta;
}

}  // namespace

namespace view {

ImuView::ImuView()
    : _last_animation(GetHAL().millis()),
      _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(_caps.width * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = mcui::render::RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
}

void ImuView::update()
{
    using namespace mcui::render;

    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_down = false;
    }
    const Rect screen{0, 0, _caps.width, _caps.height};
    const auto touch = GetHAL().getTouchPoint();
    if (touch.num > 0) {
        _touch_down = screen.Contains({int16_t(touch.x), int16_t(touch.y), 1, 1});
    } else if (_touch_down) {
        _touch_down          = false;
        _scene.show_readings = !_scene.show_readings;
    }

    const auto now     = GetHAL().millis();
    const auto elapsed = now - _last_animation;
    _last_animation    = now;
    _anim_x.Step(elapsed, BallPositionSpring);
    _anim_y.Step(elapsed, BallPositionSpring);
    _anim_size.Step(elapsed, BallSizeSpring);
    _anim_orbit_angle.Step(elapsed, OrbitSpring);

    const auto size      = std::clamp(_anim_size.value, 0.0F, 1.0F);
    _scene.ball_size     = ImuBallMinSize + static_cast<int>((ImuBallMaxSize - ImuBallMinSize) * size);
    const int max_offset = ImuReticleLength / 2 - _scene.ball_size / 2;
    _scene.ball_x        = static_cast<int>(max_offset * std::clamp(_anim_x.value, -1.0F, 1.0F));
    _scene.ball_y        = static_cast<int>(max_offset * std::clamp(_anim_y.value, -1.0F, 1.0F));

    if (_scene.show_readings) {
        const float radians = (_anim_orbit_angle.value - 90.0f) * Pi / 180.0f;
        _scene.orbit_x      = std::lround(ImuOrbitRadius * std::cos(radians));
        _scene.orbit_y      = std::lround(ImuOrbitRadius * std::sin(radians));
    }

    _list.Clear();
    Canvas canvas(_list, screen);
    draw_imu_scene(canvas, screen, _scene);
    _compositor.RenderFrame(_list);
}

void ImuView::setBallOffset(float normalizedX, float normalizedY)
{
    _anim_x.SetTarget(std::clamp(normalizedX, -1.0F, 1.0F));
    _anim_y.SetTarget(std::clamp(normalizedY, -1.0F, 1.0F));
}

void ImuView::setBallSize(float normalizedValue)
{
    _anim_size.SetTarget(std::clamp(normalizedValue, 0.0F, 1.0F));
}

void ImuView::setOrbitBallAngle(float angle)
{
    _orbit_angle_unwrapped   = _orbit_angle_initialized ? unwrap_angle(_orbit_angle_unwrapped, angle) : angle;
    _orbit_angle_initialized = true;
    _anim_orbit_angle.SetTarget(_orbit_angle_unwrapped);
}

void ImuView::setAccelLabelValues(float accelX, float accelY, float accelZ)
{
    _scene.acceleration = {accelX, accelY, accelZ};
}

}  // namespace view
