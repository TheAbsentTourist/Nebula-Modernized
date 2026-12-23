#!/usr/bin/env python3
"""Simulate MarioJump::procJump vertical integration for hip-drop boost tuning."""

from __future__ import annotations

import math
from dataclasses import dataclass


@dataclass(frozen=True)
class MarioConst:
    name: str
    mJumpHeight0: float
    mGravityJumping0: float
    mGravityRatioA: float
    mSpinJumpHeight: float
    mSpinJumpGravity: float


MARIO = MarioConst("Mario", 22.0, 1.8, 0.5, 12.0, 0.25)
LUIGI = MarioConst("Luigi", 22.0, 1.6, 0.5, 12.35, 0.45)


def use_connect_gravity(
    *,
    at_start: bool,
    jump_held: bool,
    digital_jump: bool,
    is_rising: bool,
    jump_kind: int,
    invincible_jump: int,
    tornado_boost_timer: int = 0,
    tornado_boost_timer_thresh: int = 0x10,
) -> bool:
    if jump_held and not digital_jump and jump_kind == 9 and is_rising:
        return True
    if at_start or jump_held or digital_jump or (not is_rising) or jump_kind == 2:
        return True
    if jump_kind == 8 and invincible_jump == 0:
        if tornado_boost_timer == 0:
            return True
        return tornado_boost_timer > (tornado_boost_timer_thresh - 0x10)
    return False


def jump_acceleration(jump_kind: int, invincible_jump: int, is_rising: bool, table: MarioConst) -> float:
    acc = table.mGravityJumping0 if jump_kind == 0 else 0.0
    if jump_kind == 8 and invincible_jump == 1:
        acc = table.mSpinJumpGravity
    if jump_kind == 8 and not is_rising:
        acc *= 0.25
    return acc


def simulate_apex_height(
    table: MarioConst,
    *,
    initial_up: float,
    jump_kind: int = 0,
    invincible_jump: int = 0,
    jump_held: bool = True,
    digital_jump: bool = False,
    at_start_first: bool = True,
    max_frames: int = 500,
) -> tuple[float, int]:
    """Return peak height (sum of upward speed each frame) and frame count to apex."""
    up = initial_up  # upward scalar along -gravity
    height = 0.0
    peak = 0.0
    at_start = at_start_first
    is_rising = up > 0.0

    for _ in range(max_frames):
        if up <= 0.0 and not at_start:
            break

        height += up
        if height > peak:
            peak = height

        connect = use_connect_gravity(
            at_start=at_start,
            jump_held=jump_held,
            digital_jump=digital_jump,
            is_rising=is_rising,
            jump_kind=jump_kind,
            invincible_jump=invincible_jump,
        )
        g_scale = table.mGravityRatioA if connect else 1.0
        acc = jump_acceleration(jump_kind, invincible_jump, is_rising, table)
        up -= acc * g_scale
        is_rising = up > 0.0
        at_start = False

    return peak, _

def simulate_normal_then_spin_at_apex(table: MarioConst) -> float:
    """Normal jump with A held, spin exactly when upward speed hits zero after rise."""
    up = table.mJumpHeight0
    height = 0.0
    jump_kind = 0
    invincible_jump = 0
    jump_held = True
    digital_jump = False
    at_start = True
    is_rising = True
    phase = "normal"

    for frame in range(500):
        height += up
        connect = use_connect_gravity(
            at_start=at_start,
            jump_held=jump_held,
            digital_jump=digital_jump,
            is_rising=is_rising,
            jump_kind=jump_kind,
            invincible_jump=invincible_jump,
        )
        g_scale = table.mGravityRatioA if connect else 1.0
        acc = jump_acceleration(jump_kind, invincible_jump, is_rising, table)
        up -= acc * g_scale
        was_rising = is_rising
        is_rising = up > 0.0
        at_start = False

        if phase == "normal" and was_rising and not is_rising:
            # Apex spin: trySpinJump(false) -> kind 8, invincible 1, reset vertical to spin height
            jump_kind = 8
            invincible_jump = 1
            up = table.mSpinJumpHeight
            is_rising = True
            digital_jump = False
            jump_held = True
            at_start = True
            phase = "spin"

        if phase == "spin" and not is_rising:
            return height

    return height


