/*
 * XDG Desktop Portal Unix library for shell32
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

#if 0
#pragma makedep unix
#endif

#include "config.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef SONAME_LIBDBUS_1
#include <dbus/dbus.h>
#endif

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winternl.h"
#include "wine/debug.h"
#include "wine/portal.h"
#include "unixlib.h"

WINE_DEFAULT_DEBUG_CHANNEL(portal);

#ifdef SONAME_LIBDBUS_1

#define PORTAL_BUS_NAME          "org.freedesktop.portal.Desktop"
#define PORTAL_OBJECT_PATH       "/org/freedesktop/portal/desktop"
#define PORTAL_OPEN_URI_IFACE    "org.freedesktop.portal.OpenURI"
#define PORTAL_FILE_CHOOSER_IFACE "org.freedesktop.portal.FileChooser"
#define PORTAL_REQUEST_IFACE     "org.freedesktop.portal.Request"
#define PORTAL_OPEN_URI_TIMEOUT_MS 30000

#define DBUS_FUNCS \
    DO_FUNC(dbus_bus_add_match); \
    DO_FUNC(dbus_bus_get_private); \
    DO_FUNC(dbus_bus_get_unique_name); \
    DO_FUNC(dbus_bus_remove_match); \
    DO_FUNC(dbus_connection_can_send_type); \
    DO_FUNC(dbus_connection_close); \
    DO_FUNC(dbus_connection_flush); \
    DO_FUNC(dbus_connection_get_is_connected); \
    DO_FUNC(dbus_connection_pop_message); \
    DO_FUNC(dbus_connection_read_write); \
    DO_FUNC(dbus_connection_send); \
    DO_FUNC(dbus_connection_send_with_reply_and_block); \
    DO_FUNC(dbus_connection_set_exit_on_disconnect); \
    DO_FUNC(dbus_connection_unref); \
    DO_FUNC(dbus_error_free); \
    DO_FUNC(dbus_error_init); \
    DO_FUNC(dbus_error_is_set); \
    DO_FUNC(dbus_message_get_args); \
    DO_FUNC(dbus_message_get_path); \
    DO_FUNC(dbus_message_is_signal); \
    DO_FUNC(dbus_message_iter_abandon_container_if_open); \
    DO_FUNC(dbus_message_iter_append_basic); \
    DO_FUNC(dbus_message_iter_append_fixed_array); \
    DO_FUNC(dbus_message_iter_close_container); \
    DO_FUNC(dbus_message_iter_get_arg_type); \
    DO_FUNC(dbus_message_iter_get_basic); \
    DO_FUNC(dbus_message_iter_init); \
    DO_FUNC(dbus_message_iter_init_append); \
    DO_FUNC(dbus_message_iter_next); \
    DO_FUNC(dbus_message_iter_open_container); \
    DO_FUNC(dbus_message_iter_recurse); \
    DO_FUNC(dbus_message_new_method_call); \
    DO_FUNC(dbus_message_unref); \
    DO_FUNC(dbus_threads_init_default)

#define DO_FUNC(f) static typeof(f) *p_##f
DBUS_FUNCS;
#undef DO_FUNC

static pthread_once_t dbus_init_once = PTHREAD_ONCE_INIT;
static BOOL dbus_available;
static unsigned int token_seq;

static void load_dbus_functions(void)
{
    void *handle;

    handle = dlopen( SONAME_LIBDBUS_1, RTLD_NOW );
    if (!handle)
    {
        WARN( "failed to load %s: %s\n", SONAME_LIBDBUS_1, dlerror() );
        return;
    }

#define DO_FUNC(f) \
    if (!(p_##f = dlsym( handle, #f ))) \
    { \
        WARN( "failed to load symbol %s: %s\n", #f, dlerror() ); \
        dlclose( handle ); \
        return; \
    }
    DBUS_FUNCS;
#undef DO_FUNC

    p_dbus_threads_init_default();
    dbus_available = TRUE;
}

static BOOL ensure_dbus_loaded(void)
{
    pthread_once( &dbus_init_once, load_dbus_functions );
    return dbus_available;
}

static BOOL session_bus_exists(void)
{
    const char *addr;
    const char *runtime_dir;
    char bus_path[512];
    int len;

    addr = getenv( "DBUS_SESSION_BUS_ADDRESS" );
    if (addr && addr[0]) return TRUE;

    runtime_dir = getenv( "XDG_RUNTIME_DIR" );
    if (runtime_dir && runtime_dir[0])
    {
        len = snprintf( bus_path, sizeof(bus_path), "%s/bus", runtime_dir );
        if (len > 0 && (size_t)len < sizeof(bus_path) && access( bus_path, F_OK ) == 0)
            return TRUE;
    }

    return FALSE;
}

static DBusConnection *open_session_bus(void)
{
    DBusConnection *conn;
    DBusError error;

    if (!ensure_dbus_loaded()) return NULL;
    if (!session_bus_exists())
    {
        TRACE( "no D-Bus session bus available\n" );
        return NULL;
    }

    p_dbus_error_init( &error );
    conn = p_dbus_bus_get_private( DBUS_BUS_SESSION, &error );
    if (!conn)
    {
        WARN( "failed to connect to session bus: %s\n", error.message ? error.message : "(unknown)" );
        p_dbus_error_free( &error );
        return NULL;
    }

    p_dbus_connection_set_exit_on_disconnect( conn, FALSE );
    return conn;
}

static void close_session_bus( DBusConnection *conn )
{
    if (!conn) return;
    p_dbus_connection_close( conn );
    p_dbus_connection_unref( conn );
}

static BOOL append_dict_string( DBusMessageIter *dict, const char *key, const char *val )
{
    DBusMessageIter entry, variant;

    if (!p_dbus_message_iter_open_container( dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry ))
        return FALSE;
    if (!p_dbus_message_iter_append_basic( &entry, DBUS_TYPE_STRING, &key ))
        goto fail;
    if (!p_dbus_message_iter_open_container( &entry, DBUS_TYPE_VARIANT,
                                             DBUS_TYPE_STRING_AS_STRING, &variant ))
        goto fail;
    if (!p_dbus_message_iter_append_basic( &variant, DBUS_TYPE_STRING, &val ))
    {
        p_dbus_message_iter_abandon_container_if_open( &entry, &variant );
        goto fail;
    }
    if (!p_dbus_message_iter_close_container( &entry, &variant ))
        goto fail;
    if (!p_dbus_message_iter_close_container( dict, &entry ))
        return FALSE;
    return TRUE;

fail:
    p_dbus_message_iter_abandon_container_if_open( dict, &entry );
    return FALSE;
}

static BOOL append_dict_bool( DBusMessageIter *dict, const char *key, BOOL val )
{
    DBusMessageIter entry, variant;
    dbus_bool_t b = val ? TRUE : FALSE;

    if (!p_dbus_message_iter_open_container( dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry ))
        return FALSE;
    if (!p_dbus_message_iter_append_basic( &entry, DBUS_TYPE_STRING, &key ))
        goto fail;
    if (!p_dbus_message_iter_open_container( &entry, DBUS_TYPE_VARIANT,
                                             DBUS_TYPE_BOOLEAN_AS_STRING, &variant ))
        goto fail;
    if (!p_dbus_message_iter_append_basic( &variant, DBUS_TYPE_BOOLEAN, &b ))
    {
        p_dbus_message_iter_abandon_container_if_open( &entry, &variant );
        goto fail;
    }
    if (!p_dbus_message_iter_close_container( &entry, &variant ))
        goto fail;
    if (!p_dbus_message_iter_close_container( dict, &entry ))
        return FALSE;
    return TRUE;

fail:
    p_dbus_message_iter_abandon_container_if_open( dict, &entry );
    return FALSE;
}

static BOOL build_request_token( DBusConnection *conn, char *token, size_t token_size,
                                 char *pred_path, size_t pred_size,
                                 char *match_rule, size_t match_size )
{
    const char *unique;
    char sender[128];
    size_t i = 0;
    unsigned int seq;
    int n;

    unique = p_dbus_bus_get_unique_name( conn );
    if (!unique || !unique[0]) return FALSE;

    if (*unique == ':') unique++;
    while (*unique && i + 1 < sizeof(sender))
    {
        sender[i++] = (*unique == '.') ? '_' : *unique;
        unique++;
    }
    sender[i] = '\0';

    seq = __atomic_add_fetch( &token_seq, 1, __ATOMIC_RELAXED );
    n = snprintf( token, token_size, "wine_%u_%u", (unsigned int)getpid(), seq );
    if (n <= 0 || (size_t)n >= token_size) return FALSE;

    n = snprintf( pred_path, pred_size, "/org/freedesktop/portal/desktop/request/%s/%s",
                  sender, token );
    if (n <= 0 || (size_t)n >= pred_size) return FALSE;

    n = snprintf( match_rule, match_size,
                  "type='signal',sender='%s',interface='%s',member='Response',path='%s'",
                  PORTAL_BUS_NAME, PORTAL_REQUEST_IFACE, pred_path );
    if (n <= 0 || (size_t)n >= match_size) return FALSE;

    return TRUE;
}

static UINT64 monotonic_ms(void)
{
    struct timespec ts;

    if (clock_gettime( CLOCK_MONOTONIC, &ts ) != 0) return 0;
    return (UINT64)ts.tv_sec * 1000 + (UINT64)(ts.tv_nsec / 1000000);
}

typedef NTSTATUS (*portal_results_cb)( DBusMessageIter *results_dict, void *ctx );

static NTSTATUS portal_send_and_wait( DBusConnection *conn, DBusMessage *call,
                                      const char *pred_path, const char *pred_match,
                                      int timeout_ms, portal_results_cb parse_results,
                                      void *parse_ctx )
{
    DBusError error;
    DBusMessage *reply = NULL;
    DBusMessage *msg;
    const char *handle_path = NULL;
    char actual_match[512];
    const char *active_match = NULL;
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    UINT64 start_ms;

    p_dbus_error_init( &error );
    p_dbus_bus_add_match( conn, pred_match, &error );
    if (p_dbus_error_is_set( &error ))
    {
        WARN( "dbus_bus_add_match failed: %s\n", error.message );
        p_dbus_error_free( &error );
        return STATUS_UNSUCCESSFUL;
    }
    active_match = pred_match;

    reply = p_dbus_connection_send_with_reply_and_block( conn, call, 5000, &error );
    if (!reply)
    {
        TRACE( "portal call failed: %s: %s\n",
               error.name ? error.name : "(null)",
               error.message ? error.message : "(null)" );
        p_dbus_error_free( &error );
        status = STATUS_NOT_SUPPORTED;
        goto cleanup;
    }

    if (!p_dbus_message_get_args( reply, &error,
                                  DBUS_TYPE_OBJECT_PATH, &handle_path,
                                  DBUS_TYPE_INVALID ) || !handle_path)
    {
        WARN( "failed to read portal request handle: %s\n",
              error.message ? error.message : "(null)" );
        p_dbus_error_free( &error );
        status = STATUS_UNSUCCESSFUL;
        goto cleanup;
    }

    if (strcmp( handle_path, pred_path ) != 0)
    {
        int n;

        p_dbus_bus_remove_match( conn, active_match, NULL );
        active_match = NULL;

        n = snprintf( actual_match, sizeof(actual_match),
                      "type='signal',sender='%s',interface='%s',member='Response',path='%s'",
                      PORTAL_BUS_NAME, PORTAL_REQUEST_IFACE, handle_path );
        if (n <= 0 || (size_t)n >= sizeof(actual_match))
        {
            status = STATUS_UNSUCCESSFUL;
            goto cleanup;
        }
        p_dbus_bus_add_match( conn, actual_match, &error );
        if (p_dbus_error_is_set( &error ))
        {
            WARN( "dbus_bus_add_match(actual) failed: %s\n", error.message );
            p_dbus_error_free( &error );
            status = STATUS_UNSUCCESSFUL;
            goto cleanup;
        }
        active_match = actual_match;
    }

    start_ms = monotonic_ms();

    for (;;)
    {
        if (!p_dbus_connection_get_is_connected( conn ))
        {
            WARN( "session bus disconnected while waiting for portal response\n" );
            status = STATUS_UNSUCCESSFUL;
            break;
        }

        msg = p_dbus_connection_pop_message( conn );
        if (msg)
        {
            const char *path = p_dbus_message_get_path( msg );
            if (p_dbus_message_is_signal( msg, PORTAL_REQUEST_IFACE, "Response" ) &&
                path && !strcmp( path, handle_path ))
            {
                DBusMessageIter iter;
                dbus_uint32_t response = 2;

                if (p_dbus_message_iter_init( msg, &iter ) &&
                    p_dbus_message_iter_get_arg_type( &iter ) == DBUS_TYPE_UINT32)
                {
                    p_dbus_message_iter_get_basic( &iter, &response );
                    TRACE( "portal response=%u on %s\n", response, debugstr_a(handle_path) );
                    if (response == 0)
                    {
                        if (parse_results && p_dbus_message_iter_next( &iter ) &&
                            p_dbus_message_iter_get_arg_type( &iter ) == DBUS_TYPE_ARRAY)
                        {
                            status = parse_results( &iter, parse_ctx );
                        }
                        else
                        {
                            status = STATUS_SUCCESS;
                        }
                    }
                    else if (response == 1)
                        status = STATUS_CANCELLED;
                    else
                        status = STATUS_UNSUCCESSFUL;
                }
                else
                {
                    WARN( "malformed Request::Response signal\n" );
                    status = STATUS_UNSUCCESSFUL;
                }
                p_dbus_message_unref( msg );
                break;
            }
            p_dbus_message_unref( msg );
            continue;
        }

        if (timeout_ms >= 0 && monotonic_ms() - start_ms >= (UINT64)timeout_ms)
        {
            WARN( "timed out waiting for portal response on %s\n", debugstr_a(handle_path) );
            status = STATUS_UNSUCCESSFUL;
            break;
        }

        if (!p_dbus_connection_read_write( conn, 100 ))
        {
            WARN( "session bus closed while waiting for portal response\n" );
            status = STATUS_UNSUCCESSFUL;
            break;
        }
    }

cleanup:
    if (active_match)
        p_dbus_bus_remove_match( conn, active_match, NULL );
    if (reply)
        p_dbus_message_unref( reply );
    return status;
}

static int open_target_fd( const char *unix_path, BOOL dir_only, NTSTATUS *status_out )
{
    int open_flags = O_RDONLY | O_CLOEXEC | (dir_only ? O_DIRECTORY : O_NONBLOCK);
    int fd;

    fd = open( unix_path, open_flags );
#ifdef O_PATH
    if (fd < 0 && errno == EACCES)
    {
        int path_flags = O_PATH | O_CLOEXEC | (dir_only ? O_DIRECTORY : 0);
        fd = open( unix_path, path_flags );
    }
#endif
    if (fd < 0)
    {
        TRACE( "open(%s, dir_only=%d) failed: %s\n", debugstr_a(unix_path), dir_only, strerror(errno) );
        if (errno == ENOTDIR) *status_out = STATUS_NOT_A_DIRECTORY;
        else if (errno == ENOENT) *status_out = STATUS_OBJECT_NAME_NOT_FOUND;
        else if (errno == EACCES) *status_out = STATUS_ACCESS_DENIED;
        else *status_out = STATUS_UNSUCCESSFUL;
    }
    return fd;
}

static NTSTATUS portal_open_file( void *args )
{
    const struct portal_open_file_params *params = args;
    DBusConnection *conn = NULL;
    DBusMessage *call = NULL;
    DBusMessageIter iter, dict;
    char *unix_path = NULL;
    const char *parent_window;
    char token[64], pred_path[256], match_rule[512];
    int fd = -1;
    NTSTATUS status;

    if (!params || !params->dos_path || !params->dos_path[0])
        return STATUS_INVALID_PARAMETER;

    parent_window = params->parent_window ? params->parent_window : "";

    conn = open_session_bus();
    if (!conn) return STATUS_NOT_SUPPORTED;

    if (!p_dbus_connection_can_send_type( conn, DBUS_TYPE_UNIX_FD ))
    {
        WARN( "session bus does not support UNIX FD passing\n" );
        status = STATUS_NOT_SUPPORTED;
        goto cleanup;
    }

    status = ntdll_get_unix_file_name( params->dos_path, &unix_path, FILE_OPEN );
    if (status)
    {
        TRACE( "ntdll_get_unix_file_name(%s) failed: %#x\n", debugstr_w(params->dos_path), status );
        status = STATUS_OBJECT_NAME_NOT_FOUND;
        goto cleanup;
    }

    fd = open_target_fd( unix_path, !!(params->flags & WINE_PORTAL_OPEN_DIRECTORY_ONLY), &status );
    if (fd < 0) goto cleanup;

    if (!build_request_token( conn, token, sizeof(token), pred_path, sizeof(pred_path),
                              match_rule, sizeof(match_rule) ))
    {
        status = STATUS_UNSUCCESSFUL;
        goto cleanup;
    }

    call = p_dbus_message_new_method_call( PORTAL_BUS_NAME, PORTAL_OBJECT_PATH,
                                           PORTAL_OPEN_URI_IFACE, "OpenFile" );
    if (!call)
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    p_dbus_message_iter_init_append( call, &iter );
    if (!p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_STRING, &parent_window ) ||
        !p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_UNIX_FD, &fd ) ||
        !p_dbus_message_iter_open_container( &iter, DBUS_TYPE_ARRAY,
                                             DBUS_DICT_ENTRY_BEGIN_CHAR_AS_STRING
                                             DBUS_TYPE_STRING_AS_STRING
                                             DBUS_TYPE_VARIANT_AS_STRING
                                             DBUS_DICT_ENTRY_END_CHAR_AS_STRING,
                                             &dict ))
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    if (!append_dict_string( &dict, "handle_token", token ) ||
        ((params->flags & WINE_PORTAL_OPEN_WRITABLE) && !append_dict_bool( &dict, "writable", TRUE )) ||
        ((params->flags & WINE_PORTAL_OPEN_ASK) && !append_dict_bool( &dict, "ask", TRUE )) ||
        !p_dbus_message_iter_close_container( &iter, &dict ))
    {
        p_dbus_message_iter_abandon_container_if_open( &iter, &dict );
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    /* libdbus duplicated fd into the message; close our descriptor now */
    close( fd );
    fd = -1;

    TRACE( "OpenURI.OpenFile(parent=%s, path=%s, flags=%#x)\n",
           debugstr_a(parent_window), debugstr_a(unix_path), params->flags );
    status = portal_send_and_wait( conn, call, pred_path, match_rule,
                                   PORTAL_OPEN_URI_TIMEOUT_MS, NULL, NULL );

