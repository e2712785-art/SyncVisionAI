#include "SyncVisionPopup.hpp"
#include "UIStyle.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>

using namespace geode::prelude;
using namespace syncvision::audio;
using namespace syncvision::gen;

namespace syncvision::ui {

namespace {

constexpr float kPopupWidth = 440.f;
constexpr float kPopupHeight = 290.f;

CCMenuItemSpriteExtra* makeTextButton(
    const std::string& text,
    float width,
    const cocos2d::ccColor3B& tint,
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler selector
) {
    auto* sprite = ButtonSprite::create(text.c_str(), width, true, "goldFont.fnt", "GJ_button_05.png", 30.f, 0.8f);
    sprite->setColor(tint);
    return CCMenuItemSpriteExtra::create(sprite, target, selector);
}

}

SyncVisionPopup* SyncVisionPopup::create(LevelEditorLayer* editorLayer) {
    auto* ret = new SyncVisionPopup();
    if (ret && ret->init(editorLayer)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool SyncVisionPopup::init(LevelEditorLayer* editorLayer) {
    if (!Popup::init(kPopupWidth, kPopupHeight)) return false;
    m_editorLayer = editorLayer;
    this->setTitle("");  // we draw our own themed title instead of the default banner

    auto winSize = m_mainLayer->getContentSize();

    // --- Themed backdrop -------------------------------------------------
    auto* glass = createGlassPanel(winSize);
    glass->setPosition({winSize.width / 2.f, winSize.height / 2.f});
    m_mainLayer->addChild(glass, -1);

    auto* title = createTitleLabel("SyncVision AI", 0.72f);
    title->setPosition({winSize.width / 2.f, winSize.height - 20.f});
    m_mainLayer->addChild(title, 5);

    // --- Tab bar -----------------------------------------------------------
    auto* tabMenu = CCMenu::create();
    tabMenu->setPosition({0.f, 0.f});

    m_tabSongSyncBtn = makeTextButton("SONG SYNC", 150.f, colors::kNeonPurple, this,
        menu_selector(SyncVisionPopup::switchTabFromButton));
    m_tabSongSyncBtn->setTag(0);
    m_tabSongSyncBtn->setPosition({winSize.width / 2.f - 80.f, winSize.height - 48.f});

    m_tabBackgroundBtn = makeTextButton("AI BACKGROUND", 170.f, colors::kNeonBlue, this,
        menu_selector(SyncVisionPopup::switchTabFromButton));
    m_tabBackgroundBtn->setTag(1);
    m_tabBackgroundBtn->setPosition({winSize.width / 2.f + 95.f, winSize.height - 48.f});

    tabMenu->addChild(m_tabSongSyncBtn);
    tabMenu->addChild(m_tabBackgroundBtn);
    m_mainLayer->addChild(tabMenu, 5);

    // --- Status label --------------------------------------------------
    m_statusLabel = CCLabelBMFont::create("Open a level with music, then press Generate.", "chatFont.fnt");
    m_statusLabel->setScale(0.42f);
    m_statusLabel->setColor(colors::kTextDim);
    m_statusLabel->setPosition({winSize.width / 2.f, 20.f});
    m_mainLayer->addChild(m_statusLabel, 5);

    // --- Tabs ------------------------------------------------------------
    cocos2d::CCSize contentSize{winSize.width - 20.f, winSize.height - 95.f};
    m_songSyncLayer = buildSongSyncTab(contentSize);
    m_songSyncLayer->setPosition({10.f, 60.f});
    m_mainLayer->addChild(m_songSyncLayer, 4);

    m_backgroundLayer = buildBackgroundTab(contentSize);
    m_backgroundLayer->setPosition({10.f, 60.f});
    m_backgroundLayer->setVisible(false);
    m_mainLayer->addChild(m_backgroundLayer, 4);

    switchTab(0);
    return true;
}

// Geode's menu_selector needs a (CCObject*) signature; tab index comes from
// the button's own tag rather than a bound lambda capture, since
// CCMenuItemSpriteExtra callbacks don't carry extra context.
void SyncVisionPopup::switchTabFromButton(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    switchTab(item->getTag());
}

void SyncVisionPopup::switchTab(int tabIndex) {
    const bool songSyncActive = tabIndex == 0;
    m_songSyncLayer->setVisible(songSyncActive);
    m_backgroundLayer->setVisible(!songSyncActive);

    m_tabSongSyncBtn->setColor(songSyncActive ? colors::kNeonPurple : cocos2d::ccColor3B{90, 80, 100});
    m_tabBackgroundBtn->setColor(!songSyncActive ? colors::kNeonBlue : cocos2d::ccColor3B{80, 90, 100});

    refreshStatusLabel();
}

void SyncVisionPopup::highlightSelectedStyleButton(CCMenu* menu, int selectedIndex) {
    if (!menu || !menu->getChildren()) return;
    int i = 0;
    for (auto* item : CCArrayExt<CCMenuItemSpriteExtra*>(menu->getChildren())) {
        if (item) {
            item->setScale(i == selectedIndex ? 1.08f : 1.0f);
            item->setColor(i == selectedIndex ? colors::kNeonBlue : cocos2d::ccColor3B{150, 140, 170});
        }
        i++;
    }
}

// ---------------------------------------------------------------------
// SONG SYNC tab
// ---------------------------------------------------------------------
CCNode* SyncVisionPopup::buildSongSyncTab(const CCSize& size) {
    auto* layer = CCNode::create();
    layer->setContentSize(size);
    layer->setAnchorPoint({0.f, 0.f});

    static const char* kStyleNames[] = {"EASY", "NORMAL", "HARD", "DEMON", "RANDOM"};
    static const cocos2d::ccColor3B kStyleColors[] = {
        {0, 200, 120}, {90, 160, 255}, {255, 160, 40}, {230, 50, 90}, {180, 90, 255}
    };

    m_syncStyleMenu = CCMenu::create();
    m_syncStyleMenu->setPosition({size.width / 2.f, size.height - 20.f});
    for (int i = 0; i < 5; i++) {
        auto* btn = makeTextButton(kStyleNames[i], 72.f, kStyleColors[i], this,
            menu_selector(SyncVisionPopup::onPickSyncStyle));
        btn->setTag(i);
        btn->setPosition({(i - 2) * 78.f, 0.f});
        m_syncStyleMenu->addChild(btn);
    }
    layer->addChild(m_syncStyleMenu);
    highlightSelectedStyleButton(m_syncStyleMenu, 1); // default Normal

    auto* intensityLabel = CCLabelBMFont::create("SYNC INTENSITY", "chatFont.fnt");
    intensityLabel->setScale(0.4f);
    intensityLabel->setPosition({size.width / 2.f, size.height - 60.f});
    layer->addChild(intensityLabel);

    m_syncIntensityLabel = CCLabelBMFont::create("0.50", "chatFont.fnt");
    m_syncIntensityLabel->setScale(0.4f);
    m_syncIntensityLabel->setPosition({size.width / 2.f + 105.f, size.height - 78.f});
    layer->addChild(m_syncIntensityLabel);
    auto* intensityMenu = CCMenu::create();
    intensityMenu->setPosition({size.width / 2.f - 105.f, size.height - 78.f});
    auto* intensityDown = makeTextButton("-", 28.f, colors::kNeonPurple, this, menu_selector(SyncVisionPopup::onSyncIntensitySlider));
    intensityDown->setTag(-1); intensityDown->setPosition({-22.f, 0.f});
    auto* intensityUp = makeTextButton("+", 28.f, colors::kNeonPurple, this, menu_selector(SyncVisionPopup::onSyncIntensitySlider));
    intensityUp->setTag(1); intensityUp->setPosition({22.f, 0.f});
    intensityMenu->addChild(intensityDown); intensityMenu->addChild(intensityUp);
    layer->addChild(intensityMenu);

    auto* actionMenu = CCMenu::create();
    actionMenu->setPosition({size.width / 2.f, 16.f});
    const char* labels[] = {"Generate", "Preview", "Apply", "Reset"};
    cocos2d::SEL_MenuHandler sels[] = {
        menu_selector(SyncVisionPopup::onGenerateSongSync),
        menu_selector(SyncVisionPopup::onPreviewToggleSongSync),
        menu_selector(SyncVisionPopup::onApplySongSync),
        menu_selector(SyncVisionPopup::onResetSongSync)
    };
    for (int i = 0; i < 4; i++) {
        auto* btn = makeTextButton(labels[i], 95.f, colors::kNeonPurple, this, sels[i]);
        btn->setPosition({(i - 1.5f) * 100.f, 0.f});
        actionMenu->addChild(btn);
    }
    layer->addChild(actionMenu);

    return layer;
}

void SyncVisionPopup::onPickSyncStyle(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    const int tag = item->getTag();
    static const SyncStyle kStyles[] = {SyncStyle::Easy, SyncStyle::Normal, SyncStyle::Hard, SyncStyle::Demon, SyncStyle::Random};
    m_syncStyle = kStyles[std::clamp(tag, 0, 4)];
    highlightSelectedStyleButton(m_syncStyleMenu, tag);
}

void SyncVisionPopup::onSyncIntensitySlider(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    m_syncIntensity = std::clamp(m_syncIntensity + item->getTag() * 0.1f, 0.1f, 1.0f);
    if (m_syncIntensityLabel) m_syncIntensityLabel->setString(std::to_string(m_syncIntensity).substr(0, 4).c_str());
}

void SyncVisionPopup::onGenerateSongSync(CCObject*) {
    if (m_analyzing) return;
    m_analyzing = true;
    m_statusLabel->setString("Analyzing song... (reading real audio, this can take a moment)");

    // Clear whatever this tab generated before, so pressing Generate again
    // behaves like "regenerate", never stacking duplicate copies.
    m_syncSession.clearAndRemoveAll(m_editorLayer);
    m_syncIsPreview = false;

    runAsync(Mod::get()->getSettingValue<int64_t>("max-analysis-seconds"), [this](AnalysisResult result) {
        m_analyzing = false;
        m_lastAnalysis = result;

        if (!result.success) {
            m_statusLabel->setString(("Analysis failed: " + result.error).c_str());
            return;
        }

        if (Mod::get()->getSettingValue<bool>("show-debug-log")) {
            log::info("SyncVision AI: BPM={} beats={} sections={}",
                result.estimatedBPM, result.beatTimes.size(), result.sections.size());
        }

        SongSyncOptions options;
        options.style = m_syncStyle;
        options.intensity = m_syncIntensity;
        generateSongSync(m_editorLayer, m_lastAnalysis, options, m_syncSession, /*previewOnly*/ true);
        m_syncIsPreview = true;

        std::string msg = "BPM ~" + std::to_string(static_cast<int>(std::round(result.estimatedBPM))) +
            " | " + std::to_string(result.beatTimes.size()) + " beats | " +
            std::to_string(result.sections.size()) + " sections -- previewing " +
            std::to_string(m_syncSession.count()) + " objects.";
        m_statusLabel->setString(msg.c_str());
    });
}

void SyncVisionPopup::onPreviewToggleSongSync(CCObject*) {
    if (m_syncSession.isEmpty()) {
        m_statusLabel->setString("Nothing generated yet -- press Generate first.");
        return;
    }
    m_syncIsPreview = !m_syncIsPreview;
    m_syncSession.setPreviewOpacity(m_syncIsPreview ? 140 : 255);
    m_statusLabel->setString(m_syncIsPreview ? "Previewing (ghosted)." : "Preview off -- shown at full opacity.");
}

void SyncVisionPopup::onApplySongSync(CCObject*) {
    if (m_syncSession.isEmpty()) {
        m_statusLabel->setString("Nothing to apply yet -- press Generate first.");
        return;
    }
    m_syncSession.commit();
    m_syncIsPreview = false;
    m_statusLabel->setString("Applied. Objects are now a permanent part of the level (undo with Ctrl+Z if needed).");
}

void SyncVisionPopup::onResetSongSync(CCObject*) {
    m_syncSession.clearAndRemoveAll(m_editorLayer);
    m_syncIsPreview = false;
    m_statusLabel->setString("Reset -- generated song-sync objects removed.");
}

// ---------------------------------------------------------------------
// AI BACKGROUND tab
// ---------------------------------------------------------------------
CCNode* SyncVisionPopup::buildBackgroundTab(const CCSize& size) {
    auto* layer = CCNode::create();
    layer->setContentSize(size);
    layer->setAnchorPoint({0.f, 0.f});

    static const char* kStyleNames[] = {"NEON", "SPACE", "CYBERPUNK", "ABSTRACT", "DARK", "NATURE", "FUTURISTIC"};

    m_bgStyleMenu = CCMenu::create();
    m_bgStyleMenu->setPosition({size.width / 2.f, size.height - 16.f});
    for (int i = 0; i < 7; i++) {
        auto* btn = makeTextButton(kStyleNames[i], 78.f, colors::kNeonBlue, this,
            menu_selector(SyncVisionPopup::onPickBackgroundStyle));
        btn->setTag(i);
        const int row = i / 4;
        const int col = i % 4;
        btn->setPosition({(col - 1.5f) * 82.f, -row * 26.f});
        m_bgStyleMenu->addChild(btn);
    }
    layer->addChild(m_bgStyleMenu);
    highlightSelectedStyleButton(m_bgStyleMenu, 0); // default Neon

    struct AdjustDef { const char* label; float y; cocos2d::SEL_MenuHandler sel; };
    AdjustDef adjusters[] = {
        {"BRIGHTNESS", size.height - 95.f, menu_selector(SyncVisionPopup::onBrightnessSlider)},
        {"COLOR AMOUNT", size.height - 115.f, menu_selector(SyncVisionPopup::onColorAmountSlider)},
        {"EFFECT AMOUNT", size.height - 135.f, menu_selector(SyncVisionPopup::onEffectAmountSlider)}
    };
    for (auto& def : adjusters) {
        auto* label = CCLabelBMFont::create(def.label, "chatFont.fnt");
        label->setScale(0.35f);
        label->setPosition({size.width / 2.f - 120.f, def.y});
        label->setAnchorPoint({0.f, 0.5f});
        layer->addChild(label);
        auto* menu = CCMenu::create();
        menu->setPosition({size.width / 2.f + 95.f, def.y});
        auto* down = makeTextButton("-", 25.f, colors::kNeonBlue, this, def.sel);
        down->setTag(-1); down->setPosition({-20.f, 0.f});
        auto* up = makeTextButton("+", 25.f, colors::kNeonBlue, this, def.sel);
        up->setTag(1); up->setPosition({20.f, 0.f});
        menu->addChild(down); menu->addChild(up);
        layer->addChild(menu);
    }

    auto* layerLabel = CCLabelBMFont::create("LAYERS: 2", "chatFont.fnt");
    layerLabel->setScale(0.4f);
    layerLabel->setPosition({size.width / 2.f, size.height - 155.f});
    layer->addChild(layerLabel);
    m_bgLayersLabel = layerLabel;

    auto* stepperMenu = CCMenu::create();
    stepperMenu->setPosition({size.width / 2.f, size.height - 155.f});
    auto* minus = makeTextButton("-", 24.f, colors::kNeonBlue, this, menu_selector(SyncVisionPopup::onLayerStepper));
    minus->setTag(-1);
    minus->setPosition({-70.f, 0.f});
    auto* plus = makeTextButton("+", 24.f, colors::kNeonBlue, this, menu_selector(SyncVisionPopup::onLayerStepper));
    plus->setTag(1);
    plus->setPosition({70.f, 0.f});
    stepperMenu->addChild(minus);
    stepperMenu->addChild(plus);
    layer->addChild(stepperMenu);

    auto* actionMenu = CCMenu::create();
    actionMenu->setPosition({size.width / 2.f, 16.f});
    const char* labels[] = {"Generate", "Preview", "Apply", "Reset"};
    cocos2d::SEL_MenuHandler sels[] = {
        menu_selector(SyncVisionPopup::onGenerateBackground),
        menu_selector(SyncVisionPopup::onPreviewToggleBackground),
        menu_selector(SyncVisionPopup::onApplyBackground),
        menu_selector(SyncVisionPopup::onResetBackground)
    };
    for (int i = 0; i < 4; i++) {
        auto* btn = makeTextButton(labels[i], 95.f, colors::kNeonBlue, this, sels[i]);
        btn->setPosition({(i - 1.5f) * 100.f, 0.f});
        actionMenu->addChild(btn);
    }
    layer->addChild(actionMenu);

    return layer;
}

void SyncVisionPopup::onPickBackgroundStyle(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    const int tag = item->getTag();
    static const BackgroundStyle kStyles[] = {
        BackgroundStyle::Neon, BackgroundStyle::Space, BackgroundStyle::Cyberpunk, BackgroundStyle::Abstract,
        BackgroundStyle::Dark, BackgroundStyle::Nature, BackgroundStyle::Futuristic
    };
    m_bgStyle = kStyles[std::clamp(tag, 0, 6)];
    highlightSelectedStyleButton(m_bgStyleMenu, tag);
}

void SyncVisionPopup::onBrightnessSlider(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    m_bgBrightness = std::clamp(m_bgBrightness + item->getTag() * 0.1f, 0.f, 1.f);
}
void SyncVisionPopup::onColorAmountSlider(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    m_bgColorAmount = std::clamp(m_bgColorAmount + item->getTag() * 0.1f, 0.f, 1.f);
}
void SyncVisionPopup::onEffectAmountSlider(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    m_bgEffectAmount = std::clamp(m_bgEffectAmount + item->getTag() * 0.1f, 0.f, 1.f);
}

void SyncVisionPopup::onLayerStepper(CCObject* sender) {
    auto* item = static_cast<CCMenuItemSpriteExtra*>(sender);
    m_bgLayers = std::clamp(m_bgLayers + item->getTag(), 1, 3);
    m_bgLayersLabel->setString(("LAYERS: " + std::to_string(m_bgLayers)).c_str());
}

void SyncVisionPopup::onGenerateBackground(CCObject*) {
    m_bgSession.clearAndRemoveAll(m_editorLayer);

    BackgroundOptions options;
    options.style = m_bgStyle;
    options.brightness = m_bgBrightness;
    options.colorAmount = m_bgColorAmount;
    options.effectAmount = m_bgEffectAmount;
    options.layers = m_bgLayers;

    generateBackground(m_editorLayer, options, m_bgSession, /*previewOnly*/ true);
    m_bgIsPreview = true;

    m_statusLabel->setString(("Previewing background -- " + std::to_string(m_bgSession.count()) + " decorative objects.").c_str());
}

void SyncVisionPopup::onPreviewToggleBackground(CCObject*) {
    if (m_bgSession.isEmpty()) {
        m_statusLabel->setString("Nothing generated yet -- press Generate first.");
        return;
    }
    m_bgIsPreview = !m_bgIsPreview;
    m_bgSession.setPreviewOpacity(m_bgIsPreview ? 110 : 255);
    m_statusLabel->setString(m_bgIsPreview ? "Previewing background (ghosted)." : "Preview off.");
}

void SyncVisionPopup::onApplyBackground(CCObject*) {
    if (m_bgSession.isEmpty()) {
        m_statusLabel->setString("Nothing to apply yet -- press Generate first.");
        return;
    }
    m_bgSession.commit();
    m_bgIsPreview = false;
    m_statusLabel->setString("Background applied.");
}

void SyncVisionPopup::onResetBackground(CCObject*) {
    m_bgSession.clearAndRemoveAll(m_editorLayer);
    m_bgIsPreview = false;
    m_statusLabel->setString("Reset -- generated background objects removed.");
}

void SyncVisionPopup::refreshStatusLabel() {
    // Left as the last status message from whichever tab is active; tabs
    // intentionally share one status label so switching tabs doesn't lose
    // context of what just happened.
}

}
