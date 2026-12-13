/*
 * Locale support
 *
 * Copyright 1995 Martin von Loewis
 * Copyright 1998 David Lee Lambert
 * Copyright 2000 Julio César Gázquez
 * Copyright 2002 Alexandre Julliard for CodeWeavers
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

#include <assert.h>
#include <locale.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winnls.h"
#include "winerror.h"
#include "winver.h"
#include "kernel_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(nls);

extern const NLS_LOCALE_DATA * WINAPI NlsValidateLocale( LCID *lcid, ULONG flags );

extern BOOL WINAPI Internal_EnumCalendarInfo( CALINFO_ENUMPROCW proc,
                                              const NLS_LOCALE_DATA *locale, CALID id,
                                              CALTYPE type, BOOL unicode, BOOL ex,
                                              BOOL exex, LPARAM lparam );
extern BOOL WINAPI Internal_EnumDateFormats( DATEFMT_ENUMPROCW proc, const NLS_LOCALE_DATA *locale,
                                             DWORD flags, BOOL unicode, BOOL ex, BOOL exex, LPARAM lparam );
extern BOOL WINAPI Internal_EnumLanguageGroupLocales( LANGGROUPLOCALE_ENUMPROCW proc, LGRPID id,
                                                      DWORD flags, LONG_PTR param, BOOL unicode );
extern BOOL WINAPI Internal_EnumSystemCodePages( CODEPAGE_ENUMPROCW proc, DWORD flags, BOOL unicode );
extern BOOL WINAPI Internal_EnumSystemLanguageGroups( LANGUAGEGROUP_ENUMPROCW proc, DWORD flags,
                                                      LONG_PTR param, BOOL unicode );
extern BOOL WINAPI Internal_EnumTimeFormats( TIMEFMT_ENUMPROCW proc, const NLS_LOCALE_DATA *locale,
                                             DWORD flags, BOOL unicode, BOOL ex, LPARAM lparam );
extern BOOL WINAPI Internal_EnumUILanguages( UILANGUAGE_ENUMPROCW proc, DWORD flags,
                                             LONG_PTR param, BOOL unicode );

/***********************************************************************
 *		get_lcid_codepage
 *
 * Retrieve the ANSI codepage for a given locale.
 */
static UINT get_lcid_codepage( LCID lcid, UINT flags )
{
    UINT ret = 0;

    if (flags & LOCALE_USE_CP_ACP) return CP_ACP;
    GetLocaleInfoW( lcid, LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                    (WCHAR *)&ret, sizeof(ret)/sizeof(WCHAR) );
    return ret;
}


/******************************************************************************
 *		SetLocaleInfoA	[KERNEL32.@]
 *
 * Set information about an aspect of a locale.
 *
 * PARAMS
 *  lcid   [I] LCID of the locale
 *  lctype [I] LCTYPE_ flags from "winnls.h"
 *  data   [I] Information to set
 *
 * RETURNS
 *  Success: TRUE. The information given will be returned by GetLocaleInfoA()
 *           whenever it is called without LOCALE_NOUSEROVERRIDE.
 *  Failure: FALSE. Use GetLastError() to determine the cause.
 *
 * NOTES
 *  - Values are only be set for the current user locale; the system locale
 *  settings cannot be changed.
 *  - Any settings changed by this call are lost when the locale is changed by
 *  the control panel (in Wine, this happens every time you change LANG).
 *  - The native implementation of this function does not check that lcid matches
 *  the current user locale, and simply sets the new values. Wine warns you in
 *  this case, but behaves the same.
 */
BOOL WINAPI SetLocaleInfoA(LCID lcid, LCTYPE lctype, LPCSTR data)
{
    UINT codepage = get_lcid_codepage( lcid, lctype );
    WCHAR *strW;
    DWORD len;
    BOOL ret;

    if (!data)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    len = MultiByteToWideChar( codepage, 0, data, -1, NULL, 0 );
    if (!(strW = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) )))
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    MultiByteToWideChar( codepage, 0, data, -1, strW, len );
    ret = SetLocaleInfoW( lcid, lctype, strW );
    HeapFree( GetProcessHeap(), 0, strW );
    return ret;
}


/******************************************************************************
 *              SetCPGlobal   (KERNEL32.@)
 *
 * Set the current Ansi code page Id for the system.
 *
 * PARAMS
 *    acp [I] code page ID to be the new ACP.
 *
 * RETURNS
 *    The previous ACP.
 */
UINT WINAPI SetCPGlobal( UINT acp )
{
    FIXME( "not supported\n" );
    return GetACP();
}


