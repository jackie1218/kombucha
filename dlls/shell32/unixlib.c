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

#define PORTAL_BUS_NAME              "org.freedesktop.portal.Desktop"
#define PORTAL_OBJECT_PATH           "/org/freedesktop/portal/desktop"
#define PORTAL_OPEN_URI_IFACE        "org.freedesktop.portal.OpenURI"
#define PORTAL_FILE_CHOOSER_IFACE    "org.freedesktop.portal.FileChooser"
#define PORTAL_REQUEST_IFACE         "org.freedesktop.portal.Request"
#define PORTAL_OPEN_URI_TIMEOUT_MS   30000
#define PORTAL_CALL_REPLY_TIMEOUT_MS 25000

#define DBUS_FUNCS \
    DO_FUNC(dbus_address_escape_value); \
    DO_FUNC(dbus_bus_add_match); \
    DO_FUNC(dbus_bus_get_private); \
    DO_FUNC(dbus_bus_get_unique_name); \
    DO_FUNC(dbus_bus_register); \
    DO_FUNC(dbus_bus_remove_match); \
    DO_FUNC(dbus_connection_can_send_type); \
    DO_FUNC(dbus_connection_close); \
    DO_FUNC(dbus_connection_flush); \
    DO_FUNC(dbus_connection_get_is_connected); \
    DO_FUNC(dbus_connection_open_private); \
    DO_FUNC(dbus_connection_pop_message); \
    DO_FUNC(dbus_connection_read_write); \
    DO_FUNC(dbus_connection_send); \
    DO_FUNC(dbus_connection_send_with_reply_and_block); \
    DO_FUNC(dbus_connection_set_exit_on_disconnect); \
    DO_FUNC(dbus_connection_unref); \
    DO_FUNC(dbus_error_free); \
    DO_FUNC(dbus_error_init); \
    DO_FUNC(dbus_error_is_set); \
    DO_FUNC(dbus_free); \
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

struct active_portal_request
{
    struct active_portal_request *next;
    UINT64 cookie;
    BOOL cancelled;
};

struct pending_portal_result
{
    struct pending_portal_result *next;
    UINT64 cookie;
    WCHAR *buf;
    UINT32 len;
    UINT32 count;
};

struct parsed_filter
{
    const char *name;
    char **patterns;
    UINT32 pattern_count;
};

static pthread_once_t dbus_init_once = PTHREAD_ONCE_INIT;
static BOOL dbus_available;
static unsigned int token_seq;

static pthread_mutex_t portal_state_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct active_portal_request *active_requests;
static struct pending_portal_result *pending_results;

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

static void close_session_bus( DBusConnection *conn )
{
    if (!conn) return;
    p_dbus_connection_close( conn );
    p_dbus_connection_unref( conn );
}

static DBusConnection *open_unix_bus_path( const char *bus_path )
{
    char *escaped, *bus_addr;
    size_t addr_len;
    DBusConnection *conn;
    DBusError error;

    escaped = p_dbus_address_escape_value( bus_path );
    if (!escaped) return NULL;

    addr_len = sizeof("unix:path=") + strlen( escaped );
    bus_addr = malloc( addr_len );
    if (!bus_addr)
    {
        p_dbus_free( escaped );
        return NULL;
    }
    snprintf( bus_addr, addr_len, "unix:path=%s", escaped );
    p_dbus_free( escaped );

    p_dbus_error_init( &error );
    conn = p_dbus_connection_open_private( bus_addr, &error );
    if (!conn)
    {
        WARN( "failed to open session bus %s: %s\n",
              debugstr_a(bus_addr), error.message ? error.message : "(unknown)" );
        p_dbus_error_free( &error );
        free( bus_addr );
        return NULL;
    }

    p_dbus_connection_set_exit_on_disconnect( conn, FALSE );
    if (!p_dbus_bus_register( conn, &error ))
    {
        WARN( "failed to register on session bus %s: %s\n",
              debugstr_a(bus_addr), error.message ? error.message : "(unknown)" );
        p_dbus_error_free( &error );
        free( bus_addr );
        close_session_bus( conn );
        return NULL;
    }

    free( bus_addr );
    return conn;
}

static DBusConnection *open_session_bus(void)
{
    const char *addr, *runtime_dir;
    char bus_path[512];
    DBusConnection *conn;
    DBusError error;
    int len;

    if (!ensure_dbus_loaded()) return NULL;

    addr = getenv( "DBUS_SESSION_BUS_ADDRESS" );
    if (addr && addr[0])
    {
        p_dbus_error_init( &error );
        conn = p_dbus_bus_get_private( DBUS_BUS_SESSION, &error );
        if (!conn)
        {
            WARN( "failed to connect to session bus (%s): %s\n",
                  debugstr_a(addr), error.message ? error.message : "(unknown)" );
            p_dbus_error_free( &error );
            return NULL;
        }
        p_dbus_connection_set_exit_on_disconnect( conn, FALSE );
        return conn;
    }

    runtime_dir = getenv( "XDG_RUNTIME_DIR" );
    if (runtime_dir && runtime_dir[0])
    {
        len = snprintf( bus_path, sizeof(bus_path), "%s/bus", runtime_dir );
        if (len <= 0 || (size_t)len >= sizeof(bus_path) || access( bus_path, F_OK ) != 0)
        {
            WARN( "no D-Bus session bus socket at %s/bus\n", debugstr_a(runtime_dir) );
            return NULL;
        }
        return open_unix_bus_path( bus_path );
    }

    /* Both DBUS_SESSION_BUS_ADDRESS and XDG_RUNTIME_DIR are unset/empty:
     * probe the standard systemd user session bus path directly. */
    len = snprintf( bus_path, sizeof(bus_path), "/run/user/%u/bus", (unsigned int)geteuid() );
    if (len > 0 && (size_t)len < sizeof(bus_path) && access( bus_path, F_OK ) == 0)
        return open_unix_bus_path( bus_path );

    WARN( "no D-Bus session bus available (DBUS_SESSION_BUS_ADDRESS and XDG_RUNTIME_DIR unset, %s missing)\n",
          debugstr_a(bus_path) );
    return NULL;
}

