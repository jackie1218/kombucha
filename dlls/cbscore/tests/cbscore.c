/*
 * Conformance tests for Component-Based Servicing (CbsCore.dll & CbsApi.dll)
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

#include <stdarg.h>
#include <stdio.h>
#include <windows.h>
#include <winsvc.h>
#include <objbase.h>
#include <initguid.h>

#include "wine/test.h"
#include "cbsapi.h"

struct test_ui_handler
{
    ICbsUIHandler ICbsUIHandler_iface;
    LONG ref;
    BOOL cancel_on_progress;
    LONG initiate_calls;
    LONG progress_calls;
    LONG terminate_calls;
};

static inline struct test_ui_handler *impl_from_ICbsUIHandler(ICbsUIHandler *iface)
{
    return CONTAINING_RECORD(iface, struct test_ui_handler, ICbsUIHandler_iface);
}

static HRESULT WINAPI test_ui_QueryInterface(ICbsUIHandler *iface, REFIID riid, void **ppv)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICbsUIHandler))
    {
        *ppv = iface;
        ICbsUIHandler_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_ui_AddRef(ICbsUIHandler *iface)
{
    return InterlockedIncrement(&impl_from_ICbsUIHandler(iface)->ref);
}

static ULONG WINAPI test_ui_Release(ICbsUIHandler *iface)
{
    return InterlockedDecrement(&impl_from_ICbsUIHandler(iface)->ref);
}

static HRESULT WINAPI test_ui_Initiate(ICbsUIHandler *iface, IEnumCbsUpdate *list, INT *inst)
{
    InterlockedIncrement(&impl_from_ICbsUIHandler(iface)->initiate_calls);
    if (inst) *inst = 0;
    return S_OK;
}

static HRESULT WINAPI test_ui_Terminate(ICbsUIHandler *iface)
{
    InterlockedIncrement(&impl_from_ICbsUIHandler(iface)->terminate_calls);
    return S_OK;
}

static HRESULT WINAPI test_ui_Error(ICbsUIHandler *iface, HRESULT hr, LPCWSTR action, INT *inst)
{
    if (inst) *inst = 0;
    return S_OK;
}

static HRESULT WINAPI test_ui_ResolveSource(ICbsUIHandler *iface, LPCWSTR pkg, ICbsIdentity *id,
                                            LPCWSTR src, LPWSTR *new_src, INT *inst)
{
    if (new_src) *new_src = NULL;
    if (inst) *inst = 0;
    return S_OK;
}

static HRESULT WINAPI test_ui_Progress(ICbsUIHandler *iface, CbsInstallState st, UINT cur, UINT tot, INT *inst)
{
    struct test_ui_handler *This = impl_from_ICbsUIHandler(iface);
    InterlockedIncrement(&This->progress_calls);
    if (inst) *inst = This->cancel_on_progress ? 1 : 0;
    return S_OK;
}

static const ICbsUIHandlerVtbl test_ui_vtbl =
{
    test_ui_QueryInterface,
    test_ui_AddRef,
    test_ui_Release,
    test_ui_Initiate,
    test_ui_Terminate,
    test_ui_Error,
    test_ui_ResolveSource,
    test_ui_Progress,
};

static void stop_trustedinstaller(void)
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    SC_HANDLE svc;
    SERVICE_STATUS st;
    SERVICE_STATUS_PROCESS ssp;
    DWORD needed = 0, i;

    if (!scm) return;
    svc = OpenServiceW(scm, L"TrustedInstaller", SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (svc)
    {
        ControlService(svc, SERVICE_CONTROL_STOP, &st);
        for (i = 0; i < 40; i++)
        {
            if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, (BYTE *)&ssp, sizeof(ssp), &needed) &&
                ssp.dwCurrentState == SERVICE_STOPPED)
                break;
            Sleep(100);
        }
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
}

static DWORD get_trustedinstaller_state(void)
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    SC_HANDLE svc;
    SERVICE_STATUS_PROCESS ssp = { 0 };
    DWORD needed = 0;

    if (!scm) return 0;
    svc = OpenServiceW(scm, L"TrustedInstaller", SERVICE_QUERY_STATUS);
    if (svc)
    {
        QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, (BYTE *)&ssp, sizeof(ssp), &needed);
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return ssp.dwCurrentState;
}

static void test_com_localservice_and_session(void)
{
    ICbsSession *sess = NULL;
    ICbsSession7 *sess7 = NULL;
    ICbsSession8 *sess8 = NULL;
    ICbsSession9 *sess9 = NULL;
    ICbsSession10 *sess10 = NULL;
    LPWSTR sid = NULL, prop_val = NULL;
    UINT phase = 0;
    CbsSessionState sstate = 0;
    BOOL completed = FALSE;
    HRESULT st_hr = S_OK, hr;
    unsigned int hi = 0, lo = 0;

    /* Stop TrustedInstaller first to verify COM LocalService auto-start */
    stop_trustedinstaller();
    ok(get_trustedinstaller_state() == SERVICE_STOPPED, "expected TrustedInstaller stopped before activation\n");

    hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER, &IID_ICbsSession, (void **)&sess);
    ok(hr == S_OK, "CoCreateInstance(CLSID_CbsSession) failed: %#lx\n", hr);
    if (FAILED(hr)) return;

    ok(get_trustedinstaller_state() == SERVICE_RUNNING, "expected TrustedInstaller auto-started to SERVICE_RUNNING\n");

    hr = ICbsSession_QueryInterface(sess, &IID_ICbsSession7, (void **)&sess7);
    ok(hr == S_OK && sess7 != NULL, "QI(ICbsSession7) failed: %#lx\n", hr);
    hr = ICbsSession_QueryInterface(sess, &IID_ICbsSession8, (void **)&sess8);
    ok(hr == S_OK && sess8 != NULL, "QI(ICbsSession8) failed: %#lx\n", hr);
    hr = ICbsSession_QueryInterface(sess, &IID_ICbsSession9, (void **)&sess9);
    ok(hr == S_OK && sess9 != NULL, "QI(ICbsSession9) failed: %#lx\n", hr);
    hr = ICbsSession_QueryInterface(sess, &IID_ICbsSession10, (void **)&sess10);
    ok(hr == S_OK && sess10 != NULL, "QI(ICbsSession10) failed: %#lx\n", hr);

    /* Uninitialized calls */
    hr = ICbsSession7_GetSessionId(sess7, &sid);
    ok(hr == CBS_E_NOT_INITIALIZED, "GetSessionId before Init got %#lx\n", hr);

    /* Invalid Initialize parameters */
    hr = ICbsSession9_InitializeEx(sess9, 0x3000, L"WineTest", NULL, NULL, NULL);
    ok(hr == E_INVALIDARG, "conflicting compression bits got %#lx\n", hr);

    hr = ICbsSession_Initialize(sess, 0, L"WineTest", L"C:\\", NULL);
    ok(hr == E_INVALIDARG, "boot drive without win dir got %#lx\n", hr);

    /* Valid Initialize + double Initialize rejection */
    hr = ICbsSession_Initialize(sess, 0, L"WineTest", NULL, NULL);
    ok(hr == S_OK, "Initialize failed: %#lx\n", hr);

    hr = ICbsSession_Initialize(sess, 0, L"WineTest", NULL, NULL);
    ok(hr == CBS_E_ALREADY_INITIALIZED, "second Initialize got %#lx\n", hr);

    /* Session ID format "%u_%u" */
    hr = ICbsSession7_GetSessionId(sess7, &sid);
    ok(hr == S_OK && sid != NULL, "GetSessionId failed: %#lx\n", hr);
    if (sid)
    {
        ok(swscanf(sid, L"%u_%u", &hi, &lo) == 2 && hi != 0 && lo != 0, "unexpected session id %s\n", wine_dbgstr_w(sid));
        CoTaskMemFree(sid);
    }

    /* AddPhaseBreak returns E_NOTIMPL */
    hr = ICbsSession7_AddPhaseBreak(sess7);
    ok(hr == E_NOTIMPL, "AddPhaseBreak got %#lx\n", hr);

    /* GetStatus NULL pointer checks */
    hr = ICbsSession7_GetStatus(sess7, NULL, &sstate, &completed, &st_hr);
    ok(hr == E_POINTER, "GetStatus(NULL,...) got %#lx\n", hr);
    hr = ICbsSession7_GetStatus(sess7, &phase, NULL, &completed, &st_hr);
    ok(hr == E_POINTER, "GetStatus(...,NULL,...) got %#lx\n", hr);
    hr = ICbsSession7_GetStatus(sess7, &phase, &sstate, NULL, &st_hr);
    ok(hr == E_POINTER, "GetStatus(...,NULL,hr) got %#lx\n", hr);
    hr = ICbsSession7_GetStatus(sess7, &phase, &sstate, &completed, NULL);
    ok(hr == E_POINTER, "GetStatus(...,NULL) got %#lx\n", hr);

    hr = ICbsSession7_GetStatus(sess7, &phase, &sstate, &completed, &st_hr);
    ok(hr == S_OK && phase == 0 && sstate == CbsSessionStateReady && !completed && st_hr == S_OK,
       "GetStatus got hr=%#lx phase=%u state=%#x completed=%d st_hr=%#lx\n", hr, phase, sstate, completed, st_hr);

    /* GetProperty / SetProperty / PerformOperation validation */
    hr = ICbsSession7_GetProperty(sess7, 0, &prop_val);
    ok(hr == E_INVALIDARG, "GetProperty(0) got %#lx\n", hr);
    hr = ICbsSession7_GetProperty(sess7, CbsSessionPropertyRebootRequired, &prop_val);
    ok(hr == S_OK && prop_val && !wcscmp(prop_val, L"false"), "GetProperty(RebootRequired) got %#lx %s\n", hr, wine_dbgstr_w(prop_val));
    CoTaskMemFree(prop_val);
    hr = ICbsSession10_PerformOperation(sess10, 0, 0);
    ok(hr == E_INVALIDARG, "PerformOperation(0) got %#lx\n", hr);
    hr = ICbsSession10_PerformOperation(sess10, 0, 14);
    ok(hr == E_INVALIDARG, "PerformOperation(14) got %#lx\n", hr);
    hr = ICbsSession10_PerformOperation(sess10, 0, CbsOperationTypeAnalyzeStore);
    ok(hr == S_OK, "PerformOperation(AnalyzeStore) got %#lx\n", hr);
    hr = ICbsSession10_PerformOperation(sess10, 0, CbsOperationTypeCheckHealth);
    ok(hr == E_INVALIDARG, "second PerformOperation got %#lx\n", hr);

    ICbsSession10_Release(sess10);
    ICbsSession9_Release(sess9);
    ICbsSession8_Release(sess8);
    ICbsSession7_Release(sess7);
    ICbsSession_Release(sess);
}

