#!/usr/bin/env python3
"""Sends hostile requests to a live tinyhttpd and checks the status codes.

Usage: python3 tests/attack_tests.py build/tinyhttpd
"""
import os
import socket
import subprocess
import sys
import tempfile
import time

PORT = 18080
BIN = sys.argv[1] if len(sys.argv) > 1 else "build/tinyhttpd"


def raw(data: bytes) -> bytes:
    s = socket.create_connection(("127.0.0.1", PORT), timeout=10)
    try:
        s.sendall(data)
        s.shutdown(socket.SHUT_WR)
        chunks = []
        while True:
            try:
                c = s.recv(65536)
            except ConnectionResetError:
                break
            if not c:
                break
            chunks.append(c)
        return b"".join(chunks)
    finally:
        s.close()


def status(resp: bytes) -> int:
    try:
        return int(resp.split(b" ", 2)[1])
    except (IndexError, ValueError):
        return -1


def get(path: str, extra: bytes = b"", ver: bytes = b"HTTP/1.1") -> bytes:
    return b"GET " + path.encode() + b" " + ver + b"\r\nHost: x\r\n" + extra + b"\r\n"


def main() -> int:
    root = tempfile.mkdtemp(prefix="tinyhttpd-root-")
    with open(os.path.join(root, "index.html"), "w") as f:
        f.write("<h1>hello</h1>")
    os.symlink("/etc", os.path.join(root, "escape"))
    secret_dir = root + "-secret"           # sibling dir sharing the root's prefix
    os.makedirs(secret_dir, exist_ok=True)
    with open(os.path.join(secret_dir, "s.txt"), "w") as f:
        f.write("TOP-SECRET")

    srv = subprocess.Popen([BIN, str(PORT), root], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
    for _ in range(50):
        try:
            socket.create_connection(("127.0.0.1", PORT), timeout=0.2).close()
            break
        except OSError:
            time.sleep(0.1)

    # (name, payload, expected status, bytes that must NOT appear in the reply)
    cases = [
        ("normal GET /",              get("/"), 200, b""),
        ("query string ignored",      get("/index.html?a=1"), 200, b""),
        ("HEAD has no body",          b"HEAD / HTTP/1.1\r\nHost: x\r\n\r\n", 200, b"<h1>"),
        ("missing file",              get("/nope.html"), 404, b""),

        ("traversal ../",             get("/../../../../etc/passwd"), 403, b"root:"),
        ("traversal %2e%2e",          get("/%2e%2e/%2e%2e/etc/passwd"), 403, b"root:"),
        ("traversal ..%2f",           get("/..%2f..%2fetc/passwd"), 403, b"root:"),
        ("double encode %252e",       get("/%252e%252e/etc/passwd"), 404, b"root:"),
        ("backslash %5c",             get("/..%5c..%5cetc/passwd"), 400, b"root:"),
        ("symlink escape",            get("/escape/passwd"), 403, b"root:"),
        ("sibling-prefix dir",        get("/../" + os.path.basename(secret_dir) + "/s.txt"), 403, b"TOP-SECRET"),
        ("dotfile",                   get("/.env"), 403, b""),

        ("NUL byte %00",              get("/index.html%00.jpg"), 400, b""),
        ("CRLF injection %0d%0a",     get("/a%0d%0aSet-Cookie:x=1"), 400, b"Set-Cookie"),
        ("truncated %",               get("/abc%"), 400, b""),
        ("bad hex %zz",               get("/%zz"), 400, b""),

        ("path 600 bytes",            get("/" + "A" * 600), 413, b""),
        ("9000 bytes, no CRLF",       b"A" * 9000, 413, b""),
        ("too many headers",          get("/", b"X-A: 1\r\n" * 30), 413, b""),
        ("header value 400 bytes",    get("/", b"X-Big: " + b"A" * 400 + b"\r\n"), 413, b""),

        ("bad version",               get("/", ver=b"HTTP/9.9"), 501, b""),
        ("lowercase method",          b"get / HTTP/1.1\r\nHost: x\r\n\r\n", 400, b""),
        ("no Host on 1.1",            b"GET / HTTP/1.1\r\n\r\n", 400, b""),
        ("header without colon",      get("/", b"Garbage\r\n"), 400, b""),
        ("folded header",             get("/", b"X-A: 1\r\n  folded\r\n"), 400, b""),
        ("bare LF line endings",      b"GET / HTTP/1.1\nHost: x\n\n", 400, b""),
        ("empty request line",        b"\r\n\r\n", 400, b""),

        ("POST not allowed",          b"POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\n\r\nabc", 405, b""),
        ("unknown method",            b"PUT / HTTP/1.1\r\nHost: x\r\n\r\n", 501, b""),
        ("chunked refused",           get("/", b"Transfer-Encoding: chunked\r\n"), 501, b""),
        ("duplicate Content-Length",  b"POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\nab", 400, b""),
        ("Content-Length negative",   b"POST / HTTP/1.1\r\nHost: x\r\nContent-Length: -5\r\n\r\n", 400, b""),
        ("Content-Length overflow",   b"POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 99999999999999\r\n\r\n", 400, b""),
        ("Content-Length huge",       b"POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 4000000\r\n\r\n", 413, b""),
    ]

    failed = 0
    try:
        for name, payload, want, forbidden in cases:
            resp = raw(payload)
            got = status(resp)
            leaked = bool(forbidden) and forbidden in resp
            ok = got == want and not leaked
            print(f"[{'PASS' if ok else 'FAIL'}] {name:30s} want={want} got={got}"
                  + ("  LEAK!" if leaked else ""))
            failed += 0 if ok else 1

        # the server must still be alive after all that abuse
        alive = status(raw(get("/"))) == 200
        print(f"[{'PASS' if alive else 'FAIL'}] server still alive")
        failed += 0 if alive else 1

        # a client that connects and says nothing must not hang the server forever
        s = socket.create_connection(("127.0.0.1", PORT), timeout=10)
        t0 = time.time()
        data = s.recv(4096)
        dt = time.time() - t0
        ok = status(data) == 408 and dt < 8
        print(f"[{'PASS' if ok else 'FAIL'}] slowloris timeout -> 408 after {dt:.1f}s")
        failed += 0 if ok else 1
        s.close()
    finally:
        srv.terminate()
        srv.wait(timeout=5)

    print(f"\n{len(cases) + 2 - failed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
