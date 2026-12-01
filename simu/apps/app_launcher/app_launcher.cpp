/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_launcher.h"

#include <hal/hal.h>
#include <mooncake_log.h>

void AppLauncher::onLauncherCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
    open();
}

void AppLauncher::onLauncherOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    auto& hal = GetHAL();

#ifndef STOPWATCH_LAUNCHER_PROFILE
    const bool needs_guide = _is_first_open && hal.shouldShowGuide();
    const bool show_guide  = needs_guide && view::draw_launcher_guide();
    if (needs_guide && !show_guide) {
        mclog::tagError(getAppInfo().name, "guide rendering failed");
    }
    if (_is_first_open) {
        hal.playBootSfx();
    }
    if (show_guide) {
        input::KeyManager keys;
        while (keys.update() != input::KeyEvent::GoHome) {
            hal.feedTheDog();
            hal.delay(50);
        }
    }
#endif
}

void AppLauncher::onLauncherRunning()
{
    if (!_view) {
        // Mooncake opens the launcher during installation, before the other apps are installed.
        _view          = std::make_unique<view::LauncherView>(getAppProps(), _last_app_id, _is_first_open);
        _is_first_open = false;
    }

    const int app_id = _view->update();
    if (app_id >= 0 && openApp(app_id)) {
        _last_app_id = app_id;
        mclog::tagInfo(getAppInfo().name, "opening app {}", app_id);
    }
}

void AppLauncher::onLauncherClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _view.reset();
}

void AppLauncher::onLauncherDestroy()
{
    mclog::tagInfo(getAppInfo().name, "on destroy");
}
