// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from keepvaibin/NebulaFreeCam nebula-free-cam/source/collide.c (GPL-3.0, same author as upstream Nebula).

#include "Game/Camera/NebulaOrbitArmCollision.hpp"

#include "Game/Camera/NebulaOrbitMath.hpp"

#include <cmath>

namespace NebulaOrbitArm {
namespace {

constexpr s32 kFound = 12;
constexpr s32 kTouches = 24;
constexpr f32 kBodyLow = 20.0f;
constexpr f32 kBodyHigh = 245.0f;
constexpr f32 kBodyNear = 76.0f;
constexpr f32 kLiftMost = 320.0f;
constexpr f32 kKeeps = kBodyClear + 4.0f;
constexpr f32 kRises = 175.0f;
constexpr s32 kAheadSteps = 5;

using NebulaOrbit::finiteVec;
using NebulaOrbit::kCamStepDt;
using NebulaOrbit::rotateAround;

f32 clampf(f32 v, f32 lo, f32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

f32 lenOr(const Vec3f& v, f32 fallback) {
    const f32 l = v.length();
    return l > 1.0e-6f ? l : fallback;
}

Vec3f unitOr(const Vec3f& v, const Vec3f& fallback) {
    if (v.squared() < 1.0e-8f) {
        return fallback;
    }
    Vec3f out = v;
    const f32 l = out.length();
    if (l > 1.0e-8f) {
        out /= l;
    }
    return out;
}

Vec3f mad(const Vec3f& a, const Vec3f& b, f32 s) {
    return a + b * s;
}

f32 dot(const Vec3f& a, const Vec3f& b) {
    return a.dot(b);
}

Vec3f plane(const Vec3f& v, const Vec3f& up) {
    return v - up * dot(v, up);
}

Vec3f anySide(const Vec3f& up) {
    if (fabsf(up.x) < 0.9f) {
        return unitOr(Vec3f(1.0f, 0.0f, 0.0f).cross(up), Vec3f(1.0f, 0.0f, 0.0f));
    }
    return unitOr(Vec3f(0.0f, 1.0f, 0.0f).cross(up), Vec3f(0.0f, 1.0f, 0.0f));
}

f32 easeTau(f32 dt, f32 tau) {
    return tau <= 1.0e-5f ? 1.0f : 1.0f - expf(-dt / tau);
}

f32 lerp(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

f32 sat(f32 x) {
    return clampf(x, 0.0f, 1.0f);
}

f32 inMost(f32 dist) {
    return 25.0f + 0.032f * dist;
}

f32 inFastest(f32 dist) {
    return 60.0f + 0.045f * dist;
}

f32 outMost() {
    return 55.0f;
}

bool isFloor(const Vec3f& normal, const Vec3f& up) {
    return dot(normal, up) > 0.5f;
}

bool isTop(const Vec3f& normal, const Vec3f& up) {
    return dot(normal, up) > 0.17f;
}

s32 collectAlong(const ArmMapQueries& map, const Vec3f& from, const Vec3f& dir_unit, f32 len, Solid* out) {
    if (map.collect_along == nullptr || len < 1.0f || !finiteVec(from) || !finiteVec(dir_unit)) {
        return 0;
    }
    return map.collect_along(from, dir_unit, len, out, kFound, map.ctx);
}

bool segmentHit(const ArmMapQueries& map, const Vec3f& from, const Vec3f& to, Solid* out) {
    if (map.segment_hit != nullptr) {
        return map.segment_hit(from, to, out, map.ctx);
    }
    const Vec3f way = to - from;
    const f32 len = way.length();
    if (len < 1.0f) {
        return false;
    }
    const Vec3f dir = way * (1.0f / len);
    Solid all[kFound];
    const s32 count = collectAlong(map, from, dir, len, all);
    if (count <= 0) {
        return false;
    }
    *out = all[0];
    out->t /= len;
    return true;
}

s32 ballTouches(const ArmMapQueries& map, const Vec3f& at, f32 radius, Touch* out) {
    if (map.collect_touches == nullptr || !finiteVec(at)) {
        return 0;
    }
    return map.collect_touches(at, radius, out, kTouches, map.ctx);
}

struct Lump {
    f32 in = 0.0f;
    f32 out = kNoLimit;
    Solid face{};
    bool floor = false;
};

s32 lumpsOn(const ArmMapQueries& map, const Vec3f& pivot, const Vec3f& dir, f32 len, const Vec3f& up, Lump* out) {
    Solid in[kFound];
    Solid back[kFound];
    const s32 ins = collectAlong(map, pivot, dir, len, in);
    if (ins == 0) {
        return 0;
    }
    const s32 outs = collectAlong(map, mad(pivot, dir, len), dir * -1.0f, len, back);
    s32 count = 0;
    s32 deep = 0;
    s32 i = 0;
    s32 k = outs - 1;
    while (i < ins || (k >= 0 && deep > 0)) {
        const f32 leaves = k >= 0 ? len - back[k].t : kNoLimit;
        if (i < ins && in[i].t <= leaves) {
            if (deep++ == 0) {
                out[count].in = in[i].t;
                out[count].out = kNoLimit;
                out[count].face = in[i];
                out[count].floor = isFloor(in[i].normal, up);
                count++;
            }
            i++;
        } else {
            if (deep > 0 && --deep == 0) {
                out[count - 1].out = leaves;
            }
            k--;
        }
    }
    return count;
}

f32 gapFromBody(const Vec3f& off, const Vec3f& along) {
    const f32 along_t = clampf(dot(off, along), kBodyLow, kBodyHigh);
    const Vec3f perp = off - along * along_t;
    return perp.length();
}

struct MotionMemory {
    Vec3f pivot_was{};
    Vec3f fwd_was{};
    Vec3f walk{};
    f32 turn = 0.0f;
    f32 tilt = 0.0f;
    f32 stands_was = 0.0f;
    u32 seen_tick = 0;
    bool knows = false;
};

MotionMemory sMotion{};

void watchMotion(const ArmPlayerFrame& player, const Vec3f& pivot, const Vec3f& fwd, f32 stands, f32 dt) {
    const Vec3f moved = pivot - sMotion.pivot_was;
    const Vec3f axis = unitOr(player.up, Vec3f(0.0f, 1.0f, 0.0f));
    const Vec3f a = unitOr(sMotion.fwd_was, fwd);
    const Vec3f b = unitOr(fwd, fwd);
    const f32 s_cross = a.cross(b).length();
    const f32 d = clampf(dot(a, b), -1.0f, 1.0f);
    const f32 turned = atan2f(s_cross, d) * (dot(a.cross(b), axis) < 0.0f ? -1.0f : 1.0f);

    sMotion.knows = player.contiguous_tick && fabsf(turned) < 0.16f && moved.length() < 90.0f;
    sMotion.seen_tick = player.tick;
    sMotion.pivot_was = pivot;
    sMotion.fwd_was = fwd;
    sMotion.tilt = fabsf(stands - sMotion.stands_was) < 0.1f ? stands - sMotion.stands_was : 0.0f;
    sMotion.stands_was = stands;
    if (!sMotion.knows) {
        sMotion.turn = 0.0f;
        sMotion.walk = Vec3f{};
        return;
    }
    sMotion.turn = fabsf(turned) > fabsf(sMotion.turn) ? turned : lerp(sMotion.turn, turned, 0.25f);
    sMotion.walk = dot(moved, moved) > dot(sMotion.walk, sMotion.walk) ? moved : mad(sMotion.walk, moved - sMotion.walk, 0.25f);
    (void)dt;
}

f32 softAhead(f32 steps) {
    const f32 eased = steps * (steps + 2.0f) * (1.0f / 16.0f);
    return steps < eased ? steps : eased;
}

Vec3f turnDir(const Vec3f& dir, const Vec3f& up, f32 angle) {
    return rotateAround(dir, unitOr(up, up), angle);
}

f32 foreseeRoom(const ArmMapQueries& map, const ArmPlayerFrame& player, const Vec3f& pivot, const Vec3f& dir, f32 dist,
                ArmState& state, bool enabled) {
    if (!enabled || !sMotion.knows) {
        state.arm_haste = 0.0f;
        return dist;
    }
    static const f32 kSteps[kAheadSteps + 1] = {2.0f, 4.0f, 7.0f, 11.0f, 16.0f, 22.0f};
    const Vec3f walk = sMotion.walk;
    const f32 turn = sMotion.turn;
    state.arm_haste *= 0.85f;
    const f32 gives = 0.9f * inMost(dist);
    if (fabsf(turn) * dist + walk.length() < 2.0f) {
        return dist;
    }
    const Vec3f beside = unitOr(walk, Vec3f{}) * clampf(8.0f * walk.length(), 0.0f, 70.0f);
    const f32 now_len = fminf(state.limit, dist);
    f32 most = dist;
    f32 room_was = kNoLimit;
    f32 on_was = 0.0f;
    const Vec3f up = unitOr(player.up, Vec3f(0.0f, 1.0f, 0.0f));
    for (s32 i = 0; i <= kAheadSteps; i++) {
        Solid hit{};
        Solid back{};
        const f32 on = kSteps[i];
        const f32 angle = fabsf(turn) < 1.0e-4f ? 0.0f : fminf(fabsf(turn) * on + 80.0f / dist, 1.396263f);
        const Vec3f goes = walk * on;
        Vec3f from = pivot + goes;
        if (goes.squared() > 1.0f && segmentHit(map, pivot, from, &hit)) {
            from = mad(pivot, goes, hit.t * 0.8f);
        }
        const f32 len = dist + kEase;
        const Vec3f to = mad(mad(from, turnDir(dir, up, turn < 0.0f ? -angle : angle), len), beside);
        f32 room = kNoLimit;
        if (segmentHit(map, from, to, &hit) && !isFloor(hit.normal, up) &&
            !(segmentHit(map, to, from, &back) && (1.0f - back.t - hit.t) * len < kThin)) {
            room = fmaxf(hit.t * len - kEase, 100.0f);
        }
        if (room_was < kNoLimit && room < kNoLimit) {
            most = fminf(most, fminf(room_was + gives * softAhead(on_was), room + gives * softAhead(on)));
            state.arm_haste = fmaxf(state.arm_haste, fmaxf((now_len - room_was) / on_was, (now_len - room) / on));
        }
        room_was = room;
        on_was = on;
    }
    return most;
}

f32 armStep(ArmState& state, f32 goal, f32 dist, f32 ahead, f32 dt) {
    const f32 had = fminf(state.limit, dist);
    f32 len = had;
    state.ahead_room = fminf(ahead, state.ahead_room + inMost(dist));
    if (state.ahead_room < fminf(goal, had)) {
        const f32 haste = clampf(fmaxf(0.14f * (had - state.ahead_room), state.arm_haste), inMost(dist),
                                 fmaxf(inMost(dist), 90.0f));
        const f32 rate =
            fminf(fmaxf(-state.arm_rate, 0.0f) + (state.arm_haste > inMost(dist) ? 0.45f * haste : 0.25f * inMost(dist)),
                  haste);
        len = fmaxf(state.ahead_room, had - rate);
        state.arm_rate = len - had;
        state.limit_wait = kHoldSeconds;
    } else if (goal < had - 0.01f) {
        state.arm_rate = fminf(state.arm_rate, 0.0f);
        len = fmaxf(critSpring(had, goal, &state.arm_rate, kInSpring, dt), had - inFastest(dist));
        state.arm_rate = len - had;
        state.limit_wait = state.player_hidden ? 0.05f : kHoldSeconds;
    } else if (state.limit_wait > 0.0f && had < dist) {
        state.limit_wait -= dt;
        state.arm_rate = 0.0f;
    } else {
        state.arm_rate = fmaxf(state.arm_rate, 0.0f);
        len = fminf(critSpring(had, fminf(goal, state.ahead_room), &state.arm_rate, kOutSpring, dt), had + outMost());
        state.arm_rate = len - had;
    }
    return len;
}

s32 showsPlayer(const ArmMapQueries& map, const Vec3f& from, const Vec3f& pivot, const Vec3f& side, const Vec3f& up) {
    const Vec3f points[5] = {pivot, mad(pivot, side, 38.0f), mad(pivot, side, -38.0f), mad(pivot, up, 35.0f),
                             mad(pivot, up, -70.0f)};
    s32 seen = 0;
    for (s32 i = 0; i < 5; i++) {
        Solid hit{};
        seen += segmentHit(map, from, points[i], &hit) ? 0 : 1;
    }
    return seen;
}

f32 drawBack(const ArmMapQueries& map, const Vec3f& pivot, const Vec3f& dir, f32 s, f32 least, const Vec3f& up) {
    for (s32 pass = 0; pass < 4 && s > least; pass++) {
        Touch near_touch[kTouches];
        const s32 count = ballTouches(map, mad(pivot, dir, s), kEase, near_touch);
        f32 walls = 0.0f;
        f32 floors = 0.0f;
        for (s32 i = 0; i < count; i++) {
            const f32 into = -dot(dir, near_touch[i].normal);
            if (into < 0.02f) {
                continue;
            }
            const f32 by =
                (gapFor(into) * clampf(s / 90.0f, 0.3f, 1.0f) - near_touch[i].clear) / fmaxf(into, kSteep);
            if (isFloor(near_touch[i].normal, up)) {
                floors = fmaxf(floors, by);
            } else {
                walls = fmaxf(walls, by);
            }
        }
        const f32 to = fmaxf(fminf(s - walls, fmaxf(s - floors, fminf(s, kGlideLeast))), least);
        if (s - to < 0.02f) {
            break;
        }
        s = to;
    }
    return s;
}

Vec3f nudgeEye(const ArmMapQueries& map, const Vec3f& at) {
    Vec3f push{};
    for (s32 pass = 0; pass < 2; pass++) {
        Touch near_touch[kTouches];
        const s32 count = ballTouches(map, at + push, kHard, near_touch);
        Vec3f more{};
        for (s32 i = 0; i < count; i++) {
            more = mad(more, near_touch[i].normal, fmaxf(kHard - near_touch[i].clear - dot(more, near_touch[i].normal), 0.0f));
        }
        if (more.squared() < 0.0001f) {
            break;
        }
        push = push + more;
    }
    const f32 len = push.length();
    return len > 2.0f * kHard ? push * ((2.0f * kHard) / len) : push;
}

Vec3f offBody(const ArmMapQueries& map, const ArmPlayerFrame& player, Vec3f eye, const Vec3f& fwd, f32 pitch) {
    const Vec3f up = unitOr(player.up, Vec3f(0.0f, 1.0f, 0.0f));
    const Vec3f off = eye - player.pos;
    const f32 high = dot(off, up);
    const f32 flat = plane(off, up).length();
    if (flat >= kRises || high >= kBodyHigh + kKeeps) {
        return eye;
    }
    Solid hit{};
    f32 lift = flat >= kKeeps ? sat((kRises - flat) / (kRises - kKeeps)) * fmaxf(kBodyHigh - high, 0.0f)
                              : fmaxf(kBodyHigh + sqrtf(fmaxf(kKeeps * kKeeps - flat * flat, 0.0f)) - high, 0.0f);
    lift *= sat((pitch + 0.069813f) / 0.174533f);
    if (lift > 0.1f && segmentHit(map, eye, mad(eye, up, lift + kEase), &hit)) {
        lift = clampf(hit.t * (lift + kEase) - kEase, 0.0f, lift);
    }
    eye = mad(eye, up, lift);
    const f32 over = fmaxf(high + lift - kBodyHigh, 0.0f);
    const f32 wants = sqrtf(fmaxf(kKeeps * kKeeps - over * over, 0.0f));
    const Vec3f level = plane(off, up);
    const f32 along_it = -dot(level, fwd);
    const f32 out = -along_it + sqrtf(fmaxf(along_it * along_it + wants * wants - flat * flat, 0.0f));
    if (flat < wants - 0.1f && out > 0.1f) {
        const Vec3f back = mad(eye, fwd, -(out + kEase));
        eye = mad(eye, fwd, segmentHit(map, eye, back, &hit) ? clampf(hit.t * (out + kEase) - kEase, 0.0f, out) : out);
    }
    return eye;
}

bool isBuried(const ArmMapQueries& map, const ArmState& state, const ArmPlayerFrame& player, const Vec3f& at) {
    Solid hit{};
    return player.tick - state.last_eye_tick != 1u || segmentHit(map, state.last_eye, at, &hit);
}

bool isRail(const ArmMapQueries& map, const Vec3f& top, const Vec3f& up) {
    const Vec3f a = anySide(up) * 45.0f;
    const Vec3f b = up.cross(a);
    for (s32 i = 0; i < 2; i++) {
        const Vec3f from = top + up * 40.0f;
        const Vec3f by = i ? b : a;
        Solid hit{};
        if (!segmentHit(map, from + by, from + by - up * 100.0f, &hit) &&
            !segmentHit(map, from - by, from - by - up * 100.0f, &hit)) {
            return true;
        }
    }
    return false;
}

f32 groundLift(const ArmMapQueries& map, const Vec3f& pivot, const Vec3f& at, const Vec3f& up, f32 gap, s32 under) {
    Solid down[kFound];
    const f32 level = fmaxf(dot(pivot - at, up), 0.0f);
    const f32 high = under ? fmaxf(level, kLiftMost) : fminf(level, 30.0f);
    const f32 deep = 2.0f * kEase;
    const f32 len = high + deep;
    const s32 count = collectAlong(map, mad(at, up, high), up * -1.0f, len, down);
    if (count == 0) {
        return under ? -1.0f : 0.0f;
    }
    Solid roof[kFound];
    const s32 roofs = collectAlong(map, mad(at, up, -deep), up, len + 2.0f * kEase, roof);
    f32 lift = under ? -1.0f : 0.0f;
    for (s32 i = count - 1; i >= 0; i--) {
        if (!isTop(down[i].normal, up)) {
            continue;
        }
        const f32 floor_h = high - down[i].t;
        if (floor_h < 0.0f && i > 0 && down[i - 1].t <= high && isTop(down[i - 1].normal, up)) {
            continue;
        }
        f32 room = kNoLimit;
        for (s32 k = 0; k < roofs; k++) {
            if (roof[k].t - deep > floor_h + 1.0f) {
                room = roof[k].t - deep - floor_h;
                break;
            }
        }
        if (room < 2.0f * kHard || (under < 2 && isRail(map, down[i].pos, up))) {
            continue;
        }
        lift = fmaxf(floor_h + fminf(gap / fmaxf(dot(down[i].normal, up), 0.5f), 0.5f * room), 0.0f);
        break;
    }
    return lift;
}

}  // namespace

ArmState armStateStart() {
    ArmState s{};
    armCollideReset(s);
    return s;
}

void armCollideReset(ArmState& state) {
    state.limit = kNoLimit;
    state.limit_wait = 0.0f;
    state.thin_wait = 0.0f;
    state.pivot_reach = 1.0f;
    state.past_place = 0;
    state.raised = 0.0f;
    state.raise_rate = 0.0f;
    state.arm_rate = 0.0f;
    state.arm_haste = 0.0f;
    state.ahead_room = kNoLimit;
    state.shown_arm = 0.0f;
    state.near_z = kNearPlane;
    state.push = Vec3f{};
    state.last_eye = Vec3f{};
    state.last_eye_tick = 0;
    state.player_hidden = false;
    state.body_clear_hold = 0.0f;
    sMotion = MotionMemory{};
}

f32 critSpring(f32 at, f32 to, f32* rate, f32 omega, f32 dt) {
    const f32 off = at - to;
    const f32 c = *rate * 60.0f + omega * off;
    const f32 e = expf(-omega * dt);
    f32 next = (off + c * dt) * e;
    if ((off > 0.0f) != (next > 0.0f)) {
        next = 0.0f;
    }
    *rate = next - off;
    return to + next;
}

f32 gapFor(f32 into_wall) {
    return lerp(kHard, kEase, sat(into_wall / kSteep));
}

f32 beforeSolid(const Solid& hit, const Vec3f& dir_unit) {
    const f32 into = -dot(dir_unit, hit.normal);
    return hit.t - gapFor(into) / fmaxf(into, kSteep);
}

f32 bodyGapAt(const ArmPlayerFrame& player, const Vec3f& at) {
    const Vec3f off = at - player.pos;
    return fminf(gapFromBody(off, player.tall), gapFromBody(off, player.leans));
}

ArmCollideResult armCollide(ArmState& state, const ArmMapQueries& map, const ArmPlayerFrame& player, Vec3f* pivot,
                            const Vec3f& arm_dir_unit, f32 pitch, f32 dist, f32 fov_y, const ArmOptions& options,
                            f32 dt) {
    ArmCollideResult result{};
    result.near_z = state.near_z;
    if (!options.collision || dist < 1.0f || !finiteVec(*pivot) || !finiteVec(arm_dir_unit)) {
        result.eye = mad(*pivot, arm_dir_unit, dist);
        return result;
    }

    const Vec3f up = unitOr(player.up, Vec3f(0.0f, 1.0f, 0.0f));
    const Vec3f dir = unitOr(arm_dir_unit, Vec3f(0.0f, 0.0f, 1.0f));
    const Vec3f fwd = unitOr(plane(dir * -1.0f, up), dir * -1.0f);

    Solid hit{};
    const Vec3f reach = *pivot - player.center;
    const f32 reach_len = reach.length();
    f32 part = 1.0f;
    if (reach_len > 1.0f && segmentHit(map, player.center, mad(player.center, reach, 1.0f + 26.0f / reach_len), &hit)) {
        part = sat((hit.t * (reach_len + 26.0f) - 26.0f) / reach_len);
    }
    state.pivot_reach = part < state.pivot_reach ? part : lerp(state.pivot_reach, part, easeTau(dt, 0.18f));
    *pivot = mad(player.center, reach, state.pivot_reach);

    Lump lump[kFound];
    const s32 lump_count = lumpsOn(map, *pivot, dir, dist + 2.0f * kEase, up, lump);
    const f32 had = fminf(state.limit, dist);
    s32 place = 0;
    s32 tries = 0;
    f32 goal = dist;
    f32 least = 0.0f;
    const Vec3f side = unitOr(fwd.cross(up), anySide(up));

    for (s32 k = lump_count; k > 0 && place == 0 && tries < 2; k--) {
        if (lump[k - 1].out >= kNoLimit) {
            continue;
        }
        const f32 from = lump[k - 1].out + kHard;
        const f32 to = k < lump_count ? fminf(beforeSolid(lump[k].face, dir), dist) : dist;
        if (to < from + 12.0f) {
            continue;
        }
        tries++;
        if (!options.stay_behind_thin) {
            continue;
        }
        const s32 need = state.past_place ? 3 : 4;
        if (showsPlayer(map, mad(*pivot, dir, to), *pivot, side, up) >= need) {
            place = k;
            goal = to;
            least = from;
        }
    }
    state.past_place = place;
    s32 inside = -1;
    for (s32 k = 0; k < lump_count; k++) {
        if (had > lump[k].in - 1.0f && had < lump[k].out) {
            inside = k;
        }
    }
    s32 behind = -1;
    if (inside >= 0 && had > lump[inside].in + 2.0f * kEase && lump[inside].out - lump[inside].in > 400.0f &&
        !isBuried(map, state, player, mad(*pivot, dir, had))) {
        behind = inside;
        inside = -1;
    }
    s32 holds = 0;
    f32 in_soon = goal;
    if (place == 0 && lump_count > 0) {
        goal = fminf(beforeSolid(lump[0].face, dir), dist);
        if (isFloor(lump[0].face.normal, up)) {
            goal = fmaxf(goal, fminf(kGlideLeast, dist));
        }
        goal = fmaxf(goal, 0.0f);
        in_soon = goal;
        if (had > lump[0].in && inside < 0 && state.thin_wait < kThinPassSeconds) {
            state.thin_wait += dt;
            goal = had;
            holds = 1;
        }
    }
    if (!holds) {
        goal = drawBack(map, *pivot, dir, goal, least, up);
        if (place > 0 || lump_count == 0 || had <= lump[0].in) {
            state.thin_wait = 0.0f;
        }
    }

    const f32 stands = pitch;
    watchMotion(player, *pivot, fwd, stands, dt);
    const f32 ahead = foreseeRoom(map, player, *pivot, dir, dist, state, options.foresee);
    f32 len = armStep(state, goal, dist, ahead, dt);
    f32 lift = 0.0f;
    Vec3f eye = mad(*pivot, dir, len);

    for (s32 k = lump_count - 1; k >= 0; k--) {
        const Lump* it = &lump[k];
        const f32 into = -dot(dir, it->face.normal);
        const f32 from = it->in - kHard / fmaxf(into, kSteep);
        const f32 to = it->out + kHard;
        if (len <= from || (len >= to)) {
            continue;
        }
        if (k == behind && (holds || len > fmaxf(goal, it->in) + kEase)) {
            continue;
        }
        const f32 leaps = goal >= to && to <= dist ? to : fmaxf(from, 0.0f);
        const f32 goes = fabsf(leaps - len);
        if (goes > 60.0f && it->out - it->in > 400.0f) {
            continue;
        }
        if (dot(it->face.normal, up) > -0.2f && (it->floor || goes > 60.0f)) {
            f32 by = groundLift(map, *pivot, eye, up, gapFor(into), len > it->in ? 1 : 0);
            const bool rail = by < 0.0f;
            if (rail && goes > 60.0f) {
                by = groundLift(map, *pivot, eye, up, kHard, 2);
            }
            if (by >= 0.0f && (!it->floor || by < fminf(goes, kLiftMost))) {
                lift = fmaxf(lift, by);
                continue;
            }
        }
        len = leaps;
        eye = mad(*pivot, dir, len);
        lift = 0.0f;
    }

    if (len < had && state.arm_rate > len - had) {
        state.arm_rate = 0.0f;
    }
    state.limit = len >= dist - 0.5f ? kNoLimit : len;
    state.shown_arm = len;

    const f32 eased = critSpring(state.raised, lift, &state.raise_rate, lift > state.raised ? 18.0f : 9.0f, dt);
    state.raised = fmaxf(eased, behind < 0 ? lift : 0.0f);
    eye = offBody(map, player, mad(eye, up, state.raised), fwd, pitch);
    Vec3f push = nudgeEye(map, eye);
    Touch still[kTouches];
    for (s32 i = 1; i < 8 && push.squared() > 1.0f; i++) {
        if (ballTouches(map, eye + push, 0.6f * kHard, still) == 0) {
            break;
        }
        eye = mad(*pivot, dir, len * (1.0f - static_cast< f32 >(i) / 8.0f));
        push = nudgeEye(map, eye);
    }
    eye = eye + push;

    const f32 gap = bodyGapAt(player, eye);
    state.body_clear_hold = gap < kBodyClear ? 0.0f : state.body_clear_hold + dt;
    result.hide_player_body = gap < kBodyClear || (state.player_hidden && gap < kBodyClear + 8.0f && state.body_clear_hold < 0.2f);
    state.player_hidden = result.hide_player_body;

    result.eye = eye;
    result.near_z = fminf(kNearPlane, fmaxf(kNearLeast, bodyGapAt(player, eye) - kBodyNear));
    state.near_z = result.near_z;
    state.push = push;
    state.last_eye = eye;
    state.last_eye_tick = player.tick;
    (void)fov_y;
    return result;
}

}  // namespace NebulaOrbitArm