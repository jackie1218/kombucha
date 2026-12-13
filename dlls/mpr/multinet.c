/*
 * MPR Multinet functions
 *
 * Copyright 1999 Ulrich Weigand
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
#include "winnetwk.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mpr);


/*****************************************************************
 *     MultinetGetConnectionPerformanceA [MPR.@]
 *
 * RETURNS
 *    Success: NO_ERROR
 *    Failure: ERROR_NOT_SUPPORTED, ERROR_NOT_CONNECTED,
 *             ERROR_NO_NET_OR_BAD_PATH, ERROR_BAD_DEVICE,
 *             ERROR_BAD_NET_NAME, ERROR_INVALID_PARAMETER,
 *             ERROR_NO_NETWORK, ERROR_EXTENDED_ERROR
 */
DWORD WINAPI MultinetGetConnectionPerformanceA(
	LPNETRESOURCEA lpNetResource,
	LPNETCONNECTINFOSTRUCT lpNetConnectInfoStruct )
{
    FIXME( "(%p, %p): stub\n", lpNetResource, lpNetConnectInfoStruct );

    SetLastError(WN_NO_NETWORK);
    return WN_NO_NETWORK;
}

/*****************************************************************
 *     MultinetGetConnectionPerformanceW [MPR.@]
 */
DWORD WINAPI MultinetGetConnectionPerformanceW(
	LPNETRESOURCEW lpNetResource,
	LPNETCONNECTINFOSTRUCT lpNetConnectInfoStruct )
{
    FIXME( "(%p, %p): stub\n", lpNetResource, lpNetConnectInfoStruct );

    SetLastError(WN_NO_NETWORK);
    return WN_NO_NETWORK;
}

/*****************************************************************
 *  MultinetGetErrorTextA [MPR.@]
 */
DWORD WINAPI MultinetGetErrorTextA( LPSTR lpErrorBuf, LPDWORD lpnErrorBufSize,
                                    LPSTR lpNameBuf, LPDWORD lpnNameBufSize )
{
    FIXME( "(%p, %p, %p, %p): stub\n", lpErrorBuf, lpnErrorBufSize, lpNameBuf, lpnNameBufSize );
    if (lpErrorBuf && lpnErrorBufSize && *lpnErrorBufSize)
        lpErrorBuf[0] = '\0';
    if (lpNameBuf && lpnNameBufSize && *lpnNameBufSize)
        lpNameBuf[0] = '\0';
    return WN_SUCCESS;
}

/*****************************************************************
 *  MultinetGetErrorTextW [MPR.@]
 */
DWORD WINAPI MultinetGetErrorTextW( LPWSTR lpErrorBuf, LPDWORD lpnErrorBufSize,
                                    LPWSTR lpNameBuf, LPDWORD lpnNameBufSize )
{
    FIXME( "(%p, %p, %p, %p): stub\n", lpErrorBuf, lpnErrorBufSize, lpNameBuf, lpnNameBufSize );
    if (lpErrorBuf && lpnErrorBufSize && *lpnErrorBufSize)
        lpErrorBuf[0] = 0;
    if (lpNameBuf && lpnNameBufSize && *lpnNameBufSize)
        lpNameBuf[0] = 0;
    return WN_SUCCESS;
}
