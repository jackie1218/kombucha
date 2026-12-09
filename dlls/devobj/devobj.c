/*
 * Device Object API (devobj.dll)
 *
 * Copyright (C) 2026 Wine Project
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
#include <wchar.h>

#define INITGUID
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "guiddef.h"
#include "devpropdef.h"
#include "devpkey.h"
#include "cfgmgr32.h"
#include "devobj.h"
#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(devobj);

#ifdef _WIN64
C_ASSERT( sizeof(DO_DEVINFO_DATA) == 0x30 );
C_ASSERT( offsetof(DO_DEVINFO_DATA, Reserved) == 0x20 );
C_ASSERT( offsetof(DO_DEVINFO_DATA, Context) == 0x28 );
C_ASSERT( sizeof(DO_DEVICE_INFO_DETAIL_DATA) == 0x10 );
C_ASSERT( offsetof(DO_DEVICE_INFO_DETAIL_DATA, Context) == 0x08 );
C_ASSERT( sizeof(DO_DEVINFO_LIST_DETAIL_DATA) == 0x230 );
C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineHandle) == 0x18 );
C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineName) == 0x20 );
C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DATA) == 0x20 );
C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, Reserved) == 0x18 );
C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DETAIL_DATA) == 0x08 );
C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DETAIL_DATA, DevicePath) == 0x04 );
#else
C_ASSERT( sizeof(DO_DEVINFO_DATA) == 0x24 );
C_ASSERT( offsetof(DO_DEVINFO_DATA, Reserved) == 0x1c );
C_ASSERT( offsetof(DO_DEVINFO_DATA, Context) == 0x20 );
C_ASSERT( sizeof(DO_DEVICE_INFO_DETAIL_DATA) == 0x08 );
C_ASSERT( offsetof(DO_DEVICE_INFO_DETAIL_DATA, Context) == 0x04 );
C_ASSERT( sizeof(DO_DEVINFO_LIST_DETAIL_DATA) == 0x226 );
C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineHandle) == 0x14 );
C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineName) == 0x18 );
C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DATA) == 0x1c );
C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, Reserved) == 0x18 );
C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DETAIL_DATA) == 0x06 );
C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DETAIL_DATA, DevicePath) == 0x04 );
#endif
C_ASSERT( sizeof(DO_CHANGE_STATE_PARAMS) == 0x0c );

#define DEVOBJ_LIST_MAGIC 0x444f4c53 /* 'DOLS' */

#define CONFIGFLAG_DISABLED 0x00000001

struct device_info_list;
struct device_element;

struct interface_node
{
    struct list entry;
    struct device_element *owner;
    DWORD class_index;
    DWORD flags;
    WCHAR *symlink;
};

struct device_element
{
    struct list entry;
    struct device_info_list *list;
    DEVINST devinst;
    GUID class_guid;
    DWORD flags;
    ULONG_PTR user_context;
    struct list interfaces;
};

struct device_info_list
{
    struct list active_entry;
    DWORD magic;
    LONG refcount;
    HANDLE handles[2]; /* [0] = destroyed manual-reset event, [1] = reentrant mutex */
    LONG lock_depth;
    BOOL has_class_guid;
    GUID class_guid;
    HMACHINE hmachine;
    WCHAR *machine_name;
    PDEVOBJ_CALLBACK callback;
    void *callback_context;
    struct list elements;
    DWORD element_count;
    DWORD cursor_index;
    struct device_element *cursor_elem;
    GUID *iface_guids;
    DWORD iface_guid_count;
    DWORD iface_guid_cap;
};

static CRITICAL_SECTION active_lists_cs;
static CRITICAL_SECTION_DEBUG active_lists_cs_debug =
{
    0, 0, &active_lists_cs,
    { &active_lists_cs_debug.ProcessLocksList, &active_lists_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": active_lists_cs") }
};
static CRITICAL_SECTION active_lists_cs = { &active_lists_cs_debug, -1, 0, 0, 0, 0 };
static struct list active_lists = LIST_INIT( active_lists );

/* =========================================================================
 * Internal helpers: error mapping, GUID formatting/parsing, locking
 * ========================================================================= */

static DWORD map_cr_to_error( CONFIGRET cr, DWORD default_err, BOOL is_legacy_mode )
{
    switch (cr)
    {
    case CR_SUCCESS:                  return ERROR_SUCCESS;
    case CR_OUT_OF_MEMORY:            return ERROR_NOT_ENOUGH_MEMORY;
    case CR_INVALID_POINTER:          return ERROR_INVALID_USER_BUFFER;
    case CR_INVALID_FLAG:             return ERROR_INVALID_FLAGS;
    case CR_INVALID_DEVNODE:
    case CR_NO_SUCH_DEVNODE:          return ERROR_NO_SUCH_DEVINST;
    case CR_ALREADY_SUCH_DEVNODE:     return ERROR_DEVINST_ALREADY_EXISTS;
    case CR_BUFFER_SMALL:             return ERROR_INSUFFICIENT_BUFFER;
    case CR_REGISTRY_ERROR:           return ERROR_PNP_REGISTRY_ERROR;
    case CR_INVALID_DEVICE_ID:        return ERROR_INVALID_DEVINST_NAME;
    case CR_NO_SUCH_VALUE:            return is_legacy_mode ? default_err : ERROR_NOT_FOUND;
    case CR_NOT_DISABLEABLE:          return ERROR_NOT_DISABLEABLE;
    case CR_NO_SUCH_REGISTRY_KEY:     return ERROR_KEY_DOES_NOT_EXIST;
    case CR_INVALID_MACHINENAME:      return ERROR_INVALID_MACHINENAME;
    case CR_REMOTE_COMM_FAILURE:      return ERROR_REMOTE_COMM_FAILURE;
    case CR_MACHINE_UNAVAILABLE:      return ERROR_MACHINE_UNAVAILABLE;
    case CR_NO_CM_SERVICES:           return ERROR_NO_CONFIGMGR_SERVICES;
    case CR_ACCESS_DENIED:            return ERROR_ACCESS_DENIED;
    case CR_CALL_NOT_IMPLEMENTED:     return ERROR_CALL_NOT_IMPLEMENTED;
    case CR_INVALID_PROPERTY:         return ERROR_INVALID_REG_PROPERTY;
    case CR_DEVICE_INTERFACE_ACTIVE:  return ERROR_DEVICE_INTERFACE_ACTIVE;
    case CR_NO_SUCH_DEVICE_INTERFACE: return ERROR_NO_SUCH_DEVICE_INTERFACE;
    case CR_INVALID_REFERENCE_STRING: return ERROR_INVALID_REFERENCE_STRING;
    default:                          return default_err;
    }
}

static DWORD map_class_cr( CONFIGRET cr, DWORD default_err, BOOL is_interface, BOOL is_legacy_mode )
{
    if (cr == CR_NO_SUCH_REGISTRY_KEY)
        return is_interface ? ERROR_NO_SUCH_INTERFACE_CLASS : ERROR_INVALID_CLASS;
    return map_cr_to_error( cr, default_err, is_legacy_mode );
}

static void format_guid_str( const GUID *guid, WCHAR *buf )
{
    swprintf( buf, 39, L"{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
              guid->Data1, guid->Data2, guid->Data3,
              guid->Data4[0], guid->Data4[1], guid->Data4[2], guid->Data4[3],
              guid->Data4[4], guid->Data4[5], guid->Data4[6], guid->Data4[7] );
}

static int hex_digit( WCHAR ch )
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static BOOL parse_hex_u32( const WCHAR *s, int digits, ULONG *out )
{
    ULONG val = 0;
    int i, d;

    for (i = 0; i < digits; i++)
    {
        if ((d = hex_digit( s[i] )) < 0) return FALSE;
        val = (val << 4) | (ULONG)d;
    }
    *out = val;
    return TRUE;
}

static BOOL parse_guid_str( const WCHAR *s, GUID *guid )
{
    ULONG v1, v2, v3, b;
    int i;

    if (!s || wcslen( s ) != 38) return FALSE;
    if (s[0] != '{' || s[9] != '-' || s[14] != '-' || s[19] != '-' || s[24] != '-' || s[37] != '}')
        return FALSE;
    if (!parse_hex_u32( s + 1, 8, &v1 )) return FALSE;
    if (!parse_hex_u32( s + 10, 4, &v2 )) return FALSE;
    if (!parse_hex_u32( s + 15, 4, &v3 )) return FALSE;
    guid->Data1 = v1;
    guid->Data2 = (WORD)v2;
    guid->Data3 = (WORD)v3;
    if (!parse_hex_u32( s + 20, 2, &b )) return FALSE;
    guid->Data4[0] = (BYTE)b;
    if (!parse_hex_u32( s + 22, 2, &b )) return FALSE;
    guid->Data4[1] = (BYTE)b;
    for (i = 0; i < 6; i++)
    {
        if (!parse_hex_u32( s + 25 + i * 2, 2, &b )) return FALSE;
        guid->Data4[2 + i] = (BYTE)b;
    }
    return TRUE;
}

static DWORD map_spcrp_to_cm( DWORD spcrp )
{
    switch (spcrp)
    {
    case SPCRP_UPPERFILTERS:    return CM_CRP_UPPERFILTERS;
    case SPCRP_LOWERFILTERS:    return CM_CRP_LOWERFILTERS;
    case SPCRP_SECURITY:        return CM_CRP_SECURITY;
    case SPCRP_SECURITY_SDS:    return CM_CRP_SECURITY_SDS;
    case SPCRP_DEVTYPE:         return CM_CRP_DEVTYPE;
    case SPCRP_EXCLUSIVE:       return CM_CRP_EXCLUSIVE;
    case SPCRP_CHARACTERISTICS: return CM_CRP_CHARACTERISTICS;
    default:                    return 0;
    }
}

static DWORD connect_optional_machine( const WCHAR *machine_name, HMACHINE *out_machine )
{
    CONFIGRET cr;

    *out_machine = NULL;
    if (!machine_name || !machine_name[0]) return ERROR_SUCCESS;
    cr = CM_Connect_MachineW( machine_name, out_machine );
    return map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
}

static void release_list_ref( struct device_info_list *list )
{
    BOOL destroy = FALSE;

    EnterCriticalSection( &active_lists_cs );
    if (--list->refcount == 0) destroy = TRUE;
    LeaveCriticalSection( &active_lists_cs );

    if (destroy)
    {
        if (list->hmachine) CM_Disconnect_Machine( list->hmachine );
        if (list->handles[0]) CloseHandle( list->handles[0] );
        if (list->handles[1]) CloseHandle( list->handles[1] );
        free( list->machine_name );
        free( list->iface_guids );
        free( list );
    }
}

static struct device_info_list *lock_list( HDEVINFO handle )
{
    struct device_info_list *entry, *list = NULL;
    DWORD wait_res;

    if (!handle || handle == INVALID_HANDLE_VALUE) return NULL;

    EnterCriticalSection( &active_lists_cs );
    LIST_FOR_EACH_ENTRY( entry, &active_lists, struct device_info_list, active_entry )
    {
        if ((HDEVINFO)entry == handle && entry->magic == DEVOBJ_LIST_MAGIC)
        {
            list = entry;
            list->refcount++;
            break;
        }
    }
    LeaveCriticalSection( &active_lists_cs );

    if (!list) return NULL;

    wait_res = WaitForMultipleObjectsEx( 2, list->handles, FALSE, INFINITE, FALSE );
    if (wait_res != WAIT_OBJECT_0 + 1)
    {
        release_list_ref( list );
        return NULL;
    }

    list->lock_depth++;
    return list;
}

static void unlock_list( struct device_info_list *list )
{
    list->lock_depth--;
    ReleaseMutex( list->handles[1] );
    release_list_ref( list );
}

static void fill_devinfo_data( const struct device_element *elem, DO_DEVINFO_DATA *data )
{
    memset( data, 0, sizeof(*data) );
    data->cbSize = sizeof(*data);
    data->ClassGuid = elem->class_guid;
    data->DevInst = elem->devinst;
    data->Flags = elem->flags;
    data->Reserved = (ULONG_PTR)elem;
    data->Context = elem->user_context;
}

static void fill_interface_data( const struct device_info_list *list, const struct interface_node *node,
                                 DO_DEVICE_INTERFACE_DATA *data )
{
    memset( data, 0, sizeof(*data) );
    data->cbSize = sizeof(*data);
    data->InterfaceClassGuid = list->iface_guids[node->class_index];
    data->Flags = node->flags;
    data->Reserved = (ULONG_PTR)node;
}

static struct device_element *find_device_element( struct device_info_list *list, const DO_DEVINFO_DATA *data )
{
    struct device_element *elem;

    if (!data || data->cbSize != sizeof(*data) || !data->Reserved) return NULL;
    LIST_FOR_EACH_ENTRY( elem, &list->elements, struct device_element, entry )
    {
        if ((ULONG_PTR)elem == data->Reserved) return elem;
    }
    return NULL;
}

static struct device_element *find_device_by_devinst( struct device_info_list *list, DEVINST devinst )
{
    struct device_element *elem;

    if (!devinst) return NULL;
    LIST_FOR_EACH_ENTRY( elem, &list->elements, struct device_element, entry )
    {
        if (elem->devinst == devinst) return elem;
    }
    return NULL;
}

static struct interface_node *find_interface_node( struct device_info_list *list,
                                                   const DO_DEVICE_INTERFACE_DATA *data,
                                                   struct device_element **out_elem )
{
    struct device_element *elem;
    struct interface_node *node;

    if (!data || data->cbSize != sizeof(*data) || !data->Reserved) return NULL;
    LIST_FOR_EACH_ENTRY( elem, &list->elements, struct device_element, entry )
    {
        LIST_FOR_EACH_ENTRY( node, &elem->interfaces, struct interface_node, entry )
        {
            if ((ULONG_PTR)node == data->Reserved)
            {
                if (node->class_index >= list->iface_guid_count ||
                    !IsEqualGUID( &list->iface_guids[node->class_index], &data->InterfaceClassGuid ))
                    return NULL;
                if (out_elem) *out_elem = elem;
                return node;
            }
        }
    }
    return NULL;
}

static BOOL get_or_add_iface_class_index( struct device_info_list *list, const GUID *guid, DWORD *out_index )
{
    DWORD i;

    for (i = 0; i < list->iface_guid_count; i++)
    {
        if (IsEqualGUID( &list->iface_guids[i], guid ))
        {
            *out_index = i;
            return TRUE;
        }
    }

    if (list->iface_guid_count == list->iface_guid_cap)
    {
        DWORD new_cap = list->iface_guid_cap ? list->iface_guid_cap * 2 : 8;
        GUID *new_arr = realloc( list->iface_guids, new_cap * sizeof(*new_arr) );
        if (!new_arr) return FALSE;
        list->iface_guids = new_arr;
        list->iface_guid_cap = new_cap;
    }

    list->iface_guids[list->iface_guid_count] = *guid;
    *out_index = list->iface_guid_count++;
    return TRUE;
}

static BOOL find_iface_class_index( const struct device_info_list *list, const GUID *guid, DWORD *out_index )
{
    DWORD i;

    for (i = 0; i < list->iface_guid_count; i++)
    {
        if (IsEqualGUID( &list->iface_guids[i], guid ))
        {
            *out_index = i;
            return TRUE;
        }
    }
    return FALSE;
}

