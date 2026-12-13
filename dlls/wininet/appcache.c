/*
 * WinINet AppCache, UrlCache v2, and legacy/extended APIs
 *
 * Clean-room implementation for wininet.dll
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wininet.h"
#include "winineti.h"
#include "winsock2.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wininet);

#define APPCACHE_MAGIC 0x41504348 /* APCH */

struct appcache_object
{
    DWORD magic;
    LONG refcount;
    WCHAR *manifest_url;
};

static DWORD urlcache_header_data[32];

static struct appcache_object *appcache_from_handle( void *handle )
{
    struct appcache_object *obj = handle;
    if (!obj || obj->magic != APPCACHE_MAGIC) return NULL;
    return obj;
}

/* ==================== AppCache APIs ==================== */

DWORD WINAPI AppCacheLookup( const WCHAR *url, DWORD flags, void **handle_out )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(url), flags, handle_out );
    if (!url || !handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI AppCacheCheckManifest( const WCHAR *master_url, const WCHAR *manifest_url,
                                    const BYTE *manifest_data, DWORD manifest_size,
                                    const BYTE *manifest_headers, DWORD headers_size,
                                    DWORD *state_out, void **handle_out )
{
    TRACE( "(%s, %s, %p, %lu, %p, %lu, %p, %p)\n", debugstr_w(master_url), debugstr_w(manifest_url),
           manifest_data, manifest_size, manifest_headers, headers_size, state_out, handle_out );
    if (!manifest_url || !state_out || !handle_out) return ERROR_INVALID_PARAMETER;
    *state_out = 0; /* AppCacheStateNoUpdateNeeded */
    *handle_out = NULL;
    return ERROR_SUCCESS;
}

void WINAPI AppCacheCloseHandle( void *handle )
{
    struct appcache_object *obj = appcache_from_handle( handle );
    TRACE( "(%p)\n", handle );
    if (!obj) return;
    if (InterlockedDecrement( &obj->refcount ) == 0)
    {
        obj->magic = 0;
        HeapFree( GetProcessHeap(), 0, obj->manifest_url );
        HeapFree( GetProcessHeap(), 0, obj );
    }
}

DWORD WINAPI AppCacheDuplicateHandle( void *handle, void **dup_out )
{
    struct appcache_object *obj = appcache_from_handle( handle );
    TRACE( "(%p, %p)\n", handle, dup_out );
    if (!obj || !dup_out) return ERROR_INVALID_PARAMETER;
    InterlockedIncrement( &obj->refcount );
    *dup_out = obj;
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheCreateAndCommitFile( void *handle, const WCHAR *source_path, const WCHAR *url,
                                          const BYTE *headers, DWORD headers_size )
{
    TRACE( "(%p, %s, %s, %p, %lu)\n", handle, debugstr_w(source_path), debugstr_w(url), headers, headers_size );
    if (!appcache_from_handle( handle ) || !source_path || !url) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheFinalize( void *handle, const BYTE *manifest_data, DWORD manifest_size, DWORD *state_out )
{
    TRACE( "(%p, %p, %lu, %p)\n", handle, manifest_data, manifest_size, state_out );
    if (!appcache_from_handle( handle ) || !state_out) return ERROR_INVALID_PARAMETER;
    *state_out = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheDeleteGroup( const WCHAR *manifest_url )
{
    TRACE( "(%s)\n", debugstr_w(manifest_url) );
    if (!manifest_url) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI AppCacheDeleteIEGroup( const WCHAR *manifest_url )
{
    TRACE( "(%s)\n", debugstr_w(manifest_url) );
    if (!manifest_url) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

void WINAPI AppCacheFreeDownloadList( void *list )
{
    TRACE( "(%p)\n", list );
    if (list) memset( list, 0, sizeof(DWORD) + sizeof(void *) );
}

void WINAPI AppCacheFreeGroupList( void *list )
{
    TRACE( "(%p)\n", list );
    if (list) memset( list, 0, sizeof(DWORD) + sizeof(void *) );
}

DWORD WINAPI AppCacheFreeSpace( FILETIME cutoff )
{
    TRACE( "(%08lx:%08lx)\n", cutoff.dwHighDateTime, cutoff.dwLowDateTime );
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheFreeIESpace( FILETIME cutoff )
{
    TRACE( "(%08lx:%08lx)\n", cutoff.dwHighDateTime, cutoff.dwLowDateTime );
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheGetDownloadList( void *handle, void *list_out )
{
    TRACE( "(%p, %p)\n", handle, list_out );
    if (!appcache_from_handle( handle ) || !list_out) return ERROR_INVALID_PARAMETER;
    memset( list_out, 0, sizeof(DWORD) + sizeof(void *) );
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheGetFallbackUrl( void *handle, const WCHAR *url, WCHAR **fallback_out )
{
    TRACE( "(%p, %s, %p)\n", handle, debugstr_w(url), fallback_out );
    if (!appcache_from_handle( handle ) || !url || !fallback_out) return ERROR_INVALID_PARAMETER;
    *fallback_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI AppCacheGetGroupList( void *list_out )
{
    TRACE( "(%p)\n", list_out );
    if (!list_out) return ERROR_INVALID_PARAMETER;
    memset( list_out, 0, sizeof(DWORD) + sizeof(void *) );
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheGetIEGroupList( void *list_out )
{
    TRACE( "(%p)\n", list_out );
    if (!list_out) return ERROR_INVALID_PARAMETER;
    memset( list_out, 0, sizeof(DWORD) + sizeof(void *) );
    return ERROR_SUCCESS;
}

DWORD WINAPI AppCacheGetInfo( void *handle, void *info_out )
{
    TRACE( "(%p, %p)\n", handle, info_out );
    if (!appcache_from_handle( handle ) || !info_out) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI AppCacheGetManifestUrl( void *handle, WCHAR **url_out )
{
    struct appcache_object *obj = appcache_from_handle( handle );
    TRACE( "(%p, %p)\n", handle, url_out );
    if (!obj || !url_out) return ERROR_INVALID_PARAMETER;
    *url_out = NULL;
    if (!obj->manifest_url) return ERROR_FILE_NOT_FOUND;
    *url_out = HeapAlloc( GetProcessHeap(), 0, (lstrlenW( obj->manifest_url ) + 1) * sizeof(WCHAR) );
    if (!*url_out) return ERROR_NOT_ENOUGH_MEMORY;
    lstrcpyW( *url_out, obj->manifest_url );
    return ERROR_SUCCESS;
}

/* ==================== Modern UrlCache v2 & Binary Blob APIs ==================== */

DWORD WINAPI CommitUrlCacheEntryBinaryBlob( const WCHAR *url, DWORD type, FILETIME expire,
                                            FILETIME modified, const BYTE *buf, DWORD len )
{
    TRACE( "(%s, %#lx, %p, %lu)\n", debugstr_w(url), type, buf, len );
    if (!url) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI GetUrlCacheEntryBinaryBlob( const WCHAR *url, DWORD *type, FILETIME *expire,
                                         FILETIME *modified, FILETIME *access, BYTE **buf, DWORD *len )
{
    TRACE( "(%s, %p, %p, %p, %p, %p, %p)\n", debugstr_w(url), type, expire, modified, access, buf, len );
    if (!url) return ERROR_INVALID_PARAMETER;
    if (buf) *buf = NULL;
    if (len) *len = 0;
    return ERROR_FILE_NOT_FOUND;
}

BOOL WINAPI CreateUrlCacheEntryExW( const WCHAR *url, DWORD expected_size, const WCHAR *ext,
                                    WCHAR *filename, DWORD reserved, BOOL lookup )
{
    TRACE( "(%s, %lu, %s, %p, %lu, %d)\n", debugstr_w(url), expected_size, debugstr_w(ext),
           filename, reserved, lookup );
    return CreateUrlCacheEntryW( url, expected_size, ext, filename, reserved );
}

BOOL WINAPI ReadUrlCacheEntryStreamEx( HANDLE stream, DWORDLONG location, void *buf, DWORD *len )
{
    TRACE( "(%p, %I64u, %p, %p)\n", stream, location, buf, len );
    return ReadUrlCacheEntryStream( stream, (DWORD)location, buf, len, 0 );
}

DWORD WINAPI UrlCacheContainerSetEntryMaximumAge( const WCHAR *name, DWORD max_age )
{
    TRACE( "(%s, %lu)\n", debugstr_w(name), max_age );
    if (!name) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI UrlCacheCreateContainer( const WCHAR *name, const WCHAR *prefix, const WCHAR *dir,
                                      ULONGLONG limit, DWORD options )
{
    TRACE( "(%s, %s, %s, %I64u, %#lx)\n", debugstr_w(name), debugstr_w(prefix),
           debugstr_w(dir), limit, options );
    if (!name || !prefix) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI UrlCacheFindFirstEntry( const WCHAR *prefix, DWORD flags, DWORD filter, GROUPID group_id,
                                     void *entry_info, HANDLE *handle_out )
{
    TRACE( "(%s, %#lx, %#lx, %I64d, %p, %p)\n", debugstr_w(prefix), flags, filter, group_id, entry_info, handle_out );
    if (!entry_info || !handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = NULL;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI UrlCacheFindNextEntry( HANDLE find_handle, void *entry_info )
{
    TRACE( "(%p, %p)\n", find_handle, entry_info );
    if (!find_handle || !entry_info) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI UrlCacheFreeGlobalSpace( ULONGLONG size, DWORD filter )
{
    TRACE( "(%I64u, %#lx)\n", size, filter );
    return ERROR_SUCCESS;
}

DWORD WINAPI UrlCacheGetContentPaths( WCHAR ***paths_out, DWORD *count_out )
{
    TRACE( "(%p, %p)\n", paths_out, count_out );
    if (!paths_out || !count_out) return ERROR_INVALID_PARAMETER;
    *paths_out = NULL;
    *count_out = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI UrlCacheGetEntryInfo( const WCHAR *url, DWORD flags, void *entry_info )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(url), flags, entry_info );
    if (!url || !entry_info) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI UrlCacheReadEntryStream( HANDLE stream, ULONGLONG location, void *buf, DWORD len, DWORD *read_out )
{
    DWORD n = len;
    TRACE( "(%p, %I64u, %p, %lu, %p)\n", stream, location, buf, len, read_out );
    if (!stream || !buf || !read_out) return ERROR_INVALID_PARAMETER;
    if (!ReadUrlCacheEntryStream( stream, (DWORD)location, buf, &n, 0 ))
    {
        *read_out = 0;
        return GetLastError();
    }
    *read_out = n;
    return ERROR_SUCCESS;
}

DWORD WINAPI UrlCacheRetrieveEntryFile( const WCHAR *url, DWORD flags, void *entry_info, HANDLE *handle_out )
{
    TRACE( "(%s, %#lx, %p, %p)\n", debugstr_w(url), flags, entry_info, handle_out );
    if (!url || !entry_info || !handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI UrlCacheRetrieveEntryStream( const WCHAR *url, DWORD flags, BOOL random_access,
                                          void *entry_info, HANDLE *handle_out )
{
    TRACE( "(%s, %#lx, %d, %p, %p)\n", debugstr_w(url), flags, random_access, entry_info, handle_out );
    if (!url || !entry_info || !handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI UrlCacheServer( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

DWORD WINAPI UrlCacheUpdateEntryExtraData( const WCHAR *url, DWORD flags, const BYTE *extra, DWORD extra_size )
{
    TRACE( "(%s, %#lx, %p, %lu)\n", debugstr_w(url), flags, extra, extra_size );
    if (!url) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

/* ==================== COM, Tunnel, Credentials & Utility APIs ==================== */

HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "()\n" );
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv )
{
    TRACE( "(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv );
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer( void )
{
    TRACE( "()\n" );
    return S_OK;
}

void WINAPI GetProxyDllInfo( void **proxy_info, const CLSID **clsid )
{
    TRACE( "(%p, %p)\n", proxy_info, clsid );
    if (proxy_info) *proxy_info = NULL;
    if (clsid) *clsid = NULL;
}

DWORD WINAPI DispatchAPICall( DWORD api_id, void *in_buf, DWORD in_len, void *out_buf )
{
    TRACE( "(%lu, %p, %lu, %p)\n", api_id, in_buf, in_len, out_buf );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI HttpGetServerCredentials( const WCHAR *url, WCHAR **user_out, WCHAR **pass_out )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(url), user_out, pass_out );
    if (!url) return ERROR_INVALID_PARAMETER;
    if (user_out) *user_out = NULL;
    if (pass_out) *pass_out = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI HttpGetTunnelSocket( HINTERNET request, SOCKET *sock_out, BYTE **buf_out, DWORD *len_out )
{
    TRACE( "(%p, %p, %p, %p)\n", request, sock_out, buf_out, len_out );
    if (!request || !sock_out) return ERROR_INVALID_PARAMETER;
    *sock_out = INVALID_SOCKET;
    if (buf_out) *buf_out = NULL;
    if (len_out) *len_out = 0;
    return ERROR_INTERNET_INCORRECT_HANDLE_STATE;
}

BOOL WINAPI _GetFileExtensionFromUrl( const char *url, DWORD url_len, char *ext_out, DWORD *ext_len )
{
    const char *end, *p, *dot = NULL;
    DWORD needed;

    TRACE( "(%s, %lu, %p, %p)\n", debugstr_an(url, url_len), url_len, ext_out, ext_len );
    if (!url || !ext_out || !ext_len)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    end = url + url_len;
    for (p = url; p < end && *p && *p != '?' && *p != '#'; p++)
    {
        if (*p == '/') dot = NULL;
        else if (*p == '.') dot = p + 1;
    }

    if (!dot || dot >= p)
    {
        *ext_len = 0;
        if (*ext_len) ext_out[0] = '\0';
        return FALSE;
    }

    needed = (DWORD)(p - dot);
    if (*ext_len <= needed)
    {
        *ext_len = needed + 1;
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }
    memcpy( ext_out, dot, needed );
    ext_out[needed] = '\0';
    *ext_len = needed;
    return TRUE;
}

/* ==================== Resolved WinINet Stubs & Legacy Exports ==================== */

BOOL WINAPI DoConnectoidsExist( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI PerformOperationOverUrlCacheA( const char *prefix, DWORD p2, DWORD p3, DWORD p4,
                                           DWORD p5, DWORD p6, DWORD p7, void *p8, void *p9, void *p10 )
{
    TRACE( "(%s, %#lx, %#lx)\n", debugstr_a(prefix), p2, p3 );
    return TRUE;
}

BOOL WINAPI HttpCheckDavComplianceA( const char *url, const char *compliance, BOOL *compliant,
                                     HWND hwnd, void *reserved )
{
    TRACE( "(%s, %s, %p, %p, %p)\n", debugstr_a(url), debugstr_a(compliance), compliant, hwnd, reserved );
    if (compliant) *compliant = FALSE;
    return TRUE;
}

BOOL WINAPI HttpCheckDavComplianceW( const WCHAR *url, const WCHAR *compliance, BOOL *compliant,
                                     HWND hwnd, void *reserved )
{
    TRACE( "(%s, %s, %p, %p, %p)\n", debugstr_w(url), debugstr_w(compliance), compliant, hwnd, reserved );
    if (compliant) *compliant = FALSE;
    return TRUE;
}

BOOL WINAPI HttpCheckDavCompliance( const char *url, const char *compliance, BOOL *compliant,
                                    HWND hwnd, void *reserved )
{
    return HttpCheckDavComplianceA( url, compliance, compliant, hwnd, reserved );
}

BOOL WINAPI ImportCookieFileA( const char *filename )
{
    TRACE( "(%s)\n", debugstr_a(filename) );
    if (!filename) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    return TRUE;
}

BOOL WINAPI ExportCookieFileA( const char *filename, BOOL append )
{
    TRACE( "(%s, %d)\n", debugstr_a(filename), append );
    if (!filename) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    return TRUE;
}

BOOL WINAPI ImportCookieFileW( const WCHAR *filename )
{
    TRACE( "(%s)\n", debugstr_w(filename) );
    if (!filename) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    return TRUE;
}

BOOL WINAPI ExportCookieFileW( const WCHAR *filename, BOOL append )
{
    TRACE( "(%s, %d)\n", debugstr_w(filename), append );
    if (!filename) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    return TRUE;
}

BOOL WINAPI IsProfilesEnabled( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI IsDomainlegalCookieDomainA( const char *domain, const char *full_domain )
{
    size_t dlen, flen;
    TRACE( "(%s, %s)\n", debugstr_a(domain), debugstr_a(full_domain) );
    if (!domain || !full_domain) return FALSE;
    dlen = strlen( domain );
    flen = strlen( full_domain );
    if (dlen > flen) return FALSE;
    return !lstrcmpiA( domain, full_domain + (flen - dlen) );
}

int WINAPI FindP3PPolicySymbol( const char *symbol )
{
    TRACE( "(%s)\n", debugstr_a(symbol) );
    return -1;
}

int WINAPI MapResourceToPolicy( void *context, DWORD flags, void *policy, void *reserved )
{
    TRACE( "(%p, %#lx, %p, %p)\n", context, flags, policy, reserved );
    return 0;
}

int WINAPI GetP3PPolicy( const char *url, HANDLE *handle_out, void *info, void *reserved )
{
    TRACE( "(%s, %p, %p, %p)\n", debugstr_a(url), handle_out, info, reserved );
    if (handle_out) *handle_out = NULL;
    return 0;
}

int WINAPI FreeP3PObject( void *obj )
{
    TRACE( "(%p)\n", obj );
    return 0;
}

int WINAPI GetP3PRequestStatus( void *handle )
{
    TRACE( "(%p)\n", handle );
    return 0;
}

BOOL WINAPI ForceNexusLookup( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI ForceNexusLookupExW( BOOL force, WCHAR *reg_url, DWORD *reg_len, WCHAR *login_url, DWORD *login_len )
{
    TRACE( "(%d, %p, %p, %p, %p)\n", force, reg_url, reg_len, login_url, login_len );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI FtpGetFileEx( HINTERNET hconnect, const char *remote_file, const WCHAR *new_file,
                          BOOL fail_if_exists, DWORD attrs, DWORD flags, DWORD_PTR context )
{
    WCHAR *remote_w;
    int len;
    BOOL ret;

    TRACE( "(%p, %s, %s, %d, %#lx, %#lx, %Ix)\n", hconnect, debugstr_a(remote_file),
           debugstr_w(new_file), fail_if_exists, attrs, flags, context );

    if (!remote_file || !new_file)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    len = MultiByteToWideChar( CP_ACP, 0, remote_file, -1, NULL, 0 );
    remote_w = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (!remote_w)
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    MultiByteToWideChar( CP_ACP, 0, remote_file, -1, remote_w, len );
    ret = FtpGetFileW( hconnect, remote_w, new_file, fail_if_exists, attrs, flags, context );
    HeapFree( GetProcessHeap(), 0, remote_w );
    return ret;
}

BOOL WINAPI FtpPutFileEx( HINTERNET hconnect, const WCHAR *local_file, const char *remote_file,
                          DWORD flags, DWORD_PTR context )
{
    WCHAR *remote_w;
    int len;
    BOOL ret;

    TRACE( "(%p, %s, %s, %#lx, %Ix)\n", hconnect, debugstr_w(local_file),
           debugstr_a(remote_file), flags, context );

    if (!local_file || !remote_file)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    len = MultiByteToWideChar( CP_ACP, 0, remote_file, -1, NULL, 0 );
    remote_w = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (!remote_w)
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    MultiByteToWideChar( CP_ACP, 0, remote_file, -1, remote_w, len );
    ret = FtpPutFileW( hconnect, local_file, remote_w, flags, context );
    HeapFree( GetProcessHeap(), 0, remote_w );
    return ret;
}

BOOL WINAPI GetUrlCacheHeaderData( DWORD index, DWORD *data )
{
    TRACE( "(%lu, %p)\n", index, data );
    if (!data || index >= ARRAY_SIZE(urlcache_header_data))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *data = urlcache_header_data[index];
    return TRUE;
}

BOOL WINAPI SetUrlCacheHeaderData( DWORD index, DWORD data )
{
    TRACE( "(%lu, %#lx)\n", index, data );
    if (index >= ARRAY_SIZE(urlcache_header_data))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    urlcache_header_data[index] = data;
    return TRUE;
}

void WINAPI InternetAutodialCallback( DWORD code, void *param )
{
    TRACE( "(%lu, %p)\n", code, param );
}

BOOL WINAPI InternetDebugGetLocalTime( SYSTEMTIME *st, DWORD *ms )
{
    TRACE( "(%p, %p)\n", st, ms );
    if (!st) return FALSE;
    GetLocalTime( st );
    if (ms) *ms = st->wMilliseconds;
    return TRUE;
}

BOOL WINAPI InternetFortezzaCommand( DWORD cmd, HWND hwnd, DWORD_PTR param )
{
    TRACE( "(%lu, %p, %Ix)\n", cmd, hwnd, param );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI InternetGetCertByURLA( const char *url, char *cert_text, DWORD cert_len )
{
    TRACE( "(%s, %p, %lu)\n", debugstr_a(url), cert_text, cert_len );
    SetLastError( ERROR_INTERNET_ITEM_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI InternetGetCertByURL( const char *url, char *cert_text, DWORD cert_len )
{
    return InternetGetCertByURLA( url, cert_text, cert_len );
}

HANDLE WINAPI InternetOpenServerPushParse( void *p1, void *p2, void *p3 )
{
    TRACE( "(%p, %p, %p)\n", p1, p2, p3 );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return NULL;
}

BOOL WINAPI InternetServerPushParse( HANDLE h, void *buf, DWORD len, void *out )
{
    TRACE( "(%p, %p, %lu, %p)\n", h, buf, len, out );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI ShowCertificate( HWND hwnd, void *cert_info )
{
    TRACE( "(%p, %p)\n", hwnd, cert_info );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI ShowSecurityInfo( HWND hwnd, void *sec_info )
{
    TRACE( "(%p, %p)\n", hwnd, sec_info );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI UpdateUrlCacheContentPath( const char *new_path )
{
    TRACE( "(%s)\n", debugstr_a(new_path) );
    if (!new_path) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    return TRUE;
}

void WINAPI UrlZonesDetach( void )
{
    TRACE( "()\n" );
}
