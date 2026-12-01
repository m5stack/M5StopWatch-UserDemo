/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <LauncherTitleFont.h>
#include <SettingsDateFont.h>
#include <UiMontserrat28.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace view {
namespace {

using namespace mcui::core;
using namespace mcui::kit;
using namespace mcui::render;

constexpr int16_t RollerHeight = 164;
constexpr int16_t RowHeight    = 46;
constexpr int16_t PreviewTop   = 100;
constexpr int ConfirmTop       = 341;
constexpr auto White           = Color::FromHex(0xffffff);
constexpr SpringConfig PreviewSpring{.stiffness = 360.0f, .damping = 30.0f, .rest_epsilon = 0.01f};

int wrappedRow(int64_t row, int count)
{
    return int((row % count + count) % count);
}

template <size_t Count, size_t Digits>
constexpr auto numberLabels(int first)
{
    std::array<std::array<char, Digits + 1>, Count> labels{};
    for (size_t i = 0; i < labels.size(); ++i) {
        int value = first + int(i);
        for (size_t digit = Digits; digit > 0; --digit) {
            labels[i][digit - 1] = char('0' + value % 10);
            value /= 10;
        }
    }
    return labels;
}

template <size_t Count, size_t Width>
constexpr auto labelPointers(const std::array<std::array<char, Width>, Count>& labels)
{
    std::array<const char*, Count> options{};
    for (size_t i = 0; i < options.size(); ++i) options[i] = labels[i].data();
    return options;
}

constexpr auto NumberLabels = numberLabels<60, 2>(0);
constexpr auto YearLabels   = numberLabels<100, 4>(2000);
constexpr auto Numbers      = labelPointers(NumberLabels);
constexpr auto Years        = labelPointers(YearLabels);

void centerText(Canvas& canvas, uint32_t id, int center_x, int y, const char* text, const BitmapFont& font, Color color)
{
    const auto metrics = font.MeasureText(text, std::strlen(text));
    canvas.Text(id, {int16_t(center_x - metrics.width / 2), int16_t(y)}, text, font, color);
}

}  // namespace

bool SettingsView::isDateTime() const
{
    return _page == Page::Time || _page == Page::YearMonth || _page == Page::Day;
}

bool SettingsView::dateTimeAnimating() const
{
    if (!isDateTime()) return false;
    const bool roller_animating = std::any_of(
        _rollers.begin(), _rollers.end(), [](const RollerState& state) { return state.IsActive() && !state.dragging; });
    return roller_animating ||
           (!_date_time_save_failed && std::any_of(_date_time_preview.begin(), _date_time_preview.end(),
                                                   [](const NumberFlowState& state) { return state.IsActive(); }));
}

void SettingsView::openDateTime(Action action)
{
    _rollers               = {};
    _date_time_preview     = {};
    _date_time_save_failed = false;
    auto& hal              = GetHAL();
    if (action == Action::SetTime) {
        auto time = hal.getTimeHms();
        if (!time.isValid()) time = {};
        _date_time_values = {time.hour, time.minute, time.second};
        open(Page::Time);
    } else {
        const auto date   = hal.getDateYmd();
        _date_time_values = {std::clamp(int(date.year) - 2000, 0, 99), std::clamp(int(date.month) - 1, 0, 11),
                             std::max(0, int(date.day) - 1)};
        clampDateDay();
        open(Page::YearMonth);
    }
}

DateYmd SettingsView::selectedDate() const
{
    return {uint16_t(2000 + _date_time_values[0]), uint8_t(1 + _date_time_values[1]),
            uint8_t(1 + _date_time_values[2])};
}

void SettingsView::clampDateDay()
{
    const auto date      = selectedDate();
    _date_time_values[2] = std::clamp(_date_time_values[2], 0, DateYmd::daysInMonth(date.year, date.month) - 1);
}

void SettingsView::settleDateTime()
{
    const auto settle = [&](size_t column, int options) {
        auto& state = _rollers[column];
        if (!state.IsActive()) return;
        const auto row            = state.has_target ? state.target_row : std::llround(state.visual_offset / RowHeight);
        _date_time_values[column] = wrappedRow(row, options);
        state.SnapTo(_date_time_values[column], RowHeight);
    };
    if (_page == Page::Time) {
        settle(0, 24);
        settle(1, 60);
        settle(2, 60);
    } else if (_page == Page::YearMonth) {
        settle(0, 100);
        settle(1, 12);
        clampDateDay();
    } else {
        const auto date = selectedDate();
        settle(2, DateYmd::daysInMonth(date.year, date.month));
    }
}

void SettingsView::drawDateTimeRoller(Canvas& canvas, WidgetId id, const Rect& bounds, const RollerProps& props,
                                      const RollerResult& result, const Theme&, void*)
{
    canvas.RoundRect(SubDrawId(id, 0), bounds, 52, Color::FromHex(0x343434));
    const int center_y = bounds.y + bounds.height / 2;
    const int center_x = bounds.x + bounds.width / 2;
    canvas.FillRect(SubDrawId(id, 1), {bounds.x, int16_t(center_y - 23), bounds.width, 47}, Color::FromHex(0x696969));

    const int count = int(props.option_count);
    const int row   = int(std::floor(result.visual_index));
    canvas.PushClip(bounds);
    for (int offset = -2; offset <= 3; ++offset) {
        const int index = wrappedRow(row + offset, count);
        const int y     = center_y + std::lround((row + offset - result.visual_index) * props.item_height) -
                          UiMontserrat28.line_height / 2;
        if (y + UiMontserrat28.line_height <= bounds.y || y >= bounds.Bottom()) continue;
        centerText(canvas, SubDrawId(id, 4 + offset), center_x, y, props.options[index], UiMontserrat28, White);
    }
    canvas.PopClip();
}

