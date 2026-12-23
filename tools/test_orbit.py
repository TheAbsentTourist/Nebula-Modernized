#!/usr/bin/env python3
"""Unit tests for orbit camera math (mirrors source/orbit.lum and modes.lum)."""
import math
import unittest

PI = math.pi
PITCH_LIMIT = 1.22173048
TELEPORT = 1000.0
PULL_GRACE = 3
PULL_IN = 0.62
PULL_OUT = 0.08
UP_SMOOTH_RATE = 0.14
UP_SMOOTH_MAX = 0.105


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


def flip_axis(from_up, ref_dir):
    axis = cross(from_up, normal(ref_dir))
    if length(axis) < 1e-6:
        axis = cross(from_up, (0.0, 0.0, 1.0))
    if length(axis) < 1e-6:
        axis = cross(from_up, (1.0, 0.0, 0.0))
    return normal(axis)


def slerp_up(from_up, to_up, rate=UP_SMOOTH_RATE, max_step=UP_SMOOTH_MAX, ref_dir=(0.0, 0.0, 1.0)):
    a, b = normal(from_up), normal(to_up)
    d = max(-1.0, min(1.0, dot(a, b)))
    if d > 0.9999:
        return b
    axis = cross(a, b)
    if length(axis) < 1e-6 or d < -0.999:
        axis = flip_axis(a, ref_dir)
    if length(axis) < 1e-6:
        return b
    axis = normal(axis)
    total = math.acos(d)
    step = total * max(0.0, min(1.0, rate))
    if max_step > 1e-6:
        step = min(step, max_step)
    return normal(rotate_around(a, axis, step))


def parallel_transport_dir(d, from_up, to_up):
    a, b = normal(from_up), normal(to_up)
    dd = max(-1.0, min(1.0, dot(a, b)))
    axis = cross(a, b)
    if length(axis) < 1e-6 or dd < -0.999:
        axis = flip_axis(a, d)
    if length(axis) < 1e-6:
        return d
    ang = math.acos(dd)
    return normal(rotate_around(d, axis, ang))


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
    return {"ready": True, "dir": d, "dist": dist, "up": up, "watch": watch}


def step_dist(now, target, rate=0.14):
    return now + (target - now) * max(0.0, min(1.0, rate))


def update_free(cam, watch, game_eye, up):
    _, target_dist = dir_from_eye(watch, game_eye)
    if not cam["ready"]:
        return snap(watch, game_eye, up)
    if watch_teleported(cam["watch"], watch):
        return snap(watch, game_eye, up)
    d = parallel_transport_dir(cam["dir"], cam["up"], up)
    dist = step_dist(cam["dist"], target_dist)
    return {"ready": True, "dir": d, "dist": dist, "up": up, "watch": watch}


def camera_change(cam, watch, up):
    if not cam["ready"] or watch_teleported(cam["watch"], watch):
        return cam
    return {
        **cam,
        "watch": watch,
        "up": up,
        "dir": parallel_transport_dir(cam["dir"], cam["up"], up),
    }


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
        shake_action = False
        mouse_right = False
        self.assertTrue((z_action if using_pad else mouse_right))


class OrbitTests(unittest.TestCase):
    def test_camera_change_continuous(self):
        watch = v3(10, 0, 0)
        eye = v3(10, 0, 400)
        up = v3(0, 1, 0)
        cam = snap(watch, eye, up)
        cam = camera_change(cam, watch, up)
        cam = update_free(cam, watch, v3(10, 40, 398), up)
        before = normal((eye[0] - watch[0], eye[1] - watch[1], eye[2] - watch[2]))
        rendered = eye_from_dir(watch, cam["dir"], cam["dist"])
        after = normal((rendered[0] - watch[0], rendered[1] - watch[1], rendered[2] - watch[2]))
        self.assertGreater(dot(before, after), 0.99)

    def test_free_heading_stable_under_spin(self):
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        d1 = update_free(cam, v3(0, 0, 0), v3(40, 0, 398), v3(0, 1, 0))["dir"]
        cam2 = update_free(cam, v3(0, 0, 0), v3(400, 0, 0), v3(0, 1, 0))
        self.assertGreater(dot(d1, cam2["dir"]), 0.99)

    def test_teleport_snaps(self):
        cam = snap(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0))
        far = v3(2000, 0, 0)
        eye = v3(2000, 100, 350)
        cam = update_free(cam, far, eye, v3(0, 1, 0))
        self.assertAlmostEqual(cam["dist"], length((eye[0] - far[0], eye[1] - far[1], eye[2] - far[2])), delta=1.0)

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
        while dot(up, target) < 0.995 and frames < 80:
            up = slerp_up(up, target)
            frames += 1
            self.assertGreater(length(up), 0.99)
            self.assertLess(length(up), 1.01)
            self.assertFalse(any(math.isnan(c) for c in up))
        self.assertGreater(frames, 10)
        self.assertLess(frames, 50)

    def test_small_tilt_tracks_fast(self):
        to = normal((0.02, 1.0, 0.0))
        once = slerp_up((0.0, 1.0, 0.0), to)
        self.assertGreater(dot(once, to), 0.995)

    def test_parallel_transport_180(self):
        d = (0.0, 0.0, 1.0)
        out = parallel_transport_dir(d, (0.0, 1.0, 0.0), (0.0, -1.0, 0.0))
        self.assertGreater(length(out), 0.99)
        self.assertLess(dot(out, d), -0.9)


if __name__ == "__main__":
    unittest.main()