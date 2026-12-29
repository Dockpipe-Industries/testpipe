package main

import (
	"log"
	"os"

	"github.com/Dockpipe-Industries/testpipe/sdk/go"
)

func main() {
	result := testpipe.Result{
		Target:   "local",
		Test:     "freeze",
		Outcome:  testpipe.Passed,
		Evidence: []testpipe.Evidence{{Label: "output", Text: "0 C"}},
	}
	if err := testpipe.Write(os.Stdout, "Thermal", []testpipe.Result{result}); err != nil {
		log.Fatal(err)
	}
}
