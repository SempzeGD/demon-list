#include <Geode/Geode.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/ui/TextInput.hpp>

using namespace geode::prelude;

static constexpr auto LIST_URL =
    "https://raw.githubusercontent.com/SempzeGD/demon-list/main/list.json";
static constexpr int PAGE_SIZE = 10;

static std::vector<int> s_ids;
static std::vector<int> s_visible;
static std::map<int, std::string> s_names;
static std::map<int, int> s_ratings;
static std::string s_search;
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
    int end = std::min<int>(s_visible.size(), (page + 1) * PAGE_SIZE);
    for (int i = page * PAGE_SIZE; i < end; i++) {
        if (!s_query.empty()) s_query += ",";
        s_query += std::to_string(s_visible[i]);
    }
    auto search = GJSearchObject::create(SearchType::Type19, s_query);
    return LevelBrowserLayer::scene(search);
}

static void loadList() {
    static auto* request = new async::TaskHolder<web::WebResponse>();
    Notification::create("Loading list...", NotificationIcon::Loading, .7f)->show();

    request->spawn(web::WebRequest().get(LIST_URL), [](web::WebResponse response) {
        auto json = response.json();
        if (!response.ok() || !json) {
            Notification::create("Could not load the list", NotificationIcon::Error)->show();
            return;
        }
        std::vector<int> ids;
        std::map<int, std::string> names;
        std::map<int, int> ratings;
        auto list = json.unwrap();
        for (auto const& level : list) {
            bool isArray = level.isArray();
            int id = static_cast<int>((isArray ? level[1] : level["id"]).asInt().unwrapOr(0));
            if (id <= 0) continue;
            ids.push_back(id);
            names[id] = (isArray ? level[0] : level["name"]).asString().unwrapOr("");
            ratings[id] = static_cast<int>(
                (isArray ? level[2] : level["rating"]).asInt().unwrapOr(0)
            );
        }
        if (ids.empty()) {
            Notification::create("The list is empty", NotificationIcon::Warning)->show();
            return;
        }
        s_ids = ids;
        s_visible = ids;
        s_names = names;
        s_ratings = ratings;
        s_search.clear();

        auto scene = CCTransitionFade::create(.5f, makePage(0));
        CCDirector::get()->pushScene(scene);
    });
}

static bool applySearch(std::string const& text) {
    auto wanted = string::toLower(text);
    std::vector<int> result;
    for (int id : s_ids) {
        if (string::toLower(s_names[id]).find(wanted) != std::string::npos) {
            result.push_back(id);
        }
    }
    if (result.empty()) return false;
    s_search = text;
    s_visible = result;
    return true;
}

static CCScale9Sprite* panel(CCSize size, ccColor3B color) {
    auto sprite = CCScale9Sprite::create("square02b_001.png");
    sprite->setContentSize(size);
    sprite->setColor(color);
    return sprite;
}

static GJDifficultySprite* findDifficulty(CCNode* node) {
    for (auto child : node->getChildrenExt<CCNode>()) {
        if (auto sprite = typeinfo_cast<GJDifficultySprite*>(child)) return sprite;
        if (auto sprite = findDifficulty(child)) return sprite;
    }
    return nullptr;
}

class $modify(DemonBrowserLayer, LevelBrowserLayer) {
    struct Fields {
        bool m_hasArrows = false;
    };

    bool init(GJSearchObject* object) {
        // cached pages build their rows already inside init, so set this first
        s_showing = object && !s_query.empty()
            && std::string(object->m_searchQuery) == s_query;
        if (!LevelBrowserLayer::init(object)) return false;
        if (s_showing) this->decorateLater();
        return true;
    }

