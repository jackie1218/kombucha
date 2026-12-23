/*
 * Client Licensing Platform Client Library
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
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "winternl.h"
#include "slerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(clipc);

#define CLIP_HANDLE_MAGIC 0x434c4950u

static const WCHAR clip_store_key[] = L"Software\\Wine\\ClipSVC";
static const WCHAR clip_licenses_key[] = L"Software\\Wine\\ClipSVC\\Licenses";
static const WCHAR clip_subscriptions_key[] = L"Software\\Wine\\ClipSVC\\Subscriptions";

struct clip_handle
{
    DWORD magic;
};

static BOOL clip_validate_handle(HANDLE handle)
{
    struct clip_handle *ctx = handle;
    return ctx && ctx->magic == CLIP_HANDLE_MAGIC;
}

static HRESULT clip_get_or_create_device_id(BYTE out_id[16])
{
    HKEY key = NULL;
    DWORD type = 0, size = 16;
    LONG res;

    res = RegCreateKeyExW(HKEY_LOCAL_MACHINE, clip_store_key, 0, NULL, 0,
            KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &key, NULL);
    if (res != ERROR_SUCCESS)
    {
        /* Fallback to HKCU if HKLM is not writable */
        res = RegCreateKeyExW(HKEY_CURRENT_USER, clip_store_key, 0, NULL, 0,
                KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &key, NULL);
        if (res != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(res);
    }

    if (RegQueryValueExW(key, L"DeviceUniqueId", NULL, &type, out_id, &size) == ERROR_SUCCESS
            && type == REG_BINARY && size == 16)
    {
        RegCloseKey(key);
        return S_OK;
    }

    {
        ULONGLONG seed = GetTickCount64() ^ ((ULONGLONG)GetCurrentProcessId() << 32);
        DWORD i;

        for (i = 0; i < 16; i++)
        {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            out_id[i] = (BYTE)(seed >> 56);
        }
        out_id[6] = (out_id[6] & 0x0f) | 0x40;
        out_id[8] = (out_id[8] & 0x3f) | 0x80;
    }

    RegSetValueExW(key, L"DeviceUniqueId", 0, REG_BINARY, out_id, 16);
    RegCloseKey(key);
    return S_OK;
}

static HKEY clip_open_licenses_key(REGSAM access, BOOL create)
{
    HKEY key = NULL;
    LONG res;

    if (create)
    {
        res = RegCreateKeyExW(HKEY_LOCAL_MACHINE, clip_licenses_key, 0, NULL, 0,
                access, NULL, &key, NULL);
        if (res != ERROR_SUCCESS)
            res = RegCreateKeyExW(HKEY_CURRENT_USER, clip_licenses_key, 0, NULL, 0,
                    access, NULL, &key, NULL);
    }
    else
    {
        res = RegOpenKeyExW(HKEY_LOCAL_MACHINE, clip_licenses_key, 0, access, &key);
        if (res != ERROR_SUCCESS)
            res = RegOpenKeyExW(HKEY_CURRENT_USER, clip_licenses_key, 0, access, &key);
    }

    return res == ERROR_SUCCESS ? key : NULL;
}

static void clip_sanitize_key_name(const char *src, DWORD len, WCHAR *dst, DWORD dst_chars)
{
    DWORD i, out = 0;

    for (i = 0; i < len && out + 1 < dst_chars; i++)
    {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')
            dst[out++] = (WCHAR)c;
    }
    dst[out] = 0;
}

