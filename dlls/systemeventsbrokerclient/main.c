/*
 * System Events Broker Client (systemeventsbrokerclient.dll)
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

#include <stdarg.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "guiddef.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(sebclient);

struct seb_event_record
{
    struct list entry;
    GUID event_id;
    DWORD event_type;
    DWORD flags;
    BOOL cancelled;
    DWORD signal_count;
};

static CRITICAL_SECTION seb_cs;
static CRITICAL_SECTION_DEBUG seb_cs_debug =
{
    0, 0, &seb_cs,
    { &seb_cs_debug.ProcessLocksList, &seb_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": seb_cs") }
};
static CRITICAL_SECTION seb_cs = { &seb_cs_debug, -1, 0, 0, 0, 0 };

static struct list seb_events = LIST_INIT(seb_events);
static LONG seb_event_seq = 0;

static void seb_generate_guid(GUID *guid)
{
    LONG seq = InterlockedIncrement(&seb_event_seq);
    DWORD pid = GetCurrentProcessId();

    memset(guid, 0, sizeof(*guid));
    guid->Data1 = 0x53454200u ^ (DWORD)seq;
    guid->Data2 = (WORD)(pid & 0xffff);
    guid->Data3 = (WORD)(0x4000 | ((seq >> 16) & 0x0fff));
    guid->Data4[0] = 0x80;
    guid->Data4[1] = (BYTE)(seq & 0xff);
    guid->Data4[2] = (BYTE)((seq >> 8) & 0xff);
    guid->Data4[3] = (BYTE)((seq >> 16) & 0xff);
    guid->Data4[4] = (BYTE)((seq >> 24) & 0xff);
    guid->Data4[5] = 0x53;
    guid->Data4[6] = 0x45;
    guid->Data4[7] = 0x42;
}

static struct seb_event_record *seb_find_locked(const GUID *event_id)
{
    struct seb_event_record *rec;

    LIST_FOR_EACH_ENTRY(rec, &seb_events, struct seb_event_record, entry)
    {
        if (IsEqualGUID(&rec->event_id, event_id))
            return rec;
    }
    return NULL;
}

static HRESULT seb_create_event_internal(DWORD event_type, DWORD flags, GUID *out_id)
{
    struct seb_event_record *rec;

    if (!out_id)
        return E_INVALIDARG;

    rec = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rec));
    if (!rec)
        return E_OUTOFMEMORY;

    seb_generate_guid(&rec->event_id);
    rec->event_type = event_type;
    rec->flags = flags;

    EnterCriticalSection(&seb_cs);
    list_add_tail(&seb_events, &rec->entry);
    LeaveCriticalSection(&seb_cs);

    *out_id = rec->event_id;
    return S_OK;
}

HRESULT WINAPI SebCancelEvent(GUID event_id, PVOID result)
{
    struct seb_event_record *rec;

    TRACE("(%s, %p)\n", debugstr_guid(&event_id), result);

    EnterCriticalSection(&seb_cs);
    rec = seb_find_locked(&event_id);
    if (rec)
        rec->cancelled = TRUE;
    LeaveCriticalSection(&seb_cs);

    if (!rec)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    return S_OK;
}

HRESULT WINAPI SebCreateApplicationTriggerEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(1, 0, event_id);
}

HRESULT WINAPI SebCreateAuthenticatorDeviceAuthEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(2, 0, event_id);
}

HRESULT WINAPI SebCreateBackgroundDownloadEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(3, flags, event_id);
}

HRESULT WINAPI SebCreateBackgroundDownloadEventEx(GUID *event_id, DWORD flags, DWORD ex_flags)
{
    TRACE("(%p, %#lx, %#lx)\n", event_id, flags, ex_flags);
    return seb_create_event_internal(3, flags | ex_flags, event_id);
}

HRESULT WINAPI SebCreateBackgroundTransferCompletionEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(4, 0, event_id);
}

HRESULT WINAPI SebCreateBroadcastNotificationEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(5, 0, event_id);
}

HRESULT WINAPI SebCreateCachedFileUpdatedEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(6, flags, event_id);
}

HRESULT WINAPI SebCreateCalendarNotificationEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(7, flags, event_id);
}

HRESULT WINAPI SebCreateCallBlockedNotificationEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(8, 0, event_id);
}

HRESULT WINAPI SebCreateCallOriginDataRequestedEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(9, 0, event_id);
}

HRESULT WINAPI SebCreateChatNotificationEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(10, flags, event_id);
}

HRESULT WINAPI SebCreateCommunicationBlockingAppSetAsActiveEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(11, 0, event_id);
}

HRESULT WINAPI SebCreateContactNotificationEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(12, flags, event_id);
}

HRESULT WINAPI SebCreateContentPrefetchEvent(GUID *event_id, DWORD flags, DWORD reserved)
{
    TRACE("(%p, %#lx, %#lx)\n", event_id, flags, reserved);
    return seb_create_event_internal(13, flags, event_id);
}

HRESULT WINAPI SebCreateDeviceServicingEvent(PVOID filter, GUID *event_id)
{
    TRACE("(%p, %p)\n", filter, event_id);
    return seb_create_event_internal(14, 0, event_id);
}

HRESULT WINAPI SebCreateDeviceUseEvent(PVOID filter, GUID *event_id)
{
    TRACE("(%p, %p)\n", filter, event_id);
    return seb_create_event_internal(15, 0, event_id);
}

HRESULT WINAPI SebCreateDisplayOnEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(16, flags, event_id);
}

HRESULT WINAPI SebCreateEmailNotificationEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(17, flags, event_id);
}

HRESULT WINAPI SebCreateInfrastructureConditionEvent(PVOID filter, GUID *event_id)
{
    TRACE("(%p, %p)\n", filter, event_id);
    return seb_create_event_internal(18, 0, event_id);
}

HRESULT WINAPI SebCreateKnownFoldersChangedEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(19, flags, event_id);
}

HRESULT WINAPI SebCreateLockScreenAppAddedEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(20, flags, event_id);
}

HRESULT WINAPI SebCreateLockScreenAppRemovedEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(21, flags, event_id);
}

HRESULT WINAPI SebCreateMediaProcessingTriggerEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(22, 0, event_id);
}

HRESULT WINAPI SebCreateMessageInterceptNotificationEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(23, 0, event_id);
}

HRESULT WINAPI SebCreateMobileBroadbandEvent(DWORD event_type, GUID *event_id)
{
    TRACE("(%#lx, %p)\n", event_type, event_id);
    return seb_create_event_internal(event_type, 0, event_id);
}

HRESULT WINAPI SebCreateNetOperatorHotSpotAuthEvent(PVOID filter, GUID *event_id)
{
    TRACE("(%p, %p)\n", filter, event_id);
    return seb_create_event_internal(24, 0, event_id);
}

HRESULT WINAPI SebCreateOEMPreInstallEvent(PVOID filter, GUID *event_id)
{
    TRACE("(%p, %p)\n", filter, event_id);
    return seb_create_event_internal(25, 0, event_id);
}

HRESULT WINAPI SebCreatePowerStateChangeEvent(GUID *event_id, DWORD flags)
{
    TRACE("(%p, %#lx)\n", event_id, flags);
    return seb_create_event_internal(26, flags, event_id);
}

HRESULT WINAPI SebCreateRcsEndUserMessageNotificationEvent(GUID *event_id)
{
    TRACE("(%p)\n", event_id);
    return seb_create_event_internal(27, 0, event_id);
}

HRESULT WINAPI SebCreateSessionConnectedEvent(GUID *event_id, DWORD flags, DWORD reserved)
{
    TRACE("(%p, %#lx, %#lx)\n", event_id, flags, reserved);
    return seb_create_event_internal(28, flags, event_id);
}

HRESULT WINAPI SebCreateTelephonyEvent(DWORD event_type, GUID *event_id)
{
    TRACE("(%#lx, %p)\n", event_type, event_id);
    return seb_create_event_internal(event_type, 0, event_id);
}

HRESULT WINAPI SebCreateUnconstrainedBackgroundDownloadEvent(GUID *event_id, DWORD flags, DWORD reserved)
{
    TRACE("(%p, %#lx, %#lx)\n", event_id, flags, reserved);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI SebCreateUserPresentEvent(GUID *event_id, DWORD flags, DWORD reserved)
{
    TRACE("(%p, %#lx, %#lx)\n", event_id, flags, reserved);
    return seb_create_event_internal(29, flags, event_id);
}

HRESULT WINAPI SebDeleteEvent(GUID event_id, DWORD flags)
{
    struct seb_event_record *rec;

    TRACE("(%s, %#lx)\n", debugstr_guid(&event_id), flags);

    EnterCriticalSection(&seb_cs);
    rec = seb_find_locked(&event_id);
    if (rec)
        list_remove(&rec->entry);
    LeaveCriticalSection(&seb_cs);

    if (!rec)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    HeapFree(GetProcessHeap(), 0, rec);
    return S_OK;
}

HRESULT WINAPI SebEnumerateEvents(DWORD *count, PVOID *events, PVOID reserved)
{
    TRACE("(%p, %p, %p)\n", count, events, reserved);

    if (!count)
        return E_INVALIDARG;

    *count = 0;
    if (events)
        *events = NULL;
    return S_OK;
}

HRESULT WINAPI SebEnumerateEventsByType(DWORD *count, PVOID *events, PVOID filter, DWORD event_type)
{
    TRACE("(%p, %p, %p, %#lx)\n", count, events, filter, event_type);

    if (!count)
        return E_INVALIDARG;

    *count = 0;
    if (events)
        *events = NULL;
    return S_OK;
}

HRESULT WINAPI SebEnumerateEventsByTypeEx(DWORD *count, PVOID *events, PVOID filter,
                                          DWORD event_type, PVOID extra)
{
    TRACE("(%p, %p, %p, %#lx, %p)\n", count, events, filter, event_type, extra);

    if (!count)
        return E_INVALIDARG;

    *count = 0;
    if (events)
        *events = NULL;
    return S_OK;
}

HRESULT WINAPI SebGetStatusStateName(GUID event_id, ULONGLONG *state_name)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(&event_id), state_name);

    if (!state_name)
        return E_INVALIDARG;

    *state_name = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI SebQueryEventData(GUID event_id, PVOID data, DWORD *size)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_guid(&event_id), data, size);

    if (size)
        *size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI SebQueryEventPackage(GUID event_id, PVOID package_info)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(&event_id), package_info);

    if (!package_info)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI SebRegisterPrivateEvent(ULONGLONG state_name, PVOID filter, PVOID event_data,
                                       DWORD flags, DWORD type, DWORD reserved, GUID *event_id)
{
    TRACE("(%#I64x, %p, %p, %#lx, %#lx, %#lx, %p)\n",
          state_name, filter, event_data, flags, type, reserved, event_id);

    if (!state_name || !event_id)
        return E_INVALIDARG;

    return seb_create_event_internal(type, flags, event_id);
}

HRESULT WINAPI SebRegisterWellKnownEvent(DWORD event_type, GUID *event_id, DWORD flags, DWORD reserved)
{
    TRACE("(%#lx, %p, %#lx, %#lx)\n", event_type, event_id, flags, reserved);
    return seb_create_event_internal(event_type, flags, event_id);
}

HRESULT WINAPI SebRegisterWellKnownFilteredEvent(DWORD event_type, PVOID filter, DWORD filter_size,
                                                 GUID *event_id, DWORD flags, DWORD reserved, PVOID extra)
{
    TRACE("(%#lx, %p, %lu, %p, %#lx, %#lx, %p)\n",
          event_type, filter, filter_size, event_id, flags, reserved, extra);
    return seb_create_event_internal(event_type, flags, event_id);
}

static HRESULT seb_signal_internal(const GUID *event_id, DWORD *result)
{
    struct seb_event_record *rec;

    EnterCriticalSection(&seb_cs);
    rec = seb_find_locked(event_id);
    if (rec)
        rec->signal_count++;
    LeaveCriticalSection(&seb_cs);

    if (result)
        *result = 0;

    return rec ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI SebSignalApplicationTriggerEvent(GUID event_id, PVOID payload, DWORD payload_size, DWORD *result)
{
    TRACE("(%s, %p, %lu, %p)\n", debugstr_guid(&event_id), payload, payload_size, result);
    if (!result)
        return E_INVALIDARG;
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalBackgroundDownloadEvent(GUID event_id)
{
    TRACE("(%s)\n", debugstr_guid(&event_id));
    return seb_signal_internal(&event_id, NULL);
}

HRESULT WINAPI SebSignalBackgroundTransferCompletionEvent(GUID event_id, PVOID payload, DWORD payload_size,
                                                          DWORD *result)
{
    TRACE("(%s, %p, %lu, %p)\n", debugstr_guid(&event_id), payload, payload_size, result);
    if (!result)
        return E_INVALIDARG;
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalDeviceEvent(GUID event_id, PVOID payload, DWORD payload_size, DWORD *result)
{
    TRACE("(%s, %p, %lu, %p)\n", debugstr_guid(&event_id), payload, payload_size, result);
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalEvent(GUID event_id, PVOID payload, DWORD payload_size, DWORD *result)
{
    TRACE("(%s, %p, %lu, %p)\n", debugstr_guid(&event_id), payload, payload_size, result);
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalLevelEvent(GUID event_id, DWORD level, DWORD *result)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_guid(&event_id), level, result);
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalMediaProcessingTriggerEvent(GUID event_id, PVOID payload, DWORD payload_size, DWORD *result)
{
    TRACE("(%s, %p, %lu, %p)\n", debugstr_guid(&event_id), payload, payload_size, result);
    if (!result)
        return E_INVALIDARG;
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalOEMPreInstallEvent(GUID event_id, DWORD *result)
{
    TRACE("(%s, %p)\n", debugstr_guid(&event_id), result);
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalSyncEvent(GUID event_id, PVOID payload, DWORD payload_size,
                                  PVOID context, DWORD *result, HANDLE *wait_handle)
{
    TRACE("(%s, %p, %lu, %p, %p, %p)\n",
          debugstr_guid(&event_id), payload, payload_size, context, result, wait_handle);
    if (wait_handle)
        *wait_handle = NULL;
    return seb_signal_internal(&event_id, result);
}

HRESULT WINAPI SebSignalSyncEventEx(GUID event_id, DWORD flags, DWORD level, PVOID payload,
                                    DWORD payload_size, DWORD sync_flag, PVOID context,
                                    DWORD *result, HANDLE *wait_handle)
{
    TRACE("(%s, %#lx, %#lx, %p, %lu, %#lx, %p, %p, %p)\n",
          debugstr_guid(&event_id), flags, level, payload, payload_size, sync_flag, context, result, wait_handle);
    if (!result)
        return E_INVALIDARG;
    if (wait_handle)
        *wait_handle = NULL;
    return seb_signal_internal(&event_id, result);
}
