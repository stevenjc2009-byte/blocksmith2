#ifndef UPDATE_PEM_H
#define UPDATE_PEM_H

#include <stddef.h>

/* The update check's roots (update_ca.h) as PEM text, the form libcurl's
 * CURLOPT_CAINFO_BLOB takes: every table entry as
 * "-----BEGIN CERTIFICATE-----", its DER in base64 (64 characters a
 * line, LF line ends), "-----END CERTIFICATE-----".
 *
 * upd_pem_size() the bytes needed, the ending 0 not counted.
 * upd_pem_build() writes them and the 0 into out; returns the bytes
 * written (0 if cap is too small, nothing then promised about out). */
size_t upd_pem_size(void);
size_t upd_pem_build(char *out, size_t cap);

#endif
