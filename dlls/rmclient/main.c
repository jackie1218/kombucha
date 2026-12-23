/*
 * Resource Manager Client / Host Activity Manager API (rmclient.dll)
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
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "winerror.h"
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rmclient);

#define RM_HANDLE_MAGIC_POLICY   0x4143504Fu /* 'ACPO' */
#define RM_HANDLE_MAGIC_SUB      0x41435342u /* 'ACSB' */
#define RM_HANDLE_MAGIC_HAM_CONN 0x48414D43u /* 'HAMC' */
#define RM_HANDLE_MAGIC_RM_CONN  0x524D434Eu /* 'RMCN' */
#define RM_HANDLE_MAGIC_CRM_REG  0x43524D52u /* 'CRMR' */
#define RM_HANDLE_MAGIC_CRM_ACT  0x43524D41u /* 'CRMA' */

#define ACTIVITY_COORDINATOR_RESOURCE_COUNT 8

struct ac_policy
{
    DWORD magic;
    DWORD template_id;
    DWORD conditions[ACTIVITY_COORDINATOR_RESOURCE_COUNT];
};

struct ac_subscription
{
    DWORD magic;
    struct ac_policy *policy;
    PVOID callback;
    PVOID context;
};

struct rm_generic_handle
{
    DWORD magic;
    DWORD flags;
};

static LONG next_ham_id = 1;

static NTSTATUS alloc_generic_handle(DWORD magic, HANDLE *out_handle)
{
    struct rm_generic_handle *h;

    if (!out_handle)
        return STATUS_INVALID_PARAMETER;

    *out_handle = NULL;
    h = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*h));
    if (!h)
        return STATUS_NO_MEMORY;

    h->magic = magic;
    *out_handle = h;
    return STATUS_SUCCESS;
}

static NTSTATUS free_generic_handle(HANDLE handle, DWORD magic)
{
    struct rm_generic_handle *h = handle;

    if (!h || h->magic != magic)
        return STATUS_INVALID_HANDLE;

    h->magic = 0;
    HeapFree(GetProcessHeap(), 0, h);
    return STATUS_SUCCESS;
}

/* COM / WinRT exports */

extern HRESULT memory_manager_get_activation_factory(PVOID activatable_class_id, void **factory);

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_FALSE;
}

HRESULT WINAPI DllGetActivationFactory(PVOID activatable_class_id, void **factory)
{
    TRACE("(%p, %p)\n", activatable_class_id, factory);
    return memory_manager_get_activation_factory(activatable_class_id, factory);
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* AppModel */

NTSTATUS WINAPI AppModelQueryLifecyclePolicy(PVOID arg1, DWORD *policy)
{
    FIXME("(%p, %p) stub\n", arg1, policy);
    if (!policy)
        return STATUS_INVALID_PARAMETER;
    *policy = 0;
    return STATUS_SUCCESS;
}

/* Activity Coordinator API (Windows 11) */

BOOL WINAPI IsActivityCoordinatorResourceSupported(int resource)
{
    TRACE("(%d)\n", resource);
    return (resource >= 0 && resource < ACTIVITY_COORDINATOR_RESOURCE_COUNT) ? TRUE : FALSE;
}

HRESULT WINAPI CreateActivityCoordinatorPolicy(DWORD template_id, HANDLE *policy)
{
    struct ac_policy *p;

    TRACE("(%lu, %p)\n", template_id, policy);

    if (!policy)
        return E_INVALIDARG;

    *policy = NULL;
    if (template_id > 3)
        return E_INVALIDARG;

    p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*p));
    if (!p)
        return E_OUTOFMEMORY;

    p->magic = RM_HANDLE_MAGIC_POLICY;
    p->template_id = template_id;
    *policy = p;
    return S_OK;
}

void WINAPI DestroyActivityCoordinatorPolicy(HANDLE policy)
{
    struct ac_policy *p = policy;

    TRACE("(%p)\n", policy);

    if (p && p->magic == RM_HANDLE_MAGIC_POLICY)
    {
        p->magic = 0;
        HeapFree(GetProcessHeap(), 0, p);
    }
}

