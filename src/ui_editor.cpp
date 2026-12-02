/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * ui_editor.cpp -- see ui_editor.h.
 */
#include "ui_editor.h"
#include "celestial.h"
#include "lang.h"
#include "ui_theme.h"
#include "version.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
using namespace dod3save;

namespace dod3ui {

using theme::ButtonKind;
using theme::alpha;

namespace {

float S(float v) { return v * theme::dpi(); }

std::string utf8(const fs::path& p) { return p.u8string(); }

/* 1234567 -> "1 234 567" (Russian) or "1,234,567" (English) */
std::string grouped(uint64_t v, Lang lang)
{
    std::string digits = std::to_string(v), out;
    const char sep = lang == Lang::Ru ? ' ' : ',';
    for (std::size_t i = 0; i < digits.size(); i++) {
        if (i && (digits.size() - i) % 3 == 0) out += sep;
        out += digits[i];
    }
    return out;
}

ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

void dim_text(const char* text, float scale = 0.9f)
{
    ImGui::PushStyleColor(ImGuiCol_Text, v4(theme::kDim));
    ImGui::PushFont(nullptr, theme::kFontSize * scale);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::PopStyleColor();
}

const char* const kRoman[] = { "I", "II", "III", "IV", "V" };

}   // namespace

SaveEditor::SaveEditor(EditorHost host) : host_(std::move(host))
{
    if (!host_.settings_path.empty()) settings_.load(host_.settings_path);
    if (settings_.language_set) lang_ = settings_.lang_ru ? Lang::Ru : Lang::En;
    else if (host_.ui_language) lang_ = langid_prefers_russian(host_.ui_language()) ? Lang::Ru : Lang::En;
    else lang_ = Lang::En;
    auto_backup_ = settings_.auto_backup;
    mascots_.set_enabled(settings_.mascot_bloom, settings_.mascot_zero);
    apply_accent();
    /* a recovery file from a run that Zero cut short: ask what to do with it */
    if (!host_.recovery_dir.empty() && recovery_read(host_.recovery_dir, recovery_)) {
        std::error_code ec;
        recovery_original_ok_ = fs::exists(recovery_.original_path, ec);
        recovery_pending_ = true;
        recovery_open_ = true;
    }
}

bool SaveEditor::write_recovery()
{
    if (!save_.dirty()) return true;   /* nothing to keep */
    if (host_.recovery_dir.empty()) return false;
    return recovery_write(host_.recovery_dir, save_);
}

void SaveEditor::restore_recovery()
{
    if (!recovery_pending_) return;
    const RecoveryResult r = recovery_apply(recovery_, save_);
    if (r.error != Error::None) {
        last_error_ = error_message(r.error);
        notify(last_error_, theme::kErr);
        return;   /* the file stays; the dialog stays */
    }
    last_error_.clear();
    last_backup_.clear();
    quick_max_ = 0;
    letters_.reset();
    std::string msg = std::string(L("Restored ", "Восстановлено правок: ")) + std::to_string(r.applied);
    if (lang_ == Lang::En) msg += r.applied == 1 ? " unsaved edit" : " unsaved edits";
    msg += L(". Save to write them to the file.", ". Нажмите «Сохранить», чтобы записать их в файл.");
    if (r.skipped)
        msg += std::string(L(" Skipped ", " Пропущено: ")) + std::to_string(r.skipped) + L(" (the file changed meanwhile).", " (файл изменился).");
    notify(msg, theme::kOk);
    if (!host_.recovery_dir.empty()) recovery_remove(host_.recovery_dir);
    recovery_pending_ = false;
}

void SaveEditor::discard_recovery()
{
    if (!host_.recovery_dir.empty()) recovery_remove(host_.recovery_dir);
    recovery_pending_ = false;
}

void SaveEditor::set_mascot_enabled(bool bloom, bool zero)
{
    settings_.mascot_bloom = bloom;
    settings_.mascot_zero = zero;
    mascots_.set_enabled(bloom, zero);
    save_settings();
}

void SaveEditor::trigger_why()
{
    const ImVec2 p = ImGui::GetMainViewport() ? ImGui::GetMainViewport()->Pos : ImVec2(0, 0);
    const ImVec2 sz = ImGui::GetMainViewport() ? ImGui::GetMainViewport()->Size : ImVec2(1280, 800);
    letters_.trigger_why(ImVec2(p.x + sz.x * 0.5f, p.y + sz.y * 0.42f));
}

void SaveEditor::on_value_edited()
{
    mascots_.on_value_edited(ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0);
}

/* ---------------------------------------------------------------- preferences */

void SaveEditor::save_settings()
{
    settings_.lang_ru = lang_ == Lang::Ru;
    settings_.auto_backup = auto_backup_;
    settings_.mascot_bloom = mascots_.bloom_enabled();
    settings_.mascot_zero = mascots_.zero_enabled();
    if (!host_.settings_path.empty()) settings_.save(host_.settings_path);
}

void SaveEditor::apply_accent()
{
    long sys = -1;
    if (settings_.accent_system && host_.system_accent) sys = host_.system_accent();
    const uint32_t rgb = settings_.accent_system ? (sys >= 0 ? (uint32_t)sys : 0xB82538u) : settings_.accent_rgb;
    theme::set_accent(IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 255));
}

void SaveEditor::on_system_accent_changed()
{
    if (settings_.accent_system) apply_accent();
}

void SaveEditor::set_accent_system()
{
    settings_.accent_system = true;
    apply_accent();
    save_settings();
}

void SaveEditor::set_accent_rgb(uint32_t rgb)
{
    settings_.accent_system = false;
    settings_.accent_rgb = rgb & 0xFFFFFF;
    apply_accent();
    save_settings();
}

/* ---------------------------------------------------------------- accent */

namespace {

struct AccentPreset { const char* en; const char* ru; uint32_t rgb; };
const AccentPreset kAccentPresets[] = {
    { "Crimson (original)", "Багровый (исходный)", 0xB82538 },
    { "Azure", "Лазурный", 0x2F7BD9 },
    { "Emerald", "Изумрудный", 0x2E9E6A },
    { "Amethyst", "Аметистовый", 0x8A4FD1 },
    { "Amber", "Янтарный", 0xD08A2E },
    { "Rose", "Розовый", 0xD0457E },
    { "Teal", "Бирюзовый", 0x23A0A8 },
};

uint32_t to_rgb(ImU32 c)
{
    return (((c >> IM_COL32_R_SHIFT) & 0xFF) << 16) | (((c >> IM_COL32_G_SHIFT) & 0xFF) << 8) | ((c >> IM_COL32_B_SHIFT) & 0xFF);
}

ImU32 from_rgb(uint32_t rgb) { return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 255); }

/* a hue ring: thick arc segments around c */
void hue_ring(ImDrawList* dl, ImVec2 c, float r_in, float r_out, int segs)
{
    const float mid = (r_in + r_out) * 0.5f, th = r_out - r_in;
    for (int i = 0; i < segs; i++) {
        const float a0 = (float)i / segs * 6.2831853f, a1 = (float)(i + 1) / segs * 6.2831853f + 0.02f;
        dl->PathArcTo(c, mid, a0, a1, 4);
        dl->PathStroke(theme::readable_accent(theme::hsl_colour((i + 0.5f) / segs, 0.7f, 0.5f)), th);
    }
}

}   // namespace

void SaveEditor::draw_accent_button(ImVec2 pos, float size)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(pos);
    const bool clicked = ImGui::InvisibleButton("##accent", ImVec2(size, size));
    const bool hovered = ImGui::IsItemHovered();
    const bool open = ImGui::IsPopupOpen("##accent-popup");
    if (!hovered) accent_hover_t_ = 0.0f;
    else if (accent_hover_t_ >= 0.0f) accent_hover_t_ += ImGui::GetIO().DeltaTime;
    if (!open && (clicked || accent_hover_t_ > 0.4f)) {
        accent_hover_t_ = -1.0f;   /* the cursor has to leave before hover opens it again */
        ImGui::OpenPopup("##accent-popup");
    }
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    const ImVec2 c(pos.x + size * 0.5f, pos.y + size * 0.5f);
    dl->AddCircleFilled(c, size * 0.5f, IM_COL32(255, 255, 255, hovered || open ? 22 : 12), 32);
    dl->AddCircle(c, size * 0.5f, hovered || open ? theme::kCrimsonHi : theme::kLine, 32, S(1));
    hue_ring(dl, c, size * 0.24f, size * 0.36f, 24);
    dl->AddCircleFilled(c, size * 0.17f, theme::kCrimson, 20);

    ImGui::SetNextWindowPos(ImVec2(pos.x + size, pos.y + size + S(8)), ImGuiCond_Appearing, ImVec2(1.0f, 0.0f));
    draw_accent_popup();
}

