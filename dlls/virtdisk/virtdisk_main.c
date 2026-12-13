/*
 * Virtual Disk API (virtdisk.dll)
 *
 * Copyright 2017 Louis Lenders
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
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "initguid.h"
#include "virtdisk.h"

#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(virtdisk);

#define VDISK_DEFAULT_BLOCK_SIZE   (2 * 1024 * 1024)
#define VDISK_DEFAULT_SECTOR_SIZE  512
#define VDISK_MAX_METADATA_SIZE    (1024 * 1024)

#define OPEN_VIRTUAL_DISK_FLAG_VALID_MASK   0x00000fff
#define CREATE_VIRTUAL_DISK_FLAG_VALID_MASK 0x000007ff
#define ATTACH_VIRTUAL_DISK_FLAG_VALID_MASK 0x000003ff
#define COMPACT_VIRTUAL_DISK_FLAG_VALID_MASK 0x00000003
#define EXPAND_VIRTUAL_DISK_FLAG_VALID_MASK 0x00000001
#define MIRROR_VIRTUAL_DISK_FLAG_VALID_MASK 0x0000000f
#define RESIZE_VIRTUAL_DISK_FLAG_VALID_MASK 0x00000003

struct vdisk_metadata_entry
{
    struct list entry;
    GUID        id;
    BYTE       *data;
    ULONG       size;
};

struct vdisk_snapshot_entry
{
    struct list entry;
    GUID        id;
    WCHAR      *file_path;
    BOOL        writeable;
};

struct vdisk_object
{
    struct list          entry;
    HANDLE               handle;
    WCHAR               *path;
    WCHAR               *parent_path;
    WCHAR               *mirror_path;
    WCHAR               *fork_path;
    WCHAR                physical_path[64];
    VIRTUAL_STORAGE_TYPE storage_type;
    VIRTUAL_DISK_ACCESS_MASK access_mask;
    ULONGLONG            virtual_size;
    ULONGLONG            physical_size;
    ULONG                block_size;
    ULONG                sector_size;
    ULONG                physical_sector_size;
    ULONG                provider_subtype;
    GUID                 identifier;
    GUID                 virtual_disk_id;
    GUID                 parent_identifier;
    ULONG                parent_timestamp;
    ULONG                physical_drive_num;
    BOOL                 attached;
    BOOL                 read_only;
    BOOL                 permanent_lifetime;
    BOOL                 is_mirroring;
    BOOL                 is_forking;
    BOOL                 change_tracking_enabled;
    VIRTUAL_DISK_PROGRESS last_progress;
    struct list          metadata_list;
    struct list          snapshot_list;
};

static CRITICAL_SECTION vdisk_cs;
static CRITICAL_SECTION_DEBUG vdisk_cs_debug =
{
    0, 0, &vdisk_cs,
    { &vdisk_cs_debug.ProcessLocksList, &vdisk_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": vdisk_cs") }
};
static CRITICAL_SECTION vdisk_cs = { &vdisk_cs_debug, -1, 0, 0, 0, 0 };

static struct list vdisk_list = LIST_INIT(vdisk_list);
static LONG vdisk_next_drive_num = 10;
static LONG vdisk_guid_seq = 1;

static WCHAR *vdisk_strdup_w(const WCHAR *src)
{
    SIZE_T len;
    WCHAR *dst;

    if (!src)
        return NULL;
    len = (lstrlenW(src) + 1) * sizeof(WCHAR);
    dst = HeapAlloc(GetProcessHeap(), 0, len);
    if (dst)
        memcpy(dst, src, len);
    return dst;
}

static void vdisk_generate_guid(GUID *guid)
{
    LARGE_INTEGER perf;
    ULONGLONG tick;
    LONG seq;

    QueryPerformanceCounter(&perf);
    tick = GetTickCount64();
    seq = InterlockedIncrement(&vdisk_guid_seq);

    guid->Data1 = (DWORD)(perf.LowPart ^ (DWORD)tick ^ ((DWORD)seq << 16));
    guid->Data2 = (WORD)(GetCurrentProcessId() ^ (WORD)seq);
    guid->Data3 = (WORD)(0x4000 | ((perf.HighPart ^ GetCurrentThreadId()) & 0x0fff));
    guid->Data4[0] = (BYTE)(0x80 | ((tick >> 8) & 0x3f));
    guid->Data4[1] = (BYTE)(tick & 0xff);
    guid->Data4[2] = (BYTE)((perf.LowPart >> 8) & 0xff);
    guid->Data4[3] = (BYTE)((perf.LowPart >> 16) & 0xff);
    guid->Data4[4] = (BYTE)((seq >> 8) & 0xff);
    guid->Data4[5] = (BYTE)(seq & 0xff);
    guid->Data4[6] = (BYTE)((tick >> 16) & 0xff);
    guid->Data4[7] = (BYTE)((tick >> 24) & 0xff);
}

static BOOL vdisk_is_zero_guid(const GUID *guid)
{
    static const GUID zero_guid = { 0 };
    return memcmp(guid, &zero_guid, sizeof(GUID)) == 0;
}

static ULONG vdisk_detect_device_id(const WCHAR *path)
{
    const WCHAR *ext;

    if (!path)
        return VIRTUAL_STORAGE_TYPE_DEVICE_UNKNOWN;

    ext = wcsrchr(path, '.');
    if (!ext)
        return VIRTUAL_STORAGE_TYPE_DEVICE_UNKNOWN;

    if (!lstrcmpiW(ext, L".vhd"))
        return VIRTUAL_STORAGE_TYPE_DEVICE_VHD;
    if (!lstrcmpiW(ext, L".vhdx"))
        return VIRTUAL_STORAGE_TYPE_DEVICE_VHDX;
    if (!lstrcmpiW(ext, L".iso"))
        return VIRTUAL_STORAGE_TYPE_DEVICE_ISO;
    if (!lstrcmpiW(ext, L".vhds"))
        return VIRTUAL_STORAGE_TYPE_DEVICE_VHDSET;

    return VIRTUAL_STORAGE_TYPE_DEVICE_UNKNOWN;
}

static void vdisk_free_object(struct vdisk_object *obj)
{
    struct vdisk_metadata_entry *meta, *meta_next;
    struct vdisk_snapshot_entry *snap, *snap_next;

    if (!obj)
        return;

    LIST_FOR_EACH_ENTRY_SAFE(meta, meta_next, &obj->metadata_list, struct vdisk_metadata_entry, entry)
    {
        list_remove(&meta->entry);
        HeapFree(GetProcessHeap(), 0, meta->data);
        HeapFree(GetProcessHeap(), 0, meta);
    }

    LIST_FOR_EACH_ENTRY_SAFE(snap, snap_next, &obj->snapshot_list, struct vdisk_snapshot_entry, entry)
    {
        list_remove(&snap->entry);
        HeapFree(GetProcessHeap(), 0, snap->file_path);
        HeapFree(GetProcessHeap(), 0, snap);
    }

    HeapFree(GetProcessHeap(), 0, obj->path);
    HeapFree(GetProcessHeap(), 0, obj->parent_path);
    HeapFree(GetProcessHeap(), 0, obj->mirror_path);
    HeapFree(GetProcessHeap(), 0, obj->fork_path);
    HeapFree(GetProcessHeap(), 0, obj);
}

static void vdisk_reap_closed_locked(void)
{
    struct vdisk_object *obj, *next;
    DWORD hflags;

    LIST_FOR_EACH_ENTRY_SAFE(obj, next, &vdisk_list, struct vdisk_object, entry)
    {
        if (!GetHandleInformation(obj->handle, &hflags))
        {
            list_remove(&obj->entry);
            vdisk_free_object(obj);
        }
    }
}

static struct vdisk_object *vdisk_find_locked(HANDLE handle)
{
    struct vdisk_object *obj, *next;
    DWORD hflags;

    if (!handle || handle == INVALID_HANDLE_VALUE)
        return NULL;

    LIST_FOR_EACH_ENTRY_SAFE(obj, next, &vdisk_list, struct vdisk_object, entry)
    {
        if (obj->handle == handle)
        {
            if (!GetHandleInformation(handle, &hflags))
            {
                list_remove(&obj->entry);
                vdisk_free_object(obj);
                return NULL;
            }
            return obj;
        }
    }
    return NULL;
}

static void vdisk_complete_overlapped(LPOVERLAPPED overlapped, DWORD status)
{
    if (!overlapped)
        return;
    overlapped->Internal = status;
    overlapped->InternalHigh = 0;
    if (overlapped->hEvent)
        SetEvent(overlapped->hEvent);
}

static void vdisk_set_progress(struct vdisk_object *obj, DWORD status, ULONGLONG current, ULONGLONG total)
{
    obj->last_progress.OperationStatus = status;
    obj->last_progress.CurrentValue = current;
    obj->last_progress.CompletionValue = total;
}

static void vdisk_format_physical_path(WCHAR *buf, ULONG drive_num)
{
    static const WCHAR prefix[] = L"\\\\.\\PhysicalDrive";
    WCHAR digits[16];
    int n = 0, i;
    ULONG val = drive_num;
    SIZE_T plen = lstrlenW(prefix);

    memcpy(buf, prefix, plen * sizeof(WCHAR));
    if (val == 0)
    {
        digits[n++] = '0';
    }
    else
    {
        while (val > 0 && n < 15)
        {
            digits[n++] = (WCHAR)('0' + (val % 10));
            val /= 10;
        }
    }
    for (i = 0; i < n; i++)
        buf[plen + i] = digits[n - 1 - i];
    buf[plen + n] = 0;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    struct vdisk_object *obj, *next;

    if (reason == DLL_PROCESS_DETACH && !reserved)
    {
        EnterCriticalSection(&vdisk_cs);
        LIST_FOR_EACH_ENTRY_SAFE(obj, next, &vdisk_list, struct vdisk_object, entry)
        {
            list_remove(&obj->entry);
            vdisk_free_object(obj);
        }
        LeaveCriticalSection(&vdisk_cs);
    }
    return TRUE;
}

DWORD WINAPI GetStorageDependencyInformation(HANDLE obj, GET_STORAGE_DEPENDENCY_FLAG flags, ULONG size,
                                             STORAGE_DEPENDENCY_INFO *info, ULONG *used)
{
    ULONG temp_size = sizeof(STORAGE_DEPENDENCY_INFO);

    TRACE("(%p, 0x%x, %lu, %p, %p)\n", obj, flags, size, info, used);

    if (used)
        *used = temp_size;

    if (!obj || obj == INVALID_HANDLE_VALUE)
        return ERROR_INVALID_HANDLE;

    if (!info || !size)
        return ERROR_INVALID_PARAMETER;

    if (flags & ~(GET_STORAGE_DEPENDENCY_FLAG_HOST_VOLUMES | GET_STORAGE_DEPENDENCY_FLAG_DISK_HANDLE))
        return ERROR_INVALID_PARAMETER;

    if (size < temp_size)
        return ERROR_INSUFFICIENT_BUFFER;

    info->NumberEntries = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI OpenVirtualDisk(VIRTUAL_STORAGE_TYPE *type, const WCHAR *path, VIRTUAL_DISK_ACCESS_MASK mask,
                             OPEN_VIRTUAL_DISK_FLAG flags, OPEN_VIRTUAL_DISK_PARAMETERS *param, HANDLE *handle)
{
    DWORD desired_access = 0;
    DWORD creation = OPEN_EXISTING;
    HANDLE file_handle;
    LARGE_INTEGER file_size;
    struct vdisk_object *obj;
    ULONG device_id;

    TRACE("(%p, %s, 0x%x, 0x%x, %p, %p)\n", type, wine_dbgstr_w(path), mask, flags, param, handle);

    if (!type || !path || !path[0] || !handle)
        return ERROR_INVALID_PARAMETER;

    if (mask & ~VIRTUAL_DISK_ACCESS_ALL)
        return ERROR_INVALID_PARAMETER;

    if (flags & ~OPEN_VIRTUAL_DISK_FLAG_VALID_MASK)
        return ERROR_INVALID_PARAMETER;

    if (param)
    {
        if (param->Version < OPEN_VIRTUAL_DISK_VERSION_1 || param->Version > OPEN_VIRTUAL_DISK_VERSION_4)
            return ERROR_INVALID_PARAMETER;
        if (param->Version == OPEN_VIRTUAL_DISK_VERSION_2 || param->Version == OPEN_VIRTUAL_DISK_VERSION_3)
        {
            if (mask != VIRTUAL_DISK_ACCESS_NONE)
                return ERROR_INVALID_PARAMETER;
        }
    }

    *handle = INVALID_HANDLE_VALUE;

    if (flags & OPEN_VIRTUAL_DISK_FLAG_BLANK_FILE)
        creation = OPEN_ALWAYS;

    if (mask & (VIRTUAL_DISK_ACCESS_ATTACH_RW | VIRTUAL_DISK_ACCESS_CREATE | VIRTUAL_DISK_ACCESS_METAOPS))
        desired_access = GENERIC_READ | GENERIC_WRITE;
    else if (mask != VIRTUAL_DISK_ACCESS_NONE)
        desired_access = GENERIC_READ;
    else
        desired_access = GENERIC_READ;

    if (param && ((param->Version == OPEN_VIRTUAL_DISK_VERSION_2 && param->Version2.ReadOnly) ||
                  (param->Version == OPEN_VIRTUAL_DISK_VERSION_3 && param->Version3.ReadOnly) ||
                  (param->Version == OPEN_VIRTUAL_DISK_VERSION_4 && param->Version4.ReadOnly)))
    {
        desired_access = GENERIC_READ;
    }

    file_handle = CreateFileW(path, desired_access, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, creation, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file_handle == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (desired_access == (GENERIC_READ | GENERIC_WRITE) && err == ERROR_ACCESS_DENIED &&
            !(mask & VIRTUAL_DISK_ACCESS_ATTACH_RW))
        {
            file_handle = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                      NULL, creation, FILE_ATTRIBUTE_NORMAL, NULL);
            if (file_handle == INVALID_HANDLE_VALUE)
                return GetLastError();
        }
        else
        {
            return err;
        }
    }

    obj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj));
    if (!obj)
    {
        CloseHandle(file_handle);
        return ERROR_OUTOFMEMORY;
    }

    obj->handle = file_handle;
    obj->path = vdisk_strdup_w(path);
    if (!obj->path)
    {
        CloseHandle(file_handle);
        HeapFree(GetProcessHeap(), 0, obj);
        return ERROR_OUTOFMEMORY;
    }

    device_id = type->DeviceId;
    if (device_id == VIRTUAL_STORAGE_TYPE_DEVICE_UNKNOWN)
        device_id = vdisk_detect_device_id(path);
    obj->storage_type.DeviceId = device_id;
    obj->storage_type.VendorId = vdisk_is_zero_guid(&type->VendorId) ? VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT : type->VendorId;
    obj->access_mask = mask;
    obj->block_size = VDISK_DEFAULT_BLOCK_SIZE;
    obj->sector_size = VDISK_DEFAULT_SECTOR_SIZE;
    obj->physical_sector_size = (device_id == VIRTUAL_STORAGE_TYPE_DEVICE_VHDX) ? 4096 : 512;
    obj->provider_subtype = 3; /* dynamic */
    obj->read_only = (desired_access == GENERIC_READ);
    vdisk_generate_guid(&obj->identifier);
    obj->virtual_disk_id = obj->identifier;

    if (GetFileSizeEx(file_handle, &file_size))
    {
        obj->physical_size = (ULONGLONG)file_size.QuadPart;
        obj->virtual_size = obj->physical_size ? obj->physical_size : (1024ULL * 1024ULL);
    }

    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    list_init(&obj->metadata_list);
    list_init(&obj->snapshot_list);

    EnterCriticalSection(&vdisk_cs);
    vdisk_reap_closed_locked();
    list_add_tail(&vdisk_list, &obj->entry);
    LeaveCriticalSection(&vdisk_cs);

    *handle = file_handle;
    return ERROR_SUCCESS;
}

