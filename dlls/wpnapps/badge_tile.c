/*
 * WinRT Windows.UI.Notifications Badge & Tile Implementation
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

WINE_DEFAULT_DEBUG_CHANNEL(wpnapps);

/*
 * BadgeNotification
 */
struct badge_notification
{
    IBadgeNotification IBadgeNotification_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    IXmlDocument *content;
    __FIReference_1_DateTime *expiration;
};

static inline struct badge_notification *impl_from_IBadgeNotification( IBadgeNotification *iface )
{
    return CONTAINING_RECORD( iface, struct badge_notification, IBadgeNotification_iface );
}

static HRESULT WINAPI badge_notif_QueryInterface( IBadgeNotification *iface, REFIID iid, void **out )
{
    struct badge_notification *impl = impl_from_IBadgeNotification( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBadgeNotification ))
    {
        *out = &impl->IBadgeNotification_iface;
        IBadgeNotification_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI badge_notif_AddRef( IBadgeNotification *iface )
{
    return InterlockedIncrement( &impl_from_IBadgeNotification( iface )->ref );
}

static ULONG WINAPI badge_notif_Release( IBadgeNotification *iface )
{
    struct badge_notification *impl = impl_from_IBadgeNotification( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->content) IXmlDocument_Release( impl->content );
        if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI badge_notif_GetIids( IBadgeNotification *iface, ULONG *count, IID **iids )
{
    return wpnapps_alloc_iids( &IID_IBadgeNotification, 1, count, iids );
}

static HRESULT WINAPI badge_notif_GetRuntimeClassName( IBadgeNotification *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.BadgeNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI badge_notif_GetTrustLevel( IBadgeNotification *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI badge_notif_get_Content( IBadgeNotification *iface, IXmlDocument **value )
{
    struct badge_notification *impl = impl_from_IBadgeNotification( iface );
    if (!value) return E_POINTER;
    *value = impl->content;
    if (*value) IXmlDocument_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI badge_notif_put_ExpirationTime( IBadgeNotification *iface,
                                                    __FIReference_1_DateTime *value )
{
    struct badge_notification *impl = impl_from_IBadgeNotification( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
    impl->expiration = value;
    if (value) __FIReference_1_DateTime_AddRef( value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI badge_notif_get_ExpirationTime( IBadgeNotification *iface,
                                                    __FIReference_1_DateTime **value )
{
    struct badge_notification *impl = impl_from_IBadgeNotification( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->expiration;
    if (*value) __FIReference_1_DateTime_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IBadgeNotificationVtbl badge_notif_vtbl =
{
    badge_notif_QueryInterface,
    badge_notif_AddRef,
    badge_notif_Release,
    badge_notif_GetIids,
    badge_notif_GetRuntimeClassName,
    badge_notif_GetTrustLevel,
    badge_notif_get_Content,
    badge_notif_put_ExpirationTime,
    badge_notif_get_ExpirationTime,
};

struct badge_notif_factory
{
    IActivationFactory IActivationFactory_iface;
    IBadgeNotificationFactory IBadgeNotificationFactory_iface;
    LONG ref;
};

static inline struct badge_notif_factory *bnf_from_act( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct badge_notif_factory, IActivationFactory_iface );
}

static HRESULT WINAPI bnf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct badge_notif_factory *impl = bnf_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBadgeNotificationFactory ))
    {
        *out = &impl->IBadgeNotificationFactory_iface;
        IBadgeNotificationFactory_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bnf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &bnf_from_act( iface )->ref ); }
static ULONG WINAPI bnf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &bnf_from_act( iface )->ref ); }
static HRESULT WINAPI bnf_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IBadgeNotificationFactory };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI bnf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.BadgeNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI bnf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI bnf_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl bnf_act_vtbl =
{
    bnf_QueryInterface, bnf_AddRef, bnf_Release,
    bnf_GetIids, bnf_GetRuntimeClassName, bnf_GetTrustLevel,
    bnf_ActivateInstance,
};

DEFINE_IINSPECTABLE( bnf_factory, IBadgeNotificationFactory, struct badge_notif_factory, IActivationFactory_iface );

static HRESULT WINAPI bnf_CreateBadgeNotification( IBadgeNotificationFactory *iface, IXmlDocument *content,
                                                   IBadgeNotification **out )
{
    struct badge_notification *impl;
    if (!content) return E_INVALIDARG;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IBadgeNotification_iface.lpVtbl = &badge_notif_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    impl->content = content;
    IXmlDocument_AddRef( content );
    *out = &impl->IBadgeNotification_iface;
    return S_OK;
}

static const IBadgeNotificationFactoryVtbl bnf_factory_vtbl =
{
    bnf_factory_QueryInterface, bnf_factory_AddRef, bnf_factory_Release,
    bnf_factory_GetIids, bnf_factory_GetRuntimeClassName, bnf_factory_GetTrustLevel,
    bnf_CreateBadgeNotification,
};

static struct badge_notif_factory badge_notif_factory_inst =
{
    { &bnf_act_vtbl },
    { &bnf_factory_vtbl },
    1
};

IActivationFactory *badge_notification_factory = &badge_notif_factory_inst.IActivationFactory_iface;

/*
 * BadgeUpdater
 */
struct badge_updater
{
    IBadgeUpdater IBadgeUpdater_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    IBadgeNotification *current;
};

static inline struct badge_updater *impl_from_IBadgeUpdater( IBadgeUpdater *iface )
{
    return CONTAINING_RECORD( iface, struct badge_updater, IBadgeUpdater_iface );
}

static HRESULT WINAPI badge_updater_QueryInterface( IBadgeUpdater *iface, REFIID iid, void **out )
{
    struct badge_updater *impl = impl_from_IBadgeUpdater( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBadgeUpdater ))
    {
        *out = &impl->IBadgeUpdater_iface;
        IBadgeUpdater_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI badge_updater_AddRef( IBadgeUpdater *iface )
{
    return InterlockedIncrement( &impl_from_IBadgeUpdater( iface )->ref );
}

static ULONG WINAPI badge_updater_Release( IBadgeUpdater *iface )
{
    struct badge_updater *impl = impl_from_IBadgeUpdater( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->current) IBadgeNotification_Release( impl->current );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI badge_updater_GetIids( IBadgeUpdater *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_IBadgeUpdater, 1, c, iids );
}

static HRESULT WINAPI badge_updater_GetRuntimeClassName( IBadgeUpdater *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.BadgeUpdater";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI badge_updater_GetTrustLevel( IBadgeUpdater *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI badge_updater_Update( IBadgeUpdater *iface, IBadgeNotification *notification )
{
    struct badge_updater *impl = impl_from_IBadgeUpdater( iface );
    if (!notification) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    if (impl->current) IBadgeNotification_Release( impl->current );
    impl->current = notification;
    IBadgeNotification_AddRef( notification );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI badge_updater_Clear( IBadgeUpdater *iface )
{
    struct badge_updater *impl = impl_from_IBadgeUpdater( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->current)
    {
        IBadgeNotification_Release( impl->current );
        impl->current = NULL;
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI badge_updater_StartPeriodicUpdate( IBadgeUpdater *iface, IUriRuntimeClass *content,
                                                         PeriodicUpdateRecurrence interval )
{
    return S_OK;
}

static HRESULT WINAPI badge_updater_StartPeriodicUpdateAtTime( IBadgeUpdater *iface, IUriRuntimeClass *content,
                                                               DateTime start_time, PeriodicUpdateRecurrence interval )
{
    return S_OK;
}

static HRESULT WINAPI badge_updater_StopPeriodicUpdate( IBadgeUpdater *iface )
{
    return S_OK;
}

static const IBadgeUpdaterVtbl badge_updater_vtbl =
{
    badge_updater_QueryInterface,
    badge_updater_AddRef,
    badge_updater_Release,
    badge_updater_GetIids,
    badge_updater_GetRuntimeClassName,
    badge_updater_GetTrustLevel,
    badge_updater_Update,
    badge_updater_Clear,
    badge_updater_StartPeriodicUpdate,
    badge_updater_StartPeriodicUpdateAtTime,
    badge_updater_StopPeriodicUpdate,
};

static HRESULT create_badge_updater( IBadgeUpdater **out )
{
    struct badge_updater *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBadgeUpdater_iface.lpVtbl = &badge_updater_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    *out = &impl->IBadgeUpdater_iface;
    return S_OK;
}

/*
 * BadgeUpdateManagerForUser
 */
struct badge_manager_for_user
{
    IBadgeUpdateManagerForUser IBadgeUpdateManagerForUser_iface;
    LONG ref;
    IUser *user;
};

static inline struct badge_manager_for_user *impl_from_IBadgeUpdateManagerForUser( IBadgeUpdateManagerForUser *iface )
{
    return CONTAINING_RECORD( iface, struct badge_manager_for_user, IBadgeUpdateManagerForUser_iface );
}

static HRESULT WINAPI bm_user_QueryInterface( IBadgeUpdateManagerForUser *iface, REFIID iid, void **out )
{
    struct badge_manager_for_user *impl = impl_from_IBadgeUpdateManagerForUser( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBadgeUpdateManagerForUser ))
    {
        *out = &impl->IBadgeUpdateManagerForUser_iface;
        IBadgeUpdateManagerForUser_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bm_user_AddRef( IBadgeUpdateManagerForUser *iface )
{
    return InterlockedIncrement( &impl_from_IBadgeUpdateManagerForUser( iface )->ref );
}

static ULONG WINAPI bm_user_Release( IBadgeUpdateManagerForUser *iface )
{
    struct badge_manager_for_user *impl = impl_from_IBadgeUpdateManagerForUser( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->user) IUser_Release( impl->user );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI bm_user_GetIids( IBadgeUpdateManagerForUser *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_IBadgeUpdateManagerForUser, 1, c, iids );
}

static HRESULT WINAPI bm_user_GetRuntimeClassName( IBadgeUpdateManagerForUser *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.BadgeUpdateManagerForUser";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI bm_user_GetTrustLevel( IBadgeUpdateManagerForUser *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI bm_user_CreateForApp( IBadgeUpdateManagerForUser *iface, IBadgeUpdater **out )
{
    return create_badge_updater( out );
}

static HRESULT WINAPI bm_user_CreateForAppWithId( IBadgeUpdateManagerForUser *iface, HSTRING app_id, IBadgeUpdater **out )
{
    return create_badge_updater( out );
}

static HRESULT WINAPI bm_user_CreateForSecondaryTile( IBadgeUpdateManagerForUser *iface, HSTRING tile_id, IBadgeUpdater **out )
{
    return create_badge_updater( out );
}

static HRESULT WINAPI bm_user_get_User( IBadgeUpdateManagerForUser *iface, IUser **value )
{
    struct badge_manager_for_user *impl = impl_from_IBadgeUpdateManagerForUser( iface );
    if (!value) return E_POINTER;
    *value = impl->user;
    if (*value) IUser_AddRef( *value );
    return S_OK;
}

static const IBadgeUpdateManagerForUserVtbl bm_user_vtbl =
{
    bm_user_QueryInterface, bm_user_AddRef, bm_user_Release,
    bm_user_GetIids, bm_user_GetRuntimeClassName, bm_user_GetTrustLevel,
    bm_user_CreateForApp, bm_user_CreateForAppWithId, bm_user_CreateForSecondaryTile, bm_user_get_User,
};

/*
 * BadgeUpdateManager
 */
struct badge_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IBadgeUpdateManagerStatics IBadgeUpdateManagerStatics_iface;
    IBadgeUpdateManagerStatics2 IBadgeUpdateManagerStatics2_iface;
    LONG ref;
};

static inline struct badge_manager_statics *bm_from_act( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct badge_manager_statics, IActivationFactory_iface );
}

static HRESULT WINAPI bm_act_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct badge_manager_statics *impl = bm_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBadgeUpdateManagerStatics ))
    {
        *out = &impl->IBadgeUpdateManagerStatics_iface;
        IBadgeUpdateManagerStatics_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBadgeUpdateManagerStatics2 ))
    {
        *out = &impl->IBadgeUpdateManagerStatics2_iface;
        IBadgeUpdateManagerStatics2_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bm_act_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &bm_from_act( iface )->ref ); }
static ULONG WINAPI bm_act_Release( IActivationFactory *iface ) { return InterlockedDecrement( &bm_from_act( iface )->ref ); }
static HRESULT WINAPI bm_act_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IBadgeUpdateManagerStatics, IID_IBadgeUpdateManagerStatics2 };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI bm_act_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.BadgeUpdateManager";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI bm_act_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI bm_act_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl bm_act_vtbl =
{
    bm_act_QueryInterface, bm_act_AddRef, bm_act_Release,
    bm_act_GetIids, bm_act_GetRuntimeClassName, bm_act_GetTrustLevel,
    bm_act_ActivateInstance,
};

DEFINE_IINSPECTABLE( bm_statics, IBadgeUpdateManagerStatics, struct badge_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI bm_CreateForApp( IBadgeUpdateManagerStatics *iface, IBadgeUpdater **out )
{
    return create_badge_updater( out );
}

static HRESULT WINAPI bm_CreateForAppWithId( IBadgeUpdateManagerStatics *iface, HSTRING app_id, IBadgeUpdater **out )
{
    return create_badge_updater( out );
}

static HRESULT WINAPI bm_CreateForSecondaryTile( IBadgeUpdateManagerStatics *iface, HSTRING tile_id, IBadgeUpdater **out )
{
    return create_badge_updater( out );
}

static HRESULT WINAPI bm_GetTemplateContent( IBadgeUpdateManagerStatics *iface, BadgeTemplateType type, IXmlDocument **out )
{
    const WCHAR *xml;
    TRACE( "(%p, %d, %p)\n", iface, type, out );
    if (!out) return E_POINTER;
    switch (type)
    {
    case BadgeTemplateType_BadgeGlyph:
        xml = L"<badge value=\"\"/>";
        break;
    case BadgeTemplateType_BadgeNumber:
        xml = L"<badge value=\"0\"/>";
        break;
    default:
        return E_INVALIDARG;
    }
    return wpnapps_create_xml_document( xml, out );
}

static const IBadgeUpdateManagerStaticsVtbl bm_statics_vtbl =
{
    bm_statics_QueryInterface, bm_statics_AddRef, bm_statics_Release,
    bm_statics_GetIids, bm_statics_GetRuntimeClassName, bm_statics_GetTrustLevel,
    bm_CreateForApp, bm_CreateForAppWithId, bm_CreateForSecondaryTile, bm_GetTemplateContent,
};

DEFINE_IINSPECTABLE( bm_statics2, IBadgeUpdateManagerStatics2, struct badge_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI bm_statics2_GetForUser( IBadgeUpdateManagerStatics2 *iface, IUser *user,
                                              IBadgeUpdateManagerForUser **out )
{
    struct badge_manager_for_user *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBadgeUpdateManagerForUser_iface.lpVtbl = &bm_user_vtbl;
    impl->ref = 1;
    impl->user = user;
    if (user) IUser_AddRef( user );
    *out = &impl->IBadgeUpdateManagerForUser_iface;
    return S_OK;
}

static const IBadgeUpdateManagerStatics2Vtbl bm_statics2_vtbl =
{
    bm_statics2_QueryInterface, bm_statics2_AddRef, bm_statics2_Release,
    bm_statics2_GetIids, bm_statics2_GetRuntimeClassName, bm_statics2_GetTrustLevel,
    bm_statics2_GetForUser,
};

static struct badge_manager_statics badge_manager_statics_inst =
{
    { &bm_act_vtbl },
    { &bm_statics_vtbl },
    { &bm_statics2_vtbl },
    1
};

IActivationFactory *badge_manager_factory = &badge_manager_statics_inst.IActivationFactory_iface;

/* Non-activatable factory stub for BadgeUpdateManagerForUser & TileUpdateManagerForUser */
struct bt_stub_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
    const WCHAR *name;
};

static inline struct bt_stub_factory *bt_stub_from( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct bt_stub_factory, IActivationFactory_iface );
}
static HRESULT WINAPI bt_stub_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct bt_stub_factory *impl = bt_stub_from( iface );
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
static ULONG WINAPI bt_stub_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &bt_stub_from( iface )->ref ); }
static ULONG WINAPI bt_stub_Release( IActivationFactory *iface ) { return InterlockedDecrement( &bt_stub_from( iface )->ref ); }
static HRESULT WINAPI bt_stub_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_IActivationFactory, 1, c, iids );
}
static HRESULT WINAPI bt_stub_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    const WCHAR *s = bt_stub_from( iface )->name;
    if (!name) return E_POINTER;
    return WindowsCreateString( s, (UINT32)wcslen( s ), name );
}
static HRESULT WINAPI bt_stub_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI bt_stub_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl bt_stub_vtbl =
{
    bt_stub_QI, bt_stub_AddRef, bt_stub_Release,
    bt_stub_GetIids, bt_stub_GetRuntimeClassName, bt_stub_GetTrustLevel,
    bt_stub_ActivateInstance,
};

