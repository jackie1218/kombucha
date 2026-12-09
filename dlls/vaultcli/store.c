/*
 * Credential Vault Client Library (vaultcli.dll) - Built-in Schemas & Persistent Store
 *
 * Copyright (C) 2026 Kombucha Contributors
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

#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winnls.h"
#include "winternl.h"
#undef WIN32_NO_STATUS
#include "ntstatus.h"
#include "bcrypt.h"
#include "dpapi.h"
#include "vaultcli_private.h"

const GUID VAULT_GUID_NULL = { 0 };
const GUID VAULT_GUID_WEB = VAULT_DEFAULT_WEB_VAULT_ID_INIT;
const GUID VAULT_GUID_WEB_TYPE =
    { 0x3720d716, 0xb62c, 0x4636, { 0x8a, 0x6b, 0x6e, 0x89, 0x27, 0x51, 0x4e, 0x0b } };
const GUID VAULT_GUID_WINDOWS = VAULT_DEFAULT_WINDOWS_VAULT_ID_INIT;
const GUID VAULT_GUID_WINDOWS_TYPE = VAULT_WINDOWS_VAULT_TYPE_ID_INIT;

const GUID VAULT_SCHEMA_WEB_PASSWORD = VAULT_SCHEMA_WEB_PASSWORD_ID_INIT;
const GUID VAULT_SCHEMA_SECURE_NOTE = VAULT_SCHEMA_SECURE_NOTE_ID_INIT;
const GUID VAULT_SCHEMA_CRED_PICKER = VAULT_SCHEMA_CRED_PICKER_ID_INIT;
const GUID VAULT_SCHEMA_WINDOWS_PASSWORD = VAULT_SCHEMA_WINDOWS_PASSWORD_ID_INIT;
const GUID VAULT_SCHEMA_WINDOWS_CERTIFICATE = VAULT_SCHEMA_WINDOWS_CERTIFICATE_ID_INIT;
const GUID VAULT_SCHEMA_WINDOWS_EXTENDED = VAULT_SCHEMA_WINDOWS_EXTENDED_ID_INIT;

#define VAULT_SCHEMA_BIN_MAGIC 0x534C5657 /* 'WVLS' */
#define VAULT_ITEM_BIN_MAGIC   0x544C5657 /* 'WVLT' */
#define VAULT_BIN_VERSION      1

static CRITICAL_SECTION store_cs;
static CRITICAL_SECTION_DEBUG store_cs_debug =
{
    0, 0, &store_cs,
    { &store_cs_debug.ProcessLocksList, &store_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": store_cs") }
};
static CRITICAL_SECTION store_cs = { &store_cs_debug, -1, 0, 0, 0, 0 };

static HANDLE lock_store(void)
{
    HANDLE mutex = CreateMutexW( NULL, FALSE, L"Local\\WineVaultCliStoreLock" );
    if (mutex)
        WaitForSingleObject( mutex, INFINITE );
    else
        EnterCriticalSection( &store_cs );
    return mutex;
}

static void unlock_store( HANDLE mutex )
{
    if (mutex)
    {
        ReleaseMutex( mutex );
        CloseHandle( mutex );
    }
    else
    {
        LeaveCriticalSection( &store_cs );
    }
}

static void format_guid_w( const GUID *guid, WCHAR buf[40] )
{
    swprintf( buf, 40, L"%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X",
              guid->Data1, guid->Data2, guid->Data3,
              guid->Data4[0], guid->Data4[1], guid->Data4[2], guid->Data4[3],
              guid->Data4[4], guid->Data4[5], guid->Data4[6], guid->Data4[7] );
}

static WCHAR *dup_wstr( const WCHAR *src )
{
    SIZE_T bytes;
    WCHAR *dst;

    if (!src) return NULL;
    bytes = (wcslen( src ) + 1) * sizeof(WCHAR);
    dst = HeapAlloc( GetProcessHeap(), 0, bytes );
    if (dst) memcpy( dst, src, bytes );
    return dst;
}

static WCHAR *lowercase_wstr( const WCHAR *src )
{
    int len = (int)wcslen( src );
    int needed;
    WCHAR *out;

    if (len == 0)
        return dup_wstr( L"" );

    needed = LCMapStringW( LOCALE_INVARIANT, LCMAP_LOWERCASE, src, len + 1, NULL, 0 );
    if (needed <= 0)
        return dup_wstr( src );

    out = HeapAlloc( GetProcessHeap(), 0, (SIZE_T)needed * sizeof(WCHAR) );
    if (!out) return NULL;
    if (!LCMapStringW( LOCALE_INVARIANT, LCMAP_LOWERCASE, src, len + 1, out, needed ))
    {
        HeapFree( GetProcessHeap(), 0, out );
        return NULL;
    }
    return out;
}

BOOL vault_is_known_vault( const GUID *guid )
{
    return IsEqualGUID( guid, &VAULT_GUID_WEB ) || IsEqualGUID( guid, &VAULT_GUID_WINDOWS );
}

BOOL vault_is_windows_vault( const GUID *guid )
{
    return IsEqualGUID( guid, &VAULT_GUID_WINDOWS );
}

BOOL vault_valid_schema_elem_type( VAULT_ELEMENT_TYPE type )
{
    return (type >= VaultElementType_Boolean && type <= VaultElementType_ByteArray) ||
           type == VaultElementType_ProtectedArray ||
           type == VaultElementType_Attribute;
}

BOOL vault_is_builtin_schema( const GUID *schema_id )
{
    return IsEqualGUID( schema_id, &VAULT_SCHEMA_WEB_PASSWORD ) ||
           IsEqualGUID( schema_id, &VAULT_SCHEMA_SECURE_NOTE ) ||
           IsEqualGUID( schema_id, &VAULT_SCHEMA_CRED_PICKER ) ||
           IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_PASSWORD ) ||
           IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_CERTIFICATE ) ||
           IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_EXTENDED );
}

void vault_schema_def_free( struct vault_schema_def *s )
{
    if (!s) return;
    HeapFree( GetProcessHeap(), 0, s->friendly_name );
    HeapFree( GetProcessHeap(), 0, s->properties );
    memset( s, 0, sizeof(*s) );
}

void vault_elem_val_free( struct vault_elem_val *e )
{
    if (!e) return;
    switch (e->type)
    {
    case VaultElementType_String:
        if (e->u.str_val)
        {
            SecureZeroMemory( e->u.str_val, (wcslen( e->u.str_val ) + 1) * sizeof(WCHAR) );
            HeapFree( GetProcessHeap(), 0, e->u.str_val );
        }
        break;
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
        if (e->u.bytes_val.data)
        {
            SecureZeroMemory( e->u.bytes_val.data, e->u.bytes_val.len );
            HeapFree( GetProcessHeap(), 0, e->u.bytes_val.data );
        }
        break;
    case VaultElementType_Attribute:
        if (e->u.attr_val.name)
        {
            SecureZeroMemory( e->u.attr_val.name, (wcslen( e->u.attr_val.name ) + 1) * sizeof(WCHAR) );
            HeapFree( GetProcessHeap(), 0, e->u.attr_val.name );
        }
        if (e->u.attr_val.data)
        {
            SecureZeroMemory( e->u.attr_val.data, e->u.attr_val.len );
            HeapFree( GetProcessHeap(), 0, e->u.attr_val.data );
        }
        break;
    case VaultElementType_Sid:
        if (e->u.sid_val.data)
        {
            SecureZeroMemory( e->u.sid_val.data, e->u.sid_val.len );
            HeapFree( GetProcessHeap(), 0, e->u.sid_val.data );
        }
        break;
    default:
        break;
    }
    SecureZeroMemory( e, sizeof(*e) );
}

void vault_item_rec_free( struct vault_item_rec *rec )
{
    DWORD i;

    if (!rec) return;
    if (rec->friendly_name)
    {
        SecureZeroMemory( rec->friendly_name, (wcslen( rec->friendly_name ) + 1) * sizeof(WCHAR) );
        HeapFree( GetProcessHeap(), 0, rec->friendly_name );
    }
    if (rec->has_resource)
        vault_elem_val_free( &rec->resource );
    vault_elem_val_free( &rec->identity );
    vault_elem_val_free( &rec->authenticator );
    if (rec->has_package_sid)
        vault_elem_val_free( &rec->package_sid );
    if (rec->properties)
    {
        for (i = 0; i < rec->properties_count; i++)
            vault_elem_val_free( &rec->properties[i] );
        HeapFree( GetProcessHeap(), 0, rec->properties );
    }
    SecureZeroMemory( rec, sizeof(*rec) );
}

