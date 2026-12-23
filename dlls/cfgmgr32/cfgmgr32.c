/*
 * Copyright (C) 2023 Mohamad Al-Jaf
 * Copyright (C) 2025 Vibhav Pant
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

#include "cfgmgr32_private.h"
#include "sddl.h"
#include "regstr.h"
#include "initguid.h"
#include "devpkey.h"

WINE_DEFAULT_DEBUG_CHANNEL(setupapi);

#define LOCAL_MACHINE_HANDLE ((HMACHINE)(ULONG_PTR)0x484d5050)

static inline BOOL is_valid_local_machine( HMACHINE machine )
{
    return !machine || machine == LOCAL_MACHINE_HANDLE;
}

static LSTATUS guid_from_string( const WCHAR *str, GUID *guid )
{
    UNICODE_STRING guid_str;
    if (!str || wcslen( str ) != 38 || str[0] != '{' || str[37] != '}') return ERROR_INVALID_DATA;
    RtlInitUnicodeString( &guid_str, str );
    if (RtlGUIDFromString( &guid_str, guid )) return ERROR_INVALID_DATA;
    return ERROR_SUCCESS;
}

static const WCHAR *guid_string( const GUID *guid, WCHAR *buffer, UINT length )
{
    swprintf( buffer, length, L"{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
              guid->Data1, guid->Data2, guid->Data3, guid->Data4[0], guid->Data4[1], guid->Data4[2],
              guid->Data4[3], guid->Data4[4], guid->Data4[5], guid->Data4[6], guid->Data4[7] );
    return buffer;
}

static const WCHAR *propkey_string( const DEVPROPKEY *key, const WCHAR *prefix, WCHAR *buffer, UINT length )
{
    swprintf( buffer, length, L"%s{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}\\%04X", prefix,
              key->fmtid.Data1, key->fmtid.Data2, key->fmtid.Data3, key->fmtid.Data4[0], key->fmtid.Data4[1], key->fmtid.Data4[2],
              key->fmtid.Data4[3], key->fmtid.Data4[4], key->fmtid.Data4[5], key->fmtid.Data4[6], key->fmtid.Data4[7], key->pid );
    return buffer;
}

static BOOL validate_device_id( const WCHAR *id )
{
    const WCHAR *p;
    UINT len = 0, slashes = 0, seg_len = 0;

    if (!id || !*id) return FALSE;
    for (p = id; *p; p++, len++)
    {
        if (len >= MAX_DEVICE_ID_LEN - 1) return FALSE;
        if (*p < 0x21 || *p > 0x7f || *p == ',') return FALSE;
        if (*p == '\\')
        {
            if (!seg_len) return FALSE;
            slashes++;
            seg_len = 0;
        }
        else
        {
            seg_len++;
        }
    }
    return slashes == 2 && seg_len > 0;
}

static const WCHAR control_classW[]  = L"System\\CurrentControlSet\\Control\\Class\\";
static const WCHAR device_classesW[] = L"System\\CurrentControlSet\\Control\\DeviceClasses\\";
static const WCHAR enum_rootW[]      = L"System\\CurrentControlSet\\Enum\\";

static struct key_cache
{
    HKEY root;
    const WCHAR *prefix;
    UINT prefix_len;
    HKEY hkey;
} cache[] =
{
    { HKEY_LOCAL_MACHINE, control_classW, ARRAY_SIZE(control_classW) - 1, (HKEY)-1 },
    { HKEY_LOCAL_MACHINE, device_classesW, ARRAY_SIZE(device_classesW) - 1, (HKEY)-1 },
    { HKEY_LOCAL_MACHINE, enum_rootW, ARRAY_SIZE(enum_rootW) - 1, (HKEY)-1 },
};

static HKEY cache_root_key( HKEY root, const WCHAR *key, const WCHAR **path )
{
    struct key_cache *entry;
    HKEY hkey;

    for (entry = cache; entry < cache + ARRAY_SIZE(cache); entry++)
    {
        if (entry->root != root) continue;
        if (wcsnicmp( key, entry->prefix, entry->prefix_len )) continue;
        if (path) *path = key + entry->prefix_len;

        if (entry->hkey != (HKEY)-1 || RegOpenKeyExW( root, entry->prefix, 0, KEY_ALL_ACCESS, &hkey )) return entry->hkey;
        if (InterlockedCompareExchangePointer( (void *)&entry->hkey, hkey, (HKEY)-1 ) != (HKEY)-1) RegCloseKey( hkey );
        return entry->hkey;
    }

    if (path) *path = key;
    return root;
}

static LSTATUS open_key( HKEY root, const WCHAR *key, REGSAM access, BOOL open, HKEY *hkey )
{
    LSTATUS err;

    if ((root = cache_root_key( root, key, &key )) == (HKEY)-1) return ERROR_FILE_NOT_FOUND;
    if (open) return RegOpenKeyExW( root, key, 0, access, hkey );

    err = RegCreateKeyExW( root, key, 0, NULL, 0, access, NULL, hkey, NULL );
    if (err == ERROR_CHILD_MUST_BE_VOLATILE) err = RegCreateKeyExW( root, key, 0, NULL, REG_OPTION_VOLATILE, access, NULL, hkey, NULL );
    return err;
}

static LSTATUS query_value( HKEY hkey, const WCHAR *value, WCHAR *buffer, DWORD len )
{
    return RegQueryValueExW( hkey, value, NULL, NULL, (BYTE *)buffer, &len );
}

static LSTATUS query_reg_string_buf( HKEY hkey, const WCHAR *value, WCHAR *buffer, DWORD chars )
{
    DWORD bytes = chars * sizeof(WCHAR), end;
    LSTATUS err = RegQueryValueExW( hkey, value, NULL, NULL, (BYTE *)buffer, &bytes );
    if (!err)
    {
        end = bytes / sizeof(WCHAR);
        if (end >= chars) end = chars - 1;
        buffer[end] = 0;
    }
    return err;
}

static LSTATUS open_enum_key( HKEY root, const WCHAR *key, REGSAM access, BOOL open, HKEY *hkey )
{
    WCHAR path[MAX_PATH * 2];
    swprintf( path, ARRAY_SIZE(path), L"%s%s", enum_rootW, key );
    return open_key( root, path, access, open, hkey );
}

static LSTATUS open_class_key( HKEY root, const WCHAR *key, REGSAM access, BOOL open, HKEY *hkey )
{
    WCHAR path[MAX_PATH * 2];
    swprintf( path, ARRAY_SIZE(path), L"%s%s", control_classW, key );
    return open_key( root, path, access, open, hkey );
}

static LSTATUS open_device_classes_key( HKEY root, const WCHAR *key, REGSAM access, BOOL open, HKEY *hkey )
{
    WCHAR path[MAX_PATH * 2];
    swprintf( path, ARRAY_SIZE(path), L"%s%s", device_classesW, key );
    return open_key( root, path, access, open, hkey );
}

static ULONG get_current_hw_profile( void )
{
    DWORD profile = 1, size = sizeof(profile);
    if (!RegGetValueW( HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Control\\IDConfigDB",
                       L"CurrentConfig", RRF_RT_REG_DWORD, NULL, &profile, &size ) && profile && profile <= 9999)
        return profile;
    return 1;
}

LSTATUS init_property( struct property *prop, const DEVPROPKEY *key, DEVPROPTYPE *type, void *buffer, DWORD *size, BOOL binary )
{
    if (!key) return ERROR_INVALID_PARAMETER;
    if (!(prop->type = type) || !(prop->size = size)) return ERROR_INVALID_USER_BUFFER;
    if (!(prop->buffer = buffer) && (*prop->size)) return ERROR_INVALID_USER_BUFFER;
    prop->flags = binary ? PROP_FLAG_BINARY : 0;
    prop->key = *key;
    prop->reg_type = NULL;
    return ERROR_SUCCESS;
}

static LSTATUS init_registry_property( struct property *prop, const DEVPROPKEY *base, UINT property, DWORD *type, void *buffer, DWORD *size, BOOL ansi )
{
    if (!(prop->size = size)) return ERROR_INVALID_USER_BUFFER;
    if (!(prop->buffer = buffer) && (*prop->size)) return ERROR_INVALID_USER_BUFFER;
    prop->type = NULL;
    prop->flags = ansi ? PROP_FLAG_ANSI : 0;
    memcpy( &prop->key, base, sizeof(prop->key) );
    prop->key.pid = property + 1;
    prop->reg_type = type;
    return ERROR_SUCCESS;
}

static DWORD devprop_type_to_reg_type( const DEVPROPKEY *key, DEVPROPTYPE type )
{
    switch (type)
    {
    case DEVPROP_TYPE_STRING:
    case DEVPROP_TYPE_STRING_INDIRECT:
    case DEVPROP_TYPE_SECURITY_DESCRIPTOR_STRING:
        return REG_SZ;
    case DEVPROP_TYPE_STRING_LIST:
        return REG_MULTI_SZ;
    case DEVPROP_TYPE_UINT32:
    case DEVPROP_TYPE_INT32:
    case DEVPROP_TYPE_BOOLEAN:
        return REG_DWORD;
    case DEVPROP_TYPE_GUID:
        if (key && !memcmp( key, &DEVPKEY_Device_BusTypeGuid, sizeof(*key) ))
            return REG_BINARY;
        return REG_SZ;
    default:
        return REG_BINARY;
    }
}

static DEVPROPTYPE reg_type_to_devprop_type( DWORD reg_type )
{
    if ((reg_type & 0xffff0000) == 0xffff0000) return reg_type & 0xffff;
    switch (reg_type)
    {
    case REG_SZ:
    case REG_EXPAND_SZ: return DEVPROP_TYPE_STRING;
    case REG_MULTI_SZ:  return DEVPROP_TYPE_STRING_LIST;
    case REG_DWORD:     return DEVPROP_TYPE_UINT32;
    case REG_BINARY:    return DEVPROP_TYPE_BINARY;
    default:            return DEVPROP_TYPE_BINARY;
    }
}

static LSTATUS return_property_ex( struct property *prop, DEVPROPTYPE type, DWORD reg_type, const void *buffer, UINT size )
{
    LSTATUS err = (prop->buffer && *prop->size >= size) ? ERROR_SUCCESS : ERROR_MORE_DATA;
    if (!err && size) memcpy( prop->buffer, buffer, size );
    *prop->size = size;
    if (prop->type) *prop->type = type;
    if (prop->reg_type) *prop->reg_type = reg_type;
    return err;
}

static LSTATUS return_property( struct property *prop, DEVPROPTYPE type, const void *buffer, UINT size )
{
    return return_property_ex( prop, type, devprop_type_to_reg_type( &prop->key, type ), buffer, size );
}

static LSTATUS return_property_bool( struct property *prop, DEVPROP_BOOLEAN value )
{
    if (!(prop->flags & PROP_FLAG_BINARY))
    {
        DWORD dw = value ? 1 : 0;
        return return_property_ex( prop, DEVPROP_TYPE_BOOLEAN, REG_DWORD, &dw, sizeof(dw) );
    }
    return return_property_ex( prop, DEVPROP_TYPE_BOOLEAN, REG_DWORD, &value, sizeof(value) );
}

static LSTATUS return_property_string_type( struct property *prop, DEVPROPTYPE type, const WCHAR *value )
{
    const WCHAR *expanded = value;

    if (!(prop->flags & PROP_FLAG_RAW) && value[0] == '@')
    {
        const WCHAR *semi = wcschr( value, ';' );
        if (semi) expanded = semi + 1;
        if (type == DEVPROP_TYPE_STRING_INDIRECT) type = DEVPROP_TYPE_STRING;
    }
    else if (!(prop->flags & PROP_FLAG_RAW) && type == DEVPROP_TYPE_STRING_INDIRECT)
    {
        type = DEVPROP_TYPE_STRING;
    }

    if (prop->flags & PROP_FLAG_ANSI)
    {
        int needed = WideCharToMultiByte( CP_ACP, 0, expanded, -1, NULL, 0, NULL, NULL );
        LSTATUS err;

        if (needed <= 0) return ERROR_INVALID_DATA;
        if (prop->buffer && *prop->size >= (DWORD)needed)
        {
            WideCharToMultiByte( CP_ACP, 0, expanded, -1, prop->buffer, *prop->size, NULL, NULL );
            err = ERROR_SUCCESS;
        }
        else
            err = ERROR_MORE_DATA;
        *prop->size = needed;
        if (prop->type) *prop->type = type;
        if (prop->reg_type) *prop->reg_type = REG_SZ;
        return err;
    }

    return return_property_ex( prop, type, REG_SZ, expanded, (wcslen( expanded ) + 1) * sizeof(WCHAR) );
}

static LSTATUS return_property_string( struct property *prop, const WCHAR *value )
{
    return return_property_string_type( prop, DEVPROP_TYPE_STRING, value );
}

static LSTATUS return_property_multisz( struct property *prop, const WCHAR *value, DWORD byte_size )
{
    if (prop->flags & PROP_FLAG_ANSI)
    {
        int wchar_count = byte_size / sizeof(WCHAR);
        int needed = wchar_count ? WideCharToMultiByte( CP_ACP, 0, value, wchar_count, NULL, 0, NULL, NULL ) : 0;
        LSTATUS err;

        if (prop->buffer && *prop->size >= (DWORD)needed)
        {
            if (needed) WideCharToMultiByte( CP_ACP, 0, value, wchar_count, prop->buffer, *prop->size, NULL, NULL );
            err = ERROR_SUCCESS;
        }
        else
            err = ERROR_MORE_DATA;
        *prop->size = needed;
        if (prop->type) *prop->type = DEVPROP_TYPE_STRING_LIST;
        if (prop->reg_type) *prop->reg_type = REG_MULTI_SZ;
        return err;
    }

    return return_property_ex( prop, DEVPROP_TYPE_STRING_LIST, REG_MULTI_SZ, value, byte_size );
}

static SECURITY_INFORMATION get_sd_security_info( PSECURITY_DESCRIPTOR sd )
{
    SECURITY_INFORMATION si = 0;
    BOOL present = FALSE, defaulted = FALSE;
    PSID sid = NULL;
    PACL acl = NULL;

    if (GetSecurityDescriptorOwner( sd, &sid, &defaulted ) && sid)
        si |= OWNER_SECURITY_INFORMATION;
    if (GetSecurityDescriptorGroup( sd, &sid, &defaulted ) && sid)
        si |= GROUP_SECURITY_INFORMATION;
    if (GetSecurityDescriptorDacl( sd, &present, &acl, &defaulted ) && present)
        si |= DACL_SECURITY_INFORMATION;
    if (GetSecurityDescriptorSacl( sd, &present, &acl, &defaulted ) && present)
        si |= SACL_SECURITY_INFORMATION;
    return si;
}

static LSTATUS query_security_sds_from_sd( const void *sd, struct property *prop )
{
    SECURITY_INFORMATION si;
    WCHAR *sddl = NULL;
    LSTATUS err;

    if (!sd || !IsValidSecurityDescriptor( (PSECURITY_DESCRIPTOR)sd ))
        return ERROR_INVALID_DATA;

    si = get_sd_security_info( (PSECURITY_DESCRIPTOR)sd );
    if (!ConvertSecurityDescriptorToStringSecurityDescriptorW( (PSECURITY_DESCRIPTOR)sd, SDDL_REVISION_1, si, &sddl, NULL ))
        return GetLastError();

    err = return_property_string_type( prop, DEVPROP_TYPE_SECURITY_DESCRIPTOR_STRING, sddl );
    LocalFree( sddl );
    return err;
}

static LSTATUS query_property( HKEY root, const WCHAR *prefix, DEVPROPTYPE expected_type, struct property *prop )
{
    WCHAR path[MAX_PATH];
    ULONG reg_type = 0, raw_size = 0;
    DEVPROPTYPE type;
    BYTE *raw = NULL;
    LSTATUS err;
    HKEY hkey;

    if ((err = open_key( root, propkey_string( &prop->key, prefix, path, ARRAY_SIZE(path) ), KEY_QUERY_VALUE, TRUE, &hkey )))
        return err == ERROR_FILE_NOT_FOUND ? ERROR_NOT_FOUND : err;

    err = RegQueryValueExW( hkey, NULL, NULL, &reg_type, NULL, &raw_size );
    if (!err && raw_size)
    {
        if (raw_size > 0x7fffffff)
            err = ERROR_OUTOFMEMORY;
        else if (!(raw = calloc( 1, raw_size + 2 * sizeof(WCHAR) )))
            err = ERROR_OUTOFMEMORY;
        else
        {
            DWORD buf_size = raw_size;
            err = RegQueryValueExW( hkey, NULL, NULL, &reg_type, raw, &buf_size );
            if (!err) raw_size = buf_size;
        }
    }
    RegCloseKey( hkey );

    if (err)
    {
        free( raw );
        return err == ERROR_FILE_NOT_FOUND ? ERROR_NOT_FOUND : err;
    }

    type = expected_type != DEVPROP_TYPE_EMPTY ? expected_type : reg_type_to_devprop_type( reg_type );
    if (reg_type == (0xffff0000 | DEVPROP_TYPE_STRING_INDIRECT)) type = DEVPROP_TYPE_STRING_INDIRECT;

    if (type == DEVPROP_TYPE_STRING || type == DEVPROP_TYPE_STRING_INDIRECT || type == DEVPROP_TYPE_SECURITY_DESCRIPTOR_STRING)
    {
        err = return_property_string_type( prop, type, raw ? (const WCHAR *)raw : L"" );
    }
    else if (type == DEVPROP_TYPE_STRING_LIST)
    {
        err = return_property_multisz( prop, raw ? (const WCHAR *)raw : L"", raw_size );
    }
    else if (type == DEVPROP_TYPE_BOOLEAN)
    {
        DEVPROP_BOOLEAN bval = DEVPROP_FALSE;
        if (raw && raw_size == 1) bval = raw[0] ? DEVPROP_TRUE : DEVPROP_FALSE;
        else if (raw && raw_size == sizeof(DWORD)) bval = *(DWORD *)raw ? DEVPROP_TRUE : DEVPROP_FALSE;
        err = return_property_bool( prop, bval );
    }
    else if (type == DEVPROP_TYPE_GUID && !(prop->flags & PROP_FLAG_BINARY))
    {
        if (!memcmp( &prop->key, &DEVPKEY_Device_BusTypeGuid, sizeof(prop->key) ))
            err = return_property_ex( prop, type, REG_BINARY, raw, raw_size );
        else if (raw && raw_size == sizeof(GUID))
        {
            WCHAR gbuf[39];
            guid_string( (const GUID *)raw, gbuf, ARRAY_SIZE(gbuf) );
            err = return_property_string_type( prop, DEVPROP_TYPE_STRING, gbuf );
        }
        else
            err = return_property_ex( prop, type, REG_SZ, raw, raw_size );
    }
    else
    {
        err = return_property_ex( prop, type, devprop_type_to_reg_type( &prop->key, type ), raw, raw_size );
    }

    free( raw );
    return err;
}

static LSTATUS set_property_value( HKEY root, const WCHAR *prefix, const DEVPROPKEY *key, DEVPROPTYPE type,
                                   const BYTE *buffer, DWORD size )
{
    WCHAR path[MAX_PATH];
    LSTATUS err;
    HKEY hkey;

    propkey_string( key, prefix, path, ARRAY_SIZE(path) );
    if (type == DEVPROP_TYPE_EMPTY)
    {
        err = RegDeleteKeyW( root, path );
        if (err == ERROR_FILE_NOT_FOUND) err = ERROR_SUCCESS;
        return err;
    }

    if ((err = open_key( root, path, KEY_SET_VALUE, FALSE, &hkey )))
        return err;
    err = RegSetValueExW( hkey, NULL, 0, 0xffff0000 | (type & 0xffff), buffer, size );
    RegCloseKey( hkey );
    return err;
}

static LSTATUS query_named_property( HKEY hkey, const WCHAR *nameW, DEVPROPTYPE type, struct property *prop )
{
    DWORD reg_type = 0, raw_size = 0;
    BYTE *raw = NULL;
    LSTATUS err;

    err = RegQueryValueExW( hkey, nameW, NULL, &reg_type, NULL, &raw_size );
    if (err) return err == ERROR_FILE_NOT_FOUND ? ERROR_NOT_FOUND : err;

    if (raw_size)
    {
        DWORD buf_size = raw_size;
        if (raw_size > 0x7fffffff) return ERROR_OUTOFMEMORY;
        if (!(raw = calloc( 1, raw_size + 2 * sizeof(WCHAR) ))) return ERROR_OUTOFMEMORY;
        err = RegQueryValueExW( hkey, nameW, NULL, &reg_type, raw, &buf_size );
        if (err)
        {
            free( raw );
            return err == ERROR_FILE_NOT_FOUND ? ERROR_NOT_FOUND : err;
        }
        raw_size = buf_size;
    }

    if (type == DEVPROP_TYPE_GUID && (prop->flags & PROP_FLAG_BINARY))
    {
        GUID guid;
        if (reg_type == REG_BINARY && raw && raw_size == sizeof(GUID))
        {
            memcpy( &guid, raw, sizeof(GUID) );
            err = return_property_ex( prop, DEVPROP_TYPE_GUID, REG_BINARY, &guid, sizeof(guid) );
        }
        else if (raw && !guid_from_string( (const WCHAR *)raw, &guid ))
        {
            err = return_property_ex( prop, DEVPROP_TYPE_GUID, REG_SZ, &guid, sizeof(guid) );
        }
        else
            err = ERROR_INVALID_DATA;
    }
    else if (type == DEVPROP_TYPE_BOOLEAN && (prop->flags & PROP_FLAG_BINARY))
    {
        DEVPROP_BOOLEAN bval = DEVPROP_FALSE;
        if (reg_type == REG_DWORD && raw && raw_size >= sizeof(DWORD))
            bval = *(DWORD *)raw ? DEVPROP_TRUE : DEVPROP_FALSE;
        else if ((reg_type == REG_SZ || reg_type == REG_EXPAND_SZ) && raw)
        {
            const WCHAR *s = (const WCHAR *)raw;
            bval = (s[0] && wcscmp( s, L"0" )) ? DEVPROP_TRUE : DEVPROP_FALSE;
        }
        else if (raw && raw_size >= 1)
            bval = raw[0] ? DEVPROP_TRUE : DEVPROP_FALSE;
        err = return_property_bool( prop, bval );
    }
    else if (reg_type == REG_SZ || reg_type == REG_EXPAND_SZ)
    {
        err = return_property_string_type( prop, type, raw ? (const WCHAR *)raw : L"" );
    }
    else if (reg_type == REG_MULTI_SZ)
    {
        err = return_property_multisz( prop, raw ? (const WCHAR *)raw : L"", raw_size );
    }
    else
    {
        err = return_property_ex( prop, type, reg_type, raw, raw_size );
    }

    free( raw );
    return err;
}

static LSTATUS enum_objects_sizeW( HKEY hkey, const void *object, const WCHAR *path, UINT path_len, void *context )
{
    ULONG *total = context;
    *total += path_len;
    return ERROR_SUCCESS;
}

static LSTATUS enum_objects_sizeA( HKEY hkey, const void *object, const WCHAR *path, UINT path_len, void *context )
{
    ULONG *total = context;
    *total += WideCharToMultiByte( CP_ACP, 0, path, path_len, NULL, 0, NULL, NULL );
    return ERROR_SUCCESS;
}

struct enum_objects_append_params
{
    WCHAR *buffer;
    UINT len;
};

static LSTATUS enum_objects_append( HKEY hkey, const void *object, const WCHAR *path, UINT path_len, void *context )
{
    struct enum_objects_append_params *params = context;

    if (path_len > params->len) return ERROR_MORE_DATA;
    memcpy( params->buffer, path, path_len * sizeof(WCHAR) );
    params->buffer += path_len;
    params->len -= path_len;

    return ERROR_SUCCESS;
}

struct propkey_list
{
    DEVPROPKEY *keys;
    ULONG count;
    ULONG capacity;
};

static LSTATUS propkey_list_add( struct propkey_list *list, const DEVPROPKEY *key )
{
    ULONG i;

    for (i = 0; i < list->count; i++)
        if (!memcmp( &list->keys[i], key, sizeof(*key) )) return ERROR_SUCCESS;

    if (list->count == list->capacity)
    {
        ULONG new_cap = max( 16, list->capacity * 2 );
        DEVPROPKEY *tmp = realloc( list->keys, new_cap * sizeof(*tmp) );
        if (!tmp) return ERROR_OUTOFMEMORY;
        list->keys = tmp;
        list->capacity = new_cap;
    }

    list->keys[list->count++] = *key;
    return ERROR_SUCCESS;
}

static void enum_properties_subkey( HKEY parent_key, const WCHAR *subpath, struct propkey_list *list )
{
    HKEY props_key, fmtid_key;
    WCHAR fmtid_name[64], pid_name[32];
    ULONG i, j;

    if (open_key( parent_key, subpath, KEY_ENUMERATE_SUB_KEYS, TRUE, &props_key ))
        return;

    for (i = 0; !RegEnumKeyW( props_key, i, fmtid_name, ARRAY_SIZE(fmtid_name) ); i++)
    {
        DEVPROPKEY key;

        if (guid_from_string( fmtid_name, &key.fmtid )) continue;
        if (open_key( props_key, fmtid_name, KEY_ENUMERATE_SUB_KEYS, TRUE, &fmtid_key )) continue;

        for (j = 0; !RegEnumKeyW( fmtid_key, j, pid_name, ARRAY_SIZE(pid_name) ); j++)
        {
            WCHAR *end;
            ULONG pid = wcstoul( pid_name, &end, 16 );
            if (end != pid_name && !*end)
            {
                key.pid = pid;
                propkey_list_add( list, &key );
            }
        }
        RegCloseKey( fmtid_key );
    }
    RegCloseKey( props_key );
}

static LSTATUS propkey_list_finish( struct propkey_list *list, DEVPROPKEY *buffer, ULONG *size )
{
    ULONG capacity = *size;
    LSTATUS err = ERROR_SUCCESS;

    *size = list->count;
    if (!buffer || capacity < list->count)
        err = ERROR_MORE_DATA;
    else if (list->count)
        memcpy( buffer, list->keys, list->count * sizeof(DEVPROPKEY) );

    free( list->keys );
    return err;
}

struct property_desc
{
    const DEVPROPKEY *key;
    DEVPROPTYPE       type;
    const WCHAR      *name;
    BOOL              in_props_subkey;
};

static const struct property_desc class_properties[] =
{
    { &DEVPKEY_DeviceClass_ClassName,          DEVPROP_TYPE_STRING,                     L"Class",                 FALSE },
    { &DEVPKEY_DeviceClass_Name,               DEVPROP_TYPE_STRING,                     L"",                      FALSE },
    /* ansi-compatible CM_CRP properties */
    { &DEVPKEY_DeviceClass_UpperFilters,       DEVPROP_TYPE_STRING_LIST,                L"UpperFilters",          FALSE },
    { &DEVPKEY_DeviceClass_LowerFilters,       DEVPROP_TYPE_STRING_LIST,                L"LowerFilters",          FALSE },
    { &DEVPKEY_DeviceClass_Security,           DEVPROP_TYPE_SECURITY_DESCRIPTOR,        L"Security",              TRUE  },
    { &DEVPKEY_DeviceClass_SecuritySDS,        DEVPROP_TYPE_SECURITY_DESCRIPTOR_STRING, NULL,                     TRUE  },
    { &DEVPKEY_DeviceClass_DevType,            DEVPROP_TYPE_UINT32,                     L"DeviceType",            TRUE  },
    { &DEVPKEY_DeviceClass_Exclusive,          DEVPROP_TYPE_BOOLEAN,                    L"Exclusive",             TRUE  },
    { &DEVPKEY_DeviceClass_Characteristics,    DEVPROP_TYPE_UINT32,                     L"DeviceCharacteristics", TRUE  },
    /* unicode-only properties */
    { &DEVPKEY_DeviceClass_Icon,               DEVPROP_TYPE_STRING,                     L"Icon",                  FALSE },
    { &DEVPKEY_DeviceClass_ClassInstaller,     DEVPROP_TYPE_STRING,                     L"Installer32",           FALSE },
    { &DEVPKEY_DeviceClass_PropPageProvider,   DEVPROP_TYPE_STRING,                     L"EnumPropPages32",       FALSE },
    { &DEVPKEY_DeviceClass_NoInstallClass,     DEVPROP_TYPE_BOOLEAN,                    L"NoInstallClass",        FALSE },
    { &DEVPKEY_DeviceClass_NoDisplayClass,     DEVPROP_TYPE_BOOLEAN,                    L"NoDisplayClass",        FALSE },
    { &DEVPKEY_DeviceClass_SilentInstall,      DEVPROP_TYPE_BOOLEAN,                    L"SilentInstall",         FALSE },
    { &DEVPKEY_DeviceClass_NoUseClass,         DEVPROP_TYPE_BOOLEAN,                    L"NoUseClass",            FALSE },
    { &DEVPKEY_DeviceClass_DefaultService,     DEVPROP_TYPE_STRING,                     L"DefaultService",        FALSE },
    { &DEVPKEY_DeviceClass_IconPath,           DEVPROP_TYPE_STRING_LIST,                L"IconPath",              FALSE },
    { &DEVPKEY_NAME,                           DEVPROP_TYPE_STRING,                     L"",                      FALSE },
    { &DEVPKEY_DeviceClass_DHPRebalanceOptOut, DEVPROP_TYPE_BOOLEAN,                    NULL,                     FALSE },
    { &DEVPKEY_DeviceClass_ClassCoInstallers,  DEVPROP_TYPE_STRING_LIST,                NULL,                     FALSE },
};

static LSTATUS query_class_security_sd( HKEY class_key, BYTE **out_sd, DWORD *out_size )
{
    HKEY props_key;
    DWORD size = 0;
    BYTE *buf;
    LSTATUS err;

    *out_sd = NULL;
    *out_size = 0;

    if (!(err = open_key( class_key, L"Properties", KEY_QUERY_VALUE, TRUE, &props_key )))
    {
        err = RegQueryValueExW( props_key, L"Security", NULL, NULL, NULL, &size );
        if (!err && size)
        {
            if (!(buf = malloc( size ))) err = ERROR_OUTOFMEMORY;
            else if ((err = RegQueryValueExW( props_key, L"Security", NULL, NULL, buf, &size ))) free( buf );
            else { *out_sd = buf; *out_size = size; }
        }
        RegCloseKey( props_key );
        if (!err && *out_sd) return ERROR_SUCCESS;
    }

    {
        WCHAR path[MAX_PATH];
        HKEY key;
        propkey_string( &DEVPKEY_DeviceClass_Security, L"Properties\\", path, ARRAY_SIZE(path) );
        if (!(err = open_key( class_key, path, KEY_QUERY_VALUE, TRUE, &key )))
        {
            size = 0;
            err = RegQueryValueExW( key, NULL, NULL, NULL, NULL, &size );
            if (!err && size)
            {
                if (!(buf = malloc( size ))) err = ERROR_OUTOFMEMORY;
                else if ((err = RegQueryValueExW( key, NULL, NULL, NULL, buf, &size ))) free( buf );
                else { *out_sd = buf; *out_size = size; }
            }
            RegCloseKey( key );
            if (!err && *out_sd) return ERROR_SUCCESS;
        }
    }

    return ERROR_NOT_FOUND;
}

