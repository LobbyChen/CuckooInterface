// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
package utils

import (
	"crypto/sha256"
	"fmt"
	"io"
	"os"
)

func CopyFile(src, dst string) error {
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()

	out, err := os.Create(dst)
	if err != nil {
		return err
	}
	defer out.Close()

	_, err = io.Copy(out, in)
	return err
}

func FileSHA256(filename string) (string, error) {

	f, err := os.Open(filename)

	if err != nil {

		return "", err

	}

	defer f.Close()

	h := sha256.New()

	if _, err := io.Copy(h, f); err != nil {

		return "", err

	}

	return fmt.Sprintf("%x", h.Sum(nil)), nil

}
