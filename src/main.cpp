#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <chrono>
#include <deque>
#include <set>

using namespace geode::prelude;

constexpr float BOX = 26.f;        // button size
constexpr float BAR_W = 56.f;      // KPS / Total width
constexpr float BAR_H = 11.f;
constexpr float BOX_X = (BAR_W - BOX) / 2;
constexpr float BOX_Y = BAR_H * 2 + 6.f;
constexpr float RAIN_SPEED = 120.f;
constexpr float RAIN_HEIGHT = 90.f;

class KeyViewer : public CCNode {
    struct Rain {
        float bottom = 0.f;
        float top = 0.f;
        bool held = true;
    };

    std::set<int> m_held; // every game button currently down
    std::vector<Rain> m_rain;
    std::deque<std::chrono::steady_clock::time_point> m_presses;
    CCDrawNode* m_draw = nullptr;
    CCLabelBMFont* m_kps = nullptr;
    CCLabelBMFont* m_total = nullptr;
    int m_count = 0;
    std::set<int> m_physical; // keys and mouse buttons seen going down
    ListenerHandle m_keyboard;
    ListenerHandle m_mouse;

    // backup for a release the game ignores, e.g. a hold from before the start
    void physical(int code, bool down) {
        if (down) {
            m_physical.insert(code);
            return;
        }
        m_physical.erase(code);
        if (m_physical.empty()) this->releaseAll();
    }

    CCLabelBMFont* makeLabel(float y) {
        auto label = CCLabelBMFont::create("0", "bigFont.fnt");
        label->setScale(0.25f);
        label->setPosition({BAR_W / 2, y});
        this->addChild(label, 1);
        return label;
    }

public:
    // releases everything, used when the level restarts
    void releaseAll() {
        m_held.clear();
        for (auto& rain : m_rain) rain.held = false;
    }

    // a new attempt starts from zero
    void resetCount() {
        m_count = 0;
        m_presses.clear();
        m_rain.clear();
    }

    void press(int code, bool down) {
        if (down) {
            if (!m_held.insert(code).second) return;
            m_count++;
            m_presses.push_back(std::chrono::steady_clock::now());
            if (m_held.size() == 1) m_rain.push_back({});
        } else {
            if (!m_held.erase(code) || !m_held.empty()) return;
            for (auto& rain : m_rain) rain.held = false;
        }
    }

private:
    static bool isHolding(PlayerObject* player, int button) {
        if (!player) return false;
        auto it = player->m_holdingButtons.find(button);
        return it != player->m_holdingButtons.end() && it->second;
    }

    // the game doesn't always report a release, so ask the players directly
    void dropReleased() {
        auto game = PlayLayer::get();
        if (!game || m_held.empty()) return;
        std::erase_if(m_held, [game](int code) {
            return !isHolding(game->m_player1, code / 2) && !isHolding(game->m_player2, code / 2);
        });
        if (m_held.empty()) {
            for (auto& rain : m_rain) rain.held = false;
        }
    }

    void rect(float x, float y, float w, float h, float shade, float alpha, float border) {
        m_draw->drawRect(
            CCRect(x, y, w, h),
            {shade, shade, shade, alpha},
            border,
            {1.f, 1.f, 1.f, 0.9f}
        );
    }

    void arrow(float shade) {
        float cx = BOX_X + BOX / 2;
        float cy = BOX_Y + BOX / 2;
        ccColor4F color = {shade, shade, shade, 1.f};
        CCPoint head[3] = {{cx - 7.f, cy}, {cx + 7.f, cy}, {cx, cy + 8.f}};
        m_draw->drawPolygon(head, 3, color, 0.f, color);
        m_draw->drawRect(CCRect(cx - 2.5f, cy - 8.f, 5.f, 8.f), color, 0.f, color);
    }

    void update(float dt) override {
        this->dropReleased();
        auto now = std::chrono::steady_clock::now();
        while (!m_presses.empty() && now - m_presses.front() > std::chrono::seconds(1)) {
            m_presses.pop_front();
        }
        m_kps->setString(fmt::format("KPS {}", m_presses.size()).c_str());
        m_total->setString(fmt::format("Total {}", m_count).c_str());

        m_draw->clear();

        for (auto& rain : m_rain) {
            rain.top += RAIN_SPEED * dt;
            if (!rain.held) rain.bottom += RAIN_SPEED * dt;
            float top = std::min(rain.top, RAIN_HEIGHT);
            if (top > rain.bottom) {
                rect(BOX_X + 2.f, BOX_Y + BOX + rain.bottom, BOX - 4.f, top - rain.bottom, 0.85f, 0.9f, 0.f);
            }
        }
        std::erase_if(m_rain, [](Rain const& r) { return r.bottom >= RAIN_HEIGHT; });

        bool lit = !m_held.empty();
        rect(BOX_X, BOX_Y, BOX, BOX, lit ? 0.9f : 0.f, lit ? 0.95f : 0.45f, 0.6f);
        arrow(lit ? 0.f : 1.f);
        rect(0.f, BAR_H + 2.f, BAR_W, BAR_H, 0.f, 0.45f, 0.6f);
        rect(0.f, 0.f, BAR_W, BAR_H, 0.f, 0.45f, 0.6f);
    }

    bool setup() {
        if (!CCNode::init()) return false;
        m_draw = CCDrawNode::create();
        m_draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        this->addChild(m_draw);
        m_kps = makeLabel(BAR_H * 1.5f + 2.f);
        m_total = makeLabel(BAR_H / 2);

        // these only ever release the button, they never count a click
        m_keyboard = KeyboardInputEvent().listen([this](KeyboardInputData& data) {
            if (data.action != KeyboardInputData::Action::Repeat) {
                this->physical(static_cast<int>(data.key), data.action == KeyboardInputData::Action::Press);
            }
            return ListenerResult::Propagate;
        });
        m_mouse = MouseInputEvent().listen([this](MouseInputData& data) {
            this->physical(-1 - static_cast<int>(data.button), data.action == MouseInputData::Action::Press);
            return ListenerResult::Propagate;
        });

        this->scheduleUpdate();
        return true;
    }

public:
    static KeyViewer* create() {
        auto node = new KeyViewer();
        if (node->setup()) {
            node->autorelease();
            return node;
        }
        delete node;
        return nullptr;
    }
};

class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        auto viewer = KeyViewer::create();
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

    void pauseGame(bool unfocused) {
        if (m_uiLayer) {
            if (auto node = m_uiLayer->getChildByID("viewer"_spr)) {
                static_cast<KeyViewer*>(node)->releaseAll();
            }
        }
        PlayLayer::pauseGame(unfocused);
    }

    void resetLevel() {
        // reset first, so a click made as the new attempt starts still counts
        if (m_uiLayer) {
            if (auto node = m_uiLayer->getChildByID("viewer"_spr)) {
                auto viewer = static_cast<KeyViewer*>(node);
                viewer->releaseAll();
                viewer->resetCount();
            }
        }
        PlayLayer::resetLevel();
    }
};

// every click the game receives goes through here: yours or a bot's
class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (!m_uiLayer) return;
        if (auto node = m_uiLayer->getChildByID("viewer"_spr)) {
            // a different number for each button of each player
            static_cast<KeyViewer*>(node)->press(button * 2 + (isPlayer1 ? 0 : 1), down);
        }
    }
};
