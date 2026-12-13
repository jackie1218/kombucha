/*
 * Copyright 2006 Alexandre Julliard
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
#include "winreg.h"
#include "winerror.h"
#include "shellapi.h"
#include "shlwapi.h"
#include "intshcut.h"
#include "winuser.h"
#include "commctrl.h"
#include "prsht.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(url);

/***********************************************************************
 * AddMIMEFileTypesPS (URL.@)
 *
 * Build and Manage a Filetype-Association Property Sheet
 *
 * PARAMS
 *  unknown1 [I] Pointer to an Read-Only Area
 *  lppsh    [I] PTR to the target PropertySheetHeader (ANSI)
 *
 * RETURNS
 *  Success: 0
 *
 */
DWORD WINAPI AddMIMEFileTypesPS(VOID * unknown1, LPPROPSHEETHEADERA lppsh)
{
    FIXME("(%p, %p): stub!\n", unknown1, lppsh);
    return 0;
}

/***********************************************************************
 * InetIsOffline    (URL.@)
 *
 */
BOOL WINAPI InetIsOffline(DWORD flags)
{
    FIXME("(%08lx): stub!\n", flags);

    return FALSE;
}

/***********************************************************************
 * FileProtocolHandlerA    (URL.@)
 *
 * Handles a URL given to it and executes it.
 *
 * HWND hWnd - Parent Window
 * HINSTANCE hInst - ignored
 * LPCSTR pszUrl - The URL that needs to be handled
 * int nShowCmd - How to display the operation.
 */

void WINAPI FileProtocolHandlerA(HWND hWnd, HINSTANCE hInst, LPCSTR pszUrl, int nShowCmd)
{
    CHAR pszPath[MAX_PATH];
    DWORD size = MAX_PATH;
    HRESULT createpath = PathCreateFromUrlA(pszUrl,pszPath,&size,0);

    TRACE("(%p, %s, %d)\n",hWnd,debugstr_a(pszUrl),nShowCmd);

    ShellExecuteA(hWnd, NULL, createpath==S_OK ? pszPath : pszUrl, NULL, NULL, nShowCmd);
}

/***********************************************************************
 * OpenURLA    (URL.@)
 *
 */
void WINAPI OpenURLA(HWND hwnd, HINSTANCE inst, LPCSTR cmdline, INT show)
{
    FIXME("(%p, %p, %s, %d): stub!\n", hwnd, inst, debugstr_a(cmdline), show);
}

/***********************************************************************
 * TelnetProtocolHandlerA    (URL.@)
 *
 */

HRESULT WINAPI TelnetProtocolHandlerA(HWND hWnd, HINSTANCE hInst, LPSTR lpStr, int nShowCmd)
{
    FIXME("(%p, %p, %s, %d): stub!\n", hWnd, hInst, debugstr_a(lpStr), nShowCmd);

    return E_NOTIMPL;
}

void WINAPI MailToProtocolHandlerA(HWND hwnd, HINSTANCE inst, LPCSTR url, int show_cmd)
{
    FIXME("(%p, %p, %s, %d): stub!\n", hwnd, inst, debugstr_a(url), show_cmd);
}

HRESULT WINAPI TranslateURLA(LPCSTR url, DWORD flags, LPSTR *translated)
{
    FIXME("(%s, %#lx, %p): stub!\n", debugstr_a(url), flags, translated);

    if (!url || !translated)
        return E_INVALIDARG;

    *translated = NULL;
    return S_FALSE;
}

HRESULT WINAPI TranslateURLW(LPCWSTR url, DWORD flags, LPWSTR *translated)
{
    FIXME("(%s, %#lx, %p): stub!\n", debugstr_w(url), flags, translated);

    if (!url || !translated)
        return E_INVALIDARG;

    *translated = NULL;
    return S_FALSE;
}

HRESULT WINAPI MIMEAssociationDialogA(HWND parent, DWORD flags, LPCSTR file, LPCSTR mime,
        LPSTR app_buf, UINT app_buf_len)
{
    FIXME("(%p, %#lx, %s, %s, %p, %u): stub!\n", parent, flags, debugstr_a(file),
          debugstr_a(mime), app_buf, app_buf_len);
    if (app_buf && app_buf_len) app_buf[0] = 0;
    return S_FALSE;
}

HRESULT WINAPI MIMEAssociationDialogW(HWND parent, DWORD flags, LPCWSTR file, LPCWSTR mime,
        LPWSTR app_buf, UINT app_buf_len)
{
    FIXME("(%p, %#lx, %s, %s, %p, %u): stub!\n", parent, flags, debugstr_w(file),
          debugstr_w(mime), app_buf, app_buf_len);
    if (app_buf && app_buf_len) app_buf[0] = 0;
    return S_FALSE;
}

HRESULT WINAPI URLAssociationDialogA(HWND parent, DWORD flags, LPCSTR file, LPCSTR url,
        LPSTR app_buf, UINT app_buf_len)
{
    FIXME("(%p, %#lx, %s, %s, %p, %u): stub!\n", parent, flags, debugstr_a(file),
          debugstr_a(url), app_buf, app_buf_len);
    if (app_buf && app_buf_len) app_buf[0] = 0;
    return S_FALSE;
}

HRESULT WINAPI URLAssociationDialogW(HWND parent, DWORD flags, LPCWSTR file, LPCWSTR url,
        LPWSTR app_buf, UINT app_buf_len)
{
    FIXME("(%p, %#lx, %s, %s, %p, %u): stub!\n", parent, flags, debugstr_w(file),
          debugstr_w(url), app_buf, app_buf_len);
    if (app_buf && app_buf_len) app_buf[0] = 0;
    return S_FALSE;
}
