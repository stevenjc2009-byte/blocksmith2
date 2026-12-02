#ifdef __3DS__
#include <3ds.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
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

static u32 *s_soc;
static bool s_up;
static int s_fd = -1;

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

static int s_poll(void *ctx)
{
    struct pollfd p;
    int err = 0;
    socklen_t len = sizeof err;

    (void)ctx;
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
    if (s_fd >= 0)
        close(s_fd);
    s_fd = -1;
}

bool netsock_open(NetPipe *out, uint32_t ip, int port, const char **why)
{
    struct sockaddr_in to;
    int one = 1, flags;

    s_close(NULL);
    if (!soc_up()) {
        *why = "NO NETWORK";
        return false;
    }
    s_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (s_fd < 0) {
        *why = "NO NETWORK";
        return false;
    }
    flags = fcntl(s_fd, F_GETFL, 0);
    fcntl(s_fd, F_SETFL, (flags < 0 ? 0 : flags) | O_NONBLOCK);
    setsockopt(s_fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); /* small frames go now */
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET;
    to.sin_port = htons((uint16_t)port);
    to.sin_addr.s_addr = htonl(ip);
    if (connect(s_fd, (struct sockaddr *)&to, sizeof to) < 0 && errno != EINPROGRESS &&
        errno != EWOULDBLOCK && errno != EALREADY) {
        s_close(NULL);
        *why = "COULD NOT CONNECT";
        return false;
    }
    out->poll = s_poll;
    out->recv = s_recv;
    out->send = s_send;
    out->close = s_close;
    out->ctx = NULL;
    return true;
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
