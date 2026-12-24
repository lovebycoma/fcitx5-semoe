// SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
// SPDX-License-Identifier: MIT

//! C ABI used by the fcitx5 addon; see `include/semoe.h`.
//!
//! Every exported function catches panics so that none crosses into C++.

use std::ffi::{c_char, CStr, CString};
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::ptr;
use std::sync::Arc;

use semoe_core::{Engine, InputStyle, KeyEvent, KeyKind, Layout, Options, Outcome};

pub struct SemoeLayout(Arc<Layout>);

pub struct SemoeEngine {
    engine: Engine,
    commit: CString,
    preedit: CString,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SemoeOptions {
    pub style: u32,
    pub chord_timeout_ms: u32,
    pub abbreviations: bool,
    pub chord_aliases: bool,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SemoeKeyEvent {
    pub kind: u32,
    pub ch: u32,
    pub code: u32,
    pub release: bool,
    pub caps_lock: bool,
    pub time_ms: u64,
}

#[repr(C)]
pub struct SemoeOutcome {
    pub consumed: bool,
    pub commit: *const c_char,
}

const STYLE_SEQUENTIAL: u32 = 1;
const KEY_CHAR: u32 = 0;
const KEY_SPACE: u32 = 1;
const KEY_BACKSPACE: u32 = 2;

static EMPTY: &[u8] = b"\0";

fn guard<T>(fallback: T, f: impl FnOnce() -> T) -> T {
    catch_unwind(AssertUnwindSafe(f)).unwrap_or(fallback)
}

fn c_string(text: &str) -> CString {
    CString::new(text.replace('\0', "")).unwrap_or_default()
}

fn options(o: SemoeOptions) -> Options {
    Options {
        style: if o.style == STYLE_SEQUENTIAL { InputStyle::Sequential } else { InputStyle::Chord },
        chord_timeout_ms: o.chord_timeout_ms,
        abbreviations: o.abbreviations,
        chord_aliases: o.chord_aliases,
    }
}

fn key_event(e: &SemoeKeyEvent) -> KeyEvent {
    let kind = match e.kind {
        KEY_CHAR => char::from_u32(e.ch).map_or(KeyKind::Other, KeyKind::Char),
        KEY_SPACE => KeyKind::Space,
        KEY_BACKSPACE => KeyKind::Backspace,
        _ => KeyKind::Other,
    };
    KeyEvent { kind, code: e.code, release: e.release, caps_lock: e.caps_lock, time_ms: e.time_ms }
}

fn empty_outcome() -> SemoeOutcome {
    SemoeOutcome { consumed: false, commit: EMPTY.as_ptr().cast() }
}

impl SemoeEngine {
    fn outcome(&mut self, outcome: Outcome) -> SemoeOutcome {
        self.commit = c_string(&outcome.commit);
        SemoeOutcome { consumed: outcome.consumed, commit: self.commit.as_ptr() }
    }
}

/// # Safety
/// `path` must be a NUL-terminated string; `error` must be null or writable.
#[no_mangle]
pub unsafe extern "C" fn semoe_layout_load(
    path: *const c_char,
    error: *mut *mut c_char,
) -> *mut SemoeLayout {
    guard(ptr::null_mut(), || {
        let result = if path.is_null() {
            Err("no layout path".to_string())
        } else {
            let path = CStr::from_ptr(path).to_string_lossy().into_owned();
            Layout::load_file(path)
        };
        match result {
            Ok(layout) => Box::into_raw(Box::new(SemoeLayout(Arc::new(layout)))),
            Err(message) => {
                if !error.is_null() {
                    *error = c_string(&message).into_raw();
                }
                ptr::null_mut()
            }
        }
    })
}

/// # Safety
/// `layout` must come from `semoe_layout_load` and not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn semoe_layout_free(layout: *mut SemoeLayout) {
    guard((), || {
        if !layout.is_null() {
            drop(Box::from_raw(layout));
        }
    })
}

/// # Safety
/// `string` must come from this library and not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn semoe_string_free(string: *mut c_char) {
    guard((), || {
        if !string.is_null() {
            drop(CString::from_raw(string));
        }
    })
}

/// # Safety
/// `layout` must be a live layout.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_new(
    layout: *const SemoeLayout,
    opts: SemoeOptions,
) -> *mut SemoeEngine {
    guard(ptr::null_mut(), || {
        let Some(layout) = layout.as_ref() else {
            return ptr::null_mut();
        };
        Box::into_raw(Box::new(SemoeEngine {
            engine: Engine::new(Arc::clone(&layout.0), options(opts)),
            commit: CString::default(),
            preedit: CString::default(),
        }))
    })
}

