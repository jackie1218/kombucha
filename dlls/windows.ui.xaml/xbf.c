/* WinRT Windows.UI.Xaml XBF v2.1 Binary Parser, XML XAML Parser & LoadComponent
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
#include "controls_private.h"
#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * Generic Type Activation & Property / Child Dispatch Helpers
 * ============================================================================ */
/* ============================================================================
 * Fast In-Process Caches for Local Activation Factories & Metadata Types
 * ============================================================================ */
static UINT32 xbf_fnv1a_wstr( const WCHAR *s )
{
    UINT32 h = 2166136261u;
    if (!s) return h;
    while (*s) { h ^= (UINT32)*s++; h *= 16777619u; }
    return h;
}

#define XBF_LOCAL_AF_CACHE_SIZE 256
struct xbf_local_af_entry
{
    BOOL valid;
    BOOL missing;
    WCHAR name[128];
    IActivationFactory *af;
};
static struct xbf_local_af_entry s_local_af_cache[XBF_LOCAL_AF_CACHE_SIZE];

static HRESULT xbf_activate_local_xaml_fast( const WCHAR *full_name, IInspectable **out )
{
    UINT32 h, idx;
    struct xbf_local_af_entry *e;
    IActivationFactory *af = NULL;
    HSTRING hcls = NULL;
    HRESULT hr;

    if (!full_name || wcslen( full_name ) >= ARRAY_SIZE( e->name ))
        return CLASS_E_CLASSNOTAVAILABLE;

    h = xbf_fnv1a_wstr( full_name );
    idx = h & (XBF_LOCAL_AF_CACHE_SIZE - 1);
    e = &s_local_af_cache[idx];
    if (e->valid && !wcscmp( e->name, full_name ))
    {
        if (e->missing || !e->af) return CLASS_E_CLASSNOTAVAILABLE;
        return IActivationFactory_ActivateInstance( e->af, out );
    }

    if (FAILED(WindowsCreateString( full_name, wcslen( full_name ), &hcls )))
        return E_OUTOFMEMORY;
    hr = DllGetActivationFactory( hcls, &af );
    WindowsDeleteString( hcls );

    if (e->valid && e->af) IActivationFactory_Release( e->af );
    lstrcpynW( e->name, full_name, ARRAY_SIZE( e->name ) );
    e->valid = TRUE;
    if (SUCCEEDED(hr) && af)
    {
        e->missing = FALSE;
        e->af = af; /* cache holds ref */
        return IActivationFactory_ActivateInstance( af, out );
    }
    e->missing = TRUE;
    e->af = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

#define XBF_META_TYPE_CACHE_SIZE 256
struct xbf_meta_type_entry
{
    BOOL valid;
    IXamlMetadataProvider *prov;
    WCHAR name[160];
    IXamlType *xt;
};
static struct xbf_meta_type_entry s_meta_type_cache[XBF_META_TYPE_CACHE_SIZE];

static IXamlType *xbf_meta_get_type_cached( IXamlMetadataProvider *prov, const WCHAR *full_name )
{
    UINT32 h, idx;
    struct xbf_meta_type_entry *e;
    HSTRING hname = NULL;
    IXamlType *xt = NULL;

    if (!prov || !full_name || !*full_name) return NULL;
    if (wcslen( full_name ) >= ARRAY_SIZE( e->name ))
    {
        if (SUCCEEDED(WindowsCreateString( full_name, wcslen( full_name ), &hname )))
        {
            IXamlMetadataProvider_GetXamlTypeByFullName( prov, hname, &xt );
            WindowsDeleteString( hname );
        }
        return xt;
    }

    h = xbf_fnv1a_wstr( full_name );
    idx = h & (XBF_META_TYPE_CACHE_SIZE - 1);
    e = &s_meta_type_cache[idx];
    if (e->valid && e->prov == prov && !wcscmp( e->name, full_name ))
    {
        if (e->xt) IXamlType_AddRef( e->xt );
        return e->xt;
    }

    if (SUCCEEDED(WindowsCreateString( full_name, wcslen( full_name ), &hname )))
    {
        if (FAILED(IXamlMetadataProvider_GetXamlTypeByFullName( prov, hname, &xt )))
            xt = NULL;
        WindowsDeleteString( hname );
    }

    if (e->valid && e->xt) IXamlType_Release( e->xt );
    e->valid = TRUE;
    e->prov = prov;
    lstrcpynW( e->name, full_name, ARRAY_SIZE( e->name ) );
    e->xt = xt;
    if (xt) IXamlType_AddRef( xt );
    return xt;
}

static struct xaml_application *s_cached_meta_app = NULL;
static IXamlMetadataProvider *s_cached_meta_prov = NULL;

static IXamlMetadataProvider *get_active_metadata_provider( BOOL *need_release )
{
    IXamlMetadataProvider *prov = xaml_get_global_metadata_provider();
    struct xaml_application *app;

    *need_release = FALSE;
    if (prov) return prov;

    app = xaml_get_current_application();
    if (!app) return NULL;
    if (app == s_cached_meta_app && s_cached_meta_prov)
    {
        *need_release = FALSE;
        return s_cached_meta_prov;
    }
    if (SUCCEEDED(xaml_object_qi_outer( &app->obj, &IID_IXamlMetadataProvider, (void **)&prov )) && prov)
    {
        if (s_cached_meta_prov) IXamlMetadataProvider_Release( s_cached_meta_prov );
        s_cached_meta_app = app;
        s_cached_meta_prov = prov;
        *need_release = FALSE;
        return prov;
    }
    return NULL;
}

static BOOL xbf_try_metadata_set( const WCHAR *owner_type, const WCHAR *prop_name,
                                  IInspectable *target, IInspectable *value, HRESULT *out_hr );

static void xbf_record_xaml_type_name( IInspectable *inst, const WCHAR *full_name )
{
    struct xaml_object *xo;
    if (!inst || !full_name || !full_name[0] || !wcsncmp( full_name, L"Windows.UI.Xaml.", 16 ))
        return;
    xo = xaml_object_from_inspectable( inst );
    if (xo && !xo->xaml_type_name)
        xo->xaml_type_name = wcsdup( full_name );
}

static HRESULT activate_via_metadata_provider( const WCHAR *full_name, IInspectable **out, IXamlType **out_type )
{
    BOOL rel = FALSE;
    IXamlMetadataProvider *prov = get_active_metadata_provider( &rel );
    IXamlType *xt = NULL;
    HRESULT hr = REGDB_E_CLASSNOTREG;

    if (out_type) *out_type = NULL;
    if (!prov) return REGDB_E_CLASSNOTREG;

    xt = xbf_meta_get_type_cached( prov, full_name );
    if (xt)
    {
        hr = IXamlType_ActivateInstance( xt, out );
        if (SUCCEEDED(hr) && *out)
        {
            xbf_record_xaml_type_name( *out, full_name );
            if (out_type)
            {
                *out_type = xt;
                IXamlType_AddRef( xt );
            }
        }
        IXamlType_Release( xt );
    }
    if (rel) IXamlMetadataProvider_Release( prov );
    return hr;
}

HRESULT xaml_activate_type_by_name( const WCHAR *full_name, IInspectable **out )
{
    static const WCHAR * const default_namespaces[] =
    {
        L"Windows.UI.Xaml.Controls",
        L"Windows.UI.Xaml",
        L"Windows.UI.Xaml.Media",
        L"Windows.UI.Xaml.Shapes",
        L"Windows.UI.Xaml.Controls.Primitives",
        L"Windows.UI.Xaml.Documents",
        L"Windows.UI.Xaml.Media.Animation",
        L"Windows.UI.Xaml.Media.Imaging",
        L"Windows.UI.Xaml.Data",
        L"Windows.UI.Xaml.Input",
    };
    HSTRING hcls = NULL;
    HRESULT hr;
    size_t i;

    if (!full_name || !*full_name || !out) return E_INVALIDARG;
    *out = NULL;

    /* 1. For built-in Windows.UI.Xaml.* types, activate directly in-process via our cached
     *    DllGetActivationFactory first (avoiding thousands of combase/wineserver registry IPCs!).
     *    Fall back to RoActivateInstance for other Windows.* types. */
    if (!wcsncmp( full_name, L"Windows.UI.Xaml.", 16 ))
    {
        hr = xbf_activate_local_xaml_fast( full_name, out );
        if (SUCCEEDED(hr) && *out) return S_OK;
    }
    if (!wcsncmp( full_name, L"Windows.", 8 ))
    {
        if (SUCCEEDED(WindowsCreateString( full_name, wcslen( full_name ), &hcls )))
        {
            hr = RoActivateInstance( hcls, out );
            if (FAILED(hr) || !*out)
            {
                IActivationFactory *af = NULL;
                if (SUCCEEDED(DllGetActivationFactory( hcls, &af )) && af)
                {
                    hr = IActivationFactory_ActivateInstance( af, out );
                    IActivationFactory_Release( af );
                }
            }
            WindowsDeleteString( hcls );
            if (SUCCEEDED(hr) && *out) return S_OK;
        }
    }

    /* 2. Try IXamlMetadataProvider (custom app / WinUI 2.8 types) */
    hr = activate_via_metadata_provider( full_name, out, NULL );
    if (SUCCEEDED(hr) && *out)
        return S_OK;

    /* 3. Direct RoActivateInstance for other fully-qualified WinRT names */
    if (wcschr( full_name, '.' ) && wcsncmp( full_name, L"Windows.", 8 ))
    {
        HRESULT mhr = hr;
        if (SUCCEEDED(WindowsCreateString( full_name, wcslen( full_name ), &hcls )))
        {
            hr = RoActivateInstance( hcls, out );
            WindowsDeleteString( hcls );
            if (SUCCEEDED(hr) && *out) return S_OK;
        }
        WARN( "Unable to activate custom XAML type %s (meta=%#lx ro=%#lx)\n", debugstr_w( full_name ), mhr, hr );
        return REGDB_E_CLASSNOTREG;
    }

    /* 4. Unqualified XAML presentation namespace search */
    if (!wcschr( full_name, '.' ))
    {
        for (i = 0; i < ARRAY_SIZE( default_namespaces ); i++)
        {
            WCHAR buf[256];
            swprintf( buf, ARRAY_SIZE( buf ), L"%ls.%ls", default_namespaces[i], full_name );
            if (SUCCEEDED(WindowsCreateString( buf, wcslen( buf ), &hcls )))
            {
                hr = RoActivateInstance( hcls, out );
                WindowsDeleteString( hcls );
                if (SUCCEEDED(hr) && *out) return S_OK;
            }
            if (SUCCEEDED(activate_via_metadata_provider( buf, out, NULL )) && *out)
                return S_OK;
        }
    }

    WARN( "Unable to activate XAML type %s\n", debugstr_w( full_name ) );
    return REGDB_E_CLASSNOTREG;
}

HRESULT xaml_set_property_generic( IInspectable *target, const WCHAR *prop_name, IInspectable *value )
{
    struct xaml_object *obj;
    const struct xaml_vtable_hooks *h;
    struct xaml_dp *dp;
    const WCHAR *dot;
    BOOL rel = FALSE;
    IXamlMetadataProvider *prov;

    if (!target || !prop_name || !*prop_name) return E_INVALIDARG;

    /* Handle attached properties Owner.Prop */
    dot = wcschr( prop_name, '.' );
    if (dot)
    {
        WCHAR owner_short[128];
        size_t olen = (size_t)(dot - prop_name);
        const WCHAR *pname = dot + 1;
        if (olen < ARRAY_SIZE( owner_short ))
        {
            memcpy( owner_short, prop_name, olen * sizeof(WCHAR) );
            owner_short[olen] = 0;
            dp = xaml_dp_find_by_name( NULL, pname );
            if (dp)
            {
                IDependencyObject *dep = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IDependencyObject, (void **)&dep )))
                {
                    HRESULT hr = IDependencyObject_SetValue( dep, &dp->IDependencyProperty_iface, value );
                    IDependencyObject_Release( dep );
                    return hr;
                }
            }
        }
    }

    /* 1. Try internal xaml_vtable_hooks chain */
    obj = xaml_object_from_inspectable( target );
    if (obj)
    {
        for (h = obj->hooks; h; h = h->base)
        {
            if (h->set_property_by_name)
            {
                HRESULT hr = h->set_property_by_name( obj, prop_name, value );
                if (hr != E_NOTIMPL) return hr;
            }
        }
    }

    /* 2. Try IXamlMetadataProvider member setter with full type/enum conversion
     *    (preferring recorded XAML type name when managed GetRuntimeClassName returns
     *     an interface like Windows.UI.Xaml.IUIElementOverrides). */
    {
        HSTRING cls_name = NULL;
        const WCHAR *eff_type = NULL;
        HRESULT mhr = S_OK;
        if (SUCCEEDED(IInspectable_GetRuntimeClassName( target, &cls_name )) && cls_name)
            eff_type = WindowsGetStringRawBuffer( cls_name, NULL );
        if (obj && obj->xaml_type_name && (!eff_type || !wcsncmp( eff_type, L"Windows.UI.Xaml.", 16 )))
            eff_type = obj->xaml_type_name;
        if (eff_type && eff_type[0] && wcsncmp( eff_type, L"Windows.UI.Xaml.", 16 ) &&
            xbf_try_metadata_set( eff_type, prop_name, target, value, &mhr ))
        {
            if (cls_name) WindowsDeleteString( cls_name );
            return mhr;
        }
        if (cls_name) WindowsDeleteString( cls_name );
    }
    (void)rel; (void)prov;

    /* 3. Fallback: DependencyProperty lookup by name */
    dp = xaml_dp_find_by_name( obj ? obj->runtime_class_name : NULL, prop_name );
    if (dp)
    {
        IDependencyObject *dep = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IDependencyObject, (void **)&dep )))
        {
            HRESULT hr = IDependencyObject_SetValue( dep, &dp->IDependencyProperty_iface, value );
            IDependencyObject_Release( dep );
            return hr;
        }
    }

    TRACE( "Property %s not handled on %p\n", debugstr_w( prop_name ), target );
    return S_OK;
}

HRESULT xaml_set_property_string( IInspectable *target, const WCHAR *prop_name, const WCHAR *str_val )
{
    IInspectable *boxed = NULL;
    HRESULT hr;
    if (!target || !prop_name) return E_INVALIDARG;
    hr = xaml_box_string( str_val ? str_val : L"", &boxed );
    if (FAILED(hr)) return hr;
    hr = xaml_set_property_generic( target, prop_name, boxed );
    IInspectable_Release( boxed );
    return hr;
}

HRESULT xaml_get_property_generic( IInspectable *target, const WCHAR *prop_name, IInspectable **out )
{
    struct xaml_object *obj;
    const struct xaml_vtable_hooks *h;

    if (!target || !prop_name || !out) return E_INVALIDARG;
    *out = NULL;

    obj = xaml_object_from_inspectable( target );
    if (obj)
    {
        for (h = obj->hooks; h; h = h->base)
        {
            if (h->get_property_by_name)
            {
                HRESULT hr = h->get_property_by_name( obj, prop_name, out );
                if (hr != E_NOTIMPL) return hr;
            }
        }
    }

    /* Well-known interface fast paths for Wave 2B controls/collections */
    if (!wcscmp( prop_name, L"MergedDictionaries" ))
    {
        IResourceDictionary *rd = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IResourceDictionary, (void **)&rd )))
        {
            IVector_ResourceDictionary *vec = NULL;
            HRESULT hr = IResourceDictionary_get_MergedDictionaries( rd, &vec );
            IResourceDictionary_Release( rd );
            *out = (IInspectable *)vec;
            return hr;
        }
    }
    if (!wcscmp( prop_name, L"ThemeDictionaries" ))
    {
        IResourceDictionary *rd = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IResourceDictionary, (void **)&rd )))
        {
            IMap_IInspectable_IInspectable *mp = NULL;
            HRESULT hr = IResourceDictionary_get_ThemeDictionaries( rd, &mp );
            IResourceDictionary_Release( rd );
            *out = (IInspectable *)mp;
            return hr;
        }
    }
    if (!wcscmp( prop_name, L"Children" ))
    {
        IPanel *panel = NULL;
        IStoryboard *sb = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IPanel, (void **)&panel )))
        {
            IVector_UIElement *vec = NULL;
            HRESULT hr = IPanel_get_Children( panel, &vec );
            IPanel_Release( panel );
            *out = (IInspectable *)vec;
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IStoryboard, (void **)&sb )))
        {
            IVector_Timeline *vec = NULL;
            HRESULT hr = IStoryboard_get_Children( sb, &vec );
            IStoryboard_Release( sb );
            *out = (IInspectable *)vec;
            return hr;
        }
    }
    if (!wcscmp( prop_name, L"KeyFrames" ))
    {
        IDoubleAnimationUsingKeyFrames *daukf = NULL;
        IObjectAnimationUsingKeyFrames *oaukf = NULL;
        IColorAnimationUsingKeyFrames *caukf = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IDoubleAnimationUsingKeyFrames, (void **)&daukf )))
        {
            IVector_DoubleKeyFrame *vec = NULL;
            HRESULT hr = IDoubleAnimationUsingKeyFrames_get_KeyFrames( daukf, &vec );
            IDoubleAnimationUsingKeyFrames_Release( daukf );
            *out = (IInspectable *)vec;
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IObjectAnimationUsingKeyFrames, (void **)&oaukf )))
        {
            IVector_ObjectKeyFrame *vec = NULL;
            HRESULT hr = IObjectAnimationUsingKeyFrames_get_KeyFrames( oaukf, &vec );
            IObjectAnimationUsingKeyFrames_Release( oaukf );
            *out = (IInspectable *)vec;
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IColorAnimationUsingKeyFrames, (void **)&caukf )))
        {
            IVector_ColorKeyFrame *vec = NULL;
            HRESULT hr = IColorAnimationUsingKeyFrames_get_KeyFrames( caukf, &vec );
            IColorAnimationUsingKeyFrames_Release( caukf );
            *out = (IInspectable *)vec;
            return hr;
        }
    }
    if (!wcscmp( prop_name, L"Setters" ))
    {
        IStyle *st = NULL;
        IVisualState2 *vs2 = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IStyle, (void **)&st )))
        {
            ISetterBaseCollection *sbc = NULL;
            HRESULT hr = IStyle_get_Setters( st, &sbc );
            IStyle_Release( st );
            *out = (IInspectable *)sbc;
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IVisualState2, (void **)&vs2 )))
        {
            ISetterBaseCollection *sbc = NULL;
            HRESULT hr = IVisualState2_get_Setters( vs2, &sbc );
            IVisualState2_Release( vs2 );
            *out = (IInspectable *)sbc;
            return hr;
        }
    }
    if (!wcscmp( prop_name, L"Resources" ))
    {
        IApplication *app = NULL;
        IFrameworkElement *fe = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IApplication, (void **)&app )))
        {
            IResourceDictionary *rd = NULL;
            HRESULT hr = IApplication_get_Resources( app, &rd );
            IApplication_Release( app );
            *out = (IInspectable *)rd;
            return hr;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IFrameworkElement, (void **)&fe )))
        {
            IResourceDictionary *rd = NULL;
            HRESULT hr = IFrameworkElement_get_Resources( fe, &rd );
            IFrameworkElement_Release( fe );
            *out = (IInspectable *)rd;
            return hr;
        }
    }
    return E_NOTIMPL;
}

HRESULT xaml_add_child_generic( IInspectable *parent, IInspectable *child )
{
    struct xaml_object *po;
    const struct xaml_vtable_hooks *h;
    IVector_ResourceDictionary *vrd = NULL;
    IVector_UIElement *vuie = NULL;
    IVector_SetterBase *vsb = NULL;
    IVector_VisualStateGroup *vvsg = NULL;
    IVector_VisualState *vvs = NULL;
    IVector_StateTriggerBase *vstb = NULL;
    IVector_VisualTransition *vvt = NULL;
    IVector_Inline *vinl = NULL;
    IVector_Timeline *vtl = NULL;
    IVector_DoubleKeyFrame *vdkf = NULL;
    IVector_ObjectKeyFrame *vokf = NULL;
    IVector_ColorKeyFrame *vckf = NULL;
    IVector_RowDefinition *vrdef = NULL;
    IVector_ColumnDefinition *vcdef = NULL;
    IVector_GradientStop *vgs = NULL;
    IVector_PathFigure *vpf = NULL;
    IVector_MenuFlyoutItemBase *vmfi = NULL;
    IVector_Block *vblk = NULL;
    IVector_Transition *vtr = NULL;
    IVector_KeyboardAccelerator *vka = NULL;
    IVector_IInspectable *vobj = NULL;
    IBindableVector *bvec = NULL;
    IPanel *panel = NULL;
    IBorder *border = NULL;
    IContentControl *cc = NULL;
    IUserControl *uc = NULL;

    if (!parent || !child) return E_INVALIDARG;

    /* 1. Internal hook first */
    po = xaml_object_from_inspectable( parent );
    if (po)
    {
        for (h = po->hooks; h; h = h->base)
        {
            if (h->add_child_content)
            {
                HRESULT hr = h->add_child_content( po, child );
                if (hr != E_NOTIMPL) return hr;
            }
        }
    }

    /* 2. Typed WinRT collections */
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_ResourceDictionary, (void **)&vrd )))
    {
        IResourceDictionary *rd = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IResourceDictionary, (void **)&rd );
        if (SUCCEEDED(hr) && rd)
        {
            hr = IVector_ResourceDictionary_Append( vrd, rd );
            IResourceDictionary_Release( rd );
        }
        IVector_ResourceDictionary_Release( vrd );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_UIElement, (void **)&vuie )))
    {
        IUIElement *u = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&u );
        if (SUCCEEDED(hr) && u)
        {
            hr = IVector_UIElement_Append( vuie, u );
            IUIElement_Release( u );
        }
        IVector_UIElement_Release( vuie );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_SetterBase, (void **)&vsb )))
    {
        ISetterBase *sb = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_ISetterBase, (void **)&sb );
        if (SUCCEEDED(hr) && sb)
        {
            hr = IVector_SetterBase_Append( vsb, sb );
            ISetterBase_Release( sb );
        }
        IVector_SetterBase_Release( vsb );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_VisualStateGroup, (void **)&vvsg )))
    {
        IVisualStateGroup *g = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IVisualStateGroup, (void **)&g );
        if (SUCCEEDED(hr) && g)
        {
            hr = IVector_VisualStateGroup_Append( vvsg, g );
            IVisualStateGroup_Release( g );
        }
        IVector_VisualStateGroup_Release( vvsg );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_VisualState, (void **)&vvs )))
    {
        IVisualState *s = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IVisualState, (void **)&s );
        if (SUCCEEDED(hr) && s)
        {
            hr = IVector_VisualState_Append( vvs, s );
            IVisualState_Release( s );
        }
        IVector_VisualState_Release( vvs );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_StateTriggerBase, (void **)&vstb )))
    {
        IStateTriggerBase *t = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IStateTriggerBase, (void **)&t );
        if (SUCCEEDED(hr) && t)
        {
            hr = IVector_StateTriggerBase_Append( vstb, t );
            IStateTriggerBase_Release( t );
        }
        IVector_StateTriggerBase_Release( vstb );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_VisualTransition, (void **)&vvt )))
    {
        IVisualTransition *t = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IVisualTransition, (void **)&t );
        if (SUCCEEDED(hr) && t)
        {
            hr = IVector_VisualTransition_Append( vvt, t );
            IVisualTransition_Release( t );
        }
        IVector_VisualTransition_Release( vvt );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_Inline, (void **)&vinl )))
    {
        IInline *inl = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IInline, (void **)&inl );
        if (SUCCEEDED(hr) && inl)
        {
            hr = IVector_Inline_Append( vinl, inl );
            IInline_Release( inl );
        }
        else
        {
            HSTRING s = NULL;
            if (SUCCEEDED(xaml_unbox_string( child, &s )) && s)
            {
                IInspectable *run_obj = NULL;
                if (SUCCEEDED(xaml_activate_type_by_name( L"Windows.UI.Xaml.Documents.Run", &run_obj )) && run_obj)
                {
                    IRun *run = NULL;
                    if (SUCCEEDED(IInspectable_QueryInterface( run_obj, &IID_IRun, (void **)&run )) && run)
                    {
                        IRun_put_Text( run, s );
                        IRun_Release( run );
                    }
                    if (SUCCEEDED(IInspectable_QueryInterface( run_obj, &IID_IInline, (void **)&inl )) && inl)
                    {
                        hr = IVector_Inline_Append( vinl, inl );
                        IInline_Release( inl );
                    }
                    IInspectable_Release( run_obj );
                }
                WindowsDeleteString( s );
            }
        }
        IVector_Inline_Release( vinl );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_Timeline, (void **)&vtl )))
    {
        ITimeline *tl = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_ITimeline, (void **)&tl );
        if (SUCCEEDED(hr) && tl)
        {
            hr = IVector_Timeline_Append( vtl, tl );
            ITimeline_Release( tl );
        }
        IVector_Timeline_Release( vtl );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_DoubleKeyFrame, (void **)&vdkf )))
    {
        IDoubleKeyFrame *kf = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IDoubleKeyFrame, (void **)&kf );
        if (SUCCEEDED(hr) && kf)
        {
            hr = IVector_DoubleKeyFrame_Append( vdkf, kf );
            IDoubleKeyFrame_Release( kf );
        }
        IVector_DoubleKeyFrame_Release( vdkf );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_ObjectKeyFrame, (void **)&vokf )))
    {
        IObjectKeyFrame *kf = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IObjectKeyFrame, (void **)&kf );
        if (SUCCEEDED(hr) && kf)
        {
            hr = IVector_ObjectKeyFrame_Append( vokf, kf );
            IObjectKeyFrame_Release( kf );
        }
        IVector_ObjectKeyFrame_Release( vokf );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_ColorKeyFrame, (void **)&vckf )))
    {
        IColorKeyFrame *kf = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IColorKeyFrame, (void **)&kf );
        if (SUCCEEDED(hr) && kf)
        {
            hr = IVector_ColorKeyFrame_Append( vckf, kf );
            IColorKeyFrame_Release( kf );
        }
        IVector_ColorKeyFrame_Release( vckf );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_RowDefinition, (void **)&vrdef )))
    {
        IRowDefinition *rd = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IRowDefinition, (void **)&rd );
        if (SUCCEEDED(hr) && rd)
        {
            hr = IVector_RowDefinition_Append( vrdef, rd );
            IRowDefinition_Release( rd );
        }
        IVector_RowDefinition_Release( vrdef );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_ColumnDefinition, (void **)&vcdef )))
    {
        IColumnDefinition *cd = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IColumnDefinition, (void **)&cd );
        if (SUCCEEDED(hr) && cd)
        {
            hr = IVector_ColumnDefinition_Append( vcdef, cd );
            IColumnDefinition_Release( cd );
        }
        IVector_ColumnDefinition_Release( vcdef );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_GradientStop, (void **)&vgs )))
    {
        IGradientStop *gs = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IGradientStop, (void **)&gs );
        if (SUCCEEDED(hr) && gs)
        {
            hr = IVector_GradientStop_Append( vgs, gs );
            IGradientStop_Release( gs );
        }
        IVector_GradientStop_Release( vgs );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_PathFigure, (void **)&vpf )))
    {
        IPathFigure *pf = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IPathFigure, (void **)&pf );
        if (SUCCEEDED(hr) && pf)
        {
            hr = IVector_PathFigure_Append( vpf, pf );
            IPathFigure_Release( pf );
        }
        IVector_PathFigure_Release( vpf );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_MenuFlyoutItemBase, (void **)&vmfi )))
    {
        IMenuFlyoutItemBase *mi = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IMenuFlyoutItemBase, (void **)&mi );
        if (SUCCEEDED(hr) && mi)
        {
            hr = IVector_MenuFlyoutItemBase_Append( vmfi, mi );
            IMenuFlyoutItemBase_Release( mi );
        }
        IVector_MenuFlyoutItemBase_Release( vmfi );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_Block, (void **)&vblk )))
    {
        IBlock *blk = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IBlock, (void **)&blk );
        if (SUCCEEDED(hr) && blk)
        {
            hr = IVector_Block_Append( vblk, blk );
            IBlock_Release( blk );
        }
        IVector_Block_Release( vblk );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_Transition, (void **)&vtr )))
    {
        ITransition *tr = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_ITransition, (void **)&tr );
        if (SUCCEEDED(hr) && tr)
        {
            hr = IVector_Transition_Append( vtr, tr );
            ITransition_Release( tr );
        }
        IVector_Transition_Release( vtr );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_KeyboardAccelerator, (void **)&vka )))
    {
        IKeyboardAccelerator *ka = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IKeyboardAccelerator, (void **)&ka );
        if (SUCCEEDED(hr) && ka)
        {
            hr = IVector_KeyboardAccelerator_Append( vka, ka );
            IKeyboardAccelerator_Release( ka );
        }
        IVector_KeyboardAccelerator_Release( vka );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IVector_IInspectable, (void **)&vobj )))
    {
        HRESULT hr = IVector_IInspectable_Append( vobj, child );
        IVector_IInspectable_Release( vobj );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IBindableVector, (void **)&bvec )))
    {
        HRESULT hr = IBindableVector_Append( bvec, child );
        IBindableVector_Release( bvec );
        return hr;
    }

    /* 3. Standard content-property containers (Wave 2B Controls) */
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IPanel, (void **)&panel )))
    {
        IVector_UIElement *children = NULL;
        HRESULT hr = IPanel_get_Children( panel, &children );
        if (SUCCEEDED(hr) && children)
        {
            IUIElement *u = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&u )))
            {
                hr = IVector_UIElement_Append( children, u );
                IUIElement_Release( u );
            }
            IVector_UIElement_Release( children );
        }
        IPanel_Release( panel );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IBorder, (void **)&border )))
    {
        IUIElement *u = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&u );
        if (SUCCEEDED(hr) && u)
        {
            hr = IBorder_put_Child( border, u );
            IUIElement_Release( u );
        }
        IBorder_Release( border );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IUserControl, (void **)&uc )))
    {
        IUIElement *u = NULL;
        HRESULT hr = IInspectable_QueryInterface( child, &IID_IUIElement, (void **)&u );
        if (SUCCEEDED(hr) && u)
        {
            hr = IUserControl_put_Content( uc, u );
            IUIElement_Release( u );
        }
        IUserControl_Release( uc );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( parent, &IID_IContentControl, (void **)&cc )))
    {
        HRESULT hr = IContentControl_put_Content( cc, child );
        IContentControl_Release( cc );
        return hr;
    }

    /* 4. Fallback: direct visual tree link between UIElements */
    {
        struct xaml_uielement *pu = xaml_uielement_from_inspectable( parent );
        struct xaml_uielement *cu = xaml_uielement_from_inspectable( child );
        if (pu && cu) return xaml_uielement_add_child( pu, cu );
    }

    return S_FALSE;
}

/* ============================================================================
 * Clean-Room XBF v2.1 Binary XAML Parser
 * ============================================================================ */
struct xbf_reader
{
    const BYTE *base;
    UINT32 size;
    UINT32 pos;
};

static BOOL xbf_read_bytes( struct xbf_reader *r, void *dst, UINT32 n )
{
    if (n > r->size || r->pos > r->size - n) return FALSE;
    if (dst) memcpy( dst, r->base + r->pos, n );
    r->pos += n;
    return TRUE;
}
static BOOL xbf_read_u8( struct xbf_reader *r, BYTE *v )   { return xbf_read_bytes( r, v, 1 ); }
static BOOL xbf_read_u16( struct xbf_reader *r, UINT16 *v ){ return xbf_read_bytes( r, v, 2 ); }
static BOOL xbf_read_u32( struct xbf_reader *r, UINT32 *v ){ return xbf_read_bytes( r, v, 4 ); }
static BOOL xbf_read_i32( struct xbf_reader *r, INT32 *v ) { return xbf_read_bytes( r, v, 4 ); }
static BOOL xbf_read_f32( struct xbf_reader *r, FLOAT *v ) { return xbf_read_bytes( r, v, 4 ); }
static BOOL xbf_read_u64( struct xbf_reader *r, UINT64 *v ){ return xbf_read_bytes( r, v, 8 ); }

