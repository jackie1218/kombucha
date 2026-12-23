/* WinRT Windows.UI.Xaml ItemsControl, Selector, ListView, GridView, ComboBox & ContentDialog
 *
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

#include "controls_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * ItemCollection (IObservableVector<IInspectable*>, IVector<IInspectable*>)
 * ============================================================================ */
struct xaml_vcea
{
    IVectorChangedEventArgs IVectorChangedEventArgs_iface;
    LONG ref;
    CollectionChange change;
    UINT32 index;
};
static inline struct xaml_vcea *vcea_from( IVectorChangedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_vcea, IVectorChangedEventArgs_iface ); }
static HRESULT WINAPI vcea_QI( IVectorChangedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IVectorChangedEventArgs ))
    { *o = i; InterlockedIncrement( &vcea_from( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI vcea_AddRef( IVectorChangedEventArgs *i ) { return InterlockedIncrement( &vcea_from( i )->ref ); }
static ULONG WINAPI vcea_Release( IVectorChangedEventArgs *i )
{ struct xaml_vcea *a = vcea_from( i ); ULONG ref = InterlockedDecrement( &a->ref ); if (!ref) free( a ); return ref; }
static HRESULT WINAPI vcea_GetIids( IVectorChangedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI vcea_GetRuntimeClassName( IVectorChangedEventArgs *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI vcea_GetTrustLevel( IVectorChangedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI vcea_get_CollectionChange( IVectorChangedEventArgs *i, CollectionChange *v ) { *v = vcea_from( i )->change; return S_OK; }
static HRESULT WINAPI vcea_get_Index( IVectorChangedEventArgs *i, UINT32 *v ) { *v = vcea_from( i )->index; return S_OK; }
static const IVectorChangedEventArgsVtbl vcea_vtbl =
{ vcea_QI, vcea_AddRef, vcea_Release, vcea_GetIids, vcea_GetRuntimeClassName, vcea_GetTrustLevel, vcea_get_CollectionChange, vcea_get_Index };

struct xaml_insp_iter
{
    IIterator_IInspectable iter_iface;
    LONG ref;
    IInspectable **items;
    UINT32 count;
    UINT32 idx;
};
static inline struct xaml_insp_iter *iiter_from( IIterator_IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_insp_iter, iter_iface ); }
static HRESULT WINAPI iiter_QI( IIterator_IInspectable *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IIterator_IInspectable ))
    { *o = i; InterlockedIncrement( &iiter_from( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI iiter_AddRef( IIterator_IInspectable *i ) { return InterlockedIncrement( &iiter_from( i )->ref ); }
static ULONG WINAPI iiter_Release( IIterator_IInspectable *i )
{
    struct xaml_insp_iter *it = iiter_from( i ); ULONG ref = InterlockedDecrement( &it->ref );
    if (!ref) { UINT32 k; for (k = 0; k < it->count; k++) if (it->items[k]) IInspectable_Release( it->items[k] ); free( it->items ); free( it ); }
    return ref;
}
static HRESULT WINAPI iiter_GetIids( IIterator_IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI iiter_GetRuntimeClassName( IIterator_IInspectable *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI iiter_GetTrustLevel( IIterator_IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI iiter_get_Current( IIterator_IInspectable *i, IInspectable **v )
{ struct xaml_insp_iter *it = iiter_from( i ); if (it->idx >= it->count) { *v = NULL; return E_BOUNDS; } return xaml_return_iface( it->items[it->idx], (void **)v ); }
static HRESULT WINAPI iiter_get_HasCurrent( IIterator_IInspectable *i, boolean *v ) { *v = (iiter_from( i )->idx < iiter_from( i )->count); return S_OK; }
static HRESULT WINAPI iiter_MoveNext( IIterator_IInspectable *i, boolean *v )
{ struct xaml_insp_iter *it = iiter_from( i ); if (it->idx < it->count) it->idx++; *v = (it->idx < it->count); return S_OK; }
static HRESULT WINAPI iiter_GetMany( IIterator_IInspectable *i, UINT32 cap, IInspectable **items, UINT32 *a )
{
    struct xaml_insp_iter *it = iiter_from( i ); UINT32 n = 0;
    while (n < cap && it->idx < it->count) { items[n] = it->items[it->idx++]; if (items[n]) IInspectable_AddRef( items[n] ); n++; }
    *a = n; return S_OK;
}
static const IIterator_IInspectableVtbl iiter_vtbl =
{ iiter_QI, iiter_AddRef, iiter_Release, iiter_GetIids, iiter_GetRuntimeClassName, iiter_GetTrustLevel, iiter_get_Current, iiter_get_HasCurrent, iiter_MoveNext, iiter_GetMany };

struct xaml_item_collection
{
    IObservableVector_IInspectable obs_iface;
    IVector_IInspectable vec_iface;
    IVectorView_IInspectable view_iface;
    IIterable_IInspectable iter_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct xaml_generic_weak_ref *weak_ref;
    LONG ref;
    IInspectable **items;
    UINT32 count;
    UINT32 cap;
    struct xaml_event_list ev_changed;
};

static inline struct xaml_item_collection *icoll_from_obs( IObservableVector_IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_item_collection, obs_iface ); }

static void icoll_fire_changed( struct xaml_item_collection *c, CollectionChange ch, UINT32 idx )
{
    struct xaml_vcea *a;
    if (list_empty( &c->ev_changed.handlers )) return;
    a = calloc( 1, sizeof(*a) );
    if (!a) return;
    a->IVectorChangedEventArgs_iface.lpVtbl = &vcea_vtbl;
    a->ref = 1;
    a->change = ch;
    a->index = idx;
    xaml_ctrl_fire_event_handler( &c->ev_changed, (IInspectable *)&c->obs_iface, (IInspectable *)&a->IVectorChangedEventArgs_iface );
    IVectorChangedEventArgs_Release( &a->IVectorChangedEventArgs_iface );
}

static HRESULT WINAPI icoll_obs_QI( IObservableVector_IInspectable *i, REFIID r, void **o )
{
    struct xaml_item_collection *c = icoll_from_obs( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IObservableVector_IInspectable ))
    { *o = &c->obs_iface; InterlockedIncrement( &c->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IVector_IInspectable ))     { *o = &c->vec_iface; InterlockedIncrement( &c->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IVectorView_IInspectable )) { *o = &c->view_iface; InterlockedIncrement( &c->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_IInspectable ))   { *o = &c->iter_iface; InterlockedIncrement( &c->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IWeakReferenceSource ))     { *o = &c->IWeakReferenceSource_iface; InterlockedIncrement( &c->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI icoll_obs_AddRef( IObservableVector_IInspectable *i ) { return InterlockedIncrement( &icoll_from_obs( i )->ref ); }
static ULONG WINAPI icoll_obs_Release( IObservableVector_IInspectable *i )
{
    struct xaml_item_collection *c = icoll_from_obs( i ); ULONG ref = InterlockedDecrement( &c->ref );
    if (!ref)
    {
        UINT32 k;
        xaml_generic_weak_ref_invalidate( &c->weak_ref );
        for (k = 0; k < c->count; k++) if (c->items[k]) IInspectable_Release( c->items[k] );
        free( c->items );
        xaml_event_list_destroy( &c->ev_changed );
        free( c );
    }
    return ref;
}
static HRESULT WINAPI icoll_obs_GetIids( IObservableVector_IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI icoll_obs_GetRuntimeClassName( IObservableVector_IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_ItemCollection, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_ItemCollection ), n ); }
static HRESULT WINAPI icoll_obs_GetTrustLevel( IObservableVector_IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI icoll_obs_add_VectorChanged( IObservableVector_IInspectable *i, __FIVectorChangedEventHandler_1_IInspectable *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &icoll_from_obs( i )->ev_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI icoll_obs_remove_VectorChanged( IObservableVector_IInspectable *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &icoll_from_obs( i )->ev_changed, t ); }
static const IObservableVector_IInspectableVtbl icoll_obs_vtbl =
{ icoll_obs_QI, icoll_obs_AddRef, icoll_obs_Release, icoll_obs_GetIids, icoll_obs_GetRuntimeClassName, icoll_obs_GetTrustLevel, icoll_obs_add_VectorChanged, icoll_obs_remove_VectorChanged };

DEFINE_IINSPECTABLE_( icoll_vec, IVector_IInspectable, struct xaml_item_collection, icoll_from_vec, vec_iface, &impl->obs_iface )
static HRESULT WINAPI icoll_vec_GetAt( IVector_IInspectable *i, UINT32 idx, IInspectable **v )
{ struct xaml_item_collection *c = icoll_from_vec( i ); if (idx >= c->count) { *v = NULL; return E_BOUNDS; } return xaml_return_iface( c->items[idx], (void **)v ); }
static HRESULT WINAPI icoll_vec_get_Size( IVector_IInspectable *i, UINT32 *v ) { *v = icoll_from_vec( i )->count; return S_OK; }
static HRESULT WINAPI icoll_vec_GetView( IVector_IInspectable *i, IVectorView_IInspectable **v )
{ struct xaml_item_collection *c = icoll_from_vec( i ); *v = &c->view_iface; InterlockedIncrement( &c->ref ); return S_OK; }
static HRESULT WINAPI icoll_vec_IndexOf( IVector_IInspectable *i, IInspectable *el, UINT32 *idx, BOOLEAN *f )
{ struct xaml_item_collection *c = icoll_from_vec( i ); UINT32 k; *idx = 0; *f = FALSE; for (k = 0; k < c->count; k++) if (c->items[k] == el) { *idx = k; *f = TRUE; return S_OK; } return S_OK; }
static HRESULT WINAPI icoll_vec_SetAt( IVector_IInspectable *i, UINT32 idx, IInspectable *el )
{ struct xaml_item_collection *c = icoll_from_vec( i ); if (idx >= c->count) return E_BOUNDS; xaml_replace_iface( (void **)&c->items[idx], el ); icoll_fire_changed( c, CollectionChange_ItemChanged, idx ); return S_OK; }
static HRESULT WINAPI icoll_vec_InsertAt( IVector_IInspectable *i, UINT32 idx, IInspectable *el )
{
    struct xaml_item_collection *c = icoll_from_vec( i ); if (idx > c->count) return E_BOUNDS;
    if (c->count >= c->cap) { UINT32 nc = c->cap ? c->cap * 2 : 8; IInspectable **a = realloc( c->items, nc * sizeof(*a) ); if (!a) return E_OUTOFMEMORY; c->items = a; c->cap = nc; }
    if (idx < c->count) memmove( &c->items[idx + 1], &c->items[idx], (c->count - idx) * sizeof(*c->items) );
    c->items[idx] = el; if (el) IInspectable_AddRef( el ); c->count++;
    icoll_fire_changed( c, CollectionChange_ItemInserted, idx );
    return S_OK;
}
static HRESULT WINAPI icoll_vec_RemoveAt( IVector_IInspectable *i, UINT32 idx )
{
    struct xaml_item_collection *c = icoll_from_vec( i ); if (idx >= c->count) return E_BOUNDS;
    if (c->items[idx]) IInspectable_Release( c->items[idx] );
    if (idx + 1 < c->count) memmove( &c->items[idx], &c->items[idx + 1], (c->count - idx - 1) * sizeof(*c->items) );
    c->count--;
    icoll_fire_changed( c, CollectionChange_ItemRemoved, idx );
    return S_OK;
}
static HRESULT WINAPI icoll_vec_Append( IVector_IInspectable *i, IInspectable *el ) { return icoll_vec_InsertAt( i, icoll_from_vec( i )->count, el ); }
static HRESULT WINAPI icoll_vec_RemoveAtEnd( IVector_IInspectable *i ) { struct xaml_item_collection *c = icoll_from_vec( i ); if (!c->count) return E_BOUNDS; return icoll_vec_RemoveAt( i, c->count - 1 ); }
static HRESULT WINAPI icoll_vec_Clear( IVector_IInspectable *i )
{ struct xaml_item_collection *c = icoll_from_vec( i ); UINT32 k; for (k = 0; k < c->count; k++) if (c->items[k]) IInspectable_Release( c->items[k] ); c->count = 0; icoll_fire_changed( c, CollectionChange_Reset, 0 ); return S_OK; }
static HRESULT WINAPI icoll_vec_GetMany( IVector_IInspectable *i, UINT32 s, UINT32 cap, IInspectable **items, UINT32 *a )
{ struct xaml_item_collection *c = icoll_from_vec( i ); UINT32 n = 0; while (n < cap && s + n < c->count) { items[n] = c->items[s + n]; if (items[n]) IInspectable_AddRef( items[n] ); n++; } *a = n; return S_OK; }
static HRESULT WINAPI icoll_vec_ReplaceAll( IVector_IInspectable *i, UINT32 cnt, IInspectable **items )
{ UINT32 k; icoll_vec_Clear( i ); for (k = 0; k < cnt; k++) icoll_vec_Append( i, items[k] ); return S_OK; }
static const IVector_IInspectableVtbl icoll_vec_vtbl =
{
    icoll_vec_QueryInterface, icoll_vec_AddRef, icoll_vec_Release, icoll_vec_GetIids, icoll_vec_GetRuntimeClassName, icoll_vec_GetTrustLevel,
    icoll_vec_GetAt, icoll_vec_get_Size, icoll_vec_GetView, icoll_vec_IndexOf, icoll_vec_SetAt,
    icoll_vec_InsertAt, icoll_vec_RemoveAt, icoll_vec_Append, icoll_vec_RemoveAtEnd, icoll_vec_Clear, icoll_vec_GetMany, icoll_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_( icoll_vv, IVectorView_IInspectable, struct xaml_item_collection, icoll_from_vv, view_iface, &impl->obs_iface )
static HRESULT WINAPI icoll_vv_GetAt( IVectorView_IInspectable *i, UINT32 idx, IInspectable **v ) { return icoll_vec_GetAt( &icoll_from_vv( i )->vec_iface, idx, v ); }
static HRESULT WINAPI icoll_vv_get_Size( IVectorView_IInspectable *i, UINT32 *v ) { return icoll_vec_get_Size( &icoll_from_vv( i )->vec_iface, v ); }
static HRESULT WINAPI icoll_vv_IndexOf( IVectorView_IInspectable *i, IInspectable *el, UINT32 *idx, BOOLEAN *f ) { return icoll_vec_IndexOf( &icoll_from_vv( i )->vec_iface, el, idx, f ); }
static HRESULT WINAPI icoll_vv_GetMany( IVectorView_IInspectable *i, UINT32 s, UINT32 cap, IInspectable **items, UINT32 *a ) { return icoll_vec_GetMany( &icoll_from_vv( i )->vec_iface, s, cap, items, a ); }
static const IVectorView_IInspectableVtbl icoll_vv_vtbl =
{ icoll_vv_QueryInterface, icoll_vv_AddRef, icoll_vv_Release, icoll_vv_GetIids, icoll_vv_GetRuntimeClassName, icoll_vv_GetTrustLevel, icoll_vv_GetAt, icoll_vv_get_Size, icoll_vv_IndexOf, icoll_vv_GetMany };

DEFINE_IINSPECTABLE_( icoll_ib, IIterable_IInspectable, struct xaml_item_collection, icoll_from_ib, iter_iface, &impl->obs_iface )
static HRESULT WINAPI icoll_ib_First( IIterable_IInspectable *i, IIterator_IInspectable **v )
{
    struct xaml_item_collection *c = icoll_from_ib( i ); struct xaml_insp_iter *it = calloc( 1, sizeof(*it) ); UINT32 k;
    if (!it) return E_OUTOFMEMORY;
    it->iter_iface.lpVtbl = &iiter_vtbl; it->ref = 1; it->count = c->count;
    if (c->count) { it->items = calloc( c->count, sizeof(*it->items) ); for (k = 0; k < c->count; k++) { it->items[k] = c->items[k]; if (it->items[k]) IInspectable_AddRef( it->items[k] ); } }
    *v = &it->iter_iface; return S_OK;
}
static const IIterable_IInspectableVtbl icoll_ib_vtbl =
{ icoll_ib_QueryInterface, icoll_ib_AddRef, icoll_ib_Release, icoll_ib_GetIids, icoll_ib_GetRuntimeClassName, icoll_ib_GetTrustLevel, icoll_ib_First };

static HRESULT WINAPI icoll_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return icoll_obs_QI( &CONTAINING_RECORD( i, struct xaml_item_collection, IWeakReferenceSource_iface )->obs_iface, r, o ); }
static ULONG WINAPI icoll_wrs_AddRef( IWeakReferenceSource *i )
{ return icoll_obs_AddRef( &CONTAINING_RECORD( i, struct xaml_item_collection, IWeakReferenceSource_iface )->obs_iface ); }
static ULONG WINAPI icoll_wrs_Release( IWeakReferenceSource *i )
{ return icoll_obs_Release( &CONTAINING_RECORD( i, struct xaml_item_collection, IWeakReferenceSource_iface )->obs_iface ); }
static HRESULT WINAPI icoll_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct xaml_item_collection *c = CONTAINING_RECORD( i, struct xaml_item_collection, IWeakReferenceSource_iface );
    return xaml_generic_weak_ref_get( &c->weak_ref, (IUnknown *)&c->obs_iface, wr );
}
static const IWeakReferenceSourceVtbl icoll_wrs_vtbl =
{ icoll_wrs_QI, icoll_wrs_AddRef, icoll_wrs_Release, icoll_wrs_GetWeakReference };

HRESULT xaml_item_collection_create( IObservableVector_IInspectable **out )
{
    struct xaml_item_collection *c;
    if (!out) return E_POINTER;
    c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    c->obs_iface.lpVtbl = &icoll_obs_vtbl;
    c->vec_iface.lpVtbl = &icoll_vec_vtbl;
    c->view_iface.lpVtbl = &icoll_vv_vtbl;
    c->iter_iface.lpVtbl = &icoll_ib_vtbl;
    c->IWeakReferenceSource_iface.lpVtbl = &icoll_wrs_vtbl;
    c->ref = 1;
    xaml_event_list_init( &c->ev_changed );
    *out = &c->obs_iface;
    return S_OK;
}

/* ============================================================================
 * SelectionChangedEventArgs
 * ============================================================================ */
struct xaml_sel_changed_args
{
    IInspectable inner;
    ISelectionChangedEventArgs ISelectionChangedEventArgs_iface;
    IInspectable *outer;
    LONG ref;
    IVector_IInspectable *added;
    IVector_IInspectable *removed;
};
static inline struct xaml_sel_changed_args *sca_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_sel_changed_args, inner ); }
static HRESULT WINAPI sca_in_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_sel_changed_args *a = sca_from_inner( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &a->inner; InterlockedIncrement( &a->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_ISelectionChangedEventArgs )) { *o = &a->ISelectionChangedEventArgs_iface; IInspectable_AddRef( a->outer ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI sca_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &sca_from_inner( i )->ref ); }
static ULONG WINAPI sca_in_Release( IInspectable *i )
{
    struct xaml_sel_changed_args *a = sca_from_inner( i ); ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref) { if (a->added) IVector_IInspectable_Release( a->added ); if (a->removed) IVector_IInspectable_Release( a->removed ); free( a ); }
    return ref;
}
static HRESULT WINAPI sca_in_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI sca_in_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_SelectionChangedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_SelectionChangedEventArgs ), n ); }
static HRESULT WINAPI sca_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl sca_in_vtbl = { sca_in_QI, sca_in_AddRef, sca_in_Release, sca_in_GetIids, sca_in_GetRuntimeClassName, sca_in_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( sca, ISelectionChangedEventArgs, struct xaml_sel_changed_args, impl )
static HRESULT WINAPI sca_get_AddedItems( ISelectionChangedEventArgs *i, IVector_IInspectable **v ) { return xaml_return_iface( impl_from_ISelectionChangedEventArgs( i )->added, (void **)v ); }
static HRESULT WINAPI sca_get_RemovedItems( ISelectionChangedEventArgs *i, IVector_IInspectable **v ) { return xaml_return_iface( impl_from_ISelectionChangedEventArgs( i )->removed, (void **)v ); }
static const ISelectionChangedEventArgsVtbl sca_vtbl =
{ sca_QueryInterface, sca_AddRef, sca_Release, sca_GetIids, sca_GetRuntimeClassName, sca_GetTrustLevel, sca_get_AddedItems, sca_get_RemovedItems };

static HRESULT sca_create( IVector_IInspectable *removed, IVector_IInspectable *added, IInspectable *outer, IInspectable **inner, ISelectionChangedEventArgs **out )
{
    struct xaml_sel_changed_args *a = calloc( 1, sizeof(*a) );
    if (!a) return E_OUTOFMEMORY;
    a->inner.lpVtbl = &sca_in_vtbl;
    a->ISelectionChangedEventArgs_iface.lpVtbl = &sca_vtbl;
    a->outer = outer ? outer : &a->inner;
    a->ref = 1;
    if (added) { a->added = added; IVector_IInspectable_AddRef( added ); }
    else { IObservableVector_IInspectable *ov = NULL; xaml_item_collection_create( &ov ); if (ov) { IObservableVector_IInspectable_QueryInterface( ov, &IID_IVector_IInspectable, (void **)&a->added ); IObservableVector_IInspectable_Release( ov ); } }
    if (removed) { a->removed = removed; IVector_IInspectable_AddRef( removed ); }
    else { IObservableVector_IInspectable *ov = NULL; xaml_item_collection_create( &ov ); if (ov) { IObservableVector_IInspectable_QueryInterface( ov, &IID_IVector_IInspectable, (void **)&a->removed ); IObservableVector_IInspectable_Release( ov ); } }
    if (inner) { *inner = &a->inner; *out = &a->ISelectionChangedEventArgs_iface; IInspectable_AddRef( a->outer ); }
    else *out = &a->ISelectionChangedEventArgs_iface;
    return S_OK;
}
struct sca_factory { IActivationFactory IActivationFactory_iface; ISelectionChangedEventArgsFactory ISelectionChangedEventArgsFactory_iface; };
static inline struct sca_factory *scaf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sca_factory, IActivationFactory_iface ); }
static HRESULT WINAPI scaf_QI( IActivationFactory *i, REFIID r, void **o )
{ struct sca_factory *f = scaf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ISelectionChangedEventArgsFactory )) { *o = &f->ISelectionChangedEventArgsFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static const IActivationFactoryVtbl scaf_vtbl = { scaf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( scaf_cf, ISelectionChangedEventArgsFactory, struct sca_factory, IActivationFactory_iface )
static HRESULT WINAPI scaf_CreateInstance( ISelectionChangedEventArgsFactory *i, IVector_IInspectable *rem, IVector_IInspectable *add, IInspectable *outer, IInspectable **inner, ISelectionChangedEventArgs **out )
{ return sca_create( rem, add, outer, inner, out ); }
static const ISelectionChangedEventArgsFactoryVtbl scaf_cf_vtbl = { scaf_cf_QueryInterface, scaf_cf_AddRef, scaf_cf_Release, scaf_cf_GetIids, scaf_cf_GetRuntimeClassName, scaf_cf_GetTrustLevel, scaf_CreateInstance };
static struct sca_factory scaf_inst = { { &scaf_vtbl }, { &scaf_cf_vtbl } };

/* ============================================================================
 * ItemsControl (Composable) + ItemsSource Materialization
 * ============================================================================ */
struct xaml_items_obs_listener
{
    INotifyCollectionChangedEventHandler ncc_iface;
    IBindableVectorChangedEventHandler bov_iface;
    __FIVectorChangedEventHandler_1_IInspectable ov_iface;
    LONG ref;
    struct xaml_items_control *owner;
    INotifyCollectionChanged *ncc_src;
    EventRegistrationToken ncc_tok;
    IBindableObservableVector *bov_src;
    EventRegistrationToken bov_tok;
    IObservableVector_IInspectable *ov_src;
    EventRegistrationToken ov_tok;
};

static void ic_sync_items( struct xaml_items_control *c );
static BOOL items_has_hooks( struct xaml_uielement *elem, const struct xaml_vtable_hooks *target );

static void ic_on_collection_changed( struct xaml_items_control *c )
{
    if (!c) return;
    if (c->ctrl.fe.ui.obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX)
    {
        xaml_autosuggestbox_on_items_source_changed( &c->ctrl.fe.ui );
        return;
    }
    c->items_dirty = TRUE;
    ic_sync_items( c );
    xaml_uielement_invalidate_measure( &c->ctrl.fe.ui );
    xaml_uielement_invalidate_visual( &c->ctrl.fe.ui );
}

static inline struct xaml_items_obs_listener *obs_from_ncc( INotifyCollectionChangedEventHandler *i )
{ return CONTAINING_RECORD( i, struct xaml_items_obs_listener, ncc_iface ); }
static inline struct xaml_items_obs_listener *obs_from_bov( IBindableVectorChangedEventHandler *i )
{ return CONTAINING_RECORD( i, struct xaml_items_obs_listener, bov_iface ); }
static inline struct xaml_items_obs_listener *obs_from_ov( __FIVectorChangedEventHandler_1_IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_items_obs_listener, ov_iface ); }

static HRESULT WINAPI obs_ncc_QI( INotifyCollectionChangedEventHandler *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_INotifyCollectionChangedEventHandler ))
    { *o = i; InterlockedIncrement( &obs_from_ncc( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI obs_ncc_AddRef( INotifyCollectionChangedEventHandler *i )
{ return InterlockedIncrement( &obs_from_ncc( i )->ref ); }
static ULONG WINAPI obs_ncc_Release( INotifyCollectionChangedEventHandler *i )
{
    struct xaml_items_obs_listener *l = obs_from_ncc( i );
    ULONG ref = InterlockedDecrement( &l->ref );
    if (!ref) free( l );
    return ref;
}
static HRESULT WINAPI obs_ncc_Invoke( INotifyCollectionChangedEventHandler *i, IInspectable *sender,
                                      INotifyCollectionChangedEventArgs *e )
{
    struct xaml_items_obs_listener *l = obs_from_ncc( i );
    if (l->owner) ic_on_collection_changed( l->owner );
    return S_OK;
}
static const INotifyCollectionChangedEventHandlerVtbl obs_ncc_vtbl =
{ obs_ncc_QI, obs_ncc_AddRef, obs_ncc_Release, obs_ncc_Invoke };

static HRESULT WINAPI obs_bov_QI( IBindableVectorChangedEventHandler *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IBindableVectorChangedEventHandler ))
    { *o = i; InterlockedIncrement( &obs_from_bov( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI obs_bov_AddRef( IBindableVectorChangedEventHandler *i )
{ return InterlockedIncrement( &obs_from_bov( i )->ref ); }
static ULONG WINAPI obs_bov_Release( IBindableVectorChangedEventHandler *i )
{
    struct xaml_items_obs_listener *l = obs_from_bov( i );
    ULONG ref = InterlockedDecrement( &l->ref );
    if (!ref) free( l );
    return ref;
}
static HRESULT WINAPI obs_bov_Invoke( IBindableVectorChangedEventHandler *i, IBindableObservableVector *sender,
                                      IInspectable *e )
{
    struct xaml_items_obs_listener *l = obs_from_bov( i );
    if (l->owner) ic_on_collection_changed( l->owner );
    return S_OK;
}
static const IBindableVectorChangedEventHandlerVtbl obs_bov_vtbl =
{ obs_bov_QI, obs_bov_AddRef, obs_bov_Release, obs_bov_Invoke };

static HRESULT WINAPI obs_ov_QI( __FIVectorChangedEventHandler_1_IInspectable *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID___FIVectorChangedEventHandler_1_IInspectable ))
    { *o = i; InterlockedIncrement( &obs_from_ov( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI obs_ov_AddRef( __FIVectorChangedEventHandler_1_IInspectable *i )
{ return InterlockedIncrement( &obs_from_ov( i )->ref ); }
static ULONG WINAPI obs_ov_Release( __FIVectorChangedEventHandler_1_IInspectable *i )
{
    struct xaml_items_obs_listener *l = obs_from_ov( i );
    ULONG ref = InterlockedDecrement( &l->ref );
    if (!ref) free( l );
    return ref;
}
static HRESULT WINAPI obs_ov_Invoke( __FIVectorChangedEventHandler_1_IInspectable *i,
                                     IObservableVector_IInspectable *sender, IVectorChangedEventArgs *e )
{
    struct xaml_items_obs_listener *l = obs_from_ov( i );
    if (l->owner) ic_on_collection_changed( l->owner );
    return S_OK;
}
static const __FIVectorChangedEventHandler_1_IInspectableVtbl obs_ov_vtbl =
{ obs_ov_QI, obs_ov_AddRef, obs_ov_Release, obs_ov_Invoke };

static void ic_detach_obs_listener( struct xaml_items_control *c )
{
    struct xaml_items_obs_listener *l;
    if (!c || !c->obs_listener) return;
    l = c->obs_listener;
    c->obs_listener = NULL;
    l->owner = NULL;
    if (l->ncc_src)
    {
        INotifyCollectionChanged_remove_CollectionChanged( l->ncc_src, l->ncc_tok );
        INotifyCollectionChanged_Release( l->ncc_src );
        l->ncc_src = NULL;
    }
    if (l->bov_src)
    {
        IBindableObservableVector_remove_VectorChanged( l->bov_src, l->bov_tok );
        IBindableObservableVector_Release( l->bov_src );
        l->bov_src = NULL;
    }
    if (l->ov_src)
    {
        IObservableVector_IInspectable_remove_VectorChanged( l->ov_src, l->ov_tok );
        IObservableVector_IInspectable_Release( l->ov_src );
        l->ov_src = NULL;
    }
    obs_ncc_Release( &l->ncc_iface );
}

static void ic_attach_obs_listener( struct xaml_items_control *c, IInspectable *src )
{
    struct xaml_items_obs_listener *l;
    INotifyCollectionChanged *ncc = NULL;
    IBindableObservableVector *bov = NULL;
    IObservableVector_IInspectable *ov = NULL;

    ic_detach_obs_listener( c );
    if (!c || !src) return;

    IInspectable_QueryInterface( src, &IID_INotifyCollectionChanged, (void **)&ncc );
    if (!ncc)
        IInspectable_QueryInterface( src, &IID_IBindableObservableVector, (void **)&bov );
    if (!ncc && !bov)
        IInspectable_QueryInterface( src, &IID_IObservableVector_IInspectable, (void **)&ov );
    if (!ncc && !bov && !ov) return;

    l = calloc( 1, sizeof(*l) );
    if (!l)
    {
        if (ncc) INotifyCollectionChanged_Release( ncc );
        if (bov) IBindableObservableVector_Release( bov );
        if (ov)  IObservableVector_IInspectable_Release( ov );
        return;
    }
    l->ncc_iface.lpVtbl = &obs_ncc_vtbl;
    l->bov_iface.lpVtbl = &obs_bov_vtbl;
    l->ov_iface.lpVtbl  = &obs_ov_vtbl;
    l->ref = 1;
    l->owner = c;
    c->obs_listener = l;

    if (ncc)
    {
        if (SUCCEEDED(INotifyCollectionChanged_add_CollectionChanged( ncc, &l->ncc_iface, &l->ncc_tok )))
            l->ncc_src = ncc;
        else
            INotifyCollectionChanged_Release( ncc );
    }
    else if (bov)
    {
        if (SUCCEEDED(IBindableObservableVector_add_VectorChanged( bov, &l->bov_iface, &l->bov_tok )))
            l->bov_src = bov;
        else
            IBindableObservableVector_Release( bov );
    }
    else if (ov)
    {
        if (SUCCEEDED(IObservableVector_IInspectable_add_VectorChanged( ov, &l->ov_iface, &l->ov_tok )))
            l->ov_src = ov;
        else
            IObservableVector_IInspectable_Release( ov );
    }
}

static struct xaml_uielement *ic_find_items_presenter( struct xaml_uielement *root, UINT32 depth )
{
    UINT32 i;
    if (!root || depth > 24) return NULL;
    if (root->obj.class_id == XAML_CLASS_ITEMS_PRESENTER) return root;
    for (i = 0; i < root->children_count; i++)
    {
        struct xaml_uielement *found = ic_find_items_presenter( root->children[i], depth + 1 );
        if (found) return found;
    }
    return NULL;
}

static UINT32 ic_collect_source_items( IInspectable *src, IInspectable **buf, UINT32 max_items )
{
    UINT32 n = 0, sz = 0, i;
    IBindableVector *bv = NULL;
    IVector_IInspectable *iv = NULL;
    IBindableVectorView *bvv = NULL;
    IVectorView_IInspectable *ivv = NULL;
    IBindableIterable *bi = NULL;
    IIterable_IInspectable *ii = NULL;

    if (!src || !buf || !max_items) return 0;

    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IBindableVector, (void **)&bv )) && bv)
    {
        if (SUCCEEDED(IBindableVector_get_Size( bv, &sz )))
        {
            if (sz > max_items) sz = max_items;
            for (i = 0; i < sz; i++)
            {
                IInspectable *item = NULL;
                if (SUCCEEDED(IBindableVector_GetAt( bv, i, &item )))
                    buf[n++] = item;
            }
        }
        IBindableVector_Release( bv );
        return n;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IVector_IInspectable, (void **)&iv )) && iv)
    {
        if (SUCCEEDED(IVector_IInspectable_get_Size( iv, &sz )))
        {
            if (sz > max_items) sz = max_items;
            for (i = 0; i < sz; i++)
            {
                IInspectable *item = NULL;
                if (SUCCEEDED(IVector_IInspectable_GetAt( iv, i, &item )))
                    buf[n++] = item;
            }
        }
        IVector_IInspectable_Release( iv );
        return n;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IBindableVectorView, (void **)&bvv )) && bvv)
    {
        if (SUCCEEDED(IBindableVectorView_get_Size( bvv, &sz )))
        {
            if (sz > max_items) sz = max_items;
            for (i = 0; i < sz; i++)
            {
                IInspectable *item = NULL;
                if (SUCCEEDED(IBindableVectorView_GetAt( bvv, i, &item )))
                    buf[n++] = item;
            }
        }
        IBindableVectorView_Release( bvv );
        return n;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IVectorView_IInspectable, (void **)&ivv )) && ivv)
    {
        if (SUCCEEDED(IVectorView_IInspectable_get_Size( ivv, &sz )))
        {
            if (sz > max_items) sz = max_items;
            for (i = 0; i < sz; i++)
            {
                IInspectable *item = NULL;
                if (SUCCEEDED(IVectorView_IInspectable_GetAt( ivv, i, &item )))
                    buf[n++] = item;
            }
        }
        IVectorView_IInspectable_Release( ivv );
        return n;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IBindableIterable, (void **)&bi )) && bi)
    {
        IBindableIterator *it = NULL;
        if (SUCCEEDED(IBindableIterable_First( bi, &it )) && it)
        {
            boolean has = FALSE;
            while (n < max_items && SUCCEEDED(IBindableIterator_get_HasCurrent( it, &has )) && has)
            {
                IInspectable *item = NULL;
                if (SUCCEEDED(IBindableIterator_get_Current( it, &item )))
                    buf[n++] = item;
                if (FAILED(IBindableIterator_MoveNext( it, &has )) || !has) break;
            }
            IBindableIterator_Release( it );
        }
        IBindableIterable_Release( bi );
        return n;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IIterable_IInspectable, (void **)&ii )) && ii)
    {
        IIterator_IInspectable *it = NULL;
        if (SUCCEEDED(IIterable_IInspectable_First( ii, &it )) && it)
        {
            boolean has = FALSE;
            while (n < max_items && SUCCEEDED(IIterator_IInspectable_get_HasCurrent( it, &has )) && has)
            {
                IInspectable *item = NULL;
                if (SUCCEEDED(IIterator_IInspectable_get_Current( it, &item )))
                    buf[n++] = item;
                if (FAILED(IIterator_IInspectable_MoveNext( it, &has )) || !has) break;
            }
            IIterator_IInspectable_Release( it );
        }
        IIterable_IInspectable_Release( ii );
        return n;
    }
    return 0;
}

