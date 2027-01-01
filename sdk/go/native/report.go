//go:build cgo && testpipe_sdk

// Package native builds TestPipe reports using the version 1 C ABI.
// Close reports when done, including when an operation fails. A failed
// assertion updates the active result and returns nil.
package native

// #include <testpipe.h>
import "C"

import (
	"errors"
	"fmt"
	"strings"
	"sync"
	"unicode/utf8"
	"unsafe"

	"github.com/Dockpipe-Industries/testpipe/sdk/go"
)

// Status is the native error code. New codes retain their numeric value.
type Status int32

const (
	ErrInvalidInput Status = 1
	ErrInvalidState Status = 2
	ErrDuplicate    Status = 3
	ErrCapacity     Status = 4
	ErrInternal     Status = 5
)

var ErrUnsupportedVersion = errors.New("unsupported TestPipe ABI version")

func (s Status) Error() string {
	switch s {
	case ErrInvalidInput:
		return "invalid input to TestPipe"
	case ErrInvalidState:
		return "operation unavailable in this report state"
	case ErrDuplicate:
		return "duplicate entry in TestPipe report"
	case ErrCapacity:
		return "TestPipe capacity exceeded"
	case ErrInternal:
		return "internal TestPipe error"
	default:
		return fmt.Sprintf("unknown TestPipe status %d", s)
	}
}

func check(code C.int32_t) error {
	if code == 0 {
		return nil
	}
	return Status(code)
}

func valid(values ...string) bool {
	for _, value := range values {
		if !utf8.ValidString(value) || strings.IndexByte(value, 0) >= 0 {
			return false
		}
	}
	return true
}

// The ABI reads each input only during the call. cgo pins these byte-only
// buffers for that duration. Every caller validates the input before use.
func cString(value string) *C.char {
	return (*C.char)(unsafe.Pointer(unsafe.StringData(value + "\x00")))
}

// Report refers to one SDK report. Copies share ownership and closing one
// invalidates them all. Keep result, evidence and assertions in sequence.
type Report struct {
	owner *reportHandle
}

type reportHandle struct {
	mu  sync.Mutex
	ptr *C.tp_report
}

// New creates a report. The caller must Close it.
func New(project string) (*Report, error) {
	if !valid(project) {
		return nil, ErrInvalidInput
	}
	if version := C.tp_v1_version(); version != 1 {
		return nil, fmt.Errorf("%w: %d", ErrUnsupportedVersion, version)
	}

	var ptr *C.tp_report
	if err := check(C.tp_v1_create(cString(project), &ptr)); err != nil {
		return nil, err
	}
	if ptr == nil {
		return nil, ErrInternal
	}
	return &Report{owner: &reportHandle{ptr: ptr}}, nil
}

// Close releases the native handle. Calling it again is safe.
func (r *Report) Close() error {
	if r == nil || r.owner == nil {
		return nil
	}
	r.owner.mu.Lock()
	defer r.owner.mu.Unlock()
	if r.owner.ptr != nil {
		C.tp_v1_destroy(r.owner.ptr)
		r.owner.ptr = nil
	}
	return nil
}

func (r *Report) withHandle(call func(*C.tp_report) error) error {
	if r == nil || r.owner == nil {
		return ErrInvalidState
	}
	r.owner.mu.Lock()
	defer r.owner.mu.Unlock()
	if r.owner.ptr == nil {
		return ErrInvalidState
	}
	return call(r.owner.ptr)
}

// Context adds a report context entry.
func (r *Report) Context(key, value string) error {
	if !valid(key, value) {
		return ErrInvalidInput
	}
	return r.withHandle(func(ptr *C.tp_report) error {
		return check(C.tp_v1_context(ptr, cString(key), cString(value)))
	})
}

// Campaign records the campaign name and revision.
func (r *Report) Campaign(name, revision string) error {
	if !valid(name, revision) {
		return ErrInvalidInput
	}
	return r.withHandle(func(ptr *C.tp_report) error {
		return check(C.tp_v1_campaign(ptr, cString(name), cString(revision)))
	})
}

// Result starts the current result, using the existing Go reporter's outcome type.
func (r *Report) Result(target, test string, outcome testpipe.Outcome, detail string) error {
	if !valid(target, test, string(outcome), detail) {
		return ErrInvalidInput
	}
	return r.withHandle(func(ptr *C.tp_report) error {
		return check(C.tp_v1_result(ptr, cString(target), cString(test), cString(string(outcome)), cString(detail)))
	})
}

// Evidence appends a text attachment to the current result.
func (r *Report) Evidence(label, text string) error {
	if !valid(label, text) {
		return ErrInvalidInput
	}
	return r.withHandle(func(ptr *C.tp_report) error {
		return check(C.tp_v1_evidence(ptr, cString(label), cString(text)))
	})
}

// AssertTrue marks the current result failed when condition is false.
func (r *Report) AssertTrue(label string, condition bool) error {
	if !valid(label) {
		return ErrInvalidInput
	}
	var value C.int32_t
	if condition {
		value = 1
	}
	return r.withHandle(func(ptr *C.tp_report) error {
		return check(C.tp_v1_assert_true(ptr, cString(label), value))
	})
}

// AssertEqual compares two strings and records a mismatch in the current result.
func (r *Report) AssertEqual(label, expected, actual string) error {
	if !valid(label, expected, actual) {
		return ErrInvalidInput
	}
	return r.withHandle(func(ptr *C.tp_report) error {
		return check(C.tp_v1_assert_equal(ptr, cString(label), cString(expected), cString(actual)))
	})
}

// Finish seals the report and returns a copy of its JSON that survives Close.
func (r *Report) Finish() (string, error) {
	var json string
	err := r.withHandle(func(ptr *C.tp_report) error {
		var borrowed *C.char
		if err := check(C.tp_v1_finish(ptr, &borrowed)); err != nil {
			return err
		}
		if borrowed == nil {
			return ErrInternal
		}
		json = C.GoString(borrowed)
		if !utf8.ValidString(json) {
			return ErrInternal
		}
		return nil
	})
	if err != nil {
		return "", err
	}
	return json, nil
}
