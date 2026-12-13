/*
 * Next Generation Cryptography Key Enumeration Library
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
#include "objbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ngckeyenum);

HRESULT WINAPI NgcCredProvEnumLogonKeys(LPCWSTR user_sid, void **keys, DWORD *count)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(user_sid), keys, count);
    if (!keys || !count) return E_INVALIDARG;
    *keys = NULL;
    *count = 0;
    return S_OK;
}

void WINAPI NgcCredProvFreeBuffer(void *buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer)
        CoTaskMemFree(buffer);
}

HRESULT WINAPI NgcCredProvInvalidateLogonKeysCache(LPCWSTR user_sid)
{
    TRACE("(%s)\n", debugstr_w(user_sid));
    return S_OK;
}

HRESULT WINAPI NgcSerializeConvenienceCredential(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3, LPCWSTR s4,
        LPCWSTR s5, LPCWSTR s6, DWORD flags, void *arg8, void *arg9, void *arg10,
        BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %s, %s, %s, %#lx, %p, %p, %p, %p, %p) stub\n",
          debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), debugstr_w(s4),
          debugstr_w(s5), debugstr_w(s6), flags, arg8, arg9, arg10, out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializeConveniencePasswordChangeCredential(LPCWSTR s1, LPCWSTR s2,
        LPCWSTR s3, LPCWSTR s4, BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %s, %p, %p) stub\n",
          debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), debugstr_w(s4), out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializeKeyCredential(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3, LPCWSTR s4,
        const BYTE *in_buf, DWORD in_len, void *arg7, BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %s, %p, %lu, %p, %p, %p) stub\n",
          debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), debugstr_w(s4),
          in_buf, in_len, arg7, out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializeKeyCredentialEx(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3, LPCWSTR s4,
        const BYTE *in_buf, DWORD in_len, DWORD flags, void *arg8, BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %s, %p, %lu, %#lx, %p, %p, %p) stub\n",
          debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), debugstr_w(s4),
          in_buf, in_len, flags, arg8, out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializeKeyPasswordChangeCredential(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3,
        LPCWSTR s4, const BYTE *in_buf, DWORD in_len, void *arg7, void *arg8,
        BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %s, %p, %lu, %p, %p, %p, %p) stub\n",
          debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), debugstr_w(s4),
          in_buf, in_len, arg7, arg8, out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializeKeySspiCredential(LPCWSTR s1, LPCWSTR s2,
        BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(s1), debugstr_w(s2), out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializeMsaPasswordCredential(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3,
        BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializePasswordCredential(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3, LPCWSTR s4,
        DWORD flags, BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %s, %#lx, %p, %p) stub\n",
          debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), debugstr_w(s4), flags, out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSerializeSmartCardCredential(LPCWSTR s1, LPCWSTR s2, LPCWSTR s3,
        BYTE **out_buf, DWORD *out_len)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_w(s1), debugstr_w(s2), debugstr_w(s3), out_buf, out_len);
    if (out_buf) *out_buf = NULL;
    if (out_len) *out_len = 0;
    return E_NOTIMPL;
}