DWORD WINAPI CreateVirtualDisk(PVIRTUAL_STORAGE_TYPE type, PCWSTR path, VIRTUAL_DISK_ACCESS_MASK mask,
                               PSECURITY_DESCRIPTOR sd, CREATE_VIRTUAL_DISK_FLAG flags,
                               ULONG provider_flags, PCREATE_VIRTUAL_DISK_PARAMETERS param,
                               LPOVERLAPPED overlapped, PHANDLE handle)
{
    ULONGLONG max_size = 0;
    ULONG block_size = VDISK_DEFAULT_BLOCK_SIZE;
    ULONG sector_size = VDISK_DEFAULT_SECTOR_SIZE;
    ULONG phys_sector_size = 512;
    const WCHAR *parent_path = NULL;
    const WCHAR *source_path = NULL;
    GUID unique_id = { 0 };
    HANDLE file_handle;
    struct vdisk_object *obj;
    ULONG device_id;
    SECURITY_ATTRIBUTES sa;

    TRACE("(%p, %s, 0x%x, %p, 0x%x, 0x%lx, %p, %p, %p)\n",
          type, wine_dbgstr_w(path), mask, sd, flags, provider_flags, param, overlapped, handle);

    if (!type || !path || !path[0] || !param || !handle)
        return ERROR_INVALID_PARAMETER;

    if (mask & ~VIRTUAL_DISK_ACCESS_ALL)
        return ERROR_INVALID_PARAMETER;

    if (flags & ~CREATE_VIRTUAL_DISK_FLAG_VALID_MASK)
        return ERROR_INVALID_PARAMETER;

    switch (param->Version)
    {
    case CREATE_VIRTUAL_DISK_VERSION_1:
        unique_id = param->Version1.UniqueId;
        max_size = param->Version1.MaximumSize;
        if (param->Version1.BlockSizeInBytes) block_size = param->Version1.BlockSizeInBytes;
        if (param->Version1.SectorSizeInBytes) sector_size = param->Version1.SectorSizeInBytes;
        parent_path = param->Version1.ParentPath;
        source_path = param->Version1.SourcePath;
        break;
    case CREATE_VIRTUAL_DISK_VERSION_2:
        if (mask != VIRTUAL_DISK_ACCESS_NONE)
            return ERROR_INVALID_PARAMETER;
        unique_id = param->Version2.UniqueId;
        max_size = param->Version2.MaximumSize;
        if (param->Version2.BlockSizeInBytes) block_size = param->Version2.BlockSizeInBytes;
        if (param->Version2.SectorSizeInBytes) sector_size = param->Version2.SectorSizeInBytes;
        if (param->Version2.PhysicalSectorSizeInBytes) phys_sector_size = param->Version2.PhysicalSectorSizeInBytes;
        parent_path = param->Version2.ParentPath;
        source_path = param->Version2.SourcePath;
        break;
    case CREATE_VIRTUAL_DISK_VERSION_3:
        if (mask != VIRTUAL_DISK_ACCESS_NONE)
            return ERROR_INVALID_PARAMETER;
        unique_id = param->Version3.UniqueId;
        max_size = param->Version3.MaximumSize;
        if (param->Version3.BlockSizeInBytes) block_size = param->Version3.BlockSizeInBytes;
        if (param->Version3.SectorSizeInBytes) sector_size = param->Version3.SectorSizeInBytes;
        if (param->Version3.PhysicalSectorSizeInBytes) phys_sector_size = param->Version3.PhysicalSectorSizeInBytes;
        parent_path = param->Version3.ParentPath;
        source_path = param->Version3.SourcePath;
        break;
    case CREATE_VIRTUAL_DISK_VERSION_4:
        if (mask != VIRTUAL_DISK_ACCESS_NONE)
            return ERROR_INVALID_PARAMETER;
        unique_id = param->Version4.UniqueId;
        max_size = param->Version4.MaximumSize;
        if (param->Version4.BlockSizeInBytes) block_size = param->Version4.BlockSizeInBytes;
        if (param->Version4.SectorSizeInBytes) sector_size = param->Version4.SectorSizeInBytes;
        if (param->Version4.PhysicalSectorSizeInBytes) phys_sector_size = param->Version4.PhysicalSectorSizeInBytes;
        parent_path = param->Version4.ParentPath;
        source_path = param->Version4.SourcePath;
        break;
    default:
        return ERROR_INVALID_PARAMETER;
    }

    if (sector_size != 512 && sector_size != 4096)
        return ERROR_INVALID_PARAMETER;

    if (!parent_path && !source_path && (max_size == 0 || (max_size % sector_size) != 0))
        return ERROR_INVALID_PARAMETER;

    *handle = INVALID_HANDLE_VALUE;

    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;

    file_handle = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              sd ? &sa : NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file_handle == INVALID_HANDLE_VALUE)
        return GetLastError();

    obj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj));
    if (!obj)
    {
        CloseHandle(file_handle);
        DeleteFileW(path);
        return ERROR_OUTOFMEMORY;
    }

    obj->handle = file_handle;
    obj->path = vdisk_strdup_w(path);
    obj->parent_path = vdisk_strdup_w(parent_path);
    if (!obj->path || (parent_path && !obj->parent_path))
    {
        CloseHandle(file_handle);
        DeleteFileW(path);
        vdisk_free_object(obj);
        return ERROR_OUTOFMEMORY;
    }

    device_id = type->DeviceId;
    if (device_id == VIRTUAL_STORAGE_TYPE_DEVICE_UNKNOWN)
        device_id = vdisk_detect_device_id(path);
    obj->storage_type.DeviceId = device_id;
    obj->storage_type.VendorId = vdisk_is_zero_guid(&type->VendorId) ? VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT : type->VendorId;
    obj->access_mask = mask;
    obj->virtual_size = max_size ? max_size : (1024ULL * 1024ULL);
    obj->physical_size = (flags & CREATE_VIRTUAL_DISK_FLAG_FULL_PHYSICAL_ALLOCATION) ? obj->virtual_size : 0;
    obj->block_size = block_size;
    obj->sector_size = sector_size;
    obj->physical_sector_size = (device_id == VIRTUAL_STORAGE_TYPE_DEVICE_VHDX && phys_sector_size == 512) ? 4096 : phys_sector_size;
    if (parent_path)
        obj->provider_subtype = 4; /* differencing */
    else if (flags & CREATE_VIRTUAL_DISK_FLAG_FULL_PHYSICAL_ALLOCATION)
        obj->provider_subtype = 2; /* fixed */
    else
        obj->provider_subtype = 3; /* dynamic */

    if (vdisk_is_zero_guid(&unique_id))
        vdisk_generate_guid(&obj->identifier);
    else
        obj->identifier = unique_id;
    obj->virtual_disk_id = obj->identifier;

    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    list_init(&obj->metadata_list);
    list_init(&obj->snapshot_list);

    EnterCriticalSection(&vdisk_cs);
    vdisk_reap_closed_locked();
    list_add_tail(&vdisk_list, &obj->entry);
    LeaveCriticalSection(&vdisk_cs);

    *handle = file_handle;
    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI AttachVirtualDisk(HANDLE handle, PSECURITY_DESCRIPTOR sd, ATTACH_VIRTUAL_DISK_FLAG flags,
                               ULONG provider_flags, PATTACH_VIRTUAL_DISK_PARAMETERS param, LPOVERLAPPED overlapped)
{
    struct vdisk_object *obj;

    TRACE("(%p, %p, 0x%x, 0x%lx, %p, %p)\n", handle, sd, flags, provider_flags, param, overlapped);

    if (flags & ~ATTACH_VIRTUAL_DISK_FLAG_VALID_MASK)
        return ERROR_INVALID_PARAMETER;

    if (param && param->Version != ATTACH_VIRTUAL_DISK_VERSION_1 && param->Version != ATTACH_VIRTUAL_DISK_VERSION_2)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (obj->attached)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_SHARING_VIOLATION;
    }

    obj->attached = TRUE;
    if (flags & ATTACH_VIRTUAL_DISK_FLAG_READ_ONLY)
        obj->read_only = TRUE;
    obj->permanent_lifetime = !!(flags & ATTACH_VIRTUAL_DISK_FLAG_PERMANENT_LIFETIME);
    obj->physical_drive_num = (ULONG)InterlockedIncrement(&vdisk_next_drive_num);
    vdisk_format_physical_path(obj->physical_path, obj->physical_drive_num);
    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI DetachVirtualDisk(HANDLE handle, DETACH_VIRTUAL_DISK_FLAG flags, ULONG specific_flags)
{
    struct vdisk_object *obj;

    TRACE("(%p, 0x%x, %lu)\n", handle, flags, specific_flags);

    if (flags != DETACH_VIRTUAL_DISK_FLAG_NONE)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (!obj->attached)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_NOT_READY;
    }

    obj->attached = FALSE;
    obj->physical_path[0] = 0;
    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    return ERROR_SUCCESS;
}

