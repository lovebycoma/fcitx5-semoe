/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "layout.h"

#include <charconv>
#include <fstream>
#include <sstream>
#include <vector>

namespace semoe {

namespace {

constexpr int kFormatVersion = 1;

std::vector<std::string_view> splitTabs(std::string_view line) {
    std::vector<std::string_view> fields;
    size_t start = 0;
    while (true) {
        const size_t tab = line.find('\t', start);
        fields.push_back(line.substr(start, tab - start));
        if (tab == std::string_view::npos) {
            return fields;
        }
        start = tab + 1;
    }
}

std::string unescape(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const char next = text[++i];
            out += next == 't' ? '\t' : next == 'n' ? '\n' : next;
        } else {
            out += text[i];
        }
    }
    return out;
}

bool parseInt(std::string_view text, int &value) {
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    return ec == std::errc() && ptr == text.data() + text.size();
}

/// Parse "U+XXXX" or "V<n>".
bool parseCode(std::string_view text, char32_t &code) {
    uint32_t value = 0;
    const char *begin;
    int base;
    if (text.starts_with("U+")) {
        begin = text.data() + 2;
        base = 16;
    } else if (text.starts_with("V")) {
        begin = text.data() + 1;
        base = 10;
    } else {
        return false;
    }
    const char *end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value, base);
    if (ec != std::errc() || ptr != end || begin == end) {
        return false;
    }
    code = value;
    return true;
}

bool parseSlot(std::string_view text, Slot &slot) {
    if (text == "cho") {
        slot = Slot::Cho;
    } else if (text == "jung") {
        slot = Slot::Jung;
    } else if (text == "jong") {
        slot = Slot::Jong;
    } else {
        return false;
    }
    return true;
}

bool parseCodeList(std::string_view text, std::u32string &out) {
    out.clear();
    while (!text.empty()) {
        const size_t space = text.find(' ');
        char32_t code;
        if (!parseCode(text.substr(0, space), code)) {
            return false;
        }
        out += code;
        if (space == std::string_view::npos) {
            break;
        }
        text.remove_prefix(space + 1);
    }
    return !out.empty();
}

} // namespace

uint64_t Layout::keyIndex(char32_t key, int stage, bool caps, bool oldHangul) {
    return (uint64_t(key) << 16) | (uint64_t(stage & 0x3FFF) << 2) | (caps ? 2 : 0) |
           (oldHangul ? 1 : 0);
}

uint64_t Layout::pairIndex(Slot slot, char32_t a, char32_t b) {
    return (uint64_t(slot) << 48) | (uint64_t(a) << 24) | uint64_t(b);
}

uint64_t Layout::symbolIndex(int state, char32_t input) {
    return (uint64_t(uint32_t(state)) << 32) | uint64_t(input);
}

std::optional<Layout> Layout::loadFile(const std::string &path, std::string *error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) {
            *error = "cannot open " + path;
        }
        return std::nullopt;
    }
    return load(in, error);
}

