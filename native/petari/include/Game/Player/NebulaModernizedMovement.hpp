#pragma once

#include <galaxy/circle_spin_accumulator.h>

#include <cstdint>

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

    // Snappier-movement multipliers (applied only while the toggle is on).
    constexpr float kGroundTurnAngleSpeedScale = 1.12f;
    constexpr float kAirTurnWeakRatioScale = 1.2f;
    constexpr std::uint16_t kLandingRecoveryLandTimerMax = 20u;
    constexpr float kGroundWalkAccelScale = 1.08f;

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
    float scaleGroundTurnAngleSpeed(float turnAngleSpeed);
    float scaleAirWeakTurnRatio(float weakTurnRatio);
    std::uint16_t landingRecoveryLandTimerMax();
    float scaleGroundWalkAccel(float accel);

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
}  // namespace NebulaModernizedMovement