#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include "handler.h"
#include "parser.h"
#include "response.h"
#include "server.h"

static volatile sig_atomic_t g_running = 1;

static void on_signal(int sig)
{
    (void)sig;
    g_running = 0;          /* only async-signal-safe work in a handler */
}

int create_socket(uint16_t port)
{
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        log_error("socket: %s", strerror(errno));
        return -1;
    }

    int yes = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) < 0) {
        log_error("setsockopt: %s", strerror(errno));
        close(fd);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   /* 127.0.0.1 only: safe default */
    addr.sin_port        = htons(port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        log_error("bind: %s", strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

int start_listening(int socket_fd)
{
    if (listen(socket_fd, BACKLOG) < 0) {
        log_error("listen: %s", strerror(errno));
        return -1;
    }
    return 0;
}

int accept_connection(int server_fd)
{
    int fd = accept(server_fd, NULL, NULL);
    if (fd < 0 && errno != EINTR)
        log_error("accept: %s", strerror(errno));
    return fd;
}

void close_connection(int client_fd)
{
    /* Graceful close: tell the peer we are done, then swallow a bounded amount of
     * leftover input. Closing with unread data makes the kernel send RST, which
     * can destroy the error response before the client reads it. */
    shutdown(client_fd, SHUT_WR);

    struct timeval tv = { .tv_sec = 1, .tv_usec = 0 };
    setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);

    char sink[4096];
    for (int i = 0; i < 16; i++) {
        ssize_t n = recv(client_fd, sink, sizeof sink, 0);
        if (n <= 0)
            break;
    }
    close(client_fd);
}

/* Reads until the blank line that ends the headers, or fails.
 * buf is raw bytes, NOT a C string. */
static Error read_request(int fd, char *buf, size_t cap, size_t *out_len)
{
    size_t total = 0;

    while (total < cap) {
        ssize_t n = recv(fd, buf + total, cap - total, 0);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return ERR_TIMEOUT;
            return ERR_IO;
        }
        if (n == 0)
            break;                           /* peer closed */
        total += (size_t)n;

        if (has_header_end(buf, total, NULL))
            break;
    }

    *out_len = total;
    if (total == 0)
        return ERR_EMPTY;
    if (!has_header_end(buf, total, NULL))
        return (total >= cap) ? ERR_TOO_LARGE : ERR_BAD_REQUEST;
    return SUCCESS;
}

static void handle_client(int fd, const ServerConfig *cfg)
{
    struct timeval tv = { .tv_sec = RECV_TIMEOUT_SEC, .tv_usec = 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);   /* slowloris guard */
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);

    char buf[MAX_REQUEST_SIZE];
    size_t len = 0;

    Error err = read_request(fd, buf, sizeof buf, &len);
    if (err == ERR_EMPTY)
        return;                              /* connect-and-close: nothing to answer */
    if (err != SUCCESS) {
        char safe[81];
        sanitize_for_log(buf, len < 80 ? len : 80, safe, sizeof safe);
        log_warn("read failed (%s): \"%s\"", error_to_string(err), safe);
        send_error(fd, error_to_status(err));
        return;
    }

    HttpRequest req;
    err = parse_request(buf, len, &req);
    if (err != SUCCESS) {
        char safe[81];
        sanitize_for_log(buf, len < 80 ? len : 80, safe, sizeof safe);
        log_warn("rejected (%s): \"%s\"", error_to_string(err), safe);
        send_error(fd, error_to_status(err));
        return;
    }

    log_info("%s %s", req.method == METHOD_GET ? "GET" :
                      req.method == METHOD_HEAD ? "HEAD" :
                      req.method == METHOD_POST ? "POST" : "OTHER", req.path);

    RequestContext ctx = { .client_fd = fd, .root_dir = cfg->root_dir };
    handle_request(&ctx, &req);
    free_request(&req);
}

Error run_server(const ServerConfig *config)
{
    if (config == NULL)
        return ERR_NULL;

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;               /* no SA_RESTART: accept() must wake up */
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    struct sigaction ign;
    memset(&ign, 0, sizeof ign);
    ign.sa_handler = SIG_IGN;
    sigemptyset(&ign.sa_mask);
    sigaction(SIGPIPE, &ign, NULL);

    int sfd = create_socket(config->port);
    if (sfd < 0)
        return ERR_IO;
    if (start_listening(sfd) != 0) {
        close(sfd);
        return ERR_IO;
    }
    log_info("listening on http://127.0.0.1:%u  root=%s", config->port, config->root_dir);

    while (g_running) {
        int cfd = accept_connection(sfd);
        if (cfd < 0)
            continue;
        handle_client(cfd, config);
        close_connection(cfd);
    }

    log_info("shutting down");
    close(sfd);
    return SUCCESS;
}
