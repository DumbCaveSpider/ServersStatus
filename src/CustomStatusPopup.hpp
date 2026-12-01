#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Toggler.hpp>
#include <cue/ListNode.hpp>

using namespace geode::prelude;

class StatusNode;

class CustomStatusPopup : public Popup {
     protected:
      bool init() override;
      void onAdd(CCObject* sender);
      void onPreviousPage(geode::Button* sender);
      void onNextPage(geode::Button* sender);
      void setGlobalChecksEnabled(bool enabled);
      void refreshPage();
      void onDeleteNode(StatusNode* node);
      void refreshLayout();

      cue::ListNode* m_listNode = nullptr;
      geode::Button* m_previousButton = nullptr;
      geode::Button* m_nextButton = nullptr;
      geode::Label* m_pageLabel = nullptr;
      geode::Toggler* m_checksToggle = nullptr;
      size_t m_page = 0;

     public:
      static CustomStatusPopup* create();
};
