/*
 * dod3-save-editor -- Drakengard 3 save editor (dod3-recomp / RPCS3; BLUS31197, NPUB31251, NPEB01407, BLJM61043)
 * Copyright (c) 2026 dod3-save-editor contributors. MIT License, see LICENSE.
 *
 * save_format.h -- the decrypted PAYLOAD file of a Drakengard 3 save.
 *
 * Pure C++17: no Win32, no ImGui. Everything here can be dropped into another
 * program (dod3-recomp's launcher, a command-line tool, tests) unchanged.
 *
 * The PAYLOAD is 0xC000 (49152) bytes, every value a big-endian u32 (the PS3
 * is big-endian). Offsets come from the public Apollo Save Tool patch database
 * (bucanero/apollo-patches, NPJB00380.savepatch) and were checked against a
 * real dod3-recomp save. See README.md for the full map.
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace dod3save {

constexpr std::size_t kPayloadSize = 0xC000;     /* 49152 bytes */
constexpr uint32_t kHeaderMagic = 0x00000006;   /* u32be at 0x00 */

/* Byte offsets inside the decrypted PAYLOAD. */
namespace off {
constexpr uint32_t Header = 0x0000;
constexpr uint32_t CarryGold = 0x004C;
constexpr uint32_t ZeroLevel = 0x0050;          /* inferred, read-only in the UI */
constexpr uint32_t ZeroExp = 0x0054;
constexpr uint32_t EquippedWeapons = 0x0058;    /* 4 x u32, inferred, read-only */
constexpr uint32_t Materials = 0x02AC;          /* 5 x u32 */
constexpr uint32_t MissionCount = 0x02C4;
constexpr uint32_t Missions = 0x02CC;           /* 48 x u32 */
constexpr uint32_t Accord = 0x04D0;             /* 72 x u32 */
constexpr uint32_t Swords = 0x08C8;             /* 64 slots x 12 bytes */
constexpr uint32_t Spears = 0x0BC8;
constexpr uint32_t Bracers = 0x0EC8;
constexpr uint32_t Chakrams = 0x11C8;
constexpr uint32_t TotalGold = 0x2294;
}   // namespace off

constexpr int kMaterialCount = 5;
constexpr int kMissionCount = 48;
constexpr uint32_t kMissionCountValue = 47;     /* 0x2C4 after "All Mission Clear" */
constexpr int kAccordCount = 72;
constexpr int kWeaponSlots = 64;                /* each table is 0x300 bytes */
constexpr uint32_t kWeaponStride = 12;
constexpr uint32_t kEmptyWeaponId = 0xFFFFFFFFu;
constexpr uint32_t kNewWeaponFlags = 2;         /* what the game/Apollo writes for a freshly owned weapon */

constexpr uint32_t kMaxGold = 999999999;
constexpr uint32_t kMaxExp = 999999999;
constexpr uint32_t kMaxMaterial = 999;

enum class WeaponType { Sword = 0, Spear, Bracers, Chakram, Count };
constexpr int kWeaponTypeCount = (int)WeaponType::Count;

/* The base-game weapons of each kind: ids 0..N-1 (Apollo's "all weapons"
 * patches). Ids beyond these (DLC weapons) are kept, never invented. */
int weapon_base_count(WeaponType t);
uint32_t weapon_table_offset(WeaponType t);

/* One 12-byte weapon slot: { id, level (0-based: 0 = Lv1 .. 3 = Lv4), flags }. */
struct WeaponEntry {
    uint32_t id = kEmptyWeaponId;
    uint32_t level = 0;
    uint32_t flags = 0;
    bool empty() const { return id == kEmptyWeaponId; }
};

enum class Error {
    None,
    OpenFailed,     /* the file could not be opened */
    ReadFailed,
    WriteFailed,
    BackupFailed,
    WrongSize,      /* not 49152 bytes */
    Encrypted,      /* looks like a PS3-encrypted PAYLOAD */
    BadHeader,      /* the right size but not a Drakengard 3 PAYLOAD */
    NotLoaded,
};