void SaveEditor::draw_accent_popup()
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16), S(14)));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(14));
    if (!ImGui::BeginPopup("##accent-popup", ImGuiWindowFlags_NoMove)) {
        ImGui::PopStyleVar(2);
        return;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::PushFont(theme::fonts.semibold, 0.0f);
    ImGui::TextUnformatted(L("Accent colour", "Цвет акцента"));
    ImGui::PopFont();

    /* the wheel: click or drag on the ring to pick a hue */
    const float d = S(176), r_out = d * 0.5f, r_in = r_out - S(22);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 c(p.x + S(26) + r_out, p.y + r_out + S(4));
    ImGui::SetCursorScreenPos(ImVec2(c.x - r_out, c.y - r_out));
    ImGui::InvisibleButton("##wheel", ImVec2(d, d));
    const ImVec2 m = ImGui::GetIO().MousePos;
    const float mdx = m.x - c.x, mdy = m.y - c.y, md = std::sqrt(mdx * mdx + mdy * mdy);
    const bool on_ring = md > r_in - S(8) && md < r_out + S(8);
    if (ImGui::IsItemHovered() && on_ring) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (ImGui::IsItemActive() && (on_ring || ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f)) && md > 1.0f) {
        float a = std::atan2(mdy, mdx);
        if (a < 0) a += 6.2831853f;
        settings_.accent_system = false;
        settings_.accent_rgb = to_rgb(theme::hsl_colour(a / 6.2831853f, 0.72f, 0.5f));
        apply_accent();
    }
    if (ImGui::IsItemDeactivated()) save_settings();

    hue_ring(dl, c, r_in, r_out, 96);
    const float hue = theme::hue_of(theme::kCrimson) * 6.2831853f;
    const ImVec2 knob(c.x + std::cos(hue) * (r_in + r_out) * 0.5f, c.y + std::sin(hue) * (r_in + r_out) * 0.5f);
    dl->AddCircleFilled(knob, S(12), theme::kCrimson, 24);
    dl->AddCircle(knob, S(12), theme::kText, 24, S(2.5f));
    /* centre: the current accent and where it comes from */
    dl->AddCircleFilled(c, r_in - S(14), theme::kCrimsonLo, 48);
    dl->AddCircleFilled(c, r_in - S(22), theme::kCrimson, 48);
    char hex[16];
    std::snprintf(hex, sizeof hex, "#%06X", (unsigned)to_rgb(theme::kCrimson));
    const char* src = settings_.accent_system ? L("System", "Системный") : L("Custom", "Свой");
    const ImVec2 hs = theme::fonts.semibold->CalcTextSizeA(S(15), FLT_MAX, 0, hex);
    const ImVec2 ss = theme::fonts.regular->CalcTextSizeA(S(12), FLT_MAX, 0, src);
    dl->AddText(theme::fonts.semibold, S(15), ImVec2(c.x - hs.x * 0.5f, c.y - hs.y + S(2)), theme::kText, hex);
    dl->AddText(theme::fonts.regular, S(12), ImVec2(c.x - ss.x * 0.5f, c.y + S(3)), alpha(theme::kText, 0.8f), src);
    ImGui::SetCursorScreenPos(ImVec2(p.x, c.y + r_out + S(12)));

    /* presets */
    {
        long sys = host_.system_accent ? host_.system_accent() : -1;
        const float h = S(30);
        const char* label = L("System", "Системный");
        const ImVec2 ts = theme::fonts.semibold->CalcTextSizeA(S(13), FLT_MAX, 0, label);
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = S(36) + ts.x + S(12);
        if (ImGui::InvisibleButton("##sys", ImVec2(w, h))) set_accent_system();
        const bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetTooltip("%s", sys >= 0 ? L("Follow the Windows accent colour", "Как акцент Windows")
                                                  : L("No system accent found: crimson is used", "Системный акцент не найден: используется багровый"));
        const bool on = settings_.accent_system;
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), on ? alpha(theme::kCrimson, 0.25f) : IM_COL32(255, 255, 255, hov ? 18 : 10), h * 0.5f);
        dl->AddRect(a, ImVec2(a.x + w, a.y + h), on ? theme::kCrimsonHi : theme::kLine, h * 0.5f, S(1));
        dl->AddCircleFilled(ImVec2(a.x + S(17), a.y + h * 0.5f), S(8),
                            theme::readable_accent(from_rgb(sys >= 0 ? (uint32_t)sys : 0xB82538u)), 20);
        dl->AddText(theme::fonts.semibold, S(13), ImVec2(a.x + S(32), a.y + (h - ts.y) * 0.5f), theme::kText, label);
    }
    ImGui::Dummy(ImVec2(0, S(2)));
    for (int i = 0; i < (int)(sizeof kAccentPresets / sizeof kAccentPresets[0]); i++) {
        const AccentPreset& ap = kAccentPresets[i];
        if (i > 0) ImGui::SameLine(0, S(8));
        ImGui::PushID(i);
        const float sz = S(26);
        const ImVec2 a = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##preset", ImVec2(sz, sz))) set_accent_rgb(ap.rgb);
        const bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetTooltip("%s", L(ap.en, ap.ru));
        const ImVec2 cc(a.x + sz * 0.5f, a.y + sz * 0.5f);
        const bool on = !settings_.accent_system && settings_.accent_rgb == ap.rgb;
        dl->AddCircleFilled(cc, sz * 0.5f - S(3), theme::readable_accent(from_rgb(ap.rgb)), 24);
        if (on || hov) dl->AddCircle(cc, sz * 0.5f, on ? theme::kText : theme::kDim, 24, S(1.5f));
        ImGui::PopID();
    }
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + S(240));
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kFaint);
    ImGui::TextUnformatted(L("Only accents change; the background stays dark.",
                             "Меняются только акценты, фон остаётся тёмным."));
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, S(6)));
    ImGui::PushFont(theme::fonts.semibold, 0.0f);
    ImGui::TextUnformatted(L("Companions", "Спутники"));
    ImGui::PopFont();
    {
        bool b = mascots_.bloom_enabled(), z = mascots_.zero_enabled();
        if (ImGui::Checkbox(L("Bloom##mascot", "Bloom##mascot"), &b)) set_mascot_enabled(b, z);
        if (ImGui::IsItemHovered() && b) toggle_hovered_ = 0;
        ImGui::SameLine(0, S(16));
        if (ImGui::Checkbox(L("Zero##mascot", "Zero##mascot"), &z)) set_mascot_enabled(b, z);
        if (ImGui::IsItemHovered() && z) toggle_hovered_ = 1;
    }
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + S(240));
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kFaint);
    ImGui::TextUnformatted(L("They take turns: the one nearer the cursor reacts.",
                             "Они реагируют по очереди: тот, кто ближе к курсору."));
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::EndPopup();
    ImGui::PopStyleVar(2);
}

/* ---------------------------------------------------------------- easter egg */

namespace {
const char* const kEggCelestial[3] = {
    "HAVE YOU SEEN THE ENDING OF D YET",
    "RECORDING",
    "YOUVE WASTED YOUR TIME AND WHERE HAS THAT GOTTEN YOU",
};
const char* const kEggEnglish[3] = {
    "Have you seen the ending of D yet?",
    "Recording",
    "You've wasted your time... and where has that gotten you?",
};
const char* const kEggRussian[3] = {
    "Ты уже видел концовку D?",
    "Запись",
    "Ты потратил своё время... и к чему это привело?",
};
}   // namespace

void SaveEditor::draw_egg(ImDrawList* dl, ImVec2 a, ImVec2 b, float bottom)
{
    if (egg_phrase_ < 0) return;
    const std::string text = kEggCelestial[egg_phrase_ % 3];
    std::vector<std::string> words;
    for (size_t i = 0; i < text.size();) {
        const size_t j = text.find(' ', i);
        words.push_back(text.substr(i, j == std::string::npos ? std::string::npos : j - i));
        if (j == std::string::npos) break;
        i = j + 1;
    }
    const float max_w = (b.x - a.x) * 0.84f, top = a.y + S(22), area = bottom - top;
    float h = S(34);
    std::vector<std::string> lines;
    for (int tries = 0; tries < 24; tries++, h *= 0.9f) {
        lines.clear();
        std::string cur;
        bool fits = true;
        for (const std::string& w : words) {
            const std::string t = cur.empty() ? w : cur + " " + w;
            if (celestial::line_width(h, t.c_str()) <= max_w) cur = t;
            else {
                if (cur.empty()) { fits = false; break; }
                lines.push_back(cur);
                cur = w;
                if (celestial::line_width(h, cur.c_str()) > max_w) { fits = false; break; }
            }
        }
        if (!cur.empty()) lines.push_back(cur);
        if (fits && lines.size() * h * 1.55f <= area) break;
    }
    const float total = lines.size() * h * 1.55f - h * 0.25f;
    float y = top + (area - total) * 0.5f;
    const ImU32 col = alpha(theme::mix(theme::kText, theme::kCrimsonHi, 0.4f), 0.2f * egg_alpha_);
    for (const std::string& l : lines) {
        const float w = celestial::line_width(h, l.c_str());
        celestial::draw_line(dl, ImVec2((a.x + b.x - w) * 0.5f, y), h, col, l.c_str());
        y += h * 1.55f;
    }
}

/* ---------------------------------------------------------------- links, mascot */

bool SaveEditor::link_chip(const char* id, int icon, const char* label, const char* url)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::PushID(id);
    const float h = S(32);
    const ImVec2 ts = theme::fonts.semibold->CalcTextSizeA(S(13), FLT_MAX, 0, label);
    const float w = S(38) + ts.x + S(14);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##chip", ImVec2(w, h));
    const bool hov = ImGui::IsItemHovered();
    if (hov) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SetTooltip("%s", url);
    }
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), hov ? alpha(theme::kCrimson, 0.2f) : IM_COL32(255, 255, 255, 10), h * 0.5f);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), hov ? theme::kCrimsonHi : theme::kLine, h * 0.5f, S(1));
    const ImVec2 ic(p.x + S(21), p.y + h * 0.5f);
    const ImU32 icol = hov ? theme::kText : theme::kDim;
    if (icon == 0) theme::icon_github(dl, ic, S(9), icol);
    else theme::icon_globe(dl, ic, S(9), icol);
    dl->AddText(theme::fonts.semibold, S(13), ImVec2(p.x + S(36), p.y + (h - ts.y) * 0.5f), theme::kText, label);
    if (clicked && host_.open_url) host_.open_url(url);
    ImGui::PopID();
    return clicked;
}

void SaveEditor::draw_mascots()
{
    const bool close = close_hovered_ || (host_.close_button_hovered && host_.close_button_hovered());
    mascots_.set_close_hovered(close);
    mascots_.set_toggle_hovered(toggle_hovered_);
    toggle_hovered_ = -1;
    const double now = ImGui::GetTime();
    /* the letters' WHY? (a shaken cursor) makes Bloom dizzy too */
    const bool why = letters_.why_active();
    if (why && !why_was_active_) mascots_.on_shake(now);
    why_was_active_ = why;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 mouse = ImGui::IsMousePosValid() ? ImGui::GetIO().MousePos : ImVec2(-FLT_MAX, -FLT_MAX);
    mascots_.draw(ImGui::GetForegroundDrawList(), vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), mouse, now);
    /* Zero is about to cut the program: the unsaved edits are kept first, and nothing closes unless that worked */
    if (mascots_.take_save_request()) {
        const bool ok = write_recovery();
        mascots_.crash_save_done(ok, now);
        if (!ok)
            notify(L("Zero could not keep your edits, so she put the sword away.", "Zero не смогла сохранить правки и убрала меч."), theme::kErr);
    }
    if (mascots_.crash_quit()) quit_ = true;

    /* Small invisible windows over the companions: clicks on them are theirs
     * (the 6-click easter egg) and do not fall through to the drop zone. */
    if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) return;
    struct Hit { const char* id; dod3ui::MascotId who; bool on; ImVec2 a, b; };
    const Hit hits[2] = { { "##hit-bloom", MascotId::Bloom, mascots_.bloom_visible(), mascots_.bloom_min(), mascots_.bloom_max() },
                          { "##hit-zero", MascotId::Zero, mascots_.zero_visible(), mascots_.zero_min(), mascots_.zero_max() } };
    for (const Hit& h : hits) {
        if (!h.on || h.b.x <= h.a.x || h.b.y <= h.a.y) continue;
        ImGui::SetNextWindowPos(h.a);
        ImGui::SetNextWindowSize(ImVec2(h.b.x - h.a.x, h.b.y - h.a.y));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
        if (ImGui::Begin(h.id, nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoBringToFrontOnFocus)) {
            ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
            ImGui::SetCursorPos(ImVec2(0, 0));
            /* press starts a click or a drag; the companions work out which from how the mouse moves */
            ImGui::InvisibleButton("##pet", ImVec2(h.b.x - h.a.x, h.b.y - h.a.y));
            if (ImGui::IsItemActivated()) mascots_.on_press(h.who, ImGui::GetIO().MousePos, now);
        }
        ImGui::End();
        ImGui::PopStyleVar(3);
    }
}

