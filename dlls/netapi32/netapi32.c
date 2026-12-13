/* Copyright 2001 Mike McCormack
 * Copyright 2002 Andriy Palamarchuk
 * Copyright 2003 Juan Lang
 * Copyright 2005,2006 Paul Vriens
 * Copyright 2006 Robert Reif
 * Copyright 2013 Hans Leidekker for CodeWeavers
 * Copyright 2020 Dmitry Timoshkov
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

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winsock2.h"
#include "ws2ipdef.h"
#include "windns.h"
#include "lm.h"
#include "lmaccess.h"
#include "atsvc.h"
#include "lmapibuf.h"
#include "lmbrowsr.h"
#include "lmremutl.h"
#include "lmshare.h"
#include "lmwksta.h"
#include "netbios.h"
#include "ifmib.h"
#include "iphlpapi.h"
#include "ntsecapi.h"
#include "dsrole.h"
#include "dsgetdc.h"
#include "davclnt.h"
#include "wine/debug.h"
#include "wine/list.h"
#include "initguid.h"

#include "unixlib.h"

WINE_DEFAULT_DEBUG_CHANNEL(netapi32);

DEFINE_GUID(GUID_NULL,0,0,0,0,0,0,0,0,0,0,0);

#define SAMBA_CALL(func, args) WINE_UNIX_CALL( unix_ ## func, args )

static INIT_ONCE init_once = INIT_ONCE_STATIC_INIT;

static BOOL WINAPI load_samba( INIT_ONCE *once, void *param, void **context )
{
    SAMBA_CALL( netapi_init, NULL );
    return TRUE;
}

static BOOL samba_init(void)
{
    return __wine_unixlib_handle && InitOnceExecuteOnce( &init_once, load_samba, NULL, NULL );
}

/************************************************************
 *                NETAPI_IsLocalComputer
 *
 * Checks whether the server name indicates local machine.
 */
static BOOL NETAPI_IsLocalComputer( LMCSTR name )
{
    WCHAR buf[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = ARRAY_SIZE(buf);
    BOOL ret;

    if (!name || !name[0]) return TRUE;

    ret = GetComputerNameW( buf,  &size );
    if (ret && name[0] == '\\' && name[1] == '\\') name += 2;
    return ret && !wcsicmp( name, buf );
}

BOOL WINAPI DllMain (HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    TRACE("%p,%lx,%p\n", hinstDLL, fdwReason, lpvReserved);

    switch (fdwReason) {
        case DLL_PROCESS_ATTACH:
            __wine_init_unix_call();
            DisableThreadLibraryCalls(hinstDLL);
            NetBIOSInit();
            NetBTInit();
            break;
        case DLL_PROCESS_DETACH:
            if (lpvReserved) break;
            NetBIOSShutdown();
            break;
    }

    return TRUE;
}

/************************************************************
 *                NetServerEnum (NETAPI32.@)
 */
NET_API_STATUS  WINAPI NetServerEnum(
  LMCSTR servername,
  DWORD level,
  LPBYTE* bufptr,
  DWORD prefmaxlen,
  LPDWORD entriesread,
  LPDWORD totalentries,
  DWORD servertype,
  LMCSTR domain,
  LPDWORD resume_handle
)
{
    FIXME("Stub (%s %ld %p %ld %p %p %ld %s %p)\n", debugstr_w(servername),
     level, bufptr, prefmaxlen, entriesread, totalentries, servertype,
     debugstr_w(domain), resume_handle);

    return ERROR_NO_BROWSER_SERVERS_FOUND;
}

/************************************************************
 *                NetServerEnumEx (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerEnumEx(
    LMCSTR ServerName,
    DWORD Level,
    LPBYTE *Bufptr,
    DWORD PrefMaxlen,
    LPDWORD EntriesRead,
    LPDWORD totalentries,
    DWORD servertype,
    LMCSTR domain,
    LMCSTR FirstNameToReturn)
{
    FIXME("Stub (%s %ld %p %ld %p %p %ld %s %s)\n",
           debugstr_w(ServerName), Level, Bufptr, PrefMaxlen, EntriesRead, totalentries,
           servertype, debugstr_w(domain), debugstr_w(FirstNameToReturn));

    return ERROR_NO_BROWSER_SERVERS_FOUND;
}

/************************************************************
 *                NetServerDiskEnum (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerDiskEnum(
    LMCSTR ServerName,
    DWORD Level,
    LPBYTE *Bufptr,
    DWORD PrefMaxlen,
    LPDWORD EntriesRead,
    LPDWORD totalentries,
    LPDWORD Resume_Handle)
{
    FIXME("Stub (%s %ld %p %ld %p %p %p)\n", debugstr_w(ServerName),
     Level, Bufptr, PrefMaxlen, EntriesRead, totalentries, Resume_Handle);

    return ERROR_NO_BROWSER_SERVERS_FOUND;
}

/************************************************************
 *                NetServerGetInfo  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerGetInfo(LMSTR servername, DWORD level, LPBYTE* bufptr)
{
    NET_API_STATUS ret;
    BOOL local = NETAPI_IsLocalComputer( servername );

    TRACE("%s %ld %p\n", debugstr_w( servername ), level, bufptr );

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    if (!local)
    {
        if (samba_init())
        {
            ULONG size = 1024;
            struct server_getinfo_params params = { servername, level, NULL, &size };

            for (;;)
            {
                if ((ret = NetApiBufferAllocate( size, &params.buffer ))) return ret;
                ret = SAMBA_CALL( server_getinfo, &params );
                if (!ret) *bufptr = params.buffer;
                else NetApiBufferFree( params.buffer );
                if (ret != ERROR_INSUFFICIENT_BUFFER) return ret;
            }
        }
        FIXME( "remote computers not supported\n" );
        return ERROR_INVALID_LEVEL;
    }

    switch (level)
    {
        case 100:
        case 101:
        {
            DWORD computerNameLen, size;
            WCHAR computerName[MAX_COMPUTERNAME_LENGTH + 1];

            computerNameLen = MAX_COMPUTERNAME_LENGTH + 1;
            GetComputerNameW(computerName, &computerNameLen);
            computerNameLen++; /* include NULL terminator */

            /* Plus 1 for empty comment */
            size = sizeof(SERVER_INFO_101) + (computerNameLen + 1) * sizeof(WCHAR);
            ret = NetApiBufferAllocate(size, (LPVOID *)bufptr);
            if (ret == NERR_Success)
            {
                /* INFO_100 structure is a subset of INFO_101 */
                PSERVER_INFO_101 info = (PSERVER_INFO_101)*bufptr;
                OSVERSIONINFOW verInfo;

                info->sv101_platform_id = PLATFORM_ID_NT;
                info->sv101_name = (LMSTR)(*bufptr + sizeof(SERVER_INFO_101));
                memcpy(info->sv101_name, computerName,
                       computerNameLen * sizeof(WCHAR));
                verInfo.dwOSVersionInfoSize = sizeof(verInfo);
                GetVersionExW(&verInfo);
                info->sv101_version_major = verInfo.dwMajorVersion;
                info->sv101_version_minor = verInfo.dwMinorVersion;
                 /* Use generic type as no wine equivalent of DC / Server */
                info->sv101_type = SV_TYPE_NT;
                info->sv101_comment = (LMSTR)(*bufptr + sizeof(SERVER_INFO_101)
                                              + computerNameLen * sizeof(WCHAR));
                info->sv101_comment[0] = '\0';
            }
            break;
        }

        default:
            FIXME("level %ld unimplemented\n", level);
            ret = ERROR_INVALID_LEVEL;
    }
    return ret;
}


/************************************************************
 *                NetStatisticsGet  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetStatisticsGet(LMSTR server, LMSTR service,
                                       DWORD level, DWORD options,
                                       LPBYTE *bufptr)
{
    int res;
    union
    {
        STAT_WORKSTATION_0 workst;
        STAT_SERVER_0 server;
    } *stat;
    void *dataptr;

    TRACE("(server %s, service %s, level %ld, options %ld, buffer %p): stub\n",
          debugstr_w(server), debugstr_w(service), level, options, bufptr);

    res = NetApiBufferAllocate(sizeof(*stat), &dataptr);
    if (res != NERR_Success) return res;

    res = NERR_InternalError;
    stat = dataptr;
    switch (level)
    {
        case 0:
            if (!wcscmp( service, L"LanmanWorkstation" ))
            {
                /* Fill the struct STAT_WORKSTATION_0 properly */
                memset(&stat->workst, 0, sizeof(stat->workst));
                res = NERR_Success;
            }
            else if (!wcscmp( service, L"LanmanServer" ))
            {
                /* Fill the struct STAT_SERVER_0 properly */
                memset(&stat->server, 0, sizeof(stat->server));
                res = NERR_Success;
            }
            break;
    }
    if (res != NERR_Success)
        NetApiBufferFree(dataptr);
    else
        *bufptr = dataptr;

    return res;
}

NET_API_STATUS WINAPI NetScheduleJobAdd(LPCWSTR server, LPBYTE bufptr, LPDWORD jobid)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(server), bufptr, jobid);
    return NetrJobAdd(server, (AT_INFO *)bufptr, jobid);
}

