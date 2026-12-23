/* WinRT Windows.UI.Xaml Core Controls, Navigation & Subsystem Entry Point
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
 * Shared Controls Helpers (DPs, Attached Properties, Events, Boxing)
 * ============================================================================ */
struct xaml_dp *xaml_ctrl_find_or_register_dp( const WCHAR *owner, const WCHAR *name,
                                               IInspectable *default_val, BOOL is_attached )
{
    struct xaml_dp *dp;
    TypeName pt = { NULL, TypeKind_Primitive };
    TypeName ot = { NULL, TypeKind_Metadata };

    if (!owner || !name) return NULL;
    dp = xaml_dp_find_by_name( owner, name );
    if (dp && dp->owner_type_name && !wcscmp( dp->owner_type_name, owner ))
        return dp;

    WindowsCreateString( owner, wcslen( owner ), &ot.Name );
    dp = xaml_dp_register_internal( XAML_DP_NONE, name, owner, pt, ot, default_val, NULL, is_attached );
    if (ot.Name) WindowsDeleteString( ot.Name );
    return dp;
}

HRESULT xaml_ctrl_return_dp( const WCHAR *owner, const WCHAR *name, BOOL is_attached,
                             IDependencyProperty **out )
{
    struct xaml_dp *dp;
    IInspectable *def = NULL;
    if (!out) return E_POINTER;
    if (name)
    {
        if (!wcscmp( name, L"IsEnabled" ) || !wcscmp( name, L"IsTabStop" ) ||
            !wcscmp( name, L"IsHitTestVisible" ) || !wcscmp( name, L"IsItemClickEnabled" ))
            xaml_box_boolean( TRUE, &def );
        else if (!wcscmp( name, L"IsPaneOpen" ) || !wcscmp( name, L"IsChecked" ) ||
                 !wcscmp( name, L"IsThreeState" ) || !wcscmp( name, L"IsReadOnly" ) ||
                 !wcscmp( name, L"IsTextSelectionEnabled" ) || !wcscmp( name, L"IsPressed" ) ||
                 !wcscmp( name, L"IsPointerOver" ) || !wcscmp( name, L"IsSelected" ) ||
                 !wcscmp( name, L"IsDropDownOpen" ) || !wcscmp( name, L"IsSuggestionListOpen" ) ||
                 !wcscmp( name, L"IsActive" ) || !wcscmp( name, L"IsIndeterminate" ))
            xaml_box_boolean( FALSE, &def );
        else if (!wcscmp( name, L"DisplayMode" ) || !wcscmp( name, L"PanePlacement" ) ||
                 !wcscmp( name, L"ClickMode" ) || !wcscmp( name, L"Orientation" ) ||
                 !wcscmp( name, L"SelectionMode" ) || !wcscmp( name, L"HorizontalScrollMode" ) ||
                 !wcscmp( name, L"VerticalScrollMode" ) || !wcscmp( name, L"HorizontalScrollBarVisibility" ) ||
                 !wcscmp( name, L"VerticalScrollBarVisibility" ) || !wcscmp( name, L"TextWrapping" ) ||
                 !wcscmp( name, L"TextAlignment" ) || !wcscmp( name, L"HorizontalContentAlignment" ) ||
                 !wcscmp( name, L"VerticalContentAlignment" ) || !wcscmp( name, L"Stretch" ) ||
                 !wcscmp( name, L"TabIndex" ) || !wcscmp( name, L"SelectedIndex" ))
            xaml_box_int32( !wcscmp( name, L"SelectedIndex" ) ? -1 : 0, &def );
        else if (!wcscmp( name, L"FontSize" ))
            xaml_box_double( 14.0, &def );
        else if (!wcscmp( name, L"OpenPaneLength" ))
            xaml_box_double( 320.0, &def );
        else if (!wcscmp( name, L"CompactPaneLength" ))
            xaml_box_double( 48.0, &def );
        else if (!wcscmp( name, L"Padding" ) || !wcscmp( name, L"BorderThickness" ))
        {
            Thickness z = { 0, 0, 0, 0 };
            xaml_box_thickness( z, &def );
        }
        else if (!wcscmp( name, L"CornerRadius" ))
        {
            CornerRadius z = { 0, 0, 0, 0 };
            xaml_box_corner_radius( z, &def );
        }
    }
    dp = xaml_ctrl_find_or_register_dp( owner, name, def, is_attached );
    if (def) IInspectable_Release( def );
    *out = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*out) IDependencyProperty_AddRef( *out );
    return S_OK;
}

HRESULT xaml_ctrl_get_attached_int32( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                      INT32 def_val, INT32 *out )
{
    struct xaml_object *obj;
    struct xaml_dp *dp;
    IInspectable *val = NULL;
    if (!out) return E_POINTER;
    *out = def_val;
    obj = xaml_object_from_inspectable( target );
    if (!obj) return S_OK;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return S_OK;
    if (SUCCEEDED(xaml_object_get_value( obj, &dp->IDependencyProperty_iface, &val )) && val)
    {
        xaml_unbox_int32( val, out );
        IInspectable_Release( val );
    }
    return S_OK;
}

HRESULT xaml_ctrl_set_attached_int32( IInspectable *target, const WCHAR *owner, const WCHAR *name, INT32 val )
{
    struct xaml_object *obj = xaml_object_from_inspectable( target );
    struct xaml_dp *dp;
    IInspectable *boxed = NULL;
    HRESULT hr;
    if (!obj) return E_INVALIDARG;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return E_OUTOFMEMORY;
    hr = xaml_box_int32( val, &boxed );
    if (FAILED(hr)) return hr;
    hr = xaml_object_set_value( obj, &dp->IDependencyProperty_iface, boxed );
    IInspectable_Release( boxed );
    return hr;
}

HRESULT xaml_ctrl_get_attached_double( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                       DOUBLE def_val, DOUBLE *out )
{
    struct xaml_object *obj;
    struct xaml_dp *dp;
    IInspectable *val = NULL;
    if (!out) return E_POINTER;
    *out = def_val;
    obj = xaml_object_from_inspectable( target );
    if (!obj) return S_OK;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return S_OK;
    if (SUCCEEDED(xaml_object_get_value( obj, &dp->IDependencyProperty_iface, &val )) && val)
    {
        xaml_unbox_double( val, out );
        IInspectable_Release( val );
    }
    return S_OK;
}

HRESULT xaml_ctrl_set_attached_double( IInspectable *target, const WCHAR *owner, const WCHAR *name, DOUBLE val )
{
    struct xaml_object *obj = xaml_object_from_inspectable( target );
    struct xaml_dp *dp;
    IInspectable *boxed = NULL;
    HRESULT hr;
    if (!obj) return E_INVALIDARG;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return E_OUTOFMEMORY;
    hr = xaml_box_double( val, &boxed );
    if (FAILED(hr)) return hr;
    hr = xaml_object_set_value( obj, &dp->IDependencyProperty_iface, boxed );
    IInspectable_Release( boxed );
    return hr;
}

HRESULT xaml_ctrl_get_attached_bool( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                     boolean def_val, boolean *out )
{
    struct xaml_object *obj;
    struct xaml_dp *dp;
    IInspectable *val = NULL;
    if (!out) return E_POINTER;
    *out = def_val;
    obj = xaml_object_from_inspectable( target );
    if (!obj) return S_OK;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return S_OK;
    if (SUCCEEDED(xaml_object_get_value( obj, &dp->IDependencyProperty_iface, &val )) && val)
    {
        xaml_unbox_boolean( val, out );
        IInspectable_Release( val );
    }
    return S_OK;
}

HRESULT xaml_ctrl_set_attached_bool( IInspectable *target, const WCHAR *owner, const WCHAR *name, boolean val )
{
    struct xaml_object *obj = xaml_object_from_inspectable( target );
    struct xaml_dp *dp;
    IInspectable *boxed = NULL;
    HRESULT hr;
    if (!obj) return E_INVALIDARG;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return E_OUTOFMEMORY;
    hr = xaml_box_boolean( val, &boxed );
    if (FAILED(hr)) return hr;
    hr = xaml_object_set_value( obj, &dp->IDependencyProperty_iface, boxed );
    IInspectable_Release( boxed );
    return hr;
}

HRESULT xaml_ctrl_get_attached_obj( IInspectable *target, const WCHAR *owner, const WCHAR *name, IInspectable **out )
{
    struct xaml_object *obj;
    struct xaml_dp *dp;
    if (!out) return E_POINTER;
    *out = NULL;
    obj = xaml_object_from_inspectable( target );
    if (!obj) return S_OK;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return S_OK;
    return xaml_object_get_value( obj, &dp->IDependencyProperty_iface, out );
}

HRESULT xaml_ctrl_set_attached_obj( IInspectable *target, const WCHAR *owner, const WCHAR *name, IInspectable *val )
{
    struct xaml_object *obj = xaml_object_from_inspectable( target );
    struct xaml_dp *dp;
    if (!obj) return E_INVALIDARG;
    dp = xaml_ctrl_find_or_register_dp( owner, name, NULL, TRUE );
    if (!dp) return E_OUTOFMEMORY;
    return xaml_object_set_value( obj, &dp->IDependencyProperty_iface, val );
}

/* IReference<boolean> helper */
struct xaml_ref_bool
{
    IReference_boolean IReference_boolean_iface;
    LONG ref;
    boolean val;
};
static inline struct xaml_ref_bool *refb_from( IReference_boolean *i )
{ return CONTAINING_RECORD( i, struct xaml_ref_bool, IReference_boolean_iface ); }
static HRESULT WINAPI refb_QI( IReference_boolean *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IReference_boolean ))
    { *o = i; InterlockedIncrement( &refb_from( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI refb_AddRef( IReference_boolean *i ) { return InterlockedIncrement( &refb_from( i )->ref ); }
static ULONG WINAPI refb_Release( IReference_boolean *i )
{ struct xaml_ref_bool *b = refb_from( i ); ULONG ref = InterlockedDecrement( &b->ref ); if (!ref) free( b ); return ref; }
static HRESULT WINAPI refb_GetIids( IReference_boolean *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI refb_GetRuntimeClassName( IReference_boolean *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI refb_GetTrustLevel( IReference_boolean *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI refb_get_Value( IReference_boolean *i, boolean *v ) { *v = refb_from( i )->val; return S_OK; }
static const IReference_booleanVtbl refb_vtbl =
{ refb_QI, refb_AddRef, refb_Release, refb_GetIids, refb_GetRuntimeClassName, refb_GetTrustLevel, refb_get_Value };

HRESULT xaml_ctrl_create_ref_boolean( boolean val, IReference_boolean **out )
{
    struct xaml_ref_bool *b;
    if (!out) return E_POINTER;
    b = calloc( 1, sizeof(*b) );
    if (!b) return E_OUTOFMEMORY;
    b->IReference_boolean_iface.lpVtbl = &refb_vtbl;
    b->ref = 1;
    b->val = val;
    *out = &b->IReference_boolean_iface;
    return S_OK;
}

HRESULT xaml_ctrl_create_routed_event_args( IInspectable *source, IRoutedEventArgs **out )
{
    IInspectable *inst = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!routed_event_args_factory) return E_FAIL;
    hr = IActivationFactory_ActivateInstance( routed_event_args_factory, &inst );
    if (FAILED(hr)) return hr;
    hr = IInspectable_QueryInterface( inst, &IID_IRoutedEventArgs, (void **)out );
    IInspectable_Release( inst );
    return hr;
}

void xaml_ctrl_fire_routed_event( struct xaml_event_list *ev, IInspectable *sender )
{
    struct xaml_event_entry *e, *next;
    IRoutedEventArgs *args = NULL;
    if (!ev || list_empty( &ev->handlers )) return;
    xaml_ctrl_create_routed_event_args( sender, &args );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        if (e->handler)
            IRoutedEventHandler_Invoke( (IRoutedEventHandler *)e->handler, sender, args );
    }
    if (args) IRoutedEventArgs_Release( args );
}

typedef HRESULT (STDMETHODCALLTYPE *generic_ev_invoke_fn)( IUnknown *This, IInspectable *sender, IInspectable *args );

void xaml_ctrl_fire_event_handler( struct xaml_event_list *ev, IInspectable *sender, IInspectable *args )
{
    struct xaml_event_entry *e, *next;
    if (!ev || list_empty( &ev->handlers )) return;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        if (e->handler)
        {
            void **vtbl = *(void ***)e->handler;
            generic_ev_invoke_fn invoke = (generic_ev_invoke_fn)vtbl[3];
            invoke( e->handler, sender, args );
        }
    }
}

struct xaml_exc_routed_args
{
    IExceptionRoutedEventArgs IExceptionRoutedEventArgs_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *orig_source;
    HSTRING error_msg;
};
static inline struct xaml_exc_routed_args *era_from_exc( IExceptionRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_exc_routed_args, IExceptionRoutedEventArgs_iface ); }
static HRESULT WINAPI era_QI( IExceptionRoutedEventArgs *i, REFIID r, void **o )
{
    struct xaml_exc_routed_args *a = era_from_exc( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IExceptionRoutedEventArgs ))
    { *o = &a->IExceptionRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    { *o = &a->IRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI era_AddRef( IExceptionRoutedEventArgs *i ) { return InterlockedIncrement( &era_from_exc( i )->ref ); }
static ULONG WINAPI era_Release( IExceptionRoutedEventArgs *i )
{
    struct xaml_exc_routed_args *a = era_from_exc( i );
    ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref)
    {
        if (a->orig_source) IInspectable_Release( a->orig_source );
        if (a->error_msg) WindowsDeleteString( a->error_msg );
        free( a );
    }
    return ref;
}
static HRESULT WINAPI era_GetIids( IExceptionRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI era_GetRuntimeClassName( IExceptionRoutedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Xaml.ExceptionRoutedEventArgs", 40, n ); }
static HRESULT WINAPI era_GetTrustLevel( IExceptionRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI era_get_ErrorMessage( IExceptionRoutedEventArgs *i, HSTRING *v )
{ return xaml_return_hstring( era_from_exc( i )->error_msg, v ); }
static const IExceptionRoutedEventArgsVtbl era_vtbl =
{ era_QI, era_AddRef, era_Release, era_GetIids, era_GetRuntimeClassName, era_GetTrustLevel, era_get_ErrorMessage };

static HRESULT WINAPI era_r_QI( IRoutedEventArgs *i, REFIID r, void **o )
{ return era_QI( &CONTAINING_RECORD( i, struct xaml_exc_routed_args, IRoutedEventArgs_iface )->IExceptionRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI era_r_AddRef( IRoutedEventArgs *i )
{ return era_AddRef( &CONTAINING_RECORD( i, struct xaml_exc_routed_args, IRoutedEventArgs_iface )->IExceptionRoutedEventArgs_iface ); }
static ULONG WINAPI era_r_Release( IRoutedEventArgs *i )
{ return era_Release( &CONTAINING_RECORD( i, struct xaml_exc_routed_args, IRoutedEventArgs_iface )->IExceptionRoutedEventArgs_iface ); }
static HRESULT WINAPI era_r_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI era_r_GetRuntimeClassName( IRoutedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Xaml.ExceptionRoutedEventArgs", 40, n ); }
static HRESULT WINAPI era_r_GetTrustLevel( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI era_r_get_OriginalSource( IRoutedEventArgs *i, IInspectable **v )
{
    struct xaml_exc_routed_args *a = CONTAINING_RECORD( i, struct xaml_exc_routed_args, IRoutedEventArgs_iface );
    return xaml_return_iface( a->orig_source, (void **)v );
}
static const IRoutedEventArgsVtbl era_r_vtbl =
{ era_r_QI, era_r_AddRef, era_r_Release, era_r_GetIids, era_r_GetRuntimeClassName, era_r_GetTrustLevel, era_r_get_OriginalSource };

HRESULT xaml_ctrl_create_exception_routed_event_args( IInspectable *source, const WCHAR *error_msg,
                                                      IExceptionRoutedEventArgs **out )
{
    struct xaml_exc_routed_args *a;
    if (!out) return E_POINTER;
    *out = NULL;
    a = calloc( 1, sizeof(*a) );
    if (!a) return E_OUTOFMEMORY;
    a->IExceptionRoutedEventArgs_iface.lpVtbl = &era_vtbl;
    a->IRoutedEventArgs_iface.lpVtbl = &era_r_vtbl;
    a->ref = 1;
    a->orig_source = source;
    if (source) IInspectable_AddRef( source );
    if (error_msg) WindowsCreateString( error_msg, wcslen( error_msg ), &a->error_msg );
    *out = &a->IExceptionRoutedEventArgs_iface;
    return S_OK;
}

void xaml_ctrl_fire_exception_routed_event( struct xaml_event_list *ev, IInspectable *sender, const WCHAR *error_msg )
{
    struct xaml_event_entry *e, *next;
    IExceptionRoutedEventArgs *args = NULL;
    if (!ev || list_empty( &ev->handlers )) return;
    xaml_ctrl_create_exception_routed_event_args( sender, error_msg, &args );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        if (e->handler)
            IExceptionRoutedEventHandler_Invoke( (IExceptionRoutedEventHandler *)e->handler, sender, args );
    }
    if (args) IExceptionRoutedEventArgs_Release( args );
}

HRESULT xaml_unbox_uri( IInspectable *val, IUriRuntimeClass **out )
{
    IUriRuntimeClass *uri = NULL;
    HSTRING s = NULL;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!val) return S_OK;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUriRuntimeClass, (void **)&uri )) && uri)
    {
        *out = uri;
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
    {
        const WCHAR *raw = WindowsGetStringRawBuffer( s, NULL );
        HSTRING full_s = NULL, ucls = NULL;
        IUriRuntimeClassFactory *uf = NULL;
        HRESULT hr = E_FAIL;

        if (raw && *raw)
        {
            if (!wcsstr( raw, L"://" ) && !wcschr( raw, ':' ))
            {
                WCHAR buf[2048];
                if (raw[0] == '/' || raw[0] == '\\')
                    swprintf( buf, ARRAY_SIZE( buf ), L"ms-appx://%ls", raw );
                else
                {
                    const WCHAR *base = xaml_xbf_get_current_base_dir();
                    if (base && *base)
                        swprintf( buf, ARRAY_SIZE( buf ), L"%ls%ls", base, raw );
                    else
                        swprintf( buf, ARRAY_SIZE( buf ), L"ms-appx:///%ls", raw );
                }
                WindowsCreateString( buf, wcslen( buf ), &full_s );
            }
            if (SUCCEEDED(WindowsCreateString( L"Windows.Foundation.Uri", 22, &ucls )) && ucls)
            {
                if (SUCCEEDED(RoGetActivationFactory( ucls, &IID_IUriRuntimeClassFactory, (void **)&uf )) && uf)
                {
                    hr = IUriRuntimeClassFactory_CreateUri( uf, full_s ? full_s : s, &uri );
                    IUriRuntimeClassFactory_Release( uf );
                }
                WindowsDeleteString( ucls );
            }
        }
        if (full_s) WindowsDeleteString( full_s );
        WindowsDeleteString( s );
        if (SUCCEEDED(hr) && uri) { *out = uri; return S_OK; }
    }
    return E_FAIL;
}

HRESULT xaml_unbox_image_source( IInspectable *val, IImageSource **out )
{
    IImageSource *src = NULL;
    IUriRuntimeClass *uri = NULL;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!val) return S_OK;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IImageSource, (void **)&src )) && src)
    {
        *out = src;
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_uri( val, &uri )) && uri)
    {
        HSTRING bcls = NULL;
        IBitmapImageFactory *bf = NULL;
        IBitmapImage *bi = NULL;
        HRESULT hr = E_FAIL;
        if (SUCCEEDED(WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage,
                                           wcslen( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage ), &bcls )) && bcls)
        {
            if (SUCCEEDED(RoGetActivationFactory( bcls, &IID_IBitmapImageFactory, (void **)&bf )) && bf)
            {
                if (SUCCEEDED(IBitmapImageFactory_CreateInstanceWithUriSource( bf, uri, &bi )) && bi)
                {
                    hr = IBitmapImage_QueryInterface( bi, &IID_IImageSource, (void **)&src );
                    IBitmapImage_Release( bi );
                }
                IBitmapImageFactory_Release( bf );
            }
            WindowsDeleteString( bcls );
        }
        IUriRuntimeClass_Release( uri );
        if (SUCCEEDED(hr) && src) { *out = src; return S_OK; }
    }
    return E_FAIL;
}

HRESULT xaml_unbox_font_family( IInspectable *val, IFontFamily **out )
{
    IFontFamily *ff = NULL;
    HSTRING s = NULL;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!val) return S_OK;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IFontFamily, (void **)&ff )) && ff)
    {
        *out = ff;
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
    {
        HRESULT hr = xaml_media_create_font_family( s, NULL, NULL, out );
        WindowsDeleteString( s );
        return hr;
    }
    return E_FAIL;
}

HRESULT xaml_unbox_font_weight( IInspectable *val, FontWeight *out )
{
    INT32 i32;
    HSTRING s = NULL;
    if (!out) return E_POINTER;
    if (!val) return E_INVALIDARG;
    if (SUCCEEDED(xaml_unbox_int32( val, &i32 )))
    {
        out->Weight = (UINT16)(i32 > 0 && i32 <= 999 ? i32 : 400);
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
    {
        const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
        UINT16 w = 400;
        if (b)
        {
            if (!_wcsicmp( b, L"Thin" )) w = 100;
            else if (!_wcsicmp( b, L"ExtraLight" ) || !_wcsicmp( b, L"UltraLight" )) w = 200;
            else if (!_wcsicmp( b, L"Light" )) w = 300;
            else if (!_wcsicmp( b, L"SemiLight" )) w = 350;
            else if (!_wcsicmp( b, L"Normal" ) || !_wcsicmp( b, L"Regular" )) w = 400;
            else if (!_wcsicmp( b, L"Medium" )) w = 500;
            else if (!_wcsicmp( b, L"SemiBold" ) || !_wcsicmp( b, L"DemiBold" )) w = 600;
            else if (!_wcsicmp( b, L"Bold" )) w = 700;
            else if (!_wcsicmp( b, L"ExtraBold" ) || !_wcsicmp( b, L"UltraBold" )) w = 800;
            else if (!_wcsicmp( b, L"Black" ) || !_wcsicmp( b, L"Heavy" )) w = 900;
            else if (!_wcsicmp( b, L"ExtraBlack" )) w = 950;
            else
            {
                long n = wcstol( b, NULL, 10 );
                if (n >= 100 && n <= 999) w = (UINT16)n;
            }
        }
        WindowsDeleteString( s );
        out->Weight = w;
        return S_OK;
    }
    return E_FAIL;
}

HRESULT xaml_unbox_font_style( IInspectable *val, FontStyle *out )
{
    INT32 i32;
    HSTRING s = NULL;
    if (!out) return E_POINTER;
    if (!val) return E_INVALIDARG;
    if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { *out = (FontStyle)i32; return S_OK; }
    if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
    {
        const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
        if (b && !_wcsicmp( b, L"Italic" )) *out = FontStyle_Italic;
        else if (b && !_wcsicmp( b, L"Oblique" )) *out = FontStyle_Oblique;
        else *out = FontStyle_Normal;
        WindowsDeleteString( s );
        return S_OK;
    }
    return E_FAIL;
}

HRESULT xaml_unbox_stretch( IInspectable *val, Stretch *out )
{
    INT32 i32;
    HSTRING s = NULL;
    if (!out) return E_POINTER;
    if (!val) return E_INVALIDARG;
    if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { *out = (Stretch)i32; return S_OK; }
    if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
    {
        const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
        if (b && !_wcsicmp( b, L"None" )) *out = Stretch_None;
        else if (b && !_wcsicmp( b, L"Fill" )) *out = Stretch_Fill;
        else if (b && !_wcsicmp( b, L"UniformToFill" )) *out = Stretch_UniformToFill;
        else *out = Stretch_Uniform;
        WindowsDeleteString( s );
        return S_OK;
    }
    return E_FAIL;
}

/* ============================================================================
 * Control (Composable Base: IControl..IControl7, Overrides, Protected)
 * ============================================================================ */
static IContentPresenter *find_content_presenter_walk( struct xaml_uielement *root )
{
    IContentPresenter *cp = NULL;
    const struct xaml_vtable_hooks *h;
    UINT32 i, cc;

    if (!root) return NULL;
    if (root->obj.outer &&
        SUCCEEDED(IInspectable_QueryInterface( root->obj.outer, &IID_IContentPresenter, (void **)&cp )) && cp)
        return cp;

    h = root->obj.hooks;
    cc = (h && h->get_children_count) ? h->get_children_count( root ) : root->children_count;
    for (i = 0; i < cc; i++)
    {
        struct xaml_uielement *ch = (h && h->get_child) ? h->get_child( root, i ) : root->children[i];
        if (ch && (cp = find_content_presenter_walk( ch )) != NULL)
            return cp;
    }
    return NULL;
}

struct default_style_dict_entry
{
    WCHAR *uri;
    IResourceDictionary *dict;
};
static struct default_style_dict_entry default_style_dicts[16];
static UINT32 default_style_dict_count = 0;

static IResourceDictionary *get_or_load_default_style_dict( IUriRuntimeClass *uri )
{
    HSTRING hraw = NULL;
    const WCHAR *raw;
    UINT32 i;
    IResourceDictionary *rd = NULL;

    if (!uri) return NULL;
    if (FAILED(IUriRuntimeClass_get_RawUri( uri, &hraw )) || !hraw) return NULL;
    raw = WindowsGetStringRawBuffer( hraw, NULL );
    if (!raw || !*raw) { WindowsDeleteString( hraw ); return NULL; }

    for (i = 0; i < default_style_dict_count; i++)
    {
        if (!_wcsicmp( default_style_dicts[i].uri, raw ))
        {
            WindowsDeleteString( hraw );
            return default_style_dicts[i].dict;
        }
    }

    if (default_style_dict_count < ARRAY_SIZE( default_style_dicts ) &&
        SUCCEEDED(xaml_resource_dictionary_create( NULL, NULL, &rd )) && rd)
    {
        UINT32 idx = default_style_dict_count++;
        default_style_dicts[idx].uri = wcsdup( raw );
        default_style_dicts[idx].dict = rd;
        TRACE( "Loading DefaultStyleResourceUri %s\n", debugstr_w( raw ) );
        xaml_load_component( (IInspectable *)rd, uri, ComponentResourceLocation_Application );
    }
    WindowsDeleteString( hraw );
    return rd;
}

HRESULT xaml_lookup_default_style_resource( const WCHAR *key_name, IInspectable **out )
{
    UINT32 i;
    if (!key_name || !out) return E_INVALIDARG;
    *out = NULL;
    for (i = 0; i < default_style_dict_count; i++)
    {
        if (default_style_dicts[i].dict &&
            SUCCEEDED(xaml_resource_dictionary_lookup_by_name( default_style_dicts[i].dict, key_name, out )) &&
            *out)
            return S_OK;
    }
    return E_BOUNDS;
}

static HRESULT unbox_default_style_key( IInspectable *key, HSTRING *out )
{
    static const IID iid_iref_typename =
        { 0x3830ad99, 0xd8da, 0x53f3, { 0x98, 0x9b, 0xfc, 0x92, 0xad, 0x22, 0x27, 0x78 } };
    typedef struct iref_typename_vtbl {
        HRESULT (WINAPI *QueryInterface)( void *, REFIID, void ** );
        ULONG   (WINAPI *AddRef)( void * );
        ULONG   (WINAPI *Release)( void * );
        HRESULT (WINAPI *GetIids)( void *, ULONG *, IID ** );
        HRESULT (WINAPI *GetRuntimeClassName)( void *, HSTRING * );
        HRESULT (WINAPI *GetTrustLevel)( void *, TrustLevel * );
        HRESULT (WINAPI *get_Value)( void *, TypeName * );
    } iref_typename_vtbl;
    struct { const iref_typename_vtbl *lpVtbl; } *iref = NULL;

    if (!key || !out) return E_INVALIDARG;
    *out = NULL;
    if (SUCCEEDED(xaml_unbox_string( key, out )) && *out)
        return S_OK;
    if (SUCCEEDED(IInspectable_QueryInterface( key, &iid_iref_typename, (void **)&iref )) && iref)
    {
        TypeName tn = { NULL, TypeKind_Primitive };
        HRESULT hr = iref->lpVtbl->get_Value( iref, &tn );
        iref->lpVtbl->Release( iref );
        if (SUCCEEDED(hr) && tn.Name)
        {
            *out = tn.Name;
            return S_OK;
        }
    }
    return TYPE_E_TYPEMISMATCH;
}

static void ctrl_try_apply_implicit_style( struct xaml_control *ctrl )
{
    const WCHAR *candidates[4] = { NULL, NULL, NULL, NULL };
    WCHAR dsk_short[256];
    HSTRING dsk_str = NULL, rcn_str = NULL;
    IResourceDictionary *def_dict = NULL;
    int n = 0, i;

    if (!ctrl || ctrl->template_obj) return;
    if (ctrl->fe.style)
    {
        xaml_frameworkelement_apply_style_ex( &ctrl->fe, ctrl->fe.style, FALSE );
        if (ctrl->template_obj) return;
    }

    dsk_short[0] = 0;
    if (ctrl->default_style_key && SUCCEEDED(unbox_default_style_key( ctrl->default_style_key, &dsk_str )) && dsk_str)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( dsk_str, NULL );
        if (s && *s)
        {
            const WCHAR *comma = wcschr( s, ',' );
            if (comma && (size_t)(comma - s) < ARRAY_SIZE( dsk_short ))
            {
                memcpy( dsk_short, s, (comma - s) * sizeof(WCHAR) );
                dsk_short[comma - s] = 0;
                candidates[n++] = dsk_short;
            }
            candidates[n++] = s;
        }
    }
    if (ctrl->fe.ui.obj.outer && SUCCEEDED(IInspectable_GetRuntimeClassName( ctrl->fe.ui.obj.outer, &rcn_str )) && rcn_str)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( rcn_str, NULL );
        if (s && *s) candidates[n++] = s;
    }
    if (ctrl->fe.ui.obj.runtime_class_name && *ctrl->fe.ui.obj.runtime_class_name)
        candidates[n++] = ctrl->fe.ui.obj.runtime_class_name;

    if (ctrl->default_style_resource_uri)
        def_dict = get_or_load_default_style_dict( ctrl->default_style_resource_uri );

    for (i = 0; i < n && !ctrl->template_obj; i++)
    {
        IInspectable *res = NULL;
        if (SUCCEEDED(xaml_lookup_resource_in_tree( &ctrl->fe.ui, candidates[i], &res )) && res)
        {
            IStyle *st = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( res, &IID_IStyle, (void **)&st )) && st)
            {
                TRACE( "Applying implicit Style for %s on control %p\n", debugstr_w( candidates[i] ), ctrl );
                xaml_frameworkelement_apply_style_ex( &ctrl->fe, st, TRUE );
                IStyle_Release( st );
            }
            IInspectable_Release( res );
        }
        if (!ctrl->template_obj && def_dict)
        {
            res = NULL;
            if (SUCCEEDED(xaml_resource_dictionary_lookup_by_name( def_dict, candidates[i], &res )) && res)
            {
                IStyle *st = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( res, &IID_IStyle, (void **)&st )) && st)
                {
                    TRACE( "Applying DefaultStyleResourceUri Style for %s on control %p\n", debugstr_w( candidates[i] ), ctrl );
                    xaml_frameworkelement_apply_style_ex( &ctrl->fe, st, TRUE );
                    IStyle_Release( st );
                }
                IInspectable_Release( res );
            }
        }
    }

    if (dsk_str) WindowsDeleteString( dsk_str );
    if (rcn_str) WindowsDeleteString( rcn_str );
}

HRESULT xaml_control_apply_template( struct xaml_control *ctrl, boolean *applied )
{
    IFrameworkElementOverrides *fe_ov = NULL;
    if (applied) *applied = FALSE;
    if (!ctrl) return E_INVALIDARG;

    if (ctrl->template_applied)
    {
        if (applied) *applied = FALSE;
        return S_OK;
    }

    /* Mark applied before instantiating to prevent re-entrant loops during layout/XBF */
    ctrl->template_applied = TRUE;

    if (!ctrl->template_obj)
        ctrl_try_apply_implicit_style( ctrl );

    if (ctrl->template_obj)
    {
        IInspectable *root_insp = NULL;
        if (SUCCEEDED(xaml_template_load_content( (IInspectable *)ctrl->template_obj,
                                                  ctrl->fe.ui.obj.outer, &root_insp )) && root_insp)
        {
            struct xaml_uielement *root_ui = xaml_uielement_from_inspectable( root_insp );
            if (root_ui)
            {
                if (ctrl->template_root)
                    xaml_uielement_remove_child( &ctrl->fe.ui, ctrl->template_root );

                xaml_uielement_add_child( &ctrl->fe.ui, root_ui );
                ctrl->template_root = root_ui;

                /* If this Control is a ContentControl, wire its Content/Template into the template's ContentPresenter */
                if (ctrl->fe.ui.obj.class_id == XAML_CLASS_CONTENT_CONTROL ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_FRAME ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_BUTTON ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_TOGGLE_BUTTON ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_HYPERLINK_BUTTON ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_REPEAT_BUTTON ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_CHECK_BOX ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_RADIO_BUTTON ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_LIST_VIEW_ITEM ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_GRID_VIEW_ITEM ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_COMBO_BOX_ITEM ||
                    ctrl->fe.ui.obj.class_id == XAML_CLASS_CONTENT_DIALOG)
                {
                    struct xaml_content_control *cc = CONTAINING_RECORD( ctrl, struct xaml_content_control, ctrl );
                    IContentPresenter *cp = find_content_presenter_walk( root_ui );
                    if (cp)
                    {
                        if (cc->content_ui)
                        {
                            xaml_uielement_remove_child( &ctrl->fe.ui, cc->content_ui );
                            cc->content_ui = NULL;
                        }
                        if (cc->content_template)
                            IContentPresenter_put_ContentTemplate( cp, cc->content_template );
                        if (cc->content_template_selector)
                            IContentPresenter_put_ContentTemplateSelector( cp, cc->content_template_selector );
                        if (cc->content)
                            IContentPresenter_put_Content( cp, cc->content );
                        IContentPresenter_Release( cp );
                    }
                    else if (cc->content_ui && ctrl->fe.ui.obj.class_id != XAML_CLASS_FRAME)
                    {
                        xaml_uielement_remove_child( &ctrl->fe.ui, cc->content_ui );
                        cc->content_ui = NULL;
                    }
                }
            }
            IInspectable_Release( root_insp );
        }
    }

    if (ctrl->template_root)
    {
        if (ctrl->fe.ui.obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX)
            xaml_autosuggest_sync_template_parts( &ctrl->fe.ui );
        if (SUCCEEDED(xaml_object_qi_outer( &ctrl->fe.ui.obj, &IID_IFrameworkElementOverrides, (void **)&fe_ov )))
        {
            IFrameworkElementOverrides_OnApplyTemplate( fe_ov );
            IFrameworkElementOverrides_Release( fe_ov );
        }
        if (ctrl->fe.ui.obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX)
            xaml_autosuggest_sync_template_parts( &ctrl->fe.ui );
        else if (ctrl->fe.ui.obj.class_id == XAML_CLASS_TEXT_BOX)
        {
            struct xaml_uielement *anc = ctrl->fe.ui.parent;
            int depth = 0;
            while (anc && depth < 6)
            {
                if (anc->obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX)
                {
                    xaml_autosuggest_sync_template_parts( anc );
                    break;
                }
                anc = anc->parent;
                depth++;
            }
        }
        if (applied) *applied = TRUE;
    }
    return S_OK;
}

BOOL xaml_control_has_template_root( struct xaml_uielement *elem )
{
    IControl *ctrl = NULL;
    struct xaml_control *c;
    if (!elem || !elem->obj.outer) return FALSE;
    if (FAILED(IInspectable_QueryInterface( elem->obj.outer, &IID_IControl, (void **)&ctrl )) || !ctrl)
        return FALSE;
    c = CONTAINING_RECORD( ctrl, struct xaml_control, IControl_iface );
    IControl_Release( ctrl );
    return c->template_root != NULL;
}

