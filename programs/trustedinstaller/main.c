/*
 * Windows Modules Installer Service (TrustedInstaller.exe)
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

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN

#include <stdarg.h>
#include <stdlib.h>
#include <windows.h>
#include <winsvc.h>
#include <objbase.h>
#include <initguid.h>

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(servicing);

DEFINE_GUID(CLSID_CbsSession,      0x752073a1, 0x23f2, 0x4396, 0x85, 0xf0, 0x8f, 0xdb, 0x87, 0x9e, 0xd0, 0xed);
DEFINE_GUID(CLSID_CbsRetrySession, 0x4729dc2b, 0x36ff, 0x405f, 0xbd, 0x36, 0xf4, 0x51, 0x13, 0xad, 0xb0, 0x52);

typedef HRESULT (WINAPI *pfn_CbsCoreInitialize)(
    IMalloc *malloc_iface,
    void (WINAPI *lock_process)(void),
    void (WINAPI *unlock_process)(void),
    void (WINAPI *instance_created)(void),
    void (WINAPI *instance_destroyed)(void),
    void (WINAPI *reserved_optional)(void),
    void (WINAPI *require_shutdown_processing)(void),
    IClassFactory **class_factory);
typedef HRESULT (WINAPI *pfn_CbsCoreFinalize)(void);
typedef HRESULT (WINAPI *pfn_CbsCoreSetState)(int state, ULONG_PTR value);

static const WCHAR cbs_base_keyW[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing";
static const WCHAR ti_running_keyW[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\TiRunning";
static const WCHAR ti_config_keyW[] = L"SOFTWARE\\Microsoft\\TrustedInstaller";

static WCHAR service_nameW[] = L"TrustedInstaller";
static SERVICE_STATUS_HANDLE status_handle;
static SERVICE_STATUS service_status;
static CRITICAL_SECTION status_cs;
static HANDLE stop_event;
static BOOL standalone_mode;
static DWORD standalone_timeout_override;

static LONG active_instances;
static LONG process_locks;
static LONG activity_ping;
static LONG shutdown_processing_required;

static void WINAPI ti_lock_process(void)
{
    InterlockedIncrement(&process_locks);
    InterlockedExchange(&activity_ping, 1);
}

static void WINAPI ti_unlock_process(void)
{
    InterlockedDecrement(&process_locks);
    InterlockedExchange(&activity_ping, 1);
}

static void WINAPI ti_instance_created(void)
{
    InterlockedIncrement(&active_instances);
    InterlockedExchange(&activity_ping, 1);
}

static void WINAPI ti_instance_destroyed(void)
{
    InterlockedDecrement(&active_instances);
    InterlockedExchange(&activity_ping, 1);
}

static void WINAPI ti_require_shutdown_processing(void)
{
    InterlockedExchange(&shutdown_processing_required, 1);
}

static void update_service_status(DWORD state, DWORD controls, DWORD checkpoint, DWORD wait_hint, DWORD exit_code)
{
    if (standalone_mode || !status_handle) return;

    EnterCriticalSection(&status_cs);
    service_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    service_status.dwCurrentState = state;
    service_status.dwControlsAccepted = controls;
    service_status.dwWin32ExitCode = exit_code;
    service_status.dwServiceSpecificExitCode = 0;
    service_status.dwCheckPoint = checkpoint;
    service_status.dwWaitHint = wait_hint;
    SetServiceStatus(status_handle, &service_status);
    LeaveCriticalSection(&status_cs);
}

static DWORD WINAPI ctrl_handler(DWORD ctrl, DWORD event_type, LPVOID event_data, LPVOID context)
{
    TRACE("ctrl=%lu event_type=%lu\n", ctrl, event_type);

    switch (ctrl)
    {
    case SERVICE_CONTROL_INTERROGATE:
        EnterCriticalSection(&status_cs);
        if (status_handle)
            SetServiceStatus(status_handle, &service_status);
        LeaveCriticalSection(&status_cs);
        return NO_ERROR;

    case SERVICE_CONTROL_POWEREVENT:
        if (event_type == PBT_APMSUSPEND)
            InterlockedExchange(&activity_ping, 1);
        return NO_ERROR;

    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
    case SERVICE_CONTROL_PRESHUTDOWN:
        update_service_status(SERVICE_STOP_PENDING, 0, 1, 30000, NO_ERROR);
        EnterCriticalSection(&status_cs);
        if (stop_event) SetEvent(stop_event);
        LeaveCriticalSection(&status_cs);
        return NO_ERROR;

    default:
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

static BOOL registry_subkey_exists(HKEY root, const WCHAR *base, const WCHAR *sub)
{
    HKEY hbase, hsub;
    BOOL exists = FALSE;

    if (!RegOpenKeyExW(root, base, 0, KEY_READ, &hbase))
    {
        if (!RegOpenKeyExW(hbase, sub, 0, KEY_READ, &hsub))
        {
            RegCloseKey(hsub);
            exists = TRUE;
        }
        RegCloseKey(hbase);
    }
    return exists;
}

static DWORD determine_idle_timeout_ms(BOOL reboot_in_progress)
{
    DWORD timeout_ms = 120000;
    HKEY hkey;

    if (standalone_mode && standalone_timeout_override)
        return standalone_timeout_override;

    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, ti_config_keyW, 0, KEY_READ, &hkey))
    {
        DWORD val = 0, type = 0, size = sizeof(val);
        if (!RegQueryValueExW(hkey, L"IdleMinutes", NULL, &type, (BYTE *)&val, &size) &&
            type == REG_DWORD && val != 0)
        {
            if (val > 60000) val = 60000;
            timeout_ms = val * 60000;
        }
        RegCloseKey(hkey);
    }

    if (reboot_in_progress)
        timeout_ms = 30000;

    return timeout_ms;
}

static HMODULE load_cbscore_module(void)
{
    WCHAR path[MAX_PATH], expanded[MAX_PATH];
    HMODULE mod = NULL;
    HKEY hkey;

    /* First probe HKLM\...\Component Based Servicing\Version for the active stack path */
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                       L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\Version",
                       0, KEY_READ, &hkey))
    {
        WCHAR val_name[128], val_data[MAX_PATH];
        DWORD name_len = ARRAY_SIZE(val_name), data_size = sizeof(val_data) - sizeof(WCHAR), type = 0;

        val_data[0] = 0;
        if (!RegEnumValueW(hkey, 0, val_name, &name_len, NULL, &type, (BYTE *)val_data, &data_size) &&
            (type == REG_SZ || type == REG_EXPAND_SZ) && data_size >= sizeof(WCHAR))
        {
            DWORD chars = min(data_size / sizeof(WCHAR), (DWORD)(ARRAY_SIZE(val_data) - 1));
            DWORD exp_len;

            val_data[chars] = 0;
            if (val_data[0])
            {
                exp_len = ExpandEnvironmentStringsW(val_data, expanded, ARRAY_SIZE(expanded));
                if (exp_len > 0 && exp_len <= ARRAY_SIZE(expanded) &&
                    lstrlenW(expanded) + 16 < ARRAY_SIZE(path))
                {
                    lstrcpyW(path, expanded);
                    if (path[lstrlenW(path) - 1] != '\\') lstrcatW(path, L"\\");
                    lstrcatW(path, L"CbsCore.dll");
                    mod = LoadLibraryW(path);
                }
            }
        }
        RegCloseKey(hkey);
    }

    if (!mod)
    {
        DWORD exp_len = ExpandEnvironmentStringsW(L"%SystemRoot%\\servicing\\CbsCore.dll", path, ARRAY_SIZE(path));
        if (exp_len > 0 && exp_len <= ARRAY_SIZE(path))
            mod = LoadLibraryW(path);
    }

    if (!mod)
        mod = LoadLibraryW(L"cbscore.dll");

    return mod;
}

