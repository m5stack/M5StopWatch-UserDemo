/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <mooncake_log.h>
#include <mutex>

static const std::string_view _tag = "HAL-Audio";

void Hal::audio_init()
{
    mclog::tagInfo(_tag, "init");
}

void Hal::setSpeakerVolume(int volume, bool saveToSettings)
{
    _spk_volume = volume;
    mclog::tagInfo(_tag, "set speaker volume: {}, saveToSettings: {}", volume, saveToSettings);
}

int Hal::getSpeakerVolume(bool loadFromSettings)
{
    return _spk_volume;
}

void Hal::audioRecord(std::vector<int16_t>& data, uint16_t durationMs, float gain)
{
}

void Hal::audioPlay(std::vector<int16_t>& data, bool async)
{
}

int Hal::getAudioSampleRate()
{
    return 44100;
}

void Hal::updateAudioSpectrum()
{
    static float phase                                             = 0.0f;
    static std::array<float, AudioSpectrumFrame::bandCount> energy = {};

    phase += 0.016f;

    for (std::size_t i = 0; i < AudioSpectrumFrame::bandCount; ++i) {
        float position    = static_cast<float>(i) / static_cast<float>(AudioSpectrumFrame::bandCount - 1);
        float wave_a      = 0.5f + 0.5f * std::sin(phase * (0.9f + position * 0.4f) + position * 4.2f);
        float wave_b      = 0.5f + 0.5f * std::sin(phase * (2.1f + position * 1.1f) + position * 10.5f + 1.8f);
        float envelope    = 0.55f + 0.45f * std::sin(phase * 0.35f + position * 2.7f);
        float bass_pulse  = std::pow(std::max(0.0f, std::sin(phase * 1.35f)), 8.0f);
        float bass_weight = 1.0f - position;
        float target =
            std::clamp((wave_a * 0.50f + wave_b * 0.24f) * envelope + bass_pulse * bass_weight * 0.52f, 0.0f, 1.0f);

        float response = position < 0.3f ? 0.14f : 0.10f;
        energy[i] += (target - energy[i]) * response;
        _audio_spectrum.bands[i] = std::clamp(energy[i], 0.0f, 1.0f);
    }

    auto peak = std::max_element(_audio_spectrum.bands.begin(), _audio_spectrum.bands.end());
    if (peak == _audio_spectrum.bands.end() || *peak < 0.02f) {
        _audio_spectrum.peakFrequencyHz = 0.0f;
        return;
    }

    std::size_t index               = static_cast<std::size_t>(std::distance(_audio_spectrum.bands.begin(), peak));
    float nyquist                   = static_cast<float>(getAudioSampleRate()) * 0.5f;
    float band_width                = nyquist / static_cast<float>(AudioSpectrumFrame::bandCount);
    _audio_spectrum.peakFrequencyHz = (static_cast<float>(index) + 0.5f) * band_width;
}

void Hal::playBootSfx()
{
    mclog::tagInfo(_tag, "play boot sfx");
}
