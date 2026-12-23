/* WinRT Windows.UI.Xaml.Automation & Windows.UI.Xaml.Automation.Peers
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

#include "media_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * Collections (IVector<AutomationAnnotation*>, IVector<AutomationPeer*>,
 *              IVector<AutomationPeerAnnotation*>)
 * ============================================================================ */
DEFINE_XAML_COM_VECTOR( ann_list, IAutomationAnnotation,
                        IVector_AutomationAnnotation, IVectorView_AutomationAnnotation,
                        IIterable_AutomationAnnotation, IIterator_AutomationAnnotation,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Automation.AutomationAnnotation>" )

DEFINE_XAML_COM_VECTOR( peer_list, IAutomationPeer,
                        IVector_AutomationPeer, IVectorView_AutomationPeer,
                        IIterable_AutomationPeer, IIterator_AutomationPeer,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Automation.Peers.AutomationPeer>" )

DEFINE_XAML_COM_VECTOR( pann_list, IAutomationPeerAnnotation,
                        IVector_AutomationPeerAnnotation, IVectorView_AutomationPeerAnnotation,
                        IIterable_AutomationPeerAnnotation, IIterator_AutomationPeerAnnotation,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Automation.Peers.AutomationPeerAnnotation>" )

/* ============================================================================
 * AutomationProperties Attached DependencyProperties
 * ============================================================================ */
static IDependencyProperty *dp_ap_accelerator_key;
static IDependencyProperty *dp_ap_access_key;
static IDependencyProperty *dp_ap_automation_id;
static IDependencyProperty *dp_ap_help_text;
static IDependencyProperty *dp_ap_is_required_for_form;
static IDependencyProperty *dp_ap_item_status;
static IDependencyProperty *dp_ap_item_type;
static IDependencyProperty *dp_ap_labeled_by;
static IDependencyProperty *dp_ap_name;
static IDependencyProperty *dp_ap_live_setting;
static IDependencyProperty *dp_ap_accessibility_view;
static IDependencyProperty *dp_ap_controlled_peers;
static IDependencyProperty *dp_ap_position_in_set;
static IDependencyProperty *dp_ap_size_of_set;
static IDependencyProperty *dp_ap_level;
static IDependencyProperty *dp_ap_annotations;
static IDependencyProperty *dp_ap_landmark_type;
static IDependencyProperty *dp_ap_localized_landmark_type;
static IDependencyProperty *dp_ap_is_peripheral;
static IDependencyProperty *dp_ap_is_data_valid_for_form;
static IDependencyProperty *dp_ap_full_description;
static IDependencyProperty *dp_ap_localized_control_type;
static IDependencyProperty *dp_ap_described_by;
static IDependencyProperty *dp_ap_flows_to;
static IDependencyProperty *dp_ap_flows_from;
static IDependencyProperty *dp_ap_culture;
static IDependencyProperty *dp_ap_heading_level;
static IDependencyProperty *dp_ap_is_dialog;
static IDependencyProperty *dp_ap_control_type;

/* Helper functions for attached AutomationProperties get/set */
static HRESULT ap_get_hstring( IDependencyObject *elem, IDependencyProperty *dp, HSTRING *out )
{
    struct xaml_object *obj;
    IInspectable *val = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!elem || !dp) return S_OK;
    obj = xaml_object_from_inspectable( (IInspectable *)elem );
    if (!obj) return S_OK;
    hr = xaml_object_get_value( obj, dp, &val );
    if (SUCCEEDED( hr ) && val)
    {
        xaml_unbox_string( val, out );
        IInspectable_Release( val );
    }
    return S_OK;
}

static HRESULT ap_set_hstring( IDependencyObject *elem, IDependencyProperty *dp, HSTRING value )
{
    struct xaml_object *obj;
    IInspectable *boxed = NULL;
    HRESULT hr;

    if (!elem || !dp) return E_INVALIDARG;
    obj = xaml_object_from_inspectable( (IInspectable *)elem );
    if (!obj) return S_OK;
    hr = xaml_box_hstring( value, &boxed );
    if (FAILED( hr )) return hr;
    hr = xaml_object_set_value( obj, dp, boxed );
    IInspectable_Release( boxed );
    return hr;
}

static HRESULT ap_get_bool( IDependencyObject *elem, IDependencyProperty *dp, boolean def_val, boolean *out )
{
    struct xaml_object *obj;
    IInspectable *val = NULL;

    if (!out) return E_POINTER;
    *out = def_val;
    if (!elem || !dp) return S_OK;
    obj = xaml_object_from_inspectable( (IInspectable *)elem );
    if (!obj) return S_OK;
    if (SUCCEEDED( xaml_object_get_value( obj, dp, &val ) ) && val)
    {
        xaml_unbox_boolean( val, out );
        IInspectable_Release( val );
    }
    return S_OK;
}

static HRESULT ap_set_bool( IDependencyObject *elem, IDependencyProperty *dp, boolean value )
{
    struct xaml_object *obj;
    IInspectable *boxed = NULL;
    HRESULT hr;

    if (!elem || !dp) return E_INVALIDARG;
    obj = xaml_object_from_inspectable( (IInspectable *)elem );
    if (!obj) return S_OK;
    hr = xaml_box_boolean( value, &boxed );
    if (FAILED( hr )) return hr;
    hr = xaml_object_set_value( obj, dp, boxed );
    IInspectable_Release( boxed );
    return hr;
}

static HRESULT ap_get_int32( IDependencyObject *elem, IDependencyProperty *dp, INT32 def_val, INT32 *out )
{
    struct xaml_object *obj;
    IInspectable *val = NULL;

    if (!out) return E_POINTER;
    *out = def_val;
    if (!elem || !dp) return S_OK;
    obj = xaml_object_from_inspectable( (IInspectable *)elem );
    if (!obj) return S_OK;
    if (SUCCEEDED( xaml_object_get_value( obj, dp, &val ) ) && val)
    {
        xaml_unbox_int32( val, out );
        IInspectable_Release( val );
    }
    return S_OK;
}

static HRESULT ap_set_int32( IDependencyObject *elem, IDependencyProperty *dp, INT32 value )
{
    struct xaml_object *obj;
    IInspectable *boxed = NULL;
    HRESULT hr;

    if (!elem || !dp) return E_INVALIDARG;
    obj = xaml_object_from_inspectable( (IInspectable *)elem );
    if (!obj) return S_OK;
    hr = xaml_box_int32( value, &boxed );
    if (FAILED( hr )) return hr;
    hr = xaml_object_set_value( obj, dp, boxed );
    IInspectable_Release( boxed );
    return hr;
}

/* ============================================================================
 * AutomationProperty
 * ============================================================================ */
struct xaml_automation_property
{
    IAutomationProperty IAutomationProperty_iface;
    LONG ref;
    UINT32 id;
};

static inline struct xaml_automation_property *aprop_from_iface( IAutomationProperty *i )
{
    return CONTAINING_RECORD( i, struct xaml_automation_property, IAutomationProperty_iface );
}

static HRESULT WINAPI aprop_QueryInterface( IAutomationProperty *iface, REFIID riid, void **out )
{
    struct xaml_automation_property *impl = aprop_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IAutomationProperty ))
    {
        *out = &impl->IAutomationProperty_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI aprop_AddRef( IAutomationProperty *iface )
{
    return InterlockedIncrement( &aprop_from_iface( iface )->ref );
}

static ULONG WINAPI aprop_Release( IAutomationProperty *iface )
{
    struct xaml_automation_property *impl = aprop_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI aprop_GetIids( IAutomationProperty *iface, ULONG *c, IID **iids )
{
    if (!c || !iids) return E_POINTER;
    *c = 0; *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI aprop_GetRuntimeClassName( IAutomationProperty *iface, HSTRING *name )
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Automation.AutomationProperty";
    if (!name) return E_POINTER;
    return WindowsCreateString( cls, ARRAY_SIZE( cls ) - 1, name );
}

static HRESULT WINAPI aprop_GetTrustLevel( IAutomationProperty *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static const IAutomationPropertyVtbl aprop_vtbl =
{
    aprop_QueryInterface, aprop_AddRef, aprop_Release,
    aprop_GetIids, aprop_GetRuntimeClassName, aprop_GetTrustLevel
};

static HRESULT xaml_automation_property_create( UINT32 id, IAutomationProperty **out )
{
    struct xaml_automation_property *p;
    if (!out) return E_POINTER;
    p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    p->IAutomationProperty_iface.lpVtbl = &aprop_vtbl;
    p->ref = 1;
    p->id = id;
    *out = &p->IAutomationProperty_iface;
    return S_OK;
}

static HRESULT WINAPI aprop_factory_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static HRESULT WINAPI aprop_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    IAutomationProperty *p = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    hr = xaml_automation_property_create( 0, &p );
    *out = (IInspectable *)p;
    return hr;
}

static const IActivationFactoryVtbl aprop_factory_vtbl =
{
    aprop_factory_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel,
    aprop_factory_ActivateInstance
};
static IActivationFactory aprop_factory = { &aprop_factory_vtbl };

/* ============================================================================
 * IRawElementProviderSimple (wraps an IAutomationPeer* for ProviderFromPeer /
 * PeerFromProvider round-tripping)
 * ============================================================================ */
struct xaml_raw_provider
{
    IIRawElementProviderSimple IIRawElementProviderSimple_iface;
    LONG ref;
    IAutomationPeer *peer;
};

static inline struct xaml_raw_provider *rawp_from_iface( IIRawElementProviderSimple *i )
{
    return CONTAINING_RECORD( i, struct xaml_raw_provider, IIRawElementProviderSimple_iface );
}

static HRESULT WINAPI rawp_QueryInterface( IIRawElementProviderSimple *iface, REFIID riid, void **out )
{
    struct xaml_raw_provider *impl = rawp_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IIRawElementProviderSimple ))
    {
        *out = &impl->IIRawElementProviderSimple_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rawp_AddRef( IIRawElementProviderSimple *iface )
{
    return InterlockedIncrement( &rawp_from_iface( iface )->ref );
}

static ULONG WINAPI rawp_Release( IIRawElementProviderSimple *iface )
{
    struct xaml_raw_provider *impl = rawp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->peer) IAutomationPeer_Release( impl->peer );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI rawp_GetIids( IIRawElementProviderSimple *iface, ULONG *c, IID **iids )
{
    if (!c || !iids) return E_POINTER;
    *c = 0; *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI rawp_GetRuntimeClassName( IIRawElementProviderSimple *iface, HSTRING *name )
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Automation.Provider.IRawElementProviderSimple";
    if (!name) return E_POINTER;
    return WindowsCreateString( cls, ARRAY_SIZE( cls ) - 1, name );
}

static HRESULT WINAPI rawp_GetTrustLevel( IIRawElementProviderSimple *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static const IIRawElementProviderSimpleVtbl rawp_vtbl =
{
    rawp_QueryInterface, rawp_AddRef, rawp_Release,
    rawp_GetIids, rawp_GetRuntimeClassName, rawp_GetTrustLevel
};

static HRESULT xaml_raw_provider_create( IAutomationPeer *peer, IIRawElementProviderSimple **out )
{
    struct xaml_raw_provider *rp;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!peer) return S_OK;
    rp = calloc( 1, sizeof(*rp) );
    if (!rp) return E_OUTOFMEMORY;
    rp->IIRawElementProviderSimple_iface.lpVtbl = &rawp_vtbl;
    rp->ref = 1;
    rp->peer = peer;
    IAutomationPeer_AddRef( peer );
    *out = &rp->IIRawElementProviderSimple_iface;
    return S_OK;
}

static HRESULT xaml_raw_provider_get_peer( IIRawElementProviderSimple *provider, IAutomationPeer **out )
{
    struct xaml_raw_provider *rp;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!provider || provider->lpVtbl != &rawp_vtbl) return S_OK;
    rp = rawp_from_iface( provider );
    if (rp->peer)
    {
        *out = rp->peer;
        IAutomationPeer_AddRef( rp->peer );
    }
    return S_OK;
}

/* ============================================================================
 * AutomationAnnotation
 * ============================================================================ */
struct xaml_automation_annotation
{
    struct xaml_object obj;
    IAutomationAnnotation IAutomationAnnotation_iface;
    AnnotationType type;
    IUIElement *element;
};

DEFINE_XAML_IINSPECTABLE( aann, IAutomationAnnotation, struct xaml_automation_annotation, &impl->obj )

static HRESULT WINAPI aann_get_Type( IAutomationAnnotation *iface, AnnotationType *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_IAutomationAnnotation( iface )->type;
    return S_OK;
}

static HRESULT WINAPI aann_put_Type( IAutomationAnnotation *iface, AnnotationType val )
{
    impl_from_IAutomationAnnotation( iface )->type = val;
    return S_OK;
}

static HRESULT WINAPI aann_get_Element( IAutomationAnnotation *iface, IUIElement **val )
{
    struct xaml_automation_annotation *impl = impl_from_IAutomationAnnotation( iface );
    if (!val) return E_POINTER;
    *val = impl->element;
    if (*val) IUIElement_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI aann_put_Element( IAutomationAnnotation *iface, IUIElement *val )
{
    struct xaml_automation_annotation *impl = impl_from_IAutomationAnnotation( iface );
    if (impl->element) IUIElement_Release( impl->element );
    impl->element = val;
    if (val) IUIElement_AddRef( val );
    return S_OK;
}

static const IAutomationAnnotationVtbl aann_vtbl =
{
    aann_QueryInterface, aann_AddRef, aann_Release,
    aann_GetIids, aann_GetRuntimeClassName, aann_GetTrustLevel,
    aann_get_Type, aann_put_Type, aann_get_Element, aann_put_Element
};

static HRESULT aann_qi( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_automation_annotation *impl = CONTAINING_RECORD( obj, struct xaml_automation_annotation, obj );
    if (IsEqualGUID( riid, &IID_IAutomationAnnotation )) { *out = &impl->IAutomationAnnotation_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void aann_destroy( struct xaml_object *obj )
{
    struct xaml_automation_annotation *impl = CONTAINING_RECORD( obj, struct xaml_automation_annotation, obj );
    if (impl->element) IUIElement_Release( impl->element );
}

static const struct xaml_vtable_hooks aann_hooks = { &xaml_dependency_object_hooks, aann_qi, aann_destroy };

static HRESULT WINAPI aann_factory_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static HRESULT WINAPI aann_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    struct xaml_automation_annotation *impl;
    if (!out) return E_POINTER;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    xaml_object_init( &impl->obj, XAML_CLASS_AUTOMATION_ANNOTATION,
                      L"Windows.UI.Xaml.Automation.AutomationAnnotation", &aann_hooks, NULL );
    impl->IAutomationAnnotation_iface.lpVtbl = &aann_vtbl;
    impl->type = AnnotationType_Unknown;
    *out = (IInspectable *)&impl->IAutomationAnnotation_iface;
    return S_OK;
}

static const IActivationFactoryVtbl aann_factory_vtbl =
{
    aann_factory_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel,
    aann_factory_ActivateInstance
};
static IActivationFactory aann_factory = { &aann_factory_vtbl };

/* ============================================================================
 * AutomationPeerAnnotation
 * ============================================================================ */
struct xaml_peer_annotation
{
    struct xaml_object obj;
    IAutomationPeerAnnotation IAutomationPeerAnnotation_iface;
    AnnotationType type;
    IAutomationPeer *peer;
};

DEFINE_XAML_IINSPECTABLE( pann, IAutomationPeerAnnotation, struct xaml_peer_annotation, &impl->obj )

static HRESULT WINAPI pann_get_Type( IAutomationPeerAnnotation *iface, AnnotationType *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_IAutomationPeerAnnotation( iface )->type;
    return S_OK;
}

static HRESULT WINAPI pann_put_Type( IAutomationPeerAnnotation *iface, AnnotationType val )
{
    impl_from_IAutomationPeerAnnotation( iface )->type = val;
    return S_OK;
}

static HRESULT WINAPI pann_get_Peer( IAutomationPeerAnnotation *iface, IAutomationPeer **val )
{
    struct xaml_peer_annotation *impl = impl_from_IAutomationPeerAnnotation( iface );
    if (!val) return E_POINTER;
    *val = impl->peer;
    if (*val) IAutomationPeer_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI pann_put_Peer( IAutomationPeerAnnotation *iface, IAutomationPeer *val )
{
    struct xaml_peer_annotation *impl = impl_from_IAutomationPeerAnnotation( iface );
    if (impl->peer) IAutomationPeer_Release( impl->peer );
    impl->peer = val;
    if (val) IAutomationPeer_AddRef( val );
    return S_OK;
}

static const IAutomationPeerAnnotationVtbl pann_vtbl =
{
    pann_QueryInterface, pann_AddRef, pann_Release,
    pann_GetIids, pann_GetRuntimeClassName, pann_GetTrustLevel,
    pann_get_Type, pann_put_Type, pann_get_Peer, pann_put_Peer
};

static HRESULT pann_qi( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_peer_annotation *impl = CONTAINING_RECORD( obj, struct xaml_peer_annotation, obj );
    if (IsEqualGUID( riid, &IID_IAutomationPeerAnnotation )) { *out = &impl->IAutomationPeerAnnotation_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void pann_destroy( struct xaml_object *obj )
{
    struct xaml_peer_annotation *impl = CONTAINING_RECORD( obj, struct xaml_peer_annotation, obj );
    if (impl->peer) IAutomationPeer_Release( impl->peer );
}

static const struct xaml_vtable_hooks pann_hooks = { &xaml_dependency_object_hooks, pann_qi, pann_destroy };

static HRESULT WINAPI pann_factory_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static HRESULT WINAPI pann_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    struct xaml_peer_annotation *impl;
    if (!out) return E_POINTER;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    xaml_object_init( &impl->obj, XAML_CLASS_AUTOMATION_PEER_ANNOTATION,
                      L"Windows.UI.Xaml.Automation.Peers.AutomationPeerAnnotation", &pann_hooks, NULL );
    impl->IAutomationPeerAnnotation_iface.lpVtbl = &pann_vtbl;
    impl->type = AnnotationType_Unknown;
    *out = (IInspectable *)&impl->IAutomationPeerAnnotation_iface;
    return S_OK;
}

static const IActivationFactoryVtbl pann_factory_vtbl =
{
    pann_factory_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel,
    pann_factory_ActivateInstance
};
static IActivationFactory pann_factory = { &pann_factory_vtbl };

/* ============================================================================
 * AutomationProperties Statics (Statics 1..9)
 * ============================================================================ */
struct automation_props_factory
{
    IActivationFactory IActivationFactory_iface;
    IAutomationPropertiesStatics Statics_iface;
    IAutomationPropertiesStatics2 Statics2_iface;
    IAutomationPropertiesStatics3 Statics3_iface;
    IAutomationPropertiesStatics4 Statics4_iface;
    IAutomationPropertiesStatics5 Statics5_iface;
    IAutomationPropertiesStatics6 Statics6_iface;
    IAutomationPropertiesStatics7 Statics7_iface;
    IAutomationPropertiesStatics8 Statics8_iface;
    IAutomationPropertiesStatics9 Statics9_iface;
};

static struct automation_props_factory ap_factory;

static HRESULT WINAPI ap_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &ap_factory.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics )) { *out = &ap_factory.Statics_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics2 )) { *out = &ap_factory.Statics2_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics3 )) { *out = &ap_factory.Statics3_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics4 )) { *out = &ap_factory.Statics4_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics5 )) { *out = &ap_factory.Statics5_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics6 )) { *out = &ap_factory.Statics6_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics7 )) { *out = &ap_factory.Statics7_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics8 )) { *out = &ap_factory.Statics8_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPropertiesStatics9 )) { *out = &ap_factory.Statics9_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static const IActivationFactoryVtbl ap_af_vtbl =
{
    ap_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel,
    xaml_static_factory_ActivateInstance_notimpl
};

/* IAutomationPropertiesStatics */
DEFINE_IINSPECTABLE_( ap_s1, IAutomationPropertiesStatics, struct automation_props_factory,
                      ap_from_s1, Statics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s1_get_AcceleratorKeyProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_accelerator_key, v ); }
