/*
 * WoW64 registry functions
 *
 * Copyright 2021 Alexandre Julliard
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
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "wow64_private.h"


/**********************************************************************
 *           wow64_NtCreateKey
 */
NTSTATUS WINAPI wow64_NtCreateKey( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG index = get_ulong( &args );
    UNICODE_STRING32 *class32 = get_ptr( &args );
    ULONG options = get_ulong( &args );
    ULONG *dispos = get_ptr( &args );

    struct object_attr64 attr;
    UNICODE_STRING class;
    HANDLE handle = (HANDLE)(LONG_PTR)-1;
    NTSTATUS status;

    if (handle_ptr)
    {
        volatile ULONG tmp = *handle_ptr;
        *handle_ptr = tmp;
    }
    status = NtCreateKey( handle_ptr ? &handle : NULL, access, objattr_32to64( &attr, attr32 ), index,
                          unicode_str_32to64( &class, class32 ), options, dispos );
    if (handle_ptr && handle != (HANDLE)(LONG_PTR)-1) put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtCreateKeyTransacted
 */
NTSTATUS WINAPI wow64_NtCreateKeyTransacted( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG index = get_ulong( &args );
    UNICODE_STRING32 *class32 = get_ptr( &args );
    ULONG options = get_ulong( &args );
    HANDLE transacted = get_handle( &args );
    ULONG *dispos = get_ptr( &args );

    struct object_attr64 attr;
    UNICODE_STRING class;
    HANDLE handle = 0;
    NTSTATUS status;

    *handle_ptr = 0;
    status = NtCreateKeyTransacted( &handle, access, objattr_32to64( &attr, attr32 ), index,
                                    unicode_str_32to64( &class, class32 ), options, transacted, dispos );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtDeleteKey
 */
NTSTATUS WINAPI wow64_NtDeleteKey( UINT *args )
{
    HANDLE handle = get_handle( &args );

    return NtDeleteKey( handle );
}


/**********************************************************************
 *           wow64_NtDeleteValueKey
 */
NTSTATUS WINAPI wow64_NtDeleteValueKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    UNICODE_STRING32 *str32 = get_ptr( &args );

    UNICODE_STRING str;

    return NtDeleteValueKey( handle, unicode_str_32to64( &str, str32 ));
}


/**********************************************************************
 *           wow64_NtEnumerateKey
 */
NTSTATUS WINAPI wow64_NtEnumerateKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG index = get_ulong( &args );
    KEY_INFORMATION_CLASS class = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    return NtEnumerateKey( handle, index, class, ptr, len, retlen );
}


/**********************************************************************
 *           wow64_NtEnumerateValueKey
 */
NTSTATUS WINAPI wow64_NtEnumerateValueKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG index = get_ulong( &args );
    KEY_VALUE_INFORMATION_CLASS class = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    return NtEnumerateValueKey( handle, index, class, ptr, len, retlen );
}


/**********************************************************************
 *           wow64_NtFlushKey
 */
NTSTATUS WINAPI wow64_NtFlushKey( UINT *args )
{
    HANDLE handle = get_handle( &args );

    return NtFlushKey( handle );
}


/**********************************************************************
 *           wow64_NtLoadKey
 */
NTSTATUS WINAPI wow64_NtLoadKey( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    OBJECT_ATTRIBUTES32 *file32 = get_ptr( &args );

    struct object_attr64 attr, file;

    return NtLoadKey( objattr_32to64( &attr, attr32 ), objattr_32to64( &file, file32 ));
}


/**********************************************************************
 *           wow64_NtLoadKey2
 */
NTSTATUS WINAPI wow64_NtLoadKey2( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    OBJECT_ATTRIBUTES32 *file32 = get_ptr( &args );
    ULONG flags = get_ulong( &args );

    struct object_attr64 attr, file;

    return NtLoadKey2( objattr_32to64( &attr, attr32 ), objattr_32to64( &file, file32 ), flags );
}

