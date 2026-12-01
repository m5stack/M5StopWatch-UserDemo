/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "utils/button/Button_Class.hpp"
#include <hal/touch_contacts.h>
#include <hal/wifi_status.h>
#include <apps/common/common.h>
#include <memory>
#include <cstdint>
#include <string>
#include <functional>
#include <string_view>
#include <array>
#include <M5GFX.h>
#include <mooncake_ui/render/owned_surface.h>

struct AlarmStorageEntry {
    uint8_t hour     = 0;
    uint8_t minute   = 0;
    uint8_t enabled  = 0;
    uint8_t reserved = 0;

    bool isValid() const
    {
        return hour < 24 && minute < 60 && enabled <= 1;
    }
};

struct AlarmStorageSnapshot {
    static constexpr std::size_t maxAlarmCount = 16;

    uint8_t version                                     = 1;
    uint8_t count                                       = 0;
    uint16_t reserved                                   = 0;
    std::array<AlarmStorageEntry, maxAlarmCount> alarms = {};
};

struct TimeHms {
    uint8_t hour   = 0;
    uint8_t minute = 0;
    uint8_t second = 0;

    bool isValid() const
    {
        return hour < 24 && minute < 60 && second < 60;
    }
};

struct DateYmd {
    uint16_t year = 2026;
    uint8_t month = 1;
    uint8_t day   = 1;

    static bool isLeapYear(uint16_t year)
    {
        return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    }

    static uint8_t daysInMonth(uint16_t year, uint8_t month)
    {
        static constexpr uint8_t month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (month < 1 || month > 12) {
            return 0;
        }
        if (month == 2 && isLeapYear(year)) {
            return 29;
        }
        return month_days[month - 1];
    }

    bool isValid() const
    {
        const uint8_t max_day = daysInMonth(year, month);
        return year >= 2000 && year <= 2099 && max_day != 0 && day >= 1 && day <= max_day;
    }
};

/**
 * @brief
 *
 */
namespace mcui::render {
class IDisplayBackend;
}

class Hal {
public:
    void init();

    /* --------------------------------- System --------------------------------- */
    void delay(std::uint32_t ms);
    std::uint32_t millis();
    void feedTheDog();
    std::array<uint8_t, 6> getFactoryMac();
    std::string getFactoryMacString(std::string divider = "");
    void reboot();
    void factoryReset();

    /* ---------------------------------- Power --------------------------------- */
    uint8_t getBatteryLevel();
    bool isBatteryCharging();

    /* --------------------------------- Display -------------------------------- */
    void setBackLightBrightness(int brightness, bool saveToSettings = false);
    int getBackLightBrightness(bool loadFromSettings = false);

    // M5GFX
    LGFX_Device& getDisplay();
    // Bracket a complete direct-drawn frame while automatic display updates are paused.
    void beginDisplayFrame();
    void presentDisplayFrame();
    mcui::render::IDisplayBackend& getMooncakeDisplay();
    void invalidateMooncakeFrame()
    {
        _mooncake_frame_overwritten = true;
    }
    // The foreground owner uses a consumed invalidation to cancel any pending touch.
    bool refreshMooncakeFrameIfNeeded(mcui::render::Compositor& compositor);

    /* ---------------------------------- Touch --------------------------------- */
    struct TouchPoint {
        int num = 0;
        int x   = -1;
        int y   = -1;
    };
    TouchPoint getTouchPoint();
    input::TouchContacts getTouchContacts()
    {
        return {};
    }
    bool supportsMultiTouch() const
    {
        return false;
    }

    /* ---------------------------------- Audio --------------------------------- */
    void setSpeakerVolume(int volume, bool saveToSettings = false);
    int getSpeakerVolume(bool loadFromSettings = false);
    int getAudioSampleRate();
    void audioRecord(std::vector<int16_t>& data, uint16_t durationMs, float gain = 30.0f);
    void audioPlay(std::vector<int16_t>& data, bool async = true);

    struct AudioSpectrumFrame {
        static constexpr std::size_t bandCount = 20;
        std::array<float, bandCount> bands     = {};
        float peakFrequencyHz                  = 0.0f;
    };
    void updateAudioSpectrum();
    const AudioSpectrumFrame& getAudioSpectrum() const
    {
        return _audio_spectrum;
    }

    void playBootSfx();

    /* ----------------------------- Vibrator Motor ----------------------------- */
    void vibrate(uint16_t durationMs, uint8_t strength = 100);
    void stopVibrate();

    /* ----------------------------------- IMU ---------------------------------- */
    struct ImuData {
        float accelX = 0.0f;
        float accelY = 0.0f;
        float accelZ = 0.0f;
        float gyroX  = 0.0f;
        float gyroY  = 0.0f;
        float gyroZ  = 0.0f;
        // float magX   = 0.0f;
        // float magY   = 0.0f;
        // float magZ   = 0.0f;
    };
    void updateImuData();
    ImuData getImuData() const
    {
        return _imu_data;
    }

    /* ---------------------------------- Time ---------------------------------- */
    void syncRtcTimeToSystem()
    {
    }
    void syncSystemTimeToRtc()
    {
    }
    void setTimezone(std::string_view tz)
    {
    }
    std::string getTimezone()
    {
        return "UTC-0";
    }
    DateYmd getDateYmd();
    bool setDateYmd(const DateYmd& date);
    TimeHms getTimeHms();
    bool setTimeHms(const TimeHms& time);
    bool loadAlarmStorage(AlarmStorageSnapshot& snapshot);
    bool saveAlarmStorage(const AlarmStorageSnapshot& snapshot);
    void startAlarm()
    {
    }
    void stopAlarm()
    {
    }

    /* --------------------------------- Button --------------------------------- */
    m5::Button_Class btnA;
    m5::Button_Class btnB;
    m5::Button_Class btnPwr;

    struct ButtonConfig {
        bool sfxEnabled     = true;
        bool vibrateEnabled = true;
    };

    void updateButtonStates();
    void setButtonConfig(ButtonConfig config, bool saveToSettings = false);
    const ButtonConfig& getButtonConfig(bool loadFromSettings = false);

    /* ---------------------------------- Wi-Fi --------------------------------- */
    using WifiMode   = stopwatch::WifiMode;
    using WifiStatus = stopwatch::WifiStatus;
    void setWifiEnabled(bool enabled, bool saveToSettings = true);
    WifiStatus getWifiStatus() const
    {
        return _wifi_status;
    }

    /* ---------------------------------- Badge --------------------------------- */
    bool loadBadgeImage(mcui::render::OwnedSurface& image, mcui::render::PixelFormat format, int direction);
    void startBadgeEditModeViaAp(std::function<void(std::string_view)> onLog);

    /* ---------------------------------- Guide --------------------------------- */
    bool shouldShowGuide();

private:
    WifiStatus _wifi_status;
    bool _mooncake_frame_overwritten = false;
    ImuData _imu_data;
    AudioSpectrumFrame _audio_spectrum;
    AlarmStorageSnapshot _alarm_storage;
    DateYmd _date_ymd;
    bool _date_ymd_initialized = false;
    TimeHms _time_hms;
    bool _time_hms_initialized = false;
    ButtonConfig _btn_config;
    int _bl_brightness = 80;
    int _spk_volume    = 60;

    void display_init();
    void showBootLogo();
    void audio_init();
    void imu_init();
    void button_init();
};

Hal& GetHAL();
