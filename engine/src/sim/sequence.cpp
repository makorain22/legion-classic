// Pioneer Engine - cutscenes and event sequences (9.23): the kinds of event,
// the presentation (camera and screen at any moment) and the templates.
// The simulation side is in sequence_run.cpp.
#include "pioneer/sim/sequence.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <tuple>

namespace pioneer::seq {

namespace {
using P = Param;
using K = ParamKind;

// Fields that come back again and again.
P to(const char* help = "Where: an area of the mission.", bool optional = false) { return {"to", "Area", K::Area, help, "", "", optional}; }
P at(const char* help = "Where: an area of the mission.") { return {"at", "Area", K::Area, help, "", "", false}; }
P secs(const char* def, const char* help = "How long it takes, in seconds.") { return {"seconds", "Seconds", K::Seconds, help, def}; }
P zoom(const char* help = "How near at the end: 1 is the player's own view, 2 twice as near, 0.5 twice as far. Empty: as it was.") {
  return {"zoom", "Zoom", K::Number, help, ""};
}
P unit(const char* help = "The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier).") {
  return {"unit", "Units", K::UnitName, help, "", "", false};
}
P text(const char* help) { return {"text", "Words", K::Text, help, "", "", false}; }
P who(const char* def = "") { return {"who", "Speaker", K::Text, "Who speaks (shown before the words). Empty: no name.", def}; }
P side(const char* def, const char* help) { return {"side", "Side", K::Side, help, def}; }
// The tests a wait or a branch can make.
std::vector<P> tests(bool branch) {
  std::vector<P> v = {
      {"test", "Wait until", K::Choice,
       "What to look at: named units arrived in an area, all dead, any alive; a campaign flag or a mission counter at "
       "least a number; the mission in a phase; an objective done.",
       "arrived", "arrived|dead|alive|flag|counter|phase|objective"},
      {"unit", "Units", K::UnitName, "For arrived, dead, alive: the name of the units."},
      {"to", "Area", K::Area, "For arrived: the area."},
      {"name", "Flag", K::Flag, "For flag and counter: its name."},
      {"value", "Number", K::Number, "Flag, counter: at least this. Phase, objective: its number. Arrived: at least this many (0: 1).", "1"},
  };
  if (branch) {
    v[0].label = "If";
    v[0].help = "What to test, once, when the timeline reaches it (as for Wait for).";
    v.push_back({"goto", "Then jump to", K::Seconds, "If it holds: the time (seconds from the start) to carry on from. Empty: carry on.", ""});
    v.push_back({"else", "Else jump to", K::Seconds, "If not: the time to carry on from. Empty: carry on.", ""});
  } else {
    v.push_back({"limit", "Give up after", K::Seconds, "Carry on anyway after this many seconds (0: wait for ever).", "60"});
  }
  return v;
}

std::vector<Kind> build() {
  std::vector<Kind> v;
  auto k = [&](const char* track, const char* id, const char* name, const char* summary, const char* example,
               std::vector<P> params, bool lasts = false) { v.push_back({track, id, name, summary, example, std::move(params), lasts}); };
  // --- Camera ----------------------------------------------------------------------
  k("camera", "cut", "Cut", "The view jumps to an area at once.", "Cut to 'Bridge', zoom 1.4, turned 30 degrees: the opening shot.",
    {to("Where the view jumps to."), zoom(), {"turn", "Turn", K::Number, "Degrees to turn the view round the spot (0: as the player had it).", "0"},
     {"pitch", "Height", K::Number, "Degrees the view looks down from (15 low over the ground .. 80 from above). Empty: as it was.", ""}});
  k("camera", "pan", "Pan", "The view glides to an area, easing in and out.", "Pan to 'Village' over 6 s as the column sets off.",
    {to("Where the view glides to."), secs("4"), zoom()}, true);
  k("camera", "dolly", "Dolly along a path", "The view travels along a path of the mission, smoothly through its points.",
    "Dolly along 'River road' over 12 s: the camera follows the route the attack will take.",
    {{"path", "Path", K::Path, "The path to travel along (Places page).", "", "", false}, secs("8"), zoom()}, true);
  k("camera", "orbit", "Orbit", "The view circles round a spot.", "Orbit 'Church' 120 degrees over 10 s while the title shows.",
    {to("The spot to circle (empty: where the view is).", true), secs("8"),
     {"degrees", "Degrees", K::Number, "How far round it goes (negative: the other way).", "90"}},
    true);
  k("camera", "crane", "Crane", "The view rises or sinks: it looks down more steeply or more level.", "Crane up to 70 degrees over 5 s to show the whole valley.",
    {secs("4"), {"pitch", "Height", K::Number, "Degrees the view looks down from at the end (15 low .. 80 from above).", "60"}, zoom()}, true);
  k("camera", "zoom", "Zoom", "The view moves nearer or farther.", "Zoom to 2 over 3 s onto the tank.", {secs("2"), {"zoom", "Zoom", K::Number, "How near at the end (1: the player's own view).", "1.5"}}, true);
  k("camera", "follow", "Follow", "The view keeps a named unit in the middle until the next camera event.",
    "Follow 'Lead tank' as it crosses the bridge.", {unit("The unit to follow (the first alive of that name)."), secs("6", "How long it is drawn on the timeline."), zoom()}, true);
  k("camera", "shake", "Shake", "The view shakes, strongly at first and dying away.", "Shake 1.5 s at strength 60 as the bridge goes up.",
    {secs("1.5"), {"strength", "Strength", K::Number, "Percent: 20 a distant blast, 100 a shell next door.", "50"}}, true);
  // --- Actors ------------------------------------------------------------------------
  k("actor", "spawn", "Spawn", "New units appear in an area and get a name, for the scene and after it.",
    "Spawn 4 'ger_rifleman' of side 1 in 'Wood edge' called 'Patrol'.",
    {{"unit", "Name", K::UnitName, "The name they get.", "", "", false}, {"type", "Unit type", K::UnitType, "What to create.", "", "", false},
     {"count", "How many", K::Number, "How many units.", "1"}, side("1", "Whose they are."), at("Where they appear.")});
  k("actor", "despawn", "Despawn", "Named units vanish without a trace (no wrecks, no losses counted).", "Despawn 'Messenger' once he has gone into the house.", {unit()});
  k("actor", "move", "Move", "Named units go to an area, or along a path.", "'Patrol' walks to 'Bridge'; 'Panzers' fight their way along 'Main road'.",
    {unit(), to("Where they go (or give a path).", true), {"path", "Path", K::Path, "Or a path to follow, point by point."},
     {"how", "How", K::Choice, "walk: a march; run: a forced march, not stopping; fight: attack what they meet on the way.", "walk", "walk|run|fight"}});
  k("actor", "turn", "Turn", "Named units turn to face an area.", "'Gun crew' turn towards 'Ridge'.", {unit(), to("What to face.")});
  k("actor", "stop", "Stop", "Named units stop what they are doing: no more moving or firing.", "'Patrol' stops at the edge of the wood.", {unit()});
  k("actor", "prone", "Go prone", "Named men throw themselves down, as under heavy fire; they get up again when it is quiet.", "'Patrol' goes prone as the first shots crack.", {unit()});
  k("actor", "mount", "Get in", "Named men board a vehicle or go into a building with a name.", "'Squad' gets into 'Amtrac 1'.",
    {unit(), {"into", "Into", K::UnitName, "The named vehicle or building.", "", "", false}});
  k("actor", "dismount", "Get out", "The men inside the named vehicles or buildings come out.", "'Amtrac 1' unloads on the beach.", {unit("The vehicle or building, by name.")});
  k("actor", "fire", "Fire", "Named units open fire at an area or at other named units, and keep firing until stopped or given other orders.",
    "'Battery' fires at 'Village'; 'Sniper' fires at 'Officer'.",
    {unit(), to("Where to fire (or give a target).", true), {"target", "At units", K::UnitName, "Or named units to fire at."}});
  k("actor", "damage", "Damage", "Named units lose part of their health (they can die of it).", "'Lead tank' takes 60 percent: it limps on, smoking.",
    {unit(), {"percent", "Percent", K::Number, "Of their full health.", "50"}});
  k("actor", "die", "Die", "Named units are destroyed, as in battle (bodies, wrecks).", "'Officer' falls as the sniper fires.", {unit()});
  k("actor", "explode", "Explode", "Named units blow up with a blast that hurts what stands around them.", "'Ammo truck' explodes.",
    {unit(), {"weapon", "Blast", K::Weapon, "The blast, as a weapon id (empty: a heavy shell).", ""}});
  k("actor", "surrender", "Surrender", "Named units give up: hands up, they stop fighting and can be led away as prisoners.",
    "'Garrison' surrenders when the last bunker falls.", {unit()});
  k("actor", "enter", "Go into buildings", "Named men go into the buildings, bunkers or trenches in an area.", "'Defenders' take to the houses in 'Square'.", {unit(), at("Where the buildings are.")});
  k("actor", "leave", "Come out", "Named men inside buildings come out.", "'Defenders' come out with their hands up.", {unit()});
  // --- Effects -----------------------------------------------------------------------
  k("effects", "explosion", "Explosion", "A blast in the middle of an area: only the look, or real damage.", "An explosion at 'Fuel dump', harming: it really goes up.",
    {at(), {"weapon", "Blast", K::Weapon, "The blast, as a weapon id (empty: a heavy shell).", ""},
     {"harm", "Harms", K::Choice, "no: only the look and the sound; yes: a real shell that hurts what is there.", "no", "no|yes"}});
  k("effects", "barrage", "Barrage", "Shells rain down across an area (real ones: they hurt).", "12 shells on 'Trench line', fired by side 0.",
    {at(), {"shells", "Shells", K::Number, "How many.", "8"}, {"weapon", "Shell", K::Weapon, "As a weapon id (empty: a field gun).", ""}, side("0", "Who fires them (for kills).")});
  k("effects", "smoke", "Smoke", "A smoke cloud covers an area: no one sees into or through it.", "Smoke on 'Ford' for 40 s to cover the crossing.", {at(), secs("30", "How long it lasts.")}, true);
  k("effects", "fire", "Fire", "Flames and a column of smoke rise in an area: only the look.", "'Farm' burns for two minutes after the shelling.", {at(), secs("60", "How long it burns.")}, true);
  k("effects", "collapse", "Collapse", "The buildings in an area fall in (men inside are hurt and thrown out).", "The church in 'Square' collapses.", {at()});
  k("effects", "demolish", "Demolish bridge", "The bridges in an area are blown: whatever is on them goes into the river.", "'Bridge' is demolished as the first tank reaches it.", {at()});
  k("effects", "flyover", "Flyover", "Planes fly over an area: only the look and the sound.", "3 bombers of side 0 over 'Town' from 'Coast'.",
    {at("What they fly over."), {"from", "From", K::Area, "Where they come from (empty: the side's side of the map)."},
     {"planes", "Planes", K::Number, "How many (1-8).", "3"},
     {"aircraft", "Aircraft", K::Choice, "Which planes (their look follows the side's army).", "bomber", "fighter|attack|bomber|transport|recon"},
     side("0", "Whose army they belong to.")});
  k("effects", "flare", "Flare", "A flare goes up over an area and lights it as it falls.", "A flare over 'No man's land' at 02:00.", {at()});
  k("effects", "flash", "Gun flashes", "Guns flash and thunder in an area for a while: only the look and the sound.", "Flashes over 'Ridge' for 20 s: the barrage beyond the hill.",
    {at(), secs("10")}, true);
  // --- Dialogue ----------------------------------------------------------------------
  k("dialogue", "radio", "Radio", "A radio message, in the radio panel and the log.", "HQ: 'Tanks sighted on the north road.'", {who("HQ"), text("The words."), secs("", "How long it shows (empty: long enough to read).")});
  k("dialogue", "subtitle", "Subtitle", "Words at the bottom of the picture: what someone on screen says.", "Sergeant: 'Keep your heads down!'",
    {who(), text("The words."), secs("", "How long they show (empty: long enough to read).")}, true);
  k("dialogue", "voice", "Voice", "A spoken line (a sound of the mission's pack), with its words as a subtitle if given.", "Play 'vo_brief_01' with 'Captain: Move out.'",
    {{"sound", "Sound", K::Sound, "The sound to play.", "", "", false}, who(), {"text", "Words", K::Text, "Its words, for the subtitle (empty: none)."}, secs("", "How long the subtitle shows.")}, true);
  k("dialogue", "sound", "Sound", "A sound plays, at an area or everywhere.", "Church bells in 'Village'.", {{"sound", "Sound", K::Sound, "The sound.", "", "", false}, to("Where (empty: everywhere).", true)});
  k("dialogue", "music", "Music", "The music changes: a track, a mood (calm, battle, victory, defeat), or back to automatic.", "Music 'battle' as the ambush is sprung.",
    {{"music", "Music", K::Music, "A track or mood; empty: automatic again.", ""}});
  k("dialogue", "ambience", "Ambience", "A sound for the background of the scene, at an area or everywhere (wind, a crowd, distant guns).",
    "Ambience 'amb_forest' in 'Wood' while the patrol waits.", {{"sound", "Sound", K::Sound, "The sound.", "", "", false}, to("Where (empty: everywhere).", true)});
  // --- Screen ------------------------------------------------------------------------
  k("screen", "fade", "Fade", "The picture fades to black (or white), or back from it.", "Fade in over 2 s at the start; fade out over 3 s at the end.",
    {{"to", "Fade", K::Choice, "out: to black; in: back to the picture.", "in", "in|out"}, secs("2"),
     {"colour", "Colour", K::Choice, "What it fades to.", "black", "black|white"}},
    true);
  k("screen", "title", "Title card", "A title in the middle of the picture, with a line under it: a chapter, an act, the mission's name.",
    "'Act I - The Bridge', under it 'Arnhem, 17 September 1944'.", {text("The title."), {"sub", "Under it", K::Text, "A smaller line under it (empty: none)."}, secs("5")}, true);
  k("screen", "caption", "Caption", "A line of words on the picture: a place and a date, a note.", "'Kursk salient, July 1943' at the bottom left.",
    {text("The words."), {"place", "Where", K::Choice, "Where on the picture.", "bottom", "bottom|top|middle"}, secs("6")}, true);
  k("screen", "overlay", "Map overlay", "An arrow, a line or a ring drawn on the map, as on a briefing map.", "A red arrow from 'Start' to 'Bridge': the line of attack.",
    {{"shape", "Shape", K::Choice, "arrow: from one area to another (or along a path); line: along a path or between areas; ring: round an area.", "arrow", "arrow|line|ring"},
     {"from", "From", K::Area, "Where it starts (rings: the area to ring).", "", "", false}, {"to", "To", K::Area, "Where it ends (arrows and lines)."},
     {"path", "Path", K::Path, "Or along a path (arrows and lines)."}, {"text", "Label", K::Text, "Words beside it (empty: none)."},
     {"colour", "Colour", K::Choice, "Its colour.", "red", "red|blue|white|gold|green"}, secs("8", "How long it shows (0: to the end of the scene).")},
    true);
  k("screen", "objective", "Objective", "A new objective for a side, with its pop-up.", "'Take the bridge' for side 0.",
    {text("What to do."), side("0", "Whose objective."), {"optional", "Optional", K::Choice, "An optional objective?", "no", "no|yes"}});
  k("screen", "letterbox", "Letterbox", "Black bars at the top and bottom, on or off (scenes played in the game without taking control).",
    "Letterbox on for a scripted counter-attack the player watches while playing.", {{"to", "Bars", K::Choice, "on or off.", "on", "on|off"}});
  // --- Flow --------------------------------------------------------------------------
  k("flow", "wait", "Wait", "The timeline stands still for a while (the world goes on).", "Wait 3 s for the tanks to arrive.", {secs("3", "How long the timeline stops.")}, true);
  k("flow", "wait_for", "Wait for", "The timeline stands still until something is true (or for at most so long).",
    "Wait for 'Patrol' arrived at 'Bridge', giving up after 60 s.", tests(false));
  k("flow", "branch", "Branch", "Tests something once and jumps to another time in the scene, or carries on.",
    "If flag 'bridge_blown' is at least 1, jump to 30 s (the ford version), else carry on.", tests(true));
  k("flow", "action", "Do", "Does something outside the scene: fires a trigger, starts a phase or another scene, calls Lua, sets a flag, wins or loses.",
    "Do: go to phase 2 once the column has crossed.",
    {{"do", "Do", K::Choice, "What to do.", "trigger", "trigger|phase|sequence|script|flag|victory|defeat"},
     {"target", "Which", K::Text, "Trigger, sequence (by name or number), Lua function, or flag name.", ""},
     {"value", "Number", K::Number, "Phase number; the flag's value; the number for Lua.", "0"}, side("0", "Victory and defeat: whose.")});
  k("flow", "end", "End", "The scene ends here, whatever comes after it.", "End after a branch that skipped the long version.", {});
  return v;
}

std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}
bool allDigits(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s)
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  return true;
}
bool sameName(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
  return true;
}
template <class T, class F>
int32_t byName(const std::vector<T>& list, const std::string& ref0, F name) {
  const std::string ref = trim(ref0);
  if (ref.empty()) return -1;
  for (size_t i = 0; i < list.size(); ++i)
    if (name(list[i]) == ref) return static_cast<int32_t>(i);
  for (size_t i = 0; i < list.size(); ++i)
    if (sameName(name(list[i]), ref)) return static_cast<int32_t>(i);
  if (allDigits(ref)) {
    const long n = std::strtol(ref.c_str(), nullptr, 10);
    if (n >= 0 && n < static_cast<long>(list.size())) return static_cast<int32_t>(n);
  }
  return -1;
}
float smooth(float k) {
  k = std::clamp(k, 0.0f, 1.0f);
  return k * k * (3.0f - 2.0f * k);
}
float lerp(float a, float b, float k) { return a + (b - a) * k; }
float number(const std::string& s, float def) {
  if (trim(s).empty()) return def;
  char* end = nullptr;
  const float v = std::strtof(s.c_str(), &end);
  return end == s.c_str() || !std::isfinite(v) ? def : v;
}
// Events of one track in the order they play (by time, then as listed).
std::vector<size_t> onTrack(const MissionSequence& q, const char* track) {
  std::vector<size_t> v;
  for (size_t i = 0; i < q.events.size(); ++i)
    if (q.events[i].track == track) v.push_back(i);
  std::stable_sort(v.begin(), v.end(), [&](size_t a, size_t b) { return q.events[a].at < q.events[b].at; });
  return v;
}
// Long enough to read: as the radio does.
int32_t readingTenths(const std::string& text) { return static_cast<int32_t>(std::clamp(2.5f + text.size() / 15.0f, 3.0f, 14.0f) * 10.0f); }
// A point along a path at k (0..1), through its points on a Catmull-Rom curve.
void alongPath(const MissionPath& p, float k, float& x, float& y) {
  const size_t n = p.points.size();
  if (n == 0) return;
  auto pt = [&](long i) {
    i = std::clamp<long>(i, 0, static_cast<long>(n) - 1);
    return std::pair<float, float>{p.points[static_cast<size_t>(i)].x + 0.5f, p.points[static_cast<size_t>(i)].y + 0.5f};
  };
  if (n == 1) {
    std::tie(x, y) = pt(0);
    return;
  }
  const float f = std::clamp(k, 0.0f, 1.0f) * static_cast<float>(n - 1);
  const long i = std::min<long>(static_cast<long>(f), static_cast<long>(n) - 2);
  const float t = f - static_cast<float>(i), t2 = t * t, t3 = t2 * t;
  const auto [x0, y0] = pt(i - 1);
  const auto [x1, y1] = pt(i);
  const auto [x2, y2] = pt(i + 1);
  const auto [x3, y3] = pt(i + 2);
  x = 0.5f * (2 * x1 + (-x0 + x2) * t + (2 * x0 - 5 * x1 + 4 * x2 - x3) * t2 + (-x0 + 3 * x1 - 3 * x2 + x3) * t3);
  y = 0.5f * (2 * y1 + (-y0 + y2) * t + (2 * y0 - 5 * y1 + 4 * y2 - y3) * t2 + (-y0 + 3 * y1 - 3 * y2 + y3) * t3);
}
uint32_t colourOf(const std::string& c) {
  if (c == "blue") return 0xFFE0A050u;
  if (c == "white") return 0xFFF0F0F0u;
  if (c == "gold") return 0xFF40C8F0u;
  if (c == "green") return 0xFF50C060u;
  return 0xFF3040E0u;  // red
}
}  // namespace

