#include "Game/Map/NebulaFileSelectCenterStar.hpp"

#include "Game/Map/NebulaFileSelectAstroBright.hpp"
#include "Game/LiveActor/Nerve.hpp"
#include "Game/LiveActor/PartsModel.hpp"
#include "Game/Util/FileUtil.hpp"
#include "Game/Util/LiveActorUtil.hpp"
#include "Game/Util/MathUtil.hpp"
#include "Game/Util/ModelUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/Util/StringUtil.hpp"
#include "Game/System/LumaCore.hpp"

namespace {
    NEW_NERVE(NebulaFileSelectCenterStarNrvWait, NebulaFileSelectCenterStar, Wait);

    const f32 cSpinSpeedDeg = 0.35f;
    // Revival6.bck scales the mesh; actor scale 1.0 matches in-game AstroCore stage 6 (~600 sensor radius).
    const f32 cScale = 1.0f;
    const char cRevival6Anim[] = "Revival6";
    const char cModelName[] = "AstroCore";

    void setupAstroCoreFullRevival(LiveActor* pActor) {
        MR::startAllAnim(pActor, cRevival6Anim);
        MR::setAllAnimFrameAtEnd(pActor, cRevival6Anim);

        if (MR::isExistBck(pActor, cRevival6Anim)) {
            MR::stopBck(pActor);
        }

        if (MR::isExistBrk(pActor, cRevival6Anim)) {
            MR::setBrkFrameEndAndStop(pActor);
        }

        // Swirling fire surface: prefer the object-named btk; revival6.btk loops if that is all there is.
        if (MR::isExistBtk(pActor, cModelName)) {
            MR::startBtk(pActor, cModelName);
        } else if (MR::isExistBtk(pActor, cRevival6Anim)) {
            MR::startBtk(pActor, cRevival6Anim);
        }
    }

    void syncBloomAnim(PartsModel* pBloomModel) {
        if (pBloomModel == nullptr) {
            return;
        }

        MR::FormattedName bloomAnim("%sBloom", cModelName);
        if (MR::tryStartAllAnim(pBloomModel, bloomAnim.c_str())) {
            return;
        }

        MR::tryStartAllAnim(pBloomModel, cModelName);
    }
}  // namespace

NebulaFileSelectCenterStar::NebulaFileSelectCenterStar(const char* pName)
    : LiveActor(pName), mIsLoaded(false), mSpinRad(0.0f), mLensFlareRadius(0.0f), mBloomModel(nullptr), mAstroBright(nullptr) {
    lumacore::setClass(this, lumacore::kClassId< NebulaFileSelectCenterStar >);
}

void NebulaFileSelectCenterStar::init(const TableIter& /*rIter*/) {
    if (!MR::isExistObjectOrLayoutArchive(cModelName)) {
        mIsLoaded = false;
        return;
    }

    mScale.set(cScale);
    initModelManagerWithAnm(cModelName, nullptr, false);
    MR::setBaseScale(this, mScale);
    setupAstroCoreFullRevival(this);

    f32 clippingRadius = 0.0f;
    MR::calcModelBoundingRadius(&clippingRadius, this);
    mLensFlareRadius = clippingRadius * cScale;
    MR::setClippingTypeSphere(this, mLensFlareRadius);
    MR::setClippingFarMax(this);
    MR::invalidateClipping(this);

    mBloomModel = MR::createBloomModel(this, getBaseMtx());
    if (mBloomModel != nullptr) {
        mBloomModel->mScale.set(mScale);
        MR::setClippingFarMax(mBloomModel);
        syncBloomAnim(mBloomModel);
        mBloomModel->makeActorDead();
    }

    mIsLoaded = true;
    mAstroBright = new NebulaFileSelectAstroBright();
    mAstroBright->attach(this, mLensFlareRadius);
    MR::connectToSceneMapObjDecoration(this);
    initNerve(GET_NERVE_ANON(NebulaFileSelectCenterStarNrvWait));
}

void NebulaFileSelectCenterStar::appear() {
    LiveActor::appear();

    if (mBloomModel != nullptr) {
        mBloomModel->appear();
        syncBloomAnim(mBloomModel);
    }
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

void NebulaFileSelectCenterStar::control() {
    if (!mIsLoaded) {
        return;
    }

    if (mAstroBright != nullptr) {
        mAstroBright->syncDrawState(mPosition, mLensFlareRadius);
    }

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