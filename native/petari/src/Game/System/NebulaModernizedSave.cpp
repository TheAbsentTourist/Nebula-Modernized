#include "Game/System/NebulaModernizedSave.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/MathUtil.hpp"

namespace NebulaModernizedSave {
    bool skipStarSaveConfirm() {
        return NebulaHost::option(NEBULA_OPTION_SAVE_SKIP_STAR_CONFIRM) != 0u;
    }

    bool preserveLivesOnLoad() {
        return NebulaHost::option(NEBULA_OPTION_SAVE_PRESERVE_LIVES) != 0u;
    }

    u16 clampedLivesFromRecord(u32 playerLeft) {
        if (playerLeft > 0xFFFFu) {
            return 0u;
        }
        const s32 clamped = MR::clamp(static_cast< s32 >(playerLeft), 0, 99);
        return static_cast< u16 >(clamped);
    }
}  // namespace NebulaModernizedSave