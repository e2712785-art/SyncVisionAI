#include "GenerationSession.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>

using namespace geode::prelude;

namespace syncvision::gen {

void GenerationSession::trackObject(GameObject* obj) {
    if (obj) m_objects.push_back(obj);
}

void GenerationSession::setPreviewOpacity(unsigned char opacity) {
    for (auto* obj : m_objects) {
        if (obj) obj->setOpacity(opacity);
    }
}

void GenerationSession::clearAndRemoveAll(LevelEditorLayer* editorLayer) {
    if (!editorLayer) {
        m_objects.clear();
        return;
    }

    for (auto* obj : m_objects) {
        if (!obj) continue;
        // removeObject() is GD's own editor-aware removal: it detaches the
        // object from the editor's object array/quad-tree bookkeeping as
        // well as from the node tree, so we don't leave the level in an
        // inconsistent state the way a raw removeFromParent() could.
        editorLayer->removeObject(obj, false);
    }
    m_objects.clear();
}

void GenerationSession::commit() {
    for (auto* obj : m_objects) {
        if (obj) obj->setOpacity(255);
    }
    m_objects.clear();
}

}
