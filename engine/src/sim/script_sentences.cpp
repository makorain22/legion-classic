// Pioneer Engine - every condition and action as a sentence with blanks.
//
// The Mission Maker writes triggers as sentences ("When {player} has at least
// {value} {unit} in {area}, phase {value} begins") whose blanks are picked
// from lists. A blank is a field's key in braces; `{key:a|b}` gives the words
// for a yes/no or a choice by its value; `{units}` stands for the units an
// action picks (by name, or by side, area and type). A test checks every
// entry has a sentence and every blank names one of its fields.
#include <algorithm>
#include <cstring>
#include <map>
#include <string>

#include "pioneer/sim/script_registry.hpp"
#include "pioneer/sim/unit_types.hpp"

namespace pioneer::script {

namespace {
const std::map<std::string, const char*>& conditionSentences() {
  static const std::map<std::string, const char*> m = {
      {"always", "the mission begins"},
      {"timer", "{value} have passed"},
      {"units_in_area", "{player} has at least {value} {unit} in {area}"},
      {"no_units_in_area", "{player} has no {unit} left in {area}"},
      {"unit_count_at_most", "{player} has at most {value} {unit} left on the map"},
      {"player_defeated", "{player} is defeated"},
      {"supplies", "{player} has at least {value} supplies"},
      {"trigger_fired", "{trigger} fired at least {value} ago"},
      {"unit_count_at_least", "{player} has at least {value} {unit} on the map"},
      {"in_cover", "{player} has at least {value} men in cover"},
      {"order_given", "{player} has given {order} orders at least {value} times"},
      {"flag_at_least", "campaign flag {text} is at least {value}"},
      {"named_alive", "{text} is alive"},
      {"named_dead", "{text} is dead"},
      {"named_in_area", "at least {value} of {text} are in {area}"},
      {"named_health_below", "{text} is below {value} health"},
      {"structures_at_most", "{player} has at most {value} {unit} buildings in {area}"},
      {"structures_at_least", "{player} has at least {value} {unit} buildings in {area}"},
      {"units_in_area_at_most", "{player} has at most {value} {unit} in {area}"},
      {"area_controlled", "{player} holds {area} with at least {value} units and no enemy there"},
      {"countdown_done", "the clock {text} runs out"},
      {"countdown_below", "the clock {text} has at most {value} left"},
      {"counter_at_least", "counter {text} is at least {value}"},
      {"counter_at_most", "counter {text} is at most {value}"},
      {"kills_at_least", "{player} has destroyed at least {value} enemies"},
      {"losses_at_least", "{player} has lost at least {value} units"},
      {"objective_done", "{value} is done"},
      {"objective_failed", "{value} has failed"},
      {"difficulty_at_least", "the mission is played on {value} or harder"},
      {"chance", "a {value} chance comes up"},
      {"supplies_at_most", "{player} has at most {value} supplies"},
      {"health_below", "{player}'s {unit} in {area} are below {value} health together"},
      {"allied_with", "{player} is allied with {value}"},
      {"phase_is", "the mission is in phase {value}"},
      {"phase_elapsed", "the phase has run for {value}"},
      {"goal_done", "the goal {value} is done"},
      {"goal_failed", "the goal {value} has failed"},
      {"script_says", "the Lua function {text} says yes"},
      {"support_ready", "{player}'s call-in {text} is ready"},
      {"support_used", "{player} has called {text} at least {value} times"},
      {"sequence_playing", "scene {value} is playing"},
      {"sequence_done", "scene {value} has played"},
      {"named_lost_percent", "{text} have lost {value} of their men"},
      {"prisoners_at_least", "{player} holds at least {value} prisoners in {area}"},
  };
  return m;
}

const std::map<std::string, const char*>& actionSentences() {
  static const std::map<std::string, const char*> m = {
      {"message", "{player} reads {text}"},
      {"add_objective", "{player} gets the {value:main|optional} objective {text} at {area}"},
      {"complete_objective", "{value} is done"},
      {"fail_objective", "{value} fails"},
      {"victory", "{player} wins"},
      {"defeat", "{player} loses"},
      {"spawn_units", "{value} {unit} of {player} appear in {area}"},
      {"give_supplies", "{player} gets {value} supplies"},
      {"reveal_area", "{player} can see {area}"},
      {"attack_move", "{units} attack towards {area2}"},
      {"move_units", "{units} move to {area2}"},
      {"change_owner", "{units} go over to {player2}"},
      {"kill_units", "{units} are destroyed"},
      {"enable_trigger", "{trigger} is switched on"},
      {"disable_trigger", "{trigger} is switched off"},
      {"set_computer", "{player} is played by {value:a human|the computer (easy)|the computer (normal)|the computer (hard)}"},
      {"camera_to", "{player}'s view jumps to {area}"},
      {"hint", "{player} sees the hint {text}"},
      {"highlight", "{player}'s interface element {text} glows"},
      {"lock_build", "{player} can no longer build {unit}"},
      {"unlock_build", "{player} can build {unit} again"},
      {"set_flag", "campaign flag {text} becomes {value}"},
      {"countdown", "a clock {text} starts at {value} for {player}"},
      {"stop_countdown", "the clock {text} is taken away"},
      {"pause_countdown", "the clock {text} {value:runs on|is paused}"},
      {"set_play_area", "the battle for {player} is confined to {area}"},
      {"name_units", "{value:all} of {player}'s {unit} in {area} are called {text}"},
      {"set_invulnerable", "{units} {value:can be hurt again|can't be hurt}"},
      {"set_ai_control", "{units} {value:are left to the script|are commanded by the computer}"},
      {"set_targetable", "{units} {value:are ignored by the enemy|are targets again}"},
      {"set_locked", "{units} {value:take orders again|take no orders}"},
      {"set_health", "{units} have {value} of their health"},
      {"damage_units", "{units} lose {value} of their health"},
      {"set_stance", "{units} {value:are aggressive|hold their ground|hold their fire}"},
      {"patrol", "{units} patrol to {area2} and back"},
      {"garrison", "{units} take cover in {area2}"},
      {"evacuate", "the men of {player} in {area} come out of their buildings"},
      {"bind_units", "{units} are bound into one fighting unit"},
      {"barrage", "{value} shells of {text} fired by {player} fall on {area}"},
      {"set_alliance", "{player} becomes {value:the enemy|an ally} of {player2}"},
      {"ai_attack", "the computer playing {player} attacks {area}"},
      {"ai_defend", "the computer playing {player} defends {area}"},
      {"ai_free", "the computer playing {player} picks its own targets"},
      {"ai_behaviour", "the computer playing {player} {value:may not|may} {text}"},
      {"ai_wave_size", "the computer playing {player} attacks with {value} of its force"},
      {"set_counter", "counter {text} becomes {value}"},
      {"add_counter", "counter {text} goes up by {value}"},
      {"add_flag", "campaign flag {text} goes up by {value}"},
      {"spawn_from_flag", "as many {unit} as flag {text} says (at most {value}) appear for {player} in {area}"},
      {"transmission", "{player} hears on the radio {text}, shown {value:as long as it needs}"},
      {"cinematic", "{player}'s screen {value:goes back to play|turns cinematic}"},
      {"camera_pan", "{player}'s view glides to {area} over {value}"},
      {"mark_area", "{player} sees a {value:goal|danger|note} marker {text} on {area}"},
      {"clear_marker", "the marker {text} is taken away"},
      {"play_sound", "{player} hears {text} at {area}"},
      {"play_music", "{player} hears the music {text}"},
      {"set_income_rate", "{player}'s income runs at {value}"},
      {"add_logistics_point", "a logistics point appears in {area}"},
      {"fire_trigger", "{trigger} runs now"},
      {"reset_trigger", "{trigger} can fire again"},
      {"hide_objective", "{value} is taken off the list"},
      {"spawn_named", "{value} {unit} of {player} called {text} appear in {area}"},
      {"freeze_water", "the water in {area} freezes"},
      {"break_ice", "the ice in {area} breaks"},
      {"flood_area", "{area} floods"},
      {"drain_area", "{area} is drained"},
      {"goto_phase", "phase {value} begins"},
      {"send_wave", "the wave {value} is sent"},
      {"follow_path", "{units} follow the path {value} {player2:without stopping|fighting on the way}"},
      {"call_script", "the Lua function {text} is called with {value}"},
      {"set_time_of_day", "the time becomes {text}, the clock running {value} times as fast"},
      {"set_weather", "the weather turns to {text} over {value}"},
      {"support_enable", "{player}'s call-in {text} is {value:closed|open|left to the rules}"},
      {"support_charges", "{player}'s call-in {text} holds {value} charges"},
      {"support_call", "{player}'s call-in {text} comes down on {area}"},
      {"landing", "landing craft put {text} of {player} ashore near {area}"},
      {"flyover", "{value} {player2} planes of {player} fly over {area} from {area2}"},
      {"dogfight", "fighters of {player} fight over {area} for {value}"},
      {"plane_crash", "a {player2} plane of {player} comes down in {area} from {area2}"},
      {"play_sequence", "scene {value} plays"},
      {"stop_sequence", "scene {value} stops ({player2:stopped where it is|skipped to its end})"},
      {"surrender", "{units} surrender"},
      {"withdraw", "{units} withdraw to {area2}"},
      {"rout", "{units} break and run"},
      {"demolish", "the bridges in {area} are blown"},
      {"call_reinforcements", "reinforcement call-in {value} arrives"},
      {"send_train", "a {player2} of {player} named {text} runs along railway {value}"},
      {"stop_train", "the train {text} {value:stops|runs on}"},
  };
  return m;
}
}  // namespace

const char* sentence(const Entry& e) {
  const auto& m = e.action ? actionSentences() : conditionSentences();
  auto it = m.find(e.id);
  return it == m.end() ? "" : it->second;
}

std::vector<SentencePart> sentenceParts(const Entry& e) {
  std::vector<SentencePart> out;
  const std::string s = sentence(e);
  size_t i = 0;
  while (i < s.size()) {
    const size_t open = s.find('{', i);
    if (open == std::string::npos) {
      out.push_back({s.substr(i), -1, {}, false});
      break;
    }
    if (open > i) out.push_back({s.substr(i, open - i), -1, {}, false});
    const size_t close = s.find('}', open);
    if (close == std::string::npos) {
      out.push_back({s.substr(open), -1, {}, false});
      break;
    }
    std::string inner = s.substr(open + 1, close - open - 1);
    SentencePart p;
    p.field = -2;  // a blank that names no field (an error the test reports)
    const size_t colon = inner.find(':');
    if (colon != std::string::npos) {
      std::string words = inner.substr(colon + 1);
      inner.resize(colon);
      size_t a = 0;
      while (true) {
        const size_t bar = words.find('|', a);
        p.words.push_back(words.substr(a, bar == std::string::npos ? std::string::npos : bar - a));
        if (bar == std::string::npos) break;
        a = bar + 1;
      }
    }
    p.text = inner;
    if (inner == "units") {
      p.units = true;
      p.field = -1;
    } else {
      for (size_t f = 0; f < e.fields.size(); ++f)
        if (inner == e.fields[f].key) {
          p.field = static_cast<int>(f);
          break;
        }
    }
    out.push_back(std::move(p));
    i = close + 1;
  }
  return out;
}

std::vector<int> unitPickFields(const Entry& e) {
  std::vector<int> out;
  if (!e.takesUnits) return out;
  std::vector<int> named;
  for (const SentencePart& p : sentenceParts(e))
    if (p.field >= 0) named.push_back(p.field);
  for (size_t i = 0; i < e.fields.size(); ++i) {
    const Field& f = e.fields[i];
    const bool pick = (f.slot == Slot::Text && f.kind == Kind::UnitName && f.optional) || f.slot == Slot::Player ||
                      f.slot == Slot::Area || f.slot == Slot::UnitType;
    if (pick && std::find(named.begin(), named.end(), static_cast<int>(i)) == named.end()) out.push_back(static_cast<int>(i));
  }
  return out;
}

namespace {
std::string seconds(int32_t v) {
  if (v < 60) return std::to_string(v) + (v == 1 ? " second" : " seconds");
  if (v % 60 == 0) return std::to_string(v / 60) + (v == 60 ? " minute" : " minutes");
  return std::to_string(v / 60) + " min " + std::to_string(v % 60) + " s";
}
std::string side(int32_t p, const SentenceContext& ctx, bool anyAllowed) {
  if (p == ANY_PLAYER) return anyAllowed ? "every side" : "(choose a side)";
  if (p >= 0 && static_cast<size_t>(p) < ctx.sideNames.size() && !ctx.sideNames[static_cast<size_t>(p)].empty())
    return ctx.sideNames[static_cast<size_t>(p)];
  return "side " + std::to_string(p + 1);
}
std::string quoted(const std::string& t, size_t most = 48) {
  if (t.size() <= most) return "\"" + t + "\"";
  size_t cut = t.rfind(' ', most);
  if (cut == std::string::npos || cut < most / 2) cut = most;
  return "\"" + t.substr(0, cut) + "...\"";
}
template <class T>
std::string objectiveText(int32_t n, const SentenceContext& ctx) {
  // Objectives are numbered in the order their 'add objective' actions appear.
  if (ctx.script) {
    int k = 0;
    for (const Trigger& t : ctx.script->triggers)
      for (const Action& a : t.actions)
        if (a.type == ActionType::AddObjective) {
          if (k == n) return "objective " + quoted(a.text, 36);
          ++k;
        }
  }
  return "objective " + std::to_string(n + 1);
}
template <class T>
std::string fieldWords(const Field& f, const std::vector<std::string>& words, const T& item, const SentenceContext& ctx) {
  const ScenarioScript* s = ctx.script;
  if (f.slot == Slot::Text) {
    const std::string& t = item.text;
    switch (f.kind) {
      case Kind::Text:
        return t.empty() ? "(words)" : quoted(t);
      case Kind::UnitName:
        return t.empty() ? "(a name)" : "'" + t + "'";
      case Kind::UnitList:
        return t.empty() ? "(units)" : t;
      case Kind::Weapon:
        return t.empty() ? "a field gun" : t;
      case Kind::Music:
        return t.empty() ? "chosen by the battle" : t;
      case Kind::Support:
        if (ctx.types && !t.empty() && t != "all") {
          const int i = ctx.types->support().find(t);
          if (i >= 0) return ctx.types->support().get(i).name;
        }
        return t.empty() ? (f.optional ? "any call-in" : "(a call-in)") : t == "all" ? "every call-in" : t;
      default:
        return t.empty() ? (f.optional ? "(none)" : "(" + std::string(f.label) + ")") : "'" + t + "'";
    }
  }
  const int32_t v = get(item, f.slot);
  if (!words.empty()) {
    const int32_t at = f.kind == Kind::Choice ? v - f.min : v;
    if (at >= 0 && static_cast<size_t>(at) < words.size()) return words[static_cast<size_t>(at)];
  }
  switch (f.kind) {
    case Kind::Player:
      return side(v, ctx, false);
    case Kind::PlayerOrAny:
      return side(v, ctx, true);
    case Kind::Area:
      return s && v >= 0 && static_cast<size_t>(v) < s->areas.size() ? s->areas[static_cast<size_t>(v)].name : "(an area)";
    case Kind::AreaOrMap:
      return s && v >= 0 && static_cast<size_t>(v) < s->areas.size() ? s->areas[static_cast<size_t>(v)].name : "the whole map";
    case Kind::Seconds:
      return seconds(v);
    case Kind::Percent:
      return std::to_string(v) + "%";
    case Kind::Bool:
      return v ? "yes" : "no";
    case Kind::Choice: {
      std::vector<std::string> names;
      for (const char* p = f.choices; *p;) {
        const char* end = std::strchr(p, '|');
        names.emplace_back(end ? std::string(p, end) : std::string(p));
        if (!end) break;
        p = end + 1;
      }
      const int32_t at = v - f.min;
      return at >= 0 && static_cast<size_t>(at) < names.size() ? names[static_cast<size_t>(at)] : std::to_string(v);
    }
    case Kind::UnitType:
      if (ctx.types && v >= 0 && v < static_cast<int32_t>(ctx.types->size())) return ctx.types->get(v).name;
      return f.optional ? "units" : "(a unit type)";
    case Kind::Trigger:
      return s && v >= 0 && static_cast<size_t>(v) < s->triggers.size() ? "'" + s->triggers[static_cast<size_t>(v)].name + "'"
                                                                       : "(a trigger)";
    case Kind::Phase:
      return s && v >= 0 && static_cast<size_t>(v) < s->phases.size() ? "'" + s->phases[static_cast<size_t>(v)].name + "'"
                                                                     : std::to_string(v + 1);
    case Kind::Wave:
      return s && v >= 0 && static_cast<size_t>(v) < s->waves.size() ? "'" + s->waves[static_cast<size_t>(v)].name + "'" : "(a wave)";
    case Kind::Path:
      return s && v >= 0 && static_cast<size_t>(v) < s->paths.size() ? "'" + s->paths[static_cast<size_t>(v)].name + "'" : "(a path)";
    case Kind::Goal:
      return s && v >= 0 && static_cast<size_t>(v) < s->goals.size() ? quoted(s->goals[static_cast<size_t>(v)].text, 36) : "(a goal)";
    case Kind::Sequence:
      if (v < 0) return "every scene";
      return s && static_cast<size_t>(v) < s->sequences.size() ? "'" + s->sequences[static_cast<size_t>(v)].name + "'" : "(a scene)";
    case Kind::Objective:
      return objectiveText<T>(v, ctx);
    case Kind::Order: {
      if (v < 0) return "any";
      const char* id = orderId(v);
      return id && *id ? std::string(id) : std::to_string(v);
    }
    default:
      return std::to_string(v);
  }
}
template <class T>
std::string unitsWords(const Entry& e, const T& item, const SentenceContext& ctx) {
  if (!item.text.empty()) {
    for (int i : unitPickFields(e))
      if (e.fields[static_cast<size_t>(i)].slot == Slot::Text) return "the units called '" + item.text + "'";
  }
  std::string who, what = "units", where;
  for (int i : unitPickFields(e)) {
    const Field& f = e.fields[static_cast<size_t>(i)];
    if (f.slot == Slot::Player) who = get(item, f.slot) == ANY_PLAYER ? "every side's" : side(get(item, f.slot), ctx, true) + "'s";
    if (f.slot == Slot::UnitType) what = fieldWords(f, {}, item, ctx);
    if (f.slot == Slot::Area && get(item, f.slot) >= 0) where = " in " + fieldWords(f, {}, item, ctx);
  }
  return (who.empty() ? std::string() : who + " ") + what + where;
}
template <class T>
std::string blank(const Entry& e, const SentencePart& p, const T& item, const SentenceContext& ctx) {
  if (p.units) return unitsWords(e, item, ctx);
  if (p.field < 0 || static_cast<size_t>(p.field) >= e.fields.size()) return "(?)";
  return fieldWords(e.fields[static_cast<size_t>(p.field)], p.words, item, ctx);
}
template <class T>
std::string whole(const Entry& e, const T& item, const SentenceContext& ctx) {
  std::string out;
  for (const SentencePart& p : sentenceParts(e)) out += p.blank() || p.field == -2 ? blank(e, p, item, ctx) : p.text;
  return out;
}
}  // namespace

std::string blankWords(const Entry& e, const SentencePart& part, const Condition& c, const SentenceContext& ctx) {
  return blank(e, part, c, ctx);
}
std::string blankWords(const Entry& e, const SentencePart& part, const Action& a, const SentenceContext& ctx) {
  return blank(e, part, a, ctx);
}
std::string sentenceText(const Condition& c, const SentenceContext& ctx) {
  const std::string s = whole(entry(c.type), c, ctx);
  return c.negate ? "not (" + s + ")" : s;
}
std::string sentenceText(const Action& a, const SentenceContext& ctx) { return whole(entry(a.type), a, ctx); }

std::string triggerSentence(const Trigger& t, const SentenceContext& ctx) {
  std::string out = "When ";
  if (t.conditions.empty()) out += "nothing (it never fires)";
  for (size_t i = 0; i < t.conditions.size(); ++i) {
    if (i) out += i + 1 == t.conditions.size() ? (t.any ? " or " : " and ") : ", ";
    out += sentenceText(t.conditions[i], ctx);
  }
  out += ": ";
  if (t.actions.empty()) out += "nothing happens";
  for (size_t i = 0; i < t.actions.size(); ++i) {
    if (i) out += i + 1 == t.actions.size() ? " and " : ", ";
    out += sentenceText(t.actions[i], ctx);
  }
  out += ".";
  if (!out.empty()) out[0] = 'W';
  return out;
}

}  // namespace pioneer::script
