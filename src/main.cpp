#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

class KeyViewer : public CCNode {
    CCLayerColor* m_boxes[3] = {};
    CCLabelBMFont* m_counter = nullptr;
    bool m_held[2][3] = {};
    int m_clicks = 0;

    void addKey(int i, char const* text, float x, float width) {
        auto box = CCLayerColor::create({0, 0, 0, 120}, width, 30.f);
        box->setPosition({x, 0.f});
        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.4f);
        label->setPosition({width / 2, 15.f});
        box->addChild(label);
        this->addChild(box);
        m_boxes[i] = box;
    }

    bool setup(bool platformer) {
        if (!CCNode::init()) return false;
        if (platformer) {
            addKey(1, "<", 0.f, 30.f);
            addKey(2, ">", 34.f, 30.f);
            addKey(0, "JUMP", 68.f, 60.f);
        } else {
            addKey(0, "JUMP", 0.f, 60.f);
        }
        m_counter = CCLabelBMFont::create("0", "bigFont.fnt");
        m_counter->setScale(0.35f);
        m_counter->setAnchorPoint({0.f, 0.f});
        m_counter->setPosition({0.f, 34.f});
        this->addChild(m_counter);
        return true;
    }

public:
    static KeyViewer* create(bool platformer) {
        auto node = new KeyViewer();
        if (node->setup(platformer)) {
            node->autorelease();
            return node;
        }
        delete node;
        return nullptr;
    }

    // button: 1 = jump, 2 = left, 3 = right
    void input(bool down, int button, bool player1) {
        if (button < 1 || button > 3) return;
        int i = button - 1;
        int p = player1 ? 0 : 1;
        if (down && !m_held[p][i] && i == 0) {
            m_counter->setString(fmt::format("{}", ++m_clicks).c_str());
        }
        m_held[p][i] = down;
        if (!m_boxes[i]) return;
        bool held = m_held[0][i] || m_held[1][i];
        m_boxes[i]->setColor(held ? ccColor3B{255, 255, 255} : ccColor3B{0, 0, 0});
        m_boxes[i]->setOpacity(held ? 200 : 120);
    }

    void resetCount() {
        m_clicks = 0;
        m_counter->setString("0");
    }
};

class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        auto viewer = KeyViewer::create(level->isPlatformer());
        if (!viewer) return true;
        auto mod = Mod::get();
        viewer->setID("viewer"_spr);
        viewer->setScale(static_cast<float>(mod->getSettingValue<double>("scale")));
        viewer->setPosition({
            static_cast<float>(mod->getSettingValue<double>("pos-x")),
            static_cast<float>(mod->getSettingValue<double>("pos-y"))
        });
        m_uiLayer->addChild(viewer, 100);
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (!m_uiLayer) return;
        if (auto node = m_uiLayer->getChildByID("viewer"_spr)) {
            static_cast<KeyViewer*>(node)->resetCount();
        }
    }
};

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (!m_uiLayer) return;
        if (auto node = m_uiLayer->getChildByID("viewer"_spr)) {
            static_cast<KeyViewer*>(node)->input(down, button, isPlayer1);
        }
    }
};
