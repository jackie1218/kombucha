/* WinRT Windows.UI.Xaml.Controls Companion DLL
 * Hosts AcrylicBrush, DropDownButton, NavigationViewItemBase, NavigationViewItem, TreeViewNode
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

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "wine/debug.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Xaml
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Windows_UI_Xaml_Media
#define WIDL_using_Windows_UI_Xaml_Controls

#include "windows.foundation.h"
#include "windows.ui.h"
#include "windows.ui.xaml.interop.h"
#include "windows.ui.xaml.h"
#include "windows.ui.xaml.media.h"
#include "windows.ui.xaml.controls.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml_controls);

/* IReferenceTracker MUST always return E_NOINTERFACE */
static const GUID IID_IReferenceTracker_local =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

/* NavigationViewItem clean-room interface IIDs (matching classes.idl) */
static const GUID IID_INavigationViewItem_local =
    { 0xe5d94d78, 0x6935, 0x443a, { 0xa7, 0x3b, 0xe1, 0x07, 0x96, 0xd3, 0x8f, 0x7c } };
static const GUID IID_INavigationViewItemFactory_local =
    { 0x4a1f61f8, 0xd77d, 0x4e3f, { 0x9d, 0x11, 0x7e, 0x58, 0xc9, 0xc2, 0x10, 0xe2 } };

static ULONG WINAPI static_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI static_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI static_af_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI static_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI static_af_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

/* Helper to register a DependencyProperty via Windows.UI.Xaml.DependencyProperty */
static HRESULT register_remote_dp( const WCHAR *owner_cls, const WCHAR *prop_name, IDependencyProperty **slot, IDependencyProperty **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!*slot)
    {
        HSTRING dp_cls = NULL, prop_hs = NULL, owner_hs = NULL;
        IDependencyPropertyStatics *statics = NULL;
        WindowsCreateString( RuntimeClass_Windows_UI_Xaml_DependencyProperty,
                             wcslen( RuntimeClass_Windows_UI_Xaml_DependencyProperty ), &dp_cls );
        if (SUCCEEDED(RoGetActivationFactory( dp_cls, &IID_IDependencyPropertyStatics, (void **)&statics )) && statics)
        {
            TypeName pt = { NULL, TypeKind_Primitive };
            TypeName ot = { NULL, TypeKind_Metadata };
            WindowsCreateString( prop_name, wcslen( prop_name ), &prop_hs );
            WindowsCreateString( owner_cls, wcslen( owner_cls ), &owner_hs );
            ot.Name = owner_hs;
            IDependencyPropertyStatics_Register( statics, prop_hs, pt, ot, NULL, slot );
            if (prop_hs) WindowsDeleteString( prop_hs );
            if (owner_hs) WindowsDeleteString( owner_hs );
            IDependencyPropertyStatics_Release( statics );
        }
        if (dp_cls) WindowsDeleteString( dp_cls );
    }
    *out = *slot;
    if (*out) IDependencyProperty_AddRef( *out );
    return S_OK;
}

/* Helper to compose a base class from Windows.UI.Xaml.dll via RoGetActivationFactory */
static IInspectable *compose_base_class( const WCHAR *base_cls, REFIID factory_iid, IInspectable *outer )
{
    HSTRING hs = NULL;
    IUnknown *factory = NULL;
    IInspectable *base_inner = NULL;
    IInspectable *base_val = NULL;

    typedef HRESULT (STDMETHODCALLTYPE *create_inst_fn)( IUnknown *, IInspectable *, IInspectable **, IInspectable ** );

    WindowsCreateString( base_cls, wcslen( base_cls ), &hs );
    if (SUCCEEDED(RoGetActivationFactory( hs, factory_iid, (void **)&factory )) && factory)
    {
        void **vtbl = *(void ***)factory;
        create_inst_fn fn = (create_inst_fn)vtbl[6];
        if (SUCCEEDED(fn( factory, outer, &base_inner, &base_val )) && base_val)
            IInspectable_Release( base_val );
        IUnknown_Release( factory );
    }
    if (hs) WindowsDeleteString( hs );
    return base_inner;
}

/* ============================================================================
 * AcrylicBrush (Windows.UI.Xaml.Media.AcrylicBrush)
 * ============================================================================ */
struct acrylic_brush
{
    IInspectable inner;
    IAcrylicBrush IAcrylicBrush_iface;
    IAcrylicBrush2 IAcrylicBrush2_iface;
    IInspectable *outer;
    IInspectable *base_inner;
    LONG ref;
    AcrylicBackgroundSource bg_source;
    Color tint_color;
    DOUBLE tint_opacity;
    TimeSpan tint_transition_duration;
    boolean always_use_fallback;
    IReference_DOUBLE *tint_luminosity_opacity;
};

static inline struct acrylic_brush *ab_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct acrylic_brush, inner ); }
static inline struct acrylic_brush *ab_from_i1( IAcrylicBrush *i ) { return CONTAINING_RECORD( i, struct acrylic_brush, IAcrylicBrush_iface ); }
static inline struct acrylic_brush *ab_from_i2( IAcrylicBrush2 *i ) { return CONTAINING_RECORD( i, struct acrylic_brush, IAcrylicBrush2_iface ); }

static HRESULT WINAPI ab_in_QI( IInspectable *i, REFIID r, void **o )
{
    struct acrylic_brush *b = ab_from_inner( i );
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID( r, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &b->inner; InterlockedIncrement( &b->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrush ))  { *o = &b->IAcrylicBrush_iface; IInspectable_AddRef( b->outer ); return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrush2 )) { *o = &b->IAcrylicBrush2_iface; IInspectable_AddRef( b->outer ); return S_OK; }
    if (b->base_inner) return IInspectable_QueryInterface( b->base_inner, r, o );
    return E_NOINTERFACE;
}
static ULONG WINAPI ab_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &ab_from_inner( i )->ref ); }
static ULONG WINAPI ab_in_Release( IInspectable *i )
{
    struct acrylic_brush *b = ab_from_inner( i );
    ULONG ref = InterlockedDecrement( &b->ref );
    if (!ref)
    {
        if (b->tint_luminosity_opacity) IReference_DOUBLE_Release( b->tint_luminosity_opacity );
        if (b->base_inner) IInspectable_Release( b->base_inner );
        free( b );
    }
    return ref;
}
static HRESULT WINAPI ab_in_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ab_in_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, wcslen( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush ), n ); }
static HRESULT WINAPI ab_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl ab_in_vtbl = { ab_in_QI, ab_in_AddRef, ab_in_Release, ab_in_GetIids, ab_in_GetRuntimeClassName, ab_in_GetTrustLevel };

