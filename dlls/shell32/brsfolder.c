/*
 * Copyright 1999 Juergen Schmied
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

#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "wine/debug.h"
#include "pidl.h"
#include "shell32_main.h"
#include "shellapi.h"
#include "shlwapi.h"
#include "wine/portal.h"

WINE_DEFAULT_DEBUG_CHANNEL(shell);

static WCHAR *resolve_root_folder_path( LPBROWSEINFOW lpbi )
{
    WCHAR *root_path = NULL;

    if (!lpbi->pidlRoot) return NULL;

    if (IS_INTRESOURCE(lpbi->pidlRoot))
    {
        LPITEMIDLIST csidl_pidl = NULL;
        if (lpbi->ulFlags & BIF_NEWDIALOGSTYLE)
            return NULL;
        if (SUCCEEDED(SHGetFolderLocation( NULL, LOWORD(lpbi->pidlRoot), NULL, 0, &csidl_pidl )) && csidl_pidl)
        {
            if (FAILED(SHGetNameFromIDList( csidl_pidl, SIGDN_FILESYSPATH, &root_path )))
                root_path = NULL;
            ILFree( csidl_pidl );
        }
        return root_path;
    }

    if (FAILED(SHGetNameFromIDList( lpbi->pidlRoot, SIGDN_FILESYSPATH, &root_path )))
        return NULL;

    return root_path;
}

/*************************************************************************
 * SHBrowseForFolderA [SHELL32.@]
 * SHBrowseForFolder  [SHELL32.@]
 */
LPITEMIDLIST WINAPI SHBrowseForFolderA( LPBROWSEINFOA lpbi )
{
    BROWSEINFOW bi;
    LPITEMIDLIST lpid;
    INT len;
    LPWSTR title = NULL;

    TRACE( "%p\n", lpbi );

    bi.hwndOwner = lpbi->hwndOwner;
    bi.pidlRoot = lpbi->pidlRoot;
    if (lpbi->pszDisplayName)
    {
        bi.pszDisplayName = calloc( MAX_PATH, sizeof(WCHAR) );
        if (!bi.pszDisplayName) return NULL;
    }
    else
        bi.pszDisplayName = NULL;

    if (lpbi->lpszTitle)
    {
        len = MultiByteToWideChar( CP_ACP, 0, lpbi->lpszTitle, -1, NULL, 0 );
        if (len > 0 && (title = malloc( len * sizeof(WCHAR) )))
            MultiByteToWideChar( CP_ACP, 0, lpbi->lpszTitle, -1, title, len );
    }

    bi.lpszTitle = title;
    bi.ulFlags = lpbi->ulFlags;
    bi.lpfn = lpbi->lpfn;
    bi.lParam = lpbi->lParam;
    bi.iImage = lpbi->iImage;
    lpid = SHBrowseForFolderW( &bi );
    if (bi.pszDisplayName)
    {
        if (lpid)
            WideCharToMultiByte( CP_ACP, 0, bi.pszDisplayName, -1,
                                 lpbi->pszDisplayName, MAX_PATH, 0, NULL );
        free( bi.pszDisplayName );
    }
    free( title );
    lpbi->iImage = bi.iImage;
    return lpid;
}

/*************************************************************************
 * SHBrowseForFolderW [SHELL32.@]
 *
 * NOTES
 *  crashes when passed a null pointer
 */
LPITEMIDLIST WINAPI SHBrowseForFolderW( LPBROWSEINFOW lpbi )
{
    struct wine_portal_file_chooser_args args;
    WCHAR *root_path;
    NTSTATUS status;
    LPITEMIDLIST pidl;
    size_t len;

    TRACE( "%p (hwnd=%p flags=%#x title=%s)\n",
           lpbi, lpbi->hwndOwner, lpbi->ulFlags, debugstr_w(lpbi->lpszTitle) );

    if (lpbi->lpfn)
        WARN( "BFFCALLBACK %p is not supported by XDG Desktop Portal folder chooser\n", lpbi->lpfn );
    if (lpbi->ulFlags & BIF_BROWSEINCLUDEFILES)
        WARN( "BIF_BROWSEINCLUDEFILES is approximated as folder selection via XDG Desktop Portal\n" );
    if (lpbi->ulFlags & (BIF_BROWSEFORCOMPUTER | BIF_BROWSEFORPRINTER))
        WARN( "flags %#x are not natively supported by XDG Desktop Portal\n",
              lpbi->ulFlags & (BIF_BROWSEFORCOMPUTER | BIF_BROWSEFORPRINTER) );

    root_path = resolve_root_folder_path( lpbi );

    memset( &args, 0, sizeof(args) );
    args.hwnd_owner = lpbi->hwndOwner;
    args.flags = WINE_PORTAL_CHOOSER_DIRECTORY | WINE_PORTAL_CHOOSER_MODAL;
    args.title = (lpbi->lpszTitle && lpbi->lpszTitle[0]) ? lpbi->lpszTitle : L"Browse For Folder";
    args.initial_folder = (root_path && root_path[0]) ? root_path : NULL;

    status = __wine_portal_file_chooser( &args );
    CoTaskMemFree( root_path );

    if (status == STATUS_CANCELLED)
    {
        if (args.results)
            HeapFree( GetProcessHeap(), 0, args.results );
        return NULL;
    }

    if (status != STATUS_SUCCESS || !args.results || !args.results[0])
    {
        WARN( "XDG Desktop Portal folder chooser failed (status=%#lx); returning NULL without Win32 fallback\n",
              status );
        if (args.results)
            HeapFree( GetProcessHeap(), 0, args.results );
        return NULL;
    }

    len = wcslen( args.results );
    while (len > 3 && args.results[len - 1] == '\\')
        args.results[--len] = 0;

    pidl = ILCreateFromPathW( args.results );
    if (!pidl)
    {
        ERR( "ILCreateFromPathW(%s) failed\n", debugstr_w(args.results) );
        HeapFree( GetProcessHeap(), 0, args.results );
        return NULL;
    }

    if (lpbi->pszDisplayName)
    {
        const WCHAR *name = PathFindFileNameW( args.results );
        if (!name || !name[0]) name = args.results;
        lstrcpynW( lpbi->pszDisplayName, name, MAX_PATH );
    }

    HeapFree( GetProcessHeap(), 0, args.results );
    return pidl;
}
