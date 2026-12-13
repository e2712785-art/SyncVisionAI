#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include "../Audio/AudioAnalyzer.hpp"
#include "../Generation/SongSyncGenerator.hpp"
#include "../Generation/BackgroundGenerator.hpp"

class LevelEditorLayer;

namespace syncvision::ui {

class SyncVisionPopup : public geode::Popup {
public:
    static SyncVisionPopup* create(LevelEditorLayer* editorLayer);

protected:
    bool init(LevelEditorLayer* editorLayer);

    // Tabs
    void switchTab(int tabIndex);
    void switchTabFromButton(cocos2d::CCObject* sender);
    cocos2d::CCNode* buildSongSyncTab(const cocos2d::CCSize& contentSize);
    cocos2d::CCNode* buildBackgroundTab(const cocos2d::CCSize& contentSize);

    // Song Sync actions
    void onPickSyncStyle(cocos2d::CCObject* sender);
    void onSyncIntensitySlider(cocos2d::CCObject* sender);
    void onGenerateSongSync(cocos2d::CCObject* sender);
    void onPreviewToggleSongSync(cocos2d::CCObject* sender);
    void onApplySongSync(cocos2d::CCObject* sender);
    void onResetSongSync(cocos2d::CCObject* sender);

    // Background actions
    void onPickBackgroundStyle(cocos2d::CCObject* sender);
    void onBrightnessSlider(cocos2d::CCObject* sender);
    void onColorAmountSlider(cocos2d::CCObject* sender);
    void onEffectAmountSlider(cocos2d::CCObject* sender);
    void onLayerStepper(cocos2d::CCObject* sender);
    void onGenerateBackground(cocos2d::CCObject* sender);
    void onPreviewToggleBackground(cocos2d::CCObject* sender);
    void onApplyBackground(cocos2d::CCObject* sender);
    void onResetBackground(cocos2d::CCObject* sender);

    void refreshStatusLabel();
    void highlightSelectedStyleButton(cocos2d::CCMenu* menu, int selectedIndex);

private:
    LevelEditorLayer* m_editorLayer = nullptr;

    cocos2d::CCNode* m_songSyncLayer = nullptr;
    cocos2d::CCNode* m_backgroundLayer = nullptr;
    CCMenuItemSpriteExtra* m_tabSongSyncBtn = nullptr;
    CCMenuItemSpriteExtra* m_tabBackgroundBtn = nullptr;

    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    cocos2d::CCLabelBMFont* m_syncIntensityLabel = nullptr;

    // Song Sync state
    syncvision::gen::SyncStyle m_syncStyle = syncvision::gen::SyncStyle::Normal;
    float m_syncIntensity = 0.5f;
    syncvision::audio::AnalysisResult m_lastAnalysis;
    syncvision::gen::GenerationSession m_syncSession;
    bool m_syncIsPreview = false;
    bool m_analyzing = false;
    cocos2d::CCMenu* m_syncStyleMenu = nullptr;

    // Background state
    syncvision::gen::BackgroundStyle m_bgStyle = syncvision::gen::BackgroundStyle::Neon;
    float m_bgBrightness = 0.6f;
    float m_bgColorAmount = 0.6f;
    float m_bgEffectAmount = 0.5f;
    int m_bgLayers = 2;
    syncvision::gen::GenerationSession m_bgSession;
    bool m_bgIsPreview = false;
    cocos2d::CCMenu* m_bgStyleMenu = nullptr;
    cocos2d::CCLabelBMFont* m_bgLayersLabel = nullptr;
};

}
