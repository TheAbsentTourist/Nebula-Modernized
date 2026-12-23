#include "Game/Player/Mario.hpp"
#include "Game/Player/MarioActor.hpp"
#include "Game/Player/MarioConst.hpp"
#include "Game/Player/NebulaModernizedMovement.hpp"
#include "Game/Player/MarioState.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/MathUtil.hpp"

#include <algorithm>

namespace {
    bool optionOn(u32 what) {
        return NebulaHost::option(what) != 0u;
    }

    bool featureEnabled(u32 what) { return optionOn(what); }

    void loadCircleSpinState(const Mario& mario, NebulaModernizedMovement::CircleSpinAccumulatorState& state) {
        state.accumulatedRadians = mario.mModernizedCircleSpinAccum;
        state.prevSampleAngle = mario.mModernizedCircleSpinPrevSampleAngle;
        state.windowFrames = mario.mModernizedCircleSpinWindowFrames;
        state.windingSign = mario.mModernizedCircleSpinWinding;
        state.cooldownFrames = mario.mModernizedCircleSpinCooldown;
        state.stallFrames = mario.mModernizedCircleSpinStallFrames;
        state.gestureFrames = mario.mModernizedCircleSpinGestureFrames;
        state.hasPrevAngle = mario.mModernizedCircleSpinHasPrevAngle;
    }

    void storeCircleSpinState(Mario& mario, const NebulaModernizedMovement::CircleSpinAccumulatorState& state) {
        mario.mModernizedCircleSpinAccum = state.accumulatedRadians;
        mario.mModernizedCircleSpinPrevSampleAngle = state.prevSampleAngle;
        mario.mModernizedCircleSpinWindowFrames = state.windowFrames;
        mario.mModernizedCircleSpinWinding = state.windingSign;
        mario.mModernizedCircleSpinCooldown = state.cooldownFrames;
        mario.mModernizedCircleSpinStallFrames = state.stallFrames;
        mario.mModernizedCircleSpinGestureFrames = state.gestureFrames;
        mario.mModernizedCircleSpinHasPrevAngle = state.hasPrevAngle;
    }
}  // namespace

bool NebulaModernizedMovement::hipDropJumpBoost() {
    return featureEnabled(NEBULA_OPTION_MOVEMENT_HIP_DROP_JUMP);
}

bool NebulaModernizedMovement::quickTurnaround() {
    return featureEnabled(NEBULA_OPTION_MOVEMENT_QUICK_TURNAROUND);
}

bool NebulaModernizedMovement::coyoteTime() {
    return featureEnabled(NEBULA_OPTION_MOVEMENT_COYOTE_TIME);
}

bool NebulaModernizedMovement::jumpPreInputBuffer() {
    return featureEnabled(NEBULA_OPTION_MOVEMENT_JUMP_BUFFER);
}

bool NebulaModernizedMovement::fasterHipDropStart() {
    return featureEnabled(NEBULA_OPTION_MOVEMENT_FASTER_HIP_DROP);
}

bool NebulaModernizedMovement::snappierMovement() {
    return featureEnabled(NEBULA_OPTION_MOVEMENT_SNAPPIER);
}

bool NebulaModernizedMovement::spinCircle() {
    return featureEnabled(NEBULA_OPTION_MOVEMENT_SPIN_CIRCLE);
}

std::uint16_t NebulaModernizedMovement::hipDropZeroGrTime(const MarioConstTable& table) {
    if (!fasterHipDropStart()) {
        return table.mHipDropZeroGrTime;
    }
    return kHipDropZeroGrTimeModernized;
}

float NebulaModernizedMovement::scaleGroundTurnAngleSpeed(float turnAngleSpeed) {
    if (!snappierMovement()) {
        return turnAngleSpeed;
    }
    return turnAngleSpeed * kGroundTurnAngleSpeedScale;
}

float NebulaModernizedMovement::scaleAirWeakTurnRatio(float weakTurnRatio) {
    if (!snappierMovement()) {
        return weakTurnRatio;
    }
    return std::min(1.0f, weakTurnRatio * kAirTurnWeakRatioScale);
}

std::uint16_t NebulaModernizedMovement::landingRecoveryLandTimerMax() {
    if (!snappierMovement()) {
        return 30u;
    }
    return kLandingRecoveryLandTimerMax;
}

float NebulaModernizedMovement::scaleGroundWalkAccel(float accel) {
    if (!snappierMovement()) {
        return accel;
    }
    return accel * kGroundWalkAccelScale;
}

bool NebulaModernizedMovement::isCoyoteEligible(const Mario& mario) {
    const Mario::MovementStates& move = mario.mMovementStates;
    if (move.jumping || move.hipDrop || move.wallJump || move.damaged || move.blown || move.fainted) {
        return false;
    }
    if (move.slopeSlide || move.turnBrake || move.tornado || move.onIce) {
        return false;
    }
    if (mario.mActor != nullptr && mario.mActor->mStunTimer != 0) {
        return false;
    }
    return true;
}

void NebulaModernizedMovement::resetCoyoteAndJumpBuffer(Mario& mario) {
    mario.mModernizedCoyoteTimer = 0;
    mario.mModernizedJumpPreInputBuffer = 0;
}

void NebulaModernizedMovement::resetCircleSpinState(Mario& mario) {
    CircleSpinAccumulatorState state{};
    resetCircleSpinAccumulator(state);
    storeCircleSpinState(mario, state);
}

bool NebulaModernizedMovement::isCircleSpinGestureInProgress(const Mario& mario) {
    if (!spinCircle()) {
        return false;
    }

    CircleSpinAccumulatorState state{};
    loadCircleSpinState(mario, state);
    return galaxy::modernized::circle_spin_suppresses_quick_turn(state);
}

