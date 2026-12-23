/*
 * Credential Vault Client Library (vaultcli.dll)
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
#include <stddef.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"
#include "roapi.h"
#include "vaultcli_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(vaultcli);

/* Compile-time ABI layout verification (both i386 and x86-64) */
C_ASSERT(sizeof(VAULT_ITEM_DATA) == 24);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_DATA, Type) == 0);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_DATA, Data) == 8);

C_ASSERT(sizeof(VAULT_ITEM_ELEMENT) == 32);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT, SchemaElementId) == 0);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT, Type) == 8);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT, Data) == 16);

C_ASSERT(sizeof(VAULT_ITEM_ELEMENT_SCHEMA) == 16);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_SCHEMA, SchemaElementId) == 0);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_SCHEMA, Type) == 4);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_SCHEMA, Encryption) == 8);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_SCHEMA, Flags) == 12);

#ifdef _WIN64
C_ASSERT(sizeof(VAULT_BYTE_BUFFER) == 16);
C_ASSERT(FIELD_OFFSET(VAULT_BYTE_BUFFER, Value) == 8);
C_ASSERT(sizeof(VAULT_ITEM_ELEMENT_ATTRIBUTE) == 32);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_ATTRIBUTE, Flags) == 8);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_ATTRIBUTE, Data) == 16);
C_ASSERT(sizeof(VAULT_ITEM_W) == 80);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pszCredentialFriendlyName) == 0x10);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pResourceElement) == 0x18);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pIdentityElement) == 0x20);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pAuthenticatorElement) == 0x28);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pPackageSid) == 0x30);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, LastModified) == 0x38);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, dwFlags) == 0x40);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, dwPropertiesCount) == 0x44);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pPropertyElements) == 0x48);
C_ASSERT(sizeof(VAULT_ITEM_TYPE) == 64);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_TYPE, PropertiesCount) == 0x30);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_TYPE, Properties) == 0x38);
C_ASSERT(sizeof(VAULT_INFORMATION) == 24);
C_ASSERT(FIELD_OFFSET(VAULT_INFORMATION, Info) == 8);
#else
C_ASSERT(sizeof(VAULT_BYTE_BUFFER) == 8);
C_ASSERT(FIELD_OFFSET(VAULT_BYTE_BUFFER, Value) == 4);
C_ASSERT(sizeof(VAULT_ITEM_ELEMENT_ATTRIBUTE) == 16);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_ATTRIBUTE, Flags) == 4);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_ELEMENT_ATTRIBUTE, Data) == 8);
C_ASSERT(sizeof(VAULT_ITEM_W) == 56);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pszCredentialFriendlyName) == 0x10);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pResourceElement) == 0x14);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pIdentityElement) == 0x18);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pAuthenticatorElement) == 0x1c);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pPackageSid) == 0x20);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, LastModified) == 0x24);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, dwFlags) == 0x2c);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, dwPropertiesCount) == 0x30);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_W, pPropertyElements) == 0x34);
C_ASSERT(sizeof(VAULT_ITEM_TYPE) == 40);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_TYPE, PropertiesCount) == 0x20);
C_ASSERT(FIELD_OFFSET(VAULT_ITEM_TYPE, Properties) == 0x24);
C_ASSERT(sizeof(VAULT_INFORMATION) == 20);
C_ASSERT(FIELD_OFFSET(VAULT_INFORMATION, Info) == 4);
#endif

/* Open vault handle table (1..0xfffe so idx+1 never overflows 16 bits or collides with INVALID_HANDLE_VALUE) */
#define MAX_VAULT_HANDLES 65534

struct vault_handle_slot
{
    BOOL  in_use;
    WORD  gen;
    GUID  vault_guid;
    DWORD open_flags;
};

static CRITICAL_SECTION handle_cs;
static CRITICAL_SECTION_DEBUG handle_cs_debug =
{
    0, 0, &handle_cs,
    { &handle_cs_debug.ProcessLocksList, &handle_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": handle_cs") }
};
static CRITICAL_SECTION handle_cs = { &handle_cs_debug, -1, 0, 0, 0, 0 };

static struct vault_handle_slot *handle_slots;
static DWORD handle_slots_cap;

static HVAULT make_hvault( DWORD idx, WORD gen )
{
    return (HVAULT)(ULONG_PTR)(((ULONG_PTR)gen << 16) | (idx + 1));
}

static DWORD alloc_vault_handle( const GUID *vault_guid, DWORD open_flags, HVAULT *out )
{
    DWORD i, open_for_vault = 0, free_idx = (DWORD)-1;

    EnterCriticalSection( &handle_cs );

    for (i = 0; i < handle_slots_cap; i++)
    {
        if (handle_slots[i].in_use)
        {
            if (IsEqualGUID( &handle_slots[i].vault_guid, vault_guid ))
                open_for_vault++;
        }
        else if (free_idx == (DWORD)-1)
        {
            free_idx = i;
        }
    }

    if (open_for_vault >= MAX_VAULT_HANDLES)
    {
        LeaveCriticalSection( &handle_cs );
        return ERROR_OUTOFMEMORY;
    }

    if (free_idx == (DWORD)-1)
    {
        DWORD new_cap = handle_slots_cap ? handle_slots_cap * 2 : 16;
        struct vault_handle_slot *ns;
        if (new_cap > MAX_VAULT_HANDLES) new_cap = MAX_VAULT_HANDLES;
        if (handle_slots_cap >= new_cap)
        {
            LeaveCriticalSection( &handle_cs );
            return ERROR_OUTOFMEMORY;
        }
        ns = handle_slots
            ? HeapReAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, handle_slots, new_cap * sizeof(*ns) )
            : HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, new_cap * sizeof(*ns) );
        if (!ns)
        {
            LeaveCriticalSection( &handle_cs );
            return ERROR_OUTOFMEMORY;
        }
        handle_slots = ns;
        free_idx = handle_slots_cap;
        handle_slots_cap = new_cap;
    }

    handle_slots[free_idx].in_use = TRUE;
    handle_slots[free_idx].gen++;
    if (handle_slots[free_idx].gen == 0) handle_slots[free_idx].gen = 1;
    handle_slots[free_idx].vault_guid = *vault_guid;
    handle_slots[free_idx].open_flags = open_flags;

    *out = make_hvault( free_idx, handle_slots[free_idx].gen );
    LeaveCriticalSection( &handle_cs );
    return ERROR_SUCCESS;
}

