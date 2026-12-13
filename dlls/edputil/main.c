/*
 * Enterprise Data Protection Utilities (edputil.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(edputil);

#define EDP_CONTEXT_IS_EXEMPT      0x00000001
#define EDP_POLICY_RESULT_ALLOWED  1

typedef struct _EDP_CONTEXT
{
    DWORD contextStates;
    ULONG allowedEnterpriseIdForClipboardCopyCount;
    WCHAR *enterpriseIdForUIEnforcement;
    WCHAR *allowedEnterpriseIdForClipboardCopy[1];
} EDP_CONTEXT;

static EDP_CONTEXT *edp_alloc_exempt_context(void)
{
    EDP_CONTEXT *ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (ctx)
        ctx->contextStates = EDP_CONTEXT_IS_EXEMPT;
    return ctx;
}

HRESULT WINAPI EdpAddAppClipboardConsentInCache(const WCHAR *app_id)
{
    FIXME("(%s) stub\n", debugstr_w(app_id));
    if (!app_id)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EdpAuditAction(const WCHAR *target_app_id, DWORD action, const WCHAR *src_name,
        const WCHAR *src_id, const WCHAR *dst_name, const WCHAR *dst_id, void *extra)
{
    FIXME("(%s, %lu, %s, %s, %s, %s, %p) stub\n", debugstr_w(target_app_id), action,
          debugstr_w(src_name), debugstr_w(src_id), debugstr_w(dst_name), debugstr_w(dst_id), extra);
    return S_OK;
}

HRESULT WINAPI EdpCanCallerAccessWin32Clipboard(BOOL *allowed)
{
    TRACE("(%p)\n", allowed);
    if (!allowed)
        return E_INVALIDARG;
    *allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI EdpCheckAccess(const WCHAR *source_id, const WCHAR *target_id, DWORD *result)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(source_id), debugstr_w(target_id), result);
    if (!result)
        return E_INVALIDARG;
    *result = EDP_POLICY_RESULT_ALLOWED;
    return S_OK;
}

HRESULT WINAPI EdpCheckAccessForContext(const WCHAR *source_id, const EDP_CONTEXT *target_ctx, DWORD *result)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(source_id), target_ctx, result);
    if (!target_ctx || !result)
        return E_INVALIDARG;
    *result = EDP_POLICY_RESULT_ALLOWED;
    return S_OK;
}

BOOL WINAPI EdpCheckIsDpapiNgEntId(const WCHAR *enterprise_id)
{
    TRACE("(%s)\n", debugstr_w(enterprise_id));
    return FALSE;
}

BOOL WINAPI EdpCheckIsRmsEntId(const WCHAR *enterprise_id)
{
    TRACE("(%s)\n", debugstr_w(enterprise_id));
    return FALSE;
}

void WINAPI EdpClearClipboardMetaData(void)
{
    TRACE("()\n");
}

HRESULT WINAPI EdpConvertProtectorToExternalId(const WCHAR *protector, WCHAR **external_id)
{
    FIXME("(%s, %p) stub\n", debugstr_w(protector), external_id);
    if (!protector || !external_id)
        return E_INVALIDARG;
    *external_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

void WINAPI EdpFreeContext(EDP_CONTEXT *context)
{
    TRACE("(%p)\n", context);
    if (context)
        HeapFree(GetProcessHeap(), 0, context);
}

HRESULT WINAPI EdpGetAppLockerUniqueAppIdentifier(DWORD pid, WCHAR **app_id)
{
    FIXME("(%lu, %p) stub\n", pid, app_id);
    if (!app_id)
        return E_INVALIDARG;
    *app_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI EdpGetAppLockerUniqueAppIdentifierByToken(HANDLE token, WCHAR **app_id)
{
    FIXME("(%p, %p) stub\n", token, app_id);
    if (!app_id)
        return E_INVALIDARG;
    *app_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI EdpGetAppLockerUniqueAppIdentifierByTokenEx(HANDLE token, DWORD flags, WCHAR **app_id)
{
    FIXME("(%p, %#lx, %p) stub\n", token, flags, app_id);
    if (!app_id)
        return E_INVALIDARG;
    *app_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI EdpGetClipboardAccessDeniedData(UINT format, HANDLE *data)
{
    FIXME("(%u, %p) stub\n", format, data);
    if (!data)
        return E_INVALIDARG;
    *data = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpGetContextForBinaryPath(const WCHAR *binary_path, EDP_CONTEXT **context)
{
    TRACE("(%s, %p)\n", debugstr_w(binary_path), context);
    if (!binary_path || !context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpGetContextForImpersonatedToken(HANDLE token, EDP_CONTEXT **context)
{
    TRACE("(%p, %p)\n", token, context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpGetContextForPackageFullName(const WCHAR *package_name, EDP_CONTEXT **context)
{
    TRACE("(%s, %p)\n", debugstr_w(package_name), context);
    if (!package_name || !context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpGetContextForProcess(DWORD pid, EDP_CONTEXT **context)
{
    TRACE("(%lu, %p)\n", pid, context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpGetContextForWindow(HWND hwnd, EDP_CONTEXT **context)
{
    TRACE("(%p, %p)\n", hwnd, context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpGetDataInfoFromDataObject(void *data_object, void *info)
{
    FIXME("(%p, %p) stub\n", data_object, info);
    if (!data_object || !info)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EdpGetDataInfoFromWin32Clipboard(void *info)
{
    FIXME("(%p) stub\n", info);
    if (!info)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EdpGetEnterpriseIdForClipboard(WCHAR **enterprise_id)
{
    TRACE("(%p)\n", enterprise_id);
    if (!enterprise_id)
        return E_INVALIDARG;
    *enterprise_id = NULL;
    return S_OK;
}

HRESULT WINAPI EdpGetEnterpriseIdForDataObject(void *data_object, WCHAR **enterprise_id)
{
    TRACE("(%p, %p)\n", data_object, enterprise_id);
    if (!data_object || !enterprise_id)
        return E_INVALIDARG;
    *enterprise_id = NULL;
    return S_OK;
}

HRESULT WINAPI EdpGetEnterpriseIdForUIEnforcement(WCHAR **enterprise_id)
{
    TRACE("(%p)\n", enterprise_id);
    if (!enterprise_id)
        return E_INVALIDARG;
    *enterprise_id = NULL;
    return S_OK;
}

HRESULT WINAPI EdpGetEnterpriseIdForUIEnforcementFromProcess(DWORD pid, WCHAR **enterprise_id)
{
    TRACE("(%lu, %p)\n", pid, enterprise_id);
    if (!enterprise_id)
        return E_INVALIDARG;
    *enterprise_id = NULL;
    return S_OK;
}

HRESULT WINAPI EdpGetFilePathsForDataObject(void *data_object, void **paths)
{
    FIXME("(%p, %p) stub\n", data_object, paths);
    if (!data_object || !paths)
        return E_INVALIDARG;
    *paths = NULL;
    return S_OK;
}

BOOL WINAPI EdpGetIsManaged(void)
{
    TRACE("() -> FALSE\n");
    return FALSE;
}

HRESULT WINAPI EdpGetPersonalEnterpriseIdString(WCHAR **enterprise_id)
{
    TRACE("(%p)\n", enterprise_id);
    if (!enterprise_id)
        return E_INVALIDARG;
    *enterprise_id = NULL;
    return S_OK;
}

HRESULT WINAPI EdpGetPrimaryIdentities(WCHAR **identities, DWORD *count)
{
    TRACE("(%p, %p)\n", identities, count);
    if (!identities || !count)
        return E_INVALIDARG;
    *identities = NULL;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI EdpGetPrimaryIdentityIfManaged(const WCHAR *identity, WCHAR **primary_identity)
{
    TRACE("(%s, %p)\n", debugstr_w(identity), primary_identity);
    if (!primary_identity)
        return E_INVALIDARG;
    *primary_identity = NULL;
    return S_OK;
}

HRESULT WINAPI EdpGetRevocationInfo(void *p1, void *p2, void *p3, ULONGLONG timestamp,
        void *p5, void *p6, void *p7, void *p8)
{
    FIXME("(%p, %p, %p, %I64u, %p, %p, %p, %p) stub\n", p1, p2, p3, timestamp, p5, p6, p7, p8);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI EdpGetSourceAppIdForClipboard(WCHAR **app_id)
{
    TRACE("(%p)\n", app_id);
    if (!app_id)
        return E_INVALIDARG;
    *app_id = NULL;
    return S_OK;
}

HRESULT WINAPI EdpGetSourceIsEnlightenedForClipboard(BOOL *enlightened)
{
    TRACE("(%p)\n", enlightened);
    if (!enlightened)
        return E_INVALIDARG;
    *enlightened = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpGetWindowFromThreadId(DWORD thread_id, HWND *hwnd, void *reserved)
{
    FIXME("(%lu, %p, %p) stub\n", thread_id, hwnd, reserved);
    if (!hwnd)
        return E_INVALIDARG;
    *hwnd = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI EdpIsAppClipboardConsentCached(const WCHAR *app_id, BOOL *cached)
{
    TRACE("(%s, %p)\n", debugstr_w(app_id), cached);
    if (!cached)
        return E_INVALIDARG;
    *cached = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpIsContextExemptOrEnlightenedAllowed(const EDP_CONTEXT *context, DWORD flags, BOOL *allowed)
{
    TRACE("(%p, %#lx, %p)\n", context, flags, allowed);
    if (!allowed)
        return E_INVALIDARG;
    *allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI EdpIsFileAccessAllowed(const WCHAR *file_path, const WCHAR *enterprise_id, BOOL *allowed)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(file_path), debugstr_w(enterprise_id), allowed);
    if (!allowed)
        return E_INVALIDARG;
    *allowed = TRUE;
    return S_OK;
}

BOOL WINAPI EdpIsUIPolicyEvaluationEnabledForThread(void)
{
    TRACE("() -> FALSE\n");
    return FALSE;
}

HRESULT WINAPI EdpIsValidSubjectForEncryption(const WCHAR *subject, BOOL *valid)
{
    TRACE("(%s, %p)\n", debugstr_w(subject), valid);
    if (!valid)
        return E_INVALIDARG;
    *valid = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpParseIdentityString(const WCHAR *identity, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%s, %p, %p, %p, %p) stub\n", debugstr_w(identity), p2, p3, p4, p5);
    if (!identity)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpParseProtectorDescriptor(const WCHAR *descriptor, void *p2, void *p3, void *p4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(descriptor), p2, p3, p4);
    if (!descriptor)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpQueryIdentityWithProtectorDescriptor(const WCHAR *descriptor, WCHAR **identity)
{
    FIXME("(%s, %p) stub\n", debugstr_w(descriptor), identity);
    if (!descriptor || !identity)
        return E_INVALIDARG;
    *identity = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI EdpRequestAccess(const WCHAR *source_id, const WCHAR *target_id, const void *override_data,
        DWORD flags, void *callback, void *context, DWORD *result)
{
    FIXME("(%s, %s, %p, %#lx, %p, %p, %p) stub\n", debugstr_w(source_id), debugstr_w(target_id),
          override_data, flags, callback, context, result);
    if (result)
        *result = EDP_POLICY_RESULT_ALLOWED;
    return S_OK;
}

HRESULT WINAPI EdpRequestAccessForContext(const WCHAR *source_id, const EDP_CONTEXT *target_ctx,
        const void *override_data, DWORD flags, void *callback, void *context, DWORD *result)
{
    FIXME("(%s, %p, %p, %#lx, %p, %p, %p) stub\n", debugstr_w(source_id), target_ctx,
          override_data, flags, callback, context, result);
    if (result)
        *result = EDP_POLICY_RESULT_ALLOWED;
    return S_OK;
}

HRESULT WINAPI EdpSetEnterpriseIdForClipboard(const WCHAR *enterprise_id)
{
    FIXME("(%s) stub\n", debugstr_w(enterprise_id));
    return S_OK;
}

HRESULT WINAPI EdpSetSourceAppIdForClipboard(const WCHAR *app_id)
{
    FIXME("(%s) stub\n", debugstr_w(app_id));
    return S_OK;
}

HRESULT WINAPI EdpSetSourceIsEnlightenedForClipboard(BOOL enlightened)
{
    FIXME("(%d) stub\n", enlightened);
    return S_OK;
}

HRESULT WINAPI EdpShouldShowEnterpriseIndicator(const WCHAR *enterprise_id, BOOL *show)
{
    TRACE("(%s, %p)\n", debugstr_w(enterprise_id), show);
    if (!show)
        return E_INVALIDARG;
    *show = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpUtilCreateEnterpriseContextFromEnterpriseId(const WCHAR *enterprise_id, EDP_CONTEXT **context)
{
    TRACE("(%s, %p)\n", debugstr_w(enterprise_id), context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

void WINAPI EdpUtilFreeEnterpriseContext(EDP_CONTEXT *context)
{
    EdpFreeContext(context);
}

HRESULT WINAPI EdpUtilGetEnterpriseContextByName(const WCHAR *name, DWORD flags, EDP_CONTEXT **context)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_w(name), flags, context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpUtilGetEnterpriseContextByProcess(HANDLE process, EDP_CONTEXT **context)
{
    TRACE("(%p, %p)\n", process, context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpUtilGetEnterpriseContextByWindowHandle(HWND hwnd, EDP_CONTEXT **context)
{
    TRACE("(%p, %p)\n", hwnd, context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpUtilGetEnterpriseContextForCurrentView(EDP_CONTEXT **context)
{
    TRACE("(%p)\n", context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpUtilGetEnterpriseContextForView(void *view, EDP_CONTEXT **context)
{
    TRACE("(%p, %p)\n", view, context);
    if (!context)
        return E_INVALIDARG;
    *context = edp_alloc_exempt_context();
    return *context ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI EdpUtilIsAppEnlightened(HANDLE process, BOOL *enlightened)
{
    TRACE("(%p, %p)\n", process, enlightened);
    if (!enlightened)
        return E_INVALIDARG;
    *enlightened = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpUtilQueryPolicy(const WCHAR *p1, const WCHAR *p2, const WCHAR *p3, DWORD flags,
        void *p5, void *p6, void *p7, void *p8, void *p9, void *p10, void *p11)
{
    FIXME("(%s, %s, %s, %#lx, ...) stub\n", debugstr_w(p1), debugstr_w(p2), debugstr_w(p3), flags);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI GetProcessUniqueIdFromToken(HANDLE token, WCHAR **unique_id)
{
    FIXME("(%p, %p) stub\n", token, unique_id);
    if (!unique_id)
        return E_INVALIDARG;
    *unique_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}
