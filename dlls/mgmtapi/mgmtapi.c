/*
 * Copyright 2012 Stefan Leichter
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
#include "mgmtapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mgmtapi);

LPSNMP_MGR_SESSION WINAPI SnmpMgrOpen(char *hostname, char *community, int timeout, int retries)
{
    FIXME("stub: %s, %s, %d, %d\n", hostname, community, timeout, retries);
    return NULL;
}

BOOL WINAPI SnmpMgrTrapListen(HANDLE *available)
{
    FIXME("stub: %p\n", available);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SnmpMgrClose(LPSNMP_MGR_SESSION session)
{
    FIXME("stub: %p\n", session);
    if (!session)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SnmpMgrCtl(LPSNMP_MGR_SESSION session, DWORD ctl_code, void *in_buf,
        DWORD in_size, void *out_buf, DWORD out_size, DWORD *bytes_returned)
{
    FIXME("stub: %p, %lu, %p, %lu, %p, %lu, %p\n",
            session, ctl_code, in_buf, in_size, out_buf, out_size, bytes_returned);
    if (bytes_returned) *bytes_returned = 0;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SnmpMgrGetTrap(void *enterprise, void *ip_addr, INT *generic_trap,
        INT *specific_trap, DWORD *timestamp, void *vbl)
{
    FIXME("stub: %p, %p, %p, %p, %p, %p\n",
            enterprise, ip_addr, generic_trap, specific_trap, timestamp, vbl);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SnmpMgrGetTrapEx(void *enterprise, void *agent_addr, void *source_addr,
        INT *generic_trap, INT *specific_trap, void *community, DWORD *timestamp, void *vbl)
{
    FIXME("stub: %p, %p, %p, %p, %p, %p, %p, %p\n",
            enterprise, agent_addr, source_addr, generic_trap, specific_trap,
            community, timestamp, vbl);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SnmpMgrOidToStr(void *oid, char **string)
{
    FIXME("stub: %p, %p\n", oid, string);
    if (string) *string = NULL;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

INT WINAPI SnmpMgrRequest(LPSNMP_MGR_SESSION session, BYTE request_type,
        void *vbl, INT *error_status, INT *error_index)
{
    FIXME("stub: %p, %u, %p, %p, %p\n",
            session, request_type, vbl, error_status, error_index);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

BOOL WINAPI SnmpMgrStrToOid(char *string, void *oid)
{
    FIXME("stub: %s, %p\n", debugstr_a(string), oid);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
