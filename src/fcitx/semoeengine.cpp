/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "semoeengine.h"

#include "engine.h"

#include <fcitx-utils/charutils.h>
#include <fcitx-utils/event.h>
#include <fcitx-utils/eventloopinterface.h>
#include <fcitx-utils/log.h>
#if __has_include(<fcitx-utils/standardpaths.h>)
#include <fcitx-utils/standardpaths.h>
#else
#include <fcitx-utils/standardpath.h> // fcitx5 < 5.1.13 (Ubuntu 24.04, Debian 13)
#endif
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx/statusarea.h>
#include <fcitx/userinterfacemanager.h>

#include <ctime>
#include <stdexcept>

namespace fcitx {

namespace {

constexpr char kConfigFile[] = "conf/semoe.conf";
constexpr char kLayoutFile[] = "semoe/semoe.layout";

semoe::Options toOptions(const SemoeConfig &config) {
    semoe::Options options;
    options.style = *config.inputStyle == SemoeInputStyle::Chord
                        ? semoe::InputStyle::Chord
                        : semoe::InputStyle::Sequential;
    options.chordTimeoutMs = static_cast<uint32_t>(*config.chordTimeout);
    options.abbreviations = *config.abbreviations;
    return options;
}

uint64_t monotonicMs() { return now(CLOCK_MONOTONIC) / 1000; }

std::string locateLayout() {
#if __has_include(<fcitx-utils/standardpaths.h>)
    return StandardPaths::global().locate(StandardPathsType::PkgData, kLayoutFile).string();
#else
    return StandardPath::global().locate(StandardPath::Type::PkgData, kLayoutFile);
#endif
}

} // namespace

class SemoeState final : public InputContextProperty {
public:
    SemoeState(SemoeEngine *engine, InputContext *ic)
        : engine_(engine), ic_(ic), core_(engine->layout(), toOptions(engine->config())) {
        core_.setOldHangul(*engine->config().oldHangul);
    }

    void configure() {
        commit(core_.flush());
        core_.setOptions(toOptions(engine_->config()));
        core_.setOldHangul(*engine_->config().oldHangul);
        updateUI();
        armTimer();
    }

    void keyEvent(KeyEvent &event) {
        const Key key = event.key();
        const Key raw = event.rawKey();

        if (!event.isRelease() && key.checkKeyList(*engine_->config().oldHangulToggleKey)) {
            commit(core_.flush());
            updateUI();
            engine_->toggleOldHangul(ic_);
            event.filterAndAccept();
            return;
        }
        if (key.isModifier()) {
            // Shift, Caps Lock, ... alone must not break a chord.
            return;
        }

        semoe::KeyEvent ev;
        ev.code = raw.code() ? static_cast<uint32_t>(raw.code())
                             : 0x80000000U | static_cast<uint32_t>(raw.sym());
        ev.release = event.isRelease();
        ev.capsLock = raw.states().test(KeyState::CapsLock);
        ev.timeMs = monotonicMs();

        const KeyStates shortcutMods{KeyState::Ctrl, KeyState::Alt, KeyState::Super,
                                     KeyState::Hyper};
        const auto sym = key.sym();
        if (key.states() & shortcutMods) {
            ev.type = semoe::KeyEvent::Type::Other;
        } else if (key.check(FcitxKey_BackSpace)) {
            ev.type = semoe::KeyEvent::Type::Backspace;
        } else if (key.check(FcitxKey_space)) {
            ev.type = semoe::KeyEvent::Type::Space;
        } else if (sym >= 0x21 && sym <= 0x7E) {
            ev.type = semoe::KeyEvent::Type::Char;
            char32_t ch = static_cast<char32_t>(sym);
            // The layout is defined for Caps Lock off; undo its case flip.
            if (ev.capsLock && charutils::isupper(static_cast<char>(ch))) {
                ch = static_cast<char32_t>(charutils::tolower(static_cast<char>(ch)));
            } else if (ev.capsLock && charutils::islower(static_cast<char>(ch))) {
                ch = static_cast<char32_t>(charutils::toupper(static_cast<char>(ch)));
            }
            ev.ch = ch;
        } else {
            ev.type = semoe::KeyEvent::Type::Other;
        }

        const semoe::Result result = core_.process(ev);
        commit(result);
        updateUI();
        armTimer();
        if (result.consumed) {
            event.filterAndAccept();
        }
    }

    void flush() {
        commit(core_.flush());
        updateUI();
        armTimer();
    }

    void clear() {
        core_.clear();
        updateUI();
        armTimer();
    }

private:
    void commit(const semoe::Result &result) {
        if (!result.commit.empty()) {
            ic_->commitString(result.commit);
        }
    }