std::optional<Layout> Layout::load(std::istream &in, std::string *error) {
    Layout layout;
    std::string section;
    std::string line;
    int lineNo = 0;
    bool sawFormat = false;

    auto fail = [&](const std::string &message) -> std::optional<Layout> {
        if (error) {
            *error = "line " + std::to_string(lineNo) + ": " + message;
        }
        return std::nullopt;
    };

    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line.front() == '#') {
            continue;
        }
        if (line.front() == '[') {
            if (line.back() != ']') {
                return fail("malformed section header");
            }
            section = line.substr(1, line.size() - 2);
            continue;
        }
        const auto f = splitTabs(line);

        if (section.empty()) {
            if (f.size() != 2) {
                return fail("malformed header line");
            }
            if (f[0] == "format") {
                int version;
                if (!parseInt(f[1], version) || version != kFormatVersion) {
                    return fail("unsupported format version");
                }
                sawFormat = true;
            } else if (f[0] == "name") {
                layout.name_ = unescape(f[1]);
            }
            continue;
        }
        if (!sawFormat) {
            return fail("missing format line");
        }

        if (section == "virtual") {
            char32_t id, display;
            Slot slot;
            if (f.size() != 3 || !parseCode(f[0], id) || !parseSlot(f[1], slot) ||
                !parseCode(f[2], display)) {
                return fail("malformed virtual unit");
            }
            layout.virtualDisplay_[id] = display;
        } else if (section == "keys") {
            char32_t key;
            int stage, caps, scroll;
            if (f.size() != 7 || !parseCode(f[0], key) || !parseInt(f[1], stage) ||
                !parseInt(f[2], caps) || !parseInt(f[3], scroll)) {
                return fail("malformed key");
            }
            KeyAction action;
            if (f[4] == "none") {
                action.kind = KeyAction::Kind::None;
            } else if (f[4] == "char") {
                action.kind = KeyAction::Kind::Char;
                if (!parseCode(f[5], action.ch)) {
                    return fail("malformed key char");
                }
            } else if (f[4] == "stage") {
                action.kind = KeyAction::Kind::Stage;
                if (!parseInt(f[5], action.stage)) {
                    return fail("malformed key stage");
                }
            } else if (parseSlot(f[4], action.unit.slot)) {
                action.kind = KeyAction::Kind::Unit;
                if (!parseCode(f[5], action.unit.code)) {
                    return fail("malformed key unit");
                }
            } else {
                return fail("unknown key action");
            }
            if (f[6] != "-" && !parseInt(f[6], action.nextStage)) {
                return fail("malformed next stage");
            }
            layout.keys_[keyIndex(key, stage, caps, scroll)] = action;
        } else if (section == "combine") {
            Slot slot;
            char32_t a, b, to;
            if (f.size() != 4 || !parseSlot(f[0], slot) || !parseCode(f[1], a) ||
                !parseCode(f[2], b) || !parseCode(f[3], to)) {
                return fail("malformed combination");
            }
            layout.combine_[pairIndex(slot, a, b)] = to;
            ++layout.combineCount_;
        } else if (section == "abbrev") {
            std::u32string key;
            if (f.size() != 2 || !parseCodeList(f[0], key)) {
                return fail("malformed abbreviation");
            }
            layout.abbrevs_[key] = fromUtf8(unescape(f[1]));
        } else if (section == "symbol-state") {
            int state;
            char32_t input;
            SymbolTransition t;
            if (f.size() != 4 || !parseInt(f[0], state) || !parseCode(f[1], input) ||
                !parseInt(f[2], t.nextState)) {
                return fail("malformed symbol state");
            }
            t.interim = fromUtf8(unescape(f[3]));
            layout.symbolStates_[symbolIndex(state, input)] = std::move(t);
        } else if (section == "symbol-result") {
            int state;
            char32_t input;
            if (f.size() != 3 || !parseInt(f[0], state) || !parseCode(f[1], input)) {
                return fail("malformed symbol result");
            }
            layout.symbolResults_[symbolIndex(state, input)] = fromUtf8(unescape(f[2]));
        }
        // Unknown sections (e.g. candidates) are ignored for forward compatibility.
    }
    if (!sawFormat) {
        return fail("missing format line");
    }
    return layout;
}

const KeyAction *Layout::keyAction(char32_t key, int stage, bool caps, bool oldHangul) const {
    auto it = keys_.find(keyIndex(key, stage, caps, oldHangul));
    return it == keys_.end() ? nullptr : &it->second;
}

std::optional<char32_t> Layout::combine(Slot slot, char32_t a, char32_t b) const {
    if (auto it = combine_.find(pairIndex(slot, a, b)); it != combine_.end()) {
        return it->second;
    }
    if (auto it = combine_.find(pairIndex(slot, b, a)); it != combine_.end()) {
        return it->second;
    }
    return std::nullopt;
}

char32_t Layout::display(char32_t code) const {
    auto it = virtualDisplay_.find(code);
    return it == virtualDisplay_.end() ? code : it->second;
}

const std::u32string *Layout::abbreviation(const std::u32string &syllable) const {
    auto it = abbrevs_.find(syllable);
    return it == abbrevs_.end() ? nullptr : &it->second;
}

const SymbolTransition *Layout::symbolTransition(int state, char32_t input) const {
    auto it = symbolStates_.find(symbolIndex(state, input));
    return it == symbolStates_.end() ? nullptr : &it->second;
}

const std::u32string *Layout::symbolResult(int state, char32_t input) const {
    auto it = symbolResults_.find(symbolIndex(state, input));
    return it == symbolResults_.end() ? nullptr : &it->second;
}

} // namespace semoe