BOOL xaml_control_get_corner_radius( struct xaml_uielement *elem, CornerRadius *cr )
{
    IControl *ctrl = NULL;
    struct xaml_control *c;
    if (!elem || !elem->obj.outer || !cr) return FALSE;
    if (FAILED(IInspectable_QueryInterface( elem->obj.outer, &IID_IControl, (void **)&ctrl )) || !ctrl)
        return FALSE;
    c = CONTAINING_RECORD( ctrl, struct xaml_control, IControl_iface );
    *cr = c->corner_radius;
    IControl_Release( ctrl );
    return TRUE;
}

#define CTRL_DEFINE_VAL_PROP( pfx, iface_t, prop, field, val_t, pbit ) \
    static HRESULT WINAPI pfx##_get_##prop( iface_t *iface, val_t *retval ) \
    { if (!retval) return E_POINTER; *retval = impl_from_##iface_t( iface )->field; return S_OK; } \
    static HRESULT WINAPI pfx##_put_##prop( iface_t *iface, val_t value ) \
    { \
        struct xaml_control *c = impl_from_##iface_t( iface ); \
        c->field = value; \
        xaml_fe_mark_prop_set( &c->fe, pbit ); \
        xaml_uielement_invalidate_visual( &c->fe.ui ); \
        xaml_object_notify_property_changed( &c->fe.ui.obj, XAML_WIDEN_IDENT(prop) ); \
        return S_OK; \
    }

#define CTRL_DEFINE_IFACE_PROP( pfx, iface_t, prop, field, val_t, pbit ) \
    static HRESULT WINAPI pfx##_get_##prop( iface_t *iface, val_t **retval ) \
    { return xaml_return_iface( impl_from_##iface_t( iface )->field, (void **)retval ); } \
    static HRESULT WINAPI pfx##_put_##prop( iface_t *iface, val_t *value ) \
    { \
        struct xaml_control *c = impl_from_##iface_t( iface ); \
        xaml_replace_iface( (void **)&c->field, value ); \
        xaml_fe_mark_prop_set( &c->fe, pbit ); \
        xaml_uielement_invalidate_visual( &c->fe.ui ); \
        xaml_object_notify_property_changed( &c->fe.ui.obj, XAML_WIDEN_IDENT(prop) ); \
        return S_OK; \
    }

DEFINE_XAML_IINSPECTABLE( ctrl, IControl, struct xaml_control, &impl->fe.ui.obj )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, FontSize, font_size, DOUBLE, XAML_PROP_FONT_SIZE )
CTRL_DEFINE_IFACE_PROP( ctrl, IControl, FontFamily, font_family, IFontFamily, XAML_PROP_FONT_FAMILY )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, FontWeight, font_weight, FontWeight, XAML_PROP_FONT_WEIGHT )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, FontStyle, font_style, FontStyle, XAML_PROP_FONT_STYLE )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, FontStretch, font_stretch, FontStretch, XAML_PROP_FONT_STRETCH )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, CharacterSpacing, character_spacing, INT32, XAML_PROP_CHARACTER_SPACING )
CTRL_DEFINE_IFACE_PROP( ctrl, IControl, Foreground, foreground, IBrush, XAML_PROP_FOREGROUND )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, IsTabStop, is_tab_stop, boolean, XAML_PROP_IS_TAB_STOP )
static HRESULT WINAPI ctrl_get_IsEnabled( IControl *i, boolean *v ) { *v = impl_from_IControl( i )->is_enabled; return S_OK; }
static HRESULT WINAPI ctrl_put_IsEnabled( IControl *i, boolean v )
{
    struct xaml_control *c = impl_from_IControl( i );
    xaml_fe_mark_prop_set( &c->fe, XAML_PROP_IS_ENABLED );
    if (c->is_enabled != v)
    {
        c->is_enabled = v;
        xaml_ctrl_fire_event_handler( &c->ev_is_enabled_changed, c->fe.ui.obj.outer, NULL );
    }
    return S_OK;
}
XAML_DEFINE_VAL_PROP( ctrl, IControl, struct xaml_control, TabIndex, tab_index, INT32 )
XAML_DEFINE_VAL_PROP( ctrl, IControl, struct xaml_control, TabNavigation, tab_navigation, KeyboardNavigationMode )
static HRESULT WINAPI ctrl_get_Template( IControl *i, IControlTemplate **v )
{ return xaml_return_iface( impl_from_IControl( i )->template_obj, (void **)v ); }
static HRESULT WINAPI ctrl_put_Template( IControl *i, IControlTemplate *v )
{
    struct xaml_control *c = impl_from_IControl( i );
    xaml_replace_iface( (void **)&c->template_obj, v );
    xaml_fe_mark_prop_set( &c->fe, XAML_PROP_TEMPLATE );
    c->template_applied = FALSE;
    xaml_uielement_invalidate_measure( &c->fe.ui );
    return S_OK;
}
CTRL_DEFINE_VAL_PROP( ctrl, IControl, Padding, padding, Thickness, XAML_PROP_PADDING )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, HorizontalContentAlignment, horizontal_content_alignment, HorizontalAlignment, XAML_PROP_HCONTENT_ALIGN )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, VerticalContentAlignment, vertical_content_alignment, VerticalAlignment, XAML_PROP_VCONTENT_ALIGN )
CTRL_DEFINE_IFACE_PROP( ctrl, IControl, Background, background, IBrush, XAML_PROP_BACKGROUND )
CTRL_DEFINE_VAL_PROP( ctrl, IControl, BorderThickness, border_thickness, Thickness, XAML_PROP_BORDER_THICKNESS )
CTRL_DEFINE_IFACE_PROP( ctrl, IControl, BorderBrush, border_brush, IBrush, XAML_PROP_BORDER_BRUSH )
static HRESULT WINAPI ctrl_get_FocusState( IControl *i, FocusState *v ) { *v = impl_from_IControl( i )->focus_state; return S_OK; }
XAML_DEFINE_EVENT_PROP( ctrl, IControl, struct xaml_control, IsEnabledChanged, ev_is_enabled_changed, IDependencyPropertyChangedEventHandler )
static HRESULT WINAPI ctrl_ApplyTemplate( IControl *i, boolean *retval )
{ return xaml_control_apply_template( impl_from_IControl( i ), retval ); }
static HRESULT WINAPI ctrl_Focus( IControl *i, FocusState value, boolean *retval )
{
    struct xaml_control *c = impl_from_IControl( i );
    if (!c->is_enabled || value == FocusState_Unfocused)
    {
        if (retval) *retval = FALSE;
        return S_OK;
    }
    c->focus_state = value;
    xaml_input_set_focused_element( &c->fe.ui, value );
    if (retval) *retval = TRUE;
    return S_OK;
}
static const IControlVtbl ctrl_vtbl =
{
    ctrl_QueryInterface, ctrl_AddRef, ctrl_Release, ctrl_GetIids, ctrl_GetRuntimeClassName, ctrl_GetTrustLevel,
    ctrl_get_FontSize, ctrl_put_FontSize, ctrl_get_FontFamily, ctrl_put_FontFamily,
    ctrl_get_FontWeight, ctrl_put_FontWeight, ctrl_get_FontStyle, ctrl_put_FontStyle,
    ctrl_get_FontStretch, ctrl_put_FontStretch, ctrl_get_CharacterSpacing, ctrl_put_CharacterSpacing,
    ctrl_get_Foreground, ctrl_put_Foreground, ctrl_get_IsTabStop, ctrl_put_IsTabStop,
    ctrl_get_IsEnabled, ctrl_put_IsEnabled, ctrl_get_TabIndex, ctrl_put_TabIndex,
    ctrl_get_TabNavigation, ctrl_put_TabNavigation, ctrl_get_Template, ctrl_put_Template,
    ctrl_get_Padding, ctrl_put_Padding, ctrl_get_HorizontalContentAlignment, ctrl_put_HorizontalContentAlignment,
    ctrl_get_VerticalContentAlignment, ctrl_put_VerticalContentAlignment,
    ctrl_get_Background, ctrl_put_Background, ctrl_get_BorderThickness, ctrl_put_BorderThickness,
    ctrl_get_BorderBrush, ctrl_put_BorderBrush, ctrl_get_FocusState,
    ctrl_add_IsEnabledChanged, ctrl_remove_IsEnabledChanged, ctrl_ApplyTemplate, ctrl_Focus,
};

DEFINE_XAML_IINSPECTABLE( ctrl2, IControl2, struct xaml_control, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( ctrl2, IControl2, struct xaml_control, IsTextScaleFactorEnabled, is_text_scale_factor_enabled, boolean )
static const IControl2Vtbl ctrl2_vtbl =
{ ctrl2_QueryInterface, ctrl2_AddRef, ctrl2_Release, ctrl2_GetIids, ctrl2_GetRuntimeClassName, ctrl2_GetTrustLevel, ctrl2_get_IsTextScaleFactorEnabled, ctrl2_put_IsTextScaleFactorEnabled };

DEFINE_XAML_IINSPECTABLE( ctrl3, IControl3, struct xaml_control, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( ctrl3, IControl3, struct xaml_control, UseSystemFocusVisuals, use_system_focus_visuals, boolean )
static const IControl3Vtbl ctrl3_vtbl =
{ ctrl3_QueryInterface, ctrl3_AddRef, ctrl3_Release, ctrl3_GetIids, ctrl3_GetRuntimeClassName, ctrl3_GetTrustLevel, ctrl3_get_UseSystemFocusVisuals, ctrl3_put_UseSystemFocusVisuals };

DEFINE_XAML_IINSPECTABLE( ctrl4, IControl4, struct xaml_control, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( ctrl4, IControl4, struct xaml_control, IsFocusEngagementEnabled, is_focus_engagement_enabled, boolean )
XAML_DEFINE_VAL_PROP( ctrl4, IControl4, struct xaml_control, IsFocusEngaged, is_focus_engaged, boolean )
XAML_DEFINE_VAL_PROP( ctrl4, IControl4, struct xaml_control, RequiresPointer, requires_pointer, RequiresPointer )
XAML_DEFINE_IFACE_PROP( ctrl4, IControl4, struct xaml_control, XYFocusLeft, xy_focus_left, IDependencyObject )
XAML_DEFINE_IFACE_PROP( ctrl4, IControl4, struct xaml_control, XYFocusRight, xy_focus_right, IDependencyObject )
XAML_DEFINE_IFACE_PROP( ctrl4, IControl4, struct xaml_control, XYFocusUp, xy_focus_up, IDependencyObject )
XAML_DEFINE_IFACE_PROP( ctrl4, IControl4, struct xaml_control, XYFocusDown, xy_focus_down, IDependencyObject )
XAML_DEFINE_VAL_PROP( ctrl4, IControl4, struct xaml_control, ElementSoundMode, element_sound_mode, ElementSoundMode )
XAML_DEFINE_EVENT_PROP( ctrl4, IControl4, struct xaml_control, FocusEngaged, ev_focus_engaged, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CControl_Windows__CUI__CXaml__CControls__CFocusEngagedEventArgs )
XAML_DEFINE_EVENT_PROP( ctrl4, IControl4, struct xaml_control, FocusDisengaged, ev_focus_disengaged, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CControl_Windows__CUI__CXaml__CControls__CFocusDisengagedEventArgs )
static HRESULT WINAPI ctrl4_RemoveFocusEngagement( IControl4 *i ) { impl_from_IControl4( i )->is_focus_engaged = FALSE; return S_OK; }
static const IControl4Vtbl ctrl4_vtbl =
{
    ctrl4_QueryInterface, ctrl4_AddRef, ctrl4_Release, ctrl4_GetIids, ctrl4_GetRuntimeClassName, ctrl4_GetTrustLevel,
    ctrl4_get_IsFocusEngagementEnabled, ctrl4_put_IsFocusEngagementEnabled,
    ctrl4_get_IsFocusEngaged, ctrl4_put_IsFocusEngaged,
    ctrl4_get_RequiresPointer, ctrl4_put_RequiresPointer,
    ctrl4_get_XYFocusLeft, ctrl4_put_XYFocusLeft, ctrl4_get_XYFocusRight, ctrl4_put_XYFocusRight,
    ctrl4_get_XYFocusUp, ctrl4_put_XYFocusUp, ctrl4_get_XYFocusDown, ctrl4_put_XYFocusDown,
    ctrl4_get_ElementSoundMode, ctrl4_put_ElementSoundMode,
    ctrl4_add_FocusEngaged, ctrl4_remove_FocusEngaged,
    ctrl4_add_FocusDisengaged, ctrl4_remove_FocusDisengaged, ctrl4_RemoveFocusEngagement,
};

DEFINE_XAML_IINSPECTABLE( ctrl5, IControl5, struct xaml_control, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( ctrl5, IControl5, struct xaml_control, DefaultStyleResourceUri, default_style_resource_uri, IUriRuntimeClass )
static const IControl5Vtbl ctrl5_vtbl =
{ ctrl5_QueryInterface, ctrl5_AddRef, ctrl5_Release, ctrl5_GetIids, ctrl5_GetRuntimeClassName, ctrl5_GetTrustLevel, ctrl5_get_DefaultStyleResourceUri, ctrl5_put_DefaultStyleResourceUri };

DEFINE_XAML_IINSPECTABLE( ctrl7, IControl7, struct xaml_control, &impl->fe.ui.obj )
CTRL_DEFINE_VAL_PROP( ctrl7, IControl7, BackgroundSizing, background_sizing, BackgroundSizing, XAML_PROP_BACKGROUND_SIZING )
CTRL_DEFINE_VAL_PROP( ctrl7, IControl7, CornerRadius, corner_radius, CornerRadius, XAML_PROP_CORNER_RADIUS )
static const IControl7Vtbl ctrl7_vtbl =
{ ctrl7_QueryInterface, ctrl7_AddRef, ctrl7_Release, ctrl7_GetIids, ctrl7_GetRuntimeClassName, ctrl7_GetTrustLevel, ctrl7_get_BackgroundSizing, ctrl7_put_BackgroundSizing, ctrl7_get_CornerRadius, ctrl7_put_CornerRadius };

DEFINE_XAML_IINSPECTABLE( ctrl_ov, IControlOverrides, struct xaml_control, &impl->fe.ui.obj )
static HRESULT WINAPI ctrl_ov_OnPointerEntered( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnPointerPressed( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnPointerMoved( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnPointerReleased( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnPointerExited( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnPointerCaptureLost( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnPointerCanceled( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnPointerWheelChanged( IControlOverrides *i, IPointerRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnTapped( IControlOverrides *i, ITappedRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnDoubleTapped( IControlOverrides *i, IDoubleTappedRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnHolding( IControlOverrides *i, IHoldingRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnRightTapped( IControlOverrides *i, IRightTappedRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnManipulationStarting( IControlOverrides *i, IManipulationStartingRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnManipulationInertiaStarting( IControlOverrides *i, IManipulationInertiaStartingRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnManipulationStarted( IControlOverrides *i, IManipulationStartedRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnManipulationDelta( IControlOverrides *i, IManipulationDeltaRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnManipulationCompleted( IControlOverrides *i, IManipulationCompletedRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnKeyUp( IControlOverrides *i, IKeyRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnKeyDown( IControlOverrides *i, IKeyRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnGotFocus( IControlOverrides *i, IRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnLostFocus( IControlOverrides *i, IRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnDragEnter( IControlOverrides *i, IDragEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnDragLeave( IControlOverrides *i, IDragEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnDragOver( IControlOverrides *i, IDragEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov_OnDrop( IControlOverrides *i, IDragEventArgs *e ) { return S_OK; }
static const IControlOverridesVtbl ctrl_ov_vtbl =
{
    ctrl_ov_QueryInterface, ctrl_ov_AddRef, ctrl_ov_Release, ctrl_ov_GetIids, ctrl_ov_GetRuntimeClassName, ctrl_ov_GetTrustLevel,
    ctrl_ov_OnPointerEntered, ctrl_ov_OnPointerPressed, ctrl_ov_OnPointerMoved, ctrl_ov_OnPointerReleased,
    ctrl_ov_OnPointerExited, ctrl_ov_OnPointerCaptureLost, ctrl_ov_OnPointerCanceled, ctrl_ov_OnPointerWheelChanged,
    ctrl_ov_OnTapped, ctrl_ov_OnDoubleTapped, ctrl_ov_OnHolding, ctrl_ov_OnRightTapped,
    ctrl_ov_OnManipulationStarting, ctrl_ov_OnManipulationInertiaStarting, ctrl_ov_OnManipulationStarted,
    ctrl_ov_OnManipulationDelta, ctrl_ov_OnManipulationCompleted,
    ctrl_ov_OnKeyUp, ctrl_ov_OnKeyDown, ctrl_ov_OnGotFocus, ctrl_ov_OnLostFocus,
    ctrl_ov_OnDragEnter, ctrl_ov_OnDragLeave, ctrl_ov_OnDragOver, ctrl_ov_OnDrop,
};

DEFINE_XAML_IINSPECTABLE( ctrl_ov6, IControlOverrides6, struct xaml_control, &impl->fe.ui.obj )
static HRESULT WINAPI ctrl_ov6_OnPreviewKeyDown( IControlOverrides6 *i, IKeyRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov6_OnPreviewKeyUp( IControlOverrides6 *i, IKeyRoutedEventArgs *e ) { return S_OK; }
static HRESULT WINAPI ctrl_ov6_OnCharacterReceived( IControlOverrides6 *i, ICharacterReceivedRoutedEventArgs *e ) { return S_OK; }
static const IControlOverrides6Vtbl ctrl_ov6_vtbl =
{ ctrl_ov6_QueryInterface, ctrl_ov6_AddRef, ctrl_ov6_Release, ctrl_ov6_GetIids, ctrl_ov6_GetRuntimeClassName, ctrl_ov6_GetTrustLevel, ctrl_ov6_OnPreviewKeyDown, ctrl_ov6_OnPreviewKeyUp, ctrl_ov6_OnCharacterReceived };

DEFINE_XAML_IINSPECTABLE( ctrl_prot, IControlProtected, struct xaml_control, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( ctrl_prot, IControlProtected, struct xaml_control, DefaultStyleKey, default_style_key, IInspectable )
static HRESULT WINAPI ctrl_prot_GetTemplateChild( IControlProtected *i, HSTRING child_name, IDependencyObject **retval )
{
    struct xaml_control *c = impl_from_IControlProtected( i );
    const WCHAR *buf;
    IInspectable *found = NULL;
    if (!retval) return E_POINTER;
    *retval = NULL;
    buf = WindowsGetStringRawBuffer( child_name, NULL );
    if (!buf || !*buf) return S_OK;
    if (SUCCEEDED(xaml_frameworkelement_find_name_walk( c->template_root ? c->template_root : &c->fe.ui, buf, &found )) && found)
    {
        IInspectable_QueryInterface( found, &IID_IDependencyObject, (void **)retval );
        IInspectable_Release( found );
    }
    return S_OK;
}
static const IControlProtectedVtbl ctrl_prot_vtbl =
{ ctrl_prot_QueryInterface, ctrl_prot_AddRef, ctrl_prot_Release, ctrl_prot_GetIids, ctrl_prot_GetRuntimeClassName, ctrl_prot_GetTrustLevel, ctrl_prot_get_DefaultStyleKey, ctrl_prot_put_DefaultStyleKey, ctrl_prot_GetTemplateChild };

static HRESULT ctrl_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_control *c = CONTAINING_RECORD( o, struct xaml_control, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IControl ))           { *out = &c->IControl_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControl2 ))          { *out = &c->IControl2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControl3 ))          { *out = &c->IControl3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControl4 ))          { *out = &c->IControl4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControl5 ))          { *out = &c->IControl5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControl7 ))          { *out = &c->IControl7_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlOverrides ))  { *out = &c->IControlOverrides_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlOverrides6 )) { *out = &c->IControlOverrides6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlProtected ))  { *out = &c->IControlProtected_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void ctrl_destroy( struct xaml_object *o )
{
    struct xaml_control *c = CONTAINING_RECORD( o, struct xaml_control, fe.ui.obj );
    if (c->font_family) IFontFamily_Release( c->font_family );
    if (c->background) IBrush_Release( c->background );
    if (c->foreground) IBrush_Release( c->foreground );
    if (c->border_brush) IBrush_Release( c->border_brush );
    if (c->template_obj) IControlTemplate_Release( c->template_obj );
    if (c->default_style_key) IInspectable_Release( c->default_style_key );
    if (c->default_style_resource_uri) IUriRuntimeClass_Release( c->default_style_resource_uri );
    if (c->xy_focus_left) IDependencyObject_Release( c->xy_focus_left );
    if (c->xy_focus_right) IDependencyObject_Release( c->xy_focus_right );
    if (c->xy_focus_up) IDependencyObject_Release( c->xy_focus_up );
    if (c->xy_focus_down) IDependencyObject_Release( c->xy_focus_down );
    xaml_event_list_destroy( &c->ev_is_enabled_changed );
    xaml_event_list_destroy( &c->ev_focus_engaged );
    xaml_event_list_destroy( &c->ev_focus_disengaged );
    xaml_event_list_destroy( &c->ev_character_received );
}

static HRESULT ctrl_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_control *c = CONTAINING_RECORD( o, struct xaml_control, fe.ui.obj );
    if (!wcscmp( name, L"FontSize" )) { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { c->font_size = d; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_FONT_SIZE ); xaml_uielement_invalidate_measure( &c->fe.ui ); xaml_object_notify_property_changed( o, L"FontSize" ); return S_OK; } }
    else if (!wcscmp( name, L"FontFamily" ))
    {
        IFontFamily *ff = NULL;
        if (SUCCEEDED(xaml_unbox_font_family( val, &ff )))
        {
            xaml_replace_iface( (void **)&c->font_family, ff );
            if (ff) IFontFamily_Release( ff );
            xaml_fe_mark_prop_set( &c->fe, XAML_PROP_FONT_FAMILY );
            xaml_uielement_invalidate_visual( &c->fe.ui );
            xaml_object_notify_property_changed( o, L"FontFamily" );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"FontWeight" )) { FontWeight fw; if (SUCCEEDED(xaml_unbox_font_weight( val, &fw ))) { c->font_weight = fw; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_FONT_WEIGHT ); xaml_uielement_invalidate_visual( &c->fe.ui ); xaml_object_notify_property_changed( o, L"FontWeight" ); return S_OK; } }
    else if (!wcscmp( name, L"FontStyle" )) { FontStyle fs; if (SUCCEEDED(xaml_unbox_font_style( val, &fs ))) { c->font_style = fs; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_FONT_STYLE ); xaml_uielement_invalidate_visual( &c->fe.ui ); xaml_object_notify_property_changed( o, L"FontStyle" ); return S_OK; } }
    else if (!wcscmp( name, L"IsEnabled" )) { boolean b; if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { c->is_enabled = b; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_IS_ENABLED ); return S_OK; } }
    else if (!wcscmp( name, L"IsTabStop" )) { boolean b; if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { c->is_tab_stop = b; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_IS_TAB_STOP ); return S_OK; } }
    else if (!wcscmp( name, L"Padding" )) { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { c->padding = t; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_PADDING ); xaml_uielement_invalidate_measure( &c->fe.ui ); xaml_object_notify_property_changed( o, L"Padding" ); return S_OK; } }
    else if (!wcscmp( name, L"BorderThickness" )) { Thickness t; if (SUCCEEDED(xaml_unbox_thickness( val, &t ))) { c->border_thickness = t; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_BORDER_THICKNESS ); xaml_uielement_invalidate_measure( &c->fe.ui ); xaml_object_notify_property_changed( o, L"BorderThickness" ); return S_OK; } }
    else if (!wcscmp( name, L"CornerRadius" )) { CornerRadius cr; if (SUCCEEDED(xaml_unbox_corner_radius( val, &cr ))) { c->corner_radius = cr; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_CORNER_RADIUS ); xaml_uielement_invalidate_visual( &c->fe.ui ); xaml_object_notify_property_changed( o, L"CornerRadius" ); return S_OK; } }
    else if (!wcscmp( name, L"Background" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&c->background, b ); if (b) IBrush_Release( b ); xaml_fe_mark_prop_set( &c->fe, XAML_PROP_BACKGROUND ); xaml_uielement_invalidate_visual( &c->fe.ui ); xaml_object_notify_property_changed( o, L"Background" ); return S_OK; } }
    else if (!wcscmp( name, L"Foreground" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&c->foreground, b ); if (b) IBrush_Release( b ); xaml_fe_mark_prop_set( &c->fe, XAML_PROP_FOREGROUND ); xaml_uielement_invalidate_visual( &c->fe.ui ); xaml_object_notify_property_changed( o, L"Foreground" ); return S_OK; } }
    else if (!wcscmp( name, L"BorderBrush" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&c->border_brush, b ); if (b) IBrush_Release( b ); xaml_fe_mark_prop_set( &c->fe, XAML_PROP_BORDER_BRUSH ); xaml_uielement_invalidate_visual( &c->fe.ui ); xaml_object_notify_property_changed( o, L"BorderBrush" ); return S_OK; } }
    else if (!wcscmp( name, L"HorizontalContentAlignment" ))
    {
        INT32 i32; HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { c->horizontal_content_alignment = (HorizontalAlignment)i32; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_HCONTENT_ALIGN ); xaml_object_notify_property_changed( o, L"HorizontalContentAlignment" ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Left" )) c->horizontal_content_alignment = HorizontalAlignment_Left;
            else if (b && !_wcsicmp( b, L"Center" )) c->horizontal_content_alignment = HorizontalAlignment_Center;
            else if (b && !_wcsicmp( b, L"Right" )) c->horizontal_content_alignment = HorizontalAlignment_Right;
            else c->horizontal_content_alignment = HorizontalAlignment_Stretch;
            WindowsDeleteString( s );
            xaml_fe_mark_prop_set( &c->fe, XAML_PROP_HCONTENT_ALIGN );
            xaml_object_notify_property_changed( o, L"HorizontalContentAlignment" );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"VerticalContentAlignment" ))
    {
        INT32 i32; HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { c->vertical_content_alignment = (VerticalAlignment)i32; xaml_fe_mark_prop_set( &c->fe, XAML_PROP_VCONTENT_ALIGN ); xaml_object_notify_property_changed( o, L"VerticalContentAlignment" ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Top" )) c->vertical_content_alignment = VerticalAlignment_Top;
            else if (b && !_wcsicmp( b, L"Center" )) c->vertical_content_alignment = VerticalAlignment_Center;
            else if (b && !_wcsicmp( b, L"Bottom" )) c->vertical_content_alignment = VerticalAlignment_Bottom;
            else c->vertical_content_alignment = VerticalAlignment_Stretch;
            WindowsDeleteString( s );
            xaml_fe_mark_prop_set( &c->fe, XAML_PROP_VCONTENT_ALIGN );
            xaml_object_notify_property_changed( o, L"VerticalContentAlignment" );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"Template" )) { IControlTemplate *ct = NULL; if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IControlTemplate, (void **)&ct ))) { ctrl_put_Template( &c->IControl_iface, ct ); IControlTemplate_Release( ct ); return S_OK; } }
    else if (!wcscmp( name, L"DefaultStyleKey" )) { xaml_replace_iface( (void **)&c->default_style_key, val ); return S_OK; }
    else if (!wcscmp( name, L"DefaultStyleResourceUri" ))
    {
        IUriRuntimeClass *uri = NULL;
        if (SUCCEEDED(xaml_unbox_uri( val, &uri )))
        {
            xaml_replace_iface( (void **)&c->default_style_resource_uri, uri );
            if (uri) IUriRuntimeClass_Release( uri );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}

static HRESULT ctrl_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_control *c = (struct xaml_control *)o;
    if (!name || !val) return E_INVALIDARG;
    if (!wcscmp( name, L"IsEnabled" )) return xaml_box_boolean( c->is_enabled, val );
    if (!wcscmp( name, L"IsTabStop" )) return xaml_box_boolean( c->is_tab_stop, val );
    if (!wcscmp( name, L"TabIndex" )) return xaml_box_int32( c->tab_index, val );
    if (!wcscmp( name, L"FontSize" )) return xaml_box_double( c->font_size, val );
    if (!wcscmp( name, L"FontFamily" )) { *val = (IInspectable *)c->font_family; if (*val) IInspectable_AddRef( *val ); return S_OK; }
    if (!wcscmp( name, L"FontWeight" )) return xaml_box_int32( (INT32)c->font_weight.Weight, val );
    if (!wcscmp( name, L"FontStyle" )) return xaml_box_int32( (INT32)c->font_style, val );
    if (!wcscmp( name, L"Padding" )) return xaml_box_thickness( c->padding, val );
    if (!wcscmp( name, L"BorderThickness" )) return xaml_box_thickness( c->border_thickness, val );
    if (!wcscmp( name, L"CornerRadius" )) return xaml_box_corner_radius( c->corner_radius, val );
    if (!wcscmp( name, L"HorizontalContentAlignment" )) return xaml_box_int32( c->horizontal_content_alignment, val );
    if (!wcscmp( name, L"VerticalContentAlignment" )) return xaml_box_int32( c->vertical_content_alignment, val );
    if (!wcscmp( name, L"Background" )) { *val = (IInspectable *)c->background; if (*val) IInspectable_AddRef( *val ); return S_OK; }
    if (!wcscmp( name, L"Foreground" )) { *val = (IInspectable *)c->foreground; if (*val) IInspectable_AddRef( *val ); return S_OK; }
    if (!wcscmp( name, L"BorderBrush" )) { *val = (IInspectable *)c->border_brush; if (*val) IInspectable_AddRef( *val ); return S_OK; }
    if (!wcscmp( name, L"Template" )) { *val = (IInspectable *)c->template_obj; if (*val) IInspectable_AddRef( *val ); return S_OK; }
    return E_NOTIMPL;
}

const struct xaml_vtable_hooks xaml_control_hooks =
{ &xaml_frameworkelement_hooks, ctrl_qi, ctrl_destroy, NULL, NULL, NULL, NULL, NULL, NULL, ctrl_set_prop, ctrl_get_prop, NULL, NULL };

void xaml_control_init( struct xaml_control *c, enum xaml_class_id class_id,
                        const WCHAR *runtime_class_name,
                        const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_frameworkelement_init( &c->fe, class_id, runtime_class_name,
                                hooks ? hooks : &xaml_control_hooks, outer );
    c->fe.ui.obj.is_control = 1;
    c->IControl_iface.lpVtbl = &ctrl_vtbl;
    c->IControl2_iface.lpVtbl = &ctrl2_vtbl;
    c->IControl3_iface.lpVtbl = &ctrl3_vtbl;
    c->IControl4_iface.lpVtbl = &ctrl4_vtbl;
    c->IControl5_iface.lpVtbl = &ctrl5_vtbl;
    c->IControl7_iface.lpVtbl = &ctrl7_vtbl;
    c->IControlOverrides_iface.lpVtbl = &ctrl_ov_vtbl;
    c->IControlOverrides6_iface.lpVtbl = &ctrl_ov6_vtbl;
    c->IControlProtected_iface.lpVtbl = &ctrl_prot_vtbl;
    c->font_size = 14.0;
    c->font_weight.Weight = 400;
    c->is_enabled = TRUE;
    c->is_tab_stop = TRUE;
    c->is_text_scale_factor_enabled = TRUE;
    c->use_system_focus_visuals = TRUE;
    c->horizontal_content_alignment = HorizontalAlignment_Center;
    c->vertical_content_alignment = VerticalAlignment_Center;
    xaml_event_list_init( &c->ev_is_enabled_changed );
    xaml_event_list_init( &c->ev_focus_engaged );
    xaml_event_list_init( &c->ev_focus_disengaged );
    xaml_event_list_init( &c->ev_character_received );
}

struct ctrl_factory
{
    IActivationFactory IActivationFactory_iface;
    IControlFactory IControlFactory_iface;
    IControlStatics IControlStatics_iface;
    IControlStatics2 IControlStatics2_iface;
    IControlStatics3 IControlStatics3_iface;
    IControlStatics4 IControlStatics4_iface;
    IControlStatics5 IControlStatics5_iface;
    IControlStatics7 IControlStatics7_iface;
};
static inline struct ctrl_factory *ctrlf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ctrl_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ctrlf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ctrl_factory *f = ctrlf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlFactory ))  { *o = &f->IControlFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlStatics ))  { *o = &f->IControlStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlStatics2 )) { *o = &f->IControlStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlStatics3 )) { *o = &f->IControlStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlStatics4 )) { *o = &f->IControlStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlStatics5 )) { *o = &f->IControlStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IControlStatics7 )) { *o = &f->IControlStatics7_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl ctrlf_vtbl =
{ ctrlf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };

DEFINE_IINSPECTABLE( ctrlf_cf, IControlFactory, struct ctrl_factory, IActivationFactory_iface )
static HRESULT WINAPI ctrlf_CreateInstance( IControlFactory *i, IInspectable *outer, IInspectable **inner, IControl **out )
{
    struct xaml_control *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    xaml_control_init( c, XAML_CLASS_CONTROL, RuntimeClass_Windows_UI_Xaml_Controls_Control, &xaml_control_hooks, outer );
    if (inner) { *inner = &c->fe.ui.obj.inner_inspectable; *out = &c->IControl_iface; IInspectable_AddRef( c->fe.ui.obj.outer ); }
    else *out = &c->IControl_iface;
    return S_OK;
}
static const IControlFactoryVtbl ctrlf_cf_vtbl =
{ ctrlf_cf_QueryInterface, ctrlf_cf_AddRef, ctrlf_cf_Release, ctrlf_cf_GetIids, ctrlf_cf_GetRuntimeClassName, ctrlf_cf_GetTrustLevel, ctrlf_CreateInstance };

DEFINE_IINSPECTABLE( ctrlf_st, IControlStatics, struct ctrl_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, FontSize, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, FontFamily, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, FontWeight, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, FontStyle, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, FontStretch, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, CharacterSpacing, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, Foreground, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, IsTabStop, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, IsEnabled, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, TabIndex, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, TabNavigation, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, Template, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, Padding, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, HorizontalContentAlignment, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, VerticalContentAlignment, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, Background, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, BorderThickness, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, BorderBrush, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, DefaultStyleKey, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st, IControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_Control, FocusState, FALSE )
static const IControlStaticsVtbl ctrlf_st_vtbl =
{
    ctrlf_st_QueryInterface, ctrlf_st_AddRef, ctrlf_st_Release, ctrlf_st_GetIids, ctrlf_st_GetRuntimeClassName, ctrlf_st_GetTrustLevel,
    ctrlf_st_get_FontSizeProperty, ctrlf_st_get_FontFamilyProperty, ctrlf_st_get_FontWeightProperty,
    ctrlf_st_get_FontStyleProperty, ctrlf_st_get_FontStretchProperty, ctrlf_st_get_CharacterSpacingProperty,
    ctrlf_st_get_ForegroundProperty, ctrlf_st_get_IsTabStopProperty, ctrlf_st_get_IsEnabledProperty,
    ctrlf_st_get_TabIndexProperty, ctrlf_st_get_TabNavigationProperty, ctrlf_st_get_TemplateProperty,
    ctrlf_st_get_PaddingProperty, ctrlf_st_get_HorizontalContentAlignmentProperty, ctrlf_st_get_VerticalContentAlignmentProperty,
    ctrlf_st_get_BackgroundProperty, ctrlf_st_get_BorderThicknessProperty, ctrlf_st_get_BorderBrushProperty,
    ctrlf_st_get_DefaultStyleKeyProperty, ctrlf_st_get_FocusStateProperty,
};

DEFINE_IINSPECTABLE( ctrlf_st2, IControlStatics2, struct ctrl_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ctrlf_st2, IControlStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Control, IsTextScaleFactorEnabled, FALSE )
static const IControlStatics2Vtbl ctrlf_st2_vtbl =
{ ctrlf_st2_QueryInterface, ctrlf_st2_AddRef, ctrlf_st2_Release, ctrlf_st2_GetIids, ctrlf_st2_GetRuntimeClassName, ctrlf_st2_GetTrustLevel, ctrlf_st2_get_IsTextScaleFactorEnabledProperty };

DEFINE_IINSPECTABLE( ctrlf_st3, IControlStatics3, struct ctrl_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ctrlf_st3, IControlStatics3, RuntimeClass_Windows_UI_Xaml_Controls_Control, UseSystemFocusVisuals, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st3, IControlStatics3, RuntimeClass_Windows_UI_Xaml_Controls_Control, IsTemplateFocusTarget, TRUE )
static HRESULT WINAPI ctrlf_st3_GetIsTemplateFocusTarget( IControlStatics3 *i, IFrameworkElement *el, boolean *v )
{ return xaml_ctrl_get_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Control, L"IsTemplateFocusTarget", FALSE, v ); }
static HRESULT WINAPI ctrlf_st3_SetIsTemplateFocusTarget( IControlStatics3 *i, IFrameworkElement *el, boolean v )
{ return xaml_ctrl_set_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Control, L"IsTemplateFocusTarget", v ); }
static const IControlStatics3Vtbl ctrlf_st3_vtbl =
{ ctrlf_st3_QueryInterface, ctrlf_st3_AddRef, ctrlf_st3_Release, ctrlf_st3_GetIids, ctrlf_st3_GetRuntimeClassName, ctrlf_st3_GetTrustLevel, ctrlf_st3_get_UseSystemFocusVisualsProperty, ctrlf_st3_get_IsTemplateFocusTargetProperty, ctrlf_st3_GetIsTemplateFocusTarget, ctrlf_st3_SetIsTemplateFocusTarget };

