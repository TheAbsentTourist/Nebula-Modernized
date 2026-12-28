#pragma once

#include <nebula_types.h>

namespace NebulaModernizedSave {
    // Skip the star/story save Yes/No prompt when the player chose autosave (pause-menu and quit saves still confirm).
    bool skipStarSaveConfirm();

    // Keep lives from the save file on load instead of resetting to a full stock.
    bool preserveLivesOnLoad();

    // Lives read from a player record, clamped to what the game allows.
    u16 clampedLivesFromRecord(u32 playerLeft);
}  // namespace NebulaModernizedSave