// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/nebula_cutscene_upscale.h"

#include "galaxy/asset_store.h"
#include "galaxy/nebula_cutscene_upscale_gpu.h"
#include "galaxy/nebula_cutscene_upscale_policy.h"
#include "galaxy/platform_paths.h"
#include "galaxy/movie_video.h"
#include "galaxy/path_text.h"
#include "galaxy/render/movie_playback.h"
#include "galaxy/render/movie_upscale.h"

#include <nebula_movie.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cctype>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#define STBI_WRITE_NO_STDIO
#include "../../third_party/stb/stb_image_write.h"

namespace galaxy::cutscene_upscale {
namespace {

constexpr std::uint32_t kScale = 2u;

std::uint32_t align32(std::uint32_t n) noexcept { return (n + 31u) & ~31u; }

struct NmovWriter {
    std::vector<std::uint8_t> out;
    std::uint32_t frames = 0;
    std::uint32_t written = 0;
    std::uint32_t largest = 0;

    explicit NmovWriter(std::uint32_t frame_count) : frames(frame_count) {
        out.resize(align32(NEBULA_MOVIE_HEADER + frame_count * sizeof(NebulaMovieFrame)), 0);
    }

    bool append_frame(const std::uint8_t* video, std::size_t video_len, const std::uint8_t* audio, std::size_t audio_len,
                      std::uint32_t tracks) {
        if (written >= frames) return false;
        const std::uint32_t start = static_cast<std::uint32_t>(out.size());
        const std::uint32_t records = static_cast<std::uint32_t>(audio_len * tracks);
        const std::uint32_t size = align32(static_cast<std::uint32_t>(video_len + records));
        const std::uint32_t entry = NEBULA_MOVIE_HEADER + written * sizeof(NebulaMovieFrame);
        auto put = [&](std::uint32_t offset, std::uint32_t value) {
            std::memcpy(out.data() + entry + offset, &value, sizeof(value));
        };
        put(0, start);
        put(4, size);
        put(8, static_cast<std::uint32_t>(video_len));
        put(12, static_cast<std::uint32_t>(audio_len));
        out.resize(start + size, 0);
        std::memcpy(out.data() + start, video, video_len);
        if (audio != nullptr && audio_len != 0u) {
            std::memcpy(out.data() + start + video_len, audio, audio_len * tracks);
        }
        ++written;
        largest = std::max(largest, size);
        return true;
    }