DEFINE_IINSPECTABLE( ctrlf_st4, IControlStatics4, struct ctrl_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, IsFocusEngagementEnabled, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, IsFocusEngaged, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, RequiresPointer, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, XYFocusLeft, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, XYFocusRight, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, XYFocusUp, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, XYFocusDown, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st4, IControlStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Control, ElementSoundMode, FALSE )
static const IControlStatics4Vtbl ctrlf_st4_vtbl =
{
    ctrlf_st4_QueryInterface, ctrlf_st4_AddRef, ctrlf_st4_Release, ctrlf_st4_GetIids, ctrlf_st4_GetRuntimeClassName, ctrlf_st4_GetTrustLevel,
    ctrlf_st4_get_IsFocusEngagementEnabledProperty, ctrlf_st4_get_IsFocusEngagedProperty,
    ctrlf_st4_get_RequiresPointerProperty, ctrlf_st4_get_XYFocusLeftProperty, ctrlf_st4_get_XYFocusRightProperty,
    ctrlf_st4_get_XYFocusUpProperty, ctrlf_st4_get_XYFocusDownProperty, ctrlf_st4_get_ElementSoundModeProperty,
};

DEFINE_IINSPECTABLE( ctrlf_st5, IControlStatics5, struct ctrl_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ctrlf_st5, IControlStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Control, DefaultStyleResourceUri, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st5, IControlStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Control, IsTemplateKeyTipTarget, TRUE )
static HRESULT WINAPI ctrlf_st5_GetIsTemplateKeyTipTarget( IControlStatics5 *i, IDependencyObject *el, boolean *v )
{ return xaml_ctrl_get_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Control, L"IsTemplateKeyTipTarget", FALSE, v ); }
static HRESULT WINAPI ctrlf_st5_SetIsTemplateKeyTipTarget( IControlStatics5 *i, IDependencyObject *el, boolean v )
{ return xaml_ctrl_set_attached_bool( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Control, L"IsTemplateKeyTipTarget", v ); }
static const IControlStatics5Vtbl ctrlf_st5_vtbl =
{ ctrlf_st5_QueryInterface, ctrlf_st5_AddRef, ctrlf_st5_Release, ctrlf_st5_GetIids, ctrlf_st5_GetRuntimeClassName, ctrlf_st5_GetTrustLevel, ctrlf_st5_get_DefaultStyleResourceUriProperty, ctrlf_st5_get_IsTemplateKeyTipTargetProperty, ctrlf_st5_GetIsTemplateKeyTipTarget, ctrlf_st5_SetIsTemplateKeyTipTarget };

DEFINE_IINSPECTABLE( ctrlf_st7, IControlStatics7, struct ctrl_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ctrlf_st7, IControlStatics7, RuntimeClass_Windows_UI_Xaml_Controls_Control, BackgroundSizing, FALSE )
XAML_DEFINE_DP_GETTER( ctrlf_st7, IControlStatics7, RuntimeClass_Windows_UI_Xaml_Controls_Control, CornerRadius, FALSE )
static const IControlStatics7Vtbl ctrlf_st7_vtbl =
{ ctrlf_st7_QueryInterface, ctrlf_st7_AddRef, ctrlf_st7_Release, ctrlf_st7_GetIids, ctrlf_st7_GetRuntimeClassName, ctrlf_st7_GetTrustLevel, ctrlf_st7_get_BackgroundSizingProperty, ctrlf_st7_get_CornerRadiusProperty };

static struct ctrl_factory ctrlf_inst =
{ { &ctrlf_vtbl }, { &ctrlf_cf_vtbl }, { &ctrlf_st_vtbl }, { &ctrlf_st2_vtbl }, { &ctrlf_st3_vtbl }, { &ctrlf_st4_vtbl }, { &ctrlf_st5_vtbl }, { &ctrlf_st7_vtbl } };

/* ============================================================================
 * ContentControl (Composable)
 * ============================================================================ */
static void xaml_content_control_sync_content( struct xaml_content_control *cc )
{
    IInspectable *val = cc->content;

    if (cc->content_ui)
    {
        xaml_uielement_remove_child( &cc->ctrl.fe.ui, cc->content_ui );
        cc->content_ui = NULL;
    }
    if (cc->ctrl.template_root)
    {
        IContentPresenter *cp = find_content_presenter_walk( cc->ctrl.template_root );
        if (cp)
        {
            IContentPresenter_put_ContentTemplate( cp, cc->content_template );
            IContentPresenter_put_ContentTemplateSelector( cp, cc->content_template_selector );
            IContentPresenter_put_Content( cp, val );
            IContentPresenter_Release( cp );
        }
        else if (cc->ctrl.fe.ui.obj.class_id == XAML_CLASS_FRAME && val)
        {
            struct xaml_uielement *u = xaml_uielement_from_inspectable( val );
            if (u)
            {
                xaml_uielement_add_child( &cc->ctrl.fe.ui, u );
                cc->content_ui = u;
            }
        }
    }
    else if (val)
    {
        static int s_cc_tmpl_depth = 0;
        IDataTemplate *tmpl = NULL;
        BOOL release_tmpl = FALSE;
        BOOL is_plain_cc = (cc->ctrl.fe.ui.obj.outer == &cc->ctrl.fe.ui.obj.inner_inspectable &&
                            !cc->ctrl.template_obj);

        if (is_plain_cc && s_cc_tmpl_depth < 12)
        {
            if (cc->content_template)
            {
                tmpl = cc->content_template;
            }
            else if (cc->content_template_selector)
            {
                IDataTemplateSelector_SelectTemplate( cc->content_template_selector, val,
                        &cc->ctrl.fe.ui.obj.IDependencyObject_iface, &tmpl );
                if (!tmpl)
                {
                    IDataTemplateSelector2 *sel2 = NULL;
                    if (SUCCEEDED(IDataTemplateSelector_QueryInterface( cc->content_template_selector,
                            &IID_IDataTemplateSelector2, (void **)&sel2 )) && sel2)
                    {
                        IDataTemplateSelector2_SelectTemplateForItem( sel2, val, &tmpl );
                        IDataTemplateSelector2_Release( sel2 );
                    }
                }
                release_tmpl = (tmpl != NULL);
            }
        }

        if (tmpl)
        {
            IDependencyObject *root_do = NULL;
            s_cc_tmpl_depth++;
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
                    xaml_uielement_add_child( &cc->ctrl.fe.ui, u );
                    cc->content_ui = u;
                }
                IDependencyObject_Release( root_do );
            }
            s_cc_tmpl_depth--;
            if (release_tmpl) IDataTemplate_Release( tmpl );
        }
        else
        {
            struct xaml_uielement *u = xaml_uielement_from_inspectable( val );
            if (u)
            {
                xaml_uielement_add_child( &cc->ctrl.fe.ui, u );
                cc->content_ui = u;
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
                                    if (cc->ctrl.font_size > 0.0) ITextBlock_put_FontSize( tb, cc->ctrl.font_size );
                                    if (cc->ctrl.foreground) ITextBlock_put_Foreground( tb, cc->ctrl.foreground );
                                    tbu = xaml_uielement_from_inspectable( tb_inst );
                                    if (tbu)
                                    {
                                        xaml_uielement_add_child( &cc->ctrl.fe.ui, tbu );
                                        cc->content_ui = tbu;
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
    xaml_uielement_invalidate_measure( &cc->ctrl.fe.ui );
}

void xaml_content_control_set_content( struct xaml_content_control *cc, IInspectable *val )
{
    IInspectable *old = cc->content;
    IContentControlOverrides *ov = NULL;
    if (old == val) return;
    if (old) IInspectable_AddRef( old );

    xaml_replace_iface( (void **)&cc->content, val );
    xaml_content_control_sync_content( cc );

    if (SUCCEEDED(xaml_object_qi_outer( &cc->ctrl.fe.ui.obj, &IID_IContentControlOverrides, (void **)&ov )))
    {
        IContentControlOverrides_OnContentChanged( ov, old, val );
        IContentControlOverrides_Release( ov );
    }
    if (old) IInspectable_Release( old );
}

DEFINE_XAML_IINSPECTABLE( cc, IContentControl, struct xaml_content_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI cc_get_Content( IContentControl *i, IInspectable **v )
{ return xaml_return_iface( impl_from_IContentControl( i )->content, (void **)v ); }
static HRESULT WINAPI cc_put_Content( IContentControl *i, IInspectable *v )
{ xaml_content_control_set_content( impl_from_IContentControl( i ), v ); return S_OK; }
static HRESULT WINAPI cc_get_ContentTemplate( IContentControl *i, IDataTemplate **v )
{ return xaml_return_iface( impl_from_IContentControl( i )->content_template, (void **)v ); }
static HRESULT WINAPI cc_put_ContentTemplate( IContentControl *i, IDataTemplate *v )
{
    struct xaml_content_control *c = impl_from_IContentControl( i );
    IDataTemplate *old = c->content_template;
    IContentControlOverrides *ov = NULL;
    if (old == v) return S_OK;
    if (old) IDataTemplate_AddRef( old );
    xaml_replace_iface( (void **)&c->content_template, v );
    xaml_content_control_sync_content( c );
    if (SUCCEEDED(xaml_object_qi_outer( &c->ctrl.fe.ui.obj, &IID_IContentControlOverrides, (void **)&ov )))
    {
        IContentControlOverrides_OnContentTemplateChanged( ov, old, v );
        IContentControlOverrides_Release( ov );
    }
    if (old) IDataTemplate_Release( old );
    return S_OK;
}
static HRESULT WINAPI cc_get_ContentTemplateSelector( IContentControl *i, IDataTemplateSelector **v )
{ return xaml_return_iface( impl_from_IContentControl( i )->content_template_selector, (void **)v ); }
static HRESULT WINAPI cc_put_ContentTemplateSelector( IContentControl *i, IDataTemplateSelector *v )
{
    struct xaml_content_control *c = impl_from_IContentControl( i );
    IDataTemplateSelector *old = c->content_template_selector;
    IContentControlOverrides *ov = NULL;
    if (old == v) return S_OK;
    if (old) IDataTemplateSelector_AddRef( old );
    xaml_replace_iface( (void **)&c->content_template_selector, v );
    xaml_content_control_sync_content( c );
    if (SUCCEEDED(xaml_object_qi_outer( &c->ctrl.fe.ui.obj, &IID_IContentControlOverrides, (void **)&ov )))
    {
        IContentControlOverrides_OnContentTemplateSelectorChanged( ov, old, v );
        IContentControlOverrides_Release( ov );
    }
    if (old) IDataTemplateSelector_Release( old );
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( cc, IContentControl, struct xaml_content_control, ContentTransitions, content_transitions, IVector_Transition )
static const IContentControlVtbl cc_vtbl =
{
    cc_QueryInterface, cc_AddRef, cc_Release, cc_GetIids, cc_GetRuntimeClassName, cc_GetTrustLevel,
    cc_get_Content, cc_put_Content, cc_get_ContentTemplate, cc_put_ContentTemplate,
    cc_get_ContentTemplateSelector, cc_put_ContentTemplateSelector,
    cc_get_ContentTransitions, cc_put_ContentTransitions,
};

DEFINE_XAML_IINSPECTABLE( cc2, IContentControl2, struct xaml_content_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI cc2_get_ContentTemplateRoot( IContentControl2 *i, IUIElement **v )
{
    struct xaml_content_control *c = impl_from_IContentControl2( i );
    if (c->content_template_root) return xaml_return_iface( c->content_template_root, (void **)v );
    if (c->content_ui) return xaml_return_iface( &c->content_ui->IUIElement_iface, (void **)v );
    if (!v) return E_POINTER;
    *v = NULL;
    return S_OK;
}
static const IContentControl2Vtbl cc2_vtbl =
{ cc2_QueryInterface, cc2_AddRef, cc2_Release, cc2_GetIids, cc2_GetRuntimeClassName, cc2_GetTrustLevel, cc2_get_ContentTemplateRoot };

DEFINE_XAML_IINSPECTABLE( cc_ov, IContentControlOverrides, struct xaml_content_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI cc_ov_OnContentChanged( IContentControlOverrides *i, IInspectable *o, IInspectable *n ) { return S_OK; }
static HRESULT WINAPI cc_ov_OnContentTemplateChanged( IContentControlOverrides *i, IDataTemplate *o, IDataTemplate *n ) { return S_OK; }
static HRESULT WINAPI cc_ov_OnContentTemplateSelectorChanged( IContentControlOverrides *i, IDataTemplateSelector *o, IDataTemplateSelector *n ) { return S_OK; }
static const IContentControlOverridesVtbl cc_ov_vtbl =
{ cc_ov_QueryInterface, cc_ov_AddRef, cc_ov_Release, cc_ov_GetIids, cc_ov_GetRuntimeClassName, cc_ov_GetTrustLevel, cc_ov_OnContentChanged, cc_ov_OnContentTemplateChanged, cc_ov_OnContentTemplateSelectorChanged };

static HRESULT cc_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_content_control *c = CONTAINING_RECORD( o, struct xaml_content_control, ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IContentControl ))          { *out = &c->IContentControl_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentControl2 ))         { *out = &c->IContentControl2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentControlOverrides )) { *out = &c->IContentControlOverrides_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void cc_destroy( struct xaml_object *o )
{
    struct xaml_content_control *c = CONTAINING_RECORD( o, struct xaml_content_control, ctrl.fe.ui.obj );
    if (c->content) IInspectable_Release( c->content );
    if (c->content_template) IDataTemplate_Release( c->content_template );
    if (c->content_template_selector) IDataTemplateSelector_Release( c->content_template_selector );
    if (c->content_transitions) IVector_Transition_Release( c->content_transitions );
    if (c->content_template_root) IUIElement_Release( c->content_template_root );
}
static HRESULT cc_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_content_control *c = CONTAINING_RECORD( o, struct xaml_content_control, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Content" )) { xaml_content_control_set_content( c, val ); return S_OK; }
    if (!wcscmp( name, L"ContentTemplate" ))
    {
        IDataTemplate *dt = NULL;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDataTemplate, (void **)&dt )))
        {
            cc_put_ContentTemplate( &c->IContentControl_iface, dt );
            IDataTemplate_Release( dt );
            return S_OK;
        }
        if (!val) { cc_put_ContentTemplate( &c->IContentControl_iface, NULL ); return S_OK; }
    }
    if (!wcscmp( name, L"ContentTemplateSelector" ))
    {
        IDataTemplateSelector *sel = NULL;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDataTemplateSelector, (void **)&sel )))
        {
            cc_put_ContentTemplateSelector( &c->IContentControl_iface, sel );
            IDataTemplateSelector_Release( sel );
            return S_OK;
        }
        if (!val) { cc_put_ContentTemplateSelector( &c->IContentControl_iface, NULL ); return S_OK; }
    }
    return E_NOTIMPL;
}
static HRESULT cc_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_content_control *c = CONTAINING_RECORD( o, struct xaml_content_control, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Content" )) return xaml_return_iface( c->content, (void **)val );
    if (!wcscmp( name, L"ContentTemplate" )) return xaml_return_iface( c->content_template, (void **)val );
    if (!wcscmp( name, L"ContentTemplateSelector" )) return xaml_return_iface( c->content_template_selector, (void **)val );
    return E_NOTIMPL;
}
static HRESULT cc_add_child( struct xaml_object *o, IInspectable *child )
{
    xaml_content_control_set_content( CONTAINING_RECORD( o, struct xaml_content_control, ctrl.fe.ui.obj ), child );
    return S_OK;
}
const struct xaml_vtable_hooks xaml_content_control_hooks =
{ &xaml_control_hooks, cc_qi, cc_destroy, NULL, NULL, NULL, NULL, NULL, NULL, cc_set_prop, cc_get_prop, cc_add_child, NULL };

void xaml_content_control_init( struct xaml_content_control *cc, enum xaml_class_id class_id,
                                const WCHAR *runtime_class_name,
                                const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_control_init( &cc->ctrl, class_id, runtime_class_name,
                       hooks ? hooks : &xaml_content_control_hooks, outer );
    cc->IContentControl_iface.lpVtbl = &cc_vtbl;
    cc->IContentControl2_iface.lpVtbl = &cc2_vtbl;
    cc->IContentControlOverrides_iface.lpVtbl = &cc_ov_vtbl;
}

struct cc_factory { IActivationFactory IActivationFactory_iface; IContentControlFactory IContentControlFactory_iface; IContentControlStatics IContentControlStatics_iface; };
static inline struct cc_factory *ccf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ccf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct cc_factory *f = ccf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentControlFactory )) { *o = &f->IContentControlFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IContentControlStatics )) { *o = &f->IContentControlStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT cc_create( IInspectable *outer, IInspectable **inner, IContentControl **out )
{
    struct xaml_content_control *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    xaml_content_control_init( c, XAML_CLASS_CONTENT_CONTROL, RuntimeClass_Windows_UI_Xaml_Controls_ContentControl, &xaml_content_control_hooks, outer );
    if (inner) { *inner = &c->ctrl.fe.ui.obj.inner_inspectable; *out = &c->IContentControl_iface; IInspectable_AddRef( c->ctrl.fe.ui.obj.outer ); }
    else *out = &c->IContentControl_iface;
    return S_OK;
}
static HRESULT WINAPI ccf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return cc_create( NULL, NULL, (IContentControl **)o ); }
static const IActivationFactoryVtbl ccf_vtbl =
{ ccf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ccf_ActivateInstance };
DEFINE_IINSPECTABLE( ccf_cf, IContentControlFactory, struct cc_factory, IActivationFactory_iface )
static HRESULT WINAPI ccf_CreateInstance( IContentControlFactory *i, IInspectable *outer, IInspectable **inner, IContentControl **out ) { return cc_create( outer, inner, out ); }
static const IContentControlFactoryVtbl ccf_cf_vtbl =
{ ccf_cf_QueryInterface, ccf_cf_AddRef, ccf_cf_Release, ccf_cf_GetIids, ccf_cf_GetRuntimeClassName, ccf_cf_GetTrustLevel, ccf_CreateInstance };
DEFINE_IINSPECTABLE( ccf_st, IContentControlStatics, struct cc_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ccf_st, IContentControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentControl, Content, FALSE )
XAML_DEFINE_DP_GETTER( ccf_st, IContentControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentControl, ContentTemplate, FALSE )
XAML_DEFINE_DP_GETTER( ccf_st, IContentControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentControl, ContentTemplateSelector, FALSE )
XAML_DEFINE_DP_GETTER( ccf_st, IContentControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_ContentControl, ContentTransitions, FALSE )
static const IContentControlStaticsVtbl ccf_st_vtbl =
{ ccf_st_QueryInterface, ccf_st_AddRef, ccf_st_Release, ccf_st_GetIids, ccf_st_GetRuntimeClassName, ccf_st_GetTrustLevel, ccf_st_get_ContentProperty, ccf_st_get_ContentTemplateProperty, ccf_st_get_ContentTemplateSelectorProperty, ccf_st_get_ContentTransitionsProperty };
static struct cc_factory ccf_inst = { { &ccf_vtbl }, { &ccf_cf_vtbl }, { &ccf_st_vtbl } };

/* ============================================================================
 * UserControl (Composable)
 * ============================================================================ */
static void uc_set_content( struct xaml_user_control *uc, IUIElement *val )
{
    xaml_uielement_clear_children( &uc->ctrl.fe.ui );
    xaml_replace_iface( (void **)&uc->content, val );
    if (val)
    {
        struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)val );
        if (u) xaml_uielement_add_child( &uc->ctrl.fe.ui, u );
    }
    xaml_uielement_invalidate_measure( &uc->ctrl.fe.ui );
}

DEFINE_XAML_IINSPECTABLE( uc, IUserControl, struct xaml_user_control, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI uc_get_Content( IUserControl *i, IUIElement **v ) { return xaml_return_iface( impl_from_IUserControl( i )->content, (void **)v ); }
static HRESULT WINAPI uc_put_Content( IUserControl *i, IUIElement *v ) { uc_set_content( impl_from_IUserControl( i ), v ); return S_OK; }
static const IUserControlVtbl uc_vtbl =
{ uc_QueryInterface, uc_AddRef, uc_Release, uc_GetIids, uc_GetRuntimeClassName, uc_GetTrustLevel, uc_get_Content, uc_put_Content };

static HRESULT uc_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_user_control *u = CONTAINING_RECORD( o, struct xaml_user_control, ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IUserControl )) { *out = &u->IUserControl_iface; return S_OK; } return E_NOINTERFACE; }
static void uc_destroy( struct xaml_object *o )
{ struct xaml_user_control *u = CONTAINING_RECORD( o, struct xaml_user_control, ctrl.fe.ui.obj ); if (u->content) IUIElement_Release( u->content ); }
static HRESULT uc_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_user_control *u = CONTAINING_RECORD( o, struct xaml_user_control, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Content" ))
    {
        IUIElement *el = NULL;
        if (!val) { uc_set_content( u, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&el ))) { uc_set_content( u, el ); IUIElement_Release( el ); return S_OK; }
    }
    return E_NOTIMPL;
}
static HRESULT uc_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_user_control *u = CONTAINING_RECORD( o, struct xaml_user_control, ctrl.fe.ui.obj );
    IUIElement *el = NULL;
    if (child && SUCCEEDED(IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&el ))) { uc_set_content( u, el ); IUIElement_Release( el ); return S_OK; }
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_user_control_hooks =
{ &xaml_control_hooks, uc_qi, uc_destroy, NULL, NULL, NULL, NULL, NULL, NULL, uc_set_prop, NULL, uc_add_child, NULL };

void xaml_user_control_init( struct xaml_user_control *uc, enum xaml_class_id class_id,
                             const WCHAR *runtime_class_name,
                             const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_control_init( &uc->ctrl, class_id, runtime_class_name,
                       hooks ? hooks : &xaml_user_control_hooks, outer );
    uc->IUserControl_iface.lpVtbl = &uc_vtbl;
}

struct uc_factory { IActivationFactory IActivationFactory_iface; IUserControlFactory IUserControlFactory_iface; IUserControlStatics IUserControlStatics_iface; };
static inline struct uc_factory *ucf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct uc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ucf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct uc_factory *f = ucf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUserControlFactory )) { *o = &f->IUserControlFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IUserControlStatics )) { *o = &f->IUserControlStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT uc_create( IInspectable *outer, IInspectable **inner, IUserControl **out )
{
    struct xaml_user_control *u;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    u = calloc( 1, sizeof(*u) );
    if (!u) return E_OUTOFMEMORY;
    xaml_user_control_init( u, XAML_CLASS_USER_CONTROL, RuntimeClass_Windows_UI_Xaml_Controls_UserControl, &xaml_user_control_hooks, outer );
    if (inner) { *inner = &u->ctrl.fe.ui.obj.inner_inspectable; *out = &u->IUserControl_iface; IInspectable_AddRef( u->ctrl.fe.ui.obj.outer ); }
    else *out = &u->IUserControl_iface;
    return S_OK;
}
static HRESULT WINAPI ucf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return uc_create( NULL, NULL, (IUserControl **)o ); }
static const IActivationFactoryVtbl ucf_vtbl =
{ ucf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ucf_ActivateInstance };
DEFINE_IINSPECTABLE( ucf_cf, IUserControlFactory, struct uc_factory, IActivationFactory_iface )
static HRESULT WINAPI ucf_CreateInstance( IUserControlFactory *i, IInspectable *outer, IInspectable **inner, IUserControl **out ) { return uc_create( outer, inner, out ); }
static const IUserControlFactoryVtbl ucf_cf_vtbl =
{ ucf_cf_QueryInterface, ucf_cf_AddRef, ucf_cf_Release, ucf_cf_GetIids, ucf_cf_GetRuntimeClassName, ucf_cf_GetTrustLevel, ucf_CreateInstance };
DEFINE_IINSPECTABLE( ucf_st, IUserControlStatics, struct uc_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ucf_st, IUserControlStatics, RuntimeClass_Windows_UI_Xaml_Controls_UserControl, Content, FALSE )
static const IUserControlStaticsVtbl ucf_st_vtbl =
{ ucf_st_QueryInterface, ucf_st_AddRef, ucf_st_Release, ucf_st_GetIids, ucf_st_GetRuntimeClassName, ucf_st_GetTrustLevel, ucf_st_get_ContentProperty };
static struct uc_factory ucf_inst = { { &ucf_vtbl }, { &ucf_cf_vtbl }, { &ucf_st_vtbl } };

/* ============================================================================
 * Navigation Types: PageStackEntry, NavigationEventArgs, NavigatingCancelEventArgs,
 * NavigationFailedEventArgs, FrameNavigationOptions
 * ============================================================================ */
struct xaml_nav_args
{
    INavigationEventArgs INavigationEventArgs_iface;
    INavigationEventArgs2 INavigationEventArgs2_iface;
    LONG ref;
    IInspectable *content;
    IInspectable *parameter;
    TypeName source_page_type;
    NavigationMode mode;
    IUriRuntimeClass *uri;
    INavigationTransitionInfo *transition_info;
};
static inline struct xaml_nav_args *nargs_from( INavigationEventArgs *i ) { return CONTAINING_RECORD( i, struct xaml_nav_args, INavigationEventArgs_iface ); }
static HRESULT WINAPI nargs_QI( INavigationEventArgs *i, REFIID r, void **o )
{
    struct xaml_nav_args *a = nargs_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_INavigationEventArgs ))
    { *o = &a->INavigationEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_INavigationEventArgs2 )) { *o = &a->INavigationEventArgs2_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI nargs_AddRef( INavigationEventArgs *i ) { return InterlockedIncrement( &nargs_from( i )->ref ); }
static ULONG WINAPI nargs_Release( INavigationEventArgs *i )
{
    struct xaml_nav_args *a = nargs_from( i ); ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref)
    {
        if (a->content) IInspectable_Release( a->content );
        if (a->parameter) IInspectable_Release( a->parameter );
        if (a->source_page_type.Name) WindowsDeleteString( a->source_page_type.Name );
        if (a->uri) IUriRuntimeClass_Release( a->uri );
        if (a->transition_info) INavigationTransitionInfo_Release( a->transition_info );
        free( a );
    }
    return ref;
}
static HRESULT WINAPI nargs_GetIids( INavigationEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI nargs_GetRuntimeClassName( INavigationEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Navigation_NavigationEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Navigation_NavigationEventArgs ), n ); }
static HRESULT WINAPI nargs_GetTrustLevel( INavigationEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI nargs_get_Content( INavigationEventArgs *i, IInspectable **v ) { return xaml_return_iface( nargs_from( i )->content, (void **)v ); }
static HRESULT WINAPI nargs_get_Parameter( INavigationEventArgs *i, IInspectable **v ) { return xaml_return_iface( nargs_from( i )->parameter, (void **)v ); }
static HRESULT WINAPI nargs_get_SourcePageType( INavigationEventArgs *i, TypeName *v )
{ struct xaml_nav_args *a = nargs_from( i ); v->Kind = a->source_page_type.Kind; v->Name = NULL; if (a->source_page_type.Name) WindowsDuplicateString( a->source_page_type.Name, &v->Name ); return S_OK; }
static HRESULT WINAPI nargs_get_NavigationMode( INavigationEventArgs *i, NavigationMode *v ) { *v = nargs_from( i )->mode; return S_OK; }
static HRESULT WINAPI nargs_get_Uri( INavigationEventArgs *i, IUriRuntimeClass **v ) { return xaml_return_iface( nargs_from( i )->uri, (void **)v ); }
static HRESULT WINAPI nargs_put_Uri( INavigationEventArgs *i, IUriRuntimeClass *v ) { xaml_replace_iface( (void **)&nargs_from( i )->uri, v ); return S_OK; }
static const INavigationEventArgsVtbl nargs_vtbl =
{ nargs_QI, nargs_AddRef, nargs_Release, nargs_GetIids, nargs_GetRuntimeClassName, nargs_GetTrustLevel, nargs_get_Content, nargs_get_Parameter, nargs_get_SourcePageType, nargs_get_NavigationMode, nargs_get_Uri, nargs_put_Uri };
DEFINE_IINSPECTABLE( nargs2, INavigationEventArgs2, struct xaml_nav_args, INavigationEventArgs_iface )
static HRESULT WINAPI nargs2_get_NavigationTransitionInfo( INavigationEventArgs2 *i, INavigationTransitionInfo **v )
{ return xaml_return_iface( impl_from_INavigationEventArgs2( i )->transition_info, (void **)v ); }
static const INavigationEventArgs2Vtbl nargs2_vtbl =
{ nargs2_QueryInterface, nargs2_AddRef, nargs2_Release, nargs2_GetIids, nargs2_GetRuntimeClassName, nargs2_GetTrustLevel, nargs2_get_NavigationTransitionInfo };

static INavigationEventArgs *create_nav_event_args( IInspectable *content, IInspectable *param, TypeName page_type, NavigationMode mode, INavigationTransitionInfo *ti )
{
    struct xaml_nav_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->INavigationEventArgs_iface.lpVtbl = &nargs_vtbl;
    a->INavigationEventArgs2_iface.lpVtbl = &nargs2_vtbl;
    a->ref = 1;
    xaml_replace_iface( (void **)&a->content, content );
    xaml_replace_iface( (void **)&a->parameter, param );
    a->source_page_type.Kind = page_type.Kind;
    if (page_type.Name) WindowsDuplicateString( page_type.Name, &a->source_page_type.Name );
    a->mode = mode;
    xaml_replace_iface( (void **)&a->transition_info, ti );
    return &a->INavigationEventArgs_iface;
}

/* NavigatingCancelEventArgs */
struct xaml_nav_cancel_args
{
    INavigatingCancelEventArgs INavigatingCancelEventArgs_iface;
    INavigatingCancelEventArgs2 INavigatingCancelEventArgs2_iface;
    LONG ref;
    boolean cancel;
    NavigationMode mode;
    TypeName source_page_type;
    IInspectable *parameter;
    INavigationTransitionInfo *transition_info;
};
static inline struct xaml_nav_cancel_args *ncargs_from( INavigatingCancelEventArgs *i ) { return CONTAINING_RECORD( i, struct xaml_nav_cancel_args, INavigatingCancelEventArgs_iface ); }
static HRESULT WINAPI ncargs_QI( INavigatingCancelEventArgs *i, REFIID r, void **o )
{
    struct xaml_nav_cancel_args *a = ncargs_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_INavigatingCancelEventArgs ))
    { *o = &a->INavigatingCancelEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_INavigatingCancelEventArgs2 )) { *o = &a->INavigatingCancelEventArgs2_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ncargs_AddRef( INavigatingCancelEventArgs *i ) { return InterlockedIncrement( &ncargs_from( i )->ref ); }
static ULONG WINAPI ncargs_Release( INavigatingCancelEventArgs *i )
{
    struct xaml_nav_cancel_args *a = ncargs_from( i ); ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref)
    {
        if (a->source_page_type.Name) WindowsDeleteString( a->source_page_type.Name );
        if (a->parameter) IInspectable_Release( a->parameter );
        if (a->transition_info) INavigationTransitionInfo_Release( a->transition_info );
        free( a );
    }
    return ref;
}
static HRESULT WINAPI ncargs_GetIids( INavigatingCancelEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ncargs_GetRuntimeClassName( INavigatingCancelEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Navigation_NavigatingCancelEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Navigation_NavigatingCancelEventArgs ), n ); }
static HRESULT WINAPI ncargs_GetTrustLevel( INavigatingCancelEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ncargs_get_Cancel( INavigatingCancelEventArgs *i, boolean *v ) { *v = ncargs_from( i )->cancel; return S_OK; }
static HRESULT WINAPI ncargs_put_Cancel( INavigatingCancelEventArgs *i, boolean v ) { ncargs_from( i )->cancel = v; return S_OK; }
static HRESULT WINAPI ncargs_get_NavigationMode( INavigatingCancelEventArgs *i, NavigationMode *v ) { *v = ncargs_from( i )->mode; return S_OK; }
static HRESULT WINAPI ncargs_get_SourcePageType( INavigatingCancelEventArgs *i, TypeName *v )
{ struct xaml_nav_cancel_args *a = ncargs_from( i ); v->Kind = a->source_page_type.Kind; v->Name = NULL; if (a->source_page_type.Name) WindowsDuplicateString( a->source_page_type.Name, &v->Name ); return S_OK; }
static const INavigatingCancelEventArgsVtbl ncargs_vtbl =
{ ncargs_QI, ncargs_AddRef, ncargs_Release, ncargs_GetIids, ncargs_GetRuntimeClassName, ncargs_GetTrustLevel, ncargs_get_Cancel, ncargs_put_Cancel, ncargs_get_NavigationMode, ncargs_get_SourcePageType };
DEFINE_IINSPECTABLE( ncargs2, INavigatingCancelEventArgs2, struct xaml_nav_cancel_args, INavigatingCancelEventArgs_iface )
static HRESULT WINAPI ncargs2_get_Parameter( INavigatingCancelEventArgs2 *i, IInspectable **v ) { return xaml_return_iface( impl_from_INavigatingCancelEventArgs2( i )->parameter, (void **)v ); }
static HRESULT WINAPI ncargs2_get_NavigationTransitionInfo( INavigatingCancelEventArgs2 *i, INavigationTransitionInfo **v ) { return xaml_return_iface( impl_from_INavigatingCancelEventArgs2( i )->transition_info, (void **)v ); }
static const INavigatingCancelEventArgs2Vtbl ncargs2_vtbl =
{ ncargs2_QueryInterface, ncargs2_AddRef, ncargs2_Release, ncargs2_GetIids, ncargs2_GetRuntimeClassName, ncargs2_GetTrustLevel, ncargs2_get_Parameter, ncargs2_get_NavigationTransitionInfo };

static INavigatingCancelEventArgs *create_nav_cancel_args( TypeName page_type, NavigationMode mode, IInspectable *param, INavigationTransitionInfo *ti )
{
    struct xaml_nav_cancel_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->INavigatingCancelEventArgs_iface.lpVtbl = &ncargs_vtbl;
    a->INavigatingCancelEventArgs2_iface.lpVtbl = &ncargs2_vtbl;
    a->ref = 1;
    a->mode = mode;
    a->source_page_type.Kind = page_type.Kind;
    if (page_type.Name) WindowsDuplicateString( page_type.Name, &a->source_page_type.Name );
    xaml_replace_iface( (void **)&a->parameter, param );
    xaml_replace_iface( (void **)&a->transition_info, ti );
    return &a->INavigatingCancelEventArgs_iface;
}

/* PageStackEntry */
struct xaml_page_stack_entry
{
    struct xaml_object obj;
    IPageStackEntry IPageStackEntry_iface;
    TypeName source_page_type;
    IInspectable *parameter;
    INavigationTransitionInfo *transition_info;
};
DEFINE_XAML_IINSPECTABLE( pse, IPageStackEntry, struct xaml_page_stack_entry, &impl->obj )
static HRESULT WINAPI pse_get_SourcePageType( IPageStackEntry *i, TypeName *v )
{ struct xaml_page_stack_entry *e = impl_from_IPageStackEntry( i ); v->Kind = e->source_page_type.Kind; v->Name = NULL; if (e->source_page_type.Name) WindowsDuplicateString( e->source_page_type.Name, &v->Name ); return S_OK; }
static HRESULT WINAPI pse_get_Parameter( IPageStackEntry *i, IInspectable **v ) { return xaml_return_iface( impl_from_IPageStackEntry( i )->parameter, (void **)v ); }
static HRESULT WINAPI pse_get_NavigationTransitionInfo( IPageStackEntry *i, INavigationTransitionInfo **v ) { return xaml_return_iface( impl_from_IPageStackEntry( i )->transition_info, (void **)v ); }
static const IPageStackEntryVtbl pse_vtbl =
{ pse_QueryInterface, pse_AddRef, pse_Release, pse_GetIids, pse_GetRuntimeClassName, pse_GetTrustLevel, pse_get_SourcePageType, pse_get_Parameter, pse_get_NavigationTransitionInfo };

static HRESULT pse_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_page_stack_entry *e = CONTAINING_RECORD( o, struct xaml_page_stack_entry, obj ); if (IsEqualGUID( r, &IID_IPageStackEntry )) { *out = &e->IPageStackEntry_iface; return S_OK; } return E_NOINTERFACE; }
static void pse_destroy( struct xaml_object *o )
{
    struct xaml_page_stack_entry *e = CONTAINING_RECORD( o, struct xaml_page_stack_entry, obj );
    if (e->source_page_type.Name) WindowsDeleteString( e->source_page_type.Name );
    if (e->parameter) IInspectable_Release( e->parameter );
    if (e->transition_info) INavigationTransitionInfo_Release( e->transition_info );
}
static const struct xaml_vtable_hooks pse_hooks = { &xaml_dependency_object_hooks, pse_qi, pse_destroy };

