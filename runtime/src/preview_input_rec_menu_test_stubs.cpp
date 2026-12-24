// SPDX-License-Identifier: GPL-3.0-only
// Stubs for preview_input_recorder_menu_tests (menu fill/key call into preview_input_rec).
#include "galaxy/preview_input_rec_run.h"

#include <string>

namespace galaxy::preview_input_rec {

bool live_status(std::string&) noexcept { return false; }
bool overlay_offers_save() noexcept { return false; }
bool overlay_can_begin_record() noexcept { return false; }
void request_stop() noexcept {}
void abort_run() noexcept {}
void request_begin_record() noexcept {}

}  // namespace galaxy::preview_input_rec