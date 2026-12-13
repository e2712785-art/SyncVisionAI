#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>

#include "../UI/SyncVisionPopup.hpp"

using namespace geode::prelude;
using namespace syncvision::ui;

// Adds a single floating button to the editor that opens the SyncVision AI
// popup. We deliberately do NOT reach into EditorUI's private button-bar
// members (their exact names have shifted between Geode binding releases);
// instead we add our own small CCMenu as a direct child of the EditorUI
// layer, positioned in a corner that's clear of GD's own UI. This is the
// same "float a button on top of the editor" approach many Geode editor
// mods use specifically because it's robust across binding changes.
class $modify(SyncVisionEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto* sprite = CircleButtonSprite::createWithSpriteFrameName(
            "GJ_musicBtn_001.png", 0.9f, CircleBaseColor::Purple, CircleBaseSize::Small
        );

        auto* button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(SyncVisionEditorUI::onOpenSyncVision));
        button->setID("syncvision-ai-open-button"_spr);

        auto* menu = CCMenu::create();
        menu->setID("syncvision-ai-menu"_spr);
        menu->addChild(button);
        menu->setPosition({winSize.width - 35.f, winSize.height - 100.f});
        menu->setZOrder(100);
        this->addChild(menu, 100);

        return true;
    }

    void onOpenSyncVision(CCObject*) {
        auto* editorLayer = LevelEditorLayer::get();
        if (!editorLayer) return;
        SyncVisionPopup::create(editorLayer)->show();
    }
};
