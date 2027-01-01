#include <Geode/Geode.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

static constexpr auto LIST_URL =
    "https://raw.githubusercontent.com/SempzeGD/demon-list/main/list.json";

class DemonListPopup : public geode::Popup {
protected:
    ScrollLayer* m_scroll = nullptr;
    CCLabelBMFont* m_status = nullptr;
    async::TaskHolder<web::WebResponse> m_request;

    bool init() {
        if (!Popup::init(360.f, 270.f)) return false;
        this->setTitle("My Demon List");

        m_scroll = ScrollLayer::create({ 320.f, 200.f });
        m_scroll->m_contentLayer->setLayout(ScrollLayer::createDefaultListLayout());
        m_mainLayer->addChildAtPosition(m_scroll, Anchor::Center, { -160.f, -115.f });

        m_status = CCLabelBMFont::create("Loading...", "bigFont.fnt");
        m_status->setScale(.5f);
        m_mainLayer->addChildAtPosition(m_status, Anchor::Center);

        m_request.spawn(web::WebRequest().get(LIST_URL), [this](web::WebResponse response) {
            auto json = response.json();
            if (!response.ok() || !json) {
                m_status->setString("Could not load the list");
                return;
            }
            this->showList(json.unwrap());
        });
        return true;
    }

    void showList(matjson::Value const& list) {
        m_status->setVisible(false);
        int rank = 1;
        for (auto const& level : list) {
            auto name = level["name"].asString().unwrapOr("?");
            auto creator = level["creator"].asString().unwrapOr("?");
            int id = static_cast<int>(level["id"].asInt().unwrapOr(0));

            auto row = CCLayerColor::create({ 0, 0, 0, 90 }, 320.f, 38.f);
            row->ignoreAnchorPointForPosition(false);

            auto title = CCLabelBMFont::create(
                fmt::format("#{} {}", rank++, name).c_str(), "bigFont.fnt"
            );
            title->setAnchorPoint({ 0.f, .5f });
            title->setPosition({ 8.f, 25.f });
            title->limitLabelWidth(235.f, .55f, .1f);
            row->addChild(title);

            auto author = CCLabelBMFont::create(("By " + creator).c_str(), "goldFont.fnt");
            author->setAnchorPoint({ 0.f, .5f });
            author->setPosition({ 8.f, 10.f });
            author->limitLabelWidth(235.f, .5f, .1f);
            row->addChild(author);

            auto menu = CCMenu::create();
            menu->setPosition({ 0.f, 0.f });
            auto view = CCMenuItemExt::createSpriteExtra(
                ButtonSprite::create("View", "bigFont.fnt", "GJ_button_01.png", .6f),
                [id](auto) {
                    auto search = GJSearchObject::create(SearchType::Search, std::to_string(id));
                    CCDirector::get()->pushScene(
                        CCTransitionFade::create(.5f, LevelBrowserLayer::scene(search))
                    );
                }
            );
            view->setPosition({ 285.f, 19.f });
            menu->addChild(view);
            row->addChild(menu);

            m_scroll->m_contentLayer->addChild(row);
        }
        m_scroll->m_contentLayer->updateLayout();
        m_scroll->scrollToTop();
    }

public:
    static DemonListPopup* create() {
        auto popup = new DemonListPopup();
        if (popup->init()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

class $modify(LevelSearchLayer) {
    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;

        auto menu = this->getChildByID("other-filter-menu");
        if (!menu) return true;

        auto button = CCMenuItemExt::createSpriteExtra(
            CircleButtonSprite::createWithSpriteFrameName("GJ_starsIcon_001.png"),
            [](auto) { DemonListPopup::create()->show(); }
        );
        button->setID("demon-list-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
        return true;
    }
};
