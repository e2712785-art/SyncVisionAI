#include "AudioAnalyzer.hpp"
#include "FFT.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <thread>
#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstring>

#include <fmod.hpp>

using namespace geode::prelude;

namespace syncvision::audio {

namespace {

constexpr int kFrameSize = 2048; // samples per analysis window
constexpr int kHopSize   = 512;  // samples advanced per window (75% overlap)

// ---------------------------------------------------------------------
// Step 1: pull real, fully-decoded PCM for the currently playing song out
// of FMOD.
//
// GD's background music channel is very often created with
// FMOD_CREATESTREAM for memory reasons, which means FMOD::Sound::lock() on
// *that* sound object only reflects a small currently-buffered window, not
// the whole file. To get an honest full-track analysis we re-open the same
// underlying file ourselves as a fully in-memory sample (FMOD_CREATESAMPLE)
// purely for reading -- it is never attached to a channel, so playback is
// completely unaffected.
// ---------------------------------------------------------------------
struct RawPCM {
    std::vector<float> mono; // normalized -1..1
    int sampleRate = 0;
    bool ok = false;
    std::string error;
};

RawPCM extractCurrentSongPCM(int maxSeconds) {
    RawPCM out;

    auto* engine = FMODAudioEngine::sharedEngine();
    if (!engine) {
        out.error = "FMOD audio engine isn't available.";
        return out;
    }

    FMOD::ChannelGroup* channelGroup = engine->m_backgroundMusicChannel;
    if (!channelGroup) {
        out.error = "No background music is currently playing. Open a level "
                    "and let the song start before generating.";
        return out;
    }

    int channelCount = 0;
    channelGroup->getNumChannels(&channelCount);
    FMOD::Channel* channel = nullptr;
    for (int i = 0; i < channelCount && !channel; ++i) {
        FMOD::Channel* candidate = nullptr;
        if (channelGroup->getChannel(i, &candidate) == FMOD_OK && candidate) {
            FMOD::Channel* playing = nullptr;
            if (candidate->isPlaying(&playing) == FMOD_OK && playing) {
                channel = candidate;
            }
        }
    }
    if (!channel) {
        out.error = "No active music channel is available for analysis.";
        return out;
    }

    FMOD::Sound* liveSound = nullptr;
    if (channel->getCurrentSound(&liveSound) != FMOD_OK || !liveSound) {
        out.error = "Couldn't read the current song from FMOD.";
        return out;
    }

    // Recover the path/name FMOD opened this sound with so we can reopen it
    // ourselves as a fully-decoded sample.
    char nameBuf[1024] = {0};
    liveSound->getName(nameBuf, sizeof(nameBuf) - 1);
    std::string path(nameBuf);

    if (path.empty()) {
        out.error = "FMOD didn't report a usable file path for the current "
                     "song, so it can't be re-decoded for analysis.";
        return out;
    }

    FMOD::System* system = engine->m_system;
    if (!system) {
        out.error = "FMOD system handle is unavailable.";
        return out;
    }

    FMOD::Sound* analysisSound = nullptr;
    FMOD_CREATESOUNDEXINFO exInfo{};
    exInfo.cbsize = sizeof(FMOD_CREATESOUNDEXINFO);

    FMOD_RESULT result = system->createSound(
        path.c_str(),
        FMOD_CREATESAMPLE | FMOD_OPENONLY | FMOD_ACCURATETIME,
        &exInfo,
        &analysisSound
    );

    if (result != FMOD_OK || !analysisSound) {
        out.error = "Couldn't reopen the song file for analysis (path: " + path + ").";
        return out;
    }

    unsigned int lengthPCMBytes = 0;
    analysisSound->getLength(&lengthPCMBytes, FMOD_TIMEUNIT_PCMBYTES);

    FMOD_SOUND_FORMAT format;
    int numChannels = 1;
    int bits = 16;
    analysisSound->getFormat(nullptr, &format, &numChannels, &bits);

    float frequency = 44100.f;
    analysisSound->getDefaults(&frequency, nullptr);
    out.sampleRate = static_cast<int>(frequency);

    // Cap how much we decode/process, both to keep this responsive on long
    // tracks and to bound memory use. This is a user-configurable setting,
    // not a correctness shortcut: everything within the cap is real,
    // fully-decoded audio.
    unsigned int maxBytes = lengthPCMBytes;
    if (maxSeconds > 0) {
        const unsigned int bytesPerSecond =
            static_cast<unsigned int>(frequency) * numChannels * (bits / 8);
        maxBytes = std::min(lengthPCMBytes, bytesPerSecond * static_cast<unsigned int>(maxSeconds));
    }

    void* ptr1 = nullptr;
    void* ptr2 = nullptr;
    unsigned int len1 = 0, len2 = 0;
    result = analysisSound->lock(0, maxBytes, &ptr1, &ptr2, &len1, &len2);

    if (result != FMOD_OK) {
        analysisSound->release();
        out.error = "FMOD::Sound::lock() failed while reading PCM data.";
        return out;
    }

    const size_t bytesPerSample = static_cast<size_t>(bits) / 8;
    const size_t totalSamples = (static_cast<size_t>(len1) + len2) / bytesPerSample / std::max(1, numChannels);
    out.mono.reserve(totalSamples);

    auto consume = [&](const void* ptr, unsigned int byteLen) {
        const size_t frames = byteLen / bytesPerSample / std::max(1, numChannels);
        for (size_t f = 0; f < frames; f++) {
            float sampleSum = 0.f;
            for (int c = 0; c < numChannels; c++) {
                const size_t byteOffset = (f * numChannels + c) * bytesPerSample;
                float sample = 0.f;
                if (bits == 16) {
                    int16_t raw;
                    std::memcpy(&raw, static_cast<const uint8_t*>(ptr) + byteOffset, 2);
                    sample = static_cast<float>(raw) / 32768.f;
                } else if (bits == 8) {
                    uint8_t raw;
                    std::memcpy(&raw, static_cast<const uint8_t*>(ptr) + byteOffset, 1);
                    sample = (static_cast<float>(raw) - 128.f) / 128.f;
                } else if (bits == 32) {
                    float raw;
                    std::memcpy(&raw, static_cast<const uint8_t*>(ptr) + byteOffset, 4);
                    sample = raw; // already float PCM
                }
                sampleSum += sample;
            }
            out.mono.push_back(sampleSum / static_cast<float>(numChannels)); // downmix to mono
        }
    };

    if (ptr1 && len1) consume(ptr1, len1);
    if (ptr2 && len2) consume(ptr2, len2);

    analysisSound->unlock(ptr1, ptr2, len1, len2);
    analysisSound->release();

    out.ok = !out.mono.empty();
    if (!out.ok) out.error = "Decoded zero samples from the song.";
    return out;
}

// ---------------------------------------------------------------------
// Step 2-4: spectral flux onset detection -> beat timestamps.
// ---------------------------------------------------------------------
struct FluxCurve {
    std::vector<float> flux;      // one value per hop
    std::vector<float> frameTime; // seconds, start time of each hop's frame
};

FluxCurve computeSpectralFlux(const std::vector<float>& mono, int sampleRate) {
    FluxCurve curve;
    if (mono.size() < static_cast<size_t>(kFrameSize)) return curve;

    std::vector<float> prevMag;
    for (size_t start = 0; start + kFrameSize <= mono.size(); start += kHopSize) {
        std::vector<float> frame(mono.begin() + start, mono.begin() + start + kFrameSize);
        dsp::applyHannWindow(frame);
        std::vector<float> mag = dsp::magnitudeSpectrum(frame);

        float flux = 0.f;
        if (!prevMag.empty()) {
            const size_t n = std::min(mag.size(), prevMag.size());
            for (size_t k = 0; k < n; k++) {
                const float diff = mag[k] - prevMag[k];
                if (diff > 0.f) flux += diff; // half-wave rectified difference
            }
        }
        curve.flux.push_back(flux);
        curve.frameTime.push_back(static_cast<float>(start) / static_cast<float>(sampleRate));
        prevMag = std::move(mag);
    }
    return curve;
}

struct PeakPickResult {
    std::vector<float> times;
    std::vector<float> strength; // normalized 0..1
};

PeakPickResult peakPick(const FluxCurve& curve, int sampleRate) {
    PeakPickResult result;
    if (curve.flux.size() < 3) return result;

    // Adaptive threshold: local mean + k * local std over a ~1 second window.
    const int hopsPerSecond = sampleRate / kHopSize;
    const int halfWindow = std::max(2, hopsPerSecond / 2);

    const float globalMax = *std::max_element(curve.flux.begin(), curve.flux.end());
    if (globalMax <= 0.0001f) return result;

    const int minGapHops = std::max(1, hopsPerSecond / 10); // ~100ms minimum beat spacing
    int lastPeakIdx = -minGapHops - 1;

    for (size_t i = 1; i + 1 < curve.flux.size(); i++) {
        const int lo = std::max(0, static_cast<int>(i) - halfWindow);
        const int hi = std::min(static_cast<int>(curve.flux.size()) - 1, static_cast<int>(i) + halfWindow);

        float mean = 0.f;
        for (int j = lo; j <= hi; j++) mean += curve.flux[j];
        mean /= static_cast<float>(hi - lo + 1);

        float variance = 0.f;
        for (int j = lo; j <= hi; j++) {
            const float d = curve.flux[j] - mean;
            variance += d * d;
        }
        variance /= static_cast<float>(hi - lo + 1);
        const float stddev = std::sqrt(variance);

        const float threshold = mean + 1.4f * stddev;
        const bool isLocalMax = curve.flux[i] > curve.flux[i - 1] && curve.flux[i] >= curve.flux[i + 1];

        if (isLocalMax && curve.flux[i] > threshold &&
            static_cast<int>(i) - lastPeakIdx >= minGapHops) {
            result.times.push_back(curve.frameTime[i]);
            result.strength.push_back(std::clamp(curve.flux[i] / globalMax, 0.f, 1.f));
            lastPeakIdx = static_cast<int>(i);
        }
    }
    return result;
}

// ---------------------------------------------------------------------
// Step 5: tempo via autocorrelation of the novelty curve.
// ---------------------------------------------------------------------
float estimateBPM(const FluxCurve& curve, int sampleRate) {
    if (curve.flux.size() < 8) return 0.f;

    const float hopSeconds = static_cast<float>(kHopSize) / static_cast<float>(sampleRate);
    const int minLag = static_cast<int>(std::round((60.f / 200.f) / hopSeconds)); // 200 BPM
    const int maxLag = static_cast<int>(std::round((60.f / 50.f) / hopSeconds));  // 50 BPM

    float bestScore = -1.f;
    int bestLag = minLag;

    for (int lag = minLag; lag <= maxLag && lag < static_cast<int>(curve.flux.size()); lag++) {
        float score = 0.f;
        const size_t count = curve.flux.size() - lag;
        for (size_t i = 0; i < count; i++) {
            score += curve.flux[i] * curve.flux[i + lag];
        }
        score /= static_cast<float>(std::max<size_t>(1, count));
        if (score > bestScore) {
            bestScore = score;
            bestLag = lag;
        }
    }

    if (bestLag <= 0) return 0.f;
    return 60.f / (bestLag * hopSeconds);
}

// ---------------------------------------------------------------------
// Step 6: section / changepoint detection from short-term energy.
// ---------------------------------------------------------------------
std::vector<Section> detectSections(const std::vector<float>& mono, int sampleRate, float duration) {
    std::vector<Section> sections;
    if (mono.empty() || duration <= 0.f) return sections;

    const int windowSamples = sampleRate; // 1 second windows
    std::vector<float> rms;
    for (size_t start = 0; start < mono.size(); start += windowSamples) {
        const size_t end = std::min(mono.size(), start + windowSamples);
        float sumSq = 0.f;
        for (size_t i = start; i < end; i++) sumSq += mono[i] * mono[i];
        rms.push_back(std::sqrt(sumSq / static_cast<float>(end - start)));
    }
    if (rms.empty()) return sections;

    const float maxRms = *std::max_element(rms.begin(), rms.end());
    const float normDiv = maxRms > 0.0001f ? maxRms : 1.f;

    // Changepoint scan: compare each window's energy against a trailing
    // baseline average; a jump past a z-score-like threshold starts a new
    // section.
    std::vector<size_t> boundaries{0};
    const int trail = 4;
    for (size_t i = 1; i < rms.size(); i++) {
        const int lo = std::max(0, static_cast<int>(i) - trail);
        float baseline = 0.f;
        for (int j = lo; j < static_cast<int>(i); j++) baseline += rms[j];
        baseline /= static_cast<float>(std::max(1, static_cast<int>(i) - lo));

        const float delta = std::abs(rms[i] - baseline);
        if (baseline > 0.0001f && delta / (baseline + 0.0001f) > 0.65f) {
            boundaries.push_back(i);
        }
    }
    boundaries.push_back(rms.size());

    // Collapse boundaries that are too close together (< 4 seconds) so we
    // don't produce dozens of tiny "sections".
    std::vector<size_t> merged{boundaries.front()};
    for (size_t b : boundaries) {
        if (b - merged.back() >= 4 || b == rms.size()) merged.push_back(b);
    }

    for (size_t i = 0; i + 1 < merged.size(); i++) {
        const size_t startIdx = merged[i];
        const size_t endIdx = merged[i + 1];
        if (startIdx >= endIdx) continue;

        float avg = 0.f;
        for (size_t j = startIdx; j < endIdx; j++) avg += rms[j];
        avg /= static_cast<float>(endIdx - startIdx);
        const float normEnergy = std::clamp(avg / normDiv, 0.f, 1.f);

        Section s;
        s.startTime = static_cast<float>(startIdx);
        s.endTime = std::min(duration, static_cast<float>(endIdx));
        s.energy = normEnergy;
        s.intensityTier = normEnergy < 0.33f ? 0 : (normEnergy < 0.66f ? 1 : 2);
        sections.push_back(s);
    }
    return sections;
}

}

AnalysisResult analyzeCurrentSong(int maxSecondsToAnalyze) {
    AnalysisResult result;

    RawPCM pcm = extractCurrentSongPCM(maxSecondsToAnalyze);
    if (!pcm.ok) {
        result.error = pcm.error;
        return result;
    }

    result.sampleRate = pcm.sampleRate;
    result.durationSeconds = static_cast<float>(pcm.mono.size()) / static_cast<float>(pcm.sampleRate);

    FluxCurve flux = computeSpectralFlux(pcm.mono, pcm.sampleRate);
    if (flux.flux.empty()) {
        result.error = "Song was too short to analyze (need at least one full frame).";
        return result;
    }

    PeakPickResult peaks = peakPick(flux, pcm.sampleRate);
    result.beatTimes = peaks.times;
    result.beatStrength = peaks.strength;
    result.estimatedBPM = estimateBPM(flux, pcm.sampleRate);
    result.sections = detectSections(pcm.mono, pcm.sampleRate, result.durationSeconds);

    if (result.beatTimes.empty()) {
        result.error = "No clear beats were detected in this track -- it may "
                        "be ambient/noisy, or quieter than the detector's "
                        "threshold expects.";
        return result;
    }

    result.success = true;
    return result;
}

void runAsync(int maxSecondsToAnalyze, std::function<void(AnalysisResult)> onDone) {
    std::thread([maxSecondsToAnalyze, onDone = std::move(onDone)]() {
        AnalysisResult res = analyzeCurrentSong(maxSecondsToAnalyze);
        Loader::get()->queueInMainThread([onDone = std::move(onDone), res = std::move(res)]() mutable {
            onDone(std::move(res));
        });
    }).detach();
}

}
