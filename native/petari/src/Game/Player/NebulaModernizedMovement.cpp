#include "Game/Player/Mario.hpp"
#include "Game/Player/MarioActor.hpp"
#include "Game/Player/MarioConst.hpp"
#include "Game/Player/NebulaModernizedMovement.hpp"
#include "Game/Player/MarioState.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/MathUtil.hpp"

#include <algorithm>
#include <cmath>

namespace galaxy_snappier = galaxy::modernized::smo;

namespace {
    bool optionOn(u32 what) {
        return NebulaHost::option(what) != 0u;
    }

    bool featureEnabled(u32 what) { return optionOn(what); }

    galaxy_snappier::PivotState loadPivotState(const Mario& mario) {
        galaxy_snappier::PivotState state{};
        state.active = mario.mModernizedPivotActive;
        state.wait_frames = mario.mModernizedPivotWaitFrames;
        state.pivot_frame = mario.mModernizedPivotFrame;
        if (state.active) {
            state.latched_angle_diff_deg = mario.mModernizedRunningTurnSpeedDeg;
        }
        return state;
    }

    void storePivotState(Mario& mario, const galaxy_snappier::PivotState& state) {
        const bool was_pivot_active = mario.mModernizedPivotActive;
        mario.mModernizedPivotActive = state.active;
        mario.mModernizedPivotWaitFrames = state.wait_frames;
        mario.mModernizedPivotFrame = state.pivot_frame;
        if (state.active) {
            mario.mModernizedRunningTurnSpeedDeg = state.latched_angle_diff_deg;
        } else if (was_pivot_active) {
            mario.mModernizedRunningTurnSpeedDeg = 0.0f;
        }
    }

    // Signed angle from front to moveDir on the gravity plane, in [-pi, pi]. Uses atan2 so near-180° sticks stay stable.
    float signedHorizontalAngleRad(const Vec3f& fromOnShadow, const Vec3f& toOnShadow, const Vec3f& gravity) {
        if (MR::isNearZero(fromOnShadow.length()) || MR::isNearZero(toOnShadow.length())) {
            return 0.0f;
        }

        Vec3f from(fromOnShadow);
        Vec3f to(toOnShadow);
        MR::normalizeOrZero(&from);
        MR::normalizeOrZero(&to);

        Vec3f up(gravity);
        up *= -1.0f;
        MR::normalizeOrZero(&up);
        if (MR::isNearZero(up.length())) {
            return 0.0f;
        }

        const Vec3f cross(from.cross(to));
        const float sin_angle = cross.dot(up);
        const float cos_angle = from.dot(to);
        return std::atan2f(sin_angle, cos_angle);
    }

    float horizontalForwardSpeedUfr(const Mario& mario) {
        const f32 units = mario.mActor->getConst().getTable()->mWalkSpeed;
        return mario.mWalkSpeed * units;
    }

    float stickWorldAngleDeg(const Mario& mario) {
        return mario.mStickAngle * galaxy_snappier::kRadToDeg;
    }

    float facingToStickDeg(const Vec3f& frontOnShadow, const Vec3f& moveDirOnShadow) {
        return galaxy_snappier::kRadToDeg * MR::diffAngleAbs(frontOnShadow, moveDirOnShadow);
    }

    float turnSignTowardStick(const Mario& mario, const Vec3f& frontOnShadow, const Vec3f& moveDirOnShadow) {
        Vec3f cross(frontOnShadow.cross(moveDirOnShadow));
        if (cross.dot(mario.mHeadVec) >= 0.0f) {
            return 1.0f;
        }
        return -1.0f;
    }

    void applyYawRotationRadians(Mario& mario, float radians, bool keepFront) {
        if (keepFront || radians == 0.0f) {
            return;
        }

        Vec3f rotated{};
        MR::vecRotAxis(mario.mFrontVec, mario.mFrontVec, mario.mHeadVec, &rotated, radians);
        mario.setFrontVecKeepUp(rotated);
    }