    std::vector<std::uint8_t> finish(float frame_rate, std::uint32_t width, std::uint32_t height, std::uint32_t tracks,
                                     std::uint32_t audio_rate) {
        const float aspect = width != 0u ? (16.0f / 9.0f) * (456.0f / static_cast<float>(height)) : 0.0f;
        const std::uint32_t words[] = {
            *reinterpret_cast<const std::uint32_t*>("NMOV"), frames, std::bit_cast<std::uint32_t>(frame_rate), largest,
            NEBULA_MOVIE_HEADER, width, height, tracks, std::bit_cast<std::uint32_t>(aspect), 0u, 0u, 0u, audio_rate};
        for (std::size_t i = 0; i < sizeof(words) / sizeof(words[0]); ++i) {
            std::memcpy(out.data() + i * 4u, &words[i], 4u);
        }
        return std::move(out);
    }
};

struct JpegBuffer {
    std::vector<std::uint8_t> bytes;
};

void write_jpeg_cb(void* context, void* data, int size) {
    auto* buffer = static_cast<JpegBuffer*>(context);
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    buffer->bytes.insert(buffer->bytes.end(), bytes, bytes + size);
}

bool encode_jpeg_rgb(const std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height, std::vector<std::uint8_t>& out) {
    JpegBuffer buffer;
    if (stbi_write_jpg_to_func(write_jpeg_cb, &buffer, static_cast<int>(width), static_cast<int>(height), 3, rgb.data(), 92) == 0) {
        return false;
    }
    out = std::move(buffer.bytes);
    return true;
}

void fill_rgb_cpu(const render::MovieUpscaleConstants& constants, const render::MovieLanczosTables& tables,
                  const std::vector<float>& y_plane, const std::vector<float>& cb_plane, const std::vector<float>& cr_plane,
                  std::uint32_t out_w, std::uint32_t out_h, std::vector<std::uint8_t>& rgb, const bool anti) {
    rgb.resize(static_cast<std::size_t>(out_w) * out_h * 3u);
    for (std::uint32_t row = 0; row < out_h; ++row) {
        for (std::uint32_t col = 0; col < out_w; ++col) {
            const float yv = render::sample_plane_lanczos3_axis(y_plane.data(), constants.luma_size[0], constants.luma_size[1],
                                                                tables.y_horizontal, tables.y_vertical, col, row, anti);
            const float cb = render::sample_plane_lanczos3_axis(cb_plane.data(), constants.chroma_size[0], constants.chroma_size[1],
                                                                tables.chroma_horizontal, tables.chroma_vertical, col, row, anti);
            const float cr = render::sample_plane_lanczos3_axis(cr_plane.data(), constants.chroma_size[0], constants.chroma_size[1],
                                                                tables.chroma_horizontal, tables.chroma_vertical, col, row, anti);
            const auto pixel = render::movie_reference_color(constants, yv, cb, cr, col, row);
            const std::size_t at = (static_cast<std::size_t>(row) * out_w + col) * 3u;
            rgb[at] = static_cast<std::uint8_t>(std::clamp(pixel[0] * 255.0f, 0.0f, 255.0f));
            rgb[at + 1] = static_cast<std::uint8_t>(std::clamp(pixel[1] * 255.0f, 0.0f, 255.0f));
            rgb[at + 2] = static_cast<std::uint8_t>(std::clamp(pixel[2] * 255.0f, 0.0f, 255.0f));
        }
    }
}

struct FrameJob {
    std::vector<std::uint8_t> jpeg;
    const std::uint8_t* audio = nullptr;
    std::uint32_t audio_len = 0;
    bool ok = false;
    bool ready = false;
};

[[nodiscard]] unsigned worker_threads() noexcept {
    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    return local_upscale_frame_worker_count(hw);
}

bool upscale_movie_nmov(const std::uint8_t* data, std::uint64_t size, std::vector<std::uint8_t>& out, const std::atomic<bool>& cancel,
                        local_gpu::Backend* gpu, const std::function<void()>& on_frame = {}) {
    const render::CookedMovieIndex index = render::index_cooked_movie(data, size);
    if (index.empty() || index.codec != render::CookedMovieCodec::Jpeg || index.hdr10) {
        return false;
    }
    const std::uint32_t out_w = index.width * kScale;
    const std::uint32_t out_h = index.height * kScale;
    NmovWriter writer(index.frames);
    const render::MovieSource source = render::cooked_movie_source(index.width, index.height);
    const std::uint32_t chroma_w = (index.width + 1u) / 2u;
    const std::uint32_t chroma_h = (index.height + 1u) / 2u;
    const render::MovieUpscaleConstants constants =
        render::make_movie_constants(source, out_w, out_h, render::MovieOutput::Sdr8, render::kHdrReferenceWhite, 0u, true);
    const render::MovieLanczosTables tables = render::build_movie_lanczos_tables(constants);
    const bool anti = constants.anti_ringing != 0u;
    const bool use_gpu = gpu != nullptr && gpu->active();

    std::atomic<std::uint32_t> gpu_frames{0u};
    std::atomic<std::uint32_t> cpu_fallback_frames{0u};

    std::vector<FrameJob> results(index.frames);
    std::atomic<std::uint32_t> next_job{0u};
    std::mutex jobs_mutex;
    std::condition_variable progress_cv;
    const unsigned threads = worker_threads();
    std::vector<std::thread> workers;
    workers.reserve(threads);

    const auto worker = [&]() {
        for (;;) {
            if (cancel.load(std::memory_order_relaxed)) {
                return;
            }
            const std::uint32_t f = next_job.fetch_add(1u, std::memory_order_relaxed);
            if (f >= index.frames) {
                return;
            }
            const NebulaMovieFrame entry = index.frame(f);
            const std::uint8_t* video = data + entry.at;
            std::vector<std::uint8_t> y(static_cast<std::size_t>(index.width) * index.height);
            std::vector<std::uint8_t> u(static_cast<std::size_t>(chroma_w) * chroma_h);
            std::vector<std::uint8_t> v(u.size());
            FrameJob job;
            if (movie::decode_video({video, entry.video}, static_cast<std::uint16_t>(index.width),
                                    static_cast<std::uint16_t>(index.height), y, u, v) != 0) {
                {
                    const std::lock_guard<std::mutex> lock(jobs_mutex);
                    results[f].ok = false;
                    results[f].ready = true;
                }
                progress_cv.notify_all();
                continue;
            }
            std::vector<std::uint8_t> rgb;
            if (use_gpu) {
                local_gpu::UpscaleRgbRequest request{};
                request.y_plane = y.data();
                request.u_plane = u.data();
                request.v_plane = v.data();
                request.width = index.width;
                request.height = index.height;
                request.out_width = out_w;
                request.out_height = out_h;
                request.rgb_out = &rgb;
                if (!gpu->upscale_rgb(request)) {
                    cpu_fallback_frames.fetch_add(1u, std::memory_order_relaxed);
                    std::vector<float> y_plane(y.size());
                    std::vector<float> cb_plane(u.size());
                    std::vector<float> cr_plane(v.size());
                    for (std::size_t i = 0; i < y.size(); ++i) y_plane[i] = y[i] / 255.0f;
                    for (std::size_t i = 0; i < u.size(); ++i) {
                        cb_plane[i] = u[i] / 255.0f;
                        cr_plane[i] = v[i] / 255.0f;
                    }
                    fill_rgb_cpu(constants, tables, y_plane, cb_plane, cr_plane, out_w, out_h, rgb, anti);
                } else {
                    gpu_frames.fetch_add(1u, std::memory_order_relaxed);
                }
            } else {
                std::vector<float> y_plane(y.size());
                std::vector<float> cb_plane(u.size());
                std::vector<float> cr_plane(v.size());
                for (std::size_t i = 0; i < y.size(); ++i) y_plane[i] = y[i] / 255.0f;
                for (std::size_t i = 0; i < u.size(); ++i) {
                    cb_plane[i] = u[i] / 255.0f;
                    cr_plane[i] = v[i] / 255.0f;
                }
                fill_rgb_cpu(constants, tables, y_plane, cb_plane, cr_plane, out_w, out_h, rgb, anti);
            }
            if (cancel.load(std::memory_order_relaxed)) {
                return;
            }
            job.ok = encode_jpeg_rgb(rgb, out_w, out_h, job.jpeg);
            job.audio = entry.audio != 0u ? data + entry.at + entry.video : nullptr;
            job.audio_len = entry.audio;
            {
                const std::lock_guard<std::mutex> lock(jobs_mutex);
                results[f].jpeg = std::move(job.jpeg);
                results[f].audio = job.audio;
                results[f].audio_len = job.audio_len;
                results[f].ok = job.ok;
                results[f].ready = true;
            }
            progress_cv.notify_all();
        }
    };

    for (unsigned t = 0; t < threads; ++t) {
        workers.emplace_back(worker);
    }

    std::uint32_t written_frames = 0;
    while (written_frames < index.frames) {
        if (cancel.load(std::memory_order_relaxed)) {
            break;
        }
        {
            std::unique_lock<std::mutex> lock(jobs_mutex);
            progress_cv.wait_for(lock, std::chrono::milliseconds(20), [&] {
                return results[written_frames].ready || cancel.load(std::memory_order_relaxed);
            });
        }
        if (!results[written_frames].ready) {
            if (cancel.load(std::memory_order_relaxed)) {
                break;
            }
            continue;
        }
        if (cancel.load(std::memory_order_relaxed)) {
            break;
        }
        if (!results[written_frames].ok) {
            return false;
        }
        const FrameJob& job = results[written_frames];
        if (!writer.append_frame(job.jpeg.data(), job.jpeg.size(), job.audio, job.audio_len, 1u)) {
            return false;
        }
        ++written_frames;
        if (on_frame) {
            on_frame();
        }
    }
    for (std::thread& thread : workers) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    if (cancel.load(std::memory_order_relaxed) || written_frames != index.frames) {
        return false;
    }
    if (use_gpu && cpu_fallback_frames.load(std::memory_order_relaxed) != 0u) {
        std::fprintf(stderr,
                     "[cutscene_upscale] d3d11 compute used on %u/%u frames; %u fell back to cpu (see HRESULT lines above)\n",
                     gpu_frames.load(std::memory_order_relaxed), index.frames,
                     cpu_fallback_frames.load(std::memory_order_relaxed));
    }
    out = writer.finish(index.frame_rate, out_w, out_h, 1u, 0u);
    return true;
}

bool write_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        return false;
    }
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(file);
}

