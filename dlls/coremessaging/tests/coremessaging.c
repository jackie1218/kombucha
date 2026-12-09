/*
 * Copyright (C) 2025 Mohamad Al-Jaf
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

#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "roapi.h"

#define WIDL_using_Windows_Foundation
#include "windows.foundation.h"
#define WIDL_using_Windows_System
#include "windows.system.h"

#include "dispatcherqueue.h"

#include "wine/test.h"

#define check_interface( obj, iid ) check_interface_( __LINE__, obj, iid )
static void check_interface_( unsigned int line, void *obj, const IID *iid )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    IUnknown_Release( unk );
}

struct typed_event_handler_dispatcher_queue
{
    ITypedEventHandler_DispatcherQueue_IInspectable ITypedEventHandler_DispatcherQueue_IInspectable_iface;
    LONG ref;

    HANDLE event;
};

static struct typed_event_handler_dispatcher_queue *impl_from_ITypedEventHandler_DispatcherQueue_IInspectable( ITypedEventHandler_DispatcherQueue_IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct typed_event_handler_dispatcher_queue, ITypedEventHandler_DispatcherQueue_IInspectable_iface );
}

static HRESULT WINAPI typed_event_handler_dispatcher_queue_QueryInterface( ITypedEventHandler_DispatcherQueue_IInspectable *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_ITypedEventHandler_DispatcherQueue_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = iface;
        ITypedEventHandler_DispatcherQueue_IInspectable_AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI typed_event_handler_dispatcher_queue_AddRef( ITypedEventHandler_DispatcherQueue_IInspectable *iface )
{
    struct typed_event_handler_dispatcher_queue *handler = impl_from_ITypedEventHandler_DispatcherQueue_IInspectable( iface );
    return InterlockedIncrement( &handler->ref );
}

static ULONG WINAPI typed_event_handler_dispatcher_queue_Release( ITypedEventHandler_DispatcherQueue_IInspectable *iface )
{
    struct typed_event_handler_dispatcher_queue *handler = impl_from_ITypedEventHandler_DispatcherQueue_IInspectable( iface );
    ULONG ref = InterlockedDecrement( &handler->ref );

    if (!ref)
    {
        CloseHandle( handler->event );
        free( handler );
    }

    return ref;
}

static HRESULT WINAPI typed_event_handler_dispatcher_queue_Invoke( ITypedEventHandler_DispatcherQueue_IInspectable *iface, IDispatcherQueue *queue, IInspectable *inspectable )
{
    struct typed_event_handler_dispatcher_queue *handler = impl_from_ITypedEventHandler_DispatcherQueue_IInspectable( iface );

    SetEvent( handler->event );
    return S_OK;
}

static const ITypedEventHandler_DispatcherQueue_IInspectableVtbl typed_event_handler_dispatcher_queue_vtbl =
{
    typed_event_handler_dispatcher_queue_QueryInterface,
    typed_event_handler_dispatcher_queue_AddRef,
    typed_event_handler_dispatcher_queue_Release,
    typed_event_handler_dispatcher_queue_Invoke,
};

static HRESULT create_typed_event_handler_dispatcher_queue( ITypedEventHandler_DispatcherQueue_IInspectable **handler )
{
    struct typed_event_handler_dispatcher_queue *impl;

    *handler = NULL;

    if (!(impl = calloc( 1, sizeof( *impl ) ))) return E_OUTOFMEMORY;

    impl->ITypedEventHandler_DispatcherQueue_IInspectable_iface.lpVtbl = &typed_event_handler_dispatcher_queue_vtbl;
    impl->ref = 1;
    impl->event = CreateEventW( NULL, TRUE, FALSE, NULL );

    *handler = &impl->ITypedEventHandler_DispatcherQueue_IInspectable_iface;
    return S_OK;
}

struct dispatcher_queue_handler
{
    IDispatcherQueueHandler IDispatcherQueueHandler_iface;
    LONG ref;

    HANDLE event;
};

static struct dispatcher_queue_handler *impl_from_IDispatcherQueueHandler( IDispatcherQueueHandler *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue_handler, IDispatcherQueueHandler_iface );
}

static HRESULT WINAPI dispatcher_queue_handler_QueryInterface( IDispatcherQueueHandler *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IDispatcherQueueHandler ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = iface;
        IDispatcherQueueHandler_AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dispatcher_queue_handler_AddRef( IDispatcherQueueHandler *iface )
{
    struct dispatcher_queue_handler *handler = impl_from_IDispatcherQueueHandler( iface );
    return InterlockedIncrement( &handler->ref );
}

static ULONG WINAPI dispatcher_queue_handler_Release( IDispatcherQueueHandler *iface )
{
    struct dispatcher_queue_handler *handler = impl_from_IDispatcherQueueHandler( iface );
    ULONG ref = InterlockedDecrement( &handler->ref );

    if (!ref)
    {
        CloseHandle( handler->event );
        free( handler );
    }

    return ref;
}

static HRESULT WINAPI dispatcher_queue_handler_Invoke( IDispatcherQueueHandler *iface )
{
    struct dispatcher_queue_handler *handler = impl_from_IDispatcherQueueHandler( iface );
    DWORD ret;

    ret = WaitForSingleObject( handler->event, 5000 );
    ok( !ret, "Unexpected wait result %lu.\n", ret );

    return S_OK;
}

static const IDispatcherQueueHandlerVtbl dispatcher_queue_handler_vtbl =
{
    dispatcher_queue_handler_QueryInterface,
    dispatcher_queue_handler_AddRef,
    dispatcher_queue_handler_Release,
    dispatcher_queue_handler_Invoke,
};

static HRESULT create_dispatcher_queue_handler( IDispatcherQueueHandler **handler )
{
    struct dispatcher_queue_handler *impl;

    *handler = NULL;

    if (!(impl = calloc( 1, sizeof( *impl ) ))) return E_OUTOFMEMORY;

    impl->IDispatcherQueueHandler_iface.lpVtbl = &dispatcher_queue_handler_vtbl;
    impl->ref = 1;
    impl->event = CreateEventW( NULL, TRUE, FALSE, NULL );

    *handler = &impl->IDispatcherQueueHandler_iface;
    return S_OK;
}

#define wait_messages( a ) msg_wait_for_events_( __FILE__, __LINE__, 0, NULL, a )
#define msg_wait_for_events( a, b, c ) msg_wait_for_events_( __FILE__, __LINE__, a, b, c )
static DWORD msg_wait_for_events_( const char *file, int line, DWORD count, HANDLE *events, DWORD timeout )
{
    DWORD ret, end = GetTickCount() + min( timeout, 5000 );
    MSG msg;

    while ((ret = MsgWaitForMultipleObjects( count, events, FALSE, min( timeout, 5000 ), QS_ALLINPUT )) <= count)
    {
        while (PeekMessageW( &msg, 0, 0, 0, PM_REMOVE ))
        {
            TranslateMessage( &msg );
            DispatchMessageW( &msg );
        }
        if (ret < count) return ret;
        if (timeout >= 5000) continue;
        if (end <= GetTickCount()) timeout = 0;
        else timeout = end - GetTickCount();
    }

    if (timeout >= 5000) ok_(file, line)( 0, "MsgWaitForMultipleObjects returned %#lx\n", ret );
    else ok_(file, line)( ret == WAIT_TIMEOUT, "MsgWaitForMultipleObjects returned %#lx\n", ret );
    return ret;
}

#define check_create_dispatcher_queue_controller( size, thread_type, apartment_type, expected_hr ) \
        check_create_dispatcher_queue_controller_( __LINE__, size, thread_type, apartment_type, expected_hr )
static void check_create_dispatcher_queue_controller_( unsigned int line, DWORD size, DISPATCHERQUEUE_THREAD_TYPE thread_type,
                                                       DISPATCHERQUEUE_THREAD_APARTMENTTYPE apartment_type, HRESULT expected_hr )
{
    ITypedEventHandler_DispatcherQueue_IInspectable *event_handler_iface = NULL;
    struct typed_event_handler_dispatcher_queue *event_handler = NULL;
    IDispatcherQueueController *dispatcher_queue_controller = NULL;
    struct dispatcher_queue_handler *queue_handler = NULL;
    IDispatcherQueueHandler *handler_iface = NULL;
    struct DispatcherQueueOptions options = { 0 };
    IDispatcherQueue2 *dispatcher_queue2 = NULL;
    IDispatcherQueue *dispatcher_queue = NULL;
    IAsyncAction *operation = NULL;
    IAsyncInfo *async_info = NULL;
    EventRegistrationToken token;
    AsyncStatus status;
    boolean result;
    HRESULT hr;
    DWORD ret;
    LONG ref;

    options.dwSize = size;
    options.threadType = thread_type;
    options.apartmentType = apartment_type;

    hr = CreateDispatcherQueueController( options, &dispatcher_queue_controller );
    ok_(__FILE__, line)( hr == expected_hr, "got CreateDispatcherQueueController hr %#lx.\n", hr );
    if (hr == E_INVALIDARG) return;

    hr = IDispatcherQueueController_get_DispatcherQueue( dispatcher_queue_controller, &dispatcher_queue );
    ok_(__FILE__, line)( hr == S_OK, "got IDispatcherQueueController_get_DispatcherQueue hr %#lx.\n", hr );
    if (FAILED(hr)) goto done;

    hr = IDispatcherQueue_QueryInterface( dispatcher_queue, &IID_IDispatcherQueue2, (void **)&dispatcher_queue2 );
    ok_(__FILE__, line)( hr == S_OK || broken(hr == E_NOINTERFACE) /* w1064v1809 */, "got IDispatcherQueue_QueryInterface hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IDispatcherQueue2_get_HasThreadAccess( dispatcher_queue2, &result );
        ok_(__FILE__, line)( hr == S_OK, "got IDispatcherQueue2_get_HasThreadAccess hr %#lx.\n", hr );
        ok_(__FILE__, line)( result == (thread_type == DQTYPE_THREAD_CURRENT ? TRUE : FALSE), "got IDispatcherQueue2_get_HasThreadAccess result %d.\n", result );
        ref = IDispatcherQueue2_Release( dispatcher_queue2 );
        ok_(__FILE__, line)( ref == (thread_type == DQTYPE_THREAD_CURRENT ? 2 : 3), "got IDispatcherQueue2_Release ref %ld.\n", ref );
    }

    hr = create_dispatcher_queue_handler( &handler_iface );
    ok_(__FILE__, line)( hr == S_OK, "create_dispatcher_queue_handler failed, hr %#lx.\n", hr );
    queue_handler = impl_from_IDispatcherQueueHandler( handler_iface );

    hr = IDispatcherQueue_TryEnqueue( dispatcher_queue, handler_iface, &result );
    ok_(__FILE__, line)( hr == S_OK, "got IDispatcherQueue_TryEnqueue hr %#lx.\n", hr );
    ok_(__FILE__, line)( result == TRUE, "got IDispatcherQueue_TryEnqueue result %d.\n", result );

    hr = create_typed_event_handler_dispatcher_queue( &event_handler_iface );
    ok_(__FILE__, line)( hr == S_OK, "create_typed_event_handler_dispatcher_queue failed, hr %#lx.\n", hr );
    event_handler = impl_from_ITypedEventHandler_DispatcherQueue_IInspectable( event_handler_iface );

    hr = IDispatcherQueue_add_ShutdownCompleted( dispatcher_queue, event_handler_iface, &token );
    ok_(__FILE__, line)( hr == S_OK, "got IDispatcherQueue_add_ShutdownCompleted hr %#lx.\n", hr );
    hr = IDispatcherQueueController_ShutdownQueueAsync( dispatcher_queue_controller, &operation );
    ok_(__FILE__, line)( hr == S_OK, "got IDispatcherQueueController_ShutdownQueueAsync hr %#lx.\n", hr );

    hr = IAsyncAction_QueryInterface( operation, &IID_IAsyncInfo, (void **)&async_info );
    ok_(__FILE__, line)( hr == S_OK, "got IAsyncAction_QueryInterface hr %#lx.\n", hr );

    hr = IAsyncInfo_get_Status( async_info, &status );
    ok_(__FILE__, line)( hr == S_OK, "got IAsyncInfo_get_Status hr %#lx.\n", hr );
    ok_(__FILE__, line)( status == Started, "got IAsyncInfo_get_Status status %d.\n", status );

    /* shutdown waits for queued handlers */
    if (winetest_platform_is_wine) Sleep( 200 );
    ret = WaitForSingleObject( event_handler->event, 100 );
    ok_(__FILE__, line)( ret == WAIT_TIMEOUT, "Unexpected wait result %lu.\n", ret );
    SetEvent( queue_handler->event );

    /* queue uses the message loop when dispatched on current thread */
    if (thread_type == DQTYPE_THREAD_CURRENT)
    {
        ret = WaitForSingleObject( event_handler->event, 100 );
        ok_(__FILE__, line)( ret == WAIT_TIMEOUT, "Unexpected wait result %lu.\n", ret );
        ret = msg_wait_for_events( 1, &event_handler->event, 5000 );
        ok_(__FILE__, line)( !ret, "Unexpected wait result %lu.\n", ret );
    }
    else
    {
        ret = WaitForSingleObject( event_handler->event, 5000 );
        ok_(__FILE__, line)( !ret, "Unexpected wait result %lu.\n", ret );
    }

    hr = IAsyncInfo_get_Status( async_info, &status );
    ok_(__FILE__, line)( hr == S_OK, "got IAsyncInfo_get_Status hr %#lx.\n", hr );
    ok_(__FILE__, line)( status == Completed, "got IAsyncInfo_get_Status status %d.\n", status );

    hr = IAsyncInfo_Close( async_info );
    ok_(__FILE__, line)( hr == S_OK, "got IAsyncInfo_Close hr %#lx.\n", hr );
    ref = IAsyncInfo_Release( async_info );
    ok_(__FILE__, line)( ref == 2, "got IAsyncInfo_Release ref %ld.\n", ref );
    ref = IAsyncAction_Release( operation );
    ok_(__FILE__, line)( ref == 1, "got IAsyncAction_Release ref %ld.\n", ref );
    hr = IDispatcherQueue_remove_ShutdownCompleted( dispatcher_queue, token );
    ok_(__FILE__, line)( hr == S_OK, "got IDispatcherQueue_remove_ShutdownCompleted hr %#lx.\n", hr );

    ref = ITypedEventHandler_DispatcherQueue_IInspectable_Release( event_handler_iface );
    ok_(__FILE__, line)( ref == 0, "got ITypedEventHandler_DispatcherQueue_IInspectable_Release ref %ld.\n", ref );
    ref = IDispatcherQueueHandler_Release( handler_iface );
    ok_(__FILE__, line)( ref == 0, "got IDispatcherQueueHandler_Release ref %ld.\n", ref );
    IDispatcherQueue_Release( dispatcher_queue );
