/*
 * Tests for Windows.Foundation.Diagnostics (WinRtTracing.dll & AsyncCausalityTracer)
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

#define COBJMACROS

#include <windows.h>
#include <ole2.h>
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Diagnostics
#define WIDL_using_Windows_Storage
#include <windows.foundation.diagnostics.h>

#include <wine/test.h>

struct test_enabled_handler
{
    ITypedEventHandler_ILoggingChannel_IInspectable ITypedEventHandler_ILoggingChannel_IInspectable_iface;
    LONG ref;
    int call_count;
};

static inline struct test_enabled_handler *impl_from_teh( ITypedEventHandler_ILoggingChannel_IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct test_enabled_handler, ITypedEventHandler_ILoggingChannel_IInspectable_iface );
}

static HRESULT WINAPI teh_QueryInterface( ITypedEventHandler_ILoggingChannel_IInspectable *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ITypedEventHandler_ILoggingChannel_IInspectable ))
    {
        ITypedEventHandler_ILoggingChannel_IInspectable_AddRef( iface );
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI teh_AddRef( ITypedEventHandler_ILoggingChannel_IInspectable *iface )
{
    return InterlockedIncrement( &impl_from_teh( iface )->ref );
}

static ULONG WINAPI teh_Release( ITypedEventHandler_ILoggingChannel_IInspectable *iface )
{
    return InterlockedDecrement( &impl_from_teh( iface )->ref );
}

static HRESULT WINAPI teh_Invoke( ITypedEventHandler_ILoggingChannel_IInspectable *iface,
                                  ILoggingChannel *sender, IInspectable *args )
{
    impl_from_teh( iface )->call_count++;
    return S_OK;
}

static const ITypedEventHandler_ILoggingChannel_IInspectableVtbl teh_vtbl =
{
    teh_QueryInterface,
    teh_AddRef,
    teh_Release,
    teh_Invoke,
};

static void test_logging_channel_and_session( void )
{
    ILoggingChannelOptionsFactory *opts_factory = NULL;
    ILoggingChannelOptions *opts = NULL;
    ILoggingChannelFactory2 *ch_factory2 = NULL;
    ILoggingChannel *ch = NULL;
    ILoggingChannel2 *ch2 = NULL;
    ILoggingTarget *target = NULL;
    IActivationFactory *fields_factory = NULL;
    ILoggingFields *fields = NULL;
    ILoggingActivity *activity = NULL;
    ILoggingActivity2 *activity2 = NULL;
    IFileLoggingSessionFactory *fls_factory = NULL;
    IFileLoggingSession *session = NULL;
    IAsyncOperation_StorageFile *op = NULL;
    IStorageFile *file = NULL;
    IClosable *closable = NULL;
    HSTRING hclass = NULL, hname = NULL, hmsg = NULL, out_name = NULL;
    GUID group_in = { 0x12345678, 0x1234, 0x5678, { 1, 2, 3, 4, 5, 6, 7, 8 } }, group_out, ch_id, act_id;
    struct test_enabled_handler handler = { { &teh_vtbl }, 1, 0 };
    EventRegistrationToken token = { 0 };
    boolean enabled = TRUE;
    LoggingLevel level = LoggingLevel_Critical;
    HRESULT hr;

    WindowsCreateString( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannelOptions,
                         wcslen( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannelOptions ), &hclass );
    hr = RoGetActivationFactory( hclass, &IID_ILoggingChannelOptionsFactory, (void **)&opts_factory );
    WindowsDeleteString( hclass );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got %#lx\n", hr );
    if (hr != S_OK)
    {
        win_skip( "WinRtTracing classes not registered.\n" );
        return;
    }

    hr = ILoggingChannelOptionsFactory_Create( opts_factory, group_in, &opts );
    ILoggingChannelOptionsFactory_Release( opts_factory );
    ok( hr == S_OK && opts != NULL, "Create options got %#lx\n", hr );
    hr = ILoggingChannelOptions_get_Group( opts, &group_out );
    ok( hr == S_OK && IsEqualGUID( &group_in, &group_out ), "group mismatch\n" );

    WindowsCreateString( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannel,
                         wcslen( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannel ), &hclass );
    hr = RoGetActivationFactory( hclass, &IID_ILoggingChannelFactory2, (void **)&ch_factory2 );
    WindowsDeleteString( hclass );
    ok( hr == S_OK && ch_factory2 != NULL, "got %#lx\n", hr );

    WindowsCreateString( L"TestChannel", 11, &hname );
    hr = ILoggingChannelFactory2_CreateWithOptions( ch_factory2, hname, opts, &ch );
    ILoggingChannelFactory2_Release( ch_factory2 );
    ILoggingChannelOptions_Release( opts );
    ok( hr == S_OK && ch != NULL, "CreateWithOptions got %#lx\n", hr );

    hr = ILoggingChannel_get_Name( ch, &out_name );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out_name, NULL ), L"TestChannel" ), "name mismatch\n" );
    WindowsDeleteString( out_name );

    hr = ILoggingChannel_get_Enabled( ch, &enabled );
    ok( hr == S_OK && !enabled, "expected disabled initially, got %d\n", enabled );

    hr = ILoggingChannel_QueryInterface( ch, &IID_ILoggingChannel2, (void **)&ch2 );
    ok( hr == S_OK && ch2 != NULL, "QI ILoggingChannel2 got %#lx\n", hr );
    memset( &ch_id, 0, sizeof(ch_id) );
    hr = ILoggingChannel2_get_Id( ch2, &ch_id );
    ok( hr == S_OK && !IsEqualGUID( &ch_id, &GUID_NULL ), "expected deterministic non-null Id\n" );
    ILoggingChannel2_Release( ch2 );

    hr = ILoggingChannel_add_LoggingEnabled( ch, &handler.ITypedEventHandler_ILoggingChannel_IInspectable_iface, &token );
    ok( hr == S_OK && token.value != 0, "add_LoggingEnabled got %#lx\n", hr );

    /* Attach to FileLoggingSession */
    WindowsCreateString( RuntimeClass_Windows_Foundation_Diagnostics_FileLoggingSession,
                         wcslen( RuntimeClass_Windows_Foundation_Diagnostics_FileLoggingSession ), &hclass );
    hr = RoGetActivationFactory( hclass, &IID_IFileLoggingSessionFactory, (void **)&fls_factory );
    WindowsDeleteString( hclass );
    ok( hr == S_OK && fls_factory != NULL, "got %#lx\n", hr );

    WindowsCreateString( L"TestSession", 11, &hmsg );
    hr = IFileLoggingSessionFactory_Create( fls_factory, hmsg, &session );
    IFileLoggingSessionFactory_Release( fls_factory );
    WindowsDeleteString( hmsg );
    ok( hr == S_OK && session != NULL, "Create session got %#lx\n", hr );

    hr = IFileLoggingSession_AddLoggingChannelWithLevel( session, ch, LoggingLevel_Information );
    ok( hr == S_OK, "AddLoggingChannelWithLevel got %#lx\n", hr );
    ok( handler.call_count == 1, "expected LoggingEnabled fired once, got %d\n", handler.call_count );

    hr = ILoggingChannel_get_Enabled( ch, &enabled );
    ok( hr == S_OK && enabled, "expected enabled after attach\n" );
    hr = ILoggingChannel_get_Level( ch, &level );
    ok( hr == S_OK && level == LoggingLevel_Information, "expected Information level, got %d\n", level );

    /* LogMessage & LoggingFields & LoggingActivity */
    WindowsCreateString( L"Hello log", 9, &hmsg );
    hr = ILoggingChannel_LogMessageWithLevel( ch, hmsg, LoggingLevel_Warning );
    ok( hr == S_OK, "LogMessageWithLevel got %#lx\n", hr );

    WindowsCreateString( RuntimeClass_Windows_Foundation_Diagnostics_LoggingFields,
                         wcslen( RuntimeClass_Windows_Foundation_Diagnostics_LoggingFields ), &hclass );
    hr = RoGetActivationFactory( hclass, &IID_IActivationFactory, (void **)&fields_factory );
    WindowsDeleteString( hclass );
    ok( hr == S_OK, "fields factory got %#lx\n", hr );
    hr = IActivationFactory_ActivateInstance( fields_factory, (IInspectable **)&fields );
    IActivationFactory_Release( fields_factory );
    ok( hr == S_OK && fields != NULL, "ActivateInstance LoggingFields got %#lx\n", hr );
    hr = ILoggingFields_AddString( fields, hname, hmsg );
    ok( hr == S_OK, "AddString got %#lx\n", hr );
    hr = ILoggingFields_AddInt32( fields, hname, 123 );
    ok( hr == S_OK, "AddInt32 got %#lx\n", hr );

    hr = ILoggingChannel_QueryInterface( ch, &IID_ILoggingTarget, (void **)&target );
    ok( hr == S_OK, "QI ILoggingTarget got %#lx\n", hr );
    hr = ILoggingTarget_LogEventWithFieldsAndLevel( target, hname, fields, LoggingLevel_Information );
    ok( hr == S_OK, "LogEventWithFieldsAndLevel got %#lx\n", hr );

    hr = ILoggingTarget_StartActivity( target, hname, &activity );
    ok( hr == S_OK && activity != NULL, "StartActivity got %#lx\n", hr );
    hr = ILoggingActivity_get_Id( activity, &act_id );
    ok( hr == S_OK && !IsEqualGUID( &act_id, &GUID_NULL ), "activity Id null\n" );
    hr = ILoggingActivity_QueryInterface( activity, &IID_ILoggingActivity2, (void **)&activity2 );
    ok( hr == S_OK, "QI ILoggingActivity2 got %#lx\n", hr );
    hr = ILoggingActivity2_StopActivity( activity2, hname );
    ok( hr == S_OK, "StopActivity got %#lx\n", hr );
    ILoggingActivity2_Release( activity2 );
    ILoggingActivity_Release( activity );
    ILoggingTarget_Release( target );
    ILoggingFields_Release( fields );

    /* Close and save session */
    hr = IFileLoggingSession_CloseAndSaveToFileAsync( session, &op );
    ok( hr == S_OK && op != NULL, "CloseAndSaveToFileAsync got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op, &file );
    ok( hr == S_OK, "GetResults got %#lx\n", hr );
    if (file) IStorageFile_Release( file );
    IAsyncOperation_StorageFile_Release( op );

    hr = ILoggingChannel_remove_LoggingEnabled( ch, token );
    ok( hr == S_OK, "remove_LoggingEnabled got %#lx\n", hr );
    hr = ILoggingChannel_QueryInterface( ch, &IID_IClosable, (void **)&closable );
    ok( hr == S_OK, "QI IClosable got %#lx\n", hr );
    hr = IClosable_Close( closable );
    ok( hr == S_OK, "Close got %#lx\n", hr );
    IClosable_Release( closable );

    WindowsDeleteString( hmsg );
    WindowsDeleteString( hname );
    IFileLoggingSession_Release( session );
    ILoggingChannel_Release( ch );
}

