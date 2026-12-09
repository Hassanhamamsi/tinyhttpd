#ifndef UTILS_H
#define UTILS_H

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#define MIN_PORT 1024   /* ports < 1024 need root: we refuse them */
#define MAX_PORT 65535  /* 2^16 - 1, the largest value a uint16_t can hold */

/* One error type for the whole project. 0 = success, negative = failure. */
typedef enum {
    SUCCESS          =   0,
    ERR_NULL         =  -1,
    ERR_EMPTY        =  -2,
    ERR_OVERFLOW     =  -3,
    ERR_INVALID_CHAR =  -4,
    ERR_INVALID_SIZE =  -5,
    ERR_INVALID_PORT =  -6,
    ERR_TOO_LARGE    =  -7,
    ERR_BAD_REQUEST  =  -8,
    ERR_UNSUPPORTED  =  -9,
    ERR_TRAVERSAL    = -10,
    ERR_NOT_FOUND    = -11,
    ERR_FORBIDDEN    = -12,
    ERR_IO           = -13,
    ERR_NOMEM        = -14,
    ERR_TIMEOUT      = -15
} Error;

const char *error_to_string(Error err);

/* Copies at most max_size-1 bytes and ALWAYS NUL-terminates.
 * Returns ERR_OVERFLOW (dst still valid, but truncated) if src did not fit. */
Error safe_strncpy(char *dst, const char *src, size_t max_size);

/* Strict decimal parsing: digits only, no sign, no spaces, overflow-checked.
 * *out is modified ONLY on success. */
Error str_to_uint(const char *str, uint32_t *out);
Error str_to_port(const char *str, uint16_t *out);

/* '0'-'9','a'-'f','A'-'F'  ->  0..15 */
Error hex_char_to_int(char c, int *out);

/* ASCII-only case-insensitive compare. Returns 1 if equal, 0 otherwise. */
int str_eq_nocase(const char *a, const char *b);

/* Copies up to len bytes of untrusted data into out, replacing every
 * non-printable byte with '.'. Use before logging anything from a client
 * (prevents log injection via \r\n and terminal escape sequences). */
void sanitize_for_log(const char *in, size_t len, char *out, size_t out_size);

void log_info (const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void log_warn (const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void log_error(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif /* UTILS_H */