static void WINAPI service_main(DWORD argc, LPWSTR *argv)
{
    BOOL com_initialized = FALSE, cbs_initialized = FALSE, reboot_in_progress, reboot_pending;
    DWORD reg_cookie = 0, retry_cookie = 0, disp = 0, idle_timeout_ms, remaining_ms;
    pfn_CbsCoreInitialize pCbsCoreInitialize = NULL;
    pfn_CbsCoreFinalize pCbsCoreFinalize = NULL;
    pfn_CbsCoreSetState pCbsCoreSetState = NULL;
    IClassFactory *cbs_factory = NULL;
    IMalloc *malloc_iface = NULL;
    HMODULE cbscore_mod = NULL;
    HRESULT hr = S_OK;
    HKEY ti_key = NULL;

    TRACE("argc=%lu standalone=%d\n", argc, standalone_mode);

    InitializeCriticalSection(&status_cs);

    if (!(stop_event = CreateEventW(NULL, TRUE, FALSE, NULL)))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto cleanup;
    }

    if (!standalone_mode)
    {
        status_handle = RegisterServiceCtrlHandlerExW(service_nameW, ctrl_handler, NULL);
        if (!status_handle)
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            ERR("RegisterServiceCtrlHandlerExW failed: %#lx\n", hr);
            goto cleanup;
        }
        update_service_status(SERVICE_START_PENDING, 0, 1, 30000, NO_ERROR);
    }

    if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, ti_running_keyW, 0, NULL, REG_OPTION_VOLATILE,
                         KEY_ALL_ACCESS, NULL, &ti_key, &disp))
    {
        if (disp == REG_OPENED_EXISTING_KEY)
            WARN("TiRunning key already existed; previous TrustedInstaller run ended uncleanly\n");
        RegCloseKey(ti_key);
    }

    reboot_in_progress = registry_subkey_exists(HKEY_LOCAL_MACHINE, cbs_base_keyW, L"RebootInProgress");
    reboot_pending = registry_subkey_exists(HKEY_LOCAL_MACHINE, cbs_base_keyW, L"RebootPending");
    idle_timeout_ms = determine_idle_timeout_ms(reboot_in_progress);
    TRACE("reboot_in_progress=%d reboot_pending=%d idle_timeout_ms=%lu\n",
          reboot_in_progress, reboot_pending, idle_timeout_ms);

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr))
    {
        ERR("CoInitializeEx failed: %#lx\n", hr);
        goto cleanup;
    }
    com_initialized = TRUE;

    hr = CoInitializeSecurity(NULL, -1, NULL, NULL,
                              RPC_C_AUTHN_LEVEL_PKT_INTEGRITY,
                              RPC_C_IMP_LEVEL_IDENTIFY,
                              NULL, EOAC_DYNAMIC_CLOAKING, NULL);
    if (FAILED(hr) && hr != RPC_E_TOO_LATE)
    {
        WARN("CoInitializeSecurity returned %#lx, continuing\n", hr);
        hr = S_OK;
    }
    else hr = S_OK;

    cbscore_mod = load_cbscore_module();
    if (cbscore_mod)
    {
        pCbsCoreInitialize = (pfn_CbsCoreInitialize)GetProcAddress(cbscore_mod, "CbsCoreInitialize");
        pCbsCoreFinalize = (pfn_CbsCoreFinalize)GetProcAddress(cbscore_mod, "CbsCoreFinalize");
        pCbsCoreSetState = (pfn_CbsCoreSetState)GetProcAddress(cbscore_mod, "CbsCoreSetState");

        if (pCbsCoreInitialize && SUCCEEDED(CoGetMalloc(MEMCTX_TASK, &malloc_iface)))
        {
            hr = pCbsCoreInitialize(malloc_iface,
                                    ti_lock_process,
                                    ti_unlock_process,
                                    ti_instance_created,
                                    ti_instance_destroyed,
                                    NULL,
                                    ti_require_shutdown_processing,
                                    &cbs_factory);
            if (SUCCEEDED(hr) && cbs_factory)
            {
                cbs_initialized = TRUE;
                if (pCbsCoreSetState)
                    pCbsCoreSetState(8, 0); /* online servicing mode */

                hr = CoRegisterClassObject(&CLSID_CbsSession, (IUnknown *)cbs_factory,
                                           CLSCTX_LOCAL_SERVER,
                                           REGCLS_MULTIPLEUSE | REGCLS_SUSPENDED,
                                           &reg_cookie);
                if (FAILED(hr))
                {
                    ERR("CoRegisterClassObject(CLSID_CbsSession) failed: %#lx\n", hr);
                    goto cleanup;
                }

                CoRegisterClassObject(&CLSID_CbsRetrySession, (IUnknown *)cbs_factory,
                                      CLSCTX_LOCAL_SERVER,
                                      REGCLS_MULTIPLEUSE | REGCLS_SUSPENDED,
                                      &retry_cookie);

                hr = CoResumeClassObjects();
                if (FAILED(hr))
                {
                    ERR("CoResumeClassObjects failed: %#lx\n", hr);
                    goto cleanup;
                }
            }
            else
            {
                WARN("CbsCoreInitialize failed: %#lx\n", hr);
                hr = S_OK;
            }
        }
    }
    else
    {
        WARN("CbsCore.dll not available; running service host without CBS COM classes\n");
    }

    update_service_status(SERVICE_RUNNING,
                          SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_POWEREVENT |
                          SERVICE_ACCEPT_PRESHUTDOWN | SERVICE_ACCEPT_SHUTDOWN,
                          0, 0, NO_ERROR);

    remaining_ms = idle_timeout_ms;
    for (;;)
    {
        DWORD tick = remaining_ms < 1000 ? remaining_ms : 1000;
        DWORD start_tick = GetTickCount();
        DWORD wait_res = WaitForSingleObject(stop_event, tick);

        if (wait_res == WAIT_OBJECT_0)
            break;

        if (InterlockedCompareExchange(&active_instances, 0, 0) > 0 ||
            InterlockedCompareExchange(&process_locks, 0, 0) > 0 ||
            InterlockedExchange(&activity_ping, 0) != 0)
        {
            remaining_ms = idle_timeout_ms;
        }
        else
        {
            DWORD elapsed = GetTickCount() - start_tick;
            if (elapsed == 0) elapsed = tick;
            if (elapsed >= remaining_ms)
            {
                TRACE("Idle timeout reached with zero active CBS sessions; auto-stopping\n");
                break;
            }
            remaining_ms -= elapsed;
        }
    }

    hr = S_OK;

