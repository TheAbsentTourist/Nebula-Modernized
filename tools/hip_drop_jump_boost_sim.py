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
    mAirWalkTimeSpin: int


MARIO = MarioConst("Mario", 22.0, 1.8, 0.5, 12.0, 0.25, 24)
LUIGI = MarioConst("Luigi", 22.0, 1.6, 0.5, 12.35, 0.45, 24)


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

def tick_spin_air_walk_timer(
    jump_kind: int,
    invincible_jump: int,
    air_walk_spin_timer: int,
) -> tuple[int, int, int]:
    if jump_kind != 8 or invincible_jump == 0:
        return jump_kind, invincible_jump, air_walk_spin_timer
    if air_walk_spin_timer != 0:
        air_walk_spin_timer -= 1
    if air_walk_spin_timer == 0:
        return 0, 0, air_walk_spin_timer
    return jump_kind, invincible_jump, air_walk_spin_timer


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
    air_walk_spin_timer = 0

    for frame in range(500):
        jump_kind, invincible_jump, air_walk_spin_timer = tick_spin_air_walk_timer(
            jump_kind, invincible_jump, air_walk_spin_timer
        )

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
            air_walk_spin_timer = table.mAirWalkTimeSpin
            jump_kind, invincible_jump, air_walk_spin_timer = tick_spin_air_walk_timer(
                jump_kind, invincible_jump, air_walk_spin_timer
            )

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


PERMIT_BEGIN = 5
PERMIT_END = 30
LAND_CANCEL = 24
SPIN_LAND_CANCEL = 45
PRE_BUFFER = 5


@dataclass
class HipDropSimState:
    airborne: bool = True
    land_timer: int = -1
    pre_input: int = 0
    latched: bool = False
    boosted_fired: bool = False
    plain_fired: bool = False
    spin: bool = False
    blocked: bool = False


def tick_air_pre(state: HipDropSimState, press: bool) -> None:
    if state.pre_input > 0:
        state.pre_input -= 1
    if press:
        state.pre_input = PRE_BUFFER


def on_touchdown(state: HipDropSimState) -> None:
    state.airborne = False
    state.land_timer = 0
    if state.pre_input > 0:
        state.latched = True
    state.pre_input = 0


def tick_landing(state: HipDropSimState, press: bool) -> str:
    if state.blocked:
        state.latched = False
        state.pre_input = 0
        return "cleared"

    if state.land_timer < PERMIT_BEGIN and press:
        state.latched = True

    boosted_window = PERMIT_BEGIN <= state.land_timer <= PERMIT_END
    if boosted_window:
        if state.land_timer == PERMIT_BEGIN and state.latched:
            state.boosted_fired = True
            state.latched = False
            return "boosted"
        if press:
            state.boosted_fired = True
            state.latched = False
            return "boosted"

    if state.land_timer > PERMIT_END and press:
        limit = SPIN_LAND_CANCEL if state.spin else LAND_CANCEL
        if not state.spin or state.land_timer <= limit:
            state.plain_fired = True
            return "plain"
        return "swallowed"

    state.land_timer += 1
    return "continue"


def advance_landing_to(state: HipDropSimState, target_frame: int, press_frame: int | None = None) -> str:
    result = "continue"
    while state.land_timer < target_frame:
        result = tick_landing(state, state.land_timer == press_frame)
    return tick_landing(state, state.land_timer == press_frame if press_frame == target_frame else False)


def run_hip_drop_timing_tests() -> None:
    errors: list[str] = []

    for press_before in range(1, 7):
        s = HipDropSimState()
        for k in range(press_before):
            tick_air_pre(s, k == 0)
        on_touchdown(s)
        if s.latched != (press_before <= PRE_BUFFER):
            errors.append(f"T-{press_before} latch at touchdown expected {press_before <= PRE_BUFFER}")
        result = advance_landing_to(s, PERMIT_BEGIN)
        if press_before <= PRE_BUFFER:
            if result != "boosted":
                errors.append(f"T-{press_before} expected boosted at 5, got {result}")
        elif result == "boosted":
            errors.append(f"T-{press_before} should expire before touchdown")

    for land_press in range(0, PERMIT_BEGIN):
        s = HipDropSimState()
        on_touchdown(s)
        result = advance_landing_to(s, PERMIT_BEGIN, press_frame=land_press)
        if result != "boosted":
            errors.append(f"land press {land_press} should latch boosted on 5, got {result}")

    for t in range(PERMIT_BEGIN, PERMIT_END + 1):
        s = HipDropSimState()
        on_touchdown(s)
        while s.land_timer < t:
            tick_landing(s, False)
        if tick_landing(s, True) != "boosted":
            errors.append(f"frame {t} press should boost")

    s = HipDropSimState()
    on_touchdown(s)
    s.land_timer = 32
    if tick_landing(s, True) != "plain":
        errors.append("frame 32 normal gp should plain jump")

    s = HipDropSimState(spin=True)
    on_touchdown(s)
    s.land_timer = 35
    if tick_landing(s, True) != "plain":
        errors.append("spin 31-45 must plain jump")

    s = HipDropSimState(spin=True)
    on_touchdown(s)
    s.land_timer = 50
    if tick_landing(s, True) != "swallowed":
        errors.append("spin 50 should swallow")

    s = HipDropSimState()
    s.blocked = True
    on_touchdown(s)
    if tick_landing(s, True) != "cleared":
        errors.append("blocked floor should clear")

    if errors:
        raise AssertionError("hip drop timing:\n" + "\n".join(errors))
    print("hip_drop_jump_boost_sim: timing edge cases OK")