BOOL vault_elem_from_api( const VAULT_ITEM_ELEMENT *src, VAULT_SCHEMA_ELEMENT_ID canonical_id,
                          struct vault_elem_val *dst )
{
    memset( dst, 0, sizeof(*dst) );
    dst->id = canonical_id ? canonical_id : src->SchemaElementId;
    dst->type = src->Type;

    switch (src->Type)
    {
    case VaultElementType_Boolean:
        dst->u.boolean_val = src->Data.Boolean ? 1 : 0;
        return TRUE;
    case VaultElementType_Short:
        dst->u.short_val = src->Data.Short;
        return TRUE;
    case VaultElementType_UnsignedShort:
        dst->u.ushort_val = src->Data.UnsignedShort;
        return TRUE;
    case VaultElementType_Int:
        dst->u.int_val = src->Data.Int;
        return TRUE;
    case VaultElementType_UnsignedInt:
        dst->u.uint_val = src->Data.UnsignedInt;
        return TRUE;
    case VaultElementType_Double:
        dst->u.double_val = src->Data.Double;
        return TRUE;
    case VaultElementType_Guid:
        dst->u.guid_val = src->Data.Guid;
        return TRUE;
    case VaultElementType_String:
        if (!src->Data.String) return FALSE;
        dst->u.str_val = dup_wstr( src->Data.String );
        return dst->u.str_val != NULL;
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
    {
        const VAULT_BYTE_BUFFER *bb = (src->Type == VaultElementType_ByteArray)
                                      ? &src->Data.ByteArray : &src->Data.ProtectedArray;
        if (bb->Length > 0 && !bb->Value) return FALSE;
        dst->u.bytes_val.len = bb->Length;
        if (bb->Length > 0)
        {
            dst->u.bytes_val.data = HeapAlloc( GetProcessHeap(), 0, bb->Length );
            if (!dst->u.bytes_val.data) return FALSE;
            memcpy( dst->u.bytes_val.data, bb->Value, bb->Length );
        }
        return TRUE;
    }
    case VaultElementType_Attribute:
    {
        const VAULT_ITEM_ELEMENT_ATTRIBUTE *attr = src->Data.Attribute;
        if (!attr || !attr->Name) return FALSE;
        if (attr->Data.Length > 0 && !attr->Data.Value) return FALSE;
        dst->u.attr_val.name = dup_wstr( attr->Name );
        if (!dst->u.attr_val.name) return FALSE;
        dst->u.attr_val.flags = attr->Flags;
        dst->u.attr_val.len = attr->Data.Length;
        if (attr->Data.Length > 0)
        {
            dst->u.attr_val.data = HeapAlloc( GetProcessHeap(), 0, attr->Data.Length );
            if (!dst->u.attr_val.data)
            {
                vault_elem_val_free( dst );
                return FALSE;
            }
            memcpy( dst->u.attr_val.data, attr->Data.Value, attr->Data.Length );
        }
        return TRUE;
    }
    case VaultElementType_Sid:
    {
        DWORD sid_len;
        if (!src->Data.Sid || !IsValidSid( src->Data.Sid )) return FALSE;
        sid_len = GetLengthSid( src->Data.Sid );
        dst->u.sid_val.data = HeapAlloc( GetProcessHeap(), 0, sid_len );
        if (!dst->u.sid_val.data) return FALSE;
        memcpy( dst->u.sid_val.data, src->Data.Sid, sid_len );
        dst->u.sid_val.len = sid_len;
        return TRUE;
    }
    default:
        return FALSE;
    }
}

BOOL vault_elem_copy( const struct vault_elem_val *src, struct vault_elem_val *dst )
{
    memset( dst, 0, sizeof(*dst) );
    dst->id = src->id;
    dst->type = src->type;

    switch (src->type)
    {
    case VaultElementType_Boolean:
    case VaultElementType_Short:
    case VaultElementType_UnsignedShort:
    case VaultElementType_Int:
    case VaultElementType_UnsignedInt:
    case VaultElementType_Double:
    case VaultElementType_Guid:
        dst->u = src->u;
        return TRUE;
    case VaultElementType_String:
        dst->u.str_val = dup_wstr( src->u.str_val ? src->u.str_val : L"" );
        return dst->u.str_val != NULL;
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
        dst->u.bytes_val.len = src->u.bytes_val.len;
        if (src->u.bytes_val.len > 0)
        {
            dst->u.bytes_val.data = HeapAlloc( GetProcessHeap(), 0, src->u.bytes_val.len );
            if (!dst->u.bytes_val.data) return FALSE;
            memcpy( dst->u.bytes_val.data, src->u.bytes_val.data, src->u.bytes_val.len );
        }
        return TRUE;
    case VaultElementType_Attribute:
        dst->u.attr_val.name = dup_wstr( src->u.attr_val.name ? src->u.attr_val.name : L"" );
        if (!dst->u.attr_val.name) return FALSE;
        dst->u.attr_val.flags = src->u.attr_val.flags;
        dst->u.attr_val.len = src->u.attr_val.len;
        if (src->u.attr_val.len > 0)
        {
            dst->u.attr_val.data = HeapAlloc( GetProcessHeap(), 0, src->u.attr_val.len );
            if (!dst->u.attr_val.data)
            {
                vault_elem_val_free( dst );
                return FALSE;
            }
            memcpy( dst->u.attr_val.data, src->u.attr_val.data, src->u.attr_val.len );
        }
        return TRUE;
    case VaultElementType_Sid:
        dst->u.sid_val.len = src->u.sid_val.len;
        if (src->u.sid_val.len > 0)
        {
            dst->u.sid_val.data = HeapAlloc( GetProcessHeap(), 0, src->u.sid_val.len );
            if (!dst->u.sid_val.data) return FALSE;
            memcpy( dst->u.sid_val.data, src->u.sid_val.data, src->u.sid_val.len );
        }
        return TRUE;
    default:
        return FALSE;
    }
}

static BOOL wstr_equals( const WCHAR *a, const WCHAR *b, BOOL case_sensitive )
{
    WCHAR *la, *lb;
    BOOL eq;

    if (!a || !b) return a == b;
    if (case_sensitive) return wcscmp( a, b ) == 0;

    la = lowercase_wstr( a );
    lb = lowercase_wstr( b );
    if (!la || !lb)
    {
        HeapFree( GetProcessHeap(), 0, la );
        HeapFree( GetProcessHeap(), 0, lb );
        return lstrcmpiW( a, b ) == 0;
    }
    eq = wcscmp( la, lb ) == 0;
    HeapFree( GetProcessHeap(), 0, la );
    HeapFree( GetProcessHeap(), 0, lb );
    return eq;
}

BOOL vault_elem_equals( const struct vault_elem_val *a, const struct vault_elem_val *b,
                        BOOL case_sensitive )
{
    if (a->type != b->type) return FALSE;

    switch (a->type)
    {
    case VaultElementType_Boolean:
        return (a->u.boolean_val != 0) == (b->u.boolean_val != 0);
    case VaultElementType_Short:
        return a->u.short_val == b->u.short_val;
    case VaultElementType_UnsignedShort:
        return a->u.ushort_val == b->u.ushort_val;
    case VaultElementType_Int:
        return a->u.int_val == b->u.int_val;
    case VaultElementType_UnsignedInt:
        return a->u.uint_val == b->u.uint_val;
    case VaultElementType_Double:
        return memcmp( &a->u.double_val, &b->u.double_val, sizeof(double) ) == 0;
    case VaultElementType_Guid:
        return IsEqualGUID( &a->u.guid_val, &b->u.guid_val );
    case VaultElementType_String:
        return wstr_equals( a->u.str_val, b->u.str_val, case_sensitive );
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
        if (a->u.bytes_val.len != b->u.bytes_val.len) return FALSE;
        return a->u.bytes_val.len == 0 ||
               memcmp( a->u.bytes_val.data, b->u.bytes_val.data, a->u.bytes_val.len ) == 0;
    case VaultElementType_Attribute:
        if (a->u.attr_val.flags != b->u.attr_val.flags) return FALSE;
        if (a->u.attr_val.len != b->u.attr_val.len) return FALSE;
        if (!wstr_equals( a->u.attr_val.name, b->u.attr_val.name, case_sensitive )) return FALSE;
        return a->u.attr_val.len == 0 ||
               memcmp( a->u.attr_val.data, b->u.attr_val.data, a->u.attr_val.len ) == 0;
    case VaultElementType_Sid:
        if (a->u.sid_val.len != b->u.sid_val.len) return FALSE;
        return a->u.sid_val.len == 0 ||
               memcmp( a->u.sid_val.data, b->u.sid_val.data, a->u.sid_val.len ) == 0;
    default:
        return FALSE;
    }
}