NET_API_STATUS WINAPI NetScheduleJobDel(LPCWSTR server, DWORD minjobid, DWORD maxjobid)
{
    TRACE("(%s, %lu, %lu)\n", debugstr_w(server), minjobid, maxjobid);
    return NetrJobDel(server, minjobid, maxjobid);
}

NET_API_STATUS WINAPI NetScheduleJobEnum(LPCWSTR server, LPBYTE* bufptr, DWORD prefmaxsize, LPDWORD entriesread,
                                         LPDWORD totalentries, LPDWORD resumehandle)
{
    AT_ENUM_CONTAINER container;
    NET_API_STATUS ret;

    TRACE("(%s, %p, %lu, %p, %p, %p)\n", debugstr_w(server), bufptr, prefmaxsize, entriesread, totalentries, resumehandle);

    container.EntriesRead = 0;
    container.Buffer = NULL;
    ret = NetrJobEnum(server, &container, prefmaxsize, totalentries, resumehandle);
    if (ret == ERROR_SUCCESS)
    {
        *bufptr = (LPBYTE)container.Buffer;
        *entriesread = container.EntriesRead;
    }
    return ret;
}

NET_API_STATUS WINAPI NetScheduleJobGetInfo(LPCWSTR server, DWORD jobid, LPBYTE *bufptr)
{
    TRACE("(%s, %lu, %p)\n", debugstr_w(server), jobid, bufptr);
    return NetrJobGetInfo(server, jobid, (LPAT_INFO *)bufptr);
}

/************************************************************
 * NetSessionEnum  (NETAPI32.@)
 *
 * PARAMS
 *   servername    [I]   Pointer to a string with the name of the server
 *   UncClientName [I]   Pointer to a string with the name of the session
 *   username      [I]   Pointer to a string with the name of the user
 *   level         [I]   Data information level
 *   bufptr        [O]   Buffer to the data
 *   prefmaxlen    [I]   Preferred maximum length of the data
 *   entriesread   [O]   Pointer to the number of entries enumerated
 *   totalentries  [O]   Pointer to the possible number of entries
 *   resume_handle [I/O] Pointer to a handle for subsequent searches
 *
 * RETURNS
 *   If successful, the function returns NERR_Success
 *   On failure it returns:
 *     ERROR_ACCESS_DENIED         User has no access to the requested information
 *     ERROR_INVALID_LEVEL         Value of 'level' is not correct
 *     ERROR_INVALID_PARAMETER     Wrong parameter
 *     ERROR_MORE_DATA             Need a larger buffer
 *     ERROR_NOT_ENOUGH_MEMORY     Not enough memory
 *     NERR_ClientNameNotFound     A session does not exist on a given computer
 *     NERR_InvalidComputer        Invalid computer name
 *     NERR_UserNotFound           User name could not be found.
 */
NET_API_STATUS WINAPI NetSessionEnum(LMSTR servername, LMSTR UncClientName,
    LMSTR username, DWORD level, LPBYTE* bufptr, DWORD prefmaxlen, LPDWORD entriesread,
    LPDWORD totalentries, LPDWORD resume_handle)
{
    FIXME("Stub (%s %s %s %ld %p %ld %p %p %p)\n", debugstr_w(servername),
        debugstr_w(UncClientName), debugstr_w(username),
        level, bufptr, prefmaxlen, entriesread, totalentries, resume_handle);

    return NERR_Success;
}

/************************************************************
 * NetShareEnum  (NETAPI32.@)
 *
 * PARAMS
 *   servername    [I]   Pointer to a string with the name of the server
 *   level         [I]   Data information level
 *   bufptr        [O]   Buffer to the data
 *   prefmaxlen    [I]   Preferred maximum length of the data
 *   entriesread   [O]   Pointer to the number of entries enumerated
 *   totalentries  [O]   Pointer to the possible number of entries
 *   resume_handle [I/O] Pointer to a handle for subsequent searches
 *
 * RETURNS
 *   If successful, the function returns NERR_Success
 *   On failure it returns a system error code (FIXME: find out which)
 *
 */
