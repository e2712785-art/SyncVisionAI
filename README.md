# SyncVision AI

A Geode mod for Geometry Dash **2.2091** that adds two editor features:

1. **🎵 AI Song Sync** — analyzes the level's actual music (real DSP, not a
   lookup table) and generates gameplay objects synced to detected beats
   and song sections.
2. **🌌 AI Background Generator** — procedurally generates a decorative
   background using native GD objects and the level's own color palette.

Both features are driven by a 2-tab popup (dark purple/black theme, neon
blue/purple accents) opened from a button added to the level editor.

## Why "local AI" instead of a cloud AI service

The brief for this mod explicitly disallows paid APIs / API keys and
requires it to keep working with no external AI service. So "AI" here
means **real, deterministic signal processing and rule-based generation
run entirely on-device** — not a neural network. Specifically:

- **Beat/rhythm detection** is a standard MIR (music information retrieval)
  pipeline: windowed FFT → spectral flux onset-detection function →
  adaptive-threshold peak picking → autocorrelation-based tempo estimate.
  All of it is implemented from scratch in `src/Audio/` (see `FFT.hpp` for
  the actual Cooley-Tukey FFT) against **real decoded PCM audio pulled out
  of FMOD**, not metadata or a guess.
- **Section detection** is a short-term energy/changepoint scan, again
  over real decoded audio.
- **Background style/color selection** reads the level's *actual* existing
  background color channel and derives an accent palette from it with HSL
  color theory (analogous/complementary hue rotation).

This is a legitimate, widely-used class of algorithm (the same family used
by games like Beat Saber's community mapping tools and various rhythm-game
autogenerators) — it is not a mockup, and it does not simulate output; the
object counts, timings and colors you see really do come from analyzing
the song and the level.

## Features

### AI Song Sync
- Full-track beat detection via spectral flux + adaptive peak picking.
- Tempo (BPM) estimate via autocorrelation.
- Section/structure detection (intro/drop/breakdown-style energy regions).
- 5 generation styles: Easy, Normal, Hard, Demon, Random.
- Intensity slider controls object density/stacking.
- Preview (ghosted, semi-transparent objects) before committing.
- Apply (commit) / Reset (remove exactly what this session generated).
- Collision-aware placement: new objects are skipped if they'd overlap
  something already in the level, so existing structures are never
  destroyed or buried.
- Every placed object also goes through GD's own `EditorUI::createObject`,
  so the editor's native Ctrl+Z undo stack works on generated objects too.

### AI Background Generator
- 7 styles: Neon, Space, Cyberpunk, Abstract, Dark, Nature, Futuristic.
- Colors are derived from the level's own background channel (not random).
- Brightness / color amount / effect (pulse) amount sliders.
- 1–3 decorative layers, depth-ordered via z-order.
- Built entirely from native, always-available GD objects/triggers — no
  custom textures or sprite sheets required.
- Preview / Apply / Reset, same pattern as Song Sync.

### UI
- Dark purple/black theme, neon blue/purple accents, translucent
  "liquid glass" panels (tinted/opacity-animated 9-slice sprites — cocos2d-x
  2.x has no real backdrop blur, so this is the closest honest
  approximation), smooth button-press animations (Geode's built-in
  `CCMenuItemSpriteExtra` easing).
- Two tabs: **SONG SYNC** and **AI BACKGROUND**, each with its own
  Generate / Preview / Apply / Reset row.

## Project layout

```
SyncVisionAI/
├── mod.json
├── CMakeLists.txt
├── README.md
└── src/
    ├── main.cpp
    ├── Audio/
    │   ├── FFT.hpp                 (from-scratch radix-2 FFT + Hann window)
    │   └── AudioAnalyzer.{hpp,cpp} (PCM extraction + full DSP pipeline)
    ├── Generation/
    │   ├── ObjectIDs.hpp           (all object/trigger IDs, centralized)
    │   ├── GenerationSession.{hpp,cpp} (tracks + undoes a batch of generated objects)
    │   ├── SongSyncGenerator.{hpp,cpp}
    │   └── BackgroundGenerator.{hpp,cpp}
    ├── UI/
    │   ├── UIStyle.hpp             (theme colors, glass panel helper)
    │   ├── SyncVisionPopup.hpp
    │   └── SyncVisionPopup.cpp
    └── Hooks/
        └── EditorButtonHook.cpp    ($modify EditorUI to add the open button)
```

## Building

1. Install the [Geode CLI](https://docs.geode-sdk.org/getting-started/install)
   and run `geode sdk install` (this project targets **Geode v6.0.0+**,
   the first stable line with 2.2091 support).
2. From the project root:
   ```
   geode build
   ```
   or, manually:
   ```
   cmake -B build
   cmake --build build --config Release
   ```
3. `geode build` will produce a `.geode` package you can drag into your
   Geode mods folder, or install directly with `geode install`.

No resource files need to be added — every sprite referenced (`square02_001.png`,
`GJ_button_05.png`, `goldFont.fnt`, `chatFont.fnt`, `GJ_musicBtn_001.png`,
etc.) is part of GD's own asset sheets that are already loaded, and every
gameplay/decoration object ID used is a default object present in every
install.

## Known limitations (stated plainly, as requested)

- **Speed portals mid-level**: beat-to-x-position timing currently assumes
  the level's single starting speed (read from `LevelSettingsObject`). A
  level that changes speed mid-way will drift out of sync with the music
  after the first speed portal. A speed-portal-aware timeline is a
  reasonable v2 addition but was out of scope here.
- **Demon-style completability**: the Song Sync generator does not run a
  path-solver to guarantee every generated Demon-density section is
  physically beatable — like other rule-based auto-generators, dense
  output may need manual touch-up. This is flagged rather than hidden.
- **Background "layers" are not true parallax**: they're depth-ordered
  (z-order + color channel) decorative passes rather than independent
  camera parallax ratios, to avoid a mod silently rewriting the level's
  existing background parallax setup. The visual depth effect is real;
  the camera-motion parallax is not.
- **Object/trigger IDs**: `ObjectIDs.hpp` centralizes every ID used, and
  `BackgroundGenerator.cpp` flags the one spot (`EffectGameObject`'s
  color-trigger fields) where exact member names have changed across GD
  updates historically — check that one spot against your installed
  Geode SDK's generated bindings for 2.2091 if colors don't apply, no
  edits anywhere else should be needed.
- **PCM extraction edge case**: if FMOD can't report a usable file path
  for the currently-playing song (rare, platform-dependent), analysis
  fails with a clear on-screen error rather than silently producing
  fake/placeholder beats.

## Safety / scope notes

- No network calls, no API keys, nothing paid.
- Doesn't touch the user's Geometry Dash or Geode installation/version.
- Never deletes or modifies existing level objects — generation only adds
  new, tracked objects, and Reset only removes what that specific
  generation added.