HRESULT WINAPI GetActivityCoordinatorPolicyResourceCondition(HANDLE policy, int resource, DWORD *condition)
{
    struct ac_policy *p = policy;

    TRACE("(%p, %d, %p)\n", policy, resource, condition);

    if (!p || p->magic != RM_HANDLE_MAGIC_POLICY || !condition ||
        resource < 0 || resource >= ACTIVITY_COORDINATOR_RESOURCE_COUNT)
        return E_INVALIDARG;

    *condition = p->conditions[resource];
    return S_OK;
}

HRESULT WINAPI SetActivityCoordinatorPolicyResourceCondition(HANDLE policy, int resource, DWORD condition)
{
    struct ac_policy *p = policy;

    TRACE("(%p, %d, %lu)\n", policy, resource, condition);

    if (!p || p->magic != RM_HANDLE_MAGIC_POLICY ||
        resource < 0 || resource >= ACTIVITY_COORDINATOR_RESOURCE_COUNT)
        return E_INVALIDARG;

    p->conditions[resource] = condition;
    return S_OK;
}

HRESULT WINAPI SubscribeActivityCoordinatorPolicy(HANDLE policy, PVOID callback, PVOID context, HANDLE *subscription)
{
    struct ac_policy *p = policy;
    struct ac_subscription *sub;

    TRACE("(%p, %p, %p, %p)\n", policy, callback, context, subscription);

    if (!p || p->magic != RM_HANDLE_MAGIC_POLICY || !callback || !subscription)
        return E_INVALIDARG;

    *subscription = NULL;
    sub = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sub));
    if (!sub)
        return E_OUTOFMEMORY;

    sub->magic = RM_HANDLE_MAGIC_SUB;
    sub->policy = p;
    sub->callback = callback;
    sub->context = context;
    *subscription = sub;
    return S_OK;
}

HRESULT WINAPI UnsubscribeActivityCoordinatorPolicy(HANDLE subscription)
{
    struct ac_subscription *sub = subscription;

    TRACE("(%p)\n", subscription);

    if (!sub || sub->magic != RM_HANDLE_MAGIC_SUB)
        return E_INVALIDARG;

    sub->magic = 0;
    HeapFree(GetProcessHeap(), 0, sub);
    return S_OK;
}

/* Consolidated Resource Manager (Crm*) */

NTSTATUS WINAPI CrmRegister(PVOID a1, DWORD flags, HANDLE *reg_handle)
{
    TRACE("(%p, %#lx, %p)\n", a1, flags, reg_handle);
    return alloc_generic_handle(RM_HANDLE_MAGIC_CRM_REG, reg_handle);
}

NTSTATUS WINAPI CrmUnregister(HANDLE reg_handle)
{
    TRACE("(%p)\n", reg_handle);
    return free_generic_handle(reg_handle, RM_HANDLE_MAGIC_CRM_REG);
}

NTSTATUS WINAPI CrmActivityAllocate(HANDLE reg_handle, PVOID a2, DWORD a3, DWORD a4,
                                    DWORD a5, PVOID a6, HANDLE *act_handle)
{
    TRACE("(%p, %p, %#lx, %#lx, %#lx, %p, %p)\n", reg_handle, a2, a3, a4, a5, a6, act_handle);
    return alloc_generic_handle(RM_HANDLE_MAGIC_CRM_ACT, act_handle);
}

void WINAPI CrmActivityFree(HANDLE act_handle)
{
    TRACE("(%p)\n", act_handle);
    free_generic_handle(act_handle, RM_HANDLE_MAGIC_CRM_ACT);
}

void WINAPI CrmActivityFreeWindowClosedReasons(PVOID reasons)
{
    TRACE("(%p)\n", reasons);
    if (reasons)
        HeapFree(GetProcessHeap(), 0, reasons);
}