UINT32 xaml_items_source_count( IInspectable *src )
{
    UINT32 sz = 0;
    IBindableVector *bv = NULL;
    IVector_IInspectable *iv = NULL;
    IBindableVectorView *bvv = NULL;
    IVectorView_IInspectable *ivv = NULL;
    IBindableIterable *bi = NULL;
    IIterable_IInspectable *ii = NULL;

    if (!src) return 0;
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IBindableVector, (void **)&bv )) && bv)
    {
        IBindableVector_get_Size( bv, &sz );
        IBindableVector_Release( bv );
        return sz;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IVector_IInspectable, (void **)&iv )) && iv)
    {
        IVector_IInspectable_get_Size( iv, &sz );
        IVector_IInspectable_Release( iv );
        return sz;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IBindableVectorView, (void **)&bvv )) && bvv)
    {
        IBindableVectorView_get_Size( bvv, &sz );
        IBindableVectorView_Release( bvv );
        return sz;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IVectorView_IInspectable, (void **)&ivv )) && ivv)
    {
        IVectorView_IInspectable_get_Size( ivv, &sz );
        IVectorView_IInspectable_Release( ivv );
        return sz;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IBindableIterable, (void **)&bi )) && bi)
    {
        IBindableIterator *it = NULL;
        if (SUCCEEDED(IBindableIterable_First( bi, &it )) && it)
        {
            boolean has = FALSE;
            if (SUCCEEDED(IBindableIterator_get_HasCurrent( it, &has )) && has) sz = 1;
            IBindableIterator_Release( it );
        }
        IBindableIterable_Release( bi );
        return sz;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( src, &IID_IIterable_IInspectable, (void **)&ii )) && ii)
    {
        IIterator_IInspectable *it = NULL;
        if (SUCCEEDED(IIterable_IInspectable_First( ii, &it )) && it)
        {
            boolean has = FALSE;
            if (SUCCEEDED(IIterator_IInspectable_get_HasCurrent( it, &has )) && has) sz = 1;
            IIterator_IInspectable_Release( it );
        }
        IIterable_IInspectable_Release( ii );
        return sz;
    }
    return 0;
}