void remove_path(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::remove(path, error);
}

std::string stem_from_store_path(std::string_view path) {
    const auto name = std::filesystem::path(path).stem().string();
    std::string lower;
    lower.reserve(name.size());
    for (char c : name) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return lower;
}

std::vector<std::uint8_t> read_whole_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return {};
    }
    file.seekg(0, std::ios::end);
    const std::streamsize size = file.tellg();
    if (size <= 0) {
        return {};
    }
    file.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    file.read(reinterpret_cast<char*>(bytes.data()), size);
    if (!file) {
        return {};
    }
    return bytes;
}

bool cached_movie_matches(const std::filesystem::path& path, const render::CookedMovieIndex& source) {
    const std::vector<std::uint8_t> bytes = read_whole_file(path);
    if (bytes.empty()) {
        return false;
    }
    const render::CookedMovieIndex cached = render::index_cooked_movie(bytes.data(), bytes.size());
    if (cached.empty() || cached.codec != render::CookedMovieCodec::Jpeg || cached.hdr10) {
        return false;
    }
    if (cached.frames != source.frames || cached.width != source.width * kScale || cached.height != source.height * kScale) {
        return false;
    }
    return true;
}

void remove_tmp_files_in_cache(const std::filesystem::path& cache_dir) {
    std::error_code error;
    if (!std::filesystem::is_directory(cache_dir, error)) {
        return;
    }
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(cache_dir, error)) {
        if (error) {
            return;
        }
        if (!entry.is_regular_file(error) || error) {
            continue;
        }
        const std::string name = entry.path().filename().string();
        if (name.size() > 4u && name.compare(name.size() - 4u, 4u, ".tmp") == 0) {
            std::filesystem::remove(entry.path(), error);
        }
    }
}

}  // namespace