bool NebulaModernizedMovement::isCircleSpinMovementActive(const Mario& mario) {
    const Mario::MovementStates& move = mario.mMovementStates;
    if (move.slopeSlide || move.tornado || move.damaged || move.blown || move.fainted || move.hipDrop) {
        return false;
    }

    if (!move.jumping && !move.onGround) {
        return false;
    }

    if (move.jumping || mario.mStickPos.z >= kCircleSpinMinStickMagnitude || mario.mWalkSpeed >= 0.12f) {
        return true;
    }

    return false;
}

void NebulaModernizedMovement::syncCircleSpinMovementContext(Mario& mario) {
    if (!spinCircle()) {
        resetCircleSpinState(mario);
        return;
    }

    if (!isCircleSpinMovementActive(mario)) {
        resetCircleSpinState(mario);
    }
}

void NebulaModernizedMovement::updateCircleSpinBeforeSwing(Mario& mario, MarioActor& actor) {
    if (!spinCircle()) {
        resetCircleSpinState(mario);
        return;
    }

    const bool movementActive = isCircleSpinMovementActive(mario);
    if (!movementActive) {
        resetCircleSpinState(mario);
        return;
    }

    if (!actor.mSwingPermission || actor.mSpinIntervalTimer != 0 || mario.mMovementStates.spinBlocked || actor.mStunTimer != 0 ||
        actor.mInDemo || actor.mRemoteDemo || actor.mRushJustEnded || !mario.isEnableRush() || mario.isSwimming() ||
        mario.isStatusActive(MarioStatus_Foo) || mario.isStatusActive(MarioStatus_RecoveryOrWarp) ||
        mario.isStatusActive(MarioStatus_Damage) || actor.mTakeCount != 0 || actor.mPlayerMode == 9) {
        resetCircleSpinState(mario);
        return;
    }

    f32 stickX = 0.0f;
    f32 stickY = 0.0f;
    actor.getStickValue(&stickX, &stickY);
    const f32 stickMagnitude = MR::clamp(MR::sqrt(stickX * stickX + stickY * stickY), 0.0f, 1.0f);
    const f32 sampleAngle = MR::atan2(stickY, stickX);

    CircleSpinAccumulatorState state{};
    loadCircleSpinState(mario, state);
    const bool triggered = stepCircleSpinAccumulator(state, sampleAngle, stickMagnitude, movementActive);
    storeCircleSpinState(mario, state);

    if (triggered) {
        actor.mMainSpinTrigger = true;
    }
}

void NebulaModernizedMovement::resetHipDropJumpState(Mario& mario) {
    mario.mModernizedHipDropPreInputBuffer = 0;
    mario.mModernizedHipDropBufferedJumpQueued = false;
    mario.mModernizedHipDropPostLandBoostTimer = 0;
}

void NebulaModernizedMovement::tickHipDropPostLandBoostTimer(Mario& mario, bool onGround) {
    if (!hipDropJumpBoost()) {
        mario.mModernizedHipDropPostLandBoostTimer = 0;
        return;
    }
    if (!onGround) {
        mario.mModernizedHipDropPostLandBoostTimer = 0;
        return;
    }
    if (mario.mModernizedHipDropPostLandBoostTimer > 0) {
        mario.mModernizedHipDropPostLandBoostTimer--;
    }
}

void NebulaModernizedMovement::tickCoyoteTime(Mario& mario, bool wasOnGround) {
    if (!coyoteTime()) {
        mario.mModernizedCoyoteTimer = 0;
        return;
    }

    if (mario.mMovementStates.onGround) {
        mario.mModernizedCoyoteTimer = 0;
        return;
    }

    if (wasOnGround && isCoyoteEligible(mario)) {
        mario.mModernizedCoyoteTimer = kCoyoteTimeFrames;
        return;
    }

    if (!isCoyoteEligible(mario)) {
        mario.mModernizedCoyoteTimer = 0;
        return;
    }

    if (mario.mModernizedCoyoteTimer > 0) {
        mario.mModernizedCoyoteTimer--;
    }
}

bool NebulaModernizedMovement::consumeCoyoteJump(Mario& mario, bool jumpRequested) {
    if (!coyoteTime() || !jumpRequested) {
        return false;
    }
    if (mario.mMovementStates.onGround || mario.mMovementStates.jumping || mario.mModernizedCoyoteTimer == 0) {
        return false;
    }
    if (!isCoyoteEligible(mario)) {
        mario.mModernizedCoyoteTimer = 0;
        return false;
    }
    mario.mModernizedCoyoteTimer = 0;
    return true;
}

void NebulaModernizedMovement::onJumpPreInputPressed(Mario& mario) {
    if (!jumpPreInputBuffer()) {
        return;
    }
    mario.mModernizedJumpPreInputBuffer = kJumpPreInputBufferFrames;
}

void NebulaModernizedMovement::tickJumpPreInputBuffer(Mario& mario) {
    if (!jumpPreInputBuffer()) {
        mario.mModernizedJumpPreInputBuffer = 0;
        return;
    }
    if (mario.mModernizedJumpPreInputBuffer > 0) {
        mario.mModernizedJumpPreInputBuffer--;
    }
    // Press handling is in procJump (onJumpPreInputPressed) after this tick in the same frame.
}

bool NebulaModernizedMovement::consumeJumpPreInputBuffer(Mario& mario) {
    if (!jumpPreInputBuffer() || mario.mModernizedJumpPreInputBuffer == 0) {
        return false;
    }
    mario.mModernizedJumpPreInputBuffer = 0;
    return true;
}