static void ic_sync_items( struct xaml_items_control *c )
{
    IInspectable *collected[64];
    UINT32 count = 0, i;
    struct xaml_uielement *host = NULL;
    struct xaml_uielement *panel_u = NULL;
    IVector_UIElement *panel_children = NULL;
    BOOL is_selector;

    if (!c) return;
    if (c->ctrl.fe.ui.obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX ||
        c->ctrl.fe.ui.obj.class_id == XAML_CLASS_COMBO_BOX)
        return;

    if (c->items_source)
        count = ic_collect_source_items( c->items_source, collected, ARRAY_SIZE( collected ) );
    else if (c->items)
        count = ic_collect_source_items( (IInspectable *)c->items, collected, ARRAY_SIZE( collected ) );

    /* Keep c->items mirrored to ItemsSource for SelectedIndex / Count lookups */
    if (c->items_source)
    {
        IVector_IInspectable *vec = NULL;
        if (!c->items) xaml_item_collection_create( &c->items );
        if (c->items && SUCCEEDED(IObservableVector_IInspectable_QueryInterface( c->items, &IID_IVector_IInspectable, (void **)&vec )) && vec)
        {
            IVector_IInspectable_Clear( vec );
            for (i = 0; i < count; i++)
                IVector_IInspectable_Append( vec, collected[i] );
            IVector_IInspectable_Release( vec );
        }
    }

    if (c->ctrl.template_root)
        host = ic_find_items_presenter( c->ctrl.template_root, 0 );
    if (!host && !c->ctrl.template_root)
        host = &c->ctrl.fe.ui;
    if (!host)
    {
        for (i = 0; i < count; i++) if (collected[i]) IInspectable_Release( collected[i] );
        return;
    }

    if (!c->items_panel_root)
    {
        IInspectable *sp_insp = NULL;
        if (SUCCEEDED(xaml_activate_type_by_name( RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, &sp_insp )) && sp_insp)
        {
            IInspectable_QueryInterface( sp_insp, &IID_IPanel, (void **)&c->items_panel_root );
            IInspectable_Release( sp_insp );
        }
    }
    if (!c->items_panel_root)
    {
        for (i = 0; i < count; i++) if (collected[i]) IInspectable_Release( collected[i] );
        return;
    }

    panel_u = xaml_uielement_from_inspectable( (IInspectable *)c->items_panel_root );
    if (panel_u && panel_u->parent != host)
    {
        xaml_uielement_clear_children( host );
        xaml_uielement_add_child( host, panel_u );
    }

    if (FAILED(IPanel_get_Children( c->items_panel_root, &panel_children )) || !panel_children)
    {
        for (i = 0; i < count; i++) if (collected[i]) IInspectable_Release( collected[i] );
        return;
    }

    IVector_UIElement_Clear( panel_children );
    is_selector = items_has_hooks( &c->ctrl.fe.ui, &xaml_selector_hooks );

    for (i = 0; i < count; i++)
    {
        IInspectable *item = collected[i];
        IUIElement *item_ui = NULL;

        if (!item) continue;
        if (SUCCEEDED(IInspectable_QueryInterface( item, &IID_IUIElement, (void **)&item_ui )) && item_ui)
        {
            IVector_UIElement_Append( panel_children, item_ui );
            IUIElement_Release( item_ui );
            IInspectable_Release( item );
            continue;
        }

        {
            IInspectable *cont = NULL;
            const WCHAR *cont_cls = is_selector ? RuntimeClass_Windows_UI_Xaml_Controls_ListViewItem
                                                : RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter;
            if (SUCCEEDED(xaml_activate_type_by_name( cont_cls, &cont )) && cont)
            {
                IFrameworkElement *fe = NULL;
                IInspectable *display_val = item;
                IInspectable *resolved_prop = NULL;
                IStyle *chosen_style = NULL;

                if (SUCCEEDED(IInspectable_QueryInterface( cont, &IID_IFrameworkElement, (void **)&fe )) && fe)
                {
                    IFrameworkElement_put_DataContext( fe, item );
                    if (c->item_container_style_selector)
                    {
                        IDependencyObject *cdep = NULL;
                        IInspectable_QueryInterface( cont, &IID_IDependencyObject, (void **)&cdep );
                        IStyleSelector_SelectStyle( c->item_container_style_selector, item, cdep, &chosen_style );
                        if (cdep) IDependencyObject_Release( cdep );
                    }
                    if (!chosen_style && c->item_container_style)
                    {
                        chosen_style = c->item_container_style;
                        IStyle_AddRef( chosen_style );
                    }
                    if (chosen_style)
                    {
                        IFrameworkElement_put_Style( fe, chosen_style );
                        IStyle_Release( chosen_style );
                    }
                    IFrameworkElement_Release( fe );
                }

                if (!c->item_template && !c->item_template_selector && c->display_member_path)
                {
                    const WCHAR *path = WindowsGetStringRawBuffer( c->display_member_path, NULL );
                    if (path && *path && SUCCEEDED(xaml_xbf_try_metadata_get( NULL, path, item, &resolved_prop )) && resolved_prop)
                        display_val = resolved_prop;
                }

                if (is_selector)
                {
                    IContentControl *cc = NULL;
                    if (SUCCEEDED(IInspectable_QueryInterface( cont, &IID_IContentControl, (void **)&cc )) && cc)
                    {
                        if (c->item_template) IContentControl_put_ContentTemplate( cc, c->item_template );
                        if (c->item_template_selector) IContentControl_put_ContentTemplateSelector( cc, c->item_template_selector );
                        IContentControl_put_Content( cc, display_val );
                        IContentControl_Release( cc );
                    }
                }
                else
                {
                    IContentPresenter *cp = NULL;
                    if (SUCCEEDED(IInspectable_QueryInterface( cont, &IID_IContentPresenter, (void **)&cp )) && cp)
                    {
                        if (c->item_template) IContentPresenter_put_ContentTemplate( cp, c->item_template );
                        if (c->item_template_selector) IContentPresenter_put_ContentTemplateSelector( cp, c->item_template_selector );
                        IContentPresenter_put_Content( cp, display_val );
                        IContentPresenter_Release( cp );
                    }
                }

                if (resolved_prop) IInspectable_Release( resolved_prop );

                if (SUCCEEDED(IInspectable_QueryInterface( cont, &IID_IUIElement, (void **)&item_ui )) && item_ui)
                {
                    IVector_UIElement_Append( panel_children, item_ui );
                    IUIElement_Release( item_ui );
                }
                IInspectable_Release( cont );
            }
        }
        IInspectable_Release( item );
    }

    IVector_UIElement_Release( panel_children );
    c->items_dirty = FALSE;
    if (panel_u) xaml_uielement_invalidate_measure( panel_u );
    xaml_uielement_invalidate_measure( host );
    xaml_uielement_invalidate_measure( &c->ctrl.fe.ui );

    /* If this ItemsControl lives inside an open Popup (e.g. AutoSuggestBox SuggestionsList), invalidate Popup child */
    {
        struct xaml_uielement *cur = c->ctrl.fe.ui.parent;
        UINT32 d = 0;
        while (cur && d < 16)
        {
            if (cur->obj.class_id == XAML_CLASS_POPUP)
            {
                if (cur->children_count > 0 && cur->children[0])
                    xaml_uielement_invalidate_measure( cur->children[0] );
                break;
            }
            cur = cur->parent;
            d++;
        }
    }
    xaml_uielement_invalidate_visual( &c->ctrl.fe.ui );
}

static void ic_on_items_prop_changed( struct xaml_items_control *c, const WCHAR *prop_name )
{
    if (!c) return;
    if (prop_name) xaml_object_notify_property_changed( &c->ctrl.fe.ui.obj, prop_name );
    if (c->ctrl.fe.ui.obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX)
    {
        xaml_autosuggestbox_on_items_source_changed( &c->ctrl.fe.ui );
        return;
    }
    c->items_dirty = TRUE;
    if (c->ctrl.template_applied || !c->ctrl.template_obj)
        ic_sync_items( c );
    xaml_uielement_invalidate_measure( &c->ctrl.fe.ui );
}

DEFINE_XAML_IINSPECTABLE( ic, IItemsControl, struct xaml_items_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI ic_get_ItemsSource( IItemsControl *i, IInspectable **v )
{ return xaml_return_iface( impl_from_IItemsControl( i )->items_source, (void **)v ); }
static HRESULT WINAPI ic_put_ItemsSource( IItemsControl *i, IInspectable *v )
{
    struct xaml_items_control *c = impl_from_IItemsControl( i );
    if (c->items_source != v)
    {
        xaml_replace_iface( (void **)&c->items_source, v );
        ic_attach_obs_listener( c, v );
    }
    ic_on_items_prop_changed( c, L"ItemsSource" );
    return S_OK;
}
static HRESULT WINAPI ic_get_Items( IItemsControl *i, IObservableVector_IInspectable **v )
{
    struct xaml_items_control *c = impl_from_IItemsControl( i );
    if (!c->items) xaml_item_collection_create( &c->items );
    return xaml_return_iface( c->items, (void **)v );
}
static HRESULT WINAPI ic_get_ItemTemplate( IItemsControl *i, IDataTemplate **v )
{ return xaml_return_iface( impl_from_IItemsControl( i )->item_template, (void **)v ); }
static HRESULT WINAPI ic_put_ItemTemplate( IItemsControl *i, IDataTemplate *v )
{
    struct xaml_items_control *c = impl_from_IItemsControl( i );
    xaml_replace_iface( (void **)&c->item_template, v );
    ic_on_items_prop_changed( c, L"ItemTemplate" );
    return S_OK;
}
static HRESULT WINAPI ic_get_ItemTemplateSelector( IItemsControl *i, IDataTemplateSelector **v )
{ return xaml_return_iface( impl_from_IItemsControl( i )->item_template_selector, (void **)v ); }
static HRESULT WINAPI ic_put_ItemTemplateSelector( IItemsControl *i, IDataTemplateSelector *v )
{
    struct xaml_items_control *c = impl_from_IItemsControl( i );
    xaml_replace_iface( (void **)&c->item_template_selector, v );
    ic_on_items_prop_changed( c, L"ItemTemplateSelector" );
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( ic, IItemsControl, struct xaml_items_control, ItemsPanel, items_panel, IItemsPanelTemplate )
static HRESULT WINAPI ic_get_DisplayMemberPath( IItemsControl *i, HSTRING *v )
{ return xaml_return_hstring( impl_from_IItemsControl( i )->display_member_path, v ); }
static HRESULT WINAPI ic_put_DisplayMemberPath( IItemsControl *i, HSTRING v )
{
    struct xaml_items_control *c = impl_from_IItemsControl( i );
    xaml_replace_hstring( &c->display_member_path, v );
    ic_on_items_prop_changed( c, L"DisplayMemberPath" );
    return S_OK;
}
static HRESULT WINAPI ic_get_ItemContainerStyle( IItemsControl *i, IStyle **v )
{ return xaml_return_iface( impl_from_IItemsControl( i )->item_container_style, (void **)v ); }
static HRESULT WINAPI ic_put_ItemContainerStyle( IItemsControl *i, IStyle *v )
{
    struct xaml_items_control *c = impl_from_IItemsControl( i );
    xaml_replace_iface( (void **)&c->item_container_style, v );
    ic_on_items_prop_changed( c, L"ItemContainerStyle" );
    return S_OK;
}
static HRESULT WINAPI ic_get_ItemContainerStyleSelector( IItemsControl *i, IStyleSelector **v )
{ return xaml_return_iface( impl_from_IItemsControl( i )->item_container_style_selector, (void **)v ); }
static HRESULT WINAPI ic_put_ItemContainerStyleSelector( IItemsControl *i, IStyleSelector *v )
{
    struct xaml_items_control *c = impl_from_IItemsControl( i );
    xaml_replace_iface( (void **)&c->item_container_style_selector, v );
    ic_on_items_prop_changed( c, L"ItemContainerStyleSelector" );
    return S_OK;
}
static HRESULT WINAPI ic_get_ItemContainerGenerator( IItemsControl *i, IItemContainerGenerator **v ) { *v = NULL; return S_OK; }
XAML_DEFINE_IFACE_PROP( ic, IItemsControl, struct xaml_items_control, ItemContainerTransitions, item_container_transitions, IVector_Transition )
static HRESULT WINAPI ic_get_GroupStyle( IItemsControl *i, __FIObservableVector_1_Windows__CUI__CXaml__CControls__CGroupStyle **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI ic_get_GroupStyleSelector( IItemsControl *i, IGroupStyleSelector **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI ic_put_GroupStyleSelector( IItemsControl *i, IGroupStyleSelector *v ) { return S_OK; }
static HRESULT WINAPI ic_get_IsGrouping( IItemsControl *i, boolean *v ) { *v = impl_from_IItemsControl( i )->is_grouping; return S_OK; }
static const IItemsControlVtbl ic_vtbl =
{
    ic_QueryInterface, ic_AddRef, ic_Release, ic_GetIids, ic_GetRuntimeClassName, ic_GetTrustLevel,
    ic_get_ItemsSource, ic_put_ItemsSource, ic_get_Items, ic_get_ItemTemplate, ic_put_ItemTemplate,
    ic_get_ItemTemplateSelector, ic_put_ItemTemplateSelector, ic_get_ItemsPanel, ic_put_ItemsPanel,
    ic_get_DisplayMemberPath, ic_put_DisplayMemberPath, ic_get_ItemContainerStyle, ic_put_ItemContainerStyle,
    ic_get_ItemContainerStyleSelector, ic_put_ItemContainerStyleSelector, ic_get_ItemContainerGenerator,
    ic_get_ItemContainerTransitions, ic_put_ItemContainerTransitions,
    ic_get_GroupStyle, ic_get_GroupStyleSelector, ic_put_GroupStyleSelector, ic_get_IsGrouping,
};
DEFINE_XAML_IINSPECTABLE( ic2, IItemsControl2, struct xaml_items_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI ic2_get_ItemsPanelRoot( IItemsControl2 *i, IPanel **v ) { return xaml_return_iface( impl_from_IItemsControl2( i )->items_panel_root, (void **)v ); }
static const IItemsControl2Vtbl ic2_vtbl =
{ ic2_QueryInterface, ic2_AddRef, ic2_Release, ic2_GetIids, ic2_GetRuntimeClassName, ic2_GetTrustLevel, ic2_get_ItemsPanelRoot };
DEFINE_XAML_IINSPECTABLE( ic3, IItemsControl3, struct xaml_items_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI ic3_GroupHeaderContainerFromItemContainer( IItemsControl3 *i, IDependencyObject *c, IDependencyObject **v ) { *v = NULL; return S_OK; }
static const IItemsControl3Vtbl ic3_vtbl =
{ ic3_QueryInterface, ic3_AddRef, ic3_Release, ic3_GetIids, ic3_GetRuntimeClassName, ic3_GetTrustLevel, ic3_GroupHeaderContainerFromItemContainer };

DEFINE_XAML_IINSPECTABLE( ic_ov, IItemsControlOverrides, struct xaml_items_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI ic_ov_IsItemItsOwnContainerOverride( IItemsControlOverrides *i, IInspectable *item, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ic_ov_GetContainerForItemOverride( IItemsControlOverrides *i, IDependencyObject **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI ic_ov_ClearContainerForItemOverride( IItemsControlOverrides *i, IDependencyObject *el, IInspectable *item ) { return S_OK; }
static HRESULT WINAPI ic_ov_PrepareContainerForItemOverride( IItemsControlOverrides *i, IDependencyObject *el, IInspectable *item ) { return S_OK; }
static HRESULT WINAPI ic_ov_OnItemsChanged( IItemsControlOverrides *i, IInspectable *e ) { return S_OK; }
static HRESULT WINAPI ic_ov_OnItemContainerStyleChanged( IItemsControlOverrides *i, IStyle *o, IStyle *n ) { return S_OK; }
static HRESULT WINAPI ic_ov_OnItemContainerStyleSelectorChanged( IItemsControlOverrides *i, IStyleSelector *o, IStyleSelector *n ) { return S_OK; }
static HRESULT WINAPI ic_ov_OnItemTemplateChanged( IItemsControlOverrides *i, IDataTemplate *o, IDataTemplate *n ) { return S_OK; }
static HRESULT WINAPI ic_ov_OnItemTemplateSelectorChanged( IItemsControlOverrides *i, IDataTemplateSelector *o, IDataTemplateSelector *n ) { return S_OK; }
static HRESULT WINAPI ic_ov_OnGroupStyleSelectorChanged( IItemsControlOverrides *i, IGroupStyleSelector *o, IGroupStyleSelector *n ) { return S_OK; }
static const IItemsControlOverridesVtbl ic_ov_vtbl =
{
    ic_ov_QueryInterface, ic_ov_AddRef, ic_ov_Release, ic_ov_GetIids, ic_ov_GetRuntimeClassName, ic_ov_GetTrustLevel,
    ic_ov_IsItemItsOwnContainerOverride, ic_ov_GetContainerForItemOverride, ic_ov_ClearContainerForItemOverride,
    ic_ov_PrepareContainerForItemOverride, ic_ov_OnItemsChanged, ic_ov_OnItemContainerStyleChanged,
    ic_ov_OnItemContainerStyleSelectorChanged, ic_ov_OnItemTemplateChanged, ic_ov_OnItemTemplateSelectorChanged,
    ic_ov_OnGroupStyleSelectorChanged,
};

static HRESULT ic_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_items_control *c = CONTAINING_RECORD( o, struct xaml_items_control, ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IItemsControl ))          { *out = &c->IItemsControl_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IItemsControl2 ))         { *out = &c->IItemsControl2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IItemsControl3 ))         { *out = &c->IItemsControl3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IItemsControlOverrides )) { *out = &c->IItemsControlOverrides_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void ic_destroy( struct xaml_object *o )
{
    struct xaml_items_control *c = CONTAINING_RECORD( o, struct xaml_items_control, ctrl.fe.ui.obj );
    ic_detach_obs_listener( c );
    if (c->items) IObservableVector_IInspectable_Release( c->items );
    if (c->items_source) IInspectable_Release( c->items_source );
    if (c->item_template) IDataTemplate_Release( c->item_template );
    if (c->item_template_selector) IDataTemplateSelector_Release( c->item_template_selector );
    if (c->items_panel) IItemsPanelTemplate_Release( c->items_panel );
    if (c->item_container_style) IStyle_Release( c->item_container_style );
    if (c->item_container_style_selector) IStyleSelector_Release( c->item_container_style_selector );
    if (c->item_container_transitions) IVector_Transition_Release( c->item_container_transitions );
    if (c->display_member_path) WindowsDeleteString( c->display_member_path );
    if (c->items_panel_root) IPanel_Release( c->items_panel_root );
}
static HRESULT ic_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_items_control *c = CONTAINING_RECORD( o, struct xaml_items_control, ctrl.fe.ui.obj );
    IVector_IInspectable *vec = NULL;
    if (!c->items) xaml_item_collection_create( &c->items );
    if (c->items && SUCCEEDED(IObservableVector_IInspectable_QueryInterface( c->items, &IID_IVector_IInspectable, (void **)&vec )))
    {
        IVector_IInspectable_Append( vec, child );
        IVector_IInspectable_Release( vec );
        return S_OK;
    }
    return E_FAIL;
}
static HRESULT ic_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_items_control *c = CONTAINING_RECORD( o, struct xaml_items_control, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"ItemsSource" ))
    {
        HRESULT hr = ic_put_ItemsSource( &c->IItemsControl_iface, val );
        xaml_uielement_invalidate_measure( &c->ctrl.fe.ui );
        xaml_object_notify_property_changed( o, L"ItemsSource" );
        return hr;
    }
    if (!wcscmp( name, L"ItemsPanel" ))
    {
        IItemsPanelTemplate *ipt = NULL;
        if (!val)
        {
            HRESULT hr = ic_put_ItemsPanel( &c->IItemsControl_iface, NULL );
            xaml_object_notify_property_changed( o, L"ItemsPanel" );
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IItemsPanelTemplate, (void **)&ipt )) && ipt)
        {
            HRESULT hr = ic_put_ItemsPanel( &c->IItemsControl_iface, ipt );
            IItemsPanelTemplate_Release( ipt );
            xaml_object_notify_property_changed( o, L"ItemsPanel" );
            return hr;
        }
    }
    if (!wcscmp( name, L"ItemTemplate" ))
    {
        IDataTemplate *dt = NULL;
        if (!val)
        {
            HRESULT hr = ic_put_ItemTemplate( &c->IItemsControl_iface, NULL );
            xaml_object_notify_property_changed( o, L"ItemTemplate" );
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDataTemplate, (void **)&dt )) && dt)
        {
            HRESULT hr = ic_put_ItemTemplate( &c->IItemsControl_iface, dt );
            IDataTemplate_Release( dt );
            xaml_object_notify_property_changed( o, L"ItemTemplate" );
            return hr;
        }
    }
    if (!wcscmp( name, L"ItemTemplateSelector" ))
    {
        IDataTemplateSelector *sel = NULL;
        if (!val)
        {
            HRESULT hr = ic_put_ItemTemplateSelector( &c->IItemsControl_iface, NULL );
            xaml_object_notify_property_changed( o, L"ItemTemplateSelector" );
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDataTemplateSelector, (void **)&sel )) && sel)
        {
            HRESULT hr = ic_put_ItemTemplateSelector( &c->IItemsControl_iface, sel );
            IDataTemplateSelector_Release( sel );
            xaml_object_notify_property_changed( o, L"ItemTemplateSelector" );
            return hr;
        }
    }
    if (!wcscmp( name, L"ItemContainerStyle" ))
    {
        IStyle *st = NULL;
        if (!val)
        {
            HRESULT hr = ic_put_ItemContainerStyle( &c->IItemsControl_iface, NULL );
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStyle, (void **)&st )) && st)
        {
            HRESULT hr = ic_put_ItemContainerStyle( &c->IItemsControl_iface, st );
            IStyle_Release( st );
            return hr;
        }
    }
    if (!wcscmp( name, L"ItemContainerStyleSelector" ))
    {
        IStyleSelector *ss = NULL;
        if (!val)
            return ic_put_ItemContainerStyleSelector( &c->IItemsControl_iface, NULL );
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStyleSelector, (void **)&ss )) && ss)
        {
            HRESULT hr = ic_put_ItemContainerStyleSelector( &c->IItemsControl_iface, ss );
            IStyleSelector_Release( ss );
            return hr;
        }
    }
    if (!wcscmp( name, L"ItemContainerTransitions" ))
    {
        IVector_Transition *tr = NULL;
        if (!val) return ic_put_ItemContainerTransitions( &c->IItemsControl_iface, NULL );
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IVector_Transition, (void **)&tr )) && tr)
        {
            HRESULT hr = ic_put_ItemContainerTransitions( &c->IItemsControl_iface, tr );
            IVector_Transition_Release( tr );
            return hr;
        }
    }
    if (!wcscmp( name, L"DisplayMemberPath" ))
    {
        HSTRING s = NULL;
        if (!val) return ic_put_DisplayMemberPath( &c->IItemsControl_iface, NULL );
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            HRESULT hr = ic_put_DisplayMemberPath( &c->IItemsControl_iface, s );
            WindowsDeleteString( s );
            return hr;
        }
    }
    return E_NOTIMPL;
}
static HRESULT ic_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_items_control *c = CONTAINING_RECORD( o, struct xaml_items_control, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"ItemsSource" )) return xaml_return_iface( c->items_source, (void **)val );
    if (!wcscmp( name, L"ItemsPanel" )) return xaml_return_iface( c->items_panel, (void **)val );
    if (!wcscmp( name, L"ItemTemplate" )) return xaml_return_iface( c->item_template, (void **)val );
    if (!wcscmp( name, L"ItemTemplateSelector" )) return xaml_return_iface( c->item_template_selector, (void **)val );
    if (!wcscmp( name, L"ItemContainerStyle" )) return xaml_return_iface( c->item_container_style, (void **)val );
    if (!wcscmp( name, L"ItemContainerStyleSelector" )) return xaml_return_iface( c->item_container_style_selector, (void **)val );
    if (!wcscmp( name, L"ItemContainerTransitions" )) return xaml_return_iface( c->item_container_transitions, (void **)val );
    if (!wcscmp( name, L"DisplayMemberPath" )) return xaml_box_hstring( c->display_member_path, val );
    return E_NOTIMPL;
}
static HRESULT ic_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_items_control *c = CONTAINING_RECORD( elem, struct xaml_items_control, ctrl.fe.ui );
    UINT32 i;
    desired->Width = 0.0f;
    desired->Height = 0.0f;
    if (c->ctrl.fe.ui.obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX &&
        c->ctrl.fe.ui.obj.class_id != XAML_CLASS_COMBO_BOX)
    {
        if (!c->ctrl.template_applied)
            xaml_control_apply_template( &c->ctrl, NULL );
        if (c->items_dirty || (!c->items_panel_root && (c->items_source || c->items)))
            ic_sync_items( c );
    }
    if (c->ctrl.template_root)
    {
        IUIElement_Measure( &c->ctrl.template_root->IUIElement_iface, avail );
        *desired = c->ctrl.template_root->desired_size;
        return S_OK;
    }
    for (i = 0; i < elem->children_count; i++)
    {
        struct xaml_uielement *ch = elem->children[i];
        if (!ch || ch->visibility == Visibility_Collapsed) continue;
        IUIElement_Measure( &ch->IUIElement_iface, avail );
        if (ch->desired_size.Width > desired->Width) desired->Width = ch->desired_size.Width;
        if (ch->desired_size.Height > desired->Height) desired->Height = ch->desired_size.Height;
    }
    return S_OK;
}
const struct xaml_vtable_hooks xaml_items_control_hooks =
{ &xaml_control_hooks, ic_qi, ic_destroy, ic_measure, NULL, NULL, NULL, NULL, NULL, ic_set_prop, ic_get_prop, ic_add_child, NULL };
void xaml_items_control_init( struct xaml_items_control *c, enum xaml_class_id cid, const WCHAR *cls,
                              const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_control_init( &c->ctrl, cid, cls, h ? h : &xaml_items_control_hooks, outer );
    c->IItemsControl_iface.lpVtbl = &ic_vtbl;
    c->IItemsControl2_iface.lpVtbl = &ic2_vtbl;
    c->IItemsControl3_iface.lpVtbl = &ic3_vtbl;
    c->IItemsControlOverrides_iface.lpVtbl = &ic_ov_vtbl;
}

