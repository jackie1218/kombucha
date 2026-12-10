/* WinRT Windows.Storage FileIO & PathIO Implementation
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

#include "private.h"

/* ---- HSTRING Collection Implementation (IVector<HSTRING>, IVectorView<HSTRING>, IIterator<HSTRING>) ---- */

struct hstring_iterator
{
    IIterator_HSTRING IIterator_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING *items;
    UINT32 count;
    UINT32 index;
};

static inline struct hstring_iterator *hstr_iter_from_iface( IIterator_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_HSTRING_iface );
}

static HRESULT WINAPI hstr_iter_QueryInterface( IIterator_HSTRING *iface, REFIID iid, void **out )
{
    struct hstring_iterator *impl = hstr_iter_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_HSTRING ))
    {
        *out = &impl->IIterator_HSTRING_iface;
        IIterator_HSTRING_AddRef( &impl->IIterator_HSTRING_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IIterator_HSTRING_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI hstr_iter_AddRef( IIterator_HSTRING *iface ) { return InterlockedIncrement( &hstr_iter_from_iface( iface )->ref ); }
static ULONG WINAPI hstr_iter_Release( IIterator_HSTRING *iface )
{
    struct hstring_iterator *impl = hstr_iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) WindowsDeleteString( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hstr_iter_GetIids( IIterator_HSTRING *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IIterator_HSTRING };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI hstr_iter_GetRuntimeClassName( IIterator_HSTRING *iface, HSTRING *n )
{
    return storage_make_hstring( L"Windows.Foundation.Collections.IIterator`1<String>", n );
}
static HRESULT WINAPI hstr_iter_GetTrustLevel( IIterator_HSTRING *iface, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI hstr_iter_get_Current( IIterator_HSTRING *iface, HSTRING *current )
{
    struct hstring_iterator *impl = hstr_iter_from_iface( iface );
    if (!current) return E_INVALIDARG;
    *current = NULL;
    if (impl->index >= impl->count) return E_BOUNDS;
    return WindowsDuplicateString( impl->items[impl->index], current );
}
static HRESULT WINAPI hstr_iter_get_HasCurrent( IIterator_HSTRING *iface, boolean *has_current )
{
    struct hstring_iterator *impl = hstr_iter_from_iface( iface );
    if (!has_current) return E_INVALIDARG;
    *has_current = (impl->index < impl->count);
    return S_OK;
}
static HRESULT WINAPI hstr_iter_MoveNext( IIterator_HSTRING *iface, boolean *has_current )
{
    struct hstring_iterator *impl = hstr_iter_from_iface( iface );
    if (!has_current) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *has_current = (impl->index < impl->count);
    return S_OK;
}
static HRESULT WINAPI hstr_iter_GetMany( IIterator_HSTRING *iface, UINT32 cap, HSTRING *items, UINT32 *actual )
{
    struct hstring_iterator *impl = hstr_iter_from_iface( iface );
    UINT32 n = 0;
    HRESULT hr = S_OK;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (cap && !items) return E_INVALIDARG;

    while (n < cap && impl->index < impl->count)
    {
        if (FAILED(hr = WindowsDuplicateString( impl->items[impl->index], &items[n] )))
        {
            while (n > 0) WindowsDeleteString( items[--n] );
            return hr;
        }
        impl->index++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct IIterator_HSTRINGVtbl hstr_iter_vtbl =
{
    hstr_iter_QueryInterface, hstr_iter_AddRef, hstr_iter_Release,
    hstr_iter_GetIids, hstr_iter_GetRuntimeClassName, hstr_iter_GetTrustLevel,
    hstr_iter_get_Current, hstr_iter_get_HasCurrent, hstr_iter_MoveNext, hstr_iter_GetMany,
};

static HRESULT hstr_iter_create( HSTRING *src, UINT32 count, IIterator_HSTRING **out )
{
    struct hstring_iterator *impl;
    UINT32 i;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IIterator_HSTRING_iface.lpVtbl = &hstr_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(HSTRING) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            HRESULT hr = WindowsDuplicateString( src[i], &impl->items[i] );
            if (FAILED(hr))
            {
                while (i > 0) WindowsDeleteString( impl->items[--i] );
                free( impl->items );
                free( impl );
                return hr;
            }
        }
        impl->count = count;
    }
    *out = &impl->IIterator_HSTRING_iface;
    return S_OK;
}

struct hstring_vector_view
{
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING *items;
    UINT32 count;
};

static inline struct hstring_vector_view *hstr_view_from_iface( IVectorView_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct hstring_vector_view, IVectorView_HSTRING_iface );
}

static HRESULT WINAPI hstr_view_QueryInterface( IVectorView_HSTRING *iface, REFIID iid, void **out )
{
    struct hstring_vector_view *impl = hstr_view_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_HSTRING ))
        *out = &impl->IVectorView_HSTRING_iface;
    else if (IsEqualGUID( iid, &IID_IIterable_HSTRING ))
        *out = &impl->IIterable_HSTRING_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IVectorView_HSTRING_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IVectorView_HSTRING_AddRef( &impl->IVectorView_HSTRING_iface );
    return S_OK;
}
static ULONG WINAPI hstr_view_AddRef( IVectorView_HSTRING *iface ) { return InterlockedIncrement( &hstr_view_from_iface( iface )->ref ); }
static ULONG WINAPI hstr_view_Release( IVectorView_HSTRING *iface )
{
    struct hstring_vector_view *impl = hstr_view_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) WindowsDeleteString( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hstr_view_GetIids( IVectorView_HSTRING *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IVectorView_HSTRING, IID_IIterable_HSTRING };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI hstr_view_GetRuntimeClassName( IVectorView_HSTRING *iface, HSTRING *n )
{
    return storage_make_hstring( L"Windows.Foundation.Collections.IVectorView`1<String>", n );
}
static HRESULT WINAPI hstr_view_GetTrustLevel( IVectorView_HSTRING *iface, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI hstr_view_GetAt( IVectorView_HSTRING *iface, UINT32 index, HSTRING *value )
{
    struct hstring_vector_view *impl = hstr_view_from_iface( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    return WindowsDuplicateString( impl->items[index], value );
}
static HRESULT WINAPI hstr_view_get_Size( IVectorView_HSTRING *iface, UINT32 *value )
{
    if (!value) return E_INVALIDARG;
    *value = hstr_view_from_iface( iface )->count;
    return S_OK;
}
static HRESULT WINAPI hstr_view_IndexOf( IVectorView_HSTRING *iface, HSTRING element, UINT32 *index, boolean *found )
{
    struct hstring_vector_view *impl = hstr_view_from_iface( iface );
    UINT32 i;
    INT32 cmp = 0;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal( impl->items[i], element, &cmp )) && cmp == 0)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}
static HRESULT WINAPI hstr_view_GetMany( IVectorView_HSTRING *iface, UINT32 start, UINT32 cap, HSTRING *items, UINT32 *actual )
{
    struct hstring_vector_view *impl = hstr_view_from_iface( iface );
    UINT32 n = 0;
    HRESULT hr;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (cap && !items) return E_INVALIDARG;
    while (n < cap && start + n < impl->count)
    {
        if (FAILED(hr = WindowsDuplicateString( impl->items[start + n], &items[n] )))
        {
            while (n > 0) WindowsDeleteString( items[--n] );
            return hr;
        }
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct IVectorView_HSTRINGVtbl hstr_view_vtbl =
{
    hstr_view_QueryInterface, hstr_view_AddRef, hstr_view_Release,
    hstr_view_GetIids, hstr_view_GetRuntimeClassName, hstr_view_GetTrustLevel,
    hstr_view_GetAt, hstr_view_get_Size, hstr_view_IndexOf, hstr_view_GetMany,
};

DEFINE_IINSPECTABLE( hstr_view_iter, IIterable_HSTRING, struct hstring_vector_view, IVectorView_HSTRING_iface )
static HRESULT WINAPI hstr_view_iter_First( IIterable_HSTRING *iface, IIterator_HSTRING **first )
{
    struct hstring_vector_view *impl = hstr_view_iter_impl_from( iface );
    if (!first) return E_INVALIDARG;
    return hstr_iter_create( impl->items, impl->count, first );
}
static const struct IIterable_HSTRINGVtbl hstr_view_iter_vtbl =
{
    hstr_view_iter_QueryInterface, hstr_view_iter_AddRef, hstr_view_iter_Release,
    hstr_view_iter_GetIids, hstr_view_iter_GetRuntimeClassName, hstr_view_iter_GetTrustLevel,
    hstr_view_iter_First,
};

static HRESULT hstr_view_create( HSTRING *src, UINT32 count, IVectorView_HSTRING **out )
{
    struct hstring_vector_view *impl;
    UINT32 i;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IVectorView_HSTRING_iface.lpVtbl = &hstr_view_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &hstr_view_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(HSTRING) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            HRESULT hr = WindowsDuplicateString( src[i], &impl->items[i] );
            if (FAILED(hr))
            {
                while (i > 0) WindowsDeleteString( impl->items[--i] );
                free( impl->items );
                free( impl );
                return hr;
            }
        }
        impl->count = count;
    }
    *out = &impl->IVectorView_HSTRING_iface;
    return S_OK;
}

struct hstring_vector
{
    IVector_HSTRING IVector_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    HSTRING *items;
    UINT32 count;
    UINT32 cap;
};

static inline struct hstring_vector *hstr_vec_from_iface( IVector_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct hstring_vector, IVector_HSTRING_iface );
}

static HRESULT WINAPI hstr_vec_QueryInterface( IVector_HSTRING *iface, REFIID iid, void **out )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVector_HSTRING ))
        *out = &impl->IVector_HSTRING_iface;
    else if (IsEqualGUID( iid, &IID_IIterable_HSTRING ))
        *out = &impl->IIterable_HSTRING_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IVector_HSTRING_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IVector_HSTRING_AddRef( &impl->IVector_HSTRING_iface );
    return S_OK;
}
static ULONG WINAPI hstr_vec_AddRef( IVector_HSTRING *iface ) { return InterlockedIncrement( &hstr_vec_from_iface( iface )->ref ); }
static ULONG WINAPI hstr_vec_Release( IVector_HSTRING *iface )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) WindowsDeleteString( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hstr_vec_GetIids( IVector_HSTRING *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IVector_HSTRING, IID_IIterable_HSTRING };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI hstr_vec_GetRuntimeClassName( IVector_HSTRING *iface, HSTRING *n )
{
    return storage_make_hstring( L"Windows.Foundation.Collections.IVector`1<String>", n );
}
static HRESULT WINAPI hstr_vec_GetTrustLevel( IVector_HSTRING *iface, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT hstr_vec_reserve_locked( struct hstring_vector *impl, UINT32 needed )
{
    size_t max_items = (~(size_t)0) / sizeof(HSTRING);
    UINT32 new_cap;
    HSTRING *grown;

    if (needed <= impl->cap) return S_OK;
    if ((size_t)needed > max_items) return E_OUTOFMEMORY;
    if (impl->cap > (~(UINT32)0) / 2 || (size_t)impl->cap > max_items / 2)
        new_cap = needed;
    else
    {
        new_cap = impl->cap ? impl->cap * 2 : 16;
        if (new_cap < needed) new_cap = needed;
    }
    if ((size_t)new_cap > max_items) new_cap = needed;
    if (!(grown = realloc( impl->items, (size_t)new_cap * sizeof(HSTRING) ))) return E_OUTOFMEMORY;
    impl->items = grown;
    impl->cap = new_cap;
    return S_OK;
}

static HRESULT WINAPI hstr_vec_GetAt( IVector_HSTRING *iface, UINT32 index, HSTRING *value )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    EnterCriticalSection( &impl->cs );
    hr = (index >= impl->count) ? E_BOUNDS : WindowsDuplicateString( impl->items[index], value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI hstr_vec_get_Size( IVector_HSTRING *iface, UINT32 *value )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    if (!value) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    *value = impl->count;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_GetView( IVector_HSTRING *iface, IVectorView_HSTRING **value )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    hr = hstr_view_create( impl->items, impl->count, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI hstr_vec_IndexOf( IVector_HSTRING *iface, HSTRING element, UINT32 *index, boolean *found )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    UINT32 i;
    INT32 cmp = 0;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal( impl->items[i], element, &cmp )) && cmp == 0)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_SetAt( IVector_HSTRING *iface, UINT32 index, HSTRING value )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HSTRING dup = NULL, old = NULL;
    HRESULT hr;

    if (FAILED(hr = WindowsDuplicateString( value, &dup ))) return hr;
    EnterCriticalSection( &impl->cs );
    if (index >= impl->count)
    {
        LeaveCriticalSection( &impl->cs );
        WindowsDeleteString( dup );
        return E_BOUNDS;
    }
    old = impl->items[index];
    impl->items[index] = dup;
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_InsertAt( IVector_HSTRING *iface, UINT32 index, HSTRING value )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HSTRING dup = NULL;
    HRESULT hr;

    if (FAILED(hr = WindowsDuplicateString( value, &dup ))) return hr;
    EnterCriticalSection( &impl->cs );
    if (index > impl->count)
    {
        LeaveCriticalSection( &impl->cs );
        WindowsDeleteString( dup );
        return E_BOUNDS;
    }
    if (FAILED(hr = hstr_vec_reserve_locked( impl, impl->count + 1 )))
    {
        LeaveCriticalSection( &impl->cs );
        WindowsDeleteString( dup );
        return hr;
    }
    if (index < impl->count)
        memmove( &impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(HSTRING) );
    impl->items[index] = dup;
    impl->count++;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_RemoveAt( IVector_HSTRING *iface, UINT32 index )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HSTRING old;

    EnterCriticalSection( &impl->cs );
    if (index >= impl->count)
    {
        LeaveCriticalSection( &impl->cs );
        return E_BOUNDS;
    }
    old = impl->items[index];
    if (index + 1 < impl->count)
        memmove( &impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(HSTRING) );
    impl->count--;
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_Append( IVector_HSTRING *iface, HSTRING value )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HSTRING dup = NULL;
    HRESULT hr;

    if (FAILED(hr = WindowsDuplicateString( value, &dup ))) return hr;
    EnterCriticalSection( &impl->cs );
    if (FAILED(hr = hstr_vec_reserve_locked( impl, impl->count + 1 )))
    {
        LeaveCriticalSection( &impl->cs );
        WindowsDeleteString( dup );
        return hr;
    }
    impl->items[impl->count++] = dup;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_RemoveAtEnd( IVector_HSTRING *iface )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HSTRING old;

    EnterCriticalSection( &impl->cs );
    if (!impl->count)
    {
        LeaveCriticalSection( &impl->cs );
        return E_BOUNDS;
    }
    old = impl->items[--impl->count];
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_Clear( IVector_HSTRING *iface )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    UINT32 i;

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++) WindowsDeleteString( impl->items[i] );
    impl->count = 0;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_GetMany( IVector_HSTRING *iface, UINT32 start, UINT32 cap, HSTRING *items, UINT32 *actual )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    UINT32 n = 0;
    HRESULT hr = S_OK;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (cap && !items) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    while (n < cap && start + n < impl->count)
    {
        if (FAILED(hr = WindowsDuplicateString( impl->items[start + n], &items[n] )))
        {
            while (n > 0) WindowsDeleteString( items[--n] );
            LeaveCriticalSection( &impl->cs );
            return hr;
        }
        n++;
    }
    LeaveCriticalSection( &impl->cs );
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI hstr_vec_ReplaceAll( IVector_HSTRING *iface, UINT32 count, HSTRING *items )
{
    struct hstring_vector *impl = hstr_vec_from_iface( iface );
    HSTRING *copy = NULL;
    UINT32 i;
    HRESULT hr = S_OK;

    if (count && !items) return E_INVALIDARG;
    if (count)
    {
        if (!(copy = calloc( count, sizeof(HSTRING) ))) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
        {
            if (FAILED(hr = WindowsDuplicateString( items[i], &copy[i] )))
            {
                while (i > 0) WindowsDeleteString( copy[--i] );
                free( copy );
                return hr;
            }
        }
    }

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++) WindowsDeleteString( impl->items[i] );
    free( impl->items );
    impl->items = copy;
    impl->count = count;
    impl->cap = count;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const struct IVector_HSTRINGVtbl hstr_vec_vtbl =
{
    hstr_vec_QueryInterface, hstr_vec_AddRef, hstr_vec_Release,
    hstr_vec_GetIids, hstr_vec_GetRuntimeClassName, hstr_vec_GetTrustLevel,
    hstr_vec_GetAt, hstr_vec_get_Size, hstr_vec_GetView, hstr_vec_IndexOf,
    hstr_vec_SetAt, hstr_vec_InsertAt, hstr_vec_RemoveAt, hstr_vec_Append,
    hstr_vec_RemoveAtEnd, hstr_vec_Clear, hstr_vec_GetMany, hstr_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE( hstr_vec_iter, IIterable_HSTRING, struct hstring_vector, IVector_HSTRING_iface )
static HRESULT WINAPI hstr_vec_iter_First( IIterable_HSTRING *iface, IIterator_HSTRING **first )
{
    struct hstring_vector *impl = hstr_vec_iter_impl_from( iface );
    HRESULT hr;
    if (!first) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    hr = hstr_iter_create( impl->items, impl->count, first );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static const struct IIterable_HSTRINGVtbl hstr_vec_iter_vtbl =
{
    hstr_vec_iter_QueryInterface, hstr_vec_iter_AddRef, hstr_vec_iter_Release,
    hstr_vec_iter_GetIids, hstr_vec_iter_GetRuntimeClassName, hstr_vec_iter_GetTrustLevel,
    hstr_vec_iter_First,
};

static HRESULT hstr_vec_create( IVector_HSTRING **out )
{
    struct hstring_vector *impl;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IVector_HSTRING_iface.lpVtbl = &hstr_vec_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &hstr_vec_iter_vtbl;
    impl->ref = 1;
    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": hstring_vector.cs" );
    *out = &impl->IVector_HSTRING_iface;
    return S_OK;
}

/* ---- Core File I/O, BOM & Encoding Logic ---- */

static HRESULT read_entire_file( const WCHAR *path, BYTE **out_data, UINT32 *out_size )
{
    HANDLE h;
    LARGE_INTEGER fsize;
    BYTE *buf = NULL;
    DWORD total = 0, got;

    *out_data = NULL;
    *out_size = 0;

    h = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (h == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32( GetLastError() );

    if (!GetFileSizeEx( h, &fsize ))
    {
        HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
        CloseHandle( h );
        return hr;
    }

    if (fsize.QuadPart < 0 || fsize.QuadPart > 0x7FFFFFFF)
    {
        CloseHandle( h );
        return E_OUTOFMEMORY;
    }

    if (fsize.QuadPart == 0)
    {
        CloseHandle( h );
        return S_OK;
    }

    if (!(buf = malloc( (size_t)fsize.QuadPart )))
    {
        CloseHandle( h );
        return E_OUTOFMEMORY;
    }

    while (total < (DWORD)fsize.QuadPart)
    {
        if (!ReadFile( h, buf + total, (DWORD)fsize.QuadPart - total, &got, NULL ))
        {
            HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
            free( buf );
            CloseHandle( h );
            return hr;
        }
        if (!got) break;
        total += got;
    }
    CloseHandle( h );

    *out_data = buf;
    *out_size = total;
    return S_OK;
}

static HRESULT write_entire_file( const WCHAR *path, const BYTE *data, UINT32 len )
{
    HANDLE h;
    DWORD written = 0, done;
    HRESULT hr = S_OK;

    h = CreateFileW( path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (h == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32( GetLastError() );

    while (written < len)
    {
        done = 0;
        if (!WriteFile( h, data + written, len - written, &done, NULL ))
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            break;
        }
        if (!done)
        {
            hr = E_FAIL;
            break;
        }
        written += done;
    }

    if (SUCCEEDED(hr) && !SetEndOfFile( h ))
        hr = HRESULT_FROM_WIN32( GetLastError() );

    CloseHandle( h );
    return hr;
}

static HRESULT decode_bytes_to_hstring( const BYTE *raw, UINT32 raw_len, BOOL auto_detect,
        UnicodeEncoding enc, HSTRING *out )
{
    const BYTE *payload = raw;
    UINT32 plen = raw_len;

    *out = NULL;
    if (!raw_len) return S_OK;

    if (auto_detect)
    {
        if (raw_len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            enc = UnicodeEncoding_Utf8;
            payload += 3;
            plen -= 3;
        }
        else if (raw_len >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
        {
            enc = UnicodeEncoding_Utf16LE;
            payload += 2;
            plen -= 2;
        }
        else if (raw_len >= 2 && raw[0] == 0xFE && raw[1] == 0xFF)
        {
            enc = UnicodeEncoding_Utf16BE;
            payload += 2;
            plen -= 2;
        }
        else
        {
            enc = UnicodeEncoding_Utf8;
        }
    }
    else
    {
        if (enc == UnicodeEncoding_Utf8 && raw_len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            payload += 3;
            plen -= 3;
        }
        else if (enc == UnicodeEncoding_Utf16LE && raw_len >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
        {
            payload += 2;
            plen -= 2;
        }
        else if (enc == UnicodeEncoding_Utf16BE && raw_len >= 2 && raw[0] == 0xFE && raw[1] == 0xFF)
        {
            payload += 2;
            plen -= 2;
        }
    }

    if (!plen) return S_OK;

    if (enc == UnicodeEncoding_Utf8)
    {
        int wlen = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)payload, (int)plen, NULL, 0 );
        WCHAR *wbuf;
        HRESULT hr;

        if (wlen <= 0)
            return HRESULT_FROM_WIN32( ERROR_NO_UNICODE_TRANSLATION );
        if (!(wbuf = malloc( (size_t)wlen * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
        if (MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)payload, (int)plen, wbuf, wlen ) != wlen)
        {
            free( wbuf );
            return HRESULT_FROM_WIN32( ERROR_NO_UNICODE_TRANSLATION );
        }
        hr = WindowsCreateString( wbuf, (UINT32)wlen, out );
        free( wbuf );
        return hr;
    }

    if (enc == UnicodeEncoding_Utf16LE)
    {
        if (plen & 1) return HRESULT_FROM_WIN32( ERROR_NO_UNICODE_TRANSLATION );
        return WindowsCreateString( (const WCHAR *)payload, plen / 2, out );
    }

    if (enc == UnicodeEncoding_Utf16BE)
    {
        UINT32 wlen, i;
        WCHAR *wbuf;
        HRESULT hr;

        if (plen & 1) return HRESULT_FROM_WIN32( ERROR_NO_UNICODE_TRANSLATION );
        wlen = plen / 2;
        if (!(wbuf = malloc( (size_t)wlen * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
        for (i = 0; i < wlen; i++)
            wbuf[i] = ((WCHAR)payload[i * 2] << 8) | payload[i * 2 + 1];
        hr = WindowsCreateString( wbuf, wlen, out );
        free( wbuf );
        return hr;
    }

    return E_INVALIDARG;
}

static HRESULT encode_wstr_to_bytes( const WCHAR *wstr, UINT32 wlen, UnicodeEncoding enc, BOOL emit_bom,
        BYTE **out_bytes, UINT32 *out_len )
{
    *out_bytes = NULL;
    *out_len = 0;

    if (wlen > 0x3FFFFFFFu) return E_OUTOFMEMORY;

    if (enc == UnicodeEncoding_Utf8)
    {
        int mb_len;
        BYTE *buf;

        if (!wlen) return S_OK;
        mb_len = WideCharToMultiByte( CP_UTF8, 0, wstr, (int)wlen, NULL, 0, NULL, NULL );
        if (mb_len <= 0) return HRESULT_FROM_WIN32( GetLastError() );
        if (!(buf = malloc( (size_t)mb_len ))) return E_OUTOFMEMORY;
        if (WideCharToMultiByte( CP_UTF8, 0, wstr, (int)wlen, (char *)buf, mb_len, NULL, NULL ) != mb_len)
        {
            free( buf );
            return HRESULT_FROM_WIN32( GetLastError() );
        }
        *out_bytes = buf;
        *out_len = (UINT32)mb_len;
        return S_OK;
    }

    if (enc == UnicodeEncoding_Utf16LE || enc == UnicodeEncoding_Utf16BE)
    {
        UINT32 bom_len = (emit_bom && wlen > 0) ? 2 : 0;
        UINT32 total = bom_len + wlen * 2;
        BYTE *buf;
        UINT32 i;

        if (!total) return S_OK;
        if (!(buf = malloc( total ))) return E_OUTOFMEMORY;

        if (enc == UnicodeEncoding_Utf16LE)
        {
            if (bom_len) { buf[0] = 0xFF; buf[1] = 0xFE; }
            memcpy( buf + bom_len, wstr, (size_t)wlen * 2 );
        }
        else
        {
            if (bom_len) { buf[0] = 0xFE; buf[1] = 0xFF; }
            for (i = 0; i < wlen; i++)
            {
                buf[bom_len + i * 2]     = (BYTE)(wstr[i] >> 8);
                buf[bom_len + i * 2 + 1] = (BYTE)(wstr[i] & 0xFF);
            }
        }
        *out_bytes = buf;
        *out_len = total;
        return S_OK;
    }

    return E_INVALIDARG;
}

static HRESULT core_read_text( const WCHAR *path, BOOL auto_detect, UnicodeEncoding enc, HSTRING *out )
{
    BYTE *raw = NULL;
    UINT32 raw_len = 0;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = read_entire_file( path, &raw, &raw_len )))
        return hr;
    hr = decode_bytes_to_hstring( raw, raw_len, auto_detect, enc, out );
    free( raw );
    return hr;
}

static HRESULT core_write_text( const WCHAR *path, const WCHAR *wstr, UINT32 wlen, UnicodeEncoding enc )
{
    BYTE *bytes = NULL;
    UINT32 blen = 0;
    HRESULT hr;

    if (FAILED(hr = encode_wstr_to_bytes( wstr, wlen, enc, enc != UnicodeEncoding_Utf8, &bytes, &blen )))
        return hr;
    hr = write_entire_file( path, bytes, blen );
    free( bytes );
    return hr;
}

static HRESULT core_append_text( const WCHAR *path, const WCHAR *wstr, UINT32 wlen,
        BOOL auto_detect, UnicodeEncoding enc )
{
    HANDLE h;
    LARGE_INTEGER fsize, zero = {{ 0 }};
    BYTE *bytes = NULL;
    UINT32 blen = 0;
    DWORD written = 0, done;
    BOOL emit_bom = FALSE;
    HRESULT hr;

    h = CreateFileW( path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (h == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32( GetLastError() );

    if (!GetFileSizeEx( h, &fsize ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        CloseHandle( h );
        return hr;
    }

    if (fsize.QuadPart > 0)
    {
        if (auto_detect)
        {
            BYTE hdr[3] = { 0 };
            DWORD got = 0;
            if (ReadFile( h, hdr, sizeof(hdr), &got, NULL ))
            {
                if (got >= 2 && hdr[0] == 0xFF && hdr[1] == 0xFE)
                    enc = UnicodeEncoding_Utf16LE;
                else if (got >= 2 && hdr[0] == 0xFE && hdr[1] == 0xFF)
                    enc = UnicodeEncoding_Utf16BE;
                else
                    enc = UnicodeEncoding_Utf8;
            }
        }
        emit_bom = FALSE;
    }
    else
    {
        if (auto_detect) enc = UnicodeEncoding_Utf8;
        emit_bom = (!auto_detect && enc != UnicodeEncoding_Utf8);
    }

    if (FAILED(hr = encode_wstr_to_bytes( wstr, wlen, enc, emit_bom, &bytes, &blen )))
    {
        CloseHandle( h );
        return hr;
    }

    if (!SetFilePointerEx( h, zero, NULL, FILE_END ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        free( bytes );
        CloseHandle( h );
        return hr;
    }

    while (written < blen)
    {
        done = 0;
        if (!WriteFile( h, bytes + written, blen - written, &done, NULL ))
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            break;
        }
        if (!done)
        {
            hr = E_FAIL;
            break;
        }
        written += done;
    }

    free( bytes );
    CloseHandle( h );
    return hr;
}

static HRESULT core_read_lines( const WCHAR *path, BOOL auto_detect, UnicodeEncoding enc, IVector_HSTRING **out )
{
    HSTRING text = NULL;
    const WCHAR *buf;
    UINT32 len = 0, pos = 0;
    IVector_HSTRING *vec = NULL;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = core_read_text( path, auto_detect, enc, &text )))
        return hr;

    if (FAILED(hr = hstr_vec_create( &vec )))
    {
        WindowsDeleteString( text );
        return hr;
    }

    buf = WindowsGetStringRawBuffer( text, &len );
    while (pos < len)
    {
        UINT32 end = pos;
        HSTRING line = NULL;

        while (end < len && buf[end] != '\r' && buf[end] != '\n')
            end++;

        if (end > pos)
            hr = WindowsCreateString( buf + pos, end - pos, &line );
        if (SUCCEEDED(hr))
            hr = IVector_HSTRING_Append( vec, line );
        WindowsDeleteString( line );
        if (FAILED(hr))
        {
            IVector_HSTRING_Release( vec );
            WindowsDeleteString( text );
            return hr;
        }

        pos = end;
        if (pos < len)
        {
            if (buf[pos] == '\r' && pos + 1 < len && buf[pos + 1] == '\n')
                pos += 2;
            else
                pos += 1;
        }
    }

    WindowsDeleteString( text );
    *out = vec;
    return S_OK;
}

static HRESULT join_lines_crlf( IIterable_HSTRING *lines, WCHAR **out_buf, UINT32 *out_len )
{
    IIterator_HSTRING *iter = NULL;
    boolean has_cur = FALSE;
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    HRESULT hr;

    *out_buf = NULL;
    *out_len = 0;

    if (FAILED(hr = IIterable_HSTRING_First( lines, &iter )))
        return hr;

    hr = IIterator_HSTRING_get_HasCurrent( iter, &has_cur );
    while (SUCCEEDED(hr) && has_cur)
    {
        HSTRING cur = NULL;
        const WCHAR *raw;
        UINT32 rlen = 0;
        size_t needed;

        if (FAILED(hr = IIterator_HSTRING_get_Current( iter, &cur )))
            break;
        raw = WindowsGetStringRawBuffer( cur, &rlen );
        if (rlen > 0x3FFFFFFFu - 2 || len > 0x3FFFFFFFu - 2 - rlen)
        {
            WindowsDeleteString( cur );
            hr = E_OUTOFMEMORY;
            break;
        }
        needed = len + rlen + 2;
        if (needed > cap)
        {
            size_t max_chars = (~(size_t)0) / sizeof(WCHAR);
            size_t new_cap;
            WCHAR *grown;
            if (needed > max_chars)
            {
                WindowsDeleteString( cur );
                hr = E_OUTOFMEMORY;
                break;
            }
            new_cap = (cap && cap <= max_chars / 2) ? cap * 2 : 256;
            if (new_cap < needed) new_cap = (needed <= max_chars - 64) ? needed + 64 : needed;
            if (!(grown = realloc( buf, new_cap * sizeof(WCHAR) )))
            {
                WindowsDeleteString( cur );
                hr = E_OUTOFMEMORY;
                break;
            }
            buf = grown;
            cap = new_cap;
        }
        if (rlen) memcpy( buf + len, raw, rlen * sizeof(WCHAR) );
        len += rlen;
        buf[len++] = '\r';
        buf[len++] = '\n';
        WindowsDeleteString( cur );

        hr = IIterator_HSTRING_MoveNext( iter, &has_cur );
    }

    IIterator_HSTRING_Release( iter );
    if (FAILED(hr))
    {
        free( buf );
        return hr;
    }
    *out_buf = buf;
    *out_len = (UINT32)len;
    return S_OK;
}

static HRESULT core_read_buffer( const WCHAR *path, IBuffer **out )
{
    BYTE *raw = NULL;
    UINT32 raw_len = 0;
    HSTRING buf_class = NULL;
    IBufferFactory *bf = NULL;
    IBuffer *buffer = NULL;
    IBufferByteAccess *access = NULL;
    BYTE *dst = NULL;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = read_entire_file( path, &raw, &raw_len )))
        return hr;

    if (FAILED(hr = WindowsCreateString( RuntimeClass_Windows_Storage_Streams_Buffer,
            wcslen( RuntimeClass_Windows_Storage_Streams_Buffer ), &buf_class )))
    {
        free( raw );
        return hr;
    }

    hr = RoGetActivationFactory( buf_class, &IID_IBufferFactory, (void **)&bf );
    WindowsDeleteString( buf_class );
    if (SUCCEEDED(hr))
    {
        hr = IBufferFactory_Create( bf, raw_len, &buffer );
        IBufferFactory_Release( bf );
    }
    if (SUCCEEDED(hr) && raw_len > 0)
    {
        if (SUCCEEDED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access )))
        {
            if (SUCCEEDED(hr = IBufferByteAccess_Buffer( access, &dst )))
            {
                memcpy( dst, raw, raw_len );
                hr = IBuffer_put_Length( buffer, raw_len );
            }
            IBufferByteAccess_Release( access );
        }
    }
    free( raw );

    if (FAILED(hr))
    {
        if (buffer) IBuffer_Release( buffer );
        return hr;
    }
    *out = buffer;
    return S_OK;
}

static HRESULT core_write_buffer( const WCHAR *path, IBuffer *buffer )
{
    UINT32 cap = 0, len = 0;
    IBufferByteAccess *access = NULL;
    BYTE *src = NULL;
    HRESULT hr;

    if (FAILED(hr = IBuffer_get_Capacity( buffer, &cap )))
        return hr;
    if (FAILED(hr = IBuffer_get_Length( buffer, &len )))
        return hr;
    if (len > cap)
        return E_INVALIDARG;
    if (!len)
        return write_entire_file( path, NULL, 0 );

    if (FAILED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access )))
        return hr;
    hr = IBufferByteAccess_Buffer( access, &src );
    IBufferByteAccess_Release( access );
    if (FAILED(hr)) return hr;
    if (!src) return E_POINTER;

    return write_entire_file( path, src, len );
}

static HRESULT extract_storage_file_path( IStorageFile *file, WCHAR **out_path, BOOL *out_readonly )
{
    IStorageItem *item = NULL;
    HSTRING hpath = NULL;
    const WCHAR *raw;
    UINT32 len = 0;
    HRESULT hr;

    *out_path = NULL;
    if (out_readonly) *out_readonly = storage_file_is_readonly_appx( file );

    if (FAILED(hr = IStorageFile_QueryInterface( file, &IID_IStorageItem, (void **)&item )))
        return hr;
    hr = IStorageItem_get_Path( item, &hpath );
    IStorageItem_Release( item );
    if (FAILED(hr)) return hr;

    raw = WindowsGetStringRawBuffer( hpath, &len );
    if (!raw || !len)
    {
        WindowsDeleteString( hpath );
        return E_INVALIDARG;
    }
    *out_path = storage_strdup( raw );
    WindowsDeleteString( hpath );
    return *out_path ? S_OK : E_OUTOFMEMORY;
}

/* ---- FileIO Statics ---- */

struct fileio_statics
{
    IActivationFactory IActivationFactory_iface;
    IFileIOStatics IFileIOStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct fileio_statics *fileio_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct fileio_statics, IActivationFactory_iface );
}

