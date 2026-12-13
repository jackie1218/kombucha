/*
 * OMA Device Management Client API - Clean-Room Helper Functions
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
#include <wchar.h>
#include <wctype.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(omadmapi);

static const WCHAR base64_table[] =
    L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int b64_val(WCHAR ch)
{
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    return -1;
}

static int hex_val(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

HRESULT WINAPI Trim(const WCHAR *src, WCHAR **out)
{
    const WCHAR *start, *end;
    size_t len;
    WCHAR *buf;

    TRACE("(%s, %p)\n", debugstr_w(src), out);

    if (!src || !out)
        return E_INVALIDARG;

    *out = NULL;
    start = src;
    while (*start && iswspace(*start))
        start++;

    end = start + wcslen(start);
    while (end > start && iswspace(*(end - 1)))
        end--;

    len = (size_t)(end - start);
    buf = LocalAlloc(LPTR, (len + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;

    if (len)
        memcpy(buf, start, len * sizeof(WCHAR));
    buf[len] = 0;
    *out = buf;
    return S_OK;
}

HRESULT WINAPI TruncateTextToLength(const WCHAR *src, DWORD max_len, WCHAR *dst, DWORD dst_cch)
{
    size_t slen, copy_len;

    TRACE("(%s, %lu, %p, %lu)\n", debugstr_w(src), max_len, dst, dst_cch);

    if (!src || !dst || !dst_cch)
        return E_INVALIDARG;

    slen = wcslen(src);
    if (slen <= max_len)
    {
        if (slen + 1 > dst_cch)
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        memcpy(dst, src, (slen + 1) * sizeof(WCHAR));
        return S_OK;
    }

    if (max_len + 1 > dst_cch)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    if (max_len >= 3)
    {
        copy_len = max_len - 3;
        memcpy(dst, src, copy_len * sizeof(WCHAR));
        dst[copy_len]     = '.';
        dst[copy_len + 1] = '.';
        dst[copy_len + 2] = '.';
        dst[copy_len + 3] = 0;
    }
    else
    {
        memcpy(dst, src, max_len * sizeof(WCHAR));
        dst[max_len] = 0;
    }
    return S_OK;
}

HRESULT WINAPI ValidateStringAsFloat(const WCHAR *str, BOOL *valid)
{
    const WCHAR *p;
    BOOL has_digits = FALSE;

    TRACE("(%s, %p)\n", debugstr_w(str), valid);

    if (!str || !valid)
        return E_INVALIDARG;

    *valid = FALSE;
    p = str;
    while (*p && iswspace(*p))
        p++;

    if (*p == '+' || *p == '-')
        p++;

    while (*p >= '0' && *p <= '9')
    {
        has_digits = TRUE;
        p++;
    }

    if (*p == '.')
    {
        p++;
        while (*p >= '0' && *p <= '9')
        {
            has_digits = TRUE;
            p++;
        }
    }

    if (!has_digits)
        return S_OK;

    if (*p == 'e' || *p == 'E')
    {
        BOOL has_exp = FALSE;
        p++;
        if (*p == '+' || *p == '-')
            p++;
        while (*p >= '0' && *p <= '9')
        {
            has_exp = TRUE;
            p++;
        }
        if (!has_exp)
            return S_OK;
    }

    while (*p && iswspace(*p))
        p++;

    *valid = (*p == 0);
    return S_OK;
}

HRESULT WINAPI URIEncodeSegment(const WCHAR *src, WCHAR **out)
{
    static const WCHAR hex[] = L"0123456789ABCDEF";
    const WCHAR *p;
    size_t needed = 0;
    WCHAR *buf, *w;

    TRACE("(%s, %p)\n", debugstr_w(src), out);

    if (!src || !out)
        return E_INVALIDARG;

    *out = NULL;
    for (p = src; *p; p++)
    {
        WCHAR ch = *p;
        BOOL safe = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~';
        needed += safe ? 1 : 3;
    }

    buf = LocalAlloc(LPTR, (needed + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;

    w = buf;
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
    *out = buf;
    return S_OK;
}

HRESULT WINAPI Base64StringToHexString(const WCHAR *b64, WCHAR **out)
{
    static const WCHAR hex[] = L"0123456789ABCDEF";
    size_t slen, max_bytes, blen = 0, i;
    BYTE *raw;
    WCHAR *res;
    int vals[4], nvals = 0, pad = 0;

    TRACE("(%s, %p)\n", debugstr_w(b64), out);

    if (!b64 || !out)
        return E_INVALIDARG;

    *out = NULL;
    slen = wcslen(b64);
    max_bytes = ((slen + 3) / 4) * 3 + 1;
    raw = LocalAlloc(LPTR, max_bytes);
    if (!raw)
        return E_OUTOFMEMORY;

    for (i = 0; i < slen; i++)
    {
        WCHAR ch = b64[i];
        int v;

        if (iswspace(ch)) continue;
        if (ch == '=')
        {
            vals[nvals++] = 0;
            pad++;
        }
        else
        {
            if (pad > 0 || (v = b64_val(ch)) < 0)
            {
                LocalFree(raw);
                return E_INVALIDARG;
            }
            vals[nvals++] = v;
        }
        if (nvals == 4)
        {
            DWORD t = ((DWORD)vals[0] << 18) | ((DWORD)vals[1] << 12) |
                      ((DWORD)vals[2] << 6) | (DWORD)vals[3];
            raw[blen++] = (BYTE)((t >> 16) & 0xff);
            if (pad < 2) raw[blen++] = (BYTE)((t >> 8) & 0xff);
            if (pad < 1) raw[blen++] = (BYTE)(t & 0xff);
            nvals = 0;
            if (pad > 0) break;
        }
    }
    if (nvals != 0)
    {
        LocalFree(raw);
        return E_INVALIDARG;
    }

    res = LocalAlloc(LPTR, (blen * 2 + 1) * sizeof(WCHAR));
    if (!res)
    {
        LocalFree(raw);
        return E_OUTOFMEMORY;
    }

    for (i = 0; i < blen; i++)
    {
        res[i * 2]     = hex[(raw[i] >> 4) & 0xf];
        res[i * 2 + 1] = hex[raw[i] & 0xf];
    }
    res[blen * 2] = 0;
    LocalFree(raw);
    *out = res;
    return S_OK;
}

HRESULT WINAPI HexStringToBase64String(const WCHAR *hex_str, WCHAR **out)
{
    size_t slen, blen, enc_len, i, j = 0;
    BYTE *raw;
    WCHAR *res;

    TRACE("(%s, %p)\n", debugstr_w(hex_str), out);

    if (!hex_str || !out)
        return E_INVALIDARG;

    *out = NULL;
    slen = wcslen(hex_str);
    if (slen & 1)
        return E_INVALIDARG;

    blen = slen / 2;
    raw = LocalAlloc(LPTR, blen + 1);
    if (!raw)
        return E_OUTOFMEMORY;

    for (i = 0; i < blen; i++)
    {
        int hi = hex_val(hex_str[i * 2]);
        int lo = hex_val(hex_str[i * 2 + 1]);
        if (hi < 0 || lo < 0)
        {
            LocalFree(raw);
            return E_INVALIDARG;
        }
        raw[i] = (BYTE)((hi << 4) | lo);
    }

    enc_len = ((blen + 2) / 3) * 4;
    res = LocalAlloc(LPTR, (enc_len + 1) * sizeof(WCHAR));
    if (!res)
    {
        LocalFree(raw);
        return E_OUTOFMEMORY;
    }

    for (i = 0; i < blen; i += 3)
    {
        DWORD v = ((DWORD)raw[i]) << 16;
        if (i + 1 < blen) v |= ((DWORD)raw[i + 1]) << 8;
        if (i + 2 < blen) v |= (DWORD)raw[i + 2];

        res[j++] = base64_table[(v >> 18) & 0x3f];
        res[j++] = base64_table[(v >> 12) & 0x3f];
        res[j++] = (i + 1 < blen) ? base64_table[(v >> 6) & 0x3f] : '=';
        res[j++] = (i + 2 < blen) ? base64_table[v & 0x3f] : '=';
    }
    res[j] = 0;
    LocalFree(raw);
    *out = res;
    return S_OK;
}