/***********************************************************************
 *           GetCPInfoExA   (KERNEL32.@)
 *
 * Get extended information about a code page.
 *
 * PARAMS
 *  codepage [I] Code page number
 *  dwFlags  [I] Reserved, must to 0.
 *  cpinfo   [O] Destination for code page information
 *
 * RETURNS
 *  Success: TRUE. cpinfo is updated with the information about codepage.
 *  Failure: FALSE, if codepage is invalid or cpinfo is NULL.
 */
BOOL WINAPI GetCPInfoExA( UINT codepage, DWORD dwFlags, LPCPINFOEXA cpinfo )
{
    CPINFOEXW cpinfoW;

    if (!GetCPInfoExW( codepage, dwFlags, &cpinfoW ))
      return FALSE;

    /* the layout is the same except for CodePageName */
    memcpy(cpinfo, &cpinfoW, sizeof(CPINFOEXA));
    WideCharToMultiByte(CP_ACP, 0, cpinfoW.CodePageName, -1, cpinfo->CodePageName, sizeof(cpinfo->CodePageName), NULL, NULL);
    return TRUE;
}


/*********************************************************************
 *              GetDaylightFlag   (KERNEL32.@)
 */
BOOL WINAPI GetDaylightFlag(void)
{
    TIME_ZONE_INFORMATION tzinfo;
    return GetTimeZoneInformation( &tzinfo) == TIME_ZONE_ID_DAYLIGHT;
}


/***********************************************************************
 *              EnumSystemCodePagesA   (KERNEL32.@)
 */
BOOL WINAPI EnumSystemCodePagesA( CODEPAGE_ENUMPROCA proc, DWORD flags )
{
    return Internal_EnumSystemCodePages( (CODEPAGE_ENUMPROCW)proc, flags, FALSE );
}


/******************************************************************************
 *           GetStringTypeExA    (KERNEL32.@)
 *
 * Get characteristics of the characters making up a string.
 *
 * PARAMS
 *  locale   [I] Locale Id for the string
 *  type     [I] CT_CTYPE1 = classification, CT_CTYPE2 = directionality, CT_CTYPE3 = typographic info
 *  src      [I] String to analyse
 *  count    [I] Length of src in chars, or -1 if src is NUL terminated
 *  chartype [O] Destination for the calculated characteristics
 *
 * RETURNS
 *  Success: TRUE. chartype is filled with the requested characteristics of each char
 *           in src.
 *  Failure: FALSE. Use GetLastError() to determine the cause.
 */
BOOL WINAPI GetStringTypeExA( LCID locale, DWORD type, LPCSTR src, INT count, LPWORD chartype )
{
    return GetStringTypeA(locale, type, src, count, chartype);
}

/*************************************************************************
 *           FoldStringA    (KERNEL32.@)
 *
 * Map characters in a string.
 *
 * PARAMS
 *  dwFlags [I] Flags controlling chars to map (MAP_ constants from "winnls.h")
 *  src     [I] String to map
 *  srclen  [I] Length of src, or -1 if src is NUL terminated
 *  dst     [O] Destination for mapped string
 *  dstlen  [I] Length of dst, or 0 to find the required length for the mapped string
 *
 * RETURNS
 *  Success: The length of the string written to dst, including the terminating NUL. If
 *           dstlen is 0, the value returned is the same, but nothing is written to dst,
 *           and dst may be NULL.
 *  Failure: 0. Use GetLastError() to determine the cause.
 */
INT WINAPI FoldStringA(DWORD dwFlags, LPCSTR src, INT srclen,
                       LPSTR dst, INT dstlen)
{
    INT ret = 0, srclenW = 0;
    WCHAR *srcW = NULL, *dstW = NULL;

    if (!src || !srclen || dstlen < 0 || (dstlen && !dst) || src == dst)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }

    srclenW = MultiByteToWideChar(CP_ACP, 0, src, srclen, NULL, 0);
    srcW = HeapAlloc(GetProcessHeap(), 0, srclenW * sizeof(WCHAR));

    if (!srcW)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        goto FoldStringA_exit;
    }

    MultiByteToWideChar(CP_ACP, 0, src, srclen, srcW, srclenW);

    ret = FoldStringW(dwFlags, srcW, srclenW, NULL, 0);
    if (ret && dstlen)
    {
        dstW = HeapAlloc(GetProcessHeap(), 0, ret * sizeof(WCHAR));

        if (!dstW)
        {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            goto FoldStringA_exit;
        }

        ret = FoldStringW(dwFlags, srcW, srclenW, dstW, ret);
        if (!WideCharToMultiByte(CP_ACP, 0, dstW, ret, dst, dstlen, NULL, NULL))
        {
            ret = 0;
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
        }
    }

    HeapFree(GetProcessHeap(), 0, dstW);

