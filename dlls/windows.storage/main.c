/* WinRT Windows.Storage Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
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

#include <wctype.h>
#include "initguid.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(storage);

HRESULT storage_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out )
{
    IUnknown *marshaler, *existing;
    HRESULT hr;

    marshaler = InterlockedCompareExchangePointer( (void **)ftm, NULL, NULL );
    if (!marshaler)
    {
        if (FAILED(hr = CoCreateFreeThreadedMarshaler( outer, &marshaler )))
        {
            *out = NULL;
            return hr;
        }
        existing = InterlockedCompareExchangePointer( (void **)ftm, marshaler, NULL );
        if (existing)
        {
            IUnknown_Release( marshaler );
            marshaler = existing;
        }
    }
    return IUnknown_QueryInterface( marshaler, iid, out );
}

HRESULT storage_copy_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids )
{
    IID *copy;

    if (!out_count || !out_iids) return E_INVALIDARG;
    *out_count = 0;
    *out_iids = NULL;

    if (!count) return S_OK;
    if (!(copy = CoTaskMemAlloc( count * sizeof(*copy) ))) return E_OUTOFMEMORY;
    memcpy( copy, list, count * sizeof(*copy) );
    *out_count = count;
    *out_iids = copy;
    return S_OK;
}

HRESULT storage_make_hstring( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!str || !str[0]) return S_OK;
    return WindowsCreateString( str, wcslen( str ), out );
}

WCHAR *storage_strdup( const WCHAR *str )
{
    size_t len;
    WCHAR *copy;

    if (!str) return NULL;
    len = wcslen( str );
    if (!(copy = malloc( (len + 1) * sizeof(WCHAR) ))) return NULL;
    memcpy( copy, str, (len + 1) * sizeof(WCHAR) );
    return copy;
}

HRESULT storage_hstring_get_buf( HSTRING str, const WCHAR **buf, UINT32 *len )
{
    BOOL has_null = FALSE;
    const WCHAR *raw;
    UINT32 raw_len = 0;

    if (!str)
    {
        *buf = L"";
        if (len) *len = 0;
        return S_OK;
    }

    if (FAILED(WindowsStringHasEmbeddedNull( str, &has_null )) || has_null)
        return E_INVALIDARG;

    raw = WindowsGetStringRawBuffer( str, &raw_len );
    *buf = raw ? raw : L"";
    if (len) *len = raw_len;
    return S_OK;
}

const WCHAR *storage_path_leaf( const WCHAR *path )
{
    const WCHAR *slash;

    if (!path || !path[0]) return L"";
    /* Drive root like "C:\" keeps "C:\" as its Name */
    if (iswalpha( path[0] ) && path[1] == ':' && path[2] == '\\' && !path[3])
        return path;
    slash = wcsrchr( path, '\\' );
    return slash ? slash + 1 : path;
}

HRESULT storage_map_collision_hr( DWORD err )
{
    if (err == ERROR_FILE_EXISTS || err == ERROR_ALREADY_EXISTS)
        return HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
    return HRESULT_FROM_WIN32( err );
}

static BOOL is_illegal_filename_char( WCHAR ch )
{
    if (ch < 0x20) return TRUE;
    switch (ch)
    {
    case '*':
    case '?':
    case '"':
    case '<':
    case '>':
    case '|':
        return TRUE;
    default:
        return FALSE;
    }
}

/* Returns TRUE if segment (after trimming trailing spaces/dots) is "." or ".." */
static BOOL is_dot_traversal_segment( const WCHAR *seg, size_t len )
{
    size_t trimmed = len;

    if (!len) return FALSE;
    while (trimmed > 0 && seg[trimmed - 1] == ' ')
        trimmed--;
    if (trimmed == 0) return TRUE;

    if (trimmed == 1 && seg[0] == '.') return TRUE;
    if (trimmed == 2 && seg[0] == '.' && seg[1] == '.') return TRUE;

    /* Reject segments consisting solely of dots and spaces (e.g. "...", ".. .") */
    while (trimmed > 0 && (seg[trimmed - 1] == '.' || seg[trimmed - 1] == ' '))
        trimmed--;
    if (trimmed == 0) return TRUE;

    return FALSE;
}

static void strip_trailing_backslash_inplace( WCHAR *path )
{
    size_t len = wcslen( path );

    while (len > 3 && path[len - 1] == '\\')
    {
        /* Preserve "\\?\C:\" */
        if (len == 7 && !wcsncmp( path, L"\\\\?\\", 4 ) && iswalpha( path[4] ) && path[5] == ':')
            break;
        path[--len] = 0;
    }
}

