/* WinRT Windows.Media.Core Implementation
 *
 * Copyright (C) 2026 Wine contributors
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
#include "private.h"
#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(media);

static const GUID IID_IReferenceTracker_media =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

/* Windows.Media.Playback.IMediaPlaybackSource {ef9dc2bc-9317-4696-b051-2bad643177b5} */
static const GUID IID_IMediaPlaybackSource_local =
    {0xef9dc2bc, 0x9317, 0x4696, {0xb0, 0x51, 0x2b, 0xad, 0x64, 0x31, 0x77, 0xb5}};

static LONG g_media_async_id;

/* ============================================================================
 * Generic COM-object IVector / IObservableVector / IVectorView / IIterable / IIterator
 * ============================================================================ */

#define DEFINE_MEDIA_VECTOR( pfx, T_iface, T_vec, T_vv, T_iter_if, T_it_if, IID_vec, IID_vv, IID_iter, IID_it ) \
struct pfx##_iter                                                                                               \
{                                                                                                               \
    T_it_if IIterator_iface;                                                                                    \
    LONG ref;                                                                                                   \
    T_iface **items;                                                                                            \
    UINT32 count;                                                                                               \
    UINT32 index;                                                                                               \
};                                                                                                              \
static inline struct pfx##_iter *pfx##_it_from( T_it_if *i ) { return CONTAINING_RECORD( i, struct pfx##_iter, IIterator_iface ); } \
static HRESULT WINAPI pfx##_it_QI( T_it_if *i, REFIID iid, void **out )                                         \
{                                                                                                               \
    if (!out) return E_POINTER;                                                                                 \
    *out = NULL;                                                                                                \
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;                                 \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||                           \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_it ))                                   \
    {                                                                                                           \
        *out = i; IInspectable_AddRef( *out ); return S_OK;                                                     \
    }                                                                                                           \
    return E_NOINTERFACE;                                                                                       \
}                                                                                                               \
static ULONG WINAPI pfx##_it_AddRef( T_it_if *i ) { return InterlockedIncrement( &pfx##_it_from( i )->ref ); }  \
static ULONG WINAPI pfx##_it_Release( T_it_if *i )                                                              \
{                                                                                                               \
    struct pfx##_iter *impl = pfx##_it_from( i );                                                               \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                             \
    if (!ref)                                                                                                   \
    {                                                                                                           \
        UINT32 k;                                                                                               \
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IUnknown_Release( (IUnknown *)impl->items[k] );   \
        free( impl->items ); free( impl );                                                                      \
    }                                                                                                           \
    return ref;                                                                                                 \
}                                                                                                               \
static HRESULT WINAPI pfx##_it_GetIids( T_it_if *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }   \
static HRESULT WINAPI pfx##_it_GetName( T_it_if *i, HSTRING *n ) { *n = NULL; return S_OK; }                    \
static HRESULT WINAPI pfx##_it_GetTrust( T_it_if *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }           \
static HRESULT WINAPI pfx##_it_Current( T_it_if *i, T_iface **val )                                             \
{                                                                                                               \
    struct pfx##_iter *impl = pfx##_it_from( i );                                                               \
    if (!val) return E_INVALIDARG;                                                                              \
    if (impl->index >= impl->count) { *val = NULL; return E_BOUNDS; }                                           \
    *val = impl->items[impl->index];                                                                            \
    if (*val) IUnknown_AddRef( (IUnknown *)*val );                                                              \
    return S_OK;                                                                                                \
}                                                                                                               \
static HRESULT WINAPI pfx##_it_HasCurrent( T_it_if *i, boolean *val )                                           \
{                                                                                                               \
    struct pfx##_iter *impl = pfx##_it_from( i );                                                               \
    if (!val) return E_INVALIDARG;                                                                              \
    *val = (impl->index < impl->count) ? TRUE : FALSE;                                                          \
    return S_OK;                                                                                                \
}                                                                                                               \
static HRESULT WINAPI pfx##_it_MoveNext( T_it_if *i, boolean *val )                                             \
{                                                                                                               \
    struct pfx##_iter *impl = pfx##_it_from( i );                                                               \
    if (!val) return E_INVALIDARG;                                                                              \
    if (impl->index < impl->count) impl->index++;                                                               \
    *val = (impl->index < impl->count) ? TRUE : FALSE;                                                          \
    return S_OK;                                                                                                \
}                                                                                                               \
static HRESULT WINAPI pfx##_it_GetMany( T_it_if *i, UINT32 cap, T_iface **items, UINT32 *actual )               \
{                                                                                                               \
    struct pfx##_iter *impl = pfx##_it_from( i );                                                               \
    UINT32 n = 0;                                                                                               \
    if (!actual) return E_INVALIDARG;                                                                           \
    while (n < cap && impl->index < impl->count)                                                                \
    {                                                                                                           \
        items[n] = impl->items[impl->index++];                                                                  \
        if (items[n]) IUnknown_AddRef( (IUnknown *)items[n] );                                                  \
        n++;                                                                                                    \
    }                                                                                                           \
    *actual = n;                                                                                                \
    return S_OK;                                                                                                \
}                                                                                                               \
static const struct T_it_if##Vtbl pfx##_it_vtbl =                                                               \
{                                                                                                               \
    pfx##_it_QI, pfx##_it_AddRef, pfx##_it_Release, pfx##_it_GetIids, pfx##_it_GetName, pfx##_it_GetTrust,      \
    pfx##_it_Current, pfx##_it_HasCurrent, pfx##_it_MoveNext, pfx##_it_GetMany                                  \
};                                                                                                              \
struct pfx##_vec                                                                                                \
{                                                                                                               \
    T_vec IVector_iface;                                                                                        \
    T_vv IVectorView_iface;                                                                                     \
    T_iter_if IIterable_iface;                                                                                  \
    LONG ref;                                                                                                   \
    CRITICAL_SECTION cs;                                                                                        \
    T_iface **items;                                                                                            \
    UINT32 count;                                                                                               \
    UINT32 cap;                                                                                                 \
};                                                                                                              \
static inline struct pfx##_vec *pfx##_vec_from( T_vec *i ) { return CONTAINING_RECORD( i, struct pfx##_vec, IVector_iface ); } \
static HRESULT WINAPI pfx##_v_QI( T_vec *i, REFIID iid, void **out )                                            \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    if (!out) return E_POINTER;                                                                                 \
    *out = NULL;                                                                                                \
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;                                 \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||                           \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_vec ))                                  \
    {                                                                                                           \
        *out = &impl->IVector_iface; IInspectable_AddRef( *out ); return S_OK;                                  \
    }                                                                                                           \
    if (IsEqualGUID( iid, &IID_iter )) { *out = &impl->IIterable_iface; IInspectable_AddRef( *out ); return S_OK; } \
    if (IsEqualGUID( iid, &IID_vv )) { *out = &impl->IVectorView_iface; IInspectable_AddRef( *out ); return S_OK; } \
    return E_NOINTERFACE;                                                                                       \
}                                                                                                               \
static ULONG WINAPI pfx##_v_AddRef( T_vec *i ) { return InterlockedIncrement( &pfx##_vec_from( i )->ref ); }    \
static ULONG WINAPI pfx##_v_Release( T_vec *i )                                                                 \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                             \
    if (!ref)                                                                                                   \
    {                                                                                                           \
        UINT32 k;                                                                                               \
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IUnknown_Release( (IUnknown *)impl->items[k] );   \
        free( impl->items ); DeleteCriticalSection( &impl->cs ); free( impl );                                  \
    }                                                                                                           \
    return ref;                                                                                                 \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_GetIids( T_vec *i, ULONG *c, IID **id )                                           \
{                                                                                                               \
    IID *arr;                                                                                                   \
    if (!c || !id) return E_INVALIDARG;                                                                         \
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;                                      \
    arr[0] = IID_vec; arr[1] = IID_iter; *c = 2; *id = arr; return S_OK;                                        \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_GetName( T_vec *i, HSTRING *n ) { *n = NULL; return S_OK; }                       \
static HRESULT WINAPI pfx##_v_GetTrust( T_vec *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }              \
static HRESULT pfx##_v_reserve( struct pfx##_vec *impl, UINT32 need )                                           \
{                                                                                                               \
    UINT32 ncap;                                                                                                \
    T_iface **narr;                                                                                             \
    if (need <= impl->cap) return S_OK;                                                                         \
    ncap = impl->cap ? impl->cap * 2 : 4;                                                                       \
    while (ncap < need) ncap *= 2;                                                                              \
    if (!(narr = realloc( impl->items, ncap * sizeof(*narr) ))) return E_OUTOFMEMORY;                           \
    impl->items = narr; impl->cap = ncap; return S_OK;                                                          \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_GetAt( T_vec *i, UINT32 idx, T_iface **val )                                      \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    if (!val) return E_INVALIDARG;                                                                              \
    EnterCriticalSection( &impl->cs );                                                                          \
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); *val = NULL; return E_BOUNDS; }                \
    *val = impl->items[idx]; if (*val) IUnknown_AddRef( (IUnknown *)*val );                                     \
    LeaveCriticalSection( &impl->cs ); return S_OK;                                                             \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_Size( T_vec *i, UINT32 *val )                                                     \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    if (!val) return E_INVALIDARG;                                                                              \
    EnterCriticalSection( &impl->cs ); *val = impl->count; LeaveCriticalSection( &impl->cs ); return S_OK;      \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_GetView( T_vec *i, T_vv **view )                                                  \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    if (!view) return E_INVALIDARG;                                                                             \
    *view = &impl->IVectorView_iface; IInspectable_AddRef( (IInspectable *)*view ); return S_OK;                \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_IndexOf( T_vec *i, T_iface *elem, UINT32 *idx, boolean *found )                   \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    UINT32 k;                                                                                                   \
    if (idx) *idx = 0;                                                                                          \
    if (found) *found = FALSE;                                                                                  \
    EnterCriticalSection( &impl->cs );                                                                          \
    for (k = 0; k < impl->count; k++)                                                                           \
        if (impl->items[k] == elem) { if (idx) *idx = k; if (found) *found = TRUE; break; }                     \
    LeaveCriticalSection( &impl->cs ); return S_OK;                                                             \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_SetAt( T_vec *i, UINT32 idx, T_iface *val )                                       \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    EnterCriticalSection( &impl->cs );                                                                          \
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                             \
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                                \
    if (impl->items[idx]) IUnknown_Release( (IUnknown *)impl->items[idx] );                                      \
    impl->items[idx] = val; LeaveCriticalSection( &impl->cs ); return S_OK;                                     \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_InsertAt( T_vec *i, UINT32 idx, T_iface *val )                                    \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    HRESULT hr;                                                                                                 \
    EnterCriticalSection( &impl->cs );                                                                          \
    if (idx > impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                              \
    if (FAILED(hr = pfx##_v_reserve( impl, impl->count + 1 ))) { LeaveCriticalSection( &impl->cs ); return hr; }\
    memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );            \
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                                \
    impl->items[idx] = val; impl->count++; LeaveCriticalSection( &impl->cs ); return S_OK;                      \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_RemoveAt( T_vec *i, UINT32 idx )                                                  \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    EnterCriticalSection( &impl->cs );                                                                          \
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                             \
    if (impl->items[idx]) IUnknown_Release( (IUnknown *)impl->items[idx] );                                      \
    memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );        \
    impl->count--; LeaveCriticalSection( &impl->cs ); return S_OK;                                              \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_Append( T_vec *i, T_iface *val )                                                  \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    HRESULT hr;                                                                                                 \
    EnterCriticalSection( &impl->cs );                                                                          \
    if (FAILED(hr = pfx##_v_reserve( impl, impl->count + 1 ))) { LeaveCriticalSection( &impl->cs ); return hr; }\
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                                \
    impl->items[impl->count++] = val; LeaveCriticalSection( &impl->cs ); return S_OK;                           \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_RemoveAtEnd( T_vec *i )                                                           \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    EnterCriticalSection( &impl->cs );                                                                          \
    if (!impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                                   \
    impl->count--;                                                                                              \
    if (impl->items[impl->count]) IUnknown_Release( (IUnknown *)impl->items[impl->count] );                      \
    LeaveCriticalSection( &impl->cs ); return S_OK;                                                             \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_Clear( T_vec *i )                                                                 \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    UINT32 k;                                                                                                   \
    EnterCriticalSection( &impl->cs );                                                                          \
    for (k = 0; k < impl->count; k++) if (impl->items[k]) IUnknown_Release( (IUnknown *)impl->items[k] );       \
    impl->count = 0; LeaveCriticalSection( &impl->cs ); return S_OK;                                            \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_GetMany( T_vec *i, UINT32 start, UINT32 cap, T_iface **items, UINT32 *actual )    \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    UINT32 n = 0;                                                                                               \
    if (!actual) return E_INVALIDARG;                                                                           \
    EnterCriticalSection( &impl->cs );                                                                          \
    while (n < cap && start + n < impl->count)                                                                  \
    {                                                                                                           \
        items[n] = impl->items[start + n];                                                                      \
        if (items[n]) IUnknown_AddRef( (IUnknown *)items[n] );                                                  \
        n++;                                                                                                    \
    }                                                                                                           \
    LeaveCriticalSection( &impl->cs ); *actual = n; return S_OK;                                                \
}                                                                                                               \
static HRESULT WINAPI pfx##_v_ReplaceAll( T_vec *i, UINT32 count, T_iface **items )                             \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_vec_from( i );                                                               \
    UINT32 k; HRESULT hr;                                                                                       \
    EnterCriticalSection( &impl->cs );                                                                          \
    for (k = 0; k < impl->count; k++) if (impl->items[k]) IUnknown_Release( (IUnknown *)impl->items[k] );       \
    impl->count = 0;                                                                                            \
    if (count && FAILED(hr = pfx##_v_reserve( impl, count ))) { LeaveCriticalSection( &impl->cs ); return hr; } \
    for (k = 0; k < count; k++)                                                                                 \
    {                                                                                                           \
        impl->items[k] = items[k];                                                                              \
        if (impl->items[k]) IUnknown_AddRef( (IUnknown *)impl->items[k] );                                      \
    }                                                                                                           \
    impl->count = count; LeaveCriticalSection( &impl->cs ); return S_OK;                                        \
}                                                                                                               \
static const struct T_vec##Vtbl pfx##_v_vtbl =                                                                  \
{                                                                                                               \
    pfx##_v_QI, pfx##_v_AddRef, pfx##_v_Release, pfx##_v_GetIids, pfx##_v_GetName, pfx##_v_GetTrust,            \
    pfx##_v_GetAt, pfx##_v_Size, pfx##_v_GetView, pfx##_v_IndexOf, pfx##_v_SetAt, pfx##_v_InsertAt,             \
    pfx##_v_RemoveAt, pfx##_v_Append, pfx##_v_RemoveAtEnd, pfx##_v_Clear, pfx##_v_GetMany, pfx##_v_ReplaceAll   \
};                                                                                                              \
DEFINE_IINSPECTABLE_( pfx##_vv, T_vv, struct pfx##_vec, pfx##_vv_from, IVectorView_iface, &impl->IVector_iface )\
static HRESULT WINAPI pfx##_vv_GetAt( T_vv *i, UINT32 idx, T_iface **v ) { return pfx##_v_GetAt( &pfx##_vv_from(i)->IVector_iface, idx, v ); } \
static HRESULT WINAPI pfx##_vv_Size( T_vv *i, UINT32 *v ) { return pfx##_v_Size( &pfx##_vv_from(i)->IVector_iface, v ); } \
static HRESULT WINAPI pfx##_vv_IndexOf( T_vv *i, T_iface *e, UINT32 *idx, boolean *f ) { return pfx##_v_IndexOf( &pfx##_vv_from(i)->IVector_iface, e, idx, f ); } \
static HRESULT WINAPI pfx##_vv_GetMany( T_vv *i, UINT32 s, UINT32 c, T_iface **it, UINT32 *a ) { return pfx##_v_GetMany( &pfx##_vv_from(i)->IVector_iface, s, c, it, a ); } \
static const struct T_vv##Vtbl pfx##_vv_vtbl =                                                                  \
{                                                                                                               \
    pfx##_vv_QueryInterface, pfx##_vv_AddRef, pfx##_vv_Release, pfx##_vv_GetIids, pfx##_vv_GetRuntimeClassName, pfx##_vv_GetTrustLevel, \
    pfx##_vv_GetAt, pfx##_vv_Size, pfx##_vv_IndexOf, pfx##_vv_GetMany                                           \
};                                                                                                              \
DEFINE_IINSPECTABLE_( pfx##_iter, T_iter_if, struct pfx##_vec, pfx##_iter_from, IIterable_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_iter_First( T_iter_if *i, T_it_if **first )                                         \
{                                                                                                               \
    struct pfx##_vec *impl = pfx##_iter_from( i );                                                              \
    struct pfx##_iter *it; UINT32 k;                                                                            \
    if (!first) return E_INVALIDARG;                                                                            \
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;                                                 \
    it->IIterator_iface.lpVtbl = &pfx##_it_vtbl; it->ref = 1;                                                   \
    EnterCriticalSection( &impl->cs );                                                                          \
    if (impl->count)                                                                                            \
    {                                                                                                           \
        if (!(it->items = calloc( impl->count, sizeof(*it->items) )))                                           \
        { LeaveCriticalSection( &impl->cs ); free( it ); return E_OUTOFMEMORY; }                                \
        for (k = 0; k < impl->count; k++)                                                                       \
        { it->items[k] = impl->items[k]; if (it->items[k]) IUnknown_AddRef( (IUnknown *)it->items[k] ); }       \
        it->count = impl->count;                                                                                \
    }                                                                                                           \
    LeaveCriticalSection( &impl->cs );                                                                          \
    *first = &it->IIterator_iface; return S_OK;                                                                 \
}                                                                                                               \
static const struct T_iter_if##Vtbl pfx##_iter_vtbl =                                                           \
{                                                                                                               \
    pfx##_iter_QueryInterface, pfx##_iter_AddRef, pfx##_iter_Release, pfx##_iter_GetIids, pfx##_iter_GetRuntimeClassName, pfx##_iter_GetTrustLevel, \
    pfx##_iter_First                                                                                            \
};                                                                                                              \
static HRESULT pfx##_vec_create( T_vec **out )                                                                  \
{                                                                                                               \
    struct pfx##_vec *impl;                                                                                     \
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;                                             \
    impl->IVector_iface.lpVtbl = &pfx##_v_vtbl;                                                                 \
    impl->IVectorView_iface.lpVtbl = &pfx##_vv_vtbl;                                                            \
    impl->IIterable_iface.lpVtbl = &pfx##_iter_vtbl;                                                            \
    impl->ref = 1;                                                                                              \
    InitializeCriticalSection( &impl->cs );                                                                     \
    *out = &impl->IVector_iface; return S_OK;                                                                   \
}

DEFINE_MEDIA_VECTOR( ttline, ITimedTextLine, IVector_TimedTextLine, IVectorView_TimedTextLine,
                     IIterable_TimedTextLine, IIterator_TimedTextLine,
                     IID_IVector_TimedTextLine, IID_IVectorView_TimedTextLine,
                     IID_IIterable_TimedTextLine, IID_IIterator_TimedTextLine )

DEFINE_MEDIA_VECTOR( ttsub, ITimedTextSubformat, IVector_TimedTextSubformat, IVectorView_TimedTextSubformat,
                     IIterable_TimedTextSubformat, IIterator_TimedTextSubformat,
                     IID_IVector_TimedTextSubformat, IID_IVectorView_TimedTextSubformat,
                     IID_IIterable_TimedTextSubformat, IID_IIterator_TimedTextSubformat )

/* Observable vectors for TimedTextSource & TimedMetadataTrack */
#define DEFINE_OBSERVABLE_VECTOR( pfx, T_iface, T_obs, T_vec, T_vv, T_iter_if, T_it_if, T_chg, IID_obs, IID_vec, IID_vv, IID_iter, IID_it ) \
DEFINE_MEDIA_VECTOR( pfx##_base, T_iface, T_vec, T_vv, T_iter_if, T_it_if, IID_vec, IID_vv, IID_iter, IID_it ) \
struct pfx##_obs                                                                                                \
{                                                                                                               \
    T_obs IObservable_iface;                                                                                    \
    T_vec *inner;                                                                                               \
    LONG ref;                                                                                                   \
    INT64 next_token;                                                                                           \
};                                                                                                              \
static inline struct pfx##_obs *pfx##_obs_from( T_obs *i ) { return CONTAINING_RECORD( i, struct pfx##_obs, IObservable_iface ); } \
static HRESULT WINAPI pfx##_obs_QI( T_obs *i, REFIID iid, void **out )                                          \
{                                                                                                               \
    struct pfx##_obs *impl = pfx##_obs_from( i );                                                               \
    if (!out) return E_POINTER;                                                                                 \
    *out = NULL;                                                                                                \
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;                                 \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||                           \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_obs ))                                  \
    {                                                                                                           \
        *out = &impl->IObservable_iface; IInspectable_AddRef( *out ); return S_OK;                              \
    }                                                                                                           \
    return IInspectable_QueryInterface( (IInspectable *)impl->inner, iid, out );                                \
}                                                                                                               \
static ULONG WINAPI pfx##_obs_AddRef( T_obs *i ) { return InterlockedIncrement( &pfx##_obs_from( i )->ref ); }  \
static ULONG WINAPI pfx##_obs_Release( T_obs *i )                                                               \
{                                                                                                               \
    struct pfx##_obs *impl = pfx##_obs_from( i );                                                               \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                             \
    if (!ref) { if (impl->inner) IInspectable_Release( (IInspectable *)impl->inner ); free( impl ); }           \
    return ref;                                                                                                 \
}                                                                                                               \
static HRESULT WINAPI pfx##_obs_GetIids( T_obs *i, ULONG *c, IID **id )                                         \
{                                                                                                               \
    IID *arr;                                                                                                   \
    if (!c || !id) return E_INVALIDARG;                                                                         \
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;                                      \
    arr[0] = IID_obs; arr[1] = IID_vec; arr[2] = IID_iter; *c = 3; *id = arr; return S_OK;                      \
}                                                                                                               \
static HRESULT WINAPI pfx##_obs_GetName( T_obs *i, HSTRING *n ) { *n = NULL; return S_OK; }                     \
static HRESULT WINAPI pfx##_obs_GetTrust( T_obs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }            \
static HRESULT WINAPI pfx##_obs_add_Changed( T_obs *i, T_chg *h, EventRegistrationToken *tok )                  \
{                                                                                                               \
    if (!h || !tok) return E_INVALIDARG;                                                                        \
    tok->value = InterlockedIncrement64( &pfx##_obs_from( i )->next_token );                                    \
    return S_OK;                                                                                                \
}                                                                                                               \
static HRESULT WINAPI pfx##_obs_remove_Changed( T_obs *i, EventRegistrationToken tok ) { return S_OK; }         \
static const struct T_obs##Vtbl pfx##_obs_vtbl =                                                                \
{                                                                                                               \
    pfx##_obs_QI, pfx##_obs_AddRef, pfx##_obs_Release, pfx##_obs_GetIids, pfx##_obs_GetName, pfx##_obs_GetTrust,\
    pfx##_obs_add_Changed, pfx##_obs_remove_Changed                                                             \
};                                                                                                              \
static HRESULT pfx##_obs_create( T_obs **out )                                                                  \
{                                                                                                               \
    struct pfx##_obs *impl; HRESULT hr;                                                                         \
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;                                             \
    impl->IObservable_iface.lpVtbl = &pfx##_obs_vtbl;                                                           \
    impl->ref = 1;                                                                                              \
    if (FAILED(hr = pfx##_base_vec_create( &impl->inner ))) { free( impl ); return hr; }                        \
    *out = &impl->IObservable_iface; return S_OK;                                                               \
}

DEFINE_OBSERVABLE_VECTOR( ttsrc, ITimedTextSource, IObservableVector_TimedTextSource,
                          IVector_TimedTextSource, IVectorView_TimedTextSource,
                          IIterable_TimedTextSource, IIterator_TimedTextSource,
                          IVectorChangedEventHandler_TimedTextSource,
                          IID_IObservableVector_TimedTextSource, IID_IVector_TimedTextSource,
                          IID_IVectorView_TimedTextSource, IID_IIterable_TimedTextSource,
                          IID_IIterator_TimedTextSource )

DEFINE_OBSERVABLE_VECTOR( tmtrack, ITimedMetadataTrack, IObservableVector_TimedMetadataTrack,
                          IVector_TimedMetadataTrack, IVectorView_TimedMetadataTrack,
                          IIterable_TimedMetadataTrack, IIterator_TimedMetadataTrack,
                          IVectorChangedEventHandler_TimedMetadataTrack,
                          IID_IObservableVector_TimedMetadataTrack, IID_IVector_TimedMetadataTrack,
                          IID_IVectorView_TimedMetadataTrack, IID_IIterable_TimedMetadataTrack,
                          IID_IIterator_TimedMetadataTrack )

/* ============================================================================
 * TimedTextRuby, TimedTextBouten, TimedTextStyle
 * ============================================================================ */

struct tt_ruby
{
    ITimedTextRuby ITimedTextRuby_iface;
    LONG ref;
    HSTRING text;
    TimedTextRubyPosition position;
    TimedTextRubyAlign align;
    TimedTextRubyReserve reserve;
};

static inline struct tt_ruby *impl_from_ruby( ITimedTextRuby *i ) { return CONTAINING_RECORD( i, struct tt_ruby, ITimedTextRuby_iface ); }
static HRESULT WINAPI ruby_QI( ITimedTextRuby *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextRuby ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI ruby_AddRef( ITimedTextRuby *i ) { return InterlockedIncrement( &impl_from_ruby( i )->ref ); }
static ULONG WINAPI ruby_Release( ITimedTextRuby *i )
{
    struct tt_ruby *impl = impl_from_ruby( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { WindowsDeleteString( impl->text ); free( impl ); }
    return ref;
}
static HRESULT WINAPI ruby_GetIids( ITimedTextRuby *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextRuby; *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI ruby_GetName( ITimedTextRuby *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextRuby,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextRuby ), n );
}
static HRESULT WINAPI ruby_GetTrust( ITimedTextRuby *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ruby_get_Text( ITimedTextRuby *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_ruby( i )->text, v ); }
static HRESULT WINAPI ruby_put_Text( ITimedTextRuby *i, HSTRING v )
{
    struct tt_ruby *impl = impl_from_ruby( i );
    HSTRING dup = NULL;
    HRESULT hr = WindowsDuplicateString( v, &dup );
    if (FAILED(hr)) return hr;
    WindowsDeleteString( impl->text ); impl->text = dup; return S_OK;
}
static HRESULT WINAPI ruby_get_Position( ITimedTextRuby *i, TimedTextRubyPosition *v ) { *v = impl_from_ruby( i )->position; return S_OK; }
static HRESULT WINAPI ruby_put_Position( ITimedTextRuby *i, TimedTextRubyPosition v ) { impl_from_ruby( i )->position = v; return S_OK; }
static HRESULT WINAPI ruby_get_Align( ITimedTextRuby *i, TimedTextRubyAlign *v ) { *v = impl_from_ruby( i )->align; return S_OK; }
static HRESULT WINAPI ruby_put_Align( ITimedTextRuby *i, TimedTextRubyAlign v ) { impl_from_ruby( i )->align = v; return S_OK; }
static HRESULT WINAPI ruby_get_Reserve( ITimedTextRuby *i, TimedTextRubyReserve *v ) { *v = impl_from_ruby( i )->reserve; return S_OK; }
static HRESULT WINAPI ruby_put_Reserve( ITimedTextRuby *i, TimedTextRubyReserve v ) { impl_from_ruby( i )->reserve = v; return S_OK; }
static const struct ITimedTextRubyVtbl ruby_vtbl =
{
    ruby_QI, ruby_AddRef, ruby_Release, ruby_GetIids, ruby_GetName, ruby_GetTrust,
    ruby_get_Text, ruby_put_Text, ruby_get_Position, ruby_put_Position,
    ruby_get_Align, ruby_put_Align, ruby_get_Reserve, ruby_put_Reserve,
};

struct tt_bouten
{
    ITimedTextBouten ITimedTextBouten_iface;
    LONG ref;
    TimedTextBoutenType type;
    Color color;
    TimedTextBoutenPosition position;
};

static inline struct tt_bouten *impl_from_bouten( ITimedTextBouten *i ) { return CONTAINING_RECORD( i, struct tt_bouten, ITimedTextBouten_iface ); }
static HRESULT WINAPI bouten_QI( ITimedTextBouten *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextBouten ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI bouten_AddRef( ITimedTextBouten *i ) { return InterlockedIncrement( &impl_from_bouten( i )->ref ); }
static ULONG WINAPI bouten_Release( ITimedTextBouten *i )
{
    struct tt_bouten *impl = impl_from_bouten( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI bouten_GetIids( ITimedTextBouten *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextBouten; *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI bouten_GetName( ITimedTextBouten *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextBouten,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextBouten ), n );
}
static HRESULT WINAPI bouten_GetTrust( ITimedTextBouten *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI bouten_get_Type( ITimedTextBouten *i, TimedTextBoutenType *v ) { *v = impl_from_bouten( i )->type; return S_OK; }
static HRESULT WINAPI bouten_put_Type( ITimedTextBouten *i, TimedTextBoutenType v ) { impl_from_bouten( i )->type = v; return S_OK; }
static HRESULT WINAPI bouten_get_Color( ITimedTextBouten *i, Color *v ) { *v = impl_from_bouten( i )->color; return S_OK; }
static HRESULT WINAPI bouten_put_Color( ITimedTextBouten *i, Color v ) { impl_from_bouten( i )->color = v; return S_OK; }
static HRESULT WINAPI bouten_get_Position( ITimedTextBouten *i, TimedTextBoutenPosition *v ) { *v = impl_from_bouten( i )->position; return S_OK; }
static HRESULT WINAPI bouten_put_Position( ITimedTextBouten *i, TimedTextBoutenPosition v ) { impl_from_bouten( i )->position = v; return S_OK; }
static const struct ITimedTextBoutenVtbl bouten_vtbl =
{
    bouten_QI, bouten_AddRef, bouten_Release, bouten_GetIids, bouten_GetName, bouten_GetTrust,
    bouten_get_Type, bouten_put_Type, bouten_get_Color, bouten_put_Color, bouten_get_Position, bouten_put_Position,
};

struct tt_style
{
    ITimedTextStyle ITimedTextStyle_iface;
    ITimedTextStyle2 ITimedTextStyle2_iface;
    ITimedTextStyle3 ITimedTextStyle3_iface;
    LONG ref;
    HSTRING name;
    HSTRING font_family;
    TimedTextDouble font_size;
    TimedTextWeight font_weight;
    Color foreground;
    Color background;
    boolean bg_always_shown;
    TimedTextFlowDirection flow_dir;
    TimedTextLineAlignment line_align;
    Color outline_color;
    TimedTextDouble outline_thickness;
    TimedTextDouble outline_radius;
    TimedTextFontStyle font_style;
    boolean underline;
    boolean line_through;
    boolean overline;
    ITimedTextRuby *ruby;
    ITimedTextBouten *bouten;
    boolean is_text_combined;
    DOUBLE font_angle;
};

static inline struct tt_style *impl_from_style( ITimedTextStyle *i ) { return CONTAINING_RECORD( i, struct tt_style, ITimedTextStyle_iface ); }
static HRESULT WINAPI style_QI( ITimedTextStyle *i, REFIID iid, void **out )
{
    struct tt_style *impl = impl_from_style( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextStyle ))
    { *out = &impl->ITimedTextStyle_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ITimedTextStyle2 ))
    { *out = &impl->ITimedTextStyle2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ITimedTextStyle3 ))
    { *out = &impl->ITimedTextStyle3_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI style_AddRef( ITimedTextStyle *i ) { return InterlockedIncrement( &impl_from_style( i )->ref ); }
static ULONG WINAPI style_Release( ITimedTextStyle *i )
{
    struct tt_style *impl = impl_from_style( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name );
        WindowsDeleteString( impl->font_family );
        if (impl->ruby) ITimedTextRuby_Release( impl->ruby );
        if (impl->bouten) ITimedTextBouten_Release( impl->bouten );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI style_GetIids( ITimedTextStyle *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextStyle; arr[1] = IID_ITimedTextStyle2; arr[2] = IID_ITimedTextStyle3;
    *c = 3; *id = arr; return S_OK;
}
static HRESULT WINAPI style_GetName( ITimedTextStyle *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextStyle,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextStyle ), n );
}
static HRESULT WINAPI style_GetTrust( ITimedTextStyle *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT hstr_replace( HSTRING *dst, HSTRING src )
{
    HSTRING dup = NULL;
    HRESULT hr = WindowsDuplicateString( src, &dup );
    if (FAILED(hr)) return hr;
    WindowsDeleteString( *dst );
    *dst = dup;
    return S_OK;
}

static HRESULT WINAPI style_get_Name( ITimedTextStyle *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_style( i )->name, v ); }
static HRESULT WINAPI style_put_Name( ITimedTextStyle *i, HSTRING v ) { return hstr_replace( &impl_from_style( i )->name, v ); }
static HRESULT WINAPI style_get_FontFamily( ITimedTextStyle *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_style( i )->font_family, v ); }
static HRESULT WINAPI style_put_FontFamily( ITimedTextStyle *i, HSTRING v ) { return hstr_replace( &impl_from_style( i )->font_family, v ); }
static HRESULT WINAPI style_get_FontSize( ITimedTextStyle *i, TimedTextDouble *v ) { *v = impl_from_style( i )->font_size; return S_OK; }
static HRESULT WINAPI style_put_FontSize( ITimedTextStyle *i, TimedTextDouble v ) { impl_from_style( i )->font_size = v; return S_OK; }
static HRESULT WINAPI style_get_FontWeight( ITimedTextStyle *i, TimedTextWeight *v ) { *v = impl_from_style( i )->font_weight; return S_OK; }
static HRESULT WINAPI style_put_FontWeight( ITimedTextStyle *i, TimedTextWeight v ) { impl_from_style( i )->font_weight = v; return S_OK; }
static HRESULT WINAPI style_get_Foreground( ITimedTextStyle *i, Color *v ) { *v = impl_from_style( i )->foreground; return S_OK; }
static HRESULT WINAPI style_put_Foreground( ITimedTextStyle *i, Color v ) { impl_from_style( i )->foreground = v; return S_OK; }
static HRESULT WINAPI style_get_Background( ITimedTextStyle *i, Color *v ) { *v = impl_from_style( i )->background; return S_OK; }
static HRESULT WINAPI style_put_Background( ITimedTextStyle *i, Color v ) { impl_from_style( i )->background = v; return S_OK; }
static HRESULT WINAPI style_get_IsBgAlwaysShown( ITimedTextStyle *i, boolean *v ) { *v = impl_from_style( i )->bg_always_shown; return S_OK; }
static HRESULT WINAPI style_put_IsBgAlwaysShown( ITimedTextStyle *i, boolean v ) { impl_from_style( i )->bg_always_shown = v ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI style_get_FlowDirection( ITimedTextStyle *i, TimedTextFlowDirection *v ) { *v = impl_from_style( i )->flow_dir; return S_OK; }
static HRESULT WINAPI style_put_FlowDirection( ITimedTextStyle *i, TimedTextFlowDirection v ) { impl_from_style( i )->flow_dir = v; return S_OK; }
static HRESULT WINAPI style_get_LineAlignment( ITimedTextStyle *i, TimedTextLineAlignment *v ) { *v = impl_from_style( i )->line_align; return S_OK; }
static HRESULT WINAPI style_put_LineAlignment( ITimedTextStyle *i, TimedTextLineAlignment v ) { impl_from_style( i )->line_align = v; return S_OK; }
static HRESULT WINAPI style_get_OutlineColor( ITimedTextStyle *i, Color *v ) { *v = impl_from_style( i )->outline_color; return S_OK; }
static HRESULT WINAPI style_put_OutlineColor( ITimedTextStyle *i, Color v ) { impl_from_style( i )->outline_color = v; return S_OK; }
static HRESULT WINAPI style_get_OutlineThickness( ITimedTextStyle *i, TimedTextDouble *v ) { *v = impl_from_style( i )->outline_thickness; return S_OK; }
static HRESULT WINAPI style_put_OutlineThickness( ITimedTextStyle *i, TimedTextDouble v ) { impl_from_style( i )->outline_thickness = v; return S_OK; }
static HRESULT WINAPI style_get_OutlineRadius( ITimedTextStyle *i, TimedTextDouble *v ) { *v = impl_from_style( i )->outline_radius; return S_OK; }
static HRESULT WINAPI style_put_OutlineRadius( ITimedTextStyle *i, TimedTextDouble v ) { impl_from_style( i )->outline_radius = v; return S_OK; }

static const struct ITimedTextStyleVtbl style_vtbl =
{
    style_QI, style_AddRef, style_Release, style_GetIids, style_GetName, style_GetTrust,
    style_get_Name, style_put_Name, style_get_FontFamily, style_put_FontFamily,
    style_get_FontSize, style_put_FontSize, style_get_FontWeight, style_put_FontWeight,
    style_get_Foreground, style_put_Foreground, style_get_Background, style_put_Background,
    style_get_IsBgAlwaysShown, style_put_IsBgAlwaysShown, style_get_FlowDirection, style_put_FlowDirection,
    style_get_LineAlignment, style_put_LineAlignment, style_get_OutlineColor, style_put_OutlineColor,
    style_get_OutlineThickness, style_put_OutlineThickness, style_get_OutlineRadius, style_put_OutlineRadius,
};

DEFINE_IINSPECTABLE( style2, ITimedTextStyle2, struct tt_style, ITimedTextStyle_iface )
static HRESULT WINAPI style2_get_FontStyle( ITimedTextStyle2 *i, TimedTextFontStyle *v ) { *v = impl_from_ITimedTextStyle2( i )->font_style; return S_OK; }
static HRESULT WINAPI style2_put_FontStyle( ITimedTextStyle2 *i, TimedTextFontStyle v ) { impl_from_ITimedTextStyle2( i )->font_style = v; return S_OK; }
static HRESULT WINAPI style2_get_Underline( ITimedTextStyle2 *i, boolean *v ) { *v = impl_from_ITimedTextStyle2( i )->underline; return S_OK; }
static HRESULT WINAPI style2_put_Underline( ITimedTextStyle2 *i, boolean v ) { impl_from_ITimedTextStyle2( i )->underline = v ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI style2_get_LineThrough( ITimedTextStyle2 *i, boolean *v ) { *v = impl_from_ITimedTextStyle2( i )->line_through; return S_OK; }
static HRESULT WINAPI style2_put_LineThrough( ITimedTextStyle2 *i, boolean v ) { impl_from_ITimedTextStyle2( i )->line_through = v ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI style2_get_Overline( ITimedTextStyle2 *i, boolean *v ) { *v = impl_from_ITimedTextStyle2( i )->overline; return S_OK; }
static HRESULT WINAPI style2_put_Overline( ITimedTextStyle2 *i, boolean v ) { impl_from_ITimedTextStyle2( i )->overline = v ? TRUE : FALSE; return S_OK; }
static const struct ITimedTextStyle2Vtbl style2_vtbl =
{
    style2_QueryInterface, style2_AddRef, style2_Release, style2_GetIids, style2_GetRuntimeClassName, style2_GetTrustLevel,
    style2_get_FontStyle, style2_put_FontStyle, style2_get_Underline, style2_put_Underline,
    style2_get_LineThrough, style2_put_LineThrough, style2_get_Overline, style2_put_Overline,
};

DEFINE_IINSPECTABLE( style3, ITimedTextStyle3, struct tt_style, ITimedTextStyle_iface )
static HRESULT WINAPI style3_get_Ruby( ITimedTextStyle3 *i, ITimedTextRuby **v )
{
    struct tt_style *impl = impl_from_ITimedTextStyle3( i );
    if (!v) return E_INVALIDARG;
    *v = impl->ruby;
    if (*v) ITimedTextRuby_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI style3_get_Bouten( ITimedTextStyle3 *i, ITimedTextBouten **v )
{
    struct tt_style *impl = impl_from_ITimedTextStyle3( i );
    if (!v) return E_INVALIDARG;
    *v = impl->bouten;
    if (*v) ITimedTextBouten_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI style3_get_IsTextCombined( ITimedTextStyle3 *i, boolean *v ) { *v = impl_from_ITimedTextStyle3( i )->is_text_combined; return S_OK; }
static HRESULT WINAPI style3_put_IsTextCombined( ITimedTextStyle3 *i, boolean v ) { impl_from_ITimedTextStyle3( i )->is_text_combined = v ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI style3_get_FontAngle( ITimedTextStyle3 *i, DOUBLE *v ) { *v = impl_from_ITimedTextStyle3( i )->font_angle; return S_OK; }
static HRESULT WINAPI style3_put_FontAngle( ITimedTextStyle3 *i, DOUBLE v ) { impl_from_ITimedTextStyle3( i )->font_angle = v; return S_OK; }
static const struct ITimedTextStyle3Vtbl style3_vtbl =
{
    style3_QueryInterface, style3_AddRef, style3_Release, style3_GetIids, style3_GetRuntimeClassName, style3_GetTrustLevel,
    style3_get_Ruby, style3_get_Bouten, style3_get_IsTextCombined, style3_put_IsTextCombined,
    style3_get_FontAngle, style3_put_FontAngle,
};

static HRESULT timed_text_style_create( ITimedTextStyle **out )
{
    struct tt_style *impl;
    struct tt_ruby *ruby;
    struct tt_bouten *bouten;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITimedTextStyle_iface.lpVtbl = &style_vtbl;
    impl->ITimedTextStyle2_iface.lpVtbl = &style2_vtbl;
    impl->ITimedTextStyle3_iface.lpVtbl = &style3_vtbl;
    impl->ref = 1;
    WindowsCreateString( L"default", 7, &impl->font_family );
    impl->font_size.Value = 100.0;
    impl->font_size.Unit = TimedTextUnit_Percentage;
    impl->font_weight = TimedTextWeight_Normal;
    impl->foreground.A = 255; impl->foreground.R = 255; impl->foreground.G = 255; impl->foreground.B = 255;
    impl->outline_thickness.Unit = TimedTextUnit_Percentage;
    impl->outline_radius.Unit = TimedTextUnit_Percentage;

    if ((ruby = calloc( 1, sizeof(*ruby) )))
    {
        ruby->ITimedTextRuby_iface.lpVtbl = &ruby_vtbl;
        ruby->ref = 1;
        impl->ruby = &ruby->ITimedTextRuby_iface;
    }
    if ((bouten = calloc( 1, sizeof(*bouten) )))
    {
        bouten->ITimedTextBouten_iface.lpVtbl = &bouten_vtbl;
        bouten->ref = 1;
        impl->bouten = &bouten->ITimedTextBouten_iface;
    }

    *out = &impl->ITimedTextStyle_iface;
    return S_OK;
}

/* ============================================================================
 * TimedTextRegion, TimedTextSubformat, TimedTextLine, TimedTextCue
 * ============================================================================ */

struct tt_region
{
    ITimedTextRegion ITimedTextRegion_iface;
    LONG ref;
    HSTRING name;
    TimedTextPoint position;
    TimedTextSize extent;
    Color background;
    TimedTextWritingMode writing_mode;
    TimedTextDisplayAlignment display_align;
    TimedTextDouble line_height;
    boolean overflow_clipped;
    TimedTextPadding padding;
    TimedTextWrapping text_wrapping;
    INT32 z_index;
    TimedTextScrollMode scroll_mode;
};

static inline struct tt_region *impl_from_region( ITimedTextRegion *i ) { return CONTAINING_RECORD( i, struct tt_region, ITimedTextRegion_iface ); }
static HRESULT WINAPI reg_QI( ITimedTextRegion *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextRegion ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI reg_AddRef( ITimedTextRegion *i ) { return InterlockedIncrement( &impl_from_region( i )->ref ); }
static ULONG WINAPI reg_Release( ITimedTextRegion *i )
{
    struct tt_region *impl = impl_from_region( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { WindowsDeleteString( impl->name ); free( impl ); }
    return ref;
}
static HRESULT WINAPI reg_GetIids( ITimedTextRegion *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextRegion; *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI reg_GetName( ITimedTextRegion *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextRegion,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextRegion ), n );
}
static HRESULT WINAPI reg_GetTrust( ITimedTextRegion *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI reg_get_Name( ITimedTextRegion *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_region( i )->name, v ); }
static HRESULT WINAPI reg_put_Name( ITimedTextRegion *i, HSTRING v ) { return hstr_replace( &impl_from_region( i )->name, v ); }
static HRESULT WINAPI reg_get_Position( ITimedTextRegion *i, TimedTextPoint *v ) { *v = impl_from_region( i )->position; return S_OK; }
static HRESULT WINAPI reg_put_Position( ITimedTextRegion *i, TimedTextPoint v ) { impl_from_region( i )->position = v; return S_OK; }
static HRESULT WINAPI reg_get_Extent( ITimedTextRegion *i, TimedTextSize *v ) { *v = impl_from_region( i )->extent; return S_OK; }
static HRESULT WINAPI reg_put_Extent( ITimedTextRegion *i, TimedTextSize v ) { impl_from_region( i )->extent = v; return S_OK; }
static HRESULT WINAPI reg_get_Background( ITimedTextRegion *i, Color *v ) { *v = impl_from_region( i )->background; return S_OK; }
static HRESULT WINAPI reg_put_Background( ITimedTextRegion *i, Color v ) { impl_from_region( i )->background = v; return S_OK; }
static HRESULT WINAPI reg_get_WritingMode( ITimedTextRegion *i, TimedTextWritingMode *v ) { *v = impl_from_region( i )->writing_mode; return S_OK; }
static HRESULT WINAPI reg_put_WritingMode( ITimedTextRegion *i, TimedTextWritingMode v ) { impl_from_region( i )->writing_mode = v; return S_OK; }
static HRESULT WINAPI reg_get_DisplayAlignment( ITimedTextRegion *i, TimedTextDisplayAlignment *v ) { *v = impl_from_region( i )->display_align; return S_OK; }
static HRESULT WINAPI reg_put_DisplayAlignment( ITimedTextRegion *i, TimedTextDisplayAlignment v ) { impl_from_region( i )->display_align = v; return S_OK; }
static HRESULT WINAPI reg_get_LineHeight( ITimedTextRegion *i, TimedTextDouble *v ) { *v = impl_from_region( i )->line_height; return S_OK; }
static HRESULT WINAPI reg_put_LineHeight( ITimedTextRegion *i, TimedTextDouble v ) { impl_from_region( i )->line_height = v; return S_OK; }
static HRESULT WINAPI reg_get_IsOverflowClipped( ITimedTextRegion *i, boolean *v ) { *v = impl_from_region( i )->overflow_clipped; return S_OK; }
static HRESULT WINAPI reg_put_IsOverflowClipped( ITimedTextRegion *i, boolean v ) { impl_from_region( i )->overflow_clipped = v ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI reg_get_Padding( ITimedTextRegion *i, TimedTextPadding *v ) { *v = impl_from_region( i )->padding; return S_OK; }
static HRESULT WINAPI reg_put_Padding( ITimedTextRegion *i, TimedTextPadding v ) { impl_from_region( i )->padding = v; return S_OK; }
static HRESULT WINAPI reg_get_TextWrapping( ITimedTextRegion *i, TimedTextWrapping *v ) { *v = impl_from_region( i )->text_wrapping; return S_OK; }
static HRESULT WINAPI reg_put_TextWrapping( ITimedTextRegion *i, TimedTextWrapping v ) { impl_from_region( i )->text_wrapping = v; return S_OK; }
static HRESULT WINAPI reg_get_ZIndex( ITimedTextRegion *i, INT32 *v ) { *v = impl_from_region( i )->z_index; return S_OK; }
static HRESULT WINAPI reg_put_ZIndex( ITimedTextRegion *i, INT32 v ) { impl_from_region( i )->z_index = v; return S_OK; }
static HRESULT WINAPI reg_get_ScrollMode( ITimedTextRegion *i, TimedTextScrollMode *v ) { *v = impl_from_region( i )->scroll_mode; return S_OK; }
static HRESULT WINAPI reg_put_ScrollMode( ITimedTextRegion *i, TimedTextScrollMode v ) { impl_from_region( i )->scroll_mode = v; return S_OK; }

static const struct ITimedTextRegionVtbl region_vtbl =
{
    reg_QI, reg_AddRef, reg_Release, reg_GetIids, reg_GetName, reg_GetTrust,
    reg_get_Name, reg_put_Name, reg_get_Position, reg_put_Position,
    reg_get_Extent, reg_put_Extent, reg_get_Background, reg_put_Background,
    reg_get_WritingMode, reg_put_WritingMode, reg_get_DisplayAlignment, reg_put_DisplayAlignment,
    reg_get_LineHeight, reg_put_LineHeight, reg_get_IsOverflowClipped, reg_put_IsOverflowClipped,
    reg_get_Padding, reg_put_Padding, reg_get_TextWrapping, reg_put_TextWrapping,
    reg_get_ZIndex, reg_put_ZIndex, reg_get_ScrollMode, reg_put_ScrollMode,
};

struct tt_subformat
{
    ITimedTextSubformat ITimedTextSubformat_iface;
    LONG ref;
    INT32 start_index;
    INT32 length;
    ITimedTextStyle *style;
};

static inline struct tt_subformat *impl_from_subfmt( ITimedTextSubformat *i ) { return CONTAINING_RECORD( i, struct tt_subformat, ITimedTextSubformat_iface ); }
static HRESULT WINAPI subfmt_QI( ITimedTextSubformat *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextSubformat ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI subfmt_AddRef( ITimedTextSubformat *i ) { return InterlockedIncrement( &impl_from_subfmt( i )->ref ); }
static ULONG WINAPI subfmt_Release( ITimedTextSubformat *i )
{
    struct tt_subformat *impl = impl_from_subfmt( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->style) ITimedTextStyle_Release( impl->style ); free( impl ); }
    return ref;
}
static HRESULT WINAPI subfmt_GetIids( ITimedTextSubformat *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextSubformat; *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI subfmt_GetName( ITimedTextSubformat *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextSubformat,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextSubformat ), n );
}
static HRESULT WINAPI subfmt_GetTrust( ITimedTextSubformat *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI subfmt_get_StartIndex( ITimedTextSubformat *i, INT32 *v ) { *v = impl_from_subfmt( i )->start_index; return S_OK; }
static HRESULT WINAPI subfmt_put_StartIndex( ITimedTextSubformat *i, INT32 v ) { impl_from_subfmt( i )->start_index = v; return S_OK; }
static HRESULT WINAPI subfmt_get_Length( ITimedTextSubformat *i, INT32 *v ) { *v = impl_from_subfmt( i )->length; return S_OK; }
static HRESULT WINAPI subfmt_put_Length( ITimedTextSubformat *i, INT32 v ) { impl_from_subfmt( i )->length = v; return S_OK; }
static HRESULT WINAPI subfmt_get_Style( ITimedTextSubformat *i, ITimedTextStyle **v )
{
    struct tt_subformat *impl = impl_from_subfmt( i );
    if (!v) return E_INVALIDARG;
    *v = impl->style;
    if (*v) ITimedTextStyle_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI subfmt_put_Style( ITimedTextSubformat *i, ITimedTextStyle *v )
{
    struct tt_subformat *impl = impl_from_subfmt( i );
    if (v) ITimedTextStyle_AddRef( v );
    if (impl->style) ITimedTextStyle_Release( impl->style );
    impl->style = v;
    return S_OK;
}
static const struct ITimedTextSubformatVtbl subfmt_vtbl =
{
    subfmt_QI, subfmt_AddRef, subfmt_Release, subfmt_GetIids, subfmt_GetName, subfmt_GetTrust,
    subfmt_get_StartIndex, subfmt_put_StartIndex, subfmt_get_Length, subfmt_put_Length,
    subfmt_get_Style, subfmt_put_Style,
};

struct tt_line
{
    ITimedTextLine ITimedTextLine_iface;
    LONG ref;
    HSTRING text;
    IVector_TimedTextSubformat *subformats;
};

static inline struct tt_line *impl_from_line( ITimedTextLine *i ) { return CONTAINING_RECORD( i, struct tt_line, ITimedTextLine_iface ); }
static HRESULT WINAPI line_QI( ITimedTextLine *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextLine ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI line_AddRef( ITimedTextLine *i ) { return InterlockedIncrement( &impl_from_line( i )->ref ); }
static ULONG WINAPI line_Release( ITimedTextLine *i )
{
    struct tt_line *impl = impl_from_line( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->text );
        if (impl->subformats) IVector_TimedTextSubformat_Release( impl->subformats );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI line_GetIids( ITimedTextLine *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextLine; *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI line_GetName( ITimedTextLine *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextLine,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextLine ), n );
}
static HRESULT WINAPI line_GetTrust( ITimedTextLine *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI line_get_Text( ITimedTextLine *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_line( i )->text, v ); }
static HRESULT WINAPI line_put_Text( ITimedTextLine *i, HSTRING v ) { return hstr_replace( &impl_from_line( i )->text, v ); }
static HRESULT WINAPI line_get_Subformats( ITimedTextLine *i, IVector_TimedTextSubformat **v )
{
    struct tt_line *impl = impl_from_line( i );
    if (!v) return E_INVALIDARG;
    *v = impl->subformats;
    IVector_TimedTextSubformat_AddRef( *v );
    return S_OK;
}
static const struct ITimedTextLineVtbl line_vtbl =
{
    line_QI, line_AddRef, line_Release, line_GetIids, line_GetName, line_GetTrust,
    line_get_Text, line_put_Text, line_get_Subformats,
};

struct tt_cue
{
    ITimedTextCue ITimedTextCue_iface;
    IMediaCue IMediaCue_iface;
    LONG ref;
    TimeSpan start_time;
    TimeSpan duration;
    HSTRING id;
    ITimedTextRegion *region;
    ITimedTextStyle *style;
    IVector_TimedTextLine *lines;
};

static inline struct tt_cue *impl_from_cue( ITimedTextCue *i ) { return CONTAINING_RECORD( i, struct tt_cue, ITimedTextCue_iface ); }
static HRESULT WINAPI cue_QI( ITimedTextCue *i, REFIID iid, void **out )
{
    struct tt_cue *impl = impl_from_cue( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextCue ))
    { *out = &impl->ITimedTextCue_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaCue ))
    { *out = &impl->IMediaCue_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI cue_AddRef( ITimedTextCue *i ) { return InterlockedIncrement( &impl_from_cue( i )->ref ); }
static ULONG WINAPI cue_Release( ITimedTextCue *i )
{
    struct tt_cue *impl = impl_from_cue( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->id );
        if (impl->region) ITimedTextRegion_Release( impl->region );
        if (impl->style) ITimedTextStyle_Release( impl->style );
        if (impl->lines) IVector_TimedTextLine_Release( impl->lines );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cue_GetIids( ITimedTextCue *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextCue; arr[1] = IID_IMediaCue; *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI cue_GetName( ITimedTextCue *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextCue,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextCue ), n );
}
static HRESULT WINAPI cue_GetTrust( ITimedTextCue *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cue_get_Region( ITimedTextCue *i, ITimedTextRegion **v )
{
    struct tt_cue *impl = impl_from_cue( i );
    if (!v) return E_INVALIDARG;
    *v = impl->region; if (*v) ITimedTextRegion_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI cue_put_Region( ITimedTextCue *i, ITimedTextRegion *v )
{
    struct tt_cue *impl = impl_from_cue( i );
    if (v) ITimedTextRegion_AddRef( v );
    if (impl->region) ITimedTextRegion_Release( impl->region );
    impl->region = v; return S_OK;
}
static HRESULT WINAPI cue_get_Style( ITimedTextCue *i, ITimedTextStyle **v )
{
    struct tt_cue *impl = impl_from_cue( i );
    if (!v) return E_INVALIDARG;
    *v = impl->style; if (*v) ITimedTextStyle_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI cue_put_Style( ITimedTextCue *i, ITimedTextStyle *v )
{
    struct tt_cue *impl = impl_from_cue( i );
    if (v) ITimedTextStyle_AddRef( v );
    if (impl->style) ITimedTextStyle_Release( impl->style );
    impl->style = v; return S_OK;
}
static HRESULT WINAPI cue_get_Lines( ITimedTextCue *i, IVector_TimedTextLine **v )
{
    struct tt_cue *impl = impl_from_cue( i );
    if (!v) return E_INVALIDARG;
    *v = impl->lines; IVector_TimedTextLine_AddRef( *v ); return S_OK;
}
static const struct ITimedTextCueVtbl cue_vtbl =
{
    cue_QI, cue_AddRef, cue_Release, cue_GetIids, cue_GetName, cue_GetTrust,
    cue_get_Region, cue_put_Region, cue_get_Style, cue_put_Style, cue_get_Lines,
};

DEFINE_IINSPECTABLE( mcue, IMediaCue, struct tt_cue, ITimedTextCue_iface )
static HRESULT WINAPI mcue_put_StartTime( IMediaCue *i, TimeSpan v ) { impl_from_IMediaCue( i )->start_time = v; return S_OK; }
static HRESULT WINAPI mcue_get_StartTime( IMediaCue *i, TimeSpan *v ) { *v = impl_from_IMediaCue( i )->start_time; return S_OK; }
static HRESULT WINAPI mcue_put_Duration( IMediaCue *i, TimeSpan v ) { impl_from_IMediaCue( i )->duration = v; return S_OK; }
static HRESULT WINAPI mcue_get_Duration( IMediaCue *i, TimeSpan *v ) { *v = impl_from_IMediaCue( i )->duration; return S_OK; }
static HRESULT WINAPI mcue_put_Id( IMediaCue *i, HSTRING v ) { return hstr_replace( &impl_from_IMediaCue( i )->id, v ); }
static HRESULT WINAPI mcue_get_Id( IMediaCue *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IMediaCue( i )->id, v ); }
static const struct IMediaCueVtbl mcue_vtbl =
{
    mcue_QueryInterface, mcue_AddRef, mcue_Release, mcue_GetIids, mcue_GetRuntimeClassName, mcue_GetTrustLevel,
    mcue_put_StartTime, mcue_get_StartTime, mcue_put_Duration, mcue_get_Duration, mcue_put_Id, mcue_get_Id,
};

/* ============================================================================
 * TimedMetadataTrack & IVectorView<IMediaCue*>
 * ============================================================================ */

struct cue_iter
{
    IIterator_IMediaCue IIterator_iface;
    LONG ref;
    IMediaCue **items;
    UINT32 count;
    UINT32 index;
};
static inline struct cue_iter *impl_from_cue_iter( IIterator_IMediaCue *i ) { return CONTAINING_RECORD( i, struct cue_iter, IIterator_iface ); }
static HRESULT WINAPI cuei_QI( IIterator_IMediaCue *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_IMediaCue ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI cuei_AddRef( IIterator_IMediaCue *i ) { return InterlockedIncrement( &impl_from_cue_iter( i )->ref ); }
static ULONG WINAPI cuei_Release( IIterator_IMediaCue *i )
{
    struct cue_iter *impl = impl_from_cue_iter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IMediaCue_Release( impl->items[k] );
        free( impl->items ); free( impl );
    }
    return ref;
}
static HRESULT WINAPI cuei_GetIids( IIterator_IMediaCue *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI cuei_GetName( IIterator_IMediaCue *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI cuei_GetTrust( IIterator_IMediaCue *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cuei_Current( IIterator_IMediaCue *i, IMediaCue **v )
{
    struct cue_iter *impl = impl_from_cue_iter( i );
    if (!v) return E_INVALIDARG;
    if (impl->index >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[impl->index]; IMediaCue_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI cuei_HasCurrent( IIterator_IMediaCue *i, boolean *v ) { *v = (impl_from_cue_iter( i )->index < impl_from_cue_iter( i )->count) ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI cuei_MoveNext( IIterator_IMediaCue *i, boolean *v )
{
    struct cue_iter *impl = impl_from_cue_iter( i );
    if (impl->index < impl->count) impl->index++;
    *v = (impl->index < impl->count) ? TRUE : FALSE; return S_OK;
}
static HRESULT WINAPI cuei_GetMany( IIterator_IMediaCue *i, UINT32 cap, IMediaCue **items, UINT32 *actual )
{
    struct cue_iter *impl = impl_from_cue_iter( i );
    UINT32 n = 0;
    while (n < cap && impl->index < impl->count) { items[n] = impl->items[impl->index++]; IMediaCue_AddRef( items[n] ); n++; }
    *actual = n; return S_OK;
}
static const struct IIterator_IMediaCueVtbl cue_iter_vtbl =
{
    cuei_QI, cuei_AddRef, cuei_Release, cuei_GetIids, cuei_GetName, cuei_GetTrust,
    cuei_Current, cuei_HasCurrent, cuei_MoveNext, cuei_GetMany,
};

struct cue_vv
{
    IVectorView_IMediaCue IVectorView_iface;
    IIterable_IMediaCue IIterable_iface;
    LONG ref;
    IMediaCue **items;
    UINT32 count;
};
static inline struct cue_vv *impl_from_cue_vv( IVectorView_IMediaCue *i ) { return CONTAINING_RECORD( i, struct cue_vv, IVectorView_iface ); }
static HRESULT WINAPI cuevv_QI( IVectorView_IMediaCue *i, REFIID iid, void **out )
{
    struct cue_vv *impl = impl_from_cue_vv( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_IMediaCue ))
    { *out = &impl->IVectorView_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_IMediaCue ))
    { *out = &impl->IIterable_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI cuevv_AddRef( IVectorView_IMediaCue *i ) { return InterlockedIncrement( &impl_from_cue_vv( i )->ref ); }
static ULONG WINAPI cuevv_Release( IVectorView_IMediaCue *i )
{
    struct cue_vv *impl = impl_from_cue_vv( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IMediaCue_Release( impl->items[k] );
        free( impl->items ); free( impl );
    }
    return ref;
}
static HRESULT WINAPI cuevv_GetIids( IVectorView_IMediaCue *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IVectorView_IMediaCue; arr[1] = IID_IIterable_IMediaCue; *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI cuevv_GetName( IVectorView_IMediaCue *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI cuevv_GetTrust( IVectorView_IMediaCue *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cuevv_GetAt( IVectorView_IMediaCue *i, UINT32 idx, IMediaCue **v )
{
    struct cue_vv *impl = impl_from_cue_vv( i );
    if (!v) return E_INVALIDARG;
    if (idx >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[idx]; IMediaCue_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI cuevv_Size( IVectorView_IMediaCue *i, UINT32 *v ) { *v = impl_from_cue_vv( i )->count; return S_OK; }
static HRESULT WINAPI cuevv_IndexOf( IVectorView_IMediaCue *i, IMediaCue *elem, UINT32 *idx, boolean *found )
{
    struct cue_vv *impl = impl_from_cue_vv( i );
    UINT32 k;
    if (idx) *idx = 0;
    if (found) *found = FALSE;
    for (k = 0; k < impl->count; k++)
        if (impl->items[k] == elem) { if (idx) *idx = k; if (found) *found = TRUE; break; }
    return S_OK;
}
static HRESULT WINAPI cuevv_GetMany( IVectorView_IMediaCue *i, UINT32 start, UINT32 cap, IMediaCue **items, UINT32 *actual )
{
    struct cue_vv *impl = impl_from_cue_vv( i );
    UINT32 n = 0;
    while (n < cap && start + n < impl->count) { items[n] = impl->items[start + n]; IMediaCue_AddRef( items[n] ); n++; }
    *actual = n; return S_OK;
}
static const struct IVectorView_IMediaCueVtbl cue_vv_vtbl =
{
    cuevv_QI, cuevv_AddRef, cuevv_Release, cuevv_GetIids, cuevv_GetName, cuevv_GetTrust,
    cuevv_GetAt, cuevv_Size, cuevv_IndexOf, cuevv_GetMany,
};

DEFINE_IINSPECTABLE_( cue_iterable, IIterable_IMediaCue, struct cue_vv, impl_from_cue_iterable, IIterable_iface, &impl->IVectorView_iface )
static HRESULT WINAPI cue_iterable_First( IIterable_IMediaCue *i, IIterator_IMediaCue **first )
{
    struct cue_vv *impl = impl_from_cue_iterable( i );
    struct cue_iter *it;
    UINT32 k;
    if (!first) return E_INVALIDARG;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &cue_iter_vtbl; it->ref = 1;
    if (impl->count)
    {
        if (!(it->items = calloc( impl->count, sizeof(*it->items) ))) { free( it ); return E_OUTOFMEMORY; }
        for (k = 0; k < impl->count; k++) { it->items[k] = impl->items[k]; IMediaCue_AddRef( it->items[k] ); }
        it->count = impl->count;
    }
    *first = &it->IIterator_iface; return S_OK;
}
static const struct IIterable_IMediaCueVtbl cue_iterable_vtbl =
{
    cue_iterable_QueryInterface, cue_iterable_AddRef, cue_iterable_Release,
    cue_iterable_GetIids, cue_iterable_GetRuntimeClassName, cue_iterable_GetTrustLevel,
    cue_iterable_First,
};

struct timed_metadata_track
{
    ITimedMetadataTrack ITimedMetadataTrack_iface;
    IMediaTrack IMediaTrack_iface;
    ITimedMetadataTrack2 ITimedMetadataTrack2_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    HSTRING id;
    HSTRING language;
    HSTRING label;
    TimedMetadataKind kind;
    IMediaCue **cues;
    UINT32 cue_count;
    UINT32 cue_cap;
    INT64 next_token;
};

static inline struct timed_metadata_track *impl_from_tmt( ITimedMetadataTrack *i ) { return CONTAINING_RECORD( i, struct timed_metadata_track, ITimedMetadataTrack_iface ); }
static HRESULT WINAPI tmt_QI( ITimedMetadataTrack *i, REFIID iid, void **out )
{
    struct timed_metadata_track *impl = impl_from_tmt( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedMetadataTrack ))
    { *out = &impl->ITimedMetadataTrack_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaTrack ))
    { *out = &impl->IMediaTrack_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ITimedMetadataTrack2 ))
    { *out = &impl->ITimedMetadataTrack2_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI tmt_AddRef( ITimedMetadataTrack *i ) { return InterlockedIncrement( &impl_from_tmt( i )->ref ); }
static ULONG WINAPI tmt_Release( ITimedMetadataTrack *i )
{
    struct timed_metadata_track *impl = impl_from_tmt( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        WindowsDeleteString( impl->id );
        WindowsDeleteString( impl->language );
        WindowsDeleteString( impl->label );
        for (k = 0; k < impl->cue_count; k++) if (impl->cues[k]) IMediaCue_Release( impl->cues[k] );
        free( impl->cues );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tmt_GetIids( ITimedMetadataTrack *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedMetadataTrack; arr[1] = IID_IMediaTrack; arr[2] = IID_ITimedMetadataTrack2;
    *c = 3; *id = arr; return S_OK;
}
static HRESULT WINAPI tmt_GetName( ITimedMetadataTrack *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedMetadataTrack,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedMetadataTrack ), n );
}
static HRESULT WINAPI tmt_GetTrust_real( ITimedMetadataTrack *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI tmt_add_CueEntered( ITimedMetadataTrack *i, ITypedEventHandler_TimedMetadataTrack_MediaCueEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_tmt( i )->next_token ); return S_OK;
}
static HRESULT WINAPI tmt_remove_CueEntered( ITimedMetadataTrack *i, EventRegistrationToken tok ) { return S_OK; }
static HRESULT WINAPI tmt_add_CueExited( ITimedMetadataTrack *i, ITypedEventHandler_TimedMetadataTrack_MediaCueEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_tmt( i )->next_token ); return S_OK;
}
static HRESULT WINAPI tmt_remove_CueExited( ITimedMetadataTrack *i, EventRegistrationToken tok ) { return S_OK; }
static HRESULT WINAPI tmt_add_TrackFailed( ITimedMetadataTrack *i, ITypedEventHandler_TimedMetadataTrack_IInspectable *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_tmt( i )->next_token ); return S_OK;
}
static HRESULT WINAPI tmt_remove_TrackFailed( ITimedMetadataTrack *i, EventRegistrationToken tok ) { return S_OK; }

static HRESULT cue_vv_create( IMediaCue **src, UINT32 count, IVectorView_IMediaCue **out )
{
    struct cue_vv *vv;
    UINT32 k;
    if (!(vv = calloc( 1, sizeof(*vv) ))) return E_OUTOFMEMORY;
    vv->IVectorView_iface.lpVtbl = &cue_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &cue_iterable_vtbl;
    vv->ref = 1;
    if (count)
    {
        if (!(vv->items = calloc( count, sizeof(*vv->items) ))) { free( vv ); return E_OUTOFMEMORY; }
        for (k = 0; k < count; k++) { vv->items[k] = src[k]; IMediaCue_AddRef( vv->items[k] ); }
        vv->count = count;
    }
    *out = &vv->IVectorView_iface;
    return S_OK;
}

static HRESULT WINAPI tmt_get_Cues( ITimedMetadataTrack *i, IVectorView_IMediaCue **val )
{
    struct timed_metadata_track *impl = impl_from_tmt( i );
    HRESULT hr;
    if (!val) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    hr = cue_vv_create( impl->cues, impl->cue_count, val );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI tmt_get_ActiveCues( ITimedMetadataTrack *i, IVectorView_IMediaCue **val )
{
    if (!val) return E_INVALIDARG;
    return cue_vv_create( NULL, 0, val );
}

static HRESULT WINAPI tmt_get_TimedMetadataKind( ITimedMetadataTrack *i, TimedMetadataKind *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_tmt( i )->kind; return S_OK;
}

static HRESULT WINAPI tmt_get_DispatchType( ITimedMetadataTrack *i, HSTRING *val )
{
    if (!val) return E_INVALIDARG;
    *val = NULL; return S_OK;
}

static HRESULT WINAPI tmt_AddCue( ITimedMetadataTrack *i, IMediaCue *cue )
{
    struct timed_metadata_track *impl = impl_from_tmt( i );
    if (!cue) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    if (impl->cue_count == impl->cue_cap)
    {
        UINT32 ncap = impl->cue_cap ? impl->cue_cap * 2 : 4;
        IMediaCue **narr = realloc( impl->cues, ncap * sizeof(*narr) );
        if (!narr) { LeaveCriticalSection( &impl->cs ); return E_OUTOFMEMORY; }
        impl->cues = narr; impl->cue_cap = ncap;
    }
    IMediaCue_AddRef( cue );
    impl->cues[impl->cue_count++] = cue;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI tmt_RemoveCue( ITimedMetadataTrack *i, IMediaCue *cue )
{
    struct timed_metadata_track *impl = impl_from_tmt( i );
    UINT32 k;
    if (!cue) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    for (k = 0; k < impl->cue_count; k++)
    {
        if (impl->cues[k] == cue)
        {
            IMediaCue_Release( impl->cues[k] );
            memmove( &impl->cues[k], &impl->cues[k + 1], (impl->cue_count - k - 1) * sizeof(*impl->cues) );
            impl->cue_count--;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const struct ITimedMetadataTrackVtbl tmt_vtbl =
{
    tmt_QI, tmt_AddRef, tmt_Release, tmt_GetIids, tmt_GetName, tmt_GetTrust_real,
    tmt_add_CueEntered, tmt_remove_CueEntered, tmt_add_CueExited, tmt_remove_CueExited,
    tmt_add_TrackFailed, tmt_remove_TrackFailed, tmt_get_Cues, tmt_get_ActiveCues,
    tmt_get_TimedMetadataKind, tmt_get_DispatchType, tmt_AddCue, tmt_RemoveCue,
};

DEFINE_IINSPECTABLE( tmt_track, IMediaTrack, struct timed_metadata_track, ITimedMetadataTrack_iface )
static HRESULT WINAPI tmt_track_get_Id( IMediaTrack *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IMediaTrack( i )->id, v ); }
static HRESULT WINAPI tmt_track_get_Language( IMediaTrack *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IMediaTrack( i )->language, v ); }
static HRESULT WINAPI tmt_track_get_TrackKind( IMediaTrack *i, MediaTrackKind *v ) { *v = MediaTrackKind_TimedMetadata; return S_OK; }
static HRESULT WINAPI tmt_track_put_Label( IMediaTrack *i, HSTRING v ) { return hstr_replace( &impl_from_IMediaTrack( i )->label, v ); }
static HRESULT WINAPI tmt_track_get_Label( IMediaTrack *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IMediaTrack( i )->label, v ); }
static const struct IMediaTrackVtbl tmt_track_vtbl =
{
    tmt_track_QueryInterface, tmt_track_AddRef, tmt_track_Release,
    tmt_track_GetIids, tmt_track_GetRuntimeClassName, tmt_track_GetTrustLevel,
    tmt_track_get_Id, tmt_track_get_Language, tmt_track_get_TrackKind, tmt_track_put_Label, tmt_track_get_Label,
};

DEFINE_IINSPECTABLE( tmt2, ITimedMetadataTrack2, struct timed_metadata_track, ITimedMetadataTrack_iface )
static HRESULT WINAPI tmt2_get_PlaybackItem( ITimedMetadataTrack2 *i, IInspectable **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI tmt2_get_Name( ITimedMetadataTrack2 *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_ITimedMetadataTrack2( i )->id, v ); }
static const struct ITimedMetadataTrack2Vtbl tmt2_vtbl =
{
    tmt2_QueryInterface, tmt2_AddRef, tmt2_Release, tmt2_GetIids, tmt2_GetRuntimeClassName, tmt2_GetTrustLevel,
    tmt2_get_PlaybackItem, tmt2_get_Name,
};

/* ============================================================================
 * TimedTextSource
 * ============================================================================ */

struct tt_source
{
    ITimedTextSource ITimedTextSource_iface;
    LONG ref;
    IUriRuntimeClass *uri;
    IRandomAccessStream *stream;
    HSTRING language;
    INT64 next_token;
};

static inline struct tt_source *impl_from_ttsrc( ITimedTextSource *i ) { return CONTAINING_RECORD( i, struct tt_source, ITimedTextSource_iface ); }
static HRESULT WINAPI ttsrc_QI( ITimedTextSource *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITimedTextSource ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI ttsrc_AddRef( ITimedTextSource *i ) { return InterlockedIncrement( &impl_from_ttsrc( i )->ref ); }
static ULONG WINAPI ttsrc_Release( ITimedTextSource *i )
{
    struct tt_source *impl = impl_from_ttsrc( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->uri) IUriRuntimeClass_Release( impl->uri );
        if (impl->stream) IRandomAccessStream_Release( impl->stream );
        WindowsDeleteString( impl->language );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI ttsrc_GetIids( ITimedTextSource *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITimedTextSource; *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI ttsrc_GetName( ITimedTextSource *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextSource,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextSource ), n );
}
static HRESULT WINAPI ttsrc_GetTrust( ITimedTextSource *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ttsrc_add_Resolved( ITimedTextSource *i, ITypedEventHandler_TimedTextSource_TimedTextSourceResolveResultEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_ttsrc( i )->next_token ); return S_OK;
}
static HRESULT WINAPI ttsrc_remove_Resolved( ITimedTextSource *i, EventRegistrationToken tok ) { return S_OK; }
static const struct ITimedTextSourceVtbl ttsrc_vtbl =
{
    ttsrc_QI, ttsrc_AddRef, ttsrc_Release, ttsrc_GetIids, ttsrc_GetName, ttsrc_GetTrust,
    ttsrc_add_Resolved, ttsrc_remove_Resolved,
};

static HRESULT ttsrc_create( IUriRuntimeClass *uri, IRandomAccessStream *stream, HSTRING lang, ITimedTextSource **out )
{
    struct tt_source *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITimedTextSource_iface.lpVtbl = &ttsrc_vtbl;
    impl->ref = 1;
    impl->uri = uri; if (uri) IUriRuntimeClass_AddRef( uri );
    impl->stream = stream; if (stream) IRandomAccessStream_AddRef( stream );
    if (lang) WindowsDuplicateString( lang, &impl->language );
    *out = &impl->ITimedTextSource_iface;
    return S_OK;
}

/* ============================================================================
 * MediaSource & Completed IAsyncAction
 * ============================================================================ */

struct media_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    IAsyncActionCompletedHandler *handler;
};
static inline struct media_action *impl_from_ma( IAsyncAction *i ) { return CONTAINING_RECORD( i, struct media_action, IAsyncAction_iface ); }
static HRESULT WINAPI ma_QI( IAsyncAction *i, REFIID iid, void **out )
{
    struct media_action *impl = impl_from_ma( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncAction ))
    { *out = &impl->IAsyncAction_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    { *out = &impl->IAsyncInfo_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI ma_AddRef( IAsyncAction *i ) { return InterlockedIncrement( &impl_from_ma( i )->ref ); }
static ULONG WINAPI ma_Release( IAsyncAction *i )
{
    struct media_action *impl = impl_from_ma( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler ); free( impl ); }
    return ref;
}
static HRESULT WINAPI ma_GetIids( IAsyncAction *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ma_GetName( IAsyncAction *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI ma_GetTrust( IAsyncAction *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ma_put_Completed( IAsyncAction *i, IAsyncActionCompletedHandler *h )
{
    struct media_action *impl = impl_from_ma( i );
    if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
    impl->handler = h;
    if (h) { IAsyncActionCompletedHandler_AddRef( h ); IAsyncActionCompletedHandler_Invoke( h, i, Completed ); }
    return S_OK;
}
static HRESULT WINAPI ma_get_Completed( IAsyncAction *i, IAsyncActionCompletedHandler **h )
{
    struct media_action *impl = impl_from_ma( i );
    if (!h) return E_INVALIDARG;
    *h = impl->handler; if (*h) IAsyncActionCompletedHandler_AddRef( *h ); return S_OK;
}
static HRESULT WINAPI ma_GetResults( IAsyncAction *i ) { return S_OK; }
static const struct IAsyncActionVtbl ma_vtbl = { ma_QI, ma_AddRef, ma_Release, ma_GetIids, ma_GetName, ma_GetTrust, ma_put_Completed, ma_get_Completed, ma_GetResults };

DEFINE_IINSPECTABLE_( ma_info, IAsyncInfo, struct media_action, impl_from_ma_info, IAsyncInfo_iface, &impl->IAsyncAction_iface )
static HRESULT WINAPI ma_info_Id( IAsyncInfo *i, UINT32 *id ) { *id = impl_from_ma_info( i )->id; return S_OK; }
static HRESULT WINAPI ma_info_Status( IAsyncInfo *i, AsyncStatus *s ) { *s = Completed; return S_OK; }
static HRESULT WINAPI ma_info_ErrorCode( IAsyncInfo *i, HRESULT *hr ) { *hr = S_OK; return S_OK; }
static HRESULT WINAPI ma_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI ma_info_Close( IAsyncInfo *i ) { return S_OK; }
static const struct IAsyncInfoVtbl ma_info_vtbl =
{
    ma_info_QueryInterface, ma_info_AddRef, ma_info_Release, ma_info_GetIids, ma_info_GetRuntimeClassName, ma_info_GetTrustLevel,
    ma_info_Id, ma_info_Status, ma_info_ErrorCode, ma_info_Cancel, ma_info_Close,
};

struct media_source
{
    IMediaSource2 IMediaSource2_iface;
    IMediaSource3 IMediaSource3_iface;
    IMediaSource4 IMediaSource4_iface;
    IMediaSource5 IMediaSource5_iface;
    IClosable IClosable_iface;
    IInspectable IMediaPlaybackSource_iface;
    LONG ref;
    MediaSourceState state;
    boolean is_open;
    IUriRuntimeClass *uri;
    IInspectable *adaptive_src;
    IInspectable *stream_src;
    IInspectable *mse_src;
    IInspectable *download_op;
    IPropertySet *custom_props;
    IObservableVector_TimedTextSource *tt_sources;
    IObservableVector_TimedMetadataTrack *tm_tracks;
    INT64 next_token;
};

static inline struct media_source *impl_from_ms( IMediaSource2 *i ) { return CONTAINING_RECORD( i, struct media_source, IMediaSource2_iface ); }
static HRESULT WINAPI ms_QI( IMediaSource2 *i, REFIID iid, void **out )
{
    struct media_source *impl = impl_from_ms( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IMediaSource2 ))
    { *out = &impl->IMediaSource2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaSource3 )) { *out = &impl->IMediaSource3_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaSource4 )) { *out = &impl->IMediaSource4_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaSource5 )) { *out = &impl->IMediaSource5_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IClosable )) { *out = &impl->IClosable_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaPlaybackSource_local )) { *out = &impl->IMediaPlaybackSource_iface; IInspectable_AddRef( *out ); return S_OK; }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}
static ULONG WINAPI ms_AddRef( IMediaSource2 *i ) { return InterlockedIncrement( &impl_from_ms( i )->ref ); }
static ULONG WINAPI ms_Release( IMediaSource2 *i )
{
    struct media_source *impl = impl_from_ms( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->uri) IUriRuntimeClass_Release( impl->uri );
        if (impl->adaptive_src) IInspectable_Release( impl->adaptive_src );
        if (impl->stream_src) IInspectable_Release( impl->stream_src );
        if (impl->mse_src) IInspectable_Release( impl->mse_src );
        if (impl->download_op) IInspectable_Release( impl->download_op );
        if (impl->custom_props) IPropertySet_Release( impl->custom_props );
        if (impl->tt_sources) IObservableVector_TimedTextSource_Release( impl->tt_sources );
        if (impl->tm_tracks) IObservableVector_TimedMetadataTrack_Release( impl->tm_tracks );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI ms_GetIids( IMediaSource2 *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 6 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IMediaSource2; arr[1] = IID_IClosable; arr[2] = IID_IMediaPlaybackSource_local;
    arr[3] = IID_IMediaSource3; arr[4] = IID_IMediaSource4; arr[5] = IID_IMediaSource5;
    *c = 6; *id = arr; return S_OK;
}
static HRESULT WINAPI ms_GetName( IMediaSource2 *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_MediaSource,
                                wcslen( RuntimeClass_Windows_Media_Core_MediaSource ), n );
}
static HRESULT WINAPI ms_GetTrust( IMediaSource2 *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI ms_add_OpenOperationCompleted( IMediaSource2 *i,
    ITypedEventHandler_MediaSource_MediaSourceOpenOperationCompletedEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_ms( i )->next_token ); return S_OK;
}
static HRESULT WINAPI ms_remove_OpenOperationCompleted( IMediaSource2 *i, EventRegistrationToken tok ) { return S_OK; }

static HRESULT WINAPI ms_get_CustomProperties( IMediaSource2 *i, IPropertySet **val )
{
    struct media_source *impl = impl_from_ms( i );
    if (!val) return E_INVALIDARG;
    if (!impl->custom_props)
    {
        HSTRING cls = NULL;
        IInspectable *inst = NULL;
        if (SUCCEEDED(WindowsCreateString( L"Windows.Foundation.Collections.ValueSet", 39, &cls )))
        {
            if (SUCCEEDED(RoActivateInstance( cls, &inst )) && inst)
            {
                IInspectable_QueryInterface( inst, &IID_IPropertySet, (void **)&impl->custom_props );
                IInspectable_Release( inst );
            }
            WindowsDeleteString( cls );
        }
    }
    *val = impl->custom_props;
    if (*val) IPropertySet_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI ms_get_Duration( IMediaSource2 *i, IReference_TimeSpan **val )
{
    if (!val) return E_INVALIDARG;
    *val = NULL;
    return S_OK;
}

static HRESULT WINAPI ms_get_IsOpen( IMediaSource2 *i, boolean *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_ms( i )->is_open;
    return S_OK;
}

static HRESULT WINAPI ms_get_ExternalTimedTextSources( IMediaSource2 *i, IObservableVector_TimedTextSource **val )
{
    struct media_source *impl = impl_from_ms( i );
    if (!val) return E_INVALIDARG;
    *val = impl->tt_sources;
    IObservableVector_TimedTextSource_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI ms_get_ExternalTimedMetadataTracks( IMediaSource2 *i, IObservableVector_TimedMetadataTrack **val )
{
    struct media_source *impl = impl_from_ms( i );
    if (!val) return E_INVALIDARG;
    *val = impl->tm_tracks;
    IObservableVector_TimedMetadataTrack_AddRef( *val );
    return S_OK;
}

static const struct IMediaSource2Vtbl ms2_vtbl =
{
    ms_QI, ms_AddRef, ms_Release, ms_GetIids, ms_GetName, ms_GetTrust,
    ms_add_OpenOperationCompleted, ms_remove_OpenOperationCompleted,
    ms_get_CustomProperties, ms_get_Duration, ms_get_IsOpen,
    ms_get_ExternalTimedTextSources, ms_get_ExternalTimedMetadataTracks,
};

DEFINE_IINSPECTABLE( ms3, IMediaSource3, struct media_source, IMediaSource2_iface )
static HRESULT WINAPI ms3_add_StateChanged( IMediaSource3 *i, ITypedEventHandler_MediaSource_MediaSourceStateChangedEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_IMediaSource3( i )->next_token ); return S_OK;
}
static HRESULT WINAPI ms3_remove_StateChanged( IMediaSource3 *i, EventRegistrationToken tok ) { return S_OK; }
static HRESULT WINAPI ms3_get_State( IMediaSource3 *i, MediaSourceState *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_IMediaSource3( i )->state; return S_OK;
}
static HRESULT WINAPI ms3_Reset( IMediaSource3 *i )
{
    struct media_source *impl = impl_from_IMediaSource3( i );
    impl->state = MediaSourceState_Initial;
    impl->is_open = FALSE;
    return S_OK;
}
static const struct IMediaSource3Vtbl ms3_vtbl =
{
    ms3_QueryInterface, ms3_AddRef, ms3_Release, ms3_GetIids, ms3_GetRuntimeClassName, ms3_GetTrustLevel,
    ms3_add_StateChanged, ms3_remove_StateChanged, ms3_get_State, ms3_Reset,
};

DEFINE_IINSPECTABLE( ms4, IMediaSource4, struct media_source, IMediaSource2_iface )
static HRESULT WINAPI ms4_get_AdaptiveMediaSource( IMediaSource4 *i, IInspectable **v )
{
    struct media_source *impl = impl_from_IMediaSource4( i );
    if (!v) return E_INVALIDARG;
    *v = impl->adaptive_src; if (*v) IInspectable_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI ms4_get_MediaStreamSource( IMediaSource4 *i, IInspectable **v )
{
    struct media_source *impl = impl_from_IMediaSource4( i );
    if (!v) return E_INVALIDARG;
    *v = impl->stream_src; if (*v) IInspectable_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI ms4_get_MseStreamSource( IMediaSource4 *i, IInspectable **v )
{
    struct media_source *impl = impl_from_IMediaSource4( i );
    if (!v) return E_INVALIDARG;
    *v = impl->mse_src; if (*v) IInspectable_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI ms4_get_Uri( IMediaSource4 *i, IUriRuntimeClass **v )
{
    struct media_source *impl = impl_from_IMediaSource4( i );
    if (!v) return E_INVALIDARG;
    *v = impl->uri; if (*v) IUriRuntimeClass_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI ms4_OpenAsync( IMediaSource4 *i, IAsyncAction **op )
{
    struct media_source *impl = impl_from_IMediaSource4( i );
    struct media_action *act;
    if (!op) return E_INVALIDARG;
    impl->state = MediaSourceState_Opened;
    impl->is_open = TRUE;
    if (!(act = calloc( 1, sizeof(*act) ))) return E_OUTOFMEMORY;
    act->IAsyncAction_iface.lpVtbl = &ma_vtbl;
    act->IAsyncInfo_iface.lpVtbl = &ma_info_vtbl;
    act->ref = 1;
    act->id = (UINT32)InterlockedIncrement( &g_media_async_id );
    *op = &act->IAsyncAction_iface;
    return S_OK;
}
static const struct IMediaSource4Vtbl ms4_vtbl =
{
    ms4_QueryInterface, ms4_AddRef, ms4_Release, ms4_GetIids, ms4_GetRuntimeClassName, ms4_GetTrustLevel,
    ms4_get_AdaptiveMediaSource, ms4_get_MediaStreamSource, ms4_get_MseStreamSource, ms4_get_Uri, ms4_OpenAsync,
};

DEFINE_IINSPECTABLE( ms5, IMediaSource5, struct media_source, IMediaSource2_iface )
static HRESULT WINAPI ms5_get_DownloadOperation( IMediaSource5 *i, IInspectable **v )
{
    struct media_source *impl = impl_from_IMediaSource5( i );
    if (!v) return E_INVALIDARG;
    *v = impl->download_op; if (*v) IInspectable_AddRef( *v ); return S_OK;
}
static const struct IMediaSource5Vtbl ms5_vtbl =
{
    ms5_QueryInterface, ms5_AddRef, ms5_Release, ms5_GetIids, ms5_GetRuntimeClassName, ms5_GetTrustLevel,
    ms5_get_DownloadOperation,
};

DEFINE_IINSPECTABLE( ms_closable, IClosable, struct media_source, IMediaSource2_iface )
static HRESULT WINAPI ms_closable_Close( IClosable *i )
{
    struct media_source *impl = impl_from_IClosable( i );
    impl->state = MediaSourceState_Closed;
    impl->is_open = FALSE;
    return S_OK;
}
static const struct IClosableVtbl ms_closable_vtbl =
{
    ms_closable_QueryInterface, ms_closable_AddRef, ms_closable_Release,
    ms_closable_GetIids, ms_closable_GetRuntimeClassName, ms_closable_GetTrustLevel,
    ms_closable_Close,
};

DEFINE_IINSPECTABLE_( ms_playback, IInspectable, struct media_source, impl_from_ms_playback, IMediaPlaybackSource_iface, &impl->IMediaSource2_iface )
static const struct IInspectableVtbl ms_playback_vtbl =
{
    ms_playback_QueryInterface, ms_playback_AddRef, ms_playback_Release,
    ms_playback_GetIids, ms_playback_GetRuntimeClassName, ms_playback_GetTrustLevel,
};

static HRESULT media_source_create( IUriRuntimeClass *uri, IInspectable *adaptive, IInspectable *stream_src,
                                    IInspectable *mse_src, IInspectable *dl_op, IMediaSource2 **out )
{
    struct media_source *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMediaSource2_iface.lpVtbl = &ms2_vtbl;
    impl->IMediaSource3_iface.lpVtbl = &ms3_vtbl;
    impl->IMediaSource4_iface.lpVtbl = &ms4_vtbl;
    impl->IMediaSource5_iface.lpVtbl = &ms5_vtbl;
    impl->IClosable_iface.lpVtbl = &ms_closable_vtbl;
    impl->IMediaPlaybackSource_iface.lpVtbl = &ms_playback_vtbl;
    impl->ref = 1;
    impl->state = MediaSourceState_Initial;

    if (FAILED(hr = ttsrc_obs_create( &impl->tt_sources )) ||
        FAILED(hr = tmtrack_obs_create( &impl->tm_tracks )))
    {
        IMediaSource2_Release( &impl->IMediaSource2_iface );
        return hr;
    }

    impl->uri = uri; if (uri) IUriRuntimeClass_AddRef( uri );
    impl->adaptive_src = adaptive; if (adaptive) IInspectable_AddRef( adaptive );
    impl->stream_src = stream_src; if (stream_src) IInspectable_AddRef( stream_src );
    impl->mse_src = mse_src; if (mse_src) IInspectable_AddRef( mse_src );
    impl->download_op = dl_op; if (dl_op) IInspectable_AddRef( dl_op );

    *out = &impl->IMediaSource2_iface;
    return S_OK;
}

/* ============================================================================
 * Factories for all 8 Windows.Media.Core classes
 * ============================================================================ */

/* MediaSource Statics 1..4 */
struct ms_statics
{
    IActivationFactory IActivationFactory_iface;
    IMediaSourceStatics IStatics_iface;
    IMediaSourceStatics2 IStatics2_iface;
    IMediaSourceStatics3 IStatics3_iface;
    IMediaSourceStatics4 IStatics4_iface;
    LONG ref;
};
static inline struct ms_statics *impl_from_msf( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ms_statics, IActivationFactory_iface ); }
static HRESULT WINAPI msf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    struct ms_statics *impl = impl_from_msf( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaSourceStatics )) { *out = &impl->IStatics_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaSourceStatics2 )) { *out = &impl->IStatics2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaSourceStatics3 )) { *out = &impl->IStatics3_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMediaSourceStatics4 )) { *out = &impl->IStatics4_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI msf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_msf( i )->ref ); }
static ULONG WINAPI msf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_msf( i )->ref ); }
static HRESULT WINAPI msf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 5 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory; arr[1] = IID_IMediaSourceStatics; arr[2] = IID_IMediaSourceStatics2;
    arr[3] = IID_IMediaSourceStatics3; arr[4] = IID_IMediaSourceStatics4;
    *c = 5; *id = arr; return S_OK;
}
static HRESULT WINAPI msf_GetName( IActivationFactory *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_MediaSource,
                                wcslen( RuntimeClass_Windows_Media_Core_MediaSource ), n );
}
static HRESULT WINAPI msf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI msf_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const struct IActivationFactoryVtbl msf_vtbl = { msf_QI, msf_AddRef, msf_Release, msf_GetIids, msf_GetName, msf_GetTrust, msf_Activate };

DEFINE_IINSPECTABLE_( mss1, IMediaSourceStatics, struct ms_statics, impl_from_mss1, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI mss1_CreateFromAdaptive( IMediaSourceStatics *i, IInspectable *s, IMediaSource2 **r ) { return media_source_create( NULL, s, NULL, NULL, NULL, r ); }
static HRESULT WINAPI mss1_CreateFromStreamSrc( IMediaSourceStatics *i, IInspectable *s, IMediaSource2 **r ) { return media_source_create( NULL, NULL, s, NULL, NULL, r ); }
static HRESULT WINAPI mss1_CreateFromMse( IMediaSourceStatics *i, IInspectable *s, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, s, NULL, r ); }
static HRESULT WINAPI mss1_CreateFromIMediaSource( IMediaSourceStatics *i, IMediaSource *s, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, NULL, NULL, r ); }
static HRESULT WINAPI mss1_CreateFromStorageFile( IMediaSourceStatics *i, IStorageFile *f, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, NULL, NULL, r ); }
static HRESULT WINAPI mss1_CreateFromStream( IMediaSourceStatics *i, IRandomAccessStream *s, HSTRING ct, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, NULL, NULL, r ); }
static HRESULT WINAPI mss1_CreateFromStreamRef( IMediaSourceStatics *i, IRandomAccessStreamReference *s, HSTRING ct, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, NULL, NULL, r ); }
static HRESULT WINAPI mss1_CreateFromUri( IMediaSourceStatics *i, IUriRuntimeClass *u, IMediaSource2 **r ) { return media_source_create( u, NULL, NULL, NULL, NULL, r ); }
static const struct IMediaSourceStaticsVtbl mss1_vtbl =
{
    mss1_QueryInterface, mss1_AddRef, mss1_Release, mss1_GetIids, mss1_GetRuntimeClassName, mss1_GetTrustLevel,
    mss1_CreateFromAdaptive, mss1_CreateFromStreamSrc, mss1_CreateFromMse, mss1_CreateFromIMediaSource,
    mss1_CreateFromStorageFile, mss1_CreateFromStream, mss1_CreateFromStreamRef, mss1_CreateFromUri,
};

DEFINE_IINSPECTABLE_( mss2, IMediaSourceStatics2, struct ms_statics, impl_from_mss2, IStatics2_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI mss2_CreateFromBinder( IMediaSourceStatics2 *i, IInspectable *b, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, NULL, NULL, r ); }
static const struct IMediaSourceStatics2Vtbl mss2_vtbl =
{
    mss2_QueryInterface, mss2_AddRef, mss2_Release, mss2_GetIids, mss2_GetRuntimeClassName, mss2_GetTrustLevel,
    mss2_CreateFromBinder,
};

DEFINE_IINSPECTABLE_( mss3, IMediaSourceStatics3, struct ms_statics, impl_from_mss3, IStatics3_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI mss3_CreateFromFrameSrc( IMediaSourceStatics3 *i, IInspectable *f, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, NULL, NULL, r ); }
static const struct IMediaSourceStatics3Vtbl mss3_vtbl =
{
    mss3_QueryInterface, mss3_AddRef, mss3_Release, mss3_GetIids, mss3_GetRuntimeClassName, mss3_GetTrustLevel,
    mss3_CreateFromFrameSrc,
};

DEFINE_IINSPECTABLE_( mss4, IMediaSourceStatics4, struct ms_statics, impl_from_mss4, IStatics4_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI mss4_CreateFromDownload( IMediaSourceStatics4 *i, IInspectable *d, IMediaSource2 **r ) { return media_source_create( NULL, NULL, NULL, NULL, d, r ); }
static const struct IMediaSourceStatics4Vtbl mss4_vtbl =
{
    mss4_QueryInterface, mss4_AddRef, mss4_Release, mss4_GetIids, mss4_GetRuntimeClassName, mss4_GetTrustLevel,
    mss4_CreateFromDownload,
};

static struct ms_statics ms_statics_impl = { {&msf_vtbl}, {&mss1_vtbl}, {&mss2_vtbl}, {&mss3_vtbl}, {&mss4_vtbl}, 1 };

/* TimedTextSource Statics 1..2 */
struct ttsrc_statics
{
    IActivationFactory IActivationFactory_iface;
    ITimedTextSourceStatics IStatics_iface;
    ITimedTextSourceStatics2 IStatics2_iface;
    LONG ref;
};
static inline struct ttsrc_statics *impl_from_ttsf( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ttsrc_statics, IActivationFactory_iface ); }
static HRESULT WINAPI ttsf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    struct ttsrc_statics *impl = impl_from_ttsf( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ITimedTextSourceStatics )) { *out = &impl->IStatics_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ITimedTextSourceStatics2 )) { *out = &impl->IStatics2_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI ttsf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_ttsf( i )->ref ); }
static ULONG WINAPI ttsf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_ttsf( i )->ref ); }
static HRESULT WINAPI ttsf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory; arr[1] = IID_ITimedTextSourceStatics; arr[2] = IID_ITimedTextSourceStatics2;
    *c = 3; *id = arr; return S_OK;
}
static HRESULT WINAPI ttsf_GetName( IActivationFactory *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextSource,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedTextSource ), n );
}
static HRESULT WINAPI ttsf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ttsf_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const struct IActivationFactoryVtbl ttsf_vtbl = { ttsf_QI, ttsf_AddRef, ttsf_Release, ttsf_GetIids, ttsf_GetName, ttsf_GetTrust, ttsf_Activate };

DEFINE_IINSPECTABLE_( ttss1, ITimedTextSourceStatics, struct ttsrc_statics, impl_from_ttss1, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI ttss1_CreateFromStream( ITimedTextSourceStatics *i, IRandomAccessStream *s, ITimedTextSource **v ) { return ttsrc_create( NULL, s, NULL, v ); }
static HRESULT WINAPI ttss1_CreateFromUri( ITimedTextSourceStatics *i, IUriRuntimeClass *u, ITimedTextSource **v ) { return ttsrc_create( u, NULL, NULL, v ); }
static HRESULT WINAPI ttss1_CreateFromStreamLang( ITimedTextSourceStatics *i, IRandomAccessStream *s, HSTRING l, ITimedTextSource **v ) { return ttsrc_create( NULL, s, l, v ); }
static HRESULT WINAPI ttss1_CreateFromUriLang( ITimedTextSourceStatics *i, IUriRuntimeClass *u, HSTRING l, ITimedTextSource **v ) { return ttsrc_create( u, NULL, l, v ); }
static const struct ITimedTextSourceStaticsVtbl ttss1_vtbl =
{
    ttss1_QueryInterface, ttss1_AddRef, ttss1_Release, ttss1_GetIids, ttss1_GetRuntimeClassName, ttss1_GetTrustLevel,
    ttss1_CreateFromStream, ttss1_CreateFromUri, ttss1_CreateFromStreamLang, ttss1_CreateFromUriLang,
};

DEFINE_IINSPECTABLE_( ttss2, ITimedTextSourceStatics2, struct ttsrc_statics, impl_from_ttss2, IStatics2_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI ttss2_CreateFromStreamIdx( ITimedTextSourceStatics2 *i, IRandomAccessStream *s, IRandomAccessStream *idx, ITimedTextSource **v ) { return ttsrc_create( NULL, s, NULL, v ); }
static HRESULT WINAPI ttss2_CreateFromUriIdx( ITimedTextSourceStatics2 *i, IUriRuntimeClass *u, IUriRuntimeClass *idx, ITimedTextSource **v ) { return ttsrc_create( u, NULL, NULL, v ); }
static HRESULT WINAPI ttss2_CreateFromStreamIdxLang( ITimedTextSourceStatics2 *i, IRandomAccessStream *s, IRandomAccessStream *idx, HSTRING l, ITimedTextSource **v ) { return ttsrc_create( NULL, s, l, v ); }
static HRESULT WINAPI ttss2_CreateFromUriIdxLang( ITimedTextSourceStatics2 *i, IUriRuntimeClass *u, IUriRuntimeClass *idx, HSTRING l, ITimedTextSource **v ) { return ttsrc_create( u, NULL, l, v ); }
static const struct ITimedTextSourceStatics2Vtbl ttss2_vtbl =
{
    ttss2_QueryInterface, ttss2_AddRef, ttss2_Release, ttss2_GetIids, ttss2_GetRuntimeClassName, ttss2_GetTrustLevel,
    ttss2_CreateFromStreamIdx, ttss2_CreateFromUriIdx, ttss2_CreateFromStreamIdxLang, ttss2_CreateFromUriIdxLang,
};

static struct ttsrc_statics ttsrc_statics_impl = { {&ttsf_vtbl}, {&ttss1_vtbl}, {&ttss2_vtbl}, 1 };

/* TimedMetadataTrack Factory */
struct tmt_factory
{
    IActivationFactory IActivationFactory_iface;
    ITimedMetadataTrackFactory IFactory_iface;
    LONG ref;
};
static inline struct tmt_factory *impl_from_tmtf( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tmt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tmtf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    struct tmt_factory *impl = impl_from_tmtf( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ITimedMetadataTrackFactory )) { *out = &impl->IFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI tmtf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_tmtf( i )->ref ); }
static ULONG WINAPI tmtf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_tmtf( i )->ref ); }
static HRESULT WINAPI tmtf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory; arr[1] = IID_ITimedMetadataTrackFactory; *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI tmtf_GetName( IActivationFactory *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedMetadataTrack,
                                wcslen( RuntimeClass_Windows_Media_Core_TimedMetadataTrack ), n );
}
static HRESULT WINAPI tmtf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tmtf_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const struct IActivationFactoryVtbl tmtf_vtbl = { tmtf_QI, tmtf_AddRef, tmtf_Release, tmtf_GetIids, tmtf_GetName, tmtf_GetTrust, tmtf_Activate };

DEFINE_IINSPECTABLE_( tmtfc, ITimedMetadataTrackFactory, struct tmt_factory, impl_from_tmtfc, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI tmtfc_Create( ITimedMetadataTrackFactory *i, HSTRING id, HSTRING lang, TimedMetadataKind kind, ITimedMetadataTrack **val )
{
    struct timed_metadata_track *impl;
    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITimedMetadataTrack_iface.lpVtbl = &tmt_vtbl;
    impl->IMediaTrack_iface.lpVtbl = &tmt_track_vtbl;
    impl->ITimedMetadataTrack2_iface.lpVtbl = &tmt2_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    if (id) WindowsDuplicateString( id, &impl->id );
    if (lang) WindowsDuplicateString( lang, &impl->language );
    impl->kind = kind;
    *val = &impl->ITimedMetadataTrack_iface;
    return S_OK;
}
static const struct ITimedMetadataTrackFactoryVtbl tmtfc_vtbl =
{
    tmtfc_QueryInterface, tmtfc_AddRef, tmtfc_Release, tmtfc_GetIids, tmtfc_GetRuntimeClassName, tmtfc_GetTrustLevel,
    tmtfc_Create,
};

static struct tmt_factory tmt_factory_impl = { {&tmtf_vtbl}, {&tmtfc_vtbl}, 1 };

/* Simple default-activatable factories for TimedTextStyle, TimedTextCue, TimedTextLine, TimedTextRegion, TimedTextSubformat */
struct simple_media_factory
{
    IActivationFactory IActivationFactory_iface;
    const WCHAR *class_name;
    HRESULT (*create_fn)( IInspectable **out );
    LONG ref;
};
static inline struct simple_media_factory *impl_from_smf( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct simple_media_factory, IActivationFactory_iface ); }
static HRESULT WINAPI smf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_media )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = i; IInspectable_AddRef( *out ); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI smf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_smf( i )->ref ); }
static ULONG WINAPI smf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_smf( i )->ref ); }
static HRESULT WINAPI smf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory; *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI smf_GetName( IActivationFactory *i, HSTRING *n )
{
    struct simple_media_factory *impl = impl_from_smf( i );
    return WindowsCreateString( impl->class_name, wcslen( impl->class_name ), n );
}
static HRESULT WINAPI smf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI smf_Activate( IActivationFactory *i, IInspectable **inst )
{
    if (!inst) return E_INVALIDARG;
    *inst = NULL;
    return impl_from_smf( i )->create_fn( inst );
}
static const struct IActivationFactoryVtbl smf_vtbl = { smf_QI, smf_AddRef, smf_Release, smf_GetIids, smf_GetName, smf_GetTrust, smf_Activate };

static HRESULT create_style( IInspectable **out )
{
    ITimedTextStyle *s = NULL;
    HRESULT hr = timed_text_style_create( &s );
    if (SUCCEEDED(hr)) *out = (IInspectable *)s;
    return hr;
}

static HRESULT create_region( IInspectable **out )
{
    struct tt_region *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITimedTextRegion_iface.lpVtbl = &region_vtbl;
    impl->ref = 1;
    impl->position.Unit = TimedTextUnit_Percentage;
    impl->extent.Width = 100.0; impl->extent.Height = 100.0; impl->extent.Unit = TimedTextUnit_Percentage;
    impl->line_height.Unit = TimedTextUnit_Percentage;
    impl->padding.Unit = TimedTextUnit_Percentage;
    *out = (IInspectable *)&impl->ITimedTextRegion_iface;
    return S_OK;
}

static HRESULT create_subformat( IInspectable **out )
{
    struct tt_subformat *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITimedTextSubformat_iface.lpVtbl = &subfmt_vtbl;
    impl->ref = 1;
    *out = (IInspectable *)&impl->ITimedTextSubformat_iface;
    return S_OK;
}

static HRESULT create_line( IInspectable **out )
{
    struct tt_line *impl;
    HRESULT hr;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITimedTextLine_iface.lpVtbl = &line_vtbl;
    impl->ref = 1;
    if (FAILED(hr = ttsub_vec_create( &impl->subformats ))) { free( impl ); return hr; }
    *out = (IInspectable *)&impl->ITimedTextLine_iface;
    return S_OK;
}

static HRESULT create_cue( IInspectable **out )
{
    struct tt_cue *impl;
    HRESULT hr;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITimedTextCue_iface.lpVtbl = &cue_vtbl;
    impl->IMediaCue_iface.lpVtbl = &mcue_vtbl;
    impl->ref = 1;
    if (FAILED(hr = ttline_vec_create( &impl->lines ))) { free( impl ); return hr; }
    *out = (IInspectable *)&impl->ITimedTextCue_iface;
    return S_OK;
}

static struct simple_media_factory ttstyle_factory_impl = { {&smf_vtbl}, RuntimeClass_Windows_Media_Core_TimedTextStyle, create_style, 1 };
static struct simple_media_factory ttcue_factory_impl = { {&smf_vtbl}, RuntimeClass_Windows_Media_Core_TimedTextCue, create_cue, 1 };
static struct simple_media_factory ttline_factory_impl = { {&smf_vtbl}, RuntimeClass_Windows_Media_Core_TimedTextLine, create_line, 1 };
static struct simple_media_factory ttregion_factory_impl = { {&smf_vtbl}, RuntimeClass_Windows_Media_Core_TimedTextRegion, create_region, 1 };
static struct simple_media_factory ttsubfmt_factory_impl = { {&smf_vtbl}, RuntimeClass_Windows_Media_Core_TimedTextSubformat, create_subformat, 1 };

IActivationFactory *media_source_factory = &ms_statics_impl.IActivationFactory_iface;
IActivationFactory *timed_text_source_factory = &ttsrc_statics_impl.IActivationFactory_iface;
IActivationFactory *timed_text_style_factory = &ttstyle_factory_impl.IActivationFactory_iface;
IActivationFactory *timed_metadata_track_factory = &tmt_factory_impl.IActivationFactory_iface;
IActivationFactory *timed_text_cue_factory = &ttcue_factory_impl.IActivationFactory_iface;
IActivationFactory *timed_text_line_factory = &ttline_factory_impl.IActivationFactory_iface;
IActivationFactory *timed_text_region_factory = &ttregion_factory_impl.IActivationFactory_iface;
IActivationFactory *timed_text_subformat_factory = &ttsubfmt_factory_impl.IActivationFactory_iface;
