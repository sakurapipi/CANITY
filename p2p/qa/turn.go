// Ephemeral loopback-only QA relay.
package main

import (
	"crypto/hmac"
	"crypto/sha1"
	"encoding/base64"
	"github.com/pion/turn/v4"
	"net"
	"os"
)

func main() {
	secret := os.Getenv("TURN_SECRET")
	if secret == "" {
		panic("secret missing")
	}
	sock, err := net.ListenPacket("udp4", "127.0.0.1:27601")
	if err != nil {
		panic(err)
	}
	server, err := turn.NewServer(turn.ServerConfig{Realm: "local", AuthHandler: func(user, realm string, src net.Addr) ([]byte, bool) {
		m := hmac.New(sha1.New, []byte(secret))
		m.Write([]byte(user))
		return turn.GenerateAuthKey(user, realm, base64.StdEncoding.EncodeToString(m.Sum(nil))), true
	}, PacketConnConfigs: []turn.PacketConnConfig{{PacketConn: sock, RelayAddressGenerator: &turn.RelayAddressGeneratorStatic{RelayAddress: net.ParseIP("127.0.0.1"), Address: "127.0.0.1"}}}})
	if err != nil {
		panic(err)
	}
	defer server.Close()
	select {}
}
