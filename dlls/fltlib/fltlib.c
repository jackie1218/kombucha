/*
 * Filter Manager User-Mode Library (fltlib.dll)
 *
 * Copyright 2009 Detlef Riekenberg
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "fltuser.h"

#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(fltlib);

enum flt_handle_type
{
    FLT_HANDLE_FILTER = 1,
    FLT_HANDLE_INSTANCE,
    FLT_HANDLE_VOLUME,
    FLT_HANDLE_FIND_FILTER,
    FLT_HANDLE_FIND_INSTANCE,
    FLT_HANDLE_FIND_VOLUME,
    FLT_HANDLE_FIND_VOL_INSTANCE
};

struct flt_volume_entry
{
    WCHAR               name[MAX_PATH];
    FLT_FILESYSTEM_TYPE fs_type;
};

struct flt_handle_obj
{
    struct list          entry;
    enum flt_handle_type type;
    ULONG                index;
    ULONG                count;
    struct flt_volume_entry *volumes;
};

static CRITICAL_SECTION flt_cs;
static CRITICAL_SECTION_DEBUG flt_cs_debug =
{
    0, 0, &flt_cs,
    { &flt_cs_debug.ProcessLocksList, &flt_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": flt_cs") }
};
static CRITICAL_SECTION flt_cs = { &flt_cs_debug, -1, 0, 0, 0, 0 };

struct flt_comm_port
{
    struct list entry;
    HANDLE      handle;
    WCHAR       name[MAX_PATH];
};

static struct list flt_handle_list = LIST_INIT(flt_handle_list);
static struct list flt_port_list = LIST_INIT(flt_port_list);

static BOOL flt_is_comm_port(HANDLE h)
{
    struct flt_comm_port *p;
    BOOL found = FALSE;

    EnterCriticalSection(&flt_cs);
    LIST_FOR_EACH_ENTRY(p, &flt_port_list, struct flt_comm_port, entry)
    {
        if (p->handle == h)
        {
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&flt_cs);
    return found;
}

static void flt_free_handle_obj(struct flt_handle_obj *obj)
{
    if (!obj)
        return;
    HeapFree(GetProcessHeap(), 0, obj->volumes);
    HeapFree(GetProcessHeap(), 0, obj);
}

static struct flt_handle_obj *flt_find_handle_locked(HANDLE handle, enum flt_handle_type expected_type)
{
    struct flt_handle_obj *obj;

    if (!handle || handle == INVALID_HANDLE_VALUE)
        return NULL;

    LIST_FOR_EACH_ENTRY(obj, &flt_handle_list, struct flt_handle_obj, entry)
    {
        if ((HANDLE)obj == handle && obj->type == expected_type)
            return obj;
    }
    return NULL;
}

static HRESULT flt_close_handle(HANDLE handle, enum flt_handle_type expected_type)
{
    struct flt_handle_obj *obj;

    if (!handle || handle == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    EnterCriticalSection(&flt_cs);
    obj = flt_find_handle_locked(handle, expected_type);
    if (!obj)
    {
        LeaveCriticalSection(&flt_cs);
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);
    }
    list_remove(&obj->entry);
    LeaveCriticalSection(&flt_cs);

    flt_free_handle_obj(obj);
    return S_OK;
}

static FLT_FILESYSTEM_TYPE flt_fs_name_to_type(const WCHAR *fs_name)
{
    if (!fs_name || !fs_name[0])
        return FLT_FSTYPE_UNKNOWN;
    if (!lstrcmpiW(fs_name, L"NTFS"))
        return FLT_FSTYPE_NTFS;
    if (!lstrcmpiW(fs_name, L"FAT") || !lstrcmpiW(fs_name, L"FAT32"))
        return FLT_FSTYPE_FAT;
    if (!lstrcmpiW(fs_name, L"exFAT"))
        return FLT_FSTYPE_EXFAT;
    if (!lstrcmpiW(fs_name, L"CDFS"))
        return FLT_FSTYPE_CDFS;
    if (!lstrcmpiW(fs_name, L"UDF"))
        return FLT_FSTYPE_UDFS;
    if (!lstrcmpiW(fs_name, L"ReFS"))
        return FLT_FSTYPE_REFS;
    return FLT_FSTYPE_UNKNOWN;
}

static HRESULT flt_fill_volume_info(const struct flt_volume_entry *vol,
                                    FILTER_VOLUME_INFORMATION_CLASS info_class,
                                    LPVOID buffer, DWORD buffer_size, LPDWORD bytes_returned)
{
    DWORD name_bytes = (DWORD)(lstrlenW(vol->name) * sizeof(WCHAR));
    DWORD required;

    if (info_class == FilterVolumeBasicInformation)
    {
        FILTER_VOLUME_BASIC_INFORMATION *info = buffer;
        required = FIELD_OFFSET(FILTER_VOLUME_BASIC_INFORMATION, FilterVolumeName) + name_bytes;
        if (buffer_size < required)
        {
            *bytes_returned = required;
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        }
        info->FilterVolumeNameLength = (USHORT)name_bytes;
        memcpy(info->FilterVolumeName, vol->name, name_bytes);
        *bytes_returned = required;
        return S_OK;
    }
    else if (info_class == FilterVolumeStandardInformation)
    {
        FILTER_VOLUME_STANDARD_INFORMATION *info = buffer;
        required = FIELD_OFFSET(FILTER_VOLUME_STANDARD_INFORMATION, FilterVolumeName) + name_bytes;
        if (buffer_size < required)
        {
            *bytes_returned = required;
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        }
        info->NextEntryOffset = 0;
        info->Flags = 0;
        info->FrameID = 0;
        info->FileSystemType = vol->fs_type;
        info->FilterVolumeNameLength = (USHORT)name_bytes;
        memcpy(info->FilterVolumeName, vol->name, name_bytes);
        *bytes_returned = required;
        return S_OK;
    }

    return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);
}

static BOOL flt_collect_volumes(struct flt_volume_entry **out_vols, ULONG *out_count)
{
    WCHAR drives[512];
    DWORD len, count = 0;
    const WCHAR *p;
    struct flt_volume_entry *vols;

    *out_vols = NULL;
    *out_count = 0;

    len = GetLogicalDriveStringsW(ARRAY_SIZE(drives) - 1, drives);
    if (len == 0 || len >= ARRAY_SIZE(drives))
        return TRUE;

    for (p = drives; *p; p += lstrlenW(p) + 1)
        count++;

    if (!count)
        return TRUE;

    vols = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(*vols));
    if (!vols)
        return FALSE;

    count = 0;
    for (p = drives; *p; p += lstrlenW(p) + 1)
    {
        WCHAR dos_dev[4];
        WCHAR target[MAX_PATH];
        WCHAR fs_name[64];

        dos_dev[0] = p[0];
        dos_dev[1] = ':';
        dos_dev[2] = 0;

        if (QueryDosDeviceW(dos_dev, target, ARRAY_SIZE(target)) > 0 && target[0])
            lstrcpynW(vols[count].name, target, ARRAY_SIZE(vols[count].name));
        else
            lstrcpynW(vols[count].name, dos_dev, ARRAY_SIZE(vols[count].name));

        fs_name[0] = 0;
        if (GetVolumeInformationW(p, NULL, 0, NULL, NULL, NULL, fs_name, ARRAY_SIZE(fs_name)))
            vols[count].fs_type = flt_fs_name_to_type(fs_name);
        else
            vols[count].fs_type = FLT_FSTYPE_UNKNOWN;

        count++;
    }

    *out_vols = vols;
    *out_count = count;
    return TRUE;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    struct flt_handle_obj *obj, *next;

    if (reason == DLL_PROCESS_DETACH && !reserved)
    {
        struct flt_comm_port *port, *next_port;

        EnterCriticalSection(&flt_cs);
        LIST_FOR_EACH_ENTRY_SAFE(obj, next, &flt_handle_list, struct flt_handle_obj, entry)
        {
            list_remove(&obj->entry);
            flt_free_handle_obj(obj);
        }
        LIST_FOR_EACH_ENTRY_SAFE(port, next_port, &flt_port_list, struct flt_comm_port, entry)
        {
            list_remove(&port->entry);
            HeapFree(GetProcessHeap(), 0, port);
        }
        LeaveCriticalSection(&flt_cs);
    }
    return TRUE;
}

/**********************************************************************
 *      FilterConnectCommunicationPort         (FLTLIB.@)
 */
