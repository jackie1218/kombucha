/*
 * Application Experience Program Inventory Client (aepic.dll)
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(aepic);

struct aepic_session
{
    DWORD type;
    void *data;
};

HRESULT WINAPI AepicOrd100(void *param1, void *param2, void **session_out, DWORD version)
{
    struct aepic_session *session;

    TRACE("(%p, %p, %p, %lu)\n", param1, param2, session_out, version);

    if (version != 2)
        return E_NOINTERFACE;

    if (!session_out)
        return E_INVALIDARG;

    *session_out = NULL;

    session = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*session));
    if (!session)
        return E_OUTOFMEMORY;

    session->type = 1;
    session->data = NULL;
    *session_out = session;
    return S_OK;
}

HRESULT WINAPI AepicOrd101(void *session_ptr)
{
    struct aepic_session *session = session_ptr;

    TRACE("(%p)\n", session_ptr);

    if (!session)
        return E_INVALIDARG;

    HeapFree(GetProcessHeap(), 0, session);
    return S_OK;
}

HRESULT WINAPI AepicOrd102(void *session, void *query, void *param3, void **result)
{
    TRACE("(%p, %p, %p, %p)\n", session, query, param3, result);

    if (!session || !query)
        return E_INVALIDARG;

    if (result)
        *result = NULL;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI AepicOrd103(void *session, void *param2)
{
    TRACE("(%p, %p)\n", session, param2);

    if (!session || !param2)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI AepicOrd104(void *session, void *p2, void *p3, void *p4, void *p5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", session, p2, p3, p4, p5);

    if (!session)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI AepicOrd105(void *session, void *p2, void *p3, void *p4, void *p5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", session, p2, p3, p4, p5);

    if (!session)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI AepicOrd106(void *session, void *p2, void *p3, void *p4, void *p5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", session, p2, p3, p4, p5);

    if (!session)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI AepicOrd107(void *session, void *p2, void *p3, void *p4, void *p5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", session, p2, p3, p4, p5);

    if (!session)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI AepicOrd108(void *session, void *p2, void *p3, void *p4, void *p5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", session, p2, p3, p4, p5);

    if (!session)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI AepicOrd109(void *session, void *p2, void *p3, void *p4, void *p5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", session, p2, p3, p4, p5);

    if (!session)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI GetAppInventoryCore(void *p1, void *p2, void **out)
{
    TRACE("(%p, %p, %p)\n", p1, p2, out);

    if (out)
        *out = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI GetPrivacyLevel(DWORD *level)
{
    TRACE("(%p)\n", level);

    if (level)
        *level = 0;

    return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);
}

HRESULT WINAPI UpdateSoftwareInventoryTC2(void *p1, void *p2, void *p3, void *p4)
{
    TRACE("(%p, %p, %p, %p)\n", p1, p2, p3, p4);
    return E_NOTIMPL;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetActivationFactory(void *classid, void **factory)
{
    TRACE("(%p, %p)\n", classid, factory);

    if (!factory)
        return E_INVALIDARG;

    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

void WINAPI PicAmiClose(void *handle)
{
    TRACE("(%p)\n", handle);
}

DWORD WINAPI PicAmiInitialize(void *param)
{
    TRACE("(%p)\n", param);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

HRESULT WINAPI PicFreeFileInfo(void *file_info)
{
    TRACE("(%p)\n", file_info);

    if (!file_info)
        return E_INVALIDARG;

    HeapFree(GetProcessHeap(), 0, file_info);
    return S_OK;
}

HRESULT WINAPI PicRetrieveFileInfo(LPCWSTR file_path, DWORD flags, void **file_info)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_w(file_path), flags, file_info);

    if (!file_path || !file_info)
        return E_INVALIDARG;

    *file_info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI PicRetrieveFileInfoAppx(LPCWSTR file_path, DWORD flags, void *package_info, void **file_info)
{
    TRACE("(%s, %#lx, %p, %p)\n", debugstr_w(file_path), flags, package_info, file_info);

    if (!file_path || !file_info)
        return E_INVALIDARG;

    *file_info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI PicRetrieveFileLastRunTime(LPCWSTR file_path, FILETIME *last_run)
{
    TRACE("(%s, %p)\n", debugstr_w(file_path), last_run);
    return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);
}

HRESULT WINAPI PicUpdateFileLastRunTime(LPCWSTR file_path)
{
    TRACE("(%s)\n", debugstr_w(file_path));
    return HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);

    return TRUE;
}
