/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * ui_theme.cpp -- see ui_theme.h.
 */
#include "ui_theme.h"
#include "imgui_internal.h"
#include "inter_fonts.h"   /* generated from third_party/fonts/inter: kFont_* */

#include <algorithm>
#include <cmath>

namespace dod3ui {
namespace theme {

Fonts fonts;
static float g_dpi = 1.0f;

ImU32 kCrimson = IM_COL32(184, 37, 56, 255);
ImU32 kCrimsonHi = IM_COL32(214, 52, 71, 255);
ImU32 kCrimsonLo = IM_COL32(120, 24, 38, 255);
static ImU32 g_accent_source = kDefaultAccent;

static void apply_colours();

float dpi() { return g_dpi; }

ImU32 alpha(ImU32 c, float a)
{
    const int na = (int)(((c >> IM_COL32_A_SHIFT) & 0xFF) * std::clamp(a, 0.0f, 1.0f));
    return (c & ~IM_COL32_A_MASK) | ((ImU32)na << IM_COL32_A_SHIFT);
}

ImU32 mix(ImU32 a, ImU32 b, float t)
{
    const ImVec4 x = ImGui::ColorConvertU32ToFloat4(a), y = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(ImLerp(x, y, std::clamp(t, 0.0f, 1.0f)));
}

static ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

void load_fonts()
{
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;   /* the arrays are the program's own */
    /* Dear ImGui 1.92 bakes glyphs on demand (ImGuiBackendFlags_RendererHasTextures),
     * so every glyph Inter has -- Latin, Cyrillic, punctuation -- is available
     * without listing glyph ranges up front. */
    fonts.regular = io.Fonts->AddFontFromMemoryTTF((void*)kFont_Inter_Regular, (int)sizeof kFont_Inter_Regular, kFontSize, &cfg);
    fonts.semibold =
        io.Fonts->AddFontFromMemoryTTF((void*)kFont_Inter_SemiBold, (int)sizeof kFont_Inter_SemiBold, kFontSize, &cfg);
    fonts.display =
        io.Fonts->AddFontFromMemoryTTF((void*)kFont_InterDisplay_Bold, (int)sizeof kFont_InterDisplay_Bold, kFontSize, &cfg);
    io.FontDefault = fonts.regular;
}

void apply_style(float dpi_scale)
{
    g_dpi = dpi_scale > 0.0f ? dpi_scale : 1.0f;
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    ImGui::StyleColorsDark(&s);
    s.WindowPadding = ImVec2(0, 0);
    s.WindowBorderSize = 0;
    s.ChildBorderSize = 0;
    s.PopupBorderSize = 1;
    s.FrameBorderSize = 1;
    s.WindowRounding = 0;
    s.ChildRounding = 10;
    s.FrameRounding = 7;
    s.PopupRounding = 10;
    s.GrabRounding = 6;
    s.TabRounding = 7;
    s.ScrollbarSize = 9;
    s.ScrollbarRounding = 9;
    s.FramePadding = ImVec2(10, 7);
    s.ItemSpacing = ImVec2(10, 9);
    s.ItemInnerSpacing = ImVec2(8, 6);
    s.CellPadding = ImVec2(8, 6);
    s.FontSizeBase = kFontSize;

    apply_colours();

    s.ScaleAllSizes(g_dpi);
    s.FontScaleDpi = g_dpi;
}

static void apply_colours()
{
    ImGuiStyle& s = ImGui::GetStyle();
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = v4(kText);
    c[ImGuiCol_TextDisabled] = v4(kFaint);
    c[ImGuiCol_WindowBg] = v4(kBg);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = v4(kCard);
    c[ImGuiCol_Border] = v4(kLine);
    c[ImGuiCol_FrameBg] = ImVec4(1, 1, 1, 0.045f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(1, 1, 1, 0.075f);
    c[ImGuiCol_FrameBgActive] = ImVec4(1, 1, 1, 0.10f);
    c[ImGuiCol_CheckMark] = v4(kText);
    c[ImGuiCol_CheckboxSelectedBg] = v4(kCrimson);
    c[ImGuiCol_TextLink] = v4(kCrimsonHi);
    c[ImGuiCol_TreeLines] = v4(kLine);
    c[ImGuiCol_DragDropTarget] = v4(kCrimsonHi);
    c[ImGuiCol_UnsavedMarker] = v4(kGold);
    c[ImGuiCol_SliderGrab] = v4(kCrimson);
    c[ImGuiCol_SliderGrabActive] = v4(kCrimsonHi);
    c[ImGuiCol_Button] = ImVec4(1, 1, 1, 0.06f);
    c[ImGuiCol_ButtonHovered] = ImVec4(1, 1, 1, 0.10f);
    c[ImGuiCol_ButtonActive] = ImVec4(1, 1, 1, 0.14f);
    c[ImGuiCol_Header] = v4(alpha(kCrimson, 0.22f));
    c[ImGuiCol_HeaderHovered] = v4(alpha(kCrimson, 0.32f));
    c[ImGuiCol_HeaderActive] = v4(alpha(kCrimson, 0.42f));
    c[ImGuiCol_Separator] = v4(kLine);
    c[ImGuiCol_TextSelectedBg] = v4(alpha(kCrimson, 0.45f));
    c[ImGuiCol_InputTextCursor] = v4(kText);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(1, 1, 1, 0.10f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1, 1, 1, 0.18f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(1, 1, 1, 0.26f);
    c[ImGuiCol_TableBorderLight] = v4(kLine);
    c[ImGuiCol_TableBorderStrong] = v4(kLine);
    c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.02f);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.02f, 0.02f, 0.03f, 0.70f);
    c[ImGuiCol_NavCursor] = v4(alpha(kCrimsonHi, 0.8f));

}

static ImU32 hsl(float h, float sat, float l)
{
    float r, g, b;
    /* ImGui's HSV, from HSL */
    const float v = l + sat * std::min(l, 1.0f - l);
    const float sv = v <= 0.0f ? 0.0f : 2.0f * (1.0f - l / v);
    ImGui::ColorConvertHSVtoRGB(h, sv, v, r, g, b);
    return IM_COL32((int)(r * 255 + 0.5f), (int)(g * 255 + 0.5f), (int)(b * 255 + 0.5f), 255);
}

static void to_hsl(ImU32 c, float* h, float* sat, float* l)
{
    const ImVec4 f = ImGui::ColorConvertU32ToFloat4(c);
    float hh, sv, v;
    ImGui::ColorConvertRGBtoHSV(f.x, f.y, f.z, hh, sv, v);
    const float ll = v * (1.0f - sv * 0.5f);
    *h = hh;
    *l = ll;
    *sat = (ll <= 0.0f || ll >= 1.0f) ? 0.0f : (v - ll) / std::min(ll, 1.0f - ll);
}

ImU32 readable_accent(ImU32 c)
{
    float h, sat, l;
    to_hsl(c, &h, &sat, &l);
    /* grey system accents keep a hint of colour; neon ones are tamed */
    sat = std::clamp(sat, 0.35f, 0.80f);
    l = std::clamp(l, 0.40f, 0.56f);
    return hsl(h, sat, l);
}

void set_accent(ImU32 colour)
{
    g_accent_source = colour | IM_COL32_A_MASK;
    float h, sat, l;
    to_hsl(readable_accent(g_accent_source), &h, &sat, &l);
    kCrimson = hsl(h, sat, l);
    kCrimsonHi = hsl(h, std::min(1.0f, sat + 0.06f), std::min(0.66f, l + 0.10f));
    kCrimsonLo = hsl(h, sat, std::max(0.18f, l - 0.17f));
    if (ImGui::GetCurrentContext()) apply_colours();
}

ImU32 accent_source() { return g_accent_source; }

ImU32 hsl_colour(float h, float sat, float l) { return hsl(h, sat, l); }

float hue_of(ImU32 c)
{
    float h, sat, l;
    to_hsl(c, &h, &sat, &l);
    return h;
}

void icon_github(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
{
    /* a filled disc with a cat silhouette cut out in the background colour */
    dl->AddCircleFilled(c, r, col, 32);
    const ImU32 bg = kBgDeep;
    const float hy = c.y - r * 0.12f;
    dl->AddEllipseFilled(ImVec2(c.x, hy), ImVec2(r * 0.46f, r * 0.40f), bg, 0.0f, 24);
    /* ears */
    dl->AddTriangleFilled(ImVec2(c.x - r * 0.42f, hy - r * 0.10f), ImVec2(c.x - r * 0.38f, hy - r * 0.52f),
                          ImVec2(c.x - r * 0.12f, hy - r * 0.34f), bg);
    dl->AddTriangleFilled(ImVec2(c.x + r * 0.42f, hy - r * 0.10f), ImVec2(c.x + r * 0.38f, hy - r * 0.52f),
                          ImVec2(c.x + r * 0.12f, hy - r * 0.34f), bg);
    /* neck down to the rim */
    const ImVec2 q[4] = { ImVec2(c.x - r * 0.2f, hy + r * 0.3f), ImVec2(c.x + r * 0.2f, hy + r * 0.3f),
                          ImVec2(c.x + r * 0.17f, c.y + r * 0.96f), ImVec2(c.x - r * 0.17f, c.y + r * 0.96f) };
    dl->AddConvexPolyFilled(q, 4, bg);
    /* the tail, curling to the left */
    dl->AddBezierCubic(ImVec2(c.x - r * 0.2f, c.y + r * 0.45f), ImVec2(c.x - r * 0.45f, c.y + r * 0.5f),
                       ImVec2(c.x - r * 0.5f, c.y + r * 0.25f), ImVec2(c.x - r * 0.62f, c.y + r * 0.3f), bg,
                       std::max(1.0f, r * 0.13f), 10);
}

void icon_globe(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
{
    const float th = std::max(1.0f, r * 0.13f);
    dl->AddCircle(c, r * 0.92f, col, 32, th);
    dl->AddEllipse(c, ImVec2(r * 0.4f, r * 0.92f), col, 0.0f, 24, th);
    dl->AddLine(ImVec2(c.x - r * 0.92f, c.y), ImVec2(c.x + r * 0.92f, c.y), col, th);
    dl->AddLine(ImVec2(c.x - r * 0.75f, c.y - r * 0.48f), ImVec2(c.x + r * 0.75f, c.y - r * 0.48f), col, th * 0.8f);
    dl->AddLine(ImVec2(c.x - r * 0.75f, c.y + r * 0.48f), ImVec2(c.x + r * 0.75f, c.y + r * 0.48f), col, th * 0.8f);
}

/* One petal: a pointed leaf from the centre outwards, as two cubic curves. */
static void petal_path(ImDrawList* dl, ImVec2 c, float r0, float r1, float half_width, float angle)
{
    const float ca = std::cos(angle), sa = std::sin(angle);
    auto P = [&](float along, float across) { return ImVec2(c.x + ca * along - sa * across, c.y + sa * along + ca * across); };
    const float mid = r0 + (r1 - r0) * 0.45f;
    dl->PathLineTo(P(r0, 0));
    dl->PathBezierCubicCurveTo(P(mid * 0.85f, half_width), P(r1 * 0.85f, half_width * 0.9f), P(r1, 0), 14);
    dl->PathBezierCubicCurveTo(P(r1 * 0.85f, -half_width * 0.9f), P(mid * 0.85f, -half_width), P(r0, 0), 14);
}

void draw_zero_flower(ImDrawList* dl, ImVec2 c, float r, ImU32 petal, ImU32 core, float rot, float th)
{
    th *= g_dpi;
    const int n = 6;
    /* the back ring: wide, translucent petals between the front ones */
    for (int i = 0; i < n; i++) {
        const float a = rot + (i + 0.5f) * IM_PI * 2.0f / n - IM_PI * 0.5f;
        petal_path(dl, c, r * 0.18f, r * 0.82f, r * 0.26f, a);
        dl->PathFillConcave(alpha(petal, 0.18f));
    }
    /* the front ring */
    for (int i = 0; i < n; i++) {
        const float a = rot + i * IM_PI * 2.0f / n - IM_PI * 0.5f;
        petal_path(dl, c, r * 0.14f, r, r * 0.30f, a);
        dl->PathFillConcave(alpha(petal, 0.30f));
        petal_path(dl, c, r * 0.14f, r, r * 0.30f, a);
        dl->PathStroke(petal, th, ImDrawFlags_Closed);
        /* the vein */
        const float ca = std::cos(a), sa = std::sin(a);
        dl->AddLine(ImVec2(c.x + ca * r * 0.22f, c.y + sa * r * 0.22f), ImVec2(c.x + ca * r * 0.72f, c.y + sa * r * 0.72f),
                    alpha(petal, 0.55f), th * 0.6f);
    }
    /* the heart: a ring and stamens */
    dl->AddCircleFilled(c, r * 0.17f, alpha(core, 0.9f), 24);
    dl->AddCircle(c, r * 0.26f, alpha(core, 0.45f), 24, th * 0.7f);
    for (int i = 0; i < n; i++) {
        const float a = rot + (i + 0.5f) * IM_PI * 2.0f / n - IM_PI * 0.5f;
        const ImVec2 p(c.x + std::cos(a) * r * 0.34f, c.y + std::sin(a) * r * 0.34f);
        dl->AddCircleFilled(p, std::max(1.0f, r * 0.035f), core, 8);
    }
}

static float seg_len(ImVec2 a, ImVec2 b) { return std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y)); }

void dashed_round_rect(ImDrawList* dl, ImVec2 mn, ImVec2 mx, float r, ImU32 col, float th, float dash, float gap,
                       float phase)
{
    r = std::max(0.0f, std::min(r, std::min(mx.x - mn.x, mx.y - mn.y) * 0.5f));
    /* the perimeter as one closed polyline, clockwise from the top-left arc's end:
     * four straight edges and four quarter arcs, each arc finely subdivided */
    const int arc_steps = std::max(6, (int)(r * 0.5f));
    ImVector<ImVec2> pts;
    auto arc = [&](ImVec2 c, float a0) {
        for (int i = 0; i <= arc_steps; i++) {
            const float a = a0 + (IM_PI * 0.5f) * (float)i / (float)arc_steps;
            pts.push_back(ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r));
        }
    };
    arc(ImVec2(mx.x - r, mn.y + r), -IM_PI * 0.5f);   /* top-right */
    arc(ImVec2(mx.x - r, mx.y - r), 0.0f);            /* bottom-right */
    arc(ImVec2(mn.x + r, mx.y - r), IM_PI * 0.5f);    /* bottom-left */
    arc(ImVec2(mn.x + r, mn.y + r), IM_PI);           /* top-left */
    pts.push_back(pts[0]);                            /* close: the top edge */

