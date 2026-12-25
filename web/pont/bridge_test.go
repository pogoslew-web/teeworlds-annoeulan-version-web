package main

import (
	"bytes"
	"context"
	"net"
	"net/http"
	"net/http/httptest"
	"net/netip"
	"strings"
	"testing"
	"time"

	"github.com/coder/websocket"
)

func TestLocalAddr(t *testing.T) {
	for _, c := range []struct {
		player string
		direct bool
		want   string
	}{
		{"127.0.0.1", true, "127.0.0.1"},
		{"::1", true, "127.0.0.1"},
		{"127.0.0.1", false, "127.128.0.1"}, // par un relais : jamais les droits du PC serveur
		{"192.168.0.10", true, "127.168.0.10"},
		{"169.254.7.9", true, "127.254.7.9"},
		{"10.0.0.1", true, "127.128.0.1"},
		{"10.255.255.255", true, "127.255.255.254"},
	} {
		if got := localAddr(netip.MustParseAddr(c.player), c.direct).String(); got != c.want {
			t.Errorf("%s : %s au lieu de %s", c.player, got, c.want)
		}
	}
	a, b := netip.MustParseAddr("fe80::1"), netip.MustParseAddr("fe80::2")
	if x := localAddr(a, true); x == localAddr(b, true) || x.String() == "127.0.0.1" {
		t.Error("IPv6", x)
	}
}

func TestPlayerAddr(t *testing.T) {
	r := httptest.NewRequest("GET", "/pont", nil)
	r.RemoteAddr = "192.168.0.10:5000"
	r.Header.Set("X-Forwarded-For", "127.0.0.1") // un joueur qui veut se faire passer pour le PC serveur
	if a, direct := playerAddr(r); a.String() != "192.168.0.10" || direct {
		t.Error(a, direct)
	}
	r.RemoteAddr = "127.0.0.1:5000" // Apache ajoute l'adresse qu'il a vue
	r.Header.Set("X-Forwarded-For", "127.0.0.1, 192.168.0.11")
	if a, direct := playerAddr(r); a.String() != "192.168.0.11" || direct {
		t.Error(a, direct)
	}
}

// echo : un faux serveur de jeu qui renvoie ce qu'il reçoit.
func echo(t *testing.T) (uint16, *int) {
	c, err := net.ListenPacket("udp4", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close() })
	n := new(int)
	go func() {
		b := make([]byte, 2048)
		for {
			l, a, err := c.ReadFrom(b)
			if err != nil {
				return
			}
			*n++
			c.WriteTo(b[:l], a)
		}
	}()
	return uint16(c.LocalAddr().(*net.UDPAddr).Port), n
}

func msg(port uint16, data []byte) []byte {
	return append([]byte{byte(port >> 8), byte(port)}, data...)
}

func TestBridge(t *testing.T) {
	good, _ := echo(t)
	other, hits := echo(t)
	s := httptest.NewServer(newBridge(good, good))
	defer s.Close()
	url := "ws" + strings.TrimPrefix(s.URL, "http")
	ctx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
	defer cancel()

	ws, _, err := websocket.Dial(ctx, url, nil)
	if err != nil {
		t.Fatal(err)
	}
	ws.Write(ctx, websocket.MessageBinary, msg(other, []byte("interdit")))
	ws.Write(ctx, websocket.MessageText, []byte("du texte"))
	ws.Write(ctx, websocket.MessageBinary, []byte{1})
	ws.Write(ctx, websocket.MessageBinary, msg(good, []byte("bonjour")))
	if _, m, err := ws.Read(ctx); err != nil || !bytes.Equal(m, msg(good, []byte("bonjour"))) {
		t.Fatal(m, err)
	}
	if *hits != 0 {
		t.Error("un autre port de ce PC a été atteint")
	}
	// trop grand : la connexion est coupée
	ws.Write(ctx, websocket.MessageBinary, msg(good, make([]byte, maxPacket+1)))
	if _, _, err := ws.Read(ctx); err == nil {
		t.Error("un message trop grand passe")
	}

	// la page d'un autre site n'a pas accès
	_, r, err := websocket.Dial(ctx, url, &websocket.DialOptions{HTTPHeader: http.Header{"Origin": {"http://ailleurs.example"}}})
	if err == nil || r == nil || r.StatusCode != http.StatusForbidden {
		t.Error("autre origine acceptée")
	}
}

func TestLimitPerPlayer(t *testing.T) {
	b := newBridge(1, 1)
	a := netip.MustParseAddr("192.168.0.10")
	for i := 0; i < maxPerIP; i++ {
		if !b.enter(a) {
			t.Fatal(i)
		}
	}
	if b.enter(a) {
		t.Error("trop de connexions acceptées")
	}
	if !b.enter(netip.MustParseAddr("192.168.0.11")) {
		t.Error("un autre joueur est bloqué")
	}
	for i := 0; i < maxPerIP; i++ {
		b.leave(a)
	}
	if len(b.perIP) != 1 || b.total != 1 {
		t.Error("compte faux", b.perIP, b.total)
	}
}

func TestPage(t *testing.T) {
	s := httptest.NewServer(handler(firstPort, lastPort, 0))
	defer s.Close()
	r, err := http.Get(s.URL + "/")
	if err != nil || r.StatusCode != 200 || r.Header.Get("Cache-Control") != "no-store" {
		t.Error(r, err)
	}
	if r, _ := http.Get(s.URL + "/teeworlds.wasm"); r.StatusCode != 200 || r.Header.Get("Content-Type") != "application/wasm" {
		t.Error("wasm", r.StatusCode, r.Header.Get("Content-Type"))
	}
	if r, _ := http.Get(s.URL + "/../main.go"); r.StatusCode != 404 {
		t.Error("fichier hors de la page", r.StatusCode)
	}
}

func TestAccess(t *testing.T) {
	h := handler(8305, 8305, 8305)
	for _, c := range []struct {
		ip, host, path string
		code           int
		body           string
	}{
		{"192.168.0.10", "192.168.0.1:8305", "/partie.json", 200, `{"port":8305}`},
		{"169.254.7.9", "169.254.1.10:8305", "/", 200, "Teeworlds"},
		{"127.0.0.1", "localhost:8305", "/", 200, "Teeworlds"},
		{"127.0.0.1", "piege.example:8305", "/", 403, ""},
		{"192.168.0.10", "piege.example", "/pont", 403, ""},
		{"8.8.8.8", "192.168.0.1:8305", "/", 403, ""},
		{"192.168.0.10", "192.168.0.1:8305", "/licences/", 404, ""},
		{"192.168.0.10", "192.168.0.1:8305", "/main.go", 404, ""},
	} {
		r := httptest.NewRequest("GET", c.path, nil)
		r.RemoteAddr, r.Host = c.ip+":5000", c.host
		w := httptest.NewRecorder()
		h.ServeHTTP(w, r)
		if w.Code != c.code || !strings.Contains(w.Body.String(), c.body) {
			t.Errorf("%+v : %d %.80s", c, w.Code, w.Body.String())
		}
	}
}

func TestPartieRefusals(t *testing.T) {
	for _, cfg := range []string{"../x.cfg", "a/b.cfg", "x.txt"} {
		if _, err := runPartie(8305, cfg); err == nil {
			t.Error(cfg)
		}
	}
	l, _ := net.Listen("tcp", ":0")
	defer l.Close()
	if _, err := runPartie(l.Addr().(*net.TCPAddr).Port, "x.cfg"); err == nil || !strings.Contains(err.Error(), "déjà pris") {
		t.Error(err)
	}
}
