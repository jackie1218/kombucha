/*
 * Internal, DDM, Phonebook, Script, AutoTrigger, and Legacy RAS APIs for rasapi32.dll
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
#include "ras.h"
#include "raserror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ras);

/* cdecl export */
BOOL __cdecl RasParserSetThreadHandle(HANDLE thread_handle)
{
    TRACE("(%p)\n", thread_handle);
    return TRUE;
}

/* Selected clean-room utilities */
BOOL WINAPI ValidateEntryName(LPCWSTR name)
{
    if (!name || !name[0] || name[0] == '.')
        return FALSE;
    return wcslen(name) <= RAS_MaxEntryName;
}

BOOL WINAPI IsCredentialIsolationEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsPublicPhonebook(LPCWSTR path)
{
    TRACE("(%s)\n", debugstr_w(path));
    return FALSE;
}

BOOL WINAPI IsRouterPhonebook(LPCWSTR path)
{
    TRACE("(%s)\n", debugstr_w(path));
    return FALSE;
}

BOOL WINAPI RasIsPublicPhonebook(LPCWSTR path)
{
    return IsPublicPhonebook(path);
}

DWORD WINAPI RasIsSharedConnection(void *conn, BOOL *shared)
{
    if (shared) *shared = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasQuerySharedConnection(void *conn)
{
    if (!conn) return ERROR_INVALID_PARAMETER;
    return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
}

void WINAPI DwRasUninitialize(void)
{
    TRACE("()\n");
}

void WINAPI UnInitializeRAS(void)
{
    TRACE("()\n");
}

void WINAPI RasCompleteDialMachineCleanup(void)
{
    TRACE("()\n");
}

void WINAPI RasFreeEntryAdvancedProperties(void *props)
{
    if (props)
        HeapFree(GetProcessHeap(), 0, props);
}

void WINAPI DDMFreeDialingParam(void *param)
{
    if (param)
        HeapFree(GetProcessHeap(), 0, param);
}

void WINAPI DDMFreePhonebookContext(void *ctx)
{
    if (ctx)
        HeapFree(GetProcessHeap(), 0, ctx);
}

void WINAPI DDMFreeRemoteEndpoint(void *ep, DWORD count)
{
    if (ep)
        HeapFree(GetProcessHeap(), 0, ep);
}

void WINAPI DestroyEntryNode(void *node) { if (node) HeapFree(GetProcessHeap(), 0, node); }
void WINAPI DestroyLinkNode(void *node) { if (node) HeapFree(GetProcessHeap(), 0, node); }
void WINAPI DestroyPhoneNode(void *node) { if (node) HeapFree(GetProcessHeap(), 0, node); }
void WINAPI DestroyPortNode(void *node) { if (node) HeapFree(GetProcessHeap(), 0, node); }

/* Remaining Win64 RAS internal / DDM / Pbk / Script / Trigger exports */
#define RAS_STUB_0(name) \
DWORD WINAPI name(void) { FIXME("() stub\n"); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_1(name) \
DWORD WINAPI name(void *a1) { FIXME("(%p) stub\n", a1); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_2(name) \
DWORD WINAPI name(void *a1, void *a2) { FIXME("(%p, %p) stub\n", a1, a2); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_3(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3) { FIXME("(%p, %p, %p) stub\n", a1, a2, a3); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_4(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4) { FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_5(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5) { FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_6(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6) { FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_7(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7) { FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_8(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define RAS_STUB_10(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }

DWORD WINAPI DDMGetPhonebookInfo(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7,
                                 void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14,
                                 void *a15, void *a16, void *a17, void *a18, void *a19, void *a20, void *a21)
{
    FIXME("(%p, %p, ...) stub\n", a1, a2);
    return ERROR_NOT_SUPPORTED;
}

RAS_STUB_2(ChangeEntryType)
RAS_STUB_1(ClosePhonebookFile)
RAS_STUB_2(ComputeHashFromEntryName)
RAS_STUB_2(CopyToPbport)
RAS_STUB_1(CreateEntryNode)
RAS_STUB_0(CreateLinkNode)
RAS_STUB_0(CreatePhoneNode)
RAS_STUB_0(CreatePortNode)
RAS_STUB_1(DDMComputeLuid)
RAS_STUB_4(DDMGetAddressesFromPhonebook)
RAS_STUB_5(DDMGetEapInfo)
RAS_STUB_5(DDMGetEapUserIdentityW)
RAS_STUB_3(DDMGetPhoneBookContext)
RAS_STUB_8(DDMGetProtocolStartParams)
RAS_STUB_1(DDMGetRasDialParams)
RAS_STUB_10(DDMGetRasDialingParams)
RAS_STUB_4(DDMGetTunnelEndpoints)
RAS_STUB_1(DDMRasPbkEntryCleanup)
RAS_STUB_3(DDMUpdateProtocolConfigInfoFromEntry)
RAS_STUB_2(DoesProtocolListInfoContain)
RAS_STUB_1(DuplicateEntryNode)
RAS_STUB_1(DuplicatePhoneNode)
RAS_STUB_3(DwCloneEntry)
RAS_STUB_4(DwEnumEntryDetails)
RAS_STUB_5(DwEnumEntryDetailsEx)
RAS_STUB_3(DwGetCustomAuthData)
RAS_STUB_7(DwGetCustomDllEntryPoint)
RAS_STUB_4(DwGetEntryMode)
RAS_STUB_3(DwSetCustomAuthData)
RAS_STUB_3(EnableOrDisableNetComponent)
RAS_STUB_2(EntryNodeFromName)
RAS_STUB_4(FIsNetComponentListed)
RAS_STUB_6(GetAutoTriggerProfileInfo)
RAS_STUB_1(GetCountryCodeAndID)
RAS_STUB_1(GetFirstPhoneNode)
RAS_STUB_3(GetOverridableParam)
RAS_STUB_5(GetPbkAndEntryName)
RAS_STUB_3(GetPersonalPhonebookPath)
RAS_STUB_3(GetPhonebookDirectory)
RAS_STUB_3(GetPreferredDestinationForEntry)
RAS_STUB_2(GetPublicPhonebookPath)
RAS_STUB_4(IsActiveAutoTriggerConnection)
RAS_STUB_5(IsActiveAutoTriggerConnectionEx)
RAS_STUB_2(IsProtocolListInfoEmpty)
RAS_STUB_1(IsProtocolListInfoValid)
RAS_STUB_2(IsValidPbportForVPNStrategy)
RAS_STUB_3(LoadPortsList2)
RAS_STUB_1(PbdevicetypeFromPszType)
RAS_STUB_0(RasAutoDialSharedConnection)
RAS_STUB_3(RasAutodialAddressToNetwork)
RAS_STUB_3(RasAutodialEntryToNetwork)
RAS_STUB_2(RasConfigUserProxySettingsW)
RAS_STUB_2(RasGetAutoTriggerConnectStatus)
RAS_STUB_4(RasGetEntryAdvancedProperties)
RAS_STUB_2(RasGetNapStatus)
RAS_STUB_1(RasGetPCscf)
RAS_STUB_4(RasGetPbkPath)
RAS_STUB_3(RasHandleTriggerConnDisconnect)
RAS_STUB_4(RasInvokeEapUI)
RAS_STUB_0(RasMobileCore)
RAS_STUB_0(RasNQMStateEnteredNotification)
RAS_STUB_3(RasQueryRedialOnLinkFailure)
RAS_STUB_6(RasRegisterEntryChangeNotification)
RAS_STUB_1(RasRemoveToastNotification)
RAS_STUB_1(RasRestoreDefaultLegacyProxySettings)
RAS_STUB_5(RasScriptExecute)
RAS_STUB_2(RasScriptGetIpAddress)
RAS_STUB_7(RasScriptInit)
RAS_STUB_3(RasScriptReceive)
RAS_STUB_3(RasScriptSend)
RAS_STUB_1(RasScriptTerm)
RAS_STUB_6(RasSetAutoTriggerProfile)
RAS_STUB_7(RasSetAutoTriggerProfileEx)
RAS_STUB_4(RasSetEntryAdvancedProperties)
RAS_STUB_2(RasSetOldPassword)
RAS_STUB_7(RasSetPerConnectionProxy)
RAS_STUB_5(RasShowToastNotificationEx)
RAS_STUB_8(RasTriggerConnectionWithDetails)
RAS_STUB_10(RasTriggerConnectionWithDetailsEx)
RAS_STUB_2(RasTriggerDisconnection)
RAS_STUB_2(RasTriggerDisconnectionEx)
RAS_STUB_1(RasUnregisterEntryChangeNotification)
RAS_STUB_4(RasWriteSharedPbkOptions)
RAS_STUB_2(RdtFromPbdt)
RAS_STUB_5(ReadPhonebookFile)
RAS_STUB_1(SetDefaultModemSettings)
RAS_STUB_3(UpdatePreferredVPNDestinationInRegistry)
RAS_STUB_2(WritePhonebookFile)

/* Legacy Win9x / WOW exports preserved from rasapi32.spec */
RAS_STUB_5(RasDialWow)
RAS_STUB_3(RasEnumConnectionsWow)
RAS_STUB_4(RasEnumEntriesWow)
RAS_STUB_2(RasGetConnectResponse)
RAS_STUB_2(RasGetConnectStatusWow)
RAS_STUB_3(RasGetErrorStringWow)
RAS_STUB_1(RasHangUpWow)

RAS_STUB_2(RnaEngineRequest)
RAS_STUB_2(DialEngineRequest)
RAS_STUB_2(SuprvRequest)
RAS_STUB_2(DialInMessage)
RAS_STUB_3(RnaEnumConnEntries)
RAS_STUB_3(RnaGetConnEntry)
RAS_STUB_1(RnaFreeConnEntry)
RAS_STUB_2(RnaSaveConnEntry)
RAS_STUB_1(RnaDeleteConnEntry)
RAS_STUB_2(RnaRenameConnEntry)
RAS_STUB_1(RnaValidateEntryName)
RAS_STUB_3(RnaEnumDevices)
RAS_STUB_2(RnaGetDeviceInfo)
RAS_STUB_3(RnaGetDefaultDevConfig)
RAS_STUB_3(RnaBuildDevConfig)
RAS_STUB_2(RnaDevConfigDlg)
RAS_STUB_1(RnaFreeDevConfig)
RAS_STUB_1(RnaActivateEngine)
RAS_STUB_1(RnaDeactivateEngine)
RAS_STUB_2(SuprvEnumAccessInfo)
RAS_STUB_2(SuprvGetAccessInfo)
RAS_STUB_2(SuprvSetAccessInfo)
RAS_STUB_1(SuprvGetAdminConfig)
RAS_STUB_1(SuprvInitialize)
RAS_STUB_0(SuprvDeInitialize)
RAS_STUB_2(RnaUIDial)
RAS_STUB_2(RnaImplicitDial)
RAS_STUB_4(RasDial16)
RAS_STUB_2(RnaSMMInfoDialog)
RAS_STUB_2(RnaEnumerateMacNames)
RAS_STUB_2(RnaEnumCountryInfo)
RAS_STUB_2(RnaGetAreaCodeList)
RAS_STUB_2(RnaFindDriver)
RAS_STUB_2(RnaInstallDriver)
RAS_STUB_2(RnaGetDialSettings)
RAS_STUB_2(RnaSetDialSettings)
RAS_STUB_2(RnaGetIPInfo)
RAS_STUB_2(RnaSetIPInfo)
RAS_STUB_1(RnaCloseMac)
RAS_STUB_2(RnaComplete)
RAS_STUB_2(RnaGetDevicePort)
RAS_STUB_2(RnaGetUserProfile)
RAS_STUB_2(RnaOpenMac)
RAS_STUB_1(RnaSessInitialize)
RAS_STUB_2(RnaStartCallback)
RAS_STUB_1(RnaTerminate)
RAS_STUB_2(RnaUICallbackDialog)
RAS_STUB_2(RnaUIUsernamePassword)
