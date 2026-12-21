/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "jamo.h"

#include <array>

namespace semoe {

namespace {

// Compatibility jamo for modern initials U+1100..U+1112.
constexpr std::array<char16_t, 19> kChoCompat = {
    0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142, 0x3143, 0x3145,
    0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E};

// Compatibility jamo for modern finals U+11A8..U+11C2.
constexpr std::array<char16_t, 27> kJongCompat = {
    0x3131, 0x3132, 0x3133, 0x3134, 0x3135, 0x3136, 0x3137, 0x3139, 0x313A,
    0x313B, 0x313C, 0x313D, 0x313E, 0x313F, 0x3140, 0x3141, 0x3142, 0x3144,
    0x3145, 0x3146, 0x3147, 0x3148, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E};

struct CompatPair {
    char32_t jamo;
    char16_t compat;
};

// Old Hangul jamo that have a compatibility form.
constexpr std::array<CompatPair, 22> kOldCompat = {{
    {0x1114, 0x3165}, {0x1115, 0x3166}, {0x111C, 0x316E}, {0x111D, 0x3171},
    {0x111E, 0x3172}, {0x1120, 0x3173}, {0x1122, 0x3174}, {0x1123, 0x3175},
    {0x1127, 0x3176}, {0x1129, 0x3177}, {0x112B, 0x3178}, {0x112C, 0x3179},
    {0x112D, 0x317A}, {0x112E, 0x317B}, {0x112F, 0x317C}, {0x1132, 0x317D},
    {0x1136, 0x317E}, {0x1140, 0x317F}, {0x1147, 0x3180}, {0x114C, 0x3181},
    {0x1157, 0x3184}, {0x1159, 0x3186},
}};

constexpr std::array<CompatPair, 7> kOldJungCompat = {{
    {0x1184, 0x3187}, {0x1185, 0x3188}, {0x1188, 0x3189}, {0x1191, 0x318A},
    {0x1192, 0x318B}, {0x1194, 0x318C}, {0x119E, 0x318D},
}};

void appendUtf8(std::string &out, char32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

} // namespace

bool isModernCho(char32_t c) { return c >= 0x1100 && c <= 0x1112; }
bool isModernJung(char32_t c) { return c >= 0x1161 && c <= 0x1175; }
bool isModernJong(char32_t c) { return c >= 0x11A8 && c <= 0x11C2; }

char32_t toCompatibilityJamo(char32_t c) {
    if (isModernCho(c)) {
        return kChoCompat[c - 0x1100];
    }
    if (isModernJung(c)) {
        return 0x314F + (c - 0x1161);
    }
    if (isModernJong(c)) {
        return kJongCompat[c - 0x11A8];
    }
    for (const auto &pair : kOldCompat) {
        if (pair.jamo == c) {
            return pair.compat;
        }
    }
    for (const auto &pair : kOldJungCompat) {
        if (pair.jamo == c) {
            return pair.compat;
        }
    }
    return 0;
}

std::u32string renderSyllable(char32_t cho, char32_t jung, char32_t jong) {
    if (isModernCho(cho) && isModernJung(jung) && (jong == 0 || isModernJong(jong))) {
        char32_t index = (cho - 0x1100) * 588 + (jung - 0x1161) * 28;
        if (jong != 0) {
            index += jong - 0x11A7;
        }
        return std::u32string(1, 0xAC00 + index);
    }
    const int count = (cho != 0) + (jung != 0) + (jong != 0);
    if (count == 0) {
        return {};
    }
    if (count == 1) {
        const char32_t single = cho ? cho : jung ? jung : jong;
        if (char32_t compat = toCompatibilityJamo(single)) {
            return std::u32string(1, compat);
        }
    }
    std::u32string out;
    out += cho ? cho : kChoseongFiller;
    out += jung ? jung : kJungseongFiller;
    if (jong) {
        out += jong;
    }
    return out;
}

std::string toUtf8(std::u32string_view text) {
    std::string out;
    out.reserve(text.size() * 3);
    for (char32_t c : text) {
        appendUtf8(out, c);
    }
    return out;
}

std::string toUtf8(char32_t c) {
    std::string out;
    appendUtf8(out, c);
    return out;
}

std::u32string fromUtf8(std::string_view text) {
    std::u32string out;
    size_t i = 0;
    while (i < text.size()) {
        const auto b = static_cast<unsigned char>(text[i]);
        int extra;
        char32_t c;
        if (b < 0x80) {
            extra = 0;
            c = b;
        } else if ((b & 0xE0) == 0xC0) {
            extra = 1;
            c = b & 0x1F;
        } else if ((b & 0xF0) == 0xE0) {
            extra = 2;
            c = b & 0x0F;
        } else if ((b & 0xF8) == 0xF0) {
            extra = 3;
            c = b & 0x07;
        } else {
            out += 0xFFFD;
            ++i;
            continue;
        }
        if (i + extra >= text.size()) { // truncated sequence
            out += 0xFFFD;
            break;
        }
        bool ok = true;
        for (int k = 1; k <= extra; ++k) {
            const auto cb = static_cast<unsigned char>(text[i + k]);
            if ((cb & 0xC0) != 0x80) {
                ok = false;
                break;
            }
            c = (c << 6) | (cb & 0x3F);
        }
        if (!ok) {
            out += 0xFFFD;
            ++i;
            continue;
        }
        out += c;
        i += extra + 1;
    }
    return out;
}

} // namespace semoe