    float total = 0.0f;
    for (int i = 1; i < pts.Size; i++) total += seg_len(pts[i - 1], pts[i]);
    if (total <= 0.0f) return;
    /* round the pattern to a whole number of periods so it meets itself seamlessly */
    const int periods = std::max(1, (int)std::lround(total / (dash + gap)));
    const float period = total / (float)periods;
    const float on = period * dash / (dash + gap);
    phase = std::fmod(phase, period);
    if (phase < 0.0f) phase += period;

    /* walk the path; d is the distance along it. Each dash is collected as a
     * polyline (it may bend around a corner) and stroked when it ends. */
    ImVector<ImVec2> dash_pts;
    auto flush = [&]() {
        /* drop near-duplicate points: they would make the anti-aliased
         * stroke's joins spike */
        ImVector<ImVec2> clean;
        for (const ImVec2& q : dash_pts)
            if (clean.empty() || seg_len(clean.back(), q) > 0.25f) clean.push_back(q);
        if (clean.Size >= 2) dl->AddPolyline(clean.Data, clean.Size, col, th, ImDrawFlags_None);
        dash_pts.clear();
    };
    float d = 0.0f;
    for (int i = 1; i < pts.Size; i++) {
        const ImVec2 p0 = pts[i - 1], p1 = pts[i];
        const float len = seg_len(p0, p1);
        if (len <= 0.0f) continue;
        float t = 0.0f;
        while (t < len - 1e-4f) {
            /* where in the pattern this point is, and how far to the next dash/gap edge */
            const float local = std::fmod(d + t + period - phase, period);
            const bool in = local < on;
            float step = in ? on - local : period - local;
            if (step < 1e-3f) step = 1e-3f;
            step = std::min(step, len - t);
            const ImVec2 q0 = ImLerp(p0, p1, t / len), q1 = ImLerp(p0, p1, (t + step) / len);
            if (in) {
                if (dash_pts.empty()) dash_pts.push_back(q0);
                dash_pts.push_back(q1);
            } else if (!dash_pts.empty()) {
                flush();
            }
            t += step;
        }
        d += len;
    }
    flush();
}

void draw_backdrop(ImDrawList* dl, ImVec2 mn, ImVec2 mx)
{
    /* a deep gradient, then a slow, very faint bloom in the lower right */
    dl->AddRectFilledMultiColor(mn, mx, kBg, kBg, kBgDeep, kBgDeep);
    const float t = (float)ImGui::GetTime();
    const float big = std::min(mx.x - mn.x, mx.y - mn.y) * 0.55f;
    draw_zero_flower(dl, ImVec2(mx.x - big * 0.35f, mx.y - big * 0.25f), big, alpha(kCrimson, 0.07f), alpha(kGold, 0.05f),
                     t * 0.02f, 1.2f);
    /* a fine diagonal hairline, the "blade" accent */
    dl->AddLine(ImVec2(mn.x, mx.y - big * 1.1f), ImVec2(mx.x - big * 1.4f, mx.y), alpha(kCrimson, 0.08f), 1.0f * g_dpi);
}

void begin_card(const char* id, const char* title, const char* subtitle, float width)
{
    ImGui::PushID(id);
    const float pad = 16.0f * g_dpi;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 12.0f * g_dpi);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, v4(kCard));
    ImGui::BeginChild("card", ImVec2(width, 0),
                      ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    /* a crimson tick on the card's left edge */
    dl->AddRectFilled(ImVec2(wp.x, wp.y + 14 * g_dpi), ImVec2(wp.x + 3 * g_dpi, wp.y + 34 * g_dpi), kCrimson, 2 * g_dpi);
    (void)ws;
    ImGui::PushFont(fonts.semibold, kFontSize * 1.05f);
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
    if (subtitle && *subtitle) {
        ImGui::PushStyleColor(ImGuiCol_Text, v4(kDim));
        ImGui::PushFont(nullptr, kFontSize * 0.88f);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(subtitle);
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        ImGui::PopStyleColor();
    }
    ImGui::Dummy(ImVec2(0, 2 * g_dpi));
}

