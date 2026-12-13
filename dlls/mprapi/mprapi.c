/*
 * Copyright (C) 2006 Dmitry Timoshkov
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "mprapi.h"
#include "mprerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mprapi);

#define MPR_MAGIC_ADMIN  0x4d505241 /* MPRA */
#define MPR_MAGIC_CONFIG 0x4d505243 /* MPRC */
#define MPR_MAGIC_MIB    0x4d50524d /* MPRM */
#define MPR_MAGIC_USER   0x4d505255 /* MPRU */
#define MPR_MAGIC_USRV   0x4d505253 /* MPRS */

#define MAX_MPR_HANDLES 64

static CRITICAL_SECTION mpr_cs;
static CRITICAL_SECTION_DEBUG mpr_cs_debug =
{
    0, 0, &mpr_cs,
    { &mpr_cs_debug.ProcessLocksList, &mpr_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": mpr_cs") }
};
static CRITICAL_SECTION mpr_cs = { &mpr_cs_debug, -1, 0, 0, 0, 0 };

struct mpr_handle_entry
{
    DWORD magic;
    WCHAR server_name[256];
};

static struct mpr_handle_entry mpr_handles[MAX_MPR_HANDLES];

static HANDLE mpr_alloc_handle(DWORD magic, LPCWSTR server)
{
    ULONG_PTR i;

    EnterCriticalSection(&mpr_cs);
    for (i = 0; i < MAX_MPR_HANDLES; i++)
    {
        if (!mpr_handles[i].magic)
        {
            memset(&mpr_handles[i], 0, sizeof(mpr_handles[i]));
            mpr_handles[i].magic = magic;
            if (server)
                wcsncpy(mpr_handles[i].server_name, server, ARRAY_SIZE(mpr_handles[i].server_name) - 1);
            LeaveCriticalSection(&mpr_cs);
            return (HANDLE)(i + 0x3001);
        }
    }
    LeaveCriticalSection(&mpr_cs);
    return NULL;
}

static BOOL mpr_valid_handle(DWORD magic, HANDLE h)
{
    ULONG_PTR idx = (ULONG_PTR)h - 0x3001;
    BOOL ok;

    EnterCriticalSection(&mpr_cs);
    ok = (idx < MAX_MPR_HANDLES && mpr_handles[idx].magic == magic);
    LeaveCriticalSection(&mpr_cs);
    return ok;
}

static void mpr_free_handle(DWORD magic, HANDLE h)
{
    ULONG_PTR idx = (ULONG_PTR)h - 0x3001;

    EnterCriticalSection(&mpr_cs);
    if (idx < MAX_MPR_HANDLES && mpr_handles[idx].magic == magic)
        memset(&mpr_handles[idx], 0, sizeof(mpr_handles[idx]));
    LeaveCriticalSection(&mpr_cs);
}

/* Buffer free helpers */

DWORD APIENTRY MprAdminBufferFree(LPVOID buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer)
        HeapFree(GetProcessHeap(), 0, buffer);
    return NO_ERROR;
}

DWORD APIENTRY MprConfigBufferFree(LPVOID buffer)
{
    return MprAdminBufferFree(buffer);
}

DWORD APIENTRY MprAdminMIBBufferFree(LPVOID buffer)
{
    return MprAdminBufferFree(buffer);
}

DWORD APIENTRY MprAdminFreeRoutingDomainConfigEx(LPVOID buffer)
{
    return MprAdminBufferFree(buffer);
}

DWORD APIENTRY MprConfigFreeRoutingDomainConfigEx(LPVOID buffer)
{
    return MprAdminBufferFree(buffer);
}

void APIENTRY MprFreeInterfaceInfoEx(DWORD version, LPVOID buffer)
{
    MprAdminBufferFree(buffer);
}

/* Error strings & service status */

DWORD APIENTRY MprAdminGetErrorString(DWORD mprerror, LPWSTR *localstr)
{
    WCHAR msg[128];
    LPWSTR buf;
    SIZE_T bytes;

    TRACE("(0x%lx/%lu, %p)\n", mprerror, mprerror, localstr);
    if (!localstr)
        return ERROR_INVALID_PARAMETER;

    *localstr = NULL;
    if (mprerror == NO_ERROR)
        wcscpy(msg, L"The operation completed successfully.");
    else
        swprintf(msg, ARRAY_SIZE(msg), L"Router and Remote Access error %lu", mprerror);

    bytes = (wcslen(msg) + 1) * sizeof(WCHAR);
    buf = LocalAlloc(LPTR, bytes);
    if (!buf)
        return ERROR_NOT_ENOUGH_MEMORY;
    memcpy(buf, msg, bytes);
    *localstr = buf;
    return NO_ERROR;
}

