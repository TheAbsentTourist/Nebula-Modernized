#pragma once

#include <Types.hpp>

class Mario;

namespace NebulaModernizedJump {
    // Odyssey PlayerConst / hip-drop jump timing (60 fps).
    constexpr u16 kHipDropJumpPermitBeginFrame = 5;
    constexpr u16 kHipDropLandCancelFrame = 24;
    constexpr u16 kHipDropJumpPermitEndFrame = 30;
    constexpr u8 kHipDropJumpPreInputBufferFrames = 5;

    constexpr u16 kHipDropSpinLandCancelFrame = 0x2D;

    void resetHipDropJumpState(Mario& mario);

    void onHipDropTouchdown(Mario& mario);

    void registerHipDropJumpPreInput(Mario& mario);

    void tickHipDropJumpPreInput(Mario& mario);

    void tickHipDropJumpWindowOnGround(Mario& mario);

    bool isHipDropJumpPermitFrame(const Mario& mario);

    bool shouldEndHipDropLandingForJump(const Mario& mario, bool jumpPressedThisFrame);

    bool shouldHipDropLandingTryJump(const Mario& mario, bool jumpPressedThisFrame);

    u16 hipDropLandStickCancelFrame(Mario& mario);

    void applyHipDropRecoveryPlainJumpBoost(Mario& mario);

    void applyHipDropRecoveryPlainJumpBoostAfterTryJump(Mario& mario);
}