void SaveEditor::draw_letters()
{
    if (!save_.loaded()) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 a = vp->Pos, b(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y);
    const ImVec2 mouse = ImGui::IsMousePosValid() ? ImGui::GetIO().MousePos : ImVec2(-FLT_MAX, -FLT_MAX);
    {
        const float m = S(36);
        auto near = [&](ImVec2 lo, ImVec2 hi) {
            return mouse.x >= lo.x - m && mouse.x <= hi.x + m && mouse.y >= lo.y - m && mouse.y <= hi.y + m;
        };
        const bool petting = mascots_.bloom_carried() || (mascots_.bloom_visible() && near(mascots_.bloom_min(), mascots_.bloom_max())) ||
                             (mascots_.zero_visible() && near(mascots_.zero_min(), mascots_.zero_max()));
        letters_.set_shake_enabled(!petting);
    }
    letters_.update(ImGui::GetIO().DeltaTime, mouse, a, b);
    const ImU32 col = theme::mix(theme::kText, theme::kCrimsonHi, 0.35f);
    /* idle letters stay behind the cards; "WHY?" steps in front so it can be read */
    letters_.draw(ImGui::GetWindowDrawList(), theme::alpha(col, 0.07f), false);
    if (letters_.why_active())
        letters_.draw(ImGui::GetForegroundDrawList(), theme::alpha(col, 0.22f), true);
}

/* Maxing everything right after opening a save does not go unnoticed. */
void SaveEditor::note_max_action()
{
    const double now = ImGui::GetTime();
    if (now - loaded_at_ > 30.0 || mascots_.zero_has_bitten()) return;
    if (++quick_max_ >= 3) mascots_.bite(now);
}

/* ---------------------------------------------------------------- actions */

std::string SaveEditor::error_message(Error e) const
{
    switch (e) {
    case Error::None: return L("OK", "OK");
    case Error::OpenFailed: return L("The file could not be opened.", "Не удалось открыть файл.");
    case Error::ReadFailed: return L("The file could not be read.", "Не удалось прочитать файл.");
    case Error::WriteFailed: return L("The file could not be written.", "Не удалось записать файл.");
    case Error::BackupFailed:
        return L("The .bak backup could not be created, so nothing was written.",
                 "Не удалось создать резервную копию .bak, поэтому файл не записан.");
    case Error::WrongSize:
        return L("This is not a Drakengard 3 PAYLOAD: it must be exactly 49 152 bytes.",
                 "Это не PAYLOAD от Drakengard 3: размер должен быть ровно 49 152 байта.");
    case Error::Encrypted:
        return L("This PAYLOAD is encrypted (copied from a real PS3). Decrypt it first with Apollo Save Tool, "
                 "Bruteforce Save Data or RPCS3, then open it again.",
                 "Этот PAYLOAD зашифрован (сейв с настоящей PS3). Сначала расшифруйте его в Apollo Save Tool, "
                 "Bruteforce Save Data или RPCS3, а потом откройте снова.");
    case Error::BadHeader:
        return L("This is not a Drakengard 3 PAYLOAD: the header is not 0x00000006.",
                 "Это не PAYLOAD от Drakengard 3: заголовок не равен 0x00000006.");
    case Error::NotLoaded: return L("No save is open.", "Сохранение не открыто.");
    }
    return error_text(e);
}

void SaveEditor::notify(const std::string& text, ImU32 colour)
{
    toast_ = text;
    toast_colour_ = colour;
    toast_time_ = ImGui::GetTime();
}

void SaveEditor::open(const fs::path& path)
{
    if (save_.dirty()) {
        pending_ = Pending::Open;
        pending_path_ = path;
        open_confirm_ = true;
        return;
    }
    do_open(path);
}

void SaveEditor::request_close()
{
    if (!save_.dirty()) {
        quit_ = true;
        return;
    }
    pending_ = Pending::Quit;
    open_confirm_ = true;
}

void SaveEditor::do_open(const fs::path& path)
{
    const Error e = save_.load(path);
    if (e != Error::None) {
        last_error_ = error_message(e);
        notify(last_error_, theme::kErr);
        return;
    }
    last_error_.clear();
    last_backup_.clear();
    loaded_at_ = ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0;
    quick_max_ = 0;
    letters_.reset();
    notify(std::string(L("Opened ", "Открыт ")) + utf8(path.filename()), theme::kOk);
}

bool SaveEditor::do_save(const fs::path& path)
{
    fs::path bak;
    const Error e = save_.save(path, auto_backup_, &bak);
    if (e != Error::None) {
        notify(error_message(e), theme::kErr);
        return false;
    }
    if (!bak.empty()) last_backup_ = bak;
    std::string msg = std::string(L("Saved ", "Сохранено: ")) + utf8(path.filename());
    if (!bak.empty()) msg += std::string(L(" (backup: ", " (копия: ")) + utf8(bak.filename()) + ")";
    notify(msg, theme::kOk);
    mascots_.on_saved(ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0);
    return true;
}

void SaveEditor::on_open_clicked()
{
    if (!host_.pick_open) return;
    const fs::path p = host_.pick_open();
    if (!p.empty()) open(p);
}

void SaveEditor::on_save_as_clicked()
{
    if (!host_.pick_save || !save_.loaded()) return;
    const fs::path p = host_.pick_save(save_.path().empty() ? fs::path("PAYLOAD") : save_.path());
    if (!p.empty()) do_save(p);
}

std::string SaveEditor::window_title() const
{
    std::string t = "Drakengard 3 Save Editor";
    if (save_.loaded()) {
        const fs::path& p = save_.path();
        t += " \xE2\x80\x93 ";
        t += p.has_parent_path() ? utf8(p.parent_path().filename() / p.filename()) : utf8(p.filename());
        if (save_.dirty()) t += " \xE2\x80\xA2";
    }
    if (mascots_.crash_phase() >= 4) t += " (Not Responding)";
    return t;
}

/* ---------------------------------------------------------------- frame */

void SaveEditor::draw_window()
{
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("##dod3-save-editor", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar);
    theme::draw_backdrop(ImGui::GetWindowDrawList(), vp->WorkPos,
                         ImVec2(vp->WorkPos.x + vp->WorkSize.x, vp->WorkPos.y + vp->WorkSize.y));
    draw_panel();
    ImGui::End();
}

void SaveEditor::draw_panel()
{
    /* Ctrl+O / Ctrl+S / Ctrl+Shift+S */
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, ImGuiInputFlags_RouteGlobal)) on_open_clicked();
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, ImGuiInputFlags_RouteGlobal) && save_.loaded()) do_save(save_.path());
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S, ImGuiInputFlags_RouteGlobal)) on_save_as_clicked();

    const float pad = S(24);
    ImGui::SetCursorPos(ImVec2(pad, S(18)));
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(10), S(10)));
    const float full_w = ImGui::GetContentRegionAvail().x - pad;
    ImGui::BeginChild("##editor-root", ImVec2(full_w, ImGui::GetContentRegionAvail().y - S(8)), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground);
    draw_letters();
    draw_header();
    draw_toolbar();
    if (save_.loaded()) {
        draw_tabs();
        const float footer_h = S(34);
        ImGui::BeginChild("##content", ImVec2(0, ImGui::GetContentRegionAvail().y - footer_h - mascots_.reserved_bottom()), ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoBackground);
        ImGui::Dummy(ImVec2(0, S(2)));
        switch (tab_) {
        case Tab::Resources: draw_resources(); break;
        case Tab::Progress: draw_progress(); break;
        case Tab::Info: draw_info(); break;
        }
        ImGui::Dummy(ImVec2(0, S(8)));
        ImGui::EndChild();
    } else {
        draw_empty_state();
    }
    draw_footer();
    draw_confirm_modal();
    draw_recovery_modal();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    draw_mascots();
}

void SaveEditor::draw_header()
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = S(56);
    const float r = S(24);
    theme::draw_zero_flower(dl, ImVec2(p.x + r, p.y + h * 0.5f), r, theme::kCrimsonHi, theme::kGold,
                            (float)ImGui::GetTime() * 0.05f, 1.6f);

    const float tx = p.x + r * 2 + S(16);
    dl->AddText(theme::fonts.display, S(26), ImVec2(tx, p.y + S(4)), theme::kText, "DRAKENGARD 3");
    const float title_w = theme::fonts.display->CalcTextSizeA(S(26), FLT_MAX, 0, "DRAKENGARD 3").x;
    dl->AddText(theme::fonts.semibold, S(13), ImVec2(tx + title_w + S(12), p.y + S(15)), theme::kGold,
                L("SAVE EDITOR", "РЕДАКТОР СОХРАНЕНИЙ"));
    dl->AddText(theme::fonts.regular, S(14), ImVec2(tx, p.y + S(36)), theme::kDim,
                "PAYLOAD \xC2\xB7 dod3-recomp / RPCS3 \xC2\xB7 US / EU / JP");

    /* language switch: a two-segment pill on the right */
    const char* segs[2] = { "RU", "EN" };
    const float seg_w = S(44), seg_h = S(30);
    const ImVec2 sp(p.x + ImGui::GetContentRegionAvail().x - seg_w * 2, p.y + (h - seg_h) * 0.5f);
    dl->AddRectFilled(sp, ImVec2(sp.x + seg_w * 2, sp.y + seg_h), IM_COL32(255, 255, 255, 12), seg_h * 0.5f);
    dl->AddRect(sp, ImVec2(sp.x + seg_w * 2, sp.y + seg_h), theme::kLine, seg_h * 0.5f);
    for (int i = 0; i < 2; i++) {
        const Lang l = i == 0 ? Lang::Ru : Lang::En;
        const ImVec2 a(sp.x + seg_w * i, sp.y), b(a.x + seg_w, a.y + seg_h);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##lang", ImVec2(seg_w, seg_h)) && lang_ != l) {
            lang_ = l;
            settings_.language_set = true;
            save_settings();
        }
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        const bool on = lang_ == l;
        if (on) dl->AddRectFilled(ImVec2(a.x + S(2), a.y + S(2)), ImVec2(b.x - S(2), b.y - S(2)), theme::kCrimson, seg_h * 0.5f);
        else if (hovered) dl->AddRectFilled(ImVec2(a.x + S(2), a.y + S(2)), ImVec2(b.x - S(2), b.y - S(2)), IM_COL32(255, 255, 255, 16), seg_h * 0.5f);
        const ImVec2 ts = theme::fonts.semibold->CalcTextSizeA(S(13), FLT_MAX, 0, segs[i]);
        dl->AddText(theme::fonts.semibold, S(13), ImVec2(a.x + (seg_w - ts.x) * 0.5f, a.y + (seg_h - ts.y) * 0.5f),
                    on ? theme::kText : theme::kDim, segs[i]);
    }
    draw_accent_button(ImVec2(sp.x - S(10) - seg_h, sp.y), seg_h);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + S(10)));
    /* a hairline with a crimson start */
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 lp = ImGui::GetCursorScreenPos();
    dl->AddRectFilledMultiColor(lp, ImVec2(lp.x + w * 0.35f, lp.y + S(1)), theme::kCrimson, alpha(theme::kCrimson, 0.0f),
                                alpha(theme::kCrimson, 0.0f), theme::kCrimson);
    dl->AddRectFilled(ImVec2(lp.x, lp.y), ImVec2(lp.x + w, lp.y + S(1)), theme::kLine);
    ImGui::Dummy(ImVec2(w, S(6)));
}

