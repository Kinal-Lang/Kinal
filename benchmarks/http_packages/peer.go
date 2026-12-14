// Loopback-only reference HTTP endpoint and load generator for the Kinal packages.
package main

import (
	"bufio"
	"bytes"
	"context"
	"encoding/json"
	"fmt"
	"io"
	"net"
	"net/http"
	"net/url"
	"os"
	"strconv"
	"strings"
	"sync"
	"sync/atomic"
	"time"
)

func number(s string) int {
	n, err := strconv.Atoi(s)
	if err != nil || n < 1 {
		panic("expected positive integer: " + s)
	}
	return n
}

func serve() {
	var connections, requests atomic.Int64
	small := bytes.Repeat([]byte("x"), 64)
	large := bytes.Repeat([]byte("x"), 65536)
	listener, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		panic(err)
	}
	server := &http.Server{
		ReadHeaderTimeout: 5 * time.Second,
		ConnState: func(_ net.Conn, s http.ConnState) {
			if s == http.StateNew {
				connections.Add(1)
			}
		},
		Handler: http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			requests.Add(1)
			var data []byte
			switch r.URL.Path {
			case "/small", "/close":
				data = small
			case "/large":
				data = large
			case "/echo":
				if r.Method != "POST" {
					http.Error(w, "method", 405)
					return
				}
				var err error
				data, err = io.ReadAll(http.MaxBytesReader(w, r.Body, 65536))
				if err != nil {
					http.Error(w, "body", 400)
					return
				}
			default:
				http.NotFound(w, r)
				return
			}
			if r.URL.Path == "/close" {
				w.Header().Set("Connection", "close")
			}
			w.Header().Set("Content-Length", strconv.Itoa(len(data)))
			_, _ = w.Write(data)
		}),
	}
	go server.Serve(listener)
	fmt.Println(listener.Addr().(*net.TCPAddr).Port)
	commands := bufio.NewScanner(os.Stdin)
	for commands.Scan() {
		if commands.Text() == "stats" {
			fmt.Println(connections.Load(), requests.Load())
		}
	}
	_ = server.Close()
}

func load(args []string) {
	target, method := args[0], args[1]
	url, err := url.Parse(target)
	if err != nil || url.Scheme != "http" || url.Hostname() != "127.0.0.1" {
		panic("expected local HTTP URL")
	}
	size, workers, warm, count := number(args[2]), number(args[3]), number(args[4]), number(args[5])
	expected := bytes.Repeat([]byte("x"), size)
	var connections atomic.Int64
	dialer := net.Dialer{Timeout: 5 * time.Second}
	transport := &http.Transport{
		DisableKeepAlives: args[6] == "close", DisableCompression: true,
		MaxIdleConnsPerHost: workers, MaxIdleConns: workers,
		DialContext: func(ctx context.Context, network, address string) (net.Conn, error) {
			conn, err := dialer.DialContext(ctx, network, address)
			if err == nil {
				connections.Add(1)
			}
			return conn, err
		},
	}
	defer transport.CloseIdleConnections()
	client := &http.Client{Transport: transport, Timeout: 10 * time.Second, CheckRedirect: func(_ *http.Request, _ []*http.Request) error { return http.ErrUseLastResponse }}
	phase := func(n int) (int64, []int64) {
		samples := make([]int64, n)
		var wg sync.WaitGroup
		gate := make(chan struct{})
		for w := 0; w < workers; w++ {
			wg.Add(1)
			go func(w int) {
				defer wg.Done()
				<-gate
				for i := w; i < n; i += workers {
					var body io.Reader
					if method == "POST" {
						body = bytes.NewReader(expected)
					}
					req, err := http.NewRequest(method, target, body)
					if err != nil {
						panic(err)
					}
					start := nanos()
					resp, err := client.Do(req)
					if err != nil {
						panic(err)
					}
					data, err := io.ReadAll(resp.Body)
					resp.Body.Close()
					samples[i] = nanos() - start
					if err != nil || resp.StatusCode != 200 || !bytes.Equal(data, expected) {
						panic(fmt.Sprintf("invalid HTTP response: status %d, bytes %d, read %v", resp.StatusCode, len(data), err))
					}
				}
			}(w)
		}
		start := nanos()
		close(gate)
		wg.Wait()
		return nanos() - start, samples
	}
	phase(warm)
	before := connections.Load()
	wall, samples := phase(count)
	json.NewEncoder(os.Stdout).Encode(map[string]any{"wall_ns": wall, "samples_ns": samples, "connections": connections.Load() - before})
}

func main() {
	args := os.Args[1:]
	if len(args) == 1 && args[0] == "serve" {
		serve()
		return
	}
	if len(args) == 8 && args[0] == "load" {
		load(args[1:])
		return
	}
	panic("invalid peer arguments: " + strings.Join(args, " "))
}
