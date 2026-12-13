/*
 * Additional COM / WinRT / Internal combase APIs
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

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "objbase.h"
#include "oleauto.h"
#include "rpc.h"
#include "rpcproxy.h"
#include "roapi.h"
#include "roerrorapi.h"
#include "combase_private.h"
#include "irpcss.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ole);

extern void WINAPI RoFailFastWithErrorContextInternal2(HRESULT error, ULONG exception_count, void *information);
extern HRESULT WINAPI InternalIrotEnumRunning(PInterfaceList *list);
extern HRESULT WINAPI InternalIrotGetTimeOfLastChange(const MonikerComparisonData *moniker_data, FILETIME *time);
extern HRESULT WINAPI InternalIrotIsRunning(const MonikerComparisonData *moniker_data);

static LONG g_cleanup_flags;
static void *volatile g_ole_thunk_wow_ptr;
static LONG64 g_next_reg_cookie = 1;

/***********************************************************************
 *           CLSIDFromOle1Class        (combase.@)
 */
HRESULT WINAPI CLSIDFromOle1Class(LPCOLESTR progid, CLSID *clsid, BOOL force_assign)
{
    TRACE("(%s, %p, %d)\n", debugstr_w(progid), clsid, force_assign);

    if (!progid || !clsid)
        return E_INVALIDARG;

    return CLSIDFromProgID(progid, clsid);
}

/***********************************************************************
 *           CleanupOleStateInAllTls   (combase.@)
 */
void WINAPI CleanupOleStateInAllTls(void)
{
    TRACE("()\n");
}

/***********************************************************************
 *           CleanupComl2StateInAllTls (combase.@)
 */
void WINAPI CleanupComl2StateInAllTls(void)
{
    TRACE("()\n");
}

/***********************************************************************
 *           CleanupTlsComl2State      (combase.@)
 */
void WINAPI CleanupTlsComl2State(void *tls_data)
{
    TRACE("(%p)\n", tls_data);
}

/***********************************************************************
 *           SetCleanupFlag            (combase.@)
 */
void WINAPI SetCleanupFlag(DWORD flag)
{
    TRACE("(%#lx)\n", flag);
    InterlockedOr(&g_cleanup_flags, (LONG)flag);
}

/***********************************************************************
 *           ClearCleanupFlag          (combase.@)
 */
void WINAPI ClearCleanupFlag(DWORD flag)
{
    TRACE("(%#lx)\n", flag);
    InterlockedAnd(&g_cleanup_flags, ~(LONG)flag);
}

/***********************************************************************
 *           CoSetCancelObject         (combase.@)
 */
HRESULT WINAPI CoSetCancelObject(IUnknown *unk)
{
    struct tlsdata *tlsdata;
    ICancelMethodCalls *cancel = NULL;
    HRESULT hr;

    TRACE("(%p)\n", unk);

    if (FAILED(hr = com_get_tlsdata(&tlsdata)))
        return hr;

    if (unk)
    {
        hr = IUnknown_QueryInterface(unk, &IID_ICancelMethodCalls, (void **)&cancel);
        if (FAILED(hr))
            return hr;
    }

    if (tlsdata->cancel_object)
        IUnknown_Release(tlsdata->cancel_object);
    tlsdata->cancel_object = (IUnknown *)cancel;
    return S_OK;
}

/***********************************************************************
 *           CoGetCancelObject         (combase.@)
 */
HRESULT WINAPI CoGetCancelObject(DWORD thread_id, REFIID iid, void **ppv)
{
    struct tlsdata *tlsdata;
    HRESULT hr;

    TRACE("(%#lx, %s, %p)\n", thread_id, debugstr_guid(iid), ppv);

    if (!ppv || !iid)
        return E_INVALIDARG;
    *ppv = NULL;

    if (thread_id != 0 && thread_id != GetCurrentThreadId())
        return RPC_E_CALL_COMPLETE;

    if (FAILED(hr = com_get_tlsdata(&tlsdata)))
        return hr;

    if (!tlsdata->cancel_object)
        return RPC_E_CALL_COMPLETE;

    return IUnknown_QueryInterface(tlsdata->cancel_object, iid, ppv);
}

/***********************************************************************
 *           CoCancelCall              (combase.@)
 */
HRESULT WINAPI CoCancelCall(DWORD thread_id, ULONG timeout)
{
    ICancelMethodCalls *cancel;
    HRESULT hr;

    TRACE("(%#lx, %lu)\n", thread_id, timeout);

    hr = CoGetCancelObject(thread_id, &IID_ICancelMethodCalls, (void **)&cancel);
    if (FAILED(hr))
        return hr;

    hr = ICancelMethodCalls_Cancel(cancel, timeout);
    ICancelMethodCalls_Release(cancel);
    return hr;
}

/***********************************************************************
 *           CoTestCancel              (combase.@)
 */
