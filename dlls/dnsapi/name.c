/*
 * DNS support
 *
 * Copyright (C) 2006 Matthew Kehrer
 * Copyright (C) 2006 Hans Leidekker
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
#include "winnls.h"
#include "windns.h"

#include "wine/debug.h"
#include "dnsapi.h"

WINE_DEFAULT_DEBUG_CHANNEL(dnsapi);

/******************************************************************************
 * DnsNameCompare_A               [DNSAPI.@]
 *
 */
BOOL WINAPI DnsNameCompare_A( const char *name1, const char *name2 )
{
    BOOL ret;
    WCHAR *name1W, *name2W;

    TRACE( "(%s,%s)\n", debugstr_a(name1), debugstr_a(name2) );

    name1W = strdup_aw( name1 );
    name2W = strdup_aw( name2 );

    ret = DnsNameCompare_W( name1W, name2W );

    free( name1W );
    free( name2W );

    return ret;
}

/******************************************************************************
 * DnsNameCompare_W               [DNSAPI.@]
 *
 */
BOOL WINAPI DnsNameCompare_W( const WCHAR *name1, const WCHAR *name2 )
{
    const WCHAR *p, *q;

    TRACE( "(%s,%s)\n", debugstr_w(name1), debugstr_w(name2) );

    if (!name1 && !name2) return TRUE;
    if (!name1 || !name2) return FALSE;

    p = name1 + lstrlenW( name1 );
    q = name2 + lstrlenW( name2 );

    while (p > name1 && p[-1] == '.') p--;
    while (q > name2 && q[-1] == '.') q--;

    return CompareStringOrdinal( name1, p - name1, name2, q - name2, TRUE ) == CSTR_EQUAL;
}

/******************************************************************************
 * DnsNameCompare_UTF8            [DNSAPI.@]
 *
 */
BOOL WINAPI DnsNameCompare_UTF8( const char *name1, const char *name2 )
{
    WCHAR buf1[DNS_MAX_NAME_BUFFER_LENGTH], buf2[DNS_MAX_NAME_BUFFER_LENGTH];
    int len1, len2;

    TRACE( "(%s,%s)\n", debugstr_a(name1), debugstr_a(name2) );

    if (name1 == name2) return TRUE;
    if (!name1 || !name2) return FALSE;

    len1 = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, name1, -1, buf1, ARRAY_SIZE(buf1) );
    if (!len1) return FALSE;
    len2 = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, name2, -1, buf2, ARRAY_SIZE(buf2) );
    if (!len2) return FALSE;

    len1--; /* exclude NUL */
    len2--;

    if (len1 > 0 && buf1[len1 - 1] == '.') len1--;
    if (len2 > 0 && buf2[len2 - 1] == '.') len2--;

    if (len1 != len2) return FALSE;
    if (!len1) return TRUE;
    return CompareStringW( LOCALE_INVARIANT, NORM_IGNORECASE, buf1, len1, buf2, len2 ) == CSTR_EQUAL;
}

/******************************************************************************
 * DnsNameCompareEx_W             [DNSAPI.@]
 *
 */
