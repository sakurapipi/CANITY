package main

import "C"
import (
	"bytes"
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"fmt"
	w "github.com/pion/webrtc/v4"
	"io"
	"net/http"
	"os"
	"strings"
	"sync"
	"sync/atomic"
	"time"
	"unsafe"
)

type request struct {
	Proof                                          string
	Action, Op, Token, Code, Gen, Build, SDP, Name string
	ID, Cap                                        int
	Locked                                         bool
}
type reply struct {
	Peers                                                      []int
	Proof                                                      string
	Error, Code, Gen, State, SDP, Name, Turn, User, Pass, Stun string
	ID                                                         int
}
type packet struct {
	id int
	b  []byte
}
type link struct {
	pc    *w.PeerConnection
	dc    *w.DataChannel
	route string
	ready bool
}
type session struct {
	proof, gen string
	guestID    int
	voice      chan packet
	sync.Mutex
	links                   map[int]*link
	inbox                   chan packet
	quit                    chan struct{}
	action                  chan request
	status, code, applicant string
	pending                 int
	cap, locked             atomic.Int32
	tx, rx                  atomic.Uint64
}

var current atomic.Pointer[session]
var client = http.Client{Timeout: 6 * time.Second, CheckRedirect: func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }}

func endpoint() string {
	v := os.Getenv("CANITY_SIGNAL")
	if strings.HasPrefix(v, "https://") || v == "http://127.0.0.1:27600/v1" {
		return v
	}
	return ""
}
func send(q request) (reply, error) {
	b, _ := json.Marshal(q)
	r, e := client.Post(endpoint(), "application/json", bytes.NewReader(b))
	var a reply
	if e != nil {
		return a, e
	}
	defer r.Body.Close()
	e = json.NewDecoder(io.LimitReader(r.Body, 65536)).Decode(&a)
	return a, e
}
func (s *session) closeLinks() {
	s.Lock()
	old := s.links
	s.links = map[int]*link{}
	s.Unlock()
	for _, l := range old {
		l.pc.Close()
	}
}
func (s *session) bind(l *link, id int, d *w.DataChannel) {
	if d.Label() != "canity3" {
		d.Close()
		return
	}
	d.OnOpen(func() { s.Lock(); defer s.Unlock(); l.dc = d; l.ready = true })
	d.OnClose(func() { s.Lock(); l.ready = false; s.Unlock() })
	d.OnMessage(func(m w.DataChannelMessage) {
		if len(m.Data) == 0 || len(m.Data) > 65535 {
			return
		}
		s.Lock()
		ok := s.links[id] == l && l.ready
		s.Unlock()
		if !ok {
			return
		}
		queue := s.inbox
		if len(m.Data) >= 20 && m.Data[6] == 53 {
			queue = s.voice
		}
		select {
		case queue <- packet{id, m.Data}:
			s.rx.Add(uint64(len(m.Data)))
		default:
		}
	})
}
func (s *session) negotiate(a reply, host bool) (string, error) {
	cfg := w.Configuration{}
	for _, url := range strings.Split(a.Stun, ",") {
		if url != "" {
			cfg.ICEServers = append(cfg.ICEServers, w.ICEServer{URLs: []string{url}})
		}
	}
	if a.Turn != "" {
		cfg.ICEServers = append(cfg.ICEServers, w.ICEServer{URLs: strings.Split(a.Turn, ","), Username: a.User, Credential: a.Pass})
	}
	if os.Getenv("CANITY_RELAY_ONLY") == "1" {
		cfg.ICETransportPolicy = w.ICETransportPolicyRelay
		if a.Turn == "" {
			return "", fmt.Errorf("no relay")
		}
	}
	pc, e := w.NewPeerConnection(cfg)
	if e != nil {
		return "", e
	}
	id := a.ID
	if !host {
		id = 1
	}
	l := &link{pc: pc}
	s.Lock()
	old := s.links[id]
	s.links[id] = l
	s.Unlock()
	if old != nil {
		old.pc.Close()
	}
	pc.OnConnectionStateChange(func(v w.PeerConnectionState) {
		if v == w.PeerConnectionStateFailed {
			s.Lock()
			ok := s.links[id] == l
			l.ready = false
			s.Unlock()
			if ok {
				select {
				case s.action <- request{ID: id, Action: "retry"}:
				case <-s.quit:
				}
			}
		}
	})
	var sd w.SessionDescription
	if host {
		ordered := false
		retries := uint16(0)
		d, err := pc.CreateDataChannel("canity3", &w.DataChannelInit{Ordered: &ordered, MaxRetransmits: &retries})
		if err != nil {
			return "", err
		}
		s.bind(l, id, d)
		sd, e = pc.CreateOffer(nil)
	} else {
		pc.OnDataChannel(func(d *w.DataChannel) { s.bind(l, id, d) })
		if e = pc.SetRemoteDescription(w.SessionDescription{Type: w.SDPTypeOffer, SDP: a.SDP}); e != nil {
			return "", e
		}
		sd, e = pc.CreateAnswer(nil)
	}
	if e != nil {
		return "", e
	}
	ready := w.GatheringCompletePromise(pc)
	if e = pc.SetLocalDescription(sd); e != nil {
		return "", e
	}
	select {
	case <-ready:
	case <-time.After(9 * time.Second):
	case <-s.quit:
		return "", io.EOF
	}
	return pc.LocalDescription().SDP, nil
}
func (s *session) run(q request, host bool) {
	defer s.closeLinks()
	defer func() { q.Op = "close"; q.SDP = ""; q.Action = ""; send(q) }()
	for {
		select {
		case <-s.quit:
			return
		default:
		}
		q.Cap = int(s.cap.Load())
		q.Locked = s.locked.Load() != 0
		a, e := send(q)
		if e != nil {
			s.Lock()
			s.status = "offline"
			s.Unlock()
			select {
			case <-s.quit:
				return
			case <-time.After(2 * time.Second):
			}
			continue
		}
		if a.Error != "" {
			s.Lock()
			s.status = a.Error
			s.Unlock()
			<-s.quit
			return
		}
		q.Op = "poll"
		q.Gen = a.Gen
		q.Code = a.Code
		q.Action = ""
		q.SDP = ""
		q.ID = a.ID
		s.Lock()
		s.status = a.State
		s.code = a.Code
		s.gen = a.Gen
		s.proof = a.Proof
		if !host {
			s.guestID = a.ID
		}
		s.pending = 0
		if host {
			for id, x := range s.links {
				present := false
				for _, p := range a.Peers {
					if p == id {
						present = true
						break
					}
				}
				if !present && !x.ready {
					delete(s.links, id)
					go x.pc.Close()
				}
			}
		}
		if host && a.State == "wait" {
			s.pending = a.ID
			s.applicant = a.Name
		}
		l := s.links[a.ID]
		for _, x := range s.links {
			if x.ready {
				pair, _ := x.pc.SCTP().Transport().ICETransport().GetSelectedCandidatePair()
				if pair != nil {
					x.route = "ICE"
					if pair.Local.Typ == w.ICECandidateTypeRelay || pair.Remote.Typ == w.ICECandidateTypeRelay {
						x.route = "TURN"
					}
				}
			}
		}
		s.Unlock()
		if host && a.State == "approved" || !host && a.State == "offered" {
			q.SDP, e = s.negotiate(a, host)
			if host {
				q.Action = "offer"
			} else {
				q.Action = "answer"
			}
		} else if host && a.State == "answer" {
			if l == nil {
				q.Action = "no"
			} else {
				e = l.pc.SetRemoteDescription(w.SessionDescription{Type: w.SDPTypeAnswer, SDP: a.SDP})
				q.Action = "done"
			}
		}
		if e != nil {
			if host {
				q.Action = "no"
			} else {
				s.Lock()
				s.status = "failed"
				s.Unlock()
				<-s.quit
				return
			}
		}
		if q.Action != "" {
			continue
		}
		select {
		case <-s.quit:
			return
		case act := <-s.action:
			q.Action = act.Action
			q.ID = act.ID
		case <-time.After(750 * time.Millisecond):
		}
	}
}