void end_card()
{
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PopID();
}

bool button(const char* label, ButtonKind kind, ImVec2 size, bool enabled)
{
    ImU32 base, hover, active, text = kText, border = kLine;
    switch (kind) {
    case ButtonKind::Primary:
        base = kCrimson;
        hover = kCrimsonHi;
        active = kCrimsonLo;
        border = alpha(kCrimsonHi, 0.6f);
        break;
    case ButtonKind::Danger:
        base = alpha(kCrimson, 0.16f);
        hover = alpha(kCrimson, 0.30f);
        active = alpha(kCrimson, 0.42f);
        text = IM_COL32(244, 196, 200, 255);
        border = alpha(kCrimson, 0.55f);
        break;
    case ButtonKind::Ghost:
        base = IM_COL32(0, 0, 0, 0);
        hover = IM_COL32(255, 255, 255, 16);
        active = IM_COL32(255, 255, 255, 28);
        text = kDim;
        border = IM_COL32(0, 0, 0, 0);
        break;
    default:
        base = IM_COL32(255, 255, 255, 14);
        hover = IM_COL32(255, 255, 255, 26);
        active = IM_COL32(255, 255, 255, 38);
        break;
    }
    ImGui::PushStyleColor(ImGuiCol_Button, v4(base));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, v4(hover));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, v4(active));
    ImGui::PushStyleColor(ImGuiCol_Text, v4(text));
    ImGui::PushStyleColor(ImGuiCol_Border, v4(border));
    ImGui::PushFont(fonts.semibold, 0.0f);
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::Button(label, size);
    ImGui::EndDisabled();
    ImGui::PopFont();
    ImGui::PopStyleColor(5);
    return pressed;
}

