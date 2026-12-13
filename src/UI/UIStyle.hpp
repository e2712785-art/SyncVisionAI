#pragma once

#include <Geode/Geode.hpp>

namespace syncvision::ui {

// Dark purple/black theme with neon blue/purple accents, used consistently
// across the popup so both tabs feel like one coherent panel.
namespace colors {
    constexpr cocos2d::ccColor4B kPanelDark{16, 8, 26, 235};
    constexpr cocos2d::ccColor4B kPanelDarkEdge{6, 3, 12, 235};
    constexpr cocos2d::ccColor3B kGlassTint{70, 40, 120};
    constexpr cocos2d::ccColor3B kNeonPurple{168, 85, 247};
    constexpr cocos2d::ccColor3B kNeonBlue{56, 189, 248};
    constexpr cocos2d::ccColor3B kTextDim{190, 180, 210};
}

// A translucent, rounded, faintly-glowing panel -- our stand-in for "liquid
// glass" inside cocos2d-x 2.x, which has no real backdrop-blur. Built from
// GD's own existing 9-slice button-background sprite so no new textures
// are needed, tinted and made translucent, with a slow opacity breathing
// animation layered on top for the "glass catching light" feel.
inline cocos2d::CCNode* createGlassPanel(const cocos2d::CCSize& size) {
    auto* root = cocos2d::CCNode::create();
    root->setContentSize(size);
    root->setAnchorPoint({0.5f, 0.5f});

    auto* bg = cocos2d::extension::CCScale9Sprite::create("square02_001.png");
    bg->setContentSize(size);
    bg->setColor(colors::kGlassTint);
    bg->setOpacity(130);
    bg->setPosition({size.width / 2.f, size.height / 2.f});
    root->addChild(bg, 0);

    auto* sheen = cocos2d::extension::CCScale9Sprite::create("square02_001.png");
    sheen->setContentSize(size);
    sheen->setColor({255, 255, 255});
    sheen->setOpacity(18);
    sheen->setPosition({size.width / 2.f, size.height / 2.f});
    sheen->runAction(cocos2d::CCRepeatForever::create(
        cocos2d::CCSequence::create(
            cocos2d::CCFadeTo::create(1.6f, 40),
            cocos2d::CCFadeTo::create(1.6f, 10),
            nullptr
        )
    ));
    root->addChild(sheen, 1);

    return root;
}

inline cocos2d::CCLabelBMFont* createTitleLabel(const std::string& text, float scale = 0.65f) {
    auto* label = cocos2d::CCLabelBMFont::create(text.c_str(), "goldFont.fnt");
    label->setScale(scale);
    label->setColor(colors::kNeonPurple);
    return label;
}

}
