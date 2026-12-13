/*
 * Storage Protection / EFS WinRT (efswrt.dll)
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
#include "objbase.h"
#include "winstring.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(efswrt);

#define DPM_STREAM_MAGIC 0x44504D53 /* 'DPMS' */

struct dpm_stream
{
    DWORD magic;
    DWORD flags;
};

HRESULT WINAPI CdplGetFileProtectionLevel(const WCHAR *file_path, DWORD *level)
{
    FIXME("(%s, %p) stub\n", debugstr_w(file_path), level);
    if (!file_path || !level)
        return E_INVALIDARG;
    *level = 0;
    return S_OK;
}

HRESULT WINAPI CdplGetFileProtectionLevelAndUser(const WCHAR *file_path, DWORD *level, WCHAR **user_sid)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(file_path), level, user_sid);
    if (!file_path || !level)
        return E_INVALIDARG;
    *level = 0;
    if (user_sid)
        *user_sid = NULL;
    return S_OK;
}

HRESULT WINAPI CdplIsAppAllowedToRun(const WCHAR *app_id, BOOL *allowed)
{
    TRACE("(%s, %p)\n", debugstr_w(app_id), allowed);
    if (!allowed)
        return E_INVALIDARG;
    *allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI CdplIsAppDataProtectionSupported(const WCHAR *user_sid, const WCHAR *package_name,
        DWORD flags, BOOL *supported)
{
    TRACE("(%s, %s, %#lx, %p)\n", debugstr_w(user_sid), debugstr_w(package_name), flags, supported);
    if (!supported)
        return E_INVALIDARG;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI CdplIsSupported(BOOL *supported)
{
    TRACE("(%p)\n", supported);
    if (!supported)
        return E_INVALIDARG;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI CdplProtectFileToLevel(const WCHAR *file_path, DWORD level)
{
    FIXME("(%s, %lu) stub\n", debugstr_w(file_path), level);
    if (!file_path)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI CdplProtectFileToLevelWithResult(const WCHAR *file_path, DWORD level, DWORD *result)
{
    FIXME("(%s, %lu, %p) stub\n", debugstr_w(file_path), level, result);
    if (!file_path)
        return E_INVALIDARG;
    if (result)
        *result = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI CdplProtectKnownUserFolders(void)
{
    FIXME("() stub\n");
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI CdplProtectSecretToLevel(const BYTE *input, DWORD input_size, DWORD level,
        BYTE **output, DWORD *output_size)
{
    FIXME("(%p, %lu, %lu, %p, %p) stub\n", input, input_size, level, output, output_size);
    if (!input || !output || !output_size)
        return E_INVALIDARG;
    *output = NULL;
    *output_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI CdplSetIsPolicyEnabledForCurrentUser(BOOL enabled)
{
    FIXME("(%d) stub\n", enabled);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI CdplSetIsPolicyEnabledForUser(const WCHAR *user_sid, BOOL enabled)
{
    FIXME("(%s, %d) stub\n", debugstr_w(user_sid), enabled);
    if (!user_sid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI CdplUnprotectSecret(const BYTE *input, DWORD input_size, BYTE **output, DWORD *output_size)
{
    FIXME("(%p, %lu, %p, %p) stub\n", input, input_size, output, output_size);
    if (!input || !output || !output_size)
        return E_INVALIDARG;
    *output = NULL;
    *output_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING class_id, void **factory)
{
    FIXME("(%p, %p) stub\n", class_id, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DpmBufferFree(void *buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer)
        HeapFree(GetProcessHeap(), 0, buffer);
    return S_OK;
}

HRESULT WINAPI DpmProtectSecretToIdentity(const WCHAR *identity, const BYTE *input, DWORD input_size,
        DWORD flags, void *reserved1, void *reserved2, BYTE **output, DWORD *output_size)
{
    FIXME("(%s, %p, %lu, %#lx, %p, %p, %p, %p) stub\n", debugstr_w(identity), input, input_size,
          flags, reserved1, reserved2, output, output_size);
    if (!identity || !input || !output || !output_size)
        return E_INVALIDARG;
    *output = NULL;
    *output_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DpmStreamClose(HANDLE stream)
{
    struct dpm_stream *s = stream;

    TRACE("(%p)\n", stream);
    if (!s || s->magic != DPM_STREAM_MAGIC)
        return E_INVALIDARG;
    s->magic = 0;
    HeapFree(GetProcessHeap(), 0, s);
    return S_OK;
}

HRESULT WINAPI DpmStreamOpenToProtectToIdentity(const WCHAR *identity, DWORD flags,
        void *callback, void *context, HANDLE *stream)
{
    struct dpm_stream *s;

    FIXME("(%s, %#lx, %p, %p, %p) stub\n", debugstr_w(identity), flags, callback, context, stream);
    if (!identity || !stream)
        return E_INVALIDARG;
    s = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*s));
    if (!s)
        return E_OUTOFMEMORY;
    s->magic = DPM_STREAM_MAGIC;
    s->flags = flags;
    *stream = s;
    return S_OK;
}

HRESULT WINAPI DpmStreamOpenToUnprotect(void *callback, void *context, HANDLE *stream)
{
    struct dpm_stream *s;

    FIXME("(%p, %p, %p) stub\n", callback, context, stream);
    if (!stream)
        return E_INVALIDARG;
    s = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*s));
    if (!s)
        return E_OUTOFMEMORY;
    s->magic = DPM_STREAM_MAGIC;
    *stream = s;
    return S_OK;
}

HRESULT WINAPI DpmStreamUpdate(HANDLE stream, const BYTE *data, DWORD size, BOOL final_block)
{
    struct dpm_stream *s = stream;

    FIXME("(%p, %p, %lu, %d) stub\n", stream, data, size, final_block);
    if (!s || s->magic != DPM_STREAM_MAGIC)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DpmUnprotectSecret(const BYTE *input, DWORD input_size, DWORD flags,
        void *reserved, BYTE **output, DWORD *output_size)
{
    FIXME("(%p, %lu, %#lx, %p, %p, %p) stub\n", input, input_size, flags, reserved, output, output_size);
    if (!input || !output || !output_size)
        return E_INVALIDARG;
    *output = NULL;
    *output_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI EnterpriseDataCopyProtection(const WCHAR *source, const WCHAR *target, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(source), debugstr_w(target), flags);
    if (!source || !target)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EnterpriseDataGetStatus(const WCHAR *file_path, DWORD *status)
{
    FIXME("(%s, %p) stub\n", debugstr_w(file_path), status);
    if (!file_path || !status)
        return E_INVALIDARG;
    *status = 0;
    return S_OK;
}

HRESULT WINAPI EnterpriseDataProtect(const WCHAR *file_path, const WCHAR *identity, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(file_path), debugstr_w(identity), flags);
    if (!file_path || !identity)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI EnterpriseDataRevoke(const WCHAR *identity)
{
    FIXME("(%s) stub\n", debugstr_w(identity));
    if (!identity)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FreeIdentityProtectorList(void *list)
{
    TRACE("(%p)\n", list);
    if (list)
        HeapFree(GetProcessHeap(), 0, list);
    return S_OK;
}

HRESULT WINAPI GetEnterpriseActionForCopy(const WCHAR *src_path, const WCHAR *dst_path,
        const WCHAR *src_id, const WCHAR *dst_id, const WCHAR *app_id, const WCHAR *extra,
        DWORD *action, void *p8, void *p9)
{
    FIXME("(%s, %s, %s, %s, %s, %s, %p, %p, %p) stub\n", debugstr_w(src_path), debugstr_w(dst_path),
          debugstr_w(src_id), debugstr_w(dst_id), debugstr_w(app_id), debugstr_w(extra),
          action, p8, p9);
    if (action)
        *action = 0; /* Allowed */
    return S_OK;
}

HRESULT WINAPI GetEnterpriseIdForNetworkPath(const WCHAR *network_path, const WCHAR *identity_hint,
        WCHAR **enterprise_id)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(network_path), debugstr_w(identity_hint), enterprise_id);
    if (!network_path || !enterprise_id)
        return E_INVALIDARG;
    *enterprise_id = NULL;
    return S_OK;
}

HRESULT WINAPI ProtectFileToEnterpriseIdentity(const WCHAR *file_path, const WCHAR *identity)
{
    FIXME("(%s, %s) stub\n", debugstr_w(file_path), debugstr_w(identity));
    if (!file_path || !identity)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI ProtectFileToIdentity(const WCHAR *file_path, const WCHAR *identity, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(file_path), debugstr_w(identity), flags);
    if (!file_path || !identity)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI ProtectOrReprotectFileToIdentity(const WCHAR *file_path, const WCHAR *identity)
{
    FIXME("(%s, %s) stub\n", debugstr_w(file_path), debugstr_w(identity));
    if (!file_path || !identity)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI QueryIdentityProtectors(const WCHAR *file_path, void **protectors)
{
    FIXME("(%s, %p) stub\n", debugstr_w(file_path), protectors);
    if (!file_path || !protectors)
        return E_INVALIDARG;
    *protectors = NULL;
    return S_OK;
}

HRESULT WINAPI UnprotectFile(const WCHAR *file_path, const void *options)
{
    FIXME("(%s, %p) stub\n", debugstr_w(file_path), options);
    if (!file_path)
        return E_INVALIDARG;
    return S_OK;
}
