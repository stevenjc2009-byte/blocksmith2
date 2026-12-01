#include "update_ca.h"

/* Generated with the arrays in update_ca_a.c and update_ca_b.c. */

extern const unsigned char upd_ca_usertrust_ecc[659];
extern const unsigned char upd_ca_sectigo_e46[574];
extern const unsigned char upd_ca_sectigo_r46[1422];
extern const unsigned char upd_ca_isrg_x1[1391];
extern const unsigned char upd_ca_isrg_yr[1325];
extern const unsigned char upd_ca_digicert_g2[914];

const UpdCa g_upd_ca[UPD_CA_COUNT] = {
    { "USERTrust ECC Certification Authority", upd_ca_usertrust_ecc, 659 },
    { "Sectigo Public Server Authentication Root E46", upd_ca_sectigo_e46, 574 },
    { "Sectigo Public Server Authentication Root R46", upd_ca_sectigo_r46, 1422 },
    { "ISRG Root X1", upd_ca_isrg_x1, 1391 },
    { "Root YR", upd_ca_isrg_yr, 1325 },
    { "DigiCert Global Root G2", upd_ca_digicert_g2, 914 },
};
