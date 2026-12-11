#include "ui_style.hpp"

#include "pioneer/render/sprite_renderer.hpp"

#include <cctype>
#include <cmath>
#include <string>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace legion::ui {

namespace {
std::function<void(bool)> gClick;
}  // namespace
void setClickSound(std::function<void(bool tab)> fn) { gClick = std::move(fn); }

namespace {
std::string gHighlight;
bool sameId(const std::string& a, const char* b) {
  size_t i = 0;
  for (; i < a.size() && b[i]; ++i)
    if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
  return i == a.size() && !b[i];
}
}  // namespace
void setHighlight(const std::string& id) { gHighlight = id; }
void glowIfHighlighted(const char* id) {
  if (gHighlight.empty() || !sameId(gHighlight, id)) return;
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
  const float t = static_cast<float>(ImGui::GetTime());
  const float pulse = 0.5f + 0.5f * std::sin(t * 5.0f);
  const float grow = 2.0f + 3.0f * pulse;
  const ImU32 col = IM_COL32(255, 214, 90, static_cast<int>(140 + 115 * pulse));
  dl->AddRect(ImVec2(a.x - grow, a.y - grow), ImVec2(b.x + grow, b.y + grow), col, 3.0f, 0, 2.5f);
  dl->AddRect(ImVec2(a.x - grow - 3, a.y - grow - 3), ImVec2(b.x + grow + 3, b.y + grow + 3),
              IM_COL32(255, 214, 90, static_cast<int>(60 * pulse)), 4.0f, 0, 2.0f);
  // A pointer from above, nodding down toward it.
  const float cx = (a.x + b.x) * 0.5f, y = a.y - grow - 4 - 5 * pulse;
  dl->AddTriangleFilled(ImVec2(cx, y), ImVec2(cx - 8, y - 12), ImVec2(cx + 8, y - 12), col);
}

void hintPanel(const std::string& text, float x, float y, float width) {
  if (text.empty()) return;
  const size_t nl = text.find('\n');
  const std::string title = nl == std::string::npos ? std::string("Orders") : text.substr(0, nl);
  const std::string body = nl == std::string::npos ? text : text.substr(nl + 1);
  ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(width, 0), ImGuiCond_Always);
  ImGui::SetNextWindowBgAlpha(0.0f);
  ImGui::Begin("##hint", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                      ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                      ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImDrawListSplitter split;
  split.Split(dl, 2);
  split.SetCurrentChannel(dl, 1);
  ImGui::Dummy(ImVec2(0, 22));
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kStencil));
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width - 28);
  ImGui::Indent(6);
  ImGui::TextUnformatted(body.c_str());
  ImGui::Unindent(6);
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
  ImGui::Dummy(ImVec2(0, 4));
  const ImVec2 a = ImGui::GetWindowPos();
  const ImVec2 b(a.x + width, ImGui::GetCursorScreenPos().y + 4);
  split.SetCurrentChannel(dl, 0);
  panel(dl, a, b);
  rivets(dl, a, b);
  sectionTitle(dl, ImVec2(a.x + 4, a.y + 4), width - 8, title.c_str());
  split.Merge(dl);
  ImGui::End();
}
void clickSound(bool tab) {
  if (gClick) gClick(tab);
}


