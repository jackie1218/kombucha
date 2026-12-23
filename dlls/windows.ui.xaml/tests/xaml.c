/*
 * Copyright (C) 2025 Mohamad Al-Jaf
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
#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>
#include <math.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Text
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Windows_UI_Xaml
#define WIDL_using_Windows_UI_Xaml_Markup
#define WIDL_using_Windows_UI_Xaml_Data
#define WIDL_using_Windows_UI_Xaml_Media
#define WIDL_using_Windows_UI_Xaml_Documents
#define WIDL_using_Windows_UI_Xaml_Controls
#define WIDL_using_Windows_UI_Xaml_Controls_Primitives
#include "windows.foundation.h"
#include "windows.ui.h"
#include "windows.ui.text.h"
#include "windows.ui.xaml.interop.h"
#include "windows.ui.xaml.h"
#include "windows.ui.xaml.markup.h"
#include "windows.ui.xaml.data.h"
#include "windows.ui.xaml.media.h"
#include "windows.ui.xaml.documents.h"
#include "windows.ui.xaml.controls.h"
#include "windows.ui.xaml.controls.primitives.h"

#include "wine/test.h"

static const GUID IID_IReferenceTracker_test =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

#define check_interface( obj, iid, is_broken ) check_interface_( __LINE__, obj, iid, is_broken )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL is_broken )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK || broken( is_broken && hr == E_NOINTERFACE ), "got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
        IUnknown_Release( unk );
}

static HRESULT get_factory( const WCHAR *name, REFIID iid, void **out )
{
    HSTRING str;
    HRESULT hr;

    *out = NULL;
    hr = WindowsCreateString( name, wcslen( name ), &str );
    if (FAILED(hr)) return hr;
    hr = RoGetActivationFactory( str, iid, out );
    WindowsDeleteString( str );
    return hr;
}

static void test_ColorHelper( void )
{
    static const WCHAR *color_helper_statics_name = L"Windows.UI.ColorHelper";
    IColorHelperStatics *color_helper_statics = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    Color color;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( color_helper_statics_name, wcslen( color_helper_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( color_helper_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, FALSE );
    check_interface( factory, &IID_IInspectable, FALSE );
    check_interface( factory, &IID_IAgileObject, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IColorHelperStatics, (void **)&color_helper_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    memset( &color, 0, sizeof( color ) );
    hr = IColorHelperStatics_FromArgb( color_helper_statics, 255, 255, 255, 255, NULL );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    hr = IColorHelperStatics_FromArgb( color_helper_statics, 255, 255, 255, 255, &color );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( color.A == 255 && color.R == 255 && color.G == 255 && color.B == 255,
        "got color.A = %u, color.R = %u, color.G = %u, color.B = %u.\n", color.A, color.R, color.G, color.B );

    IColorHelperStatics_Release( color_helper_statics );
    IActivationFactory_Release( factory );
}

static void test_Colors_and_Helpers( void )
{
    IColorsStatics *colors = NULL;
    IFontWeightsStatics *fw = NULL;
    IThicknessHelperStatics *th = NULL;
    IGridLengthHelperStatics *gl = NULL;
    Color c;
    FontWeight w;
    Thickness t;
    GridLength g;
    boolean b;
    HRESULT hr;

    hr = get_factory( L"Windows.UI.Colors", &IID_IColorsStatics, (void **)&colors );
    if (hr == REGDB_E_CLASSNOTREG) { win_skip( "Windows.UI.Colors not registered.\n" ); return; }
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IColorsStatics_get_CornflowerBlue( colors, &c );
    ok( hr == S_OK && c.A == 0xFF && c.R == 0x64 && c.G == 0x95 && c.B == 0xED,
        "CornflowerBlue got %02x%02x%02x%02x\n", c.A, c.R, c.G, c.B );
    hr = IColorsStatics_get_Transparent( colors, &c );
    ok( hr == S_OK && c.A == 0x00, "Transparent got A=%u\n", c.A );
    IColorsStatics_Release( colors );

    hr = get_factory( L"Windows.UI.Text.FontWeights", &IID_IFontWeightsStatics, (void **)&fw );
    ok( hr == S_OK, "FontWeights got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        IFontWeightsStatics_get_Bold( fw, &w );
        ok( w.Weight == 700, "Bold weight got %u\n", w.Weight );
        IFontWeightsStatics_get_Normal( fw, &w );
        ok( w.Weight == 400, "Normal weight got %u\n", w.Weight );
        IFontWeightsStatics_Release( fw );
    }

    hr = get_factory( L"Windows.UI.Xaml.ThicknessHelper", &IID_IThicknessHelperStatics, (void **)&th );
    ok( hr == S_OK, "ThicknessHelper got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        IThicknessHelperStatics_FromUniformLength( th, 12.0, &t );
        ok( t.Left == 12.0 && t.Top == 12.0 && t.Right == 12.0 && t.Bottom == 12.0, "Thickness mismatch\n" );
        IThicknessHelperStatics_Release( th );
    }

    hr = get_factory( L"Windows.UI.Xaml.GridLengthHelper", &IID_IGridLengthHelperStatics, (void **)&gl );
    ok( hr == S_OK, "GridLengthHelper got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        IGridLengthHelperStatics_get_Auto( gl, &g );
        IGridLengthHelperStatics_GetIsAuto( gl, g, &b );
        ok( b == TRUE, "Expected Auto GridLength\n" );
        IGridLengthHelperStatics_FromPixels( gl, 48.0, &g );
        IGridLengthHelperStatics_GetIsAbsolute( gl, g, &b );
        ok( b == TRUE && g.Value == 48.0, "Expected 48px GridLength\n" );
        IGridLengthHelperStatics_Release( gl );
    }
}

/* Mock outer composable object for testing WinRT Composable Aggregation */
struct test_outer
{
    IInspectable IInspectable_iface;
    LONG ref;
    IInspectable *inner;
};

static inline struct test_outer *outer_from_iface( IInspectable *i )
{ return CONTAINING_RECORD( i, struct test_outer, IInspectable_iface ); }

