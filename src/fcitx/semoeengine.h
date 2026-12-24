/*
 * SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
 * SPDX-License-Identifier: MIT
 */
#ifndef FCITX5_SEMOE_SEMOEENGINE_H
#define FCITX5_SEMOE_SEMOEENGINE_H

#include "semoe.h"

#include <fcitx-config/configuration.h>
#include <fcitx-config/enum.h>
#include <fcitx-config/iniparser.h>
#include <fcitx-config/option.h>
#include <fcitx-utils/i18n.h>
#include <fcitx-utils/key.h>
#include <fcitx/action.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>

#include <memory>

namespace fcitx {

enum class SemoeInputStyle { Chord, Sequential };

FCITX_CONFIG_ENUM_NAME_WITH_I18N(SemoeInputStyle,
                                 N_("Chord (한 번에 모아치기)"),
                                 N_("Sequential (이어치기 & 중종성 모아치기)"));

FCITX_CONFIGURATION(
    SemoeConfig,
    OptionWithAnnotation<SemoeInputStyle, SemoeInputStyleI18NAnnotation>
        inputStyle{this, "InputStyle", _("Input style"),
                   SemoeInputStyle::Chord};
    Option<int, IntConstrain> chordTimeout{this, "ChordTimeout",
                                           _("Chord timeout (ms)"), 40,
                                           IntConstrain(10, 300)};
    Option<bool> abbreviations{this, "Abbreviations", _("Abbreviations"), true};
    Option<bool> slashVowelShift{
        this, "SlashVowelShift",
        _("Use / as a second vowel shift in chords (chord style only)"), false};
    KeyListOption oldHangulToggleKey{
        this,
        "OldHangulToggleKey",
        _("Old Hangul mode toggle key"),
        {Key(FcitxKey_Scroll_Lock)},
        KeyListConstrain(KeyConstrainFlag::AllowModifierLess)};
    Option<bool> oldHangul{this, "OldHangul", _("Old Hangul mode"), false};);

class SemoeState;

class SemoeEngine final : public InputMethodEngineV2 {
public:
    explicit SemoeEngine(Instance *instance);

    void activate(const InputMethodEntry &entry,
                  InputContextEvent &event) override;
    void deactivate(const InputMethodEntry &entry,
                    InputContextEvent &event) override;
    void keyEvent(const InputMethodEntry &entry, KeyEvent &keyEvent) override;
    void reset(const InputMethodEntry &entry,
               InputContextEvent &event) override;

    void reloadConfig() override;
    const Configuration *getConfig() const override { return &config_; }
    void setConfig(const RawConfig &rawConfig) override;

    std::string subModeLabelImpl(const InputMethodEntry &,
                                 InputContext &) override;

    Instance *instance() const { return instance_; }
    const SemoeConfig &config() const { return config_; }
    const ::SemoeLayout *layout() const { return layout_.get(); }

    void toggleOldHangul(InputContext *ic);

private:
    void applyConfig();
    void updateAction(InputContext *ic);

    Instance *instance_;
    SemoeConfig config_;
    struct LayoutDeleter {
        void operator()(::SemoeLayout *layout) const {
            semoe_layout_free(layout);
        }
    };
    std::unique_ptr<::SemoeLayout, LayoutDeleter> layout_;
    FactoryFor<SemoeState> factory_;
    SimpleAction oldHangulAction_;
};

class SemoeEngineFactory : public AddonFactory {
public:
    AddonInstance *create(AddonManager *manager) override {
        registerDomain("fcitx5-semoe", FCITX_INSTALL_LOCALEDIR);
        return new SemoeEngine(manager->instance());
    }
};

} // namespace fcitx

#endif
