/*
 * Additional OLE32 APIs (DVTARGETDEVICE conversion, interceptors, storage, helpers)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "objbase.h"
#include "ole2.h"
#include "oleauto.h"
#include "olectl.h"
#include "rpcproxy.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ole);

typedef struct _DVTDINFO
{
    UINT cbConvertSize;
    UINT cchDrvName;
    UINT cchDevName;
    UINT cchPortName;
} DVTDINFO, *PDVTDINFO;

static HMODULE volatile g_oleaut_module;
static void *volatile g_wow_thunk_global_ptr;

/***********************************************************************
 *           CoQueryReleaseObject      (ole32.@)
 */
HRESULT WINAPI CoQueryReleaseObject(IUnknown *unk)
{
    TRACE("(%p)\n", unk);
    if (!unk)
        return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *           DllGetClassObjectWOW      (ole32.@)
 */
HRESULT WINAPI DllGetClassObjectWOW(REFCLSID clsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(clsid), debugstr_guid(riid), ppv);
    return DllGetClassObject(clsid, riid, ppv);
}

/***********************************************************************
 *           OleConvertOLESTREAMToIStorageEx (ole32.@)
 */
HRESULT WINAPI OleConvertOLESTREAMToIStorageEx(LPOLESTREAM olestream, IStorage *stg,
        CLIPFORMAT *cf, LONG *width, LONG *height, DWORD *size, STGMEDIUM *medium)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p)\n", olestream, stg, cf, width, height, size, medium);
    if (!olestream || !stg)
        return E_INVALIDARG;
    if (cf) *cf = 0;
    if (width) *width = 0;
    if (height) *height = 0;
    if (size) *size = 0;
    if (medium) memset(medium, 0, sizeof(*medium));
    return E_NOTIMPL;
}

/***********************************************************************
 *           OleConvertOLESTREAMToIStorage2 (ole32.@)
 */
HRESULT WINAPI OleConvertOLESTREAMToIStorage2(LPOLESTREAM olestream, IStorage *stg,
        const DVTARGETDEVICE *ptd, DWORD opt, void *callback_ctx, void *query_callback)
{
    TRACE("(%p, %p, %p, %#lx, %p, %p)\n", olestream, stg, ptd, opt, callback_ctx, query_callback);
    if (!olestream || !stg)
        return E_INVALIDARG;
    return OleConvertOLESTREAMToIStorage(olestream, stg, ptd);
}

/***********************************************************************
 *           OleConvertOLESTREAMToIStorageEx2 (ole32.@)
 */
HRESULT WINAPI OleConvertOLESTREAMToIStorageEx2(LPOLESTREAM olestream, IStorage *stg,
        CLIPFORMAT *cf, LONG *width, LONG *height, DWORD *size, STGMEDIUM *medium,
        DWORD opt, void *callback_ctx, void *query_callback)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p, %#lx, %p, %p)\n",
          olestream, stg, cf, width, height, size, medium, opt, callback_ctx, query_callback);
    return OleConvertOLESTREAMToIStorageEx(olestream, stg, cf, width, height, size, medium);
}

/***********************************************************************
 *           StgGetIFillLockBytesOnFile (ole32.@)
 */