FoldStringA_exit:
    HeapFree(GetProcessHeap(), 0, srcW);
    return ret;
}

/******************************************************************************
 *           EnumSystemLanguageGroupsA    (KERNEL32.@)
 */
BOOL WINAPI EnumSystemLanguageGroupsA( LANGUAGEGROUP_ENUMPROCA proc, DWORD flags, LONG_PTR param )
{
    return Internal_EnumSystemLanguageGroups( (LANGUAGEGROUP_ENUMPROCW)proc, flags, param, FALSE );
}

/******************************************************************************
 *           EnumLanguageGroupLocalesA    (KERNEL32.@)
 */
BOOL WINAPI EnumLanguageGroupLocalesA( LANGGROUPLOCALE_ENUMPROCA proc, LGRPID id,
                                       DWORD flags, LONG_PTR param )
{
    return Internal_EnumLanguageGroupLocales( (LANGGROUPLOCALE_ENUMPROCW)proc, id, flags, param, FALSE );
}

/******************************************************************************
 *		EnumCalendarInfoA	[KERNEL32.@]
 */
BOOL WINAPI EnumCalendarInfoA( CALINFO_ENUMPROCA proc, LCID lcid, CALID id, CALTYPE type )
{
    return Internal_EnumCalendarInfo( (CALINFO_ENUMPROCW)proc, NlsValidateLocale( &lcid, 0 ),
                                      id, type, FALSE, FALSE, FALSE, 0 );
}

/******************************************************************************
 *		EnumCalendarInfoExA	[KERNEL32.@]
 */
BOOL WINAPI EnumCalendarInfoExA( CALINFO_ENUMPROCEXA proc, LCID lcid, CALID id, CALTYPE type )
{
    return Internal_EnumCalendarInfo( (CALINFO_ENUMPROCW)proc, NlsValidateLocale( &lcid, 0 ),
                                      id, type, FALSE, TRUE, FALSE, 0 );
}

/**************************************************************************
 *              EnumDateFormatsExA    (KERNEL32.@)
 *
 * FIXME: MSDN mentions only LOCALE_USE_CP_ACP, should we handle
 * LOCALE_NOUSEROVERRIDE here as well?
 */
BOOL WINAPI EnumDateFormatsExA(DATEFMT_ENUMPROCEXA proc, LCID lcid, DWORD flags)
{
    return Internal_EnumDateFormats( (DATEFMT_ENUMPROCW)proc, NlsValidateLocale( &lcid, 0 ),
                                     flags, FALSE, TRUE, FALSE, 0 );
}

/**************************************************************************
 *              EnumDateFormatsA	(KERNEL32.@)
 *
 * FIXME: MSDN mentions only LOCALE_USE_CP_ACP, should we handle
 * LOCALE_NOUSEROVERRIDE here as well?
 */
BOOL WINAPI EnumDateFormatsA(DATEFMT_ENUMPROCA proc, LCID lcid, DWORD flags)
{
    return Internal_EnumDateFormats( (DATEFMT_ENUMPROCW)proc, NlsValidateLocale( &lcid, 0 ),
                                     flags, FALSE, FALSE, FALSE, 0 );
}

/**************************************************************************
 *              EnumTimeFormatsA	(KERNEL32.@)
 *
 * FIXME: MSDN mentions only LOCALE_USE_CP_ACP, should we handle
 * LOCALE_NOUSEROVERRIDE here as well?
 */
BOOL WINAPI EnumTimeFormatsA( TIMEFMT_ENUMPROCA proc, LCID lcid, DWORD flags )
{
    /* EnumTimeFormatsA doesn't support flags, EnumTimeFormatsW does. */
    if (flags & ~LOCALE_USE_CP_ACP)
    {
        SetLastError(ERROR_INVALID_FLAGS);
        return FALSE;
    }
    return Internal_EnumTimeFormats( (TIMEFMT_ENUMPROCW)proc, NlsValidateLocale( &lcid, 0 ),
                                     flags, FALSE, FALSE, 0 );
}

/******************************************************************************
 *           InvalidateNLSCache           (KERNEL32.@)
 *
 * Invalidate the cache of NLS values.
 *
 * PARAMS
 *  None.
 *
 * RETURNS
 *  Success: TRUE.
 *  Failure: FALSE.
 */
BOOL WINAPI InvalidateNLSCache(void)
{
  FIXME("() stub\n");
  return FALSE;
}

/******************************************************************************
 *           EnumUILanguagesA (KERNEL32.@)
 */
BOOL WINAPI EnumUILanguagesA( UILANGUAGE_ENUMPROCA proc, DWORD flags, LONG_PTR param )
{
    return Internal_EnumUILanguages( (UILANGUAGE_ENUMPROCW)proc, flags, param, FALSE );
}


