/*
 * Undocumented SmoothScrollWindow function from COMCTL32.DLL
 *
 * Copyright 2000 Marcus Meissner <marcus@jet.franken.de>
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
 *
 * TODO
 *     - actually add smooth scrolling
 */

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "winuser.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(commctrl);

static DWORD	smoothscroll = 2;

typedef BOOL (CALLBACK *SCROLLWINDOWEXPROC)(HWND,INT,INT,LPRECT,LPRECT,HRGN,LPRECT,DWORD);
typedef struct tagSMOOTHSCROLLSTRUCT {
	DWORD			dwSize;
	DWORD			x2;
	HWND			hwnd;
	DWORD			dx;

	DWORD			dy;
	LPRECT			lpscrollrect;
	LPRECT			lpcliprect;
	HRGN			hrgnupdate;

	LPRECT			lpupdaterect;
	DWORD			flags;
	DWORD			stepinterval;
	DWORD			dx_step;

	DWORD			dy_step;
	SCROLLWINDOWEXPROC	scrollfun;	/* same parameters as ScrollWindowEx */
} SMOOTHSCROLLSTRUCT;

/**************************************************************************
 * SmoothScrollWindow [COMCTL32.382]
 *
 * Lots of magic for smooth scrolling windows.
 *
 * RETURNS
 *     Success: TRUE
 *     Failure: FALSE
 *
 * BUGS
 *     Currently only scrolls ONCE. The comctl32 implementation uses GetTickCount
 *     and what else to do smooth scrolling.
 */
BOOL WINAPI SmoothScrollWindow( const SMOOTHSCROLLSTRUCT *smooth ) {
   LPRECT	lpupdaterect = smooth->lpupdaterect;
   HRGN		hrgnupdate = smooth->hrgnupdate;
   RECT		tmprect;
   DWORD	flags = smooth->flags;

   if (smooth->dwSize!=sizeof(SMOOTHSCROLLSTRUCT))
       return FALSE;

   if (!lpupdaterect)
       lpupdaterect = &tmprect;
   SetRectEmpty(lpupdaterect);

   if (!(flags & 0x40000)) { /* no override, use system wide defaults */
       if (smoothscroll == 2) {
	   HKEY	hkey;

	   smoothscroll = 0;
	   if (!RegOpenKeyA(HKEY_CURRENT_USER,"Control Panel\\Desktop",&hkey)) {
	       DWORD	len = 4;

	       RegQueryValueExA(hkey,"SmoothScroll",0,0,(LPBYTE)&smoothscroll,&len);
	       RegCloseKey(hkey);
	   }
       }
       if (!smoothscroll)
	   flags |= 0x20000;
   }

   if (flags & 0x20000) { /* are we doing jump scrolling? */
       if ((smooth->x2 & 1) && smooth->scrollfun)
	   return smooth->scrollfun(
	       smooth->hwnd,smooth->dx,smooth->dy,smooth->lpscrollrect,
	       smooth->lpcliprect,hrgnupdate,lpupdaterect,
	       flags & 0xffff
	   );
       else
	   return ScrollWindowEx(
	       smooth->hwnd,smooth->dx,smooth->dy,smooth->lpscrollrect,
	       smooth->lpcliprect,hrgnupdate,lpupdaterect,
	       flags & 0xffff
	   );
   }

   FIXME("(hwnd=%p,flags=%lx,x2=%lx): should smooth scroll here.\n", smooth->hwnd, flags, smooth->x2);
   /* FIXME: do timer based smooth scrolling */
   if ((smooth->x2 & 1) && smooth->scrollfun)
       return smooth->scrollfun(
	   smooth->hwnd,smooth->dx,smooth->dy,smooth->lpscrollrect,
	   smooth->lpcliprect,hrgnupdate,lpupdaterect,
	   flags & 0xffff
       );
   else
       return ScrollWindowEx(
	   smooth->hwnd,smooth->dx,smooth->dy,smooth->lpscrollrect,
	   smooth->lpcliprect,hrgnupdate,lpupdaterect,
	   flags & 0xffff
       );
}

#define RMF_ZEROCURSOR     0x00000001
#define RMF_VERTICALONLY   0x00000002
#define RMF_HORIZONTALONLY 0x00000004

struct tagREADERMODEINFO;
typedef BOOL (CALLBACK *PFNREADERSCROLL)(struct tagREADERMODEINFO *, int, int);
typedef BOOL (CALLBACK *PFNTRANSLATEDISPATCH)(LPMSG);

typedef struct tagREADERMODEINFO
{
    UINT cbSize;
    HWND hwnd;
    DWORD fFlags;
    LPRECT prc;
    PFNREADERSCROLL pfnScroll;
    PFNTRANSLATEDISPATCH fFlags2;
    LPARAM lParam;
} READERMODEINFO, *PREADERMODEINFO;

/**************************************************************************
 * DoReaderMode [COMCTL32.383]
 */
void WINAPI DoReaderMode(PREADERMODEINFO prmi)
{
    RECT rc;
    POINT pt;
    MSG msg;
    BOOL done = FALSE;

    TRACE("(%p)\n", prmi);

    if (!prmi || prmi->cbSize != sizeof(READERMODEINFO) || !prmi->hwnd)
        return;

    SetCapture(prmi->hwnd);
    if (GetCapture() != prmi->hwnd)
        return;

    if (prmi->prc)
    {
        rc = *prmi->prc;
        MapWindowPoints(prmi->hwnd, NULL, (POINT *)&rc, 2);
    }
    else
    {
        GetWindowRect(prmi->hwnd, &rc);
    }

    if (prmi->fFlags & RMF_ZEROCURSOR)
        SetCursorPos((rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2);

    while (!done && GetCapture() == prmi->hwnd)
    {
        if (!PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (prmi->pfnScroll && GetCursorPos(&pt))
            {
                int dx = 0, dy = 0;

                if (!(prmi->fFlags & RMF_VERTICALONLY))
                {
                    if (pt.x < rc.left) dx = pt.x - rc.left;
                    else if (pt.x > rc.right) dx = pt.x - rc.right;
                }
                if (!(prmi->fFlags & RMF_HORIZONTALONLY))
                {
                    if (pt.y < rc.top) dy = pt.y - rc.top;
                    else if (pt.y > rc.bottom) dy = pt.y - rc.bottom;
                }
                if ((dx || dy) && !prmi->pfnScroll(prmi, dx, dy))
                    break;
            }
            WaitMessage();
            continue;
        }

        if (msg.message == WM_QUIT)
        {
            PostQuitMessage(msg.wParam);
            break;
        }

        if (prmi->fFlags2 && prmi->fFlags2(&msg))
            continue;

        switch (msg.message)
        {
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_XBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_CANCELMODE:
        case WM_CAPTURECHANGED:
            done = TRUE;
            break;
        default:
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            break;
        }
    }

    if (GetCapture() == prmi->hwnd)
        ReleaseCapture();
}