static HRESULT WINAPI ap_s1_GetAcceleratorKey( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_accelerator_key, r ); }
static HRESULT WINAPI ap_s1_SetAcceleratorKey( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_accelerator_key, v ); }
static HRESULT WINAPI ap_s1_get_AccessKeyProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_access_key, v ); }
static HRESULT WINAPI ap_s1_GetAccessKey( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_access_key, r ); }
static HRESULT WINAPI ap_s1_SetAccessKey( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_access_key, v ); }
static HRESULT WINAPI ap_s1_get_AutomationIdProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_automation_id, v ); }
static HRESULT WINAPI ap_s1_GetAutomationId( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_automation_id, r ); }
static HRESULT WINAPI ap_s1_SetAutomationId( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_automation_id, v ); }
static HRESULT WINAPI ap_s1_get_HelpTextProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_help_text, v ); }
static HRESULT WINAPI ap_s1_GetHelpText( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_help_text, r ); }
static HRESULT WINAPI ap_s1_SetHelpText( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_help_text, v ); }
static HRESULT WINAPI ap_s1_get_IsRequiredForFormProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_is_required_for_form, v ); }
static HRESULT WINAPI ap_s1_GetIsRequiredForForm( IAutomationPropertiesStatics *i, IDependencyObject *e, boolean *r ) { return ap_get_bool( e, dp_ap_is_required_for_form, FALSE, r ); }
static HRESULT WINAPI ap_s1_SetIsRequiredForForm( IAutomationPropertiesStatics *i, IDependencyObject *e, boolean v ) { return ap_set_bool( e, dp_ap_is_required_for_form, v ); }
static HRESULT WINAPI ap_s1_get_ItemStatusProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_item_status, v ); }
static HRESULT WINAPI ap_s1_GetItemStatus( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_item_status, r ); }
static HRESULT WINAPI ap_s1_SetItemStatus( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_item_status, v ); }
static HRESULT WINAPI ap_s1_get_ItemTypeProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_item_type, v ); }
static HRESULT WINAPI ap_s1_GetItemType( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_item_type, r ); }
static HRESULT WINAPI ap_s1_SetItemType( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_item_type, v ); }
static HRESULT WINAPI ap_s1_get_LabeledByProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_labeled_by, v ); }

static HRESULT WINAPI ap_s1_GetLabeledBy( IAutomationPropertiesStatics *i, IDependencyObject *e, IUIElement **r )
{
    struct xaml_object *obj;
    IInspectable *val = NULL;
    if (!r) return E_POINTER;
    *r = NULL;
    if (!e || !dp_ap_labeled_by) return S_OK;
    obj = xaml_object_from_inspectable( (IInspectable *)e );
    if (!obj) return S_OK;
    if (SUCCEEDED( xaml_object_get_value( obj, dp_ap_labeled_by, &val ) ) && val)
    {
        IInspectable_QueryInterface( val, &IID_IUIElement, (void **)r );
        IInspectable_Release( val );
    }
    return S_OK;
}

static HRESULT WINAPI ap_s1_SetLabeledBy( IAutomationPropertiesStatics *i, IDependencyObject *e, IUIElement *v )
{
    struct xaml_object *obj;
    if (!e || !dp_ap_labeled_by) return E_INVALIDARG;
    obj = xaml_object_from_inspectable( (IInspectable *)e );
    if (!obj) return S_OK;
    return xaml_object_set_value( obj, dp_ap_labeled_by, (IInspectable *)v );
}

static HRESULT WINAPI ap_s1_get_NameProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_name, v ); }
static HRESULT WINAPI ap_s1_GetName( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_name, r ); }
static HRESULT WINAPI ap_s1_SetName( IAutomationPropertiesStatics *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_name, v ); }
static HRESULT WINAPI ap_s1_get_LiveSettingProperty( IAutomationPropertiesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_live_setting, v ); }

static HRESULT WINAPI ap_s1_GetLiveSetting( IAutomationPropertiesStatics *i, IDependencyObject *e, AutomationLiveSetting *r )
{
    INT32 v = AutomationLiveSetting_Off;
    if (!r) return E_POINTER;
    ap_get_int32( e, dp_ap_live_setting, AutomationLiveSetting_Off, &v );
    *r = (AutomationLiveSetting)v;
    return S_OK;
}

static HRESULT WINAPI ap_s1_SetLiveSetting( IAutomationPropertiesStatics *i, IDependencyObject *e, AutomationLiveSetting v )
{
    return ap_set_int32( e, dp_ap_live_setting, (INT32)v );
}

static const IAutomationPropertiesStaticsVtbl ap_s1_vtbl =
{
    ap_s1_QueryInterface, ap_s1_AddRef, ap_s1_Release,
    ap_s1_GetIids, ap_s1_GetRuntimeClassName, ap_s1_GetTrustLevel,
    ap_s1_get_AcceleratorKeyProperty, ap_s1_GetAcceleratorKey, ap_s1_SetAcceleratorKey,
    ap_s1_get_AccessKeyProperty, ap_s1_GetAccessKey, ap_s1_SetAccessKey,
    ap_s1_get_AutomationIdProperty, ap_s1_GetAutomationId, ap_s1_SetAutomationId,
    ap_s1_get_HelpTextProperty, ap_s1_GetHelpText, ap_s1_SetHelpText,
    ap_s1_get_IsRequiredForFormProperty, ap_s1_GetIsRequiredForForm, ap_s1_SetIsRequiredForForm,
    ap_s1_get_ItemStatusProperty, ap_s1_GetItemStatus, ap_s1_SetItemStatus,
    ap_s1_get_ItemTypeProperty, ap_s1_GetItemType, ap_s1_SetItemType,
    ap_s1_get_LabeledByProperty, ap_s1_GetLabeledBy, ap_s1_SetLabeledBy,
    ap_s1_get_NameProperty, ap_s1_GetName, ap_s1_SetName,
    ap_s1_get_LiveSettingProperty, ap_s1_GetLiveSetting, ap_s1_SetLiveSetting
};

/* IAutomationPropertiesStatics2 */
DEFINE_IINSPECTABLE_( ap_s2, IAutomationPropertiesStatics2, struct automation_props_factory,
                      ap_from_s2, Statics2_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s2_get_AccessibilityViewProperty( IAutomationPropertiesStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_accessibility_view, v ); }

static HRESULT WINAPI ap_s2_GetAccessibilityView( IAutomationPropertiesStatics2 *i, IDependencyObject *e, AccessibilityView *r )
{
    INT32 v = AccessibilityView_Content;
    if (!r) return E_POINTER;
    ap_get_int32( e, dp_ap_accessibility_view, AccessibilityView_Content, &v );
    *r = (AccessibilityView)v;
    return S_OK;
}

static HRESULT WINAPI ap_s2_SetAccessibilityView( IAutomationPropertiesStatics2 *i, IDependencyObject *e, AccessibilityView v )
{
    return ap_set_int32( e, dp_ap_accessibility_view, (INT32)v );
}

static HRESULT WINAPI ap_s2_get_ControlledPeersProperty( IAutomationPropertiesStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_controlled_peers, v ); }

static HRESULT WINAPI ap_s2_GetControlledPeers( IAutomationPropertiesStatics2 *i, IDependencyObject *e, IVector_UIElement **r )
{
    struct xaml_object *obj;
    IInspectable *val = NULL;
    IVector_UIElement *vec = NULL;
    HRESULT hr;

    if (!r) return E_POINTER;
    *r = NULL;
    if (!e || !dp_ap_controlled_peers) return xaml_media_create_uielement_vector( r );
    obj = xaml_object_from_inspectable( (IInspectable *)e );
    if (!obj) return xaml_media_create_uielement_vector( r );
    if (SUCCEEDED( xaml_object_get_value( obj, dp_ap_controlled_peers, &val ) ) && val)
    {
        hr = IInspectable_QueryInterface( val, &IID_IVector_UIElement, (void **)r );
        IInspectable_Release( val );
        if (SUCCEEDED( hr )) return S_OK;
    }
    hr = xaml_media_create_uielement_vector( &vec );
    if (FAILED( hr )) return hr;
    xaml_object_set_value( obj, dp_ap_controlled_peers, (IInspectable *)vec );
    *r = vec;
    return S_OK;
}

static const IAutomationPropertiesStatics2Vtbl ap_s2_vtbl =
{
    ap_s2_QueryInterface, ap_s2_AddRef, ap_s2_Release,
    ap_s2_GetIids, ap_s2_GetRuntimeClassName, ap_s2_GetTrustLevel,
    ap_s2_get_AccessibilityViewProperty, ap_s2_GetAccessibilityView, ap_s2_SetAccessibilityView,
    ap_s2_get_ControlledPeersProperty, ap_s2_GetControlledPeers
};

/* IAutomationPropertiesStatics3 */
DEFINE_IINSPECTABLE_( ap_s3, IAutomationPropertiesStatics3, struct automation_props_factory,
                      ap_from_s3, Statics3_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s3_get_PositionInSetProperty( IAutomationPropertiesStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_position_in_set, v ); }
static HRESULT WINAPI ap_s3_GetPositionInSet( IAutomationPropertiesStatics3 *i, IDependencyObject *e, INT32 *r ) { return ap_get_int32( e, dp_ap_position_in_set, -1, r ); }
static HRESULT WINAPI ap_s3_SetPositionInSet( IAutomationPropertiesStatics3 *i, IDependencyObject *e, INT32 v ) { return ap_set_int32( e, dp_ap_position_in_set, v ); }
static HRESULT WINAPI ap_s3_get_SizeOfSetProperty( IAutomationPropertiesStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_size_of_set, v ); }
static HRESULT WINAPI ap_s3_GetSizeOfSet( IAutomationPropertiesStatics3 *i, IDependencyObject *e, INT32 *r ) { return ap_get_int32( e, dp_ap_size_of_set, -1, r ); }
static HRESULT WINAPI ap_s3_SetSizeOfSet( IAutomationPropertiesStatics3 *i, IDependencyObject *e, INT32 v ) { return ap_set_int32( e, dp_ap_size_of_set, v ); }
static HRESULT WINAPI ap_s3_get_LevelProperty( IAutomationPropertiesStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_level, v ); }
static HRESULT WINAPI ap_s3_GetLevel( IAutomationPropertiesStatics3 *i, IDependencyObject *e, INT32 *r ) { return ap_get_int32( e, dp_ap_level, -1, r ); }
static HRESULT WINAPI ap_s3_SetLevel( IAutomationPropertiesStatics3 *i, IDependencyObject *e, INT32 v ) { return ap_set_int32( e, dp_ap_level, v ); }
static HRESULT WINAPI ap_s3_get_AnnotationsProperty( IAutomationPropertiesStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_annotations, v ); }

static HRESULT WINAPI ap_s3_GetAnnotations( IAutomationPropertiesStatics3 *i, IDependencyObject *e, IVector_AutomationAnnotation **r )
{
    struct xaml_object *obj;
    IInspectable *val = NULL;
    IVector_AutomationAnnotation *vec = NULL;
    HRESULT hr;

    if (!r) return E_POINTER;
    *r = NULL;
    if (!e || !dp_ap_annotations) return ann_list_create( r );
    obj = xaml_object_from_inspectable( (IInspectable *)e );
    if (!obj) return ann_list_create( r );
    if (SUCCEEDED( xaml_object_get_value( obj, dp_ap_annotations, &val ) ) && val)
    {
        hr = IInspectable_QueryInterface( val, &IID_IVector_AutomationAnnotation, (void **)r );
        IInspectable_Release( val );
        if (SUCCEEDED( hr )) return S_OK;
    }
    hr = ann_list_create( &vec );
    if (FAILED( hr )) return hr;
    xaml_object_set_value( obj, dp_ap_annotations, (IInspectable *)vec );
    *r = vec;
    return S_OK;
}

static const IAutomationPropertiesStatics3Vtbl ap_s3_vtbl =
{
    ap_s3_QueryInterface, ap_s3_AddRef, ap_s3_Release,
    ap_s3_GetIids, ap_s3_GetRuntimeClassName, ap_s3_GetTrustLevel,
    ap_s3_get_PositionInSetProperty, ap_s3_GetPositionInSet, ap_s3_SetPositionInSet,
    ap_s3_get_SizeOfSetProperty, ap_s3_GetSizeOfSet, ap_s3_SetSizeOfSet,
    ap_s3_get_LevelProperty, ap_s3_GetLevel, ap_s3_SetLevel,
    ap_s3_get_AnnotationsProperty, ap_s3_GetAnnotations
};

/* IAutomationPropertiesStatics4 */
DEFINE_IINSPECTABLE_( ap_s4, IAutomationPropertiesStatics4, struct automation_props_factory,
                      ap_from_s4, Statics4_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s4_get_LandmarkTypeProperty( IAutomationPropertiesStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_landmark_type, v ); }

static HRESULT WINAPI ap_s4_GetLandmarkType( IAutomationPropertiesStatics4 *i, IDependencyObject *e, AutomationLandmarkType *r )
{
    INT32 v = AutomationLandmarkType_None;
    if (!r) return E_POINTER;
    ap_get_int32( e, dp_ap_landmark_type, AutomationLandmarkType_None, &v );
    *r = (AutomationLandmarkType)v;
    return S_OK;
}

static HRESULT WINAPI ap_s4_SetLandmarkType( IAutomationPropertiesStatics4 *i, IDependencyObject *e, AutomationLandmarkType v )
{
    return ap_set_int32( e, dp_ap_landmark_type, (INT32)v );
}

static HRESULT WINAPI ap_s4_get_LocalizedLandmarkTypeProperty( IAutomationPropertiesStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_localized_landmark_type, v ); }
static HRESULT WINAPI ap_s4_GetLocalizedLandmarkType( IAutomationPropertiesStatics4 *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_localized_landmark_type, r ); }
static HRESULT WINAPI ap_s4_SetLocalizedLandmarkType( IAutomationPropertiesStatics4 *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_localized_landmark_type, v ); }

static const IAutomationPropertiesStatics4Vtbl ap_s4_vtbl =
{
    ap_s4_QueryInterface, ap_s4_AddRef, ap_s4_Release,
    ap_s4_GetIids, ap_s4_GetRuntimeClassName, ap_s4_GetTrustLevel,
    ap_s4_get_LandmarkTypeProperty, ap_s4_GetLandmarkType, ap_s4_SetLandmarkType,
    ap_s4_get_LocalizedLandmarkTypeProperty, ap_s4_GetLocalizedLandmarkType, ap_s4_SetLocalizedLandmarkType
};

/* IAutomationPropertiesStatics5 */
DEFINE_IINSPECTABLE_( ap_s5, IAutomationPropertiesStatics5, struct automation_props_factory,
                      ap_from_s5, Statics5_iface, &impl->IActivationFactory_iface )

static HRESULT ap_get_depobj_vec( IDependencyObject *e, IDependencyProperty *dp, IVector_DependencyObject **r )
{
    struct xaml_object *obj;
    IInspectable *val = NULL;
    IVector_DependencyObject *vec = NULL;
    HRESULT hr;

    if (!r) return E_POINTER;
    *r = NULL;
    if (!e || !dp) return xaml_media_create_depobj_vector( r );
    obj = xaml_object_from_inspectable( (IInspectable *)e );
    if (!obj) return xaml_media_create_depobj_vector( r );
    if (SUCCEEDED( xaml_object_get_value( obj, dp, &val ) ) && val)
    {
        hr = IInspectable_QueryInterface( val, &IID_IVector_DependencyObject, (void **)r );
        IInspectable_Release( val );
        if (SUCCEEDED( hr )) return S_OK;
    }
    hr = xaml_media_create_depobj_vector( &vec );
    if (FAILED( hr )) return hr;
    xaml_object_set_value( obj, dp, (IInspectable *)vec );
    *r = vec;
    return S_OK;
}

static HRESULT WINAPI ap_s5_get_IsPeripheralProperty( IAutomationPropertiesStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_is_peripheral, v ); }
static HRESULT WINAPI ap_s5_GetIsPeripheral( IAutomationPropertiesStatics5 *i, IDependencyObject *e, boolean *r ) { return ap_get_bool( e, dp_ap_is_peripheral, FALSE, r ); }
static HRESULT WINAPI ap_s5_SetIsPeripheral( IAutomationPropertiesStatics5 *i, IDependencyObject *e, boolean v ) { return ap_set_bool( e, dp_ap_is_peripheral, v ); }
static HRESULT WINAPI ap_s5_get_IsDataValidForFormProperty( IAutomationPropertiesStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_is_data_valid_for_form, v ); }
static HRESULT WINAPI ap_s5_GetIsDataValidForForm( IAutomationPropertiesStatics5 *i, IDependencyObject *e, boolean *r ) { return ap_get_bool( e, dp_ap_is_data_valid_for_form, TRUE, r ); }
static HRESULT WINAPI ap_s5_SetIsDataValidForForm( IAutomationPropertiesStatics5 *i, IDependencyObject *e, boolean v ) { return ap_set_bool( e, dp_ap_is_data_valid_for_form, v ); }
static HRESULT WINAPI ap_s5_get_FullDescriptionProperty( IAutomationPropertiesStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_full_description, v ); }
static HRESULT WINAPI ap_s5_GetFullDescription( IAutomationPropertiesStatics5 *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_full_description, r ); }
static HRESULT WINAPI ap_s5_SetFullDescription( IAutomationPropertiesStatics5 *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_full_description, v ); }
static HRESULT WINAPI ap_s5_get_LocalizedControlTypeProperty( IAutomationPropertiesStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_localized_control_type, v ); }
static HRESULT WINAPI ap_s5_GetLocalizedControlType( IAutomationPropertiesStatics5 *i, IDependencyObject *e, HSTRING *r ) { return ap_get_hstring( e, dp_ap_localized_control_type, r ); }
static HRESULT WINAPI ap_s5_SetLocalizedControlType( IAutomationPropertiesStatics5 *i, IDependencyObject *e, HSTRING v ) { return ap_set_hstring( e, dp_ap_localized_control_type, v ); }
static HRESULT WINAPI ap_s5_get_DescribedByProperty( IAutomationPropertiesStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_described_by, v ); }
static HRESULT WINAPI ap_s5_GetDescribedBy( IAutomationPropertiesStatics5 *i, IDependencyObject *e, IVector_DependencyObject **r ) { return ap_get_depobj_vec( e, dp_ap_described_by, r ); }
static HRESULT WINAPI ap_s5_get_FlowsToProperty( IAutomationPropertiesStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_flows_to, v ); }
static HRESULT WINAPI ap_s5_GetFlowsTo( IAutomationPropertiesStatics5 *i, IDependencyObject *e, IVector_DependencyObject **r ) { return ap_get_depobj_vec( e, dp_ap_flows_to, r ); }
static HRESULT WINAPI ap_s5_get_FlowsFromProperty( IAutomationPropertiesStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_flows_from, v ); }
static HRESULT WINAPI ap_s5_GetFlowsFrom( IAutomationPropertiesStatics5 *i, IDependencyObject *e, IVector_DependencyObject **r ) { return ap_get_depobj_vec( e, dp_ap_flows_from, r ); }

static const IAutomationPropertiesStatics5Vtbl ap_s5_vtbl =
{
    ap_s5_QueryInterface, ap_s5_AddRef, ap_s5_Release,
    ap_s5_GetIids, ap_s5_GetRuntimeClassName, ap_s5_GetTrustLevel,
    ap_s5_get_IsPeripheralProperty, ap_s5_GetIsPeripheral, ap_s5_SetIsPeripheral,
    ap_s5_get_IsDataValidForFormProperty, ap_s5_GetIsDataValidForForm, ap_s5_SetIsDataValidForForm,
    ap_s5_get_FullDescriptionProperty, ap_s5_GetFullDescription, ap_s5_SetFullDescription,
    ap_s5_get_LocalizedControlTypeProperty, ap_s5_GetLocalizedControlType, ap_s5_SetLocalizedControlType,
    ap_s5_get_DescribedByProperty, ap_s5_GetDescribedBy,
    ap_s5_get_FlowsToProperty, ap_s5_GetFlowsTo,
    ap_s5_get_FlowsFromProperty, ap_s5_GetFlowsFrom
};

