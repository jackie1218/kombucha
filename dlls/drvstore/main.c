/*
 * User-mode Driver Store API library (drvstore.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(drvstore);

#define DRVSTORE_HANDLE_MAGIC 0x44535452
#define DRVPACKAGE_MAGIC      0x44504b47

struct driver_store
{
    DWORD magic;
    DWORD flags;
    WCHAR *system_root;
    WCHAR *boot_drive;
};

struct driver_package
{
    DWORD magic;
    WORD processor_arch;
    DWORD flags;
    WCHAR *inf_path;
};

static void *drvstore_log_context;

static WCHAR *dup_wstr(const WCHAR *s)
{
    size_t len;
    WCHAR *copy;

    if (!s) return NULL;
    len = lstrlenW(s) + 1;
    copy = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (copy) memcpy(copy, s, len * sizeof(WCHAR));
    return copy;
}

static struct driver_store *get_store(HANDLE h)
{
    struct driver_store *s = (struct driver_store *)h;

    if (!s || s == INVALID_HANDLE_VALUE || s->magic != DRVSTORE_HANDLE_MAGIC)
        return NULL;
    return s;
}

static struct driver_package *get_package(HANDLE h)
{
    struct driver_package *p = (struct driver_package *)h;

    if (!p || p == INVALID_HANDLE_VALUE || p->magic != DRVPACKAGE_MAGIC)
        return NULL;
    return p;
}

HANDLE WINAPI DriverPackageOpenW(const WCHAR *inf_path, DWORD processor_arch, const WCHAR *locale,
        DWORD flags, HANDLE driver_store)
{
    struct driver_package *pkg;

    TRACE("(%s, %lu, %s, %#lx, %p)\n", debugstr_w(inf_path), processor_arch, debugstr_w(locale),
            flags, driver_store);

    if (!inf_path || !*inf_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    pkg = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*pkg));
    if (!pkg)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    pkg->magic = DRVPACKAGE_MAGIC;
    pkg->processor_arch = (WORD)processor_arch;
    pkg->flags = flags;
    pkg->inf_path = dup_wstr(inf_path);
    return (HANDLE)pkg;
}

void WINAPI DriverPackageClose(HANDLE package_handle)
{
    struct driver_package *pkg = get_package(package_handle);

    TRACE("(%p)\n", package_handle);
    if (!pkg) return;

    pkg->magic = 0;
    HeapFree(GetProcessHeap(), 0, pkg->inf_path);
    HeapFree(GetProcessHeap(), 0, pkg);
}

BOOL WINAPI DriverPackageEnumClassesW(HANDLE pkg, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %#lx, %p, %p)\n", pkg, flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumComponentsW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumConfigurationsW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumDevicesW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumDriversW(HANDLE pkg, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %#lx, %p, %p)\n", pkg, flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumEventAutoLoggersW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumEventProvidersW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumFileSignatureAttributesW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumFilesW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumFiltersW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumInterfacesW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumOsVersionsW(HANDLE pkg, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %#lx, %p, %p)\n", pkg, flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumPropertiesW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumRegKeysW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumServicesW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageEnumSoftwareW(HANDLE pkg, const WCHAR *section, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %#lx, %p, %p)\n", pkg, debugstr_w(section), flags, callback, context);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverPackageGetPropertyW(HANDLE pkg, void *arg2, const WCHAR *section, const void *prop_key,
        DWORD *prop_type, BYTE *prop_buf, DWORD prop_buf_size, DWORD *req_size, DWORD flags)
{
    FIXME("(%p, %p, %s, %p, %p, %p, %lu, %p, %#lx)\n", pkg, arg2, debugstr_w(section), prop_key,
            prop_type, prop_buf, prop_buf_size, req_size, flags);
    if (req_size) *req_size = 0;
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DriverPackageGetVersionInfoW(HANDLE pkg, void *version_info)
{
    FIXME("(%p, %p)\n", pkg, version_info);
    if (!get_package(pkg)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!version_info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

HANDLE WINAPI DriverStoreOpenW(const WCHAR *target_system_root, const WCHAR *target_boot_drive,
        DWORD flags, void *transaction_handle)
{
    struct driver_store *store;

    TRACE("(%s, %s, %#lx, %p)\n", debugstr_w(target_system_root), debugstr_w(target_boot_drive),
            flags, transaction_handle);

    store = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*store));
    if (!store)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    store->magic = DRVSTORE_HANDLE_MAGIC;
    store->flags = flags;
    store->system_root = dup_wstr(target_system_root);
    store->boot_drive = dup_wstr(target_boot_drive);
    return (HANDLE)store;
}

BOOL WINAPI DriverStoreClose(HANDLE store_handle)
{
    struct driver_store *store = get_store(store_handle);

    TRACE("(%p)\n", store_handle);
    if (!store)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    store->magic = 0;
    HeapFree(GetProcessHeap(), 0, store->system_root);
    HeapFree(GetProcessHeap(), 0, store->boot_drive);
    HeapFree(GetProcessHeap(), 0, store);
    return TRUE;
}

DWORD WINAPI DriverStoreConfigureW(HANDLE store, const WCHAR *driver_store_filename, DWORD flags,
        const WCHAR *target_device_id, DWORD reserved)
{
    FIXME("(%p, %s, %#lx, %s, %#lx)\n", store, debugstr_w(driver_store_filename), flags,
            debugstr_w(target_device_id), reserved);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    if (!driver_store_filename) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreCopyW(HANDLE store, const WCHAR *driver_store_filename, DWORD processor_arch,
        const WCHAR *locale, DWORD flags, const WCHAR *dest_path)
{
    FIXME("(%p, %s, %lu, %s, %#lx, %s)\n", store, debugstr_w(driver_store_filename), processor_arch,
            debugstr_w(locale), flags, debugstr_w(dest_path));
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    if (!driver_store_filename || !dest_path) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DriverStoreDeleteW(HANDLE store, const WCHAR *driver_store_filename, DWORD flags)
{
    FIXME("(%p, %s, %#lx)\n", store, debugstr_w(driver_store_filename), flags);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    if (!driver_store_filename) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

BOOL WINAPI DriverStoreDriverPackageResolveCallbackW(HANDLE store, const WCHAR *filename,
        void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %s, %p, %p, %p)\n", store, debugstr_w(filename), arg3, arg4, arg5);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI DriverStoreEnumDeviceDriversW(HANDLE store, const WCHAR *device_id, void *arg3,
        DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %p, %#lx, %p, %p)\n", store, debugstr_w(device_id), arg3, flags, callback, context);
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverStoreEnumNodesW(HANDLE store, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %#lx, %p, %p)\n", store, flags, callback, context);
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverStoreEnumObjectsW(HANDLE store, DWORD object_type, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %lu, %#lx, %p, %p)\n", store, object_type, flags, callback, context);
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverStoreEnumRelatedDriversW(HANDLE store, const WCHAR *driver_store_filename,
        DWORD processor_arch, void *arg4, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %s, %lu, %p, %#lx, %p, %p)\n", store, debugstr_w(driver_store_filename),
            processor_arch, arg4, flags, callback, context);
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverStoreEnumW(HANDLE store, DWORD flags, void *callback, void *context)
{
    TRACE("(%p, %#lx, %p, %p)\n", store, flags, callback, context);
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!callback) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI DriverStoreFindW(HANDLE store, const WCHAR *driver_package_inf, DWORD processor_arch,
        const WCHAR *locale, DWORD flags, WCHAR *out_filename, DWORD out_cch, void *version_info)
{
    FIXME("(%p, %s, %lu, %s, %#lx, %p, %lu, %p)\n", store, debugstr_w(driver_package_inf),
            processor_arch, debugstr_w(locale), flags, out_filename, out_cch, version_info);
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!driver_package_inf) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DriverStoreGetObjectPropertyKeysW(HANDLE store, DWORD object_type, const WCHAR *object_name,
        void *prop_keys, DWORD max_keys, DWORD *req_keys, DWORD flags)
{
    FIXME("(%p, %lu, %s, %p, %lu, %p, %#lx)\n", store, object_type, debugstr_w(object_name),
            prop_keys, max_keys, req_keys, flags);
    if (req_keys) *req_keys = 0;
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DriverStoreGetObjectPropertyW(HANDLE store, DWORD object_type, const WCHAR *object_name,
        const void *prop_key, DWORD *prop_type, BYTE *prop_buf, DWORD prop_buf_size,
        DWORD *req_size, DWORD flags)
{
    FIXME("(%p, %lu, %s, %p, %p, %p, %lu, %p, %#lx)\n", store, object_type, debugstr_w(object_name),
            prop_key, prop_type, prop_buf, prop_buf_size, req_size, flags);
    if (req_size) *req_size = 0;
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

DWORD WINAPI DriverStoreGetParameter(HANDLE store, DWORD param_id, DWORD flags, void *buf,
        DWORD buf_size, DWORD *req_size, DWORD reserved)
{
    FIXME("(%p, %lu, %#lx, %p, %lu, %p, %#lx)\n", store, param_id, flags, buf, buf_size, req_size, reserved);
    if (req_size) *req_size = 0;
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI DriverStoreImportW(HANDLE store, const WCHAR *inf_filename, DWORD processor_arch,
        const WCHAR *locale, DWORD flags, WCHAR *out_filename, DWORD out_cch)
{
    FIXME("(%p, %s, %lu, %s, %#lx, %p, %lu)\n", store, debugstr_w(inf_filename), processor_arch,
            debugstr_w(locale), flags, out_filename, out_cch);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    if (!inf_filename) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreMountNodeW(HANDLE store, const WCHAR *node_id, DWORD flags,
        const WCHAR *mount_path, DWORD reserved)
{
    FIXME("(%p, %s, %#lx, %s, %#lx)\n", store, debugstr_w(node_id), flags, debugstr_w(mount_path), reserved);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreOfflineAddDriverPackageA(const char *inf_path, DWORD flags, void *reserved,
        DWORD processor_arch, const char *locale, void *out_buf, const char *target_dir,
        const char *target_drive, DWORD extra)
{
    FIXME("(%s, %#lx, %p, %lu, %s, %p, %s, %s, %#lx)\n", debugstr_a(inf_path), flags, reserved,
            processor_arch, debugstr_a(locale), out_buf, debugstr_a(target_dir),
            debugstr_a(target_drive), extra);
    if (!inf_path) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreOfflineAddDriverPackageW(const WCHAR *inf_path, DWORD flags, void *reserved,
        DWORD processor_arch, const WCHAR *locale, void *out_buf, const WCHAR *target_dir,
        const WCHAR *target_drive, DWORD extra)
{
    FIXME("(%s, %#lx, %p, %lu, %s, %p, %s, %s, %#lx)\n", debugstr_w(inf_path), flags, reserved,
            processor_arch, debugstr_w(locale), out_buf, debugstr_w(target_dir),
            debugstr_w(target_drive), extra);
    if (!inf_path) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreOfflineDeleteDriverPackageA(const char *inf_path, DWORD flags, void *reserved,
        const char *target_dir, const char *target_drive)
{
    FIXME("(%s, %#lx, %p, %s, %s)\n", debugstr_a(inf_path), flags, reserved,
            debugstr_a(target_dir), debugstr_a(target_drive));
    if (!inf_path) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DriverStoreOfflineDeleteDriverPackageW(const WCHAR *inf_path, DWORD flags, void *reserved,
        const WCHAR *target_dir, const WCHAR *target_drive)
{
    FIXME("(%s, %#lx, %p, %s, %s)\n", debugstr_w(inf_path), flags, reserved,
            debugstr_w(target_dir), debugstr_w(target_drive));
    if (!inf_path) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DriverStoreOfflineEnumDriverPackageA(void *callback, void *context, const char *target_dir)
{
    TRACE("(%p, %p, %s)\n", callback, context, debugstr_a(target_dir));
    if (!callback) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DriverStoreOfflineEnumDriverPackageW(void *callback, void *context, const WCHAR *target_dir)
{
    TRACE("(%p, %p, %s)\n", callback, context, debugstr_w(target_dir));
    if (!callback) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DriverStoreOfflineFindDriverPackageA(const char *inf_path, DWORD flags, void *reserved,
        DWORD processor_arch, const char *locale, const char *target_dir, void *out_buf)
{
    FIXME("(%s, %#lx, %p, %lu, %s, %s, %p)\n", debugstr_a(inf_path), flags, reserved,
            processor_arch, debugstr_a(locale), debugstr_a(target_dir), out_buf);
    if (!inf_path) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DriverStoreOfflineFindDriverPackageW(const WCHAR *inf_path, DWORD flags, void *reserved,
        DWORD processor_arch, const WCHAR *locale, const WCHAR *target_dir, void *out_buf)
{
    FIXME("(%s, %#lx, %p, %lu, %s, %s, %p)\n", debugstr_w(inf_path), flags, reserved,
            processor_arch, debugstr_w(locale), debugstr_w(target_dir), out_buf);
    if (!inf_path) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DriverStorePublishW(HANDLE store, const WCHAR *driver_store_filename, DWORD flags,
        WCHAR *published_name, DWORD published_cch, BOOL *already_published)
{
    FIXME("(%p, %s, %#lx, %p, %lu, %p)\n", store, debugstr_w(driver_store_filename), flags,
            published_name, published_cch, already_published);
    if (already_published) *already_published = FALSE;
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    if (!driver_store_filename) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreReflectCriticalW(HANDLE store, const WCHAR *driver_store_filename,
        DWORD flags, const WCHAR *filter_device_id)
{
    FIXME("(%p, %s, %#lx, %s)\n", store, debugstr_w(driver_store_filename), flags, debugstr_w(filter_device_id));
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreReflectW(HANDLE store, const WCHAR *driver_store_filename,
        DWORD flags, const WCHAR *filter_device_id)
{
    FIXME("(%p, %s, %#lx, %s)\n", store, debugstr_w(driver_store_filename), flags, debugstr_w(filter_device_id));
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI DriverStoreRunDllW(HWND hwnd, HINSTANCE hinst, WCHAR *cmdline, int show)
{
    FIXME("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

DWORD WINAPI DriverStoreSelectNodeW(HANDLE store, const WCHAR *node_id, DWORD flags)
{
    FIXME("(%p, %s, %#lx)\n", store, debugstr_w(node_id), flags);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI DriverStoreSetLogContext(void *log_context)
{
    void *prev = InterlockedExchangePointer(&drvstore_log_context, log_context);
    TRACE("(%p) prev=%p\n", log_context, prev);
    return TRUE;
}

BOOL WINAPI DriverStoreSetObjectPropertyW(HANDLE store, DWORD object_type, const WCHAR *object_name,
        const void *prop_key, DWORD prop_type, const BYTE *prop_buf, DWORD prop_buf_size, DWORD flags)
{
    FIXME("(%p, %lu, %s, %p, %lu, %p, %lu, %#lx)\n", store, object_type, debugstr_w(object_name),
            prop_key, prop_type, prop_buf, prop_buf_size, flags);
    if (!get_store(store)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

DWORD WINAPI DriverStoreSetParameter(HANDLE store, DWORD param_id, DWORD flags, const void *buf,
        DWORD buf_size, DWORD reserved)
{
    FIXME("(%p, %lu, %#lx, %p, %lu, %#lx)\n", store, param_id, flags, buf, buf_size, reserved);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreUnconfigureW(HANDLE store, const WCHAR *driver_store_filename, DWORD flags,
        const WCHAR *target_device_id, DWORD reserved)
{
    FIXME("(%p, %s, %#lx, %s, %#lx)\n", store, debugstr_w(driver_store_filename), flags,
            debugstr_w(target_device_id), reserved);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreUnmountNodeW(HANDLE store, const WCHAR *node_id, DWORD flags)
{
    FIXME("(%p, %s, %#lx)\n", store, debugstr_w(node_id), flags);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreUnpublishW(HANDLE store, const WCHAR *driver_store_filename, DWORD flags,
        WCHAR *published_name, DWORD published_cch, BOOL *was_published)
{
    FIXME("(%p, %s, %#lx, %p, %lu, %p)\n", store, debugstr_w(driver_store_filename), flags,
            published_name, published_cch, was_published);
    if (was_published) *was_published = FALSE;
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreUnreflectCriticalW(HANDLE store, const WCHAR *driver_store_filename,
        DWORD flags, const WCHAR *filter_device_id)
{
    FIXME("(%p, %s, %#lx, %s)\n", store, debugstr_w(driver_store_filename), flags, debugstr_w(filter_device_id));
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreUnreflectW(HANDLE store, const WCHAR *driver_store_filename,
        DWORD flags, const WCHAR *filter_device_id)
{
    FIXME("(%p, %s, %#lx, %s)\n", store, debugstr_w(driver_store_filename), flags, debugstr_w(filter_device_id));
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreUpdateDevicesW(HANDLE store, const WCHAR *driver_store_filename, DWORD flags,
        const WCHAR *filter_device_id, DWORD reserved)
{
    FIXME("(%p, %s, %#lx, %s, %#lx)\n", store, debugstr_w(driver_store_filename), flags,
            debugstr_w(filter_device_id), reserved);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DriverStoreVerifyIntegrityW(HANDLE store, const WCHAR *driver_store_filename, DWORD flags,
        void *arg4, void *arg5, void *arg6)
{
    FIXME("(%p, %s, %#lx, %p, %p, %p)\n", store, debugstr_w(driver_store_filename), flags, arg4, arg5, arg6);
    if (!get_store(store)) return ERROR_INVALID_HANDLE;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI pServerDeleteDriverPackage(void *arg1, const WCHAR *inf_name, DWORD arg3, DWORD arg4, void *arg5)
{
    FIXME("(%p, %s, %#lx, %#lx, %p)\n", arg1, debugstr_w(inf_name), arg3, arg4, arg5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI pServerImportDriverPackage(void *arg1, const WCHAR *inf_name, DWORD arg3, DWORD arg4,
        void *arg5, DWORD arg6, const WCHAR *arg7, void *arg8, DWORD arg9, DWORD arg10)
{
    FIXME("(%p, %s, %#lx, %#lx, %p, %#lx, %s, %p, %#lx, %#lx)\n", arg1, debugstr_w(inf_name),
            arg3, arg4, arg5, arg6, debugstr_w(arg7), arg8, arg9, arg10);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
