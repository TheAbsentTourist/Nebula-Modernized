// SPDX-License-Identifier: GPL-3.0-only

cbuffer Constants : register(b0) {
    uint4 luma_size;
    uint4 chroma_size;
    uint4 output_size;
    float2 chroma_siting;
    uint anti_ringing;
    uint3 pad0;
};

Texture2D<float> y_plane : register(t0);
Texture2D<float> cb_plane : register(t1);
Texture2D<float> cr_plane : register(t2);
RWTexture2D<float4> ycbcr_out : register(u0);

static const float kPi = 3.14159265358979323846;

float lanczos3(float x) {
    float a = abs(x);
    if (a < 1e-7) return 1.0;
    if (a >= 3.0) return 0.0;
    float px = kPi * a;
    return 3.0 * sin(px) * sin(px / 3.0) / (px * px);
}

void lanczos3_weights6(float f, out float w0[6]) {
    float sum = 0.0;
    [unroll] for (int k = 0; k < 6; ++k) {
        w0[k] = lanczos3((float)k - 2.0 - f);
        sum += w0[k];
    }
    [unroll] for (int n = 0; n < 6; ++n) {
        w0[n] /= sum;
    }
}

float source_position(uint out_coord, uint source_size, uint output_size, float siting) {
    if (output_size == 0u) return 0.0;
    return ((float)out_coord + 0.5) * (float)source_size / (float)output_size - 0.5 + siting;
}

float sample_lanczos3(Texture2D<float> plane, uint width, uint height, float x, float y) {
    float fx = floor(x);
    float fy = floor(y);
    int ix = (int)fx;
    int iy = (int)fy;
    float wx[6];
    float wy[6];
    lanczos3_weights6(x - fx, wx);
    lanczos3_weights6(y - fy, wy);
    float sum = 0.0;
    [unroll] for (int j = 0; j < 6; ++j) {
        float row = 0.0;
        int cy = clamp(iy - 2 + j, 0, (int)height - 1);
        [unroll] for (int i = 0; i < 6; ++i) {
            int cx = clamp(ix - 2 + i, 0, (int)width - 1);
            float tap = plane.Load(int3(cx, cy, 0));
            row += wx[i] * tap;
        }
        sum += wy[j] * row;
    }
    if (anti_ringing != 0u) {
        int ix0 = clamp(ix, 0, (int)width - 2);
        int iy0 = clamp(iy, 0, (int)height - 2);
        float a = plane.Load(int3(ix0, iy0, 0));
        float b = plane.Load(int3(ix0 + 1, iy0, 0));
        float c = plane.Load(int3(ix0, iy0 + 1, 0));
        float d = plane.Load(int3(ix0 + 1, iy0 + 1, 0));
        sum = clamp(sum, min(min(a, b), min(c, d)), max(max(a, b), max(c, d)));
    }
    return sum;
}

[numthreads(8, 8, 1)]
void UpscaleRgbCS(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= output_size.x || dtid.y >= output_size.y) return;
    float lx = source_position(dtid.x, luma_size.x, output_size.x, 0.0);
    float ly = source_position(dtid.y, luma_size.y, output_size.y, 0.0);
    float cx = source_position(dtid.x, chroma_size.x, output_size.x, chroma_siting.x);
    float cy = source_position(dtid.y, chroma_size.y, output_size.y, chroma_siting.y);
    float yv = sample_lanczos3(y_plane, luma_size.x, luma_size.y, lx, ly);
    float cb = sample_lanczos3(cb_plane, chroma_size.x, chroma_size.y, cx, cy);
    float cr = sample_lanczos3(cr_plane, chroma_size.x, chroma_size.y, cx, cy);
    ycbcr_out[dtid.xy] = float4(yv, cb, cr, 0.0);
}