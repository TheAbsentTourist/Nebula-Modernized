// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/progress_eta.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "progress_eta_tests: %s\n", what);
        ++failures;
    }
}

galaxy::progress_eta::TimePoint g_now{};

void set_now_seconds(const double seconds) {
    g_now = galaxy::progress_eta::TimePoint{} + std::chrono::duration_cast<galaxy::progress_eta::TimePoint::duration>(
                                                    std::chrono::duration<double>(seconds));
}

galaxy::progress_eta::TimePoint fake_now() noexcept { return g_now; }

}  // namespace

int main() {
    using galaxy::progress_eta::Display;
    using galaxy::progress_eta::Estimator;

    expect(Estimator::format_percent(42, false) == "42%", "percent formatting");
    expect(Estimator::format_percent(100, false) == "99%", "percent cap before done");
    expect(Estimator::format_percent(100, true) == "100%", "percent complete");
    expect(Estimator::format_eta_seconds(3.0, true) == "< 5s left", "short eta bucket");
    expect(Estimator::format_eta_seconds(45.0, true) == "45s left", "seconds eta");
    expect(Estimator::format_eta_seconds(130.0, true) == "2m 10s left", "two minute eta");
    expect(Estimator::format_eta_seconds(720.0, true) == "12m left", "minutes eta");
    expect(Estimator::format_eta_seconds(5100.0, true) == "1h 25m left", "hour eta");

    set_now_seconds(0.0);
    Estimator estimator(fake_now);
    estimator.begin_job(0.0);
    Display settled;
    for (int step = 0; step < 35; ++step) {
        set_now_seconds(static_cast<double>(step + 1));
        settled = estimator.update(static_cast<double>(step + 1) / 40.0, false);
    }
    set_now_seconds(40.0);
    settled = estimator.update(0.99, false);
    expect(!settled.estimating, "steady job leaves warmup");
    expect(settled.percent == 99, "in-progress percent caps at 99");
    expect(settled.combined.find("left") != std::string::npos, "steady job shows eta");

    set_now_seconds(0.0);
    estimator.begin_job(0.316);
    set_now_seconds(0.01);
    Display resume = estimator.update(0.316, false);
    expect(resume.percent == 32, "resume baseline percent rounds");
    for (int i = 0; i < 8; ++i) {
        set_now_seconds(2.0 + static_cast<double>(i) * 0.5);
        resume = estimator.update(0.316 + static_cast<double>(i + 1) * 0.02, false);
    }
    expect(!resume.estimating, "resume warms from post-baseline rate");
    expect(resume.percent < 50, "resume percent not inflated by skip");

    set_now_seconds(0.0);
    estimator.begin_job(0.0);
    set_now_seconds(0.5);
    const Display early = estimator.update(0.01, false);
    expect(early.estimating && early.eta_text == "Estimating...", "warmup estimating");

    set_now_seconds(0.0);
    estimator.begin_job(0.0);
    for (int i = 0; i < 10; ++i) {
        set_now_seconds(static_cast<double>(i + 1));
        (void)estimator.update(static_cast<double>(i + 1) / 10.0, false);
    }
    set_now_seconds(50.0);
    const Display stalled = estimator.update(0.5, false);
    expect(stalled.estimating, "stall falls back to estimating");

    const Display done = estimator.update(1.0, true);
    expect(done.percent == 100 && done.eta_text.empty(), "complete clears eta");

    set_now_seconds(0.0);
    estimator.begin_job(0.2);
    set_now_seconds(0.1);
    (void)estimator.update(0.1, false);
    estimator.begin_job(0.05);
    expect(estimator.update(0.06, false).percent >= 5, "backward progress resets");

    std::fprintf(stderr, "progress_eta_tests: %s\n", failures == 0 ? "ok" : "FAILED");
    return failures == 0 ? 0 : 1;
}