/* WinRT Windows.ApplicationModel.UserActivities implementation
 *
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

static DateTime ua_now_datetime( void )
{
    FILETIME ft;
    ULARGE_INTEGER uli;
    DateTime dt;

    GetSystemTimeAsFileTime( &ft );
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    dt.UniversalTime = (INT64)uli.QuadPart;
    return dt;
}

/* =========================================================================
 * IReference<DateTime> helper
 * ========================================================================= */

struct datetime_ref
{
    IReference_DateTime IReference_DateTime_iface;
    LONG ref;
    DateTime value;
};

static inline struct datetime_ref *impl_from_IReference_DateTime( IReference_DateTime *iface )
{
    return CONTAINING_RECORD( iface, struct datetime_ref, IReference_DateTime_iface );
}

static HRESULT WINAPI dt_ref_QueryInterface( IReference_DateTime *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IReference_DateTime ))
    {
        *out = iface;
        IReference_DateTime_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dt_ref_AddRef( IReference_DateTime *iface )
{
    return InterlockedIncrement( &impl_from_IReference_DateTime( iface )->ref );
}

static ULONG WINAPI dt_ref_Release( IReference_DateTime *iface )
{
    struct datetime_ref *impl = impl_from_IReference_DateTime( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI dt_ref_GetIids( IReference_DateTime *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IReference_DateTime;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI dt_ref_GetRuntimeClassName( IReference_DateTime *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.IReference`1<Windows.Foundation.DateTime>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI dt_ref_GetTrustLevel( IReference_DateTime *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dt_ref_get_Value( IReference_DateTime *iface, DateTime *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IReference_DateTime( iface )->value;
    return S_OK;
}

static const struct IReference_DateTimeVtbl dt_ref_vtbl =
{
    dt_ref_QueryInterface,
    dt_ref_AddRef,
    dt_ref_Release,
    dt_ref_GetIids,
    dt_ref_GetRuntimeClassName,
    dt_ref_GetTrustLevel,
    dt_ref_get_Value,
};

static HRESULT datetime_ref_create( DateTime value, IReference_DateTime **out )
{
    struct datetime_ref *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IReference_DateTime_iface.lpVtbl = &dt_ref_vtbl;
    impl->ref = 1;
    impl->value = value;
    *out = &impl->IReference_DateTime_iface;
    return S_OK;
}

/* =========================================================================
 * UserActivityAttribution
 * ========================================================================= */

struct ua_attribution
{
    IUserActivityAttribution IUserActivityAttribution_iface;
    LONG ref;
    SRWLOCK lock;
    IUriRuntimeClass *icon_uri;
    HSTRING alternate_text;
    boolean add_image_query;
};

static inline struct ua_attribution *impl_from_IUserActivityAttribution( IUserActivityAttribution *iface )
{
    return CONTAINING_RECORD( iface, struct ua_attribution, IUserActivityAttribution_iface );
}

static HRESULT WINAPI ua_attr_QueryInterface( IUserActivityAttribution *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUserActivityAttribution ))
    {
        *out = iface;
        IUserActivityAttribution_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_attr_AddRef( IUserActivityAttribution *iface )
{
    return InterlockedIncrement( &impl_from_IUserActivityAttribution( iface )->ref );
}

static ULONG WINAPI ua_attr_Release( IUserActivityAttribution *iface )
{
    struct ua_attribution *impl = impl_from_IUserActivityAttribution( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->icon_uri) IUriRuntimeClass_Release( impl->icon_uri );
        WindowsDeleteString( impl->alternate_text );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_attr_GetIids( IUserActivityAttribution *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IUserActivityAttribution;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_attr_GetRuntimeClassName( IUserActivityAttribution *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityAttribution,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityAttribution ),
                                class_name );
}

static HRESULT WINAPI ua_attr_GetTrustLevel( IUserActivityAttribution *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_attr_get_IconUri( IUserActivityAttribution *iface, IUriRuntimeClass **value )
{
    struct ua_attribution *impl = impl_from_IUserActivityAttribution( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->icon_uri;
    if (*value) IUriRuntimeClass_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_attr_put_IconUri( IUserActivityAttribution *iface, IUriRuntimeClass *value )
{
    struct ua_attribution *impl = impl_from_IUserActivityAttribution( iface );
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->icon_uri;
    impl->icon_uri = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_attr_get_AlternateText( IUserActivityAttribution *iface, HSTRING *value )
{
    struct ua_attribution *impl = impl_from_IUserActivityAttribution( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->alternate_text, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI ua_attr_put_AlternateText( IUserActivityAttribution *iface, HSTRING value )
{
    struct ua_attribution *impl = impl_from_IUserActivityAttribution( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->alternate_text );
    impl->alternate_text = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_attr_get_AddImageQuery( IUserActivityAttribution *iface, boolean *value )
{
    struct ua_attribution *impl = impl_from_IUserActivityAttribution( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->add_image_query;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_attr_put_AddImageQuery( IUserActivityAttribution *iface, boolean value )
{
    struct ua_attribution *impl = impl_from_IUserActivityAttribution( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->add_image_query = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IUserActivityAttributionVtbl ua_attr_vtbl =
{
    ua_attr_QueryInterface,
    ua_attr_AddRef,
    ua_attr_Release,
    ua_attr_GetIids,
    ua_attr_GetRuntimeClassName,
    ua_attr_GetTrustLevel,
    ua_attr_get_IconUri,
    ua_attr_put_IconUri,
    ua_attr_get_AlternateText,
    ua_attr_put_AlternateText,
    ua_attr_get_AddImageQuery,
    ua_attr_put_AddImageQuery,
};

static IUserActivityAttribution *ua_attr_create( void )
{
    struct ua_attribution *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IUserActivityAttribution_iface.lpVtbl = &ua_attr_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    return &impl->IUserActivityAttribution_iface;
}

/* =========================================================================
 * UserActivityVisualElements
 * ========================================================================= */

struct ua_visual_elements
{
    IUserActivityVisualElements IUserActivityVisualElements_iface;
    IUserActivityVisualElements2 IUserActivityVisualElements2_iface;
    LONG ref;
    SRWLOCK lock;
    HSTRING display_text;
    HSTRING description;
    Color background_color;
    IUserActivityAttribution *attribution;
    IInspectable *content;
    HSTRING attribution_display_text;
};

static inline struct ua_visual_elements *impl_from_IUserActivityVisualElements( IUserActivityVisualElements *iface )
{
    return CONTAINING_RECORD( iface, struct ua_visual_elements, IUserActivityVisualElements_iface );
}

static HRESULT WINAPI ua_ve_QueryInterface( IUserActivityVisualElements *iface, REFIID iid, void **out )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUserActivityVisualElements ))
    {
        *out = &impl->IUserActivityVisualElements_iface;
        IUserActivityVisualElements_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUserActivityVisualElements2 ))
    {
        *out = &impl->IUserActivityVisualElements2_iface;
        IUserActivityVisualElements_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_ve_AddRef( IUserActivityVisualElements *iface )
{
    return InterlockedIncrement( &impl_from_IUserActivityVisualElements( iface )->ref );
}

static ULONG WINAPI ua_ve_Release( IUserActivityVisualElements *iface )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->display_text );
        WindowsDeleteString( impl->description );
        if (impl->attribution) IUserActivityAttribution_Release( impl->attribution );
        if (impl->content) IInspectable_Release( impl->content );
        WindowsDeleteString( impl->attribution_display_text );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_ve_GetIids( IUserActivityVisualElements *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IUserActivityVisualElements;
    ret[1] = IID_IUserActivityVisualElements2;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_ve_GetRuntimeClassName( IUserActivityVisualElements *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityVisualElements,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityVisualElements ),
                                class_name );
}

static HRESULT WINAPI ua_ve_GetTrustLevel( IUserActivityVisualElements *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_ve_get_DisplayText( IUserActivityVisualElements *iface, HSTRING *value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->display_text, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI ua_ve_put_DisplayText( IUserActivityVisualElements *iface, HSTRING value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->display_text );
    impl->display_text = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_ve_get_Description( IUserActivityVisualElements *iface, HSTRING *value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->description, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI ua_ve_put_Description( IUserActivityVisualElements *iface, HSTRING value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->description );
    impl->description = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_ve_get_BackgroundColor( IUserActivityVisualElements *iface, Color *value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->background_color;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_ve_put_BackgroundColor( IUserActivityVisualElements *iface, Color value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->background_color = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_ve_get_Attribution( IUserActivityVisualElements *iface, IUserActivityAttribution **value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->attribution;
    if (*value) IUserActivityAttribution_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_ve_put_Attribution( IUserActivityVisualElements *iface, IUserActivityAttribution *value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    IUserActivityAttribution *old;
    if (value) IUserActivityAttribution_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->attribution;
    impl->attribution = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUserActivityAttribution_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_ve_put_Content( IUserActivityVisualElements *iface, IInspectable *value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    IInspectable *old;
    if (value) IInspectable_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->content;
    impl->content = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IInspectable_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_ve_get_Content( IUserActivityVisualElements *iface, IInspectable **value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->content;
    if (*value) IInspectable_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static const struct IUserActivityVisualElementsVtbl ua_ve_vtbl =
{
    ua_ve_QueryInterface,
    ua_ve_AddRef,
    ua_ve_Release,
    ua_ve_GetIids,
    ua_ve_GetRuntimeClassName,
    ua_ve_GetTrustLevel,
    ua_ve_get_DisplayText,
    ua_ve_put_DisplayText,
    ua_ve_get_Description,
    ua_ve_put_Description,
    ua_ve_get_BackgroundColor,
    ua_ve_put_BackgroundColor,
    ua_ve_get_Attribution,
    ua_ve_put_Attribution,
    ua_ve_put_Content,
    ua_ve_get_Content,
};

DEFINE_IINSPECTABLE( ua_ve2, IUserActivityVisualElements2, struct ua_visual_elements, IUserActivityVisualElements_iface )

static HRESULT WINAPI ua_ve2_get_AttributionDisplayText( IUserActivityVisualElements2 *iface, HSTRING *value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements2( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->attribution_display_text, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI ua_ve2_put_AttributionDisplayText( IUserActivityVisualElements2 *iface, HSTRING value )
{
    struct ua_visual_elements *impl = impl_from_IUserActivityVisualElements2( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->attribution_display_text );
    impl->attribution_display_text = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IUserActivityVisualElements2Vtbl ua_ve2_vtbl =
{
    ua_ve2_QueryInterface,
    ua_ve2_AddRef,
    ua_ve2_Release,
    ua_ve2_GetIids,
    ua_ve2_GetRuntimeClassName,
    ua_ve2_GetTrustLevel,
    ua_ve2_get_AttributionDisplayText,
    ua_ve2_put_AttributionDisplayText,
};

static struct ua_visual_elements *ua_ve_create( void )
{
    struct ua_visual_elements *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IUserActivityVisualElements_iface.lpVtbl = &ua_ve_vtbl;
    impl->IUserActivityVisualElements2_iface.lpVtbl = &ua_ve2_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->attribution = ua_attr_create();
    return impl;
}

/* =========================================================================
 * UserActivitySessionHistoryItem & UserActivitySession
 * ========================================================================= */

struct ua_history_item
{
    IUserActivitySessionHistoryItem IUserActivitySessionHistoryItem_iface;
    LONG ref;
    SRWLOCK lock;
    IUserActivity *activity;
    DateTime start_time;
    BOOL has_end_time;
    DateTime end_time;
};

static inline struct ua_history_item *impl_from_IUserActivitySessionHistoryItem( IUserActivitySessionHistoryItem *iface )
{
    return CONTAINING_RECORD( iface, struct ua_history_item, IUserActivitySessionHistoryItem_iface );
}

static HRESULT WINAPI ua_hist_QueryInterface( IUserActivitySessionHistoryItem *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUserActivitySessionHistoryItem ))
    {
        *out = iface;
        IUserActivitySessionHistoryItem_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_hist_AddRef( IUserActivitySessionHistoryItem *iface )
{
    return InterlockedIncrement( &impl_from_IUserActivitySessionHistoryItem( iface )->ref );
}

static ULONG WINAPI ua_hist_Release( IUserActivitySessionHistoryItem *iface )
{
    struct ua_history_item *impl = impl_from_IUserActivitySessionHistoryItem( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->activity) IUserActivity_Release( impl->activity );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_hist_GetIids( IUserActivitySessionHistoryItem *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IUserActivitySessionHistoryItem;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_hist_GetRuntimeClassName( IUserActivitySessionHistoryItem *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivitySessionHistoryItem,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivitySessionHistoryItem ),
                                class_name );
}

static HRESULT WINAPI ua_hist_GetTrustLevel( IUserActivitySessionHistoryItem *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_hist_get_UserActivity( IUserActivitySessionHistoryItem *iface, IUserActivity **value )
{
    struct ua_history_item *impl = impl_from_IUserActivitySessionHistoryItem( iface );
    if (!value) return E_POINTER;
    *value = impl->activity;
    if (*value) IUserActivity_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ua_hist_get_StartTime( IUserActivitySessionHistoryItem *iface, DateTime *value )
{
    struct ua_history_item *impl = impl_from_IUserActivitySessionHistoryItem( iface );
    if (!value) return E_POINTER;
    *value = impl->start_time;
    return S_OK;
}

static HRESULT WINAPI ua_hist_get_EndTime( IUserActivitySessionHistoryItem *iface, IReference_DateTime **value )
{
    struct ua_history_item *impl = impl_from_IUserActivitySessionHistoryItem( iface );
    BOOL has_end;
    DateTime end_time;

    if (!value) return E_POINTER;
    *value = NULL;
    AcquireSRWLockShared( &impl->lock );
    has_end = impl->has_end_time;
    end_time = impl->end_time;
    ReleaseSRWLockShared( &impl->lock );

    if (!has_end) return S_OK;
    return datetime_ref_create( end_time, value );
}

static const struct IUserActivitySessionHistoryItemVtbl ua_hist_vtbl =
{
    ua_hist_QueryInterface,
    ua_hist_AddRef,
    ua_hist_Release,
    ua_hist_GetIids,
    ua_hist_GetRuntimeClassName,
    ua_hist_GetTrustLevel,
    ua_hist_get_UserActivity,
    ua_hist_get_StartTime,
    ua_hist_get_EndTime,
};

struct ua_session
{
    IUserActivitySession IUserActivitySession_iface;
    IClosable IClosable_iface;
    LONG ref;
    HSTRING activity_id;
    struct ua_history_item *history_item;
    LONG closed;
};

static inline struct ua_session *impl_from_IUserActivitySession( IUserActivitySession *iface )
{
    return CONTAINING_RECORD( iface, struct ua_session, IUserActivitySession_iface );
}

static HRESULT WINAPI ua_sess_QueryInterface( IUserActivitySession *iface, REFIID iid, void **out )
{
    struct ua_session *impl = impl_from_IUserActivitySession( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUserActivitySession ))
    {
        *out = &impl->IUserActivitySession_iface;
        IUserActivitySession_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IUserActivitySession_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_sess_AddRef( IUserActivitySession *iface )
{
    return InterlockedIncrement( &impl_from_IUserActivitySession( iface )->ref );
}

static ULONG WINAPI ua_sess_Release( IUserActivitySession *iface )
{
    struct ua_session *impl = impl_from_IUserActivitySession( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->activity_id );
        if (impl->history_item)
            IUserActivitySessionHistoryItem_Release( &impl->history_item->IUserActivitySessionHistoryItem_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_sess_GetIids( IUserActivitySession *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IUserActivitySession;
    ret[1] = IID_IClosable;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_sess_GetRuntimeClassName( IUserActivitySession *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivitySession,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivitySession ),
                                class_name );
}

static HRESULT WINAPI ua_sess_GetTrustLevel( IUserActivitySession *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_sess_get_ActivityId( IUserActivitySession *iface, HSTRING *value )
{
    struct ua_session *impl = impl_from_IUserActivitySession( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->activity_id, value );
}

static const struct IUserActivitySessionVtbl ua_sess_vtbl =
{
    ua_sess_QueryInterface,
    ua_sess_AddRef,
    ua_sess_Release,
    ua_sess_GetIids,
    ua_sess_GetRuntimeClassName,
    ua_sess_GetTrustLevel,
    ua_sess_get_ActivityId,
};

DEFINE_IINSPECTABLE( ua_sess_closable, IClosable, struct ua_session, IUserActivitySession_iface )

static HRESULT WINAPI ua_sess_closable_Close( IClosable *iface )
{
    struct ua_session *impl = impl_from_IClosable( iface );

    TRACE( "iface %p.\n", iface );
    if (!InterlockedExchange( &impl->closed, 1 ) && impl->history_item)
    {
        AcquireSRWLockExclusive( &impl->history_item->lock );
        impl->history_item->end_time = ua_now_datetime();
        impl->history_item->has_end_time = TRUE;
        ReleaseSRWLockExclusive( &impl->history_item->lock );
    }
    return S_OK;
}

static const struct IClosableVtbl ua_sess_closable_vtbl =
{
    ua_sess_closable_QueryInterface,
    ua_sess_closable_AddRef,
    ua_sess_closable_Release,
    ua_sess_closable_GetIids,
    ua_sess_closable_GetRuntimeClassName,
    ua_sess_closable_GetTrustLevel,
    ua_sess_closable_Close,
};

/* Forward declaration for recording session history on default channel */
static void ua_channel_record_history( struct ua_history_item *item );

/* =========================================================================
 * UserActivity
 * ========================================================================= */

struct user_activity
{
    IUserActivity IUserActivity_iface;
    IUserActivity2 IUserActivity2_iface;
    IUserActivity3 IUserActivity3_iface;
    LONG ref;
    SRWLOCK lock;
    UserActivityState state;
    HSTRING activity_id;
    struct ua_visual_elements *visual_elements;
    IUriRuntimeClass *content_uri;
    HSTRING content_type;
    IUriRuntimeClass *fallback_uri;
    IUriRuntimeClass *activation_uri;
    IUserActivityContentInfo *content_info;
    boolean is_roamable;
};

static inline struct user_activity *impl_from_IUserActivity( IUserActivity *iface )
{
    return CONTAINING_RECORD( iface, struct user_activity, IUserActivity_iface );
}

static HRESULT WINAPI ua_QueryInterface( IUserActivity *iface, REFIID iid, void **out )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUserActivity ))
    {
        *out = &impl->IUserActivity_iface;
        IUserActivity_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUserActivity2 ))
    {
        *out = &impl->IUserActivity2_iface;
        IUserActivity_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUserActivity3 ))
    {
        *out = &impl->IUserActivity3_iface;
        IUserActivity_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_AddRef( IUserActivity *iface )
{
    return InterlockedIncrement( &impl_from_IUserActivity( iface )->ref );
}

static ULONG WINAPI ua_Release( IUserActivity *iface )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->activity_id );
        if (impl->visual_elements)
            IUserActivityVisualElements_Release( &impl->visual_elements->IUserActivityVisualElements_iface );
        if (impl->content_uri) IUriRuntimeClass_Release( impl->content_uri );
        WindowsDeleteString( impl->content_type );
        if (impl->fallback_uri) IUriRuntimeClass_Release( impl->fallback_uri );
        if (impl->activation_uri) IUriRuntimeClass_Release( impl->activation_uri );
        if (impl->content_info) IUserActivityContentInfo_Release( impl->content_info );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_GetIids( IUserActivity *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 3 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IUserActivity;
    ret[1] = IID_IUserActivity2;
    ret[2] = IID_IUserActivity3;
    *iid_count = 3;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_GetRuntimeClassName( IUserActivity *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivity,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivity ),
                                class_name );
}

static HRESULT WINAPI ua_GetTrustLevel( IUserActivity *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_get_State( IUserActivity *iface, UserActivityState *value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->state;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_get_ActivityId( IUserActivity *iface, HSTRING *value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->activity_id, value );
}

static HRESULT WINAPI ua_get_VisualElements( IUserActivity *iface, IUserActivityVisualElements **value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!value) return E_POINTER;
    *value = &impl->visual_elements->IUserActivityVisualElements_iface;
    if (*value) IUserActivityVisualElements_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ua_get_ContentUri( IUserActivity *iface, IUriRuntimeClass **value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->content_uri;
    if (*value) IUriRuntimeClass_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_put_ContentUri( IUserActivity *iface, IUriRuntimeClass *value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->content_uri;
    impl->content_uri = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_get_ContentType( IUserActivity *iface, HSTRING *value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->content_type, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI ua_put_ContentType( IUserActivity *iface, HSTRING value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->content_type );
    impl->content_type = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_get_FallbackUri( IUserActivity *iface, IUriRuntimeClass **value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->fallback_uri;
    if (*value) IUriRuntimeClass_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_put_FallbackUri( IUserActivity *iface, IUriRuntimeClass *value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->fallback_uri;
    impl->fallback_uri = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_get_ActivationUri( IUserActivity *iface, IUriRuntimeClass **value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->activation_uri;
    if (*value) IUriRuntimeClass_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_put_ActivationUri( IUserActivity *iface, IUriRuntimeClass *value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->activation_uri;
    impl->activation_uri = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_get_ContentInfo( IUserActivity *iface, IUserActivityContentInfo **value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->content_info;
    if (*value) IUserActivityContentInfo_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_put_ContentInfo( IUserActivity *iface, IUserActivityContentInfo *value )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    IUserActivityContentInfo *old;
    if (value) IUserActivityContentInfo_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->content_info;
    impl->content_info = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUserActivityContentInfo_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_SaveAsync( IUserActivity *iface, IAsyncAction **operation )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );

    TRACE( "iface %p, operation %p.\n", iface, operation );
    if (!operation) return E_POINTER;

    AcquireSRWLockExclusive( &impl->lock );
    impl->state = UserActivityState_Published;
    ReleaseSRWLockExclusive( &impl->lock );

    return twinapi_create_completed_async_action( S_OK, operation );
}

static HRESULT WINAPI ua_CreateSession( IUserActivity *iface, IUserActivitySession **result )
{
    struct user_activity *impl = impl_from_IUserActivity( iface );
    struct ua_session *sess;
    struct ua_history_item *hist;
    HRESULT hr;

    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = NULL;

    if (!(sess = calloc( 1, sizeof(*sess) ))) return E_OUTOFMEMORY;
    sess->IUserActivitySession_iface.lpVtbl = &ua_sess_vtbl;
    sess->IClosable_iface.lpVtbl = &ua_sess_closable_vtbl;
    sess->ref = 1;
    if (FAILED(hr = WindowsDuplicateString( impl->activity_id, &sess->activity_id )))
    {
        free( sess );
        return hr;
    }

    if ((hist = calloc( 1, sizeof(*hist) )))
    {
        hist->IUserActivitySessionHistoryItem_iface.lpVtbl = &ua_hist_vtbl;
        hist->ref = 1;
        InitializeSRWLock( &hist->lock );
        hist->activity = iface;
        IUserActivity_AddRef( iface );
        hist->start_time = ua_now_datetime();
        sess->history_item = hist;
        ua_channel_record_history( hist );
    }

    *result = &sess->IUserActivitySession_iface;
    return S_OK;
}

static const struct IUserActivityVtbl ua_vtbl =
{
    ua_QueryInterface,
    ua_AddRef,
    ua_Release,
    ua_GetIids,
    ua_GetRuntimeClassName,
    ua_GetTrustLevel,
    ua_get_State,
    ua_get_ActivityId,
    ua_get_VisualElements,
    ua_get_ContentUri,
    ua_put_ContentUri,
    ua_get_ContentType,
    ua_put_ContentType,
    ua_get_FallbackUri,
    ua_put_FallbackUri,
    ua_get_ActivationUri,
    ua_put_ActivationUri,
    ua_get_ContentInfo,
    ua_put_ContentInfo,
    ua_SaveAsync,
    ua_CreateSession,
};

DEFINE_IINSPECTABLE( ua2, IUserActivity2, struct user_activity, IUserActivity_iface )

static HRESULT WINAPI ua2_ToJson( IUserActivity2 *iface, HSTRING *result )
{
    struct user_activity *impl = impl_from_IUserActivity2( iface );
    const WCHAR *id_buf;
    UINT32 id_len = 0, i;
    WCHAR *json, *p;
    size_t alloc_len;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;

    id_buf = WindowsGetStringRawBuffer( impl->activity_id, &id_len );
    alloc_len = 32 + (size_t)id_len * 2;
    if (!(json = malloc( alloc_len * sizeof(WCHAR) ))) return E_OUTOFMEMORY;

    p = json;
    memcpy( p, L"{\"activityId\":\"", 15 * sizeof(WCHAR) );
    p += 15;
    for (i = 0; i < id_len; i++)
    {
        if (id_buf[i] == L'"' || id_buf[i] == L'\\') *p++ = L'\\';
        *p++ = id_buf[i];
    }
    memcpy( p, L"\"}", 3 * sizeof(WCHAR) );
    p += 2;

    hr = WindowsCreateString( json, (UINT32)(p - json), result );
    free( json );
    return hr;
}

static const struct IUserActivity2Vtbl ua2_vtbl =
{
    ua2_QueryInterface,
    ua2_AddRef,
    ua2_Release,
    ua2_GetIids,
    ua2_GetRuntimeClassName,
    ua2_GetTrustLevel,
    ua2_ToJson,
};

DEFINE_IINSPECTABLE( ua3, IUserActivity3, struct user_activity, IUserActivity_iface )

static HRESULT WINAPI ua3_get_IsRoamable( IUserActivity3 *iface, boolean *value )
{
    struct user_activity *impl = impl_from_IUserActivity3( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->is_roamable;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua3_put_IsRoamable( IUserActivity3 *iface, boolean value )
{
    struct user_activity *impl = impl_from_IUserActivity3( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->is_roamable = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IUserActivity3Vtbl ua3_vtbl =
{
    ua3_QueryInterface,
    ua3_AddRef,
    ua3_Release,
    ua3_GetIids,
    ua3_GetRuntimeClassName,
    ua3_GetTrustLevel,
    ua3_get_IsRoamable,
    ua3_put_IsRoamable,
};

static HRESULT user_activity_create( HSTRING activity_id, struct user_activity **out )
{
    struct user_activity *impl;
    HRESULT hr;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IUserActivity_iface.lpVtbl = &ua_vtbl;
    impl->IUserActivity2_iface.lpVtbl = &ua2_vtbl;
    impl->IUserActivity3_iface.lpVtbl = &ua3_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->state = UserActivityState_New;
    impl->is_roamable = TRUE;
    if (FAILED(hr = WindowsDuplicateString( activity_id, &impl->activity_id )))
    {
        free( impl );
        return hr;
    }
    if (!(impl->visual_elements = ua_ve_create()))
    {
        WindowsDeleteString( impl->activity_id );
        free( impl );
        return E_OUTOFMEMORY;
    }
    *out = impl;
    return S_OK;
}

/* =========================================================================
 * IVector / IVectorView / IIterator for UserActivitySessionHistoryItem
 * ========================================================================= */

struct ua_hist_iter
{
    IIterator_UserActivitySessionHistoryItem IIterator_iface;
    LONG ref;
    IUserActivitySessionHistoryItem **items;
    UINT32 count;
    UINT32 pos;
};

static inline struct ua_hist_iter *impl_from_ua_hist_iter( IIterator_UserActivitySessionHistoryItem *iface )
{
    return CONTAINING_RECORD( iface, struct ua_hist_iter, IIterator_iface );
}

static HRESULT WINAPI ua_hi_iter_QueryInterface( IIterator_UserActivitySessionHistoryItem *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IIterator_UserActivitySessionHistoryItem ))
    {
        *out = iface;
        IIterator_UserActivitySessionHistoryItem_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_hi_iter_AddRef( IIterator_UserActivitySessionHistoryItem *iface )
{
    return InterlockedIncrement( &impl_from_ua_hist_iter( iface )->ref );
}

static ULONG WINAPI ua_hi_iter_Release( IIterator_UserActivitySessionHistoryItem *iface )
{
    struct ua_hist_iter *impl = impl_from_ua_hist_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUserActivitySessionHistoryItem_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_hi_iter_GetIids( IIterator_UserActivitySessionHistoryItem *iface, ULONG *c, IID **iids )
{
    IID *ret;
    if (!c || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IIterator_UserActivitySessionHistoryItem;
    *c = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_hi_iter_GetRuntimeClassName( IIterator_UserActivitySessionHistoryItem *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.UserActivities.UserActivitySessionHistoryItem>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI ua_hi_iter_GetTrustLevel( IIterator_UserActivitySessionHistoryItem *iface, TrustLevel *tl )
{
    if (!tl) return E_POINTER;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_hi_iter_get_Current( IIterator_UserActivitySessionHistoryItem *iface,
    IUserActivitySessionHistoryItem **value )
{
    struct ua_hist_iter *impl = impl_from_ua_hist_iter( iface );
    if (!value) return E_POINTER;
    if (impl->pos >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[impl->pos];
    if (*value) IUserActivitySessionHistoryItem_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ua_hi_iter_get_HasCurrent( IIterator_UserActivitySessionHistoryItem *iface, boolean *value )
{
    struct ua_hist_iter *impl = impl_from_ua_hist_iter( iface );
    if (!value) return E_POINTER;
    *value = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI ua_hi_iter_MoveNext( IIterator_UserActivitySessionHistoryItem *iface, boolean *value )
{
    struct ua_hist_iter *impl = impl_from_ua_hist_iter( iface );
    if (!value) return E_POINTER;
    if (impl->pos < impl->count) impl->pos++;
    *value = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI ua_hi_iter_GetMany( IIterator_UserActivitySessionHistoryItem *iface, UINT32 items_size,
    IUserActivitySessionHistoryItem **items, UINT32 *value )
{
    struct ua_hist_iter *impl = impl_from_ua_hist_iter( iface );
    UINT32 n = 0;
    if (!value) return E_POINTER;
    if (items_size && !items) return E_POINTER;
    while (n < items_size && impl->pos < impl->count)
    {
        items[n] = impl->items[impl->pos++];
        if (items[n]) IUserActivitySessionHistoryItem_AddRef( items[n] );
        n++;
    }
    *value = n;
    return S_OK;
}

static const struct IIterator_UserActivitySessionHistoryItemVtbl ua_hi_iter_vtbl =
{
    ua_hi_iter_QueryInterface,
    ua_hi_iter_AddRef,
    ua_hi_iter_Release,
    ua_hi_iter_GetIids,
    ua_hi_iter_GetRuntimeClassName,
    ua_hi_iter_GetTrustLevel,
    ua_hi_iter_get_Current,
    ua_hi_iter_get_HasCurrent,
    ua_hi_iter_MoveNext,
    ua_hi_iter_GetMany,
};

static HRESULT ua_hi_iter_create( IUserActivitySessionHistoryItem *const *src, UINT32 count,
    IIterator_UserActivitySessionHistoryItem **out )
{
    struct ua_hist_iter *impl;
    UINT32 i;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IIterator_iface.lpVtbl = &ua_hi_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(*impl->items) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = src[i];
            if (src[i]) IUserActivitySessionHistoryItem_AddRef( src[i] );
        }
        impl->count = count;
    }
    *out = &impl->IIterator_iface;
    return S_OK;
}

struct ua_hist_vv
{
    IVectorView_UserActivitySessionHistoryItem IVectorView_iface;
    IIterable_UserActivitySessionHistoryItem IIterable_iface;
    LONG ref;
    IUserActivitySessionHistoryItem **items;
    UINT32 count;
};

static inline struct ua_hist_vv *impl_from_ua_hist_vv( IVectorView_UserActivitySessionHistoryItem *iface )
{
    return CONTAINING_RECORD( iface, struct ua_hist_vv, IVectorView_iface );
}

static HRESULT WINAPI ua_hi_vv_QueryInterface( IVectorView_UserActivitySessionHistoryItem *iface, REFIID iid, void **out )
{
    struct ua_hist_vv *impl = impl_from_ua_hist_vv( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IVectorView_UserActivitySessionHistoryItem ))
    {
        *out = &impl->IVectorView_iface;
        IVectorView_UserActivitySessionHistoryItem_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_UserActivitySessionHistoryItem ))
    {
        *out = &impl->IIterable_iface;
        IVectorView_UserActivitySessionHistoryItem_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_hi_vv_AddRef( IVectorView_UserActivitySessionHistoryItem *iface )
{
    return InterlockedIncrement( &impl_from_ua_hist_vv( iface )->ref );
}

static ULONG WINAPI ua_hi_vv_Release( IVectorView_UserActivitySessionHistoryItem *iface )
{
    struct ua_hist_vv *impl = impl_from_ua_hist_vv( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUserActivitySessionHistoryItem_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_hi_vv_GetIids( IVectorView_UserActivitySessionHistoryItem *iface, ULONG *c, IID **iids )
{
    IID *ret;
    if (!c || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IVectorView_UserActivitySessionHistoryItem;
    ret[1] = IID_IIterable_UserActivitySessionHistoryItem;
    *c = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vv_GetRuntimeClassName( IVectorView_UserActivitySessionHistoryItem *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.UserActivities.UserActivitySessionHistoryItem>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI ua_hi_vv_GetTrustLevel( IVectorView_UserActivitySessionHistoryItem *iface, TrustLevel *tl )
{
    if (!tl) return E_POINTER;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vv_GetAt( IVectorView_UserActivitySessionHistoryItem *iface, UINT32 index,
    IUserActivitySessionHistoryItem **value )
{
    struct ua_hist_vv *impl = impl_from_ua_hist_vv( iface );
    if (!value) return E_POINTER;
    if (index >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[index];
    if (*value) IUserActivitySessionHistoryItem_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vv_get_Size( IVectorView_UserActivitySessionHistoryItem *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ua_hist_vv( iface )->count;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vv_IndexOf( IVectorView_UserActivitySessionHistoryItem *iface,
    IUserActivitySessionHistoryItem *element, UINT32 *index, boolean *value )
{
    struct ua_hist_vv *impl = impl_from_ua_hist_vv( iface );
    UINT32 i;
    if (!index || !value) return E_POINTER;
    *index = 0;
    *value = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element) { *index = i; *value = TRUE; return S_OK; }
    }
    return S_OK;
}

static HRESULT WINAPI ua_hi_vv_GetMany( IVectorView_UserActivitySessionHistoryItem *iface, UINT32 start_index,
    UINT32 items_size, IUserActivitySessionHistoryItem **items, UINT32 *value )
{
    struct ua_hist_vv *impl = impl_from_ua_hist_vv( iface );
    UINT32 n = 0;
    if (!value) return E_POINTER;
    if (items_size && !items) return E_POINTER;
    if (start_index < impl->count)
    {
        while (n < items_size && start_index + n < impl->count)
        {
            items[n] = impl->items[start_index + n];
            if (items[n]) IUserActivitySessionHistoryItem_AddRef( items[n] );
            n++;
        }
    }
    *value = n;
    return S_OK;
}

static const struct IVectorView_UserActivitySessionHistoryItemVtbl ua_hi_vv_vtbl =
{
    ua_hi_vv_QueryInterface,
    ua_hi_vv_AddRef,
    ua_hi_vv_Release,
    ua_hi_vv_GetIids,
    ua_hi_vv_GetRuntimeClassName,
    ua_hi_vv_GetTrustLevel,
    ua_hi_vv_GetAt,
    ua_hi_vv_get_Size,
    ua_hi_vv_IndexOf,
    ua_hi_vv_GetMany,
};

DEFINE_IINSPECTABLE_( ua_hi_vv_iter, IIterable_UserActivitySessionHistoryItem, struct ua_hist_vv,
                      impl_from_ua_hist_vv_iter, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI ua_hi_vv_iter_First( IIterable_UserActivitySessionHistoryItem *iface,
    IIterator_UserActivitySessionHistoryItem **value )
{
    struct ua_hist_vv *impl = impl_from_ua_hist_vv_iter( iface );
    return ua_hi_iter_create( impl->items, impl->count, value );
}

static const struct IIterable_UserActivitySessionHistoryItemVtbl ua_hi_vv_iter_vtbl =
{
    ua_hi_vv_iter_QueryInterface,
    ua_hi_vv_iter_AddRef,
    ua_hi_vv_iter_Release,
    ua_hi_vv_iter_GetIids,
    ua_hi_vv_iter_GetRuntimeClassName,
    ua_hi_vv_iter_GetTrustLevel,
    ua_hi_vv_iter_First,
};

struct ua_hist_vec
{
    IVector_UserActivitySessionHistoryItem IVector_iface;
    IIterable_UserActivitySessionHistoryItem IIterable_iface;
    LONG ref;
    SRWLOCK lock;
    IUserActivitySessionHistoryItem **items;
    UINT32 count;
    UINT32 capacity;
};

static inline struct ua_hist_vec *impl_from_ua_hist_vec( IVector_UserActivitySessionHistoryItem *iface )
{
    return CONTAINING_RECORD( iface, struct ua_hist_vec, IVector_iface );
}

static HRESULT ua_hi_vec_reserve( struct ua_hist_vec *impl, UINT32 needed )
{
    IUserActivitySessionHistoryItem **new_items;
    UINT32 new_cap;
    if (needed <= impl->capacity) return S_OK;
    new_cap = impl->capacity ? impl->capacity * 2 : 8;
    while (new_cap < needed) new_cap *= 2;
    if (!(new_items = realloc( impl->items, new_cap * sizeof(*new_items) ))) return E_OUTOFMEMORY;
    impl->items = new_items;
    impl->capacity = new_cap;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_QueryInterface( IVector_UserActivitySessionHistoryItem *iface, REFIID iid, void **out )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IVector_UserActivitySessionHistoryItem ))
    {
        *out = &impl->IVector_iface;
        IVector_UserActivitySessionHistoryItem_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_UserActivitySessionHistoryItem ))
    {
        *out = &impl->IIterable_iface;
        IVector_UserActivitySessionHistoryItem_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ua_hi_vec_AddRef( IVector_UserActivitySessionHistoryItem *iface )
{
    return InterlockedIncrement( &impl_from_ua_hist_vec( iface )->ref );
}

static ULONG WINAPI ua_hi_vec_Release( IVector_UserActivitySessionHistoryItem *iface )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUserActivitySessionHistoryItem_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_hi_vec_GetIids( IVector_UserActivitySessionHistoryItem *iface, ULONG *c, IID **iids )
{
    IID *ret;
    if (!c || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IVector_UserActivitySessionHistoryItem;
    ret[1] = IID_IIterable_UserActivitySessionHistoryItem;
    *c = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_GetRuntimeClassName( IVector_UserActivitySessionHistoryItem *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IVector`1<Windows.ApplicationModel.UserActivities.UserActivitySessionHistoryItem>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI ua_hi_vec_GetTrustLevel( IVector_UserActivitySessionHistoryItem *iface, TrustLevel *tl )
{
    if (!tl) return E_POINTER;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_GetAt( IVector_UserActivitySessionHistoryItem *iface, UINT32 index,
    IUserActivitySessionHistoryItem **value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    HRESULT hr = S_OK;
    if (!value) return E_POINTER;
    *value = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->count)
        hr = E_BOUNDS;
    else
    {
        *value = impl->items[index];
        if (*value) IUserActivitySessionHistoryItem_AddRef( *value );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI ua_hi_vec_get_Size( IVector_UserActivitySessionHistoryItem *iface, UINT32 *value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->count;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_GetView( IVector_UserActivitySessionHistoryItem *iface,
    IVectorView_UserActivitySessionHistoryItem **value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    struct ua_hist_vv *vv;
    UINT32 i;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(vv = calloc( 1, sizeof(*vv) ))) return E_OUTOFMEMORY;
    vv->IVectorView_iface.lpVtbl = &ua_hi_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &ua_hi_vv_iter_vtbl;
    vv->ref = 1;
    AcquireSRWLockShared( &impl->lock );
    if (impl->count)
    {
        if (!(vv->items = calloc( impl->count, sizeof(*vv->items) )))
        {
            ReleaseSRWLockShared( &impl->lock );
            free( vv );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < impl->count; i++)
        {
            vv->items[i] = impl->items[i];
            if (vv->items[i]) IUserActivitySessionHistoryItem_AddRef( vv->items[i] );
        }
        vv->count = impl->count;
    }
    ReleaseSRWLockShared( &impl->lock );
    *value = &vv->IVectorView_iface;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_IndexOf( IVector_UserActivitySessionHistoryItem *iface,
    IUserActivitySessionHistoryItem *element, UINT32 *index, boolean *value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    UINT32 i;
    if (!index || !value) return E_POINTER;
    *index = 0;
    *value = FALSE;
    AcquireSRWLockShared( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element) { *index = i; *value = TRUE; break; }
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_SetAt( IVector_UserActivitySessionHistoryItem *iface, UINT32 index,
    IUserActivitySessionHistoryItem *value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    IUserActivitySessionHistoryItem *old = NULL;
    HRESULT hr = S_OK;
    if (value) IUserActivitySessionHistoryItem_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count)
        hr = E_BOUNDS;
    else
    {
        old = impl->items[index];
        impl->items[index] = value;
    }
    ReleaseSRWLockExclusive( &impl->lock );
    if (FAILED(hr) && value) IUserActivitySessionHistoryItem_Release( value );
    if (old) IUserActivitySessionHistoryItem_Release( old );
    return hr;
}

static HRESULT WINAPI ua_hi_vec_InsertAt( IVector_UserActivitySessionHistoryItem *iface, UINT32 index,
    IUserActivitySessionHistoryItem *value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    if (index > impl->count) { ReleaseSRWLockExclusive( &impl->lock ); return E_BOUNDS; }
    if (FAILED(hr = ua_hi_vec_reserve( impl, impl->count + 1 )))
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return hr;
    }
    if (index < impl->count)
        memmove( &impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(*impl->items) );
    impl->items[index] = value;
    if (value) IUserActivitySessionHistoryItem_AddRef( value );
    impl->count++;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_RemoveAt( IVector_UserActivitySessionHistoryItem *iface, UINT32 index )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    IUserActivitySessionHistoryItem *old;
    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count) { ReleaseSRWLockExclusive( &impl->lock ); return E_BOUNDS; }
    old = impl->items[index];
    if (index + 1 < impl->count)
        memmove( &impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(*impl->items) );
    impl->count--;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUserActivitySessionHistoryItem_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_Append( IVector_UserActivitySessionHistoryItem *iface,
    IUserActivitySessionHistoryItem *value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    if (FAILED(hr = ua_hi_vec_reserve( impl, impl->count + 1 )))
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return hr;
    }
    impl->items[impl->count++] = value;
    if (value) IUserActivitySessionHistoryItem_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_RemoveAtEnd( IVector_UserActivitySessionHistoryItem *iface )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    IUserActivitySessionHistoryItem *old;
    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->count) { ReleaseSRWLockExclusive( &impl->lock ); return E_BOUNDS; }
    old = impl->items[--impl->count];
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUserActivitySessionHistoryItem_Release( old );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_Clear( IVector_UserActivitySessionHistoryItem *iface )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    IUserActivitySessionHistoryItem **old;
    UINT32 old_count, i;
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->items;
    old_count = impl->count;
    impl->items = NULL;
    impl->count = 0;
    impl->capacity = 0;
    ReleaseSRWLockExclusive( &impl->lock );
    for (i = 0; i < old_count; i++)
        if (old[i]) IUserActivitySessionHistoryItem_Release( old[i] );
    free( old );
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_GetMany( IVector_UserActivitySessionHistoryItem *iface, UINT32 start_index,
    UINT32 items_size, IUserActivitySessionHistoryItem **items, UINT32 *value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    UINT32 n = 0;
    if (!value) return E_POINTER;
    if (items_size && !items) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    if (start_index < impl->count)
    {
        while (n < items_size && start_index + n < impl->count)
        {
            items[n] = impl->items[start_index + n];
            if (items[n]) IUserActivitySessionHistoryItem_AddRef( items[n] );
            n++;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    *value = n;
    return S_OK;
}

static HRESULT WINAPI ua_hi_vec_ReplaceAll( IVector_UserActivitySessionHistoryItem *iface, UINT32 count,
    IUserActivitySessionHistoryItem **items )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec( iface );
    IUserActivitySessionHistoryItem **new_items = NULL, **old;
    UINT32 old_count, i;
    if (count && !items) return E_POINTER;
    if (count)
    {
        if (!(new_items = calloc( count, sizeof(*new_items) ))) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
        {
            new_items[i] = items[i];
            if (items[i]) IUserActivitySessionHistoryItem_AddRef( items[i] );
        }
    }
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->items;
    old_count = impl->count;
    impl->items = new_items;
    impl->count = count;
    impl->capacity = count;
    ReleaseSRWLockExclusive( &impl->lock );
    for (i = 0; i < old_count; i++)
        if (old[i]) IUserActivitySessionHistoryItem_Release( old[i] );
    free( old );
    return S_OK;
}

static const struct IVector_UserActivitySessionHistoryItemVtbl ua_hi_vec_vtbl =
{
    ua_hi_vec_QueryInterface,
    ua_hi_vec_AddRef,
    ua_hi_vec_Release,
    ua_hi_vec_GetIids,
    ua_hi_vec_GetRuntimeClassName,
    ua_hi_vec_GetTrustLevel,
    ua_hi_vec_GetAt,
    ua_hi_vec_get_Size,
    ua_hi_vec_GetView,
    ua_hi_vec_IndexOf,
    ua_hi_vec_SetAt,
    ua_hi_vec_InsertAt,
    ua_hi_vec_RemoveAt,
    ua_hi_vec_Append,
    ua_hi_vec_RemoveAtEnd,
    ua_hi_vec_Clear,
    ua_hi_vec_GetMany,
    ua_hi_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_( ua_hi_vec_iter, IIterable_UserActivitySessionHistoryItem, struct ua_hist_vec,
                      impl_from_ua_hist_vec_iter, IIterable_iface, &impl->IVector_iface )

static HRESULT WINAPI ua_hi_vec_iter_First( IIterable_UserActivitySessionHistoryItem *iface,
    IIterator_UserActivitySessionHistoryItem **value )
{
    struct ua_hist_vec *impl = impl_from_ua_hist_vec_iter( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = ua_hi_iter_create( impl->items, impl->count, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const struct IIterable_UserActivitySessionHistoryItemVtbl ua_hi_vec_iter_vtbl =
{
    ua_hi_vec_iter_QueryInterface,
    ua_hi_vec_iter_AddRef,
    ua_hi_vec_iter_Release,
    ua_hi_vec_iter_GetIids,
    ua_hi_vec_iter_GetRuntimeClassName,
    ua_hi_vec_iter_GetTrustLevel,
    ua_hi_vec_iter_First,
};

static struct ua_hist_vec *ua_hi_vec_create( void )
{
    struct ua_hist_vec *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IVector_iface.lpVtbl = &ua_hi_vec_vtbl;
    impl->IIterable_iface.lpVtbl = &ua_hi_vec_iter_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    return impl;
}

/* =========================================================================
 * Completed IAsyncOperation<UserActivity*> and
 * IAsyncOperation<IVector<UserActivitySessionHistoryItem*>*>
 * ========================================================================= */

#define UA_ASYNC_CLOSED ((AsyncStatus)4)
static LONG next_ua_async_id = 1000;

struct ua_async_activity
{
    IAsyncOperation_UserActivity IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    IUserActivity *result;
    IAsyncOperationCompletedHandler_UserActivity *handler;
    BOOL handler_set;
};

static inline struct ua_async_activity *impl_from_ua_async( IAsyncOperation_UserActivity *iface )
{
    return CONTAINING_RECORD( iface, struct ua_async_activity, IAsyncOperation_iface );
}

static inline struct ua_async_activity *impl_from_ua_async_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct ua_async_activity, IAsyncInfo_iface );
}

static HRESULT ua_async_qi( struct ua_async_activity *impl, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_UserActivity ))
    {
        *out = &impl->IAsyncOperation_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG ua_async_release( struct ua_async_activity *impl )
{
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IUserActivity_Release( impl->result );
        if (impl->handler) IAsyncOperationCompletedHandler_UserActivity_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_async_QueryInterface( IAsyncOperation_UserActivity *iface, REFIID iid, void **out )
{
    return ua_async_qi( impl_from_ua_async( iface ), iid, out );
}
static ULONG WINAPI ua_async_AddRef( IAsyncOperation_UserActivity *iface )
{
    return InterlockedIncrement( &impl_from_ua_async( iface )->ref );
}
static ULONG WINAPI ua_async_Release( IAsyncOperation_UserActivity *iface )
{
    return ua_async_release( impl_from_ua_async( iface ) );
}
static HRESULT WINAPI ua_async_GetIids( IAsyncOperation_UserActivity *iface, ULONG *c, IID **iids )
{
    IID *ret;
    if (!c || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IAsyncOperation_UserActivity;
    ret[1] = IID_IAsyncInfo;
    *c = 2;
    *iids = ret;
    return S_OK;
}
static HRESULT WINAPI ua_async_GetRuntimeClassName( IAsyncOperation_UserActivity *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.UserActivities.UserActivity>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI ua_async_GetTrustLevel( IAsyncOperation_UserActivity *iface, TrustLevel *tl )
{
    if (!tl) return E_POINTER;
    *tl = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI ua_async_put_Completed( IAsyncOperation_UserActivity *iface,
    IAsyncOperationCompletedHandler_UserActivity *handler )
{
    struct ua_async_activity *impl = impl_from_ua_async( iface );
    AsyncStatus status;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->status == UA_ASYNC_CLOSED) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_UserActivity_AddRef( handler );
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
        IAsyncOperationCompletedHandler_UserActivity_Invoke( handler, iface, status );
    return S_OK;
}
static HRESULT WINAPI ua_async_get_Completed( IAsyncOperation_UserActivity *iface,
    IAsyncOperationCompletedHandler_UserActivity **handler )
{
    struct ua_async_activity *impl = impl_from_ua_async( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->status == UA_ASYNC_CLOSED) { ReleaseSRWLockShared( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_UserActivity_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI ua_async_GetResults( IAsyncOperation_UserActivity *iface, IUserActivity **results )
{
    struct ua_async_activity *impl = impl_from_ua_async( iface );
    if (!results) return E_POINTER;
    *results = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->status == UA_ASYNC_CLOSED) { ReleaseSRWLockShared( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    *results = impl->result;
    if (*results) IUserActivity_AddRef( *results );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static const struct IAsyncOperation_UserActivityVtbl ua_async_vtbl =
{
    ua_async_QueryInterface,
    ua_async_AddRef,
    ua_async_Release,
    ua_async_GetIids,
    ua_async_GetRuntimeClassName,
    ua_async_GetTrustLevel,
    ua_async_put_Completed,
    ua_async_get_Completed,
    ua_async_GetResults,
};

static HRESULT WINAPI ua_ainfo_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return ua_async_qi( impl_from_ua_async_info( iface ), iid, out );
}
static ULONG WINAPI ua_ainfo_AddRef( IAsyncInfo *iface )
{
    return InterlockedIncrement( &impl_from_ua_async_info( iface )->ref );
}
static ULONG WINAPI ua_ainfo_Release( IAsyncInfo *iface )
{
    return ua_async_release( impl_from_ua_async_info( iface ) );
}
static HRESULT WINAPI ua_ainfo_GetIids( IAsyncInfo *iface, ULONG *c, IID **iids )
{
    return ua_async_GetIids( &impl_from_ua_async_info( iface )->IAsyncOperation_iface, c, iids );
}
static HRESULT WINAPI ua_ainfo_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return ua_async_GetRuntimeClassName( &impl_from_ua_async_info( iface )->IAsyncOperation_iface, name );
}
static HRESULT WINAPI ua_ainfo_GetTrustLevel( IAsyncInfo *iface, TrustLevel *tl )
{
    return ua_async_GetTrustLevel( &impl_from_ua_async_info( iface )->IAsyncOperation_iface, tl );
}
static HRESULT WINAPI ua_ainfo_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct ua_async_activity *impl = impl_from_ua_async_info( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return impl->status == UA_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ua_ainfo_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct ua_async_activity *impl = impl_from_ua_async_info( iface );
    if (!status) return E_POINTER;
    *status = impl->status;
    return impl->status == UA_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ua_ainfo_get_ErrorCode( IAsyncInfo *iface, HRESULT *code )
{
    struct ua_async_activity *impl = impl_from_ua_async_info( iface );
    if (!code) return E_POINTER;
    if (impl->status == UA_ASYNC_CLOSED) { *code = E_ILLEGAL_METHOD_CALL; return E_ILLEGAL_METHOD_CALL; }
    *code = S_OK;
    return S_OK;
}
static HRESULT WINAPI ua_ainfo_Cancel( IAsyncInfo *iface )
{
    return impl_from_ua_async_info( iface )->status == UA_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ua_ainfo_Close( IAsyncInfo *iface )
{
    struct ua_async_activity *impl = impl_from_ua_async_info( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->status = UA_ASYNC_CLOSED;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IAsyncInfoVtbl ua_ainfo_vtbl =
{
    ua_ainfo_QueryInterface,
    ua_ainfo_AddRef,
    ua_ainfo_Release,
    ua_ainfo_GetIids,
    ua_ainfo_GetRuntimeClassName,
    ua_ainfo_GetTrustLevel,
    ua_ainfo_get_Id,
    ua_ainfo_get_Status,
    ua_ainfo_get_ErrorCode,
    ua_ainfo_Cancel,
    ua_ainfo_Close,
};

/* Completed IAsyncOperation<IVector<UserActivitySessionHistoryItem*>*> */

struct ua_async_history
{
    IAsyncOperation_IVector_UserActivitySessionHistoryItem IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    IVector_UserActivitySessionHistoryItem *result;
    IAsyncOperationCompletedHandler_IVector_UserActivitySessionHistoryItem *handler;
    BOOL handler_set;
};

static inline struct ua_async_history *impl_from_ua_hasync( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface )
{
    return CONTAINING_RECORD( iface, struct ua_async_history, IAsyncOperation_iface );
}

static inline struct ua_async_history *impl_from_ua_hasync_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct ua_async_history, IAsyncInfo_iface );
}

static HRESULT ua_hasync_qi( struct ua_async_history *impl, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_IVector_UserActivitySessionHistoryItem ))
    {
        *out = &impl->IAsyncOperation_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG ua_hasync_release( struct ua_async_history *impl )
{
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IVector_UserActivitySessionHistoryItem_Release( impl->result );
        if (impl->handler) IAsyncOperationCompletedHandler_IVector_UserActivitySessionHistoryItem_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ua_hasync_QueryInterface( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface, REFIID iid, void **out )
{
    return ua_hasync_qi( impl_from_ua_hasync( iface ), iid, out );
}
static ULONG WINAPI ua_hasync_AddRef( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface )
{
    return InterlockedIncrement( &impl_from_ua_hasync( iface )->ref );
}
static ULONG WINAPI ua_hasync_Release( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface )
{
    return ua_hasync_release( impl_from_ua_hasync( iface ) );
}
static HRESULT WINAPI ua_hasync_GetIids( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface, ULONG *c, IID **iids )
{
    IID *ret;
    if (!c || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IAsyncOperation_IVector_UserActivitySessionHistoryItem;
    ret[1] = IID_IAsyncInfo;
    *c = 2;
    *iids = ret;
    return S_OK;
}
static HRESULT WINAPI ua_hasync_GetRuntimeClassName( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVector`1<Windows.ApplicationModel.UserActivities.UserActivitySessionHistoryItem>>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI ua_hasync_GetTrustLevel( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface, TrustLevel *tl )
{
    if (!tl) return E_POINTER;
    *tl = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI ua_hasync_put_Completed( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface,
    IAsyncOperationCompletedHandler_IVector_UserActivitySessionHistoryItem *handler )
{
    struct ua_async_history *impl = impl_from_ua_hasync( iface );
    AsyncStatus status;
    AcquireSRWLockExclusive( &impl->lock );
    if (impl->status == UA_ASYNC_CLOSED) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_IVector_UserActivitySessionHistoryItem_AddRef( handler );
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
        IAsyncOperationCompletedHandler_IVector_UserActivitySessionHistoryItem_Invoke( handler, iface, status );
    return S_OK;
}
static HRESULT WINAPI ua_hasync_get_Completed( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface,
    IAsyncOperationCompletedHandler_IVector_UserActivitySessionHistoryItem **handler )
{
    struct ua_async_history *impl = impl_from_ua_hasync( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->status == UA_ASYNC_CLOSED) { ReleaseSRWLockShared( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_IVector_UserActivitySessionHistoryItem_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI ua_hasync_GetResults( IAsyncOperation_IVector_UserActivitySessionHistoryItem *iface,
    IVector_UserActivitySessionHistoryItem **results )
{
    struct ua_async_history *impl = impl_from_ua_hasync( iface );
    if (!results) return E_POINTER;
    *results = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->status == UA_ASYNC_CLOSED) { ReleaseSRWLockShared( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    *results = impl->result;
    if (*results) IVector_UserActivitySessionHistoryItem_AddRef( *results );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static const struct IAsyncOperation_IVector_UserActivitySessionHistoryItemVtbl ua_hasync_vtbl =
{
    ua_hasync_QueryInterface,
    ua_hasync_AddRef,
    ua_hasync_Release,
    ua_hasync_GetIids,
    ua_hasync_GetRuntimeClassName,
    ua_hasync_GetTrustLevel,
    ua_hasync_put_Completed,
    ua_hasync_get_Completed,
    ua_hasync_GetResults,
};

static HRESULT WINAPI ua_hainfo_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return ua_hasync_qi( impl_from_ua_hasync_info( iface ), iid, out );
}
static ULONG WINAPI ua_hainfo_AddRef( IAsyncInfo *iface )
{
    return InterlockedIncrement( &impl_from_ua_hasync_info( iface )->ref );
}
static ULONG WINAPI ua_hainfo_Release( IAsyncInfo *iface )
{
    return ua_hasync_release( impl_from_ua_hasync_info( iface ) );
}
static HRESULT WINAPI ua_hainfo_GetIids( IAsyncInfo *iface, ULONG *c, IID **iids )
{
    return ua_hasync_GetIids( &impl_from_ua_hasync_info( iface )->IAsyncOperation_iface, c, iids );
}
static HRESULT WINAPI ua_hainfo_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return ua_hasync_GetRuntimeClassName( &impl_from_ua_hasync_info( iface )->IAsyncOperation_iface, name );
}
static HRESULT WINAPI ua_hainfo_GetTrustLevel( IAsyncInfo *iface, TrustLevel *tl )
{
    return ua_hasync_GetTrustLevel( &impl_from_ua_hasync_info( iface )->IAsyncOperation_iface, tl );
}
static HRESULT WINAPI ua_hainfo_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct ua_async_history *impl = impl_from_ua_hasync_info( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return impl->status == UA_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ua_hainfo_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct ua_async_history *impl = impl_from_ua_hasync_info( iface );
    if (!status) return E_POINTER;
    *status = impl->status;
    return impl->status == UA_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ua_hainfo_get_ErrorCode( IAsyncInfo *iface, HRESULT *code )
{
    struct ua_async_history *impl = impl_from_ua_hasync_info( iface );
    if (!code) return E_POINTER;
    if (impl->status == UA_ASYNC_CLOSED) { *code = E_ILLEGAL_METHOD_CALL; return E_ILLEGAL_METHOD_CALL; }
    *code = S_OK;
    return S_OK;
}
static HRESULT WINAPI ua_hainfo_Cancel( IAsyncInfo *iface )
{
    return impl_from_ua_hasync_info( iface )->status == UA_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ua_hainfo_Close( IAsyncInfo *iface )
{
    struct ua_async_history *impl = impl_from_ua_hasync_info( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->status = UA_ASYNC_CLOSED;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IAsyncInfoVtbl ua_hainfo_vtbl =
{
    ua_hainfo_QueryInterface,
    ua_hainfo_AddRef,
    ua_hainfo_Release,
    ua_hainfo_GetIids,
    ua_hainfo_GetRuntimeClassName,
    ua_hainfo_GetTrustLevel,
    ua_hainfo_get_Id,
    ua_hainfo_get_Status,
    ua_hainfo_get_ErrorCode,
    ua_hainfo_Cancel,
    ua_hainfo_Close,
};

static HRESULT ua_hasync_create( IVector_UserActivitySessionHistoryItem *vec,
    IAsyncOperation_IVector_UserActivitySessionHistoryItem **out )
{
    struct ua_async_history *op;
    if (!(op = calloc( 1, sizeof(*op) ))) return E_OUTOFMEMORY;
    op->IAsyncOperation_iface.lpVtbl = &ua_hasync_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &ua_hainfo_vtbl;
    op->ref = 1;
    InitializeSRWLock( &op->lock );
    op->id = (UINT32)InterlockedIncrement( &next_ua_async_id );
    op->status = Completed;
    op->result = vec;
    *out = &op->IAsyncOperation_iface;
    return S_OK;
}

/* =========================================================================
 * UserActivityChannel (singleton per-process in-memory store)
 * ========================================================================= */

struct ua_activity_entry
{
    struct list entry;
    struct user_activity *activity;
};

struct ua_history_entry
{
    struct list entry;
    struct ua_history_item *item;
};

struct ua_channel
{
    IUserActivityChannel IUserActivityChannel_iface;
    IUserActivityChannel2 IUserActivityChannel2_iface;
    LONG ref;
    SRWLOCK lock;
    struct list activities;
    struct list history;
};

static struct ua_channel default_ua_channel;

static void ua_channel_record_history( struct ua_history_item *item )
{
    struct ua_history_entry *entry;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return;
    entry->item = item;
    IUserActivitySessionHistoryItem_AddRef( &item->IUserActivitySessionHistoryItem_iface );

    AcquireSRWLockExclusive( &default_ua_channel.lock );
    list_add_head( &default_ua_channel.history, &entry->entry );
    ReleaseSRWLockExclusive( &default_ua_channel.lock );
}

static inline struct ua_channel *impl_from_IUserActivityChannel( IUserActivityChannel *iface )
{
    return CONTAINING_RECORD( iface, struct ua_channel, IUserActivityChannel_iface );
}

static HRESULT WINAPI uac_QueryInterface( IUserActivityChannel *iface, REFIID iid, void **out )
{
    struct ua_channel *impl = impl_from_IUserActivityChannel( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUserActivityChannel ))
    {
        *out = &impl->IUserActivityChannel_iface;
        IUserActivityChannel_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUserActivityChannel2 ))
    {
        *out = &impl->IUserActivityChannel2_iface;
        IUserActivityChannel_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI uac_AddRef( IUserActivityChannel *iface )
{
    return InterlockedIncrement( &impl_from_IUserActivityChannel( iface )->ref );
}

static ULONG WINAPI uac_Release( IUserActivityChannel *iface )
{
    return InterlockedDecrement( &impl_from_IUserActivityChannel( iface )->ref );
}

static HRESULT WINAPI uac_GetIids( IUserActivityChannel *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IUserActivityChannel;
    ret[1] = IID_IUserActivityChannel2;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI uac_GetRuntimeClassName( IUserActivityChannel *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityChannel,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityChannel ),
                                class_name );
}

static HRESULT WINAPI uac_GetTrustLevel( IUserActivityChannel *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uac_GetOrCreateUserActivityAsync( IUserActivityChannel *iface, HSTRING activity_id,
    IAsyncOperation_UserActivity **operation )
{
    struct ua_channel *impl = impl_from_IUserActivityChannel( iface );
    struct ua_activity_entry *e, *new_entry;
    struct user_activity *act = NULL;
    struct ua_async_activity *op;
    const WCHAR *id_buf;
    UINT32 id_len = 0;
    HRESULT hr;

    TRACE( "iface %p, activity_id %s, operation %p.\n", iface, debugstr_hstring( activity_id ), operation );
    if (!operation) return E_POINTER;
    *operation = NULL;

    id_buf = WindowsGetStringRawBuffer( activity_id, &id_len );
    if (!id_len) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( e, &impl->activities, struct ua_activity_entry, entry )
    {
        const WCHAR *existing = WindowsGetStringRawBuffer( e->activity->activity_id, NULL );
        if (!wcscmp( existing, id_buf ))
        {
            act = e->activity;
            IUserActivity_AddRef( &act->IUserActivity_iface );
            break;
        }
    }
    if (!act)
    {
        if (SUCCEEDED(hr = user_activity_create( activity_id, &act )))
        {
            if ((new_entry = calloc( 1, sizeof(*new_entry) )))
            {
                new_entry->activity = act;
                IUserActivity_AddRef( &act->IUserActivity_iface );
                list_add_tail( &impl->activities, &new_entry->entry );
            }
        }
        else
        {
            ReleaseSRWLockExclusive( &impl->lock );
            return hr;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (!(op = calloc( 1, sizeof(*op) )))
    {
        IUserActivity_Release( &act->IUserActivity_iface );
        return E_OUTOFMEMORY;
    }
    op->IAsyncOperation_iface.lpVtbl = &ua_async_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &ua_ainfo_vtbl;
    op->ref = 1;
    InitializeSRWLock( &op->lock );
    op->id = (UINT32)InterlockedIncrement( &next_ua_async_id );
    op->status = Completed;
    op->result = &act->IUserActivity_iface;
    *operation = &op->IAsyncOperation_iface;
    return S_OK;
}

static HRESULT WINAPI uac_DeleteActivityAsync( IUserActivityChannel *iface, HSTRING activity_id,
    IAsyncAction **operation )
{
    struct ua_channel *impl = impl_from_IUserActivityChannel( iface );
    struct ua_activity_entry *ae, *ae_next;
    struct ua_history_entry *he, *he_next;
    const WCHAR *id_buf;

    TRACE( "iface %p, activity_id %s, operation %p.\n", iface, debugstr_hstring( activity_id ), operation );
    if (!operation) return E_POINTER;

    id_buf = WindowsGetStringRawBuffer( activity_id, NULL );
    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY_SAFE( ae, ae_next, &impl->activities, struct ua_activity_entry, entry )
    {
        if (!wcscmp( WindowsGetStringRawBuffer( ae->activity->activity_id, NULL ), id_buf ))
        {
            list_remove( &ae->entry );
            IUserActivity_Release( &ae->activity->IUserActivity_iface );
            free( ae );
        }
    }
    LIST_FOR_EACH_ENTRY_SAFE( he, he_next, &impl->history, struct ua_history_entry, entry )
    {
        HSTRING h_id = NULL;
        if (SUCCEEDED(IUserActivity_get_ActivityId( he->item->activity, &h_id )))
        {
            BOOL match = !wcscmp( WindowsGetStringRawBuffer( h_id, NULL ), id_buf );
            WindowsDeleteString( h_id );
            if (match)
            {
                list_remove( &he->entry );
                IUserActivitySessionHistoryItem_Release( &he->item->IUserActivitySessionHistoryItem_iface );
                free( he );
            }
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    return twinapi_create_completed_async_action( S_OK, operation );
}

static HRESULT WINAPI uac_DeleteAllActivitiesAsync( IUserActivityChannel *iface, IAsyncAction **operation )
{
    struct ua_channel *impl = impl_from_IUserActivityChannel( iface );
    struct ua_activity_entry *ae, *ae_next;
    struct ua_history_entry *he, *he_next;

    TRACE( "iface %p, operation %p.\n", iface, operation );
    if (!operation) return E_POINTER;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY_SAFE( ae, ae_next, &impl->activities, struct ua_activity_entry, entry )
    {
        list_remove( &ae->entry );
        IUserActivity_Release( &ae->activity->IUserActivity_iface );
        free( ae );
    }
    LIST_FOR_EACH_ENTRY_SAFE( he, he_next, &impl->history, struct ua_history_entry, entry )
    {
        list_remove( &he->entry );
        IUserActivitySessionHistoryItem_Release( &he->item->IUserActivitySessionHistoryItem_iface );
        free( he );
    }
    ReleaseSRWLockExclusive( &impl->lock );

    return twinapi_create_completed_async_action( S_OK, operation );
}

static const struct IUserActivityChannelVtbl uac_vtbl =
{
    uac_QueryInterface,
    uac_AddRef,
    uac_Release,
    uac_GetIids,
    uac_GetRuntimeClassName,
    uac_GetTrustLevel,
    uac_GetOrCreateUserActivityAsync,
    uac_DeleteActivityAsync,
    uac_DeleteAllActivitiesAsync,
};

DEFINE_IINSPECTABLE( uac2, IUserActivityChannel2, struct ua_channel, IUserActivityChannel_iface )

static HRESULT WINAPI uac2_GetRecentUserActivitiesAsync( IUserActivityChannel2 *iface, INT32 max_unique_activities,
    IAsyncOperation_IVector_UserActivitySessionHistoryItem **operation )
{
    struct ua_channel *impl = impl_from_IUserActivityChannel2( iface );
    struct ua_hist_vec *vec;
    struct ua_history_entry *he;
    INT32 added = 0;
    HRESULT hr;

    TRACE( "iface %p, max_unique_activities %d, operation %p.\n", iface, max_unique_activities, operation );
    if (!operation) return E_POINTER;
    *operation = NULL;

    if (!(vec = ua_hi_vec_create())) return E_OUTOFMEMORY;

    if (max_unique_activities > 0)
    {
        AcquireSRWLockShared( &impl->lock );
        LIST_FOR_EACH_ENTRY( he, &impl->history, struct ua_history_entry, entry )
        {
            if (added >= max_unique_activities) break;
            IVector_UserActivitySessionHistoryItem_Append( &vec->IVector_iface,
                                                           &he->item->IUserActivitySessionHistoryItem_iface );
            added++;
        }
        ReleaseSRWLockShared( &impl->lock );
    }

    if (FAILED(hr = ua_hasync_create( &vec->IVector_iface, operation )))
    {
        IVector_UserActivitySessionHistoryItem_Release( &vec->IVector_iface );
        return hr;
    }
    return S_OK;
}

static HRESULT WINAPI uac2_GetSessionHistoryItemsForUserActivityAsync( IUserActivityChannel2 *iface,
    HSTRING activity_id, DateTime start_time,
    IAsyncOperation_IVector_UserActivitySessionHistoryItem **operation )
{
    struct ua_channel *impl = impl_from_IUserActivityChannel2( iface );
    struct ua_hist_vec *vec;
    struct ua_history_entry *he;
    const WCHAR *id_buf;
    HRESULT hr;

    TRACE( "iface %p, activity_id %s, operation %p.\n", iface, debugstr_hstring( activity_id ), operation );
    if (!operation) return E_POINTER;
    *operation = NULL;

    if (!(vec = ua_hi_vec_create())) return E_OUTOFMEMORY;
    id_buf = WindowsGetStringRawBuffer( activity_id, NULL );

    AcquireSRWLockShared( &impl->lock );
    LIST_FOR_EACH_ENTRY( he, &impl->history, struct ua_history_entry, entry )
    {
        HSTRING h_id = NULL;
        if (he->item->start_time.UniversalTime >= start_time.UniversalTime &&
            SUCCEEDED(IUserActivity_get_ActivityId( he->item->activity, &h_id )))
        {
            BOOL match = !wcscmp( WindowsGetStringRawBuffer( h_id, NULL ), id_buf );
            WindowsDeleteString( h_id );
            if (match)
                IVector_UserActivitySessionHistoryItem_Append( &vec->IVector_iface,
                                                               &he->item->IUserActivitySessionHistoryItem_iface );
        }
    }
    ReleaseSRWLockShared( &impl->lock );

    if (FAILED(hr = ua_hasync_create( &vec->IVector_iface, operation )))
    {
        IVector_UserActivitySessionHistoryItem_Release( &vec->IVector_iface );
        return hr;
    }
    return S_OK;
}

static const struct IUserActivityChannel2Vtbl uac2_vtbl =
{
    uac2_QueryInterface,
    uac2_AddRef,
    uac2_Release,
    uac2_GetIids,
    uac2_GetRuntimeClassName,
    uac2_GetTrustLevel,
    uac2_GetRecentUserActivitiesAsync,
    uac2_GetSessionHistoryItemsForUserActivityAsync,
};

static struct ua_channel default_ua_channel =
{
    { &uac_vtbl },
    { &uac2_vtbl },
    1,
    SRWLOCK_INIT,
    LIST_INIT( default_ua_channel.activities ),
    LIST_INIT( default_ua_channel.history ),
};

/* =========================================================================
 * UserActivityChannel factory (Statics 1..3)
 * ========================================================================= */

static LONG auto_session_creation_disabled = 0;

struct ua_channel_factory
{
    IActivationFactory IActivationFactory_iface;
    IUserActivityChannelStatics IUserActivityChannelStatics_iface;
    IUserActivityChannelStatics2 IUserActivityChannelStatics2_iface;
    IUserActivityChannelStatics3 IUserActivityChannelStatics3_iface;
    LONG ref;
};

static inline struct ua_channel_factory *impl_from_uac_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct ua_channel_factory, IActivationFactory_iface );
}

static HRESULT WINAPI uac_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct ua_channel_factory *impl = impl_from_uac_af( iface );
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
    if (IsEqualGUID( iid, &IID_IUserActivityChannelStatics ))
    {
        *out = &impl->IUserActivityChannelStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUserActivityChannelStatics2 ))
    {
        *out = &impl->IUserActivityChannelStatics2_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUserActivityChannelStatics3 ))
    {
        *out = &impl->IUserActivityChannelStatics3_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI uac_af_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_uac_af( iface )->ref );
}

static ULONG WINAPI uac_af_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_uac_af( iface )->ref );
}

static HRESULT WINAPI uac_af_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 4 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IActivationFactory;
    ret[1] = IID_IUserActivityChannelStatics;
    ret[2] = IID_IUserActivityChannelStatics2;
    ret[3] = IID_IUserActivityChannelStatics3;
    *iid_count = 4;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI uac_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityChannel,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityChannel ),
                                class_name );
}

static HRESULT WINAPI uac_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uac_af_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl uac_af_vtbl =
{
    uac_af_QueryInterface,
    uac_af_AddRef,
    uac_af_Release,
    uac_af_GetIids,
    uac_af_GetRuntimeClassName,
    uac_af_GetTrustLevel,
    uac_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( uac_statics, IUserActivityChannelStatics, struct ua_channel_factory, IActivationFactory_iface )

static HRESULT WINAPI uac_statics_GetDefault( IUserActivityChannelStatics *iface, IUserActivityChannel **result )
{
    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = &default_ua_channel.IUserActivityChannel_iface;
    IUserActivityChannel_AddRef( *result );
    return S_OK;
}

static const struct IUserActivityChannelStaticsVtbl uac_statics_vtbl =
{
    uac_statics_QueryInterface,
    uac_statics_AddRef,
    uac_statics_Release,
    uac_statics_GetIids,
    uac_statics_GetRuntimeClassName,
    uac_statics_GetTrustLevel,
    uac_statics_GetDefault,
};

DEFINE_IINSPECTABLE( uac_statics2, IUserActivityChannelStatics2, struct ua_channel_factory, IActivationFactory_iface )

static HRESULT WINAPI uac_statics2_DisableAutoSessionCreation( IUserActivityChannelStatics2 *iface )
{
    TRACE( "iface %p.\n", iface );
    InterlockedExchange( &auto_session_creation_disabled, 1 );
    return S_OK;
}

static HRESULT WINAPI uac_statics2_TryGetForWebAccount( IUserActivityChannelStatics2 *iface,
    IWebAccount *account, IUserActivityChannel **result )
{
    TRACE( "iface %p, account %p, result %p.\n", iface, account, result );
    if (!result) return E_POINTER;
    *result = &default_ua_channel.IUserActivityChannel_iface;
    IUserActivityChannel_AddRef( *result );
    return S_OK;
}

static const struct IUserActivityChannelStatics2Vtbl uac_statics2_vtbl =
{
    uac_statics2_QueryInterface,
    uac_statics2_AddRef,
    uac_statics2_Release,
    uac_statics2_GetIids,
    uac_statics2_GetRuntimeClassName,
    uac_statics2_GetTrustLevel,
    uac_statics2_DisableAutoSessionCreation,
    uac_statics2_TryGetForWebAccount,
};

DEFINE_IINSPECTABLE( uac_statics3, IUserActivityChannelStatics3, struct ua_channel_factory, IActivationFactory_iface )

static HRESULT WINAPI uac_statics3_GetForUser( IUserActivityChannelStatics3 *iface,
    IUser *user, IUserActivityChannel **result )
{
    TRACE( "iface %p, user %p, result %p.\n", iface, user, result );
    if (!result) return E_POINTER;
    *result = &default_ua_channel.IUserActivityChannel_iface;
    IUserActivityChannel_AddRef( *result );
    return S_OK;
}

static const struct IUserActivityChannelStatics3Vtbl uac_statics3_vtbl =
{
    uac_statics3_QueryInterface,
    uac_statics3_AddRef,
    uac_statics3_Release,
    uac_statics3_GetIids,
    uac_statics3_GetRuntimeClassName,
    uac_statics3_GetTrustLevel,
    uac_statics3_GetForUser,
};

static struct ua_channel_factory ua_channel_factory_obj =
{
    { &uac_af_vtbl },
    { &uac_statics_vtbl },
    { &uac_statics2_vtbl },
    { &uac_statics3_vtbl },
    1,
};

IActivationFactory *user_activity_channel_factory = &ua_channel_factory_obj.IActivationFactory_iface;

/* =========================================================================
 * UserActivityRequestManager
 * ========================================================================= */

struct ua_req_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_UserActivityRequestManager_UserActivityRequestedEventArgs *handler;
};

struct ua_request_manager
{
    IUserActivityRequestManager IUserActivityRequestManager_iface;
    LONG ref;
    SRWLOCK lock;
    INT64 next_token;
    struct list handlers;
};

static inline struct ua_request_manager *impl_from_IUserActivityRequestManager( IUserActivityRequestManager *iface )
{
    return CONTAINING_RECORD( iface, struct ua_request_manager, IUserActivityRequestManager_iface );
}

static HRESULT WINAPI uarm_QueryInterface( IUserActivityRequestManager *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUserActivityRequestManager ))
    {
        *out = iface;
        IUserActivityRequestManager_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI uarm_AddRef( IUserActivityRequestManager *iface )
{
    return InterlockedIncrement( &impl_from_IUserActivityRequestManager( iface )->ref );
}

static ULONG WINAPI uarm_Release( IUserActivityRequestManager *iface )
{
    return InterlockedDecrement( &impl_from_IUserActivityRequestManager( iface )->ref );
}

static HRESULT WINAPI uarm_GetIids( IUserActivityRequestManager *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IUserActivityRequestManager;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI uarm_GetRuntimeClassName( IUserActivityRequestManager *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityRequestManager,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityRequestManager ),
                                class_name );
}

static HRESULT WINAPI uarm_GetTrustLevel( IUserActivityRequestManager *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uarm_add_UserActivityRequested( IUserActivityRequestManager *iface,
    ITypedEventHandler_UserActivityRequestManager_UserActivityRequestedEventArgs *handler,
    EventRegistrationToken *token )
{
    struct ua_request_manager *impl = impl_from_IUserActivityRequestManager( iface );
    struct ua_req_handler_entry *entry;

    TRACE( "iface %p, handler %p, token %p.\n", iface, handler, token );
    if (!handler) return E_INVALIDARG;
    if (!token) return E_POINTER;
    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    ITypedEventHandler_UserActivityRequestManager_UserActivityRequestedEventArgs_AddRef( handler );

    AcquireSRWLockExclusive( &impl->lock );
    entry->token.value = ++impl->next_token;
    list_add_tail( &impl->handlers, &entry->entry );
    *token = entry->token;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI uarm_remove_UserActivityRequested( IUserActivityRequestManager *iface,
    EventRegistrationToken token )
{
    struct ua_request_manager *impl = impl_from_IUserActivityRequestManager( iface );
    struct ua_req_handler_entry *e, *found = NULL;

    TRACE( "iface %p, token %I64d.\n", iface, token.value );
    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( e, &impl->handlers, struct ua_req_handler_entry, entry )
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
        ITypedEventHandler_UserActivityRequestManager_UserActivityRequestedEventArgs_Release( found->handler );
        free( found );
    }
    return S_OK;
}

static const struct IUserActivityRequestManagerVtbl uarm_vtbl =
{
    uarm_QueryInterface,
    uarm_AddRef,
    uarm_Release,
    uarm_GetIids,
    uarm_GetRuntimeClassName,
    uarm_GetTrustLevel,
    uarm_add_UserActivityRequested,
    uarm_remove_UserActivityRequested,
};

static struct ua_request_manager default_ua_request_manager =
{
    { &uarm_vtbl },
    1,
    SRWLOCK_INIT,
    0,
    LIST_INIT( default_ua_request_manager.handlers ),
};

struct ua_request_manager_factory
{
    IActivationFactory IActivationFactory_iface;
    IUserActivityRequestManagerStatics IUserActivityRequestManagerStatics_iface;
    LONG ref;
};

static inline struct ua_request_manager_factory *impl_from_uarm_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct ua_request_manager_factory, IActivationFactory_iface );
}

static HRESULT WINAPI uarm_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct ua_request_manager_factory *impl = impl_from_uarm_af( iface );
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
    if (IsEqualGUID( iid, &IID_IUserActivityRequestManagerStatics ))
    {
        *out = &impl->IUserActivityRequestManagerStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI uarm_af_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_uarm_af( iface )->ref );
}

static ULONG WINAPI uarm_af_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_uarm_af( iface )->ref );
}

static HRESULT WINAPI uarm_af_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IActivationFactory;
    ret[1] = IID_IUserActivityRequestManagerStatics;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI uarm_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityRequestManager,
                                wcslen( RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityRequestManager ),
                                class_name );
}

static HRESULT WINAPI uarm_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uarm_af_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl uarm_af_vtbl =
{
    uarm_af_QueryInterface,
    uarm_af_AddRef,
    uarm_af_Release,
    uarm_af_GetIids,
    uarm_af_GetRuntimeClassName,
    uarm_af_GetTrustLevel,
    uarm_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( uarm_statics, IUserActivityRequestManagerStatics,
                     struct ua_request_manager_factory, IActivationFactory_iface )

static HRESULT WINAPI uarm_statics_GetForCurrentView( IUserActivityRequestManagerStatics *iface,
    IUserActivityRequestManager **result )
{
    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = &default_ua_request_manager.IUserActivityRequestManager_iface;
    IUserActivityRequestManager_AddRef( *result );
    return S_OK;
}

static const struct IUserActivityRequestManagerStaticsVtbl uarm_statics_vtbl =
{
    uarm_statics_QueryInterface,
    uarm_statics_AddRef,
    uarm_statics_Release,
    uarm_statics_GetIids,
    uarm_statics_GetRuntimeClassName,
    uarm_statics_GetTrustLevel,
    uarm_statics_GetForCurrentView,
};

static struct ua_request_manager_factory ua_request_manager_factory_obj =
{
    { &uarm_af_vtbl },
    { &uarm_statics_vtbl },
    1,
};

IActivationFactory *user_activity_request_manager_factory = &ua_request_manager_factory_obj.IActivationFactory_iface;
