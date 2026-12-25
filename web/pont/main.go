// Teeworlds-Web : la version navigateur de Teeworlds AnnoeuLan, sur le PC serveur.
//
// Il donne la page du jeu aux joueurs et fait le pont entre leur navigateur (WebSocket) et les
// serveurs Teeworlds de ce PC (UDP). Rien ne sort du réseau local et rien n'est gardé chez les joueurs.
package main

import (
	"embed"
	"flag"
	"fmt"
	"io/fs"
	"log"
	"net"
	"net/http"
	"os"
	"strings"
	"time"
)

//go:embed all:site
var site embed.FS

func main() {
	port := flag.Int("port", 8380, "port de la page")
	flag.Parse()

	l, err := net.Listen("tcp", fmt.Sprintf(":%d", *port))
	if err != nil {
		fmt.Printf("Le port %d est déjà pris : Teeworlds-Web est peut-être déjà ouvert.\n", *port)
		fmt.Println("Appuie sur Entrée pour fermer.")
		fmt.Scanln()
		os.Exit(1)
	}
	fmt.Println("Teeworlds AnnoeuLan dans le navigateur")
	fmt.Println("======================================")
	fmt.Println("Les joueurs ouvrent cette adresse :")
	for _, a := range lanAddresses() {
		fmt.Printf("   http://%s:%d/\n", a, *port)
	}
	fmt.Printf("Sur ce PC : http://localhost:%d/\n\n", *port)
	fmt.Println("Lance aussi le serveur de jeu (teeworlds_srv.exe) sur ce PC.")
	fmt.Println("Laisse cette fenêtre ouverte pendant la LAN.")

	s := &http.Server{Handler: handler(), ReadHeaderTimeout: 10 * time.Second, IdleTimeout: 2 * time.Minute}
	log.Fatal(s.Serve(l))
}

func handler() http.Handler {
	root, err := fs.Sub(site, "site")
	if err != nil {
		panic(err)
	}
	files := http.FileServerFS(root)
	mux := http.NewServeMux()
	mux.Handle("GET /pont", newBridge(firstPort, lastPort))
	mux.HandleFunc("GET /", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != "/" && strings.HasSuffix(r.URL.Path, "/") {
			http.NotFound(w, r)
			return
		}
		h := w.Header()
		h.Set("Cache-Control", "no-store") // rien ne reste sur le PC du joueur
		h.Set("X-Content-Type-Options", "nosniff")
		h.Set("Referrer-Policy", "no-referrer")
		h.Set("Content-Security-Policy", "default-src 'self' data: blob:; script-src 'self' 'wasm-unsafe-eval' blob:; "+
			"style-src 'self' 'unsafe-inline'; frame-ancestors 'self'; form-action 'self'; base-uri 'none'")
		files.ServeHTTP(w, r)
	})
	return mux
}

// lanAddresses : les adresses IPv4 de ce PC sur ses réseaux.
func lanAddresses() []string {
	var out []string
	ifs, _ := net.Interfaces()
	for _, i := range ifs {
		if i.Flags&net.FlagUp == 0 || i.Flags&net.FlagLoopback != 0 {
			continue
		}
		as, _ := i.Addrs()
		for _, a := range as {
			if n, ok := a.(*net.IPNet); ok && n.IP.To4() != nil {
				out = append(out, n.IP.String())
			}
		}
	}
	return out
}