static BOOL xbf_read_7bit( struct xbf_reader *r, UINT32 *out )
{
    UINT32 result = 0, shift = 0;
    BYTE b;
    while (shift < 35)
    {
        if (!xbf_read_u8( r, &b )) return FALSE;
        result |= (UINT32)(b & 0x7F) << shift;
        if (!(b & 0x80)) { *out = result; return TRUE; }
        shift += 7;
    }
    return FALSE;
}

struct xbf_type_entry
{
    UINT32 flags;
    UINT32 ns_id;
    UINT32 str_id;
};

struct xbf_prop_entry
{
    UINT32 flags;
    UINT32 type_id;
    UINT32 str_id;
};

struct xbf_stream_entry
{
    UINT32 node_offset;
    UINT32 line_offset;
};

struct xbf_file
{
    const BYTE *data;
    UINT32 size;
    UINT32 major_ver;
    UINT32 minor_ver;

    WCHAR **strings;
    UINT32 string_count;

    UINT32 *xml_ns_str_ids;
    UINT32 xml_ns_count;

    struct xbf_type_entry *types;
    UINT32 type_count;

    struct xbf_prop_entry *props;
    UINT32 prop_count;

    struct xbf_stream_entry *streams;
    UINT32 stream_count;
    UINT32 stream_data_base;
};

static void xbf_file_free( struct xbf_file *xf )
{
    UINT32 i;
    for (i = 0; i < xf->string_count; i++) free( xf->strings[i] );
    free( xf->strings );
    free( xf->xml_ns_str_ids );
    free( xf->types );
    free( xf->props );
    free( xf->streams );
}

static const WCHAR *xbf_get_string( const struct xbf_file *xf, UINT32 id )
{
    if (id < xf->string_count && xf->strings[id]) return xf->strings[id];
    return L"";
}

/* StableXbfTypeIndex (190 entries) & StableXbfPropertyIndex (579 entries)
 * Node-stream opcodes & PropertyTable.type_id set bit 15 (0x8000); strip bit 15
 * (id & 0x7FFF) to binary-search these tables. PersistedXamlValue tag 0x0B
 * encodes raw StableXbfTypeIndex without bit 15. */
struct xbf_known_type
{
    UINT16 id;
    const WCHAR *name;
};

struct xbf_known_prop
{
    UINT16 id;
    const WCHAR *owner;
    const WCHAR *name;
    BOOL is_attached;
};

