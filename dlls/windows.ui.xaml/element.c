/* WinRT Windows.UI.Xaml UIElement, FrameworkElement, Hosting & Markup Helpers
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

#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

static BOOL elem_perf_enabled( void )
{
    static int cached = -1;
    if (cached < 0)
    {
        char buf[16];
        DWORD n = GetEnvironmentVariableA( "XAML_PERF", buf, sizeof(buf) );
        cached = (n > 0 && buf[0] != '0') ? 1 : 0;
    }
    return cached != 0;
}

static INT64 elem_perf_now_us( void )
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart) QueryPerformanceFrequency( &freq );
    QueryPerformanceCounter( &now );
    return freq.QuadPart ? (now.QuadPart * 1000000LL) / freq.QuadPart : 0;
}

static struct
{
    UINT32 measure_calls, measure_hits;
    UINT32 arrange_calls, arrange_hits;
    UINT32 inv_measure_cnt, inv_arrange_cnt;
    UINT32 layout_upd_cbs, evp_cbs;
    INT64 loading_us, loaded_us, evp_us, layout_upd_us;
    INT64 measure_us, arrange_us, measure_ov_us, arrange_ov_us;
    WCHAR last_inv_class[96];
    int measure_depth, arrange_depth;
} g_layout_perf;

/* Forward-declared factory structs used by secondary statics vtables */
struct uie_factory
{
    IActivationFactory IActivationFactory_iface;
    IUIElementStatics IUIElementStatics_iface;
    IUIElementStatics2 IUIElementStatics2_iface;
    IUIElementStatics3 IUIElementStatics3_iface;
    IUIElementStatics4 IUIElementStatics4_iface;
    IUIElementStatics5 IUIElementStatics5_iface;
    IUIElementStatics6 IUIElementStatics6_iface;
    IUIElementStatics7 IUIElementStatics7_iface;
    IUIElementStatics8 IUIElementStatics8_iface;
    IUIElementStatics9 IUIElementStatics9_iface;
    IUIElementStatics10 IUIElementStatics10_iface;
};

struct fe_factory
{
    IActivationFactory IActivationFactory_iface;
    IFrameworkElementFactory IFrameworkElementFactory_iface;
    IFrameworkElementStatics IFrameworkElementStatics_iface;
    IFrameworkElementStatics2 IFrameworkElementStatics2_iface;
    IFrameworkElementStatics4 IFrameworkElementStatics4_iface;
    IFrameworkElementStatics5 IFrameworkElementStatics5_iface;
    IFrameworkElementStatics6 IFrameworkElementStatics6_iface;
};

/* ============================================================================
 * RoutedEventArgs, SizeChangedEventArgs, XamlRoot
 * ============================================================================ */
struct xaml_routed_event_args
{
    IInspectable inner;
    IRoutedEventArgs IRoutedEventArgs_iface;
    ISizeChangedEventArgs ISizeChangedEventArgs_iface;
    IInspectable *outer;
    LONG ref;
    IInspectable *original_source;
    Size prev_size;
    Size new_size;
    BOOL is_size_changed;
};

static inline struct xaml_routed_event_args *rea_from_inner( IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_routed_event_args, inner ); }

static HRESULT WINAPI rea_inner_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_routed_event_args *impl = rea_from_inner( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &impl->inner; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    { *o = &impl->IRoutedEventArgs_iface; IInspectable_AddRef( impl->outer ); return S_OK; }
    if (impl->is_size_changed && IsEqualGUID( r, &IID_ISizeChangedEventArgs ))
    { *o = &impl->ISizeChangedEventArgs_iface; IInspectable_AddRef( impl->outer ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rea_inner_AddRef( IInspectable *i ) { return InterlockedIncrement( &rea_from_inner( i )->ref ); }
static ULONG WINAPI rea_inner_Release( IInspectable *i )
{
    struct xaml_routed_event_args *impl = rea_from_inner( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->original_source) IInspectable_Release( impl->original_source ); free( impl ); }
    return ref;
}
static HRESULT WINAPI rea_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI rea_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{
    const WCHAR *cls = rea_from_inner( i )->is_size_changed ? RuntimeClass_Windows_UI_Xaml_SizeChangedEventArgs : RuntimeClass_Windows_UI_Xaml_RoutedEventArgs;
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI rea_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl rea_inner_vtbl = { rea_inner_QI, rea_inner_AddRef, rea_inner_Release, rea_inner_GetIids, rea_inner_GetRuntimeClassName, rea_inner_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( rea, IRoutedEventArgs, struct xaml_routed_event_args, impl )
static HRESULT WINAPI rea_get_OriginalSource( IRoutedEventArgs *i, IInspectable **v )
{ struct xaml_routed_event_args *impl = impl_from_IRoutedEventArgs( i ); *v = impl->original_source; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static const IRoutedEventArgsVtbl rea_vtbl = { rea_QueryInterface, rea_AddRef, rea_Release, rea_GetIids, rea_GetRuntimeClassName, rea_GetTrustLevel, rea_get_OriginalSource };

DEFINE_XAML_IINSPECTABLE( scea, ISizeChangedEventArgs, struct xaml_routed_event_args, impl )
static HRESULT WINAPI scea_get_PreviousSize( ISizeChangedEventArgs *i, Size *v ) { *v = impl_from_ISizeChangedEventArgs( i )->prev_size; return S_OK; }
static HRESULT WINAPI scea_get_NewSize( ISizeChangedEventArgs *i, Size *v ) { *v = impl_from_ISizeChangedEventArgs( i )->new_size; return S_OK; }
static const ISizeChangedEventArgsVtbl scea_vtbl = { scea_QueryInterface, scea_AddRef, scea_Release, scea_GetIids, scea_GetRuntimeClassName, scea_GetTrustLevel, scea_get_PreviousSize, scea_get_NewSize };

static IRoutedEventArgs *create_routed_args( IInspectable *src )
{
    struct xaml_routed_event_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->inner.lpVtbl = &rea_inner_vtbl;
    a->IRoutedEventArgs_iface.lpVtbl = &rea_vtbl;
    a->ISizeChangedEventArgs_iface.lpVtbl = &scea_vtbl;
    a->outer = &a->inner;
    a->ref = 1;
    a->original_source = src;
    if (src) IInspectable_AddRef( src );
    return &a->IRoutedEventArgs_iface;
}

static ISizeChangedEventArgs *create_size_changed_args( IInspectable *src, Size prev_sz, Size new_sz )
{
    struct xaml_routed_event_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->inner.lpVtbl = &rea_inner_vtbl;
    a->IRoutedEventArgs_iface.lpVtbl = &rea_vtbl;
    a->ISizeChangedEventArgs_iface.lpVtbl = &scea_vtbl;
    a->outer = &a->inner;
    a->ref = 1;
    a->original_source = src;
    if (src) IInspectable_AddRef( src );
    a->prev_size = prev_sz;
    a->new_size = new_sz;
    a->is_size_changed = TRUE;
    return &a->ISizeChangedEventArgs_iface;
}

struct rea_factory { IActivationFactory IActivationFactory_iface; IRoutedEventArgsFactory IRoutedEventArgsFactory_iface; };
static inline struct rea_factory *reaf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rea_factory, IActivationFactory_iface ); }
static HRESULT WINAPI reaf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct rea_factory *impl = reaf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRoutedEventArgsFactory )) { *o = &impl->IRoutedEventArgsFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI reaf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI reaf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI reaf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI reaf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI reaf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI reaf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ *o = (IInspectable *)create_routed_args( NULL ); return *o ? S_OK : E_OUTOFMEMORY; }
static const IActivationFactoryVtbl reaf_vtbl = { reaf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, reaf_ActivateInstance };
DEFINE_IINSPECTABLE( reaf_cf, IRoutedEventArgsFactory, struct rea_factory, IActivationFactory_iface )
static HRESULT WINAPI reaf_cf_CreateInstance( IRoutedEventArgsFactory *i, IInspectable *outer, IInspectable **inner, IRoutedEventArgs **out )
{
    struct xaml_routed_event_args *a = calloc( 1, sizeof(*a) );
    if (!a) return E_OUTOFMEMORY;
    a->inner.lpVtbl = &rea_inner_vtbl;
    a->IRoutedEventArgs_iface.lpVtbl = &rea_vtbl;
    a->ISizeChangedEventArgs_iface.lpVtbl = &scea_vtbl;
    a->outer = outer ? outer : &a->inner;
    a->ref = 1;
    if (inner) { *inner = &a->inner; *out = &a->IRoutedEventArgs_iface; IInspectable_AddRef( a->outer ); }
    else *out = &a->IRoutedEventArgs_iface;
    return S_OK;
}
static const IRoutedEventArgsFactoryVtbl reaf_cf_vtbl = { reaf_cf_QueryInterface, reaf_cf_AddRef, reaf_cf_Release, reaf_cf_GetIids, reaf_cf_GetRuntimeClassName, reaf_cf_GetTrustLevel, reaf_cf_CreateInstance };
static struct rea_factory reaf_inst = { { &reaf_vtbl }, { &reaf_cf_vtbl } };
IActivationFactory *routed_event_args_factory = &reaf_inst.IActivationFactory_iface;

/* XamlRoot */
struct xaml_root_impl
{
    IXamlRoot IXamlRoot_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct xaml_generic_weak_ref *weak_ref;
    LONG ref;
    struct xaml_window *win; /* weak back-pointer */
    struct xaml_event_list ev_changed;
};
static inline struct xaml_root_impl *xr_from_iface( IXamlRoot *i ) { return CONTAINING_RECORD( i, struct xaml_root_impl, IXamlRoot_iface ); }
static HRESULT WINAPI xr_QI( IXamlRoot *i, REFIID r, void **o )
{
    struct xaml_root_impl *impl = xr_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IXamlRoot ))
    { *o = &impl->IXamlRoot_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IWeakReferenceSource ))
    { *o = &impl->IWeakReferenceSource_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI xr_AddRef( IXamlRoot *i ) { return InterlockedIncrement( &xr_from_iface( i )->ref ); }
static ULONG WINAPI xr_Release( IXamlRoot *i )
{
    struct xaml_root_impl *impl = xr_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { xaml_generic_weak_ref_invalidate( &impl->weak_ref ); xaml_event_list_destroy( &impl->ev_changed ); free( impl ); }
    return ref;
}
static HRESULT WINAPI xr_GetIids( IXamlRoot *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI xr_GetRuntimeClassName( IXamlRoot *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_XamlRoot, wcslen( RuntimeClass_Windows_UI_Xaml_XamlRoot ), n ); }
static HRESULT WINAPI xr_GetTrustLevel( IXamlRoot *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI xr_get_Content( IXamlRoot *i, IUIElement **v )
{
    struct xaml_root_impl *impl = xr_from_iface( i );
    *v = (impl->win && impl->win->content) ? impl->win->content : NULL;
    if (*v) IUIElement_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI xr_get_Size( IXamlRoot *i, Size *v )
{
    struct xaml_root_impl *impl = xr_from_iface( i );
    v->Width = impl->win ? impl->win->bounds.Width : 1024.0f;
    v->Height = impl->win ? impl->win->bounds.Height : 768.0f;
    return S_OK;
}
static HRESULT WINAPI xr_get_RasterizationScale( IXamlRoot *i, DOUBLE *v ) { *v = 1.0; return S_OK; }
static HRESULT WINAPI xr_get_IsHostVisible( IXamlRoot *i, boolean *v )
{ struct xaml_root_impl *impl = xr_from_iface( i ); *v = impl->win ? impl->win->visible : TRUE; return S_OK; }
static HRESULT WINAPI xr_get_UIContext( IXamlRoot *i, IUIContext **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI xr_add_Changed( IXamlRoot *i, ITypedEventHandler_XamlRoot_XamlRootChangedEventArgs *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &xr_from_iface( i )->ev_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI xr_remove_Changed( IXamlRoot *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &xr_from_iface( i )->ev_changed, t ); }
static const IXamlRootVtbl xr_vtbl =
{ xr_QI, xr_AddRef, xr_Release, xr_GetIids, xr_GetRuntimeClassName, xr_GetTrustLevel, xr_get_Content, xr_get_Size, xr_get_RasterizationScale, xr_get_IsHostVisible, xr_get_UIContext, xr_add_Changed, xr_remove_Changed };

static HRESULT WINAPI xr_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return xr_QI( &CONTAINING_RECORD( i, struct xaml_root_impl, IWeakReferenceSource_iface )->IXamlRoot_iface, r, o ); }
static ULONG WINAPI xr_wrs_AddRef( IWeakReferenceSource *i )
{ return xr_AddRef( &CONTAINING_RECORD( i, struct xaml_root_impl, IWeakReferenceSource_iface )->IXamlRoot_iface ); }
static ULONG WINAPI xr_wrs_Release( IWeakReferenceSource *i )
{ return xr_Release( &CONTAINING_RECORD( i, struct xaml_root_impl, IWeakReferenceSource_iface )->IXamlRoot_iface ); }
static HRESULT WINAPI xr_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct xaml_root_impl *xr = CONTAINING_RECORD( i, struct xaml_root_impl, IWeakReferenceSource_iface );
    return xaml_generic_weak_ref_get( &xr->weak_ref, (IUnknown *)&xr->IXamlRoot_iface, wr );
}
static const IWeakReferenceSourceVtbl xr_wrs_vtbl =
{ xr_wrs_QI, xr_wrs_AddRef, xr_wrs_Release, xr_wrs_GetWeakReference };

HRESULT xaml_create_xaml_root( struct xaml_window *win, IXamlRoot **out )
{
    struct xaml_root_impl *xr = calloc( 1, sizeof(*xr) );
    if (!xr) return E_OUTOFMEMORY;
    xr->IXamlRoot_iface.lpVtbl = &xr_vtbl;
    xr->IWeakReferenceSource_iface.lpVtbl = &xr_wrs_vtbl;
    xr->ref = 1;
    xr->win = win;
    xaml_event_list_init( &xr->ev_changed );
    *out = &xr->IXamlRoot_iface;
    return S_OK;
}
static HRESULT WINAPI xr_f_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl xr_f_vtbl = { reaf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
static IActivationFactory xr_f_inst = { &xr_f_vtbl };
IActivationFactory *xaml_root_factory = &xr_f_inst;

/* ============================================================================
 * UIElement Visual Tree, Layout, and IUIElement Implementation
 * ============================================================================ */
struct xaml_uielement *xaml_uielement_from_inspectable( IInspectable *iface )
{
    struct xaml_object *o = xaml_object_from_inspectable( iface );
    if (!o) return NULL;
    if (o->is_uielement)
        return CONTAINING_RECORD( o, struct xaml_uielement, obj );
    return NULL;
}

struct xaml_frameworkelement *xaml_frameworkelement_from_inspectable( IInspectable *iface )
{
    struct xaml_object *o = xaml_object_from_inspectable( iface );
    if (!o) return NULL;
    if (o->is_frameworkelement)
        return CONTAINING_RECORD( o, struct xaml_frameworkelement, ui.obj );
    return NULL;
}

static inline struct xaml_frameworkelement *xaml_fe_from_ui( struct xaml_uielement *u )
{
    return (u && u->obj.is_frameworkelement) ? CONTAINING_RECORD( &u->obj, struct xaml_frameworkelement, ui.obj ) : NULL;
}

struct xaml_dcc_args
{
    __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs IDataContextChangedEventArgs_iface;
    LONG ref;
    IInspectable *new_value;
    boolean handled;
};

static inline struct xaml_dcc_args *dcc_from_iface( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_dcc_args, IDataContextChangedEventArgs_iface ); }

static HRESULT WINAPI dcc_QI( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID___x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs ))
    { *o = i; __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dcc_AddRef( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i )
{ return InterlockedIncrement( &dcc_from_iface( i )->ref ); }
static ULONG WINAPI dcc_Release( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i )
{
    struct xaml_dcc_args *a = dcc_from_iface( i );
    ULONG r = InterlockedDecrement( &a->ref );
    if (!r) { if (a->new_value) IInspectable_Release( a->new_value ); free( a ); }
    return r;
}
static HRESULT WINAPI dcc_GetIids( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i, ULONG *c, IID **id )
{ *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dcc_GetRCN( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_DataContextChangedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_DataContextChangedEventArgs ), n ); }
static HRESULT WINAPI dcc_GetTrust( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i, TrustLevel *t )
{ *t = BaseTrust; return S_OK; }
static HRESULT WINAPI dcc_get_NewValue( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i, IInspectable **v )
{
    struct xaml_dcc_args *a = dcc_from_iface( i );
    if (!v) return E_POINTER;
    *v = a->new_value;
    if (*v) IInspectable_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI dcc_get_Handled( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i, boolean *v )
{ if (!v) return E_POINTER; *v = dcc_from_iface( i )->handled; return S_OK; }
static HRESULT WINAPI dcc_put_Handled( __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs *i, boolean v )
{ dcc_from_iface( i )->handled = v; return S_OK; }
static const __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgsVtbl dcc_vtbl =
{
    dcc_QI, dcc_AddRef, dcc_Release, dcc_GetIids, dcc_GetRCN, dcc_GetTrust,
    dcc_get_NewValue, dcc_get_Handled, dcc_put_Handled
};

static UINT32 uie_chain_get_children_count( struct xaml_uielement *elem )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return 0;
    for (h = elem->obj.hooks; h; h = h->base)
    {
        if (h->get_children_count) return h->get_children_count( elem );
    }
    return elem->children_count;
}

static struct xaml_uielement *uie_chain_get_child( struct xaml_uielement *elem, UINT32 idx )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return NULL;
    for (h = elem->obj.hooks; h; h = h->base)
    {
        if (h->get_child) return h->get_child( elem, idx );
    }
    return idx < elem->children_count ? elem->children[idx] : NULL;
}

static void xaml_frameworkelement_fire_data_context_changed( struct xaml_uielement *root, IInspectable *new_dc, BOOL is_origin )
{
    struct xaml_frameworkelement *fe;
    UINT32 i, count;
    BOOL handled = FALSE;

    if (!root) return;
    fe = xaml_frameworkelement_from_inspectable( root->obj.outer );
    if (fe)
    {
        if (!is_origin && fe->data_context)
            return;
        xaml_object_evaluate_bindings( &root->obj, new_dc );
        if (is_origin && new_dc && !root->obj.in_process_bindings && root->obj.last_bound_dc != new_dc)
        {
            if (root->obj.data_template_component)
            {
                IDataTemplateComponent *dtc = root->obj.data_template_component;
                INT32 phase = 0, next_phase = -1, iter;
                root->obj.in_process_bindings = TRUE;
                root->obj.last_bound_dc = new_dc;
                IDataTemplateComponent_AddRef( dtc );
                for (iter = 0; iter < 8; iter++)
                {
                    next_phase = -1;
                    if (FAILED(IDataTemplateComponent_ProcessBindings( dtc, new_dc, 0, phase, &next_phase )))
                        break;
                    if (next_phase <= 0 || next_phase == phase) break;
                    phase = next_phase;
                }
                IDataTemplateComponent_Release( dtc );
                root->obj.in_process_bindings = FALSE;
            }
            else if (root->obj.data_template_extension)
            {
                IDataTemplateExtension *dte = root->obj.data_template_extension;
                boolean dte_handled = FALSE;
                root->obj.in_process_bindings = TRUE;
                root->obj.last_bound_dc = new_dc;
                IDataTemplateExtension_AddRef( dte );
                IDataTemplateExtension_ProcessBinding( dte, 0, &dte_handled );
                IDataTemplateExtension_Release( dte );
                root->obj.in_process_bindings = FALSE;
            }
        }
        if (!list_empty( &fe->ev_data_context_changed.handlers ))
        {
            struct xaml_dcc_args *a = calloc( 1, sizeof(*a) );
            if (a)
            {
                __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_Windows__CUI__CXaml__CDataContextChangedEventArgs **cbs = NULL;
                UINT32 n = 0, cap = 0;
                struct xaml_event_entry *e;
                IFrameworkElement *sender_fe = NULL;

                a->IDataContextChangedEventArgs_iface.lpVtbl = &dcc_vtbl;
                a->ref = 1;
                a->new_value = new_dc;
                if (new_dc) IInspectable_AddRef( new_dc );
                IInspectable_QueryInterface( fe->ui.obj.outer, &IID_IFrameworkElement, (void **)&sender_fe );

                LIST_FOR_EACH_ENTRY( e, &fe->ev_data_context_changed.handlers, struct xaml_event_entry, entry )
                {
                    if (n >= cap)
                    {
                        UINT32 nc = cap ? cap * 2 : 4;
                        void *tmp = realloc( cbs, nc * sizeof(*cbs) );
                        if (!tmp) break;
                        cbs = tmp; cap = nc;
                    }
                    if (e->handler)
                    {
                        cbs[n] = (void *)e->handler;
                        IUnknown_AddRef( (IUnknown *)cbs[n] );
                        n++;
                    }
                }
                for (i = 0; i < n; i++)
                {
                    __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_Windows__CUI__CXaml__CDataContextChangedEventArgs_Invoke(
                            cbs[i], sender_fe ? sender_fe : &fe->IFrameworkElement_iface, &a->IDataContextChangedEventArgs_iface );
                    IUnknown_Release( (IUnknown *)cbs[i] );
                }
                free( cbs );
                if (sender_fe) IFrameworkElement_Release( sender_fe );
                handled = a->handled;
                __x_ABI_CWindows_CUI_CXaml_CIDataContextChangedEventArgs_Release( &a->IDataContextChangedEventArgs_iface );
            }
        }
    }
    if (handled) return;

    count = uie_chain_get_children_count( root );
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( root, i );
        if (ch) xaml_frameworkelement_fire_data_context_changed( ch, new_dc, FALSE );
    }
}

static void xaml_frameworkelement_set_data_context_internal( struct xaml_frameworkelement *fe, IInspectable *val )
{
    if (fe->data_context == val) return;
    if (fe->data_context) IInspectable_Release( fe->data_context );
    fe->data_context = val;
    if (val) IInspectable_AddRef( val );
    xaml_object_notify_property_changed( &fe->ui.obj, L"DataContext" );
    xaml_frameworkelement_fire_data_context_changed( &fe->ui, val, TRUE );
}

HRESULT xaml_uielement_add_child( struct xaml_uielement *parent, struct xaml_uielement *child )
{
    struct xaml_uielement *cur;
    IInspectable *inh_dc = NULL;
    if (!parent || !child) return E_INVALIDARG;
    if (child->parent == parent) return S_OK;
    if (child->parent) xaml_uielement_remove_child( child->parent, child );
    if (parent->children_count >= parent->children_capacity)
    {
        UINT32 nc = parent->children_capacity ? parent->children_capacity * 2 : 4;
        struct xaml_uielement **arr = realloc( parent->children, nc * sizeof(*arr) );
        if (!arr) return E_OUTOFMEMORY;
        parent->children = arr;
        parent->children_capacity = nc;
    }
    parent->children[parent->children_count++] = child;
    child->parent = parent;
    IInspectable_AddRef( child->obj.outer );
    if (parent->xaml_root && !child->xaml_root)
    {
        child->xaml_root = parent->xaml_root;
        IXamlRoot_AddRef( parent->xaml_root );
    }
    for (cur = parent; cur; cur = cur->parent)
    {
        struct xaml_frameworkelement *pfe = xaml_frameworkelement_from_inspectable( cur->obj.outer );
        if (pfe && pfe->data_context) { inh_dc = pfe->data_context; break; }
    }
    if (inh_dc)
        xaml_frameworkelement_fire_data_context_changed( child, inh_dc, FALSE );
    xaml_uielement_invalidate_measure( parent );
    return S_OK;
}

HRESULT xaml_uielement_remove_child( struct xaml_uielement *parent, struct xaml_uielement *child )
{
    UINT32 i;
    if (!parent || !child) return E_INVALIDARG;
    for (i = 0; i < parent->children_count; i++)
    {
        if (parent->children[i] == child)
        {
            if (i + 1 < parent->children_count)
                memmove( &parent->children[i], &parent->children[i + 1],
                         (parent->children_count - i - 1) * sizeof(*parent->children) );
            parent->children_count--;
            child->parent = NULL;
            IInspectable_Release( child->obj.outer );
            xaml_uielement_invalidate_measure( parent );
            return S_OK;
        }
    }
    return S_OK;
}

void xaml_uielement_clear_children( struct xaml_uielement *parent )
{
    UINT32 i;
    if (!parent) return;
    for (i = 0; i < parent->children_count; i++)
    {
        struct xaml_uielement *c = parent->children[i];
        c->parent = NULL;
        IInspectable_Release( c->obj.outer );
    }
    parent->children_count = 0;
    xaml_uielement_invalidate_measure( parent );
}

void xaml_uielement_invalidate_measure( struct xaml_uielement *elem )
{
    struct xaml_window *win;
    struct xaml_uielement *cur = elem;
    if (elem_perf_enabled())
    {
        g_layout_perf.inv_measure_cnt++;
        if (elem && elem->obj.runtime_class_name)
            lstrcpynW( g_layout_perf.last_inv_class, elem->obj.runtime_class_name, ARRAY_SIZE( g_layout_perf.last_inv_class ) );
    }
    while (cur) { cur->measure_dirty = TRUE; cur->arrange_dirty = TRUE; cur->render_dirty = TRUE; cur = cur->parent; }
    win = xaml_get_current_window();
    if (win && win->activated)
        xaml_window_schedule_render( win, TRUE );
}

void xaml_uielement_invalidate_arrange( struct xaml_uielement *elem )
{
    struct xaml_window *win;
    struct xaml_uielement *cur = elem;
    if (elem_perf_enabled())
    {
        g_layout_perf.inv_arrange_cnt++;
        if (elem && elem->obj.runtime_class_name)
            lstrcpynW( g_layout_perf.last_inv_class, elem->obj.runtime_class_name, ARRAY_SIZE( g_layout_perf.last_inv_class ) );
    }
    while (cur) { cur->arrange_dirty = TRUE; cur->render_dirty = TRUE; cur = cur->parent; }
    win = xaml_get_current_window();
    if (win && win->activated)
        xaml_window_schedule_render( win, TRUE );
}

void xaml_uielement_invalidate_visual( struct xaml_uielement *elem )
{
    struct xaml_window *win;
    struct xaml_uielement *cur = elem;
    while (cur) { cur->render_dirty = TRUE; cur = cur->parent; }
    win = xaml_get_current_window();
    if (win && win->activated)
        xaml_window_schedule_render( win, FALSE );
}

static UINT32 uie_default_get_children_count( struct xaml_uielement *elem )
{
    return elem ? elem->children_count : 0;
}

static struct xaml_uielement *uie_default_get_child( struct xaml_uielement *elem, UINT32 idx )
{
    if (!elem || idx >= elem->children_count) return NULL;
    return elem->children[idx];
}

static HRESULT uie_default_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    UINT32 i, count = uie_chain_get_children_count( elem );
    Size max_sz = { 0.0f, 0.0f };

    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( elem, i );
        if (ch)
        {
            IUIElement_Measure( &ch->IUIElement_iface, avail );
            if (ch->desired_size.Width > max_sz.Width) max_sz.Width = ch->desired_size.Width;
            if (ch->desired_size.Height > max_sz.Height) max_sz.Height = ch->desired_size.Height;
        }
    }
    *desired = max_sz;
    return S_OK;
}

static HRESULT uie_default_arrange( struct xaml_uielement *elem, Rect final_rect, Size *render_sz )
{
    UINT32 i, count = uie_chain_get_children_count( elem );
    Rect child_rc = { 0.0f, 0.0f, final_rect.Width, final_rect.Height };

    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( elem, i );
        if (ch) IUIElement_Arrange( &ch->IUIElement_iface, child_rc );
    }
    render_sz->Width = final_rect.Width;
    render_sz->Height = final_rect.Height;
    return S_OK;
}

static HRESULT uie_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_uielement *u = CONTAINING_RECORD( o, struct xaml_uielement, obj );
    if (IsEqualGUID( r, &IID_IUIElement ))          { *out = &u->IUIElement_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement2 ))         { *out = &u->IUIElement2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement3 ))         { *out = &u->IUIElement3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement4 ))         { *out = &u->IUIElement4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement5 ))         { *out = &u->IUIElement5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement7 ))         { *out = &u->IUIElement7_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement8 ))         { *out = &u->IUIElement8_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement9 ))         { *out = &u->IUIElement9_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElement10 ))        { *out = &u->IUIElement10_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementOverrides ))  { *out = &u->IUIElementOverrides_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementOverrides7 )) { *out = &u->IUIElementOverrides7_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementOverrides8 )) { *out = &u->IUIElementOverrides8_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementOverrides9 )) { *out = &u->IUIElementOverrides9_iface; return S_OK; }
    if (IsEqualGUID( r, &IID___x_ABI_CWindows_CUI_CComposition_CIAnimationObject )) { *out = &u->IAnimationObject_iface; return S_OK; }
    if (IsEqualGUID( r, &IID___x_ABI_CWindows_CUI_CComposition_CIVisualElement )) { *out = &u->IVisualElement_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void uie_free_deferred_entry( struct xaml_deferred_xbf *de )
{
    if (!de) return;
    free( de->name );
    if (de->blob) xbf_shared_blob_release( de->blob );
    if (de->connector) IComponentConnector_Release( de->connector );
    if (de->binding_connector) IComponentConnector_Release( de->binding_connector );
}

HRESULT xaml_uielement_add_deferred_xbf( struct xaml_uielement *parent, const WCHAR *name,
                                         struct xbf_shared_blob *blob, UINT32 stream_idx,
                                         UINT32 insert_index,
                                         IComponentConnector *connector, IComponentConnector *binding_connector,
                                         IInspectable *templated_parent )
{
    struct xaml_deferred_xbf *de = NULL;
    UINT32 i;
    if (!parent || !name || !*name || !blob) return E_INVALIDARG;
    for (i = 0; i < parent->deferred_xbf_count; i++)
    {
        if (parent->deferred_xbf[i].name && !wcscmp( parent->deferred_xbf[i].name, name ))
        {
            de = &parent->deferred_xbf[i];
            uie_free_deferred_entry( de );
            break;
        }
    }
    if (!de)
    {
        if (parent->deferred_xbf_count >= parent->deferred_xbf_capacity)
        {
            UINT32 nc = parent->deferred_xbf_capacity ? parent->deferred_xbf_capacity * 2 : 4;
            struct xaml_deferred_xbf *arr = realloc( parent->deferred_xbf, nc * sizeof(*arr) );
            if (!arr) return E_OUTOFMEMORY;
            parent->deferred_xbf = arr;
            parent->deferred_xbf_capacity = nc;
        }
        de = &parent->deferred_xbf[parent->deferred_xbf_count++];
    }
    memset( de, 0, sizeof(*de) );
    de->name = wcsdup( name );
    de->blob = blob;
    xbf_shared_blob_addref( blob );
    de->stream_idx = stream_idx;
    de->insert_index = insert_index;
    de->connector = connector;
    if (connector) IComponentConnector_AddRef( connector );
    de->binding_connector = binding_connector;
    if (binding_connector) IComponentConnector_AddRef( binding_connector );
    de->templated_parent = templated_parent;
    return S_OK;
}

static void uie_attach_realized_child( struct xaml_uielement *parent, struct xaml_uielement *child, UINT32 insert_index )
{
    IPanel *panel = NULL;
    IUserControl *uc = NULL;
    IBorder *border = NULL;
    IContentControl *cc = NULL;
    IUIElement *ch_uie = NULL;

    if (!parent || !child) return;
    IInspectable_QueryInterface( child->obj.outer, &IID_IUIElement, (void **)&ch_uie );
    if (SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IPanel, (void **)&panel )) && panel)
    {
        IVector_UIElement *children = NULL;
        if (SUCCEEDED(IPanel_get_Children( panel, &children )) && children)
        {
            if (ch_uie)
            {
                UINT32 cur_sz = 0;
                IVector_UIElement_get_Size( children, &cur_sz );
                if (insert_index < cur_sz)
                    IVector_UIElement_InsertAt( children, insert_index, ch_uie );
                else
                    IVector_UIElement_Append( children, ch_uie );
            }
            IVector_UIElement_Release( children );
            IPanel_Release( panel );
            if (ch_uie) IUIElement_Release( ch_uie );
            return;
        }
        IPanel_Release( panel );
    }
    if (ch_uie && SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IUserControl, (void **)&uc )) && uc)
    {
        IUserControl_put_Content( uc, ch_uie );
        IUserControl_Release( uc );
        IUIElement_Release( ch_uie );
        return;
    }
    if (ch_uie && SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IBorder, (void **)&border )) && border)
    {
        IBorder_put_Child( border, ch_uie );
        IBorder_Release( border );
        IUIElement_Release( ch_uie );
        return;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IContentControl, (void **)&cc )) && cc)
    {
        IContentControl_put_Content( cc, child->obj.outer );
        IContentControl_Release( cc );
        if (ch_uie) IUIElement_Release( ch_uie );
        return;
    }
    if (ch_uie) IUIElement_Release( ch_uie );
    xaml_uielement_add_child( parent, child );
}

