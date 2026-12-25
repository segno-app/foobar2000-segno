#pragma once

// Windows' drawing interfaces, and the few words for places that all of our code uses. Measures are logical pixels (1/96 inch).

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <d2d1_3.h>
#include <d2d1_3helper.h>
#include <dwrite_3.h>
#include <wrl/client.h>

#include <algorithm>

namespace segno {

using Microsoft::WRL::ComPtr;
using point = D2D1_POINT_2F;
using rect = D2D1_RECT_F;

constexpr float width(const rect& r) { return r.right - r.left; }
constexpr float height(const rect& r) { return r.bottom - r.top; }
constexpr point centre(const rect& r) { return {(r.left + r.right) / 2, (r.top + r.bottom) / 2}; }
constexpr bool inside(const rect& r, point p) { return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom; }
constexpr rect at(float x, float y, float w, float h) { return {x, y, x + w, y + h}; }
constexpr rect grown(const rect& r, float by) { return {r.left - by, r.top - by, r.right + by, r.bottom + by}; }
constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

} // namespace segno
