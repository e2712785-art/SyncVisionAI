#pragma once

#include <complex>
#include <vector>
#include <cmath>
#include <cstdint>

namespace syncvision::dsp {

// Minimal iterative radix-2 Cooley-Tukey FFT. No external DSP library is
// linked anywhere else in the mod on purpose (no network access is needed
// to fetch one, and we don't want a paid/cloud dependency) -- this ~40 line
// implementation is the one piece of "from scratch" math the rest of the
// analysis pipeline is built on.
//
// `a.size()` MUST be a power of two. Use `nextPow2` + zero padding before
// calling this.
inline void fft(std::vector<std::complex<float>>& a, bool invert) {
    const size_t n = a.size();
    if (n <= 1) return;

    // Bit-reversal permutation.
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }

    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = 2 * M_PI / static_cast<double>(len) * (invert ? 1 : -1);
        const std::complex<float> wlen(static_cast<float>(std::cos(ang)),
                                        static_cast<float>(std::sin(ang)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (size_t j = 0; j < len / 2; j++) {
                std::complex<float> u = a[i + j];
                std::complex<float> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }

    if (invert) {
        for (auto& x : a) x /= static_cast<float>(n);
    }
}

inline size_t nextPow2(size_t v) {
    size_t p = 1;
    while (p < v) p <<= 1;
    return p;
}

// Periodic Hann window, applied in-place to real samples before FFT to
// reduce spectral leakage between analysis frames.
inline void applyHannWindow(std::vector<float>& frame) {
    const size_t n = frame.size();
    if (n < 2) return;
    for (size_t i = 0; i < n; i++) {
        const float w = 0.5f - 0.5f * std::cos(2.0f * static_cast<float>(M_PI) * i / (n - 1));
        frame[i] *= w;
    }
}

// Runs a real-valued frame through the FFT and returns the magnitude
// spectrum of the first N/2 bins (the rest is the mirrored negative-
// frequency half, which carries no extra information for a real signal).
inline std::vector<float> magnitudeSpectrum(const std::vector<float>& realFrame) {
    const size_t n = nextPow2(realFrame.size());
    std::vector<std::complex<float>> buf(n, {0.0f, 0.0f});
    for (size_t i = 0; i < realFrame.size(); i++) buf[i] = {realFrame[i], 0.0f};

    fft(buf, false);

    std::vector<float> mag(n / 2);
    for (size_t i = 0; i < n / 2; i++) mag[i] = std::abs(buf[i]);
    return mag;
}

}