static void test_identity(void)
{
    ICbsSession *sess = NULL;
    ICbsIdentity *id1 = NULL, *id2 = NULL;
    BOOL is_null = FALSE, is_eq = TRUE;
    LPWSTR str = NULL;
    HRESULT hr;

    hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER, &IID_ICbsSession, (void **)&sess);
    ok(hr == S_OK, "CoCreateInstance failed: %#lx\n", hr);
    if (FAILED(hr)) return;
    hr = ICbsSession_Initialize(sess, 0, L"WineIdentityTest", NULL, NULL);
    ok(hr == S_OK, "Initialize failed: %#lx\n", hr);

    hr = ICbsSession_CreateCbsIdentity(sess, &id1);
    ok(hr == S_OK && id1 != NULL, "CreateCbsIdentity failed: %#lx\n", hr);
    hr = ICbsSession_CreateCbsIdentity(sess, &id2);
    ok(hr == S_OK && id2 != NULL, "CreateCbsIdentity 2 failed: %#lx\n", hr);

    hr = ICbsIdentity_IsNull(id1, &is_null);
    ok(hr == S_OK && is_null, "fresh identity IsNull got %#lx %d\n", hr, is_null);
    hr = ICbsIdentity_SaveAsStringId(id1, &str);
    ok(hr == S_OK && str && !wcscmp(str, L""), "fresh SaveAsStringId got %#lx %s\n", hr, wine_dbgstr_w(str));
    CoTaskMemFree(str);

    /* Validation */
    hr = ICbsIdentity_LoadFromAttributes(id1, NULL, NULL, NULL, NULL, NULL);
    ok(hr == E_POINTER, "LoadFromAttributes(NULL) got %#lx\n", hr);
    hr = ICbsIdentity_LoadFromAttributes(id1, L"", NULL, NULL, NULL, NULL);
    ok(hr == E_INVALIDARG, "LoadFromAttributes(empty) got %#lx\n", hr);
    hr = ICbsIdentity_LoadFromAttributes(id1, L"Bad~Name", NULL, NULL, NULL, NULL);
    ok(hr == E_INVALIDARG, "LoadFromAttributes(Bad~Name) got %#lx\n", hr);

    /* 5-part round-trip & case-insensitive equality */
    hr = ICbsIdentity_LoadFromAttributes(id1, L"Pkg", L"31bf3856ad364e35", L"amd64", L"", L"10.0.0.1");
    ok(hr == S_OK, "LoadFromAttributes failed: %#lx\n", hr);
    hr = ICbsIdentity_IsNull(id1, &is_null);
    ok(hr == S_OK && !is_null, "IsNull after load got %#lx %d\n", hr, is_null);
    hr = ICbsIdentity_SaveAsStringId(id1, &str);
    ok(hr == S_OK && str && !wcscmp(str, L"Pkg~31bf3856ad364e35~amd64~~10.0.0.1"),
       "SaveAsStringId got %s\n", wine_dbgstr_w(str));
    CoTaskMemFree(str);

    hr = ICbsIdentity_LoadFromStringId(id2, L"PKG~31BF3856AD364E35~AMD64~~10.0.0.1");
    ok(hr == S_OK, "LoadFromStringId failed: %#lx\n", hr);
    hr = ICbsIdentity_IsEqual(id1, id2, &is_eq);
    ok(hr == S_OK && is_eq, "case-insensitive IsEqual got %#lx %d\n", hr, is_eq);

    /* Literal @Foundation */
    hr = ICbsIdentity_LoadFromStringId(id1, L"@Foundation");
    ok(hr == S_OK, "LoadFromStringId(@Foundation) failed: %#lx\n", hr);
    hr = ICbsIdentity_SaveAsStringId(id1, &str);
    ok(hr == S_OK && str && !wcscmp(str, L"@Foundation"), "got %s\n", wine_dbgstr_w(str));
    CoTaskMemFree(str);

    ICbsIdentity_Release(id2);
    ICbsIdentity_Release(id1);
    ICbsSession_Release(sess);
}

