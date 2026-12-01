#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bgjob.h"
#include "update_net.h"

/* The update check's network and install (update_net.h). */

#define BODY_MAX (128 * 1024) /* a longer reply is cut, so it reads as BAD */
#define CHUNK (64 * 1024)     /* of the .cia, read then written at a time */
#define TIMEOUT_NS ((u64)UPD_TIMEOUT_S * 1000000000ULL)

typedef enum { JOB_NONE, JOB_CHECK, JOB_INSTALL } JobKind;

static JobKind s_kind;        /* the job started and not collected */
static UpdVersion s_game;     /* the check's: the running game's version */
static UpdCheck s_check;      /* what the check found */
static char s_url[UPD_URL_MAX]; /* the install's .cia */
static char s_where[UPD_URL_MAX]; /* the link asked for now (after redirects) */
static char s_agent[48];      /* the User-Agent */
static u32 s_done, s_total;   /* the install's progress (__atomic) */
static int s_cancel;          /* stop the install at its next chunk (__atomic) */

/* GET url, following redirects: true with ctx open and *status the last
 * reply's status (whatever it is); false, ctx closed, with no reply. */
static bool open_url(httpcContext *ctx, const char *url, const char *accept, u32 *status)
{
    int hop;

    snprintf(s_where, sizeof s_where, "%s", url);
    for (hop = 0; hop <= UPD_REDIRECTS; hop++) {
        Result r = httpcOpenContext(ctx, HTTPC_METHOD_GET, s_where, 1);

        if (R_FAILED(r))
            return false;
        httpcSetSSLOpt(ctx, SSLCOPT_DisableVerify);
        httpcSetKeepAlive(ctx, HTTPC_KEEPALIVE_ENABLED);
        httpcAddRequestHeaderField(ctx, "User-Agent", s_agent);
        httpcAddRequestHeaderField(ctx, "Accept", accept);
        r = httpcBeginRequest(ctx);
        if (R_SUCCEEDED(r))
            r = httpcGetResponseStatusCodeTimeout(ctx, status, TIMEOUT_NS);
        if (R_FAILED(r)) {
            httpcCloseContext(ctx);
            return false;
        }
        if (!upd_is_redirect((int)*status))
            return true;
        r = httpcGetResponseHeader(ctx, "Location", s_where, sizeof s_where);
        httpcCloseContext(ctx);
        if (R_FAILED(r) || strncmp(s_where, "https://", 8) != 0)
            return false;
    }
    return false; /* redirected too many times */
}

/* Up to size bytes more of the reply into buf, *got of them; *total its
 * size as the server gave it (0 if not). 1: more to come; 0: all in;
 * -1: failed. */
static int receive(httpcContext *ctx, u8 *buf, u32 size, u32 *got, u32 *total)
{
    u32 before = 0, after = 0, len = 0;
    Result r;

    httpcGetDownloadSizeState(ctx, &before, NULL);
    r = httpcReceiveDataTimeout(ctx, buf, size, TIMEOUT_NS);
    httpcGetDownloadSizeState(ctx, &after, &len);
    *got = after - before;
    *total = len;
    if (r == (Result)HTTPC_RESULTCODE_DOWNLOADPENDING)
        return 1;
    return R_SUCCEEDED(r) ? 0 : -1;
}

static int check_job(void *arg)
{
    httpcContext ctx;
    u32 status = 0, got = 0, total = 0;
    size_t n = 0;
    char *body = malloc(BODY_MAX);
    int more = 1;

    (void)arg;
    if (body != NULL && R_SUCCEEDED(httpcInit(0))) {
        if (open_url(&ctx, UPD_RELEASE_URL, "application/vnd.github+json", &status)) {
            while (status == 200 && more == 1 && n < BODY_MAX) {
                more = receive(&ctx, (u8 *)body + n, (u32)(BODY_MAX - n), &got, &total);
                n += got;
            }
            httpcCloseContext(&ctx);
        }
        httpcExit();
    }
    if (body == NULL)
        status = 0;
    upd_check_reply(&s_check, (int)status, body, n, &s_game);
    free(body);
    return 1;
}

static bool cancelled(void)
{
    return __atomic_load_n(&s_cancel, __ATOMIC_ACQUIRE) != 0;
}

/* Stream the body into the installer: true if all of it went in. */
static bool stream(httpcContext *ctx, Handle cia, u8 *buf)
{
    u32 done = 0, got = 0, total = 0, wrote = 0;
    int more = 1;

    while (more == 1) {
        if (cancelled())
            return false;
        more = receive(ctx, buf, CHUNK, &got, &total);
        if (more < 0)
            return false;
        if (got > 0 && (R_FAILED(FSFILE_Write(cia, &wrote, done, buf, got, 0)) || wrote != got))
            return false;
        done += got;
        __atomic_store_n(&s_total, total, __ATOMIC_RELEASE);
        __atomic_store_n(&s_done, done, __ATOMIC_RELEASE);
    }
    return done > 0 && (total == 0 || done == total);
}

static int install_job(void *arg)
{
    httpcContext ctx;
    Handle cia = 0;
    u32 status = 0;
    u8 *buf = malloc(CHUNK);
    bool ok = false;

    (void)arg;
    if (buf != NULL && R_SUCCEEDED(httpcInit(0))) {
        if (R_SUCCEEDED(amInit())) {
            if (open_url(&ctx, s_url, "application/octet-stream", &status)) {
                if (status == 200 && R_SUCCEEDED(AM_StartCiaInstall(MEDIATYPE_SD, &cia))) {
                    if (stream(&ctx, cia, buf))
                        ok = R_SUCCEEDED(AM_FinishCiaInstall(cia)); /* takes the handle */
                    else
                        AM_CancelCIAInstall(cia); /* the game stays as it was */
                }
                httpcCloseContext(&ctx);
            }
            amExit();
        }
        httpcExit();
    }
    free(buf);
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
