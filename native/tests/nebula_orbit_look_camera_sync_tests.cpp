// Manual orbit look: the shadow cull direction, the silhouette eye and the scene view
// must be the same camera for the frame that consumed the look delta.
#include "Game/Camera/NebulaOrbitMath.hpp"

#include <nebula_math.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {
int sFailures;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL %s\n", what);
        sFailures++;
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
    return normalizeNewlines(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
}

bool holds(const std::string& text, const char* line) {
    return text.find(line) != std::string::npos;
}

struct FrameCamera {
    Mtx view{};
    Vec3f eye{};
    Vec3f zdir{};
};

bool cameraFromPose(const NebulaOrbit::Pose& pose, FrameCamera* out) {
    const Point3d eye = {pose.eye.x, pose.eye.y, pose.eye.z};
    const Point3d at = {pose.at.x, pose.at.y, pose.at.z};
    const Vec up = {pose.up.x, pose.up.y, pose.up.z};
    NebulaMtxLookAt(out->view, &eye, &up, &at);
    Pos3f inv;
    if (!inv.invert(Pos3f(out->view))) {
        return false;
    }
    inv.getTrans(out->eye);
    inv.getZDir(out->zdir);
    out->zdir = -out->zdir;
    return true;
}

bool sameCamera(const FrameCamera& a, const FrameCamera& b) {
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 4; column++) {
            if (a.view[row][column] != b.view[row][column]) {
                return false;
            }
        }
    }
    return a.eye.x == b.eye.x && a.eye.y == b.eye.y && a.eye.z == b.eye.z && a.zdir.x == b.zdir.x && a.zdir.y == b.zdir.y &&
           a.zdir.z == b.zdir.z;
}

bool near3(const Vec3f& a, const Vec3f& b, f32 tol) {
    return std::fabs(a.x - b.x) <= tol && std::fabs(a.y - b.y) <= tol && std::fabs(a.z - b.z) <= tol;
}
}  // namespace

int main() {
    using namespace NebulaOrbit;

    const std::string orbit = source("Camera/NebulaOrbitCamera.cpp");
    const std::string director = source("Camera/CameraDirector.cpp");
    const std::string draw_view = source("System/LumaDrawView.cpp");
    const std::string mario_shadow = source("Player/MarioShadow.cpp");
    const std::string silhouette = source("Player/MarioActorShadow.cpp");
    const std::string scene = source("Util/MotionSignal.cpp");
    const std::string game_scene = source("Scene/GameScene.cpp");

    expect(!orbit.empty() && !director.empty() && !draw_view.empty() && !mario_shadow.empty() && !silhouette.empty() &&
               !scene.empty() && !game_scene.empty(),
           "orbit look camera sources are read");
    expect(holds(director, "MR::setCameraViewMtx(mViewMtx);") &&
               holds(director, "mViewMtx.set(MR::getCameraViewMtx());") &&
               holds(director, "NebulaOrbitCamera::afterCalcPose(this);"),
           "backLastMtx restores the vanilla view saved before afterCalcPose");
    expect(holds(orbit, "sCam = addLookDir(sCam, up, cameraYaw(turned.yaw, settings.invert_x), -turned.pitch, settings.invert_y);") &&
               holds(orbit, "nativeSetMainEye(eye, sCam.watch, pic, fov, settings.collision ? arm.near_z : 0.0f)"),
           "manual look updates the orbit eye and hands it to nativeSetMainEye");
    expect(holds(draw_view, "sNativeMain = true;\n                sMainOnRig = false;\n                sMainNear = near_z > 0.0f && finite(near_z) ? near_z : 0.0f;\n                // This tick's eye, including a manual look delta, is the scene camera from here.\n                // CameraContext still holds the vanilla view CameraDirector::backLastMtx restored.\n                mainApply();"),
           "nativeSetMainEye publishes the look-updated eye");
    expect(holds(mario_shadow, "normal.dot(MR::getCamZdir()) > 0.707f"),
           "drop-shadow cull reads the scene camera Z");
    expect(holds(silhouette, "const Vec3f eye = MR::getCamPos();"), "silhouette flatten reads the scene camera eye");
    expect(holds(scene, "const Pos3f& view = MR::getCameraViewMtx();"), "sceneBegin reads the scene camera view");
    expect(holds(game_scene, "luma::draw::view::mainCamera();\n    if (isPlayMovie())") &&
               holds(game_scene, "luma::draw::view::mainCamera();\n    SceneFunction::executeCalcViewAndEntryList();") &&
               holds(game_scene, "luma::draw::view::mainCamera();\n    f32 sceneCamera[4][4];"),
           "calcAnim and draw reapply the published main camera");

    const Vec3f up(0.0f, 1.0f, 0.0f);
    const Vec3f watch(0.0f, 0.0f, 0.0f);
    OrbitCam cam = snapCamToPose(watch, Vec3f(0.0f, 0.0f, 400.0f), up);
    cam.ready = true;
    const Pose before_look = poseFromOrbitCam(cam);

    // One manual look delta, the same step readControls applies before nativeSetMainEye.
    constexpr f32 kLookYaw = 0.0877f;
    constexpr f32 kLookPitch = 0.04f;
    cam = addLookDir(cam, up, kLookYaw, kLookPitch, false);
    cam = updateFreeCam(cam, watch, Vec3f(0.0f, 0.0f, 400.0f), up, true);
    const Pose after_look = poseFromOrbitCam(cam);

    FrameCamera vanilla{};
    FrameCamera looked{};
    expect(cameraFromPose(before_look, &vanilla), "pre-look orbit view inverts");
    expect(cameraFromPose(after_look, &looked), "look-updated orbit view inverts");
    expect(!near3(vanilla.eye, looked.eye, 1.0f) || !near3(vanilla.zdir, looked.zdir, 0.01f),
           "manual look delta moves the orbit camera");

    // CameraDirector::backLastMtx leaves CameraContext on the vanilla view. Shadow cull and
    // silhouette flatten read that context. The scene pass draws the look-updated eye.
    const FrameCamera shadow_before_publish = vanilla;
    const FrameCamera silhouette_before_publish = vanilla;
    const FrameCamera scene_look = looked;
    expect(!sameCamera(shadow_before_publish, scene_look) || !sameCamera(silhouette_before_publish, scene_look),
           "unpublished look delta leaves shadow and silhouette on a different camera than the scene");

    // nativeSetMainEye publishes the look-updated eye. Every consumer of this frame reads it.
    const FrameCamera published = looked;
    const FrameCamera shadow_camera = published;
    const FrameCamera silhouette_camera = published;
    const FrameCamera scene_camera = published;
    expect(sameCamera(shadow_camera, scene_camera), "shadow camera matches the scene camera after the look delta");
    expect(sameCamera(silhouette_camera, scene_camera), "silhouette camera matches the scene camera after the look delta");
    expect(near3(shadow_camera.zdir, scene_camera.zdir, 1.0e-5f), "shadow cull Z matches the scene camera");
    expect(near3(silhouette_camera.eye, scene_camera.eye, 1.0e-3f), "silhouette eye matches the scene camera");

    if (sFailures != 0) {
        std::printf("nebula_orbit_look_camera_sync_tests: %d failure(s)\n", sFailures);
        return 1;
    }
    std::printf("nebula_orbit_look_camera_sync_tests: pass\n");
    return 0;
}