static HRESULT pse_create( TypeName page_type, IInspectable *param, INavigationTransitionInfo *ti, IPageStackEntry **out )
{
    struct xaml_page_stack_entry *e;
    if (!out) return E_POINTER;
    e = calloc( 1, sizeof(*e) );
    if (!e) return E_OUTOFMEMORY;
    xaml_object_init( &e->obj, XAML_CLASS_PAGE_STACK_ENTRY, RuntimeClass_Windows_UI_Xaml_Navigation_PageStackEntry, &pse_hooks, NULL );
    e->IPageStackEntry_iface.lpVtbl = &pse_vtbl;
    e->source_page_type.Kind = page_type.Kind;
    if (page_type.Name) WindowsDuplicateString( page_type.Name, &e->source_page_type.Name );
    xaml_replace_iface( (void **)&e->parameter, param );
    xaml_replace_iface( (void **)&e->transition_info, ti );
    *out = &e->IPageStackEntry_iface;
    return S_OK;
}

struct pse_factory { IActivationFactory IActivationFactory_iface; IPageStackEntryFactory IPageStackEntryFactory_iface; IPageStackEntryStatics IPageStackEntryStatics_iface; };
static inline struct pse_factory *psef_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pse_factory, IActivationFactory_iface ); }
static HRESULT WINAPI psef_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct pse_factory *f = psef_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPageStackEntryFactory )) { *o = &f->IPageStackEntryFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPageStackEntryStatics )) { *o = &f->IPageStackEntryStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl psef_vtbl =
{ psef_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( psef_cf, IPageStackEntryFactory, struct pse_factory, IActivationFactory_iface )
static HRESULT WINAPI psef_CreateInstance( IPageStackEntryFactory *i, TypeName pt, IInspectable *p, INavigationTransitionInfo *ti, IPageStackEntry **out )
{ return pse_create( pt, p, ti, out ); }
static const IPageStackEntryFactoryVtbl psef_cf_vtbl =
{ psef_cf_QueryInterface, psef_cf_AddRef, psef_cf_Release, psef_cf_GetIids, psef_cf_GetRuntimeClassName, psef_cf_GetTrustLevel, psef_CreateInstance };
DEFINE_IINSPECTABLE( psef_st, IPageStackEntryStatics, struct pse_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( psef_st, IPageStackEntryStatics, RuntimeClass_Windows_UI_Xaml_Navigation_PageStackEntry, SourcePageType, FALSE )
static const IPageStackEntryStaticsVtbl psef_st_vtbl =
{ psef_st_QueryInterface, psef_st_AddRef, psef_st_Release, psef_st_GetIids, psef_st_GetRuntimeClassName, psef_st_GetTrustLevel, psef_st_get_SourcePageTypeProperty };
static struct pse_factory psef_inst = { { &psef_vtbl }, { &psef_cf_vtbl }, { &psef_st_vtbl } };

/* FrameNavigationOptions */
struct xaml_frame_nav_opts
{
    IInspectable inner;
    IFrameNavigationOptions IFrameNavigationOptions_iface;
    IInspectable *outer;
    LONG ref;
    boolean is_stack_enabled;
    INavigationTransitionInfo *transition_info;
};
static inline struct xaml_frame_nav_opts *fno_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_frame_nav_opts, inner ); }
static HRESULT WINAPI fno_inner_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_frame_nav_opts *f = fno_from_inner( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &f->inner; InterlockedIncrement( &f->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameNavigationOptions )) { *o = &f->IFrameNavigationOptions_iface; IInspectable_AddRef( f->outer ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fno_inner_AddRef( IInspectable *i ) { return InterlockedIncrement( &fno_from_inner( i )->ref ); }
static ULONG WINAPI fno_inner_Release( IInspectable *i )
{
    struct xaml_frame_nav_opts *f = fno_from_inner( i ); ULONG ref = InterlockedDecrement( &f->ref );
    if (!ref) { if (f->transition_info) INavigationTransitionInfo_Release( f->transition_info ); free( f ); }
    return ref;
}
static HRESULT WINAPI fno_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fno_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Navigation_FrameNavigationOptions, wcslen( RuntimeClass_Windows_UI_Xaml_Navigation_FrameNavigationOptions ), n ); }
static HRESULT WINAPI fno_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl fno_inner_vtbl = { fno_inner_QI, fno_inner_AddRef, fno_inner_Release, fno_inner_GetIids, fno_inner_GetRuntimeClassName, fno_inner_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( fno, IFrameNavigationOptions, struct xaml_frame_nav_opts, impl )
XAML_DEFINE_VAL_PROP( fno, IFrameNavigationOptions, struct xaml_frame_nav_opts, IsNavigationStackEnabled, is_stack_enabled, boolean )
XAML_DEFINE_IFACE_PROP( fno, IFrameNavigationOptions, struct xaml_frame_nav_opts, TransitionInfoOverride, transition_info, INavigationTransitionInfo )
static const IFrameNavigationOptionsVtbl fno_vtbl =
{ fno_QueryInterface, fno_AddRef, fno_Release, fno_GetIids, fno_GetRuntimeClassName, fno_GetTrustLevel, fno_get_IsNavigationStackEnabled, fno_put_IsNavigationStackEnabled, fno_get_TransitionInfoOverride, fno_put_TransitionInfoOverride };

struct fno_factory { IActivationFactory IActivationFactory_iface; IFrameNavigationOptionsFactory IFrameNavigationOptionsFactory_iface; };
static inline struct fno_factory *fnof_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fno_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fnof_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct fno_factory *f = fnof_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameNavigationOptionsFactory )) { *o = &f->IFrameNavigationOptionsFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT fno_create( IInspectable *outer, IInspectable **inner, IFrameNavigationOptions **out )
{
    struct xaml_frame_nav_opts *f = calloc( 1, sizeof(*f) );
    if (!f) return E_OUTOFMEMORY;
    f->inner.lpVtbl = &fno_inner_vtbl;
    f->IFrameNavigationOptions_iface.lpVtbl = &fno_vtbl;
    f->outer = outer ? outer : &f->inner;
    f->ref = 1;
    f->is_stack_enabled = TRUE;
    if (inner) { *inner = &f->inner; *out = &f->IFrameNavigationOptions_iface; IInspectable_AddRef( f->outer ); }
    else *out = &f->IFrameNavigationOptions_iface;
    return S_OK;
}
static HRESULT WINAPI fnof_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return fno_create( NULL, NULL, (IFrameNavigationOptions **)o ); }
static const IActivationFactoryVtbl fnof_vtbl =
{ fnof_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, fnof_ActivateInstance };
DEFINE_IINSPECTABLE( fnof_cf, IFrameNavigationOptionsFactory, struct fno_factory, IActivationFactory_iface )
static HRESULT WINAPI fnof_CreateInstance( IFrameNavigationOptionsFactory *i, IInspectable *outer, IInspectable **inner, IFrameNavigationOptions **out ) { return fno_create( outer, inner, out ); }
static const IFrameNavigationOptionsFactoryVtbl fnof_cf_vtbl =
{ fnof_cf_QueryInterface, fnof_cf_AddRef, fnof_cf_Release, fnof_cf_GetIids, fnof_cf_GetRuntimeClassName, fnof_cf_GetTrustLevel, fnof_CreateInstance };
static struct fno_factory fnof_inst = { { &fnof_vtbl }, { &fnof_cf_vtbl } };

/* ============================================================================
 * Page (Composable, Inherits UserControl)
 * ============================================================================ */
struct xaml_page
{
    struct xaml_user_control uc;
    IPage IPage_iface;
    IPageOverrides IPageOverrides_iface;
    IFrame *frame; /* weak or AddRef'd; cleared on destroy */
    NavigationCacheMode cache_mode;
    IAppBar *top_app_bar;
    IAppBar *bottom_app_bar;
};

DEFINE_XAML_IINSPECTABLE( page, IPage, struct xaml_page, &impl->uc.ctrl.fe.ui.obj )
static HRESULT WINAPI page_get_Frame( IPage *i, IFrame **v ) { return xaml_return_iface( impl_from_IPage( i )->frame, (void **)v ); }
XAML_DEFINE_VAL_PROP( page, IPage, struct xaml_page, NavigationCacheMode, cache_mode, NavigationCacheMode )
XAML_DEFINE_IFACE_PROP( page, IPage, struct xaml_page, TopAppBar, top_app_bar, IAppBar )
XAML_DEFINE_IFACE_PROP( page, IPage, struct xaml_page, BottomAppBar, bottom_app_bar, IAppBar )
static const IPageVtbl page_vtbl =
{
    page_QueryInterface, page_AddRef, page_Release, page_GetIids, page_GetRuntimeClassName, page_GetTrustLevel,
    page_get_Frame, page_get_NavigationCacheMode, page_put_NavigationCacheMode,
    page_get_TopAppBar, page_put_TopAppBar, page_get_BottomAppBar, page_put_BottomAppBar,
};

DEFINE_XAML_IINSPECTABLE( page_ov, IPageOverrides, struct xaml_page, &impl->uc.ctrl.fe.ui.obj )
static HRESULT WINAPI page_ov_OnNavigatedFrom( IPageOverrides *i, INavigationEventArgs *e ) { return S_OK; }
static HRESULT WINAPI page_ov_OnNavigatedTo( IPageOverrides *i, INavigationEventArgs *e ) { return S_OK; }
static HRESULT WINAPI page_ov_OnNavigatingFrom( IPageOverrides *i, INavigatingCancelEventArgs *e ) { return S_OK; }
static const IPageOverridesVtbl page_ov_vtbl =
{ page_ov_QueryInterface, page_ov_AddRef, page_ov_Release, page_ov_GetIids, page_ov_GetRuntimeClassName, page_ov_GetTrustLevel, page_ov_OnNavigatedFrom, page_ov_OnNavigatedTo, page_ov_OnNavigatingFrom };

static HRESULT page_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_page *p = CONTAINING_RECORD( o, struct xaml_page, uc.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IPage ))          { *out = &p->IPage_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPageOverrides )) { *out = &p->IPageOverrides_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void page_destroy( struct xaml_object *o )
{
    struct xaml_page *p = CONTAINING_RECORD( o, struct xaml_page, uc.ctrl.fe.ui.obj );
    if (p->top_app_bar) IAppBar_Release( p->top_app_bar );
    if (p->bottom_app_bar) IAppBar_Release( p->bottom_app_bar );
}
static const struct xaml_vtable_hooks page_hooks = { &xaml_user_control_hooks, page_qi, page_destroy };

struct page_factory { IActivationFactory IActivationFactory_iface; IPageFactory IPageFactory_iface; IPageStatics IPageStatics_iface; };
static inline struct page_factory *pagef_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct page_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pagef_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct page_factory *f = pagef_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPageFactory )) { *o = &f->IPageFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPageStatics )) { *o = &f->IPageStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT page_create( IInspectable *outer, IInspectable **inner, IPage **out )
{
    struct xaml_page *p;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    xaml_user_control_init( &p->uc, XAML_CLASS_PAGE, RuntimeClass_Windows_UI_Xaml_Controls_Page, &page_hooks, outer );
    p->IPage_iface.lpVtbl = &page_vtbl;
    p->IPageOverrides_iface.lpVtbl = &page_ov_vtbl;
    if (inner) { *inner = &p->uc.ctrl.fe.ui.obj.inner_inspectable; *out = &p->IPage_iface; IInspectable_AddRef( p->uc.ctrl.fe.ui.obj.outer ); }
    else *out = &p->IPage_iface;
    return S_OK;
}
static HRESULT WINAPI pagef_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return page_create( NULL, NULL, (IPage **)o ); }
static const IActivationFactoryVtbl pagef_vtbl =
{ pagef_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pagef_ActivateInstance };
DEFINE_IINSPECTABLE( pagef_cf, IPageFactory, struct page_factory, IActivationFactory_iface )
static HRESULT WINAPI pagef_CreateInstance( IPageFactory *i, IInspectable *outer, IInspectable **inner, IPage **out ) { return page_create( outer, inner, out ); }
static const IPageFactoryVtbl pagef_cf_vtbl =
{ pagef_cf_QueryInterface, pagef_cf_AddRef, pagef_cf_Release, pagef_cf_GetIids, pagef_cf_GetRuntimeClassName, pagef_cf_GetTrustLevel, pagef_CreateInstance };
DEFINE_IINSPECTABLE( pagef_st, IPageStatics, struct page_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pagef_st, IPageStatics, RuntimeClass_Windows_UI_Xaml_Controls_Page, Frame, FALSE )
XAML_DEFINE_DP_GETTER( pagef_st, IPageStatics, RuntimeClass_Windows_UI_Xaml_Controls_Page, TopAppBar, FALSE )
XAML_DEFINE_DP_GETTER( pagef_st, IPageStatics, RuntimeClass_Windows_UI_Xaml_Controls_Page, BottomAppBar, FALSE )
static const IPageStaticsVtbl pagef_st_vtbl =
{ pagef_st_QueryInterface, pagef_st_AddRef, pagef_st_Release, pagef_st_GetIids, pagef_st_GetRuntimeClassName, pagef_st_GetTrustLevel, pagef_st_get_FrameProperty, pagef_st_get_TopAppBarProperty, pagef_st_get_BottomAppBarProperty };
static struct page_factory pagef_inst = { { &pagef_vtbl }, { &pagef_cf_vtbl }, { &pagef_st_vtbl } };

/* ============================================================================
 * Frame (Composable, Navigation Stack + BackStack/ForwardStack)
 * ============================================================================ */
struct pse_vec_iter
{
    IIterator_PageStackEntry iter_iface;
    LONG ref;
    IPageStackEntry **items;
    UINT32 count;
    UINT32 idx;
};
static inline struct pse_vec_iter *pse_it_from( IIterator_PageStackEntry *i ) { return CONTAINING_RECORD( i, struct pse_vec_iter, iter_iface ); }
static HRESULT WINAPI pse_it_QI( IIterator_PageStackEntry *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IIterator_PageStackEntry ))
    { *o = i; InterlockedIncrement( &pse_it_from( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI pse_it_AddRef( IIterator_PageStackEntry *i ) { return InterlockedIncrement( &pse_it_from( i )->ref ); }
static ULONG WINAPI pse_it_Release( IIterator_PageStackEntry *i )
{
    struct pse_vec_iter *it = pse_it_from( i ); ULONG ref = InterlockedDecrement( &it->ref );
    if (!ref) { UINT32 k; for (k = 0; k < it->count; k++) if (it->items[k]) IPageStackEntry_Release( it->items[k] ); free( it->items ); free( it ); }
    return ref;
}
static HRESULT WINAPI pse_it_GetIids( IIterator_PageStackEntry *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI pse_it_GetRuntimeClassName( IIterator_PageStackEntry *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI pse_it_GetTrustLevel( IIterator_PageStackEntry *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI pse_it_get_Current( IIterator_PageStackEntry *i, IPageStackEntry **v )
{ struct pse_vec_iter *it = pse_it_from( i ); if (it->idx >= it->count) { *v = NULL; return E_BOUNDS; } return xaml_return_iface( it->items[it->idx], (void **)v ); }
static HRESULT WINAPI pse_it_get_HasCurrent( IIterator_PageStackEntry *i, boolean *v ) { *v = (pse_it_from( i )->idx < pse_it_from( i )->count); return S_OK; }
static HRESULT WINAPI pse_it_MoveNext( IIterator_PageStackEntry *i, boolean *v )
{ struct pse_vec_iter *it = pse_it_from( i ); if (it->idx < it->count) it->idx++; *v = (it->idx < it->count); return S_OK; }
static HRESULT WINAPI pse_it_GetMany( IIterator_PageStackEntry *i, UINT32 cap, IPageStackEntry **items, UINT32 *a )
{
    struct pse_vec_iter *it = pse_it_from( i ); UINT32 n = 0;
    while (n < cap && it->idx < it->count) { items[n] = it->items[it->idx++]; if (items[n]) IPageStackEntry_AddRef( items[n] ); n++; }
    *a = n; return S_OK;
}
static const IIterator_PageStackEntryVtbl pse_it_vtbl =
{ pse_it_QI, pse_it_AddRef, pse_it_Release, pse_it_GetIids, pse_it_GetRuntimeClassName, pse_it_GetTrustLevel, pse_it_get_Current, pse_it_get_HasCurrent, pse_it_MoveNext, pse_it_GetMany };

struct pse_vec
{
    IVector_PageStackEntry vec_iface;
    IVectorView_PageStackEntry view_iface;
    IIterable_PageStackEntry iter_iface;
    LONG ref;
    IPageStackEntry **items;
    UINT32 count;
    UINT32 cap;
};
static inline struct pse_vec *psev_from( IVector_PageStackEntry *i ) { return CONTAINING_RECORD( i, struct pse_vec, vec_iface ); }
static HRESULT WINAPI psev_QI( IVector_PageStackEntry *i, REFIID r, void **o )
{
    struct pse_vec *v = psev_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IVector_PageStackEntry ))
    { *o = &v->vec_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IVectorView_PageStackEntry )) { *o = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_PageStackEntry )) { *o = &v->iter_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI psev_AddRef( IVector_PageStackEntry *i ) { return InterlockedIncrement( &psev_from( i )->ref ); }
static ULONG WINAPI psev_Release( IVector_PageStackEntry *i )
{
    struct pse_vec *v = psev_from( i ); ULONG ref = InterlockedDecrement( &v->ref );
    if (!ref) { UINT32 k; for (k = 0; k < v->count; k++) if (v->items[k]) IPageStackEntry_Release( v->items[k] ); free( v->items ); free( v ); }
    return ref;
}
static HRESULT WINAPI psev_GetIids( IVector_PageStackEntry *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI psev_GetRuntimeClassName( IVector_PageStackEntry *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI psev_GetTrustLevel( IVector_PageStackEntry *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI psev_GetAt( IVector_PageStackEntry *i, UINT32 idx, IPageStackEntry **val )
{ struct pse_vec *v = psev_from( i ); if (idx >= v->count) { *val = NULL; return E_BOUNDS; } return xaml_return_iface( v->items[idx], (void **)val ); }
static HRESULT WINAPI psev_get_Size( IVector_PageStackEntry *i, UINT32 *val ) { *val = psev_from( i )->count; return S_OK; }
static HRESULT WINAPI psev_GetView( IVector_PageStackEntry *i, IVectorView_PageStackEntry **val )
{ struct pse_vec *v = psev_from( i ); *val = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; }
static HRESULT WINAPI psev_IndexOf( IVector_PageStackEntry *i, IPageStackEntry *el, UINT32 *idx, BOOLEAN *f )
{ struct pse_vec *v = psev_from( i ); UINT32 k; *idx = 0; *f = FALSE; for (k = 0; k < v->count; k++) if (v->items[k] == el) { *idx = k; *f = TRUE; return S_OK; } return S_OK; }
static HRESULT WINAPI psev_SetAt( IVector_PageStackEntry *i, UINT32 idx, IPageStackEntry *el )
{ struct pse_vec *v = psev_from( i ); if (idx >= v->count) return E_BOUNDS; xaml_replace_iface( (void **)&v->items[idx], el ); return S_OK; }
static HRESULT WINAPI psev_InsertAt( IVector_PageStackEntry *i, UINT32 idx, IPageStackEntry *el )
{
    struct pse_vec *v = psev_from( i ); if (idx > v->count) return E_BOUNDS;
    if (v->count >= v->cap) { UINT32 nc = v->cap ? v->cap * 2 : 4; IPageStackEntry **a = realloc( v->items, nc * sizeof(*a) ); if (!a) return E_OUTOFMEMORY; v->items = a; v->cap = nc; }
    if (idx < v->count) memmove( &v->items[idx + 1], &v->items[idx], (v->count - idx) * sizeof(*v->items) );
    v->items[idx] = el; if (el) IPageStackEntry_AddRef( el ); v->count++; return S_OK;
}
static HRESULT WINAPI psev_RemoveAt( IVector_PageStackEntry *i, UINT32 idx )
{
    struct pse_vec *v = psev_from( i ); if (idx >= v->count) return E_BOUNDS;
    if (v->items[idx]) IPageStackEntry_Release( v->items[idx] );
    if (idx + 1 < v->count) memmove( &v->items[idx], &v->items[idx + 1], (v->count - idx - 1) * sizeof(*v->items) );
    v->count--; return S_OK;
}
static HRESULT WINAPI psev_Append( IVector_PageStackEntry *i, IPageStackEntry *el ) { return psev_InsertAt( i, psev_from( i )->count, el ); }
static HRESULT WINAPI psev_RemoveAtEnd( IVector_PageStackEntry *i ) { struct pse_vec *v = psev_from( i ); if (!v->count) return E_BOUNDS; return psev_RemoveAt( i, v->count - 1 ); }
static HRESULT WINAPI psev_Clear( IVector_PageStackEntry *i )
{ struct pse_vec *v = psev_from( i ); UINT32 k; for (k = 0; k < v->count; k++) if (v->items[k]) IPageStackEntry_Release( v->items[k] ); v->count = 0; return S_OK; }
static HRESULT WINAPI psev_GetMany( IVector_PageStackEntry *i, UINT32 s, UINT32 c, IPageStackEntry **items, UINT32 *a )
{ struct pse_vec *v = psev_from( i ); UINT32 n = 0; while (n < c && s + n < v->count) { items[n] = v->items[s + n]; if (items[n]) IPageStackEntry_AddRef( items[n] ); n++; } *a = n; return S_OK; }
static HRESULT WINAPI psev_ReplaceAll( IVector_PageStackEntry *i, UINT32 c, IPageStackEntry **items )
{ UINT32 k; psev_Clear( i ); for (k = 0; k < c; k++) psev_Append( i, items[k] ); return S_OK; }
static const IVector_PageStackEntryVtbl psev_vtbl =
{ psev_QI, psev_AddRef, psev_Release, psev_GetIids, psev_GetRuntimeClassName, psev_GetTrustLevel, psev_GetAt, psev_get_Size, psev_GetView, psev_IndexOf, psev_SetAt, psev_InsertAt, psev_RemoveAt, psev_Append, psev_RemoveAtEnd, psev_Clear, psev_GetMany, psev_ReplaceAll };
DEFINE_IINSPECTABLE_( psev_vv, IVectorView_PageStackEntry, struct pse_vec, psev_from_vv, view_iface, &impl->vec_iface )
static HRESULT WINAPI psev_vv_GetAt( IVectorView_PageStackEntry *i, UINT32 idx, IPageStackEntry **v ) { return psev_GetAt( &psev_from_vv( i )->vec_iface, idx, v ); }
static HRESULT WINAPI psev_vv_get_Size( IVectorView_PageStackEntry *i, UINT32 *v ) { return psev_get_Size( &psev_from_vv( i )->vec_iface, v ); }
static HRESULT WINAPI psev_vv_IndexOf( IVectorView_PageStackEntry *i, IPageStackEntry *el, UINT32 *idx, BOOLEAN *f ) { return psev_IndexOf( &psev_from_vv( i )->vec_iface, el, idx, f ); }
static HRESULT WINAPI psev_vv_GetMany( IVectorView_PageStackEntry *i, UINT32 s, UINT32 c, IPageStackEntry **items, UINT32 *a ) { return psev_GetMany( &psev_from_vv( i )->vec_iface, s, c, items, a ); }
static const IVectorView_PageStackEntryVtbl psev_vv_vtbl =
{ psev_vv_QueryInterface, psev_vv_AddRef, psev_vv_Release, psev_vv_GetIids, psev_vv_GetRuntimeClassName, psev_vv_GetTrustLevel, psev_vv_GetAt, psev_vv_get_Size, psev_vv_IndexOf, psev_vv_GetMany };
DEFINE_IINSPECTABLE_( psev_ib, IIterable_PageStackEntry, struct pse_vec, psev_from_ib, iter_iface, &impl->vec_iface )
static HRESULT WINAPI psev_ib_First( IIterable_PageStackEntry *i, IIterator_PageStackEntry **v )
{
    struct pse_vec *vec = psev_from_ib( i ); struct pse_vec_iter *it = calloc( 1, sizeof(*it) ); UINT32 k;
    if (!it) return E_OUTOFMEMORY;
    it->iter_iface.lpVtbl = &pse_it_vtbl; it->ref = 1; it->count = vec->count;
    if (vec->count) { it->items = calloc( vec->count, sizeof(*it->items) ); for (k = 0; k < vec->count; k++) { it->items[k] = vec->items[k]; if (it->items[k]) IPageStackEntry_AddRef( it->items[k] ); } }
    *v = &it->iter_iface; return S_OK;
}
static const IIterable_PageStackEntryVtbl psev_ib_vtbl =
{ psev_ib_QueryInterface, psev_ib_AddRef, psev_ib_Release, psev_ib_GetIids, psev_ib_GetRuntimeClassName, psev_ib_GetTrustLevel, psev_ib_First };

static IVector_PageStackEntry *pse_vec_create( void )
{
    struct pse_vec *v = calloc( 1, sizeof(*v) );
    if (!v) return NULL;
    v->vec_iface.lpVtbl = &psev_vtbl;
    v->view_iface.lpVtbl = &psev_vv_vtbl;
    v->iter_iface.lpVtbl = &psev_ib_vtbl;
    v->ref = 1;
    return &v->vec_iface;
}

struct xaml_frame
{
    struct xaml_content_control cc;
    IFrame IFrame_iface;
    IFrame2 IFrame2_iface;
    IFrame3 IFrame3_iface;
    IFrame4 IFrame4_iface;
    IFrame5 IFrame5_iface;

    INT32 cache_size;
    TypeName current_page_type;
    TypeName source_page_type;
    IInspectable *current_param;
    INavigationTransitionInfo *current_transition;
    IVector_PageStackEntry *back_stack;
    IVector_PageStackEntry *forward_stack;
    boolean is_nav_stack_enabled;
    struct xaml_event_list ev_navigated;
    struct xaml_event_list ev_navigating;
    struct xaml_event_list ev_nav_failed;
    struct xaml_event_list ev_nav_stopped;
};

static HRESULT frame_activate_page( TypeName page_type, IInspectable **out_page )
{
    IXamlMetadataProvider *mp = xaml_get_global_metadata_provider();
    struct xaml_application *app = xaml_get_current_application();
    IXamlType *xt = NULL;
    const WCHAR *name_buf = WindowsGetStringRawBuffer( page_type.Name, NULL );
    HRESULT hr;

    *out_page = NULL;
    if (!mp && app && app->metadata_provider) mp = app->metadata_provider;
    if (!mp && app)
    {
        if (SUCCEEDED(IInspectable_QueryInterface( app->obj.outer, &IID_IXamlMetadataProvider, (void **)&mp )))
        {
            hr = IXamlMetadataProvider_GetXamlType( mp, page_type, &xt );
            IXamlMetadataProvider_Release( mp );
            if (SUCCEEDED(hr) && xt)
            {
                hr = IXamlType_ActivateInstance( xt, out_page );
                IXamlType_Release( xt );
                if (SUCCEEDED(hr) && *out_page) return S_OK;
            }
        }
    }
    else if (mp)
    {
        if (SUCCEEDED(IXamlMetadataProvider_GetXamlType( mp, page_type, &xt )) && xt)
        {
            hr = IXamlType_ActivateInstance( xt, out_page );
            IXamlType_Release( xt );
            if (SUCCEEDED(hr) && *out_page) return S_OK;
        }
    }

    if (name_buf && *name_buf)
        return xaml_activate_type_by_name( name_buf, out_page );
    return E_FAIL;
}

static HRESULT frame_do_navigate( struct xaml_frame *f, TypeName page_type, IInspectable *param,
                                  INavigationTransitionInfo *ti, NavigationMode mode,
                                  boolean record_stack, boolean *result )
{
    INavigatingCancelEventArgs *cancel_args;
    INavigationEventArgs *nav_args;
    IInspectable *old_content = f->cc.content;
    IInspectable *new_page = NULL;
    boolean cancelled = FALSE;
    HRESULT hr;

    if (result) *result = FALSE;
    if (!page_type.Name) return E_INVALIDARG;
    TRACE( "frame_do_navigate(frame=%p name=%s -> page=%s)\n", f, debugstr_hstring( f->cc.ctrl.fe.name ), debugstr_hstring( page_type.Name ) );

    cancel_args = create_nav_cancel_args( page_type, mode, param, ti );
    if (cancel_args)
    {
        if (old_content)
        {
            IPageOverrides *ov = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( old_content, &IID_IPageOverrides, (void **)&ov )))
            {
                IPageOverrides_OnNavigatingFrom( ov, cancel_args );
                IPageOverrides_Release( ov );
            }
        }
        xaml_ctrl_fire_event_handler( &f->ev_navigating, f->cc.ctrl.fe.ui.obj.outer, (IInspectable *)cancel_args );
        INavigatingCancelEventArgs_get_Cancel( cancel_args, &cancelled );
        INavigatingCancelEventArgs_Release( cancel_args );
        if (cancelled) return S_OK;
    }

    hr = frame_activate_page( page_type, &new_page );
    if (FAILED(hr) || !new_page)
    {
        WARN( "Failed to activate page %s (%#lx)\n", debugstr_hstring( page_type.Name ), hr );
        return S_OK;
    }

    /* Update navigation stacks */
    if (record_stack && f->is_nav_stack_enabled && f->current_page_type.Name)
    {
        IPageStackEntry *entry = NULL;
        if (SUCCEEDED(pse_create( f->current_page_type, f->current_param, f->current_transition, &entry )))
        {
            if (mode == NavigationMode_New)
            {
                IVector_PageStackEntry_Append( f->back_stack, entry );
                IVector_PageStackEntry_Clear( f->forward_stack );
            }
            else if (mode == NavigationMode_Back)
            {
                IVector_PageStackEntry_Append( f->forward_stack, entry );
            }
            else if (mode == NavigationMode_Forward)
            {
                IVector_PageStackEntry_Append( f->back_stack, entry );
            }
            IPageStackEntry_Release( entry );
        }
    }

    /* Wire Page.Frame if target is a Page */
    {
        struct xaml_object *po = xaml_object_from_inspectable( new_page );
        if (po && po->class_id == XAML_CLASS_PAGE)
        {
            struct xaml_page *pg = CONTAINING_RECORD( po, struct xaml_page, uc.ctrl.fe.ui.obj );
            pg->frame = &f->IFrame_iface;
        }
    }

    if (old_content) IInspectable_AddRef( old_content );
    if (f->current_page_type.Name) WindowsDeleteString( f->current_page_type.Name );
    f->current_page_type.Kind = page_type.Kind;
    WindowsDuplicateString( page_type.Name, &f->current_page_type.Name );
    if (f->source_page_type.Name) WindowsDeleteString( f->source_page_type.Name );
    f->source_page_type.Kind = page_type.Kind;
    WindowsDuplicateString( page_type.Name, &f->source_page_type.Name );
    xaml_replace_iface( (void **)&f->current_param, param );
    xaml_replace_iface( (void **)&f->current_transition, ti );

    xaml_content_control_set_content( &f->cc, new_page );

    nav_args = create_nav_event_args( new_page, param, page_type, mode, ti );
    if (nav_args)
    {
        if (old_content)
        {
            IPageOverrides *ov = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( old_content, &IID_IPageOverrides, (void **)&ov )))
            {
                IPageOverrides_OnNavigatedFrom( ov, nav_args );
                IPageOverrides_Release( ov );
            }
        }
        {
            IPageOverrides *ov = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( new_page, &IID_IPageOverrides, (void **)&ov )))
            {
                IPageOverrides_OnNavigatedTo( ov, nav_args );
                IPageOverrides_Release( ov );
            }
        }
        xaml_ctrl_fire_event_handler( &f->ev_navigated, f->cc.ctrl.fe.ui.obj.outer, (IInspectable *)nav_args );
        INavigationEventArgs_Release( nav_args );
    }

    if (old_content) IInspectable_Release( old_content );
    IInspectable_Release( new_page );
    if (result) *result = TRUE;
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( frame, IFrame, struct xaml_frame, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( frame, IFrame, struct xaml_frame, CacheSize, cache_size, INT32 )
static HRESULT WINAPI frame_get_CanGoBack( IFrame *i, boolean *v )
{ UINT32 sz = 0; IVector_PageStackEntry_get_Size( impl_from_IFrame( i )->back_stack, &sz ); *v = (sz > 0); return S_OK; }
static HRESULT WINAPI frame_get_CanGoForward( IFrame *i, boolean *v )
{ UINT32 sz = 0; IVector_PageStackEntry_get_Size( impl_from_IFrame( i )->forward_stack, &sz ); *v = (sz > 0); return S_OK; }
static HRESULT WINAPI frame_get_CurrentSourcePageType( IFrame *i, TypeName *v )
{ struct xaml_frame *f = impl_from_IFrame( i ); v->Kind = f->current_page_type.Kind; v->Name = NULL; if (f->current_page_type.Name) WindowsDuplicateString( f->current_page_type.Name, &v->Name ); return S_OK; }
static HRESULT WINAPI frame_get_SourcePageType( IFrame *i, TypeName *v )
{ struct xaml_frame *f = impl_from_IFrame( i ); v->Kind = f->source_page_type.Kind; v->Name = NULL; if (f->source_page_type.Name) WindowsDuplicateString( f->source_page_type.Name, &v->Name ); return S_OK; }
static HRESULT WINAPI frame_put_SourcePageType( IFrame *i, TypeName v )
{ boolean ok = FALSE; return frame_do_navigate( impl_from_IFrame( i ), v, NULL, NULL, NavigationMode_New, TRUE, &ok ); }
static HRESULT WINAPI frame_get_BackStackDepth( IFrame *i, INT32 *v )
{ UINT32 sz = 0; IVector_PageStackEntry_get_Size( impl_from_IFrame( i )->back_stack, &sz ); *v = (INT32)sz; return S_OK; }
XAML_DEFINE_EVENT_PROP( frame, IFrame, struct xaml_frame, Navigated, ev_navigated, INavigatedEventHandler )
XAML_DEFINE_EVENT_PROP( frame, IFrame, struct xaml_frame, Navigating, ev_navigating, INavigatingCancelEventHandler )
XAML_DEFINE_EVENT_PROP( frame, IFrame, struct xaml_frame, NavigationFailed, ev_nav_failed, INavigationFailedEventHandler )
XAML_DEFINE_EVENT_PROP( frame, IFrame, struct xaml_frame, NavigationStopped, ev_nav_stopped, INavigationStoppedEventHandler )
static HRESULT WINAPI frame_GoBack( IFrame *i )
{
    struct xaml_frame *f = impl_from_IFrame( i );
    UINT32 sz = 0;
    IPageStackEntry *entry = NULL;
    TypeName pt = { NULL, TypeKind_Primitive };
    IInspectable *param = NULL;
    INavigationTransitionInfo *ti = NULL;
    boolean ok = FALSE;
    IVector_PageStackEntry_get_Size( f->back_stack, &sz );
    if (!sz) return S_OK;
    IVector_PageStackEntry_GetAt( f->back_stack, sz - 1, &entry );
    IVector_PageStackEntry_RemoveAtEnd( f->back_stack );
    if (entry)
    {
        IPageStackEntry_get_SourcePageType( entry, &pt );
        IPageStackEntry_get_Parameter( entry, &param );
        IPageStackEntry_get_NavigationTransitionInfo( entry, &ti );
        frame_do_navigate( f, pt, param, ti, NavigationMode_Back, TRUE, &ok );
        if (pt.Name) WindowsDeleteString( pt.Name );
        if (param) IInspectable_Release( param );
        if (ti) INavigationTransitionInfo_Release( ti );
        IPageStackEntry_Release( entry );
    }
    return S_OK;
}
static HRESULT WINAPI frame_GoForward( IFrame *i )
{
    struct xaml_frame *f = impl_from_IFrame( i );
    UINT32 sz = 0;
    IPageStackEntry *entry = NULL;
    TypeName pt = { NULL, TypeKind_Primitive };
    IInspectable *param = NULL;
    INavigationTransitionInfo *ti = NULL;
    boolean ok = FALSE;
    IVector_PageStackEntry_get_Size( f->forward_stack, &sz );
    if (!sz) return S_OK;
    IVector_PageStackEntry_GetAt( f->forward_stack, sz - 1, &entry );
    IVector_PageStackEntry_RemoveAtEnd( f->forward_stack );
    if (entry)
    {
        IPageStackEntry_get_SourcePageType( entry, &pt );
        IPageStackEntry_get_Parameter( entry, &param );
        IPageStackEntry_get_NavigationTransitionInfo( entry, &ti );
        frame_do_navigate( f, pt, param, ti, NavigationMode_Forward, TRUE, &ok );
        if (pt.Name) WindowsDeleteString( pt.Name );
        if (param) IInspectable_Release( param );
        if (ti) INavigationTransitionInfo_Release( ti );
        IPageStackEntry_Release( entry );
    }
    return S_OK;
}
static HRESULT WINAPI frame_Navigate( IFrame *i, TypeName page_type, IInspectable *param, boolean *retval )
{ return frame_do_navigate( impl_from_IFrame( i ), page_type, param, NULL, NavigationMode_New, TRUE, retval ); }
static HRESULT WINAPI frame_GetNavigationState( IFrame *i, HSTRING *v )
{ return WindowsCreateString( L"1,0", 3, v ); }
static HRESULT WINAPI frame_SetNavigationState( IFrame *i, HSTRING state ) { return S_OK; }
static const IFrameVtbl frame_vtbl =
{
    frame_QueryInterface, frame_AddRef, frame_Release, frame_GetIids, frame_GetRuntimeClassName, frame_GetTrustLevel,
    frame_get_CacheSize, frame_put_CacheSize, frame_get_CanGoBack, frame_get_CanGoForward,
    frame_get_CurrentSourcePageType, frame_get_SourcePageType, frame_put_SourcePageType, frame_get_BackStackDepth,
    frame_add_Navigated, frame_remove_Navigated, frame_add_Navigating, frame_remove_Navigating,
    frame_add_NavigationFailed, frame_remove_NavigationFailed, frame_add_NavigationStopped, frame_remove_NavigationStopped,
    frame_GoBack, frame_GoForward, frame_Navigate, frame_GetNavigationState, frame_SetNavigationState,
};

DEFINE_XAML_IINSPECTABLE( frame2, IFrame2, struct xaml_frame, &impl->cc.ctrl.fe.ui.obj )
static HRESULT WINAPI frame2_get_BackStack( IFrame2 *i, IVector_PageStackEntry **v )
{ return xaml_return_iface( impl_from_IFrame2( i )->back_stack, (void **)v ); }
static HRESULT WINAPI frame2_get_ForwardStack( IFrame2 *i, IVector_PageStackEntry **v )
{ return xaml_return_iface( impl_from_IFrame2( i )->forward_stack, (void **)v ); }
static HRESULT WINAPI frame2_Navigate( IFrame2 *i, TypeName page_type, IInspectable *param, INavigationTransitionInfo *ti, boolean *retval )
{ return frame_do_navigate( impl_from_IFrame2( i ), page_type, param, ti, NavigationMode_New, TRUE, retval ); }
static const IFrame2Vtbl frame2_vtbl =
{ frame2_QueryInterface, frame2_AddRef, frame2_Release, frame2_GetIids, frame2_GetRuntimeClassName, frame2_GetTrustLevel, frame2_get_BackStack, frame2_get_ForwardStack, frame2_Navigate };

DEFINE_XAML_IINSPECTABLE( frame3, IFrame3, struct xaml_frame, &impl->cc.ctrl.fe.ui.obj )
static HRESULT WINAPI frame3_GoBack( IFrame3 *i, INavigationTransitionInfo *ti ) { return frame_GoBack( &impl_from_IFrame3( i )->IFrame_iface ); }
static const IFrame3Vtbl frame3_vtbl =
{ frame3_QueryInterface, frame3_AddRef, frame3_Release, frame3_GetIids, frame3_GetRuntimeClassName, frame3_GetTrustLevel, frame3_GoBack };

DEFINE_XAML_IINSPECTABLE( frame4, IFrame4, struct xaml_frame, &impl->cc.ctrl.fe.ui.obj )
static HRESULT WINAPI frame4_SetNavigationStateWithNavigationControl( IFrame4 *i, HSTRING s, boolean suppress ) { return S_OK; }
static const IFrame4Vtbl frame4_vtbl =
{ frame4_QueryInterface, frame4_AddRef, frame4_Release, frame4_GetIids, frame4_GetRuntimeClassName, frame4_GetTrustLevel, frame4_SetNavigationStateWithNavigationControl };

DEFINE_XAML_IINSPECTABLE( frame5, IFrame5, struct xaml_frame, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( frame5, IFrame5, struct xaml_frame, IsNavigationStackEnabled, is_nav_stack_enabled, boolean )
static HRESULT WINAPI frame5_NavigateToType( IFrame5 *i, TypeName page_type, IInspectable *param, IFrameNavigationOptions *opts, boolean *retval )
{
    boolean stack = TRUE;
    INavigationTransitionInfo *ti = NULL;
    HRESULT hr;
    if (opts)
    {
        IFrameNavigationOptions_get_IsNavigationStackEnabled( opts, &stack );
        IFrameNavigationOptions_get_TransitionInfoOverride( opts, &ti );
    }
    hr = frame_do_navigate( impl_from_IFrame5( i ), page_type, param, ti, NavigationMode_New, stack, retval );
    if (ti) INavigationTransitionInfo_Release( ti );
    return hr;
}
static const IFrame5Vtbl frame5_vtbl =
{ frame5_QueryInterface, frame5_AddRef, frame5_Release, frame5_GetIids, frame5_GetRuntimeClassName, frame5_GetTrustLevel, frame5_get_IsNavigationStackEnabled, frame5_put_IsNavigationStackEnabled, frame5_NavigateToType };

static HRESULT frame_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_frame *f = CONTAINING_RECORD( o, struct xaml_frame, cc.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IFrame ))  { *out = &f->IFrame_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrame2 )) { *out = &f->IFrame2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrame3 )) { *out = &f->IFrame3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrame4 )) { *out = &f->IFrame4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrame5 )) { *out = &f->IFrame5_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void frame_destroy( struct xaml_object *o )
{
    struct xaml_frame *f = CONTAINING_RECORD( o, struct xaml_frame, cc.ctrl.fe.ui.obj );
    if (f->current_page_type.Name) WindowsDeleteString( f->current_page_type.Name );
    if (f->source_page_type.Name) WindowsDeleteString( f->source_page_type.Name );
    if (f->current_param) IInspectable_Release( f->current_param );
    if (f->current_transition) INavigationTransitionInfo_Release( f->current_transition );
    if (f->back_stack) IVector_PageStackEntry_Release( f->back_stack );
    if (f->forward_stack) IVector_PageStackEntry_Release( f->forward_stack );
    xaml_event_list_destroy( &f->ev_navigated );
    xaml_event_list_destroy( &f->ev_navigating );
    xaml_event_list_destroy( &f->ev_nav_failed );
    xaml_event_list_destroy( &f->ev_nav_stopped );
}
static const struct xaml_vtable_hooks frame_hooks = { &xaml_content_control_hooks, frame_qi, frame_destroy };

struct frame_factory
{
    IActivationFactory IActivationFactory_iface;
    IFrameFactory IFrameFactory_iface;
    IFrameStatics IFrameStatics_iface;
    IFrameStatics2 IFrameStatics2_iface;
    IFrameStatics5 IFrameStatics5_iface;
};
static inline struct frame_factory *framef_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct frame_factory, IActivationFactory_iface ); }
static HRESULT WINAPI framef_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct frame_factory *f = framef_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameFactory ))  { *o = &f->IFrameFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameStatics ))  { *o = &f->IFrameStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameStatics2 )) { *o = &f->IFrameStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameStatics5 )) { *o = &f->IFrameStatics5_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT frame_create( IInspectable *outer, IInspectable **inner, IFrame **out )
{
    struct xaml_frame *f;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    f = calloc( 1, sizeof(*f) );
    if (!f) return E_OUTOFMEMORY;
    xaml_content_control_init( &f->cc, XAML_CLASS_FRAME, RuntimeClass_Windows_UI_Xaml_Controls_Frame, &frame_hooks, outer );
    f->IFrame_iface.lpVtbl = &frame_vtbl;
    f->IFrame2_iface.lpVtbl = &frame2_vtbl;
    f->IFrame3_iface.lpVtbl = &frame3_vtbl;
    f->IFrame4_iface.lpVtbl = &frame4_vtbl;
    f->IFrame5_iface.lpVtbl = &frame5_vtbl;
    f->cache_size = 10;
    f->is_nav_stack_enabled = TRUE;
    f->back_stack = pse_vec_create();
    f->forward_stack = pse_vec_create();
    xaml_event_list_init( &f->ev_navigated );
    xaml_event_list_init( &f->ev_navigating );
    xaml_event_list_init( &f->ev_nav_failed );
    xaml_event_list_init( &f->ev_nav_stopped );
    if (inner) { *inner = &f->cc.ctrl.fe.ui.obj.inner_inspectable; *out = &f->IFrame_iface; IInspectable_AddRef( f->cc.ctrl.fe.ui.obj.outer ); }
    else *out = &f->IFrame_iface;
    return S_OK;
}
static HRESULT WINAPI framef_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return frame_create( NULL, NULL, (IFrame **)o ); }
static const IActivationFactoryVtbl framef_vtbl =
{ framef_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, framef_ActivateInstance };
DEFINE_IINSPECTABLE( framef_cf, IFrameFactory, struct frame_factory, IActivationFactory_iface )
static HRESULT WINAPI framef_CreateInstance( IFrameFactory *i, IInspectable *outer, IInspectable **inner, IFrame **out ) { return frame_create( outer, inner, out ); }
static const IFrameFactoryVtbl framef_cf_vtbl =
{ framef_cf_QueryInterface, framef_cf_AddRef, framef_cf_Release, framef_cf_GetIids, framef_cf_GetRuntimeClassName, framef_cf_GetTrustLevel, framef_CreateInstance };

