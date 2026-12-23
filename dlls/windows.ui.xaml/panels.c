/* WinRT Windows.UI.Xaml Panels & Layout Controls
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
 * UIElementCollection (IVector<UIElement*>, IIterable<UIElement*>, IUIElementCollection)
 * ============================================================================ */
struct xaml_uie_iter
{
    IIterator_UIElement IIterator_UIElement_iface;
    LONG ref;
    IUIElement **items;
    UINT32 count;
    UINT32 index;
};

static inline struct xaml_uie_iter *uie_iter_from( IIterator_UIElement *i )
{
    return CONTAINING_RECORD( i, struct xaml_uie_iter, IIterator_UIElement_iface );
}

static HRESULT WINAPI uie_iter_QI( IIterator_UIElement *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IIterator_UIElement ))
    {
        *o = i;
        InterlockedIncrement( &uie_iter_from( i )->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI uie_iter_AddRef( IIterator_UIElement *i ) { return InterlockedIncrement( &uie_iter_from( i )->ref ); }
static ULONG WINAPI uie_iter_Release( IIterator_UIElement *i )
{
    struct xaml_uie_iter *impl = uie_iter_from( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IUIElement_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI uie_iter_GetIids( IIterator_UIElement *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI uie_iter_GetRuntimeClassName( IIterator_UIElement *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI uie_iter_GetTrustLevel( IIterator_UIElement *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI uie_iter_get_Current( IIterator_UIElement *i, IUIElement **v )
{
    struct xaml_uie_iter *impl = uie_iter_from( i );
    if (!v) return E_POINTER;
    if (impl->index >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[impl->index];
    if (*v) IUIElement_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI uie_iter_get_HasCurrent( IIterator_UIElement *i, boolean *v )
{
    struct xaml_uie_iter *impl = uie_iter_from( i );
    if (!v) return E_POINTER;
    *v = (impl->index < impl->count);
    return S_OK;
}
static HRESULT WINAPI uie_iter_MoveNext( IIterator_UIElement *i, boolean *v )
{
    struct xaml_uie_iter *impl = uie_iter_from( i );
    if (!v) return E_POINTER;
    if (impl->index < impl->count) impl->index++;
    *v = (impl->index < impl->count);
    return S_OK;
}
static HRESULT WINAPI uie_iter_GetMany( IIterator_UIElement *i, UINT32 cap, IUIElement **items, UINT32 *actual )
{
    struct xaml_uie_iter *impl = uie_iter_from( i );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        if (items[n]) IUIElement_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IIterator_UIElementVtbl uie_iter_vtbl =
{
    uie_iter_QI, uie_iter_AddRef, uie_iter_Release,
    uie_iter_GetIids, uie_iter_GetRuntimeClassName, uie_iter_GetTrustLevel,
    uie_iter_get_Current, uie_iter_get_HasCurrent, uie_iter_MoveNext, uie_iter_GetMany,
};

struct xaml_uielement_collection
{
    IVector_UIElement IVector_UIElement_iface;
    IVectorView_UIElement IVectorView_UIElement_iface;
    IIterable_UIElement IIterable_UIElement_iface;
    IUIElementCollection IUIElementCollection_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct xaml_generic_weak_ref *weak_ref;
    LONG ref;
    struct xaml_uielement *owner; /* weak back-pointer */
    IUIElement **items;
    UINT32 count;
    UINT32 capacity;
};

static inline struct xaml_uielement_collection *uiec_from_vec( IVector_UIElement *i )
{
    return CONTAINING_RECORD( i, struct xaml_uielement_collection, IVector_UIElement_iface );
}

static HRESULT WINAPI uiec_QI( IVector_UIElement *i, REFIID r, void **o )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IVector_UIElement ))
    {
        *o = &impl->IVector_UIElement_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IIterable_UIElement ))
    {
        *o = &impl->IIterable_UIElement_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IUIElementCollection ))
    {
        *o = &impl->IUIElementCollection_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IVectorView_UIElement ))
    {
        *o = &impl->IVectorView_UIElement_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IWeakReferenceSource ))
    {
        *o = &impl->IWeakReferenceSource_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI uiec_AddRef( IVector_UIElement *i ) { return InterlockedIncrement( &uiec_from_vec( i )->ref ); }
static ULONG WINAPI uiec_Release( IVector_UIElement *i )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        xaml_generic_weak_ref_invalidate( &impl->weak_ref );
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IUIElement_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI uiec_GetIids( IVector_UIElement *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI uiec_GetRuntimeClassName( IVector_UIElement *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_UIElementCollection,
                                wcslen( RuntimeClass_Windows_UI_Xaml_Controls_UIElementCollection ), n );
}
static HRESULT WINAPI uiec_GetTrustLevel( IVector_UIElement *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static void uiec_sync_owner( struct xaml_uielement_collection *impl )
{
    UINT32 k;
    if (!impl->owner) return;
    xaml_uielement_clear_children( impl->owner );
    for (k = 0; k < impl->count; k++)
    {
        struct xaml_uielement *ch = xaml_uielement_from_inspectable( (IInspectable *)impl->items[k] );
        if (ch) xaml_uielement_add_child( impl->owner, ch );
    }
    xaml_uielement_invalidate_measure( impl->owner );
}

static HRESULT WINAPI uiec_GetAt( IVector_UIElement *i, UINT32 idx, IUIElement **v )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[idx];
    if (*v) IUIElement_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI uiec_get_Size( IVector_UIElement *i, UINT32 *v )
{
    if (!v) return E_POINTER;
    *v = uiec_from_vec( i )->count;
    return S_OK;
}
static HRESULT WINAPI uiec_GetView( IVector_UIElement *i, IVectorView_UIElement **v )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    if (!v) return E_POINTER;
    *v = &impl->IVectorView_UIElement_iface;
    InterlockedIncrement( &impl->ref );
    return S_OK;
}
static HRESULT WINAPI uiec_IndexOf( IVector_UIElement *i, IUIElement *elem, UINT32 *idx, BOOLEAN *found )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    UINT32 k;
    if (!idx || !found) return E_POINTER;
    *idx = 0;
    *found = FALSE;
    for (k = 0; k < impl->count; k++)
    {
        if (impl->items[k] == elem) { *idx = k; *found = TRUE; return S_OK; }
    }
    return S_OK;
}
static HRESULT WINAPI uiec_SetAt( IVector_UIElement *i, UINT32 idx, IUIElement *elem )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (elem) IUIElement_AddRef( elem );
    if (impl->items[idx]) IUIElement_Release( impl->items[idx] );
    impl->items[idx] = elem;
    uiec_sync_owner( impl );
    return S_OK;
}
static HRESULT WINAPI uiec_InsertAt( IVector_UIElement *i, UINT32 idx, IUIElement *elem )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count >= impl->capacity)
    {
        UINT32 nc = impl->capacity ? impl->capacity * 2 : 4;
        IUIElement **arr = realloc( impl->items, nc * sizeof(*arr) );
        if (!arr) return E_OUTOFMEMORY;
        impl->items = arr;
        impl->capacity = nc;
    }
    if (idx < impl->count)
        memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = elem;
    if (elem) IUIElement_AddRef( elem );
    impl->count++;
    uiec_sync_owner( impl );
    return S_OK;
}
static HRESULT WINAPI uiec_RemoveAt( IVector_UIElement *i, UINT32 idx )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) IUIElement_Release( impl->items[idx] );
    if (idx + 1 < impl->count)
        memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    uiec_sync_owner( impl );
    return S_OK;
}
static HRESULT WINAPI uiec_Append( IVector_UIElement *i, IUIElement *elem )
{
    return uiec_InsertAt( i, uiec_from_vec( i )->count, elem );
}
static HRESULT WINAPI uiec_RemoveAtEnd( IVector_UIElement *i )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    if (!impl->count) return E_BOUNDS;
    return uiec_RemoveAt( i, impl->count - 1 );
}
static HRESULT WINAPI uiec_Clear( IVector_UIElement *i )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++) if (impl->items[k]) IUIElement_Release( impl->items[k] );
    impl->count = 0;
    uiec_sync_owner( impl );
    return S_OK;
}
static HRESULT WINAPI uiec_GetMany( IVector_UIElement *i, UINT32 start, UINT32 cap, IUIElement **items, UINT32 *actual )
{
    struct xaml_uielement_collection *impl = uiec_from_vec( i );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IUIElement_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI uiec_ReplaceAll( IVector_UIElement *i, UINT32 count, IUIElement **items )
{
    UINT32 k;
    uiec_Clear( i );
    for (k = 0; k < count; k++) uiec_Append( i, items[k] );
    return S_OK;
}
static const IVector_UIElementVtbl uiec_vec_vtbl =
{
    uiec_QI, uiec_AddRef, uiec_Release,
    uiec_GetIids, uiec_GetRuntimeClassName, uiec_GetTrustLevel,
    uiec_GetAt, uiec_get_Size, uiec_GetView, uiec_IndexOf, uiec_SetAt,
    uiec_InsertAt, uiec_RemoveAt, uiec_Append, uiec_RemoveAtEnd, uiec_Clear,
    uiec_GetMany, uiec_ReplaceAll,
};

DEFINE_IINSPECTABLE( uiec_vv, IVectorView_UIElement, struct xaml_uielement_collection, IVector_UIElement_iface )
static HRESULT WINAPI uiec_vv_GetAt( IVectorView_UIElement *i, UINT32 idx, IUIElement **v )
{ return uiec_GetAt( &impl_from_IVectorView_UIElement( i )->IVector_UIElement_iface, idx, v ); }
static HRESULT WINAPI uiec_vv_get_Size( IVectorView_UIElement *i, UINT32 *v )
{ return uiec_get_Size( &impl_from_IVectorView_UIElement( i )->IVector_UIElement_iface, v ); }
static HRESULT WINAPI uiec_vv_IndexOf( IVectorView_UIElement *i, IUIElement *e, UINT32 *idx, BOOLEAN *f )
{ return uiec_IndexOf( &impl_from_IVectorView_UIElement( i )->IVector_UIElement_iface, e, idx, f ); }
static HRESULT WINAPI uiec_vv_GetMany( IVectorView_UIElement *i, UINT32 s, UINT32 c, IUIElement **items, UINT32 *a )
{ return uiec_GetMany( &impl_from_IVectorView_UIElement( i )->IVector_UIElement_iface, s, c, items, a ); }
static const IVectorView_UIElementVtbl uiec_vv_vtbl =
{
    uiec_vv_QueryInterface, uiec_vv_AddRef, uiec_vv_Release,
    uiec_vv_GetIids, uiec_vv_GetRuntimeClassName, uiec_vv_GetTrustLevel,
    uiec_vv_GetAt, uiec_vv_get_Size, uiec_vv_IndexOf, uiec_vv_GetMany,
};

DEFINE_IINSPECTABLE( uiec_it, IIterable_UIElement, struct xaml_uielement_collection, IVector_UIElement_iface )
static HRESULT WINAPI uiec_it_First( IIterable_UIElement *i, IIterator_UIElement **v )
{
    struct xaml_uielement_collection *impl = impl_from_IIterable_UIElement( i );
    struct xaml_uie_iter *it;
    UINT32 k;
    if (!v) return E_POINTER;
    it = calloc( 1, sizeof(*it) );
    if (!it) return E_OUTOFMEMORY;
    it->IIterator_UIElement_iface.lpVtbl = &uie_iter_vtbl;
    it->ref = 1;
    it->count = impl->count;
    if (impl->count)
    {
        it->items = calloc( impl->count, sizeof(*it->items) );
        if (!it->items) { free( it ); return E_OUTOFMEMORY; }
        for (k = 0; k < impl->count; k++)
        {
            it->items[k] = impl->items[k];
            if (it->items[k]) IUIElement_AddRef( it->items[k] );
        }
    }
    *v = &it->IIterator_UIElement_iface;
    return S_OK;
}
static const IIterable_UIElementVtbl uiec_it_vtbl =
{
    uiec_it_QueryInterface, uiec_it_AddRef, uiec_it_Release,
    uiec_it_GetIids, uiec_it_GetRuntimeClassName, uiec_it_GetTrustLevel,
    uiec_it_First,
};

DEFINE_IINSPECTABLE( uiec_col, IUIElementCollection, struct xaml_uielement_collection, IVector_UIElement_iface )
static HRESULT WINAPI uiec_col_Move( IUIElementCollection *i, UINT32 old_idx, UINT32 new_idx )
{
    struct xaml_uielement_collection *impl = impl_from_IUIElementCollection( i );
    IUIElement *elem;
    if (old_idx >= impl->count || new_idx >= impl->count) return E_BOUNDS;
    if (old_idx == new_idx) return S_OK;
    elem = impl->items[old_idx];
    if (old_idx < new_idx)
        memmove( &impl->items[old_idx], &impl->items[old_idx + 1], (new_idx - old_idx) * sizeof(*impl->items) );
    else
        memmove( &impl->items[new_idx + 1], &impl->items[new_idx], (old_idx - new_idx) * sizeof(*impl->items) );
    impl->items[new_idx] = elem;
    uiec_sync_owner( impl );
    return S_OK;
}
static const IUIElementCollectionVtbl uiec_col_vtbl =
{
    uiec_col_QueryInterface, uiec_col_AddRef, uiec_col_Release,
    uiec_col_GetIids, uiec_col_GetRuntimeClassName, uiec_col_GetTrustLevel,
    uiec_col_Move,
};

static HRESULT WINAPI uiec_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return uiec_QI( &CONTAINING_RECORD( i, struct xaml_uielement_collection, IWeakReferenceSource_iface )->IVector_UIElement_iface, r, o ); }
static ULONG WINAPI uiec_wrs_AddRef( IWeakReferenceSource *i )
{ return uiec_AddRef( &CONTAINING_RECORD( i, struct xaml_uielement_collection, IWeakReferenceSource_iface )->IVector_UIElement_iface ); }
static ULONG WINAPI uiec_wrs_Release( IWeakReferenceSource *i )
{ return uiec_Release( &CONTAINING_RECORD( i, struct xaml_uielement_collection, IWeakReferenceSource_iface )->IVector_UIElement_iface ); }
static HRESULT WINAPI uiec_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct xaml_uielement_collection *c = CONTAINING_RECORD( i, struct xaml_uielement_collection, IWeakReferenceSource_iface );
    return xaml_generic_weak_ref_get( &c->weak_ref, (IUnknown *)&c->IVector_UIElement_iface, wr );
}
static const IWeakReferenceSourceVtbl uiec_wrs_vtbl =
{ uiec_wrs_QI, uiec_wrs_AddRef, uiec_wrs_Release, uiec_wrs_GetWeakReference };

HRESULT xaml_uielement_collection_create( struct xaml_uielement *owner, IVector_UIElement **out )
{
    struct xaml_uielement_collection *c;
    if (!out) return E_POINTER;
    c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    c->IVector_UIElement_iface.lpVtbl = &uiec_vec_vtbl;
    c->IVectorView_UIElement_iface.lpVtbl = &uiec_vv_vtbl;
    c->IIterable_UIElement_iface.lpVtbl = &uiec_it_vtbl;
    c->IUIElementCollection_iface.lpVtbl = &uiec_col_vtbl;
    c->IWeakReferenceSource_iface.lpVtbl = &uiec_wrs_vtbl;
    c->ref = 1;
    c->owner = owner;
    *out = &c->IVector_UIElement_iface;
    return S_OK;
}

/* ============================================================================
 * Panel (Composable Base)
 * ============================================================================ */
DEFINE_XAML_IINSPECTABLE( panel, IPanel, struct xaml_panel, &impl->fe.ui.obj )
static HRESULT WINAPI panel_get_Children( IPanel *i, IVector_UIElement **v )
{
    struct xaml_panel *p = impl_from_IPanel( i );
    if (!v) return E_POINTER;
    if (!p->children) xaml_uielement_collection_create( &p->fe.ui, &p->children );
    return xaml_return_iface( p->children, (void **)v );
}
XAML_DEFINE_IFACE_PROP( panel, IPanel, struct xaml_panel, Background, background, IBrush )
static HRESULT WINAPI panel_get_IsItemsHost( IPanel *i, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPanel( i )->is_items_host;
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( panel, IPanel, struct xaml_panel, ChildrenTransitions, children_transitions, IVector_Transition )
static const IPanelVtbl panel_vtbl =
{
    panel_QueryInterface, panel_AddRef, panel_Release,
    panel_GetIids, panel_GetRuntimeClassName, panel_GetTrustLevel,
    panel_get_Children, panel_get_Background, panel_put_Background,
    panel_get_IsItemsHost, panel_get_ChildrenTransitions, panel_put_ChildrenTransitions,
};

DEFINE_XAML_IINSPECTABLE( panel2, IPanel2, struct xaml_panel, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( panel2, IPanel2, struct xaml_panel, BackgroundTransition, background_transition, IBrushTransition )
static const IPanel2Vtbl panel2_vtbl =
{
    panel2_QueryInterface, panel2_AddRef, panel2_Release,
    panel2_GetIids, panel2_GetRuntimeClassName, panel2_GetTrustLevel,
    panel2_get_BackgroundTransition, panel2_put_BackgroundTransition,
};

static HRESULT panel_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_panel *p = CONTAINING_RECORD( o, struct xaml_panel, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IPanel ))  { *out = &p->IPanel_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPanel2 )) { *out = &p->IPanel2_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void panel_destroy( struct xaml_object *o )
{
    struct xaml_panel *p = CONTAINING_RECORD( o, struct xaml_panel, fe.ui.obj );
    if (p->children)
    {
        struct xaml_uielement_collection *c = uiec_from_vec( p->children );
        c->owner = NULL;
        IVector_UIElement_Release( p->children );
    }
    if (p->background) IBrush_Release( p->background );
    if (p->children_transitions) IVector_Transition_Release( p->children_transitions );
    if (p->background_transition) IBrushTransition_Release( p->background_transition );
}

static HRESULT panel_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_panel *p = CONTAINING_RECORD( o, struct xaml_panel, fe.ui.obj );
    if (!wcscmp( name, L"Background" ))
    {
        IBrush *br = NULL;
        if (SUCCEEDED(xaml_unbox_brush( val, &br )))
        {
            xaml_replace_iface( (void **)&p->background, br );
            if (br) IBrush_Release( br );
            xaml_uielement_invalidate_visual( &p->fe.ui );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}

static HRESULT panel_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_panel *p = CONTAINING_RECORD( o, struct xaml_panel, fe.ui.obj );
    if (!wcscmp( name, L"Children" ))
    {
        IVector_UIElement *ch = NULL;
        panel_get_Children( &p->IPanel_iface, &ch );
        *val = (IInspectable *)ch;
        return S_OK;
    }
    if (!wcscmp( name, L"Background" ))
        return xaml_return_iface( p->background, (void **)val );
    return E_NOTIMPL;
}

static HRESULT panel_add_child_content( struct xaml_object *o, IInspectable *child )
{
    struct xaml_panel *p = CONTAINING_RECORD( o, struct xaml_panel, fe.ui.obj );
    IUIElement *uie = NULL;
    if (!child) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&uie )))
    {
        IVector_UIElement *ch = NULL;
        panel_get_Children( &p->IPanel_iface, &ch );
        if (ch)
        {
            IVector_UIElement_Append( ch, uie );
            IVector_UIElement_Release( ch );
        }
        IUIElement_Release( uie );
        return S_OK;
    }
    return E_NOTIMPL;
}

const struct xaml_vtable_hooks xaml_panel_hooks =
{
    &xaml_frameworkelement_hooks,
    panel_qi, panel_destroy,
    NULL, NULL, NULL, NULL, NULL, NULL,
    panel_set_prop, panel_get_prop, panel_add_child_content, NULL,
};

void xaml_panel_init( struct xaml_panel *p, enum xaml_class_id class_id,
                      const WCHAR *runtime_class_name,
                      const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_frameworkelement_init( &p->fe, class_id, runtime_class_name,
                                hooks ? hooks : &xaml_panel_hooks, outer );
    p->IPanel_iface.lpVtbl = &panel_vtbl;
    p->IPanel2_iface.lpVtbl = &panel2_vtbl;
}

struct panel_factory
{
    IActivationFactory IActivationFactory_iface;
    IPanelFactory IPanelFactory_iface;
    IPanelStatics IPanelStatics_iface;
};
static inline struct panel_factory *panelf_from_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct panel_factory, IActivationFactory_iface ); }
static HRESULT WINAPI panelf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct panel_factory *f = panelf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPanelFactory )) { *o = &f->IPanelFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPanelStatics )) { *o = &f->IPanelStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl panelf_vtbl =
{
    panelf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName,
    xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl,
};
DEFINE_IINSPECTABLE( panelf_cf, IPanelFactory, struct panel_factory, IActivationFactory_iface )
static HRESULT WINAPI panelf_CreateInstance( IPanelFactory *i, IInspectable *outer, IInspectable **inner, IPanel **out )
{
    struct xaml_panel *p;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    xaml_panel_init( p, XAML_CLASS_PANEL, RuntimeClass_Windows_UI_Xaml_Controls_Panel, &xaml_panel_hooks, outer );
    if (inner) { *inner = &p->fe.ui.obj.inner_inspectable; *out = &p->IPanel_iface; IInspectable_AddRef( p->fe.ui.obj.outer ); }
    else *out = &p->IPanel_iface;
    return S_OK;
}
static const IPanelFactoryVtbl panelf_cf_vtbl =
{
    panelf_cf_QueryInterface, panelf_cf_AddRef, panelf_cf_Release,
    panelf_cf_GetIids, panelf_cf_GetRuntimeClassName, panelf_cf_GetTrustLevel,
    panelf_CreateInstance,
};
DEFINE_IINSPECTABLE( panelf_st, IPanelStatics, struct panel_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( panelf_st, IPanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_Panel, Background, FALSE )
XAML_DEFINE_DP_GETTER( panelf_st, IPanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_Panel, IsItemsHost, FALSE )
XAML_DEFINE_DP_GETTER( panelf_st, IPanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_Panel, ChildrenTransitions, FALSE )
static const IPanelStaticsVtbl panelf_st_vtbl =
{
    panelf_st_QueryInterface, panelf_st_AddRef, panelf_st_Release,
    panelf_st_GetIids, panelf_st_GetRuntimeClassName, panelf_st_GetTrustLevel,
    panelf_st_get_BackgroundProperty, panelf_st_get_IsItemsHostProperty, panelf_st_get_ChildrenTransitionsProperty,
};
static struct panel_factory panelf_inst = { { &panelf_vtbl }, { &panelf_cf_vtbl }, { &panelf_st_vtbl } };

/* ============================================================================
 * RowDefinition, ColumnDefinition & Their Collections
 * ============================================================================ */
struct xaml_row_def
{
    struct xaml_object obj;
    IRowDefinition IRowDefinition_iface;
    GridLength height;
    DOUBLE min_height;
    DOUBLE max_height;
    DOUBLE actual_height;
};

DEFINE_XAML_IINSPECTABLE( rdef, IRowDefinition, struct xaml_row_def, &impl->obj )
XAML_DEFINE_VAL_PROP( rdef, IRowDefinition, struct xaml_row_def, Height, height, GridLength )
XAML_DEFINE_VAL_PROP( rdef, IRowDefinition, struct xaml_row_def, MaxHeight, max_height, DOUBLE )
XAML_DEFINE_VAL_PROP( rdef, IRowDefinition, struct xaml_row_def, MinHeight, min_height, DOUBLE )
static HRESULT WINAPI rdef_get_ActualHeight( IRowDefinition *i, DOUBLE *v )
{ if (!v) return E_POINTER; *v = impl_from_IRowDefinition( i )->actual_height; return S_OK; }
static const IRowDefinitionVtbl rdef_vtbl =
{
    rdef_QueryInterface, rdef_AddRef, rdef_Release,
    rdef_GetIids, rdef_GetRuntimeClassName, rdef_GetTrustLevel,
    rdef_get_Height, rdef_put_Height, rdef_get_MaxHeight, rdef_put_MaxHeight,
    rdef_get_MinHeight, rdef_put_MinHeight, rdef_get_ActualHeight,
};

static HRESULT rdef_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_row_def *rd = CONTAINING_RECORD( o, struct xaml_row_def, obj );
    if (IsEqualGUID( r, &IID_IRowDefinition )) { *out = &rd->IRowDefinition_iface; return S_OK; }
    return E_NOINTERFACE;
}
static HRESULT rdef_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_row_def *rd = CONTAINING_RECORD( o, struct xaml_row_def, obj );
    if (!wcscmp( name, L"Height" ))
    {
        GridLength gl;
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_grid_length( val, &gl ))) { rd->height = gl; return S_OK; }
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { rd->height.Value = d; rd->height.GridUnitType = GridUnitType_Pixel; return S_OK; }
    }
    else if (!wcscmp( name, L"MinHeight" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { rd->min_height = d; return S_OK; }
    }
    else if (!wcscmp( name, L"MaxHeight" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { rd->max_height = d; return S_OK; }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks rdef_hooks =
{ &xaml_dependency_object_hooks, rdef_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, rdef_set_prop, NULL, NULL, NULL };

struct xaml_col_def
{
    struct xaml_object obj;
    IColumnDefinition IColumnDefinition_iface;
    GridLength width;
    DOUBLE min_width;
    DOUBLE max_width;
    DOUBLE actual_width;
};

DEFINE_XAML_IINSPECTABLE( cdef, IColumnDefinition, struct xaml_col_def, &impl->obj )
XAML_DEFINE_VAL_PROP( cdef, IColumnDefinition, struct xaml_col_def, Width, width, GridLength )
XAML_DEFINE_VAL_PROP( cdef, IColumnDefinition, struct xaml_col_def, MaxWidth, max_width, DOUBLE )
XAML_DEFINE_VAL_PROP( cdef, IColumnDefinition, struct xaml_col_def, MinWidth, min_width, DOUBLE )
static HRESULT WINAPI cdef_get_ActualWidth( IColumnDefinition *i, DOUBLE *v )
{ if (!v) return E_POINTER; *v = impl_from_IColumnDefinition( i )->actual_width; return S_OK; }
static const IColumnDefinitionVtbl cdef_vtbl =
{
    cdef_QueryInterface, cdef_AddRef, cdef_Release,
    cdef_GetIids, cdef_GetRuntimeClassName, cdef_GetTrustLevel,
    cdef_get_Width, cdef_put_Width, cdef_get_MaxWidth, cdef_put_MaxWidth,
    cdef_get_MinWidth, cdef_put_MinWidth, cdef_get_ActualWidth,
};

static HRESULT cdef_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_col_def *cd = CONTAINING_RECORD( o, struct xaml_col_def, obj );
    if (IsEqualGUID( r, &IID_IColumnDefinition )) { *out = &cd->IColumnDefinition_iface; return S_OK; }
    return E_NOINTERFACE;
}
static HRESULT cdef_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_col_def *cd = CONTAINING_RECORD( o, struct xaml_col_def, obj );
    if (!wcscmp( name, L"Width" ))
    {
        GridLength gl;
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_grid_length( val, &gl ))) { cd->width = gl; return S_OK; }
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { cd->width.Value = d; cd->width.GridUnitType = GridUnitType_Pixel; return S_OK; }
    }
    else if (!wcscmp( name, L"MinWidth" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { cd->min_width = d; return S_OK; }
    }
    else if (!wcscmp( name, L"MaxWidth" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { cd->max_width = d; return S_OK; }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks cdef_hooks =
{ &xaml_dependency_object_hooks, cdef_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, cdef_set_prop, NULL, NULL, NULL };

/* RowDefinition & ColumnDefinition Factories */
struct rdef_factory { IActivationFactory IActivationFactory_iface; IRowDefinitionStatics IRowDefinitionStatics_iface; };
static inline struct rdef_factory *rdeff_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rdef_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rdeff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct rdef_factory *f = rdeff_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRowDefinitionStatics )) { *o = &f->IRowDefinitionStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI rdeff_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_row_def *rd;
    if (!o) return E_POINTER;
    rd = calloc( 1, sizeof(*rd) );
    if (!rd) return E_OUTOFMEMORY;
    xaml_object_init( &rd->obj, XAML_CLASS_ROW_DEFINITION, RuntimeClass_Windows_UI_Xaml_Controls_RowDefinition, &rdef_hooks, NULL );
    rd->IRowDefinition_iface.lpVtbl = &rdef_vtbl;
    rd->height.Value = 1.0;
    rd->height.GridUnitType = GridUnitType_Star;
    rd->min_height = 0.0;
    rd->max_height = INFINITY;
    *o = (IInspectable *)&rd->IRowDefinition_iface;
    return S_OK;
}
static const IActivationFactoryVtbl rdeff_vtbl =
{ rdeff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, rdeff_ActivateInstance };
DEFINE_IINSPECTABLE( rdeff_st, IRowDefinitionStatics, struct rdef_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rdeff_st, IRowDefinitionStatics, RuntimeClass_Windows_UI_Xaml_Controls_RowDefinition, Height, FALSE )
XAML_DEFINE_DP_GETTER( rdeff_st, IRowDefinitionStatics, RuntimeClass_Windows_UI_Xaml_Controls_RowDefinition, MaxHeight, FALSE )
XAML_DEFINE_DP_GETTER( rdeff_st, IRowDefinitionStatics, RuntimeClass_Windows_UI_Xaml_Controls_RowDefinition, MinHeight, FALSE )
static const IRowDefinitionStaticsVtbl rdeff_st_vtbl =
{ rdeff_st_QueryInterface, rdeff_st_AddRef, rdeff_st_Release, rdeff_st_GetIids, rdeff_st_GetRuntimeClassName, rdeff_st_GetTrustLevel, rdeff_st_get_HeightProperty, rdeff_st_get_MaxHeightProperty, rdeff_st_get_MinHeightProperty };
static struct rdef_factory rdeff_inst = { { &rdeff_vtbl }, { &rdeff_st_vtbl } };

struct cdef_factory { IActivationFactory IActivationFactory_iface; IColumnDefinitionStatics IColumnDefinitionStatics_iface; };
static inline struct cdef_factory *cdeff_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cdef_factory, IActivationFactory_iface ); }
static HRESULT WINAPI cdeff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct cdef_factory *f = cdeff_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IColumnDefinitionStatics )) { *o = &f->IColumnDefinitionStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI cdeff_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_col_def *cd;
    if (!o) return E_POINTER;
    cd = calloc( 1, sizeof(*cd) );
    if (!cd) return E_OUTOFMEMORY;
    xaml_object_init( &cd->obj, XAML_CLASS_COLUMN_DEFINITION, RuntimeClass_Windows_UI_Xaml_Controls_ColumnDefinition, &cdef_hooks, NULL );
    cd->IColumnDefinition_iface.lpVtbl = &cdef_vtbl;
    cd->width.Value = 1.0;
    cd->width.GridUnitType = GridUnitType_Star;
    cd->min_width = 0.0;
    cd->max_width = INFINITY;
    *o = (IInspectable *)&cd->IColumnDefinition_iface;
    return S_OK;
}
static const IActivationFactoryVtbl cdeff_vtbl =
{ cdeff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, cdeff_ActivateInstance };
DEFINE_IINSPECTABLE( cdeff_st, IColumnDefinitionStatics, struct cdef_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cdeff_st, IColumnDefinitionStatics, RuntimeClass_Windows_UI_Xaml_Controls_ColumnDefinition, Width, FALSE )
XAML_DEFINE_DP_GETTER( cdeff_st, IColumnDefinitionStatics, RuntimeClass_Windows_UI_Xaml_Controls_ColumnDefinition, MaxWidth, FALSE )
XAML_DEFINE_DP_GETTER( cdeff_st, IColumnDefinitionStatics, RuntimeClass_Windows_UI_Xaml_Controls_ColumnDefinition, MinWidth, FALSE )
static const IColumnDefinitionStaticsVtbl cdeff_st_vtbl =
{ cdeff_st_QueryInterface, cdeff_st_AddRef, cdeff_st_Release, cdeff_st_GetIids, cdeff_st_GetRuntimeClassName, cdeff_st_GetTrustLevel, cdeff_st_get_WidthProperty, cdeff_st_get_MaxWidthProperty, cdeff_st_get_MinWidthProperty };
static struct cdef_factory cdeff_inst = { { &cdeff_vtbl }, { &cdeff_st_vtbl } };

