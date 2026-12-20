// SPDX-License-Identifier: GPL-2.0-or-later
package main

import (
	"bytes"
	"image"
	"image/png"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

type testTransport func(*http.Request) (*http.Response, error)

func (t testTransport) RoundTrip(r *http.Request) (*http.Response, error) { return t(r) }
func TestOnlineArtwork(t *testing.T) {
	dir := t.TempDir()
	rom := filepath.Join(dir, "Homebrew (USA).gb")
	if e := os.WriteFile(rom, []byte("fixture"), 0600); e != nil {
		t.Fatal(e)
	}
	var buf bytes.Buffer
	png.Encode(&buf, image.NewRGBA(image.Rect(0, 0, 32, 32)))
	reply := []byte("bad")
	client := &http.Client{Transport: testTransport(func(r *http.Request) (*http.Response, error) {
		if r.URL.Host != "raw.githubusercontent.com" || strings.Contains(r.URL.Path, dir) || !strings.HasSuffix(r.URL.Path, "/Named_Boxarts/Homebrew (USA).png") {
			t.Fatal(r.URL)
		}
		return &http.Response{StatusCode: 200, Body: io.NopCloser(bytes.NewReader(reply))}, nil
	})}
	if getArt(client, "GB", rom) == nil {
		t.Fatal("invalid PNG accepted")
	}
	reply = buf.Bytes()
	if e := getArt(client, "GB", rom); e != nil {
		t.Fatal(e)
	}
	if getArt(client, "GB", rom) == nil {
		t.Fatal("overwrote cover")
	}
	data, e := os.ReadFile(filepath.Join(dir, "Homebrew (USA).png"))
	if e != nil || !bytes.Equal(data, reply) {
		t.Fatal("cover changed")
	}
}
