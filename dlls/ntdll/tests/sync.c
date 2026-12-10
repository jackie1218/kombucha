/*
 * Unit tests for NT synchronization objects
 *
 * Copyright 2020 Zebediah Figura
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

#include <stdarg.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winternl.h"
#include "setjmp.h"
#include "wine/test.h"

static NTSTATUS (WINAPI *pNtAlertMultipleThreadByThreadId)( HANDLE *, ULONG, void *, void * );
static NTSTATUS (WINAPI *pNtAlertThreadByThreadId)( HANDLE );
static NTSTATUS (WINAPI *pNtClose)( HANDLE );
static NTSTATUS (WINAPI *pNtCreateEvent) ( PHANDLE, ACCESS_MASK, const OBJECT_ATTRIBUTES *, EVENT_TYPE, BOOLEAN);
static NTSTATUS (WINAPI *pNtCreateKeyedEvent)( HANDLE *, ACCESS_MASK, const OBJECT_ATTRIBUTES *, ULONG );
static NTSTATUS (WINAPI *pNtCreateMutant)( HANDLE *, ACCESS_MASK, const OBJECT_ATTRIBUTES *, BOOLEAN );
static NTSTATUS (WINAPI *pNtCreateSemaphore)( HANDLE *, ACCESS_MASK, const OBJECT_ATTRIBUTES *, LONG, LONG );
static NTSTATUS (WINAPI *pNtDelayExecution)( BOOLEAN, const LARGE_INTEGER * );
static NTSTATUS (WINAPI *pNtOpenEvent)( HANDLE *, ACCESS_MASK, const OBJECT_ATTRIBUTES * );
static NTSTATUS (WINAPI *pNtOpenKeyedEvent)( HANDLE *, ACCESS_MASK, const OBJECT_ATTRIBUTES * );
static NTSTATUS (WINAPI *pNtPulseEvent)( HANDLE, LONG * );
static NTSTATUS (WINAPI *pNtQueryEvent)( HANDLE, EVENT_INFORMATION_CLASS, void *, ULONG, ULONG * );
static NTSTATUS (WINAPI *pNtQueryMutant)( HANDLE, MUTANT_INFORMATION_CLASS, void *, ULONG, ULONG * );
static NTSTATUS (WINAPI *pNtQuerySemaphore)( HANDLE, SEMAPHORE_INFORMATION_CLASS, void *, ULONG, ULONG * );
static NTSTATUS (WINAPI *pNtQuerySystemTime)( LARGE_INTEGER * );
static NTSTATUS (WINAPI *pNtReleaseKeyedEvent)( HANDLE, const void *, BOOLEAN, const LARGE_INTEGER * );
static NTSTATUS (WINAPI *pNtReleaseMutant)( HANDLE, LONG * );
static NTSTATUS (WINAPI *pNtReleaseSemaphore)( HANDLE, LONG, ULONG * );
static NTSTATUS (WINAPI *pNtResetEvent)( HANDLE, LONG * );
static NTSTATUS (WINAPI *pNtSetEvent)( HANDLE, LONG * );
static NTSTATUS (WINAPI *pNtSetEventBoostPriority)( HANDLE );
static NTSTATUS (WINAPI *pNtWaitForAlertByThreadId)( void *, const LARGE_INTEGER * );
static NTSTATUS (WINAPI *pNtWaitForKeyedEvent)( HANDLE, const void *, BOOLEAN, const LARGE_INTEGER * );
static BOOLEAN  (WINAPI *pRtlAcquireResourceExclusive)( RTL_RWLOCK *, BOOLEAN );
static BOOLEAN  (WINAPI *pRtlAcquireResourceShared)( RTL_RWLOCK *, BOOLEAN );
static void     (WINAPI *pRtlDeleteResource)( RTL_RWLOCK * );
static void     (WINAPI *pRtlInitializeResource)( RTL_RWLOCK * );
static void     (WINAPI *pRtlInitUnicodeString)( UNICODE_STRING *, const WCHAR * );
static void     (WINAPI *pRtlReleaseResource)( RTL_RWLOCK * );
static NTSTATUS (WINAPI *pRtlWaitOnAddress)( const void *, const void *, SIZE_T, const LARGE_INTEGER * );
static void     (WINAPI *pRtlWakeAddressAll)( const void * );
static void     (WINAPI *pRtlWakeAddressSingle)( const void * );

static NTSTATUS (WINAPI *pRtlInitBarrier)(RTL_BARRIER*,LONG,LONG);
static void     (WINAPI *pRtlDeleteBarrier)(RTL_BARRIER*);
static BOOLEAN  (WINAPI *pRtlBarrier)(RTL_BARRIER*,ULONG);

#define KEYEDEVENT_WAIT       0x0001
#define KEYEDEVENT_WAKE       0x0002
#define KEYEDEVENT_ALL_ACCESS (STANDARD_RIGHTS_REQUIRED | 0x0003)

static void test_event(void)
{
    HANDLE event;
    HANDLE event2;
    LONG prev_state = 0xdeadbeef;
    NTSTATUS status;
    UNICODE_STRING str;
    OBJECT_ATTRIBUTES attr;
    EVENT_BASIC_INFORMATION info;

    pRtlInitUnicodeString( &str, L"\\BaseNamedObjects\\testEvent" );
    InitializeObjectAttributes(&attr, &str, 0, 0, NULL);

    status = pNtCreateEvent(&event, GENERIC_ALL, &attr, 2, 0);
    ok( status == STATUS_INVALID_PARAMETER, "NtCreateEvent failed %08lx\n", status );

    status = pNtCreateEvent(&event, GENERIC_ALL, &attr, NotificationEvent, 0);
    ok( status == STATUS_SUCCESS, "NtCreateEvent failed %08lx\n", status );
    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryEvent(event, EventBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryEvent failed %08lx\n", status );
    ok( info.EventType == NotificationEvent && info.EventState == 0,
        "NtQueryEvent failed, expected 0 0, got %d %ld\n", info.EventType, info.EventState );
    pNtClose(event);

    status = pNtCreateEvent(&event, GENERIC_ALL, &attr, SynchronizationEvent, 0);
    ok( status == STATUS_SUCCESS, "NtCreateEvent failed %08lx\n", status );

    status = pNtPulseEvent(event, &prev_state);
    ok( status == STATUS_SUCCESS, "NtPulseEvent failed %08lx\n", status );
    ok( !prev_state, "prev_state = %lx\n", prev_state );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryEvent(event, EventBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryEvent failed %08lx\n", status );
    ok( info.EventType == SynchronizationEvent && info.EventState == 0,
        "NtQueryEvent failed, expected 1 0, got %d %ld\n", info.EventType, info.EventState );

    status = pNtOpenEvent(&event2, GENERIC_ALL, &attr);
    ok( status == STATUS_SUCCESS, "NtOpenEvent failed %08lx\n", status );

    pNtClose(event);
    event = event2;

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryEvent(event, EventBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryEvent failed %08lx\n", status );
    ok( info.EventType == SynchronizationEvent && info.EventState == 0,
        "NtQueryEvent failed, expected 1 0, got %d %ld\n", info.EventType, info.EventState );

    status = pNtSetEvent( event, &prev_state );
    ok( status == STATUS_SUCCESS, "NtSetEvent failed: %08lx\n", status );
    ok( !prev_state, "prev_state = %lx\n", prev_state );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryEvent(event, EventBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryEvent failed %08lx\n", status );
    ok( info.EventType == SynchronizationEvent && info.EventState == 1,
        "NtQueryEvent failed, expected 1 1, got %d %ld\n", info.EventType, info.EventState );

    status = pNtSetEvent( event, &prev_state );
    ok( status == STATUS_SUCCESS, "NtSetEvent failed: %08lx\n", status );
    ok( prev_state == 1, "prev_state = %lx\n", prev_state );

    status = pNtResetEvent( event, &prev_state );
    ok( status == STATUS_SUCCESS, "NtSetEvent failed: %08lx\n", status );
    ok( prev_state == 1, "prev_state = %lx\n", prev_state );

    status = pNtResetEvent( event, &prev_state );
    ok( status == STATUS_SUCCESS, "NtSetEvent failed: %08lx\n", status );
    ok( !prev_state, "prev_state = %lx\n", prev_state );

    status = pNtPulseEvent( event, &prev_state );
    ok( status == STATUS_SUCCESS, "NtPulseEvent failed %08lx\n", status );
    ok( !prev_state, "prev_state = %lx\n", prev_state );

    status = pNtSetEvent( event, &prev_state );
    ok( status == STATUS_SUCCESS, "NtSetEvent failed: %08lx\n", status );
    ok( !prev_state, "prev_state = %lx\n", prev_state );

    status = pNtPulseEvent( event, &prev_state );
    ok( status == STATUS_SUCCESS, "NtPulseEvent failed %08lx\n", status );
    ok( prev_state == 1, "prev_state = %lx\n", prev_state );

    pNtClose(event);

    status = pNtCreateEvent(&event, GENERIC_ALL, &attr, SynchronizationEvent, 0);
    ok( status == STATUS_SUCCESS, "NtCreateEvent failed %08lx\n", status );

    status = pNtSetEventBoostPriority( event );
    ok( status == STATUS_SUCCESS, "NtSetEventBoostPriority failed: %08lx\n", status );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryEvent(event, EventBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryEvent failed %08lx\n", status );
    ok( info.EventState == 1,
        "NtQueryEventBoostPriority failed, expected 1, got %ld\n", info.EventState );

    pNtClose(event);
}

static const WCHAR keyed_nameW[] = L"\\BaseNamedObjects\\WineTestEvent";

static DWORD WINAPI keyed_event_thread( void *arg )
{
    HANDLE handle;
    NTSTATUS status;
    LARGE_INTEGER timeout;
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING str;
    ULONG_PTR i;

    InitializeObjectAttributes( &attr, &str, 0, 0, NULL );
    RtlInitUnicodeString( &str, keyed_nameW );

    status = pNtOpenKeyedEvent( &handle, KEYEDEVENT_ALL_ACCESS, &attr );
    ok( !status, "NtOpenKeyedEvent failed %lx\n", status );

    for (i = 0; i < 20; i++)
    {
        if (i & 1)
            status = pNtWaitForKeyedEvent( handle, (void *)(i * 2), 0, NULL );
        else
            status = pNtReleaseKeyedEvent( handle, (void *)(i * 2), 0, NULL );
        ok( status == STATUS_SUCCESS, "%Ii: failed %lx\n", i, status );
        Sleep( 20 - i );
    }

    status = pNtReleaseKeyedEvent( handle, (void *)0x1234, 0, NULL );
    ok( status == STATUS_SUCCESS, "NtReleaseKeyedEvent %lx\n", status );

    timeout.QuadPart = -10000;
    status = pNtWaitForKeyedEvent( handle, (void *)0x5678, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)0x9abc, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtReleaseKeyedEvent %lx\n", status );

    NtClose( handle );
    return 0;
}

static void test_keyed_events(void)
{
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING str;
    HANDLE handle, event, thread;
    NTSTATUS status;
    LARGE_INTEGER timeout;
    ULONG_PTR i;

    if (!pNtCreateKeyedEvent)
    {
        win_skip( "Keyed events not supported\n" );
        return;
    }

    InitializeObjectAttributes( &attr, &str, 0, 0, NULL );
    RtlInitUnicodeString( &str, keyed_nameW );

    status = pNtCreateKeyedEvent( &handle, KEYEDEVENT_ALL_ACCESS | SYNCHRONIZE, &attr, 0 );
    ok( !status, "NtCreateKeyedEvent failed %lx\n", status );

    status = WaitForSingleObject( handle, 1000 );
    ok( status == 0, "WaitForSingleObject %lx\n", status );

    timeout.QuadPart = -100000;
    status = pNtWaitForKeyedEvent( handle, (void *)255, 0, &timeout );
    ok( status == STATUS_INVALID_PARAMETER_1, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)255, 0, &timeout );
    ok( status == STATUS_INVALID_PARAMETER_1, "NtReleaseKeyedEvent %lx\n", status );

    status = pNtWaitForKeyedEvent( handle, (void *)254, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)254, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtReleaseKeyedEvent %lx\n", status );

    status = pNtWaitForKeyedEvent( handle, NULL, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, NULL, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtReleaseKeyedEvent %lx\n", status );

    status = pNtWaitForKeyedEvent( NULL, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT || broken(status == STATUS_INVALID_HANDLE), /* XP/2003 */
        "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( NULL, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT || broken(status == STATUS_INVALID_HANDLE), /* XP/2003 */
        "NtReleaseKeyedEvent %lx\n", status );

    status = pNtWaitForKeyedEvent( (HANDLE)0xdeadbeef, (void *)9, 0, &timeout );
    ok( status == STATUS_INVALID_PARAMETER_1, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( (HANDLE)0xdeadbeef, (void *)9, 0, &timeout );
    ok( status == STATUS_INVALID_PARAMETER_1, "NtReleaseKeyedEvent %lx\n", status );

    status = pNtWaitForKeyedEvent( (HANDLE)0xdeadbeef, (void *)8, 0, &timeout );
    ok( status == STATUS_INVALID_HANDLE, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( (HANDLE)0xdeadbeef, (void *)8, 0, &timeout );
    ok( status == STATUS_INVALID_HANDLE, "NtReleaseKeyedEvent %lx\n", status );

    thread = CreateThread( NULL, 0, keyed_event_thread, 0, 0, NULL );
    for (i = 0; i < 20; i++)
    {
        if (i & 1)
            status = pNtReleaseKeyedEvent( handle, (void *)(i * 2), 0, NULL );
        else
            status = pNtWaitForKeyedEvent( handle, (void *)(i * 2), 0, NULL );
        ok( status == STATUS_SUCCESS, "%Ii: failed %lx\n", i, status );
        Sleep( i );
    }
    status = pNtWaitForKeyedEvent( handle, (void *)0x1234, 0, &timeout );
    ok( status == STATUS_SUCCESS, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtWaitForKeyedEvent( handle, (void *)0x5678, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)0x9abc, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtReleaseKeyedEvent %lx\n", status );

    ok( WaitForSingleObject( thread, 30000 ) == 0, "wait failed\n" );

    NtClose( handle );

    /* test access rights */

    status = pNtCreateKeyedEvent( &handle, KEYEDEVENT_WAIT, &attr, 0 );
    ok( !status, "NtCreateKeyedEvent failed %lx\n", status );
    status = pNtWaitForKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_ACCESS_DENIED, "NtReleaseKeyedEvent %lx\n", status );
    NtClose( handle );

    status = pNtCreateKeyedEvent( &handle, KEYEDEVENT_WAKE, &attr, 0 );
    ok( !status, "NtCreateKeyedEvent failed %lx\n", status );
    status = pNtWaitForKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_ACCESS_DENIED, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtReleaseKeyedEvent %lx\n", status );
    NtClose( handle );

    status = pNtCreateKeyedEvent( &handle, KEYEDEVENT_ALL_ACCESS, &attr, 0 );
    ok( !status, "NtCreateKeyedEvent failed %lx\n", status );
    status = WaitForSingleObject( handle, 1000 );
    ok( status == WAIT_FAILED && GetLastError() == ERROR_ACCESS_DENIED,
        "WaitForSingleObject %lx err %lu\n", status, GetLastError() );
    status = pNtWaitForKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtReleaseKeyedEvent %lx\n", status );
    NtClose( handle );

    /* GENERIC_READ gives wait access */
    status = pNtCreateKeyedEvent( &handle, GENERIC_READ, &attr, 0 );
    ok( !status, "NtCreateKeyedEvent failed %lx\n", status );
    status = pNtWaitForKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_ACCESS_DENIED, "NtReleaseKeyedEvent %lx\n", status );
    NtClose( handle );

    /* GENERIC_WRITE gives wake access */
    status = pNtCreateKeyedEvent( &handle, GENERIC_WRITE, &attr, 0 );
    ok( !status, "NtCreateKeyedEvent failed %lx\n", status );
    status = pNtWaitForKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_ACCESS_DENIED, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( handle, (void *)8, 0, &timeout );
    ok( status == STATUS_TIMEOUT, "NtReleaseKeyedEvent %lx\n", status );

    /* it's not an event */
    status = pNtPulseEvent( handle, NULL );
    ok( status == STATUS_OBJECT_TYPE_MISMATCH, "NtPulseEvent %lx\n", status );

    status = pNtCreateEvent( &event, GENERIC_ALL, &attr, NotificationEvent, FALSE );
    ok( status == STATUS_OBJECT_NAME_COLLISION || status == STATUS_OBJECT_TYPE_MISMATCH /* 7+ */,
        "CreateEvent %lx\n", status );

    NtClose( handle );

    status = pNtCreateEvent( &event, GENERIC_ALL, &attr, NotificationEvent, FALSE );
    ok( status == 0, "CreateEvent %lx\n", status );
    status = pNtWaitForKeyedEvent( event, (void *)8, 0, &timeout );
    ok( status == STATUS_OBJECT_TYPE_MISMATCH, "NtWaitForKeyedEvent %lx\n", status );
    status = pNtReleaseKeyedEvent( event, (void *)8, 0, &timeout );
    ok( status == STATUS_OBJECT_TYPE_MISMATCH, "NtReleaseKeyedEvent %lx\n", status );
    NtClose( event );
}