const std::vector<Kind>& kinds() {
  static const std::vector<Kind> v = build();
  return v;
}

const Kind* findKind(const std::string& track, const std::string& id) {
  for (const Kind& k : kinds())
    if (id == k.id && (track.empty() || track == k.track)) return &k;
  return nullptr;
}

const Param* findParam(const Kind& k, const std::string& key) {
  for (const Param& p : k.params)
    if (key == p.key) return &p;
  return nullptr;
}

MissionSequence::Event makeEvent(const Kind& k, int32_t atTenths) {
  MissionSequence::Event e;
  e.at = std::max(0, atTenths);
  e.track = k.track;
  e.kind = k.id;
  for (const Param& p : k.params) e.params.emplace_back(p.key, p.def);
  return e;
}

const std::string& param(const MissionSequence::Event& e, const std::string& key) {
  static const std::string none;
  for (const auto& [k, v] : e.params)
    if (k == key) return v;
  return none;
}

void setParam(MissionSequence::Event& e, const std::string& key, const std::string& value) {
  for (auto& [k, v] : e.params)
    if (k == key) {
      v = value;
      return;
    }
  e.params.emplace_back(key, value);
}

float paramSeconds(const MissionSequence::Event& e, const std::string& key, float def) { return number(param(e, key), def); }
int32_t paramInt(const MissionSequence::Event& e, const std::string& key, int32_t def) {
  const float v = number(param(e, key), static_cast<float>(def));
  return static_cast<int32_t>(std::lround(std::clamp(v, -1e9f, 1e9f)));
}

