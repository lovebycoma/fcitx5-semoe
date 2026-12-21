/*
 * SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef SEMOE_TEST_CHECK_H
#define SEMOE_TEST_CHECK_H

#include <iostream>
#include <sstream>

#include <cstdio>
#include <string>

inline int g_failures = 0;

template <typename T>
const T &printable(const T &value) {
    return value;
}
inline std::string printable(char32_t value) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "U+%04X", unsigned(value));
    return buf;
}

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed\n";    \
            ++g_failures;                                                                 \
        }                                                                                 \
    } while (0)

#define CHECK_EQ(a, b)                                                                    \
    do {                                                                                  \
        const auto &va_ = (a);                                                            \
        const auto &vb_ = (b);                                                            \
        if (!(va_ == vb_)) {                                                              \
            std::ostringstream os_;                                                       \
            os_ << __FILE__ << ":" << __LINE__ << ": " #a " == " #b " failed: \"" << printable(va_)\
                << "\" vs \"" << printable(vb_) << "\"\n";                                           \
            std::cerr << os_.str();                                                       \
            ++g_failures;                                                                 \
        }                                                                                 \
    } while (0)

inline int testResult() {
    if (g_failures) {
        std::cerr << g_failures << " check(s) failed\n";
        return 1;
    }
    return 0;
}

#endif
