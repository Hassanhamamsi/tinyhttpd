/*
 * main.c — entry point
 *
 * Responsibilities:
 *   1. Parse & validate the port argument          ← str_to_port()
 *   2. Fill ServerConfig safely                    ← safe_strncpy()
 *   3. Hand off to run_server()
 *
 * SECURE NOTE:
 *   Never trust argv[] directly.  argv[1] could be
 *   "99999", "-1", or a 10-MB string — validate first.
 */

#include <stdio.h>
#include <stdlib.h>
#include "server.h"
#include "utils.h"

int main(int argc, char *argv[])
{
    ServerConfig config;
    uint16_t port = DEFAULT_PORT;

    /* ── 1. Port argument ──────────────────────────────────────── */
    if (argc == 2) {
        if (str_to_port(argv[1], &port) != 0) {
            fprintf(stderr, "Usage: %s [port 1024-65535]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    /* ── 2. Fill config ────────────────────────────────────────── */
    config.socket_fd = -1;
    config.port      = port;

    /* TODO: accept root_dir from argv[2] and validate it exists   */
    safe_strncpy(config.root_dir, "./www", sizeof(config.root_dir));

    /* ── 3. Run ────────────────────────────────────────────────── */
    log_info("tinyhttpd starting on port %d  root=%s", port, config.root_dir);
    run_server(&config);

    return EXIT_SUCCESS;
}