static DWORD WINAPI mutant_thread( void *arg )
{
    MUTANT_BASIC_INFORMATION info;
    NTSTATUS status;
    HANDLE mutant;
    DWORD ret;

    mutant = arg;
    ret = WaitForSingleObject( mutant, 1000 );
    ok( ret == WAIT_OBJECT_0, "WaitForSingleObject failed %08lx\n", ret );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryMutant(mutant, MutantBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryMutant failed %08lx\n", status );
    ok( info.CurrentCount == 0, "expected 0, got %ld\n", info.CurrentCount );
    ok( info.OwnedByCaller == TRUE, "expected TRUE, got %d\n", info.OwnedByCaller );
    ok( info.AbandonedState == FALSE, "expected FALSE, got %d\n", info.AbandonedState );
    /* abandon mutant */

    return 0;
}

static void test_mutant(void)
{
    MUTANT_BASIC_INFORMATION info;
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING str;
    NTSTATUS status;
    HANDLE mutant;
    HANDLE thread;
    DWORD ret;
    ULONG len;
    LONG prev;

    pRtlInitUnicodeString(&str, L"\\BaseNamedObjects\\test_mutant");
    InitializeObjectAttributes(&attr, &str, 0, 0, NULL);
    status = pNtCreateMutant(&mutant, GENERIC_ALL, &attr, TRUE);
    ok( status == STATUS_SUCCESS, "Failed to create Mutant(%08lx)\n", status );

    /* bogus */
    status = pNtQueryMutant(mutant, MutantBasicInformation, &info, 0, NULL);
    ok( status == STATUS_INFO_LENGTH_MISMATCH,
        "Failed to NtQueryMutant, expected STATUS_INFO_LENGTH_MISMATCH, got %08lx\n", status );
    status = pNtQueryMutant(mutant, 0x42, &info, sizeof(info), NULL);
    ok( status == STATUS_INVALID_INFO_CLASS || broken(status == STATUS_NOT_IMPLEMENTED), /* 32-bit on Vista/2k8 */
        "Failed to NtQueryMutant, expected STATUS_INVALID_INFO_CLASS, got %08lx\n", status );
    status = pNtQueryMutant((HANDLE)0xdeadbeef, MutantBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_INVALID_HANDLE,
        "Failed to NtQueryMutant, expected STATUS_INVALID_HANDLE, got %08lx\n", status );

    /* new */
    len = -1;
    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryMutant(mutant, MutantBasicInformation, &info, sizeof(info), &len);
    ok( status == STATUS_SUCCESS, "NtQueryMutant failed %08lx\n", status );
    ok( info.CurrentCount == 0, "expected 0, got %ld\n", info.CurrentCount );
    ok( info.OwnedByCaller == TRUE, "expected TRUE, got %d\n", info.OwnedByCaller );
    ok( info.AbandonedState == FALSE, "expected FALSE, got %d\n", info.AbandonedState );
    ok( len == sizeof(info), "got %lu\n", len );

    ret = WaitForSingleObject( mutant, 1000 );
    ok( ret == WAIT_OBJECT_0, "WaitForSingleObject failed %08lx\n", ret );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryMutant(mutant, MutantBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryMutant failed %08lx\n", status );
    ok( info.CurrentCount == -1, "expected -1, got %ld\n", info.CurrentCount );
    ok( info.OwnedByCaller == TRUE, "expected TRUE, got %d\n", info.OwnedByCaller );
    ok( info.AbandonedState == FALSE, "expected FALSE, got %d\n", info.AbandonedState );

    prev = 0xdeadbeef;
    status = pNtReleaseMutant(mutant, &prev);
    ok( status == STATUS_SUCCESS, "NtReleaseMutant failed %08lx\n", status );
    ok( prev == -1, "NtReleaseMutant failed, expected -1, got %ld\n", prev );

    prev = 0xdeadbeef;
    status = pNtReleaseMutant(mutant, &prev);
    ok( status == STATUS_SUCCESS, "NtReleaseMutant failed %08lx\n", status );
    ok( prev == 0, "NtReleaseMutant failed, expected 0, got %ld\n", prev );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryMutant(mutant, MutantBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryMutant failed %08lx\n", status );
    ok( info.CurrentCount == 1, "expected 1, got %ld\n", info.CurrentCount );
    ok( info.OwnedByCaller == FALSE, "expected FALSE, got %d\n", info.OwnedByCaller );
    ok( info.AbandonedState == FALSE, "expected FALSE, got %d\n", info.AbandonedState );

    /* abandoned */
    thread = CreateThread( NULL, 0, mutant_thread, mutant, 0, NULL );
    ret = WaitForSingleObject( thread, 1000 );
    ok( ret == WAIT_OBJECT_0, "WaitForSingleObject failed %08lx\n", ret );
    CloseHandle( thread );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryMutant(mutant, MutantBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryMutant failed %08lx\n", status );
    ok( info.CurrentCount == 1, "expected 0, got %ld\n", info.CurrentCount );
    ok( info.OwnedByCaller == FALSE, "expected FALSE, got %d\n", info.OwnedByCaller );
    ok( info.AbandonedState == TRUE, "expected TRUE, got %d\n", info.AbandonedState );

    ret = WaitForSingleObject( mutant, 1000 );
    ok( ret == WAIT_ABANDONED_0, "WaitForSingleObject failed %08lx\n", ret );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQueryMutant(mutant, MutantBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQueryMutant failed %08lx\n", status );
    ok( info.CurrentCount == 0, "expected 0, got %ld\n", info.CurrentCount );
    ok( info.OwnedByCaller == TRUE, "expected TRUE, got %d\n", info.OwnedByCaller );
    ok( info.AbandonedState == FALSE, "expected FALSE, got %d\n", info.AbandonedState );

    NtClose( mutant );
}

static void test_semaphore(void)
{
    SEMAPHORE_BASIC_INFORMATION info;
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING str;
    NTSTATUS status;
    HANDLE semaphore;
    ULONG prev;
    ULONG len;
    DWORD ret;

    pRtlInitUnicodeString(&str, L"\\BaseNamedObjects\\test_semaphore");
    InitializeObjectAttributes(&attr, &str, 0, 0, NULL);

    status = pNtCreateSemaphore(&semaphore, GENERIC_ALL, &attr, 2, 1);
    ok( status == STATUS_INVALID_PARAMETER, "Failed to create Semaphore(%08lx)\n", status );
    status = pNtCreateSemaphore(&semaphore, GENERIC_ALL, &attr, 1, 2);
    ok( status == STATUS_SUCCESS, "Failed to create Semaphore(%08lx)\n", status );

    /* bogus */
    status = pNtQuerySemaphore(semaphore, SemaphoreBasicInformation, &info, 0, NULL);
    ok( status == STATUS_INFO_LENGTH_MISMATCH,
        "Failed to NtQuerySemaphore, expected STATUS_INFO_LENGTH_MISMATCH, got %08lx\n", status );
    status = pNtQuerySemaphore(semaphore, 0x42, &info, sizeof(info), NULL);
    ok( status == STATUS_INVALID_INFO_CLASS,
        "Failed to NtQuerySemaphore, expected STATUS_INVALID_INFO_CLASS, got %08lx\n", status );
    status = pNtQuerySemaphore((HANDLE)0xdeadbeef, SemaphoreBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_INVALID_HANDLE,
        "Failed to NtQuerySemaphore, expected STATUS_INVALID_HANDLE, got %08lx\n", status );

    len = -1;
    memset(&info, 0xcc, sizeof(info));
    status = pNtQuerySemaphore(semaphore, SemaphoreBasicInformation, &info, sizeof(info), &len);
    ok( status == STATUS_SUCCESS, "NtQuerySemaphore failed %08lx\n", status );
    ok( info.CurrentCount == 1, "expected 1, got %ld\n", info.CurrentCount );
    ok( info.MaximumCount == 2, "expected 2, got %ld\n", info.MaximumCount );
    ok( len == sizeof(info), "got %lu\n", len );

    ret = WaitForSingleObject( semaphore, 1000 );
    ok( ret == WAIT_OBJECT_0, "WaitForSingleObject failed %08lx\n", ret );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQuerySemaphore(semaphore, SemaphoreBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQuerySemaphore failed %08lx\n", status );
    ok( info.CurrentCount == 0, "expected 0, got %ld\n", info.CurrentCount );
    ok( info.MaximumCount == 2, "expected 2, got %ld\n", info.MaximumCount );

    prev = 0xdeadbeef;
    status = pNtReleaseSemaphore(semaphore, -1, &prev);
    ok( status == STATUS_INVALID_PARAMETER, "NtReleaseSemaphore failed %08lx\n", status );
    ok( prev == 0xdeadbeef, "NtReleaseSemaphore failed, expected 0xdeadbeef, got %ld\n", prev );

    prev = 0xdeadbeef;
    status = pNtReleaseSemaphore(semaphore, 0, &prev);
    ok( status == STATUS_INVALID_PARAMETER, "NtReleaseSemaphore failed %08lx\n", status );
    ok( prev == 0xdeadbeef, "NtReleaseSemaphore failed, expected 0xdeadbeef, got %ld\n", prev );

    prev = 0xdeadbeef;
    status = pNtReleaseSemaphore(semaphore, 3, &prev);
    ok( status == STATUS_SEMAPHORE_LIMIT_EXCEEDED, "NtReleaseSemaphore failed %08lx\n", status );
    ok( prev == 0xdeadbeef, "NtReleaseSemaphore failed, expected 0xdeadbeef, got %ld\n", prev );

    prev = 0xdeadbeef;
    status = pNtReleaseSemaphore(semaphore, 1, &prev);
    ok( status == STATUS_SUCCESS, "NtReleaseSemaphore failed %08lx\n", status );
    ok( prev == 0, "NtReleaseSemaphore failed, expected 0, got %ld\n", prev );

    prev = 0xdeadbeef;
    status = pNtReleaseSemaphore(semaphore, 1, &prev);
    ok( status == STATUS_SUCCESS, "NtReleaseSemaphore failed %08lx\n", status );
    ok( prev == 1, "NtReleaseSemaphore failed, expected 1, got %ld\n", prev );

    prev = 0xdeadbeef;
    status = pNtReleaseSemaphore(semaphore, 1, &prev);
    ok( status == STATUS_SEMAPHORE_LIMIT_EXCEEDED, "NtReleaseSemaphore failed %08lx\n", status );
    ok( prev == 0xdeadbeef, "NtReleaseSemaphore failed, expected 0xdeadbeef, got %ld\n", prev );

    memset(&info, 0xcc, sizeof(info));
    status = pNtQuerySemaphore(semaphore, SemaphoreBasicInformation, &info, sizeof(info), NULL);
    ok( status == STATUS_SUCCESS, "NtQuerySemaphore failed %08lx\n", status );
    ok( info.CurrentCount == 2, "expected 2, got %ld\n", info.CurrentCount );
    ok( info.MaximumCount == 2, "expected 2, got %ld\n", info.MaximumCount );

    NtClose( semaphore );
}

static void test_wait_on_address(void)
{
    SIZE_T size;
    NTSTATUS status;
    LARGE_INTEGER start, end, timeout;
    DWORD elapsed;
    LONG64 address, compare;

    if (!pRtlWaitOnAddress)
    {
        win_skip("RtlWaitOnAddress not supported, skipping test\n");
        return;
    }

    if (0) /* crash on Windows */
    {
        pRtlWaitOnAddress(&address, NULL, 8, NULL);
        pRtlWaitOnAddress(NULL, &compare, 8, NULL);
        pRtlWaitOnAddress(NULL, NULL, 8, NULL);
    }

    /* don't crash */
    pRtlWakeAddressSingle(NULL);
    pRtlWakeAddressAll(NULL);

    /* invalid values */
    address = 0;
    compare = 0;
    status = pRtlWaitOnAddress(&address, &compare, 5, NULL);
    ok(status == STATUS_INVALID_PARAMETER, "got %lx\n", status);

    /* values match */
    address = 0;
    compare = 0;
    pNtQuerySystemTime(&start);
    timeout.QuadPart = start.QuadPart + 100 * 10000;
    status = pRtlWaitOnAddress(&address, &compare, 8, &timeout);
    pNtQuerySystemTime(&end);
    ok(status == STATUS_TIMEOUT, "got 0x%08lx\n", status);
    elapsed = (end.QuadPart - start.QuadPart) / 10000;
    ok(90 <= elapsed && elapsed <= 900, "timed out in %lu ms\n", elapsed);
    ok(address == 0, "got %s\n", wine_dbgstr_longlong(address));
    ok(compare == 0, "got %s\n", wine_dbgstr_longlong(compare));

    /* different address size */
    for (size = 1; size <= 4; size <<= 1)
    {
        compare = ~0;
        compare <<= size * 8;

        pNtQuerySystemTime(&start);
        timeout.QuadPart = -100 * 10000;
        status = pRtlWaitOnAddress(&address, &compare, size, &timeout);
        pNtQuerySystemTime(&end);
        ok(status == STATUS_TIMEOUT, "got 0x%08lx\n", status);
        elapsed = (end.QuadPart - start.QuadPart) / 10000;
        ok(90 <= elapsed && elapsed <= 900, "timed out in %lu ms\n", elapsed);

        status = pRtlWaitOnAddress(&address, &compare, size << 1, &timeout);
        ok(!status, "got 0x%08lx\n", status);
    }
    address = 0;
    compare = 1;
    status = pRtlWaitOnAddress(&address, &compare, 8, NULL);
    ok(!status, "got 0x%08lx\n", status);

    /* no waiters */
    address = 0;
    pRtlWakeAddressSingle(&address);
    ok(address == 0, "got %s\n", wine_dbgstr_longlong(address));
    pRtlWakeAddressAll(&address);
    ok(address == 0, "got %s\n", wine_dbgstr_longlong(address));
}

static HANDLE thread_ready, thread_done;

static DWORD WINAPI resource_shared_thread(void *arg)
{
    RTL_RWLOCK *resource = arg;
    BOOLEAN ret;

    ret = pRtlAcquireResourceShared(resource, TRUE);
    ok(ret == TRUE, "got %u\n", ret);

    SetEvent(thread_ready);
    ok(!WaitForSingleObject(thread_done, 1000), "wait failed\n");
    pRtlReleaseResource(resource);
    return 0;
}

static DWORD WINAPI resource_exclusive_thread(void *arg)
{
    RTL_RWLOCK *resource = arg;
    BOOLEAN ret;

    ret = pRtlAcquireResourceExclusive(resource, TRUE);
    ok(ret == TRUE, "got %u\n", ret);

    SetEvent(thread_ready);
    ok(!WaitForSingleObject(thread_done, 1000), "wait failed\n");
    pRtlReleaseResource(resource);
    return 0;
}

static void test_resource(void)
{
    HANDLE thread, thread2;
    RTL_RWLOCK resource;
    BOOLEAN ret;

    pRtlInitializeResource(&resource);
    thread_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread_done = CreateEventA(NULL, FALSE, FALSE, NULL);

    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == FALSE, "got %u\n", ret);
    pRtlReleaseResource(&resource);
    pRtlReleaseResource(&resource);

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);
    pRtlReleaseResource(&resource);
    pRtlReleaseResource(&resource);

    /* Do not acquire the resource ourselves, but spawn a shared thread holding it. */

    thread = CreateThread(NULL, 0, resource_shared_thread, &resource, 0, NULL);
    ok(!WaitForSingleObject(thread_ready, 1000), "wait failed\n");

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == FALSE, "got %u\n", ret);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);

    SetEvent(thread_done);
    ok(!WaitForSingleObject(thread, 1000), "wait failed\n");
    CloseHandle(thread);

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);

    /* Acquire the resource as exclusive, and then spawn a shared thread. */

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    thread = CreateThread(NULL, 0, resource_shared_thread, &resource, 0, NULL);
    ok(WaitForSingleObject(thread_ready, 100) == WAIT_TIMEOUT, "expected timeout\n");

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);

    pRtlReleaseResource(&resource);
    ok(!WaitForSingleObject(thread_ready, 1000), "wait failed\n");
    SetEvent(thread_done);
    ok(!WaitForSingleObject(thread, 1000), "wait failed\n");
    CloseHandle(thread);

    /* Acquire the resource as shared, and then spawn an exclusive thread. */

    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    thread = CreateThread(NULL, 0, resource_exclusive_thread, &resource, 0, NULL);
    ok(WaitForSingleObject(thread_ready, 100) == WAIT_TIMEOUT, "expected timeout\n");

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == FALSE, "got %u\n", ret);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);

    pRtlReleaseResource(&resource);
    ok(!WaitForSingleObject(thread_ready, 1000), "wait failed\n");
    SetEvent(thread_done);
    ok(!WaitForSingleObject(thread, 1000), "wait failed\n");
    CloseHandle(thread);

    /* Spawn a shared and then exclusive waiter. */
    thread = CreateThread(NULL, 0, resource_shared_thread, &resource, 0, NULL);
    ok(!WaitForSingleObject(thread_ready, 1000), "wait failed\n");
    thread2 = CreateThread(NULL, 0, resource_exclusive_thread, &resource, 0, NULL);
    ok(WaitForSingleObject(thread_ready, 100) == WAIT_TIMEOUT, "expected timeout\n");

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == FALSE, "got %u\n", ret);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);

    SetEvent(thread_done);
    ok(!WaitForSingleObject(thread, 1000), "wait failed\n");
    CloseHandle(thread);

    ok(!WaitForSingleObject(thread_ready, 1000), "wait failed\n");
    SetEvent(thread_done);
    ok(!WaitForSingleObject(thread2, 1000), "wait failed\n");
    CloseHandle(thread2);

    ret = pRtlAcquireResourceExclusive(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);
    ret = pRtlAcquireResourceShared(&resource, FALSE);
    ok(ret == TRUE, "got %u\n", ret);
    pRtlReleaseResource(&resource);

    CloseHandle(thread_ready);
    CloseHandle(thread_done);
    pRtlDeleteResource(&resource);
}

