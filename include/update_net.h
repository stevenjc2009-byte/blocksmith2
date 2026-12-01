#ifndef UPDATE_NET_H
#define UPDATE_NET_H

#include <stdbool.h>
#include <stdint.h>

#include "update.h"

/* Row 7-14: the update check's network and install (update.h), on
 * bgjob.h's thread so the screen keeps drawing. One job at a time; the
 * start screens run no other bgjob while the update screen is open.
 *
 * Every request goes through libcurl with mbedtls (TLS 1.2) with a
 * User-Agent ("Blocksmith2/<version>"; GitHub refuses requests without
 * one). The server's certificate and name are checked against
 * update_ca.h's bundled roots (as PEM, update_pem.h), GitHub's hosts
 * only. Redirects (up to UPD_REDIRECTS; a release's .cia link redirects
 * to GitHub's file server) are followed here, not by libcurl, so each
 * link is checked (upd_url_host_ok) before it is asked for. A transfer
 * that stalls gives up after UPD_TIMEOUT_S seconds. The certificate's
 * dates are checked against the 3DS's clock: a wrong date fails the
 * request.
 *
 * The install streams the .cia straight from the network into the 3DS's
 * installer (am:net): AM_StartCiaInstall(MEDIATYPE_SD), each chunk
 * written as it comes, AM_FinishCiaInstall at the end, or
 * AM_CancelCIAInstall on any failure (the installed game is then as it
 * was). 3DS only, so not in the PC tests. */

#define UPD_REDIRECTS 5
#define UPD_TIMEOUT_S 20

/* Start the check of UPD_RELEASE_URL. False if it could not start. */
bool updnet_check_start(const UpdVersion *game);

/* The check has ended: what it found in *out, and true (once). */
bool updnet_check_done(UpdCheck *out);

/* Start installing the .cia at url. False if it could not start. */
bool updnet_install_start(const char *url);

/* The install's progress so far: bytes in, and the .cia's size (0 until
 * the server says). True once it has ended, *ok whether it installed. */
bool updnet_install_poll(uint32_t *done, uint32_t *total, bool *ok);

/* Stop: an install still running is cancelled (AM_CancelCIAInstall) at
 * its next chunk; then wait for the job to end and collect it. */
void updnet_stop(void);

#endif