DEFINE_IINSPECTABLE( framef_st, IFrameStatics, struct frame_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( framef_st, IFrameStatics, RuntimeClass_Windows_UI_Xaml_Controls_Frame, CacheSize, FALSE )
XAML_DEFINE_DP_GETTER( framef_st, IFrameStatics, RuntimeClass_Windows_UI_Xaml_Controls_Frame, CanGoBack, FALSE )
XAML_DEFINE_DP_GETTER( framef_st, IFrameStatics, RuntimeClass_Windows_UI_Xaml_Controls_Frame, CanGoForward, FALSE )
XAML_DEFINE_DP_GETTER( framef_st, IFrameStatics, RuntimeClass_Windows_UI_Xaml_Controls_Frame, CurrentSourcePageType, FALSE )
XAML_DEFINE_DP_GETTER( framef_st, IFrameStatics, RuntimeClass_Windows_UI_Xaml_Controls_Frame, SourcePageType, FALSE )
XAML_DEFINE_DP_GETTER( framef_st, IFrameStatics, RuntimeClass_Windows_UI_Xaml_Controls_Frame, BackStackDepth, FALSE )
static const IFrameStaticsVtbl framef_st_vtbl =
{ framef_st_QueryInterface, framef_st_AddRef, framef_st_Release, framef_st_GetIids, framef_st_GetRuntimeClassName, framef_st_GetTrustLevel, framef_st_get_CacheSizeProperty, framef_st_get_CanGoBackProperty, framef_st_get_CanGoForwardProperty, framef_st_get_CurrentSourcePageTypeProperty, framef_st_get_SourcePageTypeProperty, framef_st_get_BackStackDepthProperty };

DEFINE_IINSPECTABLE( framef_st2, IFrameStatics2, struct frame_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( framef_st2, IFrameStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Frame, BackStack, FALSE )
XAML_DEFINE_DP_GETTER( framef_st2, IFrameStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Frame, ForwardStack, FALSE )
static const IFrameStatics2Vtbl framef_st2_vtbl =
{ framef_st2_QueryInterface, framef_st2_AddRef, framef_st2_Release, framef_st2_GetIids, framef_st2_GetRuntimeClassName, framef_st2_GetTrustLevel, framef_st2_get_BackStackProperty, framef_st2_get_ForwardStackProperty };

DEFINE_IINSPECTABLE( framef_st5, IFrameStatics5, struct frame_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( framef_st5, IFrameStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Frame, IsNavigationStackEnabled, FALSE )
static const IFrameStatics5Vtbl framef_st5_vtbl =
{ framef_st5_QueryInterface, framef_st5_AddRef, framef_st5_Release, framef_st5_GetIids, framef_st5_GetRuntimeClassName, framef_st5_GetTrustLevel, framef_st5_get_IsNavigationStackEnabledProperty };

static struct frame_factory framef_inst = { { &framef_vtbl }, { &framef_cf_vtbl }, { &framef_st_vtbl }, { &framef_st2_vtbl }, { &framef_st5_vtbl } };

/* ============================================================================
 * SplitView, AppBar, CommandBar
 * ============================================================================ */
struct xaml_split_view_ts
{
    struct xaml_object obj;
    ISplitViewTemplateSettings ISplitViewTemplateSettings_iface;
    DOUBLE open_len;
    DOUBLE compact_len;
};

DEFINE_XAML_IINSPECTABLE( spv_ts, ISplitViewTemplateSettings, struct xaml_split_view_ts, &impl->obj )
static HRESULT WINAPI spv_ts_get_OpenPaneLength( ISplitViewTemplateSettings *i, DOUBLE *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_ISplitViewTemplateSettings( i )->open_len;
    return S_OK;
}
static HRESULT WINAPI spv_ts_get_NegativeOpenPaneLength( ISplitViewTemplateSettings *i, DOUBLE *v )
{
    if (!v) return E_POINTER;
    *v = -impl_from_ISplitViewTemplateSettings( i )->open_len;
    return S_OK;
}
static HRESULT WINAPI spv_ts_get_OpenPaneLengthMinusCompactLength( ISplitViewTemplateSettings *i, DOUBLE *v )
{
    struct xaml_split_view_ts *ts = impl_from_ISplitViewTemplateSettings( i );
    if (!v) return E_POINTER;
    *v = ts->open_len - ts->compact_len;
    return S_OK;
}
static HRESULT WINAPI spv_ts_get_NegativeOpenPaneLengthMinusCompactLength( ISplitViewTemplateSettings *i, DOUBLE *v )
{
    struct xaml_split_view_ts *ts = impl_from_ISplitViewTemplateSettings( i );
    if (!v) return E_POINTER;
    *v = -(ts->open_len - ts->compact_len);
    return S_OK;
}
static HRESULT WINAPI spv_ts_get_OpenPaneGridLength( ISplitViewTemplateSettings *i, GridLength *v )
{
    if (!v) return E_POINTER;
    v->Value = impl_from_ISplitViewTemplateSettings( i )->open_len;
    v->GridUnitType = GridUnitType_Pixel;
    return S_OK;
}
static HRESULT WINAPI spv_ts_get_CompactPaneGridLength( ISplitViewTemplateSettings *i, GridLength *v )
{
    if (!v) return E_POINTER;
    v->Value = impl_from_ISplitViewTemplateSettings( i )->compact_len;
    v->GridUnitType = GridUnitType_Pixel;
    return S_OK;
}
static const ISplitViewTemplateSettingsVtbl spv_ts_vtbl =
{
    spv_ts_QueryInterface, spv_ts_AddRef, spv_ts_Release, spv_ts_GetIids, spv_ts_GetRuntimeClassName, spv_ts_GetTrustLevel,
    spv_ts_get_OpenPaneLength, spv_ts_get_NegativeOpenPaneLength,
    spv_ts_get_OpenPaneLengthMinusCompactLength, spv_ts_get_NegativeOpenPaneLengthMinusCompactLength,
    spv_ts_get_OpenPaneGridLength, spv_ts_get_CompactPaneGridLength,
};
static HRESULT spv_ts_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_split_view_ts *ts = CONTAINING_RECORD( o, struct xaml_split_view_ts, obj );
    if (IsEqualGUID( r, &IID_ISplitViewTemplateSettings )) { *out = &ts->ISplitViewTemplateSettings_iface; return S_OK; }
    return E_NOINTERFACE;
}
static HRESULT spv_ts_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_split_view_ts *ts = CONTAINING_RECORD( o, struct xaml_split_view_ts, obj );
    if (!wcscmp( name, L"OpenPaneLength" )) return xaml_box_double( ts->open_len, val );
    if (!wcscmp( name, L"NegativeOpenPaneLength" )) return xaml_box_double( -ts->open_len, val );
    if (!wcscmp( name, L"OpenPaneLengthMinusCompactLength" )) return xaml_box_double( ts->open_len - ts->compact_len, val );
    if (!wcscmp( name, L"NegativeOpenPaneLengthMinusCompactLength" )) return xaml_box_double( -(ts->open_len - ts->compact_len), val );
    if (!wcscmp( name, L"OpenPaneGridLength" ))
    {
        GridLength gl = { ts->open_len, GridUnitType_Pixel };
        return xaml_box_grid_length( gl, val );
    }
    if (!wcscmp( name, L"CompactPaneGridLength" ))
    {
        GridLength gl = { ts->compact_len, GridUnitType_Pixel };
        return xaml_box_grid_length( gl, val );
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks spv_ts_hooks =
{
    &xaml_dependency_object_hooks, spv_ts_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, spv_ts_get_prop
};

struct xaml_split_view
{
    struct xaml_control ctrl;
    ISplitView ISplitView_iface;
    ISplitView2 ISplitView2_iface;
    ISplitView3 ISplitView3_iface;
    IUIElement *content;
    struct xaml_uielement *content_ui;
    IUIElement *pane;
    struct xaml_uielement *pane_ui;
    boolean is_pane_open;
    DOUBLE open_pane_length;
    DOUBLE compact_pane_length;
    SplitViewPanePlacement pane_placement;
    SplitViewDisplayMode display_mode;
    IBrush *pane_background;
    LightDismissOverlayMode light_dismiss_mode;
    struct xaml_split_view_ts *ts;
    struct xaml_event_list ev_pane_closing;
    struct xaml_event_list ev_pane_closed;
    struct xaml_event_list ev_pane_opening;
    struct xaml_event_list ev_pane_opened;
};

static void spv_sync_ts( struct xaml_split_view *s )
{
    if (s->ts)
    {
        s->ts->open_len = s->open_pane_length;
        s->ts->compact_len = s->compact_pane_length;
    }
}

static void spv_compute_widths( const struct xaml_split_view *s, FLOAT *out_pane_w, FLOAT *out_content_offset )
{
    DOUBLE pane_w = 0.0, content_off = 0.0;
    switch (s->display_mode)
    {
    case SplitViewDisplayMode_Inline:
        pane_w = s->is_pane_open ? s->open_pane_length : 0.0;
        content_off = pane_w;
        break;
    case SplitViewDisplayMode_CompactInline:
        pane_w = s->is_pane_open ? s->open_pane_length : s->compact_pane_length;
        content_off = pane_w;
        break;
    case SplitViewDisplayMode_CompactOverlay:
        pane_w = s->is_pane_open ? s->open_pane_length : s->compact_pane_length;
        content_off = s->compact_pane_length;
        break;
    case SplitViewDisplayMode_Overlay:
    default:
        pane_w = s->is_pane_open ? s->open_pane_length : 0.0;
        content_off = 0.0;
        break;
    }
    if (pane_w < 0.0) pane_w = 0.0;
    if (content_off < 0.0) content_off = 0.0;
    *out_pane_w = (FLOAT)pane_w;
    *out_content_offset = (FLOAT)content_off;
}

DEFINE_XAML_IINSPECTABLE( spv, ISplitView, struct xaml_split_view, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI spv_get_Content( ISplitView *i, IUIElement **v )
{ return xaml_return_iface( impl_from_ISplitView( i )->content, (void **)v ); }
static HRESULT WINAPI spv_put_Content( ISplitView *i, IUIElement *v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    if (s->content_ui)
    {
        xaml_uielement_remove_child( &s->ctrl.fe.ui, s->content_ui );
        s->content_ui = NULL;
    }
    if (v) IUIElement_AddRef( v );
    if (s->content) IUIElement_Release( s->content );
    s->content = v;
    if (v)
    {
        s->content_ui = xaml_uielement_from_inspectable( (IInspectable *)v );
        if (s->content_ui) xaml_uielement_add_child( &s->ctrl.fe.ui, s->content_ui );
    }
    xaml_uielement_invalidate_measure( &s->ctrl.fe.ui );
    return S_OK;
}
static HRESULT WINAPI spv_get_Pane( ISplitView *i, IUIElement **v )
{ return xaml_return_iface( impl_from_ISplitView( i )->pane, (void **)v ); }
static HRESULT WINAPI spv_put_Pane( ISplitView *i, IUIElement *v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    if (s->pane_ui)
    {
        xaml_uielement_remove_child( &s->ctrl.fe.ui, s->pane_ui );
        s->pane_ui = NULL;
    }
    if (v) IUIElement_AddRef( v );
    if (s->pane) IUIElement_Release( s->pane );
    s->pane = v;
    if (v)
    {
        s->pane_ui = xaml_uielement_from_inspectable( (IInspectable *)v );
        if (s->pane_ui) xaml_uielement_add_child( &s->ctrl.fe.ui, s->pane_ui );
    }
    xaml_uielement_invalidate_measure( &s->ctrl.fe.ui );
    return S_OK;
}
static HRESULT WINAPI spv_get_IsPaneOpen( ISplitView *i, boolean *v )
{ if (!v) return E_POINTER; *v = impl_from_ISplitView( i )->is_pane_open; return S_OK; }
static HRESULT WINAPI spv_put_IsPaneOpen( ISplitView *i, boolean v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    s->is_pane_open = v ? TRUE : FALSE;
    xaml_uielement_invalidate_measure( &s->ctrl.fe.ui );
    return S_OK;
}
static HRESULT WINAPI spv_get_OpenPaneLength( ISplitView *i, DOUBLE *v )
{ if (!v) return E_POINTER; *v = impl_from_ISplitView( i )->open_pane_length; return S_OK; }
static HRESULT WINAPI spv_put_OpenPaneLength( ISplitView *i, DOUBLE v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    s->open_pane_length = v;
    spv_sync_ts( s );
    xaml_uielement_invalidate_measure( &s->ctrl.fe.ui );
    return S_OK;
}
static HRESULT WINAPI spv_get_CompactPaneLength( ISplitView *i, DOUBLE *v )
{ if (!v) return E_POINTER; *v = impl_from_ISplitView( i )->compact_pane_length; return S_OK; }
static HRESULT WINAPI spv_put_CompactPaneLength( ISplitView *i, DOUBLE v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    s->compact_pane_length = v;
    spv_sync_ts( s );
    xaml_uielement_invalidate_measure( &s->ctrl.fe.ui );
    return S_OK;
}
static HRESULT WINAPI spv_get_PanePlacement( ISplitView *i, SplitViewPanePlacement *v )
{ if (!v) return E_POINTER; *v = impl_from_ISplitView( i )->pane_placement; return S_OK; }
static HRESULT WINAPI spv_put_PanePlacement( ISplitView *i, SplitViewPanePlacement v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    s->pane_placement = v;
    xaml_uielement_invalidate_measure( &s->ctrl.fe.ui );
    return S_OK;
}
static HRESULT WINAPI spv_get_DisplayMode( ISplitView *i, SplitViewDisplayMode *v )
{ if (!v) return E_POINTER; *v = impl_from_ISplitView( i )->display_mode; return S_OK; }
static HRESULT WINAPI spv_put_DisplayMode( ISplitView *i, SplitViewDisplayMode v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    s->display_mode = v;
    xaml_uielement_invalidate_measure( &s->ctrl.fe.ui );
    return S_OK;
}
static HRESULT WINAPI spv_get_TemplateSettings( ISplitView *i, ISplitViewTemplateSettings **v )
{
    struct xaml_split_view *s = impl_from_ISplitView( i );
    if (!v) return E_POINTER;
    if (!s->ts)
    {
        s->ts = calloc( 1, sizeof(*s->ts) );
        if (!s->ts) return E_OUTOFMEMORY;
        xaml_object_init( &s->ts->obj, XAML_CLASS_DEPENDENCY_OBJECT,
                          RuntimeClass_Windows_UI_Xaml_Controls_Primitives_SplitViewTemplateSettings,
                          &spv_ts_hooks, NULL );
        s->ts->ISplitViewTemplateSettings_iface.lpVtbl = &spv_ts_vtbl;
        spv_sync_ts( s );
    }
    return xaml_return_iface( &s->ts->ISplitViewTemplateSettings_iface, (void **)v );
}
XAML_DEFINE_IFACE_PROP( spv, ISplitView, struct xaml_split_view, PaneBackground, pane_background, IBrush )
XAML_DEFINE_EVENT_PROP( spv, ISplitView, struct xaml_split_view, PaneClosing, ev_pane_closing, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CSplitView_Windows__CUI__CXaml__CControls__CSplitViewPaneClosingEventArgs )
XAML_DEFINE_EVENT_PROP( spv, ISplitView, struct xaml_split_view, PaneClosed, ev_pane_closed, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CSplitView_IInspectable )
static const ISplitViewVtbl spv_vtbl =
{
    spv_QueryInterface, spv_AddRef, spv_Release, spv_GetIids, spv_GetRuntimeClassName, spv_GetTrustLevel,
    spv_get_Content, spv_put_Content, spv_get_Pane, spv_put_Pane, spv_get_IsPaneOpen, spv_put_IsPaneOpen,
    spv_get_OpenPaneLength, spv_put_OpenPaneLength, spv_get_CompactPaneLength, spv_put_CompactPaneLength,
    spv_get_PanePlacement, spv_put_PanePlacement, spv_get_DisplayMode, spv_put_DisplayMode,
    spv_get_TemplateSettings, spv_get_PaneBackground, spv_put_PaneBackground,
    spv_add_PaneClosing, spv_remove_PaneClosing, spv_add_PaneClosed, spv_remove_PaneClosed,
};
DEFINE_XAML_IINSPECTABLE( spv2, ISplitView2, struct xaml_split_view, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( spv2, ISplitView2, struct xaml_split_view, LightDismissOverlayMode, light_dismiss_mode, LightDismissOverlayMode )
static const ISplitView2Vtbl spv2_vtbl =
{ spv2_QueryInterface, spv2_AddRef, spv2_Release, spv2_GetIids, spv2_GetRuntimeClassName, spv2_GetTrustLevel, spv2_get_LightDismissOverlayMode, spv2_put_LightDismissOverlayMode };
DEFINE_XAML_IINSPECTABLE( spv3, ISplitView3, struct xaml_split_view, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_EVENT_PROP( spv3, ISplitView3, struct xaml_split_view, PaneOpening, ev_pane_opening, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CSplitView_IInspectable )
XAML_DEFINE_EVENT_PROP( spv3, ISplitView3, struct xaml_split_view, PaneOpened, ev_pane_opened, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CSplitView_IInspectable )
static const ISplitView3Vtbl spv3_vtbl =
{ spv3_QueryInterface, spv3_AddRef, spv3_Release, spv3_GetIids, spv3_GetRuntimeClassName, spv3_GetTrustLevel, spv3_add_PaneOpening, spv3_remove_PaneOpening, spv3_add_PaneOpened, spv3_remove_PaneOpened };

static HRESULT spv_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_split_view *s = CONTAINING_RECORD( o, struct xaml_split_view, ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_ISplitView ))  { *out = &s->ISplitView_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISplitView2 )) { *out = &s->ISplitView2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISplitView3 )) { *out = &s->ISplitView3_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void spv_destroy( struct xaml_object *o )
{
    struct xaml_split_view *s = CONTAINING_RECORD( o, struct xaml_split_view, ctrl.fe.ui.obj );
    if (s->content_ui) xaml_uielement_remove_child( &s->ctrl.fe.ui, s->content_ui );
    if (s->pane_ui) xaml_uielement_remove_child( &s->ctrl.fe.ui, s->pane_ui );
    if (s->content) IUIElement_Release( s->content );
    if (s->pane) IUIElement_Release( s->pane );
    if (s->pane_background) IBrush_Release( s->pane_background );
    if (s->ts) ISplitViewTemplateSettings_Release( &s->ts->ISplitViewTemplateSettings_iface );
    xaml_event_list_destroy( &s->ev_pane_closing );
    xaml_event_list_destroy( &s->ev_pane_closed );
    xaml_event_list_destroy( &s->ev_pane_opening );
    xaml_event_list_destroy( &s->ev_pane_opened );
}
static HRESULT spv_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_split_view *s = CONTAINING_RECORD( elem, struct xaml_split_view, ctrl.fe.ui );
    FLOAT pane_w, content_off, content_w;
    Size pane_sz = { 0, 0 }, content_sz = { 0, 0 };

    if (s->ctrl.template_root)
    {
        IUIElement_Measure( &s->ctrl.template_root->IUIElement_iface, avail );
        *desired = s->ctrl.template_root->desired_size;
        return S_OK;
    }

    spv_compute_widths( s, &pane_w, &content_off );
    if (s->pane_ui && pane_w > 0.0f)
    {
        Size pa = { pane_w, avail.Height };
        IUIElement_Measure( &s->pane_ui->IUIElement_iface, pa );
        pane_sz = s->pane_ui->desired_size;
    }
    if (s->content_ui)
    {
        content_w = isfinite( avail.Width ) ? (avail.Width > content_off ? avail.Width - content_off : 0.0f) : avail.Width;
        {
            Size ca = { content_w, avail.Height };
            IUIElement_Measure( &s->content_ui->IUIElement_iface, ca );
            content_sz = s->content_ui->desired_size;
        }
    }
    desired->Width = isfinite( avail.Width ) ? avail.Width : (content_off + content_sz.Width);
    desired->Height = isfinite( avail.Height ) ? avail.Height : (pane_sz.Height > content_sz.Height ? pane_sz.Height : content_sz.Height);
    return S_OK;
}
static HRESULT spv_arrange( struct xaml_uielement *elem, Rect final_rect, Size *render_size )
{
    struct xaml_split_view *s = CONTAINING_RECORD( elem, struct xaml_split_view, ctrl.fe.ui );
    FLOAT pane_w, content_off;

    if (s->ctrl.template_root)
    {
        Rect cr = { 0, 0, final_rect.Width, final_rect.Height };
        IUIElement_Arrange( &s->ctrl.template_root->IUIElement_iface, cr );
        render_size->Width = final_rect.Width;
        render_size->Height = final_rect.Height;
        return S_OK;
    }

    spv_compute_widths( s, &pane_w, &content_off );
    if (s->content_ui)
    {
        FLOAT cw = final_rect.Width > content_off ? final_rect.Width - content_off : 0.0f;
        FLOAT cx = (s->pane_placement == SplitViewPanePlacement_Right) ? 0.0f : content_off;
        Rect cr = { cx, 0.0f, cw, final_rect.Height };
        IUIElement_Arrange( &s->content_ui->IUIElement_iface, cr );
    }
    if (s->pane_ui)
    {
        FLOAT px = (s->pane_placement == SplitViewPanePlacement_Right)
                   ? (final_rect.Width > pane_w ? final_rect.Width - pane_w : 0.0f)
                   : 0.0f;
        Rect pr = { px, 0.0f, pane_w, final_rect.Height };
        IUIElement_Arrange( &s->pane_ui->IUIElement_iface, pr );
    }
    render_size->Width = final_rect.Width;
    render_size->Height = final_rect.Height;
    return S_OK;
}
static HRESULT spv_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_split_view *s = CONTAINING_RECORD( o, struct xaml_split_view, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Content" ))
    {
        IUIElement *ue = NULL;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&ue )))
        {
            spv_put_Content( &s->ISplitView_iface, ue );
            IUIElement_Release( ue );
        }
        else if (!val) spv_put_Content( &s->ISplitView_iface, NULL );
        return S_OK;
    }
    if (!wcscmp( name, L"Pane" ))
    {
        IUIElement *ue = NULL;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&ue )))
        {
            spv_put_Pane( &s->ISplitView_iface, ue );
            IUIElement_Release( ue );
        }
        else if (!val) spv_put_Pane( &s->ISplitView_iface, NULL );
        return S_OK;
    }
    if (!wcscmp( name, L"IsPaneOpen" ))
    {
        boolean b = FALSE;
        if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) spv_put_IsPaneOpen( &s->ISplitView_iface, b );
        return S_OK;
    }
    if (!wcscmp( name, L"OpenPaneLength" ))
    {
        DOUBLE d = 0;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) spv_put_OpenPaneLength( &s->ISplitView_iface, d );
        return S_OK;
    }
    if (!wcscmp( name, L"CompactPaneLength" ))
    {
        DOUBLE d = 0;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) spv_put_CompactPaneLength( &s->ISplitView_iface, d );
        return S_OK;
    }
    if (!wcscmp( name, L"DisplayMode" ))
    {
        INT32 v = 0;
        if (SUCCEEDED(xaml_unbox_int32( val, &v ))) spv_put_DisplayMode( &s->ISplitView_iface, (SplitViewDisplayMode)v );
        return S_OK;
    }
    if (!wcscmp( name, L"PanePlacement" ))
    {
        INT32 v = 0;
        if (SUCCEEDED(xaml_unbox_int32( val, &v ))) spv_put_PanePlacement( &s->ISplitView_iface, (SplitViewPanePlacement)v );
        return S_OK;
    }
    if (!wcscmp( name, L"PaneBackground" ))
    {
        IBrush *br = NULL;
        if (val && SUCCEEDED(xaml_unbox_brush( val, &br )) && br)
        {
            spv_put_PaneBackground( &s->ISplitView_iface, br );
            IBrush_Release( br );
        }
        else if (!val) spv_put_PaneBackground( &s->ISplitView_iface, NULL );
        return S_OK;
    }
    if (!wcscmp( name, L"LightDismissOverlayMode" ))
    {
        INT32 v = 0;
        if (SUCCEEDED(xaml_unbox_int32( val, &v ))) s->light_dismiss_mode = (LightDismissOverlayMode)v;
        return S_OK;
    }
    return E_NOTIMPL;
}
static HRESULT spv_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_split_view *s = CONTAINING_RECORD( o, struct xaml_split_view, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Content" )) return xaml_return_iface( s->content, (void **)val );
    if (!wcscmp( name, L"Pane" )) return xaml_return_iface( s->pane, (void **)val );
    if (!wcscmp( name, L"IsPaneOpen" )) return xaml_box_boolean( s->is_pane_open, val );
    if (!wcscmp( name, L"OpenPaneLength" )) return xaml_box_double( s->open_pane_length, val );
    if (!wcscmp( name, L"CompactPaneLength" )) return xaml_box_double( s->compact_pane_length, val );
    if (!wcscmp( name, L"DisplayMode" )) return xaml_box_int32( s->display_mode, val );
    if (!wcscmp( name, L"PanePlacement" )) return xaml_box_int32( s->pane_placement, val );
    if (!wcscmp( name, L"PaneBackground" )) return xaml_return_iface( s->pane_background, (void **)val );
    if (!wcscmp( name, L"TemplateSettings" ))
    {
        ISplitViewTemplateSettings *ts = NULL;
        HRESULT hr = spv_get_TemplateSettings( &s->ISplitView_iface, &ts );
        *val = (IInspectable *)ts;
        return hr;
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks spv_hooks =
{
    &xaml_control_hooks, spv_qi, spv_destroy, spv_measure, spv_arrange, NULL, NULL, NULL, NULL,
    spv_set_prop, spv_get_prop
};

struct spv_factory { IActivationFactory IActivationFactory_iface; ISplitViewFactory ISplitViewFactory_iface; ISplitViewStatics ISplitViewStatics_iface; ISplitViewStatics2 ISplitViewStatics2_iface; };
static inline struct spv_factory *spvf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct spv_factory, IActivationFactory_iface ); }
static HRESULT WINAPI spvf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct spv_factory *f = spvf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISplitViewFactory ))  { *o = &f->ISplitViewFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISplitViewStatics ))  { *o = &f->ISplitViewStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISplitViewStatics2 )) { *o = &f->ISplitViewStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT spv_create( IInspectable *outer, IInspectable **inner, ISplitView **out )
{
    struct xaml_split_view *s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_control_init( &s->ctrl, XAML_CLASS_SPLIT_VIEW, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, &spv_hooks, outer );
    s->ISplitView_iface.lpVtbl = &spv_vtbl;
    s->ISplitView2_iface.lpVtbl = &spv2_vtbl;
    s->ISplitView3_iface.lpVtbl = &spv3_vtbl;
    s->open_pane_length = 320.0;
    s->compact_pane_length = 48.0;
    xaml_event_list_init( &s->ev_pane_closing );
    xaml_event_list_init( &s->ev_pane_closed );
    xaml_event_list_init( &s->ev_pane_opening );
    xaml_event_list_init( &s->ev_pane_opened );
    if (inner) { *inner = &s->ctrl.fe.ui.obj.inner_inspectable; *out = &s->ISplitView_iface; IInspectable_AddRef( s->ctrl.fe.ui.obj.outer ); }
    else *out = &s->ISplitView_iface;
    return S_OK;
}
static HRESULT WINAPI spvf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return spv_create( NULL, NULL, (ISplitView **)o ); }
static const IActivationFactoryVtbl spvf_vtbl =
{ spvf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, spvf_ActivateInstance };
DEFINE_IINSPECTABLE( spvf_cf, ISplitViewFactory, struct spv_factory, IActivationFactory_iface )
static HRESULT WINAPI spvf_CreateInstance( ISplitViewFactory *i, IInspectable *outer, IInspectable **inner, ISplitView **out ) { return spv_create( outer, inner, out ); }
static const ISplitViewFactoryVtbl spvf_cf_vtbl =
{ spvf_cf_QueryInterface, spvf_cf_AddRef, spvf_cf_Release, spvf_cf_GetIids, spvf_cf_GetRuntimeClassName, spvf_cf_GetTrustLevel, spvf_CreateInstance };
DEFINE_IINSPECTABLE( spvf_st, ISplitViewStatics, struct spv_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, Content, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, Pane, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, IsPaneOpen, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, OpenPaneLength, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, CompactPaneLength, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, PanePlacement, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, DisplayMode, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, TemplateSettings, FALSE )
XAML_DEFINE_DP_GETTER( spvf_st, ISplitViewStatics, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, PaneBackground, FALSE )
static const ISplitViewStaticsVtbl spvf_st_vtbl =
{ spvf_st_QueryInterface, spvf_st_AddRef, spvf_st_Release, spvf_st_GetIids, spvf_st_GetRuntimeClassName, spvf_st_GetTrustLevel, spvf_st_get_ContentProperty, spvf_st_get_PaneProperty, spvf_st_get_IsPaneOpenProperty, spvf_st_get_OpenPaneLengthProperty, spvf_st_get_CompactPaneLengthProperty, spvf_st_get_PanePlacementProperty, spvf_st_get_DisplayModeProperty, spvf_st_get_TemplateSettingsProperty, spvf_st_get_PaneBackgroundProperty };
DEFINE_IINSPECTABLE( spvf_st2, ISplitViewStatics2, struct spv_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( spvf_st2, ISplitViewStatics2, RuntimeClass_Windows_UI_Xaml_Controls_SplitView, LightDismissOverlayMode, FALSE )
static const ISplitViewStatics2Vtbl spvf_st2_vtbl =
{ spvf_st2_QueryInterface, spvf_st2_AddRef, spvf_st2_Release, spvf_st2_GetIids, spvf_st2_GetRuntimeClassName, spvf_st2_GetTrustLevel, spvf_st2_get_LightDismissOverlayModeProperty };
static struct spv_factory spvf_inst = { { &spvf_vtbl }, { &spvf_cf_vtbl }, { &spvf_st_vtbl }, { &spvf_st2_vtbl } };

/* AppBar & CommandBar */
DEFINE_XAML_IINSPECTABLE( ab, IAppBar, struct xaml_app_bar, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( ab, IAppBar, struct xaml_app_bar, IsOpen, is_open, boolean )
XAML_DEFINE_VAL_PROP( ab, IAppBar, struct xaml_app_bar, IsSticky, is_sticky, boolean )
XAML_DEFINE_EVENT_PROP( ab, IAppBar, struct xaml_app_bar, Opened, ev_opened, __FIEventHandler_1_IInspectable )
XAML_DEFINE_EVENT_PROP( ab, IAppBar, struct xaml_app_bar, Closed, ev_closed, __FIEventHandler_1_IInspectable )
static const IAppBarVtbl ab_vtbl =
{ ab_QueryInterface, ab_AddRef, ab_Release, ab_GetIids, ab_GetRuntimeClassName, ab_GetTrustLevel, ab_get_IsOpen, ab_put_IsOpen, ab_get_IsSticky, ab_put_IsSticky, ab_add_Opened, ab_remove_Opened, ab_add_Closed, ab_remove_Closed };

static HRESULT ab_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_app_bar *a = CONTAINING_RECORD( o, struct xaml_app_bar, cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IAppBar )) { *out = &a->IAppBar_iface; return S_OK; } return E_NOINTERFACE; }
static void ab_destroy( struct xaml_object *o )
{
    struct xaml_app_bar *a = CONTAINING_RECORD( o, struct xaml_app_bar, cc.ctrl.fe.ui.obj );
    xaml_event_list_destroy( &a->ev_opened );
    xaml_event_list_destroy( &a->ev_closed );
    xaml_event_list_destroy( &a->ev_opening );
    xaml_event_list_destroy( &a->ev_closing );
}
const struct xaml_vtable_hooks xaml_app_bar_hooks = { &xaml_content_control_hooks, ab_qi, ab_destroy };
void xaml_app_bar_init( struct xaml_app_bar *ab, enum xaml_class_id class_id, const WCHAR *runtime_class_name,
                        const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    xaml_content_control_init( &ab->cc, class_id, runtime_class_name, hooks ? hooks : &xaml_app_bar_hooks, outer );
    ab->IAppBar_iface.lpVtbl = &ab_vtbl;
    xaml_event_list_init( &ab->ev_opened );
    xaml_event_list_init( &ab->ev_closed );
    xaml_event_list_init( &ab->ev_opening );
    xaml_event_list_init( &ab->ev_closing );
}