static HRESULT WINAPI ab1_QI( IAcrylicBrush *i, REFIID r, void **o ) { return IInspectable_QueryInterface( ab_from_i1( i )->outer, r, o ); }
static ULONG WINAPI ab1_AddRef( IAcrylicBrush *i ) { return IInspectable_AddRef( ab_from_i1( i )->outer ); }
static ULONG WINAPI ab1_Release( IAcrylicBrush *i ) { return IInspectable_Release( ab_from_i1( i )->outer ); }
static HRESULT WINAPI ab1_GetIids( IAcrylicBrush *i, ULONG *c, IID **id ) { return IInspectable_GetIids( ab_from_i1( i )->outer, c, id ); }
static HRESULT WINAPI ab1_GetRuntimeClassName( IAcrylicBrush *i, HSTRING *n ) { return IInspectable_GetRuntimeClassName( ab_from_i1( i )->outer, n ); }
static HRESULT WINAPI ab1_GetTrustLevel( IAcrylicBrush *i, TrustLevel *t ) { return IInspectable_GetTrustLevel( ab_from_i1( i )->outer, t ); }
static HRESULT WINAPI ab1_get_BackgroundSource( IAcrylicBrush *i, AcrylicBackgroundSource *v ) { *v = ab_from_i1( i )->bg_source; return S_OK; }
static HRESULT WINAPI ab1_put_BackgroundSource( IAcrylicBrush *i, AcrylicBackgroundSource v ) { ab_from_i1( i )->bg_source = v; return S_OK; }
static HRESULT WINAPI ab1_get_TintColor( IAcrylicBrush *i, Color *v ) { *v = ab_from_i1( i )->tint_color; return S_OK; }
static HRESULT WINAPI ab1_put_TintColor( IAcrylicBrush *i, Color v ) { ab_from_i1( i )->tint_color = v; return S_OK; }
static HRESULT WINAPI ab1_get_TintOpacity( IAcrylicBrush *i, DOUBLE *v ) { *v = ab_from_i1( i )->tint_opacity; return S_OK; }
static HRESULT WINAPI ab1_put_TintOpacity( IAcrylicBrush *i, DOUBLE v ) { ab_from_i1( i )->tint_opacity = v; return S_OK; }
static HRESULT WINAPI ab1_get_TintTransitionDuration( IAcrylicBrush *i, TimeSpan *v ) { *v = ab_from_i1( i )->tint_transition_duration; return S_OK; }
static HRESULT WINAPI ab1_put_TintTransitionDuration( IAcrylicBrush *i, TimeSpan v ) { ab_from_i1( i )->tint_transition_duration = v; return S_OK; }
static HRESULT WINAPI ab1_get_AlwaysUseFallback( IAcrylicBrush *i, boolean *v ) { *v = ab_from_i1( i )->always_use_fallback; return S_OK; }
static HRESULT WINAPI ab1_put_AlwaysUseFallback( IAcrylicBrush *i, boolean v ) { ab_from_i1( i )->always_use_fallback = v; return S_OK; }
static const IAcrylicBrushVtbl ab1_vtbl =
{
    ab1_QI, ab1_AddRef, ab1_Release, ab1_GetIids, ab1_GetRuntimeClassName, ab1_GetTrustLevel,
    ab1_get_BackgroundSource, ab1_put_BackgroundSource, ab1_get_TintColor, ab1_put_TintColor,
    ab1_get_TintOpacity, ab1_put_TintOpacity, ab1_get_TintTransitionDuration, ab1_put_TintTransitionDuration,
    ab1_get_AlwaysUseFallback, ab1_put_AlwaysUseFallback,
};

static HRESULT WINAPI ab2_QI( IAcrylicBrush2 *i, REFIID r, void **o ) { return IInspectable_QueryInterface( ab_from_i2( i )->outer, r, o ); }
static ULONG WINAPI ab2_AddRef( IAcrylicBrush2 *i ) { return IInspectable_AddRef( ab_from_i2( i )->outer ); }
static ULONG WINAPI ab2_Release( IAcrylicBrush2 *i ) { return IInspectable_Release( ab_from_i2( i )->outer ); }
static HRESULT WINAPI ab2_GetIids( IAcrylicBrush2 *i, ULONG *c, IID **id ) { return IInspectable_GetIids( ab_from_i2( i )->outer, c, id ); }
static HRESULT WINAPI ab2_GetRuntimeClassName( IAcrylicBrush2 *i, HSTRING *n ) { return IInspectable_GetRuntimeClassName( ab_from_i2( i )->outer, n ); }
static HRESULT WINAPI ab2_GetTrustLevel( IAcrylicBrush2 *i, TrustLevel *t ) { return IInspectable_GetTrustLevel( ab_from_i2( i )->outer, t ); }
static HRESULT WINAPI ab2_get_TintLuminosityOpacity( IAcrylicBrush2 *i, IReference_DOUBLE **v )
{ *v = ab_from_i2( i )->tint_luminosity_opacity; if (*v) IReference_DOUBLE_AddRef( *v ); return S_OK; }
static HRESULT WINAPI ab2_put_TintLuminosityOpacity( IAcrylicBrush2 *i, IReference_DOUBLE *v )
{ struct acrylic_brush *b = ab_from_i2( i ); if (b->tint_luminosity_opacity) IReference_DOUBLE_Release( b->tint_luminosity_opacity ); b->tint_luminosity_opacity = v; if (v) IReference_DOUBLE_AddRef( v ); return S_OK; }
static const IAcrylicBrush2Vtbl ab2_vtbl =
{ ab2_QI, ab2_AddRef, ab2_Release, ab2_GetIids, ab2_GetRuntimeClassName, ab2_GetTrustLevel, ab2_get_TintLuminosityOpacity, ab2_put_TintLuminosityOpacity };

