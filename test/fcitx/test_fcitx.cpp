/*
 * SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
 * SPDX-License-Identifier: MIT
 *
 * Drives the real addon through Fcitx's test frontend, including key
 * release events.
 */
#include "testfrontend_public.h"

#include <fcitx-utils/eventdispatcher.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/macros.h>
#include <fcitx-utils/testing.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/instance.h>

using namespace fcitx;

namespace {

struct Session {
    AddonInstance *frontend;
    ICUUID uuid;

    bool send(const char *key, bool release = false) const {
        return frontend->call<ITestFrontend::sendKeyEvent>(uuid, Key(key), release);
    }
    void tap(const char *key) const {
        send(key);
        send(key, true);
    }
    void expect(const char *text) const {
        frontend->call<ITestFrontend::pushCommitExpectation>(text);
    }
};

void run(Instance *instance) {
    FCITX_ASSERT(instance->addonManager().addon("semoe", true));
    auto group = instance->inputMethodManager().currentGroup();
    group.inputMethodList().clear();
    group.inputMethodList().push_back(InputMethodGroupItem("keyboard-us"));
    group.inputMethodList().push_back(InputMethodGroupItem("semoe"));
    group.setDefaultInputMethod("");
    instance->inputMethodManager().setGroup(group);

    auto *frontend = instance->addonManager().addon("testfrontend");
    FCITX_ASSERT(frontend) << "fcitx5's testfrontend addon is not installed";
    Session s{frontend, frontend->call<ITestFrontend::createInputContext>("testapp")};
    auto *ic = instance->inputContextManager().findByUUID(s.uuid);
    s.send("Control+space");
    FCITX_ASSERT(instance->inputMethod(ic) == "semoe");

    // Chord: ㄱ + ㅏ + ㄴ pressed together, released together.
    s.expect("간");
    FCITX_ASSERT(s.send("s"));
    FCITX_ASSERT(s.send("k"));
    FCITX_ASSERT(s.send("f"));
    FCITX_ASSERT(s.send("k", true));
    FCITX_ASSERT(s.send("s", true));
    FCITX_ASSERT(s.send("f", true));

    // A Shift press alone is not consumed and does not break the chord.
    s.expect("…");
    FCITX_ASSERT(!s.send("Shift_L"));
    FCITX_ASSERT(s.send("M"));
    FCITX_ASSERT(s.send("M", true));
    FCITX_ASSERT(!s.send("Shift_L", true));

    // A jamo after the pending "…" commits it first, then the abbreviation:
    // initial ㄱ + final ㄱ = 국가.
    s.expect("국가");
    s.send("k");
    s.send("x");
    s.send("k", true);
    s.send("x", true);

    // Deferred space: ㄱ ㅏ Space ㅇ → "강 ".
    s.expect("강 ");
    s.send("k");
    s.send("f");
    FCITX_ASSERT(s.send("space"));
    s.send("a");
    s.send("k", true);
    s.send("f", true);
    s.send("space", true);
    s.send("a", true);

    // A shortcut ends composition and is passed to the application.
    s.expect("가");
    s.send("k");
    s.send("f");
    FCITX_ASSERT(!s.send("Control+c"));
    s.send("k", true);
    s.send("f", true);

    // Unrelated releases (keys we never consumed) are not swallowed.
    FCITX_ASSERT(!s.send("Return", true));

    instance->deactivate();
}

} // namespace

int main() {
#if __has_include(<fcitx-utils/standardpaths.h>)
    setupTestingEnvironmentPath(TESTING_BINARY_DIR, {"bin"}, {TESTING_DATA_DIR});
#else
    // fcitx5 < 5.1.13 (Ubuntu 24.04, Debian 13, OpenBSD)
    setupTestingEnvironment(TESTING_BINARY_DIR, {"bin"}, {TESTING_DATA_DIR});
#endif
    char arg0[] = "test-fcitx";
    char arg1[] = "--disable=all";
    char arg2[] = "--enable=testim,testfrontend,semoe";
    char *argv[] = {arg0, arg1, arg2};
    Log::setLogRule("default=5");
    Instance instance(FCITX_ARRAY_SIZE(argv), argv);
    instance.addonManager().registerDefaultLoader(nullptr);
    // Instance::eventDispatcher() is newer than fcitx5 5.1.7 (Ubuntu 24.04).
    EventDispatcher dispatcher;
    dispatcher.attach(&instance.eventLoop());
    dispatcher.schedule([&instance]() { run(&instance); });
    dispatcher.schedule([&instance]() { instance.exit(); });
    instance.exec();
    return 0;
}