//export PeerStart
func PeerStart(code, name *C.char, build C.uint, capacity C.int) C.int {
	return start(code, name, build, capacity, 0, 0)
}

//export PeerResume
func PeerResume(code, name *C.char, build, lo, hi C.uint) C.int {
	return start(code, name, build, 0, lo, hi)
}
func seal(lo, hi C.uint, scope string) []byte {
	var key [8]byte
	binary.LittleEndian.PutUint32(key[:4], uint32(lo))
	binary.LittleEndian.PutUint32(key[4:], uint32(hi))
	m := hmac.New(sha256.New, key[:])
	m.Write([]byte(scope))
	return m.Sum(nil)
}

//export PeerReturning
func PeerReturning(lo, hi C.uint) C.int {
	s := current.Load()
	if s == nil {
		return 0
	}
	s.Lock()
	defer s.Unlock()
	if s.pending == 0 || s.proof == "" {
		return 0
	}
	if hmac.Equal([]byte(s.proof), []byte(hex.EncodeToString(seal(lo, hi, "resume/"+s.code)))) {
		return C.int(s.pending)
	}
	return -C.int(s.pending)
}

//export PeerTicket
func PeerTicket(lo, hi C.uint, id C.int) C.ulonglong {
	s := current.Load()
	if s == nil {
		return 0
	}
	s.Lock()
	defer s.Unlock()
	if id == 0 {
		id = C.int(s.guestID)
	}
	return C.ulonglong(binary.LittleEndian.Uint64(seal(lo, hi, fmt.Sprintf("seat/%s/%d", s.gen, id))))
}
func start(code, name *C.char, build C.uint, capacity C.int, lo, hi C.uint) C.int {
	if endpoint() == "" {
		return 0
	}
	PeerStop()
	s := &session{links: map[int]*link{}, voice: make(chan packet, 6), inbox: make(chan packet, 512), quit: make(chan struct{}), action: make(chan request, 8), status: "lookup"}
	current.Store(s)
	s.cap.Store(int32(capacity))
	b := make([]byte, 16)
	rand.Read(b)
	q := request{Op: "create", Token: hex.EncodeToString(b), Name: C.GoString(name), Build: fmt.Sprintf("F4-%08x", build), Code: C.GoString(code)}
	if q.Code != "" {
		q.Op = "join"
	}
	if lo != 0 || hi != 0 {
		q.Proof = hex.EncodeToString(seal(lo, hi, "resume/"+q.Code))
	}
	go s.run(q, q.Code == "")
	return 1
}

