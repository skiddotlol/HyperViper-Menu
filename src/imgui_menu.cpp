#include "imgui_menu.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "menu_state.hpp"

namespace {
ImFont *normal = nullptr, *big = nullptr;

ImU32 color(ImVec4 c) { return ImGui::ColorConvertFloat4ToU32(c); }
ImVec4 vec(Color c, float a = 1) { return {c.r, c.g, c.b, a}; }
ImVec4 blend(ImVec4 a, ImVec4 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t}; }
constexpr ImVec4 kBlack{0, 0, 0, 1}, kGrey{0.35f, 0.35f, 0.35f, 1};
struct Look { ImVec4 top, bottom, off, on, text, dim; } look;

void gradient(ImDrawList* d, ImVec2 a, ImVec2 b, ImVec4 from, ImVec4 to, float round, bool down = false) {
    int start = d->VtxBuffer.Size;
    d->AddRectFilled(a, b, IM_COL32_WHITE, round);
    for (int i = start; i < d->VtxBuffer.Size; i++) {
        auto& v = d->VtxBuffer[i];
        float t = down ? (v.pos.y - a.y) / (b.y - a.y) : (v.pos.x - a.x) / (b.x - a.x);
        ImVec4 c = blend(from, to, std::clamp(t, 0.0f, 1.0f));
        c.w *= static_cast<float>(v.col >> IM_COL32_A_SHIFT) / 255;
        v.col = color(c);
    }
}
void centered(ImDrawList* d, ImVec2 a, ImVec2 b, ImVec4 c, char const* text) {
    auto size = ImGui::CalcTextSize(text);
    d->AddText({(a.x + b.x - size.x) / 2, (a.y + b.y - size.y) / 2}, color(c), text);
}
bool button(char const* name, ImVec2 size, ImVec4 base, char const* id) {
    ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + size.x, a.y + size.y};
    bool clicked = ImGui::InvisibleButton(id, size);
    if (ImGui::IsItemHovered()) base = blend(base, look.text, 0.2f);
    gradient(ImGui::GetWindowDrawList(), a, b, base, blend(base, kBlack, 0.3f), 14);
    centered(ImGui::GetWindowDrawList(), a, b, look.text, name);
    return clicked;
}

bool tab(char const* name, bool open, float height) {
    auto* d = ImGui::GetWindowDrawList();
    ImVec2 a = ImGui::GetCursorScreenPos(), size{ImGui::GetContentRegionAvail().x, height};
    bool clicked = ImGui::InvisibleButton("tab", size), over = ImGui::IsItemHovered();
    ImVec2 b{a.x + size.x, a.y + size.y};
    if (open) gradient(d, a, b, look.on, blend(look.on, kBlack, 0.4f), 13);
    else if (over) d->AddRectFilled(a, b, color(blend(look.off, look.text, 0.15f)), 13);
    d->AddText({a.x + 16, a.y + (size.y - ImGui::GetFontSize()) / 2}, color(open || over ? look.text : look.dim), name);
    return clicked;
}

void part(char const* heading, std::string const& text) {
    ImGui::PushStyleColor(ImGuiCol_Text, blend(look.on, look.text, 0.45f));
    ImGui::SetCursorPosX(20);
    ImGui::TextUnformatted(heading);
    ImGui::PopStyleColor();
    ImGui::SetCursorPosX(20);
    ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 24);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Dummy({1, 14});
}