/* Sorted by StableXbfTypeIndex (id & 0x7FFF) — 190 entries */
static const struct xbf_known_type known_types[] =
{
    { 0x0010, L"Windows.UI.Xaml.Controls.DataTemplateSelector" },
    { 0x001A, L"Windows.UI.Xaml.Documents.Typography" },
    { 0x001F, L"Windows.UI.Xaml.Application" },
    { 0x0024, L"Windows.Foundation.Boolean" },
    { 0x0029, L"Windows.UI.Xaml.Data.CollectionViewSource" },
    { 0x002A, L"Windows.UI.Color" },
    { 0x002C, L"Windows.UI.Xaml.Controls.ColumnDefinition" },
    { 0x002E, L"Windows.UI.Xaml.CornerRadius" },
    { 0x0034, L"Windows.Foundation.Double" },
    { 0x003B, L"Windows.UI.Xaml.Media.FontFamily" },
    { 0x003C, L"Windows.UI.Text.FontWeight" },
    { 0x0040, L"Windows.UI.Xaml.Media.GradientStop" },
    { 0x0041, L"Windows.UI.Xaml.GridLength" },
    { 0x004C, L"Windows.Foundation.Int32" },
    { 0x006A, L"Windows.UI.Xaml.Controls.RowDefinition" },
    { 0x0071, L"Windows.Foundation.String" },
    { 0x0072, L"Windows.UI.Xaml.Style" },
    { 0x007C, L"Windows.UI.Xaml.Thickness" },
    { 0x0089, L"Windows.UI.Xaml.VisualState" },
    { 0x008A, L"Windows.UI.Xaml.VisualStateGroup" },
    { 0x008C, L"Windows.UI.Xaml.VisualTransition" },
    { 0x00B1, L"Windows.UI.Xaml.Media.Animation.AddDeleteThemeTransition" },
    { 0x00BB, L"Windows.UI.Xaml.Media.Animation.CircleEase" },
    { 0x00BC, L"Windows.UI.Xaml.Media.Animation.ColorAnimation" },
    { 0x00BD, L"Windows.UI.Xaml.Media.Animation.ColorAnimationUsingKeyFrames" },
    { 0x00BE, L"Windows.UI.Xaml.Media.Animation.ContentThemeTransition" },
    { 0x00BF, L"Windows.UI.Xaml.Controls.ControlTemplate" },
    { 0x00C0, L"Windows.UI.Xaml.Media.Animation.CubicEase" },
    { 0x00C2, L"Windows.UI.Xaml.DataTemplate" },
    { 0x00C4, L"Windows.UI.Xaml.Media.Animation.DiscreteDoubleKeyFrame" },
    { 0x00C5, L"Windows.UI.Xaml.Media.Animation.DiscreteObjectKeyFrame" },
    { 0x00C8, L"Windows.UI.Xaml.Media.Animation.DoubleAnimation" },
    { 0x00C9, L"Windows.UI.Xaml.Media.Animation.DoubleAnimationUsingKeyFrames" },
    { 0x00CA, L"Windows.UI.Xaml.Duration" },
    { 0x00CD, L"Windows.UI.Xaml.Media.Animation.EasingDoubleKeyFrame" },
    { 0x00D2, L"Windows.UI.Xaml.Media.Animation.EntranceThemeTransition" },
    { 0x00D4, L"Windows.UI.Xaml.Media.Animation.ExponentialEase" },
    { 0x00D5, L"Windows.UI.Xaml.Controls.Flyout" },
    { 0x00E3, L"Windows.UI.Xaml.Controls.ItemsPanelTemplate" },
    { 0x00E6, L"Windows.UI.Xaml.Media.Animation.LinearColorKeyFrame" },
    { 0x00E7, L"Windows.UI.Xaml.Media.Animation.LinearDoubleKeyFrame" },
    { 0x00EE, L"Windows.UI.Xaml.Controls.MenuFlyout" },
    { 0x00EF, L"Windows.UI.Xaml.NullExtension" },
    { 0x00F0, L"Windows.UI.Xaml.Media.Animation.ObjectAnimationUsingKeyFrames" },
    { 0x0102, L"Windows.UI.Xaml.Media.RectangleGeometry" },
    { 0x0103, L"Windows.UI.Xaml.Data.RelativeSource" },
    { 0x0105, L"Windows.UI.Xaml.Media.Animation.ReorderThemeTransition" },
    { 0x0107, L"Windows.UI.Xaml.Setter" },
    { 0x0109, L"Windows.UI.Xaml.Media.SolidColorBrush" },
    { 0x010B, L"Windows.UI.Xaml.Media.Animation.SplineDoubleKeyFrame" },
    { 0x0110, L"Windows.UI.Xaml.Data.TemplateBinding" },
    { 0x011D, L"Windows.UI.Xaml.Media.Imaging.BitmapImage" },
    { 0x011E, L"Windows.UI.Xaml.Controls.Border" },
    { 0x0127, L"Windows.UI.Xaml.Media.CompositeTransform" },
    { 0x0128, L"Windows.UI.Xaml.Controls.ContentPresenter" },
    { 0x012E, L"Windows.UI.Xaml.Media.Animation.DragItemThemeAnimation" },
    { 0x012F, L"Windows.UI.Xaml.Media.Animation.DragOverThemeAnimation" },
    { 0x0130, L"Windows.UI.Xaml.Media.Animation.DropTargetItemThemeAnimation" },
    { 0x0132, L"Windows.UI.Xaml.Media.Animation.FadeInThemeAnimation" },
    { 0x0133, L"Windows.UI.Xaml.Media.Animation.FadeOutThemeAnimation" },
    { 0x0146, L"Windows.UI.Xaml.Controls.Image" },
    { 0x0148, L"Windows.UI.Xaml.Media.ImageBrush" },
    { 0x0149, L"Windows.UI.Xaml.Documents.InlineUIContainer" },
    { 0x014C, L"Windows.UI.Xaml.Controls.ItemsPresenter" },
    { 0x014E, L"Windows.UI.Xaml.Media.LinearGradientBrush" },
    { 0x014F, L"Windows.UI.Xaml.Documents.LineBreak" },
    { 0x015D, L"Windows.UI.Xaml.Documents.Paragraph" },
    { 0x0165, L"Windows.UI.Xaml.Media.Animation.PointerDownThemeAnimation" },
    { 0x0167, L"Windows.UI.Xaml.Media.Animation.PointerUpThemeAnimation" },
    { 0x016B, L"Windows.UI.Xaml.Controls.Primitives.Popup" },
    { 0x0172, L"Windows.UI.Xaml.Media.Animation.RepositionThemeAnimation" },
    { 0x0173, L"Windows.UI.Xaml.ResourceDictionary" },
    { 0x0176, L"Windows.UI.Xaml.Controls.RichTextBlock" },
    { 0x017A, L"Windows.UI.Xaml.Media.RotateTransform" },
    { 0x017C, L"Windows.UI.Xaml.Documents.Run" },
    { 0x017D, L"Windows.UI.Xaml.Media.ScaleTransform" },
    { 0x0187, L"Windows.UI.Xaml.Media.Animation.SplitCloseThemeAnimation" },
    { 0x0188, L"Windows.UI.Xaml.Media.Animation.SplitOpenThemeAnimation" },
    { 0x0189, L"Windows.UI.Xaml.Media.Animation.Storyboard" },
    { 0x018C, L"Windows.UI.Xaml.Controls.TextBlock" },
    { 0x019C, L"Windows.UI.Xaml.Media.Animation.TransitionCollection" },
    { 0x019D, L"Windows.UI.Xaml.Media.TranslateTransform" },
    { 0x01A1, L"Windows.UI.Xaml.Controls.Viewbox" },
    { 0x01B0, L"Windows.UI.Xaml.Controls.Canvas" },
    { 0x01B3, L"Windows.UI.Xaml.Controls.ContentControl" },
    { 0x01B6, L"Windows.UI.Xaml.Shapes.Ellipse" },
    { 0x01B8, L"Windows.UI.Xaml.Controls.FontIcon" },
    { 0x01BA, L"Windows.UI.Xaml.Controls.Grid" },
    { 0x01BF, L"Windows.UI.Xaml.Documents.Hyperlink" },
    { 0x01C3, L"Windows.UI.Xaml.Controls.ItemsControl" },
    { 0x01C4, L"Windows.UI.Xaml.Shapes.Line" },
    { 0x01CA, L"Windows.UI.Xaml.Controls.MediaTransportControls" },
    { 0x01CF, L"Windows.UI.Xaml.Shapes.Path" },
    { 0x01D1, L"Windows.UI.Xaml.Shapes.Polygon" },
    { 0x01D6, L"Windows.UI.Xaml.Shapes.Rectangle" },
    { 0x01DC, L"Windows.UI.Xaml.Controls.ScrollContentPresenter" },
    { 0x01E1, L"Windows.UI.Xaml.Controls.StackPanel" },
    { 0x01E3, L"Windows.UI.Xaml.Controls.TextBox" },
    { 0x01EB, L"Windows.UI.Xaml.Controls.UserControl" },
    { 0x01EC, L"Windows.UI.Xaml.Controls.VariableSizedWrapGrid" },
    { 0x01EE, L"Windows.UI.Xaml.Controls.WebView" },
    { 0x01F3, L"Windows.UI.Xaml.Controls.AutoSuggestBox" },
    { 0x01F6, L"Windows.UI.Xaml.Controls.Primitives.CarouselPanel" },
    { 0x01FA, L"Windows.UI.Xaml.Controls.ContentDialog" },
    { 0x01FD, L"Windows.UI.Xaml.Controls.Frame" },
    { 0x0202, L"Windows.UI.Xaml.Controls.ItemsStackPanel" },
    { 0x0203, L"Windows.UI.Xaml.Controls.ItemsWrapGrid" },
    { 0x0208, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter" },
    { 0x0209, L"Windows.UI.Xaml.Controls.MenuFlyoutItem" },
    { 0x020B, L"Windows.UI.Xaml.Controls.MenuFlyoutSeparator" },
    { 0x020D, L"Windows.UI.Xaml.Controls.Page" },
    { 0x0216, L"Windows.UI.Xaml.Controls.Slider" },
    { 0x021A, L"Windows.UI.Xaml.Controls.ToolTip" },
    { 0x021C, L"Windows.UI.Xaml.Controls.Button" },
    { 0x0222, L"Windows.UI.Xaml.Controls.HyperlinkButton" },
    { 0x0227, L"Windows.UI.Xaml.Controls.Primitives.RepeatButton" },
    { 0x0228, L"Windows.UI.Xaml.Controls.ScrollViewer" },
    { 0x0229, L"Windows.UI.Xaml.Controls.Primitives.ToggleButton" },
    { 0x022B, L"Windows.UI.Xaml.Controls.VirtualizingStackPanel" },
    { 0x022F, L"Windows.UI.Xaml.Controls.CheckBox" },
    { 0x0231, L"Windows.UI.Xaml.Controls.ListViewItem" },
    { 0x0232, L"Windows.UI.Xaml.Controls.RadioButton" },
    { 0x0234, L"Windows.UI.Xaml.Data.Binding" },
    { 0x0236, L"Windows.UI.Xaml.Controls.ComboBox" },
    { 0x023A, L"Windows.UI.Xaml.Controls.GridView" },
    { 0x023B, L"Windows.UI.Xaml.Controls.ListView" },
    { 0x023C, L"Windows.UI.Xaml.Automation.Peers.AccessibilityView" },
    { 0x023F, L"Windows.UI.Xaml.Controls.Primitives.AnimationDirection" },
    { 0x0241, L"Windows.UI.Xaml.Controls.AppBarClosedDisplayMode" },
    { 0x0242, L"Windows.UI.Xaml.ApplicationTheme" },
    { 0x0245, L"Windows.UI.Xaml.Automation.Peers.AutomationControlType" },
    { 0x0247, L"Windows.UI.Xaml.Automation.Peers.AutomationLiveSetting" },
    { 0x024A, L"Windows.UI.Xaml.Data.BindingMode" },
    { 0x024C, L"Windows.UI.Xaml.Media.BrushMappingMode" },
    { 0x0256, L"Windows.UI.Xaml.Media.Animation.EasingMode" },
    { 0x0259, L"Windows.UI.Xaml.ElementTheme" },
    { 0x025B, L"Windows.UI.Xaml.Media.Animation.FillBehavior" },
    { 0x025D, L"Windows.UI.Xaml.FlowDirection" },
    { 0x025E, L"Windows.UI.Xaml.Controls.Primitives.FlyoutPlacementMode" },
    { 0x0268, L"Windows.UI.Text.FontStyle" },
    { 0x0270, L"Windows.UI.Xaml.HorizontalAlignment" },
    { 0x0274, L"Windows.UI.Xaml.Input.KeyboardNavigationMode" },
    { 0x0275, L"Windows.UI.Xaml.LineStackingStrategy" },
    { 0x0277, L"Windows.UI.Xaml.Controls.ListViewSelectionMode" },
    { 0x0279, L"Windows.UI.Xaml.Input.ManipulationModes" },
    { 0x027D, L"Windows.UI.Xaml.Navigation.NavigationCacheMode" },
    { 0x0280, L"Windows.UI.Xaml.OpticalMarginAlignment" },
    { 0x0281, L"Windows.UI.Xaml.Controls.Orientation" },
    { 0x0284, L"Windows.UI.Xaml.Media.PenLineCap" },
    { 0x0285, L"Windows.UI.Xaml.Media.PenLineJoin" },
    { 0x0286, L"Windows.UI.Xaml.Controls.Primitives.PlacementMode" },
    { 0x028B, L"Windows.UI.Xaml.Data.RelativeSourceMode" },
    { 0x028E, L"Windows.UI.Xaml.Controls.ScrollBarVisibility" },
    { 0x0290, L"Windows.UI.Xaml.Controls.Primitives.ScrollingIndicatorMode" },
    { 0x0292, L"Windows.UI.Xaml.Controls.ScrollMode" },
    { 0x0296, L"Windows.UI.Xaml.Controls.SnapPointsType" },
    { 0x0299, L"Windows.UI.Xaml.Media.Stretch" },
    { 0x029A, L"Windows.UI.Xaml.Controls.StretchDirection" },
    { 0x029E, L"Windows.UI.Xaml.Controls.Symbol" },
    { 0x02A0, L"Windows.UI.Xaml.TextAlignment" },
    { 0x02A3, L"Windows.UI.Xaml.TextLineBounds" },
    { 0x02A6, L"Windows.UI.Xaml.TextTrimming" },
    { 0x02A7, L"Windows.UI.Xaml.TextWrapping" },
    { 0x02AB, L"Windows.UI.Xaml.Data.UpdateSourceTrigger" },
    { 0x02AC, L"Windows.UI.Xaml.VerticalAlignment" },
    { 0x02B0, L"Windows.UI.Xaml.Visibility" },
    { 0x02B3, L"Windows.UI.Xaml.Controls.ZoomMode" },
    { 0x02D8, L"Windows.UI.Xaml.Controls.SplitView" },
    { 0x02D9, L"Windows.UI.Xaml.Controls.SplitViewDisplayMode" },
    { 0x02DA, L"Windows.UI.Xaml.Controls.SplitViewPanePlacement" },
    { 0x02DC, L"Windows.UI.Xaml.Media.Media3D.CompositeTransform3D" },
    { 0x02DD, L"Windows.UI.Xaml.Media.Media3D.PerspectiveTransform3D" },
    { 0x02E8, L"Windows.UI.Xaml.Controls.RelativePanel" },
    { 0x02EA, L"Windows.UI.Xaml.Internal.DeferredElement" },
    { 0x02ED, L"Windows.UI.Xaml.Controls.MenuFlyoutSubItem" },
    { 0x02F5, L"Windows.UI.Xaml.AdaptiveTrigger" },
    { 0x02F8, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenterCheckMode" },
    { 0x02FF, L"Windows.UI.Xaml.StateTrigger" },
    { 0x031D, L"Windows.UI.Xaml.Documents.UnderlineStyle" },
    { 0x0324, L"Windows.UI.Xaml.Automation.Peers.AutomationLandmarkType" },
    { 0x032C, L"Windows.UI.Xaml.Controls.CommandBarDefaultLabelPosition" },
    { 0x033D, L"Windows.UI.Xaml.Controls.MediaPlayerElement" },
    { 0x0340, L"Windows.UI.Xaml.ElementSoundMode" },
    { 0x0348, L"Windows.UI.Text.TextDecorations" },
    { 0x034A, L"Windows.UI.Xaml.Input.XYFocusKeyboardNavigationMode" },
    { 0x0352, L"Windows.UI.Xaml.Controls.ContentDialogButton" },
    { 0x0364, L"Windows.UI.Xaml.Input.XYFocusNavigationStrategy" },
    { 0x0369, L"Windows.UI.Xaml.Markup.IsApiContractNotPresent" },
    { 0x036A, L"Windows.UI.Xaml.Markup.IsApiContractPresent" },
    { 0x0370, L"Windows.UI.Xaml.ElementHighContrastAdjustment" },
    { 0x0388, L"Windows.UI.Xaml.Input.KeyboardAcceleratorPlacementMode" },
    { 0x0391, L"Windows.UI.Xaml.Automation.Peers.AutomationHeadingLevel" },
    { 0x039E, L"Windows.UI.Core.CoreCursorType" },
    { 0x03B9, L"Windows.UI.Xaml.Controls.BackgroundSizing" },
    { 0x03BB, L"Windows.UI.Xaml.BrushTransition" },
    { 0x03BF, L"Windows.UI.Xaml.ScalarTransition" },
    { 0x03C1, L"Windows.UI.Xaml.Input.StandardUICommand" },
    { 0x03C4, L"Windows.UI.Xaml.Media.ThemeShadow" },
};

/* Sorted by StableXbfPropertyIndex (id & 0x7FFF) — 579 entries */
static const struct xbf_known_prop known_props[] =
{
    { 0x0006, L"Windows.UI.Xaml.Automation.AutomationProperties", L"AccessibilityView", TRUE },
    { 0x0008, L"Windows.UI.Xaml.Automation.AutomationProperties", L"AutomationId", TRUE },
    { 0x000A, L"Windows.UI.Xaml.Automation.AutomationProperties", L"HelpText", TRUE },
    { 0x000E, L"Windows.UI.Xaml.Automation.AutomationProperties", L"LabeledBy", TRUE },
    { 0x000F, L"Windows.UI.Xaml.Automation.AutomationProperties", L"LiveSetting", TRUE },
    { 0x0010, L"Windows.UI.Xaml.Automation.AutomationProperties", L"Name", TRUE },
    { 0x001A, L"Windows.UI.Xaml.Controls.ToolTipService", L"ToolTip", TRUE },
    { 0x0048, L"Windows.UI.Xaml.Application", L"RequestedTheme", FALSE },
    { 0x0049, L"Windows.UI.Xaml.Application", L"Resources", FALSE },
    { 0x004E, L"Windows.UI.Xaml.Media.Brush", L"Opacity", FALSE },
    { 0x004F, L"Windows.UI.Xaml.Media.Brush", L"RelativeTransform", FALSE },
    { 0x0051, L"Windows.UI.Xaml.Data.CollectionViewSource", L"IsSourceGrouped", FALSE },
    { 0x005A, L"Windows.UI.Xaml.Media.Animation.ColorKeyFrame", L"KeyTime", FALSE },
    { 0x005B, L"Windows.UI.Xaml.Media.Animation.ColorKeyFrame", L"Value", FALSE },
    { 0x005D, L"Windows.UI.Xaml.Controls.ColumnDefinition", L"MaxWidth", FALSE },
    { 0x005E, L"Windows.UI.Xaml.Controls.ColumnDefinition", L"MinWidth", FALSE },
    { 0x005F, L"Windows.UI.Xaml.Controls.ColumnDefinition", L"Width", FALSE },
    { 0x006B, L"Windows.UI.Xaml.Media.Animation.DoubleKeyFrame", L"KeyTime", FALSE },
    { 0x006C, L"Windows.UI.Xaml.Media.Animation.DoubleKeyFrame", L"Value", FALSE },
    { 0x006F, L"Windows.UI.Xaml.Media.Animation.EasingFunctionBase", L"EasingMode", FALSE },
    { 0x0072, L"Windows.UI.Xaml.Controls.Primitives.FlyoutBase", L"AttachedFlyout", TRUE },
    { 0x0073, L"Windows.UI.Xaml.Controls.Primitives.FlyoutBase", L"Placement", FALSE },
    { 0x0075, L"Windows.UI.Xaml.FrameworkTemplate", L"Template", FALSE },
    { 0x0078, L"Windows.UI.Xaml.Media.GradientStop", L"Color", FALSE },
    { 0x0079, L"Windows.UI.Xaml.Media.GradientStop", L"Offset", FALSE },
    { 0x00B7, L"Windows.UI.Xaml.Media.Animation.ObjectKeyFrame", L"KeyTime", FALSE },
    { 0x00B8, L"Windows.UI.Xaml.Media.Animation.ObjectKeyFrame", L"Value", FALSE },
    { 0x00E3, L"Windows.UI.Xaml.Controls.RowDefinition", L"Height", FALSE },
    { 0x00E4, L"Windows.UI.Xaml.Controls.RowDefinition", L"MaxHeight", FALSE },
    { 0x00E5, L"Windows.UI.Xaml.Controls.RowDefinition", L"MinHeight", FALSE },
    { 0x00F4, L"Windows.UI.Xaml.Style", L"BasedOn", FALSE },
    { 0x00F7, L"Windows.UI.Xaml.Style", L"TargetType", FALSE },
    { 0x00FA, L"Windows.UI.Xaml.Documents.TextElement", L"FontFamily", FALSE },
    { 0x00FB, L"Windows.UI.Xaml.Documents.TextElement", L"FontSize", FALSE },
    { 0x00FE, L"Windows.UI.Xaml.Documents.TextElement", L"FontWeight", FALSE },
    { 0x00FF, L"Windows.UI.Xaml.Documents.TextElement", L"Foreground", FALSE },
    { 0x0108, L"Windows.UI.Xaml.Media.Animation.Timeline", L"BeginTime", FALSE },
    { 0x0109, L"Windows.UI.Xaml.Media.Animation.Timeline", L"Duration", FALSE },
    { 0x010A, L"Windows.UI.Xaml.Media.Animation.Timeline", L"FillBehavior", FALSE },
    { 0x010B, L"Windows.UI.Xaml.Media.Animation.Timeline", L"RepeatBehavior", FALSE },
    { 0x011E, L"Windows.UI.Xaml.Media.Animation.TransitionTarget", L"CompositeTransform", FALSE },
    { 0x0124, L"Windows.UI.Xaml.UIElement", L"AllowDrop", FALSE },
    { 0x0127, L"Windows.UI.Xaml.UIElement", L"Clip", FALSE },
    { 0x0128, L"Windows.UI.Xaml.UIElement", L"CompositeMode", FALSE },
    { 0x0129, L"Windows.UI.Xaml.UIElement", L"IsDoubleTapEnabled", FALSE },
    { 0x012A, L"Windows.UI.Xaml.UIElement", L"IsHitTestVisible", FALSE },
    { 0x012B, L"Windows.UI.Xaml.UIElement", L"IsHoldingEnabled", FALSE },
    { 0x012E, L"Windows.UI.Xaml.UIElement", L"ManipulationMode", FALSE },
    { 0x012F, L"Windows.UI.Xaml.UIElement", L"Opacity", FALSE },
    { 0x0133, L"Windows.UI.Xaml.UIElement", L"RenderTransform", FALSE },
    { 0x0134, L"Windows.UI.Xaml.UIElement", L"RenderTransformOrigin", FALSE },
    { 0x0137, L"Windows.UI.Xaml.UIElement", L"UseLayoutRounding", FALSE },
    { 0x0138, L"Windows.UI.Xaml.UIElement", L"Visibility", FALSE },
    { 0x0142, L"Windows.UI.Xaml.VisualState", L"Storyboard", FALSE },
    { 0x0143, L"Windows.UI.Xaml.VisualStateGroup", L"States", FALSE },
    { 0x0144, L"Windows.UI.Xaml.VisualStateGroup", L"Transitions", FALSE },
    { 0x0146, L"Windows.UI.Xaml.VisualStateManager", L"VisualStateGroups", TRUE },
    { 0x0147, L"Windows.UI.Xaml.VisualTransition", L"From", FALSE },
    { 0x0148, L"Windows.UI.Xaml.VisualTransition", L"GeneratedDuration", FALSE },
    { 0x0149, L"Windows.UI.Xaml.VisualTransition", L"GeneratedEasingFunction", FALSE },
    { 0x014A, L"Windows.UI.Xaml.VisualTransition", L"Storyboard", FALSE },
    { 0x014B, L"Windows.UI.Xaml.VisualTransition", L"To", FALSE },
    { 0x0162, L"Windows.UI.Xaml.Media.Animation.ColorAnimation", L"To", FALSE },
    { 0x0164, L"Windows.UI.Xaml.Media.Animation.ColorAnimationUsingKeyFrames", L"KeyFrames", FALSE },
    { 0x0167, L"Windows.UI.Xaml.Controls.ControlTemplate", L"TargetType", FALSE },
    { 0x016C, L"Windows.UI.Xaml.Media.Animation.DoubleAnimation", L"EasingFunction", FALSE },
    { 0x016E, L"Windows.UI.Xaml.Media.Animation.DoubleAnimation", L"From", FALSE },
    { 0x016F, L"Windows.UI.Xaml.Media.Animation.DoubleAnimation", L"To", FALSE },
    { 0x0170, L"Windows.UI.Xaml.Media.Animation.DoubleAnimationUsingKeyFrames", L"EnableDependentAnimation", FALSE },
    { 0x0171, L"Windows.UI.Xaml.Media.Animation.DoubleAnimationUsingKeyFrames", L"KeyFrames", FALSE },
    { 0x0175, L"Windows.UI.Xaml.Media.Animation.EasingDoubleKeyFrame", L"EasingFunction", FALSE },
    { 0x0176, L"Windows.UI.Xaml.Media.Animation.EasingPointKeyFrame", L"EasingFunction", FALSE },
    { 0x017F, L"Windows.UI.Xaml.Media.Animation.EntranceThemeTransition", L"IsStaggeringEnabled", FALSE },
    { 0x0182, L"Windows.UI.Xaml.Media.Animation.ExponentialEase", L"Exponent", FALSE },
    { 0x0183, L"Windows.UI.Xaml.Controls.Flyout", L"Content", FALSE },
    { 0x0184, L"Windows.UI.Xaml.Controls.Flyout", L"FlyoutPresenterStyle", FALSE },
    { 0x0188, L"Windows.UI.Xaml.FrameworkElement", L"FlowDirection", FALSE },
    { 0x0189, L"Windows.UI.Xaml.FrameworkElement", L"Height", FALSE },
    { 0x018A, L"Windows.UI.Xaml.FrameworkElement", L"HorizontalAlignment", FALSE },
    { 0x018C, L"Windows.UI.Xaml.FrameworkElement", L"Language", FALSE },
    { 0x018D, L"Windows.UI.Xaml.FrameworkElement", L"Margin", FALSE },
    { 0x018E, L"Windows.UI.Xaml.FrameworkElement", L"MaxHeight", FALSE },
    { 0x018F, L"Windows.UI.Xaml.FrameworkElement", L"MaxWidth", FALSE },
    { 0x0190, L"Windows.UI.Xaml.FrameworkElement", L"MinHeight", FALSE },
    { 0x0191, L"Windows.UI.Xaml.FrameworkElement", L"MinWidth", FALSE },
    { 0x0193, L"Windows.UI.Xaml.FrameworkElement", L"RequestedTheme", FALSE },
    { 0x0194, L"Windows.UI.Xaml.FrameworkElement", L"Resources", FALSE },
    { 0x0195, L"Windows.UI.Xaml.FrameworkElement", L"Style", FALSE },
    { 0x0196, L"Windows.UI.Xaml.FrameworkElement", L"Tag", FALSE },
    { 0x0198, L"Windows.UI.Xaml.FrameworkElement", L"VerticalAlignment", FALSE },
    { 0x0199, L"Windows.UI.Xaml.FrameworkElement", L"Width", FALSE },
    { 0x019E, L"Windows.UI.Xaml.Media.GradientBrush", L"GradientStops", FALSE },
    { 0x019F, L"Windows.UI.Xaml.Media.GradientBrush", L"MappingMode", FALSE },
    { 0x01AB, L"Windows.UI.Xaml.Controls.MenuFlyout", L"Items", FALSE },
    { 0x01AC, L"Windows.UI.Xaml.Controls.MenuFlyout", L"MenuFlyoutPresenterStyle", FALSE },
    { 0x01AE, L"Windows.UI.Xaml.Media.Animation.ObjectAnimationUsingKeyFrames", L"KeyFrames", FALSE },
    { 0x01B3, L"Windows.UI.Xaml.Media.PlaneProjection", L"CenterOfRotationY", FALSE },
    { 0x01B4, L"Windows.UI.Xaml.Media.PlaneProjection", L"CenterOfRotationZ", FALSE },
    { 0x01B8, L"Windows.UI.Xaml.Media.PlaneProjection", L"LocalOffsetX", FALSE },
    { 0x01BA, L"Windows.UI.Xaml.Media.PlaneProjection", L"LocalOffsetZ", FALSE },
    { 0x01BF, L"Windows.UI.Xaml.Media.Animation.PointAnimation", L"By", FALSE },
    { 0x01C3, L"Windows.UI.Xaml.Media.Animation.PointAnimation", L"To", FALSE },
    { 0x01CA, L"Windows.UI.Xaml.Media.PolyQuadraticBezierSegment", L"Points", FALSE },
    { 0x01CE, L"Windows.UI.Xaml.PVLStaggerFunction", L"Delay", FALSE },
    { 0x01D6, L"Windows.UI.Xaml.Media.RectangleGeometry", L"Rect", FALSE },
    { 0x01D7, L"Windows.UI.Xaml.Data.RelativeSource", L"Mode", FALSE },
    { 0x01D9, L"Windows.UI.Xaml.Media.Imaging.RenderTargetBitmap", L"PixelWidth", FALSE },
    { 0x01DA, L"Windows.UI.Xaml.Setter", L"Property", FALSE },
    { 0x01DB, L"Windows.UI.Xaml.Setter", L"Value", FALSE },
    { 0x01DC, L"Windows.UI.Xaml.Media.SolidColorBrush", L"Color", FALSE },
    { 0x01DE, L"Windows.UI.Xaml.Media.Animation.SplineDoubleKeyFrame", L"KeySpline", FALSE },
    { 0x01DF, L"Windows.UI.Xaml.Media.Animation.SplinePointKeyFrame", L"KeySpline", FALSE },
    { 0x01E1, L"Windows.UI.Xaml.Data.TemplateBinding", L"Property", FALSE },
    { 0x01E3, L"Windows.UI.Xaml.Media.TileBrush", L"AlignmentX", FALSE },
    { 0x01E4, L"Windows.UI.Xaml.Media.TileBrush", L"AlignmentY", FALSE },
    { 0x01E5, L"Windows.UI.Xaml.Media.TileBrush", L"Stretch", FALSE },
    { 0x01E7, L"Windows.UI.Xaml.Data.Binding", L"Converter", FALSE },
    { 0x01E9, L"Windows.UI.Xaml.Data.Binding", L"ConverterParameter", FALSE },
    { 0x01EA, L"Windows.UI.Xaml.Data.Binding", L"ElementName", FALSE },
    { 0x01EB, L"Windows.UI.Xaml.Data.Binding", L"FallbackValue", FALSE },
    { 0x01EC, L"Windows.UI.Xaml.Data.Binding", L"Mode", FALSE },
    { 0x01ED, L"Windows.UI.Xaml.Data.Binding", L"Path", FALSE },
    { 0x01EE, L"Windows.UI.Xaml.Data.Binding", L"RelativeSource", FALSE },
    { 0x01EF, L"Windows.UI.Xaml.Data.Binding", L"Source", FALSE },
    { 0x01F0, L"Windows.UI.Xaml.Data.Binding", L"TargetNullValue", FALSE },
    { 0x01F1, L"Windows.UI.Xaml.Data.Binding", L"UpdateSourceTrigger", FALSE },
    { 0x01F3, L"Windows.UI.Xaml.Media.Imaging.BitmapImage", L"DecodePixelHeight", FALSE },
    { 0x01F4, L"Windows.UI.Xaml.Media.Imaging.BitmapImage", L"CreateOptions", FALSE },
    { 0x01F5, L"Windows.UI.Xaml.Media.Imaging.BitmapImage", L"DecodePixelWidth", FALSE },
    { 0x01F6, L"Windows.UI.Xaml.Media.Imaging.BitmapImage", L"UriSource", FALSE },
    { 0x01F7, L"Windows.UI.Xaml.Controls.Border", L"Background", FALSE },
    { 0x01F8, L"Windows.UI.Xaml.Controls.Border", L"BorderBrush", FALSE },
    { 0x01F9, L"Windows.UI.Xaml.Controls.Border", L"BorderThickness", FALSE },
    { 0x01FA, L"Windows.UI.Xaml.Controls.Border", L"Child", FALSE },
    { 0x01FC, L"Windows.UI.Xaml.Controls.Border", L"CornerRadius", FALSE },
    { 0x01FD, L"Windows.UI.Xaml.Controls.Border", L"Padding", FALSE },
    { 0x0209, L"Windows.UI.Xaml.Media.CompositeTransform", L"TranslateX", FALSE },
    { 0x020A, L"Windows.UI.Xaml.Media.CompositeTransform", L"TranslateY", FALSE },
    { 0x020B, L"Windows.UI.Xaml.Controls.ContentPresenter", L"CharacterSpacing", FALSE },
    { 0x020C, L"Windows.UI.Xaml.Controls.ContentPresenter", L"Content", FALSE },
    { 0x020D, L"Windows.UI.Xaml.Controls.ContentPresenter", L"ContentTemplate", FALSE },
    { 0x020E, L"Windows.UI.Xaml.Controls.ContentPresenter", L"ContentTemplateSelector", FALSE },
    { 0x020F, L"Windows.UI.Xaml.Controls.ContentPresenter", L"ContentTransitions", FALSE },
    { 0x0210, L"Windows.UI.Xaml.Controls.ContentPresenter", L"FontFamily", FALSE },
    { 0x0211, L"Windows.UI.Xaml.Controls.ContentPresenter", L"FontSize", FALSE },
    { 0x0212, L"Windows.UI.Xaml.Controls.ContentPresenter", L"FontStretch", FALSE },
    { 0x0213, L"Windows.UI.Xaml.Controls.ContentPresenter", L"FontStyle", FALSE },
    { 0x0214, L"Windows.UI.Xaml.Controls.ContentPresenter", L"FontWeight", FALSE },
    { 0x0215, L"Windows.UI.Xaml.Controls.ContentPresenter", L"Foreground", FALSE },
    { 0x0216, L"Windows.UI.Xaml.Controls.ContentPresenter", L"IsTextScaleFactorEnabled", FALSE },
    { 0x0217, L"Windows.UI.Xaml.Controls.ContentPresenter", L"LineStackingStrategy", FALSE },
    { 0x0218, L"Windows.UI.Xaml.Controls.ContentPresenter", L"MaxLines", FALSE },
    { 0x0219, L"Windows.UI.Xaml.Controls.ContentPresenter", L"OpticalMarginAlignment", FALSE },
    { 0x021A, L"Windows.UI.Xaml.Controls.ContentPresenter", L"SelectedContentTemplate", FALSE },
    { 0x021B, L"Windows.UI.Xaml.Controls.ContentPresenter", L"TextLineBounds", FALSE },
    { 0x021C, L"Windows.UI.Xaml.Controls.ContentPresenter", L"TextWrapping", FALSE },
    { 0x021D, L"Windows.UI.Xaml.Controls.Control", L"Background", FALSE },
    { 0x021E, L"Windows.UI.Xaml.Controls.Control", L"BorderBrush", FALSE },
    { 0x021F, L"Windows.UI.Xaml.Controls.Control", L"BorderThickness", FALSE },
    { 0x0220, L"Windows.UI.Xaml.Controls.Control", L"CharacterSpacing", FALSE },
    { 0x0222, L"Windows.UI.Xaml.Controls.Control", L"FocusState", FALSE },
    { 0x0223, L"Windows.UI.Xaml.Controls.Control", L"FontFamily", FALSE },
    { 0x0224, L"Windows.UI.Xaml.Controls.Control", L"FontSize", FALSE },
    { 0x0226, L"Windows.UI.Xaml.Controls.Control", L"FontStyle", FALSE },
    { 0x0227, L"Windows.UI.Xaml.Controls.Control", L"FontWeight", FALSE },
    { 0x0228, L"Windows.UI.Xaml.Controls.Control", L"Foreground", FALSE },
    { 0x0229, L"Windows.UI.Xaml.Controls.Control", L"HorizontalContentAlignment", FALSE },
    { 0x022A, L"Windows.UI.Xaml.Controls.Control", L"IsEnabled", FALSE },
    { 0x022B, L"Windows.UI.Xaml.Controls.Control", L"IsTabStop", FALSE },
    { 0x022C, L"Windows.UI.Xaml.Controls.Control", L"IsTextScaleFactorEnabled", FALSE },
    { 0x022D, L"Windows.UI.Xaml.Controls.Control", L"Padding", FALSE },
    { 0x022E, L"Windows.UI.Xaml.Controls.Control", L"TabIndex", FALSE },
    { 0x022F, L"Windows.UI.Xaml.Controls.Control", L"TabNavigation", FALSE },
    { 0x0230, L"Windows.UI.Xaml.Controls.Control", L"Template", FALSE },
    { 0x0231, L"Windows.UI.Xaml.Controls.Control", L"VerticalContentAlignment", FALSE },
    { 0x0232, L"Windows.UI.Xaml.Internal.DisplayMemberTemplate", L"DisplayMemberPath", FALSE },
    { 0x0235, L"Windows.UI.Xaml.Media.Animation.DragItemThemeAnimation", L"TargetName", FALSE },
    { 0x0236, L"Windows.UI.Xaml.Media.Animation.DragOverThemeAnimation", L"Direction", FALSE },
    { 0x0237, L"Windows.UI.Xaml.Media.Animation.DragOverThemeAnimation", L"TargetName", FALSE },
    { 0x0238, L"Windows.UI.Xaml.Media.Animation.DragOverThemeAnimation", L"ToOffset", FALSE },
    { 0x0239, L"Windows.UI.Xaml.Media.Animation.DropTargetItemThemeAnimation", L"TargetName", FALSE },
    { 0x023A, L"Windows.UI.Xaml.Media.Animation.FadeInThemeAnimation", L"TargetName", FALSE },
    { 0x023B, L"Windows.UI.Xaml.Media.Animation.FadeOutThemeAnimation", L"TargetName", FALSE },
    { 0x0248, L"Windows.UI.Xaml.Controls.IconElement", L"Foreground", FALSE },
    { 0x024B, L"Windows.UI.Xaml.Controls.Image", L"NineGrid", FALSE },
    { 0x024C, L"Windows.UI.Xaml.Controls.Image", L"Source", FALSE },
    { 0x024D, L"Windows.UI.Xaml.Controls.Image", L"Stretch", FALSE },
    { 0x024F, L"Windows.UI.Xaml.Media.ImageBrush", L"ImageSource", FALSE },
    { 0x0250, L"Windows.UI.Xaml.Documents.InlineUIContainer", L"Child", FALSE },
    { 0x0252, L"Windows.UI.Xaml.Controls.ItemsPresenter", L"Footer", FALSE },
    { 0x0253, L"Windows.UI.Xaml.Controls.ItemsPresenter", L"FooterTemplate", FALSE },
    { 0x0254, L"Windows.UI.Xaml.Controls.ItemsPresenter", L"FooterTransitions", FALSE },
    { 0x0255, L"Windows.UI.Xaml.Controls.ItemsPresenter", L"Header", FALSE },
    { 0x0256, L"Windows.UI.Xaml.Controls.ItemsPresenter", L"HeaderTemplate", FALSE },
    { 0x0257, L"Windows.UI.Xaml.Controls.ItemsPresenter", L"HeaderTransitions", FALSE },
    { 0x0259, L"Windows.UI.Xaml.Controls.ItemsPresenter", L"Padding", FALSE },
    { 0x025A, L"Windows.UI.Xaml.Media.LinearGradientBrush", L"EndPoint", FALSE },
    { 0x025B, L"Windows.UI.Xaml.Media.LinearGradientBrush", L"StartPoint", FALSE },
    { 0x0287, L"Windows.UI.Xaml.Controls.Panel", L"Background", FALSE },
    { 0x0288, L"Windows.UI.Xaml.Controls.Panel", L"Children", FALSE },
    { 0x0289, L"Windows.UI.Xaml.Controls.Panel", L"ChildrenTransitions", FALSE },
    { 0x028C, L"Windows.UI.Xaml.Documents.Paragraph", L"Inlines", FALSE },
    { 0x0294, L"Windows.UI.Xaml.Media.Animation.PointerDownThemeAnimation", L"TargetName", FALSE },
    { 0x029C, L"Windows.UI.Xaml.Controls.Primitives.Popup", L"Child", FALSE },
    { 0x02AB, L"Windows.UI.Xaml.Media.Animation.RepositionThemeAnimation", L"FromHorizontalOffset", FALSE },
    { 0x02AD, L"Windows.UI.Xaml.Media.Animation.RepositionThemeAnimation", L"TargetName", FALSE },
    { 0x02AF, L"Windows.UI.Xaml.ResourceDictionary", L"MergedDictionaries", FALSE },
    { 0x02B0, L"Windows.UI.Xaml.ResourceDictionary", L"Source", FALSE },
    { 0x02B1, L"Windows.UI.Xaml.ResourceDictionary", L"ThemeDictionaries", FALSE },
    { 0x02B3, L"Windows.UI.Xaml.Controls.RichTextBlock", L"Blocks", FALSE },
    { 0x02B5, L"Windows.UI.Xaml.Controls.RichTextBlock", L"FontFamily", FALSE },
    { 0x02B6, L"Windows.UI.Xaml.Controls.RichTextBlock", L"FontSize", FALSE },
    { 0x02B9, L"Windows.UI.Xaml.Controls.RichTextBlock", L"FontWeight", FALSE },
    { 0x02BA, L"Windows.UI.Xaml.Controls.RichTextBlock", L"Foreground", FALSE },
    { 0x02BE, L"Windows.UI.Xaml.Controls.RichTextBlock", L"IsTextSelectionEnabled", FALSE },
    { 0x02C0, L"Windows.UI.Xaml.Controls.RichTextBlock", L"LineStackingStrategy", FALSE },
    { 0x02C2, L"Windows.UI.Xaml.Controls.RichTextBlock", L"OpticalMarginAlignment", FALSE },
    { 0x02C3, L"Windows.UI.Xaml.Controls.RichTextBlock", L"OverflowContentTarget", FALSE },
    { 0x02C4, L"Windows.UI.Xaml.Controls.RichTextBlock", L"Padding", FALSE },
    { 0x02C5, L"Windows.UI.Xaml.Controls.RichTextBlock", L"SelectedText", FALSE },
    { 0x02C7, L"Windows.UI.Xaml.Controls.RichTextBlock", L"TextAlignment", FALSE },
    { 0x02C9, L"Windows.UI.Xaml.Controls.RichTextBlock", L"TextLineBounds", FALSE },
    { 0x02CB, L"Windows.UI.Xaml.Controls.RichTextBlock", L"TextTrimming", FALSE },
    { 0x02CC, L"Windows.UI.Xaml.Controls.RichTextBlock", L"TextWrapping", FALSE },
    { 0x02D1, L"Windows.UI.Xaml.Media.RotateTransform", L"Angle", FALSE },
    { 0x02D6, L"Windows.UI.Xaml.Documents.Run", L"Text", FALSE },
    { 0x02D8, L"Windows.UI.Xaml.Media.ScaleTransform", L"CenterY", FALSE },
    { 0x02D9, L"Windows.UI.Xaml.Media.ScaleTransform", L"ScaleX", FALSE },
    { 0x02DA, L"Windows.UI.Xaml.Media.ScaleTransform", L"ScaleY", FALSE },
    { 0x02DD, L"Windows.UI.Xaml.Shapes.Shape", L"Fill", FALSE },
    { 0x02DF, L"Windows.UI.Xaml.Shapes.Shape", L"Stretch", FALSE },
    { 0x02E0, L"Windows.UI.Xaml.Shapes.Shape", L"Stroke", FALSE },
    { 0x02E4, L"Windows.UI.Xaml.Shapes.Shape", L"StrokeEndLineCap", FALSE },
    { 0x02E5, L"Windows.UI.Xaml.Shapes.Shape", L"StrokeLineJoin", FALSE },
    { 0x02E7, L"Windows.UI.Xaml.Shapes.Shape", L"StrokeStartLineCap", FALSE },
    { 0x02E8, L"Windows.UI.Xaml.Shapes.Shape", L"StrokeThickness", FALSE },
    { 0x02ED, L"Windows.UI.Xaml.Documents.Span", L"Inlines", FALSE },
    { 0x02F0, L"Windows.UI.Xaml.Media.Animation.SplitCloseThemeAnimation", L"ClosedTargetName", FALSE },
    { 0x02F5, L"Windows.UI.Xaml.Media.Animation.SplitCloseThemeAnimation", L"OffsetFromCenter", FALSE },
    { 0x02F6, L"Windows.UI.Xaml.Media.Animation.SplitCloseThemeAnimation", L"OpenedLength", FALSE },
    { 0x02F8, L"Windows.UI.Xaml.Media.Animation.SplitCloseThemeAnimation", L"OpenedTargetName", FALSE },
    { 0x02FB, L"Windows.UI.Xaml.Media.Animation.SplitOpenThemeAnimation", L"ClosedTargetName", FALSE },
    { 0x0300, L"Windows.UI.Xaml.Media.Animation.SplitOpenThemeAnimation", L"OffsetFromCenter", FALSE },
    { 0x0301, L"Windows.UI.Xaml.Media.Animation.SplitOpenThemeAnimation", L"OpenedLength", FALSE },
    { 0x0303, L"Windows.UI.Xaml.Media.Animation.SplitOpenThemeAnimation", L"OpenedTargetName", FALSE },
    { 0x0304, L"Windows.UI.Xaml.Media.Animation.Storyboard", L"Children", FALSE },
    { 0x0306, L"Windows.UI.Xaml.Media.Animation.Storyboard", L"TargetName", TRUE },
    { 0x0307, L"Windows.UI.Xaml.Media.Animation.Storyboard", L"TargetProperty", TRUE },
    { 0x030D, L"Windows.UI.Xaml.Media.Animation.SwipeHintThemeAnimation", L"ToVerticalOffset", FALSE },
    { 0x030E, L"Windows.UI.Xaml.Controls.TextBlock", L"CharacterSpacing", FALSE },
    { 0x030F, L"Windows.UI.Xaml.Controls.TextBlock", L"FontFamily", FALSE },
    { 0x0310, L"Windows.UI.Xaml.Controls.TextBlock", L"FontSize", FALSE },
    { 0x0312, L"Windows.UI.Xaml.Controls.TextBlock", L"FontStyle", FALSE },
    { 0x0313, L"Windows.UI.Xaml.Controls.TextBlock", L"FontWeight", FALSE },
    { 0x0314, L"Windows.UI.Xaml.Controls.TextBlock", L"Foreground", FALSE },
    { 0x0315, L"Windows.UI.Xaml.Controls.TextBlock", L"Inlines", FALSE },
    { 0x0317, L"Windows.UI.Xaml.Controls.TextBlock", L"IsTextScaleFactorEnabled", FALSE },
    { 0x0318, L"Windows.UI.Xaml.Controls.TextBlock", L"IsTextSelectionEnabled", FALSE },
    { 0x0319, L"Windows.UI.Xaml.Controls.TextBlock", L"LineHeight", FALSE },
    { 0x031A, L"Windows.UI.Xaml.Controls.TextBlock", L"LineStackingStrategy", FALSE },
    { 0x031B, L"Windows.UI.Xaml.Controls.TextBlock", L"MaxLines", FALSE },
    { 0x031C, L"Windows.UI.Xaml.Controls.TextBlock", L"OpticalMarginAlignment", FALSE },
    { 0x031D, L"Windows.UI.Xaml.Controls.TextBlock", L"Padding", FALSE },
    { 0x0320, L"Windows.UI.Xaml.Controls.TextBlock", L"Text", FALSE },
    { 0x0321, L"Windows.UI.Xaml.Controls.TextBlock", L"TextAlignment", FALSE },
    { 0x0322, L"Windows.UI.Xaml.Controls.TextBlock", L"TextDecorations", FALSE },
    { 0x0323, L"Windows.UI.Xaml.Controls.TextBlock", L"TextLineBounds", FALSE },
    { 0x0325, L"Windows.UI.Xaml.Controls.TextBlock", L"TextTrimming", FALSE },
    { 0x0326, L"Windows.UI.Xaml.Controls.TextBlock", L"TextWrapping", FALSE },
    { 0x032E, L"Windows.UI.Xaml.Media.TranslateTransform", L"X", FALSE },
    { 0x032F, L"Windows.UI.Xaml.Media.TranslateTransform", L"Y", FALSE },
    { 0x0333, L"Windows.UI.Xaml.Controls.Viewbox", L"Child", FALSE },
    { 0x0334, L"Windows.UI.Xaml.Controls.Viewbox", L"Stretch", FALSE },
    { 0x0335, L"Windows.UI.Xaml.Controls.Viewbox", L"StretchDirection", FALSE },
    { 0x033B, L"Windows.UI.Xaml.Controls.BitmapIcon", L"UriSource", FALSE },
    { 0x033D, L"Windows.UI.Xaml.Controls.Canvas", L"Top", TRUE },
    { 0x033E, L"Windows.UI.Xaml.Controls.Canvas", L"ZIndex", TRUE },
    { 0x0340, L"Windows.UI.Xaml.Controls.ContentControl", L"Content", FALSE },
    { 0x0341, L"Windows.UI.Xaml.Controls.ContentControl", L"ContentTemplate", FALSE },
    { 0x0342, L"Windows.UI.Xaml.Controls.ContentControl", L"ContentTemplateSelector", FALSE },
    { 0x0343, L"Windows.UI.Xaml.Controls.ContentControl", L"ContentTransitions", FALSE },
    { 0x034F, L"Windows.UI.Xaml.Controls.DatePicker", L"Orientation", FALSE },
    { 0x0353, L"Windows.UI.Xaml.Controls.FontIcon", L"FontFamily", FALSE },
    { 0x0354, L"Windows.UI.Xaml.Controls.FontIcon", L"FontSize", FALSE },
    { 0x0355, L"Windows.UI.Xaml.Controls.FontIcon", L"FontStyle", FALSE },
    { 0x0356, L"Windows.UI.Xaml.Controls.FontIcon", L"FontWeight", FALSE },
    { 0x0357, L"Windows.UI.Xaml.Controls.FontIcon", L"Glyph", FALSE },
    { 0x0358, L"Windows.UI.Xaml.Controls.FontIcon", L"IsTextScaleFactorEnabled", FALSE },
    { 0x0359, L"Windows.UI.Xaml.Controls.Grid", L"Column", TRUE },
    { 0x035A, L"Windows.UI.Xaml.Controls.Grid", L"ColumnDefinitions", FALSE },
    { 0x035B, L"Windows.UI.Xaml.Controls.Grid", L"ColumnSpan", TRUE },
    { 0x035C, L"Windows.UI.Xaml.Controls.Grid", L"Row", TRUE },
    { 0x035D, L"Windows.UI.Xaml.Controls.Grid", L"RowDefinitions", FALSE },
    { 0x035E, L"Windows.UI.Xaml.Controls.Grid", L"RowSpan", TRUE },
    { 0x036D, L"Windows.UI.Xaml.Documents.Hyperlink", L"NavigateUri", FALSE },
    { 0x036F, L"Windows.UI.Xaml.Controls.ItemsControl", L"DisplayMemberPath", FALSE },
    { 0x0374, L"Windows.UI.Xaml.Controls.ItemsControl", L"ItemContainerStyle", FALSE },
    { 0x0375, L"Windows.UI.Xaml.Controls.ItemsControl", L"ItemContainerStyleSelector", FALSE },
    { 0x0376, L"Windows.UI.Xaml.Controls.ItemsControl", L"ItemContainerTransitions", FALSE },
    { 0x0377, L"Windows.UI.Xaml.Controls.ItemsControl", L"Items", FALSE },
    { 0x0379, L"Windows.UI.Xaml.Controls.ItemsControl", L"ItemsPanel", FALSE },
    { 0x037A, L"Windows.UI.Xaml.Controls.ItemsControl", L"ItemsSource", FALSE },
    { 0x037B, L"Windows.UI.Xaml.Controls.ItemsControl", L"ItemTemplate", FALSE },
    { 0x037C, L"Windows.UI.Xaml.Controls.ItemsControl", L"ItemTemplateSelector", FALSE },
    { 0x037E, L"Windows.UI.Xaml.Shapes.Line", L"X2", FALSE },
    { 0x0386, L"Windows.UI.Xaml.Controls.MediaTransportControls", L"IsFullWindowButtonVisible", FALSE },
    { 0x0390, L"Windows.UI.Xaml.Controls.MediaTransportControls", L"IsZoomButtonVisible", FALSE },
    { 0x0391, L"Windows.UI.Xaml.Controls.PasswordBox", L"Header", FALSE },
    { 0x0392, L"Windows.UI.Xaml.Controls.PasswordBox", L"HeaderTemplate", FALSE },
    { 0x0399, L"Windows.UI.Xaml.Controls.PasswordBox", L"SelectionHighlightColor", FALSE },
    { 0x039A, L"Windows.UI.Xaml.Shapes.Path", L"Data", FALSE },
    { 0x039B, L"Windows.UI.Xaml.Controls.PathIcon", L"Data", FALSE },
    { 0x03A3, L"Windows.UI.Xaml.Controls.Primitives.RangeBase", L"Maximum", FALSE },
    { 0x03A4, L"Windows.UI.Xaml.Controls.Primitives.RangeBase", L"Minimum", FALSE },
    { 0x03A6, L"Windows.UI.Xaml.Controls.Primitives.RangeBase", L"Value", FALSE },
    { 0x03A7, L"Windows.UI.Xaml.Shapes.Rectangle", L"RadiusX", FALSE },
    { 0x03A8, L"Windows.UI.Xaml.Shapes.Rectangle", L"RadiusY", FALSE },
    { 0x03AA, L"Windows.UI.Xaml.Controls.RichEditBox", L"Header", FALSE },
    { 0x03AB, L"Windows.UI.Xaml.Controls.RichEditBox", L"HeaderTemplate", FALSE },
    { 0x03B3, L"Windows.UI.Xaml.Controls.RichEditBox", L"SelectionHighlightColor", FALSE },
    { 0x03B5, L"Windows.UI.Xaml.Controls.RichEditBox", L"TextWrapping", FALSE },
    { 0x03BE, L"Windows.UI.Xaml.Controls.SemanticZoom", L"IsZoomOutButtonEnabled", FALSE },
    { 0x03C2, L"Windows.UI.Xaml.Controls.StackPanel", L"Orientation", FALSE },
    { 0x03C3, L"Windows.UI.Xaml.Controls.SymbolIcon", L"Symbol", FALSE },
    { 0x03C5, L"Windows.UI.Xaml.Controls.TextBox", L"Header", FALSE },
    { 0x03C6, L"Windows.UI.Xaml.Controls.TextBox", L"HeaderTemplate", FALSE },
    { 0x03CC, L"Windows.UI.Xaml.Controls.TextBox", L"IsSpellCheckEnabled", FALSE },
    { 0x03CF, L"Windows.UI.Xaml.Controls.TextBox", L"PlaceholderText", FALSE },
    { 0x03D2, L"Windows.UI.Xaml.Controls.TextBox", L"SelectionHighlightColor", FALSE },
    { 0x03D5, L"Windows.UI.Xaml.Controls.TextBox", L"Text", FALSE },
    { 0x03D6, L"Windows.UI.Xaml.Controls.TextBox", L"TextAlignment", FALSE },
    { 0x03D7, L"Windows.UI.Xaml.Controls.TextBox", L"TextWrapping", FALSE },
    { 0x03DF, L"Windows.UI.Xaml.Controls.ToggleSwitch", L"Header", FALSE },
    { 0x03E0, L"Windows.UI.Xaml.Controls.ToggleSwitch", L"HeaderTemplate", FALSE },
    { 0x03E7, L"Windows.UI.Xaml.Controls.UserControl", L"Content", FALSE },
    { 0x03EC, L"Windows.UI.Xaml.Controls.VariableSizedWrapGrid", L"MaximumRowsOrColumns", FALSE },
    { 0x03ED, L"Windows.UI.Xaml.Controls.VariableSizedWrapGrid", L"Orientation", FALSE },
    { 0x03F8, L"Windows.UI.Xaml.Controls.AppBar", L"ClosedDisplayMode", FALSE },
    { 0x03FB, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"AutoMaximizeSuggestionArea", FALSE },
    { 0x03FC, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"Header", FALSE },
    { 0x03FD, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"IsSuggestionListOpen", FALSE },
    { 0x03FE, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"MaxSuggestionListHeight", FALSE },
    { 0x03FF, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"PlaceholderText", FALSE },
    { 0x0400, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"Text", FALSE },
    { 0x0401, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"TextBoxStyle", FALSE },
    { 0x0402, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"TextMemberPath", FALSE },
    { 0x0403, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"UpdateTextOnSelect", FALSE },
    { 0x0406, L"Windows.UI.Xaml.Controls.Primitives.ButtonBase", L"Command", FALSE },
    { 0x0407, L"Windows.UI.Xaml.Controls.Primitives.ButtonBase", L"CommandParameter", FALSE },
    { 0x0417, L"Windows.UI.Xaml.Controls.Frame", L"CacheSize", FALSE },
    { 0x0438, L"Windows.UI.Xaml.Controls.ItemsStackPanel", L"Orientation", FALSE },
    { 0x0439, L"Windows.UI.Xaml.Controls.ItemsWrapGrid", L"CacheLength", FALSE },
    { 0x043E, L"Windows.UI.Xaml.Controls.ItemsWrapGrid", L"MaximumRowsOrColumns", FALSE },
    { 0x043F, L"Windows.UI.Xaml.Controls.ItemsWrapGrid", L"Orientation", FALSE },
    { 0x0440, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBrush", FALSE },
    { 0x0443, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"ContentMargin", FALSE },
    { 0x0444, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"DisabledOpacity", FALSE },
    { 0x0445, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"DragBackground", FALSE },
    { 0x0446, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"DragForeground", FALSE },
    { 0x0447, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"DragOpacity", FALSE },
    { 0x0448, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"FocusBorderBrush", FALSE },
    { 0x044B, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"PlaceholderBackground", FALSE },
    { 0x044C, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"PointerOverBackground", FALSE },
    { 0x044E, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"ReorderHintOffset", FALSE },
    { 0x044F, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedBackground", FALSE },
    { 0x0450, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedBorderThickness", FALSE },
    { 0x0451, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedForeground", FALSE },
    { 0x0452, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedPointerOverBackground", FALSE },
    { 0x0453, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedPointerOverBorderBrush", FALSE },
    { 0x0454, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectionCheckMarkVisualEnabled", FALSE },
    { 0x045C, L"Windows.UI.Xaml.Controls.Page", L"NavigationCacheMode", FALSE },
    { 0x0467, L"Windows.UI.Xaml.Controls.Primitives.Selector", L"SelectedIndex", FALSE },
    { 0x0471, L"Windows.UI.Xaml.Controls.Slider", L"Header", FALSE },
    { 0x0472, L"Windows.UI.Xaml.Controls.Slider", L"HeaderTemplate", FALSE },
    { 0x0475, L"Windows.UI.Xaml.Controls.Slider", L"IsThumbToolTipEnabled", FALSE },
    { 0x0480, L"Windows.UI.Xaml.Controls.ToolTip", L"Placement", FALSE },
    { 0x0484, L"Windows.UI.Xaml.Controls.Button", L"Flyout", FALSE },
    { 0x0485, L"Windows.UI.Xaml.Controls.ComboBox", L"Header", FALSE },
    { 0x0486, L"Windows.UI.Xaml.Controls.ComboBox", L"HeaderTemplate", FALSE },
    { 0x048A, L"Windows.UI.Xaml.Controls.ComboBox", L"MaxDropDownHeight", FALSE },
    { 0x048B, L"Windows.UI.Xaml.Controls.ComboBox", L"PlaceholderText", FALSE },
    { 0x0492, L"Windows.UI.Xaml.Controls.HyperlinkButton", L"NavigateUri", FALSE },
    { 0x0495, L"Windows.UI.Xaml.Controls.ListViewBase", L"CanDragItems", FALSE },
    { 0x0496, L"Windows.UI.Xaml.Controls.ListViewBase", L"CanReorderItems", FALSE },
    { 0x0497, L"Windows.UI.Xaml.Controls.ListViewBase", L"DataFetchSize", FALSE },
    { 0x0498, L"Windows.UI.Xaml.Controls.ListViewBase", L"Footer", FALSE },
    { 0x0499, L"Windows.UI.Xaml.Controls.ListViewBase", L"FooterTemplate", FALSE },
    { 0x049A, L"Windows.UI.Xaml.Controls.ListViewBase", L"FooterTransitions", FALSE },
    { 0x049B, L"Windows.UI.Xaml.Controls.ListViewBase", L"Header", FALSE },
    { 0x049C, L"Windows.UI.Xaml.Controls.ListViewBase", L"HeaderTemplate", FALSE },
    { 0x049D, L"Windows.UI.Xaml.Controls.ListViewBase", L"HeaderTransitions", FALSE },
    { 0x049E, L"Windows.UI.Xaml.Controls.ListViewBase", L"IncrementalLoadingThreshold", FALSE },
    { 0x04A1, L"Windows.UI.Xaml.Controls.ListViewBase", L"IsItemClickEnabled", FALSE },
    { 0x04A2, L"Windows.UI.Xaml.Controls.ListViewBase", L"IsSwipeEnabled", FALSE },
    { 0x04A6, L"Windows.UI.Xaml.Controls.ListViewBase", L"SelectionMode", FALSE },
    { 0x04A8, L"Windows.UI.Xaml.Controls.ListViewBase", L"ShowsScrollingPlaceholders", FALSE },
    { 0x04A9, L"Windows.UI.Xaml.Controls.Primitives.RepeatButton", L"Delay", FALSE },
    { 0x04AA, L"Windows.UI.Xaml.Controls.Primitives.RepeatButton", L"Interval", FALSE },
    { 0x04AB, L"Windows.UI.Xaml.Controls.ScrollViewer", L"BringIntoViewOnFocusChange", TRUE },
    { 0x04AC, L"Windows.UI.Xaml.Controls.ScrollViewer", L"ComputedHorizontalScrollBarVisibility", FALSE },
    { 0x04B1, L"Windows.UI.Xaml.Controls.ScrollViewer", L"HorizontalScrollBarVisibility", TRUE },
    { 0x04B2, L"Windows.UI.Xaml.Controls.ScrollViewer", L"HorizontalScrollMode", TRUE },
    { 0x04B5, L"Windows.UI.Xaml.Controls.ScrollViewer", L"IsDeferredScrollingEnabled", TRUE },
    { 0x04B6, L"Windows.UI.Xaml.Controls.ScrollViewer", L"IsHorizontalRailEnabled", TRUE },
    { 0x04B7, L"Windows.UI.Xaml.Controls.ScrollViewer", L"IsHorizontalScrollChainingEnabled", TRUE },
    { 0x04B9, L"Windows.UI.Xaml.Controls.ScrollViewer", L"IsVerticalRailEnabled", TRUE },
    { 0x04BA, L"Windows.UI.Xaml.Controls.ScrollViewer", L"IsVerticalScrollChainingEnabled", TRUE },
    { 0x04C5, L"Windows.UI.Xaml.Controls.ScrollViewer", L"VerticalScrollBarVisibility", TRUE },
    { 0x04C6, L"Windows.UI.Xaml.Controls.ScrollViewer", L"VerticalScrollMode", TRUE },
    { 0x04C8, L"Windows.UI.Xaml.Controls.ScrollViewer", L"VerticalSnapPointsType", FALSE },
    { 0x04CC, L"Windows.UI.Xaml.Controls.ScrollViewer", L"ZoomMode", TRUE },
    { 0x04D2, L"Windows.UI.Xaml.Controls.VirtualizingStackPanel", L"AreScrollSnapPointsRegular", FALSE },
    { 0x04D5, L"Windows.UI.Xaml.Controls.VirtualizingStackPanel", L"Orientation", FALSE },
    { 0x04DD, L"Windows.UI.Xaml.Controls.AppBarButton", L"Icon", FALSE },
    { 0x04E0, L"Windows.UI.Xaml.Controls.AppBarToggleButton", L"Icon", FALSE },
    { 0x04E5, L"Windows.UI.Xaml.Controls.RadioButton", L"GroupName", FALSE },
    { 0x056D, L"Windows.UI.Xaml.Controls.MediaTransportControls", L"IsZoomEnabled", FALSE },
    { 0x0591, L"Windows.UI.Xaml.Controls.ContentPresenter", L"LineHeight", FALSE },
    { 0x05BB, L"Windows.UI.Xaml.Controls.SplitView", L"CompactPaneLength", FALSE },
    { 0x05BC, L"Windows.UI.Xaml.Controls.SplitView", L"Content", FALSE },
    { 0x05BD, L"Windows.UI.Xaml.Controls.SplitView", L"DisplayMode", FALSE },
    { 0x05BE, L"Windows.UI.Xaml.Controls.SplitView", L"IsPaneOpen", FALSE },
    { 0x05BF, L"Windows.UI.Xaml.Controls.SplitView", L"OpenPaneLength", FALSE },
    { 0x05C0, L"Windows.UI.Xaml.Controls.SplitView", L"Pane", FALSE },
    { 0x05C1, L"Windows.UI.Xaml.Controls.SplitView", L"PanePlacement", FALSE },
    { 0x05C2, L"Windows.UI.Xaml.Controls.SplitView", L"TemplateSettings", FALSE },
    { 0x05C3, L"Windows.UI.Xaml.UIElement", L"Transform3D", FALSE },
    { 0x05E4, L"Windows.UI.Xaml.Controls.RelativePanel", L"Above", TRUE },
    { 0x05E5, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignBottomWith", TRUE },
    { 0x05E6, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignLeftWith", TRUE },
    { 0x05EB, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignRightWith", TRUE },
    { 0x05EC, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignTopWith", TRUE },
    { 0x05ED, L"Windows.UI.Xaml.Controls.RelativePanel", L"Below", TRUE },
    { 0x05F0, L"Windows.UI.Xaml.Controls.RelativePanel", L"LeftOf", TRUE },
    { 0x05F1, L"Windows.UI.Xaml.Controls.RelativePanel", L"RightOf", TRUE },
    { 0x05F8, L"Windows.UI.Xaml.Controls.SplitView", L"PaneBackground", FALSE },
    { 0x05F9, L"Windows.UI.Xaml.Controls.ItemsStackPanel", L"AreStickyGroupHeadersEnabled", FALSE },
    { 0x05FB, L"Windows.UI.Xaml.Controls.MenuFlyoutSubItem", L"Items", FALSE },
    { 0x0610, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignHorizontalCenterWith", TRUE },
    { 0x0611, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignVerticalCenterWith", TRUE },
    { 0x0616, L"Windows.UI.Xaml.VisualState", L"Setters", FALSE },
    { 0x0617, L"Windows.UI.Xaml.VisualState", L"StateTriggers", FALSE },
    { 0x0619, L"Windows.UI.Xaml.AdaptiveTrigger", L"MinWindowWidth", FALSE },
    { 0x061A, L"Windows.UI.Xaml.Setter", L"Target", FALSE },
    { 0x061D, L"Windows.UI.Xaml.Controls.CalendarView", L"BlackoutForeground", FALSE },
    { 0x061E, L"Windows.UI.Xaml.Controls.CalendarView", L"CalendarItemBackground", FALSE },
    { 0x061F, L"Windows.UI.Xaml.Controls.CalendarView", L"CalendarItemBorderBrush", FALSE },
    { 0x0620, L"Windows.UI.Xaml.Controls.CalendarView", L"CalendarItemBorderThickness", FALSE },
    { 0x0621, L"Windows.UI.Xaml.Controls.CalendarView", L"CalendarItemForeground", FALSE },
    { 0x0623, L"Windows.UI.Xaml.Controls.CalendarView", L"DayItemFontFamily", FALSE },
    { 0x0624, L"Windows.UI.Xaml.Controls.CalendarView", L"DayItemFontSize", FALSE },
    { 0x0627, L"Windows.UI.Xaml.Controls.CalendarView", L"FirstOfMonthLabelFontFamily", FALSE },
    { 0x0628, L"Windows.UI.Xaml.Controls.CalendarView", L"FirstOfMonthLabelFontSize", FALSE },
    { 0x062B, L"Windows.UI.Xaml.Controls.CalendarView", L"FirstOfYearDecadeLabelFontFamily", FALSE },
    { 0x062C, L"Windows.UI.Xaml.Controls.CalendarView", L"FirstOfYearDecadeLabelFontSize", FALSE },
    { 0x062F, L"Windows.UI.Xaml.Controls.CalendarView", L"FocusBorderBrush", FALSE },
    { 0x0632, L"Windows.UI.Xaml.Controls.CalendarView", L"HoverBorderBrush", FALSE },
    { 0x0634, L"Windows.UI.Xaml.Controls.CalendarView", L"MonthYearItemFontFamily", FALSE },
    { 0x0635, L"Windows.UI.Xaml.Controls.CalendarView", L"MonthYearItemFontSize", FALSE },
    { 0x0638, L"Windows.UI.Xaml.Controls.CalendarView", L"OutOfScopeBackground", FALSE },
    { 0x0639, L"Windows.UI.Xaml.Controls.CalendarView", L"OutOfScopeForeground", FALSE },
    { 0x063A, L"Windows.UI.Xaml.Controls.CalendarView", L"PressedBorderBrush", FALSE },
    { 0x063B, L"Windows.UI.Xaml.Controls.CalendarView", L"PressedForeground", FALSE },
    { 0x063C, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedBorderBrush", FALSE },
    { 0x063D, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedForeground", FALSE },
    { 0x063E, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedHoverBorderBrush", FALSE },
    { 0x063F, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedPressedBorderBrush", FALSE },
    { 0x0640, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayFontWeight", FALSE },
    { 0x0641, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayForeground", FALSE },
    { 0x0645, L"Windows.UI.Xaml.Controls.MediaTransportControls", L"IsCompact", FALSE },
    { 0x0646, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignBottomWithPanel", TRUE },
    { 0x0647, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignHorizontalCenterWithPanel", TRUE },
    { 0x0648, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignLeftWithPanel", TRUE },
    { 0x0649, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignRightWithPanel", TRUE },
    { 0x064A, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignTopWithPanel", TRUE },
    { 0x064B, L"Windows.UI.Xaml.Controls.RelativePanel", L"AlignVerticalCenterWithPanel", TRUE },
    { 0x064F, L"Windows.UI.Xaml.Automation.AutomationProperties", L"PositionInSet", TRUE },
    { 0x0651, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxBrush", FALSE },
    { 0x0652, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckMode", FALSE },
    { 0x0654, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"PressedBackground", FALSE },
    { 0x0655, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedPressedBackground", FALSE },
    { 0x0657, L"Windows.UI.Xaml.Controls.Control", L"IsTemplateFocusTarget", TRUE },
    { 0x0658, L"Windows.UI.Xaml.Controls.Control", L"UseSystemFocusVisuals", FALSE },
    { 0x065C, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"FocusSecondaryBorderBrush", FALSE },
    { 0x065E, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"PointerOverForeground", FALSE },
    { 0x065F, L"Windows.UI.Xaml.Controls.FontIcon", L"MirroredWhenRightToLeft", FALSE },
    { 0x0680, L"Windows.UI.Xaml.Controls.CalendarDatePicker", L"CalendarViewStyle", FALSE },
    { 0x0686, L"Windows.UI.Xaml.Controls.CalendarDatePicker", L"Header", FALSE },
    { 0x0687, L"Windows.UI.Xaml.Controls.CalendarDatePicker", L"HeaderTemplate", FALSE },
    { 0x0690, L"Windows.UI.Xaml.Controls.ContentPresenter", L"Background", FALSE },
    { 0x0691, L"Windows.UI.Xaml.Controls.ContentPresenter", L"BorderBrush", FALSE },
    { 0x0692, L"Windows.UI.Xaml.Controls.ContentPresenter", L"BorderThickness", FALSE },
    { 0x0693, L"Windows.UI.Xaml.Controls.ContentPresenter", L"CornerRadius", FALSE },
    { 0x0694, L"Windows.UI.Xaml.Controls.ContentPresenter", L"Padding", FALSE },
    { 0x0695, L"Windows.UI.Xaml.Controls.Grid", L"BorderBrush", FALSE },
    { 0x0696, L"Windows.UI.Xaml.Controls.Grid", L"BorderThickness", FALSE },
    { 0x0697, L"Windows.UI.Xaml.Controls.Grid", L"CornerRadius", FALSE },
    { 0x0698, L"Windows.UI.Xaml.Controls.Grid", L"Padding", FALSE },
    { 0x0699, L"Windows.UI.Xaml.Controls.RelativePanel", L"BorderBrush", FALSE },
    { 0x069A, L"Windows.UI.Xaml.Controls.RelativePanel", L"BorderThickness", FALSE },
    { 0x069B, L"Windows.UI.Xaml.Controls.RelativePanel", L"CornerRadius", FALSE },
    { 0x069C, L"Windows.UI.Xaml.Controls.RelativePanel", L"Padding", FALSE },
    { 0x069D, L"Windows.UI.Xaml.Controls.StackPanel", L"BorderBrush", FALSE },
    { 0x069E, L"Windows.UI.Xaml.Controls.StackPanel", L"BorderThickness", FALSE },
    { 0x069F, L"Windows.UI.Xaml.Controls.StackPanel", L"CornerRadius", FALSE },
    { 0x06A0, L"Windows.UI.Xaml.Controls.StackPanel", L"Padding", FALSE },
    { 0x06A5, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"QueryIcon", FALSE },
    { 0x06A6, L"Windows.UI.Xaml.StateTrigger", L"IsActive", FALSE },
    { 0x06A7, L"Windows.UI.Xaml.Controls.ContentPresenter", L"HorizontalContentAlignment", FALSE },
    { 0x06A8, L"Windows.UI.Xaml.Controls.ContentPresenter", L"VerticalContentAlignment", FALSE },
    { 0x06B8, L"Windows.UI.Xaml.Controls.CommandBar", L"CommandBarOverflowPresenterStyle", FALSE },
    { 0x06CD, L"Windows.UI.Xaml.Documents.Hyperlink", L"UnderlineStyle", FALSE },
    { 0x06CE, L"Windows.UI.Xaml.Controls.CalendarView", L"DisabledForeground", FALSE },
    { 0x06CF, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayBackground", FALSE },
    { 0x06D0, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayBlackoutBackground", FALSE },
    { 0x06D3, L"Windows.UI.Xaml.Controls.CalendarView", L"TodaySelectedInnerBorderBrush", FALSE },
    { 0x06D8, L"Windows.UI.Xaml.Controls.Control", L"IsFocusEngagementEnabled", FALSE },
    { 0x06E6, L"Windows.UI.Xaml.Automation.AutomationProperties", L"LandmarkType", TRUE },
    { 0x06EB, L"Windows.UI.Xaml.Controls.ListViewBase", L"SingleSelectionFollowsFocus", FALSE },
    { 0x06F6, L"Windows.UI.Xaml.FrameworkElement", L"AllowFocusOnInteraction", FALSE },
    { 0x06F9, L"Windows.UI.Xaml.UIElement", L"ContextFlyout", FALSE },
    { 0x070D, L"Windows.UI.Xaml.Controls.Control", L"XYFocusLeft", FALSE },
    { 0x070E, L"Windows.UI.Xaml.Controls.Control", L"XYFocusRight", FALSE },
    { 0x071A, L"Windows.UI.Xaml.Controls.CommandBar", L"DefaultLabelPosition", FALSE },
    { 0x071B, L"Windows.UI.Xaml.Controls.CommandBar", L"IsDynamicOverflowEnabled", FALSE },
    { 0x072A, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"LightDismissOverlayMode", FALSE },
    { 0x072F, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualMargin", FALSE },
    { 0x0730, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualPrimaryBrush", FALSE },
    { 0x0731, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualPrimaryThickness", FALSE },
    { 0x0732, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualSecondaryBrush", FALSE },
    { 0x0733, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualSecondaryThickness", FALSE },
    { 0x0737, L"Windows.UI.Xaml.FrameworkElement", L"AllowFocusWhenDisabled", FALSE },
    { 0x073A, L"Windows.UI.Xaml.UIElement", L"ExitDisplayModeOnAccessKeyInvoked", FALSE },
    { 0x073E, L"Windows.UI.Xaml.Controls.MediaPlayerElement", L"AreTransportControlsEnabled", FALSE },
    { 0x073F, L"Windows.UI.Xaml.Controls.MediaPlayerElement", L"AutoPlay", FALSE },
    { 0x0745, L"Windows.UI.Xaml.Controls.MediaPlayerElement", L"TransportControls", FALSE },
    { 0x074E, L"Windows.UI.Xaml.Controls.Control", L"ElementSoundMode", FALSE },
    { 0x0757, L"Windows.UI.Xaml.Documents.TextElement", L"TextDecorations", FALSE },
    { 0x075A, L"Windows.UI.Xaml.Controls.Control", L"DefaultStyleResourceUri", FALSE },
    { 0x075C, L"Windows.UI.Xaml.Controls.ContentDialog", L"PrimaryButtonStyle", FALSE },
    { 0x075D, L"Windows.UI.Xaml.Controls.ContentDialog", L"SecondaryButtonStyle", FALSE },
    { 0x0769, L"Windows.UI.Xaml.UIElement", L"XYFocusKeyboardNavigation", FALSE },
    { 0x077E, L"Windows.UI.Xaml.UIElement", L"XYFocusDownNavigationStrategy", FALSE },
    { 0x077F, L"Windows.UI.Xaml.UIElement", L"XYFocusLeftNavigationStrategy", FALSE },
    { 0x0780, L"Windows.UI.Xaml.UIElement", L"XYFocusRightNavigationStrategy", FALSE },
    { 0x0781, L"Windows.UI.Xaml.UIElement", L"XYFocusUpNavigationStrategy", FALSE },
    { 0x0792, L"Windows.UI.Xaml.Controls.ContentDialog", L"CloseButtonStyle", FALSE },
    { 0x07A8, L"Windows.UI.Xaml.Media.XamlCompositionBrushBase", L"FallbackColor", FALSE },
    { 0x07AA, L"Windows.UI.Xaml.UIElement", L"Lights", FALSE },
    { 0x07AB, L"Windows.UI.Xaml.Controls.MenuFlyoutItem", L"Icon", FALSE },
    { 0x07AC, L"Windows.UI.Xaml.Controls.MenuFlyoutSubItem", L"Icon", FALSE },
    { 0x07AD, L"Windows.UI.Xaml.Controls.BitmapIcon", L"ShowAsMonochrome", FALSE },
    { 0x07AF, L"Windows.UI.Xaml.UIElement", L"HighContrastAdjustment", FALSE },
    { 0x07B1, L"Windows.UI.Xaml.UIElement", L"TabFocusNavigation", FALSE },
    { 0x07C9, L"Windows.UI.Xaml.Controls.Grid", L"ColumnSpacing", FALSE },
    { 0x07CA, L"Windows.UI.Xaml.Controls.Grid", L"RowSpacing", FALSE },
    { 0x07CB, L"Windows.UI.Xaml.Controls.StackPanel", L"Spacing", FALSE },
    { 0x07CE, L"Windows.UI.Xaml.Controls.TextBlock", L"HorizontalTextAlignment", FALSE },
    { 0x07D0, L"Windows.UI.Xaml.Controls.TextBox", L"HorizontalTextAlignment", FALSE },
    { 0x07D1, L"Windows.UI.Xaml.Controls.TextBox", L"PlaceholderForeground", FALSE },
    { 0x07D9, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"RevealBackground", FALSE },
    { 0x07DA, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"RevealBackgroundShowsAboveContent", FALSE },
    { 0x07DB, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"RevealBorderBrush", FALSE },
    { 0x07DC, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"RevealBorderThickness", FALSE },
    { 0x07EC, L"Windows.UI.Xaml.UIElement", L"KeyboardAcceleratorPlacementMode", FALSE },
    { 0x07F0, L"Windows.UI.Xaml.Controls.MediaTransportControls", L"IsCompactOverlayButtonVisible", FALSE },
    { 0x0815, L"Windows.UI.Xaml.Automation.AutomationProperties", L"HeadingLevel", TRUE },
    { 0x081F, L"Windows.UI.Xaml.Controls.RichEditBox", L"ContentLinkBackgroundColor", FALSE },
    { 0x0820, L"Windows.UI.Xaml.Controls.RichEditBox", L"ContentLinkForegroundColor", FALSE },
    { 0x0840, L"Windows.UI.Xaml.Controls.IconSource", L"Foreground", FALSE },
    { 0x0841, L"Windows.UI.Xaml.Controls.BitmapIconSource", L"ShowAsMonochrome", FALSE },
    { 0x0842, L"Windows.UI.Xaml.Controls.BitmapIconSource", L"UriSource", FALSE },
    { 0x0843, L"Windows.UI.Xaml.Controls.FontIconSource", L"FontFamily", FALSE },
    { 0x0844, L"Windows.UI.Xaml.Controls.FontIconSource", L"FontSize", FALSE },
    { 0x0845, L"Windows.UI.Xaml.Controls.FontIconSource", L"FontStyle", FALSE },
    { 0x0846, L"Windows.UI.Xaml.Controls.FontIconSource", L"FontWeight", FALSE },
    { 0x0847, L"Windows.UI.Xaml.Controls.FontIconSource", L"Glyph", FALSE },
    { 0x0848, L"Windows.UI.Xaml.Controls.FontIconSource", L"IsTextScaleFactorEnabled", FALSE },
    { 0x0849, L"Windows.UI.Xaml.Controls.FontIconSource", L"MirroredWhenRightToLeft", FALSE },
    { 0x084A, L"Windows.UI.Xaml.Controls.PathIconSource", L"Data", FALSE },
    { 0x084B, L"Windows.UI.Xaml.Controls.SymbolIconSource", L"Symbol", FALSE },
    { 0x0853, L"Windows.UI.Xaml.Controls.IconSourceElement", L"IconSource", FALSE },
    { 0x085F, L"Windows.UI.Xaml.Controls.Control", L"CornerRadius", FALSE },
    { 0x0865, L"Windows.UI.Xaml.Automation.AutomationProperties", L"IsDialog", TRUE },
    { 0x086E, L"Windows.UI.Xaml.Controls.ScrollViewer", L"CanContentRenderOutsideBounds", TRUE },
    { 0x086F, L"Windows.UI.Xaml.Controls.RichEditBox", L"SelectionFlyout", FALSE },
    { 0x0870, L"Windows.UI.Xaml.Controls.TextBox", L"SelectionFlyout", FALSE },
    { 0x0871, L"Windows.UI.Xaml.Controls.Border", L"BackgroundSizing", FALSE },
    { 0x0872, L"Windows.UI.Xaml.Controls.ContentPresenter", L"BackgroundSizing", FALSE },
    { 0x0873, L"Windows.UI.Xaml.Controls.Control", L"BackgroundSizing", FALSE },
    { 0x0874, L"Windows.UI.Xaml.Controls.Grid", L"BackgroundSizing", FALSE },
    { 0x087B, L"Windows.UI.Xaml.Controls.ScrollViewer", L"ReduceViewportForCoreInputViewOcclusions", FALSE },
    { 0x08A9, L"Windows.UI.Xaml.Controls.TextBox", L"Description", FALSE },
    { 0x08AD, L"Windows.UI.Xaml.Controls.PasswordBox", L"SelectionFlyout", FALSE },
    { 0x08AE, L"Windows.UI.Xaml.Controls.Border", L"BackgroundTransition", FALSE },
    { 0x08AF, L"Windows.UI.Xaml.Controls.ContentPresenter", L"BackgroundTransition", FALSE },
    { 0x08B0, L"Windows.UI.Xaml.Controls.Panel", L"BackgroundTransition", FALSE },
    { 0x08D0, L"Windows.UI.Xaml.UIElement", L"OpacityTransition", FALSE },
    { 0x08D5, L"Windows.UI.Xaml.BrushTransition", L"Duration", FALSE },
    { 0x08D6, L"Windows.UI.Xaml.ScalarTransition", L"Duration", FALSE },
    { 0x08E8, L"Windows.UI.Xaml.Controls.ScrollContentPresenter", L"SizesContentToTemplatedParent", FALSE },
    { 0x08E9, L"Windows.UI.Xaml.Controls.ComboBox", L"TextBoxStyle", FALSE },
    { 0x08FC, L"Windows.UI.Xaml.Controls.CalendarDatePicker", L"Description", FALSE },
    { 0x0904, L"Windows.UI.Xaml.Controls.PasswordBox", L"Description", FALSE },
    { 0x090C, L"Windows.UI.Xaml.Controls.RichEditBox", L"Description", FALSE },
    { 0x091B, L"Windows.UI.Xaml.Controls.AutoSuggestBox", L"Description", FALSE },
    { 0x0923, L"Windows.UI.Xaml.Controls.ComboBox", L"Description", FALSE },
    { 0x095F, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectionIndicatorVisualEnabled", FALSE },
    { 0x0960, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectionIndicatorBrush", FALSE },
    { 0x0962, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectionIndicatorPointerOverBrush", FALSE },
    { 0x0963, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectionIndicatorPressedBrush", FALSE },
    { 0x096A, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedBorderBrush", FALSE },
    { 0x096B, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedInnerBorderBrush", FALSE },
    { 0x096C, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxCornerRadius", FALSE },
    { 0x096D, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectionIndicatorCornerRadius", FALSE },
    { 0x096E, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedDisabledBorderBrush", FALSE },
    { 0x096F, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedPressedBorderBrush", FALSE },
    { 0x0970, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectedDisabledBackground", FALSE },
    { 0x0971, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"PointerOverBorderBrush", FALSE },
    { 0x0972, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxPointerOverBrush", FALSE },
    { 0x0973, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxPressedBrush", FALSE },
    { 0x0974, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckDisabledBrush", FALSE },
    { 0x0975, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckPressedBrush", FALSE },
    { 0x0976, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxBorderBrush", FALSE },
    { 0x0977, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxDisabledBorderBrush", FALSE },
    { 0x0978, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxPressedBorderBrush", FALSE },
    { 0x0979, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxDisabledBrush", FALSE },
    { 0x097A, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxSelectedBrush", FALSE },
    { 0x097B, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxSelectedDisabledBrush", FALSE },
    { 0x097C, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxSelectedPointerOverBrush", FALSE },
    { 0x097D, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxSelectedPressedBrush", FALSE },
    { 0x097E, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"CheckBoxPointerOverBorderBrush", FALSE },
    { 0x097F, L"Windows.UI.Xaml.Controls.Primitives.ListViewItemPresenter", L"SelectionIndicatorDisabledBrush", FALSE },
    { 0x0980, L"Windows.UI.Xaml.Controls.CalendarView", L"BlackoutBackground", FALSE },
    { 0x0981, L"Windows.UI.Xaml.Controls.CalendarView", L"BlackoutStrikethroughBrush", FALSE },
    { 0x0983, L"Windows.UI.Xaml.Controls.CalendarView", L"CalendarItemDisabledBackground", FALSE },
    { 0x0984, L"Windows.UI.Xaml.Controls.CalendarView", L"CalendarItemHoverBackground", FALSE },
    { 0x0985, L"Windows.UI.Xaml.Controls.CalendarView", L"CalendarItemPressedBackground", FALSE },
    { 0x0986, L"Windows.UI.Xaml.Controls.CalendarView", L"DayItemMargin", FALSE },
    { 0x0987, L"Windows.UI.Xaml.Controls.CalendarView", L"FirstOfMonthLabelMargin", FALSE },
    { 0x0988, L"Windows.UI.Xaml.Controls.CalendarView", L"FirstOfYearDecadeLabelMargin", FALSE },
    { 0x0989, L"Windows.UI.Xaml.Controls.CalendarView", L"MonthYearItemMargin", FALSE },
    { 0x098A, L"Windows.UI.Xaml.Controls.CalendarView", L"OutOfScopeHoverForeground", FALSE },
    { 0x098B, L"Windows.UI.Xaml.Controls.CalendarView", L"OutOfScopePressedForeground", FALSE },
    { 0x098C, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedDisabledBorderBrush", FALSE },
    { 0x098D, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedDisabledForeground", FALSE },
    { 0x098E, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedHoverForeground", FALSE },
    { 0x098F, L"Windows.UI.Xaml.Controls.CalendarView", L"SelectedPressedForeground", FALSE },
    { 0x0990, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayBlackoutForeground", FALSE },
    { 0x0991, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayDisabledBackground", FALSE },
    { 0x0992, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayHoverBackground", FALSE },
    { 0x0993, L"Windows.UI.Xaml.Controls.CalendarView", L"TodayPressedBackground", FALSE },
    { 0x0997, L"Windows.UI.Xaml.Automation.AutomationProperties", L"AutomationControlType", TRUE },
};

static const WCHAR *xbf_lookup_stable_type( UINT16 stable_id )
{
    size_t lo = 0, hi = ARRAY_SIZE( known_types );
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (known_types[mid].id < stable_id) lo = mid + 1;
        else if (known_types[mid].id > stable_id) hi = mid;
        else return known_types[mid].name;
    }
    return NULL;
}

static const struct xbf_known_prop *xbf_lookup_stable_prop( UINT16 stable_id )
{
    size_t lo = 0, hi = ARRAY_SIZE( known_props );
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (known_props[mid].id < stable_id) lo = mid + 1;
        else if (known_props[mid].id > stable_id) hi = mid;
        else return &known_props[mid];
    }
    return NULL;
}

static BOOL xbf_is_value_type( UINT16 stable_tid )
{
    if (stable_tid >= 0x023C && stable_tid <= 0x02B3)
        return TRUE; /* Standard XAML enum types (AccessibilityView .. ZoomMode) */
    switch (stable_tid)
    {
    case 0x0024: /* Windows.Foundation.Boolean */
    case 0x002A: /* Windows.UI.Color */
    case 0x002E: /* Windows.UI.Xaml.CornerRadius */
    case 0x0034: /* Windows.Foundation.Double */
    case 0x003C: /* Windows.UI.Text.FontWeight */
    case 0x0041: /* Windows.UI.Xaml.GridLength */
    case 0x004C: /* Windows.Foundation.Int32 */
    case 0x0071: /* Windows.Foundation.String */
    case 0x007C: /* Windows.UI.Xaml.Thickness */
    case 0x00CA: /* Windows.UI.Xaml.Duration */
    case 0x02D9: /* SplitViewDisplayMode */
    case 0x02DA: /* SplitViewPanePlacement */
    case 0x02F8: /* ListViewItemPresenterCheckMode */
    case 0x031D: /* UnderlineStyle */
    case 0x0324: /* AutomationLandmarkType */
    case 0x032C: /* CommandBarDefaultLabelPosition */
    case 0x0340: /* ElementSoundMode */
    case 0x0348: /* TextDecorations */
    case 0x034A: /* XYFocusKeyboardNavigationMode */
    case 0x0352: /* ContentDialogButton */
    case 0x0364: /* XYFocusNavigationStrategy */
    case 0x0370: /* ElementHighContrastAdjustment */
    case 0x0388: /* KeyboardAcceleratorPlacementMode */
    case 0x0391: /* AutomationHeadingLevel */
    case 0x039E: /* CoreCursorType */
    case 0x03B9: /* BackgroundSizing */
        return TRUE;
    default:
        return FALSE;
    }
}

static void xbf_resolve_type_name( const struct xbf_file *xf, UINT16 type_id, WCHAR *buf, size_t cap )
{
    buf[0] = 0;
    if (type_id & 0x8000)
    {
        const WCHAR *name = xbf_lookup_stable_type( type_id & 0x7FFF );
        if (name) { lstrcpynW( buf, name, cap ); return; }
        swprintf( buf, cap, L"KnownType_0x%04x", type_id );
        return;
    }
    if (type_id < xf->type_count)
    {
        const struct xbf_type_entry *te = &xf->types[type_id];
        const WCHAR *simple = xbf_get_string( xf, te->str_id );
        const WCHAR *xns = (te->ns_id < xf->xml_ns_count) ? xbf_get_string( xf, xf->xml_ns_str_ids[te->ns_id] ) : L"";
        if (!wcsncmp( xns, L"using:", 6 ))
        {
            const WCHAR *ns = xns + 6;
            const WCHAR *q = wcschr( ns, '?' );
            if (q)
                swprintf( buf, cap, L"%.*ls.%ls", (int)(q - ns), ns, simple );
            else
                swprintf( buf, cap, L"%ls.%ls", ns, simple );
        }
        else
            lstrcpynW( buf, simple, cap );
    }
}

struct xbf_resolved_prop
{
    WCHAR owner[256];
    WCHAR name[128];
    BOOL is_attached;
    BOOL is_local;
};

static void xbf_resolve_prop_info( const struct xbf_file *xf, UINT16 prop_id, struct xbf_resolved_prop *out )
{
    memset( out, 0, sizeof(*out) );
    if (prop_id & 0x8000)
    {
        const struct xbf_known_prop *kp = xbf_lookup_stable_prop( prop_id & 0x7FFF );
        if (kp)
        {
            lstrcpynW( out->owner, kp->owner, ARRAY_SIZE( out->owner ) );
            lstrcpynW( out->name, kp->name, ARRAY_SIZE( out->name ) );
            out->is_attached = kp->is_attached;
            return;
        }
        swprintf( out->name, ARRAY_SIZE( out->name ), L"KnownProp_0x%04x", prop_id );
        return;
    }
    if (prop_id < xf->prop_count)
    {
        const struct xbf_prop_entry *pe = &xf->props[prop_id];
        lstrcpynW( out->name, xbf_get_string( xf, pe->str_id ), ARRAY_SIZE( out->name ) );
        xbf_resolve_type_name( xf, (UINT16)pe->type_id, out->owner, ARRAY_SIZE( out->owner ) );
        out->is_attached = (pe->flags & 0x10) != 0;
        out->is_local = TRUE;
    }
}

static struct xaml_dp *xbf_find_dp_exact_owner( const WCHAR *owner_full, const WCHAR *prop_name )
{
    const WCHAR *dot, *short_owner;
    struct xaml_dp *dp;

    if (!owner_full || !owner_full[0] || !prop_name || !prop_name[0]) return NULL;
    dot = wcsrchr( owner_full, '.' );
    short_owner = dot ? dot + 1 : NULL;

    dp = xaml_dp_find_by_name( owner_full, prop_name );
    if (dp && dp->owner_type_name &&
        (!wcscmp( dp->owner_type_name, owner_full ) ||
         (short_owner && !wcscmp( dp->owner_type_name, short_owner ))))
        return dp;

    if (short_owner)
    {
        dp = xaml_dp_find_by_name( short_owner, prop_name );
        if (dp && dp->owner_type_name &&
            (!wcscmp( dp->owner_type_name, short_owner ) ||
             !wcscmp( dp->owner_type_name, owner_full )))
            return dp;
    }
    return NULL;
}

static BOOL xbf_try_metadata_set( const WCHAR *owner_type, const WCHAR *prop_name,
                                  IInspectable *target, IInspectable *value, HRESULT *out_hr )
{
    BOOL rel = FALSE, handled = FALSE;
    IXamlMetadataProvider *prov;
    HSTRING h_owner = NULL, h_prop = NULL;
    IXamlType *xt = NULL;
    IXamlMember *xm = NULL;

    if (!owner_type || !owner_type[0] || !prop_name || !prop_name[0] || !target) return FALSE;
    if (!wcsncmp( owner_type, L"Windows.UI.Xaml.", 16 )) return FALSE;
    prov = get_active_metadata_provider( &rel );
    if (!prov) return FALSE;

    if ((xt = xbf_meta_get_type_cached( prov, owner_type )))
    {
        if (SUCCEEDED(WindowsCreateString( prop_name, wcslen( prop_name ), &h_prop )))
        {
            if (SUCCEEDED(IXamlType_GetMember( xt, h_prop, &xm )) && xm)
                {
                    IInspectable *send_val = value;
                    IInspectable *converted = NULL;
                    IXamlType *mtype = NULL;
                    HRESULT hr;

                    if (value && SUCCEEDED(IXamlMember_get_Type( xm, &mtype )) && mtype)
                    {
                        HSTRING mname = NULL;
                        const WCHAR *mn = NULL;
                        if (SUCCEEDED(IXamlType_get_FullName( mtype, &mname )) && mname)
                            mn = WindowsGetStringRawBuffer( mname, NULL );

                        if (mn && wcscmp( mn, L"String" ) && wcscmp( mn, L"System.String" ) &&
                            wcscmp( mn, L"Object" ) && wcscmp( mn, L"System.Object" ))
                        {
                            HSTRING s = NULL;
                            Color c;
                            boolean bv;
                            INT32 iv;
                            DOUBLE dv;
                            if ((!wcscmp( mn, L"Boolean" ) || !wcscmp( mn, L"System.Boolean" ) ||
                                 wcsstr( mn, L"Nullable`1<Boolean>" ) || wcsstr( mn, L"IReference`1<Boolean>" )) &&
                                SUCCEEDED(xaml_unbox_boolean( value, &bv )))
                            {
                                xaml_box_boolean( bv, &converted );
                            }
                            else if ((!wcscmp( mn, L"Int32" ) || !wcscmp( mn, L"System.Int32" ) ||
                                      wcsstr( mn, L"Nullable`1<Int32>" ) || wcsstr( mn, L"IReference`1<Int32>" )) &&
                                     SUCCEEDED(xaml_unbox_int32( value, &iv )))
                            {
                                xaml_box_int32( iv, &converted );
                            }
                            else if ((!wcscmp( mn, L"UInt32" ) || !wcscmp( mn, L"System.UInt32" ) ||
                                      wcsstr( mn, L"Nullable`1<UInt32>" ) || wcsstr( mn, L"IReference`1<UInt32>" )) &&
                                     SUCCEEDED(xaml_unbox_int32( value, &iv )))
                            {
                                xaml_box_uint32( (UINT32)iv, &converted );
                            }
                            else if ((!wcscmp( mn, L"Double" ) || !wcscmp( mn, L"System.Double" ) ||
                                      wcsstr( mn, L"Nullable`1<Double>" ) || wcsstr( mn, L"IReference`1<Double>" )) &&
                                     SUCCEEDED(xaml_unbox_double( value, &dv )))
                            {
                                xaml_box_double( dv, &converted );
                            }
                            else if ((!wcscmp( mn, L"Single" ) || !wcscmp( mn, L"System.Single" ) ||
                                      wcsstr( mn, L"Nullable`1<Single>" ) || wcsstr( mn, L"IReference`1<Single>" )) &&
                                     SUCCEEDED(xaml_unbox_double( value, &dv )))
                            {
                                xaml_box_float( (FLOAT)dv, &converted );
                            }
                            else if ((!wcscmp( mn, L"Windows.Foundation.TimeSpan" ) || !wcscmp( mn, L"TimeSpan" ) ||
                                      wcsstr( mn, L"Nullable`1<TimeSpan>" ) || wcsstr( mn, L"IReference`1<Windows.Foundation.TimeSpan>" )) &&
                                     SUCCEEDED(xaml_unbox_string( value, &s )) && s)
                            {
                                const WCHAR *raw = WindowsGetStringRawBuffer( s, NULL );
                                int h = 0, m = 0;
                                double sec = 0.0;
                                if (raw)
                                {
                                    if (swscanf( raw, L"%d:%d:%lf", &h, &m, &sec ) == 3)
                                        sec += h * 3600.0 + m * 60.0;
                                    else if (swscanf( raw, L"%d:%lf", &m, &sec ) == 2)
                                        sec += m * 60.0;
                                    else
                                        sec = wcstod( raw, NULL );
                                    xaml_box_timespan( xaml_timespan_from_ticks( (INT64)(sec * 10000000.0) ), &converted );
                                }
                                WindowsDeleteString( s );
                            }
                            else if (!wcscmp( mn, L"Windows.UI.Xaml.Thickness" ) &&
                                     SUCCEEDED(xaml_unbox_string( value, &s )) && s)
                            {
                                Thickness th;
                                if (SUCCEEDED(xaml_parse_thickness_string( WindowsGetStringRawBuffer( s, NULL ), &th )))
                                    xaml_box_thickness( th, &converted );
                                WindowsDeleteString( s );
                            }
                            else if ((!wcscmp( mn, L"Windows.Foundation.Uri" ) || !wcscmp( mn, L"System.Uri" )) &&
                                     SUCCEEDED(xaml_unbox_string( value, &s )) && s)
                            {
                                const WCHAR *raw = WindowsGetStringRawBuffer( s, NULL );
                                HSTRING ucls = NULL, full_s = NULL;
                                IUriRuntimeClassFactory *uf = NULL;
                                if (raw && !wcsstr( raw, L"://" ))
                                {
                                    WCHAR buf[512];
                                    while (*raw == '/' || *raw == '\\') raw++;
                                    swprintf( buf, ARRAY_SIZE( buf ), L"ms-appx:///%ls", raw );
                                    WindowsCreateString( buf, wcslen( buf ), &full_s );
                                }
                                WindowsCreateString( L"Windows.Foundation.Uri", 22, &ucls );
                                if (ucls && SUCCEEDED(RoGetActivationFactory( ucls, &IID_IUriRuntimeClassFactory, (void **)&uf )) && uf)
                                {
                                    IUriRuntimeClass *uri = NULL;
                                    if (SUCCEEDED(IUriRuntimeClassFactory_CreateUri( uf, full_s ? full_s : s, &uri )) && uri)
                                        converted = (IInspectable *)uri;
                                    IUriRuntimeClassFactory_Release( uf );
                                }
                                if (ucls) WindowsDeleteString( ucls );
                                if (full_s) WindowsDeleteString( full_s );
                                WindowsDeleteString( s );
                            }
                            else if (!wcscmp( mn, L"Windows.Foundation.Point" ) &&
                                     SUCCEEDED(xaml_unbox_string( value, &s )) && s)
                            {
                                const WCHAR *raw = WindowsGetStringRawBuffer( s, NULL );
                                float px = 0.0f, py = 0.0f;
                                if (raw && (swscanf( raw, L"%f,%f", &px, &py ) == 2 || swscanf( raw, L"%f %f", &px, &py ) == 2))
                                {
                                    Point pt = { px, py };
                                    xaml_box_point( pt, &converted );
                                }
                                WindowsDeleteString( s );
                            }
                            else if (!wcscmp( mn, L"Windows.Foundation.Size" ) &&
                                     SUCCEEDED(xaml_unbox_string( value, &s )) && s)
                            {
                                const WCHAR *raw = WindowsGetStringRawBuffer( s, NULL );
                                float sw = 0.0f, sh = 0.0f;
                                if (raw && (swscanf( raw, L"%f,%f", &sw, &sh ) == 2 || swscanf( raw, L"%f %f", &sw, &sh ) == 2))
                                {
                                    Size sz = { sw, sh };
                                    xaml_box_size( sz, &converted );
                                }
                                WindowsDeleteString( s );
                            }
                            else if ((!wcscmp( mn, L"Windows.UI.Xaml.Media.Brush" ) ||
                                      !wcscmp( mn, L"Windows.UI.Xaml.Media.SolidColorBrush" )) &&
                                     SUCCEEDED(xaml_unbox_color( value, &c )))
                            {
                                ISolidColorBrush *scb = NULL;
                                if (SUCCEEDED(xaml_media_create_solid_color_brush( c, &scb )) && scb)
                                    converted = (IInspectable *)scb;
                            }
                            else if (!wcscmp( mn, L"Windows.UI.Color" ) &&
                                     SUCCEEDED(xaml_unbox_color( value, &c )))
                            {
                                xaml_box_color( c, &converted );
                            }
                            else if (!wcscmp( mn, L"String" ) || !wcscmp( mn, L"System.String" ) ||
                                     !wcscmp( mn, L"Object" ) || !wcscmp( mn, L"System.Object" ))
                            {
                                /* String/Object accept boxed strings directly; do not invoke CreateFromString */
                            }
                            else if (SUCCEEDED(xaml_unbox_string( value, &s )) && s)
                            {
                                static WCHAR cfs_notimpl_cache[64][96];
                                static UINT32 cfs_notimpl_count = 0;
                                BOOL skip_cfs = FALSE;
                                UINT32 ci;
                                for (ci = 0; ci < cfs_notimpl_count; ci++)
                                {
                                    if (!wcscmp( cfs_notimpl_cache[ci], mn )) { skip_cfs = TRUE; break; }
                                }
                                if (!skip_cfs)
                                {
                                    IInspectable *cfs = NULL;
                                    HRESULT chr = IXamlType_CreateFromString( mtype, s, &cfs );
                                    if (SUCCEEDED(chr) && cfs)
                                        converted = cfs;
                                    else if (chr == E_NOTIMPL && cfs_notimpl_count < ARRAY_SIZE( cfs_notimpl_cache ))
                                        lstrcpynW( cfs_notimpl_cache[cfs_notimpl_count++], mn, ARRAY_SIZE( cfs_notimpl_cache[0] ) );
                                }
                                /* If member type is Nullable`1<T> / IReference`1<T> and CreateFromString didn't handle it,
                                 * try resolving the inner enum/value type T via IXamlMetadataProvider. */
                                if (!converted && (wcsstr( mn, L"Nullable`1<" ) || wcsstr( mn, L"IReference`1<" )))
                                {
                                    const WCHAR *lt = wcschr( mn, '<' );
                                    const WCHAR *gt = lt ? wcsrchr( lt, '>' ) : NULL;
                                    if (lt && gt && gt > lt + 1)
                                    {
                                        WCHAR inner_name[128];
                                        size_t ilen = (size_t)(gt - (lt + 1));
                                        if (ilen < ARRAY_SIZE( inner_name ))
                                        {
                                            IXamlType *it = NULL;
                                            memcpy( inner_name, lt + 1, ilen * sizeof(WCHAR) );
                                            inner_name[ilen] = 0;
                                            if ((it = xbf_meta_get_type_cached( prov, inner_name )))
                                            {
                                                IInspectable *cfs = NULL;
                                                if (SUCCEEDED(IXamlType_CreateFromString( it, s, &cfs )) && cfs)
                                                    converted = cfs;
                                                IXamlType_Release( it );
                                            }
                                        }
                                    }
                                }
                                WindowsDeleteString( s );
                            }
                        }
                        if (mname) WindowsDeleteString( mname );
                    }

                    if (converted) send_val = converted;
                    hr = IXamlMember_SetValue( xm, target, send_val );

                    /* Retry enum / integer values via IXamlType::CreateFromString if SetValue rejected raw int32 */
                    if (hr == E_NOINTERFACE && mtype && !converted && value)
                    {
                        INT32 iv = 0;
                        if (SUCCEEDED(xaml_unbox_int32( value, &iv )))
                        {
                            WCHAR num[32];
                            HSTRING hnum = NULL;
                            IInspectable *cfs = NULL;
                            swprintf( num, ARRAY_SIZE( num ), L"%d", iv );
                            if (SUCCEEDED(WindowsCreateString( num, wcslen( num ), &hnum )) && hnum)
                            {
                                if (SUCCEEDED(IXamlType_CreateFromString( mtype, hnum, &cfs )) && cfs)
                                {
                                    hr = IXamlMember_SetValue( xm, target, cfs );
                                    IInspectable_Release( cfs );
                                }
                                WindowsDeleteString( hnum );
                            }
                        }
                    }

                    if (FAILED(hr))
                    {
                        HSTRING tcls = NULL, mcls = NULL;
                        IInspectable_GetRuntimeClassName( target, &tcls );
                        if (mtype) IXamlType_get_FullName( mtype, &mcls );
                        TRACE( "xbf_try_metadata_set(%s.%s) FAILED hr=%#lx target=%p(%s) mtype=%s val=%p\n",
                               debugstr_w( owner_type ), debugstr_w( prop_name ), hr, target,
                               debugstr_hstring( tcls ), debugstr_hstring( mcls ), send_val );
                        if (tcls) WindowsDeleteString( tcls );
                        if (mcls) WindowsDeleteString( mcls );
                    }
                    if (converted) IInspectable_Release( converted );
                    if (mtype) IXamlType_Release( mtype );
                    if (out_hr) *out_hr = hr;
                    handled = TRUE;
                    IXamlMember_Release( xm );
                }
                WindowsDeleteString( h_prop );
            }
            IXamlType_Release( xt );
        }
    (void)h_owner;
    if (rel) IXamlMetadataProvider_Release( prov );
    return handled;
}

static BOOL xbf_try_metadata_get( const WCHAR *owner_type, const WCHAR *prop_name,
                                  IInspectable *target, IInspectable **out_val,
                                  IXamlType **out_member_type, HRESULT *out_hr )
{
    BOOL rel = FALSE, handled = FALSE;
    IXamlMetadataProvider *prov;
    HSTRING h_prop = NULL;
    IXamlType *xt = NULL;
    IXamlMember *xm = NULL;

    if (out_member_type) *out_member_type = NULL;
    if (!owner_type || !owner_type[0] || !prop_name || !prop_name[0] || !target || !out_val) return FALSE;
    if (!wcsncmp( owner_type, L"Windows.UI.Xaml.", 16 )) return FALSE;
    prov = get_active_metadata_provider( &rel );
    if (!prov) return FALSE;

    if ((xt = xbf_meta_get_type_cached( prov, owner_type )))
    {
        if (SUCCEEDED(WindowsCreateString( prop_name, wcslen( prop_name ), &h_prop )))
        {
            if (SUCCEEDED(IXamlType_GetMember( xt, h_prop, &xm )) && xm)
            {
                HRESULT hr = IXamlMember_GetValue( xm, target, out_val );
                if (out_member_type && SUCCEEDED(hr))
                    IXamlMember_get_Type( xm, out_member_type );
                if (out_hr) *out_hr = hr;
                handled = TRUE;
                IXamlMember_Release( xm );
            }
            WindowsDeleteString( h_prop );
        }
        IXamlType_Release( xt );
    }
    if (rel) IXamlMetadataProvider_Release( prov );
    return handled;
}

HRESULT xaml_xbf_try_metadata_set( const WCHAR *owner_type, const WCHAR *prop_name,
                                   IInspectable *target, IInspectable *value )
{
    HRESULT hr = E_NOTIMPL;
    HSTRING rcn = NULL;
    const WCHAR *owner = owner_type;
    struct xaml_object *xo;

    if (!target || !prop_name || !prop_name[0]) return E_INVALIDARG;
    if ((!owner || !owner[0]) && SUCCEEDED(IInspectable_GetRuntimeClassName( target, &rcn )) && rcn)
        owner = WindowsGetStringRawBuffer( rcn, NULL );
    xo = xaml_object_from_inspectable( target );
    if (xo && xo->xaml_type_name && (!owner || !owner[0] || !wcsncmp( owner, L"Windows.UI.Xaml.", 16 )))
        owner = xo->xaml_type_name;
    if (owner && owner[0] && xbf_try_metadata_set( owner, prop_name, target, value, &hr ))
    {
        if (rcn) WindowsDeleteString( rcn );
        return hr;
    }
    if (rcn) WindowsDeleteString( rcn );
    return E_NOTIMPL;
}

HRESULT xaml_xbf_try_metadata_get( const WCHAR *owner_type, const WCHAR *prop_name,
                                   IInspectable *target, IInspectable **out_val )
{
    HRESULT hr = E_NOTIMPL;
    HSTRING rcn = NULL;
    const WCHAR *owner = owner_type;
    struct xaml_object *xo;

    if (!target || !prop_name || !prop_name[0] || !out_val) return E_INVALIDARG;
    *out_val = NULL;
    if ((!owner || !owner[0]) && SUCCEEDED(IInspectable_GetRuntimeClassName( target, &rcn )) && rcn)
        owner = WindowsGetStringRawBuffer( rcn, NULL );
    xo = xaml_object_from_inspectable( target );
    if (xo && xo->xaml_type_name && (!owner || !owner[0] || !wcsncmp( owner, L"Windows.UI.Xaml.", 16 )))
        owner = xo->xaml_type_name;
    if (owner && owner[0] && xbf_try_metadata_get( owner, prop_name, target, out_val, NULL, &hr ))
    {
        if (rcn) WindowsDeleteString( rcn );
        return hr;
    }
    if (rcn) WindowsDeleteString( rcn );
    return E_NOTIMPL;
}

static HRESULT xbf_set_resolved_property( IInspectable *target, const struct xbf_resolved_prop *pinfo,
                                          IInspectable *value )
{
    struct xaml_dp *dp;
    HRESULT hr = S_OK;

    if (!target || !pinfo || !pinfo->name[0]) return E_INVALIDARG;

    if (pinfo->is_attached)
    {
        if (pinfo->is_local && pinfo->owner[0] &&
            xbf_try_metadata_set( pinfo->owner, pinfo->name, target, value, &hr ))
            return hr;

        dp = xbf_find_dp_exact_owner( pinfo->owner, pinfo->name );
        if (dp)
        {
            IDependencyObject *dep = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IDependencyObject, (void **)&dep )))
            {
                hr = IDependencyObject_SetValue( dep, &dp->IDependencyProperty_iface, value );
                IDependencyObject_Release( dep );
                return hr;
            }
        }

        if (!pinfo->is_local && pinfo->owner[0] &&
            xbf_try_metadata_set( pinfo->owner, pinfo->name, target, value, &hr ))
            return hr;

        if (pinfo->owner[0] && !wcsncmp( pinfo->owner, L"Windows.UI.Xaml.", 16 ))
        {
            hr = xaml_ctrl_set_attached_obj( target, pinfo->owner, pinfo->name, value );
            if (SUCCEEDED(hr)) return hr;
        }

        hr = xaml_set_property_generic( target, pinfo->name, value );
        if (hr != E_NOTIMPL) return hr;

        TRACE( "Attached property %s.%s not handled on %p\n",
               debugstr_w( pinfo->owner ), debugstr_w( pinfo->name ), target );
        return S_OK;
    }

    if ((pinfo->is_local || (pinfo->owner[0] && wcsncmp( pinfo->owner, L"Windows.UI.Xaml.", 16 ))) &&
        pinfo->owner[0] &&
        xbf_try_metadata_set( pinfo->owner, pinfo->name, target, value, &hr ))
    {
        if (SUCCEEDED(hr))
        {
            struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( target );
            if (fe) xaml_fe_mark_prop_set( fe, xaml_prop_bit_from_name( pinfo->name ) );
        }
        return hr;
    }

    hr = xaml_set_property_generic( target, pinfo->name, value );
    if (SUCCEEDED(hr))
    {
        struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( target );
        if (fe) xaml_fe_mark_prop_set( fe, xaml_prop_bit_from_name( pinfo->name ) );
    }
    return hr;
}

static HRESULT xbf_set_resolved_property_string( IInspectable *target, const struct xbf_resolved_prop *pinfo,
                                                 const WCHAR *str_val )
{
    IInspectable *boxed = NULL;
    HRESULT hr;
    if (!target || !pinfo || !pinfo->name[0]) return E_INVALIDARG;
    hr = xaml_box_string( str_val ? str_val : L"", &boxed );
    if (FAILED(hr)) return hr;
    hr = xbf_set_resolved_property( target, pinfo, boxed );
    IInspectable_Release( boxed );
    return hr;
}

static HRESULT xbf_get_resolved_property( IInspectable *target, const struct xbf_resolved_prop *pinfo,
                                          IInspectable **out, IXamlType **out_member_type )
{
    HRESULT hr = E_NOTIMPL;

    if (out_member_type) *out_member_type = NULL;
    if (!target || !pinfo || !pinfo->name[0] || !out) return E_INVALIDARG;
    *out = NULL;

    if (pinfo->is_attached)
    {
        struct xaml_dp *dp;
        if (!wcscmp( pinfo->name, L"VisualStateGroups" ) &&
            !wcscmp( pinfo->owner, L"Windows.UI.Xaml.VisualStateManager" ))
        {
            IVector_VisualStateGroup *existing = NULL;
            IFrameworkElement *fe = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IVector_VisualStateGroup, (void **)&existing )) && existing)
            {
                *out = (IInspectable *)existing;
                return S_OK;
            }
            if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IFrameworkElement, (void **)&fe )))
            {
                IVisualStateManagerStatics *st = NULL;
                if (SUCCEEDED(IActivationFactory_QueryInterface( visual_state_manager_factory, &IID_IVisualStateManagerStatics, (void **)&st )))
                {
                    IVector_VisualStateGroup *vec = NULL;
                    hr = IVisualStateManagerStatics_GetVisualStateGroups( st, fe, &vec );
                    *out = (IInspectable *)vec;
                    IVisualStateManagerStatics_Release( st );
                }
                IFrameworkElement_Release( fe );
                if (SUCCEEDED(hr) && *out) return hr;
            }
        }
        if ((pinfo->is_local || (pinfo->owner[0] && wcsncmp( pinfo->owner, L"Windows.UI.Xaml.", 16 ))) &&
            pinfo->owner[0] &&
            xbf_try_metadata_get( pinfo->owner, pinfo->name, target, out, out_member_type, &hr ))
            return hr;
        dp = xbf_find_dp_exact_owner( pinfo->owner, pinfo->name );
        if (dp)
        {
            IDependencyObject *dep = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( target, &IID_IDependencyObject, (void **)&dep )))
            {
                hr = IDependencyObject_GetValue( dep, &dp->IDependencyProperty_iface, out );
                IDependencyObject_Release( dep );
                if (SUCCEEDED(hr) && *out) return hr;
            }
        }
        if (pinfo->owner[0] && xbf_try_metadata_get( pinfo->owner, pinfo->name, target, out, out_member_type, &hr ))
            return hr;
        return dp ? hr : E_NOTIMPL;
    }

    hr = xaml_get_property_generic( target, pinfo->name, out );
    if (SUCCEEDED(hr) && *out) return hr;
    if (pinfo->owner[0] && xbf_try_metadata_get( pinfo->owner, pinfo->name, target, out, out_member_type, &hr ))
        return hr;
    return hr;
}

static BOOL xbf_read_persisted_value( const struct xbf_file *xf, struct xbf_reader *r, IInspectable **out )
{
    BYTE tag;
    if (out) *out = NULL;
    if (!xbf_read_u8( r, &tag )) return FALSE;

    switch (tag)
    {
    case 0x01: /* BoolFalse */
        if (out) xaml_box_boolean( FALSE, out );
        return TRUE;
    case 0x02: /* BoolTrue */
        if (out) xaml_box_boolean( TRUE, out );
        return TRUE;
    case 0x03: /* Float */
    {
        FLOAT f;
        if (!xbf_read_f32( r, &f )) return FALSE;
        if (out) xaml_box_double( (DOUBLE)f, out );
        return TRUE;
    }
    case 0x04: /* Int32 */
    {
        INT32 v;
        if (!xbf_read_i32( r, &v )) return FALSE;
        if (out) xaml_box_int32( v, out );
        return TRUE;
    }
    case 0x05: /* SharedString */
    {
        UINT16 sid;
        if (!xbf_read_u16( r, &sid )) return FALSE;
        if (out) xaml_box_string( xbf_get_string( xf, sid ), out );
        return TRUE;
    }
    case 0x06: /* Thickness (4 x float32) */
    {
        FLOAT v[4];
        Thickness t;
        if (!xbf_read_bytes( r, v, sizeof(v) )) return FALSE;
        t.Left = v[0]; t.Top = v[1]; t.Right = v[2]; t.Bottom = v[3];
        if (out) xaml_box_thickness( t, out );
        return TRUE;
    }
    case 0x07: /* GridLength (u32 unit, f32 val) */
    {
        UINT32 unit;
        FLOAT val;
        GridLength gl;
        if (!xbf_read_u32( r, &unit ) || !xbf_read_f32( r, &val )) return FALSE;
        gl.GridUnitType = (GridUnitType)unit;
        gl.Value = (DOUBLE)val;
        if (out) xaml_box_grid_length( gl, out );
        return TRUE;
    }
    case 0x08: /* Color (BGRA) */
    {
        BYTE bgra[4];
        Color c;
        if (!xbf_read_bytes( r, bgra, 4 )) return FALSE;
        c.B = bgra[0]; c.G = bgra[1]; c.R = bgra[2]; c.A = bgra[3];
        if (out) xaml_box_color( c, out );
        return TRUE;
    }
    case 0x09: /* InlineString (u32 len, u16[len]) */
    {
        UINT32 len;
        WCHAR *tmp;
        if (!xbf_read_u32( r, &len )) return FALSE;
        if (len > (r->size - r->pos) / 2) return FALSE;
        tmp = malloc( (len + 1) * sizeof(WCHAR) );
        if (!tmp) return FALSE;
        if (!xbf_read_bytes( r, tmp, len * 2 )) { free( tmp ); return FALSE; }
        tmp[len] = 0;
        if (out) xaml_box_string( tmp, out );
        free( tmp );
        return TRUE;
    }
    case 0x0B: /* Enum (u16 raw StableXbfTypeIndex without bit 15, u32 val) */
    {
        UINT16 eid;
        UINT32 eval;
        const WCHAR *ename;
        if (!xbf_read_u16( r, &eid ) || !xbf_read_u32( r, &eval )) return FALSE;
        ename = xbf_lookup_stable_type( eid );
        TRACE( "XBF Enum value: type=0x%04x (%s) val=%u\n", eid, debugstr_w( ename ? ename : L"<unknown>" ), eval );
        if (out) xaml_box_int32( (INT32)eval, out );
        return TRUE;
    }
    default:
        WARN( "Unknown PersistedXamlValue tag 0x%02x at offset 0x%x\n", tag, r->pos - 1 );
        return FALSE;
    }
}

static BOOL xbf_parse_metadata( const BYTE *data, UINT32 size, struct xbf_file *xf )
{
    struct xbf_reader r = { data, size, 0 };
    BYTE magic[4];
    UINT32 meta_size, node_size, i;
    UINT64 str_off, asm_off, tns_off, type_off, prop_off, xns_off;
    UINT32 meta_base = 12, node_base;

    memset( xf, 0, sizeof(*xf) );
    xf->data = data;
    xf->size = size;

    if (!xbf_read_bytes( &r, magic, 4 ) || memcmp( magic, "XBF\0", 4 ) != 0)
        return FALSE;
    if (!xbf_read_u32( &r, &meta_size ) || !xbf_read_u32( &r, &node_size ))
        return FALSE;
    if (meta_size < 0x78 || meta_base + meta_size > size)
        return FALSE;
    node_base = meta_base + meta_size;
    if (node_base + node_size > size)
        return FALSE;

    if (!xbf_read_u32( &r, &xf->major_ver ) || !xbf_read_u32( &r, &xf->minor_ver )) return FALSE;
    if (xf->major_ver != 2) return FALSE;
    if (!xbf_read_u64( &r, &str_off ) || !xbf_read_u64( &r, &asm_off ) ||
        !xbf_read_u64( &r, &tns_off ) || !xbf_read_u64( &r, &type_off ) ||
        !xbf_read_u64( &r, &prop_off ) || !xbf_read_u64( &r, &xns_off ))
        return FALSE;

    /* 1. String Table */
    r.pos = meta_base + (UINT32)str_off;
    if (!xbf_read_u32( &r, &xf->string_count )) return FALSE;
    if (xf->string_count > 1000000) return FALSE;
    xf->strings = calloc( xf->string_count ? xf->string_count : 1, sizeof(*xf->strings) );
    if (!xf->strings) return FALSE;
    for (i = 0; i < xf->string_count; i++)
    {
        UINT32 clen;
        WCHAR *s;
        if (!xbf_read_u32( &r, &clen )) return FALSE;
        if (clen > (size - r.pos) / 2) return FALSE;
        s = malloc( (clen + 1) * sizeof(WCHAR) );
        if (!s) return FALSE;
        if (!xbf_read_bytes( &r, s, clen * 2 )) { free( s ); return FALSE; }
        s[clen] = 0;
        if (xf->minor_ver >= 1)
        {
            UINT16 nul;
            if (!xbf_read_u16( &r, &nul )) { free( s ); return FALSE; }
        }
        xf->strings[i] = s;
    }

    /* 4. Type Table */
    r.pos = meta_base + (UINT32)type_off;
    if (!xbf_read_u32( &r, &xf->type_count )) return FALSE;
    if (xf->type_count > 1000000) return FALSE;
    xf->types = calloc( xf->type_count ? xf->type_count : 1, sizeof(*xf->types) );
    if (!xf->types) return FALSE;
    for (i = 0; i < xf->type_count; i++)
    {
        if (!xbf_read_u32( &r, &xf->types[i].flags ) ||
            !xbf_read_u32( &r, &xf->types[i].ns_id ) ||
            !xbf_read_u32( &r, &xf->types[i].str_id ))
            return FALSE;
    }

    /* 5. Property Table */
    r.pos = meta_base + (UINT32)prop_off;
    if (!xbf_read_u32( &r, &xf->prop_count )) return FALSE;
    if (xf->prop_count > 1000000) return FALSE;
    xf->props = calloc( xf->prop_count ? xf->prop_count : 1, sizeof(*xf->props) );
    if (!xf->props) return FALSE;
    for (i = 0; i < xf->prop_count; i++)
    {
        if (!xbf_read_u32( &r, &xf->props[i].flags ) ||
            !xbf_read_u32( &r, &xf->props[i].type_id ) ||
            !xbf_read_u32( &r, &xf->props[i].str_id ))
            return FALSE;
    }

    /* 6. XmlNamespace Table */
    r.pos = meta_base + (UINT32)xns_off;
    if (!xbf_read_u32( &r, &xf->xml_ns_count )) return FALSE;
    if (xf->xml_ns_count > 1000000) return FALSE;
    xf->xml_ns_str_ids = calloc( xf->xml_ns_count ? xf->xml_ns_count : 1, sizeof(*xf->xml_ns_str_ids) );
    if (!xf->xml_ns_str_ids) return FALSE;
    for (i = 0; i < xf->xml_ns_count; i++)
    {
        if (!xbf_read_u32( &r, &xf->xml_ns_str_ids[i] )) return FALSE;
    }

    /* Node Section stream table */
    r.pos = node_base;
    if (!xbf_read_u32( &r, &xf->stream_count )) return FALSE;
    if (xf->stream_count > 100000) return FALSE;
    xf->streams = calloc( xf->stream_count ? xf->stream_count : 1, sizeof(*xf->streams) );
    if (!xf->streams) return FALSE;
    for (i = 0; i < xf->stream_count; i++)
    {
        if (!xbf_read_u32( &r, &xf->streams[i].node_offset ) ||
            !xbf_read_u32( &r, &xf->streams[i].line_offset ))
            return FALSE;
    }
    xf->stream_data_base = r.pos;
    TRACE( "XBF v%u.%u parsed: strings=%u types=%u props=%u xns=%u streams=%u\n",
           xf->major_ver, xf->minor_ver, xf->string_count, xf->type_count, xf->prop_count, xf->xml_ns_count, xf->stream_count );
    return TRUE;
}

#define XBF_MAX_STACK 64

struct xbf_frame
{
    IInspectable *obj;
    IInspectable *val;
    IXamlType *xaml_type;
    UINT16 type_id;
};

static void xbf_frame_clear( struct xbf_frame *f )
{
    if (f->obj) { IInspectable_Release( f->obj ); f->obj = NULL; }
    if (f->val) { IInspectable_Release( f->val ); f->val = NULL; }
    if (f->xaml_type) { IXamlType_Release( f->xaml_type ); f->xaml_type = NULL; }
    f->type_id = 0;
}

static IXamlType *xbf_frame_resolve_xaml_type( const struct xbf_file *xf, struct xbf_frame *f )
{
    if (f->xaml_type)
    {
        IXamlType_AddRef( f->xaml_type );
        return f->xaml_type;
    }
    if (f->type_id)
    {
        WCHAR tname[256];
        BOOL rel = FALSE;
        IXamlMetadataProvider *prov;
        xbf_resolve_type_name( xf, f->type_id, tname, ARRAY_SIZE( tname ) );
        if (tname[0] && (prov = get_active_metadata_provider( &rel )))
        {
            HSTRING ht = NULL;
            IXamlType *xt = NULL;
            if (SUCCEEDED(WindowsCreateString( tname, wcslen( tname ), &ht )) && ht)
            {
                if (SUCCEEDED(IXamlMetadataProvider_GetXamlTypeByFullName( prov, ht, &xt )) && xt)
                {
                    f->xaml_type = xt;
                    IXamlType_AddRef( f->xaml_type );
                }
                WindowsDeleteString( ht );
            }
            if (rel) IXamlMetadataProvider_Release( prov );
            if (xt) return xt;
        }
    }
    return NULL;
}

static void xbf_apply_uid_resources( IInspectable *target, const WCHAR *uid )
{
    static const WCHAR *const uid_props[] = {
        L"Text", L"Content", L"PlaceholderText", L"Header", L"Label", L"Title", L"AccessKey"
    };
    IResourceManagerStatics *rm_st = NULL;
    IResourceManager *rm = NULL;
    IResourceMap *rmap = NULL;
    HSTRING hcls = NULL;
    UINT32 i;

    if (!target || !uid || !*uid) return;
    if (FAILED(WindowsCreateString( L"Windows.ApplicationModel.Resources.Core.ResourceManager", 55, &hcls )))
        return;
    if (SUCCEEDED(RoGetActivationFactory( hcls, &IID_IResourceManagerStatics, (void **)&rm_st )) && rm_st)
    {
        if (SUCCEEDED(IResourceManagerStatics_get_Current( rm_st, &rm )) && rm)
        {
            IResourceManager_get_MainResourceMap( rm, &rmap );
            IResourceManager_Release( rm );
        }
        IResourceManagerStatics_Release( rm_st );
    }
    WindowsDeleteString( hcls );
    if (!rmap) return;

    for (i = 0; i < ARRAY_SIZE( uid_props ); i++)
    {
        WCHAR key[256];
        HSTRING hkey = NULL;
        IResourceCandidate *cand = NULL;
        swprintf( key, ARRAY_SIZE( key ), L"Resources/%ls/%ls", uid, uid_props[i] );
        if (SUCCEEDED(WindowsCreateString( key, wcslen( key ), &hkey )) && hkey)
        {
            if (SUCCEEDED(IResourceMap_GetValue( rmap, hkey, &cand )) && cand)
            {
                HSTRING hval = NULL;
                if (SUCCEEDED(IResourceCandidate_get_ValueAsString( cand, &hval )) && hval)
                {
                    const WCHAR *val_str = WindowsGetStringRawBuffer( hval, NULL );
                    if (val_str && *val_str)
                    {
                        TRACE( "XBF x:Uid=%s.%s -> %s\n", debugstr_w( uid ), debugstr_w( uid_props[i] ), debugstr_w( val_str ) );
                        xaml_set_property_string( target, uid_props[i], val_str );
                    }
                    WindowsDeleteString( hval );
                }
                IResourceCandidate_Release( cand );
            }
            WindowsDeleteString( hkey );
        }
    }
    IResourceMap_Release( rmap );
}

struct xbf_shared_blob
{
    LONG ref;
    BYTE *raw_copy;
    struct xbf_file xf;
};

struct xbf_rd_deferred_entry
{
    UINT16 key_sid;
    UINT32 boff;
    BOOL is_implicit;
};

struct xbf_scope_chain;

struct xbf_rd_pending_ctx
{
    struct xbf_shared_blob *blob;
    UINT32 sub_stream;
    UINT32 s_base;
    UINT32 s_end;
    IInspectable *dict_obj;
    IResourceDictionary *rd;
    IComponentConnector *connector;
    IComponentConnector *binding_connector;
    IInspectable *templated_parent;
    const struct xbf_scope_chain *scope;
    struct xbf_rd_deferred_entry *entries;
    BYTE *state; /* 0=pending, 1=in_progress, 2=done */
    UINT32 entry_count;
    const WCHAR *theme_name;
};

struct xbf_scope_chain
{
    const struct xbf_frame *stack;
    const int *sp;
    const struct xbf_scope_chain *parent;
    struct xbf_rd_pending_ctx *pending;
    IResourceDictionary *template_rd;
    IInspectable *templated_parent;
};

static const struct xbf_scope_chain *s_current_xbf_scope = NULL;

static void xbf_rd_materialize_entry( struct xbf_rd_pending_ctx *pctx, UINT32 idx );

static IResourceDictionary *xbf_find_scope_rd( const struct xbf_scope_chain *scope )
{
    for (; scope; scope = scope->parent)
    {
        if (scope->stack && scope->sp)
        {
            int k;
            for (k = *scope->sp; k >= 0; k--)
            {
                IResourceDictionary *rd = NULL;
                if (!scope->stack[k].obj) continue;
                if (SUCCEEDED(IInspectable_QueryInterface( scope->stack[k].obj, &IID_IResourceDictionary, (void **)&rd )) && rd)
                    return rd;
            }
        }
        if (scope->template_rd)
        {
            IResourceDictionary_AddRef( scope->template_rd );
            return scope->template_rd;
        }
    }
    return NULL;
}

static BOOL xbf_rd_try_materialize_pending( struct xbf_rd_pending_ctx *pending, const WCHAR *key_name,
                                            const WCHAR *active_theme, IInspectable **out )
{
    const struct xbf_file *pxf;
    UINT32 j;

    if (!pending || !pending->rd || !pending->blob || !key_name) return FALSE;
    pxf = &pending->blob->xf;
    for (j = 0; j < pending->entry_count; j++)
    {
        const WCHAR *ename;
        if (pending->state[j] != 0) continue;
        ename = xbf_get_string( pxf, pending->entries[j].key_sid );
        if (ename && !wcscmp( ename, key_name ))
        {
            xbf_rd_materialize_entry( pending, j );
            if (SUCCEEDED(xaml_resource_dictionary_lookup_by_name_themed( pending->rd, key_name, active_theme, FALSE, out )) && *out)
                return TRUE;
            break;
        }
    }
    return FALSE;
}

static HRESULT xbf_lookup_resource( const struct xbf_scope_chain *scope, const WCHAR *key_name, IInspectable **out )
{
    struct xaml_uielement *u = NULL, *tp_u = NULL;
    const struct xbf_scope_chain *s;
    const WCHAR *active_theme = NULL;
    HRESULT hr;

    if (!key_name || !out) return E_INVALIDARG;
    *out = NULL;

    /* Determine effective theme context (active ThemeDictionary or element RequestedTheme) */
    for (s = scope; s && !active_theme; s = s->parent)
    {
        if (s->pending && s->pending->theme_name)
        {
            active_theme = s->pending->theme_name;
            break;
        }
        if (s->stack && s->sp)
        {
            int k;
            for (k = *s->sp; k >= 0; k--)
            {
                struct xaml_frameworkelement *fe = s->stack[k].obj ? xaml_frameworkelement_from_inspectable( s->stack[k].obj ) : NULL;
                if (fe && fe->requested_theme != ElementTheme_Default)
                {
                    active_theme = (fe->requested_theme == ElementTheme_Dark) ? L"Dark" : L"Light";
                    break;
                }
            }
        }
    }

    for (; scope; scope = scope->parent)
    {
        int k;
        int top = (scope->stack && scope->sp) ? *scope->sp : -1;
        BOOL pending_checked = FALSE;
        BOOL skip_next_rd_themes = FALSE;

        for (k = top; k >= 0; k--)
        {
            IResourceDictionary *rd = NULL;
            struct xaml_frameworkelement *fe;
            if (!scope->stack[k].obj) continue;
            if (SUCCEEDED(IInspectable_QueryInterface( scope->stack[k].obj, &IID_IResourceDictionary, (void **)&rd )) && rd)
            {
                if (xaml_resource_dictionary_is_theme_container( rd ))
                {
                    /* Crossing out of a ThemeDictionaries container into its outer ResourceDictionary:
                     * never resolve against sibling theme entries (e.g. "Default" leaking into "Light"). */
                    skip_next_rd_themes = TRUE;
                    IResourceDictionary_Release( rd );
                    continue;
                }
                hr = xaml_resource_dictionary_lookup_by_name_themed( rd, key_name, active_theme, skip_next_rd_themes, out );
                skip_next_rd_themes = FALSE;
                if (SUCCEEDED(hr) && *out)
                {
                    IResourceDictionary_Release( rd );
                    return S_OK;
                }
                /* Check deferred forward references in THIS dictionary BEFORE walking to outer scopes! */
                if (scope->pending && scope->pending->dict_obj == scope->stack[k].obj)
                {
                    pending_checked = TRUE;
                    if (xbf_rd_try_materialize_pending( scope->pending, key_name, active_theme, out ))
                    {
                        IResourceDictionary_Release( rd );
                        return S_OK;
                    }
                }
                IResourceDictionary_Release( rd );
            }
            fe = xaml_frameworkelement_from_inspectable( scope->stack[k].obj );
            if (fe && fe->resources)
            {
                if (SUCCEEDED(xaml_resource_dictionary_lookup_by_name_themed( fe->resources, key_name, active_theme, FALSE, out )) && *out)
                    return S_OK;
            }
            if (!u) u = xaml_uielement_from_inspectable( scope->stack[k].obj );
        }
        /* Fallback pending check if dict_obj was not directly on scope->stack */
        if (!pending_checked && scope->pending &&
            xbf_rd_try_materialize_pending( scope->pending, key_name, active_theme, out ))
            return S_OK;

        if (scope->template_rd)
        {
            if (SUCCEEDED(xaml_resource_dictionary_lookup_by_name_themed( scope->template_rd, key_name, active_theme, FALSE, out )) && *out)
                return S_OK;
        }
        if (!tp_u && scope->templated_parent)
            tp_u = xaml_uielement_from_inspectable( scope->templated_parent );
    }
    hr = xaml_lookup_resource_in_tree_themed( u, key_name, active_theme, out );
    if (SUCCEEDED(hr) && *out) return S_OK;
    if (tp_u && tp_u != u)
    {
        hr = xaml_lookup_resource_in_tree_themed( tp_u, key_name, active_theme, out );
        if (SUCCEEDED(hr) && *out) return S_OK;
    }
    return hr;
}

void xbf_shared_blob_addref( struct xbf_shared_blob *blob )
{
    if (blob) InterlockedIncrement( &blob->ref );
}

void xbf_shared_blob_release( struct xbf_shared_blob *blob )
{
    if (!blob) return;
    if (!InterlockedDecrement( &blob->ref ))
    {
        xbf_file_free( &blob->xf );
        free( blob->raw_copy );
        free( blob );
    }
}

enum xbf_stop_mode
{
    XBF_STOP_NONE = 0,
    XBF_STOP_SETTER_VALUE = 1,
    XBF_STOP_DICT_ENTRY = 2,
};

static int __cdecl xbf_rd_entry_cmp( const void *a, const void *b )
{
    const struct xbf_rd_deferred_entry *ea = a, *eb = b;
    if (ea->boff < eb->boff) return -1;
    if (ea->boff > eb->boff) return 1;
    return 0;
}

static BOOL xbf_rd_entries_push( struct xbf_rd_deferred_entry **arr, UINT32 *count, UINT32 *cap,
                                 UINT16 key_sid, UINT32 boff, BOOL is_implicit )
{
    if (*count >= *cap)
    {
        UINT32 nc = *cap ? *cap * 2 : 32;
        struct xbf_rd_deferred_entry *na = realloc( *arr, nc * sizeof(*na) );
        if (!na) return FALSE;
        *arr = na;
        *cap = nc;
    }
    (*arr)[*count].key_sid = key_sid;
    (*arr)[*count].boff = boff;
    (*arr)[*count].is_implicit = is_implicit;
    (*count)++;
    return TRUE;
}

static HRESULT xbf_exec_stream( struct xbf_shared_blob *blob, UINT32 stream_idx, UINT32 start_offset,
                                UINT32 end_offset, IInspectable *root_instance, IInspectable **out_root,
                                BOOL is_substream, IComponentConnector *parent_connector,
                                IComponentConnector *parent_binding_connector,
                                IInspectable *templated_parent, enum xbf_stop_mode stop_mode,
                                const struct xbf_scope_chain *parent_scope );

static void xbf_rd_materialize_entry( struct xbf_rd_pending_ctx *pctx, UINT32 idx )
{
    UINT32 s_start;
    IInspectable *entry_val = NULL;
    const struct xbf_file *xf;

    if (!pctx || idx >= pctx->entry_count || pctx->state[idx] != 0) return;
    pctx->state[idx] = 1; /* in_progress */
    xf = &pctx->blob->xf;
    s_start = pctx->s_base + pctx->entries[idx].boff;
    if (s_start < pctx->s_end)
    {
        xbf_exec_stream( pctx->blob, pctx->sub_stream, s_start, pctx->s_end,
                         pctx->dict_obj, &entry_val, TRUE, pctx->connector, pctx->binding_connector,
                         pctx->templated_parent, XBF_STOP_DICT_ENTRY, pctx->scope );
        if (entry_val)
        {
            if (pctx->rd)
            {
                const WCHAR *kname = xbf_get_string( xf, pctx->entries[idx].key_sid );
                if (kname && *kname)
                    xaml_resource_dictionary_insert_by_name( pctx->rd, kname, entry_val );
                if (pctx->entries[idx].is_implicit)
                {
                    IStyle *st = NULL;
                    if (SUCCEEDED(IInspectable_QueryInterface( entry_val, &IID_IStyle, (void **)&st )) && st)
                    {
                        TypeName tn = { NULL, TypeKind_Primitive };
                        if (SUCCEEDED(IStyle_get_TargetType( st, &tn )) && tn.Name)
                        {
                            const WCHAR *tstr = WindowsGetStringRawBuffer( tn.Name, NULL );
                            if (tstr && *tstr && (!kname || wcscmp( tstr, kname )))
                                xaml_resource_dictionary_insert_by_name( pctx->rd, tstr, entry_val );
                            WindowsDeleteString( tn.Name );
                        }
                        IStyle_Release( st );
                    }
                }
            }
            IInspectable_Release( entry_val );
        }
    }
    pctx->state[idx] = 2; /* done */
}

static HRESULT xbf_exec_stream( struct xbf_shared_blob *blob, UINT32 stream_idx, UINT32 start_offset,
                                UINT32 end_offset, IInspectable *root_instance, IInspectable **out_root,
                                BOOL is_substream, IComponentConnector *parent_connector,
                                IComponentConnector *parent_binding_connector,
                                IInspectable *templated_parent, enum xbf_stop_mode stop_mode,
                                const struct xbf_scope_chain *parent_scope )
{
    const struct xbf_file *xf = &blob->xf;
    struct xbf_reader r;
    struct xbf_frame stack[XBF_MAX_STACK];
    int sp = 0;
    struct xbf_scope_chain cur_scope;
    BOOL root_used = FALSE;
    IComponentConnector *connector = NULL;
    IComponentConnector2 *connector2 = NULL;
    IComponentConnector *binding_connector = NULL;
    IInspectable *result = NULL;
    const struct xbf_scope_chain *prev_global_scope;
    int i;

    cur_scope.stack = stack;
    cur_scope.sp = &sp;
    cur_scope.parent = parent_scope;
    cur_scope.pending = NULL;
    cur_scope.template_rd = NULL;
    cur_scope.templated_parent = templated_parent;

    if (stream_idx >= xf->stream_count) return E_INVALIDARG;
    if (xf->stream_data_base + end_offset > xf->size) end_offset = xf->size - xf->stream_data_base;
    if (start_offset > end_offset) return E_INVALIDARG;

    prev_global_scope = s_current_xbf_scope;
    s_current_xbf_scope = &cur_scope;

    r.base = xf->data + xf->stream_data_base;
    r.size = end_offset;
    r.pos = start_offset;

    memset( stack, 0, sizeof(stack) );
    if (is_substream && root_instance)
    {
        stack[0].obj = root_instance;
        IInspectable_AddRef( root_instance );
        root_used = TRUE;
    }
    if (parent_connector)
    {
        connector = parent_connector;
        IComponentConnector_AddRef( connector );
        IComponentConnector_QueryInterface( connector, &IID_IComponentConnector2, (void **)&connector2 );
    }
    else if (root_instance)
    {
        IInspectable_QueryInterface( root_instance, &IID_IComponentConnector, (void **)&connector );
        IInspectable_QueryInterface( root_instance, &IID_IComponentConnector2, (void **)&connector2 );
    }
    if (parent_binding_connector)
    {
        binding_connector = parent_binding_connector;
        IComponentConnector_AddRef( binding_connector );
    }

    while (r.pos < r.size)
    {
        BYTE op;
        if (!xbf_read_u8( &r, &op )) break;

        switch (op)
        {
        case 0x01: /* PushScope */
            if (sp + 1 < XBF_MAX_STACK)
            {
                IInspectable *cur = stack[sp].obj;
                IXamlType *cur_xt = stack[sp].xaml_type;
                UINT16 cur_tid = stack[sp].type_id;
                sp++;
                xbf_frame_clear( &stack[sp] );
                if (cur) { stack[sp].obj = cur; IInspectable_AddRef( cur ); }
                if (cur_xt) { stack[sp].xaml_type = cur_xt; IXamlType_AddRef( cur_xt ); }
                stack[sp].type_id = cur_tid;
            }
            break;

        case 0x02: /* PopScope */
            if (sp > 0)
            {
                xbf_frame_clear( &stack[sp] );
                sp--;
                if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            }
            else if (stop_mode != XBF_STOP_NONE)
            {
                goto done;
            }
            break;

        case 0x03: /* AddNamespace */
        case 0x12: /* PushScopeAddNamespace */
        {
            UINT16 xns_id;
            UINT32 len;
            if (op == 0x12 && sp + 1 < XBF_MAX_STACK) sp++;
            if (!xbf_read_u16( &r, &xns_id ) || !xbf_read_u32( &r, &len )) goto done;
            if (!xbf_read_bytes( &r, NULL, len * 2 )) goto done;
            break;
        }

        case 0x04: /* PushConstant */
        {
            IInspectable *v = NULL;
            if (!xbf_read_persisted_value( xf, &r, &v )) goto done;
            if (stack[sp].val) IInspectable_Release( stack[sp].val );
            stack[sp].val = v;
            if (stop_mode == XBF_STOP_DICT_ENTRY && sp == 0)
            {
                BYTE next_op = (r.pos < r.size) ? r.base[r.pos] : 0;
                if (next_op != 0x09 && next_op != 0x0A) goto done;
            }
            break;
        }

        case 0x05: /* PushResolvedType */
        {
            UINT16 tid;
            WCHAR tname[256];
            if (!xbf_read_u16( &r, &tid )) goto done;
            xbf_resolve_type_name( xf, tid, tname, ARRAY_SIZE( tname ) );
            if (stack[sp].val) IInspectable_Release( stack[sp].val );
            xaml_box_string( tname, &stack[sp].val );
            break;
        }

        case 0x06: /* PushResolvedProperty */
        {
            UINT16 pid;
            struct xbf_resolved_prop pinfo;
            struct xaml_dp *dp;
            if (!xbf_read_u16( &r, &pid )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            if (stack[sp].val) { IInspectable_Release( stack[sp].val ); stack[sp].val = NULL; }
            dp = xbf_find_dp_exact_owner( pinfo.owner, pinfo.name );
            if (dp)
            {
                stack[sp].val = (IInspectable *)&dp->IDependencyProperty_iface;
                IInspectable_AddRef( stack[sp].val );
            }
            else
            {
                xaml_box_string( pinfo.name, &stack[sp].val );
            }
            break;
        }

        case 0x07: /* SetValue */
        {
            UINT16 pid;
            struct xbf_resolved_prop pinfo;
            if (!xbf_read_u16( &r, &pid )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            if (stack[sp].obj && stack[sp].val)
                xbf_set_resolved_property( stack[sp].obj, &pinfo, stack[sp].val );
            if (stack[sp].val) { IInspectable_Release( stack[sp].val ); stack[sp].val = NULL; }
            if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            break;
        }

        case 0x08: /* AddToCollection */
            if (stack[sp].obj && stack[sp].val)
            {
                HRESULT ahr = xaml_add_child_generic( stack[sp].obj, stack[sp].val );
                if (ahr == S_FALSE || FAILED(ahr))
                {
                    IXamlType *xt = xbf_frame_resolve_xaml_type( xf, &stack[sp] );
                    if (xt)
                    {
                        boolean is_col = FALSE;
                        if (SUCCEEDED(IXamlType_get_IsCollection( xt, &is_col )) && is_col)
                            IXamlType_AddToVector( xt, stack[sp].obj, stack[sp].val );
                        IXamlType_Release( xt );
                    }
                }
            }
            if (stack[sp].val) { IInspectable_Release( stack[sp].val ); stack[sp].val = NULL; }
            break;

        case 0x09: /* AddToDictionary */
            if (stack[sp].obj && stack[sp].val)
            {
                IResourceDictionary *rd = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( stack[sp].obj, &IID_IResourceDictionary, (void **)&rd )))
                {
                    IStyle *st = NULL;
                    if (SUCCEEDED(IInspectable_QueryInterface( stack[sp].val, &IID_IStyle, (void **)&st )))
                    {
                        TypeName tn = { NULL, TypeKind_Primitive };
                        if (SUCCEEDED(IStyle_get_TargetType( st, &tn )) && tn.Name)
                        {
                            xaml_resource_dictionary_insert_by_name( rd, WindowsGetStringRawBuffer( tn.Name, NULL ), stack[sp].val );
                            WindowsDeleteString( tn.Name );
                        }
                        IStyle_Release( st );
                    }
                    IResourceDictionary_Release( rd );
                }
            }
            if (stack[sp].val) { IInspectable_Release( stack[sp].val ); stack[sp].val = NULL; }
            if (stop_mode == XBF_STOP_DICT_ENTRY && sp == 0) goto done;
            break;

        case 0x0A: /* AddToDictionaryWithKey */
        {
            IInspectable *key = NULL;
            if (!xbf_read_persisted_value( xf, &r, &key )) goto done;
            if (stack[sp].obj && key && stack[sp].val)
            {
                IMap_IInspectable_IInspectable *mp = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( stack[sp].obj, &IID_IMap_IInspectable_IInspectable, (void **)&mp )))
                {
                    boolean rep = FALSE;
                    IMap_IInspectable_IInspectable_Insert( mp, key, stack[sp].val, &rep );
                    IMap_IInspectable_IInspectable_Release( mp );
                }
                else
                {
                    IXamlType *xt = xbf_frame_resolve_xaml_type( xf, &stack[sp] );
                    if (xt)
                    {
                        boolean is_dict = FALSE;
                        if (SUCCEEDED(IXamlType_get_IsDictionary( xt, &is_dict )) && is_dict)
                            IXamlType_AddToMap( xt, stack[sp].obj, key, stack[sp].val );
                        IXamlType_Release( xt );
                    }
                }
            }
            if (key) IInspectable_Release( key );
            if (stack[sp].val) { IInspectable_Release( stack[sp].val ); stack[sp].val = NULL; }
            if (stop_mode == XBF_STOP_DICT_ENTRY && sp == 0) goto done;
            break;
        }

        case 0x0B: /* CheckPeerType */
        {
            UINT32 len;
            if (!xbf_read_u32( &r, &len )) goto done;
            if (!xbf_read_bytes( &r, NULL, len * 2 )) goto done;
            break;
        }

        case 0x0C: /* SetConnectionId */
        {
            IInspectable *id_val = NULL;
            INT32 cid = 0;
            if (!xbf_read_persisted_value( xf, &r, &id_val )) goto done;
            if (id_val && SUCCEEDED(xaml_unbox_int32( id_val, &cid )) && stack[sp].obj)
            {
                if (connector)
                    IComponentConnector_Connect( connector, cid, stack[sp].obj );
                if (connector2)
                {
                    IComponentConnector *new_bc = NULL;
                    if (SUCCEEDED(IComponentConnector2_GetBindingConnector( connector2, cid, stack[sp].obj, &new_bc )) && new_bc)
                    {
                        if (binding_connector) IComponentConnector_Release( binding_connector );
                        binding_connector = new_bc;
                    }
                }
                if (binding_connector)
                    IComponentConnector_Connect( binding_connector, cid, stack[sp].obj );
            }
            if (id_val) IInspectable_Release( id_val );
            break;
        }

        case 0x0D: /* SetName */
        {
            IInspectable *name_val = NULL;
            if (!xbf_read_persisted_value( xf, &r, &name_val )) goto done;
            if (name_val && stack[sp].obj)
                xaml_set_property_generic( stack[sp].obj, L"Name", name_val );
            if (name_val) IInspectable_Release( name_val );
            break;
        }

        case 0x0E: /* GetResourcePropertyBag */
        {
            IInspectable *uid_val = NULL;
            if (!xbf_read_persisted_value( xf, &r, &uid_val )) goto done;
            if (uid_val && stack[sp].obj)
            {
                HSTRING huid = NULL;
                if (SUCCEEDED(xaml_unbox_string( uid_val, &huid )) && huid)
                {
                    xbf_apply_uid_resources( stack[sp].obj, WindowsGetStringRawBuffer( huid, NULL ) );
                    WindowsDeleteString( huid );
                }
            }
            if (uid_val) IInspectable_Release( uid_val );
            break;
        }

        case 0x0F: /* SetCustomRuntimeData */
        {
            UINT32 sub_stream = 0, cnt = 0, k;
            UINT16 ver = 0;
            BYTE rtype = 0;
            if (!xbf_read_7bit( &r, &sub_stream ) || !xbf_read_u16( &r, &ver ) || !xbf_read_u8( &r, &rtype ))
                goto done;
            TRACE( "XBF SetCustomRuntimeData stream=%u ver=%u type=0x%02x\n", sub_stream, ver, rtype );
            if (rtype == 0x0A) /* ResourceDictionary deferred index table */
            {
                UINT32 res_cnt = 0, sr_cnt = 0, is_cnt = 0, is_sr_cnt = 0, cond_res_cnt = 0, cond_is_cnt = 0;
                struct xbf_rd_deferred_entry *entries = NULL;
                UINT32 entry_count = 0, entry_cap = 0;

                if (!xbf_read_7bit( &r, &res_cnt )) { free( entries ); goto done; }
                for (k = 0; k < res_cnt; k++)
                {
                    UINT16 key_sid;
                    UINT32 boff;
                    if (!xbf_read_u16( &r, &key_sid ) || !xbf_read_7bit( &r, &boff )) { free( entries ); goto done; }
                    xbf_rd_entries_push( &entries, &entry_count, &entry_cap, key_sid, boff, FALSE );
                }
                if (!xbf_read_7bit( &r, &sr_cnt )) { free( entries ); goto done; }
                for (k = 0; k < sr_cnt; k++) { UINT16 dummy; if (!xbf_read_u16( &r, &dummy )) { free( entries ); goto done; } }
                if (!xbf_read_7bit( &r, &is_cnt )) { free( entries ); goto done; }
                for (k = 0; k < is_cnt; k++)
                {
                    UINT16 key_sid;
                    UINT32 boff;
                    if (!xbf_read_u16( &r, &key_sid ) || !xbf_read_7bit( &r, &boff )) { free( entries ); goto done; }
                    xbf_rd_entries_push( &entries, &entry_count, &entry_cap, key_sid, boff, TRUE );
                }
                if (!xbf_read_7bit( &r, &is_sr_cnt )) { free( entries ); goto done; }
                for (k = 0; k < is_sr_cnt; k++) { UINT16 dummy; if (!xbf_read_u16( &r, &dummy )) { free( entries ); goto done; } }
                /* Conditional resources & conditional implicit styles (XBF v2.1) */
                if (!xbf_read_7bit( &r, &cond_res_cnt )) { free( entries ); goto done; }
                for (k = 0; k < cond_res_cnt; k++)
                {
                    UINT16 key_sid;
                    UINT32 ecnt = 0, j;
                    if (!xbf_read_u16( &r, &key_sid ) || !xbf_read_7bit( &r, &ecnt )) { free( entries ); goto done; }
                    for (j = 0; j < ecnt; j++)
                    {
                        UINT32 boff = 0, pred_cnt = 0, m;
                        if (!xbf_read_7bit( &r, &boff ) || !xbf_read_7bit( &r, &pred_cnt )) { free( entries ); goto done; }
                        if (j == 0)
                            xbf_rd_entries_push( &entries, &entry_count, &entry_cap, key_sid, boff, FALSE );
                        for (m = 0; m < pred_cnt; m++)
                        {
                            UINT16 pred_tid;
                            UINT32 pred_arg = 0;
                            if (!xbf_read_u16( &r, &pred_tid ) || !xbf_read_7bit( &r, &pred_arg )) { free( entries ); goto done; }
                        }
                    }
                }
                if (!xbf_read_7bit( &r, &cond_is_cnt )) { free( entries ); goto done; }
                for (k = 0; k < cond_is_cnt; k++)
                {
                    UINT16 key_sid;
                    UINT32 ecnt = 0, j;
                    if (!xbf_read_u16( &r, &key_sid ) || !xbf_read_7bit( &r, &ecnt )) { free( entries ); goto done; }
                    for (j = 0; j < ecnt; j++)
                    {
                        UINT32 boff = 0, pred_cnt = 0, m;
                        if (!xbf_read_7bit( &r, &boff ) || !xbf_read_7bit( &r, &pred_cnt )) { free( entries ); goto done; }
                        if (j == 0)
                            xbf_rd_entries_push( &entries, &entry_count, &entry_cap, key_sid, boff, TRUE );
                        for (m = 0; m < pred_cnt; m++)
                        {
                            UINT16 pred_tid;
                            UINT32 pred_arg = 0;
                            if (!xbf_read_u16( &r, &pred_tid ) || !xbf_read_7bit( &r, &pred_arg )) { free( entries ); goto done; }
                        }
                    }
                }
                /* Execute deferred entries: keyed entries first, then implicit styles, with on-demand forward-ref materialization */
                if (entry_count && sub_stream < xf->stream_count && stack[sp].obj)
                {
                    IResourceDictionary *rd = NULL;
                    struct xbf_rd_pending_ctx pctx;
                    struct xbf_rd_pending_ctx *prev_pending;
                    int pass;

                    qsort( entries, entry_count, sizeof(*entries), xbf_rd_entry_cmp );
                    IInspectable_QueryInterface( stack[sp].obj, &IID_IResourceDictionary, (void **)&rd );

                    memset( &pctx, 0, sizeof(pctx) );
                    pctx.blob = blob;
                    pctx.sub_stream = sub_stream;
                    pctx.s_base = xf->streams[sub_stream].node_offset;
                    pctx.s_end = xf->streams[sub_stream].line_offset;
                    pctx.dict_obj = stack[sp].obj;
                    pctx.rd = rd;
                    pctx.connector = connector;
                    pctx.binding_connector = binding_connector;
                    pctx.templated_parent = templated_parent;
                    pctx.scope = &cur_scope;
                    pctx.entries = entries;
                    pctx.state = calloc( entry_count, sizeof(BYTE) );
                    pctx.entry_count = entry_count;
                    if (sp >= 1 && stack[sp - 1].obj)
                    {
                        IResourceDictionary *parent_rd = NULL;
                        if (SUCCEEDED(IInspectable_QueryInterface( stack[sp - 1].obj, &IID_IResourceDictionary, (void **)&parent_rd )) && parent_rd)
                        {
                            if (xaml_resource_dictionary_is_theme_container( parent_rd ) &&
                                r.pos + 2 < r.size && r.base[r.pos] == 0x21 && r.base[r.pos + 1] == 0x0A)
                            {
                                struct xbf_reader peek = r;
                                IInspectable *tkey_val = NULL;
                                peek.pos += 2;
                                if (xbf_read_persisted_value( xf, &peek, &tkey_val ) && tkey_val)
                                {
                                    HSTRING tks = NULL;
                                    if (SUCCEEDED(xaml_unbox_string( tkey_val, &tks )) && tks)
                                    {
                                        const WCHAR *tk = WindowsGetStringRawBuffer( tks, NULL );
                                        if (tk && !wcscmp( tk, L"Light" )) pctx.theme_name = L"Light";
                                        else if (tk && !wcscmp( tk, L"Dark" )) pctx.theme_name = L"Dark";
                                        else if (tk && !wcscmp( tk, L"HighContrast" )) pctx.theme_name = L"HighContrast";
                                        WindowsDeleteString( tks );
                                    }
                                    IInspectable_Release( tkey_val );
                                }
                            }
                            IResourceDictionary_Release( parent_rd );
                        }
                    }

                    if (pctx.state)
                    {
                        prev_pending = cur_scope.pending;
                        cur_scope.pending = &pctx;
                        for (pass = 0; pass < 2; pass++)
                        {
                            for (k = 0; k < entry_count; k++)
                            {
                                if (pctx.state[k] != 0) continue;
                                if ((pass == 0 && entries[k].is_implicit) || (pass == 1 && !entries[k].is_implicit))
                                    continue;
                                xbf_rd_materialize_entry( &pctx, k );
                            }
                        }
                        cur_scope.pending = prev_pending;
                        free( pctx.state );
                    }
                    if (rd) IResourceDictionary_Release( rd );
                }
                free( entries );
            }
            else if (rtype == 0x08) /* Style */
            {
                if (!xbf_read_7bit( &r, &cnt )) goto done;
                for (k = 0; k < cnt; k++)
                {
                    BYTE flags = 0;
                    UINT16 pid = 0, owner_tid = 0;
                    UINT32 boff = 0;
                    IInspectable *pval = NULL;
                    IInspectable *setter_obj = NULL;
                    struct xbf_resolved_prop pinfo;
                    memset( &pinfo, 0, sizeof(pinfo) );

                    if (!xbf_read_u8( &r, &flags )) goto done;
                    if (flags & 0x10)
                    {
                        if (!xbf_read_u16( &r, &pid )) goto done;
                        xbf_resolve_prop_info( xf, pid, &pinfo );
                    }
                    else
                    {
                        if (!xbf_read_u16( &r, &pid ) || !xbf_read_u16( &r, &owner_tid )) goto done;
                        lstrcpynW( pinfo.name, xbf_get_string( xf, pid ), ARRAY_SIZE( pinfo.name ) );
                        xbf_resolve_type_name( xf, owner_tid, pinfo.owner, ARRAY_SIZE( pinfo.owner ) );
                    }
                    if (flags & 0x20)
                    {
                        if (!xbf_read_persisted_value( xf, &r, &pval )) goto done;
                    }
                    else if (!xbf_read_7bit( &r, &boff )) goto done;

                    if (stack[sp].obj && pinfo.name[0] &&
                        SUCCEEDED(xaml_activate_type_by_name( L"Windows.UI.Xaml.Setter", &setter_obj )) && setter_obj)
                    {
                        struct xaml_dp *dp = xbf_find_dp_exact_owner( pinfo.owner, pinfo.name );
                        if (pinfo.owner[0])
                            xaml_setter_set_owner_hint( setter_obj, pinfo.owner );
                        xaml_set_property_string( setter_obj, L"Property", pinfo.name );
                        if (dp)
                            xaml_set_property_generic( setter_obj, L"Property", (IInspectable *)&dp->IDependencyProperty_iface );

                        if (flags & 0x20)
                        {
                            if (pval) xaml_set_property_generic( setter_obj, L"Value", pval );
                        }
                        else if (sub_stream < xf->stream_count)
                        {
                            UINT32 s_start = xf->streams[sub_stream].node_offset + boff;
                            UINT32 s_end = xf->streams[sub_stream].line_offset;
                            if (s_start < s_end)
                            {
                                xbf_exec_stream( blob, sub_stream, s_start, s_end,
                                                 setter_obj, NULL, TRUE, connector, binding_connector,
                                                 templated_parent, XBF_STOP_SETTER_VALUE, &cur_scope );
                            }
                        }
                        xaml_add_child_generic( stack[sp].obj, setter_obj );
                        IInspectable_Release( setter_obj );
                    }
                    if (pval) IInspectable_Release( pval );
                }
            }
            else if (rtype == 0x09) /* DeferredElement */
            {
                UINT16 name_sid = 0;
                UINT32 prop_cnt = 0;
                BYTE realized = 0;
                const WCHAR *def_name;
                if (!xbf_read_u16( &r, &name_sid ) || !xbf_read_7bit( &r, &prop_cnt )) goto done;
                for (k = 0; k < prop_cnt; k++)
                {
                    UINT16 pid = 0;
                    IInspectable *v = NULL;
                    if (!xbf_read_u16( &r, &pid ) || !xbf_read_persisted_value( xf, &r, &v )) goto done;
                    if (v) IInspectable_Release( v );
                }
                if (!xbf_read_u8( &r, &realized )) goto done;
                def_name = xbf_get_string( xf, name_sid );
                TRACE( "XBF DeferredElement name=%s stream=%u prop_cnt=%u realized=%u\n",
                       debugstr_w( def_name ), sub_stream, prop_cnt, realized );
                if (sub_stream < xf->stream_count && def_name && def_name[0])
                {
                    struct xaml_uielement *parent_ui = NULL;
                    UINT32 j;
                    for (j = sp; j > 0; j--)
                    {
                        if (stack[j - 1].obj)
                        {
                            parent_ui = xaml_uielement_from_inspectable( stack[j - 1].obj );
                            if (parent_ui) break;
                        }
                    }
                    if (parent_ui)
                    {
                        /* XBF v2.1 DeferredElement (x:Load / x:DeferLoadStrategy): keep deferred
                         * on initial LoadComponent; FindName() realizes it on demand at insert_index. */
                        xaml_uielement_add_deferred_xbf( parent_ui, def_name, blob, sub_stream,
                                                         parent_ui->children_count,
                                                         connector, binding_connector, templated_parent );
                    }
                }
                (void)realized;
            }
            else if (rtype == 0x05) /* VisualStateGroupCollection */
            {
                UINT32 n_vsg_map = 0, n_vs = 0, n_grp = 0, n_tr = 0, n_tri = 0, n_def = 0, n_names = 0;
                UINT32 dummy32 = 0, j, m;
                UINT16 dummy16 = 0;
                BYTE dummy8 = 0, has_names = 0;

                if (!xbf_read_7bit( &r, &n_vsg_map )) goto done;
                for (k = 0; k < n_vsg_map; k++) if (!xbf_read_7bit( &r, &dummy32 )) goto done;

                if (!xbf_read_7bit( &r, &n_vs )) goto done;
                for (k = 0; k < n_vs; k++)
                {
                    UINT32 c = 0;
                    if (!xbf_read_u16( &r, &dummy16 ) || !xbf_read_7bit( &r, &dummy32 ) || !xbf_read_7bit( &r, &dummy32 ))
                        goto done;
                    /* 1: setter offsets */
                    if (!xbf_read_7bit( &r, &c )) goto done;
                    for (j = 0; j < c; j++) if (!xbf_read_7bit( &r, &dummy32 )) goto done;
                    /* 2: state trigger collections (nested u7 vectors) */
                    if (!xbf_read_7bit( &r, &c )) goto done;
                    for (j = 0; j < c; j++)
                    {
                        UINT32 sc2 = 0;
                        if (!xbf_read_7bit( &r, &sc2 )) goto done;
                        for (m = 0; m < sc2; m++) if (!xbf_read_7bit( &r, &dummy32 )) goto done;
                    }
                    /* 3..5: trigger / storyboard offset lists */
                    for (m = 0; m < 3; m++)
                    {
                        if (!xbf_read_7bit( &r, &c )) goto done;
                        for (j = 0; j < c; j++) if (!xbf_read_7bit( &r, &dummy32 )) goto done;
                    }
                }

                if (!xbf_read_7bit( &r, &n_grp )) goto done;
                for (k = 0; k < n_grp; k++)
                {
                    if (!xbf_read_u16( &r, &dummy16 ) || !xbf_read_u8( &r, &dummy8 ) || !xbf_read_7bit( &r, &dummy32 ))
                        goto done;
                }

                if (!xbf_read_7bit( &r, &n_tr )) goto done;
                for (k = 0; k < n_tr; k++)
                {
                    if (!xbf_read_u16( &r, &dummy16 ) || !xbf_read_u16( &r, &dummy16 ) || !xbf_read_7bit( &r, &dummy32 ))
                        goto done;
                }

                if (!xbf_read_u8( &r, &dummy8 )) goto done;

                if (!xbf_read_7bit( &r, &n_tri )) goto done;
                for (k = 0; k < n_tri; k++)
                {
                    if (!xbf_read_7bit( &r, &dummy32 ) || !xbf_read_7bit( &r, &dummy32 ) || !xbf_read_7bit( &r, &dummy32 ))
                        goto done;
                }

                if (!xbf_read_7bit( &r, &n_def )) goto done;
                for (k = 0; k < n_def; k++) if (!xbf_read_7bit( &r, &dummy32 )) goto done;

                if (!xbf_read_u8( &r, &has_names )) goto done;
                if (has_names)
                {
                    if (!xbf_read_7bit( &r, &n_names )) goto done;
                    for (k = 0; k < n_names; k++) if (!xbf_read_u16( &r, &dummy16 )) goto done;
                }
                if (sub_stream < xf->stream_count && stack[sp].obj)
                {
                    IInspectable *vsg_root = (sp > 0 && stack[sp - 1].obj) ? stack[sp - 1].obj : stack[sp].obj;
                    xbf_exec_stream( blob, sub_stream, xf->streams[sub_stream].node_offset,
                                     xf->streams[sub_stream].line_offset, vsg_root, NULL, TRUE, connector,
                                     binding_connector, templated_parent, XBF_STOP_NONE, &cur_scope );
                }
            }
            else
            {
                WARN( "Unsupported XBF CustomRuntimeData type=0x%02x ver=%u\n", rtype, ver );
                goto done;
            }
            break;
        }

        case 0x11: /* SetDeferredProperty */
        {
            UINT16 pid;
            UINT32 sub_stream = 0, n_stat = 0, n_thm = 0, k;
            if (!xbf_read_u16( &r, &pid ) || !xbf_read_7bit( &r, &sub_stream ) ||
                !xbf_read_7bit( &r, &n_stat ) || !xbf_read_7bit( &r, &n_thm ))
                goto done;
            for (k = 0; k < n_stat + n_thm; k++) { UINT16 dummy; if (!xbf_read_u16( &r, &dummy )) goto done; }
            if (stack[sp].obj && sub_stream < xf->stream_count)
            {
                IResourceDictionary *def_rd = xbf_find_scope_rd( &cur_scope );
                xaml_template_set_xbf( stack[sp].obj, blob, sub_stream, connector, def_rd );
                if (def_rd) IResourceDictionary_Release( def_rd );
            }
            break;
        }

        case 0x13: /* PushScopeGetValue */
        {
            UINT16 pid;
            struct xbf_resolved_prop pinfo;
            IInspectable *prop_obj = NULL;
            IXamlType *prop_xt = NULL;
            if (!xbf_read_u16( &r, &pid )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            if (stack[sp].obj)
                xbf_get_resolved_property( stack[sp].obj, &pinfo, &prop_obj, &prop_xt );
            if (sp + 1 < XBF_MAX_STACK) sp++;
            xbf_frame_clear( &stack[sp] );
            stack[sp].obj = prop_obj;
            stack[sp].xaml_type = prop_xt;
            break;
        }

        case 0x14: /* PushScopeCreateTypeBeginInit */
        case 0x15: /* PushScopeCreateTypeWithConstantBeginInit */
        case 0x16: /* PushScopeCreateTypeWithTypeConvertedConstantBeginInit */
        case 0x17: /* CreateTypeBeginInit */
        case 0x18: /* CreateTypeWithConstantBeginInit */
        case 0x19: /* CreateTypeWithTypeConvertedConstantBeginInit */
        {
            UINT16 tid, stable_tid;
            IInspectable *init_val = NULL, *inst = NULL;
            WCHAR tname[256];
            if (!xbf_read_u16( &r, &tid )) goto done;
            if (op == 0x15 || op == 0x16 || op == 0x18 || op == 0x19)
            {
                if (!xbf_read_persisted_value( xf, &r, &init_val )) goto done;
            }
            if ((op == 0x14 || op == 0x15 || op == 0x16) && sp + 1 < XBF_MAX_STACK)
                sp++;
            xbf_frame_clear( &stack[sp] );
            stack[sp].type_id = tid;
            stable_tid = (tid & 0x8000) ? (tid & 0x7FFF) : 0;

            if (op == 0x17 && root_instance && !root_used)
            {
                inst = root_instance;
                IInspectable_AddRef( inst );
                root_used = TRUE;
            }
            else if (stable_tid == 0x00EF) /* Windows.UI.Xaml.NullExtension */
            {
                inst = NULL;
            }
            else if (stable_tid == 0x0110) /* Windows.UI.Xaml.Data.TemplateBinding */
            {
                if (SUCCEEDED(xaml_activate_type_by_name( L"Windows.UI.Xaml.Data.Binding", &inst )) && inst)
                {
                    IInspectable *rs = NULL;
                    if (SUCCEEDED(xaml_activate_type_by_name( L"Windows.UI.Xaml.Data.RelativeSource", &rs )) && rs)
                    {
                        IRelativeSource *irs = NULL;
                        IBinding *ib = NULL;
                        if (SUCCEEDED(IInspectable_QueryInterface( rs, &IID_IRelativeSource, (void **)&irs )) && irs)
                        {
                            IRelativeSource_put_Mode( irs, RelativeSourceMode_TemplatedParent );
                            if (SUCCEEDED(IInspectable_QueryInterface( inst, &IID_IBinding, (void **)&ib )) && ib)
                            {
                                IBinding_put_RelativeSource( ib, irs );
                                IBinding_Release( ib );
                            }
                            IRelativeSource_Release( irs );
                        }
                        IInspectable_Release( rs );
                    }
                }
            }
            else if (stable_tid == 0x003B) /* Windows.UI.Xaml.Media.FontFamily */
            {
                IFontFamily *ff = NULL;
                if (init_val && SUCCEEDED(xaml_unbox_font_family( init_val, &ff )) && ff)
                    inst = (IInspectable *)ff;
                else
                {
                    HSTRING def_ff = NULL;
                    if (SUCCEEDED(WindowsCreateString( L"Segoe UI", 8, &def_ff )))
                    {
                        if (SUCCEEDED(xaml_media_create_font_family( def_ff, NULL, NULL, &ff )) && ff)
                            inst = (IInspectable *)ff;
                        WindowsDeleteString( def_ff );
                    }
                }
            }
            else if (init_val && stable_tid && xbf_is_value_type( stable_tid ))
            {
                inst = init_val;
                IInspectable_AddRef( inst );
            }
            else
            {
                xbf_resolve_type_name( xf, tid, tname, ARRAY_SIZE( tname ) );
                if (!wcscmp( tname, L"Windows.UI.Xaml.Internal.DeferredElement" ))
                {
                    inst = NULL;
                }
                else if (SUCCEEDED(xaml_activate_type_by_name( tname, &inst )) && inst)
                {
                    if (init_val && stable_tid == 0x0109) /* SolidColorBrush */
                        xaml_set_property_generic( inst, L"Color", init_val );
                    else if (init_val && stable_tid == 0x011D) /* BitmapImage */
                        xaml_set_property_generic( inst, L"UriSource", init_val );
                }
                else if (init_val)
                {
                    inst = init_val;
                    IInspectable_AddRef( inst );
                }
            }
            stack[sp].obj = inst;
            if (init_val) IInspectable_Release( init_val );
            break;
        }

        case 0x1A: /* SetValueConstant */
        case 0x1B: /* SetValueTypeConvertedConstant */
        {
            UINT16 pid;
            struct xbf_resolved_prop pinfo;
            IInspectable *val = NULL;
            if (!xbf_read_u16( &r, &pid ) || !xbf_read_persisted_value( xf, &r, &val )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            if (stack[sp].obj && val)
                xbf_set_resolved_property( stack[sp].obj, &pinfo, val );
            if (val) IInspectable_Release( val );
            if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            break;
        }

        case 0x1D: /* SetValueTypeConvertedResolvedType */
        {
            UINT16 pid, tid;
            struct xbf_resolved_prop pinfo;
            WCHAR tname[256];
            if (!xbf_read_u16( &r, &pid ) || !xbf_read_u16( &r, &tid )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            xbf_resolve_type_name( xf, tid, tname, ARRAY_SIZE( tname ) );
            if (stack[sp].obj)
                xbf_set_resolved_property_string( stack[sp].obj, &pinfo, tname );
            if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            break;
        }

        case 0x1C: /* SetValueTypeConvertedResolvedProperty */
        {
            UINT16 pid, vpid;
            struct xbf_resolved_prop pinfo, vpinfo;
            if (!xbf_read_u16( &r, &pid ) || !xbf_read_u16( &r, &vpid )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            xbf_resolve_prop_info( xf, vpid, &vpinfo );
            if (stack[sp].obj)
            {
                struct xaml_dp *vdp = xbf_find_dp_exact_owner( vpinfo.owner, vpinfo.name );
                if (vdp)
                    xbf_set_resolved_property( stack[sp].obj, &pinfo, (IInspectable *)&vdp->IDependencyProperty_iface );
                else
                    xbf_set_resolved_property_string( stack[sp].obj, &pinfo, vpinfo.name );
            }
            if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            break;
        }

        case 0x1E: /* SetValueFromStaticResource */
        case 0x24: /* SetValueFromThemeResource */
        {
            UINT16 pid;
            struct xbf_resolved_prop pinfo;
            IInspectable *key = NULL, *resolved = NULL;
            HSTRING ks = NULL;
            if (!xbf_read_u16( &r, &pid ) || !xbf_read_persisted_value( xf, &r, &key )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            if (key && SUCCEEDED(xaml_unbox_string( key, &ks )) && ks)
            {
                if (SUCCEEDED(xbf_lookup_resource( &cur_scope, WindowsGetStringRawBuffer( ks, NULL ), &resolved )) && resolved)
                {
                    if (stack[sp].obj) xbf_set_resolved_property( stack[sp].obj, &pinfo, resolved );
                    IInspectable_Release( resolved );
                }
                WindowsDeleteString( ks );
            }
            if (key) IInspectable_Release( key );
            if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            break;
        }

        case 0x1F: /* SetValueFromTemplateBinding */
        {
            UINT16 pid, src_pid;
            struct xbf_resolved_prop pinfo, src_pinfo;
            if (!xbf_read_u16( &r, &pid ) || !xbf_read_u16( &r, &src_pid )) goto done;
            if (stack[sp].obj && templated_parent)
            {
                struct xaml_object *tgt_obj;
                xbf_resolve_prop_info( xf, pid, &pinfo );
                xbf_resolve_prop_info( xf, src_pid, &src_pinfo );
                tgt_obj = xaml_object_from_inspectable( stack[sp].obj );
                if (tgt_obj && pinfo.name[0] && src_pinfo.name[0])
                {
                    struct xaml_dp *dp = xbf_find_dp_exact_owner( pinfo.owner, pinfo.name );
                    if (!dp && !pinfo.is_attached && pinfo.owner[0] &&
                        !wcsncmp( pinfo.owner, L"Windows.UI.Xaml.", 16 ))
                        dp = xaml_dp_find_by_name( NULL, pinfo.name );
                    xaml_object_add_template_binding( tgt_obj,
                                                      dp ? &dp->IDependencyProperty_iface : NULL,
                                                      pinfo.owner[0] ? pinfo.owner : NULL,
                                                      pinfo.name,
                                                      templated_parent,
                                                      src_pinfo.owner[0] ? src_pinfo.owner : NULL,
                                                      src_pinfo.name );
                }
                else
                {
                    IInspectable *src_val = NULL;
                    if (SUCCEEDED(xbf_get_resolved_property( templated_parent, &src_pinfo, &src_val, NULL )) && src_val)
                    {
                        xbf_set_resolved_property( stack[sp].obj, &pinfo, src_val );
                        IInspectable_Release( src_val );
                    }
                }
            }
            if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            break;
        }

        case 0x20: /* SetValueFromMarkupExtension */
        {
            UINT16 pid;
            struct xbf_resolved_prop pinfo;
            if (!xbf_read_u16( &r, &pid )) goto done;
            xbf_resolve_prop_info( xf, pid, &pinfo );
            if (stack[sp].obj && stack[sp].val)
            {
                IBindingBase *bb = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( stack[sp].val, &IID_IBindingBase, (void **)&bb )))
                {
                    struct xaml_object *tgt_obj = xaml_object_from_inspectable( stack[sp].obj );
                    struct xaml_dp *dp = xbf_find_dp_exact_owner( pinfo.owner, pinfo.name );
                    if (!dp && !pinfo.is_attached && pinfo.owner[0] &&
                        !wcsncmp( pinfo.owner, L"Windows.UI.Xaml.", 16 ))
                        dp = xaml_dp_find_by_name( NULL, pinfo.name );
                    if (tgt_obj)
                    {
                        xaml_object_add_binding( tgt_obj,
                                                 dp ? &dp->IDependencyProperty_iface : NULL,
                                                 pinfo.name, bb, templated_parent );
                    }
                    else if (dp)
                    {
                        IDependencyObject *dep = NULL;
                        if (SUCCEEDED(IInspectable_QueryInterface( stack[sp].obj, &IID_IDependencyObject, (void **)&dep )))
                        {
                            IBindingOperationsStatics *bo = NULL;
                            if (SUCCEEDED(IActivationFactory_QueryInterface( binding_operations_factory, &IID_IBindingOperationsStatics, (void **)&bo )))
                            {
                                IBindingOperationsStatics_SetBinding( bo, dep, &dp->IDependencyProperty_iface, bb );
                                IBindingOperationsStatics_Release( bo );
                            }
                            IDependencyObject_Release( dep );
                        }
                    }
                    IBindingBase_Release( bb );
                }
                else
                {
                    xbf_set_resolved_property( stack[sp].obj, &pinfo, stack[sp].val );
                }
            }
            if (stack[sp].val) { IInspectable_Release( stack[sp].val ); stack[sp].val = NULL; }
            if (stop_mode == XBF_STOP_SETTER_VALUE && sp == 0) goto done;
            break;
        }

        case 0x21: /* EndInitPopScope */
        case 0x28: /* EndInitProvideValuePopScope */
        {
            IInspectable *finished = stack[sp].obj;
            if (finished) IInspectable_AddRef( finished );
            if (op == 0x28 && finished)
            {
                IMarkupExtensionOverrides *ov = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( finished, &IID_IMarkupExtensionOverrides, (void **)&ov )))
                {
                    IInspectable *provided = NULL;
                    if (SUCCEEDED(IMarkupExtensionOverrides_ProvideValue( ov, &provided )) && provided)
                    {
                        IInspectable_Release( finished );
                        finished = provided;
                    }
                    IMarkupExtensionOverrides_Release( ov );
                }
            }
            xbf_frame_clear( &stack[sp] );
            if (sp > 0)
            {
                sp--;
                if (stack[sp].val) IInspectable_Release( stack[sp].val );
                stack[sp].val = finished;
                if (stop_mode == XBF_STOP_DICT_ENTRY && sp == 0)
                {
                    BYTE next_op = (r.pos < r.size) ? r.base[r.pos] : 0;
                    if (next_op != 0x09 && next_op != 0x0A) goto done;
                }
            }
            else
            {
                if (result) IInspectable_Release( result );
                result = finished;
                if (stop_mode == XBF_STOP_DICT_ENTRY) goto done;
            }
            break;
        }

        case 0x22: /* ProvideStaticResourceValue */
        case 0x23: /* ProvideThemeResourceValue */
        {
            IInspectable *key = NULL, *resolved = NULL;
            HSTRING ks = NULL;
            if (!xbf_read_persisted_value( xf, &r, &key )) goto done;
            if (key && SUCCEEDED(xaml_unbox_string( key, &ks )) && ks)
            {
                xbf_lookup_resource( &cur_scope, WindowsGetStringRawBuffer( ks, NULL ), &resolved );
                WindowsDeleteString( ks );
            }
            if (key) IInspectable_Release( key );
            if (stack[sp].val) IInspectable_Release( stack[sp].val );
            stack[sp].val = resolved;
            if (stop_mode == XBF_STOP_DICT_ENTRY && sp == 0)
            {
                BYTE next_op = (r.pos < r.size) ? r.base[r.pos] : 0;
                if (next_op != 0x09 && next_op != 0x0A) goto done;
            }
            break;
        }

        case 0x26: /* BeginConditionalScope */
        {
            UINT16 cond_tid, arg_sid;
            WCHAR cond_name[256];
            if (!xbf_read_u16( &r, &cond_tid ) || !xbf_read_u16( &r, &arg_sid )) goto done;
            xbf_resolve_type_name( xf, cond_tid, cond_name, ARRAY_SIZE( cond_name ) );
            TRACE( "XBF BeginConditionalScope cond=%s arg=%s\n",
                   debugstr_w( cond_name ), debugstr_w( xbf_get_string( xf, arg_sid ) ) );
            break;
        }

        case 0x27: /* EndConditionalScope */
            break;

        default:
            WARN( "Unsupported XBF opcode 0x%02x at offset 0x%x in stream %u\n", op, r.pos - 1, stream_idx );
            goto done;
        }
    }

done:
    s_current_xbf_scope = prev_global_scope;
    if (stop_mode == XBF_STOP_DICT_ENTRY)
    {
        if (!result && stack[0].val)
        {
            result = stack[0].val;
            IInspectable_AddRef( result );
        }
    }
    else
    {
        if (!result && stack[0].obj)
        {
            result = stack[0].obj;
            IInspectable_AddRef( result );
        }
        if (!result && stack[0].val)
        {
            result = stack[0].val;
            IInspectable_AddRef( result );
        }
    }
    for (i = 0; i < XBF_MAX_STACK; i++) xbf_frame_clear( &stack[i] );
    if (binding_connector) IComponentConnector_Release( binding_connector );
    if (connector2) IComponentConnector2_Release( connector2 );
    if (connector) IComponentConnector_Release( connector );
    if (out_root) *out_root = result;
    else if (result) IInspectable_Release( result );
    return S_OK;
}

HRESULT xbf_instantiate_deferred_stream( struct xbf_shared_blob *blob, UINT32 stream_idx,
                                         IInspectable *templated_parent, IComponentConnector *connector,
                                         IResourceDictionary *defining_rd, IInspectable **out_root )
{
    struct xbf_scope_chain tmpl_scope;
    if (!blob || !out_root) return E_INVALIDARG;
    *out_root = NULL;
    if (stream_idx >= blob->xf.stream_count) return E_INVALIDARG;
    memset( &tmpl_scope, 0, sizeof(tmpl_scope) );
    tmpl_scope.template_rd = defining_rd;
    tmpl_scope.templated_parent = templated_parent;
    return xbf_exec_stream( blob, stream_idx,
                            blob->xf.streams[stream_idx].node_offset,
                            blob->xf.streams[stream_idx].line_offset,
                            NULL, out_root, FALSE, connector, NULL, templated_parent, XBF_STOP_NONE,
                            (defining_rd || templated_parent) ? &tmpl_scope : NULL );
}

HRESULT xbf_instantiate_deferred_element( struct xbf_shared_blob *blob, UINT32 stream_idx,
                                          IInspectable *templated_parent, IComponentConnector *connector,
                                          IComponentConnector *binding_connector, IInspectable *parent_obj,
                                          IInspectable **out_root )
{
    struct xbf_frame pframe;
    struct xbf_scope_chain pscope;
    int psp = 0;

    if (!blob || !out_root) return E_INVALIDARG;
    *out_root = NULL;
    if (stream_idx >= blob->xf.stream_count) return E_INVALIDARG;
    memset( &pframe, 0, sizeof(pframe) );
    memset( &pscope, 0, sizeof(pscope) );
    if (parent_obj)
    {
        pframe.obj = parent_obj;
        pscope.stack = &pframe;
        pscope.sp = &psp;
        pscope.templated_parent = templated_parent;
    }
    return xbf_exec_stream( blob, stream_idx,
                            blob->xf.streams[stream_idx].node_offset,
                            blob->xf.streams[stream_idx].line_offset,
                            NULL, out_root, TRUE, connector, binding_connector, templated_parent,
                            XBF_STOP_NONE, parent_obj ? &pscope : NULL );
}

HRESULT xaml_parse_xbf( const BYTE *data, UINT32 size, IInspectable *root_instance, IInspectable **out_root )
{
    struct xbf_shared_blob *blob;
    HRESULT hr = E_FAIL;

    if (out_root) *out_root = NULL;
    if (!data || size < 12) return E_INVALIDARG;

    blob = calloc( 1, sizeof(*blob) );
    if (!blob) return E_OUTOFMEMORY;
    blob->ref = 1;
    blob->raw_copy = malloc( size );
    if (!blob->raw_copy) { free( blob ); return E_OUTOFMEMORY; }
    memcpy( blob->raw_copy, data, size );

    if (!xbf_parse_metadata( blob->raw_copy, size, &blob->xf ))
    {
        WARN( "Failed to parse XBF metadata header (size=%u)\n", size );
        xbf_shared_blob_release( blob );
        return E_FAIL;
    }

    if (blob->xf.stream_count > 0)
    {
        hr = xbf_exec_stream( blob, 0, blob->xf.streams[0].node_offset, blob->xf.streams[0].line_offset,
                              root_instance, out_root, FALSE, NULL, NULL, NULL, XBF_STOP_NONE, NULL );
    }
    xbf_shared_blob_release( blob );
    return hr;
}

/* ============================================================================
 * Clean-Room Recursive-Descent XML XAML Parser (for XamlReader::Load & .xaml)
 * ============================================================================ */
struct xml_cursor
{
    const WCHAR *src;
    UINT32 len;
    UINT32 pos;
};

static void xml_skip_ws( struct xml_cursor *c )
{
    while (c->pos < c->len && (c->src[c->pos] == ' ' || c->src[c->pos] == '\t' ||
                               c->src[c->pos] == '\r' || c->src[c->pos] == '\n'))
        c->pos++;
}

static BOOL xml_starts_with( const struct xml_cursor *c, const WCHAR *lit )
{
    size_t n = wcslen( lit );
    return (c->pos + n <= c->len && !wcsncmp( c->src + c->pos, lit, n ));
}

static void xml_skip_misc( struct xml_cursor *c )
{
    for (;;)
    {
        xml_skip_ws( c );
        if (xml_starts_with( c, L"<!--" ))
        {
            c->pos += 4;
            while (c->pos + 2 < c->len && !xml_starts_with( c, L"-->" )) c->pos++;
            if (xml_starts_with( c, L"-->" )) c->pos += 3;
        }
        else if (xml_starts_with( c, L"<?" ))
        {
            c->pos += 2;
            while (c->pos + 1 < c->len && !xml_starts_with( c, L"?>" )) c->pos++;
            if (xml_starts_with( c, L"?>" )) c->pos += 2;
        }
        else break;
    }
}

static BOOL xml_read_name( struct xml_cursor *c, WCHAR *out, size_t cap )
{
    size_t n = 0;
    while (c->pos < c->len)
    {
        WCHAR ch = c->src[c->pos];
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.' || ch == ':')
        {
            if (n + 1 < cap) out[n++] = ch;
            c->pos++;
        }
        else break;
    }
    out[n] = 0;
    return n > 0;
}

static BOOL xml_read_attr_val( struct xml_cursor *c, WCHAR *out, size_t cap )
{
    WCHAR quote;
    size_t n = 0;
    xml_skip_ws( c );
    if (c->pos >= c->len || (c->src[c->pos] != '"' && c->src[c->pos] != '\'')) return FALSE;
    quote = c->src[c->pos++];
    while (c->pos < c->len && c->src[c->pos] != quote)
    {
        WCHAR ch = c->src[c->pos++];
        if (ch == '&')
        {
            if (xml_starts_with( c, L"lt;" ))        { ch = '<';  c->pos += 3; }
            else if (xml_starts_with( c, L"gt;" ))   { ch = '>';  c->pos += 3; }
            else if (xml_starts_with( c, L"amp;" ))  { ch = '&';  c->pos += 4; }
            else if (xml_starts_with( c, L"quot;" )) { ch = '"';  c->pos += 5; }
            else if (xml_starts_with( c, L"apos;" )) { ch = '\''; c->pos += 5; }
        }
        if (n + 1 < cap) out[n++] = ch;
    }
    if (c->pos < c->len && c->src[c->pos] == quote) c->pos++;
    out[n] = 0;
    return TRUE;
}

static HRESULT xml_eval_markup_ext( IInspectable *target, const WCHAR *val, IInspectable **out )
{
    WCHAR key[256];
    const WCHAR *p = val;
    size_t i = 0;

    *out = NULL;
    if (!val || val[0] != '{') return E_NOTIMPL;
    p++;
    while (*p == ' ') p++;

    if (!_wcsnicmp( p, L"StaticResource", 14 ) || !_wcsnicmp( p, L"ThemeResource", 13 ))
    {
        struct xaml_uielement *u;
        p += (!_wcsnicmp( p, L"StaticResource", 14 ) ? 14 : 13);
        while (*p == ' ') p++;
        while (*p && *p != '}' && *p != ' ' && i + 1 < ARRAY_SIZE( key )) key[i++] = *p++;
        key[i] = 0;
        u = target ? xaml_uielement_from_inspectable( target ) : NULL;
        return xaml_lookup_resource_in_tree( u, key, out );
    }
    if (!_wcsnicmp( p, L"x:Null", 6 ))
    {
        *out = NULL;
        return S_OK;
    }
    return E_NOTIMPL;
}

static HRESULT xml_parse_element( struct xml_cursor *c, IInspectable *root_instance, BOOL is_root,
                                  IInspectable **out_obj, WCHAR *out_xkey, size_t xkey_cap )
{
    WCHAR tag[128], local_tag[128], attr_name[128], attr_val[1024];
    const WCHAR *colon;
    IInspectable *obj = NULL;
    BOOL self_closing = FALSE;

    if (out_obj) *out_obj = NULL;
    if (out_xkey && xkey_cap) out_xkey[0] = 0;

    xml_skip_misc( c );
    if (c->pos >= c->len || c->src[c->pos] != '<') return E_FAIL;
    c->pos++;
    if (!xml_read_name( c, tag, ARRAY_SIZE( tag ) )) return E_FAIL;

    colon = wcschr( tag, ':' );
    lstrcpynW( local_tag, colon ? colon + 1 : tag, ARRAY_SIZE( local_tag ) );

    if (is_root && root_instance)
    {
        obj = root_instance;
        IInspectable_AddRef( obj );
    }
    else
    {
        xaml_activate_type_by_name( local_tag, &obj );
    }

    /* Parse attributes */
    for (;;)
    {
        xml_skip_ws( c );
        if (c->pos >= c->len) break;
        if (xml_starts_with( c, L"/>" )) { c->pos += 2; self_closing = TRUE; break; }
        if (c->src[c->pos] == '>') { c->pos++; break; }

        if (!xml_read_name( c, attr_name, ARRAY_SIZE( attr_name ) )) break;
        xml_skip_ws( c );
        if (c->pos < c->len && c->src[c->pos] == '=')
        {
            c->pos++;
            if (!xml_read_attr_val( c, attr_val, ARRAY_SIZE( attr_val ) )) break;
        }
        else attr_val[0] = 0;

        if (!wcscmp( attr_name, L"xmlns" ) || !wcsncmp( attr_name, L"xmlns:", 6 ) || !wcscmp( attr_name, L"x:Class" ))
            continue;
        if (!wcscmp( attr_name, L"x:Key" ))
        {
            if (out_xkey && xkey_cap) lstrcpynW( out_xkey, attr_val, xkey_cap );
            continue;
        }
        if (!wcscmp( attr_name, L"x:Name" ))
            lstrcpynW( attr_name, L"Name", ARRAY_SIZE( attr_name ) );

        if (obj)
        {
            if (attr_val[0] == '{' && attr_val[1] != '}')
            {
                IInspectable *mv = NULL;
                if (SUCCEEDED(xml_eval_markup_ext( obj, attr_val, &mv )))
                {
                    if (mv) { xaml_set_property_generic( obj, attr_name, mv ); IInspectable_Release( mv ); }
                }
            }
            else
            {
                xaml_set_property_string( obj, attr_name, attr_val );
            }
        }
    }

    if (!self_closing)
    {
        for (;;)
        {
            UINT32 text_start = c->pos;
            while (c->pos < c->len && c->src[c->pos] != '<') c->pos++;
            if (c->pos > text_start && obj)
            {
                /* Trim whitespace-only text */
                UINT32 s = text_start, e = c->pos;
                while (s < e && (c->src[s] == ' ' || c->src[s] == '\t' || c->src[s] == '\r' || c->src[s] == '\n')) s++;
                while (e > s && (c->src[e - 1] == ' ' || c->src[e - 1] == '\t' || c->src[e - 1] == '\r' || c->src[e - 1] == '\n')) e--;
                if (e > s)
                {
                    WCHAR *txt = malloc( (e - s + 1) * sizeof(WCHAR) );
                    if (txt)
                    {
                        memcpy( txt, c->src + s, (e - s) * sizeof(WCHAR) );
                        txt[e - s] = 0;
                        if (FAILED(xaml_set_property_string( obj, L"Text", txt )))
                            xaml_set_property_string( obj, L"Content", txt );
                        free( txt );
                    }
                }
            }

            if (c->pos >= c->len) break;
            if (xml_starts_with( c, L"<!--" ) || xml_starts_with( c, L"<?" ))
            {
                xml_skip_misc( c );
                continue;
            }
            if (xml_starts_with( c, L"</" ))
            {
                WCHAR close_tag[128];
                c->pos += 2;
                xml_read_name( c, close_tag, ARRAY_SIZE( close_tag ) );
                while (c->pos < c->len && c->src[c->pos] != '>') c->pos++;
                if (c->pos < c->len) c->pos++;
                break;
            }

            /* Peek child tag name to distinguish Property Element (<Owner.Prop>) vs Child Element */
            {
                struct xml_cursor save = *c;
                WCHAR child_tag[128];
                const WCHAR *dot;
                c->pos++;
                xml_read_name( c, child_tag, ARRAY_SIZE( child_tag ) );
                dot = wcschr( child_tag, '.' );
                if (dot)
                {
                    /* Property element <Owner.PropName>...</Owner.PropName> */
                    const WCHAR *prop_name = dot + 1;
                    IInspectable *prop_target = NULL;
                    while (c->pos < c->len && c->src[c->pos] != '>') c->pos++;
                    if (c->pos < c->len) c->pos++;

                    if (obj) xaml_get_property_generic( obj, prop_name, &prop_target );

                    for (;;)
                    {
                        xml_skip_misc( c );
                        if (c->pos >= c->len || xml_starts_with( c, L"</" ))
                        {
                            if (xml_starts_with( c, L"</" ))
                            {
                                c->pos += 2;
                                while (c->pos < c->len && c->src[c->pos] != '>') c->pos++;
                                if (c->pos < c->len) c->pos++;
                            }
                            break;
                        }
                        {
                            IInspectable *sub = NULL;
                            WCHAR sub_key[128];
                            if (FAILED(xml_parse_element( c, NULL, FALSE, &sub, sub_key, ARRAY_SIZE( sub_key ) )))
                                break;
                            if (sub)
                            {
                                if (prop_target)
                                {
                                    if (sub_key[0])
                                    {
                                        IMap_IInspectable_IInspectable *mp = NULL;
                                        if (SUCCEEDED(IInspectable_QueryInterface( prop_target, &IID_IMap_IInspectable_IInspectable, (void **)&mp )))
                                        {
                                            IInspectable *k = NULL;
                                            boolean rep = FALSE;
                                            xaml_box_string( sub_key, &k );
                                            if (k) { IMap_IInspectable_IInspectable_Insert( mp, k, sub, &rep ); IInspectable_Release( k ); }
                                            IMap_IInspectable_IInspectable_Release( mp );
                                        }
                                    }
                                    else xaml_add_child_generic( prop_target, sub );
                                }
                                else if (obj)
                                {
                                    xaml_set_property_generic( obj, prop_name, sub );
                                }
                                IInspectable_Release( sub );
                            }
                        }
                    }
                    if (prop_target) IInspectable_Release( prop_target );
                }
                else
                {
                    /* Regular child element */
                    IInspectable *child = NULL;
                    WCHAR child_key[128];
                    *c = save;
                    if (FAILED(xml_parse_element( c, NULL, FALSE, &child, child_key, ARRAY_SIZE( child_key ) )))
                        break;
                    if (child && obj)
                    {
                        if (child_key[0])
                        {
                            IMap_IInspectable_IInspectable *mp = NULL;
                            if (SUCCEEDED(IInspectable_QueryInterface( obj, &IID_IMap_IInspectable_IInspectable, (void **)&mp )))
                            {
                                IInspectable *k = NULL;
                                boolean rep = FALSE;
                                xaml_box_string( child_key, &k );
                                if (k) { IMap_IInspectable_IInspectable_Insert( mp, k, child, &rep ); IInspectable_Release( k ); }
                                IMap_IInspectable_IInspectable_Release( mp );
                            }
                        }
                        else
                        {
                            xaml_add_child_generic( obj, child );
                        }
                    }
                    if (child) IInspectable_Release( child );
                }
            }
        }
    }

    if (out_obj) *out_obj = obj;
    else if (obj) IInspectable_Release( obj );
    return obj ? S_OK : S_FALSE;
}

HRESULT xaml_parse_xml( const WCHAR *xml, UINT32 len, IInspectable *root_instance, IInspectable **out_root )
{
    struct xml_cursor cur;
    if (out_root) *out_root = NULL;
    if (!xml || !len) return E_INVALIDARG;
    cur.src = xml;
    cur.len = len;
    cur.pos = 0;
    return xml_parse_element( &cur, root_instance, TRUE, out_root, NULL, 0 );
}

/* ============================================================================
 * Application::LoadComponent (PRI ResourceManager + Disk Fallback)
 * ============================================================================ */
static HRESULT load_bytes_from_pri( const WCHAR *authority, const WCHAR *res_path, BYTE **out_data, UINT32 *out_size )
{
    IResourceManagerStatics *rm_st = NULL;
    IResourceManager *rm = NULL;
    IResourceMap *rmap = NULL;
    IResourceCandidate *cand = NULL;
    IResourceCandidate2 *cand2 = NULL;
    IAsyncOperation_IRandomAccessStream *op = NULL;
    IRandomAccessStream *stream = NULL;
    IInputStream *istream = NULL;
    IBufferFactory *bf = NULL;
    IBuffer *buf = NULL;
    IAsyncOperationWithProgress_IBuffer_UINT32 *rop = NULL;
    IBuffer *res_buf = NULL;
    IBufferByteAccess *bba = NULL;
    UINT64 stream_sz = 0;
    HSTRING hcls = NULL, hkey = NULL;
    HRESULT hr = E_FAIL;

    *out_data = NULL;
    *out_size = 0;

    if (FAILED(WindowsCreateString( L"Windows.ApplicationModel.Resources.Core.ResourceManager", 55, &hcls )))
        return E_OUTOFMEMORY;
    hr = RoGetActivationFactory( hcls, &IID_IResourceManagerStatics, (void **)&rm_st );
    WindowsDeleteString( hcls );
    if (FAILED(hr) || !rm_st) return hr;

    hr = IResourceManagerStatics_get_Current( rm_st, &rm );
    IResourceManagerStatics_Release( rm_st );
    if (FAILED(hr) || !rm) return E_FAIL;

    if (authority && *authority)
    {
        IMapView_HSTRING_ResourceMap *all_maps = NULL;
        if (SUCCEEDED(IResourceManager_get_AllResourceMaps( rm, &all_maps )) && all_maps)
        {
            HSTRING hauth = NULL;
            if (SUCCEEDED(WindowsCreateString( authority, wcslen( authority ), &hauth )))
            {
                IMapView_HSTRING_ResourceMap_Lookup( all_maps, hauth, &rmap );
                WindowsDeleteString( hauth );
            }
            IMapView_HSTRING_ResourceMap_Release( all_maps );
        }
    }
    if (!rmap)
        IResourceManager_get_MainResourceMap( rm, &rmap );
    IResourceManager_Release( rm );
    if (!rmap) return E_FAIL;

    if (SUCCEEDED(WindowsCreateString( res_path, wcslen( res_path ), &hkey )))
    {
        hr = IResourceMap_GetValue( rmap, hkey, &cand );
        WindowsDeleteString( hkey );
    }
    IResourceMap_Release( rmap );
    if (FAILED(hr) || !cand) return E_FAIL;

    hr = IResourceCandidate_QueryInterface( cand, &IID_IResourceCandidate2, (void **)&cand2 );
    IResourceCandidate_Release( cand );
    if (FAILED(hr) || !cand2) return E_FAIL;

    hr = IResourceCandidate2_GetValueAsStreamAsync( cand2, &op );
    IResourceCandidate2_Release( cand2 );
    if (FAILED(hr) || !op) return E_FAIL;

    hr = IAsyncOperation_IRandomAccessStream_GetResults( op, &stream );
    IAsyncOperation_IRandomAccessStream_Release( op );
    if (FAILED(hr) || !stream) return E_FAIL;

    IRandomAccessStream_get_Size( stream, &stream_sz );
    if (stream_sz == 0 || stream_sz > 64 * 1024 * 1024)
    {
        IRandomAccessStream_Release( stream );
        return E_FAIL;
    }

    if (SUCCEEDED(IRandomAccessStream_QueryInterface( stream, &IID_IInputStream, (void **)&istream )) && istream)
    {
        HSTRING hbcls = NULL;
        WindowsCreateString( L"Windows.Storage.Streams.Buffer", 30, &hbcls );
        if (hbcls && SUCCEEDED(RoGetActivationFactory( hbcls, &IID_IBufferFactory, (void **)&bf )) && bf)
        {
            if (SUCCEEDED(IBufferFactory_Create( bf, (UINT32)stream_sz, &buf )) && buf)
            {
                if (SUCCEEDED(IInputStream_ReadAsync( istream, buf, (UINT32)stream_sz, InputStreamOptions_None, &rop )) && rop)
                {
                    if (SUCCEEDED(IAsyncOperationWithProgress_IBuffer_UINT32_GetResults( rop, &res_buf )) && res_buf)
                    {
                        UINT32 blen = 0;
                        IBuffer_get_Length( res_buf, &blen );
                        if (blen && SUCCEEDED(IBuffer_QueryInterface( res_buf, &IID_IBufferByteAccess, (void **)&bba )) && bba)
                        {
                            BYTE *raw = NULL;
                            if (SUCCEEDED(IBufferByteAccess_Buffer( bba, &raw )) && raw)
                            {
                                *out_data = malloc( blen );
                                if (*out_data) { memcpy( *out_data, raw, blen ); *out_size = blen; hr = S_OK; }
                            }
                            IBufferByteAccess_Release( bba );
                        }
                        IBuffer_Release( res_buf );
                    }
                    IAsyncOperationWithProgress_IBuffer_UINT32_Release( rop );
                }
                IBuffer_Release( buf );
            }
            IBufferFactory_Release( bf );
        }
        if (hbcls) WindowsDeleteString( hbcls );
        IInputStream_Release( istream );
    }
    IRandomAccessStream_Release( stream );
    return *out_data ? S_OK : E_FAIL;
}

static HRESULT load_bytes_from_disk( const WCHAR *rel_path, BYTE **out_data, UINT32 *out_size )
{
    WCHAR exe_dir[MAX_PATH], full_path[MAX_PATH];
    WCHAR *slash;
    HANDLE h;
    DWORD sz, rd = 0;
    BYTE *buf;

    *out_data = NULL;
    *out_size = 0;
    if (!GetModuleFileNameW( NULL, exe_dir, ARRAY_SIZE( exe_dir ) )) return E_FAIL;
    slash = wcsrchr( exe_dir, '\\' );
    if (slash) slash[1] = 0;

    swprintf( full_path, ARRAY_SIZE( full_path ), L"%ls%ls", exe_dir, rel_path );
    for (slash = full_path; *slash; slash++) if (*slash == '/') *slash = '\\';

    h = CreateFileW( full_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (h == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32( GetLastError() );
    sz = GetFileSize( h, NULL );
    if (sz == INVALID_FILE_SIZE || sz == 0 || sz > 64 * 1024 * 1024) { CloseHandle( h ); return E_FAIL; }
    buf = malloc( sz );
    if (!buf) { CloseHandle( h ); return E_OUTOFMEMORY; }
    if (!ReadFile( h, buf, sz, &rd, NULL ) || rd != sz) { free( buf ); CloseHandle( h ); return E_FAIL; }
    CloseHandle( h );
    *out_data = buf;
    *out_size = rd;
    return S_OK;
}

static HRESULT parse_loaded_xaml_bytes( const BYTE *data, UINT32 size, IInspectable *component )
{
    if (size >= 4 && !memcmp( data, "XBF\0", 4 ))
        return xaml_parse_xbf( data, size, component, NULL );

    /* UTF-16LE XML (with optional BOM) */
    if (size >= 2 && data[0] == 0xFF && data[1] == 0xFE)
        return xaml_parse_xml( (const WCHAR *)(data + 2), (size - 2) / 2, component, NULL );

    /* UTF-8 XML */
    {
        const char *u8 = (const char *)data;
        UINT32 u8len = size;
        int wlen;
        WCHAR *wbuf;
        HRESULT hr;
        if (u8len >= 3 && (BYTE)u8[0] == 0xEF && (BYTE)u8[1] == 0xBB && (BYTE)u8[2] == 0xBF)
        { u8 += 3; u8len -= 3; }
        wlen = MultiByteToWideChar( CP_UTF8, 0, u8, (int)u8len, NULL, 0 );
        if (wlen <= 0) return E_FAIL;
        wbuf = malloc( (wlen + 1) * sizeof(WCHAR) );
        if (!wbuf) return E_OUTOFMEMORY;
        MultiByteToWideChar( CP_UTF8, 0, u8, (int)u8len, wbuf, wlen );
        wbuf[wlen] = 0;
        hr = xaml_parse_xml( wbuf, (UINT32)wlen, component, NULL );
        free( wbuf );
        return hr;
    }
}

static const WCHAR *s_current_xbf_base_dir = NULL;

const WCHAR *xaml_xbf_get_current_base_dir( void )
{
    return s_current_xbf_base_dir;
}

struct xbf_blob_cache_entry
{
    WCHAR *key;
    struct xbf_shared_blob *blob;
};

#define XBF_BLOB_CACHE_MAX 256
static struct xbf_blob_cache_entry s_xbf_blob_cache[XBF_BLOB_CACHE_MAX];
static UINT32 s_xbf_blob_cache_count = 0;

static struct xbf_shared_blob *xbf_blob_cache_lookup( const WCHAR *key )
{
    UINT32 i;
    if (!key || !*key) return NULL;
    for (i = 0; i < s_xbf_blob_cache_count; i++)
    {
        if (!_wcsicmp( s_xbf_blob_cache[i].key, key ))
        {
            xbf_shared_blob_addref( s_xbf_blob_cache[i].blob );
            return s_xbf_blob_cache[i].blob;
        }
    }
    return NULL;
}

static void xbf_blob_cache_store( const WCHAR *key, struct xbf_shared_blob *blob )
{
    WCHAR *dup;
    UINT32 i;
    if (!key || !*key || !blob || s_xbf_blob_cache_count >= XBF_BLOB_CACHE_MAX) return;
    for (i = 0; i < s_xbf_blob_cache_count; i++)
        if (!_wcsicmp( s_xbf_blob_cache[i].key, key )) return;
    dup = wcsdup( key );
    if (!dup) return;
    xbf_shared_blob_addref( blob );
    s_xbf_blob_cache[s_xbf_blob_cache_count].key = dup;
    s_xbf_blob_cache[s_xbf_blob_cache_count].blob = blob;
    s_xbf_blob_cache_count++;
}

HRESULT xaml_load_component( IInspectable *component, IUriRuntimeClass *resource_locator,
                             ComponentResourceLocation location )
{
    HSTRING hraw = NULL, hhost = NULL, hpath = NULL;
    const WCHAR *raw = NULL, *host = NULL, *path = NULL;
    WCHAR rel[512], xbf_rel[512], pri_key[512], base_dir[640];
    BYTE *data = NULL;
    UINT32 size = 0;
    HRESULT hr = S_OK;
    size_t len;
    struct xbf_shared_blob *cached_blob = NULL;
    const WCHAR *prev_dir, *last_slash;

    if (!component || !resource_locator) return E_INVALIDARG;

    IUriRuntimeClass_get_RawUri( resource_locator, &hraw );
    IUriRuntimeClass_get_Host( resource_locator, &hhost );
    IUriRuntimeClass_get_Path( resource_locator, &hpath );
    raw = hraw ? WindowsGetStringRawBuffer( hraw, NULL ) : L"";
    host = hhost ? WindowsGetStringRawBuffer( hhost, NULL ) : L"";
    path = hpath ? WindowsGetStringRawBuffer( hpath, NULL ) : L"";
    TRACE( "LoadComponent(%p, uri=%s, host=%s, path=%s, loc=%d)\n",
           component, debugstr_w( raw ), debugstr_w( host ), debugstr_w( path ), location );

    while (*path == '/' || *path == '\\') path++;
    lstrcpynW( rel, path, ARRAY_SIZE( rel ) );
    lstrcpynW( xbf_rel, rel, ARRAY_SIZE( xbf_rel ) );
    len = wcslen( xbf_rel );
    if (len >= 5 && !_wcsicmp( xbf_rel + len - 5, L".xaml" ))
        wcscpy( xbf_rel + len - 5, L".xbf" );

    {
        struct xaml_application *cur_app = xaml_get_current_application();
        if (cur_app && component == cur_app->obj.outer && !_wcsicmp( rel, L"App.xaml" ))
            cur_app->app_xaml_loaded = TRUE;
    }

    last_slash = wcsrchr( rel, '/' );
    if (last_slash)
    {
        WCHAR dir_part[512];
        size_t dlen = (size_t)(last_slash - rel + 1);
        if (dlen >= ARRAY_SIZE( dir_part )) dlen = ARRAY_SIZE( dir_part ) - 1;
        memcpy( dir_part, rel, dlen * sizeof(WCHAR) );
        dir_part[dlen] = 0;
        swprintf( base_dir, ARRAY_SIZE( base_dir ), L"ms-appx://%ls/%ls", host ? host : L"", dir_part );
    }
    else
    {
        swprintf( base_dir, ARRAY_SIZE( base_dir ), L"ms-appx://%ls/", host ? host : L"" );
    }

    cached_blob = xbf_blob_cache_lookup( raw );
    if (cached_blob)
    {
        const struct xbf_scope_chain *outer_scope = NULL;
        IResourceDictionary *comp_rd = NULL;
        if (component && SUCCEEDED(IInspectable_QueryInterface( component, &IID_IResourceDictionary, (void **)&comp_rd )) && comp_rd)
        {
            outer_scope = s_current_xbf_scope;
            IResourceDictionary_Release( comp_rd );
        }
        prev_dir = s_current_xbf_base_dir;
        s_current_xbf_base_dir = base_dir;
        if (cached_blob->xf.stream_count > 0)
            hr = xbf_exec_stream( cached_blob, 0, cached_blob->xf.streams[0].node_offset,
                                  cached_blob->xf.streams[0].line_offset, component, NULL,
                                  FALSE, NULL, NULL, NULL, XBF_STOP_NONE, outer_scope );
        s_current_xbf_base_dir = prev_dir;
        xbf_shared_blob_release( cached_blob );
        if (hraw) WindowsDeleteString( hraw );
        if (hhost) WindowsDeleteString( hhost );
        if (hpath) WindowsDeleteString( hpath );
        return hr;
    }

    /* 1. Try PRI ResourceManager (Files/<path>.xbf) */
    swprintf( pri_key, ARRAY_SIZE( pri_key ), L"Files/%ls", xbf_rel );
    hr = load_bytes_from_pri( host, pri_key, &data, &size );
    /* 1b. If authority was empty and path starts with <SubMap>/<Rest>, try AllResourceMaps[<SubMap>] */
    if (FAILED(hr) && (!host || !*host))
    {
        const WCHAR *sep = wcschr( xbf_rel, '/' );
        if (sep && sep > xbf_rel && sep[1])
        {
            WCHAR sub_auth[128], sub_key[512];
            size_t alen = (size_t)(sep - xbf_rel);
            if (alen >= ARRAY_SIZE( sub_auth )) alen = ARRAY_SIZE( sub_auth ) - 1;
            memcpy( sub_auth, xbf_rel, alen * sizeof(WCHAR) );
            sub_auth[alen] = 0;
            swprintf( sub_key, ARRAY_SIZE( sub_key ), L"Files/%ls", sep + 1 );
            hr = load_bytes_from_pri( sub_auth, sub_key, &data, &size );
            if (FAILED(hr))
                hr = load_bytes_from_pri( sub_auth, pri_key, &data, &size );
        }
    }
    /* 2. Fallback: disk .xbf */
    if (FAILED(hr)) hr = load_bytes_from_disk( xbf_rel, &data, &size );
    /* 3. Fallback: disk .xaml */
    if (FAILED(hr)) hr = load_bytes_from_disk( rel, &data, &size );

    if (SUCCEEDED(hr) && data)
    {
        prev_dir = s_current_xbf_base_dir;
        s_current_xbf_base_dir = base_dir;
        if (size >= 12 && data[0] == 'X' && data[1] == 'B' && data[2] == 'F' && data[3] == 0)
        {
            struct xbf_shared_blob *blob = calloc( 1, sizeof(*blob) );
            if (blob)
            {
                blob->ref = 1;
                blob->raw_copy = data;
                data = NULL;
                if (xbf_parse_metadata( blob->raw_copy, size, &blob->xf ))
                {
                    const struct xbf_scope_chain *outer_scope = NULL;
                    IResourceDictionary *comp_rd = NULL;
                    if (component && SUCCEEDED(IInspectable_QueryInterface( component, &IID_IResourceDictionary, (void **)&comp_rd )) && comp_rd)
                    {
                        outer_scope = s_current_xbf_scope;
                        IResourceDictionary_Release( comp_rd );
                    }
                    xbf_blob_cache_store( raw, blob );
                    if (blob->xf.stream_count > 0)
                        hr = xbf_exec_stream( blob, 0, blob->xf.streams[0].node_offset,
                                              blob->xf.streams[0].line_offset, component, NULL,
                                              FALSE, NULL, NULL, NULL, XBF_STOP_NONE, outer_scope );
                }
                else
                    hr = E_FAIL;
                xbf_shared_blob_release( blob );
            }
            else
                hr = E_OUTOFMEMORY;
        }
        else
        {
            hr = parse_loaded_xaml_bytes( data, size, component );
        }
        s_current_xbf_base_dir = prev_dir;
        free( data );
    }
    else
    {
        WARN( "LoadComponent could not locate %s (PRI or disk); continuing gracefully\n", debugstr_w( raw ) );
        hr = S_OK;
    }

    if (hraw) WindowsDeleteString( hraw );
    if (hhost) WindowsDeleteString( hhost );
    if (hpath) WindowsDeleteString( hpath );
    return hr;
}
