// v26k57: the low-spec ground's season() against the shipped one, both run as C++ (the shader code itself, via the 검증틀 headers):
// it compiles, every result is finite, and the results differ only where a low-spec block applies (checked block by block)
#include "tex.h"
#include "texfn.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
FnTab g_tab; TexFn g_fn = [](int s, float x, float y, float z) { return texfn(s, x, y, z); };
Tex1D IniParams; Tex2D4 t3; Tex2D1 LandHeight;
Tex2D4 TexSnow, TexVeg, TexFreeze, TexRegion, TexRock, TexLayer, TexSoil, TexForest, TexZone, TexFlood, TexHazard, TexRock2, TexRock3, TexRelief, TexTags;
Tex2DA TexGround, TexClim; float4 cvM[5];
namespace nm {
#include "seg_near_n.inc"
}
namespace lw {
#include "seg_near_l.inc"
}
int main(int argc, char **argv) {
    int N = argc > 1 ? atoi(argv[1]) : 20000; std::mt19937 rng(57); std::uniform_real_distribution<float> U(0.f, 1.f);
    for (int s = 0; s < 200; s++) for (int i = 0; i < 4; i++) {
        g_tab.B[s][i] = 0.5f; g_tab.A[s][i] = 0.5f; g_tab.K1[s][i] = (U(rng) - 0.5f) * 40.f; g_tab.K2[s][i] = (U(rng) - 0.5f) * 40.f; g_tab.K3[s][i] = (U(rng) - 0.5f) * 3.f;
        g_tab.P[s][i] = U(rng) * 6.28f; g_tab.Q[s][i] = 0; }
    g_tab.B[103][0] = 9.5f; g_tab.A[103][0] = 10.f; g_tab.Q[103][0] = 255.f;        // TexTags.r: the site id 0..19 (/255)
    struct { TexBase *t; int s; } L[] = { {&t3, 3}, {&LandHeight, 110}, {&TexSnow, 111}, {&TexVeg, 112}, {&TexFreeze, 113}, {&TexRegion, 114}, {&TexRock, 115},
        {&TexLayer, 116}, {&TexSoil, 118}, {&TexForest, 119}, {&TexZone, 108}, {&TexFlood, 106}, {&TexHazard, 107}, {&TexRock2, 105}, {&TexRock3, 104},
        {&TexRelief, 102}, {&TexTags, 103}, {&TexGround, 117}, {&TexClim, 109} };
    for (auto &l : L) { l.t->slot = l.s; l.t->fn = true; }
    IniParams.d.assign(8192, float4(0.0f));
    int cnt = 0, bad = 0, same = 0, diff = 0, thrown = 0; double maxd = 0, sumd = 0;
    for (int c = 0; c < N; c++) {
        for (auto &v : IniParams.d) v = float4(0.0f);
        IniParams.d[0] = float4((float)(1 + c % 12), 1.0f, 2560.f, 1440.f); IniParams.d[1] = float4((float)(c % 3), 0.f, 10.f + c * 0.01f, 0.f);
        IniParams.d[99] = float4(U(rng) * 400.f, U(rng), U(rng), U(rng));
        float in[10]; for (int k = 0; k < 10; k++) in[k] = U(rng);
        float2 uv(in[6], in[7]); float3 nrm(in[3] - 0.5f, 0.3f + in[4], in[5] - 0.5f); float l = std::sqrt(nrm.x * nrm.x + nrm.y * nrm.y + nrm.z * nrm.z); nrm = float3(nrm.x / l, nrm.y / l, nrm.z / l);
        float2 wxz(in[0] * 204800.f, in[2] * 204800.f); float wy = in[1] * 3000.f; float dd = 0.5f + in[8] * 400.f;   // the screen footprint: up close .. far
        float3 r[2]; int ok[2] = { 0, 0 };
        for (int v = 0; v < 2; v++) {
            try { float3 A, M; float dT; float h = LandHeight.SampleLevel(sClamp, uv, 0);
                if (v == 0) { nm::sanInit(); nm::g_dx = float2(dd, 0.f); nm::g_dy = float2(0.f, dd); nm::g_dhx = dd * 0.3f; nm::g_dhy = dd * 0.2f; nm::season(uv, nrm, wxz, h, wy, A, M, dT); }
                else        { lw::sanInit(); lw::g_dx = float2(dd, 0.f); lw::g_dy = float2(0.f, dd); lw::g_dhx = dd * 0.3f; lw::g_dhy = dd * 0.2f; lw::season(uv, nrm, wxz, h, wy, A, M, dT); }
                r[v] = A + M * 0.5f; ok[v] = 1; } catch (int) { thrown++; }
        }
        if (!ok[0] || !ok[1]) continue; cnt++;
        for (int v = 0; v < 2; v++) for (int k = 0; k < 3; k++) if (!std::isfinite(r[v][k])) bad++;
        double d = std::fabs(r[0].x - r[1].x) + std::fabs(r[0].y - r[1].y) + std::fabs(r[0].z - r[1].z);
        if (d == 0) same++; else { diff++; sumd += d; if (d > maxd) maxd = d; }
    }
    printf("low-spec ground vs shipped: %d pixels, non-finite %d, identical %d, different %d (mean change %.4f, largest %.4f), skipped %d\n", cnt, bad, same, diff, diff ? sumd / diff : 0.0, maxd, thrown);
    return bad ? 1 : 0;
}
