#pragma once

#include <galaxy/circle_spin_accumulator.h>
#include <galaxy/odyssey_quick_turnaround.h>
#include <galaxy/smo_snappier_movement.h>

#include <cstdint>
#include <nebula_geometry.hpp>

class Mario;
class MarioActor;
struct MarioConstTable;

// Odyssey-inspired movement tweaks (each toggleable via host settings / NEBULA_OPTION_MOVEMENT_*).
namespace NebulaModernizedMovement {
    constexpr std::uint8_t kCoyoteTimeFrames = 6u;
    constexpr std::uint8_t kJumpPreInputBufferFrames = 5u;

    constexpr std::uint8_t kHipDropJumpPermitBeginFrame = 5u;
    constexpr std::uint8_t kHipDropJumpPermitEndFrame = 30u;
    constexpr std::uint8_t kHipDropLandCancelFrame = 24u;
    constexpr std::uint8_t kHipDropJumpPreInputBufferFrames = 5u;
    constexpr std::uint16_t kHipDropSpinLandCancelFrame = 0x2Du;

    constexpr std::uint16_t kHipDropZeroGrTimeModernized = 0u;

    using CircleSpinAccumulatorState = galaxy::modernized::CircleSpinAccumulatorState;
    constexpr std::uint8_t kCircleSpinMinWindowFrames = galaxy::modernized::kCircleSpinMinWindowFrames;
    constexpr std::uint8_t kCircleSpinMaxWindowFrames = galaxy::modernized::kCircleSpinMaxWindowFrames;
    constexpr float kCircleSpinMinSignedArea = galaxy::modernized::kCircleSpinMinSignedArea;
    constexpr float kCircleSpinEndpointDotMin = galaxy::modernized::kCircleSpinEndpointDotMin;
    constexpr std::uint8_t kCircleSpinOverrideBufferFrames = galaxy::modernized::kCircleSpinOverrideBufferFrames;
    constexpr float kCircleSpinMinStickMagnitude = galaxy::modernized::kCircleSpinMinStickMagnitude;

    inline void resetCircleSpinAccumulator(CircleSpinAccumulatorState& state) {
        galaxy::modernized::reset_circle_spin_accumulator(state);
        state.spinOverrideBufferFrames = 0u;
    }

    inline bool stepCircleSpinAccumulator(CircleSpinAccumulatorState& state, float stickX, float stickY,
                                          bool movementActive) {
        return galaxy::modernized::step_circle_spin_accumulator(state, stickX, stickY, movementActive);
    }

    bool hipDropJumpBoost();
    bool quickTurnaround();
    bool coyoteTime();
    bool jumpPreInputBuffer();
    bool fasterHipDropStart();
    bool snappierMovement();
    bool spinCircle();

    std::uint16_t hipDropZeroGrTime(const MarioConstTable& table);
    std::uint16_t landingRecoveryLandTimerMax();

    void resetSnappierMovementKinematics(Mario& mario);
    void resetStandstillPivot(Mario& mario);

    bool snappierTurnActive(const Mario& mario);
    bool handleStandstillPivot(Mario& mario, const Vec3f& moveDirOnShadow, f32 turnAngleRad, bool keepFront);
    bool tryApplySnappierMidairTurn(Mario& mario, const Vec3f& moveDirOnShadow, f32 stickRadius, bool orbitSteer, bool keepFront);
    bool tryApplySnappierGroundTurn(Mario& mario, const Vec3f& moveDirOnShadow, f32 stickRadius, bool orbitSteer, bool keepFront);
    float scaleSnappierAirWalkAccel(float baseAccel, const Vec3f& moveDir, const Vec3f& initialJumpHorizontal);

    bool isCoyoteEligible(const Mario& mario);
    void resetCoyoteAndJumpBuffer(Mario& mario);
    void resetHipDropJumpState(Mario& mario);
    void resetCircleSpinState(Mario& mario);
    void tickHipDropPostLandBoostTimer(Mario& mario, bool onGround);
    void tickCoyoteTime(Mario& mario, bool wasOnGround);
    bool consumeCoyoteJump(Mario& mario, bool jumpRequested);
    void onJumpPreInputPressed(Mario& mario);
    void tickJumpPreInputBuffer(Mario& mario);
    bool consumeJumpPreInputBuffer(Mario& mario);

    bool isCircleSpinMovementActive(const Mario& mario);
    bool isCircleSpinGestureInProgress(const Mario& mario);
    bool isCircleSpinGalaxyMovementOverrideEligible(const Mario& mario);
    bool isCircleSpinGalaxySpinActive(const MarioActor& actor);
    void syncCircleSpinMovementContext(Mario& mario);
    void updateCircleSpinBeforeSwing(Mario& mario, MarioActor& actor);

    void resetOdysseyQuickTurnState(Mario& mario);
    bool isOdysseyGroundBrakeActive(const Mario& mario);
    void updateOdysseyGroundBrake(Mario& mario, bool& keepFront, bool movement_context_ok, bool requesting_stop,
                                  f32 stick_vs_facing_deg, bool stick_back);
    f32 computeOdysseyMidairQuickturnDegrees(Mario& mario, f32 stick_vs_facing_deg, f32 stick_cross_sign, bool stick_neutral);
    std::uint16_t turnReadyFrames(const Mario& mario);
    std::uint16_t turnSlipFrames(const Mario& mario);
    float turnaroundAnimSpeed();
}  // namespace NebulaModernizedMovement
