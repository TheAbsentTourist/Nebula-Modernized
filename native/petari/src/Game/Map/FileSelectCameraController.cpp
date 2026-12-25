#include "Game/Map/FileSelectCameraController.hpp"
#include "Game/LiveActor/Nerve.hpp"
#include "Game/Util/ActorCameraUtil.hpp"
#include "Game/Util/LiveActorUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/System/NebulaFrameClock.hpp"
#include "Game/System/LumaCore.hpp"
#include <galaxy/file_select_ring.h>

namespace {
    // const Vec cTitleTargetPos = {};
    // const Vec cTitlePos = {};
    // Elevated symmetric camera; ring planets stay at Y = 0 (see galaxy::file_select_ring).
    const Vec cFarTarget = {galaxy::file_select_ring::kFarCameraTargetX, galaxy::file_select_ring::kFarCameraTargetY,
                            galaxy::file_select_ring::kFarCameraTargetZ};
    const Vec cTitleTarget = {0.0f, 15000.0f, 0.0f};
    const Vec cFarPoint = {galaxy::file_select_ring::kFarCameraEyeX, galaxy::file_select_ring::kFarCameraEyeY,
                           galaxy::file_select_ring::kFarCameraEyeZ};
    const Vec cTitlePoint = {0.0f, 15000.0f, 14500.0f};
    const Vec cNearTargetOffset = {0.0f, 1100.0f, 0.0f};
    const Vec cNearPointOffset = {0.0f, 0.0f, 4800.0f};
    const f32 cTitleFovy = 60.0f;
    const f32 cFarFovy = 45.0f;
    const f32 cNearFovy = 50.0f;
};  // namespace

namespace {
    NEW_NERVE(FileSelectCameraControllerNrvTitle, FileSelectCameraController, Title);
    NEW_NERVE(FileSelectCameraControllerNrvMoveToFarPoint, FileSelectCameraController, MoveToFarPoint);
    NEW_NERVE(FileSelectCameraControllerNrvFarPoint, FileSelectCameraController, FarPoint);
    NEW_NERVE(FileSelectCameraControllerNrvMoveToTitlePoint, FileSelectCameraController, MoveToTitlePoint);
    NEW_NERVE(FileSelectCameraControllerNrvTitlePoint, FileSelectCameraController, TitlePoint);
    NEW_NERVE(FileSelectCameraControllerNrvMoveToNearPoint, FileSelectCameraController, MoveToNearPoint);
    NEW_NERVE(FileSelectCameraControllerNrvNearPoint, FileSelectCameraController, NearPoint);
};  // namespace

FileSelectCameraController::FileSelectCameraController(const char* pName)
    : LiveActor(pName), mWPoint(0.0f, 0.0f, 0.0f), mPrevWPoint(0.0f, 0.0f, 0.0f), mFovy(::cTitleFovy), mPrevFovy(::cTitleFovy),
      mUpVec(0.0f, 1.0f, 0.0f) {
    lumacore::setClass(this, lumacore::kClassId< FileSelectCameraController >);
}

void FileSelectCameraController::init(const TableIter& /*rIter*/) {
    MR::connectToSceneMapObjMovement(this);
    MR::invalidateClipping(this);
    MR::initActorCameraProgrammable(this);
    initNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvTitle));
    makeActorDead();
}

void FileSelectCameraController::appear() {
    LiveActor::appear();
    setNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvTitle));
    MR::startActorCameraProgrammable(this);
}

void FileSelectCameraController::kill() {
    LiveActor::kill();
    MR::endActorCameraProgrammable(this, -1, true);
}

void FileSelectCameraController::goToFarPoint() {
    setNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvMoveToFarPoint));
}

void FileSelectCameraController::goToTitlePoint() {
    setNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvMoveToTitlePoint));
}

void FileSelectCameraController::snapToTitlePoint() {
    setNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvTitlePoint));
    mWPoint.set(Vec3f(::cTitleTarget));
    mFovy = ::cTitleFovy;
    mPosition.set(Vec3f(::cTitlePoint));
    mUpVec.set(0.0f, 1.0f, 0.0f);
    mPrevWPoint = mWPoint;
    mPrevFovy = mFovy;
}

void FileSelectCameraController::goToNearPoint(const Vec3f& rPoint) {
    mNearTarget.set(rPoint + Vec3f(::cNearTargetOffset));

    setNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvMoveToNearPoint));
}

