/*
 * Software Restriction Policy / Windows Information Protection API (srpapi.dll)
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winternl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(srpapi);

#define SRP_TRACK_INSTALL_MAGIC 0x53525054 /* 'SRPT' */
#define SRP_NET_CTX_MAGIC       0x5352504E /* 'SRPN' */

typedef struct _HTHREAD_NETWORK_CONTEXT
{
    DWORD ThreadId;
    HANDLE ThreadContext;
} HTHREAD_NETWORK_CONTEXT;

struct srp_track_install
{
    DWORD magic;
    DWORD flags;
};

NTSTATUS WINAPI AiEvaluatePlugin(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI AppIDDecodeAttributeString(const UNICODE_STRING *input, UNICODE_STRING *output)
{
    WCHAR *buf;

    TRACE("(%p, %p)\n", input, output);
    if (!input || !output)
        return STATUS_INVALID_PARAMETER;

    buf = HeapAlloc(GetProcessHeap(), 0, input->Length + sizeof(WCHAR));
    if (!buf)
        return STATUS_NO_MEMORY;

    if (input->Length && input->Buffer)
        memcpy(buf, input->Buffer, input->Length);
    buf[input->Length / sizeof(WCHAR)] = 0;

    output->Buffer = buf;
    output->Length = input->Length;
    output->MaximumLength = input->Length + sizeof(WCHAR);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI AppIDEncodeAttributeString(const UNICODE_STRING *input, ULONG flags, UNICODE_STRING *output)
{
    WCHAR *buf;

    TRACE("(%p, %#lx, %p)\n", input, flags, output);
    if (!input || !output)
        return STATUS_INVALID_PARAMETER;

    buf = HeapAlloc(GetProcessHeap(), 0, input->Length + sizeof(WCHAR));
    if (!buf)
        return STATUS_NO_MEMORY;

    if (input->Length && input->Buffer)
        memcpy(buf, input->Buffer, input->Length);
    buf[input->Length / sizeof(WCHAR)] = 0;

    output->Buffer = buf;
    output->Length = input->Length;
    output->MaximumLength = input->Length + sizeof(WCHAR);
    return STATUS_SUCCESS;
}

void WINAPI AppIDFreeAttributeString(UNICODE_STRING *str)
{
    TRACE("(%p)\n", str);
    if (!str)
        return;
    if (str->Buffer)
    {
        HeapFree(GetProcessHeap(), 0, str->Buffer);
        str->Buffer = NULL;
    }
    str->Length = 0;
    str->MaximumLength = 0;
}

HRESULT WINAPI SrpCloseThreadNetworkContext(HTHREAD_NETWORK_CONTEXT *ctx)
{
    TRACE("(%p)\n", ctx);
    if (!ctx)
        return E_INVALIDARG;
    ctx->ThreadId = 0;
    ctx->ThreadContext = NULL;
    return S_OK;
}

HRESULT WINAPI SrpCloseTrackInstall(HANDLE handle)
{
    struct srp_track_install *ti = handle;

    TRACE("(%p)\n", handle);
    if (!ti || ti->magic != SRP_TRACK_INSTALL_MAGIC)
        return E_INVALIDARG;
    ti->magic = 0;
    HeapFree(GetProcessHeap(), 0, ti);
    return S_OK;
}

HRESULT WINAPI SrpCreateThreadNetworkContext(const WCHAR *enterprise_id, HTHREAD_NETWORK_CONTEXT *ctx)
{
    TRACE("(%s, %p)\n", debugstr_w(enterprise_id), ctx);
    if (!ctx)
        return E_INVALIDARG;
    ctx->ThreadId = GetCurrentThreadId();
    ctx->ThreadContext = (HANDLE)(ULONG_PTR)SRP_NET_CTX_MAGIC;
    return S_OK;
}

HRESULT WINAPI SrpDisablePermissiveModeFileEncryption(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI SrpDoesPolicyAllowAppExecution(const void *package_id, BOOL *is_allowed)
{
    TRACE("(%p, %p)\n", package_id, is_allowed);
    if (!is_allowed)
        return E_INVALIDARG;
    *is_allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI SrpEnablePermissiveModeFileEncryption(const WCHAR *enterprise_id)
{
    FIXME("(%s) stub\n", debugstr_w(enterprise_id));
    if (!enterprise_id)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SrpGetAllowedEnterprises(const WCHAR *app_id, WCHAR **enterprise_ids, ULONG *count)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(app_id), enterprise_ids, count);
    if (!count)
        return E_INVALIDARG;
    if (enterprise_ids)
        *enterprise_ids = NULL;
    *count = 0;
    return S_OK;
}

NTSTATUS WINAPI SrpGetAppxFqbnFromPackageFullName(const WCHAR *package_full_name, UNICODE_STRING *fqbn)
{
    FIXME("(%s, %p) stub\n", debugstr_w(package_full_name), fqbn);
    if (!package_full_name || !fqbn)
        return STATUS_INVALID_PARAMETER;
    fqbn->Buffer = NULL;
    fqbn->Length = 0;
    fqbn->MaximumLength = 0;
    return STATUS_NOT_SUPPORTED;
}

HRESULT WINAPI SrpGetEnterpriseIds(HANDLE token, ULONG *buffer_size, const WCHAR **enterprise_ids, ULONG *count)
{
    TRACE("(%p, %p, %p, %p)\n", token, buffer_size, enterprise_ids, count);
    if (!count)
        return E_INVALIDARG;
    if (buffer_size)
        *buffer_size = 0;
    if (enterprise_ids)
        *enterprise_ids = NULL;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI SrpGetEnterprisePolicy(HANDLE token, DWORD *policy)
{
    TRACE("(%p, %p)\n", token, policy);
    if (!policy)
        return E_INVALIDARG;
    *policy = 0; /* ENTERPRISE_POLICY_NONE */
    return S_OK;
}

HRESULT WINAPI SrpHostingInitialize(DWORD version, DWORD type, void *data, ULONG size)
{
    FIXME("(%lu, %lu, %p, %lu) stub\n", version, type, data, size);
    return S_OK;
}

HRESULT WINAPI SrpHostingTerminate(DWORD type)
{
    FIXME("(%lu) stub\n", type);
    return S_OK;
}

HRESULT WINAPI SrpInheritEnterpriseContext(HANDLE src_token, HANDLE dst_token, const WCHAR *enterprise_id, ULONG flags)
{
    FIXME("(%p, %p, %s, %#lx) stub\n", src_token, dst_token, debugstr_w(enterprise_id), flags);
    if (!src_token || !dst_token)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SrpInheritOriginClaim(HANDLE src_token, HANDLE dst_token, ULONG flags)
{
    FIXME("(%p, %p, %#lx) stub\n", src_token, dst_token, flags);
    if (!src_token || !dst_token)
        return E_INVALIDARG;
    return S_OK;
}

DWORD WINAPI SrpIsAllowed(void *param)
{
    FIXME("(%p) stub\n", param);
    return ERROR_NOT_SUPPORTED;
}

NTSTATUS WINAPI SrpIsTokenService(HANDLE token, BOOLEAN *is_service)
{
    TRACE("(%p, %p)\n", token, is_service);
    if (!is_service)
        return STATUS_INVALID_PARAMETER;
    *is_service = FALSE;
    return STATUS_SUCCESS;
}

HRESULT WINAPI SrpOpenTrackInstall(HANDLE *handle)
{
    struct srp_track_install *ti;

    TRACE("(%p)\n", handle);
    if (!handle)
        return E_INVALIDARG;

    ti = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ti));
    if (!ti)
        return E_OUTOFMEMORY;

    ti->magic = SRP_TRACK_INSTALL_MAGIC;
    *handle = ti;
    return S_OK;
}

HRESULT WINAPI SrpRestoreEnterpriseContext(void *ctx)
{
    FIXME("(%p) stub\n", ctx);
    if (!ctx)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SrpSetTokenEnterpriseId(HANDLE token, const WCHAR *enterprise_id)
{
    FIXME("(%p, %s) stub\n", token, debugstr_w(enterprise_id));
    if (!token)
        return E_INVALIDARG;
    return S_OK;
}
