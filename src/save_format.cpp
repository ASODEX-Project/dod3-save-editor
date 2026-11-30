/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * save_format.cpp -- see save_format.h.
 */
#include "save_format.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace dod3save {

int weapon_base_count(WeaponType t)
{
    switch (t) {
    case WeaponType::Sword: return 18;
    case WeaponType::Spear: return 12;
    case WeaponType::Bracers: return 11;
    case WeaponType::Chakram: return 10;
    default: return 0;
    }
}

uint32_t weapon_table_offset(WeaponType t)
{
    switch (t) {
    case WeaponType::Sword: return off::Swords;
    case WeaponType::Spear: return off::Spears;
    case WeaponType::Bracers: return off::Bracers;
    case WeaponType::Chakram: return off::Chakrams;
    default: return 0;
    }
}

const char* error_text(Error e)
{
    switch (e) {
    case Error::None: return "OK";
    case Error::OpenFailed: return "The file could not be opened.";
    case Error::ReadFailed: return "The file could not be read.";
    case Error::WriteFailed: return "The file could not be written.";
    case Error::BackupFailed: return "The .bak backup could not be created; nothing was written.";
    case Error::WrongSize: return "Not a Drakengard 3 PAYLOAD: it must be exactly 49152 bytes.";
    case Error::Encrypted:
        return "This PAYLOAD is encrypted (a save copied from a real PS3). Decrypt it first "
               "(Apollo Save Tool, Bruteforce Save Data or RPCS3), then open it again.";
    case Error::BadHeader: return "Not a Drakengard 3 PAYLOAD: the header is not 0x00000006.";
    case Error::NotLoaded: return "No save is loaded.";
    }
    return "Unknown error.";
}

double entropy_bits(const std::vector<uint8_t>& data)
{
    if (data.empty()) return 0.0;
    std::array<std::size_t, 256> hist{};
    for (uint8_t b : data) hist[b]++;
    double h = 0.0;
    for (std::size_t n : hist) {
        if (!n) continue;
        const double p = (double)n / (double)data.size();
        h -= p * std::log2(p);
    }
    return h;
}

Error validate(const std::vector<uint8_t>& data)
{
    /* Encrypted data is close to random whatever its size. */
    const bool random_looking = entropy_bits(data) > 7.0;
    if (data.size() != kPayloadSize) return random_looking && data.size() % 16 == 0 ? Error::Encrypted : Error::WrongSize;
    if (read_u32be(data.data()) == kHeaderMagic) return Error::None;
    return random_looking ? Error::Encrypted : Error::BadHeader;
}

static Error read_file(const fs::path& path, std::vector<uint8_t>* out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return Error::OpenFailed;
    f.seekg(0, std::ios::end);
    const std::streamoff n = f.tellg();
    if (n < 0) return Error::ReadFailed;
    /* refuse anything absurdly large before allocating it */
    if (n > (std::streamoff)(16 * kPayloadSize)) return Error::WrongSize;
    f.seekg(0, std::ios::beg);
    out->resize((std::size_t)n);
    if (n && !f.read((char*)out->data(), n)) return Error::ReadFailed;
    return Error::None;
}

Error SaveFile::load(const fs::path& path)
{
    std::vector<uint8_t> data;
    if (Error e = read_file(path, &data); e != Error::None) return e;
    if (Error e = load_from_memory(std::move(data)); e != Error::None) return e;
    path_ = path;
    return Error::None;
}

Error SaveFile::load_from_memory(std::vector<uint8_t> data)
{
    if (Error e = validate(data); e != Error::None) return e;
    data_ = std::move(data);
    original_ = data_;
    path_.clear();
    loaded_ = true;
    return Error::None;
}

Error SaveFile::save(const fs::path& path, bool make_backup, fs::path* backup_out)
{
    if (!loaded_) return Error::NotLoaded;
    std::error_code ec;
    if (backup_out) backup_out->clear();
    if (make_backup && fs::exists(path, ec)) {
        fs::path bak = path;
        bak += ".bak";
        fs::copy_file(path, bak, fs::copy_options::overwrite_existing, ec);
        if (ec) return Error::BackupFailed;
        if (backup_out) *backup_out = bak;
    }
    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return Error::WriteFailed;
        f.write((const char*)data_.data(), (std::streamsize)data_.size());
        f.flush();
        if (!f) {
            f.close();
            fs::remove(tmp, ec);
            return Error::WriteFailed;
        }
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        /* some platforms will not rename over an existing file */
        std::error_code ec2;
        fs::remove(path, ec2);
        ec.clear();
        fs::rename(tmp, path, ec);
        if (ec) {
            fs::remove(tmp, ec2);
            return Error::WriteFailed;
        }
    }
    original_ = data_;
    path_ = path;
    return Error::None;
}

std::vector<uint32_t> SaveFile::changed_words() const
{
    std::vector<uint32_t> out;
    if (data_.size() != original_.size()) return out;
    for (uint32_t o = 0; o + 4 <= data_.size(); o += 4)
        if (std::memcmp(&data_[o], &original_[o], 4) != 0) out.push_back(o);
    return out;
}

uint32_t SaveFile::original_u32(uint32_t offset) const
{
    if (!loaded_ || (std::size_t)offset + 4 > original_.size()) return 0;
    return read_u32be(&original_[offset]);
}

uint32_t SaveFile::u32(uint32_t offset) const
{
    if (!loaded_ || (std::size_t)offset + 4 > data_.size()) return 0;
    return read_u32be(&data_[offset]);
}

