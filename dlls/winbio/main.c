/*
 * Windows Biometric Framework (winbio.dll)
 *
 * Copyright 2026 Kombucha Contributors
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
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winbio.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winbio);

C_ASSERT(sizeof(WINBIO_IDENTITY) == 76);

#define MAX_WINBIO_HANDLES 64

struct winbio_slot
{
    BOOL in_use;
    BOOL is_framework;
    WINBIO_BIOMETRIC_TYPE factor;
    WINBIO_POOL_TYPE pool_type;
    BOOL enrolling;
    BOOL locked;
    WINBIO_SESSION_HANDLE handle;
};

static CRITICAL_SECTION winbio_cs;
static CRITICAL_SECTION_DEBUG winbio_cs_debug =
{
    0, 0, &winbio_cs,
    { &winbio_cs_debug.ProcessLocksList, &winbio_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": winbio_cs") }
};
static CRITICAL_SECTION winbio_cs = { &winbio_cs_debug, -1, 0, 0, 0, 0 };

static struct winbio_slot winbio_slots[MAX_WINBIO_HANDLES];
static LONG winbio_next_handle = 0x100;

static ULONG alloc_winbio_handle( BOOL is_framework, WINBIO_BIOMETRIC_TYPE factor, WINBIO_POOL_TYPE pool_type )
{
    ULONG i, h = 0;

    EnterCriticalSection( &winbio_cs );
    for (i = 0; i < MAX_WINBIO_HANDLES; i++)
    {
        if (!winbio_slots[i].in_use)
        {
            h = (ULONG)InterlockedIncrement( &winbio_next_handle );
            winbio_slots[i].in_use = TRUE;
            winbio_slots[i].is_framework = is_framework;
            winbio_slots[i].factor = factor;
            winbio_slots[i].pool_type = pool_type;
            winbio_slots[i].enrolling = FALSE;
            winbio_slots[i].locked = FALSE;
            winbio_slots[i].handle = h;
            break;
        }
    }
    LeaveCriticalSection( &winbio_cs );
    return h;
}

static struct winbio_slot *find_winbio_slot_locked( ULONG handle, BOOL is_framework )
{
    ULONG i;
    if (!handle) return NULL;
    for (i = 0; i < MAX_WINBIO_HANDLES; i++)
    {
        if (winbio_slots[i].in_use && winbio_slots[i].handle == handle &&
            winbio_slots[i].is_framework == is_framework)
            return &winbio_slots[i];
    }
    return NULL;
}

static BOOL is_valid_session( WINBIO_SESSION_HANDLE handle )
{
    BOOL ok;
    EnterCriticalSection( &winbio_cs );
    ok = find_winbio_slot_locked( handle, FALSE ) != NULL;
    LeaveCriticalSection( &winbio_cs );
    return ok;
}

static BOOL is_valid_framework( WINBIO_FRAMEWORK_HANDLE handle )
{
    BOOL ok;
    EnterCriticalSection( &winbio_cs );
    ok = find_winbio_slot_locked( handle, TRUE ) != NULL;
    LeaveCriticalSection( &winbio_cs );
    return ok;
}

HRESULT WINAPI WinBioAcquireFocus( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WinBioReleaseFocus( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WinBioFree( PVOID address )
{
    TRACE( "(%p)\n", address );
    if (address)
        HeapFree( GetProcessHeap(), 0, address );
    return S_OK;
}

HRESULT WINAPI WinBioOpenSession( WINBIO_BIOMETRIC_TYPE factor, WINBIO_POOL_TYPE pool_type,
                                  WINBIO_SESSION_FLAGS flags, WINBIO_UNIT_ID *unit_array,
                                  SIZE_T unit_count, GUID *database_id,
                                  WINBIO_SESSION_HANDLE *session_handle )
{
    WINBIO_SESSION_HANDLE h;

    TRACE( "(%#lx, %#lx, %#lx, %p, %Iu, %s, %p)\n", factor, pool_type, flags,
           unit_array, unit_count, debugstr_guid(database_id), session_handle );

    if (!session_handle) return E_POINTER;
    *session_handle = 0;
    if (!factor) return E_INVALIDARG;
    if (pool_type != WINBIO_POOL_SYSTEM && pool_type != WINBIO_POOL_PRIVATE)
        return WINBIO_E_UNSUPPORTED_POOL_TYPE;
    if (unit_count && !unit_array) return E_INVALIDARG;

    h = alloc_winbio_handle( FALSE, factor, pool_type );
    if (!h) return E_OUTOFMEMORY;
    *session_handle = h;
    return S_OK;
}

HRESULT WINAPI WinBioAsyncOpenSession( WINBIO_BIOMETRIC_TYPE factor, WINBIO_POOL_TYPE pool_type,
                                       WINBIO_SESSION_FLAGS flags, WINBIO_UNIT_ID *unit_array,
                                       SIZE_T unit_count, GUID *database_id,
                                       WINBIO_ASYNC_NOTIFICATION_METHOD notification_method,
                                       HWND target_window, UINT message_code,
                                       void *callback_routine, void *user_data,
                                       BOOL asynchronous_open, WINBIO_SESSION_HANDLE *session_handle )
{
    TRACE( "(%#lx, %#lx, %#lx, %p, %Iu, %s, %lu, %p, %u, %p, %p, %d, %p)\n",
           factor, pool_type, flags, unit_array, unit_count, debugstr_guid(database_id),
           notification_method, target_window, message_code, callback_routine, user_data,
           asynchronous_open, session_handle );

    return WinBioOpenSession( factor, pool_type, flags, unit_array, unit_count, database_id, session_handle );
}

HRESULT WINAPI WinBioCloseSession( WINBIO_SESSION_HANDLE session_handle )
{
    struct winbio_slot *slot;

    TRACE( "(%#lx)\n", session_handle );
    EnterCriticalSection( &winbio_cs );
    slot = find_winbio_slot_locked( session_handle, FALSE );
    if (!slot)
    {
        LeaveCriticalSection( &winbio_cs );
        return E_HANDLE;
    }
    slot->in_use = FALSE;
    slot->handle = 0;
    LeaveCriticalSection( &winbio_cs );
    return S_OK;
}

HRESULT WINAPI WinBioAsyncOpenFramework( WINBIO_ASYNC_NOTIFICATION_METHOD notification_method,
                                         HWND target_window, UINT message_code,
                                         void *callback_routine, void *user_data,
                                         BOOL asynchronous_open,
                                         WINBIO_FRAMEWORK_HANDLE *framework_handle )
{
    WINBIO_FRAMEWORK_HANDLE h;

    TRACE( "(%lu, %p, %u, %p, %p, %d, %p)\n", notification_method, target_window, message_code,
           callback_routine, user_data, asynchronous_open, framework_handle );

    if (!framework_handle) return E_POINTER;
    *framework_handle = 0;

    h = alloc_winbio_handle( TRUE, 0, 0 );
    if (!h) return E_OUTOFMEMORY;
    *framework_handle = h;
    return S_OK;
}

HRESULT WINAPI WinBioCloseFramework( WINBIO_FRAMEWORK_HANDLE framework_handle )
{
    struct winbio_slot *slot;

    TRACE( "(%#lx)\n", framework_handle );
    EnterCriticalSection( &winbio_cs );
    slot = find_winbio_slot_locked( framework_handle, TRUE );
    if (!slot)
    {
        LeaveCriticalSection( &winbio_cs );
        return E_HANDLE;
    }
    slot->in_use = FALSE;
    slot->handle = 0;
    LeaveCriticalSection( &winbio_cs );
    return S_OK;
}

HRESULT WINAPI WinBioCancel( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioWait( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioEnumBiometricUnits( WINBIO_BIOMETRIC_TYPE factor, void **unit_schema_array,
                                         SIZE_T *unit_count )
{
    TRACE( "(%#lx, %p, %p)\n", factor, unit_schema_array, unit_count );
    if (!unit_schema_array || !unit_count) return E_POINTER;
    *unit_schema_array = NULL;
    *unit_count = 0;
    return S_OK;
}

HRESULT WINAPI WinBioEnumDatabases( WINBIO_BIOMETRIC_TYPE factor, void **storage_schema_array,
                                    SIZE_T *storage_count )
{
    TRACE( "(%#lx, %p, %p)\n", factor, storage_schema_array, storage_count );
    if (!storage_schema_array || !storage_count) return E_POINTER;
    *storage_schema_array = NULL;
    *storage_count = 0;
    return S_OK;
}

HRESULT WINAPI WinBioEnumServiceProviders( WINBIO_BIOMETRIC_TYPE factor, void **bsp_schema_array,
                                           SIZE_T *bsp_count )
{
    TRACE( "(%#lx, %p, %p)\n", factor, bsp_schema_array, bsp_count );
    if (!bsp_schema_array || !bsp_count) return E_POINTER;
    *bsp_schema_array = NULL;
    *bsp_count = 0;
    return S_OK;
}

HRESULT WINAPI WinBioAsyncEnumBiometricUnits( WINBIO_FRAMEWORK_HANDLE framework_handle,
                                              WINBIO_BIOMETRIC_TYPE factor )
{
    TRACE( "(%#lx, %#lx)\n", framework_handle, factor );
    if (!is_valid_framework( framework_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioAsyncEnumDatabases( WINBIO_FRAMEWORK_HANDLE framework_handle,
                                         WINBIO_BIOMETRIC_TYPE factor )
{
    TRACE( "(%#lx, %#lx)\n", framework_handle, factor );
    if (!is_valid_framework( framework_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioAsyncEnumServiceProviders( WINBIO_FRAMEWORK_HANDLE framework_handle,
                                                WINBIO_BIOMETRIC_TYPE factor )
{
    TRACE( "(%#lx, %#lx)\n", framework_handle, factor );
    if (!is_valid_framework( framework_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioAsyncMonitorFrameworkChanges( WINBIO_FRAMEWORK_HANDLE framework_handle,
                                                   WINBIO_FRAMEWORK_CHANGE_TYPE change_types )
{
    TRACE( "(%#lx, %#lx)\n", framework_handle, change_types );
    if (!is_valid_framework( framework_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioEnumEnrollments( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id,
                                      PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_SUBTYPE **subfactor_array,
                                      SIZE_T *subfactor_count )
{
    TRACE( "(%#lx, %lu, %p, %p, %p)\n", session_handle, unit_id, identity, subfactor_array, subfactor_count );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!identity || !subfactor_array || !subfactor_count) return E_POINTER;
    *subfactor_array = NULL;
    *subfactor_count = 0;
    return S_OK;
}

HRESULT WINAPI WinBioCaptureSample( WINBIO_SESSION_HANDLE session_handle, WINBIO_BIR_PURPOSE purpose,
                                    WINBIO_BIR_DATA_FLAGS flags, WINBIO_UNIT_ID *unit_id,
                                    void **sample, SIZE_T *sample_size, WINBIO_REJECT_DETAIL *reject_detail )
{
    TRACE( "(%#lx, %u, %u, %p, %p, %p, %p)\n", session_handle, purpose, flags,
           unit_id, sample, sample_size, reject_detail );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!sample || !sample_size) return E_POINTER;
    *sample = NULL;
    *sample_size = 0;
    return WINBIO_E_NO_CAPTURE_DATA;
}

HRESULT WINAPI WinBioCaptureSampleWithCallback( WINBIO_SESSION_HANDLE session_handle, WINBIO_BIR_PURPOSE purpose,
                                                WINBIO_BIR_DATA_FLAGS flags, void *callback, void *context )
{
    TRACE( "(%#lx, %u, %u, %p, %p)\n", session_handle, purpose, flags, callback, context );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!callback) return E_POINTER;
    return WINBIO_E_NO_CAPTURE_DATA;
}

HRESULT WINAPI WinBioControlUnit( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id,
                                  WINBIO_COMPONENT component, ULONG control_code,
                                  PUCHAR send_buffer, SIZE_T send_buffer_size,
                                  PUCHAR receive_buffer, SIZE_T receive_buffer_size,
                                  SIZE_T *receive_data_size, ULONG *operation_status )
{
    TRACE( "(%#lx, %lu, %lu, %lu, %p, %Iu, %p, %Iu, %p, %p)\n",
           session_handle, unit_id, component, control_code, send_buffer, send_buffer_size,
           receive_buffer, receive_buffer_size, receive_data_size, operation_status );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (receive_data_size) *receive_data_size = 0;
    if (operation_status) *operation_status = 0;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioControlUnitPrivileged( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id,
                                            WINBIO_COMPONENT component, ULONG control_code,
                                            PUCHAR send_buffer, SIZE_T send_buffer_size,
                                            PUCHAR receive_buffer, SIZE_T receive_buffer_size,
                                            SIZE_T *receive_data_size, ULONG *operation_status )
{
    return WinBioControlUnit( session_handle, unit_id, component, control_code, send_buffer, send_buffer_size,
                              receive_buffer, receive_buffer_size, receive_data_size, operation_status );
}

HRESULT WINAPI WinBioDeleteTemplate( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id,
                                     PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_SUBTYPE subfactor )
{
    TRACE( "(%#lx, %lu, %p, %u)\n", session_handle, unit_id, identity, subfactor );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!identity) return E_POINTER;
    return WINBIO_E_UNKNOWN_ID;
}

HRESULT WINAPI WinBioEnrollAuthorize( WINBIO_SESSION_HANDLE session_handle, PWINBIO_IDENTITY identity,
                                      void *auth_data )
{
    TRACE( "(%#lx, %p, %p)\n", session_handle, identity, auth_data );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioEnrollBegin( WINBIO_SESSION_HANDLE session_handle, WINBIO_BIOMETRIC_SUBTYPE subfactor,
                                  WINBIO_UNIT_ID unit_id )
{
    TRACE( "(%#lx, %u, %lu)\n", session_handle, subfactor, unit_id );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioEnrollCapture( WINBIO_SESSION_HANDLE session_handle, WINBIO_REJECT_DETAIL *reject_detail )
{
    TRACE( "(%#lx, %p)\n", session_handle, reject_detail );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (reject_detail) *reject_detail = 0;
    return WINBIO_E_ENROLLMENT_NOT_STARTED;
}

HRESULT WINAPI WinBioEnrollCaptureWithCallback( WINBIO_SESSION_HANDLE session_handle,
                                                void *callback, void *context )
{
    TRACE( "(%#lx, %p, %p)\n", session_handle, callback, context );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!callback) return E_POINTER;
    return WINBIO_E_ENROLLMENT_NOT_STARTED;
}

HRESULT WINAPI WinBioEnrollCommit( WINBIO_SESSION_HANDLE session_handle, PWINBIO_IDENTITY identity,
                                   BOOLEAN *is_new_template )
{
    TRACE( "(%#lx, %p, %p)\n", session_handle, identity, is_new_template );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_ENROLLMENT_NOT_STARTED;
}

HRESULT WINAPI WinBioEnrollDiscard( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioEnrollRevoke( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioEnrollSelect( WINBIO_SESSION_HANDLE session_handle, ULONGLONG selector_value )
{
    TRACE( "(%#lx, %I64u)\n", session_handle, selector_value );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioIdentify( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID *unit_id,
                               PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_SUBTYPE *subfactor,
                               WINBIO_REJECT_DETAIL *reject_detail )
{
    TRACE( "(%#lx, %p, %p, %p, %p)\n", session_handle, unit_id, identity, subfactor, reject_detail );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_UNKNOWN_ID;
}

HRESULT WINAPI WinBioIdentifyAndReleaseTicket( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID *unit_id,
                                               PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_SUBTYPE *subfactor,
                                               WINBIO_REJECT_DETAIL *reject_detail, ULONG *ticket )
{
    TRACE( "(%#lx, %p, %p, %p, %p, %p)\n", session_handle, unit_id, identity, subfactor, reject_detail, ticket );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (ticket) *ticket = 0;
    return WINBIO_E_UNKNOWN_ID;
}

HRESULT WINAPI WinBioIdentifyWithCallback( WINBIO_SESSION_HANDLE session_handle, void *callback, void *context )
{
    TRACE( "(%#lx, %p, %p)\n", session_handle, callback, context );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!callback) return E_POINTER;
    return WINBIO_E_UNKNOWN_ID;
}

HRESULT WINAPI WinBioVerify( WINBIO_SESSION_HANDLE session_handle, PWINBIO_IDENTITY identity,
                             WINBIO_BIOMETRIC_SUBTYPE subfactor, WINBIO_UNIT_ID *unit_id,
                             BOOLEAN *match, WINBIO_REJECT_DETAIL *reject_detail )
{
    TRACE( "(%#lx, %p, %u, %p, %p, %p)\n", session_handle, identity, subfactor, unit_id, match, reject_detail );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!identity) return E_POINTER;
    if (match) *match = FALSE;
    return WINBIO_E_NO_MATCH;
}

HRESULT WINAPI WinBioVerifyAndReleaseTicket( WINBIO_SESSION_HANDLE session_handle, PWINBIO_IDENTITY identity,
                                             WINBIO_BIOMETRIC_SUBTYPE subfactor, WINBIO_UNIT_ID *unit_id,
                                             BOOLEAN *match, WINBIO_REJECT_DETAIL *reject_detail, ULONG *ticket )
{
    TRACE( "(%#lx, %p, %u, %p, %p, %p, %p)\n", session_handle, identity, subfactor,
           unit_id, match, reject_detail, ticket );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!identity) return E_POINTER;
    if (match) *match = FALSE;
    if (ticket) *ticket = 0;
    return WINBIO_E_NO_MATCH;
}

HRESULT WINAPI WinBioVerifyWithCallback( WINBIO_SESSION_HANDLE session_handle, PWINBIO_IDENTITY identity,
                                         WINBIO_BIOMETRIC_SUBTYPE subfactor, void *callback, void *context )
{
    TRACE( "(%#lx, %p, %u, %p, %p)\n", session_handle, identity, subfactor, callback, context );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!identity || !callback) return E_POINTER;
    return WINBIO_E_NO_MATCH;
}

HRESULT WINAPI WinBioLocateSensor( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID *unit_id )
{
    TRACE( "(%#lx, %p)\n", session_handle, unit_id );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!unit_id) return E_POINTER;
    *unit_id = 0;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioLocateSensorWithCallback( WINBIO_SESSION_HANDLE session_handle, void *callback, void *context )
{
    TRACE( "(%#lx, %p, %p)\n", session_handle, callback, context );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!callback) return E_POINTER;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioLockUnit( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id )
{
    TRACE( "(%#lx, %lu)\n", session_handle, unit_id );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioUnlockUnit( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id )
{
    TRACE( "(%#lx, %lu)\n", session_handle, unit_id );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioImproveBegin( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id )
{
    TRACE( "(%#lx, %lu)\n", session_handle, unit_id );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioImproveEnd( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioMonitorPresence( WINBIO_SESSION_HANDLE session_handle, WINBIO_UNIT_ID unit_id )
{
    TRACE( "(%#lx, %lu)\n", session_handle, unit_id );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_INVALID_UNIT;
}

HRESULT WINAPI WinBioRegisterEventMonitor( WINBIO_SESSION_HANDLE session_handle, WINBIO_EVENT_TYPE event_mask,
                                           void *callback, void *context )
{
    TRACE( "(%#lx, %#lx, %p, %p)\n", session_handle, event_mask, callback, context );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!callback) return E_POINTER;
    return S_OK;
}

HRESULT WINAPI WinBioUnregisterEventMonitor( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioRegisterServiceMonitor( WINBIO_EVENT_TYPE event_mask, void *callback,
                                             void *context, void **handle )
{
    TRACE( "(%#lx, %p, %p, %p)\n", event_mask, callback, context, handle );
    if (!callback || !handle) return E_POINTER;
    *handle = (void *)(ULONG_PTR)0x5742534du;
    return S_OK;
}

HRESULT WINAPI WinBioUnregisterServiceMonitor( void *handle )
{
    TRACE( "(%p)\n", handle );
    if (!handle) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WinBioGetProperty( WINBIO_SESSION_HANDLE session_handle, WINBIO_PROPERTY_TYPE property_type,
                                  WINBIO_PROPERTY_ID property_id, WINBIO_UNIT_ID unit_id,
                                  PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_SUBTYPE subfactor,
                                  void **property_buffer, SIZE_T *property_buffer_size )
{
    TRACE( "(%#lx, %lu, %lu, %lu, %p, %u, %p, %p)\n", session_handle, property_type, property_id,
           unit_id, identity, subfactor, property_buffer, property_buffer_size );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (!property_buffer || !property_buffer_size) return E_POINTER;
    *property_buffer = NULL;
    *property_buffer_size = 0;
    return WINBIO_E_UNSUPPORTED_PROPERTY;
}

HRESULT WINAPI WinBioSetProperty( WINBIO_SESSION_HANDLE session_handle, WINBIO_PROPERTY_TYPE property_type,
                                  WINBIO_PROPERTY_ID property_id, WINBIO_UNIT_ID unit_id,
                                  PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_SUBTYPE subfactor,
                                  void *property_buffer, SIZE_T property_buffer_size )
{
    TRACE( "(%#lx, %lu, %lu, %lu, %p, %u, %p, %Iu)\n", session_handle, property_type, property_id,
           unit_id, identity, subfactor, property_buffer, property_buffer_size );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_UNSUPPORTED_PROPERTY;
}

void WINAPI WinBioGetEnabledSetting( BOOLEAN *value, WINBIO_SETTING_SOURCE_TYPE *source )
{
    TRACE( "(%p, %p)\n", value, source );
    if (value) *value = FALSE;
    if (source) *source = WINBIO_SETTING_SOURCE_DEFAULT;
}

void WINAPI WinBioGetLogonSetting( BOOLEAN *value, WINBIO_SETTING_SOURCE_TYPE *source )
{
    TRACE( "(%p, %p)\n", value, source );
    if (value) *value = FALSE;
    if (source) *source = WINBIO_SETTING_SOURCE_DEFAULT;
}

void WINAPI WinBioGetDomainLogonSetting( BOOLEAN *value, WINBIO_SETTING_SOURCE_TYPE *source )
{
    TRACE( "(%p, %p)\n", value, source );
    if (value) *value = FALSE;
    if (source) *source = WINBIO_SETTING_SOURCE_DEFAULT;
}

HRESULT WINAPI WinBioGetSetting( ULONG setting_id, ULONG *value, WINBIO_SETTING_SOURCE_TYPE *source )
{
    TRACE( "(%lu, %p, %p)\n", setting_id, value, source );
    if (!value) return E_POINTER;
    *value = 0;
    if (source) *source = WINBIO_SETTING_SOURCE_DEFAULT;
    return S_OK;
}

HRESULT WINAPI WinBioSetSetting( ULONG setting_id, ULONG value )
{
    TRACE( "(%lu, %lu)\n", setting_id, value );
    return E_ACCESSDENIED;
}

HRESULT WINAPI WinBioGetEnrolledFactors( PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_TYPE *factors )
{
    TRACE( "(%p, %p)\n", identity, factors );
    if (!identity || !factors) return E_POINTER;
    *factors = 0;
    return S_OK;
}

HRESULT WINAPI WinBioGetEnhancedSignInSecurityEnrolledFactors( PWINBIO_IDENTITY identity,
                                                               WINBIO_BIOMETRIC_TYPE *factors )
{
    TRACE( "(%p, %p)\n", identity, factors );
    if (!identity || !factors) return E_POINTER;
    *factors = 0;
    return S_OK;
}

HRESULT WINAPI WinBioGetEnhancedSignInSecurityStateSource( ULONG *source )
{
    TRACE( "(%p)\n", source );
    if (!source) return E_POINTER;
    *source = 0;
    return S_OK;
}

HRESULT WINAPI WinBioGetEssState( ULONG *state )
{
    TRACE( "(%p)\n", state );
    if (!state) return E_POINTER;
    *state = 0;
    return S_OK;
}

HRESULT WINAPI WinBioIsESSCapable( BOOL *capable )
{
    TRACE( "(%p)\n", capable );
    if (!capable) return E_POINTER;
    *capable = FALSE;
    return S_OK;
}

HRESULT WINAPI WinBioIsDeviceEnhancedSignInSecurityCapable( BOOL *capable )
{
    TRACE( "(%p)\n", capable );
    if (!capable) return E_POINTER;
    *capable = FALSE;
    return S_OK;
}

HRESULT WINAPI WinBioIsDeviceEnhancedSignInSecurityEnabled( BOOL *enabled )
{
    TRACE( "(%p)\n", enabled );
    if (!enabled) return E_POINTER;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI WinBioAreEnhancedSignInSecurityRequirementsMet( BOOL *met )
{
    TRACE( "(%p)\n", met );
    if (!met) return E_POINTER;
    *met = FALSE;
    return S_OK;
}

HRESULT WINAPI WinBioAreNonEssSensorsEnabled( BOOL *enabled )
{
    TRACE( "(%p)\n", enabled );
    if (!enabled) return E_POINTER;
    *enabled = TRUE;
    return S_OK;
}

HRESULT WINAPI WinBioGetConnectedSensors( ULONG *sensor_flags, ULONG *extra )
{
    TRACE( "(%p, %p)\n", sensor_flags, extra );
    if (!sensor_flags) return E_POINTER;
    *sensor_flags = 0;
    if (extra) *extra = 0;
    return S_OK;
}

HRESULT WINAPI WinBioGetFactorsDeletedByService( PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_TYPE *factors )
{
    TRACE( "(%p, %p)\n", identity, factors );
    if (!identity || !factors) return E_POINTER;
    *factors = 0;
    return S_OK;
}

HRESULT WINAPI WinBioConsumeFactorDeletedByService( PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_TYPE factor )
{
    TRACE( "(%p, %#lx)\n", identity, factor );
    if (!identity) return E_POINTER;
    return S_OK;
}

HRESULT WINAPI WinBioGetGestureMetadata( WINBIO_SESSION_HANDLE session_handle, void *buf, SIZE_T *size )
{
    TRACE( "(%#lx, %p, %p)\n", session_handle, buf, size );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    if (size) *size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WinBioGetLastBioUseTime( PWINBIO_IDENTITY identity, FILETIME *time )
{
    TRACE( "(%p, %p)\n", identity, time );
    if (!identity || !time) return E_POINTER;
    time->dwLowDateTime = 0;
    time->dwHighDateTime = 0;
    return WINBIO_E_UNKNOWN_ID;
}

HRESULT WINAPI WinBioGetPolicyProtectionSupport( BOOL *supported )
{
    TRACE( "(%p)\n", supported );
    if (!supported) return E_POINTER;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI WinBioGetProtectionPolicy( PWINBIO_IDENTITY identity, WINBIO_BIOMETRIC_TYPE factor,
                                          void *policy, SIZE_T *size )
{
    TRACE( "(%p, %#lx, %p, %p)\n", identity, factor, policy, size );
    if (!identity || !size) return E_POINTER;
    *size = 0;
    return WINBIO_E_UNSUPPORTED_FACTOR;
}

HRESULT WINAPI WinBioGetCredentialState( WINBIO_IDENTITY identity, WINBIO_CREDENTIAL_TYPE type,
                                         WINBIO_CREDENTIAL_STATE *state )
{
    TRACE( "(type=%lu, %lu, %p)\n", identity.Type, type, state );
    if (!state) return E_POINTER;
    *state = WINBIO_CREDENTIAL_NOT_SET;
    return S_OK;
}

HRESULT WINAPI WinBioRemoveCredential( WINBIO_IDENTITY identity, WINBIO_CREDENTIAL_TYPE type )
{
    TRACE( "(type=%lu, %lu)\n", identity.Type, type );
    return S_OK;
}

HRESULT WINAPI WinBioRemoveAllCredentials( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WinBioRemoveAllDomainCredentials( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WinBioSetCredential( WINBIO_CREDENTIAL_TYPE type, PUCHAR credential,
                                    SIZE_T credential_size, WINBIO_CREDENTIAL_FORMAT format )
{
    TRACE( "(%lu, %p, %Iu, %lu)\n", type, credential, credential_size, format );
    if (!credential || !credential_size) return E_INVALIDARG;
    return WINBIO_E_CRED_PROV_DISABLED;
}

HRESULT WINAPI WinBioSetMSACredential( PUCHAR credential, SIZE_T credential_size, WINBIO_CREDENTIAL_FORMAT format )
{
    TRACE( "(%p, %Iu, %lu)\n", credential, credential_size, format );
    if (!credential || !credential_size) return E_INVALIDARG;
    return WINBIO_E_CRED_PROV_DISABLED;
}

HRESULT WINAPI WinBioGetCredentialWithTicket( ULONG ticket, PWINBIO_IDENTITY identity,
                                              WINBIO_CREDENTIAL_TYPE type, PUCHAR *credential,
                                              SIZE_T *credential_size, WINBIO_CREDENTIAL_FORMAT *format )
{
    TRACE( "(%lu, %p, %lu, %p, %p, %p)\n", ticket, identity, type, credential, credential_size, format );
    if (!credential || !credential_size) return E_POINTER;
    *credential = NULL;
    *credential_size = 0;
    return WINBIO_E_CRED_PROV_NO_CREDENTIAL;
}

HRESULT WINAPI WinBioDiscardTicket( WINBIO_SESSION_HANDLE session_handle, ULONG ticket )
{
    TRACE( "(%#lx, %lu)\n", session_handle, ticket );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioLogonIdentifiedUser( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!is_valid_session( session_handle )) return E_HANDLE;
    return WINBIO_E_NO_MATCH;
}

HRESULT WINAPI _BioLogonIdentifiedUser( WINBIO_SESSION_HANDLE session_handle, void *reserved )
{
    TRACE( "(%#lx, %p)\n", session_handle, reserved );
    return WinBioLogonIdentifiedUser( session_handle );
}

HRESULT WINAPI WinBioNotifyPasswordChange( PWINBIO_IDENTITY identity, void *reserved )
{
    TRACE( "(%p, %p)\n", identity, reserved );
    if (!identity) return E_POINTER;
    return S_OK;
}

HRESULT WINAPI WinBioDeleteVtl0Containers( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WinBioProtectData( PWINBIO_IDENTITY identity, PUCHAR plaintext, SIZE_T plaintext_size,
                                  PUCHAR *protected_data, SIZE_T *protected_size )
{
    TRACE( "(%p, %p, %Iu, %p, %p)\n", identity, plaintext, plaintext_size, protected_data, protected_size );
    if (!identity || !plaintext || !protected_data || !protected_size) return E_POINTER;
    *protected_data = NULL;
    *protected_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WinBioProtectDataWithPolicy( PWINBIO_IDENTITY identity, void *policy,
                                            PUCHAR plaintext, SIZE_T plaintext_size,
                                            PUCHAR *protected_data, SIZE_T *protected_size )
{
    TRACE( "(%p, %p, %p, %Iu, %p, %p)\n", identity, policy, plaintext, plaintext_size,
           protected_data, protected_size );
    if (!identity || !plaintext || !protected_data || !protected_size) return E_POINTER;
    *protected_data = NULL;
    *protected_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WinBioUnprotectData( PWINBIO_IDENTITY identity, PUCHAR protected_data, SIZE_T protected_size,
                                    PUCHAR *plaintext, SIZE_T *plaintext_size, ULONG *flags )
{
    TRACE( "(%p, %p, %Iu, %p, %p, %p)\n", identity, protected_data, protected_size,
           plaintext, plaintext_size, flags );
    if (!identity || !protected_data || !plaintext || !plaintext_size) return E_POINTER;
    *plaintext = NULL;
    *plaintext_size = 0;
    if (flags) *flags = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WinBioNgcOpenAuthorizationSession( PWINBIO_IDENTITY identity, ULONG flags,
                                                  WINBIO_SESSION_HANDLE *session_handle )
{
    TRACE( "(%p, %#lx, %p)\n", identity, flags, session_handle );
    if (!session_handle) return E_POINTER;
    *session_handle = 0;
    return WINBIO_E_UNSUPPORTED_FACTOR;
}

HRESULT WINAPI WinBioNgcCloseAuthorizationSession( WINBIO_SESSION_HANDLE session_handle )
{
    TRACE( "(%#lx)\n", session_handle );
    if (!session_handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI WinBioNgcAuthorizeEnrollment( WINBIO_SESSION_HANDLE session_handle, void *auth_info )
{
    TRACE( "(%#lx, %p)\n", session_handle, auth_info );
    if (!session_handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI WinBioNgcGetAuthorizationWithTicket( ULONG ticket, PUCHAR *auth_data, SIZE_T *auth_size )
{
    TRACE( "(%lu, %p, %p)\n", ticket, auth_data, auth_size );
    if (!auth_data || !auth_size) return E_POINTER;
    *auth_data = NULL;
    *auth_size = 0;
    return WINBIO_E_CRED_PROV_NO_CREDENTIAL;
}

HRESULT WINAPI WinBioSendTelemetry( ULONG p1, ULONG p2, ULONG p3, ULONG p4, ULONG p5, ULONG p6, ULONG p7 )
{
    TRACE( "(%lu, %lu, %lu, %lu, %lu, %lu, %lu)\n", p1, p2, p3, p4, p5, p6, p7 );
    return S_OK;
}