void tag(const char* text, ImU32 colour)
{
    ImGui::PushFont(fonts.semibold, kFontSize * 0.74f);
    const ImVec2 ts = ImGui::CalcTextSize(text);
    const ImVec2 pad(7 * g_dpi, 2.5f * g_dpi);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float fh = ImGui::GetFrameHeight();
    ImGui::PopFont();
    /* centred on the line's frame height */
    const float h = ts.y + pad.y * 2;
    const ImVec2 mn(p.x, p.y + (fh - h) * 0.5f), mx(p.x + ts.x + pad.x * 2, p.y + (fh + h) * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(mn, mx, alpha(colour, 0.14f), h * 0.5f);
    dl->AddRect(mn, mx, alpha(colour, 0.55f), h * 0.5f, 1.0f);
    dl->AddText(fonts.semibold, kFontSize * 0.74f * g_dpi, ImVec2(mn.x + pad.x, mn.y + pad.y), colour, text);
    ImGui::Dummy(ImVec2(mx.x - mn.x, fh));
}

void progress(float f, const char* overlay, float width)
{
    f = std::clamp(f, 0.0f, 1.0f);
    const float w = width < 0 ? ImGui::GetContentRegionAvail().x : width;
    const float h = 8.0f * g_dpi;
    const float fh = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float text_w = 0.0f;
    if (overlay) {
        text_w = ImGui::CalcTextSize(overlay).x + 12 * g_dpi;
        dl->AddText(ImVec2(p.x + w - text_w + 12 * g_dpi, p.y + (fh - ImGui::GetFontSize()) * 0.5f),
                    f >= 1.0f ? kGold : kDim, overlay);
    }
    const float bw = std::max(10.0f, w - text_w);
    const ImVec2 mn(p.x, p.y + (fh - h) * 0.5f), mx(p.x + bw, p.y + (fh + h) * 0.5f);
    dl->AddRectFilled(mn, mx, IM_COL32(255, 255, 255, 14), h * 0.5f);
    if (f > 0.0f)
        dl->AddRectFilled(mn, ImVec2(mn.x + std::max(h, bw * f), mx.y), f >= 1.0f ? kGold : kCrimsonHi, h * 0.5f);
    ImGui::Dummy(ImVec2(w, fh));
}

void field_label(const char* text, float width)
{
    const float x0 = ImGui::GetCursorPosX();
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, v4(kDim));
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::SameLine(x0 + width * g_dpi);
}

}   // namespace theme
}   // namespace dod3ui
