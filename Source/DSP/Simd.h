#pragma once
// Four-lane float for the per-sample recursive filters (compilers cannot vectorise those on their own),
// plus branch-free exp2/log2 that they can. SSE2 on x64, NEON on ARM64, plain C++ anywhere else.
#include "DspCommon.h"
#include <cstring>

#if defined(NOISE80_FORCE_SCALAR)
 // plain C++ path, also exercised by the tests
#elif defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
 #define NOISE80_SSE 1
#elif defined(__aarch64__) || defined(_M_ARM64)
 #include <arm_neon.h>
 #define NOISE80_NEON 1
#endif

namespace noise80::dsp
{
struct F4
{
#if NOISE80_SSE
    __m128 v;
    F4() noexcept : v (_mm_setzero_ps()) {}
    F4 (__m128 x) noexcept : v (x) {}
    F4 (float x) noexcept : v (_mm_set1_ps (x)) {}
    static F4 load (const float* p) noexcept { return _mm_loadu_ps (p); }
    static F4 pair (float a, float b) noexcept { return _mm_setr_ps (a, b, 0.0f, 0.0f); }
    static F4 pairs (float a, float b) noexcept { return _mm_setr_ps (a, b, a, b); }
    void store (float* p) const noexcept { _mm_storeu_ps (p, v); }
    float sum() const noexcept
    {
        const __m128 t = _mm_add_ps (v, _mm_movehl_ps (v, v));
        return _mm_cvtss_f32 (_mm_add_ss (t, _mm_shuffle_ps (t, t, 1)));
    }
    friend F4 operator+ (F4 a, F4 b) noexcept { return _mm_add_ps (a.v, b.v); }
    friend F4 operator- (F4 a, F4 b) noexcept { return _mm_sub_ps (a.v, b.v); }
    friend F4 operator* (F4 a, F4 b) noexcept { return _mm_mul_ps (a.v, b.v); }
    friend F4 operator/ (F4 a, F4 b) noexcept { return _mm_div_ps (a.v, b.v); }
    static F4 clamp (F4 x, float lo, float hi) noexcept { return _mm_min_ps (_mm_max_ps (x.v, _mm_set1_ps (lo)), _mm_set1_ps (hi)); }
#elif NOISE80_NEON
    float32x4_t v;
    F4() noexcept : v (vdupq_n_f32 (0.0f)) {}
    F4 (float32x4_t x) noexcept : v (x) {}
    F4 (float x) noexcept : v (vdupq_n_f32 (x)) {}
    static F4 load (const float* p) noexcept { return vld1q_f32 (p); }
    static F4 pair (float a, float b) noexcept { const float t[4] { a, b, 0, 0 }; return vld1q_f32 (t); }
    static F4 pairs (float a, float b) noexcept { const float t[4] { a, b, a, b }; return vld1q_f32 (t); }
    void store (float* p) const noexcept { vst1q_f32 (p, v); }
    float sum() const noexcept { return vaddvq_f32 (v); }
    friend F4 operator+ (F4 a, F4 b) noexcept { return vaddq_f32 (a.v, b.v); }
    friend F4 operator- (F4 a, F4 b) noexcept { return vsubq_f32 (a.v, b.v); }
    friend F4 operator* (F4 a, F4 b) noexcept { return vmulq_f32 (a.v, b.v); }
    friend F4 operator/ (F4 a, F4 b) noexcept { return vdivq_f32 (a.v, b.v); }
    static F4 clamp (F4 x, float lo, float hi) noexcept { return vminq_f32 (vmaxq_f32 (x.v, vdupq_n_f32 (lo)), vdupq_n_f32 (hi)); }
#else
    float v[4];
    F4() noexcept : v { 0, 0, 0, 0 } {}
    F4 (float x) noexcept : v { x, x, x, x } {}
    static F4 load (const float* p) noexcept { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = p[i]; return r; }
    static F4 pair (float a, float b) noexcept { F4 r; r.v[0] = a; r.v[1] = b; return r; }
    static F4 pairs (float a, float b) noexcept { F4 r; r.v[0] = r.v[2] = a; r.v[1] = r.v[3] = b; return r; }
    void store (float* p) const noexcept { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
    float sum() const noexcept { return (v[0] + v[2]) + (v[1] + v[3]); }
    friend F4 operator+ (F4 a, F4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; }
    friend F4 operator- (F4 a, F4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] -= b.v[i]; return a; }
    friend F4 operator* (F4 a, F4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] *= b.v[i]; return a; }
    friend F4 operator/ (F4 a, F4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] /= b.v[i]; return a; }
    static F4 clamp (F4 x, float lo, float hi) noexcept { for (auto& s : x.v) s = std::clamp (s, lo, hi); return x; }
