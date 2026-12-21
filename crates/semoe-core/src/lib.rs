// SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
// SPDX-License-Identifier: MIT

//! The Semoe (세벌식 모아치기 e) keyboard engine, independent of fcitx5.
//!
//! The engine takes key presses and releases with explicit timestamps and
//! returns text to commit and a preedit, so it can be tested
//! deterministically. Layout behaviour comes from `semoe.layout`
//! (docs/DATA_FORMAT.md), never from tables in code.

pub mod engine;
pub mod jamo;
pub mod layout;

pub use engine::{Engine, InputStyle, KeyEvent, KeyKind, Options, Outcome};
pub use layout::Layout;

#[cfg(test)]
mod engine_tests;

/// The layout shipped in `data/`, for tests.
#[cfg(test)]
pub(crate) fn test_layout() -> std::sync::Arc<Layout> {
    let path = concat!(env!("CARGO_MANIFEST_DIR"), "/../../data/semoe.layout");
    std::sync::Arc::new(Layout::load_file(path).expect("data/semoe.layout loads"))
}
