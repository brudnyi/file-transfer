package main

import (
	"bufio"
	"flag"
	"fmt"
	"io"
	"log"
	"net"
	"os"
	"path/filepath"
	"strconv"
	"strings"
)

func handleConn(conn net.Conn, root string) {
	defer conn.Close()
	reader := bufio.NewReader(conn)
	line, err := reader.ReadString('\n')
	if err != nil {
		log.Printf("failed to read request: %v", err)
		return
	}
	line = strings.TrimSpace(line)
	parts := strings.Split(line, ":")
	if len(parts) != 3 || parts[0] != "REQUEST_FILE" {
		conn.Write([]byte("ERROR:invalid_request\n"))
		return
	}
	filename := parts[1]
	if strings.Contains(filename, "..") {
		conn.Write([]byte("ERROR:invalid_filename\n"))
		return
	}
	offset, err := strconv.ParseInt(parts[2], 10, 64)
	if err != nil || offset < 0 {
		conn.Write([]byte("ERROR:invalid_offset\n"))
		return
	}

	absPath := filepath.Join(root, filepath.Clean("/"+filename))
	f, err := os.Open(absPath)
	if err != nil {
		conn.Write([]byte("ERROR:open_failed\n"))
		return
	}
	defer f.Close()

	info, err := f.Stat()
	if err != nil {
		conn.Write([]byte("ERROR:stat_failed\n"))
		return
	}
	size := info.Size()
	_, _ = conn.Write([]byte(fmt.Sprintf("FILE_INFO:%d\n", size)))

	if offset > size {
		conn.Write([]byte("ERROR:offset_out_of_range\n"))
		return
	}

	_, err = f.Seek(offset, io.SeekStart)
	if err != nil {
		conn.Write([]byte("ERROR:seek_failed\n"))
		return
	}

	buf := make([]byte, 32*1024)
	for {
		n, err := f.Read(buf)
		if n > 0 {
			// send header then raw bytes
			_, werr := conn.Write([]byte(fmt.Sprintf("CHUNK:%d\n", n)))
			if werr != nil {
				log.Printf("write header failed: %v", werr)
				return
			}
			_, werr = conn.Write(buf[:n])
			if werr != nil {
				log.Printf("write chunk failed: %v", werr)
				return
			}
		}
		if err == io.EOF {
			break
		}
		if err != nil {
			log.Printf("read file failed: %v", err)
			return
		}
	}
	_, _ = conn.Write([]byte("TRANSFER_COMPLETE\n"))
}

func main() {
	addr := flag.String("addr", ":9000", "listen address")
	root := flag.String("root", ".", "root directory to serve files from")
	flag.Parse()

	ln, err := net.Listen("tcp", *addr)
	if err != nil {
		log.Fatalf("failed to listen on %s: %v", *addr, err)
	}
	log.Printf("server listening on %s, serving root %s", *addr, *root)
	for {
		conn, err := ln.Accept()
		if err != nil {
			log.Printf("accept failed: %v", err)
			continue
		}
		go handleConn(conn, *root)
	}
}
