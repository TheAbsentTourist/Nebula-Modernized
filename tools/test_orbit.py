#!/usr/bin/env python3
"""Unit tests for orbit camera math (mirrors source/orbit.lum and main.lum 0.7.4)."""
import math
import unittest

PI = math.pi
PITCH_LIMIT = 1.22173048
TELEPORT = 1000.0
PULL_GRACE = 3
PULL_IN = 0.62
PULL_OUT = 0.08
UP_SMOOTH_RATE = 0.22
UP_SMOOTH_MAX = 0.14
UP_FLIP_GENTLE = 0.048
UP_FLIP_RAMP = 0.698132
WATCH_VERT_SMOOTH = 0.20
WATCH_TANGENT_SMOOTH = 0.47
VIEW_BLEND_TOTAL = 27
IDLE_GRACE = 240
IDLE_RAMP = 165
IDLE_DRIFT_CAP = 0.016


def v3(x, y, z):
    return (float(x), float(y), float(z))


def length(a):
    return math.sqrt(a[0] ** 2 + a[1] ** 2 + a[2] ** 2)


def normal(a):
    l = length(a)
    if l < 1e-6:
        return (0.0, 1.0, 0.0)
    return (a[0] / l, a[1] / l, a[2] / l)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def rotate_around(v, axis, angle):
    if length(axis) < 1e-6:
        return v
    k = normal(axis)
    c, s = math.cos(angle), math.sin(angle)
    return (
        v[0] * c + cross(k, v)[0] * s + k[0] * (dot(k, v) * (1.0 - c)),
        v[1] * c + cross(k, v)[1] * s + k[1] * (dot(k, v) * (1.0 - c)),
        v[2] * c + cross(k, v)[2] * s + k[2] * (dot(k, v) * (1.0 - c)),
    )


def flip_axis_near_180(from_up, view_dir):
    axis = cross(from_up, normal(view_dir))
    if length(axis) < 1e-6:
        axis = cross(from_up, (0.0, 0.0, 1.0))
        if length(axis) < 1e-6 or abs(dot(normal(axis), normal(view_dir))) > 0.98:
            axis = cross(from_up, (1.0, 0.0, 0.0))
    if length(axis) < 1e-6:
        axis = cross(from_up, (0.0, 0.0, 1.0))
    return normal(axis)


def smoothstep01(t):
    x = max(0.0, min(1.0, t))
    return x * x * (3.0 - 2.0 * x)


def adaptive_up_max_step(from_up, to_up):
    total = math.acos(max(-1.0, min(1.0, dot(normal(from_up), normal(to_up)))))
    if total <= UP_FLIP_RAMP:
        return UP_SMOOTH_MAX
    t = (total - UP_FLIP_RAMP) / (PI - UP_FLIP_RAMP)
    return UP_SMOOTH_MAX + (UP_FLIP_GENTLE - UP_SMOOTH_MAX) * smoothstep01(t)


def slerp_up_step(from_up, to_up, rate=UP_SMOOTH_RATE, max_step=UP_SMOOTH_MAX, view_dir=(0.0, 0.0, 1.0)):
    a, b = normal(from_up), normal(to_up)
    d = max(-1.0, min(1.0, dot(a, b)))
    axis = cross(a, b)
    if length(axis) < 1e-6 or d < -0.999:
        axis = flip_axis_near_180(a, view_dir)
    if length(axis) < 1e-6:
        return b, (0.0, 1.0, 0.0), 0.0
    axis = normal(axis)
    total = math.acos(d)
    step = total * max(0.0, min(1.0, rate))
    if max_step > 1e-6:
        step = min(step, max_step)
    next_up = normal(rotate_around(a, axis, step))
    return next_up, axis, step


def slerp_up(from_up, to_up, rate=UP_SMOOTH_RATE, max_step=UP_SMOOTH_MAX, ref_dir=(0.0, 0.0, 1.0)):
    return slerp_up_step(from_up, to_up, rate, max_step, ref_dir)[0]


