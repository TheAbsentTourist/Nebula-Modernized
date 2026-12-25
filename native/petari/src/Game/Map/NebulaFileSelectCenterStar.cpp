#include "Game/Map/NebulaFileSelectCenterStar.hpp"

#include "Game/LiveActor/Nerve.hpp"
#include "Game/MapObj/PowerStar.hpp"
#include "Game/Util/FileUtil.hpp"
#include "Game/Util/LiveActorUtil.hpp"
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
}  // namespace

NebulaFileSelectCenterStar::NebulaFileSelectCenterStar(const char* pName) : LiveActor(pName), mIsLoaded(false), mSpinY(0.0f) {
    lumacore::setClass(this, lumacore::kClassId< NebulaFileSelectCenterStar >);
}

void NebulaFileSelectCenterStar::init(const TableIter& /*rIter*/) {
    const char* pModel = ::pickStarModelName();
    if (pModel == nullptr) {
        mIsLoaded = false;
        return;
    }

    initModelManagerWithAnm(pModel, nullptr, false);
    if (MR::isEqualString(pModel, "GrandStar")) {
        PowerStar::setupColorAtResultSequence(this, true);
    }
    mScale.set(cScale);
    mIsLoaded = true;

    MR::connectToSceneMapObjDecoration(this);
    MR::invalidateClipping(this);
    initNerve(GET_NERVE_ANON(NebulaFileSelectCenterStarNrvWait));
}

void NebulaFileSelectCenterStar::control() {
    if (!mIsLoaded) {
        return;
    }
    mSpinY = MR::repeat(mSpinY + cSpinSpeedDeg, 0.0f, 360.0f);
}

void NebulaFileSelectCenterStar::calcAndSetBaseMtx() {
    if (!mIsLoaded) {
        return;
    }
    Pos3f mtx;
    mtx.makeRotate(Vec3f(0.0f, 1.0f, 0.0f), mSpinY);
    mtx.setTrans(mPosition);
    MR::setBaseTRMtx(this, mtx);
}

bool NebulaFileSelectCenterStar::receiveOtherMsg(u32 /*msg*/, HitSensor* /*pSender*/, HitSensor* /*pReceiver*/) {
    return false;
}

void NebulaFileSelectCenterStar::exeWait() {
}