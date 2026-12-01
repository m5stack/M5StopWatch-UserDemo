/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include <apps/common/audio/audio.h>
#include <mooncake_log.h>
#include <memory>

static const std::string_view _tag = "HAL-BTN";

void Hal::button_init()
{
    mclog::tagInfo(_tag, "init");

    auto panel = (lgfx::Panel_sdl*)getDisplay().getPanel();
    panel->addKeyCodeMapping(SDLK_q, 0);
    panel->addKeyCodeMapping(SDLK_e, 1);
}

void Hal::updateButtonStates()
{
    btnA.setRawState(millis(), !lgfx::gpio_in(0));
    btnB.setRawState(millis(), !lgfx::gpio_in(1));
}

void Hal::setButtonConfig(ButtonConfig config, bool saveToSettings)
{
    _btn_config = config;
    mclog::tagInfo(_tag, "set button config: sfxEnabled: {}, vibrateEnabled: {}, saveToSettings: {}", config.sfxEnabled,
                   config.vibrateEnabled, saveToSettings);
}

const Hal::ButtonConfig& Hal::getButtonConfig(bool loadFromSettings)
{
    return _btn_config;
}