/* Generic typed vector macro for RowDefinitionCollection / ColumnDefinitionCollection */
#define DEFINE_TYPED_VECTOR( pfx, elem_t, vec_t, view_t, iterable_t, iter_t, cls_w ) \
struct pfx##_iter { iter_t iter_iface; LONG ref; elem_t **items; UINT32 count; UINT32 idx; }; \
static inline struct pfx##_iter *pfx##_it_from( iter_t *i ) { return CONTAINING_RECORD( i, struct pfx##_iter, iter_iface ); } \
static HRESULT WINAPI pfx##_it_QI( iter_t *i, REFIID r, void **o ) { \
    if (!o) return E_POINTER; \
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##iter_t )) \
    { *o = i; InterlockedIncrement( &pfx##_it_from( i )->ref ); return S_OK; } \
    *o = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI pfx##_it_AddRef( iter_t *i ) { return InterlockedIncrement( &pfx##_it_from( i )->ref ); } \
static ULONG WINAPI pfx##_it_Release( iter_t *i ) { \
    struct pfx##_iter *it = pfx##_it_from( i ); ULONG ref = InterlockedDecrement( &it->ref ); \
    if (!ref) { UINT32 k; for (k = 0; k < it->count; k++) if (it->items[k]) IUnknown_Release( (IUnknown *)it->items[k] ); free( it->items ); free( it ); } \
    return ref; \
} \
static HRESULT WINAPI pfx##_it_GetIids( iter_t *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; } \
static HRESULT WINAPI pfx##_it_GetRuntimeClassName( iter_t *i, HSTRING *n ) { *n = NULL; return S_OK; } \
static HRESULT WINAPI pfx##_it_GetTrustLevel( iter_t *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; } \
static HRESULT WINAPI pfx##_it_get_Current( iter_t *i, elem_t **v ) { \
    struct pfx##_iter *it = pfx##_it_from( i ); \
    if (!v) return E_POINTER; if (it->idx >= it->count) { *v = NULL; return E_BOUNDS; } \
    return xaml_return_iface( it->items[it->idx], (void **)v ); \
} \
static HRESULT WINAPI pfx##_it_get_HasCurrent( iter_t *i, boolean *v ) { *v = (pfx##_it_from( i )->idx < pfx##_it_from( i )->count); return S_OK; } \
static HRESULT WINAPI pfx##_it_MoveNext( iter_t *i, boolean *v ) { \
    struct pfx##_iter *it = pfx##_it_from( i ); if (it->idx < it->count) it->idx++; *v = (it->idx < it->count); return S_OK; \
} \
static HRESULT WINAPI pfx##_it_GetMany( iter_t *i, UINT32 cap, elem_t **items, UINT32 *a ) { \
    struct pfx##_iter *it = pfx##_it_from( i ); UINT32 n = 0; \
    while (n < cap && it->idx < it->count) { items[n] = it->items[it->idx++]; if (items[n]) IUnknown_AddRef( (IUnknown *)items[n] ); n++; } \
    *a = n; return S_OK; \
} \
static const iter_t##Vtbl pfx##_iter_vtbl = { pfx##_it_QI, pfx##_it_AddRef, pfx##_it_Release, pfx##_it_GetIids, pfx##_it_GetRuntimeClassName, pfx##_it_GetTrustLevel, pfx##_it_get_Current, pfx##_it_get_HasCurrent, pfx##_it_MoveNext, pfx##_it_GetMany }; \
struct pfx##_vec { vec_t vec_iface; view_t view_iface; iterable_t iterable_iface; LONG ref; struct xaml_uielement *owner; elem_t **items; UINT32 count; UINT32 cap; }; \
static inline struct pfx##_vec *pfx##_from( vec_t *i ) { return CONTAINING_RECORD( i, struct pfx##_vec, vec_iface ); } \
static HRESULT WINAPI pfx##_QI( vec_t *i, REFIID r, void **o ) { \
    struct pfx##_vec *v = pfx##_from( i ); if (!o) return E_POINTER; \
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##vec_t )) { *o = &v->vec_iface; InterlockedIncrement( &v->ref ); return S_OK; } \
    if (IsEqualGUID( r, &IID_##view_t )) { *o = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; } \
    if (IsEqualGUID( r, &IID_##iterable_t )) { *o = &v->iterable_iface; InterlockedIncrement( &v->ref ); return S_OK; } \
    *o = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI pfx##_AddRef( vec_t *i ) { return InterlockedIncrement( &pfx##_from( i )->ref ); } \
static ULONG WINAPI pfx##_Release( vec_t *i ) { \
    struct pfx##_vec *v = pfx##_from( i ); ULONG ref = InterlockedDecrement( &v->ref ); \
    if (!ref) { UINT32 k; for (k = 0; k < v->count; k++) if (v->items[k]) IUnknown_Release( (IUnknown *)v->items[k] ); free( v->items ); free( v ); } \
    return ref; \
} \
static HRESULT WINAPI pfx##_GetIids( vec_t *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; } \
static HRESULT WINAPI pfx##_GetRuntimeClassName( vec_t *i, HSTRING *n ) { return WindowsCreateString( cls_w, wcslen( cls_w ), n ); } \
static HRESULT WINAPI pfx##_GetTrustLevel( vec_t *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; } \
static HRESULT WINAPI pfx##_GetAt( vec_t *i, UINT32 idx, elem_t **val ) { \
    struct pfx##_vec *v = pfx##_from( i ); if (!val) return E_POINTER; if (idx >= v->count) { *val = NULL; return E_BOUNDS; } \
    return xaml_return_iface( v->items[idx], (void **)val ); \
} \
static HRESULT WINAPI pfx##_get_Size( vec_t *i, UINT32 *val ) { *val = pfx##_from( i )->count; return S_OK; } \
static HRESULT WINAPI pfx##_GetView( vec_t *i, view_t **val ) { struct pfx##_vec *v = pfx##_from( i ); *val = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; } \
static HRESULT WINAPI pfx##_IndexOf( vec_t *i, elem_t *el, UINT32 *idx, BOOLEAN *f ) { \
    struct pfx##_vec *v = pfx##_from( i ); UINT32 k; *idx = 0; *f = FALSE; \
    for (k = 0; k < v->count; k++) if (v->items[k] == el) { *idx = k; *f = TRUE; return S_OK; } return S_OK; \
} \
static HRESULT WINAPI pfx##_SetAt( vec_t *i, UINT32 idx, elem_t *el ) { \
    struct pfx##_vec *v = pfx##_from( i ); if (idx >= v->count) return E_BOUNDS; \
    xaml_replace_iface( (void **)&v->items[idx], el ); if (v->owner) xaml_uielement_invalidate_measure( v->owner ); return S_OK; \
} \
static HRESULT WINAPI pfx##_InsertAt( vec_t *i, UINT32 idx, elem_t *el ) { \
    struct pfx##_vec *v = pfx##_from( i ); if (idx > v->count) return E_BOUNDS; \
    if (v->count >= v->cap) { UINT32 nc = v->cap ? v->cap * 2 : 4; elem_t **a = realloc( v->items, nc * sizeof(*a) ); if (!a) return E_OUTOFMEMORY; v->items = a; v->cap = nc; } \
    if (idx < v->count) memmove( &v->items[idx + 1], &v->items[idx], (v->count - idx) * sizeof(*v->items) ); \
    v->items[idx] = el; if (el) IUnknown_AddRef( (IUnknown *)el ); v->count++; \
    if (v->owner) xaml_uielement_invalidate_measure( v->owner ); return S_OK; \
} \
static HRESULT WINAPI pfx##_RemoveAt( vec_t *i, UINT32 idx ) { \
    struct pfx##_vec *v = pfx##_from( i ); if (idx >= v->count) return E_BOUNDS; \
    if (v->items[idx]) IUnknown_Release( (IUnknown *)v->items[idx] ); \
    if (idx + 1 < v->count) memmove( &v->items[idx], &v->items[idx + 1], (v->count - idx - 1) * sizeof(*v->items) ); \
    v->count--; if (v->owner) xaml_uielement_invalidate_measure( v->owner ); return S_OK; \
} \
static HRESULT WINAPI pfx##_Append( vec_t *i, elem_t *el ) { return pfx##_InsertAt( i, pfx##_from( i )->count, el ); } \
static HRESULT WINAPI pfx##_RemoveAtEnd( vec_t *i ) { struct pfx##_vec *v = pfx##_from( i ); if (!v->count) return E_BOUNDS; return pfx##_RemoveAt( i, v->count - 1 ); } \
static HRESULT WINAPI pfx##_Clear( vec_t *i ) { \
    struct pfx##_vec *v = pfx##_from( i ); UINT32 k; \
    for (k = 0; k < v->count; k++) if (v->items[k]) IUnknown_Release( (IUnknown *)v->items[k] ); \
    v->count = 0; if (v->owner) xaml_uielement_invalidate_measure( v->owner ); return S_OK; \
} \
static HRESULT WINAPI pfx##_GetMany( vec_t *i, UINT32 s, UINT32 c, elem_t **items, UINT32 *a ) { \
    struct pfx##_vec *v = pfx##_from( i ); UINT32 n = 0; \
    while (n < c && s + n < v->count) { items[n] = v->items[s + n]; if (items[n]) IUnknown_AddRef( (IUnknown *)items[n] ); n++; } \
    *a = n; return S_OK; \
} \
static HRESULT WINAPI pfx##_ReplaceAll( vec_t *i, UINT32 c, elem_t **items ) { UINT32 k; pfx##_Clear( i ); for (k = 0; k < c; k++) pfx##_Append( i, items[k] ); return S_OK; } \
static const vec_t##Vtbl pfx##_vec_vtbl = { pfx##_QI, pfx##_AddRef, pfx##_Release, pfx##_GetIids, pfx##_GetRuntimeClassName, pfx##_GetTrustLevel, pfx##_GetAt, pfx##_get_Size, pfx##_GetView, pfx##_IndexOf, pfx##_SetAt, pfx##_InsertAt, pfx##_RemoveAt, pfx##_Append, pfx##_RemoveAtEnd, pfx##_Clear, pfx##_GetMany, pfx##_ReplaceAll }; \
DEFINE_IINSPECTABLE_( pfx##_vv, view_t, struct pfx##_vec, pfx##_from_vv, view_iface, &impl->vec_iface ) \
static HRESULT WINAPI pfx##_vv_GetAt( view_t *i, UINT32 idx, elem_t **val ) { return pfx##_GetAt( &pfx##_from_vv( i )->vec_iface, idx, val ); } \
static HRESULT WINAPI pfx##_vv_get_Size( view_t *i, UINT32 *val ) { return pfx##_get_Size( &pfx##_from_vv( i )->vec_iface, val ); } \
static HRESULT WINAPI pfx##_vv_IndexOf( view_t *i, elem_t *el, UINT32 *idx, BOOLEAN *f ) { return pfx##_IndexOf( &pfx##_from_vv( i )->vec_iface, el, idx, f ); } \
static HRESULT WINAPI pfx##_vv_GetMany( view_t *i, UINT32 s, UINT32 c, elem_t **items, UINT32 *a ) { return pfx##_GetMany( &pfx##_from_vv( i )->vec_iface, s, c, items, a ); } \
static const view_t##Vtbl pfx##_vv_vtbl = { pfx##_vv_QueryInterface, pfx##_vv_AddRef, pfx##_vv_Release, pfx##_vv_GetIids, pfx##_vv_GetRuntimeClassName, pfx##_vv_GetTrustLevel, pfx##_vv_GetAt, pfx##_vv_get_Size, pfx##_vv_IndexOf, pfx##_vv_GetMany }; \
DEFINE_IINSPECTABLE_( pfx##_ib, iterable_t, struct pfx##_vec, pfx##_from_ib, iterable_iface, &impl->vec_iface ) \
static HRESULT WINAPI pfx##_ib_First( iterable_t *i, iter_t **val ) { \
    struct pfx##_vec *v = pfx##_from_ib( i ); struct pfx##_iter *it; UINT32 k; \
    it = calloc( 1, sizeof(*it) ); if (!it) return E_OUTOFMEMORY; \
    it->iter_iface.lpVtbl = &pfx##_iter_vtbl; it->ref = 1; it->count = v->count; \
    if (v->count) { it->items = calloc( v->count, sizeof(*it->items) ); if (!it->items) { free( it ); return E_OUTOFMEMORY; } \
        for (k = 0; k < v->count; k++) { it->items[k] = v->items[k]; if (it->items[k]) IUnknown_AddRef( (IUnknown *)it->items[k] ); } } \
    *val = &it->iter_iface; return S_OK; \
} \
static const iterable_t##Vtbl pfx##_ib_vtbl = { pfx##_ib_QueryInterface, pfx##_ib_AddRef, pfx##_ib_Release, pfx##_ib_GetIids, pfx##_ib_GetRuntimeClassName, pfx##_ib_GetTrustLevel, pfx##_ib_First };

DEFINE_TYPED_VECTOR( rdefc, IRowDefinition, IVector_RowDefinition, IVectorView_RowDefinition, IIterable_RowDefinition, IIterator_RowDefinition, RuntimeClass_Windows_UI_Xaml_Controls_RowDefinitionCollection )
DEFINE_TYPED_VECTOR( cdefc, IColumnDefinition, IVector_ColumnDefinition, IVectorView_ColumnDefinition, IIterable_ColumnDefinition, IIterator_ColumnDefinition, RuntimeClass_Windows_UI_Xaml_Controls_ColumnDefinitionCollection )

HRESULT xaml_row_def_collection_create( struct xaml_uielement *owner, IVector_RowDefinition **out )
{
    struct rdefc_vec *v = calloc( 1, sizeof(*v) );
    if (!v) return E_OUTOFMEMORY;
    v->vec_iface.lpVtbl = &rdefc_vec_vtbl;
    v->view_iface.lpVtbl = &rdefc_vv_vtbl;
    v->iterable_iface.lpVtbl = &rdefc_ib_vtbl;
    v->ref = 1;
    v->owner = owner;
    *out = &v->vec_iface;
    return S_OK;
}

HRESULT xaml_col_def_collection_create( struct xaml_uielement *owner, IVector_ColumnDefinition **out )
{
    struct cdefc_vec *v = calloc( 1, sizeof(*v) );
    if (!v) return E_OUTOFMEMORY;
    v->vec_iface.lpVtbl = &cdefc_vec_vtbl;
    v->view_iface.lpVtbl = &cdefc_vv_vtbl;
    v->iterable_iface.lpVtbl = &cdefc_ib_vtbl;
    v->ref = 1;
    v->owner = owner;
    *out = &v->vec_iface;
    return S_OK;
}

/* ============================================================================
 * Grid (Real 2D Star / Auto / Pixel Layout + Attached Row/Column/Span)
 * ============================================================================ */
struct xaml_grid
{
    struct xaml_panel panel;
    IGrid IGrid_iface;
    IGrid2 IGrid2_iface;
    IGrid3 IGrid3_iface;
    IGrid4 IGrid4_iface;
    IVector_RowDefinition *row_defs;
    IVector_ColumnDefinition *col_defs;
    IBrush *border_brush;
    Thickness border_thickness;
    CornerRadius corner_radius;
    Thickness padding;
    DOUBLE row_spacing;
    DOUBLE col_spacing;
    BackgroundSizing background_sizing;
};

static inline DOUBLE clamp_dbl( DOUBLE v, DOUBLE lo, DOUBLE hi )
{
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

static INT32 grid_get_attached_index( struct xaml_uielement *ch, enum xaml_dp_id dp_id, INT32 def_val )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( dp_id );
    IInspectable *val = NULL;
    INT32 res = def_val;
    if (dp && SUCCEEDED(xaml_object_get_value( &ch->obj, &dp->IDependencyProperty_iface, &val )) && val)
    {
        xaml_unbox_int32( val, &res );
        IInspectable_Release( val );
    }
    return res;
}

struct grid_track
{
    GridLength len;
    DOUBLE min_sz;
    DOUBLE max_sz;
    DOUBLE size;
    DOUBLE offset;
};

static void grid_load_tracks( struct xaml_grid *g, struct grid_track **out_rows, UINT32 *out_nrows,
                              struct grid_track **out_cols, UINT32 *out_ncols )
{
    struct rdefc_vec *rv = g->row_defs ? rdefc_from( g->row_defs ) : NULL;
    struct cdefc_vec *cv = g->col_defs ? cdefc_from( g->col_defs ) : NULL;
    UINT32 nr = (rv && rv->count) ? rv->count : 1;
    UINT32 nc = (cv && cv->count) ? cv->count : 1;
    struct grid_track *rows = calloc( nr, sizeof(*rows) );
    struct grid_track *cols = calloc( nc, sizeof(*cols) );
    UINT32 i;

    if (rv && rv->count)
    {
        for (i = 0; i < nr; i++)
        {
            struct xaml_row_def *rd = CONTAINING_RECORD( rv->items[i], struct xaml_row_def, IRowDefinition_iface );
            rows[i].len = rd->height;
            rows[i].min_sz = rd->min_height;
            rows[i].max_sz = rd->max_height;
        }
    }
    else
    {
        rows[0].len.Value = 1.0;
        rows[0].len.GridUnitType = GridUnitType_Star;
        rows[0].max_sz = INFINITY;
    }

    if (cv && cv->count)
    {
        for (i = 0; i < nc; i++)
        {
            struct xaml_col_def *cd = CONTAINING_RECORD( cv->items[i], struct xaml_col_def, IColumnDefinition_iface );
            cols[i].len = cd->width;
            cols[i].min_sz = cd->min_width;
            cols[i].max_sz = cd->max_width;
        }
    }
    else
    {
        cols[0].len.Value = 1.0;
        cols[0].len.GridUnitType = GridUnitType_Star;
        cols[0].max_sz = INFINITY;
    }

    *out_rows = rows;
    *out_nrows = nr;
    *out_cols = cols;
    *out_ncols = nc;
}

static void grid_resolve_tracks( struct xaml_grid *g, Size avail, struct grid_track *rows, UINT32 nr,
                                 struct grid_track *cols, UINT32 nc, BOOL is_arrange, Size *out_desired )
{
    UINT32 i, c, r, k;
    DOUBLE pad_w = g->padding.Left + g->padding.Right + g->border_thickness.Left + g->border_thickness.Right;
    DOUBLE pad_h = g->padding.Top + g->padding.Bottom + g->border_thickness.Top + g->border_thickness.Bottom;
    DOUBLE total_col_sp = (nc > 1) ? g->col_spacing * (nc - 1) : 0.0;
    DOUBLE total_row_sp = (nr > 1) ? g->row_spacing * (nr - 1) : 0.0;
    DOUBLE inner_w = isfinite( avail.Width ) ? fmax( 0.0, (DOUBLE)avail.Width - pad_w - total_col_sp ) : INFINITY;
    DOUBLE inner_h = isfinite( avail.Height ) ? fmax( 0.0, (DOUBLE)avail.Height - pad_h - total_row_sp ) : INFINITY;
    DOUBLE fixed_w = 0.0, fixed_h = 0.0, star_w_sum = 0.0, star_h_sum = 0.0;
    DOUBLE rem_w, rem_h, sum_w = 0.0, sum_h = 0.0;

    /* 1. Pixel tracks & star weights */
    for (c = 0; c < nc; c++)
    {
        if (cols[c].len.GridUnitType == GridUnitType_Pixel)
            cols[c].size = clamp_dbl( cols[c].len.Value, cols[c].min_sz, cols[c].max_sz );
        else
            cols[c].size = cols[c].min_sz;
        if (cols[c].len.GridUnitType == GridUnitType_Star)
            star_w_sum += (cols[c].len.Value > 0.0 ? cols[c].len.Value : 0.0);
    }
    for (r = 0; r < nr; r++)
    {
        if (rows[r].len.GridUnitType == GridUnitType_Pixel)
            rows[r].size = clamp_dbl( rows[r].len.Value, rows[r].min_sz, rows[r].max_sz );
        else
            rows[r].size = rows[r].min_sz;
        if (rows[r].len.GridUnitType == GridUnitType_Star)
            star_h_sum += (rows[r].len.Value > 0.0 ? rows[r].len.Value : 0.0);
    }

    /* 2. Measure children ONLY if they affect an Auto (or infinite-Star) track.
     * During Arrange (is_arrange == TRUE), children already have valid desired_size from Measure,
     * so only measure if measure_dirty is still set.
     */
    for (i = 0; i < g->panel.fe.ui.children_count; i++)
    {
        struct xaml_uielement *ch = g->panel.fe.ui.children[i];
        INT32 row, col, rspan, cspan;
        Size ch_avail;
        DOUBLE cw = 0.0, ch_h = 0.0;
        BOOL has_auto_c = FALSE, has_auto_r = FALSE;
        BOOL has_star_c = FALSE, has_star_r = FALSE;
        BOOL need_step2_measure;

        if (!ch || ch->visibility == Visibility_Collapsed) continue;
        row = grid_get_attached_index( ch, XAML_DP_GRID_ROW, 0 );
        col = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN, 0 );
        rspan = grid_get_attached_index( ch, XAML_DP_GRID_ROW_SPAN, 1 );
        cspan = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN_SPAN, 1 );
        if (row < 0) row = 0;
        if ((UINT32)row >= nr) row = (INT32)nr - 1;
        if (col < 0) col = 0;
        if ((UINT32)col >= nc) col = (INT32)nc - 1;
        if (rspan < 1) rspan = 1;
        if ((UINT32)(row + rspan) > nr) rspan = (INT32)nr - row;
        if (cspan < 1) cspan = 1;
        if ((UINT32)(col + cspan) > nc) cspan = (INT32)nc - col;

        for (k = (UINT32)col; k < (UINT32)(col + cspan); k++)
        {
            if (cols[k].len.GridUnitType == GridUnitType_Pixel) cw += cols[k].size;
            else if (cols[k].len.GridUnitType == GridUnitType_Auto) has_auto_c = TRUE;
            else has_star_c = TRUE;
        }
        for (k = (UINT32)row; k < (UINT32)(row + rspan); k++)
        {
            if (rows[k].len.GridUnitType == GridUnitType_Pixel) ch_h += rows[k].size;
            else if (rows[k].len.GridUnitType == GridUnitType_Auto) has_auto_r = TRUE;
            else has_star_r = TRUE;
        }

        need_step2_measure = has_auto_c || has_auto_r ||
                             (!isfinite( inner_w ) && has_star_c) ||
                             (!isfinite( inner_h ) && has_star_r);
        if (need_step2_measure && (!is_arrange || ch->measure_dirty ||
            (isfinite( inner_w ) && ch->available_size.Width < (FLOAT)inner_w - 0.5f &&
             ch->desired_size.Width >= ch->available_size.Width - 0.5f)))
        {
            ch_avail.Width = (FLOAT)(has_auto_c ? INFINITY : (has_star_c ? inner_w : (cw + (cspan > 1 ? g->col_spacing * (cspan - 1) : 0.0))));
            ch_avail.Height = (FLOAT)(has_auto_r ? INFINITY : (has_star_r ? inner_h : (ch_h + (rspan > 1 ? g->row_spacing * (rspan - 1) : 0.0))));
            IUIElement_Measure( &ch->IUIElement_iface, ch_avail );
        }

        if (cspan == 1 && (cols[col].len.GridUnitType == GridUnitType_Auto ||
            (!isfinite( inner_w ) && cols[col].len.GridUnitType == GridUnitType_Star)))
        {
            DOUBLE want = clamp_dbl( (DOUBLE)ch->desired_size.Width, cols[col].min_sz, cols[col].max_sz );
            if (want > cols[col].size) cols[col].size = want;
        }
        if (rspan == 1 && (rows[row].len.GridUnitType == GridUnitType_Auto ||
            (!isfinite( inner_h ) && rows[row].len.GridUnitType == GridUnitType_Star)))
        {
            DOUBLE want = clamp_dbl( (DOUBLE)ch->desired_size.Height, rows[row].min_sz, rows[row].max_sz );
            if (want > rows[row].size) rows[row].size = want;
        }
    }

    /* 2b. Expand spanned Auto (or infinite-Star) tracks for children with cspan > 1 or rspan > 1 */
    for (i = 0; i < g->panel.fe.ui.children_count; i++)
    {
        struct xaml_uielement *ch = g->panel.fe.ui.children[i];
        INT32 row, col, rspan, cspan;

        if (!ch || ch->visibility == Visibility_Collapsed) continue;
        row = grid_get_attached_index( ch, XAML_DP_GRID_ROW, 0 );
        col = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN, 0 );
        rspan = grid_get_attached_index( ch, XAML_DP_GRID_ROW_SPAN, 1 );
        cspan = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN_SPAN, 1 );
        if (row < 0) row = 0;
        if ((UINT32)row >= nr) row = (INT32)nr - 1;
        if (col < 0) col = 0;
        if ((UINT32)col >= nc) col = (INT32)nc - 1;
        if (rspan < 1) rspan = 1;
        if ((UINT32)(row + rspan) > nr) rspan = (INT32)nr - row;
        if (cspan < 1) cspan = 1;
        if ((UINT32)(col + cspan) > nc) cspan = (INT32)nc - col;

        if (cspan > 1)
        {
            BOOL has_fin_star = FALSE;
            UINT32 flex_cnt = 0;
            DOUBLE cur_sum = (cspan > 1) ? g->col_spacing * (cspan - 1) : 0.0;
            for (k = (UINT32)col; k < (UINT32)(col + cspan); k++)
            {
                cur_sum += cols[k].size;
                if (cols[k].len.GridUnitType == GridUnitType_Star && isfinite( inner_w )) has_fin_star = TRUE;
                else if (cols[k].len.GridUnitType == GridUnitType_Auto ||
                         (!isfinite( inner_w ) && cols[k].len.GridUnitType == GridUnitType_Star))
                    flex_cnt++;
            }
            if (!has_fin_star && flex_cnt > 0 && (DOUBLE)ch->desired_size.Width > cur_sum)
            {
                DOUBLE add = ((DOUBLE)ch->desired_size.Width - cur_sum) / (DOUBLE)flex_cnt;
                for (k = (UINT32)col; k < (UINT32)(col + cspan); k++)
                {
                    if (cols[k].len.GridUnitType == GridUnitType_Auto ||
                        (!isfinite( inner_w ) && cols[k].len.GridUnitType == GridUnitType_Star))
                        cols[k].size = clamp_dbl( cols[k].size + add, cols[k].min_sz, cols[k].max_sz );
                }
            }
        }
        if (rspan > 1)
        {
            BOOL has_fin_star = FALSE;
            UINT32 flex_cnt = 0;
            DOUBLE cur_sum = (rspan > 1) ? g->row_spacing * (rspan - 1) : 0.0;
            for (k = (UINT32)row; k < (UINT32)(row + rspan); k++)
            {
                cur_sum += rows[k].size;
                if (rows[k].len.GridUnitType == GridUnitType_Star && isfinite( inner_h )) has_fin_star = TRUE;
                else if (rows[k].len.GridUnitType == GridUnitType_Auto ||
                         (!isfinite( inner_h ) && rows[k].len.GridUnitType == GridUnitType_Star))
                    flex_cnt++;
            }
            if (!has_fin_star && flex_cnt > 0 && (DOUBLE)ch->desired_size.Height > cur_sum)
            {
                DOUBLE add = ((DOUBLE)ch->desired_size.Height - cur_sum) / (DOUBLE)flex_cnt;
                for (k = (UINT32)row; k < (UINT32)(row + rspan); k++)
                {
                    if (rows[k].len.GridUnitType == GridUnitType_Auto ||
                        (!isfinite( inner_h ) && rows[k].len.GridUnitType == GridUnitType_Star))
                        rows[k].size = clamp_dbl( rows[k].size + add, rows[k].min_sz, rows[k].max_sz );
                }
            }
        }
    }

    /* 3. Distribute remaining space to Star tracks */
    for (c = 0; c < nc; c++)
        if (cols[c].len.GridUnitType != GridUnitType_Star) fixed_w += cols[c].size;
    for (r = 0; r < nr; r++)
        if (rows[r].len.GridUnitType != GridUnitType_Star) fixed_h += rows[r].size;

    if (isfinite( inner_w ) && star_w_sum > 0.0)
    {
        rem_w = fmax( 0.0, inner_w - fixed_w );
        for (c = 0; c < nc; c++)
            if (cols[c].len.GridUnitType == GridUnitType_Star)
                cols[c].size = clamp_dbl( rem_w * (cols[c].len.Value / star_w_sum), cols[c].min_sz, cols[c].max_sz );
    }
    if (isfinite( inner_h ) && star_h_sum > 0.0)
    {
        rem_h = fmax( 0.0, inner_h - fixed_h );
        for (r = 0; r < nr; r++)
            if (rows[r].len.GridUnitType == GridUnitType_Star)
                rows[r].size = clamp_dbl( rem_h * (rows[r].len.Value / star_h_sum), rows[r].min_sz, rows[r].max_sz );
    }

    /* 4. Final measure pass with resolved cell bounds (skipped during Arrange!) */
    if (!is_arrange)
    {
        DOUBLE max_star_unit_w = 0.0, max_star_unit_h = 0.0;
        for (i = 0; i < g->panel.fe.ui.children_count; i++)
        {
            struct xaml_uielement *ch = g->panel.fe.ui.children[i];
            INT32 row, col, rspan, cspan;
            DOUBLE cw = 0.0, ch_h = 0.0;
            BOOL has_auto_c = FALSE, has_auto_r = FALSE;
            BOOL has_star_c = FALSE, has_star_r = FALSE;
            BOOL measured_in_step2;
            Size cell_sz;

            if (!ch || ch->visibility == Visibility_Collapsed) continue;
            row = grid_get_attached_index( ch, XAML_DP_GRID_ROW, 0 );
            col = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN, 0 );
            rspan = grid_get_attached_index( ch, XAML_DP_GRID_ROW_SPAN, 1 );
            cspan = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN_SPAN, 1 );
            if (row < 0) row = 0;
            if ((UINT32)row >= nr) row = (INT32)nr - 1;
            if (col < 0) col = 0;
            if ((UINT32)col >= nc) col = (INT32)nc - 1;
            if (rspan < 1) rspan = 1;
            if ((UINT32)(row + rspan) > nr) rspan = (INT32)nr - row;
            if (cspan < 1) cspan = 1;
            if ((UINT32)(col + cspan) > nc) cspan = (INT32)nc - col;

            for (k = (UINT32)col; k < (UINT32)(col + cspan); k++)
            {
                cw += cols[k].size;
                if (cols[k].len.GridUnitType == GridUnitType_Auto) has_auto_c = TRUE;
                else if (cols[k].len.GridUnitType == GridUnitType_Star) has_star_c = TRUE;
            }
            if (cspan > 1) cw += g->col_spacing * (cspan - 1);
            for (k = (UINT32)row; k < (UINT32)(row + rspan); k++)
            {
                ch_h += rows[k].size;
                if (rows[k].len.GridUnitType == GridUnitType_Auto) has_auto_r = TRUE;
                else if (rows[k].len.GridUnitType == GridUnitType_Star) has_star_r = TRUE;
            }
            if (rspan > 1) ch_h += g->row_spacing * (rspan - 1);

            cell_sz.Width = (FLOAT)cw;
            cell_sz.Height = (FLOAT)ch_h;

            measured_in_step2 = has_auto_c || has_auto_r ||
                                (!isfinite( inner_w ) && has_star_c) ||
                                (!isfinite( inner_h ) && has_star_r);
            /* Avoid redundant 2nd measure (and cache thrashing) when Step 2 already measured
             * this child with the same (or unconstrained) cell dimensions.
             */
            if (!measured_in_step2 ||
                (has_star_c && isfinite( inner_w ) && fabs( cw - inner_w ) > 0.5) ||
                (has_star_r && isfinite( inner_h ) && fabs( ch_h - inner_h ) > 0.5) ||
                cell_sz.Width < ch->desired_size.Width - 0.5f ||
                cell_sz.Height < ch->desired_size.Height - 0.5f)
            {
                IUIElement_Measure( &ch->IUIElement_iface, cell_sz );
            }

            {
                DOUBLE sw = 0.0, non_sw = 0.0, sh = 0.0, non_sh = 0.0;
                for (k = (UINT32)col; k < (UINT32)(col + cspan); k++)
                {
                    if (cols[k].len.GridUnitType == GridUnitType_Star) sw += cols[k].len.Value;
                    else non_sw += cols[k].size;
                }
                if (sw > 0.0)
                {
                    DOUBLE need = (DOUBLE)ch->desired_size.Width - non_sw - (cspan > 1 ? g->col_spacing * (cspan - 1) : 0.0);
                    if (need > 0.0 && need / sw > max_star_unit_w) max_star_unit_w = need / sw;
                }
                for (k = (UINT32)row; k < (UINT32)(row + rspan); k++)
                {
                    if (rows[k].len.GridUnitType == GridUnitType_Star) sh += rows[k].len.Value;
                    else non_sh += rows[k].size;
                }
                if (sh > 0.0)
                {
                    DOUBLE need = (DOUBLE)ch->desired_size.Height - non_sh - (rspan > 1 ? g->row_spacing * (rspan - 1) : 0.0);
                    if (need > 0.0 && need / sh > max_star_unit_h) max_star_unit_h = need / sh;
                }
            }
        }

        for (c = 0; c < nc; c++)
        {
            if (cols[c].len.GridUnitType == GridUnitType_Star)
            {
                DOUBLE des = clamp_dbl( max_star_unit_w * cols[c].len.Value, cols[c].min_sz, cols[c].max_sz );
                if (isfinite( inner_w ) && des > cols[c].size) des = cols[c].size;
                sum_w += des;
            }
            else sum_w += cols[c].size;
        }
        for (r = 0; r < nr; r++)
        {
            if (rows[r].len.GridUnitType == GridUnitType_Star)
            {
                DOUBLE des = clamp_dbl( max_star_unit_h * rows[r].len.Value, rows[r].min_sz, rows[r].max_sz );
                if (isfinite( inner_h ) && des > rows[r].size) des = rows[r].size;
                sum_h += des;
            }
            else sum_h += rows[r].size;
        }
    }
    else
    {
        for (c = 0; c < nc; c++) sum_w += cols[c].size;
        for (r = 0; r < nr; r++) sum_h += rows[r].size;
    }
    out_desired->Width = (FLOAT)(sum_w + total_col_sp + pad_w);
    out_desired->Height = (FLOAT)(sum_h + total_row_sp + pad_h);
}