cleanup:
    if (fd >= 0) close( fd );
    if (call) p_dbus_message_unref( call );
    free( unix_path );
    close_session_bus( conn );
    return status;
}

static NTSTATUS portal_open_directory( void *args )
{
    const struct portal_open_directory_params *params = args;
    DBusConnection *conn = NULL;
    DBusMessage *call = NULL;
    DBusMessageIter iter, dict;
    char *unix_path = NULL;
    const char *parent_window;
    char token[64], pred_path[256], match_rule[512];
    int fd = -1;
    NTSTATUS status;

    if (!params || !params->dos_path || !params->dos_path[0])
        return STATUS_INVALID_PARAMETER;

    parent_window = params->parent_window ? params->parent_window : "";

    conn = open_session_bus();
    if (!conn) return STATUS_NOT_SUPPORTED;

    if (!p_dbus_connection_can_send_type( conn, DBUS_TYPE_UNIX_FD ))
    {
        WARN( "session bus does not support UNIX FD passing\n" );
        status = STATUS_NOT_SUPPORTED;
        goto cleanup;
    }

    status = ntdll_get_unix_file_name( params->dos_path, &unix_path, FILE_OPEN );
    if (status)
    {
        TRACE( "ntdll_get_unix_file_name(%s) failed: %#x\n", debugstr_w(params->dos_path), status );
        status = STATUS_OBJECT_NAME_NOT_FOUND;
        goto cleanup;
    }

    fd = open_target_fd( unix_path, FALSE, &status );
    if (fd < 0) goto cleanup;

    if (!build_request_token( conn, token, sizeof(token), pred_path, sizeof(pred_path),
                              match_rule, sizeof(match_rule) ))
    {
        status = STATUS_UNSUCCESSFUL;
        goto cleanup;
    }

    call = p_dbus_message_new_method_call( PORTAL_BUS_NAME, PORTAL_OBJECT_PATH,
                                           PORTAL_OPEN_URI_IFACE, "OpenDirectory" );
    if (!call)
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    p_dbus_message_iter_init_append( call, &iter );
    if (!p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_STRING, &parent_window ) ||
        !p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_UNIX_FD, &fd ) ||
        !p_dbus_message_iter_open_container( &iter, DBUS_TYPE_ARRAY,
                                             DBUS_DICT_ENTRY_BEGIN_CHAR_AS_STRING
                                             DBUS_TYPE_STRING_AS_STRING
                                             DBUS_TYPE_VARIANT_AS_STRING
                                             DBUS_DICT_ENTRY_END_CHAR_AS_STRING,
                                             &dict ))
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    if (!append_dict_string( &dict, "handle_token", token ) ||
        !p_dbus_message_iter_close_container( &iter, &dict ))
    {
        p_dbus_message_iter_abandon_container_if_open( &iter, &dict );
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    close( fd );
    fd = -1;

    TRACE( "OpenURI.OpenDirectory(parent=%s, path=%s)\n",
           debugstr_a(parent_window), debugstr_a(unix_path) );
    status = portal_send_and_wait( conn, call, pred_path, match_rule,
                                   PORTAL_OPEN_URI_TIMEOUT_MS, NULL, NULL );

cleanup:
    if (fd >= 0) close( fd );
    if (call) p_dbus_message_unref( call );
    free( unix_path );
    close_session_bus( conn );
    return status;
}

