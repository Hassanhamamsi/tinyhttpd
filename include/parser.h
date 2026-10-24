#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>

/* ── Size limits — NEVER skip these ────────────────────────────────────
 *
 *  VULN CORNER:  No upper bound on request size → attacker sends 1 GB →
 *                malloc fails or heap is exhausted (DoS).
 *                Explicit caps here are part of the security model.
 */
#define MAX_METHOD_LEN    8
#define MAX_PATH_LEN      512
#define MAX_VERSION_LEN   16
#define MAX_HEADER_NAME   64
#define MAX_HEADER_VALUE  1024
#define MAX_HEADERS       50
#define MAX_REQUEST_SIZE  8192   /* 8 KB hard cap on raw request */

/* ── HTTP Method ────────────────────────────────────────────────────── */
typedef enum {
    METHOD_GET     = 0,
    METHOD_POST    = 1,
    METHOD_HEAD    = 2,
    METHOD_UNKNOWN = 3
} HttpMethod;

/* ── Single header key/value pair ───────────────────────────────────── */
typedef struct {
    char name [MAX_HEADER_NAME ];
    char value[MAX_HEADER_VALUE];
} HttpHeader;

/* ── Parsed HTTP request ────────────────────────────────────────────── */
typedef struct {
    HttpMethod  method;
    char        path   [MAX_PATH_LEN   ];
    char        version[MAX_VERSION_LEN];
    HttpHeader  headers[MAX_HEADERS    ];
    size_t      header_count;
    int         content_length;   /* -1 = not present */
    char       *body;             /* heap-alloc'd; may be NULL */
} HttpRequest;

/* ── Parse error codes ──────────────────────────────────────────────── */
typedef enum {
    PARSE_OK              = 0,
    PARSE_ERR_EMPTY       = 1,
    PARSE_ERR_METHOD      = 2,
    PARSE_ERR_PATH        = 3,
    PARSE_ERR_VERSION     = 4,
    PARSE_ERR_HEADERS     = 5,
    PARSE_ERR_TOO_LARGE   = 6,
    PARSE_ERR_INVALID_CHAR= 7
} ParseError;

/* ── Public API ─────────────────────────────────────────────────────── */

/* Top-level: parses the whole raw request buffer.                       */
ParseError parse_request     (const char *raw, size_t len, HttpRequest *req);

/* Internal helpers (also exposed for unit-testing).                     */
ParseError parse_request_line(const char *line, HttpRequest *req);
ParseError parse_headers     (const char *block, HttpRequest *req);

/* Path safety:
 *   url_decode   : '%41' → 'A'  (returns 0 on success, -1 on bad input)
 *   sanitize_path: removes ".." components to stop directory traversal   */
int url_decode    (const char *in, char *out, size_t out_size);
int sanitize_path (const char *in, char *out, size_t out_size);

void free_request (HttpRequest *req);

#endif /* PARSER_H */
