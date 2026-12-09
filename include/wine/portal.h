/*
 * Internal XDG Desktop Portal helpers exported by shell32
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

#ifndef __WINE_PORTAL_H
#define __WINE_PORTAL_H

#include <windef.h>
#include <winternl.h>

/* Flags for __wine_portal_open_file */
#define WINE_PORTAL_OPEN_DIRECTORY_ONLY  0x0001  /* Require target is a directory (O_DIRECTORY) */
#define WINE_PORTAL_OPEN_WRITABLE        0x0002  /* Pass writable=true option */
#define WINE_PORTAL_OPEN_ASK             0x0004  /* Pass ask=true option */

/* Flags for __wine_portal_file_chooser */
#define WINE_PORTAL_CHOOSER_SAVE         0x0001  /* SaveFile instead of OpenFile */
#define WINE_PORTAL_CHOOSER_MULTIPLE     0x0002  /* multiple=true */
#define WINE_PORTAL_CHOOSER_DIRECTORY    0x0004  /* directory=true (folder picker) */
#define WINE_PORTAL_CHOOSER_MODAL        0x0008  /* modal=true */

struct wine_portal_filter
{
    const WCHAR *name;   /* Display name, e.g. L"Text Files (*.txt)" */
    const WCHAR *spec;   /* Semicolon-delimited Windows globs, e.g. L"*.txt;*.log" */
};

struct wine_portal_file_chooser_args
{
    HWND hwnd_owner;
    DWORD flags;
    const WCHAR *title;
    const WCHAR *accept_label;
    const WCHAR *initial_folder;          /* DOS path (optional) */
    const WCHAR *initial_name;            /* Basename for SaveFile (optional) */
    const WCHAR *initial_file;            /* Full DOS path for SaveFile (optional) */
    const struct wine_portal_filter *filters;
    UINT filter_count;
    UINT current_filter;                  /* 0-based input & output selected filter index */
    WCHAR *results;                       /* Output: double-NUL terminated list of DOS paths (HeapAlloc on process heap) */
    UINT result_count;                    /* Output: number of paths returned */
};

/* Return values:
 *   STATUS_SUCCESS               - Portal succeeded
 *   STATUS_CANCELLED             - User explicitly cancelled portal UI (do NOT fall back)
 *   STATUS_NOT_SUPPORTED         - Portal/D-Bus unavailable or disabled (fall back)
 *   STATUS_UNSUCCESSFUL          - Portal returned error response=2 or failed (fall back)
 *   STATUS_OBJECT_NAME_NOT_FOUND - Path does not exist / cannot map to Unix path
 */
NTSTATUS CDECL __wine_portal_open_file( HWND hwnd, const WCHAR *dos_path, DWORD flags );
NTSTATUS CDECL __wine_portal_open_directory( HWND hwnd, const WCHAR *dos_path );
NTSTATUS CDECL __wine_portal_open_uri( HWND hwnd, const WCHAR *uri );
NTSTATUS CDECL __wine_portal_file_chooser( struct wine_portal_file_chooser_args *args );

#endif /* __WINE_PORTAL_H */