//export PeerStop
func PeerStop() {
	if s := current.Swap(nil); s != nil {
		close(s.quit)
	}
}

//export PeerControl
func PeerControl(id, yes, capacity, locked C.int) {
	s := current.Load()
	if s == nil {
		return
	}
	s.cap.Store(int32(capacity))
	s.locked.Store(int32(locked))
	if id > 0 {
		v := "no"
		if yes != 0 {
			v = "yes"
		}
		select {
		case s.action <- request{ID: int(id), Action: v}:
		default:
		}
	}
}

//export PeerInfo
func PeerInfo(which C.int, p *C.char, n C.int) C.int {
	if which == 0 {
		return C.int(boolInt(endpoint() != ""))
	}
	s := current.Load()
	if s == nil {
		return 0
	}
	s.Lock()
	defer s.Unlock()
	v := s.status
	result := 1
	switch which {
	case 2:
		v = s.code
	case 3:
		v = s.applicant
		result = s.pending
	case 4:
		result = 0
		v = ""
		for key, l := range s.links {
			if l.ready {
				result++
				v += fmt.Sprintf("#%d %s ", key, l.route)
			}
		}
	case 5:
		v = fmt.Sprintf("TX %d / RX %d KB", s.tx.Load()/1024, s.rx.Load()/1024)
	}
	if n > 0 {
		dst := unsafe.Slice((*byte)(unsafe.Pointer(p)), int(n))
		dst[copy(dst[:len(dst)-1], v)] = 0
	}
	return C.int(result)
}
func boolInt(b bool) int {
	if b {
		return 1
	}
	return 0
}

//export PeerSend
func PeerSend(id C.int, p unsafe.Pointer, n C.int) C.int {
	s := current.Load()
	if s == nil {
		return 0
	}
	s.Lock()
	l := s.links[int(id)]
	if l == nil || !l.ready {
		s.Unlock()
		return 0
	}
	d := l.dc
	s.Unlock()
	if n >= 20 && unsafe.Slice((*byte)(p), int(n))[6] == 53 && d.BufferedAmount() > 8192 {
		return 0
	}
	if d.BufferedAmount() > 524288 || d.Send(C.GoBytes(p, n)) != nil {
		return 0
	}
	s.tx.Add(uint64(n))
	return 1
}

//export PeerRead
func PeerRead(id *C.int, p unsafe.Pointer, n C.int) C.int {
	s := current.Load()
	if s == nil {
		return 0
	}
	var pkt packet
	select {
	case pkt = <-s.inbox:
	default:
		select {
		case pkt = <-s.voice:
		default:
			return 0
		}
	}
	if len(pkt.b) > int(n) {
		return 0
	}
	*id = C.int(pkt.id)
	return C.int(copy(unsafe.Slice((*byte)(p), int(n)), pkt.b))
}
func main() {}