int32_t areaIndex(const ScenarioScript& s, const std::string& ref) { return byName(s.areas, ref, [](const ScriptArea& a) { return a.name; }); }
int32_t pathIndex(const ScenarioScript& s, const std::string& ref) { return byName(s.paths, ref, [](const MissionPath& p) { return p.name; }); }
int32_t sequenceIndex(const ScenarioScript& s, const std::string& ref) { return byName(s.sequences, ref, [](const MissionSequence& q) { return q.name; }); }
int32_t triggerIndex(const ScenarioScript& s, const std::string& ref) { return byName(s.triggers, ref, [](const Trigger& t) { return t.name; }); }

bool areaCentre(const ScenarioScript& s, const std::string& ref, float& x, float& y) {
  const int32_t i = areaIndex(s, ref);
  if (i < 0) return false;
  const ScriptArea& a = s.areas[static_cast<size_t>(i)];
  x = (a.x0 + a.x1 + 1) * 0.5f;
  y = (a.y0 + a.y1 + 1) * 0.5f;
  return true;
}

int32_t eventLength(const MissionSequence::Event& e) {
  const Kind* k = findKind(e.track, e.kind);
  const std::string& s = param(e, "seconds");
  float secs = number(s, -1.0f);
  if (secs < 0.0f) {
    if (k && k->lasts) {
      // Words last as long as they take to read.
      if (e.kind == "subtitle" || e.kind == "voice") return param(e, "text").empty() ? 0 : readingTenths(param(e, "text"));
      if (const Param* p = findParam(*k, "seconds")) secs = number(p->def, 0.0f);
    }
    if (secs < 0.0f) secs = 0.0f;
  }
  return static_cast<int32_t>(std::lround(std::min(secs, 3600.0f) * 10.0f));
}