done:
    IDispatcherQueueController_Release( dispatcher_queue_controller );
}

static void test_CreateDispatcherQueueController(void)
{
    IDispatcherQueueController *dispatcher_queue_controller = (void *)0xdeadbeef;
    struct DispatcherQueueOptions options = { 0 };
    HRESULT hr;

    hr = CreateDispatcherQueueController( options, NULL );
    ok( hr == E_POINTER || hr == 0x80000005 /* win10 22h2 */, "got hr %#lx.\n", hr );
    hr = CreateDispatcherQueueController( options, &dispatcher_queue_controller );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    ok( dispatcher_queue_controller == (void *)0xdeadbeef, "got dispatcher_queue_controller %p.\n", dispatcher_queue_controller );

    /* Invalid args */

    check_create_dispatcher_queue_controller( 0,                                    0,                       DQTAT_COM_NONE, E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    0,                       DQTAT_COM_ASTA, E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    0,                       DQTAT_COM_STA,  E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    DQTYPE_THREAD_CURRENT,   DQTAT_COM_NONE, E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    DQTYPE_THREAD_CURRENT,   DQTAT_COM_ASTA, E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    DQTYPE_THREAD_CURRENT,   DQTAT_COM_STA,  E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    DQTYPE_THREAD_DEDICATED, DQTAT_COM_NONE, E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    DQTYPE_THREAD_DEDICATED, DQTAT_COM_ASTA, E_INVALIDARG );
    check_create_dispatcher_queue_controller( 0,                                    DQTYPE_THREAD_DEDICATED, DQTAT_COM_STA,  E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ),     0,                       DQTAT_COM_NONE, E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ),     0,                       DQTAT_COM_ASTA, E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ),     0,                       DQTAT_COM_STA,  E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ),     0xdeadbeef,              DQTAT_COM_NONE, E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ),     0xdeadbeef,              DQTAT_COM_ASTA, E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ),     0xdeadbeef,              DQTAT_COM_STA,  E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ) - 1, DQTYPE_THREAD_CURRENT,   DQTAT_COM_NONE, E_INVALIDARG );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ) + 1, DQTYPE_THREAD_CURRENT,   DQTAT_COM_NONE, E_INVALIDARG );

    if (0) /* Silently crashes in Windows */
    {
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_DEDICATED, 0xdeadbeef,     S_OK );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_DEDICATED, DQTAT_COM_NONE, S_OK );
    }

    /* Valid args */

    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_CURRENT,   0xdeadbeef,     S_OK );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_CURRENT,   DQTAT_COM_NONE, S_OK );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_CURRENT,   DQTAT_COM_ASTA, S_OK );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_CURRENT,   DQTAT_COM_STA,  S_OK );

    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_DEDICATED, DQTAT_COM_ASTA, S_OK );
    check_create_dispatcher_queue_controller( sizeof( DispatcherQueueOptions ), DQTYPE_THREAD_DEDICATED, DQTAT_COM_STA,  S_OK );
}