NET_API_STATUS WINAPI NetShareEnum( LMSTR servername, DWORD level, LPBYTE* bufptr,
    DWORD prefmaxlen, LPDWORD entriesread, LPDWORD totalentries, LPDWORD resume_handle)
{
    FIXME("Stub (%s %ld %p %ld %p %p %p)\n", debugstr_w(servername), level, bufptr,
        prefmaxlen, entriesread, totalentries, resume_handle);

    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 * NetShareDel  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareDel(LMSTR servername, LMSTR netname, DWORD reserved)
{
    BOOL local = NETAPI_IsLocalComputer( servername );

    TRACE("%s %s %ld\n", debugstr_w(servername), debugstr_w(netname), reserved);

    if (!local)
    {
        if (samba_init())
        {
            struct share_del_params params = { servername, netname, reserved };
            return SAMBA_CALL( share_del, &params );
        }
        FIXME( "remote computers not supported\n" );
    }

    FIXME("%s %s %ld\n", debugstr_w(servername), debugstr_w(netname), reserved);
    return NERR_Success;
}

/************************************************************
 * NetShareGetInfo  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareGetInfo(LMSTR servername, LMSTR netname,
    DWORD level, LPBYTE *bufptr)
{
    BOOL local = NETAPI_IsLocalComputer( servername );

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    if (!local && samba_init())
    {
        ULONG size = 1024;
        struct share_getinfo_params params = { servername, netname, level, NULL, &size };
        NET_API_STATUS ret;

        TRACE("%s %s %ld %p\n", debugstr_w(servername), debugstr_w(netname), level, bufptr);

        for (;;)
        {
            if ((ret = NetApiBufferAllocate( size, &params.buffer ))) return ret;
            ret = SAMBA_CALL( share_getinfo, &params );
            if (!ret) *bufptr = params.buffer;
            else NetApiBufferFree( params.buffer );
            if (ret != ERROR_INSUFFICIENT_BUFFER) return ret;
        }
    }

    FIXME("%s %s %ld %p\n", debugstr_w(servername), debugstr_w(netname), level, bufptr);
    return NERR_NetNameNotFound;
}

/************************************************************
 * NetShareAdd  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareAdd(LMSTR servername,
    DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    BOOL local = NETAPI_IsLocalComputer( servername );

    TRACE("%s %ld %p %p\n", debugstr_w(servername), level, buf, parm_err);

    if (!local)
    {
        if (samba_init())
        {
            struct share_add_params params = { servername, level, buf, parm_err };
            return SAMBA_CALL( share_add, &params );
        }
        FIXME( "remote computers not supported\n" );
    }

    FIXME("%s %ld %p %p\n", debugstr_w(servername), level, buf, parm_err);
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *                NetFileEnum  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetFileEnum(
    LPWSTR ServerName, LPWSTR BasePath, LPWSTR UserName,
    DWORD Level, LPBYTE* BufPtr, DWORD PrefMaxLen,
    LPDWORD EntriesRead, LPDWORD TotalEntries, PDWORD_PTR ResumeHandle)
{
    FIXME("(%s, %s, %s, %lu): stub\n", debugstr_w(ServerName), debugstr_w(BasePath),
        debugstr_w(UserName), Level);
    return ERROR_NOT_SUPPORTED;
}

static void wprint_mac(WCHAR* buffer, int len, const MIB_IFROW *ifRow)
{
    int i;
    unsigned char val;

    if (!buffer)
        return;
    if (len < 1)
        return;
    if (!ifRow)
    {
        *buffer = '\0';
        return;
    }

    for (i = 0; i < ifRow->dwPhysAddrLen && 2 * i < len; i++)
    {
        val = ifRow->bPhysAddr[i];
        if ((val >>4) >9)
            buffer[2*i] = (WCHAR)((val >>4) + 'A' - 10);
        else
            buffer[2*i] = (WCHAR)((val >>4) + '0');
        if ((val & 0xf ) >9)
            buffer[2*i+1] = (WCHAR)((val & 0xf) + 'A' - 10);
        else
            buffer[2*i+1] = (WCHAR)((val & 0xf) + '0');
    }
    buffer[2*i]=0;
}

/* Theoretically this could be too short, except that MS defines
 * MAX_ADAPTER_NAME as 128, and MAX_INTERFACE_NAME_LEN as 256, and both
 * represent a count of WCHARs, so even with an extraordinarily long header
 * this will be plenty
 */
#define MAX_TRANSPORT_NAME MAX_INTERFACE_NAME_LEN
#define MAX_TRANSPORT_ADDR 13

#define NBT_TRANSPORT_NAME_HEADER "\\Device\\NetBT_Tcpip_"
#define UNKNOWN_TRANSPORT_NAME_HEADER "\\Device\\UnknownTransport_"

static void wprint_name(WCHAR *buffer, int len, ULONG transport,
 PMIB_IFROW ifRow)
{
    WCHAR *ptr1, *ptr2;
    const char *name;

    if (!buffer)
        return;
    if (!ifRow)
    {
        *buffer = '\0';
        return;
    }

    if (!memcmp(&transport, TRANSPORT_NBT, sizeof(ULONG)))
        name = NBT_TRANSPORT_NAME_HEADER;
    else
        name = UNKNOWN_TRANSPORT_NAME_HEADER;

    for (ptr1 = buffer; *name && ptr1 < buffer + len; ptr1++, name++)
        *ptr1 = *name;
    for (ptr2 = ifRow->wszName; *ptr2 && ptr1 < buffer + len; ptr1++, ptr2++)
        *ptr1 = *ptr2;
    *ptr1 = '\0';
}

/***********************************************************************
 *                NetWkstaTransportEnum  (NETAPI32.@)
 */

struct WkstaTransportEnumData
{
    UCHAR          n_adapt;
    UCHAR          n_read;
    DWORD          prefmaxlen;
    LPBYTE        *pbuf;
    NET_API_STATUS ret;
};

/**********************************************************************/

static BOOL WkstaEnumAdaptersCallback(UCHAR totalLANAs, UCHAR lanaIndex,
 ULONG transport, const NetBIOSAdapterImpl *data, void *closure)
{
    BOOL ret;
    struct WkstaTransportEnumData *enumData = closure;

    if (enumData && enumData->pbuf)
    {
        if (lanaIndex == 0)
        {
            DWORD toAllocate;

            enumData->n_adapt = totalLANAs;
            enumData->n_read = 0;

            toAllocate = totalLANAs * (sizeof(WKSTA_TRANSPORT_INFO_0)
             + MAX_TRANSPORT_NAME * sizeof(WCHAR) +
             MAX_TRANSPORT_ADDR * sizeof(WCHAR));
            if (enumData->prefmaxlen != MAX_PREFERRED_LENGTH)
                toAllocate = enumData->prefmaxlen;
            NetApiBufferAllocate(toAllocate, (LPVOID *)enumData->pbuf);
        }
        if (*(enumData->pbuf))
        {
            UCHAR spaceFor;

            if (enumData->prefmaxlen == MAX_PREFERRED_LENGTH)
                spaceFor = totalLANAs;
            else
                spaceFor = enumData->prefmaxlen /
                 (sizeof(WKSTA_TRANSPORT_INFO_0) + (MAX_TRANSPORT_NAME +
                 MAX_TRANSPORT_ADDR) * sizeof(WCHAR));
            if (enumData->n_read < spaceFor)
            {
                PWKSTA_TRANSPORT_INFO_0 ti;
                LMSTR transport_name, transport_addr;
                MIB_IFROW ifRow;

                ti = (PWKSTA_TRANSPORT_INFO_0)(*(enumData->pbuf) +
                 enumData->n_read * sizeof(WKSTA_TRANSPORT_INFO_0));
                transport_name = (LMSTR)(*(enumData->pbuf) +
                 totalLANAs * sizeof(WKSTA_TRANSPORT_INFO_0) +
                 enumData->n_read * MAX_TRANSPORT_NAME * sizeof(WCHAR));
                transport_addr = (LMSTR)(*(enumData->pbuf) +
                 totalLANAs * (sizeof(WKSTA_TRANSPORT_INFO_0) +
                 MAX_TRANSPORT_NAME * sizeof(WCHAR)) +
                 enumData->n_read * MAX_TRANSPORT_ADDR * sizeof(WCHAR));

                ifRow.dwIndex = data->ifIndex;
                GetIfEntry(&ifRow);
                ti->wkti0_quality_of_service = 0;
                ti->wkti0_number_of_vcs = 0;
                ti->wkti0_transport_name = transport_name;
                wprint_name(ti->wkti0_transport_name, MAX_TRANSPORT_NAME,
                 transport, &ifRow);
                ti->wkti0_transport_address = transport_addr;
                wprint_mac(ti->wkti0_transport_address, MAX_TRANSPORT_ADDR,
                 &ifRow);
                if (!memcmp(&transport, TRANSPORT_NBT, sizeof(ULONG)))
                    ti->wkti0_wan_ish = TRUE;
                else
                    ti->wkti0_wan_ish = FALSE;
                TRACE("%d of %d:ti at %p\n", lanaIndex, totalLANAs, ti);
                TRACE("transport_name at %p %s\n",
                 ti->wkti0_transport_name,
                 debugstr_w(ti->wkti0_transport_name));
                TRACE("transport_address at %p %s\n",
                 ti->wkti0_transport_address,
                 debugstr_w(ti->wkti0_transport_address));
                enumData->n_read++;
                enumData->ret = NERR_Success;
                ret = TRUE;
            }
            else
            {
                enumData->ret = ERROR_MORE_DATA;
                ret = FALSE;
            }
        }
        else
        {
            enumData->ret = ERROR_OUTOFMEMORY;
            ret = FALSE;
        }
    }
    else
        ret = FALSE;
    return ret;
}

/**********************************************************************/

NET_API_STATUS WINAPI
NetWkstaTransportEnum(LMSTR ServerName, DWORD level, PBYTE* pbuf,
      DWORD prefmaxlen, LPDWORD read_entries,
      PDWORD total_entries, PDWORD hresume)
{
    NET_API_STATUS ret;

    TRACE(":%s, 0x%08lx, %p, 0x%08lx, %p, %p, %p\n", debugstr_w(ServerName),
     level, pbuf, prefmaxlen, read_entries, total_entries,hresume);
    if (!NETAPI_IsLocalComputer(ServerName))
    {
        FIXME(":not implemented for non-local computers\n");
        ret = ERROR_INVALID_LEVEL;
    }
    else
    {
        if (hresume && *hresume)
        {
          FIXME(":resume handle not implemented\n");
          return ERROR_INVALID_LEVEL;
        }

        switch (level)
        {
            case 0: /* transport info */
            {
                ULONG allTransports;
                struct WkstaTransportEnumData enumData;

                if (NetBIOSNumAdapters() == 0)
                  return ERROR_NETWORK_UNREACHABLE;
                if (!read_entries)
                  return STATUS_ACCESS_VIOLATION;
                if (!total_entries || !pbuf)
                  return RPC_X_NULL_REF_POINTER;

                enumData.prefmaxlen = prefmaxlen;
                enumData.pbuf = pbuf;
                memcpy(&allTransports, ALL_TRANSPORTS, sizeof(ULONG));
                NetBIOSEnumAdapters(allTransports, WkstaEnumAdaptersCallback,
                 &enumData);
                *read_entries = enumData.n_read;
                *total_entries = enumData.n_adapt;
                if (hresume) *hresume= 0;
                ret = enumData.ret;
                break;
            }
            default:
                TRACE("Invalid level %ld is specified\n", level);
                ret = ERROR_INVALID_LEVEL;
        }
    }
    return ret;
}

/************************************************************
 *                NetWkstaUserGetInfo  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetWkstaUserGetInfo(LMSTR reserved, DWORD level,
                                          PBYTE* bufptr)
{
    NET_API_STATUS nastatus;

    TRACE("(%s, %ld, %p)\n", debugstr_w(reserved), level, bufptr);
    switch (level)
    {
    case 0:
    {
        PWKSTA_USER_INFO_0 ui;
        DWORD dwSize = UNLEN + 1;

        /* set up buffer */
        nastatus = NetApiBufferAllocate(sizeof(WKSTA_USER_INFO_0) + dwSize * sizeof(WCHAR),
                             (LPVOID *) bufptr);
        if (nastatus != NERR_Success)
            return ERROR_NOT_ENOUGH_MEMORY;

        ui = (PWKSTA_USER_INFO_0) *bufptr;
        ui->wkui0_username = (LMSTR) (*bufptr + sizeof(WKSTA_USER_INFO_0));

        /* get data */
        if (!GetUserNameW(ui->wkui0_username, &dwSize))
        {
            NetApiBufferFree(ui);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        else {
            nastatus = NetApiBufferReallocate(
                *bufptr, sizeof(WKSTA_USER_INFO_0) +
                (lstrlenW(ui->wkui0_username) + 1) * sizeof(WCHAR),
                (LPVOID *) bufptr);
            if (nastatus != NERR_Success)
            {
                NetApiBufferFree(ui);
                return nastatus;
            }
            ui = (PWKSTA_USER_INFO_0) *bufptr;
            ui->wkui0_username = (LMSTR) (*bufptr + sizeof(WKSTA_USER_INFO_0));
        }
        break;
    }

    case 1:
    {
        PWKSTA_USER_INFO_1 ui;
        PWKSTA_USER_INFO_0 ui0;
        LSA_OBJECT_ATTRIBUTES ObjectAttributes;
        LSA_HANDLE PolicyHandle;
        PPOLICY_ACCOUNT_DOMAIN_INFO DomainInfo;
        NTSTATUS NtStatus;

        /* sizes of the field buffers in WCHARS */
        int username_sz, logon_domain_sz, oth_domains_sz, logon_server_sz;

        FIXME("Level 1 processing is partially implemented\n");
        oth_domains_sz = 1;
        logon_server_sz = 1;

        /* get some information first to estimate size of the buffer */
        ui0 = NULL;
        nastatus = NetWkstaUserGetInfo(NULL, 0, (PBYTE *) &ui0);
        if (nastatus != NERR_Success)
            return nastatus;
        username_sz = lstrlenW(ui0->wkui0_username) + 1;

        ZeroMemory(&ObjectAttributes, sizeof(ObjectAttributes));
        NtStatus = LsaOpenPolicy(NULL, &ObjectAttributes,
                                 POLICY_VIEW_LOCAL_INFORMATION,
                                 &PolicyHandle);
        if (NtStatus != STATUS_SUCCESS)
        {
            TRACE("LsaOpenPolicyFailed with NT status %lx\n",
                LsaNtStatusToWinError(NtStatus));
            NetApiBufferFree(ui0);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        LsaQueryInformationPolicy(PolicyHandle, PolicyAccountDomainInformation,
                                  (PVOID*) &DomainInfo);
        logon_domain_sz = lstrlenW(DomainInfo->DomainName.Buffer) + 1;
        LsaClose(PolicyHandle);

        /* set up buffer */
        nastatus = NetApiBufferAllocate(sizeof(WKSTA_USER_INFO_1) +
                             (username_sz + logon_domain_sz +
                              oth_domains_sz + logon_server_sz) * sizeof(WCHAR),
                             (LPVOID *) bufptr);
        if (nastatus != NERR_Success) {
            NetApiBufferFree(ui0);
            return nastatus;
        }
        ui = (WKSTA_USER_INFO_1 *) *bufptr;
        ui->wkui1_username = (LMSTR) (*bufptr + sizeof(WKSTA_USER_INFO_1));
        ui->wkui1_logon_domain = (LMSTR) (
            ((PBYTE) ui->wkui1_username) + username_sz * sizeof(WCHAR));
        ui->wkui1_oth_domains = (LMSTR) (
            ((PBYTE) ui->wkui1_logon_domain) +
            logon_domain_sz * sizeof(WCHAR));
        ui->wkui1_logon_server = (LMSTR) (
            ((PBYTE) ui->wkui1_oth_domains) +
            oth_domains_sz * sizeof(WCHAR));

        /* get data */
        lstrcpyW(ui->wkui1_username, ui0->wkui0_username);
        NetApiBufferFree(ui0);

        lstrcpynW(ui->wkui1_logon_domain, DomainInfo->DomainName.Buffer,
                logon_domain_sz);
        LsaFreeMemory(DomainInfo);

        /* FIXME. Not implemented. Populated with empty strings */
        ui->wkui1_oth_domains[0] = 0;
        ui->wkui1_logon_server[0] = 0;
        break;
    }
    case 1101:
    {
        PWKSTA_USER_INFO_1101 ui;
        DWORD dwSize = 1;

        FIXME("Stub. Level 1101 processing is not implemented\n");
        /* FIXME see also wkui1_oth_domains for level 1 */

        /* set up buffer */
        nastatus = NetApiBufferAllocate(sizeof(WKSTA_USER_INFO_1101) + dwSize * sizeof(WCHAR),
                             (LPVOID *) bufptr);
        if (nastatus != NERR_Success)
            return nastatus;
        ui = (PWKSTA_USER_INFO_1101) *bufptr;
        ui->wkui1101_oth_domains = (LMSTR)(ui + 1);

        /* get data */
        ui->wkui1101_oth_domains[0] = 0;
        break;
    }
    default:
        TRACE("Invalid level %ld is specified\n", level);
        return ERROR_INVALID_LEVEL;
    }
    return NERR_Success;
}

