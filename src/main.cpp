#include <Geode/Geode.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

static constexpr auto LIST_URL =
    "https://raw.githubusercontent.com/SempzeGD/demon-list/main/list.json";
static constexpr int PAGE_SIZE = 10;

static std::vector<int> s_ids;
static std::string s_query;
static int s_page = 0;
static bool s_showing = false;

static int rankOf(int id) {
    auto found = std::find(s_ids.begin(), s_ids.end(), id);
    return found == s_ids.end() ? 0 : static_cast<int>(found - s_ids.begin()) + 1;
}

static CCScene* makePage(int page) {
    s_page = page;
    s_query.clear();
    int end = std::min<int>(s_ids.size(), (page + 1) * PAGE_SIZE);
    for (int i = page * PAGE_SIZE; i < end; i++) {
        if (!s_query.empty()) s_query += ",";
        s_query += std::to_string(s_ids[i]);
    }
    auto search = GJSearchObject::create(SearchType::Type19, s_query);
    return LevelBrowserLayer::scene(search);
}

class $modify(DemonBrowserLayer, LevelBrowserLayer) {
    struct Fields {
        bool m_hasArrows = false;
    };

    void setupLevelBrowser(CCArray* items) {
        s_showing = m_searchObject && std::string(m_searchObject->m_searchQuery) == s_query
            && !s_query.empty();
        if (!s_showing || !items) {
            LevelBrowserLayer::setupLevelBrowser(items);
            return;
        }

        std::vector<GJGameLevel*> levels;
        for (auto level : CCArrayExt<GJGameLevel*>(items)) levels.push_back(level);
        std::sort(levels.begin(), levels.end(), [](GJGameLevel* a, GJGameLevel* b) {
            return rankOf(a->m_levelID.value()) < rankOf(b->m_levelID.value());
        });
        auto sorted = CCArray::create();
        for (auto level : levels) sorted->addObject(level);

        LevelBrowserLayer::setupLevelBrowser(sorted);
        this->addPageArrows();
    }

    void addPageArrows() {
        if (m_fields->m_hasArrows) return;
        m_fields->m_hasArrows = true;

        auto win = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        this->addChild(menu, 20);

        auto addArrow = [&](int page, float x, bool flip) {
            auto sprite = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
            sprite->setFlipX(flip);
            auto button = CCMenuItemExt::createSpriteExtra(sprite, [page](auto) {
                CCDirector::get()->replaceScene(makePage(page));
            });
            button->setPosition({ x, win.height / 2.f });
            menu->addChild(button);
        };

        if (s_page > 0) addArrow(s_page - 1, 25.f, false);
        if ((s_page + 1) * PAGE_SIZE < static_cast<int>(s_ids.size())) {
            addArrow(s_page + 1, win.width - 25.f, true);
        }
    }
};

class $modify(LevelCell) {
    void loadFromLevel(GJGameLevel* level) {
        LevelCell::loadFromLevel(level);
        if (!s_showing || !level) return;

        int rank = rankOf(level->m_levelID.value());
        if (rank == 0) return;

        auto label = CCLabelBMFont::create(fmt::format("TOP {}", rank).c_str(), "goldFont.fnt");
        label->setAnchorPoint({ 1.f, 1.f });
        label->setScale(.5f);
        label->setPosition({ 351.f, m_height - 3.f });
        m_mainLayer->addChild(label, 20);
    }
};

class $modify(DemonSearchLayer, LevelSearchLayer) {
    struct Fields {
        async::TaskHolder<web::WebResponse> m_request;
    };

    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        s_showing = false;

        auto menu = this->getChildByID("other-filter-menu");
        if (!menu) return true;

        auto icon = CCSprite::create("nldl.png"_spr);
        icon->setScale(47.f / icon->getContentSize().width);

        auto button = CCMenuItemExt::createSpriteExtra(
            icon,
            [this](auto) { this->openList(); }
        );
        button->setID("demon-list-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
        return true;
    }

    void openList() {
        Notification::create("Loading list...", NotificationIcon::Loading, .7f)->show();
        m_fields->m_request.spawn(web::WebRequest().get(LIST_URL), [](web::WebResponse response) {
            auto json = response.json();
            if (!response.ok() || !json) {
                Notification::create("Could not load the list", NotificationIcon::Error)->show();
                return;
            }
            s_ids.clear();
            for (auto const& level : json.unwrap()) {
                int id = static_cast<int>(level["id"].asInt().unwrapOr(0));
                if (id > 0) s_ids.push_back(id);
            }
            if (s_ids.empty()) return;
            CCDirector::get()->pushScene(CCTransitionFade::create(.5f, makePage(0)));
        });
    }
};
