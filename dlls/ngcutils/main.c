/*
 * Next Generation Cryptography Utilities Library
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
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ngcutils);

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **obj)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(clsid), debugstr_guid(iid), obj);
    if (!obj) return E_POINTER;
    *obj = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI NgcAreCacheTypeApiFlagsValid(DWORD flags, BOOL *valid)
{
    DWORD masked;

    TRACE("(%#lx, %p)\n", flags, valid);
    if (!valid) return E_POINTER;
    masked = flags & 0x70;
    *valid = (masked == 0 || (masked & (masked - 1)) == 0);
    return S_OK;
}

HRESULT WINAPI NgcAreNCryptCacheTypeApiFlagsValid(DWORD flags, BOOL *valid)
{
    DWORD masked;

    TRACE("(%#lx, %p)\n", flags, valid);
    if (!valid) return E_POINTER;
    masked = flags & 0x7;
    *valid = (masked == 0 || (masked & (masked - 1)) == 0);
    return S_OK;
}

HRESULT WINAPI NgcAreStringsEqual(LPCWSTR str1, LPCWSTR str2, BOOL *equal)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(str1), debugstr_w(str2), equal);
    if (!str1 || !str2 || !equal) return E_POINTER;
    *equal = (wcscmp(str1, str2) == 0);
    return S_OK;
}

HRESULT WINAPI NgcBuildDefaultDecryptionKeyNameString(LPCWSTR id, LPCWSTR domain, LPWSTR *out_name)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(id), debugstr_w(domain), out_name);
    if (!out_name) return E_POINTER;
    *out_name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcBuildKeyNameString(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3,
        LPCWSTR s4, LPCWSTR s5, LPWSTR *out_name)
{
    FIXME("(%s, %s, %s, %s, %s, %p) stub\n", debugstr_w(s1), debugstr_w(s2),
          debugstr_w(s3), debugstr_w(s4), debugstr_w(s5), out_name);
    if (!out_name) return E_POINTER;
    *out_name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcCallerIsAppContainer(BOOL *is_appcontainer)
{
    TRACE("(%p)\n", is_appcontainer);
    if (!is_appcontainer) return E_POINTER;
    *is_appcontainer = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcCoMemAllocCopy(const void *src, DWORD size, void **dst)
{
    void *buf;

    TRACE("(%p, %lu, %p)\n", src, size, dst);
    if (!src || !dst) return E_POINTER;
    *dst = NULL;
    if (!size) return E_INVALIDARG;
    buf = CoTaskMemAlloc(size);
    if (!buf) return E_OUTOFMEMORY;
    memcpy(buf, src, size);
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI NgcCoMemResourceStringAllocCopy(HINSTANCE inst, UINT res_id, LPWSTR *out_str)
{
    FIXME("(%p, %u, %p) stub\n", inst, res_id, out_str);
    if (!out_str) return E_POINTER;
    *out_str = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcDeviceLockIsEnforcementPending(BOOL *pending)
{
    TRACE("(%p)\n", pending);
    if (!pending) return E_POINTER;
    *pending = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcGetAttestationStatement(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetAuthPackageId(void *lsa_handle, ULONG *package_id)
{
    FIXME("(%p, %p) stub\n", lsa_handle, package_id);
    if (!package_id) return E_POINTER;
    *package_id = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetCallerAppContainerSid(LPWSTR *sid_str)
{
    FIXME("(%p) stub\n", sid_str);
    if (!sid_str) return E_POINTER;
    *sid_str = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetCallerSid(LPWSTR *sid_str)
{
    FIXME("(%p) stub\n", sid_str);
    if (!sid_str) return E_POINTER;
    *sid_str = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetCryptoRegistryLocation(DWORD flags, LPWSTR *path)
{
    FIXME("(%#lx, %p) stub\n", flags, path);
    if (!path) return E_POINTER;
    *path = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetNCryptBinaryBlob(void *handle, LPCWSTR prop, BYTE **blob, DWORD *size)
{
    FIXME("(%p, %s, %p, %p) stub\n", handle, debugstr_w(prop), blob, size);
    if (!blob || !size) return E_POINTER;
    *blob = NULL;
    *size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetSmartCardReaderAndContainerName(void *arg1, void *arg2)
{
    FIXME("(%p, %p) stub\n", arg1, arg2);
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetUserNameAndDomain(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetUserSid(void *arg1, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", arg1, arg2, arg3);
    return E_NOTIMPL;
}

HRESULT WINAPI NgcIsCertTrustEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);
    if (!enabled) return E_POINTER;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcIsCloudTrustEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);
    if (!enabled) return E_POINTER;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcIsConsumerUser(LPCWSTR user_sid, BOOL *is_consumer)
{
    TRACE("(%s, %p)\n", debugstr_w(user_sid), is_consumer);
    if (!user_sid || !is_consumer) return E_POINTER;
    *is_consumer = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcIsInsecureTpm(BOOL *insecure)
{
    TRACE("(%p)\n", insecure);
    if (!insecure) return E_POINTER;
    *insecure = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcIsPolicyEnabled(DWORD policy, BOOL *enabled)
{
    TRACE("(%lu, %p)\n", policy, enabled);
    if (!enabled) return E_POINTER;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcIsPostLogonCachingDisabled(BOOL *disabled)
{
    TRACE("(%p)\n", disabled);
    if (!disabled) return E_POINTER;
    *disabled = TRUE;
    return S_OK;
}

HRESULT WINAPI NgcPackGestureCollectionInputSerializationBuffer(const void *arg1, DWORD arg2,
        const void *arg3, DWORD arg4, const void *arg5, DWORD arg6, BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu, %p, %p) stub\n",
          arg1, arg2, arg3, arg4, arg5, arg6, out_buf, out_len);
    if (!out_buf || !out_len) return E_POINTER;
    *out_buf = NULL;
    *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSetBioProtectorUpdateNeeded(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI NgcSetNCryptBoolProperty(void *handle, LPCWSTR prop, BOOL value)
{
    FIXME("(%p, %s, %d) stub\n", handle, debugstr_w(prop), value);
    if (!handle || !prop) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSetNCryptDwordProperty(void *handle, LPCWSTR prop, DWORD value)
{
    FIXME("(%p, %s, %lu) stub\n", handle, debugstr_w(prop), value);
    if (!handle || !prop) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSetNCryptUiPolicy(void *handle, const void *policy)
{
    FIXME("(%p, %p) stub\n", handle, policy);
    if (!handle || !policy) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSetNCryptWindowHandle(void *handle, HWND hwnd)
{
    FIXME("(%p, %p) stub\n", handle, hwnd);
    if (!handle) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcUnpackGestureCollectionInputSerializationBuffer(const BYTE *buf, DWORD len,
        void *arg3, void *arg4, void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%p, %lu, %p, %p, %p, %p, %p, %p) stub\n", buf, len, arg3, arg4, arg5, arg6, arg7, arg8);
    if (!buf || !len) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcUnpackNegotiateInputSerializationBuffer(const BYTE *buf, DWORD len,
        void *arg3, void *arg4, void *arg5, void *arg6)
{
    FIXME("(%p, %lu, %p, %p, %p, %p) stub\n", buf, len, arg3, arg4, arg5, arg6);
    if (!buf || !len) return E_INVALIDARG;
    return E_NOTIMPL;
}