static void test_foundation_updates_and_ui_handler(void)
{
    ICbsSession *sess = NULL;
    ICbsSession8 *sess8 = NULL;
    ICbsIdentity *id = NULL;
    IUnknown *unk = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUpdate *upd = NULL;
    LPWSTR val = NULL;
    CbsInstallState cur = 0, intended = 0, req = 0;
    CbsRequiredAction req_action = CbsRequiredActionNone;
    struct test_ui_handler ui = { { &test_ui_vtbl }, 1, FALSE, 0, 0, 0 };
    HRESULT hr;

    /* Session 1: enable NetFx3 with UI handler */
    hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER, &IID_ICbsSession, (void **)&sess);
    ok(hr == S_OK, "CoCreateInstance failed: %#lx\n", hr);
    if (FAILED(hr)) return;

    hr = ICbsSession_Initialize(sess, 0, L"WineUpdateTest", NULL, NULL);
    ok(hr == S_OK, "Initialize failed: %#lx\n", hr);
    hr = ICbsSession_QueryInterface(sess, &IID_ICbsSession8, (void **)&sess8);
    ok(hr == S_OK, "QI(ICbsSession8) failed: %#lx\n", hr);
    hr = ICbsSession8_RegisterCbsUIHandler(sess8, &ui.ICbsUIHandler_iface);
    ok(hr == S_OK, "RegisterCbsUIHandler failed: %#lx\n", hr);

    hr = ICbsSession_CreateCbsIdentity(sess, &id);
    ok(hr == S_OK, "CreateCbsIdentity failed: %#lx\n", hr);
    hr = ICbsIdentity_LoadFromStringId(id, L"@Foundation");
    ok(hr == S_OK, "LoadFromStringId failed: %#lx\n", hr);
    hr = ICbsSession_OpenPackage(sess, 0, id, NULL, &unk);
    ok(hr == S_OK && unk != NULL, "OpenPackage(@Foundation) failed: %#lx\n", hr);
    ICbsIdentity_Release(id);

    hr = IUnknown_QueryInterface(unk, &IID_ICbsPackage, (void **)&pkg);
    IUnknown_Release(unk);
    ok(hr == S_OK && pkg != NULL, "QI(ICbsPackage) failed: %#lx\n", hr);

    /* Unknown feature -> CBS_E_UNKNOWN_UPDATE */
    hr = ICbsPackage_GetUpdate(pkg, L"NoSuchFeature_XYZ", &upd);
    ok(hr == CBS_E_UNKNOWN_UPDATE, "GetUpdate(unknown) got %#lx\n", hr);

    /* Valid feature NetFx3 */
    hr = ICbsPackage_GetUpdate(pkg, L"NetFx3", &upd);
    ok(hr == S_OK && upd != NULL, "GetUpdate(NetFx3) failed: %#lx\n", hr);

    hr = ICbsUpdate_GetProperty(upd, CbsUpdatePropertyName, &val);
    ok(hr == S_OK && val && !wcscmp(val, L"NetFx3"), "GetProperty(1) got %#lx %s\n", hr, wine_dbgstr_w(val));
    CoTaskMemFree(val);

    hr = ICbsUpdate_GetProperty(upd, 0, &val);
    ok(hr == E_INVALIDARG, "GetProperty(0) got %#lx\n", hr);
    hr = ICbsUpdate_GetProperty(upd, 8, &val);
    ok(hr == E_INVALIDARG, "GetProperty(8) got %#lx\n", hr);

    /* SetInstallState strict validation */
    hr = ICbsUpdate_SetInstallState(upd, 0, CbsInstallStateInstalled);
    ok(hr == CBS_E_INVALID_INSTALL_STATE, "SetInstallState(Installed=7) got %#lx\n", hr);
    hr = ICbsUpdate_SetInstallState(upd, 2, CbsInstallStateInstallRequested);
    ok(hr == E_INVALIDARG, "SetInstallState(opt=2) got %#lx\n", hr);

    hr = ICbsUpdate_SetInstallState(upd, 0, CbsInstallStateInstallRequested);
    ok(hr == S_OK, "SetInstallState(InstallRequested) failed: %#lx\n", hr);

    hr = ICbsSession_Finalize(sess, &req_action);
    ok(hr == S_OK, "Finalize failed: %#lx\n", hr);
    ok(ui.initiate_calls == 1, "expected 1 Initiate callback, got %ld\n", ui.initiate_calls);
    ok(ui.progress_calls >= 2, "expected >=2 Progress callbacks, got %ld\n", ui.progress_calls);
    ok(ui.terminate_calls == 1, "expected 1 Terminate callback, got %ld\n", ui.terminate_calls);

    ICbsUpdate_Release(upd);
    ICbsPackage_Release(pkg);
    ICbsSession8_Release(sess8);
    ICbsSession_Release(sess);

    /* Session 2: verify persistence across sessions + cancel test + revert to Staged */
    hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER, &IID_ICbsSession, (void **)&sess);
    ok(hr == S_OK, "CoCreateInstance 2 failed: %#lx\n", hr);
    hr = ICbsSession_Initialize(sess, 0, L"WineUpdateTest2", NULL, NULL);
    ok(hr == S_OK, "Initialize 2 failed: %#lx\n", hr);
    hr = ICbsSession_QueryInterface(sess, &IID_ICbsSession8, (void **)&sess8);
    ok(hr == S_OK, "QI(ICbsSession8) 2 failed: %#lx\n", hr);

    ui.cancel_on_progress = TRUE;
    ui.initiate_calls = ui.progress_calls = ui.terminate_calls = 0;
    ICbsSession8_RegisterCbsUIHandler(sess8, &ui.ICbsUIHandler_iface);

    ICbsSession_CreateCbsIdentity(sess, &id);
    ICbsIdentity_LoadFromStringId(id, L"@Foundation");
    ICbsSession_OpenPackage(sess, 0, id, NULL, &unk);
    ICbsIdentity_Release(id);
    IUnknown_QueryInterface(unk, &IID_ICbsPackage, (void **)&pkg);
    IUnknown_Release(unk);

    hr = ICbsPackage_GetUpdate(pkg, L"NetFx3", &upd);
    ok(hr == S_OK, "GetUpdate 2 failed: %#lx\n", hr);
    hr = ICbsUpdate_GetInstallState(upd, &cur, &intended, &req);
    ok(hr == S_OK && cur == CbsInstallStateInstalled, "expected NetFx3 Installed (7), got %d\n", cur);

    /* Attempt cancel during uninstall */
    hr = ICbsUpdate_SetInstallState(upd, 0, CbsInstallStateUninstallRequested);
    ok(hr == S_OK, "SetInstallState(Uninstall) failed: %#lx\n", hr);
    hr = ICbsSession_Finalize(sess, &req_action);
    ok(hr == CBS_E_CANCEL, "expected CBS_E_CANCEL, got %#lx\n", hr);
    ok(ui.terminate_calls == 1, "expected Terminate called on cancel\n");

    ICbsUpdate_Release(upd);
    ICbsPackage_Release(pkg);
    ICbsSession8_Release(sess8);
    ICbsSession_Release(sess);

    /* Session 3: verify cancel preserved Installed, then cleanly disable back to Staged */
    hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER, &IID_ICbsSession, (void **)&sess);
    ok(hr == S_OK, "CoCreateInstance 3 failed: %#lx\n", hr);
    ICbsSession_Initialize(sess, 0, L"WineUpdateTest3", NULL, NULL);
    ICbsSession_CreateCbsIdentity(sess, &id);
    ICbsIdentity_LoadFromStringId(id, L"@Foundation");
    ICbsSession_OpenPackage(sess, 0, id, NULL, &unk);
    ICbsIdentity_Release(id);
    IUnknown_QueryInterface(unk, &IID_ICbsPackage, (void **)&pkg);
    IUnknown_Release(unk);
    ICbsPackage_GetUpdate(pkg, L"NetFx3", &upd);
    ICbsUpdate_GetInstallState(upd, &cur, &intended, &req);
    ok(cur == CbsInstallStateInstalled, "expected NetFx3 still Installed after cancel, got %d\n", cur);
    ICbsUpdate_SetInstallState(upd, 0, CbsInstallStateUninstallRequested);
    hr = ICbsSession_Finalize(sess, &req_action);
    ok(hr == S_OK, "Finalize revert failed: %#lx\n", hr);
    ICbsUpdate_Release(upd);
    ICbsPackage_Release(pkg);
    ICbsSession_Release(sess);

    /* Session 4: verify NetFx3 back to Staged (4) */
    hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER, &IID_ICbsSession, (void **)&sess);
    ok(hr == S_OK, "CoCreateInstance 4 failed: %#lx\n", hr);
    ICbsSession_Initialize(sess, 0, L"WineUpdateTest4", NULL, NULL);
    ICbsSession_CreateCbsIdentity(sess, &id);
    ICbsIdentity_LoadFromStringId(id, L"@Foundation");
    ICbsSession_OpenPackage(sess, 0, id, NULL, &unk);
    ICbsIdentity_Release(id);
    IUnknown_QueryInterface(unk, &IID_ICbsPackage, (void **)&pkg);
    IUnknown_Release(unk);
    ICbsPackage_GetUpdate(pkg, L"NetFx3", &upd);
    ICbsUpdate_GetInstallState(upd, &cur, &intended, &req);
    ok(cur == CbsInstallStateStaged, "expected NetFx3 Staged (4) after disable, got %d\n", cur);
    ICbsUpdate_Release(upd);
    ICbsPackage_Release(pkg);
    ICbsSession_Release(sess);
}

