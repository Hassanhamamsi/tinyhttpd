#include <stdio.h>
#include <string.h>
#include "utils.h"

static int passed = 0, failed = 0;
#define CHECK(name, cond) do { \
    if (cond) { passed++; } else { failed++; printf("[FAIL] %s\n", name); } \
} while (0)

int main(void)
{
    uint32_t u = 7;
    uint16_t p = 7;
    int h = 0;
    char buf[8];

    /* str_to_uint */
    CHECK("uint 0",          str_to_uint("0", &u) == SUCCESS && u == 0);
    CHECK("uint 1234",       str_to_uint("1234", &u) == SUCCESS && u == 1234);
    CHECK("uint max",        str_to_uint("4294967295", &u) == SUCCESS && u == UINT32_MAX);
    CHECK("uint max+1",      str_to_uint("4294967296", &u) == ERR_OVERFLOW);
    CHECK("uint huge",       str_to_uint("99999999999999999999", &u) == ERR_OVERFLOW);
    CHECK("uint negative",   str_to_uint("-1", &u) == ERR_INVALID_CHAR);
    CHECK("uint plus",       str_to_uint("+1", &u) == ERR_INVALID_CHAR);
    CHECK("uint space",      str_to_uint(" 1", &u) == ERR_INVALID_CHAR);
    CHECK("uint letters",    str_to_uint("12a", &u) == ERR_INVALID_CHAR);
    CHECK("uint hex",        str_to_uint("0x10", &u) == ERR_INVALID_CHAR);
    CHECK("uint empty",      str_to_uint("", &u) == ERR_EMPTY);
    CHECK("uint NULL str",   str_to_uint(NULL, &u) == ERR_NULL);
    CHECK("uint NULL out",   str_to_uint("1", NULL) == ERR_NULL);
    u = 99; str_to_uint("12a", &u);
    CHECK("uint out untouched on error", u == 99);

    /* str_to_port */
    CHECK("port 8080",       str_to_port("8080", &p) == SUCCESS && p == 8080);
    CHECK("port 1024",       str_to_port("1024", &p) == SUCCESS && p == 1024);
    CHECK("port 65535",      str_to_port("65535", &p) == SUCCESS && p == 65535);
    CHECK("port 65536",      str_to_port("65536", &p) == ERR_INVALID_PORT);
    CHECK("port 80 (root)",  str_to_port("80", &p) == ERR_INVALID_PORT);
    CHECK("port 0",          str_to_port("0", &p) == ERR_INVALID_PORT);
    CHECK("port 70000-trunc",str_to_port("70000", &p) == ERR_INVALID_PORT); /* 70000 & 0xFFFF = 4464 */
    CHECK("port junk",       str_to_port("80x", &p) == ERR_INVALID_CHAR);

    /* hex */
    CHECK("hex 0",  hex_char_to_int('0', &h) == SUCCESS && h == 0);
    CHECK("hex 9",  hex_char_to_int('9', &h) == SUCCESS && h == 9);
    CHECK("hex a",  hex_char_to_int('a', &h) == SUCCESS && h == 10);
    CHECK("hex F",  hex_char_to_int('F', &h) == SUCCESS && h == 15);
    CHECK("hex G",  hex_char_to_int('G', &h) == ERR_INVALID_CHAR);
    CHECK("hex /",  hex_char_to_int('/', &h) == ERR_INVALID_CHAR);   /* '0'-1 */
    CHECK("hex :",  hex_char_to_int(':', &h) == ERR_INVALID_CHAR);   /* '9'+1 */
    CHECK("hex NULL", hex_char_to_int('1', NULL) == ERR_NULL);

    /* safe_strncpy */
    CHECK("copy fits",     safe_strncpy(buf, "abc", sizeof buf) == SUCCESS && strcmp(buf, "abc") == 0);
    CHECK("copy exact",    safe_strncpy(buf, "1234567", sizeof buf) == SUCCESS && strcmp(buf, "1234567") == 0);
    CHECK("copy truncate", safe_strncpy(buf, "12345678", sizeof buf) == ERR_OVERFLOW && strcmp(buf, "1234567") == 0);
    CHECK("copy size 1",   safe_strncpy(buf, "abc", 1) == ERR_OVERFLOW && buf[0] == '\0');
    CHECK("copy size 0",   safe_strncpy(buf, "abc", 0) == ERR_INVALID_SIZE);
    CHECK("copy NULL dst", safe_strncpy(NULL, "abc", 8) == ERR_NULL);
    CHECK("copy NULL src", safe_strncpy(buf, NULL, 8) == ERR_NULL);

    /* nocase */
    CHECK("nocase eq",   str_eq_nocase("Content-LENGTH", "content-length") == 1);
    CHECK("nocase ne",   str_eq_nocase("Host", "Hos") == 0);
    CHECK("nocase NULL", str_eq_nocase(NULL, "x") == 0);

    /* log sanitizer */
    char s[16];
    sanitize_for_log("a\r\nb\x1b[0m", 8, s, sizeof s);
    CHECK("log sanitize", strcmp(s, "a..b.[0m") == 0);

    printf("test_utils: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
