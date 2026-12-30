// SPDX-License-Identifier: GPL-3.0-only
#include "Game/Camera/NebulaOrbitRecenter.hpp"
#include "Game/Camera/NebulaOrbitZoom.hpp"

#include <math.h>
#include <stdio.h>

namespace {
int sFailures;

void expect(bool ok, const char* what) {
    if (!ok) {
        printf("FAIL %s\n", what);
        sFailures++;
    }
}

bool near(f32 a, f32 b, f32 tol) {
    return fabsf(a - b) <= tol * (1.0f + fabsf(b));
}
}  // namespace

int main() {
    using namespace NebulaOrbit;

    expect(near(zoomPresetDistance(ZoomPreset::Close), 420.0f, 1.0f), "close preset distance");
    expect(near(zoomPresetDistance(ZoomPreset::Far), 2200.0f, 1.0f), "far preset distance");
    expect(zoomWheelDistance(1050.0f, 1.0f) < 1050.0f, "wheel in moves closer");
    expect(zoomWheelDistance(1050.0f, -1.0f) > 1050.0f, "wheel out moves farther");
    expect(nearestZoomPreset(400.0f) == ZoomPreset::Close, "nearest preset close");
    expect(nearestZoomPreset(2000.0f) == ZoomPreset::Far, "nearest preset far");

    RecenterEase ease = recenterEaseBegin(Vec3f(0.0f, 0.0f, 1.0f), 0.2f, 0.28f);
    Vec3f dir(0.0f, 0.0f, 1.0f);
    Vec3f up(0.0f, 1.0f, 0.0f);
    bool finished = false;
    for (s32 i = 0; i < 30 && !finished; i++) {
        const RecenterEaseStep stepped = recenterEaseStep(ease, dir, up);
        dir = stepped.dir;
        ease = stepped.ease;
        finished = stepped.done;
    }
    expect(finished, "recenter ease completes");

    return sFailures == 0 ? 0 : 1;
}