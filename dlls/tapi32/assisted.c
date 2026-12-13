/*
 * TAPI32 Assisted Telephony
 *
 * Copyright 1999  Andreas Mohr
 * Copyright 2011  André Hentschel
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
#include "winreg.h"
#include "objbase.h"
#include "tapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tapi);

/***********************************************************************
 *      tapiGetLocationInfoW (TAPI32.@)
 */
DWORD WINAPI tapiGetLocationInfoW(LPWSTR countrycode, LPWSTR citycode)
{
    HKEY hkey, hsubkey;
    DWORD currid;
    DWORD valsize;
    DWORD type;
    DWORD bufsize;
    BYTE buf[200];
    WCHAR szlockey[20];

    static const WCHAR locations_keyW[] =
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Telephony\\Locations";

    if(RegOpenKeyW(HKEY_LOCAL_MACHINE, locations_keyW, &hkey) == ERROR_SUCCESS) {
        valsize = sizeof( DWORD);
        if(!RegQueryValueExW(hkey, L"CurrentID", 0, &type, (BYTE *) &currid, &valsize) &&
           type == REG_DWORD) {
            /* find a subkey called Location1, Location2... */
            swprintf( szlockey, ARRAY_SIZE(szlockey), L"Location%u", currid);
            if( !RegOpenKeyW( hkey, szlockey, &hsubkey)) {
                if( citycode) {
                    bufsize=sizeof(buf);
                    if( !RegQueryValueExW( hsubkey, L"AreaCode", 0, &type, buf, &bufsize) &&
                        type == REG_SZ) {
                        lstrcpynW( citycode, (WCHAR *) buf, 8);
                    } else 
                        citycode[0] = '\0';
                }
                if( countrycode) {
                    bufsize=sizeof(buf);
                    if( !RegQueryValueExW( hsubkey, L"Country", 0, &type, buf, &bufsize) &&
                        type == REG_DWORD)
                        swprintf( countrycode, 8, L"%u", *(DWORD *) buf );
                    else
                        countrycode[0] = '\0';
                }
                TRACE("(%p \"%s\", %p \"%s\"): success.\n", countrycode, debugstr_w(countrycode),
                      citycode, debugstr_w(citycode));
                RegCloseKey( hkey);
                RegCloseKey( hsubkey);
                return 0; /* SUCCESS */
            }
        }
        RegCloseKey( hkey);
    }
    WARN("(%p, %p): failed (no telephony registry entries?).\n", countrycode, citycode);
    return TAPIERR_REQUESTFAILED;
}


/***********************************************************************
 *      tapiGetLocationInfoA (TAPI32.@)
 */
DWORD WINAPI tapiGetLocationInfoA(LPSTR countrycode, LPSTR citycode)
{
    WCHAR countryW[8], cityW[8];
    DWORD ret;

    ret = tapiGetLocationInfoW(countryW, cityW);
    if(ret == 0)
    {
        WideCharToMultiByte(CP_ACP, 0, countryW, -1, countrycode, 8, NULL, NULL);
        WideCharToMultiByte(CP_ACP, 0, cityW, -1, citycode, 8, NULL, NULL);
    }
    return ret;
}

/***********************************************************************
 *		tapiRequestMakeCall (TAPI32.@)
 */
DWORD WINAPI tapiRequestMakeCallA(LPCSTR lpszDestAddress, LPCSTR lpszAppName,
                                 LPCSTR lpszCalledParty, LPCSTR lpszComment)
{
    FIXME("(%s, %s, %s, %s): stub.\n", lpszDestAddress, lpszAppName, lpszCalledParty, lpszComment);
    return 0;
}

/***********************************************************************
 *		tapiRequestMakeCallW (TAPI32.@)
 */
DWORD WINAPI tapiRequestMakeCallW(LPCWSTR lpszDestAddress, LPCWSTR lpszAppName,
                                  LPCWSTR lpszCalledParty, LPCWSTR lpszComment)
{
    FIXME("(%s, %s, %s, %s): stub.\n", debugstr_w(lpszDestAddress), debugstr_w(lpszAppName),
          debugstr_w(lpszCalledParty), debugstr_w(lpszComment));
    return 0;
}

/***********************************************************************
 *		tapiRequestDrop (TAPI32.@)
 */
LONG WINAPI tapiRequestDrop(HWND hwnd, WPARAM wRequestID)
{
    FIXME("(%p, %Ix): stub.\n", hwnd, wRequestID);
    return TAPIERR_REQUESTFAILED;
}

/***********************************************************************
 *		tapiRequestMediaCallA (TAPI32.@)
 */
LONG WINAPI tapiRequestMediaCallA(HWND hwnd, WPARAM wRequestID, LPCSTR lpszDeviceClass,
                                  LPCSTR lpDeviceID, DWORD dwSize, DWORD dwSecure,
                                  LPCSTR lpszDestAddress, LPCSTR lpszAppName,
                                  LPCSTR lpszCalledParty, LPCSTR lpszComment)
{
    FIXME("(%p, %Ix, %s, %p, %lu, %lu, %s, %s, %s, %s): stub.\n", hwnd, wRequestID,
          debugstr_a(lpszDeviceClass), lpDeviceID, dwSize, dwSecure,
          debugstr_a(lpszDestAddress), debugstr_a(lpszAppName),
          debugstr_a(lpszCalledParty), debugstr_a(lpszComment));
    return TAPIERR_REQUESTFAILED;
}

/***********************************************************************
 *		tapiRequestMediaCallW (TAPI32.@)
 */
LONG WINAPI tapiRequestMediaCallW(HWND hwnd, WPARAM wRequestID, LPCWSTR lpszDeviceClass,
                                  LPCWSTR lpDeviceID, DWORD dwSize, DWORD dwSecure,
                                  LPCWSTR lpszDestAddress, LPCWSTR lpszAppName,
                                  LPCWSTR lpszCalledParty, LPCWSTR lpszComment)
{
    FIXME("(%p, %Ix, %s, %p, %lu, %lu, %s, %s, %s, %s): stub.\n", hwnd, wRequestID,
          debugstr_w(lpszDeviceClass), lpDeviceID, dwSize, dwSecure,
          debugstr_w(lpszDestAddress), debugstr_w(lpszAppName),
          debugstr_w(lpszCalledParty), debugstr_w(lpszComment));
    return TAPIERR_REQUESTFAILED;
}
