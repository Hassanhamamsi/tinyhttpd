#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>
#include <stddef.h>


typedef enum {
    SUCCESS         = 0,
    ERR_NULL        = -1,
    ERR_EMPTY       = -2,
    ERR_OVERFLOW    = -3,
    ERR_INVALID_CHAR= -4,
    ERR_INVALID_SIZE= -5,
    ERR_INVALID_PORT= -6



} Error;

Error safe_strncpy(char *dst, const char *src, size_t max_size);

Error str_to_uint(const char *str, uint32_t *out);

Error str_to_port(const char *str, uint16_t *out);

Error hex_char_to_int(char character, int *out);


#endif