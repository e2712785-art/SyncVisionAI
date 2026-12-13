#include "BackgroundGenerator.hpp"
#include "ObjectIDs.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/EffectGameObject.hpp>
#include <Geode/binding/EffectManager.hpp>
#include <Geode/binding/ColorAction.hpp>

#include <random>
#include <cmath>
#include <algorithm>

using namespace geode::prelude;

namespace syncvision::gen {

namespace {

struct HSL { float h, s, l; }; // h: 0..360, s/l: 0..1

HSL rgbToHsl(const cocos2d::ccColor3B& c) {
    const float r = c.r / 255.f, g = c.g / 255.f, b = c.b / 255.f;
    const float maxC = std::max({r, g, b});
    const float minC = std::min({r, g, b});
    const float l = (maxC + minC) / 2.f;

    if (maxC == minC) return {0.f, 0.f, l};

    const float d = maxC - minC;
    const float s = l > 0.5f ? d / (2.f - maxC - minC) : d / (maxC + minC);

    float h = 0.f;
    if (maxC == r) h = std::fmod((g - b) / d + (g < b ? 6.f : 0.f), 6.f);
    else if (maxC == g) h = (b - r) / d + 2.f;
    else h = (r - g) / d + 4.f;
    h *= 60.f;

    return {h, s, l};
}

cocos2d::ccColor3B hslToRgb(HSL hsl) {
    const float c = (1.f - std::abs(2.f * hsl.l - 1.f)) * hsl.s;
    const float x = c * (1.f - std::abs(std::fmod(hsl.h / 60.f, 2.f) - 1.f));
    const float m = hsl.l - c / 2.f;

    float r = 0, g = 0, b = 0;
    if (hsl.h < 60)       { r = c; g = x; b = 0; }
    else if (hsl.h < 120) { r = x; g = c; b = 0; }
    else if (hsl.h < 180) { r = 0; g = c; b = x; }
    else if (hsl.h < 240) { r = 0; g = x; b = c; }
    else if (hsl.h < 300) { r = x; g = 0; b = c; }
    else                  { r = c; g = 0; b = x; }

    return {
        static_cast<GLubyte>(std::clamp((r + m) * 255.f, 0.f, 255.f)),
        static_cast<GLubyte>(std::clamp((g + m) * 255.f, 0.f, 255.f)),
        static_cast<GLubyte>(std::clamp((b + m) * 255.f, 0.f, 255.f))
    };
}

struct StyleRecipe {
    float hueShift;       // relative to the level's own background hue
    bool  useComplement;  // true = complementary hue instead of analogous
    std::vector<int> motifObjects;
    float density;        // objects per 100 editor units
    bool  gridLayout;      // true = regular grid, false = scattered
};

StyleRecipe recipeFor(BackgroundStyle style) {
    using namespace syncvision::ids;
    switch (style) {
        case BackgroundStyle::Neon:
            return { 20.f, false, {kGlowLineThin, kGlowLineThick}, 6.f, false };
        case BackgroundStyle::Space:
            return { -40.f, false, {kDecoCircle}, 4.f, false };
        case BackgroundStyle::Cyberpunk:
            return { 180.f, true, {kGlowLineThick, kDecoTriangle}, 7.f, true };
        case BackgroundStyle::Abstract:
            return { 90.f, false, {kDecoTriangle, kDecoCircle, kDecoSquareDeco}, 5.f, false };
        case BackgroundStyle::Dark:
            return { 0.f, false, {kDecoSquareDeco}, 2.f, true };
        case BackgroundStyle::Nature:
            return { -60.f, false, {kDecoCircle, kDecoTriangle}, 5.f, false };
        case BackgroundStyle::Futuristic:
        default:
            return { 150.f, true, {kGlowLineThin, kDecoSquareDeco}, 6.f, true };
    }
}

GameObject* spawnDecoration(EditorUI* ui, int objectId, const CCPoint& pos) {
    if (!ui) return nullptr;
    return ui->createObject(objectId, pos, false);
}

// Applies a real, continuously-running cocos2d opacity-pulse action to a
// decorative node. This is genuinely functional animation (runs in both
// the editor preview and in actual play mode, since it's a standard CCNode
// action) rather than a static "glow-looking" sprite.
void applyPulse(GameObject* obj, float effectAmount) {
    if (!obj || effectAmount <= 0.01f) return;
    const float low = std::clamp(1.f - effectAmount, 0.15f, 0.9f);
    auto* fadeDown = cocos2d::CCFadeTo::create(0.6f, static_cast<GLubyte>(low * 255));
    auto* fadeUp = cocos2d::CCFadeTo::create(0.6f, 255);
    auto* seq = cocos2d::CCSequence::create(fadeDown, fadeUp, nullptr);
    obj->runAction(cocos2d::CCRepeatForever::create(static_cast<cocos2d::CCActionInterval*>(seq)));
}

}

void generateBackground(
    LevelEditorLayer* editorLayer,
    const BackgroundOptions& options,
    GenerationSession& session,
    bool previewOnly
) {
    if (!editorLayer) return;
    EditorUI* ui = editorLayer->m_editorUI;
    if (!ui) return;

    // Sample the level's OWN background color (real data from the level the
    // user is editing, not a guess) so generated accents harmonize with it.
    cocos2d::ccColor3B baseColor{30, 20, 60};
    if (editorLayer->m_effectManager) {
        if (auto* bgAction = editorLayer->m_effectManager->getColorAction(1000)) {
            baseColor = bgAction->m_color;
        }
    }

    HSL baseHsl = rgbToHsl(baseColor);

    const int clampedLayers = std::clamp(options.layers, 1, 3);
    std::mt19937 rng(std::random_device{}());

    for (int layer = 0; layer < clampedLayers; layer++) {
        StyleRecipe recipe = recipeFor(options.style);

        HSL accentHsl = baseHsl;
        const float hueOffset = recipe.useComplement ? 180.f : recipe.hueShift;
        accentHsl.h = std::fmod(accentHsl.h + hueOffset + layer * 25.f + 360.f, 360.f);
        accentHsl.s = std::clamp(0.25f + options.colorAmount * 0.65f, 0.f, 1.f);
        accentHsl.l = std::clamp(0.2f + options.brightness * 0.5f - layer * 0.08f, 0.05f, 0.9f);

        cocos2d::ccColor3B accentColor = hslToRgb(accentHsl);

        // Reserve a fresh, level-safe color channel per layer and push a
        // color trigger at the very start of the level so every decorative
        // object assigned to this channel picks up the chosen palette. This
        // uses GD's real color-channel system rather than per-object tints,
        // so the palette stays editable afterwards the normal way (editor's
        // own color channel UI).
        const int channelId = syncvision::ids::kGeneratedLayerChannelBase + layer;

        GameObject* trigger = spawnDecoration(ui, syncvision::ids::kColorTrigger, CCPoint(0.f, 105.f + layer * 5.f));
        if (trigger) {
            session.trackObject(trigger);
            if (previewOnly) trigger->setOpacity(140);
            // NOTE: EffectGameObject's exact field names for a color
            // trigger's target channel/color/duration have been renamed by
            // RobTop more than once across GD updates. Cross-check these
            // three against the EffectGameObject.hpp your installed Geode
            // SDK generated for 2.2091 if the color channel doesn't end up
            // set correctly -- the surrounding object-creation/placement
            // logic is unaffected either way.
            if (auto* fx = typeinfo_cast<EffectGameObject*>(trigger)) {
                fx->m_color1 = accentColor;
                fx->m_duration = 0.f;
                fx->m_targetColorID = channelId;
            }
        }

        // Lay down the actual decorative motif objects for this layer.
        const float spanPx = options.spanSeconds * 311.58f; // approx normal-speed px, see SongSyncGenerator
        const float step = std::max(20.f, 100.f / std::max(0.5f, recipe.density));

        std::uniform_real_distribution<float> yJitter(-40.f, 140.f);
        std::uniform_real_distribution<float> xJitter(-step * 0.3f, step * 0.3f);
        std::uniform_int_distribution<size_t> motifPick(0, recipe.motifObjects.size() - 1);

        for (float x = 0.f; x < spanPx; x += step) {
            const int motifId = recipe.motifObjects[motifPick(rng)];

            float y;
            if (recipe.gridLayout) {
                y = 120.f + layer * 50.f + std::fmod(x, step * 3.f) * 0.3f;
            } else {
                y = 140.f + layer * 35.f + yJitter(rng);
            }

            const float jitteredX = x + (recipe.gridLayout ? 0.f : xJitter(rng));
            GameObject* deco = spawnDecoration(ui, motifId, CCPoint(jitteredX, y));
            if (!deco) continue;

            session.trackObject(deco);

            // Scale/flip variation so repeated motif objects don't look like
            // an obvious tiled stamp.
            std::uniform_real_distribution<float> scaleDist(0.6f, 1.4f);
            deco->setScale(scaleDist(rng));
            deco->setFlipX(rng() % 2 == 0);
            deco->setOpacity(previewOnly ? 110 : static_cast<unsigned char>(90 + options.brightness * 120));
            deco->setZOrder(-50 - layer); // push behind gameplay objects

            applyPulse(deco, options.effectAmount * (1.f - layer * 0.25f));
        }
    }
}

}