static void uie_detach_child_from_parent( struct xaml_uielement *parent, struct xaml_uielement *child )
{
    IPanel *panel = NULL;
    IUserControl *uc = NULL;
    IBorder *border = NULL;
    IContentControl *cc = NULL;
    IUIElement *ch_uie = NULL;

    if (!parent || !child) return;
    IInspectable_QueryInterface( child->obj.outer, &IID_IUIElement, (void **)&ch_uie );
    if (ch_uie && SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IPanel, (void **)&panel )) && panel)
    {
        IVector_UIElement *children = NULL;
        if (SUCCEEDED(IPanel_get_Children( panel, &children )) && children)
        {
            UINT32 idx = 0;
            BOOLEAN found = FALSE;
            if (SUCCEEDED(IVector_UIElement_IndexOf( children, ch_uie, &idx, &found )) && found)
                IVector_UIElement_RemoveAt( children, idx );
            IVector_UIElement_Release( children );
        }
        IPanel_Release( panel );
    }
    else if (SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IUserControl, (void **)&uc )) && uc)
    {
        IUIElement *cur = NULL;
        if (SUCCEEDED(IUserControl_get_Content( uc, &cur )) && cur)
        {
            if (xaml_uielement_from_inspectable( (IInspectable *)cur ) == child)
                IUserControl_put_Content( uc, NULL );
            IUIElement_Release( cur );
        }
        IUserControl_Release( uc );
    }
    else if (SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IBorder, (void **)&border )) && border)
    {
        IUIElement *cur = NULL;
        if (SUCCEEDED(IBorder_get_Child( border, &cur )) && cur)
        {
            if (xaml_uielement_from_inspectable( (IInspectable *)cur ) == child)
                IBorder_put_Child( border, NULL );
            IUIElement_Release( cur );
        }
        IBorder_Release( border );
    }
    else if (SUCCEEDED(IInspectable_QueryInterface( parent->obj.outer, &IID_IContentControl, (void **)&cc )) && cc)
    {
        IInspectable *cur = NULL;
        if (SUCCEEDED(IContentControl_get_Content( cc, &cur )) && cur)
        {
            if (xaml_uielement_from_inspectable( cur ) == child)
                IContentControl_put_Content( cc, NULL );
            IInspectable_Release( cur );
        }
        IContentControl_Release( cc );
    }
    if (ch_uie) IUIElement_Release( ch_uie );
    if (child->parent == parent)
        xaml_uielement_remove_child( parent, child );
}

UINT64 xaml_prop_bit_from_name( const WCHAR *name )
{
    if (!name || !*name) return 0;
    if (!wcscmp( name, L"Width" )) return XAML_PROP_WIDTH;
    if (!wcscmp( name, L"Height" )) return XAML_PROP_HEIGHT;
    if (!wcscmp( name, L"MinWidth" )) return XAML_PROP_MIN_WIDTH;
    if (!wcscmp( name, L"MaxWidth" )) return XAML_PROP_MAX_WIDTH;
    if (!wcscmp( name, L"MinHeight" )) return XAML_PROP_MIN_HEIGHT;
    if (!wcscmp( name, L"MaxHeight" )) return XAML_PROP_MAX_HEIGHT;
    if (!wcscmp( name, L"Margin" )) return XAML_PROP_MARGIN;
    if (!wcscmp( name, L"Padding" )) return XAML_PROP_PADDING;
    if (!wcscmp( name, L"HorizontalAlignment" )) return XAML_PROP_HALIGN;
    if (!wcscmp( name, L"VerticalAlignment" )) return XAML_PROP_VALIGN;
    if (!wcscmp( name, L"HorizontalContentAlignment" )) return XAML_PROP_HCONTENT_ALIGN;
    if (!wcscmp( name, L"VerticalContentAlignment" )) return XAML_PROP_VCONTENT_ALIGN;
    if (!wcscmp( name, L"Background" )) return XAML_PROP_BACKGROUND;
    if (!wcscmp( name, L"Foreground" )) return XAML_PROP_FOREGROUND;
    if (!wcscmp( name, L"BorderBrush" )) return XAML_PROP_BORDER_BRUSH;
    if (!wcscmp( name, L"BorderThickness" )) return XAML_PROP_BORDER_THICKNESS;
    if (!wcscmp( name, L"CornerRadius" )) return XAML_PROP_CORNER_RADIUS;
    if (!wcscmp( name, L"FontSize" )) return XAML_PROP_FONT_SIZE;
    if (!wcscmp( name, L"FontFamily" )) return XAML_PROP_FONT_FAMILY;
    if (!wcscmp( name, L"FontWeight" )) return XAML_PROP_FONT_WEIGHT;
    if (!wcscmp( name, L"FontStyle" )) return XAML_PROP_FONT_STYLE;
    if (!wcscmp( name, L"FontStretch" )) return XAML_PROP_FONT_STRETCH;
    if (!wcscmp( name, L"CharacterSpacing" )) return XAML_PROP_CHARACTER_SPACING;
    if (!wcscmp( name, L"Opacity" )) return XAML_PROP_OPACITY;
    if (!wcscmp( name, L"Visibility" )) return XAML_PROP_VISIBILITY;
    if (!wcscmp( name, L"IsHitTestVisible" )) return XAML_PROP_IS_HIT_TEST_VIS;
    if (!wcscmp( name, L"IsTabStop" )) return XAML_PROP_IS_TAB_STOP;
    if (!wcscmp( name, L"IsEnabled" )) return XAML_PROP_IS_ENABLED;
    if (!wcscmp( name, L"Template" )) return XAML_PROP_TEMPLATE;
    if (!wcscmp( name, L"TextAlignment" )) return XAML_PROP_TEXT_ALIGNMENT;
    if (!wcscmp( name, L"TextWrapping" )) return XAML_PROP_TEXT_WRAPPING;
    if (!wcscmp( name, L"TextTrimming" )) return XAML_PROP_TEXT_TRIMMING;
    if (!wcscmp( name, L"MaxLines" )) return XAML_PROP_MAX_LINES;
    if (!wcscmp( name, L"LineHeight" )) return XAML_PROP_LINE_HEIGHT;
    if (!wcscmp( name, L"HorizontalScrollMode" )) return XAML_PROP_H_SCROLL_MODE;
    if (!wcscmp( name, L"VerticalScrollMode" )) return XAML_PROP_V_SCROLL_MODE;
    if (!wcscmp( name, L"HorizontalScrollBarVisibility" )) return XAML_PROP_H_SB_VIS;
    if (!wcscmp( name, L"VerticalScrollBarVisibility" )) return XAML_PROP_V_SB_VIS;
    if (!wcscmp( name, L"Orientation" )) return XAML_PROP_ORIENTATION;
    if (!wcscmp( name, L"Spacing" )) return XAML_PROP_SPACING;
    if (!wcscmp( name, L"ContentTemplate" )) return XAML_PROP_CONTENT_TEMPLATE;
    if (!wcscmp( name, L"BackgroundSizing" )) return XAML_PROP_BACKGROUND_SIZING;
    if (!wcscmp( name, L"UseSystemFocusVisuals" )) return XAML_PROP_USE_SYS_FOCUS_VIS;
    if (!wcscmp( name, L"FocusVisualMargin" )) return XAML_PROP_FOCUS_VIS_MARGIN;
    return 0;
}

void xaml_fe_mark_prop_set( struct xaml_frameworkelement *fe, UINT64 bit )
{
    if (!fe || !bit) return;
    if (!fe->in_style_apply)
        fe->local_prop_mask |= bit;
    else if (!fe->in_implicit_style_apply)
        fe->explicit_style_prop_mask |= bit;
}

static void uie_mark_prop_set( struct xaml_uielement *u, UINT64 bit )
{
    struct xaml_frameworkelement *fe;
    if (!u || !bit) return;
    fe = xaml_frameworkelement_from_inspectable( u->obj.outer );
    if (fe) xaml_fe_mark_prop_set( fe, bit );
}

static void uie_destroy( struct xaml_object *o )
{
    struct xaml_uielement *u = CONTAINING_RECORD( o, struct xaml_uielement, obj );
    UINT32 ui;
    xaml_input_on_element_destroyed( u );
    xaml_uielement_clear_children( u );
    free( u->children );
    for (ui = 0; ui < u->unloaded_count; ui++)
        IInspectable_Release( u->unloaded_children[ui]->obj.outer );
    free( u->unloaded_children );
    for (ui = 0; ui < u->deferred_xbf_count; ui++)
        uie_free_deferred_entry( &u->deferred_xbf[ui] );
    free( u->deferred_xbf );
    if (u->access_key) WindowsDeleteString( u->access_key );
    if (u->render_transform) IInspectable_Release( u->render_transform );
    if (u->clip) IInspectable_Release( u->clip );
    if (u->projection) IInspectable_Release( u->projection );
    if (u->transitions) IInspectable_Release( u->transitions );
    if (u->keyboard_accelerators) IInspectable_Release( u->keyboard_accelerators );
    if (u->visual) __x_ABI_CWindows_CUI_CComposition_CIVisual_Release( u->visual );
    if (u->child_visual) __x_ABI_CWindows_CUI_CComposition_CIVisual_Release( u->child_visual );
    if (u->xaml_root) IXamlRoot_Release( u->xaml_root );
    xaml_event_list_destroy( &u->ev_key_up );
    xaml_event_list_destroy( &u->ev_key_down );
    xaml_event_list_destroy( &u->ev_got_focus );
    xaml_event_list_destroy( &u->ev_lost_focus );
    xaml_event_list_destroy( &u->ev_getting_focus );
    xaml_event_list_destroy( &u->ev_losing_focus );
    xaml_event_list_destroy( &u->ev_pointer_pressed );
    xaml_event_list_destroy( &u->ev_pointer_moved );
    xaml_event_list_destroy( &u->ev_pointer_released );
    xaml_event_list_destroy( &u->ev_pointer_entered );
    xaml_event_list_destroy( &u->ev_pointer_exited );
    xaml_event_list_destroy( &u->ev_pointer_wheel_changed );
    xaml_event_list_destroy( &u->ev_tapped );
    xaml_event_list_destroy( &u->ev_double_tapped );
    xaml_event_list_destroy( &u->ev_right_tapped );
    xaml_event_list_destroy( &u->ev_holding );
}

static HRESULT uie_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_uielement *u = CONTAINING_RECORD( o, struct xaml_uielement, obj );
    if (!wcscmp( name, L"Opacity" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { u->opacity = d; uie_mark_prop_set( u, XAML_PROP_OPACITY ); xaml_uielement_invalidate_visual( u ); return S_OK; }
    }
    else if (!wcscmp( name, L"Visibility" ))
    {
        HSTRING s = NULL;
        INT32 i32;
        boolean bv;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            u->visibility = (b && !_wcsicmp( b, L"Collapsed" )) ? Visibility_Collapsed : Visibility_Visible;
            WindowsDeleteString( s );
            uie_mark_prop_set( u, XAML_PROP_VISIBILITY );
            xaml_uielement_invalidate_measure( u );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_boolean( val, &bv ))) { u->visibility = bv ? Visibility_Visible : Visibility_Collapsed; uie_mark_prop_set( u, XAML_PROP_VISIBILITY ); xaml_uielement_invalidate_measure( u ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { u->visibility = (Visibility)i32; uie_mark_prop_set( u, XAML_PROP_VISIBILITY ); xaml_uielement_invalidate_measure( u ); return S_OK; }
    }
    else if (!wcscmp( name, L"IsHitTestVisible" ))
    {
        boolean b;
        if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { u->is_hit_test_visible = b; uie_mark_prop_set( u, XAML_PROP_IS_HIT_TEST_VIS ); return S_OK; }
    }
    else if (!wcscmp( name, L"UseLayoutRounding" ))
    {
        boolean b;
        if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { u->use_layout_rounding = b; return S_OK; }
    }
    else if (!wcscmp( name, L"Clip" ))
    {
        if (u->clip) IInspectable_Release( u->clip );
        u->clip = val;
        if (val) IInspectable_AddRef( val );
        xaml_uielement_invalidate_visual( u );
        return S_OK;
    }
    return E_NOTIMPL;
}

static HRESULT uie_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_uielement *u = CONTAINING_RECORD( o, struct xaml_uielement, obj );
    if (!wcscmp( name, L"Opacity" )) return xaml_box_double( u->opacity, val );
    if (!wcscmp( name, L"Visibility" )) return xaml_box_int32( u->visibility, val );
    if (!wcscmp( name, L"IsHitTestVisible" )) return xaml_box_boolean( u->is_hit_test_visible, val );
    return E_NOTIMPL;
}

static void uie_on_dp_changed( struct xaml_object *o, struct xaml_dp *dp, IInspectable *old_v, IInspectable *new_v )
{
    struct xaml_uielement *u = CONTAINING_RECORD( o, struct xaml_uielement, obj );
    if (!dp) return;
    if (dp->id == XAML_DP_UIE_OPACITY) { xaml_unbox_double( new_v, &u->opacity ); uie_mark_prop_set( u, XAML_PROP_OPACITY ); xaml_uielement_invalidate_visual( u ); }
    else if (dp->id == XAML_DP_UIE_VISIBILITY)
    {
        INT32 v = 0;
        boolean bv = FALSE;
        if (SUCCEEDED(xaml_unbox_boolean( new_v, &bv )))
        {
            u->visibility = bv ? Visibility_Visible : Visibility_Collapsed;
            uie_mark_prop_set( u, XAML_PROP_VISIBILITY );
            xaml_uielement_invalidate_measure( u );
        }
        else if (SUCCEEDED(xaml_unbox_int32( new_v, &v )))
        {
            u->visibility = (Visibility)v;
            uie_mark_prop_set( u, XAML_PROP_VISIBILITY );
            xaml_uielement_invalidate_measure( u );
        }
    }
    else if (dp->id == XAML_DP_UIE_IS_HIT_TEST_VISIBLE) { xaml_unbox_boolean( new_v, &u->is_hit_test_visible ); uie_mark_prop_set( u, XAML_PROP_IS_HIT_TEST_VIS ); }
    else if (dp->id == XAML_DP_UIE_CLIP)
    {
        if (u->clip) IInspectable_Release( u->clip );
        u->clip = new_v;
        if (new_v) IInspectable_AddRef( new_v );
        xaml_uielement_invalidate_visual( u );
    }
}

const struct xaml_vtable_hooks xaml_uielement_hooks =
{
    &xaml_dependency_object_hooks,
    uie_qi, uie_destroy,
    uie_default_measure, uie_default_arrange,
    NULL, NULL,
    uie_default_get_children_count, uie_default_get_child,
    uie_set_prop, uie_get_prop, NULL, uie_on_dp_changed,
};

