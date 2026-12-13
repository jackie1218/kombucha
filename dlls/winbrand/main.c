/*
 * Copyright 2025 Esme Povirk for CodeWeavers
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
#include "windef.h"
#include "winternl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winbrand);

LPWSTR WINAPI BrandingFormatString(LPWSTR format)
{
    const WCHAR* env = L"WINDOWS_SHORT=Windows 10\0WINDOWS_LONG=Windows 10 Pro\0";
    NTSTATUS stat;
    SIZE_T len;
    LPWSTR result;

    FIXME("%s: semi-stub\n", debugstr_w(format));

    stat = RtlExpandEnvironmentStrings(env, format, wcslen(format), NULL, 0, &len);
    if (stat != STATUS_SUCCESS && stat != STATUS_BUFFER_TOO_SMALL)
        return NULL;

    result = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (!result)
        return NULL;

    stat = RtlExpandEnvironmentStrings(env, format, wcslen(format), result, len, NULL);
    if (stat != STATUS_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, result);
        return NULL;
    }

    return result;
}

LPWSTR WINAPI BrandingFormatStringForEdition(LPCWSTR format, LPCWSTR edition, void *reserved)
{
    FIXME("%s, %s, %p: semi-stub\n", debugstr_w(format), debugstr_w(edition), reserved);
    if (!format)
        return NULL;
    return BrandingFormatString((LPWSTR)format);
}

HBITMAP WINAPI BrandingLoadBitmap(LPCWSTR module, UINT id)
{
    FIXME("%s, %u: stub\n", debugstr_w(module), id);
    SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return NULL;
}

HCURSOR WINAPI BrandingLoadCursor(LPCWSTR module, UINT id)
{
    FIXME("%s, %u: stub\n", debugstr_w(module), id);
    SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return NULL;
}

HICON WINAPI BrandingLoadIcon(LPCWSTR module, UINT id)
{
    FIXME("%s, %u: stub\n", debugstr_w(module), id);
    SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return NULL;
}

HANDLE WINAPI BrandingLoadImage(LPCWSTR module, UINT id, UINT type, int cx, int cy, UINT flags)
{
    FIXME("%s, %u, %u, %d, %d, %#x: stub\n", debugstr_w(module), id, type, cx, cy, flags);
    SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return NULL;
}

BOOL WINAPI BrandingLoadString(LPCWSTR module, UINT id, LPWSTR buffer, int buffer_len)
{
    FIXME("%s, %u, %p, %d: stub\n", debugstr_w(module), id, buffer, buffer_len);
    if (buffer && buffer_len > 0)
        buffer[0] = 0;
    SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI BrandingLoadStringForEdition(LPCWSTR module, UINT id, LPCWSTR edition, LPWSTR buffer, int buffer_len)
{
    FIXME("%s, %u, %s, %p, %d: stub\n", debugstr_w(module), id, debugstr_w(edition), buffer, buffer_len);
    if (buffer && buffer_len > 0)
        buffer[0] = 0;
    SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI BrandingLoadNeutralStringForEdition(LPCWSTR module, UINT id, LPCWSTR edition, LPWSTR buffer, int buffer_len)
{
    return BrandingLoadStringForEdition(module, id, edition, buffer, buffer_len);
}

void WINAPI EulaFreeBuffer(void *buffer)
{
    TRACE("%p\n", buffer);
    HeapFree(GetProcessHeap(), 0, buffer);
}

HRESULT WINAPI GetEULAFile(LPCWSTR lang, LPCWSTR edition, LPCWSTR channel, LPWSTR *out_path, DWORD *flags)
{
    FIXME("%s, %s, %s, %p, %p: stub\n", debugstr_w(lang), debugstr_w(edition), debugstr_w(channel), out_path, flags);
    if (out_path) *out_path = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetEULAFileEx(LPCWSTR lang, LPCWSTR edition, LPCWSTR channel, DWORD options, LPWSTR *out_path, DWORD *flags)
{
    FIXME("%s, %s, %s, %#lx, %p, %p: stub\n", debugstr_w(lang), debugstr_w(edition), debugstr_w(channel), options, out_path, flags);
    if (out_path) *out_path = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetEULAInCurrentUILanguage(LPWSTR *out_path)
{
    FIXME("%p: stub\n", out_path);
    if (out_path) *out_path = NULL;
    return E_NOTIMPL;
}

HMODULE WINAPI GetHinstanceByNameSpace(LPCWSTR ns)
{
    FIXME("%s: stub\n", debugstr_w(ns));
    SetLastError(ERROR_MOD_NOT_FOUND);
    return NULL;
}

HRESULT WINAPI GetInstalledEULAPath(LPWSTR *out_path)
{
    FIXME("%p: stub\n", out_path);
    if (out_path) *out_path = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI InstallEULA(LPCWSTR src, LPCWSTR dst, LPCWSTR edition, DWORD flags)
{
    FIXME("%s, %s, %s, %#lx: stub\n", debugstr_w(src), debugstr_w(dst), debugstr_w(edition), flags);
    return E_NOTIMPL;
}