static HRESULT WINAPI fileio_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct fileio_statics *impl = fileio_from_factory( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IFileIOStatics ))
        *out = &impl->IFileIOStatics_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}
static ULONG WINAPI fileio_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &fileio_from_factory( iface )->ref ); }
static ULONG WINAPI fileio_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &fileio_from_factory( iface )->ref ); }
static HRESULT WINAPI fileio_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IFileIOStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI fileio_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI fileio_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI fileio_factory_ActivateInstance( IActivationFactory *iface, IInspectable **i ) { if (i) *i = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl fileio_factory_vtbl =
{
    fileio_factory_QueryInterface, fileio_factory_AddRef, fileio_factory_Release,
    fileio_factory_GetIids, fileio_factory_GetRuntimeClassName, fileio_factory_GetTrustLevel, fileio_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( fileio, IFileIOStatics, struct fileio_statics, IActivationFactory_iface )

static HRESULT fileio_read_text_common( IStorageFile *file, BOOL auto_detect, UnicodeEncoding enc,
        IAsyncOperation_HSTRING **operation )
{
    WCHAR *path = NULL;
    HSTRING text = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file) return E_POINTER;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;

    hr = extract_storage_file_path( file, &path, NULL );
    if (SUCCEEDED(hr))
    {
        hr = core_read_text( path, auto_detect, enc, &text );
        free( path );
    }
    return storage_async_op_hstring_create( &IID_IAsyncOperation_HSTRING,
            L"Windows.Foundation.IAsyncOperation`1<String>", hr, text, (void **)operation );
}

static HRESULT WINAPI fileio_ReadTextAsync( IFileIOStatics *iface, IStorageFile *file, IAsyncOperation_HSTRING **op )
{
    return fileio_read_text_common( file, TRUE, UnicodeEncoding_Utf8, op );
}

static HRESULT WINAPI fileio_ReadTextWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file,
        UnicodeEncoding enc, IAsyncOperation_HSTRING **op )
{
    return fileio_read_text_common( file, FALSE, enc, op );
}

