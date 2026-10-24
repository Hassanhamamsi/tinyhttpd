# tinyhttpd

A minimal HTTP/1.1 server written in C for **learning secure coding**.

## Build
```
make
```

## Run
```
./tinyhttpd 8080
```

## Test Parser
```
make tests
```

## Project Layout
```
tinyhttpd/
├── include/        # header files (API contracts + size limits)
│   ├── utils.h
│   ├── parser.h
│   ├── server.h
│   ├── handler.h
│   └── response.h
├── src/            # implementation
│   ├── main.c
│   ├── utils.c
│   ├── parser.c
│   ├── server.c
│   ├── handler.c
│   └── response.c
├── www/            # document root
├── tests/          # unit tests
└── Makefile
```

## Security features
- All buffer sizes explicit (no unbounded copies)
- URL decode with double-decode protection
- Path traversal mitigation via `sanitize_path()`
- Integer overflow-safe header parsing
- Stack protector + FORTIFY_SOURCE + RELRO linker flags