HRESULT WINAPI FilterConnectCommunicationPort(LPCWSTR port_name, DWORD options,
                                              LPCVOID context, WORD context_size,
                                              LPSECURITY_ATTRIBUTES sa, HANDLE *port)
{
    TRACE("(%s, 0x%lx, %p, %u, %p, %p)\n", debugstr_w(port_name), options,
          context, context_size, sa, port);

    if (!port)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *port = INVALID_HANDLE_VALUE;

    if (!port_name || !port_name[0])
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (options & ~FLT_PORT_FLAG_SYNC_HANDLE)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (context_size > 0 && !context)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (!wcsicmp(port_name, L"\\GameFltCommunicationPort"))
    {
        struct flt_comm_port *cp;
        HANDLE h = CreateEventW(sa, TRUE, FALSE, NULL);
        if (!h)
            return HRESULT_FROM_WIN32(GetLastError());

        cp = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*cp));
        if (!cp)
        {
            CloseHandle(h);
            return E_OUTOFMEMORY;
        }
        cp->handle = h;
        lstrcpynW(cp->name, port_name, ARRAY_SIZE(cp->name));
        EnterCriticalSection(&flt_cs);
        list_add_tail(&flt_port_list, &cp->entry);
        LeaveCriticalSection(&flt_cs);

        *port = h;
        return S_OK;
    }

    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