static void test_async_causality_tracer( void )
{
    IAsyncCausalityTracerStatics *statics = NULL;
    HSTRING hclass = NULL, hop = NULL;
    GUID plat = { 0x11111111, 0x2222, 0x3333, { 4, 5, 6, 7, 8, 9, 10, 11 } };
    HRESULT hr;

    WindowsCreateString( RuntimeClass_Windows_Foundation_Diagnostics_AsyncCausalityTracer,
                         wcslen( RuntimeClass_Windows_Foundation_Diagnostics_AsyncCausalityTracer ), &hclass );
    hr = RoGetActivationFactory( hclass, &IID_IAsyncCausalityTracerStatics, (void **)&statics );
    WindowsDeleteString( hclass );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got %#lx\n", hr );
    if (hr != S_OK)
    {
        win_skip( "AsyncCausalityTracer not registered.\n" );
        return;
    }

    WindowsCreateString( L"TestAsyncOp", 11, &hop );
    hr = IAsyncCausalityTracerStatics_TraceOperationCreation( statics, CausalityTraceLevel_Required,
                                                             CausalitySource_Application, plat, 1, hop, 0 );
    ok( hr == S_OK, "TraceOperationCreation got %#lx\n", hr );
    hr = IAsyncCausalityTracerStatics_TraceOperationRelation( statics, CausalityTraceLevel_Important,
                                                             CausalitySource_Library, plat, 1, CausalityRelation_Join );
    ok( hr == S_OK, "TraceOperationRelation got %#lx\n", hr );
    hr = IAsyncCausalityTracerStatics_TraceSynchronousWorkStart( statics, CausalityTraceLevel_Verbose,
                                                                CausalitySource_System, plat, 1,
                                                                CausalitySynchronousWork_Execution );
    ok( hr == S_OK, "TraceSynchronousWorkStart got %#lx\n", hr );
    hr = IAsyncCausalityTracerStatics_TraceSynchronousWorkCompletion( statics, CausalityTraceLevel_Verbose,
                                                                     CausalitySource_System,
                                                                     CausalitySynchronousWork_Execution );
    ok( hr == S_OK, "TraceSynchronousWorkCompletion got %#lx\n", hr );
    hr = IAsyncCausalityTracerStatics_TraceOperationCompletion( statics, CausalityTraceLevel_Required,
                                                               CausalitySource_Application, plat, 1, Completed );
    ok( hr == S_OK, "TraceOperationCompletion got %#lx\n", hr );

    WindowsDeleteString( hop );
    IAsyncCausalityTracerStatics_Release( statics );
}

START_TEST(tracing)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );

    test_logging_channel_and_session();
    test_async_causality_tracer();

    RoUninitialize();
}