HRESULT storage_validate_absolute_path( HSTRING path, WCHAR **out_canonical )
{
    const WCHAR *raw, *p, *seg;
    UINT32 len = 0;
    WCHAR *full;
    DWORD flen;
    size_t i, start_idx;

    *out_canonical = NULL;
    if (FAILED(storage_hstring_get_buf( path, &raw, &len )) || !len)
        return E_INVALIDARG;

    if (len >= 3 && iswalpha( raw[0] ) && raw[1] == ':' && raw[2] == '\\')
    {
        start_idx = 3;
    }
    else if (len >= 7 && !wcsncmp( raw, L"\\\\?\\", 4 ) && iswalpha( raw[4] ) && raw[5] == ':' && raw[6] == '\\')
    {
        start_idx = 7;
    }
    else if (len >= 5 && raw[0] == '\\' && raw[1] == '\\' && raw[2] != '\\')
    {
        const WCHAR *share_sep = wcschr( raw + 2, '\\' );
        size_t srv_len;
        if (!share_sep || share_sep == raw + 2 || !share_sep[1] || share_sep[1] == '\\')
            return E_INVALIDARG;
        srv_len = (size_t)(share_sep - (raw + 2));
        /* Reject Win32 device namespace prefixes (\\.\..., \\?\...) and dot-only server names */
        if ((srv_len == 1 && (raw[2] == '.' || raw[2] == '?')) ||
            is_dot_traversal_segment( raw + 2, srv_len ))
            return E_INVALIDARG;
        for (i = 2; i < 2 + srv_len; i++)
        {
            if (raw[i] == '/' || raw[i] == ':' || is_illegal_filename_char( raw[i] ))
                return E_INVALIDARG;
        }
        start_idx = (size_t)(share_sep - raw) + 1;
    }
    else
    {
        return E_INVALIDARG;
    }

    /* Validate characters after the parsed prefix */
    for (i = start_idx; i < len; i++)
    {
        if (raw[i] == '/' || raw[i] == ':' || is_illegal_filename_char( raw[i] ))
            return E_INVALIDARG;
    }

    p = raw + start_idx;
    while (*p)
    {
        while (*p == '\\') p++;
        if (!*p) break;
        seg = p;
        while (*p && *p != '\\') p++;
        if (is_dot_traversal_segment( seg, (size_t)(p - seg) ))
            return E_INVALIDARG;
    }

    flen = GetFullPathNameW( raw, 0, NULL, NULL );
    if (!flen) return E_INVALIDARG;
    if (!(full = malloc( (flen + 2) * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
    {
        DWORD res = GetFullPathNameW( raw, flen + 1, full, NULL );
        if (!res || res >= flen + 1)
        {
            free( full );
            return E_INVALIDARG;
        }
    }

    strip_trailing_backslash_inplace( full );
    *out_canonical = full;
    return S_OK;
}

HRESULT storage_validate_leaf_name( HSTRING name, WCHAR **out_leaf )
{
    const WCHAR *raw;
    UINT32 len = 0;
    size_t i;

    *out_leaf = NULL;
    if (FAILED(storage_hstring_get_buf( name, &raw, &len )) || !len)
        return E_INVALIDARG;

    for (i = 0; i < len; i++)
    {
        if (raw[i] == '\\' || raw[i] == '/' || raw[i] == ':' || is_illegal_filename_char( raw[i] ))
            return E_INVALIDARG;
    }

    if (is_dot_traversal_segment( raw, len ))
        return E_INVALIDARG;

    if (!(*out_leaf = storage_strdup( raw )))
        return E_OUTOFMEMORY;
    return S_OK;
}

HRESULT storage_validate_child_path( const WCHAR *parent_path, HSTRING child, WCHAR **out_full )
{
    const WCHAR *raw;
    UINT32 len = 0;
    WCHAR *norm_rel, *joined, *p, *seg;
    size_t i, parent_len, rel_len;
    BOOL need_sep;

    *out_full = NULL;
    if (!parent_path || !parent_path[0])
        return E_INVALIDARG;

    if (FAILED(storage_hstring_get_buf( child, &raw, &len )) || !len)
        return E_INVALIDARG;

    /* Reject leading separator or drive colon or illegal chars */
    if (raw[0] == '\\' || raw[0] == '/')
        return E_INVALIDARG;

    for (i = 0; i < len; i++)
    {
        if (raw[i] == ':' || is_illegal_filename_char( raw[i] ))
            return E_INVALIDARG;
    }

    if (!(norm_rel = malloc( (len + 1) * sizeof(WCHAR) )))
        return E_OUTOFMEMORY;

    for (i = 0; i < len; i++)
        norm_rel[i] = (raw[i] == '/') ? '\\' : raw[i];
    norm_rel[len] = 0;

    /* Strip trailing backslash? Reject trailing slash or empty segments */
    if (len > 0 && norm_rel[len - 1] == '\\')
    {
        free( norm_rel );
        return E_INVALIDARG;
    }

    p = norm_rel;
    while (*p)
    {
        seg = p;
        while (*p && *p != '\\') p++;
        if (p == seg || is_dot_traversal_segment( seg, (size_t)(p - seg) ))
        {
            free( norm_rel );
            return E_INVALIDARG;
        }
        if (*p == '\\')
        {
            p++;
            if (!*p)
            {
                free( norm_rel );
                return E_INVALIDARG;
            }
        }
    }

    parent_len = wcslen( parent_path );
    rel_len = wcslen( norm_rel );
    need_sep = (parent_len > 0 && parent_path[parent_len - 1] != '\\');

    if (!(joined = malloc( (parent_len + (need_sep ? 1 : 0) + rel_len + 1) * sizeof(WCHAR) )))
    {
        free( norm_rel );
        return E_OUTOFMEMORY;
    }

    memcpy( joined, parent_path, parent_len * sizeof(WCHAR) );
    i = parent_len;
    if (need_sep) joined[i++] = '\\';
    memcpy( joined + i, norm_rel, (rel_len + 1) * sizeof(WCHAR) );
    free( norm_rel );

    *out_full = joined;
    return S_OK;
}

static WCHAR *get_final_path_by_handle_alloc( const WCHAR *path )
{
    HANDLE h;
    DWORD needed, res;
    WCHAR *buf;

    h = CreateFileW( path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL );
    if (h == INVALID_HANDLE_VALUE)
        return NULL;

    needed = GetFinalPathNameByHandleW( h, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS );
    if (!needed)
    {
        CloseHandle( h );
        return NULL;
    }

    if (!(buf = malloc( (needed + 2) * sizeof(WCHAR) )))
    {
        CloseHandle( h );
        return NULL;
    }

    res = GetFinalPathNameByHandleW( h, buf, needed + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS );
    CloseHandle( h );
    if (!res || res >= needed + 1)
    {
        free( buf );
        return NULL;
    }

    strip_trailing_backslash_inplace( buf );
    return buf;
}

static BOOL is_path_within_root( const WCHAR *root, const WCHAR *candidate )
{
    size_t rlen = wcslen( root ), clen = wcslen( candidate );

    if (!rlen || clen < rlen) return FALSE;
    if (CompareStringOrdinal( root, (int)rlen, candidate, (int)rlen, TRUE ) != CSTR_EQUAL)
        return FALSE;
    if (clen == rlen) return TRUE;
    if (root[rlen - 1] == '\\') return TRUE;
    return candidate[rlen] == '\\';
}

HRESULT storage_verify_final_path_within_root( const WCHAR *root_path, const WCHAR *candidate_path )
{
    WCHAR *final_root, *final_cand = NULL;
    BOOL inside;

    final_root = get_final_path_by_handle_alloc( root_path );
    if (!final_root) return E_ACCESSDENIED;

    if (GetFileAttributesW( candidate_path ) != INVALID_FILE_ATTRIBUTES)
    {
        final_cand = get_final_path_by_handle_alloc( candidate_path );
    }
    else
    {
        /* Candidate does not exist yet: walk up to nearest existing ancestor and verify confinement */
        WCHAR *anc = storage_strdup( candidate_path );
        if (!anc)
        {
            free( final_root );
            return E_OUTOFMEMORY;
        }
        while (anc[0])
        {
            WCHAR *sep = wcsrchr( anc, '\\' );
            if (!sep || sep == anc) break;
            if (sep == anc + 2 && iswalpha( anc[0] ) && anc[1] == ':')
            {
                sep[1] = 0;
                if (GetFileAttributesW( anc ) != INVALID_FILE_ATTRIBUTES)
                    final_cand = get_final_path_by_handle_alloc( anc );
                break;
            }
            *sep = 0;
            if (GetFileAttributesW( anc ) != INVALID_FILE_ATTRIBUTES)
            {
                final_cand = get_final_path_by_handle_alloc( anc );
                break;
            }
        }
        free( anc );
    }

    if (!final_cand)
    {
        free( final_root );
        return E_ACCESSDENIED;
    }

    inside = is_path_within_root( final_root, final_cand );
    free( final_cand );
    free( final_root );
    return inside ? S_OK : E_ACCESSDENIED;
}

/* ---- Clean-room Package Identity Resolution (live AppModel + WINE_APPX_MANIFEST fallback) ---- */

typedef LONG (WINAPI *pfn_GetCurrentPackagePath)( UINT32 *, PWSTR );
typedef LONG (WINAPI *pfn_GetCurrentPackageFamilyName)( UINT32 *, PWSTR );
typedef LONG (WINAPI *pfn_GetCurrentPackageId)( UINT32 *, BYTE * );
typedef LONG (WINAPI *pfn_GetCurrentPackageInfo)( UINT32, UINT32 *, BYTE *, UINT32 * );
typedef LONG (WINAPI *pfn_PackageFamilyNameFromId)( const PACKAGE_ID *, UINT32 *, PWSTR );

void storage_package_info_free( struct storage_package_info *info )
{
    if (!info) return;
    free( info->root_path );
    free( info->name );
    free( info->family_name );
    memset( info, 0, sizeof(*info) );
}

static WCHAR *read_file_text_wide_alloc( const WCHAR *path )
{
    HANDLE h;
    LARGE_INTEGER fsize;
    BYTE *raw;
    DWORD total = 0, got;
    WCHAR *out = NULL;
    size_t len;

    h = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (h == INVALID_HANDLE_VALUE) return NULL;

    if (!GetFileSizeEx( h, &fsize ) || fsize.QuadPart <= 0 || fsize.QuadPart > 4 * 1024 * 1024)
    {
        CloseHandle( h );
        return NULL;
    }

    len = (size_t)fsize.QuadPart;
    if (!(raw = malloc( len + 2 )))
    {
        CloseHandle( h );
        return NULL;
    }

    while (total < (DWORD)len)
    {
        if (!ReadFile( h, raw + total, (DWORD)len - total, &got, NULL ))
        {
            free( raw );
            CloseHandle( h );
            return NULL;
        }
        if (!got) break;
        total += got;
    }
    CloseHandle( h );

    if (total != (DWORD)len)
    {
        free( raw );
        return NULL;
    }

    if (len >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
    {
        size_t payload = len - 2;
        if (payload & 1) { free( raw ); return NULL; }
        if ((out = malloc( payload + sizeof(WCHAR) )))
        {
            memcpy( out, raw + 2, payload );
            out[payload / 2] = 0;
        }
    }
    else if (len >= 2 && raw[0] == 0xFE && raw[1] == 0xFF)
    {
        size_t payload = len - 2, i;
        if (payload & 1) { free( raw ); return NULL; }
        if ((out = malloc( payload + sizeof(WCHAR) )))
        {
            for (i = 0; i < payload / 2; i++)
                out[i] = ((WCHAR)raw[2 + i * 2] << 8) | raw[2 + i * 2 + 1];
            out[payload / 2] = 0;
        }
    }
    else
    {
        const char *src = (const char *)raw;
        size_t slen = len;
        int wlen;

        if (slen >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            src += 3;
            slen -= 3;
        }
        wlen = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, src, (int)slen, NULL, 0 );
        if (wlen > 0 && (out = malloc( (wlen + 1) * sizeof(WCHAR) )))
        {
            if (MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, src, (int)slen, out, wlen ) == wlen)
                out[wlen] = 0;
            else
            {
                free( out );
                out = NULL;
            }
        }
    }

    free( raw );
    return out;
}

static WCHAR *xml_unescape_dup( const WCHAR *src, size_t len )
{
    WCHAR *dst = malloc( (len + 1) * sizeof(WCHAR) );
    size_t i = 0, o = 0;

    if (!dst) return NULL;
    while (i < len)
    {
        if (src[i] == '&')
        {
            if (i + 4 <= len && !wcsncmp( src + i, L"&lt;", 4 )) { dst[o++] = '<'; i += 4; continue; }
            if (i + 4 <= len && !wcsncmp( src + i, L"&gt;", 4 )) { dst[o++] = '>'; i += 4; continue; }
            if (i + 5 <= len && !wcsncmp( src + i, L"&amp;", 5 )) { dst[o++] = '&'; i += 5; continue; }
            if (i + 6 <= len && !wcsncmp( src + i, L"&quot;", 6 )) { dst[o++] = '"'; i += 6; continue; }
            if (i + 6 <= len && !wcsncmp( src + i, L"&apos;", 6 )) { dst[o++] = '\''; i += 6; continue; }
        }
        dst[o++] = src[i++];
    }
    dst[o] = 0;
    return dst;
}

static BOOL parse_manifest_identity( const WCHAR *xml, WCHAR **out_name, WCHAR **out_publisher )
{
    const WCHAR *p = xml;

    *out_name = NULL;
    *out_publisher = NULL;

    while ((p = wcschr( p, '<' )))
    {
        const WCHAR *tag_end, *cur;
        p++;
        if (*p == '!' && p[1] == '-' && p[2] == '-')
        {
            p = wcsstr( p + 3, L"-->" );
            if (!p) return FALSE;
            p += 3;
            continue;
        }
        if (*p == '?' || *p == '/') continue;

        /* Skip optional namespace prefix */
        cur = p;
        while (*cur && !iswspace( *cur ) && *cur != '>' && *cur != '/') cur++;

        if ((size_t)(cur - p) == 8 && !wcsncmp( p, L"Identity", 8 ))
        {
            /* Find closing '>' while respecting quotes */
            WCHAR q = 0;
            tag_end = cur;
            while (*tag_end)
            {
                if (q)
                {
                    if (*tag_end == q) q = 0;
                }
                else
                {
                    if (*tag_end == '"' || *tag_end == '\'') q = *tag_end;
                    else if (*tag_end == '>') break;
                }
                tag_end++;
            }
            if (*tag_end != '>') return FALSE;

            /* Parse attributes inside [cur, tag_end) */
            while (cur < tag_end)
            {
                const WCHAR *aname, *aname_end, *aval, *aval_end;
                while (cur < tag_end && (iswspace( *cur ) || *cur == '/')) cur++;
                if (cur >= tag_end) break;
                aname = cur;
                while (cur < tag_end && !iswspace( *cur ) && *cur != '=' && *cur != '/') cur++;
                aname_end = cur;
                while (cur < tag_end && iswspace( *cur )) cur++;
                if (cur >= tag_end || *cur != '=') break;
                cur++;
                while (cur < tag_end && iswspace( *cur )) cur++;
                if (cur >= tag_end || (*cur != '"' && *cur != '\'')) break;
                q = *cur++;
                aval = cur;
                while (cur < tag_end && *cur != q) cur++;
                if (cur >= tag_end) break;
                aval_end = cur++;

                if ((size_t)(aname_end - aname) == 4 && !wcsncmp( aname, L"Name", 4 ))
                {
                    free( *out_name );
                    *out_name = xml_unescape_dup( aval, (size_t)(aval_end - aval) );
                }
                else if ((size_t)(aname_end - aname) == 9 && !wcsncmp( aname, L"Publisher", 9 ))
                {
                    free( *out_publisher );
                    *out_publisher = xml_unescape_dup( aval, (size_t)(aval_end - aval) );
                }
            }
            return (*out_name && (*out_name)[0] && *out_publisher && (*out_publisher)[0]);
        }
    }
    return FALSE;
}

HRESULT storage_get_package_info( struct storage_package_info *info )
{
    HMODULE hkb = GetModuleHandleW( L"kernelbase.dll" );
    pfn_GetCurrentPackagePath pGetPath;
    pfn_GetCurrentPackageFamilyName pGetPfn;
    pfn_GetCurrentPackageId pGetId;
    pfn_PackageFamilyNameFromId pPfnFromId;
    UINT32 len;
    LONG err;

    memset( info, 0, sizeof(*info) );
    if (!hkb) hkb = LoadLibraryW( L"kernelbase.dll" );

    pGetPath = hkb ? (pfn_GetCurrentPackagePath)GetProcAddress( hkb, "GetCurrentPackagePath" ) : NULL;
    pGetPfn = hkb ? (pfn_GetCurrentPackageFamilyName)GetProcAddress( hkb, "GetCurrentPackageFamilyName" ) : NULL;
    pGetId = hkb ? (pfn_GetCurrentPackageId)GetProcAddress( hkb, "GetCurrentPackageId" ) : NULL;
    pPfnFromId = hkb ? (pfn_PackageFamilyNameFromId)GetProcAddress( hkb, "PackageFamilyNameFromId" ) : NULL;

    /* 1. Try live AppModel runtime APIs */
    if (pGetPfn && pGetPath)
    {
        len = 0;
        err = pGetPfn( &len, NULL );
        if (err == ERROR_INSUFFICIENT_BUFFER && len > 0)
        {
            if (!(info->family_name = malloc( len * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
            if (pGetPfn( &len, info->family_name ) != ERROR_SUCCESS)
            {
                storage_package_info_free( info );
                return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
            }

            len = 0;
            err = pGetPath( &len, NULL );
            if (err == ERROR_INSUFFICIENT_BUFFER && len > 0)
            {
                if (!(info->root_path = malloc( len * sizeof(WCHAR) )))
                {
                    storage_package_info_free( info );
                    return E_OUTOFMEMORY;
                }
                if (pGetPath( &len, info->root_path ) != ERROR_SUCCESS)
                {
                    storage_package_info_free( info );
                    return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
                }
                strip_trailing_backslash_inplace( info->root_path );
            }

            if (pGetId)
            {
                len = 0;
                if (pGetId( &len, NULL ) == ERROR_INSUFFICIENT_BUFFER && len >= sizeof(PACKAGE_ID))
                {
                    BYTE *idbuf = malloc( len );
                    if (idbuf)
                    {
                        if (pGetId( &len, idbuf ) == ERROR_SUCCESS)
                        {
                            PACKAGE_ID *pid = (PACKAGE_ID *)idbuf;
                            if (pid->name) info->name = storage_strdup( pid->name );
                        }
                        free( idbuf );
                    }
                }
            }
            if (!info->name && info->family_name)
            {
                const WCHAR *us = wcsrchr( info->family_name, '_' );
                if (us && us > info->family_name)
                {
                    size_t nlen = (size_t)(us - info->family_name);
                    if ((info->name = malloc( (nlen + 1) * sizeof(WCHAR) )))
                    {
                        memcpy( info->name, info->family_name, nlen * sizeof(WCHAR) );
                        info->name[nlen] = 0;
                    }
                }
            }
            if (info->root_path && info->family_name && info->name)
                return S_OK;
            storage_package_info_free( info );
        }
    }

    /* 2. Clean-room WINE_APPX_MANIFEST fallback (for packaged testing before AppModel merges) */
    {
        DWORD elen = GetEnvironmentVariableW( L"WINE_APPX_MANIFEST", NULL, 0 );
        WCHAR *mpath, *xml, *pub = NULL, *slash, *full_root;
        PACKAGE_ID pid;
        UINT32 pfn_len = 0;
        DWORD flen;

        if (!elen) return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
        if (!(mpath = malloc( (elen + 1) * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
        if (!GetEnvironmentVariableW( L"WINE_APPX_MANIFEST", mpath, elen + 1 ))
        {
            free( mpath );
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
        }

        xml = read_file_text_wide_alloc( mpath );
        if (!xml)
        {
            free( mpath );
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
        }

        if (!parse_manifest_identity( xml, &info->name, &pub ))
        {
            free( xml );
            free( mpath );
            storage_package_info_free( info );
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
        }
        free( xml );

        memset( &pid, 0, sizeof(pid) );
        pid.name = info->name;
        pid.publisher = pub;

        if (pPfnFromId && pPfnFromId( &pid, &pfn_len, NULL ) == ERROR_INSUFFICIENT_BUFFER && pfn_len > 0)
        {
            if ((info->family_name = malloc( pfn_len * sizeof(WCHAR) )))
            {
                if (pPfnFromId( &pid, &pfn_len, info->family_name ) != ERROR_SUCCESS)
                {
                    free( info->family_name );
                    info->family_name = NULL;
                }
            }
        }
        free( pub );

        if (!info->family_name)
        {
            free( mpath );
            storage_package_info_free( info );
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
        }

        flen = GetFullPathNameW( mpath, 0, NULL, NULL );
        if (!flen || !(full_root = malloc( (flen + 2) * sizeof(WCHAR) )))
        {
            free( mpath );
            storage_package_info_free( info );
            return E_OUTOFMEMORY;
        }
        {
            DWORD res = GetFullPathNameW( mpath, flen + 1, full_root, NULL );
            if (!res || res >= flen + 1)
            {
                free( full_root );
                free( mpath );
                storage_package_info_free( info );
                return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
            }
        }
        free( mpath );

        slash = wcsrchr( full_root, '\\' );
        if (slash)
        {
            if (slash == full_root + 2 && full_root[1] == ':')
                slash[1] = 0;
            else
                *slash = 0;
        }
        strip_trailing_backslash_inplace( full_root );
        info->root_path = full_root;
        return S_OK;
    }
}

HRESULT storage_get_appdata_state_dir( const WCHAR *state_subdir, BOOL create_dir, WCHAR **out_path )
{
    struct storage_package_info pkg;
    PWSTR local_app_data = NULL;
    size_t needed;
    WCHAR *path;
    HRESULT hr;

    *out_path = NULL;
    if (FAILED(hr = storage_get_package_info( &pkg )))
        return hr;

    hr = SHGetKnownFolderPath( &FOLDERID_LocalAppData, KF_FLAG_CREATE, NULL, &local_app_data );
    if (FAILED(hr))
    {
        storage_package_info_free( &pkg );
        return hr;
    }

    needed = wcslen( local_app_data ) + wcslen( L"\\Packages\\" ) + wcslen( pkg.family_name ) +
             1 + wcslen( state_subdir ) + 1;
    if (!(path = malloc( needed * sizeof(WCHAR) )))
    {
        CoTaskMemFree( local_app_data );
        storage_package_info_free( &pkg );
        return E_OUTOFMEMORY;
    }

    swprintf( path, needed, L"%s\\Packages\\%s\\%s", local_app_data, pkg.family_name, state_subdir );
    CoTaskMemFree( local_app_data );
    storage_package_info_free( &pkg );

    if (create_dir)
    {
        if (FAILED(hr = storage_ensure_parent_dirs( path )))
        {
            free( path );
            return hr;
        }
        CreateDirectoryW( path, NULL );
    }

    *out_path = path;
    return S_OK;
}

static int hex_val( WCHAR c )
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Percent-decode a URI path into UTF-16LE (UTF-8 aware, rejects %00 embedded NUL) */
static HRESULT percent_decode_uri_path( const WCHAR *src, UINT32 src_len, WCHAR **out )
{
    BYTE *utf8;
    size_t cap = (size_t)src_len * 4 + 1, pos = 0;
    UINT32 i = 0;
    int wlen;
    WCHAR *res;

    *out = NULL;
    if (src_len > 0x10000000u) return E_INVALIDARG;
    if (!(utf8 = malloc( cap ))) return E_OUTOFMEMORY;

    while (i < src_len)
    {
        if (src[i] == '%')
        {
            int hi, lo;
            if (i + 2 >= src_len || (hi = hex_val( src[i + 1] )) < 0 || (lo = hex_val( src[i + 2] )) < 0)
            {
                free( utf8 );
                return E_INVALIDARG;
            }
            if (hi == 0 && lo == 0) /* Embedded NUL %00 */
            {
                free( utf8 );
                return E_INVALIDARG;
            }
            utf8[pos++] = (BYTE)((hi << 4) | lo);
            i += 3;
        }
        else
        {
            WCHAR wc = src[i++];
            char mb[4];
            int n;
            if (wc >= 0xD800 && wc <= 0xDBFF && i < src_len && src[i] >= 0xDC00 && src[i] <= 0xDFFF)
            {
                WCHAR pair[2] = { wc, src[i++] };
                n = WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS, pair, 2, mb, sizeof(mb), NULL, NULL );
            }
            else
            {
                n = WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS, &wc, 1, mb, sizeof(mb), NULL, NULL );
            }
            if (n <= 0)
            {
                free( utf8 );
                return E_INVALIDARG;
            }
            if (pos + (size_t)n >= cap)
            {
                BYTE *grown;
                cap = cap * 2 + (size_t)n;
                if (!(grown = realloc( utf8, cap )))
                {
                    free( utf8 );
                    return E_OUTOFMEMORY;
                }
                utf8 = grown;
            }
            memcpy( utf8 + pos, mb, (size_t)n );
            pos += (size_t)n;
        }
    }

    if (!pos)
    {
        free( utf8 );
        *out = storage_strdup( L"" );
        return *out ? S_OK : E_OUTOFMEMORY;
    }

    if (pos > (size_t)INT_MAX)
    {
        free( utf8 );
        return E_INVALIDARG;
    }
    wlen = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)utf8, (int)pos, NULL, 0 );
    if (wlen <= 0)
    {
        free( utf8 );
        return E_INVALIDARG;
    }
    if (!(res = malloc( (wlen + 1) * sizeof(WCHAR) )))
    {
        free( utf8 );
        return E_OUTOFMEMORY;
    }
    if (MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)utf8, (int)pos, res, wlen ) != wlen)
    {
        free( res );
        free( utf8 );
        return E_INVALIDARG;
    }
    res[wlen] = 0;
    free( utf8 );
    *out = res;
    return S_OK;
}

static BOOL raw_uri_has_dot_traversal( const WCHAR *raw_uri )
{
    const WCHAR *p, *path_end;
    WCHAR *decoded = NULL;
    const WCHAR *cur, *seg;
    BOOL bad = FALSE;

    if (!raw_uri) return FALSE;
    p = wcsstr( raw_uri, L"://" );
    if (!p) return FALSE;
    p += 3;
    while (*p && *p != '/' && *p != '\\' && *p != '?' && *p != '#') p++;
    if (*p != '/' && *p != '\\') return FALSE;

    path_end = p;
    while (*path_end && *path_end != '?' && *path_end != '#') path_end++;

    if (FAILED(percent_decode_uri_path( p, (UINT32)(path_end - p), &decoded )))
        return TRUE;

    cur = decoded;
    while (*cur)
    {
        while (*cur == '/' || *cur == '\\') cur++;
        if (!*cur) break;
        seg = cur;
        while (*cur && *cur != '/' && *cur != '\\') cur++;
        if (is_dot_traversal_segment( seg, (size_t)(cur - seg) ))
        {
            bad = TRUE;
            break;
        }
    }

    free( decoded );
    return bad;
}

#ifndef PACKAGE_FILTER_HEAD
#define PACKAGE_FILTER_HEAD 0x00000010
#endif
#ifndef PACKAGE_FILTER_DIRECT
#define PACKAGE_FILTER_DIRECT 0x00000020
#endif

static WCHAR *lookup_dependency_package_root( const WCHAR *authority )
{
    HMODULE hkb = GetModuleHandleW( L"kernelbase.dll" );
    pfn_GetCurrentPackageInfo pGetInfo;
    UINT32 buf_len = 0, count = 0, i;
    BYTE *buf;
    PACKAGE_INFO *pkgs;
    WCHAR *result = NULL;

    if (!hkb) return NULL;
    pGetInfo = (pfn_GetCurrentPackageInfo)GetProcAddress( hkb, "GetCurrentPackageInfo" );
    if (!pGetInfo) return NULL;

    if (pGetInfo( PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT, &buf_len, NULL, &count ) != ERROR_INSUFFICIENT_BUFFER || !buf_len)
        return NULL;

    if (!(buf = malloc( buf_len ))) return NULL;
    if (pGetInfo( PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT, &buf_len, buf, &count ) == ERROR_SUCCESS)
    {
        pkgs = (PACKAGE_INFO *)buf;
        for (i = 0; i < count; i++)
        {
            if (pkgs[i].packageId.name && pkgs[i].path &&
                CompareStringOrdinal( pkgs[i].packageId.name, -1, authority, -1, TRUE ) == CSTR_EQUAL)
            {
                result = storage_strdup( pkgs[i].path );
                if (result) strip_trailing_backslash_inplace( result );
                break;
            }
        }
    }
    free( buf );
    return result;
}

static WCHAR *find_qualified_appx_fallback( const WCHAR *candidate_path )
{
    const WCHAR *slash, *leaf, *dot;
    size_t dir_len, stem_len, ext_len, pat_len;
    WCHAR *pattern, *best = NULL;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH] = {0};
    size_t locale_len = 0, primary_len = 0;
    int best_score = 0;
    WIN32_FIND_DATAW fd;
    HANDLE hfind;

    slash = wcsrchr( candidate_path, '\\' );
    if (!slash) return NULL;
    dir_len = (size_t)(slash - candidate_path);
    leaf = slash + 1;
    dot = wcsrchr( leaf, '.' );
    if (!dot || dot == leaf) return NULL;

    stem_len = (size_t)(dot - leaf);
    ext_len = wcslen( dot );

    if (GetUserDefaultLocaleName( locale, ARRAY_SIZE(locale) ) > 0)
    {
        const WCHAR *dash = wcschr( locale, '-' );
        locale_len = wcslen( locale );
        primary_len = dash ? (size_t)(dash - locale) : locale_len;
    }

    /* Probe "<dir>\<stem>.*<ext>" for .scale-* or .language-* qualified assets */
    pat_len = dir_len + 1 + stem_len + 2 + ext_len + 1;
    if (!(pattern = malloc( pat_len * sizeof(WCHAR) ))) return NULL;
    swprintf( pattern, pat_len, L"%.*s\\%.*s.*%s", (int)dir_len, candidate_path, (int)stem_len, leaf, dot );

    hfind = FindFirstFileW( pattern, &fd );
    free( pattern );
    if (hfind == INVALID_HANDLE_VALUE) return NULL;

    do
    {
        const WCHAR *qual, *lang_tag = NULL;
        size_t fn_len = wcslen( fd.cFileName );
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (fn_len <= stem_len + ext_len + 1) continue;
        if (CompareStringOrdinal( fd.cFileName, (int)stem_len, leaf, (int)stem_len, TRUE ) != CSTR_EQUAL ||
            fd.cFileName[stem_len] != '.' ||
            CompareStringOrdinal( fd.cFileName + fn_len - ext_len, (int)ext_len, dot, (int)ext_len, TRUE ) != CSTR_EQUAL)
            continue;
        qual = fd.cFileName + stem_len + 1;
        if (!_wcsnicmp( qual, L"scale-", 6 ) || !_wcsnicmp( qual, L"language-", 9 ) ||
            !_wcsnicmp( qual, L"lang-", 5 ) || !_wcsnicmp( qual, L"theme-", 6 ) ||
            !_wcsnicmp( qual, L"contrast-", 9 ))
        {
            size_t full_len = dir_len + 1 + fn_len + 1;
            int score = 1;
            if (!_wcsnicmp( qual, L"scale-100", 9 ))
                score = 3;
            else if (!_wcsnicmp( qual, L"language-", 9 ))
                lang_tag = qual + 9;
            else if (!_wcsnicmp( qual, L"lang-", 5 ))
                lang_tag = qual + 5;

            if (lang_tag && locale_len)
            {
                size_t tag_len = (size_t)((fd.cFileName + fn_len - ext_len) - lang_tag);
                if (tag_len == locale_len && CompareStringOrdinal( lang_tag, (int)tag_len, locale, (int)locale_len, TRUE ) == CSTR_EQUAL)
                    score = 3;
                else if (tag_len >= primary_len &&
                         CompareStringOrdinal( lang_tag, (int)primary_len, locale, (int)primary_len, TRUE ) == CSTR_EQUAL &&
                         (tag_len == primary_len || lang_tag[primary_len] == '-'))
                    score = 2;
            }

            if (!best || score > best_score)
            {
                WCHAR *found = malloc( full_len * sizeof(WCHAR) );
                if (found)
                {
                    swprintf( found, full_len, L"%.*s\\%s", (int)dir_len, candidate_path, fd.cFileName );
                    free( best );
                    best = found;
                    best_score = score;
                    if (score >= 3) break;
                }
            }
        }
    } while (FindNextFileW( hfind, &fd ));

    FindClose( hfind );
    return best;
}

HRESULT storage_resolve_application_uri( IUriRuntimeClass *uri, WCHAR **out_path, BOOL *out_readonly )
{
    HSTRING hscheme = NULL, hhost = NULL, hpath = NULL, hraw = NULL;
    const WCHAR *scheme, *host, *upath, *raw_uri;
    UINT32 scheme_len = 0, host_len = 0, upath_len = 0, raw_len = 0;
    BOOL is_appx = FALSE, is_appdata = FALSE;
    struct storage_package_info pkg;
    WCHAR *decoded = NULL, *rel, *p, *seg;
    WCHAR *root_dir = NULL, *full_path = NULL;
    HRESULT hr;

    *out_path = NULL;
    if (out_readonly) *out_readonly = FALSE;
    if (!uri) return E_POINTER;

    if (FAILED(hr = IUriRuntimeClass_get_SchemeName( uri, &hscheme )))
        return hr;
    if (FAILED(storage_hstring_get_buf( hscheme, &scheme, &scheme_len )))
    {
        WindowsDeleteString( hscheme );
        return E_INVALIDARG;
    }

    if (CompareStringOrdinal( scheme, (int)scheme_len, L"ms-appx", 7, TRUE ) == CSTR_EQUAL)
        is_appx = TRUE;
    else if (CompareStringOrdinal( scheme, (int)scheme_len, L"ms-appdata", 10, TRUE ) == CSTR_EQUAL)
        is_appdata = TRUE;
    WindowsDeleteString( hscheme );

    if (!is_appx && !is_appdata)
        return E_INVALIDARG;

    /* Check raw URI for un-normalized dot-traversal segments before canonicalization */
    if (SUCCEEDED(IUriRuntimeClass_get_RawUri( uri, &hraw )) && hraw)
    {
        if (FAILED(storage_hstring_get_buf( hraw, &raw_uri, &raw_len )) || raw_uri_has_dot_traversal( raw_uri ))
        {
            WindowsDeleteString( hraw );
            return E_INVALIDARG;
        }
        WindowsDeleteString( hraw );
    }

    if (FAILED(hr = storage_get_package_info( &pkg )))
        return hr;

    if (FAILED(hr = IUriRuntimeClass_get_Host( uri, &hhost )) ||
        FAILED(hr = IUriRuntimeClass_get_Path( uri, &hpath )))
    {
        if (hhost) WindowsDeleteString( hhost );
        if (hpath) WindowsDeleteString( hpath );
        storage_package_info_free( &pkg );
        return hr;
    }

    if (FAILED(storage_hstring_get_buf( hhost, &host, &host_len )) ||
        FAILED(storage_hstring_get_buf( hpath, &upath, &upath_len )))
    {
        WindowsDeleteString( hhost );
        WindowsDeleteString( hpath );
        storage_package_info_free( &pkg );
        return E_INVALIDARG;
    }

    hr = percent_decode_uri_path( upath, upath_len, &decoded );
    WindowsDeleteString( hpath );
    if (FAILED(hr))
    {
        WindowsDeleteString( hhost );
        storage_package_info_free( &pkg );
        return hr;
    }

    /* Convert '/' to '\\' and strip leading '\\' */
    for (p = decoded; *p; p++)
    {
        if (*p == '/') *p = '\\';
        else if (*p == ':' || is_illegal_filename_char( *p ))
        {
            hr = E_INVALIDARG;
            goto fail;
        }
    }

    rel = decoded;
    while (*rel == '\\') rel++;
    if (!*rel)
    {
        hr = E_INVALIDARG;
        goto fail;
    }

    /* Reject dot traversal and empty segments */
    p = rel;
    while (*p)
    {
        seg = p;
        while (*p && *p != '\\') p++;
        if (p == seg || is_dot_traversal_segment( seg, (size_t)(p - seg) ))
        {
            hr = E_INVALIDARG;
            goto fail;
        }
        if (*p == '\\')
        {
            p++;
            if (!*p)
            {
                hr = E_INVALIDARG;
                goto fail;
            }
        }
    }

    if (is_appx)
    {
        if (host_len == 0 || CompareStringOrdinal( host, (int)host_len, pkg.name, -1, TRUE ) == CSTR_EQUAL)
        {
            root_dir = storage_strdup( pkg.root_path );
            if (!root_dir) { hr = E_OUTOFMEMORY; goto fail; }
        }
        else
        {
            root_dir = lookup_dependency_package_root( host );
            if (!root_dir)
            {
                hr = HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
                goto fail;
            }
        }

        {
            size_t rlen = wcslen( root_dir ), rellen = wcslen( rel );
            BOOL need_sep = (rlen > 0 && root_dir[rlen - 1] != '\\');
            if (!(full_path = malloc( (rlen + (need_sep ? 1 : 0) + rellen + 1) * sizeof(WCHAR) )))
            {
                hr = E_OUTOFMEMORY;
                goto fail;
            }
            swprintf( full_path, rlen + (need_sep ? 1 : 0) + rellen + 1, L"%s%s%s",
                    root_dir, need_sep ? L"\\" : L"", rel );
        }

        /* MRT scale/language fallback if literal asset is absent */
        if (GetFileAttributesW( full_path ) == INVALID_FILE_ATTRIBUTES)
        {
            WCHAR *fallback = find_qualified_appx_fallback( full_path );
            if (fallback)
            {
                free( full_path );
                full_path = fallback;
            }
        }

        if (FAILED(hr = storage_verify_final_path_within_root( root_dir, full_path )))
            goto fail;

        if (out_readonly) *out_readonly = TRUE;
    }
    else /* ms-appdata */
    {
        WCHAR *sep;
        const WCHAR *state_subdir = NULL;
        const WCHAR *sub_rel;

        if (host_len > 0 &&
            CompareStringOrdinal( host, (int)host_len, pkg.name, -1, TRUE ) != CSTR_EQUAL &&
            CompareStringOrdinal( host, (int)host_len, pkg.family_name, -1, TRUE ) != CSTR_EQUAL)
        {
            hr = E_INVALIDARG;
            goto fail;
        }

        sep = wcschr( rel, '\\' );
        if (!sep || !sep[1])
        {
            hr = E_INVALIDARG;
            goto fail;
        }
        *sep = 0;
        sub_rel = sep + 1;

        if (CompareStringOrdinal( rel, -1, L"local", -1, TRUE ) == CSTR_EQUAL)
            state_subdir = L"LocalState";
        else if (CompareStringOrdinal( rel, -1, L"roaming", -1, TRUE ) == CSTR_EQUAL)
            state_subdir = L"RoamingState";
        else if (CompareStringOrdinal( rel, -1, L"temp", -1, TRUE ) == CSTR_EQUAL)
            state_subdir = L"TempState";
        else if (CompareStringOrdinal( rel, -1, L"localcache", -1, TRUE ) == CSTR_EQUAL)
            state_subdir = L"LocalCache";
        else
        {
            hr = E_INVALIDARG;
            goto fail;
        }

        if (FAILED(hr = storage_get_appdata_state_dir( state_subdir, FALSE, &root_dir )))
            goto fail;

        {
            size_t rlen = wcslen( root_dir ), slen = wcslen( sub_rel );
            if (!(full_path = malloc( (rlen + 1 + slen + 1) * sizeof(WCHAR) )))
            {
                hr = E_OUTOFMEMORY;
                goto fail;
            }
            swprintf( full_path, rlen + 1 + slen + 1, L"%s\\%s", root_dir, sub_rel );
        }

        if (FAILED(hr = storage_verify_final_path_within_root( root_dir, full_path )))
            goto fail;

        if (out_readonly) *out_readonly = FALSE;
    }

    WindowsDeleteString( hhost );
    free( decoded );
    free( root_dir );
    storage_package_info_free( &pkg );
    *out_path = full_path;
    return S_OK;

fail:
    WindowsDeleteString( hhost );
    free( decoded );
    free( root_dir );
    free( full_path );
    storage_package_info_free( &pkg );
    return hr;
}

static BOOL looks_like_uri( const WCHAR *str, UINT32 len )
{
    UINT32 i;

    if (len < 4) return FALSE;
    if (PathIsURLW( str )) return TRUE;
    if (!iswalpha( str[0] )) return FALSE;
    for (i = 1; i < len; i++)
    {
        if (str[i] == ':')
            return (i >= 2 && i + 2 < len && str[i + 1] == '/' && str[i + 2] == '/');
        if (!iswalnum( str[i] ) && str[i] != '+' && str[i] != '-' && str[i] != '.')
            return FALSE;
    }
    return FALSE;
}

HRESULT storage_resolve_path_or_uri( HSTRING input, WCHAR **out_path, BOOL *out_readonly )
{
    const WCHAR *raw;
    UINT32 len = 0;
    HRESULT hr;

    *out_path = NULL;
    if (out_readonly) *out_readonly = FALSE;

    if (FAILED(storage_hstring_get_buf( input, &raw, &len )) || !len)
        return E_INVALIDARG;

    if (looks_like_uri( raw, len ))
    {
        HSTRING uri_class = NULL;
        IUriRuntimeClassFactory *uri_factory = NULL;
        IUriRuntimeClass *uri = NULL;

        if (FAILED(hr = WindowsCreateString( RuntimeClass_Windows_Foundation_Uri,
                wcslen( RuntimeClass_Windows_Foundation_Uri ), &uri_class )))
            return hr;
        hr = RoGetActivationFactory( uri_class, &IID_IUriRuntimeClassFactory, (void **)&uri_factory );
        WindowsDeleteString( uri_class );
        if (FAILED(hr)) return hr;

        hr = IUriRuntimeClassFactory_CreateUri( uri_factory, input, &uri );
        IUriRuntimeClassFactory_Release( uri_factory );
        if (FAILED(hr)) return E_INVALIDARG;

        hr = storage_resolve_application_uri( uri, out_path, out_readonly );
        IUriRuntimeClass_Release( uri );
        return hr;
    }

    return storage_validate_absolute_path( input, out_path );
}

HRESULT storage_ensure_parent_dirs( const WCHAR *full_path )
{
    WCHAR *copy, *p;
    size_t len;

    if (!full_path || !full_path[0]) return E_INVALIDARG;
    if (!(copy = storage_strdup( full_path ))) return E_OUTOFMEMORY;
    len = wcslen( copy );

    /* Skip drive prefix "C:\" or UNC "\\server\share\" */
    p = copy;
    if (len >= 3 && iswalpha( copy[0] ) && copy[1] == ':' && copy[2] == '\\')
        p = copy + 3;
    else if (len >= 7 && !wcsncmp( copy, L"\\\\?\\", 4 ) && iswalpha( copy[4] ) && copy[5] == ':' && copy[6] == '\\')
        p = copy + 7;
    else if (len >= 5 && copy[0] == '\\' && copy[1] == '\\')
    {
        p = wcschr( copy + 2, '\\' );
        if (p) p = wcschr( p + 1, '\\' );
        if (p) p++;
        else { free( copy ); return S_OK; }
    }

    while ((p = wcschr( p, '\\' )))
    {
        *p = 0;
        if (!CreateDirectoryW( copy, NULL ))
        {
            DWORD err = GetLastError();
            if (err != ERROR_ALREADY_EXISTS)
            {
                free( copy );
                return HRESULT_FROM_WIN32( err );
            }
        }
        *p = '\\';
        p++;
    }

    free( copy );
    return S_OK;
}

static HRESULT storage_delete_dir_recursive_depth( const WCHAR *dir_path, BOOL remove_root, UINT32 depth )
{
    size_t dlen = wcslen( dir_path );
    DWORD root_attrs;
    WCHAR *pattern;
    WIN32_FIND_DATAW fd;
    HANDLE hfind;
    HRESULT hr = S_OK;

    if (depth > 64) return HRESULT_FROM_WIN32( ERROR_BUFFER_OVERFLOW );

    root_attrs = GetFileAttributesW( dir_path );
    if (root_attrs == INVALID_FILE_ATTRIBUTES)
        return HRESULT_FROM_WIN32( GetLastError() );
    if (root_attrs & FILE_ATTRIBUTE_REPARSE_POINT)
    {
        if (remove_root && !RemoveDirectoryW( dir_path ))
            return HRESULT_FROM_WIN32( GetLastError() );
        return S_OK;
    }

    if (!(pattern = malloc( (dlen + 3) * sizeof(WCHAR) )))
        return E_OUTOFMEMORY;
    swprintf( pattern, dlen + 3, L"%s\\*", dir_path );

    hfind = FindFirstFileW( pattern, &fd );
    free( pattern );
    if (hfind == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)
            hr = HRESULT_FROM_WIN32( err );
    }
    else
    {
        do
        {
            WCHAR *child;
            size_t clen;

            if (!wcscmp( fd.cFileName, L"." ) || !wcscmp( fd.cFileName, L".." ))
                continue;

            clen = dlen + 1 + wcslen( fd.cFileName ) + 1;
            if (!(child = malloc( clen * sizeof(WCHAR) )))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            swprintf( child, clen, L"%s\\%s", dir_path, fd.cFileName );

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                {
                    if (!RemoveDirectoryW( child ))
                        hr = HRESULT_FROM_WIN32( GetLastError() );
                }
                else
                {
                    hr = storage_delete_dir_recursive_depth( child, TRUE, depth + 1 );
                }
            }
            else
            {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) &&
                    !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                    SetFileAttributesW( child, fd.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY );
                if (!DeleteFileW( child ))
                    hr = HRESULT_FROM_WIN32( GetLastError() );
            }
            free( child );
        } while (SUCCEEDED(hr) && FindNextFileW( hfind, &fd ));

        FindClose( hfind );
    }

    if (SUCCEEDED(hr) && remove_root)
    {
        if (!RemoveDirectoryW( dir_path ))
            hr = HRESULT_FROM_WIN32( GetLastError() );
    }
    return hr;
}

