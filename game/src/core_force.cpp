// The core force and the campaign map (9.24).
//
// A mission with core slots (Mission Maker: Set pieces) opens with the
// deployment screen: the player picks which of the campaign's own men to
// bring (the wounded sit out), and they arrive in the mission's core areas,
// vehicles behind and men in front, through the DeployCore order (so replays
// and checkpoints have them). When the mission is won, the survivors carry
// their experience home, the badly hurt sit out the next mission, the dead are
// gone, recruits may join, and medals are given out (recordCore).
//
// The campaign map shows the missions where they happened, the way the war
// went (the missions won joined up), the next one, and the company.
#include <algorithm>
#include <cmath>

#include <imgui.h>
#include <imgui_stdlib.h>

#include "game_scene.hpp"
#include "menus.hpp"
#include "ui_style.hpp"
#include "pioneer/ui/icons.hpp"

using namespace pioneer;

namespace legion {

namespace {
const ImVec4 kGold(0.93f, 0.78f, 0.38f, 1);
const char* const kEmblems[] = {"star", "shield", "swords", "pine", "mountain", "bolt"};
const char* emblemIcon(const std::string& e) {
  if (e == "shield") return ICON_SHIELD;
  if (e == "swords") return ICON_SWORDS;
  if (e == "pine" || e == "oak") return ICON_TREE_PINE;
  if (e == "mountain") return ICON_MOUNTAIN;
  if (e == "bolt") return ICON_ZAP;
  return ICON_STAR;
}
std::string chevrons(int rank) { return rank == 0 ? std::string() : std::string(static_cast<size_t>(rank), '^'); }
}  // namespace

bool GameScene::coreMission() const { return !campaignId_.empty() && missionIndex_ >= 0 && scenario_.coreSlots > 0; }

void GameScene::beginDeployment() {
  deployPick_.clear();
  deployedCore_.clear();
  coreNews_.clear();
  deploying_ = false;
  if (!coreMission()) return;
  const auto it = progress_.core.find(campaignId_);
  if (it == progress_.core.end()) return;
  // The fit ones, the most experienced first, up to the slots.
  std::vector<const CoreUnit*> fit;
  for (const CoreUnit& u : it->second.units)
    if (!u.wounded && types_.find(u.type) >= 0) fit.push_back(&u);
  if (fit.empty()) return;
  std::stable_sort(fit.begin(), fit.end(), [](const CoreUnit* a, const CoreUnit* b) { return a->xp > b->xp; });
  for (const CoreUnit* u : fit)
    if (static_cast<int>(deployPick_.size()) < scenario_.coreSlots) deployPick_.push_back(u->id);
  deploying_ = true;
  paused_ = true;
}

void GameScene::finishDeployment() {
  deploying_ = false;
  paused_ = false;
  const auto it = progress_.core.find(campaignId_);
  if (it == progress_.core.end() || deployPick_.empty()) return;
  // The areas they arrive in, in turn; vehicles at the back of each, men in front.
  std::vector<const ScriptArea*> areas;
  for (int32_t a : scenario_.coreAreas)
    if (a >= 0 && a < static_cast<int32_t>(scenario_.areas.size())) areas.push_back(&scenario_.areas[static_cast<size_t>(a)]);
  if (areas.empty()) {
    const PlayerSetup& me = players_[player_];
    static ScriptArea home;
    home = {"Start", me.startX / LEPTONS_PER_TILE - 3, me.startY / LEPTONS_PER_TILE - 3, me.startX / LEPTONS_PER_TILE + 3, me.startY / LEPTONS_PER_TILE + 3};
    areas.push_back(&home);
  }
  const Vec2i middle{map_.widthLeptons() / 2, map_.heightLeptons() / 2};
  Command c;
  c.type = CommandType::DeployCore;
  c.player = player_;
  std::vector<int> placed(areas.size(), 0);
  std::vector<const CoreUnit*> chosen;
  for (const std::string& id : deployPick_)
    for (const CoreUnit& u : it->second.units)
      if (u.id == id) chosen.push_back(&u);
  std::stable_sort(chosen.begin(), chosen.end(), [&](const CoreUnit* a, const CoreUnit* b) {
    return types_.get(types_.find(a->type)).infantry() > types_.get(types_.find(b->type)).infantry();
  });
  for (size_t i = 0; i < chosen.size(); ++i) {
    const CoreUnit& u = *chosen[i];
    const int type = types_.find(u.type);
    const size_t ai = i % areas.size();
    const ScriptArea& a = *areas[ai];
    const int w = std::max(1, a.x1 - a.x0 + 1), k = placed[ai]++;
    const bool infantry = types_.get(type).infantry();
    // Facing the middle of the map: men on the near rows to it, vehicles further back.
    const int row = k / w, col = k % w;
    const int cy = (a.y0 + a.y1) / 2, cx = (a.x0 + a.x1) / 2;
    const bool towardsDown = middle.y / LEPTONS_PER_TILE > cy;
    int ty = infantry ? (towardsDown ? a.y1 - row : a.y0 + row) : (towardsDown ? a.y0 + row : a.y1 - row);
    ty = std::clamp(ty, std::min(a.y0, a.y1), std::max(a.y0, a.y1));
    const int tx = std::clamp(a.x0 + col, a.x0, a.x1);
    SpawnSpec s;
    s.type = static_cast<uint16_t>(type);
    s.owner = player_;
    s.pos = {tx * LEPTONS_PER_TILE + 128, ty * LEPTONS_PER_TILE + 128};
    s.facing = atan2Angle(middle.y - s.pos.y, middle.x - s.pos.x);
    (void)cx;
    c.spawns.push_back(s);
    if (!c.text.empty()) c.text += ",";
    c.text += u.id + "=" + std::to_string(u.xp);
    deployedCore_.push_back(u.id);
  }
  issue(c);
  showStatus(std::to_string(chosen.size()) + " of your company deployed", 3);
}

void GameScene::recordCoreForce() {
  if (!coreMission() && !(scenario_.coreRecruit && !campaignId_.empty())) return;
  CoreForce& f = progress_.core[campaignId_];
  CoreReturn back;
  Registry& reg = sim_->registry();
  for (const std::string& id : deployedCore_) {
    CoreReturn::Unit u;
    u.id = id;
    u.health = 0;
    for (const CoreUnit& cu : f.units)
      if (cu.id == id) u.type = cu.type;
    for (Entity e : sim_->named("core:" + id)) {
      if (!reg.alive(e) || !reg.has<CUnit>(e)) continue;
      const CUnit& cu = reg.get<CUnit>(e);
      u.health = static_cast<float>(cu.health) / std::max(1, types_.get(cu.type).maxHealth);
      if (const CCondition* c = sim_->condition(e)) u.xp = c->experience;
    }
    back.units.push_back(u);
  }
  if (scenario_.coreRecruit) {
    for (uint32_t e : reg.pool<CUnit>().entities()) {
      const CUnit& cu = reg.pool<CUnit>().get(e);
      const UnitTypeDef& d = types_.get(cu.type);
      if (cu.owner != player_ || cu.health <= 0 || d.isStructure() || d.speed <= 0 || sim_->bystander(e)) continue;
      if (sim_->unitName(reg.handle(e)).rfind("core:", 0) == 0) continue;
      CoreReturn::Unit u;
      u.type = d.id;
      u.kind = d.name;
      u.health = static_cast<float>(cu.health) / std::max(1, d.maxHealth);
      if (const CCondition* c = sim_->condition(reg.handle(e))) u.xp = c->experience;
      back.units.push_back(u);
    }
  }
  coreNews_ = recordCore(f, back, deployedCore_);
  PNR_INFO("Core force: %zu units after the mission", f.units.size());
}

void GameScene::drawDeployment() {
  if (!deploying_ || mode_ != Mode::Game || bannerTime_ > 0) return;
  const auto it = progress_.core.find(campaignId_);
  if (it == progress_.core.end()) {
    deploying_ = false;
    paused_ = false;
    return;
  }
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(560, 0));
  ImGui::SetNextWindowBgAlpha(0.95f);
  ImGui::Begin("##deploy", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
  ImGui::TextColored(kGold, "%s  DEPLOYMENT", emblemIcon(it->second.emblem));
  ImGui::TextWrapped("Choose who of your company goes in: up to %d. They arrive in the deployment area%s.", scenario_.coreSlots,
                     scenario_.coreAreas.size() > 1 ? "s" : "");
  ImGui::Separator();
  ImGui::BeginChild("##roster", ImVec2(0, std::min(360.0f, 28.0f * static_cast<float>(it->second.units.size()) + 8)));
  for (const CoreUnit& u : it->second.units) {
    ImGui::PushID(u.id.c_str());
    const int type = types_.find(u.type);
    bool on = std::find(deployPick_.begin(), deployPick_.end(), u.id) != deployPick_.end();
    ImGui::BeginDisabled(u.wounded || type < 0 || (!on && static_cast<int>(deployPick_.size()) >= scenario_.coreSlots));
    if (ImGui::Checkbox("##on", &on)) {
      if (on) deployPick_.push_back(u.id);
      else std::erase(deployPick_, u.id);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextColored(kGold, "%-3s", chevrons(u.rank()).c_str());
    ImGui::SameLine(80);
    ImGui::TextUnformatted(u.name.c_str());
    ImGui::SameLine(250);
    ImGui::TextDisabled("%s", type >= 0 ? types_.get(type).name.c_str() : u.type.c_str());
    ImGui::SameLine(400);
    if (u.wounded) ImGui::TextColored(ImVec4(1, 0.55f, 0.45f, 1), "wounded");
    else ImGui::TextDisabled("%s, %d mission%s", rankName(u.rank()), u.missions, u.missions == 1 ? "" : "s");
    if (ImGui::IsItemHovered() && !u.medals.empty()) {
      std::string m;
      for (const std::string& x : u.medals) m += x + "\n";
      ImGui::SetTooltip("%s", m.c_str());
    }
    ImGui::PopID();
  }
  ImGui::EndChild();
  ImGui::Text("%zu of %d chosen", deployPick_.size(), scenario_.coreSlots);
  if (ImGui::Button("Begin the mission", ImVec2(-1, 32))) finishDeployment();
  ImGui::End();
}

void GameScene::drawCoreDemo() {
  if (!coreDemo_) return;
  CampaignInfo c;
  c.id = "core_demo";
  c.title = "Demo campaign";
  for (int i = 0; i < 7; ++i) {
    MissionInfo m;
    m.id = "m" + std::to_string(i);
    m.title = std::string("Mission ") + static_cast<char>('A' + i);
    m.date = std::to_string(6 + i * 3) + " June";
    c.missions.push_back(m);
  }
  progress_.done["core_demo"] = {"m0", "m1", "m2"};
  ImGui::SetNextWindowPos(ImVec2(12, 60));
  ImGui::SetNextWindowSize(ImVec2(520, 0));
  ImGui::Begin("Campaign map (demo)", nullptr, ImGuiWindowFlags_NoSavedSettings);
  drawCampaignMap(c);
  ImGui::End();
  ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 652, 60));
  ImGui::SetNextWindowSize(ImVec2(640, 0));
  ImGui::Begin("Your company (demo)", nullptr, ImGuiWindowFlags_NoSavedSettings);
  drawCompany("core_demo");
  ImGui::End();
}

