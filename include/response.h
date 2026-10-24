#ifndef RESPONSE_H
#define RESPONSE_H

#include <stddef.h>

typedef enum {
    HTTP_200_OK           = 200,
    HTTP_400_BAD_REQUEST  = 400,
    HTTP_403_FORBIDDEN    = 403,
    HTTP_404_NOT_FOUND    = 404,
    HTTP_500_SERVER_ERR   = 500,
    HTTP_501_NOT_IMPL     = 501
} HttpStatus;

/* ── Sending helpers ────────────────────────────────────────────────── */
int send_response     (int fd, HttpStatus status,
                       const char *content_type,
                       const unsigned char *body, size_t body_len);
int send_file_response(int fd, const char *filepath);
int send_error        (int fd, HttpStatus status);

#endif /* RESPONSE_H */
