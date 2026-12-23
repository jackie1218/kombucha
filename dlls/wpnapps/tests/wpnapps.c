/*
 * Copyright 2026 Vibhav Pant for CodeWeavers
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

#define COBJMACROS
#include <initguid.h>

#include <propvarutil.h>
#include <propkey.h>
#include <roapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wincrypt.h>
#include <winstring.h>
#include <winternl.h>

#include <notificationactivationcallback.h>
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Data_Xml_Dom
#define WIDL_using_Windows_UI_Notifications
#define WIDL_using_Windows_UI_StartScreen
#include <windows.foundation.h>
#include <windows.data.xml.dom.h>
#include <windows.ui.notifications.h>
#include <windows.ui.startscreen.h>

#include <wine/test.h>

static const IID IID_IReferenceTracker_test =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

static HRESULT (WINAPI *pSetCurrentProcessExplicitAppUserModelID)( const WCHAR * );

#define check_interface(iface, iid, exists) check_interface_( __LINE__, iface, iid, exists )
static void check_interface_( int line, void *iface, const IID *iid, BOOL exists )
{
    HRESULT hr, exp = exists ? S_OK : E_NOINTERFACE;
    IUnknown *obj = iface, *out;

    hr = IUnknown_QueryInterface( obj, iid, (void **)&out );
    ok_( __FILE__, line )( hr == exp, "got hr %#lx != %#lx\n", hr, exp );
    if (hr == S_OK) IUnknown_Release( out );
}

struct notification_callback
{
    INotificationActivationCallback iface;
    const WCHAR *aumid;
    LONG ref;
};

static inline struct notification_callback *impl_from_INotificationActivationCallback( INotificationActivationCallback *iface )
{
    return CONTAINING_RECORD( iface, struct notification_callback, iface );
}

static HRESULT WINAPI callback_QueryInterface( INotificationActivationCallback *iface, const IID *iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_INotificationActivationCallback ))
    {
        *out = iface;
        INotificationActivationCallback_AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI callback_AddRef( INotificationActivationCallback *iface )
{
    struct notification_callback *impl = impl_from_INotificationActivationCallback( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI callback_Release( INotificationActivationCallback *iface )
{
    struct notification_callback *impl = impl_from_INotificationActivationCallback( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI callback_Activate( INotificationActivationCallback *iface, const WCHAR *aumid, const WCHAR *args,
                                         const NOTIFICATION_USER_INPUT_DATA *data, ULONG count )
{
    struct notification_callback *impl = impl_from_INotificationActivationCallback( iface );

    ok( aumid && !wcscmp( aumid, impl->aumid ), "got aumid %s\n", debugstr_w( aumid ) );
    return S_OK;
}

static const INotificationActivationCallbackVtbl notification_callback_vtbl =
{
    /* IUnknown */
    callback_QueryInterface,
    callback_AddRef,
    callback_Release,
    /* INotificationActivationCallback */
    callback_Activate
};

struct notification_callback_factory
{
    IClassFactory iface;
    const WCHAR *aumid;
    LONG ref;
};

static inline struct notification_callback_factory *impl_from_IClassFactory( IClassFactory *iface )
{
    return CONTAINING_RECORD( iface, struct notification_callback_factory, iface );
}

