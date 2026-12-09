/*
 * PE-side XDG Desktop Portal integration for shell32
 *
 * Copyright 2026 Kombucha Contributors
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winreg.h"
#include "winnls.h"
#include "winternl.h"
#include "wine/debug.h"
#include "wine/portal.h"
#include "unixlib.h"

WINE_DEFAULT_DEBUG_CHANNEL(portal);

enum portal_feature
{
    PORTAL_FEATURE_OPEN_URI,
    PORTAL_FEATURE_FILE_CHOOSER,
};

static INIT_ONCE unixlib_init_once = INIT_ONCE_STATIC_INIT;
static BOOL unixlib_ready;

static BOOL CALLBACK init_unixlib_callback( INIT_ONCE *once, void *param, void **context )
{
    NTSTATUS status = __wine_init_unix_call();

    if (status)
        WARN( "failed to initialize shell32 unixlib: %#lx\n", status );
    else
        unixlib_ready = TRUE;

    return TRUE;
}

static BOOL ensure_unixlib(void)
{
    InitOnceExecuteOnce( &unixlib_init_once, init_unixlib_callback, NULL, NULL );
    return unixlib_ready;
}

static BOOL portal_is_enabled( enum portal_feature feature )
{
    WCHAR env[16];
    DWORD env_len, val, type, size;
    HKEY hkey;
    const WCHAR *feature_value;

    env_len = GetEnvironmentVariableW( L"WINE_XDG_PORTAL", env, ARRAY_SIZE(env) );
    if (env_len > 0 && env_len < ARRAY_SIZE(env))
    {
        if (!wcscmp( env, L"0" ) || !wcsicmp( env, L"false" ) || !wcsicmp( env, L"no" ))
            return FALSE;
        if (!wcscmp( env, L"1" ) || !wcsicmp( env, L"true" ) || !wcsicmp( env, L"yes" ))
            return TRUE;
    }

    /* @@ Wine registry key: HKCU\Software\Wine\Portal */
    if (!RegOpenKeyExW( HKEY_CURRENT_USER, L"Software\\Wine\\Portal", 0, KEY_QUERY_VALUE, &hkey ))
    {
        size = sizeof(val);
        if (!RegQueryValueExW( hkey, L"Enable", NULL, &type, (BYTE *)&val, &size ) &&
            type == REG_DWORD && !val)
        {
            RegCloseKey( hkey );
            return FALSE;
        }

        feature_value = (feature == PORTAL_FEATURE_OPEN_URI) ? L"EnableOpenURI" : L"EnableFileChooser";
        size = sizeof(val);
        if (!RegQueryValueExW( hkey, feature_value, NULL, &type, (BYTE *)&val, &size ) &&
            type == REG_DWORD && !val)
        {
            RegCloseKey( hkey );
            return FALSE;
        }

        RegCloseKey( hkey );
    }

    return TRUE;
}

static void get_parent_window_id( HWND hwnd, char *buf, size_t len )
{
    HWND root;
    HANDLE xid;

    buf[0] = '\0';
    if (!hwnd || !IsWindow( hwnd )) return;
    root = GetAncestor( hwnd, GA_ROOT );
    if (!root || root == GetDesktopWindow()) return;

    xid = GetPropW( root, L"__wine_x11_whole_window" );
    if (xid)
        snprintf( buf, len, "x11:%lx", (unsigned long)(ULONG_PTR)xid );
}

static WCHAR *resolve_full_dos_path( const WCHAR *dos_path )
{
    DWORD len, written;
    WCHAR *full;

    if (!dos_path || !dos_path[0]) return NULL;
    if (dos_path[0] == ':' && dos_path[1] == ':') return NULL;

    len = GetFullPathNameW( dos_path, 0, NULL, NULL );
    if (!len) return NULL;
    if (!(full = malloc( len * sizeof(WCHAR) ))) return NULL;
    written = GetFullPathNameW( dos_path, len, full, NULL );
    if (!written || written >= len)
    {
        free( full );
        return NULL;
    }
    return full;
}