static HRESULT fileio_write_text_common( IStorageFile *file, HSTRING contents, UnicodeEncoding enc, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file) return E_POINTER;
    if ((UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;

    raw = WindowsGetStringRawBuffer( contents, &len );
    hr = extract_storage_file_path( file, &path, &readonly );
    if (SUCCEEDED(hr))
    {
        hr = readonly ? E_ACCESSDENIED : core_write_text( path, raw ? raw : L"", len, enc );
        free( path );
    }
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI fileio_WriteTextAsync( IFileIOStatics *iface, IStorageFile *file, HSTRING contents, IAsyncAction **op )
{
    return fileio_write_text_common( file, contents, UnicodeEncoding_Utf8, op );
}

static HRESULT WINAPI fileio_WriteTextWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file,
        HSTRING contents, UnicodeEncoding enc, IAsyncAction **op )
{
    return fileio_write_text_common( file, contents, enc, op );
}

static HRESULT fileio_append_text_common( IStorageFile *file, HSTRING contents, BOOL auto_detect,
        UnicodeEncoding enc, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file) return E_POINTER;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;

    raw = WindowsGetStringRawBuffer( contents, &len );
    hr = extract_storage_file_path( file, &path, &readonly );
    if (SUCCEEDED(hr))
    {
        hr = readonly ? E_ACCESSDENIED : core_append_text( path, raw ? raw : L"", len, auto_detect, enc );
        free( path );
    }
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI fileio_AppendTextAsync( IFileIOStatics *iface, IStorageFile *file, HSTRING contents, IAsyncAction **op )
{
    return fileio_append_text_common( file, contents, TRUE, UnicodeEncoding_Utf8, op );
}

static HRESULT WINAPI fileio_AppendTextWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file,
        HSTRING contents, UnicodeEncoding enc, IAsyncAction **op )
{
    return fileio_append_text_common( file, contents, FALSE, enc, op );
}