/*********************************************************************
 *            GetCalendarInfoA (KERNEL32.@)
 */
int WINAPI GetCalendarInfoA( LCID lcid, CALID id, CALTYPE type, LPSTR data, int data_len, DWORD *val )
{
    WCHAR buffer[256];

    if (type & CAL_RETURN_NUMBER)
        return GetCalendarInfoW( lcid, id, type, (WCHAR *)data, data_len, val ) * sizeof(WCHAR);

    if (!GetCalendarInfoW( lcid, id, type, buffer, ARRAY_SIZE(buffer), val )) return 0;
    return WideCharToMultiByte( get_lcid_codepage(lcid, type), 0, buffer, -1, data, data_len, NULL, NULL );
}


/*********************************************************************
 *            SetCalendarInfoA (KERNEL32.@)
 */
int WINAPI SetCalendarInfoA( LCID lcid, CALID id, CALTYPE type, LPCSTR data )
{
    WCHAR buffer[256];

    if (!MultiByteToWideChar( get_lcid_codepage(lcid, type), 0, data, -1, buffer, ARRAY_SIZE(buffer) ))
        return 0;
    return SetCalendarInfoW( lcid, id, type, buffer );
}


/**************************************************************************
 *           GetNumberFormatA (KERNEL32.@)
 */
int WINAPI GetNumberFormatA( LCID lcid, DWORD flags, const char *value,
                             const NUMBERFMTA *format, char *buffer, int len )
{
    UINT cp = get_lcid_codepage( lcid, flags );
    WCHAR input[128], output[128];
    int ret;

    TRACE( "(0x%04lx,0x%08lx,%s,%p,%p,%d)\n", lcid, flags, debugstr_a(value), format, buffer, len );

    if (len < 0 || (len && !buffer) || !value)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }
    MultiByteToWideChar( cp, 0, value, -1, input, ARRAY_SIZE(input) );

    if (format)
    {
        NUMBERFMTW fmt;
        WCHAR fmt_decimal[4], fmt_thousand[4];

        if (flags & LOCALE_NOUSEROVERRIDE)
        {
            SetLastError( ERROR_INVALID_FLAGS );
            return 0;
        }
        if (!format->lpDecimalSep || !format->lpThousandSep)
        {
            SetLastError( ERROR_INVALID_PARAMETER );
            return 0;
        }
        MultiByteToWideChar( cp, 0, format->lpDecimalSep, -1, fmt_decimal, ARRAY_SIZE(fmt_decimal) );
        MultiByteToWideChar( cp, 0, format->lpThousandSep, -1, fmt_thousand, ARRAY_SIZE(fmt_thousand) );
        fmt.NumDigits     = format->NumDigits;
        fmt.LeadingZero   = format->LeadingZero;
        fmt.Grouping      = format->Grouping;
        fmt.NegativeOrder = format->NegativeOrder;
        fmt.lpDecimalSep  = fmt_decimal;
        fmt.lpThousandSep = fmt_thousand;
        ret = GetNumberFormatW( lcid, flags, input, &fmt, output, ARRAY_SIZE(output) );
    }
    else ret = GetNumberFormatW( lcid, flags, input, NULL, output, ARRAY_SIZE(output) );

    if (ret) ret = WideCharToMultiByte( cp, 0, output, -1, buffer, len, 0, 0 );
    return ret;
}


/**************************************************************************
 *           GetCurrencyFormatA (KERNEL32.@)
 */
int WINAPI GetCurrencyFormatA( LCID lcid, DWORD flags, const char *value,
                               const CURRENCYFMTA *format, char *buffer, int len )
{
    UINT cp = get_lcid_codepage( lcid, flags );
    WCHAR input[128], output[128];
    int ret;

    TRACE( "(0x%04lx,0x%08lx,%s,%p,%p,%d)\n", lcid, flags, debugstr_a(value), format, buffer, len );

    if (len < 0 || (len && !buffer) || !value)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }
    MultiByteToWideChar( cp, 0, value, -1, input, ARRAY_SIZE(input) );

    if (format)
    {
        CURRENCYFMTW fmt;
        WCHAR fmt_decimal[4], fmt_thousand[4], fmt_symbol[13];

        if (flags & LOCALE_NOUSEROVERRIDE)
        {
            SetLastError( ERROR_INVALID_FLAGS );
            return 0;
        }
        if (!format->lpDecimalSep || !format->lpThousandSep || !format->lpCurrencySymbol)
        {
            SetLastError( ERROR_INVALID_PARAMETER );
            return 0;
        }
        MultiByteToWideChar( cp, 0, format->lpDecimalSep, -1, fmt_decimal, ARRAY_SIZE(fmt_decimal) );
        MultiByteToWideChar( cp, 0, format->lpThousandSep, -1, fmt_thousand, ARRAY_SIZE(fmt_thousand) );
        MultiByteToWideChar( cp, 0, format->lpCurrencySymbol, -1, fmt_symbol, ARRAY_SIZE(fmt_symbol) );
        fmt.NumDigits = format->NumDigits;
        fmt.LeadingZero = format->LeadingZero;
        fmt.Grouping = format->Grouping;
        fmt.NegativeOrder = format->NegativeOrder;
        fmt.PositiveOrder = format->PositiveOrder;
        fmt.lpDecimalSep = fmt_decimal;
        fmt.lpThousandSep = fmt_thousand;
        fmt.lpCurrencySymbol = fmt_symbol;
        ret = GetCurrencyFormatW( lcid, flags, input, &fmt, output, ARRAY_SIZE(output) );
    }
    else ret = GetCurrencyFormatW( lcid, flags, input, NULL, output, ARRAY_SIZE(output) );

    if (ret) ret = WideCharToMultiByte( cp, 0, output, -1, buffer, len, 0, 0 );
    return ret;
}


