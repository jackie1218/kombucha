/*
 * Component-Based Servicing Core Engine (CbsCore.dll) - Entry Points & Exports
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

#include <initguid.h>
#include "cbscore_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(cbscore);

CRITICAL_SECTION cbs_global_cs;
IMalloc *cbs_global_malloc;
ICbsSession *cbs_active_offline_session;
LONG cbs_executing_count;

static void (WINAPI *host_lock_process)(void);
static void (WINAPI *host_unlock_process)(void);
static void (WINAPI *host_instance_created)(void);
static void (WINAPI *host_instance_destroyed)(void);
static void (WINAPI *host_require_shutdown_processing)(void);

static const struct cbs_feature_def builtin_features[] =
{
    { L"NetFx3",                  NULL,               L"Microsoft .NET Framework 3.5.1",      L"Microsoft .NET Framework 3.5.1 (includes .NET 2.0 and 3.0)", CbsStateStaged },
    { L"NetFx4-AdvSrvs",          NULL,               L".NET Framework 4.8 Advanced Services", L".NET Framework 4.8 Advanced Services",                       CbsStateStaged },
    { L"NetFx4",                  NULL,               L".NET Framework 4.8",                  L"Microsoft .NET Framework 4.8",                               CbsStateStaged },
    { L"NetFx4Extended-ASPNET45", L"NetFx4-AdvSrvs",  L"ASP.NET 4.8",                         L"Enables ASP.NET 4.8 features",                               CbsStateStaged },
    { L"WCF-Services45",          L"NetFx4-AdvSrvs",  L"WCF Services",                        L"Windows Communication Foundation Services",                    CbsStateStaged },
    { L"WCF-HTTP-Activation45",   L"WCF-Services45",  L"HTTP Activation",                     L"WCF HTTP Activation",                                        CbsStateStaged },
    { L"WCF-TCP-Activation45",    L"WCF-Services45",  L"TCP Activation",                      L"WCF TCP Activation",                                         CbsStateStaged },
    { L"WCF-Pipe-Activation45",   L"WCF-Services45",  L"Named Pipe Activation",               L"WCF Named Pipe Activation",                                  CbsStateStaged },
    { L"WCF-MSMQ-Activation45",   L"WCF-Services45",  L"Message Queuing (MSMQ) Activation",   L"WCF MSMQ Activation",                                        CbsStateStaged },
    { L"WCF-TCP-PortSharing45",   L"WCF-Services45",  L"TCP Port Sharing",                    L"WCF TCP Port Sharing",                                       CbsStateStaged },
};

const struct cbs_feature_def *cbs_get_builtin_features(UINT *count)
{
    if (count) *count = ARRAY_SIZE(builtin_features);
    return builtin_features;
}

const struct cbs_feature_def *cbs_find_builtin_feature(const WCHAR *name)
{
    UINT i;
    if (!name) return NULL;
    for (i = 0; i < ARRAY_SIZE(builtin_features); i++)
    {
        if (!wcsicmp(builtin_features[i].name, name))
            return &builtin_features[i];
    }
    return NULL;
}

WCHAR *cbs_get_foundation_identity(void)
{
    HKEY hroot;
    WCHAR subkey[260];
    DWORD idx = 0;

    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_READ, &hroot))
    {
        for (;;)
        {
            DWORD len = ARRAY_SIZE(subkey);
            LONG r = RegEnumKeyExW(hroot, idx++, subkey, &len, NULL, NULL, NULL, NULL);
            if (r == ERROR_NO_MORE_ITEMS) break;
            if (r != ERROR_SUCCESS) continue;
            if (!wcsnicmp(subkey, L"Microsoft-Windows-Foundation-Package~", 37))
            {
                RegCloseKey(hroot);
                return wcsdup(subkey);
            }
        }
        RegCloseKey(hroot);
    }

#ifdef __x86_64__
    return wcsdup(L"Microsoft-Windows-Foundation-Package~31bf3856ad364e35~amd64~~10.0.19045.1");
#else
    return wcsdup(L"Microsoft-Windows-Foundation-Package~31bf3856ad364e35~x86~~10.0.19045.1");
#endif
}

void cbs_host_lock_process(void)
{
    void (WINAPI *fn)(void);
    EnterCriticalSection(&cbs_global_cs);
    fn = host_lock_process;
    LeaveCriticalSection(&cbs_global_cs);
    if (fn) fn();
}

void cbs_host_unlock_process(void)
{
    void (WINAPI *fn)(void);
    EnterCriticalSection(&cbs_global_cs);
    fn = host_unlock_process;
    LeaveCriticalSection(&cbs_global_cs);
    if (fn) fn();
}

void cbs_host_instance_created(void)
{
    void (WINAPI *fn)(void);
    EnterCriticalSection(&cbs_global_cs);
    fn = host_instance_created;
    LeaveCriticalSection(&cbs_global_cs);
    if (fn) fn();
}

void cbs_host_instance_destroyed(void)
{
    void (WINAPI *fn)(void);
    EnterCriticalSection(&cbs_global_cs);
    fn = host_instance_destroyed;
    LeaveCriticalSection(&cbs_global_cs);
    if (fn) fn();
}

void cbs_host_require_shutdown_processing(void)
{
    void (WINAPI *fn)(void);
    EnterCriticalSection(&cbs_global_cs);
    fn = host_require_shutdown_processing;
    LeaveCriticalSection(&cbs_global_cs);
    if (fn) fn();
}

LPWSTR cbs_alloc_strn(const WCHAR *src, SIZE_T len)
{
    SIZE_T bytes;
    IMalloc *m;
    LPWSTR dst;

    if (len >= (SIZE_MAX / sizeof(WCHAR)) - 1) return NULL;
    bytes = (len + 1) * sizeof(WCHAR);

    EnterCriticalSection(&cbs_global_cs);
    m = cbs_global_malloc;
    if (m) IMalloc_AddRef(m);
    LeaveCriticalSection(&cbs_global_cs);

    if (m)
    {
        dst = IMalloc_Alloc(m, bytes);
        IMalloc_Release(m);
    }
    else
    {
        dst = CoTaskMemAlloc(bytes);
    }
    if (!dst) return NULL;
    if (len && src) memcpy(dst, src, len * sizeof(WCHAR));
    dst[len] = 0;
    return dst;
}

LPWSTR cbs_alloc_str(const WCHAR *src)
{
    return cbs_alloc_strn(src ? src : L"", src ? wcslen(src) : 0);
}

void cbs_free_str(void *ptr)
{
    IMalloc *m;

    if (!ptr) return;
    EnterCriticalSection(&cbs_global_cs);
    m = cbs_global_malloc;
    if (m) IMalloc_AddRef(m);
    LeaveCriticalSection(&cbs_global_cs);

    if (m)
    {
        IMalloc_Free(m, ptr);
        IMalloc_Release(m);
    }
    else
    {
        CoTaskMemFree(ptr);
    }
}

CbsInstallState cbs_state_to_install_state(CbsState state)
{
    switch (state)
    {
    case CbsStatePermanentInvalid:   return CbsInvalidStatePermanent;
    case CbsStateInstalledInvalid:   return CbsInvalidStateInstalled;
    case CbsStateStagedInvalid:      return CbsInvalidStateStaged;
    case CbsStateResolvedInvalid:    return CbsInvalidStateResolved;
    case CbsStateAbsent:             return CbsInstallStateAbsent;
    case CbsStateUninstallPending:   return CbsInstallStateUninstallRequested;
    case CbsStateResolving:          return CbsInstallStateResolving;
    case CbsStateResolved:           return CbsInstallStateResolved;
    case CbsStateStaging:            return CbsInstallStateStaging;
    case CbsStateStaged:             return CbsInstallStateStaged;
    case CbsStateSuperseded:         return CbsInstallStateSuperseded;
    case CbsStateInstallPending:     return CbsInstallStateInstallRequested;
    case CbsStatePartiallyInstalled: return CbsInstallStatePartiallyInstalled;
    case CbsStateInstalled:          return CbsInstallStateInstalled;
    case CbsStatePermanent:          return CbsInstallStatePermanent;
    case CbsStateDefault:            return CbsInstallStateDefault;
    case CbsStateCanceled:           return CbsInstallStateCancel;
    default:                         return CbsInstallStateAbsent;
    }
}

CbsState cbs_install_state_to_state(CbsInstallState state)
{
    switch (state)
    {
    case CbsInvalidStatePermanent:          return CbsStatePermanentInvalid;
    case CbsInvalidStateInstalled:          return CbsStateInstalledInvalid;
    case CbsInvalidStateStaged:             return CbsStateStagedInvalid;
    case CbsInvalidStateResolved:           return CbsStateResolvedInvalid;
    case CbsInstallStateAbsent:             return CbsStateAbsent;
    case CbsInstallStateResolving:          return CbsStateResolving;
    case CbsInstallStateResolved:           return CbsStateResolved;
    case CbsInstallStateStaging:            return CbsStateStaging;
    case CbsInstallStateStaged:             return CbsStateStaged;
    case CbsInstallStateUninstallRequested: return CbsStateUninstallPending;
    case CbsInstallStateInstallRequested:   return CbsStateInstallPending;
    case CbsInstallStateInstalled:          return CbsStateInstalled;
    case CbsInstallStatePermanent:          return CbsStatePermanent;
    case CbsInstallStateSuperseded:         return CbsStateSuperseded;
    case CbsInstallStatePartiallyInstalled: return CbsStatePartiallyInstalled;
    case CbsInstallStateDefault:            return CbsStateDefault;
    case CbsInstallStateCancel:             return CbsStateCanceled;
    default:                                return CbsStateAbsent;
    }
}

HRESULT WINAPI CbsCoreInitialize(
    IMalloc *pMalloc,
    void (WINAPI *pfnLockProcess)(void),
    void (WINAPI *pfnUnlockProcess)(void),
    void (WINAPI *pfnInstanceCreated)(void),
    void (WINAPI *pfnInstanceDestroyed)(void),
    void (WINAPI *pfnReservedOptional)(void),
    void (WINAPI *pfnRequireShutdownProcessing)(void),
    IClassFactory **ppClassFactory)
{
    IMalloc *old_malloc;
    HRESULT hr;

    TRACE("(%p, %p, %p, %p, %p, %p, %p, %p)\n", pMalloc, pfnLockProcess, pfnUnlockProcess,
          pfnInstanceCreated, pfnInstanceDestroyed, pfnReservedOptional,
          pfnRequireShutdownProcessing, ppClassFactory);

    if (!pMalloc || !pfnLockProcess || !pfnUnlockProcess || !pfnInstanceCreated ||
        !pfnInstanceDestroyed || !pfnRequireShutdownProcessing || !ppClassFactory)
        return E_POINTER;

    *ppClassFactory = NULL;

    hr = cbs_class_factory_create(ppClassFactory);
    if (FAILED(hr)) return hr;

    IMalloc_AddRef(pMalloc);
    EnterCriticalSection(&cbs_global_cs);
    old_malloc = cbs_global_malloc;
    cbs_global_malloc = pMalloc;
    host_lock_process = pfnLockProcess;
    host_unlock_process = pfnUnlockProcess;
    host_instance_created = pfnInstanceCreated;
    host_instance_destroyed = pfnInstanceDestroyed;
    host_require_shutdown_processing = pfnRequireShutdownProcessing;
    LeaveCriticalSection(&cbs_global_cs);

    if (old_malloc) IMalloc_Release(old_malloc);
    return S_OK;
}

HRESULT WINAPI CbsCoreFinalize(void)
{
    IMalloc *old_malloc;

    TRACE("()\n");

    EnterCriticalSection(&cbs_global_cs);
    old_malloc = cbs_global_malloc;
    cbs_global_malloc = NULL;
    host_lock_process = NULL;
    host_unlock_process = NULL;
    host_instance_created = NULL;
    host_instance_destroyed = NULL;
    host_require_shutdown_processing = NULL;
    cbs_active_offline_session = NULL;
    LeaveCriticalSection(&cbs_global_cs);

    if (old_malloc) IMalloc_Release(old_malloc);
    return S_OK;
}

HRESULT WINAPI CbsCoreSetState(int state, ULONG_PTR value)
{
    TRACE("(%d, %#Ix)\n", state, value);

    switch (state)
    {
    case 0:
    case 1:
    case 3:
    case 4:
    case 5:
    case 6:
    case 9:
        if (!value) return E_INVALIDARG;
        return S_OK;
    case 7:
        return S_OK;
    case 8:
        TRACE("online servicing mode enabled\n");
        return S_OK;
    case 10:
        TRACE("behavior flags set to %#x\n", (UINT32)value);
        return S_OK;
    default:
        return E_INVALIDARG;
    }
}

HRESULT WINAPI CbsCoreGetActiveOfflineSession(ICbsSession **ppSession)
{
    TRACE("(%p)\n", ppSession);

    if (!ppSession) return E_POINTER;
    *ppSession = NULL;

    EnterCriticalSection(&cbs_global_cs);
    if (!cbs_active_offline_session || !cbs_session_try_addref(cbs_active_offline_session))
    {
        LeaveCriticalSection(&cbs_global_cs);
        return E_UNEXPECTED;
    }
    *ppSession = cbs_active_offline_session;
    LeaveCriticalSection(&cbs_global_cs);
    return S_OK;
}

BOOL WINAPI CbsCoreIsExecutionEngineIdle(void)
{
    return InterlockedCompareExchange(&cbs_executing_count, 0, 0) == 0;
}

HRESULT WINAPI CbsCoreLoadComponentStore(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CbsCoreEnsureNoStartupProcessing(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
    return S_OK;
}

HRESULT WINAPI CbsCoreFinalizeShutdownProcessing(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CbsCorePrepareShutdownProcessing(void *ctx, DWORD flags)
{
    TRACE("(%p, %#lx)\n", ctx, flags);
    return S_OK;
}

HRESULT WINAPI CbsCoreServiceIdleProcessing(DWORD flags, DWORD *pdwResult)
{
    TRACE("(%#lx, %p)\n", flags, pdwResult);
    if (pdwResult) *pdwResult = 0;
    return S_OK;
}

HRESULT WINAPI CbsCoreShutdownProcessing(void *ctx, DWORD flags)
{
    TRACE("(%p, %#lx)\n", ctx, flags);
    return S_OK;
}

HRESULT WINAPI CbsCreateSessionNotify(void *ctx, DWORD flags, void *reserved, void **ppNotify)
{
    TRACE("(%p, %#lx, %p, %p)\n", ctx, flags, reserved, ppNotify);
    if (ppNotify) *ppNotify = NULL;
    return S_OK;
}

HRESULT WINAPI CbsCreateSessionNotifyFinalize(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CbsCreateSessionNotifyInitialize(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CbsCoreStartupProcessing(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
    return S_OK;
}

HRESULT WINAPI CbsCoreStartupProcessingEx(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
    return S_OK;
}

HRESULT WINAPI CbsCoreStopIdleProcessing(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CbsCoreNotifyAllowingUserLogin(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CbsCoreSetCustomLogging(void *pLogCallback)
{
    TRACE("(%p)\n", pLogCallback);
    return S_OK;
}

HRESULT WINAPI CreateCbsRegBackupHelper(void **ppHelper)
{
    TRACE("(%p)\n", ppHelper);
    if (!ppHelper) return E_INVALIDARG;
    *ppHelper = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SetRebootInProgressFlag(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI SetTestMode(DWORD mode)
{
    TRACE("(%#lx)\n", mode);
    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        InitializeCriticalSection(&cbs_global_cs);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
            DeleteCriticalSection(&cbs_global_cs);
        break;
    }
    return TRUE;
}
