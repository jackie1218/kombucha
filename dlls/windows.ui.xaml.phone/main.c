/* WinRT Windows.UI.Xaml.Phone Companion DLL
 * Hosts all 7 NavigationTransitionInfo / NavigationThemeTransition classes:
 *   DrillInNavigationTransitionInfo
 *   SuppressNavigationTransitionInfo
 *   EntranceNavigationTransitionInfo
 *   SlideNavigationTransitionInfo
 *   CommonNavigationTransitionInfo
 *   ContinuumNavigationTransitionInfo
 *   NavigationThemeTransition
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
#define WIDL_using_Windows_UI_Xaml
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Windows_UI_Xaml_Controls
#define WIDL_using_Windows_UI_Xaml_Media_Animation

#include "windows.foundation.h"
#include "windows.ui.xaml.interop.h"
#include "windows.ui.xaml.h"
#include "windows.ui.xaml.controls.h"
#include "windows.ui.xaml.media.animation.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml_phone);

/* IReferenceTracker MUST always return E_NOINTERFACE */
static const GUID IID_IReferenceTracker_local =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

/* Clean-room IIDs matching classes.idl for the 3 additional Phone transition classes */
static const GUID IID_ICommonNavigationTransitionInfo_local =
    { 0xe5b2e83c, 0x1c2d, 0x4a5e, { 0x9a, 0x1b, 0x42, 0xf0, 0x7d, 0x8e, 0x1a, 0x01 } };
static const GUID IID_ICommonNavigationTransitionInfoStatics_local =
    { 0xe5b2e83c, 0x1c2d, 0x4a5e, { 0x9a, 0x1b, 0x42, 0xf0, 0x7d, 0x8e, 0x1a, 0x02 } };
static const GUID IID_IContinuumNavigationTransitionInfo_local =
    { 0xe5b2e83c, 0x1c2d, 0x4a5e, { 0x9a, 0x1b, 0x42, 0xf0, 0x7d, 0x8e, 0x1a, 0x03 } };
static const GUID IID_IContinuumNavigationTransitionInfoStatics_local =
    { 0xe5b2e83c, 0x1c2d, 0x4a5e, { 0x9a, 0x1b, 0x42, 0xf0, 0x7d, 0x8e, 0x1a, 0x04 } };
static const GUID IID_INavigationThemeTransition_local =
    { 0xe5b2e83c, 0x1c2d, 0x4a5e, { 0x9a, 0x1b, 0x42, 0xf0, 0x7d, 0x8e, 0x1a, 0x05 } };
static const GUID IID_INavigationThemeTransitionStatics_local =
    { 0xe5b2e83c, 0x1c2d, 0x4a5e, { 0x9a, 0x1b, 0x42, 0xf0, 0x7d, 0x8e, 0x1a, 0x06 } };

static ULONG WINAPI static_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI static_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI static_af_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI static_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI static_af_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

/* Helper: register a DependencyProperty via Windows.UI.Xaml.DependencyProperty */
static HRESULT register_remote_dp( const WCHAR *owner_cls, const WCHAR *prop_name,
                                   BOOL attached, IDependencyProperty **slot, IDependencyProperty **out )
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
            if (attached)
                IDependencyPropertyStatics_RegisterAttached( statics, prop_hs, pt, ot, NULL, slot );
            else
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

/* Helper: compose a base class from Windows.UI.Xaml.dll via RoGetActivationFactory */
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

static IInspectable *compose_nav_transition_info_base( IInspectable *outer )
{
    IInspectable *base = compose_base_class( RuntimeClass_Windows_UI_Xaml_Media_Animation_NavigationTransitionInfo,
                                             &IID_INavigationTransitionInfoFactory, outer );
    if (!base)
        base = compose_base_class( RuntimeClass_Windows_UI_Xaml_DependencyObject,
                                   &IID_IDependencyObjectFactory, outer );
    return base;
}

/* Helpers for attached boolean properties on UIElement/DependencyObject */
static HRESULT get_attached_bool( IUnknown *elem, IDependencyProperty *dp, boolean *result )
{
    IDependencyObject *dobj = NULL;
    IInspectable *val = NULL;
    IPropertyValue *pv = NULL;
    boolean b = FALSE;

    if (!result) return E_POINTER;
    *result = FALSE;
    if (!elem || !dp) return S_OK;
    if (SUCCEEDED(IUnknown_QueryInterface( elem, &IID_IDependencyObject, (void **)&dobj )) && dobj)
    {
        if (SUCCEEDED(IDependencyObject_GetValue( dobj, dp, &val )) && val)
        {
            if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )) && pv)
            {
                IPropertyValue_GetBoolean( pv, &b );
                IPropertyValue_Release( pv );
            }
            IInspectable_Release( val );
        }
        IDependencyObject_Release( dobj );
    }
    *result = b;
    return S_OK;
}

static HRESULT set_attached_bool( IUnknown *elem, IDependencyProperty *dp, boolean value )
{
    IDependencyObject *dobj = NULL;
    IPropertyValueStatics *pvs = NULL;
    IInspectable *boxed = NULL;
    HSTRING pv_cls = NULL;

    if (!elem || !dp) return S_OK;
    if (FAILED(IUnknown_QueryInterface( elem, &IID_IDependencyObject, (void **)&dobj )) || !dobj)
        return S_OK;

    WindowsCreateString( RuntimeClass_Windows_Foundation_PropertyValue,
                         wcslen( RuntimeClass_Windows_Foundation_PropertyValue ), &pv_cls );
    if (SUCCEEDED(RoGetActivationFactory( pv_cls, &IID_IPropertyValueStatics, (void **)&pvs )) && pvs)
    {
        if (SUCCEEDED(IPropertyValueStatics_CreateBoolean( pvs, value, &boxed )) && boxed)
        {
            IDependencyObject_SetValue( dobj, dp, boxed );
            IInspectable_Release( boxed );
        }
        IPropertyValueStatics_Release( pvs );
    }
    if (pv_cls) WindowsDeleteString( pv_cls );
    IDependencyObject_Release( dobj );
    return S_OK;
}

/* ============================================================================
 * 1. DrillInNavigationTransitionInfo
 * ============================================================================ */
struct drillin_nti {
    IDrillInNavigationTransitionInfo iface;
    LONG ref;
    IInspectable *base_inner;
};

static inline struct drillin_nti *drillin_from_iface( IDrillInNavigationTransitionInfo *i )
{
    return CONTAINING_RECORD( i, struct drillin_nti, iface );
}

