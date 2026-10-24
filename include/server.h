#ifndef SERVER_H
#define SERVER_H

#include <stdint.h>

#define DEFAULT_PORT    8080
#define MIN_PORT        1024   /* ports < 1024 need root; we refuse them */
#define MAX_PORT        65535
#define BACKLOG         10     /* listen() queue depth                    */

typedef struct {
    int      socket_fd;
    uint16_t port;
    char     root_dir[512];   /* document root — must be validated       */
} ServerConfig;

/* ── Lifecycle ──────────────────────────────────────────────────────── */
int  create_socket    (uint16_t port);
int  start_listening  (int socket_fd);
void run_server       (ServerConfig *config);

/* ── Per-connection ─────────────────────────────────────────────────── */
int  accept_connection(int server_fd);
void close_connection (int client_fd);

#endif /* SERVER_H */
