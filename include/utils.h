#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>
#include <stdint.h>

/* ── Safe string helpers ─────────────────────────────────────────────────
 *
 *  WHY:  strcpy/sprintf have NO bound checking → classic buffer overflow.
 *        We wrap everything so the size is ALWAYS explicit.
 */
int  safe_strncpy(char *dst, const char *src, size_t dst_size);

/* ── Numeric conversion (secure) ────────────────────────────────────────
 *
 *  WHY:  atoi() returns 0 on error AND on "0" — you can't tell them apart.
 *        str_to_uint / str_to_port return an error code explicitly.
 *
 *  VULN CORNER:  atoi("99999999999") silently wraps → wrong port / length.
 *                Our versions detect that and fail.
 */
int  str_to_uint(const char *str, unsigned int *out);
int  str_to_port(const char *str, uint16_t *out);

/* ── Hex helper (for URL decode) ────────────────────────────────────────
 *
 *  '%41' → 'A'.  Returns -1 on invalid hex char.
 */
int  hex_char_to_int(char c);

/* ── Validation helpers ─────────────────────────────────────────────────
 *
 *  WHY:  rejecting unexpected characters early is the cheapest defence.
 *        Never assume the caller filtered input before you.
 */
int  is_printable_ascii(const char *str, size_t len);

/* ── Logging ────────────────────────────────────────────────────────────
 *
 *  Uses printf-style format strings.
 *  log_error writes to stderr; others to stdout.
 */
void log_info (const char *fmt, ...);
void log_warn (const char *fmt, ...);
void log_error(const char *fmt, ...);

#endif /* UTILS_H */
