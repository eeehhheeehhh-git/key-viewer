#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <chrono>
#include <deque>

using namespace geode::prelude;

constexpr float BOX_SIZE = 32.f;       // key box size
constexpr float STEP = 35.f;       // box + gap
constexpr float BAR_H = 14.f;      // KPS / Total boxes
constexpr float KEYS_Y = BAR_H + 3.f;
constexpr float RAIN_SPEED = 120.f;
constexpr float RAIN_HEIGHT = 110.f;
constexpr size_t MAX_KEYS = 8;
constexpr int LEFT_MOUSE = -1;
constexpr int RIGHT_MOUSE = -2;

class KeyViewer : public CCNode {
    struct Key {
        int code;
        CCLabelBMFont* label;
        bool held = false;
    };
    struct Rain {
        size_t key;
        float bottom = 0.f;
        float top = 0.f;
        bool held = true;
    };

    std::vector<Key> m_keys;
    std::vector<Rain> m_rain;
    std::deque<std::chrono::steady_clock::time_point> m_presses;
    CCDrawNode* m_draw = nullptr;
    CCLabelBMFont* m_kps = nullptr;
    CCLabelBMFont* m_total = nullptr;
    int m_count = 0;
    ListenerHandle m_keyboard;
    ListenerHandle m_mouse;

    CCLabelBMFont* makeLabel(char const* text) {
        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.3f);
        this->addChild(label, 1);
        return label;
    }

    size_t addKey(int code, std::string const& name) {
        size_t i = m_keys.size();
        auto label = makeLabel(name.c_str());
        label->limitLabelWidth(BOX_SIZE - 6.f, 0.4f, 0.1f);
        label->setPosition({i * STEP + BOX_SIZE / 2, KEYS_Y + BOX_SIZE / 2});
        m_keys.push_back({code, label});
        this->layoutInfo();
        return i;
    }

    float totalWidth() {
        return std::max<size_t>(m_keys.size(), 4) * STEP - (STEP - BOX_SIZE);
    }

    void layoutInfo() {
        float half = (totalWidth() - 3.f) / 2;
        m_kps->setPosition({half / 2, BAR_H / 2});
        m_total->setPosition({half + 3.f + half / 2, BAR_H / 2});
    }

    void press(int code, std::string const& name, bool down) {
        size_t i = 0;
        while (i < m_keys.size() && m_keys[i].code != code) i++;
        if (i == m_keys.size()) {
            if (!down || i >= MAX_KEYS) return;
            i = addKey(code, name);
        }
        auto& key = m_keys[i];
        if (key.held == down) return;
        key.held = down;
        key.label->setColor(down ? ccColor3B{0, 0, 0} : ccColor3B{255, 255, 255});

        if (down) {
            m_count++;
            m_presses.push_back(std::chrono::steady_clock::now());
            m_rain.push_back({i});
        } else {
            for (auto& rain : m_rain) {
                if (rain.key == i) rain.held = false;
            }
        }
    }

    void box(float x, float y, float w, float h, bool filled) {
        float fill = filled ? 0.85f : 0.f;
        m_draw->drawRect(
            CCRect(x, y, w, h),
            {fill, fill, fill, filled ? 0.95f : 0.45f},
            0.6f,
            {1.f, 1.f, 1.f, 0.9f}
        );
    }

    void update(float dt) override {
        auto now = std::chrono::steady_clock::now();
        while (!m_presses.empty() && now - m_presses.front() > std::chrono::seconds(1)) {
            m_presses.pop_front();
        }
        m_kps->setString(fmt::format("KPS {}", m_presses.size()).c_str());
        m_total->setString(fmt::format("Total {}", m_count).c_str());

        m_draw->clear();

        // rain rising from the keys
        for (auto& rain : m_rain) {
            rain.top += RAIN_SPEED * dt;
            if (!rain.held) rain.bottom += RAIN_SPEED * dt;
            float top = std::min(rain.top, RAIN_HEIGHT);
            if (top > rain.bottom) {
                m_draw->drawRect(
                    CCRect(rain.key * STEP + 2.f, KEYS_Y + BOX_SIZE + rain.bottom, BOX_SIZE - 4.f, top - rain.bottom),
                    {0.85f, 0.85f, 0.85f, 0.9f}, 0.f, {0.f, 0.f, 0.f, 0.f}
                );
            }
        }
        std::erase_if(m_rain, [](Rain const& r) { return r.bottom >= RAIN_HEIGHT; });

        for (size_t i = 0; i < m_keys.size(); i++) {
            box(i * STEP, KEYS_Y, BOX_SIZE, BOX_SIZE, m_keys[i].held);
        }
        float half = (totalWidth() - 3.f) / 2;
        box(0.f, 0.f, half, BAR_H, false);
        box(half + 3.f, 0.f, half, BAR_H, false);
    }

    bool setup() {
        if (!CCNode::init()) return false;
        m_draw = CCDrawNode::create();
        m_draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        this->addChild(m_draw);
        m_kps = makeLabel("KPS 0");
        m_total = makeLabel("Total 0");

        // keys shown from the start; others appear when first pressed
        for (auto key : {KEY_Space, KEY_W, KEY_Up}) {
            addKey(key, Keybind(key, KeyboardModifier::None).toString());
        }
        addKey(LEFT_MOUSE, "LMB");

        m_keyboard = KeyboardInputEvent().listen([this](KeyboardInputData& data) {
            if (data.key != KEY_Escape && data.action != KeyboardInputData::Action::Repeat) {
                this->press(
                    static_cast<int>(data.key),
                    Keybind(data.key, KeyboardModifier::None).toString(),
                    data.action == KeyboardInputData::Action::Press
                );
            }
            return ListenerResult::Propagate;
        });

        m_mouse = MouseInputEvent().listen([this](MouseInputData& data) {
            bool down = data.action == MouseInputData::Action::Press;
            if (data.button == MouseInputData::Button::Left) {
                this->press(LEFT_MOUSE, "LMB", down);
            } else if (data.button == MouseInputData::Button::Right) {
                this->press(RIGHT_MOUSE, "RMB", down);
            }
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
};