static LSTATUS query_class_property( HKEY hkey, const GUID *class_guid, BOOL is_interface, struct property *prop )
{
    UINT i;
    LSTATUS err;

    if (is_interface)
    {
        if (!memcmp( &DEVPKEY_DeviceInterfaceClass_DefaultInterface, &prop->key, sizeof(prop->key) ))
            return query_named_property( hkey, L"Default", DEVPROP_TYPE_STRING, prop );
        return query_property( hkey, L"Properties\\", DEVPROP_TYPE_EMPTY, prop );
    }

    if (!memcmp( &DEVPKEY_DeviceClass_SecuritySDS, &prop->key, sizeof(prop->key) ))
    {
        BYTE *sd = NULL;
        DWORD sd_size = 0;
        if ((err = query_class_security_sd( hkey, &sd, &sd_size ))) return err;
        err = query_security_sds_from_sd( sd, prop );
        free( sd );
        return err;
    }

    if (!memcmp( &DEVPKEY_DeviceClass_ClassCoInstallers, &prop->key, sizeof(prop->key) ) && class_guid)
    {
        HKEY coinst_key;
        WCHAR guid_buf[39];
        if (!RegOpenKeyExW( HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Control\\CoDeviceInstallers",
                            0, KEY_QUERY_VALUE, &coinst_key ))
        {
            guid_string( class_guid, guid_buf, ARRAY_SIZE(guid_buf) );
            err = query_named_property( coinst_key, guid_buf, DEVPROP_TYPE_STRING_LIST, prop );
            RegCloseKey( coinst_key );
            if (err != ERROR_NOT_FOUND) return err;
        }
        return query_property( hkey, L"Properties\\", DEVPROP_TYPE_STRING_LIST, prop );
    }

    for (i = 0; i < ARRAY_SIZE(class_properties); i++)
    {
        const struct property_desc *desc = class_properties + i;
        if (memcmp( desc->key, &prop->key, sizeof(prop->key) )) continue;
        if (desc->in_props_subkey && desc->name)
        {
            HKEY props_key;
            if (!open_key( hkey, L"Properties", KEY_QUERY_VALUE, TRUE, &props_key ))
            {
                err = query_named_property( props_key, desc->name, desc->type, prop );
                RegCloseKey( props_key );
                if (err != ERROR_NOT_FOUND) return err;
            }
            return query_property( hkey, L"Properties\\", desc->type, prop );
        }
        if (!desc->name) return query_property( hkey, L"Properties\\", desc->type, prop );
        err = query_named_property( hkey, desc->name, desc->type, prop );
        if (err == ERROR_NOT_FOUND)
            err = query_property( hkey, L"Properties\\", desc->type, prop );
        return err;
    }

    if (!memcmp( &DEVPKEY_DeviceClass_UpperFilters, &prop->key, sizeof(prop->key.fmtid) ))
    {
        FIXME( "property %#lx not implemented\n", prop->key.pid - 1 );
        return ERROR_UNKNOWN_PROPERTY;
    }

    return query_property( hkey, L"Properties\\", DEVPROP_TYPE_EMPTY, prop );
}

static LSTATUS get_class_property( const GUID *class, BOOL is_interface, struct property *prop )
{
    WCHAR path[39];
    LSTATUS err;
    HKEY hkey;

    guid_string( class, path, ARRAY_SIZE(path) );
    if (is_interface)
        err = open_device_classes_key( HKEY_LOCAL_MACHINE, path, KEY_QUERY_VALUE, TRUE, &hkey );
    else
        err = open_class_key( HKEY_LOCAL_MACHINE, path, KEY_QUERY_VALUE, TRUE, &hkey );

    if (!err)
    {
        err = query_class_property( hkey, class, is_interface, prop );
        RegCloseKey( hkey );
    }

    if (err && err != ERROR_MORE_DATA) *prop->size = 0;
    return err;
}

static LSTATUS enum_class_property_keys( HKEY hkey, const GUID *class_guid, BOOL is_interface, DEVPROPKEY *buffer, ULONG *size )
{
    struct propkey_list list = {0};
    HKEY props_key = NULL;
    BOOL has_security = FALSE;
    UINT i;

    if (is_interface)
    {
        if (!RegQueryValueExW( hkey, L"Default", NULL, NULL, NULL, NULL ))
            propkey_list_add( &list, &DEVPKEY_DeviceInterfaceClass_DefaultInterface );
        enum_properties_subkey( hkey, L"Properties", &list );
        return propkey_list_finish( &list, buffer, size );
    }

    open_key( hkey, L"Properties", KEY_QUERY_VALUE, TRUE, &props_key );

    for (i = 0; i < ARRAY_SIZE(class_properties); i++)
    {
        const struct property_desc *desc = class_properties + i;

        if (!memcmp( desc->key, &DEVPKEY_DeviceClass_SecuritySDS, sizeof(DEVPROPKEY) ))
            continue; /* emitted after DEVPKEY_NAME if Security exists */

        if (desc->in_props_subkey && desc->name)
        {
            if (props_key && !RegQueryValueExW( props_key, desc->name, NULL, NULL, NULL, NULL ))
            {
                propkey_list_add( &list, desc->key );
                if (!memcmp( desc->key, &DEVPKEY_DeviceClass_Security, sizeof(DEVPROPKEY) ))
                    has_security = TRUE;
            }
        }
        else if (desc->name && !RegQueryValueExW( hkey, desc->name, NULL, NULL, NULL, NULL ))
        {
            propkey_list_add( &list, desc->key );
        }
    }

    if (props_key) RegCloseKey( props_key );

    if (has_security)
        propkey_list_add( &list, &DEVPKEY_DeviceClass_SecuritySDS );

    enum_properties_subkey( hkey, L"Properties", &list );

    if (class_guid)
    {
        HKEY coinst_key;
        WCHAR guid_buf[39];
        if (!RegOpenKeyExW( HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Control\\CoDeviceInstallers",
                            0, KEY_QUERY_VALUE, &coinst_key ))
        {
            guid_string( class_guid, guid_buf, ARRAY_SIZE(guid_buf) );
            if (!RegQueryValueExW( coinst_key, guid_buf, NULL, NULL, NULL, NULL ))
                propkey_list_add( &list, &DEVPKEY_DeviceClass_ClassCoInstallers );
            RegCloseKey( coinst_key );
        }
    }

    return propkey_list_finish( &list, buffer, size );
}

static LSTATUS get_class_property_keys( const GUID *class, BOOL is_interface, DEVPROPKEY *buffer, ULONG *size )
{
    WCHAR path[39];
    LSTATUS err;
    HKEY hkey;

    guid_string( class, path, ARRAY_SIZE(path) );
    if (is_interface)
        err = open_device_classes_key( HKEY_LOCAL_MACHINE, path, KEY_QUERY_VALUE | KEY_ENUMERATE_SUB_KEYS, TRUE, &hkey );
    else
        err = open_class_key( HKEY_LOCAL_MACHINE, path, KEY_QUERY_VALUE | KEY_ENUMERATE_SUB_KEYS, TRUE, &hkey );
    if (err) return err;

    err = enum_class_property_keys( hkey, class, is_interface, buffer, size );
    RegCloseKey( hkey );
    return err;
}

LSTATUS init_device_interface( struct device_interface *iface, const WCHAR *name )
{
    WCHAR *tmp;
    UINT len;

    if (!name || wcsncmp( name, L"\\\\?\\", 4 )) return ERROR_FILE_NOT_FOUND;
    len = swprintf( iface->name, MAX_PATH, L"##?#%s", name + 4 );

    if ((tmp = wcschr( iface->name, '\\' ))) *tmp++ = 0;
    else tmp = iface->name + len;
    swprintf( iface->refstr, MAX_PATH, L"#%s", tmp );

    if (!(tmp = wcsrchr( iface->name, '#' ))) return ERROR_FILE_NOT_FOUND;
    if (wcslen( tmp + 1 ) != 38) return ERROR_INVALID_DATA;
    return guid_from_string( wcscpy( iface->class, tmp + 1 ), &iface->class_guid );
}

LSTATUS open_device_interface_key( const struct device_interface *iface, REGSAM access, BOOL open, HKEY *hkey )
{
    WCHAR path[MAX_PATH];
    swprintf( path, ARRAY_SIZE(path), L"%s\\%s", iface->class, iface->name );
    return open_device_classes_key( HKEY_LOCAL_MACHINE, path, access, open, hkey );
}

static DEVPROP_BOOLEAN device_interface_enabled( HKEY hkey, const struct device_interface *iface )
{
    DWORD linked, linked_size = sizeof(linked);
    WCHAR control[MAX_PATH];

    swprintf( control, ARRAY_SIZE(control), L"%s\\Control", iface->refstr );
    if (RegGetValueW( hkey, control, L"Linked", RRF_RT_DWORD, NULL, &linked, &linked_size )) return DEVPROP_FALSE;
    return linked ? DEVPROP_TRUE : DEVPROP_FALSE;
}

static LSTATUS enum_class_device_interfaces( HKEY root, struct device_interface *iface, DEVINSTID_W instance_id, BOOL all,
                                             enum_objects_cb callback, void *context )
{
    LSTATUS err = ERROR_SUCCESS;
    HKEY iface_key;
    UINT i, j;

    for (i = 0; !err && !(err = RegEnumKeyW( root, i, iface->name, ARRAY_SIZE(iface->name) )); i++)
    {
        WCHAR *tmp, instance[MAX_PATH], path[MAX_PATH];

        if ((err = open_key( root, iface->name, KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE, TRUE, &iface_key ))) continue;

        if (!(err = query_value( iface_key, L"DeviceInstance", instance, sizeof(instance) )) &&
            (!instance_id || !wcsicmp( instance_id, instance )))
        {
            for (tmp = wcschr( instance, '\\' ); tmp; tmp = wcschr( tmp, '\\' )) *tmp = '#';
            for (j = 0; !err && !(err = RegEnumKeyW( iface_key, j, iface->refstr, ARRAY_SIZE(iface->refstr) )); j++)
            {
                ULONG len;
                if (iface->refstr[0] != '#') continue;
                len = swprintf( path, ARRAY_SIZE(path), L"\\\\?\\%s#%s", instance, iface->class );
                if (iface->refstr[1]) len += swprintf( path + len, ARRAY_SIZE(path) - len, L"\\%s", iface->refstr + 1 );
                if (all || device_interface_enabled( iface_key, iface )) err = callback( iface_key, iface, path, len + 1, context );
            }
            if (err == ERROR_NO_MORE_ITEMS) err = ERROR_SUCCESS;
        }
        else if (err == ERROR_FILE_NOT_FOUND)
        {
            err = ERROR_SUCCESS;
        }

        RegCloseKey( iface_key );
    }
    if (err == ERROR_NO_MORE_ITEMS) err = ERROR_SUCCESS;

    return err;
}

LSTATUS enum_device_interfaces( BOOL all, enum_objects_cb callback, void *context )
{
    struct device_interface iface;
    LSTATUS err = ERROR_SUCCESS;
    HKEY root, class_key;
    UINT i;

    if ((root = cache_root_key( HKEY_LOCAL_MACHINE, device_classesW, NULL )) == (HKEY)-1) return ERROR_FILE_NOT_FOUND;

    for (i = 0; !err && !(err = RegEnumKeyW( root, i, iface.class, ARRAY_SIZE(iface.class) )); i++)
    {
        if (guid_from_string( iface.class, &iface.class_guid )) continue;
        if (open_key( root, iface.class, KEY_ENUMERATE_SUB_KEYS, TRUE, &class_key )) continue;
        err = enum_class_device_interfaces( class_key, &iface, NULL, all, callback, context );
        RegCloseKey( class_key );
    }
    if (err == ERROR_NO_MORE_ITEMS) err = ERROR_SUCCESS;

    return err;
}

static LSTATUS enum_device_interface_list( GUID *class, DEVINSTID_W instance_id, BOOL all, enum_objects_cb callback, void *context )
{
    struct device_interface iface;
    HKEY class_key;
    LSTATUS err;

    if (instance_id && !*instance_id) instance_id = NULL;

    guid_string( class, iface.class, ARRAY_SIZE(iface.class) );
    err = open_device_classes_key( HKEY_LOCAL_MACHINE, iface.class, KEY_ENUMERATE_SUB_KEYS, TRUE, &class_key );
    if (err == ERROR_FILE_NOT_FOUND)
        return callback( NULL, NULL, L"", 1, context );
    if (err) return err;

    err = enum_class_device_interfaces( class_key, &iface, instance_id, all, callback, context );
    RegCloseKey( class_key );

    if (!err) err = callback( NULL, NULL, L"", 1, context );
    return err;
}

struct device
{
    WCHAR enumerator[MAX_PATH];
    WCHAR device[MAX_PATH];
    WCHAR instance[MAX_PATH];
};

static LSTATUS init_device( struct device *dev, const WCHAR *name )
{
    WCHAR *tmp;

    dev->enumerator[0] = dev->device[0] = dev->instance[0] = 0;
    if (!validate_device_id( name )) return ERROR_INVALID_DATA;

    lstrcpynW( dev->enumerator, name, ARRAY_SIZE(dev->enumerator) );
    if (!(tmp = wcschr( dev->enumerator, '\\' ))) return ERROR_INVALID_DATA;
    *tmp++ = 0;
    wcscpy( dev->device, tmp );
    if (!(tmp = wcschr( dev->device, '\\' ))) return ERROR_INVALID_DATA;
    *tmp++ = 0;
    wcscpy( dev->instance, tmp );

    return ERROR_SUCCESS;
}

static BOOL is_root_device( const struct device *dev )
{
    return !wcsicmp( dev->enumerator, L"HTREE" ) &&
           !wcsicmp( dev->device, L"ROOT" ) &&
           !wcsicmp( dev->instance, L"0" );
}

static UINT format_device_id( const struct device *dev, WCHAR *buffer, UINT length )
{
    UINT len = swprintf( buffer, length, L"%s", dev->enumerator );
    if (*dev->device) len += swprintf( buffer + len, length - len, L"\\%s", dev->device );
    if (*dev->instance) len += swprintf( buffer + len, length - len, L"\\%s", dev->instance );
    return len;
}

static LSTATUS open_device_key( HKEY root, const struct device *dev, REGSAM access, BOOL open, HKEY *hkey )
{
    WCHAR path[MAX_PATH];
    format_device_id( dev, path, ARRAY_SIZE(path) );
    return open_enum_key( root, path, access, open, hkey );
}

static BOOL device_is_phantom( HKEY dev_key )
{
    DWORD phantom = 0, size = sizeof(phantom);
    if (!RegQueryValueExW( dev_key, L"Phantom", NULL, NULL, (BYTE *)&phantom, &size ) && phantom)
        return TRUE;
    return FALSE;
}

static BOOL interface_owner_has_container_id( HKEY iface_key )
{
    WCHAR instance[MAX_PATH];
    struct device dev;
    HKEY dev_key;
    BOOL found = FALSE;

    if (!query_value( iface_key, L"DeviceInstance", instance, sizeof(instance) ) &&
        !init_device( &dev, instance ) &&
        !open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE, TRUE, &dev_key ))
    {
        if (!RegQueryValueExW( dev_key, L"ContainerId", NULL, NULL, NULL, NULL ))
            found = TRUE;
        RegCloseKey( dev_key );
    }
    return found;
}

static const struct property_desc device_interface_properties[] =
{
    { &DEVPKEY_DeviceInterface_FriendlyName, DEVPROP_TYPE_STRING, L"FriendlyName", FALSE },
};

LSTATUS query_device_interface_property( HKEY hkey, const struct device_interface *iface, struct property *prop )
{
    WCHAR prefix[MAX_PATH];
    LSTATUS err;
    UINT i;

    if (!memcmp( &DEVPKEY_DeviceInterface_Enabled, &prop->key, sizeof(prop->key) ))
        return return_property_bool( prop, device_interface_enabled( hkey, iface ) );
    if (!memcmp( &DEVPKEY_Device_InstanceId, &prop->key, sizeof(prop->key) ))
        return query_named_property( hkey, L"DeviceInstance", DEVPROP_TYPE_STRING, prop );
    if (!memcmp( &DEVPKEY_DeviceInterface_ClassGuid, &prop->key, sizeof(prop->key) ))
        return return_property( prop, DEVPROP_TYPE_GUID, &iface->class_guid, sizeof(iface->class_guid) );
    if (!memcmp( &DEVPKEY_DeviceInterface_ReferenceString, &prop->key, sizeof(prop->key) ))
    {
        if (!iface->refstr[1]) return ERROR_NOT_FOUND;
        return return_property_string( prop, iface->refstr + 1 );
    }

    swprintf( prefix, ARRAY_SIZE(prefix), L"%s\\Properties\\", iface->refstr );

    if (!memcmp( &DEVPKEY_Device_ContainerId, &prop->key, sizeof(prop->key) ))
    {
        err = query_property( hkey, prefix, DEVPROP_TYPE_GUID, prop );
        if (err == ERROR_NOT_FOUND)
        {
            WCHAR instance[MAX_PATH];
            struct device dev;
            HKEY dev_key;

            if (!query_value( hkey, L"DeviceInstance", instance, sizeof(instance) ) &&
                !init_device( &dev, instance ) &&
                !open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE, TRUE, &dev_key ))
            {
                err = query_named_property( dev_key, L"ContainerId", DEVPROP_TYPE_GUID, prop );
                RegCloseKey( dev_key );
            }
        }
        return err;
    }

    for (i = 0; i < ARRAY_SIZE(device_interface_properties); i++)
    {
        const struct property_desc *desc = device_interface_properties + i;
        if (memcmp( desc->key, &prop->key, sizeof(prop->key) )) continue;
        err = query_property( hkey, prefix, desc->type, prop );
        if (err == ERROR_NOT_FOUND && desc->name)
            err = query_named_property( hkey, desc->name, desc->type, prop );
        return err;
    }

    return query_property( hkey, prefix, DEVPROP_TYPE_EMPTY, prop );
}

static LSTATUS get_device_interface_property( const struct device_interface *iface, struct property *prop )
{
    LSTATUS err;
    HKEY hkey, ref_key;

    if (!(err = open_device_interface_key( iface, KEY_QUERY_VALUE, TRUE, &hkey )))
    {
        if (!(err = open_key( hkey, iface->refstr, KEY_QUERY_VALUE, TRUE, &ref_key )))
        {
            RegCloseKey( ref_key );
            err = query_device_interface_property( hkey, iface, prop );
        }
        RegCloseKey( hkey );
    }

    if (err && err != ERROR_MORE_DATA) *prop->size = 0;
    return err;
}

LSTATUS enum_device_interface_property_keys( HKEY hkey, const struct device_interface *iface, DEVPROPKEY *buffer, ULONG *size )
{
    struct propkey_list list = {0};
    WCHAR path[MAX_PATH];
    HKEY key;
    UINT i;

    propkey_list_add( &list, &DEVPKEY_DeviceInterface_Enabled );
    propkey_list_add( &list, &DEVPKEY_Device_InstanceId );
    propkey_list_add( &list, &DEVPKEY_DeviceInterface_ClassGuid );

    swprintf( path, ARRAY_SIZE(path), L"%s\\Properties\\", iface->refstr );
    {
        WCHAR cid_path[MAX_PATH];
        propkey_string( &DEVPKEY_Device_ContainerId, path, cid_path, ARRAY_SIZE(cid_path) );
        if (!open_key( hkey, cid_path, KEY_QUERY_VALUE, TRUE, &key ))
        {
            RegCloseKey( key );
            propkey_list_add( &list, &DEVPKEY_Device_ContainerId );
        }
        else if (interface_owner_has_container_id( hkey ))
        {
            propkey_list_add( &list, &DEVPKEY_Device_ContainerId );
        }
    }

    if (iface->refstr[1])
        propkey_list_add( &list, &DEVPKEY_DeviceInterface_ReferenceString );

    for (i = 0; i < ARRAY_SIZE(device_interface_properties); i++)
    {
        const struct property_desc *desc = device_interface_properties + i;
        if (desc->name && !RegQueryValueExW( hkey, desc->name, NULL, NULL, NULL, NULL ))
            propkey_list_add( &list, desc->key );
    }

    swprintf( path, ARRAY_SIZE(path), L"%s\\Properties", iface->refstr );
    enum_properties_subkey( hkey, path, &list );

    return propkey_list_finish( &list, buffer, size );
}

static LSTATUS get_device_interface_property_keys( const struct device_interface *iface, DEVPROPKEY *buffer, ULONG *size )
{
    LSTATUS err;
    HKEY hkey, ref_key;

    if ((err = open_device_interface_key( iface, KEY_QUERY_VALUE | KEY_ENUMERATE_SUB_KEYS, TRUE, &hkey ))) return err;
    if ((err = open_key( hkey, iface->refstr, KEY_QUERY_VALUE, TRUE, &ref_key )))
    {
        RegCloseKey( hkey );
        return err;
    }
    RegCloseKey( ref_key );
    err = enum_device_interface_property_keys( hkey, iface, buffer, size );
    RegCloseKey( hkey );

    return err;
}

