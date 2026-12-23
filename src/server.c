/* Single-client loopback UI. No directory mapping or general proxy. */
#include "agent.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
#define shut closesocket
#else
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
typedef int Sock;
#define INVALID_SOCKET (-1)
#define shut close
#endif
static int transmit(Sock s, const char *p, size_t n) {
    while (n) {
        int k = (int)send(s, p, (int)n, 0);
        if (k <= 0)
            return 0;
        p += k;
        n -= (size_t)k;
    }
    return 1;
}
static void reply(Sock s, int status, const char *body, int html) {
    char head[480];
    snprintf(head, sizeof head,
             "HTTP/1.1 %d %s\r\nContent-Type: %s; charset=utf-8\r\nCache-Control: "
             "no-store\r\nX-Frame-Options: DENY\r\nX-Content-Type-Options: "
             "nosniff\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
             status, status == 200 ? "OK" : "Error", html ? "text/html" : "application/json",
             strlen(body));
    transmit(s, head, strlen(head));
    transmit(s, body, strlen(body));
}
static void client(Sock s, Tools *tools) {
    static Stamp latest;
    char msg[8192] = {0};
    int n = 0;
#ifdef _WIN32
    DWORD timeout = 5000;
#else
    struct timeval timeout = {5, 0};
#endif
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof timeout);
    while (!strstr(msg, "\r\n\r\n")) {
        int k = (int)recv(s, msg + n, (int)sizeof msg - n - 1, 0);
        if (k <= 0)
            return;
        n += k;
        msg[n] = 0;
    }
    /* Header names are case-insensitive. Ignore content after the empty line. */
    char *end = strstr(msg, "\r\n\r\n");
    end[2] = 0;
    for (char *line = strstr(msg, "\r\n") + 2; line < end;) {
        char *finish = strstr(line, "\r\n");
        if (!finish) {
            reply(s, 400, "{}", 0);
            return;
        }
        for (char *p = line; p < finish && *p != ':'; p++)
            *p = (char)tolower((unsigned char)*p);
        line = finish + 2;
    }
    if (!strstr(msg, "\r\nhost: 127.0.0.1:8765\r\n")) {
        reply(s, 403, "{}", 0);
        return;
    }
    if (!strncmp(msg, "GET / HTTP/", 11) || !strncmp(msg, "GET /START.html HTTP/", 21)) {
        FILE *f = fopen("START.html", "rb");
        if (!f) {
            reply(s, 404, "{}", 0);
            return;
        }
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        rewind(f);
        char *page = size > 0 && size < 15000000 ? malloc((size_t)size + 1) : NULL;
        if (page && fread(page, 1, size, f) == (size_t)size) {
            page[size] = 0;
            reply(s, 200, page, 1);
        } else
            reply(s, 500, "{}", 0);
        free(page);
        fclose(f);
        return;
    }
    if (!strstr(msg, "\r\norigin: http://127.0.0.1:8765\r\n") ||
        !strstr(msg, "\r\nx-sorae-run: 1\r\n")) {
        reply(s, 403, "{}", 0);
        return;
    }
    if (!strncmp(msg, "POST /run HTTP/", 15)) {
        char *out = NULL;
        int wait;
        if (!live_once(tools, &out, &wait, &latest)) {
            reply(s, 503, "{\"error\":\"configuration\"}", 0);
            return;
        }
        reply(s, 200, out, 0);
        free(out);
        return;
    }
    Stamp t;
    int choice;
    if (sscanf(msg, "POST /feedback/%lld/%d", &t, &choice) == 2 && latest && t == latest &&
        feedback(t, choice)) {
        reply(s, 200, "{\"ok\":true}", 0);
        return;
    }
    reply(s, 400, "{}", 0);
}
int serve(Tools *tools) {
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w))
        return 1;
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    Sock s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons(8765);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
#ifndef _WIN32
    int enabled = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof enabled);
#endif
    if (s == INVALID_SOCKET || bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 5)) {
        fputs("Cannot open 127.0.0.1:8765\n", stderr);
        return 1;
    }
    puts("Open http://127.0.0.1:8765/  |  Ctrl+C to stop");
    fflush(stdout);
    for (;;) {
        Sock c = accept(s, NULL, NULL);
        if (c == INVALID_SOCKET)
            break;
        client(c, tools);
        shut(c);
    }
    shut(s);
    return 0;
}
