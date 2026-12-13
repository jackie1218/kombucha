/*
 * NtDll Registry Transaction (RXact) functions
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winnt.h"
#include "winternl.h"
#include "ntdll_misc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(reg);

#define RXACT_OPERATION_DELETE 1
#define RXACT_OPERATION_SET    2

typedef struct _RXACT_ACTION
{
    struct _RXACT_ACTION *next;
    ULONG operation;
    UNICODE_STRING subkey;
    UNICODE_STRING attr_name;
    ULONG value_type;
    PVOID value_data;
    ULONG value_length;
} RXACT_ACTION;

typedef struct _RXACT_CONTEXT
{
    HANDLE root_dir;
    HANDLE rxact_key;
    BOOLEAN handles_valid;
    BOOLEAN active;
    RXACT_ACTION *head;
    RXACT_ACTION *tail;
} RXACT_CONTEXT, *PRXACT_CONTEXT;

static void rxact_free_actions( PRXACT_CONTEXT ctx )
{
    RXACT_ACTION *act, *next;

    for (act = ctx->head; act; act = next)
    {
        next = act->next;
        RtlFreeHeap( GetProcessHeap(), 0, act->subkey.Buffer );
        RtlFreeHeap( GetProcessHeap(), 0, act->attr_name.Buffer );
        RtlFreeHeap( GetProcessHeap(), 0, act->value_data );
        RtlFreeHeap( GetProcessHeap(), 0, act );
    }
    ctx->head = NULL;
    ctx->tail = NULL;
}

static NTSTATUS rxact_copy_ustr( UNICODE_STRING *dst, const UNICODE_STRING *src )
{
    dst->Length = 0;
    dst->MaximumLength = 0;
    dst->Buffer = NULL;
    if (!src || !src->Length || !src->Buffer) return STATUS_SUCCESS;

    dst->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, src->Length + sizeof(WCHAR) );
    if (!dst->Buffer) return STATUS_NO_MEMORY;
    memcpy( dst->Buffer, src->Buffer, src->Length );
    dst->Buffer[src->Length / sizeof(WCHAR)] = 0;
    dst->Length = src->Length;
    dst->MaximumLength = src->Length + sizeof(WCHAR);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlInitializeRXact   (NTDLL.@)
 */
NTSTATUS WINAPI RtlInitializeRXact( HANDLE root_dir, BOOLEAN create, PRXACT_CONTEXT *context )
{
    PRXACT_CONTEXT ctx;

    TRACE( "(%p, %u, %p)\n", root_dir, create, context );

    if (!context) return STATUS_INVALID_PARAMETER;
    *context = NULL;

    ctx = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx) );
    if (!ctx) return STATUS_NO_MEMORY;

    ctx->root_dir = root_dir;
    ctx->handles_valid = TRUE;
    ctx->active = FALSE;
    *context = ctx;
    return create ? STATUS_RXACT_STATE_CREATED : STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlStartRXact   (NTDLL.@)
 */
