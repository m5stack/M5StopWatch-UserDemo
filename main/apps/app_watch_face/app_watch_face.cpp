/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_watch_face.h"
#include <icon_watch_face.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>

using namespace mooncake;

AppWatchFace::AppWatchFace()
{
    setAppInfo().name = "WatchFace";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_watch_face);
}

// Called when the App is installed
void AppWatchFace::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppWatchFace::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();

    _watch_face_manager = std::make_unique<view::WatchFaceManager>();
}

// Called repeatedly while the App is running
void AppWatchFace::onRunning()
{
    if (_key_manager) {
        switch (_key_manager->update()) {
            case input::KeyEvent::GoHome:
                close();
                return;
            case input::KeyEvent::GoPrevious:
                if (_watch_face_manager) {
                    _watch_face_manager->goPrevious();
                }
                break;
            case input::KeyEvent::GoNext:
                if (_watch_face_manager) {
                    _watch_face_manager->goNext();
                }
                break;
            default:
                break;
        }
    }

    _watch_face_manager->update();
}

// Called when the App is closed
// You can destroy UI, release resources, etc. here
void AppWatchFace::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _key_manager.reset();

    _watch_face_manager.reset();
}
