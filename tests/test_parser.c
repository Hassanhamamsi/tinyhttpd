#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.h"

static int passed = 0, failed = 0;
#define CHECK(name, cond) do { \
    if (cond) { passed++; } else { failed++; printf("[FAIL] %s\n", name); } \
} while (0)

#define PARSE(str, req) parse_request((str), strlen(str), &(req))

int main(void)
{
    char out[64];
    HttpRequest r;

    /* url_decode */
    CHECK("dec plain",      url_decode("/a/b", out, sizeof out) == SUCCESS && strcmp(out, "/a/b") == 0);
    CHECK("dec %41",        url_decode("%41%42", out, sizeof out) == SUCCESS && strcmp(out, "AB") == 0);
    CHECK("dec %2f",        url_decode("a%2Fb", out, sizeof out) == SUCCESS && strcmp(out, "a/b") == 0);
    CHECK("dec lowercase",  url_decode("%2f", out, sizeof out) == SUCCESS && strcmp(out, "/") == 0);
    CHECK("dec once only",  url_decode("%252e", out, sizeof out) == SUCCESS && strcmp(out, "%2e") == 0);
    CHECK("dec %00",        url_decode("a%00b", out, sizeof out) == ERR_INVALID_CHAR);
    CHECK("dec trunc %",    url_decode("abc%", out, sizeof out) == ERR_INVALID_CHAR);
    CHECK("dec trunc %4",   url_decode("abc%4", out, sizeof out) == ERR_INVALID_CHAR);
    CHECK("dec bad hex",    url_decode("%zz", out, sizeof out) == ERR_INVALID_CHAR);
    CHECK("dec exact fit",  url_decode("abcd", out, 5) == SUCCESS);
    CHECK("dec overflow",   url_decode("abcde", out, 5) == ERR_OVERFLOW);
    CHECK("dec size 0",     url_decode("a", out, 0) == ERR_INVALID_SIZE);
    CHECK("dec NULL",       url_decode(NULL, out, sizeof out) == ERR_NULL);

    /* sanitize_path */
    CHECK("san ok",         sanitize_path("/a/b.html", out, sizeof out) == SUCCESS && strcmp(out, "/a/b.html") == 0);
    CHECK("san root",       sanitize_path("/", out, sizeof out) == SUCCESS);
    CHECK("san ..",         sanitize_path("/../etc/passwd", out, sizeof out) == ERR_TRAVERSAL);
    CHECK("san mid ..",     sanitize_path("/a/../../b", out, sizeof out) == ERR_TRAVERSAL);
    CHECK("san trailing ..",sanitize_path("/a/..", out, sizeof out) == ERR_TRAVERSAL);
    CHECK("san ...ok",      sanitize_path("/a/...b", out, sizeof out) == ERR_FORBIDDEN);
    CHECK("san a..b ok",    sanitize_path("/a..b", out, sizeof out) == SUCCESS);
    CHECK("san dotfile",    sanitize_path("/.env", out, sizeof out) == ERR_FORBIDDEN);
    CHECK("san backslash",  sanitize_path("/a\\b", out, sizeof out) == ERR_INVALID_CHAR);
    CHECK("san ctrl",       sanitize_path("/a\nb", out, sizeof out) == ERR_INVALID_CHAR);
    CHECK("san relative",   sanitize_path("a/b", out, sizeof out) == ERR_INVALID_CHAR);
    CHECK("san overflow",   sanitize_path("/aaaaaaaa", out, 5) == ERR_OVERFLOW);

    /* full requests */
    CHECK("req ok",
          PARSE("GET /index.html HTTP/1.1\r\nHost: x\r\n\r\n", r) == SUCCESS
          && r.method == METHOD_GET && strcmp(r.path, "/index.html") == 0
          && r.header_count == 1 && r.content_length == -1);
    free_request(&r);

    CHECK("req query stripped",
          PARSE("GET /a.html?x=1#f HTTP/1.1\r\nHost: x\r\n\r\n", r) == SUCCESS
          && strcmp(r.path, "/a.html") == 0);
    free_request(&r);

    CHECK("req 1.0 no host ok",
          PARSE("GET / HTTP/1.0\r\n\r\n", r) == SUCCESS);
    free_request(&r);

    CHECK("req 1.1 no host",   PARSE("GET / HTTP/1.1\r\n\r\n", r) == ERR_BAD_REQUEST);
    CHECK("req encoded ..",    PARSE("GET /%2e%2e/x HTTP/1.1\r\nHost: x\r\n\r\n", r) == ERR_TRAVERSAL);
    CHECK("req nul in line",   parse_request("GET /a\0b HTTP/1.1\r\nHost: x\r\n\r\n", 32, &r) == ERR_INVALID_CHAR);
    CHECK("req bad version",   PARSE("GET / HTTP/9.9\r\nHost: x\r\n\r\n", r) == ERR_UNSUPPORTED);
    CHECK("req lowercase mth", PARSE("get / HTTP/1.1\r\nHost: x\r\n\r\n", r) == ERR_INVALID_CHAR);
    CHECK("req long method",   PARSE("GETGETGETGET / HTTP/1.1\r\nHost: x\r\n\r\n", r) == ERR_BAD_REQUEST);
    CHECK("req no target",     PARSE("GET  HTTP/1.1\r\nHost: x\r\n\r\n", r) == ERR_BAD_REQUEST);
    CHECK("req no terminator", PARSE("GET / HTTP/1.1\r\nHost: x\r\n", r) == ERR_BAD_REQUEST);
    CHECK("req bare LF",       PARSE("GET / HTTP/1.1\nHost: x\n\n", r) == ERR_BAD_REQUEST);
    CHECK("req empty",         parse_request("", 0, &r) == ERR_EMPTY);
    CHECK("req NULL",          parse_request(NULL, 5, &r) == ERR_NULL);
    CHECK("req header no colon", PARSE("GET / HTTP/1.1\r\nHost x\r\n\r\n", r) == ERR_BAD_REQUEST);
    CHECK("req header bad name", PARSE("GET / HTTP/1.1\r\nHo st: x\r\n\r\n", r) == ERR_INVALID_CHAR);
    CHECK("req folded header",   PARSE("GET / HTTP/1.1\r\nHost: x\r\n y\r\n\r\n", r) == ERR_BAD_REQUEST);
    CHECK("req bare CR in hdr",  PARSE("GET / HTTP/1.1\r\nHost: x\ry\r\n\r\n", r) == ERR_INVALID_CHAR);
    CHECK("req chunked",         PARSE("GET / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n", r) == ERR_UNSUPPORTED);

    /* Content-Length */
    CHECK("cl duplicate",  PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\nab", r) == ERR_BAD_REQUEST);
    CHECK("cl negative",   PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: -1\r\n\r\n", r) == ERR_BAD_REQUEST);
    CHECK("cl overflow",   PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 99999999999\r\n\r\n", r) == ERR_BAD_REQUEST);
    CHECK("cl too big",    PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5000\r\n\r\n", r) == ERR_TOO_LARGE);
    CHECK("cl junk",       PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5x\r\n\r\n", r) == ERR_BAD_REQUEST);

    CHECK("body exact",
          PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\n\r\nabc", r) == SUCCESS
          && r.body_length == 3 && memcmp(r.body, "abc", 4) == 0);
    free_request(&r);

    CHECK("body shorter than header claims",
          PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 100\r\n\r\nabc", r) == SUCCESS
          && r.content_length == 100 && r.body_length == 3);
    free_request(&r);

    CHECK("body longer than header claims",
          PARSE("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 2\r\n\r\nabcdef", r) == SUCCESS
          && r.body_length == 2);
    free_request(&r);

    /* too many headers */
    {
        char big[2048] = "GET / HTTP/1.1\r\nHost: x\r\n";
        for (int i = 0; i < MAX_HEADERS + 5; i++)
            strcat(big, "X-A: 1\r\n");
        strcat(big, "\r\n");
        CHECK("too many headers", PARSE(big, r) == ERR_TOO_LARGE);
    }

    /* oversize header value */
    {
        char big[2048] = "GET / HTTP/1.1\r\nHost: x\r\nX-Big: ";
        memset(big + strlen(big), 'A', 400);
        strcat(big, "\r\n\r\n");
        CHECK("header value too long", PARSE(big, r) == ERR_TOO_LARGE);
    }

    /* oversize path */
    {
        char big[2048] = "GET /";
        memset(big + strlen(big), 'A', 600);
        strcat(big, " HTTP/1.1\r\nHost: x\r\n\r\n");
        CHECK("path too long", PARSE(big, r) == ERR_TOO_LARGE);
    }

    printf("test_parser: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