bool row(imgui_menu::Row const& m, bool asking) {
    using R = imgui_menu::Row;
    ImGui::PushID(m.id);
    auto* d = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, h = 60;
    ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + w, a.y + h};
    bool clicked = ImGui::InvisibleButton("mod", {w, h}) && (m.usable || asking), over = ImGui::IsItemHovered() && (m.usable || asking);
    ImVec4 base = m.on ? blend(look.on, look.off, 0.35f) : look.off, ink = look.text;
    if (!m.usable) base = blend(base, kGrey, 0.7f), ink = blend(ink, kGrey, 0.35f);
    if (over) base = blend(base, look.text, 0.14f);
    gradient(d, a, b, base, blend(base, kBlack, 0.35f), 14);
    float cy = a.y + h / 2, size = ImGui::GetFontSize();
    if (m.note.empty()) d->AddText({a.x + 20, cy - size / 2}, color(ink), m.name.c_str());
    else {
        d->AddText({a.x + 20, a.y + 5}, color(ink), m.name.c_str());
        d->AddText(normal, size * 0.7f, {a.x + 20, a.y + 35}, color(blend(ink, kBlack, 0.15f)), m.note.c_str());
    }
    if (m.kind == R::Toggle) {
        ImVec2 p{b.x - 82, cy - 16}, q{b.x - 18, cy + 16};
        auto* kept = ImGui::GetStateStorage();
        float want = m.on ? 1.0f : 0.0f, t = kept->GetFloat(ImGui::GetID("slide"), want), step = ImGui::GetIO().DeltaTime * 8;
        t += std::clamp(want - t, -step, step);
        kept->SetFloat(ImGui::GetID("slide"), t);
        d->AddRectFilled(p, q, color(blend(blend(look.off, kBlack, 0.6f), blend(look.on, look.text, 0.25f), t)), 16.0f);
        d->AddCircleFilled({p.x + 16 + t * (q.x - p.x - 32), cy}, 12, color(ink), 24);
    } else {
        char const* text = m.kind == R::Action ? "Go" : m.value.c_str();
        float wide = std::max(86.0f, ImGui::CalcTextSize(text).x + 36);
        ImVec2 p{b.x - 18 - wide, cy - 19}, q{b.x - 18, cy + 19};
        gradient(d, p, q, m.usable ? look.on : kGrey, blend(m.usable ? look.on : kGrey, kBlack, 0.35f), 19);
        centered(d, p, q, ink, text);
    }
    ImGui::PopID();
    return clicked;
}

namespace watch { bool key(char const* name, ImVec2 size); }
char keyboard(bool onWatch = false) {
    char pressed = 0;
    ImVec2 from = ImGui::GetCursorPos();
    float w = ImGui::GetContentRegionAvail().x, scale = w / 0.4f;
    for (size_t i = 0; i < menu::kKeys.size(); i++) {
        auto k = menu::kKeys[i];
        float wide = k.width * scale, high = 50;
        ImGui::SetCursorPos({from.x + w / 2 - k.y * scale - wide / 2, from.y + (2 * menu::kKeyStep - k.z) / menu::kKeyStep * 58});
        char one[2]{k.id, 0};
        char const* name = k.id == menu::kErase ? "Del" : k.id == menu::kEnter ? "Enter" : k.id == menu::kClear ? "Clear" : k.id == menu::kClose ? "Close"
                         : k.id == ' ' ? "Space" : one;
        ImGui::PushID(static_cast<int>(i));
        if (onWatch ? watch::key(name, {wide, high}) : button(name, {wide, high}, look.off, "key")) pressed = k.id;
        ImGui::PopID();
    }
    return pressed;
}

