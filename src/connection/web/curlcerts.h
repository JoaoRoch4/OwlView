// SPDX-License-Identifier: BSD-3-Clause

#ifndef CURLCERTS_H
#define CURLCERTS_H

#include <curl/curl.h>

/**
 * @file
 * What every libcurl user of the app (imagefetch, filefetch) sets up the
 * same way, from any thread.
 */
namespace owl::connection::web::curlcerts {

/**
 * curl_global_init, once per run, by whichever thread asks first: two
 * threads must not run it at once.
 */
void init();

/**
 * The system's certificate authorities: Android's (in the Conscrypt APEX
 * since Android 14, kept up to date by Google Play, else the system's
 * folder), or a Linux bundle (Termux's, Fedora's, Debian's).
 */
void use(CURL* curl);

}  // namespace owl::connection::web::curlcerts

#endif  // CURLCERTS_H
