#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "sock.h"

#include <string.h>

/* mp-: TCP for the server and the bots (sock.h). */

#ifdef _WIN32
#define FD_SETSIZE 128
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#define WOULD_BLOCK(e) ((e) == WSAEWOULDBLOCK || (e) == WSAENOTCONN)
static int last_error(void)
{
    return WSAGetLastError();
}
#define SEND_FLAGS 0
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define WOULD_BLOCK(e) ((e) == EAGAIN || (e) == EWOULDBLOCK || (e) == EINTR || (e) == ENOTCONN)
static int last_error(void)
{
    return errno;
}
#define SEND_FLAGS MSG_NOSIGNAL
#define closesocket close
#endif

bool sock_start(void)
{
#ifdef _WIN32
    WSADATA d;

    return WSAStartup(MAKEWORD(2, 2), &d) == 0;
#else
    return true;
#endif
}

void sock_stop(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

static void quick(Sock s)
{
    int one = 1;

    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
#ifdef _WIN32
    {
        u_long nb = 1;

        ioctlsocket(s, FIONBIO, &nb);
    }
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
}

static void addr_of(struct sockaddr_in *a, uint32_t ip, int port)
{
    memset(a, 0, sizeof *a);
    a->sin_family = AF_INET;
    a->sin_addr.s_addr = htonl(ip);
    a->sin_port = htons((unsigned short)port);
}

Sock sock_listen(uint32_t ip, int port)
{
    struct sockaddr_in a;
    Sock s = (Sock)socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;

    if (s == SOCK_NONE)
        return SOCK_NONE;
#ifndef _WIN32
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); /* restart at once */
#else
    (void)one;
#endif
    addr_of(&a, ip, port);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 16) != 0) {
        closesocket(s);
        return SOCK_NONE;
    }
    quick(s);
    return s;
}

Sock sock_accept(Sock l, uint32_t *ip)
{
    struct sockaddr_in a;
    socklen_t n = sizeof a;
    Sock s = (Sock)accept(l, (struct sockaddr *)&a, &n);

    if (s == SOCK_NONE)
        return SOCK_NONE;
    *ip = ntohl(a.sin_addr.s_addr);
    quick(s);
    return s;
}

bool sock_resolve(const char *host, uint32_t *ip)
{
    struct addrinfo hint, *list;
    bool ok = false;

    memset(&hint, 0, sizeof hint);
    hint.ai_family = AF_INET;
    hint.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, NULL, &hint, &list) != 0)
        return false;
    if (list && list->ai_addr && list->ai_addr->sa_family == AF_INET) {
        *ip = ntohl(((struct sockaddr_in *)list->ai_addr)->sin_addr.s_addr);
        ok = true;
    }
    freeaddrinfo(list);
    return ok;
}

Sock sock_connect(uint32_t ip, int port)
{
    struct sockaddr_in a;
    Sock s = (Sock)socket(AF_INET, SOCK_STREAM, 0);

    if (s == SOCK_NONE)
        return SOCK_NONE;
    addr_of(&a, ip, port);
    if (connect(s, (struct sockaddr *)&a, sizeof a) != 0) { /* blocking: then non-blocking */
        closesocket(s);
        return SOCK_NONE;
    }
    quick(s);
    return s;
}

int sock_read(Sock s, void *buf, int n)
{
    int k = (int)recv(s, buf, n, 0);

    if (k > 0)
        return k;
    if (k == 0)
        return -1; /* closed */
    return WOULD_BLOCK(last_error()) ? 0 : -1;
}

int sock_write(Sock s, const void *buf, int n)
{
    int k = (int)send(s, buf, n, SEND_FLAGS);

    if (k >= 0)
        return k;
    return WOULD_BLOCK(last_error()) ? 0 : -1;
}

void sock_close(Sock s)
{
    if (s != SOCK_NONE)
        closesocket(s);
}

void sock_wait(const Sock *s, const bool *want_write, int n, int ms)
{
    fd_set r, w;
    struct timeval tv;
    int i, top = 0;

    FD_ZERO(&r);
    FD_ZERO(&w);
    for (i = 0; i < n && i < FD_SETSIZE; i++) {
        if (s[i] == SOCK_NONE)
            continue;
        FD_SET(s[i], &r);
        if (want_write && want_write[i])
            FD_SET(s[i], &w);
        if ((int)s[i] > top)
            top = (int)s[i];
    }
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
#ifdef _WIN32
    if (r.fd_count == 0) { /* winsock's select needs a socket */
        Sleep((DWORD)ms);
        return;
    }
#endif
    select(top + 1, &r, &w, NULL, &tv);
}

int sock_local_addrs(uint32_t *out, int max)
{
    int n = 0;
#ifdef _WIN32
    char host[256];
    struct addrinfo hint, *list, *p;

    memset(&hint, 0, sizeof hint);
    hint.ai_family = AF_INET;
    if (gethostname(host, sizeof host) != 0 || getaddrinfo(host, NULL, &hint, &list) != 0)
        return 0;
    for (p = list; p && n < max; p = p->ai_next) {
        uint32_t ip = ntohl(((struct sockaddr_in *)p->ai_addr)->sin_addr.s_addr);

        if (ip >> 24 != 127)
            out[n++] = ip;
    }
    freeaddrinfo(list);
#else
    struct ifaddrs *list, *p;

    if (getifaddrs(&list) != 0)
        return 0;
    for (p = list; p && n < max; p = p->ifa_next) {
        uint32_t ip;

        if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET || !(p->ifa_flags & IFF_UP))
            continue;
        ip = ntohl(((struct sockaddr_in *)p->ifa_addr)->sin_addr.s_addr);
        if (ip >> 24 != 127)
            out[n++] = ip;
    }
    freeifaddrs(list);
#endif
    return n;
}

double sock_now(void)
{
#ifdef _WIN32
    LARGE_INTEGER f, c;

    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
#else
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
#endif
}

void sock_sleep_ms(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000L};

    nanosleep(&t, NULL);
#endif
}
