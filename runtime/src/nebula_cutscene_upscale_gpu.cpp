// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/nebula_cutscene_upscale_gpu.h"

#include "galaxy/nebula_cutscene_upscale_policy.h"
#include "galaxy/render/movie_upscale.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#if defined(_WIN32)
#include "galaxy/windows_api.h"
#include "galaxy/windows_later.h"

#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#include "cutscene_upscale_cs.h"

using Microsoft::WRL::ComPtr;

namespace galaxy::cutscene_upscale::local_gpu {
namespace {

struct CbData {
    std::uint32_t luma_size[4];
    std::uint32_t chroma_size[4];
    std::uint32_t output_size[4];
    float chroma_siting[2];
    std::uint32_t anti_ringing;
    std::uint32_t pad[3];
};

void log_d3d11_failure(const char* step, const HRESULT hr) noexcept {
    if (FAILED(hr)) {
        std::fprintf(stderr, "[cutscene_upscale] d3d11 %s failed HRESULT=0x%08lX\n", step,
                     static_cast<unsigned long>(hr));
    } else {
        std::fprintf(stderr, "[cutscene_upscale] d3d11 %s failed\n", step);
    }
}

[[nodiscard]] bool adapter_supports_movie_formats(ID3D11Device* device) noexcept {
    UINT r32 = 0u;
    const HRESULT r32_hr = device->CheckFormatSupport(DXGI_FORMAT_R32_FLOAT, &r32);
    if (FAILED(r32_hr)) {
        log_d3d11_failure("CheckFormatSupport(R32_FLOAT)", r32_hr);
        return false;
    }
    constexpr UINT kR32Needs = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_LOAD;
    if ((r32 & kR32Needs) != kR32Needs) {
        std::fprintf(stderr, "[cutscene_upscale] d3d11 R32_FLOAT plane format unsupported flags=0x%X (need 0x%X)\n", r32,
                     kR32Needs);
        return false;
    }
    UINT rgba = 0u;
    const HRESULT rgba_hr = device->CheckFormatSupport(DXGI_FORMAT_R32G32B32A32_FLOAT, &rgba);
    if (FAILED(rgba_hr)) {
        log_d3d11_failure("CheckFormatSupport(R32G32B32A32_FLOAT)", rgba_hr);
        return false;
    }
    constexpr UINT kUavNeeds = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_TYPED_UNORDERED_ACCESS_VIEW;
    if ((rgba & kUavNeeds) != kUavNeeds) {
        std::fprintf(stderr,
                     "[cutscene_upscale] d3d11 R32G32B32A32_FLOAT UAV format unsupported flags=0x%X (need 0x%X)\n", rgba,
                     kUavNeeds);
        return false;
    }
    return true;
}

}  // namespace

struct Backend::WinState {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11Buffer> constants;
    std::mutex dispatch_mutex;
};

bool Backend::open(const bool force_cpu) noexcept {
    close();
    if (force_cpu) {
        return false;
    }
    win_ = new WinState();
    const HMODULE dxgi = ::galaxy::win::load_system_library(L"dxgi.dll");
    using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
    const auto create_factory =
        dxgi != nullptr ? reinterpret_cast<CreateFactory>(GetProcAddress(dxgi, "CreateDXGIFactory1")) : nullptr;
    ComPtr<IDXGIFactory1> factory;
    if (create_factory == nullptr) {
        std::fprintf(stderr, "[cutscene_upscale] d3d11 CreateDXGIFactory1 export missing\n");
        close();
        return false;
    }
    const HRESULT factory_hr = create_factory(IID_PPV_ARGS(&factory));
    if (FAILED(factory_hr)) {
        log_d3d11_failure("CreateDXGIFactory1", factory_hr);
        close();
        return false;
    }
    for (UINT index = 0;; ++index) {
        ComPtr<IDXGIAdapter1> adapter;
        if (factory->EnumAdapters1(index, &adapter) == DXGI_ERROR_NOT_FOUND) {
            break;
        }
        DXGI_ADAPTER_DESC1 description{};
        if (FAILED(adapter->GetDesc1(&description))) {
            continue;
        }
        char name[256]{};
        WideCharToMultiByte(CP_UTF8, 0, description.Description, -1, name, static_cast<int>(sizeof(name) - 1u), nullptr,
                            nullptr);
        if ((description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0u) {
            std::fprintf(stderr, "[cutscene_upscale] d3d11 skip software adapter \"%s\"\n", name);
            continue;
        }
        LocalUpscaleAdapterInfo info{};
        info.dedicated_video_bytes = description.DedicatedVideoMemory;
        info.unified_memory =
            adapter_looks_unified_memory(description.DedicatedVideoMemory, description.SharedSystemMemory);
        if (!local_upscale_prefers_gpu(info)) {
            std::fprintf(stderr,
                         "[cutscene_upscale] d3d11 skip adapter \"%s\" (dedicated-mb=%llu unified=%d)\n", name,
                         static_cast<unsigned long long>(description.DedicatedVideoMemory / (1024ull * 1024ull)),
                         info.unified_memory ? 1 : 0);
            continue;
        }
        HRESULT made = D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0,
                                         D3D11_SDK_VERSION, &win_->device, nullptr, &win_->context);
        if (FAILED(made)) {
            log_d3d11_failure("D3D11CreateDevice", made);
            continue;
        }
        adapter_name_ = name;
        if (!adapter_supports_movie_formats(win_->device.Get())) {
            adapter_name_.clear();
            close();
            win_ = new WinState();
            continue;
        }
        const HRESULT shader_hr =
            win_->device->CreateComputeShader(g_cutscene_upscale_cs, sizeof(g_cutscene_upscale_cs), nullptr, &win_->shader);
        if (FAILED(shader_hr)) {
            log_d3d11_failure("CreateComputeShader(UpscaleRgbCS)", shader_hr);
            adapter_name_.clear();
            close();
            win_ = new WinState();
            continue;
        }
        D3D11_BUFFER_DESC cbd{};
        cbd.ByteWidth = sizeof(CbData);
        cbd.Usage = D3D11_USAGE_DYNAMIC;
        cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        const HRESULT buffer_hr = win_->device->CreateBuffer(&cbd, nullptr, &win_->constants);
        if (FAILED(buffer_hr)) {
            log_d3d11_failure("CreateBuffer(constants)", buffer_hr);
            adapter_name_.clear();
            close();
            win_ = new WinState();
            continue;
        }
        std::fprintf(stderr, "[cutscene_upscale] d3d11 compute ready adapter=\"%s\" dedicated-mb=%llu\n",
                     adapter_name_.c_str(),
                     static_cast<unsigned long long>(description.DedicatedVideoMemory / (1024ull * 1024ull)));
        active_ = true;
        return true;
    }
    std::fprintf(stderr, "[cutscene_upscale] d3d11 compute unavailable, using cpu lanczos\n");
    close();
    return false;
}

void Backend::close() noexcept {
    if (win_ != nullptr) {
        delete win_;
        win_ = nullptr;
    }
    active_ = false;
    adapter_name_.clear();
}

bool Backend::upscale_rgb(const UpscaleRgbRequest& request) noexcept {
    if (!active_ || win_ == nullptr || request.rgb_out == nullptr) {
        return false;
    }
    const std::lock_guard<std::mutex> guard(win_->dispatch_mutex);
    const std::uint32_t chroma_w = (request.width + 1u) / 2u;
    const std::uint32_t chroma_h = (request.height + 1u) / 2u;
    const render::MovieSource source = render::cooked_movie_source(request.width, request.height);
    const render::MovieUpscaleConstants constants = render::make_movie_constants(
        source, request.out_width, request.out_height, render::MovieOutput::Sdr8, render::kHdrReferenceWhite, 0u, true);

    const auto upload = [&](const std::uint8_t* plane, const std::uint32_t w, const std::uint32_t h,
                            const char* step, ID3D11ShaderResourceView** srv) {
        std::vector<float> staging(static_cast<std::size_t>(w) * h);
        for (std::size_t i = 0; i < staging.size(); ++i) {
            staging[i] = plane[i] / 255.0f;
        }
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = w;
        desc.Height = h;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R32_FLOAT;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA initial{};
        initial.pSysMem = staging.data();
        initial.SysMemPitch = w * sizeof(float);
        ComPtr<ID3D11Texture2D> texture;
        const HRESULT tex_hr = win_->device->CreateTexture2D(&desc, &initial, &texture);
        if (FAILED(tex_hr)) {
            log_d3d11_failure(step, tex_hr);
            return false;
        }
        const HRESULT srv_hr = win_->device->CreateShaderResourceView(texture.Get(), nullptr, srv);
        if (FAILED(srv_hr)) {
            log_d3d11_failure(step, srv_hr);
            return false;
        }
        return true;
    };

    ComPtr<ID3D11ShaderResourceView> y_srv;
    ComPtr<ID3D11ShaderResourceView> cb_srv;
    ComPtr<ID3D11ShaderResourceView> cr_srv;
    if (!upload(request.y_plane, request.width, request.height, "CreateTexture2D(y_plane)", &y_srv) ||
        !upload(request.u_plane, chroma_w, chroma_h, "CreateTexture2D(cb_plane)", &cb_srv) ||
        !upload(request.v_plane, chroma_w, chroma_h, "CreateTexture2D(cr_plane)", &cr_srv)) {
        return false;
    }

    D3D11_TEXTURE2D_DESC out_desc{};
    out_desc.Width = request.out_width;
    out_desc.Height = request.out_height;
    out_desc.MipLevels = 1;
    out_desc.ArraySize = 1;
    out_desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    out_desc.SampleDesc.Count = 1;
    out_desc.Usage = D3D11_USAGE_DEFAULT;
    out_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> out_tex;
    const HRESULT out_tex_hr = win_->device->CreateTexture2D(&out_desc, nullptr, &out_tex);
    if (FAILED(out_tex_hr)) {
        log_d3d11_failure("CreateTexture2D(output)", out_tex_hr);
        return false;
    }
    ComPtr<ID3D11UnorderedAccessView> out_uav;
    const HRESULT uav_hr = win_->device->CreateUnorderedAccessView(out_tex.Get(), nullptr, &out_uav);
    if (FAILED(uav_hr)) {
        log_d3d11_failure("CreateUnorderedAccessView(output)", uav_hr);
        return false;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    const HRESULT map_cb_hr = win_->context->Map(win_->constants.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (FAILED(map_cb_hr)) {
        log_d3d11_failure("Map(constants)", map_cb_hr);
        return false;
    }
    auto* cb = static_cast<CbData*>(mapped.pData);
    cb->luma_size[0] = request.width;
    cb->luma_size[1] = request.height;
    cb->chroma_size[0] = chroma_w;
    cb->chroma_size[1] = chroma_h;
    cb->output_size[0] = request.out_width;
    cb->output_size[1] = request.out_height;
    cb->chroma_siting[0] = source.chroma_siting_x;
    cb->chroma_siting[1] = source.chroma_siting_y;
    cb->anti_ringing = 1u;
    win_->context->Unmap(win_->constants.Get(), 0);

    ID3D11ShaderResourceView* srvs[] = {y_srv.Get(), cb_srv.Get(), cr_srv.Get()};
    win_->context->CSSetShader(win_->shader.Get(), nullptr, 0);
    win_->context->CSSetConstantBuffers(0, 1, win_->constants.GetAddressOf());
    win_->context->CSSetShaderResources(0, 3, srvs);
    win_->context->CSSetUnorderedAccessViews(0, 1, out_uav.GetAddressOf(), nullptr);
    const UINT gx = (request.out_width + 7u) / 8u;
    const UINT gy = (request.out_height + 7u) / 8u;
    win_->context->Dispatch(gx, gy, 1);

    ID3D11UnorderedAccessView* null_uav = nullptr;
    win_->context->CSSetUnorderedAccessViews(0, 1, &null_uav, nullptr);
    ID3D11ShaderResourceView* null_srvs[3] = {nullptr, nullptr, nullptr};
    win_->context->CSSetShaderResources(0, 3, null_srvs);

    D3D11_TEXTURE2D_DESC read_desc = out_desc;
    read_desc.Usage = D3D11_USAGE_STAGING;
    read_desc.BindFlags = 0;
    read_desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    const HRESULT staging_hr = win_->device->CreateTexture2D(&read_desc, nullptr, &staging);
    if (FAILED(staging_hr)) {
        log_d3d11_failure("CreateTexture2D(staging)", staging_hr);
        return false;
    }
    win_->context->CopyResource(staging.Get(), out_tex.Get());
    const HRESULT map_out_hr = win_->context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(map_out_hr)) {
        log_d3d11_failure("Map(staging)", map_out_hr);
        return false;
    }
    request.rgb_out->resize(static_cast<std::size_t>(request.out_width) * request.out_height * 3u);
    for (std::uint32_t row = 0; row < request.out_height; ++row) {
        const auto* src = reinterpret_cast<const float*>(static_cast<const std::uint8_t*>(mapped.pData) +
                                                         row * mapped.RowPitch);
        for (std::uint32_t col = 0; col < request.out_width; ++col) {
            const auto pixel =
                render::movie_reference_color(constants, src[col * 4], src[col * 4 + 1], src[col * 4 + 2], col, row);
            const std::size_t at = (static_cast<std::size_t>(row) * request.out_width + col) * 3u;
            (*request.rgb_out)[at] = static_cast<std::uint8_t>(std::clamp(pixel[0] * 255.0f, 0.0f, 255.0f));
            (*request.rgb_out)[at + 1] = static_cast<std::uint8_t>(std::clamp(pixel[1] * 255.0f, 0.0f, 255.0f));
            (*request.rgb_out)[at + 2] = static_cast<std::uint8_t>(std::clamp(pixel[2] * 255.0f, 0.0f, 255.0f));
        }
    }
    win_->context->Unmap(staging.Get(), 0);
    (void)constants;
    return true;
}

}  // namespace galaxy::cutscene_upscale::local_gpu

#else  // !_WIN32

namespace galaxy::cutscene_upscale::local_gpu {

bool Backend::open(const bool) noexcept {
    return false;
}
void Backend::close() noexcept {
    active_ = false;
    adapter_name_.clear();
}
bool Backend::upscale_rgb(const UpscaleRgbRequest&) noexcept {
    return false;
}

}  // namespace galaxy::cutscene_upscale::local_gpu

#endif