struct ab_factory { IActivationFactory IActivationFactory_iface; IAppBarFactory IAppBarFactory_iface; };
static inline struct ab_factory *abf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ab_factory, IActivationFactory_iface ); }
static HRESULT WINAPI abf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ab_factory *f = abf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAppBarFactory )) { *o = &f->IAppBarFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT ab_create( IInspectable *outer, IInspectable **inner, IAppBar **out )
{
    struct xaml_app_bar *a = calloc( 1, sizeof(*a) );
    if (!a) return E_OUTOFMEMORY;
    xaml_app_bar_init( a, XAML_CLASS_APP_BAR, RuntimeClass_Windows_UI_Xaml_Controls_AppBar, &xaml_app_bar_hooks, outer );
    if (inner) { *inner = &a->cc.ctrl.fe.ui.obj.inner_inspectable; *out = &a->IAppBar_iface; IInspectable_AddRef( a->cc.ctrl.fe.ui.obj.outer ); }
    else *out = &a->IAppBar_iface;
    return S_OK;
}
static HRESULT WINAPI abf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return ab_create( NULL, NULL, (IAppBar **)o ); }
static const IActivationFactoryVtbl abf_vtbl =
{ abf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, abf_ActivateInstance };
DEFINE_IINSPECTABLE( abf_cf, IAppBarFactory, struct ab_factory, IActivationFactory_iface )
static HRESULT WINAPI abf_CreateInstance( IAppBarFactory *i, IInspectable *outer, IInspectable **inner, IAppBar **out ) { return ab_create( outer, inner, out ); }
static const IAppBarFactoryVtbl abf_cf_vtbl =
{ abf_cf_QueryInterface, abf_cf_AddRef, abf_cf_Release, abf_cf_GetIids, abf_cf_GetRuntimeClassName, abf_cf_GetTrustLevel, abf_CreateInstance };
static struct ab_factory abf_inst = { { &abf_vtbl }, { &abf_cf_vtbl } };

/* CommandBar */
struct xaml_command_bar
{
    struct xaml_app_bar ab;
    ICommandBar ICommandBar_iface;
    ICommandBar2 ICommandBar2_iface;
    ICommandBar3 ICommandBar3_iface;
    IStyle *overflow_style;
    CommandBarDefaultLabelPosition label_pos;
    CommandBarOverflowButtonVisibility overflow_vis;
    boolean dynamic_overflow;
    struct xaml_event_list ev_dyn_overflow;
};
DEFINE_XAML_IINSPECTABLE( cb, ICommandBar, struct xaml_command_bar, &impl->ab.cc.ctrl.fe.ui.obj )
static HRESULT WINAPI cb_get_PrimaryCommands( ICommandBar *i, __FIObservableVector_1_Windows__CUI__CXaml__CControls__CICommandBarElement **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI cb_get_SecondaryCommands( ICommandBar *i, __FIObservableVector_1_Windows__CUI__CXaml__CControls__CICommandBarElement **v ) { *v = NULL; return S_OK; }
static const ICommandBarVtbl cb_vtbl =
{ cb_QueryInterface, cb_AddRef, cb_Release, cb_GetIids, cb_GetRuntimeClassName, cb_GetTrustLevel, cb_get_PrimaryCommands, cb_get_SecondaryCommands };
DEFINE_XAML_IINSPECTABLE( cb2, ICommandBar2, struct xaml_command_bar, &impl->ab.cc.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( cb2, ICommandBar2, struct xaml_command_bar, CommandBarOverflowPresenterStyle, overflow_style, IStyle )
static HRESULT WINAPI cb2_get_CommandBarTemplateSettings( ICommandBar2 *i, ICommandBarTemplateSettings **v ) { *v = NULL; return S_OK; }
static const ICommandBar2Vtbl cb2_vtbl =
{ cb2_QueryInterface, cb2_AddRef, cb2_Release, cb2_GetIids, cb2_GetRuntimeClassName, cb2_GetTrustLevel, cb2_get_CommandBarOverflowPresenterStyle, cb2_put_CommandBarOverflowPresenterStyle, cb2_get_CommandBarTemplateSettings };
DEFINE_XAML_IINSPECTABLE( cb3, ICommandBar3, struct xaml_command_bar, &impl->ab.cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( cb3, ICommandBar3, struct xaml_command_bar, DefaultLabelPosition, label_pos, CommandBarDefaultLabelPosition )
XAML_DEFINE_VAL_PROP( cb3, ICommandBar3, struct xaml_command_bar, OverflowButtonVisibility, overflow_vis, CommandBarOverflowButtonVisibility )
XAML_DEFINE_VAL_PROP( cb3, ICommandBar3, struct xaml_command_bar, IsDynamicOverflowEnabled, dynamic_overflow, boolean )
XAML_DEFINE_EVENT_PROP( cb3, ICommandBar3, struct xaml_command_bar, DynamicOverflowItemsChanging, ev_dyn_overflow, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CCommandBar_Windows__CUI__CXaml__CControls__CDynamicOverflowItemsChangingEventArgs )
static const ICommandBar3Vtbl cb3_vtbl =
{ cb3_QueryInterface, cb3_AddRef, cb3_Release, cb3_GetIids, cb3_GetRuntimeClassName, cb3_GetTrustLevel, cb3_get_DefaultLabelPosition, cb3_put_DefaultLabelPosition, cb3_get_OverflowButtonVisibility, cb3_put_OverflowButtonVisibility, cb3_get_IsDynamicOverflowEnabled, cb3_put_IsDynamicOverflowEnabled, cb3_add_DynamicOverflowItemsChanging, cb3_remove_DynamicOverflowItemsChanging };

static HRESULT cb_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_command_bar *c = CONTAINING_RECORD( o, struct xaml_command_bar, ab.cc.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_ICommandBar ))  { *out = &c->ICommandBar_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICommandBar2 )) { *out = &c->ICommandBar2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICommandBar3 )) { *out = &c->ICommandBar3_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void cb_destroy( struct xaml_object *o )
{
    struct xaml_command_bar *c = CONTAINING_RECORD( o, struct xaml_command_bar, ab.cc.ctrl.fe.ui.obj );
    if (c->overflow_style) IStyle_Release( c->overflow_style );
    xaml_event_list_destroy( &c->ev_dyn_overflow );
}
static const struct xaml_vtable_hooks cb_hooks = { &xaml_app_bar_hooks, cb_qi, cb_destroy };

struct cb_factory { IActivationFactory IActivationFactory_iface; ICommandBarFactory ICommandBarFactory_iface; ICommandBarStatics ICommandBarStatics_iface; ICommandBarStatics2 ICommandBarStatics2_iface; ICommandBarStatics3 ICommandBarStatics3_iface; };
static inline struct cb_factory *cbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI cbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct cb_factory *f = cbf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICommandBarFactory ))  { *o = &f->ICommandBarFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICommandBarStatics ))  { *o = &f->ICommandBarStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICommandBarStatics2 )) { *o = &f->ICommandBarStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICommandBarStatics3 )) { *o = &f->ICommandBarStatics3_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT cb_create( IInspectable *outer, IInspectable **inner, ICommandBar **out )
{
    struct xaml_command_bar *c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    xaml_app_bar_init( &c->ab, XAML_CLASS_COMMAND_BAR, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar, &cb_hooks, outer );
    c->ICommandBar_iface.lpVtbl = &cb_vtbl;
    c->ICommandBar2_iface.lpVtbl = &cb2_vtbl;
    c->ICommandBar3_iface.lpVtbl = &cb3_vtbl;
    c->dynamic_overflow = TRUE;
    xaml_event_list_init( &c->ev_dyn_overflow );
    if (inner) { *inner = &c->ab.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &c->ICommandBar_iface; IInspectable_AddRef( c->ab.cc.ctrl.fe.ui.obj.outer ); }
    else *out = &c->ICommandBar_iface;
    return S_OK;
}
static HRESULT WINAPI cbf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return cb_create( NULL, NULL, (ICommandBar **)o ); }
static const IActivationFactoryVtbl cbf_vtbl =
{ cbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, cbf_ActivateInstance };
DEFINE_IINSPECTABLE( cbf_cf, ICommandBarFactory, struct cb_factory, IActivationFactory_iface )
static HRESULT WINAPI cbf_CreateInstance( ICommandBarFactory *i, IInspectable *outer, IInspectable **inner, ICommandBar **out ) { return cb_create( outer, inner, out ); }
static const ICommandBarFactoryVtbl cbf_cf_vtbl =
{ cbf_cf_QueryInterface, cbf_cf_AddRef, cbf_cf_Release, cbf_cf_GetIids, cbf_cf_GetRuntimeClassName, cbf_cf_GetTrustLevel, cbf_CreateInstance };
DEFINE_IINSPECTABLE( cbf_st, ICommandBarStatics, struct cb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cbf_st, ICommandBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar, PrimaryCommands, FALSE )
XAML_DEFINE_DP_GETTER( cbf_st, ICommandBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar, SecondaryCommands, FALSE )
static const ICommandBarStaticsVtbl cbf_st_vtbl =
{ cbf_st_QueryInterface, cbf_st_AddRef, cbf_st_Release, cbf_st_GetIids, cbf_st_GetRuntimeClassName, cbf_st_GetTrustLevel, cbf_st_get_PrimaryCommandsProperty, cbf_st_get_SecondaryCommandsProperty };
DEFINE_IINSPECTABLE( cbf_st2, ICommandBarStatics2, struct cb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cbf_st2, ICommandBarStatics2, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar, CommandBarOverflowPresenterStyle, FALSE )
static const ICommandBarStatics2Vtbl cbf_st2_vtbl =
{ cbf_st2_QueryInterface, cbf_st2_AddRef, cbf_st2_Release, cbf_st2_GetIids, cbf_st2_GetRuntimeClassName, cbf_st2_GetTrustLevel, cbf_st2_get_CommandBarOverflowPresenterStyleProperty };
DEFINE_IINSPECTABLE( cbf_st3, ICommandBarStatics3, struct cb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( cbf_st3, ICommandBarStatics3, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar, DefaultLabelPosition, FALSE )
XAML_DEFINE_DP_GETTER( cbf_st3, ICommandBarStatics3, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar, OverflowButtonVisibility, FALSE )
XAML_DEFINE_DP_GETTER( cbf_st3, ICommandBarStatics3, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar, IsDynamicOverflowEnabled, FALSE )
static const ICommandBarStatics3Vtbl cbf_st3_vtbl =
{ cbf_st3_QueryInterface, cbf_st3_AddRef, cbf_st3_Release, cbf_st3_GetIids, cbf_st3_GetRuntimeClassName, cbf_st3_GetTrustLevel, cbf_st3_get_DefaultLabelPositionProperty, cbf_st3_get_OverflowButtonVisibilityProperty, cbf_st3_get_IsDynamicOverflowEnabledProperty };
static struct cb_factory cbf_inst = { { &cbf_vtbl }, { &cbf_cf_vtbl }, { &cbf_st_vtbl }, { &cbf_st2_vtbl }, { &cbf_st3_vtbl } };

/* ============================================================================
 * Image
 * ============================================================================ */
struct xaml_image
{
    struct xaml_frameworkelement fe;
    IImage IImage_iface;
    IImage2 IImage2_iface;
    IImage3 IImage3_iface;
    IImageSource *source;
    Stretch stretch;
    Thickness nine_grid;
    struct xaml_event_list ev_failed;
    struct xaml_event_list ev_opened;
};
static void img_on_source_loaded( void *ctx, BOOL succeeded )
{
    struct xaml_image *im = ctx;
    if (!im) return;
    if (succeeded)
        xaml_ctrl_fire_routed_event( &im->ev_opened, im->fe.ui.obj.outer );
    else
        xaml_ctrl_fire_exception_routed_event( &im->ev_failed, im->fe.ui.obj.outer, L"Image load failed" );
    xaml_uielement_invalidate_measure( &im->fe.ui );
    xaml_uielement_invalidate_visual( &im->fe.ui );
}
DEFINE_XAML_IINSPECTABLE( img, IImage, struct xaml_image, &impl->fe.ui.obj )
static HRESULT WINAPI img_get_Source( IImage *i, IImageSource **retval )
{ return xaml_return_iface( impl_from_IImage( i )->source, (void **)retval ); }
static HRESULT WINAPI img_put_Source( IImage *i, IImageSource *value )
{
    struct xaml_image *im = impl_from_IImage( i );
    if (im->source == value) return S_OK;
    if (im->source)
        xaml_image_source_unsubscribe( im->source, img_on_source_loaded, im );
    xaml_replace_iface( (void **)&im->source, value );
    if (value)
    {
        xaml_image_source_subscribe( value, img_on_source_loaded, im );
        xaml_image_source_ensure_loaded( value );
    }
    xaml_uielement_invalidate_measure( &im->fe.ui );
    xaml_uielement_invalidate_visual( &im->fe.ui );
    return S_OK;
}
static HRESULT WINAPI img_get_Stretch( IImage *i, Stretch *retval )
{ if (!retval) return E_POINTER; *retval = impl_from_IImage( i )->stretch; return S_OK; }
static HRESULT WINAPI img_put_Stretch( IImage *i, Stretch value )
{
    struct xaml_image *im = impl_from_IImage( i );
    im->stretch = value;
    xaml_uielement_invalidate_measure( &im->fe.ui );
    xaml_uielement_invalidate_visual( &im->fe.ui );
    return S_OK;
}
XAML_DEFINE_VAL_PROP( img, IImage, struct xaml_image, NineGrid, nine_grid, Thickness )
static HRESULT WINAPI img_get_PlayToSource( IImage *i, IInspectable **v ) { *v = NULL; return S_OK; }
XAML_DEFINE_EVENT_PROP( img, IImage, struct xaml_image, ImageFailed, ev_failed, IExceptionRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( img, IImage, struct xaml_image, ImageOpened, ev_opened, IRoutedEventHandler )
static const IImageVtbl img_vtbl =
{ img_QueryInterface, img_AddRef, img_Release, img_GetIids, img_GetRuntimeClassName, img_GetTrustLevel, img_get_Source, img_put_Source, img_get_Stretch, img_put_Stretch, img_get_NineGrid, img_put_NineGrid, img_get_PlayToSource, img_add_ImageFailed, img_remove_ImageFailed, img_add_ImageOpened, img_remove_ImageOpened };
DEFINE_XAML_IINSPECTABLE( img2, IImage2, struct xaml_image, &impl->fe.ui.obj )
static HRESULT WINAPI img2_GetAsCastingSource( IImage2 *i, IInspectable **v ) { *v = NULL; return S_OK; }
static const IImage2Vtbl img2_vtbl =
{ img2_QueryInterface, img2_AddRef, img2_Release, img2_GetIids, img2_GetRuntimeClassName, img2_GetTrustLevel, img2_GetAsCastingSource };
DEFINE_XAML_IINSPECTABLE( img3, IImage3, struct xaml_image, &impl->fe.ui.obj )
static HRESULT WINAPI img3_GetAlphaMask( IImage3 *i, __x_ABI_CWindows_CUI_CComposition_CICompositionBrush **v ) { *v = NULL; return S_OK; }
static const IImage3Vtbl img3_vtbl =
{ img3_QueryInterface, img3_AddRef, img3_Release, img3_GetIids, img3_GetRuntimeClassName, img3_GetTrustLevel, img3_GetAlphaMask };

static HRESULT img_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_image *im = CONTAINING_RECORD( o, struct xaml_image, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IImage ))  { *out = &im->IImage_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IImage2 )) { *out = &im->IImage2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IImage3 )) { *out = &im->IImage3_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void img_destroy( struct xaml_object *o )
{
    struct xaml_image *im = CONTAINING_RECORD( o, struct xaml_image, fe.ui.obj );
    if (im->source)
    {
        xaml_image_source_unsubscribe( im->source, img_on_source_loaded, im );
        IImageSource_Release( im->source );
    }
    xaml_event_list_destroy( &im->ev_failed );
    xaml_event_list_destroy( &im->ev_opened );
}
static HRESULT img_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_image *im = CONTAINING_RECORD( elem, struct xaml_image, fe.ui );
    UINT32 pw = 0, ph = 0;
    FLOAT nat_w, nat_h;
    BOOL fin_w = isfinite( avail.Width ) && avail.Width >= 0.0f;
    BOOL fin_h = isfinite( avail.Height ) && avail.Height >= 0.0f;

    desired->Width = 0.0f;
    desired->Height = 0.0f;
    if (!im->source) return S_OK;

    xaml_image_source_ensure_loaded( im->source );
    if (!xaml_image_source_get_dimensions( im->source, &pw, &ph ) || !pw || !ph)
    {
        /* Also check IBitmapSource::get_PixelWidth/Height if custom source */
        IBitmapSource *bs = NULL;
        if (SUCCEEDED(IImageSource_QueryInterface( im->source, &IID_IBitmapSource, (void **)&bs )) && bs)
        {
            INT32 bw = 0, bh = 0;
            IBitmapSource_get_PixelWidth( bs, &bw );
            IBitmapSource_get_PixelHeight( bs, &bh );
            IBitmapSource_Release( bs );
            if (bw > 0 && bh > 0) { pw = (UINT32)bw; ph = (UINT32)bh; }
        }
    }
    if (!pw || !ph) return S_OK;

    nat_w = (FLOAT)pw;
    nat_h = (FLOAT)ph;

    if (im->stretch == Stretch_None)
    {
        desired->Width = fin_w && nat_w > avail.Width ? avail.Width : nat_w;
        desired->Height = fin_h && nat_h > avail.Height ? avail.Height : nat_h;
        return S_OK;
    }
    if (im->stretch == Stretch_Fill)
    {
        desired->Width = fin_w ? avail.Width : nat_w;
        desired->Height = fin_h ? avail.Height : nat_h;
        return S_OK;
    }
    /* Stretch_Uniform or Stretch_UniformToFill */
    if (!fin_w && !fin_h)
    {
        desired->Width = nat_w;
        desired->Height = nat_h;
    }
    else if (fin_w && !fin_h)
    {
        FLOAT sc = avail.Width / nat_w;
        desired->Width = avail.Width;
        desired->Height = nat_h * sc;
    }
    else if (!fin_w && fin_h)
    {
        FLOAT sc = avail.Height / nat_h;
        desired->Width = nat_w * sc;
        desired->Height = avail.Height;
    }
    else
    {
        FLOAT sx = avail.Width / nat_w;
        FLOAT sy = avail.Height / nat_h;
        FLOAT sc = (im->stretch == Stretch_Uniform) ? (sx < sy ? sx : sy) : (sx > sy ? sx : sy);
        desired->Width = nat_w * sc;
        desired->Height = nat_h * sc;
        if (desired->Width > avail.Width) desired->Width = avail.Width;
        if (desired->Height > avail.Height) desired->Height = avail.Height;
    }
    return S_OK;
}
static HRESULT img_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_image *im = CONTAINING_RECORD( o, struct xaml_image, fe.ui.obj );
    if (!wcscmp( name, L"Source" ))
    {
        IImageSource *src = NULL;
        if (SUCCEEDED(xaml_unbox_image_source( val, &src )))
        {
            img_put_Source( &im->IImage_iface, src );
            if (src) IImageSource_Release( src );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"Stretch" ))
    {
        Stretch st;
        if (SUCCEEDED(xaml_unbox_stretch( val, &st )))
        {
            img_put_Stretch( &im->IImage_iface, st );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"NineGrid" ))
    {
        Thickness th;
        if (SUCCEEDED(xaml_unbox_thickness( val, &th )))
        {
            im->nine_grid = th;
            xaml_uielement_invalidate_visual( &im->fe.ui );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT img_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_image *im = CONTAINING_RECORD( o, struct xaml_image, fe.ui.obj );
    if (!wcscmp( name, L"Source" )) return xaml_return_iface( im->source, (void **)val );
    if (!wcscmp( name, L"Stretch" )) return xaml_box_int32( (INT32)im->stretch, val );
    if (!wcscmp( name, L"NineGrid" )) return xaml_box_thickness( im->nine_grid, val );
    return E_NOTIMPL;
}
static void img_on_dp_changed( struct xaml_object *o, struct xaml_dp *dp, IInspectable *old_v, IInspectable *new_v )
{
    if (!dp || !dp->name) return;
    if (!wcscmp( dp->name, L"Source" ) || !wcscmp( dp->name, L"Stretch" ) || !wcscmp( dp->name, L"NineGrid" ))
        img_set_prop( o, dp->name, new_v );
}
static const struct xaml_vtable_hooks img_hooks =
{
    &xaml_frameworkelement_hooks, img_qi, img_destroy,
    img_measure, NULL, NULL, NULL, NULL, NULL,
    img_set_prop, img_get_prop, NULL, img_on_dp_changed
};
struct img_factory { IActivationFactory IActivationFactory_iface; IImageStatics IImageStatics_iface; };
static inline struct img_factory *imgf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct img_factory, IActivationFactory_iface ); }
static HRESULT WINAPI imgf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct img_factory *f = imgf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IImageStatics )) { *o = &f->IImageStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI imgf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_image *im = calloc( 1, sizeof(*im) );
    if (!im) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( &im->fe, XAML_CLASS_IMAGE, RuntimeClass_Windows_UI_Xaml_Controls_Image, &img_hooks, NULL );
    im->IImage_iface.lpVtbl = &img_vtbl;
    im->IImage2_iface.lpVtbl = &img2_vtbl;
    im->IImage3_iface.lpVtbl = &img3_vtbl;
    im->stretch = Stretch_Uniform;
    xaml_event_list_init( &im->ev_failed );
    xaml_event_list_init( &im->ev_opened );
    *o = (IInspectable *)&im->IImage_iface;
    return S_OK;
}
static const IActivationFactoryVtbl imgf_vtbl =
{ imgf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, imgf_ActivateInstance };
DEFINE_IINSPECTABLE( imgf_st, IImageStatics, struct img_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( imgf_st, IImageStatics, RuntimeClass_Windows_UI_Xaml_Controls_Image, Source, FALSE )
XAML_DEFINE_DP_GETTER( imgf_st, IImageStatics, RuntimeClass_Windows_UI_Xaml_Controls_Image, Stretch, FALSE )
XAML_DEFINE_DP_GETTER( imgf_st, IImageStatics, RuntimeClass_Windows_UI_Xaml_Controls_Image, NineGrid, FALSE )
XAML_DEFINE_DP_GETTER( imgf_st, IImageStatics, RuntimeClass_Windows_UI_Xaml_Controls_Image, PlayToSource, FALSE )
static const IImageStaticsVtbl imgf_st_vtbl =
{ imgf_st_QueryInterface, imgf_st_AddRef, imgf_st_Release, imgf_st_GetIids, imgf_st_GetRuntimeClassName, imgf_st_GetTrustLevel, imgf_st_get_SourceProperty, imgf_st_get_StretchProperty, imgf_st_get_NineGridProperty, imgf_st_get_PlayToSourceProperty };
static struct img_factory imgf_inst = { { &imgf_vtbl }, { &imgf_st_vtbl } };

/* ============================================================================
 * IconElement, FontIcon, SymbolIcon, PathIcon, BitmapIcon
 * & IconSource, FontIconSource, SymbolIconSource, PathIconSource, BitmapIconSource
 * ============================================================================ */
DEFINE_XAML_IINSPECTABLE( ie, IIconElement, struct xaml_icon_element, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( ie, IIconElement, struct xaml_icon_element, Foreground, foreground, IBrush )
static const IIconElementVtbl ie_vtbl =
{ ie_QueryInterface, ie_AddRef, ie_Release, ie_GetIids, ie_GetRuntimeClassName, ie_GetTrustLevel, ie_get_Foreground, ie_put_Foreground };
static HRESULT ie_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_icon_element *e = CONTAINING_RECORD( o, struct xaml_icon_element, fe.ui.obj ); if (IsEqualGUID( r, &IID_IIconElement )) { *out = &e->IIconElement_iface; return S_OK; } return E_NOINTERFACE; }
static void ie_destroy( struct xaml_object *o )
{ struct xaml_icon_element *e = CONTAINING_RECORD( o, struct xaml_icon_element, fe.ui.obj ); if (e->foreground) IBrush_Release( e->foreground ); }
static HRESULT ie_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    desired->Width = isfinite( avail.Width ) && avail.Width < 16.0f ? avail.Width : 16.0f;
    desired->Height = isfinite( avail.Height ) && avail.Height < 16.0f ? avail.Height : 16.0f;
    return S_OK;
}
static HRESULT ie_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_icon_element *e = CONTAINING_RECORD( o, struct xaml_icon_element, fe.ui.obj );
    if (!wcscmp( name, L"Foreground" ))
    {
        IBrush *b = NULL;
        if (SUCCEEDED(xaml_unbox_brush( val, &b )))
        {
            xaml_replace_iface( (void **)&e->foreground, b );
            if (b) IBrush_Release( b );
            xaml_uielement_invalidate_visual( &e->fe.ui );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_icon_element_hooks = { &xaml_frameworkelement_hooks, ie_qi, ie_destroy, ie_measure, NULL, NULL, NULL, NULL, NULL, ie_set_prop };
void xaml_icon_element_init( struct xaml_icon_element *e, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_frameworkelement_init( &e->fe, cid, cls, h ? h : &xaml_icon_element_hooks, outer );
    e->IIconElement_iface.lpVtbl = &ie_vtbl;
}
struct ie_factory { IActivationFactory IActivationFactory_iface; IIconElementFactory IIconElementFactory_iface; IIconElementStatics IIconElementStatics_iface; };
static inline struct ie_factory *ief_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ie_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ief_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ie_factory *f = ief_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IIconElementFactory )) { *o = &f->IIconElementFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IIconElementStatics )) { *o = &f->IIconElementStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl ief_vtbl =
{ ief_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( ief_cf, IIconElementFactory, struct ie_factory, IActivationFactory_iface )
static const IIconElementFactoryVtbl ief_cf_vtbl =
{ ief_cf_QueryInterface, ief_cf_AddRef, ief_cf_Release, ief_cf_GetIids, ief_cf_GetRuntimeClassName, ief_cf_GetTrustLevel };
DEFINE_IINSPECTABLE( ief_st, IIconElementStatics, struct ie_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ief_st, IIconElementStatics, RuntimeClass_Windows_UI_Xaml_Controls_IconElement, Foreground, FALSE )
static const IIconElementStaticsVtbl ief_st_vtbl =
{ ief_st_QueryInterface, ief_st_AddRef, ief_st_Release, ief_st_GetIids, ief_st_GetRuntimeClassName, ief_st_GetTrustLevel, ief_st_get_ForegroundProperty };
static struct ie_factory ief_inst = { { &ief_vtbl }, { &ief_cf_vtbl }, { &ief_st_vtbl } };

/* FontIcon */
struct xaml_font_icon
{
    struct xaml_icon_element ie;
    IFontIcon IFontIcon_iface;
    IFontIcon2 IFontIcon2_iface;
    IFontIcon3 IFontIcon3_iface;
    HSTRING glyph;
    DOUBLE font_size;
    IFontFamily *font_family;
    FontWeight font_weight;
    FontStyle font_style;
    boolean text_scale;
    boolean mirrored;
};
DEFINE_XAML_IINSPECTABLE( fi, IFontIcon, struct xaml_font_icon, &impl->ie.fe.ui.obj )
XAML_DEFINE_HSTR_PROP( fi, IFontIcon, struct xaml_font_icon, Glyph, glyph )
XAML_DEFINE_VAL_PROP( fi, IFontIcon, struct xaml_font_icon, FontSize, font_size, DOUBLE )
XAML_DEFINE_IFACE_PROP( fi, IFontIcon, struct xaml_font_icon, FontFamily, font_family, IFontFamily )
XAML_DEFINE_VAL_PROP( fi, IFontIcon, struct xaml_font_icon, FontWeight, font_weight, FontWeight )
XAML_DEFINE_VAL_PROP( fi, IFontIcon, struct xaml_font_icon, FontStyle, font_style, FontStyle )
static const IFontIconVtbl fi_vtbl =
{ fi_QueryInterface, fi_AddRef, fi_Release, fi_GetIids, fi_GetRuntimeClassName, fi_GetTrustLevel, fi_get_Glyph, fi_put_Glyph, fi_get_FontSize, fi_put_FontSize, fi_get_FontFamily, fi_put_FontFamily, fi_get_FontWeight, fi_put_FontWeight, fi_get_FontStyle, fi_put_FontStyle };
DEFINE_XAML_IINSPECTABLE( fi2, IFontIcon2, struct xaml_font_icon, &impl->ie.fe.ui.obj )
XAML_DEFINE_VAL_PROP( fi2, IFontIcon2, struct xaml_font_icon, IsTextScaleFactorEnabled, text_scale, boolean )
static const IFontIcon2Vtbl fi2_vtbl =
{ fi2_QueryInterface, fi2_AddRef, fi2_Release, fi2_GetIids, fi2_GetRuntimeClassName, fi2_GetTrustLevel, fi2_get_IsTextScaleFactorEnabled, fi2_put_IsTextScaleFactorEnabled };
DEFINE_XAML_IINSPECTABLE( fi3, IFontIcon3, struct xaml_font_icon, &impl->ie.fe.ui.obj )
XAML_DEFINE_VAL_PROP( fi3, IFontIcon3, struct xaml_font_icon, MirroredWhenRightToLeft, mirrored, boolean )
static const IFontIcon3Vtbl fi3_vtbl =
{ fi3_QueryInterface, fi3_AddRef, fi3_Release, fi3_GetIids, fi3_GetRuntimeClassName, fi3_GetTrustLevel, fi3_get_MirroredWhenRightToLeft, fi3_put_MirroredWhenRightToLeft };
static HRESULT fi_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_font_icon *f = CONTAINING_RECORD( o, struct xaml_font_icon, ie.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IFontIcon ))  { *out = &f->IFontIcon_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontIcon2 )) { *out = &f->IFontIcon2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontIcon3 )) { *out = &f->IFontIcon3_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void fi_destroy( struct xaml_object *o )
{
    struct xaml_font_icon *f = CONTAINING_RECORD( o, struct xaml_font_icon, ie.fe.ui.obj );
    if (f->glyph) WindowsDeleteString( f->glyph );
    if (f->font_family) IFontFamily_Release( f->font_family );
}
static HRESULT fi_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_font_icon *f = CONTAINING_RECORD( o, struct xaml_font_icon, ie.fe.ui.obj );
    if (!wcscmp( name, L"Glyph" ))
    { HSTRING s = NULL; if (SUCCEEDED(xaml_unbox_string( val, &s ))) { xaml_replace_hstring( &f->glyph, s ); WindowsDeleteString( s ); xaml_uielement_invalidate_visual( &f->ie.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"FontSize" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { f->font_size = d; xaml_uielement_invalidate_measure( &f->ie.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"FontFamily" ))
    {
        IFontFamily *ff = NULL;
        if (SUCCEEDED(xaml_unbox_font_family( val, &ff )))
        {
            xaml_replace_iface( (void **)&f->font_family, ff );
            if (ff) IFontFamily_Release( ff );
            xaml_uielement_invalidate_visual( &f->ie.fe.ui );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"FontWeight" ))
    { FontWeight fw; if (SUCCEEDED(xaml_unbox_font_weight( val, &fw ))) { f->font_weight = fw; xaml_uielement_invalidate_visual( &f->ie.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"FontStyle" ))
    { FontStyle fs; if (SUCCEEDED(xaml_unbox_font_style( val, &fs ))) { f->font_style = fs; xaml_uielement_invalidate_visual( &f->ie.fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"IsTextScaleFactorEnabled" ))
    { boolean b; if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { f->text_scale = b; return S_OK; } }
    else if (!wcscmp( name, L"MirroredWhenRightToLeft" ))
    { boolean b; if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { f->mirrored = b; return S_OK; } }
    return E_NOTIMPL;
}
static HRESULT fi_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_font_icon *f = CONTAINING_RECORD( o, struct xaml_font_icon, ie.fe.ui.obj );
    if (!wcscmp( name, L"Glyph" )) return xaml_box_hstring( f->glyph, val );
    if (!wcscmp( name, L"FontSize" )) return xaml_box_double( f->font_size, val );
    if (!wcscmp( name, L"FontFamily" )) return xaml_return_iface( f->font_family, (void **)val );
    if (!wcscmp( name, L"FontWeight" )) return xaml_box_int32( (INT32)f->font_weight.Weight, val );
    if (!wcscmp( name, L"FontStyle" )) return xaml_box_int32( (INT32)f->font_style, val );
    return E_NOTIMPL;
}
static HRESULT fi_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_font_icon *f = CONTAINING_RECORD( elem, struct xaml_font_icon, ie.fe.ui );
    FLOAT sz = (f->font_size > 0.0 && !isnan( f->font_size )) ? (FLOAT)f->font_size : 20.0f;
    desired->Width = isfinite( avail.Width ) && avail.Width < sz ? avail.Width : sz;
    desired->Height = isfinite( avail.Height ) && avail.Height < sz ? avail.Height : sz;
    return S_OK;
}
static const struct xaml_vtable_hooks fi_hooks = { &xaml_icon_element_hooks, fi_qi, fi_destroy, fi_measure, NULL, NULL, NULL, NULL, NULL, fi_set_prop, fi_get_prop };
struct fi_factory { IActivationFactory IActivationFactory_iface; IFontIconFactory IFontIconFactory_iface; IFontIconStatics IFontIconStatics_iface; IFontIconStatics2 IFontIconStatics2_iface; IFontIconStatics3 IFontIconStatics3_iface; };
static inline struct fi_factory *fif_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fi_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fif_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct fi_factory *f = fif_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontIconFactory ))  { *o = &f->IFontIconFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontIconStatics ))  { *o = &f->IFontIconStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontIconStatics2 )) { *o = &f->IFontIconStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontIconStatics3 )) { *o = &f->IFontIconStatics3_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT fi_create( IInspectable *outer, IInspectable **inner, IFontIcon **out )
{
    struct xaml_font_icon *f = calloc( 1, sizeof(*f) );
    HSTRING def_ff = NULL;
    if (!f) return E_OUTOFMEMORY;
    xaml_icon_element_init( &f->ie, XAML_CLASS_FONT_ICON, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, &fi_hooks, outer );
    f->IFontIcon_iface.lpVtbl = &fi_vtbl; f->IFontIcon2_iface.lpVtbl = &fi2_vtbl; f->IFontIcon3_iface.lpVtbl = &fi3_vtbl;
    f->font_size = 20.0; f->font_weight.Weight = 400; f->text_scale = TRUE;
    if (SUCCEEDED(WindowsCreateString( L"Segoe Fluent Icons, Segoe MDL2 Assets", 37, &def_ff )) && def_ff)
    {
        xaml_media_create_font_family( def_ff, NULL, NULL, &f->font_family );
        WindowsDeleteString( def_ff );
    }
    if (inner) { *inner = &f->ie.fe.ui.obj.inner_inspectable; *out = &f->IFontIcon_iface; IInspectable_AddRef( f->ie.fe.ui.obj.outer ); }
    else *out = &f->IFontIcon_iface;
    return S_OK;
}
static HRESULT WINAPI fif_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return fi_create( NULL, NULL, (IFontIcon **)o ); }
static const IActivationFactoryVtbl fif_vtbl =
{ fif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, fif_ActivateInstance };
DEFINE_IINSPECTABLE( fif_cf, IFontIconFactory, struct fi_factory, IActivationFactory_iface )
static HRESULT WINAPI fif_CreateInstance( IFontIconFactory *i, IInspectable *outer, IInspectable **inner, IFontIcon **out ) { return fi_create( outer, inner, out ); }
static const IFontIconFactoryVtbl fif_cf_vtbl =
{ fif_cf_QueryInterface, fif_cf_AddRef, fif_cf_Release, fif_cf_GetIids, fif_cf_GetRuntimeClassName, fif_cf_GetTrustLevel, fif_CreateInstance };
DEFINE_IINSPECTABLE( fif_st, IFontIconStatics, struct fi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fif_st, IFontIconStatics, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, Glyph, FALSE )
XAML_DEFINE_DP_GETTER( fif_st, IFontIconStatics, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, FontSize, FALSE )
XAML_DEFINE_DP_GETTER( fif_st, IFontIconStatics, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, FontFamily, FALSE )
XAML_DEFINE_DP_GETTER( fif_st, IFontIconStatics, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, FontWeight, FALSE )
XAML_DEFINE_DP_GETTER( fif_st, IFontIconStatics, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, FontStyle, FALSE )
static const IFontIconStaticsVtbl fif_st_vtbl =
{ fif_st_QueryInterface, fif_st_AddRef, fif_st_Release, fif_st_GetIids, fif_st_GetRuntimeClassName, fif_st_GetTrustLevel, fif_st_get_GlyphProperty, fif_st_get_FontSizeProperty, fif_st_get_FontFamilyProperty, fif_st_get_FontWeightProperty, fif_st_get_FontStyleProperty };
DEFINE_IINSPECTABLE( fif_st2, IFontIconStatics2, struct fi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fif_st2, IFontIconStatics2, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, IsTextScaleFactorEnabled, FALSE )
static const IFontIconStatics2Vtbl fif_st2_vtbl =
{ fif_st2_QueryInterface, fif_st2_AddRef, fif_st2_Release, fif_st2_GetIids, fif_st2_GetRuntimeClassName, fif_st2_GetTrustLevel, fif_st2_get_IsTextScaleFactorEnabledProperty };
DEFINE_IINSPECTABLE( fif_st3, IFontIconStatics3, struct fi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fif_st3, IFontIconStatics3, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon, MirroredWhenRightToLeft, FALSE )
static const IFontIconStatics3Vtbl fif_st3_vtbl =
{ fif_st3_QueryInterface, fif_st3_AddRef, fif_st3_Release, fif_st3_GetIids, fif_st3_GetRuntimeClassName, fif_st3_GetTrustLevel, fif_st3_get_MirroredWhenRightToLeftProperty };
static struct fi_factory fif_inst = { { &fif_vtbl }, { &fif_cf_vtbl }, { &fif_st_vtbl }, { &fif_st2_vtbl }, { &fif_st3_vtbl } };