def smooth_watch_pos(smoothed, raw, up):
    delta = (raw[0] - smoothed[0], raw[1] - smoothed[1], raw[2] - smoothed[2])
    if length(delta) < 1e-6:
        return smoothed
    axis_up = normal(up)
    vert = (axis_up[0] * dot(delta, axis_up), axis_up[1] * dot(delta, axis_up), axis_up[2] * dot(delta, axis_up))
    tangent = (delta[0] - vert[0], delta[1] - vert[1], delta[2] - vert[2])
    return (
        smoothed[0] + vert[0] * WATCH_VERT_SMOOTH + tangent[0] * WATCH_TANGENT_SMOOTH,
        smoothed[1] + vert[1] * WATCH_VERT_SMOOTH + tangent[1] * WATCH_TANGENT_SMOOTH,
        smoothed[2] + vert[2] * WATCH_VERT_SMOOTH + tangent[2] * WATCH_TANGENT_SMOOTH,
    )


def smooth_cam_up(cam, target_up, ref_dir):
    old_up = cam["up"]
    max_step = adaptive_up_max_step(cam["up"], target_up)
    stepped = slerp_up_step(cam["up"], target_up, UP_SMOOTH_RATE, max_step, ref_dir)
    nxt = dict(cam)
    nxt["up"] = stepped[0]
    nxt["dir"] = parallel_transport_dir(cam["dir"], old_up, nxt["up"])
    return nxt


def parallel_transport_dir(d, from_up, to_up):
    a, b = normal(from_up), normal(to_up)
    dd = max(-1.0, min(1.0, dot(a, b)))
    axis = cross(a, b)
    s_ = length(axis)
    if s_ < 1e-6:
        if dd > 0.0:
            return d
        axis = flip_axis_near_180(a, d)
        if length(axis) < 1e-6:
            return d
    elif dd < -0.999:
        axis = flip_axis_near_180(a, d)
    ang = math.atan2(s_, dd)
    return normal(rotate_around(d, axis, ang))


def signed_elevation(offset, up):
    span = length(offset)
    if span < 1e-6:
        return 0.0
    s = max(-1.0, min(1.0, dot(normal(offset), normal(up))))
    flat = (offset[0] - up[0] * dot(offset, up), offset[1] - up[1] * dot(offset, up), offset[2] - up[2] * dot(offset, up))
    horiz = max(length(flat), 1e-6)
    return math.atan2(s * span, horiz)


def clamp_dir_pitch(offset, up):
    span = length(offset)
    if span < 1e-6:
        return (0.0, 0.0, 1.0)
    elev = signed_elevation(offset, up)
    want = max(-PITCH_LIMIT, min(PITCH_LIMIT, elev))
    if abs(want - elev) < 1e-5:
        return normal(offset)
    flat = (offset[0] - up[0] * dot(offset, up), offset[1] - up[1] * dot(offset, up), offset[2] - up[2] * dot(offset, up))
    if length(flat) < 1e-6:
        flat = cross(up, (0.0, 0.0, 1.0))
    flat_dir = normal(flat)
    new_off = (
        (flat_dir[0] * math.cos(want) + up[0] * math.sin(want)) * span,
        (flat_dir[1] * math.cos(want) + up[1] * math.sin(want)) * span,
        (flat_dir[2] * math.cos(want) + up[2] * math.sin(want)) * span,
    )
    return normal(new_off)


def picture_up(d, up):
    axis = normal(up)
    look = normal(d)
    look = (-look[0], -look[1], -look[2])
    right = cross(look, axis)
    if length(right) < 1e-6:
        right = cross(axis, (0.0, 0.0, 1.0))
    picture = axis
    if abs(dot(look, picture)) > 0.98:
        picture = normal(cross(right, look))
    return picture


def dir_from_eye(watch, eye):
    off = (eye[0] - watch[0], eye[1] - watch[1], eye[2] - watch[2])
    span = length(off)
    if span < 1e-6:
        return (0.0, 0.0, 1.0), 400.0
    return normal(off), span


def eye_from_dir(watch, d, dist):
    dd = normal(d)
    return (watch[0] + dd[0] * dist, watch[1] + dd[1] * dist, watch[2] + dd[2] * dist)


def watch_teleported(prev, nxt):
    return length((nxt[0] - prev[0], nxt[1] - prev[1], nxt[2] - prev[2])) > TELEPORT


