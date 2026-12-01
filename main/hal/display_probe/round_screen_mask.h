#pragma once

#include <array>
#include <mooncake_ui/render/types.h>

namespace display_probe {

inline constexpr int16_t ScreenHeight   = 466;
inline constexpr int16_t PanelWidth     = 468;
inline constexpr int16_t SimulatorWidth = 466;
inline constexpr int16_t StripRows      = 32;

class RoundScreenMask final : public mcui::render::IMaskSpanProvider {
public:
    explicit RoundScreenMask(int16_t width)
    {
        int16_t left = width / 2;
        for (int16_t y = 0; y < ScreenHeight / 2; ++y) {
            const int dy = 2 * y + 1 - ScreenHeight;
            while (left > 0) {
                const int dx = 2 * (left - 1) + 1 - width;
                if (dx * dx + dy * dy > ScreenHeight * ScreenHeight) break;
                --left;
            }
            const mcui::render::Span span{left, static_cast<int16_t>(width - left)};
            spans_[y] = spans_[ScreenHeight - 1 - y] = span;
        }
    }

    mcui::render::Span RowSpan(int16_t y) const override
    {
        return y >= 0 && y < ScreenHeight ? spans_[y] : mcui::render::Span{};
    }

private:
    std::array<mcui::render::Span, ScreenHeight> spans_{};
};

}  // namespace display_probe
