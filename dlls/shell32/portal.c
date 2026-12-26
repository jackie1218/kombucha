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
static LONG64 next_cancel_cookie;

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
    if (!IsWindowVisible( root ) || IsIconic( root )) return;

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

static BOOL is_blank_str( const char *str )
{
    if (!str) return TRUE;
    while (*str == ' ' || *str == '\t' || *str == '\r' || *str == '\n') str++;
    return !*str;
}

static const char *default_chooser_title( DWORD flags )
{
    if (flags & WINE_PORTAL_CHOOSER_DIRECTORY) return "Select Folder";
    if (flags & WINE_PORTAL_CHOOSER_SAVE) return "Save File";
    return "Open File";
}

static BOOL format_portal_accept_label( const WCHAR *label, char **out_utf8 )
{
    char *raw, *out, *dst;
    const char *src;

    *out_utf8 = NULL;
    if (!label || !label[0]) return TRUE;

    raw = strdup_wu( label );
    if (!raw) return FALSE;
    if (is_blank_str( raw ))
    {
        free( raw );
        return TRUE;
    }

    out = malloc( strlen( raw ) * 2 + 1 );
    if (!out)
    {
        free( raw );
        return FALSE;
    }

    src = raw;
    dst = out;
    while (*src)
    {
        if (src[0] == '&')
        {
            if (src[1] == '&')
            {
                *dst++ = '&';
                src += 2;
            }
            else if (src[1])
            {
                *dst++ = '_';
                src++;
            }
            else
            {
                src++;
            }
        }
        else if (src[0] == '_')
        {
            *dst++ = '_';
            *dst++ = '_';
            src++;
        }
        else
        {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
    free( raw );

    if (is_blank_str( out ))
    {
        free( out );
        return TRUE;
    }

    *out_utf8 = out;
    return TRUE;
}

static BOOL blob_append( char **buf, UINT32 *len, UINT32 *cap, const char *data, UINT32 size )
{
    if (*len + size > *cap)
    {
        UINT32 new_cap = *cap ? *cap * 2 : 256;
        char *tmp;
        while (new_cap < *len + size) new_cap *= 2;
        tmp = realloc( *buf, new_cap );
        if (!tmp) return FALSE;
        *buf = tmp;
        *cap = new_cap;
    }
    memcpy( *buf + *len, data, size );
    *len += size;
    return TRUE;
}

static BOOL serialize_filters( const struct wine_portal_filter *filters, UINT count,
                               char **out_blob, UINT32 *out_size )
{
    char *blob = NULL;
    UINT32 len = 0, cap = 0;
    UINT i;
    static const char nul = '\0';

    *out_blob = NULL;
    *out_size = 0;
    if (!filters || !count) return TRUE;

    for (i = 0; i < count; i++)
    {
        char *name_utf8 = strdup_wu( filters[i].name ? filters[i].name : L"" );
        char *spec_utf8 = strdup_wu( filters[i].spec ? filters[i].spec : L"*" );
        const char *display_name;
        char *p;
        BOOL added_pat = FALSE;

        if (!name_utf8 || !spec_utf8)
        {
            free( name_utf8 );
            free( spec_utf8 );
            free( blob );
            return FALSE;
        }

        display_name = !is_blank_str( name_utf8 ) ? name_utf8
                     : (!is_blank_str( spec_utf8 ) ? spec_utf8 : "*");
        if (!blob_append( &blob, &len, &cap, display_name, (UINT32)strlen(display_name) + 1 ))
        {
            free( name_utf8 );
            free( spec_utf8 );
            free( blob );
            return FALSE;
        }

        p = spec_utf8;
        while (*p)
        {
            char *semi = strchr( p, ';' );
            char *tok_start, *tok_end;
            if (semi) *semi = '\0';

            tok_start = p;
            while (*tok_start == ' ' || *tok_start == '\t') tok_start++;
            tok_end = tok_start + strlen( tok_start );
            while (tok_end > tok_start && (tok_end[-1] == ' ' || tok_end[-1] == '\t')) tok_end--;
            *tok_end = '\0';

            if (*tok_start)
            {
                if (!blob_append( &blob, &len, &cap, tok_start, (UINT32)(tok_end - tok_start) + 1 ))
                {
                    free( name_utf8 );
                    free( spec_utf8 );
                    free( blob );
                    return FALSE;
                }
                added_pat = TRUE;
            }

            if (!semi) break;
            p = semi + 1;
        }

        if (!added_pat)
        {
            if (!blob_append( &blob, &len, &cap, "*", 2 ))
            {
                free( name_utf8 );
                free( spec_utf8 );
                free( blob );
                return FALSE;
            }
        }

        if (!blob_append( &blob, &len, &cap, &nul, 1 ))
        {
            free( name_utf8 );
            free( spec_utf8 );
            free( blob );
            return FALSE;
        }

        free( name_utf8 );
        free( spec_utf8 );
    }

    if (!blob_append( &blob, &len, &cap, &nul, 1 ))
    {
        free( blob );
        return FALSE;
    }

    *out_blob = blob;
    *out_size = len;
    return TRUE;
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

struct file_chooser_thread_ctx
{
    struct portal_file_chooser_params params;
    NTSTATUS status;
};

static DWORD WINAPI file_chooser_thread_proc( void *arg )
{
    struct file_chooser_thread_ctx *ctx = arg;

    ctx->status = SHELL32_CALL( portal_file_chooser, &ctx->params );
    return 0;
}

NTSTATUS CDECL __wine_portal_file_chooser( struct wine_portal_file_chooser_args *args )
{
    struct file_chooser_thread_ctx ctx;
    char parent_window[64];
    char *title_utf8 = NULL, *accept_utf8 = NULL, *init_name_utf8 = NULL;
    WCHAR *init_folder = NULL, *init_file = NULL;
    char *filters_blob = NULL;
    UINT32 filters_blob_size = 0;
    WCHAR *results_buf = NULL;
    UINT32 results_len = 32768;
    UINT32 result_count = 0;
    UINT64 cancel_cookie;
    HANDLE thread;
    HWND owner_root = NULL;
    BOOL valid_owner = FALSE, was_enabled = FALSE;
    BOOL is_dir;
    NTSTATUS status;

    TRACE( "(%p)\n", args );

    if (!args) return STATUS_INVALID_PARAMETER;
    args->results = NULL;
    args->result_count = 0;

    if (!portal_is_enabled( PORTAL_FEATURE_FILE_CHOOSER ))
    {
        WARN( "XDG Desktop Portal file chooser is disabled by configuration\n" );
        return STATUS_NOT_SUPPORTED;
    }
    if (!ensure_unixlib())
    {
        WARN( "shell32 unixlib is unavailable; cannot invoke XDG Desktop Portal\n" );
        return STATUS_NOT_SUPPORTED;
    }

    is_dir = !!(args->flags & WINE_PORTAL_CHOOSER_DIRECTORY);
    if (!is_dir && !serialize_filters( args->filters, args->filter_count, &filters_blob, &filters_blob_size ))
        return STATUS_NO_MEMORY;

    if (args->title && args->title[0] && !(title_utf8 = strdup_wu( args->title )))
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }
    if (!format_portal_accept_label( args->accept_label, &accept_utf8 ))
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }
    if (args->initial_name && args->initial_name[0] && !(init_name_utf8 = strdup_wu( args->initial_name )))
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }
    if (args->initial_folder && args->initial_folder[0])
        init_folder = resolve_full_dos_path( args->initial_folder );
    if (args->initial_file && args->initial_file[0])
        init_file = resolve_full_dos_path( args->initial_file );

    results_buf = HeapAlloc( GetProcessHeap(), 0, results_len * sizeof(WCHAR) );
    if (!results_buf)
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    get_parent_window_id( args->hwnd_owner, parent_window, sizeof(parent_window) );
    cancel_cookie = (UINT64)InterlockedIncrement64( &next_cancel_cookie );

    memset( &ctx, 0, sizeof(ctx) );
    ctx.params.cancel_cookie = cancel_cookie;
    ctx.params.parent_window = parent_window;
    ctx.params.title = !is_blank_str( title_utf8 ) ? title_utf8 : default_chooser_title( args->flags );
    ctx.params.accept_label = accept_utf8;
    ctx.params.initial_folder = init_folder;
    ctx.params.initial_name = init_name_utf8;
    ctx.params.initial_file = init_file;
    ctx.params.filters_blob = filters_blob;
    ctx.params.filters_blob_size = filters_blob_size;
    ctx.params.current_filter = (!is_dir && args->filter_count > 0 && args->current_filter < args->filter_count)
                                ? args->current_filter : ~0u;
    ctx.params.flags = args->flags;
    ctx.params.results_buf = results_buf;
    ctx.params.results_len = &results_len;
    ctx.params.result_count = &result_count;
    ctx.status = STATUS_UNSUCCESSFUL;

    if (args->hwnd_owner && IsWindow( args->hwnd_owner ))
    {
        owner_root = GetAncestor( args->hwnd_owner, GA_ROOT );
        if (!owner_root) owner_root = args->hwnd_owner;
        if (owner_root != GetDesktopWindow() && IsWindow( owner_root ))
            valid_owner = TRUE;
    }
    if (valid_owner && (args->flags & WINE_PORTAL_CHOOSER_MODAL))
    {
        was_enabled = IsWindowEnabled( owner_root );
        if (was_enabled) EnableWindow( owner_root, FALSE );
    }

    thread = CreateThread( NULL, 0, file_chooser_thread_proc, &ctx, 0, NULL );
    if (thread)
    {
        BOOL cancel_sent = FALSE;
        BOOL got_quit = FALSE;
        WPARAM quit_wparam = 0;

        for (;;)
        {
            DWORD wait = MsgWaitForMultipleObjects( 1, &thread, FALSE,
                                                    cancel_sent ? 50 : INFINITE, QS_ALLINPUT );
            if (wait == WAIT_OBJECT_0) break;
            if (wait == WAIT_TIMEOUT)
            {
                if (cancel_sent)
                {
                    struct portal_cancel_params cp = { cancel_cookie };
                    SHELL32_CALL( portal_cancel, &cp );
                }
                continue;
            }
            if (wait == WAIT_OBJECT_0 + 1)
            {
                MSG msg;
                while (PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE ))
                {
                    if (msg.message == WM_QUIT)
                    {
                        got_quit = TRUE;
                        quit_wparam = msg.wParam;
                        if (!cancel_sent)
                        {
                            struct portal_cancel_params cp = { cancel_cookie };
                            SHELL32_CALL( portal_cancel, &cp );
                            cancel_sent = TRUE;
                        }
                        break;
                    }
                    TranslateMessage( &msg );
                    DispatchMessageW( &msg );
                }
                if (valid_owner && (!IsWindow( owner_root ) || !IsWindow( args->hwnd_owner )) && !cancel_sent)
                {
                    struct portal_cancel_params cp = { cancel_cookie };
                    SHELL32_CALL( portal_cancel, &cp );
                    cancel_sent = TRUE;
                }
            }
            else
            {
                WaitForSingleObject( thread, INFINITE );
                break;
            }
        }
        CloseHandle( thread );
        if (got_quit) PostQuitMessage( (int)quit_wparam );
    }
    else
    {
        ctx.status = SHELL32_CALL( portal_file_chooser, &ctx.params );
    }

    if (was_enabled && IsWindow( owner_root ))
    {
        EnableWindow( owner_root, TRUE );
        SetForegroundWindow( owner_root );
    }

    status = ctx.status;

    if (status == STATUS_BUFFER_TOO_SMALL && results_len > 0)
    {
        struct portal_fetch_results_params fetch_params;
        WCHAR *big_buf;

        HeapFree( GetProcessHeap(), 0, results_buf );
        results_buf = NULL;

        big_buf = HeapAlloc( GetProcessHeap(), 0, results_len * sizeof(WCHAR) );
        fetch_params.cancel_cookie = cancel_cookie;
        fetch_params.results_buf = big_buf;
        fetch_params.results_len = &results_len;
        fetch_params.result_count = &result_count;

        status = SHELL32_CALL( portal_fetch_results, &fetch_params );
        if (big_buf && status == STATUS_SUCCESS)
            results_buf = big_buf;
        else
        {
            if (big_buf) HeapFree( GetProcessHeap(), 0, big_buf );
            if (!big_buf) status = STATUS_NO_MEMORY;
        }
    }

    if (status == STATUS_SUCCESS)
    {
        args->results = results_buf;
        args->result_count = result_count;
        results_buf = NULL;
        if (args->filter_count > 0 && ctx.params.current_filter < args->filter_count)
            args->current_filter = ctx.params.current_filter;
    }

cleanup:
    if (results_buf) HeapFree( GetProcessHeap(), 0, results_buf );
    free( filters_blob );
    free( init_file );
    free( init_folder );
    free( init_name_utf8 );
    free( accept_utf8 );
    free( title_utf8 );
    return status;
}