def snap(watch, eye, up):
    d, dist = dir_from_eye(watch, eye)
    clamped = clamp_dir_pitch((d[0] * dist, d[1] * dist, d[2] * dist), up)
    return {"ready": True, "dir": clamped, "dist": dist, "up": up, "watch": watch}


def step_dist(now, target, rate=0.14):
    return now + (target - now) * max(0.0, min(1.0, rate))


def update_free(cam, watch, game_eye, up):
    _, target_dist = dir_from_eye(watch, game_eye)
    if not cam["ready"]:
        return snap(watch, game_eye, up)
    if watch_teleported(cam["watch"], watch):
        return snap(watch, game_eye, up)
    smoothed_watch = smooth_watch_pos(cam["watch"], watch, up)
    d = clamp_dir_pitch((cam["dir"][0] * cam["dist"], cam["dir"][1] * cam["dist"], cam["dir"][2] * cam["dist"]), up)
    dist = step_dist(cam["dist"], target_dist)
    return {"ready": True, "dir": d, "dist": dist, "up": up, "watch": smoothed_watch}


def camera_change(cam, watch, up):
    if not cam["ready"] or watch_teleported(cam["watch"], watch):
        return cam
    return {**cam, "watch": smooth_watch_pos(cam["watch"], watch, cam["up"])}


def lerp_vec3(a, b, t):
    u = max(0.0, min(1.0, t))
    return (a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u)


def pose_from_orbit(watch, d, dist, up):
    eye = eye_from_dir(watch, d, dist)
    return {"eye": eye, "at": watch, "up": picture_up(d, up)}


def pose_from_game(watch, eye, up):
    pair = dir_from_eye(watch, eye)
    return {"eye": eye, "at": watch, "up": picture_up(pair[0], up)}


def view_blend_step(blend, to_pose):
    if not blend["active"]:
        return to_pose, blend
    nxt = dict(blend)
    nxt["frame"] = blend["frame"] + 1
    u = smoothstep01(nxt["frame"] / VIEW_BLEND_TOTAL)
    look = normal((to_pose["eye"][0] - to_pose["at"][0], to_pose["eye"][1] - to_pose["at"][1], to_pose["eye"][2] - to_pose["at"][2]))
    up = slerp_up(blend["from"]["up"], to_pose["up"], u, 1.0, look)
    out = {
        "eye": lerp_vec3(blend["from"]["eye"], to_pose["eye"], u),
        "at": lerp_vec3(blend["from"]["at"], to_pose["at"], u),
        "up": up,
    }
    if nxt["frame"] >= VIEW_BLEND_TOTAL:
        nxt["active"] = False
        return to_pose, nxt
    return out, nxt


def idle_drift_rate(idle_frames):
    if idle_frames < IDLE_GRACE:
        return 0.0
    t = (idle_frames - IDLE_GRACE) / IDLE_RAMP
    return IDLE_DRIFT_CAP * smoothstep01(t)


def local_up(gravity):
    if length(gravity) < 1e-4:
        return (0.0, 1.0, 0.0)
    g = normal(gravity)
    return (-g[0], -g[1], -g[2])


def player_up(gravity_pull):
    """0.7.4 player_up: radial gravity only (no ground-face blend)."""
    return local_up(gravity_pull)


def smooth_gravity_up(smoothed, raw, ref_dir):
    a = normal(smoothed)
    b = normal(raw)
    rate = UP_SMOOTH_RATE
    align = dot(a, b)
    if align > 0.985:
        rate *= 0.22
    elif align > 0.94:
        rate *= 0.5
    return slerp_up(a, b, rate, adaptive_up_max_step(a, b), ref_dir)


def soften_wall_pull(at, eye, hit, want, clear_span):
    if clear_span < 1.0 or want + 1.0 >= clear_span:
        return want
    to_hit = (hit[0] - at[0], hit[1] - at[1], hit[2] - at[2])
    to_eye = (eye[0] - at[0], eye[1] - at[1], eye[2] - at[2])
    if length(to_hit) < 1.0 or length(to_eye) < 1.0:
        return want
    align = dot(normal(to_hit), normal(to_eye))
    if align < 0.72 and (clear_span - want) > clear_span * 0.22:
        floor = clear_span * 0.74
        if want < floor:
            return floor
    return want