static char *strdup_wu( const WCHAR *str )
{
    int len;
    char *ret;

    if (!str) return NULL;
    len = WideCharToMultiByte( CP_UTF8, 0, str, -1, NULL, 0, NULL, NULL );
    if (len <= 0) return NULL;
    if (!(ret = malloc( len ))) return NULL;
    if (!WideCharToMultiByte( CP_UTF8, 0, str, -1, ret, len, NULL, NULL ))
    {
        free( ret );
        return NULL;
    }
    return ret;
}

NTSTATUS CDECL __wine_portal_open_file( HWND hwnd, const WCHAR *dos_path, DWORD flags )
{
    struct portal_open_file_params params;
    char parent_window[64];
    WCHAR *full_path;
    NTSTATUS status;

    TRACE( "(%p, %s, %#lx)\n", hwnd, debugstr_w(dos_path), flags );

    if (!dos_path || !dos_path[0]) return STATUS_INVALID_PARAMETER;
    if (!portal_is_enabled( PORTAL_FEATURE_OPEN_URI )) return STATUS_NOT_SUPPORTED;
    if (!ensure_unixlib()) return STATUS_NOT_SUPPORTED;

    full_path = resolve_full_dos_path( dos_path );
    if (!full_path) return STATUS_OBJECT_NAME_NOT_FOUND;

    get_parent_window_id( hwnd, parent_window, sizeof(parent_window) );

    params.parent_window = parent_window;
    params.dos_path = full_path;
    params.flags = flags;

    status = SHELL32_CALL( portal_open_file, &params );
    free( full_path );
    return status;
}

NTSTATUS CDECL __wine_portal_open_directory( HWND hwnd, const WCHAR *dos_path )
{
    struct portal_open_directory_params params;
    char parent_window[64];
    WCHAR *full_path;
    NTSTATUS status;

    TRACE( "(%p, %s)\n", hwnd, debugstr_w(dos_path) );

    if (!dos_path || !dos_path[0]) return STATUS_INVALID_PARAMETER;
    if (!portal_is_enabled( PORTAL_FEATURE_OPEN_URI )) return STATUS_NOT_SUPPORTED;
    if (!ensure_unixlib()) return STATUS_NOT_SUPPORTED;

    full_path = resolve_full_dos_path( dos_path );
    if (!full_path) return STATUS_OBJECT_NAME_NOT_FOUND;

    get_parent_window_id( hwnd, parent_window, sizeof(parent_window) );

    params.parent_window = parent_window;
    params.dos_path = full_path;

    status = SHELL32_CALL( portal_open_directory, &params );
    free( full_path );
    return status;
}

NTSTATUS CDECL __wine_portal_open_uri( HWND hwnd, const WCHAR *uri )
{
    struct portal_open_uri_params params;
    char parent_window[64];
    char *uri_utf8;
    NTSTATUS status;

    TRACE( "(%p, %s)\n", hwnd, debugstr_w(uri) );

    if (!uri || !uri[0]) return STATUS_INVALID_PARAMETER;
    if (!portal_is_enabled( PORTAL_FEATURE_OPEN_URI )) return STATUS_NOT_SUPPORTED;
    if (!ensure_unixlib()) return STATUS_NOT_SUPPORTED;

    uri_utf8 = strdup_wu( uri );
    if (!uri_utf8) return STATUS_NO_MEMORY;

    get_parent_window_id( hwnd, parent_window, sizeof(parent_window) );

    params.parent_window = parent_window;
    params.uri = uri_utf8;

    status = SHELL32_CALL( portal_open_uri, &params );
    free( uri_utf8 );
    return status;
}

NTSTATUS CDECL __wine_portal_file_chooser( struct wine_portal_file_chooser_args *args )
{
    TRACE( "(%p)\n", args );
    return STATUS_NOT_SUPPORTED;
}
