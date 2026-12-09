#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include "response.h"

HttpStatus error_to_status(Error err)
{
    switch (err)
    {
    case ERR_TOO_LARGE:
        return HTTP_413_TOO_LARGE;
    case ERR_UNSUPPORTED:
        return HTTP_501_NOT_IMPL;
    case ERR_TRAVERSAL:
    case ERR_FORBIDDEN:
        return HTTP_403_FORBIDDEN;
    case ERR_NOT_FOUND:
        return HTTP_404_NOT_FOUND;
    case ERR_TIMEOUT:
        return HTTP_408_TIMEOUT;
    case ERR_NOMEM:
    case ERR_IO:
        return HTTP_500_SERVER_ERR;
    default:
        return HTTP_400_BAD_REQUEST;
    }
}

static const char *status_text(HttpStatus s)
{
    switch (s)
    {
    case HTTP_200_OK:
        return "OK";
    case HTTP_400_BAD_REQUEST:
        return "Bad Request";
    case HTTP_403_FORBIDDEN:
        return "Forbidden";
    case HTTP_404_NOT_FOUND:
        return "Not Found";
    case HTTP_405_NOT_ALLOWED:
        return "Method Not Allowed";
    case HTTP_408_TIMEOUT:
        return "Request Timeout";
    case HTTP_413_TOO_LARGE:
        return "Payload Too Large";
    case HTTP_500_SERVER_ERR:
        return "Internal Server Error";
    case HTTP_501_NOT_IMPL:
        return "Not Implemented";
    }
    return "Unknown";
}

Error send_all(int fd, const void *buf, size_t len)
{
    const unsigned char *p = buf;
    size_t sent = 0;
    while (sent < len)
    {
        ssize_t n = send(fd, p + sent, len - sent, MSG_NOSIGNAL);
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            return ERR_IO;
        }
        if (n == 0)
            return ERR_IO;
        sent += (size_t)n;
    }
    return SUCCESS;
}

static Error send_headers(int fd, HttpStatus status, const char *content_type, size_t content_length)
{
    char hdr[512];
    int n = snprintf(hdr, sizeof hdr,
                     "HTTP/1.1 %d %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %zu\r\n"
                     "X-Content-Type-Options: nosniff\r\n"
                     "Connection: close\r\n"
                     "\r\n",
                     (int)status, status_text(status), content_type, content_length);
    if (n < 0 || (size_t)n >= sizeof hdr)
        return ERR_OVERFLOW;
    return send_all(fd, hdr, (size_t)n);
}

Error send_response(int fd, HttpStatus status, const char *content_type,
                    const unsigned char *body, size_t body_len, int head_only)
{
    if (content_type == NULL || (body == NULL && body_len > 0))
        return ERR_NULL;

    Error err = send_headers(fd, status, content_type, body_len);
    if (err != SUCCESS || head_only || body_len == 0)
        return err;
    return send_all(fd, body, body_len);
}

Error send_error(int fd, HttpStatus status)
{
    /* The body is built only from our own constants: nothing from the
     * client is ever reflected back (no reflected XSS). */
    char body[160];
    int n = snprintf(body, sizeof body,
                     "<html><body><h1>%d %s</h1></body></html>\n",
                     (int)status, status_text(status));
    if (n < 0 || (size_t)n >= sizeof body)
        return ERR_OVERFLOW;
    return send_response(fd, status, "text/html; charset=utf-8",
                         (const unsigned char *)body, (size_t)n, 0);
}

static const char *mime_for(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (dot == NULL)
        return "application/octet-stream";
    if (str_eq_nocase(dot, ".html") || str_eq_nocase(dot, ".htm"))
        return "text/html; charset=utf-8";
    if (str_eq_nocase(dot, ".css"))
        return "text/css; charset=utf-8";
    if (str_eq_nocase(dot, ".js"))
        return "text/javascript; charset=utf-8";
    if (str_eq_nocase(dot, ".txt"))
        return "text/plain; charset=utf-8";
    if (str_eq_nocase(dot, ".json"))
        return "application/json";
    if (str_eq_nocase(dot, ".png"))
        return "image/png";
    if (str_eq_nocase(dot, ".jpg") || str_eq_nocase(dot, ".jpeg"))
        return "image/jpeg";
    if (str_eq_nocase(dot, ".gif"))
        return "image/gif";
    return "application/octet-stream";
}

Error send_file_response(int fd, const char *filepath, int head_only)
{
    if (filepath == NULL)
        return ERR_NULL;

    /* O_NOFOLLOW: even if a symlink appears after our realpath() check, refuse it */
    int ffd = open(filepath, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (ffd < 0)
    {
        Error e = (errno == ENOENT) ? ERR_NOT_FOUND : ERR_FORBIDDEN;
        send_error(fd, error_to_status(e));
        return e;
    }

    struct stat st;
    if (fstat(ffd, &st) != 0 || !S_ISREG(st.st_mode))
    {
        close(ffd);
        send_error(fd, HTTP_403_FORBIDDEN);
        return ERR_FORBIDDEN;
    }
    if (st.st_size < 0 || (uintmax_t)st.st_size > MAX_FILE_SIZE)
    {
        close(ffd);
        send_error(fd, HTTP_403_FORBIDDEN);
        return ERR_TOO_LARGE;
    }

    size_t remaining = (size_t)st.st_size;
    Error err = send_headers(fd, HTTP_200_OK, mime_for(filepath), remaining);

    unsigned char chunk[4096];
    while (err == SUCCESS && !head_only && remaining > 0)
    {
        size_t want = remaining < sizeof chunk ? remaining : sizeof chunk;
        ssize_t r = read(ffd, chunk, want);
        if (r < 0)
        {
            if (errno == EINTR)
                continue;
            err = ERR_IO;
        }
        else if (r == 0)
        {
            err = ERR_IO; /* file shrank under us */
        }
        else
        {
            err = send_all(fd, chunk, (size_t)r);
            remaining -= (size_t)r;
        }
    }

    close(ffd);
    return err;
}
