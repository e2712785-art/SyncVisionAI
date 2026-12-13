#pragma once

#include <vector>

namespace cocos2d { class CCNode; }
class GameObject;
class LevelEditorLayer;

namespace syncvision::gen {

// Tracks exactly the objects a single SyncVision generation (song-sync OR
// background) has created in the editor, independent of GD's own
// undo/redo stack. This is what "Preview", "Apply" and "Reset" operate on:
//
//  - Preview:   objects exist in the editor layer already, but ghosted
//               (reduced opacity, no solid collision flag flipped on yet
//               for gameplay pieces) so the player can see the generated
//               layout without it being "real" yet.
//  - Apply:     the same objects are kept, opacity restored to normal --
//               nothing is re-created, so Apply is instant.
//  - Reset:     every tracked object is removed from the layer and
//               released. Existing level content the user built is never
//               touched because we only ever track pointers WE created.
//
// A regenerate (pressing Generate again after a previous Preview/Apply) is
// implemented as Reset-then-generate-again, so only this generator's own
// output is ever cleared, not the rest of the level.
class GenerationSession {
public:
    void trackObject(GameObject* obj);
    void setPreviewOpacity(unsigned char opacity);
    void clearAndRemoveAll(LevelEditorLayer* editorLayer);
    void commit(); // restores full opacity, keeps objects, clears tracking so a future Reset only affects a NEW generation
    bool isEmpty() const { return m_objects.empty(); }
    size_t count() const { return m_objects.size(); }

private:
    std::vector<GameObject*> m_objects;
};

}
