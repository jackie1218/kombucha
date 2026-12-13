/*
 * Internal declarations for wlanapi.dll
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

#ifndef __WINE_WLANAPI_PRIVATE_H
#define __WINE_WLANAPI_PRIVATE_H

#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "wlanapi.h"

#define WLAN_MAGIC 0x574c414e /* WLAN */
#define WFD_MAGIC  0x57464420 /* WFD  */

struct wine_wlan
{
    DWORD magic;
    DWORD cli_version;
    DWORD notify_source;
    BOOL ignore_dup;
    WLAN_NOTIFICATION_CALLBACK callback;
    void *context;
};

struct wine_wlan *wlan_handle_lookup(HANDLE handle);
BOOL wlan_handle_is_valid(HANDLE handle);

#endif /* __WINE_WLANAPI_PRIVATE_H */
