/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 * SPDX-License-Identifier: MIT
 */
#include "watch_face.h"
#include <hal/hal.h>
#include <UiMontserrat24.h>
#include <mooncake_log.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

using namespace mcui::render;

namespace view {
namespace {

constexpr float OrientationDeadband       = 0.25f * WatchFacePi / 180.0f;
constexpr uint32_t OrientationPollMs      = 16;
constexpr uint32_t RotatedFrameIntervalMs = 33;

}  // namespace

void formatWatchFaceTime(char (&text)[6], const std::tm& time)
{
    std::strftime(text, sizeof(text), "%H:%M", &time);
}

void drawWatchFaceText(Canvas& canvas, uint32_t id, Point center, const char* text, const BitmapFont& font, Color color)
{
    const auto size = font.MeasureText(text, std::strlen(text));
    canvas.Text(id, {int16_t((2 * center.x - size.width) / 2), int16_t((2 * center.y - size.height) / 2)}, text, font,
                color);
}

void drawWatchFaceDate(Canvas& canvas, uint32_t id, Point center, const std::tm& time, Color color)
{
    char text[40] = {};
    std::snprintf(text, sizeof(text), "%d/%d/%d %.3s", time.tm_year + 1900, time.tm_mon + 1, time.tm_mday,
                  WatchFaceWeekdays[time.tm_wday]);
    drawWatchFaceText(canvas, id, center, text, UiMontserrat24, color);
}

Point watchFacePolar(Point center, float radius, float radians)
{
    return {int16_t(center.x + std::lround(radius * std::cos(radians))),
            int16_t(center.y + std::lround(radius * std::sin(radians)))};
}

WatchFaceManager::WatchFaceManager()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(size_t(_caps.width) * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
    _rasterizer.SetVectorScratch({_vector_scratch.data(), sizeof(_vector_scratch)});
}

void WatchFaceManager::update()
{
    auto& hal      = GetHAL();
    const auto now = hal.millis();
    updateOrientation(now);
    bool redraw = hal.refreshMooncakeFrameIfNeeded(_compositor);
    if (redraw) {
        _pressed          = false;
        _wait_for_release = true;
    }
    if (_face && _next_index < 0) {
        const auto touch = hal.getTouchPoint();
        redraw |= updateGesture(touch.num > 0, {int16_t(touch.x), int16_t(touch.y)}, now);
    }
    if (_next_index >= 0) {
        switchFace(_next_index, now);
        _next_index = -1;
        redraw      = true;
    }

    const auto second = std::time(nullptr);
    if (second != _second) {
        redraw |= localtime_r(&second, &_time) != nullptr;
        _second = second;
    }
    const auto elapsed = now - _entered_at;
    const auto dt      = now - _last_frame;
    const float angle =
        !_rotation_allocation_failed && std::abs(_orientation) >= OrientationDeadband ? _orientation : 0;
    const bool rotated = angle != 0 && prepareRotationSurface();
    const bool orientation_changed =
        std::abs(std::remainder(angle - _rendered_orientation, 2 * WatchFacePi)) >= OrientationDeadband;
    const bool needs_face = redraw || _face->needsRedraw(elapsed) || (_animating && dt >= 16);
    if (!needs_face && !orientation_changed) return;
    if (rotated && !redraw && dt < RotatedFrameIntervalMs) return;

    const Rect screen{0, 0, _caps.width, _caps.height};
    _list.Clear();
    Canvas canvas(_list, screen);
    if (!rotated || needs_face || !_rotation_source_valid) {
        _animating = _face->record(canvas, {_time, screen, elapsed, dt});
    }
    if (rotated) {
        if (needs_face || !_rotation_source_valid) {
            const Surface surface{_rotation_pixels.get(), screen.width, screen.height, screen.width, _caps.format};
            _rotation_source_valid =
                RenderToSurface(_rasterizer, surface, _list, Color::FromHex(0)) == RenderStatus::kOk;
            ++_rotation_version;
        }
        if (_rotation_source_valid) {
            _list.Clear();
            const auto source = SurfaceView::FromRgb565(_rotation_pixels.get(), screen.width, screen.height,
                                                        screen.width, _caps.format);
            auto transform    = Matrix2D::Rotate(angle);
            const PointF center{screen.width * 0.5f, screen.height * 0.5f};
            const auto moved = transform.TransformPoint(center);
            transform.tx     = center.x - moved.x;
            transform.ty     = center.y - moved.y;
            canvas.BlitTransform(1, source, transform, SampleMode::kNearest, _rotation_version);
        }
    } else {
        _rotation_source_valid = false;
    }
    _last_frame      = now;
    const auto stats = _compositor.RenderFrame(_list);
    if (stats.status == RenderStatus::kOk || stats.status == RenderStatus::kIdle) {
        _rendered_orientation = rotated && _rotation_source_valid ? angle : 0;
    }
}

bool WatchFaceManager::prepareRotationSurface()
{
    if (!_rotation_pixels) {
        const auto bytes = size_t(_caps.width) * _caps.height * sizeof(uint16_t);
#ifdef ESP_PLATFORM
        _rotation_pixels.reset(static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
#else
        _rotation_pixels.reset(static_cast<uint16_t*>(std::malloc(bytes)));
#endif
        _rotation_allocation_failed = !_rotation_pixels;
    }
    return static_cast<bool>(_rotation_pixels);
}

void WatchFaceManager::updateOrientation(uint32_t now)
{
    if (now - _orientation_polled_at < OrientationPollMs) return;
    _orientation_polled_at = now;

    auto& hal = GetHAL();
    hal.updateImuData();
    const auto imu       = hal.getImuData();
    const auto magnitude = std::hypot(imu.accelX, imu.accelY);
    if (!std::isfinite(magnitude) || magnitude < 0.30f) return;
    const float x            = imu.accelX / magnitude;
    const float y            = imu.accelY / magnitude;
    const float weight       = _orientation_initialized ? 0.5f : 1;
    _orientation_initialized = true;
    _orientation_x += (x - _orientation_x) * weight;
    _orientation_y += (y - _orientation_y) * weight;
    if (std::hypot(_orientation_x, _orientation_y) < 1.0e-4f) return;

    const float angle = std::atan2(_orientation_x, -_orientation_y);
    if (std::abs(std::remainder(angle - _orientation, 2 * WatchFacePi)) >= OrientationDeadband) {
        _orientation = angle;
    }
}

void WatchFaceManager::switchFace(int index, uint32_t now)
{
    _compositor.InvalidateAll();
    _rotation_source_valid = false;
    if (_current_index == 4) _inactive_meridian = std::move(_face);
    _face.reset();
    _current_index = index;
    _entered_at    = now;
    _last_frame    = now;
    _wait_for_release |= _pressed;
    _pressed = false;

    switch (index) {
        case 0:
            _face = makeClassicWatchFace();
            break;
        case 1:
            _face = makeNumberFlowWatchFace();
            break;
        case 2:
            _face = makeBigNumberWatchFace();
            break;
        case 3:
            _face = makeSimpleWatchFace();
            break;
        case 4:
            _face = _inactive_meridian ? std::move(_inactive_meridian) : makeMeridianWatchFace(_caps);
            break;
    }
}

void WatchFaceManager::goNext()
{
    _next_index = (_current_index + 1) % FaceCount;
    mclog::tagInfo("WatchFaceManager", "go next watch face, next index: {}", _next_index);
}

void WatchFaceManager::goPrevious()
{
    _next_index = (_current_index + FaceCount - 1) % FaceCount;
    mclog::tagInfo("WatchFaceManager", "go previous watch face, next index: {}", _next_index);
}

bool WatchFaceManager::updateGesture(bool pressed, Point point, uint32_t now)
{
    if (_wait_for_release) {
        if (!pressed) _wait_for_release = false;
        return false;
    }

    if (pressed) {
        if (!_pressed) {
            _pressed             = true;
            _pressed_at          = now;
            _start               = point;
            _gesture_orientation = _rendered_orientation;
            _moved               = false;
            _long_press          = false;
        }
        _last = point;
        _moved |= std::abs(point.x - _start.x) > 12 || std::abs(point.y - _start.y) > 12;
        if (!_moved && !_long_press && now - _pressed_at >= 400) {
            _long_press = _face->longPress();
            return _long_press;
        }
        return false;
    }
    if (!_pressed) return false;
    _pressed = false;
    if (_long_press) return false;

    const float raw_dx = _last.x - _start.x;
    const float raw_dy = _last.y - _start.y;
    const auto inverse = Matrix2D::Rotate(-_gesture_orientation);
    const auto delta   = inverse.TransformPoint({raw_dx, raw_dy});
    const int dx       = std::lround(delta.x);
    const int dy       = std::lround(delta.y);
    if (std::abs(dx) >= 60 && std::abs(dx) > std::abs(dy)) {
        if (dx < 0)
            goNext();
        else
            goPrevious();
        return false;
    }
    return !_moved && _face->tap();
}

}  // namespace view