static BOOL lookup_vault_handle( HVAULT handle, GUID *vault_guid_out )
{
    ULONG_PTR raw = (ULONG_PTR)handle;
    DWORD idx;
    WORD gen;
    BOOL ok = FALSE;

    if (!handle || handle == INVALID_HANDLE_VALUE) return FALSE;
    idx = (DWORD)((raw & 0xffff) - 1);
    gen = (WORD)((raw >> 16) & 0xffff);
    if (make_hvault( idx, gen ) != handle) return FALSE;

    EnterCriticalSection( &handle_cs );
    if (idx < handle_slots_cap && handle_slots[idx].in_use && handle_slots[idx].gen == gen)
    {
        if (vault_guid_out) *vault_guid_out = handle_slots[idx].vault_guid;
        ok = TRUE;
    }
    LeaveCriticalSection( &handle_cs );
    return ok;
}

static BOOL close_vault_handle( HVAULT handle )
{
    ULONG_PTR raw = (ULONG_PTR)handle;
    DWORD idx;
    WORD gen;
    BOOL ok = FALSE;

    if (!handle || handle == INVALID_HANDLE_VALUE) return FALSE;
    idx = (DWORD)((raw & 0xffff) - 1);
    gen = (WORD)((raw >> 16) & 0xffff);
    if (make_hvault( idx, gen ) != handle) return FALSE;

    EnterCriticalSection( &handle_cs );
    if (idx < handle_slots_cap && handle_slots[idx].in_use && handle_slots[idx].gen == gen)
    {
        handle_slots[idx].in_use = FALSE;
        ok = TRUE;
    }
    LeaveCriticalSection( &handle_cs );
    return ok;
}

static DWORD resolve_schema_handle( HVAULT handle, GUID *vault_guid_out )
{
    if (!handle || handle == INVALID_HANDLE_VALUE)
    {
        *vault_guid_out = VAULT_GUID_NULL;
        return ERROR_SUCCESS;
    }
    if (!lookup_vault_handle( handle, vault_guid_out ))
        return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/* Two-pass single-contiguous-block packer (guarantees single VaultFree() zeroes & frees everything) */
struct pack_ctx
{
    BYTE  *base;
    SIZE_T pos;
};

static void *pack_alloc( struct pack_ctx *ctx, SIZE_T size, SIZE_T align )
{
    SIZE_T aligned = (ctx->pos + (align - 1)) & ~(align - 1);
    void *ptr = ctx->base ? (ctx->base + aligned) : NULL;
    ctx->pos = aligned + size;
    return ptr;
}

static WCHAR *pack_wstr( struct pack_ctx *ctx, const WCHAR *s )
{
    SIZE_T bytes;
    WCHAR *dst;

    if (!s) return NULL;
    bytes = (wcslen( s ) + 1) * sizeof(WCHAR);
    dst = pack_alloc( ctx, bytes, sizeof(WCHAR) );
    if (dst) memcpy( dst, s, bytes );
    return dst;
}

static BYTE *pack_bytes( struct pack_ctx *ctx, const BYTE *src, DWORD len, SIZE_T align )
{
    BYTE *dst;

    if (len == 0) return NULL;
    dst = pack_alloc( ctx, len, align );
    if (dst) memcpy( dst, src, len );
    return dst;
}

static void pack_schema_fields( struct pack_ctx *ctx, const struct vault_schema_def *src,
                                VAULT_ITEM_TYPE *dst )
{
    WCHAR *name = pack_wstr( ctx, src->friendly_name ? src->friendly_name : L"" );
    VAULT_ITEM_ELEMENT_SCHEMA *res = NULL, *ident, *auth, *props = NULL;

    if (src->has_resource)
    {
        res = pack_alloc( ctx, sizeof(*res), 4 );
        if (res) *res = src->resource;
    }
    ident = pack_alloc( ctx, sizeof(*ident), 4 );
    if (ident) *ident = src->identity;

    auth = pack_alloc( ctx, sizeof(*auth), 4 );
    if (auth) *auth = src->authenticator;

    if (src->properties_count > 0)
    {
        props = pack_alloc( ctx, src->properties_count * sizeof(*props), 4 );
        if (props)
            memcpy( props, src->properties, src->properties_count * sizeof(*props) );
    }

    if (dst)
    {
        dst->SchemaId = src->schema_id;
        dst->FriendlyName = name;
        dst->Resource = res;
        dst->Identity = ident;
        dst->Authenticator = auth;
        dst->PropertiesCount = src->properties_count;
        dst->Properties = props;
    }
}

static PVAULT_ITEM_TYPE pack_schema_array( const struct vault_schema_def *arr, DWORD count )
{
    struct pack_ctx ctx = { NULL, 0 };
    VAULT_ITEM_TYPE *out;
    DWORD i;

    if (count == 0) return NULL;

    /* Pass 1: measure */
    pack_alloc( &ctx, count * sizeof(VAULT_ITEM_TYPE), 8 );
    for (i = 0; i < count; i++)
        pack_schema_fields( &ctx, &arr[i], NULL );

    out = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, ctx.pos );
    if (!out) return NULL;

    /* Pass 2: write */
    ctx.base = (BYTE *)out;
    ctx.pos = 0;
    pack_alloc( &ctx, count * sizeof(VAULT_ITEM_TYPE), 8 );
    for (i = 0; i < count; i++)
        pack_schema_fields( &ctx, &arr[i], &out[i] );

    return out;
}

static void pack_elem_payload( struct pack_ctx *ctx, const struct vault_elem_val *src,
                               VAULT_ITEM_ELEMENT *dst )
{
    if (dst)
    {
        memset( dst, 0, sizeof(*dst) );
        dst->SchemaElementId = src->id;
        dst->Type = src->type;
    }

    switch (src->type)
    {
    case VaultElementType_Boolean:
        if (dst) dst->Data.Boolean = src->u.boolean_val;
        break;
    case VaultElementType_Short:
        if (dst) dst->Data.Short = src->u.short_val;
        break;
    case VaultElementType_UnsignedShort:
        if (dst) dst->Data.UnsignedShort = src->u.ushort_val;
        break;
    case VaultElementType_Int:
        if (dst) dst->Data.Int = src->u.int_val;
        break;
    case VaultElementType_UnsignedInt:
        if (dst) dst->Data.UnsignedInt = src->u.uint_val;
        break;
    case VaultElementType_Double:
        if (dst) dst->Data.Double = src->u.double_val;
        break;
    case VaultElementType_Guid:
        if (dst) dst->Data.Guid = src->u.guid_val;
        break;
    case VaultElementType_String:
    {
        WCHAR *s = pack_wstr( ctx, src->u.str_val ? src->u.str_val : L"" );
        if (dst) dst->Data.String = s;
        break;
    }
    case VaultElementType_ByteArray:
    case VaultElementType_ProtectedArray:
    {
        BYTE *b = pack_bytes( ctx, src->u.bytes_val.data, src->u.bytes_val.len, 1 );
        if (dst)
        {
            if (src->type == VaultElementType_ByteArray)
            {
                dst->Data.ByteArray.Length = src->u.bytes_val.len;
                dst->Data.ByteArray.Value = b;
            }
            else
            {
                dst->Data.ProtectedArray.Length = src->u.bytes_val.len;
                dst->Data.ProtectedArray.Value = b;
            }
        }
        break;
    }
    case VaultElementType_Attribute:
    {
        VAULT_ITEM_ELEMENT_ATTRIBUTE *attr = pack_alloc( ctx, sizeof(*attr), sizeof(void *) );
        WCHAR *name = pack_wstr( ctx, src->u.attr_val.name ? src->u.attr_val.name : L"" );
        BYTE *data = pack_bytes( ctx, src->u.attr_val.data, src->u.attr_val.len, 1 );
        if (attr)
        {
            attr->Name = name;
            attr->Flags = src->u.attr_val.flags;
            attr->Data.Length = src->u.attr_val.len;
            attr->Data.Value = data;
        }
        if (dst) dst->Data.Attribute = attr;
        break;
    }
    case VaultElementType_Sid:
    {
        BYTE *sid = pack_bytes( ctx, src->u.sid_val.data, src->u.sid_val.len, 4 );
        if (dst) dst->Data.Sid = (PSID)sid;
        break;
    }
    default:
        break;
    }
}

