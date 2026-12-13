/*
 * Registry functions
 *
 * Copyright 1999 Juergen Schmied
 * Copyright 2000 Alexandre Julliard
 * Copyright 2005 Ivan Leo Puoti, Laurent Pinchart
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
 *
 */

#if 0
#pragma makedep unix
#endif

#include <stdarg.h>
#include <string.h>

#include "ntstatus.h"
#include "winternl.h"
#include "unix_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(reg);

/* maximum length of a value name in bytes (without terminating null) */
#define MAX_VALUE_LENGTH (16383 * sizeof(WCHAR))


NTSTATUS open_hkcu_key( const char *path, HANDLE *key )
{
    NTSTATUS status;
    char buffer[256];
    WCHAR bufferW[256];
    DWORD_PTR sid_data[(sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE) / sizeof(DWORD_PTR)];
    DWORD i, len = sizeof(sid_data);
    SID *sid;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES attr;

    status = NtQueryInformationToken( GetCurrentThreadEffectiveToken(), TokenUser, sid_data, len, &len );
    if (status) return status;

    sid = ((TOKEN_USER *)sid_data)->User.Sid;
    len = snprintf( buffer, sizeof(buffer), "\\Registry\\User\\S-%u-%u", sid->Revision,
                   MAKELONG( MAKEWORD( sid->IdentifierAuthority.Value[5], sid->IdentifierAuthority.Value[4] ),
                             MAKEWORD( sid->IdentifierAuthority.Value[3], sid->IdentifierAuthority.Value[2] )));
    for (i = 0; i < sid->SubAuthorityCount; i++)
        len += snprintf( buffer + len, sizeof(buffer) - len, "-%u", sid->SubAuthority[i] );
    len += snprintf( buffer + len, sizeof(buffer) - len, "\\%s", path );

    ascii_to_unicode( bufferW, buffer, len + 1 );
    init_unicode_string( &name, bufferW );
    InitializeObjectAttributes( &attr, &name, OBJ_CASE_INSENSITIVE, 0, NULL );
    return NtCreateKey( key, KEY_ALL_ACCESS, &attr, 0, NULL, 0, NULL );
}


static inline void probe_read_mem( const void *ptr, SIZE_T size )
{
    volatile const char *p = ptr;
    char dummy __attribute__((unused));
    SIZE_T count = size;

    if (!count) return;
    while (count > 4096)
    {
        dummy = *p;
        p += 4096;
        count -= 4096;
    }
    dummy = p[0];
    dummy = p[count - 1];
}

static inline void probe_write_mem( void *ptr, SIZE_T size )
{
    char *p = ptr;
    SIZE_T count = size;

    if (!count) return;
    while (count > 4096)
    {
        __atomic_fetch_or( p, 0, __ATOMIC_RELAXED );
        p += 4096;
        count -= 4096;
    }
    __atomic_fetch_or( p, 0, __ATOMIC_RELAXED );
    __atomic_fetch_or( p + count - 1, 0, __ATOMIC_RELAXED );
}

static void drain_pending_reg_apcs( void )
{
    struct user_apc apc;

    server_select( NULL, 0, SELECT_INTERRUPTIBLE, 0, NULL, &apc );
}

static BOOL reg_notify_async_cb( void *user, ULONG_PTR *info, unsigned int *status )
{
    release_fileio( user );
    *info = 0;
    return TRUE;
}

/******************************************************************************
 *              NtCreateKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateKey( HANDLE *key, ACCESS_MASK access, const OBJECT_ATTRIBUTES *attr,
                             ULONG index, const UNICODE_STRING *class, ULONG options, ULONG *dispos )
{
    unsigned int ret;
    data_size_t len;
    struct object_attributes *objattr;
    HANDLE local_key = 0;
    unsigned char apc_queued = 0;
    NTSTATUS probe_status = STATUS_SUCCESS;

    if (!key) return STATUS_ACCESS_VIOLATION;
    __TRY
    {
        probe_write_mem( key, sizeof(*key) );
        if (class)
        {
            probe_read_mem( class, sizeof(*class) );
            if (class->Length & 1) { probe_status = STATUS_INVALID_PARAMETER; break; }
            if (class->Length)
            {
                if (!class->Buffer) { probe_status = STATUS_ACCESS_VIOLATION; break; }
                probe_read_mem( class->Buffer, class->Length );
            }
        }
        *key = 0;
        if (dispos) probe_write_mem( dispos, sizeof(*dispos) );
        if (!attr) { probe_status = STATUS_ACCESS_VIOLATION; break; }
        probe_read_mem( attr, sizeof(*attr) );
        if (attr->Length != sizeof(OBJECT_ATTRIBUTES)) { probe_status = STATUS_INVALID_PARAMETER; break; }
        if (!attr->ObjectName) { probe_status = STATUS_ACCESS_VIOLATION; break; }
        probe_read_mem( attr->ObjectName, sizeof(*attr->ObjectName) );
        if (attr->ObjectName->Length & 1) { probe_status = STATUS_OBJECT_NAME_INVALID; break; }
        if (attr->ObjectName->Length)
        {
            if (!attr->ObjectName->Buffer) { probe_status = STATUS_ACCESS_VIOLATION; break; }
            probe_read_mem( attr->ObjectName->Buffer, attr->ObjectName->Length );
        }
    }
    __EXCEPT
    {
        probe_status = STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY
    if (probe_status) return probe_status;

    if (options & ~0x1f /* REG_LEGAL_OPTION */) return STATUS_INVALID_PARAMETER;
    if (!attr->ObjectName->Length && !attr->RootDirectory) return STATUS_OBJECT_PATH_SYNTAX_BAD;
    if ((ret = wine_server_alloc_object_attributes( attr, &objattr, &len ))) return ret;
    objattr->attributes |= OBJ_OPENIF | OBJ_CASE_INSENSITIVE;

    TRACE( "(%p,%s,%s,%x,%x,%p)\n", attr->RootDirectory, debugstr_us(attr->ObjectName),
           debugstr_us(class), options, access, key );

    SERVER_START_REQ( create_key )
    {
        req->access     = access;
        req->options    = options;
        wine_server_add_data( req, objattr, len );
        if (class) wine_server_add_data( req, class->Buffer, class->Length );
        ret = wine_server_call( req );
        local_key = wine_server_ptr_handle( reply->hkey );
        apc_queued = reply->apc_queued;
    }
    SERVER_END_REQ;

    if (ret == STATUS_OBJECT_NAME_EXISTS)
    {
        *key = local_key;
        if (dispos) *dispos = REG_OPENED_EXISTING_KEY;
        ret = STATUS_SUCCESS;
    }
    else if (ret == STATUS_SUCCESS)
    {
        *key = local_key;
        if (dispos) *dispos = REG_CREATED_NEW_KEY;
        if (apc_queued) drain_pending_reg_apcs();
    }

    TRACE( "<- %p\n", *key );
    free( objattr );
    return ret;
}


