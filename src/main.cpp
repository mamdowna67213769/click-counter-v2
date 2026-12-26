#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <chrono>
#include <deque>

using namespace geode::prelude;

using Clock = std::chrono::steady_clock;

static constexpr auto TOTAL_KEY = "total-clicks";

// Name under which a level's click count is saved.
// Levels made in the editor have no ID of their own, so they go by name.
static std::string levelKey(GJGameLevel* level) {
    if (level->m_levelType == GJLevelType::Editor) {
        return fmt::format("editor-{}", level->m_levelName);
    }
    return fmt::format("level-{}", level->m_levelID.value());
}

class $modify(ClickPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* m_label = nullptr;
        std::deque<Clock::time_point> m_recentClicks; // clicks from the last second
        std::string m_levelKey;
        int m_attemptClicks = 0;
        int m_levelClicks = 0;
        int m_totalClicks = 0;
        int m_peakCps = 0;
        bool m_resetting = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        m_fields->m_levelKey = levelKey(level);
        m_fields->m_levelClicks = Mod::get()->getSavedValue<int>(m_fields->m_levelKey);
        m_fields->m_totalClicks = Mod::get()->getSavedValue<int>(TOTAL_KEY);

        this->createClickLabel();
        this->schedule(schedule_selector(ClickPlayLayer::updateCps));
        return true;
    }

    void createClickLabel() {
        auto mod = Mod::get();
        auto position = mod->getSettingValue<std::string>("position");
        bool top = position.starts_with("Top");
        bool right = position.ends_with("Right");

        auto label = CCLabelBMFont::create("", "bigFont.fnt");
        label->setID("click-counter"_spr);
        label->setAnchorPoint({ right ? 1.f : 0.f, top ? 1.f : 0.f });
        label->setAlignment(right ? kCCTextAlignmentRight : kCCTextAlignmentLeft);
        label->setScale(static_cast<float>(mod->getSettingValue<double>("scale")));
        label->setOpacity(static_cast<GLubyte>(mod->getSettingValue<int64_t>("opacity") * 255 / 100));

        auto winSize = CCDirector::get()->getWinSize();
        float x = right ? winSize.width - 5.f : 5.f;
        float y = top ? winSize.height - 5.f : 5.f;
        if (top && right) x -= 40.f; // leave room for the pause button
        label->setPosition({ x, y });

        m_uiLayer->addChild(label, 100);
        m_fields->m_label = label;
        this->updateClickLabel();
    }

    void updateClickLabel() {
        auto label = m_fields->m_label;
        if (!label) return;

        std::string text;
        auto addLine = [&text](std::string const& line) {
            if (!text.empty()) text += '\n';
            text += line;
        };

        auto mod = Mod::get();
        if (mod->getSettingValue<bool>("show-attempt")) {
            addLine(fmt::format("Attempt: {}", m_fields->m_attemptClicks));
        }
        if (mod->getSettingValue<bool>("show-level")) {
            addLine(fmt::format("Level: {}", m_fields->m_levelClicks));
        }
        if (mod->getSettingValue<bool>("show-total")) {
            addLine(fmt::format("Total: {}", m_fields->m_totalClicks));
        }
        if (mod->getSettingValue<bool>("show-cps")) {
            addLine(fmt::format("CPS: {} (max {})", m_fields->m_recentClicks.size(), m_fields->m_peakCps));
        }
        label->setString(text.c_str());
    }

    void countClick() {
        // Skip presses that can't do anything: during a respawn, while dead, after the finish.
        if (m_fields->m_levelKey.empty() || m_fields->m_resetting) return;
        if (m_hasCompletedLevel || (m_player1 && m_player1->m_isDead)) return;

        m_fields->m_attemptClicks++;
        m_fields->m_levelClicks++;
        m_fields->m_totalClicks++;
        Mod::get()->setSavedValue<int>(m_fields->m_levelKey, m_fields->m_levelClicks);
        Mod::get()->setSavedValue<int>(TOTAL_KEY, m_fields->m_totalClicks);

        this->forgetOldClicks();
        m_fields->m_recentClicks.push_back(Clock::now());
        m_fields->m_peakCps = std::max(m_fields->m_peakCps, static_cast<int>(m_fields->m_recentClicks.size()));

        this->updateClickLabel();
    }

    // Drops clicks older than one second. Returns true if any were dropped.
    bool forgetOldClicks() {
        auto& clicks = m_fields->m_recentClicks;
        auto cutoff = Clock::now() - std::chrono::seconds(1);
        bool dropped = false;
        while (!clicks.empty() && clicks.front() <= cutoff) {
            clicks.pop_front();
            dropped = true;
        }
        return dropped;
    }

    void updateCps(float) {
        if (this->forgetOldClicks()) this->updateClickLabel();
    }

    void resetLevel() {
        m_fields->m_resetting = true;
        PlayLayer::resetLevel();
        m_fields->m_resetting = false;

        m_fields->m_attemptClicks = 0;
        m_fields->m_peakCps = 0;
        m_fields->m_recentClicks.clear();
        this->updateClickLabel();
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        if (!Mod::get()->getSettingValue<bool>("show-summary")) return;

        auto text = fmt::format(
            "Clicks {}: {} (level total: {})",
            m_isPracticeMode ? "since checkpoint" : "this attempt",
            m_fields->m_attemptClicks,
            m_fields->m_levelClicks
        );
        Notification::create(text, NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
    }

    void onQuit() {
        // Write the counts to disk now, so a later crash doesn't lose them.
        if (auto result = Mod::get()->saveData(); result.isErr()) {
            log::warn("Couldn't save click counts: {}", result.unwrapErr());
        }
        PlayLayer::onQuit();
    }
};

class $modify(ClickGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        auto playLayer = PlayLayer::get();
        // Count presses (not releases), in levels only (not the editor).
        if (down && playLayer && static_cast<GJBaseGameLayer*>(playLayer) == this) {
            bool isJump = button == static_cast<int>(PlayerButton::Jump);
            if (isJump || Mod::get()->getSettingValue<bool>("count-movement")) {
                static_cast<ClickPlayLayer*>(playLayer)->countClick();
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};
