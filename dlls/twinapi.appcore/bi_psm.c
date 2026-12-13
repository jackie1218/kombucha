/*
 * Background Infrastructure (Bi*) and Process State Manager (Psm*) APIs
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
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(twinapi);

HRESULT WINAPI BiActivateWorkItemForUser(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiChangeApplicationStateForPackageName(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiChangeApplicationStateForPackageNameForUser(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiChangeApplicationStateForPsmKey(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiChangeApplicationStateForPsmKeyForUser(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiChangeSessionState(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiChangeUserState(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiEnumerateWorkItemsForPackageNameAndUser(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiGetActiveBackgroundTasksEvent(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiGetActiveBackgroundTasksEventForUser(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiGetCancellationTimeoutInMs(DWORD *timeout_ms)
{
    TRACE("(%p)\n", timeout_ms);
    if (!timeout_ms) return E_INVALIDARG;
    *timeout_ms = 5000;
    return S_OK;
}

HRESULT WINAPI BiIsApplicationTerminateSensitive(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiIsApplicationTerminateSensitiveForUser(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiNotifyNewSession(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI BiNotifyNewSessionComplete(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI BiNotifyNewUser(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI BiPlmFreeMemory(void *ptr)
{
    TRACE("(%p)\n", ptr);
    if (ptr) HeapFree(GetProcessHeap(), 0, ptr);
}

HRESULT WINAPI BiPtActivateDeferredWorkItem(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtActivateInBackground(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtActivateInBackgroundEx(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtActivateWorkItem(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtAssociateActivationProxy(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtAssociateApplicationEntryPoint(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtAssociateApplicationExtensionClass(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtCancelWorkItem(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtCancelWorkItemEx(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtCreateEvent(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtCreateEventForApp(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtCreateEventForPackageName(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtDeleteEvent(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtDisableWorkItem(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtDisassociateWorkItem(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtDisassociateWorkItemEx(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtEnableWorkItem(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtEnumerateBrokeredEvents(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtEnumerateBrokeredEventsEx(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtEnumerateWorkItemsForPackageName(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtEnumerateWorkItemsForPackageNameEx(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI BiPtFreeMemory(void *ptr)
{
    TRACE("(%p)\n", ptr);
    if (ptr) HeapFree(GetProcessHeap(), 0, ptr);
}

HRESULT WINAPI BiPtGetStatusStateNameFromBrokerEventId(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtQueryBrokerEventId(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtQueryBrokeredEvent(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtQuerySystemStateBroadcastChannels(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtQueryWorkItem(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtQueryWorkItemEx(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtQueryWorkItemStatusStateName(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtSignalEvent(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtSignalEventEx(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtSignalMultipleEvents(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtSignalTriggerEvent(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiPtSignalTriggerEventEx(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiQueryWorkItemForUser(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiResetActiveSessionForPackage(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiResetActiveUserForPackage(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiSetActiveSessionForPackage(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiSetActiveUserForPackage(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiTerminateApplicationHost(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiTerminateApplicationHost2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiTerminateApplicationHostForUser(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiUpdateBackgroundAccessApplicationsForUser(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiUpdateLockScreenApplications(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

LONG WINAPI PsmApplyTaskCompletion(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmBlockAppStateChangeCompletion(void *a1)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

void WINAPI PsmDisconnect(void *handle)
{
    TRACE("(%p)\n", handle);
}

LONG WINAPI PsmGetSessionInfo(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmInitializeExtension(void)
{
    TRACE("()\n");
    return STATUS_SUCCESS;
}

LONG WINAPI PsmIsProcessInApplication(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmIsProcessInApplication2(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationInformation(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationInformation2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationInterferenceCount(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationInterferenceCount2(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationList(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationList2(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationProperties(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationProperties2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationProperties3(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationPropertiesByUser(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationResourceUsage(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationResourceUsage2(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryApplicationResourceUsageForTimer(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

DWORD WINAPI PsmQueryCurrentAppState(void)
{
    TRACE("()\n");
    return 0;
}

LONG WINAPI PsmQueryMaxMemoryUsage(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryMaxMemoryUsage2(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryMemoryUsage(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryMemoryUsage2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryMemoryUsageByUser(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryProcessList(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryProcessList2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQuerySharedCommitByUser(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryTaskCompletionInformation(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmQueryTaskCompletionInformation2(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmRegisterAppPriorityNotification(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmRegisterAppStateChangeNotification(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmRegisterApplicationNotification(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmRegisterApplicationNotification2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmRegisterDynamicProcess(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmRegisterKeyNotification(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmRegisterManagerType(void *a1)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmResetMaxMemoryUsage(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmResetMaxMemoryUsage2(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmResetMaxMemoryUsageByUser(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationPriority(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationPriority2(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationProperties(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationProperties2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationProperties3(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationPropertiesByUser(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationState(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmSetApplicationState2(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmShutdownApplication(void)
{
    TRACE("()\n");
    return STATUS_SUCCESS;
}

void WINAPI PsmTimerCleanup(void *timer)
{
    TRACE("(%p)\n", timer);
}

LONG WINAPI PsmTimerElapsedResourceTimeGet(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmTimerInitialize(void *timer)
{
    TRACE("(%p)\n", timer);
    if (!timer) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

LONG WINAPI PsmTimerRemainingResourceTimeGet(void *a1, void *a2)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmTimerStart(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmUnblockAppStateChangeCompletion(void *a1)
{
    TRACE("()\n");
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI PsmUnregisterAppStateChangeNotification(void *reg)
{
    TRACE("(%p)\n", reg);
    return STATUS_SUCCESS;
}

LONG WINAPI PsmWaitForAppResume(void *handle)
{
    TRACE("(%p)\n", handle);
    return STATUS_SUCCESS;
}

HRESULT WINAPI ValidateSystemShutdown(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiSessionSinkCleanup(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BiSessionSinkCreate(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}