/************************************************************
 *                NetWkstaUserEnum  (NETAPI32.@)
 */
NET_API_STATUS WINAPI
NetWkstaUserEnum(LMSTR servername, DWORD level, LPBYTE* bufptr,
                 DWORD prefmaxlen, LPDWORD entriesread,
                 LPDWORD totalentries, LPDWORD resumehandle)
{
    FIXME("(%s, %ld, %p, %ld, %p, %p, %p): stub!\n", debugstr_w(servername),
          level, bufptr, prefmaxlen, entriesread, totalentries, resumehandle);
    return ERROR_INVALID_PARAMETER;
}

/************************************************************
 *                NetpGetComputerName  (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetpGetComputerName(LPWSTR *Buffer)
{
    DWORD dwSize = MAX_COMPUTERNAME_LENGTH + 1;

    TRACE("(%p)\n", Buffer);
    NetApiBufferAllocate(dwSize * sizeof(WCHAR), (LPVOID *) Buffer);
    if (GetComputerNameW(*Buffer,  &dwSize))
    {
        return NetApiBufferReallocate(
            *Buffer, (dwSize + 1) * sizeof(WCHAR),
            (LPVOID *) Buffer);
    }
    else
    {
        NetApiBufferFree(*Buffer);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
}

NET_API_STATUS WINAPI I_NetNameCompare(LPVOID p1, LPWSTR wkgrp, LPWSTR comp,
 LPVOID p4, LPVOID p5)
{
    FIXME("(%p %s %s %p %p): stub\n", p1, debugstr_w(wkgrp), debugstr_w(comp),
     p4, p5);
    return ERROR_INVALID_PARAMETER;
}

NET_API_STATUS WINAPI I_NetNameValidate(LPVOID p1, LPWSTR wkgrp, LPVOID p3,
 LPVOID p4)
{
    FIXME("(%p %s %p %p): stub\n", p1, debugstr_w(wkgrp), p3, p4);
    return ERROR_INVALID_PARAMETER;
}

NET_API_STATUS WINAPI NetWkstaGetInfo( LMSTR servername, DWORD level,
                                       LPBYTE* bufptr)
{
    NET_API_STATUS ret;
    BOOL local = NETAPI_IsLocalComputer( servername );

    TRACE("%s %ld %p\n", debugstr_w( servername ), level, bufptr );

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    if (!local)
    {
        if (samba_init())
        {
            ULONG size = 1024;
            struct wksta_getinfo_params params = { servername, level, NULL, &size };

            for (;;)
            {
                if ((ret = NetApiBufferAllocate( size, &params.buffer ))) return ret;
                ret = SAMBA_CALL( wksta_getinfo, &params );
                if (!ret) *bufptr = params.buffer;
                else NetApiBufferFree( params.buffer );
                if (ret != ERROR_INSUFFICIENT_BUFFER) return ret;
            }
        }
        FIXME( "remote computers not supported\n" );
        return ERROR_INVALID_LEVEL;
    }

    switch (level)
    {
        case 100:
        case 101:
        case 102:
        {
            static const WCHAR lanroot[] = L"c:\\lanman";  /* FIXME */
            DWORD computerNameLen, domainNameLen, size;
            WCHAR computerName[MAX_COMPUTERNAME_LENGTH + 1];
            LSA_OBJECT_ATTRIBUTES ObjectAttributes;
            LSA_HANDLE PolicyHandle;
            NTSTATUS NtStatus;

            computerNameLen = MAX_COMPUTERNAME_LENGTH + 1;
            GetComputerNameW(computerName, &computerNameLen);
            computerNameLen++; /* include NULL terminator */

            ZeroMemory(&ObjectAttributes, sizeof(ObjectAttributes));
            NtStatus = LsaOpenPolicy(NULL, &ObjectAttributes,
             POLICY_VIEW_LOCAL_INFORMATION, &PolicyHandle);
            if (NtStatus != STATUS_SUCCESS)
                ret = LsaNtStatusToWinError(NtStatus);
            else
            {
                PPOLICY_ACCOUNT_DOMAIN_INFO DomainInfo;

                LsaQueryInformationPolicy(PolicyHandle,
                 PolicyAccountDomainInformation, (PVOID*)&DomainInfo);
                domainNameLen = lstrlenW(DomainInfo->DomainName.Buffer) + 1;
                size = sizeof(WKSTA_INFO_102) + computerNameLen * sizeof(WCHAR)
                    + domainNameLen * sizeof(WCHAR) + sizeof(lanroot);
                ret = NetApiBufferAllocate(size, (LPVOID *)bufptr);
                if (ret == NERR_Success)
                {
                    /* INFO_100 and INFO_101 structures are subsets of INFO_102 */
                    PWKSTA_INFO_102 info = (PWKSTA_INFO_102)*bufptr;
                    OSVERSIONINFOW verInfo;

                    info->wki102_platform_id = PLATFORM_ID_NT;
                    info->wki102_computername = (LMSTR)(*bufptr +
                     sizeof(WKSTA_INFO_102));
                    memcpy(info->wki102_computername, computerName,
                     computerNameLen * sizeof(WCHAR));
                    info->wki102_langroup = info->wki102_computername + computerNameLen;
                    memcpy(info->wki102_langroup, DomainInfo->DomainName.Buffer,
                     domainNameLen * sizeof(WCHAR));
                    info->wki102_lanroot = info->wki102_langroup + domainNameLen;
                    memcpy(info->wki102_lanroot, lanroot, sizeof(lanroot));
                    memset(&verInfo, 0, sizeof(verInfo));
                    verInfo.dwOSVersionInfoSize = sizeof(verInfo);
                    GetVersionExW(&verInfo);
                    info->wki102_ver_major = verInfo.dwMajorVersion;
                    info->wki102_ver_minor = verInfo.dwMinorVersion;
                    info->wki102_logged_on_users = 1;
                }
                LsaFreeMemory(DomainInfo);
                LsaClose(PolicyHandle);
            }
            break;
        }

        default:
            FIXME("level %ld unimplemented\n", level);
            ret = ERROR_INVALID_LEVEL;
    }
    return ret;
}

/************************************************************
 *                I_BrowserSetNetlogonState  (NETAPI32.@)
 */
