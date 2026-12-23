/*
 * WinRT Windows.UI.Notifications Toast & NotificationData Implementation
 *
 * Copyright 2026 Vibhav Pant for CodeWeavers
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

WINE_DEFAULT_DEBUG_CHANNEL(wpnapps);

/* IToastNotificationStatics {2aa8f213-d8c9-48fe-b641-4a63d69ce079} */
static const IID local_IID_IToastNotificationStatics =
    { 0x2aa8f213, 0xd8c9, 0x48fe, { 0xb6, 0x41, 0x4a, 0x63, 0xd6, 0x9c, 0xe0, 0x79 } };

typedef struct ILocalToastNotificationStatics ILocalToastNotificationStatics;
typedef struct ILocalToastNotificationStaticsVtbl
{
    HRESULT (WINAPI *QueryInterface)( ILocalToastNotificationStatics *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( ILocalToastNotificationStatics *iface );
    ULONG (WINAPI *Release)( ILocalToastNotificationStatics *iface );
    HRESULT (WINAPI *GetIids)( ILocalToastNotificationStatics *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( ILocalToastNotificationStatics *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( ILocalToastNotificationStatics *iface, TrustLevel *level );
    HRESULT (WINAPI *get_IsExpandableContentSupported)( ILocalToastNotificationStatics *iface, boolean *value );
} ILocalToastNotificationStaticsVtbl;
struct ILocalToastNotificationStatics { const ILocalToastNotificationStaticsVtbl *lpVtbl; };

/* Forward declarations */
static HRESULT create_toast_notifier( HSTRING app_id, IToastNotifier **out );
static HRESULT create_toast_notification_history( IToastNotificationHistory **out );
static HRESULT create_toast_manager_for_user( IUser *user, IToastNotificationManagerForUser **out );

static LONG g_next_token = 0;
static NotificationMirroring g_mirroring = NotificationMirroring_Allowed;

/* Global in-memory active toast history store */
struct toast_history_entry
{
    HSTRING app_id;
    IToastNotification *toast;
};

static CRITICAL_SECTION g_history_cs;
static CRITICAL_SECTION_DEBUG g_history_cs_debug =
{
    0, 0, &g_history_cs,
    { &g_history_cs_debug.ProcessLocksList, &g_history_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": g_history_cs") }
};
static CRITICAL_SECTION g_history_cs = { &g_history_cs_debug, -1, 0, 0, 0, 0 };

static struct toast_history_entry *g_history = NULL;
static UINT32 g_history_count = 0;
static UINT32 g_history_cap = 0;

static BOOL hstring_equals( HSTRING a, HSTRING b )
{
    INT32 cmp = 0;
    if (!a && !b) return TRUE;
    if (WindowsIsStringEmpty( a ) && WindowsIsStringEmpty( b )) return TRUE;
    return SUCCEEDED(WindowsCompareStringOrdinal( a, b, &cmp )) && cmp == 0;
}

static void toast_get_tag_group( IToastNotification *toast, HSTRING *tag, HSTRING *group )
{
    IToastNotification2 *t2 = NULL;
    *tag = NULL;
    *group = NULL;
    if (SUCCEEDED(IToastNotification_QueryInterface( toast, &IID_IToastNotification2, (void **)&t2 )))
    {
        IToastNotification2_get_Tag( t2, tag );
        IToastNotification2_get_Group( t2, group );
        IToastNotification2_Release( t2 );
    }
}

/*
 * ToastDismissedEventArgs
 */
struct toast_dismissed_args
{
    IToastDismissedEventArgs IToastDismissedEventArgs_iface;
    LONG ref;
    ToastDismissalReason reason;
};

static inline struct toast_dismissed_args *impl_from_IToastDismissedEventArgs( IToastDismissedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct toast_dismissed_args, IToastDismissedEventArgs_iface );
}

static HRESULT WINAPI dismissed_args_QueryInterface( IToastDismissedEventArgs *iface, REFIID iid, void **out )
{
    struct toast_dismissed_args *impl = impl_from_IToastDismissedEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IToastDismissedEventArgs ))
    {
        *out = &impl->IToastDismissedEventArgs_iface;
        IToastDismissedEventArgs_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dismissed_args_AddRef( IToastDismissedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IToastDismissedEventArgs( iface )->ref );
}

static ULONG WINAPI dismissed_args_Release( IToastDismissedEventArgs *iface )
{
    struct toast_dismissed_args *impl = impl_from_IToastDismissedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI dismissed_args_GetIids( IToastDismissedEventArgs *iface, ULONG *count, IID **iids )
{
    return wpnapps_alloc_iids( &IID_IToastDismissedEventArgs, 1, count, iids );
}

static HRESULT WINAPI dismissed_args_GetRuntimeClassName( IToastDismissedEventArgs *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ToastDismissedEventArgs";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI dismissed_args_GetTrustLevel( IToastDismissedEventArgs *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dismissed_args_get_Reason( IToastDismissedEventArgs *iface, ToastDismissalReason *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IToastDismissedEventArgs( iface )->reason;
    return S_OK;
}

static const IToastDismissedEventArgsVtbl toast_dismissed_args_vtbl =
{
    dismissed_args_QueryInterface,
    dismissed_args_AddRef,
    dismissed_args_Release,
    dismissed_args_GetIids,
    dismissed_args_GetRuntimeClassName,
    dismissed_args_GetTrustLevel,
    dismissed_args_get_Reason,
};

static HRESULT create_toast_dismissed_args( ToastDismissalReason reason, IToastDismissedEventArgs **out )
{
    struct toast_dismissed_args *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IToastDismissedEventArgs_iface.lpVtbl = &toast_dismissed_args_vtbl;
    impl->ref = 1;
    impl->reason = reason;
    *out = &impl->IToastDismissedEventArgs_iface;
    return S_OK;
}

/*
 * NotificationData
 */
struct notification_data
{
    INotificationData INotificationData_iface;
    LONG ref;
    __FIMap_2_HSTRING_HSTRING *values;
    UINT32 sequence_number;
};

static inline struct notification_data *impl_from_INotificationData( INotificationData *iface )
{
    return CONTAINING_RECORD( iface, struct notification_data, INotificationData_iface );
}

static HRESULT WINAPI notif_data_QueryInterface( INotificationData *iface, REFIID iid, void **out )
{
    struct notification_data *impl = impl_from_INotificationData( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_INotificationData ))
    {
        *out = &impl->INotificationData_iface;
        INotificationData_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI notif_data_AddRef( INotificationData *iface )
{
    return InterlockedIncrement( &impl_from_INotificationData( iface )->ref );
}

static ULONG WINAPI notif_data_Release( INotificationData *iface )
{
    struct notification_data *impl = impl_from_INotificationData( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->values) __FIMap_2_HSTRING_HSTRING_Release( impl->values );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI notif_data_GetIids( INotificationData *iface, ULONG *count, IID **iids )
{
    return wpnapps_alloc_iids( &IID_INotificationData, 1, count, iids );
}

static HRESULT WINAPI notif_data_GetRuntimeClassName( INotificationData *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.NotificationData";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI notif_data_GetTrustLevel( INotificationData *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI notif_data_get_Values( INotificationData *iface, __FIMap_2_HSTRING_HSTRING **value )
{
    struct notification_data *impl = impl_from_INotificationData( iface );
    if (!value) return E_POINTER;
    *value = impl->values;
    __FIMap_2_HSTRING_HSTRING_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI notif_data_get_SequenceNumber( INotificationData *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_INotificationData( iface )->sequence_number;
    return S_OK;
}

static HRESULT WINAPI notif_data_put_SequenceNumber( INotificationData *iface, UINT32 value )
{
    impl_from_INotificationData( iface )->sequence_number = value;
    return S_OK;
}

static const INotificationDataVtbl notification_data_vtbl =
{
    notif_data_QueryInterface,
    notif_data_AddRef,
    notif_data_Release,
    notif_data_GetIids,
    notif_data_GetRuntimeClassName,
    notif_data_GetTrustLevel,
    notif_data_get_Values,
    notif_data_get_SequenceNumber,
    notif_data_put_SequenceNumber,
};

static HRESULT create_notification_data( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *initial_values,
                                         UINT32 seq_num, INotificationData **out )
{
    struct notification_data *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->INotificationData_iface.lpVtbl = &notification_data_vtbl;
    impl->ref = 1;
    impl->sequence_number = seq_num;
    hr = wpnapps_create_string_map( &impl->values );
    if (FAILED(hr))
    {
        free( impl );
        return hr;
    }

    if (initial_values)
    {
        __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iter = NULL;
        hr = __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING_First( initial_values, &iter );
        if (SUCCEEDED(hr) && iter)
        {
            boolean has_cur = FALSE;
            while (SUCCEEDED(__FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING_get_HasCurrent( iter, &has_cur )) && has_cur)
            {
                __FIKeyValuePair_2_HSTRING_HSTRING *kvp = NULL;
                if (SUCCEEDED(__FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING_get_Current( iter, &kvp )) && kvp)
                {
                    HSTRING k = NULL, v = NULL;
                    boolean replaced = FALSE;
                    if (SUCCEEDED(__FIKeyValuePair_2_HSTRING_HSTRING_get_Key( kvp, &k )) &&
                        SUCCEEDED(__FIKeyValuePair_2_HSTRING_HSTRING_get_Value( kvp, &v )))
                    {
                        __FIMap_2_HSTRING_HSTRING_Insert( impl->values, k, v, &replaced );
                    }
                    if (k) WindowsDeleteString( k );
                    if (v) WindowsDeleteString( v );
                    __FIKeyValuePair_2_HSTRING_HSTRING_Release( kvp );
                }
                if (FAILED(__FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING_MoveNext( iter, &has_cur )))
                    break;
            }
            __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING_Release( iter );
        }
    }

    *out = &impl->INotificationData_iface;
    return S_OK;
}

struct notif_data_factory
{
    IActivationFactory IActivationFactory_iface;
    INotificationDataFactory INotificationDataFactory_iface;
    LONG ref;
};

static inline struct notif_data_factory *impl_ndf_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct notif_data_factory, IActivationFactory_iface );
}

static HRESULT WINAPI ndf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct notif_data_factory *impl = impl_ndf_from_IActivationFactory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_INotificationDataFactory ))
    {
        *out = &impl->INotificationDataFactory_iface;
        INotificationDataFactory_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ndf_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_ndf_from_IActivationFactory( iface )->ref );
}