int32_t sequenceLength(const MissionSequence& q) {
  int32_t end = 0;
  for (const MissionSequence::Event& e : q.events) {
    if (e.track == "flow" && e.kind == "end") return std::max(end, e.at);
    end = std::max(end, e.at + eventLength(e));
  }
  return end;
}

CameraPose cameraAt(const MissionSequence& q, const ScenarioScript& s, float t, CameraPose pose, const UnitLocator& units) {
  pose.active = false;
  pose.shake = 0.0f;
  pose.cut = false;
  for (size_t i : onTrack(q, "camera")) {
    const MissionSequence::Event& e = q.events[i];
    if (e.at > t) break;
    const int32_t len = eventLength(e);
    const float k = len > 0 ? std::clamp(static_cast<float>(t - e.at) / static_cast<float>(len), 0.0f, 1.0f) : 1.0f;
    const float ek = smooth(k);
    const CameraPose from = pose;
    const float z = number(param(e, "zoom"), -1.0f);
    auto zoomTo = [&](float kk) {
      if (z > 0.0f) pose.zoom = lerp(from.zoom, std::clamp(z, 0.2f, 5.0f), kk);
    };
    float tx = pose.x, ty = pose.y;
    if (e.kind == "cut") {
      if (areaCentre(s, param(e, "to"), tx, ty)) {
        pose.x = tx;
        pose.y = ty;
      }
      if (z > 0.0f) pose.zoom = std::clamp(z, 0.2f, 5.0f);
      pose.yaw = number(param(e, "turn"), 0.0f) * 3.14159265f / 180.0f;
      const float p = number(param(e, "pitch"), -1.0f);
      if (p > 0.0f) pose.pitch = std::clamp(p, 10.0f, 85.0f);
      pose.cut = t - e.at < 1;
    } else if (e.kind == "pan") {
      if (areaCentre(s, param(e, "to"), tx, ty)) {
        pose.x = lerp(from.x, tx, ek);
        pose.y = lerp(from.y, ty, ek);
      }
      zoomTo(ek);
    } else if (e.kind == "dolly") {
      const int32_t p = pathIndex(s, param(e, "path"));
      if (p >= 0 && !s.paths[static_cast<size_t>(p)].points.empty()) {
        // Ease from where the view was onto the path over its first tenth.
        float px = pose.x, py = pose.y;
        alongPath(s.paths[static_cast<size_t>(p)], ek, px, py);
        const float in = std::min(1.0f, k * 10.0f);
        pose.x = lerp(from.x, px, from.active ? smooth(in) : 1.0f);
        pose.y = lerp(from.y, py, from.active ? smooth(in) : 1.0f);
      }
      zoomTo(ek);
    } else if (e.kind == "orbit") {
      if (areaCentre(s, param(e, "to"), tx, ty)) {
        const float in = smooth(std::min(1.0f, k * 5.0f));
        pose.x = lerp(from.x, tx, from.active ? in : 1.0f);
        pose.y = lerp(from.y, ty, from.active ? in : 1.0f);
      }
      pose.yaw = from.yaw + number(param(e, "degrees"), 90.0f) * 3.14159265f / 180.0f * k;  // steady, as a turntable
    } else if (e.kind == "crane") {
      const float p = std::clamp(number(param(e, "pitch"), 60.0f), 10.0f, 85.0f);
      pose.pitch = lerp(from.pitch < 0 ? 45.0f : from.pitch, p, ek);
      zoomTo(ek);
    } else if (e.kind == "zoom") {
      zoomTo(ek);
    } else if (e.kind == "follow") {
      float ux = 0, uy = 0;
      if (units && units(param(e, "unit"), ux, uy)) {
        const float in = smooth(std::min(1.0f, static_cast<float>(t - e.at) / 10.0f));
        pose.x = lerp(from.x, ux, from.active ? in : 1.0f);
        pose.y = lerp(from.y, uy, from.active ? in : 1.0f);
      }
      zoomTo(ek);
    } else if (e.kind == "shake") {
      if (t < e.at + len) pose.shake = std::max(pose.shake, std::clamp(number(param(e, "strength"), 50.0f) / 100.0f, 0.0f, 1.0f) * (1.0f - k));
      continue;  // a shake moves nothing
    }
    pose.active = true;
  }
  // Shakes that ended don't linger; ones still going were kept above.
  return pose;
}