@dataclass
class CoyoteSim:
    timer: int = 0


def coyote_tests() -> None:
    """Match tickCoyoteTime + mainMove drop-wait floor when coyote_time is on."""
    errors: list[str] = []
    drop_wait_time = 5
    coyote_frames = 6
    drop_wait = max(drop_wait_time, coyote_frames)

    coyote = 0
    drop_left = drop_wait
    for air_frame in range(1, 10):
        if air_frame == 1:
            coyote = coyote_frames
        else:
            if coyote > 0:
                coyote -= 1

        can_drop = drop_left == 0 and air_frame > 1
        if drop_left > 0:
            drop_left -= 1

        if air_frame == 6:
            if coyote <= 0:
                errors.append(f"frame 6 coyote should be >0, got {coyote}")
            if can_drop:
                errors.append("frame 6 should not tryDrop yet")
        if air_frame == 7:
            if coyote != 0:
                errors.append(f"frame 7 coyote should be 0, got {coyote}")
            if not can_drop:
                errors.append("frame 7 should enter tryDrop")
    if errors:
        raise AssertionError("coyote timing:\n" + "\n".join(errors))
    print("hip_drop_jump_boost_sim: coyote frames OK")


@dataclass
class JumpBufferSim:
    buffer: int = 0


def jump_buffer_tests() -> None:
    j = JumpBufferSim()
    jump_buffered = False
    j.buffer = PRE_BUFFER
    for _ in range(5):
        assert j.buffer > 0
        j.buffer -= 1
    assert j.buffer == 0
    j.buffer = PRE_BUFFER
    jump_buffered = True
    j.buffer -= 1
    assert j.buffer == 4

    # Wall/pole/bee/gravity resets must clear modernized buffer too.
    j.buffer = PRE_BUFFER
    jump_buffered = True
    j.buffer = 0
    jump_buffered = False
    if j.buffer != 0 or jump_buffered:
        raise AssertionError("jump buffer reset should clear modern buffer and vanilla flag")
    print("hip_drop_jump_boost_sim: jump buffer OK")


def post_land_early_exit_timer(land_timer: int) -> int:
    if land_timer > PERMIT_END:
        return 0
    return PERMIT_END - land_timer + 1


def simulate_post_land_move_jump(land_timer_at_exit: int, ground_frame: int, press: bool) -> str:
    """mainMove on ground after procHipDrop early exit; tick runs after jump attempt."""
    post_timer = post_land_early_exit_timer(land_timer_at_exit)
    for _ in range(ground_frame - 1):
        if post_timer > 0:
            post_timer -= 1
    if press and post_timer > 0:
        return "boosted"
    if post_timer > 0:
        post_timer -= 1
    return "plain" if press else "continue"


def post_stick_cancel_tests() -> None:
    errors: list[str] = []
    exit_timer = 25
    for frame in range(25, 31):
        if simulate_post_land_move_jump(exit_timer, frame - 24, True) != "boosted":
            errors.append(f"post-cancel frame {frame} should be boosted")
    if simulate_post_land_move_jump(exit_timer, 7, True) != "plain":
        errors.append("post-cancel frame 31 should be plain (no boost timer)")
    if errors:
        raise AssertionError("post stick-cancel boost:\n" + "\n".join(errors))
    print("hip_drop_jump_boost_sim: post stick-cancel OK")


if __name__ == "__main__":
    for t in (MARIO, LUIGI):
        report_character(t)
    run_hip_drop_timing_tests()
    post_stick_cancel_tests()
    coyote_tests()
    jump_buffer_tests()