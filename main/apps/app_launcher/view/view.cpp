/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"

#include <hal/hal.h>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <ctime>
#include <utility>

namespace {

constexpr int16_t StripRows = STOPWATCH_LAUNCHER_STRIP_ROWS;
static_assert(StripRows >= 2 && StripRows % 2 == 0, "Launcher strip height must be positive and even");

uint16_t* allocate_strip(int16_t width)
{
    const size_t bytes = size_t(width) * StripRows * sizeof(uint16_t);
    // Keep strip height comparisons in the same memory tier when SRAM is available.
    auto* pixels = static_cast<uint16_t*>(
        heap_caps_malloc_prefer(bytes, 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    assert(pixels);
    return pixels;
}

int local_clock_minute()
{
    const std::time_t now = std::time(nullptr);
    std::tm time{};
    localtime_r(&now, &time);
    return time.tm_hour * 60 + time.tm_min;
}

}  // namespace

namespace view {

LauncherView::LauncherView(std::vector<mooncake::AppProps_t> apps, int lastAppId, bool firstOpen)
    : _apps(std::move(apps)),
      _carousel(GetHAL().millis()),
      _intro_pending(firstOpen),
      _charging(GetHAL().isBatteryCharging()),
      _wifi_mode(GetHAL().getWifiStatus().mode),
      _battery_level(GetHAL().getBatteryLevel()),
      _clock_minute(local_clock_minute()),
      _opened_at(GetHAL().millis()),
      _last_status_poll(_opened_at),
      _last_status_animation(_opened_at),
      _display_caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(allocate_strip(_display_caps.width), std::free),
      _commands(LauncherFixedCommands + _apps.size()),
      _previous_commands(_commands.size()),
      _display_list(_commands.data(), _commands.size()),
#ifdef STOPWATCH_LAUNCHER_PROFILE
      _profile(GetHAL().getMooncakeDisplay()),
      _compositor(
          _profile.backend, _rasterizer,
#else
      _compositor(
          GetHAL().getMooncakeDisplay(), _rasterizer,
#endif
          {.mode            = mcui::render::RenderMode::kPartialStrip,
           .primary_surface = {_strip.get(), _display_caps.width, StripRows, _display_caps.width, _display_caps.format},
           .prev_cmd_storage  = _previous_commands.data(),
           .prev_cmd_capacity = _previous_commands.size()})
{
    const auto last_app =
        std::find_if(_apps.begin(), _apps.end(), [lastAppId](const auto& app) { return app.appID == lastAppId; });
    if (last_app != _apps.end()) {
        _page = last_app - _apps.begin();
    }

    _status_y.SnapTo(StatusHiddenY);

#ifdef STOPWATCH_LAUNCHER_PROFILE
    _battery_level = 66;
    _charging      = true;
    _clock_minute  = 516;
#endif
    render();
}

int LauncherView::wrap(int page) const
{
    const int count = _apps.size();
    const int index = page % count;
    return index < 0 ? index + count : index;
}

void LauncherView::snap(int step, float release_velocity)
{
    if (_apps.size() <= 1) {
        return;
    }

    const float current = _carousel.value();
    _page               = wrap(_page + step);
    _carousel.settle(current - step * IconStep, release_velocity);
}

int LauncherView::update()
{
    const auto now = GetHAL().millis();
    _carousel.update(now);
    _status_y.Step(now - _last_status_animation, LauncherStatusSpring);
    _last_status_animation = now;
    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        if (_gesture == Gesture::Carousel) snap(std::lround(_carousel.value() / IconStep));
        _gesture = Gesture::None;
    }
#ifdef STOPWATCH_LAUNCHER_PROFILE
    update_profile(now);
    return -1;
#endif
    const auto event = _keys.update();
    if (_gesture != Gesture::Carousel) {
        if (event == input::KeyEvent::GoPrevious) {
            snap(static_cast<int>(std::lround(_carousel.value() / IconStep)) - 1);
        } else if (event == input::KeyEvent::GoNext) {
            snap(static_cast<int>(std::lround(_carousel.value() / IconStep)) + 1);
        }
    }

    const auto touch = GetHAL().getTouchPoint();
    const int app_id = update_touch(now, touch.x, touch.y, touch.num > 0);
    if (app_id >= 0) {
        return app_id;
    }

    update_status(now);
    render();
    return -1;
}

int LauncherView::update_touch(uint32_t now, int x, int y, bool touching)
{
    if (touching) {
        _touch_x = x;
        _touch_y = y;
        if (_gesture == Gesture::None) {
            _down_x     = _touch_x;
            _down_y     = _touch_y;
            _pressed_at = now;
            _gesture    = Gesture::Undecided;
        }

        const int dx = _touch_x - _down_x;
        const int dy = _touch_y - _down_y;
        if (_gesture == Gesture::Undecided && std::max(std::abs(dx), std::abs(dy)) > 12) {
            if (_down_y <= 20 && dy > std::abs(dx)) {
                _gesture = Gesture::StatusBar;
            } else if (_down_y > 20 && std::abs(dx) > std::abs(dy) && _apps.size() > 1) {
                _gesture     = Gesture::Carousel;
                _drag_offset = _carousel.value();
                _carousel.begin_drag(_pressed_at);
            } else {
                _gesture = Gesture::Ignored;
            }
        }

        if (_gesture == Gesture::Carousel) {
            _carousel.drag_to(_drag_offset - std::clamp(dx, -IconStep, IconStep), now);
        }
        return -1;
    }

    const Gesture gesture = std::exchange(_gesture, Gesture::None);
    const int dx          = _touch_x - _down_x;
    const int dy          = _touch_y - _down_y;
    if (gesture == Gesture::StatusBar && dy > 50 && dy > std::abs(dx)) {
        show_status(now, 6000);
    } else if (gesture == Gesture::Carousel) {
        const int nearest = std::lround(_drag_offset / IconStep);
        const int step    = std::abs(dx) >= 55 ? (dx < 0 ? 1 : -1) : 0;
        snap(nearest + step, _carousel.release_velocity(now));
    } else if (gesture == Gesture::Undecided) {
        const int x        = _touch_x - _display_caps.width / 2;
        const int y        = _touch_y - _display_caps.height / 2;
        const int status_y = launcher_status_y(_status_y.value);
        if (std::abs(x) < StatusBarWidth / 2 && _touch_y >= status_y && _touch_y < status_y + StatusBarHeight) {
            hide_status();
        } else if (std::abs(std::abs(x) - ArrowOffset) <= 26 && std::abs(y) <= 80) {
            snap(static_cast<int>(std::lround(_carousel.value() / IconStep)) + (x > 0 ? 1 : -1));
        } else if (!_apps.empty() && std::abs(y + 15) < IconSize / 2) {
            const float scroll = _carousel.value();
            const int tapped   = std::lround((x + scroll) / IconStep);
            if (std::abs(x + scroll - tapped * IconStep) < IconSize / 2) {
                return _apps[wrap(_page + tapped)].appID;
            }
        }
    }

    return -1;
}

void LauncherView::show_status(uint32_t now, uint32_t timeout)
{
    _intro_pending   = false;
    _status_visible  = true;
    _status_shown_at = now;
    _status_timeout  = timeout;
    _status_y.SetTarget(StatusShownY);
}

void LauncherView::hide_status()
{
    _status_visible = false;
    _status_y.SetTarget(StatusHiddenY);
}

void LauncherView::update_status(uint32_t now)
{
    if (_intro_pending && now - _opened_at >= 800) {
        show_status(now, 1800);
    }

    if (_status_visible && now - _status_shown_at >= _status_timeout) {
        hide_status();
    }

    if (now - _last_status_poll >= 1000) {
        _last_status_poll   = now;
        _clock_minute       = local_clock_minute();
        _battery_level      = GetHAL().getBatteryLevel();
        _wifi_mode          = GetHAL().getWifiStatus().mode;
        const bool charging = GetHAL().isBatteryCharging();
        if (charging && !_charging && !_status_visible) {
            show_status(now, 6000);
        }
        _charging = charging;
    }
}

#ifdef STOPWATCH_LAUNCHER_PROFILE
void LauncherView::update_profile(uint32_t now)
{
    constexpr const char* Phases[] = {"idle", "status-in", "status-out", "carousel", "drag"};
    constexpr unsigned Rounds      = 4;
    constexpr unsigned DragPhase   = 4;
    constexpr unsigned PhaseCount  = std::size(Phases);
    if (_profile_step == Rounds * PhaseCount) return;
    if (!_profiling_started) {
        _phase_started     = now;
        _profiling_started = true;
        _profile.BeginPhase();
        std::printf("launcher_perf begin drag=1 strip_rows=%d strip_memory=%s strip_format=%s\n", StripRows,
                    esp_ptr_internal(_strip.get()) ? "sram" : "psram",
                    _display_caps.format == mcui::render::PixelFormat::kRgb565Swapped ? "rgb565-swapped" : "rgb565");
    }
    const int center_x = _display_caps.width / 2;
    const int center_y = _display_caps.height / 2;
    if (now - _phase_started >= 500) {
        if (_profile_step % PhaseCount == DragPhase) {
            const int origin_x = launcher_profile_drag_x(center_x, 0);
            update_touch(now, origin_x, center_y, true);
            update_touch(now, origin_x, center_y, false);
        }
        _profile.Report(Phases[_profile_step % PhaseCount], _profile_step / PhaseCount);
        ++_profile_step;
        if (_profile_step == Rounds * PhaseCount) {
            std::puts("launcher_perf end");
            std::fflush(stdout);
            return;
        }
        now = _phase_started = GetHAL().millis();
        _carousel.update(now);
        _status_y.Step(now - _last_status_animation, LauncherStatusSpring);
        _last_status_animation = now;
        _profile.BeginPhase();
        switch (_profile_step % PhaseCount) {
            case 1:
                show_status(_phase_started, 6000);
                break;
            case 2:
                hide_status();
                break;
            case 3:
                snap(_page == 0 ? 1 : -1);
                break;
            default:
                break;
        }
    }
    if (_profile_step % PhaseCount == DragPhase) {
        update_touch(now, launcher_profile_drag_x(center_x, now - _phase_started), center_y, true);
    }
    render();
}
#endif
void LauncherView::render()
{
#ifdef STOPWATCH_LAUNCHER_PROFILE
    const auto profile_start = launcher_profile_us();
    _profile.backend.Reset();
#endif
    const int scroll = std::lround(_carousel.value());
    const int step   = std::lround(static_cast<float>(scroll) / IconStep);
    const int page   = _apps.empty() ? 0 : wrap(_page + step);

    _display_list.Clear();
    const mcui::render::Rect screen{0, 0, _display_caps.width, _display_caps.height};
    _clock_surface.Update(_rasterizer, screen, _clock_minute, _display_caps.format);
    mcui::render::Canvas canvas(_display_list, screen);
    draw_launcher_scene(canvas, screen,
                        {
                            .apps          = _apps,
                            .page          = page,
                            .offset        = scroll - step * IconStep,
                            .minute        = _clock_minute,
                            .status_y      = launcher_status_y(_status_y.value),
                            .battery_level = _battery_level,
                            .charging      = _charging,
                            .wifi          = _wifi_mode,
                            .clock_surface = &_clock_surface,
                        });
#ifdef STOPWATCH_LAUNCHER_PROFILE
    const auto recorded = launcher_profile_us();
    const auto stats    = _compositor.RenderFrame(_display_list);
    _profile.Record(stats, profile_start, recorded, launcher_profile_us());
#else
    _compositor.RenderFrame(_display_list);
#endif
}

}  // namespace view
