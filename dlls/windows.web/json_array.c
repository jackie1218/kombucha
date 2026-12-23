/* WinRT Windows.Data.Json.JsonArray Implementation
 *
 * Copyright (C) 2026 Olivia Ryan
 * Copyright (C) 2026 Kombucha contributors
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

#include <stdlib.h>
#include <string.h>
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(web);

static const IID IID_IReferenceTracker_local =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

static const IID IID_IJsonArrayStatics_local =
    { 0xdb1434a9, 0xe164, 0x499f, { 0x93, 0xe2, 0x8a, 0x8f, 0x49, 0xbb, 0x90, 0xba } };

typedef struct IJsonArrayStatics_local IJsonArrayStatics_local;
typedef struct IJsonArrayStatics_localVtbl
{
    HRESULT (WINAPI *QueryInterface)( IJsonArrayStatics_local *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IJsonArrayStatics_local * );
    ULONG (WINAPI *Release)( IJsonArrayStatics_local * );
    HRESULT (WINAPI *GetIids)( IJsonArrayStatics_local *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IJsonArrayStatics_local *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IJsonArrayStatics_local *, TrustLevel * );
    HRESULT (WINAPI *Parse)( IJsonArrayStatics_local *, HSTRING, IJsonArray ** );
    HRESULT (WINAPI *TryParse)( IJsonArrayStatics_local *, HSTRING, IJsonArray **, boolean * );
} IJsonArrayStatics_localVtbl;

struct IJsonArrayStatics_local
{
    const IJsonArrayStatics_localVtbl *lpVtbl;
};

struct json_array
{
    IJsonArray IJsonArray_iface;
    IJsonValue IJsonValue_iface;
    IVector_IJsonValue IVector_IJsonValue_iface;
    IIterable_IJsonValue IIterable_IJsonValue_iface;
    IStringable IStringable_iface;
    LONG ref;
    SRWLOCK lock;
    IJsonValue **elements;
    UINT32 capacity;
    UINT32 length;
};

static inline struct json_array *impl_from_IJsonArray( IJsonArray *iface )
{
    return CONTAINING_RECORD( iface, struct json_array, IJsonArray_iface );
}

/* =====================================================================
 * String builder helper for Stringify / ToString
 * ===================================================================== */
struct json_arr_strbuf
{
    WCHAR *data;
    size_t len;
    size_t cap;
    BOOL oom;
};

static void arr_strbuf_append_len( struct json_arr_strbuf *sb, const WCHAR *s, size_t n )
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

static void arr_strbuf_append_char( struct json_arr_strbuf *sb, WCHAR ch )
{
    arr_strbuf_append_len( sb, &ch, 1 );
}

static HRESULT json_array_stringify_impl( struct json_array *impl, HSTRING *out )
{
    struct json_arr_strbuf sb = { 0 };
    IJsonValue **snap = NULL;
    UINT32 count = 0, i;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared( &impl->lock );
    count = impl->length;
    if (count)
    {
        snap = malloc( count * sizeof(*snap) );
        if (!snap)
        {
            ReleaseSRWLockShared( &impl->lock );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            snap[i] = impl->elements[i];
            if (snap[i]) IJsonValue_AddRef( snap[i] );
        }
    }
    ReleaseSRWLockShared( &impl->lock );

    arr_strbuf_append_char( &sb, '[' );
    for (i = 0; i < count && !sb.oom; i++)
    {
        if (i > 0) arr_strbuf_append_char( &sb, ',' );
        if (!snap[i])
        {
            arr_strbuf_append_len( &sb, L"null", 4 );
        }
        else
        {
            HSTRING elem_str = NULL;
            hr = IJsonValue_Stringify( snap[i], &elem_str );
            if (FAILED(hr)) break;
            if (elem_str)
            {
                UINT32 elen = 0;
                const WCHAR *ebuf = WindowsGetStringRawBuffer( elem_str, &elen );
                arr_strbuf_append_len( &sb, ebuf, elen );
                WindowsDeleteString( elem_str );
            }
            else
            {
                arr_strbuf_append_len( &sb, L"null", 4 );
            }
        }
    }
    arr_strbuf_append_char( &sb, ']' );

    for (i = 0; i < count; i++)
        if (snap[i]) IJsonValue_Release( snap[i] );
    free( snap );

    if (FAILED(hr))
    {
        free( sb.data );
        return hr;
    }
    if (sb.oom)
    {
        free( sb.data );
        return E_OUTOFMEMORY;
    }

    hr = WindowsCreateString( sb.data ? sb.data : L"[]", sb.data ? (UINT32)sb.len : 2, out );
    free( sb.data );
    return hr;
}