static void test_DispatcherQueueController_Statics(void)
{
    static const WCHAR *dispatcher_queue_controller_statics_name = L"Windows.System.DispatcherQueueController";
    IDispatcherQueueControllerStatics *dispatcher_queue_controller_statics = (void *)0xdeadbeef;
    ITypedEventHandler_DispatcherQueue_IInspectable *event_handler_iface = (void *)0xdeadbeef;
    struct typed_event_handler_dispatcher_queue *event_handler = (void *)0xdeadbeef;
    IDispatcherQueueController *dispatcher_queue_controller = (void *)0xdeadbeef;
    struct dispatcher_queue_handler *queue_handler = (void *)0xdeadbeef;
    IDispatcherQueueHandler *handler_iface = (void *)0xdeadbeef;
    IDispatcherQueue2 *dispatcher_queue2 = (void *)0xdeadbeef;
    IDispatcherQueue *dispatcher_queue = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    IAsyncAction *operation = (void *)0xdeadbeef;
    IAsyncInfo *async_info = (void *)0xdeadbeef;
    EventRegistrationToken token;
    AsyncStatus status;
    HSTRING str = NULL;
    boolean result;
    HRESULT hr;
    DWORD ret;
    LONG ref;

    hr = WindowsCreateString( dispatcher_queue_controller_statics_name, wcslen( dispatcher_queue_controller_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( dispatcher_queue_controller_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );

    hr = IActivationFactory_QueryInterface( factory, &IID_IDispatcherQueueControllerStatics, (void **)&dispatcher_queue_controller_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IDispatcherQueueControllerStatics_CreateOnDedicatedThread( dispatcher_queue_controller_statics, NULL );
    ok( hr == E_POINTER || hr == 0x80000005 /* win10 22h2 */, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueControllerStatics_CreateOnDedicatedThread( dispatcher_queue_controller_statics, &dispatcher_queue_controller );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    if (FAILED(hr)) goto done;

    hr = IDispatcherQueueController_get_DispatcherQueue( dispatcher_queue_controller, NULL );
    ok( hr == E_POINTER || hr == 0x80000005 /* win10 22h2 */, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueController_get_DispatcherQueue( dispatcher_queue_controller, &dispatcher_queue );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( dispatcher_queue, &IID_IUnknown );
    check_interface( dispatcher_queue, &IID_IInspectable );
    check_interface( dispatcher_queue, &IID_IAgileObject );

    hr = create_dispatcher_queue_handler( &handler_iface );
    ok( hr == S_OK, "Unexpected hr %#lx.\n", hr );
    queue_handler = impl_from_IDispatcherQueueHandler( handler_iface );

    hr = IDispatcherQueue_TryEnqueue( dispatcher_queue, handler_iface, &result );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( result == TRUE, "got result %d.\n", result );

    hr = IDispatcherQueue_QueryInterface( dispatcher_queue, &IID_IDispatcherQueue2, (void **)&dispatcher_queue2 );
    ok( hr == S_OK || broken(hr == E_NOINTERFACE) /* w1064v1809 */, "got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IDispatcherQueue2_get_HasThreadAccess( dispatcher_queue2, &result );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        ok( result == FALSE, "got result %d.\n", result );
        ref = IDispatcherQueue2_Release( dispatcher_queue2 );
        ok( ref == 3, "got ref %ld.\n", ref );
    }

    hr = create_typed_event_handler_dispatcher_queue( &event_handler_iface );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    event_handler = impl_from_ITypedEventHandler_DispatcherQueue_IInspectable( event_handler_iface );
    hr = IDispatcherQueue_add_ShutdownCompleted( dispatcher_queue, event_handler_iface, &token );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IDispatcherQueueController_ShutdownQueueAsync( dispatcher_queue_controller, NULL );
    ok( hr == E_POINTER || hr == 0x80000005 /* win10 22h2 */, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueController_ShutdownQueueAsync( dispatcher_queue_controller, &operation );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( operation, &IID_IInspectable );
    check_interface( operation, &IID_IAgileObject );
    check_interface( operation, &IID_IAsyncAction );

    hr = IAsyncAction_QueryInterface( operation, &IID_IAsyncInfo, (void **)&async_info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IAsyncInfo_get_Status( async_info, &status );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( status == Started, "got status %d.\n", status );

    /* shutdown waits for queued handlers */
    if (winetest_platform_is_wine) Sleep( 200 );
    ret = WaitForSingleObject( event_handler->event, 100 );
    ok( ret == WAIT_TIMEOUT, "Unexpected wait result %lu.\n", ret );

    SetEvent( queue_handler->event );
    ret = WaitForSingleObject( event_handler->event, 5000 );
    ok( !ret, "Unexpected wait result %lu.\n", ret );

    hr = IAsyncInfo_get_Status( async_info, &status );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( status == Completed, "got status %d.\n", status );

    hr = IAsyncInfo_Close( async_info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ref = IAsyncInfo_Release( async_info );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IAsyncAction_Release( operation );
    ok( ref == 1, "got ref %ld.\n", ref );
    hr = IDispatcherQueue_remove_ShutdownCompleted( dispatcher_queue, token );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IDispatcherQueue_TryEnqueue( dispatcher_queue, handler_iface, &result );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( result == FALSE, "got result %d.\n", result );

    ref = ITypedEventHandler_DispatcherQueue_IInspectable_Release( event_handler_iface );
    ok( ref == 0, "got ref %ld.\n", ref );
    ref = IDispatcherQueueHandler_Release( handler_iface );
    ok( ref == 0, "got ref %ld.\n", ref );
    IDispatcherQueue_Release( dispatcher_queue );
    IDispatcherQueueController_Release( dispatcher_queue_controller );
done:
    ref = IDispatcherQueueControllerStatics_Release( dispatcher_queue_controller_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

struct order_handler
{
    IDispatcherQueueHandler IDispatcherQueueHandler_iface;
    LONG ref;
    int id;
    int *log;
    LONG *log_count;
    HANDLE done_event;
};

static struct order_handler *impl_from_order_handler( IDispatcherQueueHandler *iface )
{
    return CONTAINING_RECORD( iface, struct order_handler, IDispatcherQueueHandler_iface );
}

static HRESULT WINAPI order_handler_QueryInterface( IDispatcherQueueHandler *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IDispatcherQueueHandler ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = iface;
        IDispatcherQueueHandler_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI order_handler_AddRef( IDispatcherQueueHandler *iface )
{
    struct order_handler *impl = impl_from_order_handler( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI order_handler_Release( IDispatcherQueueHandler *iface )
{
    struct order_handler *impl = impl_from_order_handler( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI order_handler_Invoke( IDispatcherQueueHandler *iface )
{
    struct order_handler *impl = impl_from_order_handler( iface );
    LONG idx = InterlockedIncrement( impl->log_count ) - 1;
    impl->log[idx] = impl->id;
    if (impl->done_event) SetEvent( impl->done_event );
    return S_OK;
}

static const IDispatcherQueueHandlerVtbl order_handler_vtbl =
{
    order_handler_QueryInterface,
    order_handler_AddRef,
    order_handler_Release,
    order_handler_Invoke,
};

static IDispatcherQueueHandler *create_order_handler( int id, int *log, LONG *log_count, HANDLE done_event )
{
    struct order_handler *impl = calloc( 1, sizeof(*impl) );
    impl->IDispatcherQueueHandler_iface.lpVtbl = &order_handler_vtbl;
    impl->ref = 1;
    impl->id = id;
    impl->log = log;
    impl->log_count = log_count;
    impl->done_event = done_event;
    return &impl->IDispatcherQueueHandler_iface;
}

struct shutdown_starting_handler
{
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs iface;
    LONG ref;
    int *log;
    LONG *log_count;
    IDeferral *deferral;
    IDispatcherQueueHandler *late_cb;
    boolean late_enqueue_result;
    HRESULT late_enqueue_hr;
};

static struct shutdown_starting_handler *impl_from_ss_handler(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct shutdown_starting_handler, iface );
}

static HRESULT WINAPI ss_handler_QueryInterface(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = iface;
        ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ss_handler_AddRef(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface )
{
    struct shutdown_starting_handler *impl = impl_from_ss_handler( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ss_handler_Release(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface )
{
    struct shutdown_starting_handler *impl = impl_from_ss_handler( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->deferral) IDeferral_Release( impl->deferral );
        if (impl->late_cb) IDispatcherQueueHandler_Release( impl->late_cb );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ss_handler_Invoke(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface,
    IDispatcherQueue *sender, IDispatcherQueueShutdownStartingEventArgs *args )
{
    struct shutdown_starting_handler *impl = impl_from_ss_handler( iface );
    LONG idx = InterlockedIncrement( impl->log_count ) - 1;
    HRESULT hr;

    impl->log[idx] = 100;
    hr = IDispatcherQueueShutdownStartingEventArgs_GetDeferral( args, &impl->deferral );
    ok( hr == S_OK, "GetDeferral failed, hr %#lx.\n", hr );
    ok( impl->deferral != NULL, "Expected non-NULL deferral.\n" );

    if (impl->late_cb)
        impl->late_enqueue_hr = IDispatcherQueue_TryEnqueue( sender, impl->late_cb, &impl->late_enqueue_result );
    return S_OK;
}

static const ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgsVtbl ss_handler_vtbl =
{
    ss_handler_QueryInterface,
    ss_handler_AddRef,
    ss_handler_Release,
    ss_handler_Invoke,
};

struct shutdown_completed_log_handler
{
    ITypedEventHandler_DispatcherQueue_IInspectable iface;
    LONG ref;
    int *log;
    LONG *log_count;
    HANDLE event;
};

static HRESULT WINAPI sc_log_QueryInterface( ITypedEventHandler_DispatcherQueue_IInspectable *iface,
                                             REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_ITypedEventHandler_DispatcherQueue_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = iface;
        ITypedEventHandler_DispatcherQueue_IInspectable_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sc_log_AddRef( ITypedEventHandler_DispatcherQueue_IInspectable *iface )
{
    struct shutdown_completed_log_handler *impl = CONTAINING_RECORD( iface, struct shutdown_completed_log_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sc_log_Release( ITypedEventHandler_DispatcherQueue_IInspectable *iface )
{
    struct shutdown_completed_log_handler *impl = CONTAINING_RECORD( iface, struct shutdown_completed_log_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI sc_log_Invoke( ITypedEventHandler_DispatcherQueue_IInspectable *iface,
                                     IDispatcherQueue *sender, IInspectable *args )
{
    struct shutdown_completed_log_handler *impl = CONTAINING_RECORD( iface, struct shutdown_completed_log_handler, iface );
    LONG idx = InterlockedIncrement( impl->log_count ) - 1;
    impl->log[idx] = 200;
    SetEvent( impl->event );
    return S_OK;
}

static const ITypedEventHandler_DispatcherQueue_IInspectableVtbl sc_log_vtbl =
{
    sc_log_QueryInterface,
    sc_log_AddRef,
    sc_log_Release,
    sc_log_Invoke,
};

struct action_completed_handler
{
    IAsyncActionCompletedHandler iface;
    LONG ref;
    int *log;
    LONG *log_count;
    AsyncStatus status;
    HANDLE event;
};

static HRESULT WINAPI action_comp_QueryInterface( IAsyncActionCompletedHandler *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IAsyncActionCompletedHandler ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = iface;
        IAsyncActionCompletedHandler_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI action_comp_AddRef( IAsyncActionCompletedHandler *iface )
{
    struct action_completed_handler *impl = CONTAINING_RECORD( iface, struct action_completed_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI action_comp_Release( IAsyncActionCompletedHandler *iface )
{
    struct action_completed_handler *impl = CONTAINING_RECORD( iface, struct action_completed_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI action_comp_Invoke( IAsyncActionCompletedHandler *iface, IAsyncAction *action, AsyncStatus status )
{
    struct action_completed_handler *impl = CONTAINING_RECORD( iface, struct action_completed_handler, iface );
    LONG idx = InterlockedIncrement( impl->log_count ) - 1;
    impl->log[idx] = 300;
    impl->status = status;
    SetEvent( impl->event );
    return S_OK;
}

static const IAsyncActionCompletedHandlerVtbl action_comp_vtbl =
{
    action_comp_QueryInterface,
    action_comp_AddRef,
    action_comp_Release,
    action_comp_Invoke,
};

struct timer_tick_handler
{
    ITypedEventHandler_DispatcherQueueTimer_IInspectable iface;
    LONG ref;
    IDispatcherQueue2 *queue2;
    LONG tick_count;
    LONG target_ticks;
    boolean saw_thread_access;
    boolean running_during_tick;
    HANDLE event;
};

static HRESULT WINAPI tick_handler_QueryInterface( ITypedEventHandler_DispatcherQueueTimer_IInspectable *iface,
                                                   REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_ITypedEventHandler_DispatcherQueueTimer_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = iface;
        ITypedEventHandler_DispatcherQueueTimer_IInspectable_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tick_handler_AddRef( ITypedEventHandler_DispatcherQueueTimer_IInspectable *iface )
{
    struct timer_tick_handler *impl = CONTAINING_RECORD( iface, struct timer_tick_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI tick_handler_Release( ITypedEventHandler_DispatcherQueueTimer_IInspectable *iface )
{
    struct timer_tick_handler *impl = CONTAINING_RECORD( iface, struct timer_tick_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI tick_handler_Invoke( ITypedEventHandler_DispatcherQueueTimer_IInspectable *iface,
                                           IDispatcherQueueTimer *sender, IInspectable *args )
{
    struct timer_tick_handler *impl = CONTAINING_RECORD( iface, struct timer_tick_handler, iface );
    boolean access = FALSE, running = TRUE;
    LONG count;

    IDispatcherQueue2_get_HasThreadAccess( impl->queue2, &access );
    IDispatcherQueueTimer_get_IsRunning( sender, &running );
    if (access) impl->saw_thread_access = TRUE;
    impl->running_during_tick = running;
    count = InterlockedIncrement( &impl->tick_count );
    if (count >= impl->target_ticks) SetEvent( impl->event );
    return S_OK;
}

static const ITypedEventHandler_DispatcherQueueTimer_IInspectableVtbl tick_handler_vtbl =
{
    tick_handler_QueryInterface,
    tick_handler_AddRef,
    tick_handler_Release,
    tick_handler_Invoke,
};

struct current_thread_worker_ctx
{
    IDispatcherQueue *queue;
    HANDLE ready_event;
    HANDLE done_event;
};

static DWORD WINAPI current_thread_worker_proc( void *param )
{
    struct current_thread_worker_ctx *ctx = param;
    IDispatcherQueue *q1 = NULL, *q2 = NULL, *q3 = NULL;
    IDispatcherQueue2 *q2_iface = NULL;
    boolean access = FALSE;
    HRESULT hr;

    hr = GetDispatcherQueueForCurrentThread( &q1 );
    ok( hr == S_OK && q1 == NULL, "Expected NULL queue initially, got hr %#lx, q %p.\n", hr, q1 );

    hr = CreateDispatcherQueueForCurrentThread( &q1 );
    ok( hr == S_OK && q1 != NULL, "CreateDispatcherQueueForCurrentThread failed, hr %#lx.\n", hr );
    hr = CreateDispatcherQueueForCurrentThread( &q2 );
    ok( hr == S_OK && q2 == q1, "Expected idempotent queue, got hr %#lx, q1 %p, q2 %p.\n", hr, q1, q2 );
    hr = GetDispatcherQueueForCurrentThread( &q3 );
    ok( hr == S_OK && q3 == q1, "GetDispatcherQueueForCurrentThread mismatch, hr %#lx.\n", hr );

    hr = IDispatcherQueue_QueryInterface( q1, &IID_IDispatcherQueue2, (void **)&q2_iface );
    ok( hr == S_OK, "QI IDispatcherQueue2 failed, hr %#lx.\n", hr );
    hr = IDispatcherQueue2_get_HasThreadAccess( q2_iface, &access );
    ok( hr == S_OK && access == TRUE, "Expected HasThreadAccess TRUE, hr %#lx, access %d.\n", hr, access );
    IDispatcherQueue2_Release( q2_iface );

    ctx->queue = q1;
    SetEvent( ctx->ready_event );
    WaitForSingleObject( ctx->done_event, 5000 );

    IDispatcherQueue_Release( q3 );
    IDispatcherQueue_Release( q2 );
    return 0;
}

static void test_current_thread_apis(void)
{
    struct DispatcherQueueOptions opts = { sizeof(opts), DQTYPE_THREAD_CURRENT, DQTAT_COM_NONE };
    IDispatcherQueueController *ctrl = NULL, *ctrl2 = (void *)0xdeadbeef;
    IDispatcherQueueStatics *statics = NULL;
    IActivationFactory *factory = NULL;
    IDispatcherQueue *q = (void *)0xdeadbeef, *q1 = NULL, *q2 = NULL, *q3 = NULL;
    IAsyncAction *op = NULL;
    IAsyncInfo *info = NULL;
    TrustLevel trust = FullTrust;
    struct current_thread_worker_ctx ctx = { 0 };
    HANDLE thread;
    HSTRING str;
    AsyncStatus status;
    HRESULT hr;

    hr = GetDispatcherQueueForCurrentThread( NULL );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    hr = GetDispatcherQueueForCurrentThread( &q );
    ok( hr == S_OK && q == NULL, "got hr %#lx, q %p.\n", hr, q );

    hr = WindowsCreateString( RuntimeClass_Windows_System_DispatcherQueue,
                              wcslen( RuntimeClass_Windows_System_DispatcherQueue ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(DispatcherQueue) failed, hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        check_interface( factory, &IID_IUnknown );
        check_interface( factory, &IID_IInspectable );
        check_interface( factory, &IID_IAgileObject );
        hr = IActivationFactory_GetTrustLevel( factory, &trust );
        ok( hr == S_OK && trust == BaseTrust, "got hr %#lx, trust %d.\n", hr, trust );

        hr = IActivationFactory_QueryInterface( factory, &IID_IDispatcherQueueStatics, (void **)&statics );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        hr = IDispatcherQueueStatics_GetForCurrentThread( statics, NULL );
        ok( hr == E_POINTER, "got hr %#lx.\n", hr );
        q = (void *)0xdeadbeef;
        hr = IDispatcherQueueStatics_GetForCurrentThread( statics, &q );
        ok( hr == S_OK && q == NULL, "got hr %#lx, q %p.\n", hr, q );
    }

    hr = CreateDispatcherQueueController( opts, &ctrl );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    /* Duplicate controller on the same thread must fail with RPC_E_WRONG_THREAD */
    hr = CreateDispatcherQueueController( opts, &ctrl2 );
    ok( hr == RPC_E_WRONG_THREAD, "got duplicate hr %#lx.\n", hr );
    ok( ctrl2 == NULL, "got ctrl2 %p.\n", ctrl2 );

    hr = IDispatcherQueueController_get_DispatcherQueue( ctrl, &q1 );
    ok( hr == S_OK && q1 != NULL, "got hr %#lx.\n", hr );
    hr = GetDispatcherQueueForCurrentThread( &q2 );
    ok( hr == S_OK && q2 == q1, "got hr %#lx, q1 %p, q2 %p.\n", hr, q1, q2 );
    if (statics)
    {
        hr = IDispatcherQueueStatics_GetForCurrentThread( statics, &q3 );
        ok( hr == S_OK && q3 == q1, "got hr %#lx, q1 %p, q3 %p.\n", hr, q1, q3 );
        IDispatcherQueue_Release( q3 );
    }
    IDispatcherQueue_Release( q2 );
    IDispatcherQueue_Release( q1 );

    hr = IDispatcherQueueController_ShutdownQueueAsync( ctrl, &op );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IAsyncAction_QueryInterface( op, &IID_IAsyncInfo, (void **)&info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    wait_messages( 50 );
    hr = IAsyncInfo_get_Status( info, &status );
    ok( hr == S_OK && status == Completed, "got hr %#lx, status %d.\n", hr, status );
    IAsyncInfo_Release( info );
    IAsyncAction_Release( op );
    IDispatcherQueueController_Release( ctrl );

    /* After shutdown completes, TLS slot must be cleared */
    q = (void *)0xdeadbeef;
    hr = GetDispatcherQueueForCurrentThread( &q );
    ok( hr == S_OK && q == NULL, "Expected NULL after shutdown, hr %#lx, q %p.\n", hr, q );
    if (statics)
    {
        q = (void *)0xdeadbeef;
        hr = IDispatcherQueueStatics_GetForCurrentThread( statics, &q );
        ok( hr == S_OK && q == NULL, "Expected NULL from statics after shutdown, hr %#lx, q %p.\n", hr, q );
        IDispatcherQueueStatics_Release( statics );
    }
    if (factory) IActivationFactory_Release( factory );

    /* Test CreateDispatcherQueueForCurrentThread idempotency on a worker thread */
    ctx.ready_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    ctx.done_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    thread = CreateThread( NULL, 0, current_thread_worker_proc, &ctx, 0, NULL );
    ok( thread != NULL, "CreateThread failed.\n" );
    WaitForSingleObject( ctx.ready_event, 5000 );
    if (ctx.queue)
    {
        IDispatcherQueue2 *q2_iface = NULL;
        boolean access = TRUE;
        hr = IDispatcherQueue_QueryInterface( ctx.queue, &IID_IDispatcherQueue2, (void **)&q2_iface );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        hr = IDispatcherQueue2_get_HasThreadAccess( q2_iface, &access );
        ok( hr == S_OK && access == FALSE, "Expected FALSE from foreign thread, hr %#lx, access %d.\n", hr, access );
        IDispatcherQueue2_Release( q2_iface );
    }
    SetEvent( ctx.done_event );
    WaitForSingleObject( thread, 5000 );
    CloseHandle( thread );
    CloseHandle( ctx.ready_event );
    CloseHandle( ctx.done_event );
    if (ctx.queue) IDispatcherQueue_Release( ctx.queue );
}

static void test_priority_and_shutdown_deferrals(void)
{
    struct DispatcherQueueOptions opts = { sizeof(opts), DQTYPE_THREAD_CURRENT, DQTAT_COM_NONE };
    IDispatcherQueueController *ctrl = NULL;
    IDispatcherQueue *queue = NULL;
    IDispatcherQueueHandler *h;
    struct shutdown_starting_handler *ss;
    struct shutdown_completed_log_handler *sc;
    struct action_completed_handler *ac;
    EventRegistrationToken ss_tok, sc_tok;
    IAsyncAction *op = NULL, *op2 = NULL;
    IAsyncInfo *info = NULL;
    IClosable *closable = NULL;
    HANDLE sc_event, ac_event;
    int prio_log[8] = { 0 }, sd_log[8] = { 0 };
    LONG prio_count = 0, sd_count = 0;
    static const int expected_prio[6] = { 3, 6, 2, 5, 1, 4 };
    static const int expected_sd[5] = { 100, 101, 102, 200, 300 };
    AsyncStatus status;
    boolean res;
    HRESULT hr;
    int i;

    hr = CreateDispatcherQueueController( opts, &ctrl );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueController_get_DispatcherQueue( ctrl, &queue );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    /* Parameter validation */
    h = create_order_handler( 99, prio_log, &prio_count, NULL );
    hr = IDispatcherQueue_TryEnqueue( queue, h, NULL );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    res = TRUE;
    hr = IDispatcherQueue_TryEnqueue( queue, NULL, &res );
    ok( hr == E_INVALIDARG && res == FALSE, "got hr %#lx, res %d.\n", hr, res );
    res = TRUE;
    hr = IDispatcherQueue_TryEnqueueWithPriority( queue, (DispatcherQueuePriority)99, h, &res );
    ok( hr == E_INVALIDARG && res == FALSE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    /* Priority ordering: enqueue Low, Normal, High while paused, pump, verify High > Normal > Low FIFO */
    h = create_order_handler( 1, prio_log, &prio_count, NULL );
    hr = IDispatcherQueue_TryEnqueueWithPriority( queue, DispatcherQueuePriority_Low, h, &res );
    ok( hr == S_OK && res == TRUE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    h = create_order_handler( 2, prio_log, &prio_count, NULL );
    hr = IDispatcherQueue_TryEnqueueWithPriority( queue, DispatcherQueuePriority_Normal, h, &res );
    ok( hr == S_OK && res == TRUE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    h = create_order_handler( 3, prio_log, &prio_count, NULL );
    hr = IDispatcherQueue_TryEnqueueWithPriority( queue, DispatcherQueuePriority_High, h, &res );
    ok( hr == S_OK && res == TRUE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    h = create_order_handler( 4, prio_log, &prio_count, NULL );
    hr = IDispatcherQueue_TryEnqueueWithPriority( queue, DispatcherQueuePriority_Low, h, &res );
    ok( hr == S_OK && res == TRUE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    h = create_order_handler( 5, prio_log, &prio_count, NULL );
    hr = IDispatcherQueue_TryEnqueueWithPriority( queue, DispatcherQueuePriority_Normal, h, &res );
    ok( hr == S_OK && res == TRUE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    h = create_order_handler( 6, prio_log, &prio_count, NULL );
    hr = IDispatcherQueue_TryEnqueueWithPriority( queue, DispatcherQueuePriority_High, h, &res );
    ok( hr == S_OK && res == TRUE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    wait_messages( 50 );
    ok( prio_count == 6, "Expected 6 callbacks, got %ld.\n", prio_count );
    for (i = 0; i < 6; i++)
        ok( prio_log[i] == expected_prio[i], "prio_log[%d] = %d, expected %d.\n", i, prio_log[i], expected_prio[i] );

    /* ShutdownStarting deferral + late cleanup callbacks + IAsyncAction::Completed ordering */
    sc_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    ac_event = CreateEventW( NULL, TRUE, FALSE, NULL );

    ss = calloc( 1, sizeof(*ss) );
    ss->iface.lpVtbl = &ss_handler_vtbl;
    ss->ref = 1;
    ss->log = sd_log;
    ss->log_count = &sd_count;
    ss->late_cb = create_order_handler( 101, sd_log, &sd_count, NULL );

    sc = calloc( 1, sizeof(*sc) );
    sc->iface.lpVtbl = &sc_log_vtbl;
    sc->ref = 1;
    sc->log = sd_log;
    sc->log_count = &sd_count;
    sc->event = sc_event;

    ac = calloc( 1, sizeof(*ac) );
    ac->iface.lpVtbl = &action_comp_vtbl;
    ac->ref = 1;
    ac->log = sd_log;
    ac->log_count = &sd_count;
    ac->event = ac_event;

    hr = IDispatcherQueue_add_ShutdownStarting( queue, &ss->iface, &ss_tok );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueue_add_ShutdownCompleted( queue, &sc->iface, &sc_tok );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IDispatcherQueueController_ShutdownQueueAsync( ctrl, &op );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueController_ShutdownQueueAsync( ctrl, &op2 );
    ok( hr == E_ILLEGAL_METHOD_CALL, "got second ShutdownQueueAsync hr %#lx.\n", hr );

    hr = IAsyncAction_put_Completed( op, &ac->iface );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IAsyncAction_QueryInterface( op, &IID_IAsyncInfo, (void **)&info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    /* Pump while deferral is still held: ShutdownStarting + late_cb (101) run, ShutdownCompleted must wait! */
    wait_messages( 50 );
    ok( ss->late_enqueue_hr == S_OK && ss->late_enqueue_result == TRUE,
        "Expected late TryEnqueue in ShutdownStarting to succeed, hr %#lx, res %d.\n",
        ss->late_enqueue_hr, ss->late_enqueue_result );
    ok( sd_count == 2, "Expected 2 steps while deferred, got %ld.\n", sd_count );
    ok( WaitForSingleObject( sc_event, 0 ) == WAIT_TIMEOUT, "ShutdownCompleted fired before deferral completed!\n" );
    hr = IAsyncInfo_get_Status( info, &status );
    ok( hr == S_OK && status == Started, "Expected Started while deferred, got hr %#lx, status %d.\n", hr, status );

    /* Enqueue second late cleanup callback (102) while deferred, then complete deferral */
    h = create_order_handler( 102, sd_log, &sd_count, NULL );
    hr = IDispatcherQueue_TryEnqueue( queue, h, &res );
    ok( hr == S_OK && res == TRUE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    hr = IDeferral_Complete( ss->deferral );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    /* Second Complete and Close must be safe no-ops */
    hr = IDeferral_Complete( ss->deferral );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDeferral_QueryInterface( ss->deferral, &IID_IClosable, (void **)&closable );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IClosable_Close( closable );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IClosable_Release( closable );

    ok( msg_wait_for_events( 1, &ac_event, 5000 ) == WAIT_OBJECT_0, "Timed out waiting for shutdown action.\n" );
    ok( sd_count == 5, "Expected 5 shutdown steps, got %ld.\n", sd_count );
    for (i = 0; i < 5; i++)
        ok( sd_log[i] == expected_sd[i], "sd_log[%d] = %d, expected %d.\n", i, sd_log[i], expected_sd[i] );
    ok( ac->status == Completed, "got ac->status %d.\n", ac->status );

    hr = IAsyncInfo_get_Status( info, &status );
    ok( hr == S_OK && status == Completed, "got hr %#lx, status %d.\n", hr, status );
    hr = IAsyncAction_GetResults( op );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    /* TryEnqueue after closing must return S_OK + FALSE */
    h = create_order_handler( 999, sd_log, &sd_count, NULL );
    res = TRUE;
    hr = IDispatcherQueue_TryEnqueue( queue, h, &res );
    ok( hr == S_OK && res == FALSE, "got hr %#lx, res %d.\n", hr, res );
    IDispatcherQueueHandler_Release( h );

    IDispatcherQueue_remove_ShutdownStarting( queue, ss_tok );
    IDispatcherQueue_remove_ShutdownCompleted( queue, sc_tok );
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs_Release( &ss->iface );
    ITypedEventHandler_DispatcherQueue_IInspectable_Release( &sc->iface );
    IAsyncActionCompletedHandler_Release( &ac->iface );
    IAsyncInfo_Release( info );
    IAsyncAction_Release( op );
    IDispatcherQueue_Release( queue );
    IDispatcherQueueController_Release( ctrl );
    CloseHandle( sc_event );
    CloseHandle( ac_event );
}

static void test_DispatcherQueueTimer(void)
{
    struct DispatcherQueueOptions opts = { sizeof(opts), DQTYPE_THREAD_DEDICATED, DQTAT_COM_ASTA };
    IDispatcherQueueController *ctrl = NULL;
    IDispatcherQueue *queue = NULL;
    IDispatcherQueue2 *queue2 = NULL;
    IDispatcherQueueTimer *timer = NULL;
    struct timer_tick_handler *tick;
    EventRegistrationToken tok;
    IAsyncAction *op = NULL;
    IAsyncInfo *info = NULL;
    TrustLevel trust = FullTrust;
    TimeSpan ts;
    boolean b;
    HRESULT hr;
    DWORD ret;

    hr = CreateDispatcherQueueController( opts, &ctrl );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueController_get_DispatcherQueue( ctrl, &queue );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueue_QueryInterface( queue, &IID_IDispatcherQueue2, (void **)&queue2 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IDispatcherQueue_CreateTimer( queue, NULL );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    hr = IDispatcherQueue_CreateTimer( queue, &timer );
    ok( hr == S_OK && timer != NULL, "got hr %#lx.\n", hr );

    check_interface( timer, &IID_IUnknown );
    check_interface( timer, &IID_IInspectable );
    check_interface( timer, &IID_IAgileObject );
    hr = IDispatcherQueueTimer_GetTrustLevel( timer, &trust );
    ok( hr == S_OK && trust == BaseTrust, "got hr %#lx, trust %d.\n", hr, trust );

    /* Defaults */
    ts.Duration = 123;
    hr = IDispatcherQueueTimer_get_Interval( timer, &ts );
    ok( hr == S_OK && ts.Duration == 0, "got hr %#lx, Duration %I64d.\n", hr, ts.Duration );
    b = FALSE;
    hr = IDispatcherQueueTimer_get_IsRepeating( timer, &b );
    ok( hr == S_OK && b == TRUE, "got hr %#lx, IsRepeating %d.\n", hr, b );
    b = TRUE;
    hr = IDispatcherQueueTimer_get_IsRunning( timer, &b );
    ok( hr == S_OK && b == FALSE, "got hr %#lx, IsRunning %d.\n", hr, b );

    /* Negative interval rejected */
    ts.Duration = -1;
    hr = IDispatcherQueueTimer_put_Interval( timer, ts );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );

    /* Single-shot timer started from foreign thread */
    tick = calloc( 1, sizeof(*tick) );
    tick->iface.lpVtbl = &tick_handler_vtbl;
    tick->ref = 1;
    tick->queue2 = queue2;
    tick->target_ticks = 1;
    tick->running_during_tick = TRUE;
    tick->event = CreateEventW( NULL, TRUE, FALSE, NULL );

    hr = IDispatcherQueueTimer_add_Tick( timer, &tick->iface, &tok );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueTimer_put_IsRepeating( timer, FALSE );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ts.Duration = 20 * 10000; /* 20ms */
    hr = IDispatcherQueueTimer_put_Interval( timer, ts );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueTimer_Start( timer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    ret = WaitForSingleObject( tick->event, 5000 );
    ok( ret == WAIT_OBJECT_0, "Single-shot timer timed out, ret %lu.\n", ret );
    ok( tick->saw_thread_access == TRUE, "Expected Tick on owning thread.\n" );
    ok( tick->running_during_tick == FALSE, "Expected IsRunning == FALSE for non-repeating tick.\n" );
    Sleep( 80 );
    ok( tick->tick_count == 1, "Expected exactly 1 tick, got %ld.\n", tick->tick_count );
    hr = IDispatcherQueueTimer_get_IsRunning( timer, &b );
    ok( hr == S_OK && b == FALSE, "got hr %#lx, IsRunning %d.\n", hr, b );

    /* Repeating timer started from foreign thread */
    ResetEvent( tick->event );
    tick->tick_count = 0;
    tick->target_ticks = 3;
    tick->saw_thread_access = FALSE;

    hr = IDispatcherQueueTimer_put_IsRepeating( timer, TRUE );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ts.Duration = 25 * 10000; /* 25ms */
    hr = IDispatcherQueueTimer_put_Interval( timer, ts );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueTimer_Start( timer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    ret = WaitForSingleObject( tick->event, 5000 );
    ok( ret == WAIT_OBJECT_0, "Repeating timer timed out, ret %lu.\n", ret );
    ok( tick->tick_count >= 3, "Expected >= 3 ticks, got %ld.\n", tick->tick_count );
    ok( tick->saw_thread_access == TRUE, "Expected repeating ticks on owning thread.\n" );

    hr = IDispatcherQueueTimer_Stop( timer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueTimer_get_IsRunning( timer, &b );
    ok( hr == S_OK && b == FALSE, "got hr %#lx, IsRunning %d.\n", hr, b );

    /* Active timer stops cleanly on queue shutdown */
    hr = IDispatcherQueueTimer_Start( timer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueController_ShutdownQueueAsync( ctrl, &op );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IAsyncAction_QueryInterface( op, &IID_IAsyncInfo, (void **)&info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    {
        AsyncStatus st = Started;
        DWORD deadline = GetTickCount() + 5000;
        while (GetTickCount() < deadline)
        {
            IAsyncInfo_get_Status( info, &st );
            if (st == Completed) break;
            Sleep( 10 );
        }
        ok( st == Completed, "Expected shutdown Completed, got %d.\n", st );
    }

    hr = IDispatcherQueueTimer_get_IsRunning( timer, &b );
    ok( hr == S_OK && b == FALSE, "Expected timer stopped after shutdown, hr %#lx, IsRunning %d.\n", hr, b );
    hr = IDispatcherQueueTimer_Start( timer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDispatcherQueueTimer_get_IsRunning( timer, &b );
    ok( hr == S_OK && b == FALSE, "Expected Start on shut-down queue to stay stopped, hr %#lx, IsRunning %d.\n", hr, b );

    IDispatcherQueueTimer_remove_Tick( timer, tok );
    CloseHandle( tick->event );
    ITypedEventHandler_DispatcherQueueTimer_IInspectable_Release( &tick->iface );
    IDispatcherQueueTimer_Release( timer );
    IAsyncInfo_Release( info );
    IAsyncAction_Release( op );
    IDispatcherQueue2_Release( queue2 );
    IDispatcherQueue_Release( queue );
    IDispatcherQueueController_Release( ctrl );
}

struct abandoned_deferral_handler
{
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs iface;
    LONG ref;
    LONG fired;
};

static HRESULT WINAPI abandoned_def_QI(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface,
    REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs ))
    {
        *out = iface;
        ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI abandoned_def_AddRef(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct abandoned_deferral_handler, iface )->ref );
}

static ULONG WINAPI abandoned_def_Release(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface )
{
    struct abandoned_deferral_handler *impl = CONTAINING_RECORD( iface, struct abandoned_deferral_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI abandoned_def_Invoke(
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *iface,
    IDispatcherQueue *sender, IDispatcherQueueShutdownStartingEventArgs *args )
{
    struct abandoned_deferral_handler *impl = CONTAINING_RECORD( iface, struct abandoned_deferral_handler, iface );
    IDeferral *def = NULL;
    HRESULT hr;

    hr = IDispatcherQueueShutdownStartingEventArgs_GetDeferral( args, &def );
    ok( hr == S_OK && def != NULL, "GetDeferral hr %#lx.\n", hr );
    /* Deliberately release without calling Complete() or Close() to test auto-complete. */
    if (def) IDeferral_Release( def );
    InterlockedIncrement( &impl->fired );
    return S_OK;
}

static const struct ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgsVtbl abandoned_def_vtbl =
{
    abandoned_def_QI,
    abandoned_def_AddRef,
    abandoned_def_Release,
    abandoned_def_Invoke,
};

static DWORD WINAPI off_thread_release_ctrl_proc( void *param )
{
    IDispatcherQueueController *ctrl = param;
    IDispatcherQueueController_Release( ctrl );
    return 0;
}

static void test_hardening_regressions(void)
{
    DispatcherQueueOptions opts = { sizeof(opts), DQTYPE_THREAD_CURRENT, DQTAT_COM_NONE };
    IDispatcherQueueController *ctrl = NULL;
    IDispatcherQueue *queue = NULL, *cur = NULL;
    IAsyncAction *op = NULL;
    IAsyncInfo *info = NULL;
    struct abandoned_deferral_handler *def_h;
    EventRegistrationToken tok;
    AsyncStatus st = Started;
    HANDLE th;
    MSG msg;
    HRESULT hr;

    /* 1. Releasing a ShutdownStarting deferral without Complete() must not deadlock shutdown. */
    hr = CreateDispatcherQueueController( opts, &ctrl );
    ok( hr == S_OK, "CreateDispatcherQueueController hr %#lx.\n", hr );
    hr = IDispatcherQueueController_get_DispatcherQueue( ctrl, &queue );
    ok( hr == S_OK, "get_DispatcherQueue hr %#lx.\n", hr );

    def_h = calloc( 1, sizeof(*def_h) );
    def_h->iface.lpVtbl = &abandoned_def_vtbl;
    def_h->ref = 1;
    hr = IDispatcherQueue_add_ShutdownStarting( queue, &def_h->iface, &tok );
    ok( hr == S_OK, "add_ShutdownStarting hr %#lx.\n", hr );

    hr = IDispatcherQueueController_ShutdownQueueAsync( ctrl, &op );
    ok( hr == S_OK, "ShutdownQueueAsync hr %#lx.\n", hr );
    hr = IAsyncAction_QueryInterface( op, &IID_IAsyncInfo, (void **)&info );
    ok( hr == S_OK, "QI IAsyncInfo hr %#lx.\n", hr );

    while (PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE ))
    {
        TranslateMessage( &msg );
        DispatchMessageW( &msg );
    }
    hr = IAsyncInfo_get_Status( info, &st );
    ok( hr == S_OK && st == Completed, "Abandoned deferral should auto-complete, status %d (hr %#lx).\n", st, hr );
    ok( def_h->fired == 1, "Expected ShutdownStarting fired once, got %ld.\n", def_h->fired );

    IDispatcherQueue_remove_ShutdownStarting( queue, tok );
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs_Release( &def_h->iface );
    IAsyncInfo_Release( info );
    IAsyncAction_Release( op );
    IDispatcherQueue_Release( queue );
    IDispatcherQueueController_Release( ctrl );

    /* 2. Releasing DQTYPE_THREAD_CURRENT controller off-thread without ShutdownQueueAsync must not UAF. */
    hr = CreateDispatcherQueueController( opts, &ctrl );
    ok( hr == S_OK, "CreateDispatcherQueueController (off-thread) hr %#lx.\n", hr );

    th = CreateThread( NULL, 0, off_thread_release_ctrl_proc, ctrl, 0, NULL );
    ok( th != NULL, "CreateThread failed.\n" );
    ok( WaitForSingleObject( th, 5000 ) == WAIT_OBJECT_0, "off-thread release timed out.\n" );
    CloseHandle( th );

    while (PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE ))
    {
        TranslateMessage( &msg );
        DispatchMessageW( &msg );
    }

    cur = (IDispatcherQueue *)0xdeadbeef;
    hr = GetDispatcherQueueForCurrentThread( &cur );
    ok( hr == S_OK && cur == NULL, "Expected NULL after off-thread release, got %p (hr %#lx).\n", cur, hr );

    /* Verify creating a fresh queue on the same thread succeeds cleanly. */
    ctrl = NULL;
    hr = CreateDispatcherQueueController( opts, &ctrl );
    ok( hr == S_OK && ctrl != NULL, "Re-creating queue after off-thread release hr %#lx.\n", hr );
    hr = IDispatcherQueueController_ShutdownQueueAsync( ctrl, &op );
    ok( hr == S_OK, "ShutdownQueueAsync hr %#lx.\n", hr );
    while (PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE ))
    {
        TranslateMessage( &msg );
        DispatchMessageW( &msg );
    }
    IAsyncAction_Release( op );
    IDispatcherQueueController_Release( ctrl );
}

START_TEST(coremessaging)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_CreateDispatcherQueueController();
    test_DispatcherQueueController_Statics();
    test_current_thread_apis();
    test_priority_and_shutdown_deferrals();
    test_DispatcherQueueTimer();
    test_hardening_regressions();

    RoUninitialize();
}