HRESULT WINAPI StgGetIFillLockBytesOnFile(const OLECHAR *name, IFillLockBytes **flb)
{
    TRACE("(%s, %p)\n", debugstr_w(name), flb);
    if (!flb)
        return E_POINTER;
    *flb = NULL;
    if (!name)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *           StgGetIFillLockBytesOnILockBytes (ole32.@)
 */
HRESULT WINAPI StgGetIFillLockBytesOnILockBytes(ILockBytes *lockbytes, IFillLockBytes **flb)
{
    TRACE("(%p, %p)\n", lockbytes, flb);
    if (!flb)
        return E_POINTER;
    *flb = NULL;
    if (!lockbytes)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *           StgOpenAsyncDocfileOnIFillLockBytes (ole32.@)
 */
HRESULT WINAPI StgOpenAsyncDocfileOnIFillLockBytes(IFillLockBytes *flb, DWORD mode,
        DWORD async_flags, IStorage **stg)
{
    TRACE("(%p, %#lx, %#lx, %p)\n", flb, mode, async_flags, stg);
    if (!stg)
        return E_POINTER;
    *stg = NULL;
    if (!flb)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *           StgPropertyLengthAsVariant (ole32.@)
 */
ULONG WINAPI StgPropertyLengthAsVariant(const SERIALIZEDPROPERTYVALUE *prop, ULONG cb_prop,
        USHORT codepage, BYTE reserved)
{
    TRACE("(%p, %lu, %u, %u)\n", prop, cb_prop, codepage, reserved);
    if (!prop || cb_prop < sizeof(DWORD))
        return 0;
    return sizeof(PROPVARIANT);
}

/***********************************************************************
 *           ReadStorageProperties / WriteStorageProperties (ole32.@)
 */
HRESULT WINAPI ReadStorageProperties(IStorage *stg, void *fmtid, DWORD flags, void *props)
{
    TRACE("(%p, %p, %#lx, %p)\n", stg, fmtid, flags, props);
    if (!stg)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WriteStorageProperties(IStorage *stg, void *fmtid, DWORD flags, void *props)
{
    TRACE("(%p, %p, %#lx, %p)\n", stg, fmtid, flags, props);
    if (!stg)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *           UtGetDvtd16Info / UtGetDvtd32Info (ole32.@)
 *           UtConvertDvtd16toDvtd32 / UtConvertDvtd32toDvtd16 (ole32.@)
 */
HRESULT WINAPI UtGetDvtd16Info(const DVTARGETDEVICE *pdvtd16, PDVTDINFO info)
{
    const char *base = (const char *)pdvtd16;
    UINT cb_size = sizeof(DVTARGETDEVICE);

    TRACE("(%p, %p)\n", pdvtd16, info);

    if (!pdvtd16 || !info)
        return E_INVALIDARG;

    memset(info, 0, sizeof(*info));

    if (pdvtd16->tdDriverNameOffset)
    {
        info->cchDrvName = MultiByteToWideChar(CP_ACP, 0, base + pdvtd16->tdDriverNameOffset, -1, NULL, 0);
        cb_size += info->cchDrvName * sizeof(WCHAR);
    }
    if (pdvtd16->tdDeviceNameOffset)
    {
        info->cchDevName = MultiByteToWideChar(CP_ACP, 0, base + pdvtd16->tdDeviceNameOffset, -1, NULL, 0);
        cb_size += info->cchDevName * sizeof(WCHAR);
    }
    if (pdvtd16->tdPortNameOffset)
    {
        info->cchPortName = MultiByteToWideChar(CP_ACP, 0, base + pdvtd16->tdPortNameOffset, -1, NULL, 0);
        cb_size += info->cchPortName * sizeof(WCHAR);
    }
    if (pdvtd16->tdExtDevmodeOffset)
    {
        const DEVMODEA *dma = (const DEVMODEA *)(base + pdvtd16->tdExtDevmodeOffset);
        cb_size = (cb_size + 3) & ~3;
        cb_size += sizeof(DEVMODEW) + dma->dmDriverExtra;
    }

    info->cbConvertSize = cb_size;
    return S_OK;
}

HRESULT WINAPI UtConvertDvtd16toDvtd32(const DVTARGETDEVICE *pdvtd16, const DVTDINFO *info,
        DVTARGETDEVICE *pdvtd32)
{
    const char *src = (const char *)pdvtd16;
    BYTE *dst = (BYTE *)pdvtd32;
    UINT offset = sizeof(DVTARGETDEVICE);

    TRACE("(%p, %p, %p)\n", pdvtd16, info, pdvtd32);

    if (!pdvtd16 || !info || !pdvtd32)
        return E_INVALIDARG;

    memset(pdvtd32, 0, info->cbConvertSize);
    pdvtd32->tdSize = info->cbConvertSize;

    if (pdvtd16->tdDriverNameOffset && info->cchDrvName)
    {
        pdvtd32->tdDriverNameOffset = offset;
        MultiByteToWideChar(CP_ACP, 0, src + pdvtd16->tdDriverNameOffset, -1,
                            (WCHAR *)(dst + offset), info->cchDrvName);
        offset += info->cchDrvName * sizeof(WCHAR);
    }
    if (pdvtd16->tdDeviceNameOffset && info->cchDevName)
    {
        pdvtd32->tdDeviceNameOffset = offset;
        MultiByteToWideChar(CP_ACP, 0, src + pdvtd16->tdDeviceNameOffset, -1,
                            (WCHAR *)(dst + offset), info->cchDevName);
        offset += info->cchDevName * sizeof(WCHAR);
    }
    if (pdvtd16->tdPortNameOffset && info->cchPortName)
    {
        pdvtd32->tdPortNameOffset = offset;
        MultiByteToWideChar(CP_ACP, 0, src + pdvtd16->tdPortNameOffset, -1,
                            (WCHAR *)(dst + offset), info->cchPortName);
        offset += info->cchPortName * sizeof(WCHAR);
    }
    if (pdvtd16->tdExtDevmodeOffset)
    {
        const DEVMODEA *dma = (const DEVMODEA *)(src + pdvtd16->tdExtDevmodeOffset);
        DEVMODEW *dmw;
        offset = (offset + 3) & ~3;
        pdvtd32->tdExtDevmodeOffset = offset;
        dmw = (DEVMODEW *)(dst + offset);
        MultiByteToWideChar(CP_ACP, 0, (const char *)dma->dmDeviceName, CCHDEVICENAME,
                            dmw->dmDeviceName, CCHDEVICENAME);
        dmw->dmSpecVersion = dma->dmSpecVersion;
        dmw->dmDriverVersion = dma->dmDriverVersion;
        dmw->dmSize = sizeof(DEVMODEW);
        dmw->dmDriverExtra = dma->dmDriverExtra;
        dmw->dmFields = dma->dmFields;
        if (dma->dmDriverExtra)
            memcpy(dmw + 1, (const BYTE *)dma + dma->dmSize, dma->dmDriverExtra);
    }
    return S_OK;
}

HRESULT WINAPI UtGetDvtd32Info(const DVTARGETDEVICE *pdvtd32, PDVTDINFO info)
{
    const BYTE *base = (const BYTE *)pdvtd32;
    UINT cb_size = sizeof(DVTARGETDEVICE);

    TRACE("(%p, %p)\n", pdvtd32, info);

    if (!pdvtd32 || !info)
        return E_INVALIDARG;

    memset(info, 0, sizeof(*info));

    if (pdvtd32->tdDriverNameOffset)
    {
        info->cchDrvName = WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)(base + pdvtd32->tdDriverNameOffset),
                                               -1, NULL, 0, NULL, NULL);
        cb_size += info->cchDrvName;
    }
    if (pdvtd32->tdDeviceNameOffset)
    {
        info->cchDevName = WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)(base + pdvtd32->tdDeviceNameOffset),
                                               -1, NULL, 0, NULL, NULL);
        cb_size += info->cchDevName;
    }
    if (pdvtd32->tdPortNameOffset)
    {
        info->cchPortName = WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)(base + pdvtd32->tdPortNameOffset),
                                                -1, NULL, 0, NULL, NULL);
        cb_size += info->cchPortName;
    }
    if (pdvtd32->tdExtDevmodeOffset)
    {
        const DEVMODEW *dmw = (const DEVMODEW *)(base + pdvtd32->tdExtDevmodeOffset);
        cb_size = (cb_size + 3) & ~3;
        cb_size += sizeof(DEVMODEA) + dmw->dmDriverExtra;
    }

    info->cbConvertSize = cb_size;
    return S_OK;
}