/******************************************************************************
 *           GetGeoInfoA (KERNEL32.@)
 */
INT WINAPI GetGeoInfoA(GEOID geoid, GEOTYPE geotype, LPSTR data, int data_len, LANGID lang)
{
    WCHAR buffer[256];

    TRACE("%ld %ld %p %d %d\n", geoid, geotype, data, data_len, lang);

    if (!GetGeoInfoW( geoid, geotype, buffer, ARRAY_SIZE(buffer), lang )) return 0;
    return WideCharToMultiByte( CP_ACP, 0, buffer, -1, data, data_len, NULL, NULL );
}


#ifdef __x86_64__
/***********************************************************************
 *           uaw_lstrcmpW   (KERNEL32.@)
 */
int WINAPI uaw_lstrcmpW(const WCHAR *s1, const WCHAR *s2)
{
    return lstrcmpW(s1, s2);
}

/***********************************************************************
 *           uaw_lstrcmpiW   (KERNEL32.@)
 */
int WINAPI uaw_lstrcmpiW(const WCHAR *s1, const WCHAR *s2)
{
    return lstrcmpiW(s1, s2);
}

/***********************************************************************
 *           uaw_lstrlenW   (KERNEL32.@)
 */
int WINAPI uaw_lstrlenW(const WCHAR *s)
{
    return lstrlenW(s);
}

/***********************************************************************
 *           uaw_wcschr   (KERNEL32.@)
 */
WCHAR * __cdecl uaw_wcschr(const WCHAR *s, WCHAR c)
{
    return wcschr(s, c);
}

/***********************************************************************
 *           uaw_wcscpy   (KERNEL32.@)
 */
WCHAR * __cdecl uaw_wcscpy(WCHAR *dst, const WCHAR *src)
{
    return wcscpy(dst, src);
}

/***********************************************************************
 *           uaw_wcsicmp   (KERNEL32.@)
 */
int __cdecl uaw_wcsicmp(const WCHAR *s1, const WCHAR *s2)
{
    return wcsicmp(s1, s2);
}

/***********************************************************************
 *           uaw_wcslen   (KERNEL32.@)
 */
size_t __cdecl uaw_wcslen(const WCHAR *s)
{
    return wcslen(s);
}

/***********************************************************************
 *           uaw_wcsrchr   (KERNEL32.@)
 */
WCHAR * __cdecl uaw_wcsrchr(const WCHAR *s, WCHAR c)
{
    return wcsrchr(s, c);
}
#endif


extern INT WINAPI GetDurationFormatEx(LPCWSTR, DWORD, const SYSTEMTIME *, ULONGLONG, LPCWSTR, LPWSTR, INT);

/***********************************************************************
 *           GetDurationFormat   (KERNEL32.@)
 */
INT WINAPI GetDurationFormat(LCID lcid, DWORD flags, const SYSTEMTIME *duration, ULONGLONG ull_duration,
                             LPCWSTR format, LPWSTR out, INT out_len)
{
    WCHAR locale_name[LOCALE_NAME_MAX_LENGTH];
    if (!LCIDToLocaleName(lcid, locale_name, ARRAY_SIZE(locale_name), 0))
        return GetDurationFormatEx(LOCALE_NAME_INVARIANT, flags, duration, ull_duration, format, out, out_len);
    return GetDurationFormatEx(locale_name, flags, duration, ull_duration, format, out, out_len);
}