static inline IO_STATUS_BLOCK *iosb_32to64_probe( IO_STATUS_BLOCK *io, IO_STATUS_BLOCK32 *io32 )
{
    volatile ULONG *p;

    if (!io32) return NULL;
    p = (volatile ULONG *)&io32->Status;
    *p = *p;
    p = (volatile ULONG *)&io32->Information;
    *p = *p;
    io->Pointer = io32;
    return io;
}


/**********************************************************************
 *           wow64_NtLoadKeyEx
 */
NTSTATUS WINAPI wow64_NtLoadKeyEx( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    OBJECT_ATTRIBUTES32 *file32 = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    HANDLE trustkey = get_handle( &args );
    HANDLE event = get_handle( &args );
    ACCESS_MASK desired_access = get_ulong( &args );
    ULONG *rootkey32 = get_ptr( &args );
    IO_STATUS_BLOCK32 *io32 = get_ptr( &args );

    struct object_attr64 attr, file;
    HANDLE rootkey = 0;
    IO_STATUS_BLOCK io;
    NTSTATUS status;

    status = NtLoadKeyEx( objattr_32to64( &attr, attr32 ), objattr_32to64( &file, file32 ), flags,
                          trustkey, event, desired_access, rootkey32 ? &rootkey : NULL,
                          iosb_32to64_probe( &io, io32 ) );
    if (NT_SUCCESS(status) && rootkey32) put_handle( rootkey32, rootkey );
    put_iosb( io32, &io );
    return status;
}


/**********************************************************************
 *           wow64_NtNotifyChangeKey
 */
NTSTATUS WINAPI wow64_NtNotifyChangeKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    HANDLE event = get_handle( &args );
    ULONG apc = get_ulong( &args );
    ULONG apc_param = get_ulong( &args );
    IO_STATUS_BLOCK32 *io32 = get_ptr( &args );
    ULONG filter = get_ulong( &args );
    BOOLEAN subtree = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG len = get_ulong( &args );
    BOOLEAN async = get_ulong( &args );

    IO_STATUS_BLOCK io;
    NTSTATUS status;

    status = NtNotifyChangeKey( handle, event, apc_32to64( apc ), apc_param_32to64( apc, apc_param ),
                                iosb_32to64_probe( &io, io32 ), filter, subtree, buffer, len, async );
    put_iosb( io32, &io );
    return status;
}


/**********************************************************************
 *           wow64_NtNotifyChangeMultipleKeys
 */