/* Primary IUIElement vtable */
DEFINE_XAML_IINSPECTABLE( uie, IUIElement, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie_get_DesiredSize( IUIElement *i, Size *v ) { *v = impl_from_IUIElement( i )->desired_size; return S_OK; }
static HRESULT WINAPI uie_get_AllowDrop( IUIElement *i, boolean *v ) { *v = impl_from_IUIElement( i )->allow_drop; return S_OK; }
static HRESULT WINAPI uie_put_AllowDrop( IUIElement *i, boolean v ) { impl_from_IUIElement( i )->allow_drop = v; return S_OK; }
static HRESULT WINAPI uie_get_Opacity( IUIElement *i, DOUBLE *v ) { *v = impl_from_IUIElement( i )->opacity; return S_OK; }
static HRESULT WINAPI uie_put_Opacity( IUIElement *i, DOUBLE v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); u->opacity = v; uie_mark_prop_set( u, XAML_PROP_OPACITY ); xaml_uielement_invalidate_visual( u ); xaml_object_notify_property_changed( &u->obj, L"Opacity" ); return S_OK; }
static HRESULT WINAPI uie_get_Clip( IUIElement *i, IRectangleGeometry **v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); *v = (IRectangleGeometry *)u->clip; if (*v) IInspectable_AddRef( u->clip ); return S_OK; }
static HRESULT WINAPI uie_put_Clip( IUIElement *i, IRectangleGeometry *v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); if (u->clip) IInspectable_Release( u->clip ); u->clip = (IInspectable *)v; if (v) IInspectable_AddRef( u->clip ); return S_OK; }
static HRESULT WINAPI uie_get_RenderTransform( IUIElement *i, ITransform **v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); *v = (ITransform *)u->render_transform; if (*v) IInspectable_AddRef( u->render_transform ); return S_OK; }
static HRESULT WINAPI uie_put_RenderTransform( IUIElement *i, ITransform *v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); if (u->render_transform) IInspectable_Release( u->render_transform ); u->render_transform = (IInspectable *)v; if (v) IInspectable_AddRef( u->render_transform ); return S_OK; }
static HRESULT WINAPI uie_get_Projection( IUIElement *i, IProjection **v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); *v = (IProjection *)u->projection; if (*v) IInspectable_AddRef( u->projection ); return S_OK; }
static HRESULT WINAPI uie_put_Projection( IUIElement *i, IProjection *v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); if (u->projection) IInspectable_Release( u->projection ); u->projection = (IInspectable *)v; if (v) IInspectable_AddRef( u->projection ); return S_OK; }
static HRESULT WINAPI uie_get_RenderTransformOrigin( IUIElement *i, Point *v ) { *v = impl_from_IUIElement( i )->render_transform_origin; return S_OK; }
static HRESULT WINAPI uie_put_RenderTransformOrigin( IUIElement *i, Point v ) { impl_from_IUIElement( i )->render_transform_origin = v; return S_OK; }
static HRESULT WINAPI uie_get_IsHitTestVisible( IUIElement *i, boolean *v ) { *v = impl_from_IUIElement( i )->is_hit_test_visible; return S_OK; }
static HRESULT WINAPI uie_put_IsHitTestVisible( IUIElement *i, boolean v ) { struct xaml_uielement *u = impl_from_IUIElement( i ); u->is_hit_test_visible = v; uie_mark_prop_set( u, XAML_PROP_IS_HIT_TEST_VIS ); return S_OK; }
static HRESULT WINAPI uie_get_Visibility( IUIElement *i, Visibility *v ) { *v = impl_from_IUIElement( i )->visibility; return S_OK; }
static HRESULT WINAPI uie_put_Visibility( IUIElement *i, Visibility v )
{
    struct xaml_uielement *u = impl_from_IUIElement( i );
    u->visibility = v; uie_mark_prop_set( u, XAML_PROP_VISIBILITY ); xaml_uielement_invalidate_measure( u ); xaml_object_notify_property_changed( &u->obj, L"Visibility" ); return S_OK;
}
static HRESULT WINAPI uie_get_RenderSize( IUIElement *i, Size *v ) { *v = impl_from_IUIElement( i )->render_size; return S_OK; }
static HRESULT WINAPI uie_get_UseLayoutRounding( IUIElement *i, boolean *v ) { *v = impl_from_IUIElement( i )->use_layout_rounding; return S_OK; }
static HRESULT WINAPI uie_put_UseLayoutRounding( IUIElement *i, boolean v ) { impl_from_IUIElement( i )->use_layout_rounding = v; return S_OK; }
static HRESULT WINAPI uie_get_Transitions( IUIElement *i, __x_ABI_CWindows_CUI_CXaml_CMedia_CAnimation_CITransitionCollection **v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); *v = (__x_ABI_CWindows_CUI_CXaml_CMedia_CAnimation_CITransitionCollection *)u->transitions; if (*v) IInspectable_AddRef( u->transitions ); return S_OK; }
static HRESULT WINAPI uie_put_Transitions( IUIElement *i, __x_ABI_CWindows_CUI_CXaml_CMedia_CAnimation_CITransitionCollection *v )
{ struct xaml_uielement *u = impl_from_IUIElement( i ); if (u->transitions) IInspectable_Release( u->transitions ); u->transitions = (IInspectable *)v; if (v) IInspectable_AddRef( u->transitions ); return S_OK; }
static HRESULT WINAPI uie_get_CacheMode( IUIElement *i, ICacheMode **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI uie_put_CacheMode( IUIElement *i, ICacheMode *v ) { return S_OK; }
static HRESULT WINAPI uie_get_IsTapEnabled( IUIElement *i, boolean *v ) { *v = impl_from_IUIElement( i )->is_tap_enabled; return S_OK; }
static HRESULT WINAPI uie_put_IsTapEnabled( IUIElement *i, boolean v ) { impl_from_IUIElement( i )->is_tap_enabled = v; return S_OK; }
static HRESULT WINAPI uie_get_IsDoubleTapEnabled( IUIElement *i, boolean *v ) { *v = impl_from_IUIElement( i )->is_double_tap_enabled; return S_OK; }
static HRESULT WINAPI uie_put_IsDoubleTapEnabled( IUIElement *i, boolean v ) { impl_from_IUIElement( i )->is_double_tap_enabled = v; return S_OK; }
static HRESULT WINAPI uie_get_IsRightTapEnabled( IUIElement *i, boolean *v ) { *v = impl_from_IUIElement( i )->is_right_tap_enabled; return S_OK; }
static HRESULT WINAPI uie_put_IsRightTapEnabled( IUIElement *i, boolean v ) { impl_from_IUIElement( i )->is_right_tap_enabled = v; return S_OK; }
static HRESULT WINAPI uie_get_IsHoldingEnabled( IUIElement *i, boolean *v ) { *v = impl_from_IUIElement( i )->is_holding_enabled; return S_OK; }
static HRESULT WINAPI uie_put_IsHoldingEnabled( IUIElement *i, boolean v ) { impl_from_IUIElement( i )->is_holding_enabled = v; return S_OK; }
static HRESULT WINAPI uie_get_ManipulationMode( IUIElement *i, ManipulationModes *v ) { *v = impl_from_IUIElement( i )->manipulation_mode; return S_OK; }
static HRESULT WINAPI uie_put_ManipulationMode( IUIElement *i, ManipulationModes v ) { impl_from_IUIElement( i )->manipulation_mode = v; return S_OK; }
static HRESULT WINAPI uie_get_PointerCaptures( IUIElement *i, IInspectable **v ) { *v = NULL; return S_OK; }

static HRESULT WINAPI uie_add_KeyUp( IUIElement *i, IKeyEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_key_up, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_KeyUp( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_key_up, t ); }
static HRESULT WINAPI uie_add_KeyDown( IUIElement *i, IKeyEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_key_down, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_KeyDown( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_key_down, t ); }
static HRESULT WINAPI uie_add_GotFocus( IUIElement *i, IRoutedEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_got_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_GotFocus( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_got_focus, t ); }
static HRESULT WINAPI uie_add_LostFocus( IUIElement *i, IRoutedEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_lost_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_LostFocus( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_lost_focus, t ); }
static HRESULT WINAPI uie_add_DragEnter( IUIElement *i, IDragEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_DragEnter( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_DragLeave( IUIElement *i, IDragEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_DragLeave( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_DragOver( IUIElement *i, IDragEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_DragOver( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_Drop( IUIElement *i, IDragEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_Drop( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_PointerPressed( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_pointer_pressed, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_PointerPressed( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_pointer_pressed, t ); }
static HRESULT WINAPI uie_add_PointerMoved( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_pointer_moved, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_PointerMoved( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_pointer_moved, t ); }
static HRESULT WINAPI uie_add_PointerReleased( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_pointer_released, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_PointerReleased( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_pointer_released, t ); }
static HRESULT WINAPI uie_add_PointerEntered( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_pointer_entered, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_PointerEntered( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_pointer_entered, t ); }
static HRESULT WINAPI uie_add_PointerExited( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_pointer_exited, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_PointerExited( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_pointer_exited, t ); }
static HRESULT WINAPI uie_add_PointerCaptureLost( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_PointerCaptureLost( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_PointerCanceled( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_PointerCanceled( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_PointerWheelChanged( IUIElement *i, IPointerEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_pointer_wheel_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_PointerWheelChanged( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_pointer_wheel_changed, t ); }
static HRESULT WINAPI uie_add_Tapped( IUIElement *i, ITappedEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_tapped, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_Tapped( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_tapped, t ); }
static HRESULT WINAPI uie_add_DoubleTapped( IUIElement *i, IDoubleTappedEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_double_tapped, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_DoubleTapped( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_double_tapped, t ); }
static HRESULT WINAPI uie_add_Holding( IUIElement *i, IHoldingEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_holding, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_Holding( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_holding, t ); }
static HRESULT WINAPI uie_add_RightTapped( IUIElement *i, IRightTappedEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IUIElement( i )->ev_right_tapped, (IUnknown *)h, t ); }
static HRESULT WINAPI uie_remove_RightTapped( IUIElement *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IUIElement( i )->ev_right_tapped, t ); }
static HRESULT WINAPI uie_add_ManipulationStarting( IUIElement *i, IManipulationStartingEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_ManipulationStarting( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_ManipulationInertiaStarting( IUIElement *i, IManipulationInertiaStartingEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_ManipulationInertiaStarting( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_ManipulationStarted( IUIElement *i, IManipulationStartedEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_ManipulationStarted( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_ManipulationDelta( IUIElement *i, IManipulationDeltaEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_ManipulationDelta( IUIElement *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI uie_add_ManipulationCompleted( IUIElement *i, IManipulationCompletedEventHandler *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI uie_remove_ManipulationCompleted( IUIElement *i, EventRegistrationToken t ) { return S_OK; }

static FLOAT clamp_dim( FLOAT val, DOUBLE min_v, DOUBLE max_v )
{
    if (!isnan( max_v ) && val > (FLOAT)max_v) val = (FLOAT)max_v;
    if (!isnan( min_v ) && val < (FLOAT)min_v) val = (FLOAT)min_v;
    if (val < 0.0f) val = 0.0f;
    return val;
}

static HRESULT WINAPI uie_Measure( IUIElement *iface, Size available_size )
{
    struct xaml_uielement *u = impl_from_IUIElement( iface );
    struct xaml_frameworkelement *fe = xaml_fe_from_ui( u );
    Size inner_avail = available_size;
    Size desired = { 0.0f, 0.0f };
    FLOAT mx = 0.0f, my = 0.0f;
    IFrameworkElementOverrides *ov = NULL;
    BOOL perf = elem_perf_enabled();
    INT64 mt0 = 0;

    if (perf) g_layout_perf.measure_calls++;
    if (!u->measure_dirty && u->available_size.Width == available_size.Width && u->available_size.Height == available_size.Height)
    {
        if (perf) g_layout_perf.measure_hits++;
        return S_OK;
    }
    if (perf)
    {
        if (g_layout_perf.measure_depth == 0) mt0 = elem_perf_now_us();
        g_layout_perf.measure_depth++;
    }
    u->available_size = available_size;
    if (u->visibility == Visibility_Collapsed)
    {
        u->desired_size.Width = 0.0f;
        u->desired_size.Height = 0.0f;
        u->measure_dirty = FALSE;
        if (perf) { g_layout_perf.measure_depth--; if (g_layout_perf.measure_depth == 0) g_layout_perf.measure_us += elem_perf_now_us() - mt0; }
        return S_OK;
    }

    if (fe)
    {
        if (u->obj.is_control)
        {
            IControl *ctrl = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( u->obj.outer, &IID_IControl, (void **)&ctrl )) && ctrl)
            {
                boolean applied = FALSE;
                IControl_ApplyTemplate( ctrl, &applied );
                IControl_Release( ctrl );
            }
        }
        mx = (FLOAT)(fe->margin.Left + fe->margin.Right);
        my = (FLOAT)(fe->margin.Top + fe->margin.Bottom);
        if (!isinf( inner_avail.Width ))  inner_avail.Width = inner_avail.Width > mx ? inner_avail.Width - mx : 0.0f;
        if (!isinf( inner_avail.Height )) inner_avail.Height = inner_avail.Height > my ? inner_avail.Height - my : 0.0f;
        if (!isnan( fe->width ))  inner_avail.Width = (FLOAT)fe->width;
        if (!isnan( fe->height )) inner_avail.Height = (FLOAT)fe->height;
        inner_avail.Width = clamp_dim( inner_avail.Width, fe->min_width, fe->max_width );
        inner_avail.Height = clamp_dim( inner_avail.Height, fe->min_height, fe->max_height );
    }

    if (SUCCEEDED(xaml_object_qi_outer( &u->obj, &IID_IFrameworkElementOverrides, (void **)&ov )) && ov)
    {
        HRESULT ohr = IFrameworkElementOverrides_MeasureOverride( ov, inner_avail, &desired );
        IFrameworkElementOverrides_Release( ov );
        if (FAILED(ohr))
        {
            const struct xaml_vtable_hooks *h;
            for (h = u->obj.hooks; h; h = h->base)
            {
                if (h->measure) { h->measure( u, inner_avail, &desired ); break; }
            }
        }
    }
    else
    {
        const struct xaml_vtable_hooks *h;
        for (h = u->obj.hooks; h; h = h->base)
        {
            if (h->measure) { h->measure( u, inner_avail, &desired ); break; }
        }
    }

    if (fe)
    {
        if (!isnan( fe->width ))  desired.Width = (FLOAT)fe->width;
        if (!isnan( fe->height )) desired.Height = (FLOAT)fe->height;
        desired.Width = clamp_dim( desired.Width, fe->min_width, fe->max_width ) + mx;
        desired.Height = clamp_dim( desired.Height, fe->min_height, fe->max_height ) + my;
    }

    if (!isinf( available_size.Width ) && desired.Width > available_size.Width)   desired.Width = available_size.Width;
    if (!isinf( available_size.Height ) && desired.Height > available_size.Height) desired.Height = available_size.Height;

    u->desired_size = desired;
    u->measure_dirty = FALSE;
    if (perf) { g_layout_perf.measure_depth--; if (g_layout_perf.measure_depth == 0) g_layout_perf.measure_us += elem_perf_now_us() - mt0; }
    return S_OK;
}

static HRESULT WINAPI uie_Arrange( IUIElement *iface, Rect final_rect )
{
    struct xaml_uielement *u = impl_from_IUIElement( iface );
    struct xaml_frameworkelement *fe = xaml_fe_from_ui( u );
    Size prev_size = u->render_size;
    Size arrange_sz = { final_rect.Width, final_rect.Height };
    Size actual_sz = { 0.0f, 0.0f };
    Rect slot = final_rect;
    IFrameworkElementOverrides *ov = NULL;
    BOOL perf = elem_perf_enabled();
    INT64 at0 = 0;

    if (perf) g_layout_perf.arrange_calls++;
    if (!u->arrange_dirty && !u->measure_dirty && u->has_arrange_cache &&
        u->last_arrange_rect.X == final_rect.X && u->last_arrange_rect.Y == final_rect.Y &&
        u->last_arrange_rect.Width == final_rect.Width && u->last_arrange_rect.Height == final_rect.Height)
    {
        if (perf) g_layout_perf.arrange_hits++;
        return S_OK;
    }
    if (perf)
    {
        if (g_layout_perf.arrange_depth == 0) at0 = elem_perf_now_us();
        g_layout_perf.arrange_depth++;
    }
    u->last_arrange_rect = final_rect;
    u->has_arrange_cache = TRUE;

    if (u->visibility == Visibility_Collapsed)
    {
        u->final_rect.X = final_rect.X;
        u->final_rect.Y = final_rect.Y;
        u->final_rect.Width = 0.0f;
        u->final_rect.Height = 0.0f;
        u->render_size.Width = 0.0f;
        u->render_size.Height = 0.0f;
        u->arrange_dirty = FALSE;
        if (perf) { g_layout_perf.arrange_depth--; if (g_layout_perf.arrange_depth == 0) g_layout_perf.arrange_us += elem_perf_now_us() - at0; }
        return S_OK;
    }

    if (fe)
    {
        FLOAT mx = (FLOAT)(fe->margin.Left + fe->margin.Right);
        FLOAT my = (FLOAT)(fe->margin.Top + fe->margin.Bottom);
        FLOAT avail_w = final_rect.Width > mx ? final_rect.Width - mx : 0.0f;
        FLOAT avail_h = final_rect.Height > my ? final_rect.Height - my : 0.0f;
        FLOAT des_w = u->desired_size.Width > mx ? u->desired_size.Width - mx : 0.0f;
        FLOAT des_h = u->desired_size.Height > my ? u->desired_size.Height - my : 0.0f;

        arrange_sz.Width = (fe->halign == HorizontalAlignment_Stretch && isnan( fe->width )) ? avail_w : des_w;
        arrange_sz.Height = (fe->valign == VerticalAlignment_Stretch && isnan( fe->height )) ? avail_h : des_h;
        if (!isnan( fe->width ))  arrange_sz.Width = (FLOAT)fe->width;
        if (!isnan( fe->height )) arrange_sz.Height = (FLOAT)fe->height;
        arrange_sz.Width = clamp_dim( arrange_sz.Width, fe->min_width, fe->max_width );
        arrange_sz.Height = clamp_dim( arrange_sz.Height, fe->min_height, fe->max_height );

        slot.X = final_rect.X + (FLOAT)fe->margin.Left;
        slot.Y = final_rect.Y + (FLOAT)fe->margin.Top;
        if (fe->halign == HorizontalAlignment_Center)
            slot.X += fmaxf( 0.0f, (avail_w - arrange_sz.Width) * 0.5f );
        else if (fe->halign == HorizontalAlignment_Right)
            slot.X += fmaxf( 0.0f, avail_w - arrange_sz.Width );
        else if (fe->halign == HorizontalAlignment_Stretch && arrange_sz.Width < avail_w)
            slot.X += (avail_w - arrange_sz.Width) * 0.5f;
        if (fe->valign == VerticalAlignment_Center)
            slot.Y += fmaxf( 0.0f, (avail_h - arrange_sz.Height) * 0.5f );
        else if (fe->valign == VerticalAlignment_Bottom)
            slot.Y += fmaxf( 0.0f, avail_h - arrange_sz.Height );
        else if (fe->valign == VerticalAlignment_Stretch && arrange_sz.Height < avail_h)
            slot.Y += (avail_h - arrange_sz.Height) * 0.5f;
        slot.Width = arrange_sz.Width;
        slot.Height = arrange_sz.Height;
    }

    u->final_rect = slot;

    if (SUCCEEDED(xaml_object_qi_outer( &u->obj, &IID_IFrameworkElementOverrides, (void **)&ov )) && ov)
    {
        HRESULT ohr = IFrameworkElementOverrides_ArrangeOverride( ov, arrange_sz, &actual_sz );
        IFrameworkElementOverrides_Release( ov );
        if (FAILED(ohr))
        {
            const struct xaml_vtable_hooks *h;
            for (h = u->obj.hooks; h; h = h->base)
            {
                if (h->arrange) { h->arrange( u, slot, &actual_sz ); break; }
            }
        }
    }
    else
    {
        const struct xaml_vtable_hooks *h;
        for (h = u->obj.hooks; h; h = h->base)
        {
            if (h->arrange) { h->arrange( u, slot, &actual_sz ); break; }
        }
    }

    u->render_size = actual_sz;
    u->final_rect.Width = actual_sz.Width;
    u->final_rect.Height = actual_sz.Height;
    u->arrange_dirty = FALSE;
    if (u->visual)
    {
        struct __x_ABI_CWindows_CFoundation_CNumerics_CVector2 vsz = { actual_sz.Width, actual_sz.Height };
        __x_ABI_CWindows_CUI_CComposition_CIVisual_put_Size( u->visual, vsz );
    }

    if (fe && (prev_size.Width != actual_sz.Width || prev_size.Height != actual_sz.Height))
    {
        if (prev_size.Width != actual_sz.Width)
            xaml_object_notify_property_changed( &u->obj, L"ActualWidth" );
        if (prev_size.Height != actual_sz.Height)
            xaml_object_notify_property_changed( &u->obj, L"ActualHeight" );
        if (!list_empty( &fe->ev_size_changed.handlers ))
        {
            ISizeChangedEventArgs *args = create_size_changed_args( u->obj.outer, prev_size, actual_sz );
            if (args)
            {
                struct xaml_event_entry *e, *next;
                LIST_FOR_EACH_ENTRY_SAFE( e, next, &fe->ev_size_changed.handlers, struct xaml_event_entry, entry )
                {
                    ISizeChangedEventHandler *h = (ISizeChangedEventHandler *)e->handler;
                    if (h) ISizeChangedEventHandler_Invoke( h, u->obj.outer, args );
                }
                ISizeChangedEventArgs_Release( args );
            }
        }
    }
    if (perf) { g_layout_perf.arrange_depth--; if (g_layout_perf.arrange_depth == 0) g_layout_perf.arrange_us += elem_perf_now_us() - at0; }
    return S_OK;
}

void xaml_frameworkelement_sync_render_size( struct xaml_frameworkelement *fe, Size new_size );
void xaml_frameworkelement_sync_render_size( struct xaml_frameworkelement *fe, Size new_size )
{
    Size prev_size;
    if (!fe) return;
    prev_size = fe->ui.render_size;
    fe->ui.render_size = new_size;
    fe->ui.final_rect.Width = new_size.Width;
    fe->ui.final_rect.Height = new_size.Height;
    if (prev_size.Width != new_size.Width || prev_size.Height != new_size.Height)
    {
        if (prev_size.Width != new_size.Width)
            xaml_object_notify_property_changed( &fe->ui.obj, L"ActualWidth" );
        if (prev_size.Height != new_size.Height)
            xaml_object_notify_property_changed( &fe->ui.obj, L"ActualHeight" );
        if (!list_empty( &fe->ev_size_changed.handlers ))
        {
            ISizeChangedEventArgs *args = create_size_changed_args( fe->ui.obj.outer, prev_size, new_size );
            if (args)
            {
                struct xaml_event_entry *e, *next;
                LIST_FOR_EACH_ENTRY_SAFE( e, next, &fe->ev_size_changed.handlers, struct xaml_event_entry, entry )
                {
                    ISizeChangedEventHandler *h = (ISizeChangedEventHandler *)e->handler;
                    if (h) ISizeChangedEventHandler_Invoke( h, fe->ui.obj.outer, args );
                }
                ISizeChangedEventArgs_Release( args );
            }
        }
    }
}

static HRESULT WINAPI uie_CapturePointer( IUIElement *i, IPointer *p, boolean *res )
{
    BOOL ok = xaml_input_capture_pointer( impl_from_IUIElement( i ), p );
    if (res) *res = ok ? TRUE : FALSE;
    return S_OK;
}
static HRESULT WINAPI uie_ReleasePointerCapture( IUIElement *i, IPointer *p )
{
    xaml_input_release_pointer_capture( impl_from_IUIElement( i ), p );
    return S_OK;
}
static HRESULT WINAPI uie_ReleasePointerCaptures( IUIElement *i )
{
    xaml_input_release_pointer_captures( impl_from_IUIElement( i ) );
    return S_OK;
}
static HRESULT WINAPI uie_AddHandler( IUIElement *i, IRoutedEvent *ev, IInspectable *h, boolean too )
{
    return xaml_input_add_handler( impl_from_IUIElement( i ), ev, h, too );
}
static HRESULT WINAPI uie_RemoveHandler( IUIElement *i, IRoutedEvent *ev, IInspectable *h )
{
    return xaml_input_remove_handler( impl_from_IUIElement( i ), ev, h );
}
static void affine2d_mul( const DOUBLE a[6], const DOUBLE b[6], DOUBLE out[6] )
{
    DOUBLE r[6];
    r[0] = a[0] * b[0] + a[1] * b[2];
    r[1] = a[0] * b[1] + a[1] * b[3];
    r[2] = a[2] * b[0] + a[3] * b[2];
    r[3] = a[2] * b[1] + a[3] * b[3];
    r[4] = a[4] * b[0] + a[5] * b[2] + b[4];
    r[5] = a[4] * b[1] + a[5] * b[3] + b[5];
    memcpy( out, r, sizeof(r) );
}

static BOOL affine2d_invert( const DOUBLE m[6], DOUBLE inv[6] )
{
    DOUBLE det = m[0] * m[3] - m[1] * m[2];
    if (fabs( det ) < 1e-12) return FALSE;
    inv[0] =  m[3] / det;
    inv[1] = -m[1] / det;
    inv[2] = -m[2] / det;
    inv[3] =  m[0] / det;
    inv[4] = (m[2] * m[5] - m[3] * m[4]) / det;
    inv[5] = (m[1] * m[4] - m[0] * m[5]) / det;
    return TRUE;
}

static void uie_compute_window_matrix( struct xaml_uielement *elem, DOUBLE out[6] )
{
    struct xaml_uielement *chain[512];
    struct xaml_uielement *pop_children[32];
    DOUBLE pop_hx[32], pop_vy[32];
    UINT32 count = 0, pop_n, pi;
    struct xaml_uielement *cur = elem;

    out[0] = 1.0; out[1] = 0.0;
    out[2] = 0.0; out[3] = 1.0;
    out[4] = 0.0; out[5] = 0.0;
    if (!elem) return;

    pop_n = xaml_popup_collect_open( pop_children, pop_hx, pop_vy, ARRAY_SIZE( pop_children ) );

    while (cur && count < ARRAY_SIZE( chain ))
    {
        BOOL is_popup_root = FALSE;
        chain[count++] = cur;
        for (pi = 0; pi < pop_n; pi++)
        {
            if (cur == pop_children[pi])
            {
                out[4] = pop_hx[pi];
                out[5] = pop_vy[pi];
                is_popup_root = TRUE;
                break;
            }
        }
        if (is_popup_root) break;
        cur = cur->parent;
    }

    while (count > 0)
    {
        FLOAT fmat[6];
        DOUBLE dmat[6];
        cur = chain[--count];
        xaml_transform_compute_matrix( cur, fmat );
        dmat[0] = fmat[0]; dmat[1] = fmat[1];
        dmat[2] = fmat[2]; dmat[3] = fmat[3];
        dmat[4] = fmat[4]; dmat[5] = fmat[5];
        affine2d_mul( dmat, out, out );

        if (count > 0 && cur->obj.is_control && cur->obj.outer)
        {
            IScrollViewer *sv = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IScrollViewer, (void **)&sv )) && sv)
            {
                DOUBLE hoff = 0.0, voff = 0.0;
                IScrollViewer_get_HorizontalOffset( sv, &hoff );
                IScrollViewer_get_VerticalOffset( sv, &voff );
                IScrollViewer_Release( sv );
                if (hoff != 0.0 || voff != 0.0)
                {
                    DOUBLE sm[6] = { 1.0, 0.0, 0.0, 1.0, -hoff, -voff };
                    affine2d_mul( sm, out, out );
                }
            }
        }
    }
}

static HRESULT WINAPI uie_TransformToVisual( IUIElement *i, IUIElement *visual, IGeneralTransform **res )
{
    struct xaml_uielement *u = impl_from_IUIElement( i );
    struct xaml_uielement *v = visual ? xaml_uielement_from_inspectable( (IInspectable *)visual ) : NULL;
    DOUBLE mu[6], res_m[6];
    Matrix m = { 1.0, 0.0, 0.0, 1.0, 0.0, 0.0 };
    IMatrixTransform *mt = NULL;
    HRESULT hr;

    if (!res) return E_POINTER;
    *res = NULL;

    uie_compute_window_matrix( u, mu );
    if (v)
    {
        DOUBLE mv[6], inv_v[6];
        uie_compute_window_matrix( v, mv );
        if (affine2d_invert( mv, inv_v ))
            affine2d_mul( mu, inv_v, res_m );
        else
            memcpy( res_m, mu, sizeof(res_m) );
    }
    else
    {
        memcpy( res_m, mu, sizeof(res_m) );
    }

    m.M11 = res_m[0]; m.M12 = res_m[1];
    m.M21 = res_m[2]; m.M22 = res_m[3];
    m.OffsetX = res_m[4]; m.OffsetY = res_m[5];

    hr = xaml_media_create_matrix_transform( m, &mt );
    if (FAILED(hr)) return hr;
    hr = IMatrixTransform_QueryInterface( mt, &IID_IGeneralTransform, (void **)res );
    IMatrixTransform_Release( mt );
    return hr;
}
static HRESULT WINAPI uie_InvalidateMeasure( IUIElement *i ) { xaml_uielement_invalidate_measure( impl_from_IUIElement( i ) ); return S_OK; }
static HRESULT WINAPI uie_InvalidateArrange( IUIElement *i ) { xaml_uielement_invalidate_arrange( impl_from_IUIElement( i ) ); return S_OK; }
static HRESULT WINAPI uie_UpdateLayout( IUIElement *i )
{
    struct xaml_window *w = xaml_get_current_window();
    if (w) xaml_window_perform_layout( w );
    return S_OK;
}

static const IUIElementVtbl uie_vtbl =
{
    uie_QueryInterface, uie_AddRef, uie_Release, uie_GetIids, uie_GetRuntimeClassName, uie_GetTrustLevel,
    uie_get_DesiredSize, uie_get_AllowDrop, uie_put_AllowDrop, uie_get_Opacity, uie_put_Opacity,
    uie_get_Clip, uie_put_Clip, uie_get_RenderTransform, uie_put_RenderTransform,
    uie_get_Projection, uie_put_Projection, uie_get_RenderTransformOrigin, uie_put_RenderTransformOrigin,
    uie_get_IsHitTestVisible, uie_put_IsHitTestVisible, uie_get_Visibility, uie_put_Visibility,
    uie_get_RenderSize, uie_get_UseLayoutRounding, uie_put_UseLayoutRounding,
    uie_get_Transitions, uie_put_Transitions, uie_get_CacheMode, uie_put_CacheMode,
    uie_get_IsTapEnabled, uie_put_IsTapEnabled, uie_get_IsDoubleTapEnabled, uie_put_IsDoubleTapEnabled,
    uie_get_IsRightTapEnabled, uie_put_IsRightTapEnabled, uie_get_IsHoldingEnabled, uie_put_IsHoldingEnabled,
    uie_get_ManipulationMode, uie_put_ManipulationMode, uie_get_PointerCaptures,
    uie_add_KeyUp, uie_remove_KeyUp, uie_add_KeyDown, uie_remove_KeyDown,
    uie_add_GotFocus, uie_remove_GotFocus, uie_add_LostFocus, uie_remove_LostFocus,
    uie_add_DragEnter, uie_remove_DragEnter, uie_add_DragLeave, uie_remove_DragLeave,
    uie_add_DragOver, uie_remove_DragOver, uie_add_Drop, uie_remove_Drop,
    uie_add_PointerPressed, uie_remove_PointerPressed, uie_add_PointerMoved, uie_remove_PointerMoved,
    uie_add_PointerReleased, uie_remove_PointerReleased, uie_add_PointerEntered, uie_remove_PointerEntered,
    uie_add_PointerExited, uie_remove_PointerExited, uie_add_PointerCaptureLost, uie_remove_PointerCaptureLost,
    uie_add_PointerCanceled, uie_remove_PointerCanceled, uie_add_PointerWheelChanged, uie_remove_PointerWheelChanged,
    uie_add_Tapped, uie_remove_Tapped, uie_add_DoubleTapped, uie_remove_DoubleTapped,
    uie_add_Holding, uie_remove_Holding, uie_add_RightTapped, uie_remove_RightTapped,
    uie_add_ManipulationStarting, uie_remove_ManipulationStarting,
    uie_add_ManipulationInertiaStarting, uie_remove_ManipulationInertiaStarting,
    uie_add_ManipulationStarted, uie_remove_ManipulationStarted,
    uie_add_ManipulationDelta, uie_remove_ManipulationDelta,
    uie_add_ManipulationCompleted, uie_remove_ManipulationCompleted,
    uie_Measure, uie_Arrange, uie_CapturePointer, uie_ReleasePointerCapture, uie_ReleasePointerCaptures,
    uie_AddHandler, uie_RemoveHandler, uie_TransformToVisual,
    uie_InvalidateMeasure, uie_InvalidateArrange, uie_UpdateLayout,
};

/* ============================================================================
 * FrameworkElement Implementation
 * ============================================================================ */
static void fire_loading_tree_walk( struct xaml_uielement *root );
static void fire_loaded_tree_walk( struct xaml_uielement *root );

HRESULT xaml_frameworkelement_find_name_walk( struct xaml_uielement *root, const WCHAR *name, IInspectable **out )
{
    struct xaml_frameworkelement *fe;
    UINT32 i, count;

    if (!root || !name || !*name || !out) return E_INVALIDARG;
    *out = NULL;

    fe = xaml_frameworkelement_from_inspectable( root->obj.outer );
    if (fe && fe->name)
    {
        const WCHAR *n = WindowsGetStringRawBuffer( fe->name, NULL );
        if (n && !wcscmp( n, name ))
        {
            *out = root->obj.outer;
            IInspectable_AddRef( *out );
            return S_OK;
        }
    }

    count = uie_chain_get_children_count( root );
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( root, i );
        if (ch && SUCCEEDED(xaml_frameworkelement_find_name_walk( ch, name, out )) && *out)
            return S_OK;
    }

    /* Check unloaded x:Load children: calling FindName re-realizes them into their parent */
    for (i = 0; i < root->unloaded_count; i++)
    {
        struct xaml_uielement *uch = root->unloaded_children[i];
        if (uch && SUCCEEDED(xaml_frameworkelement_find_name_walk( uch, name, out )) && *out)
        {
            if (i + 1 < root->unloaded_count)
                memmove( &root->unloaded_children[i], &root->unloaded_children[i + 1],
                         (root->unloaded_count - i - 1) * sizeof(*root->unloaded_children) );
            root->unloaded_count--;
            uie_attach_realized_child( root, uch, ~0u );
            IInspectable_Release( uch->obj.outer );
            return S_OK;
        }
    }

    /* Check lazy XBF DeferredElement entries: calling FindName realizes on demand.
     * Keep the descriptor intact so repeated UnloadObject -> FindName (x:Load) cycles work. */
    for (i = 0; i < root->deferred_xbf_count; i++)
    {
        if (root->deferred_xbf[i].name && !wcscmp( root->deferred_xbf[i].name, name ))
        {
            struct xbf_shared_blob *blob = root->deferred_xbf[i].blob;
            UINT32 stream_idx = root->deferred_xbf[i].stream_idx;
            UINT32 insert_index = root->deferred_xbf[i].insert_index;
            IInspectable *tp = root->deferred_xbf[i].templated_parent;
            IComponentConnector *conn = root->deferred_xbf[i].connector;
            IComponentConnector *bconn = root->deferred_xbf[i].binding_connector;
            IInspectable *realized = NULL;
            if (blob) xbf_shared_blob_addref( blob );
            if (conn) IComponentConnector_AddRef( conn );
            if (bconn) IComponentConnector_AddRef( bconn );
            if (SUCCEEDED(xbf_instantiate_deferred_element( blob, stream_idx, tp, conn, bconn,
                                                            root->obj.outer, &realized )) && realized)
            {
                struct xaml_uielement *ru = xaml_uielement_from_inspectable( realized );
                if (ru)
                {
                    struct xaml_frameworkelement *rfe = xaml_fe_from_ui( root );
                    uie_attach_realized_child( root, ru, insert_index );
                    if (rfe && rfe->is_loading_fired)
                        fire_loading_tree_walk( ru );
                    if (rfe && rfe->is_loaded)
                        fire_loaded_tree_walk( ru );
                }
                *out = realized;
            }
            if (bconn) IComponentConnector_Release( bconn );
            if (conn) IComponentConnector_Release( conn );
            if (blob) xbf_shared_blob_release( blob );
            if (*out) return S_OK;
            break;
        }
    }
    return S_OK;
}

static void fire_loading_single( struct xaml_uielement *root, struct xaml_frameworkelement *fe )
{
    if (!fe || fe->is_loading_fired) return;
    fe->is_loading_fired = TRUE;
    if (!list_empty( &fe->ev_loading.handlers ))
    {
        struct xaml_event_entry *e, *next;
        IFrameworkElement *sender_fe = NULL;
        IInspectable_QueryInterface( root->obj.outer, &IID_IFrameworkElement, (void **)&sender_fe );
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &fe->ev_loading.handlers, struct xaml_event_entry, entry )
        {
            __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_IInspectable *cb =
                (__FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_IInspectable *)e->handler;
            if (cb)
                __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_IInspectable_Invoke(
                    cb, sender_fe ? sender_fe : &fe->IFrameworkElement_iface, NULL );
        }
        if (sender_fe) IFrameworkElement_Release( sender_fe );
    }
}

static void fire_loading_tree_walk( struct xaml_uielement *root )
{
    struct xaml_frameworkelement *fe;
    UINT32 i, count;

    if (!root) return;
    fe = xaml_fe_from_ui( root );
    fire_loading_single( root, fe );

    count = uie_chain_get_children_count( root );
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( root, i );
        if (ch) fire_loading_tree_walk( ch );
    }
}

void xaml_frameworkelement_fire_loading_tree( struct xaml_uielement *root )
{
    BOOL perf = elem_perf_enabled();
    INT64 t0 = perf ? elem_perf_now_us() : 0;
    if (perf) memset( &g_layout_perf, 0, sizeof(g_layout_perf) );
    fire_loading_tree_walk( root );
    if (perf) g_layout_perf.loading_us = elem_perf_now_us() - t0;
}

static void fire_loaded_tree_walk( struct xaml_uielement *root )
{
    struct xaml_frameworkelement *fe;
    UINT32 i, count;

    if (!root) return;
    fe = xaml_fe_from_ui( root );
    fire_loading_single( root, fe );
    if (fe && !fe->is_loaded)
    {
        fe->is_loaded = TRUE;
        xaml_object_evaluate_bindings( &root->obj, NULL );
        if (!list_empty( &fe->ev_loaded.handlers ))
        {
            IRoutedEventArgs *args = create_routed_args( root->obj.outer );
            if (args)
            {
                struct xaml_event_entry *e, *next;
                LIST_FOR_EACH_ENTRY_SAFE( e, next, &fe->ev_loaded.handlers, struct xaml_event_entry, entry )
                {
                    IRoutedEventHandler *cb = (IRoutedEventHandler *)e->handler;
                    if (cb) IRoutedEventHandler_Invoke( cb, root->obj.outer, args );
                }
                IRoutedEventArgs_Release( args );
            }
        }
    }

    count = uie_chain_get_children_count( root );
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( root, i );
        if (ch) fire_loaded_tree_walk( ch );
    }
}

void xaml_frameworkelement_fire_loaded_tree( struct xaml_uielement *root )
{
    BOOL perf = elem_perf_enabled();
    INT64 t0 = perf ? elem_perf_now_us() : 0;
    fire_loaded_tree_walk( root );
    if (perf) g_layout_perf.loaded_us = elem_perf_now_us() - t0;
}

static HRESULT fe_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_frameworkelement *fe = CONTAINING_RECORD( o, struct xaml_frameworkelement, ui.obj );
    if (IsEqualGUID( r, &IID_IFrameworkElement ))           { *out = &fe->IFrameworkElement_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElement2 ))          { *out = &fe->IFrameworkElement2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElement3 ))          { *out = &fe->IFrameworkElement3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElement4 ))          { *out = &fe->IFrameworkElement4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElement6 ))          { *out = &fe->IFrameworkElement6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElement7 ))          { *out = &fe->IFrameworkElement7_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementOverrides ))  { *out = &fe->IFrameworkElementOverrides_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementOverrides2 )) { *out = &fe->IFrameworkElementOverrides2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementProtected7 )) { *out = &fe->IFrameworkElementProtected7_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void fe_destroy( struct xaml_object *o )
{
    struct xaml_frameworkelement *fe = CONTAINING_RECORD( o, struct xaml_frameworkelement, ui.obj );
    if (fe->name) WindowsDeleteString( fe->name );
    if (fe->language) WindowsDeleteString( fe->language );
    if (fe->tag) IInspectable_Release( fe->tag );
    if (fe->style) IStyle_Release( fe->style );
    if (fe->resources) IResourceDictionary_Release( fe->resources );
    if (fe->visual_state_groups) IVector_VisualStateGroup_Release( fe->visual_state_groups );
    if (fe->data_context) IInspectable_Release( fe->data_context );
    xaml_event_list_destroy( &fe->ev_loaded );
    xaml_event_list_destroy( &fe->ev_unloaded );
    xaml_event_list_destroy( &fe->ev_size_changed );
    xaml_event_list_destroy( &fe->ev_layout_updated );
    xaml_event_list_destroy( &fe->ev_data_context_changed );
    xaml_event_list_destroy( &fe->ev_loading );
    xaml_event_list_destroy( &fe->ev_actual_theme_changed );
    xaml_event_list_destroy( &fe->ev_effective_viewport_changed );
}

static HRESULT fe_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_frameworkelement *fe = CONTAINING_RECORD( o, struct xaml_frameworkelement, ui.obj );
    DOUBLE d;
    Thickness th;
    HSTRING s = NULL;

    if (!wcscmp( name, L"Width" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { fe->width = d; xaml_fe_mark_prop_set( fe, XAML_PROP_WIDTH ); xaml_uielement_invalidate_measure( &fe->ui ); return S_OK; }
    if (!wcscmp( name, L"Height" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { fe->height = d; xaml_fe_mark_prop_set( fe, XAML_PROP_HEIGHT ); xaml_uielement_invalidate_measure( &fe->ui ); return S_OK; }
    if (!wcscmp( name, L"MinWidth" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { fe->min_width = d; xaml_fe_mark_prop_set( fe, XAML_PROP_MIN_WIDTH ); xaml_uielement_invalidate_measure( &fe->ui ); return S_OK; }
    if (!wcscmp( name, L"MaxWidth" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { fe->max_width = d; xaml_fe_mark_prop_set( fe, XAML_PROP_MAX_WIDTH ); xaml_uielement_invalidate_measure( &fe->ui ); return S_OK; }
    if (!wcscmp( name, L"MinHeight" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { fe->min_height = d; xaml_fe_mark_prop_set( fe, XAML_PROP_MIN_HEIGHT ); xaml_uielement_invalidate_measure( &fe->ui ); return S_OK; }
    if (!wcscmp( name, L"MaxHeight" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { fe->max_height = d; xaml_fe_mark_prop_set( fe, XAML_PROP_MAX_HEIGHT ); xaml_uielement_invalidate_measure( &fe->ui ); return S_OK; }
    if (!wcscmp( name, L"Margin" ) && SUCCEEDED(xaml_unbox_thickness( val, &th ))) { fe->margin = th; xaml_fe_mark_prop_set( fe, XAML_PROP_MARGIN ); xaml_uielement_invalidate_measure( &fe->ui ); return S_OK; }
    if (!wcscmp( name, L"Name" ) && SUCCEEDED(xaml_unbox_string( val, &s )))
    {
        if (fe->name) WindowsDeleteString( fe->name );
        fe->name = s;
        return S_OK;
    }
    if (!wcscmp( name, L"Tag" ))
    {
        if (fe->tag) IInspectable_Release( fe->tag );
        fe->tag = val; if (val) IInspectable_AddRef( val );
        return S_OK;
    }
    if (!wcscmp( name, L"DataContext" ))
    {
        xaml_frameworkelement_set_data_context_internal( fe, val );
        return S_OK;
    }
    if (!wcscmp( name, L"Style" ) && val)
    {
        IStyle *st = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStyle, (void **)&st )))
        {
            if (fe->style) IStyle_Release( fe->style );
            fe->style = st;
            xaml_frameworkelement_apply_style( fe, st );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Resources" ) && val)
    {
        IResourceDictionary *rd = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IResourceDictionary, (void **)&rd )))
        {
            if (fe->resources) IResourceDictionary_Release( fe->resources );
            fe->resources = rd;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"HorizontalAlignment" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (!_wcsicmp( b, L"Left" )) fe->halign = HorizontalAlignment_Left;
            else if (!_wcsicmp( b, L"Center" )) fe->halign = HorizontalAlignment_Center;
            else if (!_wcsicmp( b, L"Right" )) fe->halign = HorizontalAlignment_Right;
            else fe->halign = HorizontalAlignment_Stretch;
            WindowsDeleteString( s );
            xaml_fe_mark_prop_set( fe, XAML_PROP_HALIGN );
            xaml_uielement_invalidate_arrange( &fe->ui );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { fe->halign = (HorizontalAlignment)i32; xaml_fe_mark_prop_set( fe, XAML_PROP_HALIGN ); xaml_uielement_invalidate_arrange( &fe->ui ); return S_OK; }
    }
    if (!wcscmp( name, L"VerticalAlignment" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (!_wcsicmp( b, L"Top" )) fe->valign = VerticalAlignment_Top;
            else if (!_wcsicmp( b, L"Center" )) fe->valign = VerticalAlignment_Center;
            else if (!_wcsicmp( b, L"Bottom" )) fe->valign = VerticalAlignment_Bottom;
            else fe->valign = VerticalAlignment_Stretch;
            WindowsDeleteString( s );
            xaml_fe_mark_prop_set( fe, XAML_PROP_VALIGN );
            xaml_uielement_invalidate_arrange( &fe->ui );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { fe->valign = (VerticalAlignment)i32; xaml_fe_mark_prop_set( fe, XAML_PROP_VALIGN ); xaml_uielement_invalidate_arrange( &fe->ui ); return S_OK; }
    }
    if (!wcscmp( name, L"RequestedTheme" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            ElementTheme th = ElementTheme_Default;
            if (b && !_wcsicmp( b, L"Light" )) th = ElementTheme_Light;
            else if (b && !_wcsicmp( b, L"Dark" )) th = ElementTheme_Dark;
            WindowsDeleteString( s );
            IFrameworkElement2_put_RequestedTheme( &fe->IFrameworkElement2_iface, th );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 )))
        {
            IFrameworkElement2_put_RequestedTheme( &fe->IFrameworkElement2_iface, (ElementTheme)i32 );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}

static HRESULT fe_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_frameworkelement *fe = CONTAINING_RECORD( o, struct xaml_frameworkelement, ui.obj );
    if (!wcscmp( name, L"ActualWidth" )) return xaml_box_double( (DOUBLE)fe->ui.render_size.Width, val );
    if (!wcscmp( name, L"ActualHeight" )) return xaml_box_double( (DOUBLE)fe->ui.render_size.Height, val );
    if (!wcscmp( name, L"Width" )) return xaml_box_double( fe->width, val );
    if (!wcscmp( name, L"Height" )) return xaml_box_double( fe->height, val );
    if (!wcscmp( name, L"MinWidth" )) return xaml_box_double( fe->min_width, val );
    if (!wcscmp( name, L"MaxWidth" )) return xaml_box_double( fe->max_width, val );
    if (!wcscmp( name, L"MinHeight" )) return xaml_box_double( fe->min_height, val );
    if (!wcscmp( name, L"MaxHeight" )) return xaml_box_double( fe->max_height, val );
    if (!wcscmp( name, L"Name" )) return xaml_box_hstring( fe->name, val );
    if (!wcscmp( name, L"Margin" )) return xaml_box_thickness( fe->margin, val );
    if (!wcscmp( name, L"HorizontalAlignment" )) return xaml_box_int32( (INT32)fe->halign, val );
    if (!wcscmp( name, L"VerticalAlignment" )) return xaml_box_int32( (INT32)fe->valign, val );
    if (!wcscmp( name, L"RequestedTheme" )) return xaml_box_int32( (INT32)fe->requested_theme, val );
    if (!wcscmp( name, L"ActualTheme" )) return xaml_box_int32( (INT32)xaml_frameworkelement_get_actual_theme( fe ), val );
    if (!wcscmp( name, L"Tag" ))
    {
        *val = fe->tag;
        if (*val) IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"DataContext" ))
    {
        *val = fe->data_context;
        if (*val) IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"Resources" ))
    {
        if (!fe->resources) xaml_resource_dictionary_create( NULL, NULL, &fe->resources );
        *val = (IInspectable *)fe->resources;
        if (*val) IInspectable_AddRef( *val );
        return S_OK;
    }
    return E_NOTIMPL;
}

static void fe_on_dp_changed( struct xaml_object *o, struct xaml_dp *dp, IInspectable *old_v, IInspectable *new_v )
{
    struct xaml_frameworkelement *fe = CONTAINING_RECORD( o, struct xaml_frameworkelement, ui.obj );
    if (!dp) return;
    switch (dp->id)
    {
    case XAML_DP_FE_WIDTH: xaml_unbox_double( new_v, &fe->width ); xaml_fe_mark_prop_set( fe, XAML_PROP_WIDTH ); xaml_uielement_invalidate_measure( &fe->ui ); break;
    case XAML_DP_FE_HEIGHT: xaml_unbox_double( new_v, &fe->height ); xaml_fe_mark_prop_set( fe, XAML_PROP_HEIGHT ); xaml_uielement_invalidate_measure( &fe->ui ); break;
    case XAML_DP_FE_MIN_WIDTH: xaml_unbox_double( new_v, &fe->min_width ); xaml_fe_mark_prop_set( fe, XAML_PROP_MIN_WIDTH ); xaml_uielement_invalidate_measure( &fe->ui ); break;
    case XAML_DP_FE_MAX_WIDTH: xaml_unbox_double( new_v, &fe->max_width ); xaml_fe_mark_prop_set( fe, XAML_PROP_MAX_WIDTH ); xaml_uielement_invalidate_measure( &fe->ui ); break;
    case XAML_DP_FE_MIN_HEIGHT: xaml_unbox_double( new_v, &fe->min_height ); xaml_fe_mark_prop_set( fe, XAML_PROP_MIN_HEIGHT ); xaml_uielement_invalidate_measure( &fe->ui ); break;
    case XAML_DP_FE_MAX_HEIGHT: xaml_unbox_double( new_v, &fe->max_height ); xaml_fe_mark_prop_set( fe, XAML_PROP_MAX_HEIGHT ); xaml_uielement_invalidate_measure( &fe->ui ); break;
    case XAML_DP_FE_MARGIN: xaml_unbox_thickness( new_v, &fe->margin ); xaml_fe_mark_prop_set( fe, XAML_PROP_MARGIN ); xaml_uielement_invalidate_measure( &fe->ui ); break;
    case XAML_DP_FE_HORIZONTAL_ALIGNMENT: { INT32 v = 0; if (SUCCEEDED(xaml_unbox_int32( new_v, &v ))) { fe->halign = (HorizontalAlignment)v; xaml_fe_mark_prop_set( fe, XAML_PROP_HALIGN ); xaml_uielement_invalidate_arrange( &fe->ui ); } break; }
    case XAML_DP_FE_VERTICAL_ALIGNMENT: { INT32 v = 0; if (SUCCEEDED(xaml_unbox_int32( new_v, &v ))) { fe->valign = (VerticalAlignment)v; xaml_fe_mark_prop_set( fe, XAML_PROP_VALIGN ); xaml_uielement_invalidate_arrange( &fe->ui ); } break; }
    case XAML_DP_FE_REQUESTED_THEME: { INT32 v = 0; if (SUCCEEDED(xaml_unbox_int32( new_v, &v ))) IFrameworkElement2_put_RequestedTheme( &fe->IFrameworkElement2_iface, (ElementTheme)v ); break; }
    case XAML_DP_FE_STYLE:
    {
        IStyle *st = NULL;
        if (new_v && SUCCEEDED(IInspectable_QueryInterface( new_v, &IID_IStyle, (void **)&st )) && st)
        {
            if (fe->style != st)
            {
                if (fe->style) IStyle_Release( fe->style );
                fe->style = st;
                IStyle_AddRef( st );
                xaml_frameworkelement_apply_style( fe, st );
            }
            IStyle_Release( st );
        }
        break;
    }
    default: break;
    }
}

const struct xaml_vtable_hooks xaml_frameworkelement_hooks =
{
    &xaml_uielement_hooks,
    fe_qi, fe_destroy,
    NULL, NULL, NULL, NULL, NULL, NULL,
    fe_set_prop, fe_get_prop, NULL, fe_on_dp_changed,
};

/* Primary IFrameworkElement vtable */
DEFINE_XAML_IINSPECTABLE( fe, IFrameworkElement, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe_get_Triggers( IFrameworkElement *i, IVector_TriggerBase **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI fe_get_Resources( IFrameworkElement *i, IResourceDictionary **v )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i );
    if (!v) return E_POINTER;
    if (!impl->resources) xaml_resource_dictionary_create( NULL, NULL, &impl->resources );
    *v = impl->resources;
    if (*v) IResourceDictionary_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI fe_put_Resources( IFrameworkElement *i, IResourceDictionary *v )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i );
    if (impl->resources) IResourceDictionary_Release( impl->resources );
    impl->resources = v;
    if (v) IResourceDictionary_AddRef( v );
    return S_OK;
}
static HRESULT WINAPI fe_get_Tag( IFrameworkElement *i, IInspectable **v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); *v = impl->tag; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI fe_put_Tag( IFrameworkElement *i, IInspectable *v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); if (impl->tag) IInspectable_Release( impl->tag ); impl->tag = v; if (v) IInspectable_AddRef( v ); xaml_object_notify_property_changed( &impl->ui.obj, L"Tag" ); return S_OK; }
static HRESULT WINAPI fe_get_Language( IFrameworkElement *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_IFrameworkElement( i )->language, v ); }
static HRESULT WINAPI fe_put_Language( IFrameworkElement *i, HSTRING v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); if (impl->language) WindowsDeleteString( impl->language ); impl->language = NULL; return v ? WindowsDuplicateString( v, &impl->language ) : S_OK; }
static HRESULT WINAPI fe_get_ActualWidth( IFrameworkElement *i, DOUBLE *v )
{ *v = (DOUBLE)impl_from_IFrameworkElement( i )->ui.render_size.Width; return S_OK; }
static HRESULT WINAPI fe_get_ActualHeight( IFrameworkElement *i, DOUBLE *v )
{ *v = (DOUBLE)impl_from_IFrameworkElement( i )->ui.render_size.Height; return S_OK; }
static HRESULT WINAPI fe_get_Width( IFrameworkElement *i, DOUBLE *v ) { *v = impl_from_IFrameworkElement( i )->width; return S_OK; }
static HRESULT WINAPI fe_put_Width( IFrameworkElement *i, DOUBLE v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->width = v; xaml_fe_mark_prop_set( impl, XAML_PROP_WIDTH ); xaml_uielement_invalidate_measure( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"Width" ); return S_OK; }
static HRESULT WINAPI fe_get_Height( IFrameworkElement *i, DOUBLE *v ) { *v = impl_from_IFrameworkElement( i )->height; return S_OK; }
static HRESULT WINAPI fe_put_Height( IFrameworkElement *i, DOUBLE v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->height = v; xaml_fe_mark_prop_set( impl, XAML_PROP_HEIGHT ); xaml_uielement_invalidate_measure( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"Height" ); return S_OK; }
static HRESULT WINAPI fe_get_MinWidth( IFrameworkElement *i, DOUBLE *v ) { *v = impl_from_IFrameworkElement( i )->min_width; return S_OK; }
static HRESULT WINAPI fe_put_MinWidth( IFrameworkElement *i, DOUBLE v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->min_width = v; xaml_fe_mark_prop_set( impl, XAML_PROP_MIN_WIDTH ); xaml_uielement_invalidate_measure( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"MinWidth" ); return S_OK; }
static HRESULT WINAPI fe_get_MaxWidth( IFrameworkElement *i, DOUBLE *v ) { *v = impl_from_IFrameworkElement( i )->max_width; return S_OK; }
static HRESULT WINAPI fe_put_MaxWidth( IFrameworkElement *i, DOUBLE v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->max_width = v; xaml_fe_mark_prop_set( impl, XAML_PROP_MAX_WIDTH ); xaml_uielement_invalidate_measure( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"MaxWidth" ); return S_OK; }
static HRESULT WINAPI fe_get_MinHeight( IFrameworkElement *i, DOUBLE *v ) { *v = impl_from_IFrameworkElement( i )->min_height; return S_OK; }
static HRESULT WINAPI fe_put_MinHeight( IFrameworkElement *i, DOUBLE v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->min_height = v; xaml_fe_mark_prop_set( impl, XAML_PROP_MIN_HEIGHT ); xaml_uielement_invalidate_measure( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"MinHeight" ); return S_OK; }
static HRESULT WINAPI fe_get_MaxHeight( IFrameworkElement *i, DOUBLE *v ) { *v = impl_from_IFrameworkElement( i )->max_height; return S_OK; }
static HRESULT WINAPI fe_put_MaxHeight( IFrameworkElement *i, DOUBLE v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->max_height = v; xaml_fe_mark_prop_set( impl, XAML_PROP_MAX_HEIGHT ); xaml_uielement_invalidate_measure( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"MaxHeight" ); return S_OK; }
static HRESULT WINAPI fe_get_HorizontalAlignment( IFrameworkElement *i, HorizontalAlignment *v ) { *v = impl_from_IFrameworkElement( i )->halign; return S_OK; }
static HRESULT WINAPI fe_put_HorizontalAlignment( IFrameworkElement *i, HorizontalAlignment v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->halign = v; xaml_fe_mark_prop_set( impl, XAML_PROP_HALIGN ); xaml_uielement_invalidate_arrange( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"HorizontalAlignment" ); return S_OK; }
static HRESULT WINAPI fe_get_VerticalAlignment( IFrameworkElement *i, VerticalAlignment *v ) { *v = impl_from_IFrameworkElement( i )->valign; return S_OK; }
static HRESULT WINAPI fe_put_VerticalAlignment( IFrameworkElement *i, VerticalAlignment v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->valign = v; xaml_fe_mark_prop_set( impl, XAML_PROP_VALIGN ); xaml_uielement_invalidate_arrange( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"VerticalAlignment" ); return S_OK; }
static HRESULT WINAPI fe_get_Margin( IFrameworkElement *i, Thickness *v ) { *v = impl_from_IFrameworkElement( i )->margin; return S_OK; }
static HRESULT WINAPI fe_put_Margin( IFrameworkElement *i, Thickness v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); impl->margin = v; xaml_fe_mark_prop_set( impl, XAML_PROP_MARGIN ); xaml_uielement_invalidate_measure( &impl->ui ); xaml_object_notify_property_changed( &impl->ui.obj, L"Margin" ); return S_OK; }
static HRESULT WINAPI fe_get_Name( IFrameworkElement *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_IFrameworkElement( i )->name, v ); }
static HRESULT WINAPI fe_put_Name( IFrameworkElement *i, HSTRING v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); if (impl->name) WindowsDeleteString( impl->name ); impl->name = NULL; return v ? WindowsDuplicateString( v, &impl->name ) : S_OK; }
static HRESULT WINAPI fe_get_BaseUri( IFrameworkElement *i, IUriRuntimeClass **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI fe_get_DataContext( IFrameworkElement *i, IInspectable **v )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i );
    struct xaml_uielement *cur = &impl->ui;
    *v = NULL;
    while (cur)
    {
        struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( cur->obj.outer );
        if (fe && fe->data_context) { *v = fe->data_context; IInspectable_AddRef( *v ); return S_OK; }
        cur = cur->parent;
    }
    return S_OK;
}
static HRESULT WINAPI fe_put_DataContext( IFrameworkElement *i, IInspectable *v )
{ xaml_frameworkelement_set_data_context_internal( impl_from_IFrameworkElement( i ), v ); return S_OK; }
static HRESULT WINAPI fe_get_Style( IFrameworkElement *i, IStyle **v )
{ struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i ); *v = impl->style; if (*v) IStyle_AddRef( *v ); return S_OK; }
static HRESULT WINAPI fe_put_Style( IFrameworkElement *i, IStyle *v )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i );
    if (impl->style) IStyle_Release( impl->style );
    impl->style = v;
    if (v) { IStyle_AddRef( v ); xaml_frameworkelement_apply_style( impl, v ); }
    return S_OK;
}
static HRESULT WINAPI fe_get_Parent( IFrameworkElement *i, IDependencyObject **v )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i );
    *v = impl->ui.parent ? &impl->ui.parent->obj.IDependencyObject_iface : NULL;
    if (*v) IDependencyObject_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI fe_get_FlowDirection( IFrameworkElement *i, FlowDirection *v ) { *v = impl_from_IFrameworkElement( i )->flow_direction; return S_OK; }