/* An English, one-line explanation of an error (the UI translates by code). */
const char* error_text(Error e);

/* Read a big-endian u32 from any buffer. */
inline uint32_t read_u32be(const uint8_t* p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
inline void write_u32be(uint8_t* p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* Checks a buffer without keeping it: size, header, encryption. */
Error validate(const std::vector<uint8_t>& data);

/* Shannon entropy of a buffer, bits per byte (0..8). An AES-encrypted
 * payload is ~8; a plain one, mostly 0x00/0xFF padding, is far lower. */
double entropy_bits(const std::vector<uint8_t>& data);

struct Summary {
    int missions_cleared = 0;           /* of kMissionCount */
    int accord_cleared = 0;             /* of kAccordCount */
    int weapons_owned[kWeaponTypeCount] = {};
    int weapons_base_owned[kWeaponTypeCount] = {};   /* how many of ids 0..base-1 */
};

class SaveFile {
public:
    /* Loading replaces the contents only on success. */
    Error load(const std::filesystem::path& path);
    Error load_from_memory(std::vector<uint8_t> data);

    /* Writes the buffer. With make_backup and an existing file at path, the
     * old file is first copied to path + ".bak" (overwriting an older .bak);
     * the copy's path is stored in *backup_out. The write goes to a temporary
     * file that then replaces the target, so a failure never leaves half a save. */
    Error save(const std::filesystem::path& path, bool make_backup, std::filesystem::path* backup_out = nullptr);

    bool loaded() const { return loaded_; }
    bool dirty() const { return loaded_ && data_ != original_; }
    const std::filesystem::path& path() const { return path_; }
    const std::vector<uint8_t>& bytes() const { return data_; }
    void revert() { data_ = original_; }

    /* Offsets whose 4-byte word differs from the file as loaded/saved. */
    std::vector<uint32_t> changed_words() const;
    /* A word as it was when the file was loaded or last saved. */
    uint32_t original_u32(uint32_t offset) const;

    /* Raw access (bounds-checked: out-of-range reads return 0, writes are dropped). */
    uint32_t u32(uint32_t offset) const;
    void set_u32(uint32_t offset, uint32_t value);

    /* Resources */
    uint32_t carry_gold() const { return u32(off::CarryGold); }
    void set_carry_gold(uint32_t v);
    uint32_t total_gold() const { return u32(off::TotalGold); }
    void set_total_gold(uint32_t v);
    uint32_t zero_exp() const { return u32(off::ZeroExp); }
    void set_zero_exp(uint32_t v);
    uint32_t material(int i) const;
    void set_material(int i, uint32_t v);
    void set_all_materials(uint32_t v);

    /* Read-only, inferred fields (see README) */
    uint32_t zero_level_guess() const { return u32(off::ZeroLevel); }
    uint32_t equipped_weapon_guess(WeaponType t) const { return u32(off::EquippedWeapons + 4 * (uint32_t)t); }

    /* Progress */
    uint32_t mission_count_value() const { return u32(off::MissionCount); }
    uint32_t mission(int i) const;
    uint32_t accord(int i) const;
    WeaponEntry weapon(WeaponType t, int slot) const;
    std::vector<WeaponEntry> owned_weapons(WeaponType t) const;
    bool owns_weapon(WeaponType t, uint32_t id) const;
    Summary summary() const;

    /* Unlocks. All are non-destructive: an entry that is already set keeps
     * its value (a mission's rank, a weapon's level), only empty ones are
     * filled. Each returns how many entries it added. */
    int unlock_all_missions();
    int unlock_all_accord();
    int unlock_all_weapons(WeaponType t);

private:
    std::vector<uint8_t> data_;
    std::vector<uint8_t> original_;
    std::filesystem::path path_;
    bool loaded_ = false;

    void set_weapon(WeaponType t, int slot, const WeaponEntry& e);
};

}   // namespace dod3save