static HRESULT fileio_read_lines_common( IStorageFile *file, BOOL auto_detect, UnicodeEncoding enc,
        IAsyncOperation_IVector_HSTRING **op )
{
    WCHAR *path = NULL;
    IVector_HSTRING *vec = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file) return E_POINTER;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;

    hr = extract_storage_file_path( file, &path, NULL );
    if (SUCCEEDED(hr))
    {
        hr = core_read_lines( path, auto_detect, enc, &vec );
        free( path );
    }
    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IVector_HSTRING,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVector`1<String>>",
            hr, (IUnknown *)vec, (void **)op );
    if (vec) IVector_HSTRING_Release( vec );
    return hr;
}

static HRESULT WINAPI fileio_ReadLinesAsync( IFileIOStatics *iface, IStorageFile *file, IAsyncOperation_IVector_HSTRING **op )
{
    return fileio_read_lines_common( file, TRUE, UnicodeEncoding_Utf8, op );
}

static HRESULT WINAPI fileio_ReadLinesWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file,
        UnicodeEncoding enc, IAsyncOperation_IVector_HSTRING **op )
{
    return fileio_read_lines_common( file, FALSE, enc, op );
}

static HRESULT fileio_write_lines_common( IStorageFile *file, IIterable_HSTRING *lines, UnicodeEncoding enc,
        BOOL append, BOOL auto_detect, IAsyncAction **op )
{
    WCHAR *path = NULL, *joined = NULL;
    BOOL readonly = FALSE;
    UINT32 jlen = 0;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file || !lines) return E_POINTER;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;

    hr = extract_storage_file_path( file, &path, &readonly );
    if (SUCCEEDED(hr))
    {
        if (readonly)
            hr = E_ACCESSDENIED;
        else if (SUCCEEDED(hr = join_lines_crlf( lines, &joined, &jlen )))
        {
            hr = append
                ? core_append_text( path, joined ? joined : L"", jlen, auto_detect, enc )
                : core_write_text( path, joined ? joined : L"", jlen, enc );
            free( joined );
        }
        free( path );
    }
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI fileio_WriteLinesAsync( IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines, IAsyncAction **op )
{
    return fileio_write_lines_common( file, lines, UnicodeEncoding_Utf8, FALSE, FALSE, op );
}
static HRESULT WINAPI fileio_WriteLinesWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file,
        IIterable_HSTRING *lines, UnicodeEncoding enc, IAsyncAction **op )
{
    return fileio_write_lines_common( file, lines, enc, FALSE, FALSE, op );
}
static HRESULT WINAPI fileio_AppendLinesAsync( IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines, IAsyncAction **op )
{
    return fileio_write_lines_common( file, lines, UnicodeEncoding_Utf8, TRUE, TRUE, op );
}
static HRESULT WINAPI fileio_AppendLinesWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file,
        IIterable_HSTRING *lines, UnicodeEncoding enc, IAsyncAction **op )
{
    return fileio_write_lines_common( file, lines, enc, TRUE, FALSE, op );
}

static HRESULT WINAPI fileio_ReadBufferAsync( IFileIOStatics *iface, IStorageFile *file, IAsyncOperation_IBuffer **op )
{
    WCHAR *path = NULL;
    IBuffer *buf = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file) return E_POINTER;

    hr = extract_storage_file_path( file, &path, NULL );
    if (SUCCEEDED(hr))
    {
        hr = core_read_buffer( path, &buf );
        free( path );
    }
    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IBuffer,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IBuffer>",
            hr, (IUnknown *)buf, (void **)op );
    if (buf) IBuffer_Release( buf );
    return hr;
}

static HRESULT WINAPI fileio_WriteBufferAsync( IFileIOStatics *iface, IStorageFile *file, IBuffer *buffer, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file || !buffer) return E_POINTER;

    hr = extract_storage_file_path( file, &path, &readonly );
    if (SUCCEEDED(hr))
    {
        hr = readonly ? E_ACCESSDENIED : core_write_buffer( path, buffer );
        free( path );
    }
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI fileio_WriteBytesAsync( IFileIOStatics *iface, IStorageFile *file, UINT32 size, BYTE *buffer, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file || (size && !buffer)) return E_POINTER;

    hr = extract_storage_file_path( file, &path, &readonly );
    if (SUCCEEDED(hr))
    {
        hr = readonly ? E_ACCESSDENIED : write_entire_file( path, buffer, size );
        free( path );
    }
    return storage_async_action_create( hr, op );
}

static const struct IFileIOStaticsVtbl fileio_vtbl =
{
    fileio_QueryInterface, fileio_AddRef, fileio_Release, fileio_GetIids, fileio_GetRuntimeClassName, fileio_GetTrustLevel,
    fileio_ReadTextAsync, fileio_ReadTextWithEncodingAsync,
    fileio_WriteTextAsync, fileio_WriteTextWithEncodingAsync,
    fileio_AppendTextAsync, fileio_AppendTextWithEncodingAsync,
    fileio_ReadLinesAsync, fileio_ReadLinesWithEncodingAsync,
    fileio_WriteLinesAsync, fileio_WriteLinesWithEncodingAsync,
    fileio_AppendLinesAsync, fileio_AppendLinesWithEncodingAsync,
    fileio_ReadBufferAsync, fileio_WriteBufferAsync, fileio_WriteBytesAsync,
};

static struct fileio_statics fileio_statics_inst = { { &fileio_factory_vtbl }, { &fileio_vtbl }, NULL, 1 };
IActivationFactory *fileio_factory = &fileio_statics_inst.IActivationFactory_iface;

/* ---- PathIO Statics ---- */

struct pathio_statics
{
    IActivationFactory IActivationFactory_iface;
    IPathIOStatics IPathIOStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct pathio_statics *pathio_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct pathio_statics, IActivationFactory_iface );
}

static HRESULT WINAPI pathio_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct pathio_statics *impl = pathio_from_factory( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IPathIOStatics ))
        *out = &impl->IPathIOStatics_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}
static ULONG WINAPI pathio_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &pathio_from_factory( iface )->ref ); }
static ULONG WINAPI pathio_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &pathio_from_factory( iface )->ref ); }
static HRESULT WINAPI pathio_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IPathIOStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI pathio_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI pathio_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI pathio_factory_ActivateInstance( IActivationFactory *iface, IInspectable **i ) { if (i) *i = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl pathio_factory_vtbl =
{
    pathio_factory_QueryInterface, pathio_factory_AddRef, pathio_factory_Release,
    pathio_factory_GetIids, pathio_factory_GetRuntimeClassName, pathio_factory_GetTrustLevel, pathio_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( pathio, IPathIOStatics, struct pathio_statics, IActivationFactory_iface )

static HRESULT pathio_read_text_common( HSTRING abs_path, BOOL auto_detect, UnicodeEncoding enc,
        IAsyncOperation_HSTRING **op )
{
    WCHAR *path = NULL;
    HSTRING text = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;

    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, NULL )))
        return hr;

    hr = core_read_text( path, auto_detect, enc, &text );
    free( path );
    return storage_async_op_hstring_create( &IID_IAsyncOperation_HSTRING,
            L"Windows.Foundation.IAsyncOperation`1<String>", hr, text, (void **)op );
}