static const struct property_desc device_properties[] =
{
    /* ansi-compatible CM_DRP properties (indices 0..33) */
    { &DEVPKEY_Device_DeviceDesc,                   DEVPROP_TYPE_STRING,                        L"DeviceDesc",          FALSE },
    { &DEVPKEY_Device_HardwareIds,                  DEVPROP_TYPE_STRING_LIST,                   L"HardwareId",          FALSE },
    { &DEVPKEY_Device_CompatibleIds,                DEVPROP_TYPE_STRING_LIST,                   L"CompatibleIDs",       FALSE },
    { &DEVPKEY_Device_Service,                      DEVPROP_TYPE_STRING,                        L"Service",             FALSE },
    { &DEVPKEY_Device_Class,                        DEVPROP_TYPE_STRING,                        L"Class",               FALSE },
    { &DEVPKEY_Device_ClassGuid,                    DEVPROP_TYPE_GUID,                          L"ClassGuid",           FALSE },
    { &DEVPKEY_Device_Driver,                       DEVPROP_TYPE_STRING,                        L"Driver",              FALSE },
    { &DEVPKEY_Device_ConfigFlags,                  DEVPROP_TYPE_UINT32,                        L"ConfigFlags",         FALSE },
    { &DEVPKEY_Device_Manufacturer,                 DEVPROP_TYPE_STRING,                        L"Mfg",                 FALSE },
    { &DEVPKEY_Device_FriendlyName,                 DEVPROP_TYPE_STRING,                        L"FriendlyName",        FALSE },
    { &DEVPKEY_Device_LocationInfo,                 DEVPROP_TYPE_STRING,                        L"LocationInformation", FALSE },
    { &DEVPKEY_Device_PDOName,                      DEVPROP_TYPE_STRING,                        L"PDOName",             FALSE },
    { &DEVPKEY_Device_Capabilities,                 DEVPROP_TYPE_UINT32,                        L"Capabilities",        FALSE },
    { &DEVPKEY_Device_UINumber,                     DEVPROP_TYPE_UINT32,                        L"UINumber",            FALSE },
    { &DEVPKEY_Device_UpperFilters,                 DEVPROP_TYPE_STRING_LIST,                   L"UpperFilters",        FALSE },
    { &DEVPKEY_Device_LowerFilters,                 DEVPROP_TYPE_STRING_LIST,                   L"LowerFilters",        FALSE },
    { &DEVPKEY_Device_BusTypeGuid,                  DEVPROP_TYPE_GUID,                          L"BusTypeGuid",         FALSE },
    { &DEVPKEY_Device_LegacyBusType,                DEVPROP_TYPE_UINT32,                        L"LegacyBusType",       FALSE },
    { &DEVPKEY_Device_BusNumber,                    DEVPROP_TYPE_UINT32,                        L"BusNumber",           FALSE },
    { &DEVPKEY_Device_EnumeratorName,               DEVPROP_TYPE_STRING,                        L"EnumeratorName",      FALSE },
    { &DEVPKEY_Device_Security,                     DEVPROP_TYPE_SECURITY_DESCRIPTOR,           L"Security",            FALSE },
    { &DEVPKEY_Device_SecuritySDS,                  DEVPROP_TYPE_SECURITY_DESCRIPTOR_STRING,    NULL,                   FALSE },
    { &DEVPKEY_Device_DevType,                      DEVPROP_TYPE_UINT32,                        L"DeviceType",          FALSE },
    { &DEVPKEY_Device_Exclusive,                    DEVPROP_TYPE_BOOLEAN,                       L"Exclusive",           FALSE },
    { &DEVPKEY_Device_Characteristics,              DEVPROP_TYPE_UINT32,                        L"DeviceCharacteristics", FALSE },
    { &DEVPKEY_Device_Address,                      DEVPROP_TYPE_UINT32,                        L"Address",             FALSE },
    { &DEVPKEY_Device_UINumberDescFormat,           DEVPROP_TYPE_STRING,                        L"UINumberDescFormat",  FALSE },
    { &DEVPKEY_Device_PowerData,                    DEVPROP_TYPE_BINARY,                        L"PowerData",           FALSE },
    { &DEVPKEY_Device_RemovalPolicy,                DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_RemovalPolicyDefault,         DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_RemovalPolicyOverride,        DEVPROP_TYPE_UINT32,                        L"RemovalPolicy",       FALSE },
    { &DEVPKEY_Device_InstallState,                 DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_LocationPaths,                DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_BaseContainerId,              DEVPROP_TYPE_GUID,                          L"ContainerId",         FALSE },
    /* unicode-only properties */
    { &DEVPKEY_Device_InstanceId,                   DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_DevNodeStatus,                DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_ProblemCode,                  DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_EjectionRelations,            DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_RemovalRelations,             DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_PowerRelations,               DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_BusRelations,                 DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_Parent,                       DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_Children,                     DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_Siblings,                     DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_TransportRelations,           DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_ProblemStatus,                DEVPROP_TYPE_NTSTATUS,                      NULL,                   FALSE },
    { &DEVPKEY_Device_Reported,                     DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_Legacy,                       DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_ContainerId,                  DEVPROP_TYPE_GUID,                          L"ContainerId",         FALSE },
    { &DEVPKEY_Device_InLocalMachineContainer,      DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_Model,                        DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_ModelId,                      DEVPROP_TYPE_GUID,                          NULL,                   FALSE },
    { &DEVPKEY_Device_FriendlyNameAttributes,       DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_ManufacturerAttributes,       DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_PresenceNotForDevice,         DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_SignalStrength,               DEVPROP_TYPE_INT32,                         NULL,                   FALSE },
    { &DEVPKEY_Device_IsAssociateableByUserAction,  DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_ShowInUninstallUI,            DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_Numa_Proximity_Domain,        DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_DHP_Rebalance_Policy,         DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_Numa_Node,                    DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_BusReportedDeviceDesc,        DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_IsPresent,                    DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_HasProblem,                   DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_ConfigurationId,              DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_ReportedDeviceIdsHash,        DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_PhysicalDeviceLocation,       DEVPROP_TYPE_BINARY,                        NULL,                   FALSE },
    { &DEVPKEY_Device_BiosDeviceName,               DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_DriverProblemDesc,            DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_DebuggerSafe,                 DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_PostInstallInProgress,        DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_Stack,                        DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_ExtendedConfigurationIds,     DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_IsRebootRequired,             DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_FirmwareDate,                 DEVPROP_TYPE_FILETIME,                      NULL,                   FALSE },
    { &DEVPKEY_Device_FirmwareVersion,              DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_FirmwareRevision,             DEVPROP_TYPE_STRING,                        NULL,                   FALSE },
    { &DEVPKEY_Device_DependencyProviders,          DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_DependencyDependents,         DEVPROP_TYPE_STRING_LIST,                   NULL,                   FALSE },
    { &DEVPKEY_Device_SoftRestartSupported,         DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_ExtendedAddress,              DEVPROP_TYPE_UINT64,                        NULL,                   FALSE },
    { &DEVPKEY_Device_SessionId,                    DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_InstallDate,                  DEVPROP_TYPE_FILETIME,                      NULL,                   FALSE },
    { &DEVPKEY_Device_FirstInstallDate,             DEVPROP_TYPE_FILETIME,                      NULL,                   FALSE },
    { &DEVPKEY_Device_LastArrivalDate,              DEVPROP_TYPE_FILETIME,                      NULL,                   FALSE },
    { &DEVPKEY_Device_LastRemovalDate,              DEVPROP_TYPE_FILETIME,                      NULL,                   FALSE },
    { &DEVPKEY_Device_DriverDate,                   DEVPROP_TYPE_FILETIME,                      L"DriverDateData",      TRUE  },
    { &DEVPKEY_Device_DriverVersion,                DEVPROP_TYPE_STRING,                        L"DriverVersion",       TRUE  },
    { &DEVPKEY_Device_DriverDesc,                   DEVPROP_TYPE_STRING,                        L"DriverDesc",          TRUE  },
    { &DEVPKEY_Device_DriverInfPath,                DEVPROP_TYPE_STRING,                        L"InfPath",             TRUE  },
    { &DEVPKEY_Device_DriverInfSection,             DEVPROP_TYPE_STRING,                        L"InfSection",          TRUE  },
    { &DEVPKEY_Device_DriverInfSectionExt,          DEVPROP_TYPE_STRING,                        L"InfSectionExt",       TRUE  },
    { &DEVPKEY_Device_MatchingDeviceId,             DEVPROP_TYPE_STRING,                        L"MatchingDeviceId",    TRUE  },
    { &DEVPKEY_Device_DriverProvider,               DEVPROP_TYPE_STRING,                        L"ProviderName",        TRUE  },
    { &DEVPKEY_Device_DriverPropPageProvider,       DEVPROP_TYPE_STRING,                        L"EnumPropPages32",     TRUE  },
    { &DEVPKEY_Device_DriverCoInstallers,           DEVPROP_TYPE_STRING_LIST,                   L"CoInstallers32",      TRUE  },
    { &DEVPKEY_Device_ResourcePickerTags,           DEVPROP_TYPE_STRING,                        L"ResourcePickerTags",  TRUE  },
    { &DEVPKEY_Device_ResourcePickerExceptions,     DEVPROP_TYPE_STRING,                        L"ResourcePickerExceptions", TRUE },
    { &DEVPKEY_Device_DriverRank,                   DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_DriverLogoLevel,              DEVPROP_TYPE_UINT32,                        NULL,                   FALSE },
    { &DEVPKEY_Device_NoConnectSound,               DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_GenericDriverInstalled,       DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_AdditionalSoftwareRequested,  DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_SafeRemovalRequired,          DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
    { &DEVPKEY_Device_SafeRemovalRequiredOverride,  DEVPROP_TYPE_BOOLEAN,                       NULL,                   FALSE },
};

static LSTATUS query_device_security_sd( HKEY dev_key, BYTE **out_sd, DWORD *out_size )
{
    DWORD size = 0;
    BYTE *buf;
    HKEY props_key;
    LSTATUS err;

    *out_sd = NULL;
    *out_size = 0;

    if (!(err = RegQueryValueExW( dev_key, L"Security", NULL, NULL, NULL, &size )) && size)
    {
        if (!(buf = malloc( size ))) return ERROR_OUTOFMEMORY;
        if (!(err = RegQueryValueExW( dev_key, L"Security", NULL, NULL, buf, &size )))
        {
            *out_sd = buf;
            *out_size = size;
            return ERROR_SUCCESS;
        }
        free( buf );
    }

    if (!open_key( dev_key, L"Properties", KEY_QUERY_VALUE, TRUE, &props_key ))
    {
        size = 0;
        if (!(err = RegQueryValueExW( props_key, L"Security", NULL, NULL, NULL, &size )) && size)
        {
            if (!(buf = malloc( size ))) err = ERROR_OUTOFMEMORY;
            else if ((err = RegQueryValueExW( props_key, L"Security", NULL, NULL, buf, &size ))) free( buf );
            else { *out_sd = buf; *out_size = size; }
        }
        RegCloseKey( props_key );
        if (!err && *out_sd) return ERROR_SUCCESS;
    }

    {
        WCHAR path[MAX_PATH];
        HKEY key;
        propkey_string( &DEVPKEY_Device_Security, L"Properties\\", path, ARRAY_SIZE(path) );
        if (!open_key( dev_key, path, KEY_QUERY_VALUE, TRUE, &key ))
        {
            size = 0;
            if (!(err = RegQueryValueExW( key, NULL, NULL, NULL, NULL, &size )) && size)
            {
                if (!(buf = malloc( size ))) err = ERROR_OUTOFMEMORY;
                else if ((err = RegQueryValueExW( key, NULL, NULL, NULL, buf, &size ))) free( buf );
                else { *out_sd = buf; *out_size = size; }
            }
            RegCloseKey( key );
            if (!err && *out_sd) return ERROR_SUCCESS;
        }
    }

    return ERROR_NOT_FOUND;
}

static LSTATUS query_device_property( HKEY hkey, const struct device *dev, struct property *prop )
{
    LSTATUS err;
    UINT i;

    if (!memcmp( &DEVPKEY_Device_InstanceId, &prop->key, sizeof(prop->key) ))
    {
        WCHAR full_id[MAX_PATH];
        format_device_id( dev, full_id, ARRAY_SIZE(full_id) );
        return return_property_string( prop, full_id );
    }

    if (!memcmp( &DEVPKEY_Device_EnumeratorName, &prop->key, sizeof(prop->key) ))
        return return_property_string( prop, dev->enumerator );

    if (!hkey)
    {
        /* Synthetic HTREE\ROOT\0 without Enum registry key */
        if (!memcmp( &DEVPKEY_Device_IsPresent, &prop->key, sizeof(prop->key) ))
            return return_property_bool( prop, DEVPROP_TRUE );
        if (!memcmp( &DEVPKEY_Device_ProblemCode, &prop->key, sizeof(prop->key) ))
        {
            DWORD zero = 0;
            return return_property( prop, DEVPROP_TYPE_UINT32, &zero, sizeof(zero) );
        }
        if (!memcmp( &DEVPKEY_Device_DevNodeStatus, &prop->key, sizeof(prop->key) ))
        {
            DWORD status = DN_ROOT_ENUMERATED | DN_STARTED | DN_NO_SHOW_IN_DM | DN_NT_ENUMERATOR | DN_NT_DRIVER;
            return return_property( prop, DEVPROP_TYPE_UINT32, &status, sizeof(status) );
        }
        return ERROR_NOT_FOUND;
    }

    if (!memcmp( &DEVPKEY_Device_SecuritySDS, &prop->key, sizeof(prop->key) ))
    {
        BYTE *sd = NULL;
        DWORD sd_size = 0;
        if ((err = query_device_security_sd( hkey, &sd, &sd_size ))) return err;
        err = query_security_sds_from_sd( sd, prop );
        free( sd );
        return err;
    }

    if (!memcmp( &DEVPKEY_Device_RemovalPolicy, &prop->key, sizeof(prop->key) ))
    {
        err = query_named_property( hkey, L"RemovalPolicy", DEVPROP_TYPE_UINT32, prop );
        if (err != ERROR_NOT_FOUND) return err;
        err = query_property( hkey, L"Properties\\", DEVPROP_TYPE_UINT32, prop );
        if (err != ERROR_NOT_FOUND) return err;
        {
            struct property fallback = *prop;
            fallback.key = DEVPKEY_Device_RemovalPolicyDefault;
            return query_property( hkey, L"Properties\\", DEVPROP_TYPE_UINT32, &fallback );
        }
    }

    for (i = 0; i < ARRAY_SIZE(device_properties); i++)
    {
        const struct property_desc *desc = device_properties + i;
        if (memcmp( desc->key, &prop->key, sizeof(prop->key) )) continue;

        /* Driver (software) key properties: in_props_subkey marks Control\Class\<Driver> lookup */
        if (desc->in_props_subkey && desc->name)
        {
            WCHAR driver[MAX_PATH];
            HKEY drv_key;

            if (!query_reg_string_buf( hkey, L"Driver", driver, ARRAY_SIZE(driver) ) &&
                !open_class_key( HKEY_LOCAL_MACHINE, driver, KEY_QUERY_VALUE, TRUE, &drv_key ))
            {
                err = query_named_property( drv_key, desc->name, desc->type, prop );
                RegCloseKey( drv_key );
                if (err != ERROR_NOT_FOUND) return err;
            }
            return query_property( hkey, L"Properties\\", desc->type, prop );
        }

        if (!desc->name)
            return query_property( hkey, L"Properties\\", desc->type, prop );

        err = query_named_property( hkey, desc->name, desc->type, prop );
        if (err == ERROR_NOT_FOUND)
            err = query_property( hkey, L"Properties\\", desc->type, prop );
        return err;
    }

    if (!memcmp( &DEVPKEY_Device_DeviceDesc, &prop->key, sizeof(prop->key.fmtid) ))
    {
        if (prop->key.pid == CM_DRP_UNUSED0 + 1 || prop->key.pid == CM_DRP_UNUSED1 + 1 || prop->key.pid == CM_DRP_UNUSED2 + 1)
            return ERROR_NOT_FOUND;
        FIXME( "property %#lx not implemented\n", prop->key.pid - 1 );
        return ERROR_UNKNOWN_PROPERTY;
    }

    return query_property( hkey, L"Properties\\", DEVPROP_TYPE_EMPTY, prop );
}

static LSTATUS get_device_property( HKEY root, const struct device *dev, struct property *prop )
{
    LSTATUS err;
    HKEY hkey = NULL;

    err = open_device_key( root, dev, KEY_QUERY_VALUE, TRUE, &hkey );
    if (!err || (err == ERROR_FILE_NOT_FOUND && is_root_device( dev )))
    {
        err = query_device_property( hkey, dev, prop );
        if (hkey) RegCloseKey( hkey );
    }

    if (err && err != ERROR_MORE_DATA) *prop->size = 0;
    return err;
}

static BOOL device_has_drp_property( HKEY hkey, const struct property_desc *desc )
{
    WCHAR path[MAX_PATH];
    HKEY sub;

    if (!memcmp( desc->key, &DEVPKEY_Device_EnumeratorName, sizeof(DEVPROPKEY) ))
        return TRUE;
    if (!memcmp( desc->key, &DEVPKEY_Device_SecuritySDS, sizeof(DEVPROPKEY) ))
        return FALSE;
    if (desc->name && !RegQueryValueExW( hkey, desc->name, NULL, NULL, NULL, NULL ))
        return TRUE;

    propkey_string( desc->key, L"Properties\\", path, ARRAY_SIZE(path) );
    if (!open_key( hkey, path, KEY_QUERY_VALUE, TRUE, &sub ))
    {
        RegCloseKey( sub );
        return TRUE;
    }
    return FALSE;
}

static LSTATUS enum_device_property_keys( HKEY hkey, const struct device *dev, DEVPROPKEY *buffer, ULONG *size )
{
    struct propkey_list list = {0};
    WCHAR driver[MAX_PATH];
    HKEY drv_key = NULL;
    UINT i;

    if (hkey)
    {
        /* Emit legacy CM_DRP_* properties first in ascending PID order */
        for (i = 0; i < ARRAY_SIZE(device_properties); i++)
        {
            const struct property_desc *desc = device_properties + i;
            if (memcmp( &desc->key->fmtid, &DEVPKEY_Device_DeviceDesc.fmtid, sizeof(GUID) ))
                break;
            if (device_has_drp_property( hkey, desc ))
                propkey_list_add( &list, desc->key );
        }
    }
    else
    {
        propkey_list_add( &list, &DEVPKEY_Device_EnumeratorName );
    }

    propkey_list_add( &list, &DEVPKEY_Device_InstanceId );

    if (hkey)
    {
        if (!RegQueryValueExW( hkey, L"ContainerId", NULL, NULL, NULL, NULL ))
            propkey_list_add( &list, &DEVPKEY_Device_ContainerId );

        if (!query_reg_string_buf( hkey, L"Driver", driver, ARRAY_SIZE(driver) ) &&
            !open_class_key( HKEY_LOCAL_MACHINE, driver, KEY_QUERY_VALUE, TRUE, &drv_key ))
        {
            for (i = 0; i < ARRAY_SIZE(device_properties); i++)
            {
                const struct property_desc *desc = device_properties + i;
                if (desc->in_props_subkey && desc->name &&
                    !RegQueryValueExW( drv_key, desc->name, NULL, NULL, NULL, NULL ))
                    propkey_list_add( &list, desc->key );
            }
            RegCloseKey( drv_key );
        }

        enum_properties_subkey( hkey, L"Properties", &list );
    }

    return propkey_list_finish( &list, buffer, size );
}

static LSTATUS get_device_property_keys( HKEY root, const struct device *dev, DEVPROPKEY *buffer, ULONG *size )
{
    LSTATUS err;
    HKEY hkey = NULL;

    err = open_device_key( root, dev, KEY_QUERY_VALUE | KEY_ENUMERATE_SUB_KEYS, TRUE, &hkey );
    if (err && !(err == ERROR_FILE_NOT_FOUND && is_root_device( dev ))) return err;
    err = enum_device_property_keys( hkey, dev, buffer, size );
    if (hkey) RegCloseKey( hkey );

    return err;
}

static LSTATUS get_device_relation_strings( const WCHAR *instance_id, const DEVPROPKEY *key, ULONG *len, WCHAR *buffer, BOOL ansi )
{
    struct property prop;
    struct device dev;
    DEVPROPTYPE type;
    DWORD byte_size;
    LSTATUS err;

    if (!instance_id || !*instance_id) return ERROR_NOT_FOUND;
    if (init_device( &dev, instance_id )) return ERROR_NOT_FOUND;

    if (!buffer)
    {
        byte_size = 0;
        init_property( &prop, key, &type, NULL, &byte_size, TRUE );
        if (ansi) prop.flags |= PROP_FLAG_ANSI;
        err = get_device_property( HKEY_LOCAL_MACHINE, &dev, &prop );
        if (err == ERROR_MORE_DATA || !err)
        {
            *len = ansi ? byte_size : (byte_size / sizeof(WCHAR));
            return ERROR_SUCCESS;
        }
        return ERROR_NOT_FOUND;
    }

    byte_size = *len * sizeof(WCHAR);
    init_property( &prop, key, &type, buffer, &byte_size, TRUE );
    err = get_device_property( HKEY_LOCAL_MACHINE, &dev, &prop );
    if (err == ERROR_FILE_NOT_FOUND) return ERROR_NOT_FOUND;
    return err;
}

static LSTATUS matches_device_property( HKEY hkey, struct device *dev, const DEVPROPKEY *key, const WCHAR *value )
{
    WCHAR buffer[MAX_PATH];
    ULONG size = sizeof(buffer);
    struct property prop;
    DEVPROPTYPE type;
    LSTATUS err;

    if (!key) return ERROR_SUCCESS;
    if ((err = init_property( &prop, key, &type, (BYTE *)buffer, &size, FALSE ))) return err;
    err = query_device_property( hkey, dev, &prop );
    if (err == ERROR_FILE_NOT_FOUND || err == ERROR_NOT_FOUND)
    {
        if (!memcmp( key, &DEVPKEY_Device_Service, sizeof(*key) ) && !*value)
            return ERROR_SUCCESS;
        return ERROR_NO_MATCH;
    }
    if (err) return err;
    return wcsicmp( buffer, value ) ? ERROR_NO_MATCH : ERROR_SUCCESS;
}

static LSTATUS enum_device_instances( HKEY root, struct device *dev, const DEVPROPKEY *key, const WCHAR *value,
                                      BOOL all, enum_objects_cb callback, void *context )
{
    LSTATUS err = ERROR_SUCCESS;
    HKEY hkey;
    UINT i, len;

    for (i = 0; !err && !(err = RegEnumKeyW( root, i, dev->instance, ARRAY_SIZE(dev->instance) )); i++)
    {
        if ((err = open_key( root, dev->instance, KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE, TRUE, &hkey ))) break;
        if (!all && device_is_phantom( hkey ))
        {
            RegCloseKey( hkey );
            continue;
        }
        if ((err = matches_device_property( hkey, dev, key, value )) == ERROR_NO_MATCH) err = ERROR_SUCCESS;
        else if (!err)
        {
            WCHAR path[MAX_PATH];
            len = swprintf( path, ARRAY_SIZE(path), L"%s\\%s\\%s", dev->enumerator, dev->device, dev->instance );
            err = callback( hkey, dev, path, len + 1, context );
        }
        RegCloseKey( hkey );
    }
    if (err == ERROR_NO_MORE_ITEMS) err = ERROR_SUCCESS;

    return err;
}

static LSTATUS enum_enumerator_devices( HKEY root, struct device *dev, const WCHAR *device, const DEVPROPKEY *key,
                                        const WCHAR *prop, BOOL all, enum_objects_cb callback, void *context )
{
    LSTATUS err = ERROR_SUCCESS;
    HKEY hkey;
    UINT i;

    for (i = 0; !err && !(err = RegEnumKeyW( root, i, dev->device, ARRAY_SIZE(dev->device) )); i++)
    {
        if (device && wcsicmp( dev->device, device )) continue;
        if ((err = open_key( root, dev->device, KEY_ENUMERATE_SUB_KEYS, TRUE, &hkey ))) break;
        err = enum_device_instances( hkey, dev, key, prop, all, callback, context );
        RegCloseKey( hkey );
    }
    if (err == ERROR_NO_MORE_ITEMS) err = ERROR_SUCCESS;

    return err;
}

static LSTATUS enum_devices( const WCHAR *filter, const DEVPROPKEY *key, const WCHAR *value, BOOL all, enum_objects_cb callback, void *context )
{
    WCHAR enumerator[MAX_PATH], *device = NULL;
    LSTATUS err = ERROR_SUCCESS;
    struct device dev;
    HKEY root, hkey;
    UINT i;

    if (key && !value) return ERROR_INVALID_USER_BUFFER;
    if (filter)
    {
        if (!*filter) return ERROR_NO_MORE_ITEMS;
        lstrcpynW( enumerator, filter, ARRAY_SIZE(enumerator) );
        if ((device = wcschr( enumerator, '\\' ))) *device++ = 0;
        if (device && wcschr( device, '\\' )) return ERROR_NO_MORE_ITEMS;
    }

    root = cache_root_key( HKEY_LOCAL_MACHINE, enum_rootW, NULL );
    if (root == (HKEY)-1) return ERROR_FILE_NOT_FOUND;

    for (i = 0; !err && !(err = RegEnumKeyW( root, i, dev.enumerator, ARRAY_SIZE(dev.enumerator) )); i++)
    {
        if (filter && wcsicmp( dev.enumerator, enumerator )) continue;
        if ((err = open_key( root, dev.enumerator, KEY_ENUMERATE_SUB_KEYS, TRUE, &hkey ))) break;
        err = enum_enumerator_devices( hkey, &dev, device, key, value, all, callback, context );
        RegCloseKey( hkey );
    }
    if (err == ERROR_NO_MORE_ITEMS) err = ERROR_SUCCESS;

    if (!err) err = callback( NULL, NULL, L"", 1, context );
    return err;
}

static CRITICAL_SECTION devnode_cs;
static CRITICAL_SECTION_DEBUG devnode_cs_debug = {
    0, 0, &devnode_cs,
    { &devnode_cs_debug.ProcessLocksList,
      &devnode_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": devnode_cs") }
};
static CRITICAL_SECTION devnode_cs = { &devnode_cs_debug, -1, 0, 0, 0, 0 };

/* tree of the devnodes which have been accessed */
static struct device *devnodes;
static UINT devnodes_count, devnodes_capacity;

/* devnode_cs must be held */
static DEVINST devnodes_lookup( const struct device *dev )
{
    DEVINST i;

    for (i = 0; i < devnodes_count; ++i)
    {
        if (wcsicmp( devnodes[i].enumerator, dev->enumerator )) continue;
        if (wcsicmp( devnodes[i].device, dev->device )) continue;
        if (!wcsicmp( devnodes[i].instance, dev->instance )) return i + 1;
    }

    return 0;
}

/* devnode_cs must be held */
static LSTATUS devnodes_append( const struct device *dev, DEVINST *node )
{
    if (devnodes_count == devnodes_capacity)
    {
        UINT capacity = max( 256, devnodes_capacity * 3 / 2 );
        struct device *tmp;

        if (capacity <= devnodes_capacity || !(tmp = realloc( devnodes, capacity * sizeof(*devnodes) ))) return ERROR_OUTOFMEMORY;
        memset( tmp + devnodes_capacity, 0, (capacity - devnodes_capacity) * sizeof(*devnodes) );
        devnodes_capacity = capacity;
        devnodes = tmp;
    }

    devnodes[devnodes_count] = *dev;
    *node = ++devnodes_count; /* index 0 is reserved */

    return ERROR_SUCCESS;
}

static LSTATUS devnodes_intern( const struct device *dev, DEVINST *node )
{
    LSTATUS err = ERROR_SUCCESS;

    EnterCriticalSection( &devnode_cs );
    if (!(*node = devnodes_lookup( dev )))
        err = devnodes_append( dev, node );
    LeaveCriticalSection( &devnode_cs );

    return err;
}

static LSTATUS devnode_get_device( DEVINST node, struct device *dev )
{
    LSTATUS err = ERROR_SUCCESS;

    EnterCriticalSection( &devnode_cs );
    if (!node || node > devnodes_count) err = ERROR_NO_SUCH_DEVICE;
    else *dev = devnodes[node - 1];
    LeaveCriticalSection( &devnode_cs );

    return err;
}

static CONFIGRET map_error( LSTATUS err )
{
    switch (err)
    {
    case ERROR_INVALID_PARAMETER:                 return CR_FAILURE;
    case ERROR_INVALID_USER_BUFFER:               return CR_INVALID_POINTER;
    case ERROR_INVALID_DATA:                      return CR_INVALID_DATA;
    case ERROR_ACCESS_DENIED:                     return CR_ACCESS_DENIED;
    case ERROR_OUTOFMEMORY:
    case ERROR_NOT_ENOUGH_MEMORY:                 return CR_OUT_OF_MEMORY;
    case ERROR_FILE_NOT_FOUND:                    return CR_NO_SUCH_REGISTRY_KEY;
    case ERROR_MORE_DATA:
    case ERROR_INSUFFICIENT_BUFFER:               return CR_BUFFER_SMALL;
    case ERROR_NO_MORE_ITEMS:                     return CR_NO_SUCH_VALUE;
    case ERROR_NOT_FOUND:                         return CR_NO_SUCH_VALUE;
    case ERROR_SUCCESS:                           return CR_SUCCESS;
    case ERROR_UNKNOWN_PROPERTY:                  return CR_INVALID_PROPERTY;
    default: WARN( "unmapped error %lu\n", err ); return CR_FAILURE;
    }
}

static CONFIGRET map_error_node( LSTATUS err )
{
    switch (err)
    {
    case ERROR_INVALID_DATA: return CR_INVALID_DEVNODE;
    case ERROR_NOT_FOUND: return CR_NO_SUCH_DEVNODE;
    case ERROR_FILE_NOT_FOUND: return CR_NO_SUCH_DEVNODE;
    default: return map_error( err );
    }
}

/***********************************************************************
 *           CM_MapCrToSpErr (cfgmgr32.@)
 */
DWORD WINAPI CM_MapCrToSpErr( CONFIGRET code, DWORD default_error )
{
    TRACE( "code: %#lx, default_error: %#lx\n", code, default_error );

    switch (code)
    {
    case CR_SUCCESS:                  return ERROR_SUCCESS;
    case CR_OUT_OF_MEMORY:            return ERROR_NOT_ENOUGH_MEMORY;
    case CR_INVALID_POINTER:          return ERROR_INVALID_USER_BUFFER;
    case CR_INVALID_FLAG:             return ERROR_INVALID_FLAGS;
    case CR_INVALID_DEVNODE:
    case CR_NO_SUCH_DEVNODE:          return ERROR_NO_SUCH_DEVINST;
    case CR_ALREADY_SUCH_DEVNODE:     return ERROR_DEVINST_ALREADY_EXISTS;
    case CR_BUFFER_SMALL:             return ERROR_INSUFFICIENT_BUFFER;
    case CR_NO_REGISTRY_HANDLE:       return ERROR_INVALID_HANDLE;
    case CR_REGISTRY_ERROR:           return ERROR_PNP_REGISTRY_ERROR;
    case CR_INVALID_DEVICE_ID:        return ERROR_INVALID_DEVINST_NAME;
    case CR_NO_SUCH_VALUE:            return ERROR_NOT_FOUND;
    case CR_NOT_DISABLEABLE:          return ERROR_NOT_DISABLEABLE;
    case CR_NO_SUCH_REGISTRY_KEY:     return ERROR_KEY_DOES_NOT_EXIST;
    case CR_INVALID_MACHINENAME:      return ERROR_INVALID_MACHINENAME;
    case CR_REMOTE_COMM_FAILURE:      return ERROR_REMOTE_COMM_FAILURE;
    case CR_MACHINE_UNAVAILABLE:      return ERROR_MACHINE_UNAVAILABLE;
    case CR_NO_CM_SERVICES:           return ERROR_NO_CONFIGMGR_SERVICES;
    case CR_ACCESS_DENIED:            return ERROR_ACCESS_DENIED;
    case CR_CALL_NOT_IMPLEMENTED:     return ERROR_CALL_NOT_IMPLEMENTED;
    case CR_INVALID_PROPERTY:         return ERROR_INVALID_REG_PROPERTY;
    case CR_NO_SUCH_DEVICE_INTERFACE: return ERROR_NO_SUCH_DEVICE_INTERFACE;
    case CR_INVALID_REFERENCE_STRING: return ERROR_INVALID_REFERENCE_STRING;
    default:                          return default_error;
    }
}

/***********************************************************************
 *           CM_MapCrToWin32Err (cfgmgr32.@)
 */
DWORD WINAPI CM_MapCrToWin32Err( CONFIGRET code, DWORD default_error )
{
    DWORD sp_err;

    TRACE( "code: %#lx, default_error: %ld\n", code, default_error );

    switch (code)
    {
    case CR_INVALID_DEVNODE:
    case CR_INVALID_DEVICE_ID:
    case CR_INVALID_MACHINENAME:
    case CR_INVALID_PROPERTY:
    case CR_INVALID_REFERENCE_STRING: return ERROR_INVALID_DATA;
    case CR_NO_SUCH_DEVNODE:
    case CR_NO_SUCH_DEVICE_INTERFACE: return ERROR_NOT_FOUND;
    case CR_ALREADY_SUCH_DEVNODE:     return ERROR_ALREADY_EXISTS;
    case CR_REGISTRY_ERROR:           return ERROR_REGISTRY_CORRUPT;
    case CR_NO_SUCH_REGISTRY_KEY:     return ERROR_FILE_NOT_FOUND;
    case CR_REMOTE_COMM_FAILURE:
    case CR_MACHINE_UNAVAILABLE:
    case CR_NO_CM_SERVICES:           return ERROR_SERVICE_NOT_ACTIVE;
    }

    sp_err = CM_MapCrToSpErr( code, default_error );
    if ((sp_err & 0xe0000000) == 0xe0000000) return default_error;
    return sp_err;
}

