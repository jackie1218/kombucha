/* WinRT Windows.Data.Json.JsonObject Implementation
 *
 * Copyright (C) 2024 Mohamad Al-Jaf
 * Copyright (C) 2026 Olivia Ryan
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

#include <stdio.h>
#include <math.h>
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(web);

struct json_object_entry
{
    HSTRING key;
    IJsonValue *value;
};

static const IID IID_IJsonObjectWithDefaultValues_local =
    { 0xd960d2a2, 0xb7f0, 0x4f00, { 0x8e, 0x44, 0xd8, 0x2c, 0xf4, 0x15, 0xea, 0x13 } };

typedef struct IJsonObjectWithDefaultValues_local IJsonObjectWithDefaultValues_local;
typedef struct IJsonObjectWithDefaultValues_localVtbl
{
    HRESULT (WINAPI *QueryInterface)( IJsonObjectWithDefaultValues_local *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IJsonObjectWithDefaultValues_local * );
    ULONG (WINAPI *Release)( IJsonObjectWithDefaultValues_local * );
    HRESULT (WINAPI *GetIids)( IJsonObjectWithDefaultValues_local *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IJsonObjectWithDefaultValues_local *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IJsonObjectWithDefaultValues_local *, TrustLevel * );
    HRESULT (WINAPI *GetNamedValueOrDefault)( IJsonObjectWithDefaultValues_local *, HSTRING, IJsonValue *, IJsonValue ** );
    HRESULT (WINAPI *GetNamedObjectOrDefault)( IJsonObjectWithDefaultValues_local *, HSTRING, IJsonObject *, IJsonObject ** );
    HRESULT (WINAPI *GetNamedStringOrDefault)( IJsonObjectWithDefaultValues_local *, HSTRING, HSTRING, HSTRING * );
    HRESULT (WINAPI *GetNamedArrayOrDefault)( IJsonObjectWithDefaultValues_local *, HSTRING, IJsonArray *, IJsonArray ** );
    HRESULT (WINAPI *GetNamedNumberOrDefault)( IJsonObjectWithDefaultValues_local *, HSTRING, DOUBLE, DOUBLE * );
    HRESULT (WINAPI *GetNamedBooleanOrDefault)( IJsonObjectWithDefaultValues_local *, HSTRING, boolean, boolean * );
} IJsonObjectWithDefaultValues_localVtbl;

struct IJsonObjectWithDefaultValues_local
{
    const IJsonObjectWithDefaultValues_localVtbl *lpVtbl;
};

struct json_object
{
    IJsonObject IJsonObject_iface;
    IJsonValue IJsonValue_iface;
    IMap_HSTRING_IJsonValue IMap_HSTRING_IJsonValue_iface;
    IIterable_IKeyValuePair_HSTRING_IJsonValue IIterable_IKeyValuePair_HSTRING_IJsonValue_iface;
    IStringable IStringable_iface;
    IJsonObjectWithDefaultValues_local IJsonObjectWithDefaultValues_iface;
    LONG ref;
    SRWLOCK lock;
    struct json_object_entry *entries;
    UINT32 count;
    UINT32 capacity;
};

static inline struct json_object *impl_from_IJsonObject( IJsonObject *iface )
{
    return CONTAINING_RECORD( iface, struct json_object, IJsonObject_iface );
}

static BOOL hstring_equals( HSTRING a, HSTRING b )
{
    INT32 cmp = 0;
    if (a == b) return TRUE;
    if (SUCCEEDED(WindowsCompareStringOrdinal( a, b, &cmp )))
        return cmp == 0;
    return FALSE;
}

static LONG json_object_find_locked( const struct json_object *impl, HSTRING key )
{
    UINT32 i;
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
            return (LONG)i;
    }
    return -1;
}

/* =====================================================================
 * String builder helper for IJsonValue::Stringify / IStringable::ToString
 * ===================================================================== */
struct json_strbuf
{
    WCHAR *data;
    size_t len;
    size_t cap;
    BOOL oom;
};

static void strbuf_append_len( struct json_strbuf *sb, const WCHAR *s, size_t n )
{
    if (sb->oom || !n) return;
    if (sb->len + n + 1 > sb->cap)
    {
        size_t new_cap = sb->cap ? sb->cap * 2 : 64;
        WCHAR *new_data;
        while (new_cap < sb->len + n + 1) new_cap *= 2;
        if (!(new_data = realloc( sb->data, new_cap * sizeof(WCHAR) )))
        {
            sb->oom = TRUE;
            return;
        }
        sb->data = new_data;
        sb->cap = new_cap;
    }
    memcpy( sb->data + sb->len, s, n * sizeof(WCHAR) );
    sb->len += n;
    sb->data[sb->len] = 0;
}

static void strbuf_append( struct json_strbuf *sb, const WCHAR *s )
{
    strbuf_append_len( sb, s, wcslen( s ) );
}

static void strbuf_append_ch( struct json_strbuf *sb, WCHAR ch )
{
    strbuf_append_len( sb, &ch, 1 );
}

static void strbuf_append_json_string( struct json_strbuf *sb, const WCHAR *s, UINT32 len )
{
    UINT32 i;
    strbuf_append_ch( sb, '"' );
    for (i = 0; i < len; i++)
    {
        WCHAR c = s[i];
        switch (c)
        {
        case '"':  strbuf_append( sb, L"\\\"" ); break;
        case '\\': strbuf_append( sb, L"\\\\" ); break;
        case '\b': strbuf_append( sb, L"\\b" ); break;
        case '\f': strbuf_append( sb, L"\\f" ); break;
        case '\n': strbuf_append( sb, L"\\n" ); break;
        case '\r': strbuf_append( sb, L"\\r" ); break;
        case '\t': strbuf_append( sb, L"\\t" ); break;
        default:
            if (c < 0x20)
            {
                WCHAR esc[8];
                swprintf( esc, ARRAY_SIZE(esc), L"\\u%04x", (unsigned int)c );
                strbuf_append( sb, esc );
            }
            else
                strbuf_append_ch( sb, c );
            break;
        }
    }
    strbuf_append_ch( sb, '"' );
}

static void strbuf_append_json_value( struct json_strbuf *sb, IJsonValue *val );