struct ic_factory { IActivationFactory IActivationFactory_iface; IItemsControlFactory IItemsControlFactory_iface; IItemsControlStatics IItemsControlStatics_iface; };
static inline struct ic_factory *icf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ic_factory, IActivationFactory_iface ); }
static HRESULT WINAPI icf_QI( IActivationFactory *i, REFIID r, void **o )
{ struct ic_factory *f = icf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IItemsControlFactory )) { *o = &f->IItemsControlFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IItemsControlStatics )) { *o = &f->IItemsControlStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT ic_create( IInspectable *outer, IInspectable **inner, IItemsControl **out )
{ struct xaml_items_control *c = calloc( 1, sizeof(*c) ); if (!c) return E_OUTOFMEMORY; xaml_items_control_init( c, XAML_CLASS_ITEMS_CONTROL, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, &xaml_items_control_hooks, outer ); if (inner) { *inner = &c->ctrl.fe.ui.obj.inner_inspectable; *out = &c->IItemsControl_iface; IInspectable_AddRef( c->ctrl.fe.ui.obj.outer ); } else *out = &c->IItemsControl_iface; return S_OK; }
static HRESULT WINAPI icf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return ic_create( NULL, NULL, (IItemsControl **)o ); }
static const IActivationFactoryVtbl icf_vtbl = { icf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, icf_ActivateInstance };
DEFINE_IINSPECTABLE( icf_cf, IItemsControlFactory, struct ic_factory, IActivationFactory_iface )
static HRESULT WINAPI icf_CreateInstance( IItemsControlFactory *i, IInspectable *outer, IInspectable **inner, IItemsControl **out ) { return ic_create( outer, inner, out ); }
static const IItemsControlFactoryVtbl icf_cf_vtbl = { icf_cf_QueryInterface, icf_cf_AddRef, icf_cf_Release, icf_cf_GetIids, icf_cf_GetRuntimeClassName, icf_cf_GetTrustLevel, icf_CreateInstance };
DEFINE_IINSPECTABLE( icf_st, IItemsControlStatics, struct ic_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, ItemsSource, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, ItemTemplate, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, ItemTemplateSelector, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, ItemsPanel, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, DisplayMemberPath, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, ItemContainerStyle, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, ItemContainerStyleSelector, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, ItemContainerTransitions, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, GroupStyleSelector, FALSE )
XAML_DEFINE_DP_GETTER( icf_st, IItemsControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl, IsGrouping, FALSE )
static HRESULT WINAPI icf_st_GetItemsOwner( IItemsControlStatics *i, IDependencyObject *el, IItemsControl **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI icf_st_ItemsControlFromItemContainer( IItemsControlStatics *i, IDependencyObject *c, IItemsControl **v ) { *v = NULL; return S_OK; }
static const IItemsControlStaticsVtbl icf_st_vtbl =
{
    icf_st_QueryInterface, icf_st_AddRef, icf_st_Release, icf_st_GetIids, icf_st_GetRuntimeClassName, icf_st_GetTrustLevel,
    icf_st_get_ItemsSourceProperty, icf_st_get_ItemTemplateProperty, icf_st_get_ItemTemplateSelectorProperty,
    icf_st_get_ItemsPanelProperty, icf_st_get_DisplayMemberPathProperty, icf_st_get_ItemContainerStyleProperty,
    icf_st_get_ItemContainerStyleSelectorProperty, icf_st_get_ItemContainerTransitionsProperty,
    icf_st_get_GroupStyleSelectorProperty, icf_st_get_IsGroupingProperty,
    icf_st_GetItemsOwner, icf_st_ItemsControlFromItemContainer,
};
static struct ic_factory icf_inst = { { &icf_vtbl }, { &icf_cf_vtbl }, { &icf_st_vtbl } };

/* ============================================================================
 * Selector & SelectorItem
 * ============================================================================ */
static void selector_fire_changed( struct xaml_selector *sel, IInspectable *old_item, IInspectable *new_item )
{
    ISelectionChangedEventArgs *args = NULL;
    IObservableVector_IInspectable *ov_add = NULL, *ov_rem = NULL;
    IVector_IInspectable *add_v = NULL, *rem_v = NULL;
    if (list_empty( &sel->ev_selection_changed.handlers )) return;
    xaml_item_collection_create( &ov_add );
    xaml_item_collection_create( &ov_rem );
    if (ov_add) { IObservableVector_IInspectable_QueryInterface( ov_add, &IID_IVector_IInspectable, (void **)&add_v ); IObservableVector_IInspectable_Release( ov_add ); }
    if (ov_rem) { IObservableVector_IInspectable_QueryInterface( ov_rem, &IID_IVector_IInspectable, (void **)&rem_v ); IObservableVector_IInspectable_Release( ov_rem ); }
    if (old_item && rem_v) IVector_IInspectable_Append( rem_v, old_item );
    if (new_item && add_v) IVector_IInspectable_Append( add_v, new_item );
    if (SUCCEEDED(sca_create( rem_v, add_v, NULL, NULL, &args )))
    {
        xaml_ctrl_fire_event_handler( &sel->ev_selection_changed, sel->ic.ctrl.fe.ui.obj.outer, (IInspectable *)args );
        ISelectionChangedEventArgs_Release( args );
    }
    if (add_v) IVector_IInspectable_Release( add_v );
    if (rem_v) IVector_IInspectable_Release( rem_v );
}

DEFINE_XAML_IINSPECTABLE( sel, ISelector, struct xaml_selector, &impl->ic.ctrl.fe.ui.obj )
static HRESULT WINAPI sel_get_SelectedIndex( ISelector *i, INT32 *v ) { *v = impl_from_ISelector( i )->selected_index; return S_OK; }
static HRESULT WINAPI sel_put_SelectedIndex( ISelector *i, INT32 v )
{
    struct xaml_selector *s = impl_from_ISelector( i );
    IInspectable *old_item = s->selected_item, *new_item = NULL;
    if (s->selected_index == v) return S_OK;
    if (old_item) IInspectable_AddRef( old_item );
    s->selected_index = v;
    if (v >= 0 && s->ic.items)
    {
        struct xaml_item_collection *c = icoll_from_obs( s->ic.items );
        if ((UINT32)v < c->count) new_item = c->items[v];
    }
    xaml_replace_iface( (void **)&s->selected_item, new_item );
    selector_fire_changed( s, old_item, new_item );
    if (old_item) IInspectable_Release( old_item );
    return S_OK;
}
static HRESULT WINAPI sel_get_SelectedItem( ISelector *i, IInspectable **v ) { return xaml_return_iface( impl_from_ISelector( i )->selected_item, (void **)v ); }
static HRESULT WINAPI sel_put_SelectedItem( ISelector *i, IInspectable *v )
{
    struct xaml_selector *s = impl_from_ISelector( i );
    IInspectable *old_item = s->selected_item;
    INT32 new_idx = -1;
    if (old_item == v) return S_OK;
    if (old_item) IInspectable_AddRef( old_item );
    if (v && s->ic.items)
    {
        struct xaml_item_collection *c = icoll_from_obs( s->ic.items );
        UINT32 k;
        for (k = 0; k < c->count; k++) if (c->items[k] == v) { new_idx = (INT32)k; break; }
    }
    s->selected_index = new_idx;
    xaml_replace_iface( (void **)&s->selected_item, v );
    selector_fire_changed( s, old_item, v );
    if (old_item) IInspectable_Release( old_item );
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( sel, ISelector, struct xaml_selector, SelectedValue, selected_value, IInspectable )
XAML_DEFINE_HSTR_PROP( sel, ISelector, struct xaml_selector, SelectedValuePath, selected_value_path )
XAML_DEFINE_IFACE_PROP( sel, ISelector, struct xaml_selector, IsSynchronizedWithCurrentItem, is_synchronized_with_current_item, IReference_boolean )
XAML_DEFINE_EVENT_PROP( sel, ISelector, struct xaml_selector, SelectionChanged, ev_selection_changed, ISelectionChangedEventHandler )
static const ISelectorVtbl sel_vtbl =
{
    sel_QueryInterface, sel_AddRef, sel_Release, sel_GetIids, sel_GetRuntimeClassName, sel_GetTrustLevel,
    sel_get_SelectedIndex, sel_put_SelectedIndex, sel_get_SelectedItem, sel_put_SelectedItem,
    sel_get_SelectedValue, sel_put_SelectedValue, sel_get_SelectedValuePath, sel_put_SelectedValuePath,
    sel_get_IsSynchronizedWithCurrentItem, sel_put_IsSynchronizedWithCurrentItem,
    sel_add_SelectionChanged, sel_remove_SelectionChanged,
};
static HRESULT sel_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_selector *s = CONTAINING_RECORD( o, struct xaml_selector, ic.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_ISelector )) { *out = &s->ISelector_iface; return S_OK; } return E_NOINTERFACE; }
static void sel_destroy( struct xaml_object *o )
{
    struct xaml_selector *s = CONTAINING_RECORD( o, struct xaml_selector, ic.ctrl.fe.ui.obj );
    if (s->selected_item) IInspectable_Release( s->selected_item );
    if (s->selected_value) IInspectable_Release( s->selected_value );
    if (s->selected_value_path) WindowsDeleteString( s->selected_value_path );
    if (s->is_synchronized_with_current_item) IReference_boolean_Release( s->is_synchronized_with_current_item );
    xaml_event_list_destroy( &s->ev_selection_changed );
}
static HRESULT sel_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_selector *s = CONTAINING_RECORD( o, struct xaml_selector, ic.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"SelectedIndex" ))
    {
        INT32 idx;
        if (SUCCEEDED(xaml_unbox_int32( val, &idx ))) return sel_put_SelectedIndex( &s->ISelector_iface, idx );
    }
    if (!wcscmp( name, L"SelectedItem" ))
        return sel_put_SelectedItem( &s->ISelector_iface, val );
    if (!wcscmp( name, L"SelectedValue" ))
        return sel_put_SelectedValue( &s->ISelector_iface, val );
    if (!wcscmp( name, L"SelectedValuePath" ))
    {
        HSTRING hs = NULL;
        if (!val) return sel_put_SelectedValuePath( &s->ISelector_iface, NULL );
        if (SUCCEEDED(xaml_unbox_string( val, &hs )))
        {
            HRESULT hr = sel_put_SelectedValuePath( &s->ISelector_iface, hs );
            WindowsDeleteString( hs );
            return hr;
        }
    }
    return E_NOTIMPL;
}
static HRESULT sel_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_selector *s = CONTAINING_RECORD( o, struct xaml_selector, ic.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"SelectedIndex" )) return xaml_box_int32( s->selected_index, val );
    if (!wcscmp( name, L"SelectedItem" )) return xaml_return_iface( s->selected_item, (void **)val );
    if (!wcscmp( name, L"SelectedValue" )) return xaml_return_iface( s->selected_value, (void **)val );
    if (!wcscmp( name, L"SelectedValuePath" )) return xaml_box_hstring( s->selected_value_path, val );
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_selector_hooks = { &xaml_items_control_hooks, sel_qi, sel_destroy, NULL, NULL, NULL, NULL, NULL, NULL, sel_set_prop, sel_get_prop };
void xaml_selector_init( struct xaml_selector *s, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_items_control_init( &s->ic, cid, cls, h ? h : &xaml_selector_hooks, outer );
    s->ISelector_iface.lpVtbl = &sel_vtbl;
    s->selected_index = -1;
    xaml_event_list_init( &s->ev_selection_changed );
}
struct sel_factory { IActivationFactory IActivationFactory_iface; ISelectorFactory ISelectorFactory_iface; ISelectorStatics ISelectorStatics_iface; };
static inline struct sel_factory *self_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sel_factory, IActivationFactory_iface ); }
static HRESULT WINAPI self_QI( IActivationFactory *i, REFIID r, void **o )
{ struct sel_factory *f = self_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ISelectorFactory )) { *o = &f->ISelectorFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ISelectorStatics )) { *o = &f->ISelectorStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static const IActivationFactoryVtbl self_vtbl = { self_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( self_cf, ISelectorFactory, struct sel_factory, IActivationFactory_iface )
static const ISelectorFactoryVtbl self_cf_vtbl = { self_cf_QueryInterface, self_cf_AddRef, self_cf_Release, self_cf_GetIids, self_cf_GetRuntimeClassName, self_cf_GetTrustLevel };
DEFINE_IINSPECTABLE( self_st, ISelectorStatics, struct sel_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( self_st, ISelectorStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Selector, SelectedIndex, FALSE )
XAML_DEFINE_DP_GETTER( self_st, ISelectorStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Selector, SelectedItem, FALSE )
XAML_DEFINE_DP_GETTER( self_st, ISelectorStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Selector, SelectedValue, FALSE )
XAML_DEFINE_DP_GETTER( self_st, ISelectorStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Selector, SelectedValuePath, FALSE )
XAML_DEFINE_DP_GETTER( self_st, ISelectorStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Selector, IsSynchronizedWithCurrentItem, FALSE )
static HRESULT WINAPI self_st_GetIsSelectionActive( ISelectorStatics *i, IDependencyObject *el, boolean *v ) { *v = FALSE; return S_OK; }
static const ISelectorStaticsVtbl self_st_vtbl =
{ self_st_QueryInterface, self_st_AddRef, self_st_Release, self_st_GetIids, self_st_GetRuntimeClassName, self_st_GetTrustLevel, self_st_get_SelectedIndexProperty, self_st_get_SelectedItemProperty, self_st_get_SelectedValueProperty, self_st_get_SelectedValuePathProperty, self_st_get_IsSynchronizedWithCurrentItemProperty, self_st_GetIsSelectionActive };
static struct sel_factory self_inst = { { &self_vtbl }, { &self_cf_vtbl }, { &self_st_vtbl } };

/* SelectorItem */
DEFINE_XAML_IINSPECTABLE( si, ISelectorItem, struct xaml_selector_item, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( si, ISelectorItem, struct xaml_selector_item, IsSelected, is_selected, boolean )
static const ISelectorItemVtbl si_vtbl = { si_QueryInterface, si_AddRef, si_Release, si_GetIids, si_GetRuntimeClassName, si_GetTrustLevel, si_get_IsSelected, si_put_IsSelected };
static HRESULT si_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_selector_item *s = CONTAINING_RECORD( o, struct xaml_selector_item, cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_ISelectorItem )) { *out = &s->ISelectorItem_iface; return S_OK; } return E_NOINTERFACE; }
static HRESULT si_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_selector_item *s = CONTAINING_RECORD( o, struct xaml_selector_item, cc.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"IsSelected" ))
    {
        boolean b;
        if (SUCCEEDED(xaml_unbox_boolean( val, &b )))
        {
            s->is_selected = b;
            xaml_object_notify_property_changed( o, L"IsSelected" );
            xaml_uielement_invalidate_visual( &s->cc.ctrl.fe.ui );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT si_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_selector_item *s = CONTAINING_RECORD( o, struct xaml_selector_item, cc.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"IsSelected" )) return xaml_box_boolean( s->is_selected, val );
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_selector_item_hooks = { &xaml_content_control_hooks, si_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, si_set_prop, si_get_prop };
void xaml_selector_item_init( struct xaml_selector_item *s, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{ xaml_content_control_init( &s->cc, cid, cls, h ? h : &xaml_selector_item_hooks, outer ); s->ISelectorItem_iface.lpVtbl = &si_vtbl; }
struct si_factory { IActivationFactory IActivationFactory_iface; ISelectorItemFactory ISelectorItemFactory_iface; ISelectorItemStatics ISelectorItemStatics_iface; };
static inline struct si_factory *sif_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct si_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sif_QI( IActivationFactory *i, REFIID r, void **o )
{ struct si_factory *f = sif_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ISelectorItemFactory )) { *o = &f->ISelectorItemFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ISelectorItemStatics )) { *o = &f->ISelectorItemStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT si_create( IInspectable *outer, IInspectable **inner, ISelectorItem **out )
{ struct xaml_selector_item *s = calloc( 1, sizeof(*s) ); if (!s) return E_OUTOFMEMORY; xaml_selector_item_init( s, XAML_CLASS_SELECTOR_ITEM, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_SelectorItem, &xaml_selector_item_hooks, outer ); if (inner) { *inner = &s->cc.ctrl.fe.ui.obj.inner_inspectable; *out = &s->ISelectorItem_iface; IInspectable_AddRef( s->cc.ctrl.fe.ui.obj.outer ); } else *out = &s->ISelectorItem_iface; return S_OK; }
static const IActivationFactoryVtbl sif_vtbl = { sif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( sif_cf, ISelectorItemFactory, struct si_factory, IActivationFactory_iface )
static HRESULT WINAPI sif_CreateInstance( ISelectorItemFactory *i, IInspectable *outer, IInspectable **inner, ISelectorItem **out ) { return si_create( outer, inner, out ); }
static const ISelectorItemFactoryVtbl sif_cf_vtbl = { sif_cf_QueryInterface, sif_cf_AddRef, sif_cf_Release, sif_cf_GetIids, sif_cf_GetRuntimeClassName, sif_cf_GetTrustLevel, sif_CreateInstance };
DEFINE_IINSPECTABLE( sif_st, ISelectorItemStatics, struct si_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( sif_st, ISelectorItemStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_SelectorItem, IsSelected, FALSE )
static const ISelectorItemStaticsVtbl sif_st_vtbl = { sif_st_QueryInterface, sif_st_AddRef, sif_st_Release, sif_st_GetIids, sif_st_GetRuntimeClassName, sif_st_GetTrustLevel, sif_st_get_IsSelectedProperty };
static struct si_factory sif_inst = { { &sif_vtbl }, { &sif_cf_vtbl }, { &sif_st_vtbl } };

/* ============================================================================
 * ListViewBase, ListView, GridView, ListViewItem, GridViewItem, ListViewItemPresenter
 * ============================================================================ */
DEFINE_XAML_IINSPECTABLE( lvb, IListViewBase, struct xaml_list_view_base, &impl->sel.ic.ctrl.fe.ui.obj )
static HRESULT WINAPI lvb_get_SelectedItems( IListViewBase *i, IVector_IInspectable **v )
{
    struct xaml_list_view_base *l = impl_from_IListViewBase( i );
    if (!l->selected_items)
    {
        IObservableVector_IInspectable *ov = NULL;
        xaml_item_collection_create( &ov );
        if (ov) { IObservableVector_IInspectable_QueryInterface( ov, &IID_IVector_IInspectable, (void **)&l->selected_items ); IObservableVector_IInspectable_Release( ov ); }
    }
    return xaml_return_iface( l->selected_items, (void **)v );
}
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, SelectionMode, selection_mode, ListViewSelectionMode )
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, IsSwipeEnabled, is_swipe_enabled, boolean )
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, CanDragItems, can_drag_items, boolean )
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, CanReorderItems, can_reorder_items, boolean )
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, IsItemClickEnabled, is_item_click_enabled, boolean )
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, DataFetchSize, data_fetch_size, DOUBLE )
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, IncrementalLoadingThreshold, incremental_loading_threshold, DOUBLE )
XAML_DEFINE_VAL_PROP( lvb, IListViewBase, struct xaml_list_view_base, IncrementalLoadingTrigger, incremental_loading_trigger, IncrementalLoadingTrigger )
XAML_DEFINE_EVENT_PROP( lvb, IListViewBase, struct xaml_list_view_base, ItemClick, ev_item_click, IItemClickEventHandler )
XAML_DEFINE_EVENT_PROP( lvb, IListViewBase, struct xaml_list_view_base, DragItemsStarting, ev_drag_items_starting, IDragItemsStartingEventHandler )
static HRESULT WINAPI lvb_ScrollIntoView( IListViewBase *i, IInspectable *item ) { return S_OK; }
static HRESULT WINAPI lvb_SelectAll( IListViewBase *i ) { return S_OK; }
static HRESULT WINAPI lvb_LoadMoreItemsAsync( IListViewBase *i, __FIAsyncOperation_1_LoadMoreItemsResult **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI lvb_ScrollIntoViewWithAlignment( IListViewBase *i, IInspectable *item, ScrollIntoViewAlignment al ) { return S_OK; }
XAML_DEFINE_IFACE_PROP( lvb, IListViewBase, struct xaml_list_view_base, Header, header, IInspectable )
XAML_DEFINE_IFACE_PROP( lvb, IListViewBase, struct xaml_list_view_base, HeaderTemplate, header_template, IDataTemplate )
XAML_DEFINE_IFACE_PROP( lvb, IListViewBase, struct xaml_list_view_base, HeaderTransitions, header_transitions, IVector_Transition )
static const IListViewBaseVtbl lvb_vtbl =
{
    lvb_QueryInterface, lvb_AddRef, lvb_Release, lvb_GetIids, lvb_GetRuntimeClassName, lvb_GetTrustLevel,
    lvb_get_SelectedItems, lvb_get_SelectionMode, lvb_put_SelectionMode,
    lvb_get_IsSwipeEnabled, lvb_put_IsSwipeEnabled, lvb_get_CanDragItems, lvb_put_CanDragItems,
    lvb_get_CanReorderItems, lvb_put_CanReorderItems, lvb_get_IsItemClickEnabled, lvb_put_IsItemClickEnabled,
    lvb_get_DataFetchSize, lvb_put_DataFetchSize, lvb_get_IncrementalLoadingThreshold, lvb_put_IncrementalLoadingThreshold,
    lvb_get_IncrementalLoadingTrigger, lvb_put_IncrementalLoadingTrigger,
    lvb_add_ItemClick, lvb_remove_ItemClick, lvb_add_DragItemsStarting, lvb_remove_DragItemsStarting,
    lvb_ScrollIntoView, lvb_SelectAll, lvb_LoadMoreItemsAsync, lvb_ScrollIntoViewWithAlignment,
    lvb_get_Header, lvb_put_Header, lvb_get_HeaderTemplate, lvb_put_HeaderTemplate,
    lvb_get_HeaderTransitions, lvb_put_HeaderTransitions,
};

DEFINE_XAML_IINSPECTABLE( lvb2, IListViewBase2, struct xaml_list_view_base, &impl->sel.ic.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( lvb2, IListViewBase2, struct xaml_list_view_base, ShowsScrollingPlaceholders, shows_scrolling_placeholders, boolean )
XAML_DEFINE_EVENT_PROP( lvb2, IListViewBase2, struct xaml_list_view_base, ContainerContentChanging, ev_container_content_changing, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CListViewBase_Windows__CUI__CXaml__CControls__CContainerContentChangingEventArgs )
static HRESULT WINAPI lvb2_SetDesiredContainerUpdateDuration( IListViewBase2 *i, TimeSpan d ) { return S_OK; }
XAML_DEFINE_IFACE_PROP( lvb2, IListViewBase2, struct xaml_list_view_base, Footer, footer, IInspectable )
XAML_DEFINE_IFACE_PROP( lvb2, IListViewBase2, struct xaml_list_view_base, FooterTemplate, footer_template, IDataTemplate )
XAML_DEFINE_IFACE_PROP( lvb2, IListViewBase2, struct xaml_list_view_base, FooterTransitions, footer_transitions, IVector_Transition )
static const IListViewBase2Vtbl lvb2_vtbl =
{
    lvb2_QueryInterface, lvb2_AddRef, lvb2_Release, lvb2_GetIids, lvb2_GetRuntimeClassName, lvb2_GetTrustLevel,
    lvb2_get_ShowsScrollingPlaceholders, lvb2_put_ShowsScrollingPlaceholders,
    lvb2_add_ContainerContentChanging, lvb2_remove_ContainerContentChanging,
    lvb2_SetDesiredContainerUpdateDuration,
    lvb2_get_Footer, lvb2_put_Footer, lvb2_get_FooterTemplate, lvb2_put_FooterTemplate,
    lvb2_get_FooterTransitions, lvb2_put_FooterTransitions,
};

DEFINE_XAML_IINSPECTABLE( lvb3, IListViewBase3, struct xaml_list_view_base, &impl->sel.ic.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( lvb3, IListViewBase3, struct xaml_list_view_base, ReorderMode, reorder_mode, ListViewReorderMode )
static const IListViewBase3Vtbl lvb3_vtbl =
{ lvb3_QueryInterface, lvb3_AddRef, lvb3_Release, lvb3_GetIids, lvb3_GetRuntimeClassName, lvb3_GetTrustLevel, lvb3_get_ReorderMode, lvb3_put_ReorderMode };

DEFINE_XAML_IINSPECTABLE( lvb4, IListViewBase4, struct xaml_list_view_base, &impl->sel.ic.ctrl.fe.ui.obj )
static HRESULT WINAPI lvb4_get_SelectedRanges( IListViewBase4 *i, __FIVectorView_1_Windows__CUI__CXaml__CData__CItemIndexRange **v ) { *v = NULL; return S_OK; }
XAML_DEFINE_VAL_PROP( lvb4, IListViewBase4, struct xaml_list_view_base, IsMultiSelectCheckBoxEnabled, is_multi_select_check_box_enabled, boolean )
XAML_DEFINE_EVENT_PROP( lvb4, IListViewBase4, struct xaml_list_view_base, DragItemsCompleted, ev_drag_items_completed, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CListViewBase_Windows__CUI__CXaml__CControls__CDragItemsCompletedEventArgs )
XAML_DEFINE_EVENT_PROP( lvb4, IListViewBase4, struct xaml_list_view_base, ChoosingItemContainer, ev_choosing_item_container, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CListViewBase_Windows__CUI__CXaml__CControls__CChoosingItemContainerEventArgs )
XAML_DEFINE_EVENT_PROP( lvb4, IListViewBase4, struct xaml_list_view_base, ChoosingGroupHeaderContainer, ev_choosing_group_header_container, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CListViewBase_Windows__CUI__CXaml__CControls__CChoosingGroupHeaderContainerEventArgs )
static HRESULT WINAPI lvb4_SelectRange( IListViewBase4 *i, IItemIndexRange *r ) { return S_OK; }
static HRESULT WINAPI lvb4_DeselectRange( IListViewBase4 *i, IItemIndexRange *r ) { return S_OK; }
static const IListViewBase4Vtbl lvb4_vtbl =
{
    lvb4_QueryInterface, lvb4_AddRef, lvb4_Release, lvb4_GetIids, lvb4_GetRuntimeClassName, lvb4_GetTrustLevel,
    lvb4_get_SelectedRanges, lvb4_get_IsMultiSelectCheckBoxEnabled, lvb4_put_IsMultiSelectCheckBoxEnabled,
    lvb4_add_DragItemsCompleted, lvb4_remove_DragItemsCompleted,
    lvb4_add_ChoosingItemContainer, lvb4_remove_ChoosingItemContainer,
    lvb4_add_ChoosingGroupHeaderContainer, lvb4_remove_ChoosingGroupHeaderContainer,
    lvb4_SelectRange, lvb4_DeselectRange,
};

DEFINE_XAML_IINSPECTABLE( lvb5, IListViewBase5, struct xaml_list_view_base, &impl->sel.ic.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( lvb5, IListViewBase5, struct xaml_list_view_base, SingleSelectionFollowsFocus, single_selection_follows_focus, boolean )
static HRESULT WINAPI lvb5_IsDragSource( IListViewBase5 *i, boolean *v ) { *v = FALSE; return S_OK; }
static const IListViewBase5Vtbl lvb5_vtbl =
{ lvb5_QueryInterface, lvb5_AddRef, lvb5_Release, lvb5_GetIids, lvb5_GetRuntimeClassName, lvb5_GetTrustLevel, lvb5_get_SingleSelectionFollowsFocus, lvb5_put_SingleSelectionFollowsFocus, lvb5_IsDragSource };

DEFINE_XAML_IINSPECTABLE( lvb6, IListViewBase6, struct xaml_list_view_base, &impl->sel.ic.ctrl.fe.ui.obj )
static HRESULT WINAPI lvb6_TryStartConnectedAnimationAsync( IListViewBase6 *i, IConnectedAnimation *a, IInspectable *item, HSTRING el, __FIAsyncOperation_1_boolean **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI lvb6_PrepareConnectedAnimation( IListViewBase6 *i, HSTRING key, IInspectable *item, HSTRING el, IConnectedAnimation **v ) { *v = NULL; return S_OK; }
static const IListViewBase6Vtbl lvb6_vtbl =
{ lvb6_QueryInterface, lvb6_AddRef, lvb6_Release, lvb6_GetIids, lvb6_GetRuntimeClassName, lvb6_GetTrustLevel, lvb6_TryStartConnectedAnimationAsync, lvb6_PrepareConnectedAnimation };

static HRESULT lvb_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_list_view_base *l = CONTAINING_RECORD( o, struct xaml_list_view_base, sel.ic.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IListViewBase ))  { *out = &l->IListViewBase_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBase2 )) { *out = &l->IListViewBase2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBase3 )) { *out = &l->IListViewBase3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBase4 )) { *out = &l->IListViewBase4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBase5 )) { *out = &l->IListViewBase5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBase6 )) { *out = &l->IListViewBase6_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void lvb_destroy( struct xaml_object *o )
{
    struct xaml_list_view_base *l = CONTAINING_RECORD( o, struct xaml_list_view_base, sel.ic.ctrl.fe.ui.obj );
    if (l->header) IInspectable_Release( l->header );
    if (l->header_template) IDataTemplate_Release( l->header_template );
    if (l->header_transitions) IVector_Transition_Release( l->header_transitions );
    if (l->footer) IInspectable_Release( l->footer );
    if (l->footer_template) IDataTemplate_Release( l->footer_template );
    if (l->footer_transitions) IVector_Transition_Release( l->footer_transitions );
    if (l->selected_items) IVector_IInspectable_Release( l->selected_items );
    xaml_event_list_destroy( &l->ev_item_click );
    xaml_event_list_destroy( &l->ev_drag_items_starting );
    xaml_event_list_destroy( &l->ev_container_content_changing );
    xaml_event_list_destroy( &l->ev_choosing_item_container );
    xaml_event_list_destroy( &l->ev_choosing_group_header_container );
    xaml_event_list_destroy( &l->ev_drag_items_completed );
}
static HRESULT lvb_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_list_view_base *l = CONTAINING_RECORD( o, struct xaml_list_view_base, sel.ic.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"IsItemClickEnabled" ))
    {
        boolean b;
        if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { l->is_item_click_enabled = b; return S_OK; }
    }
    if (!wcscmp( name, L"SelectionMode" ))
    {
        INT32 i32;
        HSTRING hs = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { l->selection_mode = (ListViewSelectionMode)i32; return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &hs )) && hs)
        {
            const WCHAR *b = WindowsGetStringRawBuffer( hs, NULL );
            if (b && !_wcsicmp( b, L"None" )) l->selection_mode = ListViewSelectionMode_None;
            else if (b && !_wcsicmp( b, L"Multiple" )) l->selection_mode = ListViewSelectionMode_Multiple;
            else if (b && !_wcsicmp( b, L"Extended" )) l->selection_mode = ListViewSelectionMode_Extended;
            else l->selection_mode = ListViewSelectionMode_Single;
            WindowsDeleteString( hs );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Header" )) { xaml_replace_iface( (void **)&l->header, val ); return S_OK; }
    if (!wcscmp( name, L"Footer" )) { xaml_replace_iface( (void **)&l->footer, val ); return S_OK; }
    return E_NOTIMPL;
}
static HRESULT lvb_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_list_view_base *l = CONTAINING_RECORD( o, struct xaml_list_view_base, sel.ic.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"IsItemClickEnabled" )) return xaml_box_boolean( l->is_item_click_enabled, val );
    if (!wcscmp( name, L"SelectionMode" )) return xaml_box_int32( l->selection_mode, val );
    if (!wcscmp( name, L"Header" )) return xaml_return_iface( l->header, (void **)val );
    if (!wcscmp( name, L"Footer" )) return xaml_return_iface( l->footer, (void **)val );
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_list_view_base_hooks = { &xaml_selector_hooks, lvb_qi, lvb_destroy, NULL, NULL, NULL, NULL, NULL, NULL, lvb_set_prop, lvb_get_prop };
void xaml_list_view_base_init( struct xaml_list_view_base *l, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_selector_init( &l->sel, cid, cls, h ? h : &xaml_list_view_base_hooks, outer );
    l->IListViewBase_iface.lpVtbl = &lvb_vtbl; l->IListViewBase2_iface.lpVtbl = &lvb2_vtbl;
    l->IListViewBase3_iface.lpVtbl = &lvb3_vtbl; l->IListViewBase4_iface.lpVtbl = &lvb4_vtbl;
    l->IListViewBase5_iface.lpVtbl = &lvb5_vtbl; l->IListViewBase6_iface.lpVtbl = &lvb6_vtbl;
    l->selection_mode = ListViewSelectionMode_Single;
    l->shows_scrolling_placeholders = TRUE;
    l->is_multi_select_check_box_enabled = TRUE;
    l->single_selection_follows_focus = TRUE;
    xaml_event_list_init( &l->ev_item_click );
    xaml_event_list_init( &l->ev_drag_items_starting );
    xaml_event_list_init( &l->ev_container_content_changing );
    xaml_event_list_init( &l->ev_choosing_item_container );
    xaml_event_list_init( &l->ev_choosing_group_header_container );
    xaml_event_list_init( &l->ev_drag_items_completed );
}

