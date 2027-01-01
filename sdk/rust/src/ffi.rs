//! Private C declarations for the versioned TestPipe API.

use std::ffi::{c_char, c_void};

extern "C" {
    pub fn tp_v1_version() -> u32;
    pub fn tp_v1_create(project: *const c_char, out: *mut *mut c_void) -> i32;
    pub fn tp_v1_destroy(report: *mut c_void);

    pub fn tp_v1_context(
        report: *mut c_void,
        key: *const c_char,
        value: *const c_char,
    ) -> i32;
    pub fn tp_v1_campaign(
        report: *mut c_void,
        name: *const c_char,
        revision: *const c_char,
    ) -> i32;
    pub fn tp_v1_result(
        report: *mut c_void,
        target: *const c_char,
        test: *const c_char,
        outcome: *const c_char,
        detail: *const c_char,
    ) -> i32;
    pub fn tp_v1_evidence(
        report: *mut c_void,
        label: *const c_char,
        text: *const c_char,
    ) -> i32;
    pub fn tp_v1_assert_true(
        report: *mut c_void,
        label: *const c_char,
        condition: i32,
    ) -> i32;
    pub fn tp_v1_assert_equal(
        report: *mut c_void,
        label: *const c_char,
        expected: *const c_char,
        actual: *const c_char,
    ) -> i32;
    pub fn tp_v1_finish(report: *mut c_void, out_json: *mut *const c_char) -> i32;
}