std::filesystem::path cache_folder(const std::filesystem::path& data_folder) {
    return data_folder.empty() ? std::filesystem::path{} : data_folder / "cutscene_upscale";
}

namespace {
std::filesystem::path s_game_pak;
std::atomic<bool> s_async_cancel{false};
std::atomic<bool> s_async_running{false};

void sharpen_plane(std::uint8_t* plane, std::uint32_t width, std::uint32_t height, std::uint32_t pitch) {
    if (plane == nullptr || width < 3u || height < 3u) return;
    std::vector<std::uint8_t> copy(static_cast<std::size_t>(pitch) * height);
    std::memcpy(copy.data(), plane, copy.size());
    for (std::uint32_t y = 1; y + 1 < height; ++y) {
        for (std::uint32_t x = 1; x + 1 < width; ++x) {
            const std::size_t c = static_cast<std::size_t>(y) * pitch + x;
            const int center = copy[c];
            const int blur =
                (copy[c - pitch - 1] + copy[c - pitch] + copy[c - pitch + 1] + copy[c - 1] + copy[c + 1] + copy[c + pitch - 1] +
                 copy[c + pitch] + copy[c + pitch + 1]) /
                8;
            const int sharp = std::clamp(center + (center - blur), 0, 255);
            plane[c] = static_cast<std::uint8_t>(sharp);
        }
    }
}
}  // namespace

void set_game_pak(const std::filesystem::path& pak_path) noexcept { s_game_pak = pak_path; }

void request_cancel_async_job() noexcept { s_async_cancel.store(true, std::memory_order_release); }

bool async_job_running() noexcept { return s_async_running.load(std::memory_order_acquire); }

