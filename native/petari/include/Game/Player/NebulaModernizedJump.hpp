#pragma once

class Mario;

namespace NebulaModernizedJump {
    void applyHipDropRecoveryPlainJumpBoost(Mario& mario);
    void resetHipDropJumpState(Mario& mario);
    void tickHipDropAirbornePreInput(Mario& mario);
    void latchHipDropJumpOnTouchdown(Mario& mario);
    void tickHipDropLandingPreInputLatch(Mario& mario);
    void clearHipDropJumpStateIfBlocked(Mario& mario);
    void onHipDropLandProcExit(Mario& mario, u16 landTimer);
    bool tryFinishHipDropLanding(Mario& mario, bool spinLanding, bool& outShouldEnd);
}  // namespace NebulaModernizedJump