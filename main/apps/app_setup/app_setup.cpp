/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_setup.h"
#include <hal/hal.h>
#include <icon_setup.h>
#include <mooncake_log.h>

AppSetup::AppSetup()
{
    setAppInfo().name = "Settings";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_setup);
}

void AppSetup::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppSetup::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");
    _key_manager = std::make_unique<input::KeyManager>();
    _magic_count = 0;
    _view        = std::make_unique<view::SettingsView>();
}

void AppSetup::onRunning()
{
    using Action   = view::SettingsView::Action;
    const auto key = _key_manager->update();
    if (key == input::KeyEvent::GoHome) {
        close();
        return;
    }
    if (key == input::KeyEvent::GoPrevious) _view->back();

    const auto action = _view->update();
    if (action == Action::Version) {
        if (++_magic_count == 10) {
            _magic_count = 0;
            _view->openAbout();
        }
    } else if (action != Action::None) {
        _view->openDateTime(action);
    }
}

void AppSetup::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _key_manager.reset();
    _view.reset();
}