static void strbuf_append_json_object( struct json_strbuf *sb, struct json_object *impl )
{
    struct json_object_entry *snap = NULL;
    UINT32 count = 0, i;

    AcquireSRWLockShared( &impl->lock );
    count = impl->count;
    if (count)
    {
        if ((snap = calloc( count, sizeof(*snap) )))
        {
            for (i = 0; i < count; i++)
            {
                WindowsDuplicateString( impl->entries[i].key, &snap[i].key );
                snap[i].value = impl->entries[i].value;
                if (snap[i].value) IJsonValue_AddRef( snap[i].value );
            }
        }
        else
            sb->oom = TRUE;
    }
    ReleaseSRWLockShared( &impl->lock );

    strbuf_append_ch( sb, '{' );
    for (i = 0; snap && i < count; i++)
    {
        UINT32 klen = 0;
        const WCHAR *kbuf = WindowsGetStringRawBuffer( snap[i].key, &klen );
        if (i > 0) strbuf_append_ch( sb, ',' );
        strbuf_append_json_string( sb, kbuf ? kbuf : L"", klen );
        strbuf_append_ch( sb, ':' );
        strbuf_append_json_value( sb, snap[i].value );
    }
    strbuf_append_ch( sb, '}' );

    if (snap)
    {
        for (i = 0; i < count; i++)
        {
            WindowsDeleteString( snap[i].key );
            if (snap[i].value) IJsonValue_Release( snap[i].value );
        }
        free( snap );
    }
}

static void strbuf_append_json_value( struct json_strbuf *sb, IJsonValue *val )
{
    JsonValueType type = JsonValueType_Null;
    HSTRING hstr = NULL;

    if (!val)
    {
        strbuf_append( sb, L"null" );
        return;
    }

    if (SUCCEEDED(IJsonValue_Stringify( val, &hstr )))
    {
        UINT32 slen = 0;
        const WCHAR *sbuf = WindowsGetStringRawBuffer( hstr, &slen );
        if (sbuf) strbuf_append_len( sb, sbuf, slen );
        WindowsDeleteString( hstr );
        return;
    }

    if (FAILED(IJsonValue_get_ValueType( val, &type )))
    {
        strbuf_append( sb, L"null" );
        return;
    }

    switch (type)
    {
    case JsonValueType_Null:
        strbuf_append( sb, L"null" );
        break;
    case JsonValueType_Boolean:
    {
        boolean b = FALSE;
        IJsonValue_GetBoolean( val, &b );
        strbuf_append( sb, b ? L"true" : L"false" );
        break;
    }
    case JsonValueType_Number:
    {
        DOUBLE d = 0.0;
        WCHAR num[64];
        IJsonValue_GetNumber( val, &d );
        if (isnan( d ) || isinf( d ))
            strbuf_append( sb, L"null" );
        else
        {
            swprintf( num, ARRAY_SIZE(num), L"%.17g", d );
            strbuf_append( sb, num );
        }
        break;
    }
    case JsonValueType_String:
    {
        HSTRING s = NULL;
        if (SUCCEEDED(IJsonValue_GetString( val, &s )))
        {
            UINT32 slen = 0;
            const WCHAR *sbuf = WindowsGetStringRawBuffer( s, &slen );
            strbuf_append_json_string( sb, sbuf ? sbuf : L"", slen );
            WindowsDeleteString( s );
        }
        else
            strbuf_append( sb, L"\"\"" );
        break;
    }
    case JsonValueType_Object:
    {
        IJsonObject *obj = NULL;
        if (SUCCEEDED(IJsonValue_GetObject( val, &obj )) && obj)
        {
            IJsonValue *obj_val = NULL;
            if (SUCCEEDED(IJsonObject_QueryInterface( obj, &IID_IJsonValue, (void **)&obj_val )))
            {
                HSTRING s = NULL;
                if (SUCCEEDED(IJsonValue_Stringify( obj_val, &s )))
                {
                    UINT32 slen = 0;
                    const WCHAR *sbuf = WindowsGetStringRawBuffer( s, &slen );
                    if (sbuf) strbuf_append_len( sb, sbuf, slen );
                    WindowsDeleteString( s );
                }
                else
                    strbuf_append( sb, L"{}" );
                IJsonValue_Release( obj_val );
            }
            else
                strbuf_append( sb, L"{}" );
            IJsonObject_Release( obj );
        }
        else
            strbuf_append( sb, L"{}" );
        break;
    }
    case JsonValueType_Array:
    {
        IJsonArray *arr = NULL;
        strbuf_append_ch( sb, '[' );
        if (SUCCEEDED(IJsonValue_GetArray( val, &arr )) && arr)
        {
            IVector_IJsonValue *vec = NULL;
            if (SUCCEEDED(IJsonArray_QueryInterface( arr, &IID_IVector_IJsonValue, (void **)&vec )))
            {
                UINT32 sz = 0, i;
                IVector_IJsonValue_get_Size( vec, &sz );
                for (i = 0; i < sz; i++)
                {
                    IJsonValue *elem = NULL;
                    if (i > 0) strbuf_append_ch( sb, ',' );
                    if (SUCCEEDED(IVector_IJsonValue_GetAt( vec, i, &elem )))
                    {
                        strbuf_append_json_value( sb, elem );
                        if (elem) IJsonValue_Release( elem );
                    }
                    else
                        strbuf_append( sb, L"null" );
                }
                IVector_IJsonValue_Release( vec );
            }
            IJsonArray_Release( arr );
        }
        strbuf_append_ch( sb, ']' );
        break;
    }
    default:
        strbuf_append( sb, L"null" );
        break;
    }
}

/* =====================================================================
 * IKeyValuePair<HSTRING, IJsonValue*>
 * ===================================================================== */
struct json_kvp
{
    IKeyValuePair_HSTRING_IJsonValue IKeyValuePair_iface;
    LONG ref;
    HSTRING key;
    IJsonValue *value;
};

static inline struct json_kvp *impl_from_kvp( IKeyValuePair_HSTRING_IJsonValue *iface )
{
    return CONTAINING_RECORD( iface, struct json_kvp, IKeyValuePair_iface );
}