static ULONG WINAPI ndf_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_ndf_from_IActivationFactory( iface )->ref );
}

static HRESULT WINAPI ndf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_INotificationDataFactory };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI ndf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.NotificationData";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI ndf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI ndf_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    INotificationData *data = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    hr = create_notification_data( NULL, 0, &data );
    if (FAILED(hr)) return hr;
    *out = (IInspectable *)data;
    return S_OK;
}

static const IActivationFactoryVtbl notif_data_act_factory_vtbl =
{
    ndf_QueryInterface,
    ndf_AddRef,
    ndf_Release,
    ndf_GetIids,
    ndf_GetRuntimeClassName,
    ndf_GetTrustLevel,
    ndf_ActivateInstance,
};

DEFINE_IINSPECTABLE( ndf_factory, INotificationDataFactory, struct notif_data_factory, IActivationFactory_iface );

static HRESULT WINAPI ndf_factory_CreateWithValuesAndSeq( INotificationDataFactory *iface,
                                                          __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *values,
                                                          UINT32 seq_num, INotificationData **out )
{
    return create_notification_data( values, seq_num, out );
}

static HRESULT WINAPI ndf_factory_CreateWithValues( INotificationDataFactory *iface,
                                                    __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *values,
                                                    INotificationData **out )
{
    return create_notification_data( values, 0, out );
}

static const INotificationDataFactoryVtbl notif_data_factory_vtbl =
{
    ndf_factory_QueryInterface,
    ndf_factory_AddRef,
    ndf_factory_Release,
    ndf_factory_GetIids,
    ndf_factory_GetRuntimeClassName,
    ndf_factory_GetTrustLevel,
    ndf_factory_CreateWithValuesAndSeq,
    ndf_factory_CreateWithValues,
};

static struct notif_data_factory notif_data_factory_inst =
{
    { &notif_data_act_factory_vtbl },
    { &notif_data_factory_vtbl },
    1
};

IActivationFactory *notification_data_factory = &notif_data_factory_inst.IActivationFactory_iface;

/*
 * ToastNotification (IToastNotification, 2, 3, 4, 6)
 */
struct dismissed_handler_entry
{
    EventRegistrationToken token;
    __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs *handler;
};

struct activated_handler_entry
{
    EventRegistrationToken token;
    __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_IInspectable *handler;
};

struct failed_handler_entry
{
    EventRegistrationToken token;
    __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastFailedEventArgs *handler;
};

struct toast_notification
{
    IToastNotification IToastNotification_iface;
    IToastNotification2 IToastNotification2_iface;
    IToastNotification3 IToastNotification3_iface;
    IToastNotification4 IToastNotification4_iface;
    IToastNotification6 IToastNotification6_iface;
    LONG ref;
    CRITICAL_SECTION cs;

    IXmlDocument *content;
    __FIReference_1_DateTime *expiration;
    HSTRING tag;
    HSTRING group;
    boolean suppress_popup;
    NotificationMirroring mirroring;
    HSTRING remote_id;
    INotificationData *data;
    ToastNotificationPriority priority;
    boolean expires_on_reboot;

    struct dismissed_handler_entry *dismissed_handlers;
    UINT32 dismissed_count;
    struct activated_handler_entry *activated_handlers;
    UINT32 activated_count;
    struct failed_handler_entry *failed_handlers;
    UINT32 failed_count;
};

static inline struct toast_notification *impl_from_IToastNotification( IToastNotification *iface )
{
    return CONTAINING_RECORD( iface, struct toast_notification, IToastNotification_iface );
}

