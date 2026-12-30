// SPDX-License-Identifier: GPL-3.0-only
// Spring-arm collision math (Game/Camera/NebulaOrbitArmCollision.hpp); port of NebulaFreeCam collide.c.
#include "Game/Camera/NebulaOrbitArmCollision.hpp"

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

static f32 lerp(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

int main() {
    using namespace NebulaOrbitArm;

    {
        f32 rate = 0.0f;
        f32 x = 400.0f;
        for (int i = 0; i < 120; i++) {
            x = critSpring(x, 180.0f, &rate, kInSpring, 1.0f / 60.0f);
        }
        expect(near(x, 180.0f, 2.0f), "critSpring settles in toward goal");
        expect(x >= 180.0f - 0.01f, "critSpring does not overshoot inward");
    }

    {
        expect(near(gapFor(0.15f), lerp(kHard, kEase, 0.5f), 1.0f), "gapFor blends hard and ease by facing");
        expect(near(gapFor(1.0f), kEase, 0.01f), "gapFor head-on keeps the ease margin");
        expect(near(gapFor(0.0f), kHard, 0.01f), "gapFor grazing keeps only the hard margin");
    }

    {
        Solid hit{};
        hit.t = 200.0f;
        hit.normal = Vec3f(0.0f, 0.0f, -1.0f);  // the face looks back along the ray
        const Vec3f dir(0.0f, 0.0f, 1.0f);
        const f32 before = beforeSolid(hit, dir);
        expect(near(before, hit.t - kEase, 0.01f), "beforeSolid stops the ease margin short of a head-on face");
    }

    {
        ArmPlayerFrame player{};
        player.pos = Vec3f(0.0f, 0.0f, 0.0f);
        player.tall = Vec3f(0.0f, 1.0f, 0.0f);
        player.leans = player.tall;
        expect(near(bodyGapAt(player, Vec3f(100.0f, 100.0f, 0.0f)), 100.0f, 0.01f), "bodyGap is the distance from the body axis");
        expect(bodyGapAt(player, Vec3f(0.0f, 100.0f, 0.0f)) < 0.01f, "bodyGap is zero inside the body");
    }

    return sFailures == 0 ? 0 : 1;
}