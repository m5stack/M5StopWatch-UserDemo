/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <iterator>
#include <mooncake_ui/render/canvas.h>

namespace view {

inline void recordWheelPointerShape(mcui::render::Canvas& canvas, mcui::render::Point center,
                                    const mcui::render::Matrix2D& rotation)
{
    using namespace mcui::render;
    // The silhouette follows the source image's half-alpha contour, centered at its original pivot.
    constexpr static PathVerb Verbs[]{
        PathVerb::kMoveTo,
        PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kCubicTo,
        PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kCubicTo,
        PathVerb::kClose,
    };
    constexpr static PointF Points[]{
        {0.00f, -71.30f},
        {2.80f, -71.30f}, {4.65f, -67.52f}, {6.98f, -66.40f},
        {14.62f, -59.29f}, {21.91f, -51.73f}, {28.12f, -43.30f},
        {35.99f, -32.87f}, {42.50f, -21.03f}, {44.25f, -7.80f},
        {46.42f, 3.87f}, {43.96f, 16.40f}, {37.02f, 25.93f},
        {28.78f, 37.87f}, {14.56f, 45.00f}, {0.00f, 45.00f},
        {-14.56f, 45.00f}, {-28.78f, 37.87f}, {-37.02f, 25.93f},
        {-43.96f, 16.40f}, {-46.42f, 3.87f}, {-44.25f, -7.80f},
        {-42.50f, -21.03f}, {-35.99f, -32.87f}, {-28.12f, -43.30f},
        {-21.91f, -51.73f}, {-14.62f, -59.29f}, {-6.98f, -66.40f},
        {-4.65f, -67.52f}, {-2.80f, -71.30f}, {0.00f, -71.30f},
    };
    constexpr static PathView Silhouette{Verbs, Points, std::size(Verbs), std::size(Points)};
    constexpr int Radius = 15;
    canvas.FillPath(38, Silhouette, Paint::Solid(Color::FromHex(0xffffff)), FillRule::kNonZero, rotation);
    canvas.RoundRect(39, {int16_t(center.x - Radius), int16_t(center.y - Radius), 2 * Radius, 2 * Radius},
                     Radius, Color::FromHex(0x5a5d5a));
}

}  // namespace view
