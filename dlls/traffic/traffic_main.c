/*
 * QoS traffic control implementation
 *
 * Copyright 2009 Austin English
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
#include "traffic.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(traffic);

/*****************************************************************************
 * TcRegisterClient [TRAFFIC.@]
 */
ULONG WINAPI TcRegisterClient(ULONG version, HANDLE context,
                              PTCI_CLIENT_FUNC_LIST list, PHANDLE buffer)
{
    FIXME("(%lu %p %p %p) stub\n", version, context, list, buffer);
    if(buffer) *buffer = INVALID_HANDLE_VALUE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/*****************************************************************************
 * TcDeregisterClient [TRAFFIC.@]
 */
ULONG WINAPI TcDeregisterClient(HANDLE ClientHandle)
{
    FIXME("%p: stub\n", ClientHandle);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcAddFilter(HANDLE flow_handle, void *generic_filter, PHANDLE filter_handle)
{
    FIXME("(%p, %p, %p) stub\n", flow_handle, generic_filter, filter_handle);
    if (filter_handle) *filter_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcAddFlow(HANDLE ifc_handle, HANDLE cl_flow_ctx, ULONG flags,
        void *generic_flow, PHANDLE flow_handle)
{
    FIXME("(%p, %p, %#lx, %p, %p) stub\n", ifc_handle, cl_flow_ctx, flags, generic_flow, flow_handle);
    if (flow_handle) *flow_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcCloseInterface(HANDLE ifc_handle)
{
    FIXME("(%p) stub\n", ifc_handle);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcDeleteFilter(HANDLE filter_handle)
{
    FIXME("(%p) stub\n", filter_handle);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcDeleteFlow(HANDLE flow_handle)
{
    FIXME("(%p) stub\n", flow_handle);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcEnumerateFlows(HANDLE ifc_handle, PHANDLE enum_handle, PULONG flow_count,
        PULONG buf_size, void *buffer)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", ifc_handle, enum_handle, flow_count, buf_size, buffer);
    if (flow_count) *flow_count = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcEnumerateInterfaces(HANDLE client_handle, PULONG buf_size, void *ifc_buffer)
{
    FIXME("(%p, %p, %p) stub\n", client_handle, buf_size, ifc_buffer);
    if (buf_size) *buf_size = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcGetFlowNameA(HANDLE flow_handle, ULONG str_size, LPSTR flow_name)
{
    FIXME("(%p, %lu, %p) stub\n", flow_handle, str_size, flow_name);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcGetFlowNameW(HANDLE flow_handle, ULONG str_size, LPWSTR flow_name)
{
    FIXME("(%p, %lu, %p) stub\n", flow_handle, str_size, flow_name);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcGetInterfaceList(HANDLE client_handle, PULONG buf_size, void *ifc_buffer)
{
    FIXME("(%p, %p, %p) stub\n", client_handle, buf_size, ifc_buffer);
    if (buf_size) *buf_size = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcModifyFlow(HANDLE flow_handle, void *generic_flow)
{
    FIXME("(%p, %p) stub\n", flow_handle, generic_flow);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcOpenInterfaceA(LPSTR ifc_name, HANDLE client_handle, HANDLE cl_ifc_ctx, PHANDLE ifc_handle)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_a(ifc_name), client_handle, cl_ifc_ctx, ifc_handle);
    if (ifc_handle) *ifc_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcOpenInterfaceW(LPWSTR ifc_name, HANDLE client_handle, HANDLE cl_ifc_ctx, PHANDLE ifc_handle)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(ifc_name), client_handle, cl_ifc_ctx, ifc_handle);
    if (ifc_handle) *ifc_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcQueryFlowA(LPSTR flow_name, LPGUID guid_param, PULONG buf_size, PVOID buffer)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_a(flow_name), debugstr_guid(guid_param), buf_size, buffer);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcQueryFlowW(LPWSTR flow_name, LPGUID guid_param, PULONG buf_size, PVOID buffer)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(flow_name), debugstr_guid(guid_param), buf_size, buffer);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcQueryInterface(HANDLE ifc_handle, LPGUID guid_param, BOOLEAN notify_change,
        PULONG buf_size, PVOID buffer)
{
    FIXME("(%p, %s, %u, %p, %p) stub\n", ifc_handle, debugstr_guid(guid_param), notify_change, buf_size, buffer);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcSetFlowA(LPSTR flow_name, LPGUID guid_param, ULONG buf_size, PVOID buffer)
{
    FIXME("(%s, %s, %lu, %p) stub\n", debugstr_a(flow_name), debugstr_guid(guid_param), buf_size, buffer);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcSetFlowW(LPWSTR flow_name, LPGUID guid_param, ULONG buf_size, PVOID buffer)
{
    FIXME("(%s, %s, %lu, %p) stub\n", debugstr_w(flow_name), debugstr_guid(guid_param), buf_size, buffer);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcSetInterface(HANDLE ifc_handle, LPGUID guid_param, ULONG buf_size, PVOID buffer)
{
    FIXME("(%p, %s, %lu, %p) stub\n", ifc_handle, debugstr_guid(guid_param), buf_size, buffer);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TcSetSocketFlow(UINT_PTR socket, HANDLE flow_handle)
{
    FIXME("(%Iu, %p) stub\n", socket, flow_handle);
    return ERROR_CALL_NOT_IMPLEMENTED;
}
