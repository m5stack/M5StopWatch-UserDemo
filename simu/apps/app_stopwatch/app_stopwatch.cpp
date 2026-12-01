/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_stopwatch.h"
#include <icon_stopwatch.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>

using namespace mooncake;

AppStopWatch::AppStopWatch()
{
    setAppInfo().name = "Stopwatch";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_stopwatch);
}

// Called when the App is installed
void AppStopWatch::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppStopWatch::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();

    _view = std::make_unique<view::StopwatchView>();
}

void AppStopWatch::onRunning()
{
    GetHAL().updateButtonStates();
    if (_key_manager && _key_manager->update(false) == input::KeyEvent::GoHome) {
        close();
        return;
    }

    _view->update();
}

void AppStopWatch::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _key_manager.reset();

    _view.reset();
}