/* IAutomationPropertiesStatics6 */
DEFINE_IINSPECTABLE_( ap_s6, IAutomationPropertiesStatics6, struct automation_props_factory,
                      ap_from_s6, Statics6_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s6_get_CultureProperty( IAutomationPropertiesStatics6 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_culture, v ); }
static HRESULT WINAPI ap_s6_GetCulture( IAutomationPropertiesStatics6 *i, IDependencyObject *e, INT32 *r ) { return ap_get_int32( e, dp_ap_culture, 0, r ); }
static HRESULT WINAPI ap_s6_SetCulture( IAutomationPropertiesStatics6 *i, IDependencyObject *e, INT32 v ) { return ap_set_int32( e, dp_ap_culture, v ); }

static const IAutomationPropertiesStatics6Vtbl ap_s6_vtbl =
{
    ap_s6_QueryInterface, ap_s6_AddRef, ap_s6_Release,
    ap_s6_GetIids, ap_s6_GetRuntimeClassName, ap_s6_GetTrustLevel,
    ap_s6_get_CultureProperty, ap_s6_GetCulture, ap_s6_SetCulture
};

/* IAutomationPropertiesStatics7 */
DEFINE_IINSPECTABLE_( ap_s7, IAutomationPropertiesStatics7, struct automation_props_factory,
                      ap_from_s7, Statics7_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s7_get_HeadingLevelProperty( IAutomationPropertiesStatics7 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_heading_level, v ); }

static HRESULT WINAPI ap_s7_GetHeadingLevel( IAutomationPropertiesStatics7 *i, IDependencyObject *e, AutomationHeadingLevel *r )
{
    INT32 v = AutomationHeadingLevel_None;
    if (!r) return E_POINTER;
    ap_get_int32( e, dp_ap_heading_level, AutomationHeadingLevel_None, &v );
    *r = (AutomationHeadingLevel)v;
    return S_OK;
}

static HRESULT WINAPI ap_s7_SetHeadingLevel( IAutomationPropertiesStatics7 *i, IDependencyObject *e, AutomationHeadingLevel v )
{
    return ap_set_int32( e, dp_ap_heading_level, (INT32)v );
}

static const IAutomationPropertiesStatics7Vtbl ap_s7_vtbl =
{
    ap_s7_QueryInterface, ap_s7_AddRef, ap_s7_Release,
    ap_s7_GetIids, ap_s7_GetRuntimeClassName, ap_s7_GetTrustLevel,
    ap_s7_get_HeadingLevelProperty, ap_s7_GetHeadingLevel, ap_s7_SetHeadingLevel
};

/* IAutomationPropertiesStatics8 */
DEFINE_IINSPECTABLE_( ap_s8, IAutomationPropertiesStatics8, struct automation_props_factory,
                      ap_from_s8, Statics8_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s8_get_IsDialogProperty( IAutomationPropertiesStatics8 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_is_dialog, v ); }
static HRESULT WINAPI ap_s8_GetIsDialog( IAutomationPropertiesStatics8 *i, IDependencyObject *e, boolean *r ) { return ap_get_bool( e, dp_ap_is_dialog, FALSE, r ); }
static HRESULT WINAPI ap_s8_SetIsDialog( IAutomationPropertiesStatics8 *i, IDependencyObject *e, boolean v ) { return ap_set_bool( e, dp_ap_is_dialog, v ); }

static const IAutomationPropertiesStatics8Vtbl ap_s8_vtbl =
{
    ap_s8_QueryInterface, ap_s8_AddRef, ap_s8_Release,
    ap_s8_GetIids, ap_s8_GetRuntimeClassName, ap_s8_GetTrustLevel,
    ap_s8_get_IsDialogProperty, ap_s8_GetIsDialog, ap_s8_SetIsDialog
};

/* IAutomationPropertiesStatics9 */
DEFINE_IINSPECTABLE_( ap_s9, IAutomationPropertiesStatics9, struct automation_props_factory,
                      ap_from_s9, Statics9_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI ap_s9_get_AutomationControlTypeProperty( IAutomationPropertiesStatics9 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ap_control_type, v ); }

static HRESULT WINAPI ap_s9_GetAutomationControlType( IAutomationPropertiesStatics9 *i, IUIElement *e, AutomationControlType *r )
{
    INT32 v = AutomationControlType_Custom;
    if (!r) return E_POINTER;
    ap_get_int32( (IDependencyObject *)e, dp_ap_control_type, AutomationControlType_Custom, &v );
    *r = (AutomationControlType)v;
    return S_OK;
}

static HRESULT WINAPI ap_s9_SetAutomationControlType( IAutomationPropertiesStatics9 *i, IUIElement *e, AutomationControlType v )
{
    return ap_set_int32( (IDependencyObject *)e, dp_ap_control_type, (INT32)v );
}

static const IAutomationPropertiesStatics9Vtbl ap_s9_vtbl =
{
    ap_s9_QueryInterface, ap_s9_AddRef, ap_s9_Release,
    ap_s9_GetIids, ap_s9_GetRuntimeClassName, ap_s9_GetTrustLevel,
    ap_s9_get_AutomationControlTypeProperty, ap_s9_GetAutomationControlType, ap_s9_SetAutomationControlType
};

static struct automation_props_factory ap_factory =
{
    { &ap_af_vtbl },
    { &ap_s1_vtbl },
    { &ap_s2_vtbl },
    { &ap_s3_vtbl },
    { &ap_s4_vtbl },
    { &ap_s5_vtbl },
    { &ap_s6_vtbl },
    { &ap_s7_vtbl },
    { &ap_s8_vtbl },
    { &ap_s9_vtbl },
};

/* ============================================================================
 * Composable AutomationPeer Hierarchy
 *   AutomationPeer
 *   ├─ FrameworkElementAutomationPeer
 *   │   ├─ ButtonBaseAutomationPeer
 *   │   │   └─ ButtonAutomationPeer (+ IInvokeProvider)
 *   │   ├─ ItemsControlAutomationPeer (+ IItemsControlAutomationPeer2/Overrides2, IItemContainerProvider)
 *   │   │   └─ SelectorAutomationPeer (+ ISelectionProvider)
 *   │   │       └─ ListViewBaseAutomationPeer (+ IDropTargetProvider)
 *   │   │           └─ ListViewAutomationPeer
 *   │   ├─ ListViewItemAutomationPeer
 *   │   ├─ GridViewItemAutomationPeer
 *   │   └─ RangeBaseAutomationPeer (+ IRangeValueProvider)
 *   │       └─ SliderAutomationPeer
 *   └─ ItemAutomationPeer (+ IVirtualizedItemProvider)
 * ============================================================================ */
#define PEER_IFACE_FE               (1u << 0)
#define PEER_IFACE_BUTTON_BASE      (1u << 1)
#define PEER_IFACE_BUTTON           (1u << 2)
#define PEER_IFACE_ITEMS_CONTROL    (1u << 3)
#define PEER_IFACE_SELECTOR         (1u << 4)
#define PEER_IFACE_LIST_VIEW_BASE   (1u << 5)
#define PEER_IFACE_LIST_VIEW        (1u << 6)
#define PEER_IFACE_LIST_VIEW_ITEM   (1u << 7)
#define PEER_IFACE_GRID_VIEW_ITEM   (1u << 8)
#define PEER_IFACE_ITEM             (1u << 9)
#define PEER_IFACE_RANGE_BASE       (1u << 10)
#define PEER_IFACE_SLIDER           (1u << 11)

struct xaml_automation_peer
{
    struct xaml_object obj;
    IAutomationPeer IAutomationPeer_iface;
    IAutomationPeer2 IAutomationPeer2_iface;
    IAutomationPeer3 IAutomationPeer3_iface;
    IAutomationPeer4 IAutomationPeer4_iface;
    IAutomationPeer5 IAutomationPeer5_iface;
    IAutomationPeer6 IAutomationPeer6_iface;
    IAutomationPeer7 IAutomationPeer7_iface;
    IAutomationPeer8 IAutomationPeer8_iface;
    IAutomationPeer9 IAutomationPeer9_iface;
    IAutomationPeerOverrides IAutomationPeerOverrides_iface;
    IAutomationPeerOverrides2 IAutomationPeerOverrides2_iface;
    IAutomationPeerOverrides3 IAutomationPeerOverrides3_iface;
    IAutomationPeerOverrides4 IAutomationPeerOverrides4_iface;
    IAutomationPeerOverrides5 IAutomationPeerOverrides5_iface;
    IAutomationPeerOverrides6 IAutomationPeerOverrides6_iface;
    IAutomationPeerOverrides8 IAutomationPeerOverrides8_iface;
    IAutomationPeerOverrides9 IAutomationPeerOverrides9_iface;
    IAutomationPeerProtected IAutomationPeerProtected_iface;

    /* Derived peer interfaces */
    IFrameworkElementAutomationPeer IFrameworkElementAutomationPeer_iface;
    IButtonBaseAutomationPeer IButtonBaseAutomationPeer_iface;
    IButtonAutomationPeer IButtonAutomationPeer_iface;
    IItemsControlAutomationPeer IItemsControlAutomationPeer_iface;
    IItemsControlAutomationPeer2 IItemsControlAutomationPeer2_iface;
    IItemsControlAutomationPeerOverrides2 IItemsControlAutomationPeerOverrides2_iface;
    ISelectorAutomationPeer ISelectorAutomationPeer_iface;
    IListViewBaseAutomationPeer IListViewBaseAutomationPeer_iface;
    IListViewAutomationPeer IListViewAutomationPeer_iface;
    IListViewItemAutomationPeer IListViewItemAutomationPeer_iface;
    IGridViewItemAutomationPeer IGridViewItemAutomationPeer_iface;
    IItemAutomationPeer IItemAutomationPeer_iface;
    IRangeBaseAutomationPeer IRangeBaseAutomationPeer_iface;
    ISliderAutomationPeer ISliderAutomationPeer_iface;

    /* Provider pattern interfaces */
    IInvokeProvider IInvokeProvider_iface;
    IItemContainerProvider IItemContainerProvider_iface;
    ISelectionProvider ISelectionProvider_iface;
    IDropTargetProvider IDropTargetProvider_iface;
    IVirtualizedItemProvider IVirtualizedItemProvider_iface;
    IRangeValueProvider IRangeValueProvider_iface;

    /* State */
    IAutomationPeer *events_source;
    IAutomationPeer *parent;
    IUIElement *owner;
    struct xaml_uielement *owner_ui; /* weak pointer for cache unregister */
    IInspectable *item;
    IItemsControlAutomationPeer *items_control_peer;
    AutomationControlType default_control_type;
    const WCHAR *default_class_name;
    UINT32 iface_mask;
};

/* Weak element -> peer cache (avoids strong ref cycle with owner) */
struct peer_cache_entry
{
    struct list entry;
    struct xaml_uielement *owner_ui;
    struct xaml_automation_peer *peer;
};

static CRITICAL_SECTION peer_cache_cs;
static BOOL peer_cache_cs_init;
static struct list peer_cache_list = LIST_INIT( peer_cache_list );

static void peer_cache_register( struct xaml_uielement *owner_ui, struct xaml_automation_peer *peer )
{
    struct peer_cache_entry *e;
    if (!owner_ui || !peer || !peer_cache_cs_init) return;
    EnterCriticalSection( &peer_cache_cs );
    LIST_FOR_EACH_ENTRY( e, &peer_cache_list, struct peer_cache_entry, entry )
    {
        if (e->owner_ui == owner_ui)
        {
            e->peer = peer;
            LeaveCriticalSection( &peer_cache_cs );
            return;
        }
    }
    e = calloc( 1, sizeof(*e) );
    if (e)
    {
        e->owner_ui = owner_ui;
        e->peer = peer;
        list_add_tail( &peer_cache_list, &e->entry );
    }
    LeaveCriticalSection( &peer_cache_cs );
}

static void peer_cache_unregister( struct xaml_automation_peer *peer )
{
    struct peer_cache_entry *e, *next;
    if (!peer || !peer_cache_cs_init) return;
    EnterCriticalSection( &peer_cache_cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &peer_cache_list, struct peer_cache_entry, entry )
    {
        if (e->peer == peer)
        {
            list_remove( &e->entry );
            free( e );
        }
    }
    LeaveCriticalSection( &peer_cache_cs );
}

static HRESULT peer_cache_find( IUIElement *elem, IAutomationPeer **out )
{
    struct xaml_uielement *ui;
    struct peer_cache_entry *e;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!elem || !peer_cache_cs_init) return S_OK;
    ui = xaml_uielement_from_inspectable( (IInspectable *)elem );
    if (!ui) return S_OK;

    EnterCriticalSection( &peer_cache_cs );
    LIST_FOR_EACH_ENTRY( e, &peer_cache_list, struct peer_cache_entry, entry )
    {
        if (e->owner_ui == ui && e->peer && e->peer->obj.outer)
        {
            hr = IInspectable_QueryInterface( e->peer->obj.outer, &IID_IAutomationPeer, (void **)out );
            break;
        }
    }
    LeaveCriticalSection( &peer_cache_cs );
    return SUCCEEDED( hr ) ? S_OK : S_OK;
}

static HRESULT peer_create_for_element( IUIElement *elem, IAutomationPeer **out );
static HRESULT peer_create_internal( enum xaml_class_id class_id, const WCHAR *rclass,
                                     const WCHAR *short_name, AutomationControlType ctrl_type,
                                     UINT32 iface_mask, IUIElement *owner,
                                     IInspectable *item, IItemsControlAutomationPeer *ic_peer,
                                     IInspectable *outer, IInspectable **inner,
                                     struct xaml_automation_peer **out_peer );

/* Helper to read an AutomationProperties attached DP from the peer's owner */
static IDependencyObject *peer_owner_do( struct xaml_automation_peer *p )
{
    return (IDependencyObject *)p->owner;
}

static HRESULT peer_get_empty_hstring( HSTRING *out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return S_OK;
}

/* ============================================================================
 * IAutomationPeer (public -> dispatches to outer IAutomationPeerOverrides)
 * ============================================================================ */
DEFINE_XAML_IINSPECTABLE( peer, IAutomationPeer, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer_get_EventsSource( IAutomationPeer *iface, IAutomationPeer **val )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer( iface );
    if (!val) return E_POINTER;
    *val = p->events_source;
    if (*val) IAutomationPeer_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI peer_put_EventsSource( IAutomationPeer *iface, IAutomationPeer *val )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer( iface );
    if (p->events_source) IAutomationPeer_Release( p->events_source );
    p->events_source = val;
    if (val) IAutomationPeer_AddRef( val );
    return S_OK;
}

static HRESULT WINAPI peer_GetPattern( IAutomationPeer *iface, PatternInterface pat, IInspectable **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer( iface );
    IAutomationPeerOverrides *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides_GetPatternCore( ovr, pat, res );
        IAutomationPeerOverrides_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides_GetPatternCore( &p->IAutomationPeerOverrides_iface, pat, res );
}

static HRESULT WINAPI peer_RaiseAutomationEvent( IAutomationPeer *iface, AutomationEvents ev )
{
    TRACE( "(%p, %d)\n", iface, ev );
    return S_OK;
}

static HRESULT WINAPI peer_RaisePropertyChangedEvent( IAutomationPeer *iface, IAutomationProperty *prop,
                                                      IInspectable *old_val, IInspectable *new_val )
{
    TRACE( "(%p, %p, %p, %p)\n", iface, prop, old_val, new_val );
    return S_OK;
}

#define PEER_DISPATCH_OVR1_0( name, ret_type )                                                        \
static HRESULT WINAPI peer_##name( IAutomationPeer *iface, ret_type *res )                            \
{                                                                                                     \
    struct xaml_automation_peer *p = impl_from_IAutomationPeer( iface );                              \
    IAutomationPeerOverrides *ovr = NULL;                                                             \
    HRESULT hr;                                                                                       \
    if (!res) return E_POINTER;                                                                       \
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides, (void **)&ovr ) ))   \
    {                                                                                                 \
        hr = IAutomationPeerOverrides_##name##Core( ovr, res );                                       \
        IAutomationPeerOverrides_Release( ovr );                                                      \
        return hr;                                                                                    \
    }                                                                                                 \
    return IAutomationPeerOverrides_##name##Core( &p->IAutomationPeerOverrides_iface, res );          \
}

PEER_DISPATCH_OVR1_0( GetAcceleratorKey, HSTRING )
PEER_DISPATCH_OVR1_0( GetAccessKey, HSTRING )
PEER_DISPATCH_OVR1_0( GetAutomationControlType, AutomationControlType )
PEER_DISPATCH_OVR1_0( GetAutomationId, HSTRING )
PEER_DISPATCH_OVR1_0( GetBoundingRectangle, Rect )
PEER_DISPATCH_OVR1_0( GetChildren, IVector_AutomationPeer * )
PEER_DISPATCH_OVR1_0( GetClassName, HSTRING )
PEER_DISPATCH_OVR1_0( GetClickablePoint, Point )
PEER_DISPATCH_OVR1_0( GetHelpText, HSTRING )
PEER_DISPATCH_OVR1_0( GetItemStatus, HSTRING )
PEER_DISPATCH_OVR1_0( GetItemType, HSTRING )
PEER_DISPATCH_OVR1_0( GetLabeledBy, IAutomationPeer * )
PEER_DISPATCH_OVR1_0( GetLocalizedControlType, HSTRING )
PEER_DISPATCH_OVR1_0( GetName, HSTRING )
PEER_DISPATCH_OVR1_0( GetOrientation, AutomationOrientation )
PEER_DISPATCH_OVR1_0( HasKeyboardFocus, boolean )
PEER_DISPATCH_OVR1_0( IsContentElement, boolean )
PEER_DISPATCH_OVR1_0( IsControlElement, boolean )
PEER_DISPATCH_OVR1_0( IsEnabled, boolean )
PEER_DISPATCH_OVR1_0( IsKeyboardFocusable, boolean )
PEER_DISPATCH_OVR1_0( IsOffscreen, boolean )
PEER_DISPATCH_OVR1_0( IsPassword, boolean )
PEER_DISPATCH_OVR1_0( IsRequiredForForm, boolean )
PEER_DISPATCH_OVR1_0( GetLiveSetting, AutomationLiveSetting )

static HRESULT WINAPI peer_SetFocus( IAutomationPeer *iface )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer( iface );
    IAutomationPeerOverrides *ovr = NULL;
    HRESULT hr;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides_SetFocusCore( ovr );
        IAutomationPeerOverrides_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides_SetFocusCore( &p->IAutomationPeerOverrides_iface );
}

static HRESULT WINAPI peer_GetParent( IAutomationPeer *iface, IAutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer( iface );
    struct xaml_uielement *ui;
    if (!res) return E_POINTER;
    *res = NULL;
    if (p->parent)
    {
        *res = p->parent;
        IAutomationPeer_AddRef( *res );
        return S_OK;
    }
    if (p->owner)
    {
        ui = xaml_uielement_from_inspectable( (IInspectable *)p->owner );
        if (ui && ui->parent)
            return peer_cache_find( &ui->parent->IUIElement_iface, res );
    }
    return S_OK;
}

static HRESULT WINAPI peer_InvalidatePeer( IAutomationPeer *iface )
{
    return S_OK;
}

static HRESULT WINAPI peer_GetPeerFromPoint( IAutomationPeer *iface, Point pt, IAutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer( iface );
    IAutomationPeerOverrides *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides_GetPeerFromPointCore( ovr, pt, res );
        IAutomationPeerOverrides_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides_GetPeerFromPointCore( &p->IAutomationPeerOverrides_iface, pt, res );
}

