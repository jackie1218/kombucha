/* WinRT Windows.ApplicationModel.DataTransfer (twinapi.appcore) implementation
 *
 * Copyright 2026 Alistair Leslie-Hughes
 * Copyright 2026 Wine contributors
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

WINE_DEFAULT_DEBUG_CHANNEL(twinapi);

/* =========================================================================
 * ShareUIOptions
 * ========================================================================= */

struct share_ui_options
{
    IShareUIOptions IShareUIOptions_iface;
    LONG ref;
    SRWLOCK lock;
    ShareUITheme theme;
    IReference_Rect *selection_rect;
};

static inline struct share_ui_options *impl_from_IShareUIOptions( IShareUIOptions *iface )
{
    return CONTAINING_RECORD( iface, struct share_ui_options, IShareUIOptions_iface );
}

static HRESULT WINAPI share_ui_options_QueryInterface( IShareUIOptions *iface, REFIID iid, void **out )
{
    struct share_ui_options *impl = impl_from_IShareUIOptions( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IShareUIOptions ))
    {
        *out = &impl->IShareUIOptions_iface;
        IShareUIOptions_AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI share_ui_options_AddRef( IShareUIOptions *iface )
{
    struct share_ui_options *impl = impl_from_IShareUIOptions( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI share_ui_options_Release( IShareUIOptions *iface )
{
    struct share_ui_options *impl = impl_from_IShareUIOptions( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->selection_rect) IReference_Rect_Release( impl->selection_rect );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI share_ui_options_GetIids( IShareUIOptions *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IShareUIOptions;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI share_ui_options_GetRuntimeClassName( IShareUIOptions *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareUIOptions,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareUIOptions ),
                                class_name );
}

static HRESULT WINAPI share_ui_options_GetTrustLevel( IShareUIOptions *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI share_ui_options_get_Theme( IShareUIOptions *iface, ShareUITheme *value )
{
    struct share_ui_options *impl = impl_from_IShareUIOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->theme;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI share_ui_options_put_Theme( IShareUIOptions *iface, ShareUITheme value )
{
    struct share_ui_options *impl = impl_from_IShareUIOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->theme = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI share_ui_options_get_SelectionRect( IShareUIOptions *iface, IReference_Rect **value )
{
    struct share_ui_options *impl = impl_from_IShareUIOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->selection_rect;
    if (*value) IReference_Rect_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI share_ui_options_put_SelectionRect( IShareUIOptions *iface, IReference_Rect *value )
{
    struct share_ui_options *impl = impl_from_IShareUIOptions( iface );
    IReference_Rect *old;
    if (value) IReference_Rect_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->selection_rect;
    impl->selection_rect = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IReference_Rect_Release( old );
    return S_OK;
}

static const struct IShareUIOptionsVtbl share_ui_options_vtbl =
{
    share_ui_options_QueryInterface,
    share_ui_options_AddRef,
    share_ui_options_Release,
    share_ui_options_GetIids,
    share_ui_options_GetRuntimeClassName,
    share_ui_options_GetTrustLevel,
    share_ui_options_get_Theme,
    share_ui_options_put_Theme,
    share_ui_options_get_SelectionRect,
    share_ui_options_put_SelectionRect,
};

struct share_ui_options_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct share_ui_options_factory_impl *impl_from_suo_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct share_ui_options_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI suo_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI suo_af_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_suo_af( iface )->ref );
}

static ULONG WINAPI suo_af_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_suo_af( iface )->ref );
}

static HRESULT WINAPI suo_af_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IActivationFactory;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI suo_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareUIOptions,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareUIOptions ),
                                class_name );
}

static HRESULT WINAPI suo_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI suo_af_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct share_ui_options *impl;

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IShareUIOptions_iface.lpVtbl = &share_ui_options_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->theme = ShareUITheme_Default;
    *instance = (IInspectable *)&impl->IShareUIOptions_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl suo_af_vtbl =
{
    suo_af_QueryInterface,
    suo_af_AddRef,
    suo_af_Release,
    suo_af_GetIids,
    suo_af_GetRuntimeClassName,
    suo_af_GetTrustLevel,
    suo_af_ActivateInstance,
};

static struct share_ui_options_factory_impl share_ui_options_factory_obj =
{
    { &suo_af_vtbl },
    1,
};

IActivationFactory *share_ui_options_factory = &share_ui_options_factory_obj.IActivationFactory_iface;

/* =========================================================================
 * ShareProvider
 * ========================================================================= */

struct share_provider
{
    IShareProvider IShareProvider_iface;
    LONG ref;
    SRWLOCK lock;
    HSTRING title;
    IRandomAccessStreamReference *display_icon;
    Color background_color;
    IShareProviderHandler *handler;
    IInspectable *tag;
};

static inline struct share_provider *impl_from_IShareProvider( IShareProvider *iface )
{
    return CONTAINING_RECORD( iface, struct share_provider, IShareProvider_iface );
}