DWORD WINAPI GetVirtualDiskPhysicalPath(HANDLE handle, PULONG size, PWSTR path)
{
    struct vdisk_object *obj;
    ULONG needed;

    TRACE("(%p, %p, %p)\n", handle, size, path);

    if (!size)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (!obj->attached || !obj->physical_path[0])
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_DEV_NOT_EXIST;
    }

    needed = (ULONG)((lstrlenW(obj->physical_path) + 1) * sizeof(WCHAR));
    if (!path || *size < needed)
    {
        *size = needed;
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy(path, obj->physical_path, needed);
    *size = needed;
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI GetAllAttachedVirtualDiskPhysicalPaths(PULONG size, PWSTR buffer)
{
    struct vdisk_object *obj;
    ULONG total_chars = 0;
    ULONG needed_bytes;
    WCHAR *dst;

    TRACE("(%p, %p)\n", size, buffer);

    if (!size)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    vdisk_reap_closed_locked();

    LIST_FOR_EACH_ENTRY(obj, &vdisk_list, struct vdisk_object, entry)
    {
        if (obj->attached && obj->physical_path[0])
            total_chars += (ULONG)lstrlenW(obj->physical_path) + 1;
    }

    /* Multi-sz terminates with an extra NUL (or single NUL when empty) */
    total_chars += 1;
    needed_bytes = total_chars * sizeof(WCHAR);

    if (!buffer || *size < needed_bytes)
    {
        *size = needed_bytes;
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INSUFFICIENT_BUFFER;
    }

    dst = buffer;
    LIST_FOR_EACH_ENTRY(obj, &vdisk_list, struct vdisk_object, entry)
    {
        if (obj->attached && obj->physical_path[0])
        {
            ULONG len = (ULONG)lstrlenW(obj->physical_path) + 1;
            memcpy(dst, obj->physical_path, len * sizeof(WCHAR));
            dst += len;
        }
    }
    *dst = 0;
    *size = needed_bytes;
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI GetVirtualDiskInformation(HANDLE handle, PULONG size, PGET_VIRTUAL_DISK_INFO info, PULONG used)
{
    struct vdisk_object *obj;
    ULONG req_size;
    DWORD ret = ERROR_SUCCESS;

    TRACE("(%p, %p, %p, %p)\n", handle, size, info, used);

    if (!size || !info || *size < sizeof(GET_VIRTUAL_DISK_INFO_VERSION))
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    switch (info->Version)
    {
    case GET_VIRTUAL_DISK_INFO_SIZE:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, Size) + sizeof(info->Size);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->Size.VirtualSize = obj->virtual_size;
        info->Size.PhysicalSize = obj->physical_size;
        info->Size.BlockSize = obj->block_size;
        info->Size.SectorSize = obj->sector_size;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_IDENTIFIER:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, Identifier) + sizeof(info->Identifier);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->Identifier = obj->identifier;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_PARENT_LOCATION:
    {
        ULONG path_chars = obj->parent_path ? ((ULONG)lstrlenW(obj->parent_path) + 2) : 2;
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, ParentLocation.ParentLocationBuffer) + path_chars * sizeof(WCHAR);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->ParentLocation.ParentResolved = (obj->parent_path != NULL);
        if (obj->parent_path)
        {
            ULONG len = (ULONG)lstrlenW(obj->parent_path) + 1;
            memcpy(info->ParentLocation.ParentLocationBuffer, obj->parent_path, len * sizeof(WCHAR));
            info->ParentLocation.ParentLocationBuffer[len] = 0;
        }
        else
        {
            info->ParentLocation.ParentLocationBuffer[0] = 0;
            info->ParentLocation.ParentLocationBuffer[1] = 0;
        }
        if (used) *used = req_size;
        break;
    }

    case GET_VIRTUAL_DISK_INFO_PARENT_IDENTIFIER:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, ParentIdentifier) + sizeof(info->ParentIdentifier);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->ParentIdentifier = obj->parent_identifier;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_PARENT_TIMESTAMP:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, ParentTimestamp) + sizeof(info->ParentTimestamp);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->ParentTimestamp = obj->parent_timestamp;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_VIRTUAL_STORAGE_TYPE:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, VirtualStorageType) + sizeof(info->VirtualStorageType);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->VirtualStorageType = obj->storage_type;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_PROVIDER_SUBTYPE:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, ProviderSubtype) + sizeof(info->ProviderSubtype);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->ProviderSubtype = obj->provider_subtype;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_IS_4K_ALIGNED:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, Is4kAligned) + sizeof(info->Is4kAligned);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->Is4kAligned = (obj->physical_sector_size >= 4096);
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_PHYSICAL_DISK:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, PhysicalDisk) + sizeof(info->PhysicalDisk);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->PhysicalDisk.LogicalSectorSize = obj->sector_size;
        info->PhysicalDisk.PhysicalSectorSize = obj->physical_sector_size;
        info->PhysicalDisk.IsRemote = FALSE;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_VHD_PHYSICAL_SECTOR_SIZE:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, VhdPhysicalSectorSize) + sizeof(info->VhdPhysicalSectorSize);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->VhdPhysicalSectorSize = obj->physical_sector_size;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_SMALLEST_SAFE_VIRTUAL_SIZE:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, SmallestSafeVirtualSize) + sizeof(info->SmallestSafeVirtualSize);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->SmallestSafeVirtualSize = obj->virtual_size;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_FRAGMENTATION:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, FragmentationPercentage) + sizeof(info->FragmentationPercentage);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->FragmentationPercentage = 0;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_IS_LOADED:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, IsLoaded) + sizeof(info->IsLoaded);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->IsLoaded = obj->attached;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_VIRTUAL_DISK_ID:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, VirtualDiskId) + sizeof(info->VirtualDiskId);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->VirtualDiskId = obj->virtual_disk_id;
        if (used) *used = req_size;
        break;

    case GET_VIRTUAL_DISK_INFO_CHANGE_TRACKING_STATE:
        req_size = FIELD_OFFSET(GET_VIRTUAL_DISK_INFO, ChangeTrackingState.MostRecentId) + sizeof(WCHAR);
        if (*size < req_size)
        {
            *size = req_size;
            ret = ERROR_INSUFFICIENT_BUFFER;
            break;
        }
        info->ChangeTrackingState.Enabled = obj->change_tracking_enabled;
        info->ChangeTrackingState.NewerChanges = FALSE;
        info->ChangeTrackingState.MostRecentId[0] = 0;
        if (used) *used = req_size;
        break;

    default:
        ret = ERROR_INVALID_PARAMETER;
        break;
    }

    LeaveCriticalSection(&vdisk_cs);
    return ret;
}

