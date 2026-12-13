/*
 * Boot Configuration Data API (bcd.dll)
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(bcd);

/* Standard BCD and GPT Partition GUID data exports */
const GUID GUID_BAD_MEMORY_GROUP = { 0x5189b25c, 0x5558, 0x4bf2, { 0xbc, 0xa4, 0x28, 0x9b, 0x11, 0xbd, 0x29, 0xe2 } };
const GUID GUID_BOOT_LOADER_SETTINGS_GROUP = { 0x6efb52bf, 0x1766, 0x41db, { 0xa6, 0xb3, 0x0e, 0xe5, 0xef, 0xf7, 0x2b, 0xd7 } };
const GUID GUID_CURRENT_BOOT_ENTRY = { 0xfa926493, 0x6f1c, 0x4193, { 0xa4, 0x14, 0x58, 0xf0, 0xb2, 0x45, 0x6d, 0x1e } };
const GUID GUID_DEBUGGER_SETTINGS_GROUP = { 0x4636856e, 0x540f, 0x4170, { 0xa1, 0x30, 0xa8, 0x47, 0x76, 0xf4, 0xc6, 0x54 } };
const GUID GUID_DEFAULT_BOOT_ENTRY = { 0x1cae1eb7, 0xa0df, 0x4d4d, { 0x98, 0x51, 0x48, 0x60, 0xe3, 0x4e, 0xf5, 0x35 } };
const GUID GUID_EMS_SETTINGS_GROUP = { 0x0ce4991b, 0xe6b3, 0x4b16, { 0xb2, 0x3c, 0x5e, 0x0d, 0x92, 0x50, 0xe5, 0xd9 } };
const GUID GUID_FIRMWARE_BOOTMGR = { 0xa5a30fa2, 0x3d06, 0x4e9f, { 0xb5, 0xf4, 0xa0, 0x1d, 0xf9, 0xd1, 0xfc, 0xba } };
const GUID GUID_GLOBAL_SETTINGS_GROUP = { 0x7ea2e1ac, 0x2e61, 0x4728, { 0xaa, 0xa3, 0x89, 0x6d, 0x9d, 0x0a, 0x9f, 0x0e } };
const GUID GUID_HYPERVISOR_SETTINGS_GROUP = { 0x7ff607e0, 0x4395, 0x11db, { 0xb0, 0xde, 0x08, 0x00, 0x20, 0x0c, 0x9a, 0x66 } };
const GUID GUID_KERNEL_DEBUGGER_SETTINGS_GROUP = { 0x313e8eed, 0x7098, 0x4586, { 0xa9, 0xbf, 0x30, 0x9c, 0x61, 0xf8, 0xd4, 0x49 } };
const GUID GUID_RESUME_LOADER_SETTINGS_GROUP = { 0x1afa9c49, 0x16ab, 0x4a5c, { 0x90, 0x1b, 0x21, 0x28, 0x02, 0xda, 0x94, 0x60 } };
const GUID GUID_VHD_BOOT_OPTIONS = { 0xa62c8016, 0xca4e, 0x4687, { 0x80, 0x32, 0xd6, 0x66, 0xc5, 0x1a, 0x28, 0x0c } };
const GUID GUID_WINDOWS_BOOTMGR = { 0x9dea862c, 0x5cdd, 0x4e70, { 0xac, 0xc1, 0xf3, 0x2b, 0x34, 0x4d, 0x47, 0x95 } };
const GUID GUID_WINDOWS_LEGACY_NTLDR = { 0x466f5a88, 0x0af2, 0x4f76, { 0x90, 0x38, 0x09, 0x5b, 0x17, 0x0d, 0xc2, 0x1c } };
const GUID GUID_WINDOWS_MEMORY_TESTER = { 0xb2721d73, 0x1db4, 0x4c62, { 0xbf, 0x78, 0xc5, 0x48, 0xa8, 0x80, 0x14, 0x2d } };
const GUID GUID_WINDOWS_OS_TARGET_TEMPLATE_EFI = { 0xb012b84d, 0xc47c, 0x4ed5, { 0xb7, 0x22, 0xc0, 0xc4, 0x21, 0x63, 0xe5, 0x69 } };
const GUID GUID_WINDOWS_OS_TARGET_TEMPLATE_PCAT = { 0xa1943bbc, 0xea85, 0x487c, { 0x97, 0xc7, 0xc9, 0xed, 0xe9, 0x08, 0xa3, 0x8a } };
const GUID GUID_WINDOWS_RESUME_TARGET_TEMPLATE_EFI = { 0x0c334284, 0x9a41, 0x4de1, { 0x99, 0xb3, 0xa7, 0xe8, 0x7e, 0x8f, 0xf0, 0x7e } };
const GUID GUID_WINDOWS_RESUME_TARGET_TEMPLATE_PCAT = { 0x98b02a23, 0x0674, 0x4ce7, { 0xbd, 0xad, 0xe0, 0xa1, 0x5a, 0x8f, 0xf9, 0x7b } };
const GUID GUID_WINDOWS_SETUP_EFI = { 0x7254a080, 0x1510, 0x4e85, { 0xac, 0x0f, 0xe7, 0xfb, 0x3d, 0x44, 0x47, 0x36 } };
const GUID GUID_WINDOWS_SETUP_PCAT = { 0xcbd971bf, 0xb7b8, 0x4885, { 0x95, 0x1a, 0xfa, 0x03, 0x04, 0x4f, 0x5d, 0x71 } };
const GUID GUID_WINDOWS_SETUP_RAMDISK_OPTIONS = { 0xae5534e0, 0xa924, 0x466c, { 0xb8, 0x36, 0x75, 0x85, 0x39, 0xa3, 0xee, 0x3a } };
const GUID PARTITION_BASIC_DATA_GUID = { 0xebd0a0a2, 0xb9e5, 0x4433, { 0x87, 0xc0, 0x68, 0xb6, 0xb7, 0x26, 0x99, 0xc7 } };
const GUID PARTITION_CLUSTER_GUID = { 0xdb97dba9, 0x0840, 0x4bae, { 0x97, 0xf0, 0xff, 0xb9, 0xa3, 0x27, 0xc7, 0xe1 } };
const GUID PARTITION_ENTRY_UNUSED_GUID = { 0x00000000, 0x0000, 0x0000, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } };
const GUID PARTITION_LDM_DATA_GUID = { 0xaf9b60a0, 0x1431, 0x4f62, { 0xbc, 0x68, 0x33, 0x11, 0x71, 0x4a, 0x69, 0xad } };
const GUID PARTITION_LDM_METADATA_GUID = { 0x5808c8aa, 0x7e8f, 0x42e0, { 0x85, 0xd2, 0xe1, 0xe9, 0x04, 0x34, 0xcf, 0xb3 } };
const GUID PARTITION_MSFT_RECOVERY_GUID = { 0xde94bba4, 0x06d1, 0x4d40, { 0xa1, 0x6a, 0xbf, 0xd5, 0x01, 0x79, 0xd6, 0xac } };
const GUID PARTITION_MSFT_RESERVED_GUID = { 0xe3c9e316, 0x0b5c, 0x4db8, { 0x81, 0x7d, 0xf9, 0x2d, 0xf0, 0x02, 0x15, 0xae } };
const GUID PARTITION_MSFT_SNAPSHOT_GUID = { 0xcaddebf1, 0x4400, 0x4de8, { 0xb1, 0x03, 0x12, 0x11, 0x7d, 0xcf, 0x3c, 0xcf } };
const GUID PARTITION_SPACES_GUID = { 0xe75caf8f, 0xf680, 0x4cee, { 0xaf, 0xa3, 0xb0, 0x01, 0xe5, 0x6e, 0xfc, 0x2d } };
const GUID PARTITION_SYSTEM_GUID = { 0xc12a7328, 0xf81f, 0x11d2, { 0xba, 0x4b, 0x00, 0xa0, 0xc9, 0x3e, 0xc9, 0x3b } };

