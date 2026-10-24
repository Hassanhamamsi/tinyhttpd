/*
 * test_parser.c — manual unit tests for parser.c
 *
 * Compile separately:
 *   gcc -Wall -g -I../include ../src/parser.c ../src/utils.c test_parser.c -o test_parser
 *   ./test_parser
 */

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../include/parser.h"

static int passed = 0, failed = 0;

#define TEST(name, cond)                              \
    do {                                              \
        if (cond) { printf("[PASS] %s\n", name); passed++; }  \
        else      { printf("[FAIL] %s\n", name); failed++; }  \
    } while(0)

int main(void)
{
    char out[512];

    /* ── url_decode ── */
    /* TODO: fill in after you implement url_decode() */
    /* TEST("url_decode basic",  url_decode("%41%42%43", out, sizeof(out)) == 0 && strcmp(out,"ABC") == 0); */
    /* TEST("url_decode slash",  url_decode("%2F",       out, sizeof(out)) == 0 && strcmp(out,"/")   == 0); */

    /* ── sanitize_path ── */
    /* TODO: fill in after you implement sanitize_path() */
    /* TEST("no traversal",      sanitize_path("/../etc/passwd", out, sizeof(out)) == -1); */

    printf("\nResults: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
