/* WinRT AccountsSettingsPane Implementation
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

#include "private.h"
#include "winuser.h"
#include "wingdi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(accounts);

#define WM_APP_SHOW_PICKER (WM_APP + 0x41)
#define PICKER_BTN_BASE_ID 1000
#define PICKER_BTN_CANCEL_ID 2000

/* ============================================================================
 * Generic COM-object IVector / IVectorView / IIterable / IIterator helper
 * ============================================================================ */

#define DEFINE_OBJ_VECTOR( pfx, T_iface, T_vec, T_vv, T_iter_if, T_it_if, IID_vec, IID_vv, IID_iter, IID_it ) \
struct pfx##_vector;                                                                                           \
struct pfx##_iterator                                                                                          \
{                                                                                                              \
    T_it_if IIterator_iface;                                                                                   \
    LONG ref;                                                                                                  \
    T_iface **items;                                                                                           \
    UINT32 count;                                                                                              \
    UINT32 index;                                                                                              \
};                                                                                                             \
static inline struct pfx##_iterator *pfx##_iter_from( T_it_if *iface )                                         \
{                                                                                                              \
    return CONTAINING_RECORD( iface, struct pfx##_iterator, IIterator_iface );                                 \
}                                                                                                              \
static HRESULT WINAPI pfx##_it_QI( T_it_if *iface, REFIID iid, void **out )                                    \
{                                                                                                              \
    struct pfx##_iterator *impl = pfx##_iter_from( iface );                                                    \
    if (!out) return E_POINTER;                                                                                \
    *out = NULL;                                                                                               \
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;                                   \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||                          \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_it ))                                  \
    {                                                                                                          \
        *out = &impl->IIterator_iface;                                                                         \
        IInspectable_AddRef( *out );                                                                           \
        return S_OK;                                                                                           \
    }                                                                                                          \
    return E_NOINTERFACE;                                                                                      \
}                                                                                                              \
static ULONG WINAPI pfx##_it_AddRef( T_it_if *iface ) { return InterlockedIncrement( &pfx##_iter_from( iface )->ref ); } \
static ULONG WINAPI pfx##_it_Release( T_it_if *iface )                                                         \
{                                                                                                              \
    struct pfx##_iterator *impl = pfx##_iter_from( iface );                                                    \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                            \
    if (!ref)                                                                                                  \
    {                                                                                                          \
        UINT32 i;                                                                                              \
        for (i = 0; i < impl->count; i++)                                                                      \
            if (impl->items[i]) IUnknown_Release( (IUnknown *)impl->items[i] );                                \
        free( impl->items );                                                                                   \
        free( impl );                                                                                          \
    }                                                                                                          \
    return ref;                                                                                                \
}                                                                                                              \
static HRESULT WINAPI pfx##_it_GetIids( T_it_if *iface, ULONG *c, IID **i ) { *c = 0; *i = NULL; return S_OK; }\
static HRESULT WINAPI pfx##_it_GetName( T_it_if *iface, HSTRING *n ) { *n = NULL; return S_OK; }               \
static HRESULT WINAPI pfx##_it_GetTrust( T_it_if *iface, TrustLevel *t ) { *t = BaseTrust; return S_OK; }      \
static HRESULT WINAPI pfx##_it_Current( T_it_if *iface, T_iface **val )                                        \
{                                                                                                              \
    struct pfx##_iterator *impl = pfx##_iter_from( iface );                                                    \
    if (!val) return E_INVALIDARG;                                                                             \
    if (impl->index >= impl->count) { *val = NULL; return E_BOUNDS; }                                          \
    *val = impl->items[impl->index];                                                                           \
    if (*val) IUnknown_AddRef( (IUnknown *)*val );                                                             \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_it_HasCurrent( T_it_if *iface, boolean *val )                                      \
{                                                                                                              \
    struct pfx##_iterator *impl = pfx##_iter_from( iface );                                                    \
    if (!val) return E_INVALIDARG;                                                                             \
    *val = (impl->index < impl->count) ? TRUE : FALSE;                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_it_MoveNext( T_it_if *iface, boolean *val )                                        \
{                                                                                                              \
    struct pfx##_iterator *impl = pfx##_iter_from( iface );                                                    \
    if (!val) return E_INVALIDARG;                                                                             \
    if (impl->index < impl->count) impl->index++;                                                              \
    *val = (impl->index < impl->count) ? TRUE : FALSE;                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_it_GetMany( T_it_if *iface, UINT32 cap, T_iface **items, UINT32 *actual )          \
{                                                                                                              \
    struct pfx##_iterator *impl = pfx##_iter_from( iface );                                                    \
    UINT32 n = 0;                                                                                              \
    if (!actual) return E_INVALIDARG;                                                                          \
    while (n < cap && impl->index < impl->count)                                                               \
    {                                                                                                          \
        items[n] = impl->items[impl->index++];                                                                 \
        if (items[n]) IUnknown_AddRef( (IUnknown *)items[n] );                                                 \
        n++;                                                                                                   \
    }                                                                                                          \
    *actual = n;                                                                                               \
    return S_OK;                                                                                               \
}                                                                                                              \
static const struct T_it_if##Vtbl pfx##_it_vtbl =                                                              \
{                                                                                                              \
    pfx##_it_QI, pfx##_it_AddRef, pfx##_it_Release, pfx##_it_GetIids, pfx##_it_GetName, pfx##_it_GetTrust,     \
    pfx##_it_Current, pfx##_it_HasCurrent, pfx##_it_MoveNext, pfx##_it_GetMany                                 \
};                                                                                                             \
                                                                                                               \
struct pfx##_vector                                                                                            \
{                                                                                                              \
    T_vec IVector_iface;                                                                                       \
    T_vv IVectorView_iface;                                                                                    \
    T_iter_if IIterable_iface;                                                                                 \
    LONG ref;                                                                                                  \
    CRITICAL_SECTION cs;                                                                                       \
    T_iface **items;                                                                                           \
    UINT32 count;                                                                                              \
    UINT32 capacity;                                                                                           \
};                                                                                                             \
static inline struct pfx##_vector *pfx##_vec_from( T_vec *iface )                                              \
{                                                                                                              \
    return CONTAINING_RECORD( iface, struct pfx##_vector, IVector_iface );                                     \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_QI( T_vec *iface, REFIID iid, void **out )                                     \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    if (!out) return E_POINTER;                                                                                \
    *out = NULL;                                                                                               \
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;                                   \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||                          \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_vec ))                                 \
    {                                                                                                          \
        *out = &impl->IVector_iface;                                                                           \
        IInspectable_AddRef( *out );                                                                           \
        return S_OK;                                                                                           \
    }                                                                                                          \
    if (IsEqualGUID( iid, &IID_iter ))                                                                         \
    {                                                                                                          \
        *out = &impl->IIterable_iface;                                                                         \
        IInspectable_AddRef( *out );                                                                           \
        return S_OK;                                                                                           \
    }                                                                                                          \
    if (IsEqualGUID( iid, &IID_vv ))                                                                           \
    {                                                                                                          \
        *out = &impl->IVectorView_iface;                                                                       \
        IInspectable_AddRef( *out );                                                                           \
        return S_OK;                                                                                           \
    }                                                                                                          \
    return E_NOINTERFACE;                                                                                      \
}                                                                                                              \
static ULONG WINAPI pfx##_vec_AddRef( T_vec *iface ) { return InterlockedIncrement( &pfx##_vec_from( iface )->ref ); } \
static ULONG WINAPI pfx##_vec_Release( T_vec *iface )                                                          \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                            \
    if (!ref)                                                                                                  \
    {                                                                                                          \
        UINT32 i;                                                                                              \
        for (i = 0; i < impl->count; i++)                                                                      \
            if (impl->items[i]) IUnknown_Release( (IUnknown *)impl->items[i] );                                \
        free( impl->items );                                                                                   \
        DeleteCriticalSection( &impl->cs );                                                                    \
        free( impl );                                                                                          \
    }                                                                                                          \
    return ref;                                                                                                \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_GetIids( T_vec *iface, ULONG *c, IID **i )                                     \
{                                                                                                              \
    IID *arr;                                                                                                  \
    if (!c || !i) return E_INVALIDARG;                                                                         \
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;                                     \
    arr[0] = IID_vec;                                                                                          \
    arr[1] = IID_iter;                                                                                         \
    *c = 2;                                                                                                    \
    *i = arr;                                                                                                  \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_GetName( T_vec *iface, HSTRING *n ) { *n = NULL; return S_OK; }                \
static HRESULT WINAPI pfx##_vec_GetTrust( T_vec *iface, TrustLevel *t ) { *t = BaseTrust; return S_OK; }       \
static HRESULT WINAPI pfx##_vec_GetAt( T_vec *iface, UINT32 index, T_iface **val )                             \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    if (!val) return E_INVALIDARG;                                                                             \
    EnterCriticalSection( &impl->cs );                                                                         \
    if (index >= impl->count) { LeaveCriticalSection( &impl->cs ); *val = NULL; return E_BOUNDS; }             \
    *val = impl->items[index];                                                                                 \
    if (*val) IUnknown_AddRef( (IUnknown *)*val );                                                             \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_Size( T_vec *iface, UINT32 *val )                                              \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    if (!val) return E_INVALIDARG;                                                                             \
    EnterCriticalSection( &impl->cs );                                                                         \
    *val = impl->count;                                                                                        \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_GetView( T_vec *iface, T_vv **view )                                           \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    if (!view) return E_INVALIDARG;                                                                            \
    *view = &impl->IVectorView_iface;                                                                          \
    IInspectable_AddRef( (IInspectable *)*view );                                                              \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_IndexOf( T_vec *iface, T_iface *elem, UINT32 *index, boolean *found )          \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    UINT32 i;                                                                                                  \
    if (!index || !found) return E_INVALIDARG;                                                                 \
    *index = 0; *found = FALSE;                                                                                \
    EnterCriticalSection( &impl->cs );                                                                         \
    for (i = 0; i < impl->count; i++)                                                                          \
    {                                                                                                          \
        if (impl->items[i] == elem) { *index = i; *found = TRUE; break; }                                      \
    }                                                                                                          \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_SetAt( T_vec *iface, UINT32 index, T_iface *val )                              \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    EnterCriticalSection( &impl->cs );                                                                         \
    if (index >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                          \
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                               \
    if (impl->items[index]) IUnknown_Release( (IUnknown *)impl->items[index] );                                \
    impl->items[index] = val;                                                                                  \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT pfx##_vec_reserve( struct pfx##_vector *impl, UINT32 needed )                                   \
{                                                                                                              \
    UINT32 ncap;                                                                                               \
    T_iface **narr;                                                                                            \
    if (needed <= impl->capacity) return S_OK;                                                                 \
    ncap = impl->capacity ? impl->capacity * 2 : 4;                                                            \
    while (ncap < needed) ncap *= 2;                                                                           \
    if (!(narr = realloc( impl->items, ncap * sizeof(*narr) ))) return E_OUTOFMEMORY;                          \
    impl->items = narr;                                                                                        \
    impl->capacity = ncap;                                                                                     \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_InsertAt( T_vec *iface, UINT32 index, T_iface *val )                           \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    HRESULT hr;                                                                                                \
    EnterCriticalSection( &impl->cs );                                                                         \
    if (index > impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                           \
    if (FAILED(hr = pfx##_vec_reserve( impl, impl->count + 1 ))) { LeaveCriticalSection( &impl->cs ); return hr; } \
    memmove( &impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(*impl->items) );     \
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                               \
    impl->items[index] = val;                                                                                  \
    impl->count++;                                                                                             \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_RemoveAt( T_vec *iface, UINT32 index )                                         \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    EnterCriticalSection( &impl->cs );                                                                         \
    if (index >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                          \
    if (impl->items[index]) IUnknown_Release( (IUnknown *)impl->items[index] );                                \
    memmove( &impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(*impl->items) ); \
    impl->count--;                                                                                             \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_Append( T_vec *iface, T_iface *val )                                           \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    HRESULT hr;                                                                                                \
    EnterCriticalSection( &impl->cs );                                                                         \
    if (FAILED(hr = pfx##_vec_reserve( impl, impl->count + 1 ))) { LeaveCriticalSection( &impl->cs ); return hr; } \
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                               \
    impl->items[impl->count++] = val;                                                                          \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_RemoveAtEnd( T_vec *iface )                                                    \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    EnterCriticalSection( &impl->cs );                                                                         \
    if (!impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }                                  \
    impl->count--;                                                                                             \
    if (impl->items[impl->count]) IUnknown_Release( (IUnknown *)impl->items[impl->count] );                    \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_Clear( T_vec *iface )                                                          \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    UINT32 i;                                                                                                  \
    EnterCriticalSection( &impl->cs );                                                                         \
    for (i = 0; i < impl->count; i++)                                                                          \
        if (impl->items[i]) IUnknown_Release( (IUnknown *)impl->items[i] );                                    \
    impl->count = 0;                                                                                           \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_GetMany( T_vec *iface, UINT32 start, UINT32 cap, T_iface **items, UINT32 *actual ) \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    UINT32 n = 0;                                                                                              \
    if (!actual) return E_INVALIDARG;                                                                          \
    EnterCriticalSection( &impl->cs );                                                                         \
    while (n < cap && start + n < impl->count)                                                                 \
    {                                                                                                          \
        items[n] = impl->items[start + n];                                                                     \
        if (items[n]) IUnknown_AddRef( (IUnknown *)items[n] );                                                 \
        n++;                                                                                                   \
    }                                                                                                          \
    LeaveCriticalSection( &impl->cs );                                                                         \
    *actual = n;                                                                                               \
    return S_OK;                                                                                               \
}                                                                                                              \
static HRESULT WINAPI pfx##_vec_ReplaceAll( T_vec *iface, UINT32 count, T_iface **items )                      \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_vec_from( iface );                                                       \
    UINT32 i;                                                                                                  \
    HRESULT hr;                                                                                                \
    EnterCriticalSection( &impl->cs );                                                                         \
    for (i = 0; i < impl->count; i++)                                                                          \
        if (impl->items[i]) IUnknown_Release( (IUnknown *)impl->items[i] );                                    \
    impl->count = 0;                                                                                           \
    if (count && FAILED(hr = pfx##_vec_reserve( impl, count ))) { LeaveCriticalSection( &impl->cs ); return hr; } \
    for (i = 0; i < count; i++)                                                                                \
    {                                                                                                          \
        impl->items[i] = items[i];                                                                             \
        if (impl->items[i]) IUnknown_AddRef( (IUnknown *)impl->items[i] );                                     \
    }                                                                                                          \
    impl->count = count;                                                                                       \
    LeaveCriticalSection( &impl->cs );                                                                         \
    return S_OK;                                                                                               \
}                                                                                                              \
static const struct T_vec##Vtbl pfx##_vec_vtbl =                                                               \
{                                                                                                              \
    pfx##_vec_QI, pfx##_vec_AddRef, pfx##_vec_Release, pfx##_vec_GetIids, pfx##_vec_GetName, pfx##_vec_GetTrust, \
    pfx##_vec_GetAt, pfx##_vec_Size, pfx##_vec_GetView, pfx##_vec_IndexOf, pfx##_vec_SetAt,                    \
    pfx##_vec_InsertAt, pfx##_vec_RemoveAt, pfx##_vec_Append, pfx##_vec_RemoveAtEnd, pfx##_vec_Clear,          \
    pfx##_vec_GetMany, pfx##_vec_ReplaceAll                                                                    \
};                                                                                                             \
DEFINE_IINSPECTABLE_( pfx##_vv, T_vv, struct pfx##_vector, pfx##_vv_from, IVectorView_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_vv_GetAt( T_vv *i, UINT32 idx, T_iface **v ) { return pfx##_vec_GetAt( &pfx##_vv_from(i)->IVector_iface, idx, v ); } \
static HRESULT WINAPI pfx##_vv_Size( T_vv *i, UINT32 *v ) { return pfx##_vec_Size( &pfx##_vv_from(i)->IVector_iface, v ); } \
static HRESULT WINAPI pfx##_vv_IndexOf( T_vv *i, T_iface *e, UINT32 *idx, boolean *f ) { return pfx##_vec_IndexOf( &pfx##_vv_from(i)->IVector_iface, e, idx, f ); } \
static HRESULT WINAPI pfx##_vv_GetMany( T_vv *i, UINT32 s, UINT32 c, T_iface **it, UINT32 *a ) { return pfx##_vec_GetMany( &pfx##_vv_from(i)->IVector_iface, s, c, it, a ); } \
static const struct T_vv##Vtbl pfx##_vv_vtbl =                                                                 \
{                                                                                                              \
    pfx##_vv_QueryInterface, pfx##_vv_AddRef, pfx##_vv_Release, pfx##_vv_GetIids, pfx##_vv_GetRuntimeClassName, pfx##_vv_GetTrustLevel, \
    pfx##_vv_GetAt, pfx##_vv_Size, pfx##_vv_IndexOf, pfx##_vv_GetMany                                          \
};                                                                                                             \
DEFINE_IINSPECTABLE_( pfx##_iter, T_iter_if, struct pfx##_vector, pfx##_iter_if_from, IIterable_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_iter_First( T_iter_if *iface, T_it_if **first )                                    \
{                                                                                                              \
    struct pfx##_vector *impl = pfx##_iter_if_from( iface );                                                   \
    struct pfx##_iterator *it;                                                                                 \
    UINT32 i;                                                                                                  \
    if (!first) return E_INVALIDARG;                                                                           \
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;                                                \
    it->IIterator_iface.lpVtbl = &pfx##_it_vtbl;                                                               \
    it->ref = 1;                                                                                               \
    EnterCriticalSection( &impl->cs );                                                                         \
    if (impl->count)                                                                                           \
    {                                                                                                          \
        if (!(it->items = calloc( impl->count, sizeof(*it->items) )))                                          \
        {                                                                                                      \
            LeaveCriticalSection( &impl->cs );                                                                 \
            free( it );                                                                                        \
            return E_OUTOFMEMORY;                                                                              \
        }                                                                                                      \
        for (i = 0; i < impl->count; i++)                                                                      \
        {                                                                                                      \
            it->items[i] = impl->items[i];                                                                     \
            if (it->items[i]) IUnknown_AddRef( (IUnknown *)it->items[i] );                                     \
        }                                                                                                      \
        it->count = impl->count;                                                                               \
    }                                                                                                          \
    LeaveCriticalSection( &impl->cs );                                                                         \
    *first = &it->IIterator_iface;                                                                             \
    return S_OK;                                                                                               \
}                                                                                                              \
static const struct T_iter_if##Vtbl pfx##_iter_vtbl =                                                          \
{                                                                                                              \
    pfx##_iter_QueryInterface, pfx##_iter_AddRef, pfx##_iter_Release, pfx##_iter_GetIids, pfx##_iter_GetRuntimeClassName, pfx##_iter_GetTrustLevel, \
    pfx##_iter_First                                                                                           \
};                                                                                                             \
static HRESULT pfx##_vec_create( T_vec **out )                                                                 \
{                                                                                                              \
    struct pfx##_vector *impl;                                                                                 \
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;                                            \
    impl->IVector_iface.lpVtbl = &pfx##_vec_vtbl;                                                              \
    impl->IVectorView_iface.lpVtbl = &pfx##_vv_vtbl;                                                           \
    impl->IIterable_iface.lpVtbl = &pfx##_iter_vtbl;                                                           \
    impl->ref = 1;                                                                                             \
    InitializeCriticalSection( &impl->cs );                                                                    \
    *out = &impl->IVector_iface;                                                                               \
    return S_OK;                                                                                               \
}

DEFINE_OBJ_VECTOR( wapc, IWebAccountProviderCommand, IVector_WebAccountProviderCommand,
                   IVectorView_WebAccountProviderCommand, IIterable_WebAccountProviderCommand,
                   IIterator_WebAccountProviderCommand, IID_IVector_WebAccountProviderCommand,
                   IID_IVectorView_WebAccountProviderCommand, IID_IIterable_WebAccountProviderCommand,
                   IID_IIterator_WebAccountProviderCommand )

DEFINE_OBJ_VECTOR( wac, IWebAccountCommand, IVector_WebAccountCommand,
                   IVectorView_WebAccountCommand, IIterable_WebAccountCommand,
                   IIterator_WebAccountCommand, IID_IVector_WebAccountCommand,
                   IID_IVectorView_WebAccountCommand, IID_IIterable_WebAccountCommand,
                   IID_IIterator_WebAccountCommand )

DEFINE_OBJ_VECTOR( credc, ICredentialCommand, IVector_CredentialCommand,
                   IVectorView_CredentialCommand, IIterable_CredentialCommand,
                   IIterator_CredentialCommand, IID_IVector_CredentialCommand,
                   IID_IVectorView_CredentialCommand, IID_IIterable_CredentialCommand,
                   IID_IIterator_CredentialCommand )

DEFINE_OBJ_VECTOR( setc, IUICommand, IVector_SettingsCommand,
                   IVectorView_SettingsCommand, IIterable_SettingsCommand,
                   IIterator_SettingsCommand, IID_IVector_SettingsCommand,
                   IID_IVectorView_SettingsCommand, IID_IIterable_SettingsCommand,
                   IID_IIterator_SettingsCommand )

/* ============================================================================
 * IAsyncAction with Deferral Support
 * ============================================================================ */

static LONG g_async_id;

struct accounts_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    CRITICAL_SECTION cs;
    AsyncStatus status;
    HRESULT error_code;
    IAsyncActionCompletedHandler *completed_handler;
    BOOL handler_invoked;
};

static inline struct accounts_async_action *impl_from_IAsyncAction( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct accounts_async_action, IAsyncAction_iface );
}

static void accounts_async_complete( struct accounts_async_action *impl, HRESULT hr )
{
    IAsyncActionCompletedHandler *handler = NULL;
    AsyncStatus status;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Started)
    {
        impl->error_code = hr;
        impl->status = SUCCEEDED(hr) ? Completed : Error;
    }
    status = impl->status;
    if (impl->completed_handler && !impl->handler_invoked)
    {
        handler = impl->completed_handler;
        IAsyncActionCompletedHandler_AddRef( handler );
        impl->handler_invoked = TRUE;
    }
    LeaveCriticalSection( &impl->cs );

    if (handler)
    {
        IAsyncActionCompletedHandler_Invoke( handler, &impl->IAsyncAction_iface, status );
        IAsyncActionCompletedHandler_Release( handler );
    }
}

static HRESULT WINAPI aa_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    struct accounts_async_action *impl = impl_from_IAsyncAction( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI aa_AddRef( IAsyncAction *iface )
{
    return InterlockedIncrement( &impl_from_IAsyncAction( iface )->ref );
}

static ULONG WINAPI aa_Release( IAsyncAction *iface )
{
    struct accounts_async_action *impl = impl_from_IAsyncAction( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->completed_handler) IAsyncActionCompletedHandler_Release( impl->completed_handler );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI aa_GetIids( IAsyncAction *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAsyncAction;
    arr[1] = IID_IAsyncInfo;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI aa_GetRuntimeClassName( IAsyncAction *iface, HSTRING *name )
{
    static const WCHAR cls[] = L"Windows.Foundation.IAsyncAction";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( cls, wcslen( cls ), name );
}

static HRESULT WINAPI aa_GetTrustLevel( IAsyncAction *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI aa_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    struct accounts_async_action *impl = impl_from_IAsyncAction( iface );
    BOOL invoke_now = FALSE;
    AsyncStatus status = Started;

    EnterCriticalSection( &impl->cs );
    if (impl->completed_handler) IAsyncActionCompletedHandler_Release( impl->completed_handler );
    impl->completed_handler = handler;
    if (handler) IAsyncActionCompletedHandler_AddRef( handler );
    if (handler && impl->status != Started && !impl->handler_invoked)
    {
        impl->handler_invoked = TRUE;
        invoke_now = TRUE;
        status = impl->status;
        IAsyncActionCompletedHandler_AddRef( handler );
    }
    LeaveCriticalSection( &impl->cs );

    if (invoke_now)
    {
        IAsyncActionCompletedHandler_Invoke( handler, iface, status );
        IAsyncActionCompletedHandler_Release( handler );
    }
    return S_OK;
}

static HRESULT WINAPI aa_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    struct accounts_async_action *impl = impl_from_IAsyncAction( iface );
    if (!handler) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    *handler = impl->completed_handler;
    if (*handler) IAsyncActionCompletedHandler_AddRef( *handler );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI aa_GetResults( IAsyncAction *iface )
{
    struct accounts_async_action *impl = impl_from_IAsyncAction( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = (impl->status == Started) ? E_ILLEGAL_METHOD_CALL : impl->error_code;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const struct IAsyncActionVtbl aa_vtbl =
{
    aa_QueryInterface, aa_AddRef, aa_Release,
    aa_GetIids, aa_GetRuntimeClassName, aa_GetTrustLevel,
    aa_put_Completed, aa_get_Completed, aa_GetResults,
};

DEFINE_IINSPECTABLE( aa_info, IAsyncInfo, struct accounts_async_action, IAsyncAction_iface )

static HRESULT WINAPI aa_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct accounts_async_action *impl = impl_from_IAsyncInfo( iface );
    if (!id) return E_INVALIDARG;
    *id = impl->id;
    return S_OK;
}

static HRESULT WINAPI aa_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct accounts_async_action *impl = impl_from_IAsyncInfo( iface );
    if (!status) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    *status = impl->status;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI aa_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *code )
{
    struct accounts_async_action *impl = impl_from_IAsyncInfo( iface );
    if (!code) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    *code = impl->error_code;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI aa_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI aa_info_Close( IAsyncInfo *iface )
{
    return S_OK;
}

static const struct IAsyncInfoVtbl aa_info_vtbl =
{
    aa_info_QueryInterface, aa_info_AddRef, aa_info_Release,
    aa_info_GetIids, aa_info_GetRuntimeClassName, aa_info_GetTrustLevel,
    aa_info_get_Id, aa_info_get_Status, aa_info_get_ErrorCode,
    aa_info_Cancel, aa_info_Close,
};

static struct accounts_async_action *accounts_async_create( void )
{
    struct accounts_async_action *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IAsyncAction_iface.lpVtbl = &aa_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &aa_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &g_async_id );
    impl->status = Started;
    impl->error_code = S_OK;
    InitializeCriticalSection( &impl->cs );
    return impl;
}

/* ============================================================================
 * AccountsSettingsPaneCommandsRequestedEventArgs & EventDeferral
 * ============================================================================ */

struct commands_requested_args
{
    IAccountsSettingsPaneCommandsRequestedEventArgs IArgs_iface;
    IAccountsSettingsPaneCommandsRequestedEventArgs2 IArgs2_iface;
    LONG ref;
    IVector_WebAccountProviderCommand *provider_cmds;
    IVector_WebAccountCommand *account_cmds;
    IVector_CredentialCommand *cred_cmds;
    IVector_SettingsCommand *settings_cmds;
    HSTRING header_text;
    IUser *user;
    LONG pending_deferrals;
    BOOL dispatch_done;
    CRITICAL_SECTION cs;
    struct accounts_async_action *action;
    HWND owner_hwnd;
    HWND dispatch_hwnd;
    BOOL ui_started;
};

static void accounts_present_or_complete( struct commands_requested_args *args, struct accounts_async_action *action );

struct pane_deferral
{
    IAccountsSettingsPaneEventDeferral IDeferral_iface;
    LONG ref;
    struct commands_requested_args *args;
    LONG completed;
};

static inline struct pane_deferral *impl_from_deferral( IAccountsSettingsPaneEventDeferral *iface )
{
    return CONTAINING_RECORD( iface, struct pane_deferral, IDeferral_iface );
}

static HRESULT WINAPI def_QueryInterface( IAccountsSettingsPaneEventDeferral *iface, REFIID iid, void **out )
{
    struct pane_deferral *impl = impl_from_deferral( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAccountsSettingsPaneEventDeferral ))
    {
        *out = &impl->IDeferral_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI def_AddRef( IAccountsSettingsPaneEventDeferral *iface )
{
    return InterlockedIncrement( &impl_from_deferral( iface )->ref );
}

static void args_complete_one_deferral( struct commands_requested_args *args )
{
    struct accounts_async_action *action = NULL;
    BOOL should_present = FALSE;
    EnterCriticalSection( &args->cs );
    if (args->pending_deferrals > 0) args->pending_deferrals--;
    if (args->dispatch_done && args->pending_deferrals == 0 && !args->ui_started)
    {
        args->ui_started = TRUE;
        action = args->action;
        args->action = NULL;
        should_present = TRUE;
    }
    LeaveCriticalSection( &args->cs );

    if (should_present)
        accounts_present_or_complete( args, action );
}

static ULONG WINAPI def_Release( IAccountsSettingsPaneEventDeferral *iface )
{
    struct pane_deferral *impl = impl_from_deferral( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (!InterlockedExchange( &impl->completed, 1 ) && impl->args)
            args_complete_one_deferral( impl->args );
        if (impl->args)
            IAccountsSettingsPaneCommandsRequestedEventArgs_Release( &impl->args->IArgs_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI def_GetIids( IAccountsSettingsPaneEventDeferral *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAccountsSettingsPaneEventDeferral;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI def_GetRuntimeClassName( IAccountsSettingsPaneEventDeferral *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPaneEventDeferral,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPaneEventDeferral ), name );
}

static HRESULT WINAPI def_GetTrustLevel( IAccountsSettingsPaneEventDeferral *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI def_Complete( IAccountsSettingsPaneEventDeferral *iface )
{
    struct pane_deferral *impl = impl_from_deferral( iface );
    TRACE( "iface %p.\n", iface );
    if (!InterlockedExchange( &impl->completed, 1 ) && impl->args)
        args_complete_one_deferral( impl->args );
    return S_OK;
}

static const struct IAccountsSettingsPaneEventDeferralVtbl deferral_vtbl =
{
    def_QueryInterface, def_AddRef, def_Release,
    def_GetIids, def_GetRuntimeClassName, def_GetTrustLevel,
    def_Complete,
};

static inline struct commands_requested_args *impl_from_args( IAccountsSettingsPaneCommandsRequestedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct commands_requested_args, IArgs_iface );
}

static HRESULT WINAPI args_QueryInterface( IAccountsSettingsPaneCommandsRequestedEventArgs *iface, REFIID iid, void **out )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAccountsSettingsPaneCommandsRequestedEventArgs ))
    {
        *out = &impl->IArgs_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAccountsSettingsPaneCommandsRequestedEventArgs2 ))
    {
        *out = &impl->IArgs2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI args_AddRef( IAccountsSettingsPaneCommandsRequestedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_args( iface )->ref );
}

static ULONG WINAPI args_Release( IAccountsSettingsPaneCommandsRequestedEventArgs *iface )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->provider_cmds) IVector_WebAccountProviderCommand_Release( impl->provider_cmds );
        if (impl->account_cmds) IVector_WebAccountCommand_Release( impl->account_cmds );
        if (impl->cred_cmds) IVector_CredentialCommand_Release( impl->cred_cmds );
        if (impl->settings_cmds) IVector_SettingsCommand_Release( impl->settings_cmds );
        WindowsDeleteString( impl->header_text );
        if (impl->user) IUser_Release( impl->user );
        if (impl->action) IAsyncAction_Release( &impl->action->IAsyncAction_iface );
        if (impl->dispatch_hwnd && IsWindow( impl->dispatch_hwnd ))
            PostMessageW( impl->dispatch_hwnd, WM_CLOSE, 0, 0 );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI args_GetIids( IAccountsSettingsPaneCommandsRequestedEventArgs *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAccountsSettingsPaneCommandsRequestedEventArgs;
    arr[1] = IID_IAccountsSettingsPaneCommandsRequestedEventArgs2;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI args_GetRuntimeClassName( IAccountsSettingsPaneCommandsRequestedEventArgs *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPaneCommandsRequestedEventArgs,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPaneCommandsRequestedEventArgs ), name );
}

static HRESULT WINAPI args_GetTrustLevel( IAccountsSettingsPaneCommandsRequestedEventArgs *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI args_get_WebAccountProviderCommands( IAccountsSettingsPaneCommandsRequestedEventArgs *iface,
    IVector_WebAccountProviderCommand **value )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->provider_cmds;
    IVector_WebAccountProviderCommand_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI args_get_WebAccountCommands( IAccountsSettingsPaneCommandsRequestedEventArgs *iface,
    IVector_WebAccountCommand **value )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->account_cmds;
    IVector_WebAccountCommand_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI args_get_CredentialCommands( IAccountsSettingsPaneCommandsRequestedEventArgs *iface,
    IVector_CredentialCommand **value )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->cred_cmds;
    IVector_CredentialCommand_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI args_get_Commands( IAccountsSettingsPaneCommandsRequestedEventArgs *iface,
    IVector_SettingsCommand **value )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->settings_cmds;
    IVector_SettingsCommand_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI args_get_HeaderText( IAccountsSettingsPaneCommandsRequestedEventArgs *iface, HSTRING *value )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString( impl->header_text, value );
}

static HRESULT WINAPI args_put_HeaderText( IAccountsSettingsPaneCommandsRequestedEventArgs *iface, HSTRING value )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    HSTRING dup = NULL;
    HRESULT hr = WindowsDuplicateString( value, &dup );
    if (FAILED(hr)) return hr;
    WindowsDeleteString( impl->header_text );
    impl->header_text = dup;
    return S_OK;
}

static HRESULT WINAPI args_GetDeferral( IAccountsSettingsPaneCommandsRequestedEventArgs *iface,
    IAccountsSettingsPaneEventDeferral **deferral )
{
    struct commands_requested_args *impl = impl_from_args( iface );
    struct pane_deferral *def;

    TRACE( "iface %p, deferral %p.\n", iface, deferral );

    if (!deferral) return E_INVALIDARG;
    if (!(def = calloc( 1, sizeof(*def) ))) return E_OUTOFMEMORY;

    EnterCriticalSection( &impl->cs );
    impl->pending_deferrals++;
    LeaveCriticalSection( &impl->cs );

    def->IDeferral_iface.lpVtbl = &deferral_vtbl;
    def->ref = 1;
    def->args = impl;
    IAccountsSettingsPaneCommandsRequestedEventArgs_AddRef( iface );
    *deferral = &def->IDeferral_iface;
    return S_OK;
}

static const struct IAccountsSettingsPaneCommandsRequestedEventArgsVtbl args_vtbl =
{
    args_QueryInterface, args_AddRef, args_Release,
    args_GetIids, args_GetRuntimeClassName, args_GetTrustLevel,
    args_get_WebAccountProviderCommands,
    args_get_WebAccountCommands,
    args_get_CredentialCommands,
    args_get_Commands,
    args_get_HeaderText,
    args_put_HeaderText,
    args_GetDeferral,
};

DEFINE_IINSPECTABLE_( args2, IAccountsSettingsPaneCommandsRequestedEventArgs2, struct commands_requested_args,
                      impl_from_args2, IArgs2_iface, &impl->IArgs_iface )

static HRESULT WINAPI args2_get_User( IAccountsSettingsPaneCommandsRequestedEventArgs2 *iface, IUser **value )
{
    struct commands_requested_args *impl = impl_from_args2( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->user;
    if (*value) IUser_AddRef( *value );
    return S_OK;
}

static const struct IAccountsSettingsPaneCommandsRequestedEventArgs2Vtbl args2_vtbl =
{
    args2_QueryInterface, args2_AddRef, args2_Release,
    args2_GetIids, args2_GetRuntimeClassName, args2_GetTrustLevel,
    args2_get_User,
};

static HRESULT commands_requested_args_create( IUser *user, struct accounts_async_action *action,
                                               struct commands_requested_args **out )
{
    struct commands_requested_args *impl;
    HRESULT hr;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IArgs_iface.lpVtbl = &args_vtbl;
    impl->IArgs2_iface.lpVtbl = &args2_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );

    if (FAILED(hr = wapc_vec_create( &impl->provider_cmds )) ||
        FAILED(hr = wac_vec_create( &impl->account_cmds )) ||
        FAILED(hr = credc_vec_create( &impl->cred_cmds )) ||
        FAILED(hr = setc_vec_create( &impl->settings_cmds )))
    {
        IAccountsSettingsPaneCommandsRequestedEventArgs_Release( &impl->IArgs_iface );
        return hr;
    }

    impl->user = user;
    if (user) IUser_AddRef( user );
    impl->action = action;
    if (action) IAsyncAction_AddRef( &action->IAsyncAction_iface );

    *out = impl;
    return S_OK;
}

/* ============================================================================
 * AccountsSettingsPane (per-thread singleton via TLS)
 * ============================================================================ */

static DWORD g_pane_tls = TLS_OUT_OF_INDEXES;

static CRITICAL_SECTION g_hwnd_panes_cs;
static CRITICAL_SECTION_DEBUG g_hwnd_panes_cs_debug =
{
    0, 0, &g_hwnd_panes_cs,
    { &g_hwnd_panes_cs_debug.ProcessLocksList, &g_hwnd_panes_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": g_hwnd_panes_cs") }
};
static CRITICAL_SECTION g_hwnd_panes_cs = { &g_hwnd_panes_cs_debug, -1, 0, 0, 0, 0 };
static struct list g_hwnd_panes = LIST_INIT( g_hwnd_panes );

BOOL accounts_pane_tls_init( void )
{
    g_pane_tls = TlsAlloc();
    return g_pane_tls != TLS_OUT_OF_INDEXES;
}

void accounts_pane_tls_free( void )
{
    if (g_pane_tls != TLS_OUT_OF_INDEXES)
    {
        TlsFree( g_pane_tls );
        g_pane_tls = TLS_OUT_OF_INDEXES;
    }
}

struct pane_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs *handler;
};

struct accounts_pane
{
    IAccountsSettingsPane IAccountsSettingsPane_iface;
    LONG ref;
    DWORD owner_tid;
    HWND bound_hwnd;
    struct list hwnd_entry;
    CRITICAL_SECTION cs;
    struct list handlers;
    INT64 next_token;
};

static inline struct accounts_pane *impl_from_pane( IAccountsSettingsPane *iface )
{
    return CONTAINING_RECORD( iface, struct accounts_pane, IAccountsSettingsPane_iface );
}

static HRESULT WINAPI pane_QueryInterface( IAccountsSettingsPane *iface, REFIID iid, void **out )
{
    struct accounts_pane *impl = impl_from_pane( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAccountsSettingsPane ))
    {
        *out = &impl->IAccountsSettingsPane_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI pane_AddRef( IAccountsSettingsPane *iface )
{
    return InterlockedIncrement( &impl_from_pane( iface )->ref );
}

static ULONG WINAPI pane_Release( IAccountsSettingsPane *iface )
{
    struct accounts_pane *impl = impl_from_pane( iface );
    ULONG ref;

    if (impl->bound_hwnd)
    {
        EnterCriticalSection( &g_hwnd_panes_cs );
        ref = InterlockedDecrement( &impl->ref );
        if (!ref) list_remove( &impl->hwnd_entry );
        LeaveCriticalSection( &g_hwnd_panes_cs );
    }
    else
    {
        ref = InterlockedDecrement( &impl->ref );
    }

    if (!ref)
    {
        struct pane_handler_entry *e, *next;
        if (!impl->bound_hwnd && g_pane_tls != TLS_OUT_OF_INDEXES && GetCurrentThreadId() == impl->owner_tid &&
            TlsGetValue( g_pane_tls ) == impl)
        {
            TlsSetValue( g_pane_tls, NULL );
        }
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->handlers, struct pane_handler_entry, entry )
        {
            list_remove( &e->entry );
            if (e->handler) ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs_Release( e->handler );
            free( e );
        }
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI pane_GetIids( IAccountsSettingsPane *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAccountsSettingsPane;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI pane_GetRuntimeClassName( IAccountsSettingsPane *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane ), name );
}

static HRESULT WINAPI pane_GetTrustLevel( IAccountsSettingsPane *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pane_add_AccountCommandsRequested( IAccountsSettingsPane *iface,
    ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs *handler,
    EventRegistrationToken *cookie )
{
    struct accounts_pane *impl = impl_from_pane( iface );
    struct pane_handler_entry *e;

    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );

    if (!handler || !cookie) return E_INVALIDARG;
    if (!(e = calloc( 1, sizeof(*e) ))) return E_OUTOFMEMORY;
    EnterCriticalSection( &impl->cs );
    e->token.value = ++impl->next_token;
    e->handler = handler;
    ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs_AddRef( handler );
    list_add_tail( &impl->handlers, &e->entry );
    *cookie = e->token;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI pane_remove_AccountCommandsRequested( IAccountsSettingsPane *iface,
    EventRegistrationToken cookie )
{
    struct accounts_pane *impl = impl_from_pane( iface );
    struct pane_handler_entry *e, *next;

    TRACE( "iface %p, cookie %I64d.\n", iface, cookie.value );

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->handlers, struct pane_handler_entry, entry )
    {
        if (e->token.value == cookie.value)
        {
            list_remove( &e->entry );
            if (e->handler) ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs_Release( e->handler );
            free( e );
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const struct IAccountsSettingsPaneVtbl pane_vtbl =
{
    pane_QueryInterface, pane_AddRef, pane_Release,
    pane_GetIids, pane_GetRuntimeClassName, pane_GetTrustLevel,
    pane_add_AccountCommandsRequested,
    pane_remove_AccountCommandsRequested,
};

static HRESULT get_or_create_current_pane( struct accounts_pane **out )
{
    struct accounts_pane *pane = NULL;

    if (g_pane_tls != TLS_OUT_OF_INDEXES)
        pane = TlsGetValue( g_pane_tls );

    if (pane)
    {
        IAccountsSettingsPane_AddRef( &pane->IAccountsSettingsPane_iface );
        *out = pane;
        return S_OK;
    }

    if (!(pane = calloc( 1, sizeof(*pane) ))) return E_OUTOFMEMORY;
    pane->IAccountsSettingsPane_iface.lpVtbl = &pane_vtbl;
    pane->ref = 1;
    pane->owner_tid = GetCurrentThreadId();
    InitializeCriticalSection( &pane->cs );
    list_init( &pane->handlers );

    if (g_pane_tls != TLS_OUT_OF_INDEXES)
        TlsSetValue( g_pane_tls, pane );

    *out = pane;
    return S_OK;
}

static HRESULT get_or_create_pane_for_window( HWND hwnd, struct accounts_pane **out )
{
    struct accounts_pane *pane, *found = NULL;

    if (!hwnd) return get_or_create_current_pane( out );

    EnterCriticalSection( &g_hwnd_panes_cs );
    LIST_FOR_EACH_ENTRY( pane, &g_hwnd_panes, struct accounts_pane, hwnd_entry )
    {
        if (pane->bound_hwnd == hwnd)
        {
            InterlockedIncrement( &pane->ref );
            found = pane;
            break;
        }
    }
    if (!found)
    {
        if (!(pane = calloc( 1, sizeof(*pane) )))
        {
            LeaveCriticalSection( &g_hwnd_panes_cs );
            return E_OUTOFMEMORY;
        }
        pane->IAccountsSettingsPane_iface.lpVtbl = &pane_vtbl;
        pane->ref = 1;
        pane->owner_tid = GetCurrentThreadId();
        pane->bound_hwnd = hwnd;
        InitializeCriticalSection( &pane->cs );
        list_init( &pane->handlers );
        list_add_tail( &g_hwnd_panes, &pane->hwnd_entry );
        found = pane;
    }
    LeaveCriticalSection( &g_hwnd_panes_cs );

    *out = found;
    return S_OK;
}

/* ============================================================================
 * Interactive Account Picker UI (Modeless Win32 Popup on UI Thread)
 * ============================================================================ */

struct web_account_invoked_args
{
    IWebAccountInvokedArgs IWebAccountInvokedArgs_iface;
    LONG ref;
    WebAccountAction action;
};

static inline struct web_account_invoked_args *impl_from_waia( IWebAccountInvokedArgs *iface )
{
    return CONTAINING_RECORD( iface, struct web_account_invoked_args, IWebAccountInvokedArgs_iface );
}

static HRESULT WINAPI waia_QI( IWebAccountInvokedArgs *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IWebAccountInvokedArgs ))
    {
        *out = iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI waia_AddRef( IWebAccountInvokedArgs *iface ) { return InterlockedIncrement( &impl_from_waia( iface )->ref ); }
static ULONG WINAPI waia_Release( IWebAccountInvokedArgs *iface )
{
    struct web_account_invoked_args *impl = impl_from_waia( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI waia_GetIids( IWebAccountInvokedArgs *iface, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI waia_GetRCN( IWebAccountInvokedArgs *iface, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI waia_GetTL( IWebAccountInvokedArgs *iface, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI waia_get_Action( IWebAccountInvokedArgs *iface, WebAccountAction *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_waia( iface )->action;
    return S_OK;
}
static const IWebAccountInvokedArgsVtbl waia_vtbl =
{
    waia_QI, waia_AddRef, waia_Release, waia_GetIids, waia_GetRCN, waia_GetTL, waia_get_Action
};

enum picker_item_kind
{
    PICKER_ITEM_ACCOUNT = 1,
    PICKER_ITEM_PROVIDER,
    PICKER_ITEM_SETTINGS,
};

struct picker_item
{
    enum picker_item_kind kind;
    IUnknown *cmd;
    WCHAR label[160];
};

struct picker_window_state
{
    struct commands_requested_args *args;
    struct accounts_async_action *action;
    HWND owner_hwnd;
    struct picker_item *items;
    UINT32 item_count;
    HFONT title_font;
    HFONT body_font;
    HBRUSH bg_brush;
    BOOL completed;
};

struct find_proc_hwnd_ctx
{
    DWORD pid;
    HWND found;
};

static BOOL CALLBACK enum_proc_visible_window( HWND hwnd, LPARAM lparam )
{
    struct find_proc_hwnd_ctx *ctx = (struct find_proc_hwnd_ctx *)lparam;
    DWORD pid = 0;
    RECT rc;

    if (!IsWindowVisible( hwnd )) return TRUE;
    GetWindowThreadProcessId( hwnd, &pid );
    if (pid != ctx->pid) return TRUE;
    if (GetWindowLongW( hwnd, GWL_EXSTYLE ) & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindowRect( hwnd, &rc ) && (rc.right - rc.left) >= 200 && (rc.bottom - rc.top) >= 150)
    {
        ctx->found = hwnd;
        return FALSE;
    }
    return TRUE;
}

static HWND find_interactive_owner_hwnd( HWND hint_hwnd )
{
    DWORD self_pid = GetCurrentProcessId();
    DWORD pid = 0;
    HWND cand;
    struct find_proc_hwnd_ctx ctx;

    if (hint_hwnd && IsWindow( hint_hwnd ) && IsWindowVisible( hint_hwnd ))
        return hint_hwnd;

    cand = GetForegroundWindow();
    if (cand && IsWindow( cand ) && IsWindowVisible( cand ))
    {
        GetWindowThreadProcessId( cand, &pid );
        if (pid == self_pid) return cand;
    }

    cand = GetActiveWindow();
    if (cand && IsWindow( cand ) && IsWindowVisible( cand ))
    {
        GetWindowThreadProcessId( cand, &pid );
        if (pid == self_pid) return cand;
    }

    ctx.pid = self_pid;
    ctx.found = NULL;
    EnumWindows( enum_proc_visible_window, (LPARAM)&ctx );
    if (ctx.found) return ctx.found;

    /* Fall back to a valid hidden interop window (e.g. WPF/TCUI host HWND). */
    if (hint_hwnd && IsWindow( hint_hwnd ))
        return hint_hwnd;

    return NULL;
}

static void picker_finish( HWND hwnd, struct picker_window_state *st, INT32 chosen_idx )
{
    struct accounts_async_action *action;
    struct picker_item chosen;
    BOOL has_chosen = FALSE;
    UINT32 i;

    if (!st || st->completed) return;
    st->completed = TRUE;

    memset( &chosen, 0, sizeof(chosen) );
    if (chosen_idx >= 0 && (UINT32)chosen_idx < st->item_count)
    {
        chosen = st->items[chosen_idx];
        if (chosen.cmd) IUnknown_AddRef( chosen.cmd );
        has_chosen = TRUE;
    }

    action = st->action;
    st->action = NULL;

    ShowWindow( hwnd, SW_HIDE );
    if (st->owner_hwnd && IsWindow( st->owner_hwnd ))
        SetForegroundWindow( st->owner_hwnd );

    /* Invoke chosen command handler before completing the AccountsSettingsPane action */
    if (has_chosen && chosen.cmd)
    {
        if (chosen.kind == PICKER_ITEM_PROVIDER)
        {
            IWebAccountProviderCommand *cmd = (IWebAccountProviderCommand *)chosen.cmd;
            IWebAccountProviderCommandInvokedHandler *h = NULL;
            if (SUCCEEDED(IWebAccountProviderCommand_get_Invoked( cmd, &h )) && h)
            {
                TRACE( "Invoking WebAccountProviderCommand %p (%s).\n", cmd, debugstr_w( chosen.label ) );
                IWebAccountProviderCommandInvokedHandler_Invoke( h, cmd );
                IWebAccountProviderCommandInvokedHandler_Release( h );
            }
        }
        else if (chosen.kind == PICKER_ITEM_ACCOUNT)
        {
            IWebAccountCommand *cmd = (IWebAccountCommand *)chosen.cmd;
            IWebAccountCommandInvokedHandler *h = NULL;
            if (SUCCEEDED(IWebAccountCommand_get_Invoked( cmd, &h )) && h)
            {
                struct web_account_invoked_args *ia = calloc( 1, sizeof(*ia) );
                if (ia)
                {
                    ia->IWebAccountInvokedArgs_iface.lpVtbl = &waia_vtbl;
                    ia->ref = 1;
                    ia->action = WebAccountAction_Reconnect;
                    TRACE( "Invoking WebAccountCommand %p (%s).\n", cmd, debugstr_w( chosen.label ) );
                    IWebAccountCommandInvokedHandler_Invoke( h, cmd, &ia->IWebAccountInvokedArgs_iface );
                    IWebAccountInvokedArgs_Release( &ia->IWebAccountInvokedArgs_iface );
                }
                IWebAccountCommandInvokedHandler_Release( h );
            }
        }
        else if (chosen.kind == PICKER_ITEM_SETTINGS)
        {
            IUICommand *cmd = (IUICommand *)chosen.cmd;
            IUICommandInvokedHandler *h = NULL;
            if (SUCCEEDED(IUICommand_get_Invoked( cmd, &h )) && h)
            {
                TRACE( "Invoking SettingsCommand %p (%s).\n", cmd, debugstr_w( chosen.label ) );
                IUICommandInvokedHandler_Invoke( h, cmd );
                IUICommandInvokedHandler_Release( h );
            }
        }
        IUnknown_Release( chosen.cmd );
    }

    if (action)
    {
        accounts_async_complete( action, S_OK );
        IAsyncAction_Release( &action->IAsyncAction_iface );
    }

    for (i = 0; i < st->item_count; i++)
        if (st->items[i].cmd) IUnknown_Release( st->items[i].cmd );
    free( st->items );
    st->items = NULL;
    st->item_count = 0;

    DestroyWindow( hwnd );
}

static LRESULT CALLBACK accounts_picker_wndproc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    struct picker_window_state *st = (struct picker_window_state *)GetWindowLongPtrW( hwnd, GWLP_USERDATA );

    switch (msg)
    {
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    {
        HDC hdc = (HDC)wparam;
        SetBkMode( hdc, TRANSPARENT );
        SetTextColor( hdc, RGB( 26, 26, 26 ) );
        if (st && st->bg_brush) return (LRESULT)st->bg_brush;
        return (LRESULT)GetStockObject( WHITE_BRUSH );
    }
    case WM_ERASEBKGND:
    {
        RECT rc;
        GetClientRect( hwnd, &rc );
        FillRect( (HDC)wparam, &rc, (st && st->bg_brush) ? st->bg_brush : (HBRUSH)GetStockObject( WHITE_BRUSH ) );
        return 1;
    }
    case WM_COMMAND:
    {
        WORD id = LOWORD( wparam );
        if (id == PICKER_BTN_CANCEL_ID || id == IDCANCEL)
        {
            picker_finish( hwnd, st, -1 );
            return 0;
        }
        if (st && id >= PICKER_BTN_BASE_ID && (UINT32)(id - PICKER_BTN_BASE_ID) < st->item_count)
        {
            picker_finish( hwnd, st, (INT32)(id - PICKER_BTN_BASE_ID) );
            return 0;
        }
        break;
    }
    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE)
        {
            picker_finish( hwnd, st, -1 );
            return 0;
        }
        break;
    case WM_CLOSE:
        picker_finish( hwnd, st, -1 );
        return 0;
    case WM_NCDESTROY:
        if (st)
        {
            if (!st->completed) picker_finish( hwnd, st, -1 );
            if (st->title_font) DeleteObject( st->title_font );
            if (st->body_font) DeleteObject( st->body_font );
            if (st->bg_brush) DeleteObject( st->bg_brush );
            if (st->args) IAccountsSettingsPaneCommandsRequestedEventArgs_Release( &st->args->IArgs_iface );
            free( st );
            SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
        }
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wparam, lparam );
}

static void show_account_picker_on_ui_thread( struct commands_requested_args *args, struct accounts_async_action *action )
{
    static const WCHAR picker_cls[] = L"WineAccountsSettingsPanePicker";
    static LONG cls_registered = 0;
    UINT32 n_acc = 0, n_prov = 0, n_set = 0, total = 0, idx = 0, i;
    struct picker_item *items = NULL;
    struct picker_window_state *st = NULL;
    HWND hwnd, owner = args->owner_hwnd;
    RECT owner_rc;
    int win_w = 400, win_h, x, y, cur_y;
    const WCHAR *header = L"Sign in";
    HWND lbl;

    if (args->account_cmds) IVector_WebAccountCommand_get_Size( args->account_cmds, &n_acc );
    if (args->provider_cmds) IVector_WebAccountProviderCommand_get_Size( args->provider_cmds, &n_prov );
    if (args->settings_cmds) IVector_SettingsCommand_get_Size( args->settings_cmds, &n_set );
    total = n_acc + n_prov + n_set;

    if (!total || !owner || !IsWindow( owner ))
    {
        if (action)
        {
            accounts_async_complete( action, S_OK );
            IAsyncAction_Release( &action->IAsyncAction_iface );
        }
        return;
    }

    items = calloc( total, sizeof(*items) );
    if (!items)
    {
        if (action)
        {
            accounts_async_complete( action, S_OK );
            IAsyncAction_Release( &action->IAsyncAction_iface );
        }
        return;
    }

    for (i = 0; i < n_acc; i++)
    {
        IWebAccountCommand *cmd = NULL;
        if (SUCCEEDED(IVector_WebAccountCommand_GetAt( args->account_cmds, i, &cmd )) && cmd)
        {
            IWebAccount *acc = NULL;
            lstrcpynW( items[idx].label, L"Account", ARRAY_SIZE( items[idx].label ) );
            if (SUCCEEDED(IWebAccountCommand_get_WebAccount( cmd, &acc )) && acc)
            {
                HSTRING un = NULL;
                if (SUCCEEDED(IWebAccount_get_UserName( acc, &un )) && un)
                {
                    const WCHAR *s = WindowsGetStringRawBuffer( un, NULL );
                    if (s && *s) lstrcpynW( items[idx].label, s, ARRAY_SIZE( items[idx].label ) );
                    WindowsDeleteString( un );
                }
                IWebAccount_Release( acc );
            }
            items[idx].kind = PICKER_ITEM_ACCOUNT;
            items[idx].cmd = (IUnknown *)cmd;
            idx++;
        }
    }

    for (i = 0; i < n_prov; i++)
    {
        IWebAccountProviderCommand *cmd = NULL;
        if (SUCCEEDED(IVector_WebAccountProviderCommand_GetAt( args->provider_cmds, i, &cmd )) && cmd)
        {
            IWebAccountProvider *prov = NULL;
            lstrcpynW( items[idx].label, L"Microsoft account", ARRAY_SIZE( items[idx].label ) );
            if (SUCCEEDED(IWebAccountProviderCommand_get_WebAccountProvider( cmd, &prov )) && prov)
            {
                HSTRING dn = NULL;
                if (SUCCEEDED(IWebAccountProvider_get_DisplayName( prov, &dn )) && dn)
                {
                    const WCHAR *s = WindowsGetStringRawBuffer( dn, NULL );
                    if (s && *s) lstrcpynW( items[idx].label, s, ARRAY_SIZE( items[idx].label ) );
                    WindowsDeleteString( dn );
                }
                IWebAccountProvider_Release( prov );
            }
            items[idx].kind = PICKER_ITEM_PROVIDER;
            items[idx].cmd = (IUnknown *)cmd;
            idx++;
        }
    }

    for (i = 0; i < n_set; i++)
    {
        IUICommand *cmd = NULL;
        if (SUCCEEDED(IVector_SettingsCommand_GetAt( args->settings_cmds, i, &cmd )) && cmd)
        {
            HSTRING lb = NULL;
            lstrcpynW( items[idx].label, L"Account settings", ARRAY_SIZE( items[idx].label ) );
            if (SUCCEEDED(IUICommand_get_Label( cmd, &lb )) && lb)
            {
                const WCHAR *s = WindowsGetStringRawBuffer( lb, NULL );
                if (s && *s) lstrcpynW( items[idx].label, s, ARRAY_SIZE( items[idx].label ) );
                WindowsDeleteString( lb );
            }
            items[idx].kind = PICKER_ITEM_SETTINGS;
            items[idx].cmd = (IUnknown *)cmd;
            idx++;
        }
    }

    if (!idx)
    {
        free( items );
        if (action)
        {
            accounts_async_complete( action, S_OK );
            IAsyncAction_Release( &action->IAsyncAction_iface );
        }
        return;
    }

    if (!InterlockedCompareExchange( &cls_registered, 1, 0 ))
    {
        WNDCLASSW wc;
        memset( &wc, 0, sizeof(wc) );
        wc.lpfnWndProc = accounts_picker_wndproc;
        wc.hInstance = GetModuleHandleW( NULL );
        wc.hCursor = LoadCursorW( NULL, (LPCWSTR)IDC_ARROW );
        wc.hbrBackground = (HBRUSH)GetStockObject( WHITE_BRUSH );
        wc.lpszClassName = picker_cls;
        RegisterClassW( &wc );
    }

    if (args->header_text)
    {
        const WCHAR *hs = WindowsGetStringRawBuffer( args->header_text, NULL );
        if (hs && *hs) header = hs;
    }

    win_h = 156 + (int)idx * 48;
    if (GetWindowRect( owner, &owner_rc ))
    {
        x = owner_rc.left + ((owner_rc.right - owner_rc.left) - win_w) / 2;
        y = owner_rc.top + ((owner_rc.bottom - owner_rc.top) - win_h) / 2;
    }
    else
    {
        x = 200;
        y = 180;
    }

    st = calloc( 1, sizeof(*st) );
    if (!st)
    {
        for (i = 0; i < idx; i++) if (items[i].cmd) IUnknown_Release( items[i].cmd );
        free( items );
        if (action)
        {
            accounts_async_complete( action, S_OK );
            IAsyncAction_Release( &action->IAsyncAction_iface );
        }
        return;
    }

    st->args = args;
    IAccountsSettingsPaneCommandsRequestedEventArgs_AddRef( &args->IArgs_iface );
    st->action = action;
    st->owner_hwnd = owner;
    st->items = items;
    st->item_count = idx;
    st->bg_brush = CreateSolidBrush( RGB( 255, 255, 255 ) );
    st->title_font = CreateFontW( -20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI" );
    st->body_font = CreateFontW( -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI" );

    hwnd = CreateWindowExW( WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, picker_cls, header,
                            WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                            x, y, win_w, win_h, owner, NULL, GetModuleHandleW( NULL ), NULL );
    if (!hwnd)
    {
        if (st->title_font) DeleteObject( st->title_font );
        if (st->body_font) DeleteObject( st->body_font );
        if (st->bg_brush) DeleteObject( st->bg_brush );
        IAccountsSettingsPaneCommandsRequestedEventArgs_Release( &args->IArgs_iface );
        for (i = 0; i < idx; i++) if (items[i].cmd) IUnknown_Release( items[i].cmd );
        free( items );
        free( st );
        if (action)
        {
            accounts_async_complete( action, S_OK );
            IAsyncAction_Release( &action->IAsyncAction_iface );
        }
        return;
    }

    SetWindowLongPtrW( hwnd, GWLP_USERDATA, (LONG_PTR)st );

    lbl = CreateWindowExW( 0, L"STATIC", header, WS_CHILD | WS_VISIBLE | SS_LEFT,
                           24, 18, win_w - 64, 28, hwnd, NULL, GetModuleHandleW( NULL ), NULL );
    if (lbl && st->title_font) SendMessageW( lbl, WM_SETFONT, (WPARAM)st->title_font, FALSE );

    lbl = CreateWindowExW( 0, L"STATIC", L"Choose an account to sign in with:",
                           WS_CHILD | WS_VISIBLE | SS_LEFT,
                           24, 52, win_w - 64, 22, hwnd, NULL, GetModuleHandleW( NULL ), NULL );
    if (lbl && st->body_font) SendMessageW( lbl, WM_SETFONT, (WPARAM)st->body_font, FALSE );

    cur_y = 84;
    for (i = 0; i < idx; i++)
    {
        HWND btn = CreateWindowExW( 0, L"BUTTON", items[i].label,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_LEFT,
                                    24, cur_y, win_w - 64, 38,
                                    hwnd, (HMENU)(UINT_PTR)(PICKER_BTN_BASE_ID + i),
                                    GetModuleHandleW( NULL ), NULL );
        if (btn && st->body_font) SendMessageW( btn, WM_SETFONT, (WPARAM)st->body_font, FALSE );
        cur_y += 46;
    }

    {
        HWND cancel = CreateWindowExW( 0, L"BUTTON", L"Cancel",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                       win_w - 136, cur_y + 6, 96, 32,
                                       hwnd, (HMENU)(UINT_PTR)PICKER_BTN_CANCEL_ID,
                                       GetModuleHandleW( NULL ), NULL );
        if (cancel && st->body_font) SendMessageW( cancel, WM_SETFONT, (WPARAM)st->body_font, FALSE );
    }

    ShowWindow( hwnd, SW_SHOW );
    UpdateWindow( hwnd );
    SetForegroundWindow( hwnd );
}

static LRESULT CALLBACK accounts_dispatch_wndproc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    if (msg == WM_APP_SHOW_PICKER)
    {
        struct commands_requested_args *args = (struct commands_requested_args *)lparam;
        struct accounts_async_action *action = (struct accounts_async_action *)wparam;
        if (args)
        {
            show_account_picker_on_ui_thread( args, action );
            IAccountsSettingsPaneCommandsRequestedEventArgs_Release( &args->IArgs_iface );
        }
        DestroyWindow( hwnd );
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wparam, lparam );
}

static HWND create_dispatch_helper_hwnd( void )
{
    static const WCHAR helper_cls[] = L"WineAccountsSettingsPaneDispatch";
    static LONG registered = 0;

    if (!InterlockedCompareExchange( &registered, 1, 0 ))
    {
        WNDCLASSW wc;
        memset( &wc, 0, sizeof(wc) );
        wc.lpfnWndProc = accounts_dispatch_wndproc;
        wc.hInstance = GetModuleHandleW( NULL );
        wc.lpszClassName = helper_cls;
        RegisterClassW( &wc );
    }
    return CreateWindowExW( 0, helper_cls, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandleW( NULL ), NULL );
}

static void accounts_present_or_complete( struct commands_requested_args *args, struct accounts_async_action *action )
{
    HWND dhwnd = args->dispatch_hwnd;
    args->dispatch_hwnd = NULL;

    if (args->owner_hwnd && IsWindow( args->owner_hwnd ) && dhwnd && IsWindow( dhwnd ))
    {
        DWORD ui_tid = GetWindowThreadProcessId( dhwnd, NULL );
        if (ui_tid == GetCurrentThreadId())
        {
            DestroyWindow( dhwnd );
            show_account_picker_on_ui_thread( args, action );
            return;
        }
        IAccountsSettingsPaneCommandsRequestedEventArgs_AddRef( &args->IArgs_iface );
        if (PostMessageW( dhwnd, WM_APP_SHOW_PICKER, (WPARAM)action, (LPARAM)args ))
            return;
        IAccountsSettingsPaneCommandsRequestedEventArgs_Release( &args->IArgs_iface );
    }
    if (dhwnd && IsWindow( dhwnd ))
        PostMessageW( dhwnd, WM_CLOSE, 0, 0 );
    if (action)
    {
        accounts_async_complete( action, S_OK );
        IAsyncAction_Release( &action->IAsyncAction_iface );
    }
}

static HRESULT dispatch_commands_requested_for_window( IUser *user, HWND hint_hwnd, IAsyncAction **async_out )
{
    struct accounts_pane *pane = NULL;
    struct accounts_async_action *action = NULL;
    struct commands_requested_args *args = NULL;
    ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs **snapshot = NULL;
    UINT32 count = 0, i;
    struct pane_handler_entry *e;
    struct accounts_async_action *present_action = NULL;
    BOOL present_now = FALSE;
    HRESULT hr;

    if (async_out)
    {
        *async_out = NULL;
        if (!(action = accounts_async_create())) return E_OUTOFMEMORY;
    }

    if (FAILED(hr = get_or_create_pane_for_window( hint_hwnd, &pane )))
    {
        if (action) IAsyncAction_Release( &action->IAsyncAction_iface );
        return hr;
    }

    if (FAILED(hr = commands_requested_args_create( user, action, &args )))
    {
        IAccountsSettingsPane_Release( &pane->IAccountsSettingsPane_iface );
        if (action) IAsyncAction_Release( &action->IAsyncAction_iface );
        return hr;
    }

    args->owner_hwnd = find_interactive_owner_hwnd( hint_hwnd );
    if (args->owner_hwnd)
        args->dispatch_hwnd = create_dispatch_helper_hwnd();

    EnterCriticalSection( &pane->cs );
    LIST_FOR_EACH_ENTRY( e, &pane->handlers, struct pane_handler_entry, entry ) count++;
    if (count)
    {
        snapshot = calloc( count, sizeof(*snapshot) );
        if (snapshot)
        {
            i = 0;
            LIST_FOR_EACH_ENTRY( e, &pane->handlers, struct pane_handler_entry, entry )
            {
                snapshot[i] = e->handler;
                ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs_AddRef( snapshot[i] );
                i++;
            }
        }
    }
    LeaveCriticalSection( &pane->cs );

    if (snapshot)
    {
        for (i = 0; i < count; i++)
        {
            ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs_Invoke(
                snapshot[i], &pane->IAccountsSettingsPane_iface, &args->IArgs_iface );
            ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs_Release( snapshot[i] );
        }
        free( snapshot );
    }

    EnterCriticalSection( &args->cs );
    args->dispatch_done = TRUE;
    if (args->pending_deferrals == 0 && !args->ui_started)
    {
        args->ui_started = TRUE;
        present_action = args->action;
        args->action = NULL;
        present_now = TRUE;
    }
    LeaveCriticalSection( &args->cs );

    if (present_now)
        accounts_present_or_complete( args, present_action );

    IAccountsSettingsPaneCommandsRequestedEventArgs_Release( &args->IArgs_iface );
    IAccountsSettingsPane_Release( &pane->IAccountsSettingsPane_iface );

    if (async_out)
        *async_out = &action->IAsyncAction_iface;

    return S_OK;
}

static HRESULT dispatch_commands_requested( IUser *user, IAsyncAction **async_out )
{
    return dispatch_commands_requested_for_window( user, NULL, async_out );
}

/* ============================================================================
 * AccountsSettingsPane Activation Factory / Statics 1..3 / Interop
 * ============================================================================ */

struct pane_statics
{
    IActivationFactory IActivationFactory_iface;
    IAccountsSettingsPaneStatics IStatics_iface;
    IAccountsSettingsPaneStatics2 IStatics2_iface;
    IAccountsSettingsPaneStatics3 IStatics3_iface;
    IAccountsSettingsPaneInterop IInterop_iface;
    LONG ref;
};

static inline struct pane_statics *impl_from_pane_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct pane_statics, IActivationFactory_iface );
}

static HRESULT WINAPI psf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct pane_statics *impl = impl_from_pane_factory( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAccountsSettingsPaneStatics ))
    {
        *out = &impl->IStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAccountsSettingsPaneStatics2 ))
    {
        *out = &impl->IStatics2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAccountsSettingsPaneStatics3 ))
    {
        *out = &impl->IStatics3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAccountsSettingsPaneInterop ))
    {
        *out = &impl->IInterop_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI psf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_pane_factory( iface )->ref ); }
static ULONG WINAPI psf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_pane_factory( iface )->ref ); }

static HRESULT WINAPI psf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 5 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IAccountsSettingsPaneStatics;
    arr[2] = IID_IAccountsSettingsPaneStatics2;
    arr[3] = IID_IAccountsSettingsPaneStatics3;
    arr[4] = IID_IAccountsSettingsPaneInterop;
    *count = 5;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI psf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane ), name );
}

static HRESULT WINAPI psf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI psf_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl psf_vtbl =
{
    psf_QueryInterface, psf_AddRef, psf_Release,
    psf_GetIids, psf_GetRuntimeClassName, psf_GetTrustLevel,
    psf_ActivateInstance,
};

DEFINE_IINSPECTABLE_( ps1, IAccountsSettingsPaneStatics, struct pane_statics,
                      impl_from_ps1, IStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ps1_GetForCurrentView( IAccountsSettingsPaneStatics *iface, IAccountsSettingsPane **current )
{
    struct accounts_pane *pane;
    HRESULT hr;
    TRACE( "iface %p, current %p.\n", iface, current );
    if (!current) return E_INVALIDARG;
    *current = NULL;
    hr = get_or_create_current_pane( &pane );
    if (SUCCEEDED(hr)) *current = &pane->IAccountsSettingsPane_iface;
    return hr;
}

static HRESULT WINAPI ps1_Show( IAccountsSettingsPaneStatics *iface )
{
    TRACE( "iface %p.\n", iface );
    return dispatch_commands_requested( NULL, NULL );
}

static const struct IAccountsSettingsPaneStaticsVtbl ps1_vtbl =
{
    ps1_QueryInterface, ps1_AddRef, ps1_Release,
    ps1_GetIids, ps1_GetRuntimeClassName, ps1_GetTrustLevel,
    ps1_GetForCurrentView, ps1_Show,
};

DEFINE_IINSPECTABLE_( ps2, IAccountsSettingsPaneStatics2, struct pane_statics,
                      impl_from_ps2, IStatics2_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ps2_ShowManageAccountsAsync( IAccountsSettingsPaneStatics2 *iface, IAsyncAction **async_info )
{
    TRACE( "iface %p, async_info %p.\n", iface, async_info );
    if (!async_info) return E_INVALIDARG;
    return dispatch_commands_requested( NULL, async_info );
}

static HRESULT WINAPI ps2_ShowAddAccountAsync( IAccountsSettingsPaneStatics2 *iface, IAsyncAction **async_info )
{
    TRACE( "iface %p, async_info %p.\n", iface, async_info );
    if (!async_info) return E_INVALIDARG;
    return dispatch_commands_requested( NULL, async_info );
}

static const struct IAccountsSettingsPaneStatics2Vtbl ps2_vtbl =
{
    ps2_QueryInterface, ps2_AddRef, ps2_Release,
    ps2_GetIids, ps2_GetRuntimeClassName, ps2_GetTrustLevel,
    ps2_ShowManageAccountsAsync, ps2_ShowAddAccountAsync,
};

DEFINE_IINSPECTABLE_( ps3, IAccountsSettingsPaneStatics3, struct pane_statics,
                      impl_from_ps3, IStatics3_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ps3_ShowManageAccountsForUserAsync( IAccountsSettingsPaneStatics3 *iface, IUser *user, IAsyncAction **op )
{
    TRACE( "iface %p, user %p, op %p.\n", iface, user, op );
    if (!op) return E_INVALIDARG;
    return dispatch_commands_requested( user, op );
}

static HRESULT WINAPI ps3_ShowAddAccountForUserAsync( IAccountsSettingsPaneStatics3 *iface, IUser *user, IAsyncAction **op )
{
    TRACE( "iface %p, user %p, op %p.\n", iface, user, op );
    if (!op) return E_INVALIDARG;
    return dispatch_commands_requested( user, op );
}

static const struct IAccountsSettingsPaneStatics3Vtbl ps3_vtbl =
{
    ps3_QueryInterface, ps3_AddRef, ps3_Release,
    ps3_GetIids, ps3_GetRuntimeClassName, ps3_GetTrustLevel,
    ps3_ShowManageAccountsForUserAsync, ps3_ShowAddAccountForUserAsync,
};

DEFINE_IINSPECTABLE_( ps_interop, IAccountsSettingsPaneInterop, struct pane_statics,
                      impl_from_ps_interop, IInterop_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ps_interop_GetForWindow( IAccountsSettingsPaneInterop *iface, HWND app_window, REFIID riid, void **out )
{
    struct accounts_pane *pane;
    HRESULT hr;
    TRACE( "app_window %p, riid %s, out %p.\n", app_window, debugstr_guid( riid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    hr = get_or_create_pane_for_window( app_window, &pane );
    if (FAILED(hr)) return hr;
    hr = IAccountsSettingsPane_QueryInterface( &pane->IAccountsSettingsPane_iface, riid, out );
    IAccountsSettingsPane_Release( &pane->IAccountsSettingsPane_iface );
    return hr;
}

static HRESULT WINAPI ps_interop_ShowManageAccountsForWindowAsync( IAccountsSettingsPaneInterop *iface, HWND app_window, REFIID riid, void **out )
{
    IAsyncAction *action = NULL;
    HRESULT hr;
    TRACE( "app_window %p, riid %s, out %p.\n", app_window, debugstr_guid( riid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    hr = dispatch_commands_requested_for_window( NULL, app_window, &action );
    if (FAILED(hr)) return hr;
    hr = IAsyncAction_QueryInterface( action, riid, out );
    IAsyncAction_Release( action );
    return hr;
}

static HRESULT WINAPI ps_interop_ShowAddAccountForWindowAsync( IAccountsSettingsPaneInterop *iface, HWND app_window, REFIID riid, void **out )
{
    IAsyncAction *action = NULL;
    HRESULT hr;
    TRACE( "app_window %p, riid %s, out %p.\n", app_window, debugstr_guid( riid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    hr = dispatch_commands_requested_for_window( NULL, app_window, &action );
    if (FAILED(hr)) return hr;
    hr = IAsyncAction_QueryInterface( action, riid, out );
    IAsyncAction_Release( action );
    return hr;
}

static const struct IAccountsSettingsPaneInteropVtbl ps_interop_vtbl =
{
    ps_interop_QueryInterface, ps_interop_AddRef, ps_interop_Release,
    ps_interop_GetIids, ps_interop_GetRuntimeClassName, ps_interop_GetTrustLevel,
    ps_interop_GetForWindow,
    ps_interop_ShowManageAccountsForWindowAsync,
    ps_interop_ShowAddAccountForWindowAsync,
};

static struct pane_statics pane_statics_impl =
{
    {&psf_vtbl},
    {&ps1_vtbl},
    {&ps2_vtbl},
    {&ps3_vtbl},
    {&ps_interop_vtbl},
    1,
};

IActivationFactory *accounts_settings_pane_factory = &pane_statics_impl.IActivationFactory_iface;
