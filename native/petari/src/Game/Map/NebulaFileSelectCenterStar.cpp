#include "Game/Map/NebulaFileSelectCenterStar.hpp"

#include "Game/LiveActor/Nerve.hpp"
#include "Game/Util/FileUtil.hpp"
#include "Game/Util/LiveActorUtil.hpp"
#include "Game/Util/MathUtil.hpp"
#include "Game/Util/ModelUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/System/LumaCore.hpp"

namespace {
    NEW_NERVE(NebulaFileSelectCenterStarNrvWait, NebulaFileSelectCenterStar, Wait);

    const f32 cSpinSpeedDeg = 0.35f;
    const f32 cScale = 3.2f;

    const char* pickStarModelName() {
        if (MR::isExistObjectOrLayoutArchive("GrandStar")) {
            return "GrandStar";
        }
        if (MR::isExistObjectOrLayoutArchive("PowerStar")) {
            return "PowerStar";
        }
        return nullptr;
    }

    void setupFullGrandStarMaterials(LiveActor* pActor) {
        MR::showMaterial(pActor, "FooMat");
        MR::hideMaterial(pActor, "GrandStarEmpty");
        MR::startBrk(pActor, "Recover");
        MR::setBrkFrameEndAndStop(pActor);
    }
}  // namespace

NebulaFileSelectCenterStar::NebulaFileSelectCenterStar(const char* pName) : LiveActor(pName), mIsLoaded(false), mSpinRad(0.0f) {
    lumacore::setClass(this, lumacore::kClassId< NebulaFileSelectCenterStar >);
}

void NebulaFileSelectCenterStar::init(const TableIter& /*rIter*/) {
    const char* pModel = ::pickStarModelName();
    if (pModel == nullptr) {
        mIsLoaded = false;
        return;
    }

    mScale.set(cScale);
    initModelManagerWithAnm(pModel, nullptr, false);
    MR::setBaseScale(this, mScale);
    if (MR::isEqualString(pModel, "GrandStar")) {
        ::setupFullGrandStarMaterials(this);
    } else {
        MR::startBtp(this, "PowerStar");
        MR::setBtpFrameAndStop(this, 0.0f);
        MR::startBva(this, "PowerStar");
        MR::setBvaFrameAndStop(this, 1.0f);
    }
    mIsLoaded = true;

    MR::connectToSceneMapObjDecoration(this);
    MR::invalidateClipping(this);
    initNerve(GET_NERVE_ANON(NebulaFileSelectCenterStarNrvWait));
}

void NebulaFileSelectCenterStar::control() {
    if (!mIsLoaded) {
        return;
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