    void updateUI() {
        ic_->inputPanel().reset();
        const std::string preedit = core_.preedit();
        if (!preedit.empty()) {
            Text text;
            text.append(preedit, TextFormatFlag::HighLight);
            text.setCursor(static_cast<int>(preedit.size()));
            if (ic_->capabilityFlags().test(CapabilityFlag::Preedit)) {
                ic_->inputPanel().setClientPreedit(text);
            } else {
                ic_->inputPanel().setPreedit(text);
            }
        }
        ic_->updatePreedit();
        ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
    }

    void armTimer() {
        const auto deadline = core_.deadline();
        if (!deadline) {
            if (timer_) {
                timer_->setEnabled(false);
            }
            return;
        }
        const uint64_t usec = *deadline * 1000;
        if (timer_) {
            timer_->setTime(usec);
            timer_->setOneShot();
            return;
        }
        timer_ = engine_->instance()->eventLoop().addTimeEvent(
            CLOCK_MONOTONIC, usec, 1000, [this](EventSourceTime *, uint64_t time) {
                // Do not destroy timer_ here; it is disabled after firing.
                commit(core_.timeout(time / 1000));
                updateUI();
                return true;
            });
    }

    SemoeEngine *engine_;
    InputContext *ic_;
    semoe::Engine core_;
    std::unique_ptr<EventSourceTime> timer_;
};

SemoeEngine::SemoeEngine(Instance *instance)
    : instance_(instance),
      factory_([this](InputContext &ic) { return new SemoeState(this, &ic); }) {
    const std::string path = locateLayout();
    if (path.empty()) {
        throw std::runtime_error("Semoe layout data not found");
    }
    std::string error;
    auto layout = semoe::Layout::loadFile(path, &error);
    if (!layout) {
        throw std::runtime_error("Failed to load Semoe layout: " + error);
    }
    layout_ = std::make_unique<semoe::Layout>(std::move(*layout));

    // Register the per-IC state before reloadConfig() iterates over it.
    instance_->inputContextManager().registerProperty("semoeState", &factory_);
    reloadConfig();
    oldHangulAction_.connect<SimpleAction::Activated>(
        [this](InputContext *ic) { toggleOldHangul(ic); });
    instance_->userInterfaceManager().registerAction("semoe-old-hangul",
                                                     &oldHangulAction_);
}

void SemoeEngine::activate(const InputMethodEntry &, InputContextEvent &event) {
    event.inputContext()->statusArea().addAction(StatusGroup::InputMethod, &oldHangulAction_);
    updateAction(event.inputContext());
}

void SemoeEngine::deactivate(const InputMethodEntry &, InputContextEvent &event) {
    // Keep what was typed when switching input methods away.
    event.inputContext()->propertyFor(&factory_)->flush();
}

void SemoeEngine::keyEvent(const InputMethodEntry &, KeyEvent &keyEvent) {
    keyEvent.inputContext()->propertyFor(&factory_)->keyEvent(keyEvent);
}

void SemoeEngine::reset(const InputMethodEntry &, InputContextEvent &event) {
    auto *state = event.inputContext()->propertyFor(&factory_);
    if (event.type() == EventType::InputContextFocusOut) {
        state->flush();
    } else {
        state->clear();
    }
}

void SemoeEngine::reloadConfig() {
    readAsIni(config_, kConfigFile);
    applyConfig();
}

void SemoeEngine::setConfig(const RawConfig &rawConfig) {
    config_.load(rawConfig, true);
    safeSaveAsIni(config_, kConfigFile);
    applyConfig();
}

void SemoeEngine::applyConfig() {
    instance_->inputContextManager().foreach([this](InputContext *ic) {
        ic->propertyFor(&factory_)->configure();
        return true;
    });
}

std::string SemoeEngine::subModeLabelImpl(const InputMethodEntry &, InputContext &) {
    return *config_.oldHangul ? "옛" : "";
}

void SemoeEngine::toggleOldHangul(InputContext *ic) {
    config_.oldHangul.setValue(!*config_.oldHangul);
    safeSaveAsIni(config_, kConfigFile);
    applyConfig();
    updateAction(ic);
}

void SemoeEngine::updateAction(InputContext *ic) {
    const bool old = *config_.oldHangul;
    oldHangulAction_.setShortText(old ? "옛" : "현");
    oldHangulAction_.setLongText(old ? _("Old Hangul mode") : _("Modern Hangul mode"));
    oldHangulAction_.update(ic);
    ic->updateUserInterface(UserInterfaceComponent::StatusArea);
}

} // namespace fcitx

#ifdef FCITX_ADDON_FACTORY_V2_BACKWARDS
FCITX_ADDON_FACTORY_V2_BACKWARDS(semoe, fcitx::SemoeEngineFactory)
#else
FCITX_ADDON_FACTORY(fcitx::SemoeEngineFactory)
#endif
