/*
 * Windows Firewall Base Library - string & SDDL helpers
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

#include <string.h>
#include <wchar.h>

#include "fwbase_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwbase);

HRESULT WINAPI FwStringCopy(const WCHAR *src, WCHAR **dst)
{
    SIZE_T len;
    WCHAR *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    len = wcslen(src);
    buf = FwBaseAlloc((len + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    memcpy(buf, src, (len + 1) * sizeof(WCHAR));
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwStringCopyA(const char *src, char **dst)
{
    SIZE_T len;
    char *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    len = strlen(src);
    buf = FwBaseAlloc(len + 1);
    if (!buf)
        return E_OUTOFMEMORY;
    memcpy(buf, src, len + 1);
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwMultiByteToWideChar(UINT codepage, const char *src, WCHAR **dst)
{
    int needed;
    WCHAR *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    needed = MultiByteToWideChar(codepage, 0, src, -1, NULL, 0);
    if (needed <= 0)
        return HRESULT_FROM_WIN32(GetLastError());
    buf = FwBaseAlloc(needed * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    if (!MultiByteToWideChar(codepage, 0, src, -1, buf, needed))
    {
        DWORD err = GetLastError();
        FwBaseFree(buf);
        return HRESULT_FROM_WIN32(err);
    }
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwStringCopyAtoWAlloc(const char *src, DWORD len, WCHAR **dst)
{
    int in_len, needed;
    WCHAR *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    in_len = len ? (int)len : -1;
    needed = MultiByteToWideChar(CP_ACP, 0, src, in_len, NULL, 0);
    if (needed <= 0)
        return HRESULT_FROM_WIN32(GetLastError());
    buf = FwBaseAlloc((needed + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    if (!MultiByteToWideChar(CP_ACP, 0, src, in_len, buf, needed))
    {
        DWORD err = GetLastError();
        FwBaseFree(buf);
        return HRESULT_FROM_WIN32(err);
    }
    buf[needed] = 0;
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwStringCopyWtoAAlloc(const WCHAR *src, DWORD len, char **dst)
{
    int in_len, needed;
    char *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    in_len = len ? (int)len : -1;
    needed = WideCharToMultiByte(CP_ACP, 0, src, in_len, NULL, 0, NULL, NULL);
    if (needed <= 0)
        return HRESULT_FROM_WIN32(GetLastError());
    buf = FwBaseAlloc(needed + 1);
    if (!buf)
        return E_OUTOFMEMORY;
    if (!WideCharToMultiByte(CP_ACP, 0, src, in_len, buf, needed, NULL, NULL))
    {
        DWORD err = GetLastError();
        FwBaseFree(buf);
        return HRESULT_FROM_WIN32(err);
    }
    buf[needed] = 0;
    *dst = buf;
    return S_OK;
}

HRESULT WINAPIV FwStringBuild(WCHAR **out, const WCHAR *first, ...)
{
    va_list ap;
    const WCHAR *part;
    SIZE_T total = 0;
    WCHAR *buf, *p;

    if (!out)
        return E_INVALIDARG;
    *out = NULL;
    if (!first)
        return S_OK;

    total = wcslen(first);
    va_start(ap, first);
    while ((part = va_arg(ap, const WCHAR *)) != NULL)
        total += wcslen(part);
    va_end(ap);

    buf = FwBaseAlloc((total + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;

    p = buf;
    total = wcslen(first);
    memcpy(p, first, total * sizeof(WCHAR));
    p += total;

    va_start(ap, first);
    while ((part = va_arg(ap, const WCHAR *)) != NULL)
    {
        SIZE_T len = wcslen(part);
        memcpy(p, part, len * sizeof(WCHAR));
        p += len;
    }
    va_end(ap);
    *p = 0;
    *out = buf;
    return S_OK;
}

HRESULT WINAPI FwStringPrefixCopy(const WCHAR *src, SIZE_T prefix_len, WCHAR **dst)
{
    SIZE_T actual_len;
    WCHAR *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    actual_len = wcslen(src);
    if (prefix_len < actual_len)
        actual_len = prefix_len;
    buf = FwBaseAlloc((actual_len + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    memcpy(buf, src, actual_len * sizeof(WCHAR));
    buf[actual_len] = 0;
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwStringBuildWithPrefix(const WCHAR *prefix, const WCHAR *str, SIZE_T str_len, WCHAR **dst)
{
    SIZE_T plen, slen;
    WCHAR *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    plen = prefix ? wcslen(prefix) : 0;
    slen = str ? wcslen(str) : 0;
    if (str_len < slen)
        slen = str_len;
    if (!plen && !slen)
        return S_OK;
    buf = FwBaseAlloc((plen + slen + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    if (plen)
        memcpy(buf, prefix, plen * sizeof(WCHAR));
    if (slen)
        memcpy(buf + plen, str, slen * sizeof(WCHAR));
    buf[plen + slen] = 0;
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwStringConcat(WCHAR **dst, const WCHAR *src)
{
    WCHAR *built = NULL;
    HRESULT hr;

    if (!dst)
        return E_INVALIDARG;
    if (!src)
        return S_OK;
    if (!*dst)
        return FwStringCopy(src, dst);
    hr = FwStringBuild(&built, *dst, src, NULL);
    if (FAILED(hr))
        return hr;
    FwBaseFree(*dst);
    *dst = built;
    return S_OK;
}

HRESULT WINAPI FwStringPrefixConcat(WCHAR **dst, const WCHAR *str, SIZE_T str_len)
{
    WCHAR *built = NULL;
    HRESULT hr;

    if (!dst)
        return E_INVALIDARG;
    hr = FwStringBuildWithPrefix(*dst, str, str_len, &built);
    if (FAILED(hr))
        return hr;
    FwBaseFree(*dst);
    *dst = built;
    return S_OK;
}

HRESULT WINAPI FwStringCanonicalizeCopy(const WCHAR *src, WCHAR **dst)
{
    return FwStringCopy(src, dst);
}

HRESULT WINAPI FwStringArrayCopy(DWORD count, const WCHAR *const *src, DWORD *out_count, WCHAR ***out_arr)
{
    WCHAR **arr;
    DWORD i;
    HRESULT hr;

    if (!out_count || !out_arr)
        return E_INVALIDARG;
    *out_count = 0;
    *out_arr = NULL;
    if (!count || !src)
        return S_OK;
    arr = FwBaseAlloc(count * sizeof(WCHAR *));
    if (!arr)
        return E_OUTOFMEMORY;
    for (i = 0; i < count; i++)
    {
        hr = FwStringCopy(src[i], &arr[i]);
        if (FAILED(hr))
        {
            while (i--)
                FwBaseFree(arr[i]);
            FwBaseFree(arr);
            return hr;
        }
    }
    *out_count = count;
    *out_arr = arr;
    return S_OK;
}

int WINAPI FwWcsICmp(const WCHAR *a, const WCHAR *b)
{
    if (!a)
        return b ? -1 : 0;
    if (!b)
        return 1;
    return _wcsicmp(a, b);
}

BOOL WINAPI FwFieldNameMatchStringBegining(const WCHAR *field, const WCHAR *str, const WCHAR **rest)
{
    SIZE_T len;

    if (rest)
        *rest = NULL;
    if (!field || !str)
        return FALSE;
    len = wcslen(field);
    if (_wcsnicmp(field, str, len) != 0)
        return FALSE;
    if (rest)
        *rest = str + len;
    return TRUE;
}

HRESULT WINAPI FwBuildIndirectString(const WCHAR *src, WCHAR **dst)
{
    return FwStringCopy(src, dst);
}

HRESULT WINAPI FwLoadIndirectString(const WCHAR *src, WCHAR **dst)
{
    return FwStringCopy(src, dst);
}

HRESULT WINAPI FwLoadString(UINT res_id, WCHAR **dst)
{
    FIXME("(%u, %p) stub\n", res_id, dst);
    if (dst)
        *dst = NULL;
    return HRESULT_FROM_WIN32(ERROR_RESOURCE_NAME_NOT_FOUND);
}

HRESULT WINAPI FwResolveIndirectString(WCHAR **str)
{
    TRACE("(%p)\n", str);
    if (!str)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FwProfileTypesToString(DWORD profiles, WCHAR *buf, DWORD buf_len)
{
    WCHAR tmp[64];
    tmp[0] = 0;

    if (!buf || !buf_len)
        return E_INVALIDARG;

    if ((profiles & FW_PROFILE_TYPE_ALL) == FW_PROFILE_TYPE_ALL ||
        (profiles & (FW_PROFILE_TYPE_DOMAIN | FW_PROFILE_TYPE_PRIVATE | FW_PROFILE_TYPE_PUBLIC)) ==
            (FW_PROFILE_TYPE_DOMAIN | FW_PROFILE_TYPE_PRIVATE | FW_PROFILE_TYPE_PUBLIC))
    {
        wcscpy(tmp, L"All");
    }
    else
    {
        if (profiles & FW_PROFILE_TYPE_DOMAIN)
            wcscat(tmp, L"Domain");
        if (profiles & FW_PROFILE_TYPE_PRIVATE)
        {
            if (tmp[0]) wcscat(tmp, L",");
            wcscat(tmp, L"Private");
        }
        if (profiles & FW_PROFILE_TYPE_PUBLIC)
        {
            if (tmp[0]) wcscat(tmp, L",");
            wcscat(tmp, L"Public");
        }
    }

    if (wcslen(tmp) + 1 > buf_len)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    wcscpy(buf, tmp);
    return S_OK;
}

HRESULT WINAPI FwCreateSDDLStringFromPackageFamilyName(const WCHAR *pfn, WCHAR **sddl)
{
    FIXME("(%s, %p) stub\n", debugstr_w(pfn), sddl);
    if (sddl)
        *sddl = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCreateSDDLStringFromPolicyAppId(const WCHAR *app_id, WCHAR **sddl)
{
    FIXME("(%s, %p) stub\n", debugstr_w(app_id), sddl);
    if (sddl)
        *sddl = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwGetPolicyAppIdFromSDDLString(const WCHAR *sddl, WCHAR **app_id)
{
    FIXME("(%s, %p) stub\n", debugstr_w(sddl), app_id);
    if (app_id)
        *app_id = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwModifySDDLStringWithPolicyAppId(const WCHAR *sddl, const WCHAR *app_id, WCHAR **out_sddl)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(sddl), debugstr_w(app_id), out_sddl);
    if (out_sddl)
        *out_sddl = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwRemovePolicyAppIdFromSDDLString(const WCHAR *sddl, WCHAR **out_sddl)
{
    FIXME("(%s, %p) stub\n", debugstr_w(sddl), out_sddl);
    return FwStringCopy(sddl, out_sddl);
}

HRESULT WINAPI FwReplacePolicyAppIdInSDDLString(const WCHAR *sddl, const WCHAR *app_id, WCHAR **out_sddl)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(sddl), debugstr_w(app_id), out_sddl);
    return FwStringCopy(sddl, out_sddl);
}

HRESULT WINAPI FwParseEdpCloudResourceStringToNrptRuleList(const WCHAR *str, DWORD flags, void **rules, DWORD *count)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(str), flags, rules, count);
    if (rules) *rules = NULL;
    if (count) *count = 0;
    return S_OK;
}
