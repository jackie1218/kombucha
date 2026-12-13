/*
 * SSL/TLS Security Library
 *
 * Copyright 2007 Rob Shearman, for CodeWeavers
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

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(schannel);

BOOL WINAPI SslEmptyCacheA(LPSTR target, DWORD flags)
{
    FIXME("%s %lx\n", debugstr_a(target), flags);
    return TRUE;
}

BOOL WINAPI SslEmptyCacheW(LPWSTR target, DWORD flags)
{
    FIXME("%s %lx\n", debugstr_w(target), flags);
    return TRUE;
}

DWORD WINAPI SslCopyTlsExtensions(void *a1, DWORD a2, void *a3, DWORD a4, void *a5, DWORD a6)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu): stub\n", a1, a2, a3, a4, a5, a6);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI SslCrackCertificate(BYTE *cert_data, DWORD cert_len, DWORD flags, void **cert_out)
{
    FIXME("(%p, %lu, %#lx, %p): stub\n", cert_data, cert_len, flags, cert_out);
    if (cert_out) *cert_out = NULL;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

DWORD WINAPI SslDeserializeCertificateStore(const BYTE *buf, DWORD len, void **store)
{
    FIXME("(%p, %lu, %p): stub\n", buf, len, store);
    if (store) *store = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI SslFreeCertificate(void *cert)
{
    TRACE("(%p)\n", cert);
    HeapFree(GetProcessHeap(), 0, cert);
}

void WINAPI SslFreeCustomBuffer(void *a1, DWORD a2, void *buf, DWORD a4)
{
    TRACE("(%p, %lu, %p, %lu)\n", a1, a2, buf, a4);
    HeapFree(GetProcessHeap(), 0, buf);
}

void WINAPI SslGenerateRandomBits(BYTE *data, LONG len)
{
    LONG i;
    DWORD seed = GetTickCount() ^ GetCurrentThreadId();
    TRACE("(%p, %ld)\n", data, len);
    if (!data || len <= 0) return;
    for (i = 0; i < len; i++)
    {
        seed = seed * 1103515245 + 12345;
        data[i] = (BYTE)(seed >> 16);
    }
}

DWORD WINAPI SslGetExtensions(void *a1, DWORD a2, void *a3, DWORD a4, void *a5, DWORD a6)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu): stub\n", a1, a2, a3, a4, a5, a6);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SslGetMaximumKeySize(DWORD reserved)
{
    TRACE("(%lu)\n", reserved);
    return 256;
}

LONG WINAPI SslGetServerIdentity(BYTE *client_hello, DWORD client_hello_len, BYTE **server_identity,
                                 DWORD *server_identity_len, DWORD flags)
{
    FIXME("(%p, %lu, %p, %p, %#lx): stub\n", client_hello, client_hello_len, server_identity, server_identity_len, flags);
    if (server_identity) *server_identity = NULL;
    if (server_identity_len) *server_identity_len = 0;
    return SEC_E_UNSUPPORTED_FUNCTION;
}

BOOL WINAPI SslLoadCertificate(BYTE *cert_data, DWORD cert_len, void **cert_out)
{
    FIXME("(%p, %lu, %p): stub\n", cert_data, cert_len, cert_out);
    if (cert_out) *cert_out = NULL;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
