#include "Game/Player/Mario.hpp"
#include "Game/Player/MarioActor.hpp"
#include "Game/Player/MarioConst.hpp"
#include "Game/Player/NebulaModernizedJump.hpp"
#include "Game/Player/NebulaModernizedMovement.hpp"

namespace {
    bool useConnectGravity(
        bool atStart,
        bool jumpHeld,
        bool digitalJump,
        bool isRising,
        u8 jumpKind,
        u8 invincibleJump) {
        if (jumpHeld && !digitalJump && jumpKind == 9 && isRising) {
            return true;
        }

        if (atStart || jumpHeld || digitalJump || !isRising || jumpKind == 2) {
            return true;
        }

        if (jumpKind == 8 && invincibleJump == 0) {
            return true;
        }

        return false;
    }

    f32 jumpAcceleration(u8 jumpKind, u8 invincibleJump, bool isRising, const MarioConstTable& table) {
        f32 acc = table.mGravityJumping[jumpKind < 12 ? jumpKind : 0];
        if (jumpKind == 8 && invincibleJump == 1) {
            acc = table.mSpinJumpGravity;
        }

        if (jumpKind == 8 && !isRising) {
            acc *= 0.25f;
        }

        return acc;
    }

    void tickSpinAirWalkTimer(u8& jumpKind, u8& invincibleJump, u16& airWalkSpinTimer) {
        if (jumpKind != 8 || invincibleJump == 0) {
            return;
        }

        if (airWalkSpinTimer != 0) {
            airWalkSpinTimer--;
        }

        if (airWalkSpinTimer == 0) {
            // MarioJump.cpp: cancelTornadoJump() when mAirWalkTimer hits 0 — fall with normal jump gravity.
            jumpKind = 0;
            invincibleJump = 0;
        }
    }

    f32 simulateNormalJumpThenSpinAtApex(const MarioConstTable& table) {
        f32 up = table.mJumpHeight[0];
        f32 height = 0.0f;
        u8 jumpKind = 0;
        u8 invincibleJump = 0;
        bool jumpHeld = true;
        bool digitalJump = false;
        bool atStart = true;
        bool isRising = true;
        bool spinPhase = false;
        u16 airWalkSpinTimer = 0;

        for (s32 frame = 0; frame < 500; ++frame) {
            tickSpinAirWalkTimer(jumpKind, invincibleJump, airWalkSpinTimer);

            height += up;

            const bool connect = useConnectGravity(atStart, jumpHeld, digitalJump, isRising, jumpKind, invincibleJump);
            const f32 gravityScale = connect ? table.mGravityRatioA : 1.0f;
            const f32 acc = jumpAcceleration(jumpKind, invincibleJump, isRising, table);
            up -= acc * gravityScale;
            const bool wasRising = isRising;
            isRising = up > 0.0f;
            atStart = false;

            if (!spinPhase && wasRising && !isRising) {
                jumpKind = 8;
                invincibleJump = 1;
                up = table.mSpinJumpHeight;
                isRising = true;
                digitalJump = false;
                jumpHeld = true;
                atStart = true;
                spinPhase = true;
                airWalkSpinTimer = table.mAirWalkTimeSpin;
                tickSpinAirWalkTimer(jumpKind, invincibleJump, airWalkSpinTimer);

                height += up;
                const bool spinConnect = useConnectGravity(atStart, jumpHeld, digitalJump, isRising, jumpKind, invincibleJump);
                const f32 spinGravityScale = spinConnect ? table.mGravityRatioA : 1.0f;
                const f32 spinAcc = jumpAcceleration(jumpKind, invincibleJump, isRising, table);
                up -= spinAcc * spinGravityScale;
                isRising = up > 0.0f;
                atStart = false;
            }

            if (spinPhase && !isRising) {
                return height;
            }
        }

        return height;
    }