def simulate_hip_drop_boosted(
    table: MarioConst,
    boost: float,
) -> float:
    """tryJump (one procJump frame) then add boost along -gravity."""
    up = table.mJumpHeight0
    height = 0.0
    jump_kind = 0
    invincible_jump = 0
    jump_held = True
    digital_jump = False
    at_start = True
    is_rising = True
    boost_applied = False

    for frame in range(500):
        height += up

        connect = use_connect_gravity(
            at_start=at_start,
            jump_held=jump_held,
            digital_jump=digital_jump,
            is_rising=is_rising,
            jump_kind=jump_kind,
            invincible_jump=invincible_jump,
        )
        g_scale = table.mGravityRatioA if connect else 1.0
        acc = jump_acceleration(jump_kind, invincible_jump, is_rising, table)
        up -= acc * g_scale
        is_rising = up > 0.0
        at_start = False

        if not boost_applied:
            up += boost
            height += boost  # addVelocity(boost) same frame after first procJump
            boost_applied = True
            is_rising = up > 0.0

        if not is_rising and boost_applied:
            return height

    return height


def solve_boost(table: MarioConst) -> float:
    target = simulate_normal_then_spin_at_apex(table)
    lo, hi = 0.0, 80.0
    for _ in range(60):
        mid = (lo + hi) * 0.5
        if simulate_hip_drop_boosted(table, mid) < target:
            lo = mid
        else:
            hi = mid
    boost = (lo + hi) * 0.5
    # closed-form estimate: extra apex from adding dv at start ~ v^2/(2g)
    g_eff = table.mGravityJumping0 * table.mGravityRatioA
    h_normal = simulate_apex_height(table, initial_up=table.mJumpHeight0)[0]
    h_spin = simulate_apex_height(
        table,
        initial_up=table.mSpinJumpHeight,
        jump_kind=8,
        invincible_jump=1,
    )[0]
    print(
        f"{table.name}: h_normal={h_normal:.4f} h_spin_only={h_spin:.4f} "
        f"combo={target:.4f} boost={boost:.4f} "
        f"cont_v~{math.sqrt(2*g_eff*(target-h_normal)):.4f}"
    )
    got = simulate_hip_drop_boosted(table, boost)
    print(f"  verify boosted={got:.4f} delta={got-target:.6f}")
    return boost


def report_character(table: MarioConst) -> None:
    g_eff = table.mGravityJumping0 * table.mGravityRatioA
    h_n = simulate_apex_height(table, initial_up=table.mJumpHeight0)[0]
    h_s = simulate_apex_height(
        table,
        initial_up=table.mSpinJumpHeight,
        jump_kind=8,
        invincible_jump=1,
    )[0]
    combo = simulate_normal_then_spin_at_apex(table)
    boost = solve_boost(table)
    print(f"\n=== {table.name} ===")
    print(f"mJumpHeight[0]={table.mJumpHeight0} mGravityJumping[0]={table.mGravityJumping0}")
    print(f"mGravityRatioA={table.mGravityRatioA} -> g_eff={g_eff} per frame (A held / connect)")
    print(f"mSpinJumpHeight={table.mSpinJumpHeight} mSpinJumpGravity={table.mSpinJumpGravity}")
    print(f"spin rise g_eff={table.mSpinJumpGravity * table.mGravityRatioA} fall g_eff={table.mSpinJumpGravity * 0.25 * table.mGravityRatioA}")
    print(f"Discrete apex: normal={h_n:.2f} spin add-on segment={combo - h_n:.2f} combo={combo:.2f}")
    print(f"Hip-drop boost scalar (along -mGravityVec): {boost:.4f}")
    print(f"Boosted single jump apex: {simulate_hip_drop_boosted(table, boost):.2f} (matches combo within float)")


# --- Odyssey-style hip-drop jump window / pre-input timing (mirrors NebulaModernizedJump) ---
HIP_DROP_JUMP_PERMIT_BEGIN = 5
HIP_DROP_LAND_CANCEL = 24
HIP_DROP_JUMP_PERMIT_END = 30
HIP_DROP_JUMP_PRE_INPUT_BUFFER = 5
HIP_DROP_SPIN_LAND_CANCEL = 0x2D


@dataclass
class HipDropJumpSimState:
    window_active: bool = False
    boost_applied: bool = False
    pre_input_buffer: int = 0
    on_ground: bool = True
    land_timer: int = 0
    hip_drop_land_anim: bool = False
    spin_land_anim: bool = False
    jump_success: bool = False


def reset_hip_drop_jump_state(state: HipDropJumpSimState) -> None:
    state.window_active = False
    state.boost_applied = False
    state.pre_input_buffer = 0


