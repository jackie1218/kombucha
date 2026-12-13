/*
 * Active Directory SPN/DN parsing (dsparse.dll)
 *
 * Copyright 2026 Wine contributors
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
#include "winerror.h"
#include "ntdsapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dsparse);

/***********************************************************************
 *      DsMakeSpn2W (dsparse.@)
 */
DWORD WINAPI DsMakeSpn2W(LPCWSTR svc_class, LPCWSTR svc_name, LPCWSTR inst_name,
                         USHORT inst_port, LPCWSTR referrer, DWORD *spn_len,
                         LPWSTR spn, BOOL include_port_check)
{
    TRACE("(%s, %s, %s, %u, %s, %p, %p, %d)\n", debugstr_w(svc_class), debugstr_w(svc_name),
          debugstr_w(inst_name), inst_port, debugstr_w(referrer), spn_len, spn, include_port_check);

    return DsMakeSpnW(svc_class, svc_name, inst_name, inst_port, referrer, spn_len, spn);
}
