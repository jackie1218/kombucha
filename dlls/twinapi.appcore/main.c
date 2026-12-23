/*
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#include "initguid.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(twinapi);

struct app_notification_reg
{
    struct list entry;
    void *routine;
    void *context;
};

static SRWLOCK app_notif_lock = SRWLOCK_INIT;
static struct list app_state_regs = LIST_INIT( app_state_regs );
static struct list app_constrained_regs = LIST_INIT( app_constrained_regs );

/***********************************************************************
 *           RegisterAppConstrainedChangeNotification (twinapi.appcore.@)
 */
ULONG WINAPI RegisterAppConstrainedChangeNotification( PAPPCONSTRAIN_CHANGE_ROUTINE routine, void *context, PAPPCONSTRAIN_REGISTRATION *reg )
{
    struct app_notification_reg *entry;

    TRACE( "routine %p, context %p, reg %p.\n", routine, context, reg );
    if (!routine || !reg) return ERROR_INVALID_PARAMETER;
    *reg = NULL;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return ERROR_NOT_ENOUGH_MEMORY;
    entry->routine = (void *)routine;
    entry->context = context;

    AcquireSRWLockExclusive( &app_notif_lock );
    list_add_tail( &app_constrained_regs, &entry->entry );
    ReleaseSRWLockExclusive( &app_notif_lock );

    *reg = (PAPPCONSTRAIN_REGISTRATION)entry;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           RegisterAppStateChangeNotification (twinapi.appcore.@)
 */
ULONG WINAPI RegisterAppStateChangeNotification( PAPPSTATE_CHANGE_ROUTINE routine, void *context, PAPPSTATE_REGISTRATION *reg )
{
    struct app_notification_reg *entry;

    TRACE( "routine %p, context %p, reg %p.\n", routine, context, reg );
    if (!routine || !reg) return ERROR_INVALID_PARAMETER;
    *reg = NULL;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return ERROR_NOT_ENOUGH_MEMORY;
    entry->routine = (void *)routine;
    entry->context = context;

    AcquireSRWLockExclusive( &app_notif_lock );
    list_add_tail( &app_state_regs, &entry->entry );
    ReleaseSRWLockExclusive( &app_notif_lock );

    *reg = (PAPPSTATE_REGISTRATION)entry;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           UnregisterAppConstrainedChangeNotification (twinapi.appcore.@)
 */
void WINAPI UnregisterAppConstrainedChangeNotification( PAPPCONSTRAIN_REGISTRATION reg )
{
    struct app_notification_reg *e, *found = NULL;

    TRACE( "reg %p.\n", reg );
    if (!reg) return;

    AcquireSRWLockExclusive( &app_notif_lock );
    LIST_FOR_EACH_ENTRY( e, &app_constrained_regs, struct app_notification_reg, entry )
    {
        if (e == (struct app_notification_reg *)reg)
        {
            list_remove( &e->entry );
            found = e;
            break;
        }
    }
    ReleaseSRWLockExclusive( &app_notif_lock );
    free( found );
}

/***********************************************************************
 *           UnregisterAppStateChangeNotification (twinapi.appcore.@)
 */
void WINAPI UnregisterAppStateChangeNotification( PAPPSTATE_REGISTRATION reg )
{
    struct app_notification_reg *e, *found = NULL;

    TRACE( "reg %p.\n", reg );
    if (!reg) return;

    AcquireSRWLockExclusive( &app_notif_lock );
    LIST_FOR_EACH_ENTRY( e, &app_state_regs, struct app_notification_reg, entry )
    {
        if (e == (struct app_notification_reg *)reg)
        {
            list_remove( &e->entry );
            found = e;
            break;
        }
    }
    ReleaseSRWLockExclusive( &app_notif_lock );
    free( found );
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p.\n", debugstr_hstring(classid), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!wcscmp( buffer, RuntimeClass_Windows_Security_ExchangeActiveSyncProvisioning_EasClientDeviceInformation ))
        IActivationFactory_QueryInterface( client_device_information_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_System_Profile_AnalyticsInfo ))
        IActivationFactory_QueryInterface( analytics_info_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_System_UserProfile_AdvertisingManager ))
        IActivationFactory_QueryInterface( advertising_manager_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_ViewManagement_ApplicationView ))
        IActivationFactory_QueryInterface( application_view_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_ViewManagement_ApplicationViewSwitcher ))
        IActivationFactory_QueryInterface( application_view_switcher_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_Core_CoreApplication ))
        IActivationFactory_QueryInterface( core_application_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager ))
        IActivationFactory_QueryInterface( data_transfer_manager_statics_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareUIOptions ))
        IActivationFactory_QueryInterface( share_ui_options_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_ShareProvider ))
        IActivationFactory_QueryInterface( share_provider_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityChannel ))
        IActivationFactory_QueryInterface( user_activity_channel_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_UserActivities_UserActivityRequestManager ))
        IActivationFactory_QueryInterface( user_activity_request_manager_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_Preview_Holographic_HolographicApplicationPreview ))
        IActivationFactory_QueryInterface( holographic_application_preview_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.StartScreen.JumpList" ))
        IActivationFactory_QueryInterface( jumplist_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.StartScreen.JumpListItem" ))
        IActivationFactory_QueryInterface( jumplist_item_factory, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        if (!core_application_tls_init()) return FALSE;
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved) core_application_tls_free();
        break;
    }
    return TRUE;
}