NTSTATUS WINAPI RtlStartRXact( PRXACT_CONTEXT context )
{
    TRACE( "(%p)\n", context );

    if (!context) return STATUS_INVALID_PARAMETER;
    if (context->active) return STATUS_RXACT_INVALID_STATE;
    context->active = TRUE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlAbortRXact   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAbortRXact( PRXACT_CONTEXT context )
{
    TRACE( "(%p)\n", context );

    if (!context) return STATUS_INVALID_PARAMETER;
    if (!context->active) return STATUS_RXACT_INVALID_STATE;
    rxact_free_actions( context );
    context->active = FALSE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlAddAttributeActionToRXact   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddAttributeActionToRXact( PRXACT_CONTEXT context, ULONG operation,
                                              PUNICODE_STRING subkey, HANDLE key_handle,
                                              PUNICODE_STRING attr_name, ULONG value_type,
                                              PVOID value_data, ULONG value_length )
{
    RXACT_ACTION *act;
    NTSTATUS status;

    TRACE( "(%p, %lu, %s, %p, %s, %lu, %p, %lu)\n", context, operation,
           debugstr_us(subkey), key_handle, debugstr_us(attr_name),
           value_type, value_data, value_length );

    if (!context || !subkey) return STATUS_INVALID_PARAMETER;
    if (operation != RXACT_OPERATION_DELETE && operation != RXACT_OPERATION_SET)
        return STATUS_INVALID_PARAMETER;
    if (!context->active) return STATUS_RXACT_INVALID_STATE;

    act = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*act) );
    if (!act) return STATUS_NO_MEMORY;

    act->operation = operation;
    act->value_type = value_type;
    act->value_length = value_length;

    if ((status = rxact_copy_ustr( &act->subkey, subkey )) ||
        (status = rxact_copy_ustr( &act->attr_name, attr_name )))
    {
        RtlFreeHeap( GetProcessHeap(), 0, act->subkey.Buffer );
        RtlFreeHeap( GetProcessHeap(), 0, act->attr_name.Buffer );
        RtlFreeHeap( GetProcessHeap(), 0, act );
        return status;
    }

    if (value_data && value_length)
    {
        act->value_data = RtlAllocateHeap( GetProcessHeap(), 0, value_length );
        if (!act->value_data)
        {
            RtlFreeHeap( GetProcessHeap(), 0, act->subkey.Buffer );
            RtlFreeHeap( GetProcessHeap(), 0, act->attr_name.Buffer );
            RtlFreeHeap( GetProcessHeap(), 0, act );
            return STATUS_NO_MEMORY;
        }
        memcpy( act->value_data, value_data, value_length );
    }

    if (context->tail) context->tail->next = act;
    else context->head = act;
    context->tail = act;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlAddActionToRXact   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddActionToRXact( PRXACT_CONTEXT context, ULONG operation,
                                     PUNICODE_STRING subkey, ULONG value_type,
                                     PVOID value_data, ULONG value_length )
{
    static const WCHAR empty[] = L"";
    UNICODE_STRING empty_attr = { 0, sizeof(empty), (WCHAR *)empty };

    return RtlAddAttributeActionToRXact( context, operation, subkey, NULL,
                                         &empty_attr, value_type, value_data, value_length );
}

static NTSTATUS rxact_apply_internal( PRXACT_CONTEXT context, BOOLEAN flush )
{
    RXACT_ACTION *act;
    NTSTATUS status = STATUS_SUCCESS;

    if (!context) return STATUS_INVALID_PARAMETER;
    if (!context->active) return STATUS_RXACT_INVALID_STATE;

    for (act = context->head; act; act = act->next)
    {
        OBJECT_ATTRIBUTES attr;
        HANDLE key = NULL;

        InitializeObjectAttributes( &attr, &act->subkey, OBJ_CASE_INSENSITIVE, context->root_dir, NULL );
        if (act->operation == RXACT_OPERATION_SET)
        {
            status = NtCreateKey( &key, KEY_SET_VALUE | KEY_CREATE_SUB_KEY, &attr, 0, NULL, 0, NULL );
            if (!status)
            {
                if (act->value_data || act->attr_name.Length)
                    status = NtSetValueKey( key, &act->attr_name, 0, act->value_type,
                                            act->value_data, act->value_length );
                if (!status && flush) NtFlushKey( key );
                NtClose( key );
            }
        }
        else if (act->operation == RXACT_OPERATION_DELETE)
        {
            status = NtOpenKey( &key, DELETE | KEY_SET_VALUE, &attr );
            if (!status)
            {
                if (act->attr_name.Length)
                    status = NtDeleteValueKey( key, &act->attr_name );
                else
                    status = NtDeleteKey( key );
                NtClose( key );
            }
            else if (status == STATUS_OBJECT_NAME_NOT_FOUND)
            {
                status = STATUS_SUCCESS;
            }
        }
        if (status) break;
    }

    rxact_free_actions( context );
    context->active = FALSE;
    return status;
}

/***********************************************************************
 *      RtlApplyRXact   (NTDLL.@)
 */
NTSTATUS WINAPI RtlApplyRXact( PRXACT_CONTEXT context )
{
    TRACE( "(%p)\n", context );
    return rxact_apply_internal( context, TRUE );
}

/***********************************************************************
 *      RtlApplyRXactNoFlush   (NTDLL.@)
 */
NTSTATUS WINAPI RtlApplyRXactNoFlush( PRXACT_CONTEXT context )
{
    TRACE( "(%p)\n", context );
    return rxact_apply_internal( context, FALSE );
}