void SaveEditor::draw_toolbar()
{
    if (theme::button(L("Open PAYLOAD\xE2\x80\xA6", "Открыть PAYLOAD\xE2\x80\xA6"), ButtonKind::Secondary)) on_open_clicked();
    ImGui::SetItemTooltip("%s", L("Ctrl+O \xC2\xB7 or drop a PAYLOAD onto the window",
                                  "Ctrl+O \xC2\xB7 или перетащите PAYLOAD в окно"));
    ImGui::SameLine();
    const bool can_save = save_.loaded() && !save_.path().empty();
    if (theme::button(L("Save", "Сохранить"), save_.dirty() ? ButtonKind::Primary : ButtonKind::Secondary, ImVec2(0, 0),
                      can_save))
        do_save(save_.path());
    ImGui::SetItemTooltip("Ctrl+S");
    ImGui::SameLine();
    if (theme::button(L("Save as\xE2\x80\xA6", "Сохранить как\xE2\x80\xA6"), ButtonKind::Secondary, ImVec2(0, 0),
                      save_.loaded()))
        on_save_as_clicked();
    ImGui::SetItemTooltip("Ctrl+Shift+S");
    ImGui::SameLine();
    if (theme::button(L("Revert", "Отменить правки"), ButtonKind::Ghost, ImVec2(0, 0), save_.dirty())) {
        save_.revert();
        notify(L("Changes discarded.", "Правки отменены."), theme::kDim);
    }
    ImGui::SameLine(0, S(18));
    ImGui::AlignTextToFramePadding();
    if (ImGui::Checkbox(L("Back up to .bak", "Копия в .bak"), &auto_backup_)) save_settings();
    ImGui::SetItemTooltip("%s", L("Before saving over a file, copy it to PAYLOAD.bak next to it.",
                                  "Перед перезаписью файла сохранять его прежнюю версию рядом как PAYLOAD.bak."));

    /* the status pill, right-aligned */
    std::string text;
    ImU32 dot;
    if (!save_.loaded()) {
        text = L("No file", "Файл не открыт");
        dot = theme::kFaint;
    } else if (save_.dirty()) {
        text = std::string(L("Unsaved changes", "Есть несохранённые правки")) + " \xC2\xB7 " +
               std::to_string(save_.changed_words().size()) + L(" values", " знач.");
        dot = theme::kGold;
    } else {
        text = L("Valid \xC2\xB7 saved", "Формат верный \xC2\xB7 сохранено");
        dot = theme::kOk;
    }
    ImGui::PushFont(theme::fonts.semibold, theme::kFontSize * 0.85f);
    const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
    ImGui::PopFont();
    const float pill_w = ts.x + S(34), pill_h = ImGui::GetFrameHeight();
    ImGui::SameLine();
    const float avail = ImGui::GetContentRegionAvail().x;
    if (avail > pill_w) {
        ImGui::SameLine(0, avail - pill_w);
        const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + pill_w, a.y + pill_h);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, b, alpha(dot, 0.10f), pill_h * 0.5f);
        dl->AddRect(a, b, alpha(dot, 0.45f), pill_h * 0.5f);
        const float pulse = save_.dirty() ? 0.6f + 0.4f * std::sin((float)ImGui::GetTime() * 4.0f) : 1.0f;
        dl->AddCircleFilled(ImVec2(a.x + S(14), a.y + pill_h * 0.5f), S(4), alpha(dot, pulse), 12);
        dl->AddText(theme::fonts.semibold, S(theme::kFontSize * 0.85f), ImVec2(a.x + S(24), a.y + (pill_h - ts.y) * 0.5f),
                    theme::kText, text.c_str());
        ImGui::Dummy(ImVec2(pill_w, pill_h));
        if (save_.loaded()) ImGui::SetItemTooltip("%s", utf8(save_.path()).c_str());
    } else {
        ImGui::NewLine();
    }
    ImGui::Dummy(ImVec2(0, S(2)));
}

void SaveEditor::draw_tabs()
{
    struct Item {
        Tab tab;
        const char* label;
    };
    const Item items[] = { { Tab::Resources, L("Resources", "Ресурсы") },
                           { Tab::Progress, L("Progress & unlocks", "Прогресс и анлоки") },
                           { Tab::Info, L("File info", "О файле") } };
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float h = S(38);
    float x = start.x;
    for (const Item& it : items) {
        ImGui::PushFont(theme::fonts.semibold, theme::kFontSize);
        const ImVec2 ts = ImGui::CalcTextSize(it.label);
        ImGui::PopFont();
        const float w = ts.x + S(28);
        ImGui::SetCursorScreenPos(ImVec2(x, start.y));
        ImGui::PushID((int)it.tab);
        if (ImGui::InvisibleButton("##tab", ImVec2(w, h))) tab_ = it.tab;
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        const bool on = tab_ == it.tab;
        if (on) {
            dl->AddRectFilled(ImVec2(x, start.y), ImVec2(x + w, start.y + h), alpha(theme::kCrimson, 0.10f), S(8),
                              ImDrawFlags_RoundCornersTop);
            dl->AddRectFilled(ImVec2(x + S(10), start.y + h - S(3)), ImVec2(x + w - S(10), start.y + h), theme::kCrimsonHi, S(2));
        } else if (hovered) {
            dl->AddRectFilled(ImVec2(x, start.y), ImVec2(x + w, start.y + h), IM_COL32(255, 255, 255, 8), S(8),
                              ImDrawFlags_RoundCornersTop);
        }
        dl->AddText(theme::fonts.semibold, S(theme::kFontSize), ImVec2(x + S(14), start.y + (h - ts.y) * 0.5f - S(1)),
                    on ? theme::kText : (hovered ? theme::kText : theme::kDim), it.label);
        x += w + S(4);
    }
    const float w = ImGui::GetContentRegionAvail().x;
    dl->AddRectFilled(ImVec2(start.x, start.y + h), ImVec2(start.x + w, start.y + h + S(1)), theme::kLine);
    ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + h + S(10)));
}

