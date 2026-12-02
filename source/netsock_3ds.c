#ifdef __3DS__
#include <3ds.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "netsock.h"

/* The 3DS's end of a NetPipe (netsock.h). */

#define SOC_SIZE 0x100000 /* the socket service's buffer, page-aligned */
#define RESOLVE_STACK 0x8000

/* A host name being looked up on a thread of its own, since the resolver
 * blocks. Both sides hold it (owners 2); whoever lets go last frees it, so
 * a lookup the player gave up on ends harmlessly in the background. */
typedef struct {
    char host[HOSTADDR_HOST_MAX + 1];
    volatile int state; /* 0 looking, 1 found, 2 failed */
    uint32_t ip;
    int owners;
} Resolve;

static u32 *s_soc;
static bool s_up;
static int s_fd = -1;
static Resolve *s_res;
static int s_port;
static const char *s_why; /* why the last pipe failed, if it knows */

static bool soc_up(void)
{
    if (s_up)
        return true;
    if (!s_soc)
        s_soc = memalign(0x1000, SOC_SIZE);
    if (!s_soc)
        return false;
    if (R_FAILED(socInit(s_soc, SOC_SIZE)))
        return false;
    s_up = true;
    return true;
}

static void res_release(Resolve *r)
{
    if (__atomic_sub_fetch(&r->owners, 1, __ATOMIC_ACQ_REL) == 0)
        free(r);
}

static void resolve_entry(void *arg)
{
    Resolve *r = arg;
    struct addrinfo hint, *list = NULL;

    memset(&hint, 0, sizeof hint);
    hint.ai_family = AF_INET;
    hint.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(r->host, NULL, &hint, &list) == 0 && list && list->ai_addr &&
        list->ai_addr->sa_family == AF_INET) {
        r->ip = ntohl(((struct sockaddr_in *)list->ai_addr)->sin_addr.s_addr);
        __atomic_store_n(&r->state, 1, __ATOMIC_RELEASE);
    } else {
        __atomic_store_n(&r->state, 2, __ATOMIC_RELEASE);
    }
    if (list)
        freeaddrinfo(list);
    res_release(r);
}

static bool resolve_start(const char *host)
{
    Resolve *r = calloc(1, sizeof *r);
    s32 prio = 0x30;
    Thread t;

    if (!r)
        return false;
    memcpy(r->host, host, strlen(host) + 1);
    r->owners = 2;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    t = threadCreate(resolve_entry, r, RESOLVE_STACK, prio, -2, true);
    if (!t) {
        free(r);
        return false;
    }
    s_res = r;
    return true;
}

static void resolve_drop(void)
{
    if (s_res)
        res_release(s_res);
    s_res = NULL;
}

/* Start the connection to ip:port (non-blocking). */
static bool begin_connect(uint32_t ip, int port)
{
    struct sockaddr_in to;
    int one = 1, flags;

    s_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (s_fd < 0)
        return false;
    flags = fcntl(s_fd, F_GETFL, 0);
    fcntl(s_fd, F_SETFL, (flags < 0 ? 0 : flags) | O_NONBLOCK);
    setsockopt(s_fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); /* small frames go now */
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET;
    to.sin_port = htons((uint16_t)port);
    to.sin_addr.s_addr = htonl(ip);
    if (connect(s_fd, (struct sockaddr *)&to, sizeof to) < 0 && errno != EINPROGRESS &&
        errno != EWOULDBLOCK && errno != EALREADY) {
        close(s_fd);
        s_fd = -1;
        return false;
    }
    return true;
}

static int s_poll(void *ctx)
{
    struct pollfd p;
    int err = 0;
    socklen_t len = sizeof err;

    (void)ctx;
    if (s_res) { /* still finding the address (the caller's own clock gives up) */
        int st = __atomic_load_n(&s_res->state, __ATOMIC_ACQUIRE);

        if (st == 0)
            return 0;
        if (st == 2) {
            s_why = "SERVER NAME NOT FOUND";
            return -1;
        }
        {
            uint32_t ip = s_res->ip;

            resolve_drop();
            if (!begin_connect(ip, s_port))
                return -1;
        }
        return 0;
    }
    if (s_fd < 0)
        return -1;
    p.fd = s_fd;
    p.events = POLLOUT;
    p.revents = 0;
    if (poll(&p, 1, 0) < 0)
        return -1;
    if (!(p.revents & (POLLOUT | POLLERR | POLLHUP)))
        return 0;
    if (getsockopt(s_fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0 || err != 0)
        return -1;
    return 1;
}

static int s_recv(void *ctx, uint8_t *buf, int cap)
{
    ssize_t n;

    (void)ctx;
    if (s_fd < 0)
        return -1;
    n = recv(s_fd, buf, (size_t)cap, 0);
    if (n > 0)
        return (int)n;
    if (n == 0)
        return -1; /* the server closed it */
    return errno == EAGAIN || errno == EWOULDBLOCK ? 0 : -1;
}

static int s_send(void *ctx, const uint8_t *data, int n)
{
    ssize_t k;

    (void)ctx;
    if (s_fd < 0)
        return -1;
    k = send(s_fd, data, (size_t)n, 0);
    if (k >= 0)
        return (int)k;
    return errno == EAGAIN || errno == EWOULDBLOCK ? 0 : -1;
}

static void s_close(void *ctx)
{
    (void)ctx;
    if (s_res && __atomic_load_n(&s_res->state, __ATOMIC_ACQUIRE) == 0)
        s_why = "COULD NOT LOOK UP THE NAME";
    resolve_drop();
    if (s_fd >= 0)
        close(s_fd);
    s_fd = -1;
}

bool netsock_open(NetPipe *out, const HostAddr *a, const char **why)
{
    s_close(NULL);
    s_why = NULL;
    if (!soc_up()) {
        *why = "NO NETWORK";
        return false;
    }
    s_port = a->port;
    if (a->named ? !resolve_start(a->host) : !begin_connect(a->ip, a->port)) {
        *why = a->named ? "NO NETWORK" : "COULD NOT CONNECT";
        return false;
    }
    out->poll = s_poll;
    out->recv = s_recv;
    out->send = s_send;
    out->close = s_close;
    out->ctx = NULL;
    return true;
}

void netsock_reason(char *out, const char *reason, size_t n)
{
    memcpy(out, reason, n);
    if (s_why && !strcmp(out, "COULD NOT CONNECT") && strlen(s_why) < n)
        memcpy(out, s_why, strlen(s_why) + 1);
}

void netsock_exit(void)
{
    s_close(NULL);
    if (s_up)
        socExit(); /* before its buffer goes */
    s_up = false;
    free(s_soc);
    s_soc = NULL;
}
#endif