DNS_NAME_COMPARE_STATUS WINAPI DnsNameCompareEx_W( const WCHAR *name1, const WCHAR *name2, DWORD reserved )
{
    WCHAR low1[DNS_MAX_NAME_BUFFER_LENGTH + 2], low2[DNS_MAX_NAME_BUFFER_LENGTH + 2];
    DNS_STATUS s1, s2;
    int len1, len2;

    TRACE( "(%s,%s,%#lx)\n", debugstr_w(name1), debugstr_w(name2), reserved );

    if (!name1 || !name2) return DnsNameCompareInvalid;

    s1 = DnsValidateName_W( name1, DnsNameDomain );
    if (s1 != ERROR_SUCCESS && s1 != DNS_ERROR_NON_RFC_NAME) return DnsNameCompareInvalid;
    s2 = DnsValidateName_W( name2, DnsNameDomain );
    if (s2 != ERROR_SUCCESS && s2 != DNS_ERROR_NON_RFC_NAME) return DnsNameCompareInvalid;

    len1 = lstrlenW( name1 );
    len2 = lstrlenW( name2 );
    if (len1 > DNS_MAX_NAME_LENGTH || len2 > DNS_MAX_NAME_LENGTH) return DnsNameCompareInvalid;

    len1 = LCMapStringW( LOCALE_INVARIANT, LCMAP_LOWERCASE, name1, len1, low1, DNS_MAX_NAME_BUFFER_LENGTH );
    if (!len1) return DnsNameCompareInvalid;
    len2 = LCMapStringW( LOCALE_INVARIANT, LCMAP_LOWERCASE, name2, len2, low2, DNS_MAX_NAME_BUFFER_LENGTH );
    if (!len2) return DnsNameCompareInvalid;

    if (low1[len1 - 1] != '.') low1[len1++] = '.';
    if (low2[len2 - 1] != '.') low2[len2++] = '.';

    if (len1 == len2)
        return !memcmp( low1, low2, len1 * sizeof(WCHAR) ) ? DnsNameCompareEqual : DnsNameCompareNotEqual;

    if (len1 < len2)
    {
        if (len1 == 1 && low1[0] == '.') return DnsNameCompareLeftParent;
        if (low2[len2 - len1 - 1] == '.' && !memcmp( low2 + len2 - len1, low1, len1 * sizeof(WCHAR) ))
            return DnsNameCompareLeftParent;
        return DnsNameCompareNotEqual;
    }

    if (len2 == 1 && low2[0] == '.') return DnsNameCompareRightParent;
    if (low1[len1 - len2 - 1] == '.' && !memcmp( low1 + len1 - len2, low2, len2 * sizeof(WCHAR) ))
        return DnsNameCompareRightParent;
    return DnsNameCompareNotEqual;
}

/******************************************************************************
 * DnsNameCompareEx_A             [DNSAPI.@]
 *
 */
DNS_NAME_COMPARE_STATUS WINAPI DnsNameCompareEx_A( const char *name1, const char *name2, DWORD reserved )
{
    WCHAR buf1[DNS_MAX_NAME_BUFFER_LENGTH], buf2[DNS_MAX_NAME_BUFFER_LENGTH];

    TRACE( "(%s,%s,%#lx)\n", debugstr_a(name1), debugstr_a(name2), reserved );

    if (!name1 || !name2) return DnsNameCompareInvalid;

    if (!MultiByteToWideChar( CP_ACP, 0, name1, -1, buf1, ARRAY_SIZE(buf1) ))
        return DnsNameCompareInvalid;
    if (!MultiByteToWideChar( CP_ACP, 0, name2, -1, buf2, ARRAY_SIZE(buf2) ))
        return DnsNameCompareInvalid;

    return DnsNameCompareEx_W( buf1, buf2, reserved );
}

/******************************************************************************
 * DnsNameCompareEx_UTF8          [DNSAPI.@]
 *
 */
DNS_NAME_COMPARE_STATUS WINAPI DnsNameCompareEx_UTF8( const char *name1, const char *name2, DWORD reserved )
{
    WCHAR buf1[DNS_MAX_NAME_BUFFER_LENGTH], buf2[DNS_MAX_NAME_BUFFER_LENGTH];

    TRACE( "(%s,%s,%#lx)\n", debugstr_a(name1), debugstr_a(name2), reserved );

    if (!name1 || !name2) return DnsNameCompareInvalid;

    if (!MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, name1, -1, buf1, ARRAY_SIZE(buf1) ))
        return DnsNameCompareInvalid;
    if (!MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, name2, -1, buf2, ARRAY_SIZE(buf2) ))
        return DnsNameCompareInvalid;

    return DnsNameCompareEx_W( buf1, buf2, reserved );
}