struct lvb_factory
{
    IActivationFactory IActivationFactory_iface;
    IListViewBaseFactory IListViewBaseFactory_iface;
    IListViewBaseStatics IListViewBaseStatics_iface;
    IListViewBaseStatics2 IListViewBaseStatics2_iface;
    IListViewBaseStatics3 IListViewBaseStatics3_iface;
    IListViewBaseStatics4 IListViewBaseStatics4_iface;
    IListViewBaseStatics5 IListViewBaseStatics5_iface;
};
static inline struct lvb_factory *lvbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct lvb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI lvbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct lvb_factory *f = lvbf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBaseFactory ))  { *o = &f->IListViewBaseFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBaseStatics ))  { *o = &f->IListViewBaseStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBaseStatics2 )) { *o = &f->IListViewBaseStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBaseStatics3 )) { *o = &f->IListViewBaseStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBaseStatics4 )) { *o = &f->IListViewBaseStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewBaseStatics5 )) { *o = &f->IListViewBaseStatics5_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl lvbf_vtbl = { lvbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( lvbf_cf, IListViewBaseFactory, struct lvb_factory, IActivationFactory_iface )
static HRESULT WINAPI lvbf_CreateInstance( IListViewBaseFactory *i, IInspectable *outer, IInspectable **inner, IListViewBase **out )
{ struct xaml_list_view_base *l = calloc( 1, sizeof(*l) ); if (!l) return E_OUTOFMEMORY; xaml_list_view_base_init( l, XAML_CLASS_LIST_VIEW_BASE, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, &xaml_list_view_base_hooks, outer ); if (inner) { *inner = &l->sel.ic.ctrl.fe.ui.obj.inner_inspectable; *out = &l->IListViewBase_iface; IInspectable_AddRef( l->sel.ic.ctrl.fe.ui.obj.outer ); } else *out = &l->IListViewBase_iface; return S_OK; }
static const IListViewBaseFactoryVtbl lvbf_cf_vtbl = { lvbf_cf_QueryInterface, lvbf_cf_AddRef, lvbf_cf_Release, lvbf_cf_GetIids, lvbf_cf_GetRuntimeClassName, lvbf_cf_GetTrustLevel, lvbf_CreateInstance };

DEFINE_IINSPECTABLE( lvbf_st, IListViewBaseStatics, struct lvb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, SelectionMode, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, IsSwipeEnabled, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, CanDragItems, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, CanReorderItems, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, IsItemClickEnabled, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, DataFetchSize, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, IncrementalLoadingThreshold, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, IncrementalLoadingTrigger, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, SemanticZoomOwner, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, IsActiveView, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, IsZoomedInView, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, Header, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, HeaderTemplate, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st, IListViewBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, HeaderTransitions, FALSE )
static const IListViewBaseStaticsVtbl lvbf_st_vtbl =
{
    lvbf_st_QueryInterface, lvbf_st_AddRef, lvbf_st_Release, lvbf_st_GetIids, lvbf_st_GetRuntimeClassName, lvbf_st_GetTrustLevel,
    lvbf_st_get_SelectionModeProperty, lvbf_st_get_IsSwipeEnabledProperty, lvbf_st_get_CanDragItemsProperty,
    lvbf_st_get_CanReorderItemsProperty, lvbf_st_get_IsItemClickEnabledProperty, lvbf_st_get_DataFetchSizeProperty,
    lvbf_st_get_IncrementalLoadingThresholdProperty, lvbf_st_get_IncrementalLoadingTriggerProperty,
    lvbf_st_get_SemanticZoomOwnerProperty, lvbf_st_get_IsActiveViewProperty, lvbf_st_get_IsZoomedInViewProperty,
    lvbf_st_get_HeaderProperty, lvbf_st_get_HeaderTemplateProperty, lvbf_st_get_HeaderTransitionsProperty,
};
DEFINE_IINSPECTABLE( lvbf_st2, IListViewBaseStatics2, struct lvb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( lvbf_st2, IListViewBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, ShowsScrollingPlaceholders, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st2, IListViewBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, Footer, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st2, IListViewBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, FooterTemplate, FALSE )
XAML_DEFINE_DP_GETTER( lvbf_st2, IListViewBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, FooterTransitions, FALSE )
static const IListViewBaseStatics2Vtbl lvbf_st2_vtbl =
{ lvbf_st2_QueryInterface, lvbf_st2_AddRef, lvbf_st2_Release, lvbf_st2_GetIids, lvbf_st2_GetRuntimeClassName, lvbf_st2_GetTrustLevel, lvbf_st2_get_ShowsScrollingPlaceholdersProperty, lvbf_st2_get_FooterProperty, lvbf_st2_get_FooterTemplateProperty, lvbf_st2_get_FooterTransitionsProperty };
DEFINE_IINSPECTABLE( lvbf_st3, IListViewBaseStatics3, struct lvb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( lvbf_st3, IListViewBaseStatics3, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, ReorderMode, FALSE )
static const IListViewBaseStatics3Vtbl lvbf_st3_vtbl = { lvbf_st3_QueryInterface, lvbf_st3_AddRef, lvbf_st3_Release, lvbf_st3_GetIids, lvbf_st3_GetRuntimeClassName, lvbf_st3_GetTrustLevel, lvbf_st3_get_ReorderModeProperty };
DEFINE_IINSPECTABLE( lvbf_st4, IListViewBaseStatics4, struct lvb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( lvbf_st4, IListViewBaseStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, IsMultiSelectCheckBoxEnabled, FALSE )
static const IListViewBaseStatics4Vtbl lvbf_st4_vtbl = { lvbf_st4_QueryInterface, lvbf_st4_AddRef, lvbf_st4_Release, lvbf_st4_GetIids, lvbf_st4_GetRuntimeClassName, lvbf_st4_GetTrustLevel, lvbf_st4_get_IsMultiSelectCheckBoxEnabledProperty };
DEFINE_IINSPECTABLE( lvbf_st5, IListViewBaseStatics5, struct lvb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( lvbf_st5, IListViewBaseStatics5, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase, SingleSelectionFollowsFocus, FALSE )
static const IListViewBaseStatics5Vtbl lvbf_st5_vtbl = { lvbf_st5_QueryInterface, lvbf_st5_AddRef, lvbf_st5_Release, lvbf_st5_GetIids, lvbf_st5_GetRuntimeClassName, lvbf_st5_GetTrustLevel, lvbf_st5_get_SingleSelectionFollowsFocusProperty };
static struct lvb_factory lvbf_inst = { { &lvbf_vtbl }, { &lvbf_cf_vtbl }, { &lvbf_st_vtbl }, { &lvbf_st2_vtbl }, { &lvbf_st3_vtbl }, { &lvbf_st4_vtbl }, { &lvbf_st5_vtbl } };

/* Helper macro for composable empty-marker subclasses of ListViewBase / SelectorItem */
#define DEFINE_MARKER_SUBCLASS( pfx, base_t, base_field, base_obj_path, base_init, base_hooks, iface_t, factory_t, cid, cls_w ) \
struct xaml_##pfx { base_t base_field; iface_t marker_iface; }; \
DEFINE_IINSPECTABLE_( pfx, iface_t, struct xaml_##pfx, pfx##_from_marker, marker_iface, impl->base_obj_path.outer ) \
static const iface_t##Vtbl pfx##_vtbl = { pfx##_QueryInterface, pfx##_AddRef, pfx##_Release, pfx##_GetIids, pfx##_GetRuntimeClassName, pfx##_GetTrustLevel }; \
static HRESULT pfx##_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_##pfx *x = CONTAINING_RECORD( o, struct xaml_##pfx, base_obj_path ); if (IsEqualGUID( r, &IID_##iface_t )) { *out = &x->marker_iface; return S_OK; } return E_NOINTERFACE; } \
static const struct xaml_vtable_hooks pfx##_hooks = { &base_hooks, pfx##_qi, NULL }; \
struct pfx##_factory { IActivationFactory IActivationFactory_iface; factory_t cf_iface; }; \
static inline struct pfx##_factory *pfx##f_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pfx##_factory, IActivationFactory_iface ); } \
static HRESULT WINAPI pfx##f_QI( IActivationFactory *i, REFIID r, void **o ) { \
    struct pfx##_factory *f = pfx##f_from( i ); if (!o) return E_POINTER; \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } \
    if (IsEqualGUID( r, &IID_##factory_t )) { *o = &f->cf_iface; return S_OK; } \
    *o = NULL; return E_NOINTERFACE; \
} \
static HRESULT pfx##_create( IInspectable *outer, IInspectable **inner, iface_t **out ) { \
    struct xaml_##pfx *x; if (!out) return E_POINTER; if (inner) *inner = NULL; *out = NULL; if (outer && !inner) return E_INVALIDARG; \
    x = calloc( 1, sizeof(*x) ); if (!x) return E_OUTOFMEMORY; \
    base_init( &x->base_field, cid, cls_w, &pfx##_hooks, outer ); x->marker_iface.lpVtbl = &pfx##_vtbl; \
    if (inner) { *inner = &x->base_obj_path.inner_inspectable; *out = &x->marker_iface; IInspectable_AddRef( x->base_obj_path.outer ); } else *out = &x->marker_iface; \
    return S_OK; \
} \
static HRESULT WINAPI pfx##f_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return pfx##_create( NULL, NULL, (iface_t **)o ); } \
static const IActivationFactoryVtbl pfx##f_vtbl = { pfx##f_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pfx##f_ActivateInstance }; \
DEFINE_IINSPECTABLE_( pfx##f_cf, factory_t, struct pfx##_factory, pfx##f_from_cf, cf_iface, &impl->IActivationFactory_iface ) \
static HRESULT WINAPI pfx##f_CreateInstance( factory_t *i, IInspectable *outer, IInspectable **inner, iface_t **out ) { return pfx##_create( outer, inner, out ); } \
static const factory_t##Vtbl pfx##f_cf_vtbl = { pfx##f_cf_QueryInterface, pfx##f_cf_AddRef, pfx##f_cf_Release, pfx##f_cf_GetIids, pfx##f_cf_GetRuntimeClassName, pfx##f_cf_GetTrustLevel, pfx##f_CreateInstance }; \
static struct pfx##_factory pfx##f_inst = { { &pfx##f_vtbl }, { &pfx##f_cf_vtbl } };

DEFINE_MARKER_SUBCLASS( lv, struct xaml_list_view_base, lvb, lvb.sel.ic.ctrl.fe.ui.obj, xaml_list_view_base_init, xaml_list_view_base_hooks, IListView, IListViewFactory, XAML_CLASS_LIST_VIEW, RuntimeClass_Windows_UI_Xaml_Controls_ListView )
DEFINE_MARKER_SUBCLASS( gv, struct xaml_list_view_base, lvb, lvb.sel.ic.ctrl.fe.ui.obj, xaml_list_view_base_init, xaml_list_view_base_hooks, IGridView, IGridViewFactory, XAML_CLASS_GRID_VIEW, RuntimeClass_Windows_UI_Xaml_Controls_GridView )
DEFINE_MARKER_SUBCLASS( lvi, struct xaml_selector_item, si, si.cc.ctrl.fe.ui.obj, xaml_selector_item_init, xaml_selector_item_hooks, IListViewItem, IListViewItemFactory, XAML_CLASS_LIST_VIEW_ITEM, RuntimeClass_Windows_UI_Xaml_Controls_ListViewItem )
DEFINE_MARKER_SUBCLASS( gvi, struct xaml_selector_item, si, si.cc.ctrl.fe.ui.obj, xaml_selector_item_init, xaml_selector_item_hooks, IGridViewItem, IGridViewItemFactory, XAML_CLASS_GRID_VIEW_ITEM, RuntimeClass_Windows_UI_Xaml_Controls_GridViewItem )
DEFINE_MARKER_SUBCLASS( cbi, struct xaml_selector_item, si, si.cc.ctrl.fe.ui.obj, xaml_selector_item_init, xaml_selector_item_hooks, IComboBoxItem, IComboBoxItemFactory, XAML_CLASS_COMBO_BOX_ITEM, RuntimeClass_Windows_UI_Xaml_Controls_ComboBoxItem )

/* ListViewItemPresenter */
struct xaml_lvip
{
    struct xaml_content_presenter cp;
    IListViewItemPresenter IListViewItemPresenter_iface;
    IListViewItemPresenter2 IListViewItemPresenter2_iface;
    boolean check_mark_enabled;
    IBrush *brushes[17];
    Thickness selected_border_thickness;
    DOUBLE disabled_opacity;
    DOUBLE drag_opacity;
    DOUBLE reorder_hint_offset;
    Thickness content_margin;
    Thickness pointer_over_margin;
    IVector_Transition *transitions;
    Thickness padding;
    HorizontalAlignment h_align;
    VerticalAlignment v_align;
    ListViewItemPresenterCheckMode check_mode;
};
DEFINE_XAML_IINSPECTABLE( lvip, IListViewItemPresenter, struct xaml_lvip, &impl->cp.fe.ui.obj )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, SelectionCheckMarkVisualEnabled, check_mark_enabled, boolean )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, CheckHintBrush, brushes[0], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, CheckSelectingBrush, brushes[1], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, CheckBrush, brushes[2], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, DragBackground, brushes[3], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, DragForeground, brushes[4], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, FocusBorderBrush, brushes[5], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, PlaceholderBackground, brushes[6], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, PointerOverBackground, brushes[7], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, SelectedBackground, brushes[8], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, SelectedForeground, brushes[9], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, SelectedPointerOverBackground, brushes[10], IBrush )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, SelectedPointerOverBorderBrush, brushes[11], IBrush )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, SelectedBorderThickness, selected_border_thickness, Thickness )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, DisabledOpacity, disabled_opacity, DOUBLE )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, DragOpacity, drag_opacity, DOUBLE )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, ReorderHintOffset, reorder_hint_offset, DOUBLE )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, ContentMargin, content_margin, Thickness )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, PointerOverBackgroundMargin, pointer_over_margin, Thickness )
XAML_DEFINE_IFACE_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, ContentTransitions, transitions, IVector_Transition )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, Padding, padding, Thickness )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, HorizontalContentAlignment, h_align, HorizontalAlignment )
XAML_DEFINE_VAL_PROP( lvip, IListViewItemPresenter, struct xaml_lvip, VerticalContentAlignment, v_align, VerticalAlignment )
static const IListViewItemPresenterVtbl lvip_vtbl =
{
    lvip_QueryInterface, lvip_AddRef, lvip_Release, lvip_GetIids, lvip_GetRuntimeClassName, lvip_GetTrustLevel,
    lvip_get_SelectionCheckMarkVisualEnabled, lvip_put_SelectionCheckMarkVisualEnabled,
    lvip_get_CheckHintBrush, lvip_put_CheckHintBrush, lvip_get_CheckSelectingBrush, lvip_put_CheckSelectingBrush,
    lvip_get_CheckBrush, lvip_put_CheckBrush, lvip_get_DragBackground, lvip_put_DragBackground,
    lvip_get_DragForeground, lvip_put_DragForeground, lvip_get_FocusBorderBrush, lvip_put_FocusBorderBrush,
    lvip_get_PlaceholderBackground, lvip_put_PlaceholderBackground, lvip_get_PointerOverBackground, lvip_put_PointerOverBackground,
    lvip_get_SelectedBackground, lvip_put_SelectedBackground, lvip_get_SelectedForeground, lvip_put_SelectedForeground,
    lvip_get_SelectedPointerOverBackground, lvip_put_SelectedPointerOverBackground,
    lvip_get_SelectedPointerOverBorderBrush, lvip_put_SelectedPointerOverBorderBrush,
    lvip_get_SelectedBorderThickness, lvip_put_SelectedBorderThickness,
    lvip_get_DisabledOpacity, lvip_put_DisabledOpacity, lvip_get_DragOpacity, lvip_put_DragOpacity,
    lvip_get_ReorderHintOffset, lvip_put_ReorderHintOffset, lvip_get_ContentMargin, lvip_put_ContentMargin,
    lvip_get_PointerOverBackgroundMargin, lvip_put_PointerOverBackgroundMargin,
    lvip_get_ContentTransitions, lvip_put_ContentTransitions, lvip_get_Padding, lvip_put_Padding,
    lvip_get_HorizontalContentAlignment, lvip_put_HorizontalContentAlignment,
    lvip_get_VerticalContentAlignment, lvip_put_VerticalContentAlignment,
};
DEFINE_XAML_IINSPECTABLE( lvip2, IListViewItemPresenter2, struct xaml_lvip, &impl->cp.fe.ui.obj )
XAML_DEFINE_VAL_PROP( lvip2, IListViewItemPresenter2, struct xaml_lvip, CheckMode, check_mode, ListViewItemPresenterCheckMode )
XAML_DEFINE_IFACE_PROP( lvip2, IListViewItemPresenter2, struct xaml_lvip, PressedBackground, brushes[12], IBrush )
XAML_DEFINE_IFACE_PROP( lvip2, IListViewItemPresenter2, struct xaml_lvip, SelectedPressedBackground, brushes[13], IBrush )
XAML_DEFINE_IFACE_PROP( lvip2, IListViewItemPresenter2, struct xaml_lvip, FocusSecondaryBorderBrush, brushes[14], IBrush )
XAML_DEFINE_IFACE_PROP( lvip2, IListViewItemPresenter2, struct xaml_lvip, PointerOverForeground, brushes[15], IBrush )
XAML_DEFINE_IFACE_PROP( lvip2, IListViewItemPresenter2, struct xaml_lvip, CheckBoxBrush, brushes[16], IBrush )
static const IListViewItemPresenter2Vtbl lvip2_vtbl =
{
    lvip2_QueryInterface, lvip2_AddRef, lvip2_Release, lvip2_GetIids, lvip2_GetRuntimeClassName, lvip2_GetTrustLevel,
    lvip2_get_CheckMode, lvip2_put_CheckMode, lvip2_get_PressedBackground, lvip2_put_PressedBackground,
    lvip2_get_SelectedPressedBackground, lvip2_put_SelectedPressedBackground,
    lvip2_get_FocusSecondaryBorderBrush, lvip2_put_FocusSecondaryBorderBrush,
    lvip2_get_PointerOverForeground, lvip2_put_PointerOverForeground, lvip2_get_CheckBoxBrush, lvip2_put_CheckBoxBrush,
};
static HRESULT lvip_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_lvip *p = CONTAINING_RECORD( o, struct xaml_lvip, cp.fe.ui.obj ); if (IsEqualGUID( r, &IID_IListViewItemPresenter )) { *out = &p->IListViewItemPresenter_iface; return S_OK; } if (IsEqualGUID( r, &IID_IListViewItemPresenter2 )) { *out = &p->IListViewItemPresenter2_iface; return S_OK; } return E_NOINTERFACE; }
static void lvip_destroy( struct xaml_object *o )
{ struct xaml_lvip *p = CONTAINING_RECORD( o, struct xaml_lvip, cp.fe.ui.obj ); UINT32 k; for (k = 0; k < ARRAY_SIZE( p->brushes ); k++) if (p->brushes[k]) IBrush_Release( p->brushes[k] ); if (p->transitions) IVector_Transition_Release( p->transitions ); }
static const struct xaml_vtable_hooks lvip_hooks = { &xaml_content_presenter_hooks, lvip_qi, lvip_destroy };

