#include <3ds.h>
#include <curl/curl.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

#include "bgjob.h"
#include "update_ca.h"
#include "update_net.h"
#include "update_pem.h"

/* The update check's network and install (update_net.h): libcurl with
 * mbedtls, TLS 1.2, the server's certificate and name checked against
 * update_ca.h's roots. */

#define BODY_MAX (128 * 1024) /* a longer reply is cut, so it reads as BAD */
#define BUF_SIZE (64 * 1024)  /* libcurl's read size, written on as it comes */
#define SOC_SIZE 0x40000      /* the socket service's buffer */
#define SOCK_BUF (48 * 1024)  /* each socket's send and receive buffer */
#define WHERE_MAX 2048        /* the longest link followed: a file server's signed link is ~1000 */

typedef enum { JOB_NONE, JOB_CHECK, JOB_INSTALL } JobKind;

/* What one fetch's body goes to. A body is only taken on status 200. */
typedef struct {
    CURL *h;
    bool install;  /* into the installer, else into buf */
    char *buf;     /* the check's reply, BODY_MAX long */
    size_t n;
    Handle cia;    /* the install's, once begun */
    bool begun;
    u32 done;
} Sink;

static JobKind s_kind;        /* the job started and not collected */
static UpdVersion s_game;     /* the check's: the running game's version */
static UpdCheck s_check;      /* what the check found */
static char s_url[UPD_URL_MAX]; /* the install's .cia */
static char s_where[WHERE_MAX]; /* the link asked for now (after redirects) */
static char s_agent[48];      /* the User-Agent */
static u32 s_done, s_total;   /* the install's progress (__atomic) */
static int s_cancel;          /* stop the install at its next block (__atomic) */
static char *s_pem;           /* the roots, as PEM, while a job runs */
static void *s_soc;           /* the socket service's buffer, likewise */

static bool cancelled(void)
{
    return __atomic_load_n(&s_cancel, __ATOMIC_ACQUIRE) != 0;
}

static long status_of(CURL *h)
{
    long code = 0;

    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
    return code;
}

static size_t on_body(char *p, size_t size, size_t count, void *ud)
{
    Sink *k = ud;
    size_t len = size * count;
    u32 wrote = 0;

    if (status_of(k->h) != 200)
        return len; /* a redirect's or an error's page: dropped */
    if (!k->install) {
        size_t room = BODY_MAX - k->n;
        size_t take = len < room ? len : room;

        memcpy(k->buf + k->n, p, take);
        k->n += take;
        return len; /* past BODY_MAX the rest is dropped: the reply reads BAD */
    }
    if (cancelled())
        return 0;
    if (!k->begun) {
        if (R_FAILED(AM_StartCiaInstall(MEDIATYPE_SD, &k->cia)))
            return 0;
        k->begun = true;
    }
    if (R_FAILED(FSFILE_Write(k->cia, &wrote, k->done, p, (u32)len, 0)) || wrote != len)
        return 0;
    k->done += (u32)len;
    __atomic_store_n(&s_done, k->done, __ATOMIC_RELEASE);
    return len;
}

/* The total size, and the stop: nonzero ends the transfer. */
static int on_progress(void *ud, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal,
                       curl_off_t ulnow)
{
    Sink *k = ud;

    (void)dlnow;
    (void)ultotal;
    (void)ulnow;
    if (k->install && dltotal > 0 && status_of(k->h) == 200)
        __atomic_store_n(&s_total, (u32)dltotal, __ATOMIC_RELEASE);
    return cancelled();
}

static int on_socket(void *ud, curl_socket_t fd, curlsocktype purpose)
{
    int size = SOCK_BUF;

    (void)ud;
    (void)purpose;
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &size, sizeof size);
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &size, sizeof size);
    return CURL_SOCKOPT_OK;
}

/* One request to s_where, not following a redirect; on a redirect
 * s_where becomes its link. */
static CURLcode request(Sink *k, const char *accept, long *status)
{
    struct curl_blob ca = { s_pem, strlen(s_pem), 0 };
    struct curl_slist *hdr = NULL;
    char line[64];
    CURLcode res;
    CURL *h = curl_easy_init();

    if (h == NULL)
        return CURLE_FAILED_INIT;
    k->h = h;
    snprintf(line, sizeof line, "Accept: %s", accept);
    hdr = curl_slist_append(hdr, line);
    curl_easy_setopt(h, CURLOPT_URL, s_where);
    curl_easy_setopt(h, CURLOPT_USERAGENT, s_agent);
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, hdr);
    curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L); /* every hop is checked here */
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(h, CURLOPT_SSLVERSION, (long)CURL_SSLVERSION_TLSv1_2);
    curl_easy_setopt(h, CURLOPT_CAINFO_BLOB, &ca);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, (long)UPD_TIMEOUT_S);
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L); /* UPD_TIMEOUT_S without a byte: gives up */
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, (long)UPD_TIMEOUT_S);
    curl_easy_setopt(h, CURLOPT_BUFFERSIZE, (long)BUF_SIZE);
    curl_easy_setopt(h, CURLOPT_SOCKOPTFUNCTION, on_socket);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, on_body);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, k);
    curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, on_progress);
    curl_easy_setopt(h, CURLOPT_XFERINFODATA, k);
    res = curl_easy_perform(h);
    *status = status_of(h);
    if (res == CURLE_OK && upd_is_redirect((int)*status)) {
        char *next = NULL;

        curl_easy_getinfo(h, CURLINFO_REDIRECT_URL, &next);
        if (next == NULL || strlen(next) >= sizeof s_where)
            res = CURLE_TOO_MANY_REDIRECTS; /* a redirect to nowhere */
        else
            strcpy(s_where, next);
    }
    curl_slist_free_all(hdr);
    curl_easy_cleanup(h);
    return res;
}

