/*
 * Device Management ISO-8601 Date/Time Utilities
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

#include <wchar.h>
#include <wctype.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dmiso8601utils);

#define ISO8601_FLAG_COMPACT       0x01
#define ISO8601_FLAG_MILLISECONDS  0x02
#define ISO8601_FLAG_DATE_ONLY     0x04
#define ISO8601_FLAG_TIME_ONLY     0x08
#define ISO8601_FLAG_FORMAT_MASK   0x0f

#define ISO8601_PARSE_ALLOW_DATE_ONLY 0x10
#define ISO8601_PARSE_ALLOW_TIME_ONLY 0x20
#define ISO8601_RESULT_DATE_ONLY      0x40
#define ISO8601_RESULT_TIME_ONLY      0x80

static BOOL parse_digits(const WCHAR *str, unsigned int count, WORD *value)
{
    unsigned int i;
    WORD result = 0;

    for (i = 0; i < count; i++)
    {
        if (str[i] < '0' || str[i] > '9')
            return FALSE;
        result = result * 10 + (WORD)(str[i] - '0');
    }
    *value = result;
    return TRUE;
}

static BOOL is_leap_year(WORD year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static WORD days_in_month(WORD year, WORD month)
{
    static const WORD mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

    if (month < 1 || month > 12)
        return 0;
    if (month == 2 && is_leap_year(year))
        return 29;
    return mdays[month - 1];
}

static HRESULT parse_iso8601_time(const WCHAR *p, BOOL time_only, SYSTEMTIME *st,
        BOOL *is_extended)
{
    WORD hour = 0, minute = 0, second = 0, msec = 0;
    BOOL extended = FALSE;

    if (!parse_digits(p, 2, &hour) || hour > 23)
        return E_INVALIDARG;
    p += 2;

    if (*p == ':')
    {
        extended = TRUE;
        p++;
    }

    if (!parse_digits(p, 2, &minute) || minute > 59)
        return E_INVALIDARG;
    p += 2;

    if (extended)
    {
        if (*p != ':')
            return E_INVALIDARG;
        p++;
    }

    if (!parse_digits(p, 2, &second) || second > 59)
        return E_INVALIDARG;
    p += 2;

    if (*p == '.' || *p == ',')
    {
        unsigned int digits = 0;
        WORD scale = 100;
        p++;
        while (*p >= '0' && *p <= '9')
        {
            if (scale > 0)
            {
                msec += (WORD)((*p - '0') * scale);
                scale /= 10;
            }
            digits++;
            p++;
        }
        if (digits == 0)
            return E_INVALIDARG;
    }

    if (*p == 'Z' || *p == 'z')
    {
        p++;
    }
    else if (*p == '+' || *p == '-')
    {
        WORD tz_h = 0, tz_m = 0;
        int sign = (*p == '+') ? -1 : 1;
        FILETIME ft;
        ULARGE_INTEGER uli;
        LONGLONG delta;
        SYSTEMTIME tmp;

        p++;
        if (!parse_digits(p, 2, &tz_h) || tz_h > 23)
            return E_INVALIDARG;
        p += 2;
        if (*p == ':')
            p++;
        if (*p >= '0' && *p <= '9')
        {
            if (!parse_digits(p, 2, &tz_m) || tz_m > 59)
                return E_INVALIDARG;
            p += 2;
        }

        if (!time_only)
        {
            tmp = *st;
            tmp.wHour = hour;
            tmp.wMinute = minute;
            tmp.wSecond = second;
            tmp.wMilliseconds = msec;
            if (!SystemTimeToFileTime(&tmp, &ft))
                return E_INVALIDARG;
            uli.LowPart = ft.dwLowDateTime;
            uli.HighPart = ft.dwHighDateTime;
            delta = (LONGLONG)sign * ((LONGLONG)tz_h * 60 + tz_m) * 60 * 10000000LL;
            if (delta < 0 && (ULONGLONG)(-delta) > uli.QuadPart)
                return E_INVALIDARG;
            uli.QuadPart = (ULONGLONG)((LONGLONG)uli.QuadPart + delta);
            ft.dwLowDateTime = uli.LowPart;
            ft.dwHighDateTime = uli.HighPart;
            if (!FileTimeToSystemTime(&ft, st))
                return E_INVALIDARG;
            while (*p && iswspace(*p)) p++;
            if (*p != 0)
                return E_INVALIDARG;
            *is_extended = extended;
            return S_OK;
        }
    }

    while (*p && iswspace(*p)) p++;
    if (*p != 0)
        return E_INVALIDARG;

    st->wHour = hour;
    st->wMinute = minute;
    st->wSecond = second;
    st->wMilliseconds = msec;
    *is_extended = extended;
    return S_OK;
}

HRESULT WINAPI SystemTimeToISO8601String(const SYSTEMTIME *st, DWORD flags, WCHAR **out)
{
    WCHAR buf[64];
    WCHAR *res;
    int len;
    DWORD fmt;

    TRACE("(%p, %#lx, %p)\n", st, flags, out);

    if (!st || !out)
        return E_INVALIDARG;

    fmt = flags & ISO8601_FLAG_FORMAT_MASK;
    switch (fmt)
    {
    case 0x0:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%04u-%02u-%02uT%02u:%02u:%02uZ",
                st->wYear, st->wMonth, st->wDay, st->wHour, st->wMinute, st->wSecond);
        break;
    case 0x1:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%04u%02u%02uT%02u%02u%02uZ",
                st->wYear, st->wMonth, st->wDay, st->wHour, st->wMinute, st->wSecond);
        break;
    case 0x2:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
                st->wYear, st->wMonth, st->wDay, st->wHour, st->wMinute, st->wSecond,
                st->wMilliseconds);
        break;
    case 0x4:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%04u-%02u-%02u",
                st->wYear, st->wMonth, st->wDay);
        break;
    case 0x5:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%04u%02u%02u",
                st->wYear, st->wMonth, st->wDay);
        break;
    case 0x8:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%02u:%02u:%02uZ",
                st->wHour, st->wMinute, st->wSecond);
        break;
    case 0x9:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%02u%02u%02uZ",
                st->wHour, st->wMinute, st->wSecond);
        break;
    case 0xa:
        len = swprintf(buf, ARRAY_SIZE(buf), L"%02u:%02u:%02u.%03uZ",
                st->wHour, st->wMinute, st->wSecond, st->wMilliseconds);
        break;
    default:
        return E_INVALIDARG;
    }

    if (len < 0)
        return E_FAIL;

    res = LocalAlloc(LMEM_FIXED, (len + 1) * sizeof(WCHAR));
    if (!res)
        return E_OUTOFMEMORY;

    memcpy(res, buf, (len + 1) * sizeof(WCHAR));
    *out = res;
    return S_OK;
}

HRESULT WINAPI FileTimeToISO8601String(const FILETIME *ft, DWORD flags, WCHAR **out)
{
    SYSTEMTIME st;

    TRACE("(%p, %#lx, %p)\n", ft, flags, out);

    if (!ft || !out)
        return E_INVALIDARG;

    if (!FileTimeToSystemTime(ft, &st))
        return HRESULT_FROM_WIN32(GetLastError());

    return SystemTimeToISO8601String(&st, flags, out);
}

HRESULT WINAPI ISO8601StringToSystemTime(const WCHAR *str, DWORD flags, SYSTEMTIME *st,
        DWORD *out_flags)
{
    const WCHAR *p;
    WORD year = 0, month = 0, day = 0;
    BOOL date_extended = FALSE, time_extended = FALSE;
    BOOL date_ok = FALSE;
    HRESULT hr;

    TRACE("(%s, %#lx, %p, %p)\n", debugstr_w(str), flags, st, out_flags);

    if (!str || !st || !out_flags)
        return E_INVALIDARG;

    memset(st, 0, sizeof(*st));
    *out_flags = 0;

    p = str;
    if (parse_digits(p, 4, &year) && year >= 1601)
    {
        p += 4;
        if (*p == '-')
        {
            date_extended = TRUE;
            p++;
        }
        if (parse_digits(p, 2, &month) && month >= 1 && month <= 12)
        {
            p += 2;
            if (!date_extended || *p == '-')
            {
                if (date_extended)
                    p++;
                if (parse_digits(p, 2, &day) && day >= 1 && day <= days_in_month(year, month))
                {
                    p += 2;
                    date_ok = TRUE;
                }
            }
        }
    }

    if (date_ok)
    {
        st->wYear = year;
        st->wMonth = month;
        st->wDay = day;

        if (*p == 'T' || *p == 't')
        {
            p++;
            hr = parse_iso8601_time(p, FALSE, st, &time_extended);
            if (SUCCEEDED(hr))
            {
                if (date_extended != time_extended)
                    return E_INVALIDARG;
                return S_OK;
            }
            if (flags & ISO8601_PARSE_ALLOW_DATE_ONLY)
            {
                st->wHour = 0;
                st->wMinute = 0;
                st->wSecond = 0;
                st->wMilliseconds = 0;
                *out_flags |= ISO8601_RESULT_DATE_ONLY;
                return S_OK;
            }
            return E_INVALIDARG;
        }

        if (flags & ISO8601_PARSE_ALLOW_DATE_ONLY)
        {
            if (*p == 0 || iswspace(*p))
            {
                *out_flags |= ISO8601_RESULT_DATE_ONLY;
                return S_OK;
            }
        }
        return E_INVALIDARG;
    }

    if (flags & ISO8601_PARSE_ALLOW_TIME_ONLY)
    {
        memset(st, 0, sizeof(*st));
        *out_flags |= ISO8601_RESULT_TIME_ONLY;
        return parse_iso8601_time(str, TRUE, st, &time_extended);
    }

    return E_INVALIDARG;
}

HRESULT WINAPI ISO8601StringToFileTime(const WCHAR *str, DWORD flags, FILETIME *ft,
        DWORD *out_flags)
{
    SYSTEMTIME st;
    HRESULT hr;

    TRACE("(%s, %#lx, %p, %p)\n", debugstr_w(str), flags, ft, out_flags);

    if (!str || !ft || !out_flags)
        return E_INVALIDARG;

    memset(&st, 0, sizeof(st));
    hr = ISO8601StringToSystemTime(str, flags, &st, out_flags);
    if (FAILED(hr))
        return hr;

    if (!SystemTimeToFileTime(&st, ft))
        return HRESULT_FROM_WIN32(GetLastError());

    return S_OK;
}