typedef struct _CALDATETIME_LOCAL
{
    CALID CalId;
    UINT Era;
    UINT Year;
    UINT Month;
    UINT Day;
    UINT DayOfWeek;
    UINT Hour;
    UINT Minute;
    UINT Second;
    ULONG Tick;
} CALDATETIME_LOCAL;

static BOOL is_gregorian_leap_year(UINT year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static UINT gregorian_days_in_month(UINT year, UINT month)
{
    static const BYTE days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month < 1 || month > 12) return 0;
    if (month == 2 && is_gregorian_leap_year(year)) return 29;
    return days[month - 1];
}

/***********************************************************************
 *           IsCalendarLeapYear   (KERNEL32.@)
 */
BOOL WINAPI IsCalendarLeapYear(CALID cal_id, UINT year, UINT era)
{
    TRACE("(%lu, %u, %u)\n", cal_id, year, era);
    if (!year)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return is_gregorian_leap_year(year);
}

/***********************************************************************
 *           IsCalendarLeapMonth   (KERNEL32.@)
 */
BOOL WINAPI IsCalendarLeapMonth(CALID cal_id, UINT year, UINT month, UINT era)
{
    TRACE("(%lu, %u, %u, %u)\n", cal_id, year, month, era);
    return FALSE;
}

/***********************************************************************
 *           IsCalendarLeapDay   (KERNEL32.@)
 */
BOOL WINAPI IsCalendarLeapDay(CALID cal_id, UINT year, UINT month, UINT day, UINT era)
{
    TRACE("(%lu, %u, %u, %u, %u)\n", cal_id, year, month, day, era);
    return month == 2 && day == 29 && is_gregorian_leap_year(year);
}

/***********************************************************************
 *           GetCalendarDaysInMonth   (KERNEL32.@)
 */
BOOL WINAPI GetCalendarDaysInMonth(CALID cal_id, UINT month, UINT year, UINT era)
{
    UINT days = gregorian_days_in_month(year, month);
    TRACE("(%lu, %u, %u, %u)\n", cal_id, month, year, era);
    if (!days)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    return (BOOL)days;
}

/***********************************************************************
 *           GetCalendarMonthsInYear   (KERNEL32.@)
 */
BOOL WINAPI GetCalendarMonthsInYear(CALID cal_id, UINT year, UINT era)
{
    TRACE("(%lu, %u, %u)\n", cal_id, year, era);
    if (!year)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    return 12;
}

/***********************************************************************
 *           ConvertCalDateTimeToSystemTime   (KERNEL32.@)
 */
BOOL WINAPI ConvertCalDateTimeToSystemTime(const CALDATETIME_LOCAL *cal, SYSTEMTIME *st)
{
    TRACE("(%p, %p)\n", cal, st);
    if (!cal || !st)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    st->wYear = (WORD)cal->Year;
    st->wMonth = (WORD)cal->Month;
    st->wDay = (WORD)cal->Day;
    st->wDayOfWeek = (WORD)cal->DayOfWeek;
    st->wHour = (WORD)cal->Hour;
    st->wMinute = (WORD)cal->Minute;
    st->wSecond = (WORD)cal->Second;
    st->wMilliseconds = (WORD)(cal->Tick / 10000);
    return TRUE;
}

/***********************************************************************
 *           ConvertSystemTimeToCalDateTime   (KERNEL32.@)
 */
BOOL WINAPI ConvertSystemTimeToCalDateTime(const SYSTEMTIME *st, CALID cal_id, CALDATETIME_LOCAL *cal)
{
    TRACE("(%p, %lu, %p)\n", st, cal_id, cal);
    if (!st || !cal)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    cal->CalId = cal_id;
    cal->Era = 1;
    cal->Year = st->wYear;
    cal->Month = st->wMonth;
    cal->Day = st->wDay;
    cal->DayOfWeek = st->wDayOfWeek;
    cal->Hour = st->wHour;
    cal->Minute = st->wMinute;
    cal->Second = st->wSecond;
    cal->Tick = st->wMilliseconds * 10000;
    return TRUE;
}

/***********************************************************************
 *           IsValidCalDateTime   (KERNEL32.@)
 */
BOOL WINAPI IsValidCalDateTime(CALDATETIME_LOCAL *cal, CALID cal_id)
{
    UINT max_day;

    TRACE("(%p, %lu)\n", cal, cal_id);
    if (!cal)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    max_day = gregorian_days_in_month(cal->Year, cal->Month);
    return cal->Year >= 1 && cal->Year <= 9999 &&
           cal->Month >= 1 && cal->Month <= 12 &&
           cal->Day >= 1 && cal->Day <= max_day &&
           cal->Hour < 24 && cal->Minute < 60 && cal->Second < 60;
}

/***********************************************************************
 *           UpdateCalendarDayOfWeek   (KERNEL32.@)
 */
