/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * settings.h -- the few preferences the editor remembers, as a tiny
 * key=value file. Pure C++17; where the file lives is the host's business
 * (main_win32.cpp: settings.ini next to the .exe if present, else %APPDATA%).
 */
#pragma once

#include <cstdint>
#include <filesystem>

namespace dod3ui {

struct Settings {
    bool language_set = false;        /* false: no language= in the file; auto-detect */
    bool lang_ru = false;
    bool accent_system = true;        /* follow the Windows accent colour */
    uint32_t accent_rgb = 0xB82538;   /* the picked accent, 0xRRGGBB */
    bool auto_backup = true;
    bool mascot_bloom = true;
    bool mascot_zero = true;

    /* Missing or unreadable files leave the defaults; unknown keys are ignored. */
    bool load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;
};

}   // namespace dod3ui
