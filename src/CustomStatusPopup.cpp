#include "CustomStatusPopup.hpp"

#include <fmt/format.h>

#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <algorithm>
#include <ctime>
#include <string>

#include "StatusMonitor.hpp"
#include "StatusNode.hpp"
#include "StatusStorage.hpp"

using namespace geode::prelude;

CustomStatusPopup* CustomStatusPopup::create() {
    auto ret = new CustomStatusPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool CustomStatusPopup::init() {
    if (!Popup::init(340.f, 260.f)) return false;

    StatusStorage::initializeDefaults();
    setTitle("Server Status");
    m_title->setPositionY(m_title->getPositionY() + 3.f);

    auto contentSize = m_mainLayer->getContentSize();
    m_listNode = cue::ListNode::create(
        {contentSize.width - 20.f, contentSize.height - 74.f});
    m_listNode->setPosition(
        {contentSize.width / 2.f, contentSize.height / 2.f + 5.f});
    m_listNode->setID("custom-status-list");
    m_mainLayer->addChild(m_listNode, 0);

    auto settingsButton = geode::Button::createWithNode(
        CircleButtonSprite::createWithSpriteFrameName(
            // @geode-ignore(unknown-resource)
            "geode.loader/settings.png",
            1.f,
            CircleBaseColor::Green,
            CircleBaseSize::Small),
        [](geode::Button*) { openSettingsPopup(Mod::get()); });
    settingsButton->setID("custom-status-settings-button");
    m_buttonMenu->addChildAtPosition(
        settingsButton, Anchor::TopRight, {0.f, 0.f});

    auto addButton = geode::Button::createWithNode(
        ButtonSprite::create("Add", "goldFont.fnt", "GJ_button_01.png", 1.0f),
        [this](geode::Button*) { onAdd(nullptr); });
    addButton->setID("custom-status-add-button");
    m_buttonMenu->addChildAtPosition(addButton, Anchor::Bottom, {0.f, 23.f});

    auto checksLabel = geode::Label::create("Global Checks", "bigFont.fnt");
    checksLabel->setScale(0.3f);
    checksLabel->setAnchorPoint({1.f, 0.5f});
    m_mainLayer->addChildAtPosition(
        checksLabel, Anchor::BottomRight, {-33.f, 18.f});

    m_checksToggle = geode::Toggler::createWithStandardSprites(
        [this](geode::Toggler*, bool enabled) {
            setGlobalChecksEnabled(enabled);
        });
    m_checksToggle->setScale(0.55f);
    m_checksToggle->setToggled(
        Mod::get()->getSavedValue<bool>("server_checks_enabled", true));
    m_buttonMenu->addChildAtPosition(
        m_checksToggle, Anchor::BottomRight, {-18.f, 18.f});

    m_previousButton = geode::Button::createWithNode(
        CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png"),
        [this](geode::Button* sender) { onPreviousPage(sender); });
    m_previousButton->setID("custom-status-previous-page");
    m_buttonMenu->addChildAtPosition(
        m_previousButton, Anchor::Left, {-18.f, 0.f});

    m_pageLabel = geode::Label::create("1 / 1", "goldFont.fnt");
    m_pageLabel->setScale(0.5f);
    m_pageLabel->setAnchorPoint({0.f, 0.5f});
    m_mainLayer->addChildAtPosition(m_pageLabel, Anchor::BottomLeft, {10.f, 15.f});

    auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    nextSpr->setFlipX(true);
    m_nextButton = geode::Button::createWithNode(
        nextSpr,
        [this](geode::Button* sender) { onNextPage(sender); });
    m_nextButton->setID("custom-status-next-page");
    m_buttonMenu->addChildAtPosition(
        m_nextButton, Anchor::Right, {18.f, 0.f});

    refreshPage();

    return true;
}

void CustomStatusPopup::onAdd(CCObject*) {
    auto nodes = StatusStorage::load();
    auto index = nodes.size() + 1;
    auto name = fmt::format("Custom Status {}", index);
    auto url = std::string{};
    auto baseId = fmt::format("status_{}", std::time(nullptr));
    auto id = baseId;
    for (size_t suffix = 1; StatusStorage::getById(nodes, id); ++suffix)
        id = fmt::format("{}_{}", baseId, suffix);

    StatusStorage::upsertNode(nodes, StoredNode{id, name, url});
    StatusStorage::save(nodes);
    m_page = (nodes.size() - 1) / 5;
    refreshPage();
}

void CustomStatusPopup::setGlobalChecksEnabled(bool enabled) {
    Mod::get()->setSavedValue<bool>("server_checks_enabled", enabled);
    auto overlay = OverlayManager::get();
    if (!overlay)
        return;
    for (auto node : overlay->getChildrenExt<StatusMonitor*>()) {
        if (auto monitor = typeinfo_cast<StatusMonitor*>(node))
            monitor->updateStatus(0.f);
    }
}

void CustomStatusPopup::onDeleteNode(StatusNode* node) {
    auto list = StatusStorage::load();
    StatusStorage::removeById(list, node->getID());
    StatusStorage::save(list);
    refreshPage();
}

void CustomStatusPopup::onPreviousPage(geode::Button*) {
    if (m_page == 0)
        return;
    --m_page;
    refreshPage();
}

void CustomStatusPopup::onNextPage(geode::Button*) {
    auto nodes = StatusStorage::load();
    auto pageCount = std::max<size_t>(1, (nodes.size() + 4) / 5);
    if (m_page + 1 >= pageCount)
        return;
    ++m_page;
    refreshPage();
}

void CustomStatusPopup::refreshPage() {
    if (!m_listNode)
        return;

    auto nodes = StatusStorage::load();
    auto pageCount = std::max<size_t>(1, (nodes.size() + 4) / 5);
    m_page = std::min(m_page, pageCount - 1);
    m_listNode->clear();

    const auto first = m_page * 5;
    const auto last = std::min(first + 5, nodes.size());
    for (auto index = first; index < last; ++index) {
        auto const& stored = nodes[index];
        auto name = stored.name.empty()
                        ? fmt::format("Custom Status {}", index + 1)
                        : stored.name;
        if (auto node = StatusNode::create(name, stored.url, stored.id)) {
            node->setOnDelete([this](StatusNode* deleted) {
                onDeleteNode(deleted);
            });
            m_listNode->addCell(node);
        }
    }

    m_pageLabel->setString(
        fmt::format("{} / {}", m_page + 1, pageCount).c_str());
    m_previousButton->setVisible(pageCount > 1);
    m_previousButton->setEnabled(m_page > 0);
    m_nextButton->setVisible(pageCount > 1);
    m_nextButton->setEnabled(m_page + 1 < pageCount);
    refreshLayout();
    m_listNode->scrollToTop();
}

void CustomStatusPopup::refreshLayout() {
    if (!m_listNode)
        return;
    m_listNode->updateLayout();
}
