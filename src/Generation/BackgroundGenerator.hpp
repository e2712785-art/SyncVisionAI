#pragma once

#include "GenerationSession.hpp"

class LevelEditorLayer;

namespace syncvision::gen {

enum class BackgroundStyle {
    Neon,
    Space,
    Cyberpunk,
    Abstract,
    Dark,
    Nature,
    Futuristic
};

struct BackgroundOptions {
    BackgroundStyle style = BackgroundStyle::Neon;
    float brightness = 0.6f;   // 0..1
    float colorAmount = 0.6f;  // 0..1, how saturated/strong the generated accent colors are
    float effectAmount = 0.5f; // 0..1, pulse/animation strength
    int layers = 2;            // 1..3
    float spanSeconds = 60.f;  // how much of the level (in time, converted to x) to decorate
};

// Reads the level's own existing BG/ground color channels (real level data,
// not guessed), derives a harmonious accent palette from them with basic
// HSL color theory, and lays down real native GD objects + color/pulse
// triggers to realize the chosen style. Every object this creates is
// tracked in `session` the same way song-sync objects are, so Preview /
// Apply / Reset work identically for backgrounds.
//
// Known limitation (documented): "layers" are expressed as distinct
// generated color channels + depth-ordered decorative objects rather than
// true parallax-scrolling camera layers (GD's CCParallaxNode setup for
// backgrounds is level-global and editing it safely from a mod without
// touching the user's existing background is out of scope for v1) -- the
// visual effect of depth is still real, it's just achieved with
// z-order/scale rather than a separate parallax ratio per layer.
void generateBackground(
    LevelEditorLayer* editorLayer,
    const BackgroundOptions& options,
    GenerationSession& session,
    bool previewOnly
);

}
