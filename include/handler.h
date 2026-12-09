#ifndef HANDLER_H
#define HANDLER_H

#include "parser.h"
#include "utils.h"

typedef struct {
    int         client_fd;
    const char *root_dir;   /* canonical (realpath'd) document root, no trailing '/' */
} RequestContext;

void handle_request(const RequestContext *ctx, const HttpRequest *req);

/* root + uri -> canonical absolute path that is guaranteed to be inside root. */
Error resolve_file_path (const char *root, const char *uri, char *out, size_t out_size);
Error is_path_within_root(const char *root, const char *full_path);

#endif /* HANDLER_H */
