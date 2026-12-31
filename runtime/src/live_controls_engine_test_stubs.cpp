// SPDX-License-Identifier: GPL-3.0-only
// Stubs for galaxy_live_controls_engine_tests: galaxy_native_host's input code calls into the settings overlay,
// the preview recorder and the host window, which the test does not link. Each stub reports "nothing open, no input".
#include "galaxy/luma_input_service.h"
#include "galaxy/preview_input_rec_run.h"
#include "galaxy/preview_recorder_run.h"
#include "galaxy/render/host_window.h"
#include "galaxy/render_api.h"
#include "galaxy/wiimote_hid.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace galaxy::preview_input_rec {
bool gameplay_input_active() noexcept { return false; }
bool settings_overlay_holds_controls() noexcept { return false; }
void poll_recorder_hotkeys(const std::uint32_t*, std::size_t) noexcept {}
void note_player_input(float, float, std::uint32_t, float, float, bool) noexcept {}
}  // namespace galaxy::preview_input_rec

namespace galaxy::preview_rec {
galaxy::host::controls::NativeInputScriptOverlay controls(std::uint64_t) noexcept { return {}; }
}  // namespace galaxy::preview_rec

namespace galaxy::render::host_window {
std::atomic<std::int32_t> pointer_wheel{0};
}  // namespace galaxy::render::host_window

namespace galaxy::render {
HostClientExtent current_host_client_extent() noexcept { return {}; }
bool native_settings_overlay_visible() noexcept { return false; }
bool native_menu_unified_pointer_active() noexcept { return false; }
void native_settings_pad_list_wheel(float) noexcept {}
bool home_menu_visible() noexcept { return false; }
bool native_settings_pad_key(std::uintptr_t) { return false; }
}  // namespace galaxy::render

namespace galaxy::luma_input {
LookChoice look_choice() noexcept { return {}; }
PointerChoice pointer_choice() noexcept { return {}; }
void set_pointer_sources(std::uint32_t) noexcept {}
bool text_open() noexcept { return false; }
void look_sample(float, float, std::uint32_t, bool) noexcept {}
void script_look(std::uint64_t, float, float) noexcept {}
bool injected_present_pointer(InjectedPresentPointer&) noexcept { return false; }
void native_orbit_set_look(bool, float) noexcept {}
[[nodiscard]] bool native_orbit_input_active() noexcept { return false; }
}  // namespace galaxy::luma_input

namespace galaxy::host {
bool real_wiimote_in_use() noexcept { return false; }
}  // namespace galaxy::host

