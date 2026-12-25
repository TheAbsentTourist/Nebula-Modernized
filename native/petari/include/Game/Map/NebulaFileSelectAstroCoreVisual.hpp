#pragma once

class GameDataHolder;
class LiveActor;
class PartsModel;

namespace NebulaFileSelectAstroCoreVisual {
inline constexpr const char* kModelName = "AstroCore";

[[nodiscard]] s32 clampStage(s32 stage);
[[nodiscard]] s32 openedDomeNumFromHolder(const GameDataHolder* pHolder);
[[nodiscard]] f32 lensFlareRadiusForStage(s32 stage, f32 baseBoundingRadius);

void revivalAnimName(s32 stage, char* pOut, u32 outSize);
[[nodiscard]] f32 revivalEndFrame(const LiveActor* pActor, s32 stage);

void setupSceneMaterials(LiveActor* pActor);
void ensureWaitEffect(LiveActor* pActor);
void emitWaitEffectIfReady(LiveActor* pActor);

void applyStagePose(LiveActor* pActor, PartsModel* pBloom, s32 stage, f32 revivalFrame);
void applyStageAtEnd(LiveActor* pActor, PartsModel* pBloom, s32 stage);
void startSurfaceTextureLoop(LiveActor* pActor);
void syncBloomPose(PartsModel* pBloom, s32 stage, f32 revivalFrame);

}  // namespace NebulaFileSelectAstroCoreVisual