BOOL APIENTRY MprAdminIsServiceRunning(LPWSTR server)
{
    TRACE("(%s)\n", debugstr_w(server));
    return FALSE;
}

DWORD APIENTRY MprAdminIsServiceInitialized(LPWSTR server, BOOL *initialized)
{
    TRACE("(%s, %p)\n", debugstr_w(server), initialized);
    if (!initialized)
        return ERROR_INVALID_PARAMETER;
    *initialized = FALSE;
    return NO_ERROR;
}

DWORD APIENTRY MprAdminIsModernStackEnabled(LPWSTR server, BOOL *enabled)
{
    if (!enabled) return ERROR_INVALID_PARAMETER;
    *enabled = FALSE;
    return NO_ERROR;
}

DWORD APIENTRY MprAdminIsMultiTenancyEnabled(LPWSTR server, BOOL *enabled)
{
    if (!enabled) return ERROR_INVALID_PARAMETER;
    *enabled = FALSE;
    return NO_ERROR;
}

DWORD APIENTRY MprConfigIsMultiTenancyEnabled(HANDLE config, BOOL *enabled)
{
    if (!enabled) return ERROR_INVALID_PARAMETER;
    if (!mpr_valid_handle(MPR_MAGIC_CONFIG, config)) return ERROR_INVALID_HANDLE;
    *enabled = FALSE;
    return NO_ERROR;
}

/* Server / Config / MIB / User connect & disconnect */

DWORD APIENTRY MprAdminServerConnect(LPWSTR server_name, MPR_SERVER_HANDLE *handle)
{
    HANDLE h;

    TRACE("(%s, %p)\n", debugstr_w(server_name), handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;

    h = mpr_alloc_handle(MPR_MAGIC_ADMIN, server_name);
    if (!h)
        return ERROR_NOT_ENOUGH_MEMORY;
    *handle = h;
    return NO_ERROR;
}

void APIENTRY MprAdminServerDisconnect(MPR_SERVER_HANDLE handle)
{
    TRACE("(%p)\n", handle);
    mpr_free_handle(MPR_MAGIC_ADMIN, handle);
}

DWORD APIENTRY MprAdminServerGetInfo(MPR_SERVER_HANDLE handle, DWORD level, LPBYTE *buffer)
{
    MPR_SERVER_0 *info;

    TRACE("(%p, %lu, %p)\n", handle, level, buffer);
    if (!buffer) return ERROR_INVALID_PARAMETER;
    *buffer = NULL;
    if (!mpr_valid_handle(MPR_MAGIC_ADMIN, handle)) return ERROR_INVALID_HANDLE;
    if (level != 0) return ERROR_NOT_SUPPORTED;

    info = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*info));
    if (!info) return ERROR_NOT_ENOUGH_MEMORY;
    info->fLanOnlyMode = TRUE;
    *buffer = (LPBYTE)info;
    return NO_ERROR;
}

DWORD APIENTRY MprConfigServerConnect(LPWSTR server_name, HANDLE *hmprconfig)
{
    HANDLE h;

    TRACE("(%s, %p)\n", debugstr_w(server_name), hmprconfig);
    if (!hmprconfig)
        return ERROR_INVALID_PARAMETER;

    h = mpr_alloc_handle(MPR_MAGIC_CONFIG, server_name);
    if (!h)
        return ERROR_NOT_ENOUGH_MEMORY;
    *hmprconfig = h;
    return NO_ERROR;
}

void APIENTRY MprConfigServerDisconnect(HANDLE hmprconfig)
{
    TRACE("(%p)\n", hmprconfig);
    mpr_free_handle(MPR_MAGIC_CONFIG, hmprconfig);
}

DWORD APIENTRY MprConfigServerRefresh(HANDLE hmprconfig)
{
    TRACE("(%p)\n", hmprconfig);
    if (!mpr_valid_handle(MPR_MAGIC_CONFIG, hmprconfig)) return ERROR_INVALID_HANDLE;
    return NO_ERROR;
}