cleanup:
    update_service_status(SERVICE_STOP_PENDING, 0, 1, 30000, NO_ERROR);

    if (com_initialized)
        CoSuspendClassObjects();

    if (retry_cookie)
        CoRevokeClassObject(retry_cookie);
    if (reg_cookie)
        CoRevokeClassObject(reg_cookie);

    if (cbs_factory)
        IClassFactory_Release(cbs_factory);
    if (cbs_initialized && pCbsCoreFinalize)
        pCbsCoreFinalize();
    if (malloc_iface)
        IMalloc_Release(malloc_iface);
    if (cbscore_mod)
        FreeLibrary(cbscore_mod);

    if (com_initialized)
        CoUninitialize();

    RegDeleteKeyW(HKEY_LOCAL_MACHINE, ti_running_keyW);

    EnterCriticalSection(&status_cs);
    if (stop_event)
    {
        HANDLE ev = stop_event;
        stop_event = NULL;
        CloseHandle(ev);
    }
    LeaveCriticalSection(&status_cs);

    update_service_status(SERVICE_STOPPED, 0, 0, 0,
                          SUCCEEDED(hr) ? NO_ERROR : (hr & 0xFFFF));

    EnterCriticalSection(&status_cs);
    status_handle = NULL;
    LeaveCriticalSection(&status_cs);
}

int __cdecl wmain(int argc, WCHAR *argv[])
{
    static const SERVICE_TABLE_ENTRYW service_table[] =
    {
        { service_nameW, service_main },
        { NULL, NULL }
    };

    TRACE("argc=%d arg1=%s\n", argc, argc > 1 ? debugstr_w(argv[1]) : "(null)");

    if (argc > 1 && (!wcscmp(argv[1], L"-standalone") || !wcscmp(argv[1], L"-Embedding")))
    {
        int i;
        standalone_mode = TRUE;
        for (i = 2; i < argc; i++)
        {
            if (!wcsncmp(argv[i], L"-timeout:", 9))
                standalone_timeout_override = wcstoul(argv[i] + 9, NULL, 10);
        }
        service_main(argc, argv);
        return 0;
    }

    if (!StartServiceCtrlDispatcherW(service_table))
    {
        DWORD err = GetLastError();
        WARN("StartServiceCtrlDispatcherW failed: %lu\n", err);
        return err;
    }

    return 0;
}
