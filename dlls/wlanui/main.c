/*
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

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wlanui);

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **out)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(clsid), debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

void WINAPI WLFreeProfile(void *profile)
{
    TRACE("(%p)\n", profile);
    HeapFree(GetProcessHeap(), 0, profile);
}

void WINAPI WLFreeProfileXml(void *xml)
{
    TRACE("(%p)\n", xml);
    HeapFree(GetProcessHeap(), 0, xml);
}

DWORD WINAPI WLInvokeProfileUI(HWND hwnd, const GUID *interface_guid, LPCWSTR profile_name,
        DWORD page_type, DWORD flags, void *reserved1, void *reserved2, void *reserved3,
        DWORD *reason_code)
{
    FIXME("(%p, %s, %s, %lu, %#lx, %p, %p, %p, %p): stub\n", hwnd, debugstr_guid(interface_guid),
            debugstr_w(profile_name), page_type, flags, reserved1, reserved2, reserved3, reason_code);
    if (reason_code) *reason_code = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI WLInvokeProfileUIFromXMLFile(HWND hwnd, LPCWSTR xml_path, DWORD page_type,
        DWORD flags, void *p5, void *p6, void *p7, void *p8, void *p9, void *p10, DWORD *reason_code)
{
    FIXME("(%p, %s, %lu, %#lx, %p): stub\n", hwnd, debugstr_w(xml_path), page_type, flags, reason_code);
    if (reason_code) *reason_code = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI WlanUIEditProfile(DWORD client_version, LPCWSTR profile_name, const GUID *interface_guid,
        HWND hwnd, DWORD page_type, void *reserved, DWORD *reason_code)
{
    FIXME("(%lu, %s, %s, %p, %lu, %p, %p): stub\n", client_version, debugstr_w(profile_name),
            debugstr_guid(interface_guid), hwnd, page_type, reserved, reason_code);
    if (reason_code) *reason_code = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}
