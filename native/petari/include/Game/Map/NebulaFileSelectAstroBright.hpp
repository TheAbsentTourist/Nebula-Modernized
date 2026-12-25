#pragma once

#include "Game/MapObj/BrightObj.hpp"

class NebulaFileSelectCenterStar;

// Bright-object samples for the file-select AstroCore centre orb (LensFlareDirector occlusion).
inline constexpr f32 kFileSelectLensFlareDrawScale = 0.22f;

class NebulaFileSelectAstroBright final : public BrightObjBase {
public:
    NebulaFileSelectAstroBright();
    ~NebulaFileSelectAstroBright() override;

    void attach(NebulaFileSelectCenterStar* pStar, f32 sampleRadius);
    void detach();
    void syncDrawState(const Vec3f& pos, f32 sampleRadius);

    bool isShining() const override;
    void getNowCenter(Vec2f* pDst) const override;

private:
    NebulaFileSelectCenterStar* mStar;
    f32 mSampleRadius;
    bool mWasDetached;
};