static HRESULT grid_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_grid *g = CONTAINING_RECORD( elem, struct xaml_grid, panel.fe.ui );
    struct grid_track *rows = NULL, *cols = NULL;
    UINT32 nr = 0, nc = 0;

    grid_load_tracks( g, &rows, &nr, &cols, &nc );
    if (!rows || !cols) { free( rows ); free( cols ); return E_OUTOFMEMORY; }
    grid_resolve_tracks( g, avail, rows, nr, cols, nc, FALSE, desired );
    free( rows );
    free( cols );
    return S_OK;
}

static HRESULT grid_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_grid *g = CONTAINING_RECORD( elem, struct xaml_grid, panel.fe.ui );
    struct grid_track *rows = NULL, *cols = NULL;
    UINT32 nr = 0, nc = 0, i, k;
    Size avail = { final_rc.Width, final_rc.Height }, dummy;
    DOUBLE x, y;
    struct rdefc_vec *rv = g->row_defs ? rdefc_from( g->row_defs ) : NULL;
    struct cdefc_vec *cv = g->col_defs ? cdefc_from( g->col_defs ) : NULL;

    grid_load_tracks( g, &rows, &nr, &cols, &nc );
    if (!rows || !cols) { free( rows ); free( cols ); return E_OUTOFMEMORY; }
    grid_resolve_tracks( g, avail, rows, nr, cols, nc, TRUE, &dummy );

    x = g->padding.Left + g->border_thickness.Left;
    for (i = 0; i < nc; i++)
    {
        cols[i].offset = x;
        x += cols[i].size + g->col_spacing;
        if (cv && i < cv->count)
            CONTAINING_RECORD( cv->items[i], struct xaml_col_def, IColumnDefinition_iface )->actual_width = cols[i].size;
    }
    y = g->padding.Top + g->border_thickness.Top;
    for (i = 0; i < nr; i++)
    {
        rows[i].offset = y;
        y += rows[i].size + g->row_spacing;
        if (rv && i < rv->count)
            CONTAINING_RECORD( rv->items[i], struct xaml_row_def, IRowDefinition_iface )->actual_height = rows[i].size;
    }

    for (i = 0; i < g->panel.fe.ui.children_count; i++)
    {
        struct xaml_uielement *ch = g->panel.fe.ui.children[i];
        INT32 row, col, rspan, cspan;
        DOUBLE cw = 0.0, ch_h = 0.0;
        Rect cell_rc;

        if (!ch || ch->visibility == Visibility_Collapsed) continue;
        row = grid_get_attached_index( ch, XAML_DP_GRID_ROW, 0 );
        col = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN, 0 );
        rspan = grid_get_attached_index( ch, XAML_DP_GRID_ROW_SPAN, 1 );
        cspan = grid_get_attached_index( ch, XAML_DP_GRID_COLUMN_SPAN, 1 );
        if (row < 0) row = 0;
        if ((UINT32)row >= nr) row = (INT32)nr - 1;
        if (col < 0) col = 0;
        if ((UINT32)col >= nc) col = (INT32)nc - 1;
        if (rspan < 1) rspan = 1;
        if ((UINT32)(row + rspan) > nr) rspan = (INT32)nr - row;
        if (cspan < 1) cspan = 1;
        if ((UINT32)(col + cspan) > nc) cspan = (INT32)nc - col;

        for (k = (UINT32)col; k < (UINT32)(col + cspan); k++) cw += cols[k].size;
        if (cspan > 1) cw += g->col_spacing * (cspan - 1);
        for (k = (UINT32)row; k < (UINT32)(row + rspan); k++) ch_h += rows[k].size;
        if (rspan > 1) ch_h += g->row_spacing * (rspan - 1);

        cell_rc.X = (FLOAT)cols[col].offset;
        cell_rc.Y = (FLOAT)rows[row].offset;
        cell_rc.Width = (FLOAT)cw;
        cell_rc.Height = (FLOAT)ch_h;
        IUIElement_Arrange( &ch->IUIElement_iface, cell_rc );
    }

    free( rows );
    free( cols );
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( grid, IGrid, struct xaml_grid, &impl->panel.fe.ui.obj )
static HRESULT WINAPI grid_get_RowDefinitions( IGrid *i, IVector_RowDefinition **v )
{
    struct xaml_grid *g = impl_from_IGrid( i );
    if (!g->row_defs) xaml_row_def_collection_create( &g->panel.fe.ui, &g->row_defs );
    return xaml_return_iface( g->row_defs, (void **)v );
}
static HRESULT WINAPI grid_get_ColumnDefinitions( IGrid *i, IVector_ColumnDefinition **v )
{
    struct xaml_grid *g = impl_from_IGrid( i );
    if (!g->col_defs) xaml_col_def_collection_create( &g->panel.fe.ui, &g->col_defs );
    return xaml_return_iface( g->col_defs, (void **)v );
}
static const IGridVtbl grid_vtbl =
{
    grid_QueryInterface, grid_AddRef, grid_Release,
    grid_GetIids, grid_GetRuntimeClassName, grid_GetTrustLevel,
    grid_get_RowDefinitions, grid_get_ColumnDefinitions,
};

DEFINE_XAML_IINSPECTABLE( grid2, IGrid2, struct xaml_grid, &impl->panel.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( grid2, IGrid2, struct xaml_grid, BorderBrush, border_brush, IBrush )
XAML_DEFINE_VAL_PROP( grid2, IGrid2, struct xaml_grid, BorderThickness, border_thickness, Thickness )
XAML_DEFINE_VAL_PROP( grid2, IGrid2, struct xaml_grid, CornerRadius, corner_radius, CornerRadius )
XAML_DEFINE_VAL_PROP( grid2, IGrid2, struct xaml_grid, Padding, padding, Thickness )
static const IGrid2Vtbl grid2_vtbl =
{
    grid2_QueryInterface, grid2_AddRef, grid2_Release,
    grid2_GetIids, grid2_GetRuntimeClassName, grid2_GetTrustLevel,
    grid2_get_BorderBrush, grid2_put_BorderBrush,
    grid2_get_BorderThickness, grid2_put_BorderThickness,
    grid2_get_CornerRadius, grid2_put_CornerRadius,
    grid2_get_Padding, grid2_put_Padding,
};

DEFINE_XAML_IINSPECTABLE( grid3, IGrid3, struct xaml_grid, &impl->panel.fe.ui.obj )
XAML_DEFINE_VAL_PROP( grid3, IGrid3, struct xaml_grid, RowSpacing, row_spacing, DOUBLE )
XAML_DEFINE_VAL_PROP( grid3, IGrid3, struct xaml_grid, ColumnSpacing, col_spacing, DOUBLE )
static const IGrid3Vtbl grid3_vtbl =
{
    grid3_QueryInterface, grid3_AddRef, grid3_Release,
    grid3_GetIids, grid3_GetRuntimeClassName, grid3_GetTrustLevel,
    grid3_get_RowSpacing, grid3_put_RowSpacing,
    grid3_get_ColumnSpacing, grid3_put_ColumnSpacing,
};

DEFINE_XAML_IINSPECTABLE( grid4, IGrid4, struct xaml_grid, &impl->panel.fe.ui.obj )
XAML_DEFINE_VAL_PROP( grid4, IGrid4, struct xaml_grid, BackgroundSizing, background_sizing, BackgroundSizing )
static const IGrid4Vtbl grid4_vtbl =
{
    grid4_QueryInterface, grid4_AddRef, grid4_Release,
    grid4_GetIids, grid4_GetRuntimeClassName, grid4_GetTrustLevel,
    grid4_get_BackgroundSizing, grid4_put_BackgroundSizing,
};

static HRESULT grid_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_grid *g = CONTAINING_RECORD( o, struct xaml_grid, panel.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IGrid ))  { *out = &g->IGrid_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGrid2 )) { *out = &g->IGrid2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGrid3 )) { *out = &g->IGrid3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGrid4 )) { *out = &g->IGrid4_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void grid_destroy( struct xaml_object *o )
{
    struct xaml_grid *g = CONTAINING_RECORD( o, struct xaml_grid, panel.fe.ui.obj );
    if (g->row_defs) { rdefc_from( g->row_defs )->owner = NULL; IVector_RowDefinition_Release( g->row_defs ); }
    if (g->col_defs) { cdefc_from( g->col_defs )->owner = NULL; IVector_ColumnDefinition_Release( g->col_defs ); }
    if (g->border_brush) IBrush_Release( g->border_brush );
}

static HRESULT grid_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_grid *g = CONTAINING_RECORD( o, struct xaml_grid, panel.fe.ui.obj );
    if (!wcscmp( name, L"RowSpacing" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { g->row_spacing = d; xaml_uielement_invalidate_measure( &g->panel.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"ColumnSpacing" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { g->col_spacing = d; xaml_uielement_invalidate_measure( &g->panel.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"Padding" ))
    { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { g->padding = t; xaml_uielement_invalidate_measure( &g->panel.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"BorderThickness" ))
    { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { g->border_thickness = t; xaml_uielement_invalidate_measure( &g->panel.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"CornerRadius" ))
    { CornerRadius cr; if (SUCCEEDED(xaml_unbox_corner_radius( val, &cr ))) { g->corner_radius = cr; return S_OK; } }
    else if (!wcscmp( name, L"BorderBrush" ))
    { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&g->border_brush, b ); if (b) IBrush_Release( b ); xaml_uielement_invalidate_visual( &g->panel.fe.ui ); return S_OK; } }
    return E_NOTIMPL;
}

static HRESULT grid_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_grid *g = CONTAINING_RECORD( o, struct xaml_grid, panel.fe.ui.obj );
    if (!wcscmp( name, L"RowDefinitions" )) { IVector_RowDefinition *r = NULL; grid_get_RowDefinitions( &g->IGrid_iface, &r ); *val = (IInspectable *)r; return S_OK; }
    if (!wcscmp( name, L"ColumnDefinitions" )) { IVector_ColumnDefinition *c = NULL; grid_get_ColumnDefinitions( &g->IGrid_iface, &c ); *val = (IInspectable *)c; return S_OK; }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks grid_hooks =
{
    &xaml_panel_hooks,
    grid_qi, grid_destroy,
    grid_measure, grid_arrange, NULL, NULL, NULL, NULL,
    grid_set_prop, grid_get_prop, NULL, NULL,
};

struct grid_factory
{
    IActivationFactory IActivationFactory_iface;
    IGridFactory IGridFactory_iface;
    IGridStatics IGridStatics_iface;
    IGridStatics2 IGridStatics2_iface;
    IGridStatics3 IGridStatics3_iface;
    IGridStatics4 IGridStatics4_iface;
};
static inline struct grid_factory *gridf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct grid_factory, IActivationFactory_iface ); }
static HRESULT WINAPI gridf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct grid_factory *f = gridf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGridFactory ))  { *o = &f->IGridFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGridStatics ))  { *o = &f->IGridStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGridStatics2 )) { *o = &f->IGridStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGridStatics3 )) { *o = &f->IGridStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGridStatics4 )) { *o = &f->IGridStatics4_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT grid_create( IInspectable *outer, IInspectable **inner, IGrid **out )
{
    struct xaml_grid *g;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    g = calloc( 1, sizeof(*g) );
    if (!g) return E_OUTOFMEMORY;
    xaml_panel_init( &g->panel, XAML_CLASS_GRID, RuntimeClass_Windows_UI_Xaml_Controls_Grid, &grid_hooks, outer );
    g->IGrid_iface.lpVtbl = &grid_vtbl;
    g->IGrid2_iface.lpVtbl = &grid2_vtbl;
    g->IGrid3_iface.lpVtbl = &grid3_vtbl;
    g->IGrid4_iface.lpVtbl = &grid4_vtbl;
    if (inner) { *inner = &g->panel.fe.ui.obj.inner_inspectable; *out = &g->IGrid_iface; IInspectable_AddRef( g->panel.fe.ui.obj.outer ); }
    else *out = &g->IGrid_iface;
    return S_OK;
}
static HRESULT WINAPI gridf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ return grid_create( NULL, NULL, (IGrid **)o ); }
static const IActivationFactoryVtbl gridf_vtbl =
{ gridf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, gridf_ActivateInstance };

DEFINE_IINSPECTABLE( gridf_cf, IGridFactory, struct grid_factory, IActivationFactory_iface )
static HRESULT WINAPI gridf_CreateInstance( IGridFactory *i, IInspectable *outer, IInspectable **inner, IGrid **out )
{ return grid_create( outer, inner, out ); }
static const IGridFactoryVtbl gridf_cf_vtbl =
{ gridf_cf_QueryInterface, gridf_cf_AddRef, gridf_cf_Release, gridf_cf_GetIids, gridf_cf_GetRuntimeClassName, gridf_cf_GetTrustLevel, gridf_CreateInstance };

DEFINE_IINSPECTABLE( gridf_st, IGridStatics, struct grid_factory, IActivationFactory_iface )
static HRESULT WINAPI gridf_st_get_RowProperty( IGridStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_GRID_ROW ); return xaml_return_iface( dp ? &dp->IDependencyProperty_iface : NULL, (void **)v ); }
static HRESULT WINAPI gridf_st_GetRow( IGridStatics *i, IFrameworkElement *el, INT32 *v )
{ return xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"Row", 0, v ); }
static HRESULT WINAPI gridf_st_SetRow( IGridStatics *i, IFrameworkElement *el, INT32 v )
{
    HRESULT hr = xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"Row", v );
    struct xaml_uielement *u = el ? xaml_uielement_from_inspectable( (IInspectable *)el ) : NULL;
    if (SUCCEEDED(hr) && u && u->parent) xaml_uielement_invalidate_measure( u->parent );
    return hr;
}
static HRESULT WINAPI gridf_st_get_ColumnProperty( IGridStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_GRID_COLUMN ); return xaml_return_iface( dp ? &dp->IDependencyProperty_iface : NULL, (void **)v ); }
static HRESULT WINAPI gridf_st_GetColumn( IGridStatics *i, IFrameworkElement *el, INT32 *v )
{ return xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"Column", 0, v ); }
static HRESULT WINAPI gridf_st_SetColumn( IGridStatics *i, IFrameworkElement *el, INT32 v )
{
    HRESULT hr = xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"Column", v );
    struct xaml_uielement *u = el ? xaml_uielement_from_inspectable( (IInspectable *)el ) : NULL;
    if (SUCCEEDED(hr) && u && u->parent) xaml_uielement_invalidate_measure( u->parent );
    return hr;
}
static HRESULT WINAPI gridf_st_get_RowSpanProperty( IGridStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_GRID_ROW_SPAN ); return xaml_return_iface( dp ? &dp->IDependencyProperty_iface : NULL, (void **)v ); }
static HRESULT WINAPI gridf_st_GetRowSpan( IGridStatics *i, IFrameworkElement *el, INT32 *v )
{ return xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"RowSpan", 1, v ); }
static HRESULT WINAPI gridf_st_SetRowSpan( IGridStatics *i, IFrameworkElement *el, INT32 v )
{
    HRESULT hr = xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"RowSpan", v );
    struct xaml_uielement *u = el ? xaml_uielement_from_inspectable( (IInspectable *)el ) : NULL;
    if (SUCCEEDED(hr) && u && u->parent) xaml_uielement_invalidate_measure( u->parent );
    return hr;
}
static HRESULT WINAPI gridf_st_get_ColumnSpanProperty( IGridStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_GRID_COLUMN_SPAN ); return xaml_return_iface( dp ? &dp->IDependencyProperty_iface : NULL, (void **)v ); }
static HRESULT WINAPI gridf_st_GetColumnSpan( IGridStatics *i, IFrameworkElement *el, INT32 *v )
{ return xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"ColumnSpan", 1, v ); }
static HRESULT WINAPI gridf_st_SetColumnSpan( IGridStatics *i, IFrameworkElement *el, INT32 v )
{
    HRESULT hr = xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Grid, L"ColumnSpan", v );
    struct xaml_uielement *u = el ? xaml_uielement_from_inspectable( (IInspectable *)el ) : NULL;
    if (SUCCEEDED(hr) && u && u->parent) xaml_uielement_invalidate_measure( u->parent );
    return hr;
}
static const IGridStaticsVtbl gridf_st_vtbl =
{
    gridf_st_QueryInterface, gridf_st_AddRef, gridf_st_Release,
    gridf_st_GetIids, gridf_st_GetRuntimeClassName, gridf_st_GetTrustLevel,
    gridf_st_get_RowProperty, gridf_st_GetRow, gridf_st_SetRow,
    gridf_st_get_ColumnProperty, gridf_st_GetColumn, gridf_st_SetColumn,
    gridf_st_get_RowSpanProperty, gridf_st_GetRowSpan, gridf_st_SetRowSpan,
    gridf_st_get_ColumnSpanProperty, gridf_st_GetColumnSpan, gridf_st_SetColumnSpan,
};

DEFINE_IINSPECTABLE( gridf_st2, IGridStatics2, struct grid_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( gridf_st2, IGridStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Grid, BorderBrush, FALSE )
XAML_DEFINE_DP_GETTER( gridf_st2, IGridStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Grid, BorderThickness, FALSE )
XAML_DEFINE_DP_GETTER( gridf_st2, IGridStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Grid, CornerRadius, FALSE )
XAML_DEFINE_DP_GETTER( gridf_st2, IGridStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Grid, Padding, FALSE )
static const IGridStatics2Vtbl gridf_st2_vtbl =
{
    gridf_st2_QueryInterface, gridf_st2_AddRef, gridf_st2_Release,
    gridf_st2_GetIids, gridf_st2_GetRuntimeClassName, gridf_st2_GetTrustLevel,
    gridf_st2_get_BorderBrushProperty, gridf_st2_get_BorderThicknessProperty,
    gridf_st2_get_CornerRadiusProperty, gridf_st2_get_PaddingProperty,
};

DEFINE_IINSPECTABLE( gridf_st3, IGridStatics3, struct grid_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( gridf_st3, IGridStatics3, RuntimeClass_Windows_UI_Xaml_Controls_Grid, RowSpacing, FALSE )
XAML_DEFINE_DP_GETTER( gridf_st3, IGridStatics3, RuntimeClass_Windows_UI_Xaml_Controls_Grid, ColumnSpacing, FALSE )
static const IGridStatics3Vtbl gridf_st3_vtbl =
{
    gridf_st3_QueryInterface, gridf_st3_AddRef, gridf_st3_Release,
    gridf_st3_GetIids, gridf_st3_GetRuntimeClassName, gridf_st3_GetTrustLevel,
    gridf_st3_get_RowSpacingProperty, gridf_st3_get_ColumnSpacingProperty,
};

DEFINE_IINSPECTABLE( gridf_st4, IGridStatics4, struct grid_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( gridf_st4, IGridStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Grid, BackgroundSizing, FALSE )
static const IGridStatics4Vtbl gridf_st4_vtbl =
{
    gridf_st4_QueryInterface, gridf_st4_AddRef, gridf_st4_Release,
    gridf_st4_GetIids, gridf_st4_GetRuntimeClassName, gridf_st4_GetTrustLevel,
    gridf_st4_get_BackgroundSizingProperty,
};

static struct grid_factory gridf_inst =
{ { &gridf_vtbl }, { &gridf_cf_vtbl }, { &gridf_st_vtbl }, { &gridf_st2_vtbl }, { &gridf_st3_vtbl }, { &gridf_st4_vtbl } };

/* ============================================================================
 * StackPanel (Real Vertical/Horizontal + Spacing Layout)
 * ============================================================================ */
struct xaml_stack_panel
{
    struct xaml_panel panel;
    IStackPanel IStackPanel_iface;
    IStackPanel2 IStackPanel2_iface;
    IStackPanel4 IStackPanel4_iface;
    IStackPanel5 IStackPanel5_iface;
    boolean are_scroll_snap_points_regular;
    Orientation orientation;
    IBrush *border_brush;
    Thickness border_thickness;
    CornerRadius corner_radius;
    Thickness padding;
    DOUBLE spacing;
    BackgroundSizing background_sizing;
};

static HRESULT stack_panel_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_stack_panel *sp = CONTAINING_RECORD( elem, struct xaml_stack_panel, panel.fe.ui );
    DOUBLE pad_w = sp->padding.Left + sp->padding.Right + sp->border_thickness.Left + sp->border_thickness.Right;
    DOUBLE pad_h = sp->padding.Top + sp->padding.Bottom + sp->border_thickness.Top + sp->border_thickness.Bottom;
    DOUBLE total_main = 0.0, max_cross = 0.0;
    UINT32 i, visible_count = 0;
    Size ch_avail;

    if (sp->orientation == Orientation_Vertical)
    {
        ch_avail.Width = isfinite( avail.Width ) ? (FLOAT)fmax( 0.0, (DOUBLE)avail.Width - pad_w ) : INFINITY;
        ch_avail.Height = INFINITY;
    }
    else
    {
        ch_avail.Width = INFINITY;
        ch_avail.Height = isfinite( avail.Height ) ? (FLOAT)fmax( 0.0, (DOUBLE)avail.Height - pad_h ) : INFINITY;
    }

    for (i = 0; i < elem->children_count; i++)
    {
        struct xaml_uielement *ch = elem->children[i];
        if (!ch || ch->visibility == Visibility_Collapsed) continue;
        IUIElement_Measure( &ch->IUIElement_iface, ch_avail );
        if (visible_count > 0) total_main += sp->spacing;
        if (sp->orientation == Orientation_Vertical)
        {
            total_main += ch->desired_size.Height;
            if (ch->desired_size.Width > max_cross) max_cross = ch->desired_size.Width;
        }
        else
        {
            total_main += ch->desired_size.Width;
            if (ch->desired_size.Height > max_cross) max_cross = ch->desired_size.Height;
        }
        visible_count++;
    }

    if (sp->orientation == Orientation_Vertical)
    {
        desired->Width = (FLOAT)(max_cross + pad_w);
        desired->Height = (FLOAT)(total_main + pad_h);
    }
    else
    {
        desired->Width = (FLOAT)(total_main + pad_w);
        desired->Height = (FLOAT)(max_cross + pad_h);
    }
    return S_OK;
}

static HRESULT stack_panel_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_stack_panel *sp = CONTAINING_RECORD( elem, struct xaml_stack_panel, panel.fe.ui );
    DOUBLE x0 = sp->padding.Left + sp->border_thickness.Left;
    DOUBLE y0 = sp->padding.Top + sp->border_thickness.Top;
    DOUBLE inner_w = fmax( 0.0, (DOUBLE)final_rc.Width - x0 - sp->padding.Right - sp->border_thickness.Right );
    DOUBLE inner_h = fmax( 0.0, (DOUBLE)final_rc.Height - y0 - sp->padding.Bottom - sp->border_thickness.Bottom );
    DOUBLE cursor = 0.0;
    UINT32 i, vis = 0;

    for (i = 0; i < elem->children_count; i++)
    {
        struct xaml_uielement *ch = elem->children[i];
        Rect rc;
        if (!ch || ch->visibility == Visibility_Collapsed) continue;
        if (vis > 0) cursor += sp->spacing;
        if (sp->orientation == Orientation_Vertical)
        {
            rc.X = (FLOAT)x0;
            rc.Y = (FLOAT)(y0 + cursor);
            rc.Width = (FLOAT)fmax( inner_w, (DOUBLE)ch->desired_size.Width );
            rc.Height = ch->desired_size.Height;
            cursor += ch->desired_size.Height;
        }
        else
        {
            rc.X = (FLOAT)(x0 + cursor);
            rc.Y = (FLOAT)y0;
            rc.Width = ch->desired_size.Width;
            rc.Height = (FLOAT)fmax( inner_h, (DOUBLE)ch->desired_size.Height );
            cursor += ch->desired_size.Width;
        }
        IUIElement_Arrange( &ch->IUIElement_iface, rc );
        vis++;
    }

    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( sp, IStackPanel, struct xaml_stack_panel, &impl->panel.fe.ui.obj )
XAML_DEFINE_VAL_PROP( sp, IStackPanel, struct xaml_stack_panel, AreScrollSnapPointsRegular, are_scroll_snap_points_regular, boolean )
static HRESULT WINAPI sp_get_Orientation( IStackPanel *i, Orientation *v )
{ if (!v) return E_POINTER; *v = impl_from_IStackPanel( i )->orientation; return S_OK; }
static HRESULT WINAPI sp_put_Orientation( IStackPanel *i, Orientation v )
{ struct xaml_stack_panel *s = impl_from_IStackPanel( i ); s->orientation = v; xaml_uielement_invalidate_measure( &s->panel.fe.ui ); return S_OK; }
static const IStackPanelVtbl sp_vtbl =
{
    sp_QueryInterface, sp_AddRef, sp_Release,
    sp_GetIids, sp_GetRuntimeClassName, sp_GetTrustLevel,
    sp_get_AreScrollSnapPointsRegular, sp_put_AreScrollSnapPointsRegular,
    sp_get_Orientation, sp_put_Orientation,
};

DEFINE_XAML_IINSPECTABLE( sp2, IStackPanel2, struct xaml_stack_panel, &impl->panel.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( sp2, IStackPanel2, struct xaml_stack_panel, BorderBrush, border_brush, IBrush )
XAML_DEFINE_VAL_PROP( sp2, IStackPanel2, struct xaml_stack_panel, BorderThickness, border_thickness, Thickness )
XAML_DEFINE_VAL_PROP( sp2, IStackPanel2, struct xaml_stack_panel, CornerRadius, corner_radius, CornerRadius )
XAML_DEFINE_VAL_PROP( sp2, IStackPanel2, struct xaml_stack_panel, Padding, padding, Thickness )
static const IStackPanel2Vtbl sp2_vtbl =
{
    sp2_QueryInterface, sp2_AddRef, sp2_Release,
    sp2_GetIids, sp2_GetRuntimeClassName, sp2_GetTrustLevel,
    sp2_get_BorderBrush, sp2_put_BorderBrush, sp2_get_BorderThickness, sp2_put_BorderThickness,
    sp2_get_CornerRadius, sp2_put_CornerRadius, sp2_get_Padding, sp2_put_Padding,
};

DEFINE_XAML_IINSPECTABLE( sp4, IStackPanel4, struct xaml_stack_panel, &impl->panel.fe.ui.obj )
static HRESULT WINAPI sp4_get_Spacing( IStackPanel4 *i, DOUBLE *v ) { *v = impl_from_IStackPanel4( i )->spacing; return S_OK; }
static HRESULT WINAPI sp4_put_Spacing( IStackPanel4 *i, DOUBLE v )
{ struct xaml_stack_panel *s = impl_from_IStackPanel4( i ); s->spacing = v; xaml_uielement_invalidate_measure( &s->panel.fe.ui ); return S_OK; }
static const IStackPanel4Vtbl sp4_vtbl =
{
    sp4_QueryInterface, sp4_AddRef, sp4_Release,
    sp4_GetIids, sp4_GetRuntimeClassName, sp4_GetTrustLevel,
    sp4_get_Spacing, sp4_put_Spacing,
};

DEFINE_XAML_IINSPECTABLE( sp5, IStackPanel5, struct xaml_stack_panel, &impl->panel.fe.ui.obj )
XAML_DEFINE_VAL_PROP( sp5, IStackPanel5, struct xaml_stack_panel, BackgroundSizing, background_sizing, BackgroundSizing )
static const IStackPanel5Vtbl sp5_vtbl =
{
    sp5_QueryInterface, sp5_AddRef, sp5_Release,
    sp5_GetIids, sp5_GetRuntimeClassName, sp5_GetTrustLevel,
    sp5_get_BackgroundSizing, sp5_put_BackgroundSizing,
};

static HRESULT sp_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_stack_panel *s = CONTAINING_RECORD( o, struct xaml_stack_panel, panel.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IStackPanel ))  { *out = &s->IStackPanel_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanel2 )) { *out = &s->IStackPanel2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanel4 )) { *out = &s->IStackPanel4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanel5 )) { *out = &s->IStackPanel5_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void sp_destroy( struct xaml_object *o )
{
    struct xaml_stack_panel *s = CONTAINING_RECORD( o, struct xaml_stack_panel, panel.fe.ui.obj );
    if (s->border_brush) IBrush_Release( s->border_brush );
}
static HRESULT sp_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_stack_panel *s = CONTAINING_RECORD( o, struct xaml_stack_panel, panel.fe.ui.obj );
    if (!wcscmp( name, L"Orientation" ))
    {
        HSTRING hs = NULL;
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_string( val, &hs )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( hs, NULL );
            s->orientation = (b && !_wcsicmp( b, L"Horizontal" )) ? Orientation_Horizontal : Orientation_Vertical;
            WindowsDeleteString( hs );
            xaml_uielement_invalidate_measure( &s->panel.fe.ui );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { s->orientation = (Orientation)i32; xaml_uielement_invalidate_measure( &s->panel.fe.ui ); return S_OK; }
    }
    else if (!wcscmp( name, L"Spacing" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { s->spacing = d; xaml_uielement_invalidate_measure( &s->panel.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"Padding" ))
    { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { s->padding = t; xaml_uielement_invalidate_measure( &s->panel.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"BorderThickness" ))
    { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { s->border_thickness = t; xaml_uielement_invalidate_measure( &s->panel.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"CornerRadius" ))
    { CornerRadius cr; if (SUCCEEDED(xaml_unbox_corner_radius( val, &cr ))) { s->corner_radius = cr; return S_OK; } }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks sp_hooks =
{
    &xaml_panel_hooks, sp_qi, sp_destroy, stack_panel_measure, stack_panel_arrange,
    NULL, NULL, NULL, NULL, sp_set_prop, NULL, NULL, NULL,
};

struct sp_factory
{
    IActivationFactory IActivationFactory_iface;
    IStackPanelFactory IStackPanelFactory_iface;
    IStackPanelStatics IStackPanelStatics_iface;
    IStackPanelStatics2 IStackPanelStatics2_iface;
    IStackPanelStatics4 IStackPanelStatics4_iface;
    IStackPanelStatics5 IStackPanelStatics5_iface;
};
static inline struct sp_factory *spf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI spf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct sp_factory *f = spf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanelFactory ))  { *o = &f->IStackPanelFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanelStatics ))  { *o = &f->IStackPanelStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanelStatics2 )) { *o = &f->IStackPanelStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanelStatics4 )) { *o = &f->IStackPanelStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStackPanelStatics5 )) { *o = &f->IStackPanelStatics5_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT sp_create( IInspectable *outer, IInspectable **inner, IStackPanel **out )
{
    struct xaml_stack_panel *s;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_panel_init( &s->panel, XAML_CLASS_STACK_PANEL, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, &sp_hooks, outer );
    s->IStackPanel_iface.lpVtbl = &sp_vtbl;
    s->IStackPanel2_iface.lpVtbl = &sp2_vtbl;
    s->IStackPanel4_iface.lpVtbl = &sp4_vtbl;
    s->IStackPanel5_iface.lpVtbl = &sp5_vtbl;
    s->orientation = Orientation_Vertical;
    if (inner) { *inner = &s->panel.fe.ui.obj.inner_inspectable; *out = &s->IStackPanel_iface; IInspectable_AddRef( s->panel.fe.ui.obj.outer ); }
    else *out = &s->IStackPanel_iface;
    return S_OK;
}
static HRESULT WINAPI spf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return sp_create( NULL, NULL, (IStackPanel **)o ); }
static const IActivationFactoryVtbl spf_vtbl =
{ spf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, spf_ActivateInstance };
DEFINE_IINSPECTABLE( spf_cf, IStackPanelFactory, struct sp_factory, IActivationFactory_iface )
static HRESULT WINAPI spf_CreateInstance( IStackPanelFactory *i, IInspectable *outer, IInspectable **inner, IStackPanel **out ) { return sp_create( outer, inner, out ); }
static const IStackPanelFactoryVtbl spf_cf_vtbl =
{ spf_cf_QueryInterface, spf_cf_AddRef, spf_cf_Release, spf_cf_GetIids, spf_cf_GetRuntimeClassName, spf_cf_GetTrustLevel, spf_CreateInstance };

