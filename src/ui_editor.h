/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * ui_editor.h -- the save editor as a Dear ImGui panel.
 *
 * The panel knows nothing about the platform: file dialogs come in through
 * EditorHost. main_win32.cpp hosts it in its own window (draw_window); a
 * launcher such as dod3-recomp's can mount it as a page or tab (draw_panel).
 */
#pragma once

#include "imgui.h"
#include "celestial.h"
#include "mascot.h"
#include "recovery.h"
#include "save_format.h"
#include "settings.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace dod3ui {

enum class Lang { Ru, En };

struct EditorHost {
    /* A file to open, or an empty path when the user cancelled. */
    std::function<std::filesystem::path()> pick_open;
    /* Where to save, starting from the suggested path; empty when cancelled. */
    std::function<std::filesystem::path(const std::filesystem::path& suggested)> pick_save;
    /* Opens a web link in the user's browser (optional). */
    std::function<void(const char* url)> open_url;
    /* The system accent colour as 0xRRGGBB, or a negative value when there is none (optional). */
    std::function<long()> system_accent;
    /* Where the preferences live; empty: nothing is remembered. */
    std::filesystem::path settings_path;
    /* GetUserDefaultUILanguage as a Windows LANGID (optional; first run only). */
    std::function<uint16_t()> ui_language;
    /* The cursor is over the native close button (optional). */
    std::function<bool()> close_button_hovered;
    /* Where the unsaved edits go when Zero cuts the program (%APPDATA%\dod3-save-editor\recovery);
     * empty: nothing is rescued, and Zero's sword stays in its sheath. */
    std::filesystem::path recovery_dir;
};

class SaveEditor {
public:
    explicit SaveEditor(EditorHost host);

    /* A full-viewport window (standalone program). */
    void draw_window();
    /* The editor inside whatever window or child the caller has begun. */
    void draw_panel();

    /* Opens a file (the Open button, drag and drop, the command line). When
     * there are unsaved changes the user is asked first. */
    void open(const std::filesystem::path& path);

    /* The host's close button: asks first when there are unsaved changes. */
    void request_close();
    bool wants_quit() const { return quit_; }

    /* The host's drag-and-drop target: a file is being dragged over the window. */
    void set_drag_over(bool over) { drag_over_ = over; }
    float drop_glow() const { return drop_glow_; }   /* 0..1: how lit the drop zone is */

    bool dirty() const { return save_.dirty(); }
    /* the open save (tests, and hosts that inspect it) */
    dod3save::SaveFile& save_file() { return save_; }
    std::string window_title() const;   /* UTF-8 */

    Lang lang() const { return lang_; }
    void set_lang(Lang l) { lang_ = l; }

    /* The host saw the system accent change (WM_DWMCOLORIZATIONCOLORCHANGED etc.). */
    void on_system_accent_changed();
    /* Accent preference: follow the system, or a fixed 0xRRGGBB colour. */
    void set_accent_system();
    void set_accent_rgb(uint32_t rgb);

    /* For tests: the easter egg's visibility (0..1) and the companions. */
    float egg_alpha() const { return egg_alpha_; }
    const Mascots& mascots() const { return mascots_; }
    Mascots& mascots() { return mascots_; }
    void set_mascot_enabled(bool bloom, bool zero);
    void set_close_hovered(bool v) { close_hovered_ = v; }
    void trigger_why();

    /* A recovery file from a previous run (Zero's sword) is waiting for an answer. */
    bool recovery_pending() const { return recovery_pending_; }
    const dod3save::Recovery& recovery() const { return recovery_; }
    /* Puts the rescued edits back (the editor is then dirty; nothing is written until Save) and deletes the file. */
    void restore_recovery();
    void discard_recovery();
    bool why_active() const { return letters_.why_active(); }
    int why_reversals() const { return letters_.reversal_count(); }

private:
    enum class Tab { Resources, Progress, Info };
    enum class Pending { None, Open, Quit };

    EditorHost host_;
    dod3save::SaveFile save_;
    Lang lang_ = Lang::Ru;
    Tab tab_ = Tab::Resources;
    bool auto_backup_ = true;
    bool quit_ = false;
    bool drag_over_ = false;
    float drop_glow_ = 0.0f;   /* 0..1, eased towards hover / drag-over */

    Settings settings_;
    void save_settings();
    void apply_accent();

    /* the drop zone's easter egg */
    float egg_hover_ = 0.0f;   /* seconds the drop zone has been hovered */
    float egg_alpha_ = 0.0f;
    int egg_phrase_ = -1;

    /* the companions, and how fast the user went for the maximum */
    Mascots mascots_;
    bool close_hovered_ = false;
    int toggle_hovered_ = -1;   /* Companions checkbox under the cursor: 0 Bloom, 1 Zero */
    bool why_was_active_ = false;
    celestial::DriftField letters_;
    double loaded_at_ = -100.0;
    int quick_max_ = 0;
    void note_max_action();
    void draw_mascots();
    void draw_letters();
    void on_value_edited();

    float accent_hover_t_ = 0.0f;
    void draw_accent_button(ImVec2 pos, float size);
    void draw_accent_popup();
    void draw_egg(ImDrawList* dl, ImVec2 a, ImVec2 b, float bottom);
    bool link_chip(const char* id, int icon, const char* label, const char* url);

    dod3save::Recovery recovery_;
    bool recovery_pending_ = false, recovery_open_ = false, recovery_original_ok_ = true;
    bool write_recovery();
    void draw_recovery_modal();

    Pending pending_ = Pending::None;
    std::filesystem::path pending_path_;
    bool open_confirm_ = false;

    std::filesystem::path last_backup_;
    std::string last_error_;           /* the last load error, shown in the empty state */
    std::string toast_;
    ImU32 toast_colour_ = 0;
    double toast_time_ = -100.0;

    const char* L(const char* en, const char* ru) const { return lang_ == Lang::Ru ? ru : en; }
    std::string error_message(dod3save::Error e) const;
    void notify(const std::string& text, ImU32 colour);

    void do_open(const std::filesystem::path& path);
    bool do_save(const std::filesystem::path& path);
    void on_open_clicked();
    void on_save_as_clicked();

    void draw_header();
    void draw_toolbar();
    void draw_tabs();
    void draw_empty_state();
    void draw_resources();
    void draw_progress();
    void draw_info();
    void draw_footer();
    void draw_confirm_modal();

    bool u32_field(const char* id, uint32_t value, uint32_t max, uint32_t* out, float width);
};

}   // namespace dod3ui