static DWORD WINAPI tid_alert_thread( void *arg )
{
    NTSTATUS ret;

    ret = pNtAlertThreadByThreadId( arg );
    ok(!ret, "got %#lx\n", ret);

    ret = pNtWaitForAlertByThreadId( (void *)0x123, NULL );
    ok(ret == STATUS_ALERTED, "got %#lx\n", ret);

    return 0;
}

static DWORD WINAPI tid_wait_alert_thread( void *arg )
{
    NTSTATUS ret;

    ret = pNtWaitForAlertByThreadId( (void *)0x123, NULL );
    ok(ret == STATUS_ALERTED, "got %#lx\n", ret);
    return 0;
}

static void test_tid_alert( char **argv )
{
    LARGE_INTEGER timeout = {{0}};
    char cmdline[MAX_PATH];
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi;
    HANDLE tids[2];
    HANDLE thread;
    NTSTATUS ret;
    DWORD tid;

    if (!pNtWaitForAlertByThreadId)
    {
        win_skip("NtWaitForAlertByThreadId is not available\n");
        return;
    }

    ret = pNtWaitForAlertByThreadId( (void *)0x123, &timeout );
    ok(ret == STATUS_TIMEOUT, "got %#lx\n", ret);

    ret = pNtAlertThreadByThreadId( 0 );
    ok(ret == STATUS_INVALID_CID, "got %#lx\n", ret);

    ret = pNtAlertThreadByThreadId( (HANDLE)0xdeadbeef );
    ok(ret == STATUS_INVALID_CID, "got %#lx\n", ret);

    ret = pNtAlertThreadByThreadId( (HANDLE)(DWORD_PTR)GetCurrentThreadId() );
    ok(!ret, "got %#lx\n", ret);

    ret = pNtAlertThreadByThreadId( (HANDLE)(DWORD_PTR)GetCurrentThreadId() );
    ok(!ret, "got %#lx\n", ret);

    ret = pNtWaitForAlertByThreadId( (void *)0x123, &timeout );
    ok(ret == STATUS_ALERTED, "got %#lx\n", ret);

    ret = pNtWaitForAlertByThreadId( (void *)0x123, &timeout );
    ok(ret == STATUS_TIMEOUT, "got %#lx\n", ret);

    ret = pNtWaitForAlertByThreadId( (void *)0x321, &timeout );
    ok(ret == STATUS_TIMEOUT, "got %#lx\n", ret);

    thread = CreateThread( NULL, 0, tid_alert_thread, (HANDLE)(DWORD_PTR)GetCurrentThreadId(), 0, &tid );
    timeout.QuadPart = -1000 * 10000;
    ret = pNtWaitForAlertByThreadId( (void *)0x123, &timeout );
    ok(ret == STATUS_ALERTED, "got %#lx\n", ret);

    ret = WaitForSingleObject( thread, 100 );
    ok(ret == WAIT_TIMEOUT, "got %ld\n", ret);
    ret = pNtAlertThreadByThreadId( (HANDLE)(DWORD_PTR)tid );
    ok(!ret, "got %#lx\n", ret);

    ret = WaitForSingleObject( thread, 1000 );
    ok(!ret, "got %ld\n", ret);

    ret = pNtAlertThreadByThreadId( (HANDLE)(DWORD_PTR)tid );
    ok(!ret, "got %#lx\n", ret);

    CloseHandle(thread);

    sprintf( cmdline, "%s %s subprocess", argv[0], argv[1] );
    ret = CreateProcessA( NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi );
    ok(ret, "failed to create process, error %lu\n", GetLastError());
    ret = pNtAlertThreadByThreadId( (HANDLE)(DWORD_PTR)pi.dwThreadId );
    ok(ret == STATUS_ACCESS_DENIED, "got %#lx\n", ret);
    ok(!WaitForSingleObject( pi.hProcess, 1000 ), "wait failed\n");
    CloseHandle( pi.hProcess );
    CloseHandle( pi.hThread );

    if (!pNtAlertMultipleThreadByThreadId)
    {
        win_skip( "NtAlertMultipleThreadByThreadId is not avaliable.\n" );
        return;
    }

    timeout.QuadPart = 0;
    ret = pNtAlertMultipleThreadByThreadId( NULL, 0, NULL, NULL );
    ok( !ret, "got %#lx.\n", ret );
    ret = pNtAlertMultipleThreadByThreadId( NULL, 1, NULL, NULL );
    ok( ret == STATUS_ACCESS_VIOLATION, "got %#lx.\n", ret );

    ret = pNtWaitForAlertByThreadId( (HANDLE)(ULONG_PTR)GetCurrentThreadId(), &timeout );
    ok(ret == STATUS_TIMEOUT, "got %#lx\n", ret);
    tids[0] = (HANDLE)(ULONG_PTR)GetCurrentThreadId();
    tids[1] = (HANDLE)0xdeadbeef;
    ret = pNtAlertMultipleThreadByThreadId( tids, 2, NULL, NULL );
    ok( ret == STATUS_INVALID_CID, "got %#lx.\n", ret );
    ret = pNtWaitForAlertByThreadId( (HANDLE)(ULONG_PTR)GetCurrentThreadId(), &timeout );
    ok(ret == STATUS_TIMEOUT, "got %#lx\n", ret);
    tids[1] = tids[0];
    ret = pNtAlertMultipleThreadByThreadId( tids, 2, NULL, NULL );
    ok( !ret, "got %#lx.\n", ret );
    ret = pNtWaitForAlertByThreadId( (HANDLE)(ULONG_PTR)GetCurrentThreadId(), &timeout );
    ok(ret == STATUS_ALERTED, "got %#lx\n", ret);
    ret = pNtWaitForAlertByThreadId( (HANDLE)(ULONG_PTR)GetCurrentThreadId(), &timeout );
    ok(ret == STATUS_TIMEOUT, "got %#lx\n", ret);

    thread = CreateThread( NULL, 0, tid_wait_alert_thread, (HANDLE)(DWORD_PTR)GetCurrentThreadId(), 0, &tid );
    tids[1] = (HANDLE)(ULONG_PTR)tid;
    ret = pNtAlertMultipleThreadByThreadId( tids, 2, NULL, NULL );
    ok( !ret, "got %#lx.\n", ret );
    ret = pNtWaitForAlertByThreadId( (HANDLE)(ULONG_PTR)GetCurrentThreadId(), &timeout );
    ok(ret == STATUS_ALERTED, "got %#lx\n", ret);
    WaitForSingleObject( thread, INFINITE );
    CloseHandle( thread );
}

