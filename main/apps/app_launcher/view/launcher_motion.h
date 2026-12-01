/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <mooncake_ui/core/animator.h>
#include <algorithm>
#include <cmath>

namespace view {

inline constexpr int StatusShownY  = -17;
inline constexpr int StatusHiddenY = -85;
inline constexpr mcui::core::SpringConfig LauncherStatusSpring{
    .stiffness = 280.0F, .damping = 31.0F, .rest_epsilon = 0.1F};

inline int launcher_status_y(float value)
{
    // Keep subpixel spring overshoot from moving the bar outside its endpoints.
    return static_cast<int>(std::clamp(value, float(StatusHiddenY), float(StatusShownY)));
}

class LauncherMotion {
public:
    explicit LauncherMotion(uint32_t now) : _last_step(now)
    {
    }

    float value() const
    {
        return _spring.value;
    }

    void update(uint32_t now)
    {
        const float before = _spring.value;
        _spring.Step(now - _last_step, SnapSpring);
        _last_step = now;
        if (before * _spring.value < 0) _spring.SnapTo(0);
    }

    void begin_drag(uint32_t pressed_at)
    {
        _spring.SnapTo(_spring.value);
        _last_drag_change = pressed_at;
        _drag_velocity    = 0;
    }

    void drag_to(float position, uint32_t now)
    {
        const float displacement = position - _spring.value;
        if (displacement == 0) return;

        const float elapsed = std::max<uint32_t>(1, now - _last_drag_change);
        const float speed   = std::clamp(displacement * 1000 / elapsed, -MaxReleaseSpeed, MaxReleaseSpeed);
        _drag_velocity      = std::lerp(_drag_velocity, speed, elapsed / (elapsed + 20));
        _last_drag_change   = now;
        _spring.SnapTo(position);
    }

    float release_velocity(uint32_t now) const
    {
        const float age = now - _last_drag_change;
        return _drag_velocity * std::max(0.0F, 1.0F - age / 90);
    }

    void settle(float position, float release_velocity)
    {
        _spring.SnapTo(position);
        if (position * release_velocity < 0) {
            const float limit = std::min(MaxReleaseSpeed, std::abs(position) * 12);
            _spring.velocity  = std::clamp(release_velocity, -limit, limit);
        }
        _spring.SetTarget(0);
    }

private:
    static constexpr mcui::core::SpringConfig SnapSpring{.stiffness = 400, .damping = 34, .rest_epsilon = 0.5F};
    static constexpr float MaxReleaseSpeed = 1400;

    mcui::core::SpringState _spring;
    uint32_t _last_step;
    uint32_t _last_drag_change = 0;
    float _drag_velocity       = 0;
};

}  // namespace view