DWORD WINAPI SetVirtualDiskInformation(HANDLE handle, PSET_VIRTUAL_DISK_INFO info)
{
    struct vdisk_object *obj;
    WCHAR *new_path;
    DWORD ret = ERROR_SUCCESS;

    TRACE("(%p, %p)\n", handle, info);

    if (!info)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    switch (info->Version)
    {
    case SET_VIRTUAL_DISK_INFO_PARENT_PATH:
        if (!info->ParentFilePath || !info->ParentFilePath[0])
        {
            ret = ERROR_INVALID_PARAMETER;
            break;
        }
        new_path = vdisk_strdup_w(info->ParentFilePath);
        if (!new_path)
        {
            ret = ERROR_OUTOFMEMORY;
            break;
        }
        HeapFree(GetProcessHeap(), 0, obj->parent_path);
        obj->parent_path = new_path;
        break;

    case SET_VIRTUAL_DISK_INFO_IDENTIFIER:
        obj->identifier = info->UniqueIdentifier;
        break;

    case SET_VIRTUAL_DISK_INFO_PARENT_PATH_WITH_DEPTH:
        if (!info->ParentPathWithDepthInfo.ParentFilePath || !info->ParentPathWithDepthInfo.ParentFilePath[0])
        {
            ret = ERROR_INVALID_PARAMETER;
            break;
        }
        new_path = vdisk_strdup_w(info->ParentPathWithDepthInfo.ParentFilePath);
        if (!new_path)
        {
            ret = ERROR_OUTOFMEMORY;
            break;
        }
        HeapFree(GetProcessHeap(), 0, obj->parent_path);
        obj->parent_path = new_path;
        break;

    case SET_VIRTUAL_DISK_INFO_PHYSICAL_SECTOR_SIZE:
        if (info->VhdPhysicalSectorSize != 512 && info->VhdPhysicalSectorSize != 4096)
        {
            ret = ERROR_INVALID_PARAMETER;
            break;
        }
        obj->physical_sector_size = info->VhdPhysicalSectorSize;
        break;

    case SET_VIRTUAL_DISK_INFO_VIRTUAL_DISK_ID:
        obj->virtual_disk_id = info->VirtualDiskId;
        break;

    case SET_VIRTUAL_DISK_INFO_CHANGE_TRACKING_STATE:
        obj->change_tracking_enabled = !!info->ChangeTrackingEnabled;
        break;

    case SET_VIRTUAL_DISK_INFO_PARENT_LOCATOR:
        if (!info->ParentLocator.ParentFilePath || !info->ParentLocator.ParentFilePath[0])
        {
            ret = ERROR_INVALID_PARAMETER;
            break;
        }
        new_path = vdisk_strdup_w(info->ParentLocator.ParentFilePath);
        if (!new_path)
        {
            ret = ERROR_OUTOFMEMORY;
            break;
        }
        HeapFree(GetProcessHeap(), 0, obj->parent_path);
        obj->parent_path = new_path;
        obj->parent_identifier = info->ParentLocator.LinkageId;
        break;

    default:
        ret = ERROR_INVALID_PARAMETER;
        break;
    }

    LeaveCriticalSection(&vdisk_cs);
    return ret;
}

