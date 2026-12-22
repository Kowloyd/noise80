#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace tools
{
using V = std::vector<float>;
inline int failures = 0, checks = 0;

inline void check (bool ok, const char* what, double value, double lo, double hi)
{
    ++checks;
    if (! ok) ++failures;
    std::printf ("  %s  %-58s %10.4g   [%g .. %g]\n", ok ? "ok  " : "FAIL", what, value, lo, hi);
}
inline void within (const std::string& what, double v, double lo, double hi) { check (v >= lo && v <= hi, what.c_str(), v, lo, hi); }

inline void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * 3.14159265358979323846 / (double) len;
        std::vector<std::complex<double>> w (len / 2);
        for (size_t k = 0; k < len / 2; ++k) w[k] = std::polar (1.0, ang * (double) k);
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w[k];
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
    }
}

/** Averaged power spectrum (Hann, 50 % overlap), scaled so that the bins sum to the mean square. */
struct Spectrum
{
    std::vector<double> p; double binHz = 1;
    Spectrum (const V& x, double fs, size_t size)
    {
        p.assign (size / 2 + 1, 0.0); binHz = fs / (double) size;
        int frames = 0;
        for (size_t s = 0; s + size <= x.size(); s += size / 2, ++frames)
        {
            std::vector<std::complex<double>> b (size);
            for (size_t i = 0; i < size; ++i) b[i] = x[s + i] * (0.5 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * (double) i / (double) size));
            fft (b);
            for (size_t i = 0; i < p.size(); ++i) p[i] += std::norm (b[i]);
        }
        const double k = 2.0 / ((double) size * (double) size * 0.375 * std::max (1, frames));
        for (auto& v : p) v *= k;
    }
    double band (double lo, double hi) const
    {
        double s = 0;
        for (size_t i = (size_t) std::max (0.0, std::ceil (lo / binHz)); i < p.size() && (double) i * binHz < hi; ++i) s += p[i];
        return s;
    }
    /** Power-weighted mean frequency around f, as an error in cents. */
    double centsError (double f, double windowCents) const
    {
        const double lo = f * std::exp2 (-windowCents / 1200), hi = f * std::exp2 (windowCents / 1200);
        double s = 0, m = 0;
        for (size_t i = (size_t) std::ceil (lo / binHz); (double) i * binHz <= hi; ++i) { s += p[i]; m += p[i] * (double) i * binHz; }
        return 1200.0 * std::log2 (m / s / f);
    }
    /** Least-squares slope of third-octave densities, dB/oct. */
    double slope (double lo, double hi) const
    {
        double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
        for (double f = lo; f * 1.26 <= hi; f *= 1.26, ++n)
        {
            const double x = std::log2 (f), y = 10 * std::log10 (band (f, f * 1.26) / (f * 0.26));
            sx += x; sy += y; sxx += x * x; sxy += x * y;
        }
        return (n * sxy - sx * sy) / (n * sxx - sx * sx);
    }
};

inline double rms (const V& x) { double s = 0; for (float v : x) s += (double) v * v; return std::sqrt (s / (double) std::max<size_t> (1, x.size())); }
inline double mean (const V& x) { double s = 0; for (float v : x) s += v; return s / (double) std::max<size_t> (1, x.size()); }
inline double peak (const V& x) { double m = 0; for (float v : x) m = std::max (m, (double) std::abs (v)); return m; }
inline double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-15)); }
inline double correlation (const V& a, const V& b)
{
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = 0; i < a.size(); ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
    return ab / std::sqrt (aa * bb + 1e-30);
}
inline bool finite (const V& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }
inline double percentileSpanDb (const V& x, size_t hop, double lo, double hi)
{
    std::vector<double> e;
    for (size_t i = 0; i + hop <= x.size(); i += hop) { double s = 0; for (size_t j = 0; j < hop; ++j) s += (double) x[i + j] * x[i + j]; e.push_back (10 * std::log10 (s / (double) hop + 1e-15)); }
    std::sort (e.begin(), e.end());
    return e[(size_t) ((double) (e.size() - 1) * hi)] - e[(size_t) ((double) (e.size() - 1) * lo)];
}
} // namespace tools
