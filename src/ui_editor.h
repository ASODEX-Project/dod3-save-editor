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
#include "save_format.h"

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
    std::string window_title() const;   /* UTF-8 */

    Lang lang() const { return lang_; }
    void set_lang(Lang l) { lang_ = l; }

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