/**********************************************************************
 *      FilterSendMessage                      (FLTLIB.@)
 */
HRESULT WINAPI FilterSendMessage(HANDLE port, LPVOID in_buf, DWORD in_size,
                                 LPVOID out_buf, DWORD out_size, LPDWORD bytes_returned)
{
    TRACE("(%p, %p, %lu, %p, %lu, %p)\n", port, in_buf, in_size, out_buf, out_size, bytes_returned);

    if (!bytes_returned)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *bytes_returned = 0;

    if (!port || port == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    if ((in_size > 0 && !in_buf) || (out_size > 0 && !out_buf))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (flt_is_comm_port(port))
    {
        if (out_buf && out_size > 0)
        {
            memset(out_buf, 0, out_size);
            *bytes_returned = out_size;
        }
        return S_OK;
    }

    return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);
}

/**********************************************************************
 *      FilterGetMessage                       (FLTLIB.@)
 */
HRESULT WINAPI FilterGetMessage(HANDLE port, PFILTER_MESSAGE_HEADER msg_buf,
                                DWORD msg_size, LPOVERLAPPED overlapped)
{
    TRACE("(%p, %p, %lu, %p)\n", port, msg_buf, msg_size, overlapped);

    if (!port || port == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    if (!msg_buf || msg_size < sizeof(FILTER_MESSAGE_HEADER))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (flt_is_comm_port(port))
    {
        if (overlapped)
        {
            overlapped->Internal = STATUS_PENDING;
            overlapped->InternalHigh = 0;
            if (overlapped->hEvent)
                ResetEvent(overlapped->hEvent);
            return HRESULT_FROM_WIN32(ERROR_IO_PENDING);
        }
        WaitForSingleObject(port, INFINITE);
        return HRESULT_FROM_WIN32(ERROR_OPERATION_ABORTED);
    }

    return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);
}

/**********************************************************************
 *      FilterReplyMessage                     (FLTLIB.@)
 */