static HRESULT WINAPI fe_put_FlowDirection( IFrameworkElement *i, FlowDirection v ) { impl_from_IFrameworkElement( i )->flow_direction = v; return S_OK; }
static HRESULT WINAPI fe_add_Loaded( IFrameworkElement *i, IRoutedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IFrameworkElement( i )->ev_loaded, (IUnknown *)h, t ); }
static HRESULT WINAPI fe_remove_Loaded( IFrameworkElement *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IFrameworkElement( i )->ev_loaded, t ); }
static HRESULT WINAPI fe_add_Unloaded( IFrameworkElement *i, IRoutedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IFrameworkElement( i )->ev_unloaded, (IUnknown *)h, t ); }
static HRESULT WINAPI fe_remove_Unloaded( IFrameworkElement *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IFrameworkElement( i )->ev_unloaded, t ); }
static HRESULT WINAPI fe_add_SizeChanged( IFrameworkElement *i, ISizeChangedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IFrameworkElement( i )->ev_size_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI fe_remove_SizeChanged( IFrameworkElement *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IFrameworkElement( i )->ev_size_changed, t ); }
static HRESULT WINAPI fe_add_LayoutUpdated( IFrameworkElement *i, IEventHandler_IInspectable *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IFrameworkElement( i )->ev_layout_updated, (IUnknown *)h, t ); }
static HRESULT WINAPI fe_remove_LayoutUpdated( IFrameworkElement *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IFrameworkElement( i )->ev_layout_updated, t ); }
static HRESULT WINAPI fe_FindName( IFrameworkElement *i, HSTRING name, IInspectable **res )
{
    const WCHAR *buf = WindowsGetStringRawBuffer( name, NULL );
    if (!res) return E_POINTER;
    *res = NULL;
    if (!buf || !*buf) return S_OK;
    return xaml_frameworkelement_find_name_walk( &impl_from_IFrameworkElement( i )->ui, buf, res );
}
static HRESULT WINAPI fe_SetBinding( IFrameworkElement *i, IDependencyProperty *dp, IBindingBase *b )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElement( i );
    IBindingOperationsStatics *bo = NULL;
    HRESULT hr = S_OK;
    if (SUCCEEDED(IActivationFactory_QueryInterface( binding_operations_factory, &IID_IBindingOperationsStatics, (void **)&bo )))
    {
        hr = IBindingOperationsStatics_SetBinding( bo, &impl->ui.obj.IDependencyObject_iface, dp, b );
        IBindingOperationsStatics_Release( bo );
    }
    return hr;
}

static const IFrameworkElementVtbl fe_vtbl =
{
    fe_QueryInterface, fe_AddRef, fe_Release, fe_GetIids, fe_GetRuntimeClassName, fe_GetTrustLevel,
    fe_get_Triggers, fe_get_Resources, fe_put_Resources, fe_get_Tag, fe_put_Tag,
    fe_get_Language, fe_put_Language, fe_get_ActualWidth, fe_get_ActualHeight,
    fe_get_Width, fe_put_Width, fe_get_Height, fe_put_Height,
    fe_get_MinWidth, fe_put_MinWidth, fe_get_MaxWidth, fe_put_MaxWidth,
    fe_get_MinHeight, fe_put_MinHeight, fe_get_MaxHeight, fe_put_MaxHeight,
    fe_get_HorizontalAlignment, fe_put_HorizontalAlignment, fe_get_VerticalAlignment, fe_put_VerticalAlignment,
    fe_get_Margin, fe_put_Margin, fe_get_Name, fe_put_Name, fe_get_BaseUri,
    fe_get_DataContext, fe_put_DataContext, fe_get_Style, fe_put_Style,
    fe_get_Parent, fe_get_FlowDirection, fe_put_FlowDirection,
    fe_add_Loaded, fe_remove_Loaded, fe_add_Unloaded, fe_remove_Unloaded,
    fe_add_SizeChanged, fe_remove_SizeChanged, fe_add_LayoutUpdated, fe_remove_LayoutUpdated,
    fe_FindName, fe_SetBinding,
};

/* IFrameworkElementOverrides default implementation delegates to xaml_vtable_hooks */
DEFINE_XAML_IINSPECTABLE( fe_ov, IFrameworkElementOverrides, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe_ov_MeasureOverride( IFrameworkElementOverrides *iface, Size avail, Size *result )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElementOverrides( iface );
    const struct xaml_vtable_hooks *h;
    if (!result) return E_POINTER;
    result->Width = 0.0f; result->Height = 0.0f;
    for (h = impl->ui.obj.hooks; h; h = h->base)
    {
        if (h->measure) return h->measure( &impl->ui, avail, result );
    }
    return S_OK;
}
static HRESULT WINAPI fe_ov_ArrangeOverride( IFrameworkElementOverrides *iface, Size final_sz, Size *result )
{
    struct xaml_frameworkelement *impl = impl_from_IFrameworkElementOverrides( iface );
    const struct xaml_vtable_hooks *h;
    Rect rc = { impl->ui.final_rect.X, impl->ui.final_rect.Y, final_sz.Width, final_sz.Height };
    if (!result) return E_POINTER;
    *result = final_sz;
    for (h = impl->ui.obj.hooks; h; h = h->base)
    {
        if (h->arrange) return h->arrange( &impl->ui, rc, result );
    }
    return S_OK;
}
static HRESULT WINAPI fe_ov_OnApplyTemplate( IFrameworkElementOverrides *iface ) { return S_OK; }
static const IFrameworkElementOverridesVtbl fe_ov_vtbl =
{ fe_ov_QueryInterface, fe_ov_AddRef, fe_ov_Release, fe_ov_GetIids, fe_ov_GetRuntimeClassName, fe_ov_GetTrustLevel, fe_ov_MeasureOverride, fe_ov_ArrangeOverride, fe_ov_OnApplyTemplate };