DWORD APIENTRY MprConfigServerGetInfo(HANDLE hmprconfig, DWORD level, LPBYTE *buffer)
{
    MPR_SERVER_0 *info;

    TRACE("(%p, %lu, %p)\n", hmprconfig, level, buffer);
    if (!buffer) return ERROR_INVALID_PARAMETER;
    *buffer = NULL;
    if (!mpr_valid_handle(MPR_MAGIC_CONFIG, hmprconfig)) return ERROR_INVALID_HANDLE;
    if (level != 0) return ERROR_NOT_SUPPORTED;

    info = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*info));
    if (!info) return ERROR_NOT_ENOUGH_MEMORY;
    info->fLanOnlyMode = TRUE;
    *buffer = (LPBYTE)info;
    return NO_ERROR;
}

DWORD APIENTRY MprConfigGetFriendlyName(HANDLE hmprconfig, PWSTR guid_name, PWCHAR buffer, DWORD buf_size)
{
    SIZE_T needed;

    TRACE("(%p, %s, %p, %lu)\n", hmprconfig, debugstr_w(guid_name), buffer, buf_size);
    if (!guid_name || !buffer) return ERROR_INVALID_PARAMETER;
    if (!mpr_valid_handle(MPR_MAGIC_CONFIG, hmprconfig)) return ERROR_INVALID_HANDLE;

    needed = (wcslen(guid_name) + 1) * sizeof(WCHAR);
    if (buf_size < needed)
        return ERROR_INSUFFICIENT_BUFFER;
    memcpy(buffer, guid_name, needed);
    return NO_ERROR;
}

DWORD APIENTRY MprConfigGetGuidName(HANDLE hmprconfig, PWSTR friendly_name, PWCHAR buffer, DWORD buf_size)
{
    return MprConfigGetFriendlyName(hmprconfig, friendly_name, buffer, buf_size);
}

DWORD APIENTRY MprAdminMIBServerConnect(LPWSTR server_name, MIB_SERVER_HANDLE *handle)
{
    HANDLE h;

    TRACE("(%s, %p)\n", debugstr_w(server_name), handle);
    if (!handle) return ERROR_INVALID_PARAMETER;
    h = mpr_alloc_handle(MPR_MAGIC_MIB, server_name);
    if (!h) return ERROR_NOT_ENOUGH_MEMORY;
    *handle = h;
    return NO_ERROR;
}

void APIENTRY MprAdminMIBServerDisconnect(MIB_SERVER_HANDLE handle)
{
    TRACE("(%p)\n", handle);
    mpr_free_handle(MPR_MAGIC_MIB, handle);
}

DWORD APIENTRY MprAdminUserServerConnect(LPWSTR server_name, BOOL local_machine, HANDLE *handle)
{
    HANDLE h;

    TRACE("(%s, %d, %p)\n", debugstr_w(server_name), local_machine, handle);
    if (!handle) return ERROR_INVALID_PARAMETER;
    h = mpr_alloc_handle(MPR_MAGIC_USRV, server_name);
    if (!h) return ERROR_NOT_ENOUGH_MEMORY;
    *handle = h;
    return NO_ERROR;
}

void APIENTRY MprAdminUserServerDisconnect(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    mpr_free_handle(MPR_MAGIC_USRV, handle);
}

DWORD APIENTRY MprAdminUserOpen(LPWSTR server_name, LPWSTR user_name, HANDLE *user_handle)
{
    HANDLE h;

    TRACE("(%s, %s, %p)\n", debugstr_w(server_name), debugstr_w(user_name), user_handle);
    if (!user_name || !user_handle) return ERROR_INVALID_PARAMETER;
    h = mpr_alloc_handle(MPR_MAGIC_USER, user_name);
    if (!h) return ERROR_NOT_ENOUGH_MEMORY;
    *user_handle = h;
    return NO_ERROR;
}

void APIENTRY MprAdminUserClose(HANDLE user_handle)
{
    TRACE("(%p)\n", user_handle);
    mpr_free_handle(MPR_MAGIC_USER, user_handle);
}

/* Enumerators returning clean empty lists */

static DWORD mpr_empty_enum_7(HANDLE h, DWORD magic, LPBYTE *buf, LPDWORD read, LPDWORD total)
{
    if (!buf || !read || !total) return ERROR_INVALID_PARAMETER;
    *buf = NULL;
    *read = 0;
    *total = 0;
    if (magic && !mpr_valid_handle(magic, h)) return ERROR_INVALID_HANDLE;
    return NO_ERROR;
}