static void clip_derive_license_key(const BYTE *license, DWORD size, WCHAR out_name[65])
{
    static const char * const tags[] = { "<ContentId>", "<LicenseId>", "<KeyId>" };
    ULONGLONG hash = 14695981039346656037ULL;
    DWORD i, t;

    /* If the license payload is XML containing a ContentId/LicenseId tag, index by it */
    for (t = 0; t < ARRAY_SIZE(tags); t++)
    {
        size_t tag_len = strlen(tags[t]);
        if (size > tag_len + 2)
        {
            for (i = 0; i + tag_len < size; i++)
            {
                if (!memcmp(license + i, tags[t], tag_len))
                {
                    DWORD start = i + (DWORD)tag_len;
                    DWORD end = start;
                    while (end < size && license[end] != '<' && (end - start) < 64)
                        end++;
                    if (end > start)
                    {
                        clip_sanitize_key_name((const char *)(license + start), end - start, out_name, 65);
                        if (out_name[0])
                            return;
                    }
                }
            }
        }
    }

    /* Fallback: FNV-1a 64-bit hex digest of payload */
    for (i = 0; i < size; i++)
    {
        hash ^= license[i];
        hash *= 1099511628211ULL;
    }
    swprintf(out_name, 65, L"lic_%016llx", (unsigned long long)hash);
}

