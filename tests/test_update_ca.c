#include <string.h>

#include "test.h"
#include "update_ca.h"

/* ssl- group: the update check's bundled root certificates are real DER
 * for the roots they name, and its link rules only let GitHub's hosts in
 * (update_ca.h). The network itself is not run on the PC; the live
 * chains are checked against these bytes by ssl-check.sh. */

static const unsigned char k_rsa_oid[] = { 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01 };
static const unsigned char k_ec_oid[] = { 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01 };

static int count_of(const unsigned char *b, unsigned n, const void *needle, unsigned m)
{
    unsigned i;
    int found = 0;

    for (i = 0; i + m <= n; i++)
        if (memcmp(b + i, needle, m) == 0)
            found++;
    return found;
}

/* The DER's outer SEQUENCE length, header included; 0 if it is not one. */
static unsigned der_total(const unsigned char *b, unsigned n)
{
    if (n < 4 || b[0] != 0x30 || b[1] != 0x82)
        return 0;
    return 4u + ((unsigned)b[2] << 8 | b[3]);
}

static void table(void)
{
    static const unsigned sizes[UPD_CA_COUNT] = { 659, 574, 1422, 1391, 1325, 914 };
    static const int is_ec[UPD_CA_COUNT] = { 1, 1, 0, 0, 0, 0 };
    int i, j;

    for (i = 0; i < UPD_CA_COUNT; i++) {
        const UpdCa *c = &g_upd_ca[i];

        CHECK_EQ_INT((int)c->len, (int)sizes[i]);
        CHECK_EQ_INT(der_total(c->der, c->len) == c->len, 1);
        /* a root: its name is both the subject and the issuer */
        CHECK_EQ_INT(count_of(c->der, c->len, c->name, (unsigned)strlen(c->name)), 2);
        CHECK_EQ_INT(count_of(c->der, c->len, is_ec[i] ? k_ec_oid : k_rsa_oid,
                              is_ec[i] ? sizeof k_ec_oid : sizeof k_rsa_oid) > 0, 1);
        for (j = 0; j < i; j++)
            CHECK_EQ_INT(strcmp(g_upd_ca[j].name, c->name) != 0, 1);
    }
    /* the two anchors github.com and the file host chain to today */
    CHECK_EQ_INT(strcmp(g_upd_ca[0].name, "USERTrust ECC Certification Authority"), 0);
    CHECK_EQ_INT(strcmp(g_upd_ca[3].name, "ISRG Root X1"), 0);
}

static void hosts(void)
{
    static const char *const good[] = {
        "https://api.github.com/repos/a/b/releases/latest",
        "https://github.com/a/b/releases/download/v1/x.cia",
        "https://github.com",
        "https://GitHub.com/a",
        "https://release-assets.githubusercontent.com/github-production-release-asset/1?x=y",
        "https://objects.githubusercontent.com:443/a",
        "https://objects.githubusercontent.com?a=b",
    };
    static const char *const bad[] = {
        "http://github.com/a", "ftp://github.com/a", "github.com/a", "https://",
        "https:///github.com", "https://evil.com/github.com", "https://github.com.evil.com/a",
        "https://evilgithub.com/a", "https://notapi.github.com/a", "https://githubusercontent.com/a",
        "https://.githubusercontent.com/a", "https://evil.com@github.com/a",
        "https://github.com\\@evil.com/a", "https://github.com:8443/a", "https://github.com:4430/a",
        "https://github.com:/a", "https://github.com\\@evil.com/", "https://github.com /a",
        "https://xgithubusercontent.com/a", "https://user@x.githubusercontent.com/a", "https:/xgithub.com/a", "https://githubusercontent.com.evil.com/a",
    };
    unsigned i;

    for (i = 0; i < sizeof good / sizeof good[0]; i++)
        CHECK_EQ_INT(upd_url_host_ok(good[i]), 1);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK_EQ_INT(upd_url_host_ok(bad[i]), 0);
    CHECK_EQ_INT(upd_url_host_ok(NULL), 0);
}

void test_update_ca(void)
{
    table();
    hosts();
}