HRESULT WINAPI UtConvertDvtd32toDvtd16(const DVTARGETDEVICE *pdvtd32, const DVTDINFO *info,
        DVTARGETDEVICE *pdvtd16)
{
    const BYTE *src = (const BYTE *)pdvtd32;
    BYTE *dst = (BYTE *)pdvtd16;
    UINT offset = sizeof(DVTARGETDEVICE);

    TRACE("(%p, %p, %p)\n", pdvtd32, info, pdvtd16);

    if (!pdvtd32 || !info || !pdvtd16)
        return E_INVALIDARG;

    memset(pdvtd16, 0, info->cbConvertSize);
    pdvtd16->tdSize = info->cbConvertSize;

    if (pdvtd32->tdDriverNameOffset && info->cchDrvName)
    {
        pdvtd16->tdDriverNameOffset = offset;
        WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)(src + pdvtd32->tdDriverNameOffset), -1,
                            (char *)(dst + offset), info->cchDrvName, NULL, NULL);
        offset += info->cchDrvName;
    }
    if (pdvtd32->tdDeviceNameOffset && info->cchDevName)
    {
        pdvtd16->tdDeviceNameOffset = offset;
        WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)(src + pdvtd32->tdDeviceNameOffset), -1,
                            (char *)(dst + offset), info->cchDevName, NULL, NULL);
        offset += info->cchDevName;
    }
    if (pdvtd32->tdPortNameOffset && info->cchPortName)
    {
        pdvtd16->tdPortNameOffset = offset;
        WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)(src + pdvtd32->tdPortNameOffset), -1,
                            (char *)(dst + offset), info->cchPortName, NULL, NULL);
        offset += info->cchPortName;
    }
    if (pdvtd32->tdExtDevmodeOffset)
    {
        const DEVMODEW *dmw = (const DEVMODEW *)(src + pdvtd32->tdExtDevmodeOffset);
        DEVMODEA *dma;
        offset = (offset + 3) & ~3;
        pdvtd16->tdExtDevmodeOffset = offset;
        dma = (DEVMODEA *)(dst + offset);
        WideCharToMultiByte(CP_ACP, 0, dmw->dmDeviceName, CCHDEVICENAME,
                            (char *)dma->dmDeviceName, CCHDEVICENAME, NULL, NULL);
        dma->dmSpecVersion = dmw->dmSpecVersion;
        dma->dmDriverVersion = dmw->dmDriverVersion;
        dma->dmSize = sizeof(DEVMODEA);
        dma->dmDriverExtra = dmw->dmDriverExtra;
        dma->dmFields = dmw->dmFields;
        if (dmw->dmDriverExtra)
            memcpy(dma + 1, (const BYTE *)dmw + dmw->dmSize, dmw->dmDriverExtra);
    }
    return S_OK;
}