NTSTATUS WINAPI wow64_NtNotifyChangeMultipleKeys( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG count = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    HANDLE event = get_handle( &args );
    ULONG apc = get_ulong( &args );
    ULONG apc_param = get_ulong( &args );
    IO_STATUS_BLOCK32 *io32 = get_ptr( &args );
    ULONG filter = get_ulong( &args );
    BOOLEAN subtree = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG len = get_ulong( &args );
    BOOLEAN async = get_ulong( &args );

    struct object_attr64 attr;
    IO_STATUS_BLOCK io;
    NTSTATUS status;

    status = NtNotifyChangeMultipleKeys( handle, count, objattr_32to64( &attr, attr32 ), event,
                                         apc_32to64( apc ), apc_param_32to64( apc, apc_param ),
                                         iosb_32to64_probe( &io, io32 ), filter, subtree, buffer, len, async );
    put_iosb( io32, &io );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenKey
 */
NTSTATUS WINAPI wow64_NtOpenKey( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );

    struct object_attr64 attr;
    HANDLE handle = (HANDLE)(LONG_PTR)-1;
    NTSTATUS status;

    if (handle_ptr)
    {
        volatile ULONG tmp = *handle_ptr;
        *handle_ptr = tmp;
    }
    status = NtOpenKey( handle_ptr ? &handle : NULL, access, objattr_32to64( &attr, attr32 ));
    if (handle_ptr && handle != (HANDLE)(LONG_PTR)-1) put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenKeyEx
 */
NTSTATUS WINAPI wow64_NtOpenKeyEx( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG options = get_ulong( &args );

    struct object_attr64 attr;
    HANDLE handle = (HANDLE)(LONG_PTR)-1;
    NTSTATUS status;

    if (options & ~0x1c) return STATUS_INVALID_PARAMETER_4;
    if (handle_ptr)
    {
        volatile ULONG tmp = *handle_ptr;
        *handle_ptr = tmp;
    }
    status = NtOpenKeyEx( handle_ptr ? &handle : NULL, access, objattr_32to64( &attr, attr32 ), options );
    if (handle_ptr && handle != (HANDLE)(LONG_PTR)-1) put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenKeyTransacted
 */
NTSTATUS WINAPI wow64_NtOpenKeyTransacted( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    HANDLE transaction = get_handle( &args );

    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    *handle_ptr = 0;
    status = NtOpenKeyTransacted( &handle, access, objattr_32to64( &attr, attr32 ), transaction );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenKeyTransactedEx
 */
NTSTATUS WINAPI wow64_NtOpenKeyTransactedEx( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG options = get_ulong( &args );
    HANDLE transaction = get_handle( &args );

    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    *handle_ptr = 0;
    status = NtOpenKeyTransactedEx( &handle, access, objattr_32to64( &attr, attr32 ), options, transaction );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtQueryKey
 */
NTSTATUS WINAPI wow64_NtQueryKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    KEY_INFORMATION_CLASS class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    return NtQueryKey( handle, class, info, len, retlen );
}


/**********************************************************************
 *           wow64_NtQueryMultipleValueKey
 */
typedef struct _KEY_MULTIPLE_VALUE_INFORMATION32
{
    ULONG ValueName;
    ULONG DataLength;
    ULONG DataOffset;
    ULONG Type;
} KEY_MULTIPLE_VALUE_INFORMATION32;

NTSTATUS WINAPI wow64_NtQueryMultipleValueKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    KEY_MULTIPLE_VALUE_INFORMATION32 *info32 = get_ptr( &args );
    ULONG count = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG *len = get_ptr( &args );
    ULONG *retlen = get_ptr( &args );

    KEY_MULTIPLE_VALUE_INFORMATION *info = NULL;
    UNICODE_STRING *names = NULL;
    NTSTATUS status;
    ULONG i;

    if (count > 0x10000) return STATUS_INVALID_PARAMETER;
    if (count)
    {
        if (!info32) return STATUS_ACCESS_VIOLATION;
        for (i = 0; i < count; i++)
        {
            volatile ULONG tmp = info32[i].DataLength;
            info32[i].DataLength = tmp;
        }
        if (!(info = Wow64AllocateTemp( count * sizeof(*info) ))) return STATUS_NO_MEMORY;
        if (!(names = Wow64AllocateTemp( count * sizeof(*names) ))) return STATUS_NO_MEMORY;
        for (i = 0; i < count; i++)
        {
            UNICODE_STRING32 *str32 = UlongToPtr( info32[i].ValueName );
            info[i].ValueName  = unicode_str_32to64( &names[i], str32 );
            info[i].DataLength = info32[i].DataLength;
            info[i].DataOffset = info32[i].DataOffset;
            info[i].Type       = info32[i].Type;
        }
    }

    status = NtQueryMultipleValueKey( handle, info, count, ptr, len, retlen );
    if (!status || status == STATUS_BUFFER_OVERFLOW)
    {
        for (i = 0; i < count; i++)
        {
            info32[i].DataLength = info[i].DataLength;
            info32[i].DataOffset = info[i].DataOffset;
            info32[i].Type       = info[i].Type;
        }
    }
    return status;
}


/**********************************************************************
 *           wow64_NtQueryValueKey
 */
NTSTATUS WINAPI wow64_NtQueryValueKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    UNICODE_STRING32 *str32 = get_ptr( &args );
    KEY_VALUE_INFORMATION_CLASS class = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    UNICODE_STRING str;

    return NtQueryValueKey( handle, unicode_str_32to64( &str, str32 ), class, ptr, len, retlen );
}


/**********************************************************************
 *           wow64_NtRenameKey
 */
NTSTATUS WINAPI wow64_NtRenameKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    UNICODE_STRING32 *str32 = get_ptr( &args );

    UNICODE_STRING str;

    return NtRenameKey( handle, unicode_str_32to64( &str, str32 ));
}


