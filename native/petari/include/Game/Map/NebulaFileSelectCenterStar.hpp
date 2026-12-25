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

    void hideForMainMenu();
    void showForFileSelect();

    void setTargetObservatoryStage(s32 stage);

    void exeWait();

private:
    void beginStageTransition(s32 toStage);
    void stepStageTransition();
    void updateLensFlareRadius(s32 stage, f32 revivalFrame);
    void syncAstroBright();

    bool mIsLoaded;
    f32 mSpinRad;
    f32 mBaseBoundingRadius;
    f32 mLensFlareRadius;
    s32 mDisplayStage;
    s32 mTargetStage;
    s32 mTransitionFromStage;
    s32 mTransitionToStage;
    s32 mTransitionStageAnim;
    s32 mTransitionStepsLeft;
    PartsModel* mBloomModel;
    NebulaFileSelectAstroBright* mAstroBright;
};