static HRESULT json_array_ensure_capacity_locked( struct json_array *impl, UINT32 needed )
{
    if (needed <= impl->capacity) return S_OK;
    {
        UINT32 new_cap = impl->capacity ? impl->capacity : 16;
        IJsonValue **new_elems;
        while (new_cap < needed) new_cap = new_cap * 3 / 2 + 1;
        new_elems = realloc( impl->elements, new_cap * sizeof(*new_elems) );
        if (!new_elems) return E_OUTOFMEMORY;
        impl->elements = new_elems;
        impl->capacity = new_cap;
    }
    return S_OK;
}

HRESULT json_array_push( IJsonArray *iface, IJsonValue *value )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    HRESULT hr;

    TRACE( "iface %p, value %p.\n", iface, value );

    AcquireSRWLockExclusive( &impl->lock );
    hr = json_array_ensure_capacity_locked( impl, impl->length + 1 );
    if (SUCCEEDED(hr))
    {
        impl->elements[impl->length++] = value;
        if (value) IJsonValue_AddRef( value );
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

/* =====================================================================
 * IIterator<IJsonValue>
 * ===================================================================== */
struct json_array_iterator
{
    IIterator_IJsonValue IIterator_IJsonValue_iface;
    LONG ref;
    IJsonValue **items;
    UINT32 count;
    UINT32 index;
};

static inline struct json_array_iterator *impl_from_IIterator_IJsonValue( IIterator_IJsonValue *iface )
{
    return CONTAINING_RECORD( iface, struct json_array_iterator, IIterator_IJsonValue_iface );
}

static HRESULT WINAPI json_array_iter_QueryInterface( IIterator_IJsonValue *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_local )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IIterator_IJsonValue ))
    {
        *out = iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI json_array_iter_AddRef( IIterator_IJsonValue *iface )
{
    return InterlockedIncrement( &impl_from_IIterator_IJsonValue( iface )->ref );
}

static ULONG WINAPI json_array_iter_Release( IIterator_IJsonValue *iface )
{
    struct json_array_iterator *impl = impl_from_IIterator_IJsonValue( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IJsonValue_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI json_array_iter_GetIids( IIterator_IJsonValue *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI json_array_iter_GetRuntimeClassName( IIterator_IJsonValue *iface, HSTRING *class_name )
{
    *class_name = NULL;
    return S_OK;
}

static HRESULT WINAPI json_array_iter_GetTrustLevel( IIterator_IJsonValue *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI json_array_iter_get_Current( IIterator_IJsonValue *iface, IJsonValue **value )
{
    struct json_array_iterator *impl = impl_from_IIterator_IJsonValue( iface );
    if (!value) return E_POINTER;
    if (impl->index >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[impl->index];
    if (*value) IJsonValue_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI json_array_iter_get_HasCurrent( IIterator_IJsonValue *iface, boolean *value )
{
    struct json_array_iterator *impl = impl_from_IIterator_IJsonValue( iface );
    if (!value) return E_POINTER;
    *value = (impl->index < impl->count);
    return S_OK;
}

static HRESULT WINAPI json_array_iter_MoveNext( IIterator_IJsonValue *iface, boolean *value )
{
    struct json_array_iterator *impl = impl_from_IIterator_IJsonValue( iface );
    if (!value) return E_POINTER;
    if (impl->index < impl->count) impl->index++;
    *value = (impl->index < impl->count);
    return S_OK;
}

static HRESULT WINAPI json_array_iter_GetMany( IIterator_IJsonValue *iface, UINT32 cap, IJsonValue **items, UINT32 *actual )
{
    struct json_array_iterator *impl = impl_from_IIterator_IJsonValue( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        if (items[n]) IJsonValue_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_IJsonValueVtbl json_array_iter_vtbl =
{
    json_array_iter_QueryInterface,
    json_array_iter_AddRef,
    json_array_iter_Release,
    json_array_iter_GetIids,
    json_array_iter_GetRuntimeClassName,
    json_array_iter_GetTrustLevel,
    json_array_iter_get_Current,
    json_array_iter_get_HasCurrent,
    json_array_iter_MoveNext,
    json_array_iter_GetMany,
};

static HRESULT json_array_create_iterator_from_items( IJsonValue **src, UINT32 count, IIterator_IJsonValue **out )
{
    struct json_array_iterator *it;
    UINT32 i;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_IJsonValue_iface.lpVtbl = &json_array_iter_vtbl;
    it->ref = 1;
    it->count = count;
    if (count)
    {
        if (!(it->items = calloc( count, sizeof(*it->items) )))
        {
            free( it );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            it->items[i] = src[i];
            if (it->items[i]) IJsonValue_AddRef( it->items[i] );
        }
    }
    *out = &it->IIterator_IJsonValue_iface;
    return S_OK;
}

/* =====================================================================
 * IVectorView<IJsonValue> (snapshot view)
 * ===================================================================== */
struct json_array_view
{
    IVectorView_IJsonValue IVectorView_IJsonValue_iface;
    IIterable_IJsonValue IIterable_IJsonValue_iface;
    LONG ref;
    IJsonValue **items;
    UINT32 count;
};

static inline struct json_array_view *impl_from_IVectorView_IJsonValue( IVectorView_IJsonValue *iface )
{
    return CONTAINING_RECORD( iface, struct json_array_view, IVectorView_IJsonValue_iface );
}

static HRESULT WINAPI json_array_view_QueryInterface( IVectorView_IJsonValue *iface, REFIID iid, void **out )
{
    struct json_array_view *impl = impl_from_IVectorView_IJsonValue( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_local )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IVectorView_IJsonValue ))
    {
        *out = &impl->IVectorView_IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IJsonValue ))
    {
        *out = &impl->IIterable_IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI json_array_view_AddRef( IVectorView_IJsonValue *iface )
{
    return InterlockedIncrement( &impl_from_IVectorView_IJsonValue( iface )->ref );
}

static ULONG WINAPI json_array_view_Release( IVectorView_IJsonValue *iface )
{
    struct json_array_view *impl = impl_from_IVectorView_IJsonValue( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IJsonValue_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI json_array_view_GetIids( IVectorView_IJsonValue *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI json_array_view_GetRuntimeClassName( IVectorView_IJsonValue *iface, HSTRING *class_name )
{
    *class_name = NULL;
    return S_OK;
}

static HRESULT WINAPI json_array_view_GetTrustLevel( IVectorView_IJsonValue *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI json_array_view_GetAt( IVectorView_IJsonValue *iface, UINT32 index, IJsonValue **value )
{
    struct json_array_view *impl = impl_from_IVectorView_IJsonValue( iface );
    if (!value) return E_POINTER;
    if (index >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[index];
    if (*value) IJsonValue_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI json_array_view_get_Size( IVectorView_IJsonValue *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IVectorView_IJsonValue( iface )->count;
    return S_OK;
}

static HRESULT WINAPI json_array_view_IndexOf( IVectorView_IJsonValue *iface, IJsonValue *val, UINT32 *index, boolean *found )
{
    struct json_array_view *impl = impl_from_IVectorView_IJsonValue( iface );
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == val) { *index = i; *found = TRUE; return S_OK; }
    }
    return S_OK;
}

static HRESULT WINAPI json_array_view_GetMany( IVectorView_IJsonValue *iface, UINT32 start, UINT32 cap, IJsonValue **items, UINT32 *actual )
{
    struct json_array_view *impl = impl_from_IVectorView_IJsonValue( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IJsonValue_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IVectorView_IJsonValueVtbl json_array_view_vtbl =
{
    json_array_view_QueryInterface,
    json_array_view_AddRef,
    json_array_view_Release,
    json_array_view_GetIids,
    json_array_view_GetRuntimeClassName,
    json_array_view_GetTrustLevel,
    json_array_view_GetAt,
    json_array_view_get_Size,
    json_array_view_IndexOf,
    json_array_view_GetMany,
};

DEFINE_IINSPECTABLE_( json_array_view_iter, IIterable_IJsonValue, struct json_array_view,
                      view_from_IIterable_IJsonValue, IIterable_IJsonValue_iface, &impl->IVectorView_IJsonValue_iface )

static HRESULT WINAPI json_array_view_iter_First( IIterable_IJsonValue *iface, IIterator_IJsonValue **out )
{
    struct json_array_view *impl = view_from_IIterable_IJsonValue( iface );
    return json_array_create_iterator_from_items( impl->items, impl->count, out );
}

static const IIterable_IJsonValueVtbl json_array_view_iter_vtbl =
{
    json_array_view_iter_QueryInterface,
    json_array_view_iter_AddRef,
    json_array_view_iter_Release,
    json_array_view_iter_GetIids,
    json_array_view_iter_GetRuntimeClassName,
    json_array_view_iter_GetTrustLevel,
    json_array_view_iter_First,
};

/* =====================================================================
 * IJsonArray
 * ===================================================================== */
static HRESULT WINAPI json_array_QueryInterface( IJsonArray *iface, REFIID iid, void **out )
{
    struct json_array *impl = impl_from_IJsonArray( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_local ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IJsonArray ))
    {
        *out = &impl->IJsonArray_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IJsonValue ))
    {
        *out = &impl->IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IVector_IJsonValue ))
    {
        *out = &impl->IVector_IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IJsonValue ))
    {
        *out = &impl->IIterable_IJsonValue_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IStringable ))
    {
        *out = &impl->IStringable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI json_array_AddRef( IJsonArray *iface )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI json_array_Release( IJsonArray *iface )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->length; i++)
            if (impl->elements[i]) IJsonValue_Release( impl->elements[i] );

        free( impl->elements );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI json_array_GetIids( IJsonArray *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_IJsonArray,
        IID_IJsonValue,
        IID_IVector_IJsonValue,
        IID_IIterable_IJsonValue,
        IID_IStringable,
    };
    if (!iid_count || !iids) return E_POINTER;
    *iids = CoTaskMemAlloc( sizeof(supported) );
    if (!*iids) { *iid_count = 0; return E_OUTOFMEMORY; }
    memcpy( *iids, supported, sizeof(supported) );
    *iid_count = ARRAY_SIZE( supported );
    return S_OK;
}

static HRESULT WINAPI json_array_GetRuntimeClassName( IJsonArray *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_Data_Json_JsonArray,
                                wcslen( RuntimeClass_Windows_Data_Json_JsonArray ), class_name );
}

static HRESULT WINAPI json_array_GetTrustLevel( IJsonArray *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI json_array_GetObjectAt( IJsonArray *iface, UINT32 index, IJsonObject **value )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    IJsonValue *elem = NULL;
    HRESULT hr;

    TRACE( "iface %p, index %u, value %p\n", iface, index, value );

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockShared( &impl->lock ); return E_BOUNDS; }
    elem = impl->elements[index];
    if (elem) IJsonValue_AddRef( elem );
    ReleaseSRWLockShared( &impl->lock );

    if (!elem) return E_ILLEGAL_METHOD_CALL;
    hr = IJsonValue_GetObject( elem, value );
    IJsonValue_Release( elem );
    return hr;
}

static HRESULT WINAPI json_array_GetArrayAt( IJsonArray *iface, UINT32 index, IJsonArray **value )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    IJsonValue *elem = NULL;
    HRESULT hr;

    TRACE( "iface %p, index %u, value %p\n", iface, index, value );

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockShared( &impl->lock ); return E_BOUNDS; }
    elem = impl->elements[index];
    if (elem) IJsonValue_AddRef( elem );
    ReleaseSRWLockShared( &impl->lock );

    if (!elem) return E_ILLEGAL_METHOD_CALL;
    hr = IJsonValue_GetArray( elem, value );
    IJsonValue_Release( elem );
    return hr;
}

static HRESULT WINAPI json_array_GetStringAt( IJsonArray *iface, UINT32 index, HSTRING *value )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    IJsonValue *elem = NULL;
    HRESULT hr;

    TRACE( "iface %p, index %u, value %p\n", iface, index, value );

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockShared( &impl->lock ); return E_BOUNDS; }
    elem = impl->elements[index];
    if (elem) IJsonValue_AddRef( elem );
    ReleaseSRWLockShared( &impl->lock );

    if (!elem) return E_ILLEGAL_METHOD_CALL;
    hr = IJsonValue_GetString( elem, value );
    IJsonValue_Release( elem );
    return hr;
}

static HRESULT WINAPI json_array_GetNumberAt( IJsonArray *iface, UINT32 index, DOUBLE *value )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    IJsonValue *elem = NULL;
    HRESULT hr;

    TRACE( "iface %p, index %u, value %p\n", iface, index, value );

    if (!value) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockShared( &impl->lock ); return E_BOUNDS; }
    elem = impl->elements[index];
    if (elem) IJsonValue_AddRef( elem );
    ReleaseSRWLockShared( &impl->lock );

    if (!elem) return E_ILLEGAL_METHOD_CALL;
    hr = IJsonValue_GetNumber( elem, value );
    IJsonValue_Release( elem );
    return hr;
}

static HRESULT WINAPI json_array_GetBooleanAt( IJsonArray *iface, UINT32 index, boolean *value )
{
    struct json_array *impl = impl_from_IJsonArray( iface );
    IJsonValue *elem = NULL;
    HRESULT hr;

    TRACE( "iface %p, index %u, value %p\n", iface, index, value );

    if (!value) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockShared( &impl->lock ); return E_BOUNDS; }
    elem = impl->elements[index];
    if (elem) IJsonValue_AddRef( elem );
    ReleaseSRWLockShared( &impl->lock );

    if (!elem) return E_ILLEGAL_METHOD_CALL;
    hr = IJsonValue_GetBoolean( elem, value );
    IJsonValue_Release( elem );
    return hr;
}

