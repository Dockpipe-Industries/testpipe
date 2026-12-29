// Package testpipe writes schema 1 reports without executing project code.
package testpipe

import (
	"encoding/json"
	"io"
)

type Outcome string

const (
	Passed  Outcome = "passed"
	Failed  Outcome = "failed"
	Skipped Outcome = "skipped"
	Blocked Outcome = "blocked"
	Timeout Outcome = "timeout"
	Unknown Outcome = "unknown"
)

type Evidence struct {
	Label string `json:"label"`
	Text  string `json:"text"`
}

type Result struct {
	Target   string     `json:"target"`
	Test     string     `json:"test"`
	Outcome  Outcome    `json:"outcome"`
	Evidence []Evidence `json:"evidence"`
}

type report struct {
	Schema  int      `json:"schema"`
	Project string   `json:"project"`
	Results []Result `json:"results"`
}

func Write(output io.Writer, project string, results []Result) error {
	rows := make([]Result, len(results))
	for index, row := range results {
		if row.Evidence == nil {
			row.Evidence = []Evidence{}
		}
		rows[index] = row
	}
	return json.NewEncoder(output).Encode(report{1, project, rows})
}