static HRESULT WINAPI share_provider_QueryInterface( IShareProvider *iface, REFIID iid, void **out )
{
    struct share_provider *impl = impl_from_IShareProvider( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IShareProvider ))
    {
        *out = &impl->IShareProvider_iface;
        IShareProvider_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI share_provider_AddRef( IShareProvider *iface )
{
    return InterlockedIncrement( &impl_from_IShareProvider( iface )->ref );
}

static ULONG WINAPI share_provider_Release( IShareProvider *iface )
{
    struct share_provider *impl = impl_from_IShareProvider( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->title );
        if (impl->display_icon) IRandomAccessStreamReference_Release( impl->display_icon );
        if (impl->handler) IShareProviderHandler_Release( impl->handler );
        if (impl->tag) IInspectable_Release( impl->tag );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI share_provider_GetIids( IShareProvider *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IShareProvider;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI share_provider_GetRuntimeClassName( IShareProvider *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareProvider,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareProvider ),
                                class_name );
}

static HRESULT WINAPI share_provider_GetTrustLevel( IShareProvider *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI share_provider_get_Title( IShareProvider *iface, HSTRING *value )
{
    struct share_provider *impl = impl_from_IShareProvider( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->title, value );
}

static HRESULT WINAPI share_provider_get_DisplayIcon( IShareProvider *iface, IRandomAccessStreamReference **value )
{
    struct share_provider *impl = impl_from_IShareProvider( iface );
    if (!value) return E_POINTER;
    *value = impl->display_icon;
    if (*value) IRandomAccessStreamReference_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI share_provider_get_BackgroundColor( IShareProvider *iface, Color *value )
{
    struct share_provider *impl = impl_from_IShareProvider( iface );
    if (!value) return E_POINTER;
    *value = impl->background_color;
    return S_OK;
}

static HRESULT WINAPI share_provider_get_Tag( IShareProvider *iface, IInspectable **value )
{
    struct share_provider *impl = impl_from_IShareProvider( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->tag;
    if (*value) IInspectable_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI share_provider_put_Tag( IShareProvider *iface, IInspectable *value )
{
    struct share_provider *impl = impl_from_IShareProvider( iface );
    IInspectable *old;
    if (value) IInspectable_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->tag;
    impl->tag = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IInspectable_Release( old );
    return S_OK;
}

static const struct IShareProviderVtbl share_provider_vtbl =
{
    share_provider_QueryInterface,
    share_provider_AddRef,
    share_provider_Release,
    share_provider_GetIids,
    share_provider_GetRuntimeClassName,
    share_provider_GetTrustLevel,
    share_provider_get_Title,
    share_provider_get_DisplayIcon,
    share_provider_get_BackgroundColor,
    share_provider_get_Tag,
    share_provider_put_Tag,
};

struct share_provider_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IShareProviderFactory IShareProviderFactory_iface;
    LONG ref;
};

static inline struct share_provider_factory_impl *impl_from_sp_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct share_provider_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI sp_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct share_provider_factory_impl *impl = impl_from_sp_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IShareProviderFactory ))
    {
        *out = &impl->IShareProviderFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sp_af_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_sp_af( iface )->ref );
}

static ULONG WINAPI sp_af_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_sp_af( iface )->ref );
}

static HRESULT WINAPI sp_af_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IActivationFactory;
    ret[1] = IID_IShareProviderFactory;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI sp_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareProvider,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareProvider ),
                                class_name );
}

