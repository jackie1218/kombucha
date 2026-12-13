/*
 * Utility, LowPriv, WCM, PLAP, MSMSec, Wp, and internal clean-room APIs for wlanapi.dll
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
#include "winnls.h"
#include "wine/debug.h"

#include "wlanapi_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wlanapi);

/* Signal quality / frequency / SSID utility functions */

DWORD WINAPI WlanSignalValueToBar(DWORD signal_quality)
{
    TRACE("(%lu)\n", signal_quality);

    if (signal_quality == 0)
        return 0;
    if (signal_quality <= 20)
        return 1;
    if (signal_quality <= 40)
        return 2;
    if (signal_quality <= 60)
        return 3;
    if (signal_quality <= 80)
        return 4;
    return 5;
}

DWORD WINAPI WlanSignalValueToBarEx(DWORD signal_quality, DWORD max_bars)
{
    DWORD bars;

    TRACE("(%lu, %lu)\n", signal_quality, max_bars);

    if (!max_bars || !signal_quality)
        return 0;
    if (signal_quality >= 100)
        return max_bars;

    bars = ((signal_quality * max_bars) + 99) / 100;
    return bars > max_bars ? max_bars : bars;
}

DWORD WINAPI ConvertFrequencyToBandChannel(DWORD freq_khz, DWORD *band, DWORD *channel)
{
    DWORD mhz;

    TRACE("(%lu, %p, %p)\n", freq_khz, band, channel);

    if (!band || !channel)
        return ERROR_INVALID_PARAMETER;

    mhz = freq_khz >= 100000 ? (freq_khz / 1000) : freq_khz;

    if (mhz == 2484)
    {
        *band = 1; /* 2.4 GHz */
        *channel = 14;
        return ERROR_SUCCESS;
    }
    if (mhz >= 2412 && mhz <= 2472 && ((mhz - 2412) % 5) == 0)
    {
        *band = 1; /* 2.4 GHz */
        *channel = 1 + (mhz - 2412) / 5;
        return ERROR_SUCCESS;
    }
    if (mhz >= 5000 && mhz <= 5900 && ((mhz - 5000) % 5) == 0)
    {
        *band = 2; /* 5 GHz */
        *channel = (mhz - 5000) / 5;
        return ERROR_SUCCESS;
    }
    if (mhz >= 5955 && mhz <= 7115 && ((mhz - 5950) % 5) == 0)
    {
        *band = 3; /* 6 GHz */
        *channel = (mhz - 5950) / 5;
        return ERROR_SUCCESS;
    }

    return ERROR_INVALID_PARAMETER;
}

