#pragma once

#include "Game/LiveActor/LiveActor.hpp"

// Observatory Grand Star model at the centre of the file-select planet ring.
class NebulaFileSelectCenterStar : public LiveActor {
public:
    explicit NebulaFileSelectCenterStar(const char* pName);

    virtual void init(const TableIter& rIter) override;
    virtual void control() override;
    virtual void calcAndSetBaseMtx() override;
    virtual bool receiveOtherMsg(u32 msg, HitSensor* pSender, HitSensor* pReceiver) override;

    [[nodiscard]] bool isLoaded() const { return mIsLoaded; }

    void exeWait();

private:
    bool mIsLoaded;
    f32 mSpinRad;
};