/* Built-in schema constructors */
static BOOL build_builtin_windows_domain_schema( const GUID *guid, const WCHAR *name,
                                                 struct vault_schema_def *out )
{
    DWORD i;

    memset( out, 0, sizeof(*out) );
    out->schema_id = *guid;
    out->friendly_name = dup_wstr( name );
    if (!out->friendly_name) return FALSE;

    out->has_resource = TRUE;
    out->resource.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_RESOURCE;
    out->resource.Type = VaultElementType_String;
    out->resource.Encryption = 0;
    out->resource.Flags = 0x04;

    out->identity.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_IDENTITY;
    out->identity.Type = VaultElementType_String;
    out->identity.Encryption = 0;
    out->identity.Flags = 0x04;

    out->authenticator.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR;
    out->authenticator.Type = VaultElementType_ByteArray;
    out->authenticator.Encryption = 0;
    out->authenticator.Flags = 0x00;

    out->properties_count = 67;
    out->properties = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY,
                                 out->properties_count * sizeof(VAULT_ITEM_ELEMENT_SCHEMA) );
    if (!out->properties)
    {
        vault_schema_def_free( out );
        return FALSE;
    }

    out->properties[0].SchemaElementId = 100;
    out->properties[0].Type = VaultElementType_UnsignedInt;
    out->properties[0].Encryption = 0;
    out->properties[0].Flags = 0x00;

    out->properties[1].SchemaElementId = 101;
    out->properties[1].Type = VaultElementType_String;
    out->properties[1].Encryption = 0;
    out->properties[1].Flags = 0x08;

    out->properties[2].SchemaElementId = 102;
    out->properties[2].Type = VaultElementType_String;
    out->properties[2].Encryption = 0;
    out->properties[2].Flags = 0x0c;

    for (i = 0; i < 64; i++)
    {
        out->properties[3 + i].SchemaElementId = 103 + i;
        out->properties[3 + i].Type = VaultElementType_Attribute;
        out->properties[3 + i].Encryption = 0;
        out->properties[3 + i].Flags = 0x08;
    }
    return TRUE;
}

static BOOL build_builtin_schema( const GUID *schema_id, struct vault_schema_def *out )
{
    DWORD i;

    memset( out, 0, sizeof(*out) );

    if (IsEqualGUID( schema_id, &VAULT_SCHEMA_WEB_PASSWORD ))
    {
        out->schema_id = VAULT_SCHEMA_WEB_PASSWORD;
        out->friendly_name = dup_wstr( L"Windows Web Password Credential" );
        if (!out->friendly_name) return FALSE;

        out->has_resource = TRUE;
        out->resource.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_RESOURCE;
        out->resource.Type = VaultElementType_String;
        out->resource.Encryption = 0;
        out->resource.Flags = 0x00;

        out->identity.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_IDENTITY;
        out->identity.Type = VaultElementType_String;
        out->identity.Encryption = 0;
        out->identity.Flags = 0x04;

        out->authenticator.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR;
        out->authenticator.Type = VaultElementType_String;
        out->authenticator.Encryption = 0;
        out->authenticator.Flags = 0x00;

        out->properties_count = 7;
        out->properties = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY,
                                     7 * sizeof(VAULT_ITEM_ELEMENT_SCHEMA) );
        if (!out->properties)
        {
            vault_schema_def_free( out );
            return FALSE;
        }
        for (i = 0; i < 7; i++)
        {
            out->properties[i].SchemaElementId = 100 + i;
            out->properties[i].Type = VaultElementType_ByteArray;
            out->properties[i].Encryption = 0;
            out->properties[i].Flags = 0x08;
        }
        return TRUE;
    }

    if (IsEqualGUID( schema_id, &VAULT_SCHEMA_SECURE_NOTE ))
    {
        out->schema_id = VAULT_SCHEMA_SECURE_NOTE;
        out->friendly_name = dup_wstr( L"Windows Secure Note" );
        if (!out->friendly_name) return FALSE;

        out->has_resource = FALSE;

        out->identity.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_IDENTITY;
        out->identity.Type = VaultElementType_String;
        out->identity.Encryption = 0;
        out->identity.Flags = 0x00;

        out->authenticator.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR;
        out->authenticator.Type = VaultElementType_String;
        out->authenticator.Encryption = 0;
        out->authenticator.Flags = 0x00;

        return TRUE;
    }

    if (IsEqualGUID( schema_id, &VAULT_SCHEMA_CRED_PICKER ))
    {
        out->schema_id = VAULT_SCHEMA_CRED_PICKER;
        out->friendly_name = dup_wstr( L"Windows Credential Picker Protector" );
        if (!out->friendly_name) return FALSE;

        out->has_resource = TRUE;
        out->resource.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_RESOURCE;
        out->resource.Type = VaultElementType_String;
        out->resource.Encryption = 0;
        out->resource.Flags = 0x00;

        out->identity.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_IDENTITY;
        out->identity.Type = VaultElementType_String;
        out->identity.Encryption = 0;
        out->identity.Flags = 0x00;

        out->authenticator.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR;
        out->authenticator.Type = VaultElementType_String;
        out->authenticator.Encryption = 0;
        out->authenticator.Flags = 0x00;

        return TRUE;
    }

    if (IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_PASSWORD ))
        return build_builtin_windows_domain_schema( &VAULT_SCHEMA_WINDOWS_PASSWORD, L"Windows Password", out );

    if (IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_CERTIFICATE ))
        return build_builtin_windows_domain_schema( &VAULT_SCHEMA_WINDOWS_CERTIFICATE, L"Windows Certificate", out );

    if (IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_EXTENDED ))
        return build_builtin_windows_domain_schema( &VAULT_SCHEMA_WINDOWS_EXTENDED, L"Windows Extended", out );

    return FALSE;
}

/* Dynamic byte buffer for little-endian arch-independent serialization */
struct byte_writer
{
    BYTE  *buf;
    DWORD  len;
    DWORD  cap;
    BOOL   oom;
};

static void bw_free( struct byte_writer *w )
{
    if (w->buf)
    {
        SecureZeroMemory( w->buf, w->cap );
        HeapFree( GetProcessHeap(), 0, w->buf );
    }
    memset( w, 0, sizeof(*w) );
}

static void bw_write( struct byte_writer *w, const void *src, DWORD n )
{
    BYTE *nb;
    DWORD new_cap;

    if (w->oom || n == 0) return;
    if (w->len + n < w->len) { w->oom = TRUE; return; }
    if (w->len + n > w->cap)
    {
        new_cap = w->cap ? w->cap * 2 : 256;
        while (new_cap < w->len + n)
        {
            if (new_cap > 0x40000000) { w->oom = TRUE; return; }
            new_cap *= 2;
        }
        nb = HeapAlloc( GetProcessHeap(), 0, new_cap );
        if (!nb) { w->oom = TRUE; return; }
        if (w->buf)
        {
            memcpy( nb, w->buf, w->len );
            SecureZeroMemory( w->buf, w->cap );
            HeapFree( GetProcessHeap(), 0, w->buf );
        }
        w->buf = nb;
        w->cap = new_cap;
    }
    memcpy( w->buf + w->len, src, n );
    w->len += n;
}

static void bw_u8( struct byte_writer *w, BYTE v ) { bw_write( w, &v, 1 ); }
static void bw_u16( struct byte_writer *w, USHORT v ) { bw_write( w, &v, 2 ); }
static void bw_u32( struct byte_writer *w, DWORD v ) { bw_write( w, &v, 4 ); }

static void bw_wstr( struct byte_writer *w, const WCHAR *s )
{
    SIZE_T slen = wcslen( s );
    DWORD cb;

    if (slen >= (MAXDWORD / sizeof(WCHAR)) - 1) { w->oom = TRUE; return; }
    cb = (DWORD)((slen + 1) * sizeof(WCHAR));
    bw_u32( w, cb );
    bw_write( w, s, cb );
}

