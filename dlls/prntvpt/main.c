/*
 * Print Ticket Services Module
 *
 * Copyright 2014 Jactry Zeng for CodeWeavers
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

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winspool.h"
#include "objbase.h"
#include "prntvpt.h"
#include "wine/debug.h"

#include "prntvpt_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(prntvpt);

HRESULT WINAPI PTReleaseMemory(PVOID mem)
{
    free(mem);
    return S_OK;
}

HRESULT WINAPI PTQuerySchemaVersionSupport(PCWSTR printer, DWORD *version)
{
    FIXME("stub:%s %p\n", debugstr_w(printer), version);
    return E_NOTIMPL;
}

HRESULT WINAPI PTCloseProvider(HPTPROVIDER provider)
{
    struct prn_provider *prov = (struct prn_provider *)provider;

    TRACE("%p\n", provider);

    if (!is_valid_provider(provider))
        return E_HANDLE;

    prov->owner = 0;
    free(prov->name);
    ClosePrinter(prov->hprn);
    free(prov);

    return S_OK;
}

HRESULT WINAPI PTOpenProvider(PCWSTR printer, DWORD version, HPTPROVIDER *provider)
{
    DWORD used_version;

    TRACE("%s, %ld, %p\n", debugstr_w(printer), version, provider);

    if (version != 1) return E_INVALIDARG;

    return PTOpenProviderEx(printer, 1, 1, provider, &used_version);
}

HRESULT WINAPI PTOpenProviderEx(const WCHAR *printer, DWORD max_version, DWORD pref_version, HPTPROVIDER *provider, DWORD *used_version)
{
    struct prn_provider *prov;

    TRACE("%s, %ld, %ld, %p, %p\n", debugstr_w(printer), max_version, pref_version, provider, used_version);

    if (!max_version || !provider || !used_version)
        return E_INVALIDARG;

    prov = malloc(sizeof(*prov));
    if (!prov) return E_OUTOFMEMORY;

    if (!OpenPrinterW((LPWSTR)printer, &prov->hprn, NULL))
    {
        free(prov);
        return HRESULT_FROM_WIN32(GetLastError());
    }

    prov->name = wcsdup(printer);
    prov->owner = GetCurrentThreadId();
    *provider = (HPTPROVIDER)prov;
    *used_version = 1;

    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **out)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(clsid), debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI PTGetPrintDeviceCapabilities(HPTPROVIDER provider, IStream *ticket,
        IStream *capabilities, BSTR *error_msg)
{
    FIXME("(%p, %p, %p, %p): stub\n", provider, ticket, capabilities, error_msg);
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI PTGetPrintDeviceResources(HPTPROVIDER provider, LPCWSTR locale_name,
        IStream *ticket, IStream *resources, BSTR *error_msg)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", provider, debugstr_w(locale_name), ticket, resources, error_msg);
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ConvertDevModeToPrintTicketThunk(HPTPROVIDER provider, BYTE *devmode, ULONG size,
        void *scope, IStream *ticket)
{
    FIXME("(%p, %p, %lu, %p, %p): stub\n", provider, devmode, size, scope, ticket);
    return E_NOTIMPL;
}

HRESULT WINAPI ConvertPrintTicketToDevModeThunk(HPTPROVIDER provider, IStream *ticket,
        DWORD base_type, DWORD scope, ULONG *devmode_size, BYTE **devmode, BSTR *error_msg)
{
    FIXME("(%p, %p, %lu, %lu, %p, %p, %p): stub\n", provider, ticket, base_type, scope,
            devmode_size, devmode, error_msg);
    if (devmode_size) *devmode_size = 0;
    if (devmode) *devmode = NULL;
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetDeviceDefaultPrintTicketThunk(HPTPROVIDER provider, ULONG *size, BYTE **ticket)
{
    FIXME("(%p, %p, %p): stub\n", provider, size, ticket);
    if (size) *size = 0;
    if (ticket) *ticket = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetDeviceNamespacesThunk(HPTPROVIDER provider, ULONG *size, BSTR *namespaces)
{
    FIXME("(%p, %p, %p): stub\n", provider, size, namespaces);
    if (size) *size = 0;
    if (namespaces) *namespaces = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPrintCapabilitiesThunk(HPTPROVIDER provider, IStream *ticket,
        IStream *capabilities, BSTR *error_msg, void *reserved)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", provider, ticket, capabilities, error_msg, reserved);
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPrintDeviceCapabilitiesThunk(HPTPROVIDER provider, IStream *ticket,
        IStream *capabilities, BSTR *error_msg, void *reserved)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", provider, ticket, capabilities, error_msg, reserved);
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPrintDeviceCapabilitiesThunk2(HPTPROVIDER provider, BYTE *ticket, ULONG ticket_size,
        BYTE **caps, ULONG *caps_size, BSTR *error_msg)
{
    FIXME("(%p, %p, %lu, %p, %p, %p): stub\n", provider, ticket, ticket_size, caps, caps_size, error_msg);
    if (caps) *caps = NULL;
    if (caps_size) *caps_size = 0;
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPrintDeviceResourcesThunk(HPTPROVIDER provider, LPCWSTR locale_name,
        IStream *ticket, IStream *resources, BSTR *error_msg, void *reserved)
{
    FIXME("(%p, %s, %p, %p, %p, %p): stub\n", provider, debugstr_w(locale_name),
            ticket, resources, error_msg, reserved);
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPrintDeviceResourcesThunk2(HPTPROVIDER provider, LPCWSTR locale_name,
        BYTE *ticket, ULONG ticket_size, BYTE **resources, ULONG *resources_size, BSTR *error_msg)
{
    FIXME("(%p, %s, %p, %lu, %p, %p, %p): stub\n", provider, debugstr_w(locale_name),
            ticket, ticket_size, resources, resources_size, error_msg);
    if (resources) *resources = NULL;
    if (resources_size) *resources_size = 0;
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

DWORD WINAPI GetSchemaVersionThunk(LPCWSTR printer_name)
{
    DWORD version = 1;
    TRACE("(%s)\n", debugstr_w(printer_name));
    PTQuerySchemaVersionSupport(printer_name, &version);
    return version;
}

HRESULT WINAPI MergeAndValidatePrintTicketThunk(HPTPROVIDER provider, IStream *base_ticket,
        IStream *delta_ticket, DWORD scope, IStream *result_ticket, BSTR *error_msg, void *reserved)
{
    FIXME("(%p, %p, %p, %lu, %p, %p, %p): stub\n", provider, base_ticket, delta_ticket,
            scope, result_ticket, error_msg, reserved);
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MergeAndValidatePrintTicketThunk2(HPTPROVIDER provider, BYTE *base_ticket,
        ULONG base_size, BYTE *delta_ticket, ULONG delta_size, DWORD scope,
        BYTE **result_ticket, ULONG *result_size, BSTR *error_msg)
{
    FIXME("(%p, %p, %lu, %p, %lu, %lu, %p, %p, %p): stub\n", provider, base_ticket, base_size,
            delta_ticket, delta_size, scope, result_ticket, result_size, error_msg);
    if (result_ticket) *result_ticket = NULL;
    if (result_size) *result_size = 0;
    if (error_msg) *error_msg = NULL;
    return E_NOTIMPL;
}
