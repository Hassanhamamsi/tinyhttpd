#ifndef RESPONSE_H
#define RESPONSE_H

#include <stddef.h>
#include "utils.h"

#define MAX_FILE_SIZE (16u * 1024u * 1024u)

typedef enum {
    HTTP_200_OK           = 200,
    HTTP_400_BAD_REQUEST  = 400,
    HTTP_403_FORBIDDEN    = 403,
    HTTP_404_NOT_FOUND    = 404,
    HTTP_405_NOT_ALLOWED  = 405,
    HTTP_408_TIMEOUT      = 408,
    HTTP_413_TOO_LARGE    = 413,
    HTTP_500_SERVER_ERR   = 500,
    HTTP_501_NOT_IMPL     = 501
} HttpStatus;

HttpStatus error_to_status(Error err);

/* Writes ALL bytes (send() may write less than asked). */
Error send_all(int fd, const void *buf, size_t len);

Error send_response(int fd, HttpStatus status, const char *content_type,
                    const unsigned char *body, size_t body_len, int head_only);
Error send_file_response(int fd, const char *filepath, int head_only);
Error send_error(int fd, HttpStatus status);

#endif /* RESPONSE_H */