static HRESULT WINAPI pathio_ReadTextAsync( IPathIOStatics *iface, HSTRING abs_path, IAsyncOperation_HSTRING **op )
{
    return pathio_read_text_common( abs_path, TRUE, UnicodeEncoding_Utf8, op );
}
static HRESULT WINAPI pathio_ReadTextWithEncodingAsync( IPathIOStatics *iface, HSTRING abs_path,
        UnicodeEncoding enc, IAsyncOperation_HSTRING **op )
{
    return pathio_read_text_common( abs_path, FALSE, enc, op );
}

static HRESULT pathio_write_text_common( HSTRING abs_path, HSTRING contents, UnicodeEncoding enc, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if ((UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;
    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, &readonly )))
        return hr;

    raw = WindowsGetStringRawBuffer( contents, &len );
    hr = readonly ? E_ACCESSDENIED : core_write_text( path, raw ? raw : L"", len, enc );
    free( path );
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI pathio_WriteTextAsync( IPathIOStatics *iface, HSTRING abs_path, HSTRING contents, IAsyncAction **op )
{
    return pathio_write_text_common( abs_path, contents, UnicodeEncoding_Utf8, op );
}
static HRESULT WINAPI pathio_WriteTextWithEncodingAsync( IPathIOStatics *iface, HSTRING abs_path,
        HSTRING contents, UnicodeEncoding enc, IAsyncAction **op )
{
    return pathio_write_text_common( abs_path, contents, enc, op );
}

