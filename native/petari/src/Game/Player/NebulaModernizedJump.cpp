#include "Game/Player/Mario.hpp"
#include "Game/Player/NebulaModernizedJump.hpp"

namespace NebulaModernizedJump {
    void tryHipDropRecoveryJump(Mario& mario) {
        mario.tryJump();

        if (!mario.mMovementStates.jumping) {
            return;
        }

        // Only boost a plain ground jump out of the pound recovery, not backflips, long jumps, or triple chains.
        if (mario.mJumpKind != 0) {
            return;
        }

        if (mario.mMovementStates.spinBlocked) {
            return;
        }

        mario.trySpinJump(false);
    }
}  // namespace NebulaModernizedJump