void SettingsView::drawDateTimePreview(Canvas& canvas, const std::array<int, 3>& indices, uint32_t dt)
{
    const bool time_page = _page == Page::Time;
    const int center_x   = _caps.width / 2;
    if (_date_time_save_failed) {
        centerText(canvas, 2, center_x, PreviewTop, "Save failed", SettingsDateFont, Color::FromHex(0xff7777));
        return;
    }

    const auto values            = time_page ? indices : std::array{2000 + indices[0], 1 + indices[1], 1 + indices[2]};
    const char* separator        = time_page ? ":" : "-";
    const size_t fields          = _page == Page::YearMonth ? 2 : 3;
    const uint8_t leading_digits = time_page ? 2 : 4;
    const int digit_width        = [] {
        int width = 0;
        for (char c = '0'; c <= '9'; ++c) {
            width = std::max(width, int(SettingsDateFont.MeasureText(&c, 1).width));
        }
        return width;
    }();
    const int separator_width = SettingsDateFont.MeasureText(separator, 1).width;
    const int16_t width       = leading_digits * digit_width + int(fields - 1) * (2 * digit_width + separator_width);
    const int16_t height      = SettingsDateFont.line_height;
    const Theme theme{.text_primary    = Color::FromHex(0x9a9a9a),
                      .title_font      = &SettingsDateFont,
                      .title_scale     = 1,
                      .gap             = 0,
                      .animate_widgets = true};
    PageBuilder preview({.canvas   = &canvas,
                         .viewport = {int16_t(center_x - width / 2), PreviewTop, width, height},
                         .dt_ms    = dt,
                         .theme    = &theme});
    preview.HStack({.gap = 0, .height = height}, [&] {
        for (size_t field = 0; field < fields; ++field) {
            const uint8_t digits      = field == 0 ? leading_digits : 2;
            const bool has_separator  = field + 1 < fields;
            const int16_t field_width = digits * digit_width + (has_separator ? separator_width : 0);
            preview.NumberFlow({.id                 = WidgetId(40 + field),
                                .value              = double(values[field]),
                                .min_integer_digits = digits,
                                .suffix             = has_separator ? separator : nullptr,
                                .stagger_ms         = 0,
                                .spring             = PreviewSpring,
                                .state              = &_date_time_preview[field],
                                .width              = field_width,
                                .height             = height});
        }
    });
}

void SettingsView::drawDateTime(PageBuilder& page, Canvas& canvas, uint32_t dt)
{
    const bool time_page  = _page == Page::Time;
    const bool year_month = _page == Page::YearMonth;
    const int center_x    = _caps.width / 2;
    const int roller_top  = _caps.height / 2 - RollerHeight / 2 - (time_page ? 13 : 8);
    const auto before     = _date_time_values;
    auto preview_indices  = before;
    const auto roller     = [&](size_t column, const char* const* options, size_t count, int16_t width) {
        auto& state       = _rollers[column];
        const auto result = page.Roller({.id           = WidgetId(30 + column),
                                         .options      = options,
                                         .option_count = count,
                                         .selected     = Binding<int>::FromPointer(&_date_time_values[column]),
                                         .state        = &state,
                                         .visible_rows = 3,
                                         .item_height  = RowHeight,
                                         .loop         = true,
                                         .width        = width,
                                         .height       = RollerHeight});
        // Follow the centered row during drag and coast. Roller commits tap and snap targets.
        preview_indices[column] = state.IsActive() && !state.has_target
                                      ? wrappedRow(std::llround(result.visual_index), int(count))
                                      : result.selected;
    };

    page.Spacer(roller_top);
    page.HStack({.gap = 0, .height = RollerHeight}, [&] {
        if (time_page) {
            page.Spacer(center_x - 175);
            roller(0, Numbers.data(), 24, 110);
            page.Spacer(10);
            roller(1, Numbers.data(), Numbers.size(), 110);
            page.Spacer(10);
            roller(2, Numbers.data(), Numbers.size(), 110);
        } else if (year_month) {
            page.Spacer(center_x - 160);
            roller(0, Years.data(), Years.size(), 170);
            page.Spacer(30);
            roller(1, Numbers.data() + 1, 12, 110);
            clampDateDay();
        } else {
            const auto date = selectedDate();
            page.Spacer(center_x - 70);
            roller(2, Numbers.data() + 1, DateYmd::daysInMonth(date.year, date.month), 140);
        }
    });
    if (_date_time_values != before || preview_indices != before) _date_time_save_failed = false;

    centerText(canvas, 1, center_x, 60, time_page ? "Set Time" : "Set Date", LauncherTitleFont, White);
    drawDateTimePreview(canvas, preview_indices, dt);

    page.Spacer(ConfirmTop - roller_top - RollerHeight);
    if (!drawConfirm(page, year_month ? "Next" : "OK")) return;
    settleDateTime();
    if (year_month) {
        open(Page::Day);
        return;
    }
    auto& hal        = GetHAL();
    const bool saved = time_page ? hal.setTimeHms({uint8_t(_date_time_values[0]), uint8_t(_date_time_values[1]),
                                                   uint8_t(_date_time_values[2])})
                                 : hal.setDateYmd(selectedDate());
    if (saved) {
        open(Page::Menu);
    } else {
        _date_time_save_failed = true;
        _needs_frame           = true;
    }
}

}  // namespace view