void SaveEditor::draw_empty_state()
{
    const float footer_h = S(34);
    const float reserve = mascots_.reserved_bottom();
    const ImVec2 avail(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - footer_h);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a(p.x + S(2), p.y + S(8)), b(p.x + avail.x - S(2), p.y + avail.y - S(8) - reserve);
    ImGui::SetCursorScreenPos(a);
    const bool clicked = ImGui::InvisibleButton("##drop", ImVec2(b.x - a.x, b.y - a.y));
    const bool hovered = ImGui::IsItemHovered();
    if (clicked) on_open_clicked();

    /* the glow eases in on hover or while a file is dragged over the window */
    const float target = drag_over_ ? 1.0f : (hovered ? 0.7f : 0.0f);
    const float k = std::min(1.0f, ImGui::GetIO().DeltaTime * 10.0f);
    drop_glow_ += (target - drop_glow_) * k;
    const float g = drop_glow_;
    const float rounding = S(16);
    dl->AddRectFilled(a, b, theme::mix(alpha(theme::kCard, 0.6f), alpha(theme::kCard, 0.9f), g), rounding);
    if (g > 0.01f) dl->AddRectFilled(a, b, alpha(theme::kCrimson, 0.06f * g), rounding);
    /* the dashed border follows the rounded corners; it marches while lit */
    const ImU32 dash = theme::mix(alpha(theme::kCrimson, 0.5f), theme::kCrimsonHi, g);
    const float phase = (float)ImGui::GetTime() * S(18) * g;
    theme::dashed_round_rect(dl, a, b, rounding, dash, S(1.5f) + S(0.5f) * g, S(8), S(6), phase);

    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - S(40));

    /* a quiet secret: linger over the empty drop zone and faint script appears */
    {
        const float dt = ImGui::GetIO().DeltaTime;
        egg_hover_ = (hovered && !drag_over_) ? egg_hover_ + dt : 0.0f;
        const float egg_target = egg_hover_ > 1.0f ? 1.0f : 0.0f;
        if (egg_target > 0.0f && egg_alpha_ < 0.01f) egg_phrase_ = (egg_phrase_ + 1) % 3;
        egg_alpha_ += (egg_target - egg_alpha_) * std::min(1.0f, dt * (egg_target > 0.0f ? 1.2f : 4.0f));
        if (egg_alpha_ < 0.002f) egg_alpha_ = 0.0f;
        if (egg_alpha_ > 0.0f) draw_egg(dl, a, ImVec2(b.x, b.y), c.y - S(70));
        if (egg_alpha_ > 0.9f && egg_hover_ > 5.0f && egg_phrase_ >= 0) ImGui::SetTooltip("%s", L(kEggEnglish[egg_phrase_], kEggRussian[egg_phrase_]));
    }

    theme::draw_zero_flower(dl, c, S(56) * (1.0f + 0.06f * g), theme::kCrimsonHi, theme::kGold,
                            (float)ImGui::GetTime() * 0.12f, 2.0f);

    auto centred = [&](ImFont* f, float size, float y, ImU32 col, const char* text, float wrap = 0.0f) {
        const ImVec2 ts = f->CalcTextSizeA(size, FLT_MAX, wrap, text);
        dl->AddText(f, size, ImVec2(c.x - ts.x * 0.5f, y), col, text, nullptr, wrap);
        return ts.y;
    };
    float y = c.y + S(76);
    y += centred(theme::fonts.display, S(24), y, theme::kText,
                 L("Drop your PAYLOAD here", "Перетащите сюда файл PAYLOAD")) + S(8);
    y += centred(theme::fonts.regular, S(15), y, theme::kDim,
                 L("or click to browse \xC2\xB7 Ctrl+O", "или нажмите, чтобы выбрать \xC2\xB7 Ctrl+O")) + S(18);
    y += centred(theme::fonts.semibold, S(13), y, theme::kDim,
                 drag_over_ ? L("Release to open", "Отпустите, чтобы открыть")
                            : L("Where the PAYLOAD is:", "Где лежит PAYLOAD:")) + S(8);

    /* the save folders: a label column and a path column, scaled down to fit */
    struct PathRow {
        const char* label;
        const char* path;
    };
    const PathRow rows[] = {
        { "dod3-recomp", L("<folder with dod3.exe>\\gamedata\\dev_hdd0\\home\\00000001\\savedata\\NPUB31251-SAVE\\PAYLOAD",
                           "<папка с dod3.exe>\\gamedata\\dev_hdd0\\home\\00000001\\savedata\\NPUB31251-SAVE\\PAYLOAD") },
        { "RPCS3", L("<folder with rpcs3.exe>\\dev_hdd0\\home\\00000001\\savedata\\<ID>-SAVE\\PAYLOAD",
                     "<папка с rpcs3.exe>\\dev_hdd0\\home\\00000001\\savedata\\<ID>-SAVE\\PAYLOAD") },
    };
    const char* note = L("<ID>: BLUS31197 \xC2\xB7 NPUB31251 \xC2\xB7 NPEB01407 \xC2\xB7 BLJM61043  \xE2\x80\x93  "
                         "decrypted PAYLOAD files only",
                         "<ID>: BLUS31197 \xC2\xB7 NPUB31251 \xC2\xB7 NPEB01407 \xC2\xB7 BLJM61043  \xE2\x80\x93  "
                         "только расшифрованные PAYLOAD");
    {
        float fs = S(13);
        float label_w = 0.0f, path_w = 0.0f;
        for (const PathRow& r : rows) {
            label_w = std::max(label_w, theme::fonts.semibold->CalcTextSizeA(fs, FLT_MAX, 0, r.label).x);
            path_w = std::max(path_w, theme::fonts.regular->CalcTextSizeA(fs, FLT_MAX, 0, r.path).x);
        }
        const float gap = S(14), pad = S(14);
        float box_w = label_w + gap + path_w + pad * 2;
        const float max_w = (b.x - a.x) - S(48);
        if (box_w > max_w) {   /* a narrow window: smaller type rather than a clipped path */
            const float s = max_w / box_w;
            fs *= s;
            label_w *= s;
            path_w *= s;
            box_w = max_w;
        }
        const float line_h = fs * 1.55f;
        const ImVec2 ba(c.x - box_w * 0.5f, y), bb(c.x + box_w * 0.5f, y + pad * 1.4f + line_h * 2);
        dl->AddRectFilled(ba, bb, IM_COL32(0, 0, 0, 70), S(10));
        dl->AddRect(ba, bb, theme::kLine, S(10));
        float ly = ba.y + pad * 0.7f;
        for (const PathRow& r : rows) {
            dl->AddText(theme::fonts.semibold, fs, ImVec2(ba.x + pad, ly), theme::kGold, r.label);
            dl->AddText(theme::fonts.regular, fs, ImVec2(ba.x + pad + label_w + gap, ly), theme::kDim, r.path);
            ly += line_h;
        }
        y = bb.y + S(10);
        const float nfs = std::min(S(12.5f), fs);
        const ImVec2 ns = theme::fonts.regular->CalcTextSizeA(nfs, FLT_MAX, 0, note);
        dl->AddText(theme::fonts.regular, nfs, ImVec2(c.x - ns.x * 0.5f, y), theme::kFaint, note);
        y += ns.y + S(18);
    }
    if (!last_error_.empty()) {
        const float wrap = std::min(S(620), avail.x - S(40));
        const ImVec2 ts = theme::fonts.semibold->CalcTextSizeA(S(14), FLT_MAX, wrap, last_error_.c_str());
        /* under the paths when it fits, else pinned to the bottom of the zone */
        const float eh = ts.y + S(24);
        const float top = std::min(y, b.y - S(20) - eh);
        const ImVec2 ea(c.x - ts.x * 0.5f - S(14), top), eb(c.x + ts.x * 0.5f + S(14), top + eh);
        dl->AddRectFilled(ea, eb, alpha(theme::kErr, 0.12f), S(10));
        dl->AddRect(ea, eb, alpha(theme::kErr, 0.5f), S(10));
        dl->AddText(theme::fonts.semibold, S(14), ImVec2(ea.x + S(14), ea.y + S(12)), theme::kErr, last_error_.c_str(),
                    nullptr, wrap);
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + avail.y));
    ImGui::Dummy(ImVec2(0, 0));
}

/* An unsigned field: the current value in, the edited value out. */
bool SaveEditor::u32_field(const char* id, uint32_t value, uint32_t max, uint32_t* out, float width)
{
    uint32_t v = value;
    ImGui::SetNextItemWidth(width);
    ImGui::PushFont(theme::fonts.semibold, 0.0f);
    const bool changed = ImGui::InputScalar(id, ImGuiDataType_U32, &v, nullptr, nullptr, "%u");
    ImGui::PopFont();
    if (changed) {
        *out = std::min(v, max);
        if (*out != value) on_value_edited();
        return *out != value;
    }
    return false;
}

void SaveEditor::draw_resources()
{
    const float avail = ImGui::GetContentRegionAvail().x;
    const bool two_col = avail > S(760);
    const float col_w = two_col ? (avail - S(12)) * 0.5f : avail;
    const float label_w = 150;
    const float input_w = S(150);
    uint32_t nv;

    /* Gold */
    ImGui::BeginGroup();
    theme::begin_card("gold", L("Gold", "Золото"),
                      L("Money Zero carries, and the lifetime total the game counts for its records.",
                        "Деньги у Зеро и общий заработок за всё время (для статистики игры)."),
                      col_w);
    theme::field_label(L("Carried", "С собой"), label_w);
    if (u32_field("##carry", save_.carry_gold(), kMaxGold, &nv, input_w)) save_.set_carry_gold(nv);
    ImGui::SameLine();
    if (theme::button("+100 000##carry", ButtonKind::Secondary))
        save_.set_carry_gold((uint32_t)std::min<uint64_t>((uint64_t)save_.carry_gold() + 100000, kMaxGold));
    ImGui::SameLine();
    if (theme::button(L("Max##carry", "Макс##carry"), ButtonKind::Secondary)) {
        save_.set_carry_gold(kMaxGold);
        note_max_action();
    }

    theme::field_label(L("Total earned", "Всего заработано"), label_w);
    if (u32_field("##total", save_.total_gold(), kMaxGold, &nv, input_w)) save_.set_total_gold(nv);
    ImGui::SameLine();
    if (theme::button(L("Max##total", "Макс##total"), ButtonKind::Secondary)) {
        save_.set_total_gold(kMaxGold);
        note_max_action();
    }
    ImGui::Dummy(ImVec2(0, S(2)));
    dim_text((std::string(L("Carried: ", "С собой: ")) + grouped(save_.carry_gold(), lang_) + "   \xC2\xB7   " +
              L("Limit: ", "Предел: ") + grouped(kMaxGold, lang_))
                 .c_str(),
             0.85f);
    theme::end_card();
    ImGui::EndGroup();

    if (two_col) ImGui::SameLine(0, S(12));

    /* Zero */
    ImGui::BeginGroup();
    theme::begin_card("zero", L("Zero", "Зеро"),
                      L("Experience decides Zero's level; the game recomputes the level from it.",
                        "Опыт определяет уровень Зеро; игра сама пересчитает уровень по нему."),
                      col_w);
    theme::field_label(L("Experience", "Опыт"), label_w);
    if (u32_field("##exp", save_.zero_exp(), kMaxExp, &nv, input_w)) save_.set_zero_exp(nv);
    ImGui::SameLine();
    if (theme::button(L("Max##exp", "Макс##exp"), ButtonKind::Secondary)) {
        save_.set_zero_exp(kMaxExp);
        note_max_action();
    }

    theme::field_label(L("Level", "Уровень"), label_w);
    ImGui::PushFont(theme::fonts.semibold, 0.0f);
    ImGui::Text("%u", save_.zero_level_guess());
    ImGui::PopFont();
    ImGui::SameLine();
    theme::tag(L("READ-ONLY \xC2\xB7 INFERRED", "ТОЛЬКО ЧТЕНИЕ \xC2\xB7 ПРЕДПОЛОЖИТЕЛЬНО"), theme::kGold);
    ImGui::SetItemTooltip("%s", L("u32 at 0x50. Matches the level shown in game in the reference save, "
                                  "but is not in any public patch list, so it is not editable.",
                                  "u32 по адресу 0x50. В эталонном сейве совпадает с уровнем в игре, "
                                  "но нет ни в одном публичном списке патчей, поэтому не редактируется."));
    ImGui::Dummy(ImVec2(0, S(2)));
    dim_text((std::string(L("Experience: ", "Опыт: ")) + grouped(save_.zero_exp(), lang_)).c_str(), 0.85f);
    theme::end_card();
    ImGui::EndGroup();

    /* Materials */
    theme::begin_card("materials", L("Weapon upgrade materials", "Материалы для улучшения оружия"),
                      L("The five material counters at 0x2AC\xE2\x80\x93" "0x2BC (0\xE2\x80\x93" "999). Each row has its presets; "
                        "the buttons below set all five at once.",
                        "Пять счётчиков материалов (0x2AC\xE2\x80\x93" "0x2BC, 0\xE2\x80\x93" "999). У каждой строки свои "
                        "пресеты, кнопки внизу ставят значение сразу всем."),
                      avail);
    const float mat_label_w = 130;
    for (int i = 0; i < kMaterialCount; i++) {
        ImGui::PushID(i);
        char lbl[48];
        std::snprintf(lbl, sizeof lbl, "%s %s", L("Material", "Материал"), kRoman[i]);
        theme::field_label(lbl, mat_label_w);
        if (u32_field("##mat", save_.material(i), kMaxMaterial, &nv, S(110))) save_.set_material(i, nv);
        for (uint32_t preset : { 50u, 99u, 999u }) {
            ImGui::SameLine();
            char b[16];
            std::snprintf(b, sizeof b, "%u", preset);
            if (theme::button(b, save_.material(i) == preset ? ButtonKind::Primary : ButtonKind::Secondary,
                              ImVec2(S(52), 0)))
            {
                save_.set_material(i, preset);
                if (preset == kMaxMaterial) note_max_action();
            }
        }
        ImGui::SameLine(0, S(18));
        const float bar_w = ImGui::GetContentRegionAvail().x;
        if (bar_w > S(80)) theme::progress((float)save_.material(i) / (float)kMaxMaterial, nullptr, bar_w);
        else ImGui::NewLine();
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, S(4)));
    if (theme::button(L("Max all (999)", "Всё на максимум (999)"), ButtonKind::Primary)) {
        save_.set_all_materials(kMaxMaterial);
        note_max_action();
    }
    ImGui::SameLine();
    if (theme::button(L("All to 99", "Всё по 99"), ButtonKind::Secondary)) save_.set_all_materials(99);
    ImGui::SameLine();
    if (theme::button(L("All to 50", "Всё по 50"), ButtonKind::Secondary)) save_.set_all_materials(50);
    theme::end_card();
}

