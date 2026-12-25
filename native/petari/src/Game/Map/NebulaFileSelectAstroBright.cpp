#include "Game/Map/NebulaFileSelectAstroBright.hpp"

#include "Game/Map/NebulaFileSelectCenterStar.hpp"
#include "Game/Screen/LensFlare.hpp"
#include "Game/Util/CameraUtil.hpp"
#include "Game/Util/LiveActorUtil.hpp"
#include "Game/Util/MathUtil.hpp"
#include "Game/System/NebulaFrameClock.hpp"

namespace {
    void calcNowCenter(Vec2f* pDst, const Vec3f& rTrans) {
        Vec3f vec;
        MR::getCameraViewMtx().mult(rTrans, vec);
        f32 w = -vec.z;
        if (w < 1.0f) {
            w = 1.0f;
        }
        const f32 lines = 0.5f * static_cast< f32 >(static_cast< s32 >(NebulaFrameClock::cScreenLines)) / MR::tanDegree(MR::getFovy() * 0.5f);
        pDst->x = lines * vec.x / w;
        pDst->y = lines * -vec.y / w;
    }
}  // namespace

NebulaFileSelectAstroBright::NebulaFileSelectAstroBright() : BrightObjBase(), mStar(nullptr), mSampleRadius(0.0f), mWasDetached(false) {
}

NebulaFileSelectAstroBright::~NebulaFileSelectAstroBright() {
    detach();
}

void NebulaFileSelectAstroBright::attach(NebulaFileSelectCenterStar* pStar, f32 sampleRadius) {
    if (pStar != nullptr && mStar == nullptr && mWasDetached) {
        MR::addBrightObj(this);
        mWasDetached = false;
    }
    mStar = pStar;
    mSampleRadius = sampleRadius;
    syncDrawState(pStar != nullptr ? pStar->mPosition : Vec3f(0.0f, 0.0f, 0.0f), sampleRadius);
}

void NebulaFileSelectAstroBright::detach() {
    if (mStar != nullptr) {
        MR::removeBrightObj(this);
        mWasDetached = true;
        mStar = nullptr;
        mSampleRadius = 0.0f;
    }
}

void NebulaFileSelectAstroBright::syncDrawState(const Vec3f& pos, f32 sampleRadius) {
    mDrawPos.set(pos);
    mDrawRadius = sampleRadius;
    mSampleRadius = sampleRadius;
}

bool NebulaFileSelectAstroBright::isShining() const {
    return mStar != nullptr && mStar->isLoaded() && !MR::isDead(mStar) && !MR::isHiddenModel(mStar);
}

void NebulaFileSelectAstroBright::getNowCenter(Vec2f* pDst) const {
    if (mStar == nullptr) {
        pDst->zero();
        return;
    }
    ::calcNowCenter(pDst, mStar->mPosition);
}