static struct device_element *append_device_element( struct device_info_list *list, DEVINST devinst,
                                                     const GUID *class_guid, DWORD flags )
{
    struct device_element *elem;

    if (!(elem = calloc( 1, sizeof(*elem) ))) return NULL;
    elem->list = list;
    elem->devinst = devinst;
    if (class_guid) elem->class_guid = *class_guid;
    elem->flags = flags;
    list_init( &elem->interfaces );
    list_add_tail( &list->elements, &elem->entry );
    list->element_count++;
    return elem;
}

static void free_element_interfaces( struct device_element *elem )
{
    struct interface_node *node, *next;

    LIST_FOR_EACH_ENTRY_SAFE( node, next, &elem->interfaces, struct interface_node, entry )
    {
        list_remove( &node->entry );
        free( node->symlink );
        free( node );
    }
}

static void remove_and_free_element( struct device_info_list *list, struct device_element *elem, BOOL fire_callback )
{
    DO_DEVINFO_DATA data;

    list_remove( &elem->entry );
    list->element_count--;
    list->cursor_elem = NULL;
    list->cursor_index = 0;

    if (elem->devinst && !(elem->flags & DODF_REGISTERED))
        CM_Uninstall_DevNode_Ex( elem->devinst, 0, list->hmachine );

    if (fire_callback && list->callback)
    {
        fill_devinfo_data( elem, &data );
        list->callback( DO_CALLBACK_REASON_DELETE, (HDEVINFO)list, &data, list->callback_context );
    }

    free_element_interfaces( elem );
    free( elem );
}

static void notify_element_updated( struct device_info_list *list, struct device_element *elem, DO_DEVINFO_DATA *caller_data )
{
    DO_DEVINFO_DATA cb_data;

    if (caller_data)
    {
        caller_data->ClassGuid = elem->class_guid;
        caller_data->DevInst = elem->devinst;
        caller_data->Flags = elem->flags;
        caller_data->Context = elem->user_context;
    }

    if (list->callback)
    {
        fill_devinfo_data( elem, &cb_data );
        if (list->callback( DO_CALLBACK_REASON_UPDATE, (HDEVINFO)list, &cb_data, list->callback_context ) == ERROR_SUCCESS)
        {
            elem->user_context = cb_data.Context;
            if (caller_data) caller_data->Context = elem->user_context;
        }
    }
}

static struct interface_node *find_or_add_interface_node( struct device_info_list *list,
                                                          struct device_element *elem,
                                                          const GUID *iface_class,
                                                          const WCHAR *symlink,
                                                          DWORD flags,
                                                          BOOL allow_add )
{
    struct interface_node *node;
    DWORD class_index;

    if (!find_iface_class_index( list, iface_class, &class_index ))
    {
        if (!allow_add) return NULL;
        if (!get_or_add_iface_class_index( list, iface_class, &class_index )) return NULL;
    }

    LIST_FOR_EACH_ENTRY( node, &elem->interfaces, struct interface_node, entry )
    {
        if (node->class_index == class_index && !wcsicmp( node->symlink, symlink ))
        {
            node->flags = flags;
            return node;
        }
    }

    if (!allow_add) return NULL;

    if (!(node = calloc( 1, sizeof(*node) ))) return NULL;
    if (!(node->symlink = wcsdup( symlink )))
    {
        free( node );
        return NULL;
    }
    node->owner = elem;
    node->class_index = class_index;
    node->flags = flags;
    list_add_tail( &elem->interfaces, &node->entry );
    return node;
}

static GUID query_devinst_class_guid( DEVINST devinst, HMACHINE hmachine )
{
    GUID guid = {0};
    DEVPROPTYPE type = 0;
    ULONG size = sizeof(guid);

    if (CM_Get_DevNode_Property_ExW( devinst, &DEVPKEY_Device_ClassGuid, &type, (BYTE *)&guid, &size, 0, hmachine ) != CR_SUCCESS ||
        type != DEVPROP_TYPE_GUID || size != sizeof(guid))
    {
        memset( &guid, 0, sizeof(guid) );
    }
    return guid;
}

static WCHAR *query_default_interface_for_class( const GUID *iface_class, HMACHINE hmachine )
{
    DEVPROPTYPE type = 0;
    ULONG size = 0;
    WCHAR *buf;
    CONFIGRET cr;

    cr = CM_Get_Class_Property_ExW( iface_class, &DEVPKEY_DeviceInterfaceClass_DefaultInterface,
                                    &type, NULL, &size, CM_CLASS_PROPERTY_INTERFACE, hmachine );
    if (cr != CR_BUFFER_SMALL || type != DEVPROP_TYPE_STRING || !size) return NULL;
    if (!(buf = calloc( 1, size + sizeof(WCHAR) ))) return NULL;
    cr = CM_Get_Class_Property_ExW( iface_class, &DEVPKEY_DeviceInterfaceClass_DefaultInterface,
                                    &type, (BYTE *)buf, &size, CM_CLASS_PROPERTY_INTERFACE, hmachine );
    if (cr != CR_SUCCESS || type != DEVPROP_TYPE_STRING)
    {
        free( buf );
        return NULL;
    }
    return buf;
}

static DWORD query_interface_flags( const WCHAR *symlink, const GUID *iface_class,
                                    const WCHAR *cached_default, HMACHINE hmachine )
{
    DWORD flags = 0;
    DEVPROPTYPE type = 0;
    DEVPROP_BOOLEAN enabled = DEVPROP_FALSE;
    ULONG size = sizeof(enabled);
    WCHAR *def_iface = NULL;
    const WCHAR *def_cmp = cached_default;

    if (CM_Get_Device_Interface_Property_ExW( symlink, &DEVPKEY_DeviceInterface_Enabled, &type,
                                              (BYTE *)&enabled, &size, 0, hmachine ) == CR_SUCCESS &&
        type == DEVPROP_TYPE_BOOLEAN && enabled == DEVPROP_TRUE)
    {
        flags |= DOINT_ACTIVE;
    }

    if (!def_cmp && iface_class)
    {
        def_iface = query_default_interface_for_class( iface_class, hmachine );
        def_cmp = def_iface;
    }
    if (def_cmp && !wcsicmp( symlink, def_cmp ))
        flags |= DOINT_DEFAULT;

    free( def_iface );
    return flags;
}

static DWORD fetch_device_id_list( const WCHAR *filter, ULONG flags, HMACHINE hmachine, WCHAR **out_list )
{
    ULONG len = 0;
    WCHAR *buf = NULL;
    CONFIGRET cr;

    *out_list = NULL;
    for (;;)
    {
        cr = CM_Get_Device_ID_List_Size_ExW( &len, filter, flags, hmachine );
        if (cr == CR_NO_SUCH_VALUE)
        {
            if (!(buf = calloc( 2, sizeof(WCHAR) ))) return ERROR_NOT_ENOUGH_MEMORY;
            *out_list = buf;
            return ERROR_SUCCESS;
        }
        if (cr != CR_SUCCESS) return map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        if (len < 2) len = 2;
        if (!(buf = calloc( len, sizeof(WCHAR) ))) return ERROR_NOT_ENOUGH_MEMORY;
        cr = CM_Get_Device_ID_List_ExW( filter, buf, len, flags, hmachine );
        if (cr == CR_SUCCESS)
        {
            *out_list = buf;
            return ERROR_SUCCESS;
        }
        free( buf );
        buf = NULL;
        if (cr == CR_NO_SUCH_VALUE)
        {
            if (!(buf = calloc( 2, sizeof(WCHAR) ))) return ERROR_NOT_ENOUGH_MEMORY;
            *out_list = buf;
            return ERROR_SUCCESS;
        }
        if (cr != CR_BUFFER_SMALL) return map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
    }
}

static DWORD fetch_device_interface_list( const GUID *class_guid, const WCHAR *device_id,
                                          ULONG flags, HMACHINE hmachine, WCHAR **out_list )
{
    ULONG len = 0;
    WCHAR *buf = NULL;
    CONFIGRET cr;
    GUID g = *class_guid;

    *out_list = NULL;
    for (;;)
    {
        cr = CM_Get_Device_Interface_List_Size_ExW( &len, &g, (DEVINSTID_W)device_id, flags, hmachine );
        if (cr == CR_NO_SUCH_VALUE || cr == CR_NO_SUCH_REGISTRY_KEY)
        {
            if (!(buf = calloc( 2, sizeof(WCHAR) ))) return ERROR_NOT_ENOUGH_MEMORY;
            *out_list = buf;
            return ERROR_SUCCESS;
        }
        if (cr != CR_SUCCESS) return map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        if (len < 2) len = 2;
        if (!(buf = calloc( len, sizeof(WCHAR) ))) return ERROR_NOT_ENOUGH_MEMORY;
        cr = CM_Get_Device_Interface_List_ExW( &g, (DEVINSTID_W)device_id, buf, len, flags, hmachine );
        if (cr == CR_SUCCESS)
        {
            *out_list = buf;
            return ERROR_SUCCESS;
        }
        free( buf );
        buf = NULL;
        if (cr != CR_BUFFER_SMALL) return map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
    }
}

static BOOL get_bool_class_prop( const GUID *class_guid, const DEVPROPKEY *key, HMACHINE hmachine )
{
    DEVPROPTYPE type = 0;
    DEVPROP_BOOLEAN val = DEVPROP_FALSE;
    ULONG size = sizeof(val);

    if (CM_Get_Class_Property_ExW( class_guid, key, &type, (BYTE *)&val, &size,
                                   CM_CLASS_PROPERTY_INSTALLER, hmachine ) == CR_SUCCESS &&
        type == DEVPROP_TYPE_BOOLEAN && val == DEVPROP_TRUE)
        return TRUE;
    return FALSE;
}

/* =========================================================================
 * Group A: Device Info List Lifecycle & Metadata (Exports 1..6)
 * ========================================================================= */

/***********************************************************************
 *           DevObjCreateDeviceInfoList (devobj.@)
 */
HDEVINFO WINAPI DevObjCreateDeviceInfoList( const GUID *class_guid, PCWSTR machine_name,
                                            PDEVOBJ_CALLBACK callback, PVOID callback_context,
                                            PVOID reserved )
{
    struct device_info_list *list;
    DWORD err;

    TRACE( "class %s, machine %s, cb %p, ctx %p, reserved %p\n",
           debugstr_guid(class_guid), debugstr_w(machine_name), callback, callback_context, reserved );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    if (!(list = calloc( 1, sizeof(*list) )))
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return INVALID_HANDLE_VALUE;
    }

    list->handles[0] = CreateEventW( NULL, TRUE, FALSE, NULL );
    list->handles[1] = CreateMutexW( NULL, FALSE, NULL );
    if (!list->handles[0] || !list->handles[1])
    {
        if (list->handles[0]) CloseHandle( list->handles[0] );
        if (list->handles[1]) CloseHandle( list->handles[1] );
        free( list );
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return INVALID_HANDLE_VALUE;
    }

    if (machine_name && machine_name[0])
    {
        CONFIGRET cr = CM_Connect_MachineW( machine_name, &list->hmachine );
        if (cr != CR_SUCCESS)
        {
            err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
            CloseHandle( list->handles[0] );
            CloseHandle( list->handles[1] );
            free( list );
            SetLastError( err );
            return INVALID_HANDLE_VALUE;
        }
        if (!(list->machine_name = wcsdup( machine_name )))
        {
            CM_Disconnect_Machine( list->hmachine );
            CloseHandle( list->handles[0] );
            CloseHandle( list->handles[1] );
            free( list );
            SetLastError( ERROR_NOT_ENOUGH_MEMORY );
            return INVALID_HANDLE_VALUE;
        }
    }

    if (class_guid)
    {
        list->has_class_guid = TRUE;
        list->class_guid = *class_guid;
    }
    list->callback = callback;
    list->callback_context = callback_context;
    list->magic = DEVOBJ_LIST_MAGIC;
    list->refcount = 1;
    list_init( &list->elements );

    EnterCriticalSection( &active_lists_cs );
    list_add_tail( &active_lists, &list->active_entry );
    LeaveCriticalSection( &active_lists_cs );

    SetLastError( ERROR_SUCCESS );
    return (HDEVINFO)list;
}

/***********************************************************************
 *           DevObjCreateClassDeviceInfoList (devobj.@)
 */
