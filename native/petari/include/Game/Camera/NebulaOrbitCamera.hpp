#pragma once

// Native orbit camera (Nebula-Modernized). Replaces the galaxy.orbit.camera LumaScript mod at runtime.

#include "Game/System/LumaDrawView.hpp"
#include <nebula_geometry.hpp>

class CameraDirector;

namespace NebulaOrbitCamera {
    void init();
    void afterCalcPose(CameraDirector* director);
    bool enabled();
    bool orbitViewActive();
}  // namespace NebulaOrbitCamera