HRESULT WINAPI GetExchangeDeviceUniqueID(BYTE *buffer, DWORD *size)
{
    BYTE device_id[16];
    HRESULT hr;

    TRACE("(%p, %p)\n", buffer, size);
    if (!size) return E_INVALIDARG;

    if (FAILED(hr = clip_get_or_create_device_id(device_id)))
        return hr;

    if (!buffer || *size < sizeof(device_id))
    {
        *size = sizeof(device_id);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    memcpy(buffer, device_id, sizeof(device_id));
    *size = sizeof(device_id);
    return S_OK;
}

HRESULT WINAPI GetOfflineDeviceUniqueID(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, BYTE *buffer, DWORD *size)
{
    BYTE device_id[16];
    HRESULT hr;

    TRACE("(%p, %p, %p, %p, %p, %p, %p)\n", arg1, arg2, arg3, arg4, arg5, buffer, size);
    if (!size) return E_INVALIDARG;

    if (FAILED(hr = clip_get_or_create_device_id(device_id)))
        return hr;

    if (!buffer || *size < sizeof(device_id))
    {
        *size = sizeof(device_id);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    memcpy(buffer, device_id, sizeof(device_id));
    *size = sizeof(device_id);
    return S_OK;
}

HRESULT WINAPI ClipCallServer(HANDLE handle, DWORD op, void *in_buf, void *out_buf)
{
    FIXME("(%p, %lu, %p, %p) stub\n", handle, op, in_buf, out_buf);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipCleanUpState(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI ClipClose(HANDLE handle)
{
    struct clip_handle *ctx = handle;

    TRACE("(%p)\n", handle);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx);
    return S_OK;
}

HRESULT WINAPI ClipGatherDiagnostics(HANDLE handle, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", handle, arg2, arg3);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI ClipGenerateClientChallengeData(HANDLE handle, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGenerateDeviceLicenseRequest(HANDLE handle, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", handle, arg2, arg3);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetAssociatedResults(HANDLE handle, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4, arg5);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI ClipGetDeviceHardwareData(void *out_data)
{
    BYTE device_id[16];
    HRESULT hr;

    TRACE("(%p)\n", out_data);
    if (!out_data) return E_INVALIDARG;

    if (FAILED(hr = clip_get_or_create_device_id(device_id)))
        return hr;

    /* Ensure device identifier is persisted; avoid assuming caller struct size */
    FIXME("(%p) device id initialized, hardware blob format stub\n", out_data);
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetFileIdFromAssociateId(HANDLE handle, LPCWSTR assoc_id, void *out_file_id)
{
    HKEY key;
    DWORD type = 0, size = 0;
    LONG res;

    TRACE("(%p, %s, %p)\n", handle, debugstr_w(assoc_id), out_file_id);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    if (!assoc_id || !out_file_id) return E_INVALIDARG;

    key = clip_open_licenses_key(KEY_QUERY_VALUE, FALSE);
    if (!key) return SL_E_VALUE_NOT_FOUND;

    res = RegQueryValueExW(key, assoc_id, NULL, &type, NULL, &size);
    RegCloseKey(key);

    if (res != ERROR_SUCCESS)
        return SL_E_VALUE_NOT_FOUND;

    return S_OK;
}

HRESULT WINAPI ClipGetIsAppLicensed(LPCWSTR pfn, void *arg2, void *arg3, void *arg4,
        void *arg5, BOOL *is_licensed, void *arg7)
{
    HKEY key;
    DWORD type = 0, size = 0;
    BOOL found = FALSE;

    TRACE("(%s, %p, %p, %p, %p, %p, %p)\n", debugstr_w(pfn), arg2, arg3, arg4, arg5, is_licensed, arg7);
    if (!pfn) return E_INVALIDARG;

    key = clip_open_licenses_key(KEY_QUERY_VALUE, FALSE);
    if (key)
    {
        if (RegQueryValueExW(key, pfn, NULL, &type, NULL, &size) == ERROR_SUCCESS && size > 0)
            found = TRUE;
        RegCloseKey(key);
    }

    if (is_licensed) *is_licensed = found;
    return S_OK;
}

HRESULT WINAPI ClipGetLicenseAndPolicyForPfn(LPCWSTR pfn, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%s, %p, %p, %p, %p, %p, %p) stub\n", debugstr_w(pfn), arg2, arg3, arg4, arg5, arg6, arg7);
    if (!pfn) return E_INVALIDARG;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI ClipGetLicenseData(HANDLE handle, LPCWSTR content_id, BYTE *out_buf, DWORD *out_size)
{
    HKEY key;
    DWORD type = 0, size = 0;
    LONG res;

    TRACE("(%p, %s, %p, %p)\n", handle, debugstr_w(content_id), out_buf, out_size);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    if (!content_id || !out_size) return E_INVALIDARG;

    key = clip_open_licenses_key(KEY_QUERY_VALUE, FALSE);
    if (!key)
    {
        *out_size = 0;
        return SL_E_VALUE_NOT_FOUND;
    }

    size = out_buf ? *out_size : 0;
    res = RegQueryValueExW(key, content_id, NULL, &type, out_buf, &size);
    RegCloseKey(key);

    if (res == ERROR_FILE_NOT_FOUND)
    {
        *out_size = 0;
        return SL_E_VALUE_NOT_FOUND;
    }
    if (res == ERROR_MORE_DATA || (!out_buf && res == ERROR_SUCCESS))
    {
        *out_size = size;
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    if (res != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(res);

    *out_size = size;
    return S_OK;
}

HRESULT WINAPI ClipGetQueryResults(HANDLE handle, LPCWSTR content_id, DWORD *satisfied, void *arg4)
{
    HKEY key;
    DWORD type = 0, size = 0;
    BOOL found = FALSE;

    TRACE("(%p, %s, %p, %p)\n", handle, debugstr_w(content_id), satisfied, arg4);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    if (!content_id) return E_INVALIDARG;

    key = clip_open_licenses_key(KEY_QUERY_VALUE, FALSE);
    if (key)
    {
        if (RegQueryValueExW(key, content_id, NULL, &type, NULL, &size) == ERROR_SUCCESS && size > 0)
            found = TRUE;
        RegCloseKey(key);
    }

    if (satisfied) *satisfied = found ? 1 : 0;
    return found ? S_OK : SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI ClipGetSubscriptionStatus(DWORD *status)
{
    TRACE("(%p)\n", status);
    if (!status) return E_INVALIDARG;
    *status = 0;
    return S_OK;
}

HRESULT WINAPI ClipInstallLicense(HANDLE handle, const BYTE *license, DWORD size, void *arg4, void *arg5)
{
    WCHAR key_name[65];
    HKEY key;
    LONG res;

    TRACE("(%p, %p, %lu, %p, %p)\n", handle, license, size, arg4, arg5);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    if (!license || !size) return E_INVALIDARG;

    clip_derive_license_key(license, size, key_name);
    key = clip_open_licenses_key(KEY_SET_VALUE, TRUE);
    if (!key) return E_ACCESSDENIED;

    res = RegSetValueExW(key, key_name, 0, REG_BINARY, license, size);
    RegCloseKey(key);
    if (res != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(res);

    TRACE("Installed license blob under key %s (%lu bytes)\n", debugstr_w(key_name), size);
    return S_OK;
}

HRESULT WINAPI ClipOpen(HANDLE *handle)
{
    struct clip_handle *ctx;

    TRACE("(%p)\n", handle);
    if (!handle) return E_INVALIDARG;
    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx) return E_OUTOFMEMORY;
    ctx->magic = CLIP_HANDLE_MAGIC;
    *handle = ctx;
    return S_OK;
}

HRESULT WINAPI ClipQueryAssociateId(HANDLE handle, LPCWSTR content_id, void *arg3, void *arg4)
{
    HKEY key;
    DWORD type = 0, size = 0;
    LONG res;

    TRACE("(%p, %s, %p, %p)\n", handle, debugstr_w(content_id), arg3, arg4);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    if (!content_id) return E_INVALIDARG;

    key = clip_open_licenses_key(KEY_QUERY_VALUE, FALSE);
    if (!key) return SL_E_VALUE_NOT_FOUND;

    res = RegQueryValueExW(key, content_id, NULL, &type, NULL, &size);
    RegCloseKey(key);
    return res == ERROR_SUCCESS ? S_OK : SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI ClipRecordSubscriptionState(HANDLE handle, LPCWSTR sub_id, void *state, void *arg4)
{
    HKEY key = NULL;

    TRACE("(%p, %s, %p, %p)\n", handle, debugstr_w(sub_id), state, arg4);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    if (!sub_id) return E_INVALIDARG;

    if (RegCreateKeyExW(HKEY_CURRENT_USER, clip_subscriptions_key, 0, NULL, 0,
            KEY_SET_VALUE, NULL, &key, NULL) == ERROR_SUCCESS)
    {
        DWORD val = state ? 1 : 0;
        RegSetValueExW(key, sub_id, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
        RegCloseKey(key);
    }
    return S_OK;
}

HRESULT WINAPI ClipRefreshLicense(HANDLE handle, void *arg2)
{
    TRACE("(%p, %p)\n", handle, arg2);
    if (!clip_validate_handle(handle)) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI ClipUninstallLicense(HANDLE handle, LPCWSTR license_id)
{
    HKEY key;
    LONG res;

    TRACE("(%p, %s)\n", handle, debugstr_w(license_id));
    if (!clip_validate_handle(handle)) return E_HANDLE;
    if (!license_id) return E_INVALIDARG;

    key = clip_open_licenses_key(KEY_SET_VALUE, FALSE);
    if (!key) return SL_E_VALUE_NOT_FOUND;

    res = RegDeleteValueW(key, license_id);
    RegCloseKey(key);
    if (res == ERROR_FILE_NOT_FOUND)
        return SL_E_VALUE_NOT_FOUND;
    return res == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI SLQueryLicenseValueFromApp(LPCWSTR name, DWORD *data_type, void *data,
        DWORD data_size, DWORD *out_size)
{
    UNICODE_STRING nameW;
    ULONG type = 0, len = 0;
    NTSTATUS status;

    TRACE("(%s, %p, %p, %lu, %p)\n", debugstr_w(name), data_type, data, data_size, out_size);
    if (!name || !name[0]) return E_INVALIDARG;

    RtlInitUnicodeString(&nameW, name);
    status = NtQueryLicenseValue(&nameW, &type, data, data_size, &len);

    if (out_size) *out_size = len;
    if (data_type && (status == STATUS_SUCCESS || status == STATUS_BUFFER_TOO_SMALL))
        *data_type = type;

    if (status == STATUS_SUCCESS)
        return S_OK;
    if (status == STATUS_OBJECT_NAME_NOT_FOUND)
        return SL_E_VALUE_NOT_FOUND;
    if (status == STATUS_BUFFER_TOO_SMALL)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    return HRESULT_FROM_NT(status);
}

HRESULT WINAPI SLQueryLicenseValueFromApp2(void *query)
{
    FIXME("(%p) stub\n", query);
    if (!query) return E_INVALIDARG;
    return SL_E_VALUE_NOT_FOUND;
}