static HRESULT acrylic_create( IInspectable *outer, IInspectable **inner, IAcrylicBrush **out )
{
    struct acrylic_brush *b;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    b = calloc( 1, sizeof(*b) );
    if (!b) return E_OUTOFMEMORY;
    b->inner.lpVtbl = &ab_in_vtbl;
    b->IAcrylicBrush_iface.lpVtbl = &ab1_vtbl;
    b->IAcrylicBrush2_iface.lpVtbl = &ab2_vtbl;
    b->outer = outer ? outer : &b->inner;
    b->ref = 1;
    b->bg_source = AcrylicBackgroundSource_Backdrop;
    b->tint_opacity = 0.8;
    b->base_inner = compose_base_class( RuntimeClass_Windows_UI_Xaml_Media_XamlCompositionBrushBase,
                                        &IID_IXamlCompositionBrushBaseFactory, b->outer );
    if (!b->base_inner)
        b->base_inner = compose_base_class( RuntimeClass_Windows_UI_Xaml_DependencyObject,
                                            &IID_IDependencyObjectFactory, b->outer );
    if (inner) { *inner = &b->inner; *out = &b->IAcrylicBrush_iface; IInspectable_AddRef( b->outer ); }
    else *out = &b->IAcrylicBrush_iface;
    return S_OK;
}

struct acrylic_factory
{
    IActivationFactory IActivationFactory_iface;
    IAcrylicBrushFactory IAcrylicBrushFactory_iface;
    IAcrylicBrushStatics IAcrylicBrushStatics_iface;
    IAcrylicBrushStatics2 IAcrylicBrushStatics2_iface;
};
static struct acrylic_factory abf_inst;
static HRESULT WINAPI abf_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &abf_inst.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrushFactory ))  { *o = &abf_inst.IAcrylicBrushFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrushStatics ))  { *o = &abf_inst.IAcrylicBrushStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrushStatics2 )) { *o = &abf_inst.IAcrylicBrushStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI abf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return acrylic_create( NULL, NULL, (IAcrylicBrush **)o ); }
static const IActivationFactoryVtbl abf_vtbl = { abf_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel, abf_ActivateInstance };