static HRESULT WINAPI factory_QueryInterface( IClassFactory *iface, const IID *iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IClassFactory ))
    {
        *out = iface;
        IClassFactory_AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IClassFactory *iface )
{
    struct notification_callback_factory *impl = impl_from_IClassFactory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI factory_Release( IClassFactory *iface )
{
    struct notification_callback_factory *impl = impl_from_IClassFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI factory_CreateInstance( IClassFactory *iface, IUnknown *outer, const IID *iid, void **out )
{
    struct notification_callback_factory *impl = impl_from_IClassFactory( iface );
    struct notification_callback *cb_impl;
    HRESULT hr;

    if (outer) return CLASS_E_NOAGGREGATION;
    if (!((cb_impl = calloc( 1, sizeof(*cb_impl) )))) return E_OUTOFMEMORY;

    cb_impl->iface.lpVtbl = &notification_callback_vtbl;
    cb_impl->aumid = impl->aumid;
    cb_impl->ref = 1;
    hr = INotificationActivationCallback_QueryInterface( &cb_impl->iface, iid, out );
    INotificationActivationCallback_Release( &cb_impl->iface );
    return hr;
}

static HRESULT WINAPI factory_LockServer( IClassFactory *iface, BOOL lock )
{
    return S_OK;
}

static const IClassFactoryVtbl class_factory_vtbl =
{
    /* IUnknown */
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IClassFactory */
    factory_CreateInstance,
    factory_LockServer,
};

static void string_to_guid( int line, const WCHAR *str, GUID *out )
{
    HCRYPTPROV hprov;
    HCRYPTHASH hash;
    BYTE buf[32];
    DWORD len = ARRAY_SIZE( buf );
    BOOL ret;

    ret = CryptAcquireContextW( &hprov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT );
    ok_( __FILE__, line )( ret, "CryptAcquireContextW failed: %lu\n", GetLastError() );
    ret = CryptCreateHash( hprov, CALG_SHA_256, 0, 0, &hash );
    ok_( __FILE__, line )( ret, "CryptCreateHash failed: %lu\n", GetLastError() );
    ret = CryptHashData( hash, (const BYTE *)str, wcslen( str ), 0 );
    ok_( __FILE__, line )( ret, "CryptHashData failed: %lu\n", GetLastError() );
    ret = CryptGetHashParam( hash, HP_HASHVAL, buf, &len, 0 );
    ok_( __FILE__, line )( ret, "CryptGetHashParam failed: %lu\n", GetLastError() );
    CryptDestroyHash( hash );
    CryptReleaseContext( hprov, 0 );
    memcpy( out, buf, sizeof( *out ) );
}

static WCHAR *aumid_get_clsid_reg_key( int line, const WCHAR *aumid )
{
    static const WCHAR *fmt = L"Software\\Classes\\CLSID\\%s\\LocalServer32";
    WCHAR *key, clsid_str[39];
    CLSID clsid;
    int size;

    string_to_guid( line, aumid, &clsid );
    StringFromGUID2( &clsid, clsid_str, ARRAY_SIZE( clsid_str ) );
    size = _scwprintf( fmt, clsid_str ) + 1;
    key = calloc( size, sizeof(WCHAR) );
    ok_( __FILE__, line )( !!key, "got key %p\n", key );
    _snwprintf( key, size, fmt, clsid_str );
    return key;
}

static WCHAR *aumid_get_reg_key( int line, const WCHAR *aumid )
{
    static const WCHAR *fmt = L"Software\\Classes\\AppUserModelId\\%s";
    WCHAR *key;
    int size;

    size = _scwprintf( fmt, aumid ) + 1;
    key = calloc( size, sizeof(WCHAR) );
    ok_( __FILE__, line )( !!key, "got key %p\n", key );
    _snwprintf( key, size, fmt, aumid );
    return key;
}

static WCHAR *aumid_get_shortcut_path( int line, const WCHAR *aumid )
{
    static const WCHAR *fmt = L"%s\\%s.lnk";
    WCHAR *programs_path, *lnk_path;
    HRESULT hr;
    int size;

    hr = SHGetKnownFolderPath(&FOLDERID_Programs, 0, NULL, &programs_path);
    ok_( __FILE__, line )( hr == S_OK, "got hr %#lx\n", hr );
    size = _scwprintf( fmt, programs_path, aumid ) + 1;
    lnk_path = calloc( size, sizeof(WCHAR) );
    ok_( __FILE__, line )( !!lnk_path, "got lnk_path %p\n", lnk_path );
    _snwprintf( lnk_path, size, fmt, programs_path, aumid );
    CoTaskMemFree( programs_path );
    return lnk_path;
}

static void aumid_register_notification_callback( const WCHAR *aumid, DWORD *registration )
{
    WCHAR path[MAX_PATH + 1], *launch, *key, clsid_str[39], *shortcut_path;
    struct notification_callback_factory *factory_impl;
    IPropertyStore *store;
    IPersistFile *file;
    IShellLinkW *link;
    PROPVARIANT prop;
    CLSID clsid;
    HRESULT hr;
    size_t len;
    DWORD ret;

    if (!pSetCurrentProcessExplicitAppUserModelID)
    {
        win_skip( "SetCurrentProcessExplicitAppUserModelID is not available\n" );
        return;
    }

    hr = pSetCurrentProcessExplicitAppUserModelID( aumid );
    ok( hr == S_OK, "got hr %#lx\n", hr );

    factory_impl = calloc( 1, sizeof(*factory_impl) );
    ok( !!factory_impl, "got impl %p\n", factory_impl );
    factory_impl->iface.lpVtbl = &class_factory_vtbl;
    factory_impl->aumid = aumid;
    factory_impl->ref = 1;

    string_to_guid( __LINE__, aumid, &clsid );
    hr = CoRegisterClassObject( &clsid, (IUnknown *)&factory_impl->iface, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, registration );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    IClassFactory_Release( &factory_impl->iface );

    GetModuleFileNameW( NULL, path, ARRAY_SIZE( path ) );
    len = _snwprintf( NULL, 0, L"\"%s\" wpnapps -toast", path );
    launch = calloc( len + 1, sizeof( WCHAR ) );
    ok( !!launch, "got launch %p\n", launch );
    _snwprintf( launch, len, L"\"%s\" wpnapps -toast", path );

    hr = CoCreateInstance( &CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = IShellLinkW_SetPath( link, path );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = IShellLinkW_QueryInterface( link, &IID_IPropertyStore, (void **)&store );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    IShellLinkW_Release( link );
    V_VT(&prop) = VT_LPWSTR;
    prop.pwszVal = (WCHAR *)aumid;
    hr = IPropertyStore_SetValue( store, &PKEY_AppUserModel_ID, &prop );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    V_VT(&prop) = VT_CLSID;
    prop.puuid = &clsid;
    hr = IPropertyStore_SetValue( store, &PKEY_AppUserModel_ToastActivatorCLSID, &prop );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = IPropertyStore_QueryInterface( store, &IID_IPersistFile, (void **)&file );
    ok( hr == S_OK, "got hr %#lx\n", hr);
    IPropertyStore_Release( store );

    shortcut_path = aumid_get_shortcut_path( __LINE__, aumid );
    hr = IPersistFile_Save( file, shortcut_path, TRUE );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    free( shortcut_path );

    key = aumid_get_clsid_reg_key( __LINE__, aumid );
    ret = RegSetKeyValueW( HKEY_CURRENT_USER, key, NULL, REG_SZ, launch, (wcslen( launch ) + 1) * sizeof(WCHAR) );
    ok( !ret, "got ret %lu\n", ret );
    free( key );
    free( launch );

    StringFromGUID2( &clsid, clsid_str, ARRAY_SIZE( clsid_str ) );
    key = aumid_get_reg_key( __LINE__, aumid );
    ret = RegSetKeyValueW( HKEY_CURRENT_USER, key, L"CustomActivator", REG_SZ, clsid_str, ( wcslen( clsid_str ) + 1 ) * sizeof( WCHAR ) );
    ok( !ret, "got ret %lu\n", ret );
    ret = RegSetKeyValueW( HKEY_CURRENT_USER, key, L"DisplayName", REG_SZ, aumid, (wcslen( aumid ) + 1) * sizeof(WCHAR) );
    free( key );
}

static void aumid_cleanup_notification_callback( const WCHAR *aumid, DWORD registration )
{
    CLSID clsid;
    LSTATUS ret = 0;
    WCHAR *key, *path;
    HRESULT hr;
    BOOL success;

    if (!pSetCurrentProcessExplicitAppUserModelID)
    {
        win_skip( "SetCurrentProcessExplicitAppUserModelID is not available\n" );
        return;
    }

    string_to_guid( __LINE__, aumid, &clsid );
    hr = CoRevokeClassObject( registration );
    ok( hr == S_OK, "got hr %#lx\n", hr );

    path = aumid_get_shortcut_path( __LINE__, aumid );
    success = DeleteFileW( path );
    ok( success, "DeleteFileW failed: %lu\n", GetLastError() );

    key = aumid_get_clsid_reg_key( __LINE__, aumid );
    ret = RegDeleteTreeW( HKEY_CURRENT_USER, key );
    ok( !ret, "got ret %lu\n", ret );
    free( key );

    key = aumid_get_reg_key( __LINE__, aumid );
    ret = RegDeleteTreeW( HKEY_CURRENT_USER, key );
    ok( !ret, "got ret %lu\n", ret );
    free( key );
}

static void test_ToastNotificationManager( const WCHAR *aumid )
{
    static const WCHAR *class_name_manager = RuntimeClass_Windows_UI_Notifications_ToastNotificationManager;
    static const WCHAR *class_name_notif = RuntimeClass_Windows_UI_Notifications_ToastNotification;
    static const WCHAR *notification_text = L"\u25B2";

    IToastNotificationManagerStatics *statics;
    IToastNotificationFactory *notif_factory;
    IActivationFactory *factory;
    IToastNotification *notif;
    IToastNotifier *notifier;
    IXmlNodeSerializer *ser;
    IXmlDocument *notif_xml;
    HSTRING_HEADER str_hdr;
    IXmlNodeList *nodes;
    IXmlNode *node;
    UINT32 len = 0;
    HSTRING str;
    HRESULT hr;

    if (!pSetCurrentProcessExplicitAppUserModelID)
    {
        win_skip( "SetCurrentProcessExplicitAppUserModelID is not available\n" );
        return;
    }

    WindowsCreateStringReference( class_name_manager, wcslen( class_name_manager ), &str_hdr, &str );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        todo_wine win_skip( "%s runtimeclass not registered\n", debugstr_w( class_name_manager ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IToastNotificationManagerStatics, (void **)&statics );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    IActivationFactory_Release( factory );

    WindowsCreateStringReference( class_name_notif, wcslen( class_name_notif ), &str_hdr, &str );
    hr = RoGetActivationFactory( str, &IID_IToastNotificationFactory, (void **)&notif_factory );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        skip( "%s runtimeclass not registered\n", debugstr_w( class_name_notif ) );
        return;
    }

    WindowsCreateStringReference( aumid, wcslen( aumid ), &str_hdr, &str );
    hr = IToastNotificationManagerStatics_CreateToastNotifierWithId( statics, str, &notifier );
    ok(hr == S_OK, "got hr %#lx\n", hr );

    check_interface( notifier, &IID_IUnknown, TRUE );
    check_interface( notifier, &IID_IInspectable, TRUE );
    check_interface( notifier, &IID_IAgileObject, FALSE );

    hr = IToastNotificationManagerStatics_GetTemplateContent( statics, ToastTemplateType_ToastText01, &notif_xml );
    todo_wine ok( hr == S_OK, "got hr %#lx\n", hr );
    if (FAILED(hr))
    {
        skip( "GetTemplateContent failed\n" );
        IToastNotifier_Release( notifier );
        goto done;
    }

    todo_wine check_interface( notif_xml, &IID_IUnknown, TRUE );
    todo_wine check_interface( notif_xml, &IID_IInspectable, TRUE );
    todo_wine check_interface( notif_xml, &IID_IAgileObject, TRUE );

    WindowsCreateStringReference( L"text", wcslen( L"text" ), &str_hdr, &str );
    hr = IXmlDocument_GetElementsByTagName( notif_xml, str, &nodes );
    todo_wine ok( hr == S_OK, "got hr %#lx\n", hr );

    hr = IXmlNodeList_get_Length( nodes, &len );
    todo_wine ok( len == 1, "got len %I32u\n", len );
    hr = IXmlNodeList_Item( nodes, 0, &node );
    todo_wine ok( hr == S_OK, "got hr %#lx\n", hr );
    IXmlNodeList_Release( nodes );

    hr = IXmlNode_get_NodeName( node, &str );
    todo_wine ok( !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"text" ), "got str %s\n", debugstr_hstring( str ) );
    hr = IXmlNode_QueryInterface( node, &IID_IXmlNodeSerializer, (void **)&ser );
    todo_wine ok( hr == S_OK, "got hr %#lx\n", hr );
    IXmlNode_Release( node );

    WindowsCreateStringReference( notification_text, wcslen( notification_text ), &str_hdr, &str );
    hr = IXmlNodeSerializer_put_InnerText( ser, str );
    todo_wine ok( hr == S_OK, "got hr %#lx\n", hr );
    IXmlNodeSerializer_Release( ser );

    hr = IToastNotificationFactory_CreateToastNotification( notif_factory, notif_xml, &notif );
    todo_wine ok( hr == S_OK, "got hr %#lx\n", hr );
    IXmlDocument_Release( notif_xml );
    hr = IToastNotifier_Show( notifier, notif );
    todo_wine ok( hr == S_OK, "got hr %#lx\n", hr );
    IToastNotification_Release( notif );
    IToastNotifier_Release( notifier );

done:
    IToastNotificationFactory_Release( notif_factory );
    IToastNotificationManagerStatics_Release( statics );
}

static void test_notifications_and_startscreen( void )
{
    IActivationFactory *factory = NULL;
    IBadgeUpdateManagerStatics *badge_statics = NULL;
    IBadgeUpdater *badge_updater = NULL;
    ITileUpdateManagerStatics *tile_statics = NULL;
    ITileUpdater *tile_updater = NULL;
    IStartScreenManagerStatics *ss_statics = NULL;
    IStartScreenManager *ss_mgr = NULL;
    IStartScreenManager2 *ss_mgr2 = NULL;
    ISecondaryTileFactory *st_factory = NULL;
    ISecondaryTileStatics *st_statics = NULL;
    ISecondaryTile *tile = NULL;
    IInspectable *insp = NULL;
    INotificationData *ndata = NULL;
    __FIMap_2_HSTRING_HSTRING *values = NULL;
    __FIAsyncOperation_1_boolean *op_bool = NULL;
    HSTRING_HEADER hdr;
    HSTRING str, key, val;
    boolean bval = FALSE, replaced = FALSE;
    UINT32 seq = 0, size = 0;
    HRESULT hr;

    /* NotificationData */
    WindowsCreateStringReference( RuntimeClass_Windows_UI_Notifications_NotificationData,
                                  wcslen( RuntimeClass_Windows_UI_Notifications_NotificationData ), &hdr, &str );
    hr = RoActivateInstance( str, &insp );
    ok( hr == S_OK, "RoActivateInstance(NotificationData) hr %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        check_interface( insp, &IID_IReferenceTracker_test, FALSE );
        hr = IInspectable_QueryInterface( insp, &IID_INotificationData, (void **)&ndata );
        ok( hr == S_OK, "QI INotificationData hr %#lx\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = INotificationData_put_SequenceNumber( ndata, 42 );
            ok( hr == S_OK, "put_SequenceNumber hr %#lx\n", hr );
            hr = INotificationData_get_SequenceNumber( ndata, &seq );
            ok( hr == S_OK && seq == 42, "got seq %u hr %#lx\n", seq, hr );

            hr = INotificationData_get_Values( ndata, &values );
            ok( hr == S_OK && values != NULL, "get_Values hr %#lx\n", hr );
            if (SUCCEEDED(hr) && values)
            {
                WindowsCreateString( L"progress", 8, &key );
                WindowsCreateString( L"0.5", 3, &val );
                hr = __FIMap_2_HSTRING_HSTRING_Insert( values, key, val, &replaced );
                ok( hr == S_OK && !replaced, "Insert hr %#lx replaced %d\n", hr, replaced );
                hr = __FIMap_2_HSTRING_HSTRING_get_Size( values, &size );
                ok( hr == S_OK && size == 1, "get_Size %u hr %#lx\n", size, hr );
                WindowsDeleteString( key );
                WindowsDeleteString( val );
                __FIMap_2_HSTRING_HSTRING_Release( values );
            }
            INotificationData_Release( ndata );
        }
        IInspectable_Release( insp );
    }

    /* BadgeUpdateManager */
    WindowsCreateStringReference( RuntimeClass_Windows_UI_Notifications_BadgeUpdateManager,
                                  wcslen( RuntimeClass_Windows_UI_Notifications_BadgeUpdateManager ), &hdr, &str );
    hr = RoGetActivationFactory( str, &IID_IBadgeUpdateManagerStatics, (void **)&badge_statics );
    ok( hr == S_OK, "BadgeUpdateManager factory hr %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        check_interface( badge_statics, &IID_IReferenceTracker_test, FALSE );
        hr = IBadgeUpdateManagerStatics_CreateBadgeUpdaterForApplication( badge_statics, &badge_updater );
        ok( hr == S_OK && badge_updater != NULL, "CreateBadgeUpdaterForApplication hr %#lx\n", hr );
        if (SUCCEEDED(hr) && badge_updater)
        {
            check_interface( badge_updater, &IID_IReferenceTracker_test, FALSE );
            hr = IBadgeUpdater_Clear( badge_updater );
            ok( hr == S_OK, "BadgeUpdater::Clear hr %#lx\n", hr );
            IBadgeUpdater_Release( badge_updater );
        }
        IBadgeUpdateManagerStatics_Release( badge_statics );
    }

    /* TileUpdateManager */
    WindowsCreateStringReference( RuntimeClass_Windows_UI_Notifications_TileUpdateManager,
                                  wcslen( RuntimeClass_Windows_UI_Notifications_TileUpdateManager ), &hdr, &str );
    hr = RoGetActivationFactory( str, &IID_ITileUpdateManagerStatics, (void **)&tile_statics );
    ok( hr == S_OK, "TileUpdateManager factory hr %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        check_interface( tile_statics, &IID_IReferenceTracker_test, FALSE );
        hr = ITileUpdateManagerStatics_CreateTileUpdaterForApplication( tile_statics, &tile_updater );
        ok( hr == S_OK && tile_updater != NULL, "CreateTileUpdaterForApplication hr %#lx\n", hr );
        if (SUCCEEDED(hr) && tile_updater)
        {
            NotificationSetting setting = NotificationSetting_DisabledForUser;
            check_interface( tile_updater, &IID_IReferenceTracker_test, FALSE );
            hr = ITileUpdater_get_Setting( tile_updater, &setting );
            ok( hr == S_OK && setting == NotificationSetting_Enabled, "got setting %d hr %#lx\n", setting, hr );
            ITileUpdater_Release( tile_updater );
        }
        ITileUpdateManagerStatics_Release( tile_statics );
    }

    /* StartScreenManager & SecondaryTile */
    WindowsCreateStringReference( RuntimeClass_Windows_UI_StartScreen_StartScreenManager,
                                  wcslen( RuntimeClass_Windows_UI_StartScreen_StartScreenManager ), &hdr, &str );
    hr = RoGetActivationFactory( str, &IID_IStartScreenManagerStatics, (void **)&ss_statics );
    ok( hr == S_OK, "StartScreenManager factory hr %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        check_interface( ss_statics, &IID_IReferenceTracker_test, FALSE );
        hr = IStartScreenManagerStatics_GetDefault( ss_statics, &ss_mgr );
        ok( hr == S_OK && ss_mgr != NULL, "GetDefault hr %#lx\n", hr );
        if (SUCCEEDED(hr) && ss_mgr)
        {
            check_interface( ss_mgr, &IID_IReferenceTracker_test, FALSE );
            hr = IStartScreenManager_SupportsAppListEntry( ss_mgr, NULL, &bval );
            ok( hr == S_OK && bval, "SupportsAppListEntry hr %#lx bval %d\n", hr, bval );

            hr = IStartScreenManager_QueryInterface( ss_mgr, &IID_IStartScreenManager2, (void **)&ss_mgr2 );
            ok( hr == S_OK && ss_mgr2 != NULL, "QI IStartScreenManager2 hr %#lx\n", hr );
            if (SUCCEEDED(hr) && ss_mgr2)
            {
                WindowsCreateString( L"TestTile1", 9, &key );
                hr = IStartScreenManager2_ContainsSecondaryTileAsync( ss_mgr2, key, &op_bool );
                ok( hr == S_OK && op_bool != NULL, "ContainsSecondaryTileAsync hr %#lx\n", hr );
                if (SUCCEEDED(hr) && op_bool)
                {
                    hr = __FIAsyncOperation_1_boolean_GetResults( op_bool, &bval );
                    ok( hr == S_OK && !bval, "expected FALSE, got %d hr %#lx\n", bval, hr );
                    __FIAsyncOperation_1_boolean_Release( op_bool );
                }
                WindowsDeleteString( key );
                IStartScreenManager2_Release( ss_mgr2 );
            }
            IStartScreenManager_Release( ss_mgr );
        }
        IStartScreenManagerStatics_Release( ss_statics );
    }

    WindowsCreateStringReference( RuntimeClass_Windows_UI_StartScreen_SecondaryTile,
                                  wcslen( RuntimeClass_Windows_UI_StartScreen_SecondaryTile ), &hdr, &str );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    ok( hr == S_OK, "SecondaryTile factory hr %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IActivationFactory_QueryInterface( factory, &IID_ISecondaryTileFactory, (void **)&st_factory );
        ok( hr == S_OK, "QI ISecondaryTileFactory hr %#lx\n", hr );
        hr = IActivationFactory_QueryInterface( factory, &IID_ISecondaryTileStatics, (void **)&st_statics );
        ok( hr == S_OK, "QI ISecondaryTileStatics hr %#lx\n", hr );
        if (st_factory && st_statics)
        {
            WindowsCreateString( L"TestTile1", 9, &key );
            hr = ISecondaryTileFactory_CreateWithId( st_factory, key, &tile );
            ok( hr == S_OK && tile != NULL, "CreateWithId hr %#lx\n", hr );
            if (tile)
            {
                check_interface( tile, &IID_IReferenceTracker_test, FALSE );
                hr = ISecondaryTile_RequestCreateAsync( tile, &op_bool );
                ok( hr == S_OK && op_bool != NULL, "RequestCreateAsync hr %#lx\n", hr );
                if (op_bool) __FIAsyncOperation_1_boolean_Release( op_bool );

                hr = ISecondaryTileStatics_Exists( st_statics, key, &bval );
                ok( hr == S_OK && bval, "Exists expected TRUE, got %d hr %#lx\n", bval, hr );

                hr = ISecondaryTile_RequestDeleteAsync( tile, &op_bool );
                ok( hr == S_OK && op_bool != NULL, "RequestDeleteAsync hr %#lx\n", hr );
                if (op_bool) __FIAsyncOperation_1_boolean_Release( op_bool );

                hr = ISecondaryTileStatics_Exists( st_statics, key, &bval );
                ok( hr == S_OK && !bval, "Exists after delete expected FALSE, got %d hr %#lx\n", bval, hr );
                ISecondaryTile_Release( tile );
            }
            WindowsDeleteString( key );
        }
        if (st_factory) ISecondaryTileFactory_Release( st_factory );
        if (st_statics) ISecondaryTileStatics_Release( st_statics );
        IActivationFactory_Release( factory );
    }
}

START_TEST(wpnapps)
{
    static const WCHAR *aumid = L"WineHQ.Wine.Test.WpnApps";
    DWORD registration;
    HMODULE hshcore;
    HRESULT hr;
    int argc;

    CommandLineToArgvW(GetCommandLineW(), &argc);

    hshcore = LoadLibraryA( "shcore.dll" );
    if (!hshcore)
    {
        win_skip( "shcore.dll is not available\n" );
        return;
    }

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    pSetCurrentProcessExplicitAppUserModelID = (void *)GetProcAddress( hshcore, "SetCurrentProcessExplicitAppUserModelID" );

    aumid_register_notification_callback( aumid, &registration );
    test_ToastNotificationManager( aumid );
    test_notifications_and_startscreen();
    aumid_cleanup_notification_callback( aumid, registration );

    RoUninitialize();
}
