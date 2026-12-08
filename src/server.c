#define _POSIX_C_SOURCE 200809L
#include "monitor.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define DEFAULT_PORT 8080
#define REQUEST_SIZE 4096
#define RESPONSE_SIZE 65536

typedef struct { int fd; } client_arg_t;

static void send_response(int fd, int status, const char *reason,
                          const char *content_type, const char *body) {
    char header[1024];
    size_t body_len = strlen(body);
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "Access-Control-Allow-Origin: *\r\n\r\n",
        status, reason, content_type, body_len);
    if (hlen > 0) (void)send(fd, header, (size_t)hlen, 0);
    (void)send(fd, body, body_len, 0);
}

static void *handle_client(void *arg) {
    client_arg_t *client = arg;
    int fd = client->fd;
    free(client);

    char request[REQUEST_SIZE] = {0};
    ssize_t received = recv(fd, request, sizeof(request) - 1, 0);
    if (received <= 0) {
        close(fd);
        return NULL;
    }

    char method[16] = {0}, path[256] = {0};
    if (sscanf(request, "%15s %255s", method, path) != 2) {
        send_response(fd, 400, "Bad Request", "text/plain", "Bad request\n");
        close(fd);
        return NULL;
    }

    if (strcmp(method, "GET") != 0) {
        send_response(fd, 405, "Method Not Allowed", "text/plain", "Only GET is supported\n");
        close(fd);
        return NULL;
    }

    if (strcmp(path, "/health") == 0) {
        send_response(fd, 200, "OK", "application/json", "{\"status\":\"ok\"}\n");
    } else if (strcmp(path, "/") == 0) {
        const char *body =
            "{\"application\":\"Network Monitor\","
            "\"endpoints\":[\"/health\",\"/system\",\"/stats\",\"/metrics\"]}\n";
        send_response(fd, 200, "OK", "application/json", body);
    } else if (strcmp(path, "/system") == 0 ||
               strcmp(path, "/stats") == 0 ||
               strcmp(path, "/metrics") == 0) {
        system_stats_t stats;
        char *body = calloc(1, RESPONSE_SIZE);
        if (!body || collect_system_stats(&stats) != 0) {
            free(body);
            send_response(fd, 500, "Internal Server Error", "text/plain",
                          "Unable to collect Linux system statistics\n");
        } else {
            if (strcmp(path, "/system") == 0)
                format_system_json(&stats, body, RESPONSE_SIZE);
            else if (strcmp(path, "/stats") == 0)
                format_stats_json(&stats, body, RESPONSE_SIZE);
            else
                format_prometheus(&stats, body, RESPONSE_SIZE);
            const char *type = strcmp(path, "/metrics") == 0
                ? "text/plain; version=0.0.4; charset=utf-8"
                : "application/json";
            send_response(fd, 200, "OK", type, body);
            free(body);
        }
    } else {
        send_response(fd, 404, "Not Found", "application/json",
                      "{\"error\":\"not_found\"}\n");
    }

    close(fd);
    return NULL;
}

int main(int argc, char **argv) {
    int port = DEFAULT_PORT;
    if (argc > 1) {
        char *end = NULL;
        long p = strtol(argv[1], &end, 10);
        if (!end || *end || p < 1 || p > 65535) {
            fprintf(stderr, "Usage: %s [port 1-65535]\n", argv[0]);
            return EXIT_FAILURE;
        }
        port = (int)p;
    }

    signal(SIGPIPE, SIG_IGN);

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(server_fd);
        return EXIT_FAILURE;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(server_fd);
        return EXIT_FAILURE;
    }
    if (listen(server_fd, 128) < 0) {
        perror("listen");
        close(server_fd);
        return EXIT_FAILURE;
    }

    printf("Network Monitor listening on 0.0.0.0:%d\n", port);
    printf("Endpoints: /health /system /stats /metrics\n");

    for (;;) {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        int client_fd = accept(server_fd, (struct sockaddr *)&peer, &peer_len);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }

        client_arg_t *arg = malloc(sizeof(*arg));
        if (!arg) {
            close(client_fd);
            continue;
        }
        arg->fd = client_fd;

        pthread_t thread;
        if (pthread_create(&thread, NULL, handle_client, arg) != 0) {
            close(client_fd);
            free(arg);
            continue;
        }
        pthread_detach(thread);
    }

    close(server_fd);
    return EXIT_SUCCESS;
}