def idle_drift_dir(cam, target_dir, locked, idle, rate):
    if not locked or not idle or rate < 1e-6:
        return cam
    keep = 1.0 - max(0.0, min(1.0, rate))
    d = normal(cam["dir"])
    t = normal(target_dir)
    blended = normal((d[0] * keep + t[0] * rate, d[1] * keep + t[1] * rate, d[2] * keep + t[2] * rate))
    return {**cam, "dir": blended}


def pointer_play_context(in_menu, launcher, hungry, mouse_right_aim):
    if in_menu or launcher or hungry:
        return True
    return mouse_right_aim


def calc_pose_frame(cam, watch, game_eye, gravity_up):
    """One calcPose frame: smooth up+dir once, then update_free_cam (main.lum sequence)."""
    cam = smooth_cam_up(cam, gravity_up, cam["dir"])
    up = cam["up"]
    return update_free(cam, watch, game_eye, up)


def sphere_up_at(elevation_deg, azimuth_deg):
    el = math.radians(elevation_deg)
    az = math.radians(azimuth_deg)
    return normal((math.cos(el) * math.cos(az), math.sin(el), math.cos(el) * math.sin(az)))


def pointer_menu_mode(mode: int) -> bool:
    if mode < 0:
        return False
    if mode <= 9 or mode in (16, 17):
        return True
    return False


def menu_select_pressed(blocked, in_menu, left_pressed):
    return in_menu and left_pressed and not blocked


def menu_click_step(blocked, in_menu, left_down, entered):
    if not in_menu:
        return False
    if entered and left_down:
        return True
    if not left_down:
        return False
    return blocked


def pull_step(now, want, clear, blocked):
    nxt = dict(now)
    target = clear
    if blocked:
        nxt["hit_frames"] = now["hit_frames"] + 1
        already = now["ready"] and now["dist"] + 8.0 < clear
        severe = want < 150.0 or (clear > 1.0 and (clear - want) > clear * 0.4)
        if severe or nxt["hit_frames"] >= PULL_GRACE or already:
            target = want
    else:
        nxt["hit_frames"] = 0
    if not now["ready"]:
        nxt["ready"] = True
        nxt["dist"] = target
        return nxt
    if target < now["dist"]:
        nxt["dist"] = now["dist"] + (target - now["dist"]) * PULL_IN
    else:
        step = (target - now["dist"]) * PULL_OUT
        nxt["dist"] = now["dist"] + step
    return nxt


class DeviceRouting(unittest.TestCase):
    """Keyboard must not treat Z/shake actions as pointer or Star Bits (0.6.0)."""

    def test_keyboard_uses_mouse_only(self):
        using_pad = False
        z_action = True
        shake_action = True
        mouse_right = False
        mouse_left = False

        def pointer_held():
            return z_action if using_pad else mouse_right

        def star_bits():
            return shake_action if using_pad else mouse_left

        self.assertFalse(pointer_held())
        self.assertFalse(star_bits())
        mouse_right = True
        self.assertTrue(pointer_held())
        mouse_left = True
        self.assertTrue(star_bits())

    def test_pad_uses_actions(self):
        using_pad = True
        z_action = True
        mouse_right = False
        self.assertTrue((z_action if using_pad else mouse_right))


