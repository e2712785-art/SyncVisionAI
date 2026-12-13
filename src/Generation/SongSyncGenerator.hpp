#pragma once

#include "../Audio/AudioAnalyzer.hpp"
#include "GenerationSession.hpp"

class LevelEditorLayer;

namespace syncvision::gen {

enum class SyncStyle {
    Easy,
    Normal,
    Hard,
    Demon,
    Random
};

struct SongSyncOptions {
    SyncStyle style = SyncStyle::Normal;
    float intensity = 0.5f;       // 0..1, controls object density / stacking
    float startOffsetX = 0.f;     // editor units, shifts generated layout horizontally
};

// Converts an AudioAnalyzer result into real GameObjects placed in the
// given editor layer, tracked by `session` so Preview/Apply/Reset can
// operate on exactly what this call created.
//
// `previewOnly`: if true, objects are created at reduced opacity and the
// caller is expected to call session.commit() later (on Apply) or
// session.clearAndRemoveAll() (on Reset/Regenerate). If false, objects are
// created at full opacity immediately.
//
// Known limitation (documented, not hidden): x-position timing assumes the
// level's single starting editor speed read from LevelSettingsObject, and
// does NOT currently re-integrate position across mid-level speed-portal
// changes. On levels that change speed, objects placed after the first
// speed portal will drift out of sync with the music. A speed-portal-aware
// timeline is a reasonable follow-up but was out of scope for v1.
void generateSongSync(
    LevelEditorLayer* editorLayer,
    const syncvision::audio::AnalysisResult& analysis,
    const SongSyncOptions& options,
    GenerationSession& session,
    bool previewOnly
);

}