std::vector<ScreenItem> screenAt(const MissionSequence& q, const ScenarioScript& s, float t) {
  std::vector<ScreenItem> out;
  // Fades: each starts from where the last left the picture.
  float fade = 0.0f;
  uint32_t fadeColour = 0xFF000000u;
  for (size_t i : onTrack(q, "screen")) {
    const MissionSequence::Event& e = q.events[i];
    if (e.kind != "fade" || e.at > t) continue;
    const int32_t len = eventLength(e);
    const float k = len > 0 ? std::clamp(static_cast<float>(t - e.at) / static_cast<float>(len), 0.0f, 1.0f) : 1.0f;
    // Out: from wherever the picture is to full colour; in: always from full colour back to the picture.
    const bool out = param(e, "to") == "out";
    fade = lerp(out ? fade : 1.0f, out ? 1.0f : 0.0f, smooth(k));
    fadeColour = param(e, "colour") == "white" ? 0xFFFFFFFFu : 0xFF000000u;
  }
  // Something shown for a while, fading in and out.
  auto shown = [&](const MissionSequence::Event& e, int32_t len, float edge, float& alpha) {
    if (t < e.at || (len > 0 && t >= e.at + len)) return false;
    const float in = static_cast<float>(t - e.at), outLeft = len > 0 ? static_cast<float>(e.at + len - t) : 1e9f;
    alpha = std::clamp(std::min(in, outLeft) / edge, 0.0f, 1.0f);
    return true;
  };
  bool letterbox = false;
  const int32_t end = sequenceLength(q);
  for (size_t i = 0; i < q.events.size(); ++i) {
    const MissionSequence::Event& e = q.events[i];
    if (e.at > t) continue;
    ScreenItem it;
    if (e.track == "screen" && e.kind == "letterbox") {
      letterbox = param(e, "to") != "off";
      continue;
    }
    if (e.track == "screen" && e.kind == "title") {
      if (!shown(e, eventLength(e), 8.0f, it.alpha)) continue;
      it.type = ScreenItem::Title;
      it.text = param(e, "text");
      it.sub = param(e, "sub");
    } else if (e.track == "screen" && e.kind == "caption") {
      if (!shown(e, eventLength(e), 6.0f, it.alpha)) continue;
      it.type = ScreenItem::Caption;
      it.text = param(e, "text");
      const std::string& p = param(e, "place");
      it.place = p == "top" ? 1 : p == "middle" ? 2 : 0;
    } else if (e.track == "dialogue" && (e.kind == "subtitle" || e.kind == "voice")) {
      if (param(e, "text").empty() || !shown(e, eventLength(e), 3.0f, it.alpha)) continue;
      it.type = ScreenItem::Subtitle;
      it.text = param(e, "text");
      it.sub = param(e, "who");
    } else if (e.track == "screen" && e.kind == "overlay") {
      int32_t len = eventLength(e);
      if (len == 0) len = std::max(1, end - e.at);  // to the end of the scene
      if (!shown(e, len, 5.0f, it.alpha)) continue;
      const std::string& shape = param(e, "shape");
      it.colour = colourOf(param(e, "colour"));
      it.text = param(e, "text");
      float fx = 0, fy = 0, tx = 0, ty = 0;
      if (shape == "ring") {
        const int32_t a = areaIndex(s, param(e, "from"));
        if (a < 0) continue;
        const ScriptArea& ar = s.areas[static_cast<size_t>(a)];
        it.type = ScreenItem::Ring;
        it.points.push_back({(ar.x0 + ar.x1 + 1) * 0.5f, (ar.y0 + ar.y1 + 1) * 0.5f});
        it.radius = 0.5f * std::sqrt(static_cast<float>((ar.x1 - ar.x0 + 1) * (ar.x1 - ar.x0 + 1) + (ar.y1 - ar.y0 + 1) * (ar.y1 - ar.y0 + 1)));
      } else {
        it.type = shape == "line" ? ScreenItem::Line : ScreenItem::Arrow;
        const int32_t p = pathIndex(s, param(e, "path"));
        if (p >= 0) {
          for (const Vec2i& v : s.paths[static_cast<size_t>(p)].points) it.points.push_back({v.x + 0.5f, v.y + 0.5f});
        } else {
          if (!areaCentre(s, param(e, "from"), fx, fy)) continue;
          it.points.push_back({fx, fy});
          if (areaCentre(s, param(e, "to"), tx, ty)) it.points.push_back({tx, ty});
        }
        if (it.points.size() < 2) continue;
        // Arrows draw themselves out over their first second.
        it.radius = std::clamp(static_cast<float>(t - e.at) / 10.0f, 0.0f, 1.0f);
      }
    } else {
      continue;
    }
    out.push_back(std::move(it));
  }
  if (letterbox) {
    ScreenItem lb;
    lb.type = ScreenItem::Letterbox;
    out.push_back(lb);
  }
  if (fade > 0.001f) {
    ScreenItem f;
    f.type = ScreenItem::Fade;
    f.alpha = fade;
    f.colour = fadeColour;
    out.insert(out.begin(), f);  // under the words: titles show on black
  }
  return out;
}

