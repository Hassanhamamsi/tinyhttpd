#ifndef HANDLER_H
#define HANDLER_H

#include "parser.h"

typedef struct {
    int         client_fd;
    const char *root_dir;   /* document root (already validated)        */
} RequestContext;

/* ── Dispatcher ─────────────────────────────────────────────────────── */
void handle_request(RequestContext *ctx, HttpRequest *req);
void handle_get    (RequestContext *ctx, HttpRequest *req);

/* ── Path resolution ────────────────────────────────────────────────── */

/* Builds the full filesystem path from root + URI.
 *  Returns 0 on success, -1 if the result would escape root_dir.
 *
 *  VULN CORNER:  Without is_path_safe the attacker can request
 *                "GET /../../../etc/passwd HTTP/1.1"               */
int  resolve_file_path(const char *root, const char *uri,
                       char *out, size_t out_size);
int  is_path_safe     (const char *root, const char *full_path);

#endif /* HANDLER_H */
