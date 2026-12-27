// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// Smooth remaining-time estimates for modal progress bars and loading readouts. Progress is tracked on a 0..1 scale from
// a job baseline so resumed work (skipped percent) does not skew the rate. Injectable steady clock for unit tests.

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>

namespace galaxy::progress_eta {

using SteadyClock = std::chrono::steady_clock;
using TimePoint = SteadyClock::time_point;

struct Display {
    int percent = 0;
    std::string percent_text;
    std::string eta_text;
    std::string combined;
    bool estimating = true;
};

class Estimator {
public:
    using NowFn = TimePoint (*)();

    explicit Estimator(NowFn now = SteadyClock::now) noexcept;

    void set_now(NowFn now) noexcept;

    void begin_job(double baseline_progress_0_to_1 = 0.0) noexcept;

    [[nodiscard]] Display update(double progress_0_to_1, bool finished = false) noexcept;

    [[nodiscard]] Display update_10000(std::uint32_t progress, bool finished = false) noexcept;

    [[nodiscard]] static std::string format_percent(int percent, bool complete) noexcept;
    [[nodiscard]] static std::string format_eta_seconds(double seconds, bool active) noexcept;
    [[nodiscard]] static std::string combine_readout(const std::string& percent, const std::string& eta, bool complete,
                                                     bool estimating) noexcept;

private:
    [[nodiscard]] Display build_display(double progress, bool finished, bool warmed, double raw_eta_seconds) noexcept;
    void note_progress_advance(double progress) noexcept;

    NowFn now_ = SteadyClock::now;
    bool active_ = false;
    bool complete_ = false;
    double baseline_progress_ = 0.0;
    double last_progress_ = 0.0;
    TimePoint job_start_{};
    TimePoint baseline_start_{};
    TimePoint last_advance_{};
    TimePoint last_eta_refresh_{};
    std::uint32_t advance_count_ = 0u;
    double ewma_rate_ = 0.0;
    double displayed_eta_s_ = -1.0;
};

}  // namespace galaxy::progress_eta