#define BCD_STORE_MAGIC  0x42434453 /* 'BCDS' */
#define BCD_OBJECT_MAGIC 0x4243444F /* 'BCDO' */

struct bcd_store
{
    DWORD magic;
    DWORD flags;
};

struct bcd_object
{
    DWORD magic;
    GUID identifier;
    ULONG type;
};

static struct bcd_store *bcd_alloc_store(DWORD flags)
{
    struct bcd_store *store = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*store));
    if (store)
    {
        store->magic = BCD_STORE_MAGIC;
        store->flags = flags;
    }
    return store;
}

static struct bcd_object *bcd_alloc_object(const GUID *id, ULONG type)
{
    struct bcd_object *obj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj));
    if (obj)
    {
        obj->magic = BCD_OBJECT_MAGIC;
        if (id)
            obj->identifier = *id;
        obj->type = type;
    }
    return obj;
}

NTSTATUS WINAPI BcdEnumerateElementsWithFlags(HANDLE object, ULONG flags, void *buffer,
        ULONG *buffer_size, ULONG *element_count);
NTSTATUS WINAPI BcdExportStoreEx(const UNICODE_STRING *file_name, ULONG flags, void *reserved);
NTSTATUS WINAPI BcdGetElementDataWithFlags(HANDLE object, ULONG type, ULONG flags,
        void *buffer, ULONG *buffer_size);
