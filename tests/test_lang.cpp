/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * test_lang.cpp -- the first-run language mapping (Windows LANGID -> RU / EN).
 */
#include "lang.h"

#include <cstdio>
#include <cstdint>

static int g_failed = 0;
static int g_passed = 0;

static void expect(bool cond, const char* what)
{
    if (cond) g_passed++;
    else {
        g_failed++;
        std::printf("  FAIL %s\n", what);
    }
}

static uint16_t make_lang(uint16_t primary, uint16_t sub)
{
    return (uint16_t)((sub << 10) | (primary & 0x03FFu));
}

int main()
{
    using dod3ui::langid_prefers_russian;

    expect(langid_prefers_russian(make_lang(0x19, 1)), "ru-RU");
    expect(langid_prefers_russian(make_lang(0x19, 2)), "ru-MD / other Russian sublanguage");
    expect(langid_prefers_russian(0x0419), "0x0419 ru-RU packed");
    expect(langid_prefers_russian(make_lang(0x23, 1)), "be-BY");
    expect(langid_prefers_russian(make_lang(0x22, 1)), "uk-UA");
    expect(langid_prefers_russian(make_lang(0x3F, 1)), "kk-KZ");
    expect(langid_prefers_russian(make_lang(0x40, 1)), "ky-KG");
    expect(langid_prefers_russian(make_lang(0x28, 1)), "tg-TJ");
    expect(langid_prefers_russian(make_lang(0x43, 1)), "uz (Cyrillic default)");
    expect(langid_prefers_russian(make_lang(0x43, 2)), "uz (Latin sublanguage)");
    expect(langid_prefers_russian(make_lang(0x2B, 1)), "hy-AM");
    expect(langid_prefers_russian(make_lang(0x2C, 1)), "az");
    expect(langid_prefers_russian(make_lang(0x37, 1)), "ka-GE");
    expect(langid_prefers_russian(make_lang(0x18, 2)), "ro-MD");
    expect(langid_prefers_russian(0x0818), "0x0818 ro-MD packed");

    expect(!langid_prefers_russian(make_lang(0x18, 1)), "ro-RO stays English");
    expect(!langid_prefers_russian(0x0418), "0x0418 ro-RO packed");
    expect(!langid_prefers_russian(make_lang(0x09, 1)), "en-US");
    expect(!langid_prefers_russian(0x0409), "0x0409 en-US packed");
    expect(!langid_prefers_russian(make_lang(0x07, 1)), "de-DE");
    expect(!langid_prefers_russian(make_lang(0x11, 1)), "ja-JP");
    expect(!langid_prefers_russian(make_lang(0x0C, 1)), "fr-FR");
    expect(!langid_prefers_russian(0), "LANGID 0");

    std::printf("lang mapping: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
