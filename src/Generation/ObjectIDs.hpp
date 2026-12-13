#pragma once

// Centralized, commonly-cited GD object/trigger IDs used for generation.
//
// IMPORTANT: these IDs are the well-known/community-documented ones for
// core, always-available objects (the ones present in every GD install,
// requiring no texture pack or external resources). They have been stable
// across many GD versions, but object IDs are occasionally shuffled by
// RobTop between releases. If anything places the wrong object on 2.2091,
// this is the single file to check/update -- nothing else in the mod
// hardcodes an ID.
namespace syncvision::ids {

// Core blocks / hazards
constexpr int kBasicBlock      = 1;    // "Basic Block" square
constexpr int kSpike           = 8;    // standard single spike
constexpr int kSpikeHalf       = 9;    // short spike
constexpr int kSpikeTripleBase = 8;    // reuse kSpike, placed side-by-side

// Orbs / pads
constexpr int kYellowOrb       = 36;
constexpr int kPinkOrb         = 141;
constexpr int kYellowPad       = 35;
constexpr int kPinkPad         = 140;

// Decoration (background-safe, non-solid)
constexpr int kGlowLineThin    = 507;
constexpr int kGlowLineThick   = 508;
constexpr int kDecoCircle      = 211;
constexpr int kDecoTriangle    = 91;
constexpr int kDecoSquareDeco  = 1;    // plain square reused with scale + tint for abstract shapes

// Triggers
constexpr int kColorTrigger    = 899;
constexpr int kPulseTrigger    = 1006;
constexpr int kMoveTrigger     = 901;

// Color channel IDs we reserve for generated backgrounds so we never stomp
// on a channel the level is already using (1000 = BG, 1001 = Ground are
// RobTop's reserved defaults; we start layers at 1200+).
constexpr int kGeneratedLayerChannelBase = 1200;

}
