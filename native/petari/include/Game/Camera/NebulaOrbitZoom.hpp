// SPDX-License-Identifier: GPL-3.0-only
// Zoom presets and wheel scaling adapted from keepvaibin/NebulaFreeCam (GPL-3.0), camera.c.

#pragma once

#include <nebula_geometry.hpp>

namespace NebulaOrbit {

constexpr f32 kZoomNearest = 360.0f;
constexpr f32 kZoomFarthest = 2500.0f;
constexpr f32 kZoomNotch = 0.13f;
constexpr f32 kBaseFov = 45.0f;

enum class ZoomPreset : s32 { Close = 0, Normal = 1, Far = 2 };

struct ZoomPresetSample {
    f32 dist = 1050.0f;
    f32 pitch_deg = 20.0f;
    f32 fov_delta = 0.0f;
};

ZoomPresetSample zoomPresetSample(ZoomPreset preset);
f32 zoomPresetDistance(ZoomPreset preset);

// 0 close, 1 normal, 2 far, fractional between presets.
f32 zoomPlace(f32 dist);
f32 presetPitchDegrees(f32 dist);
f32 presetFovDelta(f32 dist);

ZoomPreset nearestZoomPreset(f32 dist_to);
f32 clampZoomDistance(f32 dist);
f32 zoomWheelDistance(f32 dist_to, f32 notches);
f32 zoomCycleDistance(f32 dist_to);
f32 smoothZoomDistance(f32 dist, f32 dist_to, f32 tau);

// Build a look direction from a horizontal heading and pitch above the horizon (radians).
Vec3f dirFromHeadingPitch(const Vec3f& heading, const Vec3f& up, f32 pitch);

}  // namespace NebulaOrbit