static HRESULT WINAPI sp_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sp_af_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl sp_af_vtbl =
{
    sp_af_QueryInterface,
    sp_af_AddRef,
    sp_af_Release,
    sp_af_GetIids,
    sp_af_GetRuntimeClassName,
    sp_af_GetTrustLevel,
    sp_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( sp_factory, IShareProviderFactory, struct share_provider_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI sp_factory_Create( IShareProviderFactory *iface, HSTRING title,
    IRandomAccessStreamReference *display_icon, Color background_color,
    IShareProviderHandler *handler, IShareProvider **result )
{
    struct share_provider *impl;
    HRESULT hr;

    TRACE( "iface %p, title %s, display_icon %p, handler %p, result %p.\n",
           iface, debugstr_hstring( title ), display_icon, handler, result );

    if (!result) return E_POINTER;
    *result = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IShareProvider_iface.lpVtbl = &share_provider_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    if (title && FAILED(hr = WindowsDuplicateString( title, &impl->title )))
    {
        free( impl );
        return hr;
    }
    impl->display_icon = display_icon;
    if (display_icon) IRandomAccessStreamReference_AddRef( display_icon );
    impl->background_color = background_color;
    impl->handler = handler;
    if (handler) IShareProviderHandler_AddRef( handler );
    *result = &impl->IShareProvider_iface;
    return S_OK;
}

static const struct IShareProviderFactoryVtbl sp_factory_vtbl =
{
    sp_factory_QueryInterface,
    sp_factory_AddRef,
    sp_factory_Release,
    sp_factory_GetIids,
    sp_factory_GetRuntimeClassName,
    sp_factory_GetTrustLevel,
    sp_factory_Create,
};

static struct share_provider_factory_impl share_provider_factory_obj =
{
    { &sp_af_vtbl },
    { &sp_factory_vtbl },
    1,
};

IActivationFactory *share_provider_factory = &share_provider_factory_obj.IActivationFactory_iface;

/* =========================================================================
 * DataRequestDeferral, DataRequest, DataRequestedEventArgs
 * ========================================================================= */

struct data_request
{
    IDataRequest IDataRequest_iface;
    LONG ref;
    SRWLOCK lock;
    IDataPackage *data;
    DateTime deadline;
    HSTRING failure_text;
    LONG pending_deferrals;
};

struct data_request_deferral
{
    IDataRequestDeferral IDataRequestDeferral_iface;
    LONG ref;
    struct data_request *request;
    LONG completed;
};

static inline struct data_request_deferral *impl_from_IDataRequestDeferral( IDataRequestDeferral *iface )
{
    return CONTAINING_RECORD( iface, struct data_request_deferral, IDataRequestDeferral_iface );
}

static HRESULT WINAPI drd_QueryInterface( IDataRequestDeferral *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDataRequestDeferral ))
    {
        *out = iface;
        IDataRequestDeferral_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI drd_AddRef( IDataRequestDeferral *iface )
{
    return InterlockedIncrement( &impl_from_IDataRequestDeferral( iface )->ref );
}

static ULONG WINAPI drd_Release( IDataRequestDeferral *iface )
{
    struct data_request_deferral *impl = impl_from_IDataRequestDeferral( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->request) IDataRequest_Release( &impl->request->IDataRequest_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI drd_GetIids( IDataRequestDeferral *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IDataRequestDeferral;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI drd_GetRuntimeClassName( IDataRequestDeferral *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataRequestDeferral,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataRequestDeferral ),
                                class_name );
}

static HRESULT WINAPI drd_GetTrustLevel( IDataRequestDeferral *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI drd_Complete( IDataRequestDeferral *iface )
{
    struct data_request_deferral *impl = impl_from_IDataRequestDeferral( iface );
    TRACE( "iface %p.\n", iface );
    if (!InterlockedExchange( &impl->completed, 1 ) && impl->request)
        InterlockedDecrement( &impl->request->pending_deferrals );
    return S_OK;
}

static const struct IDataRequestDeferralVtbl data_request_deferral_vtbl =
{
    drd_QueryInterface,
    drd_AddRef,
    drd_Release,
    drd_GetIids,
    drd_GetRuntimeClassName,
    drd_GetTrustLevel,
    drd_Complete,
};

static inline struct data_request *impl_from_IDataRequest( IDataRequest *iface )
{
    return CONTAINING_RECORD( iface, struct data_request, IDataRequest_iface );
}

static HRESULT WINAPI dr_QueryInterface( IDataRequest *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDataRequest ))
    {
        *out = iface;
        IDataRequest_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dr_AddRef( IDataRequest *iface )
{
    return InterlockedIncrement( &impl_from_IDataRequest( iface )->ref );
}

static ULONG WINAPI dr_Release( IDataRequest *iface )
{
    struct data_request *impl = impl_from_IDataRequest( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->data) IDataPackage_Release( impl->data );
        WindowsDeleteString( impl->failure_text );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI dr_GetIids( IDataRequest *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IDataRequest;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI dr_GetRuntimeClassName( IDataRequest *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataRequest,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataRequest ),
                                class_name );
}

static HRESULT WINAPI dr_GetTrustLevel( IDataRequest *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dr_get_Data( IDataRequest *iface, IDataPackage **value )
{
    struct data_request *impl = impl_from_IDataRequest( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->data;
    if (*value) IDataPackage_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI dr_put_Data( IDataRequest *iface, IDataPackage *value )
{
    struct data_request *impl = impl_from_IDataRequest( iface );
    IDataPackage *old;
    if (value) IDataPackage_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->data;
    impl->data = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IDataPackage_Release( old );
    return S_OK;
}

static HRESULT WINAPI dr_get_Deadline( IDataRequest *iface, DateTime *value )
{
    struct data_request *impl = impl_from_IDataRequest( iface );
    if (!value) return E_POINTER;
    *value = impl->deadline;
    return S_OK;
}

static HRESULT WINAPI dr_FailWithDisplayText( IDataRequest *iface, HSTRING value )
{
    struct data_request *impl = impl_from_IDataRequest( iface );
    HSTRING copy = NULL;
    HRESULT hr;

    TRACE( "iface %p, value %s.\n", iface, debugstr_hstring( value ) );
    if (value && FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->failure_text );
    impl->failure_text = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI dr_GetDeferral( IDataRequest *iface, IDataRequestDeferral **result )
{
    struct data_request *impl = impl_from_IDataRequest( iface );
    struct data_request_deferral *def;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!(def = calloc( 1, sizeof(*def) ))) return E_OUTOFMEMORY;
    def->IDataRequestDeferral_iface.lpVtbl = &data_request_deferral_vtbl;
    def->ref = 1;
    def->request = impl;
    IDataRequest_AddRef( iface );
    InterlockedIncrement( &impl->pending_deferrals );
    *result = &def->IDataRequestDeferral_iface;
    return S_OK;
}

static const struct IDataRequestVtbl data_request_vtbl =
{
    dr_QueryInterface,
    dr_AddRef,
    dr_Release,
    dr_GetIids,
    dr_GetRuntimeClassName,
    dr_GetTrustLevel,
    dr_get_Data,
    dr_put_Data,
    dr_get_Deadline,
    dr_FailWithDisplayText,
    dr_GetDeferral,
};

static HRESULT data_request_create( struct data_request **out )
{
    struct data_request *impl;
    FILETIME ft;
    ULARGE_INTEGER uli;
    HSTRING pkg_cls = NULL;
    IInspectable *insp = NULL;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDataRequest_iface.lpVtbl = &data_request_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );

    GetSystemTimeAsFileTime( &ft );
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    impl->deadline.UniversalTime = (INT64)(uli.QuadPart + 5ULL * 10000000ULL);

    if (SUCCEEDED(WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackage,
                                       wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackage ),
                                       &pkg_cls )))
    {
        if (SUCCEEDED(RoActivateInstance( pkg_cls, &insp )) && insp)
        {
            IInspectable_QueryInterface( insp, &IID_IDataPackage, (void **)&impl->data );
            IInspectable_Release( insp );
        }
        WindowsDeleteString( pkg_cls );
    }

    *out = impl;
    return S_OK;
}

struct data_requested_args
{
    IDataRequestedEventArgs IDataRequestedEventArgs_iface;
    LONG ref;
    struct data_request *request;
};

static inline struct data_requested_args *impl_from_IDataRequestedEventArgs( IDataRequestedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct data_requested_args, IDataRequestedEventArgs_iface );
}

static HRESULT WINAPI drea_QueryInterface( IDataRequestedEventArgs *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDataRequestedEventArgs ))
    {
        *out = iface;
        IDataRequestedEventArgs_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI drea_AddRef( IDataRequestedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IDataRequestedEventArgs( iface )->ref );
}

static ULONG WINAPI drea_Release( IDataRequestedEventArgs *iface )
{
    struct data_requested_args *impl = impl_from_IDataRequestedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->request) IDataRequest_Release( &impl->request->IDataRequest_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI drea_GetIids( IDataRequestedEventArgs *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IDataRequestedEventArgs;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI drea_GetRuntimeClassName( IDataRequestedEventArgs *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataRequestedEventArgs,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataRequestedEventArgs ),
                                class_name );
}

static HRESULT WINAPI drea_GetTrustLevel( IDataRequestedEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI drea_get_Request( IDataRequestedEventArgs *iface, IDataRequest **value )
{
    struct data_requested_args *impl = impl_from_IDataRequestedEventArgs( iface );
    if (!value) return E_POINTER;
    *value = &impl->request->IDataRequest_iface;
    IDataRequest_AddRef( *value );
    return S_OK;
}

static const struct IDataRequestedEventArgsVtbl data_requested_args_vtbl =
{
    drea_QueryInterface,
    drea_AddRef,
    drea_Release,
    drea_GetIids,
    drea_GetRuntimeClassName,
    drea_GetTrustLevel,
    drea_get_Request,
};

/* =========================================================================
 * DataTransferManager instance
 * ========================================================================= */

struct dtm_event_entry
{
    struct list entry;
    EventRegistrationToken token;
    IUnknown *handler;
};

struct data_transfer_manager
{
    IDataTransferManager IDataTransferManager_iface;
    IDataTransferManager2 IDataTransferManager2_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct twinapi_weak_ref *weak_ref;
    LONG ref;
    SRWLOCK lock;
    INT64 next_token;
    struct list data_requested_handlers;
    struct list target_chosen_handlers;
    struct list share_providers_handlers;
};

static inline struct data_transfer_manager *impl_from_IDataTransferManager( IDataTransferManager *iface )
{
    return CONTAINING_RECORD( iface, struct data_transfer_manager, IDataTransferManager_iface );
}

static HRESULT dtm_add_handler( struct data_transfer_manager *impl, struct list *head,
    IUnknown *handler, EventRegistrationToken *token )
{
    struct dtm_event_entry *entry;

    if (!handler) return E_INVALIDARG;
    if (!token) return E_POINTER;
    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    IUnknown_AddRef( handler );

    AcquireSRWLockExclusive( &impl->lock );
    entry->token.value = ++impl->next_token;
    list_add_tail( head, &entry->entry );
    *token = entry->token;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT dtm_remove_handler( struct data_transfer_manager *impl, struct list *head,
    EventRegistrationToken token )
{
    struct dtm_event_entry *e, *found = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( e, head, struct dtm_event_entry, entry )
    {
        if (e->token.value == token.value)
        {
            list_remove( &e->entry );
            found = e;
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (found)
    {
        IUnknown_Release( found->handler );
        free( found );
    }
    return S_OK;
}

static void dtm_free_handler_list( struct list *head )
{
    struct dtm_event_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, head, struct dtm_event_entry, entry )
    {
        list_remove( &e->entry );
        IUnknown_Release( e->handler );
        free( e );
    }
}

static HRESULT WINAPI dtm_QueryInterface( IDataTransferManager *iface, REFIID iid, void **out )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDataTransferManager ))
    {
        *out = &impl->IDataTransferManager_iface;
        IDataTransferManager_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDataTransferManager2 ))
    {
        *out = &impl->IDataTransferManager2_iface;
        IDataTransferManager_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IDataTransferManager_AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dtm_AddRef( IDataTransferManager *iface )
{
    return InterlockedIncrement( &impl_from_IDataTransferManager( iface )->ref );
}

static ULONG WINAPI dtm_Release( IDataTransferManager *iface )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        twinapi_weak_ref_invalidate( &impl->weak_ref );
        dtm_free_handler_list( &impl->data_requested_handlers );
        dtm_free_handler_list( &impl->target_chosen_handlers );
        dtm_free_handler_list( &impl->share_providers_handlers );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI dtm_GetIids( IDataTransferManager *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IDataTransferManager;
    ret[1] = IID_IDataTransferManager2;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI dtm_GetRuntimeClassName( IDataTransferManager *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager ),
                                class_name );
}

static HRESULT WINAPI dtm_GetTrustLevel( IDataTransferManager *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dtm_add_DataRequested( IDataTransferManager *iface,
    ITypedEventHandler_DataTransferManager_DataRequestedEventArgs *handler, EventRegistrationToken *token )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager( iface );
    TRACE( "iface %p, handler %p, token %p.\n", iface, handler, token );
    return dtm_add_handler( impl, &impl->data_requested_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI dtm_remove_DataRequested( IDataTransferManager *iface, EventRegistrationToken token )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager( iface );
    TRACE( "iface %p, token %I64d.\n", iface, token.value );
    return dtm_remove_handler( impl, &impl->data_requested_handlers, token );
}

static HRESULT WINAPI dtm_add_TargetApplicationChosen( IDataTransferManager *iface,
    ITypedEventHandler_DataTransferManager_TargetApplicationChosenEventArgs *handler, EventRegistrationToken *token )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager( iface );
    TRACE( "iface %p, handler %p, token %p.\n", iface, handler, token );
    return dtm_add_handler( impl, &impl->target_chosen_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI dtm_remove_TargetApplicationChosen( IDataTransferManager *iface, EventRegistrationToken token )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager( iface );
    TRACE( "iface %p, token %I64d.\n", iface, token.value );
    return dtm_remove_handler( impl, &impl->target_chosen_handlers, token );
}

static const struct IDataTransferManagerVtbl data_transfer_manager_vtbl =
{
    dtm_QueryInterface,
    dtm_AddRef,
    dtm_Release,
    dtm_GetIids,
    dtm_GetRuntimeClassName,
    dtm_GetTrustLevel,
    dtm_add_DataRequested,
    dtm_remove_DataRequested,
    dtm_add_TargetApplicationChosen,
    dtm_remove_TargetApplicationChosen,
};

DEFINE_IINSPECTABLE( dtm2, IDataTransferManager2, struct data_transfer_manager, IDataTransferManager_iface )

static HRESULT WINAPI dtm2_add_ShareProvidersRequested( IDataTransferManager2 *iface,
    ITypedEventHandler_DataTransferManager_ShareProvidersRequestedEventArgs *handler, EventRegistrationToken *token )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager2( iface );
    TRACE( "iface %p, handler %p, token %p.\n", iface, handler, token );
    return dtm_add_handler( impl, &impl->share_providers_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI dtm2_remove_ShareProvidersRequested( IDataTransferManager2 *iface, EventRegistrationToken token )
{
    struct data_transfer_manager *impl = impl_from_IDataTransferManager2( iface );
    TRACE( "iface %p, token %I64d.\n", iface, token.value );
    return dtm_remove_handler( impl, &impl->share_providers_handlers, token );
}

static const struct IDataTransferManager2Vtbl data_transfer_manager2_vtbl =
{
    dtm2_QueryInterface,
    dtm2_AddRef,
    dtm2_Release,
    dtm2_GetIids,
    dtm2_GetRuntimeClassName,
    dtm2_GetTrustLevel,
    dtm2_add_ShareProvidersRequested,
    dtm2_remove_ShareProvidersRequested,
};

static HRESULT WINAPI dtm_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return dtm_QueryInterface( &CONTAINING_RECORD( i, struct data_transfer_manager, IWeakReferenceSource_iface )->IDataTransferManager_iface, r, o ); }
static ULONG WINAPI dtm_wrs_AddRef( IWeakReferenceSource *i )
{ return dtm_AddRef( &CONTAINING_RECORD( i, struct data_transfer_manager, IWeakReferenceSource_iface )->IDataTransferManager_iface ); }
static ULONG WINAPI dtm_wrs_Release( IWeakReferenceSource *i )
{ return dtm_Release( &CONTAINING_RECORD( i, struct data_transfer_manager, IWeakReferenceSource_iface )->IDataTransferManager_iface ); }
static HRESULT WINAPI dtm_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct data_transfer_manager *impl = CONTAINING_RECORD( i, struct data_transfer_manager, IWeakReferenceSource_iface );
    return twinapi_weak_ref_get( &impl->weak_ref, (IUnknown *)&impl->IDataTransferManager_iface, wr );
}
static const IWeakReferenceSourceVtbl dtm_wrs_vtbl =
{ dtm_wrs_QI, dtm_wrs_AddRef, dtm_wrs_Release, dtm_wrs_GetWeakReference };

static HRESULT dtm_create( struct data_transfer_manager **out )
{
    struct data_transfer_manager *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDataTransferManager_iface.lpVtbl = &data_transfer_manager_vtbl;
    impl->IDataTransferManager2_iface.lpVtbl = &data_transfer_manager2_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &dtm_wrs_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    list_init( &impl->data_requested_handlers );
    list_init( &impl->target_chosen_handlers );
    list_init( &impl->share_providers_handlers );
    *out = impl;
    return S_OK;
}

static HRESULT dtm_invoke_share_ui( struct data_transfer_manager *dtm )
{
    struct data_request *req = NULL;
    struct data_requested_args *args = NULL;
    struct dtm_event_entry *e;
    ITypedEventHandler_DataTransferManager_DataRequestedEventArgs **snapshot = NULL;
    size_t count = 0, i = 0;
    HRESULT hr;

    if (!dtm) return S_OK;

    AcquireSRWLockShared( &dtm->lock );
    LIST_FOR_EACH_ENTRY( e, &dtm->data_requested_handlers, struct dtm_event_entry, entry )
        count++;
    if (count)
    {
        if ((snapshot = calloc( count, sizeof(*snapshot) )))
        {
            LIST_FOR_EACH_ENTRY( e, &dtm->data_requested_handlers, struct dtm_event_entry, entry )
            {
                snapshot[i] = (ITypedEventHandler_DataTransferManager_DataRequestedEventArgs *)e->handler;
                IUnknown_AddRef( e->handler );
                i++;
            }
        }
    }
    ReleaseSRWLockShared( &dtm->lock );

    if (!count) return S_OK;
    if (!snapshot) return E_OUTOFMEMORY;

    if (FAILED(hr = data_request_create( &req )))
    {
        for (i = 0; i < count; i++)
            ITypedEventHandler_DataTransferManager_DataRequestedEventArgs_Release( snapshot[i] );
        free( snapshot );
        return hr;
    }

    if (!(args = calloc( 1, sizeof(*args) )))
    {
        IDataRequest_Release( &req->IDataRequest_iface );
        for (i = 0; i < count; i++)
            ITypedEventHandler_DataTransferManager_DataRequestedEventArgs_Release( snapshot[i] );
        free( snapshot );
        return E_OUTOFMEMORY;
    }
    args->IDataRequestedEventArgs_iface.lpVtbl = &data_requested_args_vtbl;
    args->ref = 1;
    args->request = req;

    for (i = 0; i < count; i++)
    {
        ITypedEventHandler_DataTransferManager_DataRequestedEventArgs_Invoke(
            snapshot[i], &dtm->IDataTransferManager_iface, &args->IDataRequestedEventArgs_iface );
        ITypedEventHandler_DataTransferManager_DataRequestedEventArgs_Release( snapshot[i] );
    }
    free( snapshot );
    IDataRequestedEventArgs_Release( &args->IDataRequestedEventArgs_iface );
    return S_OK;
}

/* =========================================================================
 * Per-window / per-view DataTransferManager registry
 * ========================================================================= */

struct dtm_registry_entry
{
    struct list entry;
    HWND hwnd;
    DWORD tid;
    struct data_transfer_manager *dtm;
};

static SRWLOCK dtm_registry_lock = SRWLOCK_INIT;
static struct list dtm_registry = LIST_INIT( dtm_registry );

static HRESULT dtm_get_or_create( HWND hwnd, DWORD tid, struct data_transfer_manager **out )
{
    struct dtm_registry_entry *e, *new_entry;
    struct data_transfer_manager *dtm = NULL;
    HRESULT hr;

    AcquireSRWLockExclusive( &dtm_registry_lock );
    LIST_FOR_EACH_ENTRY( e, &dtm_registry, struct dtm_registry_entry, entry )
    {
        if (e->hwnd == hwnd && e->tid == tid)
        {
            dtm = e->dtm;
            IDataTransferManager_AddRef( &dtm->IDataTransferManager_iface );
            ReleaseSRWLockExclusive( &dtm_registry_lock );
            *out = dtm;
            return S_OK;
        }
    }

    if (FAILED(hr = dtm_create( &dtm )))
    {
        ReleaseSRWLockExclusive( &dtm_registry_lock );
        return hr;
    }
    if (!(new_entry = calloc( 1, sizeof(*new_entry) )))
    {
        ReleaseSRWLockExclusive( &dtm_registry_lock );
        IDataTransferManager_Release( &dtm->IDataTransferManager_iface );
        return E_OUTOFMEMORY;
    }
    new_entry->hwnd = hwnd;
    new_entry->tid = tid;
    new_entry->dtm = dtm;
    IDataTransferManager_AddRef( &dtm->IDataTransferManager_iface );
    list_add_tail( &dtm_registry, &new_entry->entry );
    ReleaseSRWLockExclusive( &dtm_registry_lock );

    *out = dtm;
    return S_OK;
}

static struct data_transfer_manager *dtm_find( HWND hwnd, DWORD tid )
{
    struct dtm_registry_entry *e;
    struct data_transfer_manager *dtm = NULL;

    AcquireSRWLockShared( &dtm_registry_lock );
    LIST_FOR_EACH_ENTRY( e, &dtm_registry, struct dtm_registry_entry, entry )
    {
        if (e->hwnd == hwnd && e->tid == tid)
        {
            dtm = e->dtm;
            IDataTransferManager_AddRef( &dtm->IDataTransferManager_iface );
            break;
        }
    }
    ReleaseSRWLockShared( &dtm_registry_lock );
    return dtm;
}

/* =========================================================================
 * DataTransferManager factory & statics (1..3) + interop
 * ========================================================================= */

struct data_transfer_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IDataTransferManagerStatics IDataTransferManagerStatics_iface;
    IDataTransferManagerStatics2 IDataTransferManagerStatics2_iface;
    IDataTransferManagerStatics3 IDataTransferManagerStatics3_iface;
    IDataTransferManagerInterop IDataTransferManagerInterop_iface;
    LONG ref;
};

static inline struct data_transfer_manager_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct data_transfer_manager_statics, IActivationFactory_iface );
}