struct test_completion_port_scheduling_param
{
    HANDLE ready, test_ready;
    HANDLE port;
    int index;
};

static DWORD WINAPI test_completion_port_scheduling_thread(void *param)
{
    struct test_completion_port_scheduling_param *p = param;
    FILE_IO_COMPLETION_INFORMATION info;
    OVERLAPPED_ENTRY overlapped_entry;
    OVERLAPPED *overlapped;
    IO_STATUS_BLOCK iosb;
    ULONG_PTR key, value;
    NTSTATUS status;
    DWORD ret, err;
    ULONG count;
    BOOL bret;

    /* both threads are woken when comleption added. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    ret = WaitForSingleObject( p->port, INFINITE );
    ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    SetEvent( p->test_ready );

    /* if a thread is waiting for completion which is added threads which wait on port handle are not woken. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    if (p->index)
    {
        bret = GetQueuedCompletionStatus( p->port, &count, &key, &overlapped, INFINITE );
        ok( bret, "got error %lu.\n", GetLastError() );
    }
    else
    {
        ret = WaitForSingleObject( p->port, 100 );
        ok( ret == WAIT_TIMEOUT || broken( !ret ) /* before Win10 1607 */, "got %#lx.\n", ret );
    }
    SetEvent( p->test_ready );

    /* Two threads in GetQueuedCompletionStatus, the second is supposed to start first. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    bret = GetQueuedCompletionStatus( p->port, &count, &key, &overlapped, INFINITE );
    ok( bret, "got error %lu.\n", GetLastError() );
    ok( key == 3 + p->index || broken( p->index && key == 5 ) /* before Win10 */, "got %Iu, expected %u.\n", key, 3 + p->index );
    SetEvent( p->test_ready );

    /* Port is being closed. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    ret = WaitForSingleObject( p->port, INFINITE );
    if (ret == WAIT_FAILED)
        skip( "Handle closed before wait started.\n" );
    else
        ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    SetEvent( p->test_ready );

    /* Port is being closed. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    SetEvent( p->test_ready );
    status = NtRemoveIoCompletion( p->port, &key, &value, &iosb, NULL );
    if (status == STATUS_INVALID_HANDLE)
        skip( "Handle closed before wait started.\n" );
    else
        ok( status == STATUS_ABANDONED_WAIT_0, "got %#lx.\n", status );

    /* Port is being closed. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    SetEvent( p->test_ready );
    count = 0xdeadbeef;
    status = NtRemoveIoCompletionEx( p->port, &info, 1, &count, NULL, FALSE );
    ok( count <= 1, "Got unexpected count %lu.\n", count );
    if (status == STATUS_INVALID_HANDLE)
        skip( "Handle closed before wait started.\n" );
    else
        ok( status == STATUS_ABANDONED_WAIT_0, "got %#lx.\n", status );

    /* Port is being closed. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    SetEvent( p->test_ready );
    bret = GetQueuedCompletionStatus( p->port, &count, &key, &overlapped, INFINITE );
    err = GetLastError();
    ok( !bret, "got %d.\n", bret );
    if (err == ERROR_INVALID_HANDLE)
        skip( "Handle closed before wait started.\n" );
    else
        ok( err == ERROR_ABANDONED_WAIT_0, "got error %#lx.\n", err );

    /* Port is being closed. */
    ret = WaitForSingleObject( p->ready, INFINITE );
    ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
    SetEvent( p->test_ready );
    bret = GetQueuedCompletionStatusEx( p->port, &overlapped_entry, 1, &count, INFINITE, TRUE );
    err = GetLastError();
    ok( !bret, "got %d.\n", bret );
    if (err == ERROR_INVALID_HANDLE)
        skip( "Handle closed before wait started.\n" );
    else
        ok( err == ERROR_ABANDONED_WAIT_0, "got error %#lx.\n", err );

    return 0;
}

