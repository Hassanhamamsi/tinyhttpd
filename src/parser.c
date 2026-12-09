#include <stdlib.h>
#include <string.h>
#include "parser.h"

/* ───────────── small helpers ───────────── */

int has_header_end(const char *buf, size_t len, size_t *pos)
{
    if (buf == NULL || len < 4)
        return 0;
    for (size_t i = 0; i + 3 < len; i++) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' &&
            buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            if (pos != NULL)
                *pos = i;
            return 1;
        }
    }
    return 0;
}


static size_t find_crlf(const char *p, size_t len)
{
    for (size_t i = 0; i + 1 < len; i++)
        if (p[i] == '\r' && p[i + 1] == '\n')
            return i;
    return len;
}


static int is_token_char(char c)
{
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
        return 1;
    return strchr("!#$%&'*+-.^_`|~", c) != NULL && c != '\0';
}

/* ───────────── url_decode / sanitize_path ───────────── */

Error url_decode(const char *in, char *out, size_t out_size)
{
    if (in == NULL || out == NULL)
        return ERR_NULL;
    if (out_size == 0)
        return ERR_INVALID_SIZE;
    out[0] = '\0';

    size_t o = 0;
    for (size_t i = 0; in[i] != '\0'; i++) {
        char c = in[i];

        if (c == '%') {
            /* in[i+1] is checked first, so in[i+2] is never read past the NUL */
            if (in[i + 1] == '\0' || in[i + 2] == '\0')
                return ERR_INVALID_CHAR;

            int hi, lo;
            if (hex_char_to_int(in[i + 1], &hi) != SUCCESS ||
                hex_char_to_int(in[i + 2], &lo) != SUCCESS)
                return ERR_INVALID_CHAR;

            int value = hi * 16 + lo;
            if (value == 0)                 /* %00: NUL-byte injection */
                return ERR_INVALID_CHAR;

            c = (char)value;
            i += 2;
        }

        if (o + 1 >= out_size)              /* keep room for the terminator */
            return ERR_OVERFLOW;
        out[o++] = c;
    }
    out[o] = '\0';
    return SUCCESS;
}

Error sanitize_path(const char *in, char *out, size_t out_size)
{
    if (in == NULL || out == NULL)
        return ERR_NULL;
    if (out_size == 0)
        return ERR_INVALID_SIZE;
    out[0] = '\0';

    if (in[0] != '/')
        return ERR_INVALID_CHAR;
    if (strlen(in) >= out_size)
        return ERR_OVERFLOW;

    for (size_t i = 0; in[i] != '\0'; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c < 0x20 || c == 0x7f || c == '\\')
            return ERR_INVALID_CHAR;
    }

    size_t i = 0;
    while (in[i] != '\0') {
        if (in[i] == '/') {
            i++;
            continue;
        }
        size_t start = i;
        while (in[i] != '\0' && in[i] != '/')
            i++;
        size_t seglen = i - start;

        if (in[start] == '.') {
            if (seglen == 2 && in[start + 1] == '.')
                return ERR_TRAVERSAL;
            return ERR_FORBIDDEN;           /* ".", ".env", ".git", ... */
        }
    }

    return safe_strncpy(out, in, out_size);
}

/* ───────────── request line ───────────── */

Error parse_request_line(const char *line, size_t len, HttpRequest *req)
{
    if (line == NULL || req == NULL)
        return ERR_NULL;
    if (len == 0)
        return ERR_EMPTY;
    if (len > MAX_REQUEST_LINE)
        return ERR_TOO_LARGE;
    if (memchr(line, '\0', len) != NULL)    /* embedded NUL would truncate later */
        return ERR_INVALID_CHAR;

    size_t i = 0;

    /* method */
    size_t start = i;
    while (i < len && line[i] != ' ')
        i++;
    size_t mlen = i - start;
    if (i >= len || mlen == 0 || mlen > MAX_METHOD_LEN)
        return ERR_BAD_REQUEST;

    char method[MAX_METHOD_LEN + 1];
    for (size_t k = 0; k < mlen; k++) {
        if (line[start + k] < 'A' || line[start + k] > 'Z')
            return ERR_INVALID_CHAR;
        method[k] = line[start + k];
    }
    method[mlen] = '\0';

    if (strcmp(method, "GET") == 0)        req->method = METHOD_GET;
    else if (strcmp(method, "HEAD") == 0)  req->method = METHOD_HEAD;
    else if (strcmp(method, "POST") == 0)  req->method = METHOD_POST;
    else                                   req->method = METHOD_UNKNOWN;

    i++;                                    /* skip the space */

    /* request target */
    char raw[MAX_PATH_LEN];
    start = i;
    while (i < len && line[i] != ' ')
        i++;
    size_t plen = i - start;
    if (i >= len || plen == 0)
        return ERR_BAD_REQUEST;
    if (plen >= sizeof raw)
        return ERR_TOO_LARGE;
    memcpy(raw, line + start, plen);
    raw[plen] = '\0';

    i++;                                    /* skip the space */

    /* version = everything left */
    size_t vlen = len - i;
    if (vlen == 0)
        return ERR_BAD_REQUEST;
    if (vlen >= MAX_VERSION_LEN)
        return ERR_TOO_LARGE;
    memcpy(req->version, line + i, vlen);
    req->version[vlen] = '\0';

    if (strcmp(req->version, "HTTP/1.1") != 0 && strcmp(req->version, "HTTP/1.0") != 0)
        return ERR_UNSUPPORTED;

    /* strip ?query and #fragment BEFORE decoding (a decoded %3F is data, not a delimiter) */
    char *cut = strpbrk(raw, "?#");
    if (cut != NULL)
        *cut = '\0';

    char decoded[MAX_PATH_LEN];
    Error err = url_decode(raw, decoded, sizeof decoded);   /* decode ONCE */
    if (err != SUCCESS)
        return err;

    return sanitize_path(decoded, req->path, sizeof req->path);  /* then validate */
}