const std::vector<Template>& templates() {
  static const std::vector<Template> v = {
      {"flyover", "Establishing flyover", "Fade in on the main place, circle it while planes pass over, a title and a caption: the opening of a mission."},
      {"column", "Column arrives", "A named column marches from the second place to the main one, the camera following; a radio call as it arrives."},
      {"bridge", "Bridge blown", "Charges set, the bridge in the main place goes up with a blast, a shake and smoke."},
      {"ambush", "Ambush", "A named patrol walks into the main place; a blast, a radio call, the men go prone, battle music, an objective."},
      {"surrender", "Surrender", "The camera on the main place; a radio call; the named units give up."},
      {"barrage", "Artillery preparation", "Gun flashes beyond the second place, shells on the main one, a shake, smoke drifting; the fire mission ends."},
  };
  return v;
}

MissionSequence makeTemplate(const std::string& id, const std::vector<std::string>& areas, const std::string& unitName) {
  MissionSequence q;
  const std::string a0 = areas.empty() ? std::string() : areas[0];
  const std::string a1 = areas.size() > 1 ? areas[1] : a0;
  const std::string who = unitName.empty() ? std::string("Actors") : unitName;
  auto ev = [&](int32_t at, const char* track, const char* kind, std::vector<std::pair<std::string, std::string>> params) {
    MissionSequence::Event e;
    if (const Kind* k = findKind(track, kind)) e = makeEvent(*k, at);
    e.at = at;
    e.track = track;
    e.kind = kind;
    for (auto& [key, value] : params) setParam(e, key, value);
    q.events.push_back(std::move(e));
  };
  for (const Template& t : templates())
    if (id == t.id) q.name = t.name;
  if (id == "flyover") {
    ev(0, "screen", "fade", {{"to", "in"}, {"seconds", "2.5"}});
    ev(0, "camera", "cut", {{"to", a0}, {"zoom", "0.7"}, {"pitch", "35"}});
    ev(0, "camera", "orbit", {{"to", a0}, {"seconds", "12"}, {"degrees", "70"}});
    ev(20, "effects", "flyover", {{"at", a0}, {"planes", "3"}, {"aircraft", "bomber"}});
    ev(25, "screen", "title", {{"text", "Mission title"}, {"sub", "Place, date"}, {"seconds", "5"}});
    ev(80, "screen", "caption", {{"text", "Your orders follow."}, {"seconds", "4"}});
    ev(100, "camera", "zoom", {{"zoom", "1"}, {"seconds", "2"}});
    ev(120, "flow", "end", {});
  } else if (id == "column") {
    ev(0, "camera", "cut", {{"to", a1}, {"zoom", "1.2"}});
    ev(5, "actor", "move", {{"unit", who}, {"to", a0}, {"how", "walk"}});
    ev(10, "camera", "follow", {{"unit", who}, {"seconds", "10"}});
    ev(20, "dialogue", "radio", {{"who", "Column leader"}, {"text", "On our way. Twenty minutes."}});
    ev(110, "flow", "wait_for", {{"test", "arrived"}, {"unit", who}, {"to", a0}, {"limit", "60"}});
    ev(115, "camera", "pan", {{"to", a0}, {"seconds", "3"}});
    ev(120, "dialogue", "radio", {{"who", "Column leader"}, {"text", "We're here. Taking up positions."}});
    ev(150, "flow", "end", {});
  } else if (id == "bridge") {
    ev(0, "camera", "cut", {{"to", a0}, {"zoom", "1.3"}, {"turn", "20"}});
    ev(5, "dialogue", "radio", {{"who", "Engineer"}, {"text", "Charges set! Fire in the hole!"}});
    ev(30, "effects", "explosion", {{"at", a0}, {"harm", "yes"}});
    ev(30, "effects", "demolish", {{"at", a0}});
    ev(30, "camera", "shake", {{"seconds", "1.5"}, {"strength", "80"}});
    ev(32, "effects", "smoke", {{"at", a0}, {"seconds", "30"}});
    ev(32, "effects", "fire", {{"at", a0}, {"seconds", "40"}});
    ev(50, "camera", "crane", {{"pitch", "65"}, {"zoom", "0.9"}, {"seconds", "4"}});
    ev(60, "screen", "caption", {{"text", "The bridge is down."}, {"seconds", "4"}});
    ev(100, "flow", "end", {});
  } else if (id == "ambush") {
    ev(0, "screen", "fade", {{"to", "in"}, {"seconds", "2"}});
    ev(0, "camera", "cut", {{"to", a1}});
    ev(10, "camera", "pan", {{"to", a0}, {"seconds", "6"}});
    ev(15, "actor", "move", {{"unit", who}, {"to", a0}});
    ev(20, "dialogue", "radio", {{"who", "Patrol leader"}, {"text", "All quiet. Moving on."}});
    ev(75, "camera", "orbit", {{"to", a0}, {"seconds", "7"}, {"degrees", "60"}});
    ev(105, "effects", "explosion", {{"at", a0}});
    ev(105, "camera", "shake", {{"seconds", "1.5"}});
    ev(110, "effects", "smoke", {{"at", a0}, {"seconds", "10"}});
    ev(115, "dialogue", "radio", {{"who", "Patrol leader"}, {"text", "Ambush! Off the road!"}});
    ev(120, "actor", "prone", {{"unit", who}});
    ev(150, "dialogue", "music", {{"music", "battle"}});
    ev(200, "screen", "objective", {{"text", "Break out of the ambush"}});
    ev(240, "flow", "end", {});
  } else if (id == "surrender") {
    ev(0, "camera", "cut", {{"to", a0}, {"zoom", "1.5"}, {"pitch", "30"}});
    ev(10, "dialogue", "radio", {{"who", "Sergeant"}, {"text", "White flag! They're coming out!"}});
    ev(20, "actor", "leave", {{"unit", who}});
    ev(25, "actor", "surrender", {{"unit", who}});
    ev(30, "camera", "orbit", {{"to", a0}, {"seconds", "6"}, {"degrees", "40"}});
    ev(40, "screen", "caption", {{"text", "The garrison has surrendered."}, {"seconds", "4"}});
    ev(90, "flow", "end", {});
  } else if (id == "barrage") {
    ev(0, "camera", "cut", {{"to", a0}, {"zoom", "0.8"}, {"pitch", "40"}});
    ev(0, "dialogue", "radio", {{"who", "Forward observer"}, {"text", "Fire mission. Target the trench line."}});
    ev(20, "effects", "flash", {{"at", a1}, {"seconds", "8"}});
    ev(40, "effects", "barrage", {{"at", a0}, {"shells", "12"}});
    ev(45, "camera", "shake", {{"seconds", "3"}, {"strength", "40"}});
    ev(60, "effects", "smoke", {{"at", a0}, {"seconds", "40"}});
    ev(110, "dialogue", "radio", {{"who", "Forward observer"}, {"text", "Rounds complete. Go, go!"}});
    ev(130, "flow", "end", {});
  }
  return q;
}

}  // namespace pioneer::seq