NTSTATUS WINAPI BcdImportStoreWithFlags(const UNICODE_STRING *file_name, ULONG flags);
NTSTATUS WINAPI BcdSetElementDataWithFlags(HANDLE object, ULONG type, ULONG flags,
        const void *buffer, ULONG buffer_size);

NTSTATUS WINAPI BcdCloseObject(HANDLE object)
{
    struct bcd_object *obj = object;

    TRACE("(%p)\n", object);
    if (!obj || obj->magic != BCD_OBJECT_MAGIC)
        return STATUS_INVALID_HANDLE;
    obj->magic = 0;
    HeapFree(GetProcessHeap(), 0, obj);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdCloseStore(HANDLE store_handle)
{
    struct bcd_store *store = store_handle;

    TRACE("(%p)\n", store_handle);
    if (!store || store->magic != BCD_STORE_MAGIC)
        return STATUS_INVALID_HANDLE;
    store->magic = 0;
    HeapFree(GetProcessHeap(), 0, store);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdCopyObject(HANDLE dst_store, HANDLE src_object, ULONG flags,
        const GUID *new_id, HANDLE *dst_object)
{
    struct bcd_store *store = dst_store;
    struct bcd_object *src = src_object;
    struct bcd_object *dst;

    FIXME("(%p, %p, %#lx, %s, %p) stub\n", dst_store, src_object, flags, debugstr_guid(new_id), dst_object);
    if (!store || store->magic != BCD_STORE_MAGIC || !src || src->magic != BCD_OBJECT_MAGIC || !dst_object)
        return STATUS_INVALID_PARAMETER;

    dst = bcd_alloc_object(new_id ? new_id : &src->identifier, src->type);
    if (!dst)
        return STATUS_NO_MEMORY;
    *dst_object = dst;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdCopyObjectEx(HANDLE dst_store, HANDLE src_object, const GUID *new_id,
        ULONG flags, void *reserved, HANDLE *dst_object)
{
    FIXME("(%p, %p, %s, %#lx, %p, %p) stub\n", dst_store, src_object, debugstr_guid(new_id),
          flags, reserved, dst_object);
    return BcdCopyObject(dst_store, src_object, flags, new_id, dst_object);
}

NTSTATUS WINAPI BcdCopyObjects(HANDLE dst_store, HANDLE src_store, ULONG type, ULONG flags)
{
    FIXME("(%p, %p, %#lx, %#lx) stub\n", dst_store, src_store, type, flags);
    if (!dst_store || !src_store)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdCreateObject(HANDLE store_handle, const GUID *identifier, ULONG type, HANDLE *object)
{
    struct bcd_store *store = store_handle;
    struct bcd_object *obj;

    TRACE("(%p, %s, %#lx, %p)\n", store_handle, debugstr_guid(identifier), type, object);
    if (!store || store->magic != BCD_STORE_MAGIC || !identifier || !object)
        return STATUS_INVALID_PARAMETER;

    obj = bcd_alloc_object(identifier, type);
    if (!obj)
        return STATUS_NO_MEMORY;
    *object = obj;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdCreateStore(const UNICODE_STRING *file_name, HANDLE *store_handle)
{
    struct bcd_store *store;

    FIXME("(%p, %p) stub\n", file_name, store_handle);
    if (!file_name || !store_handle)
        return STATUS_INVALID_PARAMETER;

    store = bcd_alloc_store(0);
    if (!store)
        return STATUS_NO_MEMORY;
    *store_handle = store;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdDeleteElement(HANDLE object, ULONG type)
{
    struct bcd_object *obj = object;

    FIXME("(%p, %#lx) stub\n", object, type);
    if (!obj || obj->magic != BCD_OBJECT_MAGIC)
        return STATUS_INVALID_HANDLE;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BcdDeleteObject(HANDLE object)
{
    struct bcd_object *obj = object;

    FIXME("(%p) stub\n", object);
    if (!obj || obj->magic != BCD_OBJECT_MAGIC)
        return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdDeleteObjectReferences(HANDLE store_handle, const GUID *identifier)
{
    struct bcd_store *store = store_handle;

    FIXME("(%p, %s) stub\n", store_handle, debugstr_guid(identifier));
    if (!store || store->magic != BCD_STORE_MAGIC || !identifier)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdDeleteSystemStore(void)
{
    FIXME("() stub\n");
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdEnumerateAndUnpackElements(HANDLE store_handle, HANDLE object, ULONG flags,
        void *buffer, ULONG *buffer_size, ULONG *element_count)
{
    FIXME("(%p, %p, %#lx, %p, %p, %p) stub\n", store_handle, object, flags, buffer, buffer_size, element_count);
    if (!object || !buffer_size || !element_count)
        return STATUS_INVALID_PARAMETER;
    *buffer_size = 0;
    *element_count = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdEnumerateElementTypes(HANDLE object, void *buffer, ULONG *buffer_size, ULONG *element_count)
{
    FIXME("(%p, %p, %p, %p) stub\n", object, buffer, buffer_size, element_count);
    if (!object || !buffer_size || !element_count)
        return STATUS_INVALID_PARAMETER;
    *buffer_size = 0;
    *element_count = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdEnumerateElements(HANDLE object, void *buffer, ULONG *buffer_size, ULONG *element_count)
{
    return BcdEnumerateElementsWithFlags(object, 0, buffer, buffer_size, element_count);
}

NTSTATUS WINAPI BcdEnumerateElementsWithFlags(HANDLE object, ULONG flags, void *buffer,
        ULONG *buffer_size, ULONG *element_count)
{
    FIXME("(%p, %#lx, %p, %p, %p) stub\n", object, flags, buffer, buffer_size, element_count);
    if (!object || !buffer_size || !element_count)
        return STATUS_INVALID_PARAMETER;
    *buffer_size = 0;
    *element_count = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdEnumerateObjects(HANDLE store_handle, void *enum_desc, void *buffer,
        ULONG *buffer_size, ULONG *object_count)
{
    struct bcd_store *store = store_handle;

    FIXME("(%p, %p, %p, %p, %p) stub\n", store_handle, enum_desc, buffer, buffer_size, object_count);
    if (!store || store->magic != BCD_STORE_MAGIC || !buffer_size || !object_count)
        return STATUS_INVALID_PARAMETER;
    *buffer_size = 0;
    *object_count = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdExportStore(const UNICODE_STRING *file_name)
{
    return BcdExportStoreEx(file_name, 0, NULL);
}

NTSTATUS WINAPI BcdExportStoreEx(const UNICODE_STRING *file_name, ULONG flags, void *reserved)
{
    FIXME("(%p, %#lx, %p) stub\n", file_name, flags, reserved);
    if (!file_name)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdFlushStore(HANDLE store_handle)
{
    struct bcd_store *store = store_handle;

    TRACE("(%p)\n", store_handle);
    if (!store || store->magic != BCD_STORE_MAGIC)
        return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdForciblyUnloadStore(const UNICODE_STRING *file_name)
{
    FIXME("(%p) stub\n", file_name);
    if (!file_name)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdGetElementData(HANDLE object, ULONG type, void *buffer, ULONG *buffer_size)
{
    return BcdGetElementDataWithFlags(object, type, 0, buffer, buffer_size);
}

NTSTATUS WINAPI BcdGetElementDataWithFlags(HANDLE object, ULONG type, ULONG flags,
        void *buffer, ULONG *buffer_size)
{
    struct bcd_object *obj = object;

    FIXME("(%p, %#lx, %#lx, %p, %p) stub\n", object, type, flags, buffer, buffer_size);
    if (!obj || obj->magic != BCD_OBJECT_MAGIC || !buffer_size)
        return STATUS_INVALID_PARAMETER;
    *buffer_size = 0;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BcdGetSystemStorePath(WCHAR **path)
{
    FIXME("(%p) stub\n", path);
    if (!path)
        return STATUS_INVALID_PARAMETER;
    *path = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdImportStore(const UNICODE_STRING *file_name)
{
    return BcdImportStoreWithFlags(file_name, 0);
}

NTSTATUS WINAPI BcdImportStoreWithFlags(const UNICODE_STRING *file_name, ULONG flags)
{
    FIXME("(%p, %#lx) stub\n", file_name, flags);
    if (!file_name)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdMarkAsSystemStore(HANDLE store_handle)
{
    struct bcd_store *store = store_handle;

    FIXME("(%p) stub\n", store_handle);
    if (!store || store->magic != BCD_STORE_MAGIC)
        return STATUS_INVALID_HANDLE;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdMigrateObjectElementValues(HANDLE template_obj, HANDLE src_obj, HANDLE dst_obj)
{
    FIXME("(%p, %p, %p) stub\n", template_obj, src_obj, dst_obj);
    if (!template_obj || !src_obj || !dst_obj)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdOpenObject(HANDLE store_handle, const GUID *identifier, HANDLE *object)
{
    struct bcd_store *store = store_handle;
    struct bcd_object *obj;

    FIXME("(%p, %s, %p) stub\n", store_handle, debugstr_guid(identifier), object);
    if (!store || store->magic != BCD_STORE_MAGIC || !identifier || !object)
        return STATUS_INVALID_PARAMETER;

    obj = bcd_alloc_object(identifier, 0);
    if (!obj)
        return STATUS_NO_MEMORY;
    *object = obj;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdOpenStore(const UNICODE_STRING *file_name, ULONG flags, HANDLE *store_handle)
{
    struct bcd_store *store;

    FIXME("(%p, %#lx, %p) stub\n", file_name, flags, store_handle);
    if (!store_handle)
        return STATUS_INVALID_PARAMETER;

    store = bcd_alloc_store(flags);
    if (!store)
        return STATUS_NO_MEMORY;
    *store_handle = store;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdOpenStoreFromFile(const UNICODE_STRING *file_name, HANDLE *store_handle)
{
    if (!file_name)
        return STATUS_INVALID_PARAMETER_1;
    return BcdOpenStore(file_name, 0, store_handle);
}

NTSTATUS WINAPI BcdOpenSystemStore(HANDLE *store_handle)
{
    FIXME("(%p) stub\n", store_handle);
    return BcdOpenStore(NULL, 0, store_handle);
}

NTSTATUS WINAPI BcdQueryObject(HANDLE object, ULONG version, void *description, GUID *identifier)
{
    struct bcd_object *obj = object;

    FIXME("(%p, %lu, %p, %p) stub\n", object, version, description, identifier);
    if (!obj || obj->magic != BCD_OBJECT_MAGIC)
        return STATUS_INVALID_HANDLE;
    if (identifier)
        *identifier = obj->identifier;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdSetElementData(HANDLE object, ULONG type, const void *buffer, ULONG buffer_size)
{
    return BcdSetElementDataWithFlags(object, type, 0, buffer, buffer_size);
}

NTSTATUS WINAPI BcdSetElementDataWithFlags(HANDLE object, ULONG type, ULONG flags,
        const void *buffer, ULONG buffer_size)
{
    struct bcd_object *obj = object;

    FIXME("(%p, %#lx, %#lx, %p, %lu) stub\n", object, type, flags, buffer, buffer_size);
    if (!obj || obj->magic != BCD_OBJECT_MAGIC)
        return STATUS_INVALID_HANDLE;
    if (buffer_size && !buffer)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI BcdSetLogging(ULONG level, void *callback)
{
    FIXME("(%lu, %p) stub\n", level, callback);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BcdSetSystemStoreDevice(const UNICODE_STRING *device_name)
{
    FIXME("(%p) stub\n", device_name);
    if (!device_name)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SyspartDirectGetSystemDisk(WCHAR *buffer, ULONG buffer_size, ULONG *required_size)
{
    FIXME("(%p, %lu, %p) stub\n", buffer, buffer_size, required_size);
    if (required_size)
        *required_size = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SyspartDirectGetSystemPartition(WCHAR *buffer, ULONG buffer_size, ULONG *required_size)
{
    FIXME("(%p, %lu, %p) stub\n", buffer, buffer_size, required_size);
    if (required_size)
        *required_size = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SyspartDirectSetSystemDevice(const UNICODE_STRING *device_name)
{
    FIXME("(%p) stub\n", device_name);
    if (!device_name)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SyspartGetPhysicalPartitions(WCHAR *buffer, ULONG buffer_size, ULONG *required_size)
{
    FIXME("(%p, %lu, %p) stub\n", buffer, buffer_size, required_size);
    if (required_size)
        *required_size = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SyspartGetSystemDisk(WCHAR *buffer, ULONG buffer_size, ULONG *required_size)
{
    FIXME("(%p, %lu, %p) stub\n", buffer, buffer_size, required_size);
    if (required_size)
        *required_size = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SyspartGetSystemPartition(WCHAR *buffer, ULONG buffer_size, ULONG *required_size)
{
    FIXME("(%p, %lu, %p) stub\n", buffer, buffer_size, required_size);
    if (required_size)
        *required_size = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SyspartIsSpace(const UNICODE_STRING *device_name, BOOLEAN *is_space)
{
    FIXME("(%p, %p) stub\n", device_name, is_space);
    if (!is_space)
        return STATUS_INVALID_PARAMETER;
    *is_space = FALSE;
    return STATUS_SUCCESS;
}
