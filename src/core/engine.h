/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef SEMOE_CORE_ENGINE_H
#define SEMOE_CORE_ENGINE_H

#include "layout.h"

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace semoe {

enum class InputStyle : uint8_t {
    /// 한 번에 모아치기: a syllable is everything pressed together.
    Chord,
    /// 이어치기 & 중종성 모아치기: three-set sequential typing.
    Sequential,
};

struct Options {
    InputStyle style = InputStyle::Chord;
    /// Chord mode: finish the syllable this long after the last key press
    /// even if keys are still held (upstream default 40 ms).
    uint32_t chordTimeoutMs = 40;
    bool abbreviations = true;
};

struct KeyEvent {
    enum class Type : uint8_t {
        Char,      ///< printable ASCII in `ch`, as typed with Caps Lock off
        Space,
        Backspace,
        Other,     ///< anything that ends composition and is passed through
    };
    Type type = Type::Other;
    char32_t ch = 0;
    uint32_t code = 0;     ///< physical key id, used to pair press and release
    bool release = false;
    bool capsLock = false;
    uint64_t timeMs = 0;
};

struct Result {
    /// The engine handled the event; it must not reach the application.
    bool consumed = false;
    /// UTF-8 text to commit before anything else happens.
    std::string commit;
};

class Engine {
public:
    explicit Engine(const Layout &layout, Options options = {});

    Result process(const KeyEvent &event);

    /// Absolute time (ms) at which timeout() must be called, if any.
    std::optional<uint64_t> deadline() const { return deadline_; }
    Result timeout(uint64_t nowMs);

    /// Commit everything pending (focus out, reset, mode switch).
    Result flush();
    /// Drop everything pending without committing.
    void clear();

    std::string preedit() const;
    bool composing() const;

    const Options &options() const { return options_; }
    void setOptions(const Options &options);

    bool oldHangul() const { return oldHangul_; }
    void setOldHangul(bool enabled);

    int stage() const { return stage_; }

private:
    struct Syllable {
        char32_t cho = 0, jung = 0, jong = 0;
        bool empty() const { return !cho && !jung && !jong; }
        char32_t &slot(Slot s) { return s == Slot::Cho ? cho : s == Slot::Jung ? jung : jong; }
    };

    void addUnit(const Unit &unit, Result &result);
    void finishSyllable(Result &result);
    void finishChord(Result &result);
    void finishSymbol(Result &result);
    void feedSymbol(char32_t ch, Result &result);
    std::u32string syllableText(const Syllable &s) const;

    Result processPress(const KeyEvent &event);
    Result processRelease(const KeyEvent &event);

    const Layout &layout_;
    Options options_;
    bool oldHangul_ = false;

    Syllable current_;
    std::vector<Syllable> history_; // states before each unit, for undo

    int stage_ = kStageNormal;

    int symbolState_ = 0;
    std::u32string symbolInterim_;

    // Chord tracking.
    std::unordered_set<uint32_t> chordKeys_; // held keys of the open chord
    std::unordered_set<uint32_t> heldKeys_;  // held keys whose press we consumed
    bool spacePending_ = false;
    std::optional<uint64_t> deadline_;
};

} // namespace semoe

#endif