/* SymbolIcon, PathIcon, BitmapIcon */
struct xaml_symbol_icon { struct xaml_icon_element ie; ISymbolIcon ISymbolIcon_iface; Symbol symbol; };
DEFINE_XAML_IINSPECTABLE( syi, ISymbolIcon, struct xaml_symbol_icon, &impl->ie.fe.ui.obj )
XAML_DEFINE_VAL_PROP( syi, ISymbolIcon, struct xaml_symbol_icon, Symbol, symbol, Symbol )
static const ISymbolIconVtbl syi_vtbl = { syi_QueryInterface, syi_AddRef, syi_Release, syi_GetIids, syi_GetRuntimeClassName, syi_GetTrustLevel, syi_get_Symbol, syi_put_Symbol };
static HRESULT syi_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_symbol_icon *s = CONTAINING_RECORD( o, struct xaml_symbol_icon, ie.fe.ui.obj ); if (IsEqualGUID( r, &IID_ISymbolIcon )) { *out = &s->ISymbolIcon_iface; return S_OK; } return E_NOINTERFACE; }
static BOOL parse_symbol_name( const WCHAR *name, Symbol *out )
{
    static const struct { const WCHAR *name; Symbol sym; } map[] =
    {
        { L"Previous", 0xE100 }, { L"Next", 0xE101 }, { L"Play", 0xE102 }, { L"Pause", 0xE103 },
        { L"Edit", 0xE104 }, { L"Save", 0xE105 }, { L"Clear", 0xE106 }, { L"Delete", 0xE107 },
        { L"Remove", 0xE108 }, { L"Add", 0xE109 }, { L"Cancel", 0xE10A }, { L"Accept", 0xE10B },
        { L"More", 0xE10C }, { L"Redo", 0xE10D }, { L"Undo", 0xE10E }, { L"Home", 0xE10F },
        { L"Up", 0xE110 }, { L"Forward", 0xE111 }, { L"Back", 0xE112 }, { L"Favorite", 0xE113 },
        { L"Camera", 0xE114 }, { L"Setting", 0xE115 }, { L"Video", 0xE116 }, { L"Sync", 0xE117 },
        { L"Download", 0xE118 }, { L"Mail", 0xE119 }, { L"Find", 0xE11A }, { L"Help", 0xE11B },
        { L"Upload", 0xE11C }, { L"Refresh", 0xE149 }, { L"Pin", 0xE141 }, { L"UnPin", 0xE196 },
        { L"Shop", 0xE14D }, { L"Contact", 0xE13D }, { L"Account", 0xE168 }, { L"Library", 0xE1D3 },
        { L"AllApps", 0xE179 }, { L"List", 0xE14C }, { L"Filter", 0xE16E }, { L"Sort", 0xE174 },
        { L"Manage", 0xE178 }, { L"Zoom", 0xE1A3 }, { L"Copy", 0xE16F }, { L"Paste", 0xE16D },
        { L"Link", 0xE167 }, { L"Share", 0xE72D }, { L"OpenInNewWindow", 0xE17C },
        { L"ClosePane", 0xE126 }, { L"OpenPane", 0xE127 }, { L"GlobalNavigationButton", 0xE700 },
        { L"Volume", 0xE15D }, { L"Mute", 0xE198 }, { L"OutlineStar", 0xE1CE }, { L"SolidStar", 0xE1CF },
        { L"ViewAll", 0xE138 }, { L"Page", 0xE160 }, { L"Document", 0xE130 }, { L"Folder", 0xE188 },
        { L"Permissions", 0xE192 }, { L"Tag", 0xE1CB }, { L"World", 0xE128 }, { L"ShowResults", 0xE15C },
        { L"Send", 0xE122 }, { L"Switch", 0xE13C }, { L"OtherUser", 0xE1A6 }, { L"Admin", 0xE1A7 },
    };
    size_t k;
    if (!name || !*name) return FALSE;
    for (k = 0; k < ARRAY_SIZE( map ); k++)
    {
        if (!_wcsicmp( name, map[k].name )) { *out = map[k].sym; return TRUE; }
    }
    return FALSE;
}

static HRESULT syi_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_symbol_icon *s = CONTAINING_RECORD( o, struct xaml_symbol_icon, ie.fe.ui.obj );
    if (!wcscmp( name, L"Symbol" ))
    {
        INT32 i32;
        HSTRING hs = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { s->symbol = (Symbol)i32; xaml_uielement_invalidate_visual( &s->ie.fe.ui ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &hs )) && hs)
        {
            Symbol sym = 0;
            BOOL ok = parse_symbol_name( WindowsGetStringRawBuffer( hs, NULL ), &sym );
            WindowsDeleteString( hs );
            if (ok) { s->symbol = sym; xaml_uielement_invalidate_visual( &s->ie.fe.ui ); return S_OK; }
        }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks syi_hooks = { &xaml_icon_element_hooks, syi_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, syi_set_prop };
struct syi_factory { IActivationFactory IActivationFactory_iface; ISymbolIconFactory ISymbolIconFactory_iface; ISymbolIconStatics ISymbolIconStatics_iface; };
static inline struct syi_factory *syif_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct syi_factory, IActivationFactory_iface ); }
static HRESULT WINAPI syif_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct syi_factory *f = syif_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISymbolIconFactory )) { *o = &f->ISymbolIconFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISymbolIconStatics )) { *o = &f->ISymbolIconStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI syif_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_symbol_icon *s = calloc( 1, sizeof(*s) ); if (!s) return E_OUTOFMEMORY; xaml_icon_element_init( &s->ie, XAML_CLASS_SYMBOL_ICON, RuntimeClass_Windows_UI_Xaml_Controls_SymbolIcon, &syi_hooks, NULL ); s->ISymbolIcon_iface.lpVtbl = &syi_vtbl; *o = (IInspectable *)&s->ISymbolIcon_iface; return S_OK; }
static const IActivationFactoryVtbl syif_vtbl = { syif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, syif_ActivateInstance };
DEFINE_IINSPECTABLE( syif_cf, ISymbolIconFactory, struct syi_factory, IActivationFactory_iface )
static HRESULT WINAPI syif_cf_CreateWithSymbol( ISymbolIconFactory *i, Symbol sym, ISymbolIcon **out )
{
    struct xaml_symbol_icon *s;
    if (!out) return E_POINTER;
    s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_icon_element_init( &s->ie, XAML_CLASS_SYMBOL_ICON, RuntimeClass_Windows_UI_Xaml_Controls_SymbolIcon, &syi_hooks, NULL );
    s->ISymbolIcon_iface.lpVtbl = &syi_vtbl;
    s->symbol = sym;
    *out = &s->ISymbolIcon_iface;
    return S_OK;
}
static const ISymbolIconFactoryVtbl syif_cf_vtbl = { syif_cf_QueryInterface, syif_cf_AddRef, syif_cf_Release, syif_cf_GetIids, syif_cf_GetRuntimeClassName, syif_cf_GetTrustLevel, syif_cf_CreateWithSymbol };
DEFINE_IINSPECTABLE( syif_st, ISymbolIconStatics, struct syi_factory, IActivationFactory_iface )
static HRESULT WINAPI syif_st_get_SymbolProperty( ISymbolIconStatics *i, IDependencyProperty **v ) { return xaml_ctrl_return_dp( RuntimeClass_Windows_UI_Xaml_Controls_SymbolIcon, L"Symbol", FALSE, v ); }
static const ISymbolIconStaticsVtbl syif_st_vtbl = { syif_st_QueryInterface, syif_st_AddRef, syif_st_Release, syif_st_GetIids, syif_st_GetRuntimeClassName, syif_st_GetTrustLevel, syif_st_get_SymbolProperty };
static struct syi_factory syif_inst = { { &syif_vtbl }, { &syif_cf_vtbl }, { &syif_st_vtbl } };

struct xaml_path_icon { struct xaml_icon_element ie; IPathIcon IPathIcon_iface; IGeometry *data; };
DEFINE_XAML_IINSPECTABLE( pi, IPathIcon, struct xaml_path_icon, &impl->ie.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( pi, IPathIcon, struct xaml_path_icon, Data, data, IGeometry )
static const IPathIconVtbl pi_vtbl = { pi_QueryInterface, pi_AddRef, pi_Release, pi_GetIids, pi_GetRuntimeClassName, pi_GetTrustLevel, pi_get_Data, pi_put_Data };
static HRESULT pi_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_path_icon *p = CONTAINING_RECORD( o, struct xaml_path_icon, ie.fe.ui.obj ); if (IsEqualGUID( r, &IID_IPathIcon )) { *out = &p->IPathIcon_iface; return S_OK; } return E_NOINTERFACE; }
static void pi_destroy( struct xaml_object *o ) { struct xaml_path_icon *p = CONTAINING_RECORD( o, struct xaml_path_icon, ie.fe.ui.obj ); if (p->data) IGeometry_Release( p->data ); }
static HRESULT pi_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_path_icon *p = CONTAINING_RECORD( o, struct xaml_path_icon, ie.fe.ui.obj );
    if (!wcscmp( name, L"Data" ))
    {
        IGeometry *g = NULL;
        HSTRING s = NULL;
        if (!val) { xaml_replace_iface( (void **)&p->data, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IGeometry, (void **)&g )) && g)
        {
            xaml_replace_iface( (void **)&p->data, g );
            IGeometry_Release( g );
            xaml_uielement_invalidate_visual( &p->ie.fe.ui );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            struct xaml_dp *dp = xaml_ctrl_find_or_register_dp( RuntimeClass_Windows_UI_Xaml_Controls_PathIcon, L"Data", NULL, FALSE );
            if (dp) xaml_object_set_value( o, &dp->IDependencyProperty_iface, val );
            WindowsDeleteString( s );
            xaml_uielement_invalidate_visual( &p->ie.fe.ui );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks pi_hooks = { &xaml_icon_element_hooks, pi_qi, pi_destroy, NULL, NULL, NULL, NULL, NULL, NULL, pi_set_prop };
struct pi_factory { IActivationFactory IActivationFactory_iface; IPathIconFactory IPathIconFactory_iface; IPathIconStatics IPathIconStatics_iface; };
static inline struct pi_factory *pif_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pi_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pif_QI( IActivationFactory *i, REFIID r, void **o )
{ struct pi_factory *f = pif_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IPathIconFactory )) { *o = &f->IPathIconFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IPathIconStatics )) { *o = &f->IPathIconStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT pi_create( IInspectable *outer, IInspectable **inner, IPathIcon **out )
{ struct xaml_path_icon *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_icon_element_init( &p->ie, XAML_CLASS_PATH_ICON, RuntimeClass_Windows_UI_Xaml_Controls_PathIcon, &pi_hooks, outer ); p->IPathIcon_iface.lpVtbl = &pi_vtbl; if (inner) { *inner = &p->ie.fe.ui.obj.inner_inspectable; *out = &p->IPathIcon_iface; IInspectable_AddRef( p->ie.fe.ui.obj.outer ); } else *out = &p->IPathIcon_iface; return S_OK; }
static HRESULT WINAPI pif_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return pi_create( NULL, NULL, (IPathIcon **)o ); }
static const IActivationFactoryVtbl pif_vtbl = { pif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pif_ActivateInstance };
DEFINE_IINSPECTABLE( pif_cf, IPathIconFactory, struct pi_factory, IActivationFactory_iface )
static HRESULT WINAPI pif_CreateInstance( IPathIconFactory *i, IInspectable *outer, IInspectable **inner, IPathIcon **out ) { return pi_create( outer, inner, out ); }
static const IPathIconFactoryVtbl pif_cf_vtbl = { pif_cf_QueryInterface, pif_cf_AddRef, pif_cf_Release, pif_cf_GetIids, pif_cf_GetRuntimeClassName, pif_cf_GetTrustLevel, pif_CreateInstance };
DEFINE_IINSPECTABLE( pif_st, IPathIconStatics, struct pi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pif_st, IPathIconStatics, RuntimeClass_Windows_UI_Xaml_Controls_PathIcon, Data, FALSE )
static const IPathIconStaticsVtbl pif_st_vtbl = { pif_st_QueryInterface, pif_st_AddRef, pif_st_Release, pif_st_GetIids, pif_st_GetRuntimeClassName, pif_st_GetTrustLevel, pif_st_get_DataProperty };
static struct pi_factory pif_inst = { { &pif_vtbl }, { &pif_cf_vtbl }, { &pif_st_vtbl } };

struct xaml_bitmap_icon { struct xaml_icon_element ie; IBitmapIcon IBitmapIcon_iface; IBitmapIcon2 IBitmapIcon2_iface; IUriRuntimeClass *uri; boolean mono; };
DEFINE_XAML_IINSPECTABLE( bmi, IBitmapIcon, struct xaml_bitmap_icon, &impl->ie.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( bmi, IBitmapIcon, struct xaml_bitmap_icon, UriSource, uri, IUriRuntimeClass )
static const IBitmapIconVtbl bmi_vtbl = { bmi_QueryInterface, bmi_AddRef, bmi_Release, bmi_GetIids, bmi_GetRuntimeClassName, bmi_GetTrustLevel, bmi_get_UriSource, bmi_put_UriSource };
DEFINE_XAML_IINSPECTABLE( bmi2, IBitmapIcon2, struct xaml_bitmap_icon, &impl->ie.fe.ui.obj )
XAML_DEFINE_VAL_PROP( bmi2, IBitmapIcon2, struct xaml_bitmap_icon, ShowAsMonochrome, mono, boolean )
static const IBitmapIcon2Vtbl bmi2_vtbl = { bmi2_QueryInterface, bmi2_AddRef, bmi2_Release, bmi2_GetIids, bmi2_GetRuntimeClassName, bmi2_GetTrustLevel, bmi2_get_ShowAsMonochrome, bmi2_put_ShowAsMonochrome };
static HRESULT bmi_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_bitmap_icon *b = CONTAINING_RECORD( o, struct xaml_bitmap_icon, ie.fe.ui.obj ); if (IsEqualGUID( r, &IID_IBitmapIcon )) { *out = &b->IBitmapIcon_iface; return S_OK; } if (IsEqualGUID( r, &IID_IBitmapIcon2 )) { *out = &b->IBitmapIcon2_iface; return S_OK; } return E_NOINTERFACE; }
static void bmi_destroy( struct xaml_object *o ) { struct xaml_bitmap_icon *b = CONTAINING_RECORD( o, struct xaml_bitmap_icon, ie.fe.ui.obj ); if (b->uri) IUriRuntimeClass_Release( b->uri ); }
static HRESULT bmi_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_bitmap_icon *b = CONTAINING_RECORD( o, struct xaml_bitmap_icon, ie.fe.ui.obj );
    if (!wcscmp( name, L"UriSource" ))
    {
        IUriRuntimeClass *uri = NULL;
        if (SUCCEEDED(xaml_unbox_uri( val, &uri )))
        {
            xaml_replace_iface( (void **)&b->uri, uri );
            if (uri) IUriRuntimeClass_Release( uri );
            xaml_uielement_invalidate_visual( &b->ie.fe.ui );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"ShowAsMonochrome" ))
    {
        boolean m;
        if (SUCCEEDED(xaml_unbox_boolean( val, &m ))) { b->mono = m; xaml_uielement_invalidate_visual( &b->ie.fe.ui ); return S_OK; }
    }
    return E_NOTIMPL;
}
static HRESULT bmi_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_bitmap_icon *b = CONTAINING_RECORD( o, struct xaml_bitmap_icon, ie.fe.ui.obj );
    if (!wcscmp( name, L"UriSource" )) return xaml_return_iface( b->uri, (void **)val );
    if (!wcscmp( name, L"ShowAsMonochrome" )) return xaml_box_boolean( b->mono, val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks bmi_hooks = { &xaml_icon_element_hooks, bmi_qi, bmi_destroy, NULL, NULL, NULL, NULL, NULL, NULL, bmi_set_prop, bmi_get_prop };
struct bmi_factory { IActivationFactory IActivationFactory_iface; IBitmapIconFactory IBitmapIconFactory_iface; IBitmapIconStatics IBitmapIconStatics_iface; IBitmapIconStatics2 IBitmapIconStatics2_iface; };
static inline struct bmi_factory *bmif_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bmi_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bmif_QI( IActivationFactory *i, REFIID r, void **o )
{ struct bmi_factory *f = bmif_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IBitmapIconFactory )) { *o = &f->IBitmapIconFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IBitmapIconStatics )) { *o = &f->IBitmapIconStatics_iface; return S_OK; } if (IsEqualGUID( r, &IID_IBitmapIconStatics2 )) { *o = &f->IBitmapIconStatics2_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT bmi_create( IInspectable *outer, IInspectable **inner, IBitmapIcon **out )
{ struct xaml_bitmap_icon *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_icon_element_init( &b->ie, XAML_CLASS_BITMAP_ICON, RuntimeClass_Windows_UI_Xaml_Controls_BitmapIcon, &bmi_hooks, outer ); b->IBitmapIcon_iface.lpVtbl = &bmi_vtbl; b->IBitmapIcon2_iface.lpVtbl = &bmi2_vtbl; b->mono = TRUE; if (inner) { *inner = &b->ie.fe.ui.obj.inner_inspectable; *out = &b->IBitmapIcon_iface; IInspectable_AddRef( b->ie.fe.ui.obj.outer ); } else *out = &b->IBitmapIcon_iface; return S_OK; }
static HRESULT WINAPI bmif_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return bmi_create( NULL, NULL, (IBitmapIcon **)o ); }
static const IActivationFactoryVtbl bmif_vtbl = { bmif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, bmif_ActivateInstance };
DEFINE_IINSPECTABLE( bmif_cf, IBitmapIconFactory, struct bmi_factory, IActivationFactory_iface )
static HRESULT WINAPI bmif_CreateInstance( IBitmapIconFactory *i, IInspectable *outer, IInspectable **inner, IBitmapIcon **out ) { return bmi_create( outer, inner, out ); }
static const IBitmapIconFactoryVtbl bmif_cf_vtbl = { bmif_cf_QueryInterface, bmif_cf_AddRef, bmif_cf_Release, bmif_cf_GetIids, bmif_cf_GetRuntimeClassName, bmif_cf_GetTrustLevel, bmif_CreateInstance };
DEFINE_IINSPECTABLE( bmif_st, IBitmapIconStatics, struct bmi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( bmif_st, IBitmapIconStatics, RuntimeClass_Windows_UI_Xaml_Controls_BitmapIcon, UriSource, FALSE )
static const IBitmapIconStaticsVtbl bmif_st_vtbl = { bmif_st_QueryInterface, bmif_st_AddRef, bmif_st_Release, bmif_st_GetIids, bmif_st_GetRuntimeClassName, bmif_st_GetTrustLevel, bmif_st_get_UriSourceProperty };
DEFINE_IINSPECTABLE( bmif_st2, IBitmapIconStatics2, struct bmi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( bmif_st2, IBitmapIconStatics2, RuntimeClass_Windows_UI_Xaml_Controls_BitmapIcon, ShowAsMonochrome, FALSE )
static const IBitmapIconStatics2Vtbl bmif_st2_vtbl = { bmif_st2_QueryInterface, bmif_st2_AddRef, bmif_st2_Release, bmif_st2_GetIids, bmif_st2_GetRuntimeClassName, bmif_st2_GetTrustLevel, bmif_st2_get_ShowAsMonochromeProperty };
static struct bmi_factory bmif_inst = { { &bmif_vtbl }, { &bmif_cf_vtbl }, { &bmif_st_vtbl }, { &bmif_st2_vtbl } };

/* IconSource & Subclasses */
DEFINE_XAML_IINSPECTABLE( isrc, IIconSource, struct xaml_icon_source, &impl->obj )
XAML_DEFINE_IFACE_PROP( isrc, IIconSource, struct xaml_icon_source, Foreground, foreground, IBrush )
static const IIconSourceVtbl isrc_vtbl = { isrc_QueryInterface, isrc_AddRef, isrc_Release, isrc_GetIids, isrc_GetRuntimeClassName, isrc_GetTrustLevel, isrc_get_Foreground, isrc_put_Foreground };
static HRESULT isrc_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_icon_source *s = CONTAINING_RECORD( o, struct xaml_icon_source, obj ); if (IsEqualGUID( r, &IID_IIconSource )) { *out = &s->IIconSource_iface; return S_OK; } return E_NOINTERFACE; }
static void isrc_destroy( struct xaml_object *o ) { struct xaml_icon_source *s = CONTAINING_RECORD( o, struct xaml_icon_source, obj ); if (s->foreground) IBrush_Release( s->foreground ); }
static HRESULT isrc_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_icon_source *s = CONTAINING_RECORD( o, struct xaml_icon_source, obj );
    if (!wcscmp( name, L"Foreground" ))
    {
        IBrush *b = NULL;
        if (SUCCEEDED(xaml_unbox_brush( val, &b )))
        {
            xaml_replace_iface( (void **)&s->foreground, b );
            if (b) IBrush_Release( b );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT isrc_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_icon_source *s = CONTAINING_RECORD( o, struct xaml_icon_source, obj );
    if (!wcscmp( name, L"Foreground" )) return xaml_return_iface( s->foreground, (void **)val );
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_icon_source_hooks = { &xaml_dependency_object_hooks, isrc_qi, isrc_destroy, NULL, NULL, NULL, NULL, NULL, NULL, isrc_set_prop, isrc_get_prop };
void xaml_icon_source_init( struct xaml_icon_source *s, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{ xaml_object_init( &s->obj, cid, cls, h ? h : &xaml_icon_source_hooks, outer ); s->IIconSource_iface.lpVtbl = &isrc_vtbl; }

struct isrc_factory { IActivationFactory IActivationFactory_iface; IIconSourceFactory IIconSourceFactory_iface; IIconSourceStatics IIconSourceStatics_iface; };
static inline struct isrc_factory *isrcf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct isrc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI isrcf_QI( IActivationFactory *i, REFIID r, void **o )
{ struct isrc_factory *f = isrcf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IIconSourceFactory )) { *o = &f->IIconSourceFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IIconSourceStatics )) { *o = &f->IIconSourceStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static const IActivationFactoryVtbl isrcf_vtbl = { isrcf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( isrcf_cf, IIconSourceFactory, struct isrc_factory, IActivationFactory_iface )
static const IIconSourceFactoryVtbl isrcf_cf_vtbl = { isrcf_cf_QueryInterface, isrcf_cf_AddRef, isrcf_cf_Release, isrcf_cf_GetIids, isrcf_cf_GetRuntimeClassName, isrcf_cf_GetTrustLevel };
DEFINE_IINSPECTABLE( isrcf_st, IIconSourceStatics, struct isrc_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( isrcf_st, IIconSourceStatics, RuntimeClass_Windows_UI_Xaml_Controls_IconSource, Foreground, FALSE )
static const IIconSourceStaticsVtbl isrcf_st_vtbl = { isrcf_st_QueryInterface, isrcf_st_AddRef, isrcf_st_Release, isrcf_st_GetIids, isrcf_st_GetRuntimeClassName, isrcf_st_GetTrustLevel, isrcf_st_get_ForegroundProperty };
static struct isrc_factory isrcf_inst = { { &isrcf_vtbl }, { &isrcf_cf_vtbl }, { &isrcf_st_vtbl } };

/* FontIconSource, SymbolIconSource, PathIconSource, BitmapIconSource */
struct xaml_fis { struct xaml_icon_source base; IFontIconSource IFontIconSource_iface; HSTRING glyph; DOUBLE font_size; IFontFamily *font_family; };
DEFINE_XAML_IINSPECTABLE( fis, IFontIconSource, struct xaml_fis, &impl->base.obj )
XAML_DEFINE_HSTR_PROP( fis, IFontIconSource, struct xaml_fis, Glyph, glyph )
XAML_DEFINE_VAL_PROP( fis, IFontIconSource, struct xaml_fis, FontSize, font_size, DOUBLE )
XAML_DEFINE_IFACE_PROP( fis, IFontIconSource, struct xaml_fis, FontFamily, font_family, IFontFamily )
static const IFontIconSourceVtbl fis_vtbl = { fis_QueryInterface, fis_AddRef, fis_Release, fis_GetIids, fis_GetRuntimeClassName, fis_GetTrustLevel, fis_get_Glyph, fis_put_Glyph, fis_get_FontSize, fis_put_FontSize, fis_get_FontFamily, fis_put_FontFamily };
static HRESULT fis_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_fis *f = CONTAINING_RECORD( o, struct xaml_fis, base.obj ); if (IsEqualGUID( r, &IID_IFontIconSource )) { *out = &f->IFontIconSource_iface; return S_OK; } return E_NOINTERFACE; }
static void fis_destroy( struct xaml_object *o ) { struct xaml_fis *f = CONTAINING_RECORD( o, struct xaml_fis, base.obj ); if (f->glyph) WindowsDeleteString( f->glyph ); if (f->font_family) IFontFamily_Release( f->font_family ); }
static HRESULT fis_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_fis *f = CONTAINING_RECORD( o, struct xaml_fis, base.obj );
    if (!wcscmp( name, L"Glyph" ))
    { HSTRING s = NULL; if (SUCCEEDED(xaml_unbox_string( val, &s ))) { xaml_replace_hstring( &f->glyph, s ); WindowsDeleteString( s ); return S_OK; } }
    else if (!wcscmp( name, L"FontSize" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { f->font_size = d; return S_OK; } }
    else if (!wcscmp( name, L"FontFamily" ))
    { IFontFamily *ff = NULL; if (SUCCEEDED(xaml_unbox_font_family( val, &ff ))) { xaml_replace_iface( (void **)&f->font_family, ff ); if (ff) IFontFamily_Release( ff ); return S_OK; } }
    return E_NOTIMPL;
}
static HRESULT fis_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_fis *f = CONTAINING_RECORD( o, struct xaml_fis, base.obj );
    if (!wcscmp( name, L"Glyph" )) return xaml_box_hstring( f->glyph, val );
    if (!wcscmp( name, L"FontSize" )) return xaml_box_double( f->font_size, val );
    if (!wcscmp( name, L"FontFamily" )) return xaml_return_iface( f->font_family, (void **)val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks fis_hooks = { &xaml_icon_source_hooks, fis_qi, fis_destroy, NULL, NULL, NULL, NULL, NULL, NULL, fis_set_prop, fis_get_prop };
struct fis_factory { IActivationFactory IActivationFactory_iface; IFontIconSourceFactory IFontIconSourceFactory_iface; };
static inline struct fis_factory *fisf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fis_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fisf_QI( IActivationFactory *i, REFIID r, void **o ) { struct fis_factory *f = fisf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IFontIconSourceFactory )) { *o = &f->IFontIconSourceFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT fis_create( IInspectable *outer, IInspectable **inner, IFontIconSource **out )
{ struct xaml_fis *f = calloc( 1, sizeof(*f) ); if (!f) return E_OUTOFMEMORY; xaml_icon_source_init( &f->base, XAML_CLASS_FONT_ICON_SOURCE, RuntimeClass_Windows_UI_Xaml_Controls_FontIconSource, &fis_hooks, outer ); f->IFontIconSource_iface.lpVtbl = &fis_vtbl; f->font_size = 20.0; if (inner) { *inner = &f->base.obj.inner_inspectable; *out = &f->IFontIconSource_iface; IInspectable_AddRef( f->base.obj.outer ); } else *out = &f->IFontIconSource_iface; return S_OK; }
static HRESULT WINAPI fisf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return fis_create( NULL, NULL, (IFontIconSource **)o ); }
static const IActivationFactoryVtbl fisf_vtbl = { fisf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, fisf_ActivateInstance };
DEFINE_IINSPECTABLE( fisf_cf, IFontIconSourceFactory, struct fis_factory, IActivationFactory_iface )
static HRESULT WINAPI fisf_CreateInstance( IFontIconSourceFactory *i, IInspectable *outer, IInspectable **inner, IFontIconSource **out ) { return fis_create( outer, inner, out ); }
static const IFontIconSourceFactoryVtbl fisf_cf_vtbl = { fisf_cf_QueryInterface, fisf_cf_AddRef, fisf_cf_Release, fisf_cf_GetIids, fisf_cf_GetRuntimeClassName, fisf_cf_GetTrustLevel, fisf_CreateInstance };
static struct fis_factory fisf_inst = { { &fisf_vtbl }, { &fisf_cf_vtbl } };

struct xaml_sis { struct xaml_icon_source base; ISymbolIconSource ISymbolIconSource_iface; Symbol symbol; };
DEFINE_XAML_IINSPECTABLE( sis, ISymbolIconSource, struct xaml_sis, &impl->base.obj )
XAML_DEFINE_VAL_PROP( sis, ISymbolIconSource, struct xaml_sis, Symbol, symbol, Symbol )
static const ISymbolIconSourceVtbl sis_vtbl = { sis_QueryInterface, sis_AddRef, sis_Release, sis_GetIids, sis_GetRuntimeClassName, sis_GetTrustLevel, sis_get_Symbol, sis_put_Symbol };
static HRESULT sis_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_sis *s = CONTAINING_RECORD( o, struct xaml_sis, base.obj ); if (IsEqualGUID( r, &IID_ISymbolIconSource )) { *out = &s->ISymbolIconSource_iface; return S_OK; } return E_NOINTERFACE; }
static HRESULT sis_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_sis *s = CONTAINING_RECORD( o, struct xaml_sis, base.obj );
    if (!wcscmp( name, L"Symbol" ))
    {
        INT32 i32; HSTRING hs = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { s->symbol = (Symbol)i32; return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &hs )) && hs)
        {
            Symbol sym = 0;
            BOOL ok = parse_symbol_name( WindowsGetStringRawBuffer( hs, NULL ), &sym );
            WindowsDeleteString( hs );
            if (ok) { s->symbol = sym; return S_OK; }
        }
    }
    return E_NOTIMPL;
}
static HRESULT sis_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_sis *s = CONTAINING_RECORD( o, struct xaml_sis, base.obj );
    if (!wcscmp( name, L"Symbol" )) return xaml_box_int32( (INT32)s->symbol, val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks sis_hooks = { &xaml_icon_source_hooks, sis_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, sis_set_prop, sis_get_prop };
struct sis_factory { IActivationFactory IActivationFactory_iface; ISymbolIconSourceFactory ISymbolIconSourceFactory_iface; };
static inline struct sis_factory *sisf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sis_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sisf_QI( IActivationFactory *i, REFIID r, void **o ) { struct sis_factory *f = sisf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ISymbolIconSourceFactory )) { *o = &f->ISymbolIconSourceFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT sis_create( IInspectable *outer, IInspectable **inner, ISymbolIconSource **out )
{ struct xaml_sis *s = calloc( 1, sizeof(*s) ); if (!s) return E_OUTOFMEMORY; xaml_icon_source_init( &s->base, XAML_CLASS_SYMBOL_ICON_SOURCE, RuntimeClass_Windows_UI_Xaml_Controls_SymbolIconSource, &sis_hooks, outer ); s->ISymbolIconSource_iface.lpVtbl = &sis_vtbl; if (inner) { *inner = &s->base.obj.inner_inspectable; *out = &s->ISymbolIconSource_iface; IInspectable_AddRef( s->base.obj.outer ); } else *out = &s->ISymbolIconSource_iface; return S_OK; }
static HRESULT WINAPI sisf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return sis_create( NULL, NULL, (ISymbolIconSource **)o ); }
static const IActivationFactoryVtbl sisf_vtbl = { sisf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, sisf_ActivateInstance };
DEFINE_IINSPECTABLE( sisf_cf, ISymbolIconSourceFactory, struct sis_factory, IActivationFactory_iface )
static HRESULT WINAPI sisf_CreateInstance( ISymbolIconSourceFactory *i, IInspectable *outer, IInspectable **inner, ISymbolIconSource **out ) { return sis_create( outer, inner, out ); }
static const ISymbolIconSourceFactoryVtbl sisf_cf_vtbl = { sisf_cf_QueryInterface, sisf_cf_AddRef, sisf_cf_Release, sisf_cf_GetIids, sisf_cf_GetRuntimeClassName, sisf_cf_GetTrustLevel, sisf_CreateInstance };
static struct sis_factory sisf_inst = { { &sisf_vtbl }, { &sisf_cf_vtbl } };

