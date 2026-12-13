/*
 * Mobile Networking Helper Library
 *
 * Copyright 2026 Wine Contributors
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
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mobilenet);

struct rw_lock
{
    SRWLOCK srw;
};

struct ht_entry
{
    PVOID object;
    DWORD type;
    LONG refcount;
    BOOL used;
};

struct ht_table
{
    CRITICAL_SECTION cs;
    DWORD capacity;
    struct ht_entry *entries;
};

DWORD WINAPI AllocateMemory(DWORD size, PVOID *mem, LPCSTR file, DWORD line)
{
    PVOID ptr;

    TRACE("(%lu, %p, %s, %lu)\n", size, mem, debugstr_a(file), line);

    if (!mem) return ERROR_INVALID_PARAMETER;
    *mem = NULL;
    if (!size) return ERROR_SUCCESS;

    ptr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    if (!ptr) return ERROR_OUTOFMEMORY;

    *mem = ptr;
    return ERROR_SUCCESS;
}

VOID WINAPI FreeMemory(PVOID *mem, LPCSTR file, DWORD line)
{
    TRACE("(%p, %s, %lu)\n", mem, debugstr_a(file), line);

    if (mem && *mem)
    {
        HeapFree(GetProcessHeap(), 0, *mem);
        *mem = NULL;
    }
}

DWORD WINAPI AllocateAndCopyPointerData(PVOID *dst, const void *src, DWORD size)
{
    PVOID buf;

    TRACE("(%p, %p, %lu)\n", dst, src, size);

    if (!dst || (!src && size)) return ERROR_INVALID_PARAMETER;
    *dst = NULL;
    if (!size) return ERROR_SUCCESS;

    buf = HeapAlloc(GetProcessHeap(), 0, size);
    if (!buf) return ERROR_OUTOFMEMORY;

    memcpy(buf, src, size);
    *dst = buf;
    return ERROR_SUCCESS;
}

DWORD WINAPI SetBufferAndLength(PVOID *dst, PDWORD dst_len, PVOID src, DWORD src_len)
{
    TRACE("(%p, %p, %p, %lu)\n", dst, dst_len, src, src_len);

    if (!dst || !dst_len) return ERROR_INVALID_PARAMETER;
    *dst = src;
    *dst_len = src_len;
    return ERROR_SUCCESS;
}

DWORD WINAPI ConvertByteArrayToWideStr(const BYTE *bytes, DWORD count, LPWSTR str, DWORD str_len)
{
    static const WCHAR hex[] = L"0123456789ABCDEF";
    DWORD i;

    TRACE("(%p, %lu, %p, %lu)\n", bytes, count, str, str_len);

    if (!bytes || !str) return ERROR_INVALID_PARAMETER;
    if (str_len < count * 2 + 1) return ERROR_INSUFFICIENT_BUFFER;

    for (i = 0; i < count; i++)
    {
        str[i * 2]     = hex[(bytes[i] >> 4) & 0x0f];
        str[i * 2 + 1] = hex[bytes[i] & 0x0f];
    }
    str[count * 2] = 0;
    return ERROR_SUCCESS;
}

ULONGLONG WINAPI GetSystemTimeAsUlongLong(void)
{
    FILETIME ft;

    GetSystemTimeAsFileTime(&ft);
    return ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

ULONGLONG WINAPI DiffTimeInMSec(ULONGLONG end_time, ULONGLONG start_time)
{
    if (end_time <= start_time) return 0;
    return (end_time - start_time) / 10000;
}

ULONGLONG WINAPI DiffTimeInSec(ULONGLONG end_time, ULONGLONG start_time)
{
    if (end_time <= start_time) return 0;
    return (end_time - start_time) / 10000000;
}

DWORD WINAPI CreateReadWriteLock(PVOID *lock_out)
{
    struct rw_lock *lock;

    TRACE("(%p)\n", lock_out);

    if (!lock_out) return ERROR_INVALID_PARAMETER;
    lock = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*lock));
    if (!lock) return ERROR_OUTOFMEMORY;

    InitializeSRWLock(&lock->srw);
    *lock_out = lock;
    return ERROR_SUCCESS;
}

VOID WINAPI DeleteReadWriteLock(PVOID lock_ptr)
{
    TRACE("(%p)\n", lock_ptr);
    if (lock_ptr) HeapFree(GetProcessHeap(), 0, lock_ptr);
}

VOID WINAPI AcquireReadLock(PVOID lock_ptr)
{
    struct rw_lock *lock = lock_ptr;

    TRACE("(%p)\n", lock_ptr);
    if (lock) AcquireSRWLockShared(&lock->srw);
}

VOID WINAPI ReleaseReadLock(PVOID lock_ptr)
{
    struct rw_lock *lock = lock_ptr;

    TRACE("(%p)\n", lock_ptr);
    if (lock) ReleaseSRWLockShared(&lock->srw);
}

VOID WINAPI AcquireWriteLock(PVOID lock_ptr, DWORD flags, LPCSTR file, DWORD line)
{
    struct rw_lock *lock = lock_ptr;

    TRACE("(%p, %#lx, %s, %lu)\n", lock_ptr, flags, debugstr_a(file), line);
    if (lock) AcquireSRWLockExclusive(&lock->srw);
}

VOID WINAPI ReleaseWriteLock(PVOID lock_ptr, DWORD flags, LPCSTR file, DWORD line)
{
    struct rw_lock *lock = lock_ptr;

    TRACE("(%p, %#lx, %s, %lu)\n", lock_ptr, flags, debugstr_a(file), line);
    if (lock) ReleaseSRWLockExclusive(&lock->srw);
}

DWORD WINAPI HtCreateHandleTable(DWORD capacity, PVOID free_cb, PVOID *table_out)
{
    struct ht_table *table;

    TRACE("(%lu, %p, %p)\n", capacity, free_cb, table_out);

    if (!table_out) return ERROR_INVALID_PARAMETER;
    if (!capacity) capacity = 64;

    table = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*table));
    if (!table) return ERROR_OUTOFMEMORY;

    table->entries = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, capacity * sizeof(*table->entries));
    if (!table->entries)
    {
        HeapFree(GetProcessHeap(), 0, table);
        return ERROR_OUTOFMEMORY;
    }

    InitializeCriticalSection(&table->cs);
    table->capacity = capacity;
    *table_out = table;
    return ERROR_SUCCESS;
}

VOID WINAPI HtDestroyHandleTable(PVOID table_ptr)
{
    struct ht_table *table = table_ptr;

    TRACE("(%p)\n", table_ptr);
    if (!table) return;

    DeleteCriticalSection(&table->cs);
    HeapFree(GetProcessHeap(), 0, table->entries);
    HeapFree(GetProcessHeap(), 0, table);
}

DWORD WINAPI HtNewHandle(PVOID table_ptr, PVOID object, DWORD type, DWORD tag,
                         LPCSTR file, PVOID *handle_out)
{
    struct ht_table *table = table_ptr;
    DWORD i;

    TRACE("(%p, %p, %lu, %#lx, %s, %p)\n", table_ptr, object, type, tag, debugstr_a(file), handle_out);

    if (!table || !handle_out) return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&table->cs);
    for (i = 0; i < table->capacity; i++)
    {
        if (!table->entries[i].used)
        {
            table->entries[i].used = TRUE;
            table->entries[i].object = object;
            table->entries[i].type = type;
            table->entries[i].refcount = 1;
            *handle_out = (PVOID)(ULONG_PTR)(i + 1);
            LeaveCriticalSection(&table->cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&table->cs);
    return ERROR_OUTOFMEMORY;
}

DWORD WINAPI HtReferenceHandleWithTag(PVOID table_ptr, PVOID handle, DWORD type, DWORD tag,
                                      PVOID *object_out, DWORD line)
{
    struct ht_table *table = table_ptr;
    ULONG_PTR idx = (ULONG_PTR)handle - 1;

    TRACE("(%p, %p, %lu, %#lx, %p, %lu)\n", table_ptr, handle, type, tag, object_out, line);

    if (!table || !object_out) return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&table->cs);
    if (idx >= table->capacity || !table->entries[idx].used)
    {
        LeaveCriticalSection(&table->cs);
        return ERROR_INVALID_HANDLE;
    }
    table->entries[idx].refcount++;
    *object_out = table->entries[idx].object;
    LeaveCriticalSection(&table->cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI HtDereferenceHandleWithTag(PVOID table_ptr, PVOID handle, DWORD tag, DWORD line)
{
    struct ht_table *table = table_ptr;
    ULONG_PTR idx = (ULONG_PTR)handle - 1;

    TRACE("(%p, %p, %#lx, %lu)\n", table_ptr, handle, tag, line);

    if (!table) return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&table->cs);
    if (idx >= table->capacity || !table->entries[idx].used)
    {
        LeaveCriticalSection(&table->cs);
        return ERROR_INVALID_HANDLE;
    }
    if (--table->entries[idx].refcount <= 0)
        memset(&table->entries[idx], 0, sizeof(table->entries[idx]));
    LeaveCriticalSection(&table->cs);
    return ERROR_SUCCESS;
}

LONG WINAPI HtPeekReferenceCountOnHandle(PVOID table_ptr, PVOID handle)
{
    struct ht_table *table = table_ptr;
    ULONG_PTR idx = (ULONG_PTR)handle - 1;
    LONG count = 0;

    TRACE("(%p, %p)\n", table_ptr, handle);

    if (!table) return 0;

    EnterCriticalSection(&table->cs);
    if (idx < table->capacity && table->entries[idx].used)
        count = table->entries[idx].refcount;
    LeaveCriticalSection(&table->cs);
    return count;
}

DWORD WINAPI InitSecUtils(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

VOID WINAPI DeinitSecUtils(void)
{
    TRACE("()\n");
}

BOOL WINAPI IsDomainMemberMode(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsWinPE(void)
{
    TRACE("()\n");
    return FALSE;
}

VOID WINAPI FreeSecurityDescriptor(PVOID sd)
{
    TRACE("(%p)\n", sd);
    if (sd) LocalFree(sd);
}

DWORD WINAPI InitializeTimers(PVOID context)
{
    TRACE("(%p)\n", context);
    return ERROR_SUCCESS;
}

VOID WINAPI DeInitializeTimers(PVOID context)
{
    TRACE("(%p)\n", context);
}

DWORD WINAPI CreateTimer(PVOID context, PVOID callback, PVOID cb_ctx, PVOID flags, PVOID *timer)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", context, callback, cb_ctx, flags, timer);
    if (timer) *timer = NULL;
    return ERROR_NOT_SUPPORTED;
}

VOID WINAPI DeleteTimer(PVOID timer)
{
    FIXME("(%p): stub\n", timer);
}

DWORD WINAPI StartTimer(PVOID timer, DWORD due_time, DWORD period, PVOID reserved)
{
    FIXME("(%p, %lu, %lu, %p): stub\n", timer, due_time, period, reserved);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI StopTimer(PVOID timer, BOOL wait)
{
    FIXME("(%p, %d): stub\n", timer, wait);
    return ERROR_SUCCESS;
}

VOID WINAPI LogBailError(DWORD error, LPCSTR file, DWORD line, LPCSTR func)
{
    WARN("error %lu at %s:%lu (%s)\n", error, debugstr_a(file), line, debugstr_a(func));
}

VOID WINAPI TraceAssert(LPCSTR expr, LPCSTR file, DWORD line)
{
    WARN("assert %s at %s:%lu\n", debugstr_a(expr), debugstr_a(file), line);
}

DWORD WINAPI BindNetworkInterfaceIdToAccountId(const GUID *interface_id, LPCWSTR account_id, DWORD flags)
{
    FIXME("(%s, %s, %#lx): stub\n", debugstr_guid(interface_id), debugstr_w(account_id), flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI UnbindNetworkInterfaceId(const GUID *interface_id)
{
    FIXME("(%s): stub\n", debugstr_guid(interface_id));
    return ERROR_NOT_FOUND;
}

DWORD WINAPI ValidateNetworkAccountIdBinding(const GUID *interface_id, LPCWSTR account_id, DWORD flags)
{
    FIXME("(%s, %s, %#lx): stub\n", debugstr_guid(interface_id), debugstr_w(account_id), flags);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI GetNetworkAccountIdBoundToInterfaceId(const GUID *interface_id, LPWSTR account_id, PDWORD len)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_guid(interface_id), account_id, len);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI GetNetworkInterfaceIdBoundToAccountId(LPCWSTR account_id, GUID *interface_id, PDWORD count)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(account_id), interface_id, count);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetworkAccountBindingAccessCheck(PVOID arg1)
{
    FIXME("(%p): stub\n", arg1);
    return ERROR_ACCESS_DENIED;
}

DWORD WINAPI NetworkAccountBindingAccessCheckByInterfaceId(const GUID *interface_id)
{
    FIXME("(%s): stub\n", debugstr_guid(interface_id));
    return ERROR_ACCESS_DENIED;
}

DWORD WINAPI GetMnoSmsBindingDeviceInterfacePath(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI SetMnoSmsBindingDeviceInterfacePath(PVOID arg1, LPCWSTR path)
{
    FIXME("(%p, %s): stub\n", arg1, debugstr_w(path));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetNetworkAccountBindingDeviceInterfacePath(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI SetNetworkAccountBindingDeviceInterfacePath(PVOID arg1, LPCWSTR path)
{
    FIXME("(%p, %s): stub\n", arg1, debugstr_w(path));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetOemIhvSmsBindingDeviceInterfacePath(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI SetOemIhvSmsBindingDeviceInterfacePath(PVOID arg1, LPCWSTR path)
{
    FIXME("(%p, %s): stub\n", arg1, debugstr_w(path));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetAdapterConnectivity(const GUID *interface_id, PDWORD connectivity)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(interface_id), connectivity);
    if (connectivity) *connectivity = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI GetPersistentRegPath(LPCWSTR id, LPCWSTR subkey, LPWSTR out_path, PDWORD len)
{
    FIXME("(%s, %s, %p, %p): stub\n", debugstr_w(id), debugstr_w(subkey), out_path, len);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetPersistentRegPathFromRegPath(LPCWSTR reg_path, LPCWSTR subkey, LPWSTR out_path, PDWORD len)
{
    FIXME("(%s, %s, %p, %p): stub\n", debugstr_w(reg_path), debugstr_w(subkey), out_path, len);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI PersistentRegPathCreateKey(HKEY root, LPCWSTR subkey, DWORD options, PVOID sec,
                                        DWORD sam, PHKEY result, PDWORD disposition)
{
    FIXME("(%p, %s, %#lx, %p, %#lx, %p, %p): stub\n", root, debugstr_w(subkey), options, sec,
          sam, result, disposition);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI PersistentRegPathOpenKey(HKEY root, LPCWSTR subkey, DWORD options, DWORD sam, PHKEY result)
{
    FIXME("(%p, %s, %#lx, %#lx, %p): stub\n", root, debugstr_w(subkey), options, sam, result);
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI PersistentRegPathGetDWORD(HKEY root, LPCWSTR subkey, LPCWSTR value, PDWORD data)
{
    FIXME("(%p, %s, %s, %p): stub\n", root, debugstr_w(subkey), debugstr_w(value), data);
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI PersistentRegPathGetValue(HKEY root, LPCWSTR subkey, LPCWSTR value, DWORD flags,
                                       PDWORD type, PVOID data, PDWORD size)
{
    FIXME("(%p, %s, %s, %#lx, %p, %p, %p): stub\n", root, debugstr_w(subkey), debugstr_w(value),
          flags, type, data, size);
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI PersistentRegPathSetDWORD(HKEY root, LPCWSTR subkey, LPCWSTR value, DWORD data)
{
    FIXME("(%p, %s, %s, %lu): stub\n", root, debugstr_w(subkey), debugstr_w(value), data);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI PersistentRegPathSetString(HKEY root, LPCWSTR subkey, LPCWSTR value, LPCWSTR data)
{
    FIXME("(%p, %s, %s, %s): stub\n", root, debugstr_w(subkey), debugstr_w(value), debugstr_w(data));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI PersistentRegPathSetValue(HKEY root, LPCWSTR subkey, LPCWSTR value, DWORD type,
                                       const void *data, DWORD size)
{
    FIXME("(%p, %s, %s, %lu, %p, %lu): stub\n", root, debugstr_w(subkey), debugstr_w(value),
          type, data, size);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI CheckRpcClientTokenMembership(PVOID sid, PBOOL is_member)
{
    FIXME("(%p, %p): stub\n", sid, is_member);
    if (is_member) *is_member = FALSE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI ConvertSDDLToValidSecurityDescriptor(LPCWSTR sddl, PVOID *sd, PDWORD sd_size, DWORD flags)
{
    FIXME("(%s, %p, %p, %#lx): stub\n", debugstr_w(sddl), sd, sd_size, flags);
    if (sd) *sd = NULL;
    if (sd_size) *sd_size = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetSDDetailsFromObjectID(DWORD object_id, PVOID arg2, PVOID arg3, PVOID arg4, PVOID arg5)
{
    FIXME("(%lu, %p, %p, %p, %p): stub\n", object_id, arg2, arg3, arg4, arg5);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI ValidateSecurityDescriptor(PVOID sd, DWORD size)
{
    FIXME("(%p, %lu): stub\n", sd, size);
    return sd ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI VerifyRpcClientAccess(PVOID object, DWORD access)
{
    FIXME("(%p, %#lx): stub\n", object, access);
    return ERROR_ACCESS_DENIED;
}

DWORD WINAPI VerifyRpcClientAccessToSecurityDescriptor(PVOID sd, DWORD access)
{
    FIXME("(%p, %#lx): stub\n", sd, access);
    return ERROR_ACCESS_DENIED;
}

DWORD WINAPI L2InitializeAuditing(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4, PVOID arg5)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_SUCCESS;
}

VOID WINAPI L2DeinitializeAuditing(PVOID context)
{
    FIXME("(%p): stub\n", context);
}

DWORD WINAPI NdisQueryMaxPayloadSizeByGuid(const GUID *guid, PDWORD max_payload)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(guid), max_payload);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NdisQueryPhysicalMedium(const GUID *guid, PDWORD medium)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(guid), medium);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RaCheckRpcAllowed(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    return ERROR_ACCESS_DENIED;
}

DWORD WINAPI RaCreateWellKnownSid(DWORD sid_type, PVOID *sid)
{
    FIXME("(%lu, %p): stub\n", sid_type, sid);
    if (sid) *sid = NULL;
    return ERROR_NOT_SUPPORTED;
}

VOID WINAPI RaDestroySid(PVOID sid)
{
    FIXME("(%p): stub\n", sid);
}

VOID WINAPI RaFreeSidList(PVOID sid_list)
{
    FIXME("(%p): stub\n", sid_list);
}

VOID WINAPI RaFreeTokenUserInfo(PVOID user_info)
{
    FIXME("(%p): stub\n", user_info);
}

DWORD WINAPI RaGetTokenUserInfo(HANDLE token, PVOID *user_info)
{
    FIXME("(%p, %p): stub\n", token, user_info);
    if (user_info) *user_info = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RaInitSidList(PVOID *sid_list)
{
    FIXME("(%p): stub\n", sid_list);
    if (sid_list) *sid_list = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI RaQueryRpcClientToken(PHANDLE token)
{
    FIXME("(%p): stub\n", token);
    if (token) *token = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RegisterObject(DWORD object_id, PVOID arg2, PVOID arg3)
{
    FIXME("(%lu, %p, %p): stub\n", object_id, arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RegisterUserType(DWORD user_type, PVOID arg2, PVOID arg3)
{
    FIXME("(%lu, %p, %p): stub\n", user_type, arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI ReplaceObject(DWORD object_id, PVOID arg2, PVOID arg3, PVOID arg4, PVOID arg5, PVOID arg6)
{
    FIXME("(%lu, %p, %p, %p, %p, %p): stub\n", object_id, arg2, arg3, arg4, arg5, arg6);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI ReplaceObjectWithPersistedSettings(DWORD object_id, PVOID arg2, PVOID arg3)
{
    FIXME("(%lu, %p, %p): stub\n", object_id, arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WmiEnumerateAdapters(PVOID *adapters, PDWORD count)
{
    FIXME("(%p, %p): stub\n", adapters, count);
    if (adapters) *adapters = NULL;
    if (count) *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI WmiQueryMediaSupported(const GUID *guid, PVOID media, PDWORD count)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_guid(guid), media, count);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WmiQueryPhysicalMedium(const GUID *guid, PDWORD medium)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(guid), medium);
    return ERROR_NOT_FOUND;
}