DEFINE_XAML_IINSPECTABLE( uie2, IUIElement2, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie2_get_CompositeMode( __x_ABI_CWindows_CUI_CXaml_CIUIElement2 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CElementCompositeMode *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IUIElement2( This )->composite_mode;
    return S_OK;
}
static HRESULT WINAPI uie2_put_CompositeMode( __x_ABI_CWindows_CUI_CXaml_CIUIElement2 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CElementCompositeMode value )
{
    impl_from_IUIElement2( This )->composite_mode = value;
    return S_OK;
}
static HRESULT WINAPI uie2_CancelDirectManipulations( __x_ABI_CWindows_CUI_CXaml_CIUIElement2 *This, boolean *result )
{
    return S_OK;
}
static const IUIElement2Vtbl uie2_vtbl =
{
    uie2_QueryInterface,
    uie2_AddRef,
    uie2_Release,
    uie2_GetIids,
    uie2_GetRuntimeClassName,
    uie2_GetTrustLevel,
    uie2_get_CompositeMode,
    uie2_put_CompositeMode,
    uie2_CancelDirectManipulations,
};

DEFINE_XAML_IINSPECTABLE( uie3, IUIElement3, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie3_get_Transform3D( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CMedia3D_CITransform3D **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie3_put_Transform3D( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CMedia3D_CITransform3D *value )
{
    return S_OK;
}
static HRESULT WINAPI uie3_get_CanDrag( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IUIElement3( This )->can_drag;
    return S_OK;
}
static HRESULT WINAPI uie3_put_CanDrag( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, boolean value )
{
    impl_from_IUIElement3( This )->can_drag = value;
    return S_OK;
}
static HRESULT WINAPI uie3_add_DragStarting( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CUIElement_Windows__CUI__CXaml__CDragStartingEventArgs *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie3_remove_DragStarting( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie3_add_DropCompleted( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CUIElement_Windows__CUI__CXaml__CDropCompletedEventArgs *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie3_remove_DropCompleted( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie3_StartDragAsync( __x_ABI_CWindows_CUI_CXaml_CIUIElement3 *This, __x_ABI_CWindows_CUI_CInput_CIPointerPoint *pointer_point, __FIAsyncOperation_1_DataPackageOperation **result )
{
    if (result) *result = NULL;
    return S_OK;
}
static const IUIElement3Vtbl uie3_vtbl =
{
    uie3_QueryInterface,
    uie3_AddRef,
    uie3_Release,
    uie3_GetIids,
    uie3_GetRuntimeClassName,
    uie3_GetTrustLevel,
    uie3_get_Transform3D,
    uie3_put_Transform3D,
    uie3_get_CanDrag,
    uie3_put_CanDrag,
    uie3_add_DragStarting,
    uie3_remove_DragStarting,
    uie3_add_DropCompleted,
    uie3_remove_DropCompleted,
    uie3_StartDragAsync,
};

DEFINE_XAML_IINSPECTABLE( uie4, IUIElement4, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie4_get_ContextFlyout( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, __x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIFlyoutBase **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie4_put_ContextFlyout( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, __x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIFlyoutBase *value )
{
    return S_OK;
}
static HRESULT WINAPI uie4_get_ExitDisplayModeOnAccessKeyInvoked( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, boolean *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie4_put_ExitDisplayModeOnAccessKeyInvoked( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, boolean value )
{
    return S_OK;
}
static HRESULT WINAPI uie4_get_IsAccessKeyScope( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IUIElement4( This )->is_access_key_scope;
    return S_OK;
}
static HRESULT WINAPI uie4_put_IsAccessKeyScope( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, boolean value )
{
    impl_from_IUIElement4( This )->is_access_key_scope = value;
    return S_OK;
}
static HRESULT WINAPI uie4_get_AccessKeyScopeOwner( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyObject **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie4_put_AccessKeyScopeOwner( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyObject *value )
{
    return S_OK;
}
static HRESULT WINAPI uie4_get_AccessKey( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, HSTRING *value )
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl_from_IUIElement4( This )->access_key, value );
}
static HRESULT WINAPI uie4_put_AccessKey( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, HSTRING value )
{
    struct xaml_uielement *u = impl_from_IUIElement4( This );
    if (u->access_key) WindowsDeleteString( u->access_key );
    u->access_key = NULL;
    return value ? WindowsDuplicateString( value, &u->access_key ) : S_OK;
}
static HRESULT WINAPI uie4_add_ContextRequested( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, IInspectable *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie4_remove_ContextRequested( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie4_add_ContextCanceled( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CUIElement_Windows__CUI__CXaml__CRoutedEventArgs *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie4_remove_ContextCanceled( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie4_add_AccessKeyDisplayRequested( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, IInspectable *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie4_remove_AccessKeyDisplayRequested( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie4_add_AccessKeyDisplayDismissed( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, IInspectable *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie4_remove_AccessKeyDisplayDismissed( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie4_add_AccessKeyInvoked( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, IInspectable *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie4_remove_AccessKeyInvoked( __x_ABI_CWindows_CUI_CXaml_CIUIElement4 *This, EventRegistrationToken token )
{
    return S_OK;
}
static const IUIElement4Vtbl uie4_vtbl =
{
    uie4_QueryInterface,
    uie4_AddRef,
    uie4_Release,
    uie4_GetIids,
    uie4_GetRuntimeClassName,
    uie4_GetTrustLevel,
    uie4_get_ContextFlyout,
    uie4_put_ContextFlyout,
    uie4_get_ExitDisplayModeOnAccessKeyInvoked,
    uie4_put_ExitDisplayModeOnAccessKeyInvoked,
    uie4_get_IsAccessKeyScope,
    uie4_put_IsAccessKeyScope,
    uie4_get_AccessKeyScopeOwner,
    uie4_put_AccessKeyScopeOwner,
    uie4_get_AccessKey,
    uie4_put_AccessKey,
    uie4_add_ContextRequested,
    uie4_remove_ContextRequested,
    uie4_add_ContextCanceled,
    uie4_remove_ContextCanceled,
    uie4_add_AccessKeyDisplayRequested,
    uie4_remove_AccessKeyDisplayRequested,
    uie4_add_AccessKeyDisplayDismissed,
    uie4_remove_AccessKeyDisplayDismissed,
    uie4_add_AccessKeyInvoked,
    uie4_remove_AccessKeyInvoked,
};

DEFINE_XAML_IINSPECTABLE( uie5, IUIElement5, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie5_get_Lights( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, IInspectable **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie5_get_KeyTipPlacementMode( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CKeyTipPlacementMode *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_KeyTipPlacementMode( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CKeyTipPlacementMode value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_KeyTipHorizontalOffset( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, DOUBLE *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_KeyTipHorizontalOffset( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, DOUBLE value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_KeyTipVerticalOffset( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, DOUBLE *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_KeyTipVerticalOffset( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, DOUBLE value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_XYFocusKeyboardNavigation( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusKeyboardNavigationMode *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_XYFocusKeyboardNavigation( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusKeyboardNavigationMode value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_XYFocusUpNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_XYFocusUpNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_XYFocusDownNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_XYFocusDownNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_XYFocusLeftNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_XYFocusLeftNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_XYFocusRightNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie5_put_XYFocusRightNavigationStrategy( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CXYFocusNavigationStrategy value )
{
    return S_OK;
}
static HRESULT WINAPI uie5_get_HighContrastAdjustment( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CElementHighContrastAdjustment *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IUIElement5( This )->high_contrast_adjustment;
    return S_OK;
}
static HRESULT WINAPI uie5_put_HighContrastAdjustment( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CElementHighContrastAdjustment value )
{
    impl_from_IUIElement5( This )->high_contrast_adjustment = value;
    return S_OK;
}
static HRESULT WINAPI uie5_get_TabFocusNavigation( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CKeyboardNavigationMode *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IUIElement5( This )->tab_focus_navigation;
    return S_OK;
}
static HRESULT WINAPI uie5_put_TabFocusNavigation( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CKeyboardNavigationMode value )
{
    impl_from_IUIElement5( This )->tab_focus_navigation = value;
    return S_OK;
}
static HRESULT WINAPI uie5_add_GettingFocus( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, IInspectable *handler, EventRegistrationToken *token )
{
    return xaml_event_list_add( &impl_from_IUIElement5( This )->ev_getting_focus, (IUnknown *)handler, token );
}
static HRESULT WINAPI uie5_remove_GettingFocus( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, EventRegistrationToken token )
{
    return xaml_event_list_remove( &impl_from_IUIElement5( This )->ev_getting_focus, token );
}
static HRESULT WINAPI uie5_add_LosingFocus( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, IInspectable *handler, EventRegistrationToken *token )
{
    return xaml_event_list_add( &impl_from_IUIElement5( This )->ev_losing_focus, (IUnknown *)handler, token );
}
static HRESULT WINAPI uie5_remove_LosingFocus( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, EventRegistrationToken token )
{
    return xaml_event_list_remove( &impl_from_IUIElement5( This )->ev_losing_focus, token );
}
static HRESULT WINAPI uie5_add_NoFocusCandidateFound( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, IInspectable *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie5_remove_NoFocusCandidateFound( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie5_StartBringIntoView( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This )
{
    return S_OK;
}
static HRESULT WINAPI uie5_StartBringIntoViewWithOptions( __x_ABI_CWindows_CUI_CXaml_CIUIElement5 *This, __x_ABI_CWindows_CUI_CXaml_CIBringIntoViewOptions *options )
{
    return S_OK;
}
static const IUIElement5Vtbl uie5_vtbl =
{
    uie5_QueryInterface,
    uie5_AddRef,
    uie5_Release,
    uie5_GetIids,
    uie5_GetRuntimeClassName,
    uie5_GetTrustLevel,
    uie5_get_Lights,
    uie5_get_KeyTipPlacementMode,
    uie5_put_KeyTipPlacementMode,
    uie5_get_KeyTipHorizontalOffset,
    uie5_put_KeyTipHorizontalOffset,
    uie5_get_KeyTipVerticalOffset,
    uie5_put_KeyTipVerticalOffset,
    uie5_get_XYFocusKeyboardNavigation,
    uie5_put_XYFocusKeyboardNavigation,
    uie5_get_XYFocusUpNavigationStrategy,
    uie5_put_XYFocusUpNavigationStrategy,
    uie5_get_XYFocusDownNavigationStrategy,
    uie5_put_XYFocusDownNavigationStrategy,
    uie5_get_XYFocusLeftNavigationStrategy,
    uie5_put_XYFocusLeftNavigationStrategy,
    uie5_get_XYFocusRightNavigationStrategy,
    uie5_put_XYFocusRightNavigationStrategy,
    uie5_get_HighContrastAdjustment,
    uie5_put_HighContrastAdjustment,
    uie5_get_TabFocusNavigation,
    uie5_put_TabFocusNavigation,
    uie5_add_GettingFocus,
    uie5_remove_GettingFocus,
    uie5_add_LosingFocus,
    uie5_remove_LosingFocus,
    uie5_add_NoFocusCandidateFound,
    uie5_remove_NoFocusCandidateFound,
    uie5_StartBringIntoView,
    uie5_StartBringIntoViewWithOptions,
};

DEFINE_XAML_IINSPECTABLE( uie7, IUIElement7, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie7_get_KeyboardAccelerators( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, IInspectable **value )
{
    struct xaml_uielement *u = impl_from_IUIElement7( This );
    if (!value) return E_POINTER;
    if (!u->keyboard_accelerators)
    {
        IVector_KeyboardAccelerator *vec = NULL;
        if (SUCCEEDED(xaml_keyboard_accelerator_collection_create( &vec )) && vec)
            u->keyboard_accelerators = (IInspectable *)vec;
    }
    *value = u->keyboard_accelerators;
    if (*value) IInspectable_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uie7_add_CharacterReceived( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, IInspectable *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie7_remove_CharacterReceived( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie7_add_ProcessKeyboardAccelerators( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, IInspectable *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie7_remove_ProcessKeyboardAccelerators( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie7_add_PreviewKeyDown( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CIKeyEventHandler *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie7_remove_PreviewKeyDown( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie7_add_PreviewKeyUp( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CIKeyEventHandler *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie7_remove_PreviewKeyUp( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI uie7_TryInvokeKeyboardAccelerator( __x_ABI_CWindows_CUI_CXaml_CIUIElement7 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CIProcessKeyboardAcceleratorEventArgs *args )
{
    if (args) memset( args, 0, sizeof(*args) );
    return S_OK;
}
static const IUIElement7Vtbl uie7_vtbl =
{
    uie7_QueryInterface,
    uie7_AddRef,
    uie7_Release,
    uie7_GetIids,
    uie7_GetRuntimeClassName,
    uie7_GetTrustLevel,
    uie7_get_KeyboardAccelerators,
    uie7_add_CharacterReceived,
    uie7_remove_CharacterReceived,
    uie7_add_ProcessKeyboardAccelerators,
    uie7_remove_ProcessKeyboardAccelerators,
    uie7_add_PreviewKeyDown,
    uie7_remove_PreviewKeyDown,
    uie7_add_PreviewKeyUp,
    uie7_remove_PreviewKeyUp,
    uie7_TryInvokeKeyboardAccelerator,
};

DEFINE_XAML_IINSPECTABLE( uie8, IUIElement8, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie8_get_KeyTipTarget( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyObject **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie8_put_KeyTipTarget( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyObject *value )
{
    return S_OK;
}
static HRESULT WINAPI uie8_get_KeyboardAcceleratorPlacementTarget( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyObject **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie8_put_KeyboardAcceleratorPlacementTarget( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyObject *value )
{
    return S_OK;
}
static HRESULT WINAPI uie8_get_KeyboardAcceleratorPlacementMode( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CKeyboardAcceleratorPlacementMode *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie8_put_KeyboardAcceleratorPlacementMode( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CKeyboardAcceleratorPlacementMode value )
{
    return S_OK;
}
static HRESULT WINAPI uie8_add_BringIntoViewRequested( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CUIElement_Windows__CUI__CXaml__CBringIntoViewRequestedEventArgs *handler, EventRegistrationToken *token )
{
    if (token) memset( token, 0, sizeof(*token) );
    return S_OK;
}
static HRESULT WINAPI uie8_remove_BringIntoViewRequested( __x_ABI_CWindows_CUI_CXaml_CIUIElement8 *This, EventRegistrationToken token )
{
    return S_OK;
}
static const IUIElement8Vtbl uie8_vtbl =
{
    uie8_QueryInterface,
    uie8_AddRef,
    uie8_Release,
    uie8_GetIids,
    uie8_GetRuntimeClassName,
    uie8_GetTrustLevel,
    uie8_get_KeyTipTarget,
    uie8_put_KeyTipTarget,
    uie8_get_KeyboardAcceleratorPlacementTarget,
    uie8_put_KeyboardAcceleratorPlacementTarget,
    uie8_get_KeyboardAcceleratorPlacementMode,
    uie8_put_KeyboardAcceleratorPlacementMode,
    uie8_add_BringIntoViewRequested,
    uie8_remove_BringIntoViewRequested,
};

DEFINE_XAML_IINSPECTABLE( uie9, IUIElement9, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie9_get_CanBeScrollAnchor( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IUIElement9( This )->can_be_scroll_anchor;
    return S_OK;
}
static HRESULT WINAPI uie9_put_CanBeScrollAnchor( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, boolean value )
{
    impl_from_IUIElement9( This )->can_be_scroll_anchor = value;
    return S_OK;
}
static HRESULT WINAPI uie9_get_OpacityTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIScalarTransition **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie9_put_OpacityTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIScalarTransition *value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_Translation( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie9_put_Translation( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_TranslationTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIVector3Transition **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie9_put_TranslationTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIVector3Transition *value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_Rotation( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, FLOAT *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie9_put_Rotation( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, FLOAT value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_RotationTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIScalarTransition **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie9_put_RotationTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIScalarTransition *value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_Scale( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie9_put_Scale( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_ScaleTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIVector3Transition **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie9_put_ScaleTransition( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CXaml_CIVector3Transition *value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_TransformMatrix( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CMatrix4x4 *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie9_put_TransformMatrix( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CMatrix4x4 value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_CenterPoint( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie9_put_CenterPoint( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 value )
{
    return S_OK;
}
static HRESULT WINAPI uie9_get_RotationAxis( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI uie9_put_RotationAxis( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 value )
{
    return S_OK;
}
static __x_ABI_CWindows_CUI_CComposition_CIVisual *uie_ensure_visual( struct xaml_uielement *u )
{
    if (!u) return NULL;
    if (!u->visual)
    {
        struct xaml_window *win = xaml_get_current_window();
        __x_ABI_CWindows_CUI_CComposition_CICompositor *comp = NULL;
        if (win && SUCCEEDED(IWindow3_get_Compositor( &win->IWindow3_iface, &comp )) && comp)
        {
            __x_ABI_CWindows_CUI_CComposition_CIContainerVisual *cv = NULL;
            if (SUCCEEDED(__x_ABI_CWindows_CUI_CComposition_CICompositor_CreateContainerVisual( comp, &cv )) && cv)
            {
                __x_ABI_CWindows_CUI_CComposition_CIContainerVisual_QueryInterface( cv, &IID___x_ABI_CWindows_CUI_CComposition_CIVisual, (void **)&u->visual );
                __x_ABI_CWindows_CUI_CComposition_CIContainerVisual_Release( cv );
                if (u->visual && (u->render_size.Width > 0.0f || u->render_size.Height > 0.0f))
                {
                    struct __x_ABI_CWindows_CFoundation_CNumerics_CVector2 vsz = { u->render_size.Width, u->render_size.Height };
                    __x_ABI_CWindows_CUI_CComposition_CIVisual_put_Size( u->visual, vsz );
                }
            }
            __x_ABI_CWindows_CUI_CComposition_CICompositor_Release( comp );
        }
    }
    return u->visual;
}

static HRESULT WINAPI uie9_StartAnimation( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CComposition_CICompositionAnimationBase *animation )
{
    struct xaml_uielement *u = impl_from_IUIElement9( This );
    __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation *ca = NULL;
    __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2 *ca2 = NULL;
    HSTRING target = NULL;
    __x_ABI_CWindows_CUI_CComposition_CIVisual *vis;

    if (!animation) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( (IInspectable *)animation,
            &IID___x_ABI_CWindows_CUI_CComposition_CICompositionAnimation, (void **)&ca )) && ca)
    {
        if (SUCCEEDED(IInspectable_QueryInterface( (IInspectable *)animation,
                &IID___x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2, (void **)&ca2 )) && ca2)
        {
            __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2_get_Target( ca2, &target );
            __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2_Release( ca2 );
        }
        if (target && (vis = uie_ensure_visual( u )))
        {
            __x_ABI_CWindows_CUI_CComposition_CICompositionObject *co = NULL;
            const WCHAR *tstr = WindowsGetStringRawBuffer( target, NULL );
            if (SUCCEEDED(__x_ABI_CWindows_CUI_CComposition_CIVisual_QueryInterface( vis,
                    &IID___x_ABI_CWindows_CUI_CComposition_CICompositionObject, (void **)&co )) && co)
            {
                __x_ABI_CWindows_CUI_CComposition_CICompositionObject_StartAnimation( co, target, ca );
                __x_ABI_CWindows_CUI_CComposition_CICompositionObject_Release( co );
            }
            if (tstr && !_wcsicmp( tstr, L"Opacity" ))
                u->has_opacity_animation = TRUE;
            xaml_uielement_invalidate_visual( u );
        }
        if (target) WindowsDeleteString( target );
        __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation_Release( ca );
    }
    return S_OK;
}
static HRESULT WINAPI uie9_StopAnimation( __x_ABI_CWindows_CUI_CXaml_CIUIElement9 *This, __x_ABI_CWindows_CUI_CComposition_CICompositionAnimationBase *animation )
{
    struct xaml_uielement *u = impl_from_IUIElement9( This );
    __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2 *ca2 = NULL;
    HSTRING target = NULL;

    if (!animation || !u->visual) return S_OK;
    if (SUCCEEDED(IInspectable_QueryInterface( (IInspectable *)animation,
            &IID___x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2, (void **)&ca2 )) && ca2)
    {
        __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2_get_Target( ca2, &target );
        __x_ABI_CWindows_CUI_CComposition_CICompositionAnimation2_Release( ca2 );
    }
    if (target)
    {
        const WCHAR *tstr = WindowsGetStringRawBuffer( target, NULL );
        __x_ABI_CWindows_CUI_CComposition_CICompositionObject *co = NULL;
        if (tstr && !_wcsicmp( tstr, L"Opacity" ))
        {
            FLOAT op = (FLOAT)u->opacity;
            if (SUCCEEDED(__x_ABI_CWindows_CUI_CComposition_CIVisual_get_Opacity( u->visual, &op )))
                u->opacity = (DOUBLE)op;
            u->has_opacity_animation = FALSE;
        }
        if (SUCCEEDED(__x_ABI_CWindows_CUI_CComposition_CIVisual_QueryInterface( u->visual,
                &IID___x_ABI_CWindows_CUI_CComposition_CICompositionObject, (void **)&co )) && co)
        {
            __x_ABI_CWindows_CUI_CComposition_CICompositionObject_StopAnimation( co, target );
            __x_ABI_CWindows_CUI_CComposition_CICompositionObject_Release( co );
        }
        xaml_uielement_invalidate_visual( u );
        WindowsDeleteString( target );
    }
    return S_OK;
}
static const IUIElement9Vtbl uie9_vtbl =
{
    uie9_QueryInterface,
    uie9_AddRef,
    uie9_Release,
    uie9_GetIids,
    uie9_GetRuntimeClassName,
    uie9_GetTrustLevel,
    uie9_get_CanBeScrollAnchor,
    uie9_put_CanBeScrollAnchor,
    uie9_get_OpacityTransition,
    uie9_put_OpacityTransition,
    uie9_get_Translation,
    uie9_put_Translation,
    uie9_get_TranslationTransition,
    uie9_put_TranslationTransition,
    uie9_get_Rotation,
    uie9_put_Rotation,
    uie9_get_RotationTransition,
    uie9_put_RotationTransition,
    uie9_get_Scale,
    uie9_put_Scale,
    uie9_get_ScaleTransition,
    uie9_put_ScaleTransition,
    uie9_get_TransformMatrix,
    uie9_put_TransformMatrix,
    uie9_get_CenterPoint,
    uie9_put_CenterPoint,
    uie9_get_RotationAxis,
    uie9_put_RotationAxis,
    uie9_StartAnimation,
    uie9_StopAnimation,
};

DEFINE_XAML_IINSPECTABLE( uie10, IUIElement10, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie10_get_ActualOffset( __x_ABI_CWindows_CUI_CXaml_CIUIElement10 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector3 *value )
{
    struct xaml_uielement *u = impl_from_IUIElement10( This );
    if (!value) return E_POINTER;
    value->X = u->final_rect.X;
    value->Y = u->final_rect.Y;
    value->Z = 0.0f;
    return S_OK;
}
static HRESULT WINAPI uie10_get_ActualSize( __x_ABI_CWindows_CUI_CXaml_CIUIElement10 *This, __x_ABI_CWindows_CFoundation_CNumerics_CVector2 *value )
{
    struct xaml_uielement *u = impl_from_IUIElement10( This );
    if (!value) return E_POINTER;
    value->X = u->render_size.Width;
    value->Y = u->render_size.Height;
    return S_OK;
}
static HRESULT WINAPI uie10_get_XamlRoot( __x_ABI_CWindows_CUI_CXaml_CIUIElement10 *This, __x_ABI_CWindows_CUI_CXaml_CIXamlRoot **value )
{
    struct xaml_uielement *u = impl_from_IUIElement10( This );
    struct xaml_uielement *cur;
    struct xaml_window *win;
    int depth;
    if (!value) return E_POINTER;
    *value = NULL;
    for (cur = u, depth = 0; cur && depth < 512; cur = cur->parent, depth++)
    {
        if (cur->xaml_root)
        {
            *value = cur->xaml_root;
            IXamlRoot_AddRef( *value );
            return S_OK;
        }
    }
    win = xaml_get_current_window();
    if (win && win->xaml_root)
    {
        *value = win->xaml_root;
        IXamlRoot_AddRef( *value );
    }
    return S_OK;
}
static HRESULT WINAPI uie10_put_XamlRoot( __x_ABI_CWindows_CUI_CXaml_CIUIElement10 *This, __x_ABI_CWindows_CUI_CXaml_CIXamlRoot *value )
{
    struct xaml_uielement *u = impl_from_IUIElement10( This );
    if (u->xaml_root) IXamlRoot_Release( u->xaml_root );
    u->xaml_root = value;
    if (value) IXamlRoot_AddRef( value );
    return S_OK;
}
static HRESULT WINAPI uie10_get_UIContext( __x_ABI_CWindows_CUI_CXaml_CIUIElement10 *This, __x_ABI_CWindows_CUI_CIUIContext **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie10_get_Shadow( __x_ABI_CWindows_CUI_CXaml_CIUIElement10 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CIShadow **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uie10_put_Shadow( __x_ABI_CWindows_CUI_CXaml_CIUIElement10 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CIShadow *value )
{
    return S_OK;
}
static const IUIElement10Vtbl uie10_vtbl =
{
    uie10_QueryInterface,
    uie10_AddRef,
    uie10_Release,
    uie10_GetIids,
    uie10_GetRuntimeClassName,
    uie10_GetTrustLevel,
    uie10_get_ActualOffset,
    uie10_get_ActualSize,
    uie10_get_XamlRoot,
    uie10_put_XamlRoot,
    uie10_get_UIContext,
    uie10_get_Shadow,
    uie10_put_Shadow,
};

DEFINE_XAML_IINSPECTABLE( uie_ov, IUIElementOverrides, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie_ov_OnCreateAutomationPeer( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides *This, __x_ABI_CWindows_CUI_CXaml_CAutomation_CPeers_CIAutomationPeer **result )
{
    return S_OK;
}
static HRESULT WINAPI uie_ov_OnDisconnectVisualChildren( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides *This )
{
    return S_OK;
}
static HRESULT WINAPI uie_ov_FindSubElementsForTouchTargeting( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides *This, __x_ABI_CWindows_CFoundation_CPoint point, __x_ABI_CWindows_CFoundation_CRect bounding_rect, __FIIterable_1___FIIterable_1_Point **result )
{
    if (result) *result = NULL;
    return S_OK;
}
static const IUIElementOverridesVtbl uie_ov_vtbl =
{
    uie_ov_QueryInterface,
    uie_ov_AddRef,
    uie_ov_Release,
    uie_ov_GetIids,
    uie_ov_GetRuntimeClassName,
    uie_ov_GetTrustLevel,
    uie_ov_OnCreateAutomationPeer,
    uie_ov_OnDisconnectVisualChildren,
    uie_ov_FindSubElementsForTouchTargeting,
};

DEFINE_XAML_IINSPECTABLE( uie_ov7, IUIElementOverrides7, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie_ov7_GetChildrenInTabFocusOrder( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides7 *This, __FIIterable_1_Windows__CUI__CXaml__CDependencyObject **result )
{
    if (result) *result = NULL;
    return S_OK;
}
static HRESULT WINAPI uie_ov7_OnProcessKeyboardAccelerators( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides7 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CIProcessKeyboardAcceleratorEventArgs *args )
{
    return S_OK;
}
static const IUIElementOverrides7Vtbl uie_ov7_vtbl =
{
    uie_ov7_QueryInterface,
    uie_ov7_AddRef,
    uie_ov7_Release,
    uie_ov7_GetIids,
    uie_ov7_GetRuntimeClassName,
    uie_ov7_GetTrustLevel,
    uie_ov7_GetChildrenInTabFocusOrder,
    uie_ov7_OnProcessKeyboardAccelerators,
};

DEFINE_XAML_IINSPECTABLE( uie_ov8, IUIElementOverrides8, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie_ov8_OnKeyboardAcceleratorInvoked( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides8 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CIKeyboardAcceleratorInvokedEventArgs *args )
{
    return S_OK;
}
static HRESULT WINAPI uie_ov8_OnBringIntoViewRequested( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides8 *This, __x_ABI_CWindows_CUI_CXaml_CIBringIntoViewRequestedEventArgs *e )
{
    return S_OK;
}
static const IUIElementOverrides8Vtbl uie_ov8_vtbl =
{
    uie_ov8_QueryInterface,
    uie_ov8_AddRef,
    uie_ov8_Release,
    uie_ov8_GetIids,
    uie_ov8_GetRuntimeClassName,
    uie_ov8_GetTrustLevel,
    uie_ov8_OnKeyboardAcceleratorInvoked,
    uie_ov8_OnBringIntoViewRequested,
};

DEFINE_XAML_IINSPECTABLE( uie_ov9, IUIElementOverrides9, struct xaml_uielement, &impl->obj )
static HRESULT WINAPI uie_ov9_PopulatePropertyInfoOverride( __x_ABI_CWindows_CUI_CXaml_CIUIElementOverrides9 *This, HSTRING property_name, __x_ABI_CWindows_CUI_CComposition_CIAnimationPropertyInfo *animation_property_info )
{
    return S_OK;
}
static const IUIElementOverrides9Vtbl uie_ov9_vtbl =
{
    uie_ov9_QueryInterface,
    uie_ov9_AddRef,
    uie_ov9_Release,
    uie_ov9_GetIids,
    uie_ov9_GetRuntimeClassName,
    uie_ov9_GetTrustLevel,
    uie_ov9_PopulatePropertyInfoOverride,
};

DEFINE_IINSPECTABLE( uies1, IUIElementStatics, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies1_get_KeyDownEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_KEY_DOWN, value ); }
static HRESULT WINAPI uies1_get_KeyUpEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_KEY_UP, value ); }
static HRESULT WINAPI uies1_get_PointerEnteredEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_ENTERED, value ); }
static HRESULT WINAPI uies1_get_PointerPressedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_PRESSED, value ); }
static HRESULT WINAPI uies1_get_PointerMovedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_MOVED, value ); }
static HRESULT WINAPI uies1_get_PointerReleasedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_RELEASED, value ); }
static HRESULT WINAPI uies1_get_PointerExitedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_EXITED, value ); }
static HRESULT WINAPI uies1_get_PointerCaptureLostEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_CAPTURE_LOST, value ); }
static HRESULT WINAPI uies1_get_PointerCanceledEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_CANCELED, value ); }
static HRESULT WINAPI uies1_get_PointerWheelChangedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_POINTER_WHEEL_CHANGED, value ); }
static HRESULT WINAPI uies1_get_TappedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_TAPPED, value ); }
static HRESULT WINAPI uies1_get_DoubleTappedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_DOUBLE_TAPPED, value ); }
static HRESULT WINAPI uies1_get_HoldingEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_HOLDING, value ); }
static HRESULT WINAPI uies1_get_RightTappedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_RIGHT_TAPPED, value ); }
static HRESULT WINAPI uies1_get_ManipulationStartingEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_ManipulationInertiaStartingEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_ManipulationStartedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_ManipulationDeltaEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_ManipulationCompletedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_DragEnterEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_DragLeaveEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_DragOverEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_DropEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_AllowDropProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_ALLOW_DROP );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_OpacityProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_OPACITY );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_ClipProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_CLIP );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_RenderTransformProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_RENDER_TRANSFORM );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_ProjectionProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_RenderTransformOriginProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_RENDER_TRANSFORM_ORIGIN );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_IsHitTestVisibleProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_IS_HIT_TEST_VISIBLE );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_VisibilityProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_VISIBILITY );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_UseLayoutRoundingProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_USE_LAYOUT_ROUNDING );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_TransitionsProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_CacheModeProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies1_get_IsTapEnabledProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_IS_TAP_ENABLED );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_IsDoubleTapEnabledProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_IS_DOUBLE_TAP_ENABLED );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_IsRightTapEnabledProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_IS_RIGHT_TAP_ENABLED );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_IsHoldingEnabledProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_IS_HOLDING_ENABLED );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_ManipulationModeProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_MANIPULATION_MODE );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies1_get_PointerCapturesProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static const IUIElementStaticsVtbl uies1_vtbl =
{
    uies1_QueryInterface,
    uies1_AddRef,
    uies1_Release,
    uies1_GetIids,
    uies1_GetRuntimeClassName,
    uies1_GetTrustLevel,
    uies1_get_KeyDownEvent,
    uies1_get_KeyUpEvent,
    uies1_get_PointerEnteredEvent,
    uies1_get_PointerPressedEvent,
    uies1_get_PointerMovedEvent,
    uies1_get_PointerReleasedEvent,
    uies1_get_PointerExitedEvent,
    uies1_get_PointerCaptureLostEvent,
    uies1_get_PointerCanceledEvent,
    uies1_get_PointerWheelChangedEvent,
    uies1_get_TappedEvent,
    uies1_get_DoubleTappedEvent,
    uies1_get_HoldingEvent,
    uies1_get_RightTappedEvent,
    uies1_get_ManipulationStartingEvent,
    uies1_get_ManipulationInertiaStartingEvent,
    uies1_get_ManipulationStartedEvent,
    uies1_get_ManipulationDeltaEvent,
    uies1_get_ManipulationCompletedEvent,
    uies1_get_DragEnterEvent,
    uies1_get_DragLeaveEvent,
    uies1_get_DragOverEvent,
    uies1_get_DropEvent,
    uies1_get_AllowDropProperty,
    uies1_get_OpacityProperty,
    uies1_get_ClipProperty,
    uies1_get_RenderTransformProperty,
    uies1_get_ProjectionProperty,
    uies1_get_RenderTransformOriginProperty,
    uies1_get_IsHitTestVisibleProperty,
    uies1_get_VisibilityProperty,
    uies1_get_UseLayoutRoundingProperty,
    uies1_get_TransitionsProperty,
    uies1_get_CacheModeProperty,
    uies1_get_IsTapEnabledProperty,
    uies1_get_IsDoubleTapEnabledProperty,
    uies1_get_IsRightTapEnabledProperty,
    uies1_get_IsHoldingEnabledProperty,
    uies1_get_ManipulationModeProperty,
    uies1_get_PointerCapturesProperty,
};

DEFINE_IINSPECTABLE( uies2, IUIElementStatics2, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies2_get_CompositeModeProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics2 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_COMPOSITE_MODE );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IUIElementStatics2Vtbl uies2_vtbl =
{
    uies2_QueryInterface,
    uies2_AddRef,
    uies2_Release,
    uies2_GetIids,
    uies2_GetRuntimeClassName,
    uies2_GetTrustLevel,
    uies2_get_CompositeModeProperty,
};

DEFINE_IINSPECTABLE( uies3, IUIElementStatics3, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies3_get_Transform3DProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics3 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies3_get_CanDragProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics3 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_CAN_DRAG );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies3_TryStartDirectManipulation( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics3 *This, __x_ABI_CWindows_CUI_CXaml_CInput_CIPointer *value, boolean *result )
{
    if (result) memset( result, 0, sizeof(*result) );
    return S_OK;
}
static const IUIElementStatics3Vtbl uies3_vtbl =
{
    uies3_QueryInterface,
    uies3_AddRef,
    uies3_Release,
    uies3_GetIids,
    uies3_GetRuntimeClassName,
    uies3_GetTrustLevel,
    uies3_get_Transform3DProperty,
    uies3_get_CanDragProperty,
    uies3_TryStartDirectManipulation,
};

DEFINE_IINSPECTABLE( uies4, IUIElementStatics4, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies4_get_ContextFlyoutProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies4_get_ExitDisplayModeOnAccessKeyInvokedProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies4_get_IsAccessKeyScopeProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_IS_ACCESS_KEY_SCOPE );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies4_get_AccessKeyScopeOwnerProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies4_get_AccessKeyProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_ACCESS_KEY );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IUIElementStatics4Vtbl uies4_vtbl =
{
    uies4_QueryInterface,
    uies4_AddRef,
    uies4_Release,
    uies4_GetIids,
    uies4_GetRuntimeClassName,
    uies4_GetTrustLevel,
    uies4_get_ContextFlyoutProperty,
    uies4_get_ExitDisplayModeOnAccessKeyInvokedProperty,
    uies4_get_IsAccessKeyScopeProperty,
    uies4_get_AccessKeyScopeOwnerProperty,
    uies4_get_AccessKeyProperty,
};

DEFINE_IINSPECTABLE( uies5, IUIElementStatics5, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies5_get_LightsProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies5_get_KeyTipPlacementModeProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_KEY_TIP_PLACEMENT_MODE );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies5_get_KeyTipHorizontalOffsetProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies5_get_KeyTipVerticalOffsetProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies5_get_XYFocusKeyboardNavigationProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_XY_FOCUS_KB_NAV );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies5_get_XYFocusUpNavigationStrategyProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies5_get_XYFocusDownNavigationStrategyProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies5_get_XYFocusLeftNavigationStrategyProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies5_get_XYFocusRightNavigationStrategyProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies5_get_HighContrastAdjustmentProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_HIGH_CONTRAST_ADJUSTMENT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI uies5_get_TabFocusNavigationProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_TAB_FOCUS_NAVIGATION );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IUIElementStatics5Vtbl uies5_vtbl =
{
    uies5_QueryInterface,
    uies5_AddRef,
    uies5_Release,
    uies5_GetIids,
    uies5_GetRuntimeClassName,
    uies5_GetTrustLevel,
    uies5_get_LightsProperty,
    uies5_get_KeyTipPlacementModeProperty,
    uies5_get_KeyTipHorizontalOffsetProperty,
    uies5_get_KeyTipVerticalOffsetProperty,
    uies5_get_XYFocusKeyboardNavigationProperty,
    uies5_get_XYFocusUpNavigationStrategyProperty,
    uies5_get_XYFocusDownNavigationStrategyProperty,
    uies5_get_XYFocusLeftNavigationStrategyProperty,
    uies5_get_XYFocusRightNavigationStrategyProperty,
    uies5_get_HighContrastAdjustmentProperty,
    uies5_get_TabFocusNavigationProperty,
};

DEFINE_IINSPECTABLE( uies6, IUIElementStatics6, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies6_get_GettingFocusEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics6 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies6_get_LosingFocusEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics6 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies6_get_NoFocusCandidateFoundEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics6 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static const IUIElementStatics6Vtbl uies6_vtbl =
{
    uies6_QueryInterface,
    uies6_AddRef,
    uies6_Release,
    uies6_GetIids,
    uies6_GetRuntimeClassName,
    uies6_GetTrustLevel,
    uies6_get_GettingFocusEvent,
    uies6_get_LosingFocusEvent,
    uies6_get_NoFocusCandidateFoundEvent,
};

DEFINE_IINSPECTABLE( uies7, IUIElementStatics7, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies7_get_PreviewKeyDownEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics7 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_PREVIEW_KEY_DOWN, value ); }
static HRESULT WINAPI uies7_get_CharacterReceivedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics7 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_CHARACTER_RECEIVED, value ); }
static HRESULT WINAPI uies7_get_PreviewKeyUpEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics7 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{ return xaml_input_get_routed_event( XAML_RE_PREVIEW_KEY_UP, value ); }
static const IUIElementStatics7Vtbl uies7_vtbl =
{
    uies7_QueryInterface,
    uies7_AddRef,
    uies7_Release,
    uies7_GetIids,
    uies7_GetRuntimeClassName,
    uies7_GetTrustLevel,
    uies7_get_PreviewKeyDownEvent,
    uies7_get_CharacterReceivedEvent,
    uies7_get_PreviewKeyUpEvent,
};

DEFINE_IINSPECTABLE( uies8, IUIElementStatics8, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies8_get_BringIntoViewRequestedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics8 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies8_get_ContextRequestedEvent( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics8 *This, __x_ABI_CWindows_CUI_CXaml_CIRoutedEvent **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies8_get_KeyTipTargetProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics8 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies8_get_KeyboardAcceleratorPlacementTargetProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics8 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies8_get_KeyboardAcceleratorPlacementModeProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics8 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI uies8_RegisterAsScrollPort( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics8 *This, __x_ABI_CWindows_CUI_CXaml_CIUIElement *element )
{
    return S_OK;
}
static const IUIElementStatics8Vtbl uies8_vtbl =
{
    uies8_QueryInterface,
    uies8_AddRef,
    uies8_Release,
    uies8_GetIids,
    uies8_GetRuntimeClassName,
    uies8_GetTrustLevel,
    uies8_get_BringIntoViewRequestedEvent,
    uies8_get_ContextRequestedEvent,
    uies8_get_KeyTipTargetProperty,
    uies8_get_KeyboardAcceleratorPlacementTargetProperty,
    uies8_get_KeyboardAcceleratorPlacementModeProperty,
    uies8_RegisterAsScrollPort,
};

DEFINE_IINSPECTABLE( uies9, IUIElementStatics9, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies9_get_CanBeScrollAnchorProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics9 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_UIE_CAN_BE_SCROLL_ANCHOR );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IUIElementStatics9Vtbl uies9_vtbl =
{
    uies9_QueryInterface,
    uies9_AddRef,
    uies9_Release,
    uies9_GetIids,
    uies9_GetRuntimeClassName,
    uies9_GetTrustLevel,
    uies9_get_CanBeScrollAnchorProperty,
};

DEFINE_IINSPECTABLE( uies10, IUIElementStatics10, struct uie_factory, IActivationFactory_iface )
static HRESULT WINAPI uies10_get_ShadowProperty( __x_ABI_CWindows_CUI_CXaml_CIUIElementStatics10 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static const IUIElementStatics10Vtbl uies10_vtbl =
{
    uies10_QueryInterface,
    uies10_AddRef,
    uies10_Release,
    uies10_GetIids,
    uies10_GetRuntimeClassName,
    uies10_GetTrustLevel,
    uies10_get_ShadowProperty,
};

ElementTheme xaml_frameworkelement_get_actual_theme( struct xaml_frameworkelement *fe )
{
    struct xaml_uielement *cur;
    struct xaml_window *win;
    struct xaml_application *app;
    UINT32 depth = 0;

    if (fe)
    {
        for (cur = &fe->ui; cur && depth < 128; cur = cur->parent, depth++)
        {
            if (cur->obj.is_frameworkelement)
            {
                struct xaml_frameworkelement *anc = CONTAINING_RECORD( cur, struct xaml_frameworkelement, ui );
                if (anc->requested_theme != ElementTheme_Default)
                    return anc->requested_theme;
            }
        }
    }

    win = xaml_get_current_window();
    if (win && win->content)
    {
        struct xaml_frameworkelement *root_fe = xaml_frameworkelement_from_inspectable( (IInspectable *)win->content );
        if (root_fe && root_fe->requested_theme != ElementTheme_Default)
            return root_fe->requested_theme;
    }

    app = xaml_get_current_application();
    if (app)
        return app->requested_theme == ApplicationTheme_Dark ? ElementTheme_Dark : ElementTheme_Light;

    return xaml_get_system_application_theme() == ApplicationTheme_Dark ? ElementTheme_Dark : ElementTheme_Light;
}

static void fe_propagate_actual_theme( struct xaml_uielement *elem, ElementTheme new_theme, BOOL is_root, UINT32 depth )
{
    UINT32 i, count;

    if (!elem || depth > 64) return;
    if (elem->obj.is_frameworkelement)
    {
        struct xaml_frameworkelement *fe = CONTAINING_RECORD( elem, struct xaml_frameworkelement, ui );
        if (!is_root && fe->requested_theme != ElementTheme_Default)
            return;
        if (fe->actual_theme != new_theme)
        {
            fe->actual_theme = new_theme;
            if (!list_empty( &fe->ev_actual_theme_changed.handlers ))
            {
                struct xaml_event_entry *e, *next;
                LIST_FOR_EACH_ENTRY_SAFE( e, next, &fe->ev_actual_theme_changed.handlers, struct xaml_event_entry, entry )
                {
                    if (e->handler)
                    {
                        typedef HRESULT (WINAPI *invoke_fn)( IUnknown *, IFrameworkElement *, IInspectable * );
                        invoke_fn fn = *(invoke_fn *)((void **)(*(void **)e->handler) + 3);
                        fn( e->handler, &fe->IFrameworkElement_iface, NULL );
                    }
                }
            }
        }
    }

    count = uie_chain_get_children_count( elem );
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( elem, i );
        if (ch) fe_propagate_actual_theme( ch, new_theme, FALSE, depth + 1 );
    }
}

DEFINE_XAML_IINSPECTABLE( fe2, IFrameworkElement2, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe2_get_RequestedTheme( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2 *This, __x_ABI_CWindows_CUI_CXaml_CElementTheme *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IFrameworkElement2( This )->requested_theme;
    return S_OK;
}
static HRESULT WINAPI fe2_put_RequestedTheme( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2 *This, __x_ABI_CWindows_CUI_CXaml_CElementTheme value )
{
    struct xaml_frameworkelement *fe = impl_from_IFrameworkElement2( This );
    ElementTheme resolved;
    struct xaml_window *win;

    if (fe->requested_theme == value) return S_OK;
    fe->requested_theme = value;
    resolved = xaml_frameworkelement_get_actual_theme( fe );
    fe_propagate_actual_theme( &fe->ui, resolved, TRUE, 0 );
    win = xaml_get_current_window();
    if (win)
    {
        win->render_dirty = TRUE;
        xaml_window_schedule_render( win, FALSE );
    }
    return S_OK;
}
static HRESULT WINAPI fe2_add_DataContextChanged( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_Windows__CUI__CXaml__CDataContextChangedEventArgs *handler, EventRegistrationToken *token )
{
    return xaml_event_list_add( &impl_from_IFrameworkElement2( This )->ev_data_context_changed, (IUnknown *)handler, token );
}
static HRESULT WINAPI fe2_remove_DataContextChanged( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2 *This, EventRegistrationToken token )
{
    return xaml_event_list_remove( &impl_from_IFrameworkElement2( This )->ev_data_context_changed, token );
}
static HRESULT WINAPI fe2_GetBindingExpression( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *dp, __x_ABI_CWindows_CUI_CXaml_CData_CIBindingExpression **result )
{
    if (result) *result = NULL;
    return S_OK;
}
static const IFrameworkElement2Vtbl fe2_vtbl =
{
    fe2_QueryInterface,
    fe2_AddRef,
    fe2_Release,
    fe2_GetIids,
    fe2_GetRuntimeClassName,
    fe2_GetTrustLevel,
    fe2_get_RequestedTheme,
    fe2_put_RequestedTheme,
    fe2_add_DataContextChanged,
    fe2_remove_DataContextChanged,
    fe2_GetBindingExpression,
};

DEFINE_XAML_IINSPECTABLE( fe3, IFrameworkElement3, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe3_add_Loading( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement3 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_IInspectable *handler, EventRegistrationToken *token )
{
    return xaml_event_list_add( &impl_from_IFrameworkElement3( This )->ev_loading, (IUnknown *)handler, token );
}
static HRESULT WINAPI fe3_remove_Loading( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement3 *This, EventRegistrationToken token )
{
    return xaml_event_list_remove( &impl_from_IFrameworkElement3( This )->ev_loading, token );
}
static const IFrameworkElement3Vtbl fe3_vtbl =
{
    fe3_QueryInterface,
    fe3_AddRef,
    fe3_Release,
    fe3_GetIids,
    fe3_GetRuntimeClassName,
    fe3_GetTrustLevel,
    fe3_add_Loading,
    fe3_remove_Loading,
};

DEFINE_XAML_IINSPECTABLE( fe4, IFrameworkElement4, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe4_get_AllowFocusOnInteraction( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IFrameworkElement4( This )->allow_focus_on_interaction;
    return S_OK;
}
static HRESULT WINAPI fe4_put_AllowFocusOnInteraction( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, boolean value )
{
    impl_from_IFrameworkElement4( This )->allow_focus_on_interaction = value;
    return S_OK;
}
static HRESULT WINAPI fe4_get_FocusVisualMargin( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CThickness *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IFrameworkElement4( This )->focus_visual_margin;
    return S_OK;
}
static HRESULT WINAPI fe4_put_FocusVisualMargin( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CThickness value )
{
    impl_from_IFrameworkElement4( This )->focus_visual_margin = value;
    return S_OK;
}
static HRESULT WINAPI fe4_get_FocusVisualSecondaryThickness( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CThickness *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI fe4_put_FocusVisualSecondaryThickness( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CThickness value )
{
    return S_OK;
}
static HRESULT WINAPI fe4_get_FocusVisualPrimaryThickness( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CThickness *value )
{
    if (value) memset( value, 0, sizeof(*value) );
    return S_OK;
}
static HRESULT WINAPI fe4_put_FocusVisualPrimaryThickness( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CThickness value )
{
    return S_OK;
}
static HRESULT WINAPI fe4_get_FocusVisualSecondaryBrush( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CIBrush **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI fe4_put_FocusVisualSecondaryBrush( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CIBrush *value )
{
    return S_OK;
}
static HRESULT WINAPI fe4_get_FocusVisualPrimaryBrush( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CIBrush **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI fe4_put_FocusVisualPrimaryBrush( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, __x_ABI_CWindows_CUI_CXaml_CMedia_CIBrush *value )
{
    return S_OK;
}
static HRESULT WINAPI fe4_get_AllowFocusWhenDisabled( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IFrameworkElement4( This )->allow_focus_when_disabled;
    return S_OK;
}
static HRESULT WINAPI fe4_put_AllowFocusWhenDisabled( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 *This, boolean value )
{
    impl_from_IFrameworkElement4( This )->allow_focus_when_disabled = value;
    return S_OK;
}
static const IFrameworkElement4Vtbl fe4_vtbl =
{
    fe4_QueryInterface,
    fe4_AddRef,
    fe4_Release,
    fe4_GetIids,
    fe4_GetRuntimeClassName,
    fe4_GetTrustLevel,
    fe4_get_AllowFocusOnInteraction,
    fe4_put_AllowFocusOnInteraction,
    fe4_get_FocusVisualMargin,
    fe4_put_FocusVisualMargin,
    fe4_get_FocusVisualSecondaryThickness,
    fe4_put_FocusVisualSecondaryThickness,
    fe4_get_FocusVisualPrimaryThickness,
    fe4_put_FocusVisualPrimaryThickness,
    fe4_get_FocusVisualSecondaryBrush,
    fe4_put_FocusVisualSecondaryBrush,
    fe4_get_FocusVisualPrimaryBrush,
    fe4_put_FocusVisualPrimaryBrush,
    fe4_get_AllowFocusWhenDisabled,
    fe4_put_AllowFocusWhenDisabled,
};

DEFINE_XAML_IINSPECTABLE( fe6, IFrameworkElement6, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe6_get_ActualTheme( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement6 *This, __x_ABI_CWindows_CUI_CXaml_CElementTheme *value )
{
    struct xaml_frameworkelement *fe = impl_from_IFrameworkElement6( This );
    if (!value) return E_POINTER;
    fe->actual_theme = xaml_frameworkelement_get_actual_theme( fe );
    *value = fe->actual_theme;
    return S_OK;
}
static HRESULT WINAPI fe6_add_ActualThemeChanged( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement6 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_IInspectable *handler, EventRegistrationToken *token )
{
    return xaml_event_list_add( &impl_from_IFrameworkElement6( This )->ev_actual_theme_changed, (IUnknown *)handler, token );
}
static HRESULT WINAPI fe6_remove_ActualThemeChanged( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement6 *This, EventRegistrationToken token )
{
    return xaml_event_list_remove( &impl_from_IFrameworkElement6( This )->ev_actual_theme_changed, token );
}
static const IFrameworkElement6Vtbl fe6_vtbl =
{
    fe6_QueryInterface,
    fe6_AddRef,
    fe6_Release,
    fe6_GetIids,
    fe6_GetRuntimeClassName,
    fe6_GetTrustLevel,
    fe6_get_ActualTheme,
    fe6_add_ActualThemeChanged,
    fe6_remove_ActualThemeChanged,
};

struct xaml_evc_args
{
    IEffectiveViewportChangedEventArgs IEffectiveViewportChangedEventArgs_iface;
    LONG ref;
    Rect effective_viewport;
    Rect max_viewport;
    DOUBLE bring_x;
    DOUBLE bring_y;
};

static inline struct xaml_evc_args *evc_from_iface( IEffectiveViewportChangedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_evc_args, IEffectiveViewportChangedEventArgs_iface ); }

/* Real Windows 10 WinMD IID for Windows.UI.Xaml.IEffectiveViewportChangedEventArgs */
static const GUID IID_IEffectiveViewportChangedEventArgs_winmd =
    { 0x55ee2e81, 0x1c18, 0x59ed, { 0xbd, 0x3d, 0xc4, 0xca, 0x8f, 0xa7, 0xd1, 0x90 } };

static HRESULT WINAPI evc_QI( IEffectiveViewportChangedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IEffectiveViewportChangedEventArgs ) ||
        IsEqualGUID( r, &IID_IEffectiveViewportChangedEventArgs_winmd ))
    { *o = i; IEffectiveViewportChangedEventArgs_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI evc_AddRef( IEffectiveViewportChangedEventArgs *i ) { return InterlockedIncrement( &evc_from_iface( i )->ref ); }
static ULONG WINAPI evc_Release( IEffectiveViewportChangedEventArgs *i )
{
    struct xaml_evc_args *a = evc_from_iface( i );
    ULONG r = InterlockedDecrement( &a->ref );
    if (!r) free( a );
    return r;
}
static HRESULT WINAPI evc_GetIids( IEffectiveViewportChangedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI evc_GetRCN( IEffectiveViewportChangedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_EffectiveViewportChangedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_EffectiveViewportChangedEventArgs ), n ); }
static HRESULT WINAPI evc_GetTrust( IEffectiveViewportChangedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI evc_get_EffectiveViewport( IEffectiveViewportChangedEventArgs *i, Rect *v )
{
    if (!v) return E_POINTER;
    *v = evc_from_iface( i )->effective_viewport;
    return S_OK;
}
static HRESULT WINAPI evc_get_MaxViewport( IEffectiveViewportChangedEventArgs *i, Rect *v )
{
    if (!v) return E_POINTER;
    *v = evc_from_iface( i )->max_viewport;
    return S_OK;
}
static HRESULT WINAPI evc_get_BringIntoViewDistanceX( IEffectiveViewportChangedEventArgs *i, DOUBLE *v )
{
    if (!v) return E_POINTER;
    *v = evc_from_iface( i )->bring_x;
    return S_OK;
}
static HRESULT WINAPI evc_get_BringIntoViewDistanceY( IEffectiveViewportChangedEventArgs *i, DOUBLE *v )
{
    if (!v) return E_POINTER;
    *v = evc_from_iface( i )->bring_y;
    return S_OK;
}
static const IEffectiveViewportChangedEventArgsVtbl evc_vtbl =
{
    evc_QI, evc_AddRef, evc_Release, evc_GetIids, evc_GetRCN, evc_GetTrust,
    evc_get_EffectiveViewport, evc_get_MaxViewport, evc_get_BringIntoViewDistanceX, evc_get_BringIntoViewDistanceY
};

static IEffectiveViewportChangedEventArgs *create_evc_args( Rect ev, Rect max_vp, DOUBLE bx, DOUBLE by )
{
    struct xaml_evc_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->IEffectiveViewportChangedEventArgs_iface.lpVtbl = &evc_vtbl;
    a->ref = 1;
    a->effective_viewport = ev;
    a->max_viewport = max_vp;
    a->bring_x = bx;
    a->bring_y = by;
    return &a->IEffectiveViewportChangedEventArgs_iface;
}

static void fire_layout_updated_walk( struct xaml_uielement *root )
{
    struct xaml_frameworkelement *fe;
    UINT32 i, count;

    if (!root) return;
    fe = xaml_frameworkelement_from_inspectable( root->obj.outer );
    if (fe && !list_empty( &fe->ev_layout_updated.handlers ))
    {
        IEventHandler_IInspectable **cbs = NULL;
        UINT32 n = 0, cap = 0;
        struct xaml_event_entry *e;
        LIST_FOR_EACH_ENTRY( e, &fe->ev_layout_updated.handlers, struct xaml_event_entry, entry )
        {
            if (n >= cap)
            {
                UINT32 nc = cap ? cap * 2 : 4;
                IEventHandler_IInspectable **tmp = realloc( cbs, nc * sizeof(*cbs) );
                if (!tmp) break;
                cbs = tmp; cap = nc;
            }
            if (e->handler)
            {
                cbs[n] = (IEventHandler_IInspectable *)e->handler;
                IEventHandler_IInspectable_AddRef( cbs[n] );
                n++;
            }
        }
        for (i = 0; i < n; i++)
        {
            g_layout_perf.layout_upd_cbs++;
            IEventHandler_IInspectable_Invoke( cbs[i], NULL, NULL );
            IEventHandler_IInspectable_Release( cbs[i] );
        }
        free( cbs );
    }

    count = uie_chain_get_children_count( root );
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *ch = uie_chain_get_child( root, i );
        if (ch) fire_layout_updated_walk( ch );
    }
}

void xaml_frameworkelement_fire_layout_updated_tree( struct xaml_uielement *root )
{
    BOOL perf = elem_perf_enabled();
    INT64 t0 = perf ? elem_perf_now_us() : 0;
    fire_layout_updated_walk( root );
    if (perf)
    {
        g_layout_perf.layout_upd_us = elem_perf_now_us() - t0;
        if (g_layout_perf.measure_us + g_layout_perf.arrange_us + g_layout_perf.evp_us + g_layout_perf.layout_upd_us + g_layout_perf.loaded_us >= 5000)
        {
            MESSAGE( "[XAML_LAYOUT] load=%.2f/%.2f meas=%.2f(%u/%u) arr=%.2f(%u/%u) evp=%.2f(%u) upd=%.2f(%u) invM=%u invA=%u last=%s\n",
                     g_layout_perf.loading_us / 1000.0, g_layout_perf.loaded_us / 1000.0,
                     g_layout_perf.measure_us / 1000.0, g_layout_perf.measure_calls - g_layout_perf.measure_hits, g_layout_perf.measure_calls,
                     g_layout_perf.arrange_us / 1000.0, g_layout_perf.arrange_calls - g_layout_perf.arrange_hits, g_layout_perf.arrange_calls,
                     g_layout_perf.evp_us / 1000.0, g_layout_perf.evp_cbs,
                     g_layout_perf.layout_upd_us / 1000.0, g_layout_perf.layout_upd_cbs,
                     g_layout_perf.inv_measure_cnt, g_layout_perf.inv_arrange_cnt,
                     debugstr_w( g_layout_perf.last_inv_class ) );
        }
    }
}

static void notify_effective_viewport_walk( struct xaml_uielement *root, FLOAT abs_x, FLOAT abs_y, Rect clip_vp, Rect max_vp )
{
    struct xaml_frameworkelement *fe;
    UINT32 i, count;
    Rect child_vp = clip_vp;
    Rect child_max = max_vp;

    if (!root || root->visibility == Visibility_Collapsed) return;

    fe = xaml_frameworkelement_from_inspectable( root->obj.outer );
    if (fe && !list_empty( &fe->ev_effective_viewport_changed.handlers ))
    {
        Rect ev, ev_max;
        BOOL changed;
        ev.X = clip_vp.X - abs_x;
        ev.Y = clip_vp.Y - abs_y;
        ev.Width = clip_vp.Width;
        ev.Height = clip_vp.Height;
        ev_max.X = max_vp.X - abs_x;
        ev_max.Y = max_vp.Y - abs_y;
        ev_max.Width = max_vp.Width;
        ev_max.Height = max_vp.Height;
        changed = !fe->has_effective_viewport ||
                  fabsf( ev.X - fe->last_effective_viewport.X ) > 0.5f ||
                  fabsf( ev.Y - fe->last_effective_viewport.Y ) > 0.5f ||
                  fabsf( ev.Width - fe->last_effective_viewport.Width ) > 0.5f ||
                  fabsf( ev.Height - fe->last_effective_viewport.Height ) > 0.5f;
        if (changed)
        {
            IEffectiveViewportChangedEventArgs *args;
            DOUBLE bx = 0.0, by = 0.0;
            if (ev.X > root->render_size.Width) bx = ev.X - root->render_size.Width;
            else if (ev.X + ev.Width < 0.0f) bx = -(ev.X + ev.Width);
            if (ev.Y > root->render_size.Height) by = ev.Y - root->render_size.Height;
            else if (ev.Y + ev.Height < 0.0f) by = -(ev.Y + ev.Height);

            fe->last_effective_viewport = ev;
            fe->has_effective_viewport = TRUE;
            if (TRACE_ON(xaml) && root->obj.outer)
            {
                HSTRING rcn = NULL;
                const WCHAR *rn = L"";
                if (SUCCEEDED(IInspectable_GetRuntimeClassName( root->obj.outer, &rcn )) && rcn)
                    rn = WindowsGetStringRawBuffer( rcn, NULL );
                TRACE( "EffectiveViewport cid=%d %s(%p) abs=(%.1f,%.1f) ev=(%.1f,%.1f,%.1f,%.1f) max=(%.1f,%.1f,%.1f,%.1f) rsz=(%.1f,%.1f)\n",
                       root->obj.class_id, debugstr_w( rn ), root->obj.outer, abs_x, abs_y,
                       ev.X, ev.Y, ev.Width, ev.Height, ev_max.X, ev_max.Y, ev_max.Width, ev_max.Height,
                       root->render_size.Width, root->render_size.Height );
                if (rcn) WindowsDeleteString( rcn );
            }
            args = create_evc_args( ev, ev_max, bx, by );
            if (args)
            {
                __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_Windows__CUI__CXaml__CEffectiveViewportChangedEventArgs **cbs = NULL;
                IFrameworkElement *sender_fe = NULL;
                UINT32 n = 0, cap = 0;
                struct xaml_event_entry *e;
                IInspectable_QueryInterface( root->obj.outer, &IID_IFrameworkElement, (void **)&sender_fe );
                LIST_FOR_EACH_ENTRY( e, &fe->ev_effective_viewport_changed.handlers, struct xaml_event_entry, entry )
                {
                    if (n >= cap)
                    {
                        UINT32 nc = cap ? cap * 2 : 4;
                        void *tmp = realloc( cbs, nc * sizeof(*cbs) );
                        if (!tmp) break;
                        cbs = tmp; cap = nc;
                    }
                    if (e->handler)
                    {
                        cbs[n] = (void *)e->handler;
                        IUnknown_AddRef( (IUnknown *)cbs[n] );
                        n++;
                    }
                }
                for (i = 0; i < n; i++)
                {
                    g_layout_perf.evp_cbs++;
                    __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_Windows__CUI__CXaml__CEffectiveViewportChangedEventArgs_Invoke(
                            cbs[i], sender_fe ? sender_fe : &fe->IFrameworkElement_iface, args );
                    IUnknown_Release( (IUnknown *)cbs[i] );
                }
                free( cbs );
                if (sender_fe) IFrameworkElement_Release( sender_fe );
                IEffectiveViewportChangedEventArgs_Release( args );
            }
        }
    }

    {
        FLOAT child_base_x = abs_x, child_base_y = abs_y;

        if (root->obj.runtime_class_name &&
            !wcscmp( root->obj.runtime_class_name, RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer ))
        {
            IScrollViewer *sv = NULL;
            ScrollMode hm = ScrollMode_Enabled, vm = ScrollMode_Enabled;
            ScrollBarVisibility hsb = ScrollBarVisibility_Disabled, vsb = ScrollBarVisibility_Visible;
            DOUBLE hoff = 0.0, voff = 0.0;
            BOOL clip_h, clip_v;

            if (SUCCEEDED(IInspectable_QueryInterface( root->obj.outer, &IID_IScrollViewer, (void **)&sv )) && sv)
            {
                IScrollViewer_get_HorizontalScrollMode( sv, &hm );
                IScrollViewer_get_VerticalScrollMode( sv, &vm );
                IScrollViewer_get_HorizontalScrollBarVisibility( sv, &hsb );
                IScrollViewer_get_VerticalScrollBarVisibility( sv, &vsb );
                IScrollViewer_get_HorizontalOffset( sv, &hoff );
                IScrollViewer_get_VerticalOffset( sv, &voff );
                IScrollViewer_Release( sv );
            }
            clip_h = (hm != ScrollMode_Disabled && hsb != ScrollBarVisibility_Disabled && root->render_size.Width > 2.0f);
            clip_v = (vm != ScrollMode_Disabled && vsb != ScrollBarVisibility_Disabled && root->render_size.Height > 2.0f);

            if (clip_h)
            {
                FLOAT l = fmaxf( child_vp.X, abs_x );
                FLOAT r = fminf( child_vp.X + child_vp.Width, abs_x + root->render_size.Width );
                child_vp.X = l;
                child_vp.Width = fmaxf( 0.0f, r - l );
                child_max.X = abs_x;
                child_max.Width = root->render_size.Width;
            }
            if (clip_v)
            {
                FLOAT t = fmaxf( child_vp.Y, abs_y );
                FLOAT b = fminf( child_vp.Y + child_vp.Height, abs_y + root->render_size.Height );
                child_vp.Y = t;
                child_vp.Height = fmaxf( 0.0f, b - t );
                child_max.Y = abs_y;
                child_max.Height = root->render_size.Height;
            }
            child_base_x -= (FLOAT)hoff;
            child_base_y -= (FLOAT)voff;
        }

        count = uie_chain_get_children_count( root );
        for (i = 0; i < count; i++)
        {
            struct xaml_uielement *ch = uie_chain_get_child( root, i );
            if (ch)
                notify_effective_viewport_walk( ch, child_base_x + ch->final_rect.X, child_base_y + ch->final_rect.Y, child_vp, child_max );
        }
    }
}

void xaml_frameworkelement_notify_effective_viewport_tree( struct xaml_uielement *root, FLOAT abs_x, FLOAT abs_y, Rect clip_vp )
{
    BOOL perf = elem_perf_enabled();
    INT64 t0 = perf ? elem_perf_now_us() : 0;
    notify_effective_viewport_walk( root, abs_x, abs_y, clip_vp, clip_vp );
    if (perf) g_layout_perf.evp_us = elem_perf_now_us() - t0;
}

DEFINE_XAML_IINSPECTABLE( fe7, IFrameworkElement7, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe7_get_IsLoaded( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement7 *This, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IFrameworkElement7( This )->is_loaded;
    return S_OK;
}
static HRESULT WINAPI fe7_add_EffectiveViewportChanged( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement7 *This, __FITypedEventHandler_2_Windows__CUI__CXaml__CFrameworkElement_Windows__CUI__CXaml__CEffectiveViewportChangedEventArgs *handler, EventRegistrationToken *token )
{
    struct xaml_frameworkelement *fe = impl_from_IFrameworkElement7( This );
    struct xaml_window *win = xaml_get_current_window();
    HRESULT hr;
    fe->has_effective_viewport = FALSE;
    hr = xaml_event_list_add( &fe->ev_effective_viewport_changed, (IUnknown *)handler, token );
    if (SUCCEEDED(hr) && win && win->activated)
    {
        const struct xaml_render_backend *rb = xaml_get_render_backend();
        win->layout_dirty = TRUE;
        if (rb && rb->invalidate_window) rb->invalidate_window( win );
    }
    return hr;
}
static HRESULT WINAPI fe7_remove_EffectiveViewportChanged( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement7 *This, EventRegistrationToken token )
{
    return xaml_event_list_remove( &impl_from_IFrameworkElement7( This )->ev_effective_viewport_changed, token );
}
static const IFrameworkElement7Vtbl fe7_vtbl =
{
    fe7_QueryInterface,
    fe7_AddRef,
    fe7_Release,
    fe7_GetIids,
    fe7_GetRuntimeClassName,
    fe7_GetTrustLevel,
    fe7_get_IsLoaded,
    fe7_add_EffectiveViewportChanged,
    fe7_remove_EffectiveViewportChanged,
};

DEFINE_XAML_IINSPECTABLE( fe_ov2, IFrameworkElementOverrides2, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe_ov2_GoToElementStateCore( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementOverrides2 *This, HSTRING state_name, boolean use_transitions, boolean *result )
{
    return S_OK;
}
static const IFrameworkElementOverrides2Vtbl fe_ov2_vtbl =
{
    fe_ov2_QueryInterface,
    fe_ov2_AddRef,
    fe_ov2_Release,
    fe_ov2_GetIids,
    fe_ov2_GetRuntimeClassName,
    fe_ov2_GetTrustLevel,
    fe_ov2_GoToElementStateCore,
};

DEFINE_XAML_IINSPECTABLE( fe_pr7, IFrameworkElementProtected7, struct xaml_frameworkelement, &impl->ui.obj )
static HRESULT WINAPI fe_pr7_InvalidateViewport( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementProtected7 *This )
{
    struct xaml_frameworkelement *fe = impl_from_IFrameworkElementProtected7( This );
    struct xaml_window *win = xaml_get_current_window();
    fe->has_effective_viewport = FALSE;
    if (win && win->activated)
    {
        const struct xaml_render_backend *rb = xaml_get_render_backend();
        win->layout_dirty = TRUE;
        if (rb && rb->invalidate_window) rb->invalidate_window( win );
    }
    return S_OK;
}
static const IFrameworkElementProtected7Vtbl fe_pr7_vtbl =
{
    fe_pr7_QueryInterface,
    fe_pr7_AddRef,
    fe_pr7_Release,
    fe_pr7_GetIids,
    fe_pr7_GetRuntimeClassName,
    fe_pr7_GetTrustLevel,
    fe_pr7_InvalidateViewport,
};

DEFINE_IINSPECTABLE( fes1, IFrameworkElementStatics, struct fe_factory, IActivationFactory_iface )
static HRESULT WINAPI fes1_get_TagProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_TAG );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_LanguageProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_LANGUAGE );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_ActualWidthProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_ACTUAL_WIDTH );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_ActualHeightProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_ACTUAL_HEIGHT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_WidthProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_WIDTH );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_HeightProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_HEIGHT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_MinWidthProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_MIN_WIDTH );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_MaxWidthProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_MAX_WIDTH );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_MinHeightProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_MIN_HEIGHT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_MaxHeightProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_MAX_HEIGHT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_HorizontalAlignmentProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_HORIZONTAL_ALIGNMENT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_VerticalAlignmentProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_VERTICAL_ALIGNMENT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_MarginProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_MARGIN );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_NameProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_NAME );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_DataContextProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_DATA_CONTEXT );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_StyleProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_STYLE );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes1_get_FlowDirectionProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_FLOW_DIRECTION );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IFrameworkElementStaticsVtbl fes1_vtbl =
{
    fes1_QueryInterface,
    fes1_AddRef,
    fes1_Release,
    fes1_GetIids,
    fes1_GetRuntimeClassName,
    fes1_GetTrustLevel,
    fes1_get_TagProperty,
    fes1_get_LanguageProperty,
    fes1_get_ActualWidthProperty,
    fes1_get_ActualHeightProperty,
    fes1_get_WidthProperty,
    fes1_get_HeightProperty,
    fes1_get_MinWidthProperty,
    fes1_get_MaxWidthProperty,
    fes1_get_MinHeightProperty,
    fes1_get_MaxHeightProperty,
    fes1_get_HorizontalAlignmentProperty,
    fes1_get_VerticalAlignmentProperty,
    fes1_get_MarginProperty,
    fes1_get_NameProperty,
    fes1_get_DataContextProperty,
    fes1_get_StyleProperty,
    fes1_get_FlowDirectionProperty,
};

DEFINE_IINSPECTABLE( fes2, IFrameworkElementStatics2, struct fe_factory, IActivationFactory_iface )
static HRESULT WINAPI fes2_get_RequestedThemeProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics2 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_REQUESTED_THEME );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IFrameworkElementStatics2Vtbl fes2_vtbl =
{
    fes2_QueryInterface,
    fes2_AddRef,
    fes2_Release,
    fes2_GetIids,
    fes2_GetRuntimeClassName,
    fes2_GetTrustLevel,
    fes2_get_RequestedThemeProperty,
};

DEFINE_IINSPECTABLE( fes4, IFrameworkElementStatics4, struct fe_factory, IActivationFactory_iface )
static HRESULT WINAPI fes4_get_AllowFocusOnInteractionProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_ALLOW_FOCUS_ON_INTERACTION );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes4_get_FocusVisualMarginProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_FOCUS_VISUAL_MARGIN );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes4_get_FocusVisualSecondaryThicknessProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_FOCUS_VISUAL_SECONDARY_THICKNESS );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes4_get_FocusVisualPrimaryThicknessProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_FOCUS_VISUAL_PRIMARY_THICKNESS );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI fes4_get_FocusVisualSecondaryBrushProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI fes4_get_FocusVisualPrimaryBrushProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    if (value) *value = NULL;
    return S_OK;
}
static HRESULT WINAPI fes4_get_AllowFocusWhenDisabledProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics4 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_ALLOW_FOCUS_WHEN_DISABLED );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IFrameworkElementStatics4Vtbl fes4_vtbl =
{
    fes4_QueryInterface,
    fes4_AddRef,
    fes4_Release,
    fes4_GetIids,
    fes4_GetRuntimeClassName,
    fes4_GetTrustLevel,
    fes4_get_AllowFocusOnInteractionProperty,
    fes4_get_FocusVisualMarginProperty,
    fes4_get_FocusVisualSecondaryThicknessProperty,
    fes4_get_FocusVisualPrimaryThicknessProperty,
    fes4_get_FocusVisualSecondaryBrushProperty,
    fes4_get_FocusVisualPrimaryBrushProperty,
    fes4_get_AllowFocusWhenDisabledProperty,
};

DEFINE_IINSPECTABLE( fes5, IFrameworkElementStatics5, struct fe_factory, IActivationFactory_iface )
static HRESULT WINAPI fes5_DeferTree( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics5 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyObject *element )
{
    return S_OK;
}
static const IFrameworkElementStatics5Vtbl fes5_vtbl =
{
    fes5_QueryInterface,
    fes5_AddRef,
    fes5_Release,
    fes5_GetIids,
    fes5_GetRuntimeClassName,
    fes5_GetTrustLevel,
    fes5_DeferTree,
};

DEFINE_IINSPECTABLE( fes6, IFrameworkElementStatics6, struct fe_factory, IActivationFactory_iface )
static HRESULT WINAPI fes6_get_ActualThemeProperty( __x_ABI_CWindows_CUI_CXaml_CIFrameworkElementStatics6 *This, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_FE_ACTUAL_THEME );
    if (!value) return E_POINTER;
    *value = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*value) IDependencyProperty_AddRef( *value );
    return S_OK;
}
static const IFrameworkElementStatics6Vtbl fes6_vtbl =
{
    fes6_QueryInterface,
    fes6_AddRef,
    fes6_Release,
    fes6_GetIids,
    fes6_GetRuntimeClassName,
    fes6_GetTrustLevel,
    fes6_get_ActualThemeProperty,
};

static inline struct xaml_uielement *impl_from_IAnimationObject( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *iface )
{ return CONTAINING_RECORD( iface, struct xaml_uielement, IAnimationObject_iface ); }
static HRESULT WINAPI uie_anim_QueryInterface( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( impl_from_IAnimationObject( i )->obj.outer, r, o ); }
static ULONG WINAPI uie_anim_AddRef( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *i )
{ return IInspectable_AddRef( impl_from_IAnimationObject( i )->obj.outer ); }
static ULONG WINAPI uie_anim_Release( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *i )
{ return IInspectable_Release( impl_from_IAnimationObject( i )->obj.outer ); }
static HRESULT WINAPI uie_anim_GetIids( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *i, ULONG *c, IID **id )
{ return IInspectable_GetIids( impl_from_IAnimationObject( i )->obj.outer, c, id ); }
static HRESULT WINAPI uie_anim_GetRuntimeClassName( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *i, HSTRING *n )
{ return IInspectable_GetRuntimeClassName( impl_from_IAnimationObject( i )->obj.outer, n ); }
static HRESULT WINAPI uie_anim_GetTrustLevel( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *i, TrustLevel *t )
{ return IInspectable_GetTrustLevel( impl_from_IAnimationObject( i )->obj.outer, t ); }
static HRESULT WINAPI uie_anim_PopulatePropertyInfo( __x_ABI_CWindows_CUI_CComposition_CIAnimationObject *This,
        HSTRING property_name, __x_ABI_CWindows_CUI_CComposition_CIAnimationPropertyInfo *property_info )
{
    if (property_info)
        __x_ABI_CWindows_CUI_CComposition_CIAnimationPropertyInfo_put_AccessMode( property_info,
                AnimationPropertyAccessMode_ReadWrite );
    return S_OK;
}
static const __x_ABI_CWindows_CUI_CComposition_CIAnimationObjectVtbl uie_anim_vtbl =
{
    uie_anim_QueryInterface,
    uie_anim_AddRef,
    uie_anim_Release,
    uie_anim_GetIids,
    uie_anim_GetRuntimeClassName,
    uie_anim_GetTrustLevel,
    uie_anim_PopulatePropertyInfo,
};

static inline struct xaml_uielement *impl_from_IVisualElement( __x_ABI_CWindows_CUI_CComposition_CIVisualElement *iface )
{ return CONTAINING_RECORD( iface, struct xaml_uielement, IVisualElement_iface ); }
static HRESULT WINAPI uie_visel_QueryInterface( __x_ABI_CWindows_CUI_CComposition_CIVisualElement *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( impl_from_IVisualElement( i )->obj.outer, r, o ); }
static ULONG WINAPI uie_visel_AddRef( __x_ABI_CWindows_CUI_CComposition_CIVisualElement *i )
{ return IInspectable_AddRef( impl_from_IVisualElement( i )->obj.outer ); }
static ULONG WINAPI uie_visel_Release( __x_ABI_CWindows_CUI_CComposition_CIVisualElement *i )
{ return IInspectable_Release( impl_from_IVisualElement( i )->obj.outer ); }
static HRESULT WINAPI uie_visel_GetIids( __x_ABI_CWindows_CUI_CComposition_CIVisualElement *i, ULONG *c, IID **id )
{ return IInspectable_GetIids( impl_from_IVisualElement( i )->obj.outer, c, id ); }
static HRESULT WINAPI uie_visel_GetRuntimeClassName( __x_ABI_CWindows_CUI_CComposition_CIVisualElement *i, HSTRING *n )
{ return IInspectable_GetRuntimeClassName( impl_from_IVisualElement( i )->obj.outer, n ); }
static HRESULT WINAPI uie_visel_GetTrustLevel( __x_ABI_CWindows_CUI_CComposition_CIVisualElement *i, TrustLevel *t )
{ return IInspectable_GetTrustLevel( impl_from_IVisualElement( i )->obj.outer, t ); }
static const __x_ABI_CWindows_CUI_CComposition_CIVisualElementVtbl uie_visel_vtbl =
{
    uie_visel_QueryInterface,
    uie_visel_AddRef,
    uie_visel_Release,
    uie_visel_GetIids,
    uie_visel_GetRuntimeClassName,
    uie_visel_GetTrustLevel,
};

void xaml_uielement_init( struct xaml_uielement *elem, enum xaml_class_id class_id,
                          const WCHAR *runtime_class_name,
                          const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_object_init( &elem->obj, class_id, runtime_class_name, hooks ? hooks : &xaml_uielement_hooks, outer );
    elem->obj.is_uielement = 1;
    elem->IUIElement_iface.lpVtbl = &uie_vtbl;
    elem->IUIElement2_iface.lpVtbl = &uie2_vtbl;
    elem->IUIElement3_iface.lpVtbl = &uie3_vtbl;
    elem->IUIElement4_iface.lpVtbl = &uie4_vtbl;
    elem->IUIElement5_iface.lpVtbl = &uie5_vtbl;
    elem->IUIElement7_iface.lpVtbl = &uie7_vtbl;
    elem->IUIElement8_iface.lpVtbl = &uie8_vtbl;
    elem->IUIElement9_iface.lpVtbl = &uie9_vtbl;
    elem->IUIElement10_iface.lpVtbl = &uie10_vtbl;
    elem->IUIElementOverrides_iface.lpVtbl = &uie_ov_vtbl;
    elem->IUIElementOverrides7_iface.lpVtbl = &uie_ov7_vtbl;
    elem->IUIElementOverrides8_iface.lpVtbl = &uie_ov8_vtbl;
    elem->IUIElementOverrides9_iface.lpVtbl = &uie_ov9_vtbl;
    elem->IAnimationObject_iface.lpVtbl = &uie_anim_vtbl;
    elem->IVisualElement_iface.lpVtbl = &uie_visel_vtbl;
    elem->opacity = 1.0;
    elem->visibility = Visibility_Visible;
    elem->is_hit_test_visible = TRUE;
    elem->use_layout_rounding = TRUE;
    elem->is_tap_enabled = TRUE;
    elem->is_double_tap_enabled = TRUE;
    elem->is_right_tap_enabled = TRUE;
    elem->is_holding_enabled = TRUE;
    elem->manipulation_mode = ManipulationModes_System;
    elem->measure_dirty = TRUE;
    elem->arrange_dirty = TRUE;
    elem->render_dirty = TRUE;
    xaml_event_list_init( &elem->ev_key_up );
    xaml_event_list_init( &elem->ev_key_down );
    xaml_event_list_init( &elem->ev_got_focus );
    xaml_event_list_init( &elem->ev_lost_focus );
    xaml_event_list_init( &elem->ev_getting_focus );
    xaml_event_list_init( &elem->ev_losing_focus );
    xaml_event_list_init( &elem->ev_pointer_pressed );
    xaml_event_list_init( &elem->ev_pointer_moved );
    xaml_event_list_init( &elem->ev_pointer_released );
    xaml_event_list_init( &elem->ev_pointer_entered );
    xaml_event_list_init( &elem->ev_pointer_exited );
    xaml_event_list_init( &elem->ev_pointer_wheel_changed );
    xaml_event_list_init( &elem->ev_tapped );
    xaml_event_list_init( &elem->ev_double_tapped );
    xaml_event_list_init( &elem->ev_right_tapped );
    xaml_event_list_init( &elem->ev_holding );
    TRACE( "UIElement init %p (%s)\n", elem, debugstr_w( runtime_class_name ) );
}

void xaml_frameworkelement_init( struct xaml_frameworkelement *fe, enum xaml_class_id class_id,
                                 const WCHAR *runtime_class_name,
                                 const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_uielement_init( &fe->ui, class_id, runtime_class_name, hooks ? hooks : &xaml_frameworkelement_hooks, outer );
    fe->ui.obj.is_frameworkelement = 1;
    fe->IFrameworkElement_iface.lpVtbl = &fe_vtbl;
    fe->IFrameworkElement2_iface.lpVtbl = &fe2_vtbl;
    fe->IFrameworkElement3_iface.lpVtbl = &fe3_vtbl;
    fe->IFrameworkElement4_iface.lpVtbl = &fe4_vtbl;
    fe->IFrameworkElement6_iface.lpVtbl = &fe6_vtbl;
    fe->IFrameworkElement7_iface.lpVtbl = &fe7_vtbl;
    fe->IFrameworkElementOverrides_iface.lpVtbl = &fe_ov_vtbl;
    fe->IFrameworkElementOverrides2_iface.lpVtbl = &fe_ov2_vtbl;
    fe->IFrameworkElementProtected7_iface.lpVtbl = &fe_pr7_vtbl;
    fe->width = NAN;
    fe->height = NAN;
    fe->min_width = 0.0;
    fe->max_width = INFINITY;
    fe->min_height = 0.0;
    fe->max_height = INFINITY;
    fe->halign = HorizontalAlignment_Stretch;
    fe->valign = VerticalAlignment_Stretch;
    {
        struct xaml_application *app = xaml_get_current_application();
        ApplicationTheme app_th = app ? app->requested_theme : xaml_get_system_application_theme();
        fe->actual_theme = (app_th == ApplicationTheme_Dark) ? ElementTheme_Dark : ElementTheme_Light;
    }
    fe->allow_focus_on_interaction = TRUE;
    xaml_event_list_init( &fe->ev_loaded );
    xaml_event_list_init( &fe->ev_unloaded );
    xaml_event_list_init( &fe->ev_size_changed );
    xaml_event_list_init( &fe->ev_layout_updated );
    xaml_event_list_init( &fe->ev_data_context_changed );
    xaml_event_list_init( &fe->ev_loading );
    xaml_event_list_init( &fe->ev_actual_theme_changed );
    xaml_event_list_init( &fe->ev_effective_viewport_changed );
}

/* UIElement Factory */
static inline struct uie_factory *uief_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct uie_factory, IActivationFactory_iface ); }
static HRESULT WINAPI uief_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct uie_factory *impl = uief_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics ))   { *o = &impl->IUIElementStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics2 ))  { *o = &impl->IUIElementStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics3 ))  { *o = &impl->IUIElementStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics4 ))  { *o = &impl->IUIElementStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics5 ))  { *o = &impl->IUIElementStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics6 ))  { *o = &impl->IUIElementStatics6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics7 ))  { *o = &impl->IUIElementStatics7_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics8 ))  { *o = &impl->IUIElementStatics8_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics9 ))  { *o = &impl->IUIElementStatics9_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUIElementStatics10 )) { *o = &impl->IUIElementStatics10_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl uief_vtbl = { uief_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
static struct uie_factory uief_inst =
{
    { &uief_vtbl }, { &uies1_vtbl }, { &uies2_vtbl }, { &uies3_vtbl }, { &uies4_vtbl }, { &uies5_vtbl },
    { &uies6_vtbl }, { &uies7_vtbl }, { &uies8_vtbl }, { &uies9_vtbl }, { &uies10_vtbl },
};
IActivationFactory *uielement_factory = &uief_inst.IActivationFactory_iface;

/* FrameworkElement Factory */
static inline struct fe_factory *fef_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fe_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fef_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct fe_factory *impl = fef_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementFactory )) { *o = &impl->IFrameworkElementFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementStatics ))  { *o = &impl->IFrameworkElementStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementStatics2 )) { *o = &impl->IFrameworkElementStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementStatics4 )) { *o = &impl->IFrameworkElementStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementStatics5 )) { *o = &impl->IFrameworkElementStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkElementStatics6 )) { *o = &impl->IFrameworkElementStatics6_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl fef_vtbl = { fef_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
DEFINE_IINSPECTABLE( fef_cf, IFrameworkElementFactory, struct fe_factory, IActivationFactory_iface )
static HRESULT WINAPI fef_cf_CreateInstance( IFrameworkElementFactory *i, IInspectable *outer, IInspectable **inner, IFrameworkElement **out )
{
    struct xaml_frameworkelement *fe;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    fe = calloc( 1, sizeof(*fe) );
    if (!fe) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( fe, XAML_CLASS_FRAMEWORK_ELEMENT, RuntimeClass_Windows_UI_Xaml_FrameworkElement, &xaml_frameworkelement_hooks, outer );
    if (inner) { *inner = &fe->ui.obj.inner_inspectable; *out = &fe->IFrameworkElement_iface; IInspectable_AddRef( fe->ui.obj.outer ); }
    else *out = &fe->IFrameworkElement_iface;
    return S_OK;
}
static const IFrameworkElementFactoryVtbl fef_cf_vtbl = { fef_cf_QueryInterface, fef_cf_AddRef, fef_cf_Release, fef_cf_GetIids, fef_cf_GetRuntimeClassName, fef_cf_GetTrustLevel, fef_cf_CreateInstance };
static struct fe_factory fef_inst =
{
    { &fef_vtbl }, { &fef_cf_vtbl }, { &fes1_vtbl }, { &fes2_vtbl }, { &fes4_vtbl }, { &fes5_vtbl }, { &fes6_vtbl },
};
IActivationFactory *framework_element_factory = &fef_inst.IActivationFactory_iface;

/* ============================================================================
 * Hosting: ElementCompositionPreview, DesktopWindowXamlSource, WindowsXamlManager
 * ============================================================================ */
struct ecp_factory
{
    IActivationFactory IActivationFactory_iface;
    IElementCompositionPreviewStatics IElementCompositionPreviewStatics_iface;
    IElementCompositionPreviewStatics2 IElementCompositionPreviewStatics2_iface;
    IElementCompositionPreviewStatics3 IElementCompositionPreviewStatics3_iface;
};
static inline struct ecp_factory *ecpf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ecp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ecpf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ecp_factory *impl = ecpf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IElementCompositionPreviewStatics ))  { *o = &impl->IElementCompositionPreviewStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IElementCompositionPreviewStatics2 )) { *o = &impl->IElementCompositionPreviewStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IElementCompositionPreviewStatics3 )) { *o = &impl->IElementCompositionPreviewStatics3_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl ecpf_vtbl = { ecpf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };

DEFINE_IINSPECTABLE( ecp1, IElementCompositionPreviewStatics, struct ecp_factory, IActivationFactory_iface )
static HRESULT WINAPI ecp1_GetElementVisual( IElementCompositionPreviewStatics *i, IUIElement *elem, IVisual **res )
{
    struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)elem );
    if (!res) return E_POINTER;
    *res = NULL;
    if (!u) return E_INVALIDARG;
    *res = uie_ensure_visual( u );
    if (*res) __x_ABI_CWindows_CUI_CComposition_CIVisual_AddRef( *res );
    return S_OK;
}
static HRESULT WINAPI ecp1_GetElementChildVisual( IElementCompositionPreviewStatics *i, IUIElement *elem, IVisual **res )
{
    struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)elem );
    if (!res) return E_POINTER;
    *res = (u && u->child_visual) ? u->child_visual : NULL;
    if (*res) __x_ABI_CWindows_CUI_CComposition_CIVisual_AddRef( *res );
    return S_OK;
}
static HRESULT WINAPI ecp1_SetElementChildVisual( IElementCompositionPreviewStatics *i, IUIElement *elem, IVisual *vis )
{
    struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)elem );
    struct xaml_window *win = xaml_get_current_window();
    if (!u) return E_INVALIDARG;
    if (u->child_visual) __x_ABI_CWindows_CUI_CComposition_CIVisual_Release( u->child_visual );
    u->child_visual = vis;
    if (vis) __x_ABI_CWindows_CUI_CComposition_CIVisual_AddRef( vis );
    if (win && win->activated)
    {
        const struct xaml_render_backend *rb = xaml_get_render_backend();
        if (rb && rb->invalidate_window) rb->invalidate_window( win );
    }
    return S_OK;
}
static HRESULT WINAPI ecp1_GetScrollViewerPropSet( IElementCompositionPreviewStatics *i, IScrollViewer *sv, ICompositionPropertySet **res )
{
    struct xaml_window *win = xaml_get_current_window();
    ICompositor *comp = NULL;
    if (!res) return E_POINTER;
    *res = NULL;
    if (win && SUCCEEDED(IWindow3_get_Compositor( &win->IWindow3_iface, &comp )) && comp)
    {
        __x_ABI_CWindows_CUI_CComposition_CICompositor_CreatePropertySet( comp, res );
        __x_ABI_CWindows_CUI_CComposition_CICompositor_Release( comp );
    }
    return S_OK;
}
static const IElementCompositionPreviewStaticsVtbl ecp1_vtbl =
{ ecp1_QueryInterface, ecp1_AddRef, ecp1_Release, ecp1_GetIids, ecp1_GetRuntimeClassName, ecp1_GetTrustLevel, ecp1_GetElementVisual, ecp1_GetElementChildVisual, ecp1_SetElementChildVisual, ecp1_GetScrollViewerPropSet };

