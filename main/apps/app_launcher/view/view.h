/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <hal/wifi_status.h>
#include "launcher_motion.h"
#include "launcher_scene.h"

#include <apps/common/key_manager/key_manager.h>
#include <mooncake.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>
#ifdef STOPWATCH_LAUNCHER_PROFILE
#include "launcher_profile.h"
#endif

namespace view {

class LauncherView {
public:
    LauncherView(std::vector<mooncake::AppProps_t> apps, int lastAppId, bool firstOpen);

    // Returns the selected app ID when a tap opens an app.
    int update();

private:
    enum class Gesture { None, Undecided, Carousel, StatusBar, Ignored };

    std::vector<mooncake::AppProps_t> _apps;
    input::KeyManager _keys;
    int _page = 0;
    LauncherMotion _carousel;
    mcui::core::SpringState _status_y;

    Gesture _gesture     = Gesture::None;
    int _down_x          = 0;
    int _down_y          = 0;
    int _touch_x         = 0;
    int _touch_y         = 0;
    uint32_t _pressed_at = 0;
    float _drag_offset   = 0;

    bool _intro_pending;
    bool _status_visible           = false;
    bool _charging                 = false;
    stopwatch::WifiMode _wifi_mode = stopwatch::WifiMode::Off;
    int _battery_level             = 0;
    int _clock_minute              = 0;
    uint32_t _opened_at;
    uint32_t _last_status_poll;
    uint32_t _last_status_animation;
    uint32_t _status_shown_at = 0;
    uint32_t _status_timeout  = 0;

    const mcui::render::DisplayCaps _display_caps;
    std::unique_ptr<uint16_t, decltype(&std::free)> _strip;
    std::vector<mcui::render::DrawCmd> _commands;
    std::vector<mcui::render::DrawCmd> _previous_commands;
    mcui::render::DisplayList _display_list;
    mcui::render::SoftwareRasterizer _rasterizer;
    ArcClockSurface _clock_surface;
#ifdef STOPWATCH_LAUNCHER_PROFILE
    LauncherProfile _profile;
    bool _profiling_started = false;
    uint32_t _phase_started = 0;
    unsigned _profile_step  = 0;
    void update_profile(uint32_t now);
#endif
    mcui::render::Compositor _compositor;

    int wrap(int page) const;
    void snap(int step, float release_velocity = 0);
    int update_touch(uint32_t now, int x, int y, bool touching);
    void show_status(uint32_t now, uint32_t timeout);
    void hide_status();
    void update_status(uint32_t now);
    void render();
};

bool draw_launcher_guide();

}  // namespace view
