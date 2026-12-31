//! Construct schema 1 reports through the TestPipe SDK.
//!
//! Every report owns one native handle. Mutations require exclusive access.
//! Failed assertions are recorded in the report and return `Ok(())`.
//! Errors indicate that the operation itself could not complete.

mod ffi;

use std::ffi::{c_void, CStr, CString};
use std::fmt;
use std::ptr::{self, NonNull};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Outcome {
    Passed,
    Failed,
    Skipped,
    Blocked,
    Timeout,
    Unknown,
}

impl Outcome {
    fn as_str(self) -> &'static str {
        match self {
            Self::Passed => "passed",
            Self::Failed => "failed",
            Self::Skipped => "skipped",
            Self::Blocked => "blocked",
            Self::Timeout => "timeout",
            Self::Unknown => "unknown",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[non_exhaustive]
pub enum Error {
    InvalidInput,
    InvalidState,
    Duplicate,
    Capacity,
    Internal,
    UnsupportedVersion(u32),
    UnknownStatus(i32),
}

impl fmt::Display for Error {
    fn fmt(&self, formatter: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::InvalidInput => formatter.write_str("invalid input to TestPipe"),
            Self::InvalidState => formatter.write_str("operation unavailable in this report state"),
            Self::Duplicate => formatter.write_str("duplicate entry in TestPipe report"),
            Self::Capacity => formatter.write_str("TestPipe capacity exceeded"),
            Self::Internal => formatter.write_str("internal TestPipe error"),
            Self::UnsupportedVersion(version) => {
                write!(formatter, "unsupported TestPipe ABI version {version}")
            }
            Self::UnknownStatus(code) => write!(formatter, "unknown TestPipe status {code}"),
        }
    }
}

impl std::error::Error for Error {}

fn check(status: i32) -> Result<(), Error> {
    match status {
        0 => Ok(()),
        1 => Err(Error::InvalidInput),
        2 => Err(Error::InvalidState),
        3 => Err(Error::Duplicate),
        4 => Err(Error::Capacity),
        5 => Err(Error::Internal),
        code => Err(Error::UnknownStatus(code)),
    }
}

fn c_string(value: &str) -> Result<CString, Error> {
    CString::new(value).map_err(|_| Error::InvalidInput)
}

/// An exclusively owned TestPipe report. It cannot be shared or sent across threads.
pub struct Report {
    handle: NonNull<c_void>,
}

impl Report {
    pub fn new(project: &str) -> Result<Self, Error> {
        // SAFETY: the version query takes no arguments and needs no initialization.
        let version = unsafe { ffi::tp_v1_version() };
        if version != 1 {
            return Err(Error::UnsupportedVersion(version));
        }

        let project = c_string(project)?;
        let mut handle = ptr::null_mut();
        // SAFETY: project lives through the call and handle is writable. On success,
        // ownership transfers here and is released exactly once by Drop.
        check(unsafe { ffi::tp_v1_create(project.as_ptr(), &mut handle) })?;
        Ok(Self {
            handle: NonNull::new(handle).ok_or(Error::Internal)?,
        })
    }

    pub fn context(&mut self, key: &str, value: &str) -> Result<(), Error> {
        let key = c_string(key)?;
        let value = c_string(value)?;
        // SAFETY: self exclusively owns the handle and both strings outlive the call.
        check(unsafe { ffi::tp_v1_context(self.handle.as_ptr(), key.as_ptr(), value.as_ptr()) })
    }

    pub fn campaign(&mut self, name: &str, revision: &str) -> Result<(), Error> {
        let name = c_string(name)?;
        let revision = c_string(revision)?;
        // SAFETY: the handle is exclusively borrowed and strings live through the call.
        check(unsafe { ffi::tp_v1_campaign(self.handle.as_ptr(), name.as_ptr(), revision.as_ptr()) })
    }

    /// Start a result. Evidence and assertions apply to the most recent result.
    pub fn result(
        &mut self,
        target: &str,
        test: &str,
        outcome: Outcome,
        detail: &str,
    ) -> Result<(), Error> {
        let target = c_string(target)?;
        let test = c_string(test)?;
        let outcome = c_string(outcome.as_str())?;
        let detail = c_string(detail)?;
        // SAFETY: the handle is exclusively borrowed and strings live through the call.
        check(unsafe {
            ffi::tp_v1_result(
                self.handle.as_ptr(),
                target.as_ptr(),
                test.as_ptr(),
                outcome.as_ptr(),
                detail.as_ptr(),
            )
        })
    }

    pub fn evidence(&mut self, label: &str, text: &str) -> Result<(), Error> {
        let label = c_string(label)?;
        let text = c_string(text)?;
        // SAFETY: the handle is exclusively borrowed and strings live through the call.
        check(unsafe { ffi::tp_v1_evidence(self.handle.as_ptr(), label.as_ptr(), text.as_ptr()) })
    }

    pub fn assert_true(&mut self, label: &str, condition: bool) -> Result<(), Error> {
        let label = c_string(label)?;
        // SAFETY: self exclusively owns the handle and label outlives the call.
        check(unsafe {
            ffi::tp_v1_assert_true(self.handle.as_ptr(), label.as_ptr(), i32::from(condition))
        })
    }

    pub fn assert_equal(&mut self, label: &str, expected: &str, actual: &str) -> Result<(), Error> {
        let label = c_string(label)?;
        let expected = c_string(expected)?;
        let actual = c_string(actual)?;
        // SAFETY: the handle is exclusively borrowed and strings live through the call.
        check(unsafe {
            ffi::tp_v1_assert_equal(
                self.handle.as_ptr(),
                label.as_ptr(),
                expected.as_ptr(),
                actual.as_ptr(),
            )
        })
    }

    /// Seal the report and copy the JSON into an independent UTF-8 string.
    pub fn finish(&mut self) -> Result<String, Error> {
        let mut json = ptr::null();
        // SAFETY: the handle is live and exclusively borrowed. The out pointer is writable.
        check(unsafe { ffi::tp_v1_finish(self.handle.as_ptr(), &mut json) })?;
        if json.is_null() {
            return Err(Error::Internal);
        }
        // SAFETY: finish returns a NUL-terminated string valid until the report is destroyed.
        let text = unsafe { CStr::from_ptr(json) };
        text.to_str().map(str::to_owned).map_err(|_| Error::Internal)
    }
}

impl Drop for Report {
    fn drop(&mut self) {
        // SAFETY: only new can construct a Report. Neither cloning nor raw access is exposed.
        unsafe { ffi::tp_v1_destroy(self.handle.as_ptr()) }
    }
}
