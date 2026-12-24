// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/render/video_memory_snapshot.h"

#include <cstdio>

namespace {
bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "video_memory_snapshot_tests: %s\n", what);
    }
    return ok;
}
}  // namespace

int main() {
    bool ok = true;
    galaxy::render::publish_video_memory_snapshot(1'500'000'000u, 20'000'000'000u, true);
    const galaxy::render::VideoMemorySnapshot snap = galaxy::render::cached_video_memory_snapshot();
    ok &= expect(snap.available, "published snapshot is available");
    ok &= expect(snap.usage_bytes == 1'500'000'000u, "usage bytes round-trip");
    ok &= expect(snap.budget_bytes == 20'000'000'000u, "budget bytes round-trip");
    galaxy::render::publish_video_memory_snapshot(0u, 0u, false);
    const galaxy::render::VideoMemorySnapshot gone = galaxy::render::cached_video_memory_snapshot();
    ok &= expect(!gone.available, "cleared snapshot is unavailable");
    std::fprintf(stderr, "%s\n", ok ? "video_memory_snapshot_tests: every case holds" : "video_memory_snapshot_tests: FAILED");
    return ok ? 0 : 1;
}