static const IAutomationPeerVtbl peer_vtbl =
{
    peer_QueryInterface, peer_AddRef, peer_Release,
    peer_GetIids, peer_GetRuntimeClassName, peer_GetTrustLevel,
    peer_get_EventsSource, peer_put_EventsSource,
    peer_GetPattern, peer_RaiseAutomationEvent, peer_RaisePropertyChangedEvent,
    peer_GetAcceleratorKey, peer_GetAccessKey, peer_GetAutomationControlType,
    peer_GetAutomationId, peer_GetBoundingRectangle, peer_GetChildren,
    peer_GetClassName, peer_GetClickablePoint, peer_GetHelpText,
    peer_GetItemStatus, peer_GetItemType, peer_GetLabeledBy,
    peer_GetLocalizedControlType, peer_GetName, peer_GetOrientation,
    peer_HasKeyboardFocus, peer_IsContentElement, peer_IsControlElement,
    peer_IsEnabled, peer_IsKeyboardFocusable, peer_IsOffscreen,
    peer_IsPassword, peer_IsRequiredForForm, peer_SetFocus,
    peer_GetParent, peer_InvalidatePeer, peer_GetPeerFromPoint, peer_GetLiveSetting
};

/* IAutomationPeer2 (empty marker) */
DEFINE_XAML_IINSPECTABLE( peer2, IAutomationPeer2, struct xaml_automation_peer, &impl->obj )
static const IAutomationPeer2Vtbl peer2_vtbl =
{
    peer2_QueryInterface, peer2_AddRef, peer2_Release,
    peer2_GetIids, peer2_GetRuntimeClassName, peer2_GetTrustLevel
};

/* IAutomationPeer3 */
DEFINE_XAML_IINSPECTABLE( peer3, IAutomationPeer3, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer3_Navigate( IAutomationPeer3 *iface, AutomationNavigationDirection dir, IInspectable **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides3 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides3, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides3_NavigateCore( ovr, dir, res );
        IAutomationPeerOverrides3_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides3_NavigateCore( &p->IAutomationPeerOverrides3_iface, dir, res );
}

static HRESULT WINAPI peer3_GetElementFromPoint( IAutomationPeer3 *iface, Point pt, IInspectable **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides3 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides3, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides3_GetElementFromPointCore( ovr, pt, res );
        IAutomationPeerOverrides3_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides3_GetElementFromPointCore( &p->IAutomationPeerOverrides3_iface, pt, res );
}

static HRESULT WINAPI peer3_GetFocusedElement( IAutomationPeer3 *iface, IInspectable **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides3 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides3, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides3_GetFocusedElementCore( ovr, res );
        IAutomationPeerOverrides3_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides3_GetFocusedElementCore( &p->IAutomationPeerOverrides3_iface, res );
}

static HRESULT WINAPI peer3_ShowContextMenu( IAutomationPeer3 *iface )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides2 *ovr = NULL;
    HRESULT hr;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides2, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides2_ShowContextMenuCore( ovr );
        IAutomationPeerOverrides2_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides2_ShowContextMenuCore( &p->IAutomationPeerOverrides2_iface );
}

static HRESULT WINAPI peer3_GetControlledPeers( IAutomationPeer3 *iface, IVectorView_AutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides2 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides2, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides2_GetControlledPeersCore( ovr, res );
        IAutomationPeerOverrides2_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides2_GetControlledPeersCore( &p->IAutomationPeerOverrides2_iface, res );
}

static HRESULT WINAPI peer3_GetAnnotations( IAutomationPeer3 *iface, IVector_AutomationPeerAnnotation **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides3 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides3, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides3_GetAnnotationsCore( ovr, res );
        IAutomationPeerOverrides3_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides3_GetAnnotationsCore( &p->IAutomationPeerOverrides3_iface, res );
}

static HRESULT WINAPI peer3_SetParent( IAutomationPeer3 *iface, IAutomationPeer *parent )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    if (parent == &p->IAutomationPeer_iface) return S_OK;
    if (p->parent) IAutomationPeer_Release( p->parent );
    p->parent = parent;
    if (parent) IAutomationPeer_AddRef( parent );
    return S_OK;
}

static HRESULT WINAPI peer3_RaiseTextEditTextChangedEvent( IAutomationPeer3 *iface,
                                                           AutomationTextEditChangeType change_type,
                                                           IVectorView_HSTRING *changed_data )
{
    TRACE( "(%p, %d, %p)\n", iface, change_type, changed_data );
    return S_OK;
}

static HRESULT WINAPI peer3_GetPositionInSet( IAutomationPeer3 *iface, INT32 *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides3 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides3, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides3_GetPositionInSetCore( ovr, res );
        IAutomationPeerOverrides3_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides3_GetPositionInSetCore( &p->IAutomationPeerOverrides3_iface, res );
}

static HRESULT WINAPI peer3_GetSizeOfSet( IAutomationPeer3 *iface, INT32 *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides3 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides3, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides3_GetSizeOfSetCore( ovr, res );
        IAutomationPeerOverrides3_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides3_GetSizeOfSetCore( &p->IAutomationPeerOverrides3_iface, res );
}

static HRESULT WINAPI peer3_GetLevel( IAutomationPeer3 *iface, INT32 *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer3( iface );
    IAutomationPeerOverrides3 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides3, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides3_GetLevelCore( ovr, res );
        IAutomationPeerOverrides3_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides3_GetLevelCore( &p->IAutomationPeerOverrides3_iface, res );
}

static HRESULT WINAPI peer3_RaiseStructureChangedEvent( IAutomationPeer3 *iface,
                                                        AutomationStructureChangeType change_type,
                                                        IAutomationPeer *child )
{
    TRACE( "(%p, %d, %p)\n", iface, change_type, child );
    return S_OK;
}

static const IAutomationPeer3Vtbl peer3_vtbl =
{
    peer3_QueryInterface, peer3_AddRef, peer3_Release,
    peer3_GetIids, peer3_GetRuntimeClassName, peer3_GetTrustLevel,
    peer3_Navigate, peer3_GetElementFromPoint, peer3_GetFocusedElement,
    peer3_ShowContextMenu, peer3_GetControlledPeers, peer3_GetAnnotations,
    peer3_SetParent, peer3_RaiseTextEditTextChangedEvent,
    peer3_GetPositionInSet, peer3_GetSizeOfSet, peer3_GetLevel,
    peer3_RaiseStructureChangedEvent
};

/* IAutomationPeer4 */
DEFINE_XAML_IINSPECTABLE( peer4, IAutomationPeer4, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer4_GetLandmarkType( IAutomationPeer4 *iface, AutomationLandmarkType *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer4( iface );
    IAutomationPeerOverrides4 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides4, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides4_GetLandmarkTypeCore( ovr, res );
        IAutomationPeerOverrides4_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides4_GetLandmarkTypeCore( &p->IAutomationPeerOverrides4_iface, res );
}

static HRESULT WINAPI peer4_GetLocalizedLandmarkType( IAutomationPeer4 *iface, HSTRING *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer4( iface );
    IAutomationPeerOverrides4 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides4, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides4_GetLocalizedLandmarkTypeCore( ovr, res );
        IAutomationPeerOverrides4_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides4_GetLocalizedLandmarkTypeCore( &p->IAutomationPeerOverrides4_iface, res );
}

static const IAutomationPeer4Vtbl peer4_vtbl =
{
    peer4_QueryInterface, peer4_AddRef, peer4_Release,
    peer4_GetIids, peer4_GetRuntimeClassName, peer4_GetTrustLevel,
    peer4_GetLandmarkType, peer4_GetLocalizedLandmarkType
};

/* IAutomationPeer5 */
DEFINE_XAML_IINSPECTABLE( peer5, IAutomationPeer5, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer5_IsPeripheral( IAutomationPeer5 *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer5( iface );
    IAutomationPeerOverrides5 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides5, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides5_IsPeripheralCore( ovr, res );
        IAutomationPeerOverrides5_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides5_IsPeripheralCore( &p->IAutomationPeerOverrides5_iface, res );
}

static HRESULT WINAPI peer5_IsDataValidForForm( IAutomationPeer5 *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer5( iface );
    IAutomationPeerOverrides5 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides5, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides5_IsDataValidForFormCore( ovr, res );
        IAutomationPeerOverrides5_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides5_IsDataValidForFormCore( &p->IAutomationPeerOverrides5_iface, res );
}

static HRESULT WINAPI peer5_GetFullDescription( IAutomationPeer5 *iface, HSTRING *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer5( iface );
    IAutomationPeerOverrides5 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides5, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides5_GetFullDescriptionCore( ovr, res );
        IAutomationPeerOverrides5_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides5_GetFullDescriptionCore( &p->IAutomationPeerOverrides5_iface, res );
}

static const IAutomationPeer5Vtbl peer5_vtbl =
{
    peer5_QueryInterface, peer5_AddRef, peer5_Release,
    peer5_GetIids, peer5_GetRuntimeClassName, peer5_GetTrustLevel,
    peer5_IsPeripheral, peer5_IsDataValidForForm, peer5_GetFullDescription
};

/* IAutomationPeer6 */
DEFINE_XAML_IINSPECTABLE( peer6, IAutomationPeer6, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer6_GetCulture( IAutomationPeer6 *iface, INT32 *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer6( iface );
    IAutomationPeerOverrides6 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides6, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides6_GetCultureCore( ovr, res );
        IAutomationPeerOverrides6_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides6_GetCultureCore( &p->IAutomationPeerOverrides6_iface, res );
}

static const IAutomationPeer6Vtbl peer6_vtbl =
{
    peer6_QueryInterface, peer6_AddRef, peer6_Release,
    peer6_GetIids, peer6_GetRuntimeClassName, peer6_GetTrustLevel,
    peer6_GetCulture
};

/* IAutomationPeer7 */
DEFINE_XAML_IINSPECTABLE( peer7, IAutomationPeer7, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer7_RaiseNotificationEvent( IAutomationPeer7 *iface, AutomationNotificationKind kind,
                                                    AutomationNotificationProcessing proc, HSTRING display_str,
                                                    HSTRING activity_id )
{
    TRACE( "(%p, %d, %d)\n", iface, kind, proc );
    return S_OK;
}

static const IAutomationPeer7Vtbl peer7_vtbl =
{
    peer7_QueryInterface, peer7_AddRef, peer7_Release,
    peer7_GetIids, peer7_GetRuntimeClassName, peer7_GetTrustLevel,
    peer7_RaiseNotificationEvent
};

/* IAutomationPeer8 */
DEFINE_XAML_IINSPECTABLE( peer8, IAutomationPeer8, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer8_GetHeadingLevel( IAutomationPeer8 *iface, AutomationHeadingLevel *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer8( iface );
    IAutomationPeerOverrides8 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides8, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides8_GetHeadingLevelCore( ovr, res );
        IAutomationPeerOverrides8_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides8_GetHeadingLevelCore( &p->IAutomationPeerOverrides8_iface, res );
}

static const IAutomationPeer8Vtbl peer8_vtbl =
{
    peer8_QueryInterface, peer8_AddRef, peer8_Release,
    peer8_GetIids, peer8_GetRuntimeClassName, peer8_GetTrustLevel,
    peer8_GetHeadingLevel
};

/* IAutomationPeer9 */
DEFINE_XAML_IINSPECTABLE( peer9, IAutomationPeer9, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI peer9_IsDialog( IAutomationPeer9 *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeer9( iface );
    IAutomationPeerOverrides9 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IAutomationPeerOverrides9, (void **)&ovr ) ))
    {
        hr = IAutomationPeerOverrides9_IsDialogCore( ovr, res );
        IAutomationPeerOverrides9_Release( ovr );
        return hr;
    }
    return IAutomationPeerOverrides9_IsDialogCore( &p->IAutomationPeerOverrides9_iface, res );
}

static const IAutomationPeer9Vtbl peer9_vtbl =
{
    peer9_QueryInterface, peer9_AddRef, peer9_Release,
    peer9_GetIids, peer9_GetRuntimeClassName, peer9_GetTrustLevel,
    peer9_IsDialog
};

/* ============================================================================
 * IAutomationPeerOverrides (base *Core implementations)
 * ============================================================================ */
DEFINE_XAML_IINSPECTABLE( pov1, IAutomationPeerOverrides, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov1_GetPatternCore( IAutomationPeerOverrides *iface, PatternInterface pat, IInspectable **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    if (!res) return E_POINTER;
    *res = NULL;
    switch (pat)
    {
        case PatternInterface_Invoke:
            if (p->iface_mask & PEER_IFACE_BUTTON)
            {
                *res = (IInspectable *)&p->IInvokeProvider_iface;
                IInspectable_AddRef( p->obj.outer );
            }
            break;
        case PatternInterface_ItemContainer:
            if (p->iface_mask & PEER_IFACE_ITEMS_CONTROL)
            {
                *res = (IInspectable *)&p->IItemContainerProvider_iface;
                IInspectable_AddRef( p->obj.outer );
            }
            break;
        case PatternInterface_Selection:
            if (p->iface_mask & PEER_IFACE_SELECTOR)
            {
                *res = (IInspectable *)&p->ISelectionProvider_iface;
                IInspectable_AddRef( p->obj.outer );
            }
            break;
        case PatternInterface_DropTarget:
            if (p->iface_mask & PEER_IFACE_LIST_VIEW_BASE)
            {
                *res = (IInspectable *)&p->IDropTargetProvider_iface;
                IInspectable_AddRef( p->obj.outer );
            }
            break;
        case PatternInterface_VirtualizedItem:
            if (p->iface_mask & PEER_IFACE_ITEM)
            {
                *res = (IInspectable *)&p->IVirtualizedItemProvider_iface;
                IInspectable_AddRef( p->obj.outer );
            }
            break;
        case PatternInterface_RangeValue:
            if (p->iface_mask & PEER_IFACE_RANGE_BASE)
            {
                *res = (IInspectable *)&p->IRangeValueProvider_iface;
                IInspectable_AddRef( p->obj.outer );
            }
            break;
        default:
            break;
    }
    return S_OK;
}

static HRESULT WINAPI pov1_GetAcceleratorKeyCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    return ap_get_hstring( peer_owner_do( impl_from_IAutomationPeerOverrides( iface ) ), dp_ap_accelerator_key, res );
}

static HRESULT WINAPI pov1_GetAccessKeyCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    HRESULT hr = ap_get_hstring( peer_owner_do( p ), dp_ap_access_key, res );
    if (SUCCEEDED( hr ) && *res) return S_OK;
    if (p->owner)
    {
        struct xaml_uielement *ui = xaml_uielement_from_inspectable( (IInspectable *)p->owner );
        if (ui && ui->access_key) return WindowsDuplicateString( ui->access_key, res );
    }
    return S_OK;
}

static HRESULT WINAPI pov1_GetAutomationControlTypeCore( IAutomationPeerOverrides *iface, AutomationControlType *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    INT32 v = (INT32)p->default_control_type;
    if (!res) return E_POINTER;
    if (p->owner)
        ap_get_int32( peer_owner_do( p ), dp_ap_control_type, (INT32)p->default_control_type, &v );
    *res = (AutomationControlType)v;
    return S_OK;
}

static HRESULT WINAPI pov1_GetAutomationIdCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    HRESULT hr = ap_get_hstring( peer_owner_do( p ), dp_ap_automation_id, res );
    if (SUCCEEDED( hr ) && *res) return S_OK;
    if (p->owner)
    {
        struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( (IInspectable *)p->owner );
        if (fe && fe->name) return WindowsDuplicateString( fe->name, res );
    }
    return S_OK;
}

static HRESULT WINAPI pov1_GetBoundingRectangleCore( IAutomationPeerOverrides *iface, Rect *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    if (!res) return E_POINTER;
    memset( res, 0, sizeof(*res) );
    if (p->owner)
    {
        struct xaml_uielement *ui = xaml_uielement_from_inspectable( (IInspectable *)p->owner );
        if (ui) *res = ui->final_rect;
    }
    return S_OK;
}

static UINT32 peer_ui_children_count( struct xaml_uielement *ui )
{
    const struct xaml_vtable_hooks *h;
    if (!ui) return 0;
    for (h = ui->obj.hooks; h; h = h->base)
        if (h->get_children_count) return h->get_children_count( ui );
    return ui->children_count;
}

static struct xaml_uielement *peer_ui_get_child( struct xaml_uielement *ui, UINT32 idx )
{
    const struct xaml_vtable_hooks *h;
    if (!ui) return NULL;
    for (h = ui->obj.hooks; h; h = h->base)
        if (h->get_child) return h->get_child( ui, idx );
    if (idx < ui->children_count) return ui->children[idx];
    return NULL;
}

static HRESULT WINAPI pov1_GetChildrenCore( IAutomationPeerOverrides *iface, IVector_AutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    IVector_AutomationPeer *vec = NULL;
    HRESULT hr;

    if (!res) return E_POINTER;
    hr = peer_list_create( &vec );
    if (FAILED( hr )) return hr;

    if (p->owner)
    {
        struct xaml_uielement *ui = xaml_uielement_from_inspectable( (IInspectable *)p->owner );
        if (ui)
        {
            UINT32 i, count = peer_ui_children_count( ui );
            for (i = 0; i < count; i++)
            {
                struct xaml_uielement *child = peer_ui_get_child( ui, i );
                IAutomationPeer *cpeer = NULL;
                if (child && SUCCEEDED( peer_create_for_element( &child->IUIElement_iface, &cpeer ) ) && cpeer)
                {
                    IVector_AutomationPeer_Append( vec, cpeer );
                    IAutomationPeer_Release( cpeer );
                }
            }
        }
    }
    *res = vec;
    return S_OK;
}

static HRESULT WINAPI pov1_GetClassNameCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    const WCHAR *name = p->default_class_name ? p->default_class_name : L"";
    if (!res) return E_POINTER;
    return WindowsCreateString( name, wcslen( name ), res );
}

static HRESULT WINAPI pov1_GetClickablePointCore( IAutomationPeerOverrides *iface, Point *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    if (!res) return E_POINTER;
    res->X = 0.0f;
    res->Y = 0.0f;
    if (p->owner)
    {
        struct xaml_uielement *ui = xaml_uielement_from_inspectable( (IInspectable *)p->owner );
        if (ui)
        {
            res->X = ui->final_rect.X + ui->final_rect.Width * 0.5f;
            res->Y = ui->final_rect.Y + ui->final_rect.Height * 0.5f;
        }
    }
    return S_OK;
}

static HRESULT WINAPI pov1_GetHelpTextCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    return ap_get_hstring( peer_owner_do( impl_from_IAutomationPeerOverrides( iface ) ), dp_ap_help_text, res );
}

static HRESULT WINAPI pov1_GetItemStatusCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    return ap_get_hstring( peer_owner_do( impl_from_IAutomationPeerOverrides( iface ) ), dp_ap_item_status, res );
}

static HRESULT WINAPI pov1_GetItemTypeCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    return ap_get_hstring( peer_owner_do( impl_from_IAutomationPeerOverrides( iface ) ), dp_ap_item_type, res );
}

static HRESULT WINAPI pov1_GetLabeledByCore( IAutomationPeerOverrides *iface, IAutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    IUIElement *label = NULL;
    if (!res) return E_POINTER;
    *res = NULL;
    if (p->owner && SUCCEEDED( ap_s1_GetLabeledBy( &ap_factory.Statics_iface, peer_owner_do( p ), &label ) ) && label)
    {
        peer_create_for_element( label, res );
        IUIElement_Release( label );
    }
    return S_OK;
}

static HRESULT WINAPI pov1_GetLocalizedControlTypeCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    HRESULT hr = ap_get_hstring( peer_owner_do( p ), dp_ap_localized_control_type, res );
    if (SUCCEEDED( hr ) && *res) return S_OK;
    return peer_get_empty_hstring( res );
}

static HRESULT WINAPI pov1_GetNameCore( IAutomationPeerOverrides *iface, HSTRING *res )
{
    return ap_get_hstring( peer_owner_do( impl_from_IAutomationPeerOverrides( iface ) ), dp_ap_name, res );
}

