/*
 * Copyright (C) 2023 Mohamad Al-Jaf
 * Copyright (C) 2025 Vibhav Pant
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

#include "cfgmgr32_private.h"
#include "wine/exception.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(setupapi);

static const char *debugstr_CM_NOTIFY_FILTER( const CM_NOTIFY_FILTER *filter )
{
    if (!filter) return "(null)";
    switch (filter->FilterType)
    {
    case CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE:
        return wine_dbg_sprintf( "{%#lx %lx CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE %lu {{%s}}}", filter->cbSize,
                                 filter->Flags, filter->Reserved, debugstr_guid( &filter->u.DeviceInterface.ClassGuid ) );
    case CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE:
        return wine_dbg_sprintf( "{%#lx %lx CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE %lu {{%p}}}", filter->cbSize,
                                 filter->Flags, filter->Reserved, filter->u.DeviceHandle.hTarget );
    case CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE:
        return wine_dbg_sprintf( "{%#lx %lx CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE %lu {{%s}}}", filter->cbSize,
                                 filter->Flags, filter->Reserved, debugstr_w( filter->u.DeviceInstance.InstanceId ) );
    default:
        return wine_dbg_sprintf( "{%#lx %lx (unknown FilterType %d) %lu}", filter->cbSize, filter->Flags,
                                 filter->FilterType, filter->Reserved );
    }
}

#define CM_NOTIFY_CONTEXT_MAGIC 0xbeef4dad

struct cm_notify_context
{
    struct list entry;
    DWORD magic;
    HDEVNOTIFY notify;
    void *user_data;
    PCM_NOTIFY_CALLBACK callback;
    DWORD callback_thread;
    ULONG active_callbacks;
    BOOL unregistered;
    BOOL deferred_free;
};

static CRITICAL_SECTION notify_cs;
static CRITICAL_SECTION_DEBUG notify_cs_debug =
{
    0, 0, &notify_cs,
    { &notify_cs_debug.ProcessLocksList, &notify_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": notify_cs") }
};
static CRITICAL_SECTION notify_cs = { &notify_cs_debug, -1, 0, 0, 0, 0 };
static CONDITION_VARIABLE notify_cond = CONDITION_VARIABLE_INIT;
static struct list notify_list = LIST_INIT( notify_list );

static struct cm_notify_context *find_active_notify_locked( const void *handle )
{
    struct cm_notify_context *entry;

    LIST_FOR_EACH_ENTRY( entry, &notify_list, struct cm_notify_context, entry )
    {
        if (entry == handle && entry->magic == CM_NOTIFY_CONTEXT_MAGIC && !entry->unregistered)
            return entry;
    }
    return NULL;
}

CALLBACK DWORD devnotify_callback( HANDLE handle, DWORD flags, DEV_BROADCAST_HDR *header )
{
    struct cm_notify_context *ctx;
    PCM_NOTIFY_CALLBACK callback;
    void *user_data;
    DWORD prev_thread;
    CM_NOTIFY_EVENT_DATA *event_data;
    CM_NOTIFY_ACTION action;
    DWORD size, ret = 0;
    BOOL should_free = FALSE;

    TRACE( "(%p, %#lx, %p)\n", handle, flags, header );

    EnterCriticalSection( &notify_cs );
    if (!(ctx = find_active_notify_locked( handle )))
    {
        LeaveCriticalSection( &notify_cs );
        return 0;
    }
    ctx->active_callbacks++;
    prev_thread = ctx->callback_thread;
    ctx->callback_thread = GetCurrentThreadId();
    callback = ctx->callback;
    user_data = ctx->user_data;
    LeaveCriticalSection( &notify_cs );

    switch (flags)
    {
    case DBT_DEVICEARRIVAL:
        action = CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL;
        break;
    case DBT_DEVICEREMOVECOMPLETE:
        FIXME( "CM_NOTIFY_ACTION_DEVICEREMOVECOMPLETE not implemented\n" );
        action = CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL;
        break;
    case DBT_CUSTOMEVENT:
        action = CM_NOTIFY_ACTION_DEVICECUSTOMEVENT;
        break;
    default:
        FIXME( "Unexpected flags value: %#lx\n", flags );
        goto done;
    }

    switch (header->dbch_devicetype)
    {
    case DBT_DEVTYP_DEVICEINTERFACE:
    {
        const DEV_BROADCAST_DEVICEINTERFACE_W *iface = (DEV_BROADCAST_DEVICEINTERFACE_W *)header;
        UINT data_size = wcslen( iface->dbcc_name ) + 1;

        size = offsetof( CM_NOTIFY_EVENT_DATA, u.DeviceInterface.SymbolicLink[data_size] );
        if (!(event_data = calloc( 1, size ))) goto done;

        event_data->FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
        event_data->u.DeviceInterface.ClassGuid = iface->dbcc_classguid;
        memcpy( event_data->u.DeviceInterface.SymbolicLink, iface->dbcc_name, data_size * sizeof(WCHAR) );
        break;
    }
    case DBT_DEVTYP_HANDLE:
    {
        const DEV_BROADCAST_HANDLE *handle_ev = (DEV_BROADCAST_HANDLE *)header;
        UINT data_size = handle_ev->dbch_size - 2 * sizeof(WCHAR) - offsetof( DEV_BROADCAST_HANDLE, dbch_data );

        size = offsetof( CM_NOTIFY_EVENT_DATA, u.DeviceHandle.Data[data_size] );
        if (!(event_data = calloc( 1, size ))) goto done;

        event_data->FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE;
        event_data->u.DeviceHandle.EventGuid = handle_ev->dbch_eventguid;
        event_data->u.DeviceHandle.NameOffset = handle_ev->dbch_nameoffset;
        event_data->u.DeviceHandle.DataSize = data_size;
        memcpy( event_data->u.DeviceHandle.Data, handle_ev->dbch_data, data_size );
        break;
    }
    default:
        FIXME( "Unexpected devicetype value: %#lx\n", header->dbch_devicetype );
        goto done;
    }

    ret = callback( ctx, user_data, action, event_data, size );
    free( event_data );

done:
    EnterCriticalSection( &notify_cs );
    ctx->callback_thread = prev_thread;
    if (!--ctx->active_callbacks)
    {
        ctx->callback_thread = 0;
        if (ctx->deferred_free)
            should_free = TRUE;
        else if (ctx->unregistered)
            WakeAllConditionVariable( &notify_cond );
    }
    LeaveCriticalSection( &notify_cs );

    if (should_free) free( ctx );
    return ret;
}

static CONFIGRET create_notify_context( const CM_NOTIFY_FILTER *filter, HCMNOTIFICATION *notify_handle,
                                        PCM_NOTIFY_CALLBACK callback, void *user_data )
{
    union
    {
        DEV_BROADCAST_HDR header;
        DEV_BROADCAST_DEVICEINTERFACE_W iface;
        DEV_BROADCAST_HANDLE handle;
    } notify_filter = {0};
    struct cm_notify_context *ctx;
    static const GUID GUID_NULL;

    if (filter->Flags & ~(CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES | CM_NOTIFY_FILTER_FLAG_ALL_DEVICE_INSTANCES))
        return CR_INVALID_DATA;

    if ((filter->Flags & CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES) &&
        filter->FilterType != CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE)
        return CR_INVALID_DATA;

    if ((filter->Flags & CM_NOTIFY_FILTER_FLAG_ALL_DEVICE_INSTANCES) &&
        filter->FilterType != CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE)
        return CR_INVALID_DATA;

    switch (filter->FilterType)
    {
    case CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE:
        notify_filter.iface.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        if (filter->Flags & CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES)
        {
            if (!IsEqualGUID( &filter->u.DeviceInterface.ClassGuid, &GUID_NULL )) return CR_INVALID_DATA;
            notify_filter.iface.dbcc_size = offsetof( DEV_BROADCAST_DEVICEINTERFACE_W, dbcc_classguid );
        }
        else
        {
            notify_filter.iface.dbcc_size = offsetof( DEV_BROADCAST_DEVICEINTERFACE_W, dbcc_name );
            notify_filter.iface.dbcc_classguid = filter->u.DeviceInterface.ClassGuid;
        }
        break;
    case CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE:
        notify_filter.handle.dbch_devicetype = DBT_DEVTYP_HANDLE;
        notify_filter.handle.dbch_size = sizeof(notify_filter.handle);
        notify_filter.handle.dbch_handle = filter->u.DeviceHandle.hTarget;
        break;
    case CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE:
        if (filter->Flags & CM_NOTIFY_FILTER_FLAG_ALL_DEVICE_INSTANCES)
        {
            if (filter->u.DeviceInstance.InstanceId[0]) return CR_INVALID_DATA;
        }
        else
        {
            size_t len = wcsnlen( filter->u.DeviceInstance.InstanceId, MAX_DEVICE_ID_LEN );
            if (!len || len >= MAX_DEVICE_ID_LEN) return CR_INVALID_DATA;
        }
        FIXME( "CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE is not supported!\n" );
        return CR_CALL_NOT_IMPLEMENTED;
    default:
        return CR_INVALID_DATA;
    }

    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return CR_OUT_OF_MEMORY;

    ctx->magic = CM_NOTIFY_CONTEXT_MAGIC;
    ctx->user_data = user_data;
    ctx->callback = callback;

    EnterCriticalSection( &notify_cs );
    list_add_tail( &notify_list, &ctx->entry );
    LeaveCriticalSection( &notify_cs );

    if (!(ctx->notify = I_ScRegisterDeviceNotification( ctx, &notify_filter.header, devnotify_callback )))
    {
        DWORD err = GetLastError();
        EnterCriticalSection( &notify_cs );
        ctx->magic = 0;
        ctx->unregistered = TRUE;
        list_remove( &ctx->entry );
        LeaveCriticalSection( &notify_cs );
        free( ctx );
        switch (err)
        {
        case ERROR_NOT_ENOUGH_MEMORY: return CR_OUT_OF_MEMORY;
        case ERROR_INVALID_PARAMETER: return CR_INVALID_DATA;
        default: return CR_FAILURE;
        }
    }
    *notify_handle = ctx;
    return CR_SUCCESS;
}

/***********************************************************************
 *           CMP_Register_Notification (cfgmgr32.@)
 */