bool FileSelectCameraController::isAtFarPoint() const {
    return isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvFarPoint));
}

bool FileSelectCameraController::isAtTitlePoint() const {
    return isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvTitlePoint));
}

bool FileSelectCameraController::isAtNearPoint() const {
    return isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvNearPoint));
}

bool FileSelectCameraController::isToOrAtFarPoint() const {
    return isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvMoveToFarPoint)) || isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvFarPoint));
}

bool FileSelectCameraController::isToOrAtTitlePoint() const {
    return isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvMoveToTitlePoint)) || isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvTitlePoint));
}

bool FileSelectCameraController::isToOrAtNearPoint() const {
    return isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvMoveToNearPoint)) || isNerve(GET_NERVE_ANON(FileSelectCameraControllerNrvNearPoint));
}

void FileSelectCameraController::exeTitle() {
    if (MR::isFirstStep(this)) {
        mWPoint.set(Vec3f(::cTitleTarget));
        mPosition.set(Vec3f(::cTitlePoint));
        mFovy = ::cTitleFovy;
        mUpVec.set(0.0f, 1.0f, 0.0f);
    }
}

void FileSelectCameraController::exeMoveToFarPoint() {
    if (MR::isFirstStep(this)) {
        mUpVec.set(0.0f, 1.0f, 0.0f);
    }

    f32 squaredTime = NebulaFrameClock::secondsOfSteps(getNerveStep());

    squaredTime *= squaredTime;
    mWPoint += (Vec3f(::cFarTarget) - mWPoint) * squaredTime;
    mFovy += (::cFarFovy - mFovy) * squaredTime;
    mPosition.add((Vec3f(::cFarPoint) - mPosition) * squaredTime);

    MR::setNerveAtStep(this, GET_NERVE_ANON(FileSelectCameraControllerNrvFarPoint), NebulaFrameClock::stepsOfSeconds(1));
}

void FileSelectCameraController::exeFarPoint() {
    mWPoint = ::cFarTarget;
    mFovy = ::cFarFovy;
    mPosition.set(Vec3f(::cFarPoint));
}

void FileSelectCameraController::exeMoveToTitlePoint() {
    if (MR::isFirstStep(this)) {
        mUpVec.set(0.0f, 1.0f, 0.0f);
    }

    f32 squaredTime = NebulaFrameClock::secondsOfSteps(getNerveStep());

    squaredTime *= squaredTime;
    mWPoint += (Vec3f(::cTitleTarget) - mWPoint) * squaredTime;
    mFovy += (::cTitleFovy - mFovy) * squaredTime;
    mPosition.add((Vec3f(::cTitlePoint) - mPosition) * squaredTime);

    MR::setNerveAtStep(this, GET_NERVE_ANON(FileSelectCameraControllerNrvTitlePoint), NebulaFrameClock::stepsOfSeconds(1));
}

void FileSelectCameraController::exeTitlePoint() {
    mWPoint.set(Vec3f(::cTitleTarget));
    mFovy = ::cTitleFovy;
    mPosition.set(Vec3f(::cTitlePoint));
    mUpVec.set(0.0f, 1.0f, 0.0f);
}

void FileSelectCameraController::exeMoveToNearPoint() {
    Vec3f nearPoint = mNearTarget + ::cNearPointOffset;
    f32 squaredTime = NebulaFrameClock::secondsOfSteps(getNerveStep());

    squaredTime *= squaredTime;
    mWPoint += (mNearTarget - mWPoint) * squaredTime;
    mFovy += (::cNearFovy - mFovy) * squaredTime;
    mPosition += (nearPoint - mPosition) * squaredTime;

    MR::setNerveAtStep(this, GET_NERVE_ANON(FileSelectCameraControllerNrvNearPoint), NebulaFrameClock::stepsOfSeconds(1));
}

void FileSelectCameraController::exeNearPoint() {
    Vec3f nearPoint = mNearTarget + ::cNearPointOffset;

    mFovy = ::cNearFovy;
    mPosition.set(nearPoint);
}

void FileSelectCameraController::control() {
    MR::setProgrammableCameraParam(this, mPrevWPoint, mPosition, mUpVec);
    MR::setProgrammableCameraParamFovy(this, mPrevFovy);

    mPrevWPoint = mWPoint;
    mPrevFovy = mFovy;
}