static void test_completion_port_scheduling(void)
{
    struct test_completion_port_scheduling_param p[2];
    HANDLE threads[2], port;
    OVERLAPPED *overlapped;
    unsigned int i, j;
    DWORD ret, count;
    NTSTATUS status;
    ULONG_PTR key;
    BOOL bret;

    for (i = 0; i < 2; ++i)
    {
        p[i].index = 0;
        p[i].ready = CreateEventA(NULL, FALSE, FALSE, NULL);
        p[i].test_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
        threads[i] = CreateThread( NULL, 0, test_completion_port_scheduling_thread, &p[i], 0, NULL );
        ok( !!threads[i], "got error %lu.\n", GetLastError() );
    }

    status = NtCreateIoCompletion( &port, IO_COMPLETION_ALL_ACCESS, NULL, 0 );
    ok( !status, "got %#lx.\n", status );
    /* Waking multiple threads directly waiting on port */
    for (i = 0; i < 2; ++i)
    {
        p[i].index = i;
        p[i].port = port;
        SetEvent( p[i].ready );
    }
    PostQueuedCompletionStatus( port, 0, 1, NULL );
    for (i = 0; i < 2; ++i) WaitForSingleObject( p[i].test_ready, INFINITE );
    bret = GetQueuedCompletionStatus( port, &count, &key, &overlapped, INFINITE );
    ok( bret, "got error %lu.\n", GetLastError() );

    /* One thread is waiting on port, another in GetQueuedCompletionStatus(). */
    SetEvent( p[1].ready );
    Sleep( 40 );
    SetEvent( p[0].ready );
    Sleep( 10 );
    PostQueuedCompletionStatus( port, 0, 2, NULL );
    for (i = 0; i < 2; ++i) WaitForSingleObject( p[i].test_ready, INFINITE );

    /* Both threads are waiting in GetQueuedCompletionStatus, LIFO wake up order. */
    SetEvent( p[1].ready );
    Sleep( 40 );
    SetEvent( p[0].ready );
    Sleep( 20 );
    PostQueuedCompletionStatus( port, 0, 3, NULL );
    PostQueuedCompletionStatus( port, 0, 4, NULL );
    PostQueuedCompletionStatus( port, 0, 5, NULL );
    bret = GetQueuedCompletionStatus( p->port, &count, &key, &overlapped, INFINITE );
    ok( bret, "got error %lu.\n", GetLastError() );
    ok( key == 5 || broken( key == 4 ) /* before Win10 */, "got %Iu, expected 5.\n", key );

    /* Close port handle while threads are waiting on it directly. */
    for (i = 0; i < 2; ++i) SetEvent( p[i].ready );
    Sleep( 20 );
    NtClose( port );
    for (i = 0; i < 2; ++i) WaitForSingleObject( p[i].test_ready, INFINITE );

    /* Test signaling on port close. */
    for (i = 0; i < 4; ++i)
    {
        status = NtCreateIoCompletion( &port, IO_COMPLETION_ALL_ACCESS, NULL, 0 );
        ok( !status, "got %#lx.\n", status );
        for (j = 0; j < 2; ++j)
        {
            p[j].port = port;
            ret = SignalObjectAndWait( p[j].ready, p[j].test_ready,
                                       INFINITE, FALSE );
            ok( ret == WAIT_OBJECT_0, "got %#lx.\n", ret );
        }
        Sleep( 20 );
        status = NtClose( port );
        ok( !status, "got %#lx.\n", status );
    }

    WaitForMultipleObjects( 2, threads, TRUE, INFINITE );
    for (i = 0; i < 2; ++i)
    {
        CloseHandle( threads[i] );
        CloseHandle( p[i].ready );
        CloseHandle( p[i].test_ready );
    }
}

/* An overview of possible combinations and return values:
 * - Non-alertable, zero timeout: STATUS_SUCCESS or STATUS_NO_YIELD_PERFORMED
 * - Non-alertable, non-zero timeout: STATUS_SUCCESS
 * - Alertable, zero timeout: STATUS_SUCCESS, STATUS_NO_YIELD_PERFORMED, or STATUS_USER_APC
 * - Alertable, non-zero timeout: STATUS_SUCCESS or STATUS_USER_APC
 * - Sleep/SleepEx don't modify LastError, no matter what
 */

static VOID CALLBACK apc_proc( ULONG_PTR param )
{
    InterlockedIncrement( (LONG *)param );
}

static void test_delayexecution(void)
{
    static const struct
    {
        BOOLEAN alertable;
        LONGLONG timeout;
        BOOLEAN queue_apc;
        const char *desc;
    } tests[] =
    {
        { FALSE, 0,      FALSE, "non-alertable yield" },
        { FALSE, -10000, FALSE, "non-alertable sleep" },
        { TRUE,  0,      FALSE, "alertable yield" },
        { TRUE,  -10000, FALSE, "alertable sleep" },
        { TRUE,  0,      TRUE,  "alertable yield with APC" },
        { TRUE,  -10000, TRUE,  "alertable sleep with APC" },
    };
    unsigned int i;
    LARGE_INTEGER timeout;
    ULONG apc_count;
    NTSTATUS status;
    DWORD ret;

    for (i = 0; i < ARRAY_SIZE(tests); i++)
    {
        winetest_push_context("%s", tests[i].desc);
        timeout.QuadPart = tests[i].timeout;

        apc_count = 0;
        if (tests[i].queue_apc)
            QueueUserAPC( apc_proc, GetCurrentThread(), (ULONG_PTR)&apc_count );

        /* test NtDelayExecution */
        SetLastError( 0xdeadbeef );
        status = pNtDelayExecution( tests[i].alertable, &timeout );
        ok( GetLastError() == 0xdeadbeef, "got error %#lx.\n", GetLastError() );

        if (tests[i].alertable && tests[i].queue_apc)
        {
            ok( status == STATUS_USER_APC, "got status %#lx.\n", status );
            ok( apc_count, "got 0.\n" );
        }
        else
        {
            ok( status == STATUS_SUCCESS || (!tests[i].timeout && status == STATUS_NO_YIELD_PERFORMED),
                "got status %#lx.\n", status );
        }

        if (tests[i].queue_apc) /* don't leave leftover APCs */
            SleepEx( 0, TRUE );

        /* test SleepEx */
        apc_count = 0;
        if (tests[i].queue_apc)
            QueueUserAPC( apc_proc, GetCurrentThread(), (ULONG_PTR)&apc_count );

        SetLastError( 0xdeadbeef );
        ret = SleepEx( timeout.QuadPart ? (-timeout.QuadPart / 10000) : 0, tests[i].alertable );
        ok( GetLastError() == 0xdeadbeef, "got error %#lx.\n", GetLastError() );

        if (tests[i].alertable && tests[i].queue_apc)
        {
            ok( ret == WAIT_IO_COMPLETION, "got %lu.\n", ret );
            ok( apc_count, "got 0.\n" );
        }
        else
        {
            ok( !ret, "got %lu.\n", ret );
        }

        if (tests[i].queue_apc)
            SleepEx( 0, TRUE );

        /* test Sleep (non-alertable only) */
        if (!tests[i].alertable)
        {
            SetLastError( 0xdeadbeef );
            Sleep( timeout.QuadPart ? (-timeout.QuadPart / 10000) : 0 );
            ok( GetLastError() == 0xdeadbeef, "got error %#lx.\n", GetLastError() );
        }

        winetest_pop_context();
    }
}

static jmp_buf call_exception_jmpbuf;

static LONG WINAPI call_exception_handler( EXCEPTION_POINTERS *eptr )
{
    EXCEPTION_RECORD *rec = eptr->ExceptionRecord;

    longjmp(call_exception_jmpbuf, rec->ExceptionCode);
    return EXCEPTION_CONTINUE_SEARCH;
}

struct test_barrier_thread_param
{
    RTL_BARRIER *barrier;
    ULONG flags;
    LONG thread_count;
    BOOL wait_skipped;
    volatile LONG *count;
    volatile LONG *true_ret_count;
    unsigned int iter_count;
};

static DWORD WINAPI test_barrier_thread(void *param)
{
    struct test_barrier_thread_param *p = param;
    unsigned int i;

    InterlockedIncrement( p->count );
    for (i = 0; i < p->iter_count; ++i)
    {
        if (pRtlBarrier( p->barrier, p->flags ))
            InterlockedIncrement( p->true_ret_count );
    }
    if (!p->wait_skipped)
        ok( *p->count == p->thread_count * p->iter_count, "got %ld.\n", *p->count );
    return 0;
}

static DWORD WINAPI test_barrier_delete_thread(void *param)
{
    struct test_barrier_thread_param *p = param;

    pRtlDeleteBarrier( p->barrier );
    if (p->flags & 0x10000)
    {
        ok( *p->count == p->thread_count, "got %ld.\n", *p->count );
    }
    else
    {
        /* No wait was performed. */
        ok( *p->count <= p->thread_count, "got %ld.\n", *p->count );
    }

    return 0;
}

