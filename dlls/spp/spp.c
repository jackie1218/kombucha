/*
 * System Protection Platform (spp.dll)
 *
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
#include "winerror.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(spp);

typedef struct _SPP_BAD_WRITER_PROP
{
    GUID writer_id;
    GUID instance_id;
    LPWSTR writer_name;
    HRESULT failure_hr;
    DWORD state;
    DWORD reserved[4];
} SPP_BAD_WRITER_PROP;

typedef struct _SPP_CLIENT_PROP
{
    LPWSTR name;
    DWORD version;
    DWORD flags;
    void *extra;
} SPP_CLIENT_PROP;

typedef struct _SPP_METADATA_PROP
{
    LPWSTR key;
    LPWSTR value;
} SPP_METADATA_PROP;

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_INVALIDARG;

    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

void WINAPI SppFreeBadWritersArray(ULONG count, void **array)
{
    TRACE("(%lu, %p)\n", count, array);

    if (!array || !*array)
        return;

    CoTaskMemFree(*array);
    *array = NULL;
}

void WINAPI SppFreeClientPropArray(ULONG count, void **array)
{
    TRACE("(%lu, %p)\n", count, array);

    if (!array || !*array)
        return;

    CoTaskMemFree(*array);
    *array = NULL;
}

void WINAPI SppFreeExternalGroupPropArray(ULONG count, void **array)
{
    TRACE("(%lu, %p)\n", count, array);

    if (!array || !*array)
        return;

    CoTaskMemFree(*array);
    *array = NULL;
}

void WINAPI SppFreeGroupPropArray(ULONG count, void **array)
{
    TRACE("(%lu, %p)\n", count, array);

    if (!array || !*array)
        return;

    CoTaskMemFree(*array);
    *array = NULL;
}

void WINAPI SppFreeMetadataProp(void *prop)
{
    TRACE("(%p)\n", prop);
    /* Clean-room no-op for caller-owned metadata struct */
}

void WINAPI SxTracerDebuggerBreak(void)
{
    TRACE("()\n");
}

HRESULT WINAPI SxTracerGetThreadContextDebug(void **context)
{
    TRACE("(%p)\n", context);

    if (context)
        *context = NULL;

    return E_FAIL;
}

HRESULT WINAPI SxTracerGetThreadContextRetail(void **context)
{
    TRACE("(%p)\n", context);

    if (!context)
        return E_INVALIDARG;

    *context = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI SxTracerShouldTrackFailure(HRESULT hr)
{
    TRACE("(%#lx)\n", hr);
    return FALSE;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);

    return TRUE;
}