struct byte_reader
{
    const BYTE *buf;
    DWORD       len;
    DWORD       pos;
};

static BOOL br_read( struct byte_reader *r, void *dst, DWORD n )
{
    if (r->pos > r->len || r->len - r->pos < n) return FALSE;
    if (n) memcpy( dst, r->buf + r->pos, n );
    r->pos += n;
    return TRUE;
}

static BOOL br_u8( struct byte_reader *r, BYTE *v ) { return br_read( r, v, 1 ); }
static BOOL br_u16( struct byte_reader *r, USHORT *v ) { return br_read( r, v, 2 ); }
static BOOL br_u32( struct byte_reader *r, DWORD *v ) { return br_read( r, v, 4 ); }

static BOOL br_wstr( struct byte_reader *r, WCHAR **out )
{
    DWORD cb;
    WCHAR *s;

    if (!br_u32( r, &cb ) || cb < sizeof(WCHAR) || (cb & 1) != 0) return FALSE;
    if (r->len - r->pos < cb) return FALSE;
    s = HeapAlloc( GetProcessHeap(), 0, cb );
    if (!s) return FALSE;
    memcpy( s, r->buf + r->pos, cb );
    r->pos += cb;
    if (s[(cb / sizeof(WCHAR)) - 1] != 0)
    {
        HeapFree( GetProcessHeap(), 0, s );
        return FALSE;
    }
    *out = s;
    return TRUE;
}

/* Schema serialization */
static void serialize_elem_schema( struct byte_writer *w, const VAULT_ITEM_ELEMENT_SCHEMA *es )
{
    bw_u32( w, es->SchemaElementId );
    bw_u32( w, (DWORD)es->Type );
    bw_u32( w, es->Encryption );
    bw_u32( w, es->Flags );
}

static BOOL deserialize_elem_schema( struct byte_reader *r, VAULT_ITEM_ELEMENT_SCHEMA *es )
{
    DWORD type_val;
    if (!br_u32( r, &es->SchemaElementId ) ||
        !br_u32( r, &type_val ) ||
        !br_u32( r, &es->Encryption ) ||
        !br_u32( r, &es->Flags ))
        return FALSE;
    es->Type = (VAULT_ELEMENT_TYPE)type_val;
    return TRUE;
}

static BOOL serialize_schema( const struct vault_schema_def *s, struct byte_writer *w )
{
    DWORD i;

    bw_u32( w, VAULT_SCHEMA_BIN_MAGIC );
    bw_u32( w, VAULT_BIN_VERSION );
    bw_write( w, &s->schema_id, sizeof(GUID) );
    bw_wstr( w, s->friendly_name ? s->friendly_name : L"" );
    bw_u8( w, s->has_resource ? 1 : 0 );
    if (s->has_resource)
        serialize_elem_schema( w, &s->resource );
    serialize_elem_schema( w, &s->identity );
    serialize_elem_schema( w, &s->authenticator );
    bw_u32( w, s->properties_count );
    for (i = 0; i < s->properties_count; i++)
        serialize_elem_schema( w, &s->properties[i] );
    return !w->oom;
}

static BOOL deserialize_schema( const BYTE *buf, DWORD len, struct vault_schema_def *out )
{
    struct byte_reader r = { buf, len, 0 };
    DWORD magic, ver, i;
    BYTE has_res;

    memset( out, 0, sizeof(*out) );
    if (!br_u32( &r, &magic ) || magic != VAULT_SCHEMA_BIN_MAGIC) return FALSE;
    if (!br_u32( &r, &ver ) || ver != VAULT_BIN_VERSION) return FALSE;
    if (!br_read( &r, &out->schema_id, sizeof(GUID) )) return FALSE;
    if (!br_wstr( &r, &out->friendly_name )) goto fail;
    if (!br_u8( &r, &has_res )) goto fail;
    out->has_resource = has_res != 0;
    if (out->has_resource && !deserialize_elem_schema( &r, &out->resource )) goto fail;
    if (!deserialize_elem_schema( &r, &out->identity )) goto fail;
    if (!deserialize_elem_schema( &r, &out->authenticator )) goto fail;
    if (!br_u32( &r, &out->properties_count )) goto fail;
    if (out->properties_count > 10000) goto fail;
    if (out->properties_count > 0)
    {
        out->properties = HeapAlloc( GetProcessHeap(), 0,
                                     out->properties_count * sizeof(VAULT_ITEM_ELEMENT_SCHEMA) );
        if (!out->properties) goto fail;
        for (i = 0; i < out->properties_count; i++)
        {
            if (!deserialize_elem_schema( &r, &out->properties[i] )) goto fail;
        }
    }
    return TRUE;

fail:
    vault_schema_def_free( out );
    return FALSE;
}

/* Element & Item serialization */
static void serialize_elem( struct byte_writer *w, const struct vault_elem_val *e )
{
    bw_u32( w, e->id );
    bw_u32( w, (DWORD)e->type );
    switch (e->type)
    {
    case VaultElementType_Boolean:       bw_u8( w, e->u.boolean_val ? 1 : 0 ); break;
    case VaultElementType_Short:         bw_u16( w, (USHORT)e->u.short_val ); break;
    case VaultElementType_UnsignedShort: bw_u16( w, e->u.ushort_val ); break;
    case VaultElementType_Int:           bw_u32( w, (DWORD)e->u.int_val ); break;
    case VaultElementType_UnsignedInt:   bw_u32( w, e->u.uint_val ); break;
    case VaultElementType_Double:        bw_write( w, &e->u.double_val, sizeof(double) ); break;
    case VaultElementType_Guid:          bw_write( w, &e->u.guid_val, sizeof(GUID) ); break;
    case VaultElementType_String:        bw_wstr( w, e->u.str_val ? e->u.str_val : L"" ); break;
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
        bw_u32( w, e->u.bytes_val.len );
        bw_write( w, e->u.bytes_val.data, e->u.bytes_val.len );
        break;
    case VaultElementType_Attribute:
        bw_wstr( w, e->u.attr_val.name ? e->u.attr_val.name : L"" );
        bw_u32( w, e->u.attr_val.flags );
        bw_u32( w, e->u.attr_val.len );
        bw_write( w, e->u.attr_val.data, e->u.attr_val.len );
        break;
    case VaultElementType_Sid:
        bw_u32( w, e->u.sid_val.len );
        bw_write( w, e->u.sid_val.data, e->u.sid_val.len );
        break;
    default:
        break;
    }
}

static BOOL deserialize_elem( struct byte_reader *r, struct vault_elem_val *e )
{
    DWORD type_val;
    USHORT u16;
    DWORD u32;

    memset( e, 0, sizeof(*e) );
    if (!br_u32( r, &e->id ) || !br_u32( r, &type_val )) return FALSE;
    e->type = (VAULT_ELEMENT_TYPE)type_val;

    switch (e->type)
    {
    case VaultElementType_Boolean:
        return br_u8( r, &e->u.boolean_val );
    case VaultElementType_Short:
        if (!br_u16( r, &u16 )) return FALSE;
        e->u.short_val = (SHORT)u16;
        return TRUE;
    case VaultElementType_UnsignedShort:
        return br_u16( r, &e->u.ushort_val );
    case VaultElementType_Int:
        if (!br_u32( r, &u32 )) return FALSE;
        e->u.int_val = (LONG)u32;
        return TRUE;
    case VaultElementType_UnsignedInt:
        return br_u32( r, &e->u.uint_val );
    case VaultElementType_Double:
        return br_read( r, &e->u.double_val, sizeof(double) );
    case VaultElementType_Guid:
        return br_read( r, &e->u.guid_val, sizeof(GUID) );
    case VaultElementType_String:
        return br_wstr( r, &e->u.str_val );
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
        if (!br_u32( r, &e->u.bytes_val.len )) return FALSE;
        if (r->len - r->pos < e->u.bytes_val.len) return FALSE;
        if (e->u.bytes_val.len > 0)
        {
            e->u.bytes_val.data = HeapAlloc( GetProcessHeap(), 0, e->u.bytes_val.len );
            if (!e->u.bytes_val.data) return FALSE;
            if (!br_read( r, e->u.bytes_val.data, e->u.bytes_val.len ))
            {
                vault_elem_val_free( e );
                return FALSE;
            }
        }
        return TRUE;
    case VaultElementType_Attribute:
        if (!br_wstr( r, &e->u.attr_val.name ) ||
            !br_u32( r, &e->u.attr_val.flags ) ||
            !br_u32( r, &e->u.attr_val.len ) ||
            r->len - r->pos < e->u.attr_val.len)
        {
            vault_elem_val_free( e );
            return FALSE;
        }
        if (e->u.attr_val.len > 0)
        {
            e->u.attr_val.data = HeapAlloc( GetProcessHeap(), 0, e->u.attr_val.len );
            if (!e->u.attr_val.data || !br_read( r, e->u.attr_val.data, e->u.attr_val.len ))
            {
                vault_elem_val_free( e );
                return FALSE;
            }
        }
        return TRUE;
    case VaultElementType_Sid:
        if (!br_u32( r, &e->u.sid_val.len ) || r->len - r->pos < e->u.sid_val.len) return FALSE;
        if (e->u.sid_val.len > 0)
        {
            e->u.sid_val.data = HeapAlloc( GetProcessHeap(), 0, e->u.sid_val.len );
            if (!e->u.sid_val.data || !br_read( r, e->u.sid_val.data, e->u.sid_val.len ))
            {
                vault_elem_val_free( e );
                return FALSE;
            }
        }
        return TRUE;
    default:
        return FALSE;
    }
}