/**********************************************************************
 *           wow64_NtReplaceKey
 */
NTSTATUS WINAPI wow64_NtReplaceKey( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    HANDLE handle = get_handle( &args );
    OBJECT_ATTRIBUTES32 *replace32 = get_ptr( &args );

    struct object_attr64 attr, replace;

    return NtReplaceKey( objattr_32to64( &attr, attr32 ), handle, objattr_32to64( &replace, replace32 ));
}


/**********************************************************************
 *           wow64_NtRestoreKey
 */
NTSTATUS WINAPI wow64_NtRestoreKey( UINT *args )
{
    HANDLE key = get_handle( &args );
    HANDLE file = get_handle( &args );
    ULONG flags = get_ulong( &args );

    return NtRestoreKey( key, file, flags );
}


/**********************************************************************
 *           wow64_NtSaveKey
 */
NTSTATUS WINAPI wow64_NtSaveKey( UINT *args )
{
    HANDLE key = get_handle( &args );
    HANDLE file = get_handle( &args );

    return NtSaveKey( key, file );
}


/**********************************************************************
 *           wow64_NtSetInformationKey
 */
NTSTATUS WINAPI wow64_NtSetInformationKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    int class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG len = get_ulong( &args );

    return NtSetInformationKey( handle, class, info, len );
}


/**********************************************************************
 *           wow64_NtSetValueKey
 */
NTSTATUS WINAPI wow64_NtSetValueKey( UINT *args )
{
    HANDLE handle = get_handle( &args );
    const UNICODE_STRING32 *str32 = get_ptr( &args );
    ULONG index = get_ulong( &args );
    ULONG type = get_ulong( &args );
    const void *data = get_ptr( &args );
    ULONG count = get_ulong( &args );

    UNICODE_STRING str;

    return NtSetValueKey( handle, unicode_str_32to64( &str, str32 ), index, type, data, count );
}


/**********************************************************************
 *           wow64_NtUnloadKey
 */
NTSTATUS WINAPI wow64_NtUnloadKey( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );

    struct object_attr64 attr;

    return NtUnloadKey( objattr_32to64( &attr, attr32 ));
}


/**********************************************************************
 *           wow64_NtSaveKeyEx
 */
NTSTATUS WINAPI wow64_NtSaveKeyEx( UINT *args )
{
    HANDLE key = get_handle( &args );
    HANDLE file = get_handle( &args );
    ULONG flags = get_ulong( &args );

    return NtSaveKeyEx( key, file, flags );
}


/**********************************************************************
 *           wow64_NtSaveMergedKeys
 */
NTSTATUS WINAPI wow64_NtSaveMergedKeys( UINT *args )
{
    HANDLE high_key = get_handle( &args );
    HANDLE low_key = get_handle( &args );
    HANDLE file = get_handle( &args );

    return NtSaveMergedKeys( high_key, low_key, file );
}


/**********************************************************************
 *           wow64_NtUnloadKey2
 */
NTSTATUS WINAPI wow64_NtUnloadKey2( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG flags = get_ulong( &args );

    struct object_attr64 attr;
    return NtUnloadKey2( objattr_32to64( &attr, attr32 ), flags );
}


/**********************************************************************
 *           wow64_NtUnloadKeyEx
 */
NTSTATUS WINAPI wow64_NtUnloadKeyEx( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    HANDLE event = get_handle( &args );

    struct object_attr64 attr;
    return NtUnloadKeyEx( objattr_32to64( &attr, attr32 ), event );
}


/**********************************************************************
 *           wow64_NtLoadKey3
 */