/***********************************************************************
 *      CM_Connect_MachineW  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Connect_MachineW( const WCHAR *name, HMACHINE *machine )
{
    WCHAR comp_name[264];
    const WCHAR *p;
    DWORD size;
    size_t len;

    TRACE( "name %s, machine %p\n", debugstr_w(name), machine );

    if (!machine) return CR_INVALID_POINTER;
    *machine = NULL;

    if (!name || !*name)
    {
        *machine = LOCAL_MACHINE_HANDLE;
        return CR_SUCCESS;
    }

    len = wcslen( name );
    if (len > 262) return CR_INVALID_MACHINENAME;

    p = name;
    if (p[0] == '\\')
    {
        if (p[1] != '\\' || !p[2]) return CR_INVALID_MACHINENAME;
        p += 2;
    }
    if (wcschr( p, '\\' )) return CR_INVALID_MACHINENAME;

    size = ARRAY_SIZE(comp_name);
    if (GetComputerNameExW( ComputerNamePhysicalNetBIOS, comp_name, &size ) && !wcsicmp( p, comp_name ))
    {
        *machine = LOCAL_MACHINE_HANDLE;
        return CR_SUCCESS;
    }

    size = ARRAY_SIZE(comp_name);
    if (GetComputerNameExW( ComputerNamePhysicalDnsFullyQualified, comp_name, &size ) && !wcsicmp( p, comp_name ))
    {
        *machine = LOCAL_MACHINE_HANDLE;
        return CR_SUCCESS;
    }

    size = ARRAY_SIZE(comp_name);
    if (GetComputerNameExW( ComputerNameDnsHostname, comp_name, &size ) && !wcsicmp( p, comp_name ))
    {
        *machine = LOCAL_MACHINE_HANDLE;
        return CR_SUCCESS;
    }

    return CR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *              CM_Connect_MachineA  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Connect_MachineA( const char *name, HMACHINE *machine )
{
    WCHAR nameW[264];

    TRACE( "name %s, machine %p\n", debugstr_a(name), machine );

    if (!machine) return CR_INVALID_POINTER;
    *machine = NULL;

    if (!name) return CM_Connect_MachineW( NULL, machine );
    if (strlen( name ) > 262) return CR_INVALID_MACHINENAME;
    if (!MultiByteToWideChar( CP_ACP, 0, name, -1, nameW, ARRAY_SIZE(nameW) ))
        return CR_INVALID_MACHINENAME;
    return CM_Connect_MachineW( nameW, machine );
}

/***********************************************************************
 *      CM_Disconnect_Machine  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Disconnect_Machine( HMACHINE machine )
{
    TRACE( "machine %p\n", machine );
    return machine == LOCAL_MACHINE_HANDLE ? CR_SUCCESS : CR_INVALID_POINTER;
}

/***********************************************************************
 *           CM_Enumerate_Classes_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enumerate_Classes_Ex( ULONG index, GUID *class, ULONG flags, HMACHINE machine )
{
    WCHAR buffer[64];
    ULONG reg_idx, valid_idx = 0;
    LSTATUS err;
    HKEY root;

    TRACE( "index %lu, class %s, flags %#lx, machine %p\n", index, debugstr_guid(class), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class) return CR_INVALID_POINTER;
    if (flags & ~CM_ENUMERATE_CLASSES_BITS) return CR_INVALID_FLAG;

    memset( class, 0, sizeof(*class) );

    if (flags == CM_ENUMERATE_CLASSES_INSTALLER) root = cache_root_key( HKEY_LOCAL_MACHINE, control_classW, NULL );
    else root = cache_root_key( HKEY_LOCAL_MACHINE, device_classesW, NULL );
    if (root == (HKEY)-1) return CR_NO_SUCH_REGISTRY_KEY;

    for (reg_idx = 0; !(err = RegEnumKeyW( root, reg_idx, buffer, ARRAY_SIZE(buffer) )); reg_idx++)
    {
        GUID guid;
        if (guid_from_string( buffer, &guid )) continue;
        if (valid_idx == index)
        {
            *class = guid;
            return CR_SUCCESS;
        }
        valid_idx++;
    }

    return map_error( err );
}

/***********************************************************************
 *           CM_Enumerate_Classes (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enumerate_Classes( ULONG index, GUID *class, ULONG flags )
{
    return CM_Enumerate_Classes_Ex( index, class, flags, NULL );
}

/***********************************************************************
 *           CM_Enumerate_Enumerators_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enumerate_Enumerators_ExW( ULONG index, WCHAR *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    LSTATUS err;
    HKEY root;

    TRACE( "index %lu, buffer %p, len %p, flags %#lx, machine %p\n", index, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!buffer || !len) return CR_INVALID_POINTER;
    if (!*len) return CR_INVALID_DATA;
    if (flags) return CR_INVALID_FLAG;

    root = cache_root_key( HKEY_LOCAL_MACHINE, enum_rootW, NULL );
    if (root == (HKEY)-1) return CR_NO_SUCH_REGISTRY_KEY;

    if (!(err = RegEnumKeyExW( root, index, buffer, len, NULL, NULL, NULL, NULL ))) *len += 1;
    return map_error( err );
}

/***********************************************************************
 *           CM_Enumerate_Enumerators_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enumerate_Enumerators_ExA( ULONG index, char *bufferA, ULONG *lenA, ULONG flags, HMACHINE machine )
{
    WCHAR bufferW[MAX_PATH];
    DWORD lenW = ARRAY_SIZE(bufferW), maxA;
    CONFIGRET ret;

    TRACE( "index %lu, bufferA %p, lenA %p, flags %#lx, machine %p\n", index, bufferA, lenA, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!bufferA || !lenA) return CR_INVALID_POINTER;
    if (!(maxA = *lenA)) return CR_INVALID_DATA;

    if ((ret = CM_Enumerate_Enumerators_ExW( index, bufferW, &lenW, flags, machine ))) return ret;
    if ((*lenA = WideCharToMultiByte( CP_ACP, 0, bufferW, lenW, NULL, 0, NULL, NULL )) > maxA) return CR_BUFFER_SMALL;
    WideCharToMultiByte( CP_ACP, 0, bufferW, lenW, bufferA, maxA, NULL, NULL );

    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Enumerate_EnumeratorsW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enumerate_EnumeratorsW( ULONG index, WCHAR *buffer, ULONG *len, ULONG flags )
{
    return CM_Enumerate_Enumerators_ExW( index, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Enumerate_EnumeratorsA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enumerate_EnumeratorsA( ULONG index, char *buffer, ULONG *len, ULONG flags )
{
    return CM_Enumerate_Enumerators_ExA( index, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Class_Key_Name_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Key_Name_ExW( GUID *guid, WCHAR *name, ULONG *len, ULONG flags, HMACHINE machine )
{
    UINT capacity;

    TRACE( "guid %s, name %p, len %p, flags %#lx, machine %p\n", debugstr_guid(guid), name, len, flags, machine );
    if (flags) FIXME( "flags %#lx not implemented!\n", flags );

    if (!guid || !len) return CR_INVALID_POINTER;
    if ((capacity = *len) && !name) return CR_INVALID_POINTER;

    *len = 39;
    if (capacity < *len) return CR_BUFFER_SMALL;
    guid_string( guid, name, capacity );
    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Class_Key_Name_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Key_Name_ExA( GUID *class, char *nameA, ULONG *len, ULONG flags, HMACHINE machine )
{
    WCHAR nameW[39];
    CONFIGRET ret;

    if ((ret = CM_Get_Class_Key_Name_ExW( class, nameA ? nameW : NULL, len, flags, machine ))) return ret;
    if (nameA) WideCharToMultiByte( CP_ACP, 0, nameW, 39, nameA, 39, NULL, NULL );

    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Class_Key_NameW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Key_NameW( GUID *class, WCHAR *name, ULONG *len, ULONG flags )
{
    return CM_Get_Class_Key_Name_ExW( class, name, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Class_Key_NameA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Key_NameA( GUID *class, char *name, ULONG *len, ULONG flags )
{
    return CM_Get_Class_Key_Name_ExA( class, name, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Class_Name_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Name_ExW( GUID *class, WCHAR *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    WCHAR path[39], name[MAX_CLASS_NAME_LEN];
    DWORD req_chars;
    LSTATUS err;
    HKEY hkey;

    TRACE( "class %s, buffer %p, len %p, flags %#lx, machine %p\n", debugstr_guid(class), buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class || !len) return CR_INVALID_POINTER;
    if (!buffer && *len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;

    guid_string( class, path, ARRAY_SIZE(path) );
    if ((err = open_class_key( HKEY_LOCAL_MACHINE, path, KEY_QUERY_VALUE, TRUE, &hkey )))
        return map_error( err );

    err = query_reg_string_buf( hkey, L"Class", name, ARRAY_SIZE(name) );
    RegCloseKey( hkey );
    if (err == ERROR_FILE_NOT_FOUND) return CR_NO_SUCH_VALUE;
    if (err) return map_error( err );

    req_chars = wcslen( name ) + 1;
    if (!buffer || *len < req_chars)
    {
        if (buffer && *len) buffer[0] = 0;
        *len = req_chars;
        return CR_BUFFER_SMALL;
    }

    memcpy( buffer, name, req_chars * sizeof(WCHAR) );
    *len = req_chars;
    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Class_Name_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Name_ExA( GUID *class, char *bufferA, ULONG *len, ULONG flags, HMACHINE machine )
{
    WCHAR nameW[MAX_CLASS_NAME_LEN];
    ULONG lenW = ARRAY_SIZE(nameW);
    CONFIGRET ret;
    int req_bytes;

    TRACE( "class %s, bufferA %p, len %p, flags %#lx, machine %p\n", debugstr_guid(class), bufferA, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class || !len) return CR_INVALID_POINTER;
    if (!bufferA && *len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;

    if ((ret = CM_Get_Class_Name_ExW( class, nameW, &lenW, flags, machine ))) return ret;

    req_bytes = WideCharToMultiByte( CP_ACP, 0, nameW, -1, NULL, 0, NULL, NULL );
    if (!bufferA || *len < (ULONG)req_bytes)
    {
        if (bufferA && *len) bufferA[0] = 0;
        *len = req_bytes;
        return CR_BUFFER_SMALL;
    }

    WideCharToMultiByte( CP_ACP, 0, nameW, -1, bufferA, *len, NULL, NULL );
    *len = req_bytes;
    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Class_NameW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_NameW( GUID *class, WCHAR *buffer, ULONG *len, ULONG flags )
{
    return CM_Get_Class_Name_ExW( class, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Class_NameA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_NameA( GUID *class, char *buffer, ULONG *len, ULONG flags )
{
    return CM_Get_Class_Name_ExA( class, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Open_Class_Key_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Class_Key_ExW( GUID *class, const WCHAR *name, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags, HMACHINE machine )
{
    BOOL open;
    WCHAR buffer[39];
    LSTATUS err;
    DWORD disp = 0;

    TRACE( "class %s, name %s, access %#lx, disposition %#lx, hkey %p, flags %#lx, machine %p\n",
           debugstr_guid(class), debugstr_w(name), access, disposition, hkey, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!hkey) return CR_INVALID_POINTER;
    *hkey = NULL;
    if (disposition & ~1) return CR_INVALID_DATA;
    if (flags & ~CM_OPEN_CLASS_KEY_BITS) return CR_INVALID_FLAG;
    if (flags == CM_OPEN_CLASS_KEY_INTERFACE && name) return CR_INVALID_DATA;

    open = (disposition == RegDisposition_OpenExisting);
    if (!class) *buffer = 0;
    else guid_string( class, buffer, ARRAY_SIZE(buffer) );

    if (flags == CM_OPEN_CLASS_KEY_INSTALLER)
    {
        if (!open && class && name && *name)
        {
            HKEY root = cache_root_key( HKEY_LOCAL_MACHINE, control_classW, NULL );
            if (root == (HKEY)-1) return CR_NO_SUCH_REGISTRY_KEY;
            err = RegCreateKeyExW( root, buffer, 0, NULL, 0, access | KEY_SET_VALUE, NULL, hkey, &disp );
            if (err == ERROR_ACCESS_DENIED)
                err = RegCreateKeyExW( root, buffer, 0, NULL, 0, access, NULL, hkey, &disp );
            else if (!err && disp == REG_CREATED_NEW_KEY)
            {
                RegSetValueExW( *hkey, L"Class", 0, REG_SZ, (const BYTE *)name, (wcslen( name ) + 1) * sizeof(WCHAR) );
                RegCloseKey( *hkey );
                err = RegOpenKeyExW( root, buffer, 0, access, hkey );
            }
            return map_error( err );
        }
        return map_error( open_class_key( HKEY_LOCAL_MACHINE, buffer, access, open, hkey ) );
    }

    return map_error( open_device_classes_key( HKEY_LOCAL_MACHINE, buffer, access, open, hkey ) );
}

/***********************************************************************
 *           CM_Open_Class_Key_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Class_Key_ExA( GUID *class, const char *nameA, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags, HMACHINE machine )
{
    WCHAR nameW[MAX_PATH];

    TRACE( "guid %s, nameA %s, access %#lx, disposition %#lx, hkey %p, flags %#lx\n", debugstr_guid(class), debugstr_a(nameA), access, disposition, hkey, flags );

    if (nameA && !MultiByteToWideChar( CP_ACP, 0, nameA, -1, nameW, ARRAY_SIZE(nameW) ))
        return CR_INVALID_DATA;
    return CM_Open_Class_Key_ExW( class, nameA ? nameW : NULL, access, disposition, hkey, flags, machine );
}

/***********************************************************************
 *           CM_Open_Class_KeyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Class_KeyW( GUID *class, const WCHAR *name, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags )
{
    return CM_Open_Class_Key_ExW( class, name, access, disposition, hkey, flags, NULL );
}

/***********************************************************************
 *           CM_Open_Class_KeyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Class_KeyA( GUID *class, const char *name, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags )
{
    return CM_Open_Class_Key_ExA( class, name, access, disposition, hkey, flags, NULL );
}

/***********************************************************************
 *           CM_Delete_Class_Key_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_Class_Key_Ex( GUID *class, ULONG flags, HMACHINE machine )
{
    WCHAR buffer[39];
    HKEY base;
    LSTATUS err;

    TRACE( "class %s, flags %#lx, machine %p\n", debugstr_guid(class), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class) return CR_INVALID_POINTER;
    if (flags & ~CM_DELETE_CLASS_BITS) return CR_INVALID_FLAG;

    base = cache_root_key( HKEY_LOCAL_MACHINE,
                           (flags & CM_DELETE_CLASS_INTERFACE) ? device_classesW : control_classW, NULL );
    if (base == (HKEY)-1) return CR_NO_SUCH_REGISTRY_KEY;
    guid_string( class, buffer, ARRAY_SIZE(buffer) );

    if (flags & CM_DELETE_CLASS_SUBKEYS)
        err = RegDeleteTreeW( base, buffer );
    else
        err = RegDeleteKeyW( base, buffer );

    if (err == ERROR_FILE_NOT_FOUND) return CR_NO_SUCH_REGISTRY_KEY;
    if (err == ERROR_ACCESS_DENIED) return CR_ACCESS_DENIED;
    return err ? CR_REGISTRY_ERROR : CR_SUCCESS;
}

/***********************************************************************
 *           CM_Delete_Class_Key (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_Class_Key( GUID *class, ULONG flags )
{
    return CM_Delete_Class_Key_Ex( class, flags, NULL );
}

static BOOL is_valid_class_reg_property( ULONG property )
{
    switch (property)
    {
    case CM_CRP_UPPERFILTERS:
    case CM_CRP_LOWERFILTERS:
    case CM_CRP_SECURITY:
    case CM_CRP_SECURITY_SDS:
    case CM_CRP_DEVTYPE:
    case CM_CRP_EXCLUSIVE:
    case CM_CRP_CHARACTERISTICS:
        return TRUE;
    default:
        return FALSE;
    }
}

/***********************************************************************
 *           CM_Get_Class_Registry_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Registry_PropertyW( GUID *class, ULONG property, ULONG *type, void *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    struct property prop;
    LSTATUS err;

    TRACE( "class %s, property %#lx, type %p, buffer %p, len %p, flags %#lx, machine %p\n", debugstr_guid(class), property, type, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class) return CR_INVALID_POINTER;
    if ((err = init_registry_property( &prop, &DEVPKEY_DeviceClass_UpperFilters, property, type, buffer, len, FALSE ))) return map_error( err );
    if (flags) return CR_INVALID_FLAG;
    if (property < CM_CRP_MIN || property > CM_CRP_MAX) return CR_INVALID_PROPERTY;

    return map_error( get_class_property( class, FALSE, &prop ) );
}

/***********************************************************************
 *           CM_Get_Class_Registry_PropertyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Registry_PropertyA( GUID *class, ULONG property, ULONG *type, void *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    struct property prop;
    LSTATUS err;

    TRACE( "class %s, property %#lx, type %p, buffer %p, len %p, flags %#lx, machine %p\n", debugstr_guid(class), property, type, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class) return CR_INVALID_POINTER;
    if ((err = init_registry_property( &prop, &DEVPKEY_DeviceClass_UpperFilters, property, type, buffer, len, TRUE ))) return map_error( err );
    if (flags) return CR_INVALID_FLAG;
    if (property < CM_CRP_MIN || property > CM_CRP_MAX) return CR_INVALID_PROPERTY;

    return map_error( get_class_property( class, FALSE, &prop ) );
}

static LSTATUS set_reg_sz_normalized( HKEY hkey, const WCHAR *name, DWORD reg_type, const void *buffer, ULONG len )
{
    WCHAR *tmp = NULL;
    ULONG wchars;
    LSTATUS err;

    if (!len)
    {
        err = RegDeleteValueW( hkey, name );
        return err == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : err;
    }

    if (reg_type == REG_SZ || reg_type == REG_EXPAND_SZ)
    {
        if (len > 0x7ffffffb) return ERROR_OUTOFMEMORY;
        wchars = len / sizeof(WCHAR);
        if (len % sizeof(WCHAR) || !wchars || ((const WCHAR *)buffer)[wchars - 1] != 0)
        {
            tmp = calloc( wchars + 1, sizeof(WCHAR) );
            if (!tmp) return ERROR_OUTOFMEMORY;
            memcpy( tmp, buffer, wchars * sizeof(WCHAR) );
            err = RegSetValueExW( hkey, name, 0, reg_type, (const BYTE *)tmp, (wchars + 1) * sizeof(WCHAR) );
            free( tmp );
            return err;
        }
        return RegSetValueExW( hkey, name, 0, reg_type, buffer, len );
    }

    if (reg_type == REG_MULTI_SZ)
    {
        const WCHAR *wbuf = buffer;
        if (len > 0x7ffffffb) return ERROR_OUTOFMEMORY;
        wchars = len / sizeof(WCHAR);
        if (len % sizeof(WCHAR) || wchars < 2 || wbuf[wchars - 1] != 0 || wbuf[wchars - 2] != 0)
        {
            ULONG extra = (wchars >= 1 && wbuf[wchars - 1] == 0) ? 1 : 2;
            tmp = calloc( wchars + extra, sizeof(WCHAR) );
            if (!tmp) return ERROR_OUTOFMEMORY;
            memcpy( tmp, buffer, wchars * sizeof(WCHAR) );
            err = RegSetValueExW( hkey, name, 0, reg_type, (const BYTE *)tmp, (wchars + extra) * sizeof(WCHAR) );
            free( tmp );
            return err;
        }
        return RegSetValueExW( hkey, name, 0, reg_type, buffer, len );
    }

    return RegSetValueExW( hkey, name, 0, reg_type, buffer, len );
}

static LSTATUS set_security_sds_value( HKEY hkey, const WCHAR *val_name, const WCHAR *sddl, ULONG len )
{
    PSECURITY_DESCRIPTOR sd = NULL;
    ULONG sd_len = 0;
    WCHAR *tmp = NULL;
    LSTATUS err;

    if (!len)
    {
        err = RegDeleteValueW( hkey, val_name );
        return err == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : err;
    }

    {
        ULONG wchars = len / sizeof(WCHAR);
        if (!(tmp = calloc( wchars + 1, sizeof(WCHAR) ))) return ERROR_OUTOFMEMORY;
        memcpy( tmp, sddl, wchars * sizeof(WCHAR) );
    }

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW( tmp, SDDL_REVISION_1, &sd, &sd_len ))
    {
        free( tmp );
        return ERROR_INVALID_DATA;
    }
    free( tmp );

    err = RegSetValueExW( hkey, val_name, 0, REG_BINARY, (const BYTE *)sd, sd_len );
    LocalFree( sd );
    return err;
}

static LSTATUS convert_ansi_buffer_to_wide( const void *buffer, ULONG len, DWORD reg_type, WCHAR **out_buf, ULONG *out_len )
{
    int wchars;
    WCHAR *wbuf;

    *out_buf = NULL;
    *out_len = 0;
    if (!len) return ERROR_SUCCESS;

    if (reg_type == REG_SZ || reg_type == REG_EXPAND_SZ)
    {
        wchars = MultiByteToWideChar( CP_ACP, 0, buffer, len, NULL, 0 );
        if (wchars <= 0) return ERROR_INVALID_DATA;
        if (!(wbuf = calloc( wchars + 1, sizeof(WCHAR) ))) return ERROR_OUTOFMEMORY;
        MultiByteToWideChar( CP_ACP, 0, buffer, len, wbuf, wchars );
        if (!wbuf[wchars - 1]) *out_len = wchars * sizeof(WCHAR);
        else *out_len = (wchars + 1) * sizeof(WCHAR);
        *out_buf = wbuf;
        return ERROR_SUCCESS;
    }

    if (reg_type == REG_MULTI_SZ)
    {
        wchars = MultiByteToWideChar( CP_ACP, 0, buffer, len, NULL, 0 );
        if (wchars <= 0) return ERROR_INVALID_DATA;
        if (!(wbuf = calloc( wchars + 2, sizeof(WCHAR) ))) return ERROR_OUTOFMEMORY;
        MultiByteToWideChar( CP_ACP, 0, buffer, len, wbuf, wchars );
        *out_len = wchars * sizeof(WCHAR);
        *out_buf = wbuf;
        return ERROR_SUCCESS;
    }

    return ERROR_SUCCESS;
}

/***********************************************************************
 *      CM_Set_Class_Registry_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_Class_Registry_PropertyW( GUID *class, ULONG property, const void *buffer,
                                                  ULONG len, ULONG flags, HMACHINE machine )
{
    WCHAR path[39];
    HKEY class_key, target_key;
    LSTATUS err;

    TRACE( "class %s, property %#lx, buffer %p, length %#lx, flags %#lx, machine %p\n",
           debugstr_guid( class ), property, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class) return CR_INVALID_POINTER;
    if (!buffer && len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (!is_valid_class_reg_property( property )) return CR_INVALID_PROPERTY;

    guid_string( class, path, ARRAY_SIZE(path) );
    if ((err = open_class_key( HKEY_LOCAL_MACHINE, path, KEY_SET_VALUE | KEY_CREATE_SUB_KEY, TRUE, &class_key )))
        return map_error( err );

    switch (property)
    {
    case CM_CRP_UPPERFILTERS:
        err = set_reg_sz_normalized( class_key, L"UpperFilters", REG_MULTI_SZ, buffer, len );
        break;
    case CM_CRP_LOWERFILTERS:
        err = set_reg_sz_normalized( class_key, L"LowerFilters", REG_MULTI_SZ, buffer, len );
        break;
    case CM_CRP_SECURITY:
    case CM_CRP_SECURITY_SDS:
    case CM_CRP_DEVTYPE:
    case CM_CRP_EXCLUSIVE:
    case CM_CRP_CHARACTERISTICS:
        if ((property == CM_CRP_DEVTYPE || property == CM_CRP_EXCLUSIVE || property == CM_CRP_CHARACTERISTICS) &&
            len && len != sizeof(DWORD))
        {
            RegCloseKey( class_key );
            return CR_INVALID_DATA;
        }
        if ((err = open_key( class_key, L"Properties", KEY_SET_VALUE, len == 0, &target_key )))
        {
            if (len == 0 && err == ERROR_FILE_NOT_FOUND) err = ERROR_SUCCESS;
            break;
        }
        if (property == CM_CRP_SECURITY)
            err = set_reg_sz_normalized( target_key, L"Security", REG_BINARY, buffer, len );
        else if (property == CM_CRP_SECURITY_SDS)
            err = set_security_sds_value( target_key, L"Security", buffer, len );
        else if (property == CM_CRP_DEVTYPE)
            err = set_reg_sz_normalized( target_key, L"DeviceType", REG_DWORD, buffer, len );
        else if (property == CM_CRP_EXCLUSIVE)
            err = set_reg_sz_normalized( target_key, L"Exclusive", REG_DWORD, buffer, len );
        else
            err = set_reg_sz_normalized( target_key, L"DeviceCharacteristics", REG_DWORD, buffer, len );
        RegCloseKey( target_key );
        break;
    default:
        err = ERROR_UNKNOWN_PROPERTY;
        break;
    }

    RegCloseKey( class_key );
    return map_error( err );
}

/***********************************************************************
 *      CM_Set_Class_Registry_PropertyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_Class_Registry_PropertyA( GUID *class, ULONG property, const void *buffer,
                                                  ULONG len, ULONG flags, HMACHINE machine )
{
    DWORD reg_type = 0;
    WCHAR *wbuf = NULL;
    ULONG wlen = 0;
    CONFIGRET ret;

    TRACE( "class %s, property %#lx, buffer %p, length %#lx, flags %#lx, machine %p\n",
           debugstr_guid( class ), property, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!class) return CR_INVALID_POINTER;
    if (!buffer && len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (!is_valid_class_reg_property( property )) return CR_INVALID_PROPERTY;

    if (property == CM_CRP_UPPERFILTERS || property == CM_CRP_LOWERFILTERS) reg_type = REG_MULTI_SZ;
    else if (property == CM_CRP_SECURITY_SDS) reg_type = REG_SZ;

    if (reg_type && len)
    {
        LSTATUS err = convert_ansi_buffer_to_wide( buffer, len, reg_type, &wbuf, &wlen );
        if (err) return map_error( err );
        ret = CM_Set_Class_Registry_PropertyW( class, property, wbuf, wlen, flags, machine );
        free( wbuf );
        return ret;
    }

    return CM_Set_Class_Registry_PropertyW( class, property, buffer, len, flags, machine );
}

/***********************************************************************
 *           CM_Get_Class_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Property_ExW( const GUID *class, const DEVPROPKEY *key, DEVPROPTYPE *type, BYTE *buffer, ULONG *size, ULONG flags, HMACHINE machine )
{
    struct property prop;
    BOOL is_interface;
    LSTATUS err;

    TRACE( "class %s, key %s, type %p, buffer %p, size %p, flags %#lx, machine %p\n", debugstr_guid(class), debugstr_DEVPROPKEY(key), type, buffer, size, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags & 0x7ffffffe) return CR_INVALID_FLAG;
    if (!class) return CR_INVALID_POINTER;
    if (!type || !size || (!buffer && *size)) return CR_INVALID_POINTER;
    if (!key) return CR_FAILURE;
    if ((err = init_property( &prop, key, type, buffer, size, TRUE ))) return map_error( err );
    if (flags & 0x80000000) prop.flags |= PROP_FLAG_RAW;

    is_interface = (flags & CM_CLASS_PROPERTY_INTERFACE) != 0;
    return map_error( get_class_property( class, is_interface, &prop ) );
}

/***********************************************************************
 *           CM_Get_Class_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_PropertyW( const GUID *class, const DEVPROPKEY *key, DEVPROPTYPE *type, BYTE *buffer, ULONG *size, ULONG flags )
{
    return CM_Get_Class_Property_ExW( class, key, type, buffer, size, flags, NULL );
}

/***********************************************************************
 *           CM_Set_Class_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_Class_Property_ExW( const GUID *class, const DEVPROPKEY *key, DEVPROPTYPE type,
                                            const BYTE *buffer, ULONG size, ULONG flags, HMACHINE machine )
{
    BOOL is_interface;
    WCHAR path[39];
    HKEY hkey;
    LSTATUS err;
    UINT i;

    TRACE( "class %s, key %s, type %#lx, buffer %p, size %lu, flags %#lx, machine %p\n",
           debugstr_guid(class), debugstr_DEVPROPKEY(key), type, buffer, size, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags & 0x7ffffffe) return CR_INVALID_FLAG;
    if (!class) return CR_INVALID_POINTER;
    if (!buffer && size) return CR_INVALID_POINTER;
    if (!key) return CR_FAILURE;
    if (type == DEVPROP_TYPE_EMPTY && (buffer || size)) return CR_INVALID_DATA;

    is_interface = (flags & CM_CLASS_PROPERTY_INTERFACE) != 0;
    guid_string( class, path, ARRAY_SIZE(path) );
    if (is_interface)
        err = open_device_classes_key( HKEY_LOCAL_MACHINE, path, KEY_SET_VALUE | KEY_CREATE_SUB_KEY, TRUE, &hkey );
    else
        err = open_class_key( HKEY_LOCAL_MACHINE, path, KEY_SET_VALUE | KEY_CREATE_SUB_KEY, TRUE, &hkey );
    if (err) return map_error( err );

    if (is_interface)
    {
        if (!memcmp( key, &DEVPKEY_DeviceInterfaceClass_DefaultInterface, sizeof(*key) ))
        {
            if (type == DEVPROP_TYPE_EMPTY)
                err = set_reg_sz_normalized( hkey, L"Default", REG_SZ, NULL, 0 );
            else if (type == DEVPROP_TYPE_STRING)
                err = set_reg_sz_normalized( hkey, L"Default", REG_SZ, buffer, size );
            else
                err = ERROR_INVALID_DATA;
        }
        else
            err = set_property_value( hkey, L"Properties\\", key, type, buffer, size );
        RegCloseKey( hkey );
        return map_error( err );
    }

    if (!memcmp( key, &DEVPKEY_DeviceClass_SecuritySDS, sizeof(*key) ))
    {
        HKEY props_key;
        if ((err = open_key( hkey, L"Properties", KEY_SET_VALUE, type == DEVPROP_TYPE_EMPTY, &props_key )))
        {
            if (type == DEVPROP_TYPE_EMPTY && err == ERROR_FILE_NOT_FOUND) err = ERROR_SUCCESS;
        }
        else
        {
            err = set_security_sds_value( props_key, L"Security", (const WCHAR *)buffer, type == DEVPROP_TYPE_EMPTY ? 0 : size );
            RegCloseKey( props_key );
        }
        RegCloseKey( hkey );
        return map_error( err );
    }

    for (i = 0; i < ARRAY_SIZE(class_properties); i++)
    {
        const struct property_desc *desc = class_properties + i;
        if (memcmp( desc->key, key, sizeof(*key) )) continue;
        if (desc->name)
        {
            HKEY target = hkey;
            if (desc->in_props_subkey)
            {
                if ((err = open_key( hkey, L"Properties", KEY_SET_VALUE, type == DEVPROP_TYPE_EMPTY, &target )))
                {
                    if (type == DEVPROP_TYPE_EMPTY && err == ERROR_FILE_NOT_FOUND) err = ERROR_SUCCESS;
                    RegCloseKey( hkey );
                    return map_error( err );
                }
            }
            if (type == DEVPROP_TYPE_EMPTY)
            {
                err = RegDeleteValueW( target, desc->name );
                if (err == ERROR_FILE_NOT_FOUND) err = ERROR_SUCCESS;
            }
            else if (desc->type == DEVPROP_TYPE_BOOLEAN && size == 1)
            {
                if (desc->in_props_subkey)
                {
                    DWORD dw = buffer[0] ? 1 : 0;
                    err = RegSetValueExW( target, desc->name, 0, REG_DWORD, (const BYTE *)&dw, sizeof(dw) );
                }
                else
                {
                    const WCHAR *s = buffer[0] ? L"1" : L"0";
                    err = RegSetValueExW( target, desc->name, 0, REG_SZ, (const BYTE *)s, 2 * sizeof(WCHAR) );
                }
            }
            else
            {
                DWORD rtype = devprop_type_to_reg_type( key, desc->type );
                err = set_reg_sz_normalized( target, desc->name, rtype, buffer, size );
            }
            if (target != hkey) RegCloseKey( target );
            RegCloseKey( hkey );
            return map_error( err );
        }
        break;
    }

    err = set_property_value( hkey, L"Properties\\", key, type, buffer, size );
    RegCloseKey( hkey );
    return map_error( err );
}

/***********************************************************************
 *           CM_Set_Class_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_Class_PropertyW( const GUID *class, const DEVPROPKEY *key, DEVPROPTYPE type,
                                         const BYTE *buffer, ULONG size, ULONG flags )
{
    return CM_Set_Class_Property_ExW( class, key, type, buffer, size, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Class_Property_Keys_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Property_Keys_Ex( const GUID *class, DEVPROPKEY *keys, ULONG *count, ULONG flags, HMACHINE machine )
{
    BOOL is_interface;
    LSTATUS err;

    TRACE( "class %s, keys %p, size %p, flags %#lx, machine %p\n", debugstr_guid(class), keys, count, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags & ~CM_CLASS_PROPERTY_BITS) return CR_INVALID_FLAG;
    if (!class) return CR_INVALID_POINTER;
    if (!count) return CR_INVALID_POINTER;
    if (*count && !keys) return CR_INVALID_POINTER;

    is_interface = (flags & CM_CLASS_PROPERTY_INTERFACE) != 0;
    err = get_class_property_keys( class, is_interface, keys, count );
    if (err && err != ERROR_MORE_DATA) *count = 0;
    return map_error( err );
}

/***********************************************************************
 *           CM_Get_Class_Property_Keys (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Class_Property_Keys( const GUID *class, DEVPROPKEY *keys, ULONG *count, ULONG flags )
{
    return CM_Get_Class_Property_Keys_Ex( class, keys, count, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_Interface_List_Size_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_List_Size_ExW( ULONG *len, GUID *class, DEVINSTID_W instance_id, ULONG flags, HMACHINE machine )
{
    BOOL all = flags == CM_GET_DEVICE_INTERFACE_LIST_ALL_DEVICES;

    TRACE( "len %p, class %s, instance %s, flags %#lx, machine %p\n", len, debugstr_guid(class), debugstr_w(instance_id), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!len) return CR_INVALID_POINTER;
    if (flags & ~CM_GET_DEVICE_INTERFACE_LIST_BITS) return CR_INVALID_FLAG;

    *len = 0;
    if (!class) return CR_FAILURE;
    if (instance_id && *instance_id && !validate_device_id( instance_id ))
        return CR_INVALID_DEVNODE;

    return map_error( enum_device_interface_list( class, instance_id, all, enum_objects_sizeW, len ) );
}

/***********************************************************************
 *           CM_Get_Device_Interface_List_Size_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_List_Size_ExA( ULONG *len, GUID *class, DEVINSTID_A instance_idA, ULONG flags, HMACHINE machine )
{
    BOOL all = flags == CM_GET_DEVICE_INTERFACE_LIST_ALL_DEVICES;
    WCHAR instance_idW[MAX_PATH];

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!len) return CR_INVALID_POINTER;
    if (flags & ~CM_GET_DEVICE_INTERFACE_LIST_BITS) return CR_INVALID_FLAG;

    *len = 0;
    if (!class) return CR_FAILURE;

    if (instance_idA)
    {
        if (!MultiByteToWideChar( CP_ACP, 0, instance_idA, -1, instance_idW, ARRAY_SIZE(instance_idW) ))
            return CR_INVALID_DEVNODE;
        if (*instance_idW && !validate_device_id( instance_idW ))
            return CR_INVALID_DEVNODE;
    }

    return map_error( enum_device_interface_list( class, instance_idA ? instance_idW : NULL, all, enum_objects_sizeA, len ) );
}

/***********************************************************************
 *           CM_Get_Device_Interface_List_SizeW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_List_SizeW( ULONG *len, GUID *class, DEVINSTID_W instance_id, ULONG flags )
{
    return CM_Get_Device_Interface_List_Size_ExW( len, class, instance_id, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_Interface_List_SizeA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_List_SizeA( ULONG *len, GUID *class, DEVINSTID_A instance_id, ULONG flags )
{
    return CM_Get_Device_Interface_List_Size_ExA( len, class, instance_id, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_Interface_List_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_List_ExW( GUID *class, DEVINSTID_W instance_id, WCHAR *buffer, ULONG len, ULONG flags, HMACHINE machine )
{
    struct enum_objects_append_params params = {.buffer = buffer, .len = len};
    BOOL all = flags == CM_GET_DEVICE_INTERFACE_LIST_ALL_DEVICES;

    TRACE( "class %s, instance %s, buffer %p, len %lu, flags %#lx, machine %p\n", debugstr_guid(class), debugstr_w(instance_id), buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!buffer) return CR_INVALID_POINTER;
    if (!len) return CR_BUFFER_SMALL;
    if (flags & ~CM_GET_DEVICE_INTERFACE_LIST_BITS) return CR_INVALID_FLAG;
    if (!class) return CR_FAILURE;
    if (instance_id && *instance_id && !validate_device_id( instance_id ))
        return CR_INVALID_DEVNODE;

    memset( buffer, 0, len * sizeof(WCHAR) );
    return map_error( enum_device_interface_list( class, instance_id, all, enum_objects_append, &params ) );
}

/***********************************************************************
 *           CM_Get_Device_Interface_List_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_List_ExA( GUID *class, DEVINSTID_A instance_idA, char *bufferA, ULONG len, ULONG flags, HMACHINE machine )
{
    WCHAR instance_idW[MAX_PATH], *bufferW;
    CONFIGRET ret;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (bufferA && len)
    {
        if (len > 0x7fffffff / sizeof(WCHAR)) return CR_OUT_OF_MEMORY;
        if (!(bufferW = calloc( len, sizeof(WCHAR) ))) return CR_OUT_OF_MEMORY;
    }
    else
        bufferW = NULL;
    if (instance_idA)
    {
        if (!MultiByteToWideChar( CP_ACP, 0, instance_idA, -1, instance_idW, ARRAY_SIZE(instance_idW) ))
        {
            free( bufferW );
            return CR_INVALID_DEVNODE;
        }
    }
    ret = CM_Get_Device_Interface_List_ExW( class, instance_idA ? instance_idW : NULL, bufferA ? bufferW : NULL, len, flags, machine );
    if (!ret && bufferA && !WideCharToMultiByte( CP_ACP, 0, bufferW, len, bufferA, len, NULL, NULL ))
    {
        if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) ret = CR_BUFFER_SMALL;
        else ret = CR_FAILURE;
    }
    free( bufferW );

    return ret;
}

/***********************************************************************
 *           CM_Get_Device_Interface_ListW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_ListW( GUID *class, DEVINSTID_W instance_id, WCHAR *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Device_Interface_List_ExW( class, instance_id, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_Interface_ListA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_ListA( GUID *class, DEVINSTID_A instance_id, char *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Device_Interface_List_ExA( class, instance_id, buffer, len, flags, NULL );
}

static void format_interface_symlink( const struct device *dev, const GUID *class, const WCHAR *reference,
                                      WCHAR *inst_id, DWORD inst_id_chars, WCHAR *inst_hash, DWORD inst_hash_chars,
                                      WCHAR *class_str, WCHAR *symlink, DWORD symlink_chars )
{
    WCHAR *p;

    format_device_id( dev, inst_id, inst_id_chars );
    wcsupr( inst_id );
    lstrcpynW( inst_hash, inst_id, inst_hash_chars );
    for (p = inst_hash; *p; p++)
        if (*p == '\\') *p = '#';

    guid_string( class, class_str, 39 );

    if (reference && *reference)
        swprintf( symlink, symlink_chars, L"\\\\?\\%s#%s\\%s", inst_hash, class_str, reference );
    else
        swprintf( symlink, symlink_chars, L"\\\\?\\%s#%s", inst_hash, class_str );
}

/***********************************************************************
 *           CM_Register_Device_Interface_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Register_Device_Interface_ExW( DEVINST node, GUID *class, const WCHAR *reference,
                                                   WCHAR *iface_buf, ULONG *len, ULONG flags, HMACHINE machine )
{
    WCHAR inst_id[MAX_PATH], inst_hash[MAX_PATH], class_str[39], symlink[MAX_PATH * 2];
    WCHAR key_path[MAX_PATH * 2], ref_subkey[MAX_PATH];
    struct device dev;
    HKEY iface_key, ref_key;
    ULONG req_chars;
    LSTATUS err;

    TRACE( "node %#lx, class %s, reference %s, iface %p, len %p, flags %#lx, machine %p\n",
           node, debugstr_guid(class), debugstr_w(reference), iface_buf, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!class || !iface_buf || !len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    if (reference && *reference && wcschr( reference, '\\' ))
        return CR_INVALID_REFERENCE_STRING;

    format_interface_symlink( &dev, class, reference, inst_id, ARRAY_SIZE(inst_id),
                              inst_hash, ARRAY_SIZE(inst_hash), class_str, symlink, ARRAY_SIZE(symlink) );

    req_chars = wcslen( symlink ) + 1;
    if (*len < req_chars)
    {
        *len = req_chars;
        return CR_BUFFER_SMALL;
    }

    swprintf( key_path, ARRAY_SIZE(key_path), L"%s\\##?#%s#%s", class_str, inst_hash, class_str );
    if ((err = open_device_classes_key( HKEY_LOCAL_MACHINE, key_path, KEY_SET_VALUE | KEY_CREATE_SUB_KEY, FALSE, &iface_key )))
        return map_error( err );

    err = RegSetValueExW( iface_key, L"DeviceInstance", 0, REG_SZ, (const BYTE *)inst_id, (wcslen( inst_id ) + 1) * sizeof(WCHAR) );
    if (!err)
    {
        swprintf( ref_subkey, ARRAY_SIZE(ref_subkey), L"#%s", (reference && *reference) ? reference : L"" );
        if (!(err = open_key( iface_key, ref_subkey, KEY_SET_VALUE, FALSE, &ref_key )))
        {
            err = RegSetValueExW( ref_key, L"SymbolicLink", 0, REG_SZ, (const BYTE *)symlink, req_chars * sizeof(WCHAR) );
            RegCloseKey( ref_key );
        }
    }
    RegCloseKey( iface_key );
    if (err) return map_error( err );

    memcpy( iface_buf, symlink, req_chars * sizeof(WCHAR) );
    *len = req_chars;
    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Register_Device_Interface_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Register_Device_Interface_ExA( DEVINST node, GUID *class, const char *referenceA,
                                                   char *ifaceA, ULONG *len, ULONG flags, HMACHINE machine )
{
    WCHAR refW[MAX_PATH], ifaceW[MAX_PATH * 2];
    WCHAR inst_id[MAX_PATH], inst_hash[MAX_PATH], class_str[39], symlink[MAX_PATH * 2];
    struct device dev;
    ULONG lenW = ARRAY_SIZE(ifaceW);
    CONFIGRET ret;
    int req_bytes;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!class || !ifaceA || !len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    if (referenceA && !MultiByteToWideChar( CP_ACP, 0, referenceA, -1, refW, ARRAY_SIZE(refW) ))
        return CR_INVALID_REFERENCE_STRING;
    if (referenceA && refW[0] && wcschr( refW, '\\' ))
        return CR_INVALID_REFERENCE_STRING;

    format_interface_symlink( &dev, class, referenceA ? refW : NULL, inst_id, ARRAY_SIZE(inst_id),
                              inst_hash, ARRAY_SIZE(inst_hash), class_str, symlink, ARRAY_SIZE(symlink) );
    req_bytes = WideCharToMultiByte( CP_ACP, 0, symlink, -1, NULL, 0, NULL, NULL );
    if (req_bytes <= 0) return CR_FAILURE;
    if (*len < (ULONG)req_bytes)
    {
        *len = req_bytes;
        return CR_BUFFER_SMALL;
    }

    if ((ret = CM_Register_Device_Interface_ExW( node, class, referenceA ? refW : NULL, ifaceW, &lenW, flags, machine )))
        return ret;

    if (!WideCharToMultiByte( CP_ACP, 0, ifaceW, -1, ifaceA, *len, NULL, NULL ))
        return CR_FAILURE;
    *len = req_bytes;
    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Register_Device_InterfaceW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Register_Device_InterfaceW( DEVINST node, GUID *class, const WCHAR *reference,
                                                WCHAR *iface, ULONG *len, ULONG flags )
{
    return CM_Register_Device_Interface_ExW( node, class, reference, iface, len, flags, NULL );
}

/***********************************************************************
 *           CM_Register_Device_InterfaceA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Register_Device_InterfaceA( DEVINST node, GUID *class, const char *reference,
                                                char *iface, ULONG *len, ULONG flags )
{
    return CM_Register_Device_Interface_ExA( node, class, reference, iface, len, flags, NULL );
}

/***********************************************************************
 *           CM_Unregister_Device_Interface_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Unregister_Device_Interface_ExW( const WCHAR *name, ULONG flags, HMACHINE machine )
{
    struct device_interface iface;
    HKEY iface_key, ref_key;
    WCHAR subname[MAX_PATH];
    LSTATUS err;

    TRACE( "name %s, flags %#lx, machine %p\n", debugstr_w(name), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!name) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (init_device_interface( &iface, name )) return CR_NO_SUCH_DEVICE_INTERFACE;

    if (open_device_interface_key( &iface, KEY_ALL_ACCESS, TRUE, &iface_key ))
        return CR_NO_SUCH_DEVICE_INTERFACE;

    if (open_key( iface_key, iface.refstr, KEY_QUERY_VALUE, TRUE, &ref_key ))
    {
        RegCloseKey( iface_key );
        return CR_NO_SUCH_DEVICE_INTERFACE;
    }
    RegCloseKey( ref_key );

    if (device_interface_enabled( iface_key, &iface ) == DEVPROP_TRUE)
    {
        RegCloseKey( iface_key );
        return CR_DEVICE_INTERFACE_ACTIVE;
    }

    err = RegDeleteTreeW( iface_key, iface.refstr );

    if (RegEnumKeyW( iface_key, 0, subname, ARRAY_SIZE(subname) ) == ERROR_NO_MORE_ITEMS)
    {
        WCHAR path[MAX_PATH * 2];
        HKEY root = cache_root_key( HKEY_LOCAL_MACHINE, device_classesW, NULL );
        RegCloseKey( iface_key );
        if (root != (HKEY)-1)
        {
            swprintf( path, ARRAY_SIZE(path), L"%s\\%s", iface.class, iface.name );
            RegDeleteKeyW( root, path );
        }
    }
    else
        RegCloseKey( iface_key );

    return map_error( err );
}

/***********************************************************************
 *           CM_Unregister_Device_Interface_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Unregister_Device_Interface_ExA( const char *ifaceA, ULONG flags, HMACHINE machine )
{
    WCHAR ifaceW[MAX_PATH * 2];
    if (ifaceA && !MultiByteToWideChar( CP_ACP, 0, ifaceA, -1, ifaceW, ARRAY_SIZE(ifaceW) ))
        return CR_NO_SUCH_DEVICE_INTERFACE;
    return CM_Unregister_Device_Interface_ExW( ifaceA ? ifaceW : NULL, flags, machine );
}

/***********************************************************************
 *           CM_Unregister_Device_InterfaceW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Unregister_Device_InterfaceW( const WCHAR *iface, ULONG flags )
{
    return CM_Unregister_Device_Interface_ExW( iface, flags, NULL );
}

/***********************************************************************
 *           CM_Unregister_Device_InterfaceA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Unregister_Device_InterfaceA( const char *iface, ULONG flags )
{
    return CM_Unregister_Device_Interface_ExA( iface, flags, NULL );
}

/***********************************************************************
 *           CM_Open_Device_Interface_Key_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Device_Interface_Key_ExW( const WCHAR *name, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags, HMACHINE machine )
{
    BOOL open;
    struct device_interface iface;
    WCHAR path[MAX_PATH];
    HKEY iface_key, ref_key;
    LSTATUS err;

    TRACE( "name %s, access %#lx, disposition %#lx, hkey %p, flags %#lx, machine %p\n", debugstr_w(name), access, disposition, hkey, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!hkey) return CR_INVALID_POINTER;
    *hkey = NULL;
    if (!name) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (disposition & ~1) return CR_INVALID_DATA;
    if (init_device_interface( &iface, name )) return CR_INVALID_DATA;

    open = (disposition == RegDisposition_OpenExisting);
    if (open_device_interface_key( &iface, KEY_ALL_ACCESS, TRUE, &iface_key )) return CR_NO_SUCH_DEVICE_INTERFACE;
    if (open_key( iface_key, iface.refstr, KEY_QUERY_VALUE, TRUE, &ref_key ))
    {
        RegCloseKey( iface_key );
        return CR_NO_SUCH_DEVICE_INTERFACE;
    }
    RegCloseKey( ref_key );

    swprintf( path, ARRAY_SIZE(path), L"%s\\Device Parameters", iface.refstr );
    err = open_key( iface_key, path, access, open, hkey );
    RegCloseKey( iface_key );

    return map_error( err );
}

/***********************************************************************
 *           CM_Open_Device_Interface_Key_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Device_Interface_Key_ExA( const char *ifaceA, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags, HMACHINE machine )
{
    WCHAR ifaceW[MAX_PATH * 2];

    TRACE( "ifaceA %s, access %#lx, disposition %#lx, hkey %p, flags %#lx\n", debugstr_a(ifaceA), access, disposition, hkey, flags );

    if (ifaceA && !MultiByteToWideChar( CP_ACP, 0, ifaceA, -1, ifaceW, ARRAY_SIZE(ifaceW) ))
        return CR_INVALID_DATA;
    return CM_Open_Device_Interface_Key_ExW( ifaceA ? ifaceW : NULL, access, disposition, hkey, flags, machine );
}

/***********************************************************************
 *           CM_Open_Device_Interface_KeyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Device_Interface_KeyW( const WCHAR *iface, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags )
{
    return CM_Open_Device_Interface_Key_ExW( iface, access, disposition, hkey, flags, NULL );
}

/***********************************************************************
 *           CM_Open_Device_Interface_KeyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_Device_Interface_KeyA( const char *iface, REGSAM access, REGDISPOSITION disposition, HKEY *hkey, ULONG flags )
{
    return CM_Open_Device_Interface_Key_ExA( iface, access, disposition, hkey, flags, NULL );
}

/***********************************************************************
 *           CM_Delete_Device_Interface_Key_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_Device_Interface_Key_ExW( const WCHAR *name, ULONG flags, HMACHINE machine )
{
    struct device_interface iface;
    WCHAR path[MAX_PATH];
    HKEY iface_key;
    LSTATUS err;

    TRACE( "name %s, flags %#lx, machine %p\n", debugstr_w(name), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!name) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (init_device_interface( &iface, name )) return CR_INVALID_DATA;

    if (open_device_interface_key( &iface, KEY_ALL_ACCESS, TRUE, &iface_key ))
        return CR_NO_SUCH_REGISTRY_KEY;

    swprintf( path, ARRAY_SIZE(path), L"%s\\Device Parameters", iface.refstr );
    err = RegDeleteTreeW( iface_key, path );
    RegCloseKey( iface_key );
    return map_error( err );
}

/***********************************************************************
 *           CM_Delete_Device_Interface_Key_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_Device_Interface_Key_ExA( const char *ifaceA, ULONG flags, HMACHINE machine )
{
    WCHAR ifaceW[MAX_PATH * 2];
    if (ifaceA && !MultiByteToWideChar( CP_ACP, 0, ifaceA, -1, ifaceW, ARRAY_SIZE(ifaceW) ))
        return CR_INVALID_DATA;
    return CM_Delete_Device_Interface_Key_ExW( ifaceA ? ifaceW : NULL, flags, machine );
}

/***********************************************************************
 *           CM_Delete_Device_Interface_KeyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_Device_Interface_KeyW( const WCHAR *iface, ULONG flags )
{
    return CM_Delete_Device_Interface_Key_ExW( iface, flags, NULL );
}

/***********************************************************************
 *           CM_Delete_Device_Interface_KeyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_Device_Interface_KeyA( const char *iface, ULONG flags )
{
    return CM_Delete_Device_Interface_Key_ExA( iface, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_Interface_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_Property_ExW( const WCHAR *name, const DEVPROPKEY *key, DEVPROPTYPE *type,
                                                       BYTE *buffer, ULONG *size, ULONG flags, HMACHINE machine )
{
    struct device_interface iface;
    struct property prop;
    LSTATUS err;

    TRACE( "name %s, key %p, type %p, buffer %p, size %p, flags %#lx, machine %p\n",
           debugstr_w(name), key, type, buffer, size, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags & 0x7fffffff) return CR_INVALID_FLAG;
    if (!name || !type || !size || (!buffer && *size)) return CR_INVALID_POINTER;
    if (!key) return CR_FAILURE;
    if ((err = init_property( &prop, key, type, buffer, size, TRUE ))) return map_error( err );
    if (flags & 0x80000000) prop.flags |= PROP_FLAG_RAW;

    if (init_device_interface( &iface, name ))
    {
        *size = 0;
        *type = DEVPROP_TYPE_EMPTY;
        return CR_NO_SUCH_DEVICE_INTERFACE;
    }

    err = get_device_interface_property( &iface, &prop );
    if (err == ERROR_FILE_NOT_FOUND) return CR_NO_SUCH_DEVICE_INTERFACE;
    return map_error( err );
}

/***********************************************************************
 *           CM_Get_Device_Interface_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_PropertyW( const WCHAR *iface, const DEVPROPKEY *key, DEVPROPTYPE *type, BYTE *buffer, ULONG *size, ULONG flags )
{
    return CM_Get_Device_Interface_Property_ExW( iface, key, type, buffer, size, flags, NULL );
}

/***********************************************************************
 *           CM_Set_Device_Interface_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_Device_Interface_Property_ExW( const WCHAR *name, const DEVPROPKEY *key, DEVPROPTYPE type,
                                                       const BYTE *buffer, ULONG size, ULONG flags, HMACHINE machine )
{
    struct device_interface iface;
    WCHAR prefix[MAX_PATH];
    HKEY hkey, ref_key;
    LSTATUS err;

    TRACE( "name %s, key %s, type %#lx, buffer %p, size %lu, flags %#lx, machine %p\n",
           debugstr_w(name), debugstr_DEVPROPKEY(key), type, buffer, size, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags & 0x7fffffff) return CR_INVALID_FLAG;
    if (!name || (!buffer && size)) return CR_INVALID_POINTER;
    if (!key) return CR_FAILURE;
    if (type == DEVPROP_TYPE_EMPTY && (buffer || size)) return CR_INVALID_DATA;
    if (init_device_interface( &iface, name )) return CR_NO_SUCH_DEVICE_INTERFACE;

    if (open_device_interface_key( &iface, KEY_SET_VALUE | KEY_CREATE_SUB_KEY | KEY_QUERY_VALUE, TRUE, &hkey ))
        return CR_NO_SUCH_DEVICE_INTERFACE;

    if (open_key( hkey, iface.refstr, KEY_QUERY_VALUE, TRUE, &ref_key ))
    {
        RegCloseKey( hkey );
        return CR_NO_SUCH_DEVICE_INTERFACE;
    }
    RegCloseKey( ref_key );

    swprintf( prefix, ARRAY_SIZE(prefix), L"%s\\Properties\\", iface.refstr );
    err = set_property_value( hkey, prefix, key, type, buffer, size );
    RegCloseKey( hkey );
    return map_error( err );
}

/***********************************************************************
 *           CM_Set_Device_Interface_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_Device_Interface_PropertyW( const WCHAR *iface, const DEVPROPKEY *key, DEVPROPTYPE type,
                                                    const BYTE *buffer, ULONG size, ULONG flags )
{
    return CM_Set_Device_Interface_Property_ExW( iface, key, type, buffer, size, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_Interface_Property_Keys_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_Property_Keys_ExW( const WCHAR *name, DEVPROPKEY *buffer, ULONG *size, ULONG flags, HMACHINE machine )
{
    struct device_interface iface;
    LSTATUS err;

    TRACE( "name %s, buffer %p, size %p, flags %#lx, machine %p\n", debugstr_w(name), buffer, size, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (!name || !size) return CR_INVALID_POINTER;
    if (*size && !buffer) return CR_INVALID_POINTER;
    if (init_device_interface( &iface, name ))
    {
        *size = 0;
        return CR_INVALID_DATA;
    }

    err = get_device_interface_property_keys( &iface, buffer, size );
    if (err && err != ERROR_MORE_DATA) *size = 0;
    if (err == ERROR_FILE_NOT_FOUND) return CR_NO_SUCH_DEVICE_INTERFACE;
    return map_error( err );
}

/***********************************************************************
 *           CM_Get_Device_Interface_Property_KeysW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_Property_KeysW( const WCHAR *iface, DEVPROPKEY *keys, ULONG *count, ULONG flags )
{
    return CM_Get_Device_Interface_Property_Keys_ExW( iface, keys, count, flags, NULL );
}

/***********************************************************************
 *      CM_Get_Device_Interface_Alias_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_Alias_ExW( const WCHAR *iface_name, GUID *alias_class, WCHAR *out_name,
                                                    ULONG *len, ULONG flags, HMACHINE machine )
{
    struct device_interface src;
    WCHAR instance[MAX_PATH], inst_hash[MAX_PATH], alias_class_str[39];
    WCHAR target_path[MAX_PATH * 2], symlink[MAX_PATH * 2], *p;
    HKEY src_key, dst_key, ref_key;
    ULONG req_chars;

    TRACE( "iface %s, class %s, name %p, len %p, flags %#lx, machine %p\n",
           debugstr_w(iface_name), debugstr_guid(alias_class), out_name, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!iface_name || !alias_class || !out_name || !len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (*len) out_name[0] = 0;

    if (init_device_interface( &src, iface_name )) return CR_NO_SUCH_DEVICE_INTERFACE;
    if (open_device_interface_key( &src, KEY_QUERY_VALUE, TRUE, &src_key ))
        return CR_NO_SUCH_DEVICE_INTERFACE;

    if (query_value( src_key, L"DeviceInstance", instance, sizeof(instance) ))
    {
        RegCloseKey( src_key );
        return CR_NO_SUCH_DEVICE_INTERFACE;
    }
    RegCloseKey( src_key );

    wcscpy( inst_hash, instance );
    for (p = inst_hash; *p; p++)
        if (*p == '\\') *p = '#';

    guid_string( alias_class, alias_class_str, ARRAY_SIZE(alias_class_str) );
    swprintf( target_path, ARRAY_SIZE(target_path), L"%s\\##?#%s#%s", alias_class_str, inst_hash, alias_class_str );

    if (open_device_classes_key( HKEY_LOCAL_MACHINE, target_path, KEY_QUERY_VALUE, TRUE, &dst_key ))
        return CR_NO_SUCH_DEVICE_INTERFACE;
    if (open_key( dst_key, src.refstr, KEY_QUERY_VALUE, TRUE, &ref_key ))
    {
        RegCloseKey( dst_key );
        return CR_NO_SUCH_DEVICE_INTERFACE;
    }
    RegCloseKey( ref_key );
    RegCloseKey( dst_key );

    if (src.refstr[1])
        swprintf( symlink, ARRAY_SIZE(symlink), L"\\\\?\\%s#%s\\%s", inst_hash, alias_class_str, src.refstr + 1 );
    else
        swprintf( symlink, ARRAY_SIZE(symlink), L"\\\\?\\%s#%s", inst_hash, alias_class_str );

    req_chars = wcslen( symlink ) + 1;
    if (*len < req_chars)
    {
        *len = req_chars;
        return CR_BUFFER_SMALL;
    }

    memcpy( out_name, symlink, req_chars * sizeof(WCHAR) );
    *len = req_chars;
    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Get_Device_Interface_Alias_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_Alias_ExA( const char *ifaceA, GUID *class, char *nameA, ULONG *len, ULONG flags, HMACHINE machine )
{
    WCHAR ifaceW[MAX_PATH * 2], outW[MAX_PATH * 2];
    ULONG lenW = ARRAY_SIZE(outW);
    CONFIGRET ret;
    int req_bytes;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!ifaceA || !class || !nameA || !len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (*len) nameA[0] = 0;

    if (!MultiByteToWideChar( CP_ACP, 0, ifaceA, -1, ifaceW, ARRAY_SIZE(ifaceW) ))
        return CR_INVALID_DATA;
    if ((ret = CM_Get_Device_Interface_Alias_ExW( ifaceW, class, outW, &lenW, flags, machine )))
        return ret;

    req_bytes = WideCharToMultiByte( CP_ACP, 0, outW, -1, NULL, 0, NULL, NULL );
    if (*len < (ULONG)req_bytes)
    {
        *len = req_bytes;
        return CR_BUFFER_SMALL;
    }
    WideCharToMultiByte( CP_ACP, 0, outW, -1, nameA, *len, NULL, NULL );
    *len = req_bytes;
    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Get_Device_Interface_AliasW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_AliasW( const WCHAR *iface, GUID *class, WCHAR *name, ULONG *len, ULONG flags )
{
    return CM_Get_Device_Interface_Alias_ExW( iface, class, name, len, flags, NULL );
}

/***********************************************************************
 *      CM_Get_Device_Interface_AliasA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_Interface_AliasA( const char *iface, GUID *class, char *name, ULONG *len, ULONG flags )
{
    return CM_Get_Device_Interface_Alias_ExA( iface, class, name, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_ID_List_Size_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_List_Size_ExW( ULONG *len, const WCHAR *filter, ULONG flags, HMACHINE machine )
{
    BOOL all = !(flags & CM_GETIDLIST_FILTER_PRESENT);
    LSTATUS err;
    GUID guid;

    TRACE( "len %p, filter %s, flags %#lx, machine %p\n", len, debugstr_w(filter), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!len) return CR_INVALID_POINTER;
    if (flags & ~CM_GETIDLIST_FILTER_BITS) return CR_INVALID_FLAG;
    if (flags & CM_GETIDLIST_DONOTGENERATE) FIXME( "CM_GETIDLIST_DONOTGENERATE not implemented!\n" );

    *len = 0;
    flags &= ~(CM_GETIDLIST_DONOTGENERATE | CM_GETIDLIST_FILTER_PRESENT);

    switch (flags)
    {
    case 0:
        err = enum_devices( NULL, NULL, NULL, all, enum_objects_sizeW, len );
        break;
    case CM_GETIDLIST_FILTER_ENUMERATOR:
        if (!filter) return CR_INVALID_POINTER;
        err = enum_devices( filter, NULL, NULL, all, enum_objects_sizeW, len );
        break;
    case CM_GETIDLIST_FILTER_CLASS:
        if (!filter) return CR_INVALID_POINTER;
        if (guid_from_string( filter, &guid )) return CR_INVALID_DATA;
        err = enum_devices( NULL, &DEVPKEY_Device_ClassGuid, filter, all, enum_objects_sizeW, len );
        break;
    case CM_GETIDLIST_FILTER_SERVICE:
        if (!filter) return CR_INVALID_POINTER;
        err = enum_devices( NULL, &DEVPKEY_Device_Service, filter, all, enum_objects_sizeW, len );
        break;
    case CM_GETIDLIST_FILTER_BUSRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_BusRelations, len, NULL, FALSE );
        break;
    case CM_GETIDLIST_FILTER_TRANSPORTRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_TransportRelations, len, NULL, FALSE );
        break;
    case CM_GETIDLIST_FILTER_EJECTRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_EjectionRelations, len, NULL, FALSE );
        break;
    case CM_GETIDLIST_FILTER_POWERRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_PowerRelations, len, NULL, FALSE );
        break;
    case CM_GETIDLIST_FILTER_REMOVALRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_RemovalRelations, len, NULL, FALSE );
        break;
    default:
        FIXME( "Unsupported flags %#lx\n", flags );
        return CR_INVALID_FLAG;
    }

    return map_error( err );
}

/***********************************************************************
 *           CM_Get_Device_ID_List_Size_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_List_Size_ExA( ULONG *len, const char *filterA, ULONG flags, HMACHINE machine )
{
    BOOL all = !(flags & CM_GETIDLIST_FILTER_PRESENT);
    WCHAR filterW[MAX_PATH];
    const WCHAR *filter = NULL;
    LSTATUS err;
    GUID guid;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!len) return CR_INVALID_POINTER;
    if (flags & ~CM_GETIDLIST_FILTER_BITS) return CR_INVALID_FLAG;

    *len = 0;
    if (filterA)
    {
        if (!MultiByteToWideChar( CP_ACP, 0, filterA, -1, filterW, ARRAY_SIZE(filterW) ))
            return CR_INVALID_DATA;
        filter = filterW;
    }

    flags &= ~(CM_GETIDLIST_DONOTGENERATE | CM_GETIDLIST_FILTER_PRESENT);
    switch (flags)
    {
    case 0:
        err = enum_devices( NULL, NULL, NULL, all, enum_objects_sizeA, len );
        break;
    case CM_GETIDLIST_FILTER_ENUMERATOR:
        if (!filter) return CR_INVALID_POINTER;
        err = enum_devices( filter, NULL, NULL, all, enum_objects_sizeA, len );
        break;
    case CM_GETIDLIST_FILTER_CLASS:
        if (!filter) return CR_INVALID_POINTER;
        if (guid_from_string( filter, &guid )) return CR_INVALID_DATA;
        err = enum_devices( NULL, &DEVPKEY_Device_ClassGuid, filter, all, enum_objects_sizeA, len );
        break;
    case CM_GETIDLIST_FILTER_SERVICE:
        if (!filter) return CR_INVALID_POINTER;
        err = enum_devices( NULL, &DEVPKEY_Device_Service, filter, all, enum_objects_sizeA, len );
        break;
    case CM_GETIDLIST_FILTER_BUSRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_BusRelations, len, NULL, TRUE );
        break;
    case CM_GETIDLIST_FILTER_TRANSPORTRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_TransportRelations, len, NULL, TRUE );
        break;
    case CM_GETIDLIST_FILTER_EJECTRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_EjectionRelations, len, NULL, TRUE );
        break;
    case CM_GETIDLIST_FILTER_POWERRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_PowerRelations, len, NULL, TRUE );
        break;
    case CM_GETIDLIST_FILTER_REMOVALRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_RemovalRelations, len, NULL, TRUE );
        break;
    default:
        return CR_INVALID_FLAG;
    }

    return map_error( err );
}

/***********************************************************************
 *           CM_Get_Device_ID_List_SizeW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_List_SizeW( ULONG *len, const WCHAR *filter, ULONG flags )
{
    return CM_Get_Device_ID_List_Size_ExW( len, filter, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_ID_List_SizeA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_List_SizeA( ULONG *len, const char *filter, ULONG flags )
{
    return CM_Get_Device_ID_List_Size_ExA( len, filter, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_ID_List_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_List_ExW( const WCHAR *filter, WCHAR *buffer, ULONG len, ULONG flags, HMACHINE machine )
{
    struct enum_objects_append_params params = {.buffer = buffer, .len = len};
    BOOL all = !(flags & CM_GETIDLIST_FILTER_PRESENT);
    LSTATUS err;
    GUID guid;

    TRACE( "filter %s, buffer %p, len %lu, flags %#lx, machine %p\n", debugstr_w(filter), buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!buffer || !len) return CR_INVALID_POINTER;
    if (flags & ~CM_GETIDLIST_FILTER_BITS) return CR_INVALID_FLAG;
    if (flags & CM_GETIDLIST_DONOTGENERATE) FIXME( "CM_GETIDLIST_DONOTGENERATE not implemented!\n" );

    *buffer = 0;
    flags &= ~(CM_GETIDLIST_DONOTGENERATE | CM_GETIDLIST_FILTER_PRESENT);

    switch (flags)
    {
    case 0:
        err = enum_devices( NULL, NULL, NULL, all, enum_objects_append, &params );
        break;
    case CM_GETIDLIST_FILTER_ENUMERATOR:
        if (!filter) return CR_INVALID_POINTER;
        err = enum_devices( filter, NULL, NULL, all, enum_objects_append, &params );
        break;
    case CM_GETIDLIST_FILTER_CLASS:
        if (!filter) return CR_INVALID_POINTER;
        if (guid_from_string( filter, &guid )) return CR_INVALID_DATA;
        err = enum_devices( NULL, &DEVPKEY_Device_ClassGuid, filter, all, enum_objects_append, &params );
        break;
    case CM_GETIDLIST_FILTER_SERVICE:
        if (!filter) return CR_INVALID_POINTER;
        err = enum_devices( NULL, &DEVPKEY_Device_Service, filter, all, enum_objects_append, &params );
        break;
    case CM_GETIDLIST_FILTER_BUSRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_BusRelations, &len, buffer, FALSE );
        break;
    case CM_GETIDLIST_FILTER_TRANSPORTRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_TransportRelations, &len, buffer, FALSE );
        break;
    case CM_GETIDLIST_FILTER_EJECTRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_EjectionRelations, &len, buffer, FALSE );
        break;
    case CM_GETIDLIST_FILTER_POWERRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_PowerRelations, &len, buffer, FALSE );
        break;
    case CM_GETIDLIST_FILTER_REMOVALRELATIONS:
        err = get_device_relation_strings( filter, &DEVPKEY_Device_RemovalRelations, &len, buffer, FALSE );
        break;
    default:
        WARN( "Unsupported flags %#lx\n", flags );
        return CR_INVALID_FLAG;
    }

    return map_error( err );
}

/***********************************************************************
 *           CM_Get_Device_ID_List_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_List_ExA( const char *filterA, char *bufferA, ULONG len, ULONG flags, HMACHINE machine )
{
    WCHAR filterW[MAX_PATH], *bufferW = NULL;
    CONFIGRET ret;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (filterA && !MultiByteToWideChar( CP_ACP, 0, filterA, -1, filterW, ARRAY_SIZE(filterW) ))
        return CR_INVALID_DATA;
    if (bufferA && len)
    {
        if (len > 0x7fffffff / sizeof(WCHAR)) return CR_OUT_OF_MEMORY;
        if (!(bufferW = calloc( len, sizeof(WCHAR) ))) return CR_OUT_OF_MEMORY;
    }
    ret = CM_Get_Device_ID_List_ExW( filterA ? filterW : NULL, bufferW, len, flags, machine );
    if (!ret && bufferA && len && !WideCharToMultiByte( CP_ACP, 0, bufferW, len, bufferA, len, NULL, NULL ))
    {
        if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) ret = CR_BUFFER_SMALL;
        else ret = CR_FAILURE;
    }
    free( bufferW );

    return ret;
}

/***********************************************************************
 *           CM_Get_Device_ID_ListW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_ListW( const WCHAR *filter, WCHAR *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Device_ID_List_ExW( filter, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_ID_ListA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_ListA( const char *filter, char *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Device_ID_List_ExA( filter, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Locate_DevNode_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Locate_DevNode_ExW( DEVINST *node, DEVINSTID_W instance_id, ULONG flags, HMACHINE machine )
{
    const WCHAR *instance = (instance_id && *instance_id) ? instance_id : L"HTREE\\ROOT\\0";
    struct device dev;
    LSTATUS err;
    HKEY hkey;

    TRACE( "node %p, instance_id %s, flags %#lx, machine %p\n", node, debugstr_w(instance_id), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_POINTER;
    if (flags & ~CM_LOCATE_DEVNODE_BITS) return CR_INVALID_FLAG;
    *node = 0;

    if (init_device( &dev, instance )) return CR_INVALID_DEVICE_ID;

    if (is_root_device( &dev ) || (flags & CM_LOCATE_DEVNODE_NOVALIDATION))
        return map_error_node( devnodes_intern( &dev, node ) );

    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE, TRUE, &hkey )))
        return map_error_node( err );

    if (!(flags & CM_LOCATE_DEVNODE_PHANTOM) && device_is_phantom( hkey ))
    {
        RegCloseKey( hkey );
        return CR_NO_SUCH_DEVNODE;
    }
    RegCloseKey( hkey );

    return map_error_node( devnodes_intern( &dev, node ) );
}

/***********************************************************************
 *           CM_Locate_DevNode_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Locate_DevNode_ExA( DEVINST *node, DEVINSTID_A instance_idA, ULONG flags, HMACHINE machine )
{
    WCHAR instance_idW[MAX_PATH];

    TRACE( "node %p, instance_idA %s, flags %#lx, machine %p\n", node, debugstr_a(instance_idA), flags, machine );

    if (instance_idA)
    {
        if (!MultiByteToWideChar( CP_ACP, 0, instance_idA, -1, instance_idW, ARRAY_SIZE(instance_idW) ))
            return CR_INVALID_DEVICE_ID;
    }
    return CM_Locate_DevNode_ExW( node, instance_idA ? instance_idW : NULL, flags, machine );
}

/***********************************************************************
 *           CM_Locate_DevNodeW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Locate_DevNodeW( DEVINST *node, DEVINSTID_W instance_id, ULONG flags )
{
    return CM_Locate_DevNode_ExW( node, instance_id, flags, NULL );
}

/***********************************************************************
 *           CM_Locate_DevNodeA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Locate_DevNodeA( DEVINST *node, DEVINSTID_A instance_id, ULONG flags )
{
    return CM_Locate_DevNode_ExA( node, instance_id, flags, NULL );
}

static LSTATUS get_dev_parent_id( const struct device *dev, WCHAR *parent_id, DWORD buf_chars )
{
    DEVPROPTYPE type;
    struct property prop;
    DWORD size = buf_chars * sizeof(WCHAR);

    if (is_root_device( dev )) return ERROR_NOT_FOUND;

    init_property( &prop, &DEVPKEY_Device_Parent, &type, (BYTE *)parent_id, &size, TRUE );
    if (get_device_property( HKEY_LOCAL_MACHINE, dev, &prop ))
        lstrcpynW( parent_id, L"HTREE\\ROOT\\0", buf_chars );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Parent_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Parent_Ex( DEVINST *parent, DEVINST node, ULONG flags, HMACHINE machine )
{
    WCHAR parent_id[MAX_DEVICE_ID_LEN];
    struct device dev;

    TRACE( "parent %p, node %#lx, flags %#lx, machine %p\n", parent, node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!parent) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    *parent = 0;

    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (get_dev_parent_id( &dev, parent_id, ARRAY_SIZE(parent_id) )) return CR_NO_SUCH_DEVNODE;

    return CM_Locate_DevNode_ExW( parent, parent_id, CM_LOCATE_DEVNODE_PHANTOM, machine );
}

/***********************************************************************
 *           CM_Get_Parent (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Parent( DEVINST *parent, DEVINST node, ULONG flags )
{
    return CM_Get_Parent_Ex( parent, node, flags, NULL );
}

struct tree_search_ctx
{
    WCHAR target_parent[MAX_DEVICE_ID_LEN];
    WCHAR current_id[MAX_DEVICE_ID_LEN];
    BOOL seen_current;
    BOOL find_sibling;
    struct device found_dev;
    BOOL found;
};

static LSTATUS tree_search_cb( HKEY hkey, const void *object, const WCHAR *path, UINT path_len, void *context )
{
    struct tree_search_ctx *ctx = context;
    const struct device *cand = object;
    WCHAR parent_id[MAX_DEVICE_ID_LEN];

    if (!cand || !*path) return ERROR_SUCCESS;
    if (get_dev_parent_id( cand, parent_id, ARRAY_SIZE(parent_id) )) return ERROR_SUCCESS;
    if (wcsicmp( parent_id, ctx->target_parent )) return ERROR_SUCCESS;

    if (ctx->find_sibling)
    {
        if (!ctx->seen_current)
        {
            if (!wcsicmp( path, ctx->current_id ))
                ctx->seen_current = TRUE;
            return ERROR_SUCCESS;
        }
    }

    ctx->found_dev = *cand;
    ctx->found = TRUE;
    return ERROR_CANCELLED;
}

/***********************************************************************
 *             CM_Get_Child_Ex  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Child_Ex( DEVINST *child, DEVINST node, ULONG flags, HMACHINE machine )
{
    struct tree_search_ctx ctx = {{0}};
    struct device dev;

    TRACE( "child %p, node %#lx, flags %#lx, machine %p\n", child, node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!child) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    *child = 0;

    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    format_device_id( &dev, ctx.target_parent, ARRAY_SIZE(ctx.target_parent) );

    enum_devices( NULL, NULL, NULL, FALSE, tree_search_cb, &ctx );
    if (!ctx.found) return CR_NO_SUCH_DEVNODE;
    return map_error_node( devnodes_intern( &ctx.found_dev, child ) );
}

/***********************************************************************
 *             CM_Get_Child  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Child( DEVINST *child, DEVINST node, ULONG flags )
{
    return CM_Get_Child_Ex( child, node, flags, NULL );
}

/***********************************************************************
 *             CM_Get_Sibling_Ex  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Sibling_Ex( DEVINST *sibling, DEVINST node, ULONG flags, HMACHINE machine )
{
    struct tree_search_ctx ctx = {{0}};
    struct device dev;

    TRACE( "sibling %p, node %#lx, flags %#lx, machine %p\n", sibling, node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!sibling) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    *sibling = 0;

    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (get_dev_parent_id( &dev, ctx.target_parent, ARRAY_SIZE(ctx.target_parent) )) return CR_NO_SUCH_DEVNODE;
    format_device_id( &dev, ctx.current_id, ARRAY_SIZE(ctx.current_id) );
    ctx.find_sibling = TRUE;

    enum_devices( NULL, NULL, NULL, FALSE, tree_search_cb, &ctx );
    if (!ctx.found) return CR_NO_SUCH_DEVNODE;
    return map_error_node( devnodes_intern( &ctx.found_dev, sibling ) );
}

/***********************************************************************
 *             CM_Get_Sibling  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Sibling( DEVINST *sibling, DEVINST node, ULONG flags )
{
    return CM_Get_Sibling_Ex( sibling, node, flags, NULL );
}

/***********************************************************************
 *             CM_Get_Depth_Ex  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Depth_Ex( ULONG *depth, DEVINST node, ULONG flags, HMACHINE machine )
{
    struct device dev;
    DEVINST cur = node, parent;
    ULONG count = 0;

    TRACE( "depth %p, node %#lx, flags %#lx, machine %p\n", depth, node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!depth) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    *depth = 0;

    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    while (count < 64 && CM_Get_Parent_Ex( &parent, cur, 0, machine ) == CR_SUCCESS)
    {
        if (parent == cur) break;
        cur = parent;
        count++;
    }
    *depth = count;
    return CR_SUCCESS;
}

/***********************************************************************
 *             CM_Get_Depth  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Depth( ULONG *depth, DEVINST node, ULONG flags )
{
    return CM_Get_Depth_Ex( depth, node, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_ID_Size_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_Size_Ex( ULONG *len, DEVINST node, ULONG flags, HMACHINE machine )
{
    struct device dev;

    TRACE( "len %p, node %#lx, flags %#lx, machine %p\n", len, node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    *len = 0;

    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    *len = wcslen( dev.enumerator );
    if (*dev.device) *len += 1 + wcslen( dev.device );
    if (*dev.instance) *len += 1 + wcslen( dev.instance );

    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Device_ID_Size (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_Size( ULONG *len, DEVINST node, ULONG flags )
{
    return CM_Get_Device_ID_Size_Ex( len, node, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_ID_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_ExW( DEVINST node, WCHAR *buffer, ULONG len, ULONG flags, HMACHINE machine )
{
    WCHAR path[MAX_PATH];
    struct device dev;
    ULONG path_len;

    TRACE( "node %#lx, buffer %p, len %lu, flags %#lx, machine %p\n", node, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!buffer || !len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    path_len = format_device_id( &dev, path, ARRAY_SIZE(path) );
    wcsupr( path );

    if (path_len > len)
    {
        if (len > 1) memcpy( buffer, path, (len - 1) * sizeof(WCHAR) );
        buffer[len - 1] = 0;
        return CR_BUFFER_SMALL;
    }

    memcpy( buffer, path, path_len * sizeof(WCHAR) );
    if (path_len < len) buffer[path_len] = 0;

    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Device_ID_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_ID_ExA( DEVINST node, char *bufferA, ULONG len, ULONG flags, HMACHINE machine )
{
    WCHAR pathW[MAX_PATH];
    struct device dev;
    int req_bytes;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!bufferA || !len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    format_device_id( &dev, pathW, ARRAY_SIZE(pathW) );
    wcsupr( pathW );

    req_bytes = WideCharToMultiByte( CP_ACP, 0, pathW, -1, NULL, 0, NULL, NULL );
    if (req_bytes <= 0) return CR_FAILURE;
    if ((ULONG)req_bytes > len) return CR_BUFFER_SMALL;
    WideCharToMultiByte( CP_ACP, 0, pathW, -1, bufferA, len, NULL, NULL );

    return CR_SUCCESS;
}

/***********************************************************************
 *           CM_Get_Device_IDW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_IDW( DEVINST node, WCHAR *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Device_ID_ExW( node, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_Device_IDA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Device_IDA( DEVINST node, char *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Device_ID_ExA( node, buffer, len, flags, NULL );
}

static LSTATUS allocate_driver_key( HKEY dev_key, WCHAR *driver_out, DWORD driver_chars )
{
    WCHAR class_guid[39] = L"{00000000-0000-0000-0000-000000000000}";
    DWORD disp = 0;
    WCHAR candidate[64];
    HKEY drv_key;
    UINT idx;
    LSTATUS err;

    if (query_reg_string_buf( dev_key, L"ClassGUID", class_guid, ARRAY_SIZE(class_guid) ))
        wcscpy( class_guid, L"{00000000-0000-0000-0000-000000000000}" );
    wcsupr( class_guid );

    for (idx = 0; idx < 10000; idx++)
    {
        WCHAR full_path[MAX_PATH];
        swprintf( candidate, ARRAY_SIZE(candidate), L"%s\\%04u", class_guid, idx );
        swprintf( full_path, ARRAY_SIZE(full_path), L"%s%s", control_classW, candidate );
        err = RegCreateKeyExW( HKEY_LOCAL_MACHINE, full_path, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &drv_key, &disp );
        if (err) return err;
        RegCloseKey( drv_key );
        if (disp == REG_CREATED_NEW_KEY)
        {
            RegSetValueExW( dev_key, L"Driver", 0, REG_SZ, (const BYTE *)candidate, (wcslen( candidate ) + 1) * sizeof(WCHAR) );
            lstrcpynW( driver_out, candidate, driver_chars );
            return ERROR_SUCCESS;
        }
    }
    return ERROR_NO_MORE_ITEMS;
}

/***********************************************************************
 *           CM_Open_DevNode_Key_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_DevNode_Key_Ex( DEVINST node, REGSAM access, ULONG profile, REGDISPOSITION disposition, HKEY *hkey, ULONG flags, HMACHINE machine )
{
    BOOL open;
    HKEY root = HKEY_LOCAL_MACHINE, dev_key;
    WCHAR path[MAX_PATH * 2];
    struct device dev;
    LSTATUS err;

    TRACE( "node %#lx, access %#lx, profile %lu, disposition %#lx, hkey %p, flags %#lx, machine %p\n",
           node, access, profile, disposition, hkey, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!hkey) return CR_INVALID_POINTER;
    *hkey = NULL;
    if (!node) return CR_INVALID_DEVNODE;
    if ((flags & ~0x301) || (flags & (CM_REGISTRY_USER | CM_REGISTRY_CONFIG)) == (CM_REGISTRY_USER | CM_REGISTRY_CONFIG))
        return CR_INVALID_FLAG;
    if (disposition & ~1) return CR_INVALID_DATA;
    if ((flags & CM_REGISTRY_CONFIG) && profile > 9999) return CR_INVALID_DATA;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    open = (disposition == RegDisposition_OpenExisting);

    if (flags & CM_REGISTRY_CONFIG)
    {
        ULONG prof = profile ? profile : get_current_hw_profile();

        if (flags & CM_REGISTRY_SOFTWARE)
        {
            WCHAR driver[MAX_PATH];

            if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE | (open ? 0 : KEY_SET_VALUE), TRUE, &dev_key )))
                return map_error( err );
            err = query_reg_string_buf( dev_key, L"Driver", driver, ARRAY_SIZE(driver) );
            if (err == ERROR_FILE_NOT_FOUND && !open)
                err = allocate_driver_key( dev_key, driver, ARRAY_SIZE(driver) );
            RegCloseKey( dev_key );
            if (err) return err == ERROR_FILE_NOT_FOUND ? CR_NO_SUCH_REGISTRY_KEY : map_error( err );

            swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%04lu\\System\\CurrentControlSet\\Control\\Class\\%s",
                      prof, driver );
        }
        else
        {
            WCHAR id[MAX_PATH];
            format_device_id( &dev, id, ARRAY_SIZE(id) );
            swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%04lu\\System\\CurrentControlSet\\Enum\\%s",
                      prof, id );
        }
        return map_error( open_key( HKEY_LOCAL_MACHINE, path, access, open, hkey ) );
    }

    if (flags & CM_REGISTRY_USER) root = HKEY_CURRENT_USER;

    if (flags & CM_REGISTRY_SOFTWARE)
    {
        WCHAR driver[MAX_PATH];

        if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE | (open ? 0 : KEY_SET_VALUE), TRUE, &dev_key )))
            return map_error( err );
        err = query_reg_string_buf( dev_key, L"Driver", driver, ARRAY_SIZE(driver) );
        if (err == ERROR_FILE_NOT_FOUND && !open)
            err = allocate_driver_key( dev_key, driver, ARRAY_SIZE(driver) );
        RegCloseKey( dev_key );
        if (err) return err == ERROR_FILE_NOT_FOUND ? CR_NO_SUCH_REGISTRY_KEY : map_error( err );

        return map_error( open_class_key( root, driver, access, open, hkey ) );
    }

    if (root != HKEY_LOCAL_MACHINE)
        return map_error( open_device_key( root, &dev, access, open, hkey ) );

    if ((err = open_device_key( root, &dev, KEY_QUERY_VALUE | (open ? 0 : KEY_CREATE_SUB_KEY), TRUE, &dev_key )))
        return map_error( err );
    err = open_key( dev_key, L"Device Parameters", access, open, hkey );
    RegCloseKey( dev_key );

    return map_error( err );
}

/***********************************************************************
 *           CM_Open_DevNode_Key (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Open_DevNode_Key( DEVINST node, REGSAM access, ULONG profile, REGDISPOSITION disposition, HKEY *hkey, ULONG flags )
{
    return CM_Open_DevNode_Key_Ex( node, access, profile, disposition, hkey, flags, NULL );
}

/***********************************************************************
 *           CM_Delete_DevNode_Key_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_DevNode_Key_Ex( DEVNODE node, ULONG profile, ULONG flags, HMACHINE machine )
{
    struct device dev;
    WCHAR id[MAX_PATH], driver[MAX_PATH], path[MAX_PATH * 2];
    HKEY dev_key;
    LSTATUS err;

    TRACE( "node %#lx, profile %lu, flags %#lx, machine %p\n", node, profile, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if ((flags & ~0x301) || (flags & (CM_REGISTRY_USER | CM_REGISTRY_CONFIG)) == (CM_REGISTRY_USER | CM_REGISTRY_CONFIG))
        return CR_INVALID_FLAG;
    if ((flags & CM_REGISTRY_CONFIG) && profile > 9999 && profile != 0xffffffff)
        return CR_INVALID_DATA;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    format_device_id( &dev, id, ARRAY_SIZE(id) );

    if (flags & CM_REGISTRY_SOFTWARE)
    {
        if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_ALL_ACCESS, TRUE, &dev_key )))
            return map_error( err );
        err = query_reg_string_buf( dev_key, L"Driver", driver, ARRAY_SIZE(driver) );
        if (!err && !(flags & (CM_REGISTRY_USER | CM_REGISTRY_CONFIG)))
            RegDeleteValueW( dev_key, L"Driver" );
        RegCloseKey( dev_key );
        if (err) return CR_NO_SUCH_REGISTRY_KEY;
    }

    if (flags & CM_REGISTRY_CONFIG)
    {
        if (profile == 0xffffffff)
        {
            HKEY hp_root;
            WCHAR prof_name[32];
            UINT i;
            if (RegOpenKeyExW( HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Hardware Profiles",
                               0, KEY_ENUMERATE_SUB_KEYS, &hp_root ))
                return CR_NO_SUCH_REGISTRY_KEY;
            for (i = 0; !RegEnumKeyW( hp_root, i, prof_name, ARRAY_SIZE(prof_name) ); i++)
            {
                if (!wcsicmp( prof_name, L"Current" )) continue;
                if (flags & CM_REGISTRY_SOFTWARE)
                    swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%s\\System\\CurrentControlSet\\Control\\Class\\%s", prof_name, driver );
                else
                    swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%s\\System\\CurrentControlSet\\Enum\\%s", prof_name, id );
                RegDeleteTreeW( HKEY_LOCAL_MACHINE, path );
            }
            RegCloseKey( hp_root );
            return CR_SUCCESS;
        }
        else
        {
            ULONG prof = profile ? profile : get_current_hw_profile();
            if (flags & CM_REGISTRY_SOFTWARE)
                swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%04lu\\System\\CurrentControlSet\\Control\\Class\\%s", prof, driver );
            else
                swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%04lu\\System\\CurrentControlSet\\Enum\\%s", prof, id );
            err = RegDeleteTreeW( HKEY_LOCAL_MACHINE, path );
            return map_error( err );
        }
    }

    if (flags & CM_REGISTRY_USER)
    {
        if (flags & CM_REGISTRY_SOFTWARE)
            swprintf( path, ARRAY_SIZE(path), L"%s%s", control_classW, driver );
        else
            swprintf( path, ARRAY_SIZE(path), L"%s%s", enum_rootW, id );
        err = RegDeleteTreeW( HKEY_CURRENT_USER, path );
        return map_error( err );
    }

    if (flags & CM_REGISTRY_SOFTWARE)
    {
        swprintf( path, ARRAY_SIZE(path), L"%s%s", control_classW, driver );
        err = RegDeleteTreeW( HKEY_LOCAL_MACHINE, path );
        return map_error( err );
    }

    swprintf( path, ARRAY_SIZE(path), L"%s%s\\Device Parameters", enum_rootW, id );
    err = RegDeleteTreeW( HKEY_LOCAL_MACHINE, path );
    return map_error( err );
}

/***********************************************************************
 *           CM_Delete_DevNode_Key (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Delete_DevNode_Key( DEVNODE node, ULONG profile, ULONG flags )
{
    return CM_Delete_DevNode_Key_Ex( node, profile, flags, NULL );
}

/***********************************************************************
 *           CM_Get_DevNode_Registry_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Registry_Property_ExW( DEVINST node, ULONG property, ULONG *type, void *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    struct property prop;
    struct device dev;
    LSTATUS err;

    TRACE( "node %#lx, property %#lx, type %p, buffer %p, len %p, flags %#lx, machine %p\n", node, property, type, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if ((err = init_registry_property( &prop, &DEVPKEY_Device_DeviceDesc, property, type, buffer, len, FALSE ))) return map_error( err );
    if (flags) return CR_INVALID_FLAG;
    if (property < CM_DRP_MIN || property > CM_DRP_MAX) return CR_INVALID_PROPERTY;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    return map_error( get_device_property( HKEY_LOCAL_MACHINE, &dev, &prop ) );
}

/***********************************************************************
 *           CM_Get_DevNode_Registry_Property_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Registry_Property_ExA( DEVINST node, ULONG property, ULONG *type, void *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    struct property prop;
    struct device dev;
    LSTATUS err;

    TRACE( "node %#lx, property %#lx, type %p, buffer %p, len %p, flags %#lx, machine %p\n", node, property, type, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if ((err = init_registry_property( &prop, &DEVPKEY_Device_DeviceDesc, property, type, buffer, len, TRUE ))) return map_error( err );
    if (flags) return CR_INVALID_FLAG;
    if (property < CM_DRP_MIN || property > CM_DRP_MAX) return CR_INVALID_PROPERTY;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    return map_error( get_device_property( HKEY_LOCAL_MACHINE, &dev, &prop ) );
}

/***********************************************************************
 *           CM_Get_DevNode_Registry_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Registry_PropertyW( DEVINST node, ULONG property, ULONG *type, void *buffer, ULONG *len, ULONG flags )
{
    return CM_Get_DevNode_Registry_Property_ExW( node, property, type, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_DevNode_Registry_PropertyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Registry_PropertyA( DEVINST node, ULONG property, ULONG *type, void *buffer, ULONG *len, ULONG flags )
{
    return CM_Get_DevNode_Registry_Property_ExA( node, property, type, buffer, len, flags, NULL );
}

static const struct property_desc *find_drp_desc( ULONG property )
{
    UINT i;
    DWORD target_pid = property + 1;

    for (i = 0; i < ARRAY_SIZE(device_properties); i++)
    {
        const struct property_desc *desc = device_properties + i;
        if (memcmp( &desc->key->fmtid, &DEVPKEY_Device_DeviceDesc.fmtid, sizeof(GUID) ))
            break;
        if (desc->key->pid == target_pid) return desc;
    }
    return NULL;
}

static void sync_class_name_for_guid( HKEY dev_key, const WCHAR *guid_str )
{
    WCHAR class_name[MAX_CLASS_NAME_LEN];
    DWORD len = sizeof(class_name);
    HKEY class_key;

    if (!open_class_key( HKEY_LOCAL_MACHINE, guid_str, KEY_QUERY_VALUE, TRUE, &class_key ))
    {
        if (!RegQueryValueExW( class_key, L"Class", NULL, NULL, (BYTE *)class_name, &len ))
            RegSetValueExW( dev_key, L"Class", 0, REG_SZ, (const BYTE *)class_name, len );
        RegCloseKey( class_key );
    }
}

/***********************************************************************
 *           CM_Set_DevNode_Registry_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_Registry_Property_ExW( DEVINST node, ULONG property, const void *buffer, ULONG len, ULONG flags, HMACHINE machine )
{
    const struct property_desc *desc;
    struct device dev;
    DWORD reg_type;
    HKEY dev_key;
    LSTATUS err;

    TRACE( "node %#lx, property %#lx, buffer %p, len %lu, flags %#lx, machine %p\n", node, property, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!buffer && len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (property < CM_DRP_MIN || property > CM_DRP_MAX) return CR_INVALID_PROPERTY;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (!(desc = find_drp_desc( property ))) return CR_INVALID_PROPERTY;

    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_SET_VALUE | KEY_CREATE_SUB_KEY, TRUE, &dev_key )))
        return map_error_node( err );

    if (property == CM_DRP_SECURITY_SDS)
    {
        err = set_security_sds_value( dev_key, L"Security", buffer, len );
        RegCloseKey( dev_key );
        return map_error( err );
    }

    reg_type = devprop_type_to_reg_type( desc->key, desc->type );
    if (reg_type == REG_DWORD && len && len != sizeof(DWORD))
    {
        RegCloseKey( dev_key );
        return CR_INVALID_DATA;
    }

    if (desc->name)
    {
        err = set_reg_sz_normalized( dev_key, desc->name, reg_type, buffer, len );
        if (!err && property == CM_DRP_CLASSGUID && len && buffer)
        {
            WCHAR gbuf[39] = {0};
            memcpy( gbuf, buffer, min( len, (ULONG)(sizeof(gbuf) - sizeof(WCHAR)) ) );
            sync_class_name_for_guid( dev_key, gbuf );
        }
    }
    else
    {
        err = set_property_value( dev_key, L"Properties\\", desc->key, len ? desc->type : DEVPROP_TYPE_EMPTY, buffer, len );
    }

    RegCloseKey( dev_key );
    return map_error( err );
}

/***********************************************************************
 *           CM_Set_DevNode_Registry_Property_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_Registry_Property_ExA( DEVINST node, ULONG property, const void *buffer, ULONG len, ULONG flags, HMACHINE machine )
{
    const struct property_desc *desc;
    DWORD reg_type;
    WCHAR *wbuf = NULL;
    ULONG wlen = 0;
    CONFIGRET ret;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!buffer && len) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (property < CM_DRP_MIN || property > CM_DRP_MAX) return CR_INVALID_PROPERTY;
    if (!(desc = find_drp_desc( property ))) return CR_INVALID_PROPERTY;

    reg_type = devprop_type_to_reg_type( desc->key, desc->type );
    if ((reg_type == REG_SZ || reg_type == REG_MULTI_SZ) && len)
    {
        LSTATUS err = convert_ansi_buffer_to_wide( buffer, len, reg_type, &wbuf, &wlen );
        if (err) return map_error( err );
        ret = CM_Set_DevNode_Registry_Property_ExW( node, property, wbuf, wlen, flags, machine );
        free( wbuf );
        return ret;
    }

    return CM_Set_DevNode_Registry_Property_ExW( node, property, buffer, len, flags, machine );
}

/***********************************************************************
 *           CM_Set_DevNode_Registry_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_Registry_PropertyW( DEVINST node, ULONG property, const void *buffer, ULONG len, ULONG flags )
{
    return CM_Set_DevNode_Registry_Property_ExW( node, property, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Set_DevNode_Registry_PropertyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_Registry_PropertyA( DEVINST node, ULONG property, const void *buffer, ULONG len, ULONG flags )
{
    return CM_Set_DevNode_Registry_Property_ExA( node, property, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_DevNode_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Property_ExW( DEVINST node, const DEVPROPKEY *key, DEVPROPTYPE *type, BYTE *buffer, ULONG *size, ULONG flags, HMACHINE machine )
{
    struct property prop;
    struct device dev;
    LSTATUS err;

    TRACE( "node %#lx, key %s, type %p, buffer %p, size %p, flags %#lx, machine %p\n", node, debugstr_DEVPROPKEY(key), type, buffer, size, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags & 0x7fffffff) return CR_INVALID_FLAG;
    if (!node) return CR_INVALID_DEVNODE;
    if (!type || !size || (!buffer && *size)) return CR_INVALID_POINTER;
    if (!key) return CR_FAILURE;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if ((err = init_property( &prop, key, type, buffer, size, TRUE ))) return map_error( err );
    if (flags & 0x80000000) prop.flags |= PROP_FLAG_RAW;

    return map_error( get_device_property( HKEY_LOCAL_MACHINE, &dev, &prop ) );
}

/***********************************************************************
 *           CM_Get_DevNode_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_PropertyW( DEVINST node, const DEVPROPKEY *key, DEVPROPTYPE *type, BYTE *buffer, ULONG *size, ULONG flags )
{
    return CM_Get_DevNode_Property_ExW( node, key, type, buffer, size, flags, NULL );
}

/***********************************************************************
 *           CM_Set_DevNode_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_Property_ExW( DEVINST node, const DEVPROPKEY *key, DEVPROPTYPE type,
                                              const BYTE *buffer, ULONG size, ULONG flags, HMACHINE machine )
{
    struct device dev;
    HKEY dev_key;
    LSTATUS err;
    UINT i;

    TRACE( "node %#lx, key %s, type %#lx, buffer %p, size %lu, flags %#lx, machine %p\n",
           node, debugstr_DEVPROPKEY(key), type, buffer, size, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags & 0x7fffffff) return CR_INVALID_FLAG;
    if (!node) return CR_INVALID_DEVNODE;
    if (!buffer && size) return CR_INVALID_POINTER;
    if (!key) return CR_FAILURE;
    if (type == DEVPROP_TYPE_EMPTY && (buffer || size)) return CR_INVALID_DATA;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_SET_VALUE | KEY_CREATE_SUB_KEY | KEY_QUERY_VALUE, TRUE, &dev_key )))
        return map_error_node( err );

    if (!memcmp( key, &DEVPKEY_Device_SecuritySDS, sizeof(*key) ))
    {
        err = set_security_sds_value( dev_key, L"Security", (const WCHAR *)buffer, type == DEVPROP_TYPE_EMPTY ? 0 : size );
        RegCloseKey( dev_key );
        return map_error( err );
    }

    for (i = 0; i < ARRAY_SIZE(device_properties); i++)
    {
        const struct property_desc *desc = device_properties + i;
        if (memcmp( desc->key, key, sizeof(*key) )) continue;

        if (desc->in_props_subkey && desc->name)
        {
            WCHAR driver[MAX_PATH];
            HKEY drv_key;
            if (!query_reg_string_buf( dev_key, L"Driver", driver, ARRAY_SIZE(driver) ) &&
                !open_class_key( HKEY_LOCAL_MACHINE, driver, KEY_SET_VALUE, TRUE, &drv_key ))
            {
                if (type == DEVPROP_TYPE_EMPTY)
                {
                    err = RegDeleteValueW( drv_key, desc->name );
                    if (err == ERROR_FILE_NOT_FOUND) err = ERROR_SUCCESS;
                }
                else
                    err = set_reg_sz_normalized( drv_key, desc->name, devprop_type_to_reg_type( key, desc->type ), buffer, size );
                RegCloseKey( drv_key );
                RegCloseKey( dev_key );
                return map_error( err );
            }
            break;
        }

        if (desc->name)
        {
            if (type == DEVPROP_TYPE_EMPTY)
            {
                err = RegDeleteValueW( dev_key, desc->name );
                if (err == ERROR_FILE_NOT_FOUND) err = ERROR_SUCCESS;
                set_property_value( dev_key, L"Properties\\", key, DEVPROP_TYPE_EMPTY, NULL, 0 );
            }
            else if (desc->type == DEVPROP_TYPE_GUID &&
                     (!memcmp( key, &DEVPKEY_Device_ClassGuid, sizeof(*key) ) ||
                      !memcmp( key, &DEVPKEY_Device_BaseContainerId, sizeof(*key) ) ||
                      !memcmp( key, &DEVPKEY_Device_ContainerId, sizeof(*key) )))
            {
                WCHAR gbuf[39];
                if (size != sizeof(GUID)) { RegCloseKey( dev_key ); return CR_INVALID_DATA; }
                guid_string( (const GUID *)buffer, gbuf, ARRAY_SIZE(gbuf) );
                err = RegSetValueExW( dev_key, desc->name, 0, REG_SZ, (const BYTE *)gbuf, sizeof(gbuf) );
                if (!err && !memcmp( key, &DEVPKEY_Device_ClassGuid, sizeof(*key) ))
                    sync_class_name_for_guid( dev_key, gbuf );
            }
            else if (desc->type == DEVPROP_TYPE_BOOLEAN && size == 1)
            {
                DWORD dw = buffer[0] ? 1 : 0;
                err = RegSetValueExW( dev_key, desc->name, 0, REG_DWORD, (const BYTE *)&dw, sizeof(dw) );
            }
            else
            {
                err = set_reg_sz_normalized( dev_key, desc->name, devprop_type_to_reg_type( key, desc->type ), buffer, size );
            }
            RegCloseKey( dev_key );
            return map_error( err );
        }
        break;
    }

    err = set_property_value( dev_key, L"Properties\\", key, type, buffer, size );
    RegCloseKey( dev_key );
    return map_error( err );
}

/***********************************************************************
 *           CM_Set_DevNode_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_PropertyW( DEVINST node, const DEVPROPKEY *key, DEVPROPTYPE type,
                                           const BYTE *buffer, ULONG size, ULONG flags )
{
    return CM_Set_DevNode_Property_ExW( node, key, type, buffer, size, flags, NULL );
}

/***********************************************************************
 *           CM_Get_DevNode_Custom_Property_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Custom_Property_ExW( DEVINST node, const WCHAR *name, ULONG *type,
                                                     void *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    HKEY hw_key;
    LSTATUS err;
    DWORD reg_type = 0, req = 0;

    TRACE( "node %#lx, name %s, type %p, buffer %p, len %p, flags %#lx, machine %p\n",
           node, debugstr_w(name), type, buffer, len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!name || !len || (!buffer && *len)) return CR_INVALID_POINTER;
    if (flags & ~CM_CUSTOMDEVPROP_BITS) return CR_INVALID_FLAG;

    {
        CONFIGRET cr = CM_Open_DevNode_Key_Ex( node, KEY_QUERY_VALUE, 0, RegDisposition_OpenExisting,
                                               &hw_key, CM_REGISTRY_HARDWARE, machine );
        if (cr)
        {
            if (cr == CR_NO_SUCH_REGISTRY_KEY) { *len = 0; return CR_NO_SUCH_VALUE; }
            return cr;
        }
    }

    req = *len;
    err = RegQueryValueExW( hw_key, name, NULL, &reg_type, buffer, &req );
    RegCloseKey( hw_key );

    if (err == ERROR_FILE_NOT_FOUND)
    {
        *len = 0;
        return CR_NO_SUCH_VALUE;
    }
    if (!err && !buffer) err = ERROR_MORE_DATA;
    if ((!err || err == ERROR_MORE_DATA) && type) *type = reg_type;
    *len = req;
    return map_error( err );
}

/***********************************************************************
 *           CM_Get_DevNode_Custom_Property_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Custom_Property_ExA( DEVINST node, const char *nameA, ULONG *type,
                                                     void *buffer, ULONG *len, ULONG flags, HMACHINE machine )
{
    WCHAR nameW[MAX_PATH];
    DWORD reg_type = 0, wsize = 0;
    BYTE *wbuf = NULL;
    CONFIGRET cr;

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!nameA || !len || (!buffer && *len)) return CR_INVALID_POINTER;
    if (flags & ~CM_CUSTOMDEVPROP_BITS) return CR_INVALID_FLAG;

    if (!MultiByteToWideChar( CP_ACP, 0, nameA, -1, nameW, ARRAY_SIZE(nameW) ))
        return CR_INVALID_DATA;
    cr = CM_Get_DevNode_Custom_Property_ExW( node, nameW, &reg_type, NULL, &wsize, flags, machine );
    if (cr != CR_BUFFER_SMALL && cr != CR_SUCCESS) return cr;

    if (reg_type != REG_SZ && reg_type != REG_EXPAND_SZ && reg_type != REG_MULTI_SZ)
        return CM_Get_DevNode_Custom_Property_ExW( node, nameW, type, buffer, len, flags, machine );

    if (!wsize)
    {
        if (type) *type = reg_type;
        *len = 0;
        return buffer ? CR_SUCCESS : CR_BUFFER_SMALL;
    }
    if (wsize > 0x7fffffff) return CR_OUT_OF_MEMORY;
    if (!(wbuf = calloc( 1, wsize + sizeof(WCHAR) ))) return CR_OUT_OF_MEMORY;
    cr = CM_Get_DevNode_Custom_Property_ExW( node, nameW, &reg_type, wbuf, &wsize, flags, machine );
    if (!cr)
    {
        int req = WideCharToMultiByte( CP_ACP, 0, (const WCHAR *)wbuf, wsize / sizeof(WCHAR), NULL, 0, NULL, NULL );
        if (type) *type = reg_type;
        if (!buffer || *len < (ULONG)req)
        {
            *len = req;
            cr = CR_BUFFER_SMALL;
        }
        else
        {
            WideCharToMultiByte( CP_ACP, 0, (const WCHAR *)wbuf, wsize / sizeof(WCHAR), buffer, *len, NULL, NULL );
            *len = req;
            cr = CR_SUCCESS;
        }
    }
    free( wbuf );
    return cr;
}

/***********************************************************************
 *           CM_Get_DevNode_Custom_PropertyW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Custom_PropertyW( DEVINST node, const WCHAR *name, ULONG *type, void *buffer, ULONG *len, ULONG flags )
{
    return CM_Get_DevNode_Custom_Property_ExW( node, name, type, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_DevNode_Custom_PropertyA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Custom_PropertyA( DEVINST node, const char *name, ULONG *type, void *buffer, ULONG *len, ULONG flags )
{
    return CM_Get_DevNode_Custom_Property_ExA( node, name, type, buffer, len, flags, NULL );
}

/***********************************************************************
 *           CM_Get_DevNode_Property_Keys_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Property_Keys_Ex( DEVINST node, DEVPROPKEY *keys, ULONG *count, ULONG flags, HMACHINE machine )
{
    struct device dev;
    LSTATUS err;

    TRACE( "node %#lx, keys %p, count %p, flags %#lx, machine %p\n", node, keys, count, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (!count) return CR_INVALID_POINTER;
    if (*count && !keys) return CR_INVALID_POINTER;
    if (!node || devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    err = get_device_property_keys( HKEY_LOCAL_MACHINE, &dev, keys, count );
    if (err && err != ERROR_MORE_DATA) *count = 0;
    if (err == ERROR_FILE_NOT_FOUND) return CR_NO_SUCH_DEVNODE;
    return map_error( err );
}

/***********************************************************************
 *           CM_Get_DevNode_Property_Keys (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Property_Keys( DEVINST node, DEVPROPKEY *keys, ULONG *count, ULONG flags )
{
    return CM_Get_DevNode_Property_Keys_Ex( node, keys, count, flags, NULL );
}

/***********************************************************************
 *              CM_Create_DevNode_ExW  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Create_DevNode_ExW( DEVINST *node, DEVINSTID_W instance_id, DEVINST parent, ULONG flags, HMACHINE machine )
{
    WCHAR generated_id[MAX_DEVICE_ID_LEN], parent_id[MAX_DEVICE_ID_LEN];
    struct device dev, parent_dev;
    HKEY dev_key;
    LSTATUS err;

    TRACE( "node %p, instance_id %s, parent %#lx, flags %#lx, machine %p\n",
           node, debugstr_w(instance_id), parent, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_POINTER;
    *node = 0;
    if (!parent) return CR_INVALID_DEVNODE;
    if (!instance_id) return CR_INVALID_POINTER;
    if ((flags & ~CM_CREATE_DEVNODE_BITS) || (flags & CM_CREATE_DEVNODE_NO_WAIT_INSTALL))
        return CR_INVALID_FLAG;
    if (!*instance_id || wcslen( instance_id ) >= MAX_DEVICE_ID_LEN)
        return CR_INVALID_DEVICE_ID;
    if (devnode_get_device( parent, &parent_dev ))
        return CR_INVALID_DEVNODE;

    format_device_id( &parent_dev, parent_id, ARRAY_SIZE(parent_id) );
    wcsupr( parent_id );

    if (flags & CM_CREATE_DEVNODE_GENERATE_ID)
    {
        WCHAR clean_id[MAX_DEVICE_ID_LEN];
        UINT idx;

        if (wcschr( instance_id, '\\' )) return CR_INVALID_DEVICE_ID;
        lstrcpynW( clean_id, instance_id, ARRAY_SIZE(clean_id) );
        wcsupr( clean_id );

        for (idx = 0; idx < 10000; idx++)
        {
            HKEY test_key;
            swprintf( generated_id, ARRAY_SIZE(generated_id), L"ROOT\\%s\\%04u", clean_id, idx );
            if (init_device( &dev, generated_id )) return CR_INVALID_DEVICE_ID;
            if (open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE, TRUE, &test_key ) == ERROR_FILE_NOT_FOUND)
                break;
            RegCloseKey( test_key );
        }
        if (idx >= 10000) return CR_FAILURE;
    }
    else
    {
        if (init_device( &dev, instance_id )) return CR_INVALID_DEVICE_ID;
        wcsupr( dev.enumerator );
        wcsupr( dev.device );
        wcsupr( dev.instance );
    }

    if (!open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_ALL_ACCESS, TRUE, &dev_key ))
    {
        if (!(flags & CM_CREATE_DEVNODE_PHANTOM) && device_is_phantom( dev_key ))
        {
            /* Promote existing phantom to registered */
            RegDeleteValueW( dev_key, L"Phantom" );
            set_property_value( dev_key, L"Properties\\", &DEVPKEY_Device_Parent, DEVPROP_TYPE_STRING,
                                (const BYTE *)parent_id, (wcslen( parent_id ) + 1) * sizeof(WCHAR) );
            RegCloseKey( dev_key );
            return map_error_node( devnodes_intern( &dev, node ) );
        }
        RegCloseKey( dev_key );
        return CR_ALREADY_SUCH_DEVNODE;
    }

    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_ALL_ACCESS, FALSE, &dev_key )))
        return map_error( err );

    if (flags & CM_CREATE_DEVNODE_PHANTOM)
    {
        DWORD phantom = 1;
        RegSetValueExW( dev_key, L"Phantom", 0, REG_DWORD, (const BYTE *)&phantom, sizeof(phantom) );
    }

    set_property_value( dev_key, L"Properties\\", &DEVPKEY_Device_Parent, DEVPROP_TYPE_STRING,
                        (const BYTE *)parent_id, (wcslen( parent_id ) + 1) * sizeof(WCHAR) );
    RegCloseKey( dev_key );

    return map_error_node( devnodes_intern( &dev, node ) );
}