static struct bt_stub_factory bm_user_factory_inst =
{
    { &bt_stub_vtbl }, 1, L"Windows.UI.Notifications.BadgeUpdateManagerForUser"
};
IActivationFactory *badge_manager_for_user_factory = &bm_user_factory_inst.IActivationFactory_iface;

static struct bt_stub_factory tm_tile_user_factory_inst =
{
    { &bt_stub_vtbl }, 1, L"Windows.UI.Notifications.TileUpdateManagerForUser"
};
IActivationFactory *tile_manager_for_user_factory = &tm_tile_user_factory_inst.IActivationFactory_iface;

/*
 * TileNotification
 */
struct tile_notification
{
    ITileNotification ITileNotification_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    IXmlDocument *content;
    __FIReference_1_DateTime *expiration;
    HSTRING tag;
};

static inline struct tile_notification *impl_from_ITileNotification( ITileNotification *iface )
{
    return CONTAINING_RECORD( iface, struct tile_notification, ITileNotification_iface );
}

static HRESULT WINAPI tile_notif_QueryInterface( ITileNotification *iface, REFIID iid, void **out )
{
    struct tile_notification *impl = impl_from_ITileNotification( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITileNotification ))
    {
        *out = &impl->ITileNotification_iface;
        ITileNotification_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tile_notif_AddRef( ITileNotification *iface )
{
    return InterlockedIncrement( &impl_from_ITileNotification( iface )->ref );
}

static ULONG WINAPI tile_notif_Release( ITileNotification *iface )
{
    struct tile_notification *impl = impl_from_ITileNotification( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->content) IXmlDocument_Release( impl->content );
        if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
        if (impl->tag) WindowsDeleteString( impl->tag );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI tile_notif_GetIids( ITileNotification *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_ITileNotification, 1, c, iids );
}

static HRESULT WINAPI tile_notif_GetRuntimeClassName( ITileNotification *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.TileNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI tile_notif_GetTrustLevel( ITileNotification *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI tile_notif_get_Content( ITileNotification *iface, IXmlDocument **value )
{
    struct tile_notification *impl = impl_from_ITileNotification( iface );
    if (!value) return E_POINTER;
    *value = impl->content;
    if (*value) IXmlDocument_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI tile_notif_put_ExpirationTime( ITileNotification *iface,
                                                   __FIReference_1_DateTime *value )
{
    struct tile_notification *impl = impl_from_ITileNotification( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
    impl->expiration = value;
    if (value) __FIReference_1_DateTime_AddRef( value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI tile_notif_get_ExpirationTime( ITileNotification *iface,
                                                   __FIReference_1_DateTime **value )
{
    struct tile_notification *impl = impl_from_ITileNotification( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->expiration;
    if (*value) __FIReference_1_DateTime_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI tile_notif_put_Tag( ITileNotification *iface, HSTRING value )
{
    struct tile_notification *impl = impl_from_ITileNotification( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI tile_notif_get_Tag( ITileNotification *iface, HSTRING *value )
{
    struct tile_notification *impl = impl_from_ITileNotification( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const ITileNotificationVtbl tile_notif_vtbl =
{
    tile_notif_QueryInterface, tile_notif_AddRef, tile_notif_Release,
    tile_notif_GetIids, tile_notif_GetRuntimeClassName, tile_notif_GetTrustLevel,
    tile_notif_get_Content, tile_notif_put_ExpirationTime, tile_notif_get_ExpirationTime,
    tile_notif_put_Tag, tile_notif_get_Tag,
};

struct tile_notif_factory
{
    IActivationFactory IActivationFactory_iface;
    ITileNotificationFactory ITileNotificationFactory_iface;
    LONG ref;
};

static inline struct tile_notif_factory *tnf_from_act( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct tile_notif_factory, IActivationFactory_iface );
}

static HRESULT WINAPI tnf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct tile_notif_factory *impl = tnf_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ITileNotificationFactory ))
    {
        *out = &impl->ITileNotificationFactory_iface;
        ITileNotificationFactory_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI tnf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &tnf_from_act( iface )->ref ); }
static ULONG WINAPI tnf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &tnf_from_act( iface )->ref ); }
static HRESULT WINAPI tnf_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_ITileNotificationFactory };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI tnf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.TileNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI tnf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI tnf_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl tnf_act_vtbl =
{
    tnf_QueryInterface, tnf_AddRef, tnf_Release,
    tnf_GetIids, tnf_GetRuntimeClassName, tnf_GetTrustLevel,
    tnf_ActivateInstance,
};

DEFINE_IINSPECTABLE( tnf_factory, ITileNotificationFactory, struct tile_notif_factory, IActivationFactory_iface );

static HRESULT WINAPI tnf_CreateTileNotification( ITileNotificationFactory *iface, IXmlDocument *content,
                                                  ITileNotification **out )
{
    struct tile_notification *impl;
    if (!content) return E_INVALIDARG;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->ITileNotification_iface.lpVtbl = &tile_notif_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    impl->content = content;
    IXmlDocument_AddRef( content );
    *out = &impl->ITileNotification_iface;
    return S_OK;
}

static const ITileNotificationFactoryVtbl tnf_factory_vtbl =
{
    tnf_factory_QueryInterface, tnf_factory_AddRef, tnf_factory_Release,
    tnf_factory_GetIids, tnf_factory_GetRuntimeClassName, tnf_factory_GetTrustLevel,
    tnf_CreateTileNotification,
};

static struct tile_notif_factory tile_notif_factory_inst =
{
    { &tnf_act_vtbl },
    { &tnf_factory_vtbl },
    1
};

IActivationFactory *tile_notification_factory = &tile_notif_factory_inst.IActivationFactory_iface;

/*
 * ScheduledTileNotification
 */
struct scheduled_tile
{
    IScheduledTileNotification IScheduledTileNotification_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    IXmlDocument *content;
    DateTime delivery_time;
    __FIReference_1_DateTime *expiration;
    HSTRING tag;
    HSTRING id;
};

static inline struct scheduled_tile *impl_from_IScheduledTileNotification( IScheduledTileNotification *iface )
{
    return CONTAINING_RECORD( iface, struct scheduled_tile, IScheduledTileNotification_iface );
}

static HRESULT WINAPI sched_tile_QueryInterface( IScheduledTileNotification *iface, REFIID iid, void **out )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IScheduledTileNotification ))
    {
        *out = &impl->IScheduledTileNotification_iface;
        IScheduledTileNotification_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sched_tile_AddRef( IScheduledTileNotification *iface )
{
    return InterlockedIncrement( &impl_from_IScheduledTileNotification( iface )->ref );
}

static ULONG WINAPI sched_tile_Release( IScheduledTileNotification *iface )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->content) IXmlDocument_Release( impl->content );
        if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
        if (impl->tag) WindowsDeleteString( impl->tag );
        if (impl->id) WindowsDeleteString( impl->id );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sched_tile_GetIids( IScheduledTileNotification *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_IScheduledTileNotification, 1, c, iids );
}

static HRESULT WINAPI sched_tile_GetRuntimeClassName( IScheduledTileNotification *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ScheduledTileNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI sched_tile_GetTrustLevel( IScheduledTileNotification *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI sched_tile_get_Content( IScheduledTileNotification *iface, IXmlDocument **value )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    if (!value) return E_POINTER;
    *value = impl->content;
    if (*value) IXmlDocument_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI sched_tile_get_DeliveryTime( IScheduledTileNotification *iface, DateTime *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IScheduledTileNotification( iface )->delivery_time;
    return S_OK;
}

static HRESULT WINAPI sched_tile_put_ExpirationTime( IScheduledTileNotification *iface,
                                                   __FIReference_1_DateTime *value )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->expiration) __FIReference_1_DateTime_Release( impl->expiration );
    impl->expiration = value;
    if (value) __FIReference_1_DateTime_AddRef( value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI sched_tile_get_ExpirationTime( IScheduledTileNotification *iface,
                                                   __FIReference_1_DateTime **value )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->expiration;
    if (*value) __FIReference_1_DateTime_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI sched_tile_put_Tag( IScheduledTileNotification *iface, HSTRING value )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_tile_get_Tag( IScheduledTileNotification *iface, HSTRING *value )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->tag, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_tile_put_Id( IScheduledTileNotification *iface, HSTRING value )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_hstring_replace( &impl->id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI sched_tile_get_Id( IScheduledTileNotification *iface, HSTRING *value )
{
    struct scheduled_tile *impl = impl_from_IScheduledTileNotification( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IScheduledTileNotificationVtbl sched_tile_vtbl =
{
    sched_tile_QueryInterface, sched_tile_AddRef, sched_tile_Release,
    sched_tile_GetIids, sched_tile_GetRuntimeClassName, sched_tile_GetTrustLevel,
    sched_tile_get_Content, sched_tile_get_DeliveryTime,
    sched_tile_put_ExpirationTime, sched_tile_get_ExpirationTime,
    sched_tile_put_Tag, sched_tile_get_Tag,
    sched_tile_put_Id, sched_tile_get_Id,
};

struct sched_tile_factory
{
    IActivationFactory IActivationFactory_iface;
    IScheduledTileNotificationFactory IScheduledTileNotificationFactory_iface;
    LONG ref;
};

static inline struct sched_tile_factory *stif_from_act( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sched_tile_factory, IActivationFactory_iface );
}

static HRESULT WINAPI stif_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sched_tile_factory *impl = stif_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IScheduledTileNotificationFactory ))
    {
        *out = &impl->IScheduledTileNotificationFactory_iface;
        IScheduledTileNotificationFactory_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI stif_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &stif_from_act( iface )->ref ); }
static ULONG WINAPI stif_Release( IActivationFactory *iface ) { return InterlockedDecrement( &stif_from_act( iface )->ref ); }
static HRESULT WINAPI stif_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IScheduledTileNotificationFactory };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI stif_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.ScheduledTileNotification";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI stif_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI stif_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl stif_act_vtbl =
{
    stif_QueryInterface, stif_AddRef, stif_Release,
    stif_GetIids, stif_GetRuntimeClassName, stif_GetTrustLevel,
    stif_ActivateInstance,
};

DEFINE_IINSPECTABLE( stif_factory, IScheduledTileNotificationFactory, struct sched_tile_factory, IActivationFactory_iface );

static HRESULT WINAPI stif_CreateScheduledTileNotification( IScheduledTileNotificationFactory *iface,
                                                            IXmlDocument *content, DateTime delivery_time,
                                                            IScheduledTileNotification **out )
{
    struct scheduled_tile *impl;
    if (!content) return E_INVALIDARG;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IScheduledTileNotification_iface.lpVtbl = &sched_tile_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    impl->content = content;
    IXmlDocument_AddRef( content );
    impl->delivery_time = delivery_time;
    *out = &impl->IScheduledTileNotification_iface;
    return S_OK;
}

static const IScheduledTileNotificationFactoryVtbl stif_factory_vtbl =
{
    stif_factory_QueryInterface, stif_factory_AddRef, stif_factory_Release,
    stif_factory_GetIids, stif_factory_GetRuntimeClassName, stif_factory_GetTrustLevel,
    stif_CreateScheduledTileNotification,
};

static struct sched_tile_factory sched_tile_factory_inst =
{
    { &stif_act_vtbl },
    { &stif_factory_vtbl },
    1
};

IActivationFactory *scheduled_tile_factory = &sched_tile_factory_inst.IActivationFactory_iface;

/*
 * TileUpdater (ITileUpdater, ITileUpdater2)
 */
struct tile_updater
{
    ITileUpdater ITileUpdater_iface;
    ITileUpdater2 ITileUpdater2_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    ITileNotification *current;
    IScheduledTileNotification **scheduled;
    UINT32 scheduled_count;
    UINT32 scheduled_cap;
};

static inline struct tile_updater *impl_from_ITileUpdater( ITileUpdater *iface )
{
    return CONTAINING_RECORD( iface, struct tile_updater, ITileUpdater_iface );
}

static HRESULT WINAPI tile_updater_QueryInterface( ITileUpdater *iface, REFIID iid, void **out )
{
    struct tile_updater *impl = impl_from_ITileUpdater( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITileUpdater ))
    {
        *out = &impl->ITileUpdater_iface;
        ITileUpdater_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ITileUpdater2 ))
    {
        *out = &impl->ITileUpdater2_iface;
        ITileUpdater2_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tile_updater_AddRef( ITileUpdater *iface )
{
    return InterlockedIncrement( &impl_from_ITileUpdater( iface )->ref );
}

static ULONG WINAPI tile_updater_Release( ITileUpdater *iface )
{
    struct tile_updater *impl = impl_from_ITileUpdater( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        if (impl->current) ITileNotification_Release( impl->current );
        for (i = 0; i < impl->scheduled_count; i++)
            IScheduledTileNotification_Release( impl->scheduled[i] );
        free( impl->scheduled );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI tile_updater_GetIids( ITileUpdater *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_ITileUpdater, IID_ITileUpdater2 };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}

static HRESULT WINAPI tile_updater_GetRuntimeClassName( ITileUpdater *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.TileUpdater";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI tile_updater_GetTrustLevel( ITileUpdater *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI tile_updater_Update( ITileUpdater *iface, ITileNotification *notification )
{
    struct tile_updater *impl = impl_from_ITileUpdater( iface );
    if (!notification) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    if (impl->current) ITileNotification_Release( impl->current );
    impl->current = notification;
    ITileNotification_AddRef( notification );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI tile_updater_Clear( ITileUpdater *iface )
{
    struct tile_updater *impl = impl_from_ITileUpdater( iface );
    EnterCriticalSection( &impl->cs );
    if (impl->current)
    {
        ITileNotification_Release( impl->current );
        impl->current = NULL;
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI tile_updater_EnableNotificationQueue( ITileUpdater *iface, boolean enable )
{
    return S_OK;
}

static HRESULT WINAPI tile_updater_get_Setting( ITileUpdater *iface, NotificationSetting *setting )
{
    if (!setting) return E_POINTER;
    *setting = NotificationSetting_Enabled;
    return S_OK;
}

static HRESULT WINAPI tile_updater_AddToSchedule( ITileUpdater *iface, IScheduledTileNotification *scheduled )
{
    struct tile_updater *impl = impl_from_ITileUpdater( iface );
    if (!scheduled) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    if (impl->scheduled_count == impl->scheduled_cap)
    {
        UINT32 nc = impl->scheduled_cap ? impl->scheduled_cap * 2 : 8;
        IScheduledTileNotification **ne = realloc( impl->scheduled, nc * sizeof(*ne) );
        if (!ne)
        {
            LeaveCriticalSection( &impl->cs );
            return E_OUTOFMEMORY;
        }
        impl->scheduled = ne;
        impl->scheduled_cap = nc;
    }
    impl->scheduled[impl->scheduled_count++] = scheduled;
    IScheduledTileNotification_AddRef( scheduled );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI tile_updater_RemoveFromSchedule( ITileUpdater *iface, IScheduledTileNotification *scheduled )
{
    struct tile_updater *impl = impl_from_ITileUpdater( iface );
    UINT32 i;
    if (!scheduled) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->scheduled_count; i++)
    {
        if (impl->scheduled[i] == scheduled)
        {
            IScheduledTileNotification_Release( impl->scheduled[i] );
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

static HRESULT WINAPI tile_updater_GetScheduledTileNotifications( ITileUpdater *iface,
                                                                  __FIVectorView_1_Windows__CUI__CNotifications__CScheduledTileNotification **out )
{
    struct tile_updater *impl = impl_from_ITileUpdater( iface );
    HRESULT hr;
    if (!out) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = wpnapps_create_vector_view_iface(
        &IID___FIVectorView_1_Windows__CUI__CNotifications__CScheduledTileNotification,
        &IID___FIIterable_1_Windows__CUI__CNotifications__CScheduledTileNotification,
        &IID___FIIterator_1_Windows__CUI__CNotifications__CScheduledTileNotification,
        L"Windows.Foundation.Collections.IVectorView`1<Windows.UI.Notifications.ScheduledTileNotification>",
        (IUnknown *const *)impl->scheduled, impl->scheduled_count, (void **)out );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI tile_updater_StartPeriodicUpdate( ITileUpdater *iface, IUriRuntimeClass *content,
                                                        PeriodicUpdateRecurrence interval )
{
    return S_OK;
}

static HRESULT WINAPI tile_updater_StartPeriodicUpdateAtTime( ITileUpdater *iface, IUriRuntimeClass *content,
                                                              DateTime start_time, PeriodicUpdateRecurrence interval )
{
    return S_OK;
}

static HRESULT WINAPI tile_updater_StopPeriodicUpdate( ITileUpdater *iface )
{
    return S_OK;
}

static HRESULT WINAPI tile_updater_StartPeriodicUpdateBatch( ITileUpdater *iface,
                                                             __FIIterable_1_Windows__CFoundation__CUri *contents,
                                                             PeriodicUpdateRecurrence interval )
{
    return S_OK;
}

static HRESULT WINAPI tile_updater_StartPeriodicUpdateBatchAtTime( ITileUpdater *iface,
                                                                   __FIIterable_1_Windows__CFoundation__CUri *contents,
                                                                   DateTime start_time, PeriodicUpdateRecurrence interval )
{
    return S_OK;
}

static const ITileUpdaterVtbl tile_updater_vtbl =
{
    tile_updater_QueryInterface, tile_updater_AddRef, tile_updater_Release,
    tile_updater_GetIids, tile_updater_GetRuntimeClassName, tile_updater_GetTrustLevel,
    tile_updater_Update, tile_updater_Clear, tile_updater_EnableNotificationQueue,
    tile_updater_get_Setting, tile_updater_AddToSchedule, tile_updater_RemoveFromSchedule,
    tile_updater_GetScheduledTileNotifications,
    tile_updater_StartPeriodicUpdate, tile_updater_StartPeriodicUpdateAtTime,
    tile_updater_StopPeriodicUpdate,
    tile_updater_StartPeriodicUpdateBatch, tile_updater_StartPeriodicUpdateBatchAtTime,
};

DEFINE_IINSPECTABLE( tile_updater2, ITileUpdater2, struct tile_updater, ITileUpdater_iface );

static HRESULT WINAPI tile_updater2_Enable150( ITileUpdater2 *iface, boolean enable ) { return S_OK; }
static HRESULT WINAPI tile_updater2_EnableWide( ITileUpdater2 *iface, boolean enable ) { return S_OK; }
static HRESULT WINAPI tile_updater2_Enable310( ITileUpdater2 *iface, boolean enable ) { return S_OK; }

static const ITileUpdater2Vtbl tile_updater2_vtbl =
{
    tile_updater2_QueryInterface, tile_updater2_AddRef, tile_updater2_Release,
    tile_updater2_GetIids, tile_updater2_GetRuntimeClassName, tile_updater2_GetTrustLevel,
    tile_updater2_Enable150, tile_updater2_EnableWide, tile_updater2_Enable310,
};

static HRESULT create_tile_updater( ITileUpdater **out )
{
    struct tile_updater *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITileUpdater_iface.lpVtbl = &tile_updater_vtbl;
    impl->ITileUpdater2_iface.lpVtbl = &tile_updater2_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    *out = &impl->ITileUpdater_iface;
    return S_OK;
}

/*
 * TileUpdateManagerForUser
 */
struct tile_manager_for_user
{
    ITileUpdateManagerForUser ITileUpdateManagerForUser_iface;
    LONG ref;
    IUser *user;
};

static inline struct tile_manager_for_user *impl_from_ITileUpdateManagerForUser( ITileUpdateManagerForUser *iface )
{
    return CONTAINING_RECORD( iface, struct tile_manager_for_user, ITileUpdateManagerForUser_iface );
}

static HRESULT WINAPI tile_mu_QueryInterface( ITileUpdateManagerForUser *iface, REFIID iid, void **out )
{
    struct tile_manager_for_user *impl = impl_from_ITileUpdateManagerForUser( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ITileUpdateManagerForUser ))
    {
        *out = &impl->ITileUpdateManagerForUser_iface;
        ITileUpdateManagerForUser_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI tile_mu_AddRef( ITileUpdateManagerForUser *iface )
{
    return InterlockedIncrement( &impl_from_ITileUpdateManagerForUser( iface )->ref );
}
static ULONG WINAPI tile_mu_Release( ITileUpdateManagerForUser *iface )
{
    struct tile_manager_for_user *impl = impl_from_ITileUpdateManagerForUser( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->user) IUser_Release( impl->user );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tile_mu_GetIids( ITileUpdateManagerForUser *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_ITileUpdateManagerForUser, 1, c, iids );
}
static HRESULT WINAPI tile_mu_GetRuntimeClassName( ITileUpdateManagerForUser *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.TileUpdateManagerForUser";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI tile_mu_GetTrustLevel( ITileUpdateManagerForUser *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI tile_mu_CreateForApp( ITileUpdateManagerForUser *iface, ITileUpdater **out )
{
    return create_tile_updater( out );
}
static HRESULT WINAPI tile_mu_CreateForAppWithId( ITileUpdateManagerForUser *iface, HSTRING app_id, ITileUpdater **out )
{
    return create_tile_updater( out );
}
static HRESULT WINAPI tile_mu_CreateForSecondaryTile( ITileUpdateManagerForUser *iface, HSTRING tile_id, ITileUpdater **out )
{
    return create_tile_updater( out );
}
static HRESULT WINAPI tile_mu_get_User( ITileUpdateManagerForUser *iface, IUser **value )
{
    struct tile_manager_for_user *impl = impl_from_ITileUpdateManagerForUser( iface );
    if (!value) return E_POINTER;
    *value = impl->user;
    if (*value) IUser_AddRef( *value );
    return S_OK;
}

static const ITileUpdateManagerForUserVtbl tile_mu_vtbl =
{
    tile_mu_QueryInterface, tile_mu_AddRef, tile_mu_Release,
    tile_mu_GetIids, tile_mu_GetRuntimeClassName, tile_mu_GetTrustLevel,
    tile_mu_CreateForApp, tile_mu_CreateForAppWithId, tile_mu_CreateForSecondaryTile, tile_mu_get_User,
};

/*
 * TileUpdateManager
 */
struct tile_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    ITileUpdateManagerStatics ITileUpdateManagerStatics_iface;
    ITileUpdateManagerStatics2 ITileUpdateManagerStatics2_iface;
    LONG ref;
};

static inline struct tile_manager_statics *tile_mgr_from_act( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct tile_manager_statics, IActivationFactory_iface );
}

static HRESULT WINAPI tile_mgr_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct tile_manager_statics *impl = tile_mgr_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ITileUpdateManagerStatics ))
    {
        *out = &impl->ITileUpdateManagerStatics_iface;
        ITileUpdateManagerStatics_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ITileUpdateManagerStatics2 ))
    {
        *out = &impl->ITileUpdateManagerStatics2_iface;
        ITileUpdateManagerStatics2_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI tile_mgr_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &tile_mgr_from_act( iface )->ref ); }
static ULONG WINAPI tile_mgr_Release( IActivationFactory *iface ) { return InterlockedDecrement( &tile_mgr_from_act( iface )->ref ); }
static HRESULT WINAPI tile_mgr_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_ITileUpdateManagerStatics, IID_ITileUpdateManagerStatics2 };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI tile_mgr_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.Notifications.TileUpdateManager";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI tile_mgr_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI tile_mgr_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl tile_mgr_act_vtbl =
{
    tile_mgr_QueryInterface, tile_mgr_AddRef, tile_mgr_Release,
    tile_mgr_GetIids, tile_mgr_GetRuntimeClassName, tile_mgr_GetTrustLevel,
    tile_mgr_ActivateInstance,
};

DEFINE_IINSPECTABLE( tile_mgr_statics, ITileUpdateManagerStatics, struct tile_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI tile_mgr_CreateForApp( ITileUpdateManagerStatics *iface, ITileUpdater **out )
{
    return create_tile_updater( out );
}

static HRESULT WINAPI tile_mgr_CreateForAppWithId( ITileUpdateManagerStatics *iface, HSTRING app_id, ITileUpdater **out )
{
    return create_tile_updater( out );
}

static HRESULT WINAPI tile_mgr_CreateForSecondaryTile( ITileUpdateManagerStatics *iface, HSTRING tile_id, ITileUpdater **out )
{
    return create_tile_updater( out );
}

static HRESULT WINAPI tile_mgr_GetTemplateContent( ITileUpdateManagerStatics *iface, TileTemplateType type, IXmlDocument **out )
{
    static const WCHAR fallback_xml[] =
        L"<tile><visual version=\"2\"><binding template=\"TileSquare150x150Text04\"><text id=\"1\"></text></binding></visual></tile>";

    if (!out) return E_POINTER;
    if ((UINT32)type > 79) return E_INVALIDARG;
    return wpnapps_create_xml_document( fallback_xml, out );
}

static const ITileUpdateManagerStaticsVtbl tile_mgr_statics_vtbl =
{
    tile_mgr_statics_QueryInterface, tile_mgr_statics_AddRef, tile_mgr_statics_Release,
    tile_mgr_statics_GetIids, tile_mgr_statics_GetRuntimeClassName, tile_mgr_statics_GetTrustLevel,
    tile_mgr_CreateForApp, tile_mgr_CreateForAppWithId, tile_mgr_CreateForSecondaryTile,
    tile_mgr_GetTemplateContent,
};

DEFINE_IINSPECTABLE( tile_mgr_statics2, ITileUpdateManagerStatics2, struct tile_manager_statics, IActivationFactory_iface );

static HRESULT WINAPI tile_mgr_statics2_GetForUser( ITileUpdateManagerStatics2 *iface, IUser *user,
                                                    ITileUpdateManagerForUser **out )
{
    struct tile_manager_for_user *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITileUpdateManagerForUser_iface.lpVtbl = &tile_mu_vtbl;
    impl->ref = 1;
    impl->user = user;
    if (user) IUser_AddRef( user );
    *out = &impl->ITileUpdateManagerForUser_iface;
    return S_OK;
}

static const ITileUpdateManagerStatics2Vtbl tile_mgr_statics2_vtbl =
{
    tile_mgr_statics2_QueryInterface, tile_mgr_statics2_AddRef, tile_mgr_statics2_Release,
    tile_mgr_statics2_GetIids, tile_mgr_statics2_GetRuntimeClassName, tile_mgr_statics2_GetTrustLevel,
    tile_mgr_statics2_GetForUser,
};

static struct tile_manager_statics tile_manager_statics_inst =
{
    { &tile_mgr_act_vtbl },
    { &tile_mgr_statics_vtbl },
    { &tile_mgr_statics2_vtbl },
    1
};

IActivationFactory *tile_manager_factory = &tile_manager_statics_inst.IActivationFactory_iface;
