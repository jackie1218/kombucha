/*
 * Copyright (C) 2002 Aric Stewart for CodeWeavers
 * Copyright (C) 2009 Damjan Jovanovic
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "objbase.h"
#include "sti.h"

#include "wine/asm.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(sti);

static const WCHAR registeredAppsLaunchPath[] =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\StillImage\\Registered Applications";

typedef struct _stillimage
{
    IUnknown IUnknown_inner;
    IStillImageW IStillImageW_iface;
    IUnknown *outer_unk;
    LONG ref;
} stillimage;

static inline stillimage *impl_from_IStillImageW(IStillImageW *iface)
{
    return CONTAINING_RECORD(iface, stillimage, IStillImageW_iface);
}

static HRESULT WINAPI stillimagew_QueryInterface(IStillImageW *iface, REFIID riid, void **ppvObject)
{
    stillimage *This = impl_from_IStillImageW(iface);
    TRACE("(%p %s %p)\n", This, debugstr_guid(riid), ppvObject);
    return IUnknown_QueryInterface(This->outer_unk, riid, ppvObject);
}

static ULONG WINAPI stillimagew_AddRef(IStillImageW *iface)
{
    stillimage *This = impl_from_IStillImageW(iface);
    return IUnknown_AddRef(This->outer_unk);
}

static ULONG WINAPI stillimagew_Release(IStillImageW *iface)
{
    stillimage *This = impl_from_IStillImageW(iface);
    return IUnknown_Release(This->outer_unk);
}

static HRESULT WINAPI stillimagew_Initialize(IStillImageW *iface, HINSTANCE hinst, DWORD dwVersion)
{
    stillimage *This = impl_from_IStillImageW(iface);
    TRACE("(%p, %p, 0x%lX)\n", This, hinst, dwVersion);
    return S_OK;
}

static HRESULT WINAPI stillimagew_GetDeviceList(IStillImageW *iface, DWORD dwType, DWORD dwFlags,
                                                DWORD *pdwItemsReturned, LPVOID *ppBuffer)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %lu, 0x%lX, %p, %p): stub\n", This, dwType, dwFlags, pdwItemsReturned, ppBuffer);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_GetDeviceInfo(IStillImageW *iface, LPWSTR pwszDeviceName,
                                                LPVOID *ppBuffer)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s, %p): stub\n", This, debugstr_w(pwszDeviceName), ppBuffer);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_CreateDevice(IStillImageW *iface, LPWSTR pwszDeviceName, DWORD dwMode,
                                               PSTIDEVICEW *pDevice, LPUNKNOWN pUnkOuter)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s, %lu, %p, %p): stub\n", This, debugstr_w(pwszDeviceName), dwMode, pDevice, pUnkOuter);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_GetDeviceValue(IStillImageW *iface, LPWSTR pwszDeviceName, LPWSTR pValueName,
                                                 LPDWORD pType, LPBYTE pData, LPDWORD cbData)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s, %s, %p, %p, %p): stub\n", This, debugstr_w(pwszDeviceName), debugstr_w(pValueName),
        pType, pData, cbData);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_SetDeviceValue(IStillImageW *iface, LPWSTR pwszDeviceName, LPWSTR pValueName,
                                                 DWORD type, LPBYTE pData, DWORD cbData)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s, %s, %lu, %p, %lu): stub\n", This, debugstr_w(pwszDeviceName), debugstr_w(pValueName),
        type, pData, cbData);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_GetSTILaunchInformation(IStillImageW *iface, LPWSTR pwszDeviceName,
                                                          DWORD *pdwEventCode, LPWSTR pwszEventName)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %p, %p, %p): stub\n", This, pwszDeviceName,
        pdwEventCode, pwszEventName);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_RegisterLaunchApplication(IStillImageW *iface, LPWSTR pwszAppName,
                                                            LPWSTR pwszCommandLine)
{
    static const WCHAR commandLineSuffix[] = L"/StiDevice:%1 /StiEvent:%2";
    HKEY registeredAppsKey = NULL;
    DWORD ret;
    HRESULT hr = S_OK;
    stillimage *This = impl_from_IStillImageW(iface);

    TRACE("(%p, %s, %s)\n", This, debugstr_w(pwszAppName), debugstr_w(pwszCommandLine));

    ret = RegCreateKeyW(HKEY_LOCAL_MACHINE, registeredAppsLaunchPath, &registeredAppsKey);
    if (ret == ERROR_SUCCESS)
    {
        size_t len = lstrlenW(pwszCommandLine) + 1 + lstrlenW(commandLineSuffix) + 1;
        WCHAR *value = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
        if (value)
        {
            swprintf(value, len, L"%s %s", pwszCommandLine, commandLineSuffix);
            ret = RegSetValueExW(registeredAppsKey, pwszAppName, 0,
                REG_SZ, (BYTE*)value, (lstrlenW(value)+1)*sizeof(WCHAR));
            if (ret != ERROR_SUCCESS)
                hr = HRESULT_FROM_WIN32(ret);
            HeapFree(GetProcessHeap(), 0, value);
        }
        else
            hr = E_OUTOFMEMORY;
        RegCloseKey(registeredAppsKey);
    }
    else
        hr = HRESULT_FROM_WIN32(ret);
    return hr;
}

static HRESULT WINAPI stillimagew_UnregisterLaunchApplication(IStillImageW *iface, LPWSTR pwszAppName)
{
    stillimage *This = impl_from_IStillImageW(iface);
    HKEY registeredAppsKey = NULL;
    DWORD ret;
    HRESULT hr = S_OK;

    TRACE("(%p, %s)\n", This, debugstr_w(pwszAppName));

    ret = RegCreateKeyW(HKEY_LOCAL_MACHINE, registeredAppsLaunchPath, &registeredAppsKey);
    if (ret == ERROR_SUCCESS)
    {
        ret = RegDeleteValueW(registeredAppsKey, pwszAppName);
        if (ret != ERROR_SUCCESS)
            hr = HRESULT_FROM_WIN32(ret);
        RegCloseKey(registeredAppsKey);
    }
    else
        hr = HRESULT_FROM_WIN32(ret);
    return hr;
}

static HRESULT WINAPI stillimagew_EnableHwNotifications(IStillImageW *iface, LPCWSTR pwszDeviceName,
                                                        BOOL bNewState)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s, %u): stub\n", This, debugstr_w(pwszDeviceName), bNewState);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_GetHwNotificationState(IStillImageW *iface, LPCWSTR pwszDeviceName,
                                                         BOOL *pbCurrentState)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s, %p): stub\n", This, debugstr_w(pwszDeviceName), pbCurrentState);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_RefreshDeviceBus(IStillImageW *iface, LPCWSTR pwszDeviceName)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s): stub\n", This, debugstr_w(pwszDeviceName));
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_LaunchApplicationForDevice(IStillImageW *iface, LPWSTR pwszDeviceName,
                                                             LPWSTR pwszAppName, LPSTINOTIFY pStiNotify)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %s, %s, %p): stub\n", This, debugstr_w(pwszDeviceName), debugstr_w(pwszAppName),
        pStiNotify);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_SetupDeviceParameters(IStillImageW *iface, PSTI_DEVICE_INFORMATIONW pDevInfo)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %p): stub\n", This, pDevInfo);
    return E_NOTIMPL;
}

static HRESULT WINAPI stillimagew_WriteToErrorLog(IStillImageW *iface, DWORD dwMessageType, LPCWSTR pszMessage)
{
    stillimage *This = impl_from_IStillImageW(iface);
    FIXME("(%p, %lu, %s): stub\n", This, dwMessageType, debugstr_w(pszMessage));
    return E_NOTIMPL;
}

static const struct IStillImageWVtbl stillimagew_vtbl =
{
    stillimagew_QueryInterface,
    stillimagew_AddRef,
    stillimagew_Release,
    stillimagew_Initialize,
    stillimagew_GetDeviceList,
    stillimagew_GetDeviceInfo,
    stillimagew_CreateDevice,
    stillimagew_GetDeviceValue,
    stillimagew_SetDeviceValue,
    stillimagew_GetSTILaunchInformation,
    stillimagew_RegisterLaunchApplication,
    stillimagew_UnregisterLaunchApplication,
    stillimagew_EnableHwNotifications,
    stillimagew_GetHwNotificationState,
    stillimagew_RefreshDeviceBus,
    stillimagew_LaunchApplicationForDevice,
    stillimagew_SetupDeviceParameters,
    stillimagew_WriteToErrorLog
};

static inline stillimage *impl_from_IUnknown(IUnknown *iface)
{
    return CONTAINING_RECORD(iface, stillimage, IUnknown_inner);
}

static HRESULT WINAPI Internal_QueryInterface(IUnknown *iface, REFIID riid, void **ppvObject)
{
    stillimage *This = impl_from_IUnknown(iface);

    TRACE("(%p %s %p)\n", This, debugstr_guid(riid), ppvObject);

    if (IsEqualGUID(riid, &IID_IUnknown))
        *ppvObject = iface;
    else if (IsEqualGUID(riid, &IID_IStillImageW))
        *ppvObject = &This->IStillImageW_iface;
    else
    {
        if (IsEqualGUID(riid, &IID_IStillImageA))
            FIXME("interface IStillImageA is unsupported on Windows Vista too, please report if it's needed\n");
        else
            FIXME("interface %s not implemented\n", debugstr_guid(riid));
        *ppvObject = NULL;
        return E_NOINTERFACE;
    }

    IUnknown_AddRef((IUnknown*) *ppvObject);
    return S_OK;
}

static ULONG WINAPI Internal_AddRef(IUnknown *iface)
{
    stillimage *This = impl_from_IUnknown(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI Internal_Release(IUnknown *iface)
{
    ULONG ref;
    stillimage *This = impl_from_IUnknown(iface);

    ref = InterlockedDecrement(&This->ref);
    if (ref == 0)
        HeapFree(GetProcessHeap(), 0, This);
    return ref;
}

static const struct IUnknownVtbl internal_unk_vtbl =
{
    Internal_QueryInterface,
    Internal_AddRef,
    Internal_Release
};

/******************************************************************************
 *           StiCreateInstanceA   (STI.@)
 */
