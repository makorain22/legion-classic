#pragma once
// Legion Classic - the look of the command interface: steel plates
// with bevelled edges and rivets, brass highlights and stencilled labels, in
// the manner of the period RTS games it follows.

#include <cstdint>
#include <imgui.h>

#include <functional>
#include <string>

#include "pioneer/sim/factions.hpp"

namespace legion::ui {

// Palette. Set by setFaction from each army's "theme" in factions.json: olive
// steel for the menus, field grey for the Germans, khaki for the Soviets,
// brown service drab for the British, olive drab and white for the Americans.
inline ImU32 kPlate = IM_COL32(58, 60, 46, 255);       // steel plate
inline ImU32 kPlateDark = IM_COL32(34, 36, 28, 255);
inline ImU32 kPlateLight = IM_COL32(96, 98, 76, 255);
inline ImU32 kInset = IM_COL32(22, 23, 18, 255);        // recessed wells
inline ImU32 kBrass = IM_COL32(214, 176, 92, 255);      // highlight metal
inline ImU32 kBrassDim = IM_COL32(150, 122, 64, 255);
inline ImU32 kStencil = IM_COL32(222, 212, 182, 255);   // label text
inline ImU32 kStencilDim = IM_COL32(140, 134, 114, 255);
constexpr ImU32 kGood = IM_COL32(124, 214, 96, 255);
constexpr ImU32 kBad = IM_COL32(226, 92, 70, 255);

// Good and bad on the battlefield (health, valid placement, orders): green and red, or colour-blind safe ones
// (9.15). setColourBlind: 0 as designed, 1 red-green safe, 2 blue-yellow safe.
void setColourBlind(int mode);
int colourBlind();
uint32_t uiGood(uint8_t alpha = 255);
uint32_t uiBad(uint8_t alpha = 255);
uint32_t uiMiddling();
// A side's colour as the player sees it: its own, or slot `index` of a colour-blind safe palette.
uint32_t sideColour(uint32_t designed, int index);

// Switches the palette to an army's (its "theme" and "insignia" in
// factions.json); nullptr or an army without a theme = olive.
void setFaction(const pioneer::FactionDef* faction);
// The insignia of the current palette ("" for olive).
const std::string& insignia();
// The side's emblem for decorations, by insignia: "cross" a plain cross,
// "star" a red star, "roundel" a blue-white-red roundel, "white_star" a white
// star on a blue disc; a plain brass ring otherwise.
void emblem(ImDrawList* dl, ImVec2 centre, float size);
// A painted stencil strip (side number, unit marking) across a plate.
void stencilStrip(ImDrawList* dl, ImVec2 a, ImVec2 b);

// A raised steel panel (or recessed when `inset`).
void panel(ImDrawList* dl, ImVec2 a, ImVec2 b, bool inset = false, float rounding = 2.0f);
// Rivets in the four corners, `margin` pixels in.
void rivets(ImDrawList* dl, ImVec2 a, ImVec2 b, float margin = 5.0f);
// An engraved section title: a dark strip with the label and a brass rule.
void sectionTitle(ImDrawList* dl, ImVec2 pos, float width, const char* label);
// 9.27: text on the battlefield with a dark shadow under it, readable on snow, sand and bright fields.
void shadowText(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* text, float size = 0.0f);
// 9.27: how much bigger than as designed (15 px text at 100 %) the interface is drawn now: the font size over 15.
// Panels laid out in fixed pixels multiply their sizes by it, so they grow with the text.
float layout();
// A plate button. Returns true when clicked. `lit` = selected (brass),
// `flash` = blinking green (something is ready).
bool plateButton(const char* id, const char* label, ImVec2 size, bool lit = false, bool flash = false,
                 bool enabled = true);

// Little pictograms drawn with lines, for tabs and buttons.
enum class Picto { Building, Defence, Infantry, Vehicle, Book, Sell, Deploy, Stance, Formation, Plane,
                   // The command bar (9.22, interface iteration 2).
                   Aggressive, Hold, HoldFire, Box, Line, Column, Wedge, Loose, Evacuate, Target, Retreat, Radio, Clock,
                   Ability, Lorry };
void pictogram(ImDrawList* dl, Picto p, ImVec2 centre, float size, ImU32 col);
// A plate button with a pictogram: the icon beside the label, or the icon
// alone (the label as a tooltip) when the button is too narrow for both.
bool iconButton(const char* id, Picto p, const char* label, ImVec2 size, bool lit = false, bool flash = false,
                bool enabled = true);

// A tab with a pictogram above a small label.
bool iconTab(const char* id, Picto p, const char* label, ImVec2 size, bool lit, bool flash);

// Called when a plate button or tab is clicked (the interface's click sounds).
void setClickSound(std::function<void(bool tab)> fn);
void clickSound(bool tab);
// Tutorials: the interface element to make glow ("tab.train", "build:gbr_power", "order.evacuate", "minimap"...).
void setHighlight(const std::string& id);
// After drawing an element: a pulsing frame round it when it is the one highlighted.
void glowIfHighlighted(const char* id);
// The hint panel a tutorial or mission shows: a title line, then the text.
void hintPanel(const std::string& text, float x, float y, float width);

// The theme for ordinary Dear ImGui widgets drawn on the plates.
void pushTheme();
void popTheme();

}  // namespace legion::ui
