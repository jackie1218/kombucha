/*
 * Unit tests for windows.system.launcher.dll
 *
 * Copyright (C) 2026 Wine contributors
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
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "asyncinfo.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_UI_Popups
#define WIDL_using_Windows_System
#define WIDL_using_Windows_ApplicationModel
#include "windows.foundation.h"
#include "windows.storage.h"
#include "windows.ui.popups.h"
#include "windows.system.h"
#include "windows.applicationmodel.h"

#include "wine/test.h"

static const IID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

#define check_interface( obj, iid, supported ) check_interface_( __LINE__, obj, iid, supported )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL supported )
{
    IUnknown *iface = obj;
    IUnknown *unk = (void *)0xdeadbeef;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    if (supported)
    {
        ok_(__FILE__, line)( hr == S_OK && unk != NULL, "expected S_OK, got hr %#lx, unk %p.\n", hr, unk );
        if (SUCCEEDED(hr) && unk) IUnknown_Release( unk );
    }
    else
    {
        ok_(__FILE__, line)( hr == E_NOINTERFACE && unk == NULL, "expected E_NOINTERFACE, got hr %#lx, unk %p.\n", hr, unk );
    }
}

/* Minimal mock IUriRuntimeClass for deterministic QueryUriSupport tests */
struct mock_uri
{
    IUriRuntimeClass IUriRuntimeClass_iface;
    LONG ref;
    const WCHAR *raw_uri;
    const WCHAR *scheme;
};

static inline struct mock_uri *mock_uri_from_iface( IUriRuntimeClass *i )
{
    return CONTAINING_RECORD( i, struct mock_uri, IUriRuntimeClass_iface );
}