namespace {
ImU32 lerpCol(ImU32 a, ImU32 b, float t) {
  auto ch = [&](int s) {
    const float x = ((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t;
    return static_cast<ImU32>(std::clamp(x, 0.0f, 255.0f)) << s;
  };
  return ch(0) | ch(8) | ch(16) | ch(24);
}
}  // namespace

// 9.22: the modern look - dark glass panels with a thin light edge, flat buttons, the army's colour as the accent -
// in place of the steel plates, bevels and rivets.
void panel(ImDrawList* dl, ImVec2 a, ImVec2 b, bool inset, float rounding) {
  const float r = std::max(rounding, 4.0f);
  if (inset) {
    dl->AddRectFilled(a, b, kInset, r);
    dl->AddRect(a, b, IM_COL32(0, 0, 0, 90), r, 0, 1.0f);
    return;
  }
  // A soft shadow under it, the glass, a faint lighter top and a thin edge.
  dl->AddRectFilled(ImVec2(a.x + 1, a.y + 2), ImVec2(b.x + 1, b.y + 3), IM_COL32(0, 0, 0, 60), r + 1);
  dl->AddRectFilledMultiColor(a, b, lerpCol(kPlate, kPlateLight, 0.10f), lerpCol(kPlate, kPlateLight, 0.10f), kPlate, kPlate);
  dl->AddRectFilled(a, b, IM_COL32(0, 0, 0, 0), r);
  dl->AddRect(a, b, IM_COL32(255, 255, 255, 30), r, 0, 1.0f);
  dl->AddLine(ImVec2(a.x + r, a.y + 1), ImVec2(b.x - r, a.y + 1), IM_COL32(255, 255, 255, 22), 1.0f);
}

void rivets(ImDrawList*, ImVec2, ImVec2, float) {}  // 9.22: no rivets on glass

void sectionTitle(ImDrawList* dl, ImVec2 pos, float width, const char* label) {
  // Small capitals in the accent colour over a hairline.
  const float h = ImGui::GetTextLineHeight() + 4;
  std::string up = label;
  for (char& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.92f, ImVec2(pos.x + 2, pos.y + 2), kBrass, up.c_str());
  dl->AddLine(ImVec2(pos.x, pos.y + h), ImVec2(pos.x + width, pos.y + h), IM_COL32(255, 255, 255, 34), 1.0f);
}

bool plateButton(const char* id, const char* label, ImVec2 size, bool lit, bool flash, bool enabled) {
  ImGui::PushID(id);
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const bool clicked = ImGui::InvisibleButton("##plate", size) && enabled;
  if (clicked && gClick) gClick(false);
  const bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
  const ImVec2 b(a.x + size.x, a.y + size.y);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImU32 fill = IM_COL32(255, 255, 255, 12);
  if (!enabled) fill = IM_COL32(255, 255, 255, 5);
  else if (held) fill = IM_COL32(0, 0, 0, 60);
  else if (hovered) fill = IM_COL32(255, 255, 255, 26);
  dl->AddRectFilled(a, b, fill, 3.0f);
  if (lit) {
    dl->AddRectFilled(a, b, (kBrass & 0x00FFFFFFu) | (60u << 24), 3.0f);
    dl->AddRectFilled(ImVec2(a.x + 3, b.y - 2), ImVec2(b.x - 3, b.y), kBrass, 1.0f);
  }
  if (flash && static_cast<int>(ImGui::GetTime() * 3) % 2) dl->AddRectFilled(a, b, IM_COL32(90, 200, 90, 70), 3.0f);
  if (hovered && enabled && !lit) dl->AddRect(a, b, IM_COL32(255, 255, 255, 40), 3.0f);
  const char* end = std::strstr(label, "##");
  const ImVec2 ts = ImGui::CalcTextSize(label, end);
  dl->AddText(ImVec2(a.x + (size.x - ts.x) * 0.5f + (held ? 1 : 0), a.y + (size.y - ts.y) * 0.5f + (held ? 1 : 0)),
              !enabled ? kStencilDim : lit ? IM_COL32(255, 255, 255, 255) : kStencil, label, end);
  ImGui::PopID();
  return clicked;
}

namespace {
int gColourBlind = 0;
}
void setColourBlind(int mode) { gColourBlind = std::clamp(mode, 0, 2); }
int colourBlind() { return gColourBlind; }
uint32_t uiGood(uint8_t a) {
  return gColourBlind == 1 ? pioneer::rgba8(86, 180, 233, a) : gColourBlind == 2 ? pioneer::rgba8(23, 190, 207, a) : pioneer::rgba8(120, 236, 96, a);
}
uint32_t uiBad(uint8_t a) {
  return gColourBlind == 1 ? pioneer::rgba8(213, 94, 0, a) : gColourBlind == 2 ? pioneer::rgba8(214, 39, 40, a) : pioneer::rgba8(236, 70, 52, a);
}
uint32_t uiMiddling() { return gColourBlind == 1 ? pioneer::rgba8(240, 228, 66) : gColourBlind == 2 ? pioneer::rgba8(227, 119, 194) : pioneer::rgba8(230, 200, 60); }
uint32_t sideColour(uint32_t designed, int index) {
  // Okabe and Ito's palette (red-green safe), and one for blue-yellow blindness.
  static const uint32_t kRedGreen[8] = {pioneer::rgba8(230, 159, 0),  pioneer::rgba8(0, 114, 178),  pioneer::rgba8(240, 228, 66),
                                        pioneer::rgba8(204, 121, 167), pioneer::rgba8(86, 180, 233), pioneer::rgba8(213, 94, 0),
                                        pioneer::rgba8(0, 158, 115),  pioneer::rgba8(255, 255, 255)};
  static const uint32_t kBlueYellow[8] = {pioneer::rgba8(214, 39, 40),  pioneer::rgba8(23, 190, 207), pioneer::rgba8(227, 119, 194),
                                          pioneer::rgba8(127, 127, 127), pioneer::rgba8(44, 160, 44), pioneer::rgba8(140, 86, 75),
                                          pioneer::rgba8(255, 127, 14),  pioneer::rgba8(255, 255, 255)};
  if (gColourBlind == 0 || index < 0) return designed;
  return (gColourBlind == 1 ? kRedGreen : kBlueYellow)[index % 8] | 0xFF000000u;
}

void pictogram(ImDrawList* dl, Picto p, ImVec2 c, float s, ImU32 col) {
  const float t = std::max(1.5f, s * 0.09f);
  auto P = [&](float x, float y) { return ImVec2(c.x + x * s, c.y + y * s); };
  switch (p) {
    case Picto::Building: {  // a house with a pitched roof
      dl->AddRect(P(-0.32f, -0.05f), P(0.32f, 0.42f), col, 0, 0, t);
      dl->AddTriangle(P(-0.44f, -0.02f), P(0, -0.42f), P(0.44f, -0.02f), col, t);
      dl->AddRectFilled(P(-0.07f, 0.16f), P(0.07f, 0.42f), col);
      break;
    }
    case Picto::Defence: {  // a bunker: a low dome on sandbags with a slit
      dl->PathArcTo(P(0, 0.18f), 0.36f * s, 3.14159f, 6.28318f, 16);
      dl->PathStroke(col, 0, t);
      dl->AddLine(P(-0.46f, 0.2f), P(0.46f, 0.2f), col, t);
      dl->AddLine(P(-0.42f, 0.36f), P(0.42f, 0.36f), col, t);
      dl->AddLine(P(-0.16f, 0.0f), P(0.16f, 0.0f), col, t * 1.4f);
      break;
    }
    case Picto::Infantry: {  // a helmeted soldier, head and shoulders
      dl->PathArcTo(P(0, -0.12f), 0.26f * s, 3.14159f, 6.28318f, 14);
      dl->PathStroke(col, 0, t);
      dl->AddLine(P(-0.34f, -0.12f), P(0.34f, -0.12f), col, t);
      dl->AddCircle(P(0, 0.03f), 0.13f * s, col, 12, t);
      dl->PathArcTo(P(0, 0.48f), 0.36f * s, 3.4f, 6.02f, 14);
      dl->PathStroke(col, 0, t);
      break;
    }
    case Picto::Vehicle: {  // a tank in profile
      dl->AddRect(P(-0.44f, 0.08f), P(0.38f, 0.34f), col, 0.12f * s, 0, t);
      dl->AddRect(P(-0.2f, -0.12f), P(0.14f, 0.08f), col, 0, 0, t);
      dl->AddLine(P(0.14f, -0.03f), P(0.5f, -0.03f), col, t);
      for (int i = 0; i < 4; ++i) dl->AddCircleFilled(P(-0.3f + i * 0.19f, 0.21f), 0.05f * s, col);
      break;
    }
    case Picto::Lorry: {  // a lorry in profile: cab, covered bed, wheels (9.26)
      dl->AddRect(P(-0.48f, -0.22f), P(0.16f, 0.2f), col, 0.06f * s, 0, t);
      dl->AddRect(P(0.16f, -0.06f), P(0.46f, 0.2f), col, 0.08f * s, 0, t);
      for (float x : {-0.3f, 0.02f, 0.32f}) dl->AddCircleFilled(P(x, 0.28f), 0.08f * s, col);
      break;
    }
    case Picto::Book: {
      dl->AddRect(P(-0.36f, -0.36f), P(0.36f, 0.4f), col, 0, 0, t);
      dl->AddLine(P(-0.22f, -0.36f), P(-0.22f, 0.4f), col, t);
      for (float y : {-0.15f, 0.02f, 0.19f}) dl->AddLine(P(-0.08f, y), P(0.24f, y), col, t * 0.8f);
      break;
    }
    case Picto::Sell: {  // a coin with a dollar sign
      dl->AddCircle(c, 0.38f * s, col, 16, t);
      dl->AddText(ImVec2(c.x - ImGui::CalcTextSize("$").x * 0.5f, c.y - ImGui::GetTextLineHeight() * 0.5f), col, "$");
      break;
    }
    case Picto::Deploy: {  // arrows spreading out
      for (float d : {-1.0f, 1.0f}) {
        dl->AddLine(P(0.05f * d, 0), P(0.42f * d, 0), col, t);
        dl->AddTriangleFilled(P(0.46f * d, 0), P(0.3f * d, -0.14f), P(0.3f * d, 0.14f), col);
      }
      break;
    }
    case Picto::Stance: {  // a crosshair
      dl->AddCircle(c, 0.3f * s, col, 16, t);
      dl->AddLine(P(-0.44f, 0), P(0.44f, 0), col, t);
      dl->AddLine(P(0, -0.44f), P(0, 0.44f), col, t);
      break;
    }
    case Picto::Formation: {  // a block of dots
      for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 3; ++x) dl->AddCircleFilled(P(-0.28f + x * 0.28f, -0.28f + y * 0.28f), 0.07f * s, col);
      break;
    }
    case Picto::Plane: {  // a plane seen from above, nose up
      dl->AddLine(P(0, -0.42f), P(0, 0.4f), col, t * 1.6f);            // fuselage
      dl->AddTriangleFilled(P(-0.46f, 0.02f), P(0.46f, 0.02f), P(0, -0.16f), col);  // wings
      dl->AddLine(P(-0.46f, 0.04f), P(0.46f, 0.04f), col, t);
      dl->AddLine(P(-0.18f, 0.36f), P(0.18f, 0.36f), col, t);          // tailplane
      break;
    }
    case Picto::Aggressive: {  // an arrow striking forward
      dl->AddLine(P(-0.4f, 0.32f), P(0.3f, -0.38f), col, t * 1.3f);
      dl->AddTriangleFilled(P(0.42f, -0.42f), P(0.06f, -0.34f), P(0.34f, -0.06f), col);
      dl->AddLine(P(-0.4f, 0.04f), P(-0.12f, 0.32f), col, t);
      break;
    }
    case Picto::Hold: {  // a shield
      dl->PathLineTo(P(-0.34f, -0.36f));
      dl->PathLineTo(P(0.34f, -0.36f));
      dl->PathLineTo(P(0.34f, 0.02f));
      dl->PathLineTo(P(0, 0.42f));
      dl->PathLineTo(P(-0.34f, 0.02f));
      dl->PathStroke(col, ImDrawFlags_Closed, t);
      dl->AddLine(P(0, -0.36f), P(0, 0.4f), col, t * 0.8f);
      break;
    }
    case Picto::HoldFire: {  // a circle struck through
      dl->AddCircle(c, 0.36f * s, col, 20, t);
      dl->AddLine(P(-0.25f, 0.25f), P(0.25f, -0.25f), col, t * 1.2f);
      break;
    }
    case Picto::Box:
    case Picto::Line:
    case Picto::Column:
    case Picto::Wedge:
    case Picto::Loose: {  // nine men as dots in the formation's shape
      ImVec2 dots[9];
      for (int i = 0; i < 9; ++i) {
        float x = 0, y = 0;
        if (p == Picto::Box) x = (i % 3 - 1) * 0.3f, y = (i / 3 - 1) * 0.3f;
        else if (p == Picto::Line) x = (i - 4) * 0.105f, y = 0;
        else if (p == Picto::Column) x = (i % 2 ? 0.1f : -0.1f) * (i < 8), y = (i / 2 - 2) * 0.19f;
        else if (p == Picto::Wedge) x = ((i % 2) ? 1.0f : -1.0f) * ((i + 1) / 2) * 0.1f, y = ((i + 1) / 2) * 0.1f - 0.2f;
        else x = std::sin(i * 2.4f) * 0.34f, y = std::cos(i * 3.7f) * 0.32f;
        dots[i] = P(x, y);
      }
      for (const ImVec2& d : dots) dl->AddCircleFilled(d, std::max(1.4f, s * 0.07f), col, 8);
      break;
    }
    case Picto::Evacuate: {  // a man stepping out under an arrow
      dl->AddCircleFilled(P(-0.12f, -0.26f), s * 0.09f, col, 10);
      dl->AddLine(P(-0.12f, -0.14f), P(-0.12f, 0.12f), col, t);
      dl->AddLine(P(-0.12f, 0.12f), P(-0.28f, 0.4f), col, t);
      dl->AddLine(P(-0.12f, 0.12f), P(0.04f, 0.4f), col, t);
      dl->AddLine(P(0.08f, -0.02f), P(0.42f, -0.02f), col, t);
      dl->AddTriangleFilled(P(0.46f, -0.02f), P(0.3f, -0.14f), P(0.3f, 0.1f), col);
      break;
    }
    case Picto::Target: {  // a gunsight
      dl->AddCircle(c, 0.3f * s, col, 20, t);
      dl->AddLine(P(-0.46f, 0), P(-0.14f, 0), col, t);
      dl->AddLine(P(0.14f, 0), P(0.46f, 0), col, t);
      dl->AddLine(P(0, -0.46f), P(0, -0.14f), col, t);
      dl->AddLine(P(0, 0.14f), P(0, 0.46f), col, t);
      break;
    }
    case Picto::Retreat: {  // a hooked arrow turning back
      dl->PathArcTo(P(0.02f, -0.02f), 0.3f * s, -1.57f, 1.57f, 12);
      dl->PathStroke(col, 0, t * 1.2f);
      dl->AddLine(P(0.02f, 0.28f), P(-0.3f, 0.28f), col, t * 1.2f);
      dl->AddTriangleFilled(P(-0.44f, 0.28f), P(-0.24f, 0.14f), P(-0.24f, 0.42f), col);
      break;
    }
    case Picto::Radio: {  // a field radio with its whip aerial and waves
      dl->AddRect(P(-0.34f, -0.06f), P(0.2f, 0.4f), col, 2, 0, t);
      dl->AddLine(P(0.12f, -0.06f), P(0.28f, -0.44f), col, t);
      dl->PathArcTo(P(0.28f, -0.44f), 0.14f * s, -0.3f, 1.2f, 6);
      dl->PathStroke(col, 0, t * 0.8f);
      dl->AddCircleFilled(P(-0.18f, 0.12f), s * 0.06f, col, 8);
      dl->AddLine(P(-0.02f, 0.06f), P(0.1f, 0.06f), col, t * 0.8f);
      dl->AddLine(P(-0.02f, 0.2f), P(0.1f, 0.2f), col, t * 0.8f);
      break;
    }
    case Picto::Clock: {  // a stopwatch
      dl->AddCircle(P(0, 0.06f), 0.34f * s, col, 20, t);
      dl->AddLine(P(0, 0.06f), P(0, -0.16f), col, t);
      dl->AddLine(P(0, 0.06f), P(0.16f, 0.12f), col, t);
      dl->AddLine(P(-0.08f, -0.4f), P(0.08f, -0.4f), col, t * 1.2f);
      break;
    }
    case Picto::Ability: {  // a star burst
      for (int i = 0; i < 8; ++i) {
        const float a = i * 0.7854f;
        const float r0 = 0.1f, r1 = i % 2 ? 0.28f : 0.42f;
        dl->AddLine(P(std::cos(a) * r0, std::sin(a) * r0), P(std::cos(a) * r1, std::sin(a) * r1), col, t);
      }
      break;
    }
  }
}

bool iconButton(const char* id, Picto p, const char* label, ImVec2 size, bool lit, bool flash, bool enabled) {
  const char* end = std::strstr(label, "##");
  const float iconSize = std::min(size.y * 0.62f, 18.0f);
  const ImVec2 ts = ImGui::CalcTextSize(label, end);
  const bool withText = size.x >= iconSize + ts.x + 16;
  const ImVec2 a = ImGui::GetCursorScreenPos();
  // The plate itself, with no label: the icon and the label go on top.
  const bool clicked = plateButton(id, "", size, lit, flash, enabled);
  const bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImU32 col = !enabled ? kStencilDim : lit ? IM_COL32(255, 255, 255, 255) : kStencil;
  const float off = held ? 1.0f : 0.0f;
  if (withText) {
    const float w = iconSize + 6 + ts.x;
    const float x0 = a.x + (size.x - w) * 0.5f + off;
    pictogram(dl, p, ImVec2(x0 + iconSize * 0.5f, a.y + size.y * 0.5f + off), iconSize, col);
    dl->AddText(ImVec2(x0 + iconSize + 6, a.y + (size.y - ts.y) * 0.5f + off), col, label, end);
  } else {
    pictogram(dl, p, ImVec2(a.x + size.x * 0.5f + off, a.y + size.y * 0.5f + off), iconSize, col);
    if (hovered) ImGui::SetTooltip("%.*s", static_cast<int>(end ? end - label : std::strlen(label)), label);
  }
  return clicked;
}

bool iconTab(const char* id, Picto p, const char* label, ImVec2 size, bool lit, bool flash) {
  ImGui::PushID(id);
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const bool clicked = ImGui::InvisibleButton("##tab", size);
  if (clicked && gClick) gClick(true);
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 b(a.x + size.x, a.y + size.y);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  // 9.22: flat, the chosen tab lit in the accent with a bar under it.
  dl->AddRectFilled(a, b, lit ? (kBrass & 0x00FFFFFFu) | (48u << 24) : hovered ? IM_COL32(255, 255, 255, 22) : IM_COL32(255, 255, 255, 8), 3.0f);
  if (flash && static_cast<int>(ImGui::GetTime() * 3) % 2) dl->AddRectFilled(a, b, IM_COL32(90, 200, 90, 70), 3.0f);
  if (lit) dl->AddRectFilled(ImVec2(a.x + 4, b.y - 2), ImVec2(b.x - 4, b.y), kBrass, 1.0f);
  const float textH = ImGui::GetTextLineHeight();
  const float iconSize = std::min(size.x, size.y - textH) * 0.78f;
  pictogram(dl, p, ImVec2(a.x + size.x * 0.5f, a.y + (size.y - textH) * 0.5f + 1), iconSize,
            lit ? IM_COL32(255, 255, 255, 255) : hovered ? kStencil : kStencilDim);
  const ImVec2 ts = ImGui::CalcTextSize(label);
  dl->AddText(ImVec2(a.x + (size.x - ts.x) * 0.5f, b.y - textH - 2), lit ? IM_COL32(255, 255, 255, 255) : kStencilDim, label);
  ImGui::PopID();
  return clicked;
}

namespace {
std::string gInsignia;
ImU32 gStripe1 = IM_COL32(30, 30, 22, 120), gStripe2 = IM_COL32(220, 190, 110, 70);
ImVec4 v4(ImU32 c, float mul = 1.0f, float a = 1.0f) {
  ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
  return ImVec4(v.x * mul, v.y * mul, v.z * mul, a);
}
// [r, g, b] or [r, g, b, a] from a theme, else `fallback`.
ImU32 themeColour(const nlohmann::json& theme, const char* key, ImU32 fallback) {
  if (!theme.is_object() || !theme.contains(key) || !theme[key].is_array()) return fallback;
  const nlohmann::json& c = theme[key];
  if (c.size() < 3) return fallback;
  auto ch = [&](size_t i, int d) { return i < c.size() && c[i].is_number() ? std::clamp(c[i].get<int>(), 0, 255) : d; };
  return IM_COL32(ch(0, 0), ch(1, 0), ch(2, 0), ch(3, 255));
}
}  // namespace

void setFaction(const pioneer::FactionDef* faction) {
  // 9.22: one modern look for every army - dark slate glass, near-white text - with the army's colour (its theme's
  // "brass", brightened) as the accent, and a breath of its plate colour in the glass.
  kPlate = IM_COL32(22, 25, 28, 226);
  kPlateDark = IM_COL32(12, 14, 16, 236);
  kPlateLight = IM_COL32(58, 64, 70, 240);
  kInset = IM_COL32(8, 10, 11, 210);
  kBrass = IM_COL32(222, 186, 104, 255);
  kBrassDim = IM_COL32(150, 126, 76, 255);
  kStencil = IM_COL32(232, 234, 230, 255);
  kStencilDim = IM_COL32(146, 152, 154, 255);
  gStripe1 = IM_COL32(30, 30, 22, 120);
  gStripe2 = IM_COL32(220, 190, 110, 70);
  gInsignia.clear();
  if (!faction || !faction->theme.is_object()) return;
  const nlohmann::json& t = faction->theme;
  gInsignia = faction->insignia;
  kBrass = lerpCol(themeColour(t, "brass", kBrass), IM_COL32(255, 255, 255, 255), 0.12f) | 0xFF000000u;
  kBrassDim = themeColour(t, "brassDim", kBrassDim);
  kPlate = (lerpCol(kPlate, themeColour(t, "plate", kPlate), 0.12f) & 0x00FFFFFFu) | (226u << 24);
}

const std::string& insignia() { return gInsignia; }

void emblem(ImDrawList* dl, ImVec2 c, float s) {
  auto P = [&](float x, float y) { return ImVec2(c.x + x * s, c.y + y * s); };
  auto star = [&](float outer, float inner, ImU32 fill, ImU32 shade, ImU32 rim) {
    ImVec2 pts[10];
    for (int i = 0; i < 10; ++i) {
      const float r = (i % 2 == 0 ? outer : inner) * s;
      const float a = -1.5707963f + i * 0.6283185f;
      pts[i] = ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r);
    }
    for (int i = 0; i < 10; i += 2) {  // filled as five kites around the centre
      dl->AddTriangleFilled(c, pts[(i + 9) % 10], pts[i], fill);
      dl->AddTriangleFilled(c, pts[i], pts[i + 1], shade);
    }
    if (rim) dl->AddPolyline(pts, 10, rim, ImDrawFlags_Closed, std::max(1.0f, s * 0.05f));
  };
  if (gInsignia == "cross") {
    // A plain straight-armed cross: white edges round black arms.
    const float w = 0.17f, e = 0.08f;
    for (int pass = 0; pass < 2; ++pass) {
      const float g = pass == 0 ? w + e : w;
      const ImU32 col = pass == 0 ? IM_COL32(236, 236, 230, 255) : IM_COL32(16, 16, 16, 255);
      dl->AddRectFilled(P(-0.5f + (pass ? e : 0), -g), P(0.5f - (pass ? e : 0), g), col);
      dl->AddRectFilled(P(-g, -0.5f + (pass ? e : 0)), P(g, 0.5f - (pass ? e : 0)), col);
    }
  } else if (gInsignia == "star") {
    // A five-pointed red star with a gold rim.
    star(0.5f, 0.2f, IM_COL32(196, 30, 26, 255), IM_COL32(170, 22, 20, 255), IM_COL32(232, 190, 90, 255));
  } else if (gInsignia == "roundel") {
    // A roundel: blue ring, white ring, red centre.
    dl->AddCircleFilled(c, 0.5f * s, IM_COL32(32, 52, 112, 255), 32);
    dl->AddCircleFilled(c, 0.34f * s, IM_COL32(236, 234, 226, 255), 28);
    dl->AddCircleFilled(c, 0.18f * s, IM_COL32(192, 34, 30, 255), 20);
  } else if (gInsignia == "white_star") {
    // A white star on a dark blue disc.
    dl->AddCircleFilled(c, 0.5f * s, IM_COL32(30, 44, 96, 255), 32);
    star(0.44f, 0.18f, IM_COL32(240, 238, 230, 255), IM_COL32(212, 210, 200, 255), 0);
  } else if (gInsignia == "maple") {
    // A red maple leaf on a white disc (9.17): eleven points round a short stem.
    dl->AddCircleFilled(c, 0.5f * s, IM_COL32(236, 234, 226, 255), 32);
    const ImU32 red = IM_COL32(190, 30, 28, 255);
    static const float kLeaf[][2] = {{0.00f, -0.42f}, {0.08f, -0.24f}, {0.18f, -0.30f}, {0.15f, -0.08f}, {0.36f, -0.20f},
                                     {0.30f, -0.04f}, {0.38f, 0.02f},  {0.18f, 0.16f},  {0.22f, 0.24f},  {0.03f, 0.20f},
                                     {0.03f, 0.38f},  {-0.03f, 0.38f}, {-0.03f, 0.20f}, {-0.22f, 0.24f}, {-0.18f, 0.16f},
                                     {-0.38f, 0.02f}, {-0.30f, -0.04f}, {-0.36f, -0.20f}, {-0.15f, -0.08f}, {-0.18f, -0.30f},
                                     {-0.08f, -0.24f}};
    constexpr int kN = static_cast<int>(sizeof(kLeaf) / sizeof(kLeaf[0]));
    ImVec2 pts[kN];
    for (int i = 0; i < kN; ++i) pts[i] = P(kLeaf[i][0], kLeaf[i][1]);
    for (int i = 0; i < kN; ++i) dl->AddTriangleFilled(P(0.0f, 0.02f), pts[i], pts[(i + 1) % kN], red);
  } else if (gInsignia == "lorraine") {
    // The cross of Lorraine (9.17): two bars, the upper one shorter, in white on a blue disc with a red rim.
    dl->AddCircleFilled(c, 0.5f * s, IM_COL32(178, 34, 30, 255), 32);
    dl->AddCircleFilled(c, 0.43f * s, IM_COL32(30, 50, 110, 255), 32);
    const ImU32 w = IM_COL32(240, 238, 230, 255);
    dl->AddRectFilled(P(-0.045f, -0.34f), P(0.045f, 0.34f), w);
    dl->AddRectFilled(P(-0.14f, -0.20f), P(0.14f, -0.12f), w);
    dl->AddRectFilled(P(-0.22f, -0.02f), P(0.22f, 0.06f), w);
  } else if (gInsignia == "sun") {
    // The hinomaru (9.18): a red disc on a white one.
    dl->AddCircleFilled(c, 0.5f * s, IM_COL32(236, 234, 226, 255), 32);
    dl->AddCircleFilled(c, 0.3f * s, IM_COL32(188, 28, 32, 255), 28);
  } else if (gInsignia == "anchor") {
    // The Marines (9.18): a white star over a fouled anchor in gold, on dark blue.
    dl->AddCircleFilled(c, 0.5f * s, IM_COL32(30, 40, 82, 255), 32);
    const ImU32 g = IM_COL32(214, 178, 86, 255), w2 = IM_COL32(240, 238, 230, 255);
    const float t = std::max(1.0f, s * 0.07f);
    dl->AddLine(P(0.0f, -0.18f), P(0.0f, 0.34f), g, t);                   // the shank
    dl->AddLine(P(-0.16f, -0.08f), P(0.16f, -0.08f), g, t);               // the stock
    dl->AddBezierQuadratic(P(-0.26f, 0.16f), P(0.0f, 0.46f), P(0.26f, 0.16f), g, t, 12);  // the arms
    dl->AddCircle(P(0.0f, -0.26f), 0.07f * s, g, 10, t);                  // the ring
    (void)w2;
    star(0.16f, 0.07f, w2, IM_COL32(212, 210, 200, 255), 0);
  } else {
    dl->AddCircle(c, 0.42f * s, kBrass, 20, std::max(1.0f, s * 0.07f));
    dl->AddCircleFilled(c, 0.16f * s, kBrass, 12);
  }
}