static void WINAPI dummy_cb(void) {}

static void test_cbscore_c_exports(void)
{
    typedef HRESULT (WINAPI *pfn_init)(IMalloc *, void (WINAPI *)(void), void (WINAPI *)(void),
        void (WINAPI *)(void), void (WINAPI *)(void), void (WINAPI *)(void),
        void (WINAPI *)(void), IClassFactory **);
    typedef HRESULT (WINAPI *pfn_fin)(void);
    typedef HRESULT (WINAPI *pfn_set)(int, ULONG_PTR);
    typedef BOOL (WINAPI *pfn_idle)(void);
    typedef HRESULT (WINAPI *pfn_offline)(ICbsSession **);

    HMODULE mod;
    pfn_init pInit;
    pfn_fin pFin;
    pfn_set pSet;
    pfn_idle pIdle;
    pfn_offline pOffline;
    IMalloc *mal = NULL;
    IClassFactory *cf = NULL;
    ICbsSession *off = NULL;
    WCHAR path[MAX_PATH];
    HRESULT hr;

    mod = LoadLibraryW(L"cbscore.dll");
    if (!mod && ExpandEnvironmentStringsW(L"%SystemRoot%\\servicing\\CbsCore.dll", path, ARRAY_SIZE(path)))
        mod = LoadLibraryW(path);
    ok(mod != NULL, "failed to load CbsCore.dll: %lu\n", GetLastError());
    if (!mod) return;

    pInit = (pfn_init)GetProcAddress(mod, "CbsCoreInitialize");
    pFin = (pfn_fin)GetProcAddress(mod, "CbsCoreFinalize");
    pSet = (pfn_set)GetProcAddress(mod, "CbsCoreSetState");
    pIdle = (pfn_idle)GetProcAddress(mod, "CbsCoreIsExecutionEngineIdle");
    pOffline = (pfn_offline)GetProcAddress(mod, "CbsCoreGetActiveOfflineSession");
    ok(pInit && pFin && pSet && pIdle && pOffline, "missing expected CbsCore exports\n");

    CoGetMalloc(MEMCTX_TASK, &mal);
    ok(mal != NULL, "CoGetMalloc failed\n");

    /* NULL checks on every required argument */
    ok(pInit(NULL, dummy_cb, dummy_cb, dummy_cb, dummy_cb, NULL, dummy_cb, &cf) == E_POINTER, "arg1 NULL\n");
    ok(pInit(mal, NULL, dummy_cb, dummy_cb, dummy_cb, NULL, dummy_cb, &cf) == E_POINTER, "arg2 NULL\n");
    ok(pInit(mal, dummy_cb, NULL, dummy_cb, dummy_cb, NULL, dummy_cb, &cf) == E_POINTER, "arg3 NULL\n");
    ok(pInit(mal, dummy_cb, dummy_cb, NULL, dummy_cb, NULL, dummy_cb, &cf) == E_POINTER, "arg4 NULL\n");
    ok(pInit(mal, dummy_cb, dummy_cb, dummy_cb, NULL, NULL, dummy_cb, &cf) == E_POINTER, "arg5 NULL\n");
    ok(pInit(mal, dummy_cb, dummy_cb, dummy_cb, dummy_cb, NULL, NULL, &cf) == E_POINTER, "arg7 NULL\n");
    ok(pInit(mal, dummy_cb, dummy_cb, dummy_cb, dummy_cb, NULL, dummy_cb, NULL) == E_POINTER, "arg8 NULL\n");

    /* Optional 6th argument NULL succeeds */
    hr = pInit(mal, dummy_cb, dummy_cb, dummy_cb, dummy_cb, NULL, dummy_cb, &cf);
    ok(hr == S_OK && cf != NULL, "CbsCoreInitialize failed: %#lx\n", hr);

    /* CbsCoreSetState validation */
    ok(pSet(2, (ULONG_PTR)dummy_cb) == E_INVALIDARG, "state 2 should fail\n");
    ok(pSet(99, (ULONG_PTR)dummy_cb) == E_INVALIDARG, "state 99 should fail\n");
    ok(pSet(0, 0) == E_INVALIDARG, "state 0 NULL cb should fail\n");
    ok(pSet(8, 0) == S_OK, "state 8 should succeed\n");
    ok(pSet(10, 0) == S_OK, "state 10 should succeed\n");

    ok(pIdle() == TRUE, "expected execution engine idle\n");
    ok(pOffline(&off) == E_UNEXPECTED, "expected E_UNEXPECTED with no offline session\n");

    if (cf) IClassFactory_Release(cf);
    ok(pFin() == S_OK, "CbsCoreFinalize failed\n");
    IMalloc_Release(mal);
    FreeLibrary(mod);
}

START_TEST(cbscore)
{
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ok(SUCCEEDED(hr), "CoInitializeEx failed: %#lx\n", hr);

    test_com_localservice_and_session();
    test_identity();
    test_foundation_updates_and_ui_handler();
    test_cbscore_c_exports();

    CoUninitialize();
}
