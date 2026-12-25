// SPDX-License-Identifier: GPL-3.0-only
// Stubs for preview_input_recorder_menu_tests (menu fill/key call into preview_input_rec).
#include "galaxy/preview_input_rec_run.h"

#include <atomic>
#include <string>

namespace galaxy::preview_input_rec {

namespace {
std::atomic<bool> g_stub_running{false};
std::atomic<bool> g_stub_gameplay{false};
std::atomic<int> g_stub_status{-1};
std::atomic<unsigned> g_begin_calls{0u};
std::atomic<unsigned> g_stop_calls{0u};
std::atomic<unsigned> g_abort_calls{0u};
}  // namespace

bool live_status(std::string& line) noexcept {
    if (!g_stub_running.load()) {
        return false;
    }
    line = "stub status";
    return true;
}

int overlay_status_number() noexcept { return g_stub_running.load() ? g_stub_status.load() : -1; }

bool overlay_offers_save() noexcept { return g_stub_running.load() && g_stub_status.load() == 1; }

bool overlay_can_begin_record() noexcept { return g_stub_running.load() && g_stub_status.load() == 0; }

bool gameplay_input_active() noexcept { return g_stub_gameplay.load(); }

void request_stop() noexcept { g_stop_calls.fetch_add(1u); }

void abort_run() noexcept { g_abort_calls.fetch_add(1u); }

void request_begin_record() noexcept { g_begin_calls.fetch_add(1u); }

namespace menu_test_stub {
void set_running(const bool on) noexcept {
    g_stub_running.store(on);
    g_running.store(on, std::memory_order_relaxed);
    g_stub_gameplay.store(on);
}
void set_gameplay_input(const bool on) noexcept { g_stub_gameplay.store(on); }
void set_status(const int status) noexcept { g_stub_status.store(status); }
void reset_calls() noexcept {
    g_begin_calls.store(0u);
    g_stop_calls.store(0u);
    g_abort_calls.store(0u);
}
unsigned begin_calls() noexcept { return g_begin_calls.load(); }
unsigned stop_calls() noexcept { return g_stop_calls.load(); }
unsigned abort_calls() noexcept { return g_abort_calls.load(); }
}  // namespace menu_test_stub

}  // namespace galaxy::preview_input_rec