static void register_active_request( struct active_portal_request *req, UINT64 cookie )
{
    req->cookie = cookie;
    req->cancelled = FALSE;
    pthread_mutex_lock( &portal_state_mutex );
    req->next = active_requests;
    active_requests = req;
    pthread_mutex_unlock( &portal_state_mutex );
}

static void unregister_active_request( struct active_portal_request *req )
{
    struct active_portal_request **pp;

    pthread_mutex_lock( &portal_state_mutex );
    for (pp = &active_requests; *pp; pp = &(*pp)->next)
    {
        if (*pp == req)
        {
            *pp = req->next;
            break;
        }
    }
    pthread_mutex_unlock( &portal_state_mutex );
}

static BOOL is_request_cancelled( struct active_portal_request *req )
{
    BOOL cancelled;

    if (!req) return FALSE;
    pthread_mutex_lock( &portal_state_mutex );
    cancelled = req->cancelled;
    pthread_mutex_unlock( &portal_state_mutex );
    return cancelled;
}

static BOOL stash_pending_result( UINT64 cookie, WCHAR *buf, UINT32 len, UINT32 count )
{
    struct pending_portal_result *item;

    if (!cookie) return FALSE;
    item = malloc( sizeof(*item) );
    if (!item) return FALSE;

    item->cookie = cookie;
    item->buf = buf;
    item->len = len;
    item->count = count;

    pthread_mutex_lock( &portal_state_mutex );
    item->next = pending_results;
    pending_results = item;
    pthread_mutex_unlock( &portal_state_mutex );
    return TRUE;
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

static BOOL append_dict_byte_array( DBusMessageIter *dict, const char *key, const char *path )
{
    DBusMessageIter entry, variant, arr;
    const unsigned char *bytes = (const unsigned char *)path;
    int len = (int)strlen( path ) + 1; /* FileChooser spec mandates trailing NUL byte */

    if (!p_dbus_message_iter_open_container( dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry ))
        return FALSE;
    if (!p_dbus_message_iter_append_basic( &entry, DBUS_TYPE_STRING, &key ))
        goto fail;
    if (!p_dbus_message_iter_open_container( &entry, DBUS_TYPE_VARIANT, "ay", &variant ))
        goto fail;
    if (!p_dbus_message_iter_open_container( &variant, DBUS_TYPE_ARRAY,
                                             DBUS_TYPE_BYTE_AS_STRING, &arr ))
    {
        p_dbus_message_iter_abandon_container_if_open( &entry, &variant );
        goto fail;
    }
    if (!p_dbus_message_iter_append_fixed_array( &arr, DBUS_TYPE_BYTE, &bytes, len ))
    {
        p_dbus_message_iter_abandon_container_if_open( &variant, &arr );
        p_dbus_message_iter_abandon_container_if_open( &entry, &variant );
        goto fail;
    }
    if (!p_dbus_message_iter_close_container( &variant, &arr ))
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

static void send_request_close( DBusConnection *conn, const char *handle_path )
{
    DBusMessage *close_msg;

    close_msg = p_dbus_message_new_method_call( PORTAL_BUS_NAME, handle_path,
                                                PORTAL_REQUEST_IFACE, "Close" );
    if (!close_msg) return;
    p_dbus_connection_send( conn, close_msg, NULL );
    p_dbus_connection_flush( conn );
    p_dbus_message_unref( close_msg );
}

typedef NTSTATUS (*portal_results_cb)( DBusMessageIter *results_dict, void *ctx );

static NTSTATUS portal_send_and_wait( DBusConnection *conn, DBusMessage *call,
                                      const char *pred_path, const char *pred_match,
                                      int timeout_ms, struct active_portal_request *active_req,
                                      portal_results_cb parse_results, void *parse_ctx )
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

    reply = p_dbus_connection_send_with_reply_and_block( conn, call, PORTAL_CALL_REPLY_TIMEOUT_MS, &error );
    if (!reply)
    {
        WARN( "portal call failed: %s: %s\n",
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
        if (is_request_cancelled( active_req ))
        {
            TRACE( "cancelling portal request %s\n", debugstr_a(handle_path) );
            send_request_close( conn, handle_path );
            status = STATUS_CANCELLED;
            break;
        }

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

    close( fd );
    fd = -1;

    TRACE( "OpenURI.OpenFile(parent=%s, path=%s, flags=%#x)\n",
           debugstr_a(parent_window), debugstr_a(unix_path), params->flags );
    status = portal_send_and_wait( conn, call, pred_path, match_rule,
                                   PORTAL_OPEN_URI_TIMEOUT_MS, NULL, NULL, NULL );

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
                                   PORTAL_OPEN_URI_TIMEOUT_MS, NULL, NULL, NULL );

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
                                   PORTAL_OPEN_URI_TIMEOUT_MS, NULL, NULL, NULL );

cleanup:
    if (call) p_dbus_message_unref( call );
    close_session_bus( conn );
    return status;
}

static char *convert_win_glob( const char *pat )
{
    size_t len, i;
    char *out, *dst;

    while (*pat == ' ' || *pat == '\t') pat++;
    len = strlen( pat );
    while (len > 0 && (pat[len - 1] == ' ' || pat[len - 1] == '\t')) len--;
    if (!len) return NULL;

    if (len == 3 && !memcmp( pat, "*.*", 3 ))
        return strdup( "*" );

    out = malloc( len * 4 + 1 );
    if (!out) return NULL;
    dst = out;

    for (i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)pat[i];
        if (c == '/' || c == '\\')
        {
            /* Windows filename globs cannot contain path separators;
             * xdg-desktop-portal rejects '/' in glob patterns. */
            continue;
        }
        else if (c == '[')
        {
            *dst++ = '[';
            *dst++ = '[';
            *dst++ = ']';
        }
        else if (c == ']')
        {
            *dst++ = '[';
            *dst++ = ']';
            *dst++ = ']';
        }
        else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
        {
            char lo = (char)((c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c);
            char hi = (char)((c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c);
            *dst++ = '[';
            *dst++ = lo;
            *dst++ = hi;
            *dst++ = ']';
        }
        else
        {
            *dst++ = (char)c;
        }
    }
    *dst = '\0';

    if (dst == out)
    {
        free( out );
        return NULL;
    }
    if (!strcmp( out, "*.*" ))
        strcpy( out, "*" );
    return out;
}

static char ascii_tolower( char c )
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static BOOL is_ascii_alpha( char c )
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static char *normalize_portal_glob( const char *pat )
{
    char *out, *dst;
    const char *src;

    if (!pat) return NULL;
    out = malloc( strlen( pat ) + 1 );
    if (!out) return NULL;

    src = pat;
    dst = out;
    while (*src)
    {
        if (src[0] == '[' && src[1] && src[2] && src[3] == ']' &&
            is_ascii_alpha( src[1] ) && is_ascii_alpha( src[2] ) &&
            ascii_tolower( src[1] ) == ascii_tolower( src[2] ))
        {
            *dst++ = ascii_tolower( src[1] );
            src += 4;
        }
        else if (src[0] == '[' && src[1] == '[' && src[2] == ']')
        {
            *dst++ = '[';
            src += 3;
        }
        else if (src[0] == '[' && src[1] == ']' && src[2] == ']')
        {
            *dst++ = ']';
            src += 3;
        }
        else
        {
            *dst++ = ascii_tolower( *src++ );
        }
    }
    *dst = '\0';
    return out;
}

static BOOL filter_patterns_match( const struct parsed_filter *flt,
                                   char *const *resp_pats, UINT32 resp_count )
{
    UINT32 i, j;
    BOOL *used;
    BOOL matched = TRUE;

    if (!resp_count || flt->pattern_count != resp_count)
        return FALSE;

    used = calloc( resp_count, sizeof(*used) );
    if (!used) return FALSE;

    for (i = 0; i < flt->pattern_count; i++)
    {
        char *norm_a = normalize_portal_glob( flt->patterns[i] );
        BOOL found = FALSE;

        if (!norm_a)
        {
            matched = FALSE;
            break;
        }

        for (j = 0; j < resp_count; j++)
        {
            if (!used[j] && !strcmp( norm_a, resp_pats[j] ))
            {
                used[j] = TRUE;
                found = TRUE;
                break;
            }
        }
        free( norm_a );
        if (!found)
        {
            matched = FALSE;
            break;
        }
    }

    free( used );
    return matched;
}

static NTSTATUS unix_path_to_dos( const char *unix_path, WCHAR **dos_out )
{
    WCHAR *dos_path = NULL;
    NTSTATUS st;
    char *copy, *slash;

    *dos_out = NULL;
    st = ntdll_get_dos_file_name( unix_path, &dos_path, FILE_OPEN_IF );
    if ((st == STATUS_SUCCESS || st == STATUS_NO_SUCH_FILE) && dos_path)
    {
        *dos_out = dos_path;
        return STATUS_SUCCESS;
    }
    free( dos_path );

    if (st != STATUS_OBJECT_PATH_NOT_FOUND)
        return st ? st : STATUS_UNSUCCESSFUL;

    copy = strdup( unix_path );
    if (!copy) return STATUS_NO_MEMORY;

    slash = strrchr( copy, '/' );
    while (slash)
    {
        const char *probe;
        const char *rem = unix_path + (slash - copy) + 1;

        if (slash == copy)
            probe = "/";
        else
        {
            *slash = '\0';
            probe = copy;
        }

        dos_path = NULL;
        st = ntdll_get_dos_file_name( probe, &dos_path, FILE_OPEN );
        if (st == STATUS_SUCCESS && dos_path)
        {
            size_t base_len = wcslen( dos_path );
            size_t rem_bytes = strlen( rem );
            BOOL need_sep = (base_len > 0 && dos_path[base_len - 1] != '\\' && rem_bytes > 0);
            WCHAR *combined = malloc( (base_len + (need_sep ? 1 : 0) + rem_bytes + 1) * sizeof(WCHAR) );
            if (combined)
            {
                size_t pos = base_len;
                DWORD rem_wlen = 0, k;

                memcpy( combined, dos_path, base_len * sizeof(WCHAR) );
                if (need_sep) combined[pos++] = '\\';
                if (rem_bytes)
                {
                    rem_wlen = ntdll_umbstowcs( rem, (DWORD)rem_bytes, combined + pos, (DWORD)rem_bytes );
                    for (k = 0; k < rem_wlen; k++)
                    {
                        if (combined[pos + k] == '/') combined[pos + k] = '\\';
                    }
                }
                combined[pos + rem_wlen] = 0;
                free( dos_path );
                free( copy );
                *dos_out = combined;
                return STATUS_SUCCESS;
            }
            free( dos_path );
            free( copy );
            return STATUS_NO_MEMORY;
        }
        free( dos_path );
        if (slash == copy) break;
        slash = strrchr( copy, '/' );
    }

    free( copy );
    return STATUS_OBJECT_PATH_NOT_FOUND;
}

static void free_parsed_filters( struct parsed_filter *filters, UINT32 count )
{
    UINT32 i, j;

    if (!filters) return;
    for (i = 0; i < count; i++)
    {
        for (j = 0; j < filters[i].pattern_count; j++)
            free( filters[i].patterns[j] );
        free( filters[i].patterns );
    }
    free( filters );
}

static BOOL parse_filters_blob( const char *blob, UINT32 blob_size,
                                struct parsed_filter **out_filters, UINT32 *out_count )
{
    const char *p, *end;
    struct parsed_filter *list = NULL;
    UINT32 count = 0, cap = 0;

    *out_filters = NULL;
    *out_count = 0;
    if (!blob || !blob_size) return TRUE;

    p = blob;
    end = blob + blob_size;

    while (p < end && *p)
    {
        const char *name = p;
        const char *nul = memchr( p, '\0', end - p );
        struct parsed_filter flt;
        UINT32 pat_cap = 0;

        if (!nul) break;
        p = nul + 1;

        memset( &flt, 0, sizeof(flt) );
        flt.name = name;

        while (p < end && *p)
        {
            char *conv;
            nul = memchr( p, '\0', end - p );
            if (!nul) break;
            conv = convert_win_glob( p );
            p = nul + 1;
            if (conv)
            {
                if (flt.pattern_count == pat_cap)
                {
                    UINT32 new_cap = pat_cap ? pat_cap * 2 : 4;
                    char **tmp = realloc( flt.patterns, new_cap * sizeof(*tmp) );
                    if (!tmp)
                    {
                        UINT32 k;
                        free( conv );
                        for (k = 0; k < flt.pattern_count; k++) free( flt.patterns[k] );
                        free( flt.patterns );
                        free_parsed_filters( list, count );
                        return FALSE;
                    }
                    flt.patterns = tmp;
                    pat_cap = new_cap;
                }
                flt.patterns[flt.pattern_count++] = conv;
            }
        }
        if (p < end && !*p) p++;

        if (!flt.pattern_count)
        {
            flt.patterns = malloc( sizeof(*flt.patterns) );
            if (!flt.patterns || !(flt.patterns[0] = strdup( "*" )))
            {
                free( flt.patterns );
                free_parsed_filters( list, count );
                return FALSE;
            }
            flt.pattern_count = 1;
        }

        if (count == cap)
        {
            UINT32 new_cap = cap ? cap * 2 : 4;
            struct parsed_filter *tmp = realloc( list, new_cap * sizeof(*tmp) );
            if (!tmp)
            {
                UINT32 k;
                for (k = 0; k < flt.pattern_count; k++) free( flt.patterns[k] );
                free( flt.patterns );
                free_parsed_filters( list, count );
                return FALSE;
            }
            list = tmp;
            cap = new_cap;
        }
        list[count++] = flt;
    }

    *out_filters = list;
    *out_count = count;
    return TRUE;
}

static BOOL append_single_filter_struct( DBusMessageIter *parent, const struct parsed_filter *flt )
{
    DBusMessageIter fstruct, pat_arr, pstruct;
    UINT32 j;

    if (!p_dbus_message_iter_open_container( parent, DBUS_TYPE_STRUCT, NULL, &fstruct ))
        return FALSE;
    if (!p_dbus_message_iter_append_basic( &fstruct, DBUS_TYPE_STRING, &flt->name ))
        goto fail_fstruct;
    if (!p_dbus_message_iter_open_container( &fstruct, DBUS_TYPE_ARRAY, "(us)", &pat_arr ))
        goto fail_fstruct;

    for (j = 0; j < flt->pattern_count; j++)
    {
        dbus_uint32_t kind = 0; /* glob pattern */
        const char *pat = flt->patterns[j];

        if (!p_dbus_message_iter_open_container( &pat_arr, DBUS_TYPE_STRUCT, NULL, &pstruct ))
        {
            p_dbus_message_iter_abandon_container_if_open( &fstruct, &pat_arr );
            goto fail_fstruct;
        }
        if (!p_dbus_message_iter_append_basic( &pstruct, DBUS_TYPE_UINT32, &kind ) ||
            !p_dbus_message_iter_append_basic( &pstruct, DBUS_TYPE_STRING, &pat ) ||
            !p_dbus_message_iter_close_container( &pat_arr, &pstruct ))
        {
            p_dbus_message_iter_abandon_container_if_open( &pat_arr, &pstruct );
            p_dbus_message_iter_abandon_container_if_open( &fstruct, &pat_arr );
            goto fail_fstruct;
        }
    }

    if (!p_dbus_message_iter_close_container( &fstruct, &pat_arr ))
        goto fail_fstruct;
    if (!p_dbus_message_iter_close_container( parent, &fstruct ))
        return FALSE;
    return TRUE;

fail_fstruct:
    p_dbus_message_iter_abandon_container_if_open( parent, &fstruct );
    return FALSE;
}

static BOOL append_dict_filters( DBusMessageIter *dict, const struct parsed_filter *filters,
                                 UINT32 filter_count )
{
    DBusMessageIter entry, variant, arr;
    const char *key = "filters";
    UINT32 i;

    if (!p_dbus_message_iter_open_container( dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry ))
        return FALSE;
    if (!p_dbus_message_iter_append_basic( &entry, DBUS_TYPE_STRING, &key ))
        goto fail;
    if (!p_dbus_message_iter_open_container( &entry, DBUS_TYPE_VARIANT, "a(sa(us))", &variant ))
        goto fail;
    if (!p_dbus_message_iter_open_container( &variant, DBUS_TYPE_ARRAY, "(sa(us))", &arr ))
    {
        p_dbus_message_iter_abandon_container_if_open( &entry, &variant );
        goto fail;
    }

    for (i = 0; i < filter_count; i++)
    {
        if (!append_single_filter_struct( &arr, &filters[i] ))
        {
            p_dbus_message_iter_abandon_container_if_open( &variant, &arr );
            p_dbus_message_iter_abandon_container_if_open( &entry, &variant );
            goto fail;
        }
    }

    if (!p_dbus_message_iter_close_container( &variant, &arr ))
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

static BOOL append_dict_current_filter( DBusMessageIter *dict, const struct parsed_filter *flt )
{
    DBusMessageIter entry, variant;
    const char *key = "current_filter";

    if (!p_dbus_message_iter_open_container( dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry ))
        return FALSE;
    if (!p_dbus_message_iter_append_basic( &entry, DBUS_TYPE_STRING, &key ))
        goto fail;
    if (!p_dbus_message_iter_open_container( &entry, DBUS_TYPE_VARIANT, "(sa(us))", &variant ))
        goto fail;
    if (!append_single_filter_struct( &variant, flt ))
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

static int hex_val( char c )
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static char *decode_file_uri( const char *uri )
{
    const char *src;
    char *out, *dst;

    if (!uri) return NULL;
    if (!strncasecmp( uri, "file://localhost/", 17 ))
        src = uri + 16;
    else if (!strncasecmp( uri, "file:///", 8 ))
        src = uri + 7;
    else
        return NULL;

    out = malloc( strlen(src) + 1 );
    if (!out) return NULL;
    dst = out;

    while (*src)
    {
        if (src[0] == '%' && src[1] && src[2])
        {
            int hi = hex_val( src[1] );
            int lo = hex_val( src[2] );
            if (hi >= 0 && lo >= 0)
            {
                unsigned char byte = (unsigned char)((hi << 4) | lo);
                if (!byte)
                {
                    free( out );
                    return NULL;
                }
                *dst++ = (char)byte;
                src += 3;
                continue;
            }
        }
        *dst++ = *src++;
    }
    *dst = '\0';
    return out;
}

struct file_chooser_parse_ctx
{
    struct portal_file_chooser_params *params;
    const struct parsed_filter *filters;
    UINT32 filter_count;
};

static NTSTATUS parse_file_chooser_results( DBusMessageIter *results_dict, void *arg )
{
    struct file_chooser_parse_ctx *ctx = arg;
    struct portal_file_chooser_params *params = ctx->params;
    DBusMessageIter dict_iter;
    WCHAR *out_buf = NULL;
    UINT32 out_len = 0, out_cap = 0, count = 0, seen_uris = 0;

    p_dbus_message_iter_recurse( results_dict, &dict_iter );
    while (p_dbus_message_iter_get_arg_type( &dict_iter ) == DBUS_TYPE_DICT_ENTRY)
    {
        DBusMessageIter entry, variant;
        const char *key = NULL;

        p_dbus_message_iter_recurse( &dict_iter, &entry );
        if (p_dbus_message_iter_get_arg_type( &entry ) == DBUS_TYPE_STRING)
        {
            p_dbus_message_iter_get_basic( &entry, &key );
            if (key && p_dbus_message_iter_next( &entry ) &&
                p_dbus_message_iter_get_arg_type( &entry ) == DBUS_TYPE_VARIANT)
            {
                p_dbus_message_iter_recurse( &entry, &variant );

                if (!strcmp( key, "uris" ) &&
                    p_dbus_message_iter_get_arg_type( &variant ) == DBUS_TYPE_ARRAY)
                {
                    DBusMessageIter uri_iter;
                    p_dbus_message_iter_recurse( &variant, &uri_iter );
                    while (p_dbus_message_iter_get_arg_type( &uri_iter ) == DBUS_TYPE_STRING)
                    {
                        const char *uri = NULL;
                        char *unix_path;

                        seen_uris++;
                        p_dbus_message_iter_get_basic( &uri_iter, &uri );
                        unix_path = decode_file_uri( uri );
                        if (unix_path)
                        {
                            WCHAR *dos_path = NULL;
                            NTSTATUS st = unix_path_to_dos( unix_path, &dos_path );
                            if (st == STATUS_SUCCESS && dos_path)
                            {
                                UINT32 dlen = (UINT32)wcslen( dos_path ) + 1;
                                if (out_len + dlen + 1 > out_cap)
                                {
                                    UINT32 new_cap = out_cap ? out_cap * 2 : 1024;
                                    WCHAR *tmp;
                                    while (new_cap < out_len + dlen + 1) new_cap *= 2;
                                    tmp = realloc( out_buf, new_cap * sizeof(WCHAR) );
                                    if (!tmp)
                                    {
                                        free( dos_path );
                                        free( unix_path );
                                        free( out_buf );
                                        return STATUS_NO_MEMORY;
                                    }
                                    out_buf = tmp;
                                    out_cap = new_cap;
                                }
                                memcpy( out_buf + out_len, dos_path, dlen * sizeof(WCHAR) );
                                out_len += dlen;
                                count++;
                            }
                            else
                            {
                                WARN( "failed to convert %s to DOS path: %#x\n",
                                      debugstr_a(unix_path), st );
                            }
                            free( dos_path );
                            free( unix_path );
                        }
                        else
                        {
                            WARN( "ignoring non-file URI from portal: %s\n", debugstr_a(uri) );
                        }
                        p_dbus_message_iter_next( &uri_iter );
                    }
                }
                else if (!strcmp( key, "current_filter" ) &&
                         p_dbus_message_iter_get_arg_type( &variant ) == DBUS_TYPE_STRUCT)
                {
                    DBusMessageIter fstruct;
                    const char *fname = NULL;
                    char **resp_pats = NULL;
                    UINT32 resp_pat_count = 0, resp_pat_cap = 0;
                    UINT32 i;
                    BOOL matched = FALSE;

                    p_dbus_message_iter_recurse( &variant, &fstruct );
                    if (p_dbus_message_iter_get_arg_type( &fstruct ) == DBUS_TYPE_STRING)
                    {
                        p_dbus_message_iter_get_basic( &fstruct, &fname );
                        if (p_dbus_message_iter_next( &fstruct ) &&
                            p_dbus_message_iter_get_arg_type( &fstruct ) == DBUS_TYPE_ARRAY)
                        {
                            DBusMessageIter pat_arr;
                            p_dbus_message_iter_recurse( &fstruct, &pat_arr );
                            while (p_dbus_message_iter_get_arg_type( &pat_arr ) == DBUS_TYPE_STRUCT)
                            {
                                DBusMessageIter pstruct;
                                dbus_uint32_t kind = ~0u;
                                const char *pat = NULL;

                                p_dbus_message_iter_recurse( &pat_arr, &pstruct );
                                if (p_dbus_message_iter_get_arg_type( &pstruct ) == DBUS_TYPE_UINT32)
                                {
                                    p_dbus_message_iter_get_basic( &pstruct, &kind );
                                    if (kind == 0 && p_dbus_message_iter_next( &pstruct ) &&
                                        p_dbus_message_iter_get_arg_type( &pstruct ) == DBUS_TYPE_STRING)
                                    {
                                        p_dbus_message_iter_get_basic( &pstruct, &pat );
                                        if (pat && pat[0])
                                        {
                                            char *norm = normalize_portal_glob( pat );
                                            if (norm)
                                            {
                                                if (resp_pat_count == resp_pat_cap)
                                                {
                                                    UINT32 new_cap = resp_pat_cap ? resp_pat_cap * 2 : 4;
                                                    char **tmp = realloc( resp_pats, new_cap * sizeof(*tmp) );
                                                    if (tmp)
                                                    {
                                                        resp_pats = tmp;
                                                        resp_pat_cap = new_cap;
                                                    }
                                                }
                                                if (resp_pat_count < resp_pat_cap)
                                                    resp_pats[resp_pat_count++] = norm;
                                                else
                                                    free( norm );
                                            }
                                        }
                                    }
                                }
                                p_dbus_message_iter_next( &pat_arr );
                            }
                        }

                        if (ctx->filters)
                        {
                            /* Pass 1: exact name + normalized patterns match (disambiguates duplicate names). */
                            if (fname && resp_pat_count > 0)
                            {
                                for (i = 0; i < ctx->filter_count; i++)
                                {
                                    if (!strcmp( ctx->filters[i].name, fname ) &&
                                        filter_patterns_match( &ctx->filters[i], resp_pats, resp_pat_count ))
                                    {
                                        params->current_filter = i;
                                        matched = TRUE;
                                        break;
                                    }
                                }
                            }
                            /* Pass 2: exact display name match. */
                            if (!matched && fname)
                            {
                                for (i = 0; i < ctx->filter_count; i++)
                                {
                                    if (!strcmp( ctx->filters[i].name, fname ))
                                    {
                                        params->current_filter = i;
                                        matched = TRUE;
                                        break;
                                    }
                                }
                            }
                            /* Pass 3: normalized pattern list match (handles backends that modify filter labels). */
                            if (!matched && resp_pat_count > 0)
                            {
                                for (i = 0; i < ctx->filter_count; i++)
                                {
                                    if (filter_patterns_match( &ctx->filters[i], resp_pats, resp_pat_count ))
                                    {
                                        params->current_filter = i;
                                        break;
                                    }
                                }
                            }
                        }
                    }

                    for (i = 0; i < resp_pat_count; i++)
                        free( resp_pats[i] );
                    free( resp_pats );
                }
            }
        }
        p_dbus_message_iter_next( &dict_iter );
    }

    if (!count)
    {
        free( out_buf );
        if (seen_uris)
        {
            WARN( "portal returned %u URI(s) but none could be converted to DOS paths\n", seen_uris );
            return STATUS_UNSUCCESSFUL;
        }
        return STATUS_CANCELLED;
    }

    /* Double-NUL terminate */
    out_buf[out_len++] = 0;

    if (params->results_buf && params->results_len && *params->results_len >= out_len)
    {
        memcpy( params->results_buf, out_buf, out_len * sizeof(WCHAR) );
        *params->results_len = out_len;
        if (params->result_count) *params->result_count = count;
        free( out_buf );
        return STATUS_SUCCESS;
    }

    if (params->results_len) *params->results_len = out_len;
    if (params->result_count) *params->result_count = count;

    if (stash_pending_result( params->cancel_cookie, out_buf, out_len, count ))
        return STATUS_BUFFER_TOO_SMALL;

    free( out_buf );
    return STATUS_NO_MEMORY;
}

static NTSTATUS portal_file_chooser( void *args )
{
    struct portal_file_chooser_params *params = args;
    DBusConnection *conn = NULL;
    DBusMessage *call = NULL;
    DBusMessageIter iter, dict;
    const char *parent_window, *title, *method;
    char *unix_folder = NULL, *unix_file = NULL;
    struct parsed_filter *filters = NULL;
    UINT32 filter_count = 0;
    char token[64], pred_path[256], match_rule[512];
    struct active_portal_request active_req;
    struct file_chooser_parse_ctx parse_ctx;
    BOOL req_registered = FALSE;
    BOOL is_dir, is_save;
    NTSTATUS status;

    if (!params) return STATUS_INVALID_PARAMETER;

    if (params->cancel_cookie)
    {
        register_active_request( &active_req, params->cancel_cookie );
        req_registered = TRUE;
    }

    if (req_registered && is_request_cancelled( &active_req ))
    {
        status = STATUS_CANCELLED;
        goto cleanup;
    }

    is_dir = !!(params->flags & WINE_PORTAL_CHOOSER_DIRECTORY);
    is_save = !is_dir && !!(params->flags & WINE_PORTAL_CHOOSER_SAVE);

    parent_window = params->parent_window ? params->parent_window : "";
    if (params->title && params->title[0])
        title = params->title;
    else if (is_dir)
        title = "Select Folder";
    else if (is_save)
        title = "Save File";
    else
        title = "Open File";
    method = is_save ? "SaveFile" : "OpenFile";

    conn = open_session_bus();
    if (!conn)
    {
        status = STATUS_NOT_SUPPORTED;
        goto cleanup;
    }

    if (!is_dir && !parse_filters_blob( params->filters_blob, params->filters_blob_size,
                                        &filters, &filter_count ))
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    if (is_save && params->initial_file && params->initial_file[0])
    {
        char *tmp_unix = NULL;
        struct stat st;
        if (!ntdll_get_unix_file_name( params->initial_file, &tmp_unix, FILE_OPEN ) &&
            tmp_unix && !stat( tmp_unix, &st ) && !S_ISDIR( st.st_mode ))
        {
            unix_file = tmp_unix;
        }
        else
            free( tmp_unix );
    }

    if (!(is_save && unix_file) && params->initial_folder && params->initial_folder[0])
    {
        char *tmp_unix = NULL;
        struct stat st;
        if (!ntdll_get_unix_file_name( params->initial_folder, &tmp_unix, FILE_OPEN ) &&
            tmp_unix && !stat( tmp_unix, &st ) && S_ISDIR( st.st_mode ))
        {
            unix_folder = tmp_unix;
        }
        else
            free( tmp_unix );
    }

    if (!build_request_token( conn, token, sizeof(token), pred_path, sizeof(pred_path),
                              match_rule, sizeof(match_rule) ))
    {
        status = STATUS_UNSUCCESSFUL;
        goto cleanup;
    }

    call = p_dbus_message_new_method_call( PORTAL_BUS_NAME, PORTAL_OBJECT_PATH,
                                           PORTAL_FILE_CHOOSER_IFACE, method );
    if (!call)
    {
        status = STATUS_NO_MEMORY;
        goto cleanup;
    }

    p_dbus_message_iter_init_append( call, &iter );
    if (!p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_STRING, &parent_window ) ||
        !p_dbus_message_iter_append_basic( &iter, DBUS_TYPE_STRING, &title ) ||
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
        !append_dict_bool( &dict, "modal", !!(params->flags & WINE_PORTAL_CHOOSER_MODAL) ))
        goto fail_dict;

    if (params->accept_label && params->accept_label[0] &&
        !append_dict_string( &dict, "accept_label", params->accept_label ))
        goto fail_dict;

    if (is_save)
    {
        if (unix_file)
        {
            /* Per FileChooser portal backends (KDE/GTK/GNOME), current_file
             * conflicts with current_folder/current_name; send exclusively. */
            if (!append_dict_byte_array( &dict, "current_file", unix_file ))
                goto fail_dict;
        }
        else
        {
            if (params->initial_name && params->initial_name[0] &&
                !append_dict_string( &dict, "current_name", params->initial_name ))
                goto fail_dict;
            if (unix_folder && !append_dict_byte_array( &dict, "current_folder", unix_folder ))
                goto fail_dict;
        }
    }
    else
    {
        if (!append_dict_bool( &dict, "multiple", !!(params->flags & WINE_PORTAL_CHOOSER_MULTIPLE) ) ||
            !append_dict_bool( &dict, "directory", is_dir ))
            goto fail_dict;
        if (unix_folder && !append_dict_byte_array( &dict, "current_folder", unix_folder ))
            goto fail_dict;
    }

    if (!is_dir && filter_count > 0)
    {
        if (!append_dict_filters( &dict, filters, filter_count ))
            goto fail_dict;
        if (params->current_filter < filter_count &&
            !append_dict_current_filter( &dict, &filters[params->current_filter] ))
            goto fail_dict;
    }

    if (!p_dbus_message_iter_close_container( &iter, &dict ))
        goto fail_dict;

    if (req_registered && is_request_cancelled( &active_req ))
    {
        status = STATUS_CANCELLED;
        goto cleanup;
    }

    parse_ctx.params = params;
    parse_ctx.filters = filters;
    parse_ctx.filter_count = filter_count;

    TRACE( "FileChooser.%s(parent=%s, title=%s, flags=%#x, filters=%u)\n",
           method, debugstr_a(parent_window), debugstr_a(title), params->flags, filter_count );
    status = portal_send_and_wait( conn, call, pred_path, match_rule, -1,
                                   req_registered ? &active_req : NULL,
                                   parse_file_chooser_results, &parse_ctx );

cleanup:
    if (req_registered) unregister_active_request( &active_req );
    if (call) p_dbus_message_unref( call );
    free_parsed_filters( filters, filter_count );
    free( unix_folder );
    free( unix_file );
    close_session_bus( conn );
    return status;

fail_dict:
    p_dbus_message_iter_abandon_container_if_open( &iter, &dict );
    status = STATUS_NO_MEMORY;
    goto cleanup;
}

static NTSTATUS portal_fetch_results( void *args )
{
    const struct portal_fetch_results_params *params = args;
    struct pending_portal_result **pp, *item = NULL;

    if (!params || !params->cancel_cookie) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &portal_state_mutex );
    for (pp = &pending_results; *pp; pp = &(*pp)->next)
    {
        if ((*pp)->cookie == params->cancel_cookie)
        {
            item = *pp;
            *pp = item->next;
            break;
        }
    }
    pthread_mutex_unlock( &portal_state_mutex );

    if (!item) return STATUS_OBJECT_NAME_NOT_FOUND;

    if (!params->results_buf)
    {
        free( item->buf );
        free( item );
        return STATUS_SUCCESS;
    }

    if (!params->results_len || *params->results_len < item->len)
    {
        if (params->results_len) *params->results_len = item->len;
        if (params->result_count) *params->result_count = item->count;
        pthread_mutex_lock( &portal_state_mutex );
        item->next = pending_results;
        pending_results = item;
        pthread_mutex_unlock( &portal_state_mutex );
        return STATUS_BUFFER_TOO_SMALL;
    }

    memcpy( params->results_buf, item->buf, item->len * sizeof(WCHAR) );
    *params->results_len = item->len;
    if (params->result_count) *params->result_count = item->count;
    free( item->buf );
    free( item );
    return STATUS_SUCCESS;
}

static NTSTATUS portal_cancel( void *args )
{
    const struct portal_cancel_params *params = args;
    struct active_portal_request *req;

    if (!params || !params->cancel_cookie) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &portal_state_mutex );
    for (req = active_requests; req; req = req->next)
    {
        if (req->cookie == params->cancel_cookie)
        {
            req->cancelled = TRUE;
            break;
        }
    }
    pthread_mutex_unlock( &portal_state_mutex );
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
    TRACE( "DBus support not compiled in\n" );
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
