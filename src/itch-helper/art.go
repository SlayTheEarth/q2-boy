// SPDX-License-Identifier: GPL-2.0-or-later
package main

import (
	"bytes"
	"errors"
	"image/png"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"time"
)

func artURL(system, rom string) string {
	repo := map[string]string{"GB": "Nintendo_-_Game_Boy", "GBC": "Nintendo_-_Game_Boy_Color", "GBA": "Nintendo_-_Game_Boy_Advance", "NES": "Nintendo_-_Nintendo_Entertainment_System", "SNES": "Nintendo_-_Super_Nintendo_Entertainment_System"}[system]
	name := strings.TrimSuffix(filepath.Base(rom), filepath.Ext(rom))
	if repo == "" || name == "" {
		return ""
	}
	name = strings.Map(func(c rune) rune {
		if strings.ContainsRune("&*/:`<>?\\|\"", c) {
			return '_'
		}
		return c
	}, name)
	return "https://raw.githubusercontent.com/libretro-thumbnails/" + repo + "/master/Named_Boxarts/" + url.PathEscape(name+".png")
}

func getArt(client *http.Client, system, rom string) error {
	address := artURL(system, rom)
	target := strings.TrimSuffix(rom, filepath.Ext(rom)) + ".png"
	if address == "" {
		return errors.New("invalid cover request")
	}
	if _, err := os.Stat(rom); err != nil {
		return err
	}
	if _, err := os.Lstat(target); !os.IsNotExist(err) {
		return os.ErrExist
	}
	resp, err := client.Get(address)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return errors.New("no artwork")
	}
	raw, err := limited(resp.Body, 3<<20)
	if err != nil {
		return err
	}
	cfg, err := png.DecodeConfig(bytes.NewReader(raw))
	if err != nil || cfg.Width > 1024 || cfg.Height > 1024 {
		return errors.New("invalid artwork")
	}
	if _, err = png.Decode(bytes.NewReader(raw)); err != nil {
		return err
	}
	if _, err = os.Stat(rom); err != nil {
		return err
	}
	f, err := os.OpenFile(target, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0644)
	if err != nil {
		return err
	}
	if _, err = f.Write(raw); err == nil {
		err = f.Sync()
	}
	if e := f.Close(); err == nil {
		err = e
	}
	if err != nil {
		os.Remove(target)
	}
	return err
}
func downloadArt(system, rom string) error {
	return getArt(&http.Client{Timeout: 12 * time.Second, CheckRedirect: func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }}, system, rom)
}
