/*
* Copyright 2026 Alistair Leslie-Hughes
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
#include "winsock2.h"

#include "ndfapi.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ndfapi);

STDAPI NdfCloseIncident(NDFHANDLE handle)
{
    FIXME("%p\n", handle);

    return E_NOTIMPL;
}

STDAPI NdfCreateConnectivityIncident(NDFHANDLE *handle)
{
    FIXME("%p\n", handle);

    return E_NOTIMPL;
}

STDAPI NdfCreateWebIncident(LPCWSTR url, NDFHANDLE *handle)
{
    FIXME("%s, %p\n", debugstr_w(url), handle);

    return E_NOTIMPL;
}

STDAPI NdfCreateWinSockIncident(SOCKET sock, LPCWSTR host, USHORT port, LPCWSTR appId, SID *userId, NDFHANDLE *handle)
{
    FIXME("%Ix, %s, %s, %p, %p\n", sock, debugstr_w(host), debugstr_w(appId), userId, handle);

    return E_NOTIMPL;
}

STDAPI NdfDiagnoseIncident(NDFHANDLE handle, ULONG *count, RootCauseInfo **causes, DWORD wait, DWORD flags)
{
    FIXME("%p, %p, %p, %ld, %ld\n", handle, count, causes, wait, flags);

    return E_NOTIMPL;
}

STDAPI NdfExecuteDiagnosis(NDFHANDLE handle, HWND hwnd)
{
    FIXME("%p, %p\n", handle, hwnd);

    return E_NOTIMPL;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv) return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

STDAPI NdfCancelIncident(NDFHANDLE handle)
{
    FIXME("(%p) stub\n", handle);
    return E_NOTIMPL;
}

STDAPI NdfCreateDNSIncident(LPCWSTR hostname, WORD query_type, NDFHANDLE *handle)
{
    FIXME("(%s, %u, %p) stub\n", debugstr_w(hostname), query_type, handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfCreateGroupingIncident(LPCWSTR cloud_name, LPCWSTR group_name, LPCWSTR identity,
        LPCWSTR invitation, const SOCKET_ADDRESS_LIST *addresses, LPCWSTR app_id, NDFHANDLE *handle)
{
    FIXME("(%s, %s, %s, %s, %p, %s, %p) stub\n", debugstr_w(cloud_name), debugstr_w(group_name),
          debugstr_w(identity), debugstr_w(invitation), addresses, debugstr_w(app_id), handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfCreateInboundIncident(LPCWSTR app_id, LPCWSTR service_id, SID *user_id,
        const SOCKADDR_STORAGE *local_addr, IPPROTO protocol, DWORD flags, NDFHANDLE *handle)
{
    FIXME("(%s, %s, %p, %p, %d, %#lx, %p) stub\n", debugstr_w(app_id), debugstr_w(service_id),
          user_id, local_addr, protocol, flags, handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfCreateIncident(LPCWSTR helper_class_name, ULONG count, void *attributes, NDFHANDLE *handle)
{
    FIXME("(%s, %lu, %p, %p) stub\n", debugstr_w(helper_class_name), count, attributes, handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfCreateNetConnectionIncident(NDFHANDLE *handle, GUID id)
{
    FIXME("(%p, %s) stub\n", handle, debugstr_guid(&id));
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfCreatePnrpIncident(LPCWSTR cloud_name, LPCWSTR peer_name, BOOL diagnose_publish,
        LPCWSTR app_id, NDFHANDLE *handle)
{
    FIXME("(%s, %s, %d, %s, %p) stub\n", debugstr_w(cloud_name), debugstr_w(peer_name),
          diagnose_publish, debugstr_w(app_id), handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfCreateSharingIncident(LPCWSTR unc_path, NDFHANDLE *handle)
{
    FIXME("(%s, %p) stub\n", debugstr_w(unc_path), handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfCreateWebIncidentEx(LPCWSTR url, BOOL use_winhttp, LPCWSTR module_name, NDFHANDLE *handle)
{
    FIXME("(%s, %d, %s, %p) stub\n", debugstr_w(url), use_winhttp, debugstr_w(module_name), handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

STDAPI NdfGetTraceFile(NDFHANDLE handle, LPCWSTR *trace_file_location)
{
    FIXME("(%p, %p) stub\n", handle, trace_file_location);
    if (trace_file_location) *trace_file_location = NULL;
    return E_NOTIMPL;
}

STDAPI NdfRepairIncident(NDFHANDLE handle, RepairInfoEx *repair_ex, DWORD wait)
{
    FIXME("(%p, %p, %lu) stub\n", handle, repair_ex, wait);
    return E_NOTIMPL;
}

STDAPI NdfRepairIncidentEx(NDFHANDLE handle, RepairInfoEx *repair_ex, DWORD wait, DWORD flags)
{
    FIXME("(%p, %p, %lu, %#lx) stub\n", handle, repair_ex, wait, flags);
    return E_NOTIMPL;
}

void WINAPI NdfRunDllDiagnoseIncident(HWND hwnd, HINSTANCE inst, LPSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, inst, debugstr_a(cmdline), show);
}

void WINAPI NdfRunDllDiagnoseNetConnectionIncident(HWND hwnd, HINSTANCE inst, LPSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, inst, debugstr_a(cmdline), show);
}

void WINAPI NdfRunDllDiagnoseWithAnswerFile(HWND hwnd, HINSTANCE inst, LPSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, inst, debugstr_a(cmdline), show);
}

void WINAPI NdfRunDllDuplicateIPDefendingSystem(HWND hwnd, HINSTANCE inst, LPSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, inst, debugstr_a(cmdline), show);
}

void WINAPI NdfRunDllDuplicateIPOffendingSystem(HWND hwnd, HINSTANCE inst, LPSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, inst, debugstr_a(cmdline), show);
}

void WINAPI NdfRunDllHelpTopic(HWND hwnd, HINSTANCE inst, LPSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, inst, debugstr_a(cmdline), show);
}