    void decorateLater() {
        // next frame, when the whole layer and its node IDs exist
        queueInMainThread([self = Ref<LevelBrowserLayer>(this)] {
            auto layer = static_cast<DemonBrowserLayer*>(self.data());
            layer->addPageArrows();
            layer->decorate();
        });
    }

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
        this->decorateLater();
    }

    void styleList() {
        if (!m_list || m_list->getChildByID("nldl-frame"_spr)) return;
        auto size = m_list->getContentSize();
        for (auto child : m_list->getChildrenExt<CCNode>()) {
            if (typeinfo_cast<CCSprite*>(child)) child->setVisible(false);
        }
        if (auto old = m_list->getChildByType<CCLabelBMFont>(0)) old->setVisible(false);
        m_list->setColor({ 15, 0, 0 });
        m_list->setOpacity(255);

        auto frame = panel(size + CCSize{ 12.f, 12.f }, { 200, 20, 20 });
        frame->setPosition(size / 2.f);
        frame->setID("nldl-frame"_spr);
        m_list->addChild(frame, -2);

        auto header = panel({ size.width + 24.f, 32.f }, { 20, 0, 0 });
        header->setPosition({ size.width / 2.f, size.height + 17.f });
        m_list->addChild(header, 5);

        auto title = CCLabelBMFont::create("NLDL", "goldFont.fnt");
        title->setPosition(header->getPosition());
        m_list->addChild(title, 6);

        // the game's own title would show on top of ours
        for (auto child : this->getChildrenExt<CCNode>()) {
            auto label = typeinfo_cast<CCLabelBMFont*>(child);
            if (label && std::string(label->getString()) == "Online Levels") {
                label->setVisible(false);
            }
        }
    }

    void decorate() {
        this->styleList();
        if (this->getChildByID("nldl-search"_spr)) return;
        auto win = CCDirector::get()->getWinSize();

        if (auto background = typeinfo_cast<CCSprite*>(this->getChildByID("background"))) {
            background->setColor({ 120, 8, 8 });
        }

        auto input = TextInput::create(80.f, "Level...");
        input->setString(s_search);
        input->setPosition({ 47.f, win.height - 115.f });
        input->setID("nldl-search"_spr);
        this->addChild(input, 20);

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        this->addChild(menu, 20);

        auto addButton = [&](char const* text, char const* texture, float y, auto callback) {
            auto sprite = ButtonSprite::create(text, "bigFont.fnt", texture, .8f);
            sprite->setScale(.55f);
            auto button = CCMenuItemExt::createSpriteExtra(sprite, callback);
            button->setPosition({ 47.f, y });
            menu->addChild(button);
        };

        addButton("Search", "GJ_button_06.png", win.height - 145.f, [input](auto) {
            if (!applySearch(input->getString())) {
                Notification::create("No levels found", NotificationIcon::Warning)->show();
                return;
            }
            CCDirector::get()->replaceScene(makePage(0));
        });
        if (!s_search.empty()) {
            addButton("Clear", "GJ_button_04.png", win.height - 169.f, [](auto) {
                applySearch("");
                CCDirector::get()->replaceScene(makePage(0));
            });
        }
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
        if ((s_page + 1) * PAGE_SIZE < static_cast<int>(s_visible.size())) {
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
        if (rank > 1) label->setFntFile("bigFont.fnt");
        if (rank == 2) label->setColor({ 215, 230, 255 });
        if (rank == 3) label->setColor({ 255, 175, 105 });
        int rating = s_ratings[level->m_levelID.value()];
        if (rating >= 1 && rating <= 5) {
            if (auto difficulty = findDifficulty(m_mainLayer)) {
                // 1 = rate, 2 = feature, 3 = epic, 4 = legendary, 5 = mythic
                difficulty->updateFeatureState(static_cast<GJFeatureState>(rating - 1));
            }
        }
        label->setAnchorPoint({ 1.f, 1.f });
        label->setScale(.5f);
        label->setPosition({ 351.f, m_height - 3.f });
        m_mainLayer->addChild(label, 20);

        // top 3: slightly bigger, with a small star next to the text
        if (rank <= 3) {
            label->setScale(rank == 1 ? .65f : .55f);
            auto star = CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png");
            star->setColor(rank == 1 ? ccColor3B{ 255, 255, 255 } : label->getColor());
            star->setScale(.55f);
            star->setPosition({
                label->getPositionX() - label->getScaledContentSize().width - 8.f,
                label->getPositionY() - label->getScaledContentSize().height / 2.f
            });
            m_mainLayer->addChild(star, 20);
        }

        // the game colors the row after this function, so recolor it next frame
        queueInMainThread([self = Ref<LevelCell>(this), rank] {
            if (!self->m_backgroundLayer) return;
            ccColor3B color = rank % 2 ? ccColor3B{ 95, 10, 10 } : ccColor3B{ 60, 5, 5 };
            if (rank == 1) color = { 150, 110, 10 };
            if (rank == 2) color = { 95, 100, 115 };
            if (rank == 3) color = { 120, 65, 25 };
            self->m_backgroundLayer->setColor(color);
        });
    }
};

class $modify(DemonSearchLayer, LevelSearchLayer) {
    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        s_showing = false;

        auto menu = this->getChildByID("other-filter-menu");
        if (!menu) return true;

        auto icon = CCSprite::create("nldl.png"_spr);
        icon->setScale(36.f / icon->getContentSize().width);

        auto button = CCMenuItemExt::createSpriteExtra(
            icon,
            [](auto) { loadList(); }
        );
        button->setID("demon-list-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
        return true;
    }
};
