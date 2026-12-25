#pragma once

#include "Game/LiveActor/LiveActor.hpp"

class NebulaFileSelectAstroBright;
class PartsModel;

// Comet Observatory AstroCore at the centre of the file-select planet ring.
class NebulaFileSelectCenterStar : public LiveActor {
public:
    explicit NebulaFileSelectCenterStar(const char* pName);

    void init(const TableIter& rIter) override;
    void appear() override;
    void kill() override;
    void control() override;
    void calcAndSetBaseMtx() override;
    bool receiveOtherMsg(u32 msg, HitSensor* pSender, HitSensor* pReceiver) override;

    [[nodiscard]] bool isLoaded() const { return mIsLoaded; }

    void exeWait();

private:
    bool mIsLoaded;
    f32 mSpinRad;
    f32 mLensFlareRadius;
    PartsModel* mBloomModel;
    NebulaFileSelectAstroBright* mAstroBright;
};