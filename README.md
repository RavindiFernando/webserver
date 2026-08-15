# Revser - Simple C Web Server

A lightweight HTTP web server built from scratch in C using TCP socket programming.
The server implements HTTP request handling, static file serving, MIME type detection, error responses, and concurrent client processing using POSIX threads.

The server supports multiple clients simultaneously while efficiently serving different types of static resources including HTML pages, images, documents, audio, and video files.

---

## Build

```bash
gcc -pthread -o server server.c
```

---

## Run

```bash
./server
```

The server starts on:

```
http://localhost:8080
```

Press: `
Ctrl + C ` to gracefully stop the server.

---

## Usage

The server will:

1. Receive the HTTP request from the client.
2. Parse the requested method and path.
3. Validate the request.
4. Locate the requested resource inside the `www/` directory.
5. Determine the correct MIME type.
6. Send the HTTP response with the requested file.

---

## Project Structure

```
22000534/
├── server.c              # C web server implementation
├── README.md
└── www/                  # Web root directory
    ├── index.html
    ├── features.html
    ├── files.html
    ├── about.html
    ├── contact.html
    ├── style.css
    ├── script.js
    └── assets/
        ├── logo.png
        ├── Server.jpeg
        ├── animation.gif
        ├── gemini-svg.svg
        ├── server-video.mp4
        ├── favicon.ico
        ├── report.pdf
        ├── server.txt
        └── server-info.json
```

---

# Features Implemented

## HTTP Request Handling

- Supports HTTP GET requests.
- Parses:
  - HTTP method
  - Requested path
  - HTTP version
- Removes query parameters before file lookup.
- Returns appropriate responses for invalid requests.

Supported errors:

| Status Code | Description                        |
| ----------- | ----------------------------------- |
| 400         | Bad Request                        |
| 403         | Forbidden (path traversal attempt) |
| 404         | File Not Found                     |
| 501         | Method Not Implemented             |

---

## Static File Serving

The server serves files from the `www/` directory, automatically detecting
the correct MIME type from the file extension:

| Extension    | MIME Type              |
| ------------ | ----------------------- |
| .html / .htm | text/html               |
| .css         | text/css                |
| .js          | application/javascript  |
| .json        | application/json        |
| .txt         | text/plain               |
| .xml         | application/xml         |
| .png         | image/png                |
| .jpg / .jpeg | image/jpeg              |
| .gif         | image/gif                |
| .webp        | image/webp               |
| .ico         | image/x-icon             |
| .svg         | image/svg+xml           |
| .pdf         | application/pdf          |
| .mp3         | audio/mpeg                |
| .mp4         | video/mp4                 |

Files are read using `fopen(filename, "rb")`, so binary formats such as
images, videos, and PDFs are transferred correctly alongside text-based files.

---

# Optimizations Implemented

## 1. Multi-threaded Client Handling

The server uses POSIX threads (`pthread`) to handle multiple clients concurrently.

Each incoming connection:

```
Client Request
       |
       v
    accept()
       |
       v
  Create Thread
       |
       v
 handle_client()
```

Benefits:

- Improves connection handling and concurrency.
- Multiple users can access the server simultaneously.
- A slow client does not block other clients.
- Improved responsiveness compared to a single-threaded server.

---

## 2. Efficient File Transfer Using Buffering

Files are not loaded completely into memory.

Instead, files are transferred in chunks using a 4096-byte buffer:

```
File
 |
 |-- 4096 bytes
 |-- 4096 bytes
 |-- Remaining bytes
 |
Client
```

Benefits:

- Reduced memory usage.
- Supports large files efficiently.
- Allows streaming of media files.

---

## 3. Reliable Data Transmission

A custom `send_all()` function ensures that the complete response is sent.
Since `send()` may transmit only part of the data, the function continues
sending until all bytes are delivered.

`SIGPIPE` is also ignored at startup, so if a client closes the connection
mid-transfer (e.g. navigating away before a page finishes loading), `send()`
simply returns an error instead of terminating the whole server process.

---

## 4. Port Reuse Optimization

Implemented:

```c
SO_REUSEADDR
```

This allows the server to restart quickly without waiting for the previous socket connection to expire.

---

## 5. Client Timeout Handling

Each client connection has a receive timeout:

```
5 seconds
```

This prevents inactive clients from occupying server resources indefinitely.


---

## 6. Security Handling

Implemented protection against directory traversal attacks.

Requests containing:

```
..
```

are rejected with:

```
403 Forbidden
```

This prevents access to files outside the web root directory.

---

## 7. Graceful Shutdown

The server handles:

```
Ctrl + C
```

and closes the listening socket before exiting.

---

# Technologies Used

- C Programming Language
- TCP Socket Programming
- HTTP Protocol
- POSIX Threads (pthread)
- Linux Socket APIs
- File I/O Operations

---

