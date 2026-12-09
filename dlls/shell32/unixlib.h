/*
 * shell32 Unix library interface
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

#ifndef __WINE_SHELL32_UNIXLIB_H
#define __WINE_SHELL32_UNIXLIB_H

#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "wine/unixlib.h"

struct portal_open_file_params
{
    const char *parent_window;   /* UTF-8: "x11:<hex>" or "" */
    const WCHAR *dos_path;       /* Absolute DOS path */
    UINT32 flags;                /* WINE_PORTAL_OPEN_* */
};

struct portal_open_directory_params
{
    const char *parent_window;
    const WCHAR *dos_path;       /* Absolute DOS path of item to reveal/select */
};

struct portal_open_uri_params
{
    const char *parent_window;
    const char *uri;             /* UTF-8 RFC 3986 URI (non-file://) */
};

/* Serialized filter array layout for clean native + WoW64 marshaling:
 * A single flat UTF-8 buffer of filter groups:
 *   "<name>\0<pattern1>\0<pattern2>\0\0<name2>\0...\0\0\0"
 * Each filter starts with its UTF-8 display name, followed by one or more
 * NUL-terminated raw Windows glob patterns, terminated by an empty string.
 * An empty display name terminates the entire filter list.
 */
struct portal_file_chooser_params
{
    UINT64 cancel_cookie;        /* In: unique non-zero token for cancel/fetch */
    const char *parent_window;
    const char *title;           /* UTF-8 */
    const char *accept_label;    /* UTF-8 or NULL */
    const WCHAR *initial_folder; /* Absolute DOS path or NULL */
    const char *initial_name;    /* UTF-8 basename or NULL */
    const WCHAR *initial_file;   /* Absolute DOS path or NULL */
    const char *filters_blob;    /* Serialized filters or NULL */
    UINT32 filters_blob_size;
    UINT32 current_filter;       /* In/Out: 0-based index (UINT32_MAX if none) */
    UINT32 flags;                /* WINE_PORTAL_CHOOSER_* */
    WCHAR *results_buf;          /* Out: caller-provided buffer for double-NUL DOS paths */
    UINT32 *results_len;         /* In: buffer size in WCHARs; Out: required/written WCHARs */
    UINT32 *result_count;        /* Out: count of paths */
};

struct portal_fetch_results_params
{
    UINT64 cancel_cookie;        /* In: cookie returned STATUS_BUFFER_TOO_SMALL */
    WCHAR *results_buf;          /* Out: buffer of at least *results_len WCHARs, or NULL to discard */
    UINT32 *results_len;         /* In/Out: buffer size in WCHARs */
    UINT32 *result_count;        /* Out: count of paths */
};

struct portal_cancel_params
{
    UINT64 cancel_cookie;
};

enum shell32_unix_funcs
{
    unix_portal_open_file,
    unix_portal_open_directory,
    unix_portal_open_uri,
    unix_portal_file_chooser,
    unix_portal_fetch_results,
    unix_portal_cancel,
    unix_funcs_count
};

#define SHELL32_CALL( func, params ) WINE_UNIX_CALL( unix_ ## func, params )

#endif /* __WINE_SHELL32_UNIXLIB_H */
