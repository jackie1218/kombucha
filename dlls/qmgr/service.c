/*
 * ServiceMain function for qmgr running within svchost
 *
 * Copyright 2007 (C) Google (Roy Shea)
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

#include "windef.h"
#include "winsvc.h"
#include "qmgr.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(qmgr);

HANDLE stop_event = NULL;

static SERVICE_STATUS_HANDLE status_handle;
static SERVICE_STATUS status;

/* Legacy and BITS 10.0 CLSIDs not declared in standard SDK IDL libraries */
static const CLSID CLSID_BackgroundCopyManagerLegacy =
    {0x69ad4aee, 0x51be, 0x439b, {0xa9, 0x2c, 0x86, 0xae, 0x49, 0x0e, 0x8b, 0x30}};
static const CLSID CLSID_BackgroundCopyManager10_0 =
    {0x4d233817, 0xb456, 0x4e75, {0x83, 0xd2, 0xb1, 0x7d, 0xec, 0x54, 0x4d, 0x12}};

static const CLSID *const bits_clsids[] =
{
    &CLSID_BackgroundCopyManagerLegacy,
    &CLSID_BackgroundCopyManager,
    &CLSID_BackgroundCopyManager1_5,
    &CLSID_BackgroundCopyManager2_0,
    &CLSID_BackgroundCopyManager2_5,
    &CLSID_BackgroundCopyManager3_0,
    &CLSID_BackgroundCopyManager4_0,
    &CLSID_BackgroundCopyManager5_0,
    &CLSID_BackgroundCopyManager10_0,
    &CLSID_BackgroundCopyManager10_1,
    &CLSID_BackgroundCopyManager10_2,
    &CLSID_BackgroundCopyManager10_3,
};

static DWORD class_reg_cookies[ARRAY_SIZE(bits_clsids)];
static UINT class_reg_count;

static VOID
UpdateStatus(DWORD dwCurrentState, DWORD dwWin32ExitCode, DWORD dwWaitHint)
{
    status.dwServiceType = SERVICE_WIN32_SHARE_PROCESS;
    status.dwCurrentState = dwCurrentState;
    if (dwCurrentState == SERVICE_START_PENDING)
        status.dwControlsAccepted = 0;
    else
        status.dwControlsAccepted
            = (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_PAUSE_CONTINUE
               | SERVICE_ACCEPT_SHUTDOWN);
    status.dwWin32ExitCode = dwWin32ExitCode;
    status.dwServiceSpecificExitCode = 0;
    status.dwCheckPoint = 0;
    status.dwWaitHint = dwWaitHint;

    if (!SetServiceStatus(status_handle, &status)) {
        ERR("failed to set service status\n");
        SetEvent(stop_event);
    }
}

/* Handle incoming ControlService signals */
static DWORD WINAPI
ServiceHandler(DWORD ctrl, DWORD event_type, LPVOID event_data, LPVOID context)
{
    switch (ctrl) {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        TRACE("shutting down service\n");
        UpdateStatus(SERVICE_STOP_PENDING, NO_ERROR, 0);
        SetEvent(stop_event);
        break;
    case SERVICE_CONTROL_INTERROGATE:
        UpdateStatus(status.dwCurrentState, NO_ERROR, 0);
        break;
    default:
        FIXME("ignoring handle service ctrl %lx\n", ctrl);
        UpdateStatus(status.dwCurrentState, NO_ERROR, 0);
        break;
    }

    return NO_ERROR;
}

static void RevokeClassObjects(void)
{
    UINT i;

    for (i = 0; i < class_reg_count; ++i)
        CoRevokeClassObject(class_reg_cookies[i]);
    class_reg_count = 0;
}

/* Main thread of the service */
static BOOL
StartCount(void)
{
    HRESULT hr;
    UINT i;

    TRACE("\n");

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr))
        return FALSE;

    hr = CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_NONE,
                              RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE,
                              NULL);
    if (FAILED(hr) && hr != RPC_E_TOO_LATE)
    {
        CoUninitialize();
        return FALSE;
    }

    class_reg_count = 0;
    for (i = 0; i < ARRAY_SIZE(bits_clsids); ++i)
    {
        hr = CoRegisterClassObject(bits_clsids[i],
                                   (IUnknown *)&BITS_ClassFactory.IClassFactory_iface,
                                   CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE,
                                   &class_reg_cookies[i]);
        if (FAILED(hr))
        {
            ERR("failed to register CLSID %s: 0x%08lx\n", debugstr_guid(bits_clsids[i]), hr);
            RevokeClassObjects();
            CoUninitialize();
            return FALSE;
        }
        class_reg_count++;
    }

    return TRUE;
}

