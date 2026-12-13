/*
 * TPM Core Provisioning - Certificate & Health Attestation APIs
 *
 * Copyright 2026 Wine contributors
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tpmprov);

HRESULT WINAPI TpmCertCheckEkCertMatchedEkPub(const BYTE *cert, DWORD cert_len,
        const BYTE *ek_pub, DWORD ek_pub_len)
{
    FIXME("(%p, %lu, %p, %lu) stub\n", cert, cert_len, ek_pub, ek_pub_len);
    if (!cert || !ek_pub) return E_INVALIDARG;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertDeleteHealthCert(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertDeleteHealthEndpoint(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetCurrentProtocolVersion(DWORD *major, DWORD *minor)
{
    FIXME("(%p, %p) stub\n", major, minor);
    if (major) *major = 0;
    if (minor) *minor = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetEkCertFromWeb(const BYTE *a1, DWORD a2, const BYTE *a3, DWORD a4,
        BYTE **cert, DWORD *cert_len, DWORD flags)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p, %#lx) stub\n", a1, a2, a3, a4, cert, cert_len, flags);
    if (cert) *cert = NULL;
    if (cert_len) *cert_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetEkCertFromWebEx(const BYTE *a1, DWORD a2, const BYTE *a3, DWORD a4,
        BYTE **cert, DWORD *cert_len)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p) stub\n", a1, a2, a3, a4, cert, cert_len);
    if (cert) *cert = NULL;
    if (cert_len) *cert_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetFormattedHASUrl(void *a1, DWORD a2, void *a3, DWORD a4, void *a5,
        DWORD a6, void *a7, DWORD a8, void *a9, DWORD a10, void *a11, void *a12)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetFormattedUrl(void *a1, DWORD a2, void *a3, DWORD a4, void *a5,
        DWORD a6, void *a7, DWORD a8, void *a9, void *a10)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetFwLinkId(DWORD a1, DWORD a2, DWORD *link_id)
{
    FIXME("(%lu, %lu, %p) stub\n", a1, a2, link_id);
    if (link_id) *link_id = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHASProtocolVersion(DWORD flags, DWORD *a2, DWORD *a3, DWORD *a4)
{
    FIXME("(%#lx, %p, %p, %p) stub\n", flags, a2, a3, a4);
    if (a2) *a2 = 0;
    if (a3) *a3 = 0;
    if (a4) *a4 = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHealthCert(DWORD flags, BYTE **cert, DWORD *cert_len)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, cert, cert_len);
    if (cert) *cert = NULL;
    if (cert_len) *cert_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHealthCertFromWeb(void *a1, DWORD a2, void *a3, DWORD a4, void *a5,
        DWORD a6, void *a7, void *a8, DWORD a9)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu, %p, %p, %#lx) stub\n", a1, a2, a3, a4, a5, a6, a7, a8, a9);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHealthCorrelationId(DWORD flags, WCHAR *buf, DWORD *cch)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHealthEndpoint(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHealthForceRetrieve(DWORD flags, BOOL *force)
{
    FIXME("(%#lx, %p) stub\n", flags, force);
    if (force) *force = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHealthStatusCode(DWORD flags, DWORD *status)
{
    FIXME("(%#lx, %p) stub\n", flags, status);
    if (status) *status = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetHealthStatusRequestBlob(void *a1, DWORD a2, void *a3, DWORD a4,
        void *a5, DWORD a6, void *a7, DWORD a8, void *a9, void *a10)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetIsActiveZeroExhaust(BOOL *active)
{
    FIXME("(%p) stub\n", active);
    if (active) *active = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetMaximumSupportedProtocolVersion(DWORD *ver)
{
    FIXME("(%p) stub\n", ver);
    if (ver) *ver = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetPreferredMaximumProtocolVersion(DWORD flags, DWORD *ver)
{
    FIXME("(%#lx, %p) stub\n", flags, ver);
    if (ver) *ver = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetTpmManufacturerId(DWORD *id)
{
    FIXME("(%p) stub\n", id);
    if (id) *id = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertGetWindowsAik(BYTE **aik, DWORD *aik_len)
{
    FIXME("(%p, %p) stub\n", aik, aik_len);
    if (aik) *aik = NULL;
    if (aik_len) *aik_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertInstallEkCertInRegistry(const BYTE *cert, DWORD cert_len)
{
    FIXME("(%p, %lu) stub\n", cert, cert_len);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertInstallNvEkCerts(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

BOOL WINAPI TpmCertIsHealthCertOnBootEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI TpmCertParseHealthResponse(const BYTE *resp, DWORD resp_len, void *a3,
        void *a4, void *a5)
{
    FIXME("(%p, %lu, %p, %p, %p) stub\n", resp, resp_len, a3, a4, a5);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertPostHealthXmlData(const WCHAR *url, const BYTE *a2, DWORD a3,
        void *a4, DWORD a5, void *a6, DWORD a7, void *a8, DWORD a9, void *a10, void *a11)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p) stub\n",
            debugstr_w(url), a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertQueryEkPub(BYTE **ek_pub, DWORD *ek_pub_len, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", ek_pub, ek_pub_len, a3);
    if (ek_pub) *ek_pub = NULL;
    if (ek_pub_len) *ek_pub_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertSetEkAttestationOverride(DWORD a1, DWORD a2)
{
    FIXME("(%#lx, %#lx) stub\n", a1, a2);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertSetHealthEndpoint(const WCHAR *endpoint)
{
    FIXME("(%s) stub\n", debugstr_w(endpoint));
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertSetHealthForceRetrieve(DWORD flags, BOOL force)
{
    FIXME("(%#lx, %d) stub\n", flags, force);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertSetHealthStatusCode(DWORD flags, DWORD status)
{
    FIXME("(%#lx, %#lx) stub\n", flags, status);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertSetPreferredMaximumProtocolVersion(DWORD flags, DWORD ver)
{
    FIXME("(%#lx, %lu) stub\n", flags, ver);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCertVerifyHealthCertFromWeb(void *a1, DWORD a2, void *a3, DWORD a4, void *a5,
        DWORD a6, void *a7, DWORD a8, void *a9, void *a10, void *a11)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmEKCertValidateAndCleanup(DWORD flags, void *a2)
{
    FIXME("(%#lx, %p) stub\n", flags, a2);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmFetchEkCertificate(BYTE **cert, DWORD *cert_len)
{
    FIXME("(%p, %p) stub\n", cert, cert_len);
    if (cert) *cert = NULL;
    if (cert_len) *cert_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmHealthCertGetAndVerify(void *a1, DWORD a2, void *a3, DWORD a4,
        void *a5, void *a6, void *a7)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmRetrieveEkCertOrReschedule(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmRetrieveEkCertificate(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmRetrieveEkCertificateURL(const BYTE *a1, DWORD a2, WCHAR *url, DWORD *cch)
{
    FIXME("(%p, %lu, %p, %p) stub\n", a1, a2, url, cch);
    if (url && cch && *cch) url[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmRetrieveHealthCertOrReschedule(DWORD a1, DWORD a2, void *a3)
{
    FIXME("(%#lx, %#lx, %p) stub\n", a1, a2, a3);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmRetrieveHealthCertificate(DWORD a1, DWORD a2, void *a3, void *a4)
{
    FIXME("(%#lx, %#lx, %p, %p) stub\n", a1, a2, a3, a4);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmSyncEkCertStores(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}