DEFINE_IINSPECTABLE( spf_st, IStackPanelStatics, struct sp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( spf_st, IStackPanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, AreScrollSnapPointsRegular, FALSE )
XAML_DEFINE_DP_GETTER( spf_st, IStackPanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, Orientation, FALSE )
static const IStackPanelStaticsVtbl spf_st_vtbl =
{ spf_st_QueryInterface, spf_st_AddRef, spf_st_Release, spf_st_GetIids, spf_st_GetRuntimeClassName, spf_st_GetTrustLevel, spf_st_get_AreScrollSnapPointsRegularProperty, spf_st_get_OrientationProperty };

DEFINE_IINSPECTABLE( spf_st2, IStackPanelStatics2, struct sp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( spf_st2, IStackPanelStatics2, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, BorderBrush, FALSE )
XAML_DEFINE_DP_GETTER( spf_st2, IStackPanelStatics2, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, BorderThickness, FALSE )
XAML_DEFINE_DP_GETTER( spf_st2, IStackPanelStatics2, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, CornerRadius, FALSE )
XAML_DEFINE_DP_GETTER( spf_st2, IStackPanelStatics2, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, Padding, FALSE )
static const IStackPanelStatics2Vtbl spf_st2_vtbl =
{ spf_st2_QueryInterface, spf_st2_AddRef, spf_st2_Release, spf_st2_GetIids, spf_st2_GetRuntimeClassName, spf_st2_GetTrustLevel, spf_st2_get_BorderBrushProperty, spf_st2_get_BorderThicknessProperty, spf_st2_get_CornerRadiusProperty, spf_st2_get_PaddingProperty };

DEFINE_IINSPECTABLE( spf_st4, IStackPanelStatics4, struct sp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( spf_st4, IStackPanelStatics4, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, Spacing, FALSE )
static const IStackPanelStatics4Vtbl spf_st4_vtbl =
{ spf_st4_QueryInterface, spf_st4_AddRef, spf_st4_Release, spf_st4_GetIids, spf_st4_GetRuntimeClassName, spf_st4_GetTrustLevel, spf_st4_get_SpacingProperty };

DEFINE_IINSPECTABLE( spf_st5, IStackPanelStatics5, struct sp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( spf_st5, IStackPanelStatics5, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, BackgroundSizing, FALSE )
static const IStackPanelStatics5Vtbl spf_st5_vtbl =
{ spf_st5_QueryInterface, spf_st5_AddRef, spf_st5_Release, spf_st5_GetIids, spf_st5_GetRuntimeClassName, spf_st5_GetTrustLevel, spf_st5_get_BackgroundSizingProperty };

static struct sp_factory spf_inst = { { &spf_vtbl }, { &spf_cf_vtbl }, { &spf_st_vtbl }, { &spf_st2_vtbl }, { &spf_st4_vtbl }, { &spf_st5_vtbl } };

/* ============================================================================
 * Canvas (Attached Left / Top / ZIndex Layout)
 * ============================================================================ */
struct xaml_canvas
{
    struct xaml_panel panel;
    ICanvas ICanvas_iface;
};

static HRESULT canvas_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    Size inf = { INFINITY, INFINITY };
    UINT32 i;
    for (i = 0; i < elem->children_count; i++)
    {
        struct xaml_uielement *ch = elem->children[i];
        if (ch && ch->visibility != Visibility_Collapsed)
            IUIElement_Measure( &ch->IUIElement_iface, inf );
    }
    desired->Width = 0.0f;
    desired->Height = 0.0f;
    return S_OK;
}

static HRESULT canvas_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    UINT32 i;
    for (i = 0; i < elem->children_count; i++)
    {
        struct xaml_uielement *ch = elem->children[i];
        DOUBLE left = 0.0, top = 0.0;
        Rect rc;
        if (!ch || ch->visibility == Visibility_Collapsed) continue;
        xaml_ctrl_get_attached_double( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"Left", 0.0, &left );
        xaml_ctrl_get_attached_double( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"Top", 0.0, &top );
        rc.X = (FLOAT)left;
        rc.Y = (FLOAT)top;
        rc.Width = ch->desired_size.Width;
        rc.Height = ch->desired_size.Height;
        IUIElement_Arrange( &ch->IUIElement_iface, rc );
    }
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( canvas, ICanvas, struct xaml_canvas, &impl->panel.fe.ui.obj )
static const ICanvasVtbl canvas_vtbl =
{ canvas_QueryInterface, canvas_AddRef, canvas_Release, canvas_GetIids, canvas_GetRuntimeClassName, canvas_GetTrustLevel };

static HRESULT canvas_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_canvas *c = CONTAINING_RECORD( o, struct xaml_canvas, panel.fe.ui.obj );
    if (IsEqualGUID( r, &IID_ICanvas )) { *out = &c->ICanvas_iface; return S_OK; }
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks canvas_hooks =
{ &xaml_panel_hooks, canvas_qi, NULL, canvas_measure, canvas_arrange, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

struct canvas_factory { IActivationFactory IActivationFactory_iface; ICanvasFactory ICanvasFactory_iface; ICanvasStatics ICanvasStatics_iface; };
static inline struct canvas_factory *canf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct canvas_factory, IActivationFactory_iface ); }
static HRESULT WINAPI canf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct canvas_factory *f = canf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICanvasFactory )) { *o = &f->ICanvasFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICanvasStatics )) { *o = &f->ICanvasStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT canvas_create( IInspectable *outer, IInspectable **inner, ICanvas **out )
{
    struct xaml_canvas *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    xaml_panel_init( &c->panel, XAML_CLASS_CANVAS, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, &canvas_hooks, outer );
    c->ICanvas_iface.lpVtbl = &canvas_vtbl;
    if (inner) { *inner = &c->panel.fe.ui.obj.inner_inspectable; *out = &c->ICanvas_iface; IInspectable_AddRef( c->panel.fe.ui.obj.outer ); }
    else *out = &c->ICanvas_iface;
    return S_OK;
}
static HRESULT WINAPI canf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return canvas_create( NULL, NULL, (ICanvas **)o ); }
static const IActivationFactoryVtbl canf_vtbl =
{ canf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, canf_ActivateInstance };
DEFINE_IINSPECTABLE( canf_cf, ICanvasFactory, struct canvas_factory, IActivationFactory_iface )
static HRESULT WINAPI canf_CreateInstance( ICanvasFactory *i, IInspectable *outer, IInspectable **inner, ICanvas **out ) { return canvas_create( outer, inner, out ); }
static const ICanvasFactoryVtbl canf_cf_vtbl =
{ canf_cf_QueryInterface, canf_cf_AddRef, canf_cf_Release, canf_cf_GetIids, canf_cf_GetRuntimeClassName, canf_cf_GetTrustLevel, canf_CreateInstance };

DEFINE_IINSPECTABLE( canf_st, ICanvasStatics, struct canvas_factory, IActivationFactory_iface )
static HRESULT WINAPI canf_st_get_LeftProperty( ICanvasStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_CANVAS_LEFT ); return xaml_return_iface( dp ? &dp->IDependencyProperty_iface : NULL, (void **)v ); }
static HRESULT WINAPI canf_st_GetLeft( ICanvasStatics *i, IUIElement *el, DOUBLE *v )
{ return xaml_ctrl_get_attached_double( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"Left", 0.0, v ); }
static HRESULT WINAPI canf_st_SetLeft( ICanvasStatics *i, IUIElement *el, DOUBLE v )
{
    HRESULT hr = xaml_ctrl_set_attached_double( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"Left", v );
    struct xaml_uielement *u = el ? xaml_uielement_from_inspectable( (IInspectable *)el ) : NULL;
    if (SUCCEEDED(hr) && u && u->parent) xaml_uielement_invalidate_arrange( u->parent );
    return hr;
}
static HRESULT WINAPI canf_st_get_TopProperty( ICanvasStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_CANVAS_TOP ); return xaml_return_iface( dp ? &dp->IDependencyProperty_iface : NULL, (void **)v ); }
static HRESULT WINAPI canf_st_GetTop( ICanvasStatics *i, IUIElement *el, DOUBLE *v )
{ return xaml_ctrl_get_attached_double( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"Top", 0.0, v ); }
static HRESULT WINAPI canf_st_SetTop( ICanvasStatics *i, IUIElement *el, DOUBLE v )
{
    HRESULT hr = xaml_ctrl_set_attached_double( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"Top", v );
    struct xaml_uielement *u = el ? xaml_uielement_from_inspectable( (IInspectable *)el ) : NULL;
    if (SUCCEEDED(hr) && u && u->parent) xaml_uielement_invalidate_arrange( u->parent );
    return hr;
}
static HRESULT WINAPI canf_st_get_ZIndexProperty( ICanvasStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_CANVAS_ZINDEX ); return xaml_return_iface( dp ? &dp->IDependencyProperty_iface : NULL, (void **)v ); }
static HRESULT WINAPI canf_st_GetZIndex( ICanvasStatics *i, IUIElement *el, INT32 *v )
{ return xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"ZIndex", 0, v ); }
static HRESULT WINAPI canf_st_SetZIndex( ICanvasStatics *i, IUIElement *el, INT32 v )
{ return xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Canvas, L"ZIndex", v ); }
static const ICanvasStaticsVtbl canf_st_vtbl =
{
    canf_st_QueryInterface, canf_st_AddRef, canf_st_Release,
    canf_st_GetIids, canf_st_GetRuntimeClassName, canf_st_GetTrustLevel,
    canf_st_get_LeftProperty, canf_st_GetLeft, canf_st_SetLeft,
    canf_st_get_TopProperty, canf_st_GetTop, canf_st_SetTop,
    canf_st_get_ZIndexProperty, canf_st_GetZIndex, canf_st_SetZIndex,
};
static struct canvas_factory canf_inst = { { &canf_vtbl }, { &canf_cf_vtbl }, { &canf_st_vtbl } };

/* ============================================================================
 * RelativePanel
 * ============================================================================ */
struct xaml_relative_panel
{
    struct xaml_panel panel;
    IRelativePanel IRelativePanel_iface;
    IRelativePanel2 IRelativePanel2_iface;
    IBrush *border_brush;
    Thickness border_thickness;
    CornerRadius corner_radius;
    Thickness padding;
    BackgroundSizing background_sizing;
};

static INT32 relpanel_find_sibling( struct xaml_uielement *panel, struct xaml_uielement *child, const WCHAR *prop )
{
    IInspectable *val = NULL;
    INT32 found = -1;
    UINT32 j;

    if (FAILED(xaml_ctrl_get_attached_obj( child->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, prop, &val )) || !val)
        return -1;

    {
        HSTRING hs = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &hs )) && hs)
        {
            const WCHAR *target_name = WindowsGetStringRawBuffer( hs, NULL );
            if (target_name && *target_name)
            {
                for (j = 0; j < panel->children_count; j++)
                {
                    struct xaml_uielement *sib = panel->children[j];
                    struct xaml_frameworkelement *sfe;
                    if (!sib || sib == child) continue;
                    sfe = xaml_frameworkelement_from_inspectable( sib->obj.outer );
                    if (sfe && sfe->name && !wcscmp( WindowsGetStringRawBuffer( sfe->name, NULL ), target_name ))
                    {
                        found = (INT32)j;
                        break;
                    }
                }
            }
            WindowsDeleteString( hs );
        }
        else
        {
            struct xaml_uielement *su = xaml_uielement_from_inspectable( val );
            if (su && su != child)
            {
                for (j = 0; j < panel->children_count; j++)
                {
                    if (panel->children[j] == su) { found = (INT32)j; break; }
                }
            }
        }
    }
    IInspectable_Release( val );
    return found;
}

struct relpanel_item_info
{
    INT32 left_of, right_of, above, below;
    INT32 align_l, align_r, align_t, align_b, align_hc, align_vc;
    boolean panel_l, panel_r, panel_t, panel_b, panel_hc, panel_vc;
    Rect rect;
    BOOL placed;
};

static void relpanel_collect_info( struct xaml_uielement *elem, struct relpanel_item_info *info )
{
    UINT32 i;
    for (i = 0; i < elem->children_count; i++)
    {
        struct xaml_uielement *ch = elem->children[i];
        info[i].left_of = info[i].right_of = info[i].above = info[i].below = -1;
        info[i].align_l = info[i].align_r = info[i].align_t = info[i].align_b = -1;
        info[i].align_hc = info[i].align_vc = -1;
        info[i].panel_l = info[i].panel_r = info[i].panel_t = info[i].panel_b = FALSE;
        info[i].panel_hc = info[i].panel_vc = FALSE;
        info[i].placed = FALSE;
        memset( &info[i].rect, 0, sizeof(info[i].rect) );
        if (!ch || ch->visibility == Visibility_Collapsed) { info[i].placed = TRUE; continue; }
        info[i].left_of  = relpanel_find_sibling( elem, ch, L"LeftOf" );
        info[i].right_of = relpanel_find_sibling( elem, ch, L"RightOf" );
        info[i].above    = relpanel_find_sibling( elem, ch, L"Above" );
        info[i].below    = relpanel_find_sibling( elem, ch, L"Below" );
        info[i].align_l  = relpanel_find_sibling( elem, ch, L"AlignLeftWith" );
        info[i].align_r  = relpanel_find_sibling( elem, ch, L"AlignRightWith" );
        info[i].align_t  = relpanel_find_sibling( elem, ch, L"AlignTopWith" );
        info[i].align_b  = relpanel_find_sibling( elem, ch, L"AlignBottomWith" );
        info[i].align_hc = relpanel_find_sibling( elem, ch, L"AlignHorizontalCenterWith" );
        info[i].align_vc = relpanel_find_sibling( elem, ch, L"AlignVerticalCenterWith" );
        xaml_ctrl_get_attached_bool( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, L"AlignLeftWithPanel", FALSE, &info[i].panel_l );
        xaml_ctrl_get_attached_bool( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, L"AlignRightWithPanel", FALSE, &info[i].panel_r );
        xaml_ctrl_get_attached_bool( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, L"AlignTopWithPanel", FALSE, &info[i].panel_t );
        xaml_ctrl_get_attached_bool( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, L"AlignBottomWithPanel", FALSE, &info[i].panel_b );
        xaml_ctrl_get_attached_bool( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, L"AlignHorizontalCenterWithPanel", FALSE, &info[i].panel_hc );
        xaml_ctrl_get_attached_bool( ch->obj.outer, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, L"AlignVerticalCenterWithPanel", FALSE, &info[i].panel_vc );
    }
}

static BOOL relpanel_deps_ready( const struct relpanel_item_info *info, UINT32 idx )
{
    const struct relpanel_item_info *it = &info[idx];
    const INT32 deps[10] = { it->left_of, it->right_of, it->above, it->below,
                             it->align_l, it->align_r, it->align_t, it->align_b,
                             it->align_hc, it->align_vc };
    UINT32 k;
    for (k = 0; k < ARRAY_SIZE( deps ); k++)
        if (deps[k] >= 0 && !info[deps[k]].placed) return FALSE;
    return TRUE;
}

static void relpanel_compute_bounds( const struct relpanel_item_info *info, UINT32 idx,
                                     DOUBLE iw, DOUBLE ih, BOOL finite_w, BOOL finite_h,
                                     BOOL *has_l, DOUBLE *lx, BOOL *has_r, DOUBLE *rx,
                                     BOOL *has_t, DOUBLE *ty, BOOL *has_b, DOUBLE *by )
{
    const struct relpanel_item_info *it = &info[idx];
    *has_l = *has_r = *has_t = *has_b = FALSE;
    *lx = 0.0; *rx = iw; *ty = 0.0; *by = ih;

    if (it->panel_l) { *has_l = TRUE; *lx = 0.0; }
    if (it->panel_r && finite_w) { *has_r = TRUE; *rx = iw; }
    if (it->panel_t) { *has_t = TRUE; *ty = 0.0; }
    if (it->panel_b && finite_h) { *has_b = TRUE; *by = ih; }

    if (it->right_of >= 0 && info[it->right_of].placed)
    { *has_l = TRUE; *lx = (DOUBLE)info[it->right_of].rect.X + (DOUBLE)info[it->right_of].rect.Width; }
    if (it->left_of >= 0 && info[it->left_of].placed)
    { *has_r = TRUE; *rx = (DOUBLE)info[it->left_of].rect.X; }
    if (it->below >= 0 && info[it->below].placed)
    { *has_t = TRUE; *ty = (DOUBLE)info[it->below].rect.Y + (DOUBLE)info[it->below].rect.Height; }
    if (it->above >= 0 && info[it->above].placed)
    { *has_b = TRUE; *by = (DOUBLE)info[it->above].rect.Y; }

    if (it->align_l >= 0 && info[it->align_l].placed)
    { *has_l = TRUE; *lx = (DOUBLE)info[it->align_l].rect.X; }
    if (it->align_r >= 0 && info[it->align_r].placed)
    { *has_r = TRUE; *rx = (DOUBLE)info[it->align_r].rect.X + (DOUBLE)info[it->align_r].rect.Width; }
    if (it->align_t >= 0 && info[it->align_t].placed)
    { *has_t = TRUE; *ty = (DOUBLE)info[it->align_t].rect.Y; }
    if (it->align_b >= 0 && info[it->align_b].placed)
    { *has_b = TRUE; *by = (DOUBLE)info[it->align_b].rect.Y + (DOUBLE)info[it->align_b].rect.Height; }
}

static void relpanel_place_rect( const struct relpanel_item_info *info, UINT32 idx,
                                 DOUBLE iw, DOUBLE ih, BOOL finite_w, BOOL finite_h,
                                 DOUBLE dw, DOUBLE dh, Rect *out )
{
    const struct relpanel_item_info *it = &info[idx];
    BOOL has_l, has_r, has_t, has_b;
    DOUBLE lx, rx, ty, by, cx, cy, cw, ch_h;

    relpanel_compute_bounds( info, idx, iw, ih, finite_w, finite_h,
                             &has_l, &lx, &has_r, &rx, &has_t, &ty, &has_b, &by );

    if (has_l && has_r) { cx = lx; cw = fmax( 0.0, rx - lx ); }
    else if (has_l) { cx = lx; cw = dw; }
    else if (has_r) { cx = fmax( 0.0, rx - dw ); cw = dw; }
    else if (it->align_hc >= 0 && info[it->align_hc].placed)
    { cx = (DOUBLE)info[it->align_hc].rect.X + ((DOUBLE)info[it->align_hc].rect.Width - dw) * 0.5; cw = dw; }
    else if (it->panel_hc && finite_w) { cx = fmax( 0.0, (iw - dw) * 0.5 ); cw = dw; }
    else { cx = 0.0; cw = dw; }

    if (has_t && has_b) { cy = ty; ch_h = fmax( 0.0, by - ty ); }
    else if (has_t) { cy = ty; ch_h = dh; }
    else if (has_b) { cy = fmax( 0.0, by - dh ); ch_h = dh; }
    else if (it->align_vc >= 0 && info[it->align_vc].placed)
    { cy = (DOUBLE)info[it->align_vc].rect.Y + ((DOUBLE)info[it->align_vc].rect.Height - dh) * 0.5; ch_h = dh; }
    else if (it->panel_vc && finite_h) { cy = fmax( 0.0, (ih - dh) * 0.5 ); ch_h = dh; }
    else { cy = 0.0; ch_h = dh; }

    out->X = (FLOAT)cx; out->Y = (FLOAT)cy; out->Width = (FLOAT)cw; out->Height = (FLOAT)ch_h;
}

static HRESULT relpanel_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_relative_panel *rp = CONTAINING_RECORD( elem, struct xaml_relative_panel, panel.fe.ui );
    DOUBLE pad_w = rp->padding.Left + rp->padding.Right + rp->border_thickness.Left + rp->border_thickness.Right;
    DOUBLE pad_h = rp->padding.Top + rp->padding.Bottom + rp->border_thickness.Top + rp->border_thickness.Bottom;
    BOOL finite_w = isfinite( avail.Width );
    BOOL finite_h = isfinite( avail.Height );
    DOUBLE iw = finite_w ? fmax( 0.0, (DOUBLE)avail.Width - pad_w ) : INFINITY;
    DOUBLE ih = finite_h ? fmax( 0.0, (DOUBLE)avail.Height - pad_h ) : INFINITY;
    struct relpanel_item_info *info;
    UINT32 i, pass, remaining = 0;
    DOUBLE max_r = 0.0, max_b = 0.0;

    if (!elem->children_count)
    {
        desired->Width = (FLOAT)pad_w;
        desired->Height = (FLOAT)pad_h;
        return S_OK;
    }

    info = calloc( elem->children_count, sizeof(*info) );
    if (!info) return E_OUTOFMEMORY;
    relpanel_collect_info( elem, info );

    for (i = 0; i < elem->children_count; i++) if (!info[i].placed) remaining++;

    for (pass = 0; pass <= elem->children_count && remaining > 0; pass++)
    {
        BOOL progress = FALSE;
        BOOL force = (pass == elem->children_count);
        for (i = 0; i < elem->children_count; i++)
        {
            struct xaml_uielement *ch = elem->children[i];
            BOOL has_l, has_r, has_t, has_b;
            DOUBLE lx, rx, ty, by;
            Size ch_avail;
            if (info[i].placed) continue;
            if (!force && !relpanel_deps_ready( info, i )) continue;

            relpanel_compute_bounds( info, i, iw, ih, finite_w, finite_h,
                                     &has_l, &lx, &has_r, &rx, &has_t, &ty, &has_b, &by );
            if (has_l && has_r)
            {
                if (rx > lx)
                    ch_avail.Width = (FLOAT)(rx - lx);
                else if (info[i].left_of >= 0 && info[info[i].left_of].panel_r)
                    ch_avail.Width = (FLOAT)(finite_w ? fmax( 0.0, iw - lx - (DOUBLE)info[info[i].left_of].rect.Width ) : INFINITY);
                else
                    ch_avail.Width = 0.0f;
            }
            else if (has_l && finite_w) ch_avail.Width = (FLOAT)fmax( 0.0, iw - lx );
            else if (has_r) ch_avail.Width = (FLOAT)fmax( 0.0, rx );
            else ch_avail.Width = (FLOAT)iw;

            if (has_t && has_b)
            {
                if (by > ty)
                    ch_avail.Height = (FLOAT)(by - ty);
                else if (info[i].above >= 0 && info[info[i].above].panel_b)
                    ch_avail.Height = (FLOAT)(finite_h ? fmax( 0.0, ih - ty - (DOUBLE)info[info[i].above].rect.Height ) : INFINITY);
                else
                    ch_avail.Height = 0.0f;
            }
            else if (has_t && finite_h) ch_avail.Height = (FLOAT)fmax( 0.0, ih - ty );
            else if (has_b) ch_avail.Height = (FLOAT)fmax( 0.0, by );
            else ch_avail.Height = (FLOAT)ih;

            IUIElement_Measure( &ch->IUIElement_iface, ch_avail );
            relpanel_place_rect( info, i, iw, ih, FALSE, FALSE,
                                 ch->desired_size.Width, ch->desired_size.Height, &info[i].rect );
            info[i].placed = TRUE;
            remaining--;
            progress = TRUE;
            if ((DOUBLE)info[i].rect.X + (DOUBLE)info[i].rect.Width > max_r)
                max_r = (DOUBLE)info[i].rect.X + (DOUBLE)info[i].rect.Width;
            if ((DOUBLE)info[i].rect.Y + (DOUBLE)info[i].rect.Height > max_b)
                max_b = (DOUBLE)info[i].rect.Y + (DOUBLE)info[i].rect.Height;
        }
        if (!progress && !force)
            pass = elem->children_count - 1;
    }

    free( info );
    desired->Width = (FLOAT)(max_r + pad_w);
    desired->Height = (FLOAT)(max_b + pad_h);
    return S_OK;
}

static HRESULT relpanel_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_relative_panel *rp = CONTAINING_RECORD( elem, struct xaml_relative_panel, panel.fe.ui );
    DOUBLE x0 = rp->padding.Left + rp->border_thickness.Left;
    DOUBLE y0 = rp->padding.Top + rp->border_thickness.Top;
    DOUBLE iw = fmax( 0.0, (DOUBLE)final_rc.Width - x0 - rp->padding.Right - rp->border_thickness.Right );
    DOUBLE ih = fmax( 0.0, (DOUBLE)final_rc.Height - y0 - rp->padding.Bottom - rp->border_thickness.Bottom );
    struct relpanel_item_info *info;
    UINT32 i, pass, remaining = 0;

    if (elem->children_count)
    {
        info = calloc( elem->children_count, sizeof(*info) );
        if (info)
        {
            relpanel_collect_info( elem, info );
            for (i = 0; i < elem->children_count; i++) if (!info[i].placed) remaining++;

            for (pass = 0; pass <= elem->children_count && remaining > 0; pass++)
            {
                BOOL progress = FALSE;
                BOOL force = (pass == elem->children_count);
                for (i = 0; i < elem->children_count; i++)
                {
                    struct xaml_uielement *ch = elem->children[i];
                    Rect rc;
                    if (info[i].placed) continue;
                    if (!force && !relpanel_deps_ready( info, i )) continue;

                    relpanel_place_rect( info, i, iw, ih, TRUE, TRUE,
                                         ch->desired_size.Width, ch->desired_size.Height, &info[i].rect );
                    info[i].placed = TRUE;
                    remaining--;
                    progress = TRUE;
                    rc.X = (FLOAT)(x0 + info[i].rect.X);
                    rc.Y = (FLOAT)(y0 + info[i].rect.Y);
                    rc.Width = info[i].rect.Width;
                    rc.Height = info[i].rect.Height;
                    IUIElement_Arrange( &ch->IUIElement_iface, rc );
                }
                if (!progress && !force)
                    pass = elem->children_count - 1;
            }
            free( info );
        }
    }
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( relp, IRelativePanel, struct xaml_relative_panel, &impl->panel.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( relp, IRelativePanel, struct xaml_relative_panel, BorderBrush, border_brush, IBrush )
XAML_DEFINE_VAL_PROP( relp, IRelativePanel, struct xaml_relative_panel, BorderThickness, border_thickness, Thickness )
XAML_DEFINE_VAL_PROP( relp, IRelativePanel, struct xaml_relative_panel, CornerRadius, corner_radius, CornerRadius )
XAML_DEFINE_VAL_PROP( relp, IRelativePanel, struct xaml_relative_panel, Padding, padding, Thickness )
static const IRelativePanelVtbl relp_vtbl =
{
    relp_QueryInterface, relp_AddRef, relp_Release,
    relp_GetIids, relp_GetRuntimeClassName, relp_GetTrustLevel,
    relp_get_BorderBrush, relp_put_BorderBrush, relp_get_BorderThickness, relp_put_BorderThickness,
    relp_get_CornerRadius, relp_put_CornerRadius, relp_get_Padding, relp_put_Padding,
};
DEFINE_XAML_IINSPECTABLE( relp2, IRelativePanel2, struct xaml_relative_panel, &impl->panel.fe.ui.obj )
XAML_DEFINE_VAL_PROP( relp2, IRelativePanel2, struct xaml_relative_panel, BackgroundSizing, background_sizing, BackgroundSizing )
static const IRelativePanel2Vtbl relp2_vtbl =
{ relp2_QueryInterface, relp2_AddRef, relp2_Release, relp2_GetIids, relp2_GetRuntimeClassName, relp2_GetTrustLevel, relp2_get_BackgroundSizing, relp2_put_BackgroundSizing };

static HRESULT relp_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_relative_panel *rp = CONTAINING_RECORD( o, struct xaml_relative_panel, panel.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IRelativePanel ))  { *out = &rp->IRelativePanel_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRelativePanel2 )) { *out = &rp->IRelativePanel2_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void relp_destroy( struct xaml_object *o )
{
    struct xaml_relative_panel *rp = CONTAINING_RECORD( o, struct xaml_relative_panel, panel.fe.ui.obj );
    if (rp->border_brush) IBrush_Release( rp->border_brush );
}
static HRESULT relp_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_relative_panel *rp = CONTAINING_RECORD( o, struct xaml_relative_panel, panel.fe.ui.obj );
    if (!wcscmp( name, L"Padding" )) { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { rp->padding = t; xaml_fe_mark_prop_set( &rp->panel.fe, XAML_PROP_PADDING ); xaml_uielement_invalidate_measure( &rp->panel.fe.ui ); return S_OK; } }
    if (!wcscmp( name, L"BorderThickness" )) { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { rp->border_thickness = t; xaml_fe_mark_prop_set( &rp->panel.fe, XAML_PROP_BORDER_THICKNESS ); xaml_uielement_invalidate_measure( &rp->panel.fe.ui ); return S_OK; } }
    if (!wcscmp( name, L"CornerRadius" )) { CornerRadius cr; if (SUCCEEDED(xaml_unbox_corner_radius( val, &cr ))) { rp->corner_radius = cr; xaml_fe_mark_prop_set( &rp->panel.fe, XAML_PROP_CORNER_RADIUS ); xaml_uielement_invalidate_visual( &rp->panel.fe.ui ); return S_OK; } }
    if (!wcscmp( name, L"BorderBrush" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&rp->border_brush, b ); if (b) IBrush_Release( b ); xaml_fe_mark_prop_set( &rp->panel.fe, XAML_PROP_BORDER_BRUSH ); xaml_uielement_invalidate_visual( &rp->panel.fe.ui ); return S_OK; } }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks relp_hooks =
{ &xaml_panel_hooks, relp_qi, relp_destroy, relpanel_measure, relpanel_arrange, NULL, NULL, NULL, NULL, relp_set_prop, NULL, NULL, NULL };

