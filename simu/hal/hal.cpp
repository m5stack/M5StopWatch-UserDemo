/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include <ctime>
#include <memory>
#include <mooncake_log.h>

static std::unique_ptr<Hal> _hal_instance;
static const std::string_view _tag = "HAL";

Hal& GetHAL()
{
    if (!_hal_instance) {
        mclog::tagInfo(_tag, "creating hal instance");
        _hal_instance = std::make_unique<Hal>();
    }
    return *_hal_instance.get();
}

void Hal::init()
{
    mclog::tagInfo(_tag, "init");

    display_init();
    showBootLogo();
    audio_init();
    imu_init();
    button_init();
}

/* -------------------------------------------------------------------------- */
/*                                   System                                   */
/* -------------------------------------------------------------------------- */
#include <SDL2/SDL.h>

void Hal::delay(std::uint32_t ms)
{
    SDL_Delay(ms);
}

std::uint32_t Hal::millis()
{
    return SDL_GetTicks();
}

void Hal::feedTheDog()
{
    delay(1);
}

std::array<uint8_t, 6> Hal::getFactoryMac()
{
    std::array<uint8_t, 6> mac;
    return mac;
}

std::string Hal::getFactoryMacString(std::string divider)
{
    auto mac = getFactoryMac();
    return fmt::format("{:02X}{}{:02X}{}{:02X}{}{:02X}{}{:02X}{}{:02X}", mac[0], divider, mac[1], divider, mac[2],
                       divider, mac[3], divider, mac[4], divider, mac[5]);
}

void Hal::reboot()
{
}

void Hal::factoryReset()
{
    mclog::tagInfo(_tag, "start factory reset");
}

DateYmd Hal::getDateYmd()
{
    if (!_date_ymd_initialized) {
        std::time_t now     = std::time(nullptr);
        std::tm* local_time = std::localtime(&now);
        if (local_time != nullptr) {
            _date_ymd.year  = static_cast<uint16_t>(local_time->tm_year + 1900);
            _date_ymd.month = static_cast<uint8_t>(local_time->tm_mon + 1);
            _date_ymd.day   = static_cast<uint8_t>(local_time->tm_mday);
        }
        _date_ymd_initialized = true;
    }

    return _date_ymd;
}

bool Hal::setDateYmd(const DateYmd& date)
{
    if (!date.isValid()) {
        return false;
    }

    _date_ymd             = date;
    _date_ymd_initialized = true;

    mclog::tagInfo(_tag, "set date: {:04d}-{:02d}-{:02d}", date.year, date.month, date.day);

    return true;
}

TimeHms Hal::getTimeHms()
{
    if (!_time_hms_initialized) {
        std::time_t now     = std::time(nullptr);
        std::tm* local_time = std::localtime(&now);
        if (local_time != nullptr) {
            _time_hms.hour   = static_cast<uint8_t>(local_time->tm_hour);
            _time_hms.minute = static_cast<uint8_t>(local_time->tm_min);
            _time_hms.second = static_cast<uint8_t>(local_time->tm_sec);
        }
        _time_hms_initialized = true;
    }

    return _time_hms;
}

bool Hal::setTimeHms(const TimeHms& time)
{
    if (!time.isValid()) {
        return false;
    }

    _time_hms             = time;
    _time_hms_initialized = true;

    mclog::tagInfo(_tag, "set time: {:02d}:{:02d}:{:02d}", time.hour, time.minute, time.second);

    return true;
}

bool Hal::loadAlarmStorage(AlarmStorageSnapshot& snapshot)
{
    snapshot = _alarm_storage;
    return true;
}

bool Hal::saveAlarmStorage(const AlarmStorageSnapshot& snapshot)
{
    _alarm_storage = snapshot;
    return true;
}

bool Hal::loadBadgeImage(mcui::render::OwnedSurface&, mcui::render::PixelFormat, int)
{
    return false;
}

void Hal::startBadgeEditModeViaAp(std::function<void(std::string_view)> onLog)
{
    onLog("start badge edit mode via AP");
    delay(500);
    onLog("badge edit mode started");
    delay(500);
    onLog("ready to receive badge image");
    delay(500);
    onLog("reboot in 3 seconds to apply new badge");
    delay(500);
}

bool Hal::shouldShowGuide()
{
    return true;
    // return false;
}

uint8_t Hal::getBatteryLevel()
{
    return 66;
}

bool Hal::isBatteryCharging()
{
    // return false;
    return true;
}
