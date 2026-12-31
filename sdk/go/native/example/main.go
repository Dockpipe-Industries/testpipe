//go:build cgo && testpipe_sdk

package main

import (
	"fmt"
	"log"

	"github.com/Dockpipe-Industries/testpipe/sdk/go"
	"github.com/Dockpipe-Industries/testpipe/sdk/go/native"
)

func run() error {
	report, err := native.New("Thermal Ω")
	if err != nil {
		return err
	}
	defer report.Close()

	if err := report.Context("os", "local"); err != nil {
		return err
	}
	if err := report.Campaign("Smoke", "rev-1"); err != nil {
		return err
	}
	if err := report.Result("cpu", "freeze", testpipe.Passed, ""); err != nil {
		return err
	}
	if err := report.Evidence("log", "0 °C"); err != nil {
		return err
	}
	if err := report.AssertTrue("cold", true); err != nil {
		return err
	}
	if err := report.Result("cpu", "boil", testpipe.Passed, ""); err != nil {
		return err
	}
	if err := report.AssertEqual("degrees", "100", "99"); err != nil {
		return err
	}
	json, err := report.Finish()
	if err != nil {
		return err
	}
	_, err = fmt.Print(json)
	return err
}

func main() {
	if err := run(); err != nil {
		log.Fatal(err)
	}
}