void SaveFile::set_u32(uint32_t offset, uint32_t value)
{
    if (!loaded_ || (std::size_t)offset + 4 > data_.size()) return;
    write_u32be(&data_[offset], value);
}

void SaveFile::set_carry_gold(uint32_t v) { set_u32(off::CarryGold, std::min(v, kMaxGold)); }
void SaveFile::set_total_gold(uint32_t v) { set_u32(off::TotalGold, std::min(v, kMaxGold)); }
void SaveFile::set_zero_exp(uint32_t v) { set_u32(off::ZeroExp, std::min(v, kMaxExp)); }

uint32_t SaveFile::material(int i) const
{
    return i >= 0 && i < kMaterialCount ? u32(off::Materials + 4 * (uint32_t)i) : 0;
}

void SaveFile::set_material(int i, uint32_t v)
{
    if (i >= 0 && i < kMaterialCount) set_u32(off::Materials + 4 * (uint32_t)i, std::min(v, kMaxMaterial));
}

void SaveFile::set_all_materials(uint32_t v)
{
    for (int i = 0; i < kMaterialCount; i++) set_material(i, v);
}

uint32_t SaveFile::mission(int i) const
{
    return i >= 0 && i < kMissionCount ? u32(off::Missions + 4 * (uint32_t)i) : 0;
}

uint32_t SaveFile::accord(int i) const
{
    return i >= 0 && i < kAccordCount ? u32(off::Accord + 4 * (uint32_t)i) : 0;
}

WeaponEntry SaveFile::weapon(WeaponType t, int slot) const
{
    WeaponEntry e;
    if (slot < 0 || slot >= kWeaponSlots || t >= WeaponType::Count) return e;
    const uint32_t o = weapon_table_offset(t) + kWeaponStride * (uint32_t)slot;
    e.id = u32(o);
    e.level = u32(o + 4);
    e.flags = u32(o + 8);
    return e;
}

void SaveFile::set_weapon(WeaponType t, int slot, const WeaponEntry& e)
{
    if (slot < 0 || slot >= kWeaponSlots || t >= WeaponType::Count) return;
    const uint32_t o = weapon_table_offset(t) + kWeaponStride * (uint32_t)slot;
    set_u32(o, e.id);
    set_u32(o + 4, e.level);
    set_u32(o + 8, e.flags);
}

std::vector<WeaponEntry> SaveFile::owned_weapons(WeaponType t) const
{
    std::vector<WeaponEntry> out;
    for (int s = 0; s < kWeaponSlots; s++) {
        const WeaponEntry e = weapon(t, s);
        if (!e.empty()) out.push_back(e);
    }
    return out;
}

bool SaveFile::owns_weapon(WeaponType t, uint32_t id) const
{
    for (int s = 0; s < kWeaponSlots; s++)
        if (weapon(t, s).id == id) return true;
    return false;
}

Summary SaveFile::summary() const
{
    Summary s;
    for (int i = 0; i < kMissionCount; i++) s.missions_cleared += mission(i) != 0;
    for (int i = 0; i < kAccordCount; i++) s.accord_cleared += accord(i) != 0;
    for (int t = 0; t < kWeaponTypeCount; t++) {
        const auto type = (WeaponType)t;
        for (const WeaponEntry& e : owned_weapons(type)) {
            s.weapons_owned[t]++;
            if (e.id < (uint32_t)weapon_base_count(type)) s.weapons_base_owned[t]++;
        }
    }
    return s;
}

int SaveFile::unlock_all_missions()
{
    if (!loaded_) return 0;
    int added = 0;
    for (int i = 0; i < kMissionCount; i++)
        if (mission(i) == 0) {
            set_u32(off::Missions + 4 * (uint32_t)i, 1);
            added++;
        }
    if (mission_count_value() < kMissionCountValue) set_u32(off::MissionCount, kMissionCountValue);
    return added;
}

int SaveFile::unlock_all_accord()
{
    if (!loaded_) return 0;
    int added = 0;
    for (int i = 0; i < kAccordCount; i++)
        if (accord(i) == 0) {
            set_u32(off::Accord + 4 * (uint32_t)i, 1);
            added++;
        }
    return added;
}

int SaveFile::unlock_all_weapons(WeaponType t)
{
    if (!loaded_ || t >= WeaponType::Count) return 0;
    /* the table as it is: owned entries keep their level and flags */
    std::vector<WeaponEntry> owned = owned_weapons(t);
    const bool was_sorted = std::is_sorted(owned.begin(), owned.end(),
                                           [](const WeaponEntry& a, const WeaponEntry& b) { return a.id < b.id; });
    int added = 0;
    for (uint32_t id = 0; id < (uint32_t)weapon_base_count(t); id++) {
        if (owns_weapon(t, id)) continue;
        if ((int)owned.size() >= kWeaponSlots) break;
        owned.push_back({ id, 0, kNewWeaponFlags });
        added++;
    }
    if (!added) return 0;
    /* the game keeps the table in id order; keep it so if it already was */
    if (was_sorted)
        std::stable_sort(owned.begin(), owned.end(),
                         [](const WeaponEntry& a, const WeaponEntry& b) { return a.id < b.id; });
    /* rewrite only the used slots, then the empty tail, exactly as the game leaves it */
    int s = 0;
    for (; s < (int)owned.size(); s++) set_weapon(t, s, owned[s]);
    for (; s < kWeaponSlots; s++)
        if (!weapon(t, s).empty()) set_weapon(t, s, WeaponEntry{});
    return added;
}

}   // namespace dod3save