static HRESULT WINAPI mock_uri_QI( IUriRuntimeClass *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IUriRuntimeClass ))
    {
        *out = iface;
        IUriRuntimeClass_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mock_uri_AddRef( IUriRuntimeClass *iface )
{
    return InterlockedIncrement( &mock_uri_from_iface( iface )->ref );
}

static ULONG WINAPI mock_uri_Release( IUriRuntimeClass *iface )
{
    return InterlockedDecrement( &mock_uri_from_iface( iface )->ref );
}

static HRESULT WINAPI mock_uri_GetIids( IUriRuntimeClass *i, ULONG *c, IID **id ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_uri_GetRCN( IUriRuntimeClass *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_uri_GetTL( IUriRuntimeClass *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI mock_uri_get_str_stub( IUriRuntimeClass *i, HSTRING *v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_uri_get_int_stub( IUriRuntimeClass *i, INT32 *v ) { *v = 0; return E_NOTIMPL; }
static HRESULT WINAPI mock_uri_get_bool_stub( IUriRuntimeClass *i, boolean *v ) { *v = FALSE; return E_NOTIMPL; }
static HRESULT WINAPI mock_uri_get_query_parsed( IUriRuntimeClass *i, IWwwFormUrlDecoderRuntimeClass **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_uri_equals( IUriRuntimeClass *i, IUriRuntimeClass *other, boolean *v ) { *v = FALSE; return E_NOTIMPL; }
static HRESULT WINAPI mock_uri_combine( IUriRuntimeClass *i, HSTRING rel, IUriRuntimeClass **v ) { *v = NULL; return E_NOTIMPL; }

static HRESULT WINAPI mock_uri_get_RawUri( IUriRuntimeClass *iface, HSTRING *v )
{
    struct mock_uri *u = mock_uri_from_iface( iface );
    return WindowsCreateString( u->raw_uri, (UINT32)wcslen( u->raw_uri ), v );
}

static HRESULT WINAPI mock_uri_get_SchemeName( IUriRuntimeClass *iface, HSTRING *v )
{
    struct mock_uri *u = mock_uri_from_iface( iface );
    return WindowsCreateString( u->scheme, (UINT32)wcslen( u->scheme ), v );
}

static const IUriRuntimeClassVtbl mock_uri_vtbl =
{
    mock_uri_QI,
    mock_uri_AddRef,
    mock_uri_Release,
    mock_uri_GetIids,
    mock_uri_GetRCN,
    mock_uri_GetTL,
    mock_uri_get_str_stub, /* AbsoluteUri */
    mock_uri_get_str_stub, /* DisplayUri */
    mock_uri_get_str_stub, /* Domain */
    mock_uri_get_str_stub, /* Extension */
    mock_uri_get_str_stub, /* Fragment */
    mock_uri_get_str_stub, /* Host */
    mock_uri_get_str_stub, /* Password */
    mock_uri_get_str_stub, /* Path */
    mock_uri_get_str_stub, /* Query */
    mock_uri_get_query_parsed, /* QueryParsed */
    mock_uri_get_RawUri,
    mock_uri_get_SchemeName,
    mock_uri_get_str_stub, /* UserName */
    mock_uri_get_int_stub, /* Port */
    mock_uri_get_bool_stub, /* Suspicious */
    mock_uri_equals,
    mock_uri_combine,
};

/* Minimal mock IStorageItem for FolderLauncherOptions ItemsToSelect vector test */
struct mock_storage_item
{
    IStorageItem IStorageItem_iface;
    LONG ref;
    const WCHAR *path;
};

static inline struct mock_storage_item *mock_si_from_iface( IStorageItem *i )
{
    return CONTAINING_RECORD( i, struct mock_storage_item, IStorageItem_iface );
}

static HRESULT WINAPI mock_si_QI( IStorageItem *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IStorageItem ))
    {
        *out = iface;
        IStorageItem_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mock_si_AddRef( IStorageItem *iface )
{
    return InterlockedIncrement( &mock_si_from_iface( iface )->ref );
}

static ULONG WINAPI mock_si_Release( IStorageItem *iface )
{
    return InterlockedDecrement( &mock_si_from_iface( iface )->ref );
}

static HRESULT WINAPI mock_si_GetIids( IStorageItem *i, ULONG *c, IID **id ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_si_GetRCN( IStorageItem *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_si_GetTL( IStorageItem *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI mock_si_Rename1( IStorageItem *i, HSTRING n, IAsyncAction **a ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_si_Rename2( IStorageItem *i, HSTRING n, NameCollisionOption o, IAsyncAction **a ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_si_Delete1( IStorageItem *i, IAsyncAction **a ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_si_Delete2( IStorageItem *i, StorageDeleteOption o, IAsyncAction **a ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_si_GetBasicProps( IStorageItem *i, __FIAsyncOperation_1_Windows__CStorage__CFileProperties__CBasicProperties **a ) { return E_NOTIMPL; }
static HRESULT WINAPI mock_si_get_Name( IStorageItem *i, HSTRING *v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_si_get_Path( IStorageItem *iface, HSTRING *v )
{
    struct mock_storage_item *m = mock_si_from_iface( iface );
    return WindowsCreateString( m->path, (UINT32)wcslen( m->path ), v );
}
static HRESULT WINAPI mock_si_get_Attributes( IStorageItem *i, FileAttributes *v ) { *v = 0; return E_NOTIMPL; }
static HRESULT WINAPI mock_si_get_DateCreated( IStorageItem *i, DateTime *v ) { v->UniversalTime = 0; return E_NOTIMPL; }
static HRESULT WINAPI mock_si_IsOfType( IStorageItem *i, StorageItemTypes t, boolean *v ) { *v = FALSE; return S_OK; }

static const IStorageItemVtbl mock_si_vtbl =
{
    mock_si_QI,
    mock_si_AddRef,
    mock_si_Release,
    mock_si_GetIids,
    mock_si_GetRCN,
    mock_si_GetTL,
    mock_si_Rename1,
    mock_si_Rename2,
    mock_si_Delete1,
    mock_si_Delete2,
    mock_si_GetBasicProps,
    mock_si_get_Name,
    mock_si_get_Path,
    mock_si_get_Attributes,
    mock_si_get_DateCreated,
    mock_si_IsOfType,
};

static void test_LauncherOptions( void )
{
    IActivationFactory *factory = NULL;
    IInspectable *insp = NULL;
    ILauncherOptions *opts = NULL;
    ILauncherOptions2 *opts2 = NULL;
    ILauncherOptions3 *opts3 = NULL;
    ILauncherOptions4 *opts4 = NULL;
    ILauncherViewOptions *vopts = NULL;
    ILauncherUIOptions *ui = NULL;
    HSTRING cls, str, out_str;
    boolean bval;
    INT32 view_pref;
    Placement placement;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_System_LauncherOptions,
                              (UINT32)wcslen( RuntimeClass_Windows_System_LauncherOptions ), &cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "Windows.System.LauncherOptions not registered.\n" );
        return;
    }

    check_interface( factory, &IID_IReferenceTracker_test, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, &insp );
    ok( hr == S_OK && insp != NULL, "ActivateInstance got hr %#lx.\n", hr );
    check_interface( insp, &IID_IReferenceTracker_test, FALSE );
    check_interface( insp, &IID_IAgileObject, TRUE );
    check_interface( insp, &IID_IMarshal, TRUE );

    hr = IInspectable_QueryInterface( insp, &IID_ILauncherOptions, (void **)&opts );
    ok( hr == S_OK, "QI ILauncherOptions got %#lx.\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_ILauncherOptions2, (void **)&opts2 );
    ok( hr == S_OK, "QI ILauncherOptions2 got %#lx.\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_ILauncherOptions3, (void **)&opts3 );
    ok( hr == S_OK, "QI ILauncherOptions3 got %#lx.\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_ILauncherOptions4, (void **)&opts4 );
    ok( hr == S_OK, "QI ILauncherOptions4 got %#lx.\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_ILauncherViewOptions, (void **)&vopts );
    ok( hr == S_OK, "QI ILauncherViewOptions got %#lx.\n", hr );

    hr = ILauncherOptions_get_TreatAsUntrusted( opts, &bval );
    ok( hr == S_OK && bval == FALSE, "default TreatAsUntrusted hr %#lx val %d.\n", hr, bval );
    hr = ILauncherOptions_put_TreatAsUntrusted( opts, TRUE );
    ok( hr == S_OK, "put_TreatAsUntrusted got %#lx.\n", hr );
    hr = ILauncherOptions_get_TreatAsUntrusted( opts, &bval );
    ok( hr == S_OK && bval == TRUE, "get_TreatAsUntrusted got %#lx val %d.\n", hr, bval );

    hr = ILauncherOptions_put_DisplayApplicationPicker( opts, TRUE );
    ok( hr == S_OK, "put_DisplayApplicationPicker got %#lx.\n", hr );
    hr = ILauncherOptions_get_DisplayApplicationPicker( opts, &bval );
    ok( hr == S_OK && bval == TRUE, "get_DisplayApplicationPicker got %#lx val %d.\n", hr, bval );

    WindowsCreateString( L"Contoso.App_12345", 17, &str );
    hr = ILauncherOptions2_put_TargetApplicationPackageFamilyName( opts2, str );
    ok( hr == S_OK, "put_TargetApplicationPackageFamilyName got %#lx.\n", hr );
    out_str = NULL;
    hr = ILauncherOptions2_get_TargetApplicationPackageFamilyName( opts2, &out_str );
    ok( hr == S_OK && out_str != NULL, "get_TargetApplicationPackageFamilyName got %#lx.\n", hr );
    ok( !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"Contoso.App_12345" ), "target pfn mismatch.\n" );
    WindowsDeleteString( out_str );
    WindowsDeleteString( str );

    hr = ILauncherOptions3_put_IgnoreAppUriHandlers( opts3, TRUE );
    ok( hr == S_OK, "put_IgnoreAppUriHandlers got %#lx.\n", hr );
    hr = ILauncherOptions3_get_IgnoreAppUriHandlers( opts3, &bval );
    ok( hr == S_OK && bval == TRUE, "get_IgnoreAppUriHandlers got %#lx val %d.\n", hr, bval );

    hr = ILauncherOptions4_put_LimitPickerToCurrentAppAndAppUriHandlers( opts4, TRUE );
    ok( hr == S_OK, "put_LimitPicker got %#lx.\n", hr );
    hr = ILauncherOptions4_get_LimitPickerToCurrentAppAndAppUriHandlers( opts4, &bval );
    ok( hr == S_OK && bval == TRUE, "get_LimitPicker got %#lx val %d.\n", hr, bval );

    hr = ILauncherViewOptions_put_DesiredRemainingView( vopts, 2 );
    ok( hr == S_OK, "put_DesiredRemainingView got %#lx.\n", hr );
    hr = ILauncherViewOptions_get_DesiredRemainingView( vopts, &view_pref );
    ok( hr == S_OK && view_pref == 2, "get_DesiredRemainingView got %#lx val %d.\n", hr, view_pref );

    hr = ILauncherOptions_get_UI( opts, &ui );
    ok( hr == S_OK && ui != NULL, "get_UI got %#lx.\n", hr );
    check_interface( ui, &IID_IReferenceTracker_test, FALSE );
    hr = ILauncherUIOptions_get_PreferredPlacement( ui, &placement );
    ok( hr == S_OK && placement == Placement_Default, "default placement got %#lx val %d.\n", hr, placement );
    hr = ILauncherUIOptions_put_PreferredPlacement( ui, Placement_Above );
    ok( hr == S_OK, "put_PreferredPlacement got %#lx.\n", hr );
    hr = ILauncherUIOptions_get_PreferredPlacement( ui, &placement );
    ok( hr == S_OK && placement == Placement_Above, "get_PreferredPlacement got %#lx val %d.\n", hr, placement );

    ILauncherUIOptions_Release( ui );
    ILauncherViewOptions_Release( vopts );
    ILauncherOptions4_Release( opts4 );
    ILauncherOptions3_Release( opts3 );
    ILauncherOptions2_Release( opts2 );
    ILauncherOptions_Release( opts );
    IInspectable_Release( insp );
    IActivationFactory_Release( factory );
}

static void test_FolderLauncherOptions( void )
{
    IActivationFactory *factory = NULL;
    IInspectable *insp = NULL;
    IFolderLauncherOptions *fopts = NULL;
    ILauncherViewOptions *vopts = NULL;
    __FIVector_1_Windows__CStorage__CIStorageItem *vec = NULL;
    __FIVectorView_1_Windows__CStorage__CIStorageItem *view = NULL;
    __FIIterable_1_Windows__CStorage__CIStorageItem *iterable = NULL;
    __FIIterator_1_Windows__CStorage__CIStorageItem *iter = NULL;
    struct mock_storage_item item1 = { { &mock_si_vtbl }, 1, L"C:\\test1.txt" };
    struct mock_storage_item item2 = { { &mock_si_vtbl }, 1, L"C:\\test2.txt" };
    IStorageItem *got = NULL;
    UINT32 size = 0, idx = 0;
    BOOLEAN found = FALSE;
    boolean has_cur = FALSE;
    HSTRING cls;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_System_FolderLauncherOptions,
                              (UINT32)wcslen( RuntimeClass_Windows_System_FolderLauncherOptions ), &cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "Windows.System.FolderLauncherOptions not registered.\n" );
        return;
    }

    check_interface( factory, &IID_IReferenceTracker_test, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, &insp );
    ok( hr == S_OK && insp != NULL, "ActivateInstance got %#lx.\n", hr );
    check_interface( insp, &IID_IReferenceTracker_test, FALSE );

    hr = IInspectable_QueryInterface( insp, &IID_IFolderLauncherOptions, (void **)&fopts );
    ok( hr == S_OK, "QI IFolderLauncherOptions got %#lx.\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_ILauncherViewOptions, (void **)&vopts );
    ok( hr == S_OK, "QI ILauncherViewOptions got %#lx.\n", hr );

    hr = IFolderLauncherOptions_get_ItemsToSelect( fopts, &vec );
    ok( hr == S_OK && vec != NULL, "get_ItemsToSelect got %#lx.\n", hr );
    check_interface( vec, &IID_IReferenceTracker_test, FALSE );
    check_interface( vec, &IID___FIVector_1_Windows__CStorage__CIStorageItem, TRUE );

    hr = __FIVector_1_Windows__CStorage__CIStorageItem_get_Size( vec, &size );
    ok( hr == S_OK && size == 0, "initial size got %#lx, %u.\n", hr, size );

    hr = __FIVector_1_Windows__CStorage__CIStorageItem_Append( vec, &item1.IStorageItem_iface );
    ok( hr == S_OK, "Append 1 got %#lx.\n", hr );
    hr = __FIVector_1_Windows__CStorage__CIStorageItem_Append( vec, &item2.IStorageItem_iface );
    ok( hr == S_OK, "Append 2 got %#lx.\n", hr );

    hr = __FIVector_1_Windows__CStorage__CIStorageItem_get_Size( vec, &size );
    ok( hr == S_OK && size == 2, "size got %#lx, %u.\n", hr, size );

    hr = __FIVector_1_Windows__CStorage__CIStorageItem_IndexOf( vec, &item2.IStorageItem_iface, &idx, &found );
    ok( hr == S_OK && found && idx == 1, "IndexOf got %#lx, found %d, idx %u.\n", hr, found, idx );

    hr = __FIVector_1_Windows__CStorage__CIStorageItem_GetView( vec, &view );
    ok( hr == S_OK && view != NULL, "GetView got %#lx.\n", hr );
    check_interface( view, &IID_IReferenceTracker_test, FALSE );
    hr = __FIVectorView_1_Windows__CStorage__CIStorageItem_get_Size( view, &size );
    ok( hr == S_OK && size == 2, "view size got %#lx, %u.\n", hr, size );

    hr = __FIVector_1_Windows__CStorage__CIStorageItem_QueryInterface(
        vec, &IID___FIIterable_1_Windows__CStorage__CIStorageItem, (void **)&iterable );
    ok( hr == S_OK, "QI IIterable got %#lx.\n", hr );
    hr = __FIIterable_1_Windows__CStorage__CIStorageItem_First( iterable, &iter );
    ok( hr == S_OK && iter != NULL, "First got %#lx.\n", hr );
    hr = __FIIterator_1_Windows__CStorage__CIStorageItem_get_HasCurrent( iter, &has_cur );
    ok( hr == S_OK && has_cur == TRUE, "HasCurrent got %#lx, %d.\n", hr, has_cur );
    hr = __FIIterator_1_Windows__CStorage__CIStorageItem_get_Current( iter, &got );
    ok( hr == S_OK && got == &item1.IStorageItem_iface, "Current got %#lx, %p.\n", hr, got );
    if (got) IStorageItem_Release( got );

    hr = __FIVector_1_Windows__CStorage__CIStorageItem_Clear( vec );
    ok( hr == S_OK, "Clear got %#lx.\n", hr );
    hr = __FIVector_1_Windows__CStorage__CIStorageItem_get_Size( vec, &size );
    ok( hr == S_OK && size == 0, "size after Clear got %#lx, %u.\n", hr, size );

    __FIIterator_1_Windows__CStorage__CIStorageItem_Release( iter );
    __FIIterable_1_Windows__CStorage__CIStorageItem_Release( iterable );
    __FIVectorView_1_Windows__CStorage__CIStorageItem_Release( view );
    __FIVector_1_Windows__CStorage__CIStorageItem_Release( vec );
    ILauncherViewOptions_Release( vopts );
    IFolderLauncherOptions_Release( fopts );
    IInspectable_Release( insp );
    IActivationFactory_Release( factory );
}

static void test_Launcher_Statics( void )
{
    IActivationFactory *factory = NULL;
    ILauncherStatics *s1 = NULL;
    ILauncherStatics2 *s2 = NULL;
    ILauncherStatics3 *s3 = NULL;
    ILauncherStatics4 *s4 = NULL;
    ILauncherStatics5 *s5 = NULL;
    __FIAsyncOperation_1_LaunchQuerySupportStatus *qop = NULL;
    IAsyncInfo *ainfo = NULL;
    AsyncStatus astatus;
    LaunchQuerySupportStatus qstatus;
    IInspectable *handlers_insp = NULL;
    __FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo *handlers_op = NULL;
    __FIVectorView_1_Windows__CApplicationModel__CAppInfo *app_view = NULL;
    struct mock_uri https_uri = { { &mock_uri_vtbl }, 1, L"https://example.com", L"https" };
    struct mock_uri bogus_uri = { { &mock_uri_vtbl }, 1, L"kombucha-no-such-scheme-999://test", L"kombucha-no-such-scheme-999" };
    HSTRING cls, scheme;
    UINT32 size = 99;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_System_Launcher,
                              (UINT32)wcslen( RuntimeClass_Windows_System_Launcher ), &cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "Windows.System.Launcher not registered.\n" );
        return;
    }

    check_interface( factory, &IID_IReferenceTracker_test, FALSE );
    check_interface( factory, &IID_ILauncherStatics, TRUE );
    check_interface( factory, &IID_ILauncherStatics2, TRUE );
    check_interface( factory, &IID_ILauncherStatics3, TRUE );
    check_interface( factory, &IID_ILauncherStatics4, TRUE );
    check_interface( factory, &IID_ILauncherStatics5, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_ILauncherStatics, (void **)&s1 );
    ok( hr == S_OK, "QI ILauncherStatics got %#lx.\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_ILauncherStatics2, (void **)&s2 );
    ok( hr == S_OK, "QI ILauncherStatics2 got %#lx.\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_ILauncherStatics3, (void **)&s3 );
    ok( hr == S_OK, "QI ILauncherStatics3 got %#lx.\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_ILauncherStatics4, (void **)&s4 );
    ok( hr == S_OK, "QI ILauncherStatics4 got %#lx.\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_ILauncherStatics5, (void **)&s5 );
    ok( hr == S_OK, "QI ILauncherStatics5 got %#lx.\n", hr );

    /* Invalid arg checks */
    hr = ILauncherStatics_LaunchUriAsync( s1, NULL, NULL );
    ok( hr == E_INVALIDARG, "LaunchUriAsync(NULL, NULL) got %#lx.\n", hr );
    hr = ILauncherStatics3_LaunchFolderAsync( s3, NULL, NULL );
    ok( hr == E_INVALIDARG, "LaunchFolderAsync(NULL, NULL) got %#lx.\n", hr );
    hr = ILauncherStatics5_LaunchFolderPathAsync( s5, NULL, NULL );
    ok( hr == E_INVALIDARG, "LaunchFolderPathAsync(NULL, NULL) got %#lx.\n", hr );

    /* QueryUriSupportAsync for https -> Available */
    hr = ILauncherStatics2_QueryUriSupportAsync( s2, &https_uri.IUriRuntimeClass_iface,
                                                 LaunchQuerySupportType_Uri, &qop );
    ok( hr == S_OK && qop != NULL, "QueryUriSupportAsync(https) got %#lx.\n", hr );
    check_interface( qop, &IID_IReferenceTracker_test, FALSE );
    hr = __FIAsyncOperation_1_LaunchQuerySupportStatus_QueryInterface( qop, &IID_IAsyncInfo, (void **)&ainfo );
    ok( hr == S_OK, "QI IAsyncInfo got %#lx.\n", hr );
    hr = IAsyncInfo_get_Status( ainfo, &astatus );
    ok( hr == S_OK && astatus == Completed, "status got %#lx, %d.\n", hr, astatus );
    hr = __FIAsyncOperation_1_LaunchQuerySupportStatus_GetResults( qop, &qstatus );
    ok( hr == S_OK && qstatus == LaunchQuerySupportStatus_Available, "https support got %#lx, %d.\n", hr, qstatus );
    IAsyncInfo_Release( ainfo );
    __FIAsyncOperation_1_LaunchQuerySupportStatus_Release( qop );

    /* QueryUriSupportAsync for unknown scheme -> NotSupported */
    qop = NULL;
    hr = ILauncherStatics2_QueryUriSupportAsync( s2, &bogus_uri.IUriRuntimeClass_iface,
                                                 LaunchQuerySupportType_Uri, &qop );
    ok( hr == S_OK && qop != NULL, "QueryUriSupportAsync(bogus) got %#lx.\n", hr );
    hr = __FIAsyncOperation_1_LaunchQuerySupportStatus_GetResults( qop, &qstatus );
    ok( hr == S_OK && qstatus == LaunchQuerySupportStatus_NotSupported, "bogus support got %#lx, %d.\n", hr, qstatus );
    __FIAsyncOperation_1_LaunchQuerySupportStatus_Release( qop );

    /* QueryAppUriSupportAsync */
    qop = NULL;
    hr = ILauncherStatics4_QueryAppUriSupportAsync( s4, &https_uri.IUriRuntimeClass_iface, &qop );
    ok( hr == S_OK && qop != NULL, "QueryAppUriSupportAsync got %#lx.\n", hr );
    hr = __FIAsyncOperation_1_LaunchQuerySupportStatus_GetResults( qop, &qstatus );
    ok( hr == S_OK && qstatus == LaunchQuerySupportStatus_Available, "app uri support got %#lx, %d.\n", hr, qstatus );
    __FIAsyncOperation_1_LaunchQuerySupportStatus_Release( qop );

    /* FindUriSchemeHandlersAsync -> exact AppInfo VectorView PIID */
    WindowsCreateString( L"https", 5, &scheme );
    hr = ILauncherStatics2_FindUriSchemeHandlersAsync( s2, scheme, &handlers_insp );
    WindowsDeleteString( scheme );
    ok( hr == S_OK && handlers_insp != NULL, "FindUriSchemeHandlersAsync got %#lx.\n", hr );
    check_interface( handlers_insp, &IID_IReferenceTracker_test, FALSE );

    hr = IInspectable_QueryInterface(
        handlers_insp,
        &IID___FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo,
        (void **)&handlers_op );
    ok( hr == S_OK && handlers_op != NULL, "QI IAsyncOperation<IVectorView<AppInfo>> got %#lx.\n", hr );
    hr = __FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo_GetResults( handlers_op, &app_view );
    ok( hr == S_OK && app_view != NULL, "GetResults got %#lx.\n", hr );
    check_interface( app_view, &IID_IReferenceTracker_test, FALSE );
    check_interface( app_view, &IID___FIVectorView_1_Windows__CApplicationModel__CAppInfo, TRUE );
    hr = __FIVectorView_1_Windows__CApplicationModel__CAppInfo_get_Size( app_view, &size );
    ok( hr == S_OK && size == 0, "empty AppInfo view size got %#lx, %u.\n", hr, size );
    __FIVectorView_1_Windows__CApplicationModel__CAppInfo_Release( app_view );
    __FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo_Release( handlers_op );
    IInspectable_Release( handlers_insp );

    /* FindAppUriHandlersAsync */
    handlers_insp = NULL;
    hr = ILauncherStatics4_FindAppUriHandlersAsync( s4, &https_uri.IUriRuntimeClass_iface, &handlers_insp );
    ok( hr == S_OK && handlers_insp != NULL, "FindAppUriHandlersAsync got %#lx.\n", hr );
    check_interface( handlers_insp, &IID___FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo, TRUE );
    IInspectable_Release( handlers_insp );

    ILauncherStatics5_Release( s5 );
    ILauncherStatics4_Release( s4 );
    ILauncherStatics3_Release( s3 );
    ILauncherStatics2_Release( s2 );
    ILauncherStatics_Release( s1 );
    IActivationFactory_Release( factory );
}

START_TEST( launcher )
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx.\n", hr );

    test_LauncherOptions();
    test_FolderLauncherOptions();
    test_Launcher_Statics();

    RoUninitialize();
}