/// # Safety
/// `engine` must come from `semoe_engine_new` and not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_free(engine: *mut SemoeEngine) {
    guard((), || {
        if !engine.is_null() {
            drop(Box::from_raw(engine));
        }
    })
}

/// # Safety
/// `engine` must be live and `event` must point to a valid event.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_process(
    engine: *mut SemoeEngine,
    event: *const SemoeKeyEvent,
) -> SemoeOutcome {
    guard(empty_outcome(), || match (engine.as_mut(), event.as_ref()) {
        (Some(engine), Some(event)) => {
            let outcome = engine.engine.process(&key_event(event));
            engine.outcome(outcome)
        }
        _ => empty_outcome(),
    })
}

/// # Safety
/// `engine` must be live.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_timeout(
    engine: *mut SemoeEngine,
    now_ms: u64,
) -> SemoeOutcome {
    guard(empty_outcome(), || match engine.as_mut() {
        Some(engine) => {
            let outcome = engine.engine.timeout(now_ms);
            engine.outcome(outcome)
        }
        None => empty_outcome(),
    })
}

/// # Safety
/// `engine` must be live.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_flush(engine: *mut SemoeEngine) -> SemoeOutcome {
    guard(empty_outcome(), || match engine.as_mut() {
        Some(engine) => {
            let outcome = engine.engine.flush();
            engine.outcome(outcome)
        }
        None => empty_outcome(),
    })
}

/// # Safety
/// `engine` must be live.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_clear(engine: *mut SemoeEngine) {
    guard((), || {
        if let Some(engine) = engine.as_mut() {
            engine.engine.clear();
        }
    })
}

/// # Safety
/// `engine` must be live.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_preedit(engine: *mut SemoeEngine) -> *const c_char {
    guard(EMPTY.as_ptr().cast(), || match engine.as_mut() {
        Some(engine) => {
            engine.preedit = c_string(&engine.engine.preedit());
            engine.preedit.as_ptr()
        }
        None => EMPTY.as_ptr().cast(),
    })
}

/// # Safety
/// `engine` must be live and `deadline_ms` writable or null.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_deadline(
    engine: *const SemoeEngine,
    deadline_ms: *mut u64,
) -> bool {
    guard(false, || {
        let Some(deadline) = engine.as_ref().and_then(|e| e.engine.deadline()) else {
            return false;
        };
        if !deadline_ms.is_null() {
            *deadline_ms = deadline;
        }
        true
    })
}

/// # Safety
/// `engine` must be live.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_set_options(engine: *mut SemoeEngine, opts: SemoeOptions) {
    guard((), || {
        if let Some(engine) = engine.as_mut() {
            engine.engine.set_options(options(opts));
        }
    })
}

/// # Safety
/// `engine` must be live.
#[no_mangle]
pub unsafe extern "C" fn semoe_engine_set_old_hangul(engine: *mut SemoeEngine, enabled: bool) {
    guard((), || {
        if let Some(engine) = engine.as_mut() {
            engine.engine.set_old_hangul(enabled);
        }
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn round_trip_through_the_c_abi() {
        unsafe {
            let path =
                CString::new(concat!(env!("CARGO_MANIFEST_DIR"), "/../../data/semoe.layout"))
                    .unwrap();
            let layout = semoe_layout_load(path.as_ptr(), ptr::null_mut());
            assert!(!layout.is_null());
            let opts = SemoeOptions {
                style: 0,
                chord_timeout_ms: 40,
                abbreviations: true,
                chord_aliases: false,
            };
            let engine = semoe_engine_new(layout, opts);
            semoe_layout_free(layout); // the engine keeps its own reference

            let key = |c: char, release: bool| SemoeKeyEvent {
                kind: KEY_CHAR,
                ch: c as u32,
                code: c as u32,
                release,
                caps_lock: false,
                time_ms: 0,
            };
            assert!(semoe_engine_process(engine, &key('k', false)).consumed);
            assert!(semoe_engine_process(engine, &key('f', false)).consumed);
            assert_eq!(CStr::from_ptr(semoe_engine_preedit(engine)).to_str().unwrap(), "가");
            let mut deadline = 0;
            assert!(semoe_engine_deadline(engine, &mut deadline));
            assert_eq!(deadline, 40);
            semoe_engine_process(engine, &key('k', true));
            let out = semoe_engine_process(engine, &key('f', true));
            assert_eq!(CStr::from_ptr(out.commit).to_str().unwrap(), "가");
            semoe_engine_free(engine);
        }
    }

    #[test]
    fn load_error_is_reported() {
        unsafe {
            let path = CString::new("/nonexistent/semoe.layout").unwrap();
            let mut error = ptr::null_mut();
            assert!(semoe_layout_load(path.as_ptr(), &mut error).is_null());
            assert!(!error.is_null());
            semoe_string_free(error);
        }
    }
}
