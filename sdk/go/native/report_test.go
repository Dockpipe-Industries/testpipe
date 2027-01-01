//go:build cgo && testpipe_sdk

package native_test

import (
	"encoding/json"
	"errors"
	"testing"

	"github.com/Dockpipe-Industries/testpipe/sdk/go"
	"github.com/Dockpipe-Industries/testpipe/sdk/go/native"
)

func TestInvalidInput(t *testing.T) {
	for _, project := range []string{"", "bad\x00name", "\xff"} {
		report, err := native.New(project)
		if report != nil {
			report.Close()
			t.Fatalf("accepted invalid project %q", project)
		}
		if !errors.Is(err, native.ErrInvalidInput) {
			t.Fatalf("invalid project %q: %v", project, err)
		}
	}
}

func TestReportLifetime(t *testing.T) {
	report, err := native.New("Thermal")
	if err != nil {
		t.Fatal(err)
	}
	defer report.Close()

	if err := report.Context("os", "a\x00b"); !errors.Is(err, native.ErrInvalidInput) {
		t.Fatalf("embedded NUL: %v", err)
	}
	if err := report.Evidence("log", "early"); !errors.Is(err, native.ErrInvalidState) {
		t.Fatalf("evidence before result: %v", err)
	}
	if err := report.Result("cpu", "freeze", testpipe.Passed, ""); err != nil {
		t.Fatal(err)
	}
	if err := report.Result("cpu", "freeze", testpipe.Skipped, ""); !errors.Is(err, native.ErrDuplicate) {
		t.Fatalf("duplicate: %v", err)
	}
	if err := report.AssertTrue("cold", false); err != nil {
		t.Fatal(err)
	}

	text, err := report.Finish()
	if err != nil {
		t.Fatal(err)
	}
	if again, err := report.Finish(); err != nil || again != text {
		t.Fatalf("repeated finish: %q, %v", again, err)
	}
	if err := report.Evidence("log", "late"); !errors.Is(err, native.ErrInvalidState) {
		t.Fatalf("write after finish: %v", err)
	}

	alias := *report
	if err := alias.Close(); err != nil {
		t.Fatal(err)
	}
	if _, err := report.Finish(); !errors.Is(err, native.ErrInvalidState) {
		t.Fatalf("finish after close: %v", err)
	}
	var decoded struct {
		Results []testpipe.Result
	}
	if err := json.Unmarshal([]byte(text), &decoded); err != nil {
		t.Fatal(err)
	}
	if len(decoded.Results) != 1 || decoded.Results[0].Outcome != testpipe.Failed {
		t.Fatalf("unexpected results: %v", decoded.Results)
	}
}
