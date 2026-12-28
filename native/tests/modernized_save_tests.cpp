// SPDX-License-Identifier: GPL-3.0-only
#include "Game/System/GameDataPlayerStatus.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/System/NebulaModernizedSave.hpp"
#include "Game/System/SaveBytes.hpp"

#include <cstdio>
#include <cstring>

namespace {
    u32 sSkipStar = 0u;
    u32 sPreserveLives = 0u;
    int sFailures = 0;

    void expect(bool ok, const char* pWhat) {
        if (!ok) {
            printf("FAIL %s\n", pWhat);
            sFailures++;
        }
    }

    u32 option(void*, u32 what) {
        switch (what) {
            case NEBULA_OPTION_SAVE_SKIP_STAR_CONFIRM: return sSkipStar;
            case NEBULA_OPTION_SAVE_PRESERVE_LIVES: return sPreserveLives;
            default: return 0u;
        }
    }
}  // namespace

extern "C" const NebulaHostServices* nebula_host(void) {
    static NebulaHostServices sHost{};
    sHost.option = option;
    return &sHost;
}

int main() {
    expect(NebulaModernizedSave::clampedLivesFromRecord(7u) == 7u, "clamp: a normal count");
    expect(NebulaModernizedSave::clampedLivesFromRecord(99u) == 99u, "clamp: the maximum");
    expect(NebulaModernizedSave::clampedLivesFromRecord(100u) == 99u, "clamp: above the maximum");
    expect(NebulaModernizedSave::clampedLivesFromRecord(0u) == 0u, "clamp: zero is kept");
    expect(!NebulaModernizedSave::skipStarSaveConfirm() && !NebulaModernizedSave::preserveLivesOnLoad(),
           "options default off");

    sPreserveLives = 1u;
    GameDataPlayerStatus player;
    player.initializeData();
    player.mPlayerLeft = 8;
    static u8 sRoom[32];
    SaveWriter writer(sRoom, sizeof(sRoom));
    player.writeRecord(writer);
    GameDataPlayerStatus loaded;
    loaded.initializeData();
    SaveReader reader(sRoom, writer.getPosition());
    expect(loaded.readRecord(reader) == ChunkRead::Ok && loaded.mPlayerLeft == 8u, "preserve: the lives in the file load");
    sPreserveLives = 0u;
    loaded.initializeData();
    SaveReader vanilla(sRoom, writer.getPosition());
    expect(loaded.readRecord(vanilla) == ChunkRead::Ok && loaded.mPlayerLeft == 4u,
           "vanilla: the lives reset to a full stock on load");

    sSkipStar = 1u;
    expect(NebulaModernizedSave::skipStarSaveConfirm(), "autosave option on");
    if (sFailures == 0) {
        printf("modernized save: all passed\n");
    }
    return sFailures == 0 ? 0 : 1;
}