static void pack_item_fields( struct pack_ctx *ctx, const struct vault_item_rec *src,
                              BOOL include_auth, VAULT_ITEM_W *dst )
{
    WCHAR *fname = src->friendly_name ? pack_wstr( ctx, src->friendly_name ) : NULL;
    VAULT_ITEM_ELEMENT *res = NULL, *ident, *auth = NULL, *psid = NULL, *props = NULL;
    DWORD i;

    if (src->has_resource)
    {
        res = pack_alloc( ctx, sizeof(*res), 8 );
        pack_elem_payload( ctx, &src->resource, res );
    }

    ident = pack_alloc( ctx, sizeof(*ident), 8 );
    pack_elem_payload( ctx, &src->identity, ident );

    if (include_auth)
    {
        auth = pack_alloc( ctx, sizeof(*auth), 8 );
        pack_elem_payload( ctx, &src->authenticator, auth );
    }

    if (src->has_package_sid)
    {
        psid = pack_alloc( ctx, sizeof(*psid), 8 );
        pack_elem_payload( ctx, &src->package_sid, psid );
    }

    if (src->properties_count > 0)
    {
        props = pack_alloc( ctx, src->properties_count * sizeof(*props), 8 );
        for (i = 0; i < src->properties_count; i++)
            pack_elem_payload( ctx, &src->properties[i], props ? &props[i] : NULL );
    }

    if (dst)
    {
        dst->SchemaId = src->schema_id;
        dst->pszCredentialFriendlyName = fname;
        dst->pResourceElement = res;
        dst->pIdentityElement = ident;
        dst->pAuthenticatorElement = auth;
        dst->pPackageSid = psid;
        dst->LastModified = src->last_modified;
        dst->dwFlags = src->flags;
        dst->dwPropertiesCount = src->properties_count;
        dst->pPropertyElements = props;
    }
}

static PVAULT_ITEM_W pack_item_array( const struct vault_item_rec *arr, DWORD count, BOOL include_auth )
{
    struct pack_ctx ctx = { NULL, 0 };
    VAULT_ITEM_W *out;
    DWORD i;

    if (count == 0) return NULL;

    /* Pass 1: measure */
    pack_alloc( &ctx, count * sizeof(VAULT_ITEM_W), 8 );
    for (i = 0; i < count; i++)
        pack_item_fields( &ctx, &arr[i], include_auth, NULL );

    out = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, ctx.pos );
    if (!out) return NULL;

    /* Pass 2: write */
    ctx.base = (BYTE *)out;
    ctx.pos = 0;
    pack_alloc( &ctx, count * sizeof(VAULT_ITEM_W), 8 );
    for (i = 0; i < count; i++)
        pack_item_fields( &ctx, &arr[i], include_auth, &out[i] );

    return out;
}

/***********************************************************************
 *      VaultFree (vaultcli.@)
 */
VOID WINAPI VaultFree( PVOID Memory )
{
    SIZE_T sz;

    TRACE( "(%p)\n", Memory );

    if (!Memory) return;

    sz = HeapSize( GetProcessHeap(), 0, Memory );
    if (sz != (SIZE_T)-1)
        SecureZeroMemory( Memory, sz );
    HeapFree( GetProcessHeap(), 0, Memory );
}

/***********************************************************************
 *      VaultEnumerateVaults (vaultcli.@)
 */
DWORD WINAPI VaultEnumerateVaults( DWORD Flags, PDWORD VaultsCount, LPGUID *VaultGuids )
{
    GUID *guids;

    TRACE( "(%#lx, %p, %p)\n", Flags, VaultsCount, VaultGuids );

    if (!VaultsCount || !VaultGuids || Flags != 0)
        return ERROR_INVALID_PARAMETER;

    guids = HeapAlloc( GetProcessHeap(), 0, 2 * sizeof(GUID) );
    if (!guids) return ERROR_OUTOFMEMORY;

    guids[0] = VAULT_GUID_WEB;
    guids[1] = VAULT_GUID_WINDOWS;

    *VaultsCount = 2;
    *VaultGuids = guids;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      VaultOpenVault (vaultcli.@)
 */
DWORD WINAPI VaultOpenVault( LPGUID VaultGuid, DWORD Flags, PHVAULT VaultHandle )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_guid(VaultGuid), Flags, VaultHandle );

    if (!VaultGuid || !VaultHandle)
        return RPC_X_NULL_REF_POINTER;

    if (!vault_is_known_vault( VaultGuid ))
        return ERROR_NOT_FOUND;

    return alloc_vault_handle( VaultGuid, Flags, VaultHandle );
}

/***********************************************************************
 *      VaultCloseVault (vaultcli.@)
 */