BOOL xaml_panel_get_box_chrome( struct xaml_uielement *elem, IBrush **border_brush,
                                Thickness *border_thickness, CornerRadius *corner_radius )
{
    if (!elem) return FALSE;
    if (border_brush) *border_brush = NULL;
    if (border_thickness) memset( border_thickness, 0, sizeof(*border_thickness) );
    if (corner_radius) memset( corner_radius, 0, sizeof(*corner_radius) );

    if (elem->obj.class_id == XAML_CLASS_GRID)
    {
        struct xaml_grid *g = CONTAINING_RECORD( elem, struct xaml_grid, panel.fe.ui );
        if (border_brush && g->border_brush) { *border_brush = g->border_brush; IBrush_AddRef( *border_brush ); }
        if (border_thickness) *border_thickness = g->border_thickness;
        if (corner_radius) *corner_radius = g->corner_radius;
        return TRUE;
    }
    if (elem->obj.class_id == XAML_CLASS_STACK_PANEL)
    {
        struct xaml_stack_panel *sp = CONTAINING_RECORD( elem, struct xaml_stack_panel, panel.fe.ui );
        if (border_brush && sp->border_brush) { *border_brush = sp->border_brush; IBrush_AddRef( *border_brush ); }
        if (border_thickness) *border_thickness = sp->border_thickness;
        if (corner_radius) *corner_radius = sp->corner_radius;
        return TRUE;
    }
    if (elem->obj.class_id == XAML_CLASS_RELATIVE_PANEL)
    {
        struct xaml_relative_panel *rp = CONTAINING_RECORD( elem, struct xaml_relative_panel, panel.fe.ui );
        if (border_brush && rp->border_brush) { *border_brush = rp->border_brush; IBrush_AddRef( *border_brush ); }
        if (border_thickness) *border_thickness = rp->border_thickness;
        if (corner_radius) *corner_radius = rp->corner_radius;
        return TRUE;
    }
    return FALSE;
}

struct relp_factory
{
    IActivationFactory IActivationFactory_iface;
    IRelativePanelFactory IRelativePanelFactory_iface;
    IRelativePanelStatics IRelativePanelStatics_iface;
    IRelativePanelStatics2 IRelativePanelStatics2_iface;
};
static inline struct relp_factory *relpf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct relp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI relpf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct relp_factory *f = relpf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRelativePanelFactory ))  { *o = &f->IRelativePanelFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRelativePanelStatics ))  { *o = &f->IRelativePanelStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRelativePanelStatics2 )) { *o = &f->IRelativePanelStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT relp_create( IInspectable *outer, IInspectable **inner, IRelativePanel **out )
{
    struct xaml_relative_panel *rp;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    rp = calloc( 1, sizeof(*rp) );
    if (!rp) return E_OUTOFMEMORY;
    xaml_panel_init( &rp->panel, XAML_CLASS_RELATIVE_PANEL, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, &relp_hooks, outer );
    rp->IRelativePanel_iface.lpVtbl = &relp_vtbl;
    rp->IRelativePanel2_iface.lpVtbl = &relp2_vtbl;
    if (inner) { *inner = &rp->panel.fe.ui.obj.inner_inspectable; *out = &rp->IRelativePanel_iface; IInspectable_AddRef( rp->panel.fe.ui.obj.outer ); }
    else *out = &rp->IRelativePanel_iface;
    return S_OK;
}
static HRESULT WINAPI relpf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return relp_create( NULL, NULL, (IRelativePanel **)o ); }
static const IActivationFactoryVtbl relpf_vtbl =
{ relpf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, relpf_ActivateInstance };
DEFINE_IINSPECTABLE( relpf_cf, IRelativePanelFactory, struct relp_factory, IActivationFactory_iface )
static HRESULT WINAPI relpf_CreateInstance( IRelativePanelFactory *i, IInspectable *outer, IInspectable **inner, IRelativePanel **out ) { return relp_create( outer, inner, out ); }
static const IRelativePanelFactoryVtbl relpf_cf_vtbl =
{ relpf_cf_QueryInterface, relpf_cf_AddRef, relpf_cf_Release, relpf_cf_GetIids, relpf_cf_GetRuntimeClassName, relpf_cf_GetTrustLevel, relpf_CreateInstance };

#define RP_ATT_OBJ( prop ) \
    XAML_DEFINE_DP_GETTER( relpf_st, IRelativePanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, prop, TRUE ) \
    static HRESULT WINAPI relpf_st_Get##prop( IRelativePanelStatics *i, IUIElement *el, IInspectable **v ) \
    { return xaml_ctrl_get_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, XAML_WIDEN_IDENT(prop), v ); } \
    static HRESULT WINAPI relpf_st_Set##prop( IRelativePanelStatics *i, IUIElement *el, IInspectable *v ) \
    { return xaml_ctrl_set_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, XAML_WIDEN_IDENT(prop), v ); }

#define RP_ATT_BOOL( prop ) \
    XAML_DEFINE_DP_GETTER( relpf_st, IRelativePanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, prop, TRUE ) \
    static HRESULT WINAPI relpf_st_Get##prop( IRelativePanelStatics *i, IUIElement *el, boolean *v ) \
    { return xaml_ctrl_get_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, XAML_WIDEN_IDENT(prop), FALSE, v ); } \
    static HRESULT WINAPI relpf_st_Set##prop( IRelativePanelStatics *i, IUIElement *el, boolean v ) \
    { return xaml_ctrl_set_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, XAML_WIDEN_IDENT(prop), v ); }

DEFINE_IINSPECTABLE( relpf_st, IRelativePanelStatics, struct relp_factory, IActivationFactory_iface )
RP_ATT_OBJ( LeftOf )
RP_ATT_OBJ( Above )
RP_ATT_OBJ( RightOf )
RP_ATT_OBJ( Below )
RP_ATT_OBJ( AlignHorizontalCenterWith )
RP_ATT_OBJ( AlignVerticalCenterWith )
RP_ATT_OBJ( AlignLeftWith )
RP_ATT_OBJ( AlignTopWith )
RP_ATT_OBJ( AlignRightWith )
RP_ATT_OBJ( AlignBottomWith )
RP_ATT_BOOL( AlignLeftWithPanel )
RP_ATT_BOOL( AlignTopWithPanel )
RP_ATT_BOOL( AlignRightWithPanel )
RP_ATT_BOOL( AlignBottomWithPanel )
RP_ATT_BOOL( AlignHorizontalCenterWithPanel )
RP_ATT_BOOL( AlignVerticalCenterWithPanel )
XAML_DEFINE_DP_GETTER( relpf_st, IRelativePanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, BorderBrush, FALSE )
XAML_DEFINE_DP_GETTER( relpf_st, IRelativePanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, BorderThickness, FALSE )
XAML_DEFINE_DP_GETTER( relpf_st, IRelativePanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, CornerRadius, FALSE )
XAML_DEFINE_DP_GETTER( relpf_st, IRelativePanelStatics, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, Padding, FALSE )

static const IRelativePanelStaticsVtbl relpf_st_vtbl =
{
    relpf_st_QueryInterface, relpf_st_AddRef, relpf_st_Release,
    relpf_st_GetIids, relpf_st_GetRuntimeClassName, relpf_st_GetTrustLevel,
    relpf_st_get_LeftOfProperty, relpf_st_GetLeftOf, relpf_st_SetLeftOf,
    relpf_st_get_AboveProperty, relpf_st_GetAbove, relpf_st_SetAbove,
    relpf_st_get_RightOfProperty, relpf_st_GetRightOf, relpf_st_SetRightOf,
    relpf_st_get_BelowProperty, relpf_st_GetBelow, relpf_st_SetBelow,
    relpf_st_get_AlignHorizontalCenterWithProperty, relpf_st_GetAlignHorizontalCenterWith, relpf_st_SetAlignHorizontalCenterWith,
    relpf_st_get_AlignVerticalCenterWithProperty, relpf_st_GetAlignVerticalCenterWith, relpf_st_SetAlignVerticalCenterWith,
    relpf_st_get_AlignLeftWithProperty, relpf_st_GetAlignLeftWith, relpf_st_SetAlignLeftWith,
    relpf_st_get_AlignTopWithProperty, relpf_st_GetAlignTopWith, relpf_st_SetAlignTopWith,
    relpf_st_get_AlignRightWithProperty, relpf_st_GetAlignRightWith, relpf_st_SetAlignRightWith,
    relpf_st_get_AlignBottomWithProperty, relpf_st_GetAlignBottomWith, relpf_st_SetAlignBottomWith,
    relpf_st_get_AlignLeftWithPanelProperty, relpf_st_GetAlignLeftWithPanel, relpf_st_SetAlignLeftWithPanel,
    relpf_st_get_AlignTopWithPanelProperty, relpf_st_GetAlignTopWithPanel, relpf_st_SetAlignTopWithPanel,
    relpf_st_get_AlignRightWithPanelProperty, relpf_st_GetAlignRightWithPanel, relpf_st_SetAlignRightWithPanel,
    relpf_st_get_AlignBottomWithPanelProperty, relpf_st_GetAlignBottomWithPanel, relpf_st_SetAlignBottomWithPanel,
    relpf_st_get_AlignHorizontalCenterWithPanelProperty, relpf_st_GetAlignHorizontalCenterWithPanel, relpf_st_SetAlignHorizontalCenterWithPanel,
    relpf_st_get_AlignVerticalCenterWithPanelProperty, relpf_st_GetAlignVerticalCenterWithPanel, relpf_st_SetAlignVerticalCenterWithPanel,
    relpf_st_get_BorderBrushProperty, relpf_st_get_BorderThicknessProperty,
    relpf_st_get_CornerRadiusProperty, relpf_st_get_PaddingProperty,
};

DEFINE_IINSPECTABLE( relpf_st2, IRelativePanelStatics2, struct relp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( relpf_st2, IRelativePanelStatics2, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel, BackgroundSizing, FALSE )
static const IRelativePanelStatics2Vtbl relpf_st2_vtbl =
{ relpf_st2_QueryInterface, relpf_st2_AddRef, relpf_st2_Release, relpf_st2_GetIids, relpf_st2_GetRuntimeClassName, relpf_st2_GetTrustLevel, relpf_st2_get_BackgroundSizingProperty };

static struct relp_factory relpf_inst = { { &relpf_vtbl }, { &relpf_cf_vtbl }, { &relpf_st_vtbl }, { &relpf_st2_vtbl } };

/* ============================================================================
 * Border (Real Inset Layout)
 * ============================================================================ */
struct xaml_border
{
    struct xaml_frameworkelement fe;
    IBorder IBorder_iface;
    IBorder2 IBorder2_iface;
    IBrush *border_brush;
    Thickness border_thickness;
    IBrush *background;
    CornerRadius corner_radius;
    Thickness padding;
    IUIElement *child;
    IVector_Transition *child_transitions;
    BackgroundSizing background_sizing;
    IBrushTransition *background_transition;
};

static void border_set_child_internal( struct xaml_border *b, IUIElement *child )
{
    xaml_uielement_clear_children( &b->fe.ui );
    xaml_replace_iface( (void **)&b->child, child );
    if (child)
    {
        struct xaml_uielement *cu = xaml_uielement_from_inspectable( (IInspectable *)child );
        if (cu) xaml_uielement_add_child( &b->fe.ui, cu );
    }
    xaml_uielement_invalidate_measure( &b->fe.ui );
}

static HRESULT border_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_border *b = CONTAINING_RECORD( elem, struct xaml_border, fe.ui );
    DOUBLE inset_w = b->border_thickness.Left + b->border_thickness.Right + b->padding.Left + b->padding.Right;
    DOUBLE inset_h = b->border_thickness.Top + b->border_thickness.Bottom + b->padding.Top + b->padding.Bottom;
    Size ch_sz = { 0.0f, 0.0f };
    if (b->child)
    {
        Size ch_avail = { isfinite( avail.Width ) ? (FLOAT)fmax( 0.0, (DOUBLE)avail.Width - inset_w ) : INFINITY,
                          isfinite( avail.Height ) ? (FLOAT)fmax( 0.0, (DOUBLE)avail.Height - inset_h ) : INFINITY };
        IUIElement_Measure( b->child, ch_avail );
        IUIElement_get_DesiredSize( b->child, &ch_sz );
    }
    desired->Width = ch_sz.Width + (FLOAT)inset_w;
    desired->Height = ch_sz.Height + (FLOAT)inset_h;
    return S_OK;
}

static HRESULT border_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_border *b = CONTAINING_RECORD( elem, struct xaml_border, fe.ui );
    if (b->child)
    {
        DOUBLE x0 = b->border_thickness.Left + b->padding.Left;
        DOUBLE y0 = b->border_thickness.Top + b->padding.Top;
        DOUBLE inset_w = x0 + b->border_thickness.Right + b->padding.Right;
        DOUBLE inset_h = y0 + b->border_thickness.Bottom + b->padding.Bottom;
        Rect rc = { (FLOAT)x0, (FLOAT)y0,
                    (FLOAT)fmax( 0.0, (DOUBLE)final_rc.Width - inset_w ),
                    (FLOAT)fmax( 0.0, (DOUBLE)final_rc.Height - inset_h ) };
        IUIElement_Arrange( b->child, rc );
    }
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( border, IBorder, struct xaml_border, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( border, IBorder, struct xaml_border, BorderBrush, border_brush, IBrush )
XAML_DEFINE_VAL_PROP( border, IBorder, struct xaml_border, BorderThickness, border_thickness, Thickness )
XAML_DEFINE_IFACE_PROP( border, IBorder, struct xaml_border, Background, background, IBrush )
XAML_DEFINE_VAL_PROP( border, IBorder, struct xaml_border, CornerRadius, corner_radius, CornerRadius )
XAML_DEFINE_VAL_PROP( border, IBorder, struct xaml_border, Padding, padding, Thickness )
static HRESULT WINAPI border_get_Child( IBorder *i, IUIElement **v )
{ return xaml_return_iface( impl_from_IBorder( i )->child, (void **)v ); }
static HRESULT WINAPI border_put_Child( IBorder *i, IUIElement *v )
{ border_set_child_internal( impl_from_IBorder( i ), v ); return S_OK; }
XAML_DEFINE_IFACE_PROP( border, IBorder, struct xaml_border, ChildTransitions, child_transitions, IVector_Transition )
static const IBorderVtbl border_vtbl =
{
    border_QueryInterface, border_AddRef, border_Release,
    border_GetIids, border_GetRuntimeClassName, border_GetTrustLevel,
    border_get_BorderBrush, border_put_BorderBrush, border_get_BorderThickness, border_put_BorderThickness,
    border_get_Background, border_put_Background, border_get_CornerRadius, border_put_CornerRadius,
    border_get_Padding, border_put_Padding, border_get_Child, border_put_Child,
    border_get_ChildTransitions, border_put_ChildTransitions,
};

DEFINE_XAML_IINSPECTABLE( border2, IBorder2, struct xaml_border, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( border2, IBorder2, struct xaml_border, BackgroundSizing, background_sizing, BackgroundSizing )
XAML_DEFINE_IFACE_PROP( border2, IBorder2, struct xaml_border, BackgroundTransition, background_transition, IBrushTransition )
static const IBorder2Vtbl border2_vtbl =
{
    border2_QueryInterface, border2_AddRef, border2_Release,
    border2_GetIids, border2_GetRuntimeClassName, border2_GetTrustLevel,
    border2_get_BackgroundSizing, border2_put_BackgroundSizing,
    border2_get_BackgroundTransition, border2_put_BackgroundTransition,
};

static HRESULT border_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_border *b = CONTAINING_RECORD( o, struct xaml_border, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IBorder ))  { *out = &b->IBorder_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBorder2 )) { *out = &b->IBorder2_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void border_destroy( struct xaml_object *o )
{
    struct xaml_border *b = CONTAINING_RECORD( o, struct xaml_border, fe.ui.obj );
    if (b->border_brush) IBrush_Release( b->border_brush );
    if (b->background) IBrush_Release( b->background );
    if (b->child) IUIElement_Release( b->child );
    if (b->child_transitions) IVector_Transition_Release( b->child_transitions );
    if (b->background_transition) IBrushTransition_Release( b->background_transition );
}
static HRESULT border_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_border *b = CONTAINING_RECORD( o, struct xaml_border, fe.ui.obj );
    if (!wcscmp( name, L"Background" ))
    { IBrush *br = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &br ))) { xaml_replace_iface( (void **)&b->background, br ); if (br) IBrush_Release( br ); xaml_uielement_invalidate_visual( &b->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"BorderBrush" ))
    { IBrush *br = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &br ))) { xaml_replace_iface( (void **)&b->border_brush, br ); if (br) IBrush_Release( br ); xaml_uielement_invalidate_visual( &b->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"BorderThickness" ))
    { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { b->border_thickness = t; xaml_uielement_invalidate_measure( &b->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"Padding" ))
    { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { b->padding = t; xaml_uielement_invalidate_measure( &b->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"CornerRadius" ))
    { CornerRadius cr; if (SUCCEEDED(xaml_unbox_corner_radius( val, &cr ))) { b->corner_radius = cr; return S_OK; } }
    else if (!wcscmp( name, L"Child" ))
    { IUIElement *u = NULL; if (!val) { border_set_child_internal( b, NULL ); return S_OK; } if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&u ))) { border_set_child_internal( b, u ); IUIElement_Release( u ); return S_OK; } }
    return E_NOTIMPL;
}
static HRESULT border_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_border *b = CONTAINING_RECORD( o, struct xaml_border, fe.ui.obj );
    IUIElement *u = NULL;
    if (child && SUCCEEDED(IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&u )))
    { border_set_child_internal( b, u ); IUIElement_Release( u ); return S_OK; }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks border_hooks =
{ &xaml_frameworkelement_hooks, border_qi, border_destroy, border_measure, border_arrange, NULL, NULL, NULL, NULL, border_set_prop, NULL, border_add_child, NULL };

struct border_factory { IActivationFactory IActivationFactory_iface; IBorderStatics IBorderStatics_iface; IBorderStatics2 IBorderStatics2_iface; };
static inline struct border_factory *bf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct border_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct border_factory *f = bf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBorderStatics ))  { *o = &f->IBorderStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBorderStatics2 )) { *o = &f->IBorderStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI bf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_border *b;
    if (!o) return E_POINTER;
    b = calloc( 1, sizeof(*b) );
    if (!b) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( &b->fe, XAML_CLASS_BORDER, RuntimeClass_Windows_UI_Xaml_Controls_Border, &border_hooks, NULL );
    b->IBorder_iface.lpVtbl = &border_vtbl;
    b->IBorder2_iface.lpVtbl = &border2_vtbl;
    *o = (IInspectable *)&b->IBorder_iface;
    return S_OK;
}
static const IActivationFactoryVtbl bf_vtbl =
{ bf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, bf_ActivateInstance };
DEFINE_IINSPECTABLE( bf_st, IBorderStatics, struct border_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( bf_st, IBorderStatics, RuntimeClass_Windows_UI_Xaml_Controls_Border, BorderBrush, FALSE )
XAML_DEFINE_DP_GETTER( bf_st, IBorderStatics, RuntimeClass_Windows_UI_Xaml_Controls_Border, BorderThickness, FALSE )
XAML_DEFINE_DP_GETTER( bf_st, IBorderStatics, RuntimeClass_Windows_UI_Xaml_Controls_Border, Background, FALSE )
XAML_DEFINE_DP_GETTER( bf_st, IBorderStatics, RuntimeClass_Windows_UI_Xaml_Controls_Border, CornerRadius, FALSE )
XAML_DEFINE_DP_GETTER( bf_st, IBorderStatics, RuntimeClass_Windows_UI_Xaml_Controls_Border, Padding, FALSE )
XAML_DEFINE_DP_GETTER( bf_st, IBorderStatics, RuntimeClass_Windows_UI_Xaml_Controls_Border, ChildTransitions, FALSE )
static const IBorderStaticsVtbl bf_st_vtbl =
{ bf_st_QueryInterface, bf_st_AddRef, bf_st_Release, bf_st_GetIids, bf_st_GetRuntimeClassName, bf_st_GetTrustLevel, bf_st_get_BorderBrushProperty, bf_st_get_BorderThicknessProperty, bf_st_get_BackgroundProperty, bf_st_get_CornerRadiusProperty, bf_st_get_PaddingProperty, bf_st_get_ChildTransitionsProperty };
DEFINE_IINSPECTABLE( bf_st2, IBorderStatics2, struct border_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( bf_st2, IBorderStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Border, BackgroundSizing, FALSE )
static const IBorderStatics2Vtbl bf_st2_vtbl =
{ bf_st2_QueryInterface, bf_st2_AddRef, bf_st2_Release, bf_st2_GetIids, bf_st2_GetRuntimeClassName, bf_st2_GetTrustLevel, bf_st2_get_BackgroundSizingProperty };
static struct border_factory bf_inst = { { &bf_vtbl }, { &bf_st_vtbl }, { &bf_st2_vtbl } };

/* ============================================================================
 * Viewbox
 * ============================================================================ */
struct xaml_viewbox
{
    struct xaml_frameworkelement fe;
    IViewbox IViewbox_iface;
    IUIElement *child;
    Stretch stretch;
    StretchDirection stretch_dir;
};

static void viewbox_set_child( struct xaml_viewbox *vb, IUIElement *child )
{
    xaml_uielement_clear_children( &vb->fe.ui );
    xaml_replace_iface( (void **)&vb->child, child );
    if (child)
    {
        struct xaml_uielement *cu = xaml_uielement_from_inspectable( (IInspectable *)child );
        if (cu) xaml_uielement_add_child( &vb->fe.ui, cu );
    }
    xaml_uielement_invalidate_measure( &vb->fe.ui );
}

static HRESULT viewbox_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_viewbox *vb = CONTAINING_RECORD( elem, struct xaml_viewbox, fe.ui );
    Size ch_sz = { 0.0f, 0.0f };
    if (vb->child)
    {
        Size inf = { INFINITY, INFINITY };
        IUIElement_Measure( vb->child, inf );
        IUIElement_get_DesiredSize( vb->child, &ch_sz );
    }
    if (vb->stretch == Stretch_None || ch_sz.Width <= 0.0f || ch_sz.Height <= 0.0f)
    {
        *desired = ch_sz;
        return S_OK;
    }
    {
        DOUBLE sx = isfinite( avail.Width ) ? (DOUBLE)avail.Width / ch_sz.Width : 1.0;
        DOUBLE sy = isfinite( avail.Height ) ? (DOUBLE)avail.Height / ch_sz.Height : 1.0;
        if (vb->stretch == Stretch_Uniform) { DOUBLE s = fmin( sx, sy ); sx = sy = s; }
        else if (vb->stretch == Stretch_UniformToFill) { DOUBLE s = fmax( sx, sy ); sx = sy = s; }
        if (vb->stretch_dir == StretchDirection_UpOnly) { sx = fmax( 1.0, sx ); sy = fmax( 1.0, sy ); }
        else if (vb->stretch_dir == StretchDirection_DownOnly) { sx = fmin( 1.0, sx ); sy = fmin( 1.0, sy ); }
        desired->Width = (FLOAT)(ch_sz.Width * sx);
        desired->Height = (FLOAT)(ch_sz.Height * sy);
    }
    return S_OK;
}

static HRESULT viewbox_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_viewbox *vb = CONTAINING_RECORD( elem, struct xaml_viewbox, fe.ui );
    if (vb->child)
    {
        Size ch_sz = { 0.0f, 0.0f };
        Rect rc;
        IUIElement_get_DesiredSize( vb->child, &ch_sz );
        rc.X = 0.0f; rc.Y = 0.0f; rc.Width = ch_sz.Width; rc.Height = ch_sz.Height;
        IUIElement_Arrange( vb->child, rc );
    }
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( vb, IViewbox, struct xaml_viewbox, &impl->fe.ui.obj )
static HRESULT WINAPI vb_get_Child( IViewbox *i, IUIElement **v ) { return xaml_return_iface( impl_from_IViewbox( i )->child, (void **)v ); }
static HRESULT WINAPI vb_put_Child( IViewbox *i, IUIElement *v ) { viewbox_set_child( impl_from_IViewbox( i ), v ); return S_OK; }
XAML_DEFINE_VAL_PROP( vb, IViewbox, struct xaml_viewbox, Stretch, stretch, Stretch )
XAML_DEFINE_VAL_PROP( vb, IViewbox, struct xaml_viewbox, StretchDirection, stretch_dir, StretchDirection )
static const IViewboxVtbl vb_vtbl =
{ vb_QueryInterface, vb_AddRef, vb_Release, vb_GetIids, vb_GetRuntimeClassName, vb_GetTrustLevel, vb_get_Child, vb_put_Child, vb_get_Stretch, vb_put_Stretch, vb_get_StretchDirection, vb_put_StretchDirection };

static HRESULT vb_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_viewbox *v = CONTAINING_RECORD( o, struct xaml_viewbox, fe.ui.obj ); if (IsEqualGUID( r, &IID_IViewbox )) { *out = &v->IViewbox_iface; return S_OK; } return E_NOINTERFACE; }
static void vb_destroy( struct xaml_object *o )
{ struct xaml_viewbox *v = CONTAINING_RECORD( o, struct xaml_viewbox, fe.ui.obj ); if (v->child) IUIElement_Release( v->child ); }
static HRESULT vb_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_viewbox *v = CONTAINING_RECORD( o, struct xaml_viewbox, fe.ui.obj );
    IUIElement *u = NULL;
    if (child && SUCCEEDED(IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&u ))) { viewbox_set_child( v, u ); IUIElement_Release( u ); return S_OK; }
    return E_NOTIMPL;
}
static HRESULT vb_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_viewbox *v = CONTAINING_RECORD( o, struct xaml_viewbox, fe.ui.obj );
    if (!wcscmp( name, L"Child" ))
    {
        IUIElement *u = NULL;
        if (!val) { viewbox_set_child( v, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&u )) && u)
        {
            viewbox_set_child( v, u );
            IUIElement_Release( u );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"Stretch" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { v->stretch = (Stretch)i32; xaml_uielement_invalidate_measure( &v->fe.ui ); return S_OK; }
    }
    else if (!wcscmp( name, L"StretchDirection" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { v->stretch_dir = (StretchDirection)i32; xaml_uielement_invalidate_measure( &v->fe.ui ); return S_OK; }
    }
    return E_NOTIMPL;
}
static HRESULT vb_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_viewbox *v = CONTAINING_RECORD( o, struct xaml_viewbox, fe.ui.obj );
    if (!wcscmp( name, L"Child" )) return xaml_return_iface( v->child, (void **)val );
    if (!wcscmp( name, L"Stretch" )) return xaml_box_int32( v->stretch, val );
    if (!wcscmp( name, L"StretchDirection" )) return xaml_box_int32( v->stretch_dir, val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks vb_hooks =
{ &xaml_frameworkelement_hooks, vb_qi, vb_destroy, viewbox_measure, viewbox_arrange, NULL, NULL, NULL, NULL, vb_set_prop, vb_get_prop, vb_add_child, NULL };

struct vb_factory { IActivationFactory IActivationFactory_iface; IViewboxStatics IViewboxStatics_iface; };
static inline struct vb_factory *vbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct vb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI vbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct vb_factory *f = vbf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IViewboxStatics )) { *o = &f->IViewboxStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI vbf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_viewbox *v = calloc( 1, sizeof(*v) );
    if (!v) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( &v->fe, XAML_CLASS_VIEWBOX, RuntimeClass_Windows_UI_Xaml_Controls_Viewbox, &vb_hooks, NULL );
    v->IViewbox_iface.lpVtbl = &vb_vtbl;
    v->stretch = Stretch_Uniform;
    v->stretch_dir = StretchDirection_Both;
    *o = (IInspectable *)&v->IViewbox_iface;
    return S_OK;
}
static const IActivationFactoryVtbl vbf_vtbl =
{ vbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, vbf_ActivateInstance };
DEFINE_IINSPECTABLE( vbf_st, IViewboxStatics, struct vb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( vbf_st, IViewboxStatics, RuntimeClass_Windows_UI_Xaml_Controls_Viewbox, Stretch, FALSE )
XAML_DEFINE_DP_GETTER( vbf_st, IViewboxStatics, RuntimeClass_Windows_UI_Xaml_Controls_Viewbox, StretchDirection, FALSE )
static const IViewboxStaticsVtbl vbf_st_vtbl =
{ vbf_st_QueryInterface, vbf_st_AddRef, vbf_st_Release, vbf_st_GetIids, vbf_st_GetRuntimeClassName, vbf_st_GetTrustLevel, vbf_st_get_StretchProperty, vbf_st_get_StretchDirectionProperty };
static struct vb_factory vbf_inst = { { &vbf_vtbl }, { &vbf_st_vtbl } };

/* ============================================================================
 * ContentPresenter (Composable) & ScrollContentPresenter
 * ============================================================================ */
static void xaml_content_presenter_sync_content( struct xaml_content_presenter *cp )
{
    IInspectable *val = cp->content;
    IDataTemplate *tmpl = NULL;
    BOOL release_tmpl = FALSE;

    if (cp->content_ui)
    {
        xaml_uielement_remove_child( &cp->fe.ui, cp->content_ui );
        cp->content_ui = NULL;
    }

    if (val)
    {
        if (cp->content_template)
        {
            tmpl = cp->content_template;
        }
        else if (cp->content_template_selector)
        {
            IDataTemplateSelector_SelectTemplate( cp->content_template_selector, val,
                    &cp->fe.ui.obj.IDependencyObject_iface, &tmpl );
            if (!tmpl)
            {
                IDataTemplateSelector2 *sel2 = NULL;
                if (SUCCEEDED(IDataTemplateSelector_QueryInterface( cp->content_template_selector,
                        &IID_IDataTemplateSelector2, (void **)&sel2 )) && sel2)
                {
                    IDataTemplateSelector2_SelectTemplateForItem( sel2, val, &tmpl );
                    IDataTemplateSelector2_Release( sel2 );
                }
            }
            release_tmpl = (tmpl != NULL);
        }

        if (tmpl)
        {
            IDependencyObject *root_do = NULL;
            if (SUCCEEDED(IDataTemplate_LoadContent( tmpl, &root_do )) && root_do)
            {
                struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)root_do );
                if (u)
                {
                    IFrameworkElement *fe = NULL;
                    if (SUCCEEDED(IDependencyObject_QueryInterface( root_do, &IID_IFrameworkElement, (void **)&fe )) && fe)
                    {
                        IFrameworkElement_put_DataContext( fe, val );
                        IFrameworkElement_Release( fe );
                    }
                    xaml_uielement_add_child( &cp->fe.ui, u );
                    cp->content_ui = u;
                }
                IDependencyObject_Release( root_do );
            }
            if (release_tmpl) IDataTemplate_Release( tmpl );
        }
        else
        {
            struct xaml_uielement *u = xaml_uielement_from_inspectable( val );
            if (u)
            {
                xaml_uielement_add_child( &cp->fe.ui, u );
                cp->content_ui = u;
            }
            else
            {
                IPropertyValue *pv = NULL;
                PropertyType pt = PropertyType_Empty;
                HSTRING hstr = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )) && pv)
                {
                    if (SUCCEEDED(IPropertyValue_get_Type( pv, &pt )) && pt == PropertyType_String &&
                        SUCCEEDED(IPropertyValue_GetString( pv, &hstr )) && hstr && WindowsGetStringLen( hstr ) > 0)
                    {
                        HSTRING tb_cls = NULL;
                        IInspectable *tb_inst = NULL;
                        if (SUCCEEDED(WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_TextBlock,
                                wcslen( RuntimeClass_Windows_UI_Xaml_Controls_TextBlock ), &tb_cls )))
                        {
                            if (SUCCEEDED(RoActivateInstance( tb_cls, &tb_inst )) && tb_inst)
                            {
                                ITextBlock *tb = NULL;
                                if (SUCCEEDED(IInspectable_QueryInterface( tb_inst, &IID_ITextBlock, (void **)&tb )) && tb)
                                {
                                    struct xaml_uielement *tbu;
                                    ITextBlock_put_Text( tb, hstr );
                                    if (cp->font_size > 0.0) ITextBlock_put_FontSize( tb, cp->font_size );
                                    if (cp->foreground) ITextBlock_put_Foreground( tb, cp->foreground );
                                    tbu = xaml_uielement_from_inspectable( tb_inst );
                                    if (tbu)
                                    {
                                        xaml_uielement_add_child( &cp->fe.ui, tbu );
                                        cp->content_ui = tbu;
                                    }
                                    ITextBlock_Release( tb );
                                }
                                IInspectable_Release( tb_inst );
                            }
                            WindowsDeleteString( tb_cls );
                        }
                    }
                    if (hstr) WindowsDeleteString( hstr );
                    IPropertyValue_Release( pv );
                }
            }
        }
    }
    xaml_uielement_invalidate_measure( &cp->fe.ui );
}

void xaml_content_presenter_set_content_internal( struct xaml_content_presenter *cp, IInspectable *val )
{
    if (cp->content == val) return;
    xaml_replace_iface( (void **)&cp->content, val );
    xaml_content_presenter_sync_content( cp );
}