HRESULT storage_delete_dir_recursive( const WCHAR *dir_path, BOOL remove_root )
{
    return storage_delete_dir_recursive_depth( dir_path, remove_root, 0 );
}

HRESULT storage_generate_unique_path( const WCHAR *dir_path, const WCHAR *leaf_name, BOOL is_folder, WCHAR **out_path )
{
    size_t dlen = wcslen( dir_path ), llen = wcslen( leaf_name );
    BOOL need_sep = (dlen > 0 && dir_path[dlen - 1] != '\\');
    const WCHAR *dot = NULL, *ext = L"";
    size_t stem_len = llen;
    WCHAR *buf;
    size_t buf_cap;
    UINT32 n;

    *out_path = NULL;
    if (!is_folder)
    {
        dot = wcsrchr( leaf_name, '.' );
        if (dot && dot > leaf_name)
        {
            stem_len = (size_t)(dot - leaf_name);
            ext = dot;
        }
    }

    buf_cap = dlen + 1 + llen + 32;
    if (!(buf = malloc( buf_cap * sizeof(WCHAR) ))) return E_OUTOFMEMORY;

    swprintf( buf, buf_cap, L"%s%s%s", dir_path, need_sep ? L"\\" : L"", leaf_name );
    if (GetFileAttributesW( buf ) == INVALID_FILE_ATTRIBUTES)
    {
        *out_path = buf;
        return S_OK;
    }

    for (n = 2; n < 100000; n++)
    {
        swprintf( buf, buf_cap, L"%s%s%.*s (%u)%s", dir_path, need_sep ? L"\\" : L"",
                (int)stem_len, leaf_name, n, ext );
        if (GetFileAttributesW( buf ) == INVALID_FILE_ATTRIBUTES)
        {
            *out_path = buf;
            return S_OK;
        }
    }

    free( buf );
    return HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
}