static const struct IJsonArrayVtbl json_array_vtbl =
{
    json_array_QueryInterface,
    json_array_AddRef,
    json_array_Release,
    /* IInspectable methods */
    json_array_GetIids,
    json_array_GetRuntimeClassName,
    json_array_GetTrustLevel,
    /* IJsonArray methods */
    json_array_GetObjectAt,
    json_array_GetArrayAt,
    json_array_GetStringAt,
    json_array_GetNumberAt,
    json_array_GetBooleanAt,
};

/* =====================================================================
 * IJsonValue
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_array_val, IJsonValue, struct json_array, IJsonArray_iface )

static HRESULT WINAPI json_array_val_get_ValueType( IJsonValue *iface, JsonValueType *value )
{
    if (!value) return E_POINTER;
    *value = JsonValueType_Array;
    return S_OK;
}

static HRESULT WINAPI json_array_val_Stringify( IJsonValue *iface, HSTRING *value )
{
    return json_array_stringify_impl( impl_from_IJsonValue( iface ), value );
}

static HRESULT WINAPI json_array_val_GetString( IJsonValue *iface, HSTRING *value )
{
    if (value) *value = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI json_array_val_GetNumber( IJsonValue *iface, DOUBLE *value )
{
    if (value) *value = 0.0;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI json_array_val_GetBoolean( IJsonValue *iface, boolean *value )
{
    if (value) *value = FALSE;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI json_array_val_GetArray( IJsonValue *iface, IJsonArray **value )
{
    struct json_array *impl = impl_from_IJsonValue( iface );
    if (!value) return E_POINTER;
    *value = &impl->IJsonArray_iface;
    IJsonArray_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI json_array_val_GetObject( IJsonValue *iface, IJsonObject **value )
{
    if (value) *value = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static const IJsonValueVtbl json_array_value_vtbl =
{
    json_array_val_QueryInterface,
    json_array_val_AddRef,
    json_array_val_Release,
    json_array_val_GetIids,
    json_array_val_GetRuntimeClassName,
    json_array_val_GetTrustLevel,
    json_array_val_get_ValueType,
    json_array_val_Stringify,
    json_array_val_GetString,
    json_array_val_GetNumber,
    json_array_val_GetBoolean,
    json_array_val_GetArray,
    json_array_val_GetObject,
};

/* =====================================================================
 * IStringable
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_array_str, IStringable, struct json_array, IJsonArray_iface )

static HRESULT WINAPI json_array_str_ToString( IStringable *iface, HSTRING *value )
{
    return json_array_stringify_impl( impl_from_IStringable( iface ), value );
}

static const IStringableVtbl json_array_stringable_vtbl =
{
    json_array_str_QueryInterface,
    json_array_str_AddRef,
    json_array_str_Release,
    json_array_str_GetIids,
    json_array_str_GetRuntimeClassName,
    json_array_str_GetTrustLevel,
    json_array_str_ToString,
};

/* =====================================================================
 * IVector<IJsonValue>
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_array_vec, IVector_IJsonValue, struct json_array, IJsonArray_iface )

static HRESULT WINAPI json_array_vec_GetAt( IVector_IJsonValue *iface, UINT32 index, IJsonValue **value )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    if (!value) return E_POINTER;
    *value = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockShared( &impl->lock ); return E_BOUNDS; }
    *value = impl->elements[index];
    if (*value) IJsonValue_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI json_array_vec_get_Size( IVector_IJsonValue *iface, UINT32 *value )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->length;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI json_array_vec_GetView( IVector_IJsonValue *iface, IVectorView_IJsonValue **out )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    struct json_array_view *view;
    UINT32 i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(view = calloc( 1, sizeof(*view) ))) return E_OUTOFMEMORY;
    view->IVectorView_IJsonValue_iface.lpVtbl = &json_array_view_vtbl;
    view->IIterable_IJsonValue_iface.lpVtbl = &json_array_view_iter_vtbl;
    view->ref = 1;

    AcquireSRWLockShared( &impl->lock );
    view->count = impl->length;
    if (view->count)
    {
        view->items = calloc( view->count, sizeof(*view->items) );
        if (!view->items)
        {
            ReleaseSRWLockShared( &impl->lock );
            free( view );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < view->count; i++)
        {
            view->items[i] = impl->elements[i];
            if (view->items[i]) IJsonValue_AddRef( view->items[i] );
        }
    }
    ReleaseSRWLockShared( &impl->lock );

    *out = &view->IVectorView_IJsonValue_iface;
    return S_OK;
}

static HRESULT WINAPI json_array_vec_IndexOf( IVector_IJsonValue *iface, IJsonValue *val, UINT32 *index, boolean *found )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    AcquireSRWLockShared( &impl->lock );
    for (i = 0; i < impl->length; i++)
    {
        if (impl->elements[i] == val) { *index = i; *found = TRUE; break; }
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI json_array_vec_SetAt( IVector_IJsonValue *iface, UINT32 index, IJsonValue *val )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    IJsonValue *old;
    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockExclusive( &impl->lock ); return E_BOUNDS; }
    old = impl->elements[index];
    impl->elements[index] = val;
    if (val) IJsonValue_AddRef( val );
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IJsonValue_Release( old );
    return S_OK;
}

static HRESULT WINAPI json_array_vec_InsertAt( IVector_IJsonValue *iface, UINT32 index, IJsonValue *val )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    if (index > impl->length) { ReleaseSRWLockExclusive( &impl->lock ); return E_BOUNDS; }
    hr = json_array_ensure_capacity_locked( impl, impl->length + 1 );
    if (SUCCEEDED(hr))
    {
        if (index < impl->length)
            memmove( &impl->elements[index + 1], &impl->elements[index], (impl->length - index) * sizeof(*impl->elements) );
        impl->elements[index] = val;
        if (val) IJsonValue_AddRef( val );
        impl->length++;
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI json_array_vec_RemoveAt( IVector_IJsonValue *iface, UINT32 index )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    IJsonValue *old;
    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->length) { ReleaseSRWLockExclusive( &impl->lock ); return E_BOUNDS; }
    old = impl->elements[index];
    if (index + 1 < impl->length)
        memmove( &impl->elements[index], &impl->elements[index + 1], (impl->length - index - 1) * sizeof(*impl->elements) );
    impl->length--;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IJsonValue_Release( old );
    return S_OK;
}

static HRESULT WINAPI json_array_vec_Append( IVector_IJsonValue *iface, IJsonValue *val )
{
    return json_array_push( &impl_from_IVector_IJsonValue( iface )->IJsonArray_iface, val );
}

static HRESULT WINAPI json_array_vec_RemoveAtEnd( IVector_IJsonValue *iface )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    IJsonValue *old;
    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->length) { ReleaseSRWLockExclusive( &impl->lock ); return E_BOUNDS; }
    old = impl->elements[--impl->length];
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IJsonValue_Release( old );
    return S_OK;
}

static HRESULT WINAPI json_array_vec_Clear( IVector_IJsonValue *iface )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    IJsonValue **old;
    UINT32 old_len, i;
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->elements;
    old_len = impl->length;
    impl->elements = NULL;
    impl->length = 0;
    impl->capacity = 0;
    ReleaseSRWLockExclusive( &impl->lock );
    for (i = 0; i < old_len; i++)
        if (old[i]) IJsonValue_Release( old[i] );
    free( old );
    return S_OK;
}

static HRESULT WINAPI json_array_vec_GetMany( IVector_IJsonValue *iface, UINT32 start, UINT32 cap, IJsonValue **items, UINT32 *actual )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    while (n < cap && start + n < impl->length)
    {
        items[n] = impl->elements[start + n];
        if (items[n]) IJsonValue_AddRef( items[n] );
        n++;
    }
    ReleaseSRWLockShared( &impl->lock );
    *actual = n;
    return S_OK;
}

static HRESULT WINAPI json_array_vec_ReplaceAll( IVector_IJsonValue *iface, UINT32 count, IJsonValue **items )
{
    struct json_array *impl = impl_from_IVector_IJsonValue( iface );
    IJsonValue **new_elems = NULL, **old_elems;
    UINT32 old_len, i;

    if (count)
    {
        if (!(new_elems = malloc( count * sizeof(*new_elems) ))) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
        {
            new_elems[i] = items[i];
            if (new_elems[i]) IJsonValue_AddRef( new_elems[i] );
        }
    }

    AcquireSRWLockExclusive( &impl->lock );
    old_elems = impl->elements;
    old_len = impl->length;
    impl->elements = new_elems;
    impl->length = count;
    impl->capacity = count;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_len; i++)
        if (old_elems[i]) IJsonValue_Release( old_elems[i] );
    free( old_elems );
    return S_OK;
}

static const IVector_IJsonValueVtbl json_array_vec_vtbl =
{
    json_array_vec_QueryInterface,
    json_array_vec_AddRef,
    json_array_vec_Release,
    json_array_vec_GetIids,
    json_array_vec_GetRuntimeClassName,
    json_array_vec_GetTrustLevel,
    json_array_vec_GetAt,
    json_array_vec_get_Size,
    json_array_vec_GetView,
    json_array_vec_IndexOf,
    json_array_vec_SetAt,
    json_array_vec_InsertAt,
    json_array_vec_RemoveAt,
    json_array_vec_Append,
    json_array_vec_RemoveAtEnd,
    json_array_vec_Clear,
    json_array_vec_GetMany,
    json_array_vec_ReplaceAll,
};

/* =====================================================================
 * IIterable<IJsonValue>
 * ===================================================================== */