static HRESULT WINAPI outer_QI( IInspectable *i, REFIID r, void **o )
{
    struct test_outer *impl = outer_from_iface( i );
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ))
    { *o = &impl->IInspectable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (impl->inner) return IInspectable_QueryInterface( impl->inner, r, o );
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI outer_AddRef( IInspectable *i ) { return InterlockedIncrement( &outer_from_iface( i )->ref ); }
static ULONG WINAPI outer_Release( IInspectable *i )
{
    struct test_outer *impl = outer_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->inner) IInspectable_Release( impl->inner );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI outer_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI outer_GetRuntimeClassName( IInspectable *i, HSTRING *n ) { return WindowsCreateString( L"Test.Outer", 10, n ); }
static HRESULT WINAPI outer_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl outer_vtbl = { outer_QI, outer_AddRef, outer_Release, outer_GetIids, outer_GetRuntimeClassName, outer_GetTrustLevel };

static void test_ComposableAggregation_and_DP( void )
{
    IDependencyObjectFactory *dof = NULL;
    IDependencyPropertyStatics *dps = NULL;
    IPropertyMetadataStatics *pms = NULL;
    IDependencyObject *dep = NULL;
    IDependencyProperty *dp = NULL;
    IPropertyMetadata *meta = NULL;
    IInspectable *unset = NULL, *val = NULL, *rt = NULL;
    struct test_outer *outer;
    TypeName prop_t = { NULL, TypeKind_Primitive };
    TypeName owner_t = { NULL, TypeKind_Metadata };
    HSTRING hname = NULL;
    HRESULT hr;

    hr = get_factory( L"Windows.UI.Xaml.DependencyObject", &IID_IDependencyObjectFactory, (void **)&dof );
    if (hr == REGDB_E_CLASSNOTREG) { win_skip( "DependencyObject not registered.\n" ); return; }
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    outer = calloc( 1, sizeof(*outer) );
    outer->IInspectable_iface.lpVtbl = &outer_vtbl;
    outer->ref = 1;

    hr = IDependencyObjectFactory_CreateInstance( dof, &outer->IInspectable_iface, &outer->inner, &dep );
    ok( hr == S_OK && outer->inner != NULL && dep != NULL, "CreateInstance failed hr %#lx\n", hr );

    /* Verify IReferenceTracker MUST return E_NOINTERFACE (NativeAOT stability rule) */
    hr = IInspectable_QueryInterface( outer->inner, &IID_IReferenceTracker_test, (void **)&rt );
    ok( hr == E_NOINTERFACE && rt == NULL, "IReferenceTracker must return E_NOINTERFACE, got %#lx\n", hr );

    /* Register custom DP and verify ReadLocalValue / SetValue / GetValue / ClearValue */
    hr = get_factory( L"Windows.UI.Xaml.DependencyProperty", &IID_IDependencyPropertyStatics, (void **)&dps );
    ok( hr == S_OK, "DP statics hr %#lx\n", hr );
    hr = get_factory( L"Windows.UI.Xaml.PropertyMetadata", &IID_IPropertyMetadataStatics, (void **)&pms );
    ok( hr == S_OK, "PropertyMetadata statics hr %#lx\n", hr );

    IDependencyPropertyStatics_get_UnsetValue( dps, &unset );
    ok( unset != NULL, "UnsetValue is NULL\n" );

    WindowsCreateString( L"TestProp", 8, &hname );
    WindowsCreateString( L"Test.Outer", 10, &owner_t.Name );
    IPropertyMetadataStatics_CreateWithDefaultValue( pms, NULL, &meta );
    hr = IDependencyPropertyStatics_Register( dps, hname, prop_t, owner_t, meta, &dp );
    ok( hr == S_OK && dp != NULL, "DP::Register failed hr %#lx\n", hr );

    hr = IDependencyObject_ReadLocalValue( dep, dp, &val );
    ok( hr == S_OK && val == unset, "Expected UnsetValue before SetValue\n" );
    if (val) IInspectable_Release( val );

    hr = IDependencyObject_SetValue( dep, dp, (IInspectable *)meta );
    ok( hr == S_OK, "SetValue failed hr %#lx\n", hr );
    val = NULL;
    hr = IDependencyObject_GetValue( dep, dp, &val );
    ok( hr == S_OK && val == (IInspectable *)meta, "GetValue mismatch\n" );
    if (val) IInspectable_Release( val );

    hr = IDependencyObject_ClearValue( dep, dp );
    ok( hr == S_OK, "ClearValue failed hr %#lx\n", hr );
    val = NULL;
    hr = IDependencyObject_ReadLocalValue( dep, dp, &val );
    ok( hr == S_OK && val == unset, "Expected UnsetValue after ClearValue\n" );
    if (val) IInspectable_Release( val );

    WindowsDeleteString( hname );
    WindowsDeleteString( owner_t.Name );
    IPropertyMetadata_Release( meta );
    IDependencyProperty_Release( dp );
    IInspectable_Release( unset );
    IPropertyMetadataStatics_Release( pms );
    IDependencyPropertyStatics_Release( dps );
    IDependencyObject_Release( dep );
    IInspectable_Release( &outer->IInspectable_iface );
    IDependencyObjectFactory_Release( dof );
}

static void test_ResourceDictionary_and_Layout( void )
{
    IResourceDictionaryFactory *rdf = NULL;
    IResourceDictionary *rd = NULL, *merged = NULL;
    IMap_IInspectable_IInspectable *rd_map = NULL, *merged_map = NULL;
    IVector_ResourceDictionary *merged_vec = NULL;
    IFrameworkElementFactory *fef = NULL;
    IFrameworkElement *fe = NULL;
    IUIElement *uie = NULL;
    IPropertyValueStatics *pvs = NULL;
    IInspectable *k = NULL, *v1 = NULL, *v2 = NULL, *out_v = NULL;
    HSTRING hk = NULL, hname = NULL;
    Size avail = { 800.0f, 600.0f }, des;
    Rect final_rc = { 0.0f, 0.0f, 800.0f, 600.0f };
    DOUBLE aw = 0.0, ah = 0.0;
    boolean rep = FALSE;
    HRESULT hr;

    hr = get_factory( L"Windows.UI.Xaml.ResourceDictionary", &IID_IResourceDictionaryFactory, (void **)&rdf );
    if (hr == REGDB_E_CLASSNOTREG) { win_skip( "ResourceDictionary not registered.\n" ); return; }
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    IResourceDictionaryFactory_CreateInstance( rdf, NULL, NULL, &rd );
    IResourceDictionaryFactory_CreateInstance( rdf, NULL, NULL, &merged );
    ok( rd != NULL && merged != NULL, "ResourceDictionary creation failed\n" );

    IResourceDictionary_QueryInterface( rd, &IID_IMap_IInspectable_IInspectable, (void **)&rd_map );
    IResourceDictionary_QueryInterface( merged, &IID_IMap_IInspectable_IInspectable, (void **)&merged_map );
    IResourceDictionary_get_MergedDictionaries( rd, &merged_vec );
    ok( rd_map && merged_map && merged_vec, "ResourceDictionary interfaces missing\n" );

    if (SUCCEEDED(get_factory( L"Windows.Foundation.PropertyValue", &IID_IPropertyValueStatics, (void **)&pvs )))
    {
        WindowsCreateString( L"AccentColor", 11, &hk );
        IPropertyValueStatics_CreateString( pvs, hk, &k );
        IPropertyValueStatics_CreateInt32( pvs, 42, &v1 );
        IPropertyValueStatics_CreateInt32( pvs, 99, &v2 );

        IMap_IInspectable_IInspectable_Insert( merged_map, k, v1, &rep );
        IVector_ResourceDictionary_Append( merged_vec, merged );
        hr = IMap_IInspectable_IInspectable_Lookup( rd_map, k, &out_v );
        ok( hr == S_OK && out_v == v1, "Merged lookup failed hr %#lx\n", hr );
        if (out_v) IInspectable_Release( out_v );

        /* Local entry overrides merged */
        IMap_IInspectable_IInspectable_Insert( rd_map, k, v2, &rep );
        out_v = NULL;
        hr = IMap_IInspectable_IInspectable_Lookup( rd_map, k, &out_v );
        ok( hr == S_OK && out_v == v2, "Local override lookup failed hr %#lx\n", hr );
        if (out_v) IInspectable_Release( out_v );

        IInspectable_Release( k );
        IInspectable_Release( v1 );
        IInspectable_Release( v2 );
        WindowsDeleteString( hk );
        IPropertyValueStatics_Release( pvs );
    }

    IVector_ResourceDictionary_Release( merged_vec );
    IMap_IInspectable_IInspectable_Release( merged_map );
    IMap_IInspectable_IInspectable_Release( rd_map );
    IResourceDictionary_Release( merged );
    IResourceDictionary_Release( rd );
    IResourceDictionaryFactory_Release( rdf );

    /* FrameworkElement layout & FindName */
    hr = get_factory( L"Windows.UI.Xaml.FrameworkElement", &IID_IFrameworkElementFactory, (void **)&fef );
    ok( hr == S_OK, "FrameworkElement factory hr %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        IFrameworkElementFactory_CreateInstance( fef, NULL, NULL, &fe );
        IFrameworkElement_put_Width( fe, 200.0 );
        IFrameworkElement_put_Height( fe, 100.0 );
        WindowsCreateString( L"RootBox", 7, &hname );
        IFrameworkElement_put_Name( fe, hname );

        IFrameworkElement_QueryInterface( fe, &IID_IUIElement, (void **)&uie );
        IUIElement_Measure( uie, avail );
        IUIElement_get_DesiredSize( uie, &des );
        ok( des.Width == 200.0f && des.Height == 100.0f, "DesiredSize got %.1fx%.1f\n", des.Width, des.Height );

        IUIElement_Arrange( uie, final_rc );
        IFrameworkElement_get_ActualWidth( fe, &aw );
        IFrameworkElement_get_ActualHeight( fe, &ah );
        ok( aw == 200.0 && ah == 100.0, "ActualSize got %.1fx%.1f\n", aw, ah );

        out_v = NULL;
        hr = IFrameworkElement_FindName( fe, hname, &out_v );
        ok( hr == S_OK && out_v != NULL, "FindName failed hr %#lx\n", hr );
        if (out_v) IInspectable_Release( out_v );

        WindowsDeleteString( hname );
        IUIElement_Release( uie );
        IFrameworkElement_Release( fe );
        IFrameworkElementFactory_Release( fef );
    }
}

static void test_XamlReader_XML( void )
{
    IXamlReaderStatics *reader = NULL;
    IInspectable *root = NULL;
    IResourceDictionary *rd = NULL;
    IMap_IInspectable_IInspectable *mp = NULL;
    HSTRING hxaml = NULL;
    UINT32 sz = 0;
    HRESULT hr;
    static const WCHAR sample_xaml[] =
        L"<ResourceDictionary xmlns=\"http://schemas.microsoft.com/winfx/2006/xaml/presentation\" "
        L"xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\">"
        L"  <Style x:Key=\"PrimaryStyle\" TargetType=\"FrameworkElement\" />"
        L"</ResourceDictionary>";

    hr = get_factory( L"Windows.UI.Xaml.Markup.XamlReader", &IID_IXamlReaderStatics, (void **)&reader );
    if (hr == REGDB_E_CLASSNOTREG) { win_skip( "XamlReader not registered.\n" ); return; }
    ok( hr == S_OK, "XamlReader factory hr %#lx\n", hr );

    WindowsCreateString( sample_xaml, wcslen( sample_xaml ), &hxaml );
    hr = IXamlReaderStatics_Load( reader, hxaml, &root );
    WindowsDeleteString( hxaml );
    ok( hr == S_OK && root != NULL, "XamlReader::Load failed hr %#lx\n", hr );
    if (root)
    {
        hr = IInspectable_QueryInterface( root, &IID_IResourceDictionary, (void **)&rd );
        ok( hr == S_OK && rd != NULL, "Expected ResourceDictionary root, hr %#lx\n", hr );
        if (rd)
        {
            IResourceDictionary_QueryInterface( rd, &IID_IMap_IInspectable_IInspectable, (void **)&mp );
            if (mp)
            {
                IMap_IInspectable_IInspectable_get_Size( mp, &sz );
                ok( sz == 1, "Expected 1 resource entry in parsed dictionary, got %u\n", sz );
                IMap_IInspectable_IInspectable_Release( mp );
            }
            IResourceDictionary_Release( rd );
        }
        IInspectable_Release( root );
    }
    IXamlReaderStatics_Release( reader );
}

static const GUID IID_IAutoSuggestBoxTextChangedEventArgs_test =
    { 0x3a6f7254, 0x1ed5, 0x4bc5, { 0xa0, 0x60, 0x65, 0x55, 0x30, 0xbc, 0xa6, 0xba } };

typedef struct test_asb_tc_args test_asb_tc_args;
typedef struct test_asb_tc_args_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_asb_tc_args *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( test_asb_tc_args * );
    ULONG (STDMETHODCALLTYPE *Release)( test_asb_tc_args * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( test_asb_tc_args *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( test_asb_tc_args *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( test_asb_tc_args *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_Reason)( test_asb_tc_args *, INT32 * );
    HRESULT (STDMETHODCALLTYPE *put_Reason)( test_asb_tc_args *, INT32 );
    HRESULT (STDMETHODCALLTYPE *CheckCurrent)( test_asb_tc_args *, boolean * );
} test_asb_tc_args_vtbl;
struct test_asb_tc_args { const test_asb_tc_args_vtbl *lpVtbl; };

typedef struct test_asb_tc_delegate test_asb_tc_delegate;
typedef struct test_asb_tc_delegate_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_asb_tc_delegate *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( test_asb_tc_delegate * );
    ULONG (STDMETHODCALLTYPE *Release)( test_asb_tc_delegate * );
    HRESULT (STDMETHODCALLTYPE *Invoke)( test_asb_tc_delegate *, IAutoSuggestBox *, IInspectable * );
} test_asb_tc_delegate_vtbl;
struct test_asb_tc_delegate { const test_asb_tc_delegate_vtbl *lpVtbl; };

struct test_asb_tc_handler
{
    test_asb_tc_delegate iface;
    LONG ref;
    int calls;
    IAutoSuggestBox *last_sender;
    INT32 last_reason;
    boolean last_check_current;
};

static HRESULT WINAPI test_tc_QI( test_asb_tc_delegate *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject ))
    {
        *o = i;
        InterlockedIncrement( &CONTAINING_RECORD( i, struct test_asb_tc_handler, iface )->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI test_tc_AddRef( test_asb_tc_delegate *i )
{
    return InterlockedIncrement( &CONTAINING_RECORD( i, struct test_asb_tc_handler, iface )->ref );
}
static ULONG WINAPI test_tc_Release( test_asb_tc_delegate *i )
{
    return InterlockedDecrement( &CONTAINING_RECORD( i, struct test_asb_tc_handler, iface )->ref );
}
static HRESULT WINAPI test_tc_Invoke( test_asb_tc_delegate *i, IAutoSuggestBox *sender, IInspectable *args )
{
    struct test_asb_tc_handler *h = CONTAINING_RECORD( i, struct test_asb_tc_handler, iface );
    test_asb_tc_args *tc = NULL;
    h->calls++;
    h->last_sender = sender;
    if (args && SUCCEEDED(IInspectable_QueryInterface( args, &IID_IAutoSuggestBoxTextChangedEventArgs_test, (void **)&tc )) && tc)
    {
        tc->lpVtbl->get_Reason( tc, &h->last_reason );
        tc->lpVtbl->CheckCurrent( tc, &h->last_check_current );
        tc->lpVtbl->Release( tc );
    }
    return S_OK;
}
static const test_asb_tc_delegate_vtbl test_tc_vtbl =
{ test_tc_QI, test_tc_AddRef, test_tc_Release, test_tc_Invoke };

static void test_AutoSuggestBox_and_UnloadObject( void )
{
    static const GUID IID_IAutoSuggestBox4_test =
        { 0xc22df897, 0xa3e8, 0x5051, { 0xb3, 0xcc, 0xb5, 0xf0, 0xf5, 0x26, 0x29, 0x50 } };
    IActivationFactory *af = NULL;
    IInspectable *insp = NULL;
    IAutoSuggestBox *asb = NULL;
    HSTRING htxt = NULL, hout = NULL;
    EventRegistrationToken tok = { 0 };
    struct test_asb_tc_handler tc_handler = { { &test_tc_vtbl }, 1, 0, NULL, -1, FALSE };
    boolean is_open = TRUE;
    HRESULT hr;

    hr = get_factory( L"Windows.UI.Xaml.Controls.AutoSuggestBox", &IID_IActivationFactory, (void **)&af );
    if (hr == REGDB_E_CLASSNOTREG) { win_skip( "AutoSuggestBox not registered.\n" ); return; }
    ok( hr == S_OK, "AutoSuggestBox factory hr %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( af, &insp );
    IActivationFactory_Release( af );
    ok( hr == S_OK && insp != NULL, "ActivateInstance hr %#lx\n", hr );
    if (FAILED(hr) || !insp) return;

    hr = IInspectable_QueryInterface( insp, &IID_IAutoSuggestBox, (void **)&asb );
    ok( hr == S_OK && asb != NULL, "QI IAutoSuggestBox hr %#lx\n", hr );
    check_interface( insp, &IID_IAutoSuggestBox4_test, FALSE );

    if (asb)
    {
        hr = IAutoSuggestBox_add_TextChanged( asb, (IInspectable *)&tc_handler.iface, &tok );
        ok( hr == S_OK, "add_TextChanged hr %#lx\n", hr );

        WindowsCreateString( L"spotify", 7, &htxt );
        hr = IAutoSuggestBox_put_Text( asb, htxt );
        ok( hr == S_OK, "put_Text hr %#lx\n", hr );
        ok( tc_handler.calls == 1, "expected 1 TextChanged call, got %d\n", tc_handler.calls );
        ok( tc_handler.last_sender == asb, "expected IAutoSuggestBox sender %p, got %p\n", asb, tc_handler.last_sender );
        ok( tc_handler.last_reason == 1, /* ProgrammaticChange */
            "expected ProgrammaticChange(1), got %d\n", tc_handler.last_reason );
        ok( tc_handler.last_check_current == TRUE, "expected CheckCurrent TRUE\n" );

        hr = IAutoSuggestBox_get_Text( asb, &hout );
        ok( hr == S_OK && hout && !wcscmp( WindowsGetStringRawBuffer( hout, NULL ), L"spotify" ),
            "get_Text mismatch hr %#lx\n", hr );
        if (hout) WindowsDeleteString( hout );
        WindowsDeleteString( htxt );

        hr = IAutoSuggestBox_get_IsSuggestionListOpen( asb, &is_open );
        ok( hr == S_OK && is_open == FALSE, "initial IsSuggestionListOpen=%d\n", is_open );
        hr = IAutoSuggestBox_put_IsSuggestionListOpen( asb, TRUE );
        ok( hr == S_OK, "put_IsSuggestionListOpen(TRUE) hr %#lx\n", hr );
        hr = IAutoSuggestBox_get_IsSuggestionListOpen( asb, &is_open );
        ok( hr == S_OK && is_open == TRUE, "expected IsSuggestionListOpen TRUE\n" );
        IAutoSuggestBox_put_IsSuggestionListOpen( asb, FALSE );

        IAutoSuggestBox_remove_TextChanged( asb, tok );
        IAutoSuggestBox_Release( asb );
    }
    IInspectable_Release( insp );

    /* Verify XamlMarkupHelper::UnloadObject cleanly detaches from Panel.Children and FindName re-attaches without duplicates */
    {
        IXamlMarkupHelperStatics *xmh = NULL;
        IActivationFactory *grid_af = NULL, *tb_af = NULL;
        IInspectable *grid_insp = NULL, *tb_insp = NULL, *found = NULL;
        IPanel *panel = NULL;
        IVector_UIElement *children = NULL;
        IFrameworkElement *grid_fe = NULL, *tb_fe = NULL;
        IUIElement *tb_uie = NULL;
        IDependencyObject *tb_dep = NULL;
        HSTRING hname = NULL;
        UINT32 sz = 99;

        if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.Markup.XamlMarkupHelper", &IID_IXamlMarkupHelperStatics, (void **)&xmh )) && xmh &&
            SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.Grid", &IID_IActivationFactory, (void **)&grid_af )) && grid_af &&
            SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.TextBlock", &IID_IActivationFactory, (void **)&tb_af )) && tb_af)
        {
            IActivationFactory_ActivateInstance( grid_af, &grid_insp );
            IActivationFactory_ActivateInstance( tb_af, &tb_insp );
            if (grid_insp && tb_insp)
            {
                IInspectable_QueryInterface( grid_insp, &IID_IPanel, (void **)&panel );
                IInspectable_QueryInterface( grid_insp, &IID_IFrameworkElement, (void **)&grid_fe );
                IInspectable_QueryInterface( tb_insp, &IID_IFrameworkElement, (void **)&tb_fe );
                IInspectable_QueryInterface( tb_insp, &IID_IUIElement, (void **)&tb_uie );
                IInspectable_QueryInterface( tb_insp, &IID_IDependencyObject, (void **)&tb_dep );
                WindowsCreateString( L"DeferredChild", 13, &hname );
                if (tb_fe) IFrameworkElement_put_Name( tb_fe, hname );
                if (panel && tb_uie && SUCCEEDED(IPanel_get_Children( panel, &children )) && children)
                {
                    IVector_UIElement_Append( children, tb_uie );
                    IVector_UIElement_get_Size( children, &sz );
                    ok( sz == 1, "expected 1 child before UnloadObject, got %u\n", sz );

                    hr = IXamlMarkupHelperStatics_UnloadObject( xmh, tb_dep );
                    ok( hr == S_OK, "UnloadObject hr %#lx\n", hr );
                    IVector_UIElement_get_Size( children, &sz );
                    ok( sz == 0, "expected 0 children after UnloadObject, got %u\n", sz );

                    hr = IFrameworkElement_FindName( grid_fe, hname, &found );
                    ok( hr == S_OK && found != NULL, "FindName after UnloadObject hr %#lx found=%p\n", hr, found );
                    if (found) IInspectable_Release( found );
                    IVector_UIElement_get_Size( children, &sz );
                    ok( sz == 1, "expected 1 child after FindName re-attach, got %u\n", sz );

                    IVector_UIElement_Release( children );
                }
                if (hname) WindowsDeleteString( hname );
                if (tb_dep) IDependencyObject_Release( tb_dep );
                if (tb_uie) IUIElement_Release( tb_uie );
                if (tb_fe) IFrameworkElement_Release( tb_fe );
                if (grid_fe) IFrameworkElement_Release( grid_fe );
                if (panel) IPanel_Release( panel );
            }
            if (tb_insp) IInspectable_Release( tb_insp );
            if (grid_insp) IInspectable_Release( grid_insp );
        }
        if (tb_af) IActivationFactory_Release( tb_af );
        if (grid_af) IActivationFactory_Release( grid_af );
        if (xmh) IXamlMarkupHelperStatics_Release( xmh );
    }
}

static void test_Theme_and_ThemeDictionaries( void )
{
    IActivationFactory *grid_af = NULL, *pop_af = NULL, *border_af = NULL, *rd_af = NULL, *scb_af = NULL;
    IInspectable *grid_i = NULL, *pop_i = NULL, *border_i = NULL;
    IPanel *panel = NULL;
    IVector_UIElement *children = NULL;
    IFrameworkElement2 *grid_fe2 = NULL, *border_fe2 = NULL;
    IFrameworkElement6 *grid_fe6 = NULL, *border_fe6 = NULL;
    IPopup *pop = NULL;
    IUIElement *pop_ui = NULL, *border_ui = NULL;
    ElementTheme eth = ElementTheme_Default;
    HRESULT hr;

    /* 1. FrameworkElement.RequestedTheme & ActualTheme inheritance through Popup subtrees */
    if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.Grid", &IID_IActivationFactory, (void **)&grid_af )) &&
        SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.Primitives.Popup", &IID_IActivationFactory, (void **)&pop_af )) &&
        SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.Border", &IID_IActivationFactory, (void **)&border_af )))
    {
        IActivationFactory_ActivateInstance( grid_af, &grid_i );
        IActivationFactory_ActivateInstance( pop_af, &pop_i );
        IActivationFactory_ActivateInstance( border_af, &border_i );
        if (grid_i && pop_i && border_i)
        {
            IInspectable_QueryInterface( grid_i, &IID_IPanel, (void **)&panel );
            IInspectable_QueryInterface( grid_i, &IID_IFrameworkElement2, (void **)&grid_fe2 );
            IInspectable_QueryInterface( grid_i, &IID_IFrameworkElement6, (void **)&grid_fe6 );
            IInspectable_QueryInterface( pop_i, &IID_IPopup, (void **)&pop );
            IInspectable_QueryInterface( pop_i, &IID_IUIElement, (void **)&pop_ui );
            IInspectable_QueryInterface( border_i, &IID_IUIElement, (void **)&border_ui );
            IInspectable_QueryInterface( border_i, &IID_IFrameworkElement2, (void **)&border_fe2 );
            IInspectable_QueryInterface( border_i, &IID_IFrameworkElement6, (void **)&border_fe6 );

            if (panel && pop && pop_ui && border_ui && grid_fe2 && grid_fe6 && border_fe2 && border_fe6)
            {
                if (SUCCEEDED(IPanel_get_Children( panel, &children )) && children)
                {
                    IVector_UIElement_Append( children, pop_ui );
                    IPopup_put_Child( pop, border_ui );

                    hr = IFrameworkElement2_put_RequestedTheme( grid_fe2, ElementTheme_Dark );
                    ok( hr == S_OK, "put_RequestedTheme(Dark) hr %#lx\n", hr );
                    hr = IFrameworkElement6_get_ActualTheme( grid_fe6, &eth );
                    ok( hr == S_OK && eth == ElementTheme_Dark, "grid ActualTheme=%d expected Dark\n", eth );
                    hr = IFrameworkElement6_get_ActualTheme( border_fe6, &eth );
                    ok( hr == S_OK && eth == ElementTheme_Dark, "popup child ActualTheme=%d expected Dark\n", eth );

                    hr = IFrameworkElement2_put_RequestedTheme( grid_fe2, ElementTheme_Light );
                    ok( hr == S_OK, "put_RequestedTheme(Light) hr %#lx\n", hr );
                    hr = IFrameworkElement6_get_ActualTheme( border_fe6, &eth );
                    ok( hr == S_OK && eth == ElementTheme_Light, "popup child ActualTheme=%d expected Light\n", eth );

                    hr = IFrameworkElement2_put_RequestedTheme( border_fe2, ElementTheme_Dark );
                    ok( hr == S_OK, "child put_RequestedTheme(Dark) hr %#lx\n", hr );
                    hr = IFrameworkElement6_get_ActualTheme( border_fe6, &eth );
                    ok( hr == S_OK && eth == ElementTheme_Dark, "overridden popup child ActualTheme=%d expected Dark\n", eth );

                    IVector_UIElement_Release( children );
                }
            }
            if (border_fe6) IFrameworkElement6_Release( border_fe6 );
            if (border_fe2) IFrameworkElement2_Release( border_fe2 );
            if (border_ui) IUIElement_Release( border_ui );
            if (pop_ui) IUIElement_Release( pop_ui );
            if (pop) IPopup_Release( pop );
            if (grid_fe6) IFrameworkElement6_Release( grid_fe6 );
            if (grid_fe2) IFrameworkElement2_Release( grid_fe2 );
            if (panel) IPanel_Release( panel );
        }
        if (border_i) IInspectable_Release( border_i );
        if (pop_i) IInspectable_Release( pop_i );
        if (grid_i) IInspectable_Release( grid_i );
    }
    if (border_af) IActivationFactory_Release( border_af );
    if (pop_af) IActivationFactory_Release( pop_af );
    if (grid_af) IActivationFactory_Release( grid_af );

    /* 2. ResourceDictionary.ThemeDictionaries lookup for Light vs Default(Dark) */
    if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.ResourceDictionary", &IID_IActivationFactory, (void **)&rd_af )) &&
        SUCCEEDED(get_factory( L"Windows.UI.Xaml.Media.SolidColorBrush", &IID_IActivationFactory, (void **)&scb_af )))
    {
        IInspectable *root_i = NULL, *def_i = NULL, *light_i = NULL, *b_dark_i = NULL, *b_light_i = NULL;
        IResourceDictionary *root_rd = NULL;
        IMap_IInspectable_IInspectable *root_map = NULL, *td_map = NULL, *def_map = NULL, *light_map = NULL;
        ISolidColorBrush *b_dark = NULL, *b_light = NULL;
        IPropertyValueStatics *pvs = NULL;

        IActivationFactory_ActivateInstance( rd_af, &root_i );
        IActivationFactory_ActivateInstance( rd_af, &def_i );
        IActivationFactory_ActivateInstance( rd_af, &light_i );
        IActivationFactory_ActivateInstance( scb_af, &b_dark_i );
        IActivationFactory_ActivateInstance( scb_af, &b_light_i );
        get_factory( L"Windows.Foundation.PropertyValue", &IID_IPropertyValueStatics, (void **)&pvs );

        if (root_i && def_i && light_i && b_dark_i && b_light_i && pvs)
        {
            IInspectable_QueryInterface( root_i, &IID_IResourceDictionary, (void **)&root_rd );
            IInspectable_QueryInterface( root_i, &IID_IMap_IInspectable_IInspectable, (void **)&root_map );
            IInspectable_QueryInterface( def_i, &IID_IMap_IInspectable_IInspectable, (void **)&def_map );
            IInspectable_QueryInterface( light_i, &IID_IMap_IInspectable_IInspectable, (void **)&light_map );
            IInspectable_QueryInterface( b_dark_i, &IID_ISolidColorBrush, (void **)&b_dark );
            IInspectable_QueryInterface( b_light_i, &IID_ISolidColorBrush, (void **)&b_light );

            if (root_rd && root_map && def_map && light_map && b_dark && b_light)
            {
                Color c_dark = { 255, 44, 44, 44 }, c_light = { 255, 249, 249, 249 }, c_out = { 0, 0, 0, 0 };
                HSTRING hk_def = NULL, hk_light = NULL, hk_res = NULL;
                IInspectable *k_def = NULL, *k_light = NULL, *k_res = NULL, *found = NULL;
                boolean rep = FALSE;

                ISolidColorBrush_put_Color( b_dark, c_dark );
                ISolidColorBrush_put_Color( b_light, c_light );
                WindowsCreateString( L"Default", 7, &hk_def );
                WindowsCreateString( L"Light", 5, &hk_light );
                WindowsCreateString( L"AutoSuggestBoxSuggestionsListBackground", 39, &hk_res );
                IPropertyValueStatics_CreateString( pvs, hk_def, &k_def );
                IPropertyValueStatics_CreateString( pvs, hk_light, &k_light );
                IPropertyValueStatics_CreateString( pvs, hk_res, &k_res );

                IMap_IInspectable_IInspectable_Insert( def_map, k_res, b_dark_i, &rep );
                IMap_IInspectable_IInspectable_Insert( light_map, k_res, b_light_i, &rep );

                if (SUCCEEDED(IResourceDictionary_get_ThemeDictionaries( root_rd, &td_map )) && td_map)
                {
                    IMap_IInspectable_IInspectable_Insert( td_map, k_def, def_i, &rep );
                    IMap_IInspectable_IInspectable_Insert( td_map, k_light, light_i, &rep );

                    hr = IMap_IInspectable_IInspectable_Lookup( root_map, k_res, &found );
                    ok( hr == S_OK && found != NULL, "ThemeDictionaries Lookup hr %#lx\n", hr );
                    if (found)
                    {
                        ISolidColorBrush *fb = NULL;
                        if (SUCCEEDED(IInspectable_QueryInterface( found, &IID_ISolidColorBrush, (void **)&fb )) && fb)
                        {
                            ISolidColorBrush_get_Color( fb, &c_out );
                            ok( (c_out.R == 249 && c_out.G == 249 && c_out.B == 249) ||
                                (c_out.R == 44 && c_out.G == 44 && c_out.B == 44),
                                "unexpected theme brush RGB=(%u,%u,%u)\n", c_out.R, c_out.G, c_out.B );
                            ISolidColorBrush_Release( fb );
                        }
                        IInspectable_Release( found );
                    }
                    IMap_IInspectable_IInspectable_Release( td_map );
                }
                if (k_def) IInspectable_Release( k_def );
                if (k_light) IInspectable_Release( k_light );
                if (k_res) IInspectable_Release( k_res );
                WindowsDeleteString( hk_def );
                WindowsDeleteString( hk_light );
                WindowsDeleteString( hk_res );
            }
            if (b_light) ISolidColorBrush_Release( b_light );
            if (b_dark) ISolidColorBrush_Release( b_dark );
            if (light_map) IMap_IInspectable_IInspectable_Release( light_map );
            if (def_map) IMap_IInspectable_IInspectable_Release( def_map );
            if (root_map) IMap_IInspectable_IInspectable_Release( root_map );
            if (root_rd) IResourceDictionary_Release( root_rd );
        }
        if (pvs) IPropertyValueStatics_Release( pvs );
        if (b_light_i) IInspectable_Release( b_light_i );
        if (b_dark_i) IInspectable_Release( b_dark_i );
        if (light_i) IInspectable_Release( light_i );
        if (def_i) IInspectable_Release( def_i );
        if (root_i) IInspectable_Release( root_i );
    }
    if (scb_af) IActivationFactory_Release( scb_af );
    if (rd_af) IActivationFactory_Release( rd_af );
}

static void test_RichTextBlock_and_Inlines(void)
{
    IActivationFactory *af = NULL;
    IInspectable *rtb_i = NULL, *para_i = NULL, *hl_i = NULL, *run_i = NULL, *iuc_i = NULL, *tb_i = NULL;
    IRichTextBlock *rtb = NULL;
    IUIElement *rtb_ui = NULL, *tb_ui = NULL, *child_out = NULL;
    IParagraph *para = NULL;
    IBlock *para_blk = NULL;
    ISpan *hl_span = NULL;
    IInline *hl_inl = NULL, *run_inl = NULL, *iuc_inl = NULL;
    IRun *run = NULL;
    IInlineUIContainer *iuc = NULL;
    ITextBlock *tb = NULL;
    IVector_Block *blocks = NULL;
    IVector_Inline *para_inls = NULL, *hl_inls = NULL, *tb_inls = NULL;
    Size avail = { 300.0f, 200.0f }, des = { 0.0f, 0.0f };
    HSTRING h;
    HRESULT hr;

    /* RichTextBlock + Paragraph + Hyperlink (ISpan) + Run + InlineUIContainer */
    WindowsCreateString( L"Windows.UI.Xaml.Controls.RichTextBlock", 38, &h );
    hr = RoGetActivationFactory( h, &IID_IActivationFactory, (void **)&af );
    WindowsDeleteString( h );
    if (FAILED(hr)) return;
    hr = IActivationFactory_ActivateInstance( af, &rtb_i );
    IActivationFactory_Release( af );
    ok( hr == S_OK && rtb_i != NULL, "RichTextBlock activate hr %#lx\n", hr );

    hr = IInspectable_QueryInterface( rtb_i, &IID_IRichTextBlock, (void **)&rtb );
    ok( hr == S_OK, "QI IRichTextBlock hr %#lx\n", hr );
    hr = IInspectable_QueryInterface( rtb_i, &IID_IUIElement, (void **)&rtb_ui );
    ok( hr == S_OK, "QI IUIElement hr %#lx\n", hr );

    WindowsCreateString( L"Windows.UI.Xaml.Documents.Paragraph", 35, &h );
    hr = RoGetActivationFactory( h, &IID_IActivationFactory, (void **)&af );
    WindowsDeleteString( h );
    ok( hr == S_OK, "Paragraph factory hr %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( af, &para_i );
    IActivationFactory_Release( af );
    ok( hr == S_OK, "Paragraph activate hr %#lx\n", hr );

    WindowsCreateString( L"Windows.UI.Xaml.Documents.Hyperlink", 35, &h );
    hr = RoGetActivationFactory( h, &IID_IActivationFactory, (void **)&af );
    WindowsDeleteString( h );
    ok( hr == S_OK, "Hyperlink factory hr %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( af, &hl_i );
    IActivationFactory_Release( af );
    ok( hr == S_OK, "Hyperlink activate hr %#lx\n", hr );

    WindowsCreateString( L"Windows.UI.Xaml.Documents.Run", 29, &h );
    hr = RoGetActivationFactory( h, &IID_IActivationFactory, (void **)&af );
    WindowsDeleteString( h );
    ok( hr == S_OK, "Run factory hr %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( af, &run_i );
    IActivationFactory_Release( af );
    ok( hr == S_OK, "Run activate hr %#lx\n", hr );

    WindowsCreateString( L"Windows.UI.Xaml.Documents.InlineUIContainer", 43, &h );
    hr = RoGetActivationFactory( h, &IID_IActivationFactory, (void **)&af );
    WindowsDeleteString( h );
    ok( hr == S_OK, "InlineUIContainer factory hr %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( af, &iuc_i );
    IActivationFactory_Release( af );
    ok( hr == S_OK, "InlineUIContainer activate hr %#lx\n", hr );

    WindowsCreateString( L"Windows.UI.Xaml.Controls.TextBlock", 34, &h );
    hr = RoGetActivationFactory( h, &IID_IActivationFactory, (void **)&af );
    WindowsDeleteString( h );
    ok( hr == S_OK, "TextBlock factory hr %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( af, &tb_i );
    IActivationFactory_Release( af );
    ok( hr == S_OK, "TextBlock activate hr %#lx\n", hr );

    IInspectable_QueryInterface( para_i, &IID_IParagraph, (void **)&para );
    IInspectable_QueryInterface( para_i, &IID_IBlock, (void **)&para_blk );
    IInspectable_QueryInterface( hl_i, &IID_ISpan, (void **)&hl_span );
    IInspectable_QueryInterface( hl_i, &IID_IInline, (void **)&hl_inl );
    IInspectable_QueryInterface( run_i, &IID_IRun, (void **)&run );
    IInspectable_QueryInterface( run_i, &IID_IInline, (void **)&run_inl );
    IInspectable_QueryInterface( iuc_i, &IID_IInlineUIContainer, (void **)&iuc );
    IInspectable_QueryInterface( iuc_i, &IID_IInline, (void **)&iuc_inl );
    IInspectable_QueryInterface( tb_i, &IID_ITextBlock, (void **)&tb );
    IInspectable_QueryInterface( tb_i, &IID_IUIElement, (void **)&tb_ui );

    WindowsCreateString( L"Music", 5, &h );
    IRun_put_Text( run, h );
    WindowsDeleteString( h );

    ISpan_get_Inlines( hl_span, &hl_inls );
    ok( hl_inls != NULL, "Hyperlink Inlines NULL\n" );
    IVector_Inline_Append( hl_inls, run_inl );

    /* InlineUIContainer Child get/put */
    hr = IInlineUIContainer_put_Child( iuc, tb_ui );
    ok( hr == S_OK, "InlineUIContainer::put_Child hr %#lx\n", hr );
    hr = IInlineUIContainer_get_Child( iuc, &child_out );
    ok( hr == S_OK && child_out == tb_ui, "InlineUIContainer::get_Child hr %#lx\n", hr );
    if (child_out) IUIElement_Release( child_out );

    IParagraph_get_Inlines( para, &para_inls );
    ok( para_inls != NULL, "Paragraph Inlines NULL\n" );
    IVector_Inline_Append( para_inls, hl_inl );
    IVector_Inline_Append( para_inls, iuc_inl );

    IRichTextBlock_get_Blocks( rtb, &blocks );
    ok( blocks != NULL, "RichTextBlock Blocks NULL\n" );
    IVector_Block_Append( blocks, para_blk );

    hr = IUIElement_Measure( rtb_ui, avail );
    ok( hr == S_OK, "RichTextBlock Measure hr %#lx\n", hr );
    IUIElement_get_DesiredSize( rtb_ui, &des );
    ok( des.Width > 0.0f && des.Height > 0.0f,
        "RichTextBlock with Hyperlink+Run expected non-zero size, got (%.1f, %.1f)\n",
        des.Width, des.Height );

    /* TextBlock with recursive Hyperlink (ISpan) inline */
    ITextBlock_get_Inlines( tb, &tb_inls );
    ok( tb_inls != NULL, "TextBlock Inlines NULL\n" );
    IVector_Inline_Append( tb_inls, hl_inl );
    hr = IUIElement_Measure( tb_ui, avail );
    ok( hr == S_OK, "TextBlock Measure hr %#lx\n", hr );
    IUIElement_get_DesiredSize( tb_ui, &des );
    ok( des.Width > 0.0f && des.Height > 0.0f,
        "TextBlock with Hyperlink inline expected non-zero size, got (%.1f, %.1f)\n",
        des.Width, des.Height );

    IVector_Inline_Release( tb_inls );
    IVector_Block_Release( blocks );
    IVector_Inline_Release( para_inls );
    IVector_Inline_Release( hl_inls );
    IUIElement_Release( tb_ui );
    ITextBlock_Release( tb );
    IInline_Release( iuc_inl );
    IInlineUIContainer_Release( iuc );
    IInline_Release( run_inl );
    IRun_Release( run );
    IInline_Release( hl_inl );
    ISpan_Release( hl_span );
    IBlock_Release( para_blk );
    IParagraph_Release( para );
    IUIElement_Release( rtb_ui );
    IRichTextBlock_Release( rtb );
    IInspectable_Release( tb_i );
    IInspectable_Release( iuc_i );
    IInspectable_Release( run_i );
    IInspectable_Release( hl_i );
    IInspectable_Release( para_i );
    IInspectable_Release( rtb_i );
}

static void test_MenuFlyoutSubItem_and_StateTrigger( void )
{
    IActivationFactory *af = NULL;
    IInspectable *sub_i = NULL, *item_i = NULL, *poly_i = NULL;
    IMenuFlyoutSubItem *sub = NULL;
    IMenuFlyoutItemBase *item_base = NULL;
    IVector_MenuFlyoutItemBase *items = NULL;
    IUIElement *poly_ui = NULL;
    IXamlReaderStatics *reader = NULL;
    IWindowStatics *win_st = NULL;
    IWindow *win = NULL;
    HSTRING h = NULL, text_out = NULL;
    UINT32 sz = 0;
    HRESULT hr;

    /* 1. MenuFlyoutSubItem activation, Text, and Items collection */
    hr = get_factory( L"Windows.UI.Xaml.Controls.MenuFlyoutSubItem", &IID_IActivationFactory, (void **)&af );
    ok( hr == S_OK && af != NULL, "MenuFlyoutSubItem factory hr %#lx\n", hr );
    if (SUCCEEDED(hr) && af)
    {
        hr = IActivationFactory_ActivateInstance( af, &sub_i );
        IActivationFactory_Release( af );
        ok( hr == S_OK && sub_i != NULL, "MenuFlyoutSubItem activate hr %#lx\n", hr );
    }
    if (sub_i)
    {
        hr = IInspectable_QueryInterface( sub_i, &IID_IMenuFlyoutSubItem, (void **)&sub );
        ok( hr == S_OK && sub != NULL, "QI IMenuFlyoutSubItem hr %#lx\n", hr );
        if (sub)
        {
            WindowsCreateString( L"More options", 12, &h );
            hr = IMenuFlyoutSubItem_put_Text( sub, h );
            WindowsDeleteString( h );
            ok( hr == S_OK, "MenuFlyoutSubItem::put_Text hr %#lx\n", hr );
            hr = IMenuFlyoutSubItem_get_Text( sub, &text_out );
            ok( hr == S_OK && text_out && !wcscmp( WindowsGetStringRawBuffer( text_out, NULL ), L"More options" ),
                "MenuFlyoutSubItem::get_Text mismatch hr %#lx\n", hr );
            if (text_out) WindowsDeleteString( text_out );

            hr = IMenuFlyoutSubItem_get_Items( sub, &items );
            ok( hr == S_OK && items != NULL, "MenuFlyoutSubItem::get_Items hr %#lx\n", hr );
            if (items)
            {
                if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.MenuFlyoutItem", &IID_IActivationFactory, (void **)&af )) && af)
                {
                    if (SUCCEEDED(IActivationFactory_ActivateInstance( af, &item_i )) && item_i)
                    {
                        if (SUCCEEDED(IInspectable_QueryInterface( item_i, &IID_IMenuFlyoutItemBase, (void **)&item_base )) && item_base)
                        {
                            IVector_MenuFlyoutItemBase_Append( items, item_base );
                            IMenuFlyoutItemBase_Release( item_base );
                        }
                        IInspectable_Release( item_i );
                    }
                    IActivationFactory_Release( af );
                }
                IVector_MenuFlyoutItemBase_get_Size( items, &sz );
                ok( sz == 1, "expected 1 item in MenuFlyoutSubItem.Items, got %u\n", sz );
                IVector_MenuFlyoutItemBase_Release( items );
            }
            IMenuFlyoutSubItem_Release( sub );
        }
        IInspectable_Release( sub_i );
    }

    /* 2. Shapes.Polygon activation */
    hr = get_factory( L"Windows.UI.Xaml.Shapes.Polygon", &IID_IActivationFactory, (void **)&af );
    ok( hr == S_OK && af != NULL, "Polygon factory hr %#lx\n", hr );
    if (SUCCEEDED(hr) && af)
    {
        hr = IActivationFactory_ActivateInstance( af, &poly_i );
        IActivationFactory_Release( af );
        ok( hr == S_OK && poly_i != NULL, "Polygon activate hr %#lx\n", hr );
        if (poly_i)
        {
            hr = IInspectable_QueryInterface( poly_i, &IID_IUIElement, (void **)&poly_ui );
            ok( hr == S_OK && poly_ui != NULL, "Polygon QI IUIElement hr %#lx\n", hr );
            if (poly_ui) IUIElement_Release( poly_ui );
            IInspectable_Release( poly_i );
        }
    }

    /* 3. XamlReader parsing of MenuFlyoutSubItem.Icon and MenuFlyoutSubItem.Items */
    hr = get_factory( L"Windows.UI.Xaml.Markup.XamlReader", &IID_IXamlReaderStatics, (void **)&reader );
    if (SUCCEEDED(hr) && reader)
    {
        static const WCHAR mfsi_xaml[] =
            L"<MenuFlyoutSubItem xmlns=\"http://schemas.microsoft.com/winfx/2006/xaml/presentation\" Text=\"SubMenu\">"
            L"  <MenuFlyoutSubItem.Icon><FontIcon Glyph=\"A\" /></MenuFlyoutSubItem.Icon>"
            L"  <MenuFlyoutSubItem.Items><MenuFlyoutItem Text=\"ChildItem\" /></MenuFlyoutSubItem.Items>"
            L"</MenuFlyoutSubItem>";
        IInspectable *parsed = NULL;

        WindowsCreateString( mfsi_xaml, wcslen( mfsi_xaml ), &h );
        hr = IXamlReaderStatics_Load( reader, h, &parsed );
        WindowsDeleteString( h );
        ok( hr == S_OK && parsed != NULL, "XamlReader::Load(MenuFlyoutSubItem) failed hr %#lx\n", hr );
        if (parsed)
        {
            IMenuFlyoutSubItem *psub = NULL;
            hr = IInspectable_QueryInterface( parsed, &IID_IMenuFlyoutSubItem, (void **)&psub );
            ok( hr == S_OK && psub != NULL, "parsed root not IMenuFlyoutSubItem hr %#lx\n", hr );
            if (psub)
            {
                IVector_MenuFlyoutItemBase *pitems = NULL;
                sz = 0;
                hr = IMenuFlyoutSubItem_get_Items( psub, &pitems );
                ok( hr == S_OK && pitems != NULL, "parsed MenuFlyoutSubItem::get_Items hr %#lx\n", hr );
                if (pitems)
                {
                    IVector_MenuFlyoutItemBase_get_Size( pitems, &sz );
                    ok( sz == 1, "expected 1 parsed child in MenuFlyoutSubItem.Items, got %u\n", sz );
                    IVector_MenuFlyoutItemBase_Release( pitems );
                }
                IMenuFlyoutSubItem_Release( psub );
            }
            IInspectable_Release( parsed );
            parsed = NULL;
        }

        /* 4. VisualStateManager StateTrigger activation and deactivation reversion */
        {
            IInspectable *grid_i = NULL, *btn_i = NULL, *vsg_i = NULL, *vs_i = NULL;
            IInspectable *trig_i = NULL, *setter_i = NULL, *tpp_i = NULL, *val_box = NULL;
            IPanel *panel = NULL;
            IVector_UIElement *children = NULL;
            IUIElement *root_ui = NULL, *btn_ui = NULL;
            IFrameworkElement *root_fe = NULL;
            IVisualStateManagerStatics *vsm_st = NULL;
            IVector_VisualStateGroup *groups = NULL;
            IVisualStateGroup *vsg = NULL;
            IVector_VisualState *states = NULL;
            IVisualState *vs = NULL;
            IVisualState2 *vs2 = NULL;
            IVector_StateTriggerBase *trigs = NULL;
            IStateTriggerBase *stb = NULL;
            IStateTrigger *trig = NULL;
            ISetterBaseCollection *setters = NULL;
            ISetterBase *sb = NULL;
            ISetter *setter = NULL;
            ISetter2 *setter2 = NULL;
            ITargetPropertyPath *tpp = NULL;
            IPropertyPathFactory *ppf = NULL;
            IPropertyPath *pp = NULL;
            IPropertyValueStatics *pvs = NULL;
            Visibility vis = Visibility_Visible;

            if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.Grid", &IID_IActivationFactory, (void **)&af )) && af)
            { IActivationFactory_ActivateInstance( af, &grid_i ); IActivationFactory_Release( af ); }
            if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.Controls.Button", &IID_IActivationFactory, (void **)&af )) && af)
            { IActivationFactory_ActivateInstance( af, &btn_i ); IActivationFactory_Release( af ); }
            if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.VisualStateGroup", &IID_IActivationFactory, (void **)&af )) && af)
            { IActivationFactory_ActivateInstance( af, &vsg_i ); IActivationFactory_Release( af ); }
            if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.VisualState", &IID_IActivationFactory, (void **)&af )) && af)
            { IActivationFactory_ActivateInstance( af, &vs_i ); IActivationFactory_Release( af ); }
            if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.StateTrigger", &IID_IActivationFactory, (void **)&af )) && af)
            { IActivationFactory_ActivateInstance( af, &trig_i ); IActivationFactory_Release( af ); }
            if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.Setter", &IID_IActivationFactory, (void **)&af )) && af)
            { IActivationFactory_ActivateInstance( af, &setter_i ); IActivationFactory_Release( af ); }
            if (SUCCEEDED(get_factory( L"Windows.UI.Xaml.TargetPropertyPath", &IID_IActivationFactory, (void **)&af )) && af)
            { IActivationFactory_ActivateInstance( af, &tpp_i ); IActivationFactory_Release( af ); }

            ok( grid_i && btn_i && vsg_i && vs_i && trig_i && setter_i && tpp_i,
                "failed activating VSM test objects\n" );

            if (grid_i && btn_i && vsg_i && vs_i && trig_i && setter_i && tpp_i)
            {
                IInspectable_QueryInterface( grid_i, &IID_IPanel, (void **)&panel );
                IInspectable_QueryInterface( grid_i, &IID_IUIElement, (void **)&root_ui );
                IInspectable_QueryInterface( grid_i, &IID_IFrameworkElement, (void **)&root_fe );
                IInspectable_QueryInterface( btn_i, &IID_IUIElement, (void **)&btn_ui );
                IInspectable_QueryInterface( vsg_i, &IID_IVisualStateGroup, (void **)&vsg );
                IInspectable_QueryInterface( vs_i, &IID_IVisualState, (void **)&vs );
                IInspectable_QueryInterface( vs_i, &IID_IVisualState2, (void **)&vs2 );
                IInspectable_QueryInterface( trig_i, &IID_IStateTriggerBase, (void **)&stb );
                IInspectable_QueryInterface( trig_i, &IID_IStateTrigger, (void **)&trig );
                IInspectable_QueryInterface( setter_i, &IID_ISetterBase, (void **)&sb );
                IInspectable_QueryInterface( setter_i, &IID_ISetter, (void **)&setter );
                IInspectable_QueryInterface( setter_i, &IID_ISetter2, (void **)&setter2 );
                IInspectable_QueryInterface( tpp_i, &IID_ITargetPropertyPath, (void **)&tpp );

                if (panel && btn_ui && SUCCEEDED(IPanel_get_Children( panel, &children )) && children)
                {
                    IVector_UIElement_Append( children, btn_ui );
                    IVector_UIElement_Release( children );
                }

                /* Configure TargetPropertyPath(Target=btn_i, Path="Visibility") and Setter Value=Collapsed */
                if (tpp && SUCCEEDED(get_factory( L"Windows.UI.Xaml.PropertyPath", &IID_IPropertyPathFactory, (void **)&ppf )) && ppf)
                {
                    WindowsCreateString( L"Visibility", 10, &h );
                    IPropertyPathFactory_CreateInstance( ppf, h, &pp );
                    WindowsDeleteString( h );
                    IPropertyPathFactory_Release( ppf );
                }
                if (tpp && pp)
                {
                    ITargetPropertyPath_put_Target( tpp, btn_i );
                    ITargetPropertyPath_put_Path( tpp, pp );
                }
                if (SUCCEEDED(get_factory( L"Windows.Foundation.PropertyValue", &IID_IPropertyValueStatics, (void **)&pvs )) && pvs)
                {
                    IPropertyValueStatics_CreateInt32( pvs, Visibility_Collapsed, &val_box );
                    IPropertyValueStatics_Release( pvs );
                }
                if (setter && setter2 && tpp && val_box)
                {
                    ISetter2_put_Target( setter2, tpp );
                    ISetter_put_Value( setter, val_box );
                }

                /* Attach trigger (IsActive=TRUE) and setter to VisualState, then attach group to Grid */
                if (trig) IStateTrigger_put_IsActive( trig, TRUE );
                if (vs2 && stb && SUCCEEDED(IVisualState2_get_StateTriggers( vs2, &trigs )) && trigs)
                {
                    IVector_StateTriggerBase_Append( trigs, stb );
                    IVector_StateTriggerBase_Release( trigs );
                }
                if (vs2 && sb && SUCCEEDED(IVisualState2_get_Setters( vs2, &setters )) && setters)
                {
                    IVector_SetterBase *svec = NULL;
                    if (SUCCEEDED(ISetterBaseCollection_QueryInterface( setters, &IID_IVector_SetterBase, (void **)&svec )) && svec)
                    {
                        IVector_SetterBase_Append( svec, sb );
                        IVector_SetterBase_Release( svec );
                    }
                    ISetterBaseCollection_Release( setters );
                }
                if (vsg && vs && SUCCEEDED(IVisualStateGroup_get_States( vsg, &states )) && states)
                {
                    IVector_VisualState_Append( states, vs );
                    IVector_VisualState_Release( states );
                }
                if (root_fe && vsg &&
                    SUCCEEDED(get_factory( L"Windows.UI.Xaml.VisualStateManager", &IID_IVisualStateManagerStatics, (void **)&vsm_st )) && vsm_st)
                {
                    if (SUCCEEDED(IVisualStateManagerStatics_GetVisualStateGroups( vsm_st, root_fe, &groups )) && groups)
                    {
                        IVector_VisualStateGroup_Append( groups, vsg );
                        IVector_VisualStateGroup_Release( groups );
                    }
                    IVisualStateManagerStatics_Release( vsm_st );
                }

                if (root_ui && btn_ui && trig &&
                    SUCCEEDED(get_factory( L"Windows.UI.Xaml.Window", &IID_IWindowStatics, (void **)&win_st )) && win_st)
                {
                    if (SUCCEEDED(IWindowStatics_get_Current( win_st, &win )) && win)
                    {
                        IWindow_put_Content( win, root_ui );
                        IUIElement_UpdateLayout( root_ui );
                        IUIElement_get_Visibility( btn_ui, &vis );
                        ok( vis == Visibility_Collapsed,
                            "expected Button Collapsed while StateTrigger active, got %d\n", vis );

                        /* Deactivate trigger: VisualStateGroup must restore saved Visibility */
                        hr = IStateTrigger_put_IsActive( trig, FALSE );
                        ok( hr == S_OK, "StateTrigger::put_IsActive(FALSE) hr %#lx\n", hr );
                        IUIElement_UpdateLayout( root_ui );
                        IUIElement_get_Visibility( btn_ui, &vis );
                        ok( vis == Visibility_Visible,
                            "expected Button reverted to Visible after StateTrigger deactivated, got %d\n", vis );

                        IWindow_put_Content( win, NULL );
                        IWindow_Release( win );
                    }
                    IWindowStatics_Release( win_st );
                }

                if (val_box) IInspectable_Release( val_box );
                if (pp) IPropertyPath_Release( pp );
                if (tpp) ITargetPropertyPath_Release( tpp );
                if (setter2) ISetter2_Release( setter2 );
                if (setter) ISetter_Release( setter );
                if (sb) ISetterBase_Release( sb );
                if (trig) IStateTrigger_Release( trig );
                if (stb) IStateTriggerBase_Release( stb );
                if (vs2) IVisualState2_Release( vs2 );
                if (vs) IVisualState_Release( vs );
                if (vsg) IVisualStateGroup_Release( vsg );
                if (btn_ui) IUIElement_Release( btn_ui );
                if (root_fe) IFrameworkElement_Release( root_fe );
                if (root_ui) IUIElement_Release( root_ui );
                if (panel) IPanel_Release( panel );
            }
            if (tpp_i) IInspectable_Release( tpp_i );
            if (setter_i) IInspectable_Release( setter_i );
            if (trig_i) IInspectable_Release( trig_i );
            if (vs_i) IInspectable_Release( vs_i );
            if (vsg_i) IInspectable_Release( vsg_i );
            if (btn_i) IInspectable_Release( btn_i );
            if (grid_i) IInspectable_Release( grid_i );
        }
        IXamlReaderStatics_Release( reader );
    }
}

static const GUID test_IID_ISwapChainBackgroundPanelNative =
    { 0x43bebd4e, 0xadd5, 0x4035, { 0x8f, 0x85, 0x56, 0x08, 0xd0, 0x8e, 0x9d, 0xc9 } };
static const GUID test_IID_IDXGIVkPresentedFrame =
    { 0xc8b2f419, 0x7d3a, 0x4e8b, { 0x9c, 0x61, 0x5f, 0x4a, 0x2e, 0x10, 0x8d, 0x37 } };

typedef struct test_ISwapChainBackgroundPanelNative test_ISwapChainBackgroundPanelNative;
typedef struct test_ISwapChainBackgroundPanelNativeVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_ISwapChainBackgroundPanelNative *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( test_ISwapChainBackgroundPanelNative * );
    ULONG (STDMETHODCALLTYPE *Release)( test_ISwapChainBackgroundPanelNative * );
    HRESULT (STDMETHODCALLTYPE *SetSwapChain)( test_ISwapChainBackgroundPanelNative *, IUnknown * );
} test_ISwapChainBackgroundPanelNativeVtbl;
struct test_ISwapChainBackgroundPanelNative { const test_ISwapChainBackgroundPanelNativeVtbl *lpVtbl; };

typedef struct test_IDXGIVkPresentedFrame test_IDXGIVkPresentedFrame;
typedef struct test_IDXGIVkPresentedFrameVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_IDXGIVkPresentedFrame *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( test_IDXGIVkPresentedFrame * );
    ULONG (STDMETHODCALLTYPE *Release)( test_IDXGIVkPresentedFrame * );
    void (STDMETHODCALLTYPE *EnablePresentedFrameCapture)( test_IDXGIVkPresentedFrame * );
    HRESULT (STDMETHODCALLTYPE *AcquirePresentedFrame)( test_IDXGIVkPresentedFrame *, UINT *, UINT *,
                                                        UINT *, UINT *, const void **, UINT64 * );
    void (STDMETHODCALLTYPE *ReleasePresentedFrame)( test_IDXGIVkPresentedFrame * );
} test_IDXGIVkPresentedFrameVtbl;
struct test_IDXGIVkPresentedFrame { const test_IDXGIVkPresentedFrameVtbl *lpVtbl; };

struct mock_presented_frame_sc
{
    test_IDXGIVkPresentedFrame iface;
    LONG ref;
    LONG enable_calls;
};

static HRESULT WINAPI mock_pf_QI( test_IDXGIVkPresentedFrame *iface, REFIID riid, void **out )
{
    struct mock_presented_frame_sc *m = CONTAINING_RECORD( iface, struct mock_presented_frame_sc, iface );
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &test_IID_IDXGIVkPresentedFrame ))
    {
        *out = &m->iface;
        InterlockedIncrement( &m->ref );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mock_pf_AddRef( test_IDXGIVkPresentedFrame *iface )
{
    struct mock_presented_frame_sc *m = CONTAINING_RECORD( iface, struct mock_presented_frame_sc, iface );
    return InterlockedIncrement( &m->ref );
}

static ULONG WINAPI mock_pf_Release( test_IDXGIVkPresentedFrame *iface )
{
    struct mock_presented_frame_sc *m = CONTAINING_RECORD( iface, struct mock_presented_frame_sc, iface );
    return InterlockedDecrement( &m->ref );
}

static void WINAPI mock_pf_Enable( test_IDXGIVkPresentedFrame *iface )
{
    struct mock_presented_frame_sc *m = CONTAINING_RECORD( iface, struct mock_presented_frame_sc, iface );
    InterlockedIncrement( &m->enable_calls );
}

static HRESULT WINAPI mock_pf_Acquire( test_IDXGIVkPresentedFrame *iface, UINT *w, UINT *h,
                                       UINT *fmt, UINT *pitch, const void **data, UINT64 *frame_id )
{
    return S_FALSE;
}

static void WINAPI mock_pf_ReleaseFrame( test_IDXGIVkPresentedFrame *iface )
{
}

static const test_IDXGIVkPresentedFrameVtbl mock_pf_vtbl =
{
    mock_pf_QI,
    mock_pf_AddRef,
    mock_pf_Release,
    mock_pf_Enable,
    mock_pf_Acquire,
    mock_pf_ReleaseFrame,
};

static void test_SwapChainBackgroundPanel_PresentedFrame( void )
{
    static const WCHAR scbp_name[] = L"Windows.UI.Xaml.Controls.SwapChainBackgroundPanel";
    IActivationFactory *factory = NULL;
    IInspectable *inst = NULL;
    test_ISwapChainBackgroundPanelNative *native = NULL;
    struct mock_presented_frame_sc mock;
    HSTRING hstr = NULL;
    HRESULT hr;

    hr = WindowsCreateString( scbp_name, ARRAY_SIZE( scbp_name ) - 1, &hstr );
    ok( hr == S_OK, "WindowsCreateString failed, hr %#lx\n", hr );

    hr = RoGetActivationFactory( hstr, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( hstr );
    ok( hr == S_OK && factory != NULL, "SwapChainBackgroundPanel factory failed, hr %#lx\n", hr );
    if (FAILED(hr) || !factory) return;

    hr = IActivationFactory_ActivateInstance( factory, &inst );
    IActivationFactory_Release( factory );
    ok( hr == S_OK && inst != NULL, "ActivateInstance failed, hr %#lx\n", hr );
    if (FAILED(hr) || !inst) return;

    hr = IInspectable_QueryInterface( inst, &test_IID_ISwapChainBackgroundPanelNative, (void **)&native );
    ok( hr == S_OK && native != NULL, "QI(ISwapChainBackgroundPanelNative) failed, hr %#lx\n", hr );
    if (SUCCEEDED(hr) && native)
    {
        memset( &mock, 0, sizeof(mock) );
        mock.iface.lpVtbl = &mock_pf_vtbl;
        mock.ref = 1;

        hr = native->lpVtbl->SetSwapChain( native, (IUnknown *)&mock.iface );
        ok( hr == S_OK, "SetSwapChain failed, hr %#lx\n", hr );
        ok( mock.enable_calls == 1, "expected EnablePresentedFrameCapture called once, got %ld\n", mock.enable_calls );
        ok( mock.ref == 2, "expected panel to hold 1 ref on swapchain (total 2), got %ld\n", mock.ref );

        hr = native->lpVtbl->SetSwapChain( native, NULL );
        ok( hr == S_OK, "SetSwapChain(NULL) failed, hr %#lx\n", hr );
        ok( mock.ref == 1, "expected panel to release swapchain ref (total 1), got %ld\n", mock.ref );

        native->lpVtbl->Release( native );
    }
    IInspectable_Release( inst );
}

static void test_WindowsXamlManager_DispatcherQueue(void)
{
    static const WCHAR xmgr_name[] = L"Windows.UI.Xaml.Hosting.WindowsXamlManager";
    static const WCHAR dq_name[] = L"Windows.System.DispatcherQueue";
    static const IID iid_xmgr_statics = { 0x28258a12, 0x7d82, 0x505b, { 0xb2, 0x10, 0x71, 0x2b, 0x04, 0xa5, 0x88, 0x82 } };
    static const IID iid_dq_statics = { 0xa96d83d7, 0x9371, 0x4517, { 0x92, 0x45, 0xd0, 0x82, 0x4a, 0xc1, 0x2c, 0x74 } };
    typedef struct test_IXamlMgrStatics test_IXamlMgrStatics;
    typedef struct test_IXamlMgrStaticsVtbl
    {
        HRESULT (WINAPI *QueryInterface)(test_IXamlMgrStatics *, REFIID, void **);
        ULONG (WINAPI *AddRef)(test_IXamlMgrStatics *);
        ULONG (WINAPI *Release)(test_IXamlMgrStatics *);
        HRESULT (WINAPI *GetIids)(test_IXamlMgrStatics *, ULONG *, IID **);
        HRESULT (WINAPI *GetRuntimeClassName)(test_IXamlMgrStatics *, HSTRING *);
        HRESULT (WINAPI *GetTrustLevel)(test_IXamlMgrStatics *, TrustLevel *);
        HRESULT (WINAPI *InitializeForCurrentThread)(test_IXamlMgrStatics *, IInspectable **);
    } test_IXamlMgrStaticsVtbl;
    struct test_IXamlMgrStatics { const test_IXamlMgrStaticsVtbl *lpVtbl; };
    typedef struct test_IDqStatics test_IDqStatics;
    typedef struct test_IDqStaticsVtbl
    {
        HRESULT (WINAPI *QueryInterface)(test_IDqStatics *, REFIID, void **);
        ULONG (WINAPI *AddRef)(test_IDqStatics *);
        ULONG (WINAPI *Release)(test_IDqStatics *);
        HRESULT (WINAPI *GetIids)(test_IDqStatics *, ULONG *, IID **);
        HRESULT (WINAPI *GetRuntimeClassName)(test_IDqStatics *, HSTRING *);
        HRESULT (WINAPI *GetTrustLevel)(test_IDqStatics *, TrustLevel *);
        HRESULT (WINAPI *GetForCurrentThread)(test_IDqStatics *, IInspectable **);
    } test_IDqStaticsVtbl;
    struct test_IDqStatics { const test_IDqStaticsVtbl *lpVtbl; };

    test_IXamlMgrStatics *xmgr_st = NULL;
    test_IDqStatics *dq_st = NULL;
    IInspectable *xmgr = NULL, *dq = NULL;
    IClosable *closable = NULL;
    HSTRING hs = NULL;
    HRESULT hr;

    WindowsCreateString( xmgr_name, ARRAY_SIZE( xmgr_name ) - 1, &hs );
    hr = RoGetActivationFactory( hs, &iid_xmgr_statics, (void **)&xmgr_st );
    WindowsDeleteString( hs );
    ok( hr == S_OK && xmgr_st != NULL, "WindowsXamlManager factory failed, hr %#lx\n", hr );
    if (FAILED(hr) || !xmgr_st) return;

    hr = xmgr_st->lpVtbl->InitializeForCurrentThread( xmgr_st, &xmgr );
    ok( hr == S_OK && xmgr != NULL, "InitializeForCurrentThread failed, hr %#lx\n", hr );
    xmgr_st->lpVtbl->Release( xmgr_st );

    WindowsCreateString( dq_name, ARRAY_SIZE( dq_name ) - 1, &hs );
    hr = RoGetActivationFactory( hs, &iid_dq_statics, (void **)&dq_st );
    WindowsDeleteString( hs );
    ok( hr == S_OK && dq_st != NULL, "DispatcherQueue factory failed, hr %#lx\n", hr );
    if (SUCCEEDED(hr) && dq_st)
    {
        hr = dq_st->lpVtbl->GetForCurrentThread( dq_st, &dq );
        ok( hr == S_OK && dq != NULL, "DispatcherQueue::GetForCurrentThread after WindowsXamlManager init failed: hr %#lx dq %p\n", hr, dq );
        if (dq) IInspectable_Release( dq );
        dq_st->lpVtbl->Release( dq_st );
    }

    if (xmgr)
    {
        if (SUCCEEDED(IInspectable_QueryInterface( xmgr, &IID_IClosable, (void **)&closable )) && closable)
        {
            IClosable_Close( closable );
            IClosable_Release( closable );
        }
        IInspectable_Release( xmgr );
    }
}

START_TEST(xaml)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_ColorHelper();
    test_Colors_and_Helpers();
    test_ComposableAggregation_and_DP();
    test_ResourceDictionary_and_Layout();
    test_XamlReader_XML();
    test_AutoSuggestBox_and_UnloadObject();
    test_Theme_and_ThemeDictionaries();
    test_RichTextBlock_and_Inlines();
    test_MenuFlyoutSubItem_and_StateTrigger();
    test_SwapChainBackgroundPanel_PresentedFrame();
    test_WindowsXamlManager_DispatcherQueue();

    RoUninitialize();
}
