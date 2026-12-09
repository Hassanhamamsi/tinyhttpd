#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>
#include "utils.h"

/* Hard limits. Every buffer in the parser is sized from these. */
#define MAX_REQUEST_SIZE  8192   /* whole raw request                */
#define MAX_REQUEST_LINE  1024
#define MAX_METHOD_LEN    7
#define MAX_PATH_LEN      512
#define MAX_VERSION_LEN   16
#define MAX_HEADER_NAME   64
#define MAX_HEADER_VALUE  256
#define MAX_HEADERS       20
#define MAX_BODY_SIZE     4096

typedef enum {
    METHOD_GET,
    METHOD_POST,
    METHOD_HEAD,
    METHOD_UNKNOWN
} HttpMethod;

typedef struct {
    char name [MAX_HEADER_NAME];
    char value[MAX_HEADER_VALUE];
} HttpHeader;

typedef struct {
    HttpMethod method;
    char       path[MAX_PATH_LEN];      /* decoded + sanitized, always starts with '/' */
    char       version[MAX_VERSION_LEN];
    HttpHeader headers[MAX_HEADERS];
    size_t     header_count;
    int        content_length;          /* from the header, -1 if absent */
    size_t     body_length;             /* bytes actually received       */
    char      *body;                    /* heap, NUL-terminated, or NULL */
} HttpRequest;

/* Predicate: 1 if buf[0..len) contains "\r\n\r\n" (and stores its index), else 0. */
int has_header_end(const char *buf, size_t len, size_t *pos);

/* Parses raw[0..len). raw is NOT a C string: only len is trusted. */
Error parse_request     (const char *raw, size_t len, HttpRequest *req);
Error parse_request_line(const char *line, size_t len, HttpRequest *req);
Error parse_headers     (const char *block, size_t len, HttpRequest *req);

/* "%41" -> "A". Decodes exactly ONCE. Rejects malformed %XX and %00. */
Error url_decode   (const char *in, char *out, size_t out_size);
/* Rejects "..", dotfiles, backslashes, control chars. Must run AFTER url_decode. */
Error sanitize_path(const char *in, char *out, size_t out_size);

/* Case-insensitive lookup. Returns NULL if the header is absent. */
const char *get_header(const HttpRequest *req, const char *name);

void free_request(HttpRequest *req);

#endif /* PARSER_H */
