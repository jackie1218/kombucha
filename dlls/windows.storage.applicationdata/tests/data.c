/*
 * Copyright (C) 2023 Mohamad Al-Jaf
 * Copyright 2026 Wine Project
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
#include "initguid.h"
#include <stdarg.h>
#include <stdio.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"

#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage
#include "windows.storage.h"

#include "wine/test.h"

#define check_interface( obj, iid ) check_interface_( __LINE__, obj, iid )
static void check_interface_( unsigned int line, void *obj, const IID *iid )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    if (SUCCEEDED(hr)) IUnknown_Release( unk );
}

static HSTRING make_hstr( const WCHAR *s )
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString( s, wcslen( s ), &h );
    ok( hr == S_OK, "WindowsCreateString failed %#lx\n", hr );
    return h;
}

/* AsyncAction completion waiter */
struct action_waiter
{
    IAsyncActionCompletedHandler iface;
    LONG ref;
    HANDLE event;
    AsyncStatus status;
};

static HRESULT WINAPI aw_QueryInterface( IAsyncActionCompletedHandler *iface, REFIID iid, void **out )
{
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IAsyncActionCompletedHandler ))
    {
        *out = iface;
        IAsyncActionCompletedHandler_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI aw_AddRef( IAsyncActionCompletedHandler *iface )
{
    struct action_waiter *impl = CONTAINING_RECORD( iface, struct action_waiter, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI aw_Release( IAsyncActionCompletedHandler *iface )
{
    struct action_waiter *impl = CONTAINING_RECORD( iface, struct action_waiter, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        CloseHandle( impl->event );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI aw_Invoke( IAsyncActionCompletedHandler *iface, IAsyncAction *action, AsyncStatus status )
{
    struct action_waiter *impl = CONTAINING_RECORD( iface, struct action_waiter, iface );
    impl->status = status;
    SetEvent( impl->event );
    return S_OK;
}

static const IAsyncActionCompletedHandlerVtbl aw_vtbl =
{
    aw_QueryInterface, aw_AddRef, aw_Release, aw_Invoke,
};

static HRESULT await_action( IAsyncAction *action )
{
    struct action_waiter *w = calloc( 1, sizeof(*w) );
    HRESULT hr;

    w->iface.lpVtbl = &aw_vtbl;
    w->ref = 1;
    w->event = CreateEventW( NULL, TRUE, FALSE, NULL );
    hr = IAsyncAction_put_Completed( action, &w->iface );
    ok( hr == S_OK, "put_Completed failed %#lx\n", hr );
    ok( WaitForSingleObject( w->event, 5000 ) == WAIT_OBJECT_0, "action timed out\n" );
    hr = IAsyncAction_GetResults( action );
    IAsyncActionCompletedHandler_Release( &w->iface );
    return hr;
}

/* DataChanged event handler */
struct data_changed_handler
{
    ITypedEventHandler_ApplicationData_IInspectable iface;
    LONG ref;
    LONG count;
};

static HRESULT WINAPI dch_QueryInterface( ITypedEventHandler_ApplicationData_IInspectable *iface, REFIID iid, void **out )
{
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_ITypedEventHandler_ApplicationData_IInspectable ))
    {
        *out = iface;
        ITypedEventHandler_ApplicationData_IInspectable_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dch_AddRef( ITypedEventHandler_ApplicationData_IInspectable *iface )
{
    struct data_changed_handler *impl = CONTAINING_RECORD( iface, struct data_changed_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI dch_Release( ITypedEventHandler_ApplicationData_IInspectable *iface )
{
    struct data_changed_handler *impl = CONTAINING_RECORD( iface, struct data_changed_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI dch_Invoke( ITypedEventHandler_ApplicationData_IInspectable *iface,
        IApplicationData *sender, IInspectable *args )
{
    struct data_changed_handler *impl = CONTAINING_RECORD( iface, struct data_changed_handler, iface );
    ok( sender != NULL, "expected non-NULL sender\n" );
    InterlockedIncrement( &impl->count );
    return S_OK;
}

static const ITypedEventHandler_ApplicationData_IInspectableVtbl dch_vtbl =
{
    dch_QueryInterface, dch_AddRef, dch_Release, dch_Invoke,
};

/* MapChanged event handler */
struct map_changed_handler
{
    IMapChangedEventHandler_HSTRING_IInspectable iface;
    LONG ref;
    LONG count;
    CollectionChange last_change;
    WCHAR last_key[64];
};

static HRESULT WINAPI mch_QueryInterface( IMapChangedEventHandler_HSTRING_IInspectable *iface, REFIID iid, void **out )
{
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IMapChangedEventHandler_HSTRING_IInspectable ))
    {
        *out = iface;
        IMapChangedEventHandler_HSTRING_IInspectable_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mch_AddRef( IMapChangedEventHandler_HSTRING_IInspectable *iface )
{
    struct map_changed_handler *impl = CONTAINING_RECORD( iface, struct map_changed_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI mch_Release( IMapChangedEventHandler_HSTRING_IInspectable *iface )
{
    struct map_changed_handler *impl = CONTAINING_RECORD( iface, struct map_changed_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI mch_Invoke( IMapChangedEventHandler_HSTRING_IInspectable *iface,
        IObservableMap_HSTRING_IInspectable *sender, IMapChangedEventArgs_HSTRING *args )
{
    struct map_changed_handler *impl = CONTAINING_RECORD( iface, struct map_changed_handler, iface );
    HSTRING key = NULL;
    CollectionChange ch = CollectionChange_Reset;

    IMapChangedEventArgs_HSTRING_get_CollectionChanged( args, &ch );
    IMapChangedEventArgs_HSTRING_get_Key( args, &key );
    impl->last_change = ch;
    impl->last_key[0] = 0;
    if (key)
    {
        wcsncpy( impl->last_key, WindowsGetStringRawBuffer( key, NULL ), ARRAY_SIZE(impl->last_key) - 1 );
        WindowsDeleteString( key );
    }
    InterlockedIncrement( &impl->count );
    return S_OK;
}

static const IMapChangedEventHandler_HSTRING_IInspectableVtbl mch_vtbl =
{
    mch_QueryInterface, mch_AddRef, mch_Release, mch_Invoke,
};

/* SetVersion handler (with async deferral support) */
struct set_version_handler
{
    IApplicationDataSetVersionHandler iface;
    LONG ref;
    BOOL use_deferral;
    HRESULT return_hr;
    UINT32 seen_current;
    UINT32 seen_desired;
};

static DWORD WINAPI deferral_thread( void *param )
{
    ISetVersionDeferral *def = param;
    Sleep( 30 );
    ISetVersionDeferral_Complete( def );
    ISetVersionDeferral_Release( def );
    return 0;
}

static HRESULT WINAPI svh_QueryInterface( IApplicationDataSetVersionHandler *iface, REFIID iid, void **out )
{
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IApplicationDataSetVersionHandler ))
    {
        *out = iface;
        IApplicationDataSetVersionHandler_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI svh_AddRef( IApplicationDataSetVersionHandler *iface )
{
    struct set_version_handler *impl = CONTAINING_RECORD( iface, struct set_version_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI svh_Release( IApplicationDataSetVersionHandler *iface )
{
    struct set_version_handler *impl = CONTAINING_RECORD( iface, struct set_version_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI svh_Invoke( IApplicationDataSetVersionHandler *iface, ISetVersionRequest *req )
{
    struct set_version_handler *impl = CONTAINING_RECORD( iface, struct set_version_handler, iface );
    ISetVersionRequest_get_CurrentVersion( req, &impl->seen_current );
    ISetVersionRequest_get_DesiredVersion( req, &impl->seen_desired );
    if (impl->use_deferral && SUCCEEDED(impl->return_hr))
    {
        ISetVersionDeferral *def = NULL;
        HANDLE th;
        HRESULT hr = ISetVersionRequest_GetDeferral( req, &def );
        ok( hr == S_OK && def != NULL, "GetDeferral failed %#lx\n", hr );
        th = CreateThread( NULL, 0, deferral_thread, def, 0, NULL );
        ok( th != NULL, "CreateThread failed\n" );
        CloseHandle( th );
    }
    return impl->return_hr;
}

static const IApplicationDataSetVersionHandlerVtbl svh_vtbl =
{
    svh_QueryInterface, svh_AddRef, svh_Release, svh_Invoke,
};

/* Dummy non-IPropertyValue IInspectable to test unsupported type rejection */
struct dummy_inspectable
{
    IInspectable iface;
    LONG ref;
};

static HRESULT WINAPI dummy_QI( IInspectable *iface, REFIID iid, void **out )
{
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ))
    {
        *out = iface;
        IInspectable_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dummy_AddRef( IInspectable *iface ) { return InterlockedIncrement( &CONTAINING_RECORD( iface, struct dummy_inspectable, iface )->ref ); }
static ULONG WINAPI dummy_Release( IInspectable *iface )
{
    struct dummy_inspectable *impl = CONTAINING_RECORD( iface, struct dummy_inspectable, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI dummy_GetIids( IInspectable *i, ULONG *c, IID **ids ) { *c = 0; *ids = NULL; return S_OK; }
static HRESULT WINAPI dummy_GetName( IInspectable *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI dummy_GetTrust( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl dummy_vtbl = { dummy_QI, dummy_AddRef, dummy_Release, dummy_GetIids, dummy_GetName, dummy_GetTrust };

static void test_ApplicationDataStatics(void)
{
    static const WCHAR *application_data_statics_name = L"Windows.Storage.ApplicationData";
    IApplicationDataStatics *application_data_statics;
    IApplicationData *application_data = (void *)0xdeadbeef;
    IActivationFactory *factory;
    IInspectable *inst = (void *)0xdeadbeef;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( application_data_statics_name, wcslen( application_data_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( application_data_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );
    check_interface( factory, &IID_IMarshal );
    check_interface( factory, &IID_IApplicationDataStatics2 );

    hr = IActivationFactory_ActivateInstance( factory, &inst );
    ok( hr == E_NOTIMPL && !inst, "ActivateInstance got %#lx %p\n", hr, inst );

    hr = IActivationFactory_QueryInterface( factory, &IID_IApplicationDataStatics, (void **)&application_data_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IApplicationDataStatics_get_Current( application_data_statics, NULL );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    hr = IApplicationDataStatics_get_Current( application_data_statics, &application_data );
    ok( hr == 0x80073d54, "got hr %#lx.\n", hr );
    ok( !application_data, "got application_data %p.\n", application_data );
    if (application_data) IApplicationData_Release( application_data );

    ref = IApplicationDataStatics_Release( application_data_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_CompositeValue_standalone(void)
{
    IActivationFactory *factory = NULL;
    IPropertyValueStatics *pvs = NULL;
    IInspectable *inst1 = NULL, *inst2 = NULL, *pv_int = NULL, *pv_empty = NULL, *out_val = NULL;
    IMap_HSTRING_IInspectable *map1 = NULL;
    IObservableMap_HSTRING_IInspectable *obs = NULL;
    struct map_changed_handler *mch;
    EventRegistrationToken tok = {0};
    HSTRING cls, k1, k2;
    boolean replaced = TRUE, has_key = FALSE;
    unsigned int size = 99;
    HRESULT hr;

    cls = make_hstr( L"Windows.Storage.ApplicationDataCompositeValue" );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "RoGetActivationFactory(CompositeValue) got %#lx\n", hr );

    hr = IActivationFactory_ActivateInstance( factory, &inst1 );
    ok( hr == S_OK && inst1 != NULL, "ActivateInstance 1 got %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( factory, &inst2 );
    ok( hr == S_OK && inst2 != NULL, "ActivateInstance 2 got %#lx\n", hr );
    IActivationFactory_Release( factory );

    check_interface( inst1, &IID_IPropertySet );
    check_interface( inst1, &IID_IObservableMap_HSTRING_IInspectable );
    check_interface( inst1, &IID_IMap_HSTRING_IInspectable );
    check_interface( inst1, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable );
    check_interface( inst1, &IID_IAgileObject );
    check_interface( inst1, &IID_IMarshal );

    IInspectable_QueryInterface( inst1, &IID_IMap_HSTRING_IInspectable, (void **)&map1 );
    IInspectable_QueryInterface( inst1, &IID_IObservableMap_HSTRING_IInspectable, (void **)&obs );

    mch = calloc( 1, sizeof(*mch) );
    mch->iface.lpVtbl = &mch_vtbl;
    mch->ref = 1;
    hr = IObservableMap_HSTRING_IInspectable_add_MapChanged( obs, &mch->iface, &tok );
    ok( hr == S_OK && tok.value != 0, "add_MapChanged got %#lx\n", hr );

    cls = make_hstr( L"Windows.Foundation.PropertyValue" );
    hr = RoGetActivationFactory( cls, &IID_IPropertyValueStatics, (void **)&pvs );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "PropertyValue factory got %#lx\n", hr );

    /* Missing key Lookup -> S_OK + NULL; missing key Remove -> S_OK */
    k1 = make_hstr( L"Missing" );
    out_val = (void *)0xdeadbeef;
    hr = IMap_HSTRING_IInspectable_Lookup( map1, k1, &out_val );
    ok( hr == S_OK && out_val == NULL, "missing Lookup got %#lx %p\n", hr, out_val );
    hr = IMap_HSTRING_IInspectable_Remove( map1, k1 );
    ok( hr == S_OK, "missing Remove got %#lx\n", hr );
    WindowsDeleteString( k1 );

    /* Nested composite rejection -> 0x8007065E (ERROR_UNSUPPORTED_TYPE) */
    k1 = make_hstr( L"Nested" );
    hr = IMap_HSTRING_IInspectable_Insert( map1, k1, inst2, &replaced );
    ok( hr == HRESULT_FROM_WIN32(ERROR_UNSUPPORTED_TYPE), "nested composite got %#lx\n", hr );

    /* Empty PropertyValue rejection -> 0x8007065E */
    IPropertyValueStatics_CreateEmpty( pvs, &pv_empty );
    if (pv_empty)
    {
        hr = IMap_HSTRING_IInspectable_Insert( map1, k1, pv_empty, &replaced );
        ok( hr == HRESULT_FROM_WIN32(ERROR_UNSUPPORTED_TYPE), "Empty PV got %#lx\n", hr );
        IInspectable_Release( pv_empty );
    }

    /* Non-IPropertyValue object rejection -> 0x8007065E */
    {
        struct dummy_inspectable *d = calloc( 1, sizeof(*d) );
        d->iface.lpVtbl = &dummy_vtbl;
        d->ref = 1;
        hr = IMap_HSTRING_IInspectable_Insert( map1, k1, &d->iface, &replaced );
        ok( hr == HRESULT_FROM_WIN32(ERROR_UNSUPPORTED_TYPE), "dummy inspectable got %#lx\n", hr );
        IInspectable_Release( &d->iface );
    }

    /* Insert valid int32, case-insensitive lookup, Insert(key, NULL) removal */
    IPropertyValueStatics_CreateInt32( pvs, 42, &pv_int );
    hr = IMap_HSTRING_IInspectable_Insert( map1, k1, pv_int, &replaced );
    ok( hr == S_OK && replaced == FALSE, "Insert got %#lx %d\n", hr, replaced );
    ok( mch->count == 1 && mch->last_change == CollectionChange_ItemInserted, "MapChanged got %ld %d\n", mch->count, mch->last_change );

    k2 = make_hstr( L"nested" );
    hr = IMap_HSTRING_IInspectable_HasKey( map1, k2, &has_key );
    ok( hr == S_OK && has_key == TRUE, "CI HasKey got %#lx %d\n", hr, has_key );

    replaced = TRUE;
    hr = IMap_HSTRING_IInspectable_Insert( map1, k2, NULL, &replaced );
    ok( hr == S_OK && replaced == FALSE, "Insert(NULL) got %#lx %d\n", hr, replaced );
    ok( mch->count == 2 && mch->last_change == CollectionChange_ItemRemoved, "MapChanged remove got %ld %d\n", mch->count, mch->last_change );

    hr = IMap_HSTRING_IInspectable_get_Size( map1, &size );
    ok( hr == S_OK && size == 0, "Size after NULL-remove got %#lx %u\n", hr, size );

    WindowsDeleteString( k1 );
    WindowsDeleteString( k2 );
    IInspectable_Release( pv_int );
    IPropertyValueStatics_Release( pvs );
    IObservableMap_HSTRING_IInspectable_remove_MapChanged( obs, tok );
    IMapChangedEventHandler_HSTRING_IInspectable_Release( &mch->iface );
    IObservableMap_HSTRING_IInspectable_Release( obs );
    IMap_HSTRING_IInspectable_Release( map1 );
    IInspectable_Release( inst1 );
    IInspectable_Release( inst2 );
}

static void check_folder_exists( IStorageFolder *folder, const WCHAR *expected_suffix )
{
    IStorageItem *item = NULL;
    HSTRING hpath = NULL;
    const WCHAR *path;
    DWORD attrs;
    HRESULT hr;

    ok( folder != NULL, "expected non-NULL folder\n" );
    if (!folder) return;
    hr = IStorageFolder_QueryInterface( folder, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "QI IStorageItem got %#lx\n", hr );
    hr = IStorageItem_get_Path( item, &hpath );
    ok( hr == S_OK && hpath != NULL, "get_Path got %#lx\n", hr );
    path = WindowsGetStringRawBuffer( hpath, NULL );
    attrs = GetFileAttributesW( path );
    ok( attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY),
        "dir %s missing (attrs %#lx)\n", wine_dbgstr_w( path ), attrs );
    ok( wcsstr( path, expected_suffix ) != NULL, "path %s missing suffix %s\n",
        wine_dbgstr_w( path ), wine_dbgstr_w( expected_suffix ) );
    WindowsDeleteString( hpath );
    IStorageItem_Release( item );
}

static void run_packaged_child_tests(void)
{
    IApplicationDataStatics *statics = NULL;
    IApplicationData *ad = NULL, *ad2 = NULL;
    IApplicationData2 *ad_iface2 = NULL;
    IApplicationData3 *ad_iface3 = NULL;
    IClosable *closable = NULL;
    IStorageFolder *local_f = NULL, *roam_f = NULL, *temp_f = NULL, *cache_f = NULL, *shared_f = (void *)0xdeadbeef, *pub_f = NULL;
    IApplicationDataContainer *local_s = NULL, *sub_c = NULL, *sub_c2 = NULL;
    IPropertySet *values = NULL;
    IMap_HSTRING_IInspectable *vmap = NULL;
    IPropertyValueStatics *pvs = NULL;
    IAsyncAction *action = NULL;
    UINT32 ver = 99;
    UINT64 quota = 99;
    HSTRING cls, hstr;
    HRESULT hr;

    cls = make_hstr( L"Windows.Storage.ApplicationData" );
    hr = RoGetActivationFactory( cls, &IID_IApplicationDataStatics, (void **)&statics );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "RoGetActivationFactory got %#lx\n", hr );

    hr = IApplicationDataStatics_get_Current( statics, &ad );
    ok( hr == S_OK && ad != NULL, "packaged get_Current got %#lx %p\n", hr, ad );
    if (FAILED(hr) || !ad)
    {
        IApplicationDataStatics_Release( statics );
        return;
    }

    check_interface( ad, &IID_IApplicationData2 );
    check_interface( ad, &IID_IApplicationData3 );
    check_interface( ad, &IID_IClosable );
    check_interface( ad, &IID_IAgileObject );
    check_interface( ad, &IID_IMarshal );

    /* Clear any leftover state from previous test runs */
    hr = IApplicationData_ClearAllAsync( ad, &action );
    ok( hr == S_OK, "ClearAllAsync got %#lx\n", hr );
    hr = await_action( action );
    ok( hr == S_OK, "ClearAllAsync result got %#lx\n", hr );
    IAsyncAction_Release( action );

    IApplicationData_QueryInterface( ad, &IID_IApplicationData2, (void **)&ad_iface2 );
    IApplicationData_QueryInterface( ad, &IID_IApplicationData3, (void **)&ad_iface3 );

    /* Verify folders & properties */
    hr = IApplicationData_get_LocalFolder( ad, &local_f );
    ok( hr == S_OK, "get_LocalFolder got %#lx\n", hr );
    check_folder_exists( local_f, L"\\LocalState" );

    hr = IApplicationData_get_RoamingFolder( ad, &roam_f );
    ok( hr == S_OK, "get_RoamingFolder got %#lx\n", hr );
    check_folder_exists( roam_f, L"\\RoamingState" );

    hr = IApplicationData_get_TemporaryFolder( ad, &temp_f );
    ok( hr == S_OK, "get_TemporaryFolder got %#lx\n", hr );
    check_folder_exists( temp_f, L"\\TempState" );

    hr = IApplicationData2_get_LocalCacheFolder( ad_iface2, &cache_f );
    ok( hr == S_OK, "get_LocalCacheFolder got %#lx\n", hr );
    check_folder_exists( cache_f, L"\\LocalCache" );

    hr = IApplicationData_get_RoamingStorageQuota( ad, &quota );
    ok( hr == S_OK && quota == 0, "RoamingStorageQuota got %#lx %I64u\n", hr, quota );

    hr = IApplicationData3_get_SharedLocalFolder( ad_iface3, &shared_f );
    ok( hr == S_OK && shared_f == NULL, "SharedLocalFolder got %#lx %p\n", hr, shared_f );

    /* PublisherCacheFolder */
    hstr = make_hstr( L"UndeclaredFolder" );
    hr = IApplicationData3_GetPublisherCacheFolder( ad_iface3, hstr, &pub_f );
    ok( hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && !pub_f, "undeclared pub cache got %#lx\n", hr );
    WindowsDeleteString( hstr );

    hstr = make_hstr( L"..\\escape" );
    hr = IApplicationData3_GetPublisherCacheFolder( ad_iface3, hstr, &pub_f );
    ok( hr == E_INVALIDARG && !pub_f, "invalid pub cache name got %#lx\n", hr );
    WindowsDeleteString( hstr );

    hstr = make_hstr( L"SharedAssets" );
    hr = IApplicationData3_GetPublisherCacheFolder( ad_iface3, hstr, &pub_f );
    ok( hr == S_OK && pub_f != NULL, "declared pub cache got %#lx\n", hr );
    if (pub_f)
    {
        IStorageItem *pitem = NULL;
        HSTRING ppath = NULL;
        WCHAR test_file[MAX_PATH * 2];
        HANDLE hf;

        check_folder_exists( pub_f, L"\\SharedAssets" );
        IStorageFolder_QueryInterface( pub_f, &IID_IStorageItem, (void **)&pitem );
        IStorageItem_get_Path( pitem, &ppath );
        swprintf( test_file, ARRAY_SIZE(test_file), L"%s\\temp.txt", WindowsGetStringRawBuffer( ppath, NULL ) );
        hf = CreateFileW( test_file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
        ok( hf != INVALID_HANDLE_VALUE, "CreateFileW in pub cache failed\n" );
        if (hf != INVALID_HANDLE_VALUE) CloseHandle( hf );

        hr = IApplicationData3_ClearPublisherCacheFolderAsync( ad_iface3, hstr, &action );
        ok( hr == S_OK, "ClearPublisherCacheFolderAsync got %#lx\n", hr );
        hr = await_action( action );
        ok( hr == S_OK, "ClearPublisherCacheFolderAsync result got %#lx\n", hr );
        IAsyncAction_Release( action );

        ok( GetFileAttributesW( test_file ) == INVALID_FILE_ATTRIBUTES, "pub cache child not deleted\n" );
        ok( GetFileAttributesW( WindowsGetStringRawBuffer( ppath, NULL ) ) != INVALID_FILE_ATTRIBUTES, "pub cache root deleted!\n" );
        WindowsDeleteString( ppath );
        IStorageItem_Release( pitem );
        IStorageFolder_Release( pub_f );
    }
    WindowsDeleteString( hstr );

    /* SetVersionAsync with deferral & failure rollback */
    {
        struct set_version_handler *svh;

        hr = IApplicationData_get_Version( ad, &ver );
        ok( hr == S_OK && ver == 0, "initial Version got %#lx %u\n", hr, ver );

        svh = calloc( 1, sizeof(*svh) );
        svh->iface.lpVtbl = &svh_vtbl;
        svh->ref = 1;
        svh->use_deferral = TRUE;
        svh->return_hr = S_OK;
        hr = IApplicationData_SetVersionAsync( ad, 2, &svh->iface, &action );
        ok( hr == S_OK, "SetVersionAsync got %#lx\n", hr );
        hr = await_action( action );
        ok( hr == S_OK, "SetVersionAsync result got %#lx\n", hr );
        ok( svh->seen_current == 0 && svh->seen_desired == 2, "req versions %u -> %u\n", svh->seen_current, svh->seen_desired );
        IAsyncAction_Release( action );
        IApplicationDataSetVersionHandler_Release( &svh->iface );

        hr = IApplicationData_get_Version( ad, &ver );
        ok( hr == S_OK && ver == 2, "updated Version got %#lx %u\n", hr, ver );

        /* Failing handler MUST NOT change Version */
        svh = calloc( 1, sizeof(*svh) );
        svh->iface.lpVtbl = &svh_vtbl;
        svh->ref = 1;
        svh->use_deferral = FALSE;
        svh->return_hr = E_FAIL;
        hr = IApplicationData_SetVersionAsync( ad, 9, &svh->iface, &action );
        ok( hr == S_OK, "SetVersionAsync fail got %#lx\n", hr );
        hr = await_action( action );
        ok( hr == E_FAIL, "SetVersionAsync fail result got %#lx\n", hr );
        IAsyncAction_Release( action );
        IApplicationDataSetVersionHandler_Release( &svh->iface );

        hr = IApplicationData_get_Version( ad, &ver );
        ok( hr == S_OK && ver == 2, "Version changed after failed handler: %u\n", ver );
    }

    /* DataChanged event */
    {
        struct data_changed_handler *dch = calloc( 1, sizeof(*dch) );
        EventRegistrationToken tok = {0};

        dch->iface.lpVtbl = &dch_vtbl;
        dch->ref = 1;
        hr = IApplicationData_add_DataChanged( ad, &dch->iface, &tok );
        ok( hr == S_OK && tok.value != 0, "add_DataChanged got %#lx\n", hr );
        hr = IApplicationData_SignalDataChanged( ad );
        ok( hr == S_OK && dch->count == 1, "SignalDataChanged got %#lx %ld\n", hr, dch->count );
        hr = IApplicationData_remove_DataChanged( ad, tok );
        ok( hr == S_OK, "remove_DataChanged got %#lx\n", hr );
        hr = IApplicationData_SignalDataChanged( ad );
        ok( hr == S_OK && dch->count == 1, "SignalDataChanged after remove got %ld\n", dch->count );
        ITypedEventHandler_ApplicationData_IInspectable_Release( &dch->iface );
    }

    /* ClearAsync validation & locality isolation */
    hr = IApplicationData_ClearAsync( ad, (ApplicationDataLocality)5, &action );
    ok( hr == E_INVALIDARG && !action, "ClearAsync(5) got %#lx\n", hr );
    {
        IStorageItem *ti = NULL, *li = NULL;
        HSTRING tpath = NULL, lpath = NULL;
        WCHAR tf[MAX_PATH * 2], lf[MAX_PATH * 2];
        HANDLE h;

        IStorageFolder_QueryInterface( temp_f, &IID_IStorageItem, (void **)&ti );
        IStorageItem_get_Path( ti, &tpath );
        IStorageFolder_QueryInterface( local_f, &IID_IStorageItem, (void **)&li );
        IStorageItem_get_Path( li, &lpath );
        swprintf( tf, ARRAY_SIZE(tf), L"%s\\tmp.bin", WindowsGetStringRawBuffer( tpath, NULL ) );
        swprintf( lf, ARRAY_SIZE(lf), L"%s\\keep.bin", WindowsGetStringRawBuffer( lpath, NULL ) );
        h = CreateFileW( tf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
        if (h != INVALID_HANDLE_VALUE) CloseHandle( h );
        h = CreateFileW( lf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
        if (h != INVALID_HANDLE_VALUE) CloseHandle( h );

        hr = IApplicationData_ClearAsync( ad, ApplicationDataLocality_Temporary, &action );
        ok( hr == S_OK, "ClearAsync(Temporary) got %#lx\n", hr );
        hr = await_action( action );
        ok( hr == S_OK, "ClearAsync(Temporary) res got %#lx\n", hr );
        IAsyncAction_Release( action );

        ok( GetFileAttributesW( tf ) == INVALID_FILE_ATTRIBUTES, "TempState file not cleared\n" );
        ok( GetFileAttributesW( lf ) != INVALID_FILE_ATTRIBUTES, "LocalState file wrongly cleared\n" );
        DeleteFileW( lf );
        WindowsDeleteString( tpath );
        WindowsDeleteString( lpath );
        IStorageItem_Release( ti );
        IStorageItem_Release( li );
    }

    /* Containers & Settings + All PropertyTypes + CompositeValue persistence */
    hr = IApplicationData_get_LocalSettings( ad, &local_s );
    ok( hr == S_OK && local_s != NULL, "get_LocalSettings got %#lx\n", hr );

    hstr = make_hstr( L"Sub\\Nested" );
    hr = IApplicationDataContainer_CreateContainer( local_s, hstr, ApplicationDataCreateDisposition_Existing, &sub_c );
    ok( hr == HRESULT_FROM_WIN32(ERROR_OBJECT_NOT_FOUND) && !sub_c, "Existing missing container got %#lx\n", hr );

    hr = IApplicationDataContainer_CreateContainer( local_s, hstr, ApplicationDataCreateDisposition_Always, &sub_c );
    ok( hr == S_OK && sub_c != NULL, "Always CreateContainer got %#lx\n", hr );
    {
        HSTRING cname = NULL;
        ApplicationDataLocality loc = ApplicationDataLocality_Roaming;
        hr = IApplicationDataContainer_get_Name( sub_c, &cname );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( cname, NULL ), L"Nested" ), "sub Name got %#lx\n", hr );
        WindowsDeleteString( cname );
        hr = IApplicationDataContainer_get_Locality( sub_c, &loc );
        ok( hr == S_OK && loc == ApplicationDataLocality_Local, "sub Locality got %#lx %d\n", hr, loc );
    }
    IApplicationDataContainer_Release( sub_c );

    hr = IApplicationDataContainer_CreateContainer( local_s, hstr, ApplicationDataCreateDisposition_Existing, &sub_c2 );
    ok( hr == S_OK && sub_c2 != NULL, "Existing found container got %#lx\n", hr );
    IApplicationDataContainer_Release( sub_c2 );
    WindowsDeleteString( hstr );

    /* Idempotent DeleteContainer */
    hstr = make_hstr( L"DoesNotExist" );
    hr = IApplicationDataContainer_DeleteContainer( local_s, hstr );
    ok( hr == S_OK, "DeleteContainer(missing) got %#lx\n", hr );
    WindowsDeleteString( hstr );

    /* Invalid container path */
    hstr = make_hstr( L"\\leading" );
    hr = IApplicationDataContainer_CreateContainer( local_s, hstr, ApplicationDataCreateDisposition_Always, &sub_c );
    ok( hr == E_INVALIDARG, "leading backslash got %#lx\n", hr );
    WindowsDeleteString( hstr );

    /* LocalSettings.Values round-trip for scalars, arrays, and composite */
    cls = make_hstr( L"Windows.Foundation.PropertyValue" );
    RoGetActivationFactory( cls, &IID_IPropertyValueStatics, (void **)&pvs );
    WindowsDeleteString( cls );

    hr = IApplicationDataContainer_get_Values( local_s, &values );
    ok( hr == S_OK && values != NULL, "get_Values got %#lx\n", hr );
    IPropertySet_QueryInterface( values, &IID_IMap_HSTRING_IInspectable, (void **)&vmap );

    {
        IInspectable *pv = NULL, *got = NULL;
        IPropertyValue *gpv = NULL;
        boolean replaced = FALSE;
        BYTE u8 = 0;
        INT32 i32 = 0;
        UINT64 u64 = 0;
        DOUBLE dbl = 0;
        boolean bval = FALSE;
        HSTRING str_in, str_out = NULL;
        GUID g_in = { 0x11223344, 0x5566, 0x7788, { 1, 2, 3, 4, 5, 6, 7, 8 } }, g_out = {0};
        DateTime dt_in = { 132000000000000000LL }, dt_out = {0};
        TimeSpan ts_in = { 50000000LL }, ts_out = {0};
        Point pt_in = { 1.5f, 2.5f }, pt_out = {0};
        Size sz_in = { 10.0f, 20.0f }, sz_out = {0};
        Rect rc_in = { 1.0f, 2.0f, 3.0f, 4.0f }, rc_out = {0};
        BYTE u8a_in[3] = { 9, 8, 7 }, *u8a_out = NULL;
        INT32 i32a_in[2] = { -10, 20 }, *i32a_out = NULL;
        HSTRING stra_in[2], *stra_out = NULL;
        UINT32 arr_len = 0;
        HSTRING k;

        /* Missing Lookup -> S_OK + NULL; missing Remove -> S_OK */
        k = make_hstr( L"NotPresent" );
        got = (void *)0xdeadbeef;
        hr = IMap_HSTRING_IInspectable_Lookup( vmap, k, &got );
        ok( hr == S_OK && got == NULL, "Settings missing Lookup got %#lx %p\n", hr, got );
        hr = IMap_HSTRING_IInspectable_Remove( vmap, k );
        ok( hr == S_OK, "Settings missing Remove got %#lx\n", hr );
        WindowsDeleteString( k );

#define ROUNDTRIP_SCALAR(kname, creator, val_in, getter, val_out, check_expr) \
        do { \
            k = make_hstr( kname ); \
            pv = NULL; got = NULL; gpv = NULL; \
            ok( creator( pvs, val_in, &pv ) == S_OK, "create " #kname "\n" ); \
            ok( IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced ) == S_OK, "insert " #kname "\n" ); \
            IInspectable_Release( pv ); \
            ok( IMap_HSTRING_IInspectable_Lookup( vmap, k, &got ) == S_OK && got != NULL, "lookup " #kname "\n" ); \
            IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv ); \
            ok( getter( gpv, &val_out ) == S_OK, "get " #kname "\n" ); \
            ok( check_expr, "mismatch " #kname "\n" ); \
            IPropertyValue_Release( gpv ); \
            IInspectable_Release( got ); \
            WindowsDeleteString( k ); \
        } while (0)

        ROUNDTRIP_SCALAR( L"k_u8", IPropertyValueStatics_CreateUInt8, 0xAB, IPropertyValue_GetUInt8, u8, u8 == 0xAB );
        ROUNDTRIP_SCALAR( L"k_i32", IPropertyValueStatics_CreateInt32, -123456, IPropertyValue_GetInt32, i32, i32 == -123456 );
        ROUNDTRIP_SCALAR( L"k_u64", IPropertyValueStatics_CreateUInt64, 0x123456789ABCDEF0ULL, IPropertyValue_GetUInt64, u64, u64 == 0x123456789ABCDEF0ULL );
        ROUNDTRIP_SCALAR( L"k_dbl", IPropertyValueStatics_CreateDouble, 3.14159, IPropertyValue_GetDouble, dbl, dbl == 3.14159 );
        ROUNDTRIP_SCALAR( L"k_bool", IPropertyValueStatics_CreateBoolean, TRUE, IPropertyValue_GetBoolean, bval, bval == TRUE );
        ROUNDTRIP_SCALAR( L"k_guid", IPropertyValueStatics_CreateGuid, g_in, IPropertyValue_GetGuid, g_out, IsEqualGUID( &g_in, &g_out ) );
        ROUNDTRIP_SCALAR( L"k_dt", IPropertyValueStatics_CreateDateTime, dt_in, IPropertyValue_GetDateTime, dt_out, dt_out.UniversalTime == dt_in.UniversalTime );
        ROUNDTRIP_SCALAR( L"k_ts", IPropertyValueStatics_CreateTimeSpan, ts_in, IPropertyValue_GetTimeSpan, ts_out, ts_out.Duration == ts_in.Duration );
        ROUNDTRIP_SCALAR( L"k_pt", IPropertyValueStatics_CreatePoint, pt_in, IPropertyValue_GetPoint, pt_out, pt_out.X == pt_in.X && pt_out.Y == pt_in.Y );
        ROUNDTRIP_SCALAR( L"k_sz", IPropertyValueStatics_CreateSize, sz_in, IPropertyValue_GetSize, sz_out, sz_out.Width == sz_in.Width && sz_out.Height == sz_in.Height );
        ROUNDTRIP_SCALAR( L"k_rc", IPropertyValueStatics_CreateRect, rc_in, IPropertyValue_GetRect, rc_out, rc_out.X == 1.0f && rc_out.Height == 4.0f );
#undef ROUNDTRIP_SCALAR

        /* String scalar */
        str_in = make_hstr( L"Hello UWP Storage!" );
        k = make_hstr( L"k_str" );
        IPropertyValueStatics_CreateString( pvs, str_in, &pv );
        ok( IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced ) == S_OK, "insert str\n" );
        IInspectable_Release( pv );
        ok( IMap_HSTRING_IInspectable_Lookup( vmap, k, &got ) == S_OK && got != NULL, "lookup str\n" );
        IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv );
        ok( IPropertyValue_GetString( gpv, &str_out ) == S_OK, "get str\n" );
        ok( !wcscmp( WindowsGetStringRawBuffer( str_out, NULL ), L"Hello UWP Storage!" ), "str mismatch\n" );
        WindowsDeleteString( str_out );
        WindowsDeleteString( str_in );
        IPropertyValue_Release( gpv );
        IInspectable_Release( got );
        WindowsDeleteString( k );

        /* Arrays: UInt8Array, Int32Array, StringArray */
        k = make_hstr( L"k_u8a" );
        IPropertyValueStatics_CreateUInt8Array( pvs, 3, u8a_in, &pv );
        ok( IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced ) == S_OK, "insert u8a\n" );
        IInspectable_Release( pv );
        ok( IMap_HSTRING_IInspectable_Lookup( vmap, k, &got ) == S_OK && got != NULL, "lookup u8a\n" );
        IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv );
        ok( IPropertyValue_GetUInt8Array( gpv, &arr_len, &u8a_out ) == S_OK && arr_len == 3 && !memcmp( u8a_out, u8a_in, 3 ), "u8a mismatch\n" );
        CoTaskMemFree( u8a_out );
        IPropertyValue_Release( gpv );
        IInspectable_Release( got );
        WindowsDeleteString( k );

        k = make_hstr( L"k_i32a" );
        IPropertyValueStatics_CreateInt32Array( pvs, 2, i32a_in, &pv );
        ok( IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced ) == S_OK, "insert i32a\n" );
        IInspectable_Release( pv );
        ok( IMap_HSTRING_IInspectable_Lookup( vmap, k, &got ) == S_OK && got != NULL, "lookup i32a\n" );
        IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv );
        ok( IPropertyValue_GetInt32Array( gpv, &arr_len, &i32a_out ) == S_OK && arr_len == 2 && i32a_out[0] == -10 && i32a_out[1] == 20, "i32a mismatch\n" );
        CoTaskMemFree( i32a_out );
        IPropertyValue_Release( gpv );
        IInspectable_Release( got );
        WindowsDeleteString( k );

        stra_in[0] = make_hstr( L"alpha" );
        stra_in[1] = make_hstr( L"beta" );
        k = make_hstr( L"k_stra" );
        IPropertyValueStatics_CreateStringArray( pvs, 2, stra_in, &pv );
        ok( IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced ) == S_OK, "insert stra\n" );
        IInspectable_Release( pv );
        ok( IMap_HSTRING_IInspectable_Lookup( vmap, k, &got ) == S_OK && got != NULL, "lookup stra\n" );
        IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv );
        ok( IPropertyValue_GetStringArray( gpv, &arr_len, &stra_out ) == S_OK && arr_len == 2, "stra len %u\n", arr_len );
        if (arr_len == 2)
        {
            ok( !wcscmp( WindowsGetStringRawBuffer( stra_out[0], NULL ), L"alpha" ), "stra[0]\n" );
            ok( !wcscmp( WindowsGetStringRawBuffer( stra_out[1], NULL ), L"beta" ), "stra[1]\n" );
            WindowsDeleteString( stra_out[0] );
            WindowsDeleteString( stra_out[1] );
        }
        CoTaskMemFree( stra_out );
        WindowsDeleteString( stra_in[0] );
        WindowsDeleteString( stra_in[1] );
        IPropertyValue_Release( gpv );
        IInspectable_Release( got );
        WindowsDeleteString( k );

        /* Oversized string (> 4095 WCHARs) rejected */
        {
            WCHAR big[4100];
            HSTRING hbig;
            int j;
            for (j = 0; j < 4099; j++) big[j] = 'A';
            big[4099] = 0;
            hbig = make_hstr( big );
            IPropertyValueStatics_CreateString( pvs, hbig, &pv );
            k = make_hstr( L"TooBig" );
            hr = IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced );
            ok( hr == HRESULT_FROM_WIN32(ERROR_STATE_SETTING_VALUE_SIZE_LIMIT_EXCEEDED), "oversized str got %#lx\n", hr );
            WindowsDeleteString( k );
            WindowsDeleteString( hbig );
            IInspectable_Release( pv );
        }

        /* CompositeValue snapshot & cross-reopen persistence */
        {
            IInspectable *comp = NULL, *got_comp = NULL, *sub_val = NULL;
            IMap_HSTRING_IInspectable *cmap = NULL, *cmap2 = NULL;
            HSTRING ck = make_hstr( L"FieldA" );
            HSTRING sk = make_hstr( L"MyComposite" );

            cls = make_hstr( L"Windows.Storage.ApplicationDataCompositeValue" );
            RoActivateInstance( cls, &comp );
            WindowsDeleteString( cls );
            IInspectable_QueryInterface( comp, &IID_IMap_HSTRING_IInspectable, (void **)&cmap );

            IPropertyValueStatics_CreateInt32( pvs, 100, &pv );
            IMap_HSTRING_IInspectable_Insert( cmap, ck, pv, &replaced );
            IInspectable_Release( pv );

            hr = IMap_HSTRING_IInspectable_Insert( vmap, sk, comp, &replaced );
            ok( hr == S_OK && replaced == FALSE, "insert composite got %#lx\n", hr );

            /* Mutate local composite after insertion -> persisted snapshot MUST remain 100! */
            IPropertyValueStatics_CreateInt32( pvs, 999, &pv );
            IMap_HSTRING_IInspectable_Insert( cmap, ck, pv, &replaced );
            IInspectable_Release( pv );

            /* Re-open fresh ApplicationData and verify persisted composite == 100 */
            hr = IApplicationDataStatics_get_Current( statics, &ad2 );
            ok( hr == S_OK && ad2 != NULL, "reopen get_Current got %#lx\n", hr );
            {
                IApplicationDataContainer *ls2 = NULL;
                IPropertySet *v2 = NULL;
                IMap_HSTRING_IInspectable *vm2 = NULL;
                INT32 read_i32 = 0;

                IApplicationData_get_LocalSettings( ad2, &ls2 );
                IApplicationDataContainer_get_Values( ls2, &v2 );
                IPropertySet_QueryInterface( v2, &IID_IMap_HSTRING_IInspectable, (void **)&vm2 );

                hr = IMap_HSTRING_IInspectable_Lookup( vm2, sk, &got_comp );
                ok( hr == S_OK && got_comp != NULL && got_comp != comp, "reopen composite lookup got %#lx\n", hr );
                IInspectable_QueryInterface( got_comp, &IID_IMap_HSTRING_IInspectable, (void **)&cmap2 );
                hr = IMap_HSTRING_IInspectable_Lookup( cmap2, ck, &sub_val );
                ok( hr == S_OK && sub_val != NULL, "composite field lookup got %#lx\n", hr );
                IInspectable_QueryInterface( sub_val, &IID_IPropertyValue, (void **)&gpv );
                IPropertyValue_GetInt32( gpv, &read_i32 );
                ok( read_i32 == 100, "snapshot broken: got %d instead of 100\n", read_i32 );

                IPropertyValue_Release( gpv );
                IInspectable_Release( sub_val );
                IMap_HSTRING_IInspectable_Release( cmap2 );
                IInspectable_Release( got_comp );
                IMap_HSTRING_IInspectable_Release( vm2 );
                IPropertySet_Release( v2 );
                IApplicationDataContainer_Release( ls2 );
            }
            IApplicationData_Release( ad2 );

            WindowsDeleteString( ck );
            WindowsDeleteString( sk );
            IMap_HSTRING_IInspectable_Release( cmap );
            IInspectable_Release( comp );
        }

        /* Insert(key, NULL) removes existing key */
        k = make_hstr( L"k_i32" );
        replaced = TRUE;
        hr = IMap_HSTRING_IInspectable_Insert( vmap, k, NULL, &replaced );
        ok( hr == S_OK && replaced == FALSE, "Insert(NULL) on settings got %#lx %d\n", hr, replaced );
        hr = IMap_HSTRING_IInspectable_Lookup( vmap, k, &got );
        ok( hr == S_OK && got == NULL, "after Insert(NULL), Lookup got %#lx %p\n", hr, got );
        WindowsDeleteString( k );

        /* Empty array round-trip (UInt8Array, Int32Array, StringArray) */
        {
            BYTE dummy_u8 = 0;
            INT32 dummy_i32 = 0;
            HSTRING dummy_hs = NULL;

            k = make_hstr( L"k_empty_u8a" );
            pv = NULL; got = NULL; gpv = NULL; u8a_out = NULL; arr_len = 99;
            hr = IPropertyValueStatics_CreateUInt8Array( pvs, 0, &dummy_u8, &pv );
            ok( hr == S_OK, "CreateUInt8Array(0) got %#lx\n", hr );
            hr = IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced );
            ok( hr == S_OK, "insert empty u8a got %#lx\n", hr );
            IInspectable_Release( pv );
            hr = IMap_HSTRING_IInspectable_Lookup( vmap, k, &got );
            ok( hr == S_OK && got != NULL, "lookup empty u8a got %#lx %p\n", hr, got );
            if (got)
            {
                IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv );
                hr = IPropertyValue_GetUInt8Array( gpv, &arr_len, &u8a_out );
                ok( hr == S_OK && arr_len == 0, "empty u8a got %#lx len %u\n", hr, arr_len );
                CoTaskMemFree( u8a_out );
                IPropertyValue_Release( gpv );
                IInspectable_Release( got );
            }
            WindowsDeleteString( k );

            k = make_hstr( L"k_empty_i32a" );
            pv = NULL; got = NULL; gpv = NULL; i32a_out = NULL; arr_len = 99;
            hr = IPropertyValueStatics_CreateInt32Array( pvs, 0, &dummy_i32, &pv );
            ok( hr == S_OK, "CreateInt32Array(0) got %#lx\n", hr );
            hr = IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced );
            ok( hr == S_OK, "insert empty i32a got %#lx\n", hr );
            IInspectable_Release( pv );
            hr = IMap_HSTRING_IInspectable_Lookup( vmap, k, &got );
            ok( hr == S_OK && got != NULL, "lookup empty i32a got %#lx %p\n", hr, got );
            if (got)
            {
                IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv );
                hr = IPropertyValue_GetInt32Array( gpv, &arr_len, &i32a_out );
                ok( hr == S_OK && arr_len == 0, "empty i32a got %#lx len %u\n", hr, arr_len );
                CoTaskMemFree( i32a_out );
                IPropertyValue_Release( gpv );
                IInspectable_Release( got );
            }
            WindowsDeleteString( k );

            k = make_hstr( L"k_empty_stra" );
            pv = NULL; got = NULL; gpv = NULL; stra_out = NULL; arr_len = 99;
            hr = IPropertyValueStatics_CreateStringArray( pvs, 0, &dummy_hs, &pv );
            ok( hr == S_OK, "CreateStringArray(0) got %#lx\n", hr );
            hr = IMap_HSTRING_IInspectable_Insert( vmap, k, pv, &replaced );
            ok( hr == S_OK, "insert empty stra got %#lx\n", hr );
            IInspectable_Release( pv );
            hr = IMap_HSTRING_IInspectable_Lookup( vmap, k, &got );
            ok( hr == S_OK && got != NULL, "lookup empty stra got %#lx %p\n", hr, got );
            if (got)
            {
                IInspectable_QueryInterface( got, &IID_IPropertyValue, (void **)&gpv );
                hr = IPropertyValue_GetStringArray( gpv, &arr_len, &stra_out );
                ok( hr == S_OK && arr_len == 0, "empty stra got %#lx len %u\n", hr, arr_len );
                CoTaskMemFree( stra_out );
                IPropertyValue_Release( gpv );
                IInspectable_Release( got );
            }
            WindowsDeleteString( k );
        }

        /* PublisherCacheFolder whitespace/trailing-dot escape rejection */
        {
            IStorageFolder *bad_pub = (void *)0xdeadbeef;
            HSTRING hbad;

            hbad = make_hstr( L"   " );
            hr = IApplicationData3_GetPublisherCacheFolder( ad_iface3, hbad, &bad_pub );
            ok( hr == E_INVALIDARG && !bad_pub, "pub folder \"   \" got %#lx %p\n", hr, bad_pub );
            WindowsDeleteString( hbad );

            bad_pub = (void *)0xdeadbeef;
            hbad = make_hstr( L". " );
            hr = IApplicationData3_GetPublisherCacheFolder( ad_iface3, hbad, &bad_pub );
            ok( hr == E_INVALIDARG && !bad_pub, "pub folder \". \" got %#lx %p\n", hr, bad_pub );
            WindowsDeleteString( hbad );

            bad_pub = (void *)0xdeadbeef;
            hbad = make_hstr( L"TrailDot." );
            hr = IApplicationData3_GetPublisherCacheFolder( ad_iface3, hbad, &bad_pub );
            ok( hr == E_INVALIDARG && !bad_pub, "pub folder \"TrailDot.\" got %#lx %p\n", hr, bad_pub );
            WindowsDeleteString( hbad );
        }

        /* Corrupt settings.dat count & 32-bit i386 GuidArray count=0x10000001 overflow hardening */
        {
            IStorageItem *li = NULL;
            HSTRING lpath = NULL;
            WCHAR dat_path[MAX_PATH * 2];
            WCHAR *tail;
            HANDLE hdat;
            DWORD bw = 0;
            unsigned int map_sz = 0;

            IStorageFolder_QueryInterface( local_f, &IID_IStorageItem, (void **)&li );
            IStorageItem_get_Path( li, &lpath );
            wcscpy( dat_path, WindowsGetStringRawBuffer( lpath, NULL ) );
            WindowsDeleteString( lpath );
            IStorageItem_Release( li );

            tail = wcsrchr( dat_path, '\\' );
            ok( tail != NULL, "expected backslash in local_f path\n" );
            if (tail)
            {
                wcscpy( tail, L"\\Settings\\local.dat" );

                /* Case 1: Corrupt value_count = 0xFFFFFFFF -> ERROR_FILE_CORRUPT, no NULL deref */
                {
                    const UINT32 bad_cnt[4] = { 0x53444157u, 1u, 0u, 0xFFFFFFFFu };
                    hdat = CreateFileW( dat_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
                    ok( hdat != INVALID_HANDLE_VALUE, "open local.dat failed\n" );
                    WriteFile( hdat, bad_cnt, sizeof(bad_cnt), &bw, NULL );
                    CloseHandle( hdat );

                    hr = IMap_HSTRING_IInspectable_get_Size( vmap, &map_sz );
                    ok( hr == HRESULT_FROM_WIN32(ERROR_FILE_CORRUPT), "corrupt count get_Size got %#lx\n", hr );
                }

                /* Case 2: Crafted GuidArray count = 0x10000001 (wraps 16B on 32-bit i386) -> E_FAIL, no OOB */
                {
                    BYTE buf[128];
                    size_t off = 0;
                    UINT32 u32;
                    WCHAR wch = 'X';
                    BYTE zeros[16] = {0};

                    u32 = 0x53444157u; memcpy( buf + off, &u32, 4 ); off += 4; /* STORE_MAGIC */
                    u32 = 1u;          memcpy( buf + off, &u32, 4 ); off += 4; /* STORE_VERSION */
                    u32 = 0u;          memcpy( buf + off, &u32, 4 ); off += 4; /* root name len */
                    u32 = 1u;          memcpy( buf + off, &u32, 4 ); off += 4; /* value_count = 1 */
                    u32 = 1u;          memcpy( buf + off, &u32, 4 ); off += 4; /* key chars = 1 */
                    memcpy( buf + off, &wch, 2 );                    off += 2; /* key = L"X" */
                    u32 = 0u;          memcpy( buf + off, &u32, 4 ); off += 4; /* STORED_KIND_PROP */
                    u32 = PropertyType_GuidArray; memcpy( buf + off, &u32, 4 ); off += 4;
                    u32 = 20u;         memcpy( buf + off, &u32, 4 ); off += 4; /* payload_len = 4 + 16 */
                    u32 = 0x10000001u; memcpy( buf + off, &u32, 4 ); off += 4; /* overflowing array count */
                    memcpy( buf + off, zeros, 16 );                  off += 16;
                    u32 = 0u;          memcpy( buf + off, &u32, 4 ); off += 4; /* child_count = 0 */

                    hdat = CreateFileW( dat_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
                    ok( hdat != INVALID_HANDLE_VALUE, "open local.dat for GuidArray failed\n" );
                    WriteFile( hdat, buf, (DWORD)off, &bw, NULL );
                    CloseHandle( hdat );

                    k = make_hstr( L"X" );
                    got = (void *)0xdeadbeef;
                    hr = IMap_HSTRING_IInspectable_Lookup( vmap, k, &got );
                    ok( hr == E_FAIL && !got, "32-bit GuidArray overflow Lookup got %#lx %p\n", hr, got );
                    WindowsDeleteString( k );
                }

                DeleteFileW( dat_path );
            }
        }
    }

    /* Close ApplicationDataContainer -> RO_E_CLOSED */
    IApplicationDataContainer_QueryInterface( local_s, &IID_IClosable, (void **)&closable );
    ok( IClosable_Close( closable ) == S_OK, "container Close failed\n" );
    {
        HSTRING dummy_name = NULL;
        hr = IApplicationDataContainer_get_Name( local_s, &dummy_name );
        ok( hr == RO_E_CLOSED, "closed container get_Name got %#lx\n", hr );
    }
    IClosable_Release( closable );

    /* ClearAllAsync cleans settings & folders while preserving Version */
    hr = IApplicationData_ClearAllAsync( ad, &action );
    ok( hr == S_OK, "ClearAllAsync 2 got %#lx\n", hr );
    ok( await_action( action ) == S_OK, "ClearAllAsync 2 res\n" );
    IAsyncAction_Release( action );
    hr = IApplicationData_get_Version( ad, &ver );
    ok( hr == S_OK && ver == 2, "Version reset after ClearAllAsync: %u\n", ver );

    /* Reset Version back to 0 for clean repeatability */
    {
        struct set_version_handler *svh = calloc( 1, sizeof(*svh) );
        svh->iface.lpVtbl = &svh_vtbl;
        svh->ref = 1;
        svh->return_hr = S_OK;
        IApplicationData_SetVersionAsync( ad, 0, &svh->iface, &action );
        await_action( action );
        IAsyncAction_Release( action );
        IApplicationDataSetVersionHandler_Release( &svh->iface );
    }

    /* IClosable::Close on ApplicationData -> RO_E_CLOSED; fresh get_Current still succeeds */
    IApplicationData_QueryInterface( ad, &IID_IClosable, (void **)&closable );
    ok( IClosable_Close( closable ) == S_OK, "ad Close failed\n" );
    ok( IClosable_Close( closable ) == S_OK, "ad Close idempotent failed\n" );
    hr = IApplicationData_get_Version( ad, &ver );
    ok( hr == RO_E_CLOSED, "closed ad get_Version got %#lx\n", hr );
    hr = IApplicationData_get_RoamingStorageQuota( ad, &quota );
    ok( hr == RO_E_CLOSED, "closed ad get_RoamingStorageQuota got %#lx\n", hr );
    IClosable_Release( closable );

    hr = IApplicationDataStatics_get_Current( statics, &ad2 );
    ok( hr == S_OK && ad2 != NULL, "fresh get_Current after Close got %#lx\n", hr );
    hr = IApplicationData_get_Version( ad2, &ver );
    ok( hr == S_OK && ver == 0, "fresh ad get_Version got %#lx %u\n", hr, ver );
    IApplicationData_Release( ad2 );

    IPropertyValueStatics_Release( pvs );
    IMap_HSTRING_IInspectable_Release( vmap );
    IPropertySet_Release( values );
    IApplicationDataContainer_Release( local_s );
    IStorageFolder_Release( local_f );
    IStorageFolder_Release( roam_f );
    IStorageFolder_Release( temp_f );
    IStorageFolder_Release( cache_f );
    IApplicationData3_Release( ad_iface3 );
    IApplicationData2_Release( ad_iface2 );
    IApplicationData_Release( ad );
    IApplicationDataStatics_Release( statics );
}

static void test_packaged_mode(void)
{
    static const char manifest_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\"\r\n"
        "         xmlns:uap=\"http://schemas.microsoft.com/appx/manifest/uap/windows10\">\r\n"
        "  <Identity Name=\"WineTest.AppDataPkg\" Publisher=\"CN=WineTest\" Version=\"1.0.0.0\" />\r\n"
        "  <Properties>\r\n"
        "    <DisplayName>Wine AppData Test</DisplayName>\r\n"
        "    <PublisherDisplayName>Wine</PublisherDisplayName>\r\n"
        "    <Logo>Assets\\Logo.png</Logo>\r\n"
        "  </Properties>\r\n"
        "  <Applications>\r\n"
        "    <Application Id=\"App\" Executable=\"test.exe\" EntryPoint=\"Test.App\">\r\n"
        "      <uap:VisualElements DisplayName=\"App\" Description=\"Desc\" BackgroundColor=\"transparent\" Square150x150Logo=\"Assets\\Logo.png\" Square44x44Logo=\"Assets\\Logo.png\" />\r\n"
        "    </Application>\r\n"
        "  </Applications>\r\n"
        "  <Extensions>\r\n"
        "    <Extension Category=\"windows.publisherCacheFolders\">\r\n"
        "      <PublisherCacheFolders>\r\n"
        "        <Folder Name=\"SharedAssets\" />\r\n"
        "      </PublisherCacheFolders>\r\n"
        "    </Extension>\r\n"
        "  </Extensions>\r\n"
        "</Package>\r\n";
    WCHAR temp_dir[MAX_PATH], pkg_dir[MAX_PATH], manifest_path[MAX_PATH];
    WCHAR exe_path[MAX_PATH], cmd[MAX_PATH * 2];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {0};
    HANDLE hfile;
    DWORD written = 0, exit_code = 1;
    BOOL ret;

    GetTempPathW( ARRAY_SIZE(temp_dir), temp_dir );
    swprintf( pkg_dir, ARRAY_SIZE(pkg_dir), L"%sWineAppDataTestPkg_%lu", temp_dir, GetCurrentProcessId() );
    CreateDirectoryW( pkg_dir, NULL );
    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", pkg_dir );

    hfile = CreateFileW( manifest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    ok( hfile != INVALID_HANDLE_VALUE, "CreateFileW manifest failed\n" );
    WriteFile( hfile, manifest_xml, sizeof(manifest_xml) - 1, &written, NULL );
    CloseHandle( hfile );

    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", manifest_path );
    GetModuleFileNameW( NULL, exe_path, ARRAY_SIZE(exe_path) );
    swprintf( cmd, ARRAY_SIZE(cmd), L"\"%s\" data packaged_child", exe_path );

    ret = CreateProcessW( NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi );
    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", NULL );
    ok( ret, "CreateProcessW child failed, err %lu\n", GetLastError() );
    if (ret)
    {
        ok( WaitForSingleObject( pi.hProcess, 30000 ) == WAIT_OBJECT_0, "child timed out\n" );
        GetExitCodeProcess( pi.hProcess, &exit_code );
        ok( exit_code == 0, "packaged child failed with exit code %lu\n", exit_code );
        CloseHandle( pi.hThread );
        CloseHandle( pi.hProcess );
    }

    DeleteFileW( manifest_path );
    RemoveDirectoryW( pkg_dir );
}

START_TEST(data)
{
    char **argv;
    int argc;
    HRESULT hr;

    argc = winetest_get_mainargs( &argv );

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    if (argc >= 3 && !strcmp( argv[2], "packaged_child" ))
    {
        run_packaged_child_tests();
    }
    else
    {
        test_ApplicationDataStatics();
        test_CompositeValue_standalone();
        test_packaged_mode();
    }

    RoUninitialize();
}
