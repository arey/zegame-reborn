// SPDX-License-Identifier: GPL-3.0-or-later
//
// Colour arithmetic of the software renderer, on XRGB8888 pixels.
#pragma once

#include <cstdint>

namespace zg {

// The original compared colours after their reduction to RGB 5:6:5: a pixel close to the colour
// key was transparent too. The same precision keeps the same pixels transparent.
constexpr uint32_t kKeyMask = 0x00F8FCF8;

constexpr bool sameColor(uint32_t a, uint32_t b) {
    return (a & kKeyMask) == (b & kKeyMask);
}

// Drop shadow of the sprites: half of the background.
constexpr uint32_t shadowPixel(uint32_t background) {
    return (background >> 1) & 0x007F7F7F;
}

// Night filter: red and green are halved, blue is kept.
constexpr uint32_t nightPixel(uint32_t pixel) {
    return ((pixel >> 1) & 0x007F7F00) | (pixel & 0x000000FF);
}

namespace detail {

template <class Channel> constexpr uint32_t mix(uint32_t a, uint32_t b, Channel channel) {
    return (channel((a >> 16) & 0xFF, (b >> 16) & 0xFF) << 16) |
           (channel((a >> 8) & 0xFF, (b >> 8) & 0xFF) << 8) | channel(a & 0xFF, b & 0xFF);
}

} // namespace detail

// SpriteDrawTransluenceClip(): the original divides by 256, so it darkens very slightly.
constexpr uint32_t translucentPixel(uint32_t source, uint32_t background, uint32_t alpha) {
    return detail::mix(source, background, [alpha](uint32_t s, uint32_t d) {
        return (s * alpha + d * (255 - alpha)) >> 8;
    });
}

// Direct3D SRCALPHA / INVSRCALPHA.
constexpr uint32_t alphaBlendPixel(uint32_t source, uint32_t background, uint32_t alpha) {
    return detail::mix(source, background, [alpha](uint32_t s, uint32_t d) {
        return (s * alpha + d * (255 - alpha) + 127) / 255;
    });
}

// Direct3D ONE / ONE.
constexpr uint32_t additivePixel(uint32_t source, uint32_t background) {
    return detail::mix(source, background,
                       [](uint32_t s, uint32_t d) { return s + d > 255 ? 255 : s + d; });
}

// Direct3D MODULATE: the texture is tinted by the vertex colour.
constexpr uint32_t modulatePixel(uint32_t texel, uint32_t color) {
    return detail::mix(texel, color, [](uint32_t t, uint32_t c) { return (t * c + 127) / 255; });
}

} // namespace zg
