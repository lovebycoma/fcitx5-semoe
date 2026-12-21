/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "engine.h"

namespace semoe {

Engine::Engine(const Layout &layout, Options options)
    : layout_(layout), options_(options) {}

void Engine::setOptions(const Options &options) {
    if (options.style != options_.style) {
        clear();
    }
    options_ = options;
}

void Engine::setOldHangul(bool enabled) { oldHangul_ = enabled; }

bool Engine::composing() const {
    return !current_.empty() || symbolState_ != 0 || !chordKeys_.empty();
}

std::u32string Engine::syllableText(const Syllable &s) const {
    const char32_t cho = s.cho ? layout_.display(s.cho) : 0;
    const char32_t jung = s.jung ? layout_.display(s.jung) : 0;
    const char32_t jong = s.jong ? layout_.display(s.jong) : 0;
    if (options_.abbreviations && !oldHangul_ && cho) {
        std::u32string key{cho, jung ? jung : kJungseongFiller};
        if (jong) {
            key += jong;
        }
        if (const auto *abbrev = layout_.abbreviation(key)) {
            return *abbrev;
        }
    }
    return renderSyllable(cho, jung, jong);
}

std::string Engine::preedit() const {
    return toUtf8(symbolInterim_ + syllableText(current_));
}

void Engine::finishSyllable(Result &result) {
    if (!current_.empty()) {
        result.commit += toUtf8(syllableText(current_));
    }
    current_ = {};
    history_.clear();
}

void Engine::finishChord(Result &result) {
    finishSyllable(result);
    if (spacePending_) {
        result.commit += ' ';
        spacePending_ = false;
    }
    chordKeys_.clear();
    deadline_.reset();
}

void Engine::finishSymbol(Result &result) {
    result.commit += toUtf8(symbolInterim_);
    symbolInterim_.clear();
    symbolState_ = 0;
}

void Engine::feedSymbol(char32_t ch, Result &result) {
    if (!options_.abbreviations) {
        result.commit += toUtf8(ch);
        return;
    }
    if (symbolState_ != 0) {
        if (const auto *text = layout_.symbolResult(symbolState_, ch)) {
            symbolInterim_.clear();
            symbolState_ = 0;
            result.commit += toUtf8(*text);
            return;
        }
        if (const auto *next = layout_.symbolTransition(symbolState_, ch)) {
            symbolState_ = next->nextState;
            symbolInterim_ = next->interim;
            return;
        }
        finishSymbol(result);
    }
    if (const auto *next = layout_.symbolTransition(0, ch)) {
        symbolState_ = next->nextState;
        symbolInterim_ = next->interim;
        return;
    }
    result.commit += toUtf8(ch);
}

void Engine::addUnit(const Unit &unit, Result &result) {
    bool startNew = false;
    if (options_.style == InputStyle::Sequential && unit.slot == Slot::Cho &&
        (current_.jung || current_.jong)) {
        // An initial after a medial or final starts the next syllable.
        startNew = true;
    }
    if (!startNew) {
        char32_t &slot = current_.slot(unit.slot);
        if (!slot) {
            history_.push_back(current_);
            slot = unit.code;
            return;
        }
        if (auto combined = layout_.combine(unit.slot, slot, unit.code)) {
            history_.push_back(current_);
            slot = *combined;
            return;
        }
    }
    finishSyllable(result);
    history_.push_back(current_);
    current_.slot(unit.slot) = unit.code;
}

Result Engine::process(const KeyEvent &event) {
    return event.release ? processRelease(event) : processPress(event);
}

Result Engine::processRelease(const KeyEvent &event) {
    Result result;
    if (heldKeys_.erase(event.code)) {
        result.consumed = true;
    }
    if (chordKeys_.erase(event.code) && chordKeys_.empty()) {
        finishChord(result);
    }
    return result;
}

Result Engine::processPress(const KeyEvent &event) {
    Result result;
    const bool chord = options_.style == InputStyle::Chord;

    if (chord && heldKeys_.contains(event.code)) {
        // Auto-repeat of a key we already handled.
        result.consumed = true;
        return result;
    }

    switch (event.type) {
    case KeyEvent::Type::Other:
        result = flush();
        return result;

    case KeyEvent::Type::Backspace:
        stage_ = kStageNormal;
        if (!current_.empty()) {
            current_ = history_.back();
            history_.pop_back();
            result.consumed = true;
        } else if (symbolState_ != 0) {
            symbolInterim_.clear();
            symbolState_ = 0;
            result.consumed = true;
        } else if (spacePending_) {
            spacePending_ = false;
            result.consumed = true;
        }
        return result;

    case KeyEvent::Type::Space:
        stage_ = kStageNormal;
        if (chord && (!current_.empty() || !chordKeys_.empty())) {
            // "- - Space -" types "강 ": the space joins the open chord and is
            // committed after the syllable.
            spacePending_ = true;
            chordKeys_.insert(event.code);
            heldKeys_.insert(event.code);
            result.consumed = true;
            return result;
        }
        result = flush();
        return result;

    case KeyEvent::Type::Char:
        break;
    }

    const KeyAction *action = layout_.keyAction(event.ch, stage_, event.capsLock, oldHangul_);
    if (!action) {
        result = flush();
        return result;
    }

    result.consumed = true;
    if (chord) {
        heldKeys_.insert(event.code);
    }

    stage_ = action->nextStage >= 0 ? action->nextStage : kStageNormal;

    switch (action->kind) {
    case KeyAction::Kind::None:
        break;

    case KeyAction::Kind::Stage:
        if (chord) {
            finishChord(result);
        } else {
            finishSyllable(result);
        }
        finishSymbol(result);
        stage_ = action->stage;
        break;

    case KeyAction::Kind::Char:
        if (chord) {
            finishChord(result);
        } else {
            finishSyllable(result);
        }
        feedSymbol(action->ch, result);
        break;

    case KeyAction::Kind::Unit:
        finishSymbol(result);
        addUnit(action->unit, result);
        if (chord) {
            chordKeys_.insert(event.code);
            deadline_ = event.timeMs + options_.chordTimeoutMs;
        }
        break;
    }
    return result;
}

Result Engine::timeout(uint64_t nowMs) {
    Result result;
    if (deadline_ && nowMs >= *deadline_) {
        finishChord(result);
    }
    return result;
}

Result Engine::flush() {
    Result result;
    finishChord(result);
    finishSymbol(result);
    stage_ = kStageNormal;
    return result;
}

void Engine::clear() {
    current_ = {};
    history_.clear();
    symbolInterim_.clear();
    symbolState_ = 0;
    chordKeys_.clear();
    spacePending_ = false;
    deadline_.reset();
    stage_ = kStageNormal;
}

} // namespace semoe