static HRESULT WINAPI pov1_GetOrientationCore( IAutomationPeerOverrides *iface, AutomationOrientation *res )
{
    if (!res) return E_POINTER;
    *res = AutomationOrientation_None;
    return S_OK;
}

static HRESULT WINAPI pov1_HasKeyboardFocusCore( IAutomationPeerOverrides *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    IInspectable *focused = NULL;
    if (!res) return E_POINTER;
    *res = FALSE;
    if (p->owner && SUCCEEDED( xaml_focus_manager_get_focused( &focused ) ) && focused)
    {
        struct xaml_object *o1 = xaml_object_from_inspectable( (IInspectable *)p->owner );
        struct xaml_object *o2 = xaml_object_from_inspectable( focused );
        *res = (o1 && o1 == o2);
        IInspectable_Release( focused );
    }
    return S_OK;
}

static HRESULT WINAPI pov1_IsContentElementCore( IAutomationPeerOverrides *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    INT32 view = AccessibilityView_Content;
    if (!res) return E_POINTER;
    if (p->owner)
        ap_get_int32( peer_owner_do( p ), dp_ap_accessibility_view, AccessibilityView_Content, &view );
    *res = (view == AccessibilityView_Content);
    return S_OK;
}

static HRESULT WINAPI pov1_IsControlElementCore( IAutomationPeerOverrides *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    INT32 view = AccessibilityView_Content;
    if (!res) return E_POINTER;
    if (p->owner)
        ap_get_int32( peer_owner_do( p ), dp_ap_accessibility_view, AccessibilityView_Content, &view );
    *res = (view >= AccessibilityView_Control);
    return S_OK;
}

static HRESULT WINAPI pov1_IsEnabledCore( IAutomationPeerOverrides *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    IControl *ctrl = NULL;
    if (!res) return E_POINTER;
    *res = TRUE;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IControl, (void **)&ctrl ) ))
    {
        IControl_get_IsEnabled( ctrl, res );
        IControl_Release( ctrl );
    }
    return S_OK;
}

static HRESULT WINAPI pov1_IsKeyboardFocusableCore( IAutomationPeerOverrides *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    IControl *ctrl = NULL;
    if (!res) return E_POINTER;
    *res = FALSE;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IControl, (void **)&ctrl ) ))
    {
        IControl_get_IsTabStop( ctrl, res );
        IControl_Release( ctrl );
    }
    return S_OK;
}

static HRESULT WINAPI pov1_IsOffscreenCore( IAutomationPeerOverrides *iface, boolean *res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    if (!res) return E_POINTER;
    *res = FALSE;
    if (p->owner)
    {
        struct xaml_uielement *ui = xaml_uielement_from_inspectable( (IInspectable *)p->owner );
        if (ui && ui->visibility == Visibility_Collapsed) *res = TRUE;
    }
    return S_OK;
}

static HRESULT WINAPI pov1_IsPasswordCore( IAutomationPeerOverrides *iface, boolean *res )
{
    if (!res) return E_POINTER;
    *res = FALSE;
    return S_OK;
}

static HRESULT WINAPI pov1_IsRequiredForFormCore( IAutomationPeerOverrides *iface, boolean *res )
{
    return ap_get_bool( peer_owner_do( impl_from_IAutomationPeerOverrides( iface ) ), dp_ap_is_required_for_form, FALSE, res );
}

static HRESULT WINAPI pov1_SetFocusCore( IAutomationPeerOverrides *iface )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    if (p->owner)
    {
        IControl *ctrl = NULL;
        if (SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IControl, (void **)&ctrl ) ))
        {
            boolean ok = FALSE;
            IControl_Focus( ctrl, FocusState_Programmatic, &ok );
            IControl_Release( ctrl );
        }
        else
            xaml_focus_manager_set_focused( (IInspectable *)p->owner );
    }
    return S_OK;
}

static HRESULT WINAPI pov1_GetPeerFromPointCore( IAutomationPeerOverrides *iface, Point pt, IAutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides( iface );
    if (!res) return E_POINTER;
    *res = &p->IAutomationPeer_iface;
    IInspectable_AddRef( p->obj.outer );
    return S_OK;
}

static HRESULT WINAPI pov1_GetLiveSettingCore( IAutomationPeerOverrides *iface, AutomationLiveSetting *res )
{
    INT32 v = AutomationLiveSetting_Off;
    if (!res) return E_POINTER;
    ap_get_int32( peer_owner_do( impl_from_IAutomationPeerOverrides( iface ) ), dp_ap_live_setting, AutomationLiveSetting_Off, &v );
    *res = (AutomationLiveSetting)v;
    return S_OK;
}

static const IAutomationPeerOverridesVtbl pov1_vtbl =
{
    pov1_QueryInterface, pov1_AddRef, pov1_Release,
    pov1_GetIids, pov1_GetRuntimeClassName, pov1_GetTrustLevel,
    pov1_GetPatternCore, pov1_GetAcceleratorKeyCore, pov1_GetAccessKeyCore,
    pov1_GetAutomationControlTypeCore, pov1_GetAutomationIdCore, pov1_GetBoundingRectangleCore,
    pov1_GetChildrenCore, pov1_GetClassNameCore, pov1_GetClickablePointCore,
    pov1_GetHelpTextCore, pov1_GetItemStatusCore, pov1_GetItemTypeCore,
    pov1_GetLabeledByCore, pov1_GetLocalizedControlTypeCore, pov1_GetNameCore,
    pov1_GetOrientationCore, pov1_HasKeyboardFocusCore, pov1_IsContentElementCore,
    pov1_IsControlElementCore, pov1_IsEnabledCore, pov1_IsKeyboardFocusableCore,
    pov1_IsOffscreenCore, pov1_IsPasswordCore, pov1_IsRequiredForFormCore,
    pov1_SetFocusCore, pov1_GetPeerFromPointCore, pov1_GetLiveSettingCore
};