void stencilStrip(ImDrawList* dl, ImVec2 a, ImVec2 b) {
  // 9.22: a single hairline in the accent where the stripes were.
  dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, b.y), (kBrass & 0x00FFFFFFu) | (110u << 24), 1.0f);
  return;
  // Diagonal hazard-style stripes, faded, in the side's colours.
  const ImU32 c1 = gStripe1, c2 = gStripe2;
  dl->PushClipRect(a, b, true);
  const float h = b.y - a.y;
  int i = 0;
  for (float x = a.x - h; x < b.x + h; x += h * 0.7f, ++i)
    dl->AddQuadFilled(ImVec2(x, b.y), ImVec2(x + h * 0.35f, b.y), ImVec2(x + h * 0.35f + h, a.y), ImVec2(x + h, a.y),
                      i % 2 ? c1 : c2);
  dl->PopClipRect();
}

void pushTheme() {
  const ImVec4 text = v4(kStencil);
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1, 1, 1, 0.06f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1, 1, 1, 0.14f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, v4(kBrass, 1.0f, 0.5f));
  ImGui::PushStyleColor(ImGuiCol_Text, text);
  ImGui::PushStyleColor(ImGuiCol_Separator, v4(kBrassDim));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, v4(kInset, 0.85f));
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, v4(kInset, 0.8f, 0.6f));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, v4(kPlateLight, 0.9f));
}

void popTheme() { ImGui::PopStyleColor(9); }

void shadowText(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* text, float size) {
  const float fs = size > 0 ? size : ImGui::GetFontSize();
  const int a = static_cast<int>((col >> IM_COL32_A_SHIFT) & 0xFF);
  const ImU32 shade = IM_COL32(0, 0, 0, a * 3 / 4);
  dl->AddText(ImGui::GetFont(), fs, ImVec2(pos.x + 1, pos.y + 1), shade, text);
  dl->AddText(ImGui::GetFont(), fs, ImVec2(pos.x + 1, pos.y), shade, text);
  dl->AddText(ImGui::GetFont(), fs, pos, col, text);
}

float layout() { return std::clamp(ImGui::GetFontSize() / 15.0f, 0.8f, 3.0f); }

}  // namespace legion::ui