NET_API_STATUS WINAPI I_BrowserSetNetlogonState(
    LPWSTR ServerName, LPWSTR DomainName, LPWSTR EmulatedServerName,
    DWORD Role)
{
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *                I_BrowserQueryEmulatedDomains  (NETAPI32.@)
 */
NET_API_STATUS WINAPI I_BrowserQueryEmulatedDomains(
    LPWSTR ServerName, PBROWSER_EMULATED_DOMAIN *EmulatedDomains,
    LPDWORD EntriesRead)
{
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *                NetRemoteTOD (NETAPI32.@)
 */
NET_API_STATUS NET_API_FUNCTION NetRemoteTOD(
    LPCWSTR servername,
    LPBYTE *buf)
{
    FIXME("(%s %p) stub!\n", debugstr_w(servername), buf);
    return ERROR_NO_BROWSER_SERVERS_FOUND;
}

/************************************************************
 *                DavGetHTTPFromUNCPath (NETAPI32.@)
 */
DWORD WINAPI DavGetHTTPFromUNCPath(const WCHAR *unc_path, WCHAR *buf, DWORD *buflen)
{
    static const WCHAR httpW[] = L"http://";
    static const WCHAR httpsW[] = L"https://";
    const WCHAR *p = unc_path, *q, *server, *path, *scheme = httpW;
    UINT i, len_server, len_path = 0, len_port = 0, len, port = 0;
    WCHAR *end, portbuf[12];

    TRACE("(%s %p %p)\n", debugstr_w(unc_path), buf, buflen);

    if (p[0] != '\\' || p[1] != '\\' || !p[2]) return ERROR_INVALID_PARAMETER;
    q = p += 2;
    while (*q && *q != '\\' && *q != '/' && *q != '@') q++;
    server = p;
    len_server = q - p;
    if (*q == '@')
    {
        p = ++q;
        while (*p && (*p != '\\' && *p != '/' && *p != '@')) p++;
        if (p - q == 3 && !wcsnicmp( q, L"SSL", 3 ))
        {
            scheme = httpsW;
            q = p;
        }
        else if ((port = wcstol( q, &end, 10 ))) q = end;
        else return ERROR_INVALID_PARAMETER;
    }
    if (*q == '@')
    {
        if (!(port = wcstol( ++q, &end, 10 ))) return ERROR_INVALID_PARAMETER;
        q = end;
    }
    if (*q == '\\' || *q  == '/') q++;
    path = q;
    while (*q++) len_path++;
    if (len_path && (path[len_path - 1] == '\\' || path[len_path - 1] == '/'))
        len_path--; /* remove trailing slash */

    swprintf( portbuf, ARRAY_SIZE(portbuf), L":%u", port );
    if (scheme == httpsW)
    {
        len = wcslen( httpsW );
        if (port && port != 443) len_port = wcslen( portbuf );
    }
    else
    {
        len = wcslen( httpW );
        if (port && port != 80) len_port = wcslen( portbuf );
    }
    len += len_server;
    len += len_port;
    if (len_path) len += len_path + 1; /* leading '/' */
    len++; /* nul */

    if (*buflen < len)
    {
        *buflen = len;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( buf, scheme, wcslen(scheme) * sizeof(WCHAR) );
    buf += wcslen( scheme );
    memcpy( buf, server, len_server * sizeof(WCHAR) );
    buf += len_server;
    if (len_port)
    {
        memcpy( buf, portbuf, len_port * sizeof(WCHAR) );
        buf += len_port;
    }
    if (len_path)
    {
        *buf++ = '/';
        for (i = 0; i < len_path; i++)
        {
            if (path[i] == '\\') *buf++ = '/';
            else *buf++ = path[i];
        }
    }
    *buf = 0;
    *buflen = len;

    return ERROR_SUCCESS;
}

/************************************************************
 *                DavGetUNCFromHTTPPath (NETAPI32.@)
 */
DWORD WINAPI DavGetUNCFromHTTPPath(const WCHAR *http_path, WCHAR *buf, DWORD *buflen)
{
    static const WCHAR httpW[] = {'h','t','t','p'};
    static const WCHAR httpsW[] = {'h','t','t','p','s'};
    static const WCHAR davrootW[] = {'\\','D','a','v','W','W','W','R','o','o','t'};
    static const WCHAR sslW[] = {'@','S','S','L'};
    static const WCHAR port80W[] = {'8','0'};
    static const WCHAR port443W[] = {'4','4','3'};
    const WCHAR *p = http_path, *server, *port = NULL, *path = NULL;
    DWORD i, len = 0, len_server = 0, len_port = 0, len_path = 0;
    BOOL ssl;

    TRACE("(%s %p %p)\n", debugstr_w(http_path), buf, buflen);

    while (*p && *p != ':') { p++; len++; };
    if (len == ARRAY_SIZE(httpW) && !wcsnicmp( http_path, httpW, len )) ssl = FALSE;
    else if (len == ARRAY_SIZE(httpsW) && !wcsnicmp( http_path, httpsW, len )) ssl = TRUE;
    else return ERROR_INVALID_PARAMETER;

    if (p[0] != ':' || p[1] != '/' || p[2] != '/') return ERROR_INVALID_PARAMETER;
    server = p += 3;

    while (*p && *p != ':' && *p != '/') { p++; len_server++; };
    if (!len_server) return ERROR_BAD_NET_NAME;
    if (*p == ':')
    {
        port = ++p;
        while (*p >= '0' && *p <= '9') { p++; len_port++; };
        if (len_port == 2 && !ssl && !memcmp( port, port80W, sizeof(port80W) )) port = NULL;
        else if (len_port == 3 && ssl && !memcmp( port, port443W, sizeof(port443W) )) port = NULL;
        path = p;
    }
    else if (*p == '/') path = p;

    while (*p)
    {
        if (p[0] == '/' && p[1] == '/') return ERROR_BAD_NET_NAME;
        p++; len_path++;
    }
    if (len_path && path[len_path - 1] == '/') len_path--;

    len = len_server + 2; /* \\ */
    if (ssl) len += 4; /* @SSL */
    if (port) len += len_port + 1 /* @ */;
    len += ARRAY_SIZE(davrootW);
    len += len_path + 1; /* nul */

    if (*buflen < len)
    {
        *buflen = len;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    buf[0] = buf[1] = '\\';
    buf += 2;
    memcpy( buf, server, len_server * sizeof(WCHAR) );
    buf += len_server;
    if (ssl)
    {
        memcpy( buf, sslW, sizeof(sslW) );
        buf += 4;
    }
    if (port)
    {
        *buf++ = '@';
        memcpy( buf, port, len_port * sizeof(WCHAR) );
        buf += len_port;
    }
    memcpy( buf, davrootW, sizeof(davrootW) );
    buf += ARRAY_SIZE(davrootW);
    for (i = 0; i < len_path; i++)
    {
        if (path[i] == '/') *buf++ = '\\';
        else *buf++ = path[i];
    }

    *buf = 0;
    *buflen = len;

    return ERROR_SUCCESS;
}

void __RPC_FAR *__RPC_USER MIDL_user_allocate(SIZE_T n)
{
    return HeapAlloc(GetProcessHeap(), 0, n);
}

void __RPC_USER MIDL_user_free(void __RPC_FAR *p)
{
    HeapFree(GetProcessHeap(), 0, p);
}

handle_t __RPC_USER ATSVC_HANDLE_bind(ATSVC_HANDLE str)
{
    static unsigned char ncalrpc[] = "ncalrpc";
    unsigned char *binding_str;
    handle_t rpc_handle = 0;

    if (RpcStringBindingComposeA(NULL, ncalrpc, NULL, NULL, NULL, &binding_str) == RPC_S_OK)
    {
        RpcBindingFromStringBindingA(binding_str, &rpc_handle);
        RpcStringFreeA(&binding_str);
    }
    return rpc_handle;
}

void __RPC_USER ATSVC_HANDLE_unbind(ATSVC_HANDLE ServerName, handle_t rpc_handle)
{
    RpcBindingFree(&rpc_handle);
}

/************************************************************
 *  NetGetAadJoinInformation (NETAPI32.@)
 */
HRESULT WINAPI NetGetAadJoinInformation(LPCWSTR tenant_id, PDSREG_JOIN_INFO *join_info)
{
    FIXME("(%s, %p): stub\n", debugstr_w(tenant_id), join_info);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void NET_API_FUNCTION NetFreeAadJoinInformation(DSREG_JOIN_INFO *join_info)
{
    FIXME("%p): stub\n", join_info);
}

static BOOL is_illegal_net_char(WCHAR c)
{
    return c < 0x20 || wcschr(L"\\/[]|:<>+=;?,*\"", c) != NULL;
}

/************************************************************
 *  NetValidateName (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetValidateName(LPCWSTR server, LPCWSTR name, LPCWSTR account,
                                      LPCWSTR password, NETSETUP_NAME_TYPE type)
{
    SIZE_T len, i;

    TRACE("(%s, %s, %s, %p, %d)\n", debugstr_w(server), debugstr_w(name),
          debugstr_w(account), password, type);

    if (!name || !*name)
        return ERROR_INVALID_PARAMETER;

    len = wcslen(name);
    for (i = 0; i < len; i++)
    {
        if (is_illegal_net_char(name[i]))
            return ERROR_INVALID_NAME;
    }

    switch (type)
    {
    case NetSetupMachine:
    case NetSetupWorkgroup:
        if (len > MAX_COMPUTERNAME_LENGTH)
            return ERROR_INVALID_NAME;
        return NERR_Success;
    case NetSetupDomain:
    case NetSetupNonExistentDomain:
    case NetSetupDnsMachine:
        if (len > 255)
            return ERROR_INVALID_NAME;
        return NERR_Success;
    default:
        return ERROR_INVALID_PARAMETER;
    }
}

/************************************************************
 *  NetEnumerateComputerNames (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetEnumerateComputerNames(LPCWSTR server, NET_COMPUTER_NAME_TYPE type,
                                                ULONG reserved, PDWORD entry_count, LPWSTR **names)
{
    WCHAR comp_name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(comp_name);
    LPWSTR *arr;
    NET_API_STATUS status;
    SIZE_T str_bytes;

    TRACE("(%s, %d, %#lx, %p, %p)\n", debugstr_w(server), type, reserved, entry_count, names);

    if (reserved || !entry_count || !names || type >= NetComputerNameTypeMax)
        return ERROR_INVALID_PARAMETER;

    *entry_count = 0;
    *names = NULL;

    if (type == NetAlternateComputerNames)
        return NERR_Success;

    if (!GetComputerNameW(comp_name, &len))
        return GetLastError();

    str_bytes = (len + 1) * sizeof(WCHAR);
    status = NetApiBufferAllocate(sizeof(LPWSTR) + str_bytes, (void **)&arr);
    if (status != NERR_Success)
        return status;

    arr[0] = (LPWSTR)(arr + 1);
    memcpy(arr[0], comp_name, str_bytes);
    *entry_count = 1;
    *names = arr;
    return NERR_Success;
}

/************************************************************
 *  NetJoinDomain (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetJoinDomain(LPCWSTR server, LPCWSTR domain, LPCWSTR ou,
                                    LPCWSTR account, LPCWSTR password, DWORD options)
{
    FIXME("(%s, %s, %s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(domain),
          debugstr_w(ou), debugstr_w(account), password, options);

    if (!domain || !*domain)
        return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetUnjoinDomain (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetUnjoinDomain(LPCWSTR server, LPCWSTR account, LPCWSTR password, DWORD options)
{
    FIXME("(%s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(account), password, options);
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetRenameMachineInDomain (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetRenameMachineInDomain(LPCWSTR server, LPCWSTR new_name,
                                               LPCWSTR account, LPCWSTR password, DWORD options)
{
    FIXME("(%s, %s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(new_name),
          debugstr_w(account), password, options);
    if (!new_name || !*new_name)
        return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetAddAlternateComputerName (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetAddAlternateComputerName(LPCWSTR server, LPCWSTR alt_name,
                                                  LPCWSTR account, LPCWSTR password, ULONG reserved)
{
    FIXME("(%s, %s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(alt_name),
          debugstr_w(account), password, reserved);
    if (!alt_name || !*alt_name || reserved)
        return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetRemoveAlternateComputerName (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetRemoveAlternateComputerName(LPCWSTR server, LPCWSTR alt_name,
                                                     LPCWSTR account, LPCWSTR password, ULONG reserved)
{
    FIXME("(%s, %s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(alt_name),
          debugstr_w(account), password, reserved);
    if (!alt_name || !*alt_name || reserved)
        return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetSetPrimaryComputerName (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetSetPrimaryComputerName(LPCWSTR server, LPCWSTR primary_name,
                                                LPCWSTR account, LPCWSTR password, ULONG reserved)
{
    FIXME("(%s, %s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(primary_name),
          debugstr_w(account), password, reserved);
    if (!primary_name || !*primary_name || reserved)
        return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetGetJoinableOUs (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetGetJoinableOUs(LPCWSTR server, LPCWSTR domain, LPCWSTR account,
                                        LPCWSTR password, DWORD *ou_count, LPWSTR **ous)
{
    FIXME("(%s, %s, %s, %p, %p, %p): stub\n", debugstr_w(server), debugstr_w(domain),
          debugstr_w(account), password, ou_count, ous);
    if (!domain || !ou_count || !ous)
        return ERROR_INVALID_PARAMETER;
    *ou_count = 0;
    *ous = NULL;
    return ERROR_NO_SUCH_DOMAIN;
}

/************************************************************
 *  NetProvisionComputerAccount (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetProvisionComputerAccount(LPCWSTR domain, LPCWSTR machine_name,
                                                  LPCWSTR ou, LPCWSTR dc_name, DWORD options,
                                                  PBYTE *bin_data, DWORD *bin_data_size,
                                                  LPWSTR *text_data)
{
    FIXME("(%s, %s, %s, %s, %#lx, %p, %p, %p): stub\n", debugstr_w(domain),
          debugstr_w(machine_name), debugstr_w(ou), debugstr_w(dc_name), options,
          bin_data, bin_data_size, text_data);
    if (!domain || !machine_name)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *  NetRequestOfflineDomainJoin (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetRequestOfflineDomainJoin(BYTE *bin_data, DWORD bin_data_size,
                                                  DWORD options, LPCWSTR windows_path)
{
    FIXME("(%p, %lu, %#lx, %s): stub\n", bin_data, bin_data_size, options, debugstr_w(windows_path));
    if (!bin_data || !bin_data_size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *  NetCreateProvisioningPackage (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetCreateProvisioningPackage(void *params, PBYTE *bin_data,
                                                   DWORD *bin_data_size, LPWSTR *text_data)
{
    FIXME("(%p, %p, %p, %p): stub\n", params, bin_data, bin_data_size, text_data);
    if (!params) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *  NetRequestProvisioningPackageInstall (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetRequestProvisioningPackageInstall(BYTE *bin_data, DWORD bin_data_size,
                                                           DWORD options, LPCWSTR windows_path,
                                                           void *reserved)
{
    FIXME("(%p, %lu, %#lx, %s, %p): stub\n", bin_data, bin_data_size, options,
          debugstr_w(windows_path), reserved);
    if (!bin_data || !bin_data_size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *  NetRegisterDomainNameChangeNotification (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetRegisterDomainNameChangeNotification(PHANDLE event_handle)
{
    HANDLE h;

    TRACE("(%p)\n", event_handle);

    if (!event_handle)
        return ERROR_INVALID_PARAMETER;

    h = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!h) return GetLastError();
    *event_handle = h;
    return NERR_Success;
}

/************************************************************
 *  NetUnregisterDomainNameChangeNotification (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetUnregisterDomainNameChangeNotification(HANDLE event_handle)
{
    TRACE("(%p)\n", event_handle);

    if (!event_handle)
        return ERROR_INVALID_PARAMETER;

    if (!CloseHandle(event_handle))
        return GetLastError();
    return NERR_Success;
}

/************************************************************
 *  NetServerAliasAdd (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerAliasAdd(LPCWSTR server, DWORD level, PBYTE buf)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, buf);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerAliasDel (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerAliasDel(LPCWSTR server, DWORD level, PBYTE buf)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, buf);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerAliasEnum (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerAliasEnum(LPCWSTR server, DWORD level, PBYTE *bufptr,
                                         DWORD prefmaxlen, LPDWORD entriesread,
                                         LPDWORD totalentries, LPDWORD resumehandle)
{
    TRACE("(%s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(server), level, bufptr,
          prefmaxlen, entriesread, totalentries, resumehandle);
    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;
    *entriesread = 0;
    *totalentries = 0;
    return NERR_Success;
}

/************************************************************
 *  NetShareDelEx (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareDelEx(LMSTR server, DWORD level, LPBYTE buf)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, buf);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

#ifndef SUPPORTS_REMOTE_ADMIN_PROTOCOL
#define SUPPORTS_REMOTE_ADMIN_PROTOCOL  0x00000002
#define SUPPORTS_RPC                    0x00000004
#define SUPPORTS_SAM_PROTOCOL           0x00000008
#define SUPPORTS_UNICODE                0x00000010
#define SUPPORTS_LOCAL                  0x00000020
#define SUPPORTS_ANY                    0xffffffff
#endif

/************************************************************
 *  NetRemoteComputerSupports (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetRemoteComputerSupports(LPCWSTR unc_server, DWORD options_wanted,
                                                LPDWORD options_supported)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_w(unc_server), options_wanted, options_supported);

    if (!options_supported || !options_wanted)
        return ERROR_INVALID_PARAMETER;

    *options_supported = options_wanted & (SUPPORTS_REMOTE_ADMIN_PROTOCOL | SUPPORTS_RPC | SUPPORTS_LOCAL);
    return NERR_Success;
}

/************************************************************
 *  NetpIsRemote (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetpIsRemote(LPCWSTR computer_name, LPDWORD local_or_remote,
                                   LPWSTR canonicalized_name, DWORD max_len, DWORD flags)
{
    WCHAR local_name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(local_name);
    const WCHAR *bare = computer_name;

    TRACE("(%s, %p, %p, %lu, %#lx)\n", debugstr_w(computer_name), local_or_remote,
          canonicalized_name, max_len, flags);

    if (!local_or_remote) return ERROR_INVALID_PARAMETER;

    if (!computer_name || !*computer_name)
    {
        *local_or_remote = 1; /* ISLOCAL */
        return NERR_Success;
    }

    if (bare[0] == '\\' && bare[1] == '\\') bare += 2;
    if (GetComputerNameW(local_name, &len) && !wcsicmp(bare, local_name))
        *local_or_remote = 1; /* ISLOCAL */
    else
        *local_or_remote = 2; /* ISREMOTE */

    if (canonicalized_name && max_len)
    {
        SIZE_T needed = wcslen(bare) + 3;
        if (max_len < needed) return ERROR_INSUFFICIENT_BUFFER;
        swprintf(canonicalized_name, max_len, L"\\\\%s", bare);
    }
    return NERR_Success;
}

/************************************************************
 *  NetpwNameValidate (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetpwNameValidate(LPCWSTR name, DWORD type, DWORD flags)
{
    SIZE_T len, i;

    TRACE("(%s, %lu, %#lx)\n", debugstr_w(name), type, flags);

    if (!name || !*name)
        return ERROR_INVALID_NAME;

    len = wcslen(name);
    if (len > 256) return ERROR_INVALID_NAME;

    for (i = 0; i < len; i++)
    {
        if (is_illegal_net_char(name[i]))
            return ERROR_INVALID_NAME;
    }
    return NERR_Success;
}

/************************************************************
 *  NetpwNameCompare (NETAPI32.@)
 */
LONG WINAPI NetpwNameCompare(LPCWSTR name1, LPCWSTR name2, DWORD type, DWORD flags)
{
    TRACE("(%s, %s, %lu, %#lx)\n", debugstr_w(name1), debugstr_w(name2), type, flags);
    if (!name1 || !name2) return name1 ? 1 : (name2 ? -1 : 0);
    return wcsicmp(name1, name2);
}

/************************************************************
 *  NetpwNameCanonicalize (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetpwNameCanonicalize(LPCWSTR name, LPWSTR outbuf, DWORD outbuf_len,
                                            DWORD type, DWORD flags)
{
    SIZE_T needed;

    TRACE("(%s, %p, %lu, %lu, %#lx)\n", debugstr_w(name), outbuf, outbuf_len, type, flags);

    if (!name || !outbuf)
        return ERROR_INVALID_PARAMETER;

    needed = (wcslen(name) + 1) * sizeof(WCHAR);
    if (outbuf_len < needed)
        return NERR_BufTooSmall;

    memcpy(outbuf, name, needed);
    return NERR_Success;
}

/************************************************************
 *  NetpwPathType (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetpwPathType(LPCWSTR path, LPDWORD path_type, DWORD flags)
{
    TRACE("(%s, %p, %#lx)\n", debugstr_w(path), path_type, flags);

    if (!path || !*path || !path_type)
        return ERROR_INVALID_PARAMETER;

    if (path[0] == '\\' && path[1] == '\\')
        *path_type = 0x00001000; /* ITYPE_UNC */
    else if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) && path[1] == ':')
        *path_type = 0x00002000; /* ITYPE_PATH_ABSD */
    else
        *path_type = 0x00002006; /* ITYPE_PATH_RELND */

    return NERR_Success;
}