static HRESULT WINAPI json_kvp_QueryInterface( IKeyValuePair_HSTRING_IJsonValue *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IKeyValuePair_HSTRING_IJsonValue ))
    {
        *out = iface;
        IKeyValuePair_HSTRING_IJsonValue_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI json_kvp_AddRef( IKeyValuePair_HSTRING_IJsonValue *iface )
{
    struct json_kvp *impl = impl_from_kvp( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI json_kvp_Release( IKeyValuePair_HSTRING_IJsonValue *iface )
{
    struct json_kvp *impl = impl_from_kvp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->key );
        if (impl->value) IJsonValue_Release( impl->value );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI json_kvp_GetIids( IKeyValuePair_HSTRING_IJsonValue *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IKeyValuePair_HSTRING_IJsonValue;
    return S_OK;
}

static HRESULT WINAPI json_kvp_GetRuntimeClassName( IKeyValuePair_HSTRING_IJsonValue *iface, HSTRING *name )
{
    static const WCHAR cls[] = L"Windows.Foundation.Collections.IKeyValuePair`2<String, Windows.Data.Json.IJsonValue>";
    if (!name) return E_POINTER;
    return WindowsCreateString( cls, ARRAY_SIZE(cls) - 1, name );
}

static HRESULT WINAPI json_kvp_GetTrustLevel( IKeyValuePair_HSTRING_IJsonValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI json_kvp_get_Key( IKeyValuePair_HSTRING_IJsonValue *iface, HSTRING *key )
{
    struct json_kvp *impl = impl_from_kvp( iface );
    if (!key) return E_POINTER;
    return WindowsDuplicateString( impl->key, key );
}

static HRESULT WINAPI json_kvp_get_Value( IKeyValuePair_HSTRING_IJsonValue *iface, IJsonValue **value )
{
    struct json_kvp *impl = impl_from_kvp( iface );
    if (!value) return E_POINTER;
    *value = impl->value;
    if (*value) IJsonValue_AddRef( *value );
    return S_OK;
}

static const struct IKeyValuePair_HSTRING_IJsonValueVtbl json_kvp_vtbl =
{
    json_kvp_QueryInterface,
    json_kvp_AddRef,
    json_kvp_Release,
    json_kvp_GetIids,
    json_kvp_GetRuntimeClassName,
    json_kvp_GetTrustLevel,
    json_kvp_get_Key,
    json_kvp_get_Value,
};

static HRESULT json_kvp_create( HSTRING key, IJsonValue *value, IKeyValuePair_HSTRING_IJsonValue **out )
{
    struct json_kvp *kvp;
    HRESULT hr;

    if (!(kvp = calloc( 1, sizeof(*kvp) ))) return E_OUTOFMEMORY;
    kvp->IKeyValuePair_iface.lpVtbl = &json_kvp_vtbl;
    kvp->ref = 1;
    if (FAILED(hr = WindowsDuplicateString( key, &kvp->key )))
    {
        free( kvp );
        return hr;
    }
    kvp->value = value;
    if (kvp->value) IJsonValue_AddRef( kvp->value );
    *out = &kvp->IKeyValuePair_iface;
    return S_OK;
}

/* =====================================================================
 * IIterator<IKeyValuePair<HSTRING, IJsonValue*>*>
 * ===================================================================== */
struct json_iterator
{
    IIterator_IKeyValuePair_HSTRING_IJsonValue IIterator_iface;
    LONG ref;
    struct json_object_entry *entries;
    UINT32 count;
    UINT32 pos;
};

static inline struct json_iterator *impl_from_iter( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface )
{
    return CONTAINING_RECORD( iface, struct json_iterator, IIterator_iface );
}

static HRESULT WINAPI json_iter_QueryInterface( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IIterator_IKeyValuePair_HSTRING_IJsonValue ))
    {
        *out = iface;
        IIterator_IKeyValuePair_HSTRING_IJsonValue_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI json_iter_AddRef( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface )
{
    struct json_iterator *impl = impl_from_iter( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI json_iter_Release( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface )
{
    struct json_iterator *impl = impl_from_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString( impl->entries[i].key );
            if (impl->entries[i].value) IJsonValue_Release( impl->entries[i].value );
        }
        free( impl->entries );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI json_iter_GetIids( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IIterator_IKeyValuePair_HSTRING_IJsonValue;
    return S_OK;
}

static HRESULT WINAPI json_iter_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface, HSTRING *name )
{
    static const WCHAR cls[] = L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Windows.Data.Json.IJsonValue>>";
    if (!name) return E_POINTER;
    return WindowsCreateString( cls, ARRAY_SIZE(cls) - 1, name );
}

static HRESULT WINAPI json_iter_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI json_iter_get_Current( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface,
                                             IKeyValuePair_HSTRING_IJsonValue **value )
{
    struct json_iterator *impl = impl_from_iter( iface );
    if (!value) return E_POINTER;
    *value = NULL;
    if (impl->pos >= impl->count) return E_BOUNDS;
    return json_kvp_create( impl->entries[impl->pos].key, impl->entries[impl->pos].value, value );
}

static HRESULT WINAPI json_iter_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface, boolean *value )
{
    struct json_iterator *impl = impl_from_iter( iface );
    if (!value) return E_POINTER;
    *value = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI json_iter_MoveNext( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface, boolean *value )
{
    struct json_iterator *impl = impl_from_iter( iface );
    if (!value) return E_POINTER;
    if (impl->pos < impl->count) impl->pos++;
    *value = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI json_iter_GetMany( IIterator_IKeyValuePair_HSTRING_IJsonValue *iface, UINT32 items_size,
                                         IKeyValuePair_HSTRING_IJsonValue **items, UINT32 *count )
{
    struct json_iterator *impl = impl_from_iter( iface );
    UINT32 n = 0;

    if (!count) return E_POINTER;
    *count = 0;
    if (items_size && !items) return E_POINTER;

    while (n < items_size && impl->pos < impl->count)
    {
        HRESULT hr = json_kvp_create( impl->entries[impl->pos].key, impl->entries[impl->pos].value, &items[n] );
        if (FAILED(hr))
        {
            while (n--) IKeyValuePair_HSTRING_IJsonValue_Release( items[n] );
            return hr;
        }
        impl->pos++;
        n++;
    }
    *count = n;
    return S_OK;
}

static const struct IIterator_IKeyValuePair_HSTRING_IJsonValueVtbl json_iter_vtbl =
{
    json_iter_QueryInterface,
    json_iter_AddRef,
    json_iter_Release,
    json_iter_GetIids,
    json_iter_GetRuntimeClassName,
    json_iter_GetTrustLevel,
    json_iter_get_Current,
    json_iter_get_HasCurrent,
    json_iter_MoveNext,
    json_iter_GetMany,
};

static HRESULT json_iterator_create_from_entries( const struct json_object_entry *src, UINT32 count,
                                                  IIterator_IKeyValuePair_HSTRING_IJsonValue **out )
{
    struct json_iterator *iter;
    UINT32 i;

    if (!(iter = calloc( 1, sizeof(*iter) ))) return E_OUTOFMEMORY;
    iter->IIterator_iface.lpVtbl = &json_iter_vtbl;
    iter->ref = 1;
    if (count)
    {
        if (!(iter->entries = calloc( count, sizeof(*iter->entries) )))
        {
            free( iter );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            WindowsDuplicateString( src[i].key, &iter->entries[i].key );
            iter->entries[i].value = src[i].value;
            if (iter->entries[i].value) IJsonValue_AddRef( iter->entries[i].value );
        }
        iter->count = count;
    }
    *out = &iter->IIterator_iface;
    return S_OK;
}

/* =====================================================================
 * IMapView<HSTRING, IJsonValue*>
 * ===================================================================== */
struct json_map_view
{
    IMapView_HSTRING_IJsonValue IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_IJsonValue IIterable_iface;
    LONG ref;
    struct json_object_entry *entries;
    UINT32 count;
};

static inline struct json_map_view *impl_from_map_view( IMapView_HSTRING_IJsonValue *iface )
{
    return CONTAINING_RECORD( iface, struct json_map_view, IMapView_iface );
}

static HRESULT WINAPI json_mv_QueryInterface( IMapView_HSTRING_IJsonValue *iface, REFIID iid, void **out )
{
    struct json_map_view *impl = impl_from_map_view( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMapView_HSTRING_IJsonValue ))
    {
        *out = &impl->IMapView_iface;
        IMapView_HSTRING_IJsonValue_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_IJsonValue ))
    {
        *out = &impl->IIterable_iface;
        IMapView_HSTRING_IJsonValue_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI json_mv_AddRef( IMapView_HSTRING_IJsonValue *iface )
{
    struct json_map_view *impl = impl_from_map_view( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI json_mv_Release( IMapView_HSTRING_IJsonValue *iface )
{
    struct json_map_view *impl = impl_from_map_view( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString( impl->entries[i].key );
            if (impl->entries[i].value) IJsonValue_Release( impl->entries[i].value );
        }
        free( impl->entries );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI json_mv_GetIids( IMapView_HSTRING_IJsonValue *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 2;
    if (!(*iids = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IMapView_HSTRING_IJsonValue;
    (*iids)[1] = IID_IIterable_IKeyValuePair_HSTRING_IJsonValue;
    return S_OK;
}

static HRESULT WINAPI json_mv_GetRuntimeClassName( IMapView_HSTRING_IJsonValue *iface, HSTRING *name )
{
    static const WCHAR cls[] = L"Windows.Foundation.Collections.IMapView`2<String, Windows.Data.Json.IJsonValue>";
    if (!name) return E_POINTER;
    return WindowsCreateString( cls, ARRAY_SIZE(cls) - 1, name );
}

static HRESULT WINAPI json_mv_GetTrustLevel( IMapView_HSTRING_IJsonValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI json_mv_Lookup( IMapView_HSTRING_IJsonValue *iface, HSTRING key, IJsonValue **value )
{
    struct json_map_view *impl = impl_from_map_view( iface );
    UINT32 i;
    if (!value) return E_POINTER;
    *value = NULL;
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
        {
            *value = impl->entries[i].value;
            if (*value) IJsonValue_AddRef( *value );
            return S_OK;
        }
    }
    return E_BOUNDS;
}

static HRESULT WINAPI json_mv_get_Size( IMapView_HSTRING_IJsonValue *iface, UINT32 *size )
{
    struct json_map_view *impl = impl_from_map_view( iface );
    if (!size) return E_POINTER;
    *size = impl->count;
    return S_OK;
}

static HRESULT WINAPI json_mv_HasKey( IMapView_HSTRING_IJsonValue *iface, HSTRING key, boolean *found )
{
    struct json_map_view *impl = impl_from_map_view( iface );
    UINT32 i;
    if (!found) return E_POINTER;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
        {
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT WINAPI json_mv_Split( IMapView_HSTRING_IJsonValue *iface,
                                     IMapView_HSTRING_IJsonValue **first,
                                     IMapView_HSTRING_IJsonValue **second )
{
    if (first) *first = NULL;
    if (second) *second = NULL;
    return S_OK;
}

static const struct IMapView_HSTRING_IJsonValueVtbl json_mv_vtbl =
{
    json_mv_QueryInterface,
    json_mv_AddRef,
    json_mv_Release,
    json_mv_GetIids,
    json_mv_GetRuntimeClassName,
    json_mv_GetTrustLevel,
    json_mv_Lookup,
    json_mv_get_Size,
    json_mv_HasKey,
    json_mv_Split,
};

DEFINE_IINSPECTABLE_( json_mv_iter, IIterable_IKeyValuePair_HSTRING_IJsonValue, struct json_map_view,
                      impl_from_mv_iter, IIterable_iface, &impl->IMapView_iface )

static HRESULT WINAPI json_mv_iter_First( IIterable_IKeyValuePair_HSTRING_IJsonValue *iface,
                                          IIterator_IKeyValuePair_HSTRING_IJsonValue **first )
{
    struct json_map_view *impl = impl_from_mv_iter( iface );
    if (!first) return E_POINTER;
    return json_iterator_create_from_entries( impl->entries, impl->count, first );
}

static const struct IIterable_IKeyValuePair_HSTRING_IJsonValueVtbl json_mv_iter_vtbl =
{
    json_mv_iter_QueryInterface,
    json_mv_iter_AddRef,
    json_mv_iter_Release,
    json_mv_iter_GetIids,
    json_mv_iter_GetRuntimeClassName,
    json_mv_iter_GetTrustLevel,
    json_mv_iter_First,
};

/* =====================================================================
 * IJsonObject
 * ===================================================================== */
static HRESULT WINAPI json_object_QueryInterface( IJsonObject *iface, REFIID iid, void **out )
{
    struct json_object *impl = impl_from_IJsonObject( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IJsonObject ))
    {
        *out = &impl->IJsonObject_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IJsonValue ))
    {
        *out = &impl->IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IMap_HSTRING_IJsonValue ))
    {
        *out = &impl->IMap_HSTRING_IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_IJsonValue ))
    {
        *out = &impl->IIterable_IKeyValuePair_HSTRING_IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IStringable ))
    {
        *out = &impl->IStringable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IJsonObjectWithDefaultValues_local ))
    {
        *out = &impl->IJsonObjectWithDefaultValues_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI json_object_AddRef( IJsonObject *iface )
{
    struct json_object *impl = impl_from_IJsonObject( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI json_object_Release( IJsonObject *iface )
{
    struct json_object *impl = impl_from_IJsonObject( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString( impl->entries[i].key );
            if (impl->entries[i].value) IJsonValue_Release( impl->entries[i].value );
        }
        free( impl->entries );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI json_object_GetIids( IJsonObject *iface, ULONG *iid_count, IID **iids )
{
    TRACE( "iface %p, iid_count %p, iids %p.\n", iface, iid_count, iids );
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 6;
    if (!(*iids = CoTaskMemAlloc( 6 * sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IJsonObject;
    (*iids)[1] = IID_IJsonValue;
    (*iids)[2] = IID_IMap_HSTRING_IJsonValue;
    (*iids)[3] = IID_IIterable_IKeyValuePair_HSTRING_IJsonValue;
    (*iids)[4] = IID_IJsonObjectWithDefaultValues_local;
    (*iids)[5] = IID_IStringable;
    return S_OK;
}

static HRESULT WINAPI json_object_GetRuntimeClassName( IJsonObject *iface, HSTRING *class_name )
{
    TRACE( "iface %p, class_name %p.\n", iface, class_name );
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_Data_Json_JsonObject,
                                wcslen( RuntimeClass_Windows_Data_Json_JsonObject ), class_name );
}

static HRESULT WINAPI json_object_GetTrustLevel( IJsonObject *iface, TrustLevel *trust_level )
{
    TRACE( "iface %p, trust_level %p.\n", iface, trust_level );
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI json_object_GetNamedValue( IJsonObject *iface, HSTRING name, IJsonValue **value )
{
    struct json_object *impl = impl_from_IJsonObject( iface );
    LONG idx;

    TRACE( "iface %p, name %s, value %p.\n", iface, debugstr_hstring( name ), value );

    if (!value) return E_POINTER;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    idx = json_object_find_locked( impl, name );
    if (idx >= 0)
    {
        *value = impl->entries[idx].value;
        if (*value) IJsonValue_AddRef( *value );
    }
    ReleaseSRWLockShared( &impl->lock );

    return idx >= 0 ? S_OK : WEB_E_JSON_VALUE_NOT_FOUND;
}

static HRESULT json_object_insert_internal( struct json_object *impl, HSTRING name, IJsonValue *value, boolean *replaced )
{
    LONG idx;
    IJsonValue *old_val = NULL;
    HSTRING key_copy = NULL;
    HRESULT hr = S_OK;

    if (replaced) *replaced = FALSE;

    AcquireSRWLockExclusive( &impl->lock );
    idx = json_object_find_locked( impl, name );
    if (idx >= 0)
    {
        old_val = impl->entries[idx].value;
        impl->entries[idx].value = value;
        if (value) IJsonValue_AddRef( value );
        if (replaced) *replaced = TRUE;
    }
    else
    {
        if (impl->count == impl->capacity)
        {
            UINT32 new_cap = impl->capacity ? impl->capacity * 2 : 8;
            struct json_object_entry *new_entries = realloc( impl->entries, new_cap * sizeof(*new_entries) );
            if (!new_entries)
            {
                hr = E_OUTOFMEMORY;
                goto done;
            }
            impl->entries = new_entries;
            impl->capacity = new_cap;
        }
        if (FAILED(hr = WindowsDuplicateString( name, &key_copy ))) goto done;
        impl->entries[impl->count].key = key_copy;
        impl->entries[impl->count].value = value;
        if (value) IJsonValue_AddRef( value );
        impl->count++;
    }

done:
    ReleaseSRWLockExclusive( &impl->lock );
    if (old_val) IJsonValue_Release( old_val );
    return hr;
}

static HRESULT WINAPI json_object_SetNamedValue( IJsonObject *iface, HSTRING name, IJsonValue *value )
{
    struct json_object *impl = impl_from_IJsonObject( iface );
    TRACE( "iface %p, name %s, value %p.\n", iface, debugstr_hstring( name ), value );
    return json_object_insert_internal( impl, name, value, NULL );
}

static HRESULT WINAPI json_object_GetNamedObject( IJsonObject *iface, HSTRING name, IJsonObject **value )
{
    IJsonValue *internal_value;
    JsonValueType value_type;
    HRESULT hr;

    TRACE( "iface %p, name %s, value %p.\n", iface, debugstr_hstring( name ), value );

    if (!value) return E_POINTER;
    if (FAILED(hr = IJsonObject_GetNamedValue( iface, name, &internal_value )))
        return hr;
    if (!internal_value) return E_ILLEGAL_METHOD_CALL;

    IJsonValue_get_ValueType( internal_value, &value_type );
    if (value_type != JsonValueType_Object)
    {
        IJsonValue_Release( internal_value );
        return E_ILLEGAL_METHOD_CALL;
    }

    hr = IJsonValue_GetObject( internal_value, value );
    IJsonValue_Release( internal_value );
    return hr;
}

static HRESULT WINAPI json_object_GetNamedArray( IJsonObject *iface, HSTRING name, IJsonArray **value )
{
    IJsonValue *internal_value;
    JsonValueType value_type;
    HRESULT hr;

    TRACE( "iface %p, name %s, value %p.\n", iface, debugstr_hstring( name ), value );

    if (!value) return E_POINTER;
    if (FAILED(hr = IJsonObject_GetNamedValue( iface, name, &internal_value )))
        return hr;
    if (!internal_value) return E_ILLEGAL_METHOD_CALL;

    IJsonValue_get_ValueType( internal_value, &value_type );
    if (value_type != JsonValueType_Array)
    {
        IJsonValue_Release( internal_value );
        return E_ILLEGAL_METHOD_CALL;
    }

    hr = IJsonValue_GetArray( internal_value, value );
    IJsonValue_Release( internal_value );
    return hr;
}

static HRESULT WINAPI json_object_GetNamedString( IJsonObject *iface, HSTRING name, HSTRING *value )
{
    IJsonValue *internal_value;
    JsonValueType value_type;
    HRESULT hr;

    TRACE( "iface %p, name %s, value %p.\n", iface, debugstr_hstring( name ), value );

    if (!value) return E_POINTER;
    if (FAILED(hr = IJsonObject_GetNamedValue( iface, name, &internal_value )))
        return hr;
    if (!internal_value) return E_ILLEGAL_METHOD_CALL;

    IJsonValue_get_ValueType( internal_value, &value_type );
    if (value_type != JsonValueType_String)
    {
        IJsonValue_Release( internal_value );
        return E_ILLEGAL_METHOD_CALL;
    }

    hr = IJsonValue_GetString( internal_value, value );
    IJsonValue_Release( internal_value );
    return hr;
}

static HRESULT WINAPI json_object_GetNamedNumber( IJsonObject *iface, HSTRING name, DOUBLE *value )
{
    IJsonValue *internal_value;
    JsonValueType value_type;
    HRESULT hr;

    TRACE( "iface %p, name %s, value %p.\n", iface, debugstr_hstring( name ), value );

    if (!value) return E_POINTER;
    if (FAILED(hr = IJsonObject_GetNamedValue( iface, name, &internal_value )))
        return hr;
    if (!internal_value) return E_ILLEGAL_METHOD_CALL;

    IJsonValue_get_ValueType( internal_value, &value_type );
    if (value_type != JsonValueType_Number)
    {
        IJsonValue_Release( internal_value );
        return E_ILLEGAL_METHOD_CALL;
    }

    hr = IJsonValue_GetNumber( internal_value, value );
    IJsonValue_Release( internal_value );
    return hr;
}

static HRESULT WINAPI json_object_GetNamedBoolean( IJsonObject *iface, HSTRING name, boolean *value )
{
    IJsonValue *internal_value;
    JsonValueType value_type;
    HRESULT hr;

    TRACE( "iface %p, name %s, value %p.\n", iface, debugstr_hstring( name ), value );

    if (!value) return E_POINTER;
    if (FAILED(hr = IJsonObject_GetNamedValue( iface, name, &internal_value )))
        return hr;
    if (!internal_value) return E_ILLEGAL_METHOD_CALL;

    IJsonValue_get_ValueType( internal_value, &value_type );
    if (value_type != JsonValueType_Boolean)
    {
        IJsonValue_Release( internal_value );
        return E_ILLEGAL_METHOD_CALL;
    }

    hr = IJsonValue_GetBoolean( internal_value, value );
    IJsonValue_Release( internal_value );
    return hr;
}

static const struct IJsonObjectVtbl json_object_vtbl =
{
    json_object_QueryInterface,
    json_object_AddRef,
    json_object_Release,
    /* IInspectable methods */
    json_object_GetIids,
    json_object_GetRuntimeClassName,
    json_object_GetTrustLevel,
    /* IJsonObject methods */
    json_object_GetNamedValue,
    json_object_SetNamedValue,
    json_object_GetNamedObject,
    json_object_GetNamedArray,
    json_object_GetNamedString,
    json_object_GetNamedNumber,
    json_object_GetNamedBoolean,
};

/* =====================================================================
 * IJsonValue on JsonObject
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_object_value, IJsonValue, struct json_object, IJsonObject_iface )

static HRESULT WINAPI json_object_value_get_ValueType( IJsonValue *iface, JsonValueType *value )
{
    if (!value) return E_POINTER;
    *value = JsonValueType_Object;
    return S_OK;
}

static HRESULT WINAPI json_object_value_Stringify( IJsonValue *iface, HSTRING *value )
{
    struct json_object *impl = impl_from_IJsonValue( iface );
    struct json_strbuf sb = { 0 };
    HRESULT hr;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_POINTER;
    *value = NULL;

    strbuf_append_json_object( &sb, impl );
    if (sb.oom)
    {
        free( sb.data );
        return E_OUTOFMEMORY;
    }
    hr = WindowsCreateString( sb.data ? sb.data : L"{}", sb.data ? (UINT32)sb.len : 2, value );
    free( sb.data );
    return hr;
}

static HRESULT WINAPI json_object_value_GetString( IJsonValue *iface, HSTRING *value )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI json_object_value_GetNumber( IJsonValue *iface, DOUBLE *value )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI json_object_value_GetBoolean( IJsonValue *iface, boolean *value )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI json_object_value_GetArray( IJsonValue *iface, IJsonArray **value )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI json_object_value_GetObject( IJsonValue *iface, IJsonObject **value )
{
    struct json_object *impl = impl_from_IJsonValue( iface );
    if (!value) return E_POINTER;
    *value = &impl->IJsonObject_iface;
    IJsonObject_AddRef( *value );
    return S_OK;
}

static const struct IJsonValueVtbl json_object_value_vtbl =
{
    json_object_value_QueryInterface,
    json_object_value_AddRef,
    json_object_value_Release,
    json_object_value_GetIids,
    json_object_value_GetRuntimeClassName,
    json_object_value_GetTrustLevel,
    json_object_value_get_ValueType,
    json_object_value_Stringify,
    json_object_value_GetString,
    json_object_value_GetNumber,
    json_object_value_GetBoolean,
    json_object_value_GetArray,
    json_object_value_GetObject,
};

/* =====================================================================
 * IStringable on JsonObject
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_object_stringable, IStringable, struct json_object, IJsonObject_iface )

static HRESULT WINAPI json_object_stringable_ToString( IStringable *iface, HSTRING *value )
{
    struct json_object *impl = impl_from_IStringable( iface );
    return json_object_value_Stringify( &impl->IJsonValue_iface, value );
}

static const struct IStringableVtbl json_object_stringable_vtbl =
{
    json_object_stringable_QueryInterface,
    json_object_stringable_AddRef,
    json_object_stringable_Release,
    json_object_stringable_GetIids,
    json_object_stringable_GetRuntimeClassName,
    json_object_stringable_GetTrustLevel,
    json_object_stringable_ToString,
};

/* =====================================================================
 * IMap<HSTRING, IJsonValue*> on JsonObject
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_object_map, IMap_HSTRING_IJsonValue, struct json_object, IJsonObject_iface )

static HRESULT WINAPI json_object_map_Lookup( IMap_HSTRING_IJsonValue *iface, HSTRING key, IJsonValue **value )
{
    struct json_object *impl = impl_from_IMap_HSTRING_IJsonValue( iface );
    LONG idx;

    TRACE( "iface %p, key %s, value %p.\n", iface, debugstr_hstring( key ), value );
    if (!value) return E_POINTER;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    idx = json_object_find_locked( impl, key );
    if (idx >= 0)
    {
        *value = impl->entries[idx].value;
        if (*value) IJsonValue_AddRef( *value );
    }
    ReleaseSRWLockShared( &impl->lock );

    return idx >= 0 ? S_OK : E_BOUNDS;
}

static HRESULT WINAPI json_object_map_get_Size( IMap_HSTRING_IJsonValue *iface, UINT32 *size )
{
    struct json_object *impl = impl_from_IMap_HSTRING_IJsonValue( iface );
    if (!size) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *size = impl->count;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI json_object_map_HasKey( IMap_HSTRING_IJsonValue *iface, HSTRING key, boolean *found )
{
    struct json_object *impl = impl_from_IMap_HSTRING_IJsonValue( iface );
    if (!found) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *found = json_object_find_locked( impl, key ) >= 0;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI json_object_map_GetView( IMap_HSTRING_IJsonValue *iface, IMapView_HSTRING_IJsonValue **view )
{
    struct json_object *impl = impl_from_IMap_HSTRING_IJsonValue( iface );
    struct json_map_view *mv;
    UINT32 i;

    TRACE( "iface %p, view %p.\n", iface, view );
    if (!view) return E_POINTER;
    *view = NULL;

    if (!(mv = calloc( 1, sizeof(*mv) ))) return E_OUTOFMEMORY;
    mv->IMapView_iface.lpVtbl = &json_mv_vtbl;
    mv->IIterable_iface.lpVtbl = &json_mv_iter_vtbl;
    mv->ref = 1;

    AcquireSRWLockShared( &impl->lock );
    if (impl->count)
    {
        if (!(mv->entries = calloc( impl->count, sizeof(*mv->entries) )))
        {
            ReleaseSRWLockShared( &impl->lock );
            free( mv );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < impl->count; i++)
        {
            WindowsDuplicateString( impl->entries[i].key, &mv->entries[i].key );
            mv->entries[i].value = impl->entries[i].value;
            if (mv->entries[i].value) IJsonValue_AddRef( mv->entries[i].value );
        }
        mv->count = impl->count;
    }
    ReleaseSRWLockShared( &impl->lock );

    *view = &mv->IMapView_iface;
    return S_OK;
}

static HRESULT WINAPI json_object_map_Insert( IMap_HSTRING_IJsonValue *iface, HSTRING key, IJsonValue *value, boolean *replaced )
{
    struct json_object *impl = impl_from_IMap_HSTRING_IJsonValue( iface );
    TRACE( "iface %p, key %s, value %p, replaced %p.\n", iface, debugstr_hstring( key ), value, replaced );
    return json_object_insert_internal( impl, key, value, replaced );
}

static HRESULT WINAPI json_object_map_Remove( IMap_HSTRING_IJsonValue *iface, HSTRING key )
{
    struct json_object *impl = impl_from_IMap_HSTRING_IJsonValue( iface );
    HSTRING old_key = NULL;
    IJsonValue *old_val = NULL;
    LONG idx;

    TRACE( "iface %p, key %s.\n", iface, debugstr_hstring( key ) );

    AcquireSRWLockExclusive( &impl->lock );
    idx = json_object_find_locked( impl, key );
    if (idx >= 0)
    {
        old_key = impl->entries[idx].key;
        old_val = impl->entries[idx].value;
        if ((UINT32)idx + 1 < impl->count)
            memmove( &impl->entries[idx], &impl->entries[idx + 1],
                     (impl->count - (UINT32)idx - 1) * sizeof(*impl->entries) );
        impl->count--;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (idx < 0) return E_BOUNDS;
    WindowsDeleteString( old_key );
    if (old_val) IJsonValue_Release( old_val );
    return S_OK;
}

static HRESULT WINAPI json_object_map_Clear( IMap_HSTRING_IJsonValue *iface )
{
    struct json_object *impl = impl_from_IMap_HSTRING_IJsonValue( iface );
    struct json_object_entry *old_entries;
    UINT32 old_count, i;

    TRACE( "iface %p.\n", iface );

    AcquireSRWLockExclusive( &impl->lock );
    old_entries = impl->entries;
    old_count = impl->count;
    impl->entries = NULL;
    impl->count = 0;
    impl->capacity = 0;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_count; i++)
    {
        WindowsDeleteString( old_entries[i].key );
        if (old_entries[i].value) IJsonValue_Release( old_entries[i].value );
    }
    free( old_entries );
    return S_OK;
}

static const struct IMap_HSTRING_IJsonValueVtbl json_object_map_vtbl =
{
    json_object_map_QueryInterface,
    json_object_map_AddRef,
    json_object_map_Release,
    json_object_map_GetIids,
    json_object_map_GetRuntimeClassName,
    json_object_map_GetTrustLevel,
    json_object_map_Lookup,
    json_object_map_get_Size,
    json_object_map_HasKey,
    json_object_map_GetView,
    json_object_map_Insert,
    json_object_map_Remove,
    json_object_map_Clear,
};

/* =====================================================================
 * IIterable<IKeyValuePair<HSTRING, IJsonValue*>*> on JsonObject
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_object_iterable, IIterable_IKeyValuePair_HSTRING_IJsonValue, struct json_object, IJsonObject_iface )

static HRESULT WINAPI json_object_iterable_First( IIterable_IKeyValuePair_HSTRING_IJsonValue *iface,
                                                  IIterator_IKeyValuePair_HSTRING_IJsonValue **first )
{
    struct json_object *impl = impl_from_IIterable_IKeyValuePair_HSTRING_IJsonValue( iface );
    HRESULT hr;

    TRACE( "iface %p, first %p.\n", iface, first );
    if (!first) return E_POINTER;
    *first = NULL;

    AcquireSRWLockShared( &impl->lock );
    hr = json_iterator_create_from_entries( impl->entries, impl->count, first );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const struct IIterable_IKeyValuePair_HSTRING_IJsonValueVtbl json_object_iterable_vtbl =
{
    json_object_iterable_QueryInterface,
    json_object_iterable_AddRef,
    json_object_iterable_Release,
    json_object_iterable_GetIids,
    json_object_iterable_GetRuntimeClassName,
    json_object_iterable_GetTrustLevel,
    json_object_iterable_First,
};

/* =====================================================================
 * IJsonObjectWithDefaultValues
 * ===================================================================== */
DEFINE_IINSPECTABLE_( json_object_defaults, IJsonObjectWithDefaultValues_local, struct json_object,
                      impl_from_IJsonObjectWithDefaultValues, IJsonObjectWithDefaultValues_iface, &impl->IJsonObject_iface )

static HRESULT WINAPI json_object_defaults_GetNamedValueOrDefault( IJsonObjectWithDefaultValues_local *iface,
                                                                   HSTRING name, IJsonValue *default_value,
                                                                   IJsonValue **return_value )
{
    struct json_object *impl = impl_from_IJsonObjectWithDefaultValues( iface );
    HRESULT hr;

    TRACE( "iface %p, name %s, default_value %p, return_value %p.\n", iface, debugstr_hstring( name ),
           default_value, return_value );

    if (!return_value) return E_POINTER;
    hr = json_object_GetNamedValue( &impl->IJsonObject_iface, name, return_value );
    if (SUCCEEDED(hr)) return S_OK;
    *return_value = default_value;
    if (default_value) IJsonValue_AddRef( default_value );
    return S_OK;
}

static HRESULT WINAPI json_object_defaults_GetNamedObjectOrDefault( IJsonObjectWithDefaultValues_local *iface,
                                                                    HSTRING name, IJsonObject *default_value,
                                                                    IJsonObject **return_value )
{
    struct json_object *impl = impl_from_IJsonObjectWithDefaultValues( iface );
    HRESULT hr;

    TRACE( "iface %p, name %s, default_value %p, return_value %p.\n", iface, debugstr_hstring( name ),
           default_value, return_value );

    if (!return_value) return E_POINTER;
    hr = json_object_GetNamedObject( &impl->IJsonObject_iface, name, return_value );
    if (SUCCEEDED(hr)) return S_OK;
    *return_value = default_value;
    if (default_value) IJsonObject_AddRef( default_value );
    return S_OK;
}

static HRESULT WINAPI json_object_defaults_GetNamedStringOrDefault( IJsonObjectWithDefaultValues_local *iface,
                                                                    HSTRING name, HSTRING default_value,
                                                                    HSTRING *return_value )
{
    struct json_object *impl = impl_from_IJsonObjectWithDefaultValues( iface );
    HRESULT hr;

    TRACE( "iface %p, name %s, default_value %s, return_value %p.\n", iface, debugstr_hstring( name ),
           debugstr_hstring( default_value ), return_value );

    if (!return_value) return E_POINTER;
    hr = json_object_GetNamedString( &impl->IJsonObject_iface, name, return_value );
    if (SUCCEEDED(hr)) return S_OK;
    return WindowsDuplicateString( default_value, return_value );
}

static HRESULT WINAPI json_object_defaults_GetNamedArrayOrDefault( IJsonObjectWithDefaultValues_local *iface,
                                                                   HSTRING name, IJsonArray *default_value,
                                                                   IJsonArray **return_value )
{
    struct json_object *impl = impl_from_IJsonObjectWithDefaultValues( iface );
    HRESULT hr;

    TRACE( "iface %p, name %s, default_value %p, return_value %p.\n", iface, debugstr_hstring( name ),
           default_value, return_value );

    if (!return_value) return E_POINTER;
    hr = json_object_GetNamedArray( &impl->IJsonObject_iface, name, return_value );
    if (SUCCEEDED(hr)) return S_OK;
    *return_value = default_value;
    if (default_value) IJsonArray_AddRef( default_value );
    return S_OK;
}

static HRESULT WINAPI json_object_defaults_GetNamedNumberOrDefault( IJsonObjectWithDefaultValues_local *iface,
                                                                    HSTRING name, DOUBLE default_value,
                                                                    DOUBLE *return_value )
{
    struct json_object *impl = impl_from_IJsonObjectWithDefaultValues( iface );
    HRESULT hr;

    TRACE( "iface %p, name %s, default_value %f, return_value %p.\n", iface, debugstr_hstring( name ),
           default_value, return_value );

    if (!return_value) return E_POINTER;
    hr = json_object_GetNamedNumber( &impl->IJsonObject_iface, name, return_value );
    if (SUCCEEDED(hr)) return S_OK;
    *return_value = default_value;
    return S_OK;
}

static HRESULT WINAPI json_object_defaults_GetNamedBooleanOrDefault( IJsonObjectWithDefaultValues_local *iface,
                                                                     HSTRING name, boolean default_value,
                                                                     boolean *return_value )
{
    struct json_object *impl = impl_from_IJsonObjectWithDefaultValues( iface );
    HRESULT hr;

    TRACE( "iface %p, name %s, default_value %u, return_value %p.\n", iface, debugstr_hstring( name ),
           default_value, return_value );

    if (!return_value) return E_POINTER;
    hr = json_object_GetNamedBoolean( &impl->IJsonObject_iface, name, return_value );
    if (SUCCEEDED(hr)) return S_OK;
    *return_value = default_value;
    return S_OK;
}

static const IJsonObjectWithDefaultValues_localVtbl json_object_defaults_vtbl =
{
    json_object_defaults_QueryInterface,
    json_object_defaults_AddRef,
    json_object_defaults_Release,
    json_object_defaults_GetIids,
    json_object_defaults_GetRuntimeClassName,
    json_object_defaults_GetTrustLevel,
    json_object_defaults_GetNamedValueOrDefault,
    json_object_defaults_GetNamedObjectOrDefault,
    json_object_defaults_GetNamedStringOrDefault,
    json_object_defaults_GetNamedArrayOrDefault,
    json_object_defaults_GetNamedNumberOrDefault,
    json_object_defaults_GetNamedBooleanOrDefault,
};

/* =====================================================================
 * Activation Factory & IJsonObjectStatics
 * ===================================================================== */
static const IID IID_IJsonObjectStatics_local =
    { 0x2289f159, 0x54de, 0x45d8, { 0xab, 0xcc, 0x22, 0x60, 0x3f, 0xa0, 0x66, 0xa0 } };

typedef struct IJsonObjectStatics_local IJsonObjectStatics_local;
typedef struct IJsonObjectStatics_localVtbl
{
    HRESULT (WINAPI *QueryInterface)( IJsonObjectStatics_local *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IJsonObjectStatics_local * );
    ULONG (WINAPI *Release)( IJsonObjectStatics_local * );
    HRESULT (WINAPI *GetIids)( IJsonObjectStatics_local *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IJsonObjectStatics_local *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IJsonObjectStatics_local *, TrustLevel * );
    HRESULT (WINAPI *Parse)( IJsonObjectStatics_local *, HSTRING, IJsonObject ** );
    HRESULT (WINAPI *TryParse)( IJsonObjectStatics_local *, HSTRING, IJsonObject **, boolean * );
} IJsonObjectStatics_localVtbl;

struct IJsonObjectStatics_local
{
    const IJsonObjectStatics_localVtbl *lpVtbl;
};

struct json_object_statics
{
    IActivationFactory IActivationFactory_iface;
    IJsonObjectStatics_local IJsonObjectStatics_iface;
    LONG ref;
};

static inline struct json_object_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct json_object_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct json_object_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IJsonObjectStatics_local ))
    {
        *out = &impl->IJsonObjectStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct json_object_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct json_object_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct json_object *impl;

    TRACE( "iface %p, instance %p.\n", iface, instance );

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IJsonObject_iface.lpVtbl = &json_object_vtbl;
    impl->IJsonValue_iface.lpVtbl = &json_object_value_vtbl;
    impl->IMap_HSTRING_IJsonValue_iface.lpVtbl = &json_object_map_vtbl;
    impl->IIterable_IKeyValuePair_HSTRING_IJsonValue_iface.lpVtbl = &json_object_iterable_vtbl;
    impl->IStringable_iface.lpVtbl = &json_object_stringable_vtbl;
    impl->IJsonObjectWithDefaultValues_iface.lpVtbl = &json_object_defaults_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );

    *instance = (IInspectable *)&impl->IJsonObject_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE_( json_object_statics, IJsonObjectStatics_local, struct json_object_statics,
                      impl_from_IJsonObjectStatics, IJsonObjectStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI json_object_statics_Parse( IJsonObjectStatics_local *iface, HSTRING input, IJsonObject **json_object )
{
    IJsonValueStatics *val_statics = NULL;
    IJsonValue *val = NULL;
    JsonValueType type = JsonValueType_Null;
    HRESULT hr;

    TRACE( "iface %p, input %s, json_object %p.\n", iface, debugstr_hstring( input ), json_object );

    if (!json_object) return E_POINTER;
    *json_object = NULL;
    if (!input) return WEB_E_INVALID_JSON_STRING;

    hr = IActivationFactory_QueryInterface( json_value_factory, &IID_IJsonValueStatics, (void **)&val_statics );
    if (FAILED(hr)) return hr;
    hr = IJsonValueStatics_Parse( val_statics, input, &val );
    IJsonValueStatics_Release( val_statics );
    if (FAILED(hr)) return hr;

    hr = IJsonValue_get_ValueType( val, &type );
    if (SUCCEEDED(hr) && type == JsonValueType_Object)
        hr = IJsonValue_GetObject( val, json_object );
    else if (SUCCEEDED(hr))
        hr = WEB_E_INVALID_JSON_STRING;

    IJsonValue_Release( val );
    return hr;
}

static HRESULT WINAPI json_object_statics_TryParse( IJsonObjectStatics_local *iface, HSTRING input,
                                                    IJsonObject **result, boolean *succeeded )
{
    HRESULT hr;

    TRACE( "iface %p, input %s, result %p, succeeded %p.\n", iface, debugstr_hstring( input ), result, succeeded );

    if (!result || !succeeded) return E_POINTER;
    *result = NULL;
    *succeeded = FALSE;
    if (!input) return S_OK;

    hr = json_object_statics_Parse( iface, input, result );
    if (SUCCEEDED(hr))
        *succeeded = TRUE;
    else
        *result = NULL;
    return S_OK;
}

static const IJsonObjectStatics_localVtbl json_object_statics_vtbl =
{
    json_object_statics_QueryInterface,
    json_object_statics_AddRef,
    json_object_statics_Release,
    json_object_statics_GetIids,
    json_object_statics_GetRuntimeClassName,
    json_object_statics_GetTrustLevel,
    json_object_statics_Parse,
    json_object_statics_TryParse,
};

static struct json_object_statics json_object_statics =
{
    {&factory_vtbl},
    {&json_object_statics_vtbl},
    1,
};

IActivationFactory *json_object_factory = &json_object_statics.IActivationFactory_iface;
