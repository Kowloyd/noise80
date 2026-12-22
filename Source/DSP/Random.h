#pragma once
#include <cstdint>

namespace noise80::dsp
{
/** SplitMix64: turns (instance, voice, layer, note, channel) into well separated seeds. */
inline uint64_t mixSeed (uint64_t x) noexcept
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

/** xoshiro128++ (public-domain algorithm by Blackman & Vigna), written from its definition. */
class Random
{
public:
    explicit Random (uint64_t seed = 1) noexcept { reseed (seed); }

    void reseed (uint64_t seed) noexcept
    {
        const uint64_t a = mixSeed (seed), b = mixSeed (a);
        s[0] = (uint32_t) a; s[1] = (uint32_t) (a >> 32);
        s[2] = (uint32_t) b; s[3] = (uint32_t) (b >> 32) | 1u;
    }

    uint32_t next() noexcept
    {
        const uint32_t r = rotl (s[0] + s[3], 7) + s[0];
        const uint32_t t = s[1] << 9;
        s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
        s[2] ^= t;    s[3] = rotl (s[3], 11);
        return r;
    }

    float bipolar() noexcept  { return (float) (int32_t) next() * 4.656612873e-10f; }   // [-1, 1)
    float unipolar() noexcept { return (float) (next() >> 8) * 5.960464478e-8f; }        // [0, 1)
    float white() noexcept    { return bipolar() * 1.7320508f; }                         // unit variance
    float gaussian() noexcept { return bipolar() + bipolar() + bipolar(); }              // ~unit variance

private:
    static uint32_t rotl (uint32_t x, int k) noexcept { return (x << k) | (x >> (32 - k)); }
    uint32_t s[4] {};
};
} // namespace noise80::dsp