DEFINE_IINSPECTABLE( ecp2, IElementCompositionPreviewStatics2, struct ecp_factory, IActivationFactory_iface )
static HRESULT WINAPI ecp2_SetImplicitShow( IElementCompositionPreviewStatics2 *i, IUIElement *e, ICompositionAnimationBase *a ) { return S_OK; }
static HRESULT WINAPI ecp2_SetImplicitHide( IElementCompositionPreviewStatics2 *i, IUIElement *e, ICompositionAnimationBase *a ) { return S_OK; }
static HRESULT WINAPI ecp2_SetIsTranslationEnabled( IElementCompositionPreviewStatics2 *i, IUIElement *e, boolean v )
{
    struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)e );
    if (u) u->is_translation_enabled = v;
    return S_OK;
}
static HRESULT WINAPI ecp2_GetPointerPosPropSet( IElementCompositionPreviewStatics2 *i, IUIElement *e, ICompositionPropertySet **res )
{ return ecp1_GetScrollViewerPropSet( NULL, NULL, res ); }
static const IElementCompositionPreviewStatics2Vtbl ecp2_vtbl =
{ ecp2_QueryInterface, ecp2_AddRef, ecp2_Release, ecp2_GetIids, ecp2_GetRuntimeClassName, ecp2_GetTrustLevel, ecp2_SetImplicitShow, ecp2_SetImplicitHide, ecp2_SetIsTranslationEnabled, ecp2_GetPointerPosPropSet };

