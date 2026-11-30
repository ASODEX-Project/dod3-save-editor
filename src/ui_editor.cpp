/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * ui_editor.cpp -- see ui_editor.h.
 */
#include "ui_editor.h"
#include "ui_theme.h"
#include "version.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <system_error>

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

SaveEditor::SaveEditor(EditorHost host) : host_(std::move(host)) {}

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
        t += " \xE2\x80\x94 ";
        t += p.has_parent_path() ? utf8(p.parent_path().filename() / p.filename()) : utf8(p.filename());
        if (save_.dirty()) t += " \xE2\x80\xA2";
    }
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
    draw_header();
    draw_toolbar();
    if (save_.loaded()) {
        draw_tabs();
        const float footer_h = S(34);
        ImGui::BeginChild("##content", ImVec2(0, ImGui::GetContentRegionAvail().y - footer_h), ImGuiChildFlags_None,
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
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::EndGroup();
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
        if (ImGui::InvisibleButton("##lang", ImVec2(seg_w, seg_h))) lang_ = l;
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        const bool on = lang_ == l;
        if (on) dl->AddRectFilled(ImVec2(a.x + S(2), a.y + S(2)), ImVec2(b.x - S(2), b.y - S(2)), theme::kCrimson, seg_h * 0.5f);
        else if (hovered) dl->AddRectFilled(ImVec2(a.x + S(2), a.y + S(2)), ImVec2(b.x - S(2), b.y - S(2)), IM_COL32(255, 255, 255, 16), seg_h * 0.5f);
        const ImVec2 ts = theme::fonts.semibold->CalcTextSizeA(S(13), FLT_MAX, 0, segs[i]);
        dl->AddText(theme::fonts.semibold, S(13), ImVec2(a.x + (seg_w - ts.x) * 0.5f, a.y + (seg_h - ts.y) * 0.5f),
                    on ? theme::kText : theme::kDim, segs[i]);
    }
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
    ImGui::Checkbox(L("Back up to .bak", "Копия в .bak"), &auto_backup_);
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
    const ImVec2 avail(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - footer_h);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a(p.x + S(2), p.y + S(8)), b(p.x + avail.x - S(2), p.y + avail.y - S(8));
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
    const char* note = L("<ID>: BLUS31197 \xC2\xB7 NPUB31251 \xC2\xB7 NPEB01407 \xC2\xB7 BLJM61043  \xE2\x80\x94  "
                         "decrypted PAYLOAD files only",
                         "<ID>: BLUS31197 \xC2\xB7 NPUB31251 \xC2\xB7 NPEB01407 \xC2\xB7 BLJM61043  \xE2\x80\x94  "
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
    if (theme::button(L("Max##carry", "Макс##carry"), ButtonKind::Secondary)) save_.set_carry_gold(kMaxGold);

    theme::field_label(L("Total earned", "Всего заработано"), label_w);
    if (u32_field("##total", save_.total_gold(), kMaxGold, &nv, input_w)) save_.set_total_gold(nv);
    ImGui::SameLine();
    if (theme::button(L("Max##total", "Макс##total"), ButtonKind::Secondary)) save_.set_total_gold(kMaxGold);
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
    if (theme::button(L("Max##exp", "Макс##exp"), ButtonKind::Secondary)) save_.set_zero_exp(kMaxExp);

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
                save_.set_material(i, preset);
        }
        ImGui::SameLine(0, S(18));
        const float bar_w = ImGui::GetContentRegionAvail().x;
        if (bar_w > S(80)) theme::progress((float)save_.material(i) / (float)kMaxMaterial, nullptr, bar_w);
        else ImGui::NewLine();
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, S(4)));
    if (theme::button(L("Max all (999)", "Всё на максимум (999)"), ButtonKind::Primary)) save_.set_all_materials(kMaxMaterial);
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
                        "недостающее оружие основной игры (новое \xE2\x80\x94 с Ур. 1); у уже полученного уровень "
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
                ImGui::TextDisabled("\xE2\x80\x94");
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
        std::snprintf(buf, sizeof buf, "0x%08X \xE2\x80\x94 %s", save_.u32(off::Header),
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
    dim_text(L("MIT License. Fan-made and unofficial: not affiliated with Square Enix or the dod3-recomp project. "
               "The program contains no game assets; the flower is drawn in code. Keep a copy of your saves.",
               "Лицензия MIT. Неофициальная фанатская утилита, не связана со Square Enix и проектом dod3-recomp. "
               "В программе нет ассетов игры, цветок нарисован кодом. Храните копии своих сейвов."),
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
        dl->AddCircleFilled(ImVec2(x + S(5), y + h * 0.5f), S(4), alpha(toast_colour_, a), 12);
        const std::string t = toast_.size() > 220 ? toast_.substr(0, 217) + "..." : toast_;
        dl->AddText(theme::fonts.semibold, S(14), ImVec2(x + S(16), y + (h - S(14)) * 0.5f - S(1)), alpha(theme::kText, a),
                    t.c_str());
    } else {
        dl->AddText(theme::fonts.regular, S(13), ImVec2(x, y + (h - S(13)) * 0.5f), theme::kFaint,
                    L("Tip: keep the game closed while editing, then load the save in dod3-recomp.",
                      "Совет: редактируйте сейв при закрытой игре, затем загрузите его в dod3-recomp."));
    }
    const char* right = "MIT \xC2\xB7 " DOD3SE_VERSION;
    const ImVec2 rs = theme::fonts.regular->CalcTextSizeA(S(13), FLT_MAX, 0, right);
    dl->AddText(theme::fonts.regular, S(13), ImVec2(x + w - rs.x, y + (h - S(13)) * 0.5f), theme::kFaint, right);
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