HRESULT WINAPI CoTestCancel(void)
{
    ICancelMethodCalls *cancel;
    HRESULT hr;

    TRACE("()\n");

    hr = CoGetCancelObject(0, &IID_ICancelMethodCalls, (void **)&cancel);
    if (FAILED(hr))
        return RPC_S_CALLPENDING;

    hr = ICancelMethodCalls_TestCancel(cancel);
    ICancelMethodCalls_Release(cancel);
    return hr;
}

/***********************************************************************
 *           CoCreateObjectInContext   (combase.@)
 */
HRESULT WINAPI CoCreateObjectInContext(IUnknown *unk, IObjContext *context, REFIID riid, void **ppv)
{
    TRACE("(%p, %p, %s, %p)\n", unk, context, debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    if (!unk || !riid)
        return E_INVALIDARG;

    return IUnknown_QueryInterface(unk, riid, ppv);
}

/***********************************************************************
 *           CoDeactivateObject        (combase.@)
 */
HRESULT WINAPI CoDeactivateObject(IUnknown *unk, IUnknown **cookie)
{
    TRACE("(%p, %p)\n", unk, cookie);

    if (!unk || !cookie)
        return E_INVALIDARG;
    *cookie = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *           CoReactivateObject        (combase.@)
 */
HRESULT WINAPI CoReactivateObject(IUnknown *unk, IUnknown *cookie)
{
    TRACE("(%p, %p)\n", unk, cookie);

    if (!unk)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *           CoDisconnectContext       (combase.@)
 */
HRESULT WINAPI CoDisconnectContext(DWORD timeout)
{
    TRACE("(%lu)\n", timeout);

    if (!com_get_current_apt())
        return CO_E_NOTINITIALIZED;
    return S_OK;
}

/***********************************************************************
 *           CoGetApartmentID          (combase.@)
 */
HRESULT WINAPI CoGetApartmentID(APTTYPE type, DWORD *apt_id)
{
    struct apartment *apt;

    TRACE("(%d, %p)\n", type, apt_id);

    if (!apt_id)
        return E_INVALIDARG;
    *apt_id = 0;

    apt = com_get_current_apt();
    if (!apt)
        return CO_E_NOTINITIALIZED;

    *apt_id = apt->multi_threaded ? 0 : apt->tid;
    return S_OK;
}

/***********************************************************************
 *           CoGetClassVersion         (combase.@)
 */
HRESULT WINAPI CoGetClassVersion(uCLSSPEC *class_spec, DWORD *ver_high, DWORD *ver_low)
{
    TRACE("(%p, %p, %p)\n", class_spec, ver_high, ver_low);

    if (!class_spec || !ver_high || !ver_low)
        return E_INVALIDARG;

    *ver_high = 0;
    *ver_low = 0;
    return REGDB_E_CLASSNOTREG;
}

static HRESULT read_pe_machine(const WCHAR *path, WORD *machine)
{
    HANDLE file;
    IMAGE_DOS_HEADER dos;
    DWORD sig = 0, read_bytes = 0;
    IMAGE_FILE_HEADER hdr;

    if (!path || !*path || !machine)
        return E_INVALIDARG;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!ReadFile(file, &dos, sizeof(dos), &read_bytes, NULL) || read_bytes != sizeof(dos) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE)
    {
        CloseHandle(file);
        return CO_E_ERRORINDLL;
    }

    if (SetFilePointer(file, dos.e_lfanew, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
        !ReadFile(file, &sig, sizeof(sig), &read_bytes, NULL) || read_bytes != sizeof(sig) ||
        sig != IMAGE_NT_SIGNATURE ||
        !ReadFile(file, &hdr, sizeof(hdr), &read_bytes, NULL) || read_bytes != sizeof(hdr))
    {
        CloseHandle(file);
        return CO_E_ERRORINDLL;
    }

    CloseHandle(file);
    *machine = hdr.Machine;
    return S_OK;
}

/***********************************************************************
 *           CoGetModuleType           (combase.@)
 */
HRESULT WINAPI CoGetModuleType(LPCWSTR module_name, DWORD *module_type)
{
    WORD machine = 0;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_w(module_name), module_type);

    if (!module_name || !module_type)
        return E_INVALIDARG;
    *module_type = 0;

    hr = read_pe_machine(module_name, &machine);
    if (FAILED(hr))
        return hr;

    switch (machine)
    {
    case IMAGE_FILE_MACHINE_I386:
        *module_type = 1;
        return S_OK;
    case IMAGE_FILE_MACHINE_AMD64:
    case IMAGE_FILE_MACHINE_ARM64:
        *module_type = 2;
        return S_OK;
    default:
        return E_FAIL;
    }
}

/***********************************************************************
 *           CoGetModuleArchitecture   (combase.@)
 */
HRESULT WINAPI CoGetModuleArchitecture(LPCWSTR module_name, DWORD *arch)
{
    WORD machine = 0;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_w(module_name), arch);

    if (!module_name || !arch)
        return E_INVALIDARG;
    *arch = 0;

    hr = read_pe_machine(module_name, &machine);
    if (FAILED(hr))
        return hr;

    *arch = machine;
    return S_OK;
}

/***********************************************************************
 *           CoGetStdMarshalEx         (combase.@)
 */
HRESULT WINAPI CoGetStdMarshalEx(IUnknown *unk_outer, DWORD flags, IUnknown **unk_inner)
{
    IMarshal *marshal;
    HRESULT hr;

    TRACE("(%p, %#lx, %p)\n", unk_outer, flags, unk_inner);

    if (!unk_outer || !unk_inner)
        return E_INVALIDARG;
    *unk_inner = NULL;

    hr = CoGetStandardMarshal(&IID_IUnknown, unk_outer, MSHCTX_LOCAL, NULL, 0, &marshal);
    if (FAILED(hr))
        return hr;

    *unk_inner = (IUnknown *)marshal;
    return S_OK;
}

/***********************************************************************
 *           CoGetSystemSecurityPermissions (combase.@)
 */
HRESULT WINAPI CoGetSystemSecurityPermissions(DWORD sd_type, PSECURITY_DESCRIPTOR *sd)
{
    TRACE("(%lu, %p)\n", sd_type, sd);

    if (!sd)
        return E_INVALIDARG;
    *sd = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *           CoInvalidateRemoteMachineBindings (combase.@)
 */
HRESULT WINAPI CoInvalidateRemoteMachineBindings(LPOLESTR machine_name)
{
    TRACE("(%s)\n", debugstr_w(machine_name));

    if (!machine_name)
        return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *           CoPushServiceDomain       (combase.@)
 */
HRESULT WINAPI CoPushServiceDomain(IObjContext *context)
{
    TRACE("(%p)\n", context);

    if (!context)
        return E_INVALIDARG;
    if (!com_get_current_apt())
        return CO_E_NOTINITIALIZED;
    return E_NOTIMPL;
}

/***********************************************************************
 *           CoPopServiceDomain        (combase.@)
 */
HRESULT WINAPI CoPopServiceDomain(IObjContext **context)
{
    TRACE("(%p)\n", context);

    if (!context)
        return E_INVALIDARG;
    *context = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *           CoQueryAuthenticationServices (combase.@)
 */
HRESULT WINAPI CoQueryAuthenticationServices(DWORD *count, SOLE_AUTHENTICATION_SERVICE **services)
{
    TRACE("(%p, %p)\n", count, services);

    if (!count || !services)
        return E_INVALIDARG;

    *count = 0;
    *services = NULL;
    return S_OK;
}

/***********************************************************************
 *           CoRetireServer            (combase.@)
 */
HRESULT WINAPI CoRetireServer(const GUID *server_id)
{
    TRACE("(%s)\n", debugstr_guid(server_id));

    if (!server_id)
        return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *           CoUnloadingWOW            (combase.@)
 */
HRESULT WINAPI CoUnloadingWOW(BOOL unloading)
{
    TRACE("(%d)\n", unloading);
    return S_OK;
}

/***********************************************************************
 *           CoVrfGetThreadState       (combase.@)
 */
HRESULT WINAPI CoVrfGetThreadState(void **state)
{
    TRACE("(%p)\n", state);

    if (!state)
        return E_INVALIDARG;
    *state = NULL;
    return S_OK;
}

/***********************************************************************
 *           CoVrfCheckThreadState     (combase.@)
 */
HRESULT WINAPI CoVrfCheckThreadState(void *state)
{
    TRACE("(%p)\n", state);
    return S_OK;
}

/***********************************************************************
 *           CoVrfReleaseThreadState   (combase.@)
 */
void WINAPI CoVrfReleaseThreadState(void *state)
{
    TRACE("(%p)\n", state);
}

/***********************************************************************
 *           DcomChannelSetHResult     (combase.@)
 */
HRESULT WINAPI DcomChannelSetHResult(LPVOID reserved, ULONG *reserved2, HRESULT apps_hr)
{
    TRACE("(%p, %p, %#lx)\n", reserved, reserved2, apps_hr);

    if (reserved)
        return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *           EnableHookObject          (combase.@)
 */
HRESULT WINAPI EnableHookObject(BOOL enable, BOOL *previous)
{
    TRACE("(%d, %p)\n", enable, previous);

    if (previous)
        *previous = FALSE;
    return S_OK;
}

/***********************************************************************
 *           GetHookInterface          (combase.@)
 */
HRESULT WINAPI GetHookInterface(void **ppv)
{
    TRACE("(%p)\n", ppv);

    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return E_NOINTERFACE;
}

/***********************************************************************
 *           HkOleRegisterObject       (combase.@)
 */
HRESULT WINAPI HkOleRegisterObject(REFCLSID clsid, REFIID iid, IUnknown *unk, DWORD flags)
{
    TRACE("(%s, %s, %p, %#lx)\n", debugstr_guid(clsid), debugstr_guid(iid), unk, flags);
    return S_OK;
}

/***********************************************************************
 *           FreePropVariantArrayWorker (combase.@)
 */
HRESULT WINAPI FreePropVariantArrayWorker(ULONG count, PROPVARIANT *rgvars, DWORD flags)
{
    TRACE("(%lu, %p, %#lx)\n", count, rgvars, flags);

    if (count && !rgvars)
        return E_INVALIDARG;
    return FreePropVariantArray(count, rgvars);
}

/***********************************************************************
 *           GetCatalogHelper          (combase.@)
 */
HRESULT WINAPI GetCatalogHelper(REFIID riid, void **ppv)
{
    TRACE("(%s, %p)\n", debugstr_guid(riid), ppv);

    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return E_NOINTERFACE;
}

/***********************************************************************
 *           GetFuncDescs              (combase.@)
 */
HRESULT WINAPI GetFuncDescs(ITypeInfo *typeinfo, FUNCDESC ***descs)
{
    TYPEATTR *attr;
    FUNCDESC **arr;
    UINT i;
    HRESULT hr;

    TRACE("(%p, %p)\n", typeinfo, descs);

    if (!typeinfo || !descs)
        return E_INVALIDARG;
    *descs = NULL;

    hr = ITypeInfo_GetTypeAttr(typeinfo, &attr);
    if (FAILED(hr))
        return hr;

    arr = CoTaskMemAlloc(attr->cFuncs * sizeof(FUNCDESC *));
    if (!arr && attr->cFuncs)
    {
        ITypeInfo_ReleaseTypeAttr(typeinfo, attr);
        return E_OUTOFMEMORY;
    }

    for (i = 0; i < attr->cFuncs; i++)
    {
        hr = ITypeInfo_GetFuncDesc(typeinfo, i, &arr[i]);
        if (FAILED(hr))
        {
            while (i--)
                ITypeInfo_ReleaseFuncDesc(typeinfo, arr[i]);
            CoTaskMemFree(arr);
            ITypeInfo_ReleaseTypeAttr(typeinfo, attr);
            return hr;
        }
    }

    ITypeInfo_ReleaseTypeAttr(typeinfo, attr);
    *descs = arr;
    return S_OK;
}

/***********************************************************************
 *           ReleaseFuncDescs          (combase.@)
 */
HRESULT WINAPI ReleaseFuncDescs(ITypeInfo *typeinfo, FUNCDESC **descs)
{
    TYPEATTR *attr;
    UINT i;
    HRESULT hr;

    TRACE("(%p, %p)\n", typeinfo, descs);

    if (!typeinfo || !descs)
        return E_INVALIDARG;

    hr = ITypeInfo_GetTypeAttr(typeinfo, &attr);
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < attr->cFuncs; i++)
            if (descs[i])
                ITypeInfo_ReleaseFuncDesc(typeinfo, descs[i]);
        ITypeInfo_ReleaseTypeAttr(typeinfo, attr);
    }
    CoTaskMemFree(descs);
    return S_OK;
}

/***********************************************************************
 *           UpdateDCOMSettings        (combase.@)
 */
HRESULT WINAPI UpdateDCOMSettings(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *           UpdateProcessTracing      (combase.@)
 */
HRESULT WINAPI UpdateProcessTracing(ULONG_PTR control_id, BOOL enable)
{
    TRACE("(%Ix, %d)\n", control_id, enable);
    return S_OK;
}

/***********************************************************************
 *           Package COM activation helpers (combase.@)
 */
HRESULT WINAPI CoAddComDependencyOnPackage(PCWSTR package_full_name)
{
    TRACE("(%s)\n", debugstr_w(package_full_name));

    if (!package_full_name || !*package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI CoCreateInstanceFromPackage(PCWSTR package_full_name, REFCLSID clsid,
        IUnknown *outer, DWORD clsctx, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p, %#lx, %s, %p)\n", debugstr_w(package_full_name),
          debugstr_guid(clsid), outer, clsctx, debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    if (!package_full_name || !clsid || !riid)
        return E_INVALIDARG;

    return CoCreateInstance(clsid, outer, clsctx, riid, ppv);
}

HRESULT WINAPI CoCreateInstanceExFromPackage(PCWSTR package_full_name, REFCLSID clsid,
        IUnknown *outer, DWORD clsctx, ULONG count, MULTI_QI *results)
{
    TRACE("(%s, %s, %p, %#lx, %lu, %p)\n", debugstr_w(package_full_name),
          debugstr_guid(clsid), outer, clsctx, count, results);

    if (!package_full_name || !clsid || !results || !count)
        return E_INVALIDARG;

    return CoCreateInstanceEx(clsid, outer, clsctx, NULL, count, results);
}

HRESULT WINAPI CoGetClassObjectFromPackage(PCWSTR package_full_name, REFCLSID clsid,
        DWORD clsctx, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %#lx, %s, %p)\n", debugstr_w(package_full_name),
          debugstr_guid(clsid), clsctx, debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    if (!package_full_name || !clsid || !riid)
        return E_INVALIDARG;

    return CoGetClassObject(clsid, clsctx, NULL, riid, ppv);
}

/***********************************************************************
 *           Console / RAC token registration helpers (combase.@)
 */
HRESULT WINAPI CoRegisterConsoleHandles(HANDLE std_in, HANDLE std_out, HANDLE std_err, UINT64 *cookie)
{
    TRACE("(%p, %p, %p, %p)\n", std_in, std_out, std_err, cookie);

    if (!cookie)
        return E_INVALIDARG;
    *cookie = (UINT64)InterlockedIncrement64(&g_next_reg_cookie);
    return S_OK;
}

HRESULT WINAPI CoRevokeConsoleHandles(UINT64 cookie)
{
    TRACE("(%s)\n", wine_dbgstr_longlong(cookie));
    return S_OK;
}

HRESULT WINAPI CoRegisterRacActivationToken(HANDLE token, UINT64 *cookie)
{
    TRACE("(%p, %p)\n", token, cookie);

    if (!token || !cookie)
        return E_INVALIDARG;
    *cookie = (UINT64)InterlockedIncrement64(&g_next_reg_cookie);
    return S_OK;
}

HRESULT WINAPI CoRevokeRacActivationToken(UINT64 cookie)
{
    TRACE("(%s)\n", wine_dbgstr_longlong(cookie));
    return S_OK;
}

HRESULT WINAPI CoSetOutgoingCallState(DWORD flags, void *state)
{
    TRACE("(%#lx, %p)\n", flags, state);
    return S_OK;
}

/***********************************************************************
 *           WinRT error inspection / reporting APIs (combase.@)
 */
void WINAPI RoFailFastWithErrorContextInternal(HRESULT error, ULONG exception_count, void *information)
{
    TRACE("(%#lx, %lu, %p)\n", error, exception_count, information);
    RoFailFastWithErrorContextInternal2(error, exception_count, information);
}

HRESULT WINAPI RoInspectCapturedStackBackTrace(UINT_PTR target_error_info, USHORT machine,
        void *read_memory_callback, void *context, UINT32 *frame_count, UINT_PTR *target_backtrace)
{
    TRACE("(%Ix, %#x, %p, %p, %p, %p)\n", target_error_info, machine,
          read_memory_callback, context, frame_count, target_backtrace);

    if (!read_memory_callback || !frame_count || !target_backtrace)
        return E_INVALIDARG;

    *frame_count = 0;
    *target_backtrace = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI RoInspectThreadErrorInfo(UINT_PTR target_teb, USHORT machine,
        void *read_memory_callback, void *context, UINT_PTR *target_error_info)
{
    TRACE("(%Ix, %#x, %p, %p, %p)\n", target_teb, machine,
          read_memory_callback, context, target_error_info);

    if (!read_memory_callback || !target_error_info)
        return E_INVALIDARG;

    *target_error_info = 0;
    return E_NOTIMPL;
}

BOOL WINAPI RoReportCapabilityCheckFailure(HRESULT error, UINT cch_max, PCWSTR message, PCWSTR sid)
{
    TRACE("(%#lx, %u, %s, %s)\n", error, cch_max, debugstr_wn(message, cch_max), debugstr_w(sid));

    if (!sid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return RoOriginateErrorW(error, cch_max, message);
}

/***********************************************************************
 *           NDR / Proxy-Stub extension APIs (combase.@)
 */
HRESULT WINAPI NdrOleDllGetClassObject(REFCLSID clsid, REFIID riid, void **ppv,
        const ProxyFileInfo **proxy_file_list, const CLSID *pclsid, CStdPSFactoryBuffer *ps_factory)
{
    TRACE("(%s, %s, %p, %p, %s, %p)\n", debugstr_guid(clsid), debugstr_guid(riid), ppv,
          proxy_file_list, debugstr_guid(pclsid), ps_factory);

    return NdrDllGetClassObject(clsid, riid, ppv, proxy_file_list, pclsid, ps_factory);
}

void WINAPI NdrExtStubInitialize(PRPC_MESSAGE rpc_msg, PMIDL_STUB_MESSAGE stub_msg,
        PMIDL_STUB_DESC stub_desc, LPRPCCHANNELBUFFER channel)
{
    TRACE("(%p, %p, %p, %p)\n", rpc_msg, stub_msg, stub_desc, channel);
    NdrStubInitialize(rpc_msg, stub_msg, stub_desc, channel);
}

HRESULT WINAPI NdrOleInitializeExtension(const char *ext_name, const void **ext_interface)
{
    TRACE("(%s, %p)\n", debugstr_a(ext_name), ext_interface);

    if (!ext_name || !ext_interface)
        return E_INVALIDARG;
    *ext_interface = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI NdrpFindInterface(const ProxyFileInfo **proxy_file_list, REFIID riid,
        const ProxyFileInfo **found_file, long *index)
{
    const ProxyFileInfo **file;

    TRACE("(%p, %s, %p, %p)\n", proxy_file_list, debugstr_guid(riid), found_file, index);

    if (!proxy_file_list || !riid)
        return FALSE;

    for (file = proxy_file_list; *file; file++)
    {
        const PCInterfaceProxyVtblList *proxies = (*file)->pProxyVtblList;
        long i;
        if (!proxies)
            continue;
        for (i = 0; proxies[i]; i++)
        {
            if (IsEqualIID(proxies[i]->header.piid, riid))
            {
                if (found_file) *found_file = *file;
                if (index) *index = i;
                return TRUE;
            }
        }
    }
    return FALSE;
}

/***********************************************************************
 *           CStdAsyncStubBuffer* APIs (combase.@)
 */
HRESULT WINAPI CStdAsyncStubBuffer_QueryInterface(IRpcStubBuffer *iface, REFIID riid, void **ppv)
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    if (!iface)
    {
        *ppv = NULL;
        return E_INVALIDARG;
    }
    return CStdStubBuffer_QueryInterface(iface, riid, ppv);
}

ULONG WINAPI CStdAsyncStubBuffer_AddRef(IRpcStubBuffer *iface)
{
    TRACE("(%p)\n", iface);
    if (!iface)
        return 0;
    return CStdStubBuffer_AddRef(iface);
}

ULONG WINAPI CStdAsyncStubBuffer_Release(IRpcStubBuffer *iface)
{
    CStdStubBuffer *stub = (CStdStubBuffer *)iface;

    TRACE("(%p)\n", iface);
    if (!stub)
        return 0;
    return NdrCStdStubBuffer_Release(iface, stub->pPSFactory);
}

HRESULT WINAPI CStdAsyncStubBuffer_Connect(IRpcStubBuffer *iface, IUnknown *server)
{
    TRACE("(%p, %p)\n", iface, server);
    if (!iface || !server)
        return E_INVALIDARG;
    return CStdStubBuffer_Connect(iface, server);
}

void WINAPI CStdAsyncStubBuffer_Disconnect(IRpcStubBuffer *iface)
{
    TRACE("(%p)\n", iface);
    if (iface)
        CStdStubBuffer_Disconnect(iface);
}

HRESULT WINAPI CStdAsyncStubBuffer_Invoke(IRpcStubBuffer *iface, RPCOLEMESSAGE *msg,
        IRpcChannelBuffer *channel)
{
    TRACE("(%p, %p, %p)\n", iface, msg, channel);
    if (!iface || !msg || !channel)
        return E_INVALIDARG;
    return CStdStubBuffer_Invoke(iface, msg, channel);
}

HRESULT WINAPI CStdAsyncStubBuffer2_Connect(IRpcStubBuffer *iface, IUnknown *server)
{
    TRACE("(%p, %p)\n", iface, server);
    if (!iface || !server)
        return E_INVALIDARG;
    return CStdStubBuffer_Connect(iface, server);
}

void WINAPI CStdAsyncStubBuffer2_Disconnect(IRpcStubBuffer *iface)
{
    TRACE("(%p)\n", iface);
    if (iface)
        CStdStubBuffer_Disconnect(iface);
}

ULONG WINAPI CStdAsyncStubBuffer2_Release(IRpcStubBuffer *iface)
{
    CStdStubBuffer *stub = (CStdStubBuffer *)iface;

    TRACE("(%p)\n", iface);
    if (!stub)
        return 0;
    return NdrCStdStubBuffer2_Release(iface, stub->pPSFactory);
}

/***********************************************************************
 *           Internal* COM runtime APIs (combase.@)
 */
LONG WINAPI InternalAppInvokeExceptionFilter(void *ep, void *obj, DWORD method, void *riid)
{
    TRACE("(%p, %p, %lu, %p)\n", ep, obj, method, riid);
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI InternalCallAsProxyExceptionFilter(void *ep)
{
    TRACE("(%p)\n", ep);
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI InternalCallFrameExceptionFilter(void *ep, HRESULT *hr)
{
    TRACE("(%p, %p)\n", ep, hr);
    if (hr)
        *hr = RPC_E_SERVERFAULT;
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI InternalServerExceptionFilter(void *ep)
{
    TRACE("(%p)\n", ep);
    return EXCEPTION_CONTINUE_SEARCH;
}

void WINAPI InternalCCFreeUnused(DWORD unload_delay)
{
    TRACE("(%lu)\n", unload_delay);
    CoFreeUnusedLibrariesEx(unload_delay, 0);
}

BOOL WINAPI InternalCCGetClassInformationForDde(REFCLSID clsid, void *info)
{
    TRACE("(%s, %p)\n", debugstr_guid(clsid), info);
    return FALSE;
}

BOOL WINAPI InternalCCGetClassInformationFromKey(void *info)
{
    TRACE("(%p)\n", info);
    return FALSE;
}

BOOL WINAPI InternalCCSetDdeServerWindow(DWORD key, HWND hwnd)
{
    TRACE("(%#lx, %p)\n", key, hwnd);
    return FALSE;
}

HRESULT WINAPI InternalCMLSendReceive(void *a, void *b, void *c, void *d)
{
    TRACE("(%p, %p, %p, %p)\n", a, b, c, d);
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalCMLSendReceive2(void *a, void *b, void *c)
{
    TRACE("(%p, %p, %p)\n", a, b, c);
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalCallerIsAppContainer(BOOL *is_appcontainer)
{
    TRACE("(%p)\n", is_appcontainer);
    if (!is_appcontainer)
        return E_INVALIDARG;
    *is_appcontainer = FALSE;
    return S_OK;
}

HRESULT WINAPI InternalCanMakeOutCall(DWORD call_type)
{
    TRACE("(%#lx)\n", call_type);
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalCanMakeOutCall2(DWORD call_type)
{
    TRACE("(%#lx)\n", call_type);
    return S_OK;
}

BOOL WINAPI InternalCoIsSurrogateProcess(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI InternalCoRegisterDisconnectCallback(void *a, void *b, void *c, void *d, void *e)
{
    TRACE("(%p, %p, %p, %p, %p)\n", a, b, c, d, e);
    return E_NOTIMPL;
}

HRESULT WINAPI InternalCoUnregisterDisconnectCallback(void *cookie)
{
    TRACE("(%p)\n", cookie);
    return E_NOTIMPL;
}

HRESULT WINAPI InternalCoRegisterSurrogatedObject(IUnknown *unk)
{
    TRACE("(%p)\n", unk);
    if (!unk)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI InternalCompleteObjRef(void *a, void *b, void *c, void *d)
{
    TRACE("(%p, %p, %p, %p)\n", a, b, c, d);
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalCreateCAggId(REFCLSID clsid, void **agg_id)
{
    TRACE("(%s, %p)\n", debugstr_guid(clsid), agg_id);
    if (!agg_id)
        return E_INVALIDARG;
    *agg_id = NULL;
    return E_NOTIMPL;
}

void WINAPI InternalCAggIdRelease(void *agg_id)
{
    TRACE("(%p)\n", agg_id);
}

HRESULT WINAPI InternalCAggIdSetHandler(void *agg_id, IUnknown *handler)
{
    TRACE("(%p, %p)\n", agg_id, handler);
    if (!agg_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI InternalCreateIdentityHandler(IUnknown *outer, DWORD flags, void **identity)
{
    TRACE("(%p, %#lx, %p)\n", outer, flags, identity);
    if (!identity)
        return E_INVALIDARG;
    *identity = NULL;
    return E_NOTIMPL;
}

void * WINAPI InternalCStdIdentityGetIProxyManager(void *std_id)
{
    TRACE("(%p)\n", std_id);
    return std_id;
}

IUnknown * WINAPI InternalCStdIdentityGetInternalUnk(void *std_id)
{
    TRACE("(%p)\n", std_id);
    return (IUnknown *)std_id;
}

void WINAPI InternalCStdIdentityUpdateFlags(void *std_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", std_id, flags);
}

HRESULT WINAPI InternalDoATClassCreate(void *fn, REFCLSID clsid, REFIID riid, void **ppv)
{
    TRACE("(%p, %s, %s, %p)\n", fn, debugstr_guid(clsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI InternalFillLocalOXIDInfo(void *oxid_info, void *reserved)
{
    TRACE("(%p, %p)\n", oxid_info, reserved);
    return CO_E_NOT_SUPPORTED;
}

void WINAPI InternalFreeObjRef(void *objref)
{
    TRACE("(%p)\n", objref);
}

HRESULT WINAPI InternalGetWindowPropInterface(HWND hwnd, ULONG_PTR cookie, BOOL revoke, REFIID riid, void **ppv)
{
    TRACE("(%p, %Ix, %d, %s, %p)\n", hwnd, cookie, revoke, debugstr_guid(riid), ppv);
    if (ppv)
        *ppv = NULL;
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalGetWindowPropInterface2(HWND hwnd, ULONG_PTR cookie, BOOL revoke,
        REFIID riid, void **ppv, DWORD *flags)
{
    TRACE("(%p, %Ix, %d, %s, %p, %p)\n", hwnd, cookie, revoke, debugstr_guid(riid), ppv, flags);
    if (ppv)
        *ppv = NULL;
    if (flags)
        *flags = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI InternalRegisterWindowPropInterface(HWND hwnd, IUnknown *unk, REFIID riid,
        DWORD flags, ULONG_PTR *cookie)
{
    TRACE("(%p, %p, %s, %#lx, %p)\n", hwnd, unk, debugstr_guid(riid), flags, cookie);
    if (cookie)
        *cookie = 0;
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalRegisterWindowPropInterface2(HWND hwnd, IUnknown *unk, REFIID riid,
        DWORD flags, ULONG_PTR *cookie)
{
    TRACE("(%p, %p, %s, %#lx, %p)\n", hwnd, unk, debugstr_guid(riid), flags, cookie);
    if (cookie)
        *cookie = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI InternalRevokeWindowPropInterface(HWND hwnd, ULONG_PTR cookie, REFIID riid,
        void **ppv, DWORD *flags)
{
    TRACE("(%p, %Ix, %s, %p, %p)\n", hwnd, cookie, debugstr_guid(riid), ppv, flags);
    if (ppv)
        *ppv = NULL;
    if (flags)
        *flags = 0;
    return E_NOTIMPL;
}

BOOL WINAPI InternalIsApartmentInitialized(void)
{
    return com_get_current_apt() != NULL;
}

HRESULT WINAPI InternalMarshalObjRef(void *a, void *b, void *c, void *d, void *e, void *f)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", a, b, c, d, e, f);
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalUnmarshalObjRef(void *a, void *b, void *c)
{
    TRACE("(%p, %p, %p)\n", a, b, c);
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalReleaseMarshalObjRef(void *objref)
{
    TRACE("(%p)\n", objref);
    return CO_E_NOT_SUPPORTED;
}

HRESULT WINAPI InternalNotifyDDStartOrStop(BOOL start)
{
    TRACE("(%d)\n", start);
    return S_OK;
}

HRESULT WINAPI InternalOleModalLoopBlockFn(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI InternalSTAInvoke(void *a, void *b, void *c, void *d, void *e, void *f, void *g)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p)\n", a, b, c, d, e, f, g);
    return E_NOTIMPL;
}

HRESULT WINAPI InternalStubInvoke(void *a, void *b, void *c, void *d, void *e, void *f)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", a, b, c, d, e, f);
    return CO_E_NOT_SUPPORTED;
}

void WINAPI InternalSetAptCallCtrlOnTlsIfRequired(void)
{
    TRACE("()\n");
}

void WINAPI InternalSetOleThunkWowPtr(void *thunk_ptr)
{
    TRACE("(%p)\n", thunk_ptr);
    InterlockedExchangePointer(&g_ole_thunk_wow_ptr, thunk_ptr);
}

HRESULT WINAPI InternalOle1ClassFromCLSID2(REFCLSID clsid, LPOLESTR buf, ULONG cch)
{
    LPOLESTR progid = NULL;
    HRESULT hr;
    size_t len;

    TRACE("(%s, %p, %lu)\n", debugstr_guid(clsid), buf, cch);

    if (!clsid || !buf || !cch)
        return E_INVALIDARG;

    hr = ProgIDFromCLSID(clsid, &progid);
    if (FAILED(hr))
        return hr;

    len = lstrlenW(progid) + 1;
    if (len > cch)
    {
        CoTaskMemFree(progid);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    memcpy(buf, progid, len * sizeof(WCHAR));
    CoTaskMemFree(progid);
    return S_OK;
}

HRESULT WINAPI InternalRegOpenClassKey(REFCLSID clsid, REGSAM access, HKEY *key)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_guid(clsid), access, key);

    if (!clsid || !key)
        return E_INVALIDARG;

    return open_key_for_clsid(clsid, NULL, access, key);
}

HRESULT WINAPI InternalIrotEnumRunning2(PInterfaceList *list, DWORD flags)
{
    TRACE("(%p, %#lx)\n", list, flags);
    return InternalIrotEnumRunning(list);
}

HRESULT WINAPI InternalIrotGetObject2(DWORD process_id, const MonikerComparisonData *moniker_data,
        PInterfaceData *obj, IrotCookie *cookie, void *reserved1, void *reserved2)
{
    TRACE("(%#lx, %p, %p, %p, %p, %p)\n", process_id, moniker_data, obj, cookie, reserved1, reserved2);
    return E_NOTIMPL;
}

HRESULT WINAPI InternalIrotGetObject3(DWORD process_id, const MonikerComparisonData *moniker_data,
        PInterfaceData *obj, IrotCookie *cookie, void *reserved1, void *reserved2, DWORD flags)
{
    TRACE("(%#lx, %p, %p, %p, %p, %p, %#lx)\n", process_id, moniker_data, obj, cookie, reserved1, reserved2, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI InternalIrotGetTimeOfLastChange2(const MonikerComparisonData *moniker_data,
        FILETIME *time, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", moniker_data, time, flags);
    return InternalIrotGetTimeOfLastChange(moniker_data, time);
}

HRESULT WINAPI InternalIrotIsRunning2(const MonikerComparisonData *moniker_data, DWORD flags)
{
    TRACE("(%p, %#lx)\n", moniker_data, flags);
    return InternalIrotIsRunning(moniker_data);
}
