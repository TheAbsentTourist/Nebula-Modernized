#pragma once

#include "Game/LiveActor/LiveActor.hpp"

class FileSelectCameraController : public LiveActor {
public:
    FileSelectCameraController(const char* pName);

    virtual void init(const TableIter& rIter) override;
    virtual void appear() override;
    virtual void kill() override;
    virtual void control() override;

    void goToFarPoint();
    void goToTitlePoint();
    void snapToTitlePoint();
    void goToNearPoint(const Vec3f&);
    bool isAtFarPoint() const;
    bool isAtTitlePoint() const;
    bool isAtNearPoint() const;
    bool isToOrAtFarPoint() const;
    bool isToOrAtTitlePoint() const;
    bool isToOrAtNearPoint() const;

    void exeTitle();
    void exeMoveToFarPoint();
    void exeFarPoint();
    void exeMoveToTitlePoint();
    void exeTitlePoint();
    void exeMoveToNearPoint();
    void exeNearPoint();

private:
    Vec3f mNearTarget;
    Vec3f mWPoint;
    Vec3f mPrevWPoint;
    f32 mFovy;
    f32 mPrevFovy;
    Vec3f mUpVec;
};
