#include "StatusMonitor.hpp"

#include <fmt/chrono.h>

#include <Geode/Geode.hpp>
#include <Geode/modify/CCMenu.hpp>
#include <Geode/modify/CCScene.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <ctime>
#include <string>

#include "StatusStorage.hpp"
#include "Timestamp.hpp"


using namespace geode::prelude;

bool StatusMonitor::init() {
  if (!CCMenu::init())
    return false;

  StatusStorage::initializeDefaults();

  // get wifi anywhere you go HOLD UP
  // @geode-ignore(unknown-resource)
  m_icon = CCSprite::create("wifiIcon.png"_spr);
  float refresh = Mod::get()->getSettingValue<float>("refresh_rate");
  float padding = Mod::get()->getSettingValue<float>("padding");
  constexpr float kFallbackRefresh = 30.f;

  auto nodes = StatusStorage::load();
  m_custom_ok = std::all_of(
      nodes.begin(), nodes.end(),
      [](StoredNode const &entry) {
        return !entry.enabled || !entry.checked || entry.online;
      });

  // Notify for custom nodes that were previously reachable and are now offline.
  for (auto const &n : nodes) {
    if (n.enabled && !n.online && !n.last_ping.empty()) {
      if (m_custom_notified.insert(n.id).second) {
        Notification::create(
            fmt::format("Connection Lost to {} at {}", n.name, n.last_ping),
            NotificationIcon::Error)
            ->show();
      }
    } else {
      m_custom_notified.erase(n.id);
    }
  }

  m_icon->setColor({100, 100, 100}); // set the icon color to grey
  addChild(m_icon);
  applySettings();

  float interval = refresh > 0.f ? refresh : kFallbackRefresh;
  this->schedule(schedule_selector(StatusMonitor::updateStatus), interval);
  this->updateStatus(0.f);

  // listen for setting changes so UI updates immediately
  m_settingListeners.push_back(geode::listenForSettingChanges<bool>(
      "enabled",
      [this](bool) { geode::queueInMainThread([this]() { applySettings(); }); },
      Mod::get()));
  m_settingListeners.push_back(geode::listenForSettingChanges<int>(
      "opacity",
      [this](int) { geode::queueInMainThread([this]() { applySettings(); }); },
      Mod::get()));
  m_settingListeners.push_back(geode::listenForSettingChanges<float>(
      "scale",
      [this](float) {
        geode::queueInMainThread([this]() { applySettings(); });
      },
      Mod::get()));
  m_settingListeners.push_back(geode::listenForSettingChanges<std::string>(
      "position",
      [this](const std::string &) {
        geode::queueInMainThread([this]() { applySettings(); });
      },
      Mod::get()));
  m_settingListeners.push_back(geode::listenForSettingChanges<float>(
      "padding",
      [this](float) {
        geode::queueInMainThread([this]() { applySettings(); });
      },
      Mod::get()));
  m_settingListeners.push_back(geode::listenForSettingChanges<bool>(
      "disableInLevel",
      [this](bool) { geode::queueInMainThread([this]() { applySettings(); }); },
      Mod::get()));
  m_settingListeners.push_back(geode::listenForSettingChanges<float>(
      "refresh_rate",
      [this](float newRefresh) {
        geode::queueInMainThread([this, newRefresh]() {
          this->unschedule(schedule_selector(StatusMonitor::updateStatus));
          float interval = newRefresh > 0.f ? newRefresh : kFallbackRefresh;
          this->schedule(schedule_selector(StatusMonitor::updateStatus),
                         interval);
          this->updateStatus(0.f);
        });
      },
      Mod::get()));

  return true;
}

void StatusMonitor::onEnter() {
  CCMenu::onEnter();
  applySettings();
}

void StatusMonitor::updateStatus(float) {
  applySettings();
  if (!Mod::get()->getSavedValue<bool>("server_checks_enabled", true)) {
    updateIconColor();
    return;
  }

  checkInternetStatus();
  checkCustomStatuses();
  updateIconColor();
}

StatusMonitor *StatusMonitor::create() {
  auto ret = new StatusMonitor();
  if (ret && ret->init()) {
    ret->autorelease();
    return ret;
  }
  delete ret;
  return nullptr;
}

void StatusMonitor::updateIconColor() {
  if (!m_icon)
    return;

  // all services down -> red
  if (!m_custom_ok && !m_internet_ok) {
    m_icon->setColor({255, 0, 0});
    return;
  }

  // all services up -> green
  if (m_custom_ok && m_internet_ok) {
    m_icon->setColor({0, 255, 0});
    return;
  }

  // some services down -> orange
  if (!m_custom_ok || !m_internet_ok) {
    m_icon->setColor({255, 165, 0});
    return;
  }

  // default color
  m_icon->setColor({100, 100, 100});
}

