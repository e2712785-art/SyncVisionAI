#include <Geode/Geode.hpp>

using namespace geode::prelude;

// SyncVision AI
// -------------
// All of the mod's actual behaviour (audio analysis, object generation,
// background generation, UI) lives in src/Audio, src/Generation, src/UI and
// src/Hooks. This file only needs to exist so the loader has a translation
// unit that pulls GEODE_API in and runs module-level setup; the $modify
// hook that injects our editor button (src/Hooks/EditorButtonHook.cpp)
// attaches itself automatically when the mod is loaded, nothing else is
// required here.

$on_mod(Loaded) {
    log::info("SyncVision AI loaded - open the level editor and look for the "
               "purple SyncVision button in the editor UI.");
}
