/*
 * Wi-Fi Direct (WFD) clean-room APIs for wlanapi.dll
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

#include "wlanapi_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wlanapi);

static CRITICAL_SECTION wfd_cs;
static CRITICAL_SECTION_DEBUG wfd_cs_debug =
{
    0, 0, &wfd_cs,
    { &wfd_cs_debug.ProcessLocksList, &wfd_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": wfd_cs") }
};
static CRITICAL_SECTION wfd_cs = { &wfd_cs_debug, -1, 0, 0, 0, 0 };

struct wine_wfd
{
    DWORD magic;
    DWORD version;
};

static struct wine_wfd wfd_handles[64];

static struct wine_wfd *wfd_lookup_locked(HANDLE handle)
{
    ULONG_PTR i = (ULONG_PTR)handle - 0x1001;

    if (i < ARRAY_SIZE(wfd_handles) && wfd_handles[i].magic == WFD_MAGIC)
        return &wfd_handles[i];

    return NULL;
}

static BOOL wfd_handle_valid(HANDLE handle)
{
    BOOL ok;

    EnterCriticalSection(&wfd_cs);
    ok = (wfd_lookup_locked(handle) != NULL);
    LeaveCriticalSection(&wfd_cs);
    return ok;
}

DWORD WINAPI WFDOpenHandle(DWORD client_version, DWORD *negotiated_version, HANDLE *client_handle)
{
    ULONG_PTR i;

    TRACE("(%lu, %p, %p)\n", client_version, negotiated_version, client_handle);

    if (!negotiated_version || !client_handle)
        return ERROR_INVALID_PARAMETER;

    if (client_version != 1 && client_version != 2)
        return ERROR_NOT_SUPPORTED;

    EnterCriticalSection(&wfd_cs);
    for (i = 0; i < ARRAY_SIZE(wfd_handles); i++)
    {
        if (!wfd_handles[i].magic)
        {
            wfd_handles[i].magic = WFD_MAGIC;
            wfd_handles[i].version = client_version;
            *negotiated_version = client_version;
            *client_handle = (HANDLE)(i + 0x1001);
            LeaveCriticalSection(&wfd_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&wfd_cs);
    return ERROR_REMOTE_SESSION_LIMIT_EXCEEDED;
}

DWORD WINAPI WFDCloseHandle(HANDLE client_handle)
{
    struct wine_wfd *wfd;

    TRACE("(%p)\n", client_handle);

    if (!client_handle)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&wfd_cs);
    wfd = wfd_lookup_locked(client_handle);
    if (!wfd)
    {
        LeaveCriticalSection(&wfd_cs);
        return ERROR_INVALID_HANDLE;
    }
    memset(wfd, 0, sizeof(*wfd));
    LeaveCriticalSection(&wfd_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI WFDOpenHandleInt(DWORD client_version, DWORD *negotiated_version, HANDLE *client_handle)
{
    return WFDOpenHandle(client_version, negotiated_version, client_handle);
}

DWORD WINAPI WFDCloseHandleInt(HANDLE client_handle)
{
    return WFDCloseHandle(client_handle);
}

DWORD WINAPI WFDLowPrivOpenHandleInt(DWORD client_version, DWORD *negotiated_version, HANDLE *client_handle)
{
    return WFDOpenHandle(client_version, negotiated_version, client_handle);
}

DWORD WINAPI WFDLowPrivCloseHandleInt(HANDLE client_handle)
{
    return WFDCloseHandle(client_handle);
}

void WINAPI WFDFreeMemoryInt(void *ptr)
{
    WlanFreeMemory(ptr);
}

DWORD WINAPI WFDStartOpenSession(HANDLE client_handle, void *device_address, void *context,
                                 void *callback, HANDLE *session_handle)
{
    TRACE("(%p, %p, %p, %p, %p)\n", client_handle, device_address, context, callback, session_handle);

    if (!client_handle || !device_address || !callback || !session_handle)
        return ERROR_INVALID_PARAMETER;
    if (!wfd_handle_valid(client_handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WFDCancelOpenSession(HANDLE session_handle)
{
    TRACE("(%p)\n", session_handle);
    if (!session_handle)
        return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI WFDCloseSession(HANDLE session_handle)
{
    TRACE("(%p)\n", session_handle);
    if (!session_handle)
        return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI WFDOpenLegacySession(HANDLE client_handle, void *device_address,
                                  HANDLE *session_handle, GUID *interface_guid)
{
    TRACE("(%p, %p, %p, %p)\n", client_handle, device_address, session_handle, interface_guid);

    if (!client_handle || !device_address || !session_handle || !interface_guid)
        return ERROR_INVALID_PARAMETER;
    if (!wfd_handle_valid(client_handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WFDUpdateDeviceVisibility(void *device_address)
{
    TRACE("(%p)\n", device_address);
    if (!device_address)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WFDIsInterfaceWiFiDirect(HANDLE handle, const GUID *guid, DWORD *is_wfd,
                                      void *a4, void *a5, void *a6)
{
    TRACE("(%p, %s, %p, %p, %p, %p)\n", handle, wine_dbgstr_guid(guid), is_wfd, a4, a5, a6);
    if (is_wfd)
        *is_wfd = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WFDIsWiFiDirectRunningOnWiFiAdapter(HANDLE handle, const GUID *guid, BOOL *running,
                                                 void *a4, void *a5)
{
    TRACE("(%p, %s, %p, %p, %p)\n", handle, wine_dbgstr_guid(guid), running, a4, a5);
    if (running)
        *running = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI WFDLowPrivIsWfdSupportedInt(BOOL *supported)
{
    TRACE("(%p)\n", supported);
    if (!supported)
        return ERROR_INVALID_PARAMETER;
    *supported = FALSE;
    return ERROR_SUCCESS;
}

/* Remaining WFD internal/OOB/service/WiFiDisplay exports */
#define WFD_STUB_1(name) \
DWORD WINAPI name(void *a1) { FIXME("(%p) stub\n", a1); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_2(name) \
DWORD WINAPI name(void *a1, void *a2) { FIXME("(%p, %p) stub\n", a1, a2); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_3(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3) { FIXME("(%p, %p, %p) stub\n", a1, a2, a3); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_4(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4) { FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_5(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5) { FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_6(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6) { FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_7(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7) { FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_8(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8) { FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7, a8); return ERROR_NOT_SUPPORTED; }
#define WFD_STUB_11(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11) \
{ FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }

WFD_STUB_1(WFDAbortSessionInt)
WFD_STUB_6(WFDAcceptConnectRequestAndOpenSessionInt)
WFD_STUB_11(WFDAcceptGroupRequestAndOpenSessionInt)
WFD_STUB_1(WFDCancelConnectorPairWithOOB)
WFD_STUB_1(WFDCancelListenerPairWithOOB)
WFD_STUB_1(WFDCancelOpenSessionInt)
WFD_STUB_3(WFDCloseLegacySessionInt)
WFD_STUB_1(WFDCloseOOBPairingSession)
WFD_STUB_1(WFDCloseSessionInt)
WFD_STUB_2(WFDConfigureFirewallForSessionInt)
WFD_STUB_4(WFDCreateDHPrivatePublicKeyPairInt)
WFD_STUB_2(WFDDeclineConnectRequestInt)
WFD_STUB_2(WFDDeclineGroupRequestInt)
WFD_STUB_6(WFDDiscoverDeviceServiceInformationInt)
WFD_STUB_4(WFDDiscoverDevicesExInt)
WFD_STUB_3(WFDDiscoverDevicesInt)
WFD_STUB_1(WFDFlushVisibleDeviceListInt)
WFD_STUB_2(WFDForceDisconnectInt)
WFD_STUB_3(WFDForceDisconnectLegacyPeerInt)
WFD_STUB_2(WFDGetDefaultGroupProfileInt)
WFD_STUB_4(WFDGetDeviceDescriptorForPendingRequestInt)
WFD_STUB_6(WFDGetNFCCarrierConfigBlobInt)
WFD_STUB_6(WFDGetOOBBlob)
WFD_STUB_2(WFDGetPrimaryAdapterStateInt)
WFD_STUB_5(WFDGetProfileKeyInfoInt)
WFD_STUB_3(WFDGetSessionEndpointPairsInt)
WFD_STUB_3(WFDGetVisibleDevicesExInt)
WFD_STUB_2(WFDGetVisibleDevicesInt)
WFD_STUB_1(WFDLowPrivCancelOpenSessionInt)
WFD_STUB_3(WFDLowPrivCloseLegacySessionInt)
WFD_STUB_1(WFDLowPrivCloseSessionInt)
WFD_STUB_2(WFDLowPrivConfigureFirewallForSessionInt)
WFD_STUB_2(WFDLowPrivDeclineDeviceApiConnectionRequestInt)
WFD_STUB_3(WFDLowPrivGetPendingGroupRequestDetailsInt)
WFD_STUB_3(WFDLowPrivGetSessionEndpointPairsInt)
WFD_STUB_3(WFDLowPrivOpenLegacySessionInt)
WFD_STUB_11(WFDLowPrivOpenSessionByDafObjectIdInt)
WFD_STUB_4(WFDLowPrivQueryPropertyInt)
WFD_STUB_6(WFDLowPrivRegisterNotificationInt)
WFD_STUB_3(WFDLowPrivRegisterVMgrCallerInt)
WFD_STUB_4(WFDLowPrivSetPropertyInt)
WFD_STUB_1(WFDLowPrivStartDeviceApiConnectionRequestListenerInt)
WFD_STUB_4(WFDLowPrivStartUsingGroupInt)
WFD_STUB_1(WFDLowPrivStopDeviceApiConnectionRequestListenerInt)
WFD_STUB_2(WFDLowPrivStopUsingGroupInt)
WFD_STUB_1(WFDLowPrivUnregisterVMgrCallerInt)
WFD_STUB_3(WFDOpenLegacySessionInt)
WFD_STUB_2(WFDPairCancelByDeviceAddressInt)
WFD_STUB_1(WFDPairCancelInt)
WFD_STUB_3(WFDPairContinuePairWithDeviceInt)
WFD_STUB_7(WFDPairEnumerateCeremoniesInt)
WFD_STUB_3(WFDPairSelectCeremonyInt)
WFD_STUB_8(WFDPairWithDeviceAndOpenSessionExInt)
WFD_STUB_7(WFDPairWithDeviceAndOpenSessionInt)
WFD_STUB_3(WFDParseOOBBlob)
WFD_STUB_5(WFDParseOOBBlobTypeAndGetPayloadInt)
WFD_STUB_3(WFDParseProfileXmlInt)
WFD_STUB_3(WFDParseWfaNfcCarrierConfigBlobInt)
WFD_STUB_4(WFDQueryPropertyInt)
WFD_STUB_6(WFDRegisterNotificationInt)
WFD_STUB_3(WFDRegisterVMgrCallerInt)
WFD_STUB_1(WFDResetSelectedWfdMgrInt)
WFD_STUB_2(WFDSetAdditionalIEsInt)
WFD_STUB_4(WFDSetPropertyInt)
WFD_STUB_2(WFDSetSecondaryDeviceTypeListInt)
WFD_STUB_2(WFDSetSelectedWfdMgrInt)
WFD_STUB_2(WFDStartBackgroundDiscoveryInt)
WFD_STUB_5(WFDStartConnectorPairWithOOB)
WFD_STUB_7(WFDStartListenerPairWithOOB)
WFD_STUB_2(WFDStartOffloadedDiscoveryInt)
WFD_STUB_7(WFDStartOpenSessionInt)
WFD_STUB_4(WFDStartUsingGroupExInt)
WFD_STUB_3(WFDStartUsingGroupInt)
WFD_STUB_1(WFDStopBackgroundDiscoveryInt)
WFD_STUB_2(WFDStopDiscoverDevicesExInt)
WFD_STUB_1(WFDStopDiscoverDevicesInt)
WFD_STUB_1(WFDStopOffloadedDiscoveryInt)
WFD_STUB_2(WFDStopUsingGroupInt)
WFD_STUB_3(WFDSvcLowPrivAcceptSessionInt)
WFD_STUB_1(WFDSvcLowPrivCancelSessionInt)
WFD_STUB_1(WFDSvcLowPrivCloseSessionInt)
WFD_STUB_4(WFDSvcLowPrivConfigureSessionInt)
WFD_STUB_3(WFDSvcLowPrivConnectSessionInt)
WFD_STUB_8(WFDSvcLowPrivGetProvisioningInfoInt)
WFD_STUB_3(WFDSvcLowPrivGetSessionEndpointPairsInt)
WFD_STUB_5(WFDSvcLowPrivOpenAdvertiserSessionInt)
WFD_STUB_7(WFDSvcLowPrivOpenSeekerSessionInt)
WFD_STUB_5(WFDSvcLowPrivPublishServiceInt)
WFD_STUB_2(WFDSvcLowPrivUnpublishServiceInt)
WFD_STUB_1(WFDUnregisterVMgrCallerInt)
WFD_STUB_1(WiFiDisplayResetSinkStateInt)
WFD_STUB_1(WiFiDisplaySetSinkClientHandleInt)
WFD_STUB_1(WiFiDisplaySetSinkStateInt)