/* GET url, following up to UPD_REDIRECTS redirects: CURLE_OK with *status
 * the last reply's (whatever it is). Every link must be to GitHub's hosts
 * (upd_url_host_ok), checked before it is asked for. */
static CURLcode fetch(Sink *k, const char *url, const char *accept, long *status)
{
    int hop;

    snprintf(s_where, sizeof s_where, "%s", url);
    for (hop = 0; hop <= UPD_REDIRECTS; hop++) {
        CURLcode res;

        if (!upd_url_host_ok(s_where))
            return CURLE_BAD_FUNCTION_ARGUMENT;
        res = request(k, accept, status);
        if (res != CURLE_OK || !upd_is_redirect((int)*status))
            return res;
    }
    return CURLE_TOO_MANY_REDIRECTS;
}

/* The roots as PEM, the socket service and libcurl, for one job: false
 * if any is not there (net_down(false) then undoes what was). */
static bool net_up(void)
{
    size_t need = upd_pem_size() + 1;

    s_pem = malloc(need);
    s_soc = memalign(0x1000, SOC_SIZE);
    if (s_pem == NULL || s_soc == NULL || upd_pem_build(s_pem, need) == 0)
        return false;
    if (R_FAILED(socInit(s_soc, SOC_SIZE)))
        return false;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        socExit();
        return false;
    }
    return true;
}

static void net_down(bool up)
{
    if (up) {
        curl_global_cleanup();
        socExit(); /* before its buffer goes */
    }
    free(s_soc);
    free(s_pem);
    s_soc = NULL;
    s_pem = NULL;
}

static int check_job(void *arg)
{
    Sink k = { 0 };
    long status = 0;
    bool up = net_up();

    (void)arg;
    k.buf = malloc(BODY_MAX);
    if (!up || k.buf == NULL ||
        fetch(&k, UPD_RELEASE_URL, "application/vnd.github+json", &status) != CURLE_OK)
        status = 0; /* no reply, or one cut short */
    upd_check_reply(&s_check, (int)status, k.buf, k.n, &s_game);
    free(k.buf);
    net_down(up);
    return 1;
}

static int install_job(void *arg)
{
    Sink k = { 0 };
    long status = 0;
    bool up = net_up(), ok = false;

    (void)arg;
    k.install = true;
    if (up && R_SUCCEEDED(amInit())) {
        CURLcode res = fetch(&k, s_url, "application/octet-stream", &status);

        if (k.begun) {
            if (res == CURLE_OK && status == 200 && k.done > 0)
                ok = R_SUCCEEDED(AM_FinishCiaInstall(k.cia)); /* takes the handle */
            else
                AM_CancelCIAInstall(k.cia); /* the game stays as it was */
        }
        amExit();
    }
    net_down(up);
    return ok;
}

bool updnet_check_start(const UpdVersion *game)
{
    if (s_kind != JOB_NONE || bgjob_started())
        return false;
    s_game = *game;
    snprintf(s_agent, sizeof s_agent, "Blocksmith2/%d.%d.%d (Nintendo 3DS)", game->major,
             game->minor, game->micro);
    s_kind = JOB_CHECK;
    if (!bgjob_start(check_job, NULL)) {
        s_kind = JOB_NONE;
        return false;
    }
    return true;
}

bool updnet_check_done(UpdCheck *out)
{
    int r;

    if (s_kind != JOB_CHECK || !bgjob_collect(&r))
        return false;
    s_kind = JOB_NONE;
    *out = s_check;
    return true;
}

bool updnet_install_start(const char *url)
{
    if (s_kind != JOB_NONE || bgjob_started() || strlen(url) >= sizeof s_url)
        return false;
    strcpy(s_url, url);
    __atomic_store_n(&s_done, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_total, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_cancel, 0, __ATOMIC_RELEASE);
    s_kind = JOB_INSTALL;
    if (!bgjob_start(install_job, NULL)) {
        s_kind = JOB_NONE;
        return false;
    }
    return true;
}

bool updnet_install_poll(uint32_t *done, uint32_t *total, bool *ok)
{
    int r;

    *done = __atomic_load_n(&s_done, __ATOMIC_ACQUIRE);
    *total = __atomic_load_n(&s_total, __ATOMIC_ACQUIRE);
    if (s_kind != JOB_INSTALL || !bgjob_collect(&r))
        return false;
    s_kind = JOB_NONE;
    *ok = r != 0;
    return true;
}

void updnet_stop(void)
{
    int r;

    __atomic_store_n(&s_cancel, 1, __ATOMIC_RELEASE);
    if (s_kind == JOB_NONE)
        return;
    bgjob_wait();
    bgjob_collect(&r);
    s_kind = JOB_NONE;
}
