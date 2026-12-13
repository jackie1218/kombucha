/*
 * Active Directory Property Pages Helper (dsprop.dll)
 *
 * Copyright 2026 Kombucha Contributors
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
#include "winuser.h"
#include "winerror.h"
#include "objbase.h"
#include "activeds.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dsprop);

typedef struct _ADSPROPINITPARAMS
{
    DWORD dwSize;
    DWORD dwFlags;
    HRESULT hr;
    IDirectoryObject *pDsObj;
    LPWSTR pwzCN;
    PADS_ATTR_INFO pWritableAttrs;
} ADSPROPINITPARAMS, *PADSPROPINITPARAMS;

typedef struct _ADSPROPERROR
{
    HWND hwndPage;
    PWSTR pszPageTitle;
    PWSTR pszObjPath;
    PWSTR pszObjClass;
    HRESULT hr;
    PWSTR pszError;
} ADSPROPERROR, *PADSPROPERROR;

BOOL WINAPI ADsPropCheckIfWritable(const WCHAR *attr, const PADS_ATTR_INFO writable_attrs)
{
    DWORD i;

    TRACE("(%s, %p)\n", debugstr_w(attr), writable_attrs);

    if (!attr || !writable_attrs || !writable_attrs->pADsValues)
        return FALSE;

    for (i = 0; i < writable_attrs->dwNumValues; i++)
    {
        const ADSVALUE *val = &writable_attrs->pADsValues[i];
        const WCHAR *name = NULL;

        if (val->dwType == ADSTYPE_CASE_IGNORE_STRING)
            name = val->CaseIgnoreString;
        else if (val->dwType == ADSTYPE_CASE_EXACT_STRING)
            name = val->CaseExactString;
        else if (val->dwType == ADSTYPE_PRINTABLE_STRING)
            name = val->PrintableString;

        if (name && !wcsicmp(attr, name))
            return TRUE;
    }

    return FALSE;
}

HRESULT WINAPI ADsPropCreateNotifyObj(IDataObject *data_obj, WCHAR *ads_obj_name, HWND *notify_hwnd)
{
    FIXME("(%p, %s, %p) stub\n", data_obj, debugstr_w(ads_obj_name), notify_hwnd);

    if (!notify_hwnd) return E_INVALIDARG;
    *notify_hwnd = NULL;
    if (!data_obj || !ads_obj_name) return E_INVALIDARG;

    return E_NOTIMPL;
}

BOOL WINAPI ADsPropGetInitInfo(HWND notify_hwnd, PADSPROPINITPARAMS init_params)
{
    FIXME("(%p, %p) stub\n", notify_hwnd, init_params);

    if (!notify_hwnd || !init_params || init_params->dwSize < sizeof(*init_params))
        return FALSE;

    init_params->hr = E_NOTIMPL;
    init_params->pDsObj = NULL;
    init_params->pwzCN = NULL;
    init_params->pWritableAttrs = NULL;
    return FALSE;
}

BOOL WINAPI ADsPropSendErrorMessage(HWND notify_hwnd, PADSPROPERROR error_info)
{
    FIXME("(%p, %p) stub\n", notify_hwnd, error_info);

    if (!notify_hwnd || !error_info)
        return FALSE;

    return FALSE;
}

BOOL WINAPI ADsPropSetHwnd(HWND notify_hwnd, HWND page_hwnd)
{
    FIXME("(%p, %p) stub\n", notify_hwnd, page_hwnd);

    if (!notify_hwnd || !page_hwnd)
        return FALSE;

    return FALSE;
}

BOOL WINAPI ADsPropSetHwndWithTitle(HWND notify_hwnd, HWND page_hwnd, WCHAR *title)
{
    FIXME("(%p, %p, %s) stub\n", notify_hwnd, page_hwnd, debugstr_w(title));

    if (!notify_hwnd || !page_hwnd)
        return FALSE;

    return FALSE;
}

BOOL WINAPI ADsPropShowErrorDialog(HWND notify_hwnd, HWND page_hwnd)
{
    FIXME("(%p, %p) stub\n", notify_hwnd, page_hwnd);

    if (!notify_hwnd)
        return FALSE;

    return FALSE;
}

BOOL WINAPI CheckADsError(HRESULT *phr, BOOL ignore_attr_not_found, const char *file,
                          int line, HWND hwnd)
{
    TRACE("(%p, %d, %s, %d, %p)\n", phr, ignore_attr_not_found, debugstr_a(file), line, hwnd);

    if (!phr) return TRUE;
    if (SUCCEEDED(*phr)) return TRUE;
    if (ignore_attr_not_found &&
        (*phr == E_ADS_PROPERTY_NOT_FOUND ||
         *phr == HRESULT_FROM_WIN32(ERROR_DS_NO_ATTRIBUTE_OR_VALUE)))
    {
        return TRUE;
    }

    WARN("ADs error %#lx at %s:%d\n", *phr, debugstr_a(file), line);
    return FALSE;
}

HRESULT WINAPI CrackName(WCHAR *name, WCHAR **result, DWORD flags, HWND hwnd)
{
    FIXME("(%s, %p, %#lx, %p) stub\n", debugstr_w(name), result, flags, hwnd);

    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!name) return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI DSPROP_GetGCSearchOnDomain(const WCHAR *domain, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(domain), debugstr_guid(riid), ppv);

    if (!ppv) return E_INVALIDARG;
    *ppv = NULL;
    return E_NOTIMPL;
}

void WINAPI ErrMsg(UINT msg_id, HWND hwnd)
{
    FIXME("(%u, %p) stub\n", msg_id, hwnd);
}

void WINAPI ErrMsgParam(UINT msg_id, LPARAM param, HWND hwnd)
{
    FIXME("(%u, %#Ix, %p) stub\n", msg_id, param, hwnd);
}

HWND WINAPI FindSheet(const WCHAR *name)
{
    FIXME("(%s) stub\n", debugstr_w(name));
    if (!name || !name[0]) return NULL;
    return NULL;
}

int WINAPI MsgBox(UINT msg_id, HWND hwnd)
{
    FIXME("(%u, %p) stub\n", msg_id, hwnd);
    return IDOK;
}

void WINAPI ReportError(HRESULT hr, int title_id, HWND hwnd)
{
    FIXME("(%#lx, %d, %p) stub\n", hr, title_id, hwnd);
}

void WINAPI Smart_PADS_ATTR_INFO__Empty(PADS_ATTR_INFO *smart_ptr)
{
    TRACE("(%p)\n", smart_ptr);

    if (smart_ptr && *smart_ptr)
    {
        FreeADsMem(*smart_ptr);
        *smart_ptr = NULL;
    }
}

BOOL WINAPI BringSheetToForeground(const WCHAR *name, BOOL activate)
{
    FIXME("(%s, %d) stub\n", debugstr_w(name), activate);
    return FALSE;
}

BOOL WINAPI IsSheetAlreadyUp(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    return FindSheet(name) != NULL;
}

HRESULT WINAPI PostADsPropSheet(HWND parent, IDataObject *data_obj, HWND notify_hwnd,
                                const WCHAR *title)
{
    FIXME("(%p, %p, %p, %s) stub\n", parent, data_obj, notify_hwnd, debugstr_w(title));
    return E_NOTIMPL;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv) return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    FIXME("() stub\n");
    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
