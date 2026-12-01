/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_lucky_wheel.h"
#include <icon_lucky_wheel.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>

using namespace mooncake;

AppLuckyWheel::AppLuckyWheel()
{
    // Configure App name
    setAppInfo().name = "LuckyWheel";
    // Configure App icon
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_lucky_wheel);
}

// Called when the App is installed
void AppLuckyWheel::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppLuckyWheel::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();

    _view = std::make_unique<view::LuckyWheelView>();
}

void AppLuckyWheel::onRunning()
{
    const auto key_event = _key_manager->update();
    if (key_event == input::KeyEvent::GoHome) {
        close();
        return;
    }

    if (key_event == input::KeyEvent::GoPrevious) {
        _view->startSpin(view::SpinDirection::Counterclockwise);
    } else if (key_event == input::KeyEvent::GoNext) {
        _view->startSpin(view::SpinDirection::Clockwise);
    }
    _view->update();
}

void AppLuckyWheel::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _key_manager.reset();

    _view.reset();
}