HRESULT WINAPI FilterReplyMessage(HANDLE port, PFILTER_REPLY_HEADER reply_buf, DWORD reply_size)
{
    TRACE("(%p, %p, %lu)\n", port, reply_buf, reply_size);

    if (!port || port == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    if (!reply_buf || reply_size < sizeof(FILTER_REPLY_HEADER))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return ERROR_FLT_NO_WAITER_FOR_REPLY;
}

/**********************************************************************
 *      FilterLoad                             (FLTLIB.@)
 */
HRESULT WINAPI FilterLoad(LPCWSTR filter_name)
{
    TRACE("(%s)\n", debugstr_w(filter_name));

    if (!filter_name || !filter_name[0])
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

/**********************************************************************
 *      FilterUnload                           (FLTLIB.@)
 */
HRESULT WINAPI FilterUnload(LPCWSTR filter_name)
{
    TRACE("(%s)\n", debugstr_w(filter_name));

    if (!filter_name || !filter_name[0])
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return S_OK;
}

/**********************************************************************
 *      FilterCreate                           (FLTLIB.@)
 */
HRESULT WINAPI FilterCreate(LPCWSTR filter_name, HFILTER *filter)
{
    TRACE("(%s, %p)\n", debugstr_w(filter_name), filter);

    if (!filter_name || !filter_name[0] || !filter)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *filter = NULL;
    return ERROR_FLT_FILTER_NOT_FOUND;
}

/**********************************************************************
 *      FilterClose                            (FLTLIB.@)
 */
HRESULT WINAPI FilterClose(HFILTER filter)
{
    TRACE("(%p)\n", filter);
    return flt_close_handle(filter, FLT_HANDLE_FILTER);
}

/**********************************************************************
 *      FilterGetInformation                   (FLTLIB.@)
 */
HRESULT WINAPI FilterGetInformation(HFILTER filter, FILTER_INFORMATION_CLASS info_class,
                                    LPVOID buffer, DWORD buffer_size, LPDWORD bytes_returned)
{
    struct flt_handle_obj *obj;

    TRACE("(%p, %u, %p, %lu, %p)\n", filter, info_class, buffer, buffer_size, bytes_returned);

    if (!bytes_returned)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);
    *bytes_returned = 0;

    if (info_class > FilterAggregateStandardInformation || (buffer_size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    EnterCriticalSection(&flt_cs);
    obj = flt_find_handle_locked(filter, FLT_HANDLE_FILTER);
    LeaveCriticalSection(&flt_cs);

    if (!obj)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    return ERROR_FLT_FILTER_NOT_FOUND;
}

/**********************************************************************
 *      FilterAttach                           (FLTLIB.@)
 */
HRESULT WINAPI FilterAttach(LPCWSTR filter_name, LPCWSTR volume_name, LPCWSTR instance_name,
                            DWORD created_len, LPWSTR created_name)
{
    TRACE("(%s, %s, %s, %lu, %p)\n", debugstr_w(filter_name), debugstr_w(volume_name),
          debugstr_w(instance_name), created_len, created_name);

    if (!filter_name || !filter_name[0] || !volume_name || !volume_name[0])
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (created_len > 0 && !created_name)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return ERROR_FLT_FILTER_NOT_FOUND;
}

/**********************************************************************
 *      FilterAttachAtAltitude                 (FLTLIB.@)
 */
HRESULT WINAPI FilterAttachAtAltitude(LPCWSTR filter_name, LPCWSTR volume_name, LPCWSTR altitude,
                                      LPCWSTR instance_name, DWORD created_len, LPWSTR created_name)
{
    TRACE("(%s, %s, %s, %s, %lu, %p)\n", debugstr_w(filter_name), debugstr_w(volume_name),
          debugstr_w(altitude), debugstr_w(instance_name), created_len, created_name);

    if (!filter_name || !filter_name[0] || !volume_name || !volume_name[0] || !altitude || !altitude[0])
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (created_len > 0 && !created_name)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return ERROR_FLT_FILTER_NOT_FOUND;
}

/**********************************************************************
 *      FilterDetach                           (FLTLIB.@)
 */
HRESULT WINAPI FilterDetach(LPCWSTR filter_name, LPCWSTR volume_name, LPCWSTR instance_name)
{
    TRACE("(%s, %s, %s)\n", debugstr_w(filter_name), debugstr_w(volume_name), debugstr_w(instance_name));

    if (!filter_name || !filter_name[0] || !volume_name || !volume_name[0])
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return ERROR_FLT_INSTANCE_NOT_FOUND;
}

/**********************************************************************
 *      FilterFindFirst                        (FLTLIB.@)
 */
HRESULT WINAPI FilterFindFirst(FILTER_INFORMATION_CLASS info_class, LPVOID buffer, DWORD size,
                               LPDWORD bytes_returned, LPHANDLE handle)
{
    TRACE("(%u, %p, %lu, %p, %p)\n", info_class, buffer, size, bytes_returned, handle);

    if (!bytes_returned || !handle)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *bytes_returned = 0;
    *handle = INVALID_HANDLE_VALUE;

    if (info_class > FilterAggregateStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/**********************************************************************
 *      FilterFindNext                         (FLTLIB.@)
 */
HRESULT WINAPI FilterFindNext(HANDLE handle, FILTER_INFORMATION_CLASS info_class,
                              LPVOID buffer, DWORD size, LPDWORD bytes_returned)
{
    struct flt_handle_obj *obj;

    TRACE("(%p, %u, %p, %lu, %p)\n", handle, info_class, buffer, size, bytes_returned);

    if (!bytes_returned)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);
    *bytes_returned = 0;

    if (info_class > FilterAggregateStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    EnterCriticalSection(&flt_cs);
    obj = flt_find_handle_locked(handle, FLT_HANDLE_FIND_FILTER);
    LeaveCriticalSection(&flt_cs);

    if (!obj)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/**********************************************************************
 *      FilterFindClose                        (FLTLIB.@)
 */
HRESULT WINAPI FilterFindClose(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    if (!handle || handle == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);
    return flt_close_handle(handle, FLT_HANDLE_FIND_FILTER);
}

/**********************************************************************
 *      FilterInstanceCreate                   (FLTLIB.@)
 */
HRESULT WINAPI FilterInstanceCreate(LPCWSTR filter_name, LPCWSTR volume_name,
                                    LPCWSTR instance_name, HFILTER_INSTANCE *instance)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(filter_name), debugstr_w(volume_name),
          debugstr_w(instance_name), instance);

    if (!filter_name || !filter_name[0] || !volume_name || !volume_name[0] || !instance)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *instance = NULL;
    return ERROR_FLT_INSTANCE_NOT_FOUND;
}

/**********************************************************************
 *      FilterInstanceClose                    (FLTLIB.@)
 */
HRESULT WINAPI FilterInstanceClose(HFILTER_INSTANCE instance)
{
    TRACE("(%p)\n", instance);
    return flt_close_handle(instance, FLT_HANDLE_INSTANCE);
}

/**********************************************************************
 *      FilterInstanceGetInformation           (FLTLIB.@)
 */
HRESULT WINAPI FilterInstanceGetInformation(HFILTER_INSTANCE instance, INSTANCE_INFORMATION_CLASS info_class,
                                            LPVOID buffer, DWORD buffer_size, LPDWORD bytes_returned)
{
    struct flt_handle_obj *obj;

    TRACE("(%p, %u, %p, %lu, %p)\n", instance, info_class, buffer, buffer_size, bytes_returned);

    if (!bytes_returned)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);
    *bytes_returned = 0;

    if (info_class > InstanceAggregateStandardInformation || (buffer_size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    EnterCriticalSection(&flt_cs);
    obj = flt_find_handle_locked(instance, FLT_HANDLE_INSTANCE);
    LeaveCriticalSection(&flt_cs);

    if (!obj)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    return ERROR_FLT_INSTANCE_NOT_FOUND;
}

/**********************************************************************
 *      FilterInstanceFindFirst                (FLTLIB.@)
 */
HRESULT WINAPI FilterInstanceFindFirst(LPCWSTR filter_name, INSTANCE_INFORMATION_CLASS info_class,
                                       LPVOID buffer, DWORD size, LPDWORD bytes_returned, LPHANDLE handle)
{
    TRACE("(%s, %u, %p, %lu, %p, %p)\n", debugstr_w(filter_name), info_class,
          buffer, size, bytes_returned, handle);

    if (!filter_name || !filter_name[0] || !bytes_returned || !handle)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *bytes_returned = 0;
    *handle = INVALID_HANDLE_VALUE;

    if (info_class > InstanceAggregateStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/**********************************************************************
 *      FilterInstanceFindNext                 (FLTLIB.@)
 */
HRESULT WINAPI FilterInstanceFindNext(HANDLE handle, INSTANCE_INFORMATION_CLASS info_class,
                                      LPVOID buffer, DWORD size, LPDWORD bytes_returned)
{
    struct flt_handle_obj *obj;

    TRACE("(%p, %u, %p, %lu, %p)\n", handle, info_class, buffer, size, bytes_returned);

    if (!bytes_returned)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);
    *bytes_returned = 0;

    if (info_class > InstanceAggregateStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    EnterCriticalSection(&flt_cs);
    obj = flt_find_handle_locked(handle, FLT_HANDLE_FIND_INSTANCE);
    LeaveCriticalSection(&flt_cs);

    if (!obj)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/**********************************************************************
 *      FilterInstanceFindClose                (FLTLIB.@)
 */
HRESULT WINAPI FilterInstanceFindClose(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    return flt_close_handle(handle, FLT_HANDLE_FIND_INSTANCE);
}

/**********************************************************************
 *      FilterVolumeClose                      (FLTLIB.@)
 */
HRESULT WINAPI FilterVolumeClose(HANDLE volume)
{
    TRACE("(%p)\n", volume);
    return flt_close_handle(volume, FLT_HANDLE_VOLUME);
}

/**********************************************************************
 *      FilterVolumeFindFirst                  (FLTLIB.@)
 */
HRESULT WINAPI FilterVolumeFindFirst(FILTER_VOLUME_INFORMATION_CLASS info_class, LPVOID buffer,
                                     DWORD size, LPDWORD bytes_returned, PHANDLE handle)
{
    struct flt_handle_obj *obj;
    struct flt_volume_entry *vols = NULL;
    ULONG count = 0;
    HRESULT hr;

    TRACE("(%u, %p, %lu, %p, %p)\n", info_class, buffer, size, bytes_returned, handle);

    if (!bytes_returned || !handle)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *bytes_returned = 0;
    *handle = INVALID_HANDLE_VALUE;

    if (info_class > FilterVolumeStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    if (!flt_collect_volumes(&vols, &count))
        return E_OUTOFMEMORY;

    if (count == 0)
    {
        HeapFree(GetProcessHeap(), 0, vols);
        return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
    }

    hr = flt_fill_volume_info(&vols[0], info_class, buffer, size, bytes_returned);
    if (FAILED(hr))
    {
        HeapFree(GetProcessHeap(), 0, vols);
        return hr;
    }

    obj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj));
    if (!obj)
    {
        HeapFree(GetProcessHeap(), 0, vols);
        return E_OUTOFMEMORY;
    }

    obj->type = FLT_HANDLE_FIND_VOLUME;
    obj->volumes = vols;
    obj->count = count;
    obj->index = 1;

    EnterCriticalSection(&flt_cs);
    list_add_tail(&flt_handle_list, &obj->entry);
    LeaveCriticalSection(&flt_cs);

    *handle = (HANDLE)obj;
    return S_OK;
}

/**********************************************************************
 *      FilterVolumeFindNext                   (FLTLIB.@)
 */
HRESULT WINAPI FilterVolumeFindNext(HANDLE handle, FILTER_VOLUME_INFORMATION_CLASS info_class,
                                    LPVOID buffer, DWORD size, LPDWORD bytes_returned)
{
    struct flt_handle_obj *obj;
    HRESULT hr;

    TRACE("(%p, %u, %p, %lu, %p)\n", handle, info_class, buffer, size, bytes_returned);

    if (!bytes_returned)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);
    *bytes_returned = 0;

    if (info_class > FilterVolumeStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    EnterCriticalSection(&flt_cs);
    obj = flt_find_handle_locked(handle, FLT_HANDLE_FIND_VOLUME);
    if (!obj)
    {
        LeaveCriticalSection(&flt_cs);
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);
    }

    if (obj->index >= obj->count)
    {
        LeaveCriticalSection(&flt_cs);
        return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
    }

    hr = flt_fill_volume_info(&obj->volumes[obj->index], info_class, buffer, size, bytes_returned);
    if (SUCCEEDED(hr))
        obj->index++;

    LeaveCriticalSection(&flt_cs);
    return hr;
}

/**********************************************************************
 *      FilterVolumeFindClose                  (FLTLIB.@)
 */
HRESULT WINAPI FilterVolumeFindClose(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    return flt_close_handle(handle, FLT_HANDLE_FIND_VOLUME);
}

/**********************************************************************
 *      FilterVolumeInstanceFindFirst          (FLTLIB.@)
 */
HRESULT WINAPI FilterVolumeInstanceFindFirst(LPCWSTR volume_name, INSTANCE_INFORMATION_CLASS info_class,
                                             LPVOID buffer, DWORD size, LPDWORD bytes_returned, LPHANDLE handle)
{
    TRACE("(%s, %u, %p, %lu, %p, %p)\n", debugstr_w(volume_name), info_class,
          buffer, size, bytes_returned, handle);

    if (!volume_name || !volume_name[0] || !bytes_returned || !handle)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    *bytes_returned = 0;
    *handle = INVALID_HANDLE_VALUE;

    if (info_class > InstanceAggregateStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/**********************************************************************
 *      FilterVolumeInstanceFindNext           (FLTLIB.@)
 */
HRESULT WINAPI FilterVolumeInstanceFindNext(HANDLE handle, INSTANCE_INFORMATION_CLASS info_class,
                                            LPVOID buffer, DWORD size, LPDWORD bytes_returned)
{
    struct flt_handle_obj *obj;

    TRACE("(%p, %u, %p, %lu, %p)\n", handle, info_class, buffer, size, bytes_returned);

    if (!bytes_returned)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);
    *bytes_returned = 0;

    if (info_class > InstanceAggregateStandardInformation || (size > 0 && !buffer))
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    EnterCriticalSection(&flt_cs);
    obj = flt_find_handle_locked(handle, FLT_HANDLE_FIND_VOL_INSTANCE);
    LeaveCriticalSection(&flt_cs);

    if (!obj)
        return HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE);

    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/**********************************************************************
 *      FilterVolumeInstanceFindClose          (FLTLIB.@)
 */
HRESULT WINAPI FilterVolumeInstanceFindClose(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    return flt_close_handle(handle, FLT_HANDLE_FIND_VOL_INSTANCE);
}

/**********************************************************************
 *      FilterGetDosName                       (FLTLIB.@)
 */
HRESULT WINAPI FilterGetDosName(LPCWSTR volume_name, LPWSTR dos_name, DWORD dos_name_size)
{
    WCHAR drives[512];
    const WCHAR *p;
    DWORD len;

    TRACE("(%s, %p, %lu)\n", debugstr_w(volume_name), dos_name, dos_name_size);

    if (!volume_name || !volume_name[0] || !dos_name || !dos_name_size)
        return HRESULT_FROM_WIN32(ERROR_INVALID_PARAMETER);

    /* Direct drive-letter form like "C:" or "C:\" */
    if (((volume_name[0] >= 'A' && volume_name[0] <= 'Z') ||
         (volume_name[0] >= 'a' && volume_name[0] <= 'z')) &&
        volume_name[1] == ':' && (volume_name[2] == 0 || (volume_name[2] == '\\' && volume_name[3] == 0)))
    {
        if (dos_name_size < 3)
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        dos_name[0] = volume_name[0];
        dos_name[1] = ':';
        dos_name[2] = 0;
        return S_OK;
    }

    len = GetLogicalDriveStringsW(ARRAY_SIZE(drives) - 1, drives);
    if (len > 0 && len < ARRAY_SIZE(drives))
    {
        for (p = drives; *p; p += lstrlenW(p) + 1)
        {
            WCHAR dos_dev[4];
            WCHAR target[MAX_PATH];
            WCHAR vol_guid[MAX_PATH];

            dos_dev[0] = p[0];
            dos_dev[1] = ':';
            dos_dev[2] = 0;

            if (QueryDosDeviceW(dos_dev, target, ARRAY_SIZE(target)) > 0 &&
                !lstrcmpiW(target, volume_name))
            {
                if (dos_name_size < 3)
                    return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
                lstrcpyW(dos_name, dos_dev);
                return S_OK;
            }

            if (GetVolumeNameForVolumeMountPointW(p, vol_guid, ARRAY_SIZE(vol_guid)))
            {
                DWORD vlen = (DWORD)lstrlenW(vol_guid);
                if (!lstrcmpiW(vol_guid, volume_name) ||
                    (vlen > 0 && vol_guid[vlen - 1] == '\\' &&
                     lstrlenW(volume_name) == (int)(vlen - 1) &&
                     !_wcsnicmp(vol_guid, volume_name, vlen - 1)))
                {
                    if (dos_name_size < 3)
                        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
                    lstrcpyW(dos_name, dos_dev);
                    return S_OK;
                }
            }
        }
    }

    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}
