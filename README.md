# tinyhttpd

A small HTTP/1.1 static file server in C, written to practice **secure parsing** and
to understand *why* parsers are where memory-corruption and traversal bugs live.

It is a learning project, not production software: single-threaded, GET/HEAD only,
bound to `127.0.0.1`.

## Build & run

```bash
make                      # hardened release build  -> build/tinyhttpd
./build/tinyhttpd 8080 ./www
curl -i http://127.0.0.1:8080/
```

```bash
make test                 # 96 unit tests (utils + parser)
make attack               # 36 hostile requests against a live server
make SAN=1 test attack    # same, under AddressSanitizer + UBSan
```

## How a request flows

```
recv() raw bytes ──► has_header_end ──► parse_request
                                          ├─ parse_request_line ─► url_decode ─► sanitize_path
                                          └─ parse_headers      ─► str_to_uint (Content-Length)
                    ──► handle_request ─► resolve_file_path (realpath + root check)
                    ──► send_file_response ─► send_all
```

| File | Responsibility |
|------|----------------|
| `src/utils.c`    | `Error` codes, bounded copy, strict number parsing, hex, log sanitizer |
| `src/parser.c`   | request line, headers, URL decoding, path sanitizing, body |
| `src/handler.c`  | method dispatch, path -> file resolution, "is it inside the root?" |
| `src/response.c` | status lines, full-write `send_all`, file streaming, MIME types |
| `src/server.c`   | socket lifecycle, timeouts, signals, one-request-per-connection loop |

## Security decisions

| Surface | Defense | Where |
|---------|---------|-------|
| Raw bytes are not a C string | every parser function takes an explicit `len` | `parse_request` |
| Oversized input | hard caps for request, line, path, header name/value, header count, body | `parser.h` |
| Integer parsing | digits-only, overflow-checked, output untouched on failure (no `atoi`) | `str_to_uint` |
| Content-Length lies | body copy is `min(claimed, received)`; duplicates, negatives, huge values rejected | `parse_request`, `parse_headers` |
| Request smuggling | `Transfer-Encoding` refused, duplicate `Content-Length` refused, bare CR/LF/NUL in headers refused, obs-fold refused | `parse_headers` |
| URL decoding | decode **once**, then validate; `%00` and malformed `%XX` rejected | `url_decode` |
| Path traversal | `..` / dotfiles / `\` / control chars rejected, **then** `realpath()` + prefix check including the `/` boundary, **then** `O_NOFOLLOW` | `sanitize_path`, `resolve_file_path`, `send_file_response` |
| Log injection | client bytes are escaped before logging | `sanitize_for_log` |
| Reflected content | error pages contain only server-side constants | `send_error` |
| Slowloris | 5 s receive/send timeouts | `handle_client` |
| Partial writes / SIGPIPE | `send_all` loop, `MSG_NOSIGNAL`, `SIGPIPE` ignored | `response.c`, `server.c` |
| Exposure | binds to loopback only | `create_socket` |
| Exploit mitigations | `-fstack-protector-strong`, `_FORTIFY_SOURCE=2`, PIE, full RELRO, NX stack | `Makefile` |

## Known limitations (on purpose)

- One connection at a time: a slow client can occupy the server for up to the timeout.
- `realpath()` then `open()` has a small TOCTOU window; `O_NOFOLLOW` only covers the last component.
- No TLS, no keep-alive, no range requests, no POST handling.

## Learning exercises

See [`docs/EXERCISES.md`](docs/EXERCISES.md): break each defense on purpose,
catch it with AddressSanitizer / GDB, and fix it.

## License

MIT