HDEVINFO WINAPI DevObjCreateClassDeviceInfoList( const GUID *class_guid, PCWSTR enumerator, DWORD flags,
                                                 HDEVINFO device_info_list, PCWSTR machine_name )
{
    HDEVINFO list;
    BOOL created = FALSE;

    TRACE( "class %s, enum %s, flags %#lx, list %p, machine %s\n",
           debugstr_guid(class_guid), debugstr_w(enumerator), flags, device_info_list, debugstr_w(machine_name) );

    if (device_info_list && device_info_list != INVALID_HANDLE_VALUE)
    {
        list = device_info_list;
    }
    else
    {
        const GUID *assoc_class = (flags & (DIGCF_ALLCLASSES | DIGCF_DEVICEINTERFACE)) ? NULL : class_guid;
        list = DevObjCreateDeviceInfoList( assoc_class, machine_name, NULL, NULL, NULL );
        if (list == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;
        created = TRUE;
    }

    if (!DevObjGetClassDevs( list, class_guid, enumerator, flags, machine_name, NULL ))
    {
        DWORD err = GetLastError();
        if (created) DevObjDestroyDeviceInfoList( list );
        SetLastError( err );
        return INVALID_HANDLE_VALUE;
    }

    SetLastError( ERROR_SUCCESS );
    return list;
}

struct staged_dev
{
    DEVINST devinst;
    GUID class_guid;
    DWORD flags;
};

struct staged_iface
{
    DEVINST devinst;
    GUID dev_class_guid;
    DWORD dev_flags;
    GUID iface_class_guid;
    WCHAR *symlink;
    DWORD iface_flags;
};

static BOOL stage_dev( struct staged_dev **arr, DWORD *count, DWORD *cap,
                       DEVINST devinst, const GUID *class_guid, DWORD flags )
{
    DWORD i;
    for (i = 0; i < *count; i++)
        if ((*arr)[i].devinst == devinst) return TRUE;
    if (*count == *cap)
    {
        DWORD new_cap = *cap ? *cap * 2 : 16;
        struct staged_dev *n = realloc( *arr, new_cap * sizeof(*n) );
        if (!n) return FALSE;
        *arr = n;
        *cap = new_cap;
    }
    (*arr)[*count].devinst = devinst;
    (*arr)[*count].class_guid = *class_guid;
    (*arr)[*count].flags = flags;
    (*count)++;
    return TRUE;
}

static BOOL stage_iface( struct staged_iface **arr, DWORD *count, DWORD *cap,
                         DEVINST devinst, const GUID *dev_class_guid, DWORD dev_flags,
                         const GUID *iface_class_guid, const WCHAR *symlink, DWORD iface_flags )
{
    WCHAR *copy;

    if (*count == *cap)
    {
        DWORD new_cap = *cap ? *cap * 2 : 16;
        struct staged_iface *n = realloc( *arr, new_cap * sizeof(*n) );
        if (!n) return FALSE;
        *arr = n;
        *cap = new_cap;
    }
    if (!(copy = wcsdup( symlink ))) return FALSE;
    (*arr)[*count].devinst = devinst;
    (*arr)[*count].dev_class_guid = *dev_class_guid;
    (*arr)[*count].dev_flags = dev_flags;
    (*arr)[*count].iface_class_guid = *iface_class_guid;
    (*arr)[*count].symlink = copy;
    (*arr)[*count].iface_flags = iface_flags;
    (*count)++;
    return TRUE;
}

/***********************************************************************
 *           DevObjGetClassDevs (devobj.@)
 */
BOOL WINAPI DevObjGetClassDevs( HDEVINFO device_info_list, const GUID *class_guid, PCWSTR enumerator,
                                DWORD flags, PCWSTR machine_name, PVOID reserved )
{
    struct device_info_list *list;
    const WCHAR *eff_machine;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, class %s, enum %s, flags %#lx, machine %s, reserved %p\n",
           device_info_list, debugstr_guid(class_guid), debugstr_w(enumerator), flags,
           debugstr_w(machine_name), reserved );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (!(flags & DIGCF_ALLCLASSES) && !class_guid)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if ((flags & (DIGCF_DEVICEINTERFACE | DIGCF_DEFAULT)) == DIGCF_DEFAULT)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (!device_info_list || device_info_list == INVALID_HANDLE_VALUE)
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    eff_machine = (machine_name && machine_name[0]) ? machine_name : NULL;
    if ((list->machine_name == NULL) != (eff_machine == NULL) ||
        (eff_machine && wcsicmp( eff_machine, list->machine_name )))
    {
        unlock_list( list );
        SetLastError( ERROR_BAD_ARGUMENTS );
        return FALSE;
    }

    if (!(flags & DIGCF_DEVICEINTERFACE))
    {
        const GUID *eff_class = (flags & DIGCF_ALLCLASSES) ? NULL : class_guid;
        WCHAR class_buf[39];
        const WCHAR *cm_filter = NULL;
        ULONG cm_flags = 0;
        WCHAR *id_list = NULL, *p;
        struct staged_dev *staged = NULL;
        DWORD staged_count = 0, staged_cap = 0, i;

        if (list->has_class_guid && eff_class && !IsEqualGUID( &list->class_guid, eff_class ))
        {
            unlock_list( list );
            SetLastError( ERROR_CLASS_MISMATCH );
            return FALSE;
        }
        if (!eff_class && list->has_class_guid && !(flags & DIGCF_ALLCLASSES))
            eff_class = &list->class_guid;

        if (flags & DIGCF_PRESENT) cm_flags |= CM_GETIDLIST_FILTER_PRESENT;
        if (enumerator && enumerator[0])
        {
            cm_filter = enumerator;
            cm_flags |= CM_GETIDLIST_FILTER_ENUMERATOR;
        }
        else if (eff_class)
        {
            format_guid_str( eff_class, class_buf );
            cm_filter = class_buf;
            cm_flags |= CM_GETIDLIST_FILTER_CLASS;
        }

        err = fetch_device_id_list( cm_filter, cm_flags, list->hmachine, &id_list );
        if (!err && id_list)
        {
            for (p = id_list; *p; p += wcslen( p ) + 1)
            {
                DEVINST devinst = 0;
                DWORD dev_flags = DODF_REGISTERED;
                GUID dev_class;
                CONFIGRET cr;

                cr = CM_Locate_DevNode_ExW( &devinst, p, CM_LOCATE_DEVNODE_NORMAL, list->hmachine );
                if (cr != CR_SUCCESS)
                {
                    if (flags & DIGCF_PRESENT) continue;
                    cr = CM_Locate_DevNode_ExW( &devinst, p, CM_LOCATE_DEVNODE_PHANTOM, list->hmachine );
                    if (cr != CR_SUCCESS) continue;
                    dev_flags |= DODF_PHANTOM;
                }

                dev_class = query_devinst_class_guid( devinst, list->hmachine );
                if (eff_class && !IsEqualGUID( &dev_class, eff_class )) continue;

                if (!stage_dev( &staged, &staged_count, &staged_cap, devinst, &dev_class, dev_flags ))
                {
                    err = ERROR_NOT_ENOUGH_MEMORY;
                    break;
                }
            }
        }

        if (!err)
        {
            for (i = 0; i < staged_count; i++)
            {
                if (!find_device_by_devinst( list, staged[i].devinst ))
                {
                    if (!append_device_element( list, staged[i].devinst, &staged[i].class_guid, staged[i].flags ))
                    {
                        err = ERROR_NOT_ENOUGH_MEMORY;
                        break;
                    }
                }
            }
        }

        free( staged );
        free( id_list );
    }
    else
    {
        GUID *classes = NULL;
        DWORD class_count = 0, class_cap = 0, c, i;
        struct staged_iface *staged = NULL;
        DWORD staged_count = 0, staged_cap = 0;
        ULONG cm_iface_flags = (flags & DIGCF_PRESENT) ? CM_GET_DEVICE_INTERFACE_LIST_PRESENT
                                                       : CM_GET_DEVICE_INTERFACE_LIST_ALL_DEVICES;

        if (flags & DIGCF_ALLCLASSES)
        {
            ULONG idx = 0;
            GUID g;
            while (CM_Enumerate_Classes_Ex( idx++, &g, CM_ENUMERATE_CLASSES_INTERFACE, list->hmachine ) == CR_SUCCESS)
            {
                if (class_count == class_cap)
                {
                    DWORD new_cap = class_cap ? class_cap * 2 : 16;
                    GUID *n = realloc( classes, new_cap * sizeof(*n) );
                    if (!n) { err = ERROR_NOT_ENOUGH_MEMORY; break; }
                    classes = n;
                    class_cap = new_cap;
                }
                classes[class_count++] = g;
            }
        }
        else
        {
            if (!(classes = malloc( sizeof(*classes) ))) err = ERROR_NOT_ENOUGH_MEMORY;
            else { classes[0] = *class_guid; class_count = 1; }
        }

        for (c = 0; !err && c < class_count; c++)
        {
            WCHAR *if_list = NULL, *p, *def_iface;
            DWORD found_default_in_class = 0;

            err = fetch_device_interface_list( &classes[c], (enumerator && enumerator[0]) ? enumerator : NULL,
                                               cm_iface_flags, list->hmachine, &if_list );
            if (err) break;

            def_iface = query_default_interface_for_class( &classes[c], list->hmachine );

            for (p = if_list; *p; p += wcslen( p ) + 1)
            {
                WCHAR inst_id[MAX_DEVICE_ID_LEN];
                DEVPROPTYPE type = 0;
                ULONG size = sizeof(inst_id);
                DEVINST devinst = 0;
                DWORD dev_flags = DODF_REGISTERED;
                DWORD if_flags;
                GUID dev_class;
                CONFIGRET cr;

                if (CM_Get_Device_Interface_Property_ExW( p, &DEVPKEY_Device_InstanceId, &type,
                                                          (BYTE *)inst_id, &size, 0, list->hmachine ) != CR_SUCCESS ||
                    type != DEVPROP_TYPE_STRING)
                    continue;

                if_flags = query_interface_flags( p, &classes[c], def_iface, list->hmachine );
                if (flags & DIGCF_PRESENT) if_flags |= DOINT_ACTIVE;

                if (flags & DIGCF_DEFAULT)
                {
                    if (!(if_flags & DOINT_DEFAULT)) continue;
                    if ((flags & DIGCF_PRESENT) && !(if_flags & DOINT_ACTIVE)) continue;
                    found_default_in_class = 1;
                }

                cr = CM_Locate_DevNode_ExW( &devinst, inst_id, CM_LOCATE_DEVNODE_NORMAL, list->hmachine );
                if (cr != CR_SUCCESS)
                {
                    cr = CM_Locate_DevNode_ExW( &devinst, inst_id, CM_LOCATE_DEVNODE_PHANTOM, list->hmachine );
                    if (cr != CR_SUCCESS) continue;
                    dev_flags |= DODF_PHANTOM;
                }
                dev_class = query_devinst_class_guid( devinst, list->hmachine );

                if (!stage_iface( &staged, &staged_count, &staged_cap, devinst, &dev_class, dev_flags,
                                  &classes[c], p, if_flags ))
                {
                    err = ERROR_NOT_ENOUGH_MEMORY;
                    break;
                }
            }

            free( def_iface );
            free( if_list );

            if (!err && (flags & DIGCF_DEFAULT) && !(flags & DIGCF_ALLCLASSES) && !found_default_in_class)
            {
                err = ERROR_NO_DEFAULT_DEVICE_INTERFACE;
                break;
            }
        }

        if (!err && (flags & DIGCF_DEFAULT) && staged_count == 0)
            err = ERROR_NO_DEFAULT_DEVICE_INTERFACE;

        if (!err)
        {
            for (i = 0; i < staged_count; i++)
            {
                struct device_element *elem = find_device_by_devinst( list, staged[i].devinst );
                if (!elem)
                {
                    elem = append_device_element( list, staged[i].devinst, &staged[i].dev_class_guid, staged[i].dev_flags );
                    if (!elem) { err = ERROR_NOT_ENOUGH_MEMORY; break; }
                }
                if (!find_or_add_interface_node( list, elem, &staged[i].iface_class_guid,
                                                 staged[i].symlink, staged[i].iface_flags, TRUE ))
                {
                    err = ERROR_NOT_ENOUGH_MEMORY;
                    break;
                }
            }
        }

        for (i = 0; i < staged_count; i++) free( staged[i].symlink );
        free( staged );
        free( classes );
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjDestroyDeviceInfoList (devobj.@)
 */
BOOL WINAPI DevObjDestroyDeviceInfoList( HDEVINFO device_info_list )
{
    struct device_info_list *list;

    TRACE( "list %p\n", device_info_list );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (list->lock_depth >= 2)
    {
        unlock_list( list );
        SetLastError( ERROR_DEVINFO_LIST_LOCKED );
        return FALSE;
    }

    /* Tear down elements while list is still locked (lock_depth == 1 so recursive destroy gets LOCKED) */
    while (!list_empty( &list->elements ))
    {
        struct device_element *elem = LIST_ENTRY( list_head( &list->elements ), struct device_element, entry );
        remove_and_free_element( list, elem, TRUE );
    }

    EnterCriticalSection( &active_lists_cs );
    list_remove( &list->active_entry );
    list->magic = 0;
    LeaveCriticalSection( &active_lists_cs );

    SetEvent( list->handles[0] );

    /* Drop lock refcount AND initial creation refcount */
    list->lock_depth--;
    ReleaseMutex( list->handles[1] );
    release_list_ref( list );
    release_list_ref( list );

    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjGetDeviceInfoListClass (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInfoListClass( HDEVINFO device_info_list, LPGUID class_guid )
{
    struct device_info_list *list;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, class_guid %p\n", device_info_list, class_guid );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!class_guid)
        err = ERROR_INVALID_PARAMETER;
    else if (!list->has_class_guid)
        err = ERROR_NO_ASSOCIATED_CLASS;
    else
        *class_guid = list->class_guid;

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetDeviceInfoListDetail (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInfoListDetail( HDEVINFO device_info_list, PDO_DEVINFO_LIST_DETAIL_DATA detail_data )
{
    struct device_info_list *list;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, detail %p\n", device_info_list, detail_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!detail_data || detail_data->cbSize != sizeof(*detail_data))
        err = ERROR_INVALID_USER_BUFFER;
    else
    {
        memset( detail_data, 0, sizeof(*detail_data) );
        detail_data->cbSize = sizeof(*detail_data);
        if (list->has_class_guid) detail_data->ClassGuid = list->class_guid;
        detail_data->RemoteMachineHandle = list->hmachine;
        if (list->machine_name)
            lstrcpynW( detail_data->RemoteMachineName, list->machine_name, ARRAY_SIZE(detail_data->RemoteMachineName) );
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/* =========================================================================
 * Group B: Device Info Element Management (Exports 7..15)
 * ========================================================================= */

/***********************************************************************
 *           DevObjCreateDeviceInfo (devobj.@)
 */
BOOL WINAPI DevObjCreateDeviceInfo( HDEVINFO device_info_list, PCWSTR device_name, const GUID *class_guid,
                                    PCWSTR device_description, DWORD creation_flags,
                                    PDO_DEVINFO_DATA device_info_data )
{
    struct device_info_list *list;
    struct device_element *elem;
    DEVINST root = 0, devinst = 0;
    ULONG cm_flags;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, name %s, class %s, desc %s, flags %#lx, data %p\n",
           device_info_list, debugstr_w(device_name), debugstr_guid(class_guid),
           debugstr_w(device_description), creation_flags, device_info_data );

    if (creation_flags & ~DICD_GENERATE_ID)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (!device_name || !class_guid)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (device_info_data && device_info_data->cbSize != sizeof(*device_info_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }
    if (list->has_class_guid && !IsEqualGUID( &list->class_guid, class_guid ))
    {
        unlock_list( list );
        SetLastError( ERROR_CLASS_MISMATCH );
        return FALSE;
    }

    cr = CM_Locate_DevNode_ExW( &root, NULL, CM_LOCATE_DEVNODE_NORMAL, list->hmachine );
    if (cr != CR_SUCCESS)
    {
        err = map_cr_to_error( cr, ERROR_NO_SUCH_DEVINST, TRUE );
        unlock_list( list );
        SetLastError( err );
        return FALSE;
    }

    cm_flags = (creation_flags & DICD_GENERATE_ID)
        ? (CM_CREATE_DEVNODE_PHANTOM | CM_CREATE_DEVNODE_GENERATE_ID)
        : CM_CREATE_DEVNODE_PHANTOM;
    cr = CM_Create_DevNode_ExW( &devinst, (DEVINSTID_W)device_name, root, cm_flags, list->hmachine );
    if (cr != CR_SUCCESS)
    {
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        unlock_list( list );
        SetLastError( err );
        return FALSE;
    }

    if (!(elem = append_device_element( list, devinst, class_guid, DODF_PHANTOM )))
    {
        CM_Uninstall_DevNode_Ex( devinst, 0, list->hmachine );
        unlock_list( list );
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }

    if (device_description)
    {
        CM_Set_DevNode_Property_ExW( devinst, &DEVPKEY_Device_DeviceDesc, DEVPROP_TYPE_STRING,
                                     (const BYTE *)device_description,
                                     (ULONG)((wcslen( device_description ) + 1) * sizeof(WCHAR)),
                                     0, list->hmachine );
    }
    CM_Set_DevNode_Property_ExW( devinst, &DEVPKEY_Device_ClassGuid, DEVPROP_TYPE_GUID,
                                 (const BYTE *)class_guid, sizeof(*class_guid), 0, list->hmachine );

    if (device_info_data) fill_devinfo_data( elem, device_info_data );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjOpenDeviceInfo (devobj.@)
 */
BOOL WINAPI DevObjOpenDeviceInfo( HDEVINFO device_info_list, PCWSTR device_instance_id, DWORD open_flags,
                                  PBOOL already_exists, PDO_DEVINFO_DATA device_info_data )
{
    struct device_info_list *list;
    struct device_element *elem;
    DEVINST devinst = 0;
    DWORD dev_flags = DODF_REGISTERED;
    ULONG locate_flags;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, id %s, flags %#lx, exists %p, data %p\n",
           device_info_list, debugstr_w(device_instance_id), open_flags, already_exists, device_info_data );

    if (open_flags & ~DIOD_CANCEL_REMOVE)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (!device_instance_id)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (device_info_data && device_info_data->cbSize != sizeof(*device_info_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    locate_flags = CM_LOCATE_DEVNODE_NORMAL | ((open_flags & DIOD_CANCEL_REMOVE) ? CM_LOCATE_DEVNODE_CANCELREMOVE : 0);
    cr = CM_Locate_DevNode_ExW( &devinst, (DEVINSTID_W)device_instance_id, locate_flags, list->hmachine );
    if (cr == CR_NO_SUCH_DEVNODE)
    {
        cr = CM_Locate_DevNode_ExW( &devinst, (DEVINSTID_W)device_instance_id, CM_LOCATE_DEVNODE_PHANTOM, list->hmachine );
        if (cr == CR_SUCCESS) dev_flags |= DODF_PHANTOM;
    }
    if (cr != CR_SUCCESS)
    {
        err = map_cr_to_error( cr, ERROR_NO_SUCH_DEVINST, TRUE );
        unlock_list( list );
        SetLastError( err );
        return FALSE;
    }

    elem = find_device_by_devinst( list, devinst );
    if (elem && (elem->flags & DODF_REGISTERED))
    {
        if (already_exists) *already_exists = TRUE;
    }
    else
    {
        GUID dev_class = query_devinst_class_guid( devinst, list->hmachine );
        if (list->has_class_guid && !IsEqualGUID( &list->class_guid, &dev_class ))
        {
            unlock_list( list );
            SetLastError( ERROR_CLASS_MISMATCH );
            return FALSE;
        }
        if (!(elem = append_device_element( list, devinst, &dev_class, dev_flags )))
        {
            unlock_list( list );
            SetLastError( ERROR_NOT_ENOUGH_MEMORY );
            return FALSE;
        }
        if (already_exists) *already_exists = FALSE;
    }

    if (device_info_data) fill_devinfo_data( elem, device_info_data );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjEnumDeviceInfo (devobj.@)
 */
BOOL WINAPI DevObjEnumDeviceInfo( HDEVINFO device_info_list, DWORD member_index, PDO_DEVINFO_DATA device_info_data )
{
    struct device_info_list *list;
    struct device_element *elem = NULL;
    DWORD i;

    TRACE( "list %p, index %lu, data %p\n", device_info_list, member_index, device_info_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!device_info_data || device_info_data->cbSize != sizeof(*device_info_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    if (member_index >= list->element_count)
    {
        unlock_list( list );
        SetLastError( ERROR_NO_MORE_ITEMS );
        return FALSE;
    }

    if (list->cursor_elem && member_index >= list->cursor_index)
    {
        elem = list->cursor_elem;
        for (i = list->cursor_index; i < member_index; i++)
            elem = LIST_ENTRY( elem->entry.next, struct device_element, entry );
    }
    else
    {
        i = 0;
        LIST_FOR_EACH_ENTRY( elem, &list->elements, struct device_element, entry )
        {
            if (i == member_index) break;
            i++;
        }
    }

    list->cursor_elem = elem;
    list->cursor_index = member_index;
    fill_devinfo_data( elem, device_info_data );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjRegisterDeviceInfo (devobj.@)
 */
BOOL WINAPI DevObjRegisterDeviceInfo( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                      DWORD flags, PVOID compare_proc, PVOID compare_context,
                                      PDO_DEVINFO_DATA dup_device_info_data )
{
    struct device_info_list *list;
    struct device_element *elem;
    WCHAR inst_id[MAX_DEVICE_ID_LEN];
    DEVINST parent = 0;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, data %p, flags %#lx, cmp %p, ctx %p, dup %p\n",
           device_info_list, device_info_data, flags, compare_proc, compare_context, dup_device_info_data );

    if (flags & ~SPRDI_FIND_DUPS)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    if (!DevObjGetDeviceInstanceId( device_info_list, device_info_data, inst_id, ARRAY_SIZE(inst_id), NULL ))
        return FALSE;

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (elem->flags & DODF_REGISTERED)
    {
        unlock_list( list );
        SetLastError( ERROR_SUCCESS );
        return TRUE;
    }

    if ((flags & SPRDI_FIND_DUPS) && compare_proc)
    {
        PDO_DETSIG_CMPPROC cmp_fn = (PDO_DETSIG_CMPPROC)compare_proc;
        WCHAR *id_list = NULL, *p;
        err = fetch_device_id_list( NULL, 0, list->hmachine, &id_list );
        if (!err && id_list)
        {
            for (p = id_list; *p; p += wcslen( p ) + 1)
            {
                DO_DEVINFO_DATA cand;
                BOOL existed = FALSE;
                DWORD cmp_res;

                if (!wcsicmp( p, inst_id )) continue;
                cand.cbSize = sizeof(cand);
                if (!DevObjOpenDeviceInfo( device_info_list, p, 0, &existed, &cand )) continue;

                cmp_res = cmp_fn( device_info_list, device_info_data, &cand, compare_context );
                if (cmp_res == ERROR_DUPLICATE_FOUND)
                {
                    if (dup_device_info_data)
                    {
                        if (dup_device_info_data->cbSize != sizeof(*dup_device_info_data))
                        {
                            if (!existed) DevObjDeleteDeviceInfo( device_info_list, &cand );
                            err = ERROR_INVALID_USER_BUFFER;
                        }
                        else
                        {
                            *dup_device_info_data = cand;
                            err = ERROR_DUPLICATE_FOUND;
                        }
                    }
                    else
                    {
                        if (!existed) DevObjDeleteDeviceInfo( device_info_list, &cand );
                        err = ERROR_DUPLICATE_FOUND;
                    }
                    break;
                }
                if (!existed) DevObjDeleteDeviceInfo( device_info_list, &cand );
            }
        }
        free( id_list );
        if (err)
        {
            unlock_list( list );
            SetLastError( err );
            return FALSE;
        }
        /* Re-validate elem in case CompareProc deleted device_info_data */
        if (!(elem = find_device_element( list, device_info_data )))
        {
            unlock_list( list );
            SetLastError( ERROR_INVALID_PARAMETER );
            return FALSE;
        }
    }

    {
        DEVINST new_devinst = 0;

        cr = CM_Get_Parent_Ex( &parent, elem->devinst, 0, list->hmachine );
        if (cr != CR_SUCCESS)
            cr = CM_Locate_DevNode_ExW( &parent, NULL, CM_LOCATE_DEVNODE_NORMAL, list->hmachine );
        if (cr == CR_SUCCESS)
            cr = CM_Create_DevNode_ExW( &new_devinst, inst_id, parent, CM_CREATE_DEVNODE_DO_NOT_INSTALL, list->hmachine );

        if (cr != CR_SUCCESS)
        {
            unlock_list( list );
            SetLastError( ERROR_NO_SUCH_DEVINST );
            return FALSE;
        }
        elem->devinst = new_devinst;
    }

    elem->flags = (elem->flags & ~DODF_PHANTOM) | DODF_REGISTERED;
    device_info_data->DevInst = elem->devinst;
    device_info_data->Flags = elem->flags;

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjDeleteDeviceInfo (devobj.@)
 */
BOOL WINAPI DevObjDeleteDeviceInfo( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data )
{
    struct device_info_list *list;
    struct device_element *elem;

    TRACE( "list %p, data %p\n", device_info_list, device_info_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    remove_and_free_element( list, elem, TRUE );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjGetDeviceInstanceId (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInstanceId( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                       PWSTR device_instance_id, DWORD device_instance_id_size,
                                       PDWORD required_size )
{
    struct device_info_list *list;
    struct device_element *elem;
    ULONG chars = 0, req;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, data %p, buf %p, size %lu, req %p\n",
           device_info_list, device_info_data, device_instance_id, device_instance_id_size, required_size );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    cr = CM_Get_Device_ID_Size_Ex( &chars, elem->devinst, 0, list->hmachine );
    if (cr != CR_SUCCESS)
    {
        err = (cr == CR_INVALID_DEVNODE) ? ERROR_NO_SUCH_DEVINST : ERROR_INVALID_PARAMETER;
        unlock_list( list );
        SetLastError( err );
        return FALSE;
    }

    req = chars + 1;
    if (required_size) *required_size = req;

    if (device_instance_id_size < req)
    {
        err = ERROR_INSUFFICIENT_BUFFER;
    }
    else if (!device_instance_id)
    {
        err = ERROR_INVALID_USER_BUFFER;
    }
    else
    {
        cr = CM_Get_Device_ID_ExW( elem->devinst, device_instance_id, device_instance_id_size, 0, list->hmachine );
        if (cr != CR_SUCCESS)
            err = (cr == CR_INVALID_POINTER) ? ERROR_INVALID_USER_BUFFER : ERROR_INVALID_DATA;
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetDeviceInfoDetail (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInfoDetail( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                       PDO_DEVICE_INFO_DETAIL_DATA detail_data )
{
    struct device_info_list *list;
    struct device_element *elem;

    TRACE( "list %p, data %p, detail %p\n", device_info_list, device_info_data, detail_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!detail_data || detail_data->cbSize != sizeof(*detail_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    detail_data->Context = elem->user_context;

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjSetDeviceInfoDetail (devobj.@)
 */
BOOL WINAPI DevObjSetDeviceInfoDetail( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                       const DO_DEVICE_INFO_DETAIL_DATA *detail_data )
{
    struct device_info_list *list;
    struct device_element *elem;

    TRACE( "list %p, data %p, detail %p\n", device_info_list, device_info_data, detail_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!detail_data || detail_data->cbSize != sizeof(*detail_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    elem->user_context = detail_data->Context;
    device_info_data->Context = elem->user_context;

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjLocateDevice (devobj.@)
 */
BOOL WINAPI DevObjLocateDevice( HDEVINFO device_info_list, PCWSTR device_instance_id,
                                PDO_DEVINFO_DATA device_info_data, DWORD flags )
{
    struct device_info_list *list;
    struct device_element *elem;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, id %s, data %p, flags %#lx\n",
           device_info_list, debugstr_w(device_instance_id), device_info_data, flags );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!(flags & 1))
    {
        cr = CM_Locate_DevNode_ExW( &elem->devinst, (DEVINSTID_W)device_instance_id,
                                    CM_LOCATE_DEVNODE_NORMAL, list->hmachine );
        if (cr != CR_SUCCESS)
        {
            err = ERROR_NOT_FOUND;
            cr = CM_Locate_DevNode_ExW( &elem->devinst, (DEVINSTID_W)device_instance_id,
                                        CM_LOCATE_DEVNODE_PHANTOM, list->hmachine );
            if (cr != CR_SUCCESS) elem->devinst = 0;
            elem->flags |= DODF_PHANTOM;
        }
        else
        {
            elem->flags &= ~DODF_PHANTOM;
        }
    }

    notify_element_updated( list, elem, device_info_data );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/* =========================================================================
 * Group C: Device Interface Management (Exports 16..24)
 * ========================================================================= */

/***********************************************************************
 *           DevObjCreateDeviceInterface (devobj.@)
 */
BOOL WINAPI DevObjCreateDeviceInterface( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                         const GUID *interface_class_guid, PCWSTR reference_string,
                                         DWORD creation_flags, PDO_DEVICE_INTERFACE_DATA device_interface_data )
{
    struct device_info_list *list;
    struct device_element *elem;
    struct interface_node *node;
    WCHAR symlink[MAX_PATH * 2];
    ULONG len = ARRAY_SIZE(symlink);
    GUID g;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS, if_flags;

    TRACE( "list %p, dev %p, class %s, ref %s, flags %#lx, iface %p\n",
           device_info_list, device_info_data, debugstr_guid(interface_class_guid),
           debugstr_w(reference_string), creation_flags, device_interface_data );

    if (creation_flags)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (!interface_class_guid)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (device_interface_data && device_interface_data->cbSize != sizeof(*device_interface_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    g = *interface_class_guid;
    cr = CM_Register_Device_Interface_ExW( elem->devinst, &g, reference_string, symlink, &len, 0, list->hmachine );
    if (cr != CR_SUCCESS)
    {
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        unlock_list( list );
        SetLastError( err );
        return FALSE;
    }

    if_flags = query_interface_flags( symlink, interface_class_guid, NULL, list->hmachine );
    node = find_or_add_interface_node( list, elem, interface_class_guid, symlink, if_flags, TRUE );
    if (!node)
    {
        unlock_list( list );
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }

    if (device_interface_data) fill_interface_data( list, node, device_interface_data );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjOpenDeviceInterface (devobj.@)
 */
BOOL WINAPI DevObjOpenDeviceInterface( HDEVINFO device_info_list, PCWSTR device_path, DWORD open_flags,
                                       PDO_DEVICE_INTERFACE_DATA device_interface_data )
{
    struct device_info_list *list;
    struct device_element *elem;
    struct interface_node *node;
    GUID iface_class = {0}, dev_class;
    WCHAR inst_id[MAX_DEVICE_ID_LEN];
    DEVPROPTYPE type = 0;
    ULONG size;
    DEVINST devinst = 0;
    DWORD dev_flags = DODF_REGISTERED, if_flags;
    BOOL added_elem = FALSE;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, path %s, flags %#lx, iface %p\n",
           device_info_list, debugstr_w(device_path), open_flags, device_interface_data );

    if (!device_path || !device_path[0])
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (open_flags & ~DIODI_NO_ADD)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (device_interface_data && device_interface_data->cbSize != sizeof(*device_interface_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    size = sizeof(iface_class);
    cr = CM_Get_Device_Interface_Property_ExW( device_path, &DEVPKEY_DeviceInterface_ClassGuid,
                                               &type, (BYTE *)&iface_class, &size, 0, list->hmachine );
    if (cr != CR_SUCCESS || type != DEVPROP_TYPE_GUID)
    {
        err = map_cr_to_error( cr, ERROR_NO_SUCH_DEVICE_INTERFACE, FALSE );
        if (err == ERROR_NOT_FOUND) err = ERROR_NO_SUCH_DEVICE_INTERFACE;
        unlock_list( list );
        SetLastError( err );
        return FALSE;
    }

    size = sizeof(inst_id);
    cr = CM_Get_Device_Interface_Property_ExW( device_path, &DEVPKEY_Device_InstanceId,
                                               &type, (BYTE *)inst_id, &size, 0, list->hmachine );
    if (cr != CR_SUCCESS || type != DEVPROP_TYPE_STRING)
    {
        err = map_cr_to_error( cr, ERROR_NO_SUCH_DEVICE_INTERFACE, FALSE );
        if (err == ERROR_NOT_FOUND) err = ERROR_NO_SUCH_DEVICE_INTERFACE;
        unlock_list( list );
        SetLastError( err );
        return FALSE;
    }

    cr = CM_Locate_DevNode_ExW( &devinst, inst_id, CM_LOCATE_DEVNODE_NORMAL, list->hmachine );
    if (cr != CR_SUCCESS)
    {
        cr = CM_Locate_DevNode_ExW( &devinst, inst_id, CM_LOCATE_DEVNODE_PHANTOM, list->hmachine );
        if (cr != CR_SUCCESS)
        {
            unlock_list( list );
            SetLastError( ERROR_NO_SUCH_DEVINST );
            return FALSE;
        }
        dev_flags |= DODF_PHANTOM;
    }

    elem = find_device_by_devinst( list, devinst );
    if (!elem)
    {
        if (open_flags & DIODI_NO_ADD)
        {
            unlock_list( list );
            SetLastError( ERROR_NO_SUCH_DEVICE_INTERFACE );
            return FALSE;
        }
        dev_class = query_devinst_class_guid( devinst, list->hmachine );
        if (!(elem = append_device_element( list, devinst, &dev_class, dev_flags )))
        {
            unlock_list( list );
            SetLastError( ERROR_NOT_ENOUGH_MEMORY );
            return FALSE;
        }
        added_elem = TRUE;
    }

    if_flags = query_interface_flags( device_path, &iface_class, NULL, list->hmachine );
    node = find_or_add_interface_node( list, elem, &iface_class, device_path, if_flags, !(open_flags & DIODI_NO_ADD) );
    if (!node)
    {
        if (added_elem) remove_and_free_element( list, elem, FALSE );
        unlock_list( list );
        SetLastError( (open_flags & DIODI_NO_ADD) ? ERROR_NO_SUCH_DEVICE_INTERFACE : ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }

    if (device_interface_data) fill_interface_data( list, node, device_interface_data );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjEnumDeviceInterfaces (devobj.@)
 */
BOOL WINAPI DevObjEnumDeviceInterfaces( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                        const GUID *interface_class_guid, DWORD member_index,
                                        PDO_DEVICE_INTERFACE_DATA device_interface_data )
{
    struct device_info_list *list;
    struct device_element *elem, *target_elem = NULL;
    struct interface_node *node, *found = NULL;
    DWORD class_index, count = 0;

    TRACE( "list %p, dev %p, class %s, index %lu, iface %p\n",
           device_info_list, device_info_data, debugstr_guid(interface_class_guid),
           member_index, device_interface_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!interface_class_guid)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (device_info_data && !(target_elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!device_interface_data || device_interface_data->cbSize != sizeof(*device_interface_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    if (!find_iface_class_index( list, interface_class_guid, &class_index ))
    {
        unlock_list( list );
        SetLastError( ERROR_NO_MORE_ITEMS );
        return FALSE;
    }

    if (target_elem)
    {
        LIST_FOR_EACH_ENTRY( node, &target_elem->interfaces, struct interface_node, entry )
        {
            if (node->class_index == class_index)
            {
                if (count == member_index) { found = node; break; }
                count++;
            }
        }
    }
    else
    {
        LIST_FOR_EACH_ENTRY( elem, &list->elements, struct device_element, entry )
        {
            LIST_FOR_EACH_ENTRY( node, &elem->interfaces, struct interface_node, entry )
            {
                if (node->class_index == class_index)
                {
                    if (count == member_index) { found = node; break; }
                    count++;
                }
            }
            if (found) break;
        }
    }

    if (!found)
    {
        unlock_list( list );
        SetLastError( ERROR_NO_MORE_ITEMS );
        return FALSE;
    }

    fill_interface_data( list, found, device_interface_data );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjGetDeviceInterfaceDetail (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInterfaceDetail( HDEVINFO device_info_list,
                                            PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                            PDO_DEVICE_INTERFACE_DETAIL_DATA detail_data,
                                            DWORD detail_data_size, PDWORD required_size,
                                            PDO_DEVINFO_DATA device_info_data )
{
    struct device_info_list *list;
    struct device_element *elem = NULL;
    struct interface_node *node;
    DWORD path_bytes, req;

    TRACE( "list %p, iface %p, detail %p, size %lu, req %p, dev %p\n",
           device_info_list, device_interface_data, detail_data, detail_data_size,
           required_size, device_info_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, &elem )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    /* Validate and populate DeviceInfoData BEFORE checking DetailData */
    if (device_info_data)
    {
        if (device_info_data->cbSize != sizeof(*device_info_data))
        {
            unlock_list( list );
            SetLastError( ERROR_INVALID_USER_BUFFER );
            return FALSE;
        }
        fill_devinfo_data( elem, device_info_data );
    }

    if (!detail_data)
    {
        if (detail_data_size != 0)
        {
            unlock_list( list );
            SetLastError( ERROR_INVALID_USER_BUFFER );
            return FALSE;
        }
    }
    else
    {
        if (detail_data_size < 6 || detail_data->cbSize != sizeof(*detail_data))
        {
            unlock_list( list );
            SetLastError( ERROR_INVALID_USER_BUFFER );
            return FALSE;
        }
    }

    path_bytes = (DWORD)((wcslen( node->symlink ) + 1) * sizeof(WCHAR));
    req = (DWORD)offsetof( DO_DEVICE_INTERFACE_DETAIL_DATA, DevicePath ) + path_bytes;
    if (required_size) *required_size = req;

    if (detail_data_size < req)
    {
        unlock_list( list );
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }

    memcpy( detail_data->DevicePath, node->symlink, path_bytes );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjGetDeviceInterfaceAlias (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInterfaceAlias( HDEVINFO device_info_list,
                                           PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                           const GUID *alias_interface_class_guid,
                                           PDO_DEVICE_INTERFACE_DATA alias_device_interface_data )
{
    struct device_info_list *list;
    struct interface_node *node;
    WCHAR *alias_buf = NULL;
    ULONG len = MAX_PATH * 2;
    GUID g;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, iface %p, alias_class %s, out %p\n",
           device_info_list, device_interface_data, debugstr_guid(alias_interface_class_guid),
           alias_device_interface_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )) || !alias_interface_class_guid)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!alias_device_interface_data || alias_device_interface_data->cbSize != sizeof(*alias_device_interface_data))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    g = *alias_interface_class_guid;
    for (;;)
    {
        if (!(alias_buf = malloc( len * sizeof(WCHAR) )))
        {
            err = ERROR_NOT_ENOUGH_MEMORY;
            break;
        }
        cr = CM_Get_Device_Interface_Alias_ExW( node->symlink, &g, alias_buf, &len, 0, list->hmachine );
        if (cr == CR_SUCCESS) break;
        free( alias_buf );
        alias_buf = NULL;
        if (cr != CR_BUFFER_SMALL || !len || len > 0x7fffffff / sizeof(WCHAR))
        {
            err = (cr == CR_BUFFER_SMALL) ? ERROR_NOT_ENOUGH_MEMORY
                                          : map_cr_to_error( cr, ERROR_NO_SUCH_DEVICE_INTERFACE, TRUE );
            break;
        }
    }

    if (!err && alias_buf)
    {
        DO_DEVICE_INTERFACE_DATA tmp;
        tmp.cbSize = sizeof(tmp);
        if (DevObjOpenDeviceInterface( device_info_list, alias_buf, 0, &tmp ))
            *alias_device_interface_data = tmp;
        else
            err = GetLastError();
    }

    free( alias_buf );
    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjSetDeviceInterfaceDefault (devobj.@)
 */
BOOL WINAPI DevObjSetDeviceInterfaceDefault( HDEVINFO device_info_list,
                                             PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                             DWORD flags, PVOID reserved )
{
    struct device_info_list *list;
    struct interface_node *node;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, iface %p, flags %#lx, reserved %p\n",
           device_info_list, device_interface_data, flags, reserved );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (flags)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    node->flags = query_interface_flags( node->symlink, &device_interface_data->InterfaceClassGuid, NULL, list->hmachine );
    if (!(node->flags & DOINT_DEFAULT))
    {
        cr = CM_Set_Class_Property_ExW( &device_interface_data->InterfaceClassGuid,
                                        &DEVPKEY_DeviceInterfaceClass_DefaultInterface,
                                        DEVPROP_TYPE_STRING, (const BYTE *)node->symlink,
                                        (ULONG)((wcslen( node->symlink ) + 1) * sizeof(WCHAR)),
                                        CM_CLASS_PROPERTY_INTERFACE, list->hmachine );
        if (cr != CR_SUCCESS)
            err = map_class_cr( cr, ERROR_INVALID_DATA, TRUE, FALSE );
    }

    if (!err)
    {
        struct device_element *iter_elem;
        struct interface_node *iter_node;

        LIST_FOR_EACH_ENTRY( iter_elem, &list->elements, struct device_element, entry )
        {
            LIST_FOR_EACH_ENTRY( iter_node, &iter_elem->interfaces, struct interface_node, entry )
            {
                if (iter_node->class_index == node->class_index && iter_node != node)
                    iter_node->flags &= ~DOINT_DEFAULT;
            }
        }
        node->flags |= DOINT_DEFAULT;
        device_interface_data->Flags = node->flags;
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjRemoveDeviceInterface (devobj.@)
 */
BOOL WINAPI DevObjRemoveDeviceInterface( HDEVINFO device_info_list, PDO_DEVICE_INTERFACE_DATA device_interface_data )
{
    struct device_info_list *list;
    struct interface_node *node;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, iface %p\n", device_info_list, device_interface_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    cr = CM_Unregister_Device_Interface_ExW( node->symlink, 0, list->hmachine );
    if (cr == CR_SUCCESS || cr == CR_NO_SUCH_DEVICE_INTERFACE)
    {
        node->flags = (node->flags & ~(DOINT_ACTIVE | DOINT_DEFAULT)) | DOINT_REMOVED;
        device_interface_data->Flags = node->flags;
        err = ERROR_SUCCESS;
    }
    else if (cr == CR_DEVICE_INTERFACE_ACTIVE)
    {
        node->flags |= DOINT_ACTIVE;
        device_interface_data->Flags = node->flags;
        err = ERROR_DEVICE_INTERFACE_ACTIVE;
    }
    else
    {
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjDeleteDeviceInterfaceData (devobj.@)
 */
BOOL WINAPI DevObjDeleteDeviceInterfaceData( HDEVINFO device_info_list, PDO_DEVICE_INTERFACE_DATA device_interface_data )
{
    struct device_info_list *list;
    struct interface_node *node;

    TRACE( "list %p, iface %p\n", device_info_list, device_interface_data );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    list_remove( &node->entry );
    free( node->symlink );
    free( node );

    unlock_list( list );
    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjDeleteAllInterfacesForDevice (devobj.@)
 */
BOOL WINAPI DevObjDeleteAllInterfacesForDevice( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data )
{
    struct device_info_list *list;
    struct device_element *elem;
    struct interface_node *node;
    WCHAR inst_id[MAX_DEVICE_ID_LEN];
    ULONG idx = 0;
    GUID g;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, dev %p\n", device_info_list, device_info_data );

    if (!DevObjGetDeviceInstanceId( device_info_list, device_info_data, inst_id, ARRAY_SIZE(inst_id), NULL ))
        return FALSE;

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    while (CM_Enumerate_Classes_Ex( idx++, &g, CM_ENUMERATE_CLASSES_INTERFACE, list->hmachine ) == CR_SUCCESS)
    {
        WCHAR *if_list = NULL, *p;
        if (fetch_device_interface_list( &g, inst_id, CM_GET_DEVICE_INTERFACE_LIST_ALL_DEVICES,
                                         list->hmachine, &if_list ) == ERROR_SUCCESS && if_list)
        {
            for (p = if_list; *p; p += wcslen( p ) + 1)
                CM_Unregister_Device_Interface_ExW( p, 0, list->hmachine );
        }
        free( if_list );
    }

    LIST_FOR_EACH_ENTRY( node, &elem->interfaces, struct interface_node, entry )
        node->flags = (node->flags & ~(DOINT_ACTIVE | DOINT_DEFAULT)) | DOINT_REMOVED;

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/* =========================================================================
 * Group D: Unified & Legacy Registry Property APIs (Exports 25..37)
 * ========================================================================= */

/***********************************************************************
 *           DevObjGetDeviceProperty (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceProperty( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                     const DEVPROPKEY *property_key, DEVPROPTYPE *property_type,
                                     PBYTE property_buffer, DWORD property_buffer_size,
                                     PDWORD required_size, DWORD flags )
{
    struct device_info_list *list;
    struct device_element *elem;
    ULONG size = property_buffer_size;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, dev %p, key %p, type %p, buf %p, size %lu, req %p, flags %#lx\n",
           device_info_list, device_info_data, property_key, property_type,
           property_buffer, property_buffer_size, required_size, flags );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (flags & 0x7fffffff)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    cr = CM_Get_DevNode_Property_ExW( elem->devinst, property_key, property_type, property_buffer,
                                      &size, flags, list->hmachine );
    if (required_size && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_size = size;
    err = map_cr_to_error( cr, ERROR_INVALID_DATA, FALSE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjSetDeviceProperty (devobj.@)
 */
BOOL WINAPI DevObjSetDeviceProperty( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                     const DEVPROPKEY *property_key, DEVPROPTYPE property_type,
                                     const BYTE *property_buffer, DWORD property_buffer_size, DWORD flags )
{
    struct device_info_list *list;
    struct device_element *elem;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, dev %p, key %p, type %#lx, buf %p, size %lu, flags %#lx\n",
           device_info_list, device_info_data, property_key, property_type,
           property_buffer, property_buffer_size, flags );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (flags & 0x7fffffff)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    cr = CM_Set_DevNode_Property_ExW( elem->devinst, property_key, property_type, property_buffer,
                                      property_buffer_size, flags, list->hmachine );
    err = map_cr_to_error( cr, ERROR_INVALID_DATA, FALSE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetDevicePropertyKeys (devobj.@)
 */
BOOL WINAPI DevObjGetDevicePropertyKeys( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                         DEVPROPKEY *property_key_array, DWORD property_key_count,
                                         PDWORD required_property_key_count, DWORD flags )
{
    struct device_info_list *list;
    struct device_element *elem;
    ULONG count = property_key_count;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, dev %p, keys %p, count %lu, req %p, flags %#lx\n",
           device_info_list, device_info_data, property_key_array, property_key_count,
           required_property_key_count, flags );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (flags & 0x7fffffff)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    cr = CM_Get_DevNode_Property_Keys_Ex( elem->devinst, property_key_array, &count, 0, list->hmachine );
    if (required_property_key_count && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_property_key_count = count;
    err = map_cr_to_error( cr, ERROR_INVALID_DATA, FALSE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetDeviceRegistryProperty (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceRegistryProperty( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                             DWORD property, PDWORD property_reg_data_type,
                                             PBYTE property_buffer, DWORD property_buffer_size,
                                             PDWORD required_size )
{
    struct device_info_list *list;
    struct device_element *elem;
    ULONG size = property_buffer_size;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, dev %p, prop %#lx, type %p, buf %p, size %lu, req %p\n",
           device_info_list, device_info_data, property, property_reg_data_type,
           property_buffer, property_buffer_size, required_size );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (property > SPDRP_BASE_CONTAINERID)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_REG_PROPERTY );
        return FALSE;
    }

    cr = CM_Get_DevNode_Registry_Property_ExW( elem->devinst, property + 1, property_reg_data_type,
                                               property_buffer, &size, 0, list->hmachine );
    if (required_size && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_size = size;
    err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjSetDeviceRegistryProperty (devobj.@)
 */
BOOL WINAPI DevObjSetDeviceRegistryProperty( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                             DWORD property, const BYTE *property_buffer,
                                             DWORD property_buffer_size )
{
    struct device_info_list *list;
    struct device_element *elem;
    GUID target_guid = {0};
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, dev %p, prop %#lx, buf %p, size %lu\n",
           device_info_list, device_info_data, property, property_buffer, property_buffer_size );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (property > SPDRP_BASE_CONTAINERID || property == SPDRP_CLASS)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_REG_PROPERTY );
        return FALSE;
    }

    if (property == SPDRP_CLASSGUID)
    {
        if (!property_buffer)
        {
            if (property_buffer_size)
            {
                unlock_list( list );
                SetLastError( ERROR_INVALID_PARAMETER );
                return FALSE;
            }
            memset( &target_guid, 0, sizeof(target_guid) );
        }
        else
        {
            WCHAR gbuf[40];
            size_t chars = property_buffer_size / sizeof(WCHAR);
            if (chars > 39) chars = 39;
            memcpy( gbuf, property_buffer, chars * sizeof(WCHAR) );
            gbuf[chars] = 0;
            if (!parse_guid_str( gbuf, &target_guid ))
            {
                unlock_list( list );
                SetLastError( ERROR_INVALID_DATA );
                return FALSE;
            }
        }

        if (IsEqualGUID( &target_guid, &elem->class_guid ))
        {
            unlock_list( list );
            SetLastError( ERROR_SUCCESS );
            return TRUE;
        }
        if (list->has_class_guid)
        {
            unlock_list( list );
            SetLastError( ERROR_CLASS_MISMATCH );
            return FALSE;
        }
        if (list->hmachine)
        {
            unlock_list( list );
            SetLastError( ERROR_REMOTE_REQUEST_UNSUPPORTED );
            return FALSE;
        }
    }

    cr = CM_Set_DevNode_Registry_Property_ExW( elem->devinst, property + 1, property_buffer,
                                               property_buffer_size, 0, list->hmachine );
    if (cr == CR_SUCCESS)
    {
        if (property == SPDRP_CLASSGUID)
        {
            elem->class_guid = target_guid;
            device_info_data->ClassGuid = target_guid;
        }
        err = ERROR_SUCCESS;
    }
    else if (cr == CR_INVALID_DATA)
    {
        err = ERROR_INVALID_PARAMETER;
    }
    else
    {
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetDeviceInterfaceProperty (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInterfaceProperty( HDEVINFO device_info_list,
                                              PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                              const DEVPROPKEY *property_key, DEVPROPTYPE *property_type,
                                              PBYTE property_buffer, DWORD property_buffer_size,
                                              PDWORD required_size, DWORD flags )
{
    struct device_info_list *list;
    struct interface_node *node;
    ULONG size = property_buffer_size;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, iface %p, key %p, type %p, buf %p, size %lu, req %p, flags %#lx\n",
           device_info_list, device_interface_data, property_key, property_type,
           property_buffer, property_buffer_size, required_size, flags );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (flags & 0x7fffffff)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    cr = CM_Get_Device_Interface_Property_ExW( node->symlink, property_key, property_type,
                                               property_buffer, &size, flags, list->hmachine );
    if (required_size && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_size = size;
    err = map_cr_to_error( cr, ERROR_BAD_PATHNAME, FALSE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjSetDeviceInterfaceProperty (devobj.@)
 */
BOOL WINAPI DevObjSetDeviceInterfaceProperty( HDEVINFO device_info_list,
                                              PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                              const DEVPROPKEY *property_key, DEVPROPTYPE property_type,
                                              const BYTE *property_buffer, DWORD property_buffer_size,
                                              DWORD flags )
{
    struct device_info_list *list;
    struct interface_node *node;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, iface %p, key %p, type %#lx, buf %p, size %lu, flags %#lx\n",
           device_info_list, device_interface_data, property_key, property_type,
           property_buffer, property_buffer_size, flags );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (flags & 0x7fffffff)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    cr = CM_Set_Device_Interface_Property_ExW( node->symlink, property_key, property_type,
                                               property_buffer, property_buffer_size, flags, list->hmachine );
    err = map_cr_to_error( cr, ERROR_BAD_PATHNAME, FALSE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetDeviceInterfacePropertyKeys (devobj.@)
 */
BOOL WINAPI DevObjGetDeviceInterfacePropertyKeys( HDEVINFO device_info_list,
                                                  PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                                  DEVPROPKEY *property_key_array, DWORD property_key_count,
                                                  PDWORD required_property_key_count, DWORD flags )
{
    struct device_info_list *list;
    struct interface_node *node;
    ULONG count = property_key_count;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, iface %p, keys %p, count %lu, req %p, flags %#lx\n",
           device_info_list, device_interface_data, property_key_array, property_key_count,
           required_property_key_count, flags );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (flags & 0x7fffffff)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    cr = CM_Get_Device_Interface_Property_Keys_ExW( node->symlink, property_key_array, &count, 0, list->hmachine );
    if (required_property_key_count && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_property_key_count = count;
    err = map_cr_to_error( cr, ERROR_BAD_PATHNAME, FALSE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetClassProperty (devobj.@)
 */
BOOL WINAPI DevObjGetClassProperty( const GUID *class_guid, const DEVPROPKEY *property_key,
                                    DEVPROPTYPE *property_type, PBYTE property_buffer,
                                    DWORD property_buffer_size, PDWORD required_size,
                                    DWORD flags, PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    ULONG size = property_buffer_size, cm_flags;
    BOOL is_iface;
    CONFIGRET cr;
    DWORD err;

    TRACE( "class %s, key %p, type %p, buf %p, size %lu, req %p, flags %#lx, machine %s, reserved %p\n",
           debugstr_guid(class_guid), property_key, property_type, property_buffer,
           property_buffer_size, required_size, flags, debugstr_w(machine_name), reserved );

    if ((flags & 0x7ffffffc) || !(flags & 3) || (flags & 3) == 3)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return FALSE;
    }

    is_iface = (flags & DICLASSPROP_INTERFACE) != 0;
    cm_flags = (is_iface ? CM_CLASS_PROPERTY_INTERFACE : CM_CLASS_PROPERTY_INSTALLER) | (flags & 0x80000000);
    cr = CM_Get_Class_Property_ExW( class_guid, property_key, property_type, property_buffer,
                                    &size, cm_flags, hmachine );
    if (required_size && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_size = size;
    err = map_class_cr( cr, ERROR_INVALID_DATA, is_iface, FALSE );

    if (hmachine) CM_Disconnect_Machine( hmachine );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjSetClassProperty (devobj.@)
 */
BOOL WINAPI DevObjSetClassProperty( const GUID *class_guid, const DEVPROPKEY *property_key,
                                    DEVPROPTYPE property_type, const BYTE *property_buffer,
                                    DWORD property_buffer_size, DWORD flags,
                                    PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    ULONG cm_flags;
    BOOL is_iface;
    CONFIGRET cr;
    DWORD err;

    TRACE( "class %s, key %p, type %#lx, buf %p, size %lu, flags %#lx, machine %s, reserved %p\n",
           debugstr_guid(class_guid), property_key, property_type, property_buffer,
           property_buffer_size, flags, debugstr_w(machine_name), reserved );

    if ((flags & 0x7ffffffc) || !(flags & 3) || (flags & 3) == 3)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return FALSE;
    }

    is_iface = (flags & DICLASSPROP_INTERFACE) != 0;
    cm_flags = (is_iface ? CM_CLASS_PROPERTY_INTERFACE : CM_CLASS_PROPERTY_INSTALLER) | (flags & 0x80000000);
    cr = CM_Set_Class_Property_ExW( class_guid, property_key, property_type, property_buffer,
                                    property_buffer_size, cm_flags, hmachine );
    err = map_class_cr( cr, ERROR_INVALID_DATA, is_iface, FALSE );

    if (hmachine) CM_Disconnect_Machine( hmachine );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetClassPropertyKeys (devobj.@)
 */
BOOL WINAPI DevObjGetClassPropertyKeys( const GUID *class_guid, DEVPROPKEY *property_key_array,
                                        DWORD property_key_count, PDWORD required_property_key_count,
                                        DWORD flags, PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    ULONG count = property_key_count, cm_flags;
    BOOL is_iface;
    CONFIGRET cr;
    DWORD err;

    TRACE( "class %s, keys %p, count %lu, req %p, flags %#lx, machine %s, reserved %p\n",
           debugstr_guid(class_guid), property_key_array, property_key_count,
           required_property_key_count, flags, debugstr_w(machine_name), reserved );

    if ((flags & 0x7ffffffc) || !(flags & 3) || (flags & 3) == 3)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return FALSE;
    }

    is_iface = (flags & DICLASSPROP_INTERFACE) != 0;
    cm_flags = is_iface ? CM_CLASS_PROPERTY_INTERFACE : CM_CLASS_PROPERTY_INSTALLER;
    cr = CM_Get_Class_Property_Keys_Ex( class_guid, property_key_array, &count, cm_flags, hmachine );
    if (required_property_key_count && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_property_key_count = count;
    err = map_class_cr( cr, ERROR_INVALID_DATA, is_iface, FALSE );

    if (hmachine) CM_Disconnect_Machine( hmachine );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjGetClassRegistryProperty (devobj.@)
 */
BOOL WINAPI DevObjGetClassRegistryProperty( const GUID *class_guid, DWORD property,
                                            PDWORD property_reg_data_type, PBYTE property_buffer,
                                            DWORD property_buffer_size, PDWORD required_size,
                                            PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    ULONG size = property_buffer_size;
    DWORD cm_crp, err;
    GUID g;
    CONFIGRET cr;

    TRACE( "class %s, prop %#lx, type %p, buf %p, size %lu, req %p, machine %s, reserved %p\n",
           debugstr_guid(class_guid), property, property_reg_data_type, property_buffer,
           property_buffer_size, required_size, debugstr_w(machine_name), reserved );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (!(cm_crp = map_spcrp_to_cm( property )))
    {
        SetLastError( ERROR_INVALID_REG_PROPERTY );
        return FALSE;
    }
    if (!class_guid)
    {
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return FALSE;
    }

    g = *class_guid;
    cr = CM_Get_Class_Registry_PropertyW( &g, cm_crp, property_reg_data_type, property_buffer,
                                          &size, 0, hmachine );
    if (required_size && (cr == CR_SUCCESS || cr == CR_BUFFER_SMALL))
        *required_size = size;
    err = map_class_cr( cr, ERROR_INVALID_DATA, FALSE, TRUE );

    if (hmachine) CM_Disconnect_Machine( hmachine );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjSetClassRegistryProperty (devobj.@)
 */
BOOL WINAPI DevObjSetClassRegistryProperty( const GUID *class_guid, DWORD property,
                                            const BYTE *property_buffer, DWORD property_buffer_size,
                                            PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    DWORD cm_crp, err;
    GUID g;
    CONFIGRET cr;

    TRACE( "class %s, prop %#lx, buf %p, size %lu, machine %s, reserved %p\n",
           debugstr_guid(class_guid), property, property_buffer, property_buffer_size,
           debugstr_w(machine_name), reserved );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (!(cm_crp = map_spcrp_to_cm( property )))
    {
        SetLastError( ERROR_INVALID_REG_PROPERTY );
        return FALSE;
    }
    if (!class_guid)
    {
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return FALSE;
    }

    g = *class_guid;
    cr = CM_Set_Class_Registry_PropertyW( &g, cm_crp, property_buffer, property_buffer_size, 0, hmachine );
    err = map_class_cr( cr, ERROR_INVALID_DATA, FALSE, TRUE );

    if (hmachine) CM_Disconnect_Machine( hmachine );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/* =========================================================================
 * Group E: Class Info & Registry Keys (Exports 38..48)
 * ========================================================================= */

/***********************************************************************
 *           DevObjBuildClassInfoList (devobj.@)
 */
BOOL WINAPI DevObjBuildClassInfoList( DWORD flags, LPGUID class_guid_list, DWORD class_guid_list_size,
                                      PDWORD required_size, PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    ULONG idx = 0;
    DWORD total = 0, err;
    GUID guid;
    CONFIGRET cr;

    TRACE( "flags %#lx, list %p, size %lu, req %p, machine %s, reserved %p\n",
           flags, class_guid_list, class_guid_list_size, required_size, debugstr_w(machine_name), reserved );

    if (reserved || !required_size)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (!class_guid_list && class_guid_list_size)
    {
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return FALSE;
    }

    while ((cr = CM_Enumerate_Classes_Ex( idx++, &guid, CM_ENUMERATE_CLASSES_INSTALLER, hmachine )) == CR_SUCCESS)
    {
        if (get_bool_class_prop( &guid, &DEVPKEY_DeviceClass_NoUseClass, hmachine ))
            continue;
        if ((flags & DIBCI_NOINSTALLCLASS) &&
            get_bool_class_prop( &guid, &DEVPKEY_DeviceClass_NoInstallClass, hmachine ))
            continue;
        if ((flags & DIBCI_NODISPLAYCLASS) &&
            get_bool_class_prop( &guid, &DEVPKEY_DeviceClass_NoDisplayClass, hmachine ))
            continue;

        if (class_guid_list && total < class_guid_list_size)
            class_guid_list[total] = guid;
        total++;
    }

    if (hmachine) CM_Disconnect_Machine( hmachine );

    *required_size = total;
    if (total > class_guid_list_size)
    {
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }

    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *           DevObjClassGuidsFromName (devobj.@)
 */
BOOL WINAPI DevObjClassGuidsFromName( PCWSTR class_name, LPGUID class_guid_list, DWORD class_guid_list_size,
                                      PDWORD required_size, PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    ULONG idx = 0;
    DWORD matched = 0, err;
    GUID guid;
    CONFIGRET cr;

    TRACE( "name %s, list %p, size %lu, req %p, machine %s, reserved %p\n",
           debugstr_w(class_name), class_guid_list, class_guid_list_size, required_size,
           debugstr_w(machine_name), reserved );

    if (!class_name || reserved || !required_size)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (!class_guid_list && class_guid_list_size)
    {
        SetLastError( ERROR_INVALID_USER_BUFFER );
        return FALSE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return FALSE;
    }

    while ((cr = CM_Enumerate_Classes_Ex( idx++, &guid, CM_ENUMERATE_CLASSES_INSTALLER, hmachine )) == CR_SUCCESS)
    {
        WCHAR name[MAX_CLASS_NAME_LEN];
        ULONG len = ARRAY_SIZE(name);

        if (CM_Get_Class_Name_ExW( &guid, name, &len, 0, hmachine ) == CR_SUCCESS &&
            !lstrcmpiW( name, class_name ))
        {
            if (class_guid_list && matched < class_guid_list_size)
                class_guid_list[matched] = guid;
            matched++;
        }
    }

    if (hmachine) CM_Disconnect_Machine( hmachine );

    *required_size = matched;
    if (matched > class_guid_list_size)
    {
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }

    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

static BOOL get_class_string_prop( const GUID *class_guid, const DEVPROPKEY *key, PWSTR out_buf,
                                   DWORD out_chars, PDWORD required_chars, PCWSTR machine_name, PVOID reserved )
{
    DEVPROPTYPE type = 0;
    DWORD byte_size, req_bytes = 0, err;

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (out_chars > MAXDWORD / sizeof(WCHAR))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    byte_size = out_chars * sizeof(WCHAR);
    if (DevObjGetClassProperty( class_guid, key, &type, (BYTE *)out_buf, byte_size,
                                &req_bytes, DICLASSPROP_INSTALLER, machine_name, NULL ))
    {
        if (type != DEVPROP_TYPE_STRING)
        {
            SetLastError( ERROR_INVALID_DATA );
            return FALSE;
        }
        if (required_chars) *required_chars = req_bytes / sizeof(WCHAR);
        SetLastError( ERROR_SUCCESS );
        return TRUE;
    }

    err = GetLastError();
    if (err == ERROR_INSUFFICIENT_BUFFER)
    {
        if (type != DEVPROP_TYPE_STRING)
        {
            SetLastError( ERROR_INVALID_DATA );
            return FALSE;
        }
        if (required_chars) *required_chars = req_bytes / sizeof(WCHAR);
    }
    SetLastError( err );
    return FALSE;
}

/***********************************************************************
 *           DevObjClassNameFromGuid (devobj.@)
 */
BOOL WINAPI DevObjClassNameFromGuid( const GUID *class_guid, PWSTR class_name, DWORD class_name_size,
                                     PDWORD required_size, PCWSTR machine_name, PVOID reserved )
{
    TRACE( "class %s, buf %p, size %lu, req %p, machine %s, reserved %p\n",
           debugstr_guid(class_guid), class_name, class_name_size, required_size,
           debugstr_w(machine_name), reserved );

    return get_class_string_prop( class_guid, &DEVPKEY_DeviceClass_ClassName, class_name,
                                  class_name_size, required_size, machine_name, reserved );
}

/***********************************************************************
 *           DevObjGetClassDescription (devobj.@)
 */
BOOL WINAPI DevObjGetClassDescription( const GUID *class_guid, PWSTR class_description,
                                       DWORD class_description_size, PDWORD required_size,
                                       PCWSTR machine_name, PVOID reserved )
{
    TRACE( "class %s, buf %p, size %lu, req %p, machine %s, reserved %p\n",
           debugstr_guid(class_guid), class_description, class_description_size, required_size,
           debugstr_w(machine_name), reserved );

    return get_class_string_prop( class_guid, &DEVPKEY_NAME, class_description,
                                  class_description_size, required_size, machine_name, reserved );
}

/***********************************************************************
 *           DevObjOpenClassRegKey (devobj.@)
 */
HKEY WINAPI DevObjOpenClassRegKey( const GUID *class_guid, REGSAM sam_desired, DWORD flags,
                                   PCWSTR machine_name, PVOID reserved )
{
    HMACHINE hmachine = NULL;
    HKEY hkey = INVALID_HANDLE_VALUE;
    GUID g;
    BOOL is_iface;
    CONFIGRET cr;
    DWORD err;

    TRACE( "class %s, sam %#lx, flags %#lx, machine %s, reserved %p\n",
           debugstr_guid(class_guid), sam_desired, flags, debugstr_w(machine_name), reserved );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }
    if (flags != DIOCR_INSTALLER && flags != DIOCR_INTERFACE)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return INVALID_HANDLE_VALUE;
    }

    if ((err = connect_optional_machine( machine_name, &hmachine )))
    {
        SetLastError( err );
        return INVALID_HANDLE_VALUE;
    }

    is_iface = (flags == DIOCR_INTERFACE);
    if (class_guid) g = *class_guid;
    cr = CM_Open_Class_Key_ExW( class_guid ? &g : NULL, NULL, sam_desired, RegDisposition_OpenExisting,
                                &hkey, is_iface ? CM_OPEN_CLASS_KEY_INTERFACE : CM_OPEN_CLASS_KEY_INSTALLER,
                                hmachine );
    if (hmachine) CM_Disconnect_Machine( hmachine );

    if (cr != CR_SUCCESS)
    {
        if (cr == CR_NO_SUCH_REGISTRY_KEY && class_guid)
            err = is_iface ? ERROR_NO_SUCH_INTERFACE_CLASS : ERROR_INVALID_CLASS;
        else
            err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        SetLastError( err );
        return INVALID_HANDLE_VALUE;
    }

    SetLastError( ERROR_SUCCESS );
    return hkey;
}

static DWORD validate_dev_reg_key_params( const struct device_element *elem, DWORD scope, DWORD key_type, ULONG *cm_flags )
{
    ULONG flags = 0;

    if (key_type == DIREG_DEV)
        flags = CM_REGISTRY_HARDWARE;
    else if (key_type == DIREG_DRV)
    {
        if (!(elem->flags & DODF_REGISTERED)) return ERROR_DEVINFO_NOT_REGISTERED;
        flags = CM_REGISTRY_SOFTWARE;
    }
    else
        return ERROR_INVALID_FLAGS;

    if (scope == DICS_FLAG_GLOBAL)
        ; /* nothing */
    else if (scope == DICS_FLAG_CONFIGSPECIFIC)
        flags |= CM_REGISTRY_CONFIG;
    else
        return ERROR_INVALID_FLAGS;

    *cm_flags = flags;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjCreateDevRegKey (devobj.@)
 */
HKEY WINAPI DevObjCreateDevRegKey( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                   DWORD scope, DWORD hw_profile, DWORD key_type, PBOOL already_exists )
{
    struct device_info_list *list;
    struct device_element *elem;
    ULONG cm_flags = 0;
    HKEY hkey = INVALID_HANDLE_VALUE;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, dev %p, scope %#lx, profile %lu, key_type %#lx, exists %p\n",
           device_info_list, device_info_data, scope, hw_profile, key_type, already_exists );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return INVALID_HANDLE_VALUE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    if ((err = validate_dev_reg_key_params( elem, scope, key_type, &cm_flags )))
    {
        unlock_list( list );
        SetLastError( err );
        return INVALID_HANDLE_VALUE;
    }

    cr = CM_Open_DevNode_Key_Ex( elem->devinst, KEY_ALL_ACCESS, hw_profile,
                                 RegDisposition_OpenExisting, &hkey, cm_flags, list->hmachine );
    if (cr == CR_SUCCESS)
    {
        if (already_exists) *already_exists = TRUE;
        err = ERROR_SUCCESS;
    }
    else
    {
        cr = CM_Open_DevNode_Key_Ex( elem->devinst, KEY_ALL_ACCESS, hw_profile,
                                     RegDisposition_OpenAlways, &hkey, cm_flags, list->hmachine );
        if (cr == CR_SUCCESS)
        {
            if (already_exists) *already_exists = FALSE;
            err = ERROR_SUCCESS;
        }
        else
        {
            hkey = INVALID_HANDLE_VALUE;
            err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        }
    }

    unlock_list( list );
    SetLastError( err );
    return hkey;
}

/***********************************************************************
 *           DevObjOpenDevRegKey (devobj.@)
 */
HKEY WINAPI DevObjOpenDevRegKey( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                 DWORD scope, DWORD hw_profile, DWORD key_type, REGSAM sam_desired )
{
    struct device_info_list *list;
    struct device_element *elem;
    ULONG cm_flags = 0;
    HKEY hkey = INVALID_HANDLE_VALUE;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, dev %p, scope %#lx, profile %lu, key_type %#lx, sam %#lx\n",
           device_info_list, device_info_data, scope, hw_profile, key_type, sam_desired );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return INVALID_HANDLE_VALUE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    if ((err = validate_dev_reg_key_params( elem, scope, key_type, &cm_flags )))
    {
        unlock_list( list );
        SetLastError( err );
        return INVALID_HANDLE_VALUE;
    }

    cr = CM_Open_DevNode_Key_Ex( elem->devinst, sam_desired, hw_profile,
                                 RegDisposition_OpenExisting, &hkey, cm_flags, list->hmachine );
    if (cr != CR_SUCCESS)
    {
        hkey = INVALID_HANDLE_VALUE;
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
    }
    else
        err = ERROR_SUCCESS;

    unlock_list( list );
    SetLastError( err );
    return hkey;
}

static DWORD delete_dev_key_ignore_missing( DEVINST devinst, ULONG profile, ULONG flags, HMACHINE hmachine )
{
    CONFIGRET cr = CM_Delete_DevNode_Key_Ex( devinst, profile, flags, hmachine );
    if (cr == CR_SUCCESS || cr == CR_NO_SUCH_REGISTRY_KEY) return ERROR_SUCCESS;
    return map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
}

/***********************************************************************
 *           DevObjDeleteDevRegKey (devobj.@)
 */
BOOL WINAPI DevObjDeleteDevRegKey( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                   DWORD scope, DWORD hw_profile, DWORD key_type )
{
    struct device_info_list *list;
    struct device_element *elem;
    DWORD base_type = key_type & 7;
    BOOL del_dev, del_drv, del_user;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, dev %p, scope %#lx, profile %lu, key_type %#lx\n",
           device_info_list, device_info_data, scope, hw_profile, key_type );

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if ((key_type & ~0xf) || (base_type != DIREG_DEV && base_type != DIREG_DRV && base_type != DIREG_BOTH) ||
        (scope & ~(DICS_FLAG_GLOBAL | DICS_FLAG_CONFIGSPECIFIC)) || !scope)
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }

    del_dev = (base_type == DIREG_DEV || base_type == DIREG_BOTH);
    del_drv = (base_type == DIREG_DRV || base_type == DIREG_BOTH);
    del_user = (key_type & 8) != 0;

    if (scope & DICS_FLAG_GLOBAL)
    {
        if (del_dev)
        {
            err = delete_dev_key_ignore_missing( elem->devinst, 0xffffffff, CM_REGISTRY_HARDWARE | CM_REGISTRY_CONFIG, list->hmachine );
            if (!err) err = delete_dev_key_ignore_missing( elem->devinst, 0, CM_REGISTRY_HARDWARE | CM_REGISTRY_USER, list->hmachine );
            if (!err) err = delete_dev_key_ignore_missing( elem->devinst, 0, CM_REGISTRY_HARDWARE, list->hmachine );
        }
        if (!err && del_drv)
        {
            err = delete_dev_key_ignore_missing( elem->devinst, 0xffffffff, CM_REGISTRY_SOFTWARE | CM_REGISTRY_CONFIG, list->hmachine );
            if (!err) err = delete_dev_key_ignore_missing( elem->devinst, 0, CM_REGISTRY_SOFTWARE | CM_REGISTRY_USER, list->hmachine );
            if (!err) err = delete_dev_key_ignore_missing( elem->devinst, 0, CM_REGISTRY_SOFTWARE, list->hmachine );
        }
    }
    else
    {
        if (del_dev)
        {
            err = delete_dev_key_ignore_missing( elem->devinst, hw_profile, CM_REGISTRY_HARDWARE | CM_REGISTRY_CONFIG, list->hmachine );
            if (!err && del_user)
                err = delete_dev_key_ignore_missing( elem->devinst, 0, CM_REGISTRY_HARDWARE | CM_REGISTRY_USER, list->hmachine );
        }
        if (!err && del_drv)
        {
            err = delete_dev_key_ignore_missing( elem->devinst, hw_profile, CM_REGISTRY_SOFTWARE | CM_REGISTRY_CONFIG, list->hmachine );
            if (!err && del_user)
                err = delete_dev_key_ignore_missing( elem->devinst, 0, CM_REGISTRY_SOFTWARE | CM_REGISTRY_USER, list->hmachine );
        }
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjCreateDeviceInterfaceRegKey (devobj.@)
 */
HKEY WINAPI DevObjCreateDeviceInterfaceRegKey( HDEVINFO device_info_list,
                                               PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                               DWORD reserved, REGSAM sam_desired, PBOOL already_exists )
{
    struct device_info_list *list;
    struct interface_node *node;
    HKEY hkey = INVALID_HANDLE_VALUE;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, iface %p, reserved %#lx, sam %#lx, exists %p\n",
           device_info_list, device_interface_data, reserved, sam_desired, already_exists );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return INVALID_HANDLE_VALUE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    if (node->flags & DOINT_REMOVED)
    {
        unlock_list( list );
        SetLastError( ERROR_DEVICE_INTERFACE_REMOVED );
        return INVALID_HANDLE_VALUE;
    }

    cr = CM_Open_Device_Interface_Key_ExW( node->symlink, sam_desired, RegDisposition_OpenExisting,
                                           &hkey, 0, list->hmachine );
    if (cr == CR_SUCCESS)
    {
        if (already_exists) *already_exists = TRUE;
        err = ERROR_SUCCESS;
    }
    else
    {
        cr = CM_Open_Device_Interface_Key_ExW( node->symlink, sam_desired, RegDisposition_OpenAlways,
                                               &hkey, 0, list->hmachine );
        if (cr == CR_SUCCESS)
        {
            if (already_exists) *already_exists = FALSE;
            err = ERROR_SUCCESS;
        }
        else
        {
            hkey = INVALID_HANDLE_VALUE;
            err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        }
    }

    unlock_list( list );
    SetLastError( err );
    return hkey;
}

/***********************************************************************
 *           DevObjOpenDeviceInterfaceRegKey (devobj.@)
 */
HKEY WINAPI DevObjOpenDeviceInterfaceRegKey( HDEVINFO device_info_list,
                                             PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                             DWORD reserved, REGSAM sam_desired )
{
    struct device_info_list *list;
    struct interface_node *node;
    HKEY hkey = INVALID_HANDLE_VALUE;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, iface %p, reserved %#lx, sam %#lx\n",
           device_info_list, device_interface_data, reserved, sam_desired );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return INVALID_HANDLE_VALUE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    if (node->flags & DOINT_REMOVED)
    {
        unlock_list( list );
        SetLastError( ERROR_DEVICE_INTERFACE_REMOVED );
        return INVALID_HANDLE_VALUE;
    }

    cr = CM_Open_Device_Interface_Key_ExW( node->symlink, sam_desired, RegDisposition_OpenExisting,
                                           &hkey, 0, list->hmachine );
    if (cr != CR_SUCCESS)
    {
        hkey = INVALID_HANDLE_VALUE;
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
    }
    else
        err = ERROR_SUCCESS;

    unlock_list( list );
    SetLastError( err );
    return hkey;
}

/***********************************************************************
 *           DevObjDeleteDeviceInterfaceRegKey (devobj.@)
 */
BOOL WINAPI DevObjDeleteDeviceInterfaceRegKey( HDEVINFO device_info_list,
                                               PDO_DEVICE_INTERFACE_DATA device_interface_data,
                                               DWORD reserved )
{
    struct device_info_list *list;
    struct interface_node *node;
    CONFIGRET cr;
    DWORD err;

    TRACE( "list %p, iface %p, reserved %#lx\n", device_info_list, device_interface_data, reserved );

    if (reserved)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(node = find_interface_node( list, device_interface_data, NULL )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    cr = CM_Delete_Device_Interface_Key_ExW( node->symlink, 0, list->hmachine );
    if (cr == CR_SUCCESS || cr == CR_NO_SUCH_REGISTRY_KEY)
        err = ERROR_SUCCESS;
    else
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/* =========================================================================
 * Group F: State Change, Deletion, Restart & Subtree Uninstall (49..52)
 * ========================================================================= */

/***********************************************************************
 *           DevObjChangeState (devobj.@)
 */
BOOL WINAPI DevObjChangeState( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                               const DO_CHANGE_STATE_PARAMS *params, DWORD flags )
{
    struct device_info_list *list;
    struct device_element *elem;
    WCHAR inst_id[MAX_DEVICE_ID_LEN];
    DWORD cfg_flags = 0, hw_flags = 0, err = ERROR_SUCCESS;
    DEVPROPTYPE type = 0;
    ULONG size;
    CONFIGRET cr;

    TRACE( "list %p, dev %p, params %p, flags %#lx\n",
           device_info_list, device_info_data, params, flags );

    if (!DevObjGetDeviceInstanceId( device_info_list, device_info_data, inst_id, ARRAY_SIZE(inst_id), NULL ))
        return FALSE;

    if (!params || (flags & 0x3fffffff))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!elem->devinst)
    {
        unlock_list( list );
        SetLastError( ERROR_NO_SUCH_DEVINST );
        return FALSE;
    }

    switch (params->StateChange)
    {
    case DICS_ENABLE:
        if (params->Scope == DICS_FLAG_GLOBAL)
        {
            size = sizeof(cfg_flags);
            if (CM_Get_DevNode_Property_ExW( elem->devinst, &DEVPKEY_Device_ConfigFlags, &type,
                                             (BYTE *)&cfg_flags, &size, 0, list->hmachine ) != CR_SUCCESS)
                cfg_flags = 0;
            cfg_flags &= ~CONFIGFLAG_DISABLED;
            CM_Set_DevNode_Property_ExW( elem->devinst, &DEVPKEY_Device_ConfigFlags, DEVPROP_TYPE_UINT32,
                                         (const BYTE *)&cfg_flags, sizeof(cfg_flags), 0, list->hmachine );
            if (!(flags & 0x80000000))
            {
                cr = CM_Enable_DevNode_Ex( elem->devinst, 0, list->hmachine );
                if (cr != CR_SUCCESS)
                {
                    CM_Set_DevNode_Problem_Ex( elem->devinst, CM_PROB_NEED_RESTART,
                                               CM_SET_DEVNODE_PROBLEM_OVERRIDE, list->hmachine );
                    err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
                }
            }
        }
        else if (params->Scope == DICS_FLAG_CONFIGSPECIFIC)
        {
            cr = CM_Get_HW_Prof_Flags_ExW( inst_id, params->HwProfile, &hw_flags, 0, list->hmachine );
            if (cr != CR_SUCCESS) hw_flags = 0;
            hw_flags &= ~CSCONFIGFLAG_DISABLED;
            cr = CM_Set_HW_Prof_Flags_ExW( inst_id, params->HwProfile, hw_flags, 0, list->hmachine );
            err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        }
        else
            err = ERROR_INVALID_PARAMETER;
        break;

    case DICS_DISABLE:
        if (params->Scope == DICS_FLAG_GLOBAL)
        {
            if (!(flags & 0x80000000))
            {
                cr = CM_Query_And_Remove_SubTree_ExW( elem->devinst, NULL, NULL, 0,
                                                      CM_REMOVE_UI_NOT_OK | CM_REMOVE_DISABLE, list->hmachine );
                if (cr == CR_NOT_DISABLEABLE)
                {
                    err = ERROR_NOT_DISABLEABLE;
                    break;
                }
                if (cr != CR_SUCCESS && cr != CR_NO_SUCH_DEVNODE)
                {
                    CM_Set_DevNode_Problem_Ex( elem->devinst, CM_PROB_NEED_RESTART,
                                               CM_SET_DEVNODE_PROBLEM_OVERRIDE, list->hmachine );
                    err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
                }
            }
            size = sizeof(cfg_flags);
            if (CM_Get_DevNode_Property_ExW( elem->devinst, &DEVPKEY_Device_ConfigFlags, &type,
                                             (BYTE *)&cfg_flags, &size, 0, list->hmachine ) != CR_SUCCESS)
                cfg_flags = 0;
            cfg_flags |= CONFIGFLAG_DISABLED;
            CM_Set_DevNode_Property_ExW( elem->devinst, &DEVPKEY_Device_ConfigFlags, DEVPROP_TYPE_UINT32,
                                         (const BYTE *)&cfg_flags, sizeof(cfg_flags), 0, list->hmachine );
        }
        else if (params->Scope == DICS_FLAG_CONFIGSPECIFIC)
        {
            cr = CM_Get_HW_Prof_Flags_ExW( inst_id, params->HwProfile, &hw_flags, 0, list->hmachine );
            if (cr != CR_SUCCESS) hw_flags = 0;
            hw_flags |= CSCONFIGFLAG_DISABLED;
            cr = CM_Set_HW_Prof_Flags_ExW( inst_id, params->HwProfile, hw_flags,
                                           CM_SET_HW_PROF_FLAGS_UI_NOT_OK, list->hmachine );
            err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
        }
        else
            err = ERROR_INVALID_PARAMETER;
        break;

    case DICS_PROPCHANGE:
        if (params->Scope != DICS_FLAG_GLOBAL && params->Scope != DICS_FLAG_CONFIGSPECIFIC)
        {
            err = ERROR_INVALID_PARAMETER;
            break;
        }
        if (!(flags & 0xc0000000))
        {
            cr = CM_Query_And_Remove_SubTree_ExW( elem->devinst, NULL, NULL, 0, CM_REMOVE_UI_NOT_OK, list->hmachine );
            if (cr == CR_NOT_DISABLEABLE)
            {
                err = ERROR_NOT_DISABLEABLE;
                break;
            }
            CM_Setup_DevNode_Ex( elem->devinst, 0, list->hmachine );
            DevObjLocateDevice( device_info_list, inst_id, device_info_data, 0 );
        }
        break;

    default:
        err = ERROR_INVALID_PARAMETER;
        break;
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjDeleteDevice (devobj.@)
 */
BOOL WINAPI DevObjDeleteDevice( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                DWORD flags, PBOOL need_reboot )
{
    struct device_info_list *list;
    struct device_element *elem;
    struct interface_node *node;
    WCHAR inst_id[MAX_DEVICE_ID_LEN];
    ULONG status = 0, problem = 0;
    CONFIGRET cr;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, dev %p, flags %#lx, reboot %p\n",
           device_info_list, device_info_data, flags, need_reboot );

    if (need_reboot) *need_reboot = FALSE;

    if (!DevObjGetDeviceInstanceId( device_info_list, device_info_data, inst_id, ARRAY_SIZE(inst_id), NULL ))
        return FALSE;

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (list->hmachine)
    {
        unlock_list( list );
        SetLastError( ERROR_REMOTE_REQUEST_UNSUPPORTED );
        return FALSE;
    }

    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!wcsicmp( inst_id, L"HTREE\\ROOT\\0" ))
    {
        unlock_list( list );
        SetLastError( ERROR_NOT_DISABLEABLE );
        return FALSE;
    }

    cr = CM_Get_DevNode_Status_Ex( &status, &problem, elem->devinst, 0, NULL );
    if (cr == CR_SUCCESS && (status & (DN_ROOT_ENUMERATED | DN_DISABLEABLE)) == DN_ROOT_ENUMERATED)
    {
        unlock_list( list );
        SetLastError( ERROR_NOT_DISABLEABLE );
        return FALSE;
    }

    if (cr == CR_SUCCESS && !(device_info_data->Flags & DODF_PHANTOM) && !(flags & 0x80000000))
    {
        CONFIGRET rem_cr = CM_Query_And_Remove_SubTree_ExW( elem->devinst, NULL, NULL, 0, CM_REMOVE_UI_NOT_OK, NULL );
        if (rem_cr != CR_SUCCESS && rem_cr != CR_INVALID_DEVNODE && rem_cr != CR_ACCESS_DENIED)
        {
            CM_Set_DevNode_Problem_Ex( elem->devinst, CM_PROB_NEED_RESTART, CM_SET_DEVNODE_PROBLEM_OVERRIDE, NULL );
            if (need_reboot) *need_reboot = TRUE;
        }
    }

    cr = CM_Uninstall_DevNode_Ex( elem->devinst, 0, NULL );
    if (cr != CR_SUCCESS)
    {
        err = map_cr_to_error( cr, ERROR_INVALID_DATA, TRUE );
    }
    else
    {
        LIST_FOR_EACH_ENTRY( node, &elem->interfaces, struct interface_node, entry )
            node->flags = (node->flags & ~(DOINT_ACTIVE | DOINT_DEFAULT)) | DOINT_REMOVED;
        elem->flags &= ~DODF_REGISTERED;
        elem->devinst = 0;
        notify_element_updated( list, elem, device_info_data );
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjRestartDevices (devobj.@)
 */
BOOL WINAPI DevObjRestartDevices( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data, DWORD flags )
{
    struct device_info_list *list;
    struct device_element *elem;
    WCHAR inst_id[MAX_DEVICE_ID_LEN];
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, dev %p, flags %#lx\n", device_info_list, device_info_data, flags );

    if (device_info_data)
    {
        if (!DevObjGetDeviceInstanceId( device_info_list, device_info_data, inst_id, ARRAY_SIZE(inst_id), NULL ))
            return FALSE;
    }
    else if (!(flags & 1))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    if (list->hmachine)
    {
        unlock_list( list );
        SetLastError( ERROR_REMOTE_REQUEST_UNSUPPORTED );
        return FALSE;
    }

    if (device_info_data)
    {
        if (!(elem = find_device_element( list, device_info_data )))
        {
            unlock_list( list );
            SetLastError( ERROR_INVALID_PARAMETER );
            return FALSE;
        }
        if (!(flags & 0xc0000000))
        {
            CONFIGRET cr = CM_Query_And_Remove_SubTree_ExW( elem->devinst, NULL, NULL, 0, CM_REMOVE_UI_NOT_OK, NULL );
            if (cr == CR_NOT_DISABLEABLE)
                err = ERROR_NOT_DISABLEABLE;
            else
            {
                CM_Setup_DevNode_Ex( elem->devinst, 0, NULL );
                CM_Set_HW_Prof_Flags_ExW( inst_id, 0, 0, CM_SET_HW_PROF_FLAGS_UI_NOT_OK, NULL );
            }
        }
    }
    else if (!(flags & 0xc0000000))
    {
        LIST_FOR_EACH_ENTRY( elem, &list->elements, struct device_element, entry )
        {
            if (!elem->devinst) continue;
            CM_Query_And_Remove_SubTree_ExW( elem->devinst, NULL, NULL, 0, CM_REMOVE_UI_NOT_OK, NULL );
            CM_Setup_DevNode_Ex( elem->devinst, 0, NULL );
        }
    }

    unlock_list( list );
    SetLastError( err );
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *           DevObjUninstallDevice (devobj.@)
 */
BOOL WINAPI DevObjUninstallDevice( HDEVINFO device_info_list, PDO_DEVINFO_DATA device_info_data,
                                   DWORD flags, PBOOL need_reboot )
{
    WCHAR root_id[MAX_DEVICE_ID_LEN];
    DEVINST *queue = NULL;
    WCHAR **ids = NULL;
    DWORD q_count = 0, q_cap = 0, head = 0;
    struct device_info_list *list;
    struct device_element *elem;
    DEVINST root_devinst;
    BOOL reboot = FALSE;
    DWORD err = ERROR_SUCCESS;

    TRACE( "list %p, dev %p, flags %#lx, reboot %p\n",
           device_info_list, device_info_data, flags, need_reboot );

    if (flags)
    {
        SetLastError( ERROR_INVALID_FLAGS );
        return FALSE;
    }
    if (need_reboot) *need_reboot = FALSE;

    if (!DevObjGetDeviceInstanceId( device_info_list, device_info_data, root_id, ARRAY_SIZE(root_id), NULL ))
        return FALSE;

    if (!(list = lock_list( device_info_list )))
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }
    if (list->hmachine)
    {
        unlock_list( list );
        SetLastError( ERROR_REMOTE_REQUEST_UNSUPPORTED );
        return FALSE;
    }
    if (!(elem = find_device_element( list, device_info_data )))
    {
        unlock_list( list );
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    root_devinst = elem->devinst;
    unlock_list( list );

    /* Breadth-first discovery of subtree rooted at root_devinst */
    q_cap = 8;
    queue = malloc( q_cap * sizeof(*queue) );
    ids = calloc( q_cap, sizeof(*ids) );
    if (!queue || !ids)
    {
        free( queue );
        free( ids );
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }

    queue[0] = root_devinst;
    ids[0] = wcsdup( root_id );
    if (!ids[0])
    {
        free( queue );
        free( ids );
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    q_count = 1;

    while (head < q_count)
    {
        DEVINST child = 0;
        if (CM_Get_Child_Ex( &child, queue[head], 0, NULL ) == CR_SUCCESS)
        {
            while (child)
            {
                WCHAR cid[MAX_DEVICE_ID_LEN];
                DEVINST sib = 0;
                BOOL seen = FALSE;
                DWORD k;

                for (k = 0; k < q_count; k++)
                {
                    if (queue[k] == child) { seen = TRUE; break; }
                }

                if (!seen && CM_Get_Device_ID_ExW( child, cid, ARRAY_SIZE(cid), 0, NULL ) == CR_SUCCESS)
                {
                    if (q_count == q_cap)
                    {
                        DWORD new_cap = q_cap * 2;
                        DEVINST *nq = realloc( queue, new_cap * sizeof(*nq) );
                        WCHAR **ni = realloc( ids, new_cap * sizeof(*ni) );
                        if (!nq || !ni)
                        {
                            if (nq) queue = nq;
                            if (ni) ids = ni;
                            err = ERROR_NOT_ENOUGH_MEMORY;
                            break;
                        }
                        queue = nq;
                        ids = ni;
                        q_cap = new_cap;
                    }
                    if (!(ids[q_count] = wcsdup( cid )))
                    {
                        err = ERROR_NOT_ENOUGH_MEMORY;
                        break;
                    }
                    queue[q_count++] = child;
                }

                if (CM_Get_Sibling_Ex( &sib, child, 0, NULL ) != CR_SUCCESS) break;
                child = sib;
            }
            if (err) break;
        }
        head++;
    }

    if (!err && q_count > 1)
    {
        HDEVINFO tmp = DevObjCreateDeviceInfoList( NULL, NULL, NULL, NULL, NULL );
        if (tmp == INVALID_HANDLE_VALUE)
        {
            err = GetLastError();
        }
        else
        {
            DWORD i;
            for (i = q_count - 1; i >= 1; i--)
            {
                DO_DEVINFO_DATA ddata;
                BOOL child_reboot = FALSE;
                ddata.cbSize = sizeof(ddata);
                if (DevObjOpenDeviceInfo( tmp, ids[i], 0, NULL, &ddata ))
                {
                    if (!DevObjDeleteDevice( tmp, &ddata, 0, &child_reboot ))
                    {
                        DWORD derr = GetLastError();
                        if (derr != ERROR_NO_SUCH_DEVINST)
                        {
                            err = derr;
                            break;
                        }
                    }
                    if (child_reboot) reboot = TRUE;
                }
            }
            DevObjDestroyDeviceInfoList( tmp );
        }
    }

    if (!err)
    {
        BOOL root_reboot = FALSE;
        if (!DevObjDeleteDevice( device_info_list, device_info_data, 0, &root_reboot ))
        {
            DWORD derr = GetLastError();
            if (derr != ERROR_NO_SUCH_DEVINST) err = derr;
        }
        if (root_reboot) reboot = TRUE;
    }

    while (q_count > 0) free( ids[--q_count] );
    free( ids );
    free( queue );

    if (need_reboot) *need_reboot = reboot;
    SetLastError( err );
    return err == ERROR_SUCCESS;
}