static HRESULT WINAPI toast_notif_QueryInterface( IToastNotification *iface, REFIID iid, void **out )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IToastNotification ))
    {
        *out = &impl->IToastNotification_iface;
        IToastNotification_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotification2 ))
    {
        *out = &impl->IToastNotification2_iface;
        IToastNotification2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotification3 ))
    {
        *out = &impl->IToastNotification3_iface;
        IToastNotification3_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotification4 ))
    {
        *out = &impl->IToastNotification4_iface;
        IToastNotification4_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotification6 ))
    {
        *out = &impl->IToastNotification6_iface;
        IToastNotification6_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI toast_notif_AddRef( IToastNotification *iface )
{
    return InterlockedIncrement( &impl_from_IToastNotification( iface )->ref );
}

static ULONG WINAPI toast_notif_Release( IToastNotification *iface )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        if (impl->content) IXmlDocument_Release( impl->content );
        if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
        if (impl->tag) WindowsDeleteString( impl->tag );
        if (impl->group) WindowsDeleteString( impl->group );
        if (impl->remote_id) WindowsDeleteString( impl->remote_id );
        if (impl->data) INotificationData_Release( impl->data );
        for (i = 0; i < impl->dismissed_count; i++)
            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs_Release( impl->dismissed_handlers[i].handler );
        for (i = 0; i < impl->activated_count; i++)
            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_IInspectable_Release( impl->activated_handlers[i].handler );
        for (i = 0; i < impl->failed_count; i++)
            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastFailedEventArgs_Release( impl->failed_handlers[i].handler );
        free( impl->dismissed_handlers );
        free( impl->activated_handlers );
        free( impl->failed_handlers );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI toast_notif_GetIids( IToastNotification *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IToastNotification,
        IID_IToastNotification2,
        IID_IToastNotification3,
        IID_IToastNotification4,
        IID_IToastNotification6,
    };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI toast_notif_GetRuntimeClassName( IToastNotification *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ToastNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI toast_notif_GetTrustLevel( IToastNotification *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI toast_notif_get_Content( IToastNotification *iface, IXmlDocument **value )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    if (!value) return E_POINTER;
    *value = impl->content;
    if (*value) IXmlDocument_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI toast_notif_put_ExpirationTime( IToastNotification *iface,
                                                    __FIReference_1_DateTime *value )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
    impl->expiration = value;
    if (value) __FIReference_1_DateTime_AddRef( value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif_get_ExpirationTime( IToastNotification *iface,
                                                    __FIReference_1_DateTime **value )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->expiration;
    if (*value) __FIReference_1_DateTime_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif_add_Dismissed( IToastNotification *iface,
                                                 __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs *handler,
                                                 EventRegistrationToken *token )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    struct dismissed_handler_entry *ne;

    if (!handler || !token) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    ne = realloc( impl->dismissed_handlers, (impl->dismissed_count + 1) * sizeof(*ne) );
    if (!ne)
    {
        LeaveCriticalSection( &impl->cs );
        return E_OUTOFMEMORY;
    }
    impl->dismissed_handlers = ne;
    token->value = InterlockedIncrement( &g_next_token );
    impl->dismissed_handlers[impl->dismissed_count].token = *token;
    impl->dismissed_handlers[impl->dismissed_count].handler = handler;
    __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs_AddRef( handler );
    impl->dismissed_count++;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif_remove_Dismissed( IToastNotification *iface, EventRegistrationToken token )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    UINT32 i;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->dismissed_count; i++)
    {
        if (impl->dismissed_handlers[i].token.value == token.value)
        {
            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs_Release( impl->dismissed_handlers[i].handler );
            if (i + 1 < impl->dismissed_count)
                memmove( &impl->dismissed_handlers[i], &impl->dismissed_handlers[i + 1],
                         (impl->dismissed_count - i - 1) * sizeof(*impl->dismissed_handlers) );
            impl->dismissed_count--;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif_add_Activated( IToastNotification *iface,
                                                 __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_IInspectable *handler,
                                                 EventRegistrationToken *token )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    struct activated_handler_entry *ne;

    if (!handler || !token) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    ne = realloc( impl->activated_handlers, (impl->activated_count + 1) * sizeof(*ne) );
    if (!ne)
    {
        LeaveCriticalSection( &impl->cs );
        return E_OUTOFMEMORY;
    }
    impl->activated_handlers = ne;
    token->value = InterlockedIncrement( &g_next_token );
    impl->activated_handlers[impl->activated_count].token = *token;
    impl->activated_handlers[impl->activated_count].handler = handler;
    __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_IInspectable_AddRef( handler );
    impl->activated_count++;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif_remove_Activated( IToastNotification *iface, EventRegistrationToken token )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    UINT32 i;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->activated_count; i++)
    {
        if (impl->activated_handlers[i].token.value == token.value)
        {
            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_IInspectable_Release( impl->activated_handlers[i].handler );
            if (i + 1 < impl->activated_count)
                memmove( &impl->activated_handlers[i], &impl->activated_handlers[i + 1],
                         (impl->activated_count - i - 1) * sizeof(*impl->activated_handlers) );
            impl->activated_count--;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif_add_Failed( IToastNotification *iface,
                                              __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastFailedEventArgs *handler,
                                              EventRegistrationToken *token )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    struct failed_handler_entry *ne;

    if (!handler || !token) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    ne = realloc( impl->failed_handlers, (impl->failed_count + 1) * sizeof(*ne) );
    if (!ne)
    {
        LeaveCriticalSection( &impl->cs );
        return E_OUTOFMEMORY;
    }
    impl->failed_handlers = ne;
    token->value = InterlockedIncrement( &g_next_token );
    impl->failed_handlers[impl->failed_count].token = *token;
    impl->failed_handlers[impl->failed_count].handler = handler;
    __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastFailedEventArgs_AddRef( handler );
    impl->failed_count++;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif_remove_Failed( IToastNotification *iface, EventRegistrationToken token )
{
    struct toast_notification *impl = impl_from_IToastNotification( iface );
    UINT32 i;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->failed_count; i++)
    {
        if (impl->failed_handlers[i].token.value == token.value)
        {
            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastFailedEventArgs_Release( impl->failed_handlers[i].handler );
            if (i + 1 < impl->failed_count)
                memmove( &impl->failed_handlers[i], &impl->failed_handlers[i + 1],
                         (impl->failed_count - i - 1) * sizeof(*impl->failed_handlers) );
            impl->failed_count--;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IToastNotificationVtbl toast_notif_vtbl =
{
    toast_notif_QueryInterface,
    toast_notif_AddRef,
    toast_notif_Release,
    toast_notif_GetIids,
    toast_notif_GetRuntimeClassName,
    toast_notif_GetTrustLevel,
    toast_notif_get_Content,
    toast_notif_put_ExpirationTime,
    toast_notif_get_ExpirationTime,
    toast_notif_add_Dismissed,
    toast_notif_remove_Dismissed,
    toast_notif_add_Activated,
    toast_notif_remove_Activated,
    toast_notif_add_Failed,
    toast_notif_remove_Failed,
};

DEFINE_IINSPECTABLE( toast_notif2, IToastNotification2, struct toast_notification, IToastNotification_iface );

static HRESULT WINAPI toast_notif2_put_Tag( IToastNotification2 *iface, HSTRING value )
{
    struct toast_notification *impl = impl_from_IToastNotification2( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI toast_notif2_get_Tag( IToastNotification2 *iface, HSTRING *value )
{
    struct toast_notification *impl = impl_from_IToastNotification2( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI toast_notif2_put_Group( IToastNotification2 *iface, HSTRING value )
{
    struct toast_notification *impl = impl_from_IToastNotification2( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->group, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI toast_notif2_get_Group( IToastNotification2 *iface, HSTRING *value )
{
    struct toast_notification *impl = impl_from_IToastNotification2( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->group, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI toast_notif2_put_SuppressPopup( IToastNotification2 *iface, boolean value )
{
    struct toast_notification *impl = impl_from_IToastNotification2( iface );
    impl->suppress_popup = value;
    return S_OK;
}

static HRESULT WINAPI toast_notif2_get_SuppressPopup( IToastNotification2 *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IToastNotification2( iface )->suppress_popup;
    return S_OK;
}

static const IToastNotification2Vtbl toast_notif2_vtbl =
{
    toast_notif2_QueryInterface,
    toast_notif2_AddRef,
    toast_notif2_Release,
    toast_notif2_GetIids,
    toast_notif2_GetRuntimeClassName,
    toast_notif2_GetTrustLevel,
    toast_notif2_put_Tag,
    toast_notif2_get_Tag,
    toast_notif2_put_Group,
    toast_notif2_get_Group,
    toast_notif2_put_SuppressPopup,
    toast_notif2_get_SuppressPopup,
};

DEFINE_IINSPECTABLE( toast_notif3, IToastNotification3, struct toast_notification, IToastNotification_iface );

static HRESULT WINAPI toast_notif3_get_NotificationMirroring( IToastNotification3 *iface, NotificationMirroring *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IToastNotification3( iface )->mirroring;
    return S_OK;
}

static HRESULT WINAPI toast_notif3_put_NotificationMirroring( IToastNotification3 *iface, NotificationMirroring value )
{
    impl_from_IToastNotification3( iface )->mirroring = value;
    return S_OK;
}

static HRESULT WINAPI toast_notif3_get_RemoteId( IToastNotification3 *iface, HSTRING *value )
{
    struct toast_notification *impl = impl_from_IToastNotification3( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->remote_id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI toast_notif3_put_RemoteId( IToastNotification3 *iface, HSTRING value )
{
    struct toast_notification *impl = impl_from_IToastNotification3( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->remote_id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IToastNotification3Vtbl toast_notif3_vtbl =
{
    toast_notif3_QueryInterface,
    toast_notif3_AddRef,
    toast_notif3_Release,
    toast_notif3_GetIids,
    toast_notif3_GetRuntimeClassName,
    toast_notif3_GetTrustLevel,
    toast_notif3_get_NotificationMirroring,
    toast_notif3_put_NotificationMirroring,
    toast_notif3_get_RemoteId,
    toast_notif3_put_RemoteId,
};

DEFINE_IINSPECTABLE( toast_notif4, IToastNotification4, struct toast_notification, IToastNotification_iface );

static HRESULT WINAPI toast_notif4_get_Data( IToastNotification4 *iface, INotificationData **value )
{
    struct toast_notification *impl = impl_from_IToastNotification4( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->data;
    if (*value) INotificationData_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif4_put_Data( IToastNotification4 *iface, INotificationData *value )
{
    struct toast_notification *impl = impl_from_IToastNotification4( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->data) INotificationData_Release( impl->data );
    impl->data = value;
    if (value) INotificationData_AddRef( value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notif4_get_Priority( IToastNotification4 *iface, ToastNotificationPriority *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IToastNotification4( iface )->priority;
    return S_OK;
}

static HRESULT WINAPI toast_notif4_put_Priority( IToastNotification4 *iface, ToastNotificationPriority value )
{
    impl_from_IToastNotification4( iface )->priority = value;
    return S_OK;
}

static const IToastNotification4Vtbl toast_notif4_vtbl =
{
    toast_notif4_QueryInterface,
    toast_notif4_AddRef,
    toast_notif4_Release,
    toast_notif4_GetIids,
    toast_notif4_GetRuntimeClassName,
    toast_notif4_GetTrustLevel,
    toast_notif4_get_Data,
    toast_notif4_put_Data,
    toast_notif4_get_Priority,
    toast_notif4_put_Priority,
};

DEFINE_IINSPECTABLE( toast_notif6, IToastNotification6, struct toast_notification, IToastNotification_iface );

static HRESULT WINAPI toast_notif6_get_ExpiresOnReboot( IToastNotification6 *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IToastNotification6( iface )->expires_on_reboot;
    return S_OK;
}

static HRESULT WINAPI toast_notif6_put_ExpiresOnReboot( IToastNotification6 *iface, boolean value )
{
    impl_from_IToastNotification6( iface )->expires_on_reboot = value;
    return S_OK;
}

static const IToastNotification6Vtbl toast_notif6_vtbl =
{
    toast_notif6_QueryInterface,
    toast_notif6_AddRef,
    toast_notif6_Release,
    toast_notif6_GetIids,
    toast_notif6_GetRuntimeClassName,
    toast_notif6_GetTrustLevel,
    toast_notif6_get_ExpiresOnReboot,
    toast_notif6_put_ExpiresOnReboot,
};

static void toast_fire_dismissed( IToastNotification *toast, ToastDismissalReason reason )
{
    struct toast_notification *impl;
    IToastDismissedEventArgs *args = NULL;
    __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs **list = NULL;
    UINT32 i, count = 0;

    if (!toast || toast->lpVtbl != &toast_notif_vtbl) return;
    impl = impl_from_IToastNotification( toast );

    EnterCriticalSection( &impl->cs );
    count = impl->dismissed_count;
    if (count > 0)
    {
        list = calloc( count, sizeof(*list) );
        if (list)
        {
            for (i = 0; i < count; i++)
            {
                list[i] = impl->dismissed_handlers[i].handler;
                __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs_AddRef( list[i] );
            }
        }
        else count = 0;
    }
    LeaveCriticalSection( &impl->cs );

    if (count > 0 && SUCCEEDED(create_toast_dismissed_args( reason, &args )))
    {
        for (i = 0; i < count; i++)
            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs_Invoke( list[i], toast, args );
        IToastDismissedEventArgs_Release( args );
    }
    for (i = 0; i < count; i++)
        __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotification_Windows__CUI__CNotifications__CToastDismissedEventArgs_Release( list[i] );
    free( list );
}

static HRESULT create_toast_notification( IXmlDocument *content, IToastNotification **out )
{
    struct toast_notification *impl;

    if (!content) return E_INVALIDARG;
    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IToastNotification_iface.lpVtbl = &toast_notif_vtbl;
    impl->IToastNotification2_iface.lpVtbl = &toast_notif2_vtbl;
    impl->IToastNotification3_iface.lpVtbl = &toast_notif3_vtbl;
    impl->IToastNotification4_iface.lpVtbl = &toast_notif4_vtbl;
    impl->IToastNotification6_iface.lpVtbl = &toast_notif6_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    impl->content = content;
    IXmlDocument_AddRef( content );
    impl->mirroring = g_mirroring;
    impl->priority = ToastNotificationPriority_Default;

    *out = &impl->IToastNotification_iface;
    return S_OK;
}

/*
 * ToastNotification Factory + Statics
 */
struct toast_factory
{
    IActivationFactory IActivationFactory_iface;
    IToastNotificationFactory IToastNotificationFactory_iface;
    ILocalToastNotificationStatics ILocalToastNotificationStatics_iface;
    LONG ref;
};

static inline struct toast_factory *impl_toast_factory_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct toast_factory, IActivationFactory_iface );
}

static HRESULT WINAPI toast_act_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct toast_factory *impl = impl_toast_factory_from_IActivationFactory( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationFactory ))
    {
        *out = &impl->IToastNotificationFactory_iface;
        IToastNotificationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &local_IID_IToastNotificationStatics ))
    {
        *out = &impl->ILocalToastNotificationStatics_iface;
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI toast_act_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_toast_factory_from_IActivationFactory( iface )->ref );
}

static ULONG WINAPI toast_act_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_toast_factory_from_IActivationFactory( iface )->ref );
}

static HRESULT WINAPI toast_act_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IToastNotificationFactory, local_IID_IToastNotificationStatics };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI toast_act_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ToastNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI toast_act_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI toast_act_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl toast_act_factory_vtbl =
{
    toast_act_factory_QueryInterface,
    toast_act_factory_AddRef,
    toast_act_factory_Release,
    toast_act_factory_GetIids,
    toast_act_factory_GetRuntimeClassName,
    toast_act_factory_GetTrustLevel,
    toast_act_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( toast_factory, IToastNotificationFactory, struct toast_factory, IActivationFactory_iface );

static HRESULT WINAPI toast_factory_CreateToastNotification( IToastNotificationFactory *iface,
                                                             IXmlDocument *content, IToastNotification **out )
{
    TRACE( "(%p, %p, %p)\n", iface, content, out );
    return create_toast_notification( content, out );
}

static const IToastNotificationFactoryVtbl toast_factory_vtbl =
{
    toast_factory_QueryInterface,
    toast_factory_AddRef,
    toast_factory_Release,
    toast_factory_GetIids,
    toast_factory_GetRuntimeClassName,
    toast_factory_GetTrustLevel,
    toast_factory_CreateToastNotification,
};

DEFINE_IINSPECTABLE( toast_statics, ILocalToastNotificationStatics, struct toast_factory, IActivationFactory_iface );

static HRESULT WINAPI toast_statics_get_IsExpandableContentSupported( ILocalToastNotificationStatics *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static const ILocalToastNotificationStaticsVtbl toast_statics_vtbl =
{
    toast_statics_QueryInterface,
    toast_statics_AddRef,
    toast_statics_Release,
    toast_statics_GetIids,
    toast_statics_GetRuntimeClassName,
    toast_statics_GetTrustLevel,
    toast_statics_get_IsExpandableContentSupported,
};

static struct toast_factory toast_factory_inst =
{
    { &toast_act_factory_vtbl },
    { &toast_factory_vtbl },
    { &toast_statics_vtbl },
    1
};

IActivationFactory *toast_notification_factory = &toast_factory_inst.IActivationFactory_iface;

/*
 * ScheduledToastNotification (IScheduledToastNotification, 2, 3, 4)
 */
struct scheduled_toast
{
    IScheduledToastNotification IScheduledToastNotification_iface;
    IScheduledToastNotification2 IScheduledToastNotification2_iface;
    IScheduledToastNotification3 IScheduledToastNotification3_iface;
    IScheduledToastNotification4 IScheduledToastNotification4_iface;
    LONG ref;
    CRITICAL_SECTION cs;

    IXmlDocument *content;
    DateTime delivery_time;
    __FIReference_1_TimeSpan *snooze_interval;
    UINT32 max_snooze_count;
    HSTRING id;
    HSTRING tag;
    HSTRING group;
    boolean suppress_popup;
    NotificationMirroring mirroring;
    HSTRING remote_id;
    __FIReference_1_DateTime *expiration;
};

static inline struct scheduled_toast *impl_from_IScheduledToastNotification( IScheduledToastNotification *iface )
{
    return CONTAINING_RECORD( iface, struct scheduled_toast, IScheduledToastNotification_iface );
}

static HRESULT WINAPI sched_toast_QueryInterface( IScheduledToastNotification *iface, REFIID iid, void **out )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IScheduledToastNotification ))
    {
        *out = &impl->IScheduledToastNotification_iface;
        IScheduledToastNotification_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IScheduledToastNotification2 ))
    {
        *out = &impl->IScheduledToastNotification2_iface;
        IScheduledToastNotification2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IScheduledToastNotification3 ))
    {
        *out = &impl->IScheduledToastNotification3_iface;
        IScheduledToastNotification3_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IScheduledToastNotification4 ))
    {
        *out = &impl->IScheduledToastNotification4_iface;
        IScheduledToastNotification4_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sched_toast_AddRef( IScheduledToastNotification *iface )
{
    return InterlockedIncrement( &impl_from_IScheduledToastNotification( iface )->ref );
}

static ULONG WINAPI sched_toast_Release( IScheduledToastNotification *iface )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->content) IXmlDocument_Release( impl->content );
        if (impl->snooze_interval) __FIReference_1_TimeSpan_Release( impl->snooze_interval );
        if (impl->id) WindowsDeleteString( impl->id );
        if (impl->tag) WindowsDeleteString( impl->tag );
        if (impl->group) WindowsDeleteString( impl->group );
        if (impl->remote_id) WindowsDeleteString( impl->remote_id );
        if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sched_toast_GetIids( IScheduledToastNotification *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IScheduledToastNotification,
        IID_IScheduledToastNotification2,
        IID_IScheduledToastNotification3,
        IID_IScheduledToastNotification4,
    };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI sched_toast_GetRuntimeClassName( IScheduledToastNotification *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ScheduledToastNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI sched_toast_GetTrustLevel( IScheduledToastNotification *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI sched_toast_get_Content( IScheduledToastNotification *iface, IXmlDocument **value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification( iface );
    if (!value) return E_POINTER;
    *value = impl->content;
    if (*value) IXmlDocument_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI sched_toast_get_DeliveryTime( IScheduledToastNotification *iface, DateTime *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IScheduledToastNotification( iface )->delivery_time;
    return S_OK;
}

static HRESULT WINAPI sched_toast_get_SnoozeInterval( IScheduledToastNotification *iface,
                                                      __FIReference_1_TimeSpan **value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification( iface );
    if (!value) return E_POINTER;
    *value = impl->snooze_interval;
    if (*value) __FIReference_1_TimeSpan_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI sched_toast_get_MaximumSnoozeCount( IScheduledToastNotification *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IScheduledToastNotification( iface )->max_snooze_count;
    return S_OK;
}

static HRESULT WINAPI sched_toast_put_Id( IScheduledToastNotification *iface, HSTRING value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_toast_get_Id( IScheduledToastNotification *iface, HSTRING *value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IScheduledToastNotificationVtbl sched_toast_vtbl =
{
    sched_toast_QueryInterface,
    sched_toast_AddRef,
    sched_toast_Release,
    sched_toast_GetIids,
    sched_toast_GetRuntimeClassName,
    sched_toast_GetTrustLevel,
    sched_toast_get_Content,
    sched_toast_get_DeliveryTime,
    sched_toast_get_SnoozeInterval,
    sched_toast_get_MaximumSnoozeCount,
    sched_toast_put_Id,
    sched_toast_get_Id,
};

DEFINE_IINSPECTABLE( sched_toast2, IScheduledToastNotification2, struct scheduled_toast, IScheduledToastNotification_iface );

static HRESULT WINAPI sched_toast2_put_Tag( IScheduledToastNotification2 *iface, HSTRING value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification2( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_toast2_get_Tag( IScheduledToastNotification2 *iface, HSTRING *value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification2( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_toast2_put_Group( IScheduledToastNotification2 *iface, HSTRING value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification2( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->group, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_toast2_get_Group( IScheduledToastNotification2 *iface, HSTRING *value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification2( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->group, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_toast2_put_SuppressPopup( IScheduledToastNotification2 *iface, boolean value )
{
    impl_from_IScheduledToastNotification2( iface )->suppress_popup = value;
    return S_OK;
}

static HRESULT WINAPI sched_toast2_get_SuppressPopup( IScheduledToastNotification2 *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IScheduledToastNotification2( iface )->suppress_popup;
    return S_OK;
}

static const IScheduledToastNotification2Vtbl sched_toast2_vtbl =
{
    sched_toast2_QueryInterface,
    sched_toast2_AddRef,
    sched_toast2_Release,
    sched_toast2_GetIids,
    sched_toast2_GetRuntimeClassName,
    sched_toast2_GetTrustLevel,
    sched_toast2_put_Tag,
    sched_toast2_get_Tag,
    sched_toast2_put_Group,
    sched_toast2_get_Group,
    sched_toast2_put_SuppressPopup,
    sched_toast2_get_SuppressPopup,
};

DEFINE_IINSPECTABLE( sched_toast3, IScheduledToastNotification3, struct scheduled_toast, IScheduledToastNotification_iface );

static HRESULT WINAPI sched_toast3_get_NotificationMirroring( IScheduledToastNotification3 *iface, NotificationMirroring *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IScheduledToastNotification3( iface )->mirroring;
    return S_OK;
}

static HRESULT WINAPI sched_toast3_put_NotificationMirroring( IScheduledToastNotification3 *iface, NotificationMirroring value )
{
    impl_from_IScheduledToastNotification3( iface )->mirroring = value;
    return S_OK;
}

static HRESULT WINAPI sched_toast3_get_RemoteId( IScheduledToastNotification3 *iface, HSTRING *value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification3( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->remote_id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_toast3_put_RemoteId( IScheduledToastNotification3 *iface, HSTRING value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification3( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->remote_id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IScheduledToastNotification3Vtbl sched_toast3_vtbl =
{
    sched_toast3_QueryInterface,
    sched_toast3_AddRef,
    sched_toast3_Release,
    sched_toast3_GetIids,
    sched_toast3_GetRuntimeClassName,
    sched_toast3_GetTrustLevel,
    sched_toast3_get_NotificationMirroring,
    sched_toast3_put_NotificationMirroring,
    sched_toast3_get_RemoteId,
    sched_toast3_put_RemoteId,
};

DEFINE_IINSPECTABLE( sched_toast4, IScheduledToastNotification4, struct scheduled_toast, IScheduledToastNotification_iface );

static HRESULT WINAPI sched_toast4_get_ExpirationTime( IScheduledToastNotification4 *iface,
                                                      __FIReference_1_DateTime **value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification4( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->expiration;
    if (*value) __FIReference_1_DateTime_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI sched_toast4_put_ExpirationTime( IScheduledToastNotification4 *iface,
                                                      __FIReference_1_DateTime *value )
{
    struct scheduled_toast *impl = impl_from_IScheduledToastNotification4( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
    impl->expiration = value;
    if (value) __FIReference_1_DateTime_AddRef( value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IScheduledToastNotification4Vtbl sched_toast4_vtbl =
{
    sched_toast4_QueryInterface,
    sched_toast4_AddRef,
    sched_toast4_Release,
    sched_toast4_GetIids,
    sched_toast4_GetRuntimeClassName,
    sched_toast4_GetTrustLevel,
    sched_toast4_get_ExpirationTime,
    sched_toast4_put_ExpirationTime,
};

static HRESULT create_scheduled_toast( IXmlDocument *content, DateTime delivery_time,
                                       BOOL has_snooze, TimeSpan snooze_interval, UINT32 max_snooze,
                                       IScheduledToastNotification **out )
{
    struct scheduled_toast *impl;
    HRESULT hr;

    if (!content) return E_INVALIDARG;
    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IScheduledToastNotification_iface.lpVtbl = &sched_toast_vtbl;
    impl->IScheduledToastNotification2_iface.lpVtbl = &sched_toast2_vtbl;
    impl->IScheduledToastNotification3_iface.lpVtbl = &sched_toast3_vtbl;
    impl->IScheduledToastNotification4_iface.lpVtbl = &sched_toast4_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    impl->content = content;
    IXmlDocument_AddRef( content );
    impl->delivery_time = delivery_time;
    impl->max_snooze_count = has_snooze ? max_snooze : 0;
    impl->mirroring = g_mirroring;
    if (has_snooze)
    {
        hr = wpnapps_create_timespan_ref( snooze_interval, &impl->snooze_interval );
        if (FAILED(hr))
        {
            IScheduledToastNotification_Release( &impl->IScheduledToastNotification_iface );
            return hr;
        }
    }

    *out = &impl->IScheduledToastNotification_iface;
    return S_OK;
}

struct sched_toast_factory
{
    IActivationFactory IActivationFactory_iface;
    IScheduledToastNotificationFactory IScheduledToastNotificationFactory_iface;
    LONG ref;
};

static inline struct sched_toast_factory *impl_stf_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sched_toast_factory, IActivationFactory_iface );
}

static HRESULT WINAPI stf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sched_toast_factory *impl = impl_stf_from_IActivationFactory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IScheduledToastNotificationFactory ))
    {
        *out = &impl->IScheduledToastNotificationFactory_iface;
        IScheduledToastNotificationFactory_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI stf_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_stf_from_IActivationFactory( iface )->ref );
}

static ULONG WINAPI stf_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_stf_from_IActivationFactory( iface )->ref );
}

static HRESULT WINAPI stf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IScheduledToastNotificationFactory };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI stf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ScheduledToastNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI stf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI stf_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl stf_act_vtbl =
{
    stf_QueryInterface,
    stf_AddRef,
    stf_Release,
    stf_GetIids,
    stf_GetRuntimeClassName,
    stf_GetTrustLevel,
    stf_ActivateInstance,
};

DEFINE_IINSPECTABLE( stf_factory, IScheduledToastNotificationFactory, struct sched_toast_factory, IActivationFactory_iface );

static HRESULT WINAPI stf_Create( IScheduledToastNotificationFactory *iface, IXmlDocument *content,
                                  DateTime delivery_time, IScheduledToastNotification **out )
{
    TimeSpan zero = { 0 };
    return create_scheduled_toast( content, delivery_time, FALSE, zero, 0, out );
}

static HRESULT WINAPI stf_CreateRecurring( IScheduledToastNotificationFactory *iface, IXmlDocument *content,
                                           DateTime delivery_time, TimeSpan snooze_interval, UINT32 max_snooze,
                                           IScheduledToastNotification **out )
{
    return create_scheduled_toast( content, delivery_time, TRUE, snooze_interval, max_snooze, out );
}

static const IScheduledToastNotificationFactoryVtbl stf_factory_vtbl =
{
    stf_factory_QueryInterface,
    stf_factory_AddRef,
    stf_factory_Release,
    stf_factory_GetIids,
    stf_factory_GetRuntimeClassName,
    stf_factory_GetTrustLevel,
    stf_Create,
    stf_CreateRecurring,
};

static struct sched_toast_factory sched_toast_factory_inst =
{
    { &stf_act_vtbl },
    { &stf_factory_vtbl },
    1
};

IActivationFactory *scheduled_toast_factory = &sched_toast_factory_inst.IActivationFactory_iface;

/*
 * ToastNotifier (IToastNotifier, IToastNotifier2, IToastNotifier3)
 */
struct toast_notifier
{
    IToastNotifier IToastNotifier_iface;
    IToastNotifier2 IToastNotifier2_iface;
    IToastNotifier3 IToastNotifier3_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    HSTRING app_id;

    IScheduledToastNotification **scheduled;
    UINT32 scheduled_count;
    UINT32 scheduled_cap;
};

static inline struct toast_notifier *impl_from_IToastNotifier( IToastNotifier *iface )
{
    return CONTAINING_RECORD( iface, struct toast_notifier, IToastNotifier_iface );
}

static HRESULT WINAPI toast_notifier_QueryInterface( IToastNotifier *iface, REFIID iid, void **out )
{
    struct toast_notifier *impl = impl_from_IToastNotifier( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IToastNotifier ))
    {
        *out = &impl->IToastNotifier_iface;
        IToastNotifier_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotifier2 ))
    {
        *out = &impl->IToastNotifier2_iface;
        IToastNotifier2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotifier3 ))
    {
        *out = &impl->IToastNotifier3_iface;
        IToastNotifier3_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI toast_notifier_AddRef( IToastNotifier *iface )
{
    return InterlockedIncrement( &impl_from_IToastNotifier( iface )->ref );
}

static ULONG WINAPI toast_notifier_Release( IToastNotifier *iface )
{
    struct toast_notifier *impl = impl_from_IToastNotifier( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        if (impl->app_id) WindowsDeleteString( impl->app_id );
        for (i = 0; i < impl->scheduled_count; i++)
            IScheduledToastNotification_Release( impl->scheduled[i] );
        free( impl->scheduled );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI toast_notifier_GetIids( IToastNotifier *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IToastNotifier, IID_IToastNotifier2, IID_IToastNotifier3 };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI toast_notifier_GetRuntimeClassName( IToastNotifier *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ToastNotifier";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI toast_notifier_GetTrustLevel( IToastNotifier *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI toast_notifier_Show( IToastNotifier *iface, IToastNotification *notification )
{
    struct toast_notifier *impl = impl_from_IToastNotifier( iface );
    HSTRING new_tag = NULL, new_group = NULL;
    UINT32 i;

    TRACE( "(%p, %p)\n", iface, notification );
    if (!notification) return E_INVALIDARG;

    toast_get_tag_group( notification, &new_tag, &new_group );

    EnterCriticalSection( &g_history_cs );
    /* Replace existing entry with same (app_id, tag, group) if tag is non-empty */
    if (!WindowsIsStringEmpty( new_tag ))
    {
        for (i = 0; i < g_history_count; i++)
        {
            HSTRING etag = NULL, egroup = NULL;
            toast_get_tag_group( g_history[i].toast, &etag, &egroup );
            if (hstring_equals( g_history[i].app_id, impl->app_id ) &&
                hstring_equals( etag, new_tag ) && hstring_equals( egroup, new_group ))
            {
                IToastNotification_Release( g_history[i].toast );
                g_history[i].toast = notification;
                IToastNotification_AddRef( notification );
                if (etag) WindowsDeleteString( etag );
                if (egroup) WindowsDeleteString( egroup );
                LeaveCriticalSection( &g_history_cs );
                if (new_tag) WindowsDeleteString( new_tag );
                if (new_group) WindowsDeleteString( new_group );
                return S_OK;
            }
            if (etag) WindowsDeleteString( etag );
            if (egroup) WindowsDeleteString( egroup );
        }
    }

    if (g_history_count == g_history_cap)
    {
        UINT32 nc = g_history_cap ? g_history_cap * 2 : 8;
        struct toast_history_entry *ne = realloc( g_history, nc * sizeof(*ne) );
        if (!ne)
        {
            LeaveCriticalSection( &g_history_cs );
            if (new_tag) WindowsDeleteString( new_tag );
            if (new_group) WindowsDeleteString( new_group );
            return E_OUTOFMEMORY;
        }
        g_history = ne;
        g_history_cap = nc;
    }

    g_history[g_history_count].app_id = NULL;
    if (impl->app_id) WindowsDuplicateString( impl->app_id, &g_history[g_history_count].app_id );
    g_history[g_history_count].toast = notification;
    IToastNotification_AddRef( notification );
    g_history_count++;
    LeaveCriticalSection( &g_history_cs );

    if (new_tag) WindowsDeleteString( new_tag );
    if (new_group) WindowsDeleteString( new_group );
    return S_OK;
}

static HRESULT WINAPI toast_notifier_Hide( IToastNotifier *iface, IToastNotification *notification )
{
    UINT32 i;
    BOOL removed = FALSE;

    TRACE( "(%p, %p)\n", iface, notification );
    if (!notification) return E_INVALIDARG;

    EnterCriticalSection( &g_history_cs );
    for (i = 0; i < g_history_count; i++)
    {
        if (g_history[i].toast == notification)
        {
            if (g_history[i].app_id) WindowsDeleteString( g_history[i].app_id );
            IToastNotification_Release( g_history[i].toast );
            if (i + 1 < g_history_count)
                memmove( &g_history[i], &g_history[i + 1], (g_history_count - i - 1) * sizeof(*g_history) );
            g_history_count--;
            removed = TRUE;
            break;
        }
    }
    LeaveCriticalSection( &g_history_cs );

    if (removed)
        toast_fire_dismissed( notification, ToastDismissalReason_ApplicationHidden );

    return S_OK;
}

static HRESULT WINAPI toast_notifier_get_Setting( IToastNotifier *iface, NotificationSetting *setting )
{
    if (!setting) return E_POINTER;
    *setting = NotificationSetting_Enabled;
    return S_OK;
}

static HRESULT WINAPI toast_notifier_AddToSchedule( IToastNotifier *iface, IScheduledToastNotification *scheduled )
{
    struct toast_notifier *impl = impl_from_IToastNotifier( iface );
    if (!scheduled) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    if (impl->scheduled_count == impl->scheduled_cap)
    {
        UINT32 nc = impl->scheduled_cap ? impl->scheduled_cap * 2 : 8;
        IScheduledToastNotification **ne = realloc( impl->scheduled, nc * sizeof(*ne) );
        if (!ne)
        {
            LeaveCriticalSection( &impl->cs );
            return E_OUTOFMEMORY;
        }
        impl->scheduled = ne;
        impl->scheduled_cap = nc;
    }
    impl->scheduled[impl->scheduled_count++] = scheduled;
    IScheduledToastNotification_AddRef( scheduled );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notifier_RemoveFromSchedule( IToastNotifier *iface, IScheduledToastNotification *scheduled )
{
    struct toast_notifier *impl = impl_from_IToastNotifier( iface );
    UINT32 i;
    if (!scheduled) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->scheduled_count; i++)
    {
        if (impl->scheduled[i] == scheduled)
        {
            IScheduledToastNotification_Release( impl->scheduled[i] );
            if (i + 1 < impl->scheduled_count)
                memmove( &impl->scheduled[i], &impl->scheduled[i + 1],
                         (impl->scheduled_count - i - 1) * sizeof(*impl->scheduled) );
            impl->scheduled_count--;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI toast_notifier_GetScheduledToastNotifications( IToastNotifier *iface,
                                                                     __FIVectorView_1_Windows__CUI__CNotifications__CScheduledToastNotification **notifications )
{
    struct toast_notifier *impl = impl_from_IToastNotifier( iface );
    HRESULT hr;

    if (!notifications) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_create_vector_view_iface(
        &IID___FIVectorView_1_Windows__CUI__CNotifications__CScheduledToastNotification,
        &IID___FIIterable_1_Windows__CUI__CNotifications__CScheduledToastNotification,
        &IID___FIIterator_1_Windows__CUI__CNotifications__CScheduledToastNotification,
        L"Windows.Foundation.Collections.IVectorView`1<Windows.UI.Notifications.ScheduledToastNotification>",
        (IUnknown *const *)impl->scheduled, impl->scheduled_count, (void **)notifications );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IToastNotifierVtbl toast_notifier_vtbl =
{
    toast_notifier_QueryInterface,
    toast_notifier_AddRef,
    toast_notifier_Release,
    toast_notifier_GetIids,
    toast_notifier_GetRuntimeClassName,
    toast_notifier_GetTrustLevel,
    toast_notifier_Show,
    toast_notifier_Hide,
    toast_notifier_get_Setting,
    toast_notifier_AddToSchedule,
    toast_notifier_RemoveFromSchedule,
    toast_notifier_GetScheduledToastNotifications,
};

DEFINE_IINSPECTABLE( toast_notifier2, IToastNotifier2, struct toast_notifier, IToastNotifier_iface );

static HRESULT WINAPI toast_notifier2_UpdateWithTagAndGroup( IToastNotifier2 *iface, INotificationData *data,
                                                             HSTRING tag, HSTRING group,
                                                             NotificationUpdateResult *result )
{
    struct toast_notifier *impl = impl_from_IToastNotifier2( iface );
    UINT32 i, new_seq = 0;

    if (!data || !result) return E_INVALIDARG;
    *result = NotificationUpdateResult_NotificationNotFound;
    INotificationData_get_SequenceNumber( data, &new_seq );

    EnterCriticalSection( &g_history_cs );
    for (i = 0; i < g_history_count; i++)
    {
        HSTRING etag = NULL, egroup = NULL;
        toast_get_tag_group( g_history[i].toast, &etag, &egroup );
        if (hstring_equals( g_history[i].app_id, impl->app_id ) &&
            hstring_equals( etag, tag ) &&
            (WindowsIsStringEmpty( group ) || hstring_equals( egroup, group )))
        {
            IToastNotification4 *t4 = NULL;
            if (SUCCEEDED(IToastNotification_QueryInterface( g_history[i].toast, &IID_IToastNotification4, (void **)&t4 )))
            {
                INotificationData *old_data = NULL;
                UINT32 old_seq = 0;
                IToastNotification4_get_Data( t4, &old_data );
                if (old_data)
                {
                    INotificationData_get_SequenceNumber( old_data, &old_seq );
                    INotificationData_Release( old_data );
                }
                if (new_seq == 0 || new_seq > old_seq)
                {
                    IToastNotification4_put_Data( t4, data );
                    *result = NotificationUpdateResult_Succeeded;
                }
                else
                {
                    *result = NotificationUpdateResult_Failed;
                }
                IToastNotification4_Release( t4 );
            }
            if (etag) WindowsDeleteString( etag );
            if (egroup) WindowsDeleteString( egroup );
            break;
        }
        if (etag) WindowsDeleteString( etag );
        if (egroup) WindowsDeleteString( egroup );
    }
    LeaveCriticalSection( &g_history_cs );
    return S_OK;
}

static HRESULT WINAPI toast_notifier2_UpdateWithTag( IToastNotifier2 *iface, INotificationData *data,
                                                     HSTRING tag, NotificationUpdateResult *result )
{
    return toast_notifier2_UpdateWithTagAndGroup( iface, data, tag, NULL, result );
}

static const IToastNotifier2Vtbl toast_notifier2_vtbl =
{
    toast_notifier2_QueryInterface,
    toast_notifier2_AddRef,
    toast_notifier2_Release,
    toast_notifier2_GetIids,
    toast_notifier2_GetRuntimeClassName,
    toast_notifier2_GetTrustLevel,
    toast_notifier2_UpdateWithTagAndGroup,
    toast_notifier2_UpdateWithTag,
};

DEFINE_IINSPECTABLE( toast_notifier3, IToastNotifier3, struct toast_notifier, IToastNotifier_iface );

static HRESULT WINAPI toast_notifier3_add_Showing( IToastNotifier3 *iface,
                                                   __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotifier_Windows__CUI__CNotifications__CScheduledToastNotificationShowingEventArgs *handler,
                                                   EventRegistrationToken *token )
{
    if (!handler || !token) return E_INVALIDARG;
    token->value = InterlockedIncrement( &g_next_token );
    return S_OK;
}

static HRESULT WINAPI toast_notifier3_remove_Showing( IToastNotifier3 *iface, EventRegistrationToken token )
{
    return S_OK;
}

static const IToastNotifier3Vtbl toast_notifier3_vtbl =
{
    toast_notifier3_QueryInterface,
    toast_notifier3_AddRef,
    toast_notifier3_Release,
    toast_notifier3_GetIids,
    toast_notifier3_GetRuntimeClassName,
    toast_notifier3_GetTrustLevel,
    toast_notifier3_add_Showing,
    toast_notifier3_remove_Showing,
};

static HRESULT create_toast_notifier( HSTRING app_id, IToastNotifier **out )
{
    struct toast_notifier *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IToastNotifier_iface.lpVtbl = &toast_notifier_vtbl;
    impl->IToastNotifier2_iface.lpVtbl = &toast_notifier2_vtbl;
    impl->IToastNotifier3_iface.lpVtbl = &toast_notifier3_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    if (app_id) WindowsDuplicateString( app_id, &impl->app_id );

    *out = &impl->IToastNotifier_iface;
    return S_OK;
}

/*
 * ToastNotificationHistory (IToastNotificationHistory, IToastNotificationHistory2)
 */
struct toast_notification_history
{
    IToastNotificationHistory IToastNotificationHistory_iface;
    IToastNotificationHistory2 IToastNotificationHistory2_iface;
    LONG ref;
};

static inline struct toast_notification_history *impl_from_IToastNotificationHistory( IToastNotificationHistory *iface )
{
    return CONTAINING_RECORD( iface, struct toast_notification_history, IToastNotificationHistory_iface );
}

static HRESULT WINAPI toast_history_QueryInterface( IToastNotificationHistory *iface, REFIID iid, void **out )
{
    struct toast_notification_history *impl = impl_from_IToastNotificationHistory( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IToastNotificationHistory ))
    {
        *out = &impl->IToastNotificationHistory_iface;
        IToastNotificationHistory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationHistory2 ))
    {
        *out = &impl->IToastNotificationHistory2_iface;
        IToastNotificationHistory2_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI toast_history_AddRef( IToastNotificationHistory *iface )
{
    return InterlockedIncrement( &impl_from_IToastNotificationHistory( iface )->ref );
}

static ULONG WINAPI toast_history_Release( IToastNotificationHistory *iface )
{
    struct toast_notification_history *impl = impl_from_IToastNotificationHistory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI toast_history_GetIids( IToastNotificationHistory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IToastNotificationHistory, IID_IToastNotificationHistory2 };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI toast_history_GetRuntimeClassName( IToastNotificationHistory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ToastNotificationHistory";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI toast_history_GetTrustLevel( IToastNotificationHistory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static void history_remove_matching( BOOL match_tag, HSTRING tag, BOOL match_group, HSTRING group,
                                     BOOL match_app, HSTRING app_id )
{
    UINT32 i = 0;

    EnterCriticalSection( &g_history_cs );
    while (i < g_history_count)
    {
        BOOL match = TRUE;
        HSTRING etag = NULL, egroup = NULL;

        if (match_app && !hstring_equals( g_history[i].app_id, app_id ))
            match = FALSE;

        if (match && (match_tag || match_group))
        {
            toast_get_tag_group( g_history[i].toast, &etag, &egroup );
            if (match_tag && !hstring_equals( etag, tag )) match = FALSE;
            if (match_group && !hstring_equals( egroup, group )) match = FALSE;
            if (etag) WindowsDeleteString( etag );
            if (egroup) WindowsDeleteString( egroup );
        }

        if (match)
        {
            if (g_history[i].app_id) WindowsDeleteString( g_history[i].app_id );
            IToastNotification_Release( g_history[i].toast );
            if (i + 1 < g_history_count)
                memmove( &g_history[i], &g_history[i + 1], (g_history_count - i - 1) * sizeof(*g_history) );
            g_history_count--;
        }
        else i++;
    }
    LeaveCriticalSection( &g_history_cs );
}

static HRESULT WINAPI toast_history_RemoveGroup( IToastNotificationHistory *iface, HSTRING group )
{
    history_remove_matching( FALSE, NULL, TRUE, group, FALSE, NULL );
    return S_OK;
}

static HRESULT WINAPI toast_history_RemoveGroupWithId( IToastNotificationHistory *iface, HSTRING group, HSTRING id )
{
    history_remove_matching( FALSE, NULL, TRUE, group, TRUE, id );
    return S_OK;
}

static HRESULT WINAPI toast_history_RemoveGroupedTagWithId( IToastNotificationHistory *iface, HSTRING tag, HSTRING group, HSTRING id )
{
    history_remove_matching( TRUE, tag, TRUE, group, TRUE, id );
    return S_OK;
}

static HRESULT WINAPI toast_history_RemoveGroupedTag( IToastNotificationHistory *iface, HSTRING tag, HSTRING group )
{
    history_remove_matching( TRUE, tag, TRUE, group, FALSE, NULL );
    return S_OK;
}

static HRESULT WINAPI toast_history_Remove( IToastNotificationHistory *iface, HSTRING tag )
{
    history_remove_matching( TRUE, tag, FALSE, NULL, FALSE, NULL );
    return S_OK;
}

static HRESULT WINAPI toast_history_Clear( IToastNotificationHistory *iface )
{
    history_remove_matching( FALSE, NULL, FALSE, NULL, FALSE, NULL );
    return S_OK;
}

static HRESULT WINAPI toast_history_ClearWithId( IToastNotificationHistory *iface, HSTRING id )
{
    history_remove_matching( FALSE, NULL, FALSE, NULL, TRUE, id );
    return S_OK;
}

static const IToastNotificationHistoryVtbl toast_history_vtbl =
{
    toast_history_QueryInterface,
    toast_history_AddRef,
    toast_history_Release,
    toast_history_GetIids,
    toast_history_GetRuntimeClassName,
    toast_history_GetTrustLevel,
    toast_history_RemoveGroup,
    toast_history_RemoveGroupWithId,
    toast_history_RemoveGroupedTagWithId,
    toast_history_RemoveGroupedTag,
    toast_history_Remove,
    toast_history_Clear,
    toast_history_ClearWithId,
};

DEFINE_IINSPECTABLE( toast_history2, IToastNotificationHistory2, struct toast_notification_history, IToastNotificationHistory_iface );

static HRESULT history_get_view( BOOL match_app, HSTRING app_id,
                                 __FIVectorView_1_Windows__CUI__CNotifications__CToastNotification **out )
{
    IUnknown **items = NULL;
    UINT32 i, n = 0;
    HRESULT hr;

    if (!out) return E_POINTER;
    EnterCriticalSection( &g_history_cs );
    if (g_history_count > 0)
    {
        items = calloc( g_history_count, sizeof(*items) );
        if (!items)
        {
            LeaveCriticalSection( &g_history_cs );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < g_history_count; i++)
        {
            if (!match_app || hstring_equals( g_history[i].app_id, app_id ))
                items[n++] = (IUnknown *)g_history[i].toast;
        }
    }
    hr = wpnapps_create_vector_view_iface(
        &IID___FIVectorView_1_Windows__CUI__CNotifications__CToastNotification,
        &IID___FIIterable_1_Windows__CUI__CNotifications__CToastNotification,
        &IID___FIIterator_1_Windows__CUI__CNotifications__CToastNotification,
        L"Windows.Foundation.Collections.IVectorView`1<Windows.UI.Notifications.ToastNotification>",
        items, n, (void **)out );
    LeaveCriticalSection( &g_history_cs );
    free( items );
    return hr;
}

static HRESULT WINAPI toast_history2_GetHistory( IToastNotificationHistory2 *iface,
                                                 __FIVectorView_1_Windows__CUI__CNotifications__CToastNotification **out )
{
    return history_get_view( FALSE, NULL, out );
}

static HRESULT WINAPI toast_history2_GetHistoryWithId( IToastNotificationHistory2 *iface, HSTRING app_id,
                                                       __FIVectorView_1_Windows__CUI__CNotifications__CToastNotification **out )
{
    return history_get_view( TRUE, app_id, out );
}

static const IToastNotificationHistory2Vtbl toast_history2_vtbl =
{
    toast_history2_QueryInterface,
    toast_history2_AddRef,
    toast_history2_Release,
    toast_history2_GetIids,
    toast_history2_GetRuntimeClassName,
    toast_history2_GetTrustLevel,
    toast_history2_GetHistory,
    toast_history2_GetHistoryWithId,
};

static HRESULT create_toast_notification_history( IToastNotificationHistory **out )
{
    struct toast_notification_history *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IToastNotificationHistory_iface.lpVtbl = &toast_history_vtbl;
    impl->IToastNotificationHistory2_iface.lpVtbl = &toast_history2_vtbl;
    impl->ref = 1;
    *out = &impl->IToastNotificationHistory_iface;
    return S_OK;
}

/*
 * ToastNotificationManagerForUser (IToastNotificationManagerForUser, 2, 3)
 */
struct toast_manager_for_user
{
    IToastNotificationManagerForUser IToastNotificationManagerForUser_iface;
    IToastNotificationManagerForUser2 IToastNotificationManagerForUser2_iface;
    IToastNotificationManagerForUser3 IToastNotificationManagerForUser3_iface;
    LONG ref;
    IUser *user;
};

static inline struct toast_manager_for_user *impl_from_IToastNotificationManagerForUser( IToastNotificationManagerForUser *iface )
{
    return CONTAINING_RECORD( iface, struct toast_manager_for_user, IToastNotificationManagerForUser_iface );
}

static HRESULT WINAPI tm_user_QueryInterface( IToastNotificationManagerForUser *iface, REFIID iid, void **out )
{
    struct toast_manager_for_user *impl = impl_from_IToastNotificationManagerForUser( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IToastNotificationManagerForUser ))
    {
        *out = &impl->IToastNotificationManagerForUser_iface;
        IToastNotificationManagerForUser_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationManagerForUser2 ))
    {
        *out = &impl->IToastNotificationManagerForUser2_iface;
        IToastNotificationManagerForUser2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationManagerForUser3 ))
    {
        *out = &impl->IToastNotificationManagerForUser3_iface;
        IToastNotificationManagerForUser3_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tm_user_AddRef( IToastNotificationManagerForUser *iface )
{
    return InterlockedIncrement( &impl_from_IToastNotificationManagerForUser( iface )->ref );
}

static ULONG WINAPI tm_user_Release( IToastNotificationManagerForUser *iface )
{
    struct toast_manager_for_user *impl = impl_from_IToastNotificationManagerForUser( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->user) IUser_Release( impl->user );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI tm_user_GetIids( IToastNotificationManagerForUser *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IToastNotificationManagerForUser,
        IID_IToastNotificationManagerForUser2,
        IID_IToastNotificationManagerForUser3,
    };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI tm_user_GetRuntimeClassName( IToastNotificationManagerForUser *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ToastNotificationManagerForUser";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI tm_user_GetTrustLevel( IToastNotificationManagerForUser *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI tm_user_CreateToastNotifier( IToastNotificationManagerForUser *iface, IToastNotifier **out )
{
    return create_toast_notifier( NULL, out );
}

static HRESULT WINAPI tm_user_CreateToastNotifierWithId( IToastNotificationManagerForUser *iface, HSTRING app_id, IToastNotifier **out )
{
    return create_toast_notifier( app_id, out );
}

static HRESULT WINAPI tm_user_get_History( IToastNotificationManagerForUser *iface, IToastNotificationHistory **out )
{
    return create_toast_notification_history( out );
}

static HRESULT WINAPI tm_user_get_User( IToastNotificationManagerForUser *iface, IUser **value )
{
    struct toast_manager_for_user *impl = impl_from_IToastNotificationManagerForUser( iface );
    if (!value) return E_POINTER;
    *value = impl->user;
    if (*value) IUser_AddRef( *value );
    return S_OK;
}

static const IToastNotificationManagerForUserVtbl tm_user_vtbl =
{
    tm_user_QueryInterface,
    tm_user_AddRef,
    tm_user_Release,
    tm_user_GetIids,
    tm_user_GetRuntimeClassName,
    tm_user_GetTrustLevel,
    tm_user_CreateToastNotifier,
    tm_user_CreateToastNotifierWithId,
    tm_user_get_History,
    tm_user_get_User,
};

DEFINE_IINSPECTABLE( tm_user2, IToastNotificationManagerForUser2, struct toast_manager_for_user, IToastNotificationManagerForUser_iface );

static HRESULT WINAPI tm_user2_GetToastNotifierForToastCollectionIdAsync( IToastNotificationManagerForUser2 *iface,
                                                                          HSTRING collection_id,
                                                                          __FIAsyncOperation_1_Windows__CUI__CNotifications__CToastNotifier **out )
{
    IToastNotifier *notifier = NULL;
    HRESULT hr = create_toast_notifier( collection_id, &notifier );
    if (FAILED(hr)) return hr;
    hr = wpnapps_create_async_op_iface( &IID___FIAsyncOperation_1_Windows__CUI__CNotifications__CToastNotifier,
                                        L"Windows.Foundation.IAsyncOperation`1<Windows.UI.Notifications.ToastNotifier>",
                                        (IUnknown *)notifier, S_OK, (void **)out );
    IToastNotifier_Release( notifier );
    return hr;
}

static HRESULT WINAPI tm_user2_GetHistoryForToastCollectionIdAsync( IToastNotificationManagerForUser2 *iface,
                                                                    HSTRING collection_id,
                                                                    __FIAsyncOperation_1_Windows__CUI__CNotifications__CToastNotificationHistory **out )
{
    IToastNotificationHistory *history = NULL;
    HRESULT hr = create_toast_notification_history( &history );
    if (FAILED(hr)) return hr;
    hr = wpnapps_create_async_op_iface( &IID___FIAsyncOperation_1_Windows__CUI__CNotifications__CToastNotificationHistory,
                                        L"Windows.Foundation.IAsyncOperation`1<Windows.UI.Notifications.ToastNotificationHistory>",
                                        (IUnknown *)history, S_OK, (void **)out );
    IToastNotificationHistory_Release( history );
    return hr;
}

static HRESULT WINAPI tm_user2_GetToastCollectionManager( IToastNotificationManagerForUser2 *iface,
                                                          IToastCollectionManager **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI tm_user2_GetToastCollectionManagerWithAppId( IToastNotificationManagerForUser2 *iface,
                                                                   HSTRING app_id,
                                                                   IToastCollectionManager **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IToastNotificationManagerForUser2Vtbl tm_user2_vtbl =
{
    tm_user2_QueryInterface,
    tm_user2_AddRef,
    tm_user2_Release,
    tm_user2_GetIids,
    tm_user2_GetRuntimeClassName,
    tm_user2_GetTrustLevel,
    tm_user2_GetToastNotifierForToastCollectionIdAsync,
    tm_user2_GetHistoryForToastCollectionIdAsync,
    tm_user2_GetToastCollectionManager,
    tm_user2_GetToastCollectionManagerWithAppId,
};

DEFINE_IINSPECTABLE( tm_user3, IToastNotificationManagerForUser3, struct toast_manager_for_user, IToastNotificationManagerForUser_iface );

static HRESULT WINAPI tm_user3_get_NotificationMode( IToastNotificationManagerForUser3 *iface, ToastNotificationMode *value )
{
    if (!value) return E_POINTER;
    *value = ToastNotificationMode_Unrestricted;
    return S_OK;
}

static HRESULT WINAPI tm_user3_add_NotificationModeChanged( IToastNotificationManagerForUser3 *iface,
                                                            __FITypedEventHandler_2_Windows__CUI__CNotifications__CToastNotificationManagerForUser_IInspectable *handler,
                                                            EventRegistrationToken *token )
{
    if (!handler || !token) return E_INVALIDARG;
    token->value = InterlockedIncrement( &g_next_token );
    return S_OK;
}

static HRESULT WINAPI tm_user3_remove_NotificationModeChanged( IToastNotificationManagerForUser3 *iface, EventRegistrationToken token )
{
    return S_OK;
}

static const IToastNotificationManagerForUser3Vtbl tm_user3_vtbl =
{
    tm_user3_QueryInterface,
    tm_user3_AddRef,
    tm_user3_Release,
    tm_user3_GetIids,
    tm_user3_GetRuntimeClassName,
    tm_user3_GetTrustLevel,
    tm_user3_get_NotificationMode,
    tm_user3_add_NotificationModeChanged,
    tm_user3_remove_NotificationModeChanged,
};

static HRESULT create_toast_manager_for_user( IUser *user, IToastNotificationManagerForUser **out )
{
    struct toast_manager_for_user *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IToastNotificationManagerForUser_iface.lpVtbl = &tm_user_vtbl;
    impl->IToastNotificationManagerForUser2_iface.lpVtbl = &tm_user2_vtbl;
    impl->IToastNotificationManagerForUser3_iface.lpVtbl = &tm_user3_vtbl;
    impl->ref = 1;
    impl->user = user;
    if (user) IUser_AddRef( user );
    *out = &impl->IToastNotificationManagerForUser_iface;
    return S_OK;
}

/* Activation factory stub for ToastNotificationManagerForUser (non-default-activatable) */
struct generic_non_activatable_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
    const WCHAR *class_name;
};

static inline struct generic_non_activatable_factory *gna_from_iface( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct generic_non_activatable_factory, IActivationFactory_iface );
}

static HRESULT WINAPI gna_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct generic_non_activatable_factory *impl = gna_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI gna_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &gna_from_iface( iface )->ref ); }
static ULONG WINAPI gna_Release( IActivationFactory *iface ) { return InterlockedDecrement( &gna_from_iface( iface )->ref ); }
static HRESULT WINAPI gna_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_IActivationFactory, 1, c, iids );
}
static HRESULT WINAPI gna_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    const WCHAR *s = gna_from_iface( iface )->class_name;
    if (!name) return E_POINTER;
    return WindowsCreateString( s, (UINT32)wcslen( s ), name );
}
static HRESULT WINAPI gna_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI gna_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl gna_vtbl =
{
    gna_QueryInterface, gna_AddRef, gna_Release,
    gna_GetIids, gna_GetRuntimeClassName, gna_GetTrustLevel,
    gna_ActivateInstance,
};

static struct generic_non_activatable_factory tm_user_factory_inst =
{
    { &gna_vtbl }, 1, L"Windows.UI.Notifications.ToastNotificationManagerForUser"
};

IActivationFactory *toast_manager_for_user_factory = &tm_user_factory_inst.IActivationFactory_iface;

/*
 * ToastNotificationManager (Statics 1, 2, 4, 5)
 */
struct toast_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IToastNotificationManagerStatics IToastNotificationManagerStatics_iface;
    IToastNotificationManagerStatics2 IToastNotificationManagerStatics2_iface;
    IToastNotificationManagerStatics4 IToastNotificationManagerStatics4_iface;
    IToastNotificationManagerStatics5 IToastNotificationManagerStatics5_iface;
    LONG ref;
};

static inline struct toast_manager_statics *impl_toast_manager_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct toast_manager_statics, IActivationFactory_iface );
}

static HRESULT WINAPI toast_manager_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct toast_manager_statics *impl = impl_toast_manager_from_IActivationFactory( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationManagerStatics ))
    {
        *out = &impl->IToastNotificationManagerStatics_iface;
        IToastNotificationManagerStatics_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationManagerStatics2 ))
    {
        *out = &impl->IToastNotificationManagerStatics2_iface;
        IToastNotificationManagerStatics2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationManagerStatics4 ))
    {
        *out = &impl->IToastNotificationManagerStatics4_iface;
        IToastNotificationManagerStatics4_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IToastNotificationManagerStatics5 ))
    {
        *out = &impl->IToastNotificationManagerStatics5_iface;
        IToastNotificationManagerStatics5_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI toast_manager_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_toast_manager_from_IActivationFactory( iface )->ref );
}

static ULONG WINAPI toast_manager_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_toast_manager_from_IActivationFactory( iface )->ref );
}

static HRESULT WINAPI toast_manager_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_IToastNotificationManagerStatics,
        IID_IToastNotificationManagerStatics2,
        IID_IToastNotificationManagerStatics4,
        IID_IToastNotificationManagerStatics5,
    };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI toast_manager_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ToastNotificationManager";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI toast_manager_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI toast_manager_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl toast_manager_factory_vtbl =
{
    toast_manager_factory_QueryInterface,
    toast_manager_factory_AddRef,
    toast_manager_factory_Release,
    toast_manager_factory_GetIids,
    toast_manager_factory_GetRuntimeClassName,
    toast_manager_factory_GetTrustLevel,
    toast_manager_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( toast_manager_statics, IToastNotificationManagerStatics, struct toast_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI toast_manager_statics_CreateToastNotifier( IToastNotificationManagerStatics *iface, IToastNotifier **out )
{
    TRACE( "(%p, %p)\n", iface, out );
    return create_toast_notifier( NULL, out );
}

static HRESULT WINAPI toast_manager_statics_CreateToastNotifierWithId( IToastNotificationManagerStatics *iface,
                                                                       HSTRING app_id, IToastNotifier **out )
{
    TRACE( "(%p, %s, %p)\n", iface, debugstr_hstring( app_id ), out );
    return create_toast_notifier( app_id, out );
}

static HRESULT WINAPI toast_manager_statics_GetTemplateContent( IToastNotificationManagerStatics *iface,
                                                                ToastTemplateType type, IXmlDocument **out )
{
    static const WCHAR *const templates[] =
    {
        L"<toast><visual><binding template=\"ToastImageAndText01\"><image id=\"1\" src=\"\"/><text id=\"1\"></text></binding></visual></toast>",
        L"<toast><visual><binding template=\"ToastImageAndText02\"><image id=\"1\" src=\"\"/><text id=\"1\"></text><text id=\"2\"></text></binding></visual></toast>",
        L"<toast><visual><binding template=\"ToastImageAndText03\"><image id=\"1\" src=\"\"/><text id=\"1\"></text><text id=\"2\"></text></binding></visual></toast>",
        L"<toast><visual><binding template=\"ToastImageAndText04\"><image id=\"1\" src=\"\"/><text id=\"1\"></text><text id=\"2\"></text><text id=\"3\"></text></binding></visual></toast>",
        L"<toast><visual><binding template=\"ToastText01\"><text id=\"1\"></text></binding></visual></toast>",
        L"<toast><visual><binding template=\"ToastText02\"><text id=\"1\"></text><text id=\"2\"></text></binding></visual></toast>",
        L"<toast><visual><binding template=\"ToastText03\"><text id=\"1\"></text><text id=\"2\"></text></binding></visual></toast>",
        L"<toast><visual><binding template=\"ToastText04\"><text id=\"1\"></text><text id=\"2\"></text><text id=\"3\"></text></binding></visual></toast>",
    };

    TRACE( "(%p, %d, %p)\n", iface, type, out );
    if (!out) return E_POINTER;
    if ((UINT32)type >= ARRAY_SIZE(templates)) return E_INVALIDARG;
    return wpnapps_create_xml_document( templates[type], out );
}

static const IToastNotificationManagerStaticsVtbl toast_manager_statics_vtbl =
{
    toast_manager_statics_QueryInterface,
    toast_manager_statics_AddRef,
    toast_manager_statics_Release,
    toast_manager_statics_GetIids,
    toast_manager_statics_GetRuntimeClassName,
    toast_manager_statics_GetTrustLevel,
    toast_manager_statics_CreateToastNotifier,
    toast_manager_statics_CreateToastNotifierWithId,
    toast_manager_statics_GetTemplateContent,
};

DEFINE_IINSPECTABLE( toast_manager_statics2, IToastNotificationManagerStatics2, struct toast_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI toast_manager_statics2_get_History( IToastNotificationManagerStatics2 *iface, IToastNotificationHistory **out )
{
    return create_toast_notification_history( out );
}

static const IToastNotificationManagerStatics2Vtbl toast_manager_statics2_vtbl =
{
    toast_manager_statics2_QueryInterface,
    toast_manager_statics2_AddRef,
    toast_manager_statics2_Release,
    toast_manager_statics2_GetIids,
    toast_manager_statics2_GetRuntimeClassName,
    toast_manager_statics2_GetTrustLevel,
    toast_manager_statics2_get_History,
};

DEFINE_IINSPECTABLE( toast_manager_statics4, IToastNotificationManagerStatics4, struct toast_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI toast_manager_statics4_GetForUser( IToastNotificationManagerStatics4 *iface, IUser *user,
                                                         IToastNotificationManagerForUser **out )
{
    return create_toast_manager_for_user( user, out );
}

static HRESULT WINAPI toast_manager_statics4_ConfigureNotificationMirroring( IToastNotificationManagerStatics4 *iface,
                                                                             NotificationMirroring value )
{
    g_mirroring = value;
    return S_OK;
}

static const IToastNotificationManagerStatics4Vtbl toast_manager_statics4_vtbl =
{
    toast_manager_statics4_QueryInterface,
    toast_manager_statics4_AddRef,
    toast_manager_statics4_Release,
    toast_manager_statics4_GetIids,
    toast_manager_statics4_GetRuntimeClassName,
    toast_manager_statics4_GetTrustLevel,
    toast_manager_statics4_GetForUser,
    toast_manager_statics4_ConfigureNotificationMirroring,
};

DEFINE_IINSPECTABLE( toast_manager_statics5, IToastNotificationManagerStatics5, struct toast_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI toast_manager_statics5_GetDefault( IToastNotificationManagerStatics5 *iface,
                                                         IToastNotificationManagerForUser **out )
{
    return create_toast_manager_for_user( NULL, out );
}

static const IToastNotificationManagerStatics5Vtbl toast_manager_statics5_vtbl =
{
    toast_manager_statics5_QueryInterface,
    toast_manager_statics5_AddRef,
    toast_manager_statics5_Release,
    toast_manager_statics5_GetIids,
    toast_manager_statics5_GetRuntimeClassName,
    toast_manager_statics5_GetTrustLevel,
    toast_manager_statics5_GetDefault,
};

static struct toast_manager_statics toast_manager_statics_inst =
{
    { &toast_manager_factory_vtbl },
    { &toast_manager_statics_vtbl },
    { &toast_manager_statics2_vtbl },
    { &toast_manager_statics4_vtbl },
    { &toast_manager_statics5_vtbl },
    1
};

IActivationFactory *toast_manager_factory = &toast_manager_statics_inst.IActivationFactory_iface;