HRESULT WINAPI StiCreateInstanceA(HINSTANCE hinst, DWORD dwVer, PSTIA *ppSti, LPUNKNOWN pUnkOuter)
{
    FIXME("(%p, %lu, %p, %p): stub, unimplemented on Windows Vista too, please report if it's needed\n", hinst, dwVer, ppSti, pUnkOuter);
    return STG_E_UNIMPLEMENTEDFUNCTION;
}

/******************************************************************************
 *           StiCreateInstanceW   (STI.@)
 */
HRESULT WINAPI StiCreateInstanceW(HINSTANCE hinst, DWORD dwVer, PSTIW *ppSti, LPUNKNOWN pUnkOuter)
{
    stillimage *This;
    HRESULT hr;

    TRACE("(%p, %lu, %p, %p)\n", hinst, dwVer, ppSti, pUnkOuter);

    This = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(stillimage));
    if (This)
    {
        This->IStillImageW_iface.lpVtbl = &stillimagew_vtbl;
        This->IUnknown_inner.lpVtbl = &internal_unk_vtbl;
        if (pUnkOuter)
            This->outer_unk = pUnkOuter;
        else
            This->outer_unk = &This->IUnknown_inner;
        This->ref = 1;

        hr = IStillImage_Initialize(&This->IStillImageW_iface, hinst, dwVer);
        if (SUCCEEDED(hr))
        {
            if (pUnkOuter)
                *ppSti = (IStillImageW*) &This->IUnknown_inner;
            else
                *ppSti = &This->IStillImageW_iface;
        }
    }
    else
        hr = E_OUTOFMEMORY;

    return hr;
}