/******************************************************************************
 *              NtCreateKeyTransacted  (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateKeyTransacted( HANDLE *key, ACCESS_MASK access, const OBJECT_ATTRIBUTES *attr,
                                       ULONG index, const UNICODE_STRING *class, ULONG options,
                                       HANDLE transacted, ULONG *dispos )
{
    FIXME( "(%p,%s,%s,%x,%x,%p,%p)\n", attr->RootDirectory, debugstr_us(attr->ObjectName),
           debugstr_us(class), options, access, transacted, key );
    return STATUS_NOT_IMPLEMENTED;
}


/******************************************************************************
 *              NtOpenKeyEx  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenKeyEx( HANDLE *key, ACCESS_MASK access, const OBJECT_ATTRIBUTES *attr, ULONG options )
{
    unsigned int ret;
    ULONG attributes;
    NTSTATUS probe_status = STATUS_SUCCESS;

    if (options & ~0x1c /* REG_OPTION_BACKUP_RESTORE | REG_OPTION_OPEN_LINK | REG_OPTION_DONT_VIRTUALIZE */)
        return STATUS_INVALID_PARAMETER_4;
    if (!key) return STATUS_ACCESS_VIOLATION;

    __TRY
    {
        probe_write_mem( key, sizeof(*key) );
        *key = 0;
        if (!attr) { probe_status = STATUS_ACCESS_VIOLATION; break; }
        probe_read_mem( attr, sizeof(*attr) );
        if (attr->Length != sizeof(*attr)) { probe_status = STATUS_INVALID_PARAMETER; break; }
        if (!attr->ObjectName) { probe_status = STATUS_ACCESS_VIOLATION; break; }
        probe_read_mem( attr->ObjectName, sizeof(*attr->ObjectName) );
        if (attr->ObjectName->Length & 1) { probe_status = STATUS_OBJECT_NAME_INVALID; break; }
        if (attr->ObjectName->Length)
        {
            if (!attr->ObjectName->Buffer) { probe_status = STATUS_ACCESS_VIOLATION; break; }
            probe_read_mem( attr->ObjectName->Buffer, attr->ObjectName->Length );
        }
    }
    __EXCEPT
    {
        probe_status = STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY
    if (probe_status) return probe_status;

    TRACE( "(%p,%s,%x,%p)\n", attr->RootDirectory, debugstr_us(attr->ObjectName), access, key );

    attributes = attr->Attributes | OBJ_CASE_INSENSITIVE;

    SERVER_START_REQ( open_key )
    {
        req->parent     = wine_server_obj_handle( attr->RootDirectory );
        req->access     = access;
        req->attributes = attributes;
        wine_server_add_data( req, attr->ObjectName->Buffer, attr->ObjectName->Length );
        ret = wine_server_call( req );
        *key = wine_server_ptr_handle( reply->hkey );
    }
    SERVER_END_REQ;
    TRACE("<- %p\n", *key);
    return ret;
}


/******************************************************************************
 *              NtOpenKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenKey( HANDLE *key, ACCESS_MASK access, const OBJECT_ATTRIBUTES *attr )
{
    return NtOpenKeyEx( key, access, attr, 0 );
}


/******************************************************************************
 *              NtOpenKeyTransactedEx  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenKeyTransactedEx( HANDLE *key, ACCESS_MASK access, const OBJECT_ATTRIBUTES *attr,
                                       ULONG options, HANDLE transaction )
{
    FIXME( "(%p %x %p %x %p) semi-stub\n", key, access, attr, options, transaction );
    return NtOpenKeyEx( key, access, attr, options );
}


/******************************************************************************
 *              NtOpenKeyTransacted  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenKeyTransacted( HANDLE *key, ACCESS_MASK access, const OBJECT_ATTRIBUTES *attr,
                                     HANDLE transaction )
{
    return NtOpenKeyTransactedEx( key, access, attr, 0, transaction );
}


/******************************************************************************
 *              NtDeleteKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtDeleteKey( HANDLE key )
{
    unsigned int ret;
    unsigned char apc_queued = 0;

    TRACE( "(%p)\n", key );

    SERVER_START_REQ( delete_key )
    {
        req->hkey = wine_server_obj_handle( key );
        ret = wine_server_call( req );
        apc_queued = reply->apc_queued;
    }
    SERVER_END_REQ;
    if (!ret && apc_queued) drain_pending_reg_apcs();
    return ret;
}


/******************************************************************************
 *              NtRenameKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtRenameKey( HANDLE key, UNICODE_STRING *name )
{
    unsigned int ret;
    unsigned char apc_queued = 0;

    TRACE( "(%p %s)\n", key, debugstr_us(name) );

    if (!name) return STATUS_ACCESS_VIOLATION;
    if (!name->Buffer || !name->Length) return STATUS_INVALID_PARAMETER;

    SERVER_START_REQ( rename_key )
    {
        req->hkey = wine_server_obj_handle( key );
        wine_server_add_data( req, name->Buffer, name->Length );
        ret = wine_server_call( req );
        apc_queued = reply->apc_queued;
    }
    SERVER_END_REQ;
    if (!ret && apc_queued) drain_pending_reg_apcs();
    return ret;
}


/******************************************************************************
 *     enumerate_key
 *
 * Implementation of NtQueryKey and NtEnumerateKey
 */
static NTSTATUS enumerate_key( HANDLE handle, BOOL is_query, ULONG index, KEY_INFORMATION_CLASS info_class,
                               void *info, DWORD length, DWORD *result_len )

