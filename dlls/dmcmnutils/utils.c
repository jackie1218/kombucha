/*
 * Device Management Common Utilities - Clean-Room Helper Implementations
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
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winnls.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dmcmnutils);

static const char base64_chars[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int base64_decode_char(WCHAR ch)
{
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    return -1;
}

static int hex_nibble(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

WCHAR * WINAPIV BigStrcat(UINT count, ...)
{
    va_list args;
    size_t total = 0;
    UINT i;
    WCHAR *result, *dst;

    TRACE("(%u, ...)\n", count);

    if (!count)
        return NULL;

    va_start(args, count);
    for (i = 0; i < count; i++)
    {
        const WCHAR *s = va_arg(args, const WCHAR *);
        if (s)
        {
            size_t len = wcslen(s);
            if (len > (size_t)0x7fffffff - total)
            {
                va_end(args);
                return NULL;
            }
            total += len;
        }
    }
    va_end(args);

    result = LocalAlloc(LPTR, (total + 1) * sizeof(WCHAR));
    if (!result)
        return NULL;

    dst = result;
    va_start(args, count);
    for (i = 0; i < count; i++)
    {
        const WCHAR *s = va_arg(args, const WCHAR *);
        if (s)
        {
            size_t len = wcslen(s);
            memcpy(dst, s, len * sizeof(WCHAR));
            dst += len;
        }
    }
    va_end(args);
    *dst = 0;

    return result;
}

HRESULT WINAPIV DmStringCchPrintfAllStrings(WCHAR **out, const WCHAR *fmt, int count, ...)
{
    va_list args, args_copy;
    size_t cap;
    int i, written;
    WCHAR *buf;

    TRACE("(%p, %s, %d, ...)\n", out, debugstr_w(fmt), count);

    if (!out || !fmt || count < 0)
        return E_INVALIDARG;

    *out = NULL;
    cap = wcslen(fmt) + 1;

    va_start(args, count);
    va_copy(args_copy, args);
    for (i = 0; i < count; i++)
    {
        const WCHAR *s = va_arg(args, const WCHAR *);
        if (s)
        {
            size_t len = wcslen(s);
            if (len > (size_t)0x7fffffff - cap)
            {
                va_end(args_copy);
                va_end(args);
                return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
            }
            cap += len;
        }
    }
    va_end(args);

    buf = LocalAlloc(LPTR, cap * sizeof(WCHAR));
    if (!buf)
    {
        va_end(args_copy);
        return E_OUTOFMEMORY;
    }

    written = vswprintf(buf, cap, fmt, args_copy);
    va_end(args_copy);

    if (written < 0)
    {
        LocalFree(buf);
        return E_FAIL;
    }

    *out = buf;
    return S_OK;
}

HRESULT WINAPI CopyString(const WCHAR *src, DWORD max_len, WCHAR **out)
{
    size_t len;
    WCHAR *copy;

    TRACE("(%s, %#lx, %p)\n", debugstr_w(src), max_len, out);

    if (!out)
        return E_INVALIDARG;

    *out = NULL;
    if (!src)
        return S_OK;

    len = wcslen(src);
    if (max_len != ~0u && len > max_len)
        len = max_len;

    if (len >= 0x7ffffffe)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    copy = LocalAlloc(LPTR, (len + 1) * sizeof(WCHAR));
    if (!copy)
        return E_OUTOFMEMORY;

    memcpy(copy, src, len * sizeof(WCHAR));
    copy[len] = 0;
    *out = copy;
    return S_OK;
}

HRESULT WINAPI EncodeBase64(const BYTE *data, int len, char **out, DWORD *out_len)
{
    size_t enc_len;
    char *buf;
    int i;
    size_t j = 0;

    TRACE("(%p, %d, %p, %p)\n", data, len, out, out_len);

    if (!data || len < 0 || !out || !out_len)
        return E_INVALIDARG;

    *out = NULL;
    *out_len = 0;

    enc_len = ((size_t)(len + 2) / 3) * 4;
    buf = LocalAlloc(LPTR, enc_len + 1);
    if (!buf)
        return E_OUTOFMEMORY;

    for (i = 0; i < len; i += 3)
    {
        DWORD v = ((DWORD)data[i]) << 16;
        if (i + 1 < len) v |= ((DWORD)data[i + 1]) << 8;
        if (i + 2 < len) v |= (DWORD)data[i + 2];

        buf[j++] = base64_chars[(v >> 18) & 0x3f];
        buf[j++] = base64_chars[(v >> 12) & 0x3f];
        buf[j++] = (i + 1 < len) ? base64_chars[(v >> 6) & 0x3f] : '=';
        buf[j++] = (i + 2 < len) ? base64_chars[v & 0x3f] : '=';
    }
    buf[j] = 0;

    *out = buf;
    *out_len = (DWORD)j;
    return S_OK;
}

HRESULT WINAPI EncodeBase64W(const BYTE *data, int len, WCHAR **out)
{
    char *narrow = NULL;
    DWORD narrow_len = 0, i;
    WCHAR *wide;
    HRESULT hr;

    TRACE("(%p, %d, %p)\n", data, len, out);

    if (!data || len < 0 || !out)
        return E_INVALIDARG;

    *out = NULL;
    hr = EncodeBase64(data, len, &narrow, &narrow_len);
    if (FAILED(hr))
        return hr;

    wide = LocalAlloc(LPTR, (narrow_len + 1) * sizeof(WCHAR));
    if (!wide)
    {
        LocalFree(narrow);
        return E_OUTOFMEMORY;
    }

    for (i = 0; i <= narrow_len; i++)
        wide[i] = (WCHAR)(unsigned char)narrow[i];

    LocalFree(narrow);
    *out = wide;
    return S_OK;
}

HRESULT WINAPI DecodeBase64W(const WCHAR *src, BYTE **out, DWORD *out_len)
{
    size_t slen, max_bytes, out_idx = 0;
    BYTE *buf;
    int vals[4];
    int nvals = 0, pad = 0;
    size_t i;

    TRACE("(%s, %p, %p)\n", debugstr_w(src), out, out_len);

    if (!src || !out || !out_len)
        return E_INVALIDARG;

    *out = NULL;
    *out_len = 0;

    slen = wcslen(src);
    max_bytes = ((slen + 3) / 4) * 3 + 1;
    buf = LocalAlloc(LPTR, max_bytes);
    if (!buf)
        return E_OUTOFMEMORY;

    for (i = 0; i < slen; i++)
    {
        WCHAR ch = src[i];
        int v;

        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
            continue;

        if (ch == '=')
        {
            vals[nvals++] = 0;
            pad++;
        }
        else
        {
            if (pad > 0)
            {
                LocalFree(buf);
                return E_INVALIDARG;
            }
            v = base64_decode_char(ch);
            if (v < 0)
            {
                LocalFree(buf);
                return E_INVALIDARG;
            }
            vals[nvals++] = v;
        }

        if (nvals == 4)
        {
            DWORD triple = ((DWORD)vals[0] << 18) | ((DWORD)vals[1] << 12) |
                           ((DWORD)vals[2] << 6) | (DWORD)vals[3];
            buf[out_idx++] = (BYTE)((triple >> 16) & 0xff);
            if (pad < 2)
                buf[out_idx++] = (BYTE)((triple >> 8) & 0xff);
            if (pad < 1)
                buf[out_idx++] = (BYTE)(triple & 0xff);
            nvals = 0;
            if (pad > 0)
                break;
        }
    }

    if (nvals != 0)
    {
        LocalFree(buf);
        return E_INVALIDARG;
    }

    *out = buf;
    *out_len = (DWORD)out_idx;
    return S_OK;
}

HRESULT WINAPI BinaryToHexString(const BYTE *bin, DWORD bin_len, WCHAR *out,
        DWORD *out_cch, BOOL reverse)
{
    static const WCHAR hex_digits[] = L"0123456789ABCDEF";
    DWORD needed, i;

    TRACE("(%p, %lu, %p, %p, %d)\n", bin, bin_len, out, out_cch, reverse);

    if (!bin || !bin_len || !out_cch)
        return E_INVALIDARG;

    if (bin_len > 0x7ffffffe / 2)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    needed = bin_len * 2 + 1;
    if (!out || *out_cch < needed)
    {
        *out_cch = needed;
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    for (i = 0; i < bin_len; i++)
    {
        BYTE b = reverse ? bin[bin_len - 1 - i] : bin[i];
        out[i * 2]     = hex_digits[(b >> 4) & 0xf];
        out[i * 2 + 1] = hex_digits[b & 0xf];
    }
    out[bin_len * 2] = 0;
    *out_cch = needed;
    return S_OK;
}

HRESULT WINAPI HexStringToBinary(const WCHAR *hex, BYTE *out, DWORD *out_len, BOOL reverse)
{
    size_t slen, byte_len, i;

    TRACE("(%s, %p, %p, %d)\n", debugstr_w(hex), out, out_len, reverse);

    if (!hex || !out_len)
        return E_INVALIDARG;

    slen = wcslen(hex);
    if (slen & 1)
        return E_UNEXPECTED;

    byte_len = slen / 2;
    if (!out || *out_len < byte_len)
    {
        *out_len = (DWORD)byte_len;
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    for (i = 0; i < byte_len; i++)
    {
        int hi = hex_nibble(hex[i * 2]);
        int lo = hex_nibble(hex[i * 2 + 1]);
        size_t idx;
        if (hi < 0 || lo < 0)
            return E_FAIL;
        idx = reverse ? (byte_len - 1 - i) : i;
        out[idx] = (BYTE)((hi << 4) | lo);
    }

    *out_len = (DWORD)byte_len;
    return S_OK;
}

int WINAPI InvStrCmpW(const WCHAR *s1, const WCHAR *s2)
{
    int res;

    TRACE("(%s, %s)\n", debugstr_w(s1), debugstr_w(s2));

    if (!s1 && !s2) return 0;
    if (!s1) return -1;
    if (!s2) return 1;

    res = CompareStringOrdinal(s1, -1, s2, -1, FALSE);
    return res ? res - CSTR_EQUAL : wcscmp(s1, s2);
}

int WINAPI InvStrCmpIW(const WCHAR *s1, const WCHAR *s2)
{
    int res;

    TRACE("(%s, %s)\n", debugstr_w(s1), debugstr_w(s2));

    if (!s1 && !s2) return 0;
    if (!s1) return -1;
    if (!s2) return 1;

    res = CompareStringOrdinal(s1, -1, s2, -1, TRUE);
    return res ? res - CSTR_EQUAL : _wcsicmp(s1, s2);
}

int WINAPI InvStrCmpNW(const WCHAR *s1, const WCHAR *s2, DWORD count)
{
    int res, n1, n2;

    TRACE("(%s, %s, %lu)\n", debugstr_w(s1), debugstr_w(s2), count);

    if (!count || (!s1 && !s2)) return 0;
    if (!s1) return -1;
    if (!s2) return 1;

    if (count > 0x7fffffff) count = 0x7fffffff;
    n1 = (int)wcsnlen(s1, count);
    n2 = (int)wcsnlen(s2, count);
    res = CompareStringOrdinal(s1, n1, s2, n2, FALSE);
    return res ? res - CSTR_EQUAL : wcsncmp(s1, s2, count);
}

int WINAPI InvStrCmpNIW(const WCHAR *s1, const WCHAR *s2, DWORD count)
{
    int res, n1, n2;

    TRACE("(%s, %s, %lu)\n", debugstr_w(s1), debugstr_w(s2), count);

    if (!count || (!s1 && !s2)) return 0;
    if (!s1) return -1;
    if (!s2) return 1;

    if (count > 0x7fffffff) count = 0x7fffffff;
    n1 = (int)wcsnlen(s1, count);
    n2 = (int)wcsnlen(s2, count);
    res = CompareStringOrdinal(s1, n1, s2, n2, TRUE);
    return res ? res - CSTR_EQUAL : _wcsnicmp(s1, s2, count);
}

HRESULT WINAPI SafeStringToDword(const WCHAR *str, DWORD radix, BOOL allow_trailing_ws, DWORD *out)
{
    const WCHAR *p;
    ULONGLONG val = 0;
    BOOL has_digit = FALSE;

    TRACE("(%s, %lu, %d, %p)\n", debugstr_w(str), radix, allow_trailing_ws, out);

    if (!str || !out)
        return E_POINTER;

    if (radix != 10 && radix != 16)
        return E_INVALIDARG;

    p = str;
    if (*p == '+')
        p++;

    while (*p)
    {
        int d = -1;
        if (*p >= '0' && *p <= '9')
            d = *p - '0';
        else if (radix == 16 && *p >= 'a' && *p <= 'f')
            d = *p - 'a' + 10;
        else if (radix == 16 && *p >= 'A' && *p <= 'F')
            d = *p - 'A' + 10;
        else
            break;

        has_digit = TRUE;
        val = val * radix + (ULONGLONG)d;
        if (val > 0xffffffffULL)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        p++;
    }

    if (!has_digit)
        return E_INVALIDARG;

    if (allow_trailing_ws)
    {
        while (*p && iswspace(*p))
            p++;
    }
    if (*p != 0)
        return E_INVALIDARG;

    *out = (DWORD)val;
    return S_OK;
}

int WINAPI SafeMultiByteToWideChar(UINT cp, DWORD flags, const char *src, int src_len,
        WCHAR *dst, int dst_cch)
{
    int ret;

    TRACE("(%u, %#lx, %p, %d, %p, %d)\n", cp, flags, src, src_len, dst, dst_cch);

    ret = MultiByteToWideChar(cp, flags, src, src_len, dst, dst_cch);
    if (ret > 0 && dst && dst_cch > 0 && ret <= dst_cch && src_len != -1)
    {
        if (ret < dst_cch)
            dst[ret] = 0;
        else
            dst[dst_cch - 1] = 0;
    }
    return ret;
}

int WINAPI SafeWideCharToMultiByte(UINT cp, DWORD flags, const WCHAR *src, int src_len,
        char *dst, int dst_cb, const char *def_char, BOOL *used_def)
{
    int ret;

    TRACE("(%u, %#lx, %p, %d, %p, %d, %p, %p)\n",
            cp, flags, src, src_len, dst, dst_cb, def_char, used_def);

    ret = WideCharToMultiByte(cp, flags, src, src_len, dst, dst_cb, def_char, used_def);
    if (ret > 0 && dst && dst_cb > 0 && ret <= dst_cb && src_len != -1)
    {
        if (ret < dst_cb)
            dst[ret] = 0;
        else
            dst[dst_cb - 1] = 0;
    }
    return ret;
}

HRESULT WINAPI MBToUnicode(const char *src, UINT cp, WCHAR **out, DWORD *out_cch)
{
    int needed;
    WCHAR *buf;

    TRACE("(%s, %u, %p, %p)\n", debugstr_a(src), cp, out, out_cch);

    if (!src || !out)
        return E_INVALIDARG;

    *out = NULL;
    if (out_cch)
        *out_cch = 0;

    needed = MultiByteToWideChar(cp, 0, src, -1, NULL, 0);
    if (needed <= 0)
        return HRESULT_FROM_WIN32(GetLastError());

    buf = LocalAlloc(LPTR, (size_t)needed * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;

    if (!MultiByteToWideChar(cp, 0, src, -1, buf, needed))
    {
        HRESULT hr = HRESULT_FROM_WIN32(GetLastError());
        LocalFree(buf);
        return hr;
    }

    *out = buf;
    if (out_cch)
        *out_cch = (DWORD)(needed - 1);
    return S_OK;
}

HRESULT WINAPI UnicodeToMB(const WCHAR *src, UINT cp, char **out, DWORD *out_cb)
{
    int needed;
    char *buf;

    TRACE("(%s, %u, %p, %p)\n", debugstr_w(src), cp, out, out_cb);

    if (!src || !out)
        return E_INVALIDARG;

    *out = NULL;
    if (out_cb)
        *out_cb = 0;

    needed = WideCharToMultiByte(cp, 0, src, -1, NULL, 0, NULL, NULL);
    if (needed <= 0)
        return HRESULT_FROM_WIN32(GetLastError());

    buf = LocalAlloc(LPTR, (size_t)needed);
    if (!buf)
        return E_OUTOFMEMORY;

    if (!WideCharToMultiByte(cp, 0, src, -1, buf, needed, NULL, NULL))
    {
        HRESULT hr = HRESULT_FROM_WIN32(GetLastError());
        LocalFree(buf);
        return hr;
    }

    *out = buf;
    if (out_cb)
        *out_cb = (DWORD)(needed - 1);
    return S_OK;
}

HRESULT WINAPI EscapeStringW(const WCHAR *src, WCHAR *dst, int dst_cch, DWORD *out_len, DWORD flags)
{
    static const WCHAR hex[] = L"0123456789ABCDEF";
    const WCHAR *p;
    DWORD needed = 0;
    WCHAR *w = dst;

    TRACE("(%s, %p, %d, %p, %#lx)\n", debugstr_w(src), dst, dst_cch, out_len, flags);

    if (!src)
        return E_INVALIDARG;

    for (p = src; *p; p++)
    {
        WCHAR ch = *p;
        BOOL safe = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~';
        needed += safe ? 1 : 3;
    }

    if (out_len)
        *out_len = needed + 1;

    if (!dst || dst_cch < (int)(needed + 1))
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    for (p = src; *p; p++)
    {
        WCHAR ch = *p;
        BOOL safe = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~';
        if (safe)
        {
            *w++ = ch;
        }
        else
        {
            *w++ = '%';
            *w++ = hex[(ch >> 4) & 0xf];
            *w++ = hex[ch & 0xf];
        }
    }
    *w = 0;
    return S_OK;
}

BOOL WINAPI IsDesktopSku(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI IsWvdSku(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsServerVersionOrAbove(const WCHAR *key, double version)
{
    TRACE("(%s, %f)\n", debugstr_w(key), version);
    return FALSE;
}

BOOL WINAPI IsWvdFeatureAllowed(const WCHAR *feature)
{
    TRACE("(%s)\n", debugstr_w(feature));
    return FALSE;
}

static const WCHAR * const enrollment_type_names[] = {
    L"MDMFullWithAAD",
    L"MDMFull",
    L"DeviceEnrollment",
    L"MDMDeviceWithAAD",
    L"MMPC",
    L"MDMUserWithAAD",
};

const WCHAR * WINAPI DmGetEnrollmentTypeName(DWORD type)
{
    TRACE("(%lu)\n", type);
    if (type < ARRAY_SIZE(enrollment_type_names))
        return enrollment_type_names[type];
    return L"Unknown";
}

DWORD WINAPI DmGetEnrollmentTypeValue(const WCHAR *name)
{
    DWORD i;

    TRACE("(%s)\n", debugstr_w(name));

    if (!name)
        return ~0u;

    for (i = 0; i < ARRAY_SIZE(enrollment_type_names); i++)
    {
        if (InvStrCmpIW(name, enrollment_type_names[i]) == 0)
            return i;
    }
    return ~0u;
}

HRESULT WINAPI DmGetFileSize(const WCHAR *path, ULONGLONG *size)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;

    TRACE("(%s, %p)\n", debugstr_w(path), size);

    if (!size)
        return E_INVALIDARG;

    *size = 0;
    if (!path)
        return E_INVALIDARG;

    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fad))
        return HRESULT_FROM_WIN32(GetLastError());

    *size = ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
    return S_OK;
}

HRESULT WINAPI OmaDmRegistryGetDWORD(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        DWORD *out)
{
    HKEY hkey = root;
    DWORD type = 0, cb = sizeof(DWORD);
    LSTATUS st;

    TRACE("(%p, %s, %s, %p)\n", root, debugstr_w(subkey), debugstr_w(value_name), out);

    if (!root || !out)
        return E_INVALIDARG;

    if (subkey && subkey[0])
    {
        st = RegOpenKeyExW(root, subkey, 0, KEY_READ, &hkey);
        if (st != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(st);
    }

    st = RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)out, &cb);
    if (hkey != root)
        RegCloseKey(hkey);

    if (st != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(st);
    if (type != REG_DWORD)
        return HRESULT_FROM_WIN32(ERROR_DATATYPE_MISMATCH);

    return S_OK;
}

HRESULT WINAPI OmaDmRegistrySetDWORD(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        DWORD value)
{
    HKEY hkey = root;
    LSTATUS st;

    TRACE("(%p, %s, %s, %#lx)\n", root, debugstr_w(subkey), debugstr_w(value_name), value);

    if (!root)
        return E_INVALIDARG;

    if (subkey && subkey[0])
    {
        st = RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
        if (st != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(st);
    }

    st = RegSetValueExW(hkey, value_name, 0, REG_DWORD, (const BYTE *)&value, sizeof(value));
    if (hkey != root)
        RegCloseKey(hkey);

    return HRESULT_FROM_WIN32(st);
}

HRESULT WINAPI OmaDmRegistryGetString(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        WCHAR *buf, DWORD cch)
{
    HKEY hkey = root;
    DWORD type = 0, cb;
    LSTATUS st;

    TRACE("(%p, %s, %s, %p, %lu)\n", root, debugstr_w(subkey), debugstr_w(value_name), buf, cch);

    if (!root || !buf || !cch)
        return E_INVALIDARG;

    if (subkey && subkey[0])
    {
        st = RegOpenKeyExW(root, subkey, 0, KEY_READ, &hkey);
        if (st != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(st);
    }

    cb = cch * sizeof(WCHAR);
    st = RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)buf, &cb);
    if (hkey != root)
        RegCloseKey(hkey);

    if (st != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(st);
    if (type != REG_SZ && type != REG_EXPAND_SZ)
        return HRESULT_FROM_WIN32(ERROR_DATATYPE_MISMATCH);

    buf[cch - 1] = 0;
    return S_OK;
}

HRESULT WINAPI OmaDmRegistrySetString(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        const WCHAR *value)
{
    HKEY hkey = root;
    DWORD cb;
    LSTATUS st;

    TRACE("(%p, %s, %s, %s)\n", root, debugstr_w(subkey), debugstr_w(value_name), debugstr_w(value));

    if (!root || !value)
        return E_INVALIDARG;

    if (subkey && subkey[0])
    {
        st = RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
        if (st != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(st);
    }

    cb = (DWORD)((wcslen(value) + 1) * sizeof(WCHAR));
    st = RegSetValueExW(hkey, value_name, 0, REG_SZ, (const BYTE *)value, cb);
    if (hkey != root)
        RegCloseKey(hkey);

    return HRESULT_FROM_WIN32(st);
}

HRESULT WINAPI OmaDmRegistryGetBinary(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        BYTE *buf, DWORD *size)
{
    HKEY hkey = root;
    DWORD type = 0;
    LSTATUS st;

    TRACE("(%p, %s, %s, %p, %p)\n", root, debugstr_w(subkey), debugstr_w(value_name), buf, size);

    if (!root || !size)
        return E_INVALIDARG;

    if (subkey && subkey[0])
    {
        st = RegOpenKeyExW(root, subkey, 0, KEY_READ, &hkey);
        if (st != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(st);
    }

    st = RegQueryValueExW(hkey, value_name, NULL, &type, buf, size);
    if (hkey != root)
        RegCloseKey(hkey);

    if (st != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(st);
    if (type != REG_BINARY)
        return HRESULT_FROM_WIN32(ERROR_DATATYPE_MISMATCH);

    return S_OK;
}

HRESULT WINAPI OmaDmRegistrySetBinary(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        const BYTE *data, DWORD size)
{
    HKEY hkey = root;
    LSTATUS st;

    TRACE("(%p, %s, %s, %p, %lu)\n", root, debugstr_w(subkey), debugstr_w(value_name), data, size);

    if (!root || (!data && size))
        return E_INVALIDARG;

    if (subkey && subkey[0])
    {
        st = RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
        if (st != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(st);
    }

    st = RegSetValueExW(hkey, value_name, 0, REG_BINARY, data, size);
    if (hkey != root)
        RegCloseKey(hkey);

    return HRESULT_FROM_WIN32(st);
}

HRESULT WINAPI OmaDmRegistryDeleteValue(HKEY root, const WCHAR *subkey, const WCHAR *value_name)
{
    HKEY hkey = root;
    LSTATUS st;

    TRACE("(%p, %s, %s)\n", root, debugstr_w(subkey), debugstr_w(value_name));

    if (!root || !value_name)
        return E_INVALIDARG;

    if (subkey && subkey[0])
    {
        st = RegOpenKeyExW(root, subkey, 0, KEY_SET_VALUE, &hkey);
        if (st != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(st);
    }

    st = RegDeleteValueW(hkey, value_name);
    if (hkey != root)
        RegCloseKey(hkey);

    return HRESULT_FROM_WIN32(st);
}