static void test_barrier(void)
{
    static const ULONG rtl_barrier_flags[] =
    {
        0,
        0x10000,
        ~0u,
        1,
    };
    struct test_barrier_thread_param p, p2;
    volatile LONG count, true_ret_count;
    HANDLE threads[8], delete_thread;
    void *vectored_handler;
    unsigned int i, test;
    RTL_BARRIER barrier;
    NTSTATUS status;
    int exc_code;
    BOOLEAN bval;
    DWORD ret;

    if (!pRtlInitBarrier)
    {
        win_skip("RtlInitBarrier is not available.\n");
        return;
    }


    vectored_handler = AddVectoredExceptionHandler(TRUE, call_exception_handler);
    status = 0;
    if (!(exc_code = setjmp(call_exception_jmpbuf)))
        status = pRtlInitBarrier( NULL, 1, -1 );
    if (exc_code == STATUS_ACCESS_VIOLATION)
    {
        /* Crashes before Win10 1607; the other behaviour details are also different. */
        win_skip( "Old synchronization barriers implementation, skipping tests.\n" );
        return;
    }
    ok( status == STATUS_INVALID_PARAMETER, "got %#lx.\n", status );
    RemoveVectoredExceptionHandler(vectored_handler);

    status = pRtlInitBarrier(  &barrier, -2, -1 );
    ok( !status, "got %#lx.\n", status );

    status = pRtlInitBarrier(  &barrier, INT_MAX, -1 );
    ok( !status, "got %#lx.\n", status );

    status = pRtlInitBarrier(  &barrier, 0, -1 );
    ok( !status, "got %#lx.\n", status );
    if (0)
    {
        /* Waits forever. */
        bval = pRtlBarrier( &barrier, 0 );
        ok( bval == 1, "got %#x.\n", bval );
    }
    status = pRtlInitBarrier(  &barrier, 1, -2 );
    ok( !status, "got %#lx.\n", status );

    status = pRtlInitBarrier(  &barrier, 1, INT_MAX );
    ok( !status, "got %#lx.\n", status );

    status = pRtlInitBarrier( &barrier, 1, -1 );
    ok( !status, "got %#lx.\n", status );

    bval = pRtlBarrier( &barrier, 0 );
    ok( bval == 1, "got %#x.\n", bval );

    bval = pRtlBarrier( NULL, 0 );
    ok( !bval, "got %#x.\n", bval );

    bval = pRtlBarrier( &barrier, 0 );
    ok( bval == 1, "got %#x.\n", bval );

    pRtlDeleteBarrier( NULL );

    pRtlDeleteBarrier( &barrier );

    bval = pRtlBarrier( &barrier, 0 );
    ok( bval == 1, "got %#x.\n", bval );

    /* Previously completed barrier. */
    p.barrier = &barrier;
    p.flags = 0;
    p.thread_count = ARRAY_SIZE(threads) + 1;
    p.count = &count;
    p.true_ret_count = &true_ret_count;
    p.iter_count = 100;
    p.wait_skipped = TRUE;

    status = pRtlInitBarrier( &barrier, p.thread_count, -1 );
    ok( !status, "got %#lx.\n", status );
    count = 0;
    true_ret_count = 0;
    for (i = 0; i < ARRAY_SIZE(threads); ++i)
        threads[i] = CreateThread( NULL, 0, test_barrier_thread, &p, 0, NULL );

    for (i = 0; i < p.iter_count; ++i)
    {
        InterlockedIncrement( p.count );
        if (pRtlBarrier( p.barrier, p.flags ))
            InterlockedIncrement( p.true_ret_count );
    }
    for (i = 0; i < ARRAY_SIZE(threads); ++i)
    {
        WaitForSingleObject( threads[i], INFINITE );
        CloseHandle( threads[i] );
    }
    ok( true_ret_count == p.iter_count, "got %ld.\n", true_ret_count );

    /* Normal case. */
    status = pRtlInitBarrier( &barrier, p.thread_count, -1 );
    ok( !status, "got %#lx.\n", status );
    /* RtlDeleteBarrier doesn't seem to do anything unless there are threads already waiting on the barrier with
     * flag 0x10000 (and then it will wait for those to finish). */
    pRtlDeleteBarrier( &barrier );
    p.flags = 0x10000;
    p.wait_skipped = FALSE;
    p.iter_count = 1;
    count = 0;
    true_ret_count = 0;
    for (i = 0; i < ARRAY_SIZE(threads); ++i)
        threads[i] = CreateThread( NULL, 0, test_barrier_thread, &p, 0, NULL );
    InterlockedIncrement( p.count );
    if (pRtlBarrier( p.barrier, p.flags ))
        InterlockedIncrement( p.true_ret_count );
    /* RtlDeleteBarrier (with 0x10000 flag passed to RtlBarrier) will wait for the waiters to be actually woken
     * before returning. Without calling RtlDeleteBarrier or setting 0x10000 flag here the test will randomly
     * fire an exception or hang (because RtlInitBarrier will break the not yet woken waiters wake up. */
    pRtlDeleteBarrier( &barrier );
    pRtlInitBarrier( &barrier, p.thread_count, -1 );
    /* p.count is incremented before barrier wait, check at once. */
    ok( *p.count == p.thread_count, "got %ld.\n", *p.count );
    for (i = 0; i < ARRAY_SIZE(threads); ++i)
    {
        WaitForSingleObject( threads[i], INFINITE );
        CloseHandle( threads[i] );
    }
    /* Only check after all the threads are finished and thus guaranteed to exit RtlBarrier() and increment true_ret_count. */
    ok( true_ret_count == 1, "got %ld.\n", true_ret_count );

    /* Test wait in RtlDeleteBarrier(). */
    for (test = 0; test < ARRAY_SIZE(rtl_barrier_flags); ++test)
    {
        winetest_push_context( "flags %#lx", rtl_barrier_flags[test] );
        p.thread_count = ARRAY_SIZE(threads);
        status = pRtlInitBarrier( &barrier, p.thread_count, -1 );
        ok( !status, "got %#lx.\n", status );
        true_ret_count = 0;
        p.wait_skipped = FALSE;
        count = 0;
        true_ret_count = 0;
        p.flags = rtl_barrier_flags[test];
        threads[0] = CreateThread( NULL, 0, test_barrier_thread, &p, 0, NULL );
        /* Now try to make sure the thread has entered barrier wait before spawning test_barrier_delete_thread. */
        while (!ReadAcquire( p.count ))
            Sleep(1);
        Sleep(16);

        delete_thread = CreateThread( NULL, 0, test_barrier_delete_thread, &p, 0, NULL );
        ret = WaitForSingleObject( delete_thread, 100 );
        if (p.flags & 0x10000)
            ok( ret == WAIT_TIMEOUT, "got %#lx.\n", ret );
        else
            ok( !ret, "got %#lx.\n", ret );

        /* If barrier waiters joined with flag 0x10000 after RtlDeleteBarrier started the wait, all the barrier
         * waiting threads and RtlDeleteBarrier will hang forever on Windows for some reason. So create the rest of
         * the waiters without the flag. */
        p2 = p;
        p2.flags = 0;
        for (i = 1; i < ARRAY_SIZE(threads); ++i)
            threads[i] = CreateThread( NULL, 0, test_barrier_thread, &p2, 0, NULL );

        WaitForSingleObject( delete_thread, INFINITE );
        CloseHandle( delete_thread );
        for (i = 0; i < ARRAY_SIZE(threads); ++i)
        {
            WaitForSingleObject( threads[i], INFINITE );
            CloseHandle( threads[i] );
        }
        ok( *p.count == p.thread_count, "got %ld.\n", *p.count );
        ok( true_ret_count == 1, "got %ld.\n", true_ret_count );
        winetest_pop_context();
    }
}

