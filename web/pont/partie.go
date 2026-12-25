package main

import (
	"errors"
	"fmt"
	"net"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

// Une partie lancée par le Panneau LAN : « Teeworlds-Web.exe -port 8303 -partie annoeulan_x.cfg ».
// Ce programme ouvre la page sur le port TCP et le serveur de jeu sur le port UDP du même numéro : l'adresse
// que le panneau affiche s'ouvre telle quelle dans un navigateur. Les deux s'arrêtent ensemble.

func gameServer() string {
	n := "teeworlds_partie"
	if runtime.GOOS == "windows" {
		n += ".exe"
	}
	return n
}

func runPartie(port int, cfg string) (int, error) {
	exe, err := os.Executable()
	if err != nil {
		return 1, err
	}
	dir := filepath.Dir(exe)
	if port < 1024 || port > 65535 {
		return 1, errors.New("port incorrect")
	}
	if filepath.Base(cfg) != cfg || !strings.HasSuffix(cfg, ".cfg") {
		return 1, errors.New("le fichier de réglages doit être dans le dossier du jeu")
	}
	l, err := net.Listen("tcp", fmt.Sprintf(":%d", port))
	if err != nil {
		return 1, fmt.Errorf("le port %d est déjà pris par un autre programme", port)
	}
	defer l.Close()

	c := exec.Command(filepath.Join(dir, gameServer()), "-f", cfg)
	c.Dir, c.Stdout, c.Stderr = dir, os.Stdout, os.Stderr
	if err := startTied(c); err != nil {
		return 1, fmt.Errorf("le serveur de jeu ne démarre pas : %w", err)
	}
	s := newServer(handler(uint16(port), uint16(port), port))
	go s.Serve(l)
	fmt.Printf("page des joueurs : port %d\n", port)

	err = c.Wait()
	time.Sleep(500 * time.Millisecond) // les joueurs reçoivent encore « la partie est fermée »
	s.Close()
	var x *exec.ExitError
	if errors.As(err, &x) {
		return x.ExitCode(), nil
	}
	if err != nil {
		return 1, err
	}
	return 0, nil
}

func newServer(h http.Handler) *http.Server {
	return &http.Server{Handler: h, ReadHeaderTimeout: 10 * time.Second, IdleTimeout: 2 * time.Minute, MaxHeaderBytes: 32 << 10}
}