void run_local_job_async(const JobCallbacks& callbacks) {
    if (s_async_running.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    s_async_cancel.store(false, std::memory_order_release);
    const std::filesystem::path pak = s_game_pak;
    const std::filesystem::path cache = cache_folder(galaxy::nebula_data_directory());
    std::thread([pak, cache, callbacks] {
        run_local_job(pak, cache, s_async_cancel, callbacks);
        s_async_running.store(false, std::memory_order_release);
    }).detach();
}

std::vector<std::filesystem::path> augment_movie_mod_folders(std::vector<std::filesystem::path> mod_folders) {
    if (mode() != Mode::Local) {
        return mod_folders;
    }
    const std::filesystem::path cache = cache_folder(galaxy::nebula_data_directory());
    if (!cache.empty()) {
        mod_folders.insert(mod_folders.begin(), cache);
    }
    return mod_folders;
}

const render::MovieFrame* prepare_draw_frame(const render::MovieFrame* frame, render::MovieFrame& scratch) noexcept {
    (void)scratch;
    if (frame == nullptr || !shader_upscale_active(mode()) || frame->staging == nullptr || frame->staging->cpu_base == nullptr) {
        return frame;
    }
    std::uint8_t* base = frame->staging->cpu_base;
    sharpen_plane(base + frame->offsets[0], frame->width, frame->height, frame->pitches[0]);
    const std::uint32_t cw = (frame->width + 1u) / 2u;
    const std::uint32_t ch = (frame->height + 1u) / 2u;
    sharpen_plane(base + frame->offsets[1], cw, ch, frame->pitches[1]);
    sharpen_plane(base + frame->offsets[2], cw, ch, frame->pitches[2]);
    return frame;
}

void clear_cache(const std::filesystem::path& cache_dir) {
    std::error_code error;
    std::filesystem::remove_all(cache_dir, error);
}

void remove_in_progress_tmps(const std::filesystem::path& cache_dir) {
    remove_tmp_files_in_cache(cache_dir);
}

void run_local_job(const std::filesystem::path& pak_path, const std::filesystem::path& cache_dir, const std::atomic<bool>& cancel,
                   const JobCallbacks& callbacks) {
    const auto finish = [&](const bool cancelled) {
        if (cancelled) {
            remove_tmp_files_in_cache(cache_dir);
            if (callbacks.cancelled) callbacks.cancelled();
        } else if (callbacks.done) {
            callbacks.done();
        }
    };
    assets::AssetStore store;
    if (!store.open(pak_path)) {
        if (callbacks.error) callbacks.error("game.pak could not be opened");
        return;
    }
    std::error_code error;
    std::filesystem::create_directories(cache_dir, error);
    const auto movie_folder = store.find("MovieData");
    if (!movie_folder || !movie_folder->folder) {
        finish(false);
        return;
    }
    struct MovieWork {
        std::string name;
        std::vector<std::uint8_t> bytes;
        std::uint32_t frames = 0;
        render::CookedMovieIndex source{};
    };
    std::vector<MovieWork> works;
    works.reserve(movie_folder->children);
    std::uint64_t total_frames = 0;
    for (std::uint32_t i = 0; i < movie_folder->children; ++i) {
        const auto child = store.child(movie_folder->index, i);
        if (!child || child->folder) continue;
        const std::string_view name = child->name != nullptr ? child->name : "";
        if (name.empty()) continue;
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(child->length));
        if (!store.read(child->position, bytes.size(), bytes.data())) continue;
        if (bytes.size() < 4 || std::memcmp(bytes.data(), "NMOV", 4) != 0) continue;
        const render::CookedMovieIndex index = render::index_cooked_movie(bytes.data(), bytes.size());
        if (index.empty()) continue;
        total_frames += index.frames;
        MovieWork work{std::string(name), std::move(bytes), index.frames, {}};
        work.source = render::index_cooked_movie(work.bytes.data(), work.bytes.size());
        works.push_back(std::move(work));
    }

    local_gpu::Backend gpu;
    const bool gpu_ok = gpu.open();
    const unsigned threads = worker_threads();
    std::fprintf(stderr,
                 "[cutscene_upscale] backend=%s threads=%u (parallel decode/encode%s) movies=%zu frames=%llu\n",
                 gpu_ok ? "d3d11-compute" : "cpu", threads, gpu_ok ? ", serialized gpu dispatch" : "", works.size(),
                 static_cast<unsigned long long>(total_frames));
    if (gpu_ok) {
        std::fprintf(stderr, "[cutscene_upscale] gpu adapter=\"%s\"\n", gpu.adapter_name().c_str());
    }

    std::uint64_t done_frames = 0;
    bool cancelled = false;
    const auto started = std::chrono::steady_clock::now();
    auto report = [&](const MovieWork& work) {
        if (!callbacks.progress || total_frames == 0u) return;
        callbacks.progress(
            JobProgress{work.name, static_cast<std::uint32_t>(done_frames), static_cast<std::uint32_t>(total_frames)});
    };

    for (const MovieWork& work : works) {
        if (cancel.load(std::memory_order_relaxed)) {
            cancelled = true;
            break;
        }
        const std::filesystem::path out = cache_dir / (stem_from_store_path(work.name) + ".nmov");
        if (cached_movie_matches(out, work.source)) {
            done_frames += work.frames;
            std::fprintf(stderr, "[cutscene_upscale] skip %s (%u frames)\n", out.filename().string().c_str(), work.frames);
            report(work);
            continue;
        }
        report(work);
        const std::filesystem::path tmp = out.string() + ".tmp";
        remove_path(tmp);
        std::vector<std::uint8_t> upscaled;
        const auto on_frame = [&]() {
            ++done_frames;
            report(work);
        };
        if (!upscale_movie_nmov(work.bytes.data(), work.bytes.size(), upscaled, cancel, gpu_ok ? &gpu : nullptr, on_frame)) {
            if (cancel.load(std::memory_order_relaxed)) {
                cancelled = true;
                remove_path(tmp);
                break;
            }
            if (callbacks.error) callbacks.error(work.name);
            remove_path(tmp);
            continue;
        }
        if (cancel.load(std::memory_order_relaxed)) {
            remove_path(tmp);
            cancelled = true;
            break;
        }
        if (!write_file(tmp, upscaled)) {
            if (callbacks.error) callbacks.error(work.name);
            remove_path(tmp);
            continue;
        }
        if (cancel.load(std::memory_order_relaxed)) {
            remove_path(tmp);
            cancelled = true;
            break;
        }
        std::error_code rename_error;
        std::filesystem::rename(tmp, out, rename_error);
        if (rename_error) {
            remove_path(tmp);
            if (callbacks.error) callbacks.error(work.name);
            continue;
        }
        const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        std::fprintf(stderr, "[cutscene_upscale] done %s (%u frames, %.1fs elapsed)\n", out.filename().string().c_str(),
                     work.frames, elapsed);
    }
    gpu.close();
    finish(cancelled);
}