    using galaxy::modernized::OdysseyGroundBrakePhase;
    using galaxy::modernized::OdysseyGroundBrakeState;
    using galaxy::modernized::OdysseyGroundBrakeStepInput;
    using galaxy::modernized::OdysseyMidairQuickturnState;
    using galaxy::modernized::reset_odyssey_ground_brake;
    using galaxy::modernized::reset_odyssey_midair_quickturn;
    using galaxy::modernized::step_odyssey_ground_brake;

    void loadOdysseyGroundBrakeState(const Mario& mario, OdysseyGroundBrakeState& state) {
        state.phase = static_cast<OdysseyGroundBrakePhase>(mario.mModernizedOdysseyBrakePhase);
        state.entrySpeed = mario.mModernizedOdysseyBrakeEntrySpeed;
        state.turnResumeSpeed = mario.mModernizedOdysseyTurnResumeSpeed;
        if (state.phase == OdysseyGroundBrakePhase::Idle) {
            state.postFlipLockoutFrames = mario.mModernizedOdysseyBrakePhaseFrame;
            state.phaseFrame = 0u;
        } else {
            state.phaseFrame = mario.mModernizedOdysseyBrakePhaseFrame;
            state.postFlipLockoutFrames = 0u;
        }
    }

    void storeOdysseyGroundBrakeState(Mario& mario, const OdysseyGroundBrakeState& state) {
        mario.mModernizedOdysseyBrakePhase = static_cast<u8>(state.phase);
        if (state.phase == OdysseyGroundBrakePhase::Idle) {
            mario.mModernizedOdysseyBrakePhaseFrame = state.postFlipLockoutFrames;
        } else {
            mario.mModernizedOdysseyBrakePhaseFrame = state.phaseFrame;
        }
        mario.mModernizedOdysseyBrakeEntrySpeed = state.entrySpeed;
        mario.mModernizedOdysseyTurnResumeSpeed = state.turnResumeSpeed;
    }

    void loadMidairQuickturnState(const Mario& mario, OdysseyMidairQuickturnState& state) {
        state.rotation_sign = mario.mModernizedAirQuickturnRotationSign;
        state.rotated_this_frame_deg = mario.mModernizedAirQuickturnRotatedDeg;
    }