static HRESULT cp_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_content_presenter *cp = CONTAINING_RECORD( elem, struct xaml_content_presenter, fe.ui );
    DOUBLE inset_w = cp->padding.Left + cp->padding.Right + cp->border_thickness.Left + cp->border_thickness.Right;
    DOUBLE inset_h = cp->padding.Top + cp->padding.Bottom + cp->border_thickness.Top + cp->border_thickness.Bottom;
    Size ch_sz = { 0.0f, 0.0f };
    if (cp->content_ui)
    {
        Size ch_avail = { isfinite( avail.Width ) ? (FLOAT)fmax( 0.0, (DOUBLE)avail.Width - inset_w ) : INFINITY,
                          isfinite( avail.Height ) ? (FLOAT)fmax( 0.0, (DOUBLE)avail.Height - inset_h ) : INFINITY };
        IUIElement_Measure( &cp->content_ui->IUIElement_iface, ch_avail );
        ch_sz = cp->content_ui->desired_size;
    }
    else if (cp->content && !xaml_uielement_from_inspectable( cp->content ))
    {
        HSTRING text = NULL;
        if (SUCCEEDED(xaml_unbox_string( cp->content, &text )) && text)
        {
            UINT32 len = 0;
            const WCHAR *buf = WindowsGetStringRawBuffer( text, &len );
            if (buf && len)
            {
                const struct xaml_render_backend *rb = xaml_get_render_backend();
                DOUBLE max_w = isfinite( avail.Width ) ? fmax( 0.0, (DOUBLE)avail.Width - inset_w ) : INFINITY;
                DOUBLE fsz = (cp->font_size > 0.0 && !isnan( cp->font_size )) ? cp->font_size : 14.0;
                HSTRING ff_hs = NULL;
                const WCHAR *ff_name = L"Segoe UI";
                if (cp->font_family && SUCCEEDED(IFontFamily_get_Source( cp->font_family, &ff_hs )) && ff_hs)
                    ff_name = WindowsGetStringRawBuffer( ff_hs, NULL );
                if (rb && rb->measure_text &&
                    SUCCEEDED(rb->measure_text( buf, len, ff_name, fsz, cp->font_weight.Weight,
                                                cp->font_style, max_w, cp->text_wrapping, &ch_sz )))
                {
                    /* measured by DirectWrite */
                }
                else
                {
                    ch_sz.Width = (FLOAT)(len * fsz * 0.56);
                    ch_sz.Height = (FLOAT)(fsz * 1.35);
                }
                if (ff_hs) WindowsDeleteString( ff_hs );
            }
            WindowsDeleteString( text );
        }
    }
    desired->Width = ch_sz.Width + (FLOAT)inset_w;
    desired->Height = ch_sz.Height + (FLOAT)inset_h;
    return S_OK;
}

static HRESULT cp_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_content_presenter *cp = CONTAINING_RECORD( elem, struct xaml_content_presenter, fe.ui );
    if (cp->content_ui)
    {
        DOUBLE x0 = cp->padding.Left + cp->border_thickness.Left;
        DOUBLE y0 = cp->padding.Top + cp->border_thickness.Top;
        DOUBLE iw = fmax( 0.0, (DOUBLE)final_rc.Width - x0 - cp->padding.Right - cp->border_thickness.Right );
        DOUBLE ih = fmax( 0.0, (DOUBLE)final_rc.Height - y0 - cp->padding.Bottom - cp->border_thickness.Bottom );
        DOUBLE cw = iw, ch = ih, cx = x0, cy = y0;
        DOUBLE dw = cp->content_ui->desired_size.Width;
        DOUBLE dh = cp->content_ui->desired_size.Height;

        if (cp->horizontal_content_alignment != HorizontalAlignment_Stretch)
        {
            cw = fmin( iw, dw );
            if (cp->horizontal_content_alignment == HorizontalAlignment_Center)
                cx = x0 + fmax( 0.0, (iw - cw) * 0.5 );
            else if (cp->horizontal_content_alignment == HorizontalAlignment_Right)
                cx = x0 + fmax( 0.0, iw - cw );
        }
        if (cp->vertical_content_alignment != VerticalAlignment_Stretch)
        {
            ch = fmin( ih, dh );
            if (cp->vertical_content_alignment == VerticalAlignment_Center)
                cy = y0 + fmax( 0.0, (ih - ch) * 0.5 );
            else if (cp->vertical_content_alignment == VerticalAlignment_Bottom)
                cy = y0 + fmax( 0.0, ih - ch );
        }
        {
            Rect rc = { (FLOAT)cx, (FLOAT)cy, (FLOAT)cw, (FLOAT)ch };
            IUIElement_Arrange( &cp->content_ui->IUIElement_iface, rc );
        }
    }
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

BOOL xaml_content_presenter_get_box_chrome( struct xaml_uielement *elem, IBrush **bg,
                                            IBrush **border_brush, Thickness *border_thickness,
                                            CornerRadius *corner_radius, Thickness *padding,
                                            HorizontalAlignment *halign, VerticalAlignment *valign )
{
    struct xaml_content_presenter *cp;
    if (!elem || (elem->obj.class_id != XAML_CLASS_CONTENT_PRESENTER &&
                  elem->obj.class_id != XAML_CLASS_SCROLL_CONTENT_PRESENTER))
        return FALSE;
    cp = CONTAINING_RECORD( elem, struct xaml_content_presenter, fe.ui );
    if (bg) { *bg = cp->background; if (*bg) IBrush_AddRef( *bg ); }
    if (border_brush) { *border_brush = cp->border_brush; if (*border_brush) IBrush_AddRef( *border_brush ); }
    if (border_thickness) *border_thickness = cp->border_thickness;
    if (corner_radius) *corner_radius = cp->corner_radius;
    if (padding) *padding = cp->padding;
    if (halign) *halign = cp->horizontal_content_alignment;
    if (valign) *valign = cp->vertical_content_alignment;
    return TRUE;
}

DEFINE_XAML_IINSPECTABLE( cp, IContentPresenter, struct xaml_content_presenter, &impl->fe.ui.obj )
static HRESULT WINAPI cp_get_Content( IContentPresenter *i, IInspectable **v )
{ return xaml_return_iface( impl_from_IContentPresenter( i )->content, (void **)v ); }
static HRESULT WINAPI cp_put_Content( IContentPresenter *i, IInspectable *v )
{ xaml_content_presenter_set_content_internal( impl_from_IContentPresenter( i ), v ); return S_OK; }
static HRESULT WINAPI cp_get_ContentTemplate( IContentPresenter *i, IDataTemplate **v )
{ return xaml_return_iface( impl_from_IContentPresenter( i )->content_template, (void **)v ); }
static HRESULT WINAPI cp_put_ContentTemplate( IContentPresenter *i, IDataTemplate *v )
{
    struct xaml_content_presenter *c = impl_from_IContentPresenter( i );
    IDataTemplate *old = c->content_template;
    IContentPresenterOverrides *ov = NULL;
    if (old == v) return S_OK;
    if (old) IDataTemplate_AddRef( old );
    xaml_replace_iface( (void **)&c->content_template, v );
    xaml_content_presenter_sync_content( c );
    if (SUCCEEDED(xaml_object_qi_outer( &c->fe.ui.obj, &IID_IContentPresenterOverrides, (void **)&ov )))
    {
        IContentPresenterOverrides_OnContentTemplateChanged( ov, old, v );
        IContentPresenterOverrides_Release( ov );
    }
    if (old) IDataTemplate_Release( old );
    return S_OK;
}
static HRESULT WINAPI cp_get_ContentTemplateSelector( IContentPresenter *i, IDataTemplateSelector **v )
{ return xaml_return_iface( impl_from_IContentPresenter( i )->content_template_selector, (void **)v ); }
static HRESULT WINAPI cp_put_ContentTemplateSelector( IContentPresenter *i, IDataTemplateSelector *v )
{
    struct xaml_content_presenter *c = impl_from_IContentPresenter( i );
    IDataTemplateSelector *old = c->content_template_selector;
    IContentPresenterOverrides *ov = NULL;
    if (old == v) return S_OK;
    if (old) IDataTemplateSelector_AddRef( old );
    xaml_replace_iface( (void **)&c->content_template_selector, v );
    xaml_content_presenter_sync_content( c );
    if (SUCCEEDED(xaml_object_qi_outer( &c->fe.ui.obj, &IID_IContentPresenterOverrides, (void **)&ov )))
    {
        IContentPresenterOverrides_OnContentTemplateSelectorChanged( ov, old, v );
        IContentPresenterOverrides_Release( ov );
    }
    if (old) IDataTemplateSelector_Release( old );
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( cp, IContentPresenter, struct xaml_content_presenter, ContentTransitions, content_transitions, IVector_Transition )
XAML_DEFINE_VAL_PROP( cp, IContentPresenter, struct xaml_content_presenter, FontSize, font_size, DOUBLE )
XAML_DEFINE_IFACE_PROP( cp, IContentPresenter, struct xaml_content_presenter, FontFamily, font_family, IFontFamily )
XAML_DEFINE_VAL_PROP( cp, IContentPresenter, struct xaml_content_presenter, FontWeight, font_weight, FontWeight )
XAML_DEFINE_VAL_PROP( cp, IContentPresenter, struct xaml_content_presenter, FontStyle, font_style, FontStyle )
XAML_DEFINE_VAL_PROP( cp, IContentPresenter, struct xaml_content_presenter, FontStretch, font_stretch, FontStretch )
XAML_DEFINE_VAL_PROP( cp, IContentPresenter, struct xaml_content_presenter, CharacterSpacing, character_spacing, INT32 )
XAML_DEFINE_IFACE_PROP( cp, IContentPresenter, struct xaml_content_presenter, Foreground, foreground, IBrush )
static const IContentPresenterVtbl cp_vtbl =
{
    cp_QueryInterface, cp_AddRef, cp_Release, cp_GetIids, cp_GetRuntimeClassName, cp_GetTrustLevel,
    cp_get_Content, cp_put_Content, cp_get_ContentTemplate, cp_put_ContentTemplate,
    cp_get_ContentTemplateSelector, cp_put_ContentTemplateSelector,
    cp_get_ContentTransitions, cp_put_ContentTransitions,
    cp_get_FontSize, cp_put_FontSize, cp_get_FontFamily, cp_put_FontFamily,
    cp_get_FontWeight, cp_put_FontWeight, cp_get_FontStyle, cp_put_FontStyle,
    cp_get_FontStretch, cp_put_FontStretch, cp_get_CharacterSpacing, cp_put_CharacterSpacing,
    cp_get_Foreground, cp_put_Foreground,
};

DEFINE_XAML_IINSPECTABLE( cp2, IContentPresenter2, struct xaml_content_presenter, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( cp2, IContentPresenter2, struct xaml_content_presenter, OpticalMarginAlignment, optical_margin_alignment, OpticalMarginAlignment )
XAML_DEFINE_VAL_PROP( cp2, IContentPresenter2, struct xaml_content_presenter, TextLineBounds, text_line_bounds, TextLineBounds )
static const IContentPresenter2Vtbl cp2_vtbl =
{ cp2_QueryInterface, cp2_AddRef, cp2_Release, cp2_GetIids, cp2_GetRuntimeClassName, cp2_GetTrustLevel, cp2_get_OpticalMarginAlignment, cp2_put_OpticalMarginAlignment, cp2_get_TextLineBounds, cp2_put_TextLineBounds };

DEFINE_XAML_IINSPECTABLE( cp3, IContentPresenter3, struct xaml_content_presenter, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( cp3, IContentPresenter3, struct xaml_content_presenter, IsTextScaleFactorEnabled, is_text_scale_factor_enabled, boolean )
static const IContentPresenter3Vtbl cp3_vtbl =
{ cp3_QueryInterface, cp3_AddRef, cp3_Release, cp3_GetIids, cp3_GetRuntimeClassName, cp3_GetTrustLevel, cp3_get_IsTextScaleFactorEnabled, cp3_put_IsTextScaleFactorEnabled };

DEFINE_XAML_IINSPECTABLE( cp4, IContentPresenter4, struct xaml_content_presenter, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, TextWrapping, text_wrapping, TextWrapping )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, MaxLines, max_lines, INT32 )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, LineStackingStrategy, line_stacking_strategy, LineStackingStrategy )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, LineHeight, line_height, DOUBLE )
XAML_DEFINE_IFACE_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, BorderBrush, border_brush, IBrush )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, BorderThickness, border_thickness, Thickness )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, CornerRadius, corner_radius, CornerRadius )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, Padding, padding, Thickness )
XAML_DEFINE_IFACE_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, Background, background, IBrush )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, HorizontalContentAlignment, horizontal_content_alignment, HorizontalAlignment )
XAML_DEFINE_VAL_PROP( cp4, IContentPresenter4, struct xaml_content_presenter, VerticalContentAlignment, vertical_content_alignment, VerticalAlignment )
static const IContentPresenter4Vtbl cp4_vtbl =
{
    cp4_QueryInterface, cp4_AddRef, cp4_Release, cp4_GetIids, cp4_GetRuntimeClassName, cp4_GetTrustLevel,
    cp4_get_TextWrapping, cp4_put_TextWrapping, cp4_get_MaxLines, cp4_put_MaxLines,
    cp4_get_LineStackingStrategy, cp4_put_LineStackingStrategy, cp4_get_LineHeight, cp4_put_LineHeight,
    cp4_get_BorderBrush, cp4_put_BorderBrush, cp4_get_BorderThickness, cp4_put_BorderThickness,
    cp4_get_CornerRadius, cp4_put_CornerRadius, cp4_get_Padding, cp4_put_Padding,
    cp4_get_Background, cp4_put_Background,
    cp4_get_HorizontalContentAlignment, cp4_put_HorizontalContentAlignment,
    cp4_get_VerticalContentAlignment, cp4_put_VerticalContentAlignment,
};

DEFINE_XAML_IINSPECTABLE( cp5, IContentPresenter5, struct xaml_content_presenter, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( cp5, IContentPresenter5, struct xaml_content_presenter, BackgroundTransition, background_transition, IBrushTransition )
XAML_DEFINE_VAL_PROP( cp5, IContentPresenter5, struct xaml_content_presenter, BackgroundSizing, background_sizing, BackgroundSizing )
static const IContentPresenter5Vtbl cp5_vtbl =
{ cp5_QueryInterface, cp5_AddRef, cp5_Release, cp5_GetIids, cp5_GetRuntimeClassName, cp5_GetTrustLevel, cp5_get_BackgroundTransition, cp5_put_BackgroundTransition, cp5_get_BackgroundSizing, cp5_put_BackgroundSizing };

DEFINE_XAML_IINSPECTABLE( cp_ov, IContentPresenterOverrides, struct xaml_content_presenter, &impl->fe.ui.obj )
static HRESULT WINAPI cp_ov_OnContentTemplateChanged( IContentPresenterOverrides *i, IDataTemplate *o, IDataTemplate *n ) { return S_OK; }
static HRESULT WINAPI cp_ov_OnContentTemplateSelectorChanged( IContentPresenterOverrides *i, IDataTemplateSelector *o, IDataTemplateSelector *n ) { return S_OK; }
static const IContentPresenterOverridesVtbl cp_ov_vtbl =
{ cp_ov_QueryInterface, cp_ov_AddRef, cp_ov_Release, cp_ov_GetIids, cp_ov_GetRuntimeClassName, cp_ov_GetTrustLevel, cp_ov_OnContentTemplateChanged, cp_ov_OnContentTemplateSelectorChanged };

static HRESULT cp_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_content_presenter *c = CONTAINING_RECORD( o, struct xaml_content_presenter, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IContentPresenter ))          { *out = &c->IContentPresenter_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenter2 ))         { *out = &c->IContentPresenter2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenter3 ))         { *out = &c->IContentPresenter3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenter4 ))         { *out = &c->IContentPresenter4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenter5 ))         { *out = &c->IContentPresenter5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenterOverrides )) { *out = &c->IContentPresenterOverrides_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void cp_destroy( struct xaml_object *o )
{
    struct xaml_content_presenter *c = CONTAINING_RECORD( o, struct xaml_content_presenter, fe.ui.obj );
    if (c->content) IInspectable_Release( c->content );
    if (c->content_template) IDataTemplate_Release( c->content_template );
    if (c->content_template_selector) IDataTemplateSelector_Release( c->content_template_selector );
    if (c->content_transitions) IVector_Transition_Release( c->content_transitions );
    if (c->font_family) IFontFamily_Release( c->font_family );
    if (c->foreground) IBrush_Release( c->foreground );
    if (c->background) IBrush_Release( c->background );
    if (c->border_brush) IBrush_Release( c->border_brush );
    if (c->background_transition) IBrushTransition_Release( c->background_transition );
}
static HRESULT cp_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_content_presenter *c = CONTAINING_RECORD( o, struct xaml_content_presenter, fe.ui.obj );
    if (!wcscmp( name, L"Content" )) { xaml_content_presenter_set_content_internal( c, val ); return S_OK; }
    if (!wcscmp( name, L"ContentTemplate" ))
    {
        IDataTemplate *dt = NULL;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDataTemplate, (void **)&dt )))
        {
            cp_put_ContentTemplate( &c->IContentPresenter_iface, dt );
            IDataTemplate_Release( dt );
            return S_OK;
        }
        if (!val) { cp_put_ContentTemplate( &c->IContentPresenter_iface, NULL ); return S_OK; }
    }
    if (!wcscmp( name, L"ContentTemplateSelector" ))
    {
        IDataTemplateSelector *sel = NULL;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDataTemplateSelector, (void **)&sel )))
        {
            cp_put_ContentTemplateSelector( &c->IContentPresenter_iface, sel );
            IDataTemplateSelector_Release( sel );
            return S_OK;
        }
        if (!val) { cp_put_ContentTemplateSelector( &c->IContentPresenter_iface, NULL ); return S_OK; }
    }
    if (!wcscmp( name, L"FontSize" )) { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { c->font_size = d; return S_OK; } }
    if (!wcscmp( name, L"FontFamily" ))
    {
        IFontFamily *ff = NULL;
        if (SUCCEEDED(xaml_unbox_font_family( val, &ff )))
        {
            xaml_replace_iface( (void **)&c->font_family, ff );
            if (ff) IFontFamily_Release( ff );
            xaml_uielement_invalidate_visual( &c->fe.ui );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"FontWeight" ))
    {
        FontWeight fw;
        if (SUCCEEDED(xaml_unbox_font_weight( val, &fw )))
        {
            c->font_weight = fw;
            xaml_uielement_invalidate_visual( &c->fe.ui );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"FontStyle" ))
    {
        FontStyle fs;
        if (SUCCEEDED(xaml_unbox_font_style( val, &fs )))
        {
            c->font_style = fs;
            xaml_uielement_invalidate_visual( &c->fe.ui );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"HorizontalContentAlignment" ))
    {
        INT32 i32;
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { c->horizontal_content_alignment = (HorizontalAlignment)i32; xaml_uielement_invalidate_arrange( &c->fe.ui ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Left" )) c->horizontal_content_alignment = HorizontalAlignment_Left;
            else if (b && !_wcsicmp( b, L"Center" )) c->horizontal_content_alignment = HorizontalAlignment_Center;
            else if (b && !_wcsicmp( b, L"Right" )) c->horizontal_content_alignment = HorizontalAlignment_Right;
            else c->horizontal_content_alignment = HorizontalAlignment_Stretch;
            WindowsDeleteString( s );
            xaml_uielement_invalidate_arrange( &c->fe.ui );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"VerticalContentAlignment" ))
    {
        INT32 i32;
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { c->vertical_content_alignment = (VerticalAlignment)i32; xaml_uielement_invalidate_arrange( &c->fe.ui ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Top" )) c->vertical_content_alignment = VerticalAlignment_Top;
            else if (b && !_wcsicmp( b, L"Center" )) c->vertical_content_alignment = VerticalAlignment_Center;
            else if (b && !_wcsicmp( b, L"Bottom" )) c->vertical_content_alignment = VerticalAlignment_Bottom;
            else c->vertical_content_alignment = VerticalAlignment_Stretch;
            WindowsDeleteString( s );
            xaml_uielement_invalidate_arrange( &c->fe.ui );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Padding" )) { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { c->padding = t; xaml_uielement_invalidate_measure( &c->fe.ui ); return S_OK; } }
    if (!wcscmp( name, L"BorderThickness" )) { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { c->border_thickness = t; xaml_uielement_invalidate_measure( &c->fe.ui ); return S_OK; } }
    if (!wcscmp( name, L"CornerRadius" )) { CornerRadius cr; if (SUCCEEDED(xaml_unbox_corner_radius( val, &cr ))) { c->corner_radius = cr; return S_OK; } }
    if (!wcscmp( name, L"Background" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&c->background, b ); if (b) IBrush_Release( b ); xaml_uielement_invalidate_visual( &c->fe.ui ); return S_OK; } }
    if (!wcscmp( name, L"Foreground" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&c->foreground, b ); if (b) IBrush_Release( b ); xaml_uielement_invalidate_visual( &c->fe.ui ); return S_OK; } }
    if (!wcscmp( name, L"BorderBrush" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&c->border_brush, b ); if (b) IBrush_Release( b ); xaml_uielement_invalidate_visual( &c->fe.ui ); return S_OK; } }
    return E_NOTIMPL;
}
static HRESULT cp_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_content_presenter *c = CONTAINING_RECORD( o, struct xaml_content_presenter, fe.ui.obj );
    if (!wcscmp( name, L"Content" )) return xaml_return_iface( c->content, (void **)val );
    if (!wcscmp( name, L"ContentTemplate" )) return xaml_return_iface( c->content_template, (void **)val );
    if (!wcscmp( name, L"ContentTemplateSelector" )) return xaml_return_iface( c->content_template_selector, (void **)val );
    if (!wcscmp( name, L"Padding" )) return xaml_box_thickness( c->padding, val );
    if (!wcscmp( name, L"Background" )) return xaml_return_iface( c->background, (void **)val );
    if (!wcscmp( name, L"Foreground" )) return xaml_return_iface( c->foreground, (void **)val );
    return E_NOTIMPL;
}
static HRESULT cp_add_child( struct xaml_object *o, IInspectable *child )
{
    xaml_content_presenter_set_content_internal( CONTAINING_RECORD( o, struct xaml_content_presenter, fe.ui.obj ), child );
    return S_OK;
}
const struct xaml_vtable_hooks xaml_content_presenter_hooks =
{ &xaml_frameworkelement_hooks, cp_qi, cp_destroy, cp_measure, cp_arrange, NULL, NULL, NULL, NULL, cp_set_prop, cp_get_prop, cp_add_child, NULL };

void xaml_content_presenter_init( struct xaml_content_presenter *cp, enum xaml_class_id class_id,
                                  const WCHAR *runtime_class_name,
                                  const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_frameworkelement_init( &cp->fe, class_id, runtime_class_name,
                                hooks ? hooks : &xaml_content_presenter_hooks, outer );
    cp->IContentPresenter_iface.lpVtbl = &cp_vtbl;
    cp->IContentPresenter2_iface.lpVtbl = &cp2_vtbl;
    cp->IContentPresenter3_iface.lpVtbl = &cp3_vtbl;
    cp->IContentPresenter4_iface.lpVtbl = &cp4_vtbl;
    cp->IContentPresenter5_iface.lpVtbl = &cp5_vtbl;
    cp->IContentPresenterOverrides_iface.lpVtbl = &cp_ov_vtbl;
    cp->font_size = 14.0;
    cp->font_weight.Weight = 400;
    cp->text_wrapping = TextWrapping_NoWrap;
    cp->is_text_scale_factor_enabled = TRUE;
    cp->horizontal_content_alignment = HorizontalAlignment_Stretch;
    cp->vertical_content_alignment = VerticalAlignment_Stretch;
}

struct cp_factory
{
    IActivationFactory IActivationFactory_iface;
    IContentPresenterFactory IContentPresenterFactory_iface;
    IContentPresenterStatics IContentPresenterStatics_iface;
    IContentPresenterStatics2 IContentPresenterStatics2_iface;
    IContentPresenterStatics3 IContentPresenterStatics3_iface;
    IContentPresenterStatics4 IContentPresenterStatics4_iface;
    IContentPresenterStatics5 IContentPresenterStatics5_iface;
};
static inline struct cp_factory *cpf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI cpf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct cp_factory *f = cpf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenterFactory ))  { *o = &f->IContentPresenterFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenterStatics ))  { *o = &f->IContentPresenterStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenterStatics2 )) { *o = &f->IContentPresenterStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenterStatics3 )) { *o = &f->IContentPresenterStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenterStatics4 )) { *o = &f->IContentPresenterStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentPresenterStatics5 )) { *o = &f->IContentPresenterStatics5_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT cp_create( IInspectable *outer, IInspectable **inner, IContentPresenter **out )
{
    struct xaml_content_presenter *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    xaml_content_presenter_init( c, XAML_CLASS_CONTENT_PRESENTER, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, &xaml_content_presenter_hooks, outer );
    if (inner) { *inner = &c->fe.ui.obj.inner_inspectable; *out = &c->IContentPresenter_iface; IInspectable_AddRef( c->fe.ui.obj.outer ); }
    else *out = &c->IContentPresenter_iface;
    return S_OK;
}
static HRESULT WINAPI cpf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return cp_create( NULL, NULL, (IContentPresenter **)o ); }
static const IActivationFactoryVtbl cpf_vtbl =
{ cpf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, cpf_ActivateInstance };
DEFINE_IINSPECTABLE( cpf_cf, IContentPresenterFactory, struct cp_factory, IActivationFactory_iface )
static HRESULT WINAPI cpf_CreateInstance( IContentPresenterFactory *i, IInspectable *outer, IInspectable **inner, IContentPresenter **out ) { return cp_create( outer, inner, out ); }
static const IContentPresenterFactoryVtbl cpf_cf_vtbl =
{ cpf_cf_QueryInterface, cpf_cf_AddRef, cpf_cf_Release, cpf_cf_GetIids, cpf_cf_GetRuntimeClassName, cpf_cf_GetTrustLevel, cpf_CreateInstance };

DEFINE_IINSPECTABLE( cpf_st, IContentPresenterStatics, struct cp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, Content, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, ContentTemplate, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, ContentTemplateSelector, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, ContentTransitions, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, FontSize, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, FontFamily, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, FontWeight, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, FontStyle, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, FontStretch, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, CharacterSpacing, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st, IContentPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, Foreground, FALSE )
static const IContentPresenterStaticsVtbl cpf_st_vtbl =
{
    cpf_st_QueryInterface, cpf_st_AddRef, cpf_st_Release, cpf_st_GetIids, cpf_st_GetRuntimeClassName, cpf_st_GetTrustLevel,
    cpf_st_get_ContentProperty, cpf_st_get_ContentTemplateProperty, cpf_st_get_ContentTemplateSelectorProperty,
    cpf_st_get_ContentTransitionsProperty, cpf_st_get_FontSizeProperty, cpf_st_get_FontFamilyProperty,
    cpf_st_get_FontWeightProperty, cpf_st_get_FontStyleProperty, cpf_st_get_FontStretchProperty,
    cpf_st_get_CharacterSpacingProperty, cpf_st_get_ForegroundProperty,
};

DEFINE_IINSPECTABLE( cpf_st2, IContentPresenterStatics2, struct cp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cpf_st2, IContentPresenterStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, OpticalMarginAlignment, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st2, IContentPresenterStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, TextLineBounds, FALSE )
static const IContentPresenterStatics2Vtbl cpf_st2_vtbl =
{ cpf_st2_QueryInterface, cpf_st2_AddRef, cpf_st2_Release, cpf_st2_GetIids, cpf_st2_GetRuntimeClassName, cpf_st2_GetTrustLevel, cpf_st2_get_OpticalMarginAlignmentProperty, cpf_st2_get_TextLineBoundsProperty };

DEFINE_IINSPECTABLE( cpf_st3, IContentPresenterStatics3, struct cp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cpf_st3, IContentPresenterStatics3, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, IsTextScaleFactorEnabled, FALSE )
static const IContentPresenterStatics3Vtbl cpf_st3_vtbl =
{ cpf_st3_QueryInterface, cpf_st3_AddRef, cpf_st3_Release, cpf_st3_GetIids, cpf_st3_GetRuntimeClassName, cpf_st3_GetTrustLevel, cpf_st3_get_IsTextScaleFactorEnabledProperty };

DEFINE_IINSPECTABLE( cpf_st4, IContentPresenterStatics4, struct cp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, TextWrapping, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, MaxLines, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, LineStackingStrategy, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, LineHeight, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, BorderBrush, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, BorderThickness, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, CornerRadius, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, Padding, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, Background, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, HorizontalContentAlignment, FALSE )
XAML_DEFINE_DP_GETTER( cpf_st4, IContentPresenterStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, VerticalContentAlignment, FALSE )
static const IContentPresenterStatics4Vtbl cpf_st4_vtbl =
{
    cpf_st4_QueryInterface, cpf_st4_AddRef, cpf_st4_Release, cpf_st4_GetIids, cpf_st4_GetRuntimeClassName, cpf_st4_GetTrustLevel,
    cpf_st4_get_TextWrappingProperty, cpf_st4_get_MaxLinesProperty, cpf_st4_get_LineStackingStrategyProperty,
    cpf_st4_get_LineHeightProperty, cpf_st4_get_BorderBrushProperty, cpf_st4_get_BorderThicknessProperty,
    cpf_st4_get_CornerRadiusProperty, cpf_st4_get_PaddingProperty, cpf_st4_get_BackgroundProperty,
    cpf_st4_get_HorizontalContentAlignmentProperty, cpf_st4_get_VerticalContentAlignmentProperty,
};

DEFINE_IINSPECTABLE( cpf_st5, IContentPresenterStatics5, struct cp_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cpf_st5, IContentPresenterStatics5, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter, BackgroundSizing, FALSE )
static const IContentPresenterStatics5Vtbl cpf_st5_vtbl =
{ cpf_st5_QueryInterface, cpf_st5_AddRef, cpf_st5_Release, cpf_st5_GetIids, cpf_st5_GetRuntimeClassName, cpf_st5_GetTrustLevel, cpf_st5_get_BackgroundSizingProperty };

static struct cp_factory cpf_inst = { { &cpf_vtbl }, { &cpf_cf_vtbl }, { &cpf_st_vtbl }, { &cpf_st2_vtbl }, { &cpf_st3_vtbl }, { &cpf_st4_vtbl }, { &cpf_st5_vtbl } };

