// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// One ProgressEta estimator per long-running host job that exposes a modal bar or loading readout. Updated from the render
// thread; strings are copied into stable buffers for the game API.

#include "galaxy/progress_eta.h"

#include <cstdint>
#include <string>

namespace galaxy::progress_eta_tracks {

struct Tracks {
    progress_eta::Estimator first_boot;
    progress_eta::Estimator vendor_download;
    progress_eta::Estimator mod_import;
    progress_eta::Estimator pipeline_prepare;
    progress_eta::Estimator startup_prepare;
    progress_eta::Estimator benchmark;
    progress_eta::Estimator preview_recording;
};

[[nodiscard]] Tracks& instance() noexcept;

void reset_first_boot() noexcept;
void on_first_boot_progress(std::uint32_t progress_10000, bool finished) noexcept;

void reset_vendor_download() noexcept;
void on_vendor_download_percent(unsigned percent, bool finished) noexcept;

void reset_mod_import() noexcept;
void on_mod_import_progress(std::uint64_t done, std::uint64_t total, bool finished) noexcept;

void reset_pipeline_prepare() noexcept;
void on_pipeline_prepare_share(unsigned percent_0_to_100, bool finished) noexcept;

void reset_startup_prepare() noexcept;
void on_startup_prepare_share(std::uint32_t share_10000, bool finished) noexcept;

void reset_benchmark() noexcept;
void on_benchmark_progress(std::uint32_t progress_10000, bool finished) noexcept;

void reset_preview_recording() noexcept;
void on_preview_recording_progress(std::uint32_t progress_10000, bool finished) noexcept;

[[nodiscard]] const std::string& first_boot_readout() noexcept;
[[nodiscard]] const std::string& modal_readout() noexcept;
[[nodiscard]] const std::string& pipeline_footer_readout() noexcept;
[[nodiscard]] const std::string& startup_prepare_readout() noexcept;
[[nodiscard]] const std::string& benchmark_readout() noexcept;
[[nodiscard]] const std::string& preview_recording_readout() noexcept;
[[nodiscard]] const std::string& mod_import_row_readout() noexcept;

}  // namespace galaxy::progress_eta_tracks