#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "handler.h"
#include "response.h"

Error is_path_within_root(const char *root, const char *full_path)
{
    if (root == NULL || full_path == NULL)
        return ERR_NULL;

    size_t rlen = strlen(root);
    if (rlen == 0)
        return ERR_INVALID_SIZE;

    /* The '/' check matters: "/srv/www-secret" starts with "/srv/www" but is NOT inside it. */
    if (strncmp(full_path, root, rlen) != 0 || full_path[rlen] != '/')
        return ERR_TRAVERSAL;
    return SUCCESS;
}

Error resolve_file_path(const char *root, const char *uri, char *out, size_t out_size)
{
    if (root == NULL || uri == NULL || out == NULL)
        return ERR_NULL;
    if (out_size == 0)
        return ERR_INVALID_SIZE;
    if (uri[0] != '/')
        return ERR_INVALID_CHAR;

    size_t ulen = strlen(uri);
    const char *suffix = (uri[ulen - 1] == '/') ? "index.html" : "";

    char joined[PATH_MAX];
    int n = snprintf(joined, sizeof joined, "%s%s%s", root, uri, suffix);
    if (n < 0 || (size_t)n >= sizeof joined)
        return ERR_OVERFLOW;

    /* realpath() resolves "..", "." and symlinks. The result is what the kernel
     * would really open, so this is the check that actually matters. */
    char resolved[PATH_MAX];
    if (realpath(joined, resolved) == NULL) {
        if (errno == ENOENT || errno == ENOTDIR)
            return ERR_NOT_FOUND;
        return ERR_FORBIDDEN;
    }

    Error err = is_path_within_root(root, resolved);
    if (err != SUCCESS)
        return err;

    return safe_strncpy(out, resolved, out_size);
}

static void serve(const RequestContext *ctx, const HttpRequest *req, int head_only)
{
    char path[PATH_MAX];
    Error err = resolve_file_path(ctx->root_dir, req->path, path, sizeof path);
    if (err != SUCCESS) {
        if (err == ERR_TRAVERSAL)
            log_warn("blocked path escape: %s", req->path);
        send_error(ctx->client_fd, error_to_status(err));
        return;
    }
    send_file_response(ctx->client_fd, path, head_only);
}

void handle_request(const RequestContext *ctx, const HttpRequest *req)
{
    if (ctx == NULL || req == NULL)
        return;

    switch (req->method) {
    case METHOD_GET:  serve(ctx, req, 0); break;
    case METHOD_HEAD: serve(ctx, req, 1); break;
    case METHOD_POST: send_error(ctx->client_fd, HTTP_405_NOT_ALLOWED); break;
    default:          send_error(ctx->client_fd, HTTP_501_NOT_IMPL);    break;
    }
}