/***********************************************************************
 *              CM_Create_DevNode_ExA  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Create_DevNode_ExA( DEVINST *node, DEVINSTID_A instance_idA, DEVINST parent, ULONG flags, HMACHINE machine )
{
    WCHAR instance_idW[MAX_DEVICE_ID_LEN];

    if (instance_idA)
    {
        if (!MultiByteToWideChar( CP_ACP, 0, instance_idA, -1, instance_idW, ARRAY_SIZE(instance_idW) ))
            return CR_INVALID_DEVICE_ID;
    }
    return CM_Create_DevNode_ExW( node, instance_idA ? instance_idW : NULL, parent, flags, machine );
}

/***********************************************************************
 *              CM_Create_DevNodeW  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Create_DevNodeW( DEVINST *node, DEVINSTID_W instance_id, DEVINST parent, ULONG flags )
{
    return CM_Create_DevNode_ExW( node, instance_id, parent, flags, NULL );
}

/***********************************************************************
 *              CM_Create_DevNodeA  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Create_DevNodeA( DEVINST *node, DEVINSTID_A instance_id, DEVINST parent, ULONG flags )
{
    return CM_Create_DevNode_ExA( node, instance_id, parent, flags, NULL );
}

/***********************************************************************
 *              CM_Uninstall_DevNode_Ex  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Uninstall_DevNode_Ex( DEVNODE node, ULONG flags, HMACHINE machine )
{
    struct device dev;
    WCHAR path[MAX_PATH * 2];
    HKEY root;

    TRACE( "node %#lx, flags %#lx, machine %p\n", node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (flags) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (is_root_device( &dev )) return CR_NOT_DISABLEABLE;

    root = cache_root_key( HKEY_LOCAL_MACHINE, enum_rootW, NULL );
    if (root == (HKEY)-1) return CR_NO_SUCH_DEVNODE;

    format_device_id( &dev, path, ARRAY_SIZE(path) );
    RegDeleteTreeW( root, path );

    /* Clean up empty parent device/enumerator keys if empty */
    swprintf( path, ARRAY_SIZE(path), L"%s\\%s", dev.enumerator, dev.device );
    RegDeleteKeyW( root, path );
    RegDeleteKeyW( root, dev.enumerator );

    return CR_SUCCESS;
}

