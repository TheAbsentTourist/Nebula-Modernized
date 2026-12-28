#include "galaxy/nebula_cutscene_upscale.h"
#include "galaxy/nebula_cutscene_upscale_gpu.h"
#include "galaxy/nebula_cutscene_upscale_policy.h"
#include "galaxy/render/movie_playback.h"
#include "galaxy/render/movie_upscale.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <thread>
#include <vector>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "galaxy_nebula_cutscene_upscale_tests: %s\n", what);
    }
    return ok;
}

void write_bytes(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

}  // namespace

int main() {
    bool ok = true;
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("shader") == galaxy::cutscene_upscale::Mode::Shader,
                 "parse shader");
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("local") == galaxy::cutscene_upscale::Mode::Local, "parse local");
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("off") == galaxy::cutscene_upscale::Mode::Off, "parse off");
    ok &= expect(galaxy::cutscene_upscale::shader_upscale_active(galaxy::cutscene_upscale::Mode::Shader),
                 "shader sharpen on");
    ok &= !galaxy::cutscene_upscale::shader_upscale_active(galaxy::cutscene_upscale::Mode::Off);
    ok &= expect(galaxy::cutscene_upscale::mode_key(galaxy::cutscene_upscale::Mode::Local) == std::string_view{"local"},
                 "mode key");

    using galaxy::cutscene_upscale::LocalUpscaleAdapterInfo;
    using galaxy::cutscene_upscale::adapter_looks_unified_memory;
    using galaxy::cutscene_upscale::local_upscale_frame_worker_count;
    using galaxy::cutscene_upscale::local_upscale_prefers_gpu;
    LocalUpscaleAdapterInfo discrete{};
    discrete.dedicated_video_bytes = 8ull * 1024ull * 1024ull * 1024ull;
    discrete.unified_memory = false;
    ok &= expect(local_upscale_prefers_gpu(discrete), "discrete 8GB uses gpu");
    LocalUpscaleAdapterInfo integrated = discrete;
    integrated.unified_memory = true;
    ok &= expect(!local_upscale_prefers_gpu(integrated), "unified memory falls back");
    LocalUpscaleAdapterInfo warp{};
    warp.software = true;
    ok &= expect(!local_upscale_prefers_gpu(warp), "software falls back");
    LocalUpscaleAdapterInfo low{};
    low.dedicated_video_bytes = 512ull * 1024ull * 1024ull;
    ok &= expect(!local_upscale_prefers_gpu(low), "low vram falls back");
    ok &= expect(adapter_looks_unified_memory(128ull * 1024ull * 1024ull, 16ull * 1024ull * 1024ull * 1024ull),
                 "integrated memory heuristic");
    ok &= expect(local_upscale_frame_worker_count(12u) == 11u, "frame workers leave one core headroom");
    ok &= expect(local_upscale_frame_worker_count(2u) == 2u, "dual-core frame workers");
    ok &= expect(local_upscale_frame_worker_count(1u) == 1u, "single-core frame workers");

    using galaxy::cutscene_upscale::local_gpu::CutsceneUpscaleCbData;
    using galaxy::cutscene_upscale::local_gpu::cutscene_upscale_cb_byte_width;
    ok &= expect(cutscene_upscale_cb_byte_width() != 0u, "cb byte width non-zero");
    ok &= expect(cutscene_upscale_cb_byte_width() % 16u == 0u, "cb byte width 16-byte aligned");
    ok &= expect(cutscene_upscale_cb_byte_width() == sizeof(CutsceneUpscaleCbData), "cb byte width matches struct");
    ok &= expect(offsetof(CutsceneUpscaleCbData, chroma_siting) == 48u, "cb chroma_siting offset matches hlsl");
    ok &= expect(offsetof(CutsceneUpscaleCbData, anti_ringing) == 56u, "cb anti_ringing offset matches hlsl");

    const std::vector<std::uint8_t> movie = galaxy::cutscene_upscale::test::cooked_jpeg_nmov(8u);
    std::atomic<bool> cancel{false};
    std::vector<std::uint8_t> upscaled;
    std::thread worker([&] {
        (void)galaxy::cutscene_upscale::test::upscale_cooked_nmov(movie.data(), movie.size(), upscaled, cancel);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    cancel.store(true, std::memory_order_release);
    worker.join();
    ok &= expect(upscaled.empty(), "cancelled upscale writes no output buffer");

    cancel.store(false, std::memory_order_release);
    ok &= expect(galaxy::cutscene_upscale::test::upscale_cooked_nmov(movie.data(), movie.size(), upscaled, cancel),
                 "short movie upscales without cancel");
    ok &= expect(!upscaled.empty(), "upscaled bytes produced");

    const galaxy::render::CookedMovieIndex source = galaxy::render::index_cooked_movie(movie.data(), movie.size());
    const galaxy::render::MovieUpscaleConstants constants = galaxy::render::make_movie_constants(
        galaxy::render::cooked_movie_source(source.width, source.height), source.width * 2u, source.height * 2u,
        galaxy::render::MovieOutput::Sdr8, galaxy::render::kHdrReferenceWhite, 0u, true);
    const galaxy::render::MovieLanczosTables tables = galaxy::render::build_movie_lanczos_tables(constants);
    std::vector<float> y_plane(source.width * source.height, 0.25f);
    std::vector<float> cb_plane(((source.width + 1u) / 2u) * ((source.height + 1u) / 2u), 0.5f);
    std::vector<float> cr_plane(cb_plane.size(), 0.5f);
    y_plane[source.width * source.height / 2u + source.width / 2u] = 1.0f;
    int max_diff = 0;
    for (std::uint32_t row = 0; row < constants.output_size[1]; ++row) {
        for (std::uint32_t col = 0; col < constants.output_size[0]; ++col) {
            const float yv = galaxy::render::sample_plane_lanczos3_axis(y_plane.data(), constants.luma_size[0],
                                                                        constants.luma_size[1], tables.y_horizontal,
                                                                        tables.y_vertical, col, row, true);
            const float cb = galaxy::render::sample_plane_lanczos3_axis(
                cb_plane.data(), constants.chroma_size[0], constants.chroma_size[1], tables.chroma_horizontal,
                tables.chroma_vertical, col, row, true);
            const float cr = galaxy::render::sample_plane_lanczos3_axis(
                cr_plane.data(), constants.chroma_size[0], constants.chroma_size[1], tables.chroma_horizontal,
                tables.chroma_vertical, col, row, true);
            const auto fast =
                galaxy::render::movie_reference_color(constants, yv, cb, cr, col, row);
            const auto ref = galaxy::render::movie_reference_pixel(constants, y_plane.data(), cb_plane.data(), cr_plane.data(),
                                                                   col, row);
            for (std::size_t c = 0; c < 3u; ++c) {
                const int diff = static_cast<int>(std::lround(std::fabs(ref[c] - fast[c]) * 255.0f));
                max_diff = std::max(max_diff, diff);
            }
        }
    }
    ok &= expect(max_diff <= 1, "fast lanczos color within 1 LSB of reference");

    const std::filesystem::path cache = std::filesystem::temp_directory_path() / "nebula_cutscene_upscale_test_cache";
    std::error_code error;
    std::filesystem::remove_all(cache, error);
    std::filesystem::create_directories(cache, error);
    write_bytes(cache / "good.nmov", upscaled);
    write_bytes(cache / "partial.nmov.tmp", {1, 2, 3});
    write_bytes(cache / "bad.nmov", movie);
    ok &= expect(galaxy::cutscene_upscale::test::cached_upscale_matches_source(cache / "good.nmov", source.width,
                                                                               source.height, source.frames),
                 "completed cache recognized");
    ok &= expect(!galaxy::cutscene_upscale::test::cached_upscale_matches_source(cache / "bad.nmov", source.width,
                                                                                  source.height, source.frames),
                 "source-sized cache rejected");
    galaxy::cutscene_upscale::remove_in_progress_tmps(cache);
    ok &= expect(std::filesystem::exists(cache / "good.nmov"), "cancel cleanup keeps completed nmov");
    ok &= expect(!std::filesystem::exists(cache / "partial.nmov.tmp"), "cancel cleanup removes tmp");
    std::filesystem::remove_all(cache, error);

    std::fprintf(stderr, ok ? "galaxy_nebula_cutscene_upscale_tests: ok\n" : "galaxy_nebula_cutscene_upscale_tests: failed\n");
    return ok ? 0 : 1;
}