/* IAutomationPeerOverrides2 */
DEFINE_XAML_IINSPECTABLE( pov2, IAutomationPeerOverrides2, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov2_ShowContextMenuCore( IAutomationPeerOverrides2 *iface ) { return S_OK; }

static HRESULT WINAPI pov2_GetControlledPeersCore( IAutomationPeerOverrides2 *iface, IVectorView_AutomationPeer **res )
{
    IVector_AutomationPeer *vec = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    hr = peer_list_create( &vec );
    if (FAILED( hr )) return hr;
    hr = IVector_AutomationPeer_GetView( vec, res );
    IVector_AutomationPeer_Release( vec );
    return hr;
}

static const IAutomationPeerOverrides2Vtbl pov2_vtbl =
{
    pov2_QueryInterface, pov2_AddRef, pov2_Release,
    pov2_GetIids, pov2_GetRuntimeClassName, pov2_GetTrustLevel,
    pov2_ShowContextMenuCore, pov2_GetControlledPeersCore
};

/* IAutomationPeerOverrides3 */
DEFINE_XAML_IINSPECTABLE( pov3, IAutomationPeerOverrides3, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov3_NavigateCore( IAutomationPeerOverrides3 *iface, AutomationNavigationDirection dir, IInspectable **res )
{
    if (!res) return E_POINTER;
    *res = NULL;
    return S_OK;
}

static HRESULT WINAPI pov3_GetElementFromPointCore( IAutomationPeerOverrides3 *iface, Point pt, IInspectable **res )
{
    struct xaml_automation_peer *p = impl_from_IAutomationPeerOverrides3( iface );
    if (!res) return E_POINTER;
    *res = (IInspectable *)&p->IAutomationPeer_iface;
    IInspectable_AddRef( p->obj.outer );
    return S_OK;
}

static HRESULT WINAPI pov3_GetFocusedElementCore( IAutomationPeerOverrides3 *iface, IInspectable **res )
{
    if (!res) return E_POINTER;
    *res = NULL;
    return S_OK;
}

static HRESULT WINAPI pov3_GetAnnotationsCore( IAutomationPeerOverrides3 *iface, IVector_AutomationPeerAnnotation **res )
{
    return pann_list_create( res );
}

static HRESULT WINAPI pov3_GetPositionInSetCore( IAutomationPeerOverrides3 *iface, INT32 *res )
{
    return ap_get_int32( peer_owner_do( impl_from_IAutomationPeerOverrides3( iface ) ), dp_ap_position_in_set, -1, res );
}

static HRESULT WINAPI pov3_GetSizeOfSetCore( IAutomationPeerOverrides3 *iface, INT32 *res )
{
    return ap_get_int32( peer_owner_do( impl_from_IAutomationPeerOverrides3( iface ) ), dp_ap_size_of_set, -1, res );
}

static HRESULT WINAPI pov3_GetLevelCore( IAutomationPeerOverrides3 *iface, INT32 *res )
{
    return ap_get_int32( peer_owner_do( impl_from_IAutomationPeerOverrides3( iface ) ), dp_ap_level, -1, res );
}

static const IAutomationPeerOverrides3Vtbl pov3_vtbl =
{
    pov3_QueryInterface, pov3_AddRef, pov3_Release,
    pov3_GetIids, pov3_GetRuntimeClassName, pov3_GetTrustLevel,
    pov3_NavigateCore, pov3_GetElementFromPointCore, pov3_GetFocusedElementCore,
    pov3_GetAnnotationsCore, pov3_GetPositionInSetCore, pov3_GetSizeOfSetCore, pov3_GetLevelCore
};

/* IAutomationPeerOverrides4 */
DEFINE_XAML_IINSPECTABLE( pov4, IAutomationPeerOverrides4, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov4_GetLandmarkTypeCore( IAutomationPeerOverrides4 *iface, AutomationLandmarkType *res )
{
    INT32 v = AutomationLandmarkType_None;
    if (!res) return E_POINTER;
    ap_get_int32( peer_owner_do( impl_from_IAutomationPeerOverrides4( iface ) ), dp_ap_landmark_type, AutomationLandmarkType_None, &v );
    *res = (AutomationLandmarkType)v;
    return S_OK;
}

static HRESULT WINAPI pov4_GetLocalizedLandmarkTypeCore( IAutomationPeerOverrides4 *iface, HSTRING *res )
{
    return ap_get_hstring( peer_owner_do( impl_from_IAutomationPeerOverrides4( iface ) ), dp_ap_localized_landmark_type, res );
}

static const IAutomationPeerOverrides4Vtbl pov4_vtbl =
{
    pov4_QueryInterface, pov4_AddRef, pov4_Release,
    pov4_GetIids, pov4_GetRuntimeClassName, pov4_GetTrustLevel,
    pov4_GetLandmarkTypeCore, pov4_GetLocalizedLandmarkTypeCore
};

/* IAutomationPeerOverrides5 */
DEFINE_XAML_IINSPECTABLE( pov5, IAutomationPeerOverrides5, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov5_IsPeripheralCore( IAutomationPeerOverrides5 *iface, boolean *res )
{
    return ap_get_bool( peer_owner_do( impl_from_IAutomationPeerOverrides5( iface ) ), dp_ap_is_peripheral, FALSE, res );
}

static HRESULT WINAPI pov5_IsDataValidForFormCore( IAutomationPeerOverrides5 *iface, boolean *res )
{
    return ap_get_bool( peer_owner_do( impl_from_IAutomationPeerOverrides5( iface ) ), dp_ap_is_data_valid_for_form, TRUE, res );
}

static HRESULT WINAPI pov5_GetFullDescriptionCore( IAutomationPeerOverrides5 *iface, HSTRING *res )
{
    return ap_get_hstring( peer_owner_do( impl_from_IAutomationPeerOverrides5( iface ) ), dp_ap_full_description, res );
}

static HRESULT pov5_empty_peer_iterable( IIterable_AutomationPeer **res )
{
    IVector_AutomationPeer *vec = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    hr = peer_list_create( &vec );
    if (FAILED( hr )) return hr;
    hr = IVector_AutomationPeer_QueryInterface( vec, &IID_IIterable_AutomationPeer, (void **)res );
    IVector_AutomationPeer_Release( vec );
    return hr;
}

static HRESULT WINAPI pov5_GetDescribedByCore( IAutomationPeerOverrides5 *iface, IIterable_AutomationPeer **res ) { return pov5_empty_peer_iterable( res ); }
static HRESULT WINAPI pov5_GetFlowsToCore( IAutomationPeerOverrides5 *iface, IIterable_AutomationPeer **res ) { return pov5_empty_peer_iterable( res ); }
static HRESULT WINAPI pov5_GetFlowsFromCore( IAutomationPeerOverrides5 *iface, IIterable_AutomationPeer **res ) { return pov5_empty_peer_iterable( res ); }

static const IAutomationPeerOverrides5Vtbl pov5_vtbl =
{
    pov5_QueryInterface, pov5_AddRef, pov5_Release,
    pov5_GetIids, pov5_GetRuntimeClassName, pov5_GetTrustLevel,
    pov5_IsPeripheralCore, pov5_IsDataValidForFormCore, pov5_GetFullDescriptionCore,
    pov5_GetDescribedByCore, pov5_GetFlowsToCore, pov5_GetFlowsFromCore
};

/* IAutomationPeerOverrides6 */
DEFINE_XAML_IINSPECTABLE( pov6, IAutomationPeerOverrides6, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov6_GetCultureCore( IAutomationPeerOverrides6 *iface, INT32 *res )
{
    return ap_get_int32( peer_owner_do( impl_from_IAutomationPeerOverrides6( iface ) ), dp_ap_culture, 0, res );
}

static const IAutomationPeerOverrides6Vtbl pov6_vtbl =
{
    pov6_QueryInterface, pov6_AddRef, pov6_Release,
    pov6_GetIids, pov6_GetRuntimeClassName, pov6_GetTrustLevel,
    pov6_GetCultureCore
};

/* IAutomationPeerOverrides8 */
DEFINE_XAML_IINSPECTABLE( pov8, IAutomationPeerOverrides8, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov8_GetHeadingLevelCore( IAutomationPeerOverrides8 *iface, AutomationHeadingLevel *res )
{
    INT32 v = AutomationHeadingLevel_None;
    if (!res) return E_POINTER;
    ap_get_int32( peer_owner_do( impl_from_IAutomationPeerOverrides8( iface ) ), dp_ap_heading_level, AutomationHeadingLevel_None, &v );
    *res = (AutomationHeadingLevel)v;
    return S_OK;
}

static const IAutomationPeerOverrides8Vtbl pov8_vtbl =
{
    pov8_QueryInterface, pov8_AddRef, pov8_Release,
    pov8_GetIids, pov8_GetRuntimeClassName, pov8_GetTrustLevel,
    pov8_GetHeadingLevelCore
};

/* IAutomationPeerOverrides9 */
DEFINE_XAML_IINSPECTABLE( pov9, IAutomationPeerOverrides9, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pov9_IsDialogCore( IAutomationPeerOverrides9 *iface, boolean *res )
{
    return ap_get_bool( peer_owner_do( impl_from_IAutomationPeerOverrides9( iface ) ), dp_ap_is_dialog, FALSE, res );
}

static const IAutomationPeerOverrides9Vtbl pov9_vtbl =
{
    pov9_QueryInterface, pov9_AddRef, pov9_Release,
    pov9_GetIids, pov9_GetRuntimeClassName, pov9_GetTrustLevel,
    pov9_IsDialogCore
};

/* IAutomationPeerProtected */
DEFINE_XAML_IINSPECTABLE( pprot, IAutomationPeerProtected, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI pprot_PeerFromProvider( IAutomationPeerProtected *iface, IIRawElementProviderSimple *prov, IAutomationPeer **res )
{
    return xaml_raw_provider_get_peer( prov, res );
}

static HRESULT WINAPI pprot_ProviderFromPeer( IAutomationPeerProtected *iface, IAutomationPeer *peer, IIRawElementProviderSimple **res )
{
    return xaml_raw_provider_create( peer, res );
}

static const IAutomationPeerProtectedVtbl pprot_vtbl =
{
    pprot_QueryInterface, pprot_AddRef, pprot_Release,
    pprot_GetIids, pprot_GetRuntimeClassName, pprot_GetTrustLevel,
    pprot_PeerFromProvider, pprot_ProviderFromPeer
};

/* ============================================================================
 * Derived Peer & Provider Interfaces
 * ============================================================================ */

/* IFrameworkElementAutomationPeer */
DEFINE_XAML_IINSPECTABLE( feap, IFrameworkElementAutomationPeer, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI feap_get_Owner( IFrameworkElementAutomationPeer *iface, IUIElement **val )
{
    struct xaml_automation_peer *p = impl_from_IFrameworkElementAutomationPeer( iface );
    if (!val) return E_POINTER;
    *val = p->owner;
    if (*val) IUIElement_AddRef( *val );
    return S_OK;
}

static const IFrameworkElementAutomationPeerVtbl feap_vtbl =
{
    feap_QueryInterface, feap_AddRef, feap_Release,
    feap_GetIids, feap_GetRuntimeClassName, feap_GetTrustLevel,
    feap_get_Owner
};

/* Marker derived interfaces */
DEFINE_XAML_IINSPECTABLE( bbap, IButtonBaseAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IButtonBaseAutomationPeerVtbl bbap_vtbl =
{ bbap_QueryInterface, bbap_AddRef, bbap_Release, bbap_GetIids, bbap_GetRuntimeClassName, bbap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( bap, IButtonAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IButtonAutomationPeerVtbl bap_vtbl =
{ bap_QueryInterface, bap_AddRef, bap_Release, bap_GetIids, bap_GetRuntimeClassName, bap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( icap, IItemsControlAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IItemsControlAutomationPeerVtbl icap_vtbl =
{ icap_QueryInterface, icap_AddRef, icap_Release, icap_GetIids, icap_GetRuntimeClassName, icap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( icap2, IItemsControlAutomationPeer2, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI icap2_CreateItemAutomationPeer( IItemsControlAutomationPeer2 *iface, IInspectable *item, IItemAutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IItemsControlAutomationPeer2( iface );
    IItemsControlAutomationPeerOverrides2 *ovr = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    if (SUCCEEDED( xaml_object_qi_outer( &p->obj, &IID_IItemsControlAutomationPeerOverrides2, (void **)&ovr ) ))
    {
        hr = IItemsControlAutomationPeerOverrides2_OnCreateItemAutomationPeer( ovr, item, res );
        IItemsControlAutomationPeerOverrides2_Release( ovr );
        return hr;
    }
    return IItemsControlAutomationPeerOverrides2_OnCreateItemAutomationPeer( &p->IItemsControlAutomationPeerOverrides2_iface, item, res );
}

static const IItemsControlAutomationPeer2Vtbl icap2_vtbl =
{
    icap2_QueryInterface, icap2_AddRef, icap2_Release,
    icap2_GetIids, icap2_GetRuntimeClassName, icap2_GetTrustLevel,
    icap2_CreateItemAutomationPeer
};

DEFINE_XAML_IINSPECTABLE( icap_ovr2, IItemsControlAutomationPeerOverrides2, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI icap_ovr2_OnCreateItemAutomationPeer( IItemsControlAutomationPeerOverrides2 *iface,
                                                            IInspectable *item, IItemAutomationPeer **res )
{
    struct xaml_automation_peer *p = impl_from_IItemsControlAutomationPeerOverrides2( iface );
    struct xaml_automation_peer *child = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    hr = peer_create_internal( XAML_CLASS_ITEM_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ItemAutomationPeer",
                               L"Item", AutomationControlType_ListItem,
                               PEER_IFACE_ITEM, NULL, item, &p->IItemsControlAutomationPeer_iface,
                               NULL, NULL, &child );
    if (FAILED( hr )) return hr;
    *res = &child->IItemAutomationPeer_iface;
    return S_OK;
}

static const IItemsControlAutomationPeerOverrides2Vtbl icap_ovr2_vtbl =
{
    icap_ovr2_QueryInterface, icap_ovr2_AddRef, icap_ovr2_Release,
    icap_ovr2_GetIids, icap_ovr2_GetRuntimeClassName, icap_ovr2_GetTrustLevel,
    icap_ovr2_OnCreateItemAutomationPeer
};

DEFINE_XAML_IINSPECTABLE( selap, ISelectorAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const ISelectorAutomationPeerVtbl selap_vtbl =
{ selap_QueryInterface, selap_AddRef, selap_Release, selap_GetIids, selap_GetRuntimeClassName, selap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( lvbap, IListViewBaseAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IListViewBaseAutomationPeerVtbl lvbap_vtbl =
{ lvbap_QueryInterface, lvbap_AddRef, lvbap_Release, lvbap_GetIids, lvbap_GetRuntimeClassName, lvbap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( lvap, IListViewAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IListViewAutomationPeerVtbl lvap_vtbl =
{ lvap_QueryInterface, lvap_AddRef, lvap_Release, lvap_GetIids, lvap_GetRuntimeClassName, lvap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( lviap, IListViewItemAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IListViewItemAutomationPeerVtbl lviap_vtbl =
{ lviap_QueryInterface, lviap_AddRef, lviap_Release, lviap_GetIids, lviap_GetRuntimeClassName, lviap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( gviap, IGridViewItemAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IGridViewItemAutomationPeerVtbl gviap_vtbl =
{ gviap_QueryInterface, gviap_AddRef, gviap_Release, gviap_GetIids, gviap_GetRuntimeClassName, gviap_GetTrustLevel };

/* IItemAutomationPeer */
DEFINE_XAML_IINSPECTABLE( itemap, IItemAutomationPeer, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI itemap_get_Item( IItemAutomationPeer *iface, IInspectable **val )
{
    struct xaml_automation_peer *p = impl_from_IItemAutomationPeer( iface );
    if (!val) return E_POINTER;
    *val = p->item;
    if (*val) IInspectable_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI itemap_get_ItemsControlAutomationPeer( IItemAutomationPeer *iface, IItemsControlAutomationPeer **val )
{
    struct xaml_automation_peer *p = impl_from_IItemAutomationPeer( iface );
    if (!val) return E_POINTER;
    *val = p->items_control_peer;
    if (*val) IItemsControlAutomationPeer_AddRef( *val );
    return S_OK;
}

static const IItemAutomationPeerVtbl itemap_vtbl =
{
    itemap_QueryInterface, itemap_AddRef, itemap_Release,
    itemap_GetIids, itemap_GetRuntimeClassName, itemap_GetTrustLevel,
    itemap_get_Item, itemap_get_ItemsControlAutomationPeer
};

DEFINE_XAML_IINSPECTABLE( rbap, IRangeBaseAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const IRangeBaseAutomationPeerVtbl rbap_vtbl =
{ rbap_QueryInterface, rbap_AddRef, rbap_Release, rbap_GetIids, rbap_GetRuntimeClassName, rbap_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( slap, ISliderAutomationPeer, struct xaml_automation_peer, &impl->obj )
static const ISliderAutomationPeerVtbl slap_vtbl =
{ slap_QueryInterface, slap_AddRef, slap_Release, slap_GetIids, slap_GetRuntimeClassName, slap_GetTrustLevel };

/* ============================================================================
 * Provider Pattern Interfaces
 * ============================================================================ */

/* IInvokeProvider */
DEFINE_XAML_IINSPECTABLE( invp, IInvokeProvider, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI invp_Invoke( IInvokeProvider *iface )
{
    TRACE( "(%p)\n", iface );
    return S_OK;
}

static const IInvokeProviderVtbl invp_vtbl =
{
    invp_QueryInterface, invp_AddRef, invp_Release,
    invp_GetIids, invp_GetRuntimeClassName, invp_GetTrustLevel,
    invp_Invoke
};

/* IItemContainerProvider */
DEFINE_XAML_IINSPECTABLE( icp, IItemContainerProvider, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI icp_FindItemByProperty( IItemContainerProvider *iface, IIRawElementProviderSimple *start_after,
                                              IAutomationProperty *prop, IInspectable *val,
                                              IIRawElementProviderSimple **res )
{
    if (!res) return E_POINTER;
    *res = NULL;
    return S_OK;
}

static const IItemContainerProviderVtbl icp_vtbl =
{
    icp_QueryInterface, icp_AddRef, icp_Release,
    icp_GetIids, icp_GetRuntimeClassName, icp_GetTrustLevel,
    icp_FindItemByProperty
};

/* ISelectionProvider */
DEFINE_XAML_IINSPECTABLE( selp, ISelectionProvider, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI selp_get_CanSelectMultiple( ISelectionProvider *iface, boolean *val )
{
    struct xaml_automation_peer *p = impl_from_ISelectionProvider( iface );
    IListViewBase *lvb = NULL;
    if (!val) return E_POINTER;
    *val = FALSE;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IListViewBase, (void **)&lvb ) ))
    {
        ListViewSelectionMode mode = ListViewSelectionMode_Single;
        IListViewBase_get_SelectionMode( lvb, &mode );
        *val = (mode == ListViewSelectionMode_Multiple || mode == ListViewSelectionMode_Extended);
        IListViewBase_Release( lvb );
    }
    return S_OK;
}

static HRESULT WINAPI selp_get_IsSelectionRequired( ISelectionProvider *iface, boolean *val )
{
    if (!val) return E_POINTER;
    *val = FALSE;
    return S_OK;
}

static HRESULT WINAPI selp_GetSelection( ISelectionProvider *iface, UINT32 *size, IIRawElementProviderSimple ***res )
{
    if (!size || !res) return E_POINTER;
    *size = 0;
    *res = NULL;
    return S_OK;
}

static const ISelectionProviderVtbl selp_vtbl =
{
    selp_QueryInterface, selp_AddRef, selp_Release,
    selp_GetIids, selp_GetRuntimeClassName, selp_GetTrustLevel,
    selp_get_CanSelectMultiple, selp_get_IsSelectionRequired, selp_GetSelection
};

/* IDropTargetProvider */
DEFINE_XAML_IINSPECTABLE( dtp, IDropTargetProvider, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI dtp_get_DropEffect( IDropTargetProvider *iface, HSTRING *val )
{
    return peer_get_empty_hstring( val );
}

static HRESULT WINAPI dtp_get_DropEffects( IDropTargetProvider *iface, UINT32 *size, HSTRING **val )
{
    if (!size || !val) return E_POINTER;
    *size = 0;
    *val = NULL;
    return S_OK;
}

static const IDropTargetProviderVtbl dtp_vtbl =
{
    dtp_QueryInterface, dtp_AddRef, dtp_Release,
    dtp_GetIids, dtp_GetRuntimeClassName, dtp_GetTrustLevel,
    dtp_get_DropEffect, dtp_get_DropEffects
};

/* IVirtualizedItemProvider */
DEFINE_XAML_IINSPECTABLE( vip, IVirtualizedItemProvider, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI vip_Realize( IVirtualizedItemProvider *iface )
{
    return S_OK;
}

static const IVirtualizedItemProviderVtbl vip_vtbl =
{
    vip_QueryInterface, vip_AddRef, vip_Release,
    vip_GetIids, vip_GetRuntimeClassName, vip_GetTrustLevel,
    vip_Realize
};

/* IRangeValueProvider */
DEFINE_XAML_IINSPECTABLE( rvp, IRangeValueProvider, struct xaml_automation_peer, &impl->obj )

static HRESULT WINAPI rvp_get_IsReadOnly( IRangeValueProvider *iface, boolean *val )
{
    struct xaml_automation_peer *p = impl_from_IRangeValueProvider( iface );
    boolean enabled = TRUE;
    if (!val) return E_POINTER;
    IAutomationPeer_IsEnabled( &p->IAutomationPeer_iface, &enabled );
    *val = !enabled;
    return S_OK;
}

static HRESULT WINAPI rvp_get_LargeChange( IRangeValueProvider *iface, DOUBLE *val )
{
    struct xaml_automation_peer *p = impl_from_IRangeValueProvider( iface );
    IRangeBase *rb = NULL;
    if (!val) return E_POINTER;
    *val = 1.0;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IRangeBase, (void **)&rb ) ))
    {
        IRangeBase_get_LargeChange( rb, val );
        IRangeBase_Release( rb );
    }
    return S_OK;
}

static HRESULT WINAPI rvp_get_Maximum( IRangeValueProvider *iface, DOUBLE *val )
{
    struct xaml_automation_peer *p = impl_from_IRangeValueProvider( iface );
    IRangeBase *rb = NULL;
    if (!val) return E_POINTER;
    *val = 100.0;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IRangeBase, (void **)&rb ) ))
    {
        IRangeBase_get_Maximum( rb, val );
        IRangeBase_Release( rb );
    }
    return S_OK;
}

static HRESULT WINAPI rvp_get_Minimum( IRangeValueProvider *iface, DOUBLE *val )
{
    struct xaml_automation_peer *p = impl_from_IRangeValueProvider( iface );
    IRangeBase *rb = NULL;
    if (!val) return E_POINTER;
    *val = 0.0;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IRangeBase, (void **)&rb ) ))
    {
        IRangeBase_get_Minimum( rb, val );
        IRangeBase_Release( rb );
    }
    return S_OK;
}

static HRESULT WINAPI rvp_get_SmallChange( IRangeValueProvider *iface, DOUBLE *val )
{
    struct xaml_automation_peer *p = impl_from_IRangeValueProvider( iface );
    IRangeBase *rb = NULL;
    if (!val) return E_POINTER;
    *val = 0.1;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IRangeBase, (void **)&rb ) ))
    {
        IRangeBase_get_SmallChange( rb, val );
        IRangeBase_Release( rb );
    }
    return S_OK;
}

static HRESULT WINAPI rvp_get_Value( IRangeValueProvider *iface, DOUBLE *val )
{
    struct xaml_automation_peer *p = impl_from_IRangeValueProvider( iface );
    IRangeBase *rb = NULL;
    if (!val) return E_POINTER;
    *val = 0.0;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IRangeBase, (void **)&rb ) ))
    {
        IRangeBase_get_Value( rb, val );
        IRangeBase_Release( rb );
    }
    return S_OK;
}

static HRESULT WINAPI rvp_SetValue( IRangeValueProvider *iface, DOUBLE val )
{
    struct xaml_automation_peer *p = impl_from_IRangeValueProvider( iface );
    IRangeBase *rb = NULL;
    if (p->owner && SUCCEEDED( IUIElement_QueryInterface( p->owner, &IID_IRangeBase, (void **)&rb ) ))
    {
        HRESULT hr = IRangeBase_put_Value( rb, val );
        IRangeBase_Release( rb );
        return hr;
    }
    return S_OK;
}

static const IRangeValueProviderVtbl rvp_vtbl =
{
    rvp_QueryInterface, rvp_AddRef, rvp_Release,
    rvp_GetIids, rvp_GetRuntimeClassName, rvp_GetTrustLevel,
    rvp_get_IsReadOnly, rvp_get_LargeChange, rvp_get_Maximum,
    rvp_get_Minimum, rvp_get_SmallChange, rvp_get_Value, rvp_SetValue
};

/* ============================================================================
 * AutomationPeer Hooks & Creation
 * ============================================================================ */
static HRESULT peer_qi( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_automation_peer *p = CONTAINING_RECORD( obj, struct xaml_automation_peer, obj );

    if (IsEqualGUID( riid, &IID_IAutomationPeer )) { *out = &p->IAutomationPeer_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer2 )) { *out = &p->IAutomationPeer2_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer3 )) { *out = &p->IAutomationPeer3_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer4 )) { *out = &p->IAutomationPeer4_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer5 )) { *out = &p->IAutomationPeer5_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer6 )) { *out = &p->IAutomationPeer6_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer7 )) { *out = &p->IAutomationPeer7_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer8 )) { *out = &p->IAutomationPeer8_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeer9 )) { *out = &p->IAutomationPeer9_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides )) { *out = &p->IAutomationPeerOverrides_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides2 )) { *out = &p->IAutomationPeerOverrides2_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides3 )) { *out = &p->IAutomationPeerOverrides3_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides4 )) { *out = &p->IAutomationPeerOverrides4_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides5 )) { *out = &p->IAutomationPeerOverrides5_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides6 )) { *out = &p->IAutomationPeerOverrides6_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides8 )) { *out = &p->IAutomationPeerOverrides8_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerOverrides9 )) { *out = &p->IAutomationPeerOverrides9_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerProtected )) { *out = &p->IAutomationPeerProtected_iface; return S_OK; }

    if ((p->iface_mask & PEER_IFACE_FE) && IsEqualGUID( riid, &IID_IFrameworkElementAutomationPeer ))
    { *out = &p->IFrameworkElementAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_BUTTON_BASE) && IsEqualGUID( riid, &IID_IButtonBaseAutomationPeer ))
    { *out = &p->IButtonBaseAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_BUTTON) && IsEqualGUID( riid, &IID_IButtonAutomationPeer ))
    { *out = &p->IButtonAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_BUTTON) && IsEqualGUID( riid, &IID_IInvokeProvider ))
    { *out = &p->IInvokeProvider_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_ITEMS_CONTROL) && IsEqualGUID( riid, &IID_IItemsControlAutomationPeer ))
    { *out = &p->IItemsControlAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_ITEMS_CONTROL) && IsEqualGUID( riid, &IID_IItemsControlAutomationPeer2 ))
    { *out = &p->IItemsControlAutomationPeer2_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_ITEMS_CONTROL) && IsEqualGUID( riid, &IID_IItemsControlAutomationPeerOverrides2 ))
    { *out = &p->IItemsControlAutomationPeerOverrides2_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_ITEMS_CONTROL) && IsEqualGUID( riid, &IID_IItemContainerProvider ))
    { *out = &p->IItemContainerProvider_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_SELECTOR) && IsEqualGUID( riid, &IID_ISelectorAutomationPeer ))
    { *out = &p->ISelectorAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_SELECTOR) && IsEqualGUID( riid, &IID_ISelectionProvider ))
    { *out = &p->ISelectionProvider_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_LIST_VIEW_BASE) && IsEqualGUID( riid, &IID_IListViewBaseAutomationPeer ))
    { *out = &p->IListViewBaseAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_LIST_VIEW_BASE) && IsEqualGUID( riid, &IID_IDropTargetProvider ))
    { *out = &p->IDropTargetProvider_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_LIST_VIEW) && IsEqualGUID( riid, &IID_IListViewAutomationPeer ))
    { *out = &p->IListViewAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_LIST_VIEW_ITEM) && IsEqualGUID( riid, &IID_IListViewItemAutomationPeer ))
    { *out = &p->IListViewItemAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_GRID_VIEW_ITEM) && IsEqualGUID( riid, &IID_IGridViewItemAutomationPeer ))
    { *out = &p->IGridViewItemAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_ITEM) && IsEqualGUID( riid, &IID_IItemAutomationPeer ))
    { *out = &p->IItemAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_ITEM) && IsEqualGUID( riid, &IID_IVirtualizedItemProvider ))
    { *out = &p->IVirtualizedItemProvider_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_RANGE_BASE) && IsEqualGUID( riid, &IID_IRangeBaseAutomationPeer ))
    { *out = &p->IRangeBaseAutomationPeer_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_RANGE_BASE) && IsEqualGUID( riid, &IID_IRangeValueProvider ))
    { *out = &p->IRangeValueProvider_iface; return S_OK; }
    if ((p->iface_mask & PEER_IFACE_SLIDER) && IsEqualGUID( riid, &IID_ISliderAutomationPeer ))
    { *out = &p->ISliderAutomationPeer_iface; return S_OK; }

    return E_NOINTERFACE;
}

static void peer_destroy( struct xaml_object *obj )
{
    struct xaml_automation_peer *p = CONTAINING_RECORD( obj, struct xaml_automation_peer, obj );
    peer_cache_unregister( p );
    if (p->events_source) IAutomationPeer_Release( p->events_source );
    if (p->parent) IAutomationPeer_Release( p->parent );
    if (p->owner) IUIElement_Release( p->owner );
    if (p->item) IInspectable_Release( p->item );
    if (p->items_control_peer) IItemsControlAutomationPeer_Release( p->items_control_peer );
}

static const struct xaml_vtable_hooks peer_hooks = { &xaml_dependency_object_hooks, peer_qi, peer_destroy };

static HRESULT peer_create_internal( enum xaml_class_id class_id, const WCHAR *rclass,
                                     const WCHAR *short_name, AutomationControlType ctrl_type,
                                     UINT32 iface_mask, IUIElement *owner,
                                     IInspectable *item, IItemsControlAutomationPeer *ic_peer,
                                     IInspectable *outer, IInspectable **inner,
                                     struct xaml_automation_peer **out_peer )
{
    struct xaml_automation_peer *p;

    if (outer && !inner) return E_INVALIDARG;
    p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;

    xaml_object_init( &p->obj, class_id, rclass, &peer_hooks, outer );

    p->IAutomationPeer_iface.lpVtbl = &peer_vtbl;
    p->IAutomationPeer2_iface.lpVtbl = &peer2_vtbl;
    p->IAutomationPeer3_iface.lpVtbl = &peer3_vtbl;
    p->IAutomationPeer4_iface.lpVtbl = &peer4_vtbl;
    p->IAutomationPeer5_iface.lpVtbl = &peer5_vtbl;
    p->IAutomationPeer6_iface.lpVtbl = &peer6_vtbl;
    p->IAutomationPeer7_iface.lpVtbl = &peer7_vtbl;
    p->IAutomationPeer8_iface.lpVtbl = &peer8_vtbl;
    p->IAutomationPeer9_iface.lpVtbl = &peer9_vtbl;
    p->IAutomationPeerOverrides_iface.lpVtbl = &pov1_vtbl;
    p->IAutomationPeerOverrides2_iface.lpVtbl = &pov2_vtbl;
    p->IAutomationPeerOverrides3_iface.lpVtbl = &pov3_vtbl;
    p->IAutomationPeerOverrides4_iface.lpVtbl = &pov4_vtbl;
    p->IAutomationPeerOverrides5_iface.lpVtbl = &pov5_vtbl;
    p->IAutomationPeerOverrides6_iface.lpVtbl = &pov6_vtbl;
    p->IAutomationPeerOverrides8_iface.lpVtbl = &pov8_vtbl;
    p->IAutomationPeerOverrides9_iface.lpVtbl = &pov9_vtbl;
    p->IAutomationPeerProtected_iface.lpVtbl = &pprot_vtbl;

    p->IFrameworkElementAutomationPeer_iface.lpVtbl = &feap_vtbl;
    p->IButtonBaseAutomationPeer_iface.lpVtbl = &bbap_vtbl;
    p->IButtonAutomationPeer_iface.lpVtbl = &bap_vtbl;
    p->IItemsControlAutomationPeer_iface.lpVtbl = &icap_vtbl;
    p->IItemsControlAutomationPeer2_iface.lpVtbl = &icap2_vtbl;
    p->IItemsControlAutomationPeerOverrides2_iface.lpVtbl = &icap_ovr2_vtbl;
    p->ISelectorAutomationPeer_iface.lpVtbl = &selap_vtbl;
    p->IListViewBaseAutomationPeer_iface.lpVtbl = &lvbap_vtbl;
    p->IListViewAutomationPeer_iface.lpVtbl = &lvap_vtbl;
    p->IListViewItemAutomationPeer_iface.lpVtbl = &lviap_vtbl;
    p->IGridViewItemAutomationPeer_iface.lpVtbl = &gviap_vtbl;
    p->IItemAutomationPeer_iface.lpVtbl = &itemap_vtbl;
    p->IRangeBaseAutomationPeer_iface.lpVtbl = &rbap_vtbl;
    p->ISliderAutomationPeer_iface.lpVtbl = &slap_vtbl;

    p->IInvokeProvider_iface.lpVtbl = &invp_vtbl;
    p->IItemContainerProvider_iface.lpVtbl = &icp_vtbl;
    p->ISelectionProvider_iface.lpVtbl = &selp_vtbl;
    p->IDropTargetProvider_iface.lpVtbl = &dtp_vtbl;
    p->IVirtualizedItemProvider_iface.lpVtbl = &vip_vtbl;
    p->IRangeValueProvider_iface.lpVtbl = &rvp_vtbl;

