/*
 * Implementation of DCIMAN32 - DCI Manager
 * "Device Context Interface" ?
 *
 * Copyright 2000 Marcus Meissner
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
#include <stdio.h> 

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winerror.h"
#include "dciman.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dciman);

/***********************************************************************
 *		DCIOpenProvider (DCIMAN32.@)
 */
HDC WINAPI
DCIOpenProvider(void) {
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/***********************************************************************
 *		DCICloseProvider (DCIMAN32.@)
 */
void WINAPI
DCICloseProvider(HDC hdc) {
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return;
}

/**************************************************************************
 *                 DCICreatePrimary (DCIMAN32.@)
 */
int WINAPI 
DCICreatePrimary(HDC hdc, LPDCISURFACEINFO *pDciSurfaceInfo)
{
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    FIXME("%p %p\n", hdc, pDciSurfaceInfo);
    return DCI_FAIL_UNSUPPORTED;
}

DCIRVAL WINAPI DCIBeginAccess(LPDCISURFACEINFO pdci, int x, int y, int dx, int dy)
{
    FIXME("(%p, %d, %d, %d, %d): stub\n", pdci, x, y, dx, dy);
    return DCI_FAIL_UNSUPPORTED;
}

int WINAPI DCICreateOffscreen(HDC hdc, DWORD compression, DWORD red_mask, DWORD green_mask,
        DWORD blue_mask, DWORD width, DWORD height, DWORD dci_caps, DWORD bit_count,
        void **surface)
{
    FIXME("(%p, %#lx, %lux%lu, %p): stub\n", hdc, compression, width, height, surface);
    if (surface) *surface = NULL;
    return DCI_FAIL_UNSUPPORTED;
}

int WINAPI DCICreateOverlay(HDC hdc, void *offscreen_surf, void **surface)
{
    FIXME("(%p, %p, %p): stub\n", hdc, offscreen_surf, surface);
    if (surface) *surface = NULL;
    return DCI_FAIL_UNSUPPORTED;
}

void WINAPI DCIDestroy(LPDCISURFACEINFO pdci)
{
    FIXME("(%p): stub\n", pdci);
}

DCIRVAL WINAPI DCIDraw(void *pdci)
{
    FIXME("(%p): stub\n", pdci);
    return DCI_FAIL_UNSUPPORTED;
}

void WINAPI DCIEndAccess(LPDCISURFACEINFO pdci)
{
    FIXME("(%p): stub\n", pdci);
}

int WINAPI DCIEnum(HDC hdc, LPRECT dst, LPRECT src, void *callback, void *context)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", hdc, dst, src, callback, context);
    return DCI_FAIL_UNSUPPORTED;
}

DCIRVAL WINAPI DCISetClipList(void *pdci, LPRGNDATA prd)
{
    FIXME("(%p, %p): stub\n", pdci, prd);
    return DCI_FAIL_UNSUPPORTED;
}

DCIRVAL WINAPI DCISetDestination(void *pdci, LPRECT dst, LPRECT src)
{
    FIXME("(%p, %p, %p): stub\n", pdci, dst, src);
    return DCI_FAIL_UNSUPPORTED;
}

DCIRVAL WINAPI DCISetSrcDestClip(void *pdci, LPRECT src, LPRECT dst, LPRGNDATA prd)
{
    FIXME("(%p, %p, %p, %p): stub\n", pdci, src, dst, prd);
    return DCI_FAIL_UNSUPPORTED;
}

DWORD WINAPI GetDCRegionData(HDC hdc, DWORD size, LPRGNDATA prd)
{
    FIXME("(%p, %lu, %p): stub\n", hdc, size, prd);
    return 0;
}

DWORD WINAPI GetWindowRegionData(HWND hwnd, DWORD size, LPRGNDATA prd)
{
    FIXME("(%p, %lu, %p): stub\n", hwnd, size, prd);
    return 0;
}

void WINAPI WinWatchClose(HANDLE hww)
{
    FIXME("(%p): stub\n", hww);
}

BOOL WINAPI WinWatchDidStatusChange(HANDLE hww)
{
    FIXME("(%p): stub\n", hww);
    return FALSE;
}

UINT WINAPI WinWatchGetClipList(HANDLE hww, LPRECT prc, UINT size, LPRGNDATA prd)
{
    FIXME("(%p, %p, %u, %p): stub\n", hww, prc, size, prd);
    return 0;
}

BOOL WINAPI WinWatchNotify(HANDLE hww, void *callback, LPARAM param)
{
    FIXME("(%p, %p, %Ix): stub\n", hww, callback, param);
    return FALSE;
}

HANDLE WINAPI WinWatchOpen(HWND hwnd)
{
    FIXME("(%p): stub\n", hwnd);
    return NULL;
}