    f32 simulateHipDropBoostedJump(const MarioConstTable& table, f32 boost) {
        f32 up = table.mJumpHeight[0];
        f32 height = 0.0f;
        u8 jumpKind = 0;
        u8 invincibleJump = 0;
        bool jumpHeld = true;
        bool digitalJump = false;
        bool atStart = true;
        bool isRising = true;
        bool boostApplied = false;

        for (s32 frame = 0; frame < 500; ++frame) {
            height += up;

            const bool connect = useConnectGravity(atStart, jumpHeld, digitalJump, isRising, jumpKind, invincibleJump);
            const f32 gravityScale = connect ? table.mGravityRatioA : 1.0f;
            const f32 acc = jumpAcceleration(jumpKind, invincibleJump, isRising, table);
            up -= acc * gravityScale;
            isRising = up > 0.0f;
            atStart = false;

            if (!boostApplied) {
                up += boost;
                height += boost;
                boostApplied = true;
                isRising = up > 0.0f;
            }

            if (!isRising && boostApplied) {
                return height;
            }
        }

        return height;
    }

    f32 computePlainJumpBoostVelocity(const MarioConstTable& table) {
        const f32 target = simulateNormalJumpThenSpinAtApex(table);
        f32 lo = 0.0f;
        f32 hi = table.mJumpHeight[0] + table.mSpinJumpHeight;

        for (s32 i = 0; i < 64; ++i) {
            const f32 mid = (lo + hi) * 0.5f;
            if (simulateHipDropBoostedJump(table, mid) < target) {
                lo = mid;
            } else {
                hi = mid;
            }
        }

        return (lo + hi) * 0.5f;
    }

    void endHipDropLand(Mario& mario) {
        mario.mMovementStates.jumping = false;
        mario.mMovementStates.hipDrop = false;
        mario.stopAnimation(nullptr, "基本");
        mario.stopEffect("属性尻ドロップ");
    }

    bool inBoostedJumpWindow(u16 landTimer) {
        return landTimer >= NebulaModernizedMovement::kHipDropJumpPermitBeginFrame &&
               landTimer <= NebulaModernizedMovement::kHipDropJumpPermitEndFrame;
    }

    void fireHipDropRecoveryJump(Mario& mario, bool applyBoost) {
        mario.tryJump();
        if (applyBoost && mario.mMovementStates.jumping) {
            NebulaModernizedJump::applyHipDropRecoveryPlainJumpBoost(mario);
        }
    }
}  // namespace

void NebulaModernizedJump::applyHipDropRecoveryPlainJumpBoost(Mario& mario) {
    if (!mario.mMovementStates.jumping) {
        return;
    }
    if (mario.mJumpKind != 0 || mario.mInvincibleJump != 0) {
        return;
    }

    const MarioConstTable* table = mario.getActor()->getConst().getTable();
    const f32 boost = computePlainJumpBoostVelocity(*table);
    if (boost <= 0.0f) {
        return;
    }

    const Vec3f boostVec = mario.getActor()->mGravityVec * -boost;
    mario.mJumpVec += boostVec;
    mario.addVelocity(boostVec);
}

void NebulaModernizedJump::resetHipDropJumpState(Mario& mario) {
    NebulaModernizedMovement::resetHipDropJumpState(mario);
}

void NebulaModernizedJump::tickHipDropAirbornePreInput(Mario& mario) {
    if (!NebulaModernizedMovement::hipDropJumpBoost()) {
        return;
    }
    if (mario.mModernizedHipDropPreInputBuffer > 0) {
        mario.mModernizedHipDropPreInputBuffer--;
    }
    if (mario.checkTrgA()) {
        mario.mModernizedHipDropPreInputBuffer = NebulaModernizedMovement::kHipDropJumpPreInputBufferFrames;
    }
}

void NebulaModernizedJump::latchHipDropJumpOnTouchdown(Mario& mario) {
    if (!NebulaModernizedMovement::hipDropJumpBoost()) {
        return;
    }
    if (mario.mModernizedHipDropPreInputBuffer > 0) {
        mario.mModernizedHipDropBufferedJumpQueued = true;
    }
    mario.mModernizedHipDropPreInputBuffer = 0;
}