/************************************************************
 *  NetpwPathCompare (NETAPI32.@)
 */
LONG WINAPI NetpwPathCompare(LPCWSTR path1, LPCWSTR path2, DWORD path_type, DWORD flags)
{
    TRACE("(%s, %s, %#lx, %#lx)\n", debugstr_w(path1), debugstr_w(path2), path_type, flags);
    if (!path1 || !path2) return path1 ? 1 : (path2 ? -1 : 0);
    return wcsicmp(path1, path2);
}

/************************************************************
 *  NetpwPathCanonicalize (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetpwPathCanonicalize(LPCWSTR path, LPWSTR outbuf, DWORD outbuf_len,
                                            LPCWSTR prefix, LPDWORD path_type, DWORD flags)
{
    SIZE_T needed;

    TRACE("(%s, %p, %lu, %s, %p, %#lx)\n", debugstr_w(path), outbuf, outbuf_len,
          debugstr_w(prefix), path_type, flags);

    if (!path || !outbuf || !path_type)
        return ERROR_INVALID_PARAMETER;

    needed = (wcslen(path) + 1) * sizeof(WCHAR);
    if (outbuf_len < needed)
        return NERR_BufTooSmall;

    memcpy(outbuf, path, needed);
    return NetpwPathType(outbuf, path_type, flags);
}

/************************************************************
 *  NetpIsUncComputerNameValid (NETAPI32.@)
 */
