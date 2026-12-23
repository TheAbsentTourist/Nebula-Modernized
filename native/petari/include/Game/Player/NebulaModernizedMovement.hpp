#pragma once

#include <cstdint>

class Mario;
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

    bool originalGalaxyMovement();
    bool hipDropJumpBoost();
    bool quickTurnaround();
    bool coyoteTime();
    bool jumpPreInputBuffer();
    bool fasterHipDropStart();
    bool snappierMovement();

    std::uint16_t hipDropZeroGrTime(const MarioConstTable& table);
    float scaleGroundTurnAngleSpeed(float turnAngleSpeed);
    float scaleAirWeakTurnRatio(float weakTurnRatio);
    std::uint16_t landingRecoveryLandTimerMax();
    float scaleGroundWalkAccel(float accel);

    bool isCoyoteEligible(const Mario& mario);
    void resetCoyoteAndJumpBuffer(Mario& mario);
    void resetHipDropJumpState(Mario& mario);
    void tickHipDropPostLandBoostTimer(Mario& mario, bool onGround);
    void tickCoyoteTime(Mario& mario, bool wasOnGround);
    bool consumeCoyoteJump(Mario& mario, bool jumpRequested);
    void onJumpPreInputPressed(Mario& mario);
    void tickJumpPreInputBuffer(Mario& mario);
    bool consumeJumpPreInputBuffer(Mario& mario);
}  // namespace NebulaModernizedMovement