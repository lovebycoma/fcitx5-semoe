/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef SEMOE_CORE_JAMO_H
#define SEMOE_CORE_JAMO_H

#include <cstdint>
#include <string>
#include <string_view>

namespace semoe {

inline constexpr char32_t kChoseongFiller = 0x115F;
inline constexpr char32_t kJungseongFiller = 0x1160;

enum class Slot : uint8_t { Cho, Jung, Jong };

bool isModernCho(char32_t c);
bool isModernJung(char32_t c);
bool isModernJong(char32_t c);

/// Compatibility jamo (U+3131..U+318E) for a conjoining jamo, or 0.
char32_t toCompatibilityJamo(char32_t c);

/**
 * Render a syllable given as conjoining jamo. Zero means "absent".
 * - Modern initial + medial (+ modern final) becomes one precomposed syllable.
 * - A single modern jamo becomes a compatibility jamo.
 * - Anything else becomes a conjoining sequence with fillers.
 */
std::u32string renderSyllable(char32_t cho, char32_t jung, char32_t jong);

std::string toUtf8(std::u32string_view text);
std::string toUtf8(char32_t c);
/// Decode UTF-8. Invalid sequences are replaced by U+FFFD.
std::u32string fromUtf8(std::string_view text);

} // namespace semoe

#endif