/* Service entry point */
VOID WINAPI
ServiceMain(DWORD dwArgc, LPWSTR *lpszArgv)
{
    HANDLE fileTxThread;
    DWORD threadId;
    TRACE("\n");

    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!stop_event) {
        ERR("failed to create stop_event\n");
        return;
    }

    status_handle = RegisterServiceCtrlHandlerExW(L"BITS", ServiceHandler, NULL);
    if (!status_handle) {
        ERR("failed to register handler: %lu\n", GetLastError());
        CloseHandle(stop_event);
        return;
    }

    UpdateStatus(SERVICE_START_PENDING, NO_ERROR, 3000);
    if (!StartCount()) {
        ERR("failed starting service thread\n");
        UpdateStatus(SERVICE_STOPPED, NO_ERROR, 0);
        CloseHandle(stop_event);
        return;
    }

    globalMgr.jobEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!globalMgr.jobEvent) {
        ERR("Couldn't create event: error %ld\n", GetLastError());
        RevokeClassObjects();
        UpdateStatus(SERVICE_STOPPED, NO_ERROR, 0);
        CloseHandle(stop_event);
        CoUninitialize();
        return;
    }

    fileTxThread = CreateThread(NULL, 0, fileTransfer, NULL, 0, &threadId);
    if (!fileTxThread)
    {
        ERR("Failed starting file transfer thread\n");
        CloseHandle(globalMgr.jobEvent);
        globalMgr.jobEvent = NULL;
        RevokeClassObjects();
        UpdateStatus(SERVICE_STOPPED, NO_ERROR, 0);
        CloseHandle(stop_event);
        CoUninitialize();
        return;
    }

    UpdateStatus(SERVICE_RUNNING, NO_ERROR, 0);

    WaitForSingleObject(fileTxThread, INFINITE);
    CloseHandle(fileTxThread);
    CloseHandle(globalMgr.jobEvent);
    globalMgr.jobEvent = NULL;
    RevokeClassObjects();
    UpdateStatus(SERVICE_STOPPED, NO_ERROR, 0);
    CloseHandle(stop_event);
    TRACE("service stopped\n");

    CoUninitialize();
}

VOID WINAPI
BITSServiceMain(DWORD dwArgc, LPWSTR *lpszArgv)
{
    TRACE("(%lu, %p)\n", dwArgc, lpszArgv);
    ServiceMain(dwArgc, lpszArgv);
}

#ifdef _WIN64

struct perf_item
{
    BYTE reserved1[0x38];
    SIZE_T instance_count;
    BYTE reserved2[0x28];
};

struct perf_mon
{
    BYTE reserved1[0x20];
    struct perf_item *items;
    SIZE_T item_count;
    SIZE_T object_count;
    BYTE reserved2[0x28];
};

C_ASSERT(sizeof(struct perf_item) == 0x68);
C_ASSERT(sizeof(struct perf_mon) == 0x60);

struct perf_mon * CDECL CPerfMon_assign(struct perf_mon *this, const struct perf_mon *rhs)
{
    TRACE("(%p, %p)\n", this, rhs);
    if (!this || !rhs) return this;
    memcpy(this, rhs, sizeof(*this));
    return this;
}

BOOL CDECL CPerfMon_IsValidObjOrd(const struct perf_mon *this, const void *obj_ord)
{
    SIZE_T ord = (SIZE_T)obj_ord;
    TRACE("(%p, %p)\n", this, obj_ord);
    if (!this) return FALSE;
    return this->object_count > 0 && ord < this->object_count;
}

BOOL CDECL CPerfMon_IsValidInstId(const struct perf_mon *this, const void *obj_ord, const void *inst_id)
{
    SIZE_T ord = (SIZE_T)obj_ord;
    SIZE_T inst = (SIZE_T)inst_id;
    SIZE_T max_inst;

    TRACE("(%p, %p, %p)\n", this, obj_ord, inst_id);
    if (!this || !this->items || !CPerfMon_IsValidObjOrd(this, obj_ord))
        return FALSE;

    if (this->items[ord].instance_count == (SIZE_T)-1)
        max_inst = 0;
    else if (this->items[ord].instance_count == 0)
        return FALSE;
    else
        max_inst = this->items[ord].instance_count - 1;

    return inst <= max_inst;
}

int CDECL CPerfMon_ObjectIdToPerfItemIndex(const struct perf_mon *this, const void *obj_id)
{
    FIXME("(%p, %p): stub\n", this, obj_id);
    if (!this || !this->items || !this->object_count)
        return -1;
    return -1;
}

struct perf_item * CDECL CPerfMon_ObjectIdToPerfItem(const struct perf_mon *this, const void *obj_id)
{
    int idx;
    TRACE("(%p, %p)\n", this, obj_id);
    if (!this || !this->items) return NULL;
    idx = CPerfMon_ObjectIdToPerfItemIndex(this, obj_id);
    if (idx < 0) return NULL;
    return &this->items[idx];
}

struct perf_item * CDECL CPerfMon_CounterIdToPerfItem(const struct perf_mon *this, const void *counter_id)
{
    FIXME("(%p, %p): stub\n", this, counter_id);
    if (!this || !this->items) return NULL;
    return NULL;
}

LONG * CDECL CPerfMon_GetCounter32(struct perf_mon *this, const void *counter_id, const void *inst_id)
{
    FIXME("(%p, %p, %p): stub\n", this, counter_id, inst_id);
    return NULL;
}

LONGLONG * CDECL CPerfMon_GetCounter64(struct perf_mon *this, const void *counter_id, const void *inst_id)
{
    FIXME("(%p, %p, %p): stub\n", this, counter_id, inst_id);
    return NULL;
}

#endif
