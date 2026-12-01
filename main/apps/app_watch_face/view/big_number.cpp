/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 * SPDX-License-Identifier: MIT
 */
#include "watch_face.h"
#include <big_number_0.h>
#include <big_number_1.h>
#include <big_number_2.h>
#include <big_number_3.h>
#include <big_number_4.h>
#include <big_number_5.h>
#include <big_number_6.h>
#include <big_number_7.h>
#include <big_number_8.h>
#include <big_number_9.h>

using namespace mcui::render;

namespace view {
namespace {

using Palette = std::array<uint32_t, 4>;
constexpr std::array<Palette, 4> Palettes{{
    {0xCBDB8C, 0xD3EA71, 0xE9F5B8, 0x94A350},
    {0xD1F3BF, 0xCDFCB9, 0xF8FEE9, 0x84D86D},
    {0xDB9D7D, 0xE8D780, 0xF4EBC0, 0xF2B050},
    {0xB49EDB, 0x9BC1FF, 0xC4C9FA, 0xAF94E7},
}};
using namespace stopwatch_assets;
constexpr std::array<AlphaMaskAsset, 10> Digits{
    big_number_0_mask, big_number_1_mask, big_number_2_mask, big_number_3_mask, big_number_4_mask,
    big_number_5_mask, big_number_6_mask, big_number_7_mask, big_number_8_mask, big_number_9_mask,
};
constexpr std::array<Point, 4> Centers{{{-42, -51}, {42, -51}, {-42, 51}, {42, 51}}};

class BigNumberWatchFace final : public WatchFace {
public:
    bool record(Canvas& canvas, const WatchFaceFrame& frame) override
    {
        const std::array values{frame.time.tm_hour / 10, frame.time.tm_hour % 10,
                                frame.time.tm_min / 10, frame.time.tm_min % 10};
        canvas.FillRect(1, frame.screen, Color::FromHex(0x000000));
        for (size_t i = 0; i < values.size(); ++i) {
            const auto& image = Digits[values[i]];
            const Point origin{int16_t((frame.screen.width - image.width) / 2 + Centers[i].x),
                               int16_t((frame.screen.height - image.height) / 2 + Centers[i].y)};
            canvas.AlphaMask(2 + i, origin, image, Color::FromHex(Palettes[_palette][i]));
        }
        return false;
    }

    bool tap() override
    {
        _palette = (_palette + 1) % Palettes.size();
        return true;
    }

private:
    size_t _palette = 0;
};

}  // namespace

std::unique_ptr<WatchFace> makeBigNumberWatchFace()
{
    return std::make_unique<BigNumberWatchFace>();
}

}  // namespace view