static NTSTATUS portal_open_uri( void *args )
{
    const struct portal_open_uri_params *params = args;
    DBusConnection *conn = NULL;
    DBusMessage *call = NULL;
    DBusMessageIter iter, dict;
    const char *parent_window, *uri;
    char token[64], pred_path[256], match_rule[512];
    NTSTATUS status;

    if (!params || !params->uri || !params->uri[0])
        return STATUS_INVALID_PARAMETER;

    /* Per OpenURI spec, file:// URIs are explicitly rejected by OpenURI.OpenURI */
    if (!strncasecmp( params->uri, "file:", 5 ))
        return STATUS_INVALID_PARAMETER;

    parent_window = params->parent_window ? params->parent_window : "";
    uri = params->uri;

    conn = open_session_bus();
    if (!conn) return STATUS_NOT_SUPPORTED;

    if (!build_request_token( conn, token, sizeof(token), pred_path, sizeof(pred_path),
                              match_rule, sizeof(match_rule) ))
    {
        status = STATUS_UNSUCCESSFUL;
        goto cleanup;
    }

    call = p_dbus_message_new_method_call( PORTAL_BUS_NAME, PORTAL_OBJECT_PATH,
                                           PORTAL_OPEN_URI_IFACE, "OpenURI" );
    if (!call)
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    p_dbus_message_iter_init_append( call, &iter );
    if (!p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_STRING, &parent_window ) ||
        !p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_STRING, &uri ) ||
        !p_dbus_message_iter_open_container( &iter, DBUS_TYPE_ARRAY,
                                             DBUS_DICT_ENTRY_BEGIN_CHAR_AS_STRING
                                             DBUS_TYPE_STRING_AS_STRING
                                             DBUS_TYPE_VARIANT_AS_STRING
                                             DBUS_DICT_ENTRY_END_CHAR_AS_STRING,
                                             &dict ))
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    if (!append_dict_string( &dict, "handle_token", token ) ||
        !p_dbus_message_iter_close_container( &iter, &dict ))
    {
        p_dbus_message_iter_abandon_container_if_open( &iter, &dict );
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    TRACE( "OpenURI.OpenURI(parent=%s, uri=%s)\n", debugstr_a(parent_window), debugstr_a(uri) );
    status = portal_send_and_wait( conn, call, pred_path, match_rule,
                                   PORTAL_OPEN_URI_TIMEOUT_MS, NULL, NULL );

cleanup:
    if (call) p_dbus_message_unref( call );
    close_session_bus( conn );
    return status;
}