static DNS_STATUS validate_name_utf8( const char *name, DNS_NAME_FORMAT format )
{
    const unsigned char *p = (const unsigned char *)name;
    size_t len, label_len = 0, label_idx = 0;
    BOOL has_dot = FALSE, invalid_char = FALSE, non_rfc = FALSE;
    BOOL single_label = (format == DnsNameDomainLabel || format == DnsNameHostnameLabel);

    if ((DWORD)format > 6) return ERROR_INVALID_PARAMETER;
    if (!name || !name[0]) return ERROR_INVALID_NAME;

    len = strlen( name );
    if (len > DNS_MAX_NAME_LENGTH) return ERROR_INVALID_NAME;
    if (len == DNS_MAX_NAME_LENGTH && name[len - 1] != '.') return ERROR_INVALID_NAME;

    if (len == 1 && name[0] == '.')
    {
        if (single_label || format == DnsNameWildcard || format == DnsNameSrvRecord)
            return ERROR_INVALID_NAME;
        return ERROR_SUCCESS;
    }

    if (name[0] == '.') return ERROR_INVALID_NAME;

    if (format == DnsNameWildcard)
    {
        if (name[0] != '*') return ERROR_INVALID_NAME;
    }
    else if (format == DnsNameSrvRecord)
    {
        if (name[0] != '_') return ERROR_INVALID_NAME;
    }

    while (*p)
    {
        unsigned char c = *p;

        if (c == '.')
        {
            if (single_label) return ERROR_INVALID_NAME;
            if (p[1] == '.') return ERROR_INVALID_NAME;
            if (format == DnsNameSrvRecord && label_len == 1 && p[-1] == '_')
                non_rfc = TRUE;
            has_dot = TRUE;
            label_len = 0;
            label_idx++;
            p++;
            continue;
        }

        if (c >= 0x80)
        {
            size_t seq_len;
            if (c >= 0xc2 && c <= 0xdf)
            {
                if ((p[1] & 0xc0) != 0x80) return ERROR_INVALID_NAME;
                seq_len = 2;
            }
            else if (c >= 0xe0 && c <= 0xef)
            {
                if ((p[1] & 0xc0) != 0x80 || (p[2] & 0xc0) != 0x80) return ERROR_INVALID_NAME;
                if (c == 0xe0 && p[1] < 0xa0) return ERROR_INVALID_NAME;
                if (c == 0xed && p[1] > 0x9f) return ERROR_INVALID_NAME;
                seq_len = 3;
            }
            else if (c >= 0xf0 && c <= 0xf4)
            {
                if ((p[1] & 0xc0) != 0x80 || (p[2] & 0xc0) != 0x80 || (p[3] & 0xc0) != 0x80)
                    return ERROR_INVALID_NAME;
                if (c == 0xf0 && p[1] < 0x90) return ERROR_INVALID_NAME;
                if (c == 0xf4 && p[1] > 0x8f) return ERROR_INVALID_NAME;
                seq_len = 4;
            }
            else return ERROR_INVALID_NAME;

            label_len += seq_len;
            if (label_len > DNS_MAX_LABEL_LENGTH) return ERROR_INVALID_NAME;
            non_rfc = TRUE;
            p += seq_len;
            continue;
        }

        if (c == '_')
        {
            if (format == DnsNameSrvRecord)
            {
                if (label_len != 0) non_rfc = TRUE;
            }
            else
            {
                non_rfc = TRUE;
            }
        }
        else if (c == '*')
        {
            if (format == DnsNameWildcard)
            {
                if (label_idx != 0 || label_len != 0 || (p[1] && p[1] != '.'))
                    invalid_char = TRUE;
            }
            else
            {
                invalid_char = TRUE;
            }
        }
        else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || c == '-'))
        {
            invalid_char = TRUE;
        }

        label_len++;
        if (label_len > DNS_MAX_LABEL_LENGTH) return ERROR_INVALID_NAME;
        p++;
    }

    if (format == DnsNameSrvRecord && label_len == 1 && p[-1] == '_')
        non_rfc = TRUE;

    if (single_label && has_dot) return ERROR_INVALID_NAME;
    if (invalid_char) return DNS_ERROR_INVALID_NAME_CHAR;
    if (non_rfc) return DNS_ERROR_NON_RFC_NAME;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsValidateName_A              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsValidateName_A( const char *name, DNS_NAME_FORMAT format )
{
    WCHAR *nameW;
    DNS_STATUS ret;

    TRACE( "(%s, %d)\n", debugstr_a(name), format );

    if ((DWORD)format > 6) return ERROR_INVALID_PARAMETER;
    if (!name || !name[0]) return ERROR_INVALID_NAME;

    nameW = strdup_aw( name );
    if (!nameW) return ERROR_INVALID_NAME;
    ret = DnsValidateName_W( nameW, format );

    free( nameW );
    return ret;
}