static HRESULT pathio_append_text_common( HSTRING abs_path, HSTRING contents, BOOL auto_detect,
        UnicodeEncoding enc, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;
    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, &readonly )))
        return hr;

    raw = WindowsGetStringRawBuffer( contents, &len );
    hr = readonly ? E_ACCESSDENIED : core_append_text( path, raw ? raw : L"", len, auto_detect, enc );
    free( path );
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI pathio_AppendTextAsync( IPathIOStatics *iface, HSTRING abs_path, HSTRING contents, IAsyncAction **op )
{
    return pathio_append_text_common( abs_path, contents, TRUE, UnicodeEncoding_Utf8, op );
}
static HRESULT WINAPI pathio_AppendTextWithEncodingAsync( IPathIOStatics *iface, HSTRING abs_path,
        HSTRING contents, UnicodeEncoding enc, IAsyncAction **op )
{
    return pathio_append_text_common( abs_path, contents, FALSE, enc, op );
}

static HRESULT pathio_read_lines_common( HSTRING abs_path, BOOL auto_detect, UnicodeEncoding enc,
        IAsyncOperation_IVector_HSTRING **op )
{
    WCHAR *path = NULL;
    IVector_HSTRING *vec = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;
    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, NULL )))
        return hr;

    hr = core_read_lines( path, auto_detect, enc, &vec );
    free( path );
    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IVector_HSTRING,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVector`1<String>>",
            hr, (IUnknown *)vec, (void **)op );
    if (vec) IVector_HSTRING_Release( vec );
    return hr;
}

static HRESULT WINAPI pathio_ReadLinesAsync( IPathIOStatics *iface, HSTRING abs_path, IAsyncOperation_IVector_HSTRING **op )
{
    return pathio_read_lines_common( abs_path, TRUE, UnicodeEncoding_Utf8, op );
}
static HRESULT WINAPI pathio_ReadLinesWithEncodingAsync( IPathIOStatics *iface, HSTRING abs_path,
        UnicodeEncoding enc, IAsyncOperation_IVector_HSTRING **op )
{
    return pathio_read_lines_common( abs_path, FALSE, enc, op );
}

static HRESULT pathio_write_lines_common( HSTRING abs_path, IIterable_HSTRING *lines, UnicodeEncoding enc,
        BOOL append, BOOL auto_detect, IAsyncAction **op )
{
    WCHAR *path = NULL, *joined = NULL;
    BOOL readonly = FALSE;
    UINT32 jlen = 0;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!lines) return E_POINTER;
    if (!auto_detect && (UINT32)enc > UnicodeEncoding_Utf16BE) return E_INVALIDARG;
    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, &readonly )))
        return hr;

    if (readonly)
        hr = E_ACCESSDENIED;
    else if (SUCCEEDED(hr = join_lines_crlf( lines, &joined, &jlen )))
    {
        hr = append
            ? core_append_text( path, joined ? joined : L"", jlen, auto_detect, enc )
            : core_write_text( path, joined ? joined : L"", jlen, enc );
        free( joined );
    }
    free( path );
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI pathio_WriteLinesAsync( IPathIOStatics *iface, HSTRING abs_path, IIterable_HSTRING *lines, IAsyncAction **op )
{
    return pathio_write_lines_common( abs_path, lines, UnicodeEncoding_Utf8, FALSE, FALSE, op );
}
static HRESULT WINAPI pathio_WriteLinesWithEncodingAsync( IPathIOStatics *iface, HSTRING abs_path,
        IIterable_HSTRING *lines, UnicodeEncoding enc, IAsyncAction **op )
{
    return pathio_write_lines_common( abs_path, lines, enc, FALSE, FALSE, op );
}
static HRESULT WINAPI pathio_AppendLinesAsync( IPathIOStatics *iface, HSTRING abs_path, IIterable_HSTRING *lines, IAsyncAction **op )
{
    return pathio_write_lines_common( abs_path, lines, UnicodeEncoding_Utf8, TRUE, TRUE, op );
}
static HRESULT WINAPI pathio_AppendLinesWithEncodingAsync( IPathIOStatics *iface, HSTRING abs_path,
        IIterable_HSTRING *lines, UnicodeEncoding enc, IAsyncAction **op )
{
    return pathio_write_lines_common( abs_path, lines, enc, TRUE, FALSE, op );
}

static HRESULT WINAPI pathio_ReadBufferAsync( IPathIOStatics *iface, HSTRING abs_path, IAsyncOperation_IBuffer **op )
{
    WCHAR *path = NULL;
    IBuffer *buf = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, NULL )))
        return hr;

    hr = core_read_buffer( path, &buf );
    free( path );
    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IBuffer,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IBuffer>",
            hr, (IUnknown *)buf, (void **)op );
    if (buf) IBuffer_Release( buf );
    return hr;
}

static HRESULT WINAPI pathio_WriteBufferAsync( IPathIOStatics *iface, HSTRING abs_path, IBuffer *buffer, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!buffer) return E_POINTER;
    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, &readonly )))
        return hr;

    hr = readonly ? E_ACCESSDENIED : core_write_buffer( path, buffer );
    free( path );
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI pathio_WriteBytesAsync( IPathIOStatics *iface, HSTRING abs_path, UINT32 size, BYTE *buffer, IAsyncAction **op )
{
    WCHAR *path = NULL;
    BOOL readonly = FALSE;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (size && !buffer) return E_POINTER;
    if (FAILED(hr = storage_resolve_path_or_uri( abs_path, &path, &readonly )))
        return hr;

    hr = readonly ? E_ACCESSDENIED : write_entire_file( path, buffer, size );
    free( path );
    return storage_async_action_create( hr, op );
}

static const struct IPathIOStaticsVtbl pathio_vtbl =
{
    pathio_QueryInterface, pathio_AddRef, pathio_Release, pathio_GetIids, pathio_GetRuntimeClassName, pathio_GetTrustLevel,
    pathio_ReadTextAsync, pathio_ReadTextWithEncodingAsync,
    pathio_WriteTextAsync, pathio_WriteTextWithEncodingAsync,
    pathio_AppendTextAsync, pathio_AppendTextWithEncodingAsync,
    pathio_ReadLinesAsync, pathio_ReadLinesWithEncodingAsync,
    pathio_WriteLinesAsync, pathio_WriteLinesWithEncodingAsync,
    pathio_AppendLinesAsync, pathio_AppendLinesWithEncodingAsync,
    pathio_ReadBufferAsync, pathio_WriteBufferAsync, pathio_WriteBytesAsync,
};

static struct pathio_statics pathio_statics_inst = { { &pathio_factory_vtbl }, { &pathio_vtbl }, NULL, 1 };
IActivationFactory *pathio_factory = &pathio_statics_inst.IActivationFactory_iface;