def on_hip_drop_touchdown(state: HipDropJumpSimState) -> None:
    state.window_active = True
    state.boost_applied = False
    state.land_timer = 0


def register_pre_input(state: HipDropJumpSimState) -> None:
    state.pre_input_buffer = HIP_DROP_JUMP_PRE_INPUT_BUFFER


def tick_pre_input(state: HipDropJumpSimState) -> None:
    if state.pre_input_buffer:
        state.pre_input_buffer -= 1


def tick_ground_window(state: HipDropJumpSimState) -> None:
    if not state.window_active:
        return
    if not state.on_ground:
        reset_hip_drop_jump_state(state)
        return
    if state.land_timer > HIP_DROP_JUMP_PERMIT_END:
        reset_hip_drop_jump_state(state)


def within_permit(state: HipDropJumpSimState) -> bool:
    if not state.window_active or state.boost_applied:
        return False
    return HIP_DROP_JUMP_PERMIT_BEGIN <= state.land_timer <= HIP_DROP_JUMP_PERMIT_END


def should_end_landing(state: HipDropJumpSimState, jump_pressed: bool) -> bool:
    if state.land_timer < HIP_DROP_JUMP_PERMIT_BEGIN:
        return False
    if within_permit(state):
        return jump_pressed or state.pre_input_buffer > 0
    return jump_pressed


def should_try_jump_with_boost(state: HipDropJumpSimState, jump_pressed: bool) -> bool:
    if not within_permit(state):
        return False
    return jump_pressed or state.pre_input_buffer > 0


def stick_cancel_frame(state: HipDropJumpSimState) -> int:
    return HIP_DROP_SPIN_LAND_CANCEL if state.spin_land_anim else HIP_DROP_LAND_CANCEL


def simulate_hip_drop_jump_press(press_land_frame: int | None, press_air: bool = False) -> tuple[bool, bool]:
    state = HipDropJumpSimState()
    on_hip_drop_touchdown(state)
    state.hip_drop_land_anim = True
    boosted = False

    if press_air:
        register_pre_input(state)

    for frame in range(40):
        if frame > 0 and state.on_ground:
            state.land_timer += 1

        jump_pressed = press_land_frame == frame
        if state.land_timer < HIP_DROP_JUMP_PERMIT_BEGIN and jump_pressed:
            register_pre_input(state)

        tick_pre_input(state)
        tick_ground_window(state)

        if state.hip_drop_land_anim and should_end_landing(state, jump_pressed):
            if should_try_jump_with_boost(state, jump_pressed):
                state.jump_success = True
                if within_permit(state):
                    boosted = True
                    state.boost_applied = True
                    reset_hip_drop_jump_state(state)
                break
            if jump_pressed:
                state.jump_success = True
                break

    return state.jump_success, boosted


def test_hip_drop_jump_timing() -> None:
    ok, boosted = simulate_hip_drop_jump_press(None, press_air=True)
    assert not ok and not boosted, "T-6 style early air press should expire before permit"

    state = HipDropJumpSimState()
    on_hip_drop_touchdown(state)
    state.hip_drop_land_anim = True
    for frame in range(8):
        if frame > 0:
            state.land_timer += 1
        if frame == 2:
            register_pre_input(state)
        tick_pre_input(state)
        if should_end_landing(state, False) and should_try_jump_with_boost(state, False):
            assert state.land_timer == HIP_DROP_JUMP_PERMIT_BEGIN
            print("buffered jump fires on permit begin frame")
            break
    else:
        raise AssertionError("buffered jump did not fire on frame 5")

    _, boosted = simulate_hip_drop_jump_press(HIP_DROP_JUMP_PERMIT_BEGIN)
    assert boosted, "press on permit begin should boost"

    _, boosted = simulate_hip_drop_jump_press(24)
    assert boosted, "stick-cancel era (frame 24) still permits boost"

    _, boosted = simulate_hip_drop_jump_press(31)
    assert not boosted, "frame 31 is past permit end"

    state = HipDropJumpSimState()
    on_hip_drop_touchdown(state)
    register_pre_input(state)
    state.on_ground = False
    tick_ground_window(state)
    assert not state.window_active, "leaving ground clears window"


if __name__ == "__main__":
    for t in (MARIO, LUIGI):
        report_character(t)
    test_hip_drop_jump_timing()
    print("hip_drop_jump_timing tests passed")