DWORD WINAPI ExpandVirtualDisk(HANDLE handle, EXPAND_VIRTUAL_DISK_FLAG flags,
                               PEXPAND_VIRTUAL_DISK_PARAMETERS param, LPOVERLAPPED overlapped)
{
    struct vdisk_object *obj;

    TRACE("(%p, 0x%x, %p, %p)\n", handle, flags, param, overlapped);

    if ((flags & ~EXPAND_VIRTUAL_DISK_FLAG_VALID_MASK) || !param || param->Version != EXPAND_VIRTUAL_DISK_VERSION_1)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (param->Version1.NewSize < obj->virtual_size || (param->Version1.NewSize % obj->sector_size) != 0)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_PARAMETER;
    }

    obj->virtual_size = param->Version1.NewSize;
    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI ResizeVirtualDisk(HANDLE handle, RESIZE_VIRTUAL_DISK_FLAG flags,
                               PRESIZE_VIRTUAL_DISK_PARAMETERS param, LPOVERLAPPED overlapped)
{
    struct vdisk_object *obj;

    TRACE("(%p, 0x%x, %p, %p)\n", handle, flags, param, overlapped);

    if ((flags & ~RESIZE_VIRTUAL_DISK_FLAG_VALID_MASK) || !param || param->Version != RESIZE_VIRTUAL_DISK_VERSION_1)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (!(flags & RESIZE_VIRTUAL_DISK_FLAG_RESIZE_TO_SMALLEST_SAFE_VIRTUAL_SIZE))
    {
        if (param->Version1.NewSize == 0 || (param->Version1.NewSize % obj->sector_size) != 0)
        {
            LeaveCriticalSection(&vdisk_cs);
            return ERROR_INVALID_PARAMETER;
        }
        obj->virtual_size = param->Version1.NewSize;
    }

    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI CompactVirtualDisk(HANDLE handle, COMPACT_VIRTUAL_DISK_FLAG flags,
                                PCOMPACT_VIRTUAL_DISK_PARAMETERS param, LPOVERLAPPED overlapped)
{
    struct vdisk_object *obj;

    TRACE("(%p, 0x%x, %p, %p)\n", handle, flags, param, overlapped);

    if (flags & ~COMPACT_VIRTUAL_DISK_FLAG_VALID_MASK)
        return ERROR_INVALID_PARAMETER;

    if (param && param->Version != COMPACT_VIRTUAL_DISK_VERSION_1)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI MergeVirtualDisk(HANDLE handle, MERGE_VIRTUAL_DISK_FLAG flags,
                              PMERGE_VIRTUAL_DISK_PARAMETERS param, LPOVERLAPPED overlapped)
{
    struct vdisk_object *obj;

    TRACE("(%p, 0x%x, %p, %p)\n", handle, flags, param, overlapped);

    if (flags != MERGE_VIRTUAL_DISK_FLAG_NONE || !param)
        return ERROR_INVALID_PARAMETER;

    if (param->Version == MERGE_VIRTUAL_DISK_VERSION_1)
    {
        if (param->Version1.MergeDepth == 0)
            return ERROR_INVALID_PARAMETER;
    }
    else if (param->Version == MERGE_VIRTUAL_DISK_VERSION_2)
    {
        if (param->Version2.MergeSourceDepth == 0 ||
            param->Version2.MergeTargetDepth <= param->Version2.MergeSourceDepth)
            return ERROR_INVALID_PARAMETER;
    }
    else
    {
        return ERROR_INVALID_PARAMETER;
    }

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI MirrorVirtualDisk(HANDLE handle, MIRROR_VIRTUAL_DISK_FLAG flags,
                               PMIRROR_VIRTUAL_DISK_PARAMETERS param, LPOVERLAPPED overlapped)
{
    struct vdisk_object *obj;
    WCHAR *mirror_path;

    TRACE("(%p, 0x%x, %p, %p)\n", handle, flags, param, overlapped);

    if ((flags & ~MIRROR_VIRTUAL_DISK_FLAG_VALID_MASK) || !param ||
        param->Version != MIRROR_VIRTUAL_DISK_VERSION_1 ||
        !param->Version1.MirrorVirtualDiskPath || !param->Version1.MirrorVirtualDiskPath[0])
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (obj->is_mirroring)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_STATE;
    }

    mirror_path = vdisk_strdup_w(param->Version1.MirrorVirtualDiskPath);
    if (!mirror_path)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_OUTOFMEMORY;
    }

    HeapFree(GetProcessHeap(), 0, obj->mirror_path);
    obj->mirror_path = mirror_path;
    obj->is_mirroring = TRUE;
    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI BreakMirrorVirtualDisk(HANDLE handle)
{
    struct vdisk_object *obj;

    TRACE("(%p)\n", handle);

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (!obj->is_mirroring)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_STATE;
    }

    obj->is_mirroring = FALSE;
    HeapFree(GetProcessHeap(), 0, obj->mirror_path);
    obj->mirror_path = NULL;
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI AddVirtualDiskParent(HANDLE handle, PCWSTR parent_path)
{
    struct vdisk_object *obj;
    WCHAR *copy;

    TRACE("(%p, %s)\n", handle, wine_dbgstr_w(parent_path));

    if (!parent_path || !parent_path[0])
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    copy = vdisk_strdup_w(parent_path);
    if (!copy)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_OUTOFMEMORY;
    }

    HeapFree(GetProcessHeap(), 0, obj->parent_path);
    obj->parent_path = copy;
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI GetVirtualDiskOperationProgress(HANDLE handle, LPOVERLAPPED overlapped,
                                             PVIRTUAL_DISK_PROGRESS progress)
{
    struct vdisk_object *obj;

    TRACE("(%p, %p, %p)\n", handle, overlapped, progress);

    if (!overlapped || !progress)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    *progress = obj->last_progress;
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI SetVirtualDiskMetadata(HANDLE handle, LPGUID item, ULONG size, const PVOID data)
{
    struct vdisk_object *obj;
    struct vdisk_metadata_entry *meta;
    BYTE *copy = NULL;

    TRACE("(%p, %s, %lu, %p)\n", handle, wine_dbgstr_guid(item), size, data);

    if (!item || (size > 0 && !data) || size > VDISK_MAX_METADATA_SIZE)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (size > 0)
    {
        copy = HeapAlloc(GetProcessHeap(), 0, size);
        if (!copy)
        {
            LeaveCriticalSection(&vdisk_cs);
            return ERROR_OUTOFMEMORY;
        }
        memcpy(copy, data, size);
    }

    LIST_FOR_EACH_ENTRY(meta, &obj->metadata_list, struct vdisk_metadata_entry, entry)
    {
        if (IsEqualGUID(&meta->id, item))
        {
            HeapFree(GetProcessHeap(), 0, meta->data);
            meta->data = copy;
            meta->size = size;
            LeaveCriticalSection(&vdisk_cs);
            return ERROR_SUCCESS;
        }
    }

    meta = HeapAlloc(GetProcessHeap(), 0, sizeof(*meta));
    if (!meta)
    {
        HeapFree(GetProcessHeap(), 0, copy);
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_OUTOFMEMORY;
    }

    meta->id = *item;
    meta->data = copy;
    meta->size = size;
    list_add_tail(&obj->metadata_list, &meta->entry);
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI GetVirtualDiskMetadata(HANDLE handle, LPGUID item, PULONG size, PVOID data)
{
    struct vdisk_object *obj;
    struct vdisk_metadata_entry *meta;

    TRACE("(%p, %s, %p, %p)\n", handle, wine_dbgstr_guid(item), size, data);

    if (!item || !size)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    LIST_FOR_EACH_ENTRY(meta, &obj->metadata_list, struct vdisk_metadata_entry, entry)
    {
        if (IsEqualGUID(&meta->id, item))
        {
            if (!data || *size < meta->size)
            {
                *size = meta->size;
                LeaveCriticalSection(&vdisk_cs);
                return ERROR_INSUFFICIENT_BUFFER;
            }
            if (meta->size > 0)
                memcpy(data, meta->data, meta->size);
            *size = meta->size;
            LeaveCriticalSection(&vdisk_cs);
            return ERROR_SUCCESS;
        }
    }

    LeaveCriticalSection(&vdisk_cs);
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DeleteVirtualDiskMetadata(HANDLE handle, LPGUID item)
{
    struct vdisk_object *obj;
    struct vdisk_metadata_entry *meta, *next;

    TRACE("(%p, %s)\n", handle, wine_dbgstr_guid(item));

    if (!item)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    LIST_FOR_EACH_ENTRY_SAFE(meta, next, &obj->metadata_list, struct vdisk_metadata_entry, entry)
    {
        if (IsEqualGUID(&meta->id, item))
        {
            list_remove(&meta->entry);
            HeapFree(GetProcessHeap(), 0, meta->data);
            HeapFree(GetProcessHeap(), 0, meta);
            LeaveCriticalSection(&vdisk_cs);
            return ERROR_SUCCESS;
        }
    }

    LeaveCriticalSection(&vdisk_cs);
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI EnumerateVirtualDiskMetadata(HANDLE handle, PULONG count, LPGUID items)
{
    struct vdisk_object *obj;
    struct vdisk_metadata_entry *meta;
    ULONG total = 0, i = 0;

    TRACE("(%p, %p, %p)\n", handle, count, items);

    if (!count)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    LIST_FOR_EACH_ENTRY(meta, &obj->metadata_list, struct vdisk_metadata_entry, entry)
        total++;

    if (*count < total || (total > 0 && !items))
    {
        *count = total;
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_MORE_DATA;
    }

    LIST_FOR_EACH_ENTRY(meta, &obj->metadata_list, struct vdisk_metadata_entry, entry)
        items[i++] = meta->id;

    *count = total;
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI TakeSnapshotVhdSet(HANDLE handle, const PTAKE_SNAPSHOT_VHDSET_PARAMETERS param,
                                TAKE_SNAPSHOT_VHDSET_FLAG flags)
{
    struct vdisk_object *obj;
    struct vdisk_snapshot_entry *snap;

    TRACE("(%p, %p, 0x%x)\n", handle, param, flags);

    if (!param || param->Version != TAKE_SNAPSHOT_VHDSET_VERSION_1)
        return ERROR_INVALID_PARAMETER;

    if (flags & ~TAKE_SNAPSHOT_VHDSET_FLAG_WRITEABLE)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    LIST_FOR_EACH_ENTRY(snap, &obj->snapshot_list, struct vdisk_snapshot_entry, entry)
    {
        if (IsEqualGUID(&snap->id, &param->Version1.SnapshotId))
        {
            LeaveCriticalSection(&vdisk_cs);
            return ERROR_ALREADY_EXISTS;
        }
    }

    snap = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*snap));
    if (!snap)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_OUTOFMEMORY;
    }

    snap->id = param->Version1.SnapshotId;
    if (vdisk_is_zero_guid(&snap->id))
        vdisk_generate_guid(&snap->id);
    snap->writeable = !!(flags & TAKE_SNAPSHOT_VHDSET_FLAG_WRITEABLE);
    list_add_tail(&obj->snapshot_list, &snap->entry);
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI DeleteSnapshotVhdSet(HANDLE handle, const PDELETE_SNAPSHOT_VHDSET_PARAMETERS param,
                                  DELETE_SNAPSHOT_VHDSET_FLAG flags)
{
    struct vdisk_object *obj;
    struct vdisk_snapshot_entry *snap, *next;

    TRACE("(%p, %p, 0x%x)\n", handle, param, flags);

    if (!param || param->Version != DELETE_SNAPSHOT_VHDSET_VERSION_1)
        return ERROR_INVALID_PARAMETER;

    if (flags & ~DELETE_SNAPSHOT_VHDSET_FLAG_PERSIST_RCT)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    LIST_FOR_EACH_ENTRY_SAFE(snap, next, &obj->snapshot_list, struct vdisk_snapshot_entry, entry)
    {
        if (IsEqualGUID(&snap->id, &param->Version1.SnapshotId))
        {
            list_remove(&snap->entry);
            HeapFree(GetProcessHeap(), 0, snap->file_path);
            HeapFree(GetProcessHeap(), 0, snap);
            LeaveCriticalSection(&vdisk_cs);
            return ERROR_SUCCESS;
        }
    }

    LeaveCriticalSection(&vdisk_cs);
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI ApplySnapshotVhdSet(HANDLE handle, const PAPPLY_SNAPSHOT_VHDSET_PARAMETERS param,
                                 APPLY_SNAPSHOT_VHDSET_FLAG flags)
{
    struct vdisk_object *obj;
    struct vdisk_snapshot_entry *snap;
    BOOL found = FALSE;

    TRACE("(%p, %p, 0x%x)\n", handle, param, flags);

    if (!param || param->Version != APPLY_SNAPSHOT_VHDSET_VERSION_1)
        return ERROR_INVALID_PARAMETER;

    if (flags & ~APPLY_SNAPSHOT_VHDSET_FLAG_WRITEABLE)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    LIST_FOR_EACH_ENTRY(snap, &obj->snapshot_list, struct vdisk_snapshot_entry, entry)
    {
        if (IsEqualGUID(&snap->id, &param->Version1.SnapshotId))
        {
            found = TRUE;
            break;
        }
    }

    LeaveCriticalSection(&vdisk_cs);
    return found ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI ModifyVhdSet(HANDLE handle, const PMODIFY_VHDSET_PARAMETERS param, MODIFY_VHDSET_FLAG flags)
{
    struct vdisk_object *obj;
    struct vdisk_snapshot_entry *snap, *next;
    DWORD ret = ERROR_SUCCESS;

    TRACE("(%p, %p, 0x%x)\n", handle, param, flags);

    if (!param || (flags & ~MODIFY_VHDSET_FLAG_WRITEABLE_SNAPSHOT))
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    switch (param->Version)
    {
    case MODIFY_VHDSET_SNAPSHOT_PATH:
        if (!param->SnapshotPath.SnapshotFilePath || !param->SnapshotPath.SnapshotFilePath[0])
        {
            ret = ERROR_INVALID_PARAMETER;
            break;
        }
        ret = ERROR_FILE_NOT_FOUND;
        LIST_FOR_EACH_ENTRY(snap, &obj->snapshot_list, struct vdisk_snapshot_entry, entry)
        {
            if (IsEqualGUID(&snap->id, &param->SnapshotPath.SnapshotId))
            {
                WCHAR *copy = vdisk_strdup_w(param->SnapshotPath.SnapshotFilePath);
                if (!copy)
                {
                    ret = ERROR_OUTOFMEMORY;
                    break;
                }
                HeapFree(GetProcessHeap(), 0, snap->file_path);
                snap->file_path = copy;
                ret = ERROR_SUCCESS;
                break;
            }
        }
        break;

    case MODIFY_VHDSET_REMOVE_SNAPSHOT:
        ret = ERROR_FILE_NOT_FOUND;
        LIST_FOR_EACH_ENTRY_SAFE(snap, next, &obj->snapshot_list, struct vdisk_snapshot_entry, entry)
        {
            if (IsEqualGUID(&snap->id, &param->SnapshotId))
            {
                list_remove(&snap->entry);
                HeapFree(GetProcessHeap(), 0, snap->file_path);
                HeapFree(GetProcessHeap(), 0, snap);
                ret = ERROR_SUCCESS;
                break;
            }
        }
        break;

    case MODIFY_VHDSET_DEFAULT_SNAPSHOT_PATH:
        if (!param->DefaultFilePath || !param->DefaultFilePath[0])
            ret = ERROR_INVALID_PARAMETER;
        break;

    default:
        ret = ERROR_INVALID_PARAMETER;
        break;
    }

    LeaveCriticalSection(&vdisk_cs);
    return ret;
}

DWORD WINAPI ForkVirtualDisk(HANDLE handle, FORK_VIRTUAL_DISK_FLAG flags,
                             const PFORK_VIRTUAL_DISK_PARAMETERS param, LPOVERLAPPED overlapped)
{
    struct vdisk_object *obj;
    WCHAR *fork_path;

    TRACE("(%p, 0x%x, %p, %p)\n", handle, flags, param, overlapped);

    if ((flags & ~FORK_VIRTUAL_DISK_FLAG_EXISTING_FILE) || !param ||
        param->Version != FORK_VIRTUAL_DISK_VERSION_1 ||
        !param->Version1.ForkedVirtualDiskPath || !param->Version1.ForkedVirtualDiskPath[0])
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (obj->is_forking)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_STATE;
    }

    fork_path = vdisk_strdup_w(param->Version1.ForkedVirtualDiskPath);
    if (!fork_path)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_OUTOFMEMORY;
    }

    HeapFree(GetProcessHeap(), 0, obj->fork_path);
    obj->fork_path = fork_path;
    obj->is_forking = TRUE;
    vdisk_set_progress(obj, ERROR_SUCCESS, 100, 100);
    LeaveCriticalSection(&vdisk_cs);

    vdisk_complete_overlapped(overlapped, ERROR_SUCCESS);
    return ERROR_SUCCESS;
}

DWORD WINAPI CompleteForkVirtualDisk(HANDLE handle)
{
    struct vdisk_object *obj;

    TRACE("(%p)\n", handle);

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (!obj->is_forking)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_STATE;
    }

    obj->is_forking = FALSE;
    HeapFree(GetProcessHeap(), 0, obj->fork_path);
    obj->fork_path = NULL;
    LeaveCriticalSection(&vdisk_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI QueryChangesVirtualDisk(HANDLE handle, PCWSTR change_tracking_id, ULONG64 byte_offset,
                                     ULONG64 byte_length, QUERY_CHANGES_VIRTUAL_DISK_FLAG flags,
                                     PQUERY_CHANGES_VIRTUAL_DISK_RANGE ranges, PULONG range_count,
                                     PULONG64 processed_length)
{
    struct vdisk_object *obj;
    BOOL enabled;

    TRACE("(%p, %s, %I64u, %I64u, 0x%x, %p, %p, %p)\n",
          handle, wine_dbgstr_w(change_tracking_id), byte_offset, byte_length,
          flags, ranges, range_count, processed_length);

    if (!change_tracking_id || !change_tracking_id[0] || flags != QUERY_CHANGES_VIRTUAL_DISK_FLAG_NONE ||
        !range_count || !processed_length || (*range_count > 0 && !ranges))
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }
    enabled = obj->change_tracking_enabled;
    LeaveCriticalSection(&vdisk_cs);

    if (!enabled)
    {
        *range_count = 0;
        *processed_length = 0;
        return ERROR_NOT_SUPPORTED;
    }

    *range_count = 0;
    *processed_length = byte_length;
    return ERROR_SUCCESS;
}

DWORD WINAPI RawSCSIVirtualDisk(HANDLE handle, const PRAW_SCSI_VIRTUAL_DISK_PARAMETERS param,
                                RAW_SCSI_VIRTUAL_DISK_FLAG flags, PRAW_SCSI_VIRTUAL_DISK_RESPONSE response)
{
    struct vdisk_object *obj;

    TRACE("(%p, %p, 0x%x, %p)\n", handle, param, flags, response);

    if (!param || param->Version != RAW_SCSI_VIRTUAL_DISK_VERSION_1 ||
        flags != RAW_SCSI_VIRTUAL_DISK_FLAG_NONE || !response)
        return ERROR_INVALID_PARAMETER;

    if (!param->Version1.Cdb || param->Version1.CdbLength == 0)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&vdisk_cs);
    obj = vdisk_find_locked(handle);
    if (!obj)
    {
        LeaveCriticalSection(&vdisk_cs);
        return ERROR_INVALID_HANDLE;
    }
    LeaveCriticalSection(&vdisk_cs);

    memset(response, 0, sizeof(*response));
    response->Version = RAW_SCSI_VIRTUAL_DISK_VERSION_1;
    return ERROR_NOT_SUPPORTED;
}
