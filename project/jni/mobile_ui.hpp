#pragma once
#include "utils/gui2/page.hpp"
class MobilePlainPage final : public blunted::Gui2Page {
public:
  MobilePlainPage(blunted::Gui2WindowManager* manager, const blunted::Gui2PageData& data)
      : Gui2Page(manager, data) {
    Show();
    SetFocus();
  }
};