/* ScrollContentPresenter */
struct xaml_scroll_cp
{
    struct xaml_content_presenter cp;
    IScrollContentPresenter IScrollContentPresenter_iface;
    boolean can_content_scroll;
};
DEFINE_XAML_IINSPECTABLE( scp, IScrollContentPresenter, struct xaml_scroll_cp, &impl->cp.fe.ui.obj )
XAML_DEFINE_VAL_PROP( scp, IScrollContentPresenter, struct xaml_scroll_cp, CanContentScroll, can_content_scroll, boolean )
static const IScrollContentPresenterVtbl scp_vtbl =
{ scp_QueryInterface, scp_AddRef, scp_Release, scp_GetIids, scp_GetRuntimeClassName, scp_GetTrustLevel, scp_get_CanContentScroll, scp_put_CanContentScroll };
static HRESULT scp_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_scroll_cp *s = CONTAINING_RECORD( o, struct xaml_scroll_cp, cp.fe.ui.obj ); if (IsEqualGUID( r, &IID_IScrollContentPresenter )) { *out = &s->IScrollContentPresenter_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks scp_hooks =
{ &xaml_content_presenter_hooks, scp_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
static HRESULT WINAPI scpf_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI scpf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_scroll_cp *s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_content_presenter_init( &s->cp, XAML_CLASS_SCROLL_CONTENT_PRESENTER, RuntimeClass_Windows_UI_Xaml_Controls_ScrollContentPresenter, &scp_hooks, NULL );
    s->IScrollContentPresenter_iface.lpVtbl = &scp_vtbl;
    *o = (IInspectable *)&s->IScrollContentPresenter_iface;
    return S_OK;
}
static const IActivationFactoryVtbl scpf_vtbl =
{ scpf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, scpf_ActivateInstance };
static IActivationFactory scpf_inst = { &scpf_vtbl };

/* ============================================================================
 * ItemsPresenter
 * ============================================================================ */
struct xaml_items_presenter
{
    struct xaml_frameworkelement fe;
    IItemsPresenter IItemsPresenter_iface;
    IItemsPresenter2 IItemsPresenter2_iface;
    IInspectable *header;
    IDataTemplate *header_template;
    IVector_Transition *header_transitions;
    Thickness padding;
    IInspectable *footer;
    IDataTemplate *footer_template;
    IVector_Transition *footer_transitions;
};
DEFINE_XAML_IINSPECTABLE( ipres, IItemsPresenter, struct xaml_items_presenter, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( ipres, IItemsPresenter, struct xaml_items_presenter, Header, header, IInspectable )
XAML_DEFINE_IFACE_PROP( ipres, IItemsPresenter, struct xaml_items_presenter, HeaderTemplate, header_template, IDataTemplate )
XAML_DEFINE_IFACE_PROP( ipres, IItemsPresenter, struct xaml_items_presenter, HeaderTransitions, header_transitions, IVector_Transition )
XAML_DEFINE_VAL_PROP( ipres, IItemsPresenter, struct xaml_items_presenter, Padding, padding, Thickness )
static const IItemsPresenterVtbl ipres_vtbl =
{
    ipres_QueryInterface, ipres_AddRef, ipres_Release, ipres_GetIids, ipres_GetRuntimeClassName, ipres_GetTrustLevel,
    ipres_get_Header, ipres_put_Header, ipres_get_HeaderTemplate, ipres_put_HeaderTemplate,
    ipres_get_HeaderTransitions, ipres_put_HeaderTransitions, ipres_get_Padding, ipres_put_Padding,
};
DEFINE_XAML_IINSPECTABLE( ipres2, IItemsPresenter2, struct xaml_items_presenter, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( ipres2, IItemsPresenter2, struct xaml_items_presenter, Footer, footer, IInspectable )
XAML_DEFINE_IFACE_PROP( ipres2, IItemsPresenter2, struct xaml_items_presenter, FooterTemplate, footer_template, IDataTemplate )
XAML_DEFINE_IFACE_PROP( ipres2, IItemsPresenter2, struct xaml_items_presenter, FooterTransitions, footer_transitions, IVector_Transition )
static const IItemsPresenter2Vtbl ipres2_vtbl =
{
    ipres2_QueryInterface, ipres2_AddRef, ipres2_Release, ipres2_GetIids, ipres2_GetRuntimeClassName, ipres2_GetTrustLevel,
    ipres2_get_Footer, ipres2_put_Footer, ipres2_get_FooterTemplate, ipres2_put_FooterTemplate,
    ipres2_get_FooterTransitions, ipres2_put_FooterTransitions,
};
static HRESULT ipres_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_items_presenter *p = CONTAINING_RECORD( o, struct xaml_items_presenter, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IItemsPresenter ))  { *out = &p->IItemsPresenter_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IItemsPresenter2 )) { *out = &p->IItemsPresenter2_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void ipres_destroy( struct xaml_object *o )
{
    struct xaml_items_presenter *p = CONTAINING_RECORD( o, struct xaml_items_presenter, fe.ui.obj );
    if (p->header) IInspectable_Release( p->header );
    if (p->header_template) IDataTemplate_Release( p->header_template );
    if (p->header_transitions) IVector_Transition_Release( p->header_transitions );
    if (p->footer) IInspectable_Release( p->footer );
    if (p->footer_template) IDataTemplate_Release( p->footer_template );
    if (p->footer_transitions) IVector_Transition_Release( p->footer_transitions );
}
static const struct xaml_vtable_hooks ipres_hooks =
{ &xaml_frameworkelement_hooks, ipres_qi, ipres_destroy, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

struct ipres_factory { IActivationFactory IActivationFactory_iface; IItemsPresenterStatics IItemsPresenterStatics_iface; IItemsPresenterStatics2 IItemsPresenterStatics2_iface; };
static inline struct ipres_factory *ipresf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ipres_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ipresf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ipres_factory *f = ipresf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IItemsPresenterStatics ))  { *o = &f->IItemsPresenterStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IItemsPresenterStatics2 )) { *o = &f->IItemsPresenterStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI ipresf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_items_presenter *p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( &p->fe, XAML_CLASS_ITEMS_PRESENTER, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, &ipres_hooks, NULL );
    p->IItemsPresenter_iface.lpVtbl = &ipres_vtbl;
    p->IItemsPresenter2_iface.lpVtbl = &ipres2_vtbl;
    *o = (IInspectable *)&p->IItemsPresenter_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ipresf_vtbl =
{ ipresf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ipresf_ActivateInstance };
DEFINE_IINSPECTABLE( ipresf_st, IItemsPresenterStatics, struct ipres_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ipresf_st, IItemsPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, Header, FALSE )
XAML_DEFINE_DP_GETTER( ipresf_st, IItemsPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, HeaderTemplate, FALSE )
XAML_DEFINE_DP_GETTER( ipresf_st, IItemsPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, HeaderTransitions, FALSE )
XAML_DEFINE_DP_GETTER( ipresf_st, IItemsPresenterStatics, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, Padding, FALSE )
static const IItemsPresenterStaticsVtbl ipresf_st_vtbl =
{ ipresf_st_QueryInterface, ipresf_st_AddRef, ipresf_st_Release, ipresf_st_GetIids, ipresf_st_GetRuntimeClassName, ipresf_st_GetTrustLevel, ipresf_st_get_HeaderProperty, ipresf_st_get_HeaderTemplateProperty, ipresf_st_get_HeaderTransitionsProperty, ipresf_st_get_PaddingProperty };
DEFINE_IINSPECTABLE( ipresf_st2, IItemsPresenterStatics2, struct ipres_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ipresf_st2, IItemsPresenterStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, Footer, FALSE )
XAML_DEFINE_DP_GETTER( ipresf_st2, IItemsPresenterStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, FooterTemplate, FALSE )
XAML_DEFINE_DP_GETTER( ipresf_st2, IItemsPresenterStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter, FooterTransitions, FALSE )
static const IItemsPresenterStatics2Vtbl ipresf_st2_vtbl =
{ ipresf_st2_QueryInterface, ipresf_st2_AddRef, ipresf_st2_Release, ipresf_st2_GetIids, ipresf_st2_GetRuntimeClassName, ipresf_st2_GetTrustLevel, ipresf_st2_get_FooterProperty, ipresf_st2_get_FooterTemplateProperty, ipresf_st2_get_FooterTransitionsProperty };
static struct ipres_factory ipresf_inst = { { &ipresf_vtbl }, { &ipresf_st_vtbl }, { &ipresf_st2_vtbl } };

/* ============================================================================
 * ScrollViewer (Inherits ContentControl)
 * ============================================================================ */
struct sv_view_changed_args
{
    IScrollViewerViewChangedEventArgs IScrollViewerViewChangedEventArgs_iface;
    LONG ref;
    boolean is_intermediate;
};
static inline struct sv_view_changed_args *svca_from( IScrollViewerViewChangedEventArgs *i )
{ return CONTAINING_RECORD( i, struct sv_view_changed_args, IScrollViewerViewChangedEventArgs_iface ); }
static const GUID IID_IScrollViewerViewChangedEventArgs_winmd =
    { 0x4dd04f7e, 0x7a11, 0x4b2e, { 0x99, 0x33, 0x57, 0x7d, 0xf3, 0x92, 0x52, 0xb6 } };

static HRESULT WINAPI svca_QI( IScrollViewerViewChangedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IScrollViewerViewChangedEventArgs ) ||
        IsEqualGUID( r, &IID_IScrollViewerViewChangedEventArgs_winmd ))
    { *o = i; InterlockedIncrement( &svca_from( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI svca_AddRef( IScrollViewerViewChangedEventArgs *i ) { return InterlockedIncrement( &svca_from( i )->ref ); }
static ULONG WINAPI svca_Release( IScrollViewerViewChangedEventArgs *i )
{ struct sv_view_changed_args *a = svca_from( i ); ULONG ref = InterlockedDecrement( &a->ref ); if (!ref) free( a ); return ref; }
static HRESULT WINAPI svca_GetIids( IScrollViewerViewChangedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI svca_GetRuntimeClassName( IScrollViewerViewChangedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewerViewChangedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewerViewChangedEventArgs ), n ); }
static HRESULT WINAPI svca_GetTrustLevel( IScrollViewerViewChangedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI svca_get_IsIntermediate( IScrollViewerViewChangedEventArgs *i, boolean *v ) { *v = svca_from( i )->is_intermediate; return S_OK; }
static const IScrollViewerViewChangedEventArgsVtbl svca_vtbl =
{ svca_QI, svca_AddRef, svca_Release, svca_GetIids, svca_GetRuntimeClassName, svca_GetTrustLevel, svca_get_IsIntermediate };

struct xaml_scroll_viewer
{
    struct xaml_content_control cc;
    IScrollViewer IScrollViewer_iface;
    IScrollViewer2 IScrollViewer2_iface;
    IScrollViewer3 IScrollViewer3_iface;
    IScrollViewer4 IScrollViewer4_iface;
    IScrollAnchorProvider IScrollAnchorProvider_iface;

    ScrollBarVisibility h_sb_vis;
    ScrollBarVisibility v_sb_vis;
    boolean h_rail;
    boolean v_rail;
    boolean h_chain;
    boolean v_chain;
    boolean z_chain;
    boolean scroll_inertia;
    boolean zoom_inertia;
    ScrollMode h_scroll_mode;
    ScrollMode v_scroll_mode;
    ZoomMode zoom_mode;
    SnapPointsAlignment h_snap_align;
    SnapPointsAlignment v_snap_align;
    SnapPointsType h_snap_type;
    SnapPointsType v_snap_type;
    SnapPointsType z_snap_type;
    DOUBLE h_offset;
    DOUBLE v_offset;
    DOUBLE viewport_w;
    DOUBLE viewport_h;
    DOUBLE extent_w;
    DOUBLE extent_h;
    FLOAT min_zoom;
    FLOAT max_zoom;
    FLOAT zoom_factor;
    boolean deferred_scrolling;
    boolean bring_into_view;
    IUIElement *top_left_header;
    IUIElement *left_header;
    IUIElement *top_header;
    boolean reduce_viewport_occlusions;
    DOUBLE h_anchor_ratio;
    DOUBLE v_anchor_ratio;
    boolean can_render_outside_bounds;
    struct xaml_event_list ev_view_changed;
    struct xaml_event_list ev_view_changing;
    struct xaml_event_list ev_dm_started;
    struct xaml_event_list ev_dm_completed;
    struct xaml_event_list ev_anchor_requested;
    IUIElement **anchor_candidates;
    UINT32 anchor_count;
    UINT32 anchor_cap;
    IUIElement *current_anchor;
};

static void sv_fire_view_changed( struct xaml_scroll_viewer *sv, boolean is_intermediate )
{
    struct sv_view_changed_args *a = calloc( 1, sizeof(*a) );
    if (!a) return;
    a->IScrollViewerViewChangedEventArgs_iface.lpVtbl = &svca_vtbl;
    a->ref = 1;
    a->is_intermediate = is_intermediate;
    xaml_ctrl_fire_event_handler( &sv->ev_view_changed, sv->cc.ctrl.fe.ui.obj.outer, (IInspectable *)&a->IScrollViewerViewChangedEventArgs_iface );
    IScrollViewerViewChangedEventArgs_Release( &a->IScrollViewerViewChangedEventArgs_iface );
}

static HRESULT sv_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_scroll_viewer *sv = CONTAINING_RECORD( elem, struct xaml_scroll_viewer, cc.ctrl.fe.ui );
    Size ch_avail = avail;
    if (sv->h_sb_vis != ScrollBarVisibility_Disabled && sv->h_scroll_mode != ScrollMode_Disabled)
        ch_avail.Width = INFINITY;
    if (sv->v_sb_vis != ScrollBarVisibility_Disabled && sv->v_scroll_mode != ScrollMode_Disabled)
        ch_avail.Height = INFINITY;
    if (sv->cc.content_ui)
    {
        IUIElement_Measure( &sv->cc.content_ui->IUIElement_iface, ch_avail );
        sv->extent_w = sv->cc.content_ui->desired_size.Width;
        sv->extent_h = sv->cc.content_ui->desired_size.Height;
    }
    else if (sv->cc.ctrl.template_root)
    {
        IUIElement_Measure( &sv->cc.ctrl.template_root->IUIElement_iface, ch_avail );
        sv->extent_w = sv->cc.ctrl.template_root->desired_size.Width;
        sv->extent_h = sv->cc.ctrl.template_root->desired_size.Height;
    }
    else
    {
        sv->extent_w = 0.0;
        sv->extent_h = 0.0;
    }
    desired->Width = isfinite( avail.Width ) ? (FLOAT)fmin( (DOUBLE)avail.Width, sv->extent_w ) : (FLOAT)sv->extent_w;
    desired->Height = isfinite( avail.Height ) ? (FLOAT)fmin( (DOUBLE)avail.Height, sv->extent_h ) : (FLOAT)sv->extent_h;
    return S_OK;
}

static HRESULT sv_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_scroll_viewer *sv = CONTAINING_RECORD( elem, struct xaml_scroll_viewer, cc.ctrl.fe.ui );
    sv->viewport_w = final_rc.Width;
    sv->viewport_h = final_rc.Height;
    if (sv->cc.content_ui)
    {
        Rect rc = { 0.0f, 0.0f,
                    (FLOAT)fmax( sv->viewport_w, sv->extent_w ),
                    (FLOAT)fmax( sv->viewport_h, sv->extent_h ) };
        IUIElement_Arrange( &sv->cc.content_ui->IUIElement_iface, rc );
    }
    else if (sv->cc.ctrl.template_root)
    {
        Rect rc = { 0.0f, 0.0f, final_rc.Width, final_rc.Height };
        IUIElement_Arrange( &sv->cc.ctrl.template_root->IUIElement_iface, rc );
    }
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( sv, IScrollViewer, struct xaml_scroll_viewer, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, HorizontalScrollBarVisibility, h_sb_vis, ScrollBarVisibility )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, VerticalScrollBarVisibility, v_sb_vis, ScrollBarVisibility )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsHorizontalRailEnabled, h_rail, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsVerticalRailEnabled, v_rail, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsHorizontalScrollChainingEnabled, h_chain, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsVerticalScrollChainingEnabled, v_chain, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsZoomChainingEnabled, z_chain, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsScrollInertiaEnabled, scroll_inertia, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsZoomInertiaEnabled, zoom_inertia, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, HorizontalScrollMode, h_scroll_mode, ScrollMode )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, VerticalScrollMode, v_scroll_mode, ScrollMode )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, ZoomMode, zoom_mode, ZoomMode )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, HorizontalSnapPointsAlignment, h_snap_align, SnapPointsAlignment )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, VerticalSnapPointsAlignment, v_snap_align, SnapPointsAlignment )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, HorizontalSnapPointsType, h_snap_type, SnapPointsType )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, VerticalSnapPointsType, v_snap_type, SnapPointsType )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, ZoomSnapPointsType, z_snap_type, SnapPointsType )
static HRESULT WINAPI sv_get_HorizontalOffset( IScrollViewer *i, DOUBLE *v ) { *v = impl_from_IScrollViewer( i )->h_offset; return S_OK; }
static HRESULT WINAPI sv_get_ViewportWidth( IScrollViewer *i, DOUBLE *v ) { *v = impl_from_IScrollViewer( i )->viewport_w; return S_OK; }
static HRESULT WINAPI sv_get_ScrollableWidth( IScrollViewer *i, DOUBLE *v )
{ struct xaml_scroll_viewer *s = impl_from_IScrollViewer( i ); *v = fmax( 0.0, s->extent_w - s->viewport_w ); return S_OK; }
static HRESULT WINAPI sv_get_ComputedHorizontalScrollBarVisibility( IScrollViewer *i, Visibility *v )
{ struct xaml_scroll_viewer *s = impl_from_IScrollViewer( i ); *v = (s->extent_w > s->viewport_w && s->h_sb_vis != ScrollBarVisibility_Disabled && s->h_sb_vis != ScrollBarVisibility_Hidden) ? Visibility_Visible : Visibility_Collapsed; return S_OK; }
static HRESULT WINAPI sv_get_ExtentWidth( IScrollViewer *i, DOUBLE *v ) { *v = impl_from_IScrollViewer( i )->extent_w; return S_OK; }
static HRESULT WINAPI sv_get_VerticalOffset( IScrollViewer *i, DOUBLE *v ) { *v = impl_from_IScrollViewer( i )->v_offset; return S_OK; }
static HRESULT WINAPI sv_get_ViewportHeight( IScrollViewer *i, DOUBLE *v ) { *v = impl_from_IScrollViewer( i )->viewport_h; return S_OK; }
static HRESULT WINAPI sv_get_ScrollableHeight( IScrollViewer *i, DOUBLE *v )
{ struct xaml_scroll_viewer *s = impl_from_IScrollViewer( i ); *v = fmax( 0.0, s->extent_h - s->viewport_h ); return S_OK; }
static HRESULT WINAPI sv_get_ComputedVerticalScrollBarVisibility( IScrollViewer *i, Visibility *v )
{ struct xaml_scroll_viewer *s = impl_from_IScrollViewer( i ); *v = (s->extent_h > s->viewport_h && s->v_sb_vis != ScrollBarVisibility_Disabled && s->v_sb_vis != ScrollBarVisibility_Hidden) ? Visibility_Visible : Visibility_Collapsed; return S_OK; }
static HRESULT WINAPI sv_get_ExtentHeight( IScrollViewer *i, DOUBLE *v ) { *v = impl_from_IScrollViewer( i )->extent_h; return S_OK; }
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, MinZoomFactor, min_zoom, FLOAT )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, MaxZoomFactor, max_zoom, FLOAT )
static HRESULT WINAPI sv_get_ZoomFactor( IScrollViewer *i, FLOAT *v ) { *v = impl_from_IScrollViewer( i )->zoom_factor; return S_OK; }
static HRESULT WINAPI sv_get_ZoomSnapPoints( IScrollViewer *i, __FIVector_1_FLOAT **v ) { *v = NULL; return S_OK; }
XAML_DEFINE_EVENT_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, ViewChanged, ev_view_changed, __FIEventHandler_1_Windows__CUI__CXaml__CControls__CScrollViewerViewChangedEventArgs )
static void sv_on_scroll_offset_changed( struct xaml_scroll_viewer *s )
{
    struct xaml_window *w = xaml_get_current_window();
    xaml_uielement_invalidate_visual( &s->cc.ctrl.fe.ui );
    sv_fire_view_changed( s, FALSE );
    if (w && w->activated && w->content)
    {
        struct xaml_uielement *root_u = xaml_uielement_from_inspectable( (IInspectable *)w->content );
        if (root_u)
        {
            Rect vp = { 0.0f, 0.0f, w->bounds.Width, w->bounds.Height };
            xaml_frameworkelement_notify_effective_viewport_tree( root_u, 0.0f, 0.0f, vp );
        }
    }
}
static HRESULT WINAPI sv_ScrollToHorizontalOffset( IScrollViewer *i, DOUBLE offset )
{
    struct xaml_scroll_viewer *s = impl_from_IScrollViewer( i );
    DOUBLE next = clamp_dbl( offset, 0.0, fmax( 0.0, s->extent_w - s->viewport_w ) );
    if (fabs( next - s->h_offset ) < 1e-6) return S_OK;
    s->h_offset = next;
    sv_on_scroll_offset_changed( s );
    return S_OK;
}
static HRESULT WINAPI sv_ScrollToVerticalOffset( IScrollViewer *i, DOUBLE offset )
{
    struct xaml_scroll_viewer *s = impl_from_IScrollViewer( i );
    DOUBLE next = clamp_dbl( offset, 0.0, fmax( 0.0, s->extent_h - s->viewport_h ) );
    if (fabs( next - s->v_offset ) < 1e-6) return S_OK;
    s->v_offset = next;
    sv_on_scroll_offset_changed( s );
    return S_OK;
}
static HRESULT WINAPI sv_ZoomToFactor( IScrollViewer *i, FLOAT factor )
{
    struct xaml_scroll_viewer *s = impl_from_IScrollViewer( i );
    s->zoom_factor = (FLOAT)clamp_dbl( factor, s->min_zoom, s->max_zoom );
    sv_fire_view_changed( s, FALSE );
    return S_OK;
}
static HRESULT WINAPI sv_InvalidateScrollInfo( IScrollViewer *i )
{ xaml_uielement_invalidate_measure( &impl_from_IScrollViewer( i )->cc.ctrl.fe.ui ); return S_OK; }
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, IsDeferredScrollingEnabled, deferred_scrolling, boolean )
XAML_DEFINE_VAL_PROP( sv, IScrollViewer, struct xaml_scroll_viewer, BringIntoViewOnFocusChange, bring_into_view, boolean )
static const IScrollViewerVtbl sv_vtbl =
{
    sv_QueryInterface, sv_AddRef, sv_Release, sv_GetIids, sv_GetRuntimeClassName, sv_GetTrustLevel,
    sv_get_HorizontalScrollBarVisibility, sv_put_HorizontalScrollBarVisibility,
    sv_get_VerticalScrollBarVisibility, sv_put_VerticalScrollBarVisibility,
    sv_get_IsHorizontalRailEnabled, sv_put_IsHorizontalRailEnabled,
    sv_get_IsVerticalRailEnabled, sv_put_IsVerticalRailEnabled,
    sv_get_IsHorizontalScrollChainingEnabled, sv_put_IsHorizontalScrollChainingEnabled,
    sv_get_IsVerticalScrollChainingEnabled, sv_put_IsVerticalScrollChainingEnabled,
    sv_get_IsZoomChainingEnabled, sv_put_IsZoomChainingEnabled,
    sv_get_IsScrollInertiaEnabled, sv_put_IsScrollInertiaEnabled,
    sv_get_IsZoomInertiaEnabled, sv_put_IsZoomInertiaEnabled,
    sv_get_HorizontalScrollMode, sv_put_HorizontalScrollMode,
    sv_get_VerticalScrollMode, sv_put_VerticalScrollMode,
    sv_get_ZoomMode, sv_put_ZoomMode,
    sv_get_HorizontalSnapPointsAlignment, sv_put_HorizontalSnapPointsAlignment,
    sv_get_VerticalSnapPointsAlignment, sv_put_VerticalSnapPointsAlignment,
    sv_get_HorizontalSnapPointsType, sv_put_HorizontalSnapPointsType,
    sv_get_VerticalSnapPointsType, sv_put_VerticalSnapPointsType,
    sv_get_ZoomSnapPointsType, sv_put_ZoomSnapPointsType,
    sv_get_HorizontalOffset, sv_get_ViewportWidth, sv_get_ScrollableWidth,
    sv_get_ComputedHorizontalScrollBarVisibility, sv_get_ExtentWidth,
    sv_get_VerticalOffset, sv_get_ViewportHeight, sv_get_ScrollableHeight,
    sv_get_ComputedVerticalScrollBarVisibility, sv_get_ExtentHeight,
    sv_get_MinZoomFactor, sv_put_MinZoomFactor, sv_get_MaxZoomFactor, sv_put_MaxZoomFactor,
    sv_get_ZoomFactor, sv_get_ZoomSnapPoints,
    sv_add_ViewChanged, sv_remove_ViewChanged,
    sv_ScrollToHorizontalOffset, sv_ScrollToVerticalOffset, sv_ZoomToFactor, sv_InvalidateScrollInfo,
    sv_get_IsDeferredScrollingEnabled, sv_put_IsDeferredScrollingEnabled,
    sv_get_BringIntoViewOnFocusChange, sv_put_BringIntoViewOnFocusChange,
};

DEFINE_XAML_IINSPECTABLE( sv2, IScrollViewer2, struct xaml_scroll_viewer, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( sv2, IScrollViewer2, struct xaml_scroll_viewer, TopLeftHeader, top_left_header, IUIElement )
XAML_DEFINE_IFACE_PROP( sv2, IScrollViewer2, struct xaml_scroll_viewer, LeftHeader, left_header, IUIElement )
XAML_DEFINE_IFACE_PROP( sv2, IScrollViewer2, struct xaml_scroll_viewer, TopHeader, top_header, IUIElement )
XAML_DEFINE_EVENT_PROP( sv2, IScrollViewer2, struct xaml_scroll_viewer, ViewChanging, ev_view_changing, __FIEventHandler_1_Windows__CUI__CXaml__CControls__CScrollViewerViewChangingEventArgs )
static HRESULT WINAPI sv2_ChangeViewWithOptionalAnimation( IScrollViewer2 *i, IReference_DOUBLE *hoff, IReference_DOUBLE *voff, IReference_FLOAT *zoom, boolean disable_anim, boolean *retval )
{
    struct xaml_scroll_viewer *s = impl_from_IScrollViewer2( i );
    DOUBLE val_d;
    FLOAT val_f;
    BOOL changed = FALSE;
    if (hoff && SUCCEEDED(IReference_DOUBLE_get_Value( hoff, &val_d )))
    {
        DOUBLE next = clamp_dbl( val_d, 0.0, fmax( 0.0, s->extent_w - s->viewport_w ) );
        if (fabs( next - s->h_offset ) >= 1e-6) { s->h_offset = next; changed = TRUE; }
    }
    if (voff && SUCCEEDED(IReference_DOUBLE_get_Value( voff, &val_d )))
    {
        DOUBLE next = clamp_dbl( val_d, 0.0, fmax( 0.0, s->extent_h - s->viewport_h ) );
        if (fabs( next - s->v_offset ) >= 1e-6) { s->v_offset = next; changed = TRUE; }
    }
    if (zoom && SUCCEEDED(IReference_FLOAT_get_Value( zoom, &val_f )))
    {
        FLOAT next = (FLOAT)clamp_dbl( val_f, s->min_zoom, s->max_zoom );
        if (fabsf( next - s->zoom_factor ) >= 1e-6f) { s->zoom_factor = next; changed = TRUE; }
    }
    if (changed)
        sv_on_scroll_offset_changed( s );
    else
        sv_fire_view_changed( s, FALSE );
    if (retval) *retval = TRUE;
    return S_OK;
}
static HRESULT WINAPI sv2_ChangeView( IScrollViewer2 *i, IReference_DOUBLE *hoff, IReference_DOUBLE *voff, IReference_FLOAT *zoom, boolean *retval )
{ return sv2_ChangeViewWithOptionalAnimation( i, hoff, voff, zoom, FALSE, retval ); }
static const IScrollViewer2Vtbl sv2_vtbl =
{
    sv2_QueryInterface, sv2_AddRef, sv2_Release, sv2_GetIids, sv2_GetRuntimeClassName, sv2_GetTrustLevel,
    sv2_get_TopLeftHeader, sv2_put_TopLeftHeader, sv2_get_LeftHeader, sv2_put_LeftHeader,
    sv2_get_TopHeader, sv2_put_TopHeader, sv2_add_ViewChanging, sv2_remove_ViewChanging,
    sv2_ChangeView, sv2_ChangeViewWithOptionalAnimation,
};

DEFINE_XAML_IINSPECTABLE( sv3, IScrollViewer3, struct xaml_scroll_viewer, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_EVENT_PROP( sv3, IScrollViewer3, struct xaml_scroll_viewer, DirectManipulationStarted, ev_dm_started, __FIEventHandler_1_IInspectable )
XAML_DEFINE_EVENT_PROP( sv3, IScrollViewer3, struct xaml_scroll_viewer, DirectManipulationCompleted, ev_dm_completed, __FIEventHandler_1_IInspectable )
static const IScrollViewer3Vtbl sv3_vtbl =
{
    sv3_QueryInterface, sv3_AddRef, sv3_Release, sv3_GetIids, sv3_GetRuntimeClassName, sv3_GetTrustLevel,
    sv3_add_DirectManipulationStarted, sv3_remove_DirectManipulationStarted,
    sv3_add_DirectManipulationCompleted, sv3_remove_DirectManipulationCompleted,
};

DEFINE_XAML_IINSPECTABLE( sv4, IScrollViewer4, struct xaml_scroll_viewer, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( sv4, IScrollViewer4, struct xaml_scroll_viewer, ReduceViewportForCoreInputViewOcclusions, reduce_viewport_occlusions, boolean )
XAML_DEFINE_VAL_PROP( sv4, IScrollViewer4, struct xaml_scroll_viewer, HorizontalAnchorRatio, h_anchor_ratio, DOUBLE )
XAML_DEFINE_VAL_PROP( sv4, IScrollViewer4, struct xaml_scroll_viewer, VerticalAnchorRatio, v_anchor_ratio, DOUBLE )
XAML_DEFINE_VAL_PROP( sv4, IScrollViewer4, struct xaml_scroll_viewer, CanContentRenderOutsideBounds, can_render_outside_bounds, boolean )
XAML_DEFINE_EVENT_PROP( sv4, IScrollViewer4, struct xaml_scroll_viewer, AnchorRequested, ev_anchor_requested, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CScrollViewer_Windows__CUI__CXaml__CControls__CAnchorRequestedEventArgs )
static const IScrollViewer4Vtbl sv4_vtbl =
{
    sv4_QueryInterface, sv4_AddRef, sv4_Release, sv4_GetIids, sv4_GetRuntimeClassName, sv4_GetTrustLevel,
    sv4_get_ReduceViewportForCoreInputViewOcclusions, sv4_put_ReduceViewportForCoreInputViewOcclusions,
    sv4_get_HorizontalAnchorRatio, sv4_put_HorizontalAnchorRatio,
    sv4_get_VerticalAnchorRatio, sv4_put_VerticalAnchorRatio,
    sv4_get_CanContentRenderOutsideBounds, sv4_put_CanContentRenderOutsideBounds,
    sv4_add_AnchorRequested, sv4_remove_AnchorRequested,
};

DEFINE_XAML_IINSPECTABLE( sv_sap, IScrollAnchorProvider, struct xaml_scroll_viewer, &impl->cc.ctrl.fe.ui.obj )
static HRESULT WINAPI sv_sap_get_CurrentAnchor( IScrollAnchorProvider *i, IUIElement **value )
{
    struct xaml_scroll_viewer *s = impl_from_IScrollAnchorProvider( i );
    if (!value) return E_POINTER;
    *value = s->current_anchor;
    if (*value) IUIElement_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI sv_sap_RegisterAnchorCandidate( IScrollAnchorProvider *i, IUIElement *element )
{
    struct xaml_scroll_viewer *s = impl_from_IScrollAnchorProvider( i );
    UINT32 k;
    if (!element) return E_INVALIDARG;
    for (k = 0; k < s->anchor_count; k++)
    {
        if (s->anchor_candidates[k] == element) return S_OK;
    }
    if (s->anchor_count >= s->anchor_cap)
    {
        UINT32 nc = s->anchor_cap ? s->anchor_cap * 2 : 8;
        IUIElement **arr = realloc( s->anchor_candidates, nc * sizeof(*arr) );
        if (!arr) return E_OUTOFMEMORY;
        s->anchor_candidates = arr;
        s->anchor_cap = nc;
    }
    s->anchor_candidates[s->anchor_count++] = element;
    IUIElement_AddRef( element );
    if (!s->current_anchor)
    {
        s->current_anchor = element;
        IUIElement_AddRef( element );
    }
    return S_OK;
}
static HRESULT WINAPI sv_sap_UnregisterAnchorCandidate( IScrollAnchorProvider *i, IUIElement *element )
{
    struct xaml_scroll_viewer *s = impl_from_IScrollAnchorProvider( i );
    UINT32 k;
    if (!element) return S_OK;
    for (k = 0; k < s->anchor_count; k++)
    {
        if (s->anchor_candidates[k] == element)
        {
            IUIElement_Release( s->anchor_candidates[k] );
            if (k + 1 < s->anchor_count)
                memmove( &s->anchor_candidates[k], &s->anchor_candidates[k + 1],
                         (s->anchor_count - k - 1) * sizeof(*s->anchor_candidates) );
            s->anchor_count--;
            break;
        }
    }
    if (s->current_anchor == element)
    {
        IUIElement_Release( s->current_anchor );
        s->current_anchor = s->anchor_count ? s->anchor_candidates[0] : NULL;
        if (s->current_anchor) IUIElement_AddRef( s->current_anchor );
    }
    return S_OK;
}
static const IScrollAnchorProviderVtbl sv_sap_vtbl =
{
    sv_sap_QueryInterface, sv_sap_AddRef, sv_sap_Release,
    sv_sap_GetIids, sv_sap_GetRuntimeClassName, sv_sap_GetTrustLevel,
    sv_sap_get_CurrentAnchor, sv_sap_RegisterAnchorCandidate, sv_sap_UnregisterAnchorCandidate,
};

/* Real Windows 10 WinMD IID for Windows.UI.Xaml.Controls.IScrollAnchorProvider */
static const GUID IID_IScrollAnchorProvider_winmd =
    { 0x6ae99a0f, 0x478c, 0x5440, { 0xb2, 0xc6, 0xea, 0xd4, 0x37, 0x8e, 0xf8, 0xe4 } };

static HRESULT sv_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_scroll_viewer *s = CONTAINING_RECORD( o, struct xaml_scroll_viewer, cc.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IScrollViewer ))         { *out = &s->IScrollViewer_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScrollViewer2 ))        { *out = &s->IScrollViewer2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScrollViewer3 ))        { *out = &s->IScrollViewer3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScrollViewer4 ))        { *out = &s->IScrollViewer4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScrollAnchorProvider ) ||
        IsEqualGUID( r, &IID_IScrollAnchorProvider_winmd ))
    {
        *out = &s->IScrollAnchorProvider_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}
