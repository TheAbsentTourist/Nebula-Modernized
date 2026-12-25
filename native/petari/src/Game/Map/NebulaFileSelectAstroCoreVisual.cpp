#include "Game/Map/NebulaFileSelectAstroCoreVisual.hpp"

#include "Game/LiveActor/PartsModel.hpp"
#include "Game/System/GameDataFunction.hpp"
#include "Game/System/GameDataHolder.hpp"
#include "Game/Util/EffectUtil.hpp"
#include "Game/Util/LiveActorUtil.hpp"
#include "Game/Util/MathUtil.hpp"
#include "Game/Util/ModelUtil.hpp"
#include "Game/Util/StringUtil.hpp"

namespace {
    // Matches MapObj/AstroCore.cpp hit sensor radii at each Revival stage (index = stage).
    const f32 sSensorRadiusByStage[] = {100.0f, 300.0f, 350.0f, 420.0f, 480.0f, 540.0f, 600.0f};

    void syncBloomAnimStart(PartsModel* pBloom) {
        if (pBloom == nullptr) {
            return;
        }

        MR::FormattedName bloomAnim("%sBloom", NebulaFileSelectAstroCoreVisual::kModelName);
        if (MR::tryStartAllAnim(pBloom, bloomAnim.c_str())) {
            return;
        }

        MR::tryStartAllAnim(pBloom, NebulaFileSelectAstroCoreVisual::kModelName);
    }
}  // namespace

namespace NebulaFileSelectAstroCoreVisual {
s32 clampStage(s32 stage) {
    return MR::clamp(stage, 0, 6);
}

s32 openedDomeNumFromHolder(const GameDataHolder* pHolder) {
    if (pHolder == nullptr) {
        return 0;
    }

    s32 opened = GameDataFunction::calcGrandStarNum(pHolder);
    if (pHolder->hasGrandStar(7)) {
        opened -= 1;
    }

    return clampStage(opened);
}

f32 lensFlareRadiusForStage(s32 stage, f32 baseBoundingRadius) {
    const s32 clamped = clampStage(stage);
    if (baseBoundingRadius <= 0.0f) {
        return ::sSensorRadiusByStage[clamped];
    }

    const f32 fullStage = static_cast< f32 >(::sSensorRadiusByStage[6]);
    const f32 stageRadius = static_cast< f32 >(::sSensorRadiusByStage[clamped]);
    if (fullStage <= 0.0f) {
        return baseBoundingRadius;
    }

    return baseBoundingRadius * (stageRadius / fullStage);
}

void revivalAnimName(s32 stage, char* pOut, u32 outSize) {
    const MR::FormattedName name("Revival%d", clampStage(stage));
    MR::copyString(pOut, name.c_str(), outSize);
}

f32 revivalEndFrame(const LiveActor* pActor, s32 stage) {
    char animName[32];
    revivalAnimName(stage, animName, sizeof(animName));

    // Read clip length from archives; do not start animations (tryStartAllAnim resets pose to frame 0).
    if (MR::isExistBck(pActor, animName)) {
        return static_cast< f32 >(MR::getBckFrameMax(pActor, animName));
    }

    if (MR::isExistBrk(pActor, animName)) {
        return static_cast< f32 >(MR::getBrkFrameMax(pActor, animName));
    }

    return 0.0f;
}

void setupSceneMaterials(LiveActor* pActor) {
    MR::initLightCtrl(pActor);
    MR::prepareMaterials(pActor);
}

void ensureWaitEffect(LiveActor* pActor) {
    if (MR::isExistEffectKeeper(pActor)) {
        return;
    }

    pActor->initEffectKeeper(0, kModelName);
}

void emitWaitEffectIfReady(LiveActor* pActor) {
    if (!MR::isExistEffectKeeper(pActor)) {
        return;
    }

    if (!MR::isRegisteredEffect(pActor, kModelName)) {
        return;
    }

    if (MR::isEffectValid(pActor, kModelName)) {
        return;
    }

    MR::emitEffect(pActor, kModelName);
}

void startSurfaceTextureLoop(LiveActor* pActor) {
    if (MR::isExistBtk(pActor, kModelName)) {
        MR::startBtk(pActor, kModelName);
    }
}

void syncBloomPose(PartsModel* pBloom, s32 stage, f32 revivalFrame) {
    if (pBloom == nullptr) {
        return;
    }

    char animName[32];
    revivalAnimName(stage, animName, sizeof(animName));

    if (!MR::isExistBck(pBloom, animName) && !MR::isExistBrk(pBloom, animName) && !MR::isExistBtp(pBloom, animName)) {
        syncBloomAnimStart(pBloom);
    } else {
        MR::tryStartAllAnim(pBloom, animName);
    }

    MR::setAllAnimFrame(pBloom, animName, revivalFrame);

    if (MR::isExistBck(pBloom, animName)) {
        MR::stopBck(pBloom);
    }

    if (MR::isExistBrk(pBloom, animName)) {
        MR::setBrkFrameAndStop(pBloom, revivalFrame);
    }

    startSurfaceTextureLoop(pBloom);
}

void applyStagePose(LiveActor* pActor, PartsModel* pBloom, s32 stage, f32 revivalFrame) {
    char animName[32];
    revivalAnimName(stage, animName, sizeof(animName));

    MR::tryStartAllAnim(pActor, animName);
    MR::setAllAnimFrame(pActor, animName, revivalFrame);

    if (MR::isExistBck(pActor, animName)) {
        MR::stopBck(pActor);
    }

    if (MR::isExistBrk(pActor, animName)) {
        MR::setBrkFrameAndStop(pActor, revivalFrame);
    }

    startSurfaceTextureLoop(pActor);
    syncBloomPose(pBloom, stage, revivalFrame);
}

void applyStageAtEnd(LiveActor* pActor, PartsModel* pBloom, s32 stage) {
    char animName[32];
    revivalAnimName(stage, animName, sizeof(animName));

    MR::startAllAnim(pActor, animName);
    MR::setAllAnimFrameAtEnd(pActor, animName);

    if (MR::isExistBck(pActor, animName)) {
        MR::stopBck(pActor);
    }

    if (MR::isExistBrk(pActor, animName)) {
        MR::setBrkFrameEndAndStop(pActor);
    }

    startSurfaceTextureLoop(pActor);
    syncBloomPose(pBloom, stage, revivalEndFrame(pActor, stage));
}

}  // namespace NebulaFileSelectAstroCoreVisual