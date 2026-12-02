/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * settings.cpp -- see settings.h.
 */
#include "settings.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <system_error>

namespace dod3ui {

static std::string trim(const std::string& s)
{
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const auto b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool Settings::load(const std::filesystem::path& path)
{
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (k == "language") {
            language_set = true;
            lang_ru = v != "en";
        } else if (k == "backup") auto_backup = v != "0";
        else if (k == "mascot_bloom") mascot_bloom = v != "0";
        else if (k == "mascot_zero") mascot_zero = v != "0";
        else if (k == "accent") {
            if (v == "system") accent_system = true;
            else if (v.size() == 7 && v[0] == '#') {
                char* end = nullptr;
                const unsigned long rgb = std::strtoul(v.c_str() + 1, &end, 16);
                if (end && *end == 0) {
                    accent_system = false;
                    accent_rgb = (uint32_t)rgb & 0xFFFFFF;
                }
            }
        }
    }
    return true;
}

bool Settings::save(const std::filesystem::path& path) const
{
    std::error_code ec;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    char accent[16];
    std::snprintf(accent, sizeof accent, "#%06X", accent_rgb & 0xFFFFFF);
    f << "# dod3-save-editor settings\n"
      << "[editor]\n";
    if (language_set) f << "language=" << (lang_ru ? "ru" : "en") << "\n";
    f << "accent=" << (accent_system ? std::string("system") : std::string(accent)) << "\n"
      << "backup=" << (auto_backup ? 1 : 0) << "\n"
      << "mascot_bloom=" << (mascot_bloom ? 1 : 0) << "\n"
      << "mascot_zero=" << (mascot_zero ? 1 : 0) << "\n";
    return (bool)f;
}

}   // namespace dod3ui