void SaveEditor::draw_progress()
{
    const Summary sum = save_.summary();
    const float avail = ImGui::GetContentRegionAvail().x;

    /* the stat tiles */
    {
        int owned_total = 0, base_total = 0, base_owned = 0;
        for (int t = 0; t < kWeaponTypeCount; t++) {
            owned_total += sum.weapons_owned[t];
            base_total += weapon_base_count((WeaponType)t);
            base_owned += sum.weapons_base_owned[t];
        }
        struct Tile {
            const char* label;
            int value, of;
        };
        const Tile tiles[3] = { { L("Missions cleared", "Миссий пройдено"), sum.missions_cleared, kMissionCount },
                                { L("Accord's requests", "Заказы Аккорд"), sum.accord_cleared, kAccordCount },
                                { L("Base-game weapons", "Оружие основной игры"), base_owned, base_total } };
        const float tw = (avail - S(12) * 2) / 3.0f, th = S(84);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        for (int i = 0; i < 3; i++) {
            const ImVec2 a(p.x + (tw + S(12)) * i, p.y), b(a.x + tw, a.y + th);
            const bool full = i == 2 ? base_owned >= base_total : tiles[i].value >= tiles[i].of;
            dl->AddRectFilled(a, b, theme::kCard, S(12));
            dl->AddRect(a, b, full ? alpha(theme::kGold, 0.45f) : theme::kLine, S(12));
            dl->AddText(theme::fonts.regular, S(13.5f), ImVec2(a.x + S(16), a.y + S(12)), theme::kDim, tiles[i].label);
            char big[32], small[32];
            std::snprintf(big, sizeof big, "%d", tiles[i].value);
            std::snprintf(small, sizeof small, " / %d", tiles[i].of);
            dl->AddText(theme::fonts.display, S(30), ImVec2(a.x + S(16), a.y + S(34)), full ? theme::kGold : theme::kText, big);
            const float bw = theme::fonts.display->CalcTextSizeA(S(30), FLT_MAX, 0, big).x;
            dl->AddText(theme::fonts.semibold, S(15), ImVec2(a.x + S(16) + bw, a.y + S(48)), theme::kFaint, small);
            if (i == 2 && owned_total > base_owned) {
                char extra[48];
                std::snprintf(extra, sizeof extra, "+%d DLC", owned_total - base_owned);
                const ImVec2 es = theme::fonts.semibold->CalcTextSizeA(S(12), FLT_MAX, 0, extra);
                dl->AddText(theme::fonts.semibold, S(12), ImVec2(b.x - es.x - S(14), a.y + S(14)), theme::kGold, extra);
            }
            theme::draw_zero_flower(dl, ImVec2(b.x - S(30), b.y - S(28)), S(16), alpha(theme::kCrimson, full ? 0.9f : 0.35f),
                                    alpha(theme::kGold, full ? 1.0f : 0.3f), 0.0f, 1.0f);
        }
        ImGui::Dummy(ImVec2(avail, th + S(4)));
    }

    const bool two_col = avail > S(760);
    const float col_w = two_col ? (avail - S(12)) * 0.5f : avail;
    char buf[96];

    /* Missions */
    ImGui::BeginGroup();
    theme::begin_card("missions", L("Story & missions", "Сюжет и миссии"),
                      L("48 mission entries (0x2CC) and the progress value at 0x2C4. Cleared missions keep their value; "
                        "only empty ones become 1.",
                        "48 записей миссий (0x2CC) и счётчик прогресса в 0x2C4. Пройденные миссии сохраняют своё "
                        "значение, пустые получают 1."),
                      col_w);
    std::snprintf(buf, sizeof buf, "%d / %d", sum.missions_cleared, kMissionCount);
    theme::progress((float)sum.missions_cleared / kMissionCount, buf);
    std::snprintf(buf, sizeof buf, "%s 0x2C4 = %u", L("Progress value", "Счётчик прогресса"), save_.mission_count_value());
    dim_text(buf, 0.85f);
    const bool missions_done = sum.missions_cleared >= kMissionCount && save_.mission_count_value() >= kMissionCountValue;
    if (theme::button(missions_done ? L("All missions cleared", "Все миссии пройдены")
                                    : L("Unlock all missions", "Открыть все миссии"),
                      missions_done ? ButtonKind::Ghost : ButtonKind::Primary, ImVec2(-FLT_MIN, 0), !missions_done)) {
        const int n = save_.unlock_all_missions();
        note_max_action();
        std::snprintf(buf, sizeof buf, "%s %d", L("Missions unlocked:", "Открыто миссий:"), n);
        notify(buf, theme::kOk);
    }
    theme::end_card();
    ImGui::EndGroup();
    if (two_col) ImGui::SameLine(0, S(12));

    /* Accord */
    ImGui::BeginGroup();
    theme::begin_card("accord", L("Accord's requests", "Заказы Аккорд"),
                      L("72 side-request entries (0x4D0). Finished requests keep their value; only empty ones become 1.",
                        "72 записи побочных заказов (0x4D0). Выполненные сохраняют своё значение, пустые получают 1."),
                      col_w);
    std::snprintf(buf, sizeof buf, "%d / %d", sum.accord_cleared, kAccordCount);
    theme::progress((float)sum.accord_cleared / kAccordCount, buf);
    {
        /* a dot grid: one dot per request */
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float cell = S(12);
        const int per_row = std::max(1, (int)(ImGui::GetContentRegionAvail().x / cell));
        for (int i = 0; i < kAccordCount; i++) {
            const ImVec2 c(p.x + (i % per_row) * cell + cell * 0.5f, p.y + (i / per_row) * cell + cell * 0.5f);
            const uint32_t v = save_.accord(i);
            dl->AddCircleFilled(c, S(3.6f), v ? (v == 1 ? theme::kCrimsonHi : theme::kGold) : IM_COL32(255, 255, 255, 30), 10);
        }
        ImGui::Dummy(ImVec2(per_row * cell, ((kAccordCount + per_row - 1) / per_row) * cell));
    }
    const bool accord_done = sum.accord_cleared >= kAccordCount;
    if (theme::button(accord_done ? L("All requests done", "Все заказы выполнены")
                                  : L("Unlock all Accord's requests", "Открыть все заказы Аккорд"),
                      accord_done ? ButtonKind::Ghost : ButtonKind::Primary, ImVec2(-FLT_MIN, 0), !accord_done)) {
        const int n = save_.unlock_all_accord();
        note_max_action();
        std::snprintf(buf, sizeof buf, "%s %d", L("Requests unlocked:", "Открыто заказов:"), n);
        notify(buf, theme::kOk);
    }
    theme::end_card();
    ImGui::EndGroup();

    /* Weapons */
    theme::begin_card("weapons", L("Weapons", "Оружие"),
                      L("Each kind has a 64-slot table of { id, level, flags }. Unlocking adds only the missing base-game "
                        "weapons (new ones at Lv1); owned weapons keep their level, DLC weapons are left alone.",
                        "У каждого вида оружия своя таблица на 64 слота { id, уровень, флаги }. Анлок добавляет только "
                        "недостающее оружие основной игры (новое \xE2\x80\x93 с Ур. 1); у уже полученного уровень "
                        "сохраняется, DLC-оружие не трогается."),
                      avail);
    const char* kinds_en[4] = { "Swords", "Spears", "Combat bracers", "Chakrams" };
    const char* kinds_ru[4] = { "Мечи", "Копья", "Боевые наручи", "Чакрамы" };
    if (ImGui::BeginTable("##weapons", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("kind", ImGuiTableColumnFlags_WidthFixed, S(150));
        ImGui::TableSetupColumn("bar", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("extra", ImGuiTableColumnFlags_WidthFixed, S(80));
        ImGui::TableSetupColumn("eq", ImGuiTableColumnFlags_WidthFixed, S(110));
        ImGui::TableSetupColumn("btn", ImGuiTableColumnFlags_WidthFixed, S(150));
        for (int t = 0; t < kWeaponTypeCount; t++) {
            const auto type = (WeaponType)t;
            ImGui::PushID(t);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::PushFont(theme::fonts.semibold, 0.0f);
            ImGui::TextUnformatted(L(kinds_en[t], kinds_ru[t]));
            ImGui::PopFont();
            ImGui::TableNextColumn();
            const int base = weapon_base_count(type);
            std::snprintf(buf, sizeof buf, "%d / %d", sum.weapons_base_owned[t], base);
            theme::progress((float)sum.weapons_base_owned[t] / base, buf);
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            const int extra = sum.weapons_owned[t] - sum.weapons_base_owned[t];
            if (extra > 0) {
                ImGui::PushStyleColor(ImGuiCol_Text, v4(theme::kGold));
                ImGui::Text("+%d DLC", extra);
                ImGui::PopStyleColor();
            } else {
                ImGui::TextDisabled("-");
            }
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s #%u", L("equip?", "экип.?"), save_.equipped_weapon_guess(type));
            ImGui::SetItemTooltip("%s", L("Inferred, read-only: the u32 at 0x58 + 4\xC3\x97kind looks like the "
                                          "equipped weapon id of each kind.",
                                          "Предположительно, только чтение: u32 по адресу 0x58 + 4\xC3\x97вид похож на "
                                          "id экипированного оружия этого вида."));
            ImGui::TableNextColumn();
            const bool done = sum.weapons_base_owned[t] >= base;
            if (theme::button(done ? L("Complete", "Всё есть") : L("Unlock all", "Открыть все"),
                              done ? ButtonKind::Ghost : ButtonKind::Secondary, ImVec2(-FLT_MIN, 0), !done)) {
                const int n = save_.unlock_all_weapons(type);
        note_max_action();
                std::snprintf(buf, sizeof buf, "%s: +%d", L(kinds_en[t], kinds_ru[t]), n);
                notify(buf, theme::kOk);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    int base_missing = 0;
    for (int t = 0; t < kWeaponTypeCount; t++)
        base_missing += weapon_base_count((WeaponType)t) - sum.weapons_base_owned[t];
    if (theme::button(base_missing ? L("Unlock all weapons", "Открыть всё оружие")
                                   : L("Every base-game weapon is owned", "Всё оружие основной игры уже есть"),
                      base_missing ? ButtonKind::Primary : ButtonKind::Ghost, ImVec2(-FLT_MIN, 0), base_missing > 0)) {
        int n = 0;
        for (int t = 0; t < kWeaponTypeCount; t++) n += save_.unlock_all_weapons((WeaponType)t);
        note_max_action();
        std::snprintf(buf, sizeof buf, "%s %d", L("Weapons added:", "Добавлено оружия:"), n);
        notify(buf, theme::kOk);
    }

    /* the tables themselves */
    if (ImGui::TreeNodeEx(L("Weapon tables in the save", "Таблицы оружия в сейве"), ImGuiTreeNodeFlags_SpanAvailWidth)) {
        for (int t = 0; t < kWeaponTypeCount; t++) {
            const auto type = (WeaponType)t;
            ImGui::PushStyleColor(ImGuiCol_Text, v4(theme::kDim));
            ImGui::TextUnformatted(L(kinds_en[t], kinds_ru[t]));
            ImGui::PopStyleColor();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float chip_w = S(70), chip_h = S(26), gap = S(6);
            const float row_w = ImGui::GetContentRegionAvail().x;
            const int per_row = std::max(1, (int)((row_w + gap) / (chip_w + gap)));
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const auto list = save_.owned_weapons(type);
            for (std::size_t i = 0; i < list.size(); i++) {
                const ImVec2 a(p.x + (i % per_row) * (chip_w + gap), p.y + (i / per_row) * (chip_h + gap));
                const ImVec2 b(a.x + chip_w, a.y + chip_h);
                const bool dlc = list[i].id >= (uint32_t)weapon_base_count(type);
                const bool max_lv = list[i].level >= 3;
                dl->AddRectFilled(a, b, max_lv ? alpha(theme::kGold, 0.12f) : IM_COL32(255, 255, 255, 10), S(6));
                dl->AddRect(a, b, dlc ? alpha(theme::kGold, 0.6f) : theme::kLine, S(6));
                char t1[16], t2[16];
                std::snprintf(t1, sizeof t1, "#%u", list[i].id);
                std::snprintf(t2, sizeof t2, "Lv%u", list[i].level + 1);
                dl->AddText(theme::fonts.semibold, S(13), ImVec2(a.x + S(8), a.y + S(5)), theme::kText, t1);
                const ImVec2 t2s = theme::fonts.regular->CalcTextSizeA(S(12), FLT_MAX, 0, t2);
                dl->AddText(theme::fonts.regular, S(12), ImVec2(b.x - t2s.x - S(8), a.y + S(6)),
                            max_lv ? theme::kGold : theme::kDim, t2);
            }
            const int rows = list.empty() ? 1 : (int)((list.size() + per_row - 1) / per_row);
            ImGui::Dummy(ImVec2(row_w, rows * (chip_h + gap)));
        }
        dim_text(L("Level is stored 0-based (0..3 = Lv1..Lv4). Gold outline: an id beyond the base game (DLC).",
                   "Уровень хранится с нуля (0..3 = Ур.1..Ур.4). Золотая рамка: id вне основной игры (DLC)."),
                 0.85f);
        ImGui::TreePop();
    }
    theme::end_card();
}

void SaveEditor::draw_info()
{
    const float avail = ImGui::GetContentRegionAvail().x;
    char buf[160];
    theme::begin_card("file", L("File", "Файл"), nullptr, avail);
    auto row = [&](const char* k, const std::string& v, ImU32 col = theme::kText) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushStyleColor(ImGuiCol_Text, v4(theme::kDim));
        ImGui::TextUnformatted(k);
        ImGui::PopStyleColor();
        ImGui::TableNextColumn();
        ImGui::PushStyleColor(ImGuiCol_Text, v4(col));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(v.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    };
    if (ImGui::BeginTable("##info", 2, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("k", ImGuiTableColumnFlags_WidthFixed, S(200));
        ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthStretch);
        row(L("Path", "Путь"), utf8(save_.path()));
        std::snprintf(buf, sizeof buf, "%zu %s (0x%zX)", save_.bytes().size(), L("bytes", "байт"), save_.bytes().size());
        row(L("Size", "Размер"), buf, save_.bytes().size() == kPayloadSize ? theme::kOk : theme::kErr);
        std::snprintf(buf, sizeof buf, "0x%08X \xE2\x80\x93 %s", save_.u32(off::Header),
                      save_.u32(off::Header) == kHeaderMagic ? L("Drakengard 3 PAYLOAD", "PAYLOAD Drakengard 3")
                                                             : L("unexpected", "неожиданный"));
        row(L("Header", "Заголовок"), buf, theme::kOk);
        std::snprintf(buf, sizeof buf, "%s (%.2f %s)", L("No, plain big-endian data", "Нет, открытые данные big-endian"),
                      entropy_bits(save_.bytes()), L("bits/byte entropy", "бит/байт энтропии"));
        row(L("Encrypted", "Шифрование"), buf, theme::kOk);

        /* PARAM.PFD next to it: dod3-recomp writes an 8-byte stub */
        std::string pfd_text = L("not found next to the file", "не найден рядом с файлом");
        ImU32 pfd_col = theme::kDim;
        std::error_code ec;
        const fs::path pfd = save_.path().parent_path() / "PARAM.PFD";
        if (!save_.path().empty() && fs::exists(pfd, ec)) {
            const auto n = fs::file_size(pfd, ec);
            if (!ec && n <= 16) {
                pfd_text = L("stub (dod3-recomp/RPCS3 style), no signature to update",
                             "заглушка (как в dod3-recomp/RPCS3), подпись обновлять не нужно");
                pfd_col = theme::kOk;
            } else {
                pfd_text = L("full PS3 PARAM.PFD: re-sign the save with Apollo before using it on a PS3",
                             "полноценный PARAM.PFD от PS3: перед переносом на PS3 переподпишите сейв в Apollo");
                pfd_col = theme::kGold;
            }
        }
        row("PARAM.PFD", pfd_text, pfd_col);
        row(L("Backup", "Резервная копия"),
            last_backup_.empty() ? std::string(auto_backup_ ? L("made on the next save (PAYLOAD.bak)",
                                                                  "будет создана при следующем сохранении (PAYLOAD.bak)")
                                                            : L("off", "выключена"))
                                 : utf8(last_backup_),
            last_backup_.empty() ? theme::kDim : theme::kOk);
        std::snprintf(buf, sizeof buf, "%zu", save_.changed_words().size());
        row(L("Changed values", "Изменённых значений"), buf, save_.dirty() ? theme::kGold : theme::kDim);
        ImGui::EndTable();
    }
    if (save_.dirty() && ImGui::TreeNode(L("Changed offsets", "Изменённые смещения"))) {
        for (uint32_t o : save_.changed_words())
            ImGui::Text("0x%04X   %u  \xE2\x86\x92  %u", o, save_.original_u32(o), save_.u32(o));
        ImGui::TreePop();
    }
    theme::end_card();

    theme::begin_card("map", L("Supported fields", "Поддерживаемые поля"),
                      L("Big-endian u32 values in the decrypted PAYLOAD, after the public Apollo Save Tool patches "
                        "and checked against a real dod3-recomp save.",
                        "Значения u32 big-endian в расшифрованном PAYLOAD; по публичным патчам Apollo Save Tool, "
                        "проверено на настоящем сейве dod3-recomp."),
                      avail);
    if (ImGui::BeginTable("##map", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("o", ImGuiTableColumnFlags_WidthFixed, S(130));
        ImGui::TableSetupColumn("f", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("s", ImGuiTableColumnFlags_WidthFixed, S(170));
        struct R {
            const char *o, *en, *ru;
            bool editable;
        };
        const R rows[] = {
            { "0x0000", "Header 0x00000006", "Заголовок 0x00000006", false },
            { "0x004C", "Carried gold", "Золото с собой", true },
            { "0x0050", "Zero's level (inferred)", "Уровень Зеро (предположительно)", false },
            { "0x0054", "Zero's experience", "Опыт Зеро", true },
            { "0x0058", "Equipped weapon per kind (inferred)", "Экипированное оружие по видам (предп.)", false },
            { "0x02AC", "Upgrade materials \xC3\x97 5", "Материалы \xC3\x97 5", true },
            { "0x02C4", "Mission progress value", "Счётчик прогресса миссий", true },
            { "0x02CC", "Missions \xC3\x97 48", "Миссии \xC3\x97 48", true },
            { "0x04D0", "Accord's requests \xC3\x97 72", "Заказы Аккорд \xC3\x97 72", true },
            { "0x08C8", "Swords, 64 slots \xC3\x97 12 bytes", "Мечи, 64 слота \xC3\x97 12 байт", true },
            { "0x0BC8", "Spears", "Копья", true },
            { "0x0EC8", "Combat bracers", "Боевые наручи", true },
            { "0x11C8", "Chakrams", "Чакрамы", true },
            { "0x2294", "Total gold earned", "Всего заработано золота", true },
        };
        for (const R& r : rows) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::PushFont(theme::fonts.semibold, 0.0f);
            ImGui::TextUnformatted(r.o);
            ImGui::PopFont();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(L(r.en, r.ru));
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text, v4(r.editable ? theme::kOk : theme::kGold));
            ImGui::TextUnformatted(r.editable ? L("editable", "редактируется") : L("read-only", "только чтение"));
            ImGui::PopStyleColor();
        }
        ImGui::EndTable();
    }
    theme::end_card();

    theme::begin_card("about", L("About", "О программе"), nullptr, avail);
    ImGui::PushFont(theme::fonts.semibold, 0.0f);
    ImGui::Text("dod3-save-editor %s", DOD3SE_VERSION);
    ImGui::PopFont();
    dim_text(L("Made by FaaSNER (ASODEX Project) with \xD0\x9C\xD0\xB8\xD0\xBD\xD0\xB0\xD1\x80\xD0\xB0 (Grok)",
               "\xD0\x90\xD0\xB2\xD1\x82\xD0\xBE\xD1\x80\xD1\x8B: FaaSNER (ASODEX Project) \xD0\xB8 "
               "\xD0\x9C\xD0\xB8\xD0\xBD\xD0\xB0\xD1\x80\xD0\xB0 (Grok)"),
             0.9f);
    ImGui::Dummy(ImVec2(0, S(4)));
    link_chip("gh", 0, "dod3-save-editor", "https://github.com/ASODEX-Project/dod3-save-editor");
    ImGui::SameLine(0, S(8));
    link_chip("recomp", 0, "dod3-recomp", "https://github.com/soyjxck/dod3-recomp");
    ImGui::SameLine(0, S(8));
    link_chip("rpcs3", 1, "RPCS3", "https://rpcs3.net");
    ImGui::Dummy(ImVec2(0, S(4)));
    dim_text(L("Unofficial fan tool; not affiliated with or endorsed by Square Enix or the dod3-recomp / RPCS3 teams. "
               "Links are provided for convenience. MIT License. The program contains no game assets. Zero and Bloom "
               "are FaaSNER's art (the Bloom sprites were made with AI for this project); the rest of the interface, "
               "including the background and the text easter eggs, is drawn in code. Keep a copy of your saves.",
               "Неофициальная фанатская утилита; не связана со Square Enix и командами dod3-recomp / RPCS3 и не одобрена ими. "
               "Ссылки даны для удобства. Лицензия MIT. В программе нет ассетов игры. Zero и Bloom - арт FaaSNER "
               "(спрайты Bloom сделаны с помощью ИИ специально для проекта); остальной интерфейс, включая фон и "
               "текстовые пасхалки, нарисован кодом. Храните копии своих сейвов."),
             0.9f);
    dim_text(L("Third-party licenses: THIRD_PARTY_LICENSES.txt next to the program.",
               "Лицензии сторонних компонентов: THIRD_PARTY_LICENSES.txt рядом с программой."),
             0.9f);
    theme::end_card();
}

void SaveEditor::draw_footer()
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = S(28);
    const float y = ImGui::GetWindowPos().y + ImGui::GetWindowSize().y - h;
    const float x = ImGui::GetWindowPos().x;
    const float w = ImGui::GetWindowSize().x;
    const float age = (float)(ImGui::GetTime() - toast_time_);
    if (!toast_.empty() && age < 6.0f) {
        const float a = age < 5.0f ? 1.0f : 6.0f - age;
        const float left_pad = mascots_.left_extent();
        dl->AddCircleFilled(ImVec2(x + left_pad + S(5), y + h * 0.5f), S(4), alpha(toast_colour_, a), 12);
        const std::string t = toast_.size() > 220 ? toast_.substr(0, 217) + "..." : toast_;
        dl->AddText(theme::fonts.semibold, S(14), ImVec2(x + left_pad + S(16), y + (h - S(14)) * 0.5f - S(1)), alpha(theme::kText, a),
                    t.c_str());
    } else {
        const float left_pad = mascots_.left_extent();
        dl->AddText(theme::fonts.regular, S(13), ImVec2(x + left_pad, y + (h - S(13)) * 0.5f), theme::kFaint,
                    L("Tip: keep the game closed while editing, then load the save in dod3-recomp.",
                      "Совет: редактируйте сейв при закрытой игре, затем загрузите его в dod3-recomp."));
    }
    /* the ends leave room for the corner companions */
    const float right_pad = mascots_.right_extent(ImGui::GetTime());
    const float right_edge = x + w - right_pad;
    const char* right = "MIT \xC2\xB7 " DOD3SE_VERSION;
    const ImVec2 rs = theme::fonts.regular->CalcTextSizeA(S(13), FLT_MAX, 0, right);
    dl->AddText(theme::fonts.regular, S(13), ImVec2(right_edge - rs.x, y + (h - S(13)) * 0.5f), theme::kFaint, right);
    /* GitHub mark */
    const float isz = S(18);
    const ImVec2 ip(right_edge - rs.x - S(10) - isz, y + (h - isz) * 0.5f);
    const ImVec2 back = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(ip);
    const bool gh = ImGui::InvisibleButton("##footer-gh", ImVec2(isz, isz));
    const bool gh_hov = ImGui::IsItemHovered();
    ImGui::SetCursorScreenPos(back);
    ImGui::Dummy(ImVec2(0, 0));
    if (gh_hov) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SetTooltip("github.com/ASODEX-Project/dod3-save-editor");
    }
    theme::icon_github(dl, ImVec2(ip.x + isz * 0.5f, ip.y + isz * 0.5f), isz * 0.5f, gh_hov ? theme::kText : theme::kFaint);
    if (gh && host_.open_url) host_.open_url("https://github.com/ASODEX-Project/dod3-save-editor");
}

/* After a run that Zero cut short: a fake application-error window offering the rescued edits back. */
void SaveEditor::draw_recovery_modal()
{
    const char* id = "##recovery";
    if (recovery_pending_ && recovery_open_) {
        ImGui::OpenPopup(id);
        recovery_open_ = false;
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(S(520), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(22), S(20)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(4));
    if (ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos();
        const float ww = ImGui::GetWindowSize().x;
        /* a title strip like an old error box, in red */
        const float bar = S(30);
        dl->AddRectFilled(wp, ImVec2(wp.x + ww, wp.y + bar), IM_COL32(150, 28, 38, 255), S(4), ImDrawFlags_RoundCornersTop);
        dl->AddText(theme::fonts.semibold, S(14), ImVec2(wp.x + S(12), wp.y + (bar - S(14)) * 0.5f), IM_COL32(255, 240, 240, 255),
                    L("dod3-save-editor.exe: Application Error", "dod3-save-editor.exe: ошибка приложения"));
        const ImVec2 xb(wp.x + ww - S(22), wp.y + bar * 0.5f);
        dl->AddLine(ImVec2(xb.x - S(5), xb.y - S(5)), ImVec2(xb.x + S(5), xb.y + S(5)), IM_COL32(255, 230, 230, 255), S(1.6f));
        dl->AddLine(ImVec2(xb.x - S(5), xb.y + S(5)), ImVec2(xb.x + S(5), xb.y - S(5)), IM_COL32(255, 230, 230, 255), S(1.6f));
        ImGui::Dummy(ImVec2(0, bar - S(20) + S(8)));
        /* the icon: a red circle with a cross, then the message */
        const ImVec2 ic(wp.x + S(22) + S(18), ImGui::GetCursorScreenPos().y + S(22));
        dl->AddCircleFilled(ic, S(18), IM_COL32(204, 38, 46, 255), 28);
        dl->AddCircle(ic, S(18), IM_COL32(255, 255, 255, 60), 28, S(1.5f));
        dl->AddLine(ImVec2(ic.x - S(7), ic.y - S(7)), ImVec2(ic.x + S(7), ic.y + S(7)), IM_COL32(255, 255, 255, 255), S(3.2f));
        dl->AddLine(ImVec2(ic.x - S(7), ic.y + S(7)), ImVec2(ic.x + S(7), ic.y - S(7)), IM_COL32(255, 255, 255, 255), S(3.2f));
        ImGui::Indent(S(54));
        ImGui::PushFont(theme::fonts.display, theme::kFontSize * 1.2f);
        ImGui::TextUnformatted(L("Zero has cut the program...", "Zero разрезала программу..."));
        ImGui::PopFont();
        dim_text(L("It was split by a sword and closed unexpectedly. Your unsaved edits were rescued just before.",
                   "Её рассекли мечом, и она неожиданно закрылась. Но несохранённые правки были спасены заранее."));
        ImGui::Dummy(ImVec2(0, S(4)));
        std::string what = std::string(L("Rescued: ", "Спасено: ")) + std::to_string(recovery_.edits.size()) +
                           (lang_ == Lang::En ? (recovery_.edits.size() == 1 ? " edit in " : " edits in ") : " правок в ") +
                           utf8(recovery_.original_path.filename());
        dim_text(what.c_str(), 0.85f);
        if (!recovery_original_ok_) {
            ImGui::PushStyleColor(ImGuiCol_Text, v4(theme::kErr));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(L("The original file is gone, so the edits cannot be put back.", "Исходного файла больше нет, правки некуда вернуть."));
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }
        ImGui::PushStyleColor(ImGuiCol_Text, v4(theme::kFaint));
        ImGui::PushFont(nullptr, theme::kFontSize * 0.8f);
        ImGui::TextUnformatted(L("Exception 0x5A45524F (ZERO_SLASH) at the close button", "Исключение 0x5A45524F (ZERO_SLASH) у кнопки закрытия"));
        ImGui::PopFont();
        ImGui::PopStyleColor();
        ImGui::Unindent(S(54));
        ImGui::Dummy(ImVec2(0, S(8)));
        const float bw = (ImGui::GetContentRegionAvail().x - S(12)) / 2.0f;
        if (theme::button(L("Restore unsaved edits", "Восстановить правки"), ButtonKind::Primary, ImVec2(bw, 0), recovery_original_ok_)) {
            restore_recovery();
            if (!recovery_pending_) ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (theme::button(L("Discard", "Отбросить"), ButtonKind::Danger, ImVec2(bw, 0))) {
            discard_recovery();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

void SaveEditor::draw_confirm_modal()
{
    const char* id = "##confirm";
    if (open_confirm_) {
        ImGui::OpenPopup(id);
        open_confirm_ = false;
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(S(460), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(22), S(20)));
    if (ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        ImGui::PushFont(theme::fonts.display, theme::kFontSize * 1.3f);
        ImGui::TextUnformatted(L("Unsaved changes", "Несохранённые правки"));
        ImGui::PopFont();
        dim_text(pending_ == Pending::Quit
                     ? L("Save the changes to this PAYLOAD before closing?", "Сохранить правки в PAYLOAD перед выходом?")
                     : L("Save the changes to this PAYLOAD before opening another file?",
                         "Сохранить правки в PAYLOAD перед открытием другого файла?"));
        ImGui::Dummy(ImVec2(0, S(6)));
        const float bw = (ImGui::GetContentRegionAvail().x - S(20)) / 3.0f;
        auto finish = [&]() {
            if (pending_ == Pending::Quit) quit_ = true;
            else if (pending_ == Pending::Open) do_open(pending_path_);
            pending_ = Pending::None;
            ImGui::CloseCurrentPopup();
        };
        if (theme::button(L("Save", "Сохранить"), ButtonKind::Primary, ImVec2(bw, 0))) {
            if (do_save(save_.path())) finish();
            else {
                pending_ = Pending::None;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (theme::button(L("Discard", "Не сохранять"), ButtonKind::Danger, ImVec2(bw, 0))) {
            save_.revert();
            finish();
        }
        ImGui::SameLine();
        if (theme::button(L("Cancel", "Отмена"), ButtonKind::Secondary, ImVec2(bw, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            pending_ = Pending::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

}   // namespace dod3ui