static BOOL serialize_item( const struct vault_item_rec *rec, struct byte_writer *w )
{
    DWORD i;

    bw_u32( w, VAULT_ITEM_BIN_MAGIC );
    bw_u32( w, VAULT_BIN_VERSION );
    bw_write( w, &rec->schema_id, sizeof(GUID) );
    bw_u32( w, rec->flags );
    bw_u32( w, rec->last_modified.dwLowDateTime );
    bw_u32( w, rec->last_modified.dwHighDateTime );

    bw_u8( w, rec->friendly_name ? 1 : 0 );
    if (rec->friendly_name) bw_wstr( w, rec->friendly_name );

    bw_u8( w, rec->has_resource ? 1 : 0 );
    if (rec->has_resource) serialize_elem( w, &rec->resource );

    serialize_elem( w, &rec->identity );
    serialize_elem( w, &rec->authenticator );

    bw_u8( w, rec->has_package_sid ? 1 : 0 );
    if (rec->has_package_sid) serialize_elem( w, &rec->package_sid );

    bw_u32( w, rec->properties_count );
    for (i = 0; i < rec->properties_count; i++)
        serialize_elem( w, &rec->properties[i] );

    return !w->oom;
}

static BOOL deserialize_item( const BYTE *buf, DWORD len, struct vault_item_rec *out )
{
    struct byte_reader r = { buf, len, 0 };
    DWORD magic, ver, i;
    BYTE flag_byte;

    memset( out, 0, sizeof(*out) );
    if (!br_u32( &r, &magic ) || magic != VAULT_ITEM_BIN_MAGIC) return FALSE;
    if (!br_u32( &r, &ver ) || ver != VAULT_BIN_VERSION) return FALSE;
    if (!br_read( &r, &out->schema_id, sizeof(GUID) )) return FALSE;
    if (!br_u32( &r, &out->flags )) return FALSE;
    if (!br_u32( &r, &out->last_modified.dwLowDateTime ) ||
        !br_u32( &r, &out->last_modified.dwHighDateTime )) return FALSE;

    if (!br_u8( &r, &flag_byte )) goto fail;
    if (flag_byte && !br_wstr( &r, &out->friendly_name )) goto fail;

    if (!br_u8( &r, &flag_byte )) goto fail;
    out->has_resource = flag_byte != 0;
    if (out->has_resource && !deserialize_elem( &r, &out->resource )) goto fail;

    if (!deserialize_elem( &r, &out->identity )) goto fail;
    if (!deserialize_elem( &r, &out->authenticator )) goto fail;

    if (!br_u8( &r, &flag_byte )) goto fail;
    out->has_package_sid = flag_byte != 0;
    if (out->has_package_sid && !deserialize_elem( &r, &out->package_sid )) goto fail;

    if (!br_u32( &r, &out->properties_count ) || out->properties_count > 10000) goto fail;
    if (out->properties_count > 0)
    {
        out->properties = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY,
                                     out->properties_count * sizeof(struct vault_elem_val) );
        if (!out->properties) goto fail;
        for (i = 0; i < out->properties_count; i++)
        {
            if (!deserialize_elem( &r, &out->properties[i] )) goto fail;
        }
    }
    return TRUE;

fail:
    vault_item_rec_free( out );
    return FALSE;
}

/* Canonical primary-key SHA-256 hex digest */
static BOOL hash_normalized_elem( BCRYPT_HASH_HANDLE hash, const struct vault_elem_val *e,
                                  BOOL case_sensitive )
{
    DWORD type_val = (DWORD)e->type;
    NTSTATUS status;

    status = BCryptHashData( hash, (UCHAR *)&type_val, sizeof(type_val), 0 );
    if (!BCRYPT_SUCCESS( status )) return FALSE;

    switch (e->type)
    {
    case VaultElementType_Boolean:
    {
        BYTE b = e->u.boolean_val ? 1 : 0;
        return BCRYPT_SUCCESS( BCryptHashData( hash, &b, 1, 0 ) );
    }
    case VaultElementType_Short:
        return BCRYPT_SUCCESS( BCryptHashData( hash, (UCHAR *)&e->u.short_val, sizeof(SHORT), 0 ) );
    case VaultElementType_UnsignedShort:
        return BCRYPT_SUCCESS( BCryptHashData( hash, (UCHAR *)&e->u.ushort_val, sizeof(USHORT), 0 ) );
    case VaultElementType_Int:
        return BCRYPT_SUCCESS( BCryptHashData( hash, (UCHAR *)&e->u.int_val, sizeof(LONG), 0 ) );
    case VaultElementType_UnsignedInt:
        return BCRYPT_SUCCESS( BCryptHashData( hash, (UCHAR *)&e->u.uint_val, sizeof(ULONG), 0 ) );
    case VaultElementType_Double:
        return BCRYPT_SUCCESS( BCryptHashData( hash, (UCHAR *)&e->u.double_val, sizeof(double), 0 ) );
    case VaultElementType_Guid:
        return BCRYPT_SUCCESS( BCryptHashData( hash, (UCHAR *)&e->u.guid_val, sizeof(GUID), 0 ) );
    case VaultElementType_String:
    {
        WCHAR *norm = case_sensitive ? dup_wstr( e->u.str_val ) : lowercase_wstr( e->u.str_val );
        DWORD cb;
        if (!norm) return FALSE;
        cb = (DWORD)((wcslen( norm ) + 1) * sizeof(WCHAR));
        status = BCryptHashData( hash, (UCHAR *)&cb, sizeof(cb), 0 );
        if (BCRYPT_SUCCESS( status ))
            status = BCryptHashData( hash, (UCHAR *)norm, cb, 0 );
        HeapFree( GetProcessHeap(), 0, norm );
        return BCRYPT_SUCCESS( status );
    }
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
        status = BCryptHashData( hash, (UCHAR *)&e->u.bytes_val.len, sizeof(DWORD), 0 );
        if (BCRYPT_SUCCESS( status ) && e->u.bytes_val.len > 0)
            status = BCryptHashData( hash, e->u.bytes_val.data, e->u.bytes_val.len, 0 );
        return BCRYPT_SUCCESS( status );
    case VaultElementType_Attribute:
    {
        WCHAR *norm = case_sensitive ? dup_wstr( e->u.attr_val.name ) : lowercase_wstr( e->u.attr_val.name );
        DWORD cb;
        if (!norm) return FALSE;
        cb = (DWORD)((wcslen( norm ) + 1) * sizeof(WCHAR));
        status = BCryptHashData( hash, (UCHAR *)&cb, sizeof(cb), 0 );
        if (BCRYPT_SUCCESS( status ))
            status = BCryptHashData( hash, (UCHAR *)norm, cb, 0 );
        HeapFree( GetProcessHeap(), 0, norm );
        if (BCRYPT_SUCCESS( status ))
            status = BCryptHashData( hash, (UCHAR *)&e->u.attr_val.flags, sizeof(DWORD), 0 );
        if (BCRYPT_SUCCESS( status ))
            status = BCryptHashData( hash, (UCHAR *)&e->u.attr_val.len, sizeof(DWORD), 0 );
        if (BCRYPT_SUCCESS( status ) && e->u.attr_val.len > 0)
            status = BCryptHashData( hash, e->u.attr_val.data, e->u.attr_val.len, 0 );
        return BCRYPT_SUCCESS( status );
    }
    case VaultElementType_Sid:
        status = BCryptHashData( hash, (UCHAR *)&e->u.sid_val.len, sizeof(DWORD), 0 );
        if (BCRYPT_SUCCESS( status ) && e->u.sid_val.len > 0)
            status = BCryptHashData( hash, e->u.sid_val.data, e->u.sid_val.len, 0 );
        return BCRYPT_SUCCESS( status );
    default:
        return FALSE;
    }
}