static HRESULT WINAPI drillin_QI( IDrillInNavigationTransitionInfo *iface, REFIID riid, void **out )
{
    struct drillin_nti *this = drillin_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IDrillInNavigationTransitionInfo ))
    {
        *out = &this->iface;
        IDrillInNavigationTransitionInfo_AddRef( iface );
        return S_OK;
    }
    if (this->base_inner) return IInspectable_QueryInterface( this->base_inner, riid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI drillin_AddRef( IDrillInNavigationTransitionInfo *iface )
{
    return InterlockedIncrement( &drillin_from_iface( iface )->ref );
}

static ULONG WINAPI drillin_Release( IDrillInNavigationTransitionInfo *iface )
{
    struct drillin_nti *this = drillin_from_iface( iface );
    ULONG r = InterlockedDecrement( &this->ref );
    if (!r)
    {
        if (this->base_inner) IInspectable_Release( this->base_inner );
        free( this );
    }
    return r;
}

static HRESULT WINAPI drillin_GetIids( IDrillInNavigationTransitionInfo *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI drillin_GetRuntimeClassName( IDrillInNavigationTransitionInfo *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_Animation_DrillInNavigationTransitionInfo,
                                wcslen( RuntimeClass_Windows_UI_Xaml_Media_Animation_DrillInNavigationTransitionInfo ), n );
}
static HRESULT WINAPI drillin_GetTrustLevel( IDrillInNavigationTransitionInfo *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static const IDrillInNavigationTransitionInfoVtbl drillin_vtbl = {
    drillin_QI, drillin_AddRef, drillin_Release, drillin_GetIids, drillin_GetRuntimeClassName, drillin_GetTrustLevel
};

static HRESULT WINAPI drillin_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    {
        *out = iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static HRESULT WINAPI drillin_af_Activate( IActivationFactory *iface, IInspectable **out )
{
    struct drillin_nti *obj;
    if (!out) return E_POINTER;
    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    obj->iface.lpVtbl = &drillin_vtbl;
    obj->ref = 1;
    obj->base_inner = compose_nav_transition_info_base( (IInspectable *)&obj->iface );
    *out = (IInspectable *)&obj->iface;
    return S_OK;
}

static const IActivationFactoryVtbl drillin_af_vtbl = {
    drillin_af_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel,
    drillin_af_Activate
};
static IActivationFactory drillin_factory = { &drillin_af_vtbl };

/* ============================================================================
 * 2. SuppressNavigationTransitionInfo
 * ============================================================================ */
struct suppress_nti {
    ISuppressNavigationTransitionInfo iface;
    LONG ref;
    IInspectable *base_inner;
};

static inline struct suppress_nti *suppress_from_iface( ISuppressNavigationTransitionInfo *i )
{
    return CONTAINING_RECORD( i, struct suppress_nti, iface );
}

static HRESULT WINAPI suppress_QI( ISuppressNavigationTransitionInfo *iface, REFIID riid, void **out )
{
    struct suppress_nti *this = suppress_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_ISuppressNavigationTransitionInfo ))
    {
        *out = &this->iface;
        ISuppressNavigationTransitionInfo_AddRef( iface );
        return S_OK;
    }
    if (this->base_inner) return IInspectable_QueryInterface( this->base_inner, riid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI suppress_AddRef( ISuppressNavigationTransitionInfo *iface )
{
    return InterlockedIncrement( &suppress_from_iface( iface )->ref );
}

static ULONG WINAPI suppress_Release( ISuppressNavigationTransitionInfo *iface )
{
    struct suppress_nti *this = suppress_from_iface( iface );
    ULONG r = InterlockedDecrement( &this->ref );
    if (!r)
    {
        if (this->base_inner) IInspectable_Release( this->base_inner );
        free( this );
    }
    return r;
}

static HRESULT WINAPI suppress_GetIids( ISuppressNavigationTransitionInfo *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI suppress_GetRuntimeClassName( ISuppressNavigationTransitionInfo *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_Animation_SuppressNavigationTransitionInfo,
                                wcslen( RuntimeClass_Windows_UI_Xaml_Media_Animation_SuppressNavigationTransitionInfo ), n );
}
static HRESULT WINAPI suppress_GetTrustLevel( ISuppressNavigationTransitionInfo *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static const ISuppressNavigationTransitionInfoVtbl suppress_vtbl = {
    suppress_QI, suppress_AddRef, suppress_Release, suppress_GetIids, suppress_GetRuntimeClassName, suppress_GetTrustLevel
};

static HRESULT WINAPI suppress_af_Activate( IActivationFactory *iface, IInspectable **out )
{
    struct suppress_nti *obj;
    if (!out) return E_POINTER;
    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    obj->iface.lpVtbl = &suppress_vtbl;
    obj->ref = 1;
    obj->base_inner = compose_nav_transition_info_base( (IInspectable *)&obj->iface );
    *out = (IInspectable *)&obj->iface;
    return S_OK;
}

static const IActivationFactoryVtbl suppress_af_vtbl = {
    drillin_af_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel,
    suppress_af_Activate
};
static IActivationFactory suppress_factory = { &suppress_af_vtbl };

/* ============================================================================
 * 3. EntranceNavigationTransitionInfo
 * ============================================================================ */
static IDependencyProperty *g_dp_entrance_is_target = NULL;

struct entrance_nti {
    IEntranceNavigationTransitionInfo iface;
    LONG ref;
    IInspectable *base_inner;
};

static inline struct entrance_nti *entrance_from_iface( IEntranceNavigationTransitionInfo *i )
{
    return CONTAINING_RECORD( i, struct entrance_nti, iface );
}

static HRESULT WINAPI entrance_QI( IEntranceNavigationTransitionInfo *iface, REFIID riid, void **out )
{
    struct entrance_nti *this = entrance_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IEntranceNavigationTransitionInfo ))
    {
        *out = &this->iface;
        IEntranceNavigationTransitionInfo_AddRef( iface );
        return S_OK;
    }
    if (this->base_inner) return IInspectable_QueryInterface( this->base_inner, riid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI entrance_AddRef( IEntranceNavigationTransitionInfo *iface )
{
    return InterlockedIncrement( &entrance_from_iface( iface )->ref );
}

static ULONG WINAPI entrance_Release( IEntranceNavigationTransitionInfo *iface )
{
    struct entrance_nti *this = entrance_from_iface( iface );
    ULONG r = InterlockedDecrement( &this->ref );
    if (!r)
    {
        if (this->base_inner) IInspectable_Release( this->base_inner );
        free( this );
    }
    return r;
}

static HRESULT WINAPI entrance_GetIids( IEntranceNavigationTransitionInfo *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI entrance_GetRuntimeClassName( IEntranceNavigationTransitionInfo *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_Animation_EntranceNavigationTransitionInfo,
                                wcslen( RuntimeClass_Windows_UI_Xaml_Media_Animation_EntranceNavigationTransitionInfo ), n );
}
static HRESULT WINAPI entrance_GetTrustLevel( IEntranceNavigationTransitionInfo *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static const IEntranceNavigationTransitionInfoVtbl entrance_vtbl = {
    entrance_QI, entrance_AddRef, entrance_Release, entrance_GetIids, entrance_GetRuntimeClassName, entrance_GetTrustLevel
};

struct entrance_factory_obj {
    IActivationFactory af;
    IEntranceNavigationTransitionInfoStatics statics;
};
static struct entrance_factory_obj entrance_factory;

static HRESULT WINAPI entrance_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
        *out = &entrance_factory.af;
    else if (IsEqualGUID( riid, &IID_IEntranceNavigationTransitionInfoStatics ))
        *out = &entrance_factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}

static HRESULT WINAPI entrance_af_Activate( IActivationFactory *iface, IInspectable **out )
{
    struct entrance_nti *obj;
    if (!out) return E_POINTER;
    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    obj->iface.lpVtbl = &entrance_vtbl;
    obj->ref = 1;
    obj->base_inner = compose_nav_transition_info_base( (IInspectable *)&obj->iface );
    *out = (IInspectable *)&obj->iface;
    return S_OK;
}

static const IActivationFactoryVtbl entrance_af_vtbl = {
    entrance_af_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel,
    entrance_af_Activate
};

static HRESULT WINAPI entrance_st_QI( IEntranceNavigationTransitionInfoStatics *i, REFIID r, void **o )
{
    return entrance_af_QI( &entrance_factory.af, r, o );
}
static ULONG WINAPI entrance_st_AddRef( IEntranceNavigationTransitionInfoStatics *i ) { return 2; }
static ULONG WINAPI entrance_st_Release( IEntranceNavigationTransitionInfoStatics *i ) { return 1; }
static HRESULT WINAPI entrance_st_GetIids( IEntranceNavigationTransitionInfoStatics *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI entrance_st_GetRuntimeClassName( IEntranceNavigationTransitionInfoStatics *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI entrance_st_GetTrustLevel( IEntranceNavigationTransitionInfoStatics *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI entrance_st_get_IsTargetElementProperty( IEntranceNavigationTransitionInfoStatics *i, IDependencyProperty **v )
{
    return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_EntranceNavigationTransitionInfo,
                               L"IsTargetElement", TRUE, &g_dp_entrance_is_target, v );
}

static HRESULT WINAPI entrance_st_GetIsTargetElement( IEntranceNavigationTransitionInfoStatics *i, IUIElement *elem, boolean *res )
{
    IDependencyProperty *dp = NULL;
    entrance_st_get_IsTargetElementProperty( i, &dp );
    get_attached_bool( (IUnknown *)elem, dp, res );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}

static HRESULT WINAPI entrance_st_SetIsTargetElement( IEntranceNavigationTransitionInfoStatics *i, IUIElement *elem, boolean val )
{
    IDependencyProperty *dp = NULL;
    entrance_st_get_IsTargetElementProperty( i, &dp );
    set_attached_bool( (IUnknown *)elem, dp, val );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}

static const IEntranceNavigationTransitionInfoStaticsVtbl entrance_st_vtbl = {
    entrance_st_QI, entrance_st_AddRef, entrance_st_Release,
    entrance_st_GetIids, entrance_st_GetRuntimeClassName, entrance_st_GetTrustLevel,
    entrance_st_get_IsTargetElementProperty, entrance_st_GetIsTargetElement, entrance_st_SetIsTargetElement
};
static struct entrance_factory_obj entrance_factory = { { &entrance_af_vtbl }, { &entrance_st_vtbl } };

/* ============================================================================
 * 4. SlideNavigationTransitionInfo
 * ============================================================================ */
static IDependencyProperty *g_dp_slide_effect = NULL;

struct slide_nti {
    ISlideNavigationTransitionInfo iface;
    ISlideNavigationTransitionInfo2 iface2;
    LONG ref;
    IInspectable *base_inner;
    SlideNavigationTransitionEffect effect;
};

static inline struct slide_nti *slide_from_iface( ISlideNavigationTransitionInfo *i )
{
    return CONTAINING_RECORD( i, struct slide_nti, iface );
}

static inline struct slide_nti *slide_from_iface2( ISlideNavigationTransitionInfo2 *i )
{
    return CONTAINING_RECORD( i, struct slide_nti, iface2 );
}

static HRESULT WINAPI slide_QI( ISlideNavigationTransitionInfo *iface, REFIID riid, void **out )
{
    struct slide_nti *this = slide_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_ISlideNavigationTransitionInfo ))
        *out = &this->iface;
    else if (IsEqualGUID( riid, &IID_ISlideNavigationTransitionInfo2 ))
        *out = &this->iface2;
    else if (this->base_inner)
        return IInspectable_QueryInterface( this->base_inner, riid, out );
    else
        return E_NOINTERFACE;
    ISlideNavigationTransitionInfo_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI slide_AddRef( ISlideNavigationTransitionInfo *iface )
{
    return InterlockedIncrement( &slide_from_iface( iface )->ref );
}

static ULONG WINAPI slide_Release( ISlideNavigationTransitionInfo *iface )
{
    struct slide_nti *this = slide_from_iface( iface );
    ULONG r = InterlockedDecrement( &this->ref );
    if (!r)
    {
        if (this->base_inner) IInspectable_Release( this->base_inner );
        free( this );
    }
    return r;
}

static HRESULT WINAPI slide_GetIids( ISlideNavigationTransitionInfo *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI slide_GetRuntimeClassName( ISlideNavigationTransitionInfo *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_Animation_SlideNavigationTransitionInfo,
                                wcslen( RuntimeClass_Windows_UI_Xaml_Media_Animation_SlideNavigationTransitionInfo ), n );
}
static HRESULT WINAPI slide_GetTrustLevel( ISlideNavigationTransitionInfo *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static const ISlideNavigationTransitionInfoVtbl slide_vtbl = {
    slide_QI, slide_AddRef, slide_Release, slide_GetIids, slide_GetRuntimeClassName, slide_GetTrustLevel
};

static HRESULT WINAPI slide2_QI( ISlideNavigationTransitionInfo2 *i, REFIID r, void **o ) { return slide_QI( &slide_from_iface2( i )->iface, r, o ); }
static ULONG WINAPI slide2_AddRef( ISlideNavigationTransitionInfo2 *i ) { return slide_AddRef( &slide_from_iface2( i )->iface ); }
static ULONG WINAPI slide2_Release( ISlideNavigationTransitionInfo2 *i ) { return slide_Release( &slide_from_iface2( i )->iface ); }
static HRESULT WINAPI slide2_GetIids( ISlideNavigationTransitionInfo2 *i, ULONG *c, IID **id ) { return slide_GetIids( &slide_from_iface2( i )->iface, c, id ); }
static HRESULT WINAPI slide2_GetRuntimeClassName( ISlideNavigationTransitionInfo2 *i, HSTRING *n ) { return slide_GetRuntimeClassName( &slide_from_iface2( i )->iface, n ); }
static HRESULT WINAPI slide2_GetTrustLevel( ISlideNavigationTransitionInfo2 *i, TrustLevel *t ) { return slide_GetTrustLevel( &slide_from_iface2( i )->iface, t ); }
static HRESULT WINAPI slide2_get_Effect( ISlideNavigationTransitionInfo2 *i, SlideNavigationTransitionEffect *v )
{
    if (!v) return E_POINTER;
    *v = slide_from_iface2( i )->effect;
    return S_OK;
}
static HRESULT WINAPI slide2_put_Effect( ISlideNavigationTransitionInfo2 *i, SlideNavigationTransitionEffect v )
{
    slide_from_iface2( i )->effect = v;
    return S_OK;
}

static const ISlideNavigationTransitionInfo2Vtbl slide2_vtbl = {
    slide2_QI, slide2_AddRef, slide2_Release, slide2_GetIids, slide2_GetRuntimeClassName, slide2_GetTrustLevel,
    slide2_get_Effect, slide2_put_Effect
};

struct slide_factory_obj {
    IActivationFactory af;
    ISlideNavigationTransitionInfoStatics2 statics2;
};
static struct slide_factory_obj slide_factory;

static HRESULT WINAPI slide_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
        *out = &slide_factory.af;
    else if (IsEqualGUID( riid, &IID_ISlideNavigationTransitionInfoStatics2 ))
        *out = &slide_factory.statics2;
    else return E_NOINTERFACE;
    return S_OK;
}

static HRESULT WINAPI slide_af_Activate( IActivationFactory *iface, IInspectable **out )
{
    struct slide_nti *obj;
    if (!out) return E_POINTER;
    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    obj->iface.lpVtbl = &slide_vtbl;
    obj->iface2.lpVtbl = &slide2_vtbl;
    obj->ref = 1;
    obj->effect = SlideNavigationTransitionEffect_FromBottom;
    obj->base_inner = compose_nav_transition_info_base( (IInspectable *)&obj->iface );
    *out = (IInspectable *)&obj->iface;
    return S_OK;
}

static const IActivationFactoryVtbl slide_af_vtbl = {
    slide_af_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel,
    slide_af_Activate
};

static HRESULT WINAPI slide_st2_QI( ISlideNavigationTransitionInfoStatics2 *i, REFIID r, void **o )
{
    return slide_af_QI( &slide_factory.af, r, o );
}
static ULONG WINAPI slide_st2_AddRef( ISlideNavigationTransitionInfoStatics2 *i ) { return 2; }
static ULONG WINAPI slide_st2_Release( ISlideNavigationTransitionInfoStatics2 *i ) { return 1; }
static HRESULT WINAPI slide_st2_GetIids( ISlideNavigationTransitionInfoStatics2 *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI slide_st2_GetRuntimeClassName( ISlideNavigationTransitionInfoStatics2 *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI slide_st2_GetTrustLevel( ISlideNavigationTransitionInfoStatics2 *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI slide_st2_get_EffectProperty( ISlideNavigationTransitionInfoStatics2 *i, IDependencyProperty **v )
{
    return register_remote_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_SlideNavigationTransitionInfo,
                               L"Effect", FALSE, &g_dp_slide_effect, v );
}

static const ISlideNavigationTransitionInfoStatics2Vtbl slide_st2_vtbl = {
    slide_st2_QI, slide_st2_AddRef, slide_st2_Release,
    slide_st2_GetIids, slide_st2_GetRuntimeClassName, slide_st2_GetTrustLevel,
    slide_st2_get_EffectProperty
};
static struct slide_factory_obj slide_factory = { { &slide_af_vtbl }, { &slide_st2_vtbl } };

/* ============================================================================
 * 5. CommonNavigationTransitionInfo
 * ============================================================================ */
static IDependencyProperty *g_dp_common_is_staggering = NULL;
static IDependencyProperty *g_dp_common_is_stagger_elem = NULL;

typedef struct ICommonNavigationTransitionInfoLocal ICommonNavigationTransitionInfoLocal;
typedef struct ICommonNavigationTransitionInfoLocalVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ICommonNavigationTransitionInfoLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ICommonNavigationTransitionInfoLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( ICommonNavigationTransitionInfoLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ICommonNavigationTransitionInfoLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ICommonNavigationTransitionInfoLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ICommonNavigationTransitionInfoLocal *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_IsStaggeringEnabled)( ICommonNavigationTransitionInfoLocal *, boolean * );
    HRESULT (STDMETHODCALLTYPE *put_IsStaggeringEnabled)( ICommonNavigationTransitionInfoLocal *, boolean );
} ICommonNavigationTransitionInfoLocalVtbl;
struct ICommonNavigationTransitionInfoLocal { const ICommonNavigationTransitionInfoLocalVtbl *lpVtbl; };

typedef struct ICommonNavigationTransitionInfoStaticsLocal ICommonNavigationTransitionInfoStaticsLocal;
typedef struct ICommonNavigationTransitionInfoStaticsLocalVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ICommonNavigationTransitionInfoStaticsLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ICommonNavigationTransitionInfoStaticsLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( ICommonNavigationTransitionInfoStaticsLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ICommonNavigationTransitionInfoStaticsLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ICommonNavigationTransitionInfoStaticsLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ICommonNavigationTransitionInfoStaticsLocal *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_IsStaggeringEnabledProperty)( ICommonNavigationTransitionInfoStaticsLocal *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_IsStaggerElementProperty)( ICommonNavigationTransitionInfoStaticsLocal *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *GetIsStaggerElement)( ICommonNavigationTransitionInfoStaticsLocal *, IUIElement *, boolean * );
    HRESULT (STDMETHODCALLTYPE *SetIsStaggerElement)( ICommonNavigationTransitionInfoStaticsLocal *, IUIElement *, boolean );
} ICommonNavigationTransitionInfoStaticsLocalVtbl;
struct ICommonNavigationTransitionInfoStaticsLocal { const ICommonNavigationTransitionInfoStaticsLocalVtbl *lpVtbl; };

struct common_nti {
    ICommonNavigationTransitionInfoLocal iface;
    LONG ref;
    IInspectable *base_inner;
    boolean is_staggering_enabled;
};

static inline struct common_nti *common_from_iface( ICommonNavigationTransitionInfoLocal *i )
{
    return CONTAINING_RECORD( i, struct common_nti, iface );
}

static HRESULT WINAPI common_QI( ICommonNavigationTransitionInfoLocal *iface, REFIID riid, void **out )
{
    struct common_nti *this = common_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_ICommonNavigationTransitionInfo_local ))
    {
        *out = &this->iface;
        InterlockedIncrement( &this->ref );
        return S_OK;
    }
    if (this->base_inner) return IInspectable_QueryInterface( this->base_inner, riid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI common_AddRef( ICommonNavigationTransitionInfoLocal *i ) { return InterlockedIncrement( &common_from_iface( i )->ref ); }
static ULONG WINAPI common_Release( ICommonNavigationTransitionInfoLocal *i )
{
    struct common_nti *this = common_from_iface( i );
    ULONG r = InterlockedDecrement( &this->ref );
    if (!r)
    {
        if (this->base_inner) IInspectable_Release( this->base_inner );
        free( this );
    }
    return r;
}
static HRESULT WINAPI common_GetIids( ICommonNavigationTransitionInfoLocal *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI common_GetRuntimeClassName( ICommonNavigationTransitionInfoLocal *i, HSTRING *n )
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Media.Animation.CommonNavigationTransitionInfo";
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI common_GetTrustLevel( ICommonNavigationTransitionInfoLocal *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI common_get_IsStaggeringEnabled( ICommonNavigationTransitionInfoLocal *i, boolean *v )
{
    if (!v) return E_POINTER;
    *v = common_from_iface( i )->is_staggering_enabled;
    return S_OK;
}
static HRESULT WINAPI common_put_IsStaggeringEnabled( ICommonNavigationTransitionInfoLocal *i, boolean v )
{
    common_from_iface( i )->is_staggering_enabled = v;
    return S_OK;
}

static const ICommonNavigationTransitionInfoLocalVtbl common_vtbl = {
    common_QI, common_AddRef, common_Release, common_GetIids, common_GetRuntimeClassName, common_GetTrustLevel,
    common_get_IsStaggeringEnabled, common_put_IsStaggeringEnabled
};

struct common_factory_obj {
    IActivationFactory af;
    ICommonNavigationTransitionInfoStaticsLocal statics;
};
static struct common_factory_obj common_factory;

static HRESULT WINAPI common_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
        *out = &common_factory.af;
    else if (IsEqualGUID( riid, &IID_ICommonNavigationTransitionInfoStatics_local ))
        *out = &common_factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}

static HRESULT WINAPI common_af_Activate( IActivationFactory *iface, IInspectable **out )
{
    struct common_nti *obj;
    if (!out) return E_POINTER;
    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    obj->iface.lpVtbl = &common_vtbl;
    obj->ref = 1;
    obj->is_staggering_enabled = TRUE;
    obj->base_inner = compose_nav_transition_info_base( (IInspectable *)&obj->iface );
    *out = (IInspectable *)&obj->iface;
    return S_OK;
}

static const IActivationFactoryVtbl common_af_vtbl = {
    common_af_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel,
    common_af_Activate
};

static HRESULT WINAPI common_st_QI( ICommonNavigationTransitionInfoStaticsLocal *i, REFIID r, void **o ) { return common_af_QI( &common_factory.af, r, o ); }
static ULONG WINAPI common_st_AddRef( ICommonNavigationTransitionInfoStaticsLocal *i ) { return 2; }
static ULONG WINAPI common_st_Release( ICommonNavigationTransitionInfoStaticsLocal *i ) { return 1; }
static HRESULT WINAPI common_st_GetIids( ICommonNavigationTransitionInfoStaticsLocal *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI common_st_GetRuntimeClassName( ICommonNavigationTransitionInfoStaticsLocal *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI common_st_GetTrustLevel( ICommonNavigationTransitionInfoStaticsLocal *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI common_st_get_IsStaggeringEnabledProperty( ICommonNavigationTransitionInfoStaticsLocal *i, IDependencyProperty **v )
{
    return register_remote_dp( L"Windows.UI.Xaml.Media.Animation.CommonNavigationTransitionInfo",
                               L"IsStaggeringEnabled", FALSE, &g_dp_common_is_staggering, v );
}
static HRESULT WINAPI common_st_get_IsStaggerElementProperty( ICommonNavigationTransitionInfoStaticsLocal *i, IDependencyProperty **v )
{
    return register_remote_dp( L"Windows.UI.Xaml.Media.Animation.CommonNavigationTransitionInfo",
                               L"IsStaggerElement", TRUE, &g_dp_common_is_stagger_elem, v );
}
static HRESULT WINAPI common_st_GetIsStaggerElement( ICommonNavigationTransitionInfoStaticsLocal *i, IUIElement *e, boolean *res )
{
    IDependencyProperty *dp = NULL;
    common_st_get_IsStaggerElementProperty( i, &dp );
    get_attached_bool( (IUnknown *)e, dp, res );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}
static HRESULT WINAPI common_st_SetIsStaggerElement( ICommonNavigationTransitionInfoStaticsLocal *i, IUIElement *e, boolean val )
{
    IDependencyProperty *dp = NULL;
    common_st_get_IsStaggerElementProperty( i, &dp );
    set_attached_bool( (IUnknown *)e, dp, val );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}

static const ICommonNavigationTransitionInfoStaticsLocalVtbl common_st_vtbl = {
    common_st_QI, common_st_AddRef, common_st_Release, common_st_GetIids, common_st_GetRuntimeClassName, common_st_GetTrustLevel,
    common_st_get_IsStaggeringEnabledProperty, common_st_get_IsStaggerElementProperty,
    common_st_GetIsStaggerElement, common_st_SetIsStaggerElement
};
static struct common_factory_obj common_factory = { { &common_af_vtbl }, { &common_st_vtbl } };

/* ============================================================================
 * 6. ContinuumNavigationTransitionInfo
 * ============================================================================ */
static IDependencyProperty *g_dp_continuum_exit_elem = NULL;
static IDependencyProperty *g_dp_continuum_is_entrance = NULL;
static IDependencyProperty *g_dp_continuum_is_exit = NULL;
static IDependencyProperty *g_dp_continuum_exit_container = NULL;

typedef struct IContinuumNavigationTransitionInfoLocal IContinuumNavigationTransitionInfoLocal;
typedef struct IContinuumNavigationTransitionInfoLocalVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IContinuumNavigationTransitionInfoLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IContinuumNavigationTransitionInfoLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( IContinuumNavigationTransitionInfoLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IContinuumNavigationTransitionInfoLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IContinuumNavigationTransitionInfoLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IContinuumNavigationTransitionInfoLocal *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_ExitElement)( IContinuumNavigationTransitionInfoLocal *, IUIElement ** );
    HRESULT (STDMETHODCALLTYPE *put_ExitElement)( IContinuumNavigationTransitionInfoLocal *, IUIElement * );
} IContinuumNavigationTransitionInfoLocalVtbl;
struct IContinuumNavigationTransitionInfoLocal { const IContinuumNavigationTransitionInfoLocalVtbl *lpVtbl; };

typedef struct IContinuumNavigationTransitionInfoStaticsLocal IContinuumNavigationTransitionInfoStaticsLocal;
typedef struct IContinuumNavigationTransitionInfoStaticsLocalVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IContinuumNavigationTransitionInfoStaticsLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IContinuumNavigationTransitionInfoStaticsLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( IContinuumNavigationTransitionInfoStaticsLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IContinuumNavigationTransitionInfoStaticsLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IContinuumNavigationTransitionInfoStaticsLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IContinuumNavigationTransitionInfoStaticsLocal *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_ExitElementProperty)( IContinuumNavigationTransitionInfoStaticsLocal *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_IsEntranceElementProperty)( IContinuumNavigationTransitionInfoStaticsLocal *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *GetIsEntranceElement)( IContinuumNavigationTransitionInfoStaticsLocal *, IUIElement *, boolean * );
    HRESULT (STDMETHODCALLTYPE *SetIsEntranceElement)( IContinuumNavigationTransitionInfoStaticsLocal *, IUIElement *, boolean );
    HRESULT (STDMETHODCALLTYPE *get_IsExitElementProperty)( IContinuumNavigationTransitionInfoStaticsLocal *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *GetIsExitElement)( IContinuumNavigationTransitionInfoStaticsLocal *, IUIElement *, boolean * );
    HRESULT (STDMETHODCALLTYPE *SetIsExitElement)( IContinuumNavigationTransitionInfoStaticsLocal *, IUIElement *, boolean );
    HRESULT (STDMETHODCALLTYPE *get_ExitElementContainerProperty)( IContinuumNavigationTransitionInfoStaticsLocal *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *GetExitElementContainer)( IContinuumNavigationTransitionInfoStaticsLocal *, IListViewBase *, boolean * );
    HRESULT (STDMETHODCALLTYPE *SetExitElementContainer)( IContinuumNavigationTransitionInfoStaticsLocal *, IListViewBase *, boolean );
} IContinuumNavigationTransitionInfoStaticsLocalVtbl;
struct IContinuumNavigationTransitionInfoStaticsLocal { const IContinuumNavigationTransitionInfoStaticsLocalVtbl *lpVtbl; };

struct continuum_nti {
    IContinuumNavigationTransitionInfoLocal iface;
    LONG ref;
    IInspectable *base_inner;
    IUIElement *exit_element;
};

static inline struct continuum_nti *continuum_from_iface( IContinuumNavigationTransitionInfoLocal *i )
{
    return CONTAINING_RECORD( i, struct continuum_nti, iface );
}

static HRESULT WINAPI continuum_QI( IContinuumNavigationTransitionInfoLocal *iface, REFIID riid, void **out )
{
    struct continuum_nti *this = continuum_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IContinuumNavigationTransitionInfo_local ))
    {
        *out = &this->iface;
        InterlockedIncrement( &this->ref );
        return S_OK;
    }
    if (this->base_inner) return IInspectable_QueryInterface( this->base_inner, riid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI continuum_AddRef( IContinuumNavigationTransitionInfoLocal *i ) { return InterlockedIncrement( &continuum_from_iface( i )->ref ); }
static ULONG WINAPI continuum_Release( IContinuumNavigationTransitionInfoLocal *i )
{
    struct continuum_nti *this = continuum_from_iface( i );
    ULONG r = InterlockedDecrement( &this->ref );
    if (!r)
    {
        if (this->exit_element) IUIElement_Release( this->exit_element );
        if (this->base_inner) IInspectable_Release( this->base_inner );
        free( this );
    }
    return r;
}
static HRESULT WINAPI continuum_GetIids( IContinuumNavigationTransitionInfoLocal *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI continuum_GetRuntimeClassName( IContinuumNavigationTransitionInfoLocal *i, HSTRING *n )
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Media.Animation.ContinuumNavigationTransitionInfo";
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI continuum_GetTrustLevel( IContinuumNavigationTransitionInfoLocal *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI continuum_get_ExitElement( IContinuumNavigationTransitionInfoLocal *i, IUIElement **v )
{
    struct continuum_nti *this = continuum_from_iface( i );
    if (!v) return E_POINTER;
    *v = this->exit_element;
    if (*v) IUIElement_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI continuum_put_ExitElement( IContinuumNavigationTransitionInfoLocal *i, IUIElement *v )
{
    struct continuum_nti *this = continuum_from_iface( i );
    if (v) IUIElement_AddRef( v );
    if (this->exit_element) IUIElement_Release( this->exit_element );
    this->exit_element = v;
    return S_OK;
}

static const IContinuumNavigationTransitionInfoLocalVtbl continuum_vtbl = {
    continuum_QI, continuum_AddRef, continuum_Release, continuum_GetIids, continuum_GetRuntimeClassName, continuum_GetTrustLevel,
    continuum_get_ExitElement, continuum_put_ExitElement
};

struct continuum_factory_obj {
    IActivationFactory af;
    IContinuumNavigationTransitionInfoStaticsLocal statics;
};
static struct continuum_factory_obj continuum_factory;

static HRESULT WINAPI continuum_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
        *out = &continuum_factory.af;
    else if (IsEqualGUID( riid, &IID_IContinuumNavigationTransitionInfoStatics_local ))
        *out = &continuum_factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}

static HRESULT WINAPI continuum_af_Activate( IActivationFactory *iface, IInspectable **out )
{
    struct continuum_nti *obj;
    if (!out) return E_POINTER;
    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    obj->iface.lpVtbl = &continuum_vtbl;
    obj->ref = 1;
    obj->base_inner = compose_nav_transition_info_base( (IInspectable *)&obj->iface );
    *out = (IInspectable *)&obj->iface;
    return S_OK;
}

static const IActivationFactoryVtbl continuum_af_vtbl = {
    continuum_af_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel,
    continuum_af_Activate
};

static HRESULT WINAPI continuum_st_QI( IContinuumNavigationTransitionInfoStaticsLocal *i, REFIID r, void **o ) { return continuum_af_QI( &continuum_factory.af, r, o ); }
static ULONG WINAPI continuum_st_AddRef( IContinuumNavigationTransitionInfoStaticsLocal *i ) { return 2; }
static ULONG WINAPI continuum_st_Release( IContinuumNavigationTransitionInfoStaticsLocal *i ) { return 1; }
static HRESULT WINAPI continuum_st_GetIids( IContinuumNavigationTransitionInfoStaticsLocal *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI continuum_st_GetRuntimeClassName( IContinuumNavigationTransitionInfoStaticsLocal *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI continuum_st_GetTrustLevel( IContinuumNavigationTransitionInfoStaticsLocal *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI continuum_st_get_ExitElementProperty( IContinuumNavigationTransitionInfoStaticsLocal *i, IDependencyProperty **v )
{
    return register_remote_dp( L"Windows.UI.Xaml.Media.Animation.ContinuumNavigationTransitionInfo",
                               L"ExitElement", FALSE, &g_dp_continuum_exit_elem, v );
}
static HRESULT WINAPI continuum_st_get_IsEntranceElementProperty( IContinuumNavigationTransitionInfoStaticsLocal *i, IDependencyProperty **v )
{
    return register_remote_dp( L"Windows.UI.Xaml.Media.Animation.ContinuumNavigationTransitionInfo",
                               L"IsEntranceElement", TRUE, &g_dp_continuum_is_entrance, v );
}
static HRESULT WINAPI continuum_st_GetIsEntranceElement( IContinuumNavigationTransitionInfoStaticsLocal *i, IUIElement *e, boolean *res )
{
    IDependencyProperty *dp = NULL;
    continuum_st_get_IsEntranceElementProperty( i, &dp );
    get_attached_bool( (IUnknown *)e, dp, res );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}
static HRESULT WINAPI continuum_st_SetIsEntranceElement( IContinuumNavigationTransitionInfoStaticsLocal *i, IUIElement *e, boolean val )
{
    IDependencyProperty *dp = NULL;
    continuum_st_get_IsEntranceElementProperty( i, &dp );
    set_attached_bool( (IUnknown *)e, dp, val );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}
static HRESULT WINAPI continuum_st_get_IsExitElementProperty( IContinuumNavigationTransitionInfoStaticsLocal *i, IDependencyProperty **v )
{
    return register_remote_dp( L"Windows.UI.Xaml.Media.Animation.ContinuumNavigationTransitionInfo",
                               L"IsExitElement", TRUE, &g_dp_continuum_is_exit, v );
}
static HRESULT WINAPI continuum_st_GetIsExitElement( IContinuumNavigationTransitionInfoStaticsLocal *i, IUIElement *e, boolean *res )
{
    IDependencyProperty *dp = NULL;
    continuum_st_get_IsExitElementProperty( i, &dp );
    get_attached_bool( (IUnknown *)e, dp, res );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}
static HRESULT WINAPI continuum_st_SetIsExitElement( IContinuumNavigationTransitionInfoStaticsLocal *i, IUIElement *e, boolean val )
{
    IDependencyProperty *dp = NULL;
    continuum_st_get_IsExitElementProperty( i, &dp );
    set_attached_bool( (IUnknown *)e, dp, val );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}
static HRESULT WINAPI continuum_st_get_ExitElementContainerProperty( IContinuumNavigationTransitionInfoStaticsLocal *i, IDependencyProperty **v )
{
    return register_remote_dp( L"Windows.UI.Xaml.Media.Animation.ContinuumNavigationTransitionInfo",
                               L"ExitElementContainer", TRUE, &g_dp_continuum_exit_container, v );
}
static HRESULT WINAPI continuum_st_GetExitElementContainer( IContinuumNavigationTransitionInfoStaticsLocal *i, IListViewBase *e, boolean *res )
{
    IDependencyProperty *dp = NULL;
    continuum_st_get_ExitElementContainerProperty( i, &dp );
    get_attached_bool( (IUnknown *)e, dp, res );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}
static HRESULT WINAPI continuum_st_SetExitElementContainer( IContinuumNavigationTransitionInfoStaticsLocal *i, IListViewBase *e, boolean val )
{
    IDependencyProperty *dp = NULL;
    continuum_st_get_ExitElementContainerProperty( i, &dp );
    set_attached_bool( (IUnknown *)e, dp, val );
    if (dp) IDependencyProperty_Release( dp );
    return S_OK;
}

static const IContinuumNavigationTransitionInfoStaticsLocalVtbl continuum_st_vtbl = {
    continuum_st_QI, continuum_st_AddRef, continuum_st_Release, continuum_st_GetIids, continuum_st_GetRuntimeClassName, continuum_st_GetTrustLevel,
    continuum_st_get_ExitElementProperty,
    continuum_st_get_IsEntranceElementProperty, continuum_st_GetIsEntranceElement, continuum_st_SetIsEntranceElement,
    continuum_st_get_IsExitElementProperty, continuum_st_GetIsExitElement, continuum_st_SetIsExitElement,
    continuum_st_get_ExitElementContainerProperty, continuum_st_GetExitElementContainer, continuum_st_SetExitElementContainer
};
static struct continuum_factory_obj continuum_factory = { { &continuum_af_vtbl }, { &continuum_st_vtbl } };

/* ============================================================================
 * 7. NavigationThemeTransition
 * ============================================================================ */
static IDependencyProperty *g_dp_ntt_default_info = NULL;

typedef struct INavigationThemeTransitionLocal INavigationThemeTransitionLocal;
typedef struct INavigationThemeTransitionLocalVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( INavigationThemeTransitionLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( INavigationThemeTransitionLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( INavigationThemeTransitionLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( INavigationThemeTransitionLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( INavigationThemeTransitionLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( INavigationThemeTransitionLocal *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_DefaultNavigationTransitionInfo)( INavigationThemeTransitionLocal *, INavigationTransitionInfo ** );
    HRESULT (STDMETHODCALLTYPE *put_DefaultNavigationTransitionInfo)( INavigationThemeTransitionLocal *, INavigationTransitionInfo * );
} INavigationThemeTransitionLocalVtbl;
struct INavigationThemeTransitionLocal { const INavigationThemeTransitionLocalVtbl *lpVtbl; };

typedef struct INavigationThemeTransitionStaticsLocal INavigationThemeTransitionStaticsLocal;
typedef struct INavigationThemeTransitionStaticsLocalVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( INavigationThemeTransitionStaticsLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( INavigationThemeTransitionStaticsLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( INavigationThemeTransitionStaticsLocal * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( INavigationThemeTransitionStaticsLocal *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( INavigationThemeTransitionStaticsLocal *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( INavigationThemeTransitionStaticsLocal *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_DefaultNavigationTransitionInfoProperty)( INavigationThemeTransitionStaticsLocal *, IDependencyProperty ** );
} INavigationThemeTransitionStaticsLocalVtbl;
struct INavigationThemeTransitionStaticsLocal { const INavigationThemeTransitionStaticsLocalVtbl *lpVtbl; };

struct nav_theme_transition {
    INavigationThemeTransitionLocal iface;
    ITransition transition_iface;
    LONG ref;
    IInspectable *base_inner;
    INavigationTransitionInfo *default_info;
};

static inline struct nav_theme_transition *ntt_from_iface( INavigationThemeTransitionLocal *i )
{
    return CONTAINING_RECORD( i, struct nav_theme_transition, iface );
}

static inline struct nav_theme_transition *ntt_from_transition( ITransition *i )
{
    return CONTAINING_RECORD( i, struct nav_theme_transition, transition_iface );
}

static HRESULT WINAPI ntt_QI( INavigationThemeTransitionLocal *iface, REFIID riid, void **out )
{
    struct nav_theme_transition *this = ntt_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_INavigationThemeTransition_local ))
        *out = &this->iface;
    else if (IsEqualGUID( riid, &IID_ITransition ))
        *out = &this->transition_iface;
    else if (this->base_inner)
        return IInspectable_QueryInterface( this->base_inner, riid, out );
    else
        return E_NOINTERFACE;
    InterlockedIncrement( &this->ref );
    return S_OK;
}

static ULONG WINAPI ntt_AddRef( INavigationThemeTransitionLocal *i ) { return InterlockedIncrement( &ntt_from_iface( i )->ref ); }
static ULONG WINAPI ntt_Release( INavigationThemeTransitionLocal *i )
{
    struct nav_theme_transition *this = ntt_from_iface( i );
    ULONG r = InterlockedDecrement( &this->ref );
    if (!r)
    {
        if (this->default_info) INavigationTransitionInfo_Release( this->default_info );
        if (this->base_inner) IInspectable_Release( this->base_inner );
        free( this );
    }
    return r;
}
static HRESULT WINAPI ntt_GetIids( INavigationThemeTransitionLocal *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ntt_GetRuntimeClassName( INavigationThemeTransitionLocal *i, HSTRING *n )
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Media.Animation.NavigationThemeTransition";
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI ntt_GetTrustLevel( INavigationThemeTransitionLocal *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ntt_get_DefaultNavigationTransitionInfo( INavigationThemeTransitionLocal *i, INavigationTransitionInfo **v )
{
    struct nav_theme_transition *this = ntt_from_iface( i );
    if (!v) return E_POINTER;
    *v = this->default_info;
    if (*v) INavigationTransitionInfo_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI ntt_put_DefaultNavigationTransitionInfo( INavigationThemeTransitionLocal *i, INavigationTransitionInfo *v )
{
    struct nav_theme_transition *this = ntt_from_iface( i );
    if (v) INavigationTransitionInfo_AddRef( v );
    if (this->default_info) INavigationTransitionInfo_Release( this->default_info );
    this->default_info = v;
    return S_OK;
}

static const INavigationThemeTransitionLocalVtbl ntt_vtbl = {
    ntt_QI, ntt_AddRef, ntt_Release, ntt_GetIids, ntt_GetRuntimeClassName, ntt_GetTrustLevel,
    ntt_get_DefaultNavigationTransitionInfo, ntt_put_DefaultNavigationTransitionInfo
};

static HRESULT WINAPI ntt_tr_QI( ITransition *i, REFIID r, void **o ) { return ntt_QI( &ntt_from_transition( i )->iface, r, o ); }
static ULONG WINAPI ntt_tr_AddRef( ITransition *i ) { return ntt_AddRef( &ntt_from_transition( i )->iface ); }
static ULONG WINAPI ntt_tr_Release( ITransition *i ) { return ntt_Release( &ntt_from_transition( i )->iface ); }
static HRESULT WINAPI ntt_tr_GetIids( ITransition *i, ULONG *c, IID **id ) { return ntt_GetIids( &ntt_from_transition( i )->iface, c, id ); }
static HRESULT WINAPI ntt_tr_GetRuntimeClassName( ITransition *i, HSTRING *n ) { return ntt_GetRuntimeClassName( &ntt_from_transition( i )->iface, n ); }
static HRESULT WINAPI ntt_tr_GetTrustLevel( ITransition *i, TrustLevel *t ) { return ntt_GetTrustLevel( &ntt_from_transition( i )->iface, t ); }
static const ITransitionVtbl ntt_tr_vtbl = {
    ntt_tr_QI, ntt_tr_AddRef, ntt_tr_Release, ntt_tr_GetIids, ntt_tr_GetRuntimeClassName, ntt_tr_GetTrustLevel
};

struct ntt_factory_obj {
    IActivationFactory af;
    INavigationThemeTransitionStaticsLocal statics;
};
static struct ntt_factory_obj ntt_factory;

static HRESULT WINAPI ntt_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( riid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
        *out = &ntt_factory.af;
    else if (IsEqualGUID( riid, &IID_INavigationThemeTransitionStatics_local ))
        *out = &ntt_factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}

static HRESULT WINAPI ntt_af_Activate( IActivationFactory *iface, IInspectable **out )
{
    struct nav_theme_transition *obj;
    if (!out) return E_POINTER;
    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    obj->iface.lpVtbl = &ntt_vtbl;
    obj->transition_iface.lpVtbl = &ntt_tr_vtbl;
    obj->ref = 1;
    obj->base_inner = compose_base_class( RuntimeClass_Windows_UI_Xaml_DependencyObject,
                                          &IID_IDependencyObjectFactory, (IInspectable *)&obj->iface );
    *out = (IInspectable *)&obj->iface;
    return S_OK;
}

static const IActivationFactoryVtbl ntt_af_vtbl = {
    ntt_af_QI, static_af_AddRef, static_af_Release, static_af_GetIids, static_af_GetRuntimeClassName, static_af_GetTrustLevel,
    ntt_af_Activate
};

static HRESULT WINAPI ntt_st_QI( INavigationThemeTransitionStaticsLocal *i, REFIID r, void **o ) { return ntt_af_QI( &ntt_factory.af, r, o ); }
static ULONG WINAPI ntt_st_AddRef( INavigationThemeTransitionStaticsLocal *i ) { return 2; }
static ULONG WINAPI ntt_st_Release( INavigationThemeTransitionStaticsLocal *i ) { return 1; }
static HRESULT WINAPI ntt_st_GetIids( INavigationThemeTransitionStaticsLocal *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ntt_st_GetRuntimeClassName( INavigationThemeTransitionStaticsLocal *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI ntt_st_GetTrustLevel( INavigationThemeTransitionStaticsLocal *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ntt_st_get_DefaultNavigationTransitionInfoProperty( INavigationThemeTransitionStaticsLocal *i, IDependencyProperty **v )
{
    return register_remote_dp( L"Windows.UI.Xaml.Media.Animation.NavigationThemeTransition",
                               L"DefaultNavigationTransitionInfo", FALSE, &g_dp_ntt_default_info, v );
}

static const INavigationThemeTransitionStaticsLocalVtbl ntt_st_vtbl = {
    ntt_st_QI, ntt_st_AddRef, ntt_st_Release, ntt_st_GetIids, ntt_st_GetRuntimeClassName, ntt_st_GetTrustLevel,
    ntt_st_get_DefaultNavigationTransitionInfoProperty
};
static struct ntt_factory_obj ntt_factory = { { &ntt_af_vtbl }, { &ntt_st_vtbl } };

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

    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Media_Animation_DrillInNavigationTransitionInfo ))
        return IActivationFactory_QueryInterface( &drillin_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Media_Animation_SuppressNavigationTransitionInfo ))
        return IActivationFactory_QueryInterface( &suppress_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Media_Animation_EntranceNavigationTransitionInfo ))
        return IActivationFactory_QueryInterface( &entrance_factory.af, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, RuntimeClass_Windows_UI_Xaml_Media_Animation_SlideNavigationTransitionInfo ))
        return IActivationFactory_QueryInterface( &slide_factory.af, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, L"Windows.UI.Xaml.Media.Animation.CommonNavigationTransitionInfo" ))
        return IActivationFactory_QueryInterface( &common_factory.af, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, L"Windows.UI.Xaml.Media.Animation.ContinuumNavigationTransitionInfo" ))
        return IActivationFactory_QueryInterface( &continuum_factory.af, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buf, L"Windows.UI.Xaml.Media.Animation.NavigationThemeTransition" ))
        return IActivationFactory_QueryInterface( &ntt_factory.af, &IID_IActivationFactory, (void **)factory );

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