void NebulaModernizedJump::tickHipDropLandingPreInputLatch(Mario& mario) {
    if (!NebulaModernizedMovement::hipDropJumpBoost()) {
        return;
    }
    if (mario.mLandTimer < NebulaModernizedMovement::kHipDropJumpPermitBeginFrame && mario.checkTrgA()) {
        mario.mModernizedHipDropBufferedJumpQueued = true;
    }
}

void NebulaModernizedJump::clearHipDropJumpStateIfBlocked(Mario& mario) {
    if (!NebulaModernizedMovement::hipDropJumpBoost()) {
        return;
    }
    resetHipDropJumpState(mario);
}

void NebulaModernizedJump::onHipDropLandProcExit(Mario& mario, u16 landTimer) {
    if (!NebulaModernizedMovement::hipDropJumpBoost() || !mario.mMovementStates.onGround) {
        resetHipDropJumpState(mario);
        return;
    }

    mario.mModernizedHipDropPreInputBuffer = 0;
    mario.mModernizedHipDropBufferedJumpQueued = false;

    if (landTimer <= NebulaModernizedMovement::kHipDropJumpPermitEndFrame) {
        const u16 remaining = NebulaModernizedMovement::kHipDropJumpPermitEndFrame - landTimer + 1u;
        mario.mModernizedHipDropPostLandBoostTimer =
            remaining > 0xFFu ? 0xFFu : static_cast<u8>(remaining);
    } else {
        mario.mModernizedHipDropPostLandBoostTimer = 0;
    }
}

bool NebulaModernizedJump::tryFinishHipDropLanding(Mario& mario, bool spinLanding, bool& outShouldEnd) {
    outShouldEnd = false;
    if (!NebulaModernizedMovement::hipDropJumpBoost()) {
        return false;
    }

    const u16 landTimer = mario.mLandTimer;
    const u16 stickCancelLimit =
        spinLanding ? NebulaModernizedMovement::kHipDropSpinLandCancelFrame : NebulaModernizedMovement::kHipDropLandCancelFrame;

    if (landTimer > stickCancelLimit) {
        if (mario.isStickOn()) {
            outShouldEnd = true;
        }
        if (mario.mDrawStates.onSlipFloor) {
            outShouldEnd = true;
        }
    }

    if (landTimer > NebulaModernizedMovement::kHipDropJumpPermitEndFrame) {
        resetHipDropJumpState(mario);
    }

    bool jumpPressed = mario.checkTrgA();
    const bool queuedBoost = mario.mModernizedHipDropBufferedJumpQueued;
    const bool boostWindow = inBoostedJumpWindow(landTimer);

    if (boostWindow) {
        if (landTimer == NebulaModernizedMovement::kHipDropJumpPermitBeginFrame && queuedBoost) {
            outShouldEnd = true;
            endHipDropLand(mario);
            mario.mModernizedHipDropBufferedJumpQueued = false;
            fireHipDropRecoveryJump(mario, true);
            return true;
        }
        if (jumpPressed) {
            outShouldEnd = true;
            endHipDropLand(mario);
            mario.mModernizedHipDropBufferedJumpQueued = false;
            fireHipDropRecoveryJump(mario, true);
            return true;
        }
        if (queuedBoost && landTimer > NebulaModernizedMovement::kHipDropJumpPermitBeginFrame) {
            // Latch missed frame 5 only because landing animation ended early; still consume on press below.
        }
        return false;
    }

    if (landTimer > NebulaModernizedMovement::kHipDropJumpPermitEndFrame && jumpPressed) {
        outShouldEnd = true;
        endHipDropLand(mario);
        resetHipDropJumpState(mario);
        if (spinLanding && landTimer <= NebulaModernizedMovement::kHipDropSpinLandCancelFrame) {
            fireHipDropRecoveryJump(mario, false);
        } else if (!spinLanding) {
            fireHipDropRecoveryJump(mario, false);
        }
        return true;
    }

    return false;
}