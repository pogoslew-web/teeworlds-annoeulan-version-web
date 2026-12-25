package main

import (
	"os/exec"
	"runtime"
	"syscall"
)

// startTied lance le serveur de jeu et le lie à ce programme (Linux : pour les essais).
func startTied(c *exec.Cmd) error {
	runtime.LockOSThread() // le lien suit le fil qui a lancé le jeu
	c.SysProcAttr = &syscall.SysProcAttr{Pdeathsig: syscall.SIGKILL}
	return c.Start()
}