static void test_k3_sync_timer2_wcp_conformance(void)
{
    HMODULE module = GetModuleHandleA("ntdll.dll");
    NTSTATUS (WINAPI *pNtCreateTimer2)(PHANDLE, PVOID, const OBJECT_ATTRIBUTES *, ULONG, ACCESS_MASK);
    NTSTATUS (WINAPI *pNtSetTimer2)(HANDLE, const LARGE_INTEGER *, const LARGE_INTEGER *, PT2_SET_PARAMETERS);
    NTSTATUS (WINAPI *pNtCancelTimer2)(HANDLE, PT2_CANCEL_PARAMETERS);
    NTSTATUS (WINAPI *pNtSetTimerEx)(HANDLE, TIMER_SET_INFORMATION_CLASS, PVOID, ULONG);
    NTSTATUS (WINAPI *pNtCreateWaitCompletionPacket)(PHANDLE, ACCESS_MASK, const OBJECT_ATTRIBUTES *);
    NTSTATUS (WINAPI *pNtAssociateWaitCompletionPacket)(HANDLE, HANDLE, HANDLE, PVOID, PVOID, NTSTATUS, ULONG_PTR, PBOOLEAN);
    NTSTATUS (WINAPI *pNtCancelWaitCompletionPacket)(HANDLE, BOOLEAN);
    NTSTATUS (WINAPI *pNtQueryTimerResolution)(PULONG, PULONG, PULONG);
    NTSTATUS (WINAPI *pNtSetTimerResolution)(ULONG, BOOLEAN, PULONG);
    HANDLE ev, ev_dup, dir, mut, mut0, timer, timer2, iocp, wcp, handles[2];
    LARGE_INTEGER due, period, zero_timeout;
    FILE_IO_COMPLETION_INFORMATION comp_info;
    TIMER_SET_COALESCABLE_TIMER_INFO coal_info;
    TIMER_BASIC_INFORMATION tbasic;
    T2_SET_PARAMETERS t2_set;
    T2_CANCEL_PARAMETERS t2_cancel;
    OBJECT_ATTRIBUTES attr;
    BOOLEAN already_signaled, prev_state;
    ULONG removed, max_res, min_res, cur_res;
    char unaligned_buf[32];
    NTSTATUS status;

    pNtCreateTimer2 = (void *)GetProcAddress(module, "NtCreateTimer2");
    pNtSetTimer2 = (void *)GetProcAddress(module, "NtSetTimer2");
    pNtCancelTimer2 = (void *)GetProcAddress(module, "NtCancelTimer2");
    pNtSetTimerEx = (void *)GetProcAddress(module, "NtSetTimerEx");
    pNtCreateWaitCompletionPacket = (void *)GetProcAddress(module, "NtCreateWaitCompletionPacket");
    pNtAssociateWaitCompletionPacket = (void *)GetProcAddress(module, "NtAssociateWaitCompletionPacket");
    pNtCancelWaitCompletionPacket = (void *)GetProcAddress(module, "NtCancelWaitCompletionPacket");
    pNtQueryTimerResolution = (void *)GetProcAddress(module, "NtQueryTimerResolution");
    pNtSetTimerResolution = (void *)GetProcAddress(module, "NtSetTimerResolution");

    zero_timeout.QuadPart = 0;
    InitializeObjectAttributes(&attr, NULL, 0, NULL, NULL);

    /* NtWaitForMultipleObjects contracts */
    status = pNtCreateEvent(&ev, EVENT_ALL_ACCESS, &attr, NotificationEvent, TRUE);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = NtDuplicateObject(GetCurrentProcess(), ev, GetCurrentProcess(), &ev_dup, 0, 0, DUPLICATE_SAME_ACCESS);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = NtCreateDirectoryObject(&dir, STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | 0xf, &attr);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);

    handles[0] = ev;
    handles[1] = ev_dup;
    status = NtWaitForMultipleObjects(2, handles, (WAIT_TYPE)2, FALSE, &zero_timeout);
    ok(status == STATUS_INVALID_PARAMETER_3, "WaitType=2 got %#lx\n", status);

    /* WaitAll with duplicate object (same handle and duplicated handle) -> STATUS_INVALID_PARAMETER_MIX */
    handles[0] = ev;
    handles[1] = ev;
    status = NtWaitForMultipleObjects(2, handles, WaitAll, FALSE, &zero_timeout);
    ok(status == STATUS_INVALID_PARAMETER_MIX, "WaitAll same handle got %#lx\n", status);

    handles[0] = ev;
    handles[1] = ev_dup;
    status = NtWaitForMultipleObjects(2, handles, WaitAll, FALSE, &zero_timeout);
    ok(status == STATUS_INVALID_PARAMETER_MIX, "WaitAll dup handle got %#lx\n", status);

    /* Non-waitable object -> STATUS_INVALID_HANDLE */
    handles[0] = dir;
    status = NtWaitForMultipleObjects(1, handles, WaitAny, FALSE, &zero_timeout);
    ok(status == STATUS_INVALID_HANDLE, "WaitForMultiple non-waitable got %#lx\n", status);

    if (sizeof(void *) == 8)
    {
        handles[0] = (HANDLE)(ULONG_PTR)0xffffffffu;
        status = NtWaitForMultipleObjects(1, handles, WaitAny, FALSE, &zero_timeout);
        ok(status == STATUS_INVALID_HANDLE, "WaitForMultiple 32-bit -1 on x64 got %#lx\n", status);
    }

    /* NtSignalAndWaitForSingleObject: Mutant signal requires 0 access (no SYNCHRONIZE) */
    status = pNtCreateMutant(&mut, MUTANT_ALL_ACCESS, &attr, TRUE);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = NtDuplicateObject(GetCurrentProcess(), mut, GetCurrentProcess(), &mut0, 0, 0, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);

    status = NtSignalAndWaitForSingleObject(mut0, ev, FALSE, &zero_timeout);
    ok(status == STATUS_WAIT_0, "SignalAndWait(0-access mutant, signaled ev) got %#lx\n", status);

    /* Re-acquire mutant and check non-waitable wait object -> STATUS_OBJECT_TYPE_MISMATCH */
    status = NtWaitForSingleObject(mut, FALSE, &zero_timeout);
    ok(status == STATUS_WAIT_0, "got %#lx\n", status);
    status = NtSignalAndWaitForSingleObject(mut, dir, FALSE, &zero_timeout);
    ok(status == STATUS_OBJECT_TYPE_MISMATCH, "SignalAndWait non-waitable target got %#lx\n", status);
    pNtReleaseMutant(mut, NULL);
    pNtClose(mut0);

    /* NtRemoveIoCompletionEx Count bounds & *NumEntriesRemoved preservation on x64 */
    status = NtCreateIoCompletion(&iocp, IO_COMPLETION_ALL_ACCESS, &attr, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);

    removed = 0xdeadbeef;
    status = NtRemoveIoCompletionEx(iocp, &comp_info, 0, &removed, &zero_timeout, FALSE);
    ok(status == STATUS_INVALID_PARAMETER, "RemoveIoCompletionEx count=0 got %#lx\n", status);

    if (sizeof(void *) == 8)
    {
        removed = 0xdeadbeef;
        status = NtRemoveIoCompletionEx(iocp, &comp_info, 0x08000000, &removed, &zero_timeout, FALSE);
        ok(status == STATUS_INVALID_PARAMETER, "RemoveIoCompletionEx huge count got %#lx\n", status);

        removed = 0xdeadbeef;
        status = NtRemoveIoCompletionEx((HANDLE)0xdeadbeef, &comp_info, 1, &removed, &zero_timeout, FALSE);
        ok(status == STATUS_INVALID_HANDLE, "got %#lx\n", status);
        ok(removed == 0xdeadbeef, "expected sentinel preserved on error, got %#lx\n", removed);
    }

    /* NtDelayExecution contracts */
    status = pNtDelayExecution(FALSE, NULL);
    ok(status == STATUS_ACCESS_VIOLATION, "DelayExecution(NULL) got %#lx\n", status);

    memset(unaligned_buf, 0, sizeof(unaligned_buf));
    status = pNtDelayExecution(FALSE, (const LARGE_INTEGER *)(unaligned_buf + 1));
    ok(status == STATUS_DATATYPE_MISALIGNMENT, "DelayExecution(misaligned) got %#lx\n", status);

    status = pNtDelayExecution(FALSE, &zero_timeout);
    ok(status == STATUS_SUCCESS, "DelayExecution(0) got %#lx\n", status);

    /* NtQueryTimerResolution / NtSetTimerResolution probes & NOT_SET */
    if (pNtQueryTimerResolution && pNtSetTimerResolution)
    {
        status = pNtQueryTimerResolution(NULL, &min_res, &cur_res);
        ok(status == STATUS_ACCESS_VIOLATION, "QueryTimerRes(NULL) got %#lx\n", status);
        status = pNtQueryTimerResolution(&max_res, &min_res, &cur_res);
        ok(status == STATUS_SUCCESS && min_res <= cur_res && cur_res <= max_res,
           "QueryTimerRes got %#lx (%lu/%lu/%lu)\n", status, min_res, cur_res, max_res);

        status = pNtSetTimerResolution(min_res, TRUE, NULL);
        ok(status == STATUS_ACCESS_VIOLATION, "SetTimerRes(NULL) got %#lx\n", status);
        status = pNtSetTimerResolution(min_res, FALSE, &cur_res);
        ok(status == STATUS_TIMER_RESOLUTION_NOT_SET, "SetTimerRes(FALSE) unset got %#lx\n", status);
        status = pNtSetTimerResolution(min_res, TRUE, &cur_res);
        ok(status == STATUS_SUCCESS, "SetTimerRes(TRUE) got %#lx\n", status);
        status = pNtSetTimerResolution(min_res, FALSE, &cur_res);
        ok(status == STATUS_SUCCESS, "SetTimerRes(FALSE) clear got %#lx\n", status);
        status = pNtSetTimerResolution(min_res, FALSE, &cur_res);
        ok(status == STATUS_TIMER_RESOLUTION_NOT_SET, "SetTimerRes(FALSE) twice got %#lx\n", status);
    }

    /* Legacy timer & NtSetTimerEx contracts */
    status = NtCreateTimer(&timer, TIMER_ALL_ACCESS, &attr, SynchronizationTimer);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);

    due.QuadPart = -10000; /* 1 ms */
    status = NtSetTimer(timer, &due, NULL, NULL, FALSE, -1, NULL);
    ok(status == STATUS_INVALID_PARAMETER_6, "NtSetTimer negative period got %#lx\n", status);

    status = NtQueryTimer(timer, TimerBasicInformation, &tbasic, 20, NULL);
    ok(status == STATUS_INFO_LENGTH_MISMATCH, "NtQueryTimer len=20 got %#lx\n", status);

    /* Fire timer, verify signaled, then re-set far future and verify cleared */
    due.QuadPart = -10000; /* 1 ms */
    status = NtSetTimer(timer, &due, NULL, NULL, FALSE, 0, NULL);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    Sleep(30);
    status = NtQueryTimer(timer, TimerBasicInformation, &tbasic, sizeof(tbasic), NULL);
    ok(status == STATUS_SUCCESS && tbasic.TimerState == TRUE, "expected signaled timer, got %#lx state=%u\n", status, tbasic.TimerState);

    due.QuadPart = -600000000LL; /* 60s */
    prev_state = FALSE;
    status = NtSetTimer(timer, &due, NULL, NULL, FALSE, 0, &prev_state);
    ok(status == STATUS_SUCCESS && prev_state == TRUE, "re-set signaled timer got %#lx prev=%u\n", status, prev_state);
    status = NtQueryTimer(timer, TimerBasicInformation, &tbasic, sizeof(tbasic), NULL);
    ok(status == STATUS_SUCCESS && tbasic.TimerState == FALSE, "expected cleared timer after re-set, got %#lx state=%u\n", status, tbasic.TimerState);

    if (pNtSetTimerEx)
    {
        memset(&coal_info, 0, sizeof(coal_info));
        coal_info.DueTime.QuadPart = -10000;
        status = pNtSetTimerEx(timer, (TIMER_SET_INFORMATION_CLASS)99, &coal_info, sizeof(coal_info));
        ok(status == STATUS_INVALID_INFO_CLASS, "SetTimerEx bad class got %#lx\n", status);

        status = pNtSetTimerEx(timer, TimerSetCoalescableTimer, &coal_info, sizeof(coal_info) - 4);
        ok(status == STATUS_INFO_LENGTH_MISMATCH, "SetTimerEx bad len got %#lx\n", status);

        status = pNtSetTimerEx(timer, TimerSetCoalescableTimer, &coal_info, sizeof(coal_info));
        ok(status == STATUS_SUCCESS, "SetTimerEx on legacy timer got %#lx\n", status);
        status = NtWaitForSingleObject(timer, FALSE, NULL);
        ok(status == STATUS_WAIT_0, "SetTimerEx wait got %#lx\n", status);
    }

    /* Timer2 syscalls (NtCreateTimer2 / NtSetTimer2 / NtCancelTimer2) */
    if (pNtCreateTimer2 && pNtSetTimer2 && pNtCancelTimer2)
    {
        static const ULONG bad_attrs[] = { 0x1, 0xa, 0xe, 0x10 };
        unsigned int i;

        for (i = 0; i < ARRAY_SIZE(bad_attrs); i++)
        {
            status = pNtCreateTimer2(&timer2, NULL, &attr, bad_attrs[i], TIMER_ALL_ACCESS);
            ok(status == STATUS_INVALID_PARAMETER_4, "NtCreateTimer2(attr=%#lx) got %#lx\n", bad_attrs[i], status);
        }

        status = pNtCreateTimer2(&timer2, (void *)0x1234, &attr, 0, TIMER_ALL_ACCESS);
        ok(status == STATUS_INVALID_PARAMETER_2, "NtCreateTimer2(res1!=NULL) got %#lx\n", status);

        /* Legacy timer rejected by NtSetTimer2 / NtCancelTimer2 */
        memset(&t2_set, 0, sizeof(t2_set));
        due.QuadPart = -10000;
        status = pNtSetTimer2(timer, &due, NULL, &t2_set);
        ok(status == STATUS_OBJECT_TYPE_MISMATCH, "NtSetTimer2 on legacy timer got %#lx\n", status);

        /* Create valid IRTimer */
        status = pNtCreateTimer2(&timer2, NULL, &attr, 0, TIMER_ALL_ACCESS);
        ok(status == STATUS_SUCCESS, "NtCreateTimer2 got %#lx\n", status);

        status = pNtSetTimer2(timer2, NULL, NULL, &t2_set);
        ok(status == STATUS_INVALID_PARAMETER_2, "NtSetTimer2(DueTime=NULL) got %#lx\n", status);

        t2_set.Version = 1;
        status = pNtSetTimer2(timer2, &due, NULL, &t2_set);
        ok(status == STATUS_INVALID_PARAMETER_4, "NtSetTimer2(Version=1) got %#lx\n", status);

        t2_set.Version = 0;
        t2_set.NoWakeTolerance = -2;
        status = pNtSetTimer2(timer2, &due, NULL, &t2_set);
        ok(status == STATUS_INVALID_PARAMETER_4, "NtSetTimer2(NoWake=-2) got %#lx\n", status);

        /* Valid set and wait */
        t2_set.NoWakeTolerance = 0;
        due.QuadPart = -50000; /* 5 ms */
        status = pNtSetTimer2(timer2, &due, NULL, &t2_set);
        ok(status == STATUS_SUCCESS, "NtSetTimer2 valid got %#lx\n", status);
        status = NtWaitForSingleObject(timer2, FALSE, NULL);
        ok(status == STATUS_WAIT_0, "Wait on IRTimer got %#lx\n", status);

        /* Cancel validation and valid cancel */
        due.QuadPart = -600000000LL;
        period.QuadPart = 0;
        status = pNtSetTimer2(timer2, &due, &period, &t2_set);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);

        memset(&t2_cancel, 0, sizeof(t2_cancel));
        t2_cancel.Version = 1;
        status = pNtCancelTimer2(timer2, &t2_cancel);
        ok(status == STATUS_INVALID_PARAMETER_2, "NtCancelTimer2(Version=1) got %#lx\n", status);

        t2_cancel.Version = 0;
        status = pNtCancelTimer2(timer2, &t2_cancel);
        ok(status == STATUS_SUCCESS, "NtCancelTimer2 valid got %#lx\n", status);

        /* NtSetTimerEx works on IRTimer too */
        if (pNtSetTimerEx)
        {
            memset(&coal_info, 0, sizeof(coal_info));
            coal_info.DueTime.QuadPart = -10000;
            status = pNtSetTimerEx(timer2, TimerSetCoalescableTimer, &coal_info, sizeof(coal_info));
            ok(status == STATUS_SUCCESS, "NtSetTimerEx on IRTimer got %#lx\n", status);
            status = NtWaitForSingleObject(timer2, FALSE, NULL);
            ok(status == STATUS_WAIT_0, "got %#lx\n", status);
        }
        pNtClose(timer2);
    }

    /* WaitCompletionPacket full lifecycle */
    if (pNtCreateWaitCompletionPacket && pNtAssociateWaitCompletionPacket && pNtCancelWaitCompletionPacket)
    {
        pNtResetEvent(ev, NULL);

        status = pNtCreateWaitCompletionPacket(&wcp, IO_COMPLETION_ALL_ACCESS, &attr);
        ok(status == STATUS_SUCCESS, "NtCreateWaitCompletionPacket got %#lx\n", status);

        /* Cancel while Unassociated -> STATUS_CANCELLED */
        status = pNtCancelWaitCompletionPacket(wcp, FALSE);
        ok(status == STATUS_CANCELLED, "Cancel unassociated WCP got %#lx\n", status);

        /* Reject Mutant & IoCompletion as target object */
        status = pNtAssociateWaitCompletionPacket(wcp, iocp, mut, (void *)0x11, (void *)0x22, STATUS_SUCCESS, 0x33, &already_signaled);
        ok(status == STATUS_INVALID_PARAMETER_3, "Associate WCP on Mutant got %#lx\n", status);
        status = pNtAssociateWaitCompletionPacket(wcp, iocp, iocp, (void *)0x11, (void *)0x22, STATUS_SUCCESS, 0x33, &already_signaled);
        ok(status == STATUS_INVALID_PARAMETER_3, "Associate WCP on IOCP got %#lx\n", status);

        /* Associate with non-signaled Event */
        already_signaled = TRUE;
        status = pNtAssociateWaitCompletionPacket(wcp, iocp, ev, (void *)0x1111, (void *)0x2222, STATUS_WAIT_0, 0x3333, &already_signaled);
        ok(status == STATUS_SUCCESS && already_signaled == FALSE, "Associate non-signaled got %#lx sig=%u\n", status, already_signaled);

        /* Double-associate while Associated -> STATUS_INVALID_PARAMETER_1 */
        status = pNtAssociateWaitCompletionPacket(wcp, iocp, ev, (void *)0x1111, (void *)0x2222, STATUS_WAIT_0, 0x3333, &already_signaled);
        ok(status == STATUS_INVALID_PARAMETER_1, "Double-associate WCP got %#lx\n", status);

        /* Signal Event -> packet transitions to Queued on IOCP */
        pNtSetEvent(ev, NULL);

        /* Cancel with RemoveSignaledPacket == FALSE -> STATUS_PENDING (stays queued!) */
        status = pNtCancelWaitCompletionPacket(wcp, FALSE);
        ok(status == STATUS_PENDING, "Cancel queued WCP(FALSE) got %#lx\n", status);

        /* Cancel with RemoveSignaledPacket == TRUE -> STATUS_SUCCESS (removed from IOCP & unassociated) */
        status = pNtCancelWaitCompletionPacket(wcp, TRUE);
        ok(status == STATUS_SUCCESS, "Cancel queued WCP(TRUE) got %#lx\n", status);

        /* Re-associate with already-signaled Event -> *AlreadySignaled == TRUE */
        already_signaled = FALSE;
        status = pNtAssociateWaitCompletionPacket(wcp, iocp, ev, (void *)0x4444, (void *)0x5555, STATUS_ABANDONED_WAIT_0, 0x6666, &already_signaled);
        ok(status == STATUS_SUCCESS && already_signaled == TRUE, "Associate signaled got %#lx sig=%u\n", status, already_signaled);

        /* Dequeue via NtRemoveIoCompletionEx */
        memset(&comp_info, 0, sizeof(comp_info));
        removed = 0;
        status = NtRemoveIoCompletionEx(iocp, &comp_info, 1, &removed, &zero_timeout, FALSE);
        ok(status == STATUS_SUCCESS && removed == 1, "Dequeue WCP got %#lx removed=%lu\n", status, removed);
        ok(comp_info.CompletionKey == 0x4444, "got Key %Ix\n", comp_info.CompletionKey);
        ok(comp_info.CompletionValue == 0x5555, "got Value %Ix\n", comp_info.CompletionValue);
        ok(comp_info.IoStatusBlock.Status == STATUS_ABANDONED_WAIT_0, "got Status %#lx\n", comp_info.IoStatusBlock.Status);
        ok(comp_info.IoStatusBlock.Information == 0x6666, "got Info %Ix\n", comp_info.IoStatusBlock.Information);

        /* After dequeue, packet is Unassociated again and can be re-associated */
        pNtResetEvent(ev, NULL);
        status = pNtAssociateWaitCompletionPacket(wcp, iocp, ev, (void *)0x7777, (void *)0x8888, STATUS_SUCCESS, 0, &already_signaled);
        ok(status == STATUS_SUCCESS && already_signaled == FALSE, "Re-associate after dequeue got %#lx\n", status);
        status = pNtCancelWaitCompletionPacket(wcp, TRUE);
        ok(status == STATUS_SUCCESS, "Final cancel got %#lx\n", status);

        pNtClose(wcp);
    }

    pNtClose(timer);
    pNtClose(iocp);
    pNtClose(mut);
    pNtClose(dir);
    pNtClose(ev_dup);
    pNtClose(ev);
}