CONFIGRET WINAPI CMP_Register_Notification( CM_NOTIFY_FILTER *filter, void *context,
                                            PCM_NOTIFY_CALLBACK callback, const WCHAR *module,
                                            HCMNOTIFICATION *notify_context )
{
    TRACE( "(%s %p %p %s %p)\n", debugstr_CM_NOTIFY_FILTER( filter ), context, callback,
           debugstr_w( module ), notify_context );

    if (!notify_context) return CR_FAILURE;
    *notify_context = NULL;
    if (!filter || !callback || filter->cbSize != sizeof(*filter)) return CR_INVALID_DATA;

    return create_notify_context( filter, notify_context, callback, context );
}

/***********************************************************************
 *           CM_Register_Notification (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Register_Notification( CM_NOTIFY_FILTER *filter, void *context,
                                           PCM_NOTIFY_CALLBACK callback, HCMNOTIFICATION *notify_context )
{
    return CMP_Register_Notification( filter, context, callback, NULL, notify_context );
}

/***********************************************************************
 *           CM_Unregister_Notification (cfgmgr32.@)
 */
CONFIGRET WINAPI CM_Unregister_Notification( HCMNOTIFICATION notify )
{
    struct cm_notify_context *ctx;
    HDEVNOTIFY hdevnotify;
    DWORD probed_magic = 0;
    BOOL faulted = FALSE, should_free = TRUE;

    TRACE( "(%p)\n", notify );

    if (!notify) return CR_INVALID_DATA;

    __TRY
    {
        probed_magic = ((const volatile struct cm_notify_context *)notify)->magic;
    }
    __EXCEPT_PAGE_FAULT
    {
        faulted = TRUE;
    }
    __ENDTRY

    if (faulted) return CR_FAILURE;
    if (probed_magic != CM_NOTIFY_CONTEXT_MAGIC) return CR_INVALID_DATA;

    EnterCriticalSection( &notify_cs );
    if (!(ctx = find_active_notify_locked( notify )))
    {
        LeaveCriticalSection( &notify_cs );
        return CR_INVALID_DATA;
    }
    ctx->magic = 0;
    ctx->unregistered = TRUE;
    list_remove( &ctx->entry );
    hdevnotify = ctx->notify;
    LeaveCriticalSection( &notify_cs );

    I_ScUnregisterDeviceNotification( hdevnotify );

    EnterCriticalSection( &notify_cs );
    if (ctx->active_callbacks && ctx->callback_thread == GetCurrentThreadId())
    {
        ctx->deferred_free = TRUE;
        should_free = FALSE;
    }
    else
    {
        while (ctx->active_callbacks)
            SleepConditionVariableCS( &notify_cond, &notify_cs, INFINITE );
    }
    LeaveCriticalSection( &notify_cs );

    if (should_free) free( ctx );
    return CR_SUCCESS;
}
