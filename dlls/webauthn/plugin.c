/*
 * WebAuthn Authenticator Plugin & Experimental APIs (webauthn.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(webauthn);

#define WEBAUTHN_CB_MAGIC 0x57414342

struct status_cb_handle
{
    DWORD magic;
    void *callback;
    void *context;
};

HRESULT WINAPI EXPERIMENTAL_WebAuthNIsUserVerifyingNativePlatformAuthenticatorAvailable(BOOL *is_available)
{
    TRACE("(%p)\n", is_available);
    if (!is_available)
        return E_INVALIDARG;
    *is_available = FALSE;
    return S_OK;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNDecodeGetAssertionRequest(const BYTE *data, DWORD len, void **decoded)
{
    FIXME("(%p, %lu, %p) stub\n", data, len, decoded);
    if (decoded) *decoded = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNDecodeMakeCredentialRequest(const BYTE *data, DWORD len, void **decoded)
{
    FIXME("(%p, %lu, %p) stub\n", data, len, decoded);
    if (decoded) *decoded = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNEncodeGetAssertionResponse(const void *resp, BYTE **encoded, DWORD *len)
{
    FIXME("(%p, %p, %p) stub\n", resp, encoded, len);
    if (encoded) *encoded = NULL;
    if (len) *len = 0;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNEncodeMakeCredentialResponse(const void *resp, BYTE **encoded, DWORD *len)
{
    FIXME("(%p, %p, %p) stub\n", resp, encoded, len);
    if (encoded) *encoded = NULL;
    if (len) *len = 0;
    return NTE_NOT_SUPPORTED;
}

void WINAPI EXPERIMENTAL_WebAuthNFreeDecodedGetAssertionRequest(void *req)
{
    TRACE("(%p)\n", req);
    if (req) HeapFree(GetProcessHeap(), 0, req);
}

void WINAPI EXPERIMENTAL_WebAuthNFreeDecodedMakeCredentialRequest(void *req)
{
    TRACE("(%p)\n", req);
    if (req) HeapFree(GetProcessHeap(), 0, req);
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginAddAuthenticator(const void *opts, void **resp)
{
    FIXME("(%p, %p) stub\n", opts, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginAuthenticatorAddCredentials(const void *opts)
{
    FIXME("(%p) stub\n", opts);
    return NTE_NOT_SUPPORTED;
}

void WINAPI EXPERIMENTAL_WebAuthNPluginAuthenticatorFreeCredentialDetailsList(void *list)
{
    TRACE("(%p)\n", list);
    if (list) HeapFree(GetProcessHeap(), 0, list);
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginAuthenticatorGetAllCredentials(const void *clsid, void **list)
{
    FIXME("(%p, %p) stub\n", clsid, list);
    if (list) *list = NULL;
    return NTE_NOT_FOUND;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginAuthenticatorRemoveAllCredentials(const void *clsid)
{
    FIXME("(%p) stub\n", clsid);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginAuthenticatorRemoveCredentials(const void *opts)
{
    FIXME("(%p) stub\n", opts);
    return NTE_NOT_SUPPORTED;
}

void WINAPI EXPERIMENTAL_WebAuthNPluginFreeAddAuthenticatorResponse(void *resp)
{
    TRACE("(%p)\n", resp);
    if (resp) HeapFree(GetProcessHeap(), 0, resp);
}

void WINAPI EXPERIMENTAL_WebAuthNPluginFreeGetOperationSigningPublicKeyResponse(void *resp)
{
    TRACE("(%p)\n", resp);
    if (resp) HeapFree(GetProcessHeap(), 0, resp);
}

void WINAPI EXPERIMENTAL_WebAuthNPluginFreePerformUvResponse(void *resp)
{
    TRACE("(%p)\n", resp);
    if (resp) HeapFree(GetProcessHeap(), 0, resp);
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginGetAuthenticatorState(const void *clsid, DWORD *state)
{
    FIXME("(%p, %p) stub\n", clsid, state);
    if (state) *state = 0;
    return NTE_NOT_FOUND;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginGetOperationSigningPublicKey(const void *clsid, void *a2, void **resp)
{
    FIXME("(%p, %p, %p) stub\n", clsid, a2, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginPerformUv(const void *req, void **resp)
{
    FIXME("(%p, %p) stub\n", req, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginRegisterStatusChangeCallback(const void *clsid, void *cb,
                                                                       void *ctx, void **handle)
{
    struct status_cb_handle *h;
    TRACE("(%p, %p, %p, %p)\n", clsid, cb, ctx, handle);
    if (!handle)
        return E_INVALIDARG;
    h = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*h));
    if (!h)
        return E_OUTOFMEMORY;
    h->magic = WEBAUTHN_CB_MAGIC;
    h->callback = cb;
    h->context = ctx;
    *handle = h;
    return S_OK;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginRemoveAuthenticator(const void *clsid)
{
    FIXME("(%p) stub\n", clsid);
    return NTE_NOT_FOUND;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginUnregisterStatusChangeCallback(void *handle)
{
    struct status_cb_handle *h = handle;
    TRACE("(%p)\n", handle);
    if (!h || h->magic != WEBAUTHN_CB_MAGIC)
        return E_INVALIDARG;
    h->magic = 0;
    HeapFree(GetProcessHeap(), 0, h);
    return S_OK;
}

HRESULT WINAPI EXPERIMENTAL_WebAuthNPluginUpdateAuthenticatorDetails(const void *opts)
{
    FIXME("(%p) stub\n", opts);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginAddAuthenticator(const void *opts, void **resp)
{
    FIXME("(%p, %p) stub\n", opts, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginAddAuthenticator2(const void *opts, void **resp)
{
    FIXME("(%p, %p) stub\n", opts, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginAuthenticatorAddCredentials(const void *clsid, DWORD count, const void *creds)
{
    FIXME("(%p, %lu, %p) stub\n", clsid, count, creds);
    return NTE_NOT_SUPPORTED;
}

void WINAPI WebAuthNPluginAuthenticatorFreeCredentialDetailsArray(DWORD count, void *creds)
{
    TRACE("(%lu, %p)\n", count, creds);
    if (creds) HeapFree(GetProcessHeap(), 0, creds);
}

HRESULT WINAPI WebAuthNPluginAuthenticatorGetAllCredentials(const void *clsid, DWORD *count, void **creds)
{
    FIXME("(%p, %p, %p) stub\n", clsid, count, creds);
    if (count) *count = 0;
    if (creds) *creds = NULL;
    return NTE_NOT_FOUND;
}

HRESULT WINAPI WebAuthNPluginAuthenticatorRemoveAllCredentials(const void *clsid)
{
    FIXME("(%p) stub\n", clsid);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginAuthenticatorRemoveCredentials(const void *clsid, DWORD count, const void *cred_ids)
{
    FIXME("(%p, %lu, %p) stub\n", clsid, count, cred_ids);
    return NTE_NOT_SUPPORTED;
}

void WINAPI WebAuthNPluginFreeAddAuthenticatorResponse(void *resp)
{
    TRACE("(%p)\n", resp);
    if (resp) HeapFree(GetProcessHeap(), 0, resp);
}

void WINAPI WebAuthNPluginFreeAuthenticatorList(void *list)
{
    TRACE("(%p)\n", list);
    if (list) HeapFree(GetProcessHeap(), 0, list);
}

void WINAPI WebAuthNPluginFreePublicKeyResponse(void *resp)
{
    TRACE("(%p)\n", resp);
    if (resp) HeapFree(GetProcessHeap(), 0, resp);
}

void WINAPI WebAuthNPluginFreeUserVerificationResponse(void *resp)
{
    TRACE("(%p)\n", resp);
    if (resp) HeapFree(GetProcessHeap(), 0, resp);
}

HRESULT WINAPI WebAuthNPluginGetAuthenticatorList(const void *opts, void **list)
{
    FIXME("(%p, %p) stub\n", opts, list);
    if (list) *list = NULL;
    return NTE_NOT_FOUND;
}

HRESULT WINAPI WebAuthNPluginGetAuthenticatorState(const void *clsid, DWORD *state)
{
    FIXME("(%p, %p) stub\n", clsid, state);
    if (state) *state = 0;
    return NTE_NOT_FOUND;
}

HRESULT WINAPI WebAuthNPluginGetOperationSigningPublicKey(const void *clsid, void *a2, void **resp)
{
    FIXME("(%p, %p, %p) stub\n", clsid, a2, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginGetUserVerificationCount(const void *clsid, DWORD *count)
{
    TRACE("(%p, %p)\n", clsid, count);
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI WebAuthNPluginGetUserVerificationPublicKey(const void *clsid, void *a2, void **resp)
{
    FIXME("(%p, %p, %p) stub\n", clsid, a2, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginPerformUserVerification(const void *clsid, const void *req, void **resp)
{
    FIXME("(%p, %p, %p) stub\n", clsid, req, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginPerformUserVerification2(const void *clsid, const void *req, void **resp)
{
    FIXME("(%p, %p, %p) stub\n", clsid, req, resp);
    if (resp) *resp = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginRegisterStatusChangeCallback(const void *clsid, void *cb,
                                                          void *ctx, void **handle)
{
    return EXPERIMENTAL_WebAuthNPluginRegisterStatusChangeCallback(clsid, cb, ctx, handle);
}

HRESULT WINAPI WebAuthNPluginRemoveAuthenticator(const void *clsid)
{
    FIXME("(%p) stub\n", clsid);
    return NTE_NOT_FOUND;
}

HRESULT WINAPI WebAuthNPluginSetAuthenticatorState(const void *opts)
{
    FIXME("(%p) stub\n", opts);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginUnregisterStatusChangeCallback(void *handle)
{
    return EXPERIMENTAL_WebAuthNPluginUnregisterStatusChangeCallback(handle);
}

HRESULT WINAPI WebAuthNPluginUpdateAuthenticatorDetails(const void *opts)
{
    FIXME("(%p) stub\n", opts);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNPluginUpdateAuthenticatorDetails2(const void *opts)
{
    FIXME("(%p) stub\n", opts);
    return NTE_NOT_SUPPORTED;
}