DEFINE_IINSPECTABLE( json_array_iterable, IIterable_IJsonValue, struct json_array, IJsonArray_iface )

static HRESULT WINAPI json_array_iterable_First( IIterable_IJsonValue *iface, IIterator_IJsonValue **out )
{
    struct json_array *impl = impl_from_IIterable_IJsonValue( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = json_array_create_iterator_from_items( impl->elements, impl->length, out );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IIterable_IJsonValueVtbl json_array_iterable_vtbl =
{
    json_array_iterable_QueryInterface,
    json_array_iterable_AddRef,
    json_array_iterable_Release,
    json_array_iterable_GetIids,
    json_array_iterable_GetRuntimeClassName,
    json_array_iterable_GetTrustLevel,
    json_array_iterable_First,
};

/* =====================================================================
 * Activation Factory & IJsonArrayStatics
 * ===================================================================== */
struct json_array_statics
{
    IActivationFactory IActivationFactory_iface;
    IJsonArrayStatics_local IJsonArrayStatics_iface;
    LONG ref;
};

static inline struct json_array_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct json_array_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct json_array_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_local ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IJsonArrayStatics_local ))
    {
        *out = &impl->IJsonArrayStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct json_array_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct json_array_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    *class_name = NULL;
    return S_OK;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct json_array *impl;

    TRACE( "iface %p, instance %p.\n", iface, instance );

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IJsonArray_iface.lpVtbl = &json_array_vtbl;
    impl->IJsonValue_iface.lpVtbl = &json_array_value_vtbl;
    impl->IVector_IJsonValue_iface.lpVtbl = &json_array_vec_vtbl;
    impl->IIterable_IJsonValue_iface.lpVtbl = &json_array_iterable_vtbl;
    impl->IStringable_iface.lpVtbl = &json_array_stringable_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );

    *instance = (IInspectable *)&impl->IJsonArray_iface;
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