DEFINE_IINSPECTABLE( ecp3, IElementCompositionPreviewStatics3, struct ecp_factory, IActivationFactory_iface )
static HRESULT WINAPI ecp3_SetAppWindowContent( IElementCompositionPreviewStatics3 *i, IInspectable *w, IUIElement *c ) { return S_OK; }
static HRESULT WINAPI ecp3_GetAppWindowContent( IElementCompositionPreviewStatics3 *i, IInspectable *w, IUIElement **c ) { if (c) *c = NULL; return S_OK; }
static const IElementCompositionPreviewStatics3Vtbl ecp3_vtbl =
{ ecp3_QueryInterface, ecp3_AddRef, ecp3_Release, ecp3_GetIids, ecp3_GetRuntimeClassName, ecp3_GetTrustLevel, ecp3_SetAppWindowContent, ecp3_GetAppWindowContent };

static struct ecp_factory ecpf_inst = { { &ecpf_vtbl }, { &ecp1_vtbl }, { &ecp2_vtbl }, { &ecp3_vtbl } };
IActivationFactory *element_composition_preview_factory = &ecpf_inst.IActivationFactory_iface;

/* XamlSourceFocusNavigationRequest & Result */
struct xaml_focus_nav_req { IXamlSourceFocusNavigationRequest IXamlSourceFocusNavigationRequest_iface; LONG ref; XamlSourceFocusNavigationReason reason; Rect hint; GUID corr; };
static inline struct xaml_focus_nav_req *fnr_from_iface( IXamlSourceFocusNavigationRequest *i ) { return CONTAINING_RECORD( i, struct xaml_focus_nav_req, IXamlSourceFocusNavigationRequest_iface ); }
static HRESULT WINAPI fnr_QI( IXamlSourceFocusNavigationRequest *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IXamlSourceFocusNavigationRequest )) { *o = i; InterlockedIncrement( &fnr_from_iface( i )->ref ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI fnr_AddRef( IXamlSourceFocusNavigationRequest *i ) { return InterlockedIncrement( &fnr_from_iface( i )->ref ); }
static ULONG WINAPI fnr_Release( IXamlSourceFocusNavigationRequest *i ) { struct xaml_focus_nav_req *impl = fnr_from_iface( i ); ULONG ref = InterlockedDecrement( &impl->ref ); if (!ref) free( impl ); return ref; }
static HRESULT WINAPI fnr_GetIids( IXamlSourceFocusNavigationRequest *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fnr_GetRuntimeClassName( IXamlSourceFocusNavigationRequest *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Hosting_XamlSourceFocusNavigationRequest, wcslen( RuntimeClass_Windows_UI_Xaml_Hosting_XamlSourceFocusNavigationRequest ), n ); }
static HRESULT WINAPI fnr_GetTrustLevel( IXamlSourceFocusNavigationRequest *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fnr_get_Reason( IXamlSourceFocusNavigationRequest *i, XamlSourceFocusNavigationReason *v ) { *v = fnr_from_iface( i )->reason; return S_OK; }
static HRESULT WINAPI fnr_get_HintRect( IXamlSourceFocusNavigationRequest *i, Rect *v ) { *v = fnr_from_iface( i )->hint; return S_OK; }
static HRESULT WINAPI fnr_get_CorrelationId( IXamlSourceFocusNavigationRequest *i, GUID *v ) { *v = fnr_from_iface( i )->corr; return S_OK; }
static const IXamlSourceFocusNavigationRequestVtbl fnr_vtbl = { fnr_QI, fnr_AddRef, fnr_Release, fnr_GetIids, fnr_GetRuntimeClassName, fnr_GetTrustLevel, fnr_get_Reason, fnr_get_HintRect, fnr_get_CorrelationId };

struct fnr_factory { IActivationFactory IActivationFactory_iface; IXamlSourceFocusNavigationRequestFactory IXamlSourceFocusNavigationRequestFactory_iface; };
static inline struct fnr_factory *fnrf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fnr_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fnrf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct fnr_factory *impl = fnrf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlSourceFocusNavigationRequestFactory )) { *o = &impl->IXamlSourceFocusNavigationRequestFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl fnrf_vtbl = { fnrf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
DEFINE_IINSPECTABLE( fnrf_cf, IXamlSourceFocusNavigationRequestFactory, struct fnr_factory, IActivationFactory_iface )
static HRESULT fnr_create( XamlSourceFocusNavigationReason r, Rect h, GUID c, IXamlSourceFocusNavigationRequest **out )
{
    struct xaml_focus_nav_req *p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    p->IXamlSourceFocusNavigationRequest_iface.lpVtbl = &fnr_vtbl; p->ref = 1; p->reason = r; p->hint = h; p->corr = c;
    *out = &p->IXamlSourceFocusNavigationRequest_iface; return S_OK;
}
static HRESULT WINAPI fnrf_Create1( IXamlSourceFocusNavigationRequestFactory *i, XamlSourceFocusNavigationReason r, IXamlSourceFocusNavigationRequest **o ) { Rect h = {0}; GUID g = {0}; return fnr_create( r, h, g, o ); }
static HRESULT WINAPI fnrf_Create2( IXamlSourceFocusNavigationRequestFactory *i, XamlSourceFocusNavigationReason r, Rect h, IXamlSourceFocusNavigationRequest **o ) { GUID g = {0}; return fnr_create( r, h, g, o ); }
static HRESULT WINAPI fnrf_Create3( IXamlSourceFocusNavigationRequestFactory *i, XamlSourceFocusNavigationReason r, Rect h, GUID g, IXamlSourceFocusNavigationRequest **o ) { return fnr_create( r, h, g, o ); }
static const IXamlSourceFocusNavigationRequestFactoryVtbl fnrf_cf_vtbl = { fnrf_cf_QueryInterface, fnrf_cf_AddRef, fnrf_cf_Release, fnrf_cf_GetIids, fnrf_cf_GetRuntimeClassName, fnrf_cf_GetTrustLevel, fnrf_Create1, fnrf_Create2, fnrf_Create3 };
static struct fnr_factory fnrf_inst = { { &fnrf_vtbl }, { &fnrf_cf_vtbl } };
IActivationFactory *xaml_source_focus_nav_request_factory = &fnrf_inst.IActivationFactory_iface;

struct xaml_focus_nav_res { IXamlSourceFocusNavigationResult IXamlSourceFocusNavigationResult_iface; LONG ref; boolean moved; };
static inline struct xaml_focus_nav_res *fnres_from_iface( IXamlSourceFocusNavigationResult *i ) { return CONTAINING_RECORD( i, struct xaml_focus_nav_res, IXamlSourceFocusNavigationResult_iface ); }
static HRESULT WINAPI fnres_QI( IXamlSourceFocusNavigationResult *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IXamlSourceFocusNavigationResult )) { *o = i; InterlockedIncrement( &fnres_from_iface( i )->ref ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI fnres_AddRef( IXamlSourceFocusNavigationResult *i ) { return InterlockedIncrement( &fnres_from_iface( i )->ref ); }
static ULONG WINAPI fnres_Release( IXamlSourceFocusNavigationResult *i ) { struct xaml_focus_nav_res *impl = fnres_from_iface( i ); ULONG ref = InterlockedDecrement( &impl->ref ); if (!ref) free( impl ); return ref; }
static HRESULT WINAPI fnres_GetIids( IXamlSourceFocusNavigationResult *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fnres_GetRuntimeClassName( IXamlSourceFocusNavigationResult *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Hosting_XamlSourceFocusNavigationResult, wcslen( RuntimeClass_Windows_UI_Xaml_Hosting_XamlSourceFocusNavigationResult ), n ); }
static HRESULT WINAPI fnres_GetTrustLevel( IXamlSourceFocusNavigationResult *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fnres_get_WasFocusMoved( IXamlSourceFocusNavigationResult *i, boolean *v ) { *v = fnres_from_iface( i )->moved; return S_OK; }
static const IXamlSourceFocusNavigationResultVtbl fnres_vtbl = { fnres_QI, fnres_AddRef, fnres_Release, fnres_GetIids, fnres_GetRuntimeClassName, fnres_GetTrustLevel, fnres_get_WasFocusMoved };

static HRESULT create_focus_nav_result( boolean moved, IXamlSourceFocusNavigationResult **out )
{
    struct xaml_focus_nav_res *p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    p->IXamlSourceFocusNavigationResult_iface.lpVtbl = &fnres_vtbl; p->ref = 1; p->moved = moved;
    *out = &p->IXamlSourceFocusNavigationResult_iface; return S_OK;
}

struct fnres_factory { IActivationFactory IActivationFactory_iface; IXamlSourceFocusNavigationResultFactory IXamlSourceFocusNavigationResultFactory_iface; };
static inline struct fnres_factory *fnresf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fnres_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fnresf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct fnres_factory *impl = fnresf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlSourceFocusNavigationResultFactory )) { *o = &impl->IXamlSourceFocusNavigationResultFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl fnresf_vtbl = { fnresf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
DEFINE_IINSPECTABLE( fnresf_cf, IXamlSourceFocusNavigationResultFactory, struct fnres_factory, IActivationFactory_iface )
static HRESULT WINAPI fnresf_Create( IXamlSourceFocusNavigationResultFactory *i, boolean moved, IXamlSourceFocusNavigationResult **o ) { return create_focus_nav_result( moved, o ); }
static const IXamlSourceFocusNavigationResultFactoryVtbl fnresf_cf_vtbl = { fnresf_cf_QueryInterface, fnresf_cf_AddRef, fnresf_cf_Release, fnresf_cf_GetIids, fnresf_cf_GetRuntimeClassName, fnresf_cf_GetTrustLevel, fnresf_Create };
static struct fnres_factory fnresf_inst = { { &fnresf_vtbl }, { &fnresf_cf_vtbl } };
IActivationFactory *xaml_source_focus_nav_result_factory = &fnresf_inst.IActivationFactory_iface;

/* DesktopWindowXamlSource (WinRT + IDesktopWindowXamlSourceNative2 COM interop) */
struct xaml_desktop_source
{
    struct xaml_object obj;
    IDesktopWindowXamlSource IDesktopWindowXamlSource_iface;
    IClosable IClosable_iface;
    IDesktopWindowXamlSourceNative2 IDesktopWindowXamlSourceNative2_iface;
    IUIElement *content;
    HWND parent_hwnd;
    HWND island_hwnd;
    boolean has_focus;
    struct xaml_event_list ev_take_focus;
    struct xaml_event_list ev_got_focus;
};

static HRESULT dwxs_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_desktop_source *d = CONTAINING_RECORD( o, struct xaml_desktop_source, obj );
    if (IsEqualGUID( r, &IID_IDesktopWindowXamlSource ))        { *out = &d->IDesktopWindowXamlSource_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IClosable ))                       { *out = &d->IClosable_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDesktopWindowXamlSourceNative ) ||
        IsEqualGUID( r, &IID_IDesktopWindowXamlSourceNative2 )) { *out = &d->IDesktopWindowXamlSourceNative2_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void dwxs_destroy( struct xaml_object *o )
{
    struct xaml_desktop_source *d = CONTAINING_RECORD( o, struct xaml_desktop_source, obj );
    if (d->content) IUIElement_Release( d->content );
    xaml_event_list_destroy( &d->ev_take_focus );
    xaml_event_list_destroy( &d->ev_got_focus );
}
static const struct xaml_vtable_hooks dwxs_hooks = { &xaml_dependency_object_hooks, dwxs_qi, dwxs_destroy };

DEFINE_XAML_IINSPECTABLE( dwxs, IDesktopWindowXamlSource, struct xaml_desktop_source, &impl->obj )
static HRESULT WINAPI dwxs_get_Content( IDesktopWindowXamlSource *i, IUIElement **v )
{ struct xaml_desktop_source *d = impl_from_IDesktopWindowXamlSource( i ); *v = d->content; if (*v) IUIElement_AddRef( *v ); return S_OK; }
static HRESULT WINAPI dwxs_put_Content( IDesktopWindowXamlSource *i, IUIElement *v )
{ struct xaml_desktop_source *d = impl_from_IDesktopWindowXamlSource( i ); if (d->content) IUIElement_Release( d->content ); d->content = v; if (v) IUIElement_AddRef( v ); return S_OK; }
static HRESULT WINAPI dwxs_get_HasFocus( IDesktopWindowXamlSource *i, boolean *v ) { *v = impl_from_IDesktopWindowXamlSource( i )->has_focus; return S_OK; }
static HRESULT WINAPI dwxs_add_TakeFocus( IDesktopWindowXamlSource *i, ITypedEventHandler_DesktopWindowXamlSource_DesktopWindowXamlSourceTakeFocusRequestedEventArgs *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IDesktopWindowXamlSource( i )->ev_take_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI dwxs_remove_TakeFocus( IDesktopWindowXamlSource *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IDesktopWindowXamlSource( i )->ev_take_focus, t ); }
static HRESULT WINAPI dwxs_add_GotFocus( IDesktopWindowXamlSource *i, ITypedEventHandler_DesktopWindowXamlSource_DesktopWindowXamlSourceGotFocusEventArgs *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IDesktopWindowXamlSource( i )->ev_got_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI dwxs_remove_GotFocus( IDesktopWindowXamlSource *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IDesktopWindowXamlSource( i )->ev_got_focus, t ); }
static HRESULT WINAPI dwxs_NavigateFocus( IDesktopWindowXamlSource *i, IXamlSourceFocusNavigationRequest *req, IXamlSourceFocusNavigationResult **res )
{ return create_focus_nav_result( TRUE, res ); }
static const IDesktopWindowXamlSourceVtbl dwxs_vtbl =
{ dwxs_QueryInterface, dwxs_AddRef, dwxs_Release, dwxs_GetIids, dwxs_GetRuntimeClassName, dwxs_GetTrustLevel, dwxs_get_Content, dwxs_put_Content, dwxs_get_HasFocus, dwxs_add_TakeFocus, dwxs_remove_TakeFocus, dwxs_add_GotFocus, dwxs_remove_GotFocus, dwxs_NavigateFocus };

DEFINE_XAML_IINSPECTABLE( dwxs_close, IClosable, struct xaml_desktop_source, &impl->obj )
static HRESULT WINAPI dwxs_Close( IClosable *i )
{
    struct xaml_desktop_source *d = impl_from_IClosable( i );
    if (d->content) { IUIElement_Release( d->content ); d->content = NULL; }
    return S_OK;
}
static const IClosableVtbl dwxs_close_vtbl = { dwxs_close_QueryInterface, dwxs_close_AddRef, dwxs_close_Release, dwxs_close_GetIids, dwxs_close_GetRuntimeClassName, dwxs_close_GetTrustLevel, dwxs_Close };

static inline struct xaml_desktop_source *dwxs_from_nat( IDesktopWindowXamlSourceNative2 *i )
{ return CONTAINING_RECORD( i, struct xaml_desktop_source, IDesktopWindowXamlSourceNative2_iface ); }
static HRESULT WINAPI dwxs_nat_QI( IDesktopWindowXamlSourceNative2 *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( dwxs_from_nat( i )->obj.outer, r, o ); }
static ULONG WINAPI dwxs_nat_AddRef( IDesktopWindowXamlSourceNative2 *i )
{ return IInspectable_AddRef( dwxs_from_nat( i )->obj.outer ); }
static ULONG WINAPI dwxs_nat_Release( IDesktopWindowXamlSourceNative2 *i )
{ return IInspectable_Release( dwxs_from_nat( i )->obj.outer ); }
static HRESULT WINAPI dwxs_nat_AttachToWindow( IDesktopWindowXamlSourceNative2 *i, HWND parent )
{
    struct xaml_desktop_source *d = dwxs_from_nat( i );
    d->parent_hwnd = parent;
    d->island_hwnd = parent;
    return S_OK;
}
static HRESULT WINAPI dwxs_nat_get_WindowHandle( IDesktopWindowXamlSourceNative2 *i, HWND *hwnd )
{
    if (!hwnd) return E_POINTER;
    *hwnd = dwxs_from_nat( i )->island_hwnd;
    return S_OK;
}
static HRESULT WINAPI dwxs_nat_PreTranslateMessage( IDesktopWindowXamlSourceNative2 *i, const MSG *msg, BOOL *res )
{ if (res) *res = FALSE; return S_OK; }
static const IDesktopWindowXamlSourceNative2Vtbl dwxs_nat_vtbl =
{ dwxs_nat_QI, dwxs_nat_AddRef, dwxs_nat_Release, dwxs_nat_AttachToWindow, dwxs_nat_get_WindowHandle, dwxs_nat_PreTranslateMessage };

struct dwxs_factory { IActivationFactory IActivationFactory_iface; IDesktopWindowXamlSourceFactory IDesktopWindowXamlSourceFactory_iface; };
static inline struct dwxs_factory *dwxsf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct dwxs_factory, IActivationFactory_iface ); }
static HRESULT WINAPI dwxsf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct dwxs_factory *impl = dwxsf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDesktopWindowXamlSourceFactory )) { *o = &impl->IDesktopWindowXamlSourceFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI dwxsf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IDesktopWindowXamlSource *d = NULL;
    HRESULT hr = IDesktopWindowXamlSourceFactory_CreateInstance( &dwxsf_from_af( i )->IDesktopWindowXamlSourceFactory_iface, NULL, NULL, &d );
    if (SUCCEEDED(hr)) *o = (IInspectable *)d;
    return hr;
}
static const IActivationFactoryVtbl dwxsf_vtbl = { dwxsf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, dwxsf_ActivateInstance };
DEFINE_IINSPECTABLE( dwxsf_cf, IDesktopWindowXamlSourceFactory, struct dwxs_factory, IActivationFactory_iface )
static HRESULT WINAPI dwxsf_cf_CreateInstance( IDesktopWindowXamlSourceFactory *i, IInspectable *outer, IInspectable **inner, IDesktopWindowXamlSource **out )
{
    struct xaml_desktop_source *d = calloc( 1, sizeof(*d) );
    if (!d) return E_OUTOFMEMORY;
    xaml_object_init( &d->obj, XAML_CLASS_DESKTOP_WINDOW_XAML_SOURCE, RuntimeClass_Windows_UI_Xaml_Hosting_DesktopWindowXamlSource, &dwxs_hooks, outer );
    d->IDesktopWindowXamlSource_iface.lpVtbl = &dwxs_vtbl;
    d->IClosable_iface.lpVtbl = &dwxs_close_vtbl;
    d->IDesktopWindowXamlSourceNative2_iface.lpVtbl = &dwxs_nat_vtbl;
    xaml_event_list_init( &d->ev_take_focus );
    xaml_event_list_init( &d->ev_got_focus );
    if (inner) { *inner = &d->obj.inner_inspectable; *out = &d->IDesktopWindowXamlSource_iface; IInspectable_AddRef( d->obj.outer ); }
    else *out = &d->IDesktopWindowXamlSource_iface;
    return S_OK;
}
static const IDesktopWindowXamlSourceFactoryVtbl dwxsf_cf_vtbl = { dwxsf_cf_QueryInterface, dwxsf_cf_AddRef, dwxsf_cf_Release, dwxsf_cf_GetIids, dwxsf_cf_GetRuntimeClassName, dwxsf_cf_GetTrustLevel, dwxsf_cf_CreateInstance };
static struct dwxs_factory dwxsf_inst = { { &dwxsf_vtbl }, { &dwxsf_cf_vtbl } };
IActivationFactory *desktop_window_xaml_source_factory = &dwxsf_inst.IActivationFactory_iface;

