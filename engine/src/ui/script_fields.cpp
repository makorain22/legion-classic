#include "pioneer/ui/script_fields.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "pioneer/core/weather.hpp"
#include "pioneer/sim/unit_types.hpp"
#include "pioneer/ui/fonts.hpp"

namespace pioneer::ui {

namespace {
// A list to pick one of by number, with an optional entry for "none" (-1).
bool pickIndex(const char* id, int32_t& v, size_t count, const char* none, const std::function<std::string(size_t)>& name) {
  bool changed = false;
  const std::string now = v >= 0 && static_cast<size_t>(v) < count ? name(static_cast<size_t>(v)) : (v < 0 && none ? none : "(choose)");
  if (ImGui::BeginCombo(id, now.c_str())) {
    if (none && ImGui::Selectable(none, v < 0)) {
      v = -1;
      changed = true;
    }
    for (size_t i = 0; i < count; ++i) {
      ImGui::PushID(static_cast<int>(i));
      if (ImGui::Selectable(name(i).c_str(), v == static_cast<int32_t>(i))) {
        v = static_cast<int32_t>(i);
        changed = true;
      }
      ImGui::PopID();
    }
    if (count == 0 && !none) ImGui::TextDisabled("(the mission has none yet)");
    ImGui::EndCombo();
  }
  return changed;
}

bool pickUnitType(const char* id, int32_t& v, bool optional, const UnitTypeRegistry* types) {
  if (!types) return ImGui::InputInt(id, &v);
  bool changed = false;
  const std::string now = v >= 0 && v < static_cast<int32_t>(types->size()) ? types->get(v).name : (optional ? "Any" : "(choose)");
  if (ImGui::BeginCombo(id, now.c_str(), ImGuiComboFlags_HeightLarge)) {
    static std::string filter;
    if (ImGui::IsWindowAppearing()) {
      filter.clear();
      ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", "type to search", &filter);
    std::string f = filter;
    std::transform(f.begin(), f.end(), f.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (optional && f.empty() && ImGui::Selectable("Any", v < 0)) {
      v = -1;
      changed = true;
    }
    for (int32_t i = 0; i < static_cast<int32_t>(types->size()); ++i) {
      const UnitTypeDef& d = types->get(i);
      std::string hay = d.name + " " + d.id;
      std::transform(hay.begin(), hay.end(), hay.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      if (!f.empty() && hay.find(f) == std::string::npos) continue;
      ImGui::PushID(i);
      if (ImGui::Selectable((d.name + "##t").c_str(), v == i)) {
        v = i;
        changed = true;
      }
      ImGui::SameLine();
      ImGui::TextDisabled("%s", d.id.c_str());
      ImGui::PopID();
    }
    ImGui::EndCombo();
  }
  return changed;
}

bool negated(const Condition& c) { return c.negate; }
bool negated(const Action&) { return false; }

std::string sideLabel(int p, const ScriptFieldContext& ctx) {
  std::string n = "Side " + std::to_string(p + 1);
  if (p >= 0 && static_cast<size_t>(p) < ctx.sideNames.size() && !ctx.sideNames[static_cast<size_t>(p)].empty())
    n += " (" + ctx.sideNames[static_cast<size_t>(p)] + ")";
  return n;
}

// One field's widget (no label), at the width already set.
template <class T>
bool editOne(const script::Field& f, T& item, const ScriptFieldContext& ctx) {
  using script::Kind;
  bool changed = false;
  const ScenarioScript empty;
  const ScenarioScript& s = ctx.script ? *ctx.script : empty;
  {
    if (f.slot == script::Slot::Text && f.kind == Kind::Weather) {
      Weather w = Weather::Clear;
      const bool known = weatherFromId(item.text, w);
      if (ImGui::BeginCombo("##v", known ? weatherName(w) : "(choose)")) {
        for (int i = 0; i < kWeatherCount; ++i)
          if (ImGui::Selectable(weatherName(static_cast<Weather>(i)), known && static_cast<int>(w) == i)) {
            item.text = weatherId(static_cast<Weather>(i));
            changed = true;
          }
        ImGui::EndCombo();
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", f.help);
      return changed;
    }
    if (f.slot == script::Slot::Text && f.kind == Kind::Support && ctx.types && ctx.types->support().size() > 0) {
      // A call-in from the rules (9.14), by name.
      const SupportRegistry& sr = ctx.types->support();
      const int now = sr.find(item.text);
      if (ImGui::BeginCombo("##v", now >= 0 ? sr.get(now).name.c_str() : (item.text.empty() ? "(choose)" : item.text.c_str()))) {
        for (size_t i = 0; i < sr.size(); ++i) {
          const SupportPowerDef& d = sr.get(static_cast<int>(i));
          const std::string label = d.name + "  (" + d.id + ")";
          if (ImGui::Selectable(label.c_str(), now == static_cast<int>(i))) {
            item.text = d.id;
            changed = true;
          }
        }
        ImGui::EndCombo();
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", f.help);
      return changed;
    }
    if (f.slot == script::Slot::Text && f.kind == Kind::UnitList) {
      // "ger_rifleman*6, ger_halftrack": typed, checked as you go.
      changed |= ImGui::InputTextWithHint("##v", "ger_rifleman*6, ger_halftrack", &item.text);
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", f.help);
      if (ctx.types && !item.text.empty()) {
        std::vector<std::pair<int, int>> list;
        std::string err;
        if (!parseUnitList(item.text, *ctx.types, list, &err)) ImGui::TextColored(ImVec4(1, 0.45f, 0.35f, 1), "%s", err.c_str());
      }
      return changed;
    }
    if (f.slot == script::Slot::Text && f.kind == Kind::TimeOfDay) {
      // A slider in steps of a quarter of an hour, or typed exactly (hh:mm).
      int minute = 12 * 60;
      const bool valid = parseTimeOfDay(item.text, minute);
      int quarter = minute / 15;
      const std::string now = formatTimeOfDay(minute);
      ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.62f);
      if (ImGui::SliderInt("##q", &quarter, 0, 24 * 4 - 1, valid ? now.c_str() : "(hh:mm)")) {
        item.text = formatTimeOfDay(quarter * 15);
        changed = true;
      }
      ImGui::SameLine();
      ImGui::SetNextItemWidth(-1);
      changed |= ImGui::InputTextWithHint("##v", "hh:mm", &item.text);
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", f.help);
      return changed;
    }
    if (f.slot == script::Slot::Text) {
      if (f.kind == Kind::Text) changed |= ImGui::InputTextMultiline("##v", &item.text, ImVec2(-1, ImGui::GetTextLineHeight() * 3.2f));
      else changed |= ImGui::InputTextWithHint("##v", f.optional ? "(none)" : f.label, &item.text);
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", f.help);
      return changed;
    }
    int32_t v = script::get(item, f.slot);
    bool ch = false;
    switch (f.kind) {
      case Kind::Player:
      case Kind::PlayerOrAny: {
        const bool any = f.kind == Kind::PlayerOrAny;
        const std::string now = v == ANY_PLAYER ? (any ? "Everyone" : "(choose)") : sideLabel(v, ctx);
        if (ImGui::BeginCombo("##v", now.c_str())) {
          if (any && ImGui::Selectable("Everyone", v == ANY_PLAYER)) {
            v = ANY_PLAYER;
            ch = true;
          }
          for (int p = 0; p < 8; ++p)
            if (ImGui::Selectable(sideLabel(p, ctx).c_str(), v == p)) {
              v = p;
              ch = true;
            }
          ImGui::EndCombo();
        }
        break;
      }
      case Kind::Area:
      case Kind::AreaOrMap:
        ch = pickIndex("##v", v, s.areas.size(), f.kind == Kind::AreaOrMap ? "(none / the whole map)" : nullptr, [&](size_t i) { return s.areas[i].name; });
        break;
      case Kind::Trigger:
        ch = pickIndex("##v", v, s.triggers.size(), nullptr, [&](size_t i) { return s.triggers[i].name; });
        break;
      case Kind::Phase:
        ch = pickIndex("##v", v, s.phases.size(), nullptr, [&](size_t i) { return std::to_string(i) + ": " + s.phases[i].name; });
        break;
      case Kind::Wave:
        ch = pickIndex("##v", v, s.waves.size(), nullptr, [&](size_t i) { return std::to_string(i) + ": " + s.waves[i].name; });
        break;
      case Kind::Path:
        ch = pickIndex("##v", v, s.paths.size(), nullptr, [&](size_t i) { return std::to_string(i) + ": " + s.paths[i].name; });
        break;
      case Kind::Goal:
        ch = pickIndex("##v", v, s.goals.size(), nullptr, [&](size_t i) { return std::to_string(i) + ": " + s.goals[i].text; });
        break;
      case Kind::Sequence:
        ch = pickIndex("##v", v, s.sequences.size(), f.min < 0 ? "(every scene playing)" : nullptr,
                       [&](size_t i) { return std::to_string(i) + ": " + s.sequences[i].name; });
        break;
      case Kind::UnitType:
        ch = pickUnitType("##v", v, f.optional, ctx.types);
        break;
      case Kind::Bool: {
        bool on = v != 0;
        if (ImGui::Checkbox("##v", &on)) {
          v = on ? 1 : 0;
          ch = true;
        }
        break;
      }
      case Kind::Choice: {
        std::vector<std::string> names;
        for (const char* p = f.choices; *p;) {
          const char* end = std::strchr(p, '|');
          names.emplace_back(end ? std::string(p, end) : std::string(p));
          if (!end) break;
          p = end + 1;
        }
        int32_t at = v - f.min;
        ch = pickIndex("##v", at, names.size(), nullptr, [&](size_t i) { return names[i]; });
        v = at + f.min;
        break;
      }
      case Kind::Percent:
        ch = ImGui::SliderInt("##v", &v, f.min, f.max, "%d%%", ImGuiSliderFlags_AlwaysClamp);
        break;
      case Kind::Order: {
        const std::string now = v < 0 ? "Any order" : orderId(v);
        if (ImGui::BeginCombo("##v", now.c_str())) {
          if (ImGui::Selectable("Any order", v < 0)) {
            v = -1;
            ch = true;
          }
          for (int o = 0; o < 32; ++o) {
            const char* id = orderId(o);
            if (!id || !*id) continue;
            if (ImGui::Selectable(id, v == o)) {
              v = o;
              ch = true;
            }
          }
          ImGui::EndCombo();
        }
        break;
      }
      default:  // numbers: plain, seconds, objective numbers
        ch = ImGui::InputInt("##v", &v, 1, f.kind == Kind::Seconds ? 30 : 10);
        if (ch) v = std::clamp(v, f.min, f.max);
        break;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", f.help);
    if (ch) {
      script::set(item, f.slot, v);
      changed = true;
    }
  }
  return changed;
}

template <class T>
bool editAll(const script::Entry& e, T& item, const ScriptFieldContext& ctx) {
  bool changed = false;
  const float labelW = px(ctx.labelWidth);
  ImGui::PushID(e.id);
  for (const script::Field& f : e.fields) {
    ImGui::PushID(f.key);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(f.label);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s%s", f.help, f.optional ? "\n(may be left empty)" : "");
    ImGui::SameLine(labelW);
    ImGui::SetNextItemWidth(-1);
    changed |= editOne(f, item, ctx);
    ImGui::PopID();
  }
  ImGui::PopID();
  return changed;
}

// The line as a sentence: words, and blanks that open a picker when clicked.
template <class T>
bool sentenceAll(const script::Entry& e, T& item, const ScriptFieldContext& ctx, const char* lead) {
  bool changed = false;
  script::SentenceContext sc;
  sc.script = ctx.script;
  sc.types = ctx.types;
  sc.sideNames = ctx.sideNames;
  const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
  const float left = ImGui::GetCursorScreenPos().x;
  const float space = ImGui::CalcTextSize(" ").x;
  bool first = true;
  auto place = [&](float w) {
    if (first) {
      first = false;
      return;
    }
    ImGui::SameLine(0, 0);
    if (ImGui::GetCursorScreenPos().x + space + w > right) ImGui::NewLine();
    else ImGui::SameLine(0, space);
  };
  ImGui::PushID(&item);
  if (lead && *lead) {
    place(ImGui::CalcTextSize(lead).x);
    ImGui::TextColored(ImVec4(0.55f, 0.75f, 0.95f, 1), "%s", lead);
  }
  if (negated(item)) {
    place(ImGui::CalcTextSize("not").x);
    ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "not");
  }
  int b = 0;
  for (const script::SentencePart& p : script::sentenceParts(e)) {
    if (!p.blank()) {
      // Plain words, one at a time so the line wraps.
      size_t i = 0;
      const std::string& t = p.text;
      while (i < t.size()) {
        while (i < t.size() && t[i] == ' ') ++i;
        size_t j = t.find(' ', i);
        if (j == std::string::npos) j = t.size();
        if (j > i) {
          const std::string w = t.substr(i, j - i);
          place(ImGui::CalcTextSize(w.c_str()).x);
          ImGui::TextUnformatted(w.c_str());
        }
        i = j;
      }
      continue;
    }
    const std::string words = script::blankWords(e, p, item, sc);
    const ImVec2 size = ImGui::CalcTextSize(words.c_str());
    place(size.x);
    ImGui::PushID(b++);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##blank", ImVec2(size.x, ImGui::GetTextLineHeight()));
    const bool hover = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool unset = words.size() > 1 && words.front() == '(' && words.back() == ')';
    const ImU32 col = unset ? IM_COL32(255, 120, 90, 255) : hover ? IM_COL32(255, 230, 150, 255) : IM_COL32(236, 196, 96, 255);
    if (hover) dl->AddRectFilled(ImVec2(at.x - 2, at.y - 1), ImVec2(at.x + size.x + 2, at.y + size.y + 1), IM_COL32(236, 196, 96, 40), 3);
    dl->AddText(at, col, words.c_str());
    dl->AddLine(ImVec2(at.x, at.y + size.y), ImVec2(at.x + size.x, at.y + size.y), col, 1.0f);
    if (hover) {
      if (p.units) ImGui::SetTooltip("Which units: by name, or by side, area and type. Click to choose.");
      else ImGui::SetTooltip("%s\n%s", e.fields[static_cast<size_t>(p.field)].label, e.fields[static_cast<size_t>(p.field)].help);
    }
    if (clicked) ImGui::OpenPopup("##pick");
    if (ImGui::BeginPopup("##pick")) {
      std::vector<int> fs;
      if (p.units) fs = script::unitPickFields(e);
      else fs.push_back(p.field);
      for (int fi : fs) {
        const script::Field& f = e.fields[static_cast<size_t>(fi)];
        ImGui::PushID(fi);
        ImGui::TextUnformatted(f.label);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + px(320));
        ImGui::TextUnformatted(f.help);
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::SetNextItemWidth(px(f.kind == script::Kind::Text ? 360 : 260));
        changed |= editOne(f, item, ctx);
        ImGui::PopID();
        ImGui::Dummy(ImVec2(0, px(4)));
      }
      ImGui::EndPopup();
    }
    ImGui::PopID();
  }
  (void)left;
  ImGui::PopID();
  return changed;
}
}  // namespace

bool editFields(const script::Entry& e, Condition& c, const ScriptFieldContext& ctx) { return editAll(e, c, ctx); }
bool editFields(const script::Entry& e, Action& a, const ScriptFieldContext& ctx) { return editAll(e, a, ctx); }
bool editField(const script::Field& f, Condition& c, const ScriptFieldContext& ctx) { return editOne(f, c, ctx); }
bool editField(const script::Field& f, Action& a, const ScriptFieldContext& ctx) { return editOne(f, a, ctx); }
bool sentenceLine(const script::Entry& e, Condition& c, const ScriptFieldContext& ctx, const char* lead) {
  return sentenceAll(e, c, ctx, lead);
}
bool sentenceLine(const script::Entry& e, Action& a, const ScriptFieldContext& ctx, const char* lead) {
  return sentenceAll(e, a, ctx, lead);
}

}  // namespace pioneer::ui
