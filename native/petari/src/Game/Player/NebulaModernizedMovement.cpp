#include "Game/Player/Mario.hpp"
#include "Game/Player/MarioActor.hpp"
#include "Game/Player/MarioConst.hpp"
#include "Game/Player/NebulaModernizedMovement.hpp"
#include "Game/System/NebulaHost.hpp"

#include <algorithm>

namespace {
    bool optionOn(u32 what) {
        return NebulaHost::option(what) != 0u;
    }

    bool featureEnabled(u32 what) {
        if (NebulaModernizedMovement::originalGalaxyMovement()) {
            return false;
        }
        return optionOn(what);
    }
}  // namespace

bool NebulaModernizedMovement::originalGalaxyMovement() {
    return optionOn(NEBULA_OPTION_MOVEMENT_ORIGINAL_GALAXY);
}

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