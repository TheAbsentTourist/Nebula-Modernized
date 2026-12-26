// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/progress_eta.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace galaxy::progress_eta {
namespace {

constexpr double kTauSeconds = 10.0;
constexpr double kWarmupSeconds = 1.5;
constexpr double kWarmupProgress = 0.005;
constexpr double kStallSeconds = 30.0;
constexpr double kRefreshSeconds = 1.0;
constexpr double kEtaSmoothing = 0.35;

[[nodiscard]] double duration_seconds(const TimePoint from, const TimePoint to) noexcept {
    return std::chrono::duration<double>(to - from).count();
}

[[nodiscard]] int clamp_percent(double progress, bool complete) noexcept {
    if (complete || progress >= 1.0) {
        return 100;
    }
  const int raw = static_cast<int>(std::lround(progress * 100.0));
    return std::clamp(raw, 0, 99);
}

}  // namespace

Estimator::Estimator(NowFn now) noexcept : now_(now != nullptr ? now : SteadyClock::now) {}

void Estimator::set_now(NowFn now) noexcept { now_ = now != nullptr ? now : SteadyClock::now; }

void Estimator::begin_job(const double baseline_progress_0_to_1) noexcept {
    const TimePoint now = now_();
    active_ = true;
    complete_ = false;
    baseline_progress_ = std::clamp(baseline_progress_0_to_1, 0.0, 1.0);
    last_progress_ = baseline_progress_;
    job_start_ = now;
    baseline_start_ = now;
    last_advance_ = now;
    last_eta_refresh_ = now;
    advance_count_ = 0u;
    ewma_rate_ = 0.0;
    displayed_eta_s_ = -1.0;
}

void Estimator::note_progress_advance(const double progress) noexcept {
    const TimePoint now = now_();
    const double dt = duration_seconds(last_advance_, now);
    if (progress > last_progress_ + 1e-12 && dt > 0.0) {
        const double instant = (progress - last_progress_) / dt;
        if (ewma_rate_ <= 0.0) {
            ewma_rate_ = instant;
        } else {
            const double weight = std::exp(-dt / kTauSeconds);
            ewma_rate_ = weight * ewma_rate_ + (1.0 - weight) * instant;
        }
        last_progress_ = progress;
        last_advance_ = now;
        ++advance_count_;
    }
}

Display Estimator::build_display(const double progress, const bool finished, const bool warmed,
                                 const double raw_eta_seconds) noexcept {
    Display out;
    const bool complete = finished || progress >= 1.0;
    out.percent = clamp_percent(progress, complete);
    out.percent_text = format_percent(out.percent, complete);
    const TimePoint now = now_();
    if (complete) {
        out.estimating = false;
        out.eta_text.clear();
    } else if (!warmed) {
        out.estimating = true;
        out.eta_text = "Estimating...";
    } else {
        out.estimating = false;
        if (displayed_eta_s_ < 0.0) {
            displayed_eta_s_ = raw_eta_seconds;
            last_eta_refresh_ = now;
        } else if (duration_seconds(last_eta_refresh_, now) >= kRefreshSeconds) {
            displayed_eta_s_ += (raw_eta_seconds - displayed_eta_s_) * kEtaSmoothing;
            last_eta_refresh_ = now;
        }
        out.eta_text = format_eta_seconds(displayed_eta_s_, true);
    }
    out.combined = combine_readout(out.percent_text, out.eta_text, complete, out.estimating);
    return out;
}

Display Estimator::update(const double progress_0_to_1, const bool finished) noexcept {
    double progress = std::clamp(progress_0_to_1, 0.0, 1.0);
    if (!active_) {
        begin_job(0.0);
    }
    if (progress + 1e-9 < last_progress_) {
        begin_job(progress);
    }
    if (finished) {
        complete_ = true;
    }
    if (progress > last_progress_ + 1e-12) {
        note_progress_advance(progress);
    }
    const TimePoint now = now_();
    const double elapsed = duration_seconds(job_start_, now);
    const double since_advance = duration_seconds(last_advance_, now);
    const double post = progress - baseline_progress_;
    const bool stalled = since_advance >= kStallSeconds;
    const bool warmed = !stalled && elapsed >= kWarmupSeconds && post >= kWarmupProgress && advance_count_ >= 2u;
    double rate = 0.0;
    if (warmed) {
        const double post_elapsed = std::max(duration_seconds(baseline_start_, now), 1e-3);
        const double cumulative = post / post_elapsed;
        const double blend = 1.0 - std::exp(-post_elapsed / 5.0);
        rate = blend * ewma_rate_ + (1.0 - blend) * cumulative;
        if (rate <= 1e-12) {
            return build_display(progress, finished, false, 0.0);
        }
    }
    const double remaining = std::max(0.0, 1.0 - progress);
    const double raw_eta = warmed ? remaining / rate : 0.0;
    return build_display(progress, finished, warmed, raw_eta);
}

Display Estimator::update_10000(const std::uint32_t progress, const bool finished) noexcept {
    const double scaled = static_cast<double>(std::min(progress, 10000u)) / 10000.0;
    return update(scaled, finished);
}

std::string Estimator::format_percent(const int percent, const bool complete) noexcept {
    char buf[8];
    const int shown = complete ? 100 : std::clamp(percent, 0, 99);
    std::snprintf(buf, sizeof(buf), "%d%%", shown);
    return buf;
}

std::string Estimator::format_eta_seconds(double seconds, const bool active) noexcept {
    if (!active) {
        return {};
    }
    if (seconds < 5.0) {
        return "< 5s left";
    }
    if (seconds < 60.0) {
        const int s = std::max(1, static_cast<int>(std::lround(seconds)));
        if (s < 5) {
            return "< 5s left";
        }
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%ds left", s);
        return buf;
    }
    if (seconds < 300.0) {
        int total = static_cast<int>(std::lround(seconds));
        int minutes = total / 60;
        int secs = total % 60;
        if (minutes >= 2) {
            secs = ((secs + 2) / 5) * 5;
            if (secs >= 60) {
                ++minutes;
                secs = 0;
            }
        }
        if (secs > 0) {
            char buf[24];
            std::snprintf(buf, sizeof(buf), "%dm %ds left", minutes, secs);
            return buf;
        }
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%dm left", minutes);
        return buf;
    }
    if (seconds < 3600.0) {
        const int minutes = static_cast<int>(std::lround(seconds / 60.0));
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%dm left", minutes);
        return buf;
    }
    const int hours = static_cast<int>(seconds / 3600.0);
    const int minutes = static_cast<int>(std::lround((seconds - static_cast<double>(hours) * 3600.0) / 60.0));
    if (minutes <= 0) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%dh left", hours);
        return buf;
    }
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%dh %dm left", hours, minutes);
    return buf;
}

std::string Estimator::combine_readout(const std::string& percent, const std::string& eta, const bool complete,
                                       const bool estimating) noexcept {
    if (complete) {
        return percent;
    }
    if (estimating || eta.empty()) {
        if (eta.empty()) {
            return percent;
        }
        return percent + " \u00b7 " + eta;
    }
    return percent + " \u00b7 " + eta;
}

}  // namespace galaxy::progress_eta