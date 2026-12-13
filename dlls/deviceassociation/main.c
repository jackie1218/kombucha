/*
 * Device Association Framework (DAF) client library (deviceassociation.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(devassoc);

#define DAF_ASSOC_MAGIC      0x44414641
#define DAF_CHALLENGE_MAGIC  0x44414643
#define DAF_IMPEXP_MAGIC     0x44414645
#define DAF_INBOUND_MAGIC    0x44414649

struct daf_context
{
    DWORD magic;
    DWORD flags;
    GUID selected_ceremony;
    WCHAR *target_id;
    WCHAR *app_id;
};

static WCHAR *dup_wstr(const WCHAR *s)
{
    size_t len;
    WCHAR *copy;

    if (!s) return NULL;
    len = lstrlenW(s) + 1;
    copy = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (copy) memcpy(copy, s, len * sizeof(WCHAR));
    return copy;
}

static struct daf_context *alloc_daf_context(DWORD magic, const WCHAR *target_id, const WCHAR *app_id, DWORD flags)
{
    struct daf_context *ctx;

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx) return NULL;
    ctx->magic = magic;
    ctx->flags = flags;
    ctx->target_id = dup_wstr(target_id);
    ctx->app_id = dup_wstr(app_id);
    return ctx;
}

static void free_daf_context(void *handle, DWORD expected_magic)
{
    struct daf_context *ctx = (struct daf_context *)handle;

    if (!ctx) return;
    if (ctx->magic != expected_magic)
    {
        WARN("invalid DAF handle %p (magic %#lx != %#lx)\n", handle, ctx->magic, expected_magic);
        return;
    }
    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx->target_id);
    HeapFree(GetProcessHeap(), 0, ctx->app_id);
    HeapFree(GetProcessHeap(), 0, ctx);
}

HRESULT WINAPI DafCreateAssociationContextForApp(const WCHAR *app_id, const WCHAR *aep_id, DWORD flags,
        void *callback, void *callback_ctx, void **assoc_ctx)
{
    struct daf_context *ctx;

    TRACE("(%s, %s, %#lx, %p, %p, %p)\n", debugstr_w(app_id), debugstr_w(aep_id), flags,
            callback, callback_ctx, assoc_ctx);

    if (assoc_ctx) *assoc_ctx = NULL;
    if (!aep_id || !assoc_ctx) return E_INVALIDARG;

    ctx = alloc_daf_context(DAF_ASSOC_MAGIC, aep_id, app_id, flags);
    if (!ctx) return E_OUTOFMEMORY;
    *assoc_ctx = ctx;
    return S_OK;
}

HRESULT WINAPI DafCreateAssociationContext(const WCHAR *aep_id, DWORD flags, void *callback,
        void *callback_ctx, void **assoc_ctx)
{
    TRACE("(%s, %#lx, %p, %p, %p)\n", debugstr_w(aep_id), flags, callback, callback_ctx, assoc_ctx);
    return DafCreateAssociationContextForApp(NULL, aep_id, flags, callback, callback_ctx, assoc_ctx);
}

HRESULT WINAPI DafCreateAssociationContextFromOobBlob(const WCHAR *app_id, const void *blob, DWORD blob_size,
        DWORD flags, DWORD reserved, void *callback, void *callback_ctx, void **assoc_ctx)
{
    struct daf_context *ctx;

    TRACE("(%s, %p, %lu, %#lx, %#lx, %p, %p, %p)\n", debugstr_w(app_id), blob, blob_size, flags,
            reserved, callback, callback_ctx, assoc_ctx);

    if (assoc_ctx) *assoc_ctx = NULL;
    if (!blob || !blob_size || !assoc_ctx) return E_INVALIDARG;

    ctx = alloc_daf_context(DAF_ASSOC_MAGIC, NULL, app_id, flags);
    if (!ctx) return E_OUTOFMEMORY;
    *assoc_ctx = ctx;
    return S_OK;
}

HRESULT WINAPI DafCreateAssociationSetContextForAep(const WCHAR *app_id, const WCHAR *aep_id, DWORD flags,
        void *callback, void *callback_ctx, void **assoc_ctx)
{
    TRACE("(%s, %s, %#lx, %p, %p, %p)\n", debugstr_w(app_id), debugstr_w(aep_id), flags,
            callback, callback_ctx, assoc_ctx);
    return DafCreateAssociationContextForApp(app_id, aep_id, flags, callback, callback_ctx, assoc_ctx);
}

HRESULT WINAPI DafCreateAssociationSetContexts(const WCHAR *app_id, const WCHAR *const *aep_ids, DWORD count,
        DWORD flags, void *callback, void *callback_ctx, void **contexts, DWORD *out_count)
{
    FIXME("(%s, %p, %lu, %#lx, %p, %p, %p, %p)\n", debugstr_w(app_id), aep_ids, count, flags,
            callback, callback_ctx, contexts, out_count);
    if (out_count) *out_count = 0;
    if (contexts) *contexts = NULL;
    if (!aep_ids || !count || !contexts) return E_INVALIDARG;
    return E_NOTIMPL;
}

void WINAPI DafCloseAssociationContext(void *assoc_ctx)
{
    TRACE("(%p)\n", assoc_ctx);
    free_daf_context(assoc_ctx, DAF_ASSOC_MAGIC);
}

HRESULT WINAPI DafCreateChallengeContext(const WCHAR *aep_id, void **challenge_ctx)
{
    struct daf_context *ctx;

    TRACE("(%s, %p)\n", debugstr_w(aep_id), challenge_ctx);
    if (challenge_ctx) *challenge_ctx = NULL;
    if (!aep_id || !challenge_ctx) return E_INVALIDARG;

    ctx = alloc_daf_context(DAF_CHALLENGE_MAGIC, aep_id, NULL, 0);
    if (!ctx) return E_OUTOFMEMORY;
    *challenge_ctx = ctx;
    return S_OK;
}

HRESULT WINAPI DafCreateDeviceChallengeContext(const WCHAR *device_id, void **challenge_ctx)
{
    TRACE("(%s, %p)\n", debugstr_w(device_id), challenge_ctx);
    return DafCreateChallengeContext(device_id, challenge_ctx);
}

HRESULT WINAPI DafCreateDeviceInterfaceChallengeContext(const WCHAR *iface_id, void **challenge_ctx)
{
    TRACE("(%s, %p)\n", debugstr_w(iface_id), challenge_ctx);
    return DafCreateChallengeContext(iface_id, challenge_ctx);
}

void WINAPI DafCloseChallengeContext(void *challenge_ctx)
{
    TRACE("(%p)\n", challenge_ctx);
    free_daf_context(challenge_ctx, DAF_CHALLENGE_MAGIC);
}

HRESULT WINAPI DafCreateImportExportContext(void **impexp_ctx)
{
    struct daf_context *ctx;

    TRACE("(%p)\n", impexp_ctx);
    if (!impexp_ctx) return E_INVALIDARG;
    *impexp_ctx = NULL;

    ctx = alloc_daf_context(DAF_IMPEXP_MAGIC, NULL, NULL, 0);
    if (!ctx) return E_OUTOFMEMORY;
    *impexp_ctx = ctx;
    return S_OK;
}

void WINAPI DafCloseImportExportContext(void *impexp_ctx)
{
    TRACE("(%p)\n", impexp_ctx);
    free_daf_context(impexp_ctx, DAF_IMPEXP_MAGIC);
}

HRESULT WINAPI DafCreateInboundContext(void **inbound_ctx)
{
    struct daf_context *ctx;

    TRACE("(%p)\n", inbound_ctx);
    if (!inbound_ctx) return E_INVALIDARG;
    *inbound_ctx = NULL;

    ctx = alloc_daf_context(DAF_INBOUND_MAGIC, NULL, NULL, 0);
    if (!ctx) return E_OUTOFMEMORY;
    *inbound_ctx = ctx;
    return S_OK;
}

void WINAPI DafCloseInboundContext(void *inbound_ctx)
{
    TRACE("(%p)\n", inbound_ctx);
    free_daf_context(inbound_ctx, DAF_INBOUND_MAGIC);
}

void WINAPI DafMemFree(void *ptr)
{
    TRACE("(%p)\n", ptr);
    if (ptr) HeapFree(GetProcessHeap(), 0, ptr);
}

HRESULT WINAPI DafSelectCeremony(void *assoc_ctx, const GUID *ceremony_id)
{
    struct daf_context *ctx = (struct daf_context *)assoc_ctx;

    TRACE("(%p, %s)\n", assoc_ctx, debugstr_guid(ceremony_id));
    if (!ctx || ctx->magic != DAF_ASSOC_MAGIC || !ceremony_id)
        return E_INVALIDARG;

    ctx->selected_ceremony = *ceremony_id;
    return S_OK;
}

HRESULT WINAPI DafAepExport(void *impexp_ctx, const WCHAR *aep_id, void **blob, DWORD *blob_size)
{
    FIXME("(%p, %s, %p, %p)\n", impexp_ctx, debugstr_w(aep_id), blob, blob_size);
    if (blob) *blob = NULL;
    if (blob_size) *blob_size = 0;
    if (!impexp_ctx || !aep_id || !blob || !blob_size) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafAepImport(void *impexp_ctx, const void *blob, DWORD blob_size, WCHAR **aep_id)
{
    FIXME("(%p, %p, %lu, %p)\n", impexp_ctx, blob, blob_size, aep_id);
    if (aep_id) *aep_id = NULL;
    if (!impexp_ctx || !blob || !blob_size) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafChallengeDevicePresence(void *challenge_ctx, void *callback, void *callback_ctx)
{
    FIXME("(%p, %p, %p)\n", challenge_ctx, callback, callback_ctx);
    if (!challenge_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafGenerateProvider(DWORD arg1, DWORD arg2, const WCHAR *arg3, const WCHAR *arg4,
        const WCHAR *arg5, const WCHAR *arg6, const WCHAR *arg7, const WCHAR *arg8,
        const WCHAR *arg9, void *arg10, void *arg11)
{
    FIXME("(%#lx, %#lx, %s, %s, %s, %s, %s, %s, %s, %p, %p)\n", arg1, arg2, debugstr_w(arg3),
            debugstr_w(arg4), debugstr_w(arg5), debugstr_w(arg6), debugstr_w(arg7),
            debugstr_w(arg8), debugstr_w(arg9), arg10, arg11);
    return E_NOTIMPL;
}

HRESULT WINAPI DafGetInboundAssociationResultForAppActivation(const WCHAR *app_id, void *arg2,
        void *arg3, void *arg4)
{
    FIXME("(%s, %p, %p, %p)\n", debugstr_w(app_id), arg2, arg3, arg4);
    if (!app_id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafRegisterForInboundAssociationsAppActivation(const WCHAR *app_id, DWORD flags,
        void *arg3, void *arg4, void *arg5)
{
    FIXME("(%s, %#lx, %p, %p, %p)\n", debugstr_w(app_id), flags, arg3, arg4, arg5);
    if (!app_id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafRegisterProvider(DWORD arg1, DWORD arg2, DWORD arg3, DWORD arg4, const WCHAR *arg5,
        const WCHAR *arg6, const WCHAR *arg7, const WCHAR *arg8, const WCHAR *arg9, void *arg10)
{
    FIXME("(%#lx, %#lx, %#lx, %#lx, %s, %s, %s, %s, %s, %p)\n", arg1, arg2, arg3, arg4,
            debugstr_w(arg5), debugstr_w(arg6), debugstr_w(arg7), debugstr_w(arg8),
            debugstr_w(arg9), arg10);
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartAepExport(void *impexp_ctx, const WCHAR *aep_id, void *callback, void *callback_ctx)
{
    FIXME("(%p, %s, %p, %p)\n", impexp_ctx, debugstr_w(aep_id), callback, callback_ctx);
    if (!impexp_ctx || !aep_id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartAepImport(void *impexp_ctx, const void *blob, DWORD blob_size,
        void *callback, void *callback_ctx)
{
    FIXME("(%p, %p, %lu, %p, %p)\n", impexp_ctx, blob, blob_size, callback, callback_ctx);
    if (!impexp_ctx || !blob || !blob_size) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartDeviceStatusNotification(void *assoc_ctx, void *callback, void *callback_ctx)
{
    FIXME("(%p, %p, %p)\n", assoc_ctx, callback, callback_ctx);
    if (!assoc_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartEnumCeremonies(void *assoc_ctx, DWORD flags, const GUID *ceremonies,
        void *callback, void *callback_ctx)
{
    FIXME("(%p, %#lx, %p, %p, %p)\n", assoc_ctx, flags, ceremonies, callback, callback_ctx);
    if (!assoc_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartFinalize(void *assoc_ctx, void *callback, void *callback_ctx)
{
    FIXME("(%p, %p, %p)\n", assoc_ctx, callback, callback_ctx);
    if (!assoc_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartListenForInboundAssociations(void *inbound_ctx, DWORD flags, DWORD count,
        const void *params, DWORD reserved, void *callback, void *callback_ctx, void *arg8)
{
    FIXME("(%p, %#lx, %lu, %p, %#lx, %p, %p, %p)\n", inbound_ctx, flags, count, params,
            reserved, callback, callback_ctx, arg8);
    if (!inbound_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartReadCeremonyData(void *assoc_ctx, void *callback, void *callback_ctx)
{
    FIXME("(%p, %p, %p)\n", assoc_ctx, callback, callback_ctx);
    if (!assoc_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartRemoveAssociation(void *assoc_ctx, void *callback, void *callback_ctx)
{
    FIXME("(%p, %p, %p)\n", assoc_ctx, callback, callback_ctx);
    if (!assoc_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafStartWriteCeremonyData(void *assoc_ctx, const void *data, DWORD data_size,
        void *callback, void *callback_ctx)
{
    FIXME("(%p, %p, %lu, %p, %p)\n", assoc_ctx, data, data_size, callback, callback_ctx);
    if (!assoc_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DafUnregisterProvider(const WCHAR *provider_name, void *arg2, DWORD flags)
{
    FIXME("(%s, %p, %#lx)\n", debugstr_w(provider_name), arg2, flags);
    if (!provider_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
