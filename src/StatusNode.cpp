#include "StatusNode.hpp"
#include <algorithm>
#include <string>
#include <ctime>
#include "Timestamp.hpp"
#include <fmt/format.h>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <regex>
#include "StatusStorage.hpp"

using namespace geode::prelude;
using namespace geode::utils;

namespace status {
    constexpr float kNodeWidth = 320.f;
    constexpr float kNodeHeight = 90.f;
    constexpr float kIconOffsetX = 24.f;
    constexpr float kTextOffsetX = 50.f;
    constexpr float kInputWidth = kNodeWidth - kTextOffsetX - 54.f;

}

StatusNode* StatusNode::create(std::string const& name, std::string const& url, std::string const& id) {
    auto ret = new StatusNode();
    if (ret && ret->init(name, url, id)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool StatusNode::init(std::string const& name, std::string const& url, std::string const& id) {
    if (!CCLayer::init()) {
        return false;
    }

    this->ignoreAnchorPointForPosition(false);
    this->setAnchorPoint({0.5f, 0.5f});
    this->setContentSize({status::kNodeWidth, status::kNodeHeight});

    m_name = name;
    m_url = url;
    m_id = id;

    if (auto bg = CCSprite::create()) {
        bg->setTextureRect(CCRectMake(0, 0, status::kNodeWidth, status::kNodeHeight));
        bg->setColor({194, 114, 62});
        bg->setAnchorPoint({0.5f, 0.5f});
        bg->setPosition({status::kNodeWidth / 2.f, status::kNodeHeight / 2.f});
        this->addChild(bg);
        m_bg = bg;
    }

    // Status icon
    m_statusIcon = CCSprite::create("wifiIcon.png"_spr);
    if (m_statusIcon) {
        m_statusIcon->setAnchorPoint({0.5f, 0.5f});
        m_statusIcon->setPosition({status::kIconOffsetX, status::kNodeHeight / 2.f + 10.f});
        m_statusIcon->setScale(0.6f);
        this->addChild(m_statusIcon, 1);

        m_statusCodeLabel = Label::create("Status Code\n-", "chatFont.fnt");
        m_statusCodeLabel->setScale(0.5f);
        m_statusCodeLabel->setPosition({status::kIconOffsetX, status::kNodeHeight / 2.f - 20.f});
        m_statusCodeLabel->setAlignment(Label::Alignment::Center);
        this->addChild(m_statusCodeLabel, 1);
    }

    // Load saved defaults from JSON storage
    if (auto sn = StatusStorage::getById(StatusStorage::load(), m_id)) {
        m_name = sn->name;
        m_url = sn->url;
        m_method = sn->method;
        m_checksEnabled = sn->enabled;
        m_online = sn->online;
        if (!sn->last_ping.empty()) {
            m_lastPingTimestamp = sn->last_ping;
        }
    }

    // Name input
    m_nameInput = TextInput::create(status::kInputWidth - 50.f, "Status name", "bigFont.fnt");
    if (m_nameInput) {
        m_nameInput->setCommonFilter(CommonFilter::Any);
        m_nameInput->setMaxCharCount(64);
        m_nameInput->setAlignment(Label::Alignment::Left);
        m_nameInput->setPosition({status::kTextOffsetX + status::kInputWidth / 2.f - 25.f, status::kNodeHeight / 2.f + 16.f});
        m_nameInput->setString(m_name);
        m_nameInput->setCallback([this](std::string const& value) {
            m_name = value;
            auto nodes = StatusStorage::load();
            auto saved = StatusStorage::getById(nodes, m_id);
            auto updated = saved.value_or(StoredNode{m_id, m_name, m_url});
            updated.name = m_name;
            updated.url = m_url;
            StatusStorage::upsertNode(nodes, updated);
            StatusStorage::save(nodes); });
        this->addChild(m_nameInput, 1);
    }

    // URL input
    m_urlInput = TextInput::create(status::kInputWidth, "Status URL", "chatFont.fnt");
    if (m_urlInput) {
        m_urlInput->setCommonFilter(CommonFilter::Any);
        m_urlInput->setMaxCharCount(256);
        m_urlInput->setAlignment(Label::Alignment::Left);
        m_urlInput->setPosition({status::kTextOffsetX + status::kInputWidth / 2.f, status::kNodeHeight / 2.f - 16.f});
        m_urlInput->setString(m_url);
        m_urlInput->setCallback([this](std::string const& value) {
            m_url = value;
            auto nodes = StatusStorage::load();
            auto saved = StatusStorage::getById(nodes, m_id);
            auto updated = saved.value_or(StoredNode{m_id, m_name, m_url});
            updated.name = m_name;
            updated.url = m_url;
            StatusStorage::upsertNode(nodes, updated);
            StatusStorage::save(nodes);
            // Validate URL as user types; only notify once per invalid state
            static const std::regex urlRe(R"((http|https):\/\/([\w_-]+(?:(?:\.[\w_-]+)+))([\w.,@?^=%&:\/~+#-]*[\w@?^=%&\/~+#-]))");
            bool valid = std::regex_match(m_url, urlRe);
            if (!valid) {
                if (!m_urlInvalidNotified) {
                    Notification::create("Invalid URL format", NotificationIcon::Error)->show();
                    m_urlInvalidNotified = true;
                }
            } else {
                m_urlInvalidNotified = false;
            } });
        this->addChild(m_urlInput, 1);

        std::vector<std::string> methods{"GET", "POST"};
        auto selectedMethod = std::find(methods.begin(), methods.end(), m_method);
        if (selectedMethod == methods.end()) {
            m_method = "GET";
            selectedMethod = methods.begin();
        }
        std::rotate(methods.begin(), selectedMethod, selectedMethod + 1);

        m_methodDropdown =
            cue::DropdownNode::create({0, 0, 0, 90}, 50.f, 15.f, 55.f);
        m_methodDropdown->setCallback(
            [this, methods](size_t index, CCNode*) {
                if (index >= methods.size())
                    return;
                m_method = methods[index];
                auto nodes = StatusStorage::load();
                auto saved = StatusStorage::getById(nodes, m_id);
                auto updated = saved.value_or(
                    StoredNode{m_id, m_name, m_url});
                updated.name = m_name;
                updated.url = m_url;
                updated.method = m_method;
                StatusStorage::upsertNode(nodes, updated);
                StatusStorage::save(nodes);
            });
        for (auto const& method : methods) {
            auto methodLabel = Label::create(method, "chatFont.fnt");
            methodLabel->setScale(0.55f);
            m_methodDropdown->addCell(methodLabel);
        }
        m_methodDropdown->setAnchorPoint({0.5f, 1.0f});
        m_methodDropdown->setZOrder(2);
        this->addChildAtPosition(m_methodDropdown, Anchor::Center, {85, 30});

        m_lastPingLabel = Label::create("Last ping: -", "chatFont.fnt");
        m_lastPingLabel->setScale(0.5f);
        m_lastPingLabel->setAlignment(Label::Alignment::Center);
        if (!m_lastPingTimestamp.empty()) {
            m_lastPingLabel->setString((std::string("Last ping: ") + m_lastPingTimestamp).c_str());
        }
        this->addChildAtPosition(m_lastPingLabel, Anchor::Bottom, {0.f, 10.f});
    }
    m_checksToggle = geode::Toggler::createWithStandardSprites(
        [this](geode::Toggler*, bool enabled) { setChecksEnabled(enabled); });
    m_checksToggle->setScale(0.55f);
    m_checksToggle->setToggled(m_checksEnabled);
    m_checksToggle->setPosition(
        {status::kNodeWidth - 22.f, status::kNodeHeight - 13.f});
    this->addChild(m_checksToggle, 2);

    m_pingSprite = CircleButtonSprite::createWithSprite(
        "ping.png"_spr, 0.75f, CircleBaseColor::Green, CircleBaseSize::SmallAlt);
    m_deleteSprite = CircleButtonSprite::createWithSprite(
        "delete.png"_spr, 0.75f, CircleBaseColor::Green, CircleBaseSize::SmallAlt);
    m_pingSprite->setScale(0.75f);
    m_deleteSprite->setScale(0.75f);

    m_pingButton = geode::Button::createWithNode(
        m_pingSprite, [this](geode::Button*) { onPingPressed(nullptr); });
    m_pingButton->setPosition(
        {status::kNodeWidth - 22.f, status::kNodeHeight / 2.f + 2.f});
    this->addChild(m_pingButton, 2);

    m_deleteButton = geode::Button::createWithNode(
        m_deleteSprite, [this](geode::Button*) { onDeletePressed(nullptr); });
    m_deleteButton->setPosition(
        {status::kNodeWidth - 22.f, status::kNodeHeight / 2.f - 29.f});
    this->addChild(m_deleteButton, 2);

    if (!m_lastPingTimestamp.empty() && m_lastPingLabel)
        m_lastPingLabel->setString(
            (std::string("Last ping: ") + m_lastPingTimestamp).c_str());
    updateStatusColor(m_online);

    return true;
}

void StatusNode::setStatusIconColor(ccColor3B const& color) {
    if (m_statusIcon) {
        m_statusIcon->setColor(color);
    }
}

void StatusNode::updateStatusColor(bool online) {
    m_online = online;
    const ccColor3B green{50, 220, 90};
    const ccColor3B red{220, 60, 60};
    if (m_statusIcon)
        m_statusIcon->setColor(online ? green : red);
    const ccColor3B background = m_checksEnabled
                                     ? (online ? ccColor3B{100, 200, 100}
                                               : ccColor3B{200, 100, 100})
                                     : ccColor3B{100, 100, 100};
    if (m_bg)
        m_bg->setColor(background);
    auto controlColor = m_checksEnabled ? ccColor3B{255, 255, 255}
                                        : ccColor3B{105, 105, 105};
    // auto inputTextColor = m_checksEnabled ? ccColor4B{255, 255, 255, 255}
    //                                       : ccColor4B{105, 105, 105, 255};
    // if (m_nameInput) {
    //     m_nameInput->setEnabled(m_checksEnabled);
    //     m_nameInput->setTextColor(inputTextColor);
    //     m_nameInput->setPlaceholderColor(inputTextColor);
    //     m_nameInput->getBGSprite()->setColor(controlColor);
    // }
    // if (m_urlInput) {
    //     m_urlInput->setEnabled(m_checksEnabled);
    //     m_urlInput->setTextColor(inputTextColor);
    //     m_urlInput->setPlaceholderColor(inputTextColor);
    //     m_urlInput->getBGSprite()->setColor(controlColor);
    // }
    if (m_pingButton)
        m_pingButton->setEnabled(m_checksEnabled);
    if (m_deleteButton)
        m_deleteButton->setEnabled(m_checksEnabled);
    if (m_pingSprite)
        m_pingSprite->setColor(controlColor);
    if (m_deleteSprite)
        m_deleteSprite->setColor(controlColor);

    // Save current online state persistently via JSON storage
    auto nodes = StatusStorage::load();
    auto saved = StatusStorage::getById(nodes, m_id);
    auto updated = saved.value_or(StoredNode{m_id, m_name, m_url});
    updated.name = m_name;
    updated.url = m_url;
    updated.online = online;
    if (!saved && !m_lastPingTimestamp.empty())
        updated.last_ping = m_lastPingTimestamp;
    StatusStorage::upsertNode(nodes, updated);
    StatusStorage::save(nodes);
}

void StatusNode::setChecksEnabled(bool enabled) {
    m_checksEnabled = enabled;
    if (!enabled)
        m_requestTask.cancel();
    auto nodes = StatusStorage::load();
    auto saved = StatusStorage::getById(nodes, m_id);
    auto updated = saved.value_or(StoredNode{m_id, m_name, m_url});
    Notification::create(fmt::format("{} checks {}", m_name, enabled ? "enabled" : "disabled"), NotificationIcon::Info)->show();
    updated.name = m_name;
    updated.url = m_url;
    updated.enabled = enabled;
    StatusStorage::upsertNode(nodes, updated);
    StatusStorage::save(nodes);
    updateStatusColor(m_online);
}

void StatusNode::checkUrlStatus(bool useLastSaved) {
    if (!m_checksEnabled ||
        !Mod::get()->getSavedValue<bool>("server_checks_enabled", true))
        return;

    auto url = m_url;
    if (url.empty())
        return;

    static const std::regex urlRe(R"((http|https):\/\/([\w_-]+(?:(?:\.[\w_-]+)+))([\w.,@?^=%&:\/~+#-]*[\w@?^=%&\/~+#-]))");
    if (!std::regex_match(url, urlRe)) {
        Notification::create("Invalid URL format", NotificationIcon::Error)->show();
        m_urlInvalidNotified = true;
        return;
    }

    if (!useLastSaved) {
        m_statusIcon->setColor({255, 255, 255});
        m_bg->setColor({230, 150, 10});
    }

    if (useLastSaved) {
        bool last = false;
        if (auto sn = StatusStorage::getById(StatusStorage::load(), m_id))
            last = sn->online;
        this->updateStatusColor(last);
    }

    // Cancel any existing request
    m_requestTask.cancel();

    if (m_statusCodeLabel) m_statusCodeLabel->setString("Status Code\n-");
    if (m_lastPingLabel) m_lastPingLabel->setString("Last ping: pending");

    // status code
    bool notify = !useLastSaved;

    auto savedNode = StatusStorage::getById(StatusStorage::load(), m_id);
    auto method = savedNode ? savedNode->method : "GET";
    auto request = web::WebRequest()
                       .followRedirects(true)
                       .timeout(asp::Duration::fromSecs(5));
    if (savedNode && method == "POST")
        request.bodyString(savedNode->body);

    auto callback = [this, notify](geode::utils::web::WebResponse res) {
        bool ok = res.ok() && res.code() == 200;
        int code = res.code();
        std::string codeText = code ? ("Status Code\n" + std::to_string(code)) : std::string("Status Code\n-");

        std::string timestamp = getLocalTimestamp();
        std::string timeText = std::string("Last ping: ") + timestamp;

        auto nodes = StatusStorage::load();
        auto saved = StatusStorage::getById(nodes, m_id);
        if (!saved || !saved->enabled)
            return;
        auto updated = *saved;
        updated.name = m_name;
        updated.url = m_url;
        updated.checked = true;
        updated.online = ok;
        if (ok)
            updated.last_ping = timestamp;
        StatusStorage::upsertNode(nodes, updated);
        StatusStorage::save(nodes);

        std::string notifyFmt = ok ? "Ping successful ({})" : "Ping failed ({})";
        std::string notifyMsg = fmt::format(fmt::runtime(notifyFmt), code);

        queueInMainThread([this, ok, notify, codeText, timeText, timestamp, notifyMsg] {
                if (!m_checksEnabled)
                    return;
                this->updateStatusColor(ok);
                if (m_statusCodeLabel) m_statusCodeLabel->setString(codeText.c_str());
                if (ok) {
                    if (m_lastPingLabel) m_lastPingLabel->setString(timeText.c_str());
                    this->m_lastPingTimestamp = timestamp;
                }
                if (notify) {
                    Notification::create(notifyMsg, ok ? NotificationIcon::Success : NotificationIcon::Error)->show();
                } });
    };

    m_requestTask.spawn(request.send(method, url), std::move(callback));
}

void StatusNode::onPingPressed(CCObject*) {
    this->checkUrlStatus(false);
}

void StatusNode::onDeletePressed(CCObject*) {
    geode::createQuickPopup(
        "Delete Status",
        "Are you sure you want to delete this custom status?",
        "Cancel",
        "Delete",
        320.f,
        [this](FLAlertLayer* layer, bool btn1) {
            if (btn1) {
                if (m_onDelete)
                    m_onDelete(this);
            }
        },
        true,
        true);
}

void StatusNode::onExit() {
    // Ensure any pending request is cancelled to avoid callbacks after node is gone
    m_requestTask.cancel();
    CCLayer::onExit();
}