static BOOL compute_primary_key_hex( const struct vault_schema_def *schema,
                                     const struct vault_elem_val *resource,
                                     const struct vault_elem_val *identity,
                                     const struct vault_elem_val *package_sid,
                                     WCHAR hex_out[65] )
{
    static const WCHAR hex_digits[] = L"0123456789ABCDEF";
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BYTE digest[32], flag;
    NTSTATUS status;
    BOOL ok = FALSE;
    DWORD i;

    status = BCryptOpenAlgorithmProvider( &alg, BCRYPT_SHA256_ALGORITHM, NULL, 0 );
    if (!BCRYPT_SUCCESS( status )) return FALSE;

    status = BCryptCreateHash( alg, &hash, NULL, 0, NULL, 0, 0 );
    if (!BCRYPT_SUCCESS( status )) goto done;

    if (!BCRYPT_SUCCESS( BCryptHashData( hash, (UCHAR *)&schema->schema_id, sizeof(GUID), 0 ) ))
        goto done;

    flag = resource ? 1 : 0;
    if (!BCRYPT_SUCCESS( BCryptHashData( hash, &flag, 1, 0 ) )) goto done;
    if (resource)
    {
        BOOL cs = (schema->resource.Flags & VAULT_ELEMENT_FLAG_CASE_SENSITIVE) != 0;
        if (!hash_normalized_elem( hash, resource, cs )) goto done;
    }

    {
        BOOL cs = (schema->identity.Flags & VAULT_ELEMENT_FLAG_CASE_SENSITIVE) != 0;
        if (!hash_normalized_elem( hash, identity, cs )) goto done;
    }

    flag = package_sid ? 1 : 0;
    if (!BCRYPT_SUCCESS( BCryptHashData( hash, &flag, 1, 0 ) )) goto done;
    if (package_sid && !hash_normalized_elem( hash, package_sid, TRUE )) goto done;

    if (!BCRYPT_SUCCESS( BCryptFinishHash( hash, digest, sizeof(digest), 0 ) )) goto done;

    for (i = 0; i < 32; i++)
    {
        hex_out[i * 2]     = hex_digits[(digest[i] >> 4) & 0x0f];
        hex_out[i * 2 + 1] = hex_digits[digest[i] & 0x0f];
    }
    hex_out[64] = 0;
    ok = TRUE;

done:
    if (hash) BCryptDestroyHash( hash );
    if (alg) BCryptCloseAlgorithmProvider( alg, 0 );
    return ok;
}

/* Registry helpers */
static HKEY open_schemas_regkey( const GUID *vault_guid, BOOL is_system, BOOL create )
{
    WCHAR path[160], guid_str[40];
    HKEY hkey = NULL;
    REGSAM sam = (create ? (KEY_READ | KEY_WRITE) : KEY_READ) | KEY_WOW64_64KEY;
    LONG ret;

    if (is_system)
    {
        wcscpy( path, L"Software\\Wine\\Vault\\SystemSchemas" );
    }
    else
    {
        format_guid_w( vault_guid, guid_str );
        swprintf( path, ARRAY_SIZE(path), L"Software\\Wine\\Vault\\Vaults\\%s\\Schemas", guid_str );
    }

    if (create)
        ret = RegCreateKeyExW( HKEY_CURRENT_USER, path, 0, NULL, 0, sam, NULL, &hkey, NULL );
    else
        ret = RegOpenKeyExW( HKEY_CURRENT_USER, path, 0, sam, &hkey );
    return ret == ERROR_SUCCESS ? hkey : NULL;
}

static HKEY open_items_regkey( const GUID *vault_guid, BOOL create )
{
    WCHAR path[160], guid_str[40];
    HKEY hkey = NULL;
    REGSAM sam = (create ? (KEY_READ | KEY_WRITE) : KEY_READ) | KEY_WOW64_64KEY;
    LONG ret;

    format_guid_w( vault_guid, guid_str );
    swprintf( path, ARRAY_SIZE(path), L"Software\\Wine\\Vault\\Vaults\\%s\\Items", guid_str );

    if (create)
        ret = RegCreateKeyExW( HKEY_CURRENT_USER, path, 0, NULL, 0, sam, NULL, &hkey, NULL );
    else
        ret = RegOpenKeyExW( HKEY_CURRENT_USER, path, 0, sam, &hkey );
    return ret == ERROR_SUCCESS ? hkey : NULL;
}

static BOOL read_custom_schema_from_reg( const GUID *vault_guid, BOOL is_system,
                                         const GUID *schema_id, struct vault_schema_def *out )
{
    HKEY hkey = open_schemas_regkey( vault_guid, is_system, FALSE );
    WCHAR guid_str[40];
    DWORD type = 0, size = 0;
    BYTE *buf;
    BOOL ok = FALSE;

    if (!hkey) return FALSE;
    format_guid_w( schema_id, guid_str );

    if (RegQueryValueExW( hkey, guid_str, NULL, &type, NULL, &size ) == ERROR_SUCCESS &&
        type == REG_BINARY && size > 0)
    {
        buf = HeapAlloc( GetProcessHeap(), 0, size );
        if (buf)
        {
            if (RegQueryValueExW( hkey, guid_str, NULL, &type, buf, &size ) == ERROR_SUCCESS &&
                type == REG_BINARY)
            {
                ok = deserialize_schema( buf, size, out );
            }
            HeapFree( GetProcessHeap(), 0, buf );
        }
    }

    RegCloseKey( hkey );
    return ok;
}

DWORD vault_store_get_path( const GUID *vault_guid, WCHAR **path_out )
{
    WCHAR base[MAX_PATH], dir[MAX_PATH + 64], guid_str[40];
    DWORD n;

    *path_out = NULL;
    n = GetEnvironmentVariableW( L"LOCALAPPDATA", base, ARRAY_SIZE(base) );
    if (n == 0 || n >= ARRAY_SIZE(base))
    {
        n = GetEnvironmentVariableW( L"USERPROFILE", base, ARRAY_SIZE(base) );
        if (n > 0 && n < ARRAY_SIZE(base) - 16)
            wcscat( base, L"\\AppData\\Local" );
        else
            wcscpy( base, L"C:\\Users\\Public\\AppData\\Local" );
    }

    format_guid_w( vault_guid, guid_str );

    swprintf( dir, ARRAY_SIZE(dir), L"%s\\Microsoft", base );
    CreateDirectoryW( dir, NULL );
    swprintf( dir, ARRAY_SIZE(dir), L"%s\\Microsoft\\Vault", base );
    CreateDirectoryW( dir, NULL );
    swprintf( dir, ARRAY_SIZE(dir), L"%s\\Microsoft\\Vault\\%s", base, guid_str );
    CreateDirectoryW( dir, NULL );

    *path_out = dup_wstr( dir );
    return *path_out ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

static DWORD find_schema_locked( const GUID *vault_guid, const GUID *schema_id,
                                 struct vault_schema_def *out )
{
    /* 1. Target vault schemas */
    if (vault_is_windows_vault( vault_guid ))
    {
        if (IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_PASSWORD ) ||
            IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_CERTIFICATE ) ||
            IsEqualGUID( schema_id, &VAULT_SCHEMA_WINDOWS_EXTENDED ))
        {
            return build_builtin_schema( schema_id, out ) ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
        }
    }
    else if (!IsEqualGUID( vault_guid, &VAULT_GUID_NULL ))
    {
        if (read_custom_schema_from_reg( vault_guid, FALSE, schema_id, out ))
            return ERROR_SUCCESS;
    }

    /* 2. System Schema Vault fallback */
    if (IsEqualGUID( schema_id, &VAULT_SCHEMA_WEB_PASSWORD ) ||
        IsEqualGUID( schema_id, &VAULT_SCHEMA_SECURE_NOTE ) ||
        IsEqualGUID( schema_id, &VAULT_SCHEMA_CRED_PICKER ))
    {
        return build_builtin_schema( schema_id, out ) ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
    }

    if (read_custom_schema_from_reg( &VAULT_GUID_NULL, TRUE, schema_id, out ))
        return ERROR_SUCCESS;

    return ERROR_NOT_FOUND;
}