void GameScene::drawCompany(const std::string& campaign) {
  CoreForce& f = progress_.core[campaign];
  ImGui::TextColored(kGold, "%s  Your company", emblemIcon(f.emblem));
  ImGui::SameLine();
  ImGui::TextDisabled("(%zu men and vehicles)", f.units.size());
  ImGui::TextUnformatted("Emblem:");
  bool changed = false;
  for (const char* e : kEmblems) {
    ImGui::SameLine();
    const bool on = f.emblem == e;
    if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.45f, 0.22f, 1));
    if (ImGui::Button((std::string(emblemIcon(e)) + "##" + e).c_str())) {
      f.emblem = e;
      changed = true;
    }
    if (on) ImGui::PopStyleColor();
  }
  if (f.units.empty()) {
    ImGui::TextWrapped("No one yet. Missions with a core force add their survivors to your company; they carry their "
                       "experience, rank and medals from mission to mission.");
  }
  ImGui::BeginChild("##company", ImVec2(0, 300), ImGuiChildFlags_Borders);
  for (CoreUnit& u : f.units) {
    ImGui::PushID(u.id.c_str());
    ImGui::TextColored(kGold, "%-3s", chevrons(u.rank()).c_str());
    ImGui::SameLine(40);
    ImGui::SetNextItemWidth(170);
    changed |= ImGui::InputText("##name", &u.name);
    ImGui::SameLine();
    const int type = types_.find(u.type);
    ImGui::TextDisabled("%s", type >= 0 ? types_.get(type).name.c_str() : u.type.c_str());
    ImGui::SameLine(360);
    ImGui::Text("%s, %d mission%s%s", rankName(u.rank()), u.missions, u.missions == 1 ? "" : "s", u.wounded ? ", wounded" : "");
    if (!u.medals.empty()) {
      ImGui::SameLine();
      ImGui::TextColored(kGold, ICON_STAR " %zu", u.medals.size());
      if (ImGui::IsItemHovered()) {
        std::string m;
        for (const std::string& x : u.medals) m += x + "\n";
        ImGui::SetTooltip("%s", m.c_str());
      }
    }
    ImGui::PopID();
  }
  ImGui::EndChild();
  if (changed && !ImGui::IsAnyItemActive()) saveProgress();
}