BOOL WINAPI NetpIsUncComputerNameValid(LPCWSTR name, DWORD unused1, DWORD unused2)
{
    TRACE("(%s)\n", debugstr_w(name));
    if (!name || name[0] != '\\' || name[1] != '\\' || !name[2])
        return FALSE;
    return NetpwNameValidate(name + 2, 0, 0) == NERR_Success;
}

/************************************************************
 *  NetpNtStatusToApiStatus (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetpNtStatusToApiStatus(NTSTATUS status)
{
    return RtlNtStatusToDosError(status);
}

/************************************************************
 *  NetpApiStatusToNtStatus (NETAPI32.@)
 */
NTSTATUS WINAPI NetpApiStatusToNtStatus(NET_API_STATUS status)
{
    switch (status)
    {
    case NERR_Success:            return STATUS_SUCCESS;
    case ERROR_ACCESS_DENIED:     return STATUS_ACCESS_DENIED;
    case ERROR_INVALID_PARAMETER: return STATUS_INVALID_PARAMETER;
    case ERROR_NOT_ENOUGH_MEMORY: return STATUS_NO_MEMORY;
    case ERROR_INVALID_LEVEL:     return STATUS_INVALID_LEVEL;
    case ERROR_NOT_SUPPORTED:     return STATUS_NOT_SUPPORTED;
    case ERROR_FILE_NOT_FOUND:    return STATUS_OBJECT_NAME_NOT_FOUND;
    default:                      return STATUS_UNSUCCESSFUL;
    }
}

/************************************************************
 *  NetpLocalTimeZoneOffset (NETAPI32.@)
 */
LONG WINAPI NetpLocalTimeZoneOffset(void)
{
    TIME_ZONE_INFORMATION tzi;
    DWORD res = GetTimeZoneInformation(&tzi);
    LONG bias = tzi.Bias;

    if (res == TIME_ZONE_ID_DAYLIGHT)
        bias += tzi.DaylightBias;
    else if (res == TIME_ZONE_ID_STANDARD)
        bias += tzi.StandardBias;

    return bias * 60;
}