/***********************************************************************
 *              CM_Uninstall_DevNode  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Uninstall_DevNode( DEVNODE node, ULONG flags )
{
    return CM_Uninstall_DevNode_Ex( node, flags, NULL );
}

/***********************************************************************
 *              CM_Add_ID_ExW  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Add_ID_ExW( DEVINST node, WCHAR *id, ULONG flags, HMACHINE machine )
{
    const WCHAR *val_name;
    struct device dev;
    HKEY dev_key;
    DWORD existing_size = 0, new_size;
    WCHAR *existing = NULL, *merged, *p;
    size_t id_len;
    LSTATUS err;

    TRACE( "node %#lx, id %s, flags %#lx, machine %p\n", node, debugstr_w(id), flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!id) return CR_INVALID_POINTER;
    if (!*id) return CR_INVALID_DATA;
    if (flags & ~CM_ADD_ID_BITS) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    val_name = (flags & CM_ADD_ID_COMPATIBLE) ? L"CompatibleIDs" : L"HardwareId";
    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE | KEY_SET_VALUE, TRUE, &dev_key )))
        return map_error_node( err );

    err = RegQueryValueExW( dev_key, val_name, NULL, NULL, NULL, &existing_size );
    if (!err && existing_size >= sizeof(WCHAR))
    {
        DWORD buf_size = existing_size;
        if (existing_size > 0x7fffffff)
        {
            RegCloseKey( dev_key );
            return CR_OUT_OF_MEMORY;
        }
        if (!(existing = calloc( existing_size / sizeof(WCHAR) + 2, sizeof(WCHAR) )))
        {
            RegCloseKey( dev_key );
            return CR_OUT_OF_MEMORY;
        }
        if ((err = RegQueryValueExW( dev_key, val_name, NULL, NULL, (BYTE *)existing, &buf_size )))
        {
            free( existing );
            RegCloseKey( dev_key );
            return map_error( err );
        }
        for (p = existing; *p; p += wcslen( p ) + 1)
        {
            if (!wcsicmp( p, id ))
            {
                free( existing );
                RegCloseKey( dev_key );
                return CR_SUCCESS;
            }
        }
        existing_size = (DWORD)((p - existing) * sizeof(WCHAR));
    }
    else if (err && err != ERROR_FILE_NOT_FOUND)
    {
        RegCloseKey( dev_key );
        return map_error( err );
    }
    else
        existing_size = 0;

    id_len = wcslen( id );
    new_size = existing_size + (DWORD)((id_len + 2) * sizeof(WCHAR));
    if (!(merged = calloc( 1, new_size )))
    {
        free( existing );
        RegCloseKey( dev_key );
        return CR_OUT_OF_MEMORY;
    }
    if (existing && existing_size) memcpy( merged, existing, existing_size );
    memcpy( (BYTE *)merged + existing_size, id, (id_len + 1) * sizeof(WCHAR) );

    err = RegSetValueExW( dev_key, val_name, 0, REG_MULTI_SZ, (const BYTE *)merged, new_size );
    free( merged );
    free( existing );
    RegCloseKey( dev_key );
    return map_error( err );
}

/***********************************************************************
 *              CM_Add_ID_ExA  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Add_ID_ExA( DEVINST node, char *idA, ULONG flags, HMACHINE machine )
{
    WCHAR idW[MAX_DEVICE_ID_LEN];
    if (idA && !MultiByteToWideChar( CP_ACP, 0, idA, -1, idW, ARRAY_SIZE(idW) ))
        return CR_INVALID_DATA;
    return CM_Add_ID_ExW( node, idA ? idW : NULL, flags, machine );
}

/***********************************************************************
 *              CM_Add_IDW  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Add_IDW( DEVINST node, WCHAR *id, ULONG flags )
{
    return CM_Add_ID_ExW( node, id, flags, NULL );
}

/***********************************************************************
 *              CM_Add_IDA  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Add_IDA( DEVINST node, char *id, ULONG flags )
{
    return CM_Add_ID_ExA( node, id, flags, NULL );
}

/***********************************************************************
 *      CM_Get_DevNode_Status_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Status_Ex( ULONG *status, ULONG *problem, DEVINST node, ULONG flags, HMACHINE machine )
{
    struct device dev;
    HKEY dev_key;
    DWORD config_flags = 0, prob = 0, size;

    TRACE( "status %p, problem %p, node %#lx, flags %#lx, machine %p\n", status, problem, node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (!status || !problem) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;

    if (is_root_device( &dev ))
    {
        *status = DN_ROOT_ENUMERATED | DN_STARTED | DN_NO_SHOW_IN_DM | DN_NT_ENUMERATOR | DN_NT_DRIVER;
        *problem = 0;
        return CR_SUCCESS;
    }

    if (open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE, TRUE, &dev_key ))
        return CR_NO_SUCH_DEVNODE;

    if (device_is_phantom( dev_key ))
    {
        RegCloseKey( dev_key );
        return CR_NO_SUCH_DEVNODE;
    }

    size = sizeof(config_flags);
    RegQueryValueExW( dev_key, L"ConfigFlags", NULL, NULL, (BYTE *)&config_flags, &size );

    {
        struct property prop;
        DEVPROPTYPE ptype;
        DWORD psize = sizeof(prob);
        init_property( &prop, &DEVPKEY_Device_ProblemCode, &ptype, &prob, &psize, TRUE );
        if (query_property( dev_key, L"Properties\\", DEVPROP_TYPE_UINT32, &prop ))
            prob = 0;
    }
    RegCloseKey( dev_key );

    *status = DN_DRIVER_LOADED | DN_STARTED | DN_DISABLEABLE | DN_NT_ENUMERATOR | DN_NT_DRIVER;
    if (!wcsicmp( dev.enumerator, L"ROOT" )) *status |= DN_ROOT_ENUMERATED;
    *problem = 0;

    if ((config_flags & CONFIGFLAG_DISABLED) || prob)
    {
        *status &= ~DN_STARTED;
        *status |= DN_HAS_PROBLEM;
        *problem = prob ? prob : CM_PROB_DISABLED;
    }
    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Get_DevNode_Status (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_DevNode_Status( ULONG *status, ULONG *problem, DEVINST node, ULONG flags )
{
    return CM_Get_DevNode_Status_Ex( status, problem, node, flags, NULL );
}

/***********************************************************************
 *      CM_Set_DevNode_Problem_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_Problem_Ex( DEVINST node, ULONG problem, ULONG flags, HMACHINE machine )
{
    struct device dev;
    HKEY dev_key;
    LSTATUS err;

    TRACE( "node %#lx, problem %lu, flags %#lx, machine %p\n", node, problem, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (flags & ~CM_SET_DEVNODE_PROBLEM_BITS) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (is_root_device( &dev )) return CR_SUCCESS;

    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_CREATE_SUB_KEY, TRUE, &dev_key )))
        return map_error_node( err );

    if (problem && !(flags & CM_SET_DEVNODE_PROBLEM_OVERRIDE))
    {
        DWORD cur_prob = 0, psize = sizeof(cur_prob);
        DEVPROPTYPE ptype;
        struct property prop;
        init_property( &prop, &DEVPKEY_Device_ProblemCode, &ptype, &cur_prob, &psize, TRUE );
        if (!query_property( dev_key, L"Properties\\", DEVPROP_TYPE_UINT32, &prop ) && cur_prob)
        {
            RegCloseKey( dev_key );
            return CR_SUCCESS;
        }
    }

    if (problem)
        err = set_property_value( dev_key, L"Properties\\", &DEVPKEY_Device_ProblemCode,
                                  DEVPROP_TYPE_UINT32, (const BYTE *)&problem, sizeof(problem) );
    else
        err = set_property_value( dev_key, L"Properties\\", &DEVPKEY_Device_ProblemCode,
                                  DEVPROP_TYPE_EMPTY, NULL, 0 );

    RegCloseKey( dev_key );
    return map_error( err );
}

/***********************************************************************
 *      CM_Set_DevNode_Problem (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_DevNode_Problem( DEVINST node, ULONG problem, ULONG flags )
{
    return CM_Set_DevNode_Problem_Ex( node, problem, flags, NULL );
}

/***********************************************************************
 *      CM_Enable_DevNode_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enable_DevNode_Ex( DEVINST node, ULONG flags, HMACHINE machine )
{
    struct device dev;
    HKEY dev_key;
    DWORD config_flags = 0, size = sizeof(config_flags);
    LSTATUS err;

    TRACE( "node %#lx, flags %#lx, machine %p\n", node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (flags) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (is_root_device( &dev )) return CR_SUCCESS;

    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_CREATE_SUB_KEY, TRUE, &dev_key )))
        return map_error_node( err );

    if (!RegQueryValueExW( dev_key, L"ConfigFlags", NULL, NULL, (BYTE *)&config_flags, &size ))
    {
        config_flags &= ~CONFIGFLAG_DISABLED;
        RegSetValueExW( dev_key, L"ConfigFlags", 0, REG_DWORD, (const BYTE *)&config_flags, sizeof(config_flags) );
    }
    set_property_value( dev_key, L"Properties\\", &DEVPKEY_Device_ProblemCode, DEVPROP_TYPE_EMPTY, NULL, 0 );
    RegCloseKey( dev_key );
    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Enable_DevNode (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Enable_DevNode( DEVINST node, ULONG flags )
{
    return CM_Enable_DevNode_Ex( node, flags, NULL );
}

/***********************************************************************
 *      CM_Disable_DevNode_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Disable_DevNode_Ex( DEVINST node, ULONG flags, HMACHINE machine )
{
    struct device dev;
    HKEY dev_key;
    DWORD config_flags = 0, size = sizeof(config_flags), prob = CM_PROB_DISABLED;
    LSTATUS err;

    TRACE( "node %#lx, flags %#lx, machine %p\n", node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (flags & ~CM_DISABLE_BITS) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (is_root_device( &dev )) return CR_NOT_DISABLEABLE;

    if ((err = open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_CREATE_SUB_KEY, TRUE, &dev_key )))
        return map_error_node( err );

    RegQueryValueExW( dev_key, L"ConfigFlags", NULL, NULL, (BYTE *)&config_flags, &size );
    config_flags |= CONFIGFLAG_DISABLED;
    RegSetValueExW( dev_key, L"ConfigFlags", 0, REG_DWORD, (const BYTE *)&config_flags, sizeof(config_flags) );
    set_property_value( dev_key, L"Properties\\", &DEVPKEY_Device_ProblemCode, DEVPROP_TYPE_UINT32, (const BYTE *)&prob, sizeof(prob) );
    RegCloseKey( dev_key );
    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Disable_DevNode (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Disable_DevNode( DEVINST node, ULONG flags )
{
    return CM_Disable_DevNode_Ex( node, flags, NULL );
}

/***********************************************************************
 *      CM_Setup_DevNode_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Setup_DevNode_Ex( DEVINST node, ULONG flags, HMACHINE machine )
{
    struct device dev;
    HKEY dev_key;

    TRACE( "node %#lx, flags %#lx, machine %p\n", node, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!node) return CR_INVALID_DEVNODE;
    if (flags & ~CM_SETUP_BITS) return CR_INVALID_FLAG;
    if (devnode_get_device( node, &dev )) return CR_INVALID_DEVNODE;
    if (is_root_device( &dev )) return CR_SUCCESS;

    if (open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE, TRUE, &dev_key ))
        return CR_NO_SUCH_DEVNODE;
    RegCloseKey( dev_key );
    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Setup_DevNode (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Setup_DevNode( DEVINST node, ULONG flags )
{
    return CM_Setup_DevNode_Ex( node, flags, NULL );
}

/***********************************************************************
 *      CM_Query_And_Remove_SubTree_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Query_And_Remove_SubTree_ExW( DEVINST ancestor, PNP_VETO_TYPE *veto_type, WCHAR *veto_name,
                                                  ULONG name_len, ULONG flags, HMACHINE machine )
{
    struct device dev;
    HKEY dev_key;

    TRACE( "ancestor %#lx, veto_type %p, veto_name %p, name_len %lu, flags %#lx, machine %p\n",
           ancestor, veto_type, veto_name, name_len, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!ancestor) return CR_INVALID_DEVNODE;
    if ((flags & ~CM_REMOVE_BITS) || (flags & (CM_REMOVE_NO_RESTART | CM_REMOVE_DISABLE)) == (CM_REMOVE_NO_RESTART | CM_REMOVE_DISABLE))
        return CR_INVALID_FLAG;

    if (veto_type) *veto_type = PNP_VetoTypeUnknown;
    if (veto_name && name_len) veto_name[0] = 0;

    if (devnode_get_device( ancestor, &dev )) return CR_INVALID_DEVNODE;
    if (is_root_device( &dev )) return CR_NOT_DISABLEABLE;

    if (open_device_key( HKEY_LOCAL_MACHINE, &dev, KEY_QUERY_VALUE, TRUE, &dev_key ))
        return CR_NO_SUCH_DEVNODE;
    RegCloseKey( dev_key );

    if (flags & CM_REMOVE_DISABLE)
        CM_Disable_DevNode_Ex( ancestor, 0, machine );

    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Query_And_Remove_SubTree_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Query_And_Remove_SubTree_ExA( DEVINST ancestor, PNP_VETO_TYPE *veto_type, char *veto_nameA,
                                                  ULONG name_len, ULONG flags, HMACHINE machine )
{
    WCHAR *veto_nameW = NULL;
    CONFIGRET ret;

    if (veto_nameA && name_len)
    {
        if (!(veto_nameW = calloc( name_len, sizeof(WCHAR) ))) return CR_OUT_OF_MEMORY;
    }
    ret = CM_Query_And_Remove_SubTree_ExW( ancestor, veto_type, veto_nameW, name_len, flags, machine );
    if (veto_nameW)
    {
        WideCharToMultiByte( CP_ACP, 0, veto_nameW, -1, veto_nameA, name_len, NULL, NULL );
        free( veto_nameW );
    }
    return ret;
}

/***********************************************************************
 *      CM_Query_And_Remove_SubTreeW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Query_And_Remove_SubTreeW( DEVINST ancestor, PNP_VETO_TYPE *veto_type, WCHAR *veto_name, ULONG name_len, ULONG flags )
{
    return CM_Query_And_Remove_SubTree_ExW( ancestor, veto_type, veto_name, name_len, flags, NULL );
}

/***********************************************************************
 *      CM_Query_And_Remove_SubTreeA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Query_And_Remove_SubTreeA( DEVINST ancestor, PNP_VETO_TYPE *veto_type, char *veto_name, ULONG name_len, ULONG flags )
{
    return CM_Query_And_Remove_SubTree_ExA( ancestor, veto_type, veto_name, name_len, flags, NULL );
}

/***********************************************************************
 *      CM_Get_HW_Prof_Flags_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_HW_Prof_Flags_ExW( DEVINSTID_W instance_id, ULONG profile, ULONG *value, ULONG flags, HMACHINE machine )
{
    WCHAR path[MAX_PATH * 2];
    ULONG prof;
    DWORD val = 0, size = sizeof(val);
    HKEY hkey;

    TRACE( "instance_id %s, profile %lu, value %p, flags %#lx, machine %p\n",
           debugstr_w(instance_id), profile, value, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!instance_id || !value) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (!validate_device_id( instance_id )) return CR_INVALID_DEVICE_ID;
    if (profile > 9999) return CR_INVALID_DATA;

    *value = 0;
    prof = profile ? profile : get_current_hw_profile();
    swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%04lu\\System\\CurrentControlSet\\Enum\\%s",
              prof, instance_id );

    if (!RegOpenKeyExW( HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &hkey ))
    {
        if (!RegQueryValueExW( hkey, L"CSConfigFlags", NULL, NULL, (BYTE *)&val, &size ))
            *value = val;
        RegCloseKey( hkey );
    }
    return CR_SUCCESS;
}

/***********************************************************************
 *      CM_Get_HW_Prof_Flags_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_HW_Prof_Flags_ExA( DEVINSTID_A instance_idA, ULONG profile, ULONG *value, ULONG flags, HMACHINE machine )
{
    WCHAR instance_idW[MAX_DEVICE_ID_LEN];
    if (instance_idA)
    {
        if (!MultiByteToWideChar( CP_ACP, 0, instance_idA, -1, instance_idW, ARRAY_SIZE(instance_idW) ))
            return CR_INVALID_DEVICE_ID;
    }
    return CM_Get_HW_Prof_Flags_ExW( instance_idA ? instance_idW : NULL, profile, value, flags, machine );
}

/***********************************************************************
 *      CM_Get_HW_Prof_FlagsW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_HW_Prof_FlagsW( DEVINSTID_W instance_id, ULONG profile, ULONG *value, ULONG flags )
{
    return CM_Get_HW_Prof_Flags_ExW( instance_id, profile, value, flags, NULL );
}

/***********************************************************************
 *      CM_Get_HW_Prof_FlagsA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_HW_Prof_FlagsA( DEVINSTID_A instance_id, ULONG profile, ULONG *value, ULONG flags )
{
    return CM_Get_HW_Prof_Flags_ExA( instance_id, profile, value, flags, NULL );
}

/***********************************************************************
 *      CM_Set_HW_Prof_Flags_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_HW_Prof_Flags_ExW( DEVINSTID_W instance_id, ULONG profile, ULONG value, ULONG flags, HMACHINE machine )
{
    WCHAR path[MAX_PATH * 2];
    ULONG prof;
    HKEY hkey;
    LSTATUS err;

    TRACE( "instance_id %s, profile %lu, value %#lx, flags %#lx, machine %p\n",
           debugstr_w(instance_id), profile, value, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_INVALID_POINTER;
    if (!instance_id) return CR_INVALID_POINTER;
    if (flags & ~CM_SET_HW_PROF_FLAGS_BITS) return CR_INVALID_FLAG;
    if (value & ~CSCONFIGFLAG_BITS) return CR_INVALID_DATA;
    if (!validate_device_id( instance_id )) return CR_INVALID_DEVICE_ID;
    if (profile > 9999) return CR_INVALID_DATA;

    prof = profile ? profile : get_current_hw_profile();
    swprintf( path, ARRAY_SIZE(path), L"System\\CurrentControlSet\\Hardware Profiles\\%04lu\\System\\CurrentControlSet\\Enum\\%s",
              prof, instance_id );

    if ((err = open_key( HKEY_LOCAL_MACHINE, path, KEY_SET_VALUE, FALSE, &hkey )))
        return map_error( err );
    err = RegSetValueExW( hkey, L"CSConfigFlags", 0, REG_DWORD, (const BYTE *)&value, sizeof(value) );
    RegCloseKey( hkey );
    return map_error( err );
}

/***********************************************************************
 *      CM_Set_HW_Prof_Flags_ExA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_HW_Prof_Flags_ExA( DEVINSTID_A instance_idA, ULONG profile, ULONG value, ULONG flags, HMACHINE machine )
{
    WCHAR instance_idW[MAX_DEVICE_ID_LEN];
    if (instance_idA)
    {
        if (!MultiByteToWideChar( CP_ACP, 0, instance_idA, -1, instance_idW, ARRAY_SIZE(instance_idW) ))
            return CR_INVALID_DEVICE_ID;
    }
    return CM_Set_HW_Prof_Flags_ExW( instance_idA ? instance_idW : NULL, profile, value, flags, machine );
}

/***********************************************************************
 *      CM_Set_HW_Prof_FlagsW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_HW_Prof_FlagsW( DEVINSTID_W instance_id, ULONG profile, ULONG value, ULONG flags )
{
    return CM_Set_HW_Prof_Flags_ExW( instance_id, profile, value, flags, NULL );
}

/***********************************************************************
 *      CM_Set_HW_Prof_FlagsA (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Set_HW_Prof_FlagsA( DEVINSTID_A instance_id, ULONG profile, ULONG value, ULONG flags )
{
    return CM_Set_HW_Prof_Flags_ExA( instance_id, profile, value, flags, NULL );
}

/***********************************************************************
 *              CM_Reenumerate_DevNode_Ex  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Reenumerate_DevNode_Ex( DEVINST node, ULONG flags, HMACHINE machine )
{
    FIXME( "node %#lx, flags %#lx, machine %p stub!\n", node, flags, machine );
    return CR_FAILURE;
}

/***********************************************************************
 *              CM_Reenumerate_DevNode  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Reenumerate_DevNode( DEVINST node, ULONG flags )
{
    return CM_Reenumerate_DevNode_Ex( node, flags, NULL );
}

/***********************************************************************
 *              CM_Request_Device_EjectA  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Request_Device_EjectA( DEVINST node, PNP_VETO_TYPE *type, char *name, ULONG length, ULONG flags )
{
    FIXME( "node %#lx, type %p, name %p, length %#lx, flags %#lx stub!\n", node, type, name, length, flags );
    return CR_SUCCESS;
}

/***********************************************************************
 *              CM_Request_Device_EjectW  (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Request_Device_EjectW( DEVINST node, PNP_VETO_TYPE *type, WCHAR *name, ULONG length, ULONG flags )
{
    FIXME( "node %#lx, type %p, name %p, length %#lx, flags %#lx stub!\n", node, type, name, length, flags );
    return CR_SUCCESS;
}

/***********************************************************************
 *      CMP_WaitNoPendingInstallEvents  (cfgmgr32.@)
 */
