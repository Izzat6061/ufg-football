#include "statsoverlay.hpp"

#include "../../onthepitch/match.hpp"
#include "utils/gui2/windowmanager.hpp"
#include "utils/localization.hpp"

using namespace blunted;

Gui2StatsOverlay::Gui2StatsOverlay(Gui2WindowManager* windowManager, Match* match)
    : Gui2View(windowManager, "statsoverlay", 4, 5, 92, 16), match(match) {
  Vector3 textColor(240, 245, 250);
  Vector3 outlineColor(0, 0, 0);

  Gui2Frame* bg = new Gui2Frame(windowManager, "frame_statsoverlay_bg", 0, 0, 92, 16, true);
  this->AddView(bg);
  bg->Show();

  possessionCaption = new Gui2Caption(windowManager, "stats_possession", 2, 1, 88, 3, "");
  shotsCaption = new Gui2Caption(windowManager, "stats_shots", 2, 4.5f, 88, 3, "");
  passCaption = new Gui2Caption(windowManager, "stats_passes", 2, 8, 88, 3, "");
  foulsCaption = new Gui2Caption(windowManager, "stats_fouls", 2, 11.5f, 88, 3, "");

  for (Gui2Caption* cap : {possessionCaption, shotsCaption, passCaption, foulsCaption}) {
    cap->SetColor(textColor);
    cap->SetOutlineColor(outlineColor);
    this->AddView(cap);
    cap->Show();
  }
}

void Gui2StatsOverlay::UpdateStats() {
  MatchData* md = match->GetMatchData();
  const auto& c = md->GetCounters();

  float poss1 = md->GetPossessionTime_ms(0);
  float poss2 = md->GetPossessionTime_ms(1);
  float total = poss1 + poss2;
  int pct1 = (total > 0) ? int(round(poss1 / total * 100)) : 50;
  int pct2 = 100 - pct1;

  possessionCaption->SetCaption(int_to_str(pct1) + "%  |  " +
                                Localization::GetInstance().Translate("ingame_possession") +
                                "  |  " + int_to_str(pct2) + "%");

  int shots1 = md->GetShots(0);
  int shots2 = md->GetShots(1);
  int sot1 = md->GetShotsOnTarget(0);
  int sot2 = md->GetShotsOnTarget(1);
  shotsCaption->SetCaption(int_to_str(sot1) + "/" + int_to_str(shots1) + "  |  " +
                           Localization::GetInstance().Translate("ingame_shots_on_target") +
                           "  |  " + int_to_str(sot2) + "/" + int_to_str(shots2));

  int pass1 = md->GetPassAttempts(0);
  int pass2 = md->GetPassAttempts(1);
  int comp1 = md->GetPassesCompleted(0);
  int comp2 = md->GetPassesCompleted(1);
  int pacc1 = (pass1 > 0) ? int(round(comp1 * 100.0f / pass1)) : 0;
  int pacc2 = (pass2 > 0) ? int(round(comp2 * 100.0f / pass2)) : 0;
  passCaption->SetCaption(int_to_str(pacc1) + "% (" + int_to_str(comp1) + ")  |  " +
                          Localization::GetInstance().Translate("gameover_pass_accuracy") +
                          "  |  (" + int_to_str(comp2) + ") " + int_to_str(pacc2) + "%");

  foulsCaption->SetCaption(int_to_str(md->GetFouls(0)) + "F / " + int_to_str(c.offsides[0]) +
                           "O / " + int_to_str(c.corners[0]) + "C  |  " +
                           Localization::GetInstance().Translate("ingame_fouls") +
                           " / Off / Cor  |  " + int_to_str(c.corners[1]) + "C / " +
                           int_to_str(c.offsides[1]) + "O / " + int_to_str(md->GetFouls(1)) + "F");
}
