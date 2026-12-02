/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * lang.h -- map a Windows LANGID to the editor's Russian or English UI.
 * Pure C++17, no Windows headers: the host passes GetUserDefaultUILanguage().
 */
#pragma once

#include <cstdint>

namespace dod3ui {

/* Primary languages that should open the editor in Russian, plus Romanian
 * only when the sublanguage is Moldova (ro-MD). ru-MD is already Russian. */
inline bool langid_prefers_russian(uint16_t langid)
{
    const uint16_t primary = (uint16_t)(langid & 0x03FFu);
    const uint16_t sub = (uint16_t)(langid >> 10);
    switch (primary) {
    case 0x19: /* Russian */
    case 0x23: /* Belarusian */
    case 0x22: /* Ukrainian */
    case 0x3F: /* Kazakh */
    case 0x40: /* Kyrgyz */
    case 0x28: /* Tajik */
    case 0x43: /* Uzbek */
    case 0x2B: /* Armenian */
    case 0x2C: /* Azerbaijani */
    case 0x37: /* Georgian */
        return true;
    case 0x18: /* Romanian: only Moldova (SUBLANG 0x02, LANGID 0x0818) */
        return sub == 0x02;
    default:
        return false;
    }
}

}   // namespace dod3ui