    void storeMidairQuickturnState(Mario& mario, const OdysseyMidairQuickturnState& state) {
        mario.mModernizedAirQuickturnRotationSign = state.rotation_sign;
        mario.mModernizedAirQuickturnRotatedDeg = state.rotated_this_frame_deg;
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

std::uint16_t NebulaModernizedMovement::landingRecoveryLandTimerMax() {
    return galaxy_snappier::kGalaxyVanillaLandingRecoveryLandTimerMax;
}

void NebulaModernizedMovement::resetSnappierMovementKinematics(Mario& mario) {
    mario.mModernizedRunningTurnSpeedDeg = 0.0f;
    mario.mModernizedMidairTurnSpeedDeg = 0.0f;
    mario.mModernizedPivotActive = false;
    mario.mModernizedPivotWaitFrames = 0u;
    mario.mModernizedPivotFrame = 0u;
}

bool NebulaModernizedMovement::snappierTurnActive(const Mario& mario) {
    if (!snappierMovement()) {
        return false;
    }
    if (isCircleSpinGestureInProgress(mario)) {
        return false;
    }
    if (mario.mMovementStates.turnBrake || isOdysseyGroundBrakeActive(mario) || mario.mMovementStates.tornado ||
        mario.mMovementStates.slopeSlide) {
        return false;
    }
    return true;
}

bool NebulaModernizedMovement::handleStandstillPivot(Mario& mario, const Vec3f& moveDirOnShadow, f32 turnAngleRad, bool keepFront) {
    if (!snappierTurnActive(mario) || mario.mMovementStates.onIce) {
        storePivotState(mario, galaxy_snappier::PivotState{});
        return false;
    }

    const float turnDeg = galaxy_snappier::kRadToDeg * turnAngleRad;
    if (turnDeg < galaxy_snappier::kPivotEnterStickAngleDeg) {
        storePivotState(mario, galaxy_snappier::PivotState{});
        return false;
    }

    Vec3f frontOnShadow{};
    MR::vecKillElement(mario.mFrontVec, *mario.getGravityVec(), &frontOnShadow);
    MR::normalizeOrZero(&frontOnShadow);

    const float signedAngleDeg =
        signedHorizontalAngleRad(frontOnShadow, moveDirOnShadow, *mario.getGravityVec()) * galaxy_snappier::kRadToDeg;

    galaxy_snappier::PivotState pivot = loadPivotState(mario);
    if (!pivot.active) {
        galaxy_snappier::begin_pivot(pivot, signedAngleDeg);
    }

    const galaxy_snappier::PivotStep pivotStep = galaxy_snappier::step_pivot(pivot, signedAngleDeg);
    storePivotState(mario, pivot);

    applyYawRotationRadians(mario, pivotStep.rotation_deg * galaxy_snappier::kDegToRad, keepFront);

    return !pivotStep.finished;
}

bool NebulaModernizedMovement::tryApplySnappierGroundTurn(Mario& mario, const Vec3f& moveDirOnShadow, f32 stickRadius,
                                                          bool orbitSteer, bool keepFront) {
    (void)stickRadius;
    if (!snappierTurnActive(mario) || !mario.mMovementStates.onGround || orbitSteer) {
        mario.mModernizedRunningTurnSpeedDeg = 0.0f;
        return false;
    }

    Vec3f frontOnShadow{};
    MR::vecKillElement(mario.mFrontVec, *mario.getGravityVec(), &frontOnShadow);
    MR::normalizeOrZero(&frontOnShadow);

    const float stickAngleDeg = stickWorldAngleDeg(mario);
    const float offFacingDeg = facingToStickDeg(frontOnShadow, moveDirOnShadow);
    const float turnSign = turnSignTowardStick(mario, frontOnShadow, moveDirOnShadow);

    galaxy_snappier::RunningTurnState state{};
    state.angular_speed_deg = mario.mModernizedRunningTurnSpeedDeg;
    state.has_prev_stick_angle = true;
    state.prev_stick_angle_deg = galaxy_snappier::kRadToDeg * mario.mPrevStickAngle;

    const galaxy_snappier::RunningTurnStep step = galaxy_snappier::step_running_turn(
        state, stickAngleDeg, offFacingDeg, turnSign, horizontalForwardSpeedUfr(mario));
    mario.mModernizedRunningTurnSpeedDeg = step.new_angular_speed_deg;

    applyYawRotationRadians(mario, step.applied_rotation_deg * galaxy_snappier::kDegToRad, keepFront);
    return true;
}

bool NebulaModernizedMovement::tryApplySnappierMidairTurn(Mario& mario, const Vec3f& moveDirOnShadow, f32 stickRadius,
                                                          bool orbitSteer, bool keepFront) {
    if (!snappierTurnActive(mario) || !mario.mMovementStates.jumping || orbitSteer) {
        mario.mModernizedMidairTurnSpeedDeg = 0.0f;
        return false;
    }

    Vec3f frontOnShadow{};
    MR::vecKillElement(mario.mFrontVec, *mario.getGravityVec(), &frontOnShadow);
    MR::normalizeOrZero(&frontOnShadow);

    const float stickAngleDeg = stickWorldAngleDeg(mario);
    const float offFacingDeg = facingToStickDeg(frontOnShadow, moveDirOnShadow);
    if (offFacingDeg >= galaxy_snappier::kMidairQuickTurnStickAngleDeg) {
        return false;
    }
    const float turnSign = turnSignTowardStick(mario, frontOnShadow, moveDirOnShadow);
    const bool stickNeutral = MR::isNearZero(mario.mStickPos.z);

    galaxy_snappier::MidairFacingState state{};
    state.angular_speed_deg = mario.mModernizedMidairTurnSpeedDeg;
    state.has_prev_stick_angle = true;
    state.prev_stick_angle_deg = galaxy_snappier::kRadToDeg * mario.mPrevStickAngle;

    const galaxy_snappier::MidairFacingStep step =
        galaxy_snappier::step_midair_facing(state, stickAngleDeg, offFacingDeg, turnSign, stickRadius, stickNeutral);
    mario.mModernizedMidairTurnSpeedDeg = step.new_angular_speed_deg;

    applyYawRotationRadians(mario, step.applied_rotation_deg * galaxy_snappier::kDegToRad, keepFront);
    return true;
}

float NebulaModernizedMovement::scaleSnappierAirWalkAccel(float baseAccel, const Vec3f& moveDir,
                                                          const Vec3f& initialJumpHorizontal) {
    if (!snappierMovement()) {
        return baseAccel;
    }

    Vec3f initialNorm(initialJumpHorizontal);
    MR::normalizeOrZero(&initialNorm);
    Vec3f moveNorm(moveDir);
    MR::normalizeOrZero(&moveNorm);

    const float along = moveNorm.dot(initialNorm);
    Vec3f side(moveNorm);
    side -= initialNorm * along;
    const float sideways = side.length();
    return galaxy_snappier::scale_air_walk_accel_magnitude(baseAccel, along, sideways);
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
    resetCircleSpinAccumulator(mario.mModernizedCircleSpin);
}

bool NebulaModernizedMovement::isCircleSpinGestureInProgress(const Mario& mario) {
    if (!spinCircle()) {
        return false;
    }

    return galaxy::modernized::circle_spin_suppresses_quick_turn(mario.mModernizedCircleSpin);
}

bool NebulaModernizedMovement::isCircleSpinGalaxyMovementOverrideEligible(const Mario& mario) {
    if (mario.mMovementStates.turnBrake) {
        return true;
    }

    if (mario.mBrakeTimer != 0u || mario.mBrakeFirstTimer != 0u) {
        return true;
    }

    if (mario.mCorrectionTurnTimer != 0u || mario.mActionStates.heavySteeringTurn) {
        return true;
    }

    if (mario.isAnimationRun("ブレーキ") || mario.isAnimationRun("歩行制動ブレーキ") || mario.isAnimationRun("ターンブレーキ") ||
        mario.isAnimationRun("ターンブレーキ滑り床")) {
        return true;
    }

    if (mario.mTargetWalkSpeedIndex > 0 && mario.mWalkSpeed > 0.05f) {
        return true;
    }

    if (mario.mActionStates.heavySteeringStick && mario.mWalkSpeed < 0.12f) {
        return true;
    }

    return false;
}

bool NebulaModernizedMovement::isCircleSpinGalaxySpinActive(const MarioActor& actor) {
    return actor.mSpinIntervalTimer != 0u;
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

    CircleSpinAccumulatorState& state = mario.mModernizedCircleSpin;
    (void)stepCircleSpinAccumulator(state, stickX, stickY, movementActive);

    const bool eligibleOverride = isCircleSpinGalaxyMovementOverrideEligible(mario);
    if (galaxy::modernized::circle_spin_should_trigger_buffered_spin(state, eligibleOverride) &&
        !isCircleSpinGalaxySpinActive(actor)) {
        actor.mMainSpinTrigger = true;
        galaxy::modernized::circle_spin_consume_override_buffer(state);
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

void NebulaModernizedMovement::resetOdysseyQuickTurnState(Mario& mario) {
    if (isOdysseyGroundBrakeActive(mario)) {
        mario.mMovementStates.turnBrake = false;
        mario.stopAnimation("ターンブレーキ");
    }
    OdysseyGroundBrakeState brake{};
    reset_odyssey_ground_brake(brake);
    storeOdysseyGroundBrakeState(mario, brake);
    OdysseyMidairQuickturnState air{};
    reset_odyssey_midair_quickturn(air);
    storeMidairQuickturnState(mario, air);
}

bool NebulaModernizedMovement::isOdysseyGroundBrakeActive(const Mario& mario) {
    return mario.mModernizedOdysseyBrakePhase != static_cast<u8>(OdysseyGroundBrakePhase::Idle);
}

void NebulaModernizedMovement::updateOdysseyGroundBrake(Mario& mario, bool& keepFront, bool movement_context_ok,
                                                        bool requesting_stop, f32 stick_vs_facing_deg, bool stick_back) {
    if (!quickTurnaround()) {
        resetOdysseyQuickTurnState(mario);
        return;
    }

    const MarioConstTable* table = mario.mActor->getConst().getTable();
    const bool circle_spin_blocks = isCircleSpinGestureInProgress(mario);
    const bool entry_allowed = galaxy::modernized::odyssey_ground_brake_entry_allowed(true, movement_context_ok, circle_spin_blocks);

    OdysseyGroundBrakeStepInput input{};
    input.stick_active = mario.isStickOn();
    input.stick_vs_facing_deg = stick_vs_facing_deg;
    input.stick_back_relative_to_facing = stick_back;
    input.requesting_stop = requesting_stop;
    input.walk_speed = mario.mWalkSpeed;
    input.min_walk_speed = table->mSlipSpeed;
    input.movement_ok = movement_context_ok || isOdysseyGroundBrakeActive(mario);
    input.entry_allowed = entry_allowed;

    OdysseyGroundBrakeState state{};
    loadOdysseyGroundBrakeState(mario, state);
    const auto result = step_odyssey_ground_brake(state, input);
    storeOdysseyGroundBrakeState(mario, state);

    if (result.clear_galaxy_turn_ready) {
        mario.mTurnReadyTimer = 0;
    }

    if (!result.active) {
        return;
    }

    mario.mTurnSlipTimer = 0;
    mario.mMovementStates.turnStickNeutral = false;
    mario.mWalkSpeed = result.walk_speed;
    mario.mMovementStates.turnBrake = true;

    if (result.begin_turn_brake_anim) {
        mario.mTurnFrontVec = mario.mFrontVec;
        mario.changeAnimation("ターンブレーキ");
        if (result.play_brake_effect) {
            mario.playEffect("共通ブレーキ");
        }
        mario.startPadVib(2);
    }

    if (result.instant_flip_front && !keepFront) {
        mario.setFrontVecKeepUp(-mario.mFrontVec);
        keepFront = true;
    }

    if (result.resume_running) {
        mario.mMovementStates.turnBrake = false;
        mario.stopAnimation("ターンブレーキ");
        keepFront = false;
        if (mario.mStickPos.z < 0.1f) {
            mario.stopWalk();
        }
    }
}

f32 NebulaModernizedMovement::computeOdysseyMidairQuickturnDegrees(Mario& mario, f32 stick_vs_facing_deg,
                                                                   f32 stick_cross_sign, bool stick_neutral) {
    if (!quickTurnaround() || !mario.mMovementStates.jumping) {
        OdysseyMidairQuickturnState air{};
        reset_odyssey_midair_quickturn(air);
        storeMidairQuickturnState(mario, air);
        return 0.0f;
    }

    OdysseyMidairQuickturnState air{};
    loadMidairQuickturnState(mario, air);
    const float rotation =
        galaxy::modernized::odyssey_midair_quickturn_rotation_deg(air, true, stick_vs_facing_deg, stick_cross_sign,
                                                                 stick_neutral);
    storeMidairQuickturnState(mario, air);
    return rotation;
}