/***********************************************************************
 *           Internal / Misc OLE32 APIs (ole32.@)
 */
HRESULT WINAPI CheckInitDde(BOOL registering_server)
{
    TRACE("(%d)\n", registering_server);
    return S_OK;
}

void WINAPI CleanROTForApartment(void)
{
    TRACE("()\n");
}

void WINAPI ClipboardProcessUninitialize(void)
{
    TRACE("()\n");
}

HRESULT WINAPI CoAicGetTokenForCOM(HWND hwnd, void *a2, void *a3, void *a4, void *a5,
        void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p)\n",
          hwnd, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
    return E_NOTIMPL;
}

HRESULT WINAPI CoGetInterceptor(REFIID iid_intercepted, IUnknown *outer, REFIID iid, void **ppv)
{
    TRACE("(%s, %p, %s, %p)\n", debugstr_guid(iid_intercepted), outer, debugstr_guid(iid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    if (!iid_intercepted || !iid)
        return E_INVALIDARG;
    return E_NOINTERFACE;
}

HRESULT WINAPI CoGetInterceptorForOle32(REFIID iid_intercepted, IUnknown *outer, REFIID iid, void **ppv)
{
    return CoGetInterceptor(iid_intercepted, outer, iid, ppv);
}

HRESULT WINAPI CoGetInterceptorFromTypeInfo(REFIID iid_intercepted, IUnknown *outer,
        ITypeInfo *typeinfo, REFIID iid, void **ppv)
{
    TRACE("(%s, %p, %p, %s, %p)\n", debugstr_guid(iid_intercepted), outer, typeinfo, debugstr_guid(iid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    if (!iid_intercepted || !typeinfo || !iid)
        return E_INVALIDARG;
    return E_NOINTERFACE;
}

HRESULT WINAPI CoTryGetInterceptorForAppModelVirtualization(REFIID iid_intercepted, IUnknown *outer,
        REFIID iid, void **ppv)
{
    return CoGetInterceptor(iid_intercepted, outer, iid, ppv);
}

HRESULT WINAPI CoHandlePriorityEventsFromMessagePump(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CoSetMessageDispatcher(void *dispatcher)
{
    TRACE("(%p)\n", dispatcher);
    return S_OK;
}

HRESULT WINAPI CoInstall(IBindCtx *pbc, DWORD flags, uCLSSPEC *class_spec,
        QUERYCONTEXT *query, LPWSTR code_base)
{
    TRACE("(%p, %#lx, %p, %p, %s)\n", pbc, flags, class_spec, query, debugstr_w(code_base));
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStdProgressIndicator(HWND parent, LPCOLESTR title,
        IBindStatusCallback *caller, IBindStatusCallback **ppv)
{
    TRACE("(%p, %s, %p, %p)\n", parent, debugstr_w(title), caller, ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DdeBindToObject(LPCOLESTR file, REFCLSID clsid, BOOL package_link,
        REFIID iid, void **ppv)
{
    TRACE("(%s, %s, %d, %s, %p)\n", debugstr_w(file), debugstr_guid(clsid), package_link,
          debugstr_guid(iid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return E_NOTIMPL;
}

void WINAPI DeletePatternAndExtensionTables(void)
{
    TRACE("()\n");
}

HRESULT WINAPI DragDropSetFDT(void *fdt)
{
    TRACE("(%p)\n", fdt);
    return S_OK;
}

const WCHAR * WINAPI FindExt(const WCHAR *path)
{
    const WCHAR *dot = NULL;

    TRACE("(%s)\n", debugstr_w(path));
    if (!path)
        return NULL;

    for (; *path; path++)
    {
        if (*path == '.')
            dot = path;
        else if (*path == '\\' || *path == '/' || *path == ':')
            dot = NULL;
    }
    return dot;
}

HRESULT WINAPI GetObjectFromRotByPath(const WCHAR *path, IUnknown **ppv)
{
    IRunningObjectTable *rot;
    IMoniker *moniker;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_w(path), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    if (!path)
        return E_INVALIDARG;

    hr = GetRunningObjectTable(0, &rot);
    if (FAILED(hr))
        return hr;

    hr = CreateFileMoniker(path, &moniker);
    if (SUCCEEDED(hr))
    {
        hr = IRunningObjectTable_GetObject(rot, moniker, ppv);
        IMoniker_Release(moniker);
    }
    IRunningObjectTable_Release(rot);
    return hr;
}

HRESULT WINAPI MonikerLoadTypeLib(LPCOLESTR file, ITypeLib **typelib)
{
    TRACE("(%s, %p)\n", debugstr_w(file), typelib);
    if (!typelib)
        return E_POINTER;
    *typelib = NULL;
    if (!file)
        return E_INVALIDARG;
    return LoadTypeLib(file, typelib);
}

HRESULT WINAPI OleGetClipboardWithEnterpriseInfo(IDataObject **data_obj, LPWSTR *enterprise_id,
        DWORD *source_desc_flags, LPWSTR *data_desc, LPWSTR *app_desc)
{
    TRACE("(%p, %p, %p, %p, %p)\n", data_obj, enterprise_id, source_desc_flags, data_desc, app_desc);
    if (enterprise_id) *enterprise_id = NULL;
    if (source_desc_flags) *source_desc_flags = 0;
    if (data_desc) *data_desc = NULL;
    if (app_desc) *app_desc = NULL;
    return OleGetClipboard(data_obj);
}

HRESULT WINAPI OleGetPackageClipboardOwner(DWORD *owner)
{
    TRACE("(%p)\n", owner);
    if (!owner)
        return E_INVALIDARG;
    *owner = 0;
    return S_OK;
}

void WINAPI SetOleautModule(HMODULE module)
{
    TRACE("(%p)\n", module);
    InterlockedExchangePointer((void *volatile *)&g_oleaut_module, module);
}

void WINAPI SetWOWThunkGlobalPtr(void *ptr)
{
    TRACE("(%p)\n", ptr);
    InterlockedExchangePointer(&g_wow_thunk_global_ptr, ptr);
}

HRESULT WINAPI StdTypesGetClassObject(REFCLSID clsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(clsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI StdTypesRegisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI ComPs_NdrDllRegisterProxy(HMODULE hdll, const ProxyFileInfo **proxy_file_list,
        const CLSID *pclsid, const IID **iid_list, void *reserved)
{
    TRACE("(%p, %p, %s, %p, %p)\n", hdll, proxy_file_list, debugstr_guid(pclsid), iid_list, reserved);
    return NdrDllRegisterProxy(hdll, proxy_file_list, pclsid);
}

HRESULT WINAPI ComPs_NdrDllUnregisterProxy(HMODULE hdll, const ProxyFileInfo **proxy_file_list,
        const CLSID *pclsid, const IID **iid_list, void *reserved)
{
    TRACE("(%p, %p, %s, %p, %p)\n", hdll, proxy_file_list, debugstr_guid(pclsid), iid_list, reserved);
    return NdrDllUnregisterProxy(hdll, proxy_file_list, pclsid);
}