DEFINE_IINSPECTABLE_( json_array_statics, IJsonArrayStatics_local, struct json_array_statics,
                      impl_from_IJsonArrayStatics, IJsonArrayStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI json_array_statics_Parse( IJsonArrayStatics_local *iface, HSTRING input, IJsonArray **json_array )
{
    IJsonValueStatics *val_statics = NULL;
    IJsonValue *val = NULL;
    JsonValueType type = JsonValueType_Null;
    HRESULT hr;

    TRACE( "iface %p, input %s, json_array %p.\n", iface, debugstr_hstring( input ), json_array );

    if (!json_array) return E_POINTER;
    *json_array = NULL;
    if (!input) return WEB_E_INVALID_JSON_STRING;

    hr = IActivationFactory_QueryInterface( json_value_factory, &IID_IJsonValueStatics, (void **)&val_statics );
    if (FAILED(hr)) return hr;
    hr = IJsonValueStatics_Parse( val_statics, input, &val );
    IJsonValueStatics_Release( val_statics );
    if (FAILED(hr)) return hr;

    hr = IJsonValue_get_ValueType( val, &type );
    if (SUCCEEDED(hr) && type == JsonValueType_Array)
        hr = IJsonValue_GetArray( val, json_array );
    else if (SUCCEEDED(hr))
        hr = WEB_E_INVALID_JSON_STRING;

    IJsonValue_Release( val );
    return hr;
}

static HRESULT WINAPI json_array_statics_TryParse( IJsonArrayStatics_local *iface, HSTRING input,
                                                   IJsonArray **result, boolean *succeeded )
{
    HRESULT hr;

    TRACE( "iface %p, input %s, result %p, succeeded %p.\n", iface, debugstr_hstring( input ), result, succeeded );

    if (!result || !succeeded) return E_POINTER;
    *result = NULL;
    *succeeded = FALSE;
    if (!input) return S_OK;

    hr = json_array_statics_Parse( iface, input, result );
    if (SUCCEEDED(hr))
        *succeeded = TRUE;
    else
        *result = NULL;
    return S_OK;
}

static const IJsonArrayStatics_localVtbl json_array_statics_vtbl =
{
    json_array_statics_QueryInterface,
    json_array_statics_AddRef,
    json_array_statics_Release,
    json_array_statics_GetIids,
    json_array_statics_GetRuntimeClassName,
    json_array_statics_GetTrustLevel,
    json_array_statics_Parse,
    json_array_statics_TryParse,
};

static struct json_array_statics json_array_statics =
{
    {&factory_vtbl},
    {&json_array_statics_vtbl},
    1,
};

IActivationFactory *json_array_factory = &json_array_statics.IActivationFactory_iface;