static void sv_destroy( struct xaml_object *o )
{
    struct xaml_scroll_viewer *s = CONTAINING_RECORD( o, struct xaml_scroll_viewer, cc.ctrl.fe.ui.obj );
    UINT32 k;
    if (s->top_left_header) IUIElement_Release( s->top_left_header );
    if (s->left_header) IUIElement_Release( s->left_header );
    if (s->top_header) IUIElement_Release( s->top_header );
    if (s->current_anchor) IUIElement_Release( s->current_anchor );
    for (k = 0; k < s->anchor_count; k++)
    {
        if (s->anchor_candidates[k]) IUIElement_Release( s->anchor_candidates[k] );
    }
    free( s->anchor_candidates );
    xaml_event_list_destroy( &s->ev_view_changed );
    xaml_event_list_destroy( &s->ev_view_changing );
    xaml_event_list_destroy( &s->ev_dm_started );
    xaml_event_list_destroy( &s->ev_dm_completed );
    xaml_event_list_destroy( &s->ev_anchor_requested );
}
static HRESULT sv_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_scroll_viewer *s = CONTAINING_RECORD( o, struct xaml_scroll_viewer, cc.ctrl.fe.ui.obj );
    INT32 i32;
    if (!wcscmp( name, L"HorizontalScrollBarVisibility" ) && SUCCEEDED(xaml_unbox_int32( val, &i32 )))
    { s->h_sb_vis = (ScrollBarVisibility)i32; xaml_uielement_invalidate_measure( &s->cc.ctrl.fe.ui ); return S_OK; }
    if (!wcscmp( name, L"VerticalScrollBarVisibility" ) && SUCCEEDED(xaml_unbox_int32( val, &i32 )))
    { s->v_sb_vis = (ScrollBarVisibility)i32; xaml_uielement_invalidate_measure( &s->cc.ctrl.fe.ui ); return S_OK; }
    if (!wcscmp( name, L"HorizontalScrollMode" ) && SUCCEEDED(xaml_unbox_int32( val, &i32 )))
    { s->h_scroll_mode = (ScrollMode)i32; xaml_uielement_invalidate_measure( &s->cc.ctrl.fe.ui ); return S_OK; }
    if (!wcscmp( name, L"VerticalScrollMode" ) && SUCCEEDED(xaml_unbox_int32( val, &i32 )))
    { s->v_scroll_mode = (ScrollMode)i32; xaml_uielement_invalidate_measure( &s->cc.ctrl.fe.ui ); return S_OK; }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks sv_hooks =
{ &xaml_content_control_hooks, sv_qi, sv_destroy, sv_measure, sv_arrange, NULL, NULL, NULL, NULL, sv_set_prop, NULL, NULL, NULL };

struct sv_factory
{
    IActivationFactory IActivationFactory_iface;
    IScrollViewerStatics IScrollViewerStatics_iface;
    IScrollViewerStatics2 IScrollViewerStatics2_iface;
    IScrollViewerStatics4 IScrollViewerStatics4_iface;
};
static inline struct sv_factory *svf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sv_factory, IActivationFactory_iface ); }
static HRESULT WINAPI svf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct sv_factory *f = svf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScrollViewerStatics ))  { *o = &f->IScrollViewerStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScrollViewerStatics2 )) { *o = &f->IScrollViewerStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScrollViewerStatics4 )) { *o = &f->IScrollViewerStatics4_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI svf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_scroll_viewer *s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_content_control_init( &s->cc, XAML_CLASS_SCROLL_VIEWER, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, &sv_hooks, NULL );
    s->IScrollViewer_iface.lpVtbl = &sv_vtbl;
    s->IScrollViewer2_iface.lpVtbl = &sv2_vtbl;
    s->IScrollViewer3_iface.lpVtbl = &sv3_vtbl;
    s->IScrollViewer4_iface.lpVtbl = &sv4_vtbl;
    s->IScrollAnchorProvider_iface.lpVtbl = &sv_sap_vtbl;
    s->h_sb_vis = ScrollBarVisibility_Disabled;
    s->v_sb_vis = ScrollBarVisibility_Visible;
    s->h_scroll_mode = ScrollMode_Enabled;
    s->v_scroll_mode = ScrollMode_Enabled;
    s->min_zoom = 0.1f;
    s->max_zoom = 10.0f;
    s->zoom_factor = 1.0f;
    s->h_rail = s->v_rail = s->h_chain = s->v_chain = s->z_chain = TRUE;
    s->scroll_inertia = s->zoom_inertia = s->bring_into_view = TRUE;
    xaml_event_list_init( &s->ev_view_changed );
    xaml_event_list_init( &s->ev_view_changing );
    xaml_event_list_init( &s->ev_dm_started );
    xaml_event_list_init( &s->ev_dm_completed );
    xaml_event_list_init( &s->ev_anchor_requested );
    *o = (IInspectable *)&s->IScrollViewer_iface;
    return S_OK;
}
static const IActivationFactoryVtbl svf_vtbl =
{ svf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, svf_ActivateInstance };

#define SV_ATT_ENUM( prop, enum_t, def_v ) \
    XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, prop, TRUE ) \
    static HRESULT WINAPI svf_st_Get##prop( IScrollViewerStatics *i, IDependencyObject *el, enum_t *v ) \
    { INT32 x = (INT32)(def_v); HRESULT hr = xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, XAML_WIDEN_IDENT(prop), (INT32)(def_v), &x ); if (v) *v = (enum_t)x; return hr; } \
    static HRESULT WINAPI svf_st_Set##prop( IScrollViewerStatics *i, IDependencyObject *el, enum_t v ) \
    { return xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, XAML_WIDEN_IDENT(prop), (INT32)v ); }

#define SV_ATT_BOOL( prop, def_v ) \
    XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, prop, TRUE ) \
    static HRESULT WINAPI svf_st_Get##prop( IScrollViewerStatics *i, IDependencyObject *el, boolean *v ) \
    { return xaml_ctrl_get_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, XAML_WIDEN_IDENT(prop), def_v, v ); } \
    static HRESULT WINAPI svf_st_Set##prop( IScrollViewerStatics *i, IDependencyObject *el, boolean v ) \
    { return xaml_ctrl_set_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, XAML_WIDEN_IDENT(prop), v ); }

DEFINE_IINSPECTABLE( svf_st, IScrollViewerStatics, struct sv_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, HorizontalSnapPointsAlignment, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, VerticalSnapPointsAlignment, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, HorizontalSnapPointsType, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, VerticalSnapPointsType, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ZoomSnapPointsType, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, HorizontalOffset, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ViewportWidth, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ScrollableWidth, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ComputedHorizontalScrollBarVisibility, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ExtentWidth, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, VerticalOffset, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ViewportHeight, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ScrollableHeight, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ComputedVerticalScrollBarVisibility, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ExtentHeight, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, MinZoomFactor, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, MaxZoomFactor, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ZoomFactor, FALSE )
XAML_DEFINE_DP_GETTER( svf_st, IScrollViewerStatics, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ZoomSnapPoints, FALSE )
SV_ATT_ENUM( HorizontalScrollBarVisibility, ScrollBarVisibility, ScrollBarVisibility_Disabled )
SV_ATT_ENUM( VerticalScrollBarVisibility, ScrollBarVisibility, ScrollBarVisibility_Visible )
SV_ATT_BOOL( IsHorizontalRailEnabled, TRUE )
SV_ATT_BOOL( IsVerticalRailEnabled, TRUE )
SV_ATT_BOOL( IsHorizontalScrollChainingEnabled, TRUE )
SV_ATT_BOOL( IsVerticalScrollChainingEnabled, TRUE )
SV_ATT_BOOL( IsZoomChainingEnabled, TRUE )
SV_ATT_BOOL( IsScrollInertiaEnabled, TRUE )
SV_ATT_BOOL( IsZoomInertiaEnabled, TRUE )
SV_ATT_ENUM( HorizontalScrollMode, ScrollMode, ScrollMode_Enabled )
SV_ATT_ENUM( VerticalScrollMode, ScrollMode, ScrollMode_Enabled )
static HRESULT WINAPI svf_st_get_ZoomModeProperty( IScrollViewerStatics *i, IDependencyProperty **v )
{ return xaml_ctrl_return_dp( RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, L"ZoomMode", TRUE, v ); }
static HRESULT WINAPI svf_st_GetZoomMode( IScrollViewerStatics *i, IDependencyObject *el, ZoomMode *v )
{ INT32 x = (INT32)ZoomMode_Disabled; HRESULT hr = xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, L"ZoomMode", (INT32)ZoomMode_Disabled, &x ); if (v) *v = (ZoomMode)x; return hr; }
static HRESULT WINAPI svf_st_SetZoomMode( IScrollViewerStatics *i, IDependencyObject *el, ZoomMode v )
{ return xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, L"ZoomMode", (INT32)v ); }
SV_ATT_BOOL( IsDeferredScrollingEnabled, FALSE )
SV_ATT_BOOL( BringIntoViewOnFocusChange, TRUE )

static const IScrollViewerStaticsVtbl svf_st_vtbl =
{
    svf_st_QueryInterface, svf_st_AddRef, svf_st_Release,
    svf_st_GetIids, svf_st_GetRuntimeClassName, svf_st_GetTrustLevel,
    svf_st_get_HorizontalSnapPointsAlignmentProperty, svf_st_get_VerticalSnapPointsAlignmentProperty,
    svf_st_get_HorizontalSnapPointsTypeProperty, svf_st_get_VerticalSnapPointsTypeProperty,
    svf_st_get_ZoomSnapPointsTypeProperty, svf_st_get_HorizontalOffsetProperty,
    svf_st_get_ViewportWidthProperty, svf_st_get_ScrollableWidthProperty,
    svf_st_get_ComputedHorizontalScrollBarVisibilityProperty, svf_st_get_ExtentWidthProperty,
    svf_st_get_VerticalOffsetProperty, svf_st_get_ViewportHeightProperty,
    svf_st_get_ScrollableHeightProperty, svf_st_get_ComputedVerticalScrollBarVisibilityProperty,
    svf_st_get_ExtentHeightProperty, svf_st_get_MinZoomFactorProperty,
    svf_st_get_MaxZoomFactorProperty, svf_st_get_ZoomFactorProperty,
    svf_st_get_ZoomSnapPointsProperty,
    svf_st_get_HorizontalScrollBarVisibilityProperty, svf_st_GetHorizontalScrollBarVisibility, svf_st_SetHorizontalScrollBarVisibility,
    svf_st_get_VerticalScrollBarVisibilityProperty, svf_st_GetVerticalScrollBarVisibility, svf_st_SetVerticalScrollBarVisibility,
    svf_st_get_IsHorizontalRailEnabledProperty, svf_st_GetIsHorizontalRailEnabled, svf_st_SetIsHorizontalRailEnabled,
    svf_st_get_IsVerticalRailEnabledProperty, svf_st_GetIsVerticalRailEnabled, svf_st_SetIsVerticalRailEnabled,
    svf_st_get_IsHorizontalScrollChainingEnabledProperty, svf_st_GetIsHorizontalScrollChainingEnabled, svf_st_SetIsHorizontalScrollChainingEnabled,
    svf_st_get_IsVerticalScrollChainingEnabledProperty, svf_st_GetIsVerticalScrollChainingEnabled, svf_st_SetIsVerticalScrollChainingEnabled,
    svf_st_get_IsZoomChainingEnabledProperty, svf_st_GetIsZoomChainingEnabled, svf_st_SetIsZoomChainingEnabled,
    svf_st_get_IsScrollInertiaEnabledProperty, svf_st_GetIsScrollInertiaEnabled, svf_st_SetIsScrollInertiaEnabled,
    svf_st_get_IsZoomInertiaEnabledProperty, svf_st_GetIsZoomInertiaEnabled, svf_st_SetIsZoomInertiaEnabled,
    svf_st_get_HorizontalScrollModeProperty, svf_st_GetHorizontalScrollMode, svf_st_SetHorizontalScrollMode,
    svf_st_get_VerticalScrollModeProperty, svf_st_GetVerticalScrollMode, svf_st_SetVerticalScrollMode,
    svf_st_get_ZoomModeProperty, svf_st_GetZoomMode, svf_st_SetZoomMode,
    svf_st_get_IsDeferredScrollingEnabledProperty, svf_st_GetIsDeferredScrollingEnabled, svf_st_SetIsDeferredScrollingEnabled,
    svf_st_get_BringIntoViewOnFocusChangeProperty, svf_st_GetBringIntoViewOnFocusChange, svf_st_SetBringIntoViewOnFocusChange,
};

DEFINE_IINSPECTABLE( svf_st2, IScrollViewerStatics2, struct sv_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( svf_st2, IScrollViewerStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, TopLeftHeader, FALSE )
XAML_DEFINE_DP_GETTER( svf_st2, IScrollViewerStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, LeftHeader, FALSE )
XAML_DEFINE_DP_GETTER( svf_st2, IScrollViewerStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, TopHeader, FALSE )
static const IScrollViewerStatics2Vtbl svf_st2_vtbl =
{ svf_st2_QueryInterface, svf_st2_AddRef, svf_st2_Release, svf_st2_GetIids, svf_st2_GetRuntimeClassName, svf_st2_GetTrustLevel, svf_st2_get_TopLeftHeaderProperty, svf_st2_get_LeftHeaderProperty, svf_st2_get_TopHeaderProperty };

DEFINE_IINSPECTABLE( svf_st4, IScrollViewerStatics4, struct sv_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( svf_st4, IScrollViewerStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, ReduceViewportForCoreInputViewOcclusions, FALSE )
XAML_DEFINE_DP_GETTER( svf_st4, IScrollViewerStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, HorizontalAnchorRatio, FALSE )
XAML_DEFINE_DP_GETTER( svf_st4, IScrollViewerStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, VerticalAnchorRatio, FALSE )
XAML_DEFINE_DP_GETTER( svf_st4, IScrollViewerStatics4, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, CanContentRenderOutsideBounds, TRUE )
static HRESULT WINAPI svf_st4_GetCanContentRenderOutsideBounds( IScrollViewerStatics4 *i, IDependencyObject *el, boolean *v )
{ return xaml_ctrl_get_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, L"CanContentRenderOutsideBounds", FALSE, v ); }
static HRESULT WINAPI svf_st4_SetCanContentRenderOutsideBounds( IScrollViewerStatics4 *i, IDependencyObject *el, boolean v )
{ return xaml_ctrl_set_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer, L"CanContentRenderOutsideBounds", v ); }
static const IScrollViewerStatics4Vtbl svf_st4_vtbl =
{
    svf_st4_QueryInterface, svf_st4_AddRef, svf_st4_Release, svf_st4_GetIids, svf_st4_GetRuntimeClassName, svf_st4_GetTrustLevel,
    svf_st4_get_ReduceViewportForCoreInputViewOcclusionsProperty, svf_st4_get_HorizontalAnchorRatioProperty,
    svf_st4_get_VerticalAnchorRatioProperty, svf_st4_get_CanContentRenderOutsideBoundsProperty,
    svf_st4_GetCanContentRenderOutsideBounds, svf_st4_SetCanContentRenderOutsideBounds,
};

static struct sv_factory svf_inst = { { &svf_vtbl }, { &svf_st_vtbl }, { &svf_st2_vtbl }, { &svf_st4_vtbl } };

/* ============================================================================
 * SwapChainBackgroundPanel (Win8.1 Composable Subclass of Grid)
 * ============================================================================ */
static const GUID IID_ISwapChainBackgroundPanel_local =
    { 0x1c59db48, 0x8233, 0x4c0c, { 0xbc, 0xf5, 0x02, 0xa5, 0xfb, 0x35, 0xae, 0x00 } };
static const GUID IID_ISwapChainBackgroundPanel2_local =
    { 0x21e672f2, 0x2592, 0x4c38, { 0x87, 0x0f, 0x28, 0xfb, 0xcf, 0x52, 0xc0, 0x95 } };
static const GUID IID_ISwapChainBackgroundPanelFactory_local =
    { 0x198289d4, 0xc89b, 0x49b2, { 0x89, 0x6c, 0x59, 0x17, 0xbf, 0x8a, 0xdc, 0xae } };
static const GUID IID_ISwapChainBackgroundPanelNative_local =
    { 0x43bebd4e, 0xadd5, 0x4035, { 0x8f, 0x85, 0x56, 0x08, 0xd0, 0x8e, 0x9d, 0xc9 } };

typedef struct ISwapChainBackgroundPanelLocal ISwapChainBackgroundPanelLocal;
typedef struct ISwapChainBackgroundPanelLocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ISwapChainBackgroundPanelLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ISwapChainBackgroundPanelLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( ISwapChainBackgroundPanelLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ISwapChainBackgroundPanelLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ISwapChainBackgroundPanelLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ISwapChainBackgroundPanelLocal *, TrustLevel * );
} ISwapChainBackgroundPanelLocalVtbl;
struct ISwapChainBackgroundPanelLocal { const ISwapChainBackgroundPanelLocalVtbl *lpVtbl; };

typedef struct ISwapChainBackgroundPanel2Local ISwapChainBackgroundPanel2Local;
typedef struct ISwapChainBackgroundPanel2LocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ISwapChainBackgroundPanel2Local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ISwapChainBackgroundPanel2Local * );
    ULONG (STDMETHODCALLTYPE *Release)( ISwapChainBackgroundPanel2Local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ISwapChainBackgroundPanel2Local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ISwapChainBackgroundPanel2Local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ISwapChainBackgroundPanel2Local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *CreateCoreIndependentInputSource)( ISwapChainBackgroundPanel2Local *, UINT32, IInspectable ** );
} ISwapChainBackgroundPanel2LocalVtbl;
struct ISwapChainBackgroundPanel2Local { const ISwapChainBackgroundPanel2LocalVtbl *lpVtbl; };

typedef struct ISwapChainBackgroundPanelNativeLocal ISwapChainBackgroundPanelNativeLocal;
typedef struct ISwapChainBackgroundPanelNativeLocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ISwapChainBackgroundPanelNativeLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ISwapChainBackgroundPanelNativeLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( ISwapChainBackgroundPanelNativeLocal * );
    HRESULT (STDMETHODCALLTYPE *SetSwapChain)( ISwapChainBackgroundPanelNativeLocal *, IUnknown * );
} ISwapChainBackgroundPanelNativeLocalVtbl;
struct ISwapChainBackgroundPanelNativeLocal { const ISwapChainBackgroundPanelNativeLocalVtbl *lpVtbl; };

typedef struct ISwapChainBackgroundPanelFactoryLocal ISwapChainBackgroundPanelFactoryLocal;
typedef struct ISwapChainBackgroundPanelFactoryLocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ISwapChainBackgroundPanelFactoryLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ISwapChainBackgroundPanelFactoryLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( ISwapChainBackgroundPanelFactoryLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ISwapChainBackgroundPanelFactoryLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ISwapChainBackgroundPanelFactoryLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ISwapChainBackgroundPanelFactoryLocal *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *CreateInstance)( ISwapChainBackgroundPanelFactoryLocal *, IInspectable *, IInspectable **, ISwapChainBackgroundPanelLocal ** );
} ISwapChainBackgroundPanelFactoryLocalVtbl;
struct ISwapChainBackgroundPanelFactoryLocal { const ISwapChainBackgroundPanelFactoryLocalVtbl *lpVtbl; };

static LONG g_scbp_active_count = 0;

struct xaml_swapchain_bg_panel
{
    struct xaml_grid grid;
    ISwapChainBackgroundPanelLocal ISwapChainBackgroundPanelLocal_iface;
    ISwapChainBackgroundPanel2Local ISwapChainBackgroundPanel2Local_iface;
    ISwapChainBackgroundPanelNativeLocal ISwapChainBackgroundPanelNative_iface;
    IUnknown *swap_chain;
};

DEFINE_XAML_IINSPECTABLE( scbp, ISwapChainBackgroundPanelLocal, struct xaml_swapchain_bg_panel, &impl->grid.panel.fe.ui.obj )
static const ISwapChainBackgroundPanelLocalVtbl scbp_vtbl =
{ scbp_QueryInterface, scbp_AddRef, scbp_Release, scbp_GetIids, scbp_GetRuntimeClassName, scbp_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( scbp2, ISwapChainBackgroundPanel2Local, struct xaml_swapchain_bg_panel, &impl->grid.panel.fe.ui.obj )
static HRESULT WINAPI scbp2_CreateCoreIndependentInputSource( ISwapChainBackgroundPanel2Local *i, UINT32 device_types, IInspectable **out )
{
    FIXME( "SwapChainBackgroundPanel::CreateCoreIndependentInputSource device_types=%#x stub\n", device_types );
    if (out) *out = NULL;
    return E_NOTIMPL;
}
static const ISwapChainBackgroundPanel2LocalVtbl scbp2_vtbl =
{ scbp2_QueryInterface, scbp2_AddRef, scbp2_Release, scbp2_GetIids, scbp2_GetRuntimeClassName, scbp2_GetTrustLevel, scbp2_CreateCoreIndependentInputSource };

static inline struct xaml_swapchain_bg_panel *scbp_from_native( ISwapChainBackgroundPanelNativeLocal *i )
{ return CONTAINING_RECORD( i, struct xaml_swapchain_bg_panel, ISwapChainBackgroundPanelNative_iface ); }
static HRESULT WINAPI scbp_nat_QI( ISwapChainBackgroundPanelNativeLocal *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( scbp_from_native( i )->grid.panel.fe.ui.obj.outer, r, o ); }
static ULONG WINAPI scbp_nat_AddRef( ISwapChainBackgroundPanelNativeLocal *i )
{ return IInspectable_AddRef( scbp_from_native( i )->grid.panel.fe.ui.obj.outer ); }
static ULONG WINAPI scbp_nat_Release( ISwapChainBackgroundPanelNativeLocal *i )
{ return IInspectable_Release( scbp_from_native( i )->grid.panel.fe.ui.obj.outer ); }
static const GUID IID_IDXGIVkPresentedFrame_local =
    { 0xc8b2f419, 0x7d3a, 0x4e8b, { 0x9c, 0x61, 0x5f, 0x4a, 0x2e, 0x10, 0x8d, 0x37 } };

typedef struct IDXGIVkPresentedFramePanel IDXGIVkPresentedFramePanel;
typedef struct IDXGIVkPresentedFramePanelVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IDXGIVkPresentedFramePanel *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IDXGIVkPresentedFramePanel * );
    ULONG (STDMETHODCALLTYPE *Release)( IDXGIVkPresentedFramePanel * );
    void (STDMETHODCALLTYPE *EnablePresentedFrameCapture)( IDXGIVkPresentedFramePanel * );
} IDXGIVkPresentedFramePanelVtbl;
struct IDXGIVkPresentedFramePanel { const IDXGIVkPresentedFramePanelVtbl *lpVtbl; };

static HRESULT WINAPI scbp_nat_SetSwapChain( ISwapChainBackgroundPanelNativeLocal *i, IUnknown *sc )
{
    struct xaml_swapchain_bg_panel *p = scbp_from_native( i );
    BOOL had = (p->swap_chain != NULL);
    BOOL has = (sc != NULL);
    TRACE( "SwapChainBackgroundPanel::SetSwapChain panel=%p swap_chain=%p\n", p, sc );
    if (p->swap_chain) IUnknown_Release( p->swap_chain );
    p->swap_chain = sc;
    if (sc)
    {
        IDXGIVkPresentedFramePanel *pf = NULL;
        IUnknown_AddRef( sc );
        if (SUCCEEDED(IUnknown_QueryInterface( sc, &IID_IDXGIVkPresentedFrame_local, (void **)&pf )) && pf)
        {
            pf->lpVtbl->EnablePresentedFrameCapture( pf );
            pf->lpVtbl->Release( pf );
        }
    }
    if (!had && has) InterlockedIncrement( &g_scbp_active_count );
    else if (had && !has) InterlockedDecrement( &g_scbp_active_count );
    xaml_render_update_frame_timer();
    xaml_uielement_invalidate_visual( &p->grid.panel.fe.ui );
    return S_OK;
}
static const ISwapChainBackgroundPanelNativeLocalVtbl scbp_nat_vtbl =
{ scbp_nat_QI, scbp_nat_AddRef, scbp_nat_Release, scbp_nat_SetSwapChain };

static HRESULT scbp_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_swapchain_bg_panel *p = CONTAINING_RECORD( o, struct xaml_swapchain_bg_panel, grid.panel.fe.ui.obj );
    if (IsEqualGUID( r, &IID_ISwapChainBackgroundPanel_local ))       { *out = &p->ISwapChainBackgroundPanelLocal_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISwapChainBackgroundPanel2_local ))      { *out = &p->ISwapChainBackgroundPanel2Local_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISwapChainBackgroundPanelNative_local )) { *out = &p->ISwapChainBackgroundPanelNative_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void scbp_destroy( struct xaml_object *o )
{
    struct xaml_swapchain_bg_panel *p = CONTAINING_RECORD( o, struct xaml_swapchain_bg_panel, grid.panel.fe.ui.obj );
    if (p->swap_chain)
    {
        IUnknown_Release( p->swap_chain );
        p->swap_chain = NULL;
        InterlockedDecrement( &g_scbp_active_count );
        xaml_render_update_frame_timer();
    }
}
static const struct xaml_vtable_hooks scbp_hooks =
{ &grid_hooks, scbp_qi, scbp_destroy, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

IUnknown *xaml_swapchain_bg_panel_get_swapchain( struct xaml_uielement *elem )
{
    struct xaml_swapchain_bg_panel *p;
    if (!elem || elem->obj.class_id != XAML_CLASS_SWAP_CHAIN_BACKGROUND_PANEL) return NULL;
    p = CONTAINING_RECORD( elem, struct xaml_swapchain_bg_panel, grid.panel.fe.ui );
    return p->swap_chain;
}

BOOL xaml_swapchain_bg_panel_has_active( void )
{
    return InterlockedCompareExchange( &g_scbp_active_count, 0, 0 ) > 0;
}

struct scbp_factory
{
    IActivationFactory IActivationFactory_iface;
    ISwapChainBackgroundPanelFactoryLocal ISwapChainBackgroundPanelFactory_iface;
};
static inline struct scbp_factory *scbpf_from( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct scbp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI scbpf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct scbp_factory *f = scbpf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISwapChainBackgroundPanelFactory_local ))
    { *o = &f->ISwapChainBackgroundPanelFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT scbp_create( IInspectable *outer, IInspectable **inner, ISwapChainBackgroundPanelLocal **out )
{
    struct xaml_swapchain_bg_panel *p;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    xaml_panel_init( &p->grid.panel, XAML_CLASS_SWAP_CHAIN_BACKGROUND_PANEL,
                     L"Windows.UI.Xaml.Controls.SwapChainBackgroundPanel", &scbp_hooks, outer );
    p->grid.IGrid_iface.lpVtbl = &grid_vtbl;
    p->grid.IGrid2_iface.lpVtbl = &grid2_vtbl;
    p->grid.IGrid3_iface.lpVtbl = &grid3_vtbl;
    p->grid.IGrid4_iface.lpVtbl = &grid4_vtbl;
    p->ISwapChainBackgroundPanelLocal_iface.lpVtbl = &scbp_vtbl;
    p->ISwapChainBackgroundPanel2Local_iface.lpVtbl = &scbp2_vtbl;
    p->ISwapChainBackgroundPanelNative_iface.lpVtbl = &scbp_nat_vtbl;
    if (inner) { *inner = &p->grid.panel.fe.ui.obj.inner_inspectable; *out = &p->ISwapChainBackgroundPanelLocal_iface; IInspectable_AddRef( p->grid.panel.fe.ui.obj.outer ); }
    else *out = &p->ISwapChainBackgroundPanelLocal_iface;
    return S_OK;
}
static HRESULT WINAPI scbpf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ return scbp_create( NULL, NULL, (ISwapChainBackgroundPanelLocal **)o ); }
static const IActivationFactoryVtbl scbpf_vtbl =
{ scbpf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, scbpf_ActivateInstance };

static inline struct scbp_factory *scbpf_from_cf( ISwapChainBackgroundPanelFactoryLocal *i )
{ return CONTAINING_RECORD( i, struct scbp_factory, ISwapChainBackgroundPanelFactory_iface ); }
static HRESULT WINAPI scbpf_cf_QI( ISwapChainBackgroundPanelFactoryLocal *i, REFIID r, void **o )
{ return scbpf_QI( &scbpf_from_cf( i )->IActivationFactory_iface, r, o ); }
static ULONG WINAPI scbpf_cf_AddRef( ISwapChainBackgroundPanelFactoryLocal *i ) { return 2; }
static ULONG WINAPI scbpf_cf_Release( ISwapChainBackgroundPanelFactoryLocal *i ) { return 1; }
static HRESULT WINAPI scbpf_cf_GetIids( ISwapChainBackgroundPanelFactoryLocal *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI scbpf_cf_GetRCN( ISwapChainBackgroundPanelFactoryLocal *i, HSTRING *n ) { *n = NULL; return E_NOTIMPL; }
static HRESULT WINAPI scbpf_cf_GetTL( ISwapChainBackgroundPanelFactoryLocal *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI scbpf_cf_CreateInstance( ISwapChainBackgroundPanelFactoryLocal *i, IInspectable *outer, IInspectable **inner, ISwapChainBackgroundPanelLocal **out )
{ return scbp_create( outer, inner, out ); }
static const ISwapChainBackgroundPanelFactoryLocalVtbl scbpf_cf_vtbl =
{ scbpf_cf_QI, scbpf_cf_AddRef, scbpf_cf_Release, scbpf_cf_GetIids, scbpf_cf_GetRCN, scbpf_cf_GetTL, scbpf_cf_CreateInstance };
static struct scbp_factory scbpf_inst = { { &scbpf_vtbl }, { &scbpf_cf_vtbl } };

/* ============================================================================
 * Panels Activation Factory Dispatcher
 * ============================================================================ */
HRESULT xaml_panels_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    IActivationFactory *af = NULL;

    TRACE( "class %s, riid %s\n", debugstr_w( class_name ), debugstr_guid( riid ) );

    if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Panel ))                  af = &panelf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Grid ))             af = &gridf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_RowDefinition ))    af = &rdeff_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ColumnDefinition )) af = &cdeff_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_StackPanel ))       af = &spf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Canvas ))           af = &canf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel ))    af = &relpf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Border ))           af = &bf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Viewbox ))          af = &vbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ContentPresenter )) af = &cpf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ScrollContentPresenter )) af = &scpf_inst;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPresenter ))   af = &ipresf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer ))     af = &svf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, L"Windows.UI.Xaml.Controls.SwapChainBackgroundPanel" )) af = &scbpf_inst.IActivationFactory_iface;

    if (!af) return CLASS_E_CLASSNOTAVAILABLE;
    return IActivationFactory_QueryInterface( af, riid, out );
}