    p->default_control_type = ctrl_type;
    p->default_class_name = short_name;
    p->iface_mask = iface_mask;

    if (owner)
    {
        p->owner = owner;
        IUIElement_AddRef( owner );
        p->owner_ui = xaml_uielement_from_inspectable( (IInspectable *)owner );
        if (p->owner_ui) peer_cache_register( p->owner_ui, p );
    }
    if (item)
    {
        p->item = item;
        IInspectable_AddRef( item );
    }
    if (ic_peer)
    {
        p->items_control_peer = ic_peer;
        IItemsControlAutomationPeer_AddRef( ic_peer );
    }

    if (inner)
    {
        *inner = &p->obj.inner_inspectable;
        if (outer) IInspectable_AddRef( p->obj.outer );
    }
    *out_peer = p;
    return S_OK;
}

static HRESULT peer_create_for_element( IUIElement *elem, IAutomationPeer **out )
{
    IUIElementOverrides *ovr = NULL;
    struct xaml_automation_peer *p = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!elem) return S_OK;

    peer_cache_find( elem, out );
    if (*out) return S_OK;

    if (SUCCEEDED( IUIElement_QueryInterface( elem, &IID_IUIElementOverrides, (void **)&ovr ) ))
    {
        hr = IUIElementOverrides_OnCreateAutomationPeer( ovr, out );
        IUIElementOverrides_Release( ovr );
        if (SUCCEEDED( hr ) && *out)
        {
            struct xaml_object *pobj = xaml_object_from_inspectable( (IInspectable *)*out );
            struct xaml_uielement *ui = xaml_uielement_from_inspectable( (IInspectable *)elem );
            if (pobj && ui && pobj->hooks == &peer_hooks)
                peer_cache_register( ui, CONTAINING_RECORD( pobj, struct xaml_automation_peer, obj ) );
            return S_OK;
        }
    }

    hr = peer_create_internal( XAML_CLASS_FRAMEWORK_ELEMENT_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.FrameworkElementAutomationPeer",
                               L"FrameworkElement", AutomationControlType_Custom,
                               PEER_IFACE_FE, elem, NULL, NULL, NULL, NULL, &p );
    if (FAILED( hr )) return hr;
    *out = &p->IAutomationPeer_iface;
    return S_OK;
}

/* ============================================================================
 * AutomationPeer Factory & Statics
 * ============================================================================ */
struct automation_peer_factory_obj
{
    IActivationFactory IActivationFactory_iface;
    IAutomationPeerFactory IAutomationPeerFactory_iface;
    IAutomationPeerStatics IAutomationPeerStatics_iface;
    IAutomationPeerStatics3 IAutomationPeerStatics3_iface;
};

static struct automation_peer_factory_obj peer_factory_obj;
static LONG next_runtime_id = 1;