DWORD vault_store_find_schema( const GUID *vault_guid, const GUID *schema_id,
                               struct vault_schema_def *out )
{
    HANDLE lock = lock_store();
    DWORD err = find_schema_locked( vault_guid, schema_id, out );
    unlock_store( lock );
    return err;
}

DWORD vault_store_create_schema( const GUID *vault_guid, BOOL is_system,
                                 const struct vault_schema_def *def )
{
    HANDLE lock = lock_store();
    struct vault_schema_def existing;
    struct byte_writer w = { 0 };
    HKEY hkey = NULL;
    WCHAR guid_str[40];
    DWORD err = ERROR_SUCCESS;

    if (vault_is_builtin_schema( &def->schema_id ))
    {
        err = ERROR_ALREADY_EXISTS;
        goto done;
    }

    if (read_custom_schema_from_reg( &VAULT_GUID_NULL, TRUE, &def->schema_id, &existing ))
    {
        vault_schema_def_free( &existing );
        err = ERROR_ALREADY_EXISTS;
        goto done;
    }

    if (!is_system && read_custom_schema_from_reg( vault_guid, FALSE, &def->schema_id, &existing ))
    {
        vault_schema_def_free( &existing );
        err = ERROR_ALREADY_EXISTS;
        goto done;
    }

    if (!serialize_schema( def, &w ))
    {
        err = ERROR_OUTOFMEMORY;
        goto done;
    }

    hkey = open_schemas_regkey( vault_guid, is_system, TRUE );
    if (!hkey)
    {
        err = ERROR_ACCESS_DENIED;
        goto done;
    }

    format_guid_w( &def->schema_id, guid_str );
    err = (DWORD)RegSetValueExW( hkey, guid_str, 0, REG_BINARY, w.buf, w.len );

done:
    if (hkey) RegCloseKey( hkey );
    bw_free( &w );
    unlock_store( lock );
    return err;
}

DWORD vault_store_delete_schema( const GUID *vault_guid, BOOL is_system,
                                 const GUID *schema_id )
{
    HANDLE lock = lock_store();
    HKEY hkey;
    WCHAR guid_str[40];
    LONG ret;
    DWORD err;

    if (vault_is_builtin_schema( schema_id ))
    {
        unlock_store( lock );
        return ERROR_NOT_SUPPORTED;
    }

    hkey = open_schemas_regkey( vault_guid, is_system, TRUE );
    if (!hkey)
    {
        unlock_store( lock );
        return ERROR_NOT_FOUND;
    }

    format_guid_w( schema_id, guid_str );
    ret = RegDeleteValueW( hkey, guid_str );
    RegCloseKey( hkey );
    unlock_store( lock );

    if (ret == ERROR_SUCCESS) err = ERROR_SUCCESS;
    else if (ret == ERROR_FILE_NOT_FOUND) err = ERROR_NOT_FOUND;
    else err = (DWORD)ret;
    return err;
}

static BOOL append_schema( struct vault_schema_def **arr, DWORD *count, DWORD *cap,
                           struct vault_schema_def *s )
{
    struct vault_schema_def *na;
    DWORD ncap;

    if (*count >= *cap)
    {
        ncap = *cap ? (*cap * 2) : 8;
        na = *arr ? HeapReAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, *arr, ncap * sizeof(*na) )
                  : HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, ncap * sizeof(*na) );
        if (!na) return FALSE;
        *arr = na;
        *cap = ncap;
    }
    (*arr)[(*count)++] = *s;
    memset( s, 0, sizeof(*s) );
    return TRUE;
}

static BOOL append_reg_schemas( const GUID *vault_guid, BOOL is_system,
                                struct vault_schema_def **arr, DWORD *count, DWORD *cap )
{
    HKEY hkey = open_schemas_regkey( vault_guid, is_system, FALSE );
    DWORD idx = 0;

    if (!hkey) return TRUE;

    for (;;)
    {
        WCHAR name[64];
        DWORD name_len = ARRAY_SIZE(name), type = 0, data_len = 0;
        LONG ret;

        ret = RegEnumValueW( hkey, idx, name, &name_len, NULL, &type, NULL, &data_len );
        if (ret == ERROR_NO_MORE_ITEMS) break;
        idx++;
        if (ret != ERROR_SUCCESS || type != REG_BINARY || data_len == 0) continue;

        {
            BYTE *buf = HeapAlloc( GetProcessHeap(), 0, data_len );
            struct vault_schema_def def;
            if (!buf)
            {
                RegCloseKey( hkey );
                return FALSE;
            }
            name_len = ARRAY_SIZE(name);
            if (RegEnumValueW( hkey, idx - 1, name, &name_len, NULL, &type, buf, &data_len ) == ERROR_SUCCESS &&
                deserialize_schema( buf, data_len, &def ))
            {
                if (!append_schema( arr, count, cap, &def ))
                {
                    vault_schema_def_free( &def );
                    HeapFree( GetProcessHeap(), 0, buf );
                    RegCloseKey( hkey );
                    return FALSE;
                }
            }
            HeapFree( GetProcessHeap(), 0, buf );
        }
    }

    RegCloseKey( hkey );
    return TRUE;
}

DWORD vault_store_enum_schemas( const GUID *vault_guid, BOOL is_system,
                                struct vault_schema_def **out_arr, DWORD *out_count )
{
    HANDLE lock = lock_store();
    struct vault_schema_def *arr = NULL, tmp;
    DWORD count = 0, cap = 0, i;
    BOOL ok = TRUE;

    *out_arr = NULL;
    *out_count = 0;

    if (is_system)
    {
        static const GUID * const sys_guids[] =
        {
            &VAULT_SCHEMA_WEB_PASSWORD,
            &VAULT_SCHEMA_SECURE_NOTE,
            &VAULT_SCHEMA_CRED_PICKER
        };
        for (i = 0; i < ARRAY_SIZE(sys_guids) && ok; i++)
        {
            ok = build_builtin_schema( sys_guids[i], &tmp ) && append_schema( &arr, &count, &cap, &tmp );
            if (!ok) vault_schema_def_free( &tmp );
        }
        if (ok)
            ok = append_reg_schemas( &VAULT_GUID_NULL, TRUE, &arr, &count, &cap );
    }
    else if (vault_is_windows_vault( vault_guid ))
    {
        static const GUID * const win_guids[] =
        {
            &VAULT_SCHEMA_WINDOWS_PASSWORD,
            &VAULT_SCHEMA_WINDOWS_CERTIFICATE,
            &VAULT_SCHEMA_WINDOWS_EXTENDED
        };
        for (i = 0; i < ARRAY_SIZE(win_guids) && ok; i++)
        {
            ok = build_builtin_schema( win_guids[i], &tmp ) && append_schema( &arr, &count, &cap, &tmp );
            if (!ok) vault_schema_def_free( &tmp );
        }
    }
    else
    {
        static const GUID * const sys_guids[] =
        {
            &VAULT_SCHEMA_WEB_PASSWORD,
            &VAULT_SCHEMA_SECURE_NOTE,
            &VAULT_SCHEMA_CRED_PICKER
        };
        ok = append_reg_schemas( vault_guid, FALSE, &arr, &count, &cap );
        for (i = 0; i < ARRAY_SIZE(sys_guids) && ok; i++)
        {
            ok = build_builtin_schema( sys_guids[i], &tmp ) && append_schema( &arr, &count, &cap, &tmp );
            if (!ok) vault_schema_def_free( &tmp );
        }
        if (ok)
            ok = append_reg_schemas( &VAULT_GUID_NULL, TRUE, &arr, &count, &cap );
    }

    unlock_store( lock );

    if (!ok)
    {
        for (i = 0; i < count; i++) vault_schema_def_free( &arr[i] );
        HeapFree( GetProcessHeap(), 0, arr );
        return ERROR_OUTOFMEMORY;
    }

    *out_arr = arr;
    *out_count = count;
    return ERROR_SUCCESS;
}

