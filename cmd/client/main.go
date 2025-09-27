package main

import (
	"bufio"
	"flag"
	"fmt"
	"io"
	"log"
	"net"
	"os"
	"strconv"
	"strings"
)

func main() {
	addr := flag.String("addr", "127.0.0.1:9000", "server address")
	filename := flag.String("file", "", "remote filename to request (required)")
	out := flag.String("out", "", "local output file (optional, defaults to filename)")
	offset := flag.Int64("offset", 0, "offset to resume from")
	flag.Parse()

	if *filename == "" {
		log.Fatalf("file flag required")
	}
	localOut := *out
	if localOut == "" {
		localOut = *filename
	}

	conn, err := net.Dial("tcp", *addr)
	if err != nil {
		log.Fatalf("failed to connect: %v", err)
	}
	defer conn.Close()

	// send request
	req := fmt.Sprintf("REQUEST_FILE:%s:%d\n", *filename, *offset)
	_, err = conn.Write([]byte(req))
	if err != nil {
		log.Fatalf("failed to send request: %v", err)
	}

	reader := bufio.NewReader(conn)
	line, err := reader.ReadString('\n')
	if err != nil {
		log.Fatalf("failed to read FILE_INFO: %v", err)
	}
	line = strings.TrimSpace(line)
	if strings.HasPrefix(line, "ERROR:") {
		log.Fatalf("server error: %s", line)
	}
	if !strings.HasPrefix(line, "FILE_INFO:") {
		log.Fatalf("unexpected response: %s", line)
	}
	sizeStr := strings.TrimPrefix(line, "FILE_INFO:")
	totalSize, err := strconv.ParseInt(sizeStr, 10, 64)
	if err != nil {
		log.Fatalf("invalid size: %v", err)
	}
	log.Printf("remote file size: %d", totalSize)

	// open output file for append
	f, err := os.OpenFile(localOut, os.O_CREATE|os.O_WRONLY, 0644)
	if err != nil {
		log.Fatalf("failed to open output: %v", err)
	}
	defer f.Close()

	_, err = f.Seek(*offset, io.SeekStart)
	if err != nil {
		log.Fatalf("failed to seek out file: %v", err)
	}

	received := *offset
	for {
		header, err := reader.ReadString('\n')
		if err != nil {
			log.Fatalf("failed to read chunk header: %v", err)
		}
		header = strings.TrimSpace(header)
		if header == "TRANSFER_COMPLETE" {
			log.Printf("transfer complete")
			break
		}
		if header == "" {
			continue
		}
		if strings.HasPrefix(header, "CHUNK:") {
			nStr := strings.TrimPrefix(header, "CHUNK:")
			n, err := strconv.Atoi(nStr)
			if err != nil {
				log.Fatalf("invalid chunk size: %v", err)
			}
			buf := make([]byte, n)
			_, err = io.ReadFull(reader, buf)
			if err != nil {
				log.Fatalf("failed to read chunk bytes: %v", err)
			}
			// write to file
			wn, err := f.Write(buf)
			if err != nil || wn != n {
				log.Fatalf("failed to write to local file: %v", err)
			}
			received += int64(n)
			// optional progress
			log.Printf("received %d/%d bytes", received, totalSize)
			if received >= totalSize {
				// After reaching totalSize, the server should still send TRANSFER_COMPLETE; continue to read.
			}
			continue
		}
		if strings.HasPrefix(header, "ERROR:") {
			log.Fatalf("server error: %s", header)
		}
		// unknown header: ignore or break
		log.Printf("unknown header: %s", header)
	}
}