struct xaml_pis { struct xaml_icon_source base; IPathIconSource IPathIconSource_iface; IGeometry *data; };
DEFINE_XAML_IINSPECTABLE( pis, IPathIconSource, struct xaml_pis, &impl->base.obj )
XAML_DEFINE_IFACE_PROP( pis, IPathIconSource, struct xaml_pis, Data, data, IGeometry )
static const IPathIconSourceVtbl pis_vtbl = { pis_QueryInterface, pis_AddRef, pis_Release, pis_GetIids, pis_GetRuntimeClassName, pis_GetTrustLevel, pis_get_Data, pis_put_Data };
static HRESULT pis_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_pis *p = CONTAINING_RECORD( o, struct xaml_pis, base.obj ); if (IsEqualGUID( r, &IID_IPathIconSource )) { *out = &p->IPathIconSource_iface; return S_OK; } return E_NOINTERFACE; }
static void pis_destroy( struct xaml_object *o ) { struct xaml_pis *p = CONTAINING_RECORD( o, struct xaml_pis, base.obj ); if (p->data) IGeometry_Release( p->data ); }
static HRESULT pis_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_pis *p = CONTAINING_RECORD( o, struct xaml_pis, base.obj );
    if (!wcscmp( name, L"Data" ))
    {
        IGeometry *g = NULL;
        if (!val) { xaml_replace_iface( (void **)&p->data, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IGeometry, (void **)&g )) && g)
        { xaml_replace_iface( (void **)&p->data, g ); IGeometry_Release( g ); return S_OK; }
    }
    return E_NOTIMPL;
}
static HRESULT pis_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_pis *p = CONTAINING_RECORD( o, struct xaml_pis, base.obj );
    if (!wcscmp( name, L"Data" )) return xaml_return_iface( p->data, (void **)val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks pis_hooks = { &xaml_icon_source_hooks, pis_qi, pis_destroy, NULL, NULL, NULL, NULL, NULL, NULL, pis_set_prop, pis_get_prop };
struct pis_factory { IActivationFactory IActivationFactory_iface; IPathIconSourceFactory IPathIconSourceFactory_iface; };
static inline struct pis_factory *pisf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pis_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pisf_QI( IActivationFactory *i, REFIID r, void **o ) { struct pis_factory *f = pisf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IPathIconSourceFactory )) { *o = &f->IPathIconSourceFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT pis_create( IInspectable *outer, IInspectable **inner, IPathIconSource **out )
{ struct xaml_pis *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_icon_source_init( &p->base, XAML_CLASS_PATH_ICON_SOURCE, RuntimeClass_Windows_UI_Xaml_Controls_PathIconSource, &pis_hooks, outer ); p->IPathIconSource_iface.lpVtbl = &pis_vtbl; if (inner) { *inner = &p->base.obj.inner_inspectable; *out = &p->IPathIconSource_iface; IInspectable_AddRef( p->base.obj.outer ); } else *out = &p->IPathIconSource_iface; return S_OK; }
static HRESULT WINAPI pisf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return pis_create( NULL, NULL, (IPathIconSource **)o ); }
static const IActivationFactoryVtbl pisf_vtbl = { pisf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pisf_ActivateInstance };
DEFINE_IINSPECTABLE( pisf_cf, IPathIconSourceFactory, struct pis_factory, IActivationFactory_iface )
static HRESULT WINAPI pisf_CreateInstance( IPathIconSourceFactory *i, IInspectable *outer, IInspectable **inner, IPathIconSource **out ) { return pis_create( outer, inner, out ); }
static const IPathIconSourceFactoryVtbl pisf_cf_vtbl = { pisf_cf_QueryInterface, pisf_cf_AddRef, pisf_cf_Release, pisf_cf_GetIids, pisf_cf_GetRuntimeClassName, pisf_cf_GetTrustLevel, pisf_CreateInstance };
static struct pis_factory pisf_inst = { { &pisf_vtbl }, { &pisf_cf_vtbl } };

struct xaml_bis { struct xaml_icon_source base; IBitmapIconSource IBitmapIconSource_iface; IUriRuntimeClass *uri; boolean mono; };
DEFINE_XAML_IINSPECTABLE( bis, IBitmapIconSource, struct xaml_bis, &impl->base.obj )
XAML_DEFINE_IFACE_PROP( bis, IBitmapIconSource, struct xaml_bis, UriSource, uri, IUriRuntimeClass )
XAML_DEFINE_VAL_PROP( bis, IBitmapIconSource, struct xaml_bis, ShowAsMonochrome, mono, boolean )
static const IBitmapIconSourceVtbl bis_vtbl = { bis_QueryInterface, bis_AddRef, bis_Release, bis_GetIids, bis_GetRuntimeClassName, bis_GetTrustLevel, bis_get_UriSource, bis_put_UriSource, bis_get_ShowAsMonochrome, bis_put_ShowAsMonochrome };
static HRESULT bis_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_bis *b = CONTAINING_RECORD( o, struct xaml_bis, base.obj ); if (IsEqualGUID( r, &IID_IBitmapIconSource )) { *out = &b->IBitmapIconSource_iface; return S_OK; } return E_NOINTERFACE; }
static void bis_destroy( struct xaml_object *o ) { struct xaml_bis *b = CONTAINING_RECORD( o, struct xaml_bis, base.obj ); if (b->uri) IUriRuntimeClass_Release( b->uri ); }
static HRESULT bis_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_bis *b = CONTAINING_RECORD( o, struct xaml_bis, base.obj );
    if (!wcscmp( name, L"UriSource" ))
    { IUriRuntimeClass *uri = NULL; if (SUCCEEDED(xaml_unbox_uri( val, &uri ))) { xaml_replace_iface( (void **)&b->uri, uri ); if (uri) IUriRuntimeClass_Release( uri ); return S_OK; } }
    else if (!wcscmp( name, L"ShowAsMonochrome" ))
    { boolean m; if (SUCCEEDED(xaml_unbox_boolean( val, &m ))) { b->mono = m; return S_OK; } }
    return E_NOTIMPL;
}
static HRESULT bis_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_bis *b = CONTAINING_RECORD( o, struct xaml_bis, base.obj );
    if (!wcscmp( name, L"UriSource" )) return xaml_return_iface( b->uri, (void **)val );
    if (!wcscmp( name, L"ShowAsMonochrome" )) return xaml_box_boolean( b->mono, val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks bis_hooks = { &xaml_icon_source_hooks, bis_qi, bis_destroy, NULL, NULL, NULL, NULL, NULL, NULL, bis_set_prop, bis_get_prop };
struct bis_factory { IActivationFactory IActivationFactory_iface; IBitmapIconSourceFactory IBitmapIconSourceFactory_iface; };
static inline struct bis_factory *bisf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bis_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bisf_QI( IActivationFactory *i, REFIID r, void **o ) { struct bis_factory *f = bisf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IBitmapIconSourceFactory )) { *o = &f->IBitmapIconSourceFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT bis_create( IInspectable *outer, IInspectable **inner, IBitmapIconSource **out )
{ struct xaml_bis *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_icon_source_init( &b->base, XAML_CLASS_BITMAP_ICON_SOURCE, RuntimeClass_Windows_UI_Xaml_Controls_BitmapIconSource, &bis_hooks, outer ); b->IBitmapIconSource_iface.lpVtbl = &bis_vtbl; b->mono = TRUE; if (inner) { *inner = &b->base.obj.inner_inspectable; *out = &b->IBitmapIconSource_iface; IInspectable_AddRef( b->base.obj.outer ); } else *out = &b->IBitmapIconSource_iface; return S_OK; }
static HRESULT WINAPI bisf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return bis_create( NULL, NULL, (IBitmapIconSource **)o ); }
static const IActivationFactoryVtbl bisf_vtbl = { bisf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, bisf_ActivateInstance };
DEFINE_IINSPECTABLE( bisf_cf, IBitmapIconSourceFactory, struct bis_factory, IActivationFactory_iface )
static HRESULT WINAPI bisf_CreateInstance( IBitmapIconSourceFactory *i, IInspectable *outer, IInspectable **inner, IBitmapIconSource **out ) { return bis_create( outer, inner, out ); }
static const IBitmapIconSourceFactoryVtbl bisf_cf_vtbl = { bisf_cf_QueryInterface, bisf_cf_AddRef, bisf_cf_Release, bisf_cf_GetIids, bisf_cf_GetRuntimeClassName, bisf_cf_GetTrustLevel, bisf_CreateInstance };
static struct bis_factory bisf_inst = { { &bisf_vtbl }, { &bisf_cf_vtbl } };

/* ============================================================================
 * DataTemplateSelector, StyleSelector, ItemsPanelTemplate, WebView
 * ============================================================================ */
struct xaml_dts
{
    IInspectable inner;
    IDataTemplateSelector IDataTemplateSelector_iface;
    IDataTemplateSelector2 IDataTemplateSelector2_iface;
    IDataTemplateSelectorOverrides IDataTemplateSelectorOverrides_iface;
    IDataTemplateSelectorOverrides2 IDataTemplateSelectorOverrides2_iface;
    IElementFactory IElementFactory_iface;
    IInspectable *outer;
    LONG ref;
};
static inline struct xaml_dts *dts_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_dts, inner ); }
static HRESULT WINAPI dts_in_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_dts *d = dts_from_inner( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &d->inner; InterlockedIncrement( &d->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateSelector ))
    { *o = &d->IDataTemplateSelector_iface; IInspectable_AddRef( d->outer ); return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateSelector2 ))
    { *o = &d->IDataTemplateSelector2_iface; IInspectable_AddRef( d->outer ); return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateSelectorOverrides ))
    { *o = &d->IDataTemplateSelectorOverrides_iface; IInspectable_AddRef( d->outer ); return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateSelectorOverrides2 ))
    { *o = &d->IDataTemplateSelectorOverrides2_iface; IInspectable_AddRef( d->outer ); return S_OK; }
    if (IsEqualGUID( r, &IID_IElementFactory ))
    { *o = &d->IElementFactory_iface; IInspectable_AddRef( d->outer ); return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dts_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &dts_from_inner( i )->ref ); }
static ULONG WINAPI dts_in_Release( IInspectable *i ) { struct xaml_dts *d = dts_from_inner( i ); ULONG ref = InterlockedDecrement( &d->ref ); if (!ref) free( d ); return ref; }
static HRESULT WINAPI dts_in_GetIids( IInspectable *i, ULONG *c, IID **id )
{
    const IID iids[] = { IID_IDataTemplateSelector, IID_IDataTemplateSelector2,
                         IID_IDataTemplateSelectorOverrides, IID_IDataTemplateSelectorOverrides2,
                         IID_IElementFactory };
    *id = CoTaskMemAlloc( sizeof(iids) );
    if (!*id) { *c = 0; return E_OUTOFMEMORY; }
    memcpy( *id, iids, sizeof(iids) );
    *c = ARRAY_SIZE(iids);
    return S_OK;
}
static HRESULT WINAPI dts_in_GetRuntimeClassName( IInspectable *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_DataTemplateSelector, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_DataTemplateSelector ), n ); }
static HRESULT WINAPI dts_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl dts_in_vtbl = { dts_in_QI, dts_in_AddRef, dts_in_Release, dts_in_GetIids, dts_in_GetRuntimeClassName, dts_in_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( dts, IDataTemplateSelector, struct xaml_dts, impl )
static HRESULT WINAPI dts_SelectTemplate( IDataTemplateSelector *i, IInspectable *item, IDependencyObject *container, IDataTemplate **res )
{
    struct xaml_dts *d = impl_from_IDataTemplateSelector( i );
    IDataTemplateSelectorOverrides *ov = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    *res = NULL;
    if (d->outer && SUCCEEDED(IInspectable_QueryInterface( d->outer, &IID_IDataTemplateSelectorOverrides, (void **)&ov )) && ov)
    {
        hr = IDataTemplateSelectorOverrides_SelectTemplateCore( ov, item, container, res );
        IDataTemplateSelectorOverrides_Release( ov );
        return hr;
    }
    return S_OK;
}
static const IDataTemplateSelectorVtbl dts_vtbl = { dts_QueryInterface, dts_AddRef, dts_Release, dts_GetIids, dts_GetRuntimeClassName, dts_GetTrustLevel, dts_SelectTemplate };

DEFINE_XAML_IINSPECTABLE( dts2, IDataTemplateSelector2, struct xaml_dts, impl )
static HRESULT WINAPI dts2_SelectTemplateForItem( IDataTemplateSelector2 *i, IInspectable *item, IDataTemplate **res )
{
    struct xaml_dts *d = impl_from_IDataTemplateSelector2( i );
    IDataTemplateSelectorOverrides2 *ov2 = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    *res = NULL;
    if (d->outer && SUCCEEDED(IInspectable_QueryInterface( d->outer, &IID_IDataTemplateSelectorOverrides2, (void **)&ov2 )) && ov2)
    {
        hr = IDataTemplateSelectorOverrides2_SelectTemplateForItemCore( ov2, item, res );
        IDataTemplateSelectorOverrides2_Release( ov2 );
        return hr;
    }
    return S_OK;
}
static const IDataTemplateSelector2Vtbl dts2_vtbl = { dts2_QueryInterface, dts2_AddRef, dts2_Release, dts2_GetIids, dts2_GetRuntimeClassName, dts2_GetTrustLevel, dts2_SelectTemplateForItem };

DEFINE_XAML_IINSPECTABLE( dts_ov, IDataTemplateSelectorOverrides, struct xaml_dts, impl )
static HRESULT WINAPI dts_ov_SelectTemplateCore( IDataTemplateSelectorOverrides *i, IInspectable *item, IDependencyObject *container, IDataTemplate **res )
{
    struct xaml_dts *d = impl_from_IDataTemplateSelectorOverrides( i );
    IDataTemplateSelectorOverrides2 *ov2 = NULL;
    HRESULT hr = S_OK;
    if (!res) return E_POINTER;
    *res = NULL;
    if (d->outer && d->outer != &d->inner &&
        SUCCEEDED(IInspectable_QueryInterface( d->outer, &IID_IDataTemplateSelectorOverrides2, (void **)&ov2 )) && ov2)
    {
        if (ov2 != &d->IDataTemplateSelectorOverrides2_iface)
            hr = IDataTemplateSelectorOverrides2_SelectTemplateForItemCore( ov2, item, res );
        IDataTemplateSelectorOverrides2_Release( ov2 );
    }
    return hr;
}
static const IDataTemplateSelectorOverridesVtbl dts_ov_vtbl = { dts_ov_QueryInterface, dts_ov_AddRef, dts_ov_Release, dts_ov_GetIids, dts_ov_GetRuntimeClassName, dts_ov_GetTrustLevel, dts_ov_SelectTemplateCore };

DEFINE_XAML_IINSPECTABLE( dts_ov2, IDataTemplateSelectorOverrides2, struct xaml_dts, impl )
static HRESULT WINAPI dts_ov2_SelectTemplateForItemCore( IDataTemplateSelectorOverrides2 *i, IInspectable *item, IDataTemplate **res )
{
    if (!res) return E_POINTER;
    *res = NULL;
    return S_OK;
}
static const IDataTemplateSelectorOverrides2Vtbl dts_ov2_vtbl = { dts_ov2_QueryInterface, dts_ov2_AddRef, dts_ov2_Release, dts_ov2_GetIids, dts_ov2_GetRuntimeClassName, dts_ov2_GetTrustLevel, dts_ov2_SelectTemplateForItemCore };

DEFINE_XAML_IINSPECTABLE( dts_ef, IElementFactory, struct xaml_dts, impl )
static HRESULT WINAPI dts_ef_GetElement( IElementFactory *i, IElementFactoryGetArgs *args, IUIElement **result )
{
    struct xaml_dts *d = impl_from_IElementFactory( i );
    IInspectable *data = NULL;
    IUIElement *parent = NULL;
    IDependencyObject *container = NULL;
    IDataTemplate *tmpl = NULL;
    HRESULT hr = S_OK;
    if (!result) return E_POINTER;
    *result = NULL;
    if (args)
    {
        IElementFactoryGetArgs_get_Data( args, &data );
        IElementFactoryGetArgs_get_Parent( args, &parent );
        if (parent)
        {
            IUIElement_QueryInterface( parent, &IID_IDependencyObject, (void **)&container );
            IUIElement_Release( parent );
        }
    }
    hr = dts2_SelectTemplateForItem( &d->IDataTemplateSelector2_iface, data, &tmpl );
    if (SUCCEEDED(hr) && !tmpl)
        hr = dts_SelectTemplate( &d->IDataTemplateSelector_iface, data, container, &tmpl );
    if (container) IDependencyObject_Release( container );
    if (data) IInspectable_Release( data );
    if (SUCCEEDED(hr) && tmpl)
    {
        IDependencyObject *dep = NULL;
        hr = IDataTemplate_LoadContent( tmpl, &dep );
        if (SUCCEEDED(hr) && dep)
        {
            hr = IDependencyObject_QueryInterface( dep, &IID_IUIElement, (void **)result );
            IDependencyObject_Release( dep );
        }
        IDataTemplate_Release( tmpl );
    }
    return hr;
}
static HRESULT WINAPI dts_ef_RecycleElement( IElementFactory *i, IElementFactoryRecycleArgs *args )
{
    return S_OK;
}
static const IElementFactoryVtbl dts_ef_vtbl =
{
    dts_ef_QueryInterface, dts_ef_AddRef, dts_ef_Release,
    dts_ef_GetIids, dts_ef_GetRuntimeClassName, dts_ef_GetTrustLevel,
    dts_ef_GetElement, dts_ef_RecycleElement,
};

struct dts_factory { IActivationFactory IActivationFactory_iface; IDataTemplateSelectorFactory IDataTemplateSelectorFactory_iface; };
static inline struct dts_factory *dtsf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct dts_factory, IActivationFactory_iface ); }
static HRESULT WINAPI dtsf_QI( IActivationFactory *i, REFIID r, void **o ) { struct dts_factory *f = dtsf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IDataTemplateSelectorFactory )) { *o = &f->IDataTemplateSelectorFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT dts_create( IInspectable *outer, IInspectable **inner, IDataTemplateSelector **out )
{
    struct xaml_dts *d = calloc( 1, sizeof(*d) );
    if (!d) return E_OUTOFMEMORY;
    d->inner.lpVtbl = &dts_in_vtbl;
    d->IDataTemplateSelector_iface.lpVtbl = &dts_vtbl;
    d->IDataTemplateSelector2_iface.lpVtbl = &dts2_vtbl;
    d->IDataTemplateSelectorOverrides_iface.lpVtbl = &dts_ov_vtbl;
    d->IDataTemplateSelectorOverrides2_iface.lpVtbl = &dts_ov2_vtbl;
    d->IElementFactory_iface.lpVtbl = &dts_ef_vtbl;
    d->outer = outer ? outer : &d->inner;
    d->ref = 1;
    if (inner) { *inner = &d->inner; *out = &d->IDataTemplateSelector_iface; IInspectable_AddRef( d->outer ); }
    else *out = &d->IDataTemplateSelector_iface;
    return S_OK;
}
static HRESULT WINAPI dtsf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return dts_create( NULL, NULL, (IDataTemplateSelector **)o ); }
static const IActivationFactoryVtbl dtsf_vtbl = { dtsf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, dtsf_ActivateInstance };
DEFINE_IINSPECTABLE( dtsf_cf, IDataTemplateSelectorFactory, struct dts_factory, IActivationFactory_iface )
static HRESULT WINAPI dtsf_CreateInstance( IDataTemplateSelectorFactory *i, IInspectable *outer, IInspectable **inner, IDataTemplateSelector **out ) { return dts_create( outer, inner, out ); }
static const IDataTemplateSelectorFactoryVtbl dtsf_cf_vtbl = { dtsf_cf_QueryInterface, dtsf_cf_AddRef, dtsf_cf_Release, dtsf_cf_GetIids, dtsf_cf_GetRuntimeClassName, dtsf_cf_GetTrustLevel, dtsf_CreateInstance };
static struct dts_factory dtsf_inst = { { &dtsf_vtbl }, { &dtsf_cf_vtbl } };

/* StyleSelector */
struct xaml_ss { IInspectable inner; IStyleSelector IStyleSelector_iface; IInspectable *outer; LONG ref; };
static inline struct xaml_ss *ss_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_ss, inner ); }
static HRESULT WINAPI ss_in_QI( IInspectable *i, REFIID r, void **o )
{ struct xaml_ss *d = ss_from_inner( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject )) { *o = &d->inner; InterlockedIncrement( &d->ref ); return S_OK; } if (IsEqualGUID( r, &IID_IStyleSelector )) { *o = &d->IStyleSelector_iface; IInspectable_AddRef( d->outer ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI ss_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &ss_from_inner( i )->ref ); }
static ULONG WINAPI ss_in_Release( IInspectable *i ) { struct xaml_ss *d = ss_from_inner( i ); ULONG ref = InterlockedDecrement( &d->ref ); if (!ref) free( d ); return ref; }
static HRESULT WINAPI ss_in_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ss_in_GetRuntimeClassName( IInspectable *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_StyleSelector, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_StyleSelector ), n ); }
static HRESULT WINAPI ss_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl ss_in_vtbl = { ss_in_QI, ss_in_AddRef, ss_in_Release, ss_in_GetIids, ss_in_GetRuntimeClassName, ss_in_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( ss, IStyleSelector, struct xaml_ss, impl )
static HRESULT WINAPI ss_SelectStyle( IStyleSelector *i, IInspectable *item, IDependencyObject *container, IStyle **res ) { *res = NULL; return S_OK; }
static const IStyleSelectorVtbl ss_vtbl = { ss_QueryInterface, ss_AddRef, ss_Release, ss_GetIids, ss_GetRuntimeClassName, ss_GetTrustLevel, ss_SelectStyle };
struct ss_factory { IActivationFactory IActivationFactory_iface; IStyleSelectorFactory IStyleSelectorFactory_iface; };
static inline struct ss_factory *ssf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ss_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ssf_QI( IActivationFactory *i, REFIID r, void **o ) { struct ss_factory *f = ssf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IStyleSelectorFactory )) { *o = &f->IStyleSelectorFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT ss_create( IInspectable *outer, IInspectable **inner, IStyleSelector **out )
{ struct xaml_ss *d = calloc( 1, sizeof(*d) ); if (!d) return E_OUTOFMEMORY; d->inner.lpVtbl = &ss_in_vtbl; d->IStyleSelector_iface.lpVtbl = &ss_vtbl; d->outer = outer ? outer : &d->inner; d->ref = 1; if (inner) { *inner = &d->inner; *out = &d->IStyleSelector_iface; IInspectable_AddRef( d->outer ); } else *out = &d->IStyleSelector_iface; return S_OK; }
static HRESULT WINAPI ssf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return ss_create( NULL, NULL, (IStyleSelector **)o ); }
static const IActivationFactoryVtbl ssf_vtbl = { ssf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ssf_ActivateInstance };
DEFINE_IINSPECTABLE( ssf_cf, IStyleSelectorFactory, struct ss_factory, IActivationFactory_iface )
static HRESULT WINAPI ssf_CreateInstance( IStyleSelectorFactory *i, IInspectable *outer, IInspectable **inner, IStyleSelector **out ) { return ss_create( outer, inner, out ); }
static const IStyleSelectorFactoryVtbl ssf_cf_vtbl = { ssf_cf_QueryInterface, ssf_cf_AddRef, ssf_cf_Release, ssf_cf_GetIids, ssf_cf_GetRuntimeClassName, ssf_cf_GetTrustLevel, ssf_CreateInstance };
static struct ss_factory ssf_inst = { { &ssf_vtbl }, { &ssf_cf_vtbl } };

/* ItemsPanelTemplate & WebView */
struct xaml_ipt { struct xaml_object obj; IItemsPanelTemplate IItemsPanelTemplate_iface; };
DEFINE_XAML_IINSPECTABLE( ipt, IItemsPanelTemplate, struct xaml_ipt, &impl->obj )
static const IItemsPanelTemplateVtbl ipt_vtbl = { ipt_QueryInterface, ipt_AddRef, ipt_Release, ipt_GetIids, ipt_GetRuntimeClassName, ipt_GetTrustLevel };
static HRESULT ipt_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_ipt *p = CONTAINING_RECORD( o, struct xaml_ipt, obj ); if (IsEqualGUID( r, &IID_IItemsPanelTemplate )) { *out = &p->IItemsPanelTemplate_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks ipt_hooks = { &xaml_dependency_object_hooks, ipt_qi, NULL };
static HRESULT WINAPI simple_af_QI( IActivationFactory *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = i; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI iptf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_ipt *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_object_init( &p->obj, XAML_CLASS_ITEMS_PANEL_TEMPLATE, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPanelTemplate, &ipt_hooks, NULL ); p->IItemsPanelTemplate_iface.lpVtbl = &ipt_vtbl; *o = (IInspectable *)&p->IItemsPanelTemplate_iface; return S_OK; }
static const IActivationFactoryVtbl iptf_vtbl = { simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, iptf_ActivateInstance };
static IActivationFactory iptf_inst = { &iptf_vtbl };

static HRESULT WINAPI webviewf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_frameworkelement *fe = calloc( 1, sizeof(*fe) );
    if (!fe) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( fe, XAML_CLASS_WEB_VIEW, L"Windows.UI.Xaml.Controls.WebView", &xaml_frameworkelement_hooks, NULL );
    *o = (IInspectable *)&fe->IFrameworkElement_iface;
    return S_OK;
}
static const IActivationFactoryVtbl webviewf_vtbl = { simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, webviewf_ActivateInstance };
static IActivationFactory webviewf_inst = { &webviewf_vtbl };

/* LayoutInformation statics */
struct layoutinfo_factory
{
    IActivationFactory IActivationFactory_iface;
    ILayoutInformationStatics ILayoutInformationStatics_iface;
    ILayoutInformationStatics2 ILayoutInformationStatics2_iface;
};
static inline struct layoutinfo_factory *lif_from( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct layoutinfo_factory, IActivationFactory_iface ); }
static HRESULT WINAPI lif_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct layoutinfo_factory *f = lif_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ILayoutInformationStatics )) { *o = &f->ILayoutInformationStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ILayoutInformationStatics2 )) { *o = &f->ILayoutInformationStatics2_iface; return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static HRESULT WINAPI lif_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ if (o) *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl lif_vtbl =
{ lif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, lif_ActivateInstance };

DEFINE_IINSPECTABLE( lif_st, ILayoutInformationStatics, struct layoutinfo_factory, IActivationFactory_iface )
static HRESULT WINAPI lif_st_GetLayoutExceptionElement( ILayoutInformationStatics *i, IInspectable *dispatcher, IUIElement **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static HRESULT WINAPI lif_st_GetLayoutSlot( ILayoutInformationStatics *i, IFrameworkElement *el, Rect *v )
{
    struct xaml_uielement *u;
    if (!v) return E_POINTER;
    memset( v, 0, sizeof(*v) );
    if (!el) return E_INVALIDARG;
    u = xaml_uielement_from_inspectable( (IInspectable *)el );
    if (u) *v = u->final_rect;
    return S_OK;
}
static const ILayoutInformationStaticsVtbl lif_st_vtbl =
{ lif_st_QueryInterface, lif_st_AddRef, lif_st_Release, lif_st_GetIids, lif_st_GetRuntimeClassName, lif_st_GetTrustLevel, lif_st_GetLayoutExceptionElement, lif_st_GetLayoutSlot };

DEFINE_IINSPECTABLE( lif_st2, ILayoutInformationStatics2, struct layoutinfo_factory, IActivationFactory_iface )
static HRESULT WINAPI lif_st2_GetAvailableSize( ILayoutInformationStatics2 *i, IUIElement *el, Size *v )
{
    struct xaml_uielement *u;
    if (!v) return E_POINTER;
    memset( v, 0, sizeof(*v) );
    if (!el) return E_INVALIDARG;
    u = xaml_uielement_from_inspectable( (IInspectable *)el );
    if (u) *v = u->available_size;
    return S_OK;
}
static const ILayoutInformationStatics2Vtbl lif_st2_vtbl =
{ lif_st2_QueryInterface, lif_st2_AddRef, lif_st2_Release, lif_st2_GetIids, lif_st2_GetRuntimeClassName, lif_st2_GetTrustLevel, lif_st2_GetAvailableSize };

static struct layoutinfo_factory lif_inst = { { &lif_vtbl }, { &lif_st_vtbl }, { &lif_st2_vtbl } };

/* ============================================================================
 * Core Controls Dispatcher & Subsystem Entry Point (xaml_controls_init)
 * ============================================================================ */
HRESULT xaml_core_controls_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    IActivationFactory *af = NULL;

    if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Control ))             af = &ctrlf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ContentControl )) af = &ccf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_UserControl ))    af = &ucf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Page ))           af = &pagef_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Frame ))          af = &framef_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Navigation_PageStackEntry )) af = &psef_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Navigation_FrameNavigationOptions )) af = &fnof_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_SplitView ))      af = &spvf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_AppBar ))         af = &abf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_CommandBar ))     af = &cbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Image ))          af = &imgf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_IconElement ))    af = &ief_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_FontIcon ))       af = &fif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_SymbolIcon ))     af = &syif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_PathIcon ))       af = &pif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_BitmapIcon ))     af = &bmif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_IconSource ))     af = &isrcf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_FontIconSource )) af = &fisf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_SymbolIconSource )) af = &sisf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_PathIconSource )) af = &pisf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_BitmapIconSource )) af = &bisf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_DataTemplateSelector )) af = &dtsf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_StyleSelector ))  af = &ssf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ItemsPanelTemplate )) af = &iptf_inst;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_LayoutInformation )) af = &lif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, L"Windows.UI.Xaml.Controls.WebView" ))                  af = &webviewf_inst;

    if (!af) return CLASS_E_CLASSNOTAVAILABLE;
    return IActivationFactory_QueryInterface( af, riid, out );
}

HRESULT xaml_controls_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    HRESULT hr;
    if (!class_name || !out) return E_INVALIDARG;
    *out = NULL;

    hr = xaml_panels_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return hr;
    hr = xaml_core_controls_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return hr;
    hr = xaml_items_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return hr;
    hr = xaml_text_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return hr;
    hr = xaml_buttons_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return hr;
    hr = xaml_flyout_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return hr;

    return CLASS_E_CLASSNOTAVAILABLE;
}

static void register_dp_double( const WCHAR *owner, const WCHAR *name, DOUBLE val, BOOL att )
{
    IInspectable *v = NULL;
    xaml_box_double( val, &v );
    xaml_ctrl_find_or_register_dp( owner, name, v, att );
    if (v) IInspectable_Release( v );
}

static void register_dp_bool( const WCHAR *owner, const WCHAR *name, boolean val, BOOL att )
{
    IInspectable *v = NULL;
    xaml_box_boolean( val, &v );
    xaml_ctrl_find_or_register_dp( owner, name, v, att );
    if (v) IInspectable_Release( v );
}

static void register_dp_str( const WCHAR *owner, const WCHAR *name, const WCHAR *val, BOOL att )
{
    IInspectable *v = NULL;
    xaml_box_string( val, &v );
    xaml_ctrl_find_or_register_dp( owner, name, v, att );
    if (v) IInspectable_Release( v );
}

void xaml_controls_init( void )
{
    static BOOL initialized = FALSE;
    if (initialized) return;
    initialized = TRUE;

    TRACE( "Initializing Windows.UI.Xaml controls subsystem\n" );
    xaml_register_factory_provider( xaml_controls_get_activation_factory );

    /* Pre-register key built-in control DependencyProperties with WinRT default values */
    register_dp_double( RuntimeClass_Windows_UI_Xaml_Controls_Control, L"FontSize", 14.0, FALSE );
    register_dp_bool( RuntimeClass_Windows_UI_Xaml_Controls_Control, L"IsEnabled", TRUE, FALSE );
    register_dp_bool( RuntimeClass_Windows_UI_Xaml_Controls_Control, L"IsTabStop", TRUE, FALSE );
    register_dp_double( RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, L"FontSize", 14.0, FALSE );
    register_dp_str( RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, L"Text", L"", FALSE );
    register_dp_str( RuntimeClass_Windows_UI_Xaml_Controls_TextBox, L"Text", L"", FALSE );
    register_dp_double( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, L"Minimum", 0.0, FALSE );
    register_dp_double( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, L"Maximum", 100.0, FALSE );
    register_dp_double( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, L"Value", 0.0, FALSE );
    register_dp_double( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, L"SmallChange", 0.1, FALSE );
    register_dp_double( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, L"LargeChange", 1.0, FALSE );
    register_dp_bool( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, L"IsOpen", FALSE, FALSE );
}