/* DPAPI item encryption helpers */
static void make_item_entropy( const GUID *vault_guid, BYTE buf[32] )
{
    memcpy( buf, "WineVaultItemV1!", 16 );
    memcpy( buf + 16, vault_guid, sizeof(GUID) );
}

DWORD vault_store_put_item( const GUID *vault_guid, const struct vault_schema_def *schema,
                            const struct vault_item_rec *rec )
{
    HANDLE lock = lock_store();
    WCHAR key_hex[65];
    struct byte_writer w = { 0 };
    BYTE entropy_buf[32];
    DATA_BLOB in_blob, entropy_blob, enc_blob = { 0, NULL };
    HKEY hkey = NULL;
    DWORD err = ERROR_SUCCESS;

    if (!compute_primary_key_hex( schema,
                                  rec->has_resource ? &rec->resource : NULL,
                                  &rec->identity,
                                  rec->has_package_sid ? &rec->package_sid : NULL,
                                  key_hex ))
    {
        err = ERROR_INTERNAL_ERROR;
        goto done;
    }

    if (!serialize_item( rec, &w ))
    {
        err = ERROR_OUTOFMEMORY;
        goto done;
    }

    make_item_entropy( vault_guid, entropy_buf );
    in_blob.cbData = w.len;
    in_blob.pbData = w.buf;
    entropy_blob.cbData = sizeof(entropy_buf);
    entropy_blob.pbData = entropy_buf;

    if (!CryptProtectDataNoUI( &in_blob, L"WineVaultItem", &entropy_blob, NULL, NULL,
                               CRYPTPROTECT_UI_FORBIDDEN, NULL, 0, &enc_blob ))
    {
        err = GetLastError();
        if (!err) err = ERROR_INTERNAL_ERROR;
        goto done;
    }

    hkey = open_items_regkey( vault_guid, TRUE );
    if (!hkey)
    {
        err = ERROR_ACCESS_DENIED;
        goto done;
    }

    err = (DWORD)RegSetValueExW( hkey, key_hex, 0, REG_BINARY, enc_blob.pbData, enc_blob.cbData );

done:
    if (hkey) RegCloseKey( hkey );
    if (enc_blob.pbData) LocalFree( enc_blob.pbData );
    bw_free( &w );
    unlock_store( lock );
    return err;
}

static BOOL decrypt_and_parse_item( const GUID *vault_guid, const BYTE *enc_data, DWORD enc_len,
                                    struct vault_item_rec *out )
{
    BYTE entropy_buf[32];
    DATA_BLOB in_blob, entropy_blob, plain_blob = { 0, NULL };
    BOOL ok;

    make_item_entropy( vault_guid, entropy_buf );
    in_blob.cbData = enc_len;
    in_blob.pbData = (BYTE *)enc_data;
    entropy_blob.cbData = sizeof(entropy_buf);
    entropy_blob.pbData = entropy_buf;

    if (!CryptUnprotectDataNoUI( &in_blob, NULL, &entropy_blob, NULL, NULL,
                                 CRYPTPROTECT_UI_FORBIDDEN, NULL, 0, &plain_blob ))
        return FALSE;

    ok = deserialize_item( plain_blob.pbData, plain_blob.cbData, out );
    if (plain_blob.pbData)
    {
        SecureZeroMemory( plain_blob.pbData, plain_blob.cbData );
        LocalFree( plain_blob.pbData );
    }
    return ok;
}

DWORD vault_store_get_item( const GUID *vault_guid, const struct vault_schema_def *schema,
                            const struct vault_elem_val *resource,
                            const struct vault_elem_val *identity,
                            const struct vault_elem_val *package_sid,
                            struct vault_item_rec *out )
{
    HANDLE lock = lock_store();
    WCHAR key_hex[65];
    HKEY hkey = NULL;
    DWORD type = 0, size = 0;
    BYTE *buf = NULL;
    DWORD err = ERROR_NOT_FOUND;

    if (!compute_primary_key_hex( schema, resource, identity, package_sid, key_hex ))
    {
        err = ERROR_INTERNAL_ERROR;
        goto done;
    }

    hkey = open_items_regkey( vault_guid, FALSE );
    if (!hkey) goto done;

    if (RegQueryValueExW( hkey, key_hex, NULL, &type, NULL, &size ) != ERROR_SUCCESS ||
        type != REG_BINARY || size == 0)
        goto done;

    buf = HeapAlloc( GetProcessHeap(), 0, size );
    if (!buf)
    {
        err = ERROR_OUTOFMEMORY;
        goto done;
    }

    if (RegQueryValueExW( hkey, key_hex, NULL, &type, buf, &size ) == ERROR_SUCCESS &&
        type == REG_BINARY &&
        decrypt_and_parse_item( vault_guid, buf, size, out ))
    {
        err = ERROR_SUCCESS;
    }

done:
    if (buf) HeapFree( GetProcessHeap(), 0, buf );
    if (hkey) RegCloseKey( hkey );
    unlock_store( lock );
    return err;
}

DWORD vault_store_remove_item( const GUID *vault_guid, const struct vault_schema_def *schema,
                               const struct vault_elem_val *resource,
                               const struct vault_elem_val *identity,
                               const struct vault_elem_val *package_sid )
{
    HANDLE lock = lock_store();
    WCHAR key_hex[65];
    HKEY hkey;
    LONG ret;
    DWORD err;

    if (!compute_primary_key_hex( schema, resource, identity, package_sid, key_hex ))
    {
        unlock_store( lock );
        return ERROR_INTERNAL_ERROR;
    }

    hkey = open_items_regkey( vault_guid, TRUE );
    if (!hkey)
    {
        unlock_store( lock );
        return ERROR_NOT_FOUND;
    }

    ret = RegDeleteValueW( hkey, key_hex );
    RegCloseKey( hkey );
    unlock_store( lock );

    if (ret == ERROR_SUCCESS) err = ERROR_SUCCESS;
    else if (ret == ERROR_FILE_NOT_FOUND) err = ERROR_NOT_FOUND;
    else err = (DWORD)ret;
    return err;
}

DWORD vault_store_enum_items( const GUID *vault_guid, struct vault_item_rec **out_arr,
                              DWORD *out_count )
{
    HANDLE lock = lock_store();
    HKEY hkey = open_items_regkey( vault_guid, FALSE );
    struct vault_item_rec *arr = NULL;
    DWORD count = 0, cap = 0, idx = 0, i;
    DWORD err = ERROR_SUCCESS;

    *out_arr = NULL;
    *out_count = 0;

    if (!hkey)
    {
        unlock_store( lock );
        return ERROR_SUCCESS;
    }

    for (;;)
    {
        WCHAR name[96];
        DWORD name_len = ARRAY_SIZE(name), type = 0, data_len = 0;
        LONG ret;

        ret = RegEnumValueW( hkey, idx, name, &name_len, NULL, &type, NULL, &data_len );
        if (ret == ERROR_NO_MORE_ITEMS) break;
        idx++;
        if (ret != ERROR_SUCCESS || type != REG_BINARY || data_len == 0) continue;

        {
            BYTE *buf = HeapAlloc( GetProcessHeap(), 0, data_len );
            struct vault_item_rec rec;
            if (!buf) { err = ERROR_OUTOFMEMORY; break; }

            name_len = ARRAY_SIZE(name);
            if (RegEnumValueW( hkey, idx - 1, name, &name_len, NULL, &type, buf, &data_len ) == ERROR_SUCCESS &&
                decrypt_and_parse_item( vault_guid, buf, data_len, &rec ))
            {
                if (count >= cap)
                {
                    DWORD ncap = cap ? cap * 2 : 8;
                    struct vault_item_rec *na = arr
                        ? HeapReAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, arr, ncap * sizeof(*na) )
                        : HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, ncap * sizeof(*na) );
                    if (!na)
                    {
                        vault_item_rec_free( &rec );
                        HeapFree( GetProcessHeap(), 0, buf );
                        err = ERROR_OUTOFMEMORY;
                        break;
                    }
                    arr = na;
                    cap = ncap;
                }
                arr[count++] = rec;
            }
            HeapFree( GetProcessHeap(), 0, buf );
        }
    }

    RegCloseKey( hkey );
    unlock_store( lock );

    if (err != ERROR_SUCCESS)
    {
        for (i = 0; i < count; i++) vault_item_rec_free( &arr[i] );
        HeapFree( GetProcessHeap(), 0, arr );
        return err;
    }

    *out_arr = arr;
    *out_count = count;
    return ERROR_SUCCESS;
}
