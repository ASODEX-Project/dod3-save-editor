/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * test_save_format.cpp -- tests for src/save_format.cpp, no framework needed.
 *
 *   g++ -std=c++17 -Isrc tests/test_save_format.cpp src/save_format.cpp -o test_save_format
 *   ./test_save_format [path/to/PAYLOAD]
 *
 * The reference save (tests/data/PAYLOAD) is a real dod3-recomp save, which is
 * not shipped in the source package; without it those tests are skipped.
 */
#include "recovery.h"
#include "save_format.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <set>

using namespace dod3save;
namespace fs = std::filesystem;

static int g_failed = 0, g_passed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) g_passed++;                                                    \
        else {                                                                   \
            g_failed++;                                                          \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
        }                                                                        \
    } while (0)
#define CHECK_EQ(a, b)                                                           \
    do {                                                                         \
        const auto va_ = (a);                                                    \
        const auto vb_ = (b);                                                    \
        if (va_ == vb_) g_passed++;                                              \
        else {                                                                   \
            g_failed++;                                                          \
            std::printf("  FAIL %s:%d: %s == %s (%llu vs %llu)\n", __FILE__, __LINE__, #a, #b, \
                        (unsigned long long)va_, (unsigned long long)vb_);       \
        }                                                                        \
    } while (0)