#endif
};

/** Four xorshift32 generators. Each step yields two independent 16-bit values per lane, as floats in +-32768. */
struct NoiseLanes
{
#if NOISE80_SSE
    __m128i s;
    static NoiseLanes load (const uint32_t* p) noexcept { return { _mm_loadu_si128 (reinterpret_cast<const __m128i*> (p)) }; }
    void store (uint32_t* p) const noexcept { _mm_storeu_si128 (reinterpret_cast<__m128i*> (p), s); }
    void next (F4& a, F4& b) noexcept
    {
        s = _mm_xor_si128 (s, _mm_slli_epi32 (s, 13));
        s = _mm_xor_si128 (s, _mm_srli_epi32 (s, 17));
        s = _mm_xor_si128 (s, _mm_slli_epi32 (s, 5));
        a = _mm_cvtepi32_ps (_mm_srai_epi32 (s, 16));
        b = _mm_cvtepi32_ps (_mm_srai_epi32 (_mm_slli_epi32 (s, 16), 16));
    }
#elif NOISE80_NEON
    uint32x4_t s;
    static NoiseLanes load (const uint32_t* p) noexcept { return { vld1q_u32 (p) }; }
    void store (uint32_t* p) const noexcept { vst1q_u32 (p, s); }
    void next (F4& a, F4& b) noexcept
    {
        s = veorq_u32 (s, vshlq_n_u32 (s, 13));
        s = veorq_u32 (s, vshrq_n_u32 (s, 17));
        s = veorq_u32 (s, vshlq_n_u32 (s, 5));
        const int32x4_t i = vreinterpretq_s32_u32 (s);
        a = vcvtq_f32_s32 (vshrq_n_s32 (i, 16));
        b = vcvtq_f32_s32 (vshrq_n_s32 (vshlq_n_s32 (i, 16), 16));
    }
#else
    uint32_t s[4];
    static NoiseLanes load (const uint32_t* p) noexcept { return { { p[0], p[1], p[2], p[3] } }; }
    void store (uint32_t* p) const noexcept { for (int i = 0; i < 4; ++i) p[i] = s[i]; }
    void next (F4& a, F4& b) noexcept
    {
        for (int i = 0; i < 4; ++i)
        {
            s[i] ^= s[i] << 13; s[i] ^= s[i] >> 17; s[i] ^= s[i] << 5;
            a.v[i] = (float) (int16_t) (s[i] >> 16);
            b.v[i] = (float) (int16_t) (s[i] & 0xffffu);
        }
    }
#endif
};

inline F4 softClip (F4 x) noexcept
{
    x = F4::clamp (x, -3.0f, 3.0f);
    const F4 x2 = x * x;
    return x * (F4 (27.0f) + x2) / (F4 (27.0f) + F4 (9.0f) * x2);
}

/** 2^x, relative error below 3e-6 (0.005 cents). Valid for -120 < x < 120. */
inline float fastExp2 (float x) noexcept
{
    const float shifted = x + 256.5f;                       // truncation of a positive number: no floor() call
    const int32_t whole = (int32_t) shifted - 256;
    const float f = (x - (float) whole) * 0.693147181f;     // |f| <= 0.347
    const float p = 1.0f + f * (1.0f + f * (0.5f + f * (0.166666667f + f * (0.0416666667f + f * 0.00833333333f))));
    const int32_t bits = (whole + 127) * (1 << 23);
    float scale;
    std::memcpy (&scale, &bits, 4);
    return p * scale;
}

/** log2 for x > 0, absolute error below 2e-4. Used for gains only. */
inline float fastLog2 (float x) noexcept
{
    int32_t bits;
    std::memcpy (&bits, &x, 4);
    const int32_t e = (bits - 0x3F3504F3) >> 23;            // mantissa ends up in [0.707, 1.414)
    const int32_t mb = bits - e * (1 << 23);
    float m;
    std::memcpy (&m, &mb, 4);
    const float t = (m - 1.0f) / (m + 1.0f), t2 = t * t;
    return (float) e + 2.88539008f * t * (1.0f + t2 * (0.333333333f + t2 * 0.2f));
}
} // namespace noise80::dsp