namespace test {

std::vector<std::uint8_t> cooked_jpeg_nmov(const std::uint32_t frames) {
    std::vector<std::uint8_t> jpeg;
    jpeg.push_back(0xFF);
    jpeg.push_back(0xD8);
    const auto segment = [&jpeg](const std::uint8_t marker, const std::vector<std::uint8_t>& bytes) {
        const std::uint16_t length = static_cast<std::uint16_t>(bytes.size() + 2u);
        jpeg.insert(jpeg.end(), {0xFF, marker, static_cast<std::uint8_t>(length >> 8), static_cast<std::uint8_t>(length)});
        jpeg.insert(jpeg.end(), bytes.begin(), bytes.end());
    };
    std::vector<std::uint8_t> quant(65, 1);
    quant[0] = 0;
    segment(0xDB, quant);
    segment(0xC0, {8, 0, 16, 0, 16, 3, 1, 0x22, 0, 2, 0x11, 0, 3, 0x11, 0});
    for (const auto descriptor : {0, 0x10}) {
        std::vector<std::uint8_t> huffman(18, 0);
        huffman[0] = static_cast<std::uint8_t>(descriptor);
        huffman[1] = 1;
        segment(0xC4, huffman);
    }
    segment(0xDA, {3, 1, 0, 2, 0, 3, 0, 0, 63, 0});
    jpeg.insert(jpeg.end(), {0, 0});
    const auto padded = static_cast<std::uint32_t>((jpeg.size() + 31) / 32 * 32);
    const std::uint32_t first = (0x40u + frames * 16u + 31u) / 32u * 32u;
    std::vector<std::uint8_t> out(first, 0);
    const auto put = [&out](const std::size_t at, const std::uint32_t value) { std::memcpy(out.data() + at, &value, 4); };
    std::memcpy(out.data(), "NMOV", 4);
    put(4, frames);
    const float rate = 30.0f;
    std::memcpy(out.data() + 8, &rate, 4);
    put(12, padded);
    put(16, 0x40u);
    put(20, 16);
    put(24, 16);
    for (std::uint32_t f = 0; f < frames; ++f) {
        const std::size_t at = out.size();
        out.resize(at + padded, 0);
        put(0x40u + f * 16u, static_cast<std::uint32_t>(at));
        put(0x40u + f * 16u + 4u, padded);
        put(0x40u + f * 16u + 8u, static_cast<std::uint32_t>(jpeg.size()));
        std::memcpy(out.data() + at, jpeg.data(), jpeg.size());
    }
    return out;
}

bool upscale_cooked_nmov(const std::uint8_t* data, const std::uint64_t size, std::vector<std::uint8_t>& out,
                         const std::atomic<bool>& cancel) {
    return upscale_movie_nmov(data, size, out, cancel, nullptr, {});
}

bool cached_upscale_matches_source(const std::filesystem::path& path, const std::uint32_t src_width,
                                   const std::uint32_t src_height, const std::uint32_t src_frames) {
    render::CookedMovieIndex source{};
    source.width = src_width;
    source.height = src_height;
    source.frames = src_frames;
    return cached_movie_matches(path, source);
}

}  // namespace test

}  // namespace galaxy::cutscene_upscale