namespace watch {
constexpr float kSide = 196, kTab = 52, kTabStep = 58, kTop = 118, kLeft = 214, kTile = 381, kTileHigh = 72, kTileStep = 79;
constexpr int kTabsLeft = 12;

ImVec4 faded(ImVec4 c, float a) { c.w = a; return c; }
ImVec4 line() { return blend(look.on, look.text, 0.45f); }
void outline(ImDrawList* d, ImVec2 a, ImVec2 b, float cut) {
    d->PathLineTo({a.x + cut, a.y});
    d->PathLineTo({b.x, a.y});
    d->PathLineTo({b.x, b.y - cut});
    d->PathLineTo({b.x - cut, b.y});
    d->PathLineTo({a.x, b.y});
    d->PathLineTo({a.x, a.y + cut});
}
void plate(ImDrawList* d, ImVec2 a, ImVec2 b, float cut, ImVec4 fill, ImVec4 rim, float thick = 1.5f) {
    outline(d, a, b, cut);
    d->PathFillConvex(color(fill));
    outline(d, a, b, cut);
    d->PathStroke(color(rim), thick, ImDrawFlags_Closed);
}
void fitted(ImDrawList* d, ImVec2 middle, float wide, float size, ImVec4 c, char const* text) {
    float full = normal->CalcTextSizeA(size, FLT_MAX, 0, text).x;
    if (full > wide) size *= wide / full, full = wide;
    d->AddText(normal, size, {middle.x - full / 2, middle.y - size / 2}, color(c), text);
}
struct Tile { char const* text; char const* under = ""; bool on = false, usable = true; float cut = 14, size = 27; bool switches = false; };
bool tile(char const* id, ImVec2 a, ImVec2 size, Tile const& t) {
    auto* d = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(a);
    bool pressed = ImGui::InvisibleButton(id, size, ImGuiButtonFlags_PressedOnClick);
    bool near = ImGui::IsItemHovered(), in = ImGui::IsItemActive();
    float sink = in ? 3.0f : 0.0f;
    ImVec2 p{a.x + sink, a.y + sink}, q{a.x + size.x - sink, a.y + size.y - sink};
    ImVec4 fill = t.on ? faded(look.on, 0.78f) : faded(look.off, 0.42f), rim = faded(line(), t.on ? 1 : 0.5f), ink = look.text;
    if (!t.usable) fill = faded(kGrey, 0.35f), rim = faded(kGrey, 0.7f), ink = faded(ink, 0.5f);
    if (near) fill = blend(fill, faded(look.text, fill.w), 0.12f), rim.w = 1;
    if (in) fill = faded(blend(look.on, look.text, 0.55f), 0.9f);
    plate(d, p, q, t.cut, fill, rim, near || t.on ? 2.5f : 1.5f);
    float cx = (p.x + q.x) / 2, cy = (p.y + q.y) / 2, wide = size.x - 36;
    if (t.switches) {
        float y = q.y - 9;
        d->AddLine({cx - 42, y}, {cx + 42, y}, color(faded(t.on ? look.text : line(), t.on ? 1 : 0.3f)), t.on ? 5.0f : 3.0f);
        cy -= 4;
    }
    if (*t.under) {
        fitted(d, {cx, cy - 11}, wide, t.size, ink, t.text);
        fitted(d, {cx, cy + 18}, wide, t.size * 0.72f, faded(blend(line(), look.text, 0.4f), ink.w), t.under);
    } else fitted(d, {cx, cy}, wide, t.size, ink, t.text);
    return pressed;
}
bool key(char const* name, ImVec2 size) { return tile("key", ImGui::GetCursorScreenPos(), size, {name, "", false, true, 9, 26}); }
void rings(ImDrawList* d, ImVec2 at, float r, float now) {
    for (int i = 0; i < 3; i++) {
        float from = 2 * IM_PI / 3 * static_cast<float>(i);
        d->PathArcTo(at, r, now * 0.5f + from, now * 0.5f + from + 1.5f, 40);
        d->PathStroke(color(faded(line(), 0.16f)), 9.0f);
        d->PathArcTo(at, r * 0.82f, from - now * 0.8f, from - now * 0.8f + 1, 32);
        d->PathStroke(color(faded(line(), 0.12f)), 16.0f);
    }
    d->AddCircle(at, r * 0.62f, color(faded(line(), 0.14f)), 64, 1.5f);
}

void draw(imgui_menu::View const& view, imgui_menu::Clicked& result) {
    using namespace imgui_menu;
    auto* d = ImGui::GetWindowDrawList();
    float const right = kWidth - kSide, wide = kTile * 2 + 10, middle = kWidth / 2.0f;
    int first = d->VtxBuffer.Size;
    outline(d, {kLeft - 9, 6}, {right - 9, kHeight - 6.0f}, 30);
    d->PathFillConvex(IM_COL32_WHITE);
    for (int i = first; i < d->VtxBuffer.Size; i++) {
        auto& v = d->VtxBuffer[i];
        float seen = static_cast<float>(v.col >> IM_COL32_A_SHIFT) / 255;
        v.col = color(faded(blend(look.top, look.bottom, std::clamp(v.pos.y / kHeight, 0.0f, 1.0f)), 0.34f * seen));
    }
    outline(d, {kLeft - 9, 6}, {right - 9, kHeight - 6.0f}, 30);
    d->PathStroke(color(faded(line(), 0.55f)), 2.0f, ImDrawFlags_Closed);
    if (view.rings) rings(d, {middle, 440}, 300, static_cast<float>(std::fmod(ImGui::GetTime(), 3600.0)));

    bool reading = !view.title.empty();
    std::string heading = reading ? view.title : view.searching ? view.prompt : view.tabs[static_cast<size_t>(view.tab)];
    fitted(d, {middle, 40}, wide - 60, 44, look.text, heading.c_str());
    d->AddCircleFilled({kLeft + 22, 84}, 7, view.locked ? IM_COL32(255, 80, 90, 255) : IM_COL32(70, 230, 120, 255), 20);
    fitted(d, {middle, 84}, wide - 90, 21, look.dim, view.status.c_str());
    for (float side : {-1.0f, 1.0f}) d->AddLine({middle + side * 60, 104}, {middle + side * wide / 2, 104}, color(faded(line(), 0.6f)), 2);

    for (int i = 0; i < static_cast<int>(view.tabs.size()); i++) {
        bool second = i >= kTabsLeft;
        ImVec2 at{second ? right + 2 : 6, 88 + kTabStep * static_cast<float>(second ? i - kTabsLeft : i)};
        ImGui::PushID(i);
        if (tile("tab", at, {kSide - 8, kTab}, {view.tabs[static_cast<size_t>(i)].c_str(), "", i == view.tab && !reading, true, 12, 23})) result.tab = i;
        ImGui::PopID();
    }
    if (view.canLeave && tile("leave", {right + 2, 88 + kTabStep * (kTabsLeft - 1)}, {kSide - 8, kTab}, {"Disconnect", "", false, true, 12, 23})) result.leave = true;

    float y = kTop, foot = kHeight - 86.0f;
    if (reading) {
        float under = y;
        auto part = [&](char const* name, std::string const& text) {
            d->AddText(normal, 24, {kLeft + 20, under}, color(line()), name);
            under += 32;
            d->AddText(normal, 27, {kLeft + 20, under}, color(look.text), text.c_str(), nullptr, wide - 40);
            under += normal->CalcTextSizeA(27, FLT_MAX, wide - 40, text.c_str()).y + 26;
        };
        part("What it does", view.what);
        part("How to use it", view.how);
    }
    if (view.searching) {
        plate(d, {kLeft, y}, {kLeft + wide, y + 50}, 12, {0, 0, 0, 0.45f}, faded(line(), 0.6f));
        std::string typed = view.query + (std::fmod(ImGui::GetTime(), 1.0) < 0.5 ? "|" : " ");
        d->AddText(normal, 27, {kLeft + 20, y + 11}, color(look.text), typed.c_str());
        y += 60;
        foot = y + 3 * kTileStep;
    }
    for (size_t i = 0; i < view.rows.size(); i++) {
        auto const& m = view.rows[i];
        ImVec2 at{kLeft + static_cast<float>(i % 2) * (kTile + 10), y + static_cast<float>(i / 2) * kTileStep}, size{kTile, kTileHigh};
        if (reading) at = {kLeft, foot - 90}, size.x = wide;
        std::string under = !m.note.empty() ? m.note : m.kind == Row::Choice ? "< " + m.value + " >" : "";
        ImGui::PushID(m.id);
        if (tile("mod", at, size, {m.name.c_str(), under.c_str(), m.on, m.usable, 16, 27, m.kind == Row::Toggle && m.note.empty()}) && (m.usable || view.asking))
            result.row = static_cast<int>(i);
        ImGui::PopID();
    }
    if (view.rows.empty()) fitted(d, {middle, y + 40}, wide, 27, look.dim, view.empty.c_str());
    if (reading) {
        if (tile("back", {kLeft, foot}, {wide, 64}, {"Return"})) result.back = true;
        return;
    }
    if (view.pages > 1) {
        if (tile("earlier", {kLeft, foot}, {190, 58}, {"<", "", false, true, 14, 36})) result.turn = -1;
        if (tile("later", {kLeft + wide - 190, foot}, {190, 58}, {">", "", false, true, 14, 36})) result.turn = 1;
    }
    std::string page = "Page " + std::to_string(view.page + 1) + " of " + std::to_string(view.pages);
    fitted(d, {middle, foot + 18}, 360, 25, look.text, page.c_str());
    fitted(d, {middle, foot + 44}, 360, 19, look.dim, view.hint.c_str());
    if (view.searching) {
        ImGui::SetCursorScreenPos({kLeft, foot + 72});
        ImGui::BeginChild("keys", {wide, 292}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        result.key = keyboard(true);
        ImGui::EndChild();
    }
}
}

struct Corner { ImVec2 p, uv; ImVec4 c; };
Corner between(Corner const& a, Corner const& b, float t) {
    return {{a.p.x + (b.p.x - a.p.x) * t, a.p.y + (b.p.y - a.p.y) * t}, {a.uv.x + (b.uv.x - a.uv.x) * t, a.uv.y + (b.uv.y - a.uv.y) * t}, blend(a.c, b.c, t)};
}
template <class Side>
int cut(Corner const* in, int n, Corner* out, Side side) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        auto &a = in[i], &b = in[(i + 1) % n];
        float x = side(a.p), y = side(b.p);
        if (x >= 0) out[count++] = a;
        if ((x >= 0) != (y >= 0)) out[count++] = between(a, b, x / (x - y));
    }
    return count;
}
}

