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
	"net/netip"
	"os"
	"slices"
	"strings"
)

//go:embed all:site
var site embed.FS

func main() {
	port := flag.Int("port", 8380, "port de la page")
	cfg := flag.String("partie", "", "lancer aussi le serveur de jeu avec ce fichier de réglages (utilisé par le Panneau LAN)")
	flag.Parse()
	if *cfg != "" {
		code, err := runPartie(*port, *cfg)
		if err != nil {
			fmt.Println("Teeworlds-Web :", err)
		}
		os.Exit(code)
	}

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

	log.Fatal(newServer(handler(firstPort, lastPort, 0)).Serve(l))
}

// handler : la page et le pont vers les ports UDP first à last. partie est le port de la seule partie,
// que la page rejoint sans passer par la liste (0 : la page montre la liste).
func handler(first, last uint16, partie int) http.Handler {
	root, err := fs.Sub(site, "site")
	if err != nil {
		panic(err)
	}
	files := http.FileServerFS(root)
	mux := http.NewServeMux()
	mux.Handle("GET /pont", newBridge(first, last))
	mux.HandleFunc("GET /partie.json", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json")
		w.Header().Set("Cache-Control", "no-store")
		fmt.Fprintf(w, `{"port":%d}`, partie)
	})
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
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		a, _ := playerAddr(r)
		if !onLAN(a) {
			http.Error(w, "Réseau local seulement", http.StatusForbidden)
			return
		}
		if !hostOK(r.Host) {
			http.Error(w, "Adresse inconnue", http.StatusForbidden)
			return
		}
		mux.ServeHTTP(w, r)
	})
}

// onLAN : une adresse de réseau local, ou du même réseau qu'une carte de ce PC.
func onLAN(a netip.Addr) bool {
	if a.IsLoopback() || a.IsPrivate() || a.IsLinkLocalUnicast() {
		return true
	}
	as, _ := net.InterfaceAddrs()
	return a.IsValid() && slices.ContainsFunc(as, func(x net.Addr) bool {
		n, ok := x.(*net.IPNet)
		return ok && n.Contains(a.AsSlice())
	})
}

// hostOK : une adresse IP, localhost ou le nom de ce PC. Un site internet qui ferait pointer son nom vers
// ce PC n'a pas accès au jeu.
func hostOK(host string) bool {
	if h, _, err := net.SplitHostPort(host); err == nil {
		host = h
	}
	host = strings.ToLower(strings.Trim(host, "[]"))
	me, _ := os.Hostname()
	me = strings.ToLower(me)
	return net.ParseIP(host) != nil || host == "localhost" || me != "" && (host == me || host == me+".local")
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
