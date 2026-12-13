/*
 * WMI user-mode client library (wmiclnt.dll)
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
#include <stdio.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wmistr.h"

#define _WMI_SOURCE_
#include "wmium.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wmiclnt);

#define WMI_BLOCK_MAGIC 0x574d4942

struct wmi_block
{
    DWORD magic;
    GUID guid;
    ULONG access;
};

static struct wmi_block *get_wmi_block(WMIHANDLE handle)
{
    struct wmi_block *blk = (struct wmi_block *)handle;

    if (!blk || blk == INVALID_HANDLE_VALUE || blk->magic != WMI_BLOCK_MAGIC)
        return NULL;
    return blk;
}

ULONG WMIAPI WmiOpenBlock(GUID *guid, ULONG access, WMIHANDLE *handle)
{
    struct wmi_block *blk;

    TRACE("(%s, %#lx, %p)\n", debugstr_guid(guid), access, handle);

    if (!guid || !handle)
        return ERROR_INVALID_PARAMETER;

    blk = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*blk));
    if (!blk)
        return ERROR_NOT_ENOUGH_MEMORY;

    blk->magic = WMI_BLOCK_MAGIC;
    blk->guid = *guid;
    blk->access = access;
    *handle = (WMIHANDLE)blk;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiCloseBlock(WMIHANDLE handle)
{
    struct wmi_block *blk;

    TRACE("(%p)\n", handle);

    blk = get_wmi_block(handle);
    if (!blk)
        return ERROR_INVALID_HANDLE;

    blk->magic = 0;
    HeapFree(GetProcessHeap(), 0, blk);
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiDevInstToInstanceNameA(char *buf, ULONG buf_len, char *dev_inst, ULONG inst_idx)
{
    int needed;

    TRACE("(%p, %lu, %s, %lu)\n", buf, buf_len, debugstr_a(dev_inst), inst_idx);

    if (!dev_inst)
        return 0;

    needed = snprintf(NULL, 0, "%s_%lu", dev_inst, inst_idx);
    if (needed < 0)
        return 0;

    if (buf && buf_len >= (ULONG)(needed + 1))
        snprintf(buf, buf_len, "%s_%lu", dev_inst, inst_idx);

    return (ULONG)(needed + 1);
}

ULONG WMIAPI WmiDevInstToInstanceNameW(WCHAR *buf, ULONG buf_len, WCHAR *dev_inst, ULONG inst_idx)
{
    WCHAR suffix[32];
    ULONG dev_len, suf_len, total;

    TRACE("(%p, %lu, %s, %lu)\n", buf, buf_len, debugstr_w(dev_inst), inst_idx);

    if (!dev_inst)
        return 0;

    dev_len = lstrlenW(dev_inst);
    suf_len = (ULONG)swprintf(suffix, ARRAY_SIZE(suffix), L"_%lu", inst_idx);
    total = dev_len + suf_len + 1;

    if (buf && buf_len >= total)
    {
        memcpy(buf, dev_inst, dev_len * sizeof(WCHAR));
        memcpy(buf + dev_len, suffix, (suf_len + 1) * sizeof(WCHAR));
    }
    return total;
}

ULONG WMIAPI WmiEnumerateGuids(GUID *guid_list, ULONG *guid_count)
{
    TRACE("(%p, %p)\n", guid_list, guid_count);

    if (!guid_count)
        return ERROR_INVALID_PARAMETER;

    *guid_count = 0;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiExecuteMethodA(WMIHANDLE handle, const char *name, ULONG method, ULONG input_size,
        void *input_buf, ULONG *output_size, void *output_buf)
{
    FIXME("(%p, %s, %lu, %lu, %p, %p, %p)\n", handle, debugstr_a(name), method, input_size,
            input_buf, output_size, output_buf);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiExecuteMethodW(WMIHANDLE handle, const WCHAR *name, ULONG method, ULONG input_size,
        void *input_buf, ULONG *output_size, void *output_buf)
{
    FIXME("(%p, %s, %lu, %lu, %p, %p, %p)\n", handle, debugstr_w(name), method, input_size,
            input_buf, output_size, output_buf);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiFileHandleToInstanceNameA(WMIHANDLE handle, HANDLE file_handle, ULONG *chars, char *name)
{
    FIXME("(%p, %p, %p, %p)\n", handle, file_handle, chars, name);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!chars)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiFileHandleToInstanceNameW(WMIHANDLE handle, HANDLE file_handle, ULONG *chars, WCHAR *name)
{
    FIXME("(%p, %p, %p, %p)\n", handle, file_handle, chars, name);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!chars)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

void WMIAPI WmiFreeBuffer(void *buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer)
        HeapFree(GetProcessHeap(), 0, buffer);
}

ULONG WMIAPI WmiMofEnumerateResourcesA(MOFHANDLE handle, ULONG *count, MOFRESOURCEINFOA **resource)
{
    TRACE("(%p, %p, %p)\n", handle, count, resource);

    if (!count || !resource)
        return ERROR_INVALID_PARAMETER;

    *count = 0;
    *resource = NULL;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiMofEnumerateResourcesW(MOFHANDLE handle, ULONG *count, MOFRESOURCEINFOW **resource)
{
    TRACE("(%p, %p, %p)\n", handle, count, resource);

    if (!count || !resource)
        return ERROR_INVALID_PARAMETER;

    *count = 0;
    *resource = NULL;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiNotificationRegistrationA(GUID *guid, BOOLEAN enable, void *info, ULONG_PTR context, ULONG flags)
{
    FIXME("(%s, %u, %p, %#Ix, %#lx)\n", debugstr_guid(guid), enable, info, context, flags);

    if (!guid)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiNotificationRegistrationW(GUID *guid, BOOLEAN enable, void *info, ULONG_PTR context, ULONG flags)
{
    FIXME("(%s, %u, %p, %#Ix, %#lx)\n", debugstr_guid(guid), enable, info, context, flags);

    if (!guid)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiQueryAllDataA(WMIHANDLE handle, ULONG *size, void *buffer)
{
    FIXME("(%p, %p, %p)\n", handle, size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_GUID_NOT_FOUND;
}

ULONG WMIAPI WmiQueryAllDataW(WMIHANDLE handle, ULONG *size, void *buffer)
{
    FIXME("(%p, %p, %p)\n", handle, size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_GUID_NOT_FOUND;
}

ULONG WMIAPI WmiQueryAllDataMultipleA(WMIHANDLE *handles, ULONG count, ULONG *size, void *buffer)
{
    FIXME("(%p, %lu, %p, %p)\n", handles, count, size, buffer);

    if (!handles || !count || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_GUID_NOT_FOUND;
}

ULONG WMIAPI WmiQueryAllDataMultipleW(WMIHANDLE *handles, ULONG count, ULONG *size, void *buffer)
{
    FIXME("(%p, %lu, %p, %p)\n", handles, count, size, buffer);

    if (!handles || !count || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_GUID_NOT_FOUND;
}

ULONG WMIAPI WmiQueryGuidInformation(WMIHANDLE handle, WMIGUIDINFORMATION *info)
{
    TRACE("(%p, %p)\n", handle, info);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!info || info->Size < sizeof(*info))
        return ERROR_INVALID_PARAMETER;

    info->IsExpensive = FALSE;
    info->IsEventOnly = FALSE;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiQuerySingleInstanceA(WMIHANDLE handle, const char *name, ULONG *size, void *buffer)
{
    FIXME("(%p, %s, %p, %p)\n", handle, debugstr_a(name), size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiQuerySingleInstanceW(WMIHANDLE handle, const WCHAR *name, ULONG *size, void *buffer)
{
    FIXME("(%p, %s, %p, %p)\n", handle, debugstr_w(name), size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiQuerySingleInstanceMultipleA(WMIHANDLE *handles, const char **names, ULONG count,
        ULONG *size, void *buffer)
{
    FIXME("(%p, %p, %lu, %p, %p)\n", handles, names, count, size, buffer);

    if (!handles || !names || !count || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiQuerySingleInstanceMultipleW(WMIHANDLE *handles, const WCHAR **names, ULONG count,
        ULONG *size, void *buffer)
{
    FIXME("(%p, %p, %lu, %p, %p)\n", handles, names, count, size, buffer);

    if (!handles || !names || !count || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiReceiveNotificationsA(ULONG count, WMIHANDLE *handles, NOTIFICATIONCALLBACK callback,
        ULONG_PTR context)
{
    FIXME("(%lu, %p, %p, %#Ix)\n", count, handles, callback, context);

    if (!count || !handles)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiReceiveNotificationsW(ULONG count, WMIHANDLE *handles, NOTIFICATIONCALLBACK callback,
        ULONG_PTR context)
{
    FIXME("(%lu, %p, %p, %#Ix)\n", count, handles, callback, context);

    if (!count || !handles)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WMIAPI WmiSetSingleInstanceA(WMIHANDLE handle, const char *name, ULONG reserved, ULONG size, void *buffer)
{
    FIXME("(%p, %s, %lu, %lu, %p)\n", handle, debugstr_a(name), reserved, size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name || !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiSetSingleInstanceW(WMIHANDLE handle, const WCHAR *name, ULONG reserved, ULONG size, void *buffer)
{
    FIXME("(%p, %s, %lu, %lu, %p)\n", handle, debugstr_w(name), reserved, size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name || !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiSetSingleItemA(WMIHANDLE handle, const char *name, ULONG item_id, ULONG reserved,
        ULONG size, void *buffer)
{
    FIXME("(%p, %s, %lu, %lu, %lu, %p)\n", handle, debugstr_a(name), item_id, reserved, size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name || !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

ULONG WMIAPI WmiSetSingleItemW(WMIHANDLE handle, const WCHAR *name, ULONG item_id, ULONG reserved,
        ULONG size, void *buffer)
{
    FIXME("(%p, %s, %lu, %lu, %lu, %p)\n", handle, debugstr_w(name), item_id, reserved, size, buffer);

    if (!get_wmi_block(handle))
        return ERROR_INVALID_HANDLE;
    if (!name || !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_WMI_INSTANCE_NOT_FOUND;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
