/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * recovery.cpp -- see recovery.h.
 */
#include "recovery.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace dod3save {

namespace {

constexpr const char* kMagic = "DOD3SE-RECOVERY 1";

uint32_t fnv1a(const std::string& s)
{
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

}   // namespace

fs::path recovery_file(const fs::path& dir) { return dir / "recovery.d3se"; }

bool recovery_write(const fs::path& dir, const SaveFile& save)
{
    if (!save.loaded()) return true;
    const std::vector<uint32_t> words = save.changed_words();
    if (words.empty()) return true;   /* nothing unsaved: nothing to keep */

    std::ostringstream body;
    body << kMagic << "\n";
    body << "path " << save.path().u8string() << "\n";
    body << "edits " << words.size() << "\n";
    char line[64];
    for (uint32_t off : words) {
        std::snprintf(line, sizeof line, "%08X %08X %08X\n", (unsigned)off, (unsigned)save.original_u32(off), (unsigned)save.u32(off));
        body << line;
    }
    const std::string text = body.str();
    char tail[32];
    std::snprintf(tail, sizeof tail, "crc %08X\n", (unsigned)fnv1a(text));

    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) return false;
    const fs::path target = recovery_file(dir);
    const fs::path tmp = target.string() + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << text << tail;
        f.flush();
        if (!f) {
            f.close();
            fs::remove(tmp, ec);
            return false;
        }
    }
    fs::rename(tmp, target, ec);   /* replaces an older recovery file */
    if (ec) {
        fs::remove(target, ec);
        ec.clear();
        fs::rename(tmp, target, ec);
    }
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

bool recovery_read(const fs::path& dir, Recovery& out)
{
    std::ifstream f(recovery_file(dir), std::ios::binary);
    if (!f) return false;
    const std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const std::size_t crc_at = all.rfind("crc ");
    if (crc_at == std::string::npos || crc_at == 0 || all[crc_at - 1] != '\n') return false;
    unsigned crc = 0;
    if (std::sscanf(all.c_str() + crc_at, "crc %x", &crc) != 1) return false;
    if (fnv1a(all.substr(0, crc_at)) != crc) return false;

    std::istringstream in(all.substr(0, crc_at));
    std::string line;
    if (!std::getline(in, line) || line != kMagic) return false;
    Recovery r;
    if (!std::getline(in, line) || line.compare(0, 5, "path ") != 0 || line.size() <= 5) return false;
    const std::string p = line.substr(5);
    r.original_path = fs::u8path(p);
    if (!std::getline(in, line) || line.compare(0, 6, "edits ") != 0) return false;
    const unsigned long n = std::strtoul(line.c_str() + 6, nullptr, 10);
    if (n == 0 || n > kPayloadSize / 4) return false;
    for (unsigned long i = 0; i < n; i++) {
        if (!std::getline(in, line)) return false;
        unsigned a = 0, b = 0, c = 0;
        if (std::sscanf(line.c_str(), "%x %x %x", &a, &b, &c) != 3) return false;
        if (a % 4 != 0 || a + 4 > kPayloadSize) return false;
        r.edits.push_back({ a, b, c });
    }
    out = std::move(r);
    return true;
}

void recovery_remove(const fs::path& dir)
{
    std::error_code ec;
    fs::remove(recovery_file(dir), ec);
}

RecoveryResult recovery_apply(const Recovery& rec, SaveFile& save)
{
    RecoveryResult res;
    res.error = save.load(rec.original_path);
    if (res.error != Error::None) return res;
    for (const RecoveryEdit& e : rec.edits) {
        if (save.u32(e.offset) == e.original) {
            save.set_u32(e.offset, e.value);
            res.applied++;
        } else res.skipped++;
    }
    return res;
}

}   // namespace dod3save
