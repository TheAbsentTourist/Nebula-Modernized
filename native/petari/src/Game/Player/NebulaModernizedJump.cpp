#include "Game/Player/Mario.hpp"
#include "Game/Player/MarioActor.hpp"
#include "Game/Player/MarioConst.hpp"
#include "Game/Player/NebulaModernizedJump.hpp"

#include <array>

namespace {
    struct HipDropJumpState {
        bool windowActive;
        bool boostApplied;
        u8 preInputBuffer;

        HipDropJumpState() : windowActive(false), boostApplied(false), preInputBuffer(0) {}
    };

    constexpr size_t kMaxPlayerChannels = 2;

    std::array<HipDropJumpState, kMaxPlayerChannels> sHipDropJumpStates;

    HipDropJumpState& stateFor(Mario& mario) {
        const s32 channel = mario.getActor()->mInputChannel;
        size_t index = 0;
        if (channel >= 0 && channel < static_cast<s32>(kMaxPlayerChannels)) {
            index = static_cast<size_t>(channel);
        }
        return sHipDropJumpStates[index];
    }

    const HipDropJumpState& stateFor(const Mario& mario) {
        return stateFor(const_cast<Mario&>(mario));
    }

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

        for (s32 frame = 0; frame < 500; ++frame) {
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

    bool isWithinHipDropJumpPermit(const Mario& mario, const HipDropJumpState& state) {
        if (!state.windowActive || state.boostApplied) {
            return false;
        }

        return mario.mLandTimer >= kHipDropJumpPermitBeginFrame && mario.mLandTimer <= kHipDropJumpPermitEndFrame;
    }
}  // namespace

void NebulaModernizedJump::resetHipDropJumpState(Mario& mario) {
    HipDropJumpState& state = stateFor(mario);
    state.windowActive = false;
    state.boostApplied = false;
    state.preInputBuffer = 0;
}

void NebulaModernizedJump::onHipDropTouchdown(Mario& mario) {
    HipDropJumpState& state = stateFor(mario);
    state.windowActive = true;
    state.boostApplied = false;
}

void NebulaModernizedJump::registerHipDropJumpPreInput(Mario& mario) {
    stateFor(mario).preInputBuffer = kHipDropJumpPreInputBufferFrames;
}

void NebulaModernizedJump::tickHipDropJumpPreInput(Mario& mario) {
    HipDropJumpState& state = stateFor(mario);
    if (state.preInputBuffer != 0) {
        state.preInputBuffer--;
    }
}

void NebulaModernizedJump::tickHipDropJumpWindowOnGround(Mario& mario) {
    HipDropJumpState& state = stateFor(mario);
    if (!state.windowActive) {
        return;
    }

    if ((mario.mMovementStates.onGround) == 0) {
        resetHipDropJumpState(mario);
        return;
    }

    if (mario.mLandTimer > kHipDropJumpPermitEndFrame) {
        resetHipDropJumpState(mario);
    }
}

bool NebulaModernizedJump::isHipDropJumpPermitFrame(const Mario& mario) {
    return isWithinHipDropJumpPermit(mario, stateFor(mario));
}

bool NebulaModernizedJump::shouldEndHipDropLandingForJump(const Mario& mario, bool jumpPressedThisFrame) {
    const HipDropJumpState& state = stateFor(mario);
    if (mario.mLandTimer < kHipDropJumpPermitBeginFrame) {
        return false;
    }

    if (isWithinHipDropJumpPermit(mario, state)) {
        return jumpPressedThisFrame || state.preInputBuffer > 0;
    }

    return jumpPressedThisFrame;
}

bool NebulaModernizedJump::shouldHipDropLandingTryJump(const Mario& mario, bool jumpPressedThisFrame) {
    const HipDropJumpState& state = stateFor(mario);
    if (!isWithinHipDropJumpPermit(mario, state)) {
        return false;
    }

    return jumpPressedThisFrame || state.preInputBuffer > 0;
}

u16 NebulaModernizedJump::hipDropLandStickCancelFrame(Mario& mario) {
    if (mario.isAnimationRun("スピンヒップドロップ着地")) {
        return kHipDropSpinLandCancelFrame;
    }

    return kHipDropLandCancelFrame;
}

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

void NebulaModernizedJump::applyHipDropRecoveryPlainJumpBoostAfterTryJump(Mario& mario) {
    HipDropJumpState& state = stateFor(mario);
    if (!mario.mMovementStates.jumping) {
        return;
    }

    if (!isWithinHipDropJumpPermit(mario, state)) {
        return;
    }

    applyHipDropRecoveryPlainJumpBoost(mario);
    state.boostApplied = true;
    state.preInputBuffer = 0;
    state.windowActive = false;
}