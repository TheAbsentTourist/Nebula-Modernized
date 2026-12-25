#include "Game/Map/NebulaFileSelectCenterStar.hpp"

#include "Game/Map/NebulaFileSelectAstroBright.hpp"
#include "Game/Map/NebulaFileSelectAstroCoreVisual.hpp"
#include "Game/LiveActor/Nerve.hpp"
#include "Game/LiveActor/PartsModel.hpp"
#include "Game/System/NebulaFrameClock.hpp"
#include "Game/Util/FileUtil.hpp"
#include "Game/Util/LiveActorUtil.hpp"
#include "Game/Util/MathUtil.hpp"
#include "Game/Util/ModelUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/System/LumaCore.hpp"
#include <galaxy/file_select_ring.h>

namespace {
    NEW_NERVE(NebulaFileSelectCenterStarNrvWait, NebulaFileSelectCenterStar, Wait);

    const f32 cSpinSpeedDeg = 0.35f;
    const f32 cScale = 1.0f;
    const s32 cStageTransitionSteps = NebulaFrameClock::stepsOfSeconds(1) * 65 / 100;

    f32 stageTransitionEase(f32 t) {
        return galaxy::file_select_ring::rotation_ease(t);
    }
}  // namespace

NebulaFileSelectCenterStar::NebulaFileSelectCenterStar(const char* pName)
    : LiveActor(pName), mIsLoaded(false), mSpinRad(0.0f), mBaseBoundingRadius(0.0f), mLensFlareRadius(0.0f), mDisplayStage(0), mTargetStage(0),
      mTransitionFromStage(0), mTransitionToStage(0), mTransitionStageAnim(0), mTransitionStepsLeft(0), mBloomModel(nullptr), mAstroBright(nullptr) {
    lumacore::setClass(this, lumacore::kClassId< NebulaFileSelectCenterStar >);
}

void NebulaFileSelectCenterStar::init(const TableIter& /*rIter*/) {
    if (!MR::isExistObjectOrLayoutArchive(NebulaFileSelectAstroCoreVisual::kModelName)) {
        mIsLoaded = false;
        return;
    }

    mScale.set(cScale);
    initModelManagerWithAnm(NebulaFileSelectAstroCoreVisual::kModelName, nullptr, false);
    MR::setBaseScale(this, mScale);
    MR::connectToSceneMapObjDecoration(this);
    NebulaFileSelectAstroCoreVisual::setupSceneMaterials(this);
    NebulaFileSelectAstroCoreVisual::ensureWaitEffect(this);

    MR::calcModelBoundingRadius(&mBaseBoundingRadius, this);

    mBloomModel = MR::createBloomModel(this, getBaseMtx());
    if (mBloomModel != nullptr) {
        mBloomModel->mScale.set(mScale);
        MR::setClippingFarMax(mBloomModel);
        mBloomModel->makeActorDead();
    }

    mDisplayStage = 0;
    mTargetStage = 0;
    mTransitionStepsLeft = 0;
    NebulaFileSelectAstroCoreVisual::applyStageAtEnd(this, mBloomModel, 0);
    updateLensFlareRadius(mDisplayStage, NebulaFileSelectAstroCoreVisual::revivalEndFrame(this, mDisplayStage));

    MR::setClippingTypeSphere(this, mLensFlareRadius);
    MR::setClippingFarMax(this);
    MR::invalidateClipping(this);

    mIsLoaded = true;
    mAstroBright = new NebulaFileSelectAstroBright();
    mAstroBright->attach(this, mLensFlareRadius);
    initNerve(GET_NERVE_ANON(NebulaFileSelectCenterStarNrvWait));
}

void NebulaFileSelectCenterStar::appear() {
    showForFileSelect();
}

void NebulaFileSelectCenterStar::showForFileSelect() {
    if (!mIsLoaded) {
        return;
    }

    LiveActor::appear();

    if (mBloomModel != nullptr) {
        mBloomModel->appear();
    }

    if (mAstroBright != nullptr) {
        mAstroBright->attach(this, mLensFlareRadius);
    }

    NebulaFileSelectAstroCoreVisual::emitWaitEffectIfReady(this);
    NebulaFileSelectAstroCoreVisual::applyStagePose(this, mBloomModel, mDisplayStage,
                                                    NebulaFileSelectAstroCoreVisual::revivalEndFrame(this, mDisplayStage));
}

void NebulaFileSelectCenterStar::hideForMainMenu() {
    if (!mIsLoaded) {
        return;
    }

    if (mAstroBright != nullptr) {
        mAstroBright->detach();
    }

    if (mBloomModel != nullptr) {
        mBloomModel->makeActorDead();
    }

    makeActorDead();
}

void NebulaFileSelectCenterStar::kill() {
    if (mAstroBright != nullptr) {
        delete mAstroBright;
        mAstroBright = nullptr;
    }

    if (mBloomModel != nullptr) {
        mBloomModel->kill();
        mBloomModel = nullptr;
    }

    LiveActor::kill();
}