/******************************************************************************
 * DnsValidateName_UTF8           [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsValidateName_UTF8( const char *name, DNS_NAME_FORMAT format )
{
    TRACE( "(%s, %d)\n", debugstr_a(name), format );
    return validate_name_utf8( name, format );
}

/******************************************************************************
 * DnsValidateName_W              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsValidateName_W( const WCHAR *name, DNS_NAME_FORMAT format )
{
    char utf8[DNS_MAX_NAME_BUFFER_LENGTH + 4];
    int wlen, ulen;

    TRACE( "(%s, %d)\n", debugstr_w(name), format );

    if ((DWORD)format > 6) return ERROR_INVALID_PARAMETER;
    if (!name || !name[0]) return ERROR_INVALID_NAME;

    wlen = lstrlenW( name );
    if (format == 6 && wlen >= 260) return ERROR_INVALID_NAME;

    ulen = WideCharToMultiByte( CP_UTF8, 0, name, wlen, utf8, DNS_MAX_NAME_BUFFER_LENGTH, NULL, NULL );
    if (!ulen || ulen > DNS_MAX_NAME_LENGTH) return ERROR_INVALID_NAME;
    utf8[ulen] = 0;

    return validate_name_utf8( utf8, format );
}

/******************************************************************************
 * DnsCreateStringCopy            [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
char * WINAPI DnsCreateStringCopy( const char *str, DWORD len )
{
    size_t slen;
    char *copy;

    TRACE( "(%s, %lu)\n", debugstr_a(str), len );

    if (!str) return NULL;
    slen = len ? (size_t)len : strlen( str );
    if (slen >= MAXDWORD) return NULL;
    if (!(copy = malloc( slen + 1 ))) return NULL;
    memcpy( copy, str, slen );
    copy[slen] = 0;
    return copy;
}

/******************************************************************************
 * DnsGetBufferLengthForStringCopy [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
DWORD WINAPI DnsGetBufferLengthForStringCopy( const char *str, DWORD len, DNS_CHARSET in, DNS_CHARSET out )
{
    TRACE( "(%p, %lu, %d, %d)\n", str, len, in, out );

    if (!str) return 0;

    switch (in)
    {
    case DnsCharSetUnicode:
    {
        const WCHAR *wstr = (const WCHAR *)str;
        size_t wlen = len ? (size_t)len : wcslen( wstr );
        if (wlen > (size_t)(INT_MAX / sizeof(WCHAR) - 1)) return 0;
        if (out == DnsCharSetUnicode) return (DWORD)((wlen + 1) * sizeof(WCHAR));
        if (out == DnsCharSetUtf8 || out == DnsCharSetAnsi)
        {
            UINT cp = (out == DnsCharSetUtf8) ? CP_UTF8 : CP_ACP;
            int n = wlen ? WideCharToMultiByte( cp, 0, wstr, (int)wlen, NULL, 0, NULL, NULL ) : 0;
            if ((wlen && n <= 0) || (DWORD)n >= MAXDWORD) return 0;
            return (DWORD)n + 1;
        }
        return 0;
    }
    case DnsCharSetUtf8:
    case DnsCharSetAnsi:
    {
        size_t slen = len ? (size_t)len : strlen( str );
        UINT cp_in = (in == DnsCharSetUtf8) ? CP_UTF8 : CP_ACP;
        int wlen, out_len;
        WCHAR *tmp;

        if (slen > (size_t)(INT_MAX - 1)) return 0;
        if (out == in) return (DWORD)(slen + 1);
        wlen = slen ? MultiByteToWideChar( cp_in, 0, str, (int)slen, NULL, 0 ) : 0;
        if ((slen && wlen <= 0) || wlen > (int)(INT_MAX / sizeof(WCHAR) - 1)) return 0;
        if (out == DnsCharSetUnicode) return (DWORD)(((size_t)wlen + 1) * sizeof(WCHAR));
        if (out != DnsCharSetUtf8 && out != DnsCharSetAnsi) return 0;
        if (!wlen) return 1;
        if (!(tmp = malloc( (size_t)wlen * sizeof(WCHAR) ))) return 0;
        if (!MultiByteToWideChar( cp_in, 0, str, (int)slen, tmp, wlen ))
        {
            free( tmp );
            return 0;
        }
        out_len = WideCharToMultiByte( (out == DnsCharSetUtf8) ? CP_UTF8 : CP_ACP, 0, tmp, wlen, NULL, 0, NULL, NULL );
        free( tmp );
        if (out_len <= 0 || (DWORD)out_len >= MAXDWORD) return 0;
        return (DWORD)out_len + 1;
    }
    default:
        return 0;
    }
}

/******************************************************************************
 * DnsCopyStringEx                [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
DWORD WINAPI DnsCopyStringEx( BYTE *buf, const char *str, DWORD len, DNS_CHARSET in, DNS_CHARSET out )
{
    DWORD needed;

    TRACE( "(%p, %p, %lu, %d, %d)\n", buf, str, len, in, out );

    if (!buf || !str) return 0;
    needed = DnsGetBufferLengthForStringCopy( str, len, in, out );
    if (!needed) return 0;

    switch (in)
    {
    case DnsCharSetUnicode:
    {
        const WCHAR *wstr = (const WCHAR *)str;
        size_t wlen = len ? (size_t)len : wcslen( wstr );
        if (wlen > (size_t)(INT_MAX / sizeof(WCHAR) - 1)) return 0;
        if (out == DnsCharSetUnicode)
        {
            memcpy( buf, wstr, wlen * sizeof(WCHAR) );
            ((WCHAR *)buf)[wlen] = 0;
            return (DWORD)(wlen * sizeof(WCHAR));
        }
        if (out == DnsCharSetUtf8 || out == DnsCharSetAnsi)
        {
            UINT cp = (out == DnsCharSetUtf8) ? CP_UTF8 : CP_ACP;
            int n = wlen ? WideCharToMultiByte( cp, 0, wstr, (int)wlen, (char *)buf, (int)(needed - 1), NULL, NULL ) : 0;
            if (wlen && n <= 0) return 0;
            buf[n] = 0;
            return (DWORD)n;
        }
        return 0;
    }
    case DnsCharSetUtf8:
    case DnsCharSetAnsi:
    {
        size_t slen = len ? (size_t)len : strlen( str );
        UINT cp_in = (in == DnsCharSetUtf8) ? CP_UTF8 : CP_ACP;
        int wlen, n;
        WCHAR *tmp;

        if (slen > (size_t)(INT_MAX - 1)) return 0;
        if (out == in)
        {
            memcpy( buf, str, slen );
            buf[slen] = 0;
            return (DWORD)slen;
        }
        wlen = slen ? MultiByteToWideChar( cp_in, 0, str, (int)slen, NULL, 0 ) : 0;
        if ((slen && wlen <= 0) || wlen > (int)(INT_MAX / sizeof(WCHAR) - 1)) return 0;
        if (out == DnsCharSetUnicode)
        {
            if (wlen && !MultiByteToWideChar( cp_in, 0, str, (int)slen, (WCHAR *)buf, wlen )) return 0;
            ((WCHAR *)buf)[wlen] = 0;
            return (DWORD)((size_t)wlen * sizeof(WCHAR));
        }
        if (!wlen) { buf[0] = 0; return 0; }
        if (!(tmp = malloc( (size_t)wlen * sizeof(WCHAR) ))) return 0;
        if (!MultiByteToWideChar( cp_in, 0, str, (int)slen, tmp, wlen ))
        {
            free( tmp );
            return 0;
        }
        n = WideCharToMultiByte( (out == DnsCharSetUtf8) ? CP_UTF8 : CP_ACP, 0, tmp, wlen,
                                 (char *)buf, (int)(needed - 1), NULL, NULL );
        free( tmp );
        if (n <= 0) return 0;
        buf[n] = 0;
        return (DWORD)n;
    }
    default:
        return 0;
    }
}

/******************************************************************************
 * DnsStringCopyAllocateEx        [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
void * WINAPI DnsStringCopyAllocateEx( const char *str, DWORD len, DNS_CHARSET in, DNS_CHARSET out )
{
    DWORD needed, nul_size;
    BYTE *buf;

    TRACE( "(%p, %lu, %d, %d)\n", str, len, in, out );

    needed = DnsGetBufferLengthForStringCopy( str, len, in, out );
    if (!needed) return NULL;
    if (!(buf = calloc( 1, needed ))) return NULL;
    nul_size = (out == DnsCharSetUnicode) ? sizeof(WCHAR) : 1;
    if (needed > nul_size && !DnsCopyStringEx( buf, str, len, in, out ))
    {
        free( buf );
        return NULL;
    }
    return buf;
}