class OrbitTests(unittest.TestCase):
    def test_camera_change_continuous(self):
        watch = v3(10, 0, 0)
        eye = v3(10, 0, 400)
        up = v3(0, 1, 0)
        cam = snap(watch, eye, up)
        cam = camera_change(cam, watch, up)
        cam = calc_pose_frame(cam, watch, v3(10, 40, 398), up)
        before = normal((eye[0] - watch[0], eye[1] - watch[1], eye[2] - watch[2]))
        rendered = eye_from_dir(cam["watch"], cam["dir"], cam["dist"])
        after = normal((rendered[0] - cam["watch"][0], rendered[1] - cam["watch"][1], rendered[2] - cam["watch"][2]))
        self.assertGreater(dot(before, after), 0.99)

    def test_free_heading_stable_under_spin(self):
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        d1 = calc_pose_frame(cam, v3(0, 0, 0), v3(40, 0, 398), v3(0, 1, 0))["dir"]
        cam2 = calc_pose_frame(cam, v3(0, 0, 0), v3(400, 0, 0), v3(0, 1, 0))
        self.assertGreater(dot(d1, cam2["dir"]), 0.99)

    def _walk_sphere_elevation(self, deg_per_frame, end_az, tol_rad=0.017):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        up0 = v3(0, 1, 0)
        cam = snap(watch, eye, up0)
        off0 = (cam["dir"][0] * cam["dist"], cam["dir"][1] * cam["dist"], cam["dir"][2] * cam["dist"])
        elev0 = signed_elevation(off0, up0)
        az = 0.0
        while az < end_az - 1e-6:
            az = min(az + deg_per_frame, end_az)
            g_up = sphere_up_at(0, az)
            cam = calc_pose_frame(cam, watch, eye, g_up)
            off = (cam["dir"][0] * cam["dist"], cam["dir"][1] * cam["dist"], cam["dir"][2] * cam["dist"])
            elev = signed_elevation(off, cam["up"])
            self.assertAlmostEqual(elev, elev0, delta=tol_rad, msg=f"{deg_per_frame}°/frame at az={az}")

    def test_sphere_walk_rates_90deg(self):
        for rate in (0.005, 0.01, 0.02, 0.05, 0.1, 0.25, 0.5, 1.0, 2.0):
            with self.subTest(rate=rate):
                self._walk_sphere_elevation(rate, 90.0)

    def test_sphere_walk_rates_180deg(self):
        for rate in (0.005, 0.01, 0.02, 0.05, 0.1, 0.25, 0.5, 1.0, 2.0):
            with self.subTest(rate=rate):
                self._walk_sphere_elevation(rate, 180.0)

    def test_slow_walk_dir_follows_up(self):
        watch, eye, up0 = v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0)
        cam = snap(watch, eye, up0)
        d0 = cam["dir"]
        az = 0.0
        while az < 30.0 - 1e-9:
            az += 0.01
            cam = calc_pose_frame(cam, watch, eye, sphere_up_at(90.0 - az, 90.0))
        turned = math.degrees(math.acos(max(-1.0, min(1.0, dot(d0, cam["dir"])))))
        up_turned = math.degrees(math.acos(max(-1.0, min(1.0, dot(up0, cam["up"])))))
        self.assertAlmostEqual(turned, up_turned, delta=0.5)

    def test_sphere_walk_90_keeps_elevation(self):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        up0 = v3(0, 1, 0)
        cam = snap(watch, eye, up0)
        elev0 = signed_elevation((cam["dir"][0] * cam["dist"], cam["dir"][1] * cam["dist"], cam["dir"][2] * cam["dist"]), up0)
        for az in range(10, 91, 20):
            g_up = sphere_up_at(0, az)
            cam = calc_pose_frame(cam, watch, eye, g_up)
            off = (cam["dir"][0] * cam["dist"], cam["dir"][1] * cam["dist"], cam["dir"][2] * cam["dist"])
            elev = signed_elevation(off, cam["up"])
            self.assertAlmostEqual(elev, elev0, delta=0.08)
            self.assertLess(abs(dot(cam["dir"], cam["up"])), 0.95)

    def test_sphere_walk_180(self):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        cam = snap(watch, eye, v3(0, 1, 0))
        for az in (45, 90, 135, 180):
            g_up = sphere_up_at(0, az)
            cam = calc_pose_frame(cam, watch, eye, g_up)
            self.assertLess(abs(dot(cam["dir"], cam["up"])), 0.92)
            self.assertGreater(dot(cam["dir"], (0, 0, 1)), 0.75)

    def test_wake_seeds_player_up_not_world(self):
        watch = v3(0, 0, 0)
        game_eye = v3(0, 0, -400)
        player_up = v3(0, -1, 0)
        cam = {"ready": False, "dir": (0, 0, 1), "dist": 400, "up": (0, 1, 0), "watch": watch}
        pair = dir_from_eye(watch, game_eye)
        cam["dir"] = pair[0]
        cam["dist"] = pair[1]
        cam["up"] = player_up
        cam = calc_pose_frame(cam, watch, game_eye, player_up)
        self.assertGreater(dot(cam["up"], player_up), 0.99)
        self.assertLess(abs(dot(cam["dir"], cam["up"])), 0.9)

    def test_gravity_flip_180_frames_and_no_gimbal(self):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        cam = snap(watch, eye, v3(0, 1, 0))
        target = v3(0, -1, 0)
        frames = 0
        max_dir_up = 0.0
        while dot(cam["up"], target) < 0.995 and frames < 120:
            cam = calc_pose_frame(cam, watch, eye, target)
            max_dir_up = max(max_dir_up, abs(dot(cam["dir"], cam["up"])))
            pic = picture_up(cam["dir"], cam["up"])
            self.assertLess(abs(dot(normal((-cam["dir"][0], -cam["dir"][1], -cam["dir"][2])), pic)), 0.98)
            frames += 1
        self.assertGreater(frames, 38)
        self.assertLess(frames, 72)
        self.assertLess(max_dir_up, 0.92)

    def test_gravity_flip_179_similar(self):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        cam = snap(watch, eye, v3(0, 1, 0))
        target = normal((0.0, -1.0, 0.017))
        frames = 0
        while dot(cam["up"], target) < 0.99 and frames < 120:
            cam = calc_pose_frame(cam, watch, eye, target)
            self.assertLess(abs(dot(cam["dir"], cam["up"])), 0.95)
            frames += 1
        self.assertGreater(frames, 30)
        self.assertLess(frames, 80)

    def test_teleport_snaps(self):
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        far = v3(2000, 0, 0)
        eye = v3(2000, 100, 350)
        cam = update_free(cam, far, eye, v3(0, 1, 0))
        self.assertAlmostEqual(cam["dist"], length((eye[0] - far[0], eye[1] - far[1], eye[2] - far[2])), delta=1.0)

    def test_watch_bump_damp_vertical(self):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        up = v3(0, 1, 0)
        cam = snap(watch, eye, up)
        bumped = v3(30, 40, 0)
        frame1 = update_free(cam, bumped, bumped + (0, 0, 400), up)
        self.assertLess(frame1["watch"][1], 12.0)
        self.assertLess(frame1["watch"][0], 20.0)
        self.assertGreater(frame1["watch"][0], 10.0)
        settled = frame1
        for _ in range(40):
            settled = update_free(settled, bumped, bumped + (0, 0, 400), up)
        self.assertAlmostEqual(settled["watch"][1], bumped[1], delta=1.5)
        self.assertAlmostEqual(settled["watch"][0], bumped[0], delta=1.5)

    def test_watch_smoothing_no_false_teleport(self):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        cam = snap(watch, eye, v3(0, 1, 0))
        for _ in range(40):
            raw = v3(50.0, 0.0, 0.0)
            cam = update_free(cam, raw, raw + (0, 0, 400), v3(0, 1, 0))
            self.assertFalse(watch_teleported((0, 0, 0), cam["watch"]))

    def test_menu_modes(self):
        self.assertTrue(pointer_menu_mode(4))
        self.assertTrue(pointer_menu_mode(7))
        self.assertFalse(pointer_menu_mode(25))

    def test_menu_left_press_edge(self):
        blocked = menu_click_step(False, True, True, True)
        self.assertTrue(blocked)
        self.assertFalse(menu_select_pressed(blocked, True, True))
        blocked = menu_click_step(blocked, True, False, False)
        blocked = menu_click_step(blocked, True, True, False)
        self.assertFalse(blocked)
        self.assertTrue(menu_select_pressed(blocked, True, True))

    def test_pull_grace(self):
        pull = {"ready": False, "dist": 0.0, "hit_frames": 0}
        pull = pull_step(pull, 400.0, 400.0, False)
        pull = pull_step(pull, 320.0, 400.0, True)
        self.assertAlmostEqual(pull["dist"], 400.0, delta=0.05)

    def test_gravity_flip_smooth(self):
        up = v3(0, 1, 0)
        target = v3(0, -1, 0)
        frames = 0
        while dot(up, target) < 0.995 and frames < 120:
            max_step = adaptive_up_max_step(up, target)
            up = slerp_up(up, target, max_step=max_step)
            frames += 1
            self.assertGreater(length(up), 0.99)
            self.assertLess(length(up), 1.01)
            self.assertFalse(any(math.isnan(c) for c in up))
        self.assertGreater(frames, 38)
        self.assertLess(frames, 72)

    def test_small_tilt_tracks_fast(self):
        to = normal((0.02, 1.0, 0.0))
        once = slerp_up((0.0, 1.0, 0.0), to)
        self.assertGreater(dot(once, to), 0.995)

    def test_parallel_transport_180(self):
        d = (0.0, 0.0, 1.0)
        out = parallel_transport_dir(d, (0.0, 1.0, 0.0), (0.0, -1.0, 0.0))
        self.assertGreater(length(out), 0.99)
        self.assertLess(dot(out, d), -0.9)

    def test_smooth_cam_rotates_dir_with_up(self):
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        tilt = normal((0.15, 1.0, 0.0))
        before_elev = signed_elevation((0, 0, 400), cam["up"])
        cam = smooth_cam_up(cam, tilt, cam["dir"])
        off = (cam["dir"][0] * cam["dist"], cam["dir"][1] * cam["dist"], cam["dir"][2] * cam["dist"])
        after_elev = signed_elevation(off, cam["up"])
        self.assertAlmostEqual(before_elev, after_elev, delta=0.05)
        stale = parallel_transport_dir(cam["dir"], tilt, tilt)
        self.assertGreater(dot(cam["dir"], stale), 0.99)

    def test_flip_duration_about_one_second(self):
        watch = v3(0, 0, 0)
        eye = v3(0, 0, 400)
        cam = snap(watch, eye, v3(0, 1, 0))
        target = v3(0, -1, 0)
        frames = 0
        while dot(cam["up"], target) < 0.995 and frames < 120:
            cam = calc_pose_frame(cam, watch, eye, target)
            frames += 1
        self.assertGreater(frames, 38)
        self.assertLess(frames, 65)

    def test_locked_idle_drift_grace_and_ramp(self):
        self.assertEqual(idle_drift_rate(0), 0.0)
        self.assertEqual(idle_drift_rate(IDLE_GRACE - 1), 0.0)
        self.assertGreater(idle_drift_rate(IDLE_GRACE + 1), 0.0)
        self.assertLess(idle_drift_rate(IDLE_GRACE + IDLE_RAMP // 2), IDLE_DRIFT_CAP)
        self.assertAlmostEqual(idle_drift_rate(IDLE_GRACE + IDLE_RAMP), IDLE_DRIFT_CAP, delta=0.002)

    def test_locked_idle_drift_zero_while_looking(self):
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        d0 = cam["dir"]
        cam = idle_drift_dir(cam, (1.0, 0.0, 0.0), True, False, idle_drift_rate(300))
        self.assertEqual(cam["dir"], d0)

    def test_locked_idle_drift_resets_after_look(self):
        rate = idle_drift_rate(400)
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        cam = idle_drift_dir(cam, (1.0, 0.0, 0.0), True, True, rate)
        cam2 = idle_drift_dir(cam, (1.0, 0.0, 0.0), True, True, 0.0)
        self.assertEqual(cam2["dir"], cam["dir"])

    def test_view_blend_no_instant_snap(self):
        watch = v3(0, 0, 0)
        mod = pose_from_orbit(watch, (0, 0, 1), 400, v3(0, 1, 0))
        game_eye = v3(300, 0, 300)
        game = pose_from_game(watch, game_eye, v3(0, 1, 0))
        blend = {"active": True, "frame": 0, "from": mod}
        mid, _ = view_blend_step(blend, game)
        self.assertLess(length((mid["eye"][0] - game["eye"][0], mid["eye"][1] - game["eye"][1], mid["eye"][2] - game["eye"][2])), length((mod["eye"][0] - game["eye"][0], mod["eye"][1] - game["eye"][1], mod["eye"][2] - game["eye"][2])))
        self.assertGreater(length((mid["eye"][0] - mod["eye"][0], mid["eye"][1] - mod["eye"][1], mid["eye"][2] - mod["eye"][2])), 0.0)

    def test_view_blend_finishes_at_target(self):
        watch = v3(0, 0, 0)
        mod = pose_from_orbit(watch, (0, 0, 1), 400, v3(0, 1, 0))
        game = pose_from_game(watch, v3(200, 0, 350), v3(0, 1, 0))
        blend = {"active": True, "frame": 0, "from": mod}
        out, blend = view_blend_step(blend, game)
        for _ in range(VIEW_BLEND_TOTAL):
            out, blend = view_blend_step(blend, game)
        self.assertFalse(blend["active"])
        self.assertAlmostEqual(out["eye"][0], game["eye"][0], delta=0.5)

    def test_camera_change_smooths_watch(self):
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        moved = v3(40, 0, 0)
        cam = camera_change(cam, moved, v3(0, 1, 0))
        self.assertLess(cam["watch"][0], moved[0])

    def test_player_up_ignores_bumpy_face_normals(self):
        """Ground face normals must not steer player_up; only radial gravity is smoothed."""
        grav_pull = v3(0.02, -1.0, 0.01)
        bump_face = normal((0.35, 1.0, 0.12))
        self.assertGreater(dot(player_up(grav_pull), bump_face), 0.2)
        gravity_path = [
            normal((math.sin(i * 0.07) * 0.12, 1.0, math.cos(i * 0.07) * 0.1)) for i in range(16)
        ]
        cam = {"ready": True, "dir": (0, 0, 1), "dist": 400, "up": (0, 1, 0), "watch": v3(0, 0, 0)}
        watch = v3(10, 0, 0)
        prev_up = cam["up"]
        max_up_step = 0.0
        max_watch_jump = 0.0
        prev_watch = watch
        for pull in gravity_path:
            up_target = player_up(pull)
            cam = smooth_cam_up(cam, up_target, cam["dir"])
            up_step = math.acos(max(-1.0, min(1.0, dot(prev_up, cam["up"]))))
            max_up_step = max(max_up_step, up_step)
            prev_up = cam["up"]
            watch = smooth_watch_pos(watch, (watch[0] + 2.0, watch[1], watch[2]), cam["up"])
            max_watch_jump = max(max_watch_jump, length((watch[0] - prev_watch[0], watch[1] - prev_watch[1], watch[2] - prev_watch[2])))
            prev_watch = watch
        self.assertLess(max_up_step, UP_SMOOTH_MAX + 0.02)
        self.assertLess(max_watch_jump, 2.5)

    def test_pointer_suppressed_during_warp(self):
        self.assertFalse(pointer_play_context(False, False, False, False))

    def test_pointer_on_for_menu_and_aim(self):
        self.assertTrue(pointer_play_context(True, False, False, False))
        self.assertTrue(pointer_play_context(False, True, False, False))
        self.assertTrue(pointer_play_context(False, False, True, False))
        self.assertTrue(pointer_play_context(False, False, False, True))

    def test_dialogue_far_pose_starts_blend_not_cut(self):
        watch = v3(0, 0, 0)
        mod = pose_from_orbit(watch, (0, 0, 1), 120.0, v3(0, 1, 0))
        far_dialogue = pose_from_game(watch, v3(200, 80, 300), v3(0, 1, 0))
        blend = {"active": True, "frame": 0, "from": mod}
        mid, blend = view_blend_step(blend, far_dialogue)
        self.assertTrue(blend["active"])
        self.assertGreater(length((mid["eye"][0] - mod["eye"][0], mid["eye"][1] - mod["eye"][1], mid["eye"][2] - mod["eye"][2])), 0.01)

    def test_gravity_micro_tilt_damped_on_flat(self):
        up = smooth_gravity_up((0, 1, 0), normal((0.08, 0.996, 0.02)), (0, 0, 1))
        self.assertGreater(dot(up, (0, 1, 0)), 0.998)

    def test_side_wall_pull_softened(self):
        at = v3(0, 0, 0)
        eye = v3(0, 50, 400)
        side_hit = v3(180, 40, 120)
        clear_span = length((eye[0] - at[0], eye[1] - at[1], eye[2] - at[2]))
        hit_span = length((side_hit[0] - at[0], side_hit[1] - at[1], side_hit[2] - at[2]))
        raw_want = max(40.0, hit_span - 30.0)
        softened = soften_wall_pull(at, eye, side_hit, raw_want, clear_span)
        self.assertGreater(softened, raw_want)
        self.assertGreater(softened, clear_span * 0.7)


if __name__ == "__main__":
    unittest.main()