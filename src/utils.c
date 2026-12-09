#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "utils.h"

const char *error_to_string(Error err)
{
    switch (err) {
    case SUCCESS:          return "success";
    case ERR_NULL:         return "null pointer";
    case ERR_EMPTY:        return "empty input";
    case ERR_OVERFLOW:     return "overflow / does not fit";
    case ERR_INVALID_CHAR: return "invalid character";
    case ERR_INVALID_SIZE: return "invalid size";
    case ERR_INVALID_PORT: return "port out of range";
    case ERR_TOO_LARGE:    return "input too large";
    case ERR_BAD_REQUEST:  return "malformed request";
    case ERR_UNSUPPORTED:  return "unsupported feature";
    case ERR_TRAVERSAL:    return "path traversal attempt";
    case ERR_NOT_FOUND:    return "not found";
    case ERR_FORBIDDEN:    return "forbidden";
    case ERR_IO:           return "I/O error";
    case ERR_NOMEM:        return "out of memory";
    case ERR_TIMEOUT:      return "timeout";
    }
    return "unknown error";
}

Error safe_strncpy(char *dst, const char *src, size_t max_size)
{
    if (dst == NULL || src == NULL)
        return ERR_NULL;
    if (max_size == 0)
        return ERR_INVALID_SIZE;

    size_t i = 0;
    while (src[i] != '\0' && i < max_size - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';                 /* always terminate */

    if (src[i] != '\0')            /* src had more: silent truncation is a bug source */
        return ERR_OVERFLOW;
    return SUCCESS;
}

Error str_to_uint(const char *str, uint32_t *out)
{
    if (str == NULL || out == NULL)
        return ERR_NULL;
    if (str[0] == '\0')
        return ERR_EMPTY;

    uint32_t result = 0;

    for (size_t i = 0; str[i] != '\0'; i++) {
        if (str[i] < '0' || str[i] > '9')
            return ERR_INVALID_CHAR;

        uint32_t digit = (uint32_t)(str[i] - '0');

        /* result*10 + digit <= UINT32_MAX  <=>  result <= (UINT32_MAX - digit) / 10 */
        if (result > (UINT32_MAX - digit) / 10)
            return ERR_OVERFLOW;

        result = result * 10 + digit;
    }

    *out = result;                 /* only touched on full success */
    return SUCCESS;
}

Error str_to_port(const char *str, uint16_t *out)
{
    if (out == NULL)
        return ERR_NULL;

    uint32_t temp = 0;
    Error err = str_to_uint(str, &temp);
    if (err != SUCCESS)
        return err;

    if (temp < MIN_PORT || temp > MAX_PORT)
        return ERR_INVALID_PORT;

    *out = (uint16_t)temp;         /* safe: range-checked above */
    return SUCCESS;
}

Error hex_char_to_int(char c, int *out)
{
    if (out == NULL)
        return ERR_NULL;

    if (c >= '0' && c <= '9')
        *out = c - '0';
    else if (c >= 'a' && c <= 'f')
        *out = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F')
        *out = c - 'A' + 10;
    else
        return ERR_INVALID_CHAR;

    return SUCCESS;
}

static char ascii_lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

int str_eq_nocase(const char *a, const char *b)
{
    if (a == NULL || b == NULL)
        return 0;
    while (*a != '\0' && *b != '\0') {
        if (ascii_lower(*a) != ascii_lower(*b))
            return 0;
        a++;
        b++;
    }
    return *a == *b;
}

void sanitize_for_log(const char *in, size_t len, char *out, size_t out_size)
{
    if (out == NULL || out_size == 0)
        return;
    size_t n = 0;
    if (in != NULL) {
        for (size_t i = 0; i < len && n < out_size - 1; i++, n++) {
            unsigned char c = (unsigned char)in[i];
            out[n] = (c >= 0x20 && c <= 0x7e) ? (char)c : '.';
        }
    }
    out[n] = '\0';
}

static void vlog(FILE *f, const char *level, const char *fmt, va_list ap)
    __attribute__((format(printf, 3, 0)));

static void vlog(FILE *f, const char *level, const char *fmt, va_list ap)
{
    char ts[32] = "?";
    time_t now = time(NULL);
    struct tm tmv;
    if (localtime_r(&now, &tmv) != NULL)
        strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tmv);

    fprintf(f, "[%s] %-5s ", ts, level);
    vfprintf(f, fmt, ap);
    fputc('\n', f);
    fflush(f);
}

void log_info(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog(stdout, "INFO", fmt, ap);
    va_end(ap);
}

void log_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog(stderr, "WARN", fmt, ap);
    va_end(ap);
}

void log_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog(stderr, "ERROR", fmt, ap);
    va_end(ap);
}
