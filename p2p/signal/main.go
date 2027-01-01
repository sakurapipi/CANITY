// Private, in-memory rendezvous. Terminate TLS here or at a reverse proxy.
package main

import (
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha1"
	"encoding/base64"
	"encoding/json"
	"fmt"
	"log"
	"net"
	"net/http"
	"os"
	"strings"
	"sync"
	"time"
)

type Request struct {
	Proof                                          string
	Action, Op, Token, Code, Gen, Build, SDP, Name string
	ID, Cap                                        int
	Locked                                         bool
}
type Reply struct {
	Peers                                                      []int
	Proof                                                      string
	Error, Code, Gen, State, SDP, Name, Turn, User, Pass, Stun string
	ID                                                         int
}
type Seat struct {
	proof                             string
	token, name, state, offer, answer string
	id                                int
	seen, expires                     time.Time
}
type Room struct {
	host, gen, build string
	seen             time.Time
	cap, serial      int
	locked           bool
	guests           map[string]*Seat
}

var rooms = map[string]*Room{}
var owners = map[string]string{}

type Limit struct {
	t time.Time
	n int
}

var limits = map[string]Limit{}
var mu sync.Mutex
var creates, joins, denied int

func key(n int) string {
	const a = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
	b := make([]byte, n)
	if _, e := rand.Read(b); e != nil {
		panic(e)
	}
	for i, v := range b {
		b[i] = a[v%32]
	}
	return string(b)
}
func fail(s string) Reply { denied++; return Reply{Error: s} }
func drop(code string)    { delete(owners, rooms[code].host); delete(rooms, code) }
func handle(q Request, ip string) Reply {
	mu.Lock()
	defer mu.Unlock()
	now := time.Now()
	if len(q.Token) != 32 || len(q.Build) > 80 || len(q.SDP) > 48000 || len(q.Name) > 48 {
		return fail("invalid")
	}
	bucket := ip
	if q.Op == "poll" || q.Op == "close" {
		bucket += "/session"
	}
	l := limits[bucket]
	if now.Sub(l.t) > time.Minute {
		l = Limit{now, 0}
	}
	l.n++
	limits[bucket] = l
	if l.n > 2400 || (bucket == ip && l.n > 60) {
		return fail("limit")
	}
	if q.Op == "close" && q.Code == "" {
		q.Code = owners[q.Token]
	}
	if q.Op == "create" {
		if q.Cap < 2 || q.Cap > 4 {
			return fail("invalid")
		}
		q.Code = owners[q.Token]
		if q.Code == "" {
			if len(rooms) >= 2000 {
				return fail("limit")
			}
			for {
				q.Code = key(6)
				if rooms[q.Code] == nil {
					break
				}
			}
			owners[q.Token] = q.Code
			rooms[q.Code] = &Room{host: q.Token, gen: key(24), build: q.Build, cap: q.Cap, guests: map[string]*Seat{}, seen: now}
			creates++
		}
	}
	r := rooms[q.Code]
	if r == nil {
		return fail("expired")
	}
	if q.Build != r.build {
		return fail("version")
	}
	if q.Gen != "" && q.Gen != r.gen {
		return fail("expired")
	}
	out := Reply{Code: q.Code, Gen: r.gen}
	if q.Token == r.host {
		if q.Op == "close" {
			drop(q.Code)
			return out
		}
		r.seen = now
		r.locked = q.Locked
		if q.Cap >= 2 && q.Cap <= 4 {
			r.cap = q.Cap
		}
		for _, p := range r.guests {
			if q.ID == p.id {
				switch q.Action {
				case "retry":
					if p.state == "live" {
						p.state = "approved"
						p.expires = now.Add(time.Minute)
					}
				case "yes":
					if p.state == "wait" && (!r.locked || p.proof != "") {
						p.state = "approved"
					}
				case "no":
					p.state = "denied"
					p.expires = now.Add(4 * time.Second)
				case "offer":
					if p.state == "approved" {
						p.offer = q.SDP
						p.state = "offered"
					}
				case "done":
					if p.state == "answer" {
						p.state = "live"
						p.offer = ""
						p.answer = ""
					}
				}
			}
		}
		for _, p := range r.guests {
			out.Peers = append(out.Peers, p.id)
			if p.state == "approved" || p.state == "answer" || p.state == "wait" && (!r.locked || p.proof != "") {
				if out.State == "wait" && p.state != "wait" {
					out.ID = 0
				}
				if out.ID != 0 && out.State != "wait" && p.state == "wait" {
					continue
				}
				if out.ID != 0 && out.ID < p.id {
					continue
				}
				out.ID = p.id
				out.Name = p.name
				out.Proof = p.proof
				out.State = p.state
				out.SDP = p.answer
			}
		}
	} else {
		p := r.guests[q.Token]
		if p == nil {
			if q.Op != "join" || (r.locked && len(q.Proof) != 64) || len(q.Proof) > 64 || now.Sub(r.seen) > 30*time.Second {
				return fail("closed")
			}
			if r.serial >= 65534 || len(r.guests) >= r.cap-1 {
				return fail("full")
			}
			r.serial++
			p = &Seat{proof: q.Proof, token: q.Token, id: r.serial, name: q.Name, state: "wait", expires: now.Add(time.Minute)}
			r.guests[q.Token] = p
			joins++
		}
		if q.Op == "close" {
			delete(r.guests, q.Token)
			return out
		}
		if p.state == "denied" {
			return fail("denied")
		}
		if now.After(p.expires) && p.state != "live" {
			return fail("expired")
		}
		if q.Action == "retry" && p.state == "live" {
			p.state = "approved"
			p.expires = now.Add(time.Minute)
		}
		p.seen = now
		if q.Action == "answer" && p.state == "offered" && q.ID == p.id {
			p.answer = q.SDP
			p.state = "answer"
		}
		out.ID = p.id
		out.State = p.state
		out.SDP = p.offer
	}
	if out.State == "approved" || out.State == "offered" {
		out.Stun = os.Getenv("STUN_URL")
		secret := os.Getenv("TURN_SECRET")
		if secret != "" {
			out.Turn = os.Getenv("TURN_URL")
			out.User = fmt.Sprintf("%d:%s", now.Unix()+7200, key(12))
			m := hmac.New(sha1.New, []byte(secret))
			m.Write([]byte(out.User))
			out.Pass = base64.StdEncoding.EncodeToString(m.Sum(nil))
		}
	}
	return out
}
func main() {
	go func() {
		for now := range time.Tick(5 * time.Second) {
			mu.Lock()
			for code, r := range rooms {
				if now.Sub(r.seen) > 150*time.Second {
					drop(code)
					continue
				}
				for t, p := range r.guests {
					if p.state != "live" && now.After(p.expires) || now.Sub(p.seen) > 150*time.Second {
						delete(r.guests, t)
					}
				}
			}
			for k, l := range limits {
				if now.Sub(l.t) > time.Minute {
					delete(limits, k)
				}
			}
			if now.Second() < 5 {
				log.Printf("rooms=%d created=%d requests=%d rejected=%d", len(rooms), creates, joins, denied)
			}
			mu.Unlock()
		}
	}()
	http.HandleFunc("/v1", func(w http.ResponseWriter, r *http.Request) {
		var q Request
		if r.Method != "POST" || json.NewDecoder(http.MaxBytesReader(w, r.Body, 65536)).Decode(&q) != nil {
			http.Error(w, "bad request", 400)
			return
		}
		ip, _, _ := net.SplitHostPort(r.RemoteAddr)
		w.Header().Set("Cache-Control", "no-store")
		json.NewEncoder(w).Encode(handle(q, ip))
	})
	addr := os.Getenv("SIGNAL_ADDR")
	if addr == "" {
		addr = "127.0.0.1:27600"
	}
	s := http.Server{Addr: addr, ReadTimeout: 6 * time.Second, WriteTimeout: 6 * time.Second, IdleTimeout: 20 * time.Second, MaxHeaderBytes: 8192}
	if os.Getenv("CERT") != "" {
		log.Fatal(s.ListenAndServeTLS(os.Getenv("CERT"), os.Getenv("KEY")))
	}
	if !strings.HasPrefix(addr, "127.0.0.1:") {
		log.Fatal("TLS required")
	}
	log.Fatal(s.ListenAndServe())
}
