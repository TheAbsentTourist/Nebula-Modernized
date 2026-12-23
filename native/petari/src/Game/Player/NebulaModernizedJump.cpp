#include "Game/Player/Mario.hpp"
#include "Game/Player/MarioActor.hpp"
#include "Game/Player/MarioConst.hpp"
#include "Game/Player/NebulaModernizedJump.hpp"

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

    f32 simulateApexHeight(
        const MarioConstTable& table,
        f32 initialUp,
        u8 jumpKind,
        u8 invincibleJump,
        bool jumpHeld = true,
        bool digitalJump = false,
        bool atStartFirst = true) {
        f32 up = initialUp;
        f32 height = 0.0f;
        f32 peak = 0.0f;
        bool atStart = atStartFirst;
        bool isRising = up > 0.0f;

        for (s32 frame = 0; frame < 500; ++frame) {
            if (up <= 0.0f && !atStart) {
                break;
            }

            height += up;
            if (height > peak) {
                peak = height;
            }

            const bool connect = useConnectGravity(atStart, jumpHeld, digitalJump, isRising, jumpKind, invincibleJump);
            const f32 gravityScale = connect ? table.mGravityRatioA : 1.0f;
            const f32 acc = jumpAcceleration(jumpKind, invincibleJump, isRising, table);
            up -= acc * gravityScale;
            isRising = up > 0.0f;
            atStart = false;
        }

        return peak;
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
}  // namespace

void NebulaModernizedJump::applyHipDropRecoveryPlainJumpBoost(Mario& mario) {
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