void NebulaFileSelectCenterStar::setTargetObservatoryStage(s32 stage) {
    const s32 clamped = NebulaFileSelectAstroCoreVisual::clampStage(stage);
    if (clamped == mTargetStage) {
        return;
    }

    mTargetStage = clamped;
    beginStageTransition(clamped);
}

void NebulaFileSelectCenterStar::beginStageTransition(s32 toStage) {
    if (mTransitionStepsLeft > 0) {
        mTransitionFromStage = mTransitionToStage;
    } else {
        mTransitionFromStage = mDisplayStage;
    }

    mTransitionToStage = toStage;
    mTransitionStageAnim = toStage > mTransitionFromStage ? toStage : mTransitionFromStage;
    mTransitionStepsLeft = ::cStageTransitionSteps;
}

void NebulaFileSelectCenterStar::stepStageTransition() {
    if (mTransitionStepsLeft <= 0) {
        if (mDisplayStage != mTargetStage) {
            NebulaFileSelectAstroCoreVisual::applyStageAtEnd(this, mBloomModel, mTargetStage);
            mDisplayStage = mTargetStage;
            updateLensFlareRadius(mDisplayStage, NebulaFileSelectAstroCoreVisual::revivalEndFrame(this, mDisplayStage));
        }
        return;
    }

    const f32 duration = static_cast< f32 >(::cStageTransitionSteps);
    const f32 step = duration - static_cast< f32 >(mTransitionStepsLeft);
    const f32 rate = ::stageTransitionEase(step / duration);
  const f32 endFrame = NebulaFileSelectAstroCoreVisual::revivalEndFrame(this, mTransitionStageAnim);
    f32 frame = 0.0f;

    if (mTransitionToStage > mTransitionFromStage) {
        frame = rate * endFrame;
    } else if (mTransitionToStage < mTransitionFromStage) {
        frame = (1.0f - rate) * endFrame;
    } else {
        frame = endFrame;
    }

    NebulaFileSelectAstroCoreVisual::applyStagePose(this, mBloomModel, mTransitionStageAnim, frame);
    updateLensFlareRadius(mTransitionToStage, frame);

    mTransitionStepsLeft--;
    if (mTransitionStepsLeft <= 0) {
        mDisplayStage = mTransitionToStage;
        NebulaFileSelectAstroCoreVisual::applyStageAtEnd(this, mBloomModel, mDisplayStage);
        updateLensFlareRadius(mDisplayStage, NebulaFileSelectAstroCoreVisual::revivalEndFrame(this, mDisplayStage));
    }
}

void NebulaFileSelectCenterStar::updateLensFlareRadius(s32 stage, f32 revivalFrame) {
    const f32 steadyRadius = NebulaFileSelectAstroCoreVisual::lensFlareRadiusForStage(stage, mBaseBoundingRadius);
    const s32 animStage = mTransitionStepsLeft > 0 ? mTransitionStageAnim : stage;
    const f32 endFrame = NebulaFileSelectAstroCoreVisual::revivalEndFrame(this, animStage);
    if (endFrame > 0.0f && mTransitionStepsLeft > 0) {
        const f32 fromRadius = NebulaFileSelectAstroCoreVisual::lensFlareRadiusForStage(mTransitionFromStage, mBaseBoundingRadius);
        const f32 toRadius = NebulaFileSelectAstroCoreVisual::lensFlareRadiusForStage(mTransitionToStage, mBaseBoundingRadius);
        const f32 frameT = MR::clamp(revivalFrame / endFrame, 0.0f, 1.0f);
        mLensFlareRadius = fromRadius + (toRadius - fromRadius) * frameT;
    } else {
        mLensFlareRadius = steadyRadius;
    }

    MR::setClippingTypeSphere(this, mLensFlareRadius);
}

void NebulaFileSelectCenterStar::syncAstroBright() {
    if (mAstroBright != nullptr) {
        mAstroBright->syncDrawState(mPosition, mLensFlareRadius);
    }
}

void NebulaFileSelectCenterStar::control() {
    if (!mIsLoaded) {
        return;
    }

    NebulaFileSelectAstroCoreVisual::emitWaitEffectIfReady(this);
    stepStageTransition();
    syncAstroBright();

    const f32 spinStep = cSpinSpeedDeg * MR::pi() / 180.0f;
    const f32 twoPi = 2.0f * MR::pi();
    mSpinRad = MR::repeat(mSpinRad + spinStep, 0.0f, twoPi);
}

void NebulaFileSelectCenterStar::calcAndSetBaseMtx() {
    if (!mIsLoaded) {
        return;
    }
    Pos3f mtx;
    mtx.makeRotate(Vec3f(0.0f, 1.0f, 0.0f), mSpinRad);
    mtx.setTrans(mPosition);
    MR::setBaseTRMtx(this, mtx);
}

bool NebulaFileSelectCenterStar::receiveOtherMsg(u32 /*msg*/, HitSensor* /*pSender*/, HitSensor* /*pReceiver*/) {
    return false;
}

void NebulaFileSelectCenterStar::exeWait() {
}