DWORD WINAPI SsidToStringW(const DOT11_SSID *ssid, WCHAR *buf, DWORD buf_chars)
{
    DWORD i, len;

    TRACE("(%p, %p, %lu)\n", ssid, buf, buf_chars);

    if (!ssid || !buf || !buf_chars || ssid->uSSIDLength > DOT11_SSID_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;

    len = ssid->uSSIDLength;
    if (len + 1 > buf_chars)
        return ERROR_INSUFFICIENT_BUFFER;

    for (i = 0; i < len; i++)
        buf[i] = (WCHAR)ssid->ucSSID[i];
    buf[len] = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanSsidToDisplayName(const DOT11_SSID *ssid, BOOL utf8, WCHAR *buf, DWORD *buf_chars)
{
    int len;

    TRACE("(%p, %d, %p, %p)\n", ssid, utf8, buf, buf_chars);

    if (!ssid || !buf_chars || ssid->uSSIDLength > DOT11_SSID_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;

    if (ssid->uSSIDLength == 0)
    {
        if (buf && *buf_chars > 0)
            buf[0] = 0;
        *buf_chars = 1;
        return ERROR_SUCCESS;
    }

    len = MultiByteToWideChar(utf8 ? CP_UTF8 : CP_ACP, 0,
                              (const char *)ssid->ucSSID, (int)ssid->uSSIDLength,
                              NULL, 0);
    if (len <= 0)
        return ERROR_INVALID_PARAMETER;

    if (!buf || *buf_chars < (DWORD)(len + 1))
    {
        *buf_chars = (DWORD)(len + 1);
        return ERROR_INSUFFICIENT_BUFFER;
    }

    MultiByteToWideChar(utf8 ? CP_UTF8 : CP_ACP, 0,
                        (const char *)ssid->ucSSID, (int)ssid->uSSIDLength,
                        buf, len);
    buf[len] = 0;
    *buf_chars = (DWORD)(len + 1);
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanUtf8SsidToDisplayName(const DOT11_SSID *ssid, BOOL a2, WCHAR *buf, DWORD *buf_chars)
{
    TRACE("(%p, %d, %p, %p)\n", ssid, a2, buf, buf_chars);
    return WlanSsidToDisplayName(ssid, TRUE, buf, buf_chars);
}

DWORD WINAPI WlanStringToSsid(LPCWSTR str, DOT11_SSID *ssid)
{
    int len;

    TRACE("(%s, %p)\n", debugstr_w(str), ssid);

    if (!str || !ssid)
        return ERROR_INVALID_PARAMETER;

    len = WideCharToMultiByte(CP_ACP, 0, str, -1, NULL, 0, NULL, NULL);
    if (len <= 0 || len - 1 > DOT11_SSID_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;

    memset(ssid, 0, sizeof(*ssid));
    if (len > 1)
        WideCharToMultiByte(CP_ACP, 0, str, -1, (char *)ssid->ucSSID, len, NULL, NULL);
    ssid->uSSIDLength = (DWORD)(len - 1);
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanStringToUtf8Ssid(LPCWSTR str, DOT11_SSID *ssid)
{
    int len;

    TRACE("(%s, %p)\n", debugstr_w(str), ssid);

    if (!str || !ssid)
        return ERROR_INVALID_PARAMETER;

    len = WideCharToMultiByte(CP_UTF8, 0, str, -1, NULL, 0, NULL, NULL);
    if (len <= 0 || len - 1 > DOT11_SSID_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;

    memset(ssid, 0, sizeof(*ssid));
    if (len > 1)
        WideCharToMultiByte(CP_UTF8, 0, str, -1, (char *)ssid->ucSSID, len, NULL, NULL);
    ssid->uSSIDLength = (DWORD)(len - 1);
    return ERROR_SUCCESS;
}

BOOL WINAPI ShouldUseWlanString(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI WlanIsActiveConsoleUser(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI WlanHostedNetworkHlpQueryEverUsed(void)
{
    TRACE("()\n");
    return FALSE;
}

/* LowPriv wrappers */

DWORD WINAPI WlanLowPrivOpenHandle(DWORD client_version, DWORD *negotiated_version, HANDLE *handle)
{
    return WlanOpenHandle(client_version, NULL, negotiated_version, handle);
}

DWORD WINAPI WlanLowPrivCloseHandle(HANDLE handle)
{
    return WlanCloseHandle(handle, NULL);
}

void WINAPI WlanLowPrivFreeMemory(void *ptr)
{
    WlanFreeMemory(ptr);
}

DWORD WINAPI WlanLowPrivEnumInterfaces(HANDLE handle, WLAN_INTERFACE_INFO_LIST **interface_list)
{
    return WlanEnumInterfaces(handle, NULL, interface_list);
}

DWORD WINAPI WlanEnumAllInterfaces(HANDLE handle, WLAN_INTERFACE_INFO_LIST **interface_list)
{
    return WlanEnumInterfaces(handle, NULL, interface_list);
}

DWORD WINAPI WlanLowPrivQueryInterface(HANDLE handle, const GUID *guid, WLAN_INTF_OPCODE opcode,
                                       DWORD *data_size, void **data, WLAN_OPCODE_VALUE_TYPE *opcode_type)
{
    return WlanQueryInterface(handle, guid, opcode, NULL, data_size, data, opcode_type);
}

DWORD WINAPI WlanLowPrivSetInterface(HANDLE handle, const GUID *guid, WLAN_INTF_OPCODE opcode,
                                     DWORD data_size, const void *data)
{
    return WlanSetInterface(handle, guid, opcode, data_size, data, NULL);
}

/* Wp memory helpers */

void *WINAPI WpAllocMemory(DWORD size)
{
    TRACE("(%lu)\n", size);
    return WlanAllocateMemory(size);
}

void WINAPI WpFreeMemory(void *ptr)
{
    TRACE("(%p)\n", ptr);
    WlanFreeMemory(ptr);
}

void WINAPI WpFreeProfile(void *profile)
{
    TRACE("(%p)\n", profile);
    WlanFreeMemory(profile);
}

void WINAPI FreeMSMSecConfig(void *config)
{
    TRACE("(%p)\n", config);
    WlanFreeMemory(config);
}

void WINAPI WlanHostedNetworkFreeWCNSettings(void *settings)
{
    TRACE("(%p)\n", settings);
    WlanFreeMemory(settings);
}

/* Remaining internal/private/WCM/PLAP/MSMSec/Wp exports */

#define WLAN_INT_STUB_0(name) \
DWORD WINAPI name(void) { FIXME("() stub\n"); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_1(name) \
DWORD WINAPI name(void *a1) { FIXME("(%p) stub\n", a1); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_2(name) \
DWORD WINAPI name(void *a1, void *a2) { FIXME("(%p, %p) stub\n", a1, a2); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_3(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3) { FIXME("(%p, %p, %p) stub\n", a1, a2, a3); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_4(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4) { FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_5(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5) { FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_6(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6) { FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_7(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7) { FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_8(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8) { FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7, a8); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_9(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_10(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define WLAN_INT_STUB_11(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }

WLAN_INT_STUB_3(AcmGenerateConnectionId)
WLAN_INT_STUB_3(AcmGenerateConnectionIdForNotification)
WLAN_INT_STUB_3(AcmGenerateNetworkId)
WLAN_INT_STUB_8(ConvertPassPhraseKeyStringToBuffer)
WLAN_INT_STUB_2(MSMSecAuthCipherValidForSafeMode)
WLAN_INT_STUB_3(MSMSecCreateDefaultProfileStatic)
WLAN_INT_STUB_1(MSMSecGetCopyOfSupportedAuthCiphers)
WLAN_INT_STUB_7(MSMSecGetNetworkCapabilitiesFromBSSDescriptionList)
WLAN_INT_STUB_2(MSMSecProfileValidForSafeMode)
WLAN_INT_STUB_1(MSMSecSanitizeAuthCipherList)
WLAN_INT_STUB_2(MSMSecValidateL2UIRequest)
WLAN_INT_STUB_2(QueryNetconStatus)
WLAN_INT_STUB_2(QueryNetconVirtualCharacteristic)

WLAN_INT_STUB_5(WlanAllocateProfileIpConfiguration)
WLAN_INT_STUB_1(WlanCancelPlap)
WLAN_INT_STUB_4(WlanConnectEx)
WLAN_INT_STUB_3(WlanConnectWithInput)
WLAN_INT_STUB_0(WlanDeinitPlapParams)
WLAN_INT_STUB_9(WlanDeviceServiceCommand)
WLAN_INT_STUB_11(WlanDoPlap)
WLAN_INT_STUB_4(WlanDoesBssMatchSecurity)
WLAN_INT_STUB_10(WlanGenerateProfileXmlBasicSettings)
WLAN_INT_STUB_11(WlanGenerateProfileXmlBasicSettingsWithTransitionMode)
WLAN_INT_STUB_2(WlanGetExtensibilityInfo)
WLAN_INT_STUB_2(WlanGetMFPNegotiated)
WLAN_INT_STUB_4(WlanGetProfileEapUserDataInfo)
WLAN_INT_STUB_3(WlanGetProfileIndex)
WLAN_INT_STUB_6(WlanGetProfileKeyInfo)
WLAN_INT_STUB_6(WlanGetProfileMetadata)
WLAN_INT_STUB_6(WlanGetProfileMetadataWithProfileGuid)
WLAN_INT_STUB_2(WlanGetProfileSsidList)
WLAN_INT_STUB_3(WlanGetRadioInformation)
WLAN_INT_STUB_3(WlanGetStoredRadioState)
WLAN_INT_STUB_3(WlanGetSupportedDeviceServices)
WLAN_INT_STUB_1(WlanHostedNetworkQueryWCNSettings)
WLAN_INT_STUB_1(WlanHostedNetworkSetWCNSettings)
WLAN_INT_STUB_1(WlanInitPlapParams)
WLAN_INT_STUB_1(WlanInternalCancelFTMRequest)
WLAN_INT_STUB_3(WlanInternalGetNetworkBssListWithFTMData)
WLAN_INT_STUB_2(WlanInternalNonDisruptiveScan)
WLAN_INT_STUB_3(WlanInternalNonDisruptiveScanEx)
WLAN_INT_STUB_7(WlanInternalRequestFTM)
WLAN_INT_STUB_2(WlanInternalScan)
WLAN_INT_STUB_2(WlanIsNetworkSuppressed)
WLAN_INT_STUB_3(WlanIsUIRequestPending)
WLAN_INT_STUB_7(WlanLowPrivNotifyVsIeProviderInt)
WLAN_INT_STUB_7(WlanNotifyVsIeProviderExInt)
WLAN_INT_STUB_6(WlanNotifyVsIeProviderInt)
WLAN_INT_STUB_10(WlanParseProfileXmlBasicSettings)
WLAN_INT_STUB_4(WlanPrivateCanDeleteProfile)
WLAN_INT_STUB_0(WlanPrivateClearAnqpCache)
WLAN_INT_STUB_5(WlanPrivateDeleteProfile)
WLAN_INT_STUB_4(WlanPrivateGetAnqpCacheResponse)
WLAN_INT_STUB_4(WlanPrivateGetAnqpVenueUrl)
WLAN_INT_STUB_4(WlanPrivateGetAvailableNetworkList)
WLAN_INT_STUB_5(WlanPrivateGetBssInfo)
WLAN_INT_STUB_4(WlanPrivateParseAnqpRawData)
WLAN_INT_STUB_3(WlanPrivateQuery11adPairedConfig)
WLAN_INT_STUB_5(WlanPrivateQueryInterface)
WLAN_INT_STUB_4(WlanPrivateQuerySignalStrength)
WLAN_INT_STUB_3(WlanPrivateRefreshAnqpCache)
WLAN_INT_STUB_5(WlanPrivateSetInterface)
WLAN_INT_STUB_2(WlanPrivateSetLocationPrivacyFlags)
WLAN_INT_STUB_9(WlanPrivateSetProfile)
WLAN_INT_STUB_2(WlanProfileIpConfigurationGetAddressList)
WLAN_INT_STUB_2(WlanProfileIpConfigurationGetDnsServerConfigurationList)
WLAN_INT_STUB_2(WlanProfileIpConfigurationGetDnsServerList)
WLAN_INT_STUB_2(WlanProfileIpConfigurationGetGatewayList)
WLAN_INT_STUB_2(WlanQueryCreateAllUserProfileRestricted)
WLAN_INT_STUB_8(WlanQueryPlapCredentials)
WLAN_INT_STUB_3(WlanQueryPreConnectInput)
WLAN_INT_STUB_2(WlanQueryVirtualInterfaceType)
WLAN_INT_STUB_1(WlanRefreshConnections)
WLAN_INT_STUB_2(WlanRegisterDeviceServiceNotification)
WLAN_INT_STUB_3(WlanRegisterVirtualStationNotification)
WLAN_INT_STUB_1(WlanRemoveUIForwardingNetworkList)
WLAN_INT_STUB_2(WlanSendUIResponse)
WLAN_INT_STUB_1(WlanSetAllUserProfileRestricted)
WLAN_INT_STUB_2(WlanSetExtensibilityInfo)
WLAN_INT_STUB_4(WlanSetProfileListForOffload)
WLAN_INT_STUB_6(WlanSetProfileMetadata)
WLAN_INT_STUB_4(WlanSetProtectedScenario)
WLAN_INT_STUB_3(WlanSetUIForwardingNetworkList)
WLAN_INT_STUB_6(WlanStartAP)
WLAN_INT_STUB_2(WlanStartMovementDetector)
WLAN_INT_STUB_3(WlanStopAP)
WLAN_INT_STUB_1(WlanStopMovementDetector)
WLAN_INT_STUB_3(WlanStoreRadioStateOnEnteringAirPlaneMode)
WLAN_INT_STUB_2(WlanTryUpgradeCurrentConnectionAuthCipher)
WLAN_INT_STUB_6(WlanUpdateBasicProfileSecurity)
WLAN_INT_STUB_7(WlanUpdateProfileWithAuthCipher)
WLAN_INT_STUB_2(WlanVMgrQueryCurrentScenariosInt)
WLAN_INT_STUB_2(WlanVerifyProfileIpConfiguration)
WLAN_INT_STUB_1(WlanWcmDisconnect)
WLAN_INT_STUB_4(WlanWcmGetInterface)
WLAN_INT_STUB_3(WlanWcmGetProfileList)
WLAN_INT_STUB_4(WlanWcmSetInterface)
WLAN_INT_STUB_7(WlanWcmSetProfile)
WLAN_INT_STUB_2(WlanWfdGOSetWCNSettings)
WLAN_INT_STUB_5(WlanWfdGetPeerInfo)
WLAN_INT_STUB_1(WlanWfdStartGO)
WLAN_INT_STUB_1(WlanWfdStopGO)
WLAN_INT_STUB_2(WpDuplicateProfile)
WLAN_INT_STUB_2(WpGenerateProfileXml)
WLAN_INT_STUB_5(WpLoadProfile)
WLAN_INT_STUB_4(WpParseProfileXml)
WLAN_INT_STUB_2(WpSaveProfile)
WLAN_INT_STUB_2(WpValidateProfile)