START_TEST(sync)
{
    HMODULE module = GetModuleHandleA("ntdll.dll");
    char **argv;
    int argc;

    argc = winetest_get_mainargs( &argv );

    if (argc > 2) return;

    pNtAlertMultipleThreadByThreadId = (void *)GetProcAddress(module, "NtAlertMultipleThreadByThreadId");
    pNtAlertThreadByThreadId        = (void *)GetProcAddress(module, "NtAlertThreadByThreadId");
    pNtClose                        = (void *)GetProcAddress(module, "NtClose");
    pNtCreateEvent                  = (void *)GetProcAddress(module, "NtCreateEvent");
    pNtCreateKeyedEvent             = (void *)GetProcAddress(module, "NtCreateKeyedEvent");
    pNtCreateMutant                 = (void *)GetProcAddress(module, "NtCreateMutant");
    pNtCreateSemaphore              = (void *)GetProcAddress(module, "NtCreateSemaphore");
    pNtDelayExecution               = (void *)GetProcAddress(module, "NtDelayExecution");
    pNtOpenEvent                    = (void *)GetProcAddress(module, "NtOpenEvent");
    pNtOpenKeyedEvent               = (void *)GetProcAddress(module, "NtOpenKeyedEvent");
    pNtPulseEvent                   = (void *)GetProcAddress(module, "NtPulseEvent");
    pNtQueryEvent                   = (void *)GetProcAddress(module, "NtQueryEvent");
    pNtQueryMutant                  = (void *)GetProcAddress(module, "NtQueryMutant");
    pNtQuerySemaphore               = (void *)GetProcAddress(module, "NtQuerySemaphore");
    pNtQuerySystemTime              = (void *)GetProcAddress(module, "NtQuerySystemTime");
    pNtReleaseKeyedEvent            = (void *)GetProcAddress(module, "NtReleaseKeyedEvent");
    pNtReleaseMutant                = (void *)GetProcAddress(module, "NtReleaseMutant");
    pNtReleaseSemaphore             = (void *)GetProcAddress(module, "NtReleaseSemaphore");
    pNtResetEvent                   = (void *)GetProcAddress(module, "NtResetEvent");
    pNtSetEvent                     = (void *)GetProcAddress(module, "NtSetEvent");
    pNtSetEventBoostPriority        = (void *)GetProcAddress(module, "NtSetEventBoostPriority");
    pNtWaitForAlertByThreadId       = (void *)GetProcAddress(module, "NtWaitForAlertByThreadId");
    pNtWaitForKeyedEvent            = (void *)GetProcAddress(module, "NtWaitForKeyedEvent");
    pRtlAcquireResourceExclusive    = (void *)GetProcAddress(module, "RtlAcquireResourceExclusive");
    pRtlAcquireResourceShared       = (void *)GetProcAddress(module, "RtlAcquireResourceShared");
    pRtlDeleteResource              = (void *)GetProcAddress(module, "RtlDeleteResource");
    pRtlInitializeResource          = (void *)GetProcAddress(module, "RtlInitializeResource");
    pRtlInitUnicodeString           = (void *)GetProcAddress(module, "RtlInitUnicodeString");
    pRtlReleaseResource             = (void *)GetProcAddress(module, "RtlReleaseResource");
    pRtlWaitOnAddress               = (void *)GetProcAddress(module, "RtlWaitOnAddress");
    pRtlWakeAddressAll              = (void *)GetProcAddress(module, "RtlWakeAddressAll");
    pRtlWakeAddressSingle           = (void *)GetProcAddress(module, "RtlWakeAddressSingle");
    pRtlInitBarrier                 = (void *)GetProcAddress(module, "RtlInitBarrier");
    pRtlDeleteBarrier               = (void *)GetProcAddress(module, "RtlDeleteBarrier");
    pRtlBarrier                     = (void *)GetProcAddress(module, "RtlBarrier");

    test_wait_on_address();
    test_event();
    test_mutant();
    test_semaphore();
    test_keyed_events();
    test_resource();
    test_tid_alert( argv );
    test_completion_port_scheduling();
    test_delayexecution();
    test_barrier();
    test_k3_sync_timer2_wcp_conformance();
}