NTSTATUS WINAPI CrmActivityQueryWindowClosedReasons(HANDLE act_handle, PVOID *reasons, DWORD *count)
{
    FIXME("(%p, %p, %p) stub\n", act_handle, reasons, count);
    if (reasons)
        *reasons = NULL;
    if (count)
        *count = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmActivityRenew(HANDLE act_handle, DWORD flags, PVOID a3)
{
    TRACE("(%p, %#lx, %p)\n", act_handle, flags, a3);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmActivityRequest(HANDLE act_handle)
{
    TRACE("(%p)\n", act_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmActivityRequestAndWait(HANDLE act_handle)
{
    TRACE("(%p)\n", act_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmActivityStart(HANDLE act_handle, PVOID a2, DWORD flags, PVOID a4)
{
    TRACE("(%p, %p, %#lx, %p)\n", act_handle, a2, flags, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmActivityStop(HANDLE act_handle)
{
    TRACE("(%p)\n", act_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmActivityWindowClosedReasonSubscribe(HANDLE act_handle, PVOID cb, PVOID ctx)
{
    FIXME("(%p, %p, %p) stub\n", act_handle, cb, ctx);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmActivityWindowClosedReasonUnsubscribe(HANDLE sub)
{
    FIXME("(%p) stub\n", sub);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmSubscribe(PVOID a1, DWORD a2, PVOID a3, PVOID a4)
{
    TRACE("(%p, %#lx, %p, %p)\n", a1, a2, a3, a4);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI CrmUnsubscribe(HANDLE sub)
{
    TRACE("(%p)\n", sub);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI CrmWorkStart(HANDLE act_handle)
{
    TRACE("(%p)\n", act_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CrmWorkStop(HANDLE act_handle)
{
    TRACE("(%p)\n", act_handle);
    return STATUS_SUCCESS;
}

/* Host Activity Manager (Ham*) */

NTSTATUS WINAPI HamConnectForDebugging(PVOID a1, HANDLE *conn)
{
    TRACE("(%p, %p)\n", a1, conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamConnectForExtendedExecution(PVOID a1, HANDLE *conn)
{
    TRACE("(%p, %p)\n", a1, conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamConnectForFullTrust(PVOID a1, HANDLE *conn)
{
    TRACE("(%p, %p)\n", a1, conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamConnectForServicing(HANDLE *conn)
{
    TRACE("(%p)\n", conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamConnectForSessionState(HANDLE *conn)
{
    TRACE("(%p)\n", conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamConnectForStateChangeNotifications(PVOID a1, PVOID a2, PVOID a3, HANDLE *conn)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamConnectToServer(PVOID a1, HANDLE *conn)
{
    TRACE("(%p, %p)\n", a1, conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamConnectToServerEx(PVOID a1, PVOID a2, PVOID a3, PVOID a4, PVOID a5, HANDLE *conn)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", a1, a2, a3, a4, a5, conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_HAM_CONN, conn);
}

NTSTATUS WINAPI HamDisconnectForDebugging(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_HAM_CONN);
}

NTSTATUS WINAPI HamDisconnectForExtendedExecution(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_HAM_CONN);
}

NTSTATUS WINAPI HamDisconnectForFullTrust(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_HAM_CONN);
}

NTSTATUS WINAPI HamDisconnectForServicing(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_HAM_CONN);
}

NTSTATUS WINAPI HamDisconnectForSessionState(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_HAM_CONN);
}

NTSTATUS WINAPI HamDisconnectForStateChangeNotifications(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_HAM_CONN);
}

NTSTATUS WINAPI HamDisconnectFromServer(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_HAM_CONN);
}

void WINAPI HamFreeBuffer(PVOID buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer)
        HeapFree(GetProcessHeap(), 0, buffer);
}

NTSTATUS WINAPI HamAddDependency(HANDLE conn, PVOID a2, PVOID a3)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, a3);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamAddHostDependency(HANDLE conn, ULONGLONG host1, ULONGLONG host2, DWORD flags)
{
    FIXME("(%p, %#I64x, %#I64x, %#lx) stub\n", conn, host1, host2, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamAssociateActivityContext(HANDLE conn, PVOID a2, PVOID a3)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, a3);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCloseActivity(HANDLE conn, ULONGLONG activity_id)
{
    TRACE("(%p, %#I64x)\n", conn, activity_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCompleteActivityRestore(HANDLE conn, PVOID a2)
{
    FIXME("(%p, %p) stub\n", conn, a2);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCompleteExtendedExecution(HANDLE conn, ULONGLONG activity_id)
{
    TRACE("(%p, %#I64x)\n", conn, activity_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCreateActivity(HANDLE conn, PVOID a2, PVOID a3, PVOID a4, ULONGLONG *activity_id)
{
    TRACE("(%p, %p, %p, %p, %p)\n", conn, a2, a3, a4, activity_id);
    if (activity_id)
        *activity_id = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCreateActivityEx(HANDLE conn, PVOID a2, PVOID a3, PVOID a4, PVOID a5, ULONGLONG *activity_id)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", conn, a2, a3, a4, a5, activity_id);
    if (activity_id)
        *activity_id = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCreateActivityForProcess(HANDLE conn, PVOID a2, PVOID a3, PVOID a4, ULONGLONG *activity_id)
{
    TRACE("(%p, %p, %p, %p, %p)\n", conn, a2, a3, a4, activity_id);
    if (activity_id)
        *activity_id = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCreateAutoRestartActivity(HANDLE conn, PVOID a2, PVOID a3, ULONGLONG *activity_id)
{
    TRACE("(%p, %p, %p, %p)\n", conn, a2, a3, activity_id);
    if (activity_id)
        *activity_id = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamCreateExtendedExecution(HANDLE conn, PVOID a2, DWORD flags, PVOID a4, ULONGLONG *activity_id)
{
    TRACE("(%p, %p, %#lx, %p, %p)\n", conn, a2, flags, a4, activity_id);
    if (activity_id)
        *activity_id = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamDebugClosePackageHandle(HANDLE conn, ULONGLONG pkg_handle)
{
    TRACE("(%p, %#I64x)\n", conn, pkg_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamDebugModeEnable(HANDLE conn, PVOID a2, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", conn, a2, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamDebugOpenPackageHandle(HANDLE conn, PVOID a2, PVOID a3, ULONGLONG *pkg_handle)
{
    TRACE("(%p, %p, %p, %p)\n", conn, a2, a3, pkg_handle);
    if (pkg_handle)
        *pkg_handle = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamDebugQueryPackageState(HANDLE conn, ULONGLONG pkg_handle, DWORD a3, PVOID *a4, DWORD *a5)
{
    FIXME("(%p, %#I64x, %#lx, %p, %p) stub\n", conn, pkg_handle, a3, a4, a5);
    if (a4)
        *a4 = NULL;
    if (a5)
        *a5 = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamDebugSuspendPackage(HANDLE conn, ULONGLONG pkg_handle, DWORD flags)
{
    FIXME("(%p, %#I64x, %#lx) stub\n", conn, pkg_handle, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamDebugTerminatePackage(HANDLE conn, ULONGLONG pkg_handle)
{
    FIXME("(%p, %#I64x) stub\n", conn, pkg_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamFullTrustClosePackageHandle(HANDLE conn, ULONGLONG pkg_handle)
{
    TRACE("(%p, %#I64x)\n", conn, pkg_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamFullTrustOpenPackageHandle(HANDLE conn, PVOID a2, DWORD flags, PVOID a4, ULONGLONG *pkg_handle)
{
    TRACE("(%p, %p, %#lx, %p, %p)\n", conn, a2, flags, a4, pkg_handle);
    if (pkg_handle)
        *pkg_handle = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamFullTrustTerminatePackage(HANDLE conn, ULONGLONG pkg_handle, DWORD a3, DWORD a4)
{
    FIXME("(%p, %#I64x, %#lx, %#lx) stub\n", conn, pkg_handle, a3, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamGetApplicationInterruptiveUIState(HANDLE conn, PVOID a2, PVOID a3, DWORD *state)
{
    FIXME("(%p, %p, %p, %p) stub\n", conn, a2, a3, state);
    if (state)
        *state = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamGetApplicationStateForPsmKey(HANDLE conn, PVOID a2, PVOID a3, PVOID a4, DWORD *state)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", conn, a2, a3, a4, state);
    if (state)
        *state = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamGetInterruptiveUIStateForAumid(HANDLE conn, PVOID a2, PVOID a3, DWORD *state)
{
    FIXME("(%p, %p, %p, %p) stub\n", conn, a2, a3, state);
    if (state)
        *state = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamGetPackageInterruptiveUIState(HANDLE conn, PVOID a2, PVOID a3, DWORD *state)
{
    FIXME("(%p, %p, %p, %p) stub\n", conn, a2, a3, state);
    if (state)
        *state = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamGetStateSnapshotForAumid(HANDLE conn, PVOID a2, PVOID a3, PVOID a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", conn, a2, a3, a4);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI HamHostIdCreateSingleUse(ULONGLONG *host_id)
{
    TRACE("(%p)\n", host_id);
    if (!host_id)
        return STATUS_INVALID_PARAMETER;
    *host_id = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamHostIdFind(PVOID key, ULONGLONG *host_id)
{
    FIXME("(%p, %p) stub\n", key, host_id);
    if (!host_id)
        return STATUS_INVALID_PARAMETER;
    *host_id = 0;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI HamHostIdFindOrCreate(PVOID key, ULONGLONG *host_id)
{
    TRACE("(%p, %p)\n", key, host_id);
    if (!host_id)
        return STATUS_INVALID_PARAMETER;
    *host_id = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamHostIdInitializeKey(PVOID key, PVOID sid, DWORD a3, DWORD a4, PVOID a5, PVOID a6)
{
    FIXME("(%p, %p, %#lx, %#lx, %p, %p) stub\n", key, sid, a3, a4, a5, a6);
    if (!key)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamHostIdRetrieveDynamicId(PVOID a1, ULONGLONG host_id, PVOID a3, PVOID a4)
{
    FIXME("(%p, %#I64x, %p, %p) stub\n", a1, host_id, a3, a4);
    return STATUS_NOT_FOUND;
}

void WINAPI HamInitializeActivityAutoRestartProperties(PVOID props)
{
    TRACE("(%p)\n", props);
    if (props)
        memset(props, 0, sizeof(DWORD) * 4);
}

void WINAPI HamInitializeActivityDynamicProperties(PVOID props)
{
    TRACE("(%p)\n", props);
    if (props)
        memset(props, 0, sizeof(DWORD) * 4);
}

void WINAPI HamInitializeStateChangeFlags(DWORD *flags)
{
    TRACE("(%p)\n", flags);
    if (flags)
        *flags = 0;
}

NTSTATUS WINAPI HamIsHostBeingDebugged(HANDLE conn, PVOID a2, BOOL *is_debugged)
{
    TRACE("(%p, %p, %p)\n", conn, a2, is_debugged);
    if (is_debugged)
        *is_debugged = FALSE;
    return STATUS_SUCCESS;
}

DWORD WINAPI HamPendDiagnosticsToWaitTimeout(PVOID diag)
{
    TRACE("(%p)\n", diag);
    return 0;
}

NTSTATUS WINAPI HamPlmNotifyNewSession(DWORD session_id)
{
    FIXME("(%lu) stub\n", session_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamPopulateActivityProperties(PVOID a1, DWORD a2, PVOID a3)
{
    FIXME("(%p, %#lx, %p) stub\n", a1, a2, a3);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamPopulateActivityPropertiesByClass(PVOID a1, DWORD a2, DWORD a3, PVOID a4)
{
    FIXME("(%p, %#lx, %#lx, %p) stub\n", a1, a2, a3, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamQueryActivityPendDiagnostics(HANDLE conn, ULONGLONG activity_id, PVOID out)
{
    FIXME("(%p, %#I64x, %p) stub\n", conn, activity_id, out);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamQueryApplicationUsageInfo(HANDLE conn, PVOID a2, PVOID out)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, out);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI HamQueryCallerTerminateReason(DWORD *reason)
{
    TRACE("(%p)\n", reason);
    if (reason)
        *reason = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamQueryHostStateSummary(HANDLE conn, ULONGLONG host_id, PVOID out)
{
    FIXME("(%p, %#I64x, %p) stub\n", conn, host_id, out);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamQueryPackageStateSummary(HANDLE conn, PVOID a2, PVOID a3, PVOID out)
{
    FIXME("(%p, %p, %p, %p) stub\n", conn, a2, a3, out);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamQueryPackageUsageInfo(HANDLE conn, PVOID a2, PVOID out)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, out);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI HamQueryTaskCompletionsForTerminateGraph(HANDLE conn, PVOID a2, PVOID out)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, out);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamRegisterDesktopProcessWithAppContainerToken(HANDLE conn, HANDLE proc, HANDLE token)
{
    FIXME("(%p, %p, %p) stub\n", conn, proc, token);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamRemoveDependency(HANDLE conn, PVOID a2, PVOID a3)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, a3);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamRemoveHostDependency(HANDLE conn, ULONGLONG host1, ULONGLONG host2)
{
    FIXME("(%p, %#I64x, %#I64x) stub\n", conn, host1, host2);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamResetExternalResourcePriority(HANDLE conn, ULONGLONG host_id, DWORD flags)
{
    FIXME("(%p, %#I64x, %#lx) stub\n", conn, host_id, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamServicingClosePackageHandle(HANDLE conn, ULONGLONG pkg_handle)
{
    TRACE("(%p, %#I64x)\n", conn, pkg_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamServicingEnableServicing(HANDLE conn, ULONGLONG pkg_handle, PVOID a3, PVOID a4)
{
    FIXME("(%p, %#I64x, %p, %p) stub\n", conn, pkg_handle, a3, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamServicingOpenPackageHandle(HANDLE conn, PVOID a2, DWORD flags, PVOID a4, ULONGLONG *pkg_handle)
{
    TRACE("(%p, %p, %#lx, %p, %p)\n", conn, a2, flags, a4, pkg_handle);
    if (pkg_handle)
        *pkg_handle = (ULONGLONG)InterlockedIncrement(&next_ham_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamServicingQueryActiveAppsInPackage(HANDLE conn, ULONGLONG pkg_handle, DWORD a3,
                                                     PVOID *a4, DWORD *a5)
{
    FIXME("(%p, %#I64x, %#lx, %p, %p) stub\n", conn, pkg_handle, a3, a4, a5);
    if (a4)
        *a4 = NULL;
    if (a5)
        *a5 = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamServicingQueryPackageState(HANDLE conn, ULONGLONG pkg_handle, DWORD a3, PVOID *a4, DWORD *a5)
{
    FIXME("(%p, %#I64x, %#lx, %p, %p) stub\n", conn, pkg_handle, a3, a4, a5);
    if (a4)
        *a4 = NULL;
    if (a5)
        *a5 = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamServicingTerminatePackage(HANDLE conn, ULONGLONG pkg_handle)
{
    FIXME("(%p, %#I64x) stub\n", conn, pkg_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamSessionStateLogoffSession(HANDLE conn, DWORD session_id)
{
    FIXME("(%p, %lu) stub\n", conn, session_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamSessionStateLogoffUser(HANDLE conn, PVOID sid, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", conn, sid, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamSetCommitProperties(HANDLE conn, PVOID a2, ULONGLONG a3, PVOID a4)
{
    FIXME("(%p, %p, %#I64x, %p) stub\n", conn, a2, a3, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamSetExternalResourcePriority(HANDLE conn, ULONGLONG host_id, DWORD priority)
{
    FIXME("(%p, %#I64x, %#lx) stub\n", conn, host_id, priority);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamStartActivityAsync(HANDLE conn, ULONGLONG activity_id, PVOID cb, PVOID ctx)
{
    FIXME("(%p, %#I64x, %p, %p) stub\n", conn, activity_id, cb, ctx);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamStartExtendedExecutionAsync(HANDLE conn, PVOID a2, PVOID a3)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, a3);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamStopActivity(HANDLE conn, ULONGLONG activity_id)
{
    TRACE("(%p, %#I64x)\n", conn, activity_id);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateActivityHost(HANDLE conn, ULONGLONG host_id, DWORD a3, DWORD a4)
{
    FIXME("(%p, %#I64x, %#lx, %#lx) stub\n", conn, host_id, a3, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateActivityHostEx(HANDLE conn, ULONGLONG host_id, DWORD a3, DWORD a4,
                                           PVOID a5, DWORD a6, DWORD a7)
{
    FIXME("(%p, %#I64x, %#lx, %#lx, %p, %#lx, %#lx) stub\n", conn, host_id, a3, a4, a5, a6, a7);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateApplicationHost(HANDLE conn, PVOID a2, PVOID a3, DWORD a4, PVOID a5, PVOID a6)
{
    FIXME("(%p, %p, %p, %#lx, %p, %p) stub\n", conn, a2, a3, a4, a5, a6);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateHostOnProcessExit(HANDLE conn, ULONGLONG host_id, HANDLE proc,
                                              ULONGLONG a4, DWORD a5, DWORD a6)
{
    FIXME("(%p, %#I64x, %p, %#I64x, %#lx, %#lx) stub\n", conn, host_id, proc, a4, a5, a6);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateIfSuspendedByProcess(HANDLE conn, PVOID a2, PVOID a3)
{
    FIXME("(%p, %p, %p) stub\n", conn, a2, a3);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateSelf(HANDLE conn)
{
    FIXME("(%p) stub\n", conn);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateSelfEx(HANDLE conn, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", conn, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTerminateSelfOnProcessExit(HANDLE conn, HANDLE proc, DWORD a3, DWORD a4)
{
    FIXME("(%p, %p, %#lx, %#lx) stub\n", conn, proc, a3, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamTryEstimateRemainingQuiesceTime(HANDLE conn, ULONGLONG *remaining)
{
    FIXME("(%p, %p) stub\n", conn, remaining);
    if (remaining)
        *remaining = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI HamUpdateActivityProperties(HANDLE conn, ULONGLONG activity_id, PVOID props)
{
    FIXME("(%p, %#I64x, %p) stub\n", conn, activity_id, props);
    return STATUS_SUCCESS;
}

/* Resource Manager (Rm*) */

NTSTATUS WINAPI RmConnectToResourceManager(HANDLE *conn)
{
    TRACE("(%p)\n", conn);
    return alloc_generic_handle(RM_HANDLE_MAGIC_RM_CONN, conn);
}

NTSTATUS WINAPI RmDisconnectFromResourceManager(HANDLE conn)
{
    TRACE("(%p)\n", conn);
    return free_generic_handle(conn, RM_HANDLE_MAGIC_RM_CONN);
}

NTSTATUS WINAPI RmAccessCheck(DWORD access, PVOID a2)
{
    FIXME("(%#lx, %p) stub\n", access, a2);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmAccessCheckOnSelf(DWORD access)
{
    FIXME("(%#lx) stub\n", access);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmAcquireResourceSet(PVOID a1, PVOID a2, PVOID a3, PVOID a4,
                                     PVOID a5, PVOID a6, PVOID a7, PVOID a8)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p, %p)\n", a1, a2, a3, a4, a5, a6, a7, a8);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmAcquireResourceSetEx(PVOID a1, PVOID a2, PVOID a3, PVOID a4, PVOID a5,
                                       PVOID a6, PVOID a7, PVOID a8, PVOID a9)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p, %p, %p)\n", a1, a2, a3, a4, a5, a6, a7, a8, a9);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmAcquireResources(DWORD a1, PVOID a2, PVOID a3, PVOID a4, PVOID a5,
                                   PVOID a6, PVOID a7, PVOID a8, PVOID a9, PVOID a10)
{
    FIXME("(%#lx, %p, %p, %p, ...) stub\n", a1, a2, a3, a4);
    return STATUS_NOT_SUPPORTED;
}

void WINAPI RmActivityImportanceInitialize(DWORD *importance)
{
    TRACE("(%p)\n", importance);
    if (importance)
        *importance = 0;
}

NTSTATUS WINAPI RmActivityImportanceTakeMostImportant(PVOID a1, PVOID a2, PVOID out)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, out);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmApplyResourceSet(PVOID a1, PVOID a2, PVOID a3)
{
    TRACE("(%p, %p, %p)\n", a1, a2, a3);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmApplyResourceSetToHost(PVOID a1, PVOID a2, PVOID a3, PVOID a4)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, a4);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmAvailabilityCheck(DWORD a1, PVOID a2, PVOID a3, PVOID a4)
{
    FIXME("(%#lx, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmEnableLimits(BOOL enable)
{
    FIXME("(%d) stub\n", enable);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeDisableForRegisteredProcess(HANDLE process)
{
    TRACE("(%p)\n", process);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeDisableForRegisteredProcessById(DWORD pid)
{
    TRACE("(%lu)\n", pid);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeGetLargestValidResourceRequest(PVOID request)
{
    FIXME("(%p) stub\n", request);
    if (!request)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

void WINAPI RmGameModeInitializeResourceRequest(PVOID request)
{
    TRACE("(%p)\n", request);
    if (request)
        memset(request, 0, sizeof(DWORD) * 4);
}

NTSTATUS WINAPI RmGameModeReenableForRegisteredProcess(HANDLE process)
{
    TRACE("(%p)\n", process);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeReenableForRegisteredProcessById(DWORD pid)
{
    TRACE("(%lu)\n", pid);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeRegisterPairedAuxiliaryProcess(HANDLE main_proc, HANDLE aux_proc, PVOID req, DWORD flags)
{
    TRACE("(%p, %p, %p, %#lx)\n", main_proc, aux_proc, req, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeRegisterPairedAuxiliaryProcessById(DWORD main_pid, DWORD aux_pid, PVOID req, DWORD flags)
{
    TRACE("(%lu, %lu, %p, %#lx)\n", main_pid, aux_pid, req, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeRegisterProcess(HANDLE process, PVOID req, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", process, req, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeRegisterProcessById(DWORD pid, PVOID req, DWORD flags)
{
    TRACE("(%lu, %p, %#lx)\n", pid, req, flags);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeUnregisterProcess(HANDLE process)
{
    TRACE("(%p)\n", process);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGameModeUnregisterProcessById(DWORD pid)
{
    TRACE("(%lu)\n", pid);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmGetNotification(PVOID a1, PVOID a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmQueryHostMemoryLimitValues(PVOID a1, PVOID a2, PVOID a3, PVOID a4)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, a4);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmRegisterActivityHostCallbacks(PVOID a1, PVOID a2, PVOID a3, PVOID a4, PVOID a5, PVOID a6)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", a1, a2, a3, a4, a5, a6);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmRegisterForGameMode(PVOID info)
{
    TRACE("(%p)\n", info);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmRegisterResource(PVOID a1, PVOID a2, PVOID a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmReleaseResourceSet(PVOID a1, PVOID a2)
{
    TRACE("(%p, %p)\n", a1, a2);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmReleaseResourceSetEx(PVOID a1, PVOID a2, PVOID a3, PVOID a4)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, a4);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmReleaseResources(HANDLE res)
{
    FIXME("(%p) stub\n", res);
    return STATUS_SUCCESS;
}

void WINAPI RmResourceLimitFlagsInitialize(DWORD *flags)
{
    TRACE("(%p)\n", flags);
    if (flags)
        *flags = 0;
}

void WINAPI RmResourceLimitsInitialize(PVOID limits)
{
    TRACE("(%p)\n", limits);
    if (limits)
        memset(limits, 0, sizeof(DWORD) * 4);
}

void WINAPI RmResourceSetPropertiesInitialize(PVOID props)
{
    TRACE("(%p)\n", props);
    if (props)
        memset(props, 0, sizeof(DWORD) * 4);
}

NTSTATUS WINAPI RmSetHostLimit(PVOID a1, PVOID a2, PVOID a3, PVOID a4)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, a4);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmUnregisterActivityHost(PVOID a1, PVOID a2, PVOID a3)
{
    TRACE("(%p, %p, %p)\n", a1, a2, a3);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmUnregisterActivityHostCallbacks(PVOID a1, PVOID a2, PVOID a3)
{
    TRACE("(%p, %p, %p)\n", a1, a2, a3);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RmUnregisterForGameMode(void)
{
    TRACE("()\n");
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RmUpdateResourceSetProperties(PVOID a1, PVOID a2, PVOID a3, PVOID a4)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, a4);
    return STATUS_SUCCESS;
}