static NTSTATUS portal_file_chooser( void *args )
{
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS portal_fetch_results( void *args )
{
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS portal_cancel( void *args )
{
    return STATUS_SUCCESS;
}

#else /* SONAME_LIBDBUS_1 */

static NTSTATUS portal_open_file( void *args )
{
    TRACE( "DBus support not compiled in\n" );
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS portal_open_directory( void *args )
{
    TRACE( "DBus support not compiled in\n" );
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS portal_open_uri( void *args )
{
    TRACE( "DBus support not compiled in\n" );
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS portal_file_chooser( void *args )
{
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS portal_fetch_results( void *args )
{
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS portal_cancel( void *args )
{
    return STATUS_SUCCESS;
}

#endif /* SONAME_LIBDBUS_1 */

const unixlib_entry_t __wine_unix_call_funcs[] =
{
    portal_open_file,
    portal_open_directory,
    portal_open_uri,
    portal_file_chooser,
    portal_fetch_results,
    portal_cancel,
};

C_ASSERT( ARRAYSIZE(__wine_unix_call_funcs) == unix_funcs_count );

#ifdef _WIN64

typedef ULONG PTR32;

static NTSTATUS wow64_portal_open_file( void *args )
{
    struct
    {
        PTR32 parent_window;
        PTR32 dos_path;
        UINT32 flags;
    } const *params32 = args;

    struct portal_open_file_params params =
    {
        ULongToPtr( params32->parent_window ),
        ULongToPtr( params32->dos_path ),
        params32->flags,
    };

    return portal_open_file( &params );
}

static NTSTATUS wow64_portal_open_directory( void *args )
{
    struct
    {
        PTR32 parent_window;
        PTR32 dos_path;
    } const *params32 = args;

    struct portal_open_directory_params params =
    {
        ULongToPtr( params32->parent_window ),
        ULongToPtr( params32->dos_path ),
    };

    return portal_open_directory( &params );
}

static NTSTATUS wow64_portal_open_uri( void *args )
{
    struct
    {
        PTR32 parent_window;
        PTR32 uri;
    } const *params32 = args;

    struct portal_open_uri_params params =
    {
        ULongToPtr( params32->parent_window ),
        ULongToPtr( params32->uri ),
    };

    return portal_open_uri( &params );
}

static NTSTATUS wow64_portal_file_chooser( void *args )
{
    struct
    {
        UINT64 cancel_cookie;
        PTR32 parent_window;
        PTR32 title;
        PTR32 accept_label;
        PTR32 initial_folder;
        PTR32 initial_name;
        PTR32 initial_file;
        PTR32 filters_blob;
        UINT32 filters_blob_size;
        UINT32 current_filter;
        UINT32 flags;
        PTR32 results_buf;
        PTR32 results_len;
        PTR32 result_count;
    } *params32 = args;

    struct portal_file_chooser_params params =
    {
        params32->cancel_cookie,
        ULongToPtr( params32->parent_window ),
        ULongToPtr( params32->title ),
        ULongToPtr( params32->accept_label ),
        ULongToPtr( params32->initial_folder ),
        ULongToPtr( params32->initial_name ),
        ULongToPtr( params32->initial_file ),
        ULongToPtr( params32->filters_blob ),
        params32->filters_blob_size,
        params32->current_filter,
        params32->flags,
        ULongToPtr( params32->results_buf ),
        ULongToPtr( params32->results_len ),
        ULongToPtr( params32->result_count ),
    };
    NTSTATUS status;

    status = portal_file_chooser( &params );
    params32->current_filter = params.current_filter;
    return status;
}

static NTSTATUS wow64_portal_fetch_results( void *args )
{
    struct
    {
        UINT64 cancel_cookie;
        PTR32 results_buf;
        PTR32 results_len;
        PTR32 result_count;
    } const *params32 = args;

    struct portal_fetch_results_params params =
    {
        params32->cancel_cookie,
        ULongToPtr( params32->results_buf ),
        ULongToPtr( params32->results_len ),
        ULongToPtr( params32->result_count ),
    };

    return portal_fetch_results( &params );
}

const unixlib_entry_t __wine_unix_call_wow64_funcs[] =
{
    wow64_portal_open_file,
    wow64_portal_open_directory,
    wow64_portal_open_uri,
    wow64_portal_file_chooser,
    wow64_portal_fetch_results,
    portal_cancel,
};

C_ASSERT( ARRAYSIZE(__wine_unix_call_wow64_funcs) == unix_funcs_count );

#endif /* _WIN64 */