/* ───────────── headers ───────────── */

Error parse_headers(const char *block, size_t len, HttpRequest *req)
{
    if (block == NULL || req == NULL)
        return ERR_NULL;

    size_t pos = 0;
    while (pos < len) {
        const char *line = block + pos;
        size_t remain = len - pos;
        size_t llen = find_crlf(line, remain);
        if (llen == remain || llen == 0)
            return ERR_BAD_REQUEST;

        /* bare CR / LF / NUL inside a line = header injection / smuggling */
        for (size_t k = 0; k < llen; k++)
            if (line[k] == '\r' || line[k] == '\n' || line[k] == '\0')
                return ERR_INVALID_CHAR;

        if (line[0] == ' ' || line[0] == '\t')      /* obsolete line folding */
            return ERR_BAD_REQUEST;

        size_t colon = 0;
        while (colon < llen && line[colon] != ':')
            colon++;
        if (colon == 0 || colon == llen)
            return ERR_BAD_REQUEST;
        if (colon >= MAX_HEADER_NAME)
            return ERR_TOO_LARGE;
        for (size_t k = 0; k < colon; k++)
            if (!is_token_char(line[k]))
                return ERR_INVALID_CHAR;

        size_t vs = colon + 1;
        while (vs < llen && (line[vs] == ' ' || line[vs] == '\t'))
            vs++;
        size_t ve = llen;
        while (ve > vs && (line[ve - 1] == ' ' || line[ve - 1] == '\t'))
            ve--;
        size_t vlen = ve - vs;
        if (vlen >= MAX_HEADER_VALUE)
            return ERR_TOO_LARGE;
        if (req->header_count >= MAX_HEADERS)
            return ERR_TOO_LARGE;

        HttpHeader *h = &req->headers[req->header_count];
        memcpy(h->name, line, colon);
        h->name[colon] = '\0';
        memcpy(h->value, line + vs, vlen);
        h->value[vlen] = '\0';
        req->header_count++;

        if (str_eq_nocase(h->name, "Transfer-Encoding"))
            return ERR_UNSUPPORTED;                 /* we never implement chunked */

        if (str_eq_nocase(h->name, "Content-Length")) {
            if (req->content_length != -1)          /* duplicate: request smuggling */
                return ERR_BAD_REQUEST;
            uint32_t cl;
            Error err = str_to_uint(h->value, &cl);
            if (err != SUCCESS)
                return ERR_BAD_REQUEST;
            if (cl > MAX_BODY_SIZE)
                return ERR_TOO_LARGE;
            req->content_length = (int)cl;          /* safe: <= MAX_BODY_SIZE */
        }

        pos += llen + 2;
    }
    return SUCCESS;
}

const char *get_header(const HttpRequest *req, const char *name)
{
    if (req == NULL || name == NULL)
        return NULL;
    for (size_t i = 0; i < req->header_count; i++)
        if (str_eq_nocase(req->headers[i].name, name))
            return req->headers[i].value;
    return NULL;
}

/* ───────────── whole request ───────────── */

Error parse_request(const char *raw, size_t len, HttpRequest *req)
{
    if (raw == NULL || req == NULL)
        return ERR_NULL;
    if (len == 0)
        return ERR_EMPTY;
    if (len > MAX_REQUEST_SIZE)
        return ERR_TOO_LARGE;

    memset(req, 0, sizeof *req);
    req->method = METHOD_UNKNOWN;
    req->content_length = -1;

    size_t hdr_end;
    if (!has_header_end(raw, len, &hdr_end))
        return ERR_BAD_REQUEST;

    size_t line_end = find_crlf(raw, len);      /* always <= hdr_end here */

    Error err = parse_request_line(raw, line_end, req);
    if (err != SUCCESS)
        return err;

    if (hdr_end > line_end) {
        /* header lines, each with its CRLF, up to and including the last one */
        err = parse_headers(raw + line_end + 2, hdr_end - line_end, req);
        if (err != SUCCESS)
            return err;
    }

    if (strcmp(req->version, "HTTP/1.1") == 0 && get_header(req, "Host") == NULL)
        return ERR_BAD_REQUEST;                 /* RFC 7230: Host is mandatory */

    size_t body_start = hdr_end + 4;            /* <= len, guaranteed by has_header_end */
    size_t avail = len - body_start;

    if (req->content_length > 0) {
        size_t want = (size_t)req->content_length;
        size_t n = avail < want ? avail : want; /* never trust the header over reality */

        req->body = malloc(n + 1);
        if (req->body == NULL)
            return ERR_NOMEM;
        memcpy(req->body, raw + body_start, n);
        req->body[n] = '\0';
        req->body_length = n;
    }
    return SUCCESS;
}

void free_request(HttpRequest *req)
{
    if (req == NULL)
        return;
    free(req->body);
    req->body = NULL;
    req->body_length = 0;
}