DWORD WINAPI CMP_WaitNoPendingInstallEvents( DWORD timeout )
{
    static BOOL warned = FALSE;

    if (!warned)
    {
        FIXME( "%ld\n", timeout );
        warned = TRUE;
    }
    return WAIT_OBJECT_0;
}

/***********************************************************************
 *      CM_Get_Version (cfgmgr32.@)
 */
WORD WINAPI CM_Get_Version( void )
{
    TRACE( "\n" );
    return 0x0400;
}

/***********************************************************************
 *      CM_Get_Version_Ex (cfgmgr32.@)
 */
WORD WINAPI CM_Get_Version_Ex( HMACHINE machine )
{
    TRACE( "machine %p\n", machine );
    return is_valid_local_machine( machine ) ? 0x0400 : 0;
}

/***********************************************************************
 *      CM_Is_Version_Available (cfgmgr32.@)
 */
BOOL WINAPI CM_Is_Version_Available( WORD version )
{
    TRACE( "version %#x\n", version );
    return version <= 0x0a00;
}

/***********************************************************************
 *      CM_Is_Version_Available_Ex (cfgmgr32.@)
 */
BOOL WINAPI CM_Is_Version_Available_Ex( WORD version, HMACHINE machine )
{
    TRACE( "version %#x, machine %p\n", version, machine );
    return is_valid_local_machine( machine ) && version <= 0x0a00;
}

