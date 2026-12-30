// Orbit camera: spring-arm near plane must reach draw.view main_eye so shadow volumes and
// silhouette passes share the scene camera's near clip (NebulaOrbitArmCollision::armCollide).
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {
    int s_failures = 0;

    void expect(bool ok, const char* what) {
        if (!ok) {
            std::printf("FAIL %s\n", what);
            s_failures++;
        }
    }

    std::string normalizeNewlines(std::string text) {
        std::string out;
        out.reserve(text.size());
        for (std::size_t i = 0; i < text.size(); i++) {
            const char c = text[i];
            if (c == '\r') {
                if (i + 1 < text.size() && text[i + 1] == '\n') {
                    i++;
                }
                out.push_back('\n');
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    std::string source(const char* path) {
        std::ifstream in(std::string(NATIVE_GAME_SRC) + "/" + path, std::ios::binary);
        return normalizeNewlines(
            std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
    }

    bool holds(const std::string& text, const char* line) {
        return text.find(line) != std::string::npos;
    }
}  // namespace

int main() {
    const std::string orbit = source("Camera/NebulaOrbitCamera.cpp");
    const std::string director = source("Camera/CameraDirector.cpp");
    const std::string draw_view = source("System/LumaDrawView.cpp");

    expect(!orbit.empty() && !director.empty() && !draw_view.empty(), "orbit camera sources are read");
    expect(holds(orbit, "nativeSetMainEye(eye, sCam.watch, pic, fov, settings.collision ? arm.near_z : 0.0f)"),
           "orbit play view passes arm near plane into main_eye");
    expect(holds(orbit, "applyBlendedView(stepped.pose, fov, settings.collision ? arm.near_z : 0.0f)"),
           "orbit blend passes arm near plane into main_eye");
    expect(holds(draw_view, "sMainNear = near_z > 0.0f && finite(near_z) ? near_z : 0.0f;"),
           "draw.view stores native main_eye near plane for mainApply");
    expect(holds(director, "mShaker->movement();\n    checkStartCondition();") &&
               holds(director, "mRotChecker->update();\n    NebulaOrbitCamera::afterCalcPose(this);"),
           "orbit camera publishes after the game's view matrix and shaker run");

    if (s_failures != 0) {
        std::printf("nebula_orbit_camera_near_tests: %d failure(s)\n", s_failures);
        return 1;
    }
    std::printf("nebula_orbit_camera_near_tests: pass\n");
    return 0;
}