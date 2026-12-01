/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_fft.h"
#include <icon_fft.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>

AppFft::AppFft()
{
    setAppInfo().name = "Audio.FFT";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_fft);
}

void AppFft::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppFft::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();

    _view = std::make_unique<view::FftView>();
}

void AppFft::onRunning()
{
    if (_key_manager && _key_manager->update() == input::KeyEvent::GoHome) {
        close();
        return;
    }

    GetHAL().updateAudioSpectrum();

    if (_view) {
        const auto& spectrum = GetHAL().getAudioSpectrum();
        _view->update(spectrum.bands, spectrum.peakFrequencyHz);
    }
}

void AppFft::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _key_manager.reset();

    _view.reset();
}