namespace imgui_menu {
Picture start() {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = io.LogFilename = nullptr;
    io.DisplaySize = {kWidth, kHeight};
    io.MouseDragThreshold = 12;
    io.Fonts->Flags |= ImFontAtlasFlags_NoMouseCursors;
    ImFontConfig c;
    c.SizePixels = 27;
    normal = io.Fonts->AddFontDefaultVector(&c);
    c.SizePixels = 40;
    big = io.Fonts->AddFontDefaultVector(&c);
    Picture p{};
    io.Fonts->GetTexDataAsRGBA32(&p.pixels, &p.width, &p.height);
    io.Fonts->SetTexID(static_cast<ImTextureID>(1));
    auto& s = ImGui::GetStyle();
    s.WindowPadding = {0, 0};
    s.ItemSpacing = {8, 8};
    s.ScrollbarSize = 14;
    s.ScrollbarRounding = 7;
    s.GrabMinSize = 26;
    s.WindowBorderSize = s.ChildBorderSize = 0;
    s.Colors[ImGuiCol_WindowBg] = s.Colors[ImGuiCol_ChildBg] = s.Colors[ImGuiCol_ScrollbarBg] = {0, 0, 0, 0};
    return p;
}

Clicked draw(Pointer const& p, View const& view, float dt) {
    Clicked result;
    look = {vec(view.top), vec(view.bottom), vec(view.off), vec(view.on), vec(view.text), blend(vec(view.text), vec(view.off), 0.25f)};
    auto& colors = ImGui::GetStyle().Colors;
    colors[ImGuiCol_Text] = look.text;
    colors[ImGuiCol_ScrollbarGrab] = blend(look.on, kBlack, 0.2f);
    colors[ImGuiCol_ScrollbarGrabHovered] = colors[ImGuiCol_ScrollbarGrabActive] = look.on;
    auto& io = ImGui::GetIO();
    io.DeltaTime = std::max(dt, 0.001f);
    if (p.on) io.AddMousePosEvent(p.x, p.y);
    else io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    io.AddMouseButtonEvent(0, p.on && p.down);
    if (p.on && std::fabs(p.scroll) > 0.2f) io.AddMouseWheelEvent(0, p.scroll * dt * 14);
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({kWidth, kHeight});
    ImGui::Begin("HyperViper", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    if (view.hologram) {
        watch::draw(view, result);
        ImGui::End();
        ImGui::Render();
        return result;
    }
    auto* d = ImGui::GetWindowDrawList();
    gradient(d, {0, 0}, {kWidth, kHeight}, look.top, look.bottom, 34, true);
    d->AddRectFilled({0, 0}, {272, kHeight}, IM_COL32(0, 0, 0, 90), 34, ImDrawFlags_RoundCornersLeft);
    d->AddRect({1.5f, 1.5f}, {kWidth - 1.5f, kHeight - 1.5f}, color(blend(look.on, kBlack, 0.15f)), 33, 3);

    ImGui::PushFont(big);
    d->AddText({34, 20}, color(look.text), "HyperViper");
    ImGui::PopFont();
    ImGui::SetCursorPos({16, 76});
    ImGui::BeginChild("tabs", {244, kHeight - 92.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{8, 4});
    float height = std::min(38.0f, std::floor((kHeight - 92.0f) / static_cast<float>(view.tabs.size())) - 4);
    for (int i = 0; i < static_cast<int>(view.tabs.size()); i++) {
        ImGui::PushID(i);
        if (tab(view.tabs[static_cast<size_t>(i)].c_str(), i == view.tab, height)) result.tab = i;
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();

    d = ImGui::GetWindowDrawList();
    ImVec2 a{290, 18}, b{kWidth - 20.0f, 88};
    d->AddRectFilled(a, b, IM_COL32(0, 0, 0, 110), 18);
    d->AddCircleFilled({a.x + 30, a.y + 35}, 9, view.locked ? IM_COL32(255, 80, 90, 255) : IM_COL32(70, 230, 120, 255), 20);
    float hint = ImGui::CalcTextSize(view.hint.c_str()).x * 0.7f;
    float status = ImGui::GetFontSize() * std::min(1.0f, (b.x - a.x - 282 - hint) / std::max(1.0f, ImGui::CalcTextSize(view.status.c_str()).x));
    d->AddText(normal, status, {a.x + 52, a.y + 35 - status / 2}, color(look.text), view.status.c_str());
    d->AddText(normal, ImGui::GetFontSize() * 0.7f, {b.x - 214 - hint, a.y + 35 - ImGui::GetFontSize() * 0.35f}, color(look.dim), view.hint.c_str());
    if (view.canLeave) {
        ImGui::SetCursorPos({b.x - 194, a.y + 11});
        if (button("Disconnect", {182, 48}, look.off, "leave")) result.leave = true;
    }

    float y = 102, bottom = 18;
    if (view.searching) {
        ImGui::SetCursorPos({290, kHeight - 310.0f});
        ImGui::BeginChild("keys", {kWidth - 310.0f, 292}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        result.key = keyboard();
        ImGui::EndChild();
        d->AddRectFilled({290, y}, {kWidth - 20.0f, y + 54}, IM_COL32(0, 0, 0, 150), 14);
        d->AddText({310, y + 27 - ImGui::GetFontSize() / 2}, color(view.query.empty() ? look.dim : look.text),
                   view.query.empty() ? view.prompt.c_str() : (view.query + (std::fmod(ImGui::GetTime(), 1.0) < 0.5 ? "|" : "")).c_str());
        y += 64, bottom = 322;
    }
    ImGui::SetCursorPos({290, y});
    if (!view.title.empty()) {
        ImGui::BeginChild("about", {kWidth - 290 - 20.0f, kHeight - y - bottom});
        if (button("< Back", {150, 48}, look.off, "back")) result.back = true;
        ImGui::Dummy({1, 6});
        ImGui::PushFont(big);
        ImGui::TextWrapped("%s", view.title.c_str());
        ImGui::PopFont();
        ImGui::Dummy({1, 6});
        auto* under = ImGui::GetWindowDrawList();
        ImVec2 from = ImGui::GetCursorScreenPos();
        under->ChannelsSplit(2);
        under->ChannelsSetCurrent(1);
        ImGui::Dummy({1, 6});
        part("What it does", view.what);
        part("How to use it", view.how);
        under->ChannelsSetCurrent(0);
        under->AddRectFilled(from, {from.x + ImGui::GetContentRegionAvail().x, ImGui::GetCursorScreenPos().y - 8}, IM_COL32(0, 0, 0, 120), 14);
        under->ChannelsMerge();
        for (size_t i = 0; i < view.rows.size(); i++)
            if (row(view.rows[i], false)) result.row = static_cast<int>(i);
    } else {
        ImGui::BeginChild("mods", {kWidth - 290 - 20.0f, kHeight - y - bottom});
        static int shown = -1;
        static std::string found;
        if (shown != view.tab || found != view.query) ImGui::SetScrollY(0);
        shown = view.tab, found = view.query;
        for (size_t i = 0; i < view.rows.size(); i++)
            if (row(view.rows[i], view.asking)) result.row = static_cast<int>(i);
        if (view.rows.empty()) ImGui::TextUnformatted(view.empty.c_str());
    }
    ImGui::EndChild();
    if (p.on) {
        auto* front = ImGui::GetForegroundDrawList();
        front->AddCircleFilled({p.x, p.y}, p.down ? 7.0f : 9.0f, IM_COL32_WHITE, 20);
        front->AddCircle({p.x, p.y}, p.down ? 10.0f : 13.0f, color(look.on), 24, 3);
    }
    ImGui::End();
    ImGui::Render();
    return result;
}

void mesh(game::PanelMesh& out) {
    size_t corners = 0, points = 0;
    auto* data = ImGui::GetDrawData();
    auto put = [&](Corner const& c) {
        if (corners >= out.at.size()) {
            size_t n = std::max<size_t>(8192, out.at.size() * 2);
            out.at.resize(n), out.uv.resize(n), out.color.resize(n, Color{0, 0, 0, 0});
        }
        out.at[corners] = {c.p.x / kWidth - 0.5f, (kHeight * 0.5f - c.p.y) / kWidth, 0};
        out.uv[corners] = {c.uv.x, c.uv.y};
        out.color[corners] = {c.c.x, c.c.y, c.c.z, c.c.w};
        return static_cast<int>(corners++);
    };
    auto index = [&](int i) {
        if (points >= out.triangles.size()) out.triangles.resize(std::max<size_t>(12288, out.triangles.size() * 2));
        out.triangles[points++] = i;
    };
    std::vector<int> moved;
    for (auto* list : data->CmdLists)
        for (auto& cmd : list->CmdBuffer) {
            if (cmd.UserCallback) continue;
            ImVec4 r = cmd.ClipRect;
            moved.assign(static_cast<size_t>(list->VtxBuffer.Size), -1);
            for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                Corner c[3];
                int id[3];
                bool inside = true;
                for (unsigned k = 0; k < 3; k++) {
                    id[k] = static_cast<int>(cmd.VtxOffset + list->IdxBuffer[static_cast<int>(cmd.IdxOffset + i + k)]);
                    auto& v = list->VtxBuffer[id[k]];
                    c[k] = {v.pos, v.uv, ImGui::ColorConvertU32ToFloat4(v.col)};
                    inside = inside && v.pos.x >= r.x && v.pos.x <= r.z && v.pos.y >= r.y && v.pos.y <= r.w;
                }
                if (corners > 64000) return;
                if (inside) {
                    for (unsigned k = 0; k < 3; k++) {
                        int& m = moved[static_cast<size_t>(id[k])];
                        if (m < 0) m = put(c[k]);
                        index(m);
                    }
                    continue;
                }
                Corner one[8], two[8];
                int n = cut(c, 3, one, [&](ImVec2 p) { return p.x - r.x; });
                n = cut(one, n, two, [&](ImVec2 p) { return r.z - p.x; });
                n = cut(two, n, one, [&](ImVec2 p) { return p.y - r.y; });
                n = cut(one, n, two, [&](ImVec2 p) { return r.w - p.y; });
                if (n < 3) continue;
                int start = put(two[0]);
                for (int k = 1; k < n; k++) put(two[k]);
                for (int k = 1; k + 1 < n; k++) { index(start); index(start + k); index(start + k + 1); }
            }
        }
    std::fill(out.triangles.begin() + static_cast<long>(points), out.triangles.end(), 0);
}
}
