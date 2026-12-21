/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef SEMOE_CORE_LAYOUT_H
#define SEMOE_CORE_LAYOUT_H

#include "jamo.h"

#include <cstdint>
#include <istream>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>

namespace semoe {

/// A jamo unit. `code` is a conjoining jamo code point, or a virtual unit id
/// (< 0x1000) that combines on its own but is displayed as another jamo.
struct Unit {
    Slot slot = Slot::Cho;
    char32_t code = 0;
    bool operator==(const Unit &) const = default;
};

struct KeyAction {
    enum class Kind : uint8_t { None, Char, Unit, Stage };
    Kind kind = Kind::None;
    Unit unit;          // Kind::Unit
    char32_t ch = 0;    // Kind::Char
    int stage = 0;      // Kind::Stage: the new stage
    int nextStage = -1; // stage to keep after this key, -1 = back to 0
};

/// Symbol-extension stages ("T" in the upstream layout).
inline constexpr int kStageNormal = 0;
inline constexpr int kStageArmed = 100;

struct SymbolTransition {
    int nextState = 0;
    std::u32string interim;
};

class Layout {
public:
    static std::optional<Layout> load(std::istream &in, std::string *error);
    static std::optional<Layout> loadFile(const std::string &path, std::string *error);

    const std::string &name() const { return name_; }

    /// Action for a printable ASCII key, typed as if Caps Lock were off.
    const KeyAction *keyAction(char32_t key, int stage, bool caps, bool oldHangul) const;

    /// Combine unit `b` into `a` (same slot); tries both orders.
    std::optional<char32_t> combine(Slot slot, char32_t a, char32_t b) const;

    /// The jamo a unit is displayed as (resolves virtual units).
    char32_t display(char32_t code) const;

    /// Abbreviation for a syllable `cho (jung|U+1160) [jong]`, or nullptr.
    const std::u32string *abbreviation(const std::u32string &syllable) const;

    const SymbolTransition *symbolTransition(int state, char32_t input) const;
    const std::u32string *symbolResult(int state, char32_t input) const;

    size_t abbreviationCount() const { return abbrevs_.size(); }
    size_t combinationCount() const { return combineCount_; }

private:
    static uint64_t keyIndex(char32_t key, int stage, bool caps, bool oldHangul);
    static uint64_t pairIndex(Slot slot, char32_t a, char32_t b);
    static uint64_t symbolIndex(int state, char32_t input);

    std::string name_;
    std::unordered_map<uint64_t, KeyAction> keys_;
    std::unordered_map<uint64_t, char32_t> combine_;
    size_t combineCount_ = 0;
    std::unordered_map<char32_t, char32_t> virtualDisplay_;
    std::map<std::u32string, std::u32string> abbrevs_;
    std::unordered_map<uint64_t, SymbolTransition> symbolStates_;
    std::unordered_map<uint64_t, std::u32string> symbolResults_;
};

} // namespace semoe

#endif