/******************************************************************************
 *           MigrateRegisteredSTIAppsForWIAEvents   (STI.@)
 */
void WINAPI MigrateRegisteredSTIAppsForWIAEvents(HWND hwnd, HINSTANCE hinst,
        LPCWSTR cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
}

#ifdef _WIN64
#define STI_SELECT_DEVICE_DIALOG2_SIZE 0x30
#else
#define STI_SELECT_DEVICE_DIALOG2_SIZE 0x1c
#endif

/******************************************************************************
 *           SelectDeviceDialog2   (STI.@)
 */
HRESULT WINAPI SelectDeviceDialog2(void *params)
{
    FIXME("(%p): stub\n", params);
    if (!params)
        return E_POINTER;
    if (*(const DWORD *)params != STI_SELECT_DEVICE_DIALOG2_SIZE)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

typedef struct _STI_BUFFER
{
    void *ptr;
    UINT size;
} STI_BUFFER;

typedef struct _STI_BUFFER_CHAIN
{
    LIST_ENTRY head;
} STI_BUFFER_CHAIN;

typedef struct _STI_BUFFER_CHAIN_ITEM
{
    STI_BUFFER base;
    LIST_ENTRY list;
    DWORD used;
} STI_BUFFER_CHAIN_ITEM;

static BOOL buffer_alloc(STI_BUFFER *this, UINT size)
{
    this->ptr = LocalAlloc(LPTR, size);
    if (!this->ptr)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    this->size = size;
    return TRUE;
}

DEFINE_THISCALL_WRAPPER(BUFFER_ctor, 8)
STI_BUFFER * __thiscall BUFFER_ctor(STI_BUFFER *this, UINT size)
{
    TRACE("(%p, %u)\n", this, size);
    this->ptr = NULL;
    this->size = 0;
    if (size)
        buffer_alloc(this, size);
    return this;
}

DEFINE_THISCALL_WRAPPER(BUFFER_default_ctor, 4)
void __thiscall BUFFER_default_ctor(STI_BUFFER *this)
{
    TRACE("(%p)\n", this);
    this->ptr = NULL;
    this->size = 0;
}

DEFINE_THISCALL_WRAPPER(BUFFER_dtor, 4)
void __thiscall BUFFER_dtor(STI_BUFFER *this)
{
    TRACE("(%p)\n", this);
    if (this->ptr)
        LocalFree(this->ptr);
}

DEFINE_THISCALL_WRAPPER(BUFFER_QueryPtr, 4)
void * __thiscall BUFFER_QueryPtr(const STI_BUFFER *this)
{
    TRACE("(%p)\n", this);
    return this->ptr;
}

DEFINE_THISCALL_WRAPPER(BUFFER_QuerySize, 4)
UINT __thiscall BUFFER_QuerySize(const STI_BUFFER *this)
{
    TRACE("(%p)\n", this);
    return this->size;
}

DEFINE_THISCALL_WRAPPER(BUFFER_CHAIN_ctor, 4)
STI_BUFFER_CHAIN * __thiscall BUFFER_CHAIN_ctor(STI_BUFFER_CHAIN *this)
{
    TRACE("(%p)\n", this);
    this->head.Flink = &this->head;
    this->head.Blink = &this->head;
    return this;
}

DEFINE_THISCALL_WRAPPER(BUFFER_CHAIN_dtor, 4)
DWORD __thiscall BUFFER_CHAIN_dtor(STI_BUFFER_CHAIN *this)
{
    DWORD total = 0;
    LIST_ENTRY *entry;

    TRACE("(%p)\n", this);

    while (this->head.Flink && this->head.Flink != &this->head)
    {
        STI_BUFFER_CHAIN_ITEM *item;
        entry = this->head.Flink;
        item = CONTAINING_RECORD(entry, STI_BUFFER_CHAIN_ITEM, list);
        if (entry->Blink) entry->Blink->Flink = entry->Flink;
        if (entry->Flink) entry->Flink->Blink = entry->Blink;
        entry->Flink = NULL;
        entry->Blink = NULL;
        total += item->base.size;
        if (item->base.ptr)
        {
            LocalFree(item->base.ptr);
            item->base.ptr = NULL;
            item->base.size = 0;
        }
    }
    return total;
}

DEFINE_THISCALL_WRAPPER(BUFFER_CHAIN_ITEM_ctor, 8)
STI_BUFFER_CHAIN_ITEM * __thiscall BUFFER_CHAIN_ITEM_ctor(STI_BUFFER_CHAIN_ITEM *this, UINT size)
{
    TRACE("(%p, %u)\n", this, size);
    BUFFER_ctor(&this->base, size);
    this->list.Flink = NULL;
    this->used = 0;
    return this;
}

DEFINE_THISCALL_WRAPPER(BUFFER_CHAIN_ITEM_default_ctor, 4)
void __thiscall BUFFER_CHAIN_ITEM_default_ctor(STI_BUFFER_CHAIN_ITEM *this)
{
    TRACE("(%p)\n", this);
    this->base.ptr = NULL;
    this->base.size = 0;
    this->list.Flink = NULL;
    this->used = 0;
}

DEFINE_THISCALL_WRAPPER(BUFFER_CHAIN_ITEM_dtor, 4)
void __thiscall BUFFER_CHAIN_ITEM_dtor(STI_BUFFER_CHAIN_ITEM *this)
{
    TRACE("(%p)\n", this);
    if (this->list.Flink)
    {
        if (this->list.Blink) this->list.Blink->Flink = this->list.Flink;
        this->list.Flink->Blink = this->list.Blink;
    }
    BUFFER_dtor(&this->base);
}

DEFINE_THISCALL_WRAPPER(BUFFER_CHAIN_ITEM_QueryUsed, 4)
DWORD __thiscall BUFFER_CHAIN_ITEM_QueryUsed(const STI_BUFFER_CHAIN_ITEM *this)
{
    TRACE("(%p)\n", this);
    return this->used;
}

DEFINE_THISCALL_WRAPPER(BUFFER_CHAIN_ITEM_SetUsed, 8)
void __thiscall BUFFER_CHAIN_ITEM_SetUsed(STI_BUFFER_CHAIN_ITEM *this, DWORD used)
{
    TRACE("(%p, %lu)\n", this, used);
    this->used = used;
}