NTSTATUS WINAPI wow64_NtLoadKey3( UINT *args )
{
    OBJECT_ATTRIBUTES32 *target32 = get_ptr( &args );
    OBJECT_ATTRIBUTES32 *source32 = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    void *params = get_ptr( &args );
    ULONG param_count = get_ulong( &args );
    ACCESS_MASK access = get_ulong( &args );
    ULONG *root_ptr = get_ptr( &args );
    void *reserved = get_ptr( &args );

    struct object_attr64 target, source;
    HANDLE root = 0;
    NTSTATUS status;

    status = NtLoadKey3( objattr_32to64( &target, target32 ), objattr_32to64( &source, source32 ),
                         flags, params, param_count, access, root_ptr ? &root : NULL, reserved );
    if (root_ptr) put_handle( root_ptr, root );
    return status;
}


/**********************************************************************
 *           wow64_NtCompactKeys
 */
NTSTATUS WINAPI wow64_NtCompactKeys( UINT *args )
{
    ULONG count = get_ulong( &args );
    ULONG *keys32 = get_ptr( &args );

    HANDLE *keys = NULL;
    ULONG i;

    if (count)
    {
        if (!keys32) return STATUS_INVALID_PARAMETER;
        keys = Wow64AllocateTemp( count * sizeof(*keys) );
        for (i = 0; i < count; i++) keys[i] = LongToHandle( keys32[i] );
    }
    return NtCompactKeys( count, keys );
}


/**********************************************************************
 *           wow64_NtCompressKey
 */
NTSTATUS WINAPI wow64_NtCompressKey( UINT *args )
{
    HANDLE key = get_handle( &args );
    return NtCompressKey( key );
}


/**********************************************************************
 *           wow64_NtLockRegistryKey
 */
NTSTATUS WINAPI wow64_NtLockRegistryKey( UINT *args )
{
    HANDLE key = get_handle( &args );
    return NtLockRegistryKey( key );
}


/**********************************************************************
 *           wow64_NtQueryOpenSubKeys
 */
NTSTATUS WINAPI wow64_NtQueryOpenSubKeys( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG *count = get_ptr( &args );

    struct object_attr64 attr;
    return NtQueryOpenSubKeys( objattr_32to64( &attr, attr32 ), count );
}


/**********************************************************************
 *           wow64_NtQueryOpenSubKeysEx
 */
NTSTATUS WINAPI wow64_NtQueryOpenSubKeysEx( UINT *args )
{
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG length = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG *req_size = get_ptr( &args );

    struct object_attr64 attr;
    return NtQueryOpenSubKeysEx( objattr_32to64( &attr, attr32 ), length, buffer, req_size );
}


/**********************************************************************
 *           wow64_NtFreezeRegistry
 */
NTSTATUS WINAPI wow64_NtFreezeRegistry( UINT *args )
{
    ULONG timeout = get_ulong( &args );
    return NtFreezeRegistry( timeout );
}


/**********************************************************************
 *           wow64_NtThawRegistry
 */
NTSTATUS WINAPI wow64_NtThawRegistry( UINT *args )
{
    return NtThawRegistry();
}


/**********************************************************************
 *           wow64_NtInitializeRegistry
 */
NTSTATUS WINAPI wow64_NtInitializeRegistry( UINT *args )
{
    BOOLEAN setup_boot = get_ulong( &args );
    return NtInitializeRegistry( setup_boot );
}


/**********************************************************************
 *           wow64_NtCreateRegistryTransaction
 */
NTSTATUS WINAPI wow64_NtCreateRegistryTransaction( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG flags = get_ulong( &args );

    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtCreateRegistryTransaction( &handle, access, objattr_32to64( &attr, attr32 ), flags );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenRegistryTransaction
 */
NTSTATUS WINAPI wow64_NtOpenRegistryTransaction( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );

    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtOpenRegistryTransaction( &handle, access, objattr_32to64( &attr, attr32 ) );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtCommitRegistryTransaction
 */
NTSTATUS WINAPI wow64_NtCommitRegistryTransaction( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG flags = get_ulong( &args );

    return NtCommitRegistryTransaction( handle, flags );
}


/**********************************************************************
 *           wow64_NtRollbackRegistryTransaction
 */
NTSTATUS WINAPI wow64_NtRollbackRegistryTransaction( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG flags = get_ulong( &args );

    return NtRollbackRegistryTransaction( handle, flags );
}
