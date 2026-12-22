#pragma once
// Shared constants and small helpers. No JUCE, no platform headers beyond SSE/NEON control words.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#if defined(__SSE2__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

namespace noise80::dsp
{
/** All modulation is evaluated once per control block; audio-rate gains are interpolated inside it. */
inline constexpr int kControlBlock = 32;
inline constexpr float kPi = 3.14159265358979323846f;

inline float clamp01 (float x) noexcept { return std::clamp (x, 0.0f, 1.0f); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float centsToRatio (float c) noexcept { return std::exp2 (c / 1200.0f); }
inline float midiToHz (float note) noexcept { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }

/** Bounded odd soft clipper (Pade tanh). Monotonic, exact limits of +-1 at |x| >= 3. */
inline float softClip (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** Flushes denormals to zero for the lifetime of the object. */
class ScopedFlushDenormals
{
public:
#if defined(__SSE2__) || defined(_M_X64)
    ScopedFlushDenormals() noexcept : saved (_mm_getcsr()) { _mm_setcsr (saved | 0x8040u); }
    ~ScopedFlushDenormals() { _mm_setcsr (saved); }
private:
    unsigned int saved;
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    ScopedFlushDenormals() noexcept
    {
        asm volatile ("mrs %0, fpcr" : "=r" (saved));
        const uint64_t v = saved | (uint64_t (1) << 24);
        asm volatile ("msr fpcr, %0" : : "r" (v));
    }
    ~ScopedFlushDenormals() { asm volatile ("msr fpcr, %0" : : "r" (saved)); }
private:
    uint64_t saved;
#else
    ScopedFlushDenormals() noexcept {}
#endif
public:
    ScopedFlushDenormals (const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals& operator= (const ScopedFlushDenormals&) = delete;
};
} // namespace noise80::dsp
