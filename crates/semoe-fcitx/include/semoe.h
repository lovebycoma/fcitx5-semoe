/*
 * SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
 * SPDX-License-Identifier: MIT
 *
 * C ABI of the Semoe engine (crates/semoe-fcitx). Strings are UTF-8.
 * Pointers returned as `const char *` belong to the engine and stay valid
 * until the next call on the same engine.
 */
#ifndef SEMOE_H
#define SEMOE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SemoeLayout SemoeLayout;
typedef struct SemoeEngine SemoeEngine;

enum {
    SEMOE_STYLE_CHORD = 0,      /* 한 번에 모아치기 */
    SEMOE_STYLE_SEQUENTIAL = 1, /* 이어치기 & 중종성 모아치기 */
};

enum {
    SEMOE_KEY_CHAR =
        0, /* printable ASCII in `ch`, as typed with Caps Lock off */
    SEMOE_KEY_SPACE = 1,
    SEMOE_KEY_BACKSPACE = 2,
    SEMOE_KEY_OTHER = 3, /* ends composition and goes to the application */
};

typedef struct {
    uint32_t style;
    uint32_t chord_timeout_ms;
    bool abbreviations;
    bool chord_aliases; /* chord style: "/" doubles as the vowel shift */
} SemoeOptions;

typedef struct {
    uint32_t kind;
    uint32_t ch;
    uint32_t code; /* physical key id, pairs a press with its release */
    bool release;
    bool caps_lock;
    uint64_t time_ms;
} SemoeKeyEvent;

typedef struct {
    bool consumed;      /* the application must not see the key */
    const char *commit; /* text to commit first, "" for none */
} SemoeOutcome;

/* Returns NULL on failure and, if `error` is not NULL, a message to free
 * with semoe_string_free(). */
SemoeLayout *semoe_layout_load(const char *path, char **error);
void semoe_layout_free(SemoeLayout *layout);
void semoe_string_free(char *string);

/* The engine keeps its own reference to the layout. */
SemoeEngine *semoe_engine_new(const SemoeLayout *layout, SemoeOptions options);
void semoe_engine_free(SemoeEngine *engine);

SemoeOutcome semoe_engine_process(SemoeEngine *engine,
                                  const SemoeKeyEvent *event);
/* Call at the deadline (monotonic ms) reported by semoe_engine_deadline(). */
SemoeOutcome semoe_engine_timeout(SemoeEngine *engine, uint64_t now_ms);
/* Commit everything pending. */
SemoeOutcome semoe_engine_flush(SemoeEngine *engine);
/* Drop everything pending. */
void semoe_engine_clear(SemoeEngine *engine);

const char *semoe_engine_preedit(SemoeEngine *engine);
bool semoe_engine_deadline(const SemoeEngine *engine, uint64_t *deadline_ms);
void semoe_engine_set_options(SemoeEngine *engine, SemoeOptions options);
void semoe_engine_set_old_hangul(SemoeEngine *engine, bool enabled);

#ifdef __cplusplus
}
#endif

#endif
