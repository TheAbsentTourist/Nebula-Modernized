#pragma once

class LayoutActor;

// Nebula-Modernized: file-select slot number circle badges (FileSelectNumber / layout FileNumber).
namespace NebulaFileSelectNumberScale {
inline constexpr f32 kFileSelectNumberScale = 0.65f;

// Call after LayoutActor::calcAnim so layout animations (Appear, SelectIn, …) keep their relative motion.
void applyBadgeScaleAfterAnim(LayoutActor* pActor);
};  // namespace NebulaFileSelectNumberScale