struct lvip_factory { IActivationFactory IActivationFactory_iface; IListViewItemPresenterFactory IListViewItemPresenterFactory_iface; IListViewItemPresenterStatics IListViewItemPresenterStatics_iface; IListViewItemPresenterStatics2 IListViewItemPresenterStatics2_iface; };
static inline struct lvip_factory *lvipf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct lvip_factory, IActivationFactory_iface ); }
static HRESULT WINAPI lvipf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct lvip_factory *f = lvipf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewItemPresenterFactory ))  { *o = &f->IListViewItemPresenterFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewItemPresenterStatics ))  { *o = &f->IListViewItemPresenterStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IListViewItemPresenterStatics2 )) { *o = &f->IListViewItemPresenterStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT lvip_create( IInspectable *outer, IInspectable **inner, IListViewItemPresenter **out )
{ struct xaml_lvip *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_content_presenter_init( &p->cp, XAML_CLASS_LIST_VIEW_ITEM_PRESENTER, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter, &lvip_hooks, outer ); p->IListViewItemPresenter_iface.lpVtbl = &lvip_vtbl; p->IListViewItemPresenter2_iface.lpVtbl = &lvip2_vtbl; p->disabled_opacity = 0.5; p->drag_opacity = 0.5; if (inner) { *inner = &p->cp.fe.ui.obj.inner_inspectable; *out = &p->IListViewItemPresenter_iface; IInspectable_AddRef( p->cp.fe.ui.obj.outer ); } else *out = &p->IListViewItemPresenter_iface; return S_OK; }
static HRESULT WINAPI lvipf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return lvip_create( NULL, NULL, (IListViewItemPresenter **)o ); }
static const IActivationFactoryVtbl lvipf_vtbl = { lvipf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, lvipf_ActivateInstance };
DEFINE_IINSPECTABLE( lvipf_cf, IListViewItemPresenterFactory, struct lvip_factory, IActivationFactory_iface )
static HRESULT WINAPI lvipf_CreateInstance( IListViewItemPresenterFactory *i, IInspectable *outer, IInspectable **inner, IListViewItemPresenter **out ) { return lvip_create( outer, inner, out ); }
static const IListViewItemPresenterFactoryVtbl lvipf_cf_vtbl = { lvipf_cf_QueryInterface, lvipf_cf_AddRef, lvipf_cf_Release, lvipf_cf_GetIids, lvipf_cf_GetRuntimeClassName, lvipf_cf_GetTrustLevel, lvipf_CreateInstance };
DEFINE_IINSPECTABLE( lvipf_st, IListViewItemPresenterStatics, struct lvip_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( lvipf_st, IListViewItemPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter, SelectionCheckMarkVisualEnabled, FALSE )
XAML_DEFINE_DP_GETTER( lvipf_st, IListViewItemPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter, PointerOverBackground, FALSE )
XAML_DEFINE_DP_GETTER( lvipf_st, IListViewItemPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter, SelectedBackground, FALSE )
XAML_DEFINE_DP_GETTER( lvipf_st, IListViewItemPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter, SelectedForeground, FALSE )
static const IListViewItemPresenterStaticsVtbl lvipf_st_vtbl = { lvipf_st_QueryInterface, lvipf_st_AddRef, lvipf_st_Release, lvipf_st_GetIids, lvipf_st_GetRuntimeClassName, lvipf_st_GetTrustLevel, lvipf_st_get_SelectionCheckMarkVisualEnabledProperty, lvipf_st_get_PointerOverBackgroundProperty, lvipf_st_get_SelectedBackgroundProperty, lvipf_st_get_SelectedForegroundProperty };
DEFINE_IINSPECTABLE( lvipf_st2, IListViewItemPresenterStatics2, struct lvip_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( lvipf_st2, IListViewItemPresenterStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter, CheckMode, FALSE )
XAML_DEFINE_DP_GETTER( lvipf_st2, IListViewItemPresenterStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter, PressedBackground, FALSE )
static const IListViewItemPresenterStatics2Vtbl lvipf_st2_vtbl = { lvipf_st2_QueryInterface, lvipf_st2_AddRef, lvipf_st2_Release, lvipf_st2_GetIids, lvipf_st2_GetRuntimeClassName, lvipf_st2_GetTrustLevel, lvipf_st2_get_CheckModeProperty, lvipf_st2_get_PressedBackgroundProperty };
static struct lvip_factory lvipf_inst = { { &lvipf_vtbl }, { &lvipf_cf_vtbl }, { &lvipf_st_vtbl }, { &lvipf_st2_vtbl } };

/* ============================================================================
 * ComboBox (Composable, Inherits Selector)
 * ============================================================================ */
struct xaml_combo_box
{
    struct xaml_selector sel;
    IComboBox IComboBox_iface;
    IComboBox2 IComboBox2_iface;
    IComboBox3 IComboBox3_iface;
    IComboBox4 IComboBox4_iface;
    IComboBox5 IComboBox5_iface;
    IComboBox6 IComboBox6_iface;
    IComboBoxOverrides IComboBoxOverrides_iface;
    boolean is_drop_down_open;
    boolean is_editable;
    boolean is_selection_box_highlighted;
    DOUBLE max_drop_down_height;
    IInspectable *header;
    IDataTemplate *header_template;
    HSTRING placeholder_text;
    LightDismissOverlayMode light_dismiss_mode;
    boolean is_text_search_enabled;
    ComboBoxSelectionChangedTrigger sel_changed_trigger;
    IBrush *placeholder_foreground;
    HSTRING text;
    IStyle *text_box_style;
    IInspectable *description;
    struct xaml_event_list ev_dd_closed;
    struct xaml_event_list ev_dd_opened;
    struct xaml_event_list ev_text_submitted;
};
DEFINE_XAML_IINSPECTABLE( cbox, IComboBox, struct xaml_combo_box, &impl->sel.ic.ctrl.fe.ui.obj )
static HRESULT WINAPI cbox_get_IsDropDownOpen( IComboBox *i, boolean *v ) { *v = impl_from_IComboBox( i )->is_drop_down_open; return S_OK; }
static HRESULT WINAPI cbox_put_IsDropDownOpen( IComboBox *i, boolean v )
{
    struct xaml_combo_box *c = impl_from_IComboBox( i );
    if (c->is_drop_down_open != v)
    {
        c->is_drop_down_open = v;
        xaml_ctrl_fire_event_handler( v ? &c->ev_dd_opened : &c->ev_dd_closed, c->sel.ic.ctrl.fe.ui.obj.outer, NULL );
    }
    return S_OK;
}
static HRESULT WINAPI cbox_get_IsEditable( IComboBox *i, boolean *v ) { *v = impl_from_IComboBox( i )->is_editable; return S_OK; }
static HRESULT WINAPI cbox_get_IsSelectionBoxHighlighted( IComboBox *i, boolean *v ) { *v = impl_from_IComboBox( i )->is_selection_box_highlighted; return S_OK; }
XAML_DEFINE_VAL_PROP( cbox, IComboBox, struct xaml_combo_box, MaxDropDownHeight, max_drop_down_height, DOUBLE )
static HRESULT WINAPI cbox_get_SelectionBoxItem( IComboBox *i, IInspectable **v ) { return xaml_return_iface( impl_from_IComboBox( i )->sel.selected_item, (void **)v ); }
static HRESULT WINAPI cbox_get_SelectionBoxItemTemplate( IComboBox *i, IDataTemplate **v ) { return xaml_return_iface( impl_from_IComboBox( i )->sel.ic.item_template, (void **)v ); }
static HRESULT WINAPI cbox_get_TemplateSettings( IComboBox *i, IComboBoxTemplateSettings **v ) { *v = NULL; return S_OK; }
XAML_DEFINE_EVENT_PROP( cbox, IComboBox, struct xaml_combo_box, DropDownClosed, ev_dd_closed, __FIEventHandler_1_IInspectable )
XAML_DEFINE_EVENT_PROP( cbox, IComboBox, struct xaml_combo_box, DropDownOpened, ev_dd_opened, __FIEventHandler_1_IInspectable )
static const IComboBoxVtbl cbox_vtbl =
{
    cbox_QueryInterface, cbox_AddRef, cbox_Release, cbox_GetIids, cbox_GetRuntimeClassName, cbox_GetTrustLevel,
    cbox_get_IsDropDownOpen, cbox_put_IsDropDownOpen, cbox_get_IsEditable, cbox_get_IsSelectionBoxHighlighted,
    cbox_get_MaxDropDownHeight, cbox_put_MaxDropDownHeight, cbox_get_SelectionBoxItem, cbox_get_SelectionBoxItemTemplate,
    cbox_get_TemplateSettings, cbox_add_DropDownClosed, cbox_remove_DropDownClosed, cbox_add_DropDownOpened, cbox_remove_DropDownOpened,
};
DEFINE_XAML_IINSPECTABLE( cbox2, IComboBox2, struct xaml_combo_box, &impl->sel.ic.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( cbox2, IComboBox2, struct xaml_combo_box, Header, header, IInspectable )
XAML_DEFINE_IFACE_PROP( cbox2, IComboBox2, struct xaml_combo_box, HeaderTemplate, header_template, IDataTemplate )
XAML_DEFINE_HSTR_PROP( cbox2, IComboBox2, struct xaml_combo_box, PlaceholderText, placeholder_text )
static const IComboBox2Vtbl cbox2_vtbl =
{ cbox2_QueryInterface, cbox2_AddRef, cbox2_Release, cbox2_GetIids, cbox2_GetRuntimeClassName, cbox2_GetTrustLevel, cbox2_get_Header, cbox2_put_Header, cbox2_get_HeaderTemplate, cbox2_put_HeaderTemplate, cbox2_get_PlaceholderText, cbox2_put_PlaceholderText };
DEFINE_XAML_IINSPECTABLE( cbox3, IComboBox3, struct xaml_combo_box, &impl->sel.ic.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( cbox3, IComboBox3, struct xaml_combo_box, LightDismissOverlayMode, light_dismiss_mode, LightDismissOverlayMode )
XAML_DEFINE_VAL_PROP( cbox3, IComboBox3, struct xaml_combo_box, IsTextSearchEnabled, is_text_search_enabled, boolean )
static const IComboBox3Vtbl cbox3_vtbl =
{ cbox3_QueryInterface, cbox3_AddRef, cbox3_Release, cbox3_GetIids, cbox3_GetRuntimeClassName, cbox3_GetTrustLevel, cbox3_get_LightDismissOverlayMode, cbox3_put_LightDismissOverlayMode, cbox3_get_IsTextSearchEnabled, cbox3_put_IsTextSearchEnabled };
DEFINE_XAML_IINSPECTABLE( cbox4, IComboBox4, struct xaml_combo_box, &impl->sel.ic.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( cbox4, IComboBox4, struct xaml_combo_box, SelectionChangedTrigger, sel_changed_trigger, ComboBoxSelectionChangedTrigger )
static const IComboBox4Vtbl cbox4_vtbl =
{ cbox4_QueryInterface, cbox4_AddRef, cbox4_Release, cbox4_GetIids, cbox4_GetRuntimeClassName, cbox4_GetTrustLevel, cbox4_get_SelectionChangedTrigger, cbox4_put_SelectionChangedTrigger };
DEFINE_XAML_IINSPECTABLE( cbox5, IComboBox5, struct xaml_combo_box, &impl->sel.ic.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( cbox5, IComboBox5, struct xaml_combo_box, PlaceholderForeground, placeholder_foreground, IBrush )
static const IComboBox5Vtbl cbox5_vtbl =
{ cbox5_QueryInterface, cbox5_AddRef, cbox5_Release, cbox5_GetIids, cbox5_GetRuntimeClassName, cbox5_GetTrustLevel, cbox5_get_PlaceholderForeground, cbox5_put_PlaceholderForeground };
DEFINE_XAML_IINSPECTABLE( cbox6, IComboBox6, struct xaml_combo_box, &impl->sel.ic.ctrl.fe.ui.obj )
static HRESULT WINAPI cbox6_put_IsEditable( IComboBox6 *i, boolean v ) { impl_from_IComboBox6( i )->is_editable = v; return S_OK; }
XAML_DEFINE_HSTR_PROP( cbox6, IComboBox6, struct xaml_combo_box, Text, text )
XAML_DEFINE_IFACE_PROP( cbox6, IComboBox6, struct xaml_combo_box, TextBoxStyle, text_box_style, IStyle )
XAML_DEFINE_IFACE_PROP( cbox6, IComboBox6, struct xaml_combo_box, Description, description, IInspectable )
XAML_DEFINE_EVENT_PROP( cbox6, IComboBox6, struct xaml_combo_box, TextSubmitted, ev_text_submitted, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CComboBox_Windows__CUI__CXaml__CControls__CComboBoxTextSubmittedEventArgs )
static const IComboBox6Vtbl cbox6_vtbl =
{ cbox6_QueryInterface, cbox6_AddRef, cbox6_Release, cbox6_GetIids, cbox6_GetRuntimeClassName, cbox6_GetTrustLevel, cbox6_put_IsEditable, cbox6_get_Text, cbox6_put_Text, cbox6_get_TextBoxStyle, cbox6_put_TextBoxStyle, cbox6_get_Description, cbox6_put_Description, cbox6_add_TextSubmitted, cbox6_remove_TextSubmitted };
DEFINE_XAML_IINSPECTABLE( cbox_ov, IComboBoxOverrides, struct xaml_combo_box, &impl->sel.ic.ctrl.fe.ui.obj )
static HRESULT WINAPI cbox_ov_OnDropDownClosed( IComboBoxOverrides *i, IInspectable *e ) { return S_OK; }
static HRESULT WINAPI cbox_ov_OnDropDownOpened( IComboBoxOverrides *i, IInspectable *e ) { return S_OK; }
static const IComboBoxOverridesVtbl cbox_ov_vtbl =
{ cbox_ov_QueryInterface, cbox_ov_AddRef, cbox_ov_Release, cbox_ov_GetIids, cbox_ov_GetRuntimeClassName, cbox_ov_GetTrustLevel, cbox_ov_OnDropDownClosed, cbox_ov_OnDropDownOpened };

static HRESULT cbox_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_combo_box *c = CONTAINING_RECORD( o, struct xaml_combo_box, sel.ic.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IComboBox ))          { *out = &c->IComboBox_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBox2 ))         { *out = &c->IComboBox2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBox3 ))         { *out = &c->IComboBox3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBox4 ))         { *out = &c->IComboBox4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBox5 ))         { *out = &c->IComboBox5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBox6 ))         { *out = &c->IComboBox6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxOverrides )) { *out = &c->IComboBoxOverrides_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void cbox_destroy( struct xaml_object *o )
{
    struct xaml_combo_box *c = CONTAINING_RECORD( o, struct xaml_combo_box, sel.ic.ctrl.fe.ui.obj );
    if (c->header) IInspectable_Release( c->header );
    if (c->header_template) IDataTemplate_Release( c->header_template );
    if (c->placeholder_text) WindowsDeleteString( c->placeholder_text );
    if (c->placeholder_foreground) IBrush_Release( c->placeholder_foreground );
    if (c->text) WindowsDeleteString( c->text );
    if (c->text_box_style) IStyle_Release( c->text_box_style );
    if (c->description) IInspectable_Release( c->description );
    xaml_event_list_destroy( &c->ev_dd_closed );
    xaml_event_list_destroy( &c->ev_dd_opened );
    xaml_event_list_destroy( &c->ev_text_submitted );
}
static const struct xaml_vtable_hooks cbox_hooks = { &xaml_selector_hooks, cbox_qi, cbox_destroy };

struct cbox_factory
{
    IActivationFactory IActivationFactory_iface;
    IComboBoxFactory IComboBoxFactory_iface;
    IComboBoxStatics IComboBoxStatics_iface;
    IComboBoxStatics2 IComboBoxStatics2_iface;
    IComboBoxStatics3 IComboBoxStatics3_iface;
    IComboBoxStatics4 IComboBoxStatics4_iface;
    IComboBoxStatics5 IComboBoxStatics5_iface;
    IComboBoxStatics6 IComboBoxStatics6_iface;
};
static inline struct cbox_factory *cboxf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cbox_factory, IActivationFactory_iface ); }
static HRESULT WINAPI cboxf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct cbox_factory *f = cboxf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxFactory ))  { *o = &f->IComboBoxFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxStatics ))  { *o = &f->IComboBoxStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxStatics2 )) { *o = &f->IComboBoxStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxStatics3 )) { *o = &f->IComboBoxStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxStatics4 )) { *o = &f->IComboBoxStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxStatics5 )) { *o = &f->IComboBoxStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IComboBoxStatics6 )) { *o = &f->IComboBoxStatics6_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT cbox_create( IInspectable *outer, IInspectable **inner, IComboBox **out )
{
    struct xaml_combo_box *c = calloc( 1, sizeof(*c) ); if (!c) return E_OUTOFMEMORY;
    xaml_selector_init( &c->sel, XAML_CLASS_COMBO_BOX, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, &cbox_hooks, outer );
    c->IComboBox_iface.lpVtbl = &cbox_vtbl; c->IComboBox2_iface.lpVtbl = &cbox2_vtbl;
    c->IComboBox3_iface.lpVtbl = &cbox3_vtbl; c->IComboBox4_iface.lpVtbl = &cbox4_vtbl;
    c->IComboBox5_iface.lpVtbl = &cbox5_vtbl; c->IComboBox6_iface.lpVtbl = &cbox6_vtbl;
    c->IComboBoxOverrides_iface.lpVtbl = &cbox_ov_vtbl;
    c->max_drop_down_height = INFINITY;
    c->is_text_search_enabled = TRUE;
    xaml_event_list_init( &c->ev_dd_closed ); xaml_event_list_init( &c->ev_dd_opened ); xaml_event_list_init( &c->ev_text_submitted );
    if (inner) { *inner = &c->sel.ic.ctrl.fe.ui.obj.inner_inspectable; *out = &c->IComboBox_iface; IInspectable_AddRef( c->sel.ic.ctrl.fe.ui.obj.outer ); } else *out = &c->IComboBox_iface;
    return S_OK;
}
static HRESULT WINAPI cboxf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return cbox_create( NULL, NULL, (IComboBox **)o ); }
static const IActivationFactoryVtbl cboxf_vtbl = { cboxf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, cboxf_ActivateInstance };
DEFINE_IINSPECTABLE( cboxf_cf, IComboBoxFactory, struct cbox_factory, IActivationFactory_iface )
static HRESULT WINAPI cboxf_CreateInstance( IComboBoxFactory *i, IInspectable *outer, IInspectable **inner, IComboBox **out ) { return cbox_create( outer, inner, out ); }
static const IComboBoxFactoryVtbl cboxf_cf_vtbl = { cboxf_cf_QueryInterface, cboxf_cf_AddRef, cboxf_cf_Release, cboxf_cf_GetIids, cboxf_cf_GetRuntimeClassName, cboxf_cf_GetTrustLevel, cboxf_CreateInstance };

DEFINE_IINSPECTABLE( cboxf_st, IComboBoxStatics, struct cbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cboxf_st, IComboBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, IsDropDownOpen, FALSE )
XAML_DEFINE_DP_GETTER( cboxf_st, IComboBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, MaxDropDownHeight, FALSE )
static const IComboBoxStaticsVtbl cboxf_st_vtbl = { cboxf_st_QueryInterface, cboxf_st_AddRef, cboxf_st_Release, cboxf_st_GetIids, cboxf_st_GetRuntimeClassName, cboxf_st_GetTrustLevel, cboxf_st_get_IsDropDownOpenProperty, cboxf_st_get_MaxDropDownHeightProperty };
DEFINE_IINSPECTABLE( cboxf_st2, IComboBoxStatics2, struct cbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cboxf_st2, IComboBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, Header, FALSE )
XAML_DEFINE_DP_GETTER( cboxf_st2, IComboBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, HeaderTemplate, FALSE )
XAML_DEFINE_DP_GETTER( cboxf_st2, IComboBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, PlaceholderText, FALSE )
static const IComboBoxStatics2Vtbl cboxf_st2_vtbl = { cboxf_st2_QueryInterface, cboxf_st2_AddRef, cboxf_st2_Release, cboxf_st2_GetIids, cboxf_st2_GetRuntimeClassName, cboxf_st2_GetTrustLevel, cboxf_st2_get_HeaderProperty, cboxf_st2_get_HeaderTemplateProperty, cboxf_st2_get_PlaceholderTextProperty };
DEFINE_IINSPECTABLE( cboxf_st3, IComboBoxStatics3, struct cbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cboxf_st3, IComboBoxStatics3, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, LightDismissOverlayMode, FALSE )
XAML_DEFINE_DP_GETTER( cboxf_st3, IComboBoxStatics3, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, IsTextSearchEnabled, FALSE )
static const IComboBoxStatics3Vtbl cboxf_st3_vtbl = { cboxf_st3_QueryInterface, cboxf_st3_AddRef, cboxf_st3_Release, cboxf_st3_GetIids, cboxf_st3_GetRuntimeClassName, cboxf_st3_GetTrustLevel, cboxf_st3_get_LightDismissOverlayModeProperty, cboxf_st3_get_IsTextSearchEnabledProperty };
DEFINE_IINSPECTABLE( cboxf_st4, IComboBoxStatics4, struct cbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cboxf_st4, IComboBoxStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, SelectionChangedTrigger, FALSE )
static const IComboBoxStatics4Vtbl cboxf_st4_vtbl = { cboxf_st4_QueryInterface, cboxf_st4_AddRef, cboxf_st4_Release, cboxf_st4_GetIids, cboxf_st4_GetRuntimeClassName, cboxf_st4_GetTrustLevel, cboxf_st4_get_SelectionChangedTriggerProperty };
DEFINE_IINSPECTABLE( cboxf_st5, IComboBoxStatics5, struct cbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cboxf_st5, IComboBoxStatics5, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, PlaceholderForeground, FALSE )
static const IComboBoxStatics5Vtbl cboxf_st5_vtbl = { cboxf_st5_QueryInterface, cboxf_st5_AddRef, cboxf_st5_Release, cboxf_st5_GetIids, cboxf_st5_GetRuntimeClassName, cboxf_st5_GetTrustLevel, cboxf_st5_get_PlaceholderForegroundProperty };
DEFINE_IINSPECTABLE( cboxf_st6, IComboBoxStatics6, struct cbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cboxf_st6, IComboBoxStatics6, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, IsEditable, FALSE )
XAML_DEFINE_DP_GETTER( cboxf_st6, IComboBoxStatics6, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, Text, FALSE )
XAML_DEFINE_DP_GETTER( cboxf_st6, IComboBoxStatics6, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, TextBoxStyle, FALSE )
XAML_DEFINE_DP_GETTER( cboxf_st6, IComboBoxStatics6, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox, Description, FALSE )
static const IComboBoxStatics6Vtbl cboxf_st6_vtbl = { cboxf_st6_QueryInterface, cboxf_st6_AddRef, cboxf_st6_Release, cboxf_st6_GetIids, cboxf_st6_GetRuntimeClassName, cboxf_st6_GetTrustLevel, cboxf_st6_get_IsEditableProperty, cboxf_st6_get_TextProperty, cboxf_st6_get_TextBoxStyleProperty, cboxf_st6_get_DescriptionProperty };
static struct cbox_factory cboxf_inst = { { &cboxf_vtbl }, { &cboxf_cf_vtbl }, { &cboxf_st_vtbl }, { &cboxf_st2_vtbl }, { &cboxf_st3_vtbl }, { &cboxf_st4_vtbl }, { &cboxf_st5_vtbl }, { &cboxf_st6_vtbl } };

/* ============================================================================
 * ItemsStackPanel, ItemsWrapGrid, VirtualizingStackPanel, ListBox, ListBoxItem
 * ============================================================================ */
struct xaml_isp { struct xaml_panel panel; IItemsStackPanel IItemsStackPanel_iface; Orientation orientation; INT32 first_vis; INT32 last_vis; };
DEFINE_XAML_IINSPECTABLE( isp, IItemsStackPanel, struct xaml_isp, &impl->panel.fe.ui.obj )
XAML_DEFINE_VAL_PROP( isp, IItemsStackPanel, struct xaml_isp, Orientation, orientation, Orientation )
static HRESULT WINAPI isp_get_FirstVisibleIndex( IItemsStackPanel *i, INT32 *v ) { *v = impl_from_IItemsStackPanel( i )->first_vis; return S_OK; }
static HRESULT WINAPI isp_get_LastVisibleIndex( IItemsStackPanel *i, INT32 *v ) { *v = impl_from_IItemsStackPanel( i )->last_vis; return S_OK; }
static const IItemsStackPanelVtbl isp_vtbl = { isp_QueryInterface, isp_AddRef, isp_Release, isp_GetIids, isp_GetRuntimeClassName, isp_GetTrustLevel, isp_get_Orientation, isp_put_Orientation, isp_get_FirstVisibleIndex, isp_get_LastVisibleIndex };
static HRESULT isp_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_isp *p = CONTAINING_RECORD( o, struct xaml_isp, panel.fe.ui.obj ); if (IsEqualGUID( r, &IID_IItemsStackPanel )) { *out = &p->IItemsStackPanel_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks isp_hooks = { &xaml_panel_hooks, isp_qi, NULL };

struct xaml_iwg { struct xaml_panel panel; IItemsWrapGrid IItemsWrapGrid_iface; Orientation orientation; DOUBLE item_w; DOUBLE item_h; INT32 max_rc; };
DEFINE_XAML_IINSPECTABLE( iwg, IItemsWrapGrid, struct xaml_iwg, &impl->panel.fe.ui.obj )
XAML_DEFINE_VAL_PROP( iwg, IItemsWrapGrid, struct xaml_iwg, Orientation, orientation, Orientation )
XAML_DEFINE_VAL_PROP( iwg, IItemsWrapGrid, struct xaml_iwg, ItemWidth, item_w, DOUBLE )
XAML_DEFINE_VAL_PROP( iwg, IItemsWrapGrid, struct xaml_iwg, ItemHeight, item_h, DOUBLE )
XAML_DEFINE_VAL_PROP( iwg, IItemsWrapGrid, struct xaml_iwg, MaximumRowsOrColumns, max_rc, INT32 )
static const IItemsWrapGridVtbl iwg_vtbl = { iwg_QueryInterface, iwg_AddRef, iwg_Release, iwg_GetIids, iwg_GetRuntimeClassName, iwg_GetTrustLevel, iwg_get_Orientation, iwg_put_Orientation, iwg_get_ItemWidth, iwg_put_ItemWidth, iwg_get_ItemHeight, iwg_put_ItemHeight, iwg_get_MaximumRowsOrColumns, iwg_put_MaximumRowsOrColumns };
static HRESULT iwg_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_iwg *p = CONTAINING_RECORD( o, struct xaml_iwg, panel.fe.ui.obj ); if (IsEqualGUID( r, &IID_IItemsWrapGrid )) { *out = &p->IItemsWrapGrid_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks iwg_hooks = { &xaml_panel_hooks, iwg_qi, NULL };

static HRESULT WINAPI items_simple_af_QI( IActivationFactory *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = i; return S_OK; } *o = NULL; return E_NOINTERFACE; }

static HRESULT WINAPI ispf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_isp *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_panel_init( &p->panel, XAML_CLASS_ITEMS_STACK_PANEL, RuntimeClass_Windows_UI_Xaml_Controls_ItemsStackPanel, &isp_hooks, NULL ); p->IItemsStackPanel_iface.lpVtbl = &isp_vtbl; p->orientation = Orientation_Vertical; p->first_vis = -1; p->last_vis = -1; *o = (IInspectable *)&p->IItemsStackPanel_iface; return S_OK; }
static const IActivationFactoryVtbl ispf_vtbl = { items_simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ispf_ActivateInstance };
static IActivationFactory ispf_inst = { &ispf_vtbl };

static HRESULT WINAPI iwgf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_iwg *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_panel_init( &p->panel, XAML_CLASS_ITEMS_WRAP_GRID, RuntimeClass_Windows_UI_Xaml_Controls_ItemsWrapGrid, &iwg_hooks, NULL ); p->IItemsWrapGrid_iface.lpVtbl = &iwg_vtbl; p->orientation = Orientation_Vertical; p->item_w = NAN; p->item_h = NAN; p->max_rc = -1; *o = (IInspectable *)&p->IItemsWrapGrid_iface; return S_OK; }
static const IActivationFactoryVtbl iwgf_vtbl = { items_simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, iwgf_ActivateInstance };
static IActivationFactory iwgf_inst = { &iwgf_vtbl };

static HRESULT WINAPI vspf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_panel *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_panel_init( p, XAML_CLASS_VIRTUALIZING_STACK_PANEL, L"Windows.UI.Xaml.Controls.VirtualizingStackPanel", &xaml_panel_hooks, NULL ); *o = (IInspectable *)&p->IPanel_iface; return S_OK; }
static const IActivationFactoryVtbl vspf_vtbl = { items_simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, vspf_ActivateInstance };
static IActivationFactory vspf_inst = { &vspf_vtbl };

static HRESULT WINAPI lbf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_selector *s = calloc( 1, sizeof(*s) ); if (!s) return E_OUTOFMEMORY; xaml_selector_init( s, XAML_CLASS_LIST_BOX, L"Windows.UI.Xaml.Controls.ListBox", &xaml_selector_hooks, NULL ); *o = (IInspectable *)&s->ISelector_iface; return S_OK; }
static const IActivationFactoryVtbl lbf_vtbl = { items_simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, lbf_ActivateInstance };
static IActivationFactory lbf_inst = { &lbf_vtbl };

static HRESULT WINAPI lbif_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_selector_item *s = calloc( 1, sizeof(*s) ); if (!s) return E_OUTOFMEMORY; xaml_selector_item_init( s, XAML_CLASS_LIST_BOX_ITEM, L"Windows.UI.Xaml.Controls.ListBoxItem", &xaml_selector_item_hooks, NULL ); *o = (IInspectable *)&s->ISelectorItem_iface; return S_OK; }
static const IActivationFactoryVtbl lbif_vtbl = { items_simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, lbif_ActivateInstance };
static IActivationFactory lbif_inst = { &lbif_vtbl };

/* ============================================================================
 * ContentDialog (Composable, ShowAsync returning IAsyncOperation<ContentDialogResult>)
 * ============================================================================ */
struct cd_async_op
{
    IAsyncOperation_ContentDialogResult op_iface;
    IAsyncInfo info_iface;
    LONG ref;
    ContentDialogResult result;
    __FIAsyncOperationCompletedHandler_1_ContentDialogResult *handler;
};
static inline struct cd_async_op *cdao_from( IAsyncOperation_ContentDialogResult *i ) { return CONTAINING_RECORD( i, struct cd_async_op, op_iface ); }
static HRESULT WINAPI cdao_QI( IAsyncOperation_ContentDialogResult *i, REFIID r, void **o )
{
    struct cd_async_op *op = cdao_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IAsyncOperation_ContentDialogResult ))
    { *o = &op->op_iface; InterlockedIncrement( &op->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IAsyncInfo )) { *o = &op->info_iface; InterlockedIncrement( &op->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cdao_AddRef( IAsyncOperation_ContentDialogResult *i ) { return InterlockedIncrement( &cdao_from( i )->ref ); }
static ULONG WINAPI cdao_Release( IAsyncOperation_ContentDialogResult *i )
{ struct cd_async_op *op = cdao_from( i ); ULONG ref = InterlockedDecrement( &op->ref ); if (!ref) { if (op->handler) IUnknown_Release( (IUnknown *)op->handler ); free( op ); } return ref; }
static HRESULT WINAPI cdao_GetIids( IAsyncOperation_ContentDialogResult *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI cdao_GetRuntimeClassName( IAsyncOperation_ContentDialogResult *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI cdao_GetTrustLevel( IAsyncOperation_ContentDialogResult *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cdao_put_Completed( IAsyncOperation_ContentDialogResult *i, __FIAsyncOperationCompletedHandler_1_ContentDialogResult *h )
{
    struct cd_async_op *op = cdao_from( i );
    xaml_replace_iface( (void **)&op->handler, h );
    if (h) h->lpVtbl->Invoke( h, i, Completed );
    return S_OK;
}
static HRESULT WINAPI cdao_get_Completed( IAsyncOperation_ContentDialogResult *i, __FIAsyncOperationCompletedHandler_1_ContentDialogResult **h )
{ return xaml_return_iface( cdao_from( i )->handler, (void **)h ); }
static HRESULT WINAPI cdao_GetResults( IAsyncOperation_ContentDialogResult *i, ContentDialogResult *res ) { *res = cdao_from( i )->result; return S_OK; }
static const IAsyncOperation_ContentDialogResultVtbl cdao_vtbl =
{ cdao_QI, cdao_AddRef, cdao_Release, cdao_GetIids, cdao_GetRuntimeClassName, cdao_GetTrustLevel, cdao_put_Completed, cdao_get_Completed, cdao_GetResults };
DEFINE_IINSPECTABLE_( cdao_ai, IAsyncInfo, struct cd_async_op, cdao_from_ai, info_iface, &impl->op_iface )
static HRESULT WINAPI cdao_ai_get_Id( IAsyncInfo *i, UINT32 *v ) { *v = 1; return S_OK; }
static HRESULT WINAPI cdao_ai_get_Status( IAsyncInfo *i, AsyncStatus *v ) { *v = Completed; return S_OK; }
static HRESULT WINAPI cdao_ai_get_ErrorCode( IAsyncInfo *i, HRESULT *v ) { *v = S_OK; return S_OK; }
static HRESULT WINAPI cdao_ai_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI cdao_ai_Close( IAsyncInfo *i ) { return S_OK; }
static const IAsyncInfoVtbl cdao_ai_vtbl =
{ cdao_ai_QueryInterface, cdao_ai_AddRef, cdao_ai_Release, cdao_ai_GetIids, cdao_ai_GetRuntimeClassName, cdao_ai_GetTrustLevel, cdao_ai_get_Id, cdao_ai_get_Status, cdao_ai_get_ErrorCode, cdao_ai_Cancel, cdao_ai_Close };

struct xaml_content_dialog
{
    struct xaml_content_control cc;
    IContentDialog IContentDialog_iface;
    IInspectable *title;
    HSTRING primary_text;
    HSTRING secondary_text;
    boolean primary_enabled;
    boolean secondary_enabled;
    boolean full_size;
};
DEFINE_XAML_IINSPECTABLE( cdlg, IContentDialog, struct xaml_content_dialog, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( cdlg, IContentDialog, struct xaml_content_dialog, Title, title, IInspectable )
XAML_DEFINE_HSTR_PROP( cdlg, IContentDialog, struct xaml_content_dialog, PrimaryButtonText, primary_text )
XAML_DEFINE_HSTR_PROP( cdlg, IContentDialog, struct xaml_content_dialog, SecondaryButtonText, secondary_text )
XAML_DEFINE_VAL_PROP( cdlg, IContentDialog, struct xaml_content_dialog, IsPrimaryButtonEnabled, primary_enabled, boolean )
XAML_DEFINE_VAL_PROP( cdlg, IContentDialog, struct xaml_content_dialog, IsSecondaryButtonEnabled, secondary_enabled, boolean )
XAML_DEFINE_VAL_PROP( cdlg, IContentDialog, struct xaml_content_dialog, FullSizeDesired, full_size, boolean )
static HRESULT WINAPI cdlg_ShowAsync( IContentDialog *i, IAsyncOperation_ContentDialogResult **res )
{
    struct cd_async_op *op;
    if (!res) return E_POINTER;
    op = calloc( 1, sizeof(*op) );
    if (!op) return E_OUTOFMEMORY;
    op->op_iface.lpVtbl = &cdao_vtbl;
    op->info_iface.lpVtbl = &cdao_ai_vtbl;
    op->ref = 1;
    op->result = ContentDialogResult_None;
    *res = &op->op_iface;
    return S_OK;
}
static HRESULT WINAPI cdlg_Hide( IContentDialog *i ) { return S_OK; }
static const IContentDialogVtbl cdlg_vtbl =
{
    cdlg_QueryInterface, cdlg_AddRef, cdlg_Release, cdlg_GetIids, cdlg_GetRuntimeClassName, cdlg_GetTrustLevel,
    cdlg_get_Title, cdlg_put_Title, cdlg_get_PrimaryButtonText, cdlg_put_PrimaryButtonText,
    cdlg_get_SecondaryButtonText, cdlg_put_SecondaryButtonText, cdlg_get_IsPrimaryButtonEnabled, cdlg_put_IsPrimaryButtonEnabled,
    cdlg_get_IsSecondaryButtonEnabled, cdlg_put_IsSecondaryButtonEnabled, cdlg_get_FullSizeDesired, cdlg_put_FullSizeDesired,
    cdlg_ShowAsync, cdlg_Hide,
};
static HRESULT cdlg_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_content_dialog *d = CONTAINING_RECORD( o, struct xaml_content_dialog, cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IContentDialog )) { *out = &d->IContentDialog_iface; return S_OK; } return E_NOINTERFACE; }
static void cdlg_destroy( struct xaml_object *o ) { struct xaml_content_dialog *d = CONTAINING_RECORD( o, struct xaml_content_dialog, cc.ctrl.fe.ui.obj ); if (d->title) IInspectable_Release( d->title ); if (d->primary_text) WindowsDeleteString( d->primary_text ); if (d->secondary_text) WindowsDeleteString( d->secondary_text ); }
static const struct xaml_vtable_hooks cdlg_hooks = { &xaml_content_control_hooks, cdlg_qi, cdlg_destroy };
struct cdlg_factory { IActivationFactory IActivationFactory_iface; IContentDialogFactory IContentDialogFactory_iface; };
static inline struct cdlg_factory *cdlgf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cdlg_factory, IActivationFactory_iface ); }
static HRESULT WINAPI cdlgf_QI( IActivationFactory *i, REFIID r, void **o ) { struct cdlg_factory *f = cdlgf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IContentDialogFactory )) { *o = &f->IContentDialogFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT cdlg_create( IInspectable *outer, IInspectable **inner, IContentDialog **out )
{ struct xaml_content_dialog *d = calloc( 1, sizeof(*d) ); if (!d) return E_OUTOFMEMORY; xaml_content_control_init( &d->cc, XAML_CLASS_CONTENT_DIALOG, RuntimeClass_Windows_UI_Xaml_Controls_ContentDialog, &cdlg_hooks, outer ); d->IContentDialog_iface.lpVtbl = &cdlg_vtbl; d->primary_enabled = TRUE; d->secondary_enabled = TRUE; if (inner) { *inner = &d->cc.ctrl.fe.ui.obj.inner_inspectable; *out = &d->IContentDialog_iface; IInspectable_AddRef( d->cc.ctrl.fe.ui.obj.outer ); } else *out = &d->IContentDialog_iface; return S_OK; }
static HRESULT WINAPI cdlgf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return cdlg_create( NULL, NULL, (IContentDialog **)o ); }
static const IActivationFactoryVtbl cdlgf_vtbl = { cdlgf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, cdlgf_ActivateInstance };
DEFINE_IINSPECTABLE( cdlgf_cf, IContentDialogFactory, struct cdlg_factory, IActivationFactory_iface )
static HRESULT WINAPI cdlgf_CreateInstance( IContentDialogFactory *i, IInspectable *outer, IInspectable **inner, IContentDialog **out ) { return cdlg_create( outer, inner, out ); }
static const IContentDialogFactoryVtbl cdlgf_cf_vtbl = { cdlgf_cf_QueryInterface, cdlgf_cf_AddRef, cdlgf_cf_Release, cdlgf_cf_GetIids, cdlgf_cf_GetRuntimeClassName, cdlgf_cf_GetTrustLevel, cdlgf_CreateInstance };
static struct cdlg_factory cdlgf_inst = { { &cdlgf_vtbl }, { &cdlgf_cf_vtbl } };

/* ============================================================================
 * ItemClickEventArgs & Interactive Selector / ListViewBase Click Handling
 * ============================================================================ */
static const GUID IID_IItemClickEventArgs_winmd =
    { 0x9c314242, 0xf29a, 0x494d, { 0xa3, 0xa5, 0xd4, 0xc7, 0xb2, 0xa4, 0x68, 0x52 } };

struct xaml_item_click_args
{
    IItemClickEventArgs IItemClickEventArgs_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *clicked_item;
    IInspectable *original_source;
};
static inline struct xaml_item_click_args *ica_from( IItemClickEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_item_click_args, IItemClickEventArgs_iface ); }
static inline struct xaml_item_click_args *ica_from_routed( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_item_click_args, IRoutedEventArgs_iface ); }

static HRESULT WINAPI ica_QI( IItemClickEventArgs *i, REFIID r, void **o )
{
    struct xaml_item_click_args *a = ica_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IItemClickEventArgs ) ||
        IsEqualGUID( r, &IID_IItemClickEventArgs_winmd ))
    { *o = &a->IItemClickEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    { *o = &a->IRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ica_AddRef( IItemClickEventArgs *i ) { return InterlockedIncrement( &ica_from( i )->ref ); }
static ULONG WINAPI ica_Release( IItemClickEventArgs *i )
{
    struct xaml_item_click_args *a = ica_from( i );
    ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref)
    {
        if (a->clicked_item) IInspectable_Release( a->clicked_item );
        if (a->original_source) IInspectable_Release( a->original_source );
        free( a );
    }
    return ref;
}
static HRESULT WINAPI ica_GetIids( IItemClickEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ica_GetRuntimeClassName( IItemClickEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_ItemClickEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_ItemClickEventArgs ), n ); }
static HRESULT WINAPI ica_GetTrustLevel( IItemClickEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ica_get_ClickedItem( IItemClickEventArgs *i, IInspectable **v )
{ return xaml_return_iface( ica_from( i )->clicked_item, (void **)v ); }
static const IItemClickEventArgsVtbl ica_vtbl =
{ ica_QI, ica_AddRef, ica_Release, ica_GetIids, ica_GetRuntimeClassName, ica_GetTrustLevel, ica_get_ClickedItem };

static HRESULT WINAPI ica_r_QI( IRoutedEventArgs *i, REFIID r, void **o ) { return ica_QI( &ica_from_routed( i )->IItemClickEventArgs_iface, r, o ); }
static ULONG WINAPI ica_r_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &ica_from_routed( i )->ref ); }
static ULONG WINAPI ica_r_Release( IRoutedEventArgs *i ) { return ica_Release( &ica_from_routed( i )->IItemClickEventArgs_iface ); }
static HRESULT WINAPI ica_r_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ica_r_GetRuntimeClassName( IRoutedEventArgs *i, HSTRING *n ) { return ica_GetRuntimeClassName( &ica_from_routed( i )->IItemClickEventArgs_iface, n ); }
static HRESULT WINAPI ica_r_GetTrustLevel( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ica_r_get_OriginalSource( IRoutedEventArgs *i, IInspectable **v )
{ return xaml_return_iface( ica_from_routed( i )->original_source, (void **)v ); }
static const IRoutedEventArgsVtbl ica_r_vtbl =
{ ica_r_QI, ica_r_AddRef, ica_r_Release, ica_r_GetIids, ica_r_GetRuntimeClassName, ica_r_GetTrustLevel, ica_r_get_OriginalSource };

static BOOL items_has_hooks( struct xaml_uielement *elem, const struct xaml_vtable_hooks *target )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return FALSE;
    for (h = elem->obj.hooks; h; h = h->base)
        if (h == target) return TRUE;
    return FALSE;
}

BOOL xaml_items_handle_click( struct xaml_uielement *hit )
{
    struct xaml_uielement *cur = hit;
    struct xaml_selector_item *si = NULL;
    struct xaml_selector *sel = NULL;
    UINT32 depth = 0;
    IInspectable *item_obj = NULL;

    while (cur && depth < 64)
    {
        if (!si && items_has_hooks( cur, &xaml_selector_item_hooks ))
            si = (struct xaml_selector_item *)cur;
        else if (items_has_hooks( cur, &xaml_selector_hooks ))
        {
            sel = (struct xaml_selector *)cur;
            break;
        }
        cur = cur->parent;
        depth++;
    }

    if (!si && sel && sel->ic.ctrl.fe.ui.obj.class_id == XAML_CLASS_COMBO_BOX)
    {
        struct xaml_combo_box *cb = (struct xaml_combo_box *)sel;
        cbox_put_IsDropDownOpen( &cb->IComboBox_iface, !cb->is_drop_down_open );
        return TRUE;
    }

    if (!si) return FALSE;
    if (!si->cc.ctrl.is_enabled) return FALSE;

    item_obj = si->cc.ctrl.fe.data_context ? si->cc.ctrl.fe.data_context
             : (si->cc.content ? si->cc.content : si->cc.ctrl.fe.ui.obj.outer);
    if (item_obj) IInspectable_AddRef( item_obj );

    if (sel && sel->ic.ctrl.is_enabled)
    {
        IInspectable *sel_outer = sel->ic.ctrl.fe.ui.obj.outer;
        BOOL is_lvb = items_has_hooks( &sel->ic.ctrl.fe.ui, &xaml_list_view_base_hooks );
        ListViewSelectionMode mode = ListViewSelectionMode_Single;

        if (sel_outer) IInspectable_AddRef( sel_outer );
        if (is_lvb) mode = ((struct xaml_list_view_base *)sel)->selection_mode;

        if (mode != ListViewSelectionMode_None)
        {
            si->is_selected = TRUE;
            xaml_object_notify_property_changed( &si->cc.ctrl.fe.ui.obj, L"IsSelected" );
            sel_put_SelectedItem( &sel->ISelector_iface, item_obj );
            xaml_uielement_invalidate_visual( &si->cc.ctrl.fe.ui );
        }

        if (is_lvb)
        {
            struct xaml_list_view_base *lvb = (struct xaml_list_view_base *)sel;
            if (lvb->is_item_click_enabled && !list_empty( &lvb->ev_item_click.handlers ))
            {
                struct xaml_item_click_args *a = calloc( 1, sizeof(*a) );
                if (a)
                {
                    a->IItemClickEventArgs_iface.lpVtbl = &ica_vtbl;
                    a->IRoutedEventArgs_iface.lpVtbl = &ica_r_vtbl;
                    a->ref = 1;
                    a->clicked_item = item_obj;
                    if (item_obj) IInspectable_AddRef( item_obj );
                    a->original_source = si->cc.ctrl.fe.ui.obj.outer;
                    if (a->original_source) IInspectable_AddRef( a->original_source );
                    xaml_ctrl_fire_event_handler( &lvb->ev_item_click, sel_outer, (IInspectable *)&a->IItemClickEventArgs_iface );
                    IItemClickEventArgs_Release( &a->IItemClickEventArgs_iface );
                }
            }
        }

        if (sel->ic.ctrl.fe.ui.obj.class_id == XAML_CLASS_COMBO_BOX)
            cbox_put_IsDropDownOpen( &((struct xaml_combo_box *)sel)->IComboBox_iface, FALSE );

        /* If this Selector is the SuggestionsList inside an AutoSuggestBox, choose & submit suggestion */
        {
            struct xaml_uielement *anc = sel->ic.ctrl.fe.ui.parent;
            UINT32 d = 0;
            while (anc && d < 16)
            {
                if (anc->obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX)
                {
                    xaml_autosuggestbox_choose_suggestion( anc, item_obj, TRUE );
                    break;
                }
                anc = anc->parent;
                d++;
            }
        }

        if (sel_outer) IInspectable_Release( sel_outer );
    }
    else
    {
        si->is_selected = !si->is_selected;
        xaml_object_notify_property_changed( &si->cc.ctrl.fe.ui.obj, L"IsSelected" );
        xaml_uielement_invalidate_visual( &si->cc.ctrl.fe.ui );
    }

    if (item_obj) IInspectable_Release( item_obj );
    return TRUE;
}

/* ============================================================================
 * Items Controls Activation Factory Dispatcher
 * ============================================================================ */
HRESULT xaml_items_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    IActivationFactory *af = NULL;

    TRACE( "class %s\n", debugstr_w( class_name ) );

    if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ItemsControl ))               af = &icf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Selector ))   af = &self_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_SelectorItem )) af = &sif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_SelectionChangedEventArgs )) af = &scaf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ListViewBase ))          af = &lvbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ListView ))              af = &lvf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_GridView ))              af = &gvf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ListViewItem ))          af = &lvif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_GridViewItem ))          af = &gvif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ListViewItemPresenter )) af = &lvipf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ComboBox ))              af = &cboxf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ComboBoxItem ))          af = &cbif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ItemsStackPanel ))       af = &ispf_inst;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ItemsWrapGrid ))         af = &iwgf_inst;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ContentDialog ))         af = &cdlgf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, L"Windows.UI.Xaml.Controls.ListBox" ))                         af = &lbf_inst;
    else if (!wcscmp( class_name, L"Windows.UI.Xaml.Controls.ListBoxItem" ))                     af = &lbif_inst;
    else if (!wcscmp( class_name, L"Windows.UI.Xaml.Controls.VirtualizingStackPanel" ))          af = &vspf_inst;

    if (!af) return CLASS_E_CLASSNOTAVAILABLE;
    return IActivationFactory_QueryInterface( af, riid, out );
}