DWORD APIENTRY MprAdminConnectionEnum(HANDLE h, DWORD level, LPBYTE *buf, DWORD prefmaxlen, LPDWORD read, LPDWORD total, LPDWORD resume)
{
    return mpr_empty_enum_7(h, MPR_MAGIC_ADMIN, buf, read, total);
}

DWORD APIENTRY MprAdminConnectionEnumEx(HANDLE h, void *a2, DWORD prefmaxlen, LPDWORD read, LPDWORD total, LPBYTE *buf, LPDWORD resume)
{
    return mpr_empty_enum_7(h, MPR_MAGIC_ADMIN, buf, read, total);
}

DWORD APIENTRY MprAdminInterfaceEnum(HANDLE h, DWORD level, LPBYTE *buf, DWORD prefmaxlen, LPDWORD read, LPDWORD total, LPDWORD resume)
{
    return mpr_empty_enum_7(h, MPR_MAGIC_ADMIN, buf, read, total);
}

DWORD APIENTRY MprAdminPortEnum(HANDLE h, DWORD level, HANDLE conn, LPBYTE *buf, DWORD prefmaxlen, LPDWORD read, LPDWORD total, LPDWORD resume)
{
    return mpr_empty_enum_7(h, MPR_MAGIC_ADMIN, buf, read, total);
}

DWORD APIENTRY MprAdminDeviceEnum(HANDLE h, DWORD level, LPBYTE *buf, LPDWORD total)
{
    if (!buf || !total) return ERROR_INVALID_PARAMETER;
    *buf = NULL;
    *total = 0;
    if (!mpr_valid_handle(MPR_MAGIC_ADMIN, h)) return ERROR_INVALID_HANDLE;
    return NO_ERROR;
}

DWORD APIENTRY MprConfigInterfaceEnum(HANDLE h, DWORD level, LPBYTE *buf, DWORD prefmaxlen, LPDWORD read, LPDWORD total, LPDWORD resume)
{
    return mpr_empty_enum_7(h, MPR_MAGIC_CONFIG, buf, read, total);
}

DWORD APIENTRY MprConfigTransportEnum(HANDLE h, DWORD level, LPBYTE *buf, DWORD prefmaxlen, LPDWORD read, LPDWORD total, LPDWORD resume)
{
    return mpr_empty_enum_7(h, MPR_MAGIC_CONFIG, buf, read, total);
}

DWORD APIENTRY MprConfigInterfaceTransportEnum(HANDLE h, HANDLE iface, DWORD level, LPBYTE *buf, DWORD prefmaxlen, LPDWORD read, LPDWORD total, LPDWORD resume)
{
    return mpr_empty_enum_7(h, MPR_MAGIC_CONFIG, buf, read, total);
}

/* Remaining MprAdmin / MprConfig / MprDomain / RasAdmin exports */

