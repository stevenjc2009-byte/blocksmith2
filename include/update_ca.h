#ifndef UPDATE_CA_H
#define UPDATE_CA_H

#include <stdbool.h>
#include <stddef.h>

/* The update check's certificate trust (update_net.c). It no longer turns
 * certificate checking off: each request trusts only these DER root
 * certificates (and the 3DS's own USERTrust RSA and DigiCert EV roots),
 * and only for GitHub's hosts.
 *
 *   github.com, api.github.com   Sectigo E46 <- USERTrust ECC (EC keys)
 *   release-assets / objects     Let's Encrypt YR1 <- Root YR <- ISRG X1 (RSA)
 *       .githubusercontent.com
 *
 * Also in the table, so a change of CA does not stop the update: Sectigo
 * E46 itself and R46 (github.com's next root), Root YR itself, and
 * DigiCert Global G2 (older GitHub file hosts). */

#define UPD_CA_COUNT 6

typedef struct {
    const char *name;           /* the certificate's common name */
    const unsigned char *der;
    unsigned len;
} UpdCa;

extern const UpdCa g_upd_ca[UPD_CA_COUNT];

/* Whether url is https:// to GitHub's own hosts: github.com,
 * api.github.com or a name under .githubusercontent.com (a port or path
 * after the host is fine, a user@ part or another host is not). Every
 * link the update check follows must pass, as any certificate in the
 * table above would otherwise be enough for any site it signed. */
bool upd_url_host_ok(const char *url);

#endif