DWORD WINAPI VaultCloseVault( PHVAULT VaultHandle )
{
    TRACE( "(%p)\n", VaultHandle );

    if (!VaultHandle)
        return RPC_X_NULL_REF_POINTER;

    if (!close_vault_handle( *VaultHandle ))
        return ERROR_INVALID_HANDLE;

    *VaultHandle = NULL;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      VaultGetInformation (vaultcli.@)
 */
DWORD WINAPI VaultGetInformation( HVAULT VaultHandle, DWORD Flags, PVAULT_INFORMATION Information )
{
    GUID vault_guid;
    const WCHAR *name;
    WCHAR *copy;

    TRACE( "(%p, %#lx, %p)\n", VaultHandle, Flags, Information );

    if (!Information)
        return RPC_X_NULL_REF_POINTER;

    if (!lookup_vault_handle( VaultHandle, &vault_guid ))
        return ERROR_INVALID_HANDLE;

    if (Flags != 0)
        return ERROR_INVALID_PARAMETER;

    switch (Information->Type)
    {
    case VaultInformation_Name:
        name = vault_is_windows_vault( &vault_guid ) ? L"Windows Vault" : L"Web Credentials";
        copy = HeapAlloc( GetProcessHeap(), 0, (wcslen( name ) + 1) * sizeof(WCHAR) );
        if (!copy) return ERROR_OUTOFMEMORY;
        wcscpy( copy, name );
        Information->Info.VaultName = copy;
        return ERROR_SUCCESS;

    case VaultInformation_Type:
        Information->Info.VaultType = vault_is_windows_vault( &vault_guid )
                                      ? VAULT_GUID_WINDOWS_TYPE : VAULT_GUID_WEB_TYPE;
        return ERROR_SUCCESS;

    case VaultInformation_Guid:
        Information->Info.VaultGuid = vault_guid;
        return ERROR_SUCCESS;

    case VaultInformation_Path:
        return vault_store_get_path( &vault_guid, &Information->Info.VaultPath );

    default:
        return ERROR_INVALID_PARAMETER;
    }
}

/***********************************************************************
 *      VaultCreateItemType (vaultcli.@)
 */
DWORD WINAPI VaultCreateItemType( HVAULT VaultHandle, VAULT_ITEM_TYPE Schema, DWORD Flags )
{
    GUID vault_guid;
    struct vault_schema_def def;
    BOOL is_system;
    DWORD err, i, j;

    TRACE( "(%p, %s, %#lx)\n", VaultHandle, debugstr_guid(&Schema.SchemaId), Flags );

    err = resolve_schema_handle( VaultHandle, &vault_guid );
    if (err != ERROR_SUCCESS) return err;

    if ((Flags & ~VAULT_SCHEMA_FLAG_SYSTEM) != 0)
        return ERROR_INVALID_PARAMETER;

    is_system = (Flags & VAULT_SCHEMA_FLAG_SYSTEM) != 0;
    if (IsEqualGUID( &vault_guid, &VAULT_GUID_NULL ) && !is_system)
        return ERROR_INVALID_PARAMETER;

    if (vault_is_windows_vault( &vault_guid ))
        return ERROR_NOT_SUPPORTED;

    if (IsEqualGUID( &Schema.SchemaId, &VAULT_GUID_NULL ))
        return ERROR_INVALID_PARAMETER;

    if (!Schema.FriendlyName || !Schema.FriendlyName[0])
        return ERROR_INVALID_PARAMETER;

    if (!Schema.Identity || !Schema.Authenticator)
        return ERROR_INVALID_PARAMETER;

    if (Schema.Identity->SchemaElementId != 0 &&
        Schema.Identity->SchemaElementId != VAULT_SCHEMA_ELEMENT_ID_IDENTITY)
        return ERROR_INVALID_PARAMETER;
    if (!vault_valid_schema_elem_type( Schema.Identity->Type ))
        return ERROR_INVALID_PARAMETER;

    if (Schema.Authenticator->SchemaElementId != 0 &&
        Schema.Authenticator->SchemaElementId != VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR)
        return ERROR_INVALID_PARAMETER;
    if (!vault_valid_schema_elem_type( Schema.Authenticator->Type ))
        return ERROR_INVALID_PARAMETER;
    if (Schema.Authenticator->Encryption != 0 || Schema.Authenticator->Flags != 0)
        return ERROR_INVALID_PARAMETER;

    if (Schema.Resource)
    {
        if (Schema.Resource->SchemaElementId != 0 &&
            Schema.Resource->SchemaElementId != VAULT_SCHEMA_ELEMENT_ID_RESOURCE)
            return ERROR_INVALID_PARAMETER;
        if (!vault_valid_schema_elem_type( Schema.Resource->Type ))
            return ERROR_INVALID_PARAMETER;
    }

    if (Schema.PropertiesCount > 0)
    {
        if (!Schema.Properties ||
            Schema.PropertiesCount > (VAULT_SCHEMA_ELEMENT_ID_APP_END - VAULT_SCHEMA_ELEMENT_ID_APP_START + 1))
            return ERROR_INVALID_PARAMETER;
        for (i = 0; i < Schema.PropertiesCount; i++)
        {
            DWORD pid = Schema.Properties[i].SchemaElementId;
            if (pid < VAULT_SCHEMA_ELEMENT_ID_APP_START || pid > VAULT_SCHEMA_ELEMENT_ID_APP_END)
                return ERROR_INVALID_PARAMETER;
            if (!vault_valid_schema_elem_type( Schema.Properties[i].Type ))
                return ERROR_INVALID_PARAMETER;
            for (j = 0; j < i; j++)
            {
                if (Schema.Properties[j].SchemaElementId == pid)
                    return ERROR_INVALID_PARAMETER;
            }
        }
    }

    memset( &def, 0, sizeof(def) );
    def.schema_id = Schema.SchemaId;
    def.friendly_name = HeapAlloc( GetProcessHeap(), 0, (wcslen( Schema.FriendlyName ) + 1) * sizeof(WCHAR) );
    if (!def.friendly_name) return ERROR_OUTOFMEMORY;
    wcscpy( def.friendly_name, Schema.FriendlyName );

    if (Schema.Resource)
    {
        def.has_resource = TRUE;
        def.resource = *Schema.Resource;
        def.resource.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_RESOURCE;
    }
    def.identity = *Schema.Identity;
    def.identity.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_IDENTITY;
    def.authenticator = *Schema.Authenticator;
    def.authenticator.SchemaElementId = VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR;

    if (Schema.PropertiesCount > 0)
    {
        def.properties_count = Schema.PropertiesCount;
        def.properties = HeapAlloc( GetProcessHeap(), 0,
                                    Schema.PropertiesCount * sizeof(VAULT_ITEM_ELEMENT_SCHEMA) );
        if (!def.properties)
        {
            vault_schema_def_free( &def );
            return ERROR_OUTOFMEMORY;
        }
        memcpy( def.properties, Schema.Properties,
                Schema.PropertiesCount * sizeof(VAULT_ITEM_ELEMENT_SCHEMA) );
    }

    err = vault_store_create_schema( &vault_guid, is_system, &def );
    vault_schema_def_free( &def );
    return err;
}

/***********************************************************************
 *      VaultDeleteItemType (vaultcli.@)
 */
DWORD WINAPI VaultDeleteItemType( HVAULT VaultHandle, LPGUID SchemaId, DWORD Flags )
{
    GUID vault_guid;
    BOOL is_system;
    DWORD err;

    TRACE( "(%p, %s, %#lx)\n", VaultHandle, debugstr_guid(SchemaId), Flags );

    err = resolve_schema_handle( VaultHandle, &vault_guid );
    if (err != ERROR_SUCCESS) return err;

    if (!SchemaId)
        return RPC_X_NULL_REF_POINTER;

    if ((Flags & ~VAULT_SCHEMA_FLAG_SYSTEM) != 0)
        return ERROR_INVALID_PARAMETER;

    is_system = (Flags & VAULT_SCHEMA_FLAG_SYSTEM) != 0;
    if (IsEqualGUID( &vault_guid, &VAULT_GUID_NULL ) && !is_system)
        return ERROR_INVALID_PARAMETER;

    return vault_store_delete_schema( &vault_guid, is_system, SchemaId );
}

/***********************************************************************
 *      VaultEnumerateItemTypes (vaultcli.@)
 */
DWORD WINAPI VaultEnumerateItemTypes( HVAULT VaultHandle, DWORD Flags, PDWORD Count,
                                      PVAULT_ITEM_TYPE *Schemas )
{
    GUID vault_guid;
    struct vault_schema_def *arr = NULL;
    DWORD count = 0, err, i;
    BOOL is_system;

    TRACE( "(%p, %#lx, %p, %p)\n", VaultHandle, Flags, Count, Schemas );

    if (!Count || !Schemas)
        return ERROR_INVALID_PARAMETER;

    err = resolve_schema_handle( VaultHandle, &vault_guid );
    if (err != ERROR_SUCCESS) return err;

    if ((Flags & ~VAULT_SCHEMA_FLAG_SYSTEM) != 0)
        return ERROR_INVALID_PARAMETER;

    is_system = (Flags & VAULT_SCHEMA_FLAG_SYSTEM) != 0;
    if (IsEqualGUID( &vault_guid, &VAULT_GUID_NULL ) && !is_system)
        return ERROR_INVALID_PARAMETER;

    err = vault_store_enum_schemas( &vault_guid, is_system, &arr, &count );
    if (err != ERROR_SUCCESS) return err;

    if (count == 0)
    {
        *Count = 0;
        *Schemas = NULL;
    }
    else
    {
        PVAULT_ITEM_TYPE packed = pack_schema_array( arr, count );
        if (!packed) err = ERROR_OUTOFMEMORY;
        else
        {
            *Count = count;
            *Schemas = packed;
        }
    }

    for (i = 0; i < count; i++) vault_schema_def_free( &arr[i] );
    HeapFree( GetProcessHeap(), 0, arr );
    return err;
}

/***********************************************************************
 *      VaultGetItemType (vaultcli.@)
 */
DWORD WINAPI VaultGetItemType( HVAULT VaultHandle, LPGUID SchemaId, DWORD Flags,
                               PVAULT_ITEM_TYPE *Schema )
{
    GUID vault_guid;
    struct vault_schema_def def;
    PVAULT_ITEM_TYPE packed;
    DWORD err;

    TRACE( "(%p, %s, %#lx, %p)\n", VaultHandle, debugstr_guid(SchemaId), Flags, Schema );

    if (!Schema)
        return ERROR_INVALID_PARAMETER;

    if (!lookup_vault_handle( VaultHandle, &vault_guid ))
        return ERROR_INVALID_HANDLE;

    if (!SchemaId)
        return RPC_X_NULL_REF_POINTER;

    if (Flags != 0)
        return ERROR_INVALID_PARAMETER;

    err = vault_store_find_schema( &vault_guid, SchemaId, &def );
    if (err != ERROR_SUCCESS) return err;

    packed = pack_schema_array( &def, 1 );
    vault_schema_def_free( &def );
    if (!packed) return ERROR_OUTOFMEMORY;

    *Schema = packed;
    return ERROR_SUCCESS;
}

static const VAULT_ITEM_ELEMENT_SCHEMA *find_schema_property( const struct vault_schema_def *schema,
                                                              VAULT_SCHEMA_ELEMENT_ID id )
{
    DWORD i;
    for (i = 0; i < schema->properties_count; i++)
    {
        if (schema->properties[i].SchemaElementId == id)
            return &schema->properties[i];
    }
    return NULL;
}

/***********************************************************************
 *      VaultAddItem (vaultcli.@)
 */
DWORD WINAPI VaultAddItem( HVAULT VaultHandle, PVAULT_ITEM_W Item, PVOID UsageData,
                           HWND hwndOwner, DWORD Flags )
{
    GUID vault_guid;
    struct vault_schema_def schema;
    struct vault_item_rec rec, existing;
    BOOL update_no_auth;
    DWORD err, i, j;

    TRACE( "(%p, %p, %p, %p, %#lx)\n", VaultHandle, Item, UsageData, hwndOwner, Flags );

    if (!lookup_vault_handle( VaultHandle, &vault_guid ))
        return ERROR_INVALID_HANDLE;

    if (!Item)
        return RPC_X_NULL_REF_POINTER;

    if ((Flags & ~0x00005021) != 0)
        return ERROR_INVALID_PARAMETER;

    if (UsageData != NULL)
        return ERROR_INVALID_PARAMETER;

    if (!Item->pIdentityElement)
        return ERROR_INVALID_PARAMETER;

    if ((Item->dwFlags & 0xffff0300) != 0)
        return ERROR_INVALID_PARAMETER;

    if (vault_is_windows_vault( &vault_guid ))
    {
        if (Item->pPackageSid != NULL)
            return ERROR_INVALID_PARAMETER;
        if (!Item->pResourceElement || Item->pResourceElement->Type != VaultElementType_String)
            return ERROR_INVALID_PARAMETER;
    }

    err = vault_store_find_schema( &vault_guid, &Item->SchemaId, &schema );
    if (err != ERROR_SUCCESS)
        return err;

    memset( &rec, 0, sizeof(rec) );
    rec.schema_id = Item->SchemaId;

    /* Validate Resource presence & type */
    if (schema.has_resource)
    {
        if (!Item->pResourceElement || Item->pResourceElement->Type != schema.resource.Type)
        {
            err = ERROR_INVALID_PARAMETER;
            goto done;
        }
        rec.has_resource = TRUE;
        if (!vault_elem_from_api( Item->pResourceElement, VAULT_SCHEMA_ELEMENT_ID_RESOURCE, &rec.resource ))
        {
            err = ERROR_INVALID_PARAMETER;
            goto done;
        }
    }
    else if (Item->pResourceElement != NULL)
    {
        err = ERROR_INVALID_PARAMETER;
        goto done;
    }

    /* Validate Identity type */
    if (Item->pIdentityElement->Type != schema.identity.Type ||
        !vault_elem_from_api( Item->pIdentityElement, VAULT_SCHEMA_ELEMENT_ID_IDENTITY, &rec.identity ))
    {
        err = ERROR_INVALID_PARAMETER;
        goto done;
    }

    /* Validate PackageSid */
    if (Item->pPackageSid)
    {
        if (Item->pPackageSid->Type != VaultElementType_Sid ||
            !vault_elem_from_api( Item->pPackageSid, VAULT_SCHEMA_ELEMENT_ID_PACKAGE_SID, &rec.package_sid ))
        {
            err = ERROR_INVALID_PARAMETER;
            goto done;
        }
        rec.has_package_sid = TRUE;
    }

    /* Validate Authenticator / VAULT_ADD_UPDATE_NO_AUTHENTICATOR */
    update_no_auth = (Flags & VAULT_ADD_UPDATE_NO_AUTHENTICATOR) != 0;
    if (update_no_auth)
    {
        if (Item->pAuthenticatorElement != NULL)
        {
            err = ERROR_INVALID_PARAMETER;
            goto done;
        }
        err = vault_store_get_item( &vault_guid, &schema,
                                    rec.has_resource ? &rec.resource : NULL,
                                    &rec.identity,
                                    rec.has_package_sid ? &rec.package_sid : NULL,
                                    &existing );
        if (err != ERROR_SUCCESS)
            goto done;

        if (!vault_elem_copy( &existing.authenticator, &rec.authenticator ))
        {
            vault_item_rec_free( &existing );
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        if (existing.flags & VAULT_ITEM_FLAG_PROTECTED_AUTH)
            rec.flags |= VAULT_ITEM_FLAG_PROTECTED_AUTH;
        vault_item_rec_free( &existing );
    }
    else
    {
        if (!Item->pAuthenticatorElement || Item->pAuthenticatorElement->Type != schema.authenticator.Type ||
            !vault_elem_from_api( Item->pAuthenticatorElement, VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR,
                                  &rec.authenticator ))
        {
            err = ERROR_INVALID_PARAMETER;
            goto done;
        }
        if (Flags & VAULT_ADD_ENCRYPTED_AUTHENTICATOR)
            rec.flags |= VAULT_ITEM_FLAG_PROTECTED_AUTH;
    }

    /* Validate Properties */
    if (Item->dwPropertiesCount > 0)
    {
        if (!Item->pPropertyElements || Item->dwPropertiesCount > schema.properties_count)
        {
            err = ERROR_INVALID_PARAMETER;
            goto done;
        }
        rec.properties = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY,
                                    Item->dwPropertiesCount * sizeof(struct vault_elem_val) );
        if (!rec.properties)
        {
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        for (i = 0; i < Item->dwPropertiesCount; i++)
        {
            const VAULT_ITEM_ELEMENT *pe = &Item->pPropertyElements[i];
            const VAULT_ITEM_ELEMENT_SCHEMA *ps = find_schema_property( &schema, pe->SchemaElementId );
            if (!ps || pe->Type != ps->Type)
            {
                err = ERROR_INVALID_PARAMETER;
                goto done;
            }
            for (j = 0; j < i; j++)
            {
                if (Item->pPropertyElements[j].SchemaElementId == pe->SchemaElementId)
                {
                    err = ERROR_INVALID_PARAMETER;
                    goto done;
                }
            }
            if (!vault_elem_from_api( pe, pe->SchemaElementId, &rec.properties[i] ))
            {
                err = ERROR_INVALID_PARAMETER;
                goto done;
            }
            rec.properties_count++;
        }
    }

    /* FriendlyName */
    if (Item->pszCredentialFriendlyName)
    {
        SIZE_T bytes = (wcslen( Item->pszCredentialFriendlyName ) + 1) * sizeof(WCHAR);
        rec.friendly_name = HeapAlloc( GetProcessHeap(), 0, bytes );
        if (!rec.friendly_name)
        {
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        memcpy( rec.friendly_name, Item->pszCredentialFriendlyName, bytes );
    }

    rec.flags |= (Item->dwFlags & ~VAULT_ITEM_FLAG_HAS_PACKAGE_SID);
    if (rec.has_package_sid)
        rec.flags |= VAULT_ITEM_FLAG_HAS_PACKAGE_SID;

    GetSystemTimeAsFileTime( &rec.last_modified );

    err = vault_store_put_item( &vault_guid, &schema, &rec );

done:
    vault_item_rec_free( &rec );
    vault_schema_def_free( &schema );
    return err;
}

static DWORD validate_lookup_key( const GUID *vault_guid, const struct vault_schema_def *schema,
                                  PVAULT_ITEM_ELEMENT Resource, PVAULT_ITEM_ELEMENT Identity,
                                  PVAULT_ITEM_ELEMENT PackageSid,
                                  struct vault_elem_val *res_out, BOOL *has_res_out,
                                  struct vault_elem_val *ident_out,
                                  struct vault_elem_val *sid_out, BOOL *has_sid_out )
{
    *has_res_out = FALSE;
    *has_sid_out = FALSE;

    if (vault_is_windows_vault( vault_guid ) && PackageSid != NULL)
        return ERROR_INVALID_PARAMETER;

    if (schema->has_resource)
    {
        if (!Resource || Resource->Type != schema->resource.Type)
            return ERROR_INVALID_PARAMETER;
        if (!vault_elem_from_api( Resource, VAULT_SCHEMA_ELEMENT_ID_RESOURCE, res_out ))
            return ERROR_INVALID_PARAMETER;
        *has_res_out = TRUE;
    }
    else if (Resource != NULL)
    {
        return ERROR_INVALID_PARAMETER;
    }

    if (Identity->Type != schema->identity.Type ||
        !vault_elem_from_api( Identity, VAULT_SCHEMA_ELEMENT_ID_IDENTITY, ident_out ))
    {
        if (*has_res_out) vault_elem_val_free( res_out );
        return ERROR_INVALID_PARAMETER;
    }

    if (PackageSid)
    {
        if (PackageSid->Type != VaultElementType_Sid ||
            !vault_elem_from_api( PackageSid, VAULT_SCHEMA_ELEMENT_ID_PACKAGE_SID, sid_out ))
        {
            if (*has_res_out) vault_elem_val_free( res_out );
            vault_elem_val_free( ident_out );
            return ERROR_INVALID_PARAMETER;
        }
        *has_sid_out = TRUE;
    }

    return ERROR_SUCCESS;
}

/***********************************************************************
 *      VaultGetItem (vaultcli.@)
 */
DWORD WINAPI VaultGetItem( HVAULT VaultHandle, LPGUID SchemaId, PVAULT_ITEM_ELEMENT Resource,
                           PVAULT_ITEM_ELEMENT Identity, PVAULT_ITEM_ELEMENT PackageSid,
                           HWND hwndOwner, DWORD Flags, PVAULT_ITEM_W *Item )
{
    GUID vault_guid;
    struct vault_schema_def schema;
    struct vault_elem_val res_val, ident_val, sid_val;
    BOOL has_res = FALSE, has_sid = FALSE;
    struct vault_item_rec rec;
    PVAULT_ITEM_W packed;
    DWORD err;

    TRACE( "(%p, %s, %p, %p, %p, %p, %#lx, %p)\n",
           VaultHandle, debugstr_guid(SchemaId), Resource, Identity, PackageSid, hwndOwner, Flags, Item );

    /* Critical client-side pre-check: *Item MUST be initialized to NULL */
    if (!Item || *Item != NULL)
        return ERROR_INVALID_PARAMETER;

    if (!lookup_vault_handle( VaultHandle, &vault_guid ))
        return ERROR_INVALID_HANDLE;

    if (!SchemaId || !Identity)
        return RPC_X_NULL_REF_POINTER;

    if (Flags != 0)
        return ERROR_INVALID_PARAMETER;

    err = vault_store_find_schema( &vault_guid, SchemaId, &schema );
    if (err != ERROR_SUCCESS)
        return err;

    err = validate_lookup_key( &vault_guid, &schema, Resource, Identity, PackageSid,
                               &res_val, &has_res, &ident_val, &sid_val, &has_sid );
    if (err != ERROR_SUCCESS)
    {
        vault_schema_def_free( &schema );
        return err;
    }

    err = vault_store_get_item( &vault_guid, &schema,
                                has_res ? &res_val : NULL,
                                &ident_val,
                                has_sid ? &sid_val : NULL,
                                &rec );

    if (has_res) vault_elem_val_free( &res_val );
    vault_elem_val_free( &ident_val );
    if (has_sid) vault_elem_val_free( &sid_val );
    vault_schema_def_free( &schema );

    if (err != ERROR_SUCCESS)
        return err;

    packed = pack_item_array( &rec, 1, TRUE );
    vault_item_rec_free( &rec );
    if (!packed) return ERROR_OUTOFMEMORY;

    *Item = packed;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      VaultEnumerateItems (vaultcli.@)
 */
DWORD WINAPI VaultEnumerateItems( HVAULT VaultHandle, DWORD Flags, PDWORD ItemsCount, PVOID *Items )
{
    GUID vault_guid;
    struct vault_item_rec *all = NULL, *visible = NULL;
    DWORD all_count = 0, vis_count = 0, i, err;
    BOOL include_hidden;

    TRACE( "(%p, %#lx, %p, %p)\n", VaultHandle, Flags, ItemsCount, Items );

    if (!ItemsCount || !Items)
        return ERROR_INVALID_PARAMETER;

    if (!lookup_vault_handle( VaultHandle, &vault_guid ))
        return ERROR_INVALID_HANDLE;

    if ((Flags & ~0x00002200) != 0)
        return ERROR_INVALID_PARAMETER;

    err = vault_store_enum_items( &vault_guid, &all, &all_count );
    if (err != ERROR_SUCCESS) return err;

    include_hidden = (Flags & VAULT_ENUMERATE_ALL_ITEMS) != 0;
    if (all_count > 0)
    {
        visible = HeapAlloc( GetProcessHeap(), 0, all_count * sizeof(*visible) );
        if (!visible)
        {
            for (i = 0; i < all_count; i++) vault_item_rec_free( &all[i] );
            HeapFree( GetProcessHeap(), 0, all );
            return ERROR_OUTOFMEMORY;
        }
        for (i = 0; i < all_count; i++)
        {
            if (include_hidden || !(all[i].flags & VAULT_ITEM_FLAG_HIDDEN))
                visible[vis_count++] = all[i];
        }
    }

    if (vis_count == 0)
    {
        *ItemsCount = 0;
        *Items = NULL;
        err = ERROR_SUCCESS;
    }
    else
    {
        PVAULT_ITEM_W packed = pack_item_array( visible, vis_count, FALSE );
        if (!packed) err = ERROR_OUTOFMEMORY;
        else
        {
            *ItemsCount = vis_count;
            *Items = packed;
            err = ERROR_SUCCESS;
        }
    }

    if (visible)
    {
        SecureZeroMemory( visible, all_count * sizeof(*visible) );
        HeapFree( GetProcessHeap(), 0, visible );
    }
    for (i = 0; i < all_count; i++) vault_item_rec_free( &all[i] );
    HeapFree( GetProcessHeap(), 0, all );
    return err;
}

/***********************************************************************
 *      VaultFindItems (vaultcli.@)
 */
DWORD WINAPI VaultFindItems( HVAULT VaultHandle, LPGUID SchemaId, PVAULT_ITEM_ELEMENT Element,
                             HWND hwndOwner, DWORD Flags, PDWORD ItemsCount, PVOID *Items )
{
    GUID vault_guid;
    struct vault_schema_def schema;
    struct vault_elem_val query;
    const VAULT_ITEM_ELEMENT_SCHEMA *target_schema = NULL;
    struct vault_item_rec *all = NULL, *matched = NULL;
    DWORD all_count = 0, match_count = 0, i, j, err;
    BOOL include_hidden, case_sensitive;

    TRACE( "(%p, %s, %p, %p, %#lx, %p, %p)\n",
           VaultHandle, debugstr_guid(SchemaId), Element, hwndOwner, Flags, ItemsCount, Items );

    if (!ItemsCount || !Items)
        return ERROR_INVALID_PARAMETER;

    if (!lookup_vault_handle( VaultHandle, &vault_guid ))
        return ERROR_INVALID_HANDLE;

    if (!SchemaId || !Element)
        return RPC_X_NULL_REF_POINTER;

    if ((Flags & ~0x00002200) != 0)
        return ERROR_INVALID_PARAMETER;

    err = vault_store_find_schema( &vault_guid, SchemaId, &schema );
    if (err != ERROR_SUCCESS)
        return err;

    /* Locate matching searchable element in schema (NOT Authenticator) */
    if (Element->SchemaElementId == VAULT_SCHEMA_ELEMENT_ID_RESOURCE && schema.has_resource)
        target_schema = &schema.resource;
    else if (Element->SchemaElementId == VAULT_SCHEMA_ELEMENT_ID_IDENTITY)
        target_schema = &schema.identity;
    else if (Element->SchemaElementId >= VAULT_SCHEMA_ELEMENT_ID_APP_START &&
             Element->SchemaElementId <= VAULT_SCHEMA_ELEMENT_ID_APP_END)
        target_schema = find_schema_property( &schema, Element->SchemaElementId );

    if (!target_schema || Element->Type != target_schema->Type ||
        !vault_elem_from_api( Element, Element->SchemaElementId, &query ))
    {
        vault_schema_def_free( &schema );
        return ERROR_INVALID_PARAMETER;
    }

    case_sensitive = (target_schema->Flags & VAULT_ELEMENT_FLAG_CASE_SENSITIVE) != 0;
    vault_schema_def_free( &schema );

    err = vault_store_enum_items( &vault_guid, &all, &all_count );
    if (err != ERROR_SUCCESS)
    {
        vault_elem_val_free( &query );
        return err;
    }

    include_hidden = (Flags & VAULT_ENUMERATE_ALL_ITEMS) != 0;
    if (all_count > 0)
    {
        matched = HeapAlloc( GetProcessHeap(), 0, all_count * sizeof(*matched) );
        if (!matched)
        {
            vault_elem_val_free( &query );
            for (i = 0; i < all_count; i++) vault_item_rec_free( &all[i] );
            HeapFree( GetProcessHeap(), 0, all );
            return ERROR_OUTOFMEMORY;
        }

        for (i = 0; i < all_count; i++)
        {
            const struct vault_elem_val *cand = NULL;

            if (!IsEqualGUID( &all[i].schema_id, SchemaId )) continue;
            if (!include_hidden && (all[i].flags & VAULT_ITEM_FLAG_HIDDEN)) continue;

            if (query.id == VAULT_SCHEMA_ELEMENT_ID_RESOURCE)
            {
                if (all[i].has_resource) cand = &all[i].resource;
            }
            else if (query.id == VAULT_SCHEMA_ELEMENT_ID_IDENTITY)
            {
                cand = &all[i].identity;
            }
            else
            {
                for (j = 0; j < all[i].properties_count; j++)
                {
                    if (all[i].properties[j].id == query.id)
                    {
                        cand = &all[i].properties[j];
                        break;
                    }
                }
            }

            if (cand && vault_elem_equals( cand, &query, case_sensitive ))
                matched[match_count++] = all[i];
        }
    }

    if (match_count == 0)
    {
        *ItemsCount = 0;
        *Items = NULL;
        err = ERROR_NOT_FOUND;
    }
    else
    {
        PVAULT_ITEM_W packed = pack_item_array( matched, match_count, FALSE );
        if (!packed) err = ERROR_OUTOFMEMORY;
        else
        {
            *ItemsCount = match_count;
            *Items = packed;
            err = ERROR_SUCCESS;
        }
    }

    vault_elem_val_free( &query );
    if (matched)
    {
        SecureZeroMemory( matched, all_count * sizeof(*matched) );
        HeapFree( GetProcessHeap(), 0, matched );
    }
    for (i = 0; i < all_count; i++) vault_item_rec_free( &all[i] );
    HeapFree( GetProcessHeap(), 0, all );
    return err;
}

/***********************************************************************
 *      VaultRemoveItem (vaultcli.@)
 */
DWORD WINAPI VaultRemoveItem( HVAULT VaultHandle, LPGUID SchemaId, PVAULT_ITEM_ELEMENT Resource,
                              PVAULT_ITEM_ELEMENT Identity, PVAULT_ITEM_ELEMENT PackageSid,
                              DWORD Flags )
{
    GUID vault_guid;
    struct vault_schema_def schema;
    struct vault_elem_val res_val, ident_val, sid_val;
    BOOL has_res = FALSE, has_sid = FALSE;
    DWORD err;

    TRACE( "(%p, %s, %p, %p, %p, %#lx)\n",
           VaultHandle, debugstr_guid(SchemaId), Resource, Identity, PackageSid, Flags );

    if (!lookup_vault_handle( VaultHandle, &vault_guid ))
        return ERROR_INVALID_HANDLE;

    if (!SchemaId || !Identity)
        return RPC_X_NULL_REF_POINTER;

    if (Flags != 0)
        return ERROR_INVALID_PARAMETER;

    err = vault_store_find_schema( &vault_guid, SchemaId, &schema );
    if (err != ERROR_SUCCESS)
        return err;

    err = validate_lookup_key( &vault_guid, &schema, Resource, Identity, PackageSid,
                               &res_val, &has_res, &ident_val, &sid_val, &has_sid );
    if (err == ERROR_SUCCESS)
    {
        err = vault_store_remove_item( &vault_guid, &schema,
                                       has_res ? &res_val : NULL,
                                       &ident_val,
                                       has_sid ? &sid_val : NULL );
        if (has_res) vault_elem_val_free( &res_val );
        vault_elem_val_free( &ident_val );
        if (has_sid) vault_elem_val_free( &sid_val );
    }

    vault_schema_def_free( &schema );
    return err;
}

/***********************************************************************
 *      COM / WinRT exports (ordinals 108-110)
 */
HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, LPVOID *ppv )
{
    TRACE( "(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv );

    if (!ppv) return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

extern HRESULT vaultcli_get_activation_factory( HSTRING classid, IActivationFactory **factory );

HRESULT WINAPI DllGetActivationFactory( HSTRING activatableClassId, IActivationFactory **factory )
{
    BOOL has_null = FALSE;

    TRACE( "(%s, %p)\n", debugstr_hstring(activatableClassId), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (WindowsIsStringEmpty( activatableClassId ))
        return E_INVALIDARG;

    if (FAILED( WindowsStringHasEmbeddedNull( activatableClassId, &has_null ) ) || has_null)
        return E_INVALIDARG;

    return vaultcli_get_activation_factory( activatableClassId, factory );
}

/***********************************************************************
 *      Internal ordinal-only exports (ordinals 101-107)
 */
DWORD WINAPI VaultOrd101( DWORD flags, LPCWSTR id, PVOID *out )
{
    FIXME( "(%#lx, %s, %p): stub\n", flags, debugstr_w(id), out );
    if (flags != 0 || !id || !out || *out != NULL)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VaultOrd102( DWORD flags, PDWORD count, PVOID *out )
{
    FIXME( "(%#lx, %p, %p): stub\n", flags, count, out );
    if (flags != 0 || !count || !out || *out != NULL)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VaultOrd103( DWORD flags, PVOID arg )
{
    FIXME( "(%#lx, %p): stub\n", flags, arg );
    if (flags != 0 || !arg)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VaultOrd104( DWORD flags, PVOID arg )
{
    FIXME( "(%#lx, %p): stub\n", flags, arg );
    if (flags != 0 || !arg)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VaultOrd105( DWORD flags )
{
    FIXME( "(%#lx): stub\n", flags );
    if (flags != 0)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

VOID WINAPI VaultOrd106( PVOID reserved, PVOID ptr )
{
    SIZE_T sz;

    TRACE( "(%p, %p)\n", reserved, ptr );
    if (!ptr) return;
    sz = LocalSize( ptr );
    if (sz) SecureZeroMemory( ptr, sz );
    LocalFree( ptr );
}

DWORD WINAPI VaultOrd107( LPCWSTR arg, PVOID *o1, PVOID *o2, PVOID *o3, GUID *o4 )
{
    FIXME( "(%s, %p, %p, %p, %p): stub\n", debugstr_w(arg), o1, o2, o3, o4 );
    if (!arg || !o1 || !o2 || !o3 || !o4)
        return ERROR_INVALID_PARAMETER;
    *o1 = NULL;
    *o2 = NULL;
    *o3 = NULL;
    memset( o4, 0, sizeof(*o4) );
    return ERROR_NOT_SUPPORTED;
}