void GameScene::drawCampaignMap(const CampaignInfo& c) {
  // A sheet of map paper: a grid, the missions where they happened, the way the war went.
  const ImVec2 p0 = ImGui::GetCursorScreenPos();
  const float W = ImGui::GetContentRegionAvail().x, H = std::min(420.0f, W * 0.62f);
  ImGui::InvisibleButton("##campmap", ImVec2(W, H));
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(p0, ImVec2(p0.x + W, p0.y + H), IM_COL32(214, 200, 166, 255), 4);
  for (int i = 1; i < 10; ++i) {
    dl->AddLine(ImVec2(p0.x + W * i / 10, p0.y), ImVec2(p0.x + W * i / 10, p0.y + H), IM_COL32(150, 130, 96, 70));
    dl->AddLine(ImVec2(p0.x, p0.y + H * i / 10), ImVec2(p0.x + W, p0.y + H * i / 10), IM_COL32(150, 130, 96, 70));
  }
  // A river and a coast of the mind: soft curves so the sheet doesn't look empty (the same for a campaign every time).
  uint32_t seed = 2166136261u;
  for (char ch : c.id) seed = (seed ^ static_cast<uint8_t>(ch)) * 16777619u;
  auto rnd = [&]() {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>(seed >> 8) / 16777216.0f;
  };
  {
    std::vector<ImVec2> river;
    float y = H * (0.3f + rnd() * 0.4f);
    for (int i = 0; i <= 24; ++i) {
      y += (rnd() - 0.5f) * H * 0.06f;
      river.push_back(ImVec2(p0.x + W * i / 24.0f, p0.y + std::clamp(y, H * 0.1f, H * 0.9f)));
    }
    dl->AddPolyline(river.data(), static_cast<int>(river.size()), IM_COL32(110, 140, 170, 200), 0, 3.0f);
  }
  // Where each mission is: given in campaign.json ("map_pos"), else laid out along the campaign's course.
  const size_t n = c.missions.size();
  std::vector<ImVec2> at(n);
  for (size_t i = 0; i < n; ++i) {
    const MissionInfo& m = c.missions[i];
    float x = m.mapX, y = m.mapY;
    if (x < 0 || y < 0) {
      x = 0.08f + 0.84f * (n > 1 ? static_cast<float>(i) / static_cast<float>(n - 1) : 0.5f);
      y = 0.5f + 0.28f * std::sin(static_cast<float>(i) * 1.3f + static_cast<float>(seed % 7));
    }
    at[i] = ImVec2(p0.x + W * x, p0.y + H * y);
  }
  // The course of the war: the missions won, joined up in order, as a thick red line.
  std::vector<ImVec2> front;
  int next = -1;
  for (size_t i = 0; i < n; ++i) {
    const bool won = progress_.won(c.id, c.missions[i].id);
    if (won) front.push_back(at[i]);
    if (!won && next < 0 && progress_.open(c, i)) next = static_cast<int>(i);
  }
  for (size_t i = 0; i + 1 < n; ++i) dl->AddLine(at[i], at[i + 1], IM_COL32(120, 100, 70, 90), 1.5f);
  if (front.size() > 1) dl->AddPolyline(front.data(), static_cast<int>(front.size()), IM_COL32(170, 40, 30, 220), 0, 4.0f);
  if (next >= 0 && !front.empty()) {
    // The next push: a dashed arrow from the last won to the next.
    const ImVec2 a = front.back(), b = at[static_cast<size_t>(next)];
    for (int k = 0; k < 10; k += 2)
      dl->AddLine(ImVec2(a.x + (b.x - a.x) * k / 10, a.y + (b.y - a.y) * k / 10), ImVec2(a.x + (b.x - a.x) * (k + 1) / 10, a.y + (b.y - a.y) * (k + 1) / 10),
                  IM_COL32(170, 40, 30, 200), 3.0f);
  }
  const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 3.0f);
  for (size_t i = 0; i < n; ++i) {
    const MissionInfo& m = c.missions[i];
    const bool won = progress_.won(c.id, m.id), isNext = static_cast<int>(i) == next;
    const ImU32 fill = won ? IM_COL32(170, 40, 30, 255) : isNext ? IM_COL32(220, 170, 60, 255) : IM_COL32(120, 105, 80, 255);
    const float r = isNext ? 7.0f + 3.0f * pulse : 7.0f;
    dl->AddCircleFilled(at[i], r, fill);
    dl->AddCircle(at[i], r, IM_COL32(40, 30, 20, 255), 0, 1.5f);
    const std::string label = std::to_string(i + 1) + ". " + m.title + (m.date.empty() ? "" : "  (" + m.date + ")");
    dl->AddText(ImVec2(at[i].x + 10, at[i].y - 7), IM_COL32(50, 38, 24, won || isNext ? 255 : 170), label.c_str());
  }
  // The company, in the corner.
  const auto it = progress_.core.find(c.id);
  if (it != progress_.core.end() && !it->second.units.empty()) {
    int vets = 0;
    for (const CoreUnit& u : it->second.units) vets += u.rank() >= 2;
    const std::string s = std::string(emblemIcon(it->second.emblem)) + "  Your company: " + std::to_string(it->second.units.size()) +
                          " (" + std::to_string(vets) + " veterans)";
    dl->AddRectFilled(ImVec2(p0.x + 8, p0.y + H - 30), ImVec2(p0.x + 16 + ImGui::CalcTextSize(s.c_str()).x, p0.y + H - 8), IM_COL32(240, 230, 204, 230), 3);
    dl->AddText(ImVec2(p0.x + 12, p0.y + H - 27), IM_COL32(50, 38, 24, 255), s.c_str());
  }
}

}  // namespace legion