#define MPR_STUB_1(name) \
DWORD APIENTRY name(void *a1) { FIXME("(%p) stub\n", a1); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_2(name) \
DWORD APIENTRY name(void *a1, void *a2) { FIXME("(%p, %p) stub\n", a1, a2); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_3(name) \
DWORD APIENTRY name(void *a1, void *a2, void *a3) { FIXME("(%p, %p, %p) stub\n", a1, a2, a3); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_4(name) \
DWORD APIENTRY name(void *a1, void *a2, void *a3, void *a4) { FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_5(name) \
DWORD APIENTRY name(void *a1, void *a2, void *a3, void *a4, void *a5) { FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_6(name) \
DWORD APIENTRY name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_7(name) \
DWORD APIENTRY name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_8(name) \
DWORD APIENTRY name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define MPR_STUB_9(name) \
DWORD APIENTRY name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }

MPR_STUB_2(MprAdminAddRoutingDomain)
MPR_STUB_2(MprAdminConnectionClearStats)
MPR_STUB_4(MprAdminConnectionGetInfo)
MPR_STUB_3(MprAdminConnectionGetInfoEx)
MPR_STUB_3(MprAdminConnectionRemoveQuarantine)
MPR_STUB_2(MprAdminDeleteRoutingDomain)
MPR_STUB_2(MprAdminDeregisterConnectionNotification)
MPR_STUB_3(MprAdminEstablishDomainRasServer)
MPR_STUB_3(MprAdminGetPDCServer)
MPR_STUB_9(MprAdminGetProtocolStatistics)
MPR_STUB_3(MprAdminGetRoutingDomainId)
MPR_STUB_2(MprAdminInterfaceAddIkev2Policy)
MPR_STUB_2(MprAdminInterfaceClearStatisticsEx)
MPR_STUB_4(MprAdminInterfaceConnect)
MPR_STUB_4(MprAdminInterfaceCreate)
MPR_STUB_3(MprAdminInterfaceCreateEx)
MPR_STUB_2(MprAdminInterfaceDelete)
MPR_STUB_5(MprAdminInterfaceDeviceGetInfo)
MPR_STUB_5(MprAdminInterfaceDeviceSetInfo)
MPR_STUB_2(MprAdminInterfaceDisconnect)
MPR_STUB_8(MprAdminInterfaceEnumEx)
MPR_STUB_5(MprAdminInterfaceGetCredentials)
MPR_STUB_4(MprAdminInterfaceGetCredentialsEx)
MPR_STUB_3(MprAdminInterfaceGetCustomInfoEx)
MPR_STUB_4(MprAdminInterfaceGetHandle)
MPR_STUB_4(MprAdminInterfaceGetInfo)
MPR_STUB_4(MprAdminInterfaceGetInfoEx)
MPR_STUB_4(MprAdminInterfaceGetStatisticsEx)
MPR_STUB_4(MprAdminInterfaceQueryUpdateResult)
MPR_STUB_5(MprAdminInterfaceSetCredentials)
MPR_STUB_4(MprAdminInterfaceSetCredentialsEx)
MPR_STUB_3(MprAdminInterfaceSetCustomInfoEx)
MPR_STUB_4(MprAdminInterfaceSetInfo)
MPR_STUB_3(MprAdminInterfaceSetInfoEx)
MPR_STUB_5(MprAdminInterfaceTransportAdd)
MPR_STUB_5(MprAdminInterfaceTransportGetInfo)
MPR_STUB_3(MprAdminInterfaceTransportRemove)
MPR_STUB_5(MprAdminInterfaceTransportSetInfo)
MPR_STUB_2(MprAdminInterfaceUpdatePhonebookInfo)
MPR_STUB_4(MprAdminInterfaceUpdateRoutes)
MPR_STUB_3(MprAdminIsDomainRasServer)
MPR_STUB_5(MprAdminMIBEntryCreate)
MPR_STUB_5(MprAdminMIBEntryDelete)
MPR_STUB_7(MprAdminMIBEntryGet)
MPR_STUB_7(MprAdminMIBEntryGetFirst)
MPR_STUB_7(MprAdminMIBEntryGetNext)
MPR_STUB_5(MprAdminMIBEntrySet)
MPR_STUB_2(MprAdminMarkServerOffline)
MPR_STUB_2(MprAdminPortClearStats)
MPR_STUB_2(MprAdminPortDisconnect)
MPR_STUB_4(MprAdminPortGetInfo)
MPR_STUB_2(MprAdminPortReset)
MPR_STUB_6(MprAdminProtocolAction)
MPR_STUB_2(MprAdminRegisterConnectionNotification)
MPR_STUB_8(MprAdminRoutingDomainConnectionEnumEx)
MPR_STUB_5(MprAdminRoutingDomainGetConfigEx)
MPR_STUB_2(MprAdminRoutingDomainSetConfigEx)
MPR_STUB_4(MprAdminRoutingDomainsEnumEx)
MPR_STUB_3(MprAdminSendUserMessage)
MPR_STUB_3(MprAdminServerGetCredentials)
MPR_STUB_2(MprAdminServerGetInfoEx)
MPR_STUB_3(MprAdminServerSetCredentials)
MPR_STUB_3(MprAdminServerSetInfo)
MPR_STUB_2(MprAdminServerSetInfoEx)
MPR_STUB_8(MprAdminTransportCreate)
MPR_STUB_6(MprAdminTransportGetInfo)
MPR_STUB_6(MprAdminTransportSetInfo)
MPR_STUB_3(MprAdminUpdateConnection)
MPR_STUB_2(MprAdminUpgradeUsers)
MPR_STUB_4(MprAdminUserGetInfo)
MPR_STUB_3(MprAdminUserRead)
MPR_STUB_2(MprAdminUserReadProfFlags)
MPR_STUB_4(MprAdminUserSetInfo)
MPR_STUB_3(MprAdminUserWrite)
MPR_STUB_2(MprAdminUserWriteProfFlags)

MPR_STUB_2(MprConfigAddRoutingDomain)
MPR_STUB_2(MprConfigDeleteRoutingDomain)
MPR_STUB_4(MprConfigFilterGetInfo)
MPR_STUB_4(MprConfigFilterSetInfo)
MPR_STUB_3(MprConfigGetRoutingDomainId)
MPR_STUB_4(MprConfigInterfaceCreate)
MPR_STUB_3(MprConfigInterfaceCreateEx)
MPR_STUB_2(MprConfigInterfaceDelete)
MPR_STUB_8(MprConfigInterfaceEnumEx)
MPR_STUB_3(MprConfigInterfaceGetCustomInfoEx)
MPR_STUB_3(MprConfigInterfaceGetHandle)
MPR_STUB_5(MprConfigInterfaceGetInfo)
MPR_STUB_4(MprConfigInterfaceGetInfoEx)
MPR_STUB_3(MprConfigInterfaceSetCustomInfoEx)
MPR_STUB_4(MprConfigInterfaceSetInfo)
MPR_STUB_3(MprConfigInterfaceSetInfoEx)
MPR_STUB_7(MprConfigInterfaceTransportAdd)
MPR_STUB_4(MprConfigInterfaceTransportGetHandle)
MPR_STUB_5(MprConfigInterfaceTransportGetInfo)
MPR_STUB_3(MprConfigInterfaceTransportRemove)
MPR_STUB_5(MprConfigInterfaceTransportSetInfo)
MPR_STUB_4(MprConfigRoutingDomainEnumEx)
MPR_STUB_5(MprConfigRoutingDomainGetConfigEx)
MPR_STUB_2(MprConfigRoutingDomainSetConfigEx)
MPR_STUB_2(MprConfigServerBackup)
MPR_STUB_2(MprConfigServerGetInfoEx)
MPR_STUB_2(MprConfigServerInstall)
MPR_STUB_2(MprConfigServerRestore)
MPR_STUB_3(MprConfigServerSetInfo)
MPR_STUB_2(MprConfigServerSetInfoEx)
MPR_STUB_9(MprConfigTransportCreate)
MPR_STUB_2(MprConfigTransportDelete)
MPR_STUB_3(MprConfigTransportGetHandle)
MPR_STUB_7(MprConfigTransportGetInfo)
MPR_STUB_7(MprConfigTransportSetInfo)

MPR_STUB_3(MprDomainQueryRasServer)
MPR_STUB_3(MprDomainRegisterRasServer)
MPR_STUB_3(MprGetUsrParams)
MPR_STUB_1(MprPortSetUsage)
MPR_STUB_1(MprUpgradeRouterConfigHelper)
MPR_STUB_2(RasPrivilegeAndCallBackNumber)

/* Legacy Wine spec exports (preserved & resolved) */
MPR_STUB_2(MprDomainQueryAccess)
MPR_STUB_2(MprDomainSetAccess)
MPR_STUB_3(MprSetupIpInIpInterfaceFriendlyNameCreate)
MPR_STUB_2(MprSetupIpInIpInterfaceFriendlyNameDelete)
MPR_STUB_3(MprSetupIpInIpInterfaceFriendlyNameEnum)
DWORD APIENTRY MprSetupIpInIpInterfaceFriendlyNameFree(LPVOID p) { return MprAdminBufferFree(p); }
DWORD APIENTRY RasAdminBufferFree(LPVOID p) { return MprAdminBufferFree(p); }
MPR_STUB_2(RasAdminConnectionClearStats)
MPR_STUB_7(RasAdminConnectionEnum)
MPR_STUB_4(RasAdminConnectionGetInfo)
DWORD APIENTRY RasAdminGetErrorString(DWORD err, LPWSTR *str) { return MprAdminGetErrorString(err, str); }
MPR_STUB_3(RasAdminGetPDCServer)
BOOL APIENTRY RasAdminIsServiceRunning(LPWSTR s) { return MprAdminIsServiceRunning(s); }
MPR_STUB_2(RasAdminPortClearStats)
MPR_STUB_2(RasAdminPortDisconnect)
MPR_STUB_8(RasAdminPortEnum)
MPR_STUB_4(RasAdminPortGetInfo)
MPR_STUB_2(RasAdminPortReset)
DWORD APIENTRY RasAdminServerConnect(LPWSTR s, MPR_SERVER_HANDLE *h) { return MprAdminServerConnect(s, h); }
void APIENTRY RasAdminServerDisconnect(MPR_SERVER_HANDLE h) { MprAdminServerDisconnect(h); }
MPR_STUB_4(RasAdminUserGetInfo)
MPR_STUB_4(RasAdminUserSetInfo)