/***********************************************************************
 *      CM_Get_Global_State_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Global_State_Ex( ULONG *state, ULONG flags, HMACHINE machine )
{
    TRACE( "state %p, flags %#lx, machine %p\n", state, flags, machine );

    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!state) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;

    *state = CM_GLOBAL_STATE_CAN_DO_UI | CM_GLOBAL_STATE_SERVICES_AVAILABLE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Get_Global_State( ULONG *state, ULONG flags )
{
    return CM_Get_Global_State_Ex( state, flags, NULL );
}

/***********************************************************************
 *      CM_Is_Dock_Station_Present_Ex (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Is_Dock_Station_Present_Ex( BOOL *present, HMACHINE machine )
{
    TRACE( "present %p, machine %p\n", present, machine );
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!present) return CR_INVALID_POINTER;
    *present = FALSE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Is_Dock_Station_Present( BOOL *present )
{
    return CM_Is_Dock_Station_Present_Ex( present, NULL );
}

/***********************************************************************
 *      CM_Get_Hardware_Profile_Info_ExW (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Get_Hardware_Profile_Info_ExW( ULONG index, HWPROFILEINFO_W *info, ULONG flags, HMACHINE machine )
{
    TRACE( "index %lu, info %p, flags %#lx, machine %p\n", index, info, flags, machine );
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!info) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    if (index > 0) return CR_NO_MORE_HW_PROFILES;

    memset( info, 0, sizeof(*info) );
    info->HWPI_ulHWProfile = 1;
    lstrcpyW( info->HWPI_szFriendlyName, L"Profile 1" );
    info->HWPI_dwFlags = CM_HWPI_NOT_DOCKABLE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Get_Hardware_Profile_InfoW( ULONG index, HWPROFILEINFO_W *info, ULONG flags )
{
    return CM_Get_Hardware_Profile_Info_ExW( index, info, flags, NULL );
}

CONFIGRET WINAPI CM_Get_Hardware_Profile_Info_ExA( ULONG index, HWPROFILEINFO_A *info, ULONG flags, HMACHINE machine )
{
    HWPROFILEINFO_W infoW;
    CONFIGRET ret;

    if (!info) return CR_INVALID_POINTER;
    ret = CM_Get_Hardware_Profile_Info_ExW( index, &infoW, flags, machine );
    if (ret != CR_SUCCESS) return ret;

    memset( info, 0, sizeof(*info) );
    info->HWPI_ulHWProfile = infoW.HWPI_ulHWProfile;
    WideCharToMultiByte( CP_ACP, 0, infoW.HWPI_szFriendlyName, -1,
                         info->HWPI_szFriendlyName, sizeof(info->HWPI_szFriendlyName), NULL, NULL );
    info->HWPI_dwFlags = infoW.HWPI_dwFlags;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Get_Hardware_Profile_InfoA( ULONG index, HWPROFILEINFO_A *info, ULONG flags )
{
    return CM_Get_Hardware_Profile_Info_ExA( index, info, flags, NULL );
}

CONFIGRET WINAPI CM_Set_HW_Prof_Ex( ULONG profile, ULONG flags, HMACHINE machine )
{
    TRACE( "profile %lu, flags %#lx, machine %p\n", profile, flags, machine );
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (flags) return CR_INVALID_FLAG;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Set_HW_Prof( ULONG profile, ULONG flags )
{
    return CM_Set_HW_Prof_Ex( profile, flags, NULL );
}

CONFIGRET WINAPI CM_Request_Device_Eject_ExW( DEVINST node, PNP_VETO_TYPE *type, WCHAR *name,
                                              ULONG len, ULONG flags, HMACHINE machine )
{
    TRACE( "node %#lx, type %p, name %p, len %lu, flags %#lx, machine %p\n", node, type, name, len, flags, machine );
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    return CM_Request_Device_EjectW( node, type, name, len, flags );
}

CONFIGRET WINAPI CM_Request_Device_Eject_ExA( DEVINST node, PNP_VETO_TYPE *type, char *name,
                                              ULONG len, ULONG flags, HMACHINE machine )
{
    TRACE( "node %#lx, type %p, name %p, len %lu, flags %#lx, machine %p\n", node, type, name, len, flags, machine );
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    return CM_Request_Device_EjectA( node, type, name, len, flags );
}

CONFIGRET WINAPI CM_Request_Eject_PC_Ex( HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Request_Eject_PC( void )
{
    return CM_Request_Eject_PC_Ex( NULL );
}

CONFIGRET WINAPI CM_Query_Remove_SubTree_Ex( DEVINST ancestor, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!ancestor) return CR_INVALID_DEVNODE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Query_Remove_SubTree( DEVINST ancestor, ULONG flags )
{
    return CM_Query_Remove_SubTree_Ex( ancestor, flags, NULL );
}

CONFIGRET WINAPI CM_Remove_SubTree_Ex( DEVINST ancestor, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!ancestor) return CR_INVALID_DEVNODE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Remove_SubTree( DEVINST ancestor, ULONG flags )
{
    return CM_Remove_SubTree_Ex( ancestor, flags, NULL );
}

CONFIGRET WINAPI CM_Move_DevNode_Ex( DEVINST src, DEVINST dst, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!src || !dst) return CR_INVALID_DEVNODE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Move_DevNode( DEVINST src, DEVINST dst, ULONG flags )
{
    return CM_Move_DevNode_Ex( src, dst, flags, NULL );
}

CONFIGRET WINAPI CM_Run_Detection_Ex( ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Run_Detection( ULONG flags )
{
    return CM_Run_Detection_Ex( flags, NULL );
}

CONFIGRET WINAPI CM_Register_Device_Driver_Ex( DEVINST node, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!node) return CR_INVALID_DEVNODE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Register_Device_Driver( DEVINST node, ULONG flags )
{
    return CM_Register_Device_Driver_Ex( node, flags, NULL );
}

/* Logical configuration & resource descriptor helpers */
CONFIGRET WINAPI CM_Get_First_Log_Conf_Ex( LOG_CONF *conf, DEVINST node, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!node) return CR_INVALID_DEVNODE;
    if (conf) *conf = 0;
    return CR_NO_MORE_LOG_CONF;
}

CONFIGRET WINAPI CM_Get_First_Log_Conf( LOG_CONF *conf, DEVINST node, ULONG flags )
{
    return CM_Get_First_Log_Conf_Ex( conf, node, flags, NULL );
}

CONFIGRET WINAPI CM_Get_Next_Log_Conf_Ex( LOG_CONF *next, LOG_CONF conf, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (next) *next = 0;
    return CR_NO_MORE_LOG_CONF;
}

CONFIGRET WINAPI CM_Get_Next_Log_Conf( LOG_CONF *next, LOG_CONF conf, ULONG flags )
{
    return CM_Get_Next_Log_Conf_Ex( next, conf, flags, NULL );
}

CONFIGRET WINAPI CM_Add_Empty_Log_Conf_Ex( LOG_CONF *conf, DEVINST node, PRIORITY priority,
                                           ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!node) return CR_INVALID_DEVNODE;
    if (!conf) return CR_INVALID_POINTER;
    *conf = (LOG_CONF)HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PRIORITY) );
    if (!*conf) return CR_OUT_OF_MEMORY;
    *(PRIORITY *)(*conf) = priority;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Add_Empty_Log_Conf( LOG_CONF *conf, DEVINST node, PRIORITY priority, ULONG flags )
{
    return CM_Add_Empty_Log_Conf_Ex( conf, node, priority, flags, NULL );
}

CONFIGRET WINAPI CM_Free_Log_Conf_Handle( LOG_CONF conf )
{
    if (!conf) return CR_INVALID_LOG_CONF;
    HeapFree( GetProcessHeap(), 0, (void *)conf );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Free_Log_Conf_Ex( LOG_CONF conf, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!conf) return CR_INVALID_LOG_CONF;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Free_Log_Conf( LOG_CONF conf, ULONG flags )
{
    return CM_Free_Log_Conf_Ex( conf, flags, NULL );
}

CONFIGRET WINAPI CM_Get_Log_Conf_Priority_Ex( LOG_CONF conf, PRIORITY *priority, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!conf) return CR_INVALID_LOG_CONF;
    if (!priority) return CR_INVALID_POINTER;
    *priority = *(PRIORITY *)conf;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Get_Log_Conf_Priority( LOG_CONF conf, PRIORITY *priority, ULONG flags )
{
    return CM_Get_Log_Conf_Priority_Ex( conf, priority, flags, NULL );
}

CONFIGRET WINAPI CM_Get_Next_Res_Des_Ex( RES_DES *next, RES_DES desc, RESOURCEID resource,
                                         RESOURCEID *next_resource, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (next) *next = 0;
    return CR_NO_MORE_RES_DES;
}

CONFIGRET WINAPI CM_Get_Next_Res_Des( RES_DES *next, RES_DES desc, RESOURCEID resource,
                                      RESOURCEID *next_resource, ULONG flags )
{
    return CM_Get_Next_Res_Des_Ex( next, desc, resource, next_resource, flags, NULL );
}

CONFIGRET WINAPI CM_Get_Res_Des_Data_Size_Ex( ULONG *size, RES_DES desc, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!size) return CR_INVALID_POINTER;
    *size = 0;
    return CR_INVALID_RES_DES;
}

CONFIGRET WINAPI CM_Get_Res_Des_Data_Size( ULONG *size, RES_DES desc, ULONG flags )
{
    return CM_Get_Res_Des_Data_Size_Ex( size, desc, flags, NULL );
}

CONFIGRET WINAPI CM_Get_Res_Des_Data_Ex( RES_DES desc, void *buffer, ULONG len, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!buffer) return CR_INVALID_POINTER;
    return CR_INVALID_RES_DES;
}

CONFIGRET WINAPI CM_Get_Res_Des_Data( RES_DES desc, void *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Res_Des_Data_Ex( desc, buffer, len, flags, NULL );
}

CONFIGRET WINAPI CM_Add_Res_Des_Ex( RES_DES *res, LOG_CONF conf, RESOURCEID id, const void *resource,
                                    ULONG len, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!conf) return CR_INVALID_LOG_CONF;
    if (!resource) return CR_INVALID_POINTER;
    if (res) *res = (RES_DES)HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(RESOURCEID) );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Add_Res_Des( RES_DES *res, LOG_CONF conf, RESOURCEID id, const void *resource, ULONG len, ULONG flags )
{
    return CM_Add_Res_Des_Ex( res, conf, id, resource, len, flags, NULL );
}

CONFIGRET WINAPI CM_Modify_Res_Des_Ex( RES_DES *new_desc, RES_DES old_desc, RESOURCEID id,
                                       const void *resource, ULONG len, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!old_desc) return CR_INVALID_RES_DES;
    if (new_desc) *new_desc = old_desc;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Modify_Res_Des( RES_DES *new_desc, RES_DES old_desc, RESOURCEID id,
                                    const void *resource, ULONG len, ULONG flags )
{
    return CM_Modify_Res_Des_Ex( new_desc, old_desc, id, resource, len, flags, NULL );
}

CONFIGRET WINAPI CM_Free_Res_Des_Handle( RES_DES desc )
{
    if (!desc) return CR_INVALID_RES_DES;
    HeapFree( GetProcessHeap(), 0, (void *)desc );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Free_Res_Des_Ex( RES_DES *previous, RES_DES desc, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (previous) *previous = 0;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Free_Res_Des( RES_DES *previous, RES_DES desc, ULONG flags )
{
    return CM_Free_Res_Des_Ex( previous, desc, flags, NULL );
}

/* Resource conflict queries */
CONFIGRET WINAPI CM_Detect_Resource_Conflict_Ex( DEVINST node, RESOURCEID id, const void *resource,
                                                 ULONG len, BOOL *detected, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!detected) return CR_INVALID_POINTER;
    *detected = FALSE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Detect_Resource_Conflict( DEVINST node, RESOURCEID id, const void *resource,
                                              ULONG len, BOOL *detected, ULONG flags )
{
    return CM_Detect_Resource_Conflict_Ex( node, id, resource, len, detected, flags, NULL );
}

CONFIGRET WINAPI CM_Query_Resource_Conflict_List( CONFLICT_LIST *conflicts, DEVINST node, RESOURCEID id,
                                                  const void *resource, ULONG len, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!conflicts) return CR_INVALID_POINTER;
    *conflicts = (CONFLICT_LIST)HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(ULONG) );
    return *conflicts ? CR_SUCCESS : CR_OUT_OF_MEMORY;
}

CONFIGRET WINAPI CM_Get_Resource_Conflict_Count( CONFLICT_LIST conflicts, ULONG *count )
{
    if (!conflicts) return CR_INVALID_CONFLICT_LIST;
    if (!count) return CR_INVALID_POINTER;
    *count = 0;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Get_Resource_Conflict_DetailsW( CONFLICT_LIST conflicts, ULONG index, CONFLICT_DETAILS_W *details )
{
    if (!conflicts) return CR_INVALID_CONFLICT_LIST;
    if (!details) return CR_INVALID_POINTER;
    return CR_NO_SUCH_VALUE;
}

CONFIGRET WINAPI CM_Get_Resource_Conflict_DetailsA( CONFLICT_LIST conflicts, ULONG index, CONFLICT_DETAILS_A *details )
{
    if (!conflicts) return CR_INVALID_CONFLICT_LIST;
    if (!details) return CR_INVALID_POINTER;
    return CR_NO_SUCH_VALUE;
}

CONFIGRET WINAPI CM_Free_Resource_Conflict_Handle( CONFLICT_LIST conflicts )
{
    if (!conflicts) return CR_INVALID_CONFLICT_LIST;
    HeapFree( GetProcessHeap(), 0, (void *)conflicts );
    return CR_SUCCESS;
}

/* Range list implementation */
struct cm_range_item
{
    struct cm_range_item *next;
    DWORDLONG start;
    DWORDLONG end;
};

struct cm_range_list
{
    struct cm_range_item *head;
};

CONFIGRET WINAPI CM_Create_Range_List( RANGE_LIST *ranges, ULONG flags )
{
    struct cm_range_list *rl;

    if (!ranges) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    rl = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rl) );
    if (!rl) return CR_OUT_OF_MEMORY;
    *ranges = (RANGE_LIST)rl;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Free_Range_List( RANGE_LIST ranges, ULONG flags )
{
    struct cm_range_list *rl = (struct cm_range_list *)ranges;
    struct cm_range_item *it, *next;

    if (!rl) return CR_INVALID_RANGE_LIST;
    for (it = rl->head; it; it = next)
    {
        next = it->next;
        HeapFree( GetProcessHeap(), 0, it );
    }
    HeapFree( GetProcessHeap(), 0, rl );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Add_Range( DWORDLONG start, DWORDLONG end, RANGE_LIST ranges, ULONG flags )
{
    struct cm_range_list *rl = (struct cm_range_list *)ranges;
    struct cm_range_item *it;

    if (!rl) return CR_INVALID_RANGE_LIST;
    if (start > end) return CR_INVALID_RANGE;
    it = HeapAlloc( GetProcessHeap(), 0, sizeof(*it) );
    if (!it) return CR_OUT_OF_MEMORY;
    it->start = start;
    it->end = end;
    it->next = rl->head;
    rl->head = it;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Delete_Range( DWORDLONG start, DWORDLONG end, RANGE_LIST ranges, ULONG flags )
{
    struct cm_range_list *rl = (struct cm_range_list *)ranges;
    struct cm_range_item **pp, *it;

    if (!rl) return CR_INVALID_RANGE_LIST;
    for (pp = &rl->head; *pp; )
    {
        it = *pp;
        if (it->start >= start && it->end <= end)
        {
            *pp = it->next;
            HeapFree( GetProcessHeap(), 0, it );
        }
        else
            pp = &it->next;
    }
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Dup_Range_List( RANGE_LIST old_ranges, RANGE_LIST new_ranges, ULONG flags )
{
    struct cm_range_list *src = (struct cm_range_list *)old_ranges;
    struct cm_range_item *it;

    if (!src || !new_ranges) return CR_INVALID_RANGE_LIST;
    for (it = src->head; it; it = it->next)
        CM_Add_Range( it->start, it->end, new_ranges, 0 );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_First_Range( RANGE_LIST ranges, DWORDLONG *start, DWORDLONG *end,
                                 RANGE_ELEMENT *element, ULONG flags )
{
    struct cm_range_list *rl = (struct cm_range_list *)ranges;

    if (!rl) return CR_INVALID_RANGE_LIST;
    if (!start || !end || !element) return CR_INVALID_POINTER;
    if (!rl->head) return CR_FAILURE;
    *start = rl->head->start;
    *end = rl->head->end;
    *element = (RANGE_ELEMENT)rl->head;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Next_Range( RANGE_ELEMENT *element, DWORDLONG *start, DWORDLONG *end, ULONG flags )
{
    struct cm_range_item *it;

    if (!element || !start || !end) return CR_INVALID_POINTER;
    it = (struct cm_range_item *)(*element);
    if (!it || !it->next) return CR_FAILURE;
    it = it->next;
    *start = it->start;
    *end = it->end;
    *element = (RANGE_ELEMENT)it;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Test_Range_Available( DWORDLONG start, DWORDLONG end, RANGE_LIST ranges, ULONG flags )
{
    struct cm_range_list *rl = (struct cm_range_list *)ranges;
    struct cm_range_item *it;

    if (!rl) return CR_INVALID_RANGE_LIST;
    for (it = rl->head; it; it = it->next)
    {
        if (start <= it->end && end >= it->start)
            return CR_FAILURE;
    }
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Find_Range( DWORDLONG *start, DWORDLONG from, ULONG length, DWORDLONG alignment,
                                DWORDLONG end, RANGE_LIST ranges, ULONG flags )
{
    if (!start) return CR_INVALID_POINTER;
    if (!ranges) return CR_INVALID_RANGE_LIST;
    if (!length || from + length - 1 > end) return CR_FAILURE;
    *start = from;
    return CM_Test_Range_Available( from, from + length - 1, ranges, 0 );
}

CONFIGRET WINAPI CM_Merge_Range_List( RANGE_LIST old1, RANGE_LIST old2, RANGE_LIST dst, ULONG flags )
{
    if (!old1 || !old2 || !dst) return CR_INVALID_RANGE_LIST;
    CM_Dup_Range_List( old1, dst, 0 );
    CM_Dup_Range_List( old2, dst, 0 );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Intersect_Range_List( RANGE_LIST old1, RANGE_LIST old2, RANGE_LIST dst, ULONG flags )
{
    if (!old1 || !old2 || !dst) return CR_INVALID_RANGE_LIST;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Invert_Range_List( RANGE_LIST old_ranges, RANGE_LIST new_ranges, DWORDLONG max_val, ULONG flags )
{
    if (!old_ranges || !new_ranges) return CR_INVALID_RANGE_LIST;
    return CR_SUCCESS;
}

/* CMP_* and modern CM_* driver/state helpers */
CONFIGRET WINAPI CMP_WaitServicesAvailable( HMACHINE machine )
{
    return is_valid_local_machine( machine ) ? CR_SUCCESS : CR_MACHINE_UNAVAILABLE;
}

CONFIGRET WINAPI CMP_Init_Detection( DWORD magic )
{
    return CR_SUCCESS;
}

CONFIGRET WINAPI CMP_Report_LogOn( DWORD magic, DWORD process_id )
{
    return CR_SUCCESS;
}

CONFIGRET WINAPI CMP_GetBlockedDriverInfo( BYTE *buffer, ULONG *length, ULONG flags, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!length) return CR_INVALID_POINTER;
    *length = 0;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CMP_GetServerSideDeviceInstallFlags( ULONG *flags, ULONG reserved, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!flags) return CR_INVALID_POINTER;
    *flags = 0;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CMP_Get_Device_ID_List( const WCHAR *filter, WCHAR *buffer, ULONG len, ULONG flags )
{
    return CM_Get_Device_ID_ListW( filter, buffer, len, flags );
}

CONFIGRET WINAPI CMP_Get_Device_ID_List_Size( ULONG *len, const WCHAR *filter, ULONG flags )
{
    return CM_Get_Device_ID_List_SizeW( len, filter, flags );
}

CONFIGRET WINAPI CM_Install_DevNode_ExW( DEVINST node, const WCHAR *inf, ULONG flags,
                                         ULONG reserved1, ULONG reserved2, ULONG reserved3,
                                         ULONG reserved4, ULONG reserved5, HMACHINE machine )
{
    if (!is_valid_local_machine( machine )) return CR_MACHINE_UNAVAILABLE;
    if (!node) return CR_INVALID_DEVNODE;
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Install_DevNodeW( DEVINST node, const WCHAR *inf, ULONG flags )
{
    return CM_Install_DevNode_ExW( node, inf, flags, 0, 0, 0, 0, 0, NULL );
}

CONFIGRET WINAPI CM_Export_Pnp_StateW( const WCHAR *file_path, ULONG flags )
{
    FIXME( "file_path %s, flags %#lx stub\n", debugstr_w(file_path), flags );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Install_DriverW( const WCHAR *inf_path, ULONG flags )
{
    FIXME( "inf_path %s, flags %#lx stub\n", debugstr_w(inf_path), flags );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Uninstall_DriverW( const WCHAR *inf_path, ULONG flags )
{
    FIXME( "inf_path %s, flags %#lx stub\n", debugstr_w(inf_path), flags );
    return CR_CALL_NOT_IMPLEMENTED;
}

/* Software Device (SwDevice*) APIs */
typedef struct
{
    ULONG cbSize;
    const WCHAR *pszInstanceId;
    const WCHAR *pszzHardwareIds;
    const WCHAR *pszzCompatibleIds;
    const GUID *pContainerId;
    ULONG CapabilityFlags;
    const WCHAR *pszDeviceDescription;
    const WCHAR *pszDeviceLocation;
    const SECURITY_DESCRIPTOR *pSecurityDescriptor;
} SW_DEVICE_CREATE_INFO_WINE;

typedef void (WINAPI *SW_DEVICE_CREATE_CALLBACK_WINE)( void *hsw_device, HRESULT create_result,
                                                       void *context, const WCHAR *device_instance_id );

struct sw_device_handle
{
    DWORD lifetime;
    DWORD attributes;
    WCHAR device_id[MAX_DEVICE_ID_LEN];
};

static DWORD multi_sz_byte_len( const WCHAR *msz )
{
    const WCHAR *p = msz;
    if (!msz) return 0;
    while (*p) p += wcslen( p ) + 1;
    return (DWORD)((p - msz + 1) * sizeof(WCHAR));
}

HRESULT WINAPI SwDeviceCreate( const WCHAR *enumerator, const WCHAR *parent_id, const void *create_info,
                               ULONG prop_count, const void *props, void *callback, void *context,
                               void **hsw_device )
{
    const SW_DEVICE_CREATE_INFO_WINE *info = create_info;
    struct sw_device_handle *dev;
    const WCHAR *inst_id;
    WCHAR reg_path[MAX_DEVICE_ID_LEN + 48];
    HKEY hkey = NULL;

    TRACE( "(%s, %s, %p, %lu, %p, %p, %p, %p)\n", debugstr_w(enumerator), debugstr_w(parent_id),
           create_info, prop_count, props, callback, context, hsw_device );

    if (!enumerator || !parent_id || !create_info || !hsw_device)
        return E_INVALIDARG;

    dev = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*dev) );
    if (!dev)
        return E_OUTOFMEMORY;

    inst_id = (info->cbSize >= offsetof(SW_DEVICE_CREATE_INFO_WINE, pszInstanceId) + sizeof(info->pszInstanceId) &&
               info->pszInstanceId && info->pszInstanceId[0])
              ? info->pszInstanceId : L"0";
    swprintf( dev->device_id, ARRAY_SIZE(dev->device_id), L"SWD\\%s\\%s", enumerator, inst_id );

    /* Register the software device node under HKLM\SYSTEM\CurrentControlSet\Enum so SetupDiOpenDeviceInfoW succeeds */
    swprintf( reg_path, ARRAY_SIZE(reg_path), L"System\\CurrentControlSet\\Enum\\%s", dev->device_id );
    if (RegCreateKeyExW( HKEY_LOCAL_MACHINE, reg_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL ) == ERROR_SUCCESS)
    {
        DWORD zero = 0;
        RegSetValueExW( hkey, L"ConfigFlags", 0, REG_DWORD, (const BYTE *)&zero, sizeof(zero) );
        if (info->cbSize >= offsetof(SW_DEVICE_CREATE_INFO_WINE, pszzHardwareIds) + sizeof(info->pszzHardwareIds) &&
            info->pszzHardwareIds)
            RegSetValueExW( hkey, L"HardwareID", 0, REG_MULTI_SZ, (const BYTE *)info->pszzHardwareIds,
                            multi_sz_byte_len( info->pszzHardwareIds ) );
        if (info->cbSize >= offsetof(SW_DEVICE_CREATE_INFO_WINE, pszzCompatibleIds) + sizeof(info->pszzCompatibleIds) &&
            info->pszzCompatibleIds)
            RegSetValueExW( hkey, L"CompatibleIDs", 0, REG_MULTI_SZ, (const BYTE *)info->pszzCompatibleIds,
                            multi_sz_byte_len( info->pszzCompatibleIds ) );
        if (info->cbSize >= offsetof(SW_DEVICE_CREATE_INFO_WINE, CapabilityFlags) + sizeof(info->CapabilityFlags))
            RegSetValueExW( hkey, L"Capabilities", 0, REG_DWORD, (const BYTE *)&info->CapabilityFlags,
                            sizeof(info->CapabilityFlags) );
        if (info->cbSize >= offsetof(SW_DEVICE_CREATE_INFO_WINE, pszDeviceDescription) + sizeof(info->pszDeviceDescription) &&
            info->pszDeviceDescription)
            RegSetValueExW( hkey, L"DeviceDesc", 0, REG_SZ, (const BYTE *)info->pszDeviceDescription,
                            (wcslen( info->pszDeviceDescription ) + 1) * sizeof(WCHAR) );
        if (info->cbSize >= offsetof(SW_DEVICE_CREATE_INFO_WINE, pszDeviceLocation) + sizeof(info->pszDeviceLocation) &&
            info->pszDeviceLocation)
            RegSetValueExW( hkey, L"LocationInformation", 0, REG_SZ, (const BYTE *)info->pszDeviceLocation,
                            (wcslen( info->pszDeviceLocation ) + 1) * sizeof(WCHAR) );
        RegCloseKey( hkey );
    }

    *hsw_device = dev;

    if (callback)
    {
        SW_DEVICE_CREATE_CALLBACK_WINE cb = callback;
        cb( dev, S_OK, context, dev->device_id );
    }

    return S_OK;
}

void WINAPI SwDeviceClose( void *hsw_device )
{
    HeapFree( GetProcessHeap(), 0, hsw_device );
}

HRESULT WINAPI SwDevicePropertySet( void *hsw_device, ULONG prop_count, const void *props )
{
    if (!hsw_device) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SwDeviceInterfaceRegister( void *hsw_device, const GUID *iface_class, const WCHAR *ref_str,
                                          ULONG prop_count, const void *props, BOOL enabled, WCHAR **symlink )
{
    if (!hsw_device || !iface_class) return E_INVALIDARG;
    if (symlink) *symlink = NULL;
    return S_OK;
}

HRESULT WINAPI SwDeviceInterfacePropertySet( void *hsw_device, const WCHAR *symlink,
                                             ULONG prop_count, const void *props )
{
    if (!hsw_device || !symlink) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SwDeviceInterfaceSetState( void *hsw_device, const WCHAR *symlink, BOOL enabled )
{
    if (!hsw_device || !symlink) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SwDeviceGetLifetime( void *hsw_device, DWORD *lifetime )
{
    struct sw_device_handle *dev = hsw_device;
    if (!dev || !lifetime) return E_INVALIDARG;
    *lifetime = dev->lifetime;
    return S_OK;
}

HRESULT WINAPI SwDeviceSetLifetime( void *hsw_device, DWORD lifetime )
{
    struct sw_device_handle *dev = hsw_device;
    if (!dev) return E_INVALIDARG;
    dev->lifetime = lifetime;
    return S_OK;
}

HRESULT WINAPI SwDeviceGetAttributes( void *hsw_device, DWORD *attributes )
{
    struct sw_device_handle *dev = hsw_device;
    if (!dev || !attributes) return E_INVALIDARG;
    *attributes = dev->attributes;
    return S_OK;
}

HRESULT WINAPI SwDeviceSetAttributes( void *hsw_device, DWORD attributes )
{
    struct sw_device_handle *dev = hsw_device;
    if (!dev) return E_INVALIDARG;
    dev->attributes = attributes;
    return S_OK;
}

void WINAPI SwMemFree( void *mem )
{
    HeapFree( GetProcessHeap(), 0, mem );
}

CONFIGRET WINAPI CMP_RegisterServiceNotification( void *service_status, void *filter, DWORD flags, DWORD reserved )
{
    TRACE( "(%p, %p, %#lx, %#lx)\n", service_status, filter, flags, reserved );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Add_Driver_Package_ExW( const WCHAR *inf_path, const WCHAR *dest_path,
        const WCHAR *machine_name, DWORD target_arch, DWORD flags, void *context, DWORD reserved,
        WCHAR *dest_inf, DWORD *dest_inf_len, BOOL *need_reboot, HMACHINE machine )
{
    FIXME( "(%s, %s, %s, %#lx, %#lx, %p, %#lx, %p, %p, %p, %p) stub\n", debugstr_w(inf_path),
           debugstr_w(dest_path), debugstr_w(machine_name), target_arch, flags, context, reserved,
           dest_inf, dest_inf_len, need_reboot, machine );
    if (machine) return CR_INVALID_POINTER;
    if (!inf_path) return CR_INVALID_POINTER;
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Add_Driver_PackageW( const WCHAR *inf_path, const WCHAR *dest_path,
        const WCHAR *machine_name, DWORD target_arch, DWORD flags, void *context, DWORD reserved,
        WCHAR *dest_inf, DWORD *dest_inf_len, BOOL *need_reboot )
{
    return CM_Add_Driver_Package_ExW( inf_path, dest_path, machine_name, target_arch, flags,
                                      context, reserved, dest_inf, dest_inf_len, need_reboot, NULL );
}

CONFIGRET WINAPI CM_Delete_Driver_Package_ExW( const WCHAR *inf_path, const WCHAR *machine_name,
        const WCHAR *reserved1, DWORD flags, void *context, BOOL *need_reboot, HMACHINE machine )
{
    FIXME( "(%s, %s, %s, %#lx, %p, %p, %p) stub\n", debugstr_w(inf_path), debugstr_w(machine_name),
           debugstr_w(reserved1), flags, context, need_reboot, machine );
    if (machine) return CR_INVALID_POINTER;
    if (!inf_path) return CR_INVALID_POINTER;
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Delete_Driver_PackageW( const WCHAR *inf_path, const WCHAR *machine_name,
        const WCHAR *reserved1, DWORD flags, void *context, BOOL *need_reboot )
{
    return CM_Delete_Driver_Package_ExW( inf_path, machine_name, reserved1, flags, context, need_reboot, NULL );
}

CONFIGRET WINAPI CM_Query_Arbitrator_Free_Data( void *data, ULONG len, DEVINST node, RESOURCEID id, ULONG flags )
{
    FIXME( "(%p, %lu, %#lx, %#lx, %#lx) stub\n", data, len, node, id, flags );
    if (!data) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Query_Arbitrator_Free_Data_Ex( void *data, ULONG len, DEVINST node, RESOURCEID id,
        ULONG flags, HMACHINE machine )
{
    if (machine) return CR_INVALID_POINTER;
    return CM_Query_Arbitrator_Free_Data( data, len, node, id, flags );
}

CONFIGRET WINAPI CM_Query_Arbitrator_Free_Size( ULONG *size, DEVINST node, RESOURCEID id, ULONG flags )
{
    FIXME( "(%p, %#lx, %#lx, %#lx) stub\n", size, node, id, flags );
    if (!size) return CR_INVALID_POINTER;
    if (flags) return CR_INVALID_FLAG;
    *size = 0;
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Query_Arbitrator_Free_Size_Ex( ULONG *size, DEVINST node, RESOURCEID id,
        ULONG flags, HMACHINE machine )
{
    if (machine) return CR_INVALID_POINTER;
    return CM_Query_Arbitrator_Free_Size( size, node, id, flags );
}

CONFIGRET WINAPI CM_Apply_PowerScheme( void )
{
    TRACE( "()\n" );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Delete_PowerScheme( const GUID *scheme, void *reserved )
{
    TRACE( "(%s, %p)\n", debugstr_guid(scheme), reserved );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Duplicate_PowerScheme( const GUID *src, GUID **dst, void *reserved )
{
    TRACE( "(%s, %p, %p)\n", debugstr_guid(src), dst, reserved );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Import_PowerScheme( void *reserved, const WCHAR *path, GUID **dst )
{
    TRACE( "(%p, %s, %p)\n", reserved, debugstr_w(path), dst );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_RestoreAll_DefaultPowerSchemes( void *reserved )
{
    TRACE( "(%p)\n", reserved );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Restore_DefaultPowerScheme( const GUID *scheme, void *reserved )
{
    TRACE( "(%s, %p)\n", debugstr_guid(scheme), reserved );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Set_ActiveScheme( const GUID *scheme, void *reserved )
{
    TRACE( "(%s, %p)\n", debugstr_guid(scheme), reserved );
    return CR_CALL_NOT_IMPLEMENTED;
}

CONFIGRET WINAPI CM_Write_UserPowerKey( const GUID *scheme, const GUID *subgroup, const GUID *setting,
        DWORD access, DWORD index, DWORD type, const void *buffer, DWORD size )
{
    TRACE( "(%s, %s, %s, %#lx, %lu, %lu, %p, %lu)\n", debugstr_guid(scheme), debugstr_guid(subgroup),
           debugstr_guid(setting), access, index, type, buffer, size );
    return CR_CALL_NOT_IMPLEMENTED;
}
