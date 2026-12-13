#pragma once

#include <vector>
#include <string>
#include <functional>

namespace syncvision::audio {

// One structurally distinct region of the song (e.g. an intro, a drop, a
// breakdown). Boundaries come from a real changepoint scan over short-term
// energy + spectral centroid (see AudioAnalyzer.cpp) -- this is classic
// rule-based MIR (music information retrieval), not a trained model. That
// is the "local alternative" this mod uses in place of a cloud AI music
// analysis service: no API key, no network call, works offline.
struct Section {
    float startTime = 0.f;   // seconds
    float endTime = 0.f;     // seconds
    float energy = 0.f;      // 0..1, normalized against the whole track
    int   intensityTier = 0; // 0 = low, 1 = medium, 2 = high
};

struct AnalysisResult {
    bool success = false;
    std::string error;

    float durationSeconds = 0.f;
    int   sampleRate = 0;

    float estimatedBPM = 0.f;
    std::vector<float> beatTimes;     // seconds, onset-detected
    std::vector<float> beatStrength;  // 0..1, same size as beatTimes

    std::vector<Section> sections;
};

// Runs the whole analysis pipeline synchronously:
//   1. Pull the currently-playing song's full PCM out of FMOD.
//   2. Frame it into overlapping windows and take a magnitude spectrum of each.
//   3. Build a spectral-flux onset novelty curve.
//   4. Adaptive-threshold peak-pick it into beat timestamps.
//   5. Autocorrelate the novelty curve to estimate tempo (BPM).
//   6. Scan short-term energy/centroid for section changepoints.
//
// This does real signal processing on the real decoded audio -- there is no
// shortcut/mock path. It can take anywhere from tens of milliseconds to a
// couple of seconds depending on song length, so callers should invoke it
// off the main thread (see AudioAnalyzer::runAsync) and marshal the result
// back for UI use.
AnalysisResult analyzeCurrentSong(int maxSecondsToAnalyze);

// Convenience wrapper: runs analyzeCurrentSong() on a worker thread and
// delivers the result on the next scheduled update on the Cocos main thread,
// so it's safe to touch editor/UI nodes from the callback.
void runAsync(int maxSecondsToAnalyze, std::function<void(AnalysisResult)> onDone);

}
