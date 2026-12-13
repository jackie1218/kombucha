/*
 * Kernel Streaming User-Mode Library (ksuser)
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

WINE_DEFAULT_DEBUG_CHANNEL(ksuser);

DWORD WINAPI KsCreateAllocator(HANDLE connection_handle, void *allocator_framing, HANDLE *allocator_handle)
{
    FIXME("(%p, %p, %p): stub\n", connection_handle, allocator_framing, allocator_handle);
    if (allocator_handle) *allocator_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

HRESULT WINAPI KsCreateAllocator2(HANDLE connection_handle, void *allocator_framing, HANDLE *allocator_handle)
{
    FIXME("(%p, %p, %p): stub\n", connection_handle, allocator_framing, allocator_handle);
    if (allocator_handle) *allocator_handle = NULL;
    return E_NOTIMPL;
}

DWORD WINAPI KsCreateClock(HANDLE connection_handle, void *clock_create, HANDLE *clock_handle)
{
    FIXME("(%p, %p, %p): stub\n", connection_handle, clock_create, clock_handle);
    if (clock_handle) *clock_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

HRESULT WINAPI KsCreateClock2(HANDLE connection_handle, void *clock_create, HANDLE *clock_handle)
{
    FIXME("(%p, %p, %p): stub\n", connection_handle, clock_create, clock_handle);
    if (clock_handle) *clock_handle = NULL;
    return E_NOTIMPL;
}

DWORD WINAPI KsCreatePin(HANDLE filter_handle, void *connect, ACCESS_MASK desired_access, HANDLE *connection_handle)
{
    FIXME("(%p, %p, %#lx, %p): stub\n", filter_handle, connect, desired_access, connection_handle);
    if (connection_handle) *connection_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

HRESULT WINAPI KsCreatePin2(HANDLE filter_handle, void *connect, ACCESS_MASK desired_access, HANDLE *connection_handle)
{
    FIXME("(%p, %p, %#lx, %p): stub\n", filter_handle, connect, desired_access, connection_handle);
    if (connection_handle) *connection_handle = NULL;
    return E_NOTIMPL;
}

DWORD WINAPI KsCreateTopologyNode(HANDLE parent_handle, void *node_create, ACCESS_MASK desired_access, HANDLE *node_handle)
{
    FIXME("(%p, %p, %#lx, %p): stub\n", parent_handle, node_create, desired_access, node_handle);
    if (node_handle) *node_handle = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

HRESULT WINAPI KsCreateTopologyNode2(HANDLE parent_handle, void *node_create, ACCESS_MASK desired_access, HANDLE *node_handle)
{
    FIXME("(%p, %p, %#lx, %p): stub\n", parent_handle, node_create, desired_access, node_handle);
    if (node_handle) *node_handle = NULL;
    return E_NOTIMPL;
}