BOOL WINAPI UpdateCalendarDayOfWeek(CALDATETIME_LOCAL *cal)
{
    SYSTEMTIME st;
    FILETIME ft;

    if (!cal || !ConvertCalDateTimeToSystemTime(cal, &st)) return FALSE;
    if (!SystemTimeToFileTime(&st, &ft) || !FileTimeToSystemTime(&ft, &st)) return FALSE;
    cal->DayOfWeek = st.wDayOfWeek;
    return TRUE;
}

/***********************************************************************
 *           CompareCalendarDates   (KERNEL32.@)
 */
BOOL WINAPI CompareCalendarDates(const CALDATETIME_LOCAL *cal1, const CALDATETIME_LOCAL *cal2, INT *result)
{
    SYSTEMTIME s1, s2;
    FILETIME f1, f2;

    if (!cal1 || !cal2 || !result)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    ConvertCalDateTimeToSystemTime(cal1, &s1);
    ConvertCalDateTimeToSystemTime(cal2, &s2);
    if (!SystemTimeToFileTime(&s1, &f1) || !SystemTimeToFileTime(&s2, &f2)) return FALSE;
    *result = (INT)CompareFileTime(&f1, &f2);
    return TRUE;
}

/***********************************************************************
 *           GetCalendarDifferenceInDays   (KERNEL32.@)
 */
BOOL WINAPI GetCalendarDifferenceInDays(const CALDATETIME_LOCAL *cal1, const CALDATETIME_LOCAL *cal2, INT *days)
{
    SYSTEMTIME s1, s2;
    FILETIME f1, f2;
    ULARGE_INTEGER u1, u2;

    if (!cal1 || !cal2 || !days)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    ConvertCalDateTimeToSystemTime(cal1, &s1);
    ConvertCalDateTimeToSystemTime(cal2, &s2);
    if (!SystemTimeToFileTime(&s1, &f1) || !SystemTimeToFileTime(&s2, &f2)) return FALSE;
    u1.u.LowPart = f1.dwLowDateTime; u1.u.HighPart = f1.dwHighDateTime;
    u2.u.LowPart = f2.dwLowDateTime; u2.u.HighPart = f2.dwHighDateTime;
    *days = (INT)(((LONGLONG)u2.QuadPart - (LONGLONG)u1.QuadPart) / (86400LL * 10000000LL));
    return TRUE;
}

/***********************************************************************
 *           AdjustCalendarDate   (KERNEL32.@)
 */