/* WindowsXamlManager */
typedef struct
{
    DWORD dwSize;
    int   threadType;
    int   apartmentType;
} xaml_dq_options;
typedef HRESULT (WINAPI *pfn_CreateDispatcherQueueController)( xaml_dq_options options, IUnknown **controller );

struct xaml_mgr
{
    IWindowsXamlManager IWindowsXamlManager_iface;
    IClosable IClosable_iface;
    LONG ref;
    IUnknown *dq_ctrl;
};
static inline struct xaml_mgr *xmgr_from_iface( IWindowsXamlManager *i ) { return CONTAINING_RECORD( i, struct xaml_mgr, IWindowsXamlManager_iface ); }
static HRESULT WINAPI xmgr_QI( IWindowsXamlManager *i, REFIID r, void **o )
{
    struct xaml_mgr *impl = xmgr_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IWindowsXamlManager ))
    { *o = &impl->IWindowsXamlManager_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IClosable )) { *o = &impl->IClosable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI xmgr_AddRef( IWindowsXamlManager *i ) { return InterlockedIncrement( &xmgr_from_iface( i )->ref ); }
static ULONG WINAPI xmgr_Release( IWindowsXamlManager *i )
{
    struct xaml_mgr *impl = xmgr_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dq_ctrl) IUnknown_Release( impl->dq_ctrl );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xmgr_GetIids( IWindowsXamlManager *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI xmgr_GetRuntimeClassName( IWindowsXamlManager *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Hosting_WindowsXamlManager, wcslen( RuntimeClass_Windows_UI_Xaml_Hosting_WindowsXamlManager ), n ); }
static HRESULT WINAPI xmgr_GetTrustLevel( IWindowsXamlManager *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IWindowsXamlManagerVtbl xmgr_vtbl = { xmgr_QI, xmgr_AddRef, xmgr_Release, xmgr_GetIids, xmgr_GetRuntimeClassName, xmgr_GetTrustLevel };
DEFINE_IINSPECTABLE_( xmgr_cl, IClosable, struct xaml_mgr, xmgr_from_cl, IClosable_iface, &impl->IWindowsXamlManager_iface )
static HRESULT WINAPI xmgr_Close( IClosable *i )
{
    struct xaml_mgr *impl = xmgr_from_cl( i );
    if (impl->dq_ctrl)
    {
        IUnknown_Release( impl->dq_ctrl );
        impl->dq_ctrl = NULL;
    }
    return S_OK;
}
static const IClosableVtbl xmgr_cl_vtbl = { xmgr_cl_QueryInterface, xmgr_cl_AddRef, xmgr_cl_Release, xmgr_cl_GetIids, xmgr_cl_GetRuntimeClassName, xmgr_cl_GetTrustLevel, xmgr_Close };

struct xmgr_factory { IActivationFactory IActivationFactory_iface; IWindowsXamlManagerStatics IWindowsXamlManagerStatics_iface; };
static inline struct xmgr_factory *xmgrf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xmgr_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xmgrf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xmgr_factory *impl = xmgrf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IWindowsXamlManagerStatics )) { *o = &impl->IWindowsXamlManagerStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl xmgrf_vtbl = { xmgrf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
DEFINE_IINSPECTABLE( xmgrf_st, IWindowsXamlManagerStatics, struct xmgr_factory, IActivationFactory_iface )
static HRESULT WINAPI xmgrf_InitForCurrentThread( IWindowsXamlManagerStatics *i, IWindowsXamlManager **res )
{
    struct xaml_mgr *m = calloc( 1, sizeof(*m) );
    HMODULE hcm;
    if (!m) return E_OUTOFMEMORY;
    m->IWindowsXamlManager_iface.lpVtbl = &xmgr_vtbl;
    m->IClosable_iface.lpVtbl = &xmgr_cl_vtbl;
    m->ref = 1;
    /* Ensure the current thread has a CoreMessaging DispatcherQueue, matching Windows XAML Islands */
    hcm = LoadLibraryW( L"CoreMessaging.dll" );
    if (hcm)
    {
        pfn_CreateDispatcherQueueController fn = (pfn_CreateDispatcherQueueController)GetProcAddress( hcm, "CreateDispatcherQueueController" );
        if (fn)
        {
            xaml_dq_options opts = { sizeof(opts), 2 /* DQTYPE_THREAD_CURRENT */, 0 /* DQTAT_COM_NONE */ };
            IUnknown *ctrl = NULL;
            HRESULT hr = fn( opts, &ctrl );
            if (SUCCEEDED(hr) && ctrl)
                m->dq_ctrl = ctrl;
            else
                TRACE( "WindowsXamlManager::InitializeForCurrentThread: CreateDispatcherQueueController hr=%#lx\n", hr );
        }
    }
    *res = &m->IWindowsXamlManager_iface;
    return S_OK;
}
static const IWindowsXamlManagerStaticsVtbl xmgrf_st_vtbl = { xmgrf_st_QueryInterface, xmgrf_st_AddRef, xmgrf_st_Release, xmgrf_st_GetIids, xmgrf_st_GetRuntimeClassName, xmgrf_st_GetTrustLevel, xmgrf_InitForCurrentThread };
static struct xmgr_factory xmgrf_inst = { { &xmgrf_vtbl }, { &xmgrf_st_vtbl } };
IActivationFactory *windows_xaml_manager_factory = &xmgrf_inst.IActivationFactory_iface;

/* ============================================================================
 * Markup Helpers: XamlBindingHelper, XamlMarkupHelper, XamlReader
 * ============================================================================ */
struct xbh_factory { IActivationFactory IActivationFactory_iface; IXamlBindingHelperStatics IXamlBindingHelperStatics_iface; };
static inline struct xbh_factory *xbhf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xbh_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xbhf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xbh_factory *impl = xbhf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlBindingHelperStatics )) { *o = &impl->IXamlBindingHelperStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl xbhf_vtbl = { xbhf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
DEFINE_IINSPECTABLE( xbh, IXamlBindingHelperStatics, struct xbh_factory, IActivationFactory_iface )
static HRESULT xbh_set_dp( IInspectable *obj, IDependencyProperty *dp, IInspectable *val )
{
    IDependencyObject *dep = NULL;
    HRESULT hr;
    if (!obj || !dp) return E_INVALIDARG;
    hr = IInspectable_QueryInterface( obj, &IID_IDependencyObject, (void **)&dep );
    if (SUCCEEDED(hr) && dep) { hr = IDependencyObject_SetValue( dep, dp, val ); IDependencyObject_Release( dep ); }
    return hr;
}
static HRESULT WINAPI xbh_get_DTCProp( IXamlBindingHelperStatics *i, IDependencyProperty **v )
{
    struct xaml_dp *dp = xaml_dp_find_by_name( L"Windows.UI.Xaml.Markup.XamlBindingHelper", L"DataTemplateComponent" );
    if (!v) return E_POINTER;
    if (!dp)
    {
        TypeName pt = { NULL, TypeKind_Metadata }, ot = { NULL, TypeKind_Metadata };
        WindowsCreateString( L"Windows.UI.Xaml.Markup.XamlBindingHelper", 40, &ot.Name );
        dp = xaml_dp_register_internal( XAML_DP_NONE, L"DataTemplateComponent",
                                        L"Windows.UI.Xaml.Markup.XamlBindingHelper", pt, ot, NULL, NULL, TRUE );
        if (ot.Name) WindowsDeleteString( ot.Name );
    }
    *v = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*v) IDependencyProperty_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI xbh_GetDTC( IXamlBindingHelperStatics *i, IDependencyObject *e, IDataTemplateComponent **r )
{
    struct xaml_object *o;
    if (!r) return E_POINTER;
    *r = NULL;
    if (!e) return S_OK;
    o = xaml_object_from_inspectable( (IInspectable *)e );
    if (o && o->data_template_component)
    {
        *r = o->data_template_component;
        IDataTemplateComponent_AddRef( *r );
    }
    return S_OK;
}
static HRESULT WINAPI xbh_SetDTC( IXamlBindingHelperStatics *i, IDependencyObject *e, IDataTemplateComponent *v )
{
    struct xaml_object *o;
    if (!e) return S_OK;
    o = xaml_object_from_inspectable( (IInspectable *)e );
    if (o)
    {
        if (o->data_template_component) IDataTemplateComponent_Release( o->data_template_component );
        o->data_template_component = v;
        if (v) IDataTemplateComponent_AddRef( v );
    }
    return S_OK;
}
static HRESULT WINAPI xbh_SuspendRendering( IXamlBindingHelperStatics *i, IUIElement *t ) { return S_OK; }
static HRESULT WINAPI xbh_ResumeRendering( IXamlBindingHelperStatics *i, IUIElement *t ) { return S_OK; }
static HRESULT WINAPI xbh_ConvertValue( IXamlBindingHelperStatics *i, TypeName t, IInspectable *v, IInspectable **r )
{ *r = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI xbh_SetStr( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, HSTRING v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_hstring( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetBool( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, boolean v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_boolean( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetChar( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, WCHAR v )
{ WCHAR s[2] = { v, 0 }; IInspectable *b = NULL; HRESULT hr = xaml_box_string( s, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetDT( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, DateTime v ) { return S_OK; }
static HRESULT WINAPI xbh_SetDbl( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, DOUBLE v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_double( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetI32( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, INT32 v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_int32( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetU32( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, UINT32 v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_uint32( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetI64( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, INT64 v ) { return xbh_SetI32( i, o, p, (INT32)v ); }
static HRESULT WINAPI xbh_SetU64( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, UINT64 v ) { return xbh_SetU32( i, o, p, (UINT32)v ); }
static HRESULT WINAPI xbh_SetFlt( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, FLOAT v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_float( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetPt( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, Point v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_point( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetRc( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, Rect v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_rect( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetSz( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, Size v )
{ IInspectable *b = NULL; HRESULT hr = xaml_box_size( v, &b ); if (SUCCEEDED(hr)) { hr = xbh_set_dp( o, p, b ); IInspectable_Release( b ); } return hr; }
static HRESULT WINAPI xbh_SetTS( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, TimeSpan v ) { return S_OK; }
static HRESULT WINAPI xbh_SetByte( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, BYTE v ) { return xbh_SetU32( i, o, p, v ); }
static HRESULT WINAPI xbh_SetUri( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, IUriRuntimeClass *v ) { return xbh_set_dp( o, p, (IInspectable *)v ); }
static HRESULT WINAPI xbh_SetObj( IXamlBindingHelperStatics *i, IInspectable *o, IDependencyProperty *p, IInspectable *v ) { return xbh_set_dp( o, p, v ); }
static const IXamlBindingHelperStaticsVtbl xbh_vtbl =
{
    xbh_QueryInterface, xbh_AddRef, xbh_Release, xbh_GetIids, xbh_GetRuntimeClassName, xbh_GetTrustLevel,
    xbh_get_DTCProp, xbh_GetDTC, xbh_SetDTC, xbh_SuspendRendering, xbh_ResumeRendering, xbh_ConvertValue,
    xbh_SetStr, xbh_SetBool, xbh_SetChar, xbh_SetDT, xbh_SetDbl, xbh_SetI32, xbh_SetU32, xbh_SetI64,
    xbh_SetU64, xbh_SetFlt, xbh_SetPt, xbh_SetRc, xbh_SetSz, xbh_SetTS, xbh_SetByte, xbh_SetUri, xbh_SetObj,
};
static struct xbh_factory xbhf_inst = { { &xbhf_vtbl }, { &xbh_vtbl } };
IActivationFactory *xaml_binding_helper_factory = &xbhf_inst.IActivationFactory_iface;

/* XamlMarkupHelper */
struct xmh_factory { IActivationFactory IActivationFactory_iface; IXamlMarkupHelperStatics IXamlMarkupHelperStatics_iface; };
static inline struct xmh_factory *xmhf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xmh_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xmhf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xmh_factory *impl = xmhf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlMarkupHelperStatics )) { *o = &impl->IXamlMarkupHelperStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl xmhf_vtbl = { xmhf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
DEFINE_IINSPECTABLE( xmh, IXamlMarkupHelperStatics, struct xmh_factory, IActivationFactory_iface )
static BOOL uie_has_deferred_xbf_name( struct xaml_uielement *parent, const WCHAR *name )
{
    struct xaml_uielement *cur;
    UINT32 k;
    if (!parent || !name || !*name) return FALSE;
    for (cur = parent; cur; cur = cur->parent)
    {
        for (k = 0; k < cur->deferred_xbf_count; k++)
        {
            if (cur->deferred_xbf[k].name && !wcscmp( cur->deferred_xbf[k].name, name ))
                return TRUE;
        }
    }
    return FALSE;
}

static HRESULT WINAPI xmh_UnloadObject( IXamlMarkupHelperStatics *i, IDependencyObject *elem )
{
    struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)elem );
    if (u && u->parent)
    {
        struct xaml_uielement *parent = u->parent;
        struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( u->obj.outer );
        const WCHAR *ename = (fe && fe->name) ? WindowsGetStringRawBuffer( fe->name, NULL ) : NULL;
        /* If this element has an XBF DeferredElement descriptor, detach it completely so
         * FindName re-instantiates it from XBF and reconnects IComponentConnector / x:Bind. */
        if (!uie_has_deferred_xbf_name( parent, ename ))
        {
            if (parent->unloaded_count >= parent->unloaded_capacity)
            {
                UINT32 nc = parent->unloaded_capacity ? parent->unloaded_capacity * 2 : 4;
                struct xaml_uielement **arr = realloc( parent->unloaded_children, nc * sizeof(*arr) );
                if (arr) { parent->unloaded_children = arr; parent->unloaded_capacity = nc; }
            }
            if (parent->unloaded_count < parent->unloaded_capacity)
            {
                parent->unloaded_children[parent->unloaded_count++] = u;
                IInspectable_AddRef( u->obj.outer );
            }
        }
        uie_detach_child_from_parent( parent, u );
    }
    return S_OK;
}
static const IXamlMarkupHelperStaticsVtbl xmh_vtbl = { xmh_QueryInterface, xmh_AddRef, xmh_Release, xmh_GetIids, xmh_GetRuntimeClassName, xmh_GetTrustLevel, xmh_UnloadObject };
static struct xmh_factory xmhf_inst = { { &xmhf_vtbl }, { &xmh_vtbl } };
IActivationFactory *xaml_markup_helper_factory = &xmhf_inst.IActivationFactory_iface;

/* XamlReader */
struct xrd_factory { IActivationFactory IActivationFactory_iface; IXamlReaderStatics IXamlReaderStatics_iface; };
static inline struct xrd_factory *xrdf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xrd_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xrdf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xrd_factory *impl = xrdf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlReaderStatics )) { *o = &impl->IXamlReaderStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl xrdf_vtbl = { xrdf_QI, reaf_AddRef, reaf_Release, reaf_GetIids, reaf_GetRuntimeClassName, reaf_GetTrustLevel, xr_f_ActivateInstance };
DEFINE_IINSPECTABLE( xrd, IXamlReaderStatics, struct xrd_factory, IActivationFactory_iface )
static HRESULT WINAPI xrd_Load( IXamlReaderStatics *i, HSTRING xaml, IInspectable **res )
{
    UINT32 len = 0;
    const WCHAR *buf = WindowsGetStringRawBuffer( xaml, &len );
    if (!res) return E_POINTER;
    *res = NULL;
    if (!buf || !len) return E_INVALIDARG;
    return xaml_parse_xml( buf, len, NULL, res );
}
static HRESULT WINAPI xrd_LoadWithValidation( IXamlReaderStatics *i, HSTRING xaml, IInspectable **res )
{
    return xrd_Load( i, xaml, res );
}
static const IXamlReaderStaticsVtbl xrd_vtbl = { xrd_QueryInterface, xrd_AddRef, xrd_Release, xrd_GetIids, xrd_GetRuntimeClassName, xrd_GetTrustLevel, xrd_Load, xrd_LoadWithValidation };
static struct xrd_factory xrdf_inst = { { &xrdf_vtbl }, { &xrd_vtbl } };
IActivationFactory *xaml_reader_factory = &xrdf_inst.IActivationFactory_iface;