static HRESULT WINAPI abf_cf_QI( IAcrylicBrushFactory *i, REFIID r, void **o ) { return abf_QI( &abf_inst.IActivationFactory_iface, r, o ); }
static ULONG WINAPI abf_cf_AddRef( IAcrylicBrushFactory *i ) { return 2; }
static ULONG WINAPI abf_cf_Release( IAcrylicBrushFactory *i ) { return 1; }
static HRESULT WINAPI abf_cf_GetIids( IAcrylicBrushFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI abf_cf_GetRuntimeClassName( IAcrylicBrushFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI abf_cf_GetTrustLevel( IAcrylicBrushFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI abf_cf_CreateInstance( IAcrylicBrushFactory *i, IInspectable *outer, IInspectable **inner, IAcrylicBrush **out ) { return acrylic_create( outer, inner, out ); }
static const IAcrylicBrushFactoryVtbl abf_cf_vtbl = { abf_cf_QI, abf_cf_AddRef, abf_cf_Release, abf_cf_GetIids, abf_cf_GetRuntimeClassName, abf_cf_GetTrustLevel, abf_cf_CreateInstance };

static IDependencyProperty *dp_ab_bg_source, *dp_ab_tint_color, *dp_ab_tint_opacity, *dp_ab_tint_dur, *dp_ab_fallback, *dp_ab_lum;
static HRESULT WINAPI abf_st_QI( IAcrylicBrushStatics *i, REFIID r, void **o ) { return abf_QI( &abf_inst.IActivationFactory_iface, r, o ); }
static ULONG WINAPI abf_st_AddRef( IAcrylicBrushStatics *i ) { return 2; }
static ULONG WINAPI abf_st_Release( IAcrylicBrushStatics *i ) { return 1; }
static HRESULT WINAPI abf_st_GetIids( IAcrylicBrushStatics *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI abf_st_GetRuntimeClassName( IAcrylicBrushStatics *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI abf_st_GetTrustLevel( IAcrylicBrushStatics *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI abf_st_bg( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"BackgroundSource", &dp_ab_bg_source, v ); }
static HRESULT WINAPI abf_st_tc( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintColor", &dp_ab_tint_color, v ); }
static HRESULT WINAPI abf_st_to( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintOpacity", &dp_ab_tint_opacity, v ); }
static HRESULT WINAPI abf_st_td( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintTransitionDuration", &dp_ab_tint_dur, v ); }
static HRESULT WINAPI abf_st_fb( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"AlwaysUseFallback", &dp_ab_fallback, v ); }
static const IAcrylicBrushStaticsVtbl abf_st_vtbl = { abf_st_QI, abf_st_AddRef, abf_st_Release, abf_st_GetIids, abf_st_GetRuntimeClassName, abf_st_GetTrustLevel, abf_st_bg, abf_st_tc, abf_st_to, abf_st_td, abf_st_fb };

static HRESULT WINAPI abf_st2_QI( IAcrylicBrushStatics2 *i, REFIID r, void **o ) { return abf_QI( &abf_inst.IActivationFactory_iface, r, o ); }
static ULONG WINAPI abf_st2_AddRef( IAcrylicBrushStatics2 *i ) { return 2; }
static ULONG WINAPI abf_st2_Release( IAcrylicBrushStatics2 *i ) { return 1; }
static HRESULT WINAPI abf_st2_GetIids( IAcrylicBrushStatics2 *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI abf_st2_GetRuntimeClassName( IAcrylicBrushStatics2 *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI abf_st2_GetTrustLevel( IAcrylicBrushStatics2 *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI abf_st2_lum( IAcrylicBrushStatics2 *i, IDependencyProperty **v ) { return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintLuminosityOpacity", &dp_ab_lum, v ); }
static const IAcrylicBrushStatics2Vtbl abf_st2_vtbl = { abf_st2_QI, abf_st2_AddRef, abf_st2_Release, abf_st2_GetIids, abf_st2_GetRuntimeClassName, abf_st2_GetTrustLevel, abf_st2_lum };
static struct acrylic_factory abf_inst = { { &abf_vtbl }, { &abf_cf_vtbl }, { &abf_st_vtbl }, { &abf_st2_vtbl } };

/* ============================================================================
 * Composable Marker Controls: DropDownButton, NavigationViewItemBase, NavigationViewItem
 * ============================================================================ */
struct composed_marker
{
    IInspectable inner;
    IInspectable marker_iface;
    IInspectable *outer;
    IInspectable *base_inner;
    LONG ref;
    const GUID *marker_iid;
    const WCHAR *class_name;
};

static inline struct composed_marker *cm_from_in( IInspectable *i ) { return CONTAINING_RECORD( i, struct composed_marker, inner ); }
static inline struct composed_marker *cm_from_mk( IInspectable *i ) { return CONTAINING_RECORD( i, struct composed_marker, marker_iface ); }
static HRESULT WINAPI cm_in_QI( IInspectable *i, REFIID r, void **o )
{
    struct composed_marker *m = cm_from_in( i );
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID( r, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &m->inner; InterlockedIncrement( &m->ref ); return S_OK; }
    if (IsEqualGUID( r, m->marker_iid )) { *o = &m->marker_iface; IInspectable_AddRef( m->outer ); return S_OK; }
    if (m->base_inner) return IInspectable_QueryInterface( m->base_inner, r, o );
    return E_NOINTERFACE;
}
static ULONG WINAPI cm_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &cm_from_in( i )->ref ); }
static ULONG WINAPI cm_in_Release( IInspectable *i )
{
    struct composed_marker *m = cm_from_in( i );
    ULONG ref = InterlockedDecrement( &m->ref );
    if (!ref) { if (m->base_inner) IInspectable_Release( m->base_inner ); free( m ); }
    return ref;
}
static HRESULT WINAPI cm_in_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI cm_in_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ const WCHAR *s = cm_from_in( i )->class_name; return WindowsCreateString( s, wcslen( s ), n ); }
static HRESULT WINAPI cm_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl cm_in_vtbl = { cm_in_QI, cm_in_AddRef, cm_in_Release, cm_in_GetIids, cm_in_GetRuntimeClassName, cm_in_GetTrustLevel };

static HRESULT WINAPI cm_mk_QI( IInspectable *i, REFIID r, void **o ) { return IInspectable_QueryInterface( cm_from_mk( i )->outer, r, o ); }
static ULONG WINAPI cm_mk_AddRef( IInspectable *i ) { return IInspectable_AddRef( cm_from_mk( i )->outer ); }
static ULONG WINAPI cm_mk_Release( IInspectable *i ) { return IInspectable_Release( cm_from_mk( i )->outer ); }
static HRESULT WINAPI cm_mk_GetIids( IInspectable *i, ULONG *c, IID **id ) { return IInspectable_GetIids( cm_from_mk( i )->outer, c, id ); }
static HRESULT WINAPI cm_mk_GetRuntimeClassName( IInspectable *i, HSTRING *n ) { return IInspectable_GetRuntimeClassName( cm_from_mk( i )->outer, n ); }
static HRESULT WINAPI cm_mk_GetTrustLevel( IInspectable *i, TrustLevel *t ) { return IInspectable_GetTrustLevel( cm_from_mk( i )->outer, t ); }
static const IInspectableVtbl cm_mk_vtbl = { cm_mk_QI, cm_mk_AddRef, cm_mk_Release, cm_mk_GetIids, cm_mk_GetRuntimeClassName, cm_mk_GetTrustLevel };

static HRESULT cm_create( const WCHAR *cls, const GUID *mk_iid, const WCHAR *base_cls, REFIID base_fiid,
                          IInspectable *outer, IInspectable **inner, IInspectable **out )
{
    struct composed_marker *m;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    m = calloc( 1, sizeof(*m) );
    if (!m) return E_OUTOFMEMORY;
    m->inner.lpVtbl = &cm_in_vtbl;
    m->marker_iface.lpVtbl = &cm_mk_vtbl;
    m->outer = outer ? outer : &m->inner;
    m->ref = 1;
    m->marker_iid = mk_iid;
    m->class_name = cls;
    m->base_inner = compose_base_class( base_cls, base_fiid, m->outer );
    if (inner) { *inner = &m->inner; *out = &m->marker_iface; IInspectable_AddRef( m->outer ); }
    else *out = &m->marker_iface;
    return S_OK;
}

typedef struct {
    IActivationFactory af;
    IDropDownButtonFactory cf;
    const WCHAR *cls;
    const GUID *mk_iid;
    const GUID *cf_iid;
    const WCHAR *base_cls;
    const GUID *base_fiid;
} cm_factory_t;

static inline cm_factory_t *cmf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, cm_factory_t, af ); }
static inline cm_factory_t *cmf_from_cf( IDropDownButtonFactory *i ) { return CONTAINING_RECORD( i, cm_factory_t, cf ); }
static HRESULT WINAPI cmf_QI( IActivationFactory *i, REFIID r, void **o )
{
    cm_factory_t *f = cmf_from_af( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->af; return S_OK; }
    if (IsEqualGUID( r, f->cf_iid )) { *o = &f->cf; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI cmf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ cm_factory_t *f = cmf_from_af( i ); return cm_create( f->cls, f->mk_iid, f->base_cls, f->base_fiid, NULL, NULL, o ); }
static const IActivationFactoryVtbl cmf_vtbl = { cmf_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel, cmf_ActivateInstance };
static HRESULT WINAPI cmf_cf_QI( IDropDownButtonFactory *i, REFIID r, void **o ) { return cmf_QI( &cmf_from_cf( i )->af, r, o ); }
static ULONG WINAPI cmf_cf_AddRef( IDropDownButtonFactory *i ) { return 2; }
static ULONG WINAPI cmf_cf_Release( IDropDownButtonFactory *i ) { return 1; }
static HRESULT WINAPI cmf_cf_GetIids( IDropDownButtonFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI cmf_cf_GetRuntimeClassName( IDropDownButtonFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI cmf_cf_GetTrustLevel( IDropDownButtonFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cmf_cf_CreateInstance( IDropDownButtonFactory *i, IInspectable *outer, IInspectable **inner, IDropDownButton **out )
{ cm_factory_t *f = cmf_from_cf( i ); return cm_create( f->cls, f->mk_iid, f->base_cls, f->base_fiid, outer, inner, (IInspectable **)out ); }
static const IDropDownButtonFactoryVtbl cmf_cf_vtbl = { cmf_cf_QI, cmf_cf_AddRef, cmf_cf_Release, cmf_cf_GetIids, cmf_cf_GetRuntimeClassName, cmf_cf_GetTrustLevel, cmf_cf_CreateInstance };

static cm_factory_t ddb_factory =
{ { &cmf_vtbl }, { &cmf_cf_vtbl }, RuntimeClass_Windows_UI_Xaml_Controls_DropDownButton, &IID_IDropDownButton, &IID_IDropDownButtonFactory, RuntimeClass_Windows_UI_Xaml_Controls_Button, &IID_IButtonFactory };
static cm_factory_t nvib_factory =
{ { &cmf_vtbl }, { &cmf_cf_vtbl }, RuntimeClass_Windows_UI_Xaml_Controls_NavigationViewItemBase, &IID_INavigationViewItemBase, &IID_INavigationViewItemBaseFactory, RuntimeClass_Windows_UI_Xaml_Controls_ListViewItem, &IID_IListViewItemFactory };
static cm_factory_t nvi_factory =
{ { &cmf_vtbl }, { &cmf_cf_vtbl }, L"Windows.UI.Xaml.Controls.NavigationViewItem", &IID_INavigationViewItem_local, &IID_INavigationViewItemFactory_local, RuntimeClass_Windows_UI_Xaml_Controls_ListViewItem, &IID_IListViewItemFactory };

/* ============================================================================
 * TreeViewNode (Windows.UI.Xaml.Controls.TreeViewNode)
 * ============================================================================ */
struct tvn_iter { IIterator_TreeViewNode iter_iface; LONG ref; ITreeViewNode **items; UINT32 count; UINT32 idx; };
static inline struct tvn_iter *tvni_from( IIterator_TreeViewNode *i ) { return CONTAINING_RECORD( i, struct tvn_iter, iter_iface ); }
static HRESULT WINAPI tvni_QI( IIterator_TreeViewNode *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IReferenceTracker_local )) { *o = NULL; return E_NOINTERFACE; } if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IIterator_TreeViewNode )) { *o = i; InterlockedIncrement( &tvni_from( i )->ref ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI tvni_AddRef( IIterator_TreeViewNode *i ) { return InterlockedIncrement( &tvni_from( i )->ref ); }
static ULONG WINAPI tvni_Release( IIterator_TreeViewNode *i ) { struct tvn_iter *it = tvni_from( i ); ULONG ref = InterlockedDecrement( &it->ref ); if (!ref) { UINT32 k; for (k = 0; k < it->count; k++) if (it->items[k]) ITreeViewNode_Release( it->items[k] ); free( it->items ); free( it ); } return ref; }
static HRESULT WINAPI tvni_GetIids( IIterator_TreeViewNode *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tvni_GetRuntimeClassName( IIterator_TreeViewNode *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI tvni_GetTrustLevel( IIterator_TreeViewNode *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tvni_get_Current( IIterator_TreeViewNode *i, ITreeViewNode **v ) { struct tvn_iter *it = tvni_from( i ); if (it->idx >= it->count) { *v = NULL; return E_BOUNDS; } *v = it->items[it->idx]; if (*v) ITreeViewNode_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tvni_get_HasCurrent( IIterator_TreeViewNode *i, boolean *v ) { *v = (tvni_from( i )->idx < tvni_from( i )->count); return S_OK; }
static HRESULT WINAPI tvni_MoveNext( IIterator_TreeViewNode *i, boolean *v ) { struct tvn_iter *it = tvni_from( i ); if (it->idx < it->count) it->idx++; *v = (it->idx < it->count); return S_OK; }
static HRESULT WINAPI tvni_GetMany( IIterator_TreeViewNode *i, UINT32 cap, ITreeViewNode **items, UINT32 *a ) { struct tvn_iter *it = tvni_from( i ); UINT32 n = 0; while (n < cap && it->idx < it->count) { items[n] = it->items[it->idx++]; if (items[n]) ITreeViewNode_AddRef( items[n] ); n++; } *a = n; return S_OK; }
static const IIterator_TreeViewNodeVtbl tvni_vtbl = { tvni_QI, tvni_AddRef, tvni_Release, tvni_GetIids, tvni_GetRuntimeClassName, tvni_GetTrustLevel, tvni_get_Current, tvni_get_HasCurrent, tvni_MoveNext, tvni_GetMany };

struct tvn_vec { IVector_TreeViewNode vec_iface; IVectorView_TreeViewNode view_iface; IIterable_TreeViewNode iter_iface; LONG ref; ITreeViewNode **items; UINT32 count; UINT32 cap; };
static inline struct tvn_vec *tvnv_from( IVector_TreeViewNode *i ) { return CONTAINING_RECORD( i, struct tvn_vec, vec_iface ); }
static HRESULT WINAPI tvnv_QI( IVector_TreeViewNode *i, REFIID r, void **o )
{
    struct tvn_vec *v = tvnv_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker_local )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IVector_TreeViewNode )) { *o = &v->vec_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IVectorView_TreeViewNode )) { *o = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_TreeViewNode )) { *o = &v->iter_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tvnv_AddRef( IVector_TreeViewNode *i ) { return InterlockedIncrement( &tvnv_from( i )->ref ); }
static ULONG WINAPI tvnv_Release( IVector_TreeViewNode *i ) { struct tvn_vec *v = tvnv_from( i ); ULONG ref = InterlockedDecrement( &v->ref ); if (!ref) { UINT32 k; for (k = 0; k < v->count; k++) if (v->items[k]) ITreeViewNode_Release( v->items[k] ); free( v->items ); free( v ); } return ref; }
static HRESULT WINAPI tvnv_GetIids( IVector_TreeViewNode *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tvnv_GetRuntimeClassName( IVector_TreeViewNode *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI tvnv_GetTrustLevel( IVector_TreeViewNode *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tvnv_GetAt( IVector_TreeViewNode *i, UINT32 idx, ITreeViewNode **val ) { struct tvn_vec *v = tvnv_from( i ); if (idx >= v->count) { *val = NULL; return E_BOUNDS; } *val = v->items[idx]; if (*val) ITreeViewNode_AddRef( *val ); return S_OK; }
static HRESULT WINAPI tvnv_get_Size( IVector_TreeViewNode *i, UINT32 *val ) { *val = tvnv_from( i )->count; return S_OK; }
static HRESULT WINAPI tvnv_GetView( IVector_TreeViewNode *i, IVectorView_TreeViewNode **val ) { struct tvn_vec *v = tvnv_from( i ); *val = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; }
static HRESULT WINAPI tvnv_IndexOf( IVector_TreeViewNode *i, ITreeViewNode *el, UINT32 *idx, BOOLEAN *f ) { struct tvn_vec *v = tvnv_from( i ); UINT32 k; *idx = 0; *f = FALSE; for (k = 0; k < v->count; k++) if (v->items[k] == el) { *idx = k; *f = TRUE; return S_OK; } return S_OK; }
static HRESULT WINAPI tvnv_SetAt( IVector_TreeViewNode *i, UINT32 idx, ITreeViewNode *el ) { struct tvn_vec *v = tvnv_from( i ); if (idx >= v->count) return E_BOUNDS; if (el) ITreeViewNode_AddRef( el ); if (v->items[idx]) ITreeViewNode_Release( v->items[idx] ); v->items[idx] = el; return S_OK; }
static HRESULT WINAPI tvnv_InsertAt( IVector_TreeViewNode *i, UINT32 idx, ITreeViewNode *el ) { struct tvn_vec *v = tvnv_from( i ); if (idx > v->count) return E_BOUNDS; if (v->count >= v->cap) { UINT32 nc = v->cap ? v->cap * 2 : 4; ITreeViewNode **a = realloc( v->items, nc * sizeof(*a) ); if (!a) return E_OUTOFMEMORY; v->items = a; v->cap = nc; } if (idx < v->count) memmove( &v->items[idx + 1], &v->items[idx], (v->count - idx) * sizeof(*v->items) ); v->items[idx] = el; if (el) ITreeViewNode_AddRef( el ); v->count++; return S_OK; }
static HRESULT WINAPI tvnv_RemoveAt( IVector_TreeViewNode *i, UINT32 idx ) { struct tvn_vec *v = tvnv_from( i ); if (idx >= v->count) return E_BOUNDS; if (v->items[idx]) ITreeViewNode_Release( v->items[idx] ); if (idx + 1 < v->count) memmove( &v->items[idx], &v->items[idx + 1], (v->count - idx - 1) * sizeof(*v->items) ); v->count--; return S_OK; }
static HRESULT WINAPI tvnv_Append( IVector_TreeViewNode *i, ITreeViewNode *el ) { return tvnv_InsertAt( i, tvnv_from( i )->count, el ); }
static HRESULT WINAPI tvnv_RemoveAtEnd( IVector_TreeViewNode *i ) { struct tvn_vec *v = tvnv_from( i ); if (!v->count) return E_BOUNDS; return tvnv_RemoveAt( i, v->count - 1 ); }
static HRESULT WINAPI tvnv_Clear( IVector_TreeViewNode *i ) { struct tvn_vec *v = tvnv_from( i ); UINT32 k; for (k = 0; k < v->count; k++) if (v->items[k]) ITreeViewNode_Release( v->items[k] ); v->count = 0; return S_OK; }
static HRESULT WINAPI tvnv_GetMany( IVector_TreeViewNode *i, UINT32 s, UINT32 c, ITreeViewNode **items, UINT32 *a ) { struct tvn_vec *v = tvnv_from( i ); UINT32 n = 0; while (n < c && s + n < v->count) { items[n] = v->items[s + n]; if (items[n]) ITreeViewNode_AddRef( items[n] ); n++; } *a = n; return S_OK; }
static HRESULT WINAPI tvnv_ReplaceAll( IVector_TreeViewNode *i, UINT32 c, ITreeViewNode **items ) { UINT32 k; tvnv_Clear( i ); for (k = 0; k < c; k++) tvnv_Append( i, items[k] ); return S_OK; }
static const IVector_TreeViewNodeVtbl tvnv_vtbl = { tvnv_QI, tvnv_AddRef, tvnv_Release, tvnv_GetIids, tvnv_GetRuntimeClassName, tvnv_GetTrustLevel, tvnv_GetAt, tvnv_get_Size, tvnv_GetView, tvnv_IndexOf, tvnv_SetAt, tvnv_InsertAt, tvnv_RemoveAt, tvnv_Append, tvnv_RemoveAtEnd, tvnv_Clear, tvnv_GetMany, tvnv_ReplaceAll };
static inline struct tvn_vec *tvnv_from_vv( IVectorView_TreeViewNode *i ) { return CONTAINING_RECORD( i, struct tvn_vec, view_iface ); }
static HRESULT WINAPI tvnv_vv_QI( IVectorView_TreeViewNode *i, REFIID r, void **o ) { return tvnv_QI( &tvnv_from_vv( i )->vec_iface, r, o ); }
static ULONG WINAPI tvnv_vv_AddRef( IVectorView_TreeViewNode *i ) { return tvnv_AddRef( &tvnv_from_vv( i )->vec_iface ); }
static ULONG WINAPI tvnv_vv_Release( IVectorView_TreeViewNode *i ) { return tvnv_Release( &tvnv_from_vv( i )->vec_iface ); }
static HRESULT WINAPI tvnv_vv_GetIids( IVectorView_TreeViewNode *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tvnv_vv_GetRuntimeClassName( IVectorView_TreeViewNode *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI tvnv_vv_GetTrustLevel( IVectorView_TreeViewNode *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tvnv_vv_GetAt( IVectorView_TreeViewNode *i, UINT32 idx, ITreeViewNode **v ) { return tvnv_GetAt( &tvnv_from_vv( i )->vec_iface, idx, v ); }
static HRESULT WINAPI tvnv_vv_get_Size( IVectorView_TreeViewNode *i, UINT32 *v ) { return tvnv_get_Size( &tvnv_from_vv( i )->vec_iface, v ); }
static HRESULT WINAPI tvnv_vv_IndexOf( IVectorView_TreeViewNode *i, ITreeViewNode *el, UINT32 *idx, BOOLEAN *f ) { return tvnv_IndexOf( &tvnv_from_vv( i )->vec_iface, el, idx, f ); }
static HRESULT WINAPI tvnv_vv_GetMany( IVectorView_TreeViewNode *i, UINT32 s, UINT32 c, ITreeViewNode **items, UINT32 *a ) { return tvnv_GetMany( &tvnv_from_vv( i )->vec_iface, s, c, items, a ); }
static const IVectorView_TreeViewNodeVtbl tvnv_vv_vtbl = { tvnv_vv_QI, tvnv_vv_AddRef, tvnv_vv_Release, tvnv_vv_GetIids, tvnv_vv_GetRuntimeClassName, tvnv_vv_GetTrustLevel, tvnv_vv_GetAt, tvnv_vv_get_Size, tvnv_vv_IndexOf, tvnv_vv_GetMany };
static inline struct tvn_vec *tvnv_from_ib( IIterable_TreeViewNode *i ) { return CONTAINING_RECORD( i, struct tvn_vec, iter_iface ); }
static HRESULT WINAPI tvnv_ib_QI( IIterable_TreeViewNode *i, REFIID r, void **o ) { return tvnv_QI( &tvnv_from_ib( i )->vec_iface, r, o ); }
static ULONG WINAPI tvnv_ib_AddRef( IIterable_TreeViewNode *i ) { return tvnv_AddRef( &tvnv_from_ib( i )->vec_iface ); }
static ULONG WINAPI tvnv_ib_Release( IIterable_TreeViewNode *i ) { return tvnv_Release( &tvnv_from_ib( i )->vec_iface ); }
static HRESULT WINAPI tvnv_ib_GetIids( IIterable_TreeViewNode *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tvnv_ib_GetRuntimeClassName( IIterable_TreeViewNode *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI tvnv_ib_GetTrustLevel( IIterable_TreeViewNode *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tvnv_ib_First( IIterable_TreeViewNode *i, IIterator_TreeViewNode **v )
{ struct tvn_vec *vec = tvnv_from_ib( i ); struct tvn_iter *it = calloc( 1, sizeof(*it) ); UINT32 k; if (!it) return E_OUTOFMEMORY; it->iter_iface.lpVtbl = &tvni_vtbl; it->ref = 1; it->count = vec->count; if (vec->count) { it->items = calloc( vec->count, sizeof(*it->items) ); for (k = 0; k < vec->count; k++) { it->items[k] = vec->items[k]; if (it->items[k]) ITreeViewNode_AddRef( it->items[k] ); } } *v = &it->iter_iface; return S_OK; }
static const IIterable_TreeViewNodeVtbl tvnv_ib_vtbl = { tvnv_ib_QI, tvnv_ib_AddRef, tvnv_ib_Release, tvnv_ib_GetIids, tvnv_ib_GetRuntimeClassName, tvnv_ib_GetTrustLevel, tvnv_ib_First };
static IVector_TreeViewNode *tvn_vec_create( void ) { struct tvn_vec *v = calloc( 1, sizeof(*v) ); if (!v) return NULL; v->vec_iface.lpVtbl = &tvnv_vtbl; v->view_iface.lpVtbl = &tvnv_vv_vtbl; v->iter_iface.lpVtbl = &tvnv_ib_vtbl; v->ref = 1; return &v->vec_iface; }

struct tree_view_node
{
    IInspectable inner;
    ITreeViewNode ITreeViewNode_iface;
    IInspectable *outer;
    IInspectable *base_inner;
    LONG ref;
    IInspectable *content;
    ITreeViewNode *parent;
    boolean is_expanded;
    INT32 depth;
    IVector_TreeViewNode *children;
};
static inline struct tree_view_node *tvn_from_in( IInspectable *i ) { return CONTAINING_RECORD( i, struct tree_view_node, inner ); }
static inline struct tree_view_node *tvn_from_if( ITreeViewNode *i ) { return CONTAINING_RECORD( i, struct tree_view_node, ITreeViewNode_iface ); }
static HRESULT WINAPI tvn_in_QI( IInspectable *i, REFIID r, void **o )
{
    struct tree_view_node *n = tvn_from_in( i ); if (!o) return E_POINTER; *o = NULL;
    if (IsEqualGUID( r, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject )) { *o = &n->inner; InterlockedIncrement( &n->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_ITreeViewNode )) { *o = &n->ITreeViewNode_iface; IInspectable_AddRef( n->outer ); return S_OK; }
    if (n->base_inner) return IInspectable_QueryInterface( n->base_inner, r, o );
    return E_NOINTERFACE;
}
static ULONG WINAPI tvn_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &tvn_from_in( i )->ref ); }
static ULONG WINAPI tvn_in_Release( IInspectable *i )
{ struct tree_view_node *n = tvn_from_in( i ); ULONG ref = InterlockedDecrement( &n->ref ); if (!ref) { if (n->content) IInspectable_Release( n->content ); if (n->children) IVector_TreeViewNode_Release( n->children ); if (n->base_inner) IInspectable_Release( n->base_inner ); free( n ); } return ref; }
static HRESULT WINAPI tvn_in_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tvn_in_GetRuntimeClassName( IInspectable *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_TreeViewNode, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_TreeViewNode ), n ); }
static HRESULT WINAPI tvn_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl tvn_in_vtbl = { tvn_in_QI, tvn_in_AddRef, tvn_in_Release, tvn_in_GetIids, tvn_in_GetRuntimeClassName, tvn_in_GetTrustLevel };

static HRESULT WINAPI tvn_QI( ITreeViewNode *i, REFIID r, void **o ) { return IInspectable_QueryInterface( tvn_from_if( i )->outer, r, o ); }
static ULONG WINAPI tvn_AddRef( ITreeViewNode *i ) { return IInspectable_AddRef( tvn_from_if( i )->outer ); }
static ULONG WINAPI tvn_Release( ITreeViewNode *i ) { return IInspectable_Release( tvn_from_if( i )->outer ); }
static HRESULT WINAPI tvn_GetIids( ITreeViewNode *i, ULONG *c, IID **id ) { return IInspectable_GetIids( tvn_from_if( i )->outer, c, id ); }
static HRESULT WINAPI tvn_GetRuntimeClassName( ITreeViewNode *i, HSTRING *n ) { return IInspectable_GetRuntimeClassName( tvn_from_if( i )->outer, n ); }
static HRESULT WINAPI tvn_GetTrustLevel( ITreeViewNode *i, TrustLevel *t ) { return IInspectable_GetTrustLevel( tvn_from_if( i )->outer, t ); }
static HRESULT WINAPI tvn_get_Content( ITreeViewNode *i, IInspectable **v ) { *v = tvn_from_if( i )->content; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tvn_put_Content( ITreeViewNode *i, IInspectable *v ) { struct tree_view_node *n = tvn_from_if( i ); if (n->content) IInspectable_Release( n->content ); n->content = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI tvn_get_Parent( ITreeViewNode *i, ITreeViewNode **v ) { *v = tvn_from_if( i )->parent; if (*v) ITreeViewNode_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tvn_get_IsExpanded( ITreeViewNode *i, boolean *v ) { *v = tvn_from_if( i )->is_expanded; return S_OK; }
static HRESULT WINAPI tvn_put_IsExpanded( ITreeViewNode *i, boolean v ) { tvn_from_if( i )->is_expanded = v; return S_OK; }
static HRESULT WINAPI tvn_get_HasChildren( ITreeViewNode *i, boolean *v ) { struct tree_view_node *n = tvn_from_if( i ); UINT32 sz = 0; if (n->children) IVector_TreeViewNode_get_Size( n->children, &sz ); *v = (sz > 0); return S_OK; }
static HRESULT WINAPI tvn_get_Depth( ITreeViewNode *i, INT32 *v ) { *v = tvn_from_if( i )->depth; return S_OK; }
static HRESULT WINAPI tvn_get_Children( ITreeViewNode *i, IVector_TreeViewNode **v ) { struct tree_view_node *n = tvn_from_if( i ); if (!n->children) n->children = tvn_vec_create(); *v = n->children; if (*v) IVector_TreeViewNode_AddRef( *v ); return S_OK; }
static const ITreeViewNodeVtbl tvn_vtbl = { tvn_QI, tvn_AddRef, tvn_Release, tvn_GetIids, tvn_GetRuntimeClassName, tvn_GetTrustLevel, tvn_get_Content, tvn_put_Content, tvn_get_Parent, tvn_get_IsExpanded, tvn_put_IsExpanded, tvn_get_HasChildren, tvn_get_Depth, tvn_get_Children };

static HRESULT tvn_create( IInspectable *outer, IInspectable **inner, ITreeViewNode **out )
{
    struct tree_view_node *n; if (!out) return E_POINTER; if (inner) *inner = NULL; *out = NULL; if (outer && !inner) return E_INVALIDARG;
    n = calloc( 1, sizeof(*n) ); if (!n) return E_OUTOFMEMORY;
    n->inner.lpVtbl = &tvn_in_vtbl; n->ITreeViewNode_iface.lpVtbl = &tvn_vtbl;
    n->outer = outer ? outer : &n->inner; n->ref = 1; n->depth = -1;
    n->base_inner = compose_base_class( RuntimeClass_Windows_UI_Xaml_DependencyObject, &IID_IDependencyObjectFactory, n->outer );
    if (inner) { *inner = &n->inner; *out = &n->ITreeViewNode_iface; IInspectable_AddRef( n->outer ); } else *out = &n->ITreeViewNode_iface;
    return S_OK;
}

struct tvn_factory { IActivationFactory af; ITreeViewNodeFactory cf; };
static struct tvn_factory tvnf_inst;
static HRESULT WINAPI tvnf_QI( IActivationFactory *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &tvnf_inst.af; return S_OK; } if (IsEqualGUID( r, &IID_ITreeViewNodeFactory )) { *o = &tvnf_inst.cf; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI tvnf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return tvn_create( NULL, NULL, (ITreeViewNode **)o ); }
static const IActivationFactoryVtbl tvnf_vtbl = { tvnf_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel, tvnf_ActivateInstance };
static HRESULT WINAPI tvnf_cf_QI( ITreeViewNodeFactory *i, REFIID r, void **o ) { return tvnf_QI( &tvnf_inst.af, r, o ); }
static ULONG WINAPI tvnf_cf_AddRef( ITreeViewNodeFactory *i ) { return 2; }
static ULONG WINAPI tvnf_cf_Release( ITreeViewNodeFactory *i ) { return 1; }
static HRESULT WINAPI tvnf_cf_GetIids( ITreeViewNodeFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tvnf_cf_GetRuntimeClassName( ITreeViewNodeFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI tvnf_cf_GetTrustLevel( ITreeViewNodeFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tvnf_cf_CreateInstance( ITreeViewNodeFactory *i, IInspectable *outer, IInspectable **inner, ITreeViewNode **out ) { return tvn_create( outer, inner, out ); }
static const ITreeViewNodeFactoryVtbl tvnf_cf_vtbl = { tvnf_cf_QI, tvnf_cf_AddRef, tvnf_cf_Release, tvnf_cf_GetIids, tvnf_cf_GetRuntimeClassName, tvnf_cf_GetTrustLevel, tvnf_cf_CreateInstance };
static struct tvn_factory tvnf_inst = { { &tvnf_vtbl }, { &tvnf_cf_vtbl } };

/* ============================================================================
 * DLL Entry Points
 * ============================================================================ */
HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buf = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p\n", debugstr_hstring( classid ), factory );
    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!buf || !*buf) return CLASS_E_CLASSNOTAVAILABLE;

    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush ))
        return IActivationFactory_QueryInterface( &abf_inst.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Controls_DropDownButton ))
        return IActivationFactory_QueryInterface( &ddb_factory.af, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Controls_NavigationViewItemBase ))
        return IActivationFactory_QueryInterface( &nvib_factory.af, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, L"Windows.UI.Xaml.Controls.NavigationViewItem" ))
        return IActivationFactory_QueryInterface( &nvi_factory.af, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Controls_TreeViewNode ))
        return IActivationFactory_QueryInterface( &tvnf_inst.af, &IID_IActivationFactory, (void **)factory );

    /* Forward all other Windows.UI.Xaml.* classes (e.g. LayoutInformation) to windows.ui.xaml.dll */
    if (!wcsncmp( buf, L"Windows.UI.Xaml.", 16 ))
    {
        HMODULE hmod = LoadLibraryW( L"windows.ui.xaml.dll" );
        if (hmod)
        {
            HRESULT (WINAPI *pfn)( HSTRING, IActivationFactory ** ) =
                (void *)GetProcAddress( hmod, "DllGetActivationFactory" );
            if (pfn)
            {
                HRESULT hr = pfn( classid, factory );
                if (SUCCEEDED(hr)) return hr;
            }
        }
    }

    FIXME( "Runtime class %s not implemented.\n", debugstr_w( buf ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **out )
{
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    return S_FALSE;
}

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls( hinst );
    return TRUE;
}
