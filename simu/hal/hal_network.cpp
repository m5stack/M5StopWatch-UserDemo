/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

void Hal::setWifiEnabled(bool enabled, bool)
{
    _wifi_status         = {};
    _wifi_status.enabled = enabled;
    if (enabled) {
        _wifi_status.mode       = WifiMode::ConfigAp;
        _wifi_status.configMode = true;
        _wifi_status.apSsid     = "M5StopWatch-Sim";
        _wifi_status.apUrl      = "http://192.168.4.1";
    }
}