/************************************************************
 *  NetConnectionEnum (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetConnectionEnum(LPCWSTR server, LPCWSTR qualifier, DWORD level,
                                        PBYTE *bufptr, DWORD prefmaxlen, LPDWORD entriesread,
                                        LPDWORD totalentries, LPDWORD resumehandle)
{
    TRACE("(%s, %s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(server), debugstr_w(qualifier),
          level, bufptr, prefmaxlen, entriesread, totalentries, resumehandle);
    if (!qualifier || !bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;
    if (level != 0 && level != 1)
        return ERROR_INVALID_LEVEL;
    *bufptr = NULL;
    *entriesread = 0;
    *totalentries = 0;
    return NERR_Success;
}

/************************************************************
 *  NetFileClose (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetFileClose(LPCWSTR server, DWORD fileid)
{
    FIXME("(%s, %lu): stub\n", debugstr_w(server), fileid);
    return NERR_FileIdNotFound;
}

/************************************************************
 *  NetFileGetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetFileGetInfo(LPCWSTR server, DWORD fileid, DWORD level, PBYTE *bufptr)
{
    FIXME("(%s, %lu, %lu, %p): stub\n", debugstr_w(server), fileid, level, bufptr);
    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;
    if (level != 2 && level != 3) return ERROR_INVALID_LEVEL;
    return NERR_FileIdNotFound;
}

/************************************************************
 *  NetSessionDel (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetSessionDel(LMSTR server, LMSTR client, LMSTR username)
{
    FIXME("(%s, %s, %s): stub\n", debugstr_w(server), debugstr_w(client), debugstr_w(username));
    return NERR_ClientNameNotFound;
}

/************************************************************
 *  NetSessionGetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetSessionGetInfo(LMSTR server, LMSTR client, LMSTR username,
                                        DWORD level, LPBYTE *bufptr)
{
    FIXME("(%s, %s, %s, %lu, %p): stub\n", debugstr_w(server), debugstr_w(client),
          debugstr_w(username), level, bufptr);
    if (!client || !username || !bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;
    return NERR_ClientNameNotFound;
}

/************************************************************
 *  NetShareCheck (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareCheck(LMSTR server, LMSTR device, LPDWORD type)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(server), debugstr_w(device), type);
    if (!device || !type) return ERROR_INVALID_PARAMETER;
    return NERR_DeviceNotShared;
}

/************************************************************
 *  NetShareSetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareSetInfo(LMSTR server, LMSTR netname, DWORD level,
                                      LPBYTE buf, LPDWORD parm_err)
{
    FIXME("(%s, %s, %lu, %p, %p): stub\n", debugstr_w(server), debugstr_w(netname),
          level, buf, parm_err);
    if (!netname || !buf) return ERROR_INVALID_PARAMETER;
    return NERR_NetNameNotFound;
}

/************************************************************
 *  NetShareEnumSticky (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareEnumSticky(LMSTR server, DWORD level, LPBYTE *bufptr,
                                         DWORD prefmaxlen, LPDWORD entriesread,
                                         LPDWORD totalentries, LPDWORD resumehandle)
{
    TRACE("(%s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(server), level, bufptr,
          prefmaxlen, entriesread, totalentries, resumehandle);
    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;
    *entriesread = 0;
    *totalentries = 0;
    return NERR_Success;
}

/************************************************************
 *  NetShareDelSticky (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetShareDelSticky(LMSTR server, LMSTR netname, DWORD reserved)
{
    FIXME("(%s, %s, %#lx): stub\n", debugstr_w(server), debugstr_w(netname), reserved);
    if (!netname || reserved) return ERROR_INVALID_PARAMETER;
    return NERR_NetNameNotFound;
}

/************************************************************
 *  NetServerSetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerSetInfo(LPCWSTR server, DWORD level, PBYTE buf, LPDWORD parm_err)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(server), level, buf, parm_err);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerComputerNameAdd (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerComputerNameAdd(LPCWSTR server, LPCWSTR emulated_domain,
                                               LPCWSTR emulated_server)
{
    FIXME("(%s, %s, %s): stub\n", debugstr_w(server), debugstr_w(emulated_domain),
          debugstr_w(emulated_server));
    if (!emulated_server) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerComputerNameDel (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerComputerNameDel(LPCWSTR server, LPCWSTR emulated_server)
{
    FIXME("(%s, %s): stub\n", debugstr_w(server), debugstr_w(emulated_server));
    if (!emulated_server) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerTransportAdd (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerTransportAdd(LPCWSTR server, DWORD level, PBYTE buf)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, buf);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerTransportAddEx (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerTransportAddEx(LPCWSTR server, DWORD level, PBYTE buf)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, buf);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerTransportDel (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerTransportDel(LPCWSTR server, DWORD level, PBYTE buf)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, buf);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetServerTransportEnum (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetServerTransportEnum(LPCWSTR server, DWORD level, PBYTE *bufptr,
                                             DWORD prefmaxlen, LPDWORD entriesread,
                                             LPDWORD totalentries, LPDWORD resumehandle)
{
    TRACE("(%s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(server), level, bufptr,
          prefmaxlen, entriesread, totalentries, resumehandle);
    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;
    *entriesread = 0;
    *totalentries = 0;
    return NERR_Success;
}

/************************************************************
 *  NetWkstaSetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetWkstaSetInfo(LMSTR server, DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(server), level, buf, parm_err);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetWkstaTransportAdd (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetWkstaTransportAdd(LMSTR server, DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(server), level, buf, parm_err);
    if (!buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetWkstaTransportDel (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetWkstaTransportDel(LMSTR server, LMSTR transport_name, DWORD ucond)
{
    FIXME("(%s, %s, %lu): stub\n", debugstr_w(server), debugstr_w(transport_name), ucond);
    if (!transport_name) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetWkstaUserSetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetWkstaUserSetInfo(LMSTR reserved, DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(reserved), level, buf, parm_err);
    if (reserved || !buf) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetDfsGetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsGetInfo(LPWSTR entry_path, LPWSTR server, LPWSTR share,
                                    DWORD level, PBYTE *buf)
{
    TRACE("(%s, %s, %s, %lu, %p)\n", debugstr_w(entry_path), debugstr_w(server),
          debugstr_w(share), level, buf);
    if (!entry_path || !buf) return ERROR_INVALID_PARAMETER;
    *buf = NULL;
    return NERR_DfsNoSuchVolume;
}

/************************************************************
 *  NetDfsGetClientInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsGetClientInfo(LPWSTR entry_path, LPWSTR server, LPWSTR share,
                                          DWORD level, PBYTE *buf)
{
    return NetDfsGetInfo(entry_path, server, share, level, buf);
}

/************************************************************
 *  NetDfsSetClientInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsSetClientInfo(LPWSTR entry_path, LPWSTR server, LPWSTR share,
                                          DWORD level, PBYTE buf)
{
    TRACE("(%s, %s, %s, %lu, %p)\n", debugstr_w(entry_path), debugstr_w(server),
          debugstr_w(share), level, buf);
    if (!entry_path || !buf) return ERROR_INVALID_PARAMETER;
    return NERR_DfsNoSuchVolume;
}

/************************************************************
 *  NetDfsEnum (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsEnum(LPWSTR dfs_name, DWORD level, DWORD prefmaxlen,
                                 PBYTE *buf, LPDWORD entriesread, LPDWORD resumehandle)
{
    TRACE("(%s, %lu, %lu, %p, %p, %p)\n", debugstr_w(dfs_name), level, prefmaxlen,
          buf, entriesread, resumehandle);
    if (!dfs_name || !buf || !entriesread) return ERROR_INVALID_PARAMETER;
    *buf = NULL;
    *entriesread = 0;
    return ERROR_NO_MORE_ITEMS;
}

/************************************************************
 *  NetDfsAdd (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsAdd(LPWSTR entry_path, LPWSTR server, LPWSTR share,
                                LPWSTR comment, DWORD flags)
{
    FIXME("(%s, %s, %s, %s, %#lx): stub\n", debugstr_w(entry_path), debugstr_w(server),
          debugstr_w(share), debugstr_w(comment), flags);
    if (!entry_path || !server || !share) return ERROR_INVALID_PARAMETER;
    return ERROR_ACCESS_DENIED;
}

/************************************************************
 *  NetDfsRemove (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsRemove(LPWSTR entry_path, LPWSTR server, LPWSTR share)
{
    FIXME("(%s, %s, %s): stub\n", debugstr_w(entry_path), debugstr_w(server), debugstr_w(share));
    if (!entry_path) return ERROR_INVALID_PARAMETER;
    return NERR_DfsNoSuchVolume;
}

/************************************************************
 *  NetDfsSetInfo (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsSetInfo(LPWSTR entry_path, LPWSTR server, LPWSTR share,
                                    DWORD level, PBYTE buf)
{
    FIXME("(%s, %s, %s, %lu, %p): stub\n", debugstr_w(entry_path), debugstr_w(server),
          debugstr_w(share), level, buf);
    if (!entry_path || !buf) return ERROR_INVALID_PARAMETER;
    return NERR_DfsNoSuchVolume;
}

/************************************************************
 *  NetDfsMove (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsMove(LPWSTR old_path, LPWSTR new_path, ULONG flags)
{
    FIXME("(%s, %s, %#lx): stub\n", debugstr_w(old_path), debugstr_w(new_path), flags);
    if (!old_path || !new_path) return ERROR_INVALID_PARAMETER;
    return NERR_DfsNoSuchVolume;
}

/************************************************************
 *  NetDfsRename (NETAPI32.@)
 */
NET_API_STATUS WINAPI NetDfsRename(LPWSTR path, LPWSTR new_path, DWORD flags, void *reserved1, void *reserved2)
{
    FIXME("(%s, %s, %#lx): stub\n", debugstr_w(path), debugstr_w(new_path), flags);
    if (!path || !new_path) return ERROR_INVALID_PARAMETER;
    return NERR_DfsNoSuchVolume;
}

/************************************************************
 *  DavAddConnection (NETAPI32.@)
 */
DWORD WINAPI DavAddConnection(HANDLE *conn_handle, LPCWSTR remote_name, LPCWSTR user_name,
                              LPCWSTR password, PBYTE client_cert, DWORD cert_size)
{
    FIXME("(%p, %s, %s, %p, %p, %lu): stub\n", conn_handle, debugstr_w(remote_name),
          debugstr_w(user_name), password, client_cert, cert_size);
    if (!conn_handle || !remote_name) return ERROR_INVALID_PARAMETER;
    *conn_handle = NULL;
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *  DavDeleteConnection (NETAPI32.@)
 */
DWORD WINAPI DavDeleteConnection(HANDLE conn_handle)
{
    FIXME("(%p): stub\n", conn_handle);
    if (!conn_handle) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/************************************************************
 *  DavFlushFile (NETAPI32.@)
 */
DWORD WINAPI DavFlushFile(HANDLE file_handle)
{
    TRACE("(%p)\n", file_handle);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE)
        return ERROR_INVALID_HANDLE;
    return FlushFileBuffers(file_handle) ? ERROR_SUCCESS : GetLastError();
}

/************************************************************
 *  DavGetExtendedError (NETAPI32.@)
 */
DWORD WINAPI DavGetExtendedError(HANDLE file_handle, DWORD *ext_error, LPWSTR ext_error_str,
                                 DWORD *cch_size)
{
    TRACE("(%p, %p, %p, %p)\n", file_handle, ext_error, ext_error_str, cch_size);
    if (!ext_error || !cch_size) return ERROR_INVALID_PARAMETER;
    *ext_error = ERROR_SUCCESS;
    if (ext_error_str && *cch_size) ext_error_str[0] = 0;
    *cch_size = 0;
    return ERROR_SUCCESS;
}