{
    unsigned int ret;
    void *data_ptr = NULL;
    size_t fixed_size;
    NTSTATUS probe_status = STATUS_SUCCESS;

    if (is_query)
    {
        if ((int)info_class < 0 || info_class > KeyTrustInformation)
            return STATUS_INVALID_PARAMETER;
    }
    else
    {
        if ((int)info_class < 0 || info_class > KeyFullInformation)
            return STATUS_INVALID_PARAMETER;
    }

    switch (info_class)
    {
    case KeyBasicInformation:          fixed_size = offsetof( KEY_BASIC_INFORMATION, Name );          data_ptr = (char *)info + fixed_size; break;
    case KeyFullInformation:           fixed_size = offsetof( KEY_FULL_INFORMATION, Class );          data_ptr = (char *)info + fixed_size; break;
    case KeyNodeInformation:           fixed_size = offsetof( KEY_NODE_INFORMATION, Name );           data_ptr = (char *)info + fixed_size; break;
    case KeyNameInformation:           fixed_size = offsetof( KEY_NAME_INFORMATION, Name );           data_ptr = (char *)info + fixed_size; break;
    case KeyCachedInformation:         fixed_size = sizeof(KEY_CACHED_INFORMATION);                   break;
    case KeyFlagsInformation:          fixed_size = sizeof(KEY_FLAGS_INFORMATION);                    break;
    case KeyVirtualizationInformation: fixed_size = sizeof(KEY_VIRTUALIZATION_INFORMATION);           break;
    case KeyHandleTagsInformation:     fixed_size = sizeof(KEY_HANDLE_TAGS_INFORMATION);              break;
    case KeyTrustInformation:          fixed_size = sizeof(KEY_TRUST_INFORMATION);                    break;
    default:
        return STATUS_INVALID_PARAMETER;
    }

    if (!result_len || (length && !info)) return STATUS_ACCESS_VIOLATION;
    __TRY
    {
        probe_write_mem( result_len, sizeof(*result_len) );
        if (length) probe_write_mem( info, length );
    }
    __EXCEPT
    {
        probe_status = STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY
    if (probe_status) return probe_status;

    SERVER_START_REQ( enum_key )
    {
        req->hkey       = wine_server_obj_handle( handle );
        req->index      = index;
        req->info_class = info_class;
        req->query      = is_query;
        if (data_ptr && length > fixed_size) wine_server_set_reply( req, data_ptr, length - fixed_size );
        if (!(ret = wine_server_call( req )))
        {
            *result_len = fixed_size + reply->total;
            if (length < fixed_size)
            {
                ret = STATUS_BUFFER_TOO_SMALL;
            }
            else
            {
                switch (info_class)
                {
                case KeyBasicInformation:
                {
                    KEY_BASIC_INFORMATION keyinfo;
                    keyinfo.LastWriteTime.QuadPart = reply->modif;
                    keyinfo.TitleIndex = 0;
                    keyinfo.NameLength = reply->namelen;
                    memcpy( info, &keyinfo, fixed_size );
                    break;
                }

                case KeyFullInformation:
                {
                    KEY_FULL_INFORMATION keyinfo;
                    keyinfo.LastWriteTime.QuadPart = reply->modif;
                    keyinfo.TitleIndex = 0;
                    keyinfo.ClassLength = reply->total;
                    keyinfo.ClassOffset = keyinfo.ClassLength ? fixed_size : -1;
                    keyinfo.SubKeys = reply->subkeys;
                    keyinfo.MaxNameLen = reply->max_subkey;
                    keyinfo.MaxClassLen = reply->max_class;
                    keyinfo.Values = reply->values;
                    keyinfo.MaxValueNameLen = reply->max_value;
                    keyinfo.MaxValueDataLen = reply->max_data;
                    memcpy( info, &keyinfo, fixed_size );
                    break;
                }

                case KeyNodeInformation:
                {
                    KEY_NODE_INFORMATION keyinfo;
                    keyinfo.LastWriteTime.QuadPart = reply->modif;
                    keyinfo.TitleIndex = 0;
                    if (reply->total > reply->namelen)
                    {
                        keyinfo.ClassLength = reply->total - reply->namelen;
                        keyinfo.ClassOffset = fixed_size + reply->namelen;
                    }
                    else
                    {
                        keyinfo.ClassLength = 0;
                        keyinfo.ClassOffset = -1;
                    }
                    keyinfo.NameLength = reply->namelen;
                    memcpy( info, &keyinfo, fixed_size );
                    break;
                }

                case KeyNameInformation:
                {
                    KEY_NAME_INFORMATION keyinfo;
                    keyinfo.NameLength = reply->namelen;
                    memcpy( info, &keyinfo, fixed_size );
                    break;
                }

                case KeyCachedInformation:
                {
                    KEY_CACHED_INFORMATION keyinfo;
                    keyinfo.LastWriteTime.QuadPart = reply->modif;
                    keyinfo.TitleIndex = 0;
                    keyinfo.SubKeys = reply->subkeys;
                    keyinfo.MaxNameLen = reply->max_subkey;
                    keyinfo.Values = reply->values;
                    keyinfo.MaxValueNameLen = reply->max_value;
                    keyinfo.MaxValueDataLen = reply->max_data;
                    keyinfo.NameLength = reply->namelen;
                    memcpy( info, &keyinfo, fixed_size );
                    break;
                }

                case KeyFlagsInformation:
                {
                    KEY_FLAGS_INFORMATION keyinfo;
                    keyinfo.Wow64Flags   = reply->flags;
                    keyinfo.KeyFlags     = reply->max_subkey;
                    keyinfo.ControlFlags = reply->max_class;
                    memcpy( info, &keyinfo, fixed_size );
                    break;
                }

                case KeyVirtualizationInformation:
                {
                    ULONG val = reply->flags;
                    memcpy( info, &val, fixed_size );
                    break;
                }

                case KeyHandleTagsInformation:
                {
                    KEY_HANDLE_TAGS_INFORMATION keyinfo;
                    keyinfo.HandleTags = reply->flags;
                    memcpy( info, &keyinfo, fixed_size );
                    break;
                }

                case KeyTrustInformation:
                {
                    ULONG val = reply->flags;
                    memcpy( info, &val, fixed_size );
                    break;
                }

                default:
                    break;
                }
                if (length < *result_len) ret = STATUS_BUFFER_OVERFLOW;
            }
        }
    }
    SERVER_END_REQ;
    return ret;
}


/******************************************************************************
 *              NtEnumerateKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtEnumerateKey( HANDLE handle, ULONG index, KEY_INFORMATION_CLASS info_class,
                                void *info, DWORD length, DWORD *result_len )
{
    return enumerate_key( handle, FALSE, index, info_class, info, length, result_len );
}


/******************************************************************************
 *              NtQueryKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryKey( HANDLE handle, KEY_INFORMATION_CLASS info_class,
                            void *info, DWORD length, DWORD *result_len )
{
    return enumerate_key( handle, TRUE, 0, info_class, info, length, result_len );
}


/******************************************************************************
 *              NtSetInformationKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationKey( HANDLE key, int class, void *info, ULONG length )
{
    unsigned int ret;
    ULONG expected_len;

    TRACE( "(%p,0x%08x,%p,0x%08x)\n", key, class, info, length );

    switch (class)
    {
    case KeyWriteTimeInformation:
        expected_len = sizeof(LARGE_INTEGER);
        break;
    case KeyWow64FlagsInformation:
    case KeyControlFlagsInformation:
    case KeySetVirtualizationInformation:
    case KeySetDebugInformation:
    case KeySetHandleTagsInformation:
        expected_len = sizeof(ULONG);
        break;
    default:
        return STATUS_INVALID_INFO_CLASS;
    }

    if (length != expected_len)
        return STATUS_INFO_LENGTH_MISMATCH;
    if (!info || !virtual_check_buffer_for_read( info, length ))
        return STATUS_ACCESS_VIOLATION;

    SERVER_START_REQ( set_key_info )
    {
        req->hkey       = wine_server_obj_handle( key );
        req->info_class = class;
        wine_server_add_data( req, info, length );
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/* fill the key value info structure for a specific info class */
static void copy_key_value_info( KEY_VALUE_INFORMATION_CLASS info_class, void *info,
                                 DWORD length, int type, int name_len, int data_len )
{
    switch (info_class)
    {
    case KeyValueBasicInformation:
    {
        KEY_VALUE_BASIC_INFORMATION keyinfo;
        keyinfo.TitleIndex = 0;
        keyinfo.Type       = type;
        keyinfo.NameLength = name_len;
        length = min( length, (char *)keyinfo.Name - (char *)&keyinfo );
        memcpy( info, &keyinfo, length );
        break;
    }

    case KeyValueFullInformation:
    case KeyValueFullInformationAlign64:
    {
        KEY_VALUE_FULL_INFORMATION keyinfo;
        size_t data_off = offsetof( KEY_VALUE_FULL_INFORMATION, Name ) + name_len;
        if (info_class == KeyValueFullInformationAlign64)
            data_off = (data_off + 7) & ~7;
        keyinfo.TitleIndex = 0;
        keyinfo.Type       = type;
        keyinfo.DataOffset = data_off;
        keyinfo.DataLength = data_len;
        keyinfo.NameLength = name_len;
        length = min( length, offsetof( KEY_VALUE_FULL_INFORMATION, Name ));
        memcpy( info, &keyinfo, length );
        break;
    }

    case KeyValuePartialInformation:
    {
        KEY_VALUE_PARTIAL_INFORMATION keyinfo;
        keyinfo.TitleIndex = 0;
        keyinfo.Type       = type;
        keyinfo.DataLength = data_len;
        length = min( length, (char *)keyinfo.Data - (char *)&keyinfo );
        memcpy( info, &keyinfo, length );
        break;
    }

    case KeyValuePartialInformationAlign64:
    {
        KEY_VALUE_PARTIAL_INFORMATION_ALIGN64 keyinfo;
        keyinfo.Type       = type;
        keyinfo.DataLength = data_len;
        length = min( length, (char *)keyinfo.Data - (char *)&keyinfo );
        memcpy( info, &keyinfo, length );
        break;
    }

    default:
        break;
    }
}


/******************************************************************************
 *              NtEnumerateValueKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtEnumerateValueKey( HANDLE handle, ULONG index, KEY_VALUE_INFORMATION_CLASS info_class,
                                     void *info, DWORD length, DWORD *result_len )
{
    unsigned int ret;
    void *ptr;
    size_t fixed_size;
    NTSTATUS probe_status = STATUS_SUCCESS;

    TRACE( "(%p,%u,%d,%p,%d)\n", handle, index, info_class, info, length );

    /* compute the length we want to retrieve */
    switch (info_class)
    {
    case KeyValueBasicInformation:   fixed_size = offsetof( KEY_VALUE_BASIC_INFORMATION, Name );   break;
    case KeyValueFullInformation:    fixed_size = offsetof( KEY_VALUE_FULL_INFORMATION, Name );    break;
    case KeyValuePartialInformation: fixed_size = offsetof( KEY_VALUE_PARTIAL_INFORMATION, Data ); break;
    default:
        return STATUS_INVALID_PARAMETER;
    }
    if (!result_len || (length && !info)) return STATUS_ACCESS_VIOLATION;
    __TRY
    {
        probe_write_mem( result_len, sizeof(*result_len) );
        if (length) probe_write_mem( info, length );
    }
    __EXCEPT
    {
        probe_status = STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY
    if (probe_status) return probe_status;

    ptr = (char *)info + fixed_size;

    SERVER_START_REQ( enum_key_value )
    {
        req->hkey       = wine_server_obj_handle( handle );
        req->index      = index;
        req->info_class = info_class;
        if (length > fixed_size) wine_server_set_reply( req, ptr, length - fixed_size );
        if (!(ret = wine_server_call( req )))
        {
            *result_len = fixed_size + reply->total;
            if (length < fixed_size)
            {
                ret = STATUS_BUFFER_TOO_SMALL;
            }
            else
            {
                DWORD data_len = (info_class == KeyValueBasicInformation) ? 0 : (reply->total - reply->namelen);
                copy_key_value_info( info_class, info, length, reply->type, reply->namelen, data_len );
                if (length < *result_len) ret = STATUS_BUFFER_OVERFLOW;
            }
        }
    }
    SERVER_END_REQ;
    return ret;
}


/******************************************************************************
 *              NtQueryValueKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryValueKey( HANDLE handle, const UNICODE_STRING *name,
                                 KEY_VALUE_INFORMATION_CLASS info_class,
                                 void *info, DWORD length, DWORD *result_len )
{
    unsigned int ret;
    UCHAR *data_ptr = NULL;
    unsigned int fixed_size = 0, min_size = 0;
    NTSTATUS probe_status = STATUS_SUCCESS;

    TRACE( "(%p,%s,%d,%p,%d)\n", handle, debugstr_us(name), info_class, info, length );

    if (!name || !result_len || (length && !info)) return STATUS_ACCESS_VIOLATION;

    __TRY
    {
        probe_read_mem( name, sizeof(*name) );
        if (name->Length & 1) { probe_status = STATUS_OBJECT_NAME_INVALID; break; }
        if (name->Length)
        {
            if (!name->Buffer) { probe_status = STATUS_ACCESS_VIOLATION; break; }
            probe_read_mem( name->Buffer, name->Length );
        }
        probe_write_mem( result_len, sizeof(*result_len) );
        if (length) probe_write_mem( info, length );
        if (name->Length > MAX_VALUE_LENGTH) { probe_status = STATUS_OBJECT_NAME_NOT_FOUND; break; }
        switch (info_class)
        {
        case KeyValueBasicInformation:
            min_size = FIELD_OFFSET( KEY_VALUE_BASIC_INFORMATION, Name );
            fixed_size = min_size + name->Length;
            data_ptr = NULL;
            break;

        case KeyValueFullInformation:
            min_size = FIELD_OFFSET( KEY_VALUE_FULL_INFORMATION, Name );
            fixed_size = min_size + name->Length;
            data_ptr = (UCHAR *)info + fixed_size;
            break;

        case KeyValueFullInformationAlign64:
            min_size = FIELD_OFFSET( KEY_VALUE_FULL_INFORMATION, Name );
            fixed_size = (min_size + name->Length + 7) & ~7;
            data_ptr = (UCHAR *)info + fixed_size;
            break;

        case KeyValuePartialInformation:
            min_size = fixed_size = FIELD_OFFSET( KEY_VALUE_PARTIAL_INFORMATION, Data );
            data_ptr = (UCHAR *)info + fixed_size;
            break;

        case KeyValuePartialInformationAlign64:
            min_size = fixed_size = FIELD_OFFSET( KEY_VALUE_PARTIAL_INFORMATION_ALIGN64, Data );
            data_ptr = (UCHAR *)info + fixed_size;
            break;

        default:
            probe_status = STATUS_INVALID_PARAMETER;
            break;
        }
    }
    __EXCEPT
    {
        probe_status = STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY
    if (probe_status) return probe_status;

    SERVER_START_REQ( get_key_value )
    {
        req->hkey = wine_server_obj_handle( handle );
        wine_server_add_data( req, name->Buffer, name->Length );
        if (length > fixed_size && data_ptr) wine_server_set_reply( req, data_ptr, length - fixed_size );
        if (!(ret = wine_server_call( req )))
        {
            unsigned int total_needed;
            if (info_class == KeyValueBasicInformation)
                total_needed = fixed_size;
            else if (info_class == KeyValueFullInformationAlign64 && !reply->total)
                total_needed = min_size + name->Length;
            else
                total_needed = fixed_size + reply->total;

            *result_len = total_needed;
            if (length < min_size)
            {
                ret = STATUS_BUFFER_TOO_SMALL;
            }
            else
            {
                copy_key_value_info( info_class, info, length, reply->type,
                                     name->Length, reply->total );
                if (info_class == KeyValueBasicInformation ||
                    info_class == KeyValueFullInformation ||
                    info_class == KeyValueFullInformationAlign64)
                {
                    if (length > min_size && name->Length)
                        memcpy( (char *)info + min_size, name->Buffer, min( length - min_size, name->Length ));
                }
                if (length < total_needed) ret = STATUS_BUFFER_OVERFLOW;
            }
        }
    }
    SERVER_END_REQ;
    return ret;
}


/******************************************************************************
 *              NtQueryMultipleValueKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryMultipleValueKey( HANDLE key, KEY_MULTIPLE_VALUE_INFORMATION *info,
                                         ULONG count, void *buffer, ULONG *length, ULONG *retlen )
{
    ULONG i, buf_len = 0;
    ULONGLONG offset = 0;
    BOOL overflow = FALSE;
    NTSTATUS ret = STATUS_SUCCESS;
    NTSTATUS probe_status = STATUS_SUCCESS;

    TRACE( "(%p,%p,0x%08x,%p,%p,%p)\n", key, info, count, buffer, length, retlen );

    if (count > 0x10000) return STATUS_INVALID_PARAMETER;
    if (!length) return STATUS_ACCESS_VIOLATION;
    __TRY
    {
        probe_write_mem( length, sizeof(*length) );
        if (retlen) probe_write_mem( retlen, sizeof(*retlen) );
        buf_len = *length;
        if (count)
        {
            if (!info) { probe_status = STATUS_ACCESS_VIOLATION; break; }
            probe_write_mem( info, count * sizeof(*info) );
        }
        if (buf_len)
        {
            if (!buffer) { probe_status = STATUS_ACCESS_VIOLATION; break; }
            probe_write_mem( buffer, buf_len );
        }
    }
    __EXCEPT
    {
        probe_status = STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY
    if (probe_status) return probe_status;

    if (!count)
    {
        KEY_BASIC_INFORMATION dummy;
        DWORD dummy_len;
        ret = NtQueryKey( key, KeyBasicInformation, &dummy, sizeof(dummy), &dummy_len );
        if (ret == STATUS_BUFFER_OVERFLOW || ret == STATUS_BUFFER_TOO_SMALL) ret = STATUS_SUCCESS;
        if (!ret)
        {
            *length = 0;
            if (retlen) *retlen = 0;
        }
        return ret;
    }

    for (i = 0; i < count; i++)
    {
        const UNICODE_STRING *vname = info[i].ValueName;
        ULONGLONG aligned_off = (offset + 3) & ~(ULONGLONG)3;
        ULONG val_type = 0, val_len = 0;
        void *dest = NULL;
        ULONG avail = 0;

        if (!vname) return STATUS_ACCESS_VIOLATION;
        probe_status = STATUS_SUCCESS;
        __TRY
        {
            probe_read_mem( vname, sizeof(*vname) );
            if (vname->Length & 1) { probe_status = STATUS_OBJECT_NAME_INVALID; break; }
            if (vname->Length)
            {
                if (!vname->Buffer) { probe_status = STATUS_ACCESS_VIOLATION; break; }
                probe_read_mem( vname->Buffer, vname->Length );
            }
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
        if (vname->Length > MAX_VALUE_LENGTH) return STATUS_OBJECT_NAME_NOT_FOUND;

        if (aligned_off > 0xffffffffULL) return STATUS_BUFFER_OVERFLOW;

        if (!overflow && aligned_off < buf_len)
        {
            dest = (char *)buffer + aligned_off;
            avail = buf_len - (ULONG)aligned_off;
        }

        SERVER_START_REQ( get_key_value )
        {
            req->hkey = wine_server_obj_handle( key );
            wine_server_add_data( req, vname->Buffer, vname->Length );
            if (dest && avail) wine_server_set_reply( req, dest, avail );
            ret = wine_server_call( req );
            if (!ret)
            {
                val_type = reply->type;
                val_len  = reply->total;
            }
        }
        SERVER_END_REQ;

        if (ret) return ret;

        if (aligned_off + val_len > 0xffffffffULL) return STATUS_BUFFER_OVERFLOW;
        if (aligned_off + val_len > buf_len)
            overflow = TRUE;

        info[i].Type       = val_type;
        info[i].DataLength = val_len;
        info[i].DataOffset = (ULONG)aligned_off;
        offset = aligned_off + val_len;
    }

    *length = (ULONG)offset;
    if (retlen) *retlen = (ULONG)offset;
    return overflow ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;
}


/******************************************************************************
 *              NtSetValueKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtSetValueKey( HANDLE key, const UNICODE_STRING *name, ULONG index,
                               ULONG type, const void *data, ULONG count )
{
    unsigned int ret;
    unsigned char apc_queued = 0;

    TRACE( "(%p,%s,%d,%p,%d)\n", key, debugstr_us(name), type, data, count );

    if (name->Length > MAX_VALUE_LENGTH) return STATUS_INVALID_PARAMETER;

    SERVER_START_REQ( set_key_value )
    {
        req->hkey    = wine_server_obj_handle( key );
        req->type    = type;
        req->namelen = name->Length;
        wine_server_add_data( req, name->Buffer, name->Length );
        wine_server_add_data( req, data, count );
        ret = wine_server_call( req );
        apc_queued = reply->apc_queued;
    }
    SERVER_END_REQ;
    if (!ret && apc_queued) drain_pending_reg_apcs();
    return ret;
}


/******************************************************************************
 *              NtDeleteValueKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtDeleteValueKey( HANDLE key, const UNICODE_STRING *name )
{
    unsigned int ret;
    unsigned char apc_queued = 0;

    TRACE( "(%p,%s)\n", key, debugstr_us(name) );

    if (name->Length > MAX_VALUE_LENGTH) return STATUS_OBJECT_NAME_NOT_FOUND;

    SERVER_START_REQ( delete_key_value )
    {
        req->hkey = wine_server_obj_handle( key );
        wine_server_add_data( req, name->Buffer, name->Length );
        ret = wine_server_call( req );
        apc_queued = reply->apc_queued;
    }
    SERVER_END_REQ;
    if (!ret && apc_queued) drain_pending_reg_apcs();
    return ret;
}


/******************************************************************************
 *              NtNotifyChangeMultipleKeys  (NTDLL.@)
 */
NTSTATUS WINAPI NtNotifyChangeMultipleKeys( HANDLE key, ULONG count, OBJECT_ATTRIBUTES *attr,
                                            HANDLE event, PIO_APC_ROUTINE apc, void *apc_context,
                                            IO_STATUS_BLOCK *io, ULONG filter, BOOLEAN subtree,
                                            void *buffer, ULONG length, BOOLEAN async )
{
    struct async_fileio *user = NULL;
    unsigned int ret;

    TRACE( "(%p,%u,%p,%p,%p,%p,%p,0x%08x, 0x%08x,%p,0x%08x,0x%08x)\n",
           key, count, attr, event, apc, apc_context, io,
           filter, async, buffer, length, subtree );

    if (count > 1) return STATUS_INVALID_PARAMETER;
    if (filter & ~(REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_ATTRIBUTES |
                   REG_NOTIFY_CHANGE_LAST_SET | REG_NOTIFY_CHANGE_SECURITY |
                   REG_NOTIFY_THREAD_AGNOSTIC | 0x80000000))
        return STATUS_INVALID_PARAMETER;
    if (!io || !virtual_check_buffer_for_write( io, sizeof(*io) ))
        return STATUS_ACCESS_VIOLATION;

    if (count || attr || buffer || length)
        FIXME( "Unimplemented optional parameter\n" );

    if (!async)
    {
        OBJECT_ATTRIBUTES ev_attr;
        InitializeObjectAttributes( &ev_attr, NULL, 0, NULL, NULL );
        ret = NtCreateEvent( &event, EVENT_ALL_ACCESS, &ev_attr, SynchronizationEvent, FALSE );
        if (ret) return ret;
    }
    else
    {
        if (!(user = alloc_fileio( sizeof(*user), reg_notify_async_cb )))
            return STATUS_NO_MEMORY;
    }

    SERVER_START_REQ( set_registry_notification )
    {
        req->hkey        = wine_server_obj_handle( key );
        req->event       = wine_server_obj_handle( event );
        req->subtree     = subtree;
        req->filter      = filter;
        req->user        = wine_server_client_ptr( user );
        req->iosb        = async ? iosb_client_ptr( io ) : 0;
        req->apc         = async ? wine_server_client_ptr( apc ) : 0;
        req->apc_context = async ? wine_server_client_ptr( apc_context ) : 0;
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;

    if (async)
    {
        if (ret == STATUS_PENDING)
        {
            io->Status = STATUS_PENDING;
            io->Information = 0;
        }
        else
        {
            release_fileio( user );
        }
    }
    else
    {
        if (ret == STATUS_PENDING) ret = NtWaitForSingleObject( event, FALSE, NULL );
        NtClose( event );
        if (!ret)
        {
            io->Status = STATUS_SUCCESS;
            io->Information = 0;
        }
    }
    return ret;
}


/******************************************************************************
 *              NtNotifyChangeKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtNotifyChangeKey( HANDLE key, HANDLE event, PIO_APC_ROUTINE apc, void *apc_context,
                                   IO_STATUS_BLOCK *io, ULONG filter, BOOLEAN subtree,
                                   void *buffer, ULONG length, BOOLEAN async )
{
    return NtNotifyChangeMultipleKeys( key, 0, NULL, event, apc, apc_context,
                                       io, filter, subtree, buffer, length, async );
}


/******************************************************************************
 *              NtFlushKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushKey( HANDLE key )
{
    unsigned int ret;

    TRACE( "key=%p\n", key );

    SERVER_START_REQ( flush_key )
    {
	req->hkey = wine_server_obj_handle( key );
	ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/******************************************************************************
 *              NtLoadKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtLoadKey( const OBJECT_ATTRIBUTES *attr, OBJECT_ATTRIBUTES *file )
{
    TRACE( "(%p,%p)\n", attr, file );
    return NtLoadKeyEx( attr, file, 0, 0, 0, 0, NULL, NULL );
}

/******************************************************************************
 *              NtLoadKey2  (NTDLL.@)
 */
NTSTATUS WINAPI NtLoadKey2( const OBJECT_ATTRIBUTES *attr, OBJECT_ATTRIBUTES *file, ULONG flags )
{
    return NtLoadKeyEx( attr, file, flags, 0, 0, 0, NULL, NULL );
}

/******************************************************************************
 *              NtLoadKeyEx  (NTDLL.@)
 */
NTSTATUS WINAPI NtLoadKeyEx( const OBJECT_ATTRIBUTES *attr, OBJECT_ATTRIBUTES *file, ULONG flags, HANDLE trustkey,
                             HANDLE event, ACCESS_MASK access, HANDLE *roothandle, IO_STATUS_BLOCK *iostatus )
{
    unsigned int ret;
    HANDLE key = 0, loaded_root = 0;
    data_size_t len;
    struct object_attributes *objattr;
    char *unix_name = NULL;
    UNICODE_STRING nt_name = {0};
    OBJECT_ATTRIBUTES new_attr;

    TRACE( "(%p,%p,0x%x,%p,%p,0x%x,%p,%p)\n",
           attr, file, flags, trustkey, event, access, roothandle, iostatus );

    if (flags & 0xffff000b) return STATUS_INVALID_PARAMETER;
    if (!(flags & REG_APP_HIVE) && roothandle) return STATUS_INVALID_PARAMETER_7;
    if (flags & REG_APP_HIVE)
    {
        if (!roothandle || !access) return STATUS_INVALID_PARAMETER;
        if (!virtual_check_buffer_for_write( roothandle, sizeof(*roothandle) ))
            return STATUS_ACCESS_VIOLATION;
        *roothandle = 0;
    }
    if (!attr || !virtual_check_buffer_for_read( attr, sizeof(*attr) ))
        return STATUS_ACCESS_VIOLATION;
    if (!file || !virtual_check_buffer_for_read( file, sizeof(*file) ))
        return STATUS_ACCESS_VIOLATION;

    if (trustkey) FIXME("trustkey parameter not supported\n");
    if (event) FIXME("event parameter not supported\n");
    if (iostatus) FIXME("iostatus is not filled\n");

    new_attr = *file;
    if (!(ret = get_nt_and_unix_names( &new_attr, &nt_name, &unix_name, FILE_OPEN, FALSE )))
    {
        ret = open_unix_file( &key, unix_name, GENERIC_READ | SYNCHRONIZE,
                              &new_attr, 0, FILE_SHARE_READ, FILE_OPEN, 0, NULL, 0 );
    }
    free( unix_name );
    free( nt_name.Buffer );

    if (ret) return ret;

    if ((ret = wine_server_alloc_object_attributes( attr, &objattr, &len )))
    {
        NtClose( key );
        return ret;
    }
    objattr->attributes |= OBJ_CASE_INSENSITIVE;
    if (!(flags & REG_APP_HIVE)) objattr->attributes |= OBJ_OPENIF;

    SERVER_START_REQ( load_registry )
    {
        req->file   = wine_server_obj_handle( key );
        req->flags  = flags;
        req->access = access;
        wine_server_add_data( req, objattr, len );
        ret = wine_server_call( req );
        if (ret == STATUS_OBJECT_NAME_EXISTS) ret = STATUS_SUCCESS;
        if (!ret && (flags & REG_APP_HIVE))
            loaded_root = wine_server_ptr_handle( reply->hkey );
    }
    SERVER_END_REQ;

    NtClose( key );
    free( objattr );
    if (!ret && roothandle) *roothandle = loaded_root;
    return ret;
}

/******************************************************************************
 *              NtUnloadKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtUnloadKey( OBJECT_ATTRIBUTES *attr )
{
    unsigned int ret;

    TRACE( "(%p)\n", attr );

    if (!attr || !attr->ObjectName) return STATUS_ACCESS_VIOLATION;
    if (attr->Length != sizeof(*attr)) return STATUS_INVALID_PARAMETER;
    if (attr->ObjectName->Length & 1) return STATUS_OBJECT_NAME_INVALID;

    SERVER_START_REQ( unload_registry )
    {
        req->parent     = wine_server_obj_handle( attr->RootDirectory );
        req->attributes = attr->Attributes;
        wine_server_add_data( req, attr->ObjectName->Buffer, attr->ObjectName->Length );
        ret = wine_server_call(req);
    }
    SERVER_END_REQ;
    return ret;
}


/******************************************************************************
 *              NtSaveKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtSaveKey( HANDLE key, HANDLE file )
{
    unsigned int ret;

    TRACE( "(%p,%p)\n", key, file );

    SERVER_START_REQ( save_registry )
    {
        req->hkey = wine_server_obj_handle( key );
        req->file = wine_server_obj_handle( file );
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/******************************************************************************
 *              NtRestoreKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtRestoreKey( HANDLE key, HANDLE file, ULONG flags )
{
    unsigned int ret;

    TRACE( "(%p,%p,0x%08x)\n", key, file, flags );

    if (flags & ~(REG_WHOLE_HIVE_VOLATILE | REG_REFRESH_HIVE | REG_NO_LAZY_FLUSH | REG_FORCE_RESTORE))
        return STATUS_INVALID_PARAMETER;

    SERVER_START_REQ( restore_registry )
    {
        req->hkey  = wine_server_obj_handle( key );
        req->file  = wine_server_obj_handle( file );
        req->flags = flags;
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/******************************************************************************
 *              NtReplaceKey  (NTDLL.@)
 */
NTSTATUS WINAPI NtReplaceKey( OBJECT_ATTRIBUTES *attr, HANDLE key, OBJECT_ATTRIBUTES *replace )
{
    FIXME( "(%s,%p,%s),stub!\n", debugstr_us(attr->ObjectName), key, debugstr_us(replace->ObjectName) );
    return STATUS_SUCCESS;
}

/******************************************************************************
 *              NtQueryLicenseValue  (NTDLL.@)
 *
 * NOTES
 *  On Windows all license properties are stored in a single key, but
 *  unless there is some app which explicitly depends on that, there is
 *  no good reason to reproduce that.
 */
NTSTATUS WINAPI NtQueryLicenseValue( const UNICODE_STRING *name, ULONG *type,
                                     void *data, ULONG length, ULONG *retlen )
{
    static const WCHAR nameW[] = {'\\','R','e','g','i','s','t','r','y','\\',
                                  'M','a','c','h','i','n','e','\\',
                                  'S','o','f','t','w','a','r','e','\\',
                                  'W','i','n','e','\\','L','i','c','e','n','s','e',
                                  'I','n','f','o','r','m','a','t','i','o','n',0};
    UNICODE_STRING keyW = RTL_CONSTANT_STRING( nameW );
    KEY_VALUE_PARTIAL_INFORMATION *info;
    NTSTATUS status = STATUS_OBJECT_NAME_NOT_FOUND;
    DWORD info_length, count;
    OBJECT_ATTRIBUTES attr;
    HANDLE key;

    if (!name || !name->Buffer || !name->Length || !retlen) return STATUS_INVALID_PARAMETER;

    info_length = FIELD_OFFSET( KEY_VALUE_PARTIAL_INFORMATION, Data ) + length;
    if (!(info = malloc( info_length ))) return STATUS_NO_MEMORY;

    InitializeObjectAttributes( &attr, &keyW, 0, 0, NULL );

    /* @@ Wine registry key: HKLM\Software\Wine\LicenseInformation */
    if (!NtOpenKey( &key, KEY_READ, &attr ))
    {
        status = NtQueryValueKey( key, name, KeyValuePartialInformation, info, info_length, &count );
        if (!status || status == STATUS_BUFFER_OVERFLOW)
        {
            if (type) *type = info->Type;
            *retlen = info->DataLength;
            if (status == STATUS_BUFFER_OVERFLOW)
                status = STATUS_BUFFER_TOO_SMALL;
            else
                memcpy( data, info->Data, info->DataLength );
        }
        NtClose( key );
    }

    if (status == STATUS_OBJECT_NAME_NOT_FOUND)
        FIXME( "License key %s not found\n", debugstr_w(name->Buffer) );

    free( info );
    return status;
}


/***********************************************************************
 *           NtSaveKeyEx (NTDLL.@)
 */
NTSTATUS WINAPI NtSaveKeyEx( HANDLE key, HANDLE file, ULONG flags )
{
    TRACE( "(%p, %p, %#x)\n", key, file, (unsigned int)flags );
    return NtSaveKey( key, file );
}


/***********************************************************************
 *           NtSaveMergedKeys (NTDLL.@)
 */
NTSTATUS WINAPI NtSaveMergedKeys( HANDLE high_key, HANDLE low_key, HANDLE file )
{
    FIXME( "(%p, %p, %p) stub\n", high_key, low_key, file );
    if (!high_key || !low_key || !file) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtUnloadKey2 (NTDLL.@)
 */
NTSTATUS WINAPI NtUnloadKey2( OBJECT_ATTRIBUTES *attr, ULONG flags )
{
    TRACE( "(%p, %#x)\n", attr, (unsigned int)flags );
    return NtUnloadKey( attr );
}


/***********************************************************************
 *           NtUnloadKeyEx (NTDLL.@)
 */
NTSTATUS WINAPI NtUnloadKeyEx( OBJECT_ATTRIBUTES *attr, HANDLE event )
{
    NTSTATUS status;
    TRACE( "(%p, %p)\n", attr, event );
    status = NtUnloadKey( attr );
    if (!status && event) NtSetEvent( event, NULL );
    return status;
}


/***********************************************************************
 *           NtLoadKey3 (NTDLL.@)
 */
NTSTATUS WINAPI NtLoadKey3( OBJECT_ATTRIBUTES *target_key, OBJECT_ATTRIBUTES *source_file, ULONG flags,
                            PVOID load_params, ULONG param_count, ACCESS_MASK desired_access,
                            HANDLE *root_handle, PVOID reserved )
{
    FIXME( "(%p, %p, %#x, %p, %u, %#x, %p, %p) stub\n", target_key, source_file, (unsigned int)flags,
           load_params, (unsigned int)param_count, (unsigned int)desired_access, root_handle, reserved );
    if (root_handle) *root_handle = NULL;
    return NtLoadKey2( target_key, source_file, flags );
}


/***********************************************************************
 *           NtCompactKeys (NTDLL.@)
 */
NTSTATUS WINAPI NtCompactKeys( ULONG count, HANDLE *keys )
{
    TRACE( "(%u, %p)\n", (unsigned int)count, keys );
    if (count && !keys) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           NtCompressKey (NTDLL.@)
 */
NTSTATUS WINAPI NtCompressKey( HANDLE key )
{
    TRACE( "(%p)\n", key );
    return key ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtLockRegistryKey (NTDLL.@)
 */
NTSTATUS WINAPI NtLockRegistryKey( HANDLE key )
{
    TRACE( "(%p)\n", key );
    return key ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtQueryOpenSubKeys (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryOpenSubKeys( OBJECT_ATTRIBUTES *target_key, ULONG *handle_count )
{
    TRACE( "(%p, %p)\n", target_key, handle_count );
    if (!target_key || !handle_count) return STATUS_INVALID_PARAMETER;
    *handle_count = 0;
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           NtQueryOpenSubKeysEx (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryOpenSubKeysEx( OBJECT_ATTRIBUTES *target_key, ULONG buffer_length,
                                      PVOID buffer, ULONG *required_size )
{
    TRACE( "(%p, %u, %p, %p)\n", target_key, (unsigned int)buffer_length, buffer, required_size );
    if (!target_key || !required_size) return STATUS_INVALID_PARAMETER;
    *required_size = sizeof(ULONG);
    if (!buffer || buffer_length < sizeof(ULONG)) return STATUS_BUFFER_OVERFLOW;
    *(ULONG *)buffer = 0;
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           NtFreezeRegistry (NTDLL.@)
 */
NTSTATUS WINAPI NtFreezeRegistry( ULONG timeout )
{
    FIXME( "(%u) stub\n", (unsigned int)timeout );
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           NtThawRegistry (NTDLL.@)
 */
NTSTATUS WINAPI NtThawRegistry( void )
{
    FIXME( "() stub\n" );
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           NtInitializeRegistry (NTDLL.@)
 */
NTSTATUS WINAPI NtInitializeRegistry( BOOLEAN setup_boot )
{
    FIXME( "(%u) stub\n", setup_boot );
    return STATUS_ACCESS_DENIED;
}


/***********************************************************************
 *           NtCreateRegistryTransaction (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateRegistryTransaction( HANDLE *handle, ACCESS_MASK access,
                                             OBJECT_ATTRIBUTES *attr, ULONG flags )
{
    FIXME( "(%p, %#x, %p, %#x) stub\n", handle, (unsigned int)access, attr, (unsigned int)flags );
    if (!handle) return STATUS_ACCESS_VIOLATION;
    *handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtOpenRegistryTransaction (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenRegistryTransaction( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    FIXME( "(%p, %#x, %p) stub\n", handle, (unsigned int)access, attr );
    if (!handle) return STATUS_ACCESS_VIOLATION;
    *handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtCommitRegistryTransaction (NTDLL.@)
 */
NTSTATUS WINAPI NtCommitRegistryTransaction( HANDLE handle, ULONG flags )
{
    FIXME( "(%p, %#x) stub\n", handle, (unsigned int)flags );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtRollbackRegistryTransaction (NTDLL.@)
 */
NTSTATUS WINAPI NtRollbackRegistryTransaction( HANDLE handle, ULONG flags )
{
    FIXME( "(%p, %#x) stub\n", handle, (unsigned int)flags );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}