void StatusMonitor::applySettings() {
  if (!m_icon)
    return;

  bool isEnabled = Mod::get()->getSettingValue<bool>("enabled");
  int opacity = Mod::get()->getSettingValue<int>("opacity");
  float scale = Mod::get()->getSettingValue<float>("scale");
  auto position = Mod::get()->getSettingValue<std::string>("position");
  float padding = Mod::get()->getSettingValue<float>("padding");

  auto winSize = CCDirector::sharedDirector()->getWinSize();
  // position the wifi icon according to settings
  if (position == "Top Right") {
    m_icon->setPosition(
        {winSize.width - 5 - padding, winSize.height - 5 - padding});
    m_icon->setAnchorPoint({1, 1});
  } else if (position == "Top Left") {
    m_icon->setPosition({5 + padding, winSize.height - 5 - padding});
    m_icon->setAnchorPoint({0, 1});
  } else if (position == "Bottom Right") {
    m_icon->setPosition({winSize.width - 5 - padding, 5 + padding});
    m_icon->setAnchorPoint({1, 0});
  } else if (position == "Bottom Left") {
    m_icon->setAnchorPoint({0, 0});
    m_icon->setPosition({5 + padding, 5 + padding});
  }

  m_icon->setScale(scale);
  m_icon->setOpacity(opacity);
  m_icon->setVisible(isEnabled);

  if (PlayLayer::get()) {
    bool disableInLevel = Mod::get()->getSettingValue<bool>("disableInLevel");
    if (disableInLevel) {
      m_icon->setVisible(false);
    }
  }
  updateIconColor();
}

void StatusMonitor::checkInternetStatus() {
  log::debug("checking internet status");
  auto lastInternetCheck =
      Mod::get()->getSavedValue<std::string>("last_internet_ok");
  bool notification = Mod::get()->getSettingValue<bool>("notification");
  auto url = Mod::get()->getSettingValue<std::string>("internet_url");
  if (Mod::get()->getSettingValue<bool>("doWeHaveInternet")) {
    if (GameToolbox::doWeHaveInternet()) {
      log::debug("{} online at {}", url, lastInternetCheck);
      Mod::get()->setSavedValue<std::string>("last_internet_ok",
                                             getLocalTimestamp());
      m_internet_ok = true;
      updateIconColor();
      return;
    }
    log::error(
        "{} offline or unreachable (used GameToolbox::doWeHaveInternet())",
        url);
    if (notification) {
      Notification::create(
          fmt::format("Connection Lost to Internet at {}", lastInternetCheck),
          NotificationIcon::Error)
          ->show();
    }
    m_internet_ok = false;
    updateIconColor();
    return;
  }
  geode::async::spawn(
      geode::utils::web::WebRequest().get(url),
      [this, lastInternetCheck, url,
       notification](geode::utils::web::WebResponse response) {
        if (!response.ok()) {
          log::error("{} offline or unreachable", url);
          if (notification) {
            Notification::create(
                fmt::format("Connection Lost to Internet at {}",
                            lastInternetCheck),
                NotificationIcon::Error)
                ->show();
          }
          m_internet_ok = false;
          geode::queueInMainThread([this]() { this->updateIconColor(); });
          return;
        }
        log::debug("{} online at {}", url, lastInternetCheck);
        Mod::get()->setSavedValue<std::string>("last_internet_ok",
                                               getLocalTimestamp());
        m_internet_ok = true;
        geode::queueInMainThread([this]() { this->updateIconColor(); });
        return;
      });
}

void StatusMonitor::checkCustomStatuses() {
  auto nodes = StatusStorage::load();
  bool notification = Mod::get()->getSettingValue<bool>("notification");

  for (auto const &node : nodes) {
    if (!node.enabled || node.url.empty())
      continue;

    auto request = geode::utils::web::WebRequest()
                       .transferBody(false)
                       .followRedirects(true)
                       .timeout(asp::Duration::fromSecs(5));
    if (node.method == "POST")
      request.bodyString(node.body);

    auto callback = [this, node, notification](
                        geode::utils::web::WebResponse response) {
      bool online = response.ok() && response.code() == 200;
      auto currentNodes = StatusStorage::load();
      auto current = StatusStorage::getById(currentNodes, node.id);
      if (!current || !current->enabled)
        return;

      bool wasOnline = current->online;
      auto updated = *current;
      updated.checked = true;
      updated.online = online;
      if (online)
        updated.last_ping = getLocalTimestamp();
      StatusStorage::upsertNode(currentNodes, updated);
      StatusStorage::save(currentNodes);

      m_custom_ok = std::all_of(
          currentNodes.begin(), currentNodes.end(),
          [](StoredNode const &entry) {
            return !entry.enabled || !entry.checked || entry.online;
          });

      if (online) {
        m_custom_notified.erase(node.id);
      } else if (wasOnline && notification &&
                 m_custom_notified.insert(node.id).second) {
        auto last = current->last_ping.empty() ? std::string("unknown")
                                               : current->last_ping;
        Notification::create(
            fmt::format("Connection Lost to {} at {}", current->name, last),
            NotificationIcon::Error)
            ->show();
      }

      geode::queueInMainThread([this]() { this->updateIconColor(); });
    };

    if (node.method == "POST")
      geode::async::spawn(request.post(node.url), std::move(callback));
    else
      geode::async::spawn(request.get(node.url), std::move(callback));
  }
}