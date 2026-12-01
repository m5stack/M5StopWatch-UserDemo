/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <mooncake_log.h>

static const std::string_view _tag = "HAL-IMU";

namespace {

float random_range(float min_value, float max_value)
{
    float normalized = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return min_value + (max_value - min_value) * normalized;
}

}  // namespace

void Hal::imu_init()
{
    mclog::tagInfo(_tag, "init");

    std::srand(static_cast<unsigned int>(millis()));
}

void Hal::updateImuData()
{
    static uint32_t last_tick        = millis();
    static uint32_t next_target_tick = 0;
    static float target_accel_x      = 0.0f;
    static float target_accel_y      = 0.0f;
    static float current_accel_x     = 0.0f;
    static float current_accel_y     = 0.0f;
    static float previous_accel_x    = 0.0f;
    static float previous_accel_y    = 0.0f;
    static float wobble_phase        = 0.0f;

    uint32_t now = millis();
    float dt     = static_cast<float>(now - last_tick) / 1000.0f;
    if (dt <= 0.0f) {
        dt = 0.016f;
    }
    last_tick = now;

    if (now >= next_target_tick) {
        target_accel_x   = random_range(-0.95f, 0.95f);
        target_accel_y   = random_range(-0.95f, 0.95f);
        next_target_tick = now + static_cast<uint32_t>(random_range(700.0f, 1600.0f));
    }

    float follow = std::clamp(dt * 2.8f, 0.0f, 1.0f);
    current_accel_x += (target_accel_x - current_accel_x) * follow;
    current_accel_y += (target_accel_y - current_accel_y) * follow;

    wobble_phase += dt;
    current_accel_x += std::sin(wobble_phase * 2.7f) * 0.015f;
    current_accel_y += std::cos(wobble_phase * 2.1f) * 0.015f;

    current_accel_x = std::clamp(current_accel_x, -1.0f, 1.0f);
    current_accel_y = std::clamp(current_accel_y, -1.0f, 1.0f);

    float delta_accel_x = current_accel_x - previous_accel_x;
    float delta_accel_y = current_accel_y - previous_accel_y;

    _imu_data.accelX = current_accel_x;
    _imu_data.accelY = current_accel_y;

    float xy_sq      = current_accel_x * current_accel_x + current_accel_y * current_accel_y;
    _imu_data.accelZ = std::sqrt(std::max(0.0f, 1.0f - std::min(xy_sq, 1.0f))) + std::sin(wobble_phase * 1.3f) * 0.03f;

    _imu_data.gyroX = delta_accel_y * 220.0f;
    _imu_data.gyroY = -delta_accel_x * 220.0f;
    _imu_data.gyroZ = std::sin(wobble_phase * 1.7f) * 35.0f + delta_accel_x * 90.0f;

    previous_accel_x = current_accel_x;
    previous_accel_y = current_accel_y;
}