static HRESULT WINAPI peer_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &peer_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerFactory )) { *out = &peer_factory_obj.IAutomationPeerFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerStatics )) { *out = &peer_factory_obj.IAutomationPeerStatics_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IAutomationPeerStatics3 )) { *out = &peer_factory_obj.IAutomationPeerStatics3_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static const IActivationFactoryVtbl peer_af_vtbl =
{
    peer_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel,
    xaml_static_factory_ActivateInstance_notimpl
};

DEFINE_IINSPECTABLE_( peer_f, IAutomationPeerFactory, struct automation_peer_factory_obj,
                      peer_f_from, IAutomationPeerFactory_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI peer_f_CreateInstance( IAutomationPeerFactory *iface, IInspectable *outer,
                                             IInspectable **inner, IAutomationPeer **val )
{
    struct xaml_automation_peer *p = NULL;
    HRESULT hr;
    if (!val) return E_POINTER;
    hr = peer_create_internal( XAML_CLASS_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.AutomationPeer",
                               L"AutomationPeer", AutomationControlType_Custom,
                               0, NULL, NULL, NULL, outer, inner, &p );
    if (FAILED( hr )) return hr;
    *val = &p->IAutomationPeer_iface;
    return S_OK;
}

static const IAutomationPeerFactoryVtbl peer_f_vtbl =
{
    peer_f_QueryInterface, peer_f_AddRef, peer_f_Release,
    peer_f_GetIids, peer_f_GetRuntimeClassName, peer_f_GetTrustLevel,
    peer_f_CreateInstance
};

DEFINE_IINSPECTABLE_( peer_s1, IAutomationPeerStatics, struct automation_peer_factory_obj,
                      peer_s1_from, IAutomationPeerStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI peer_s1_ListenerExists( IAutomationPeerStatics *iface, AutomationEvents ev, boolean *res )
{
    if (!res) return E_POINTER;
    *res = FALSE;
    return S_OK;
}

static const IAutomationPeerStaticsVtbl peer_s1_vtbl =
{
    peer_s1_QueryInterface, peer_s1_AddRef, peer_s1_Release,
    peer_s1_GetIids, peer_s1_GetRuntimeClassName, peer_s1_GetTrustLevel,
    peer_s1_ListenerExists
};

DEFINE_IINSPECTABLE_( peer_s3, IAutomationPeerStatics3, struct automation_peer_factory_obj,
                      peer_s3_from, IAutomationPeerStatics3_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI peer_s3_GenerateRawElementProviderRuntimeId( IAutomationPeerStatics3 *iface,
                                                                   RawElementProviderRuntimeId *res )
{
    if (!res) return E_POINTER;
    res->Part1 = 42;
    res->Part2 = (UINT32)InterlockedIncrement( &next_runtime_id );
    return S_OK;
}

static const IAutomationPeerStatics3Vtbl peer_s3_vtbl =
{
    peer_s3_QueryInterface, peer_s3_AddRef, peer_s3_Release,
    peer_s3_GetIids, peer_s3_GetRuntimeClassName, peer_s3_GetTrustLevel,
    peer_s3_GenerateRawElementProviderRuntimeId
};

static struct automation_peer_factory_obj peer_factory_obj =
{
    { &peer_af_vtbl },
    { &peer_f_vtbl },
    { &peer_s1_vtbl },
    { &peer_s3_vtbl },
};

/* ============================================================================
 * FrameworkElementAutomationPeer Factory & Statics
 * ============================================================================ */
struct fe_peer_factory_obj
{
    IActivationFactory IActivationFactory_iface;
    IFrameworkElementAutomationPeerFactory Factory_iface;
    IFrameworkElementAutomationPeerStatics Statics_iface;
};

static struct fe_peer_factory_obj fe_peer_factory;

static HRESULT WINAPI fep_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &fe_peer_factory.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IFrameworkElementAutomationPeerFactory )) { *out = &fe_peer_factory.Factory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IFrameworkElementAutomationPeerStatics )) { *out = &fe_peer_factory.Statics_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static const IActivationFactoryVtbl fep_af_vtbl =
{
    fep_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel,
    xaml_static_factory_ActivateInstance_notimpl
};

DEFINE_IINSPECTABLE_( fep_f, IFrameworkElementAutomationPeerFactory, struct fe_peer_factory_obj,
                      fep_f_from, Factory_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI fep_f_CreateInstanceWithOwner( IFrameworkElementAutomationPeerFactory *iface,
                                                     IFrameworkElement *owner, IInspectable *outer,
                                                     IInspectable **inner, IFrameworkElementAutomationPeer **val )
{
    struct xaml_automation_peer *p = NULL;
    IUIElement *ui = NULL;
    HRESULT hr;

    if (!val) return E_POINTER;
    if (owner) IFrameworkElement_QueryInterface( owner, &IID_IUIElement, (void **)&ui );
    hr = peer_create_internal( XAML_CLASS_FRAMEWORK_ELEMENT_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.FrameworkElementAutomationPeer",
                               L"FrameworkElement", AutomationControlType_Custom,
                               PEER_IFACE_FE, ui, NULL, NULL, outer, inner, &p );
    if (ui) IUIElement_Release( ui );
    if (FAILED( hr )) return hr;
    *val = &p->IFrameworkElementAutomationPeer_iface;
    return S_OK;
}

static const IFrameworkElementAutomationPeerFactoryVtbl fep_f_vtbl =
{
    fep_f_QueryInterface, fep_f_AddRef, fep_f_Release,
    fep_f_GetIids, fep_f_GetRuntimeClassName, fep_f_GetTrustLevel,
    fep_f_CreateInstanceWithOwner
};

DEFINE_IINSPECTABLE_( fep_s, IFrameworkElementAutomationPeerStatics, struct fe_peer_factory_obj,
                      fep_s_from, Statics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI fep_s_FromElement( IFrameworkElementAutomationPeerStatics *iface, IUIElement *elem, IAutomationPeer **res )
{
    return peer_cache_find( elem, res );
}

static HRESULT WINAPI fep_s_CreatePeerForElement( IFrameworkElementAutomationPeerStatics *iface, IUIElement *elem, IAutomationPeer **res )
{
    return peer_create_for_element( elem, res );
}

static const IFrameworkElementAutomationPeerStaticsVtbl fep_s_vtbl =
{
    fep_s_QueryInterface, fep_s_AddRef, fep_s_Release,
    fep_s_GetIids, fep_s_GetRuntimeClassName, fep_s_GetTrustLevel,
    fep_s_FromElement, fep_s_CreatePeerForElement
};

static struct fe_peer_factory_obj fe_peer_factory =
{
    { &fep_af_vtbl },
    { &fep_f_vtbl },
    { &fep_s_vtbl },
};

/* ============================================================================
 * Concrete Companion Peer Factories (Macro-generated for uniform aggregation)
 * ============================================================================ */
#define DEFINE_COMPANION_PEER_FACTORY( pfx, factory_iface, owner_iface, out_iface, class_id,         \
                                       rclass, short_name, ctrl_type, iface_mask )                    \
struct pfx##_factory_obj                                                                              \
{                                                                                                     \
    IActivationFactory IActivationFactory_iface;                                                      \
    factory_iface Factory_iface;                                                                      \
};                                                                                                    \
static struct pfx##_factory_obj pfx##_factory;                                                        \
static HRESULT WINAPI pfx##_af_QI( IActivationFactory *iface, REFIID riid, void **out )               \
{                                                                                                     \
    if (!out) return E_POINTER;                                                                       \
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }           \
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||               \
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))       \
    { *out = &pfx##_factory.IActivationFactory_iface; return S_OK; }                                  \
    if (IsEqualGUID( riid, &IID_##factory_iface )) { *out = &pfx##_factory.Factory_iface; return S_OK; } \
    *out = NULL; return E_NOINTERFACE;                                                                \
}                                                                                                     \
static const IActivationFactoryVtbl pfx##_af_vtbl =                                                   \
{                                                                                                     \
    pfx##_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,                             \
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName,                             \
    xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl                   \
};                                                                                                    \
DEFINE_IINSPECTABLE_( pfx##_f, factory_iface, struct pfx##_factory_obj,                               \
                      pfx##_f_from, Factory_iface, &impl->IActivationFactory_iface )                  \
static HRESULT WINAPI pfx##_f_CreateInstanceWithOwner( factory_iface *iface, owner_iface *owner,      \
                                                       IInspectable *outer, IInspectable **inner,     \
                                                       out_iface **val )                              \
{                                                                                                     \
    struct xaml_automation_peer *p = NULL;                                                            \
    IUIElement *ui = NULL;                                                                            \
    HRESULT hr;                                                                                       \
    if (!val) return E_POINTER;                                                                       \
    if (owner) IUnknown_QueryInterface( (IUnknown *)owner, &IID_IUIElement, (void **)&ui );           \
    hr = peer_create_internal( (class_id), (rclass), (short_name), (ctrl_type),                       \
                               (iface_mask), ui, NULL, NULL, outer, inner, &p );                      \
    if (ui) IUIElement_Release( ui );                                                                 \
    if (FAILED( hr )) return hr;                                                                      \
    *val = &p->out_iface##_iface;                                                                     \
    return S_OK;                                                                                      \
}                                                                                                     \
static const factory_iface##Vtbl pfx##_f_vtbl =                                                       \
{                                                                                                     \
    pfx##_f_QueryInterface, pfx##_f_AddRef, pfx##_f_Release,                                          \
    pfx##_f_GetIids, pfx##_f_GetRuntimeClassName, pfx##_f_GetTrustLevel,                              \
    pfx##_f_CreateInstanceWithOwner                                                                   \
};                                                                                                    \
static struct pfx##_factory_obj pfx##_factory = { { &pfx##_af_vtbl }, { &pfx##_f_vtbl } };

DEFINE_COMPANION_PEER_FACTORY( bb_peer, IButtonBaseAutomationPeerFactory, IButtonBase,
                               IButtonBaseAutomationPeer, XAML_CLASS_BUTTON_BASE_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ButtonBaseAutomationPeer",
                               L"ButtonBase", AutomationControlType_Button,
                               PEER_IFACE_FE | PEER_IFACE_BUTTON_BASE )

DEFINE_COMPANION_PEER_FACTORY( btn_peer, IButtonAutomationPeerFactory, IButton,
                               IButtonAutomationPeer, XAML_CLASS_BUTTON_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ButtonAutomationPeer",
                               L"Button", AutomationControlType_Button,
                               PEER_IFACE_FE | PEER_IFACE_BUTTON_BASE | PEER_IFACE_BUTTON )

DEFINE_COMPANION_PEER_FACTORY( ic_peer, IItemsControlAutomationPeerFactory, IItemsControl,
                               IItemsControlAutomationPeer, XAML_CLASS_ITEMS_CONTROL_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ItemsControlAutomationPeer",
                               L"ItemsControl", AutomationControlType_List,
                               PEER_IFACE_FE | PEER_IFACE_ITEMS_CONTROL )

DEFINE_COMPANION_PEER_FACTORY( sel_peer, ISelectorAutomationPeerFactory, ISelector,
                               ISelectorAutomationPeer, XAML_CLASS_SELECTOR_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.SelectorAutomationPeer",
                               L"Selector", AutomationControlType_List,
                               PEER_IFACE_FE | PEER_IFACE_ITEMS_CONTROL | PEER_IFACE_SELECTOR )

DEFINE_COMPANION_PEER_FACTORY( lvb_peer, IListViewBaseAutomationPeerFactory, IListViewBase,
                               IListViewBaseAutomationPeer, XAML_CLASS_LIST_VIEW_BASE_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ListViewBaseAutomationPeer",
                               L"ListViewBase", AutomationControlType_List,
                               PEER_IFACE_FE | PEER_IFACE_ITEMS_CONTROL | PEER_IFACE_SELECTOR | PEER_IFACE_LIST_VIEW_BASE )

DEFINE_COMPANION_PEER_FACTORY( lv_peer, IListViewAutomationPeerFactory, IListView,
                               IListViewAutomationPeer, XAML_CLASS_LIST_VIEW_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ListViewAutomationPeer",
                               L"ListView", AutomationControlType_List,
                               PEER_IFACE_FE | PEER_IFACE_ITEMS_CONTROL | PEER_IFACE_SELECTOR | PEER_IFACE_LIST_VIEW_BASE | PEER_IFACE_LIST_VIEW )

DEFINE_COMPANION_PEER_FACTORY( lvi_peer, IListViewItemAutomationPeerFactory, IListViewItem,
                               IListViewItemAutomationPeer, XAML_CLASS_LIST_VIEW_ITEM_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ListViewItemAutomationPeer",
                               L"ListViewItem", AutomationControlType_ListItem,
                               PEER_IFACE_FE | PEER_IFACE_LIST_VIEW_ITEM )

DEFINE_COMPANION_PEER_FACTORY( gvi_peer, IGridViewItemAutomationPeerFactory, IGridViewItem,
                               IGridViewItemAutomationPeer, XAML_CLASS_GRID_VIEW_ITEM_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.GridViewItemAutomationPeer",
                               L"GridViewItem", AutomationControlType_ListItem,
                               PEER_IFACE_FE | PEER_IFACE_GRID_VIEW_ITEM )

DEFINE_COMPANION_PEER_FACTORY( rb_peer, IRangeBaseAutomationPeerFactory, IRangeBase,
                               IRangeBaseAutomationPeer, XAML_CLASS_RANGE_BASE_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.RangeBaseAutomationPeer",
                               L"RangeBase", AutomationControlType_Slider,
                               PEER_IFACE_FE | PEER_IFACE_RANGE_BASE )

DEFINE_COMPANION_PEER_FACTORY( sl_peer, ISliderAutomationPeerFactory, ISlider,
                               ISliderAutomationPeer, XAML_CLASS_SLIDER_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.SliderAutomationPeer",
                               L"Slider", AutomationControlType_Slider,
                               PEER_IFACE_FE | PEER_IFACE_RANGE_BASE | PEER_IFACE_SLIDER )

/* ItemAutomationPeer Factory (CreateInstanceWithParentAndItem) */
struct item_peer_factory_obj
{
    IActivationFactory IActivationFactory_iface;
    IItemAutomationPeerFactory Factory_iface;
};

static struct item_peer_factory_obj item_peer_factory;

static HRESULT WINAPI itemp_af_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &item_peer_factory.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IItemAutomationPeerFactory )) { *out = &item_peer_factory.Factory_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static const IActivationFactoryVtbl itemp_af_vtbl =
{
    itemp_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release,
    xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel,
    xaml_static_factory_ActivateInstance_notimpl
};

DEFINE_IINSPECTABLE_( itemp_f, IItemAutomationPeerFactory, struct item_peer_factory_obj,
                      itemp_f_from, Factory_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI itemp_f_CreateInstanceWithParentAndItem( IItemAutomationPeerFactory *iface,
                                                               IInspectable *item,
                                                               IItemsControlAutomationPeer *parent,
                                                               IInspectable *outer, IInspectable **inner,
                                                               IItemAutomationPeer **val )
{
    struct xaml_automation_peer *p = NULL;
    HRESULT hr;
    if (!val) return E_POINTER;
    hr = peer_create_internal( XAML_CLASS_ITEM_AUTOMATION_PEER,
                               L"Windows.UI.Xaml.Automation.Peers.ItemAutomationPeer",
                               L"Item", AutomationControlType_ListItem,
                               PEER_IFACE_ITEM, NULL, item, parent, outer, inner, &p );
    if (FAILED( hr )) return hr;
    *val = &p->IItemAutomationPeer_iface;
    return S_OK;
}

static const IItemAutomationPeerFactoryVtbl itemp_f_vtbl =
{
    itemp_f_QueryInterface, itemp_f_AddRef, itemp_f_Release,
    itemp_f_GetIids, itemp_f_GetRuntimeClassName, itemp_f_GetTrustLevel,
    itemp_f_CreateInstanceWithParentAndItem
};

static struct item_peer_factory_obj item_peer_factory = { { &itemp_af_vtbl }, { &itemp_f_vtbl } };

/* ============================================================================
 * Module Init & Factory Dispatch
 * ============================================================================ */
void xaml_automation_init( void )
{
    static BOOL initialized;
    IInspectable *v = NULL;

    if (initialized) return;
    initialized = TRUE;

    InitializeCriticalSection( &peer_cache_cs );
    peer_cache_cs_init = TRUE;

    dp_ap_accelerator_key         = xaml_media_register_dp( L"AutomationProperties", L"AcceleratorKey", NULL, TRUE );
    dp_ap_access_key              = xaml_media_register_dp( L"AutomationProperties", L"AccessKey", NULL, TRUE );
    dp_ap_automation_id           = xaml_media_register_dp( L"AutomationProperties", L"AutomationId", NULL, TRUE );
    dp_ap_help_text               = xaml_media_register_dp( L"AutomationProperties", L"HelpText", NULL, TRUE );
    xaml_box_boolean( FALSE, &v );
    dp_ap_is_required_for_form    = xaml_media_register_dp( L"AutomationProperties", L"IsRequiredForForm", v, TRUE );
    dp_ap_item_status             = xaml_media_register_dp( L"AutomationProperties", L"ItemStatus", NULL, TRUE );
    dp_ap_item_type               = xaml_media_register_dp( L"AutomationProperties", L"ItemType", NULL, TRUE );
    dp_ap_labeled_by              = xaml_media_register_dp( L"AutomationProperties", L"LabeledBy", NULL, TRUE );
    dp_ap_name                    = xaml_media_register_dp( L"AutomationProperties", L"Name", NULL, TRUE );
    xaml_box_int32( 0, &v );
    dp_ap_live_setting            = xaml_media_register_dp( L"AutomationProperties", L"LiveSetting", v, TRUE );
    xaml_box_int32( (INT32)AccessibilityView_Content, &v );
    dp_ap_accessibility_view      = xaml_media_register_dp( L"AutomationProperties", L"AccessibilityView", v, TRUE );
    dp_ap_controlled_peers        = xaml_media_register_dp( L"AutomationProperties", L"ControlledPeers", NULL, TRUE );
    xaml_box_int32( -1, &v );
    dp_ap_position_in_set         = xaml_media_register_dp( L"AutomationProperties", L"PositionInSet", v, TRUE );
    xaml_box_int32( -1, &v );
    dp_ap_size_of_set             = xaml_media_register_dp( L"AutomationProperties", L"SizeOfSet", v, TRUE );
    xaml_box_int32( -1, &v );
    dp_ap_level                   = xaml_media_register_dp( L"AutomationProperties", L"Level", v, TRUE );
    dp_ap_annotations             = xaml_media_register_dp( L"AutomationProperties", L"Annotations", NULL, TRUE );
    xaml_box_int32( 0, &v );
    dp_ap_landmark_type           = xaml_media_register_dp( L"AutomationProperties", L"LandmarkType", v, TRUE );
    dp_ap_localized_landmark_type = xaml_media_register_dp( L"AutomationProperties", L"LocalizedLandmarkType", NULL, TRUE );
    xaml_box_boolean( FALSE, &v );
    dp_ap_is_peripheral           = xaml_media_register_dp( L"AutomationProperties", L"IsPeripheral", v, TRUE );
    xaml_box_boolean( TRUE, &v );
    dp_ap_is_data_valid_for_form  = xaml_media_register_dp( L"AutomationProperties", L"IsDataValidForForm", v, TRUE );
    dp_ap_full_description        = xaml_media_register_dp( L"AutomationProperties", L"FullDescription", NULL, TRUE );
    dp_ap_localized_control_type  = xaml_media_register_dp( L"AutomationProperties", L"LocalizedControlType", NULL, TRUE );
    dp_ap_described_by            = xaml_media_register_dp( L"AutomationProperties", L"DescribedBy", NULL, TRUE );
    dp_ap_flows_to                = xaml_media_register_dp( L"AutomationProperties", L"FlowsTo", NULL, TRUE );
    dp_ap_flows_from              = xaml_media_register_dp( L"AutomationProperties", L"FlowsFrom", NULL, TRUE );
    xaml_box_int32( 0, &v );
    dp_ap_culture                 = xaml_media_register_dp( L"AutomationProperties", L"Culture", v, TRUE );
    xaml_box_int32( 0, &v );
    dp_ap_heading_level           = xaml_media_register_dp( L"AutomationProperties", L"HeadingLevel", v, TRUE );
    xaml_box_boolean( FALSE, &v );
    dp_ap_is_dialog               = xaml_media_register_dp( L"AutomationProperties", L"IsDialog", v, TRUE );
    xaml_box_int32( (INT32)AutomationControlType_Custom, &v );
    dp_ap_control_type            = xaml_media_register_dp( L"AutomationProperties", L"AutomationControlType", v, TRUE );
}

/* ============================================================================
 * Automation*Identifiers Static Classes
 * ============================================================================ */
static HRESULT WINAPI aprop_static_QI( IAutomationProperty *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IAutomationProperty ))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI aprop_static_AddRef( IAutomationProperty *i ) { return 2; }
static ULONG WINAPI aprop_static_Release( IAutomationProperty *i ) { return 1; }
static HRESULT WINAPI aprop_static_GetIids( IAutomationProperty *i, ULONG *c, IID **ids ) { *c = 0; *ids = NULL; return S_OK; }
static HRESULT WINAPI aprop_static_GetRuntimeClassName( IAutomationProperty *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Xaml.Automation.AutomationProperty", 45, n ); }
static HRESULT WINAPI aprop_static_GetTrustLevel( IAutomationProperty *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IAutomationPropertyVtbl aprop_static_vtbl =
{ aprop_static_QI, aprop_static_AddRef, aprop_static_Release, aprop_static_GetIids, aprop_static_GetRuntimeClassName, aprop_static_GetTrustLevel };

#define DEFINE_APROP_GETTER( idx ) \
    static struct xaml_automation_property aprop_id_##idx = { { &aprop_static_vtbl }, 1, idx }; \
    static HRESULT WINAPI aprop_get_##idx( IInspectable *i, IAutomationProperty **v ) \
    { if (!v) return E_POINTER; *v = &aprop_id_##idx.IAutomationProperty_iface; return S_OK; }

DEFINE_APROP_GETTER( 0 )  DEFINE_APROP_GETTER( 1 )  DEFINE_APROP_GETTER( 2 )  DEFINE_APROP_GETTER( 3 )
DEFINE_APROP_GETTER( 4 )  DEFINE_APROP_GETTER( 5 )  DEFINE_APROP_GETTER( 6 )  DEFINE_APROP_GETTER( 7 )
DEFINE_APROP_GETTER( 8 )  DEFINE_APROP_GETTER( 9 )  DEFINE_APROP_GETTER( 10 ) DEFINE_APROP_GETTER( 11 )
DEFINE_APROP_GETTER( 12 ) DEFINE_APROP_GETTER( 13 ) DEFINE_APROP_GETTER( 14 ) DEFINE_APROP_GETTER( 15 )
DEFINE_APROP_GETTER( 16 ) DEFINE_APROP_GETTER( 17 ) DEFINE_APROP_GETTER( 18 ) DEFINE_APROP_GETTER( 19 )
DEFINE_APROP_GETTER( 20 ) DEFINE_APROP_GETTER( 21 ) DEFINE_APROP_GETTER( 22 ) DEFINE_APROP_GETTER( 23 )
DEFINE_APROP_GETTER( 24 ) DEFINE_APROP_GETTER( 25 ) DEFINE_APROP_GETTER( 26 ) DEFINE_APROP_GETTER( 27 )
DEFINE_APROP_GETTER( 28 ) DEFINE_APROP_GETTER( 29 ) DEFINE_APROP_GETTER( 30 ) DEFINE_APROP_GETTER( 31 )
DEFINE_APROP_GETTER( 32 ) DEFINE_APROP_GETTER( 33 ) DEFINE_APROP_GETTER( 34 ) DEFINE_APROP_GETTER( 35 )
DEFINE_APROP_GETTER( 36 ) DEFINE_APROP_GETTER( 37 ) DEFINE_APROP_GETTER( 38 ) DEFINE_APROP_GETTER( 39 )
DEFINE_APROP_GETTER( 40 ) DEFINE_APROP_GETTER( 41 ) DEFINE_APROP_GETTER( 42 ) DEFINE_APROP_GETTER( 43 )
DEFINE_APROP_GETTER( 44 ) DEFINE_APROP_GETTER( 45 ) DEFINE_APROP_GETTER( 46 ) DEFINE_APROP_GETTER( 47 )
DEFINE_APROP_GETTER( 48 ) DEFINE_APROP_GETTER( 49 ) DEFINE_APROP_GETTER( 50 )

static const IID IID_IAutomationElementIdentifiersStatics  = { 0x4549399f, 0x8340, 0x4d67, { 0xb9,0xbf,0x8c,0x2a,0xc6,0xa0,0x77,0x3a } };
static const IID IID_IAutomationElementIdentifiersStatics2 = { 0xb5cbb1e2, 0xd55f, 0x46a9, { 0x9e,0xda,0x1a,0x47,0x42,0x51,0x5d,0xc3 } };
static const IID IID_IAutomationElementIdentifiersStatics3 = { 0x0f5cbebd, 0xb3eb, 0x4083, { 0xad,0xc7,0x0c,0x2f,0x39,0xbb,0x35,0x43 } };
static const IID IID_IAutomationElementIdentifiersStatics4 = { 0x5af51f75, 0x5913, 0x4d78, { 0xb3,0x30,0xa6,0xf5,0x0b,0x73,0xed,0x9b } };
static const IID IID_IAutomationElementIdentifiersStatics5 = { 0x986a8206, 0xde59, 0x42f9, { 0xa1,0xe7,0x62,0xb8,0xaf,0x9e,0x75,0x6d } };
static const IID IID_IAutomationElementIdentifiersStatics6 = { 0xde52b00d, 0x8328, 0x4eae, { 0x80,0x35,0xf8,0xdb,0x99,0xc8,0xba,0xc4 } };
static const IID IID_IAutomationElementIdentifiersStatics7 = { 0x00f1abb2, 0x742c, 0x446a, { 0xa8,0xf6,0x16,0x72,0xb1,0x0d,0x28,0x74 } };
static const IID IID_IAutomationElementIdentifiersStatics8 = { 0x8517b060, 0x806c, 0x5dc5, { 0xbc,0x41,0x89,0x1b,0xb5,0xa4,0x7a,0xdf } };
static const IID IID_IExpandCollapsePatternIdentifiersStatics = { 0xd7816fd4, 0x6ee0, 0x4f38, { 0x8e,0x14,0x56,0xef,0x21,0xad,0xac,0xfd } };
static const IID IID_IRangeValuePatternIdentifiersStatics     = { 0xce23450f, 0x1c27, 0x457f, { 0xb8,0x15,0x7a,0x5e,0x46,0x86,0x3d,0xbb } };
static const IID IID_ISelectionItemPatternIdentifiersStatics  = { 0xa918d163, 0x487e, 0x4e3e, { 0x9f,0x86,0x7b,0x44,0xac,0xbe,0x27,0xce } };
static const IID IID_ITogglePatternIdentifiersStatics         = { 0xc7f75544, 0x14a5, 0x4f2f, { 0x92,0xfc,0x76,0x05,0x24,0xde,0x06,0xea } };
static const IID IID_IValuePatternIdentifiersStatics          = { 0xc247e8f7, 0xadcc, 0x440f, { 0xb1,0x23,0x33,0x78,0x8a,0x40,0x52,0x5a } };

typedef HRESULT (WINAPI *aprop_getter_fn)( IInspectable *, IAutomationProperty ** );

struct aid_iface
{
    const void *lpVtbl;
    IActivationFactory *af;
};

static HRESULT WINAPI aid_sub_QI( IInspectable *i, REFIID r, void **o )
{ return IActivationFactory_QueryInterface( ((struct aid_iface *)i)->af, r, o ); }
static ULONG WINAPI aid_sub_AddRef( IInspectable *i ) { return 2; }
static ULONG WINAPI aid_sub_Release( IInspectable *i ) { return 1; }
static HRESULT WINAPI aid_sub_GetIids( IInspectable *i, ULONG *c, IID **ids ) { *c = 0; *ids = NULL; return S_OK; }
static HRESULT WINAPI aid_sub_GetRuntimeClassName( IInspectable *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI aid_sub_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

#define AID_VTBL_HEAD (const void *)aid_sub_QI, (const void *)aid_sub_AddRef, (const void *)aid_sub_Release, \
                      (const void *)aid_sub_GetIids, (const void *)aid_sub_GetRuntimeClassName, (const void *)aid_sub_GetTrustLevel

static const void * const aei_s1_vtbl[] = {
    AID_VTBL_HEAD,
    (const void *)aprop_get_0,  (const void *)aprop_get_1,  (const void *)aprop_get_2,  (const void *)aprop_get_3,
    (const void *)aprop_get_4,  (const void *)aprop_get_5,  (const void *)aprop_get_6,  (const void *)aprop_get_7,
    (const void *)aprop_get_8,  (const void *)aprop_get_9,  (const void *)aprop_get_10, (const void *)aprop_get_11,
    (const void *)aprop_get_12, (const void *)aprop_get_13, (const void *)aprop_get_14, (const void *)aprop_get_15,
    (const void *)aprop_get_16, (const void *)aprop_get_17, (const void *)aprop_get_18, (const void *)aprop_get_19,
    (const void *)aprop_get_20, (const void *)aprop_get_21, (const void *)aprop_get_22,
};
static const void * const aei_s2_vtbl[] = { AID_VTBL_HEAD, (const void *)aprop_get_23 };
static const void * const aei_s3_vtbl[] = { AID_VTBL_HEAD, (const void *)aprop_get_24, (const void *)aprop_get_25, (const void *)aprop_get_26, (const void *)aprop_get_27 };
static const void * const aei_s4_vtbl[] = { AID_VTBL_HEAD, (const void *)aprop_get_28, (const void *)aprop_get_29 };
static const void * const aei_s5_vtbl[] = { AID_VTBL_HEAD, (const void *)aprop_get_30, (const void *)aprop_get_31, (const void *)aprop_get_32, (const void *)aprop_get_33, (const void *)aprop_get_34, (const void *)aprop_get_35 };
static const void * const aei_s6_vtbl[] = { AID_VTBL_HEAD, (const void *)aprop_get_36 };
static const void * const aei_s7_vtbl[] = { AID_VTBL_HEAD, (const void *)aprop_get_37 };
static const void * const aei_s8_vtbl[] = { AID_VTBL_HEAD, (const void *)aprop_get_38 };
static const void * const ecpi_vtbl[]   = { AID_VTBL_HEAD, (const void *)aprop_get_39 };
static const void * const rvpi_vtbl[]   = { AID_VTBL_HEAD, (const void *)aprop_get_40, (const void *)aprop_get_41, (const void *)aprop_get_42, (const void *)aprop_get_43, (const void *)aprop_get_44, (const void *)aprop_get_45 };
static const void * const sipi_vtbl[]   = { AID_VTBL_HEAD, (const void *)aprop_get_46, (const void *)aprop_get_47 };
static const void * const tpi_vtbl[]    = { AID_VTBL_HEAD, (const void *)aprop_get_48 };
static const void * const vpi_vtbl[]    = { AID_VTBL_HEAD, (const void *)aprop_get_49, (const void *)aprop_get_50 };

struct aei_factory
{
    IActivationFactory IActivationFactory_iface;
    struct aid_iface s1, s2, s3, s4, s5, s6, s7, s8;
};
static struct aei_factory aei_factory_obj;

static HRESULT WINAPI aei_af_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct aei_factory *f = CONTAINING_RECORD( i, struct aei_factory, IActivationFactory_iface );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics ))  { *o = &f->s1; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics2 )) { *o = &f->s2; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics3 )) { *o = &f->s3; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics4 )) { *o = &f->s4; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics5 )) { *o = &f->s5; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics6 )) { *o = &f->s6; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics7 )) { *o = &f->s7; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutomationElementIdentifiersStatics8 )) { *o = &f->s8; return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static const IActivationFactoryVtbl aei_af_vtbl =
{ aei_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids,
  xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
static struct aei_factory aei_factory_obj = {
    { &aei_af_vtbl },
    { aei_s1_vtbl, &aei_factory_obj.IActivationFactory_iface },
    { aei_s2_vtbl, &aei_factory_obj.IActivationFactory_iface },
    { aei_s3_vtbl, &aei_factory_obj.IActivationFactory_iface },
    { aei_s4_vtbl, &aei_factory_obj.IActivationFactory_iface },
    { aei_s5_vtbl, &aei_factory_obj.IActivationFactory_iface },
    { aei_s6_vtbl, &aei_factory_obj.IActivationFactory_iface },
    { aei_s7_vtbl, &aei_factory_obj.IActivationFactory_iface },
    { aei_s8_vtbl, &aei_factory_obj.IActivationFactory_iface },
};

struct single_aid_factory
{
    IActivationFactory IActivationFactory_iface;
    const IID *statics_iid;
    struct aid_iface statics;
};

static HRESULT WINAPI single_aid_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct single_aid_factory *f = CONTAINING_RECORD( i, struct single_aid_factory, IActivationFactory_iface );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, f->statics_iid )) { *o = &f->statics; return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static const IActivationFactoryVtbl single_aid_vtbl =
{ single_aid_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids,
  xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };

static struct single_aid_factory ecpi_factory_obj = { { &single_aid_vtbl }, &IID_IExpandCollapsePatternIdentifiersStatics, { ecpi_vtbl, &ecpi_factory_obj.IActivationFactory_iface } };
static struct single_aid_factory rvpi_factory_obj = { { &single_aid_vtbl }, &IID_IRangeValuePatternIdentifiersStatics,     { rvpi_vtbl, &rvpi_factory_obj.IActivationFactory_iface } };
static struct single_aid_factory sipi_factory_obj = { { &single_aid_vtbl }, &IID_ISelectionItemPatternIdentifiersStatics,  { sipi_vtbl, &sipi_factory_obj.IActivationFactory_iface } };
static struct single_aid_factory tpi_factory_obj  = { { &single_aid_vtbl }, &IID_ITogglePatternIdentifiersStatics,         { tpi_vtbl,  &tpi_factory_obj.IActivationFactory_iface } };
static struct single_aid_factory vpi_factory_obj  = { { &single_aid_vtbl }, &IID_IValuePatternIdentifiersStatics,          { vpi_vtbl,  &vpi_factory_obj.IActivationFactory_iface } };

HRESULT xaml_automation_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    static const struct { const WCHAR *name; IActivationFactory *factory; } table[] =
    {
        /* Windows.UI.Xaml.Automation */
        { L"Windows.UI.Xaml.Automation.AutomationProperty",                     &aprop_factory },
        { L"Windows.UI.Xaml.Automation.AutomationAnnotation",                   &aann_factory },
        { L"Windows.UI.Xaml.Automation.AutomationProperties",                   &ap_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.AutomationElementIdentifiers",           &aei_factory_obj.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.ExpandCollapsePatternIdentifiers",       &ecpi_factory_obj.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.RangeValuePatternIdentifiers",           &rvpi_factory_obj.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.SelectionItemPatternIdentifiers",        &sipi_factory_obj.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.TogglePatternIdentifiers",               &tpi_factory_obj.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.ValuePatternIdentifiers",                &vpi_factory_obj.IActivationFactory_iface },
        /* Windows.UI.Xaml.Automation.Peers */
        { L"Windows.UI.Xaml.Automation.Peers.AutomationPeerAnnotation",         &pann_factory },
        { L"Windows.UI.Xaml.Automation.Peers.AutomationPeer",                   &peer_factory_obj.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.FrameworkElementAutomationPeer",   &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ButtonBaseAutomationPeer",         &bb_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ButtonAutomationPeer",             &btn_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ItemsControlAutomationPeer",       &ic_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.SelectorAutomationPeer",           &sel_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ListViewBaseAutomationPeer",       &lvb_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ListViewAutomationPeer",           &lv_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ListViewItemAutomationPeer",       &lvi_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.GridViewItemAutomationPeer",       &gvi_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ItemAutomationPeer",               &item_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.RangeBaseAutomationPeer",          &rb_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.SliderAutomationPeer",             &sl_peer_factory.IActivationFactory_iface },
        /* Extra concrete companion peer names (fallback to FrameworkElementAutomationPeer) */
        { L"Windows.UI.Xaml.Automation.Peers.ToggleButtonAutomationPeer",       &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ScrollViewerAutomationPeer",       &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.TextBlockAutomationPeer",          &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.TextBoxAutomationPeer",            &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ComboBoxAutomationPeer",           &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.SelectorItemAutomationPeer",       &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.PopupAutomationPeer",              &fe_peer_factory.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Automation.Peers.ImageAutomationPeer",              &fe_peer_factory.IActivationFactory_iface },
    };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE( table ); i++)
        if (!wcscmp( class_name, table[i].name ))
            return IActivationFactory_QueryInterface( table[i].factory, riid, out );

    return CLASS_E_CLASSNOTAVAILABLE;
}