WCHAR *storage_get_file_type_alloc( const WCHAR *name )
{
    const WCHAR *dot;
    WCHAR *res;
    size_t i, len;

    if (!name) return storage_strdup( L"" );
    dot = wcsrchr( name, '.' );
    if (!dot || !dot[1]) return storage_strdup( L"" );

    len = wcslen( dot );
    if (!(res = malloc( (len + 1) * sizeof(WCHAR) ))) return NULL;
    for (i = 0; i <= len; i++)
        res[i] = towlower( dot[i] );
    return res;
}

WCHAR *storage_get_display_name_alloc( const WCHAR *name, BOOL is_folder )
{
    const WCHAR *dot;
    size_t stem_len;
    WCHAR *res;

    if (!name) return storage_strdup( L"" );
    if (is_folder) return storage_strdup( name );

    dot = wcsrchr( name, '.' );
    if (!dot || dot == name) return storage_strdup( name );

    stem_len = (size_t)(dot - name);
    if (!(res = malloc( (stem_len + 1) * sizeof(WCHAR) ))) return NULL;
    memcpy( res, name, stem_len * sizeof(WCHAR) );
    res[stem_len] = 0;
    return res;
}

WCHAR *storage_get_content_type_alloc( const WCHAR *file_type )
{
    static const struct { const WCHAR *ext; const WCHAR *mime; } fallbacks[] =
    {
        { L".txt",  L"text/plain" },
        { L".json", L"application/json" },
        { L".xml",  L"text/xml" },
        { L".html", L"text/html" },
        { L".htm",  L"text/html" },
        { L".png",  L"image/png" },
        { L".jpg",  L"image/jpeg" },
        { L".jpeg", L"image/jpeg" },
        { L".gif",  L"image/gif" },
        { L".bmp",  L"image/bmp" },
        { L".svg",  L"image/svg+xml" },
        { L".mp3",  L"audio/mpeg" },
        { L".wav",  L"audio/wav" },
        { L".mp4",  L"video/mp4" },
        { L".pdf",  L"application/pdf" },
        { L".zip",  L"application/zip" },
    };
    HKEY hkey;
    DWORD type = 0, cb = 0;
    size_t i;

    if (!file_type || !file_type[0]) return storage_strdup( L"" );

    if (RegOpenKeyExW( HKEY_CLASSES_ROOT, file_type, 0, KEY_READ, &hkey ) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW( hkey, L"Content Type", NULL, &type, NULL, &cb ) == ERROR_SUCCESS &&
            type == REG_SZ && cb > 0 && cb <= 1024)
        {
            WCHAR *buf = malloc( cb + sizeof(WCHAR) );
            if (buf)
            {
                DWORD cb2 = cb;
                if (RegQueryValueExW( hkey, L"Content Type", NULL, &type, (BYTE *)buf, &cb2 ) == ERROR_SUCCESS &&
                    type == REG_SZ && cb2 <= cb)
                {
                    buf[cb2 / sizeof(WCHAR)] = 0;
                    RegCloseKey( hkey );
                    return buf;
                }
                free( buf );
            }
        }
        RegCloseKey( hkey );
    }

    for (i = 0; i < ARRAY_SIZE(fallbacks); i++)
    {
        if (!wcscmp( file_type, fallbacks[i].ext ))
            return storage_strdup( fallbacks[i].mime );
    }

    return storage_strdup( L"" );
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer;
    UINT32 len = 0;

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (FAILED(storage_hstring_get_buf( classid, &buffer, &len )) || !len)
        return E_INVALIDARG;

    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_StorageFile ))
        return IActivationFactory_QueryInterface( storage_file_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_StorageFolder ))
        return IActivationFactory_QueryInterface( storage_folder_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_FileIO ))
        return IActivationFactory_QueryInterface( fileio_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_PathIO ))
        return IActivationFactory_QueryInterface( pathio_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_KnownFolders ))
        return IActivationFactory_QueryInterface( known_folders_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_AppDataPaths ))
        return IActivationFactory_QueryInterface( app_data_paths_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_UserDataPaths ))
        return IActivationFactory_QueryInterface( user_data_paths_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_SystemDataPaths ))
        return IActivationFactory_QueryInterface( system_data_paths_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_Streams_FileRandomAccessStream ))
        return IActivationFactory_QueryInterface( file_random_access_stream_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_Streams_RandomAccessStreamReference ))
        return IActivationFactory_QueryInterface( random_access_stream_reference_factory, &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
