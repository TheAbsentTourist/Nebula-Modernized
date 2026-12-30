// SPDX-License-Identifier: GPL-3.0-only
// Zoom presets and wheel scaling adapted from keepvaibin/NebulaFreeCam (GPL-3.0), camera.c.

#include "Game/Camera/NebulaOrbitZoom.hpp"

#include "Game/Camera/NebulaOrbitMath.hpp"

#include <cmath>

namespace NebulaOrbit {

namespace {

constexpr ZoomPresetSample kPresets[3] = {
    {420.0f, 12.0f, -3.0f},
    {1050.0f, 20.0f, 0.0f},
    {2200.0f, 29.0f, 6.0f},
};

f32 saturate01(f32 t) {
    if (t <= 0.0f) {
        return 0.0f;
    }
    if (t >= 1.0f) {
        return 1.0f;
    }
    return t;
}

f32 smooth01(f32 t) {
    const f32 s = saturate01(t);
    return s * s * (3.0f - 2.0f * s);
}

f32 lerp(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

f32 expEase(f32 dt, f32 tau) {
    if (tau <= 1.0e-6f) {
        return 1.0f;
    }
    return 1.0f - std::exp(-dt / tau);
}

}  // namespace

ZoomPresetSample zoomPresetSample(ZoomPreset preset) {
    const s32 i = preset == ZoomPreset::Close ? 0 : preset == ZoomPreset::Far ? 2 : 1;
    return kPresets[i];
}

f32 zoomPresetDistance(ZoomPreset preset) {
    return zoomPresetSample(preset).dist;
}

f32 zoomPlace(f32 dist) {
    if (dist <= kPresets[1].dist) {
        return saturate01((dist - kPresets[0].dist) / (kPresets[1].dist - kPresets[0].dist));
    }
    return 1.0f + saturate01((dist - kPresets[1].dist) / (kPresets[2].dist - kPresets[1].dist));
}

f32 presetPitchDegrees(f32 dist) {
    const f32 place = zoomPlace(dist);
    if (place <= 1.0f) {
        return lerp(kPresets[0].pitch_deg, kPresets[1].pitch_deg, place);
    }
    return lerp(kPresets[1].pitch_deg, kPresets[2].pitch_deg, place - 1.0f);
}

f32 presetFovDelta(f32 dist) {
    const f32 place = zoomPlace(dist);
    if (place <= 1.0f) {
        return lerp(kPresets[0].fov_delta, 0.0f, smooth01(place));
    }
    return lerp(0.0f, kPresets[2].fov_delta, smooth01(place - 1.0f));
}

ZoomPreset nearestZoomPreset(f32 dist_to) {
    s32 best = 0;
    for (s32 i = 1; i < 3; i++) {
        if (std::fabs(kPresets[i].dist - dist_to) < std::fabs(kPresets[best].dist - dist_to)) {
            best = i;
        }
    }
    return static_cast< ZoomPreset >(best);
}

f32 clampZoomDistance(f32 dist) {
    if (dist < kZoomNearest) {
        return kZoomNearest;
    }
    if (dist > kZoomFarthest) {
        return kZoomFarthest;
    }
    return dist;
}

f32 zoomWheelDistance(f32 dist_to, f32 notches) {
    if (notches > 20.0f) {
        notches = 20.0f;
    }
    if (notches < -20.0f) {
        notches = -20.0f;
    }
    return clampZoomDistance(dist_to * std::exp(-kZoomNotch * notches));
}

f32 zoomCycleDistance(f32 dist_to) {
    const ZoomPreset next = static_cast< ZoomPreset >((static_cast< s32 >(nearestZoomPreset(dist_to)) + 1) % 3);
    return zoomPresetDistance(next);
}

f32 smoothZoomDistance(f32 dist, f32 dist_to, f32 tau) {
    const f32 target = clampZoomDistance(dist_to);
    return dist + (target - dist) * expEase(kCamStepDt, tau);
}

Vec3f dirFromHeadingPitch(const Vec3f& heading, const Vec3f& up, f32 pitch) {
    Vec3f flat = heading;
    if (up.squared() > 1.0e-8f) {
        const f32 along = flat.dot(up);
        flat = flat - up * along;
    }
    if (flat.squared() < 1.0e-8f) {
        flat.set(0.0f, 0.0f, 1.0f);
    }
    flat.normalize();
    const f32 c = std::cos(pitch);
    const f32 s = std::sin(pitch);
    Vec3f dir = flat * c;
    if (up.squared() > 1.0e-8f) {
        dir = dir - up * s;
    }
    if (dir.squared() < 1.0e-8f) {
        return flat;
    }
    dir.normalize();
    return dir;
}

}  // namespace NebulaOrbit