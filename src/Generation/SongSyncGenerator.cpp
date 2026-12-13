#include "SongSyncGenerator.hpp"
#include "ObjectIDs.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>

#include <random>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;
using namespace syncvision::audio;

namespace syncvision::gen {

namespace {

// Community-documented approximate editor px/sec for each of GD's level
// speed settings. These are used only to turn "this beat happens at time T"
// into "place this object at editor x-position X" -- they do not affect
// gameplay physics (GD's own speed portal objects still control actual
// in-game speed; this is purely our best-effort placement estimate).
float speedToPxPerSecond(int speedSetting) {
    switch (speedSetting) {
        case 0: return 251.16f; // Slow
        case 1: return 311.58f; // Normal
        case 2: return 387.42f; // Fast
        case 3: return 468.00f; // Faster
        case 4: return 576.00f; // Fastest
        default: return 311.58f;
    }
}

constexpr float kGroundY = 105.f; // standard editor ground-top y, in editor units
constexpr float kLaneStep = 30.f; // one grid unit

// Very small AABB overlap test against existing level geometry so
// generated objects don't get buried inside something the user already
// built. GameObject exposes getObjectRect() via Geode's cocos bindings.
bool isSpaceFree(LevelEditorLayer* editorLayer, const CCPoint& pos, const CCSize& size) {
    if (!editorLayer || !editorLayer->m_objects) return true;

    CCRect candidate(pos.x - size.width / 2, pos.y - size.height / 2, size.width, size.height);

    CCObject* obj = nullptr;
    CCARRAY_FOREACH(editorLayer->m_objects, obj) {
        auto* gameObj = static_cast<GameObject*>(obj);
        if (!gameObj) continue;

        const CCPoint op = gameObj->getPosition();
        // Cheap distance cull before doing a full rect compare.
        if (std::abs(op.x - pos.x) > 60.f) continue;

        CCRect other(op.x - 15.f, op.y - 15.f, 30.f, 30.f);
        if (candidate.intersectsRect(other)) return false;
    }
    return true;
}

GameObject* placeObject(EditorUI* ui, int objectId, const CCPoint& pos) {
    if (!ui) return nullptr;
    // EditorUI::createObject mirrors exactly what happens when the player
    // places an object by hand in the editor -- it adds the object to the
    // level's object array AND pushes a create-command onto GD's native
    // editor undo stack, so Ctrl+Z in the actual editor also works on
    // anything we generate, for free.
    return ui->createObject(objectId, pos, false);
}

struct StylePalette {
    std::vector<int> groundObjects;   // objects usable right on the ground lane
    std::vector<int> airObjects;      // orbs/pads placed slightly above ground
    int maxStackAtHighIntensity = 1;
    float beatSkipDivisor = 1.f;      // higher = sparser
};

StylePalette paletteFor(SyncStyle style) {
    using namespace syncvision::ids;
    switch (style) {
        case SyncStyle::Easy:
            return { {kBasicBlock}, {kYellowOrb}, 1, 3.0f };
        case SyncStyle::Normal:
            return { {kBasicBlock, kSpike}, {kYellowOrb, kYellowPad}, 1, 2.0f };
        case SyncStyle::Hard:
            return { {kSpike, kBasicBlock}, {kYellowOrb, kPinkOrb, kYellowPad}, 2, 1.3f };
        case SyncStyle::Demon:
            return { {kSpike}, {kPinkOrb, kYellowOrb, kPinkPad}, 4, 1.0f };
        case SyncStyle::Random:
        default:
            return { {kBasicBlock, kSpike}, {kYellowOrb, kPinkOrb, kYellowPad, kPinkPad}, 3, 1.3f };
    }
}

int intensityTierAt(const AnalysisResult& analysis, float timeSeconds) {
    for (const auto& s : analysis.sections) {
        if (timeSeconds >= s.startTime && timeSeconds <= s.endTime) return s.intensityTier;
    }
    return 1;
}

}

void generateSongSync(
    LevelEditorLayer* editorLayer,
    const AnalysisResult& analysis,
    const SongSyncOptions& options,
    GenerationSession& session,
    bool previewOnly
) {
    if (!editorLayer || !analysis.success) return;

    EditorUI* ui = editorLayer->m_editorUI;
    if (!ui) return;

    int speedSetting = 1;
    if (editorLayer->m_levelSettings) {
        speedSetting = editorLayer->m_levelSettings->m_speed;
    }
    const float pxPerSecond = speedToPxPerSecond(speedSetting);

    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> coinFlip(0, 1);

    const SyncStyle effectiveBaseStyle = options.style;
    StylePalette palette = paletteFor(effectiveBaseStyle);

    // Intensity slider thins or thickens how many detected beats we
    // actually act on: at intensity 1.0 we use every beat; lower values
    // skip more of them, scaled further by the chosen style's own
    // base density (Demon stays denser than Easy at the same slider value).
    const float skip = std::max(1.f, palette.beatSkipDivisor * (1.6f - options.intensity));

    float accumulatedSkip = 0.f;

    for (size_t i = 0; i < analysis.beatTimes.size(); i++) {
        accumulatedSkip += 1.f;
        if (accumulatedSkip < skip) continue;
        accumulatedSkip = 0.f;

        const float t = analysis.beatTimes[i];
        const float strength = i < analysis.beatStrength.size() ? analysis.beatStrength[i] : 0.5f;
        const int tier = intensityTierAt(analysis, t);

        SyncStyle style = effectiveBaseStyle;
        if (style == SyncStyle::Random) {
            static const SyncStyle kPicks[] = {SyncStyle::Easy, SyncStyle::Normal, SyncStyle::Hard, SyncStyle::Demon};
            style = kPicks[rng() % 4];
            palette = paletteFor(style);
        }

        const float x = options.startOffsetX + t * pxPerSecond;

        // Stronger beats / higher-energy sections get more stacked objects,
        // scaled by both the detected signal and the user's intensity slider.
        int stackCount = 1;
        if (tier == 2) stackCount = 1 + static_cast<int>(std::round(strength * options.intensity * (palette.maxStackAtHighIntensity - 1)));
        stackCount = std::clamp(stackCount, 1, palette.maxStackAtHighIntensity);

        const int groundId = palette.groundObjects[rng() % palette.groundObjects.size()];

        for (int s = 0; s < stackCount; s++) {
            const CCPoint pos(x + s * 4.f, kGroundY + kLaneStep * 0.5f);
            if (!isSpaceFree(editorLayer, pos, CCSize(28.f, 28.f))) continue;

            GameObject* obj = placeObject(ui, groundId, pos);
            if (obj) {
                session.trackObject(obj);
                if (previewOnly) obj->setOpacity(140);
            }
        }

        // On strong beats, occasionally add an air element (orb/pad) one
        // lane up so the generated section has some vertical variety
        // instead of being a flat ground-only pattern.
        if (strength > 0.55f && coinFlip(rng) == 1) {
            const int airId = palette.airObjects[rng() % palette.airObjects.size()];
            const CCPoint airPos(x, kGroundY + kLaneStep * 2.2f);
            if (isSpaceFree(editorLayer, airPos, CCSize(28.f, 28.f))) {
                GameObject* obj = placeObject(ui, airId, airPos);
                if (obj) {
                    session.trackObject(obj);
                    if (previewOnly) obj->setOpacity(140);
                }
            }
        }
    }
}

}
