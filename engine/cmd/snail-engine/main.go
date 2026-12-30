// Command snail-engine is the local audio and Deezer engine for the Snail Qt
// frontend. It speaks newline-delimited JSON over stdin/stdout only; all
// diagnostics go to stderr. It opens no sockets.
package main

import (
	"flag"
	"fmt"
	"log"
	"os"

	"snail/engine/internal/engine"
)

func main() {
	showVersion := flag.Bool("version", false, "print engine version and exit")
	flag.Parse()
	if *showVersion {
		fmt.Printf("snail-engine %s\n", engine.Version)
		return
	}
	// Never write diagnostics to stdout: it carries protocol frames only.
	logger := log.New(os.Stderr, "snail-engine ", log.LstdFlags|log.Lmsgprefix)
	srv, err := engine.NewServer(os.Stdout, logger)
	if err != nil {
		logger.Printf("fatal: %v", err)
		os.Exit(2)
	}
	srv.Serve(os.Stdin)
}