static inline struct data_transfer_manager_statics *impl_from_IDataTransferManagerInterop( IDataTransferManagerInterop *iface )
{
    return CONTAINING_RECORD( iface, struct data_transfer_manager_statics, IDataTransferManagerInterop_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct data_transfer_manager_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDataTransferManagerStatics ))
    {
        *out = &impl->IDataTransferManagerStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDataTransferManagerStatics2 ))
    {
        *out = &impl->IDataTransferManagerStatics2_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDataTransferManagerStatics3 ))
    {
        *out = &impl->IDataTransferManagerStatics3_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDataTransferManagerInterop ))
    {
        *out = &impl->IDataTransferManagerInterop_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    TRACE( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct data_transfer_manager_statics *impl = impl_from_IActivationFactory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct data_transfer_manager_statics *impl = impl_from_IActivationFactory( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 4 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IActivationFactory;
    ret[1] = IID_IDataTransferManagerStatics;
    ret[2] = IID_IDataTransferManagerStatics2;
    ret[3] = IID_IDataTransferManagerStatics3;
    *iid_count = 4;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager,
                                wcslen( RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager ),
                                class_name );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( dtm_statics, IDataTransferManagerStatics,
                     struct data_transfer_manager_statics, IActivationFactory_iface )

static HRESULT dtm_show_share_ui_current_view( void )
{
    struct data_transfer_manager *dtm;
    HRESULT hr;

    dtm = dtm_find( NULL, GetCurrentThreadId() );
    if (!dtm)
    {
        HWND active = GetActiveWindow();
        if (active) dtm = dtm_find( active, 0 );
    }
    if (!dtm) return S_OK;

    hr = dtm_invoke_share_ui( dtm );
    IDataTransferManager_Release( &dtm->IDataTransferManager_iface );
    return hr;
}

static HRESULT WINAPI dtm_statics_ShowShareUI( IDataTransferManagerStatics *iface )
{
    TRACE( "iface %p.\n", iface );
    return dtm_show_share_ui_current_view();
}

static HRESULT WINAPI dtm_statics_GetForCurrentView( IDataTransferManagerStatics *iface,
    IDataTransferManager **result )
{
    struct data_transfer_manager *dtm;
    HRESULT hr;

    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = NULL;

    if (FAILED(hr = dtm_get_or_create( NULL, GetCurrentThreadId(), &dtm ))) return hr;
    *result = &dtm->IDataTransferManager_iface;
    return S_OK;
}

static const struct IDataTransferManagerStaticsVtbl data_transfer_manager_statics_vtbl =
{
    dtm_statics_QueryInterface,
    dtm_statics_AddRef,
    dtm_statics_Release,
    dtm_statics_GetIids,
    dtm_statics_GetRuntimeClassName,
    dtm_statics_GetTrustLevel,
    dtm_statics_ShowShareUI,
    dtm_statics_GetForCurrentView,
};

DEFINE_IINSPECTABLE( dtm_statics2, IDataTransferManagerStatics2,
                     struct data_transfer_manager_statics, IActivationFactory_iface )

static HRESULT WINAPI dtm_statics2_IsSupported( IDataTransferManagerStatics2 *iface, boolean *result )
{
    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = TRUE;
    return S_OK;
}

static const struct IDataTransferManagerStatics2Vtbl data_transfer_manager_statics2_vtbl =
{
    dtm_statics2_QueryInterface,
    dtm_statics2_AddRef,
    dtm_statics2_Release,
    dtm_statics2_GetIids,
    dtm_statics2_GetRuntimeClassName,
    dtm_statics2_GetTrustLevel,
    dtm_statics2_IsSupported,
};

DEFINE_IINSPECTABLE( dtm_statics3, IDataTransferManagerStatics3,
                     struct data_transfer_manager_statics, IActivationFactory_iface )

static HRESULT WINAPI dtm_statics3_ShowShareUIWithOptions( IDataTransferManagerStatics3 *iface,
    IShareUIOptions *options )
{
    TRACE( "iface %p, options %p.\n", iface, options );
    return dtm_show_share_ui_current_view();
}

static const struct IDataTransferManagerStatics3Vtbl data_transfer_manager_statics3_vtbl =
{
    dtm_statics3_QueryInterface,
    dtm_statics3_AddRef,
    dtm_statics3_Release,
    dtm_statics3_GetIids,
    dtm_statics3_GetRuntimeClassName,
    dtm_statics3_GetTrustLevel,
    dtm_statics3_ShowShareUIWithOptions,
};

static HRESULT WINAPI dtm_interop_QueryInterface( IDataTransferManagerInterop *iface, REFIID iid, void **out )
{
    struct data_transfer_manager_statics *impl = impl_from_IDataTransferManagerInterop( iface );
    return factory_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI dtm_interop_AddRef( IDataTransferManagerInterop *iface )
{
    struct data_transfer_manager_statics *impl = impl_from_IDataTransferManagerInterop( iface );
    return factory_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI dtm_interop_Release( IDataTransferManagerInterop *iface )
{
    struct data_transfer_manager_statics *impl = impl_from_IDataTransferManagerInterop( iface );
    return factory_Release( &impl->IActivationFactory_iface );
}

static HRESULT WINAPI dtm_interop_GetForWindow( IDataTransferManagerInterop *iface,
    HWND appWindow, REFIID iid, void **result )
{
    struct data_transfer_manager *dtm;
    HRESULT hr;

    TRACE( "iface %p, appWindow %p, iid %s, result %p.\n", iface, appWindow, debugstr_guid( iid ), result );

    if (!result) return E_POINTER;
    *result = NULL;
    if (!appWindow || !iid) return E_INVALIDARG;

    if (FAILED(hr = dtm_get_or_create( appWindow, 0, &dtm ))) return hr;
    hr = IDataTransferManager_QueryInterface( &dtm->IDataTransferManager_iface, iid, result );
    IDataTransferManager_Release( &dtm->IDataTransferManager_iface );
    return hr;
}

static HRESULT WINAPI dtm_interop_ShowShareUIForWindow( IDataTransferManagerInterop *iface, HWND appWindow )
{
    struct data_transfer_manager *dtm;
    HRESULT hr;

    TRACE( "iface %p, appWindow %p.\n", iface, appWindow );

    if (!appWindow) return E_INVALIDARG;
    if (!(dtm = dtm_find( appWindow, 0 ))) return S_OK;

    hr = dtm_invoke_share_ui( dtm );
    IDataTransferManager_Release( &dtm->IDataTransferManager_iface );
    return hr;
}

static const IDataTransferManagerInteropVtbl data_transfer_manager_interop_vtbl =
{
    dtm_interop_QueryInterface,
    dtm_interop_AddRef,
    dtm_interop_Release,
    dtm_interop_GetForWindow,
    dtm_interop_ShowShareUIForWindow,
};

static struct data_transfer_manager_statics data_transfer_manager_statics =
{
    { &factory_vtbl },
    { &data_transfer_manager_statics_vtbl },
    { &data_transfer_manager_statics2_vtbl },
    { &data_transfer_manager_statics3_vtbl },
    { &data_transfer_manager_interop_vtbl },
    1,
};

IActivationFactory *data_transfer_manager_statics_factory = &data_transfer_manager_statics.IActivationFactory_iface;