static std::vector<uint8_t> read_all(const fs::path& p)
{
    std::ifstream f(p, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

static void write_all(const fs::path& p, const std::vector<uint8_t>& d)
{
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write((const char*)d.data(), (std::streamsize)d.size());
}

static fs::path tmp_dir()
{
    fs::path d = fs::temp_directory_path() / "dod3-save-editor-tests";
    fs::create_directories(d);
    return d;
}

/* The offsets whose words differ between two buffers. */
static std::set<uint32_t> diff_words(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b)
{
    std::set<uint32_t> out;
    for (uint32_t o = 0; o + 4 <= a.size() && o + 4 <= b.size(); o += 4)
        if (std::memcmp(&a[o], &b[o], 4)) out.insert(o);
    return out;
}

static void test_real_values(const fs::path& payload)
{
    std::printf("[real save] known values\n");
    SaveFile s;
    CHECK(s.load(payload) == Error::None);
    CHECK(s.loaded());
    CHECK(!s.dirty());
    CHECK_EQ(s.bytes().size(), kPayloadSize);
    CHECK_EQ(s.u32(off::Header), 6u);
    CHECK_EQ(s.carry_gold(), 52507u);
    CHECK_EQ(s.total_gold(), 600000u);
    CHECK_EQ(s.zero_exp(), 1106100u);
    CHECK_EQ(s.zero_level_guess(), 60u);
    const uint32_t mats[5] = { 95, 37, 29, 24, 26 };
    for (int i = 0; i < 5; i++) CHECK_EQ(s.material(i), mats[i]);
    CHECK_EQ(s.mission_count_value(), 47u);
    const uint32_t eq[4] = { 9, 9, 10, 8 };
    for (int t = 0; t < 4; t++) CHECK_EQ(s.equipped_weapon_guess((WeaponType)t), eq[t]);

    const Summary sum = s.summary();
    CHECK_EQ(sum.missions_cleared, 48);
    CHECK_EQ(sum.accord_cleared, 37);
    CHECK_EQ(sum.weapons_owned[0], 22);
    CHECK_EQ(sum.weapons_owned[1], 13);
    CHECK_EQ(sum.weapons_owned[2], 11);
    CHECK_EQ(sum.weapons_owned[3], 11);
    /* each table: ids 0..n-1 in order, levels 1..3, flags 0 or 2 */
    for (int t = 0; t < 4; t++) {
        const auto w = s.owned_weapons((WeaponType)t);
        for (std::size_t i = 0; i < w.size(); i++) {
            CHECK_EQ(w[i].id, (uint32_t)i);
            CHECK(w[i].level <= 3);
            CHECK(w[i].flags == 0 || w[i].flags == 2);
        }
        CHECK_EQ(sum.weapons_base_owned[t], weapon_base_count((WeaponType)t));
    }
}

static void test_roundtrip(const fs::path& payload)
{
    std::printf("[real save] unmodified load/save is byte-identical\n");
    const auto orig = read_all(payload);
    SaveFile s;
    CHECK(s.load(payload) == Error::None);
    const fs::path out = tmp_dir() / "roundtrip.PAYLOAD";
    fs::remove(out);
    CHECK(s.save(out, false) == Error::None);
    CHECK(read_all(out) == orig);
    CHECK(!s.dirty());
    CHECK(s.changed_words().empty());
}

static void test_edit(const fs::path& payload)
{
    std::printf("[real save] edits touch only their offsets\n");
    const auto orig = read_all(payload);
    const fs::path out = tmp_dir() / "edit.PAYLOAD";
    write_all(out, orig);

    SaveFile s;
    CHECK(s.load(out) == Error::None);
    s.set_carry_gold(123456789);
    s.set_total_gold(2000000000);   /* clamped */
    s.set_zero_exp(kMaxExp);
    s.set_material(0, 999);
    s.set_material(4, 5000);        /* clamped */
    s.set_material(7, 1);           /* out of range: ignored */
    CHECK(s.dirty());
    CHECK_EQ(s.changed_words().size(), 5u);
    fs::path bak;
    CHECK(s.save(out, true, &bak) == Error::None);
    CHECK(!s.dirty());
    CHECK(fs::exists(bak));
    CHECK(read_all(bak) == orig);   /* the backup is the file before the save */

    SaveFile r;
    CHECK(r.load(out) == Error::None);
    CHECK_EQ(r.carry_gold(), 123456789u);
    CHECK_EQ(r.total_gold(), kMaxGold);
    CHECK_EQ(r.zero_exp(), kMaxExp);
    CHECK_EQ(r.material(0), 999u);
    CHECK_EQ(r.material(4), kMaxMaterial);
    CHECK_EQ(r.material(1), 37u);
    const std::set<uint32_t> expect = { off::CarryGold, off::ZeroExp, off::Materials, off::Materials + 16, off::TotalGold };
    CHECK(diff_words(orig, r.bytes()) == expect);
}

static void test_unlocks_noop_on_complete(const fs::path& payload)
{
    std::printf("[real save] unlocks never overwrite what is already there\n");
    SaveFile s;
    CHECK(s.load(payload) == Error::None);
    /* every mission and every base weapon is already owned in this save */
    CHECK_EQ(s.unlock_all_missions(), 0);
    for (int t = 0; t < 4; t++) CHECK_EQ(s.unlock_all_weapons((WeaponType)t), 0);
    CHECK(!s.dirty());
    /* Accord: only the zero entries become 1; 2 and 4 stay */
    const auto before = s.bytes();
    CHECK_EQ(s.unlock_all_accord(), 35);
    CHECK_EQ(s.accord(1), 4u);
    CHECK_EQ(s.accord(5), 2u);
    for (int i = 0; i < kAccordCount; i++) CHECK(s.accord(i) != 0);
    for (uint32_t o : diff_words(before, s.bytes())) {
        CHECK(o >= off::Accord && o < off::Accord + 4 * kAccordCount);
        CHECK_EQ(read_u32be(&before[o]), 0u);
    }
}

static void test_unlocks_fill_gaps(const fs::path& payload)
{
    std::printf("[real save] unlocks fill removed entries, keep the rest\n");
    auto data = read_all(payload);
    /* take spear 5 and sword 3 out, as if never found */
    const uint32_t sp = off::Spears, sw = off::Swords;
    /* spears: drop id 5 (shift the table down, as the game would hold it) */
    std::vector<uint8_t> table(data.begin() + sp, data.begin() + sp + 64 * 12);
    table.erase(table.begin() + 5 * 12, table.begin() + 6 * 12);
    const uint8_t empty[12] = { 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0 };
    table.insert(table.end(), empty, empty + 12);
    std::copy(table.begin(), table.end(), data.begin() + sp);
    /* swords: punch a hole at id 3 */
    std::memcpy(&data[sw + 3 * 12], empty, 12);
    /* missions: clear two; mission count down */
    write_u32be(&data[off::Missions + 4 * 10], 0);
    write_u32be(&data[off::Missions + 4 * 47], 0);
    write_u32be(&data[off::MissionCount], 20);

    SaveFile s;
    CHECK(s.load_from_memory(data) == Error::None);
    const auto spears_before = s.owned_weapons(WeaponType::Spear);
    CHECK_EQ(spears_before.size(), 12u);
    CHECK(!s.owns_weapon(WeaponType::Spear, 5));
    CHECK(!s.owns_weapon(WeaponType::Sword, 3));

    CHECK_EQ(s.unlock_all_weapons(WeaponType::Spear), 1);
    CHECK_EQ(s.unlock_all_weapons(WeaponType::Sword), 1);
    CHECK_EQ(s.unlock_all_missions(), 2);

    /* back to the real save, except the re-added entries are new (Lv1, flag 2) */
    const auto real = read_all(payload);
    SaveFile r;
    CHECK(r.load(payload) == Error::None);
    for (int t : { 0, 1 }) {
        const auto a = s.owned_weapons((WeaponType)t), b = r.owned_weapons((WeaponType)t);
        CHECK_EQ(a.size(), b.size());
        for (std::size_t i = 0; i < a.size() && i < b.size(); i++) {
            CHECK_EQ(a[i].id, b[i].id);
            const bool readded = (t == 1 && a[i].id == 5) || (t == 0 && a[i].id == 3);
            if (readded) {
                CHECK_EQ(a[i].level, 0u);
                CHECK_EQ(a[i].flags, kNewWeaponFlags);
            } else {
                CHECK_EQ(a[i].level, b[i].level);
                CHECK_EQ(a[i].flags, b[i].flags);
            }
        }
    }
    CHECK_EQ(s.mission(10), 1u);
    CHECK_EQ(s.mission(47), 1u);
    CHECK_EQ(s.mission(15), 4u);   /* untouched */
    CHECK_EQ(s.mission_count_value(), 47u);
    /* nothing outside the touched areas moved */
    for (uint32_t o : diff_words(real, s.bytes())) {
        const bool in_sp = o >= sp && o < sp + 64 * 12, in_sw = o >= sw && o < sw + 64 * 12;
        const bool in_ms = o >= off::Missions && o < off::Missions + 4 * kMissionCount;
        CHECK(in_sp || in_sw || in_ms);
    }
}

static void test_rejects()
{
    std::printf("[synthetic] invalid and encrypted files are refused\n");
    const fs::path d = tmp_dir();
    SaveFile s;
    /* random bytes of the right size: an encrypted PS3 payload */
    std::vector<uint8_t> rnd(kPayloadSize);
    std::mt19937 rng(1234);
    for (auto& b : rnd) b = (uint8_t)rng();
    write_all(d / "enc.PAYLOAD", rnd);
    CHECK(s.load(d / "enc.PAYLOAD") == Error::Encrypted);
    CHECK(!s.loaded());
    CHECK(validate(rnd) == Error::Encrypted);
    /* the right size, plain, wrong header */
    std::vector<uint8_t> plain(kPayloadSize, 0xFF);
    write_u32be(plain.data(), 0x12345678);
    CHECK(validate(plain) == Error::BadHeader);
    /* the right header */
    write_u32be(plain.data(), kHeaderMagic);
    CHECK(validate(plain) == Error::None);
    /* wrong sizes */
    CHECK(validate(std::vector<uint8_t>(100, 0)) == Error::WrongSize);
    CHECK(validate(std::vector<uint8_t>(kPayloadSize + 4, 0)) == Error::WrongSize);
    CHECK(validate({}) == Error::WrongSize);
    /* the 8-byte PARAM.PFD stub of dod3-recomp */
    write_all(d / "PARAM.PFD", { 'P', 'A', 'Y', 'L', 'O', 'A', 'D', '\n' });
    CHECK(s.load(d / "PARAM.PFD") == Error::WrongSize);
    CHECK(s.load(d / "does-not-exist") == Error::OpenFailed);
    CHECK(s.save(d / "x", false) == Error::NotLoaded);
    /* a failed load keeps the save that was open */
    CHECK(s.load_from_memory(plain) == Error::None);
    CHECK(s.load(d / "enc.PAYLOAD") == Error::Encrypted);
    CHECK(s.loaded());
    CHECK(error_text(Error::Encrypted)[0] != 0);
}


/* Recovery after the program was closed from under the user (Zero's sword): the unsaved edits are
 * kept in a small file, the PAYLOAD itself is never touched, and restoring leaves the editor dirty. */
static void test_recovery()
{
    std::printf("[synthetic] recovery file: write, read, restore, original untouched\n");
    const fs::path d = tmp_dir() / "recovery-case";
    fs::remove_all(d);
    fs::create_directories(d);
    const fs::path rdir = d / "recovery";
    std::vector<uint8_t> plain(kPayloadSize, 0xFF);
    write_u32be(plain.data(), kHeaderMagic);
    write_u32be(&plain[off::CarryGold], 1000);
    write_u32be(&plain[off::ZeroExp], 5);
    const fs::path orig = d / u8"\u0434\u0440\u0430\u043a PAYLOAD";   /* a non-ASCII name */
    write_all(orig, plain);
    const auto before = read_all(orig);
    const auto mtime = fs::last_write_time(orig);

    SaveFile s;
    CHECK(s.load(orig) == Error::None);
    /* nothing unsaved: nothing is written (and that counts as success) */
    CHECK(recovery_write(rdir, s));
    CHECK(!fs::exists(recovery_file(rdir)));
    Recovery none;
    CHECK(!recovery_read(rdir, none));
    CHECK(recovery_write(rdir, SaveFile()));   /* not even loaded */

    s.set_carry_gold(999999);
    s.set_material(2, 77);
    CHECK_EQ(s.changed_words().size(), 2u);
    CHECK(recovery_write(rdir, s));
    CHECK(fs::exists(recovery_file(rdir)));
    CHECK(!fs::exists(recovery_file(rdir).string() + ".tmp"));
    CHECK(read_all(orig) == before);                     /* the PAYLOAD was not touched ... */
    CHECK(fs::last_write_time(orig) == mtime);           /* ... not even rewritten */
    CHECK(!fs::exists(orig.string() + ".bak"));          /* and no backup was made either */

    Recovery rec;
    CHECK(recovery_read(rdir, rec));
    CHECK(rec.original_path == orig);
    CHECK_EQ(rec.edits.size(), 2u);
    CHECK_EQ(rec.edits[0].offset, (uint32_t)off::CarryGold);
    CHECK_EQ(rec.edits[0].original, 1000u);
    CHECK_EQ(rec.edits[0].value, 999999u);

    /* restore into a fresh editor state: dirty, edits back, still nothing written to the file */
    SaveFile r;
    const RecoveryResult res = recovery_apply(rec, r);
    CHECK(res.error == Error::None);
    CHECK_EQ(res.applied, 2);
    CHECK_EQ(res.skipped, 0);
    CHECK(r.dirty());
    CHECK_EQ(r.carry_gold(), 999999u);
    CHECK_EQ(r.material(2), 77u);
    CHECK(r.bytes() == s.bytes());
    CHECK(read_all(orig) == before);
    /* saving afterwards goes through the normal path, with its .bak */
    fs::path bak;
    CHECK(r.save(orig, true, &bak) == Error::None);
    CHECK(read_all(bak) == before);
    CHECK_EQ(SaveFile().u32(0), 0u);

    /* a word that changed on disk since is left alone and counted */
    write_u32be(&plain[off::CarryGold], 4242);
    write_all(orig, plain);
    SaveFile r2;
    const RecoveryResult res2 = recovery_apply(rec, r2);
    CHECK_EQ(res2.applied, 1);
    CHECK_EQ(res2.skipped, 1);
    CHECK_EQ(r2.carry_gold(), 4242u);

    /* a missing original is reported, not invented */
    fs::remove(orig);
    SaveFile r3;
    CHECK(recovery_apply(rec, r3).error == Error::OpenFailed);
    CHECK(!r3.loaded());

    /* a damaged recovery file is refused */
    {
        std::ifstream f(recovery_file(rdir), std::ios::binary);
        std::string txt((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        f.close();
        std::string bad = txt;
        bad[bad.find("999999") == std::string::npos ? 20 : bad.find("999999") - 3] ^= 1;
        { std::ofstream o(recovery_file(rdir), std::ios::binary | std::ios::trunc); o << bad; }
        Recovery x;
        CHECK(!recovery_read(rdir, x));
        { std::ofstream o(recovery_file(rdir), std::ios::binary | std::ios::trunc); o << txt.substr(0, txt.size() / 2); }
        CHECK(!recovery_read(rdir, x));
        { std::ofstream o(recovery_file(rdir), std::ios::binary | std::ios::trunc); o << "hello"; }
        CHECK(!recovery_read(rdir, x));
    }
    recovery_remove(rdir);
    CHECK(!fs::exists(recovery_file(rdir)));
    recovery_remove(rdir);   /* removing nothing is fine */
}

int main(int argc, char** argv)
{
    fs::path payload = argc > 1 ? fs::path(argv[1]) : fs::path(DOD3_TEST_DATA_DIR) / "PAYLOAD";
    if (fs::exists(payload)) {
        test_real_values(payload);
        test_roundtrip(payload);
        test_edit(payload);
        test_unlocks_noop_on_complete(payload);
        test_unlocks_fill_gaps(payload);
    } else {
        std::printf("(no reference PAYLOAD at %s: real-save tests skipped)\n", payload.string().c_str());
    }
    test_rejects();
    test_recovery();
    std::printf("\n%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