BOOL WINAPI AdjustCalendarDate(CALDATETIME_LOCAL *cal, INT unit, INT amount)
{
    SYSTEMTIME st;
    FILETIME ft;
    ULARGE_INTEGER u;

    TRACE("(%p, %d, %d)\n", cal, unit, amount);
    if (!cal)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (unit == 4 /* DayUnit */ || unit == 3 /* WeekUnit */)
    {
        LONGLONG delta_days = (unit == 3) ? (LONGLONG)amount * 7 : (LONGLONG)amount;
        ConvertCalDateTimeToSystemTime(cal, &st);
        if (!SystemTimeToFileTime(&st, &ft)) return FALSE;
        u.u.LowPart = ft.dwLowDateTime; u.u.HighPart = ft.dwHighDateTime;
        u.QuadPart = (ULONGLONG)((LONGLONG)u.QuadPart + delta_days * 86400LL * 10000000LL);
        ft.dwLowDateTime = u.u.LowPart; ft.dwHighDateTime = u.u.HighPart;
        if (!FileTimeToSystemTime(&ft, &st)) return FALSE;
        return ConvertSystemTimeToCalDateTime(&st, cal->CalId, cal);
    }
    if (unit == 1 /* YearUnit */)
    {
        cal->Year += amount;
        return UpdateCalendarDayOfWeek(cal);
    }
    if (unit == 2 /* MonthUnit */)
    {
        INT m = (INT)cal->Month - 1 + amount;
        while (m < 0) { m += 12; cal->Year--; }
        while (m >= 12) { m -= 12; cal->Year++; }
        cal->Month = (UINT)(m + 1);
        return UpdateCalendarDayOfWeek(cal);
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

/***********************************************************************
 *           GetCalendarSupportedDateRange   (KERNEL32.@)
 */
BOOL WINAPI GetCalendarSupportedDateRange(CALID cal_id, CALDATETIME_LOCAL *begin, CALDATETIME_LOCAL *end)
{
    if (!begin || !end)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    memset(begin, 0, sizeof(*begin));
    begin->CalId = cal_id; begin->Era = 1; begin->Year = 1601; begin->Month = 1; begin->Day = 1;
    memset(end, 0, sizeof(*end));
    end->CalId = cal_id; end->Era = 1; end->Year = 9999; end->Month = 12; end->Day = 31;
    return TRUE;
}

/***********************************************************************
 *           GetCalendarWeekNumber   (KERNEL32.@)
 */
BOOL WINAPI GetCalendarWeekNumber(const CALDATETIME_LOCAL *cal, UINT first_dow, UINT first_week_rule, UINT *week)
{
    UINT doy = 0, m;

    if (!cal || !week || cal->Month < 1 || cal->Month > 12)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    for (m = 1; m < cal->Month; m++) doy += gregorian_days_in_month(cal->Year, m);
    doy += cal->Day;
    *week = (doy - 1) / 7 + 1;
    return TRUE;
}

/***********************************************************************
 *           ConvertNLSDayOfWeekToWin32DayOfWeek   (KERNEL32.@)
 */
UINT WINAPI ConvertNLSDayOfWeekToWin32DayOfWeek(UINT nls_dow)
{
    return (nls_dow + 1) % 7;
}

extern INT WINAPI LoadStringW(HINSTANCE, UINT, LPWSTR, INT);

/***********************************************************************
 *           LoadStringBaseW   (KERNEL32.@)
 */
INT WINAPI LoadStringBaseW(HINSTANCE inst, UINT id, LPWSTR buf, INT len)
{
    return LoadStringW(inst, id, buf, len);
}

/***********************************************************************
 *           SortCloseHandle   (KERNEL32.@)
 */
BOOL WINAPI SortCloseHandle(HANDLE h)
{
    return TRUE;
}

/***********************************************************************
 *           SortGetHandle   (KERNEL32.@)
 */
BOOL WINAPI SortGetHandle(LPCWSTR locale_name, DWORD flags, HANDLE *handle)
{
    if (!handle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *handle = (HANDLE)1;
    return TRUE;
}

/***********************************************************************
 *           NotifyUILanguageChange   (KERNEL32.@)
 */
BOOL WINAPI NotifyUILanguageChange(DWORD flags, PCWSTR new_lang, PCWSTR prev_lang,
                                   DWORD reserved, PDWORD status)
{
    TRACE("(0x%08lx, %s, %s, 0x%08lx, %p)\n", flags, debugstr_w(new_lang), debugstr_w(prev_lang), reserved, status);
    if (status) *status = ERROR_SUCCESS;
    return TRUE;
}

INT WINAPI GetDateFormatAWorker(const void *locale_data, DWORD flags, const SYSTEMTIME *date,
                                LPCSTR format, LPSTR out, int count, const void *extra)
{
    return GetDateFormatA(LOCALE_USER_DEFAULT, flags, date, format, out, count);
}

INT WINAPI GetDateFormatWWorker(const void *locale_data, DWORD flags, const SYSTEMTIME *date,
                                LPCWSTR format, LPWSTR out, int count, const void *extra)
{
    return GetDateFormatW(LOCALE_USER_DEFAULT, flags, date, format, out, count);
}

INT WINAPI GetTimeFormatAWorker(const void *locale_data, DWORD flags, const SYSTEMTIME *time,
                                LPCSTR format, LPSTR out, int count, const void *extra)
{
    return GetTimeFormatA(LOCALE_USER_DEFAULT, flags, time, format, out, count);
}

/***********************************************************************
 *           GetCalendarDateFormat   (KERNEL32.@)
 */
BOOL WINAPI GetCalendarDateFormat(LCID lcid, DWORD flags, const CALDATETIME_LOCAL *cal,
                                  LPCWSTR format, LPWSTR out, int count)
{
    SYSTEMTIME st;

    TRACE("(0x%08lx, 0x%08lx, %p, %s, %p, %d)\n", lcid, flags, cal, debugstr_w(format), out, count);
    if (!cal)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!ConvertCalDateTimeToSystemTime(cal, &st)) return FALSE;
    return GetDateFormatW(lcid, flags, &st, format, out, count) != 0;
}

/***********************************************************************
 *           GetCalendarDateFormatEx   (KERNEL32.@)
 */
BOOL WINAPI GetCalendarDateFormatEx(LPCWSTR locale, DWORD flags, const CALDATETIME_LOCAL *cal,
                                    LPCWSTR format, LPWSTR out, int count)
{
    SYSTEMTIME st;

    TRACE("(%s, 0x%08lx, %p, %s, %p, %d)\n", debugstr_w(locale), flags, cal, debugstr_w(format), out, count);
    if (!cal)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!ConvertCalDateTimeToSystemTime(cal, &st)) return FALSE;
    return GetDateFormatEx(locale, flags, &st, format, out, count, NULL) != 0;
}
