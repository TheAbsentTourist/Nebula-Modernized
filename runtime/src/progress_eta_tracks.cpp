// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/progress_eta_tracks.h"

namespace galaxy::progress_eta_tracks {
namespace {

std::string s_first_boot;
std::string s_modal;
std::string s_pipeline_footer;
std::string s_startup_prepare;
std::string s_benchmark;
std::string s_preview_recording;
std::string s_mod_import_row;

[[nodiscard]] double fraction(std::uint64_t done, std::uint64_t total) noexcept {
    return total != 0u ? static_cast<double>(done) / static_cast<double>(total) : 0.0;
}

void assign(std::string& dst, const progress_eta::Display& display) noexcept { dst = display.combined; }

}  // namespace

Tracks& instance() noexcept {
    static Tracks tracks;
    return tracks;
}

void reset_first_boot() noexcept {
    s_first_boot.clear();
    instance().first_boot.begin_job(0.0);
}

void on_first_boot_progress(const std::uint32_t progress_10000, const bool finished) noexcept {
    assign(s_first_boot, instance().first_boot.update_10000(progress_10000, finished));
}

void reset_vendor_download() noexcept {
    s_modal.clear();
    instance().vendor_download.begin_job(0.0);
}

void on_vendor_download_percent(const unsigned percent, const bool finished) noexcept {
    const double progress = static_cast<double>(std::min(percent, 100u)) / 100.0;
    assign(s_modal, instance().vendor_download.update(progress, finished));
}

void reset_mod_import() noexcept {
    s_mod_import_row.clear();
    instance().mod_import.begin_job(0.0);
}

void on_mod_import_progress(const std::uint64_t done, const std::uint64_t total, const bool finished) noexcept {
    const progress_eta::Display display = instance().mod_import.update(fraction(done, total), finished);
    s_mod_import_row = display.combined;
}

void reset_pipeline_prepare() noexcept {
    s_pipeline_footer.clear();
    instance().pipeline_prepare.begin_job(0.0);
}

void on_pipeline_prepare_share(const unsigned percent_0_to_100, const bool finished) noexcept {
    const double progress = static_cast<double>(std::min(percent_0_to_100, 100u)) / 100.0;
    assign(s_pipeline_footer, instance().pipeline_prepare.update(progress, finished));
}

void reset_startup_prepare() noexcept {
    s_startup_prepare.clear();
    instance().startup_prepare.begin_job(0.0);
}

void on_startup_prepare_share(const std::uint32_t share_10000, const bool finished) noexcept {
    assign(s_startup_prepare, instance().startup_prepare.update_10000(share_10000, finished));
}

void reset_benchmark() noexcept {
    s_benchmark.clear();
    instance().benchmark.begin_job(0.0);
}

void on_benchmark_progress(const std::uint32_t progress_10000, const bool finished) noexcept {
    assign(s_benchmark, instance().benchmark.update_10000(progress_10000, finished));
}

void reset_preview_recording() noexcept {
    s_preview_recording.clear();
    instance().preview_recording.begin_job(0.0);
}

void on_preview_recording_progress(const std::uint32_t progress_10000, const bool finished) noexcept {
    assign(s_preview_recording, instance().preview_recording.update_10000(progress_10000, finished));
}

const std::string& first_boot_readout() noexcept { return s_first_boot; }
const std::string& modal_readout() noexcept { return s_modal; }
const std::string& pipeline_footer_readout() noexcept { return s_pipeline_footer; }
const std::string& startup_prepare_readout() noexcept { return s_startup_prepare; }
const std::string& benchmark_readout() noexcept { return s_benchmark; }
const std::string& preview_recording_readout() noexcept { return s_preview_recording; }
const std::string& mod_import_row_readout() noexcept { return s_mod_import_row; }

}  // namespace galaxy::progress_eta_tracks