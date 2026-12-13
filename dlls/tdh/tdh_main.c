/*
 * Trace Data Helper (tdh.dll)
 *
 * Copyright 2017 Austin English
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winternl.h"
#include "objbase.h"
#include "tdh.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tdh);

#define TDH_HANDLE_MAGIC  0x54444848u
#define TDH_FILTER_MAGIC  0x5444464cu

struct tdh_decoding_ctx
{
    DWORD magic;
    ULONGLONG param_values[TDH_CONTEXT_MAXIMUM];
    ULONG param_sizes[TDH_CONTEXT_MAXIMUM];
    BOOL param_set[TDH_CONTEXT_MAXIMUM];
    WCHAR *str_values[TDH_CONTEXT_MAXIMUM];
};

struct tdh_payload_predicate_copy
{
    WCHAR *field_name;
    USHORT compare_op;
    WCHAR *value;
};

struct tdh_payload_filter
{
    DWORD magic;
    GUID provider_guid;
    EVENT_DESCRIPTOR event_desc;
    BOOLEAN match_any;
    ULONG predicate_count;
    struct tdh_payload_predicate_copy *predicates;
};

static WCHAR *tdh_strdup( const WCHAR *s )
{
    SIZE_T len;
    WCHAR *copy;

    if (!s) return NULL;
    len = wcslen( s ) + 1;
    copy = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (copy) memcpy( copy, s, len * sizeof(WCHAR) );
    return copy;
}

static BOOL is_valid_decoding_handle( TDH_HANDLE handle )
{
    const struct tdh_decoding_ctx *ctx = (const struct tdh_decoding_ctx *)handle;
    return ctx && ctx->magic == TDH_HANDLE_MAGIC;
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "()\n" );
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv )
{
    TRACE( "(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv );
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

TDHSTATUS WINAPI TdhOpenDecodingHandle( PTDH_HANDLE handle )
{
    struct tdh_decoding_ctx *ctx;

    TRACE( "(%p)\n", handle );
    if (!handle) return ERROR_INVALID_PARAMETER;

    ctx = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx) );
    if (!ctx) return ERROR_OUTOFMEMORY;

    ctx->magic = TDH_HANDLE_MAGIC;
    *handle = (TDH_HANDLE)ctx;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhCloseDecodingHandle( TDH_HANDLE handle )
{
    struct tdh_decoding_ctx *ctx = (struct tdh_decoding_ctx *)handle;
    ULONG i;

    TRACE( "(%p)\n", handle );
    if (!is_valid_decoding_handle( handle ))
        return ERROR_INVALID_HANDLE;

    for (i = 0; i < TDH_CONTEXT_MAXIMUM; i++)
        HeapFree( GetProcessHeap(), 0, ctx->str_values[i] );
    ctx->magic = 0;
    HeapFree( GetProcessHeap(), 0, ctx );
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhSetDecodingParameter( TDH_HANDLE handle, PTDH_CONTEXT context )
{
    struct tdh_decoding_ctx *ctx = (struct tdh_decoding_ctx *)handle;
    TDH_CONTEXT_TYPE type;

    TRACE( "(%p, %p)\n", handle, context );
    if (!is_valid_decoding_handle( handle ))
        return ERROR_INVALID_HANDLE;
    if (!context || context->ParameterType >= TDH_CONTEXT_MAXIMUM)
        return ERROR_INVALID_PARAMETER;

    type = context->ParameterType;
    HeapFree( GetProcessHeap(), 0, ctx->str_values[type] );
    ctx->str_values[type] = NULL;

    if (type == TDH_CONTEXT_WPP_TMFFILE || type == TDH_CONTEXT_WPP_TMFSEARCHPATH || type == TDH_CONTEXT_PDB_PATH)
    {
        const WCHAR *str = (const WCHAR *)(ULONG_PTR)context->ParameterValue;
        if (!str) return ERROR_INVALID_PARAMETER;
        ctx->str_values[type] = tdh_strdup( str );
        if (!ctx->str_values[type]) return ERROR_OUTOFMEMORY;
        ctx->param_values[type] = (ULONGLONG)(ULONG_PTR)ctx->str_values[type];
    }
    else
    {
        ctx->param_values[type] = context->ParameterValue;
    }
    ctx->param_sizes[type] = context->ParameterSize;
    ctx->param_set[type] = TRUE;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhGetDecodingParameter( TDH_HANDLE handle, PTDH_CONTEXT context )
{
    struct tdh_decoding_ctx *ctx = (struct tdh_decoding_ctx *)handle;
    TDH_CONTEXT_TYPE type;

    TRACE( "(%p, %p)\n", handle, context );
    if (!is_valid_decoding_handle( handle ))
        return ERROR_INVALID_HANDLE;
    if (!context || context->ParameterType >= TDH_CONTEXT_MAXIMUM)
        return ERROR_INVALID_PARAMETER;

    type = context->ParameterType;
    if (!ctx->param_set[type])
        return ERROR_NOT_FOUND;

    context->ParameterValue = ctx->param_values[type];
    context->ParameterSize = ctx->param_sizes[type];
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhLoadManifest( LPWSTR manifest )
{
    TRACE( "(%s)\n", debugstr_w(manifest) );
    if (!manifest || !manifest[0])
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhUnloadManifest( LPWSTR manifest )
{
    TRACE( "(%s)\n", debugstr_w(manifest) );
    if (!manifest || !manifest[0])
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhLoadManifestFromBinary( LPWSTR binary )
{
    TRACE( "(%s)\n", debugstr_w(binary) );
    if (!binary || !binary[0])
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhLoadManifestFromMemory( const void *data, ULONG size )
{
    TRACE( "(%p, %lu)\n", data, size );
    if (!data || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhUnloadManifestFromMemory( const void *data, ULONG size )
{
    TRACE( "(%p, %lu)\n", data, size );
    if (!data || !size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhEnumerateProviders( PROVIDER_ENUMERATION_INFO *buffer, ULONG *buffer_size )
{
    TRACE( "(%p, %p)\n", buffer, buffer_size );

    if (!buffer_size) return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer) return ERROR_INVALID_PARAMETER;

    if (*buffer_size < offsetof(PROVIDER_ENUMERATION_INFO, TraceProviderInfoArray))
    {
        *buffer_size = offsetof(PROVIDER_ENUMERATION_INFO, TraceProviderInfoArray);
        return ERROR_INSUFFICIENT_BUFFER;
    }
    buffer->NumberOfProviders = 0;
    buffer->Reserved = 0;
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhEnumerateProvidersForDecodingSource( DECODING_SOURCE filter, PROVIDER_ENUMERATION_INFO *buffer,
                                                     ULONG buffer_size, ULONG *buffer_required )
{
    ULONG needed = offsetof(PROVIDER_ENUMERATION_INFO, TraceProviderInfoArray);

    TRACE( "(%u, %p, %lu, %p)\n", filter, buffer, buffer_size, buffer_required );

    if (filter >= DecodingSourceMax || !buffer_required)
        return ERROR_INVALID_PARAMETER;
    if (buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;

    *buffer_required = needed;
    if (buffer_size < needed || !buffer)
        return ERROR_INSUFFICIENT_BUFFER;

    buffer->NumberOfProviders = 0;
    buffer->Reserved = 0;
    return ERROR_SUCCESS;
}

ULONG WINAPI TdhEnumerateProviderFieldInformation( LPGUID guid, EVENT_FIELD_TYPE field_type,
                                                   PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size )
{
    ULONG needed = offsetof(PROVIDER_FIELD_INFOARRAY, FieldInfoArray);

    TRACE( "(%s, %u, %p, %p)\n", debugstr_guid(guid), field_type, buffer, buffer_size );

    if (!guid || field_type >= EventInformationMax || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;

    if (*buffer_size < needed)
    {
        *buffer_size = needed;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    buffer->NumberOfElements = 0;
    buffer->FieldType = field_type;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhQueryProviderFieldInformation( LPGUID guid, ULONGLONG field_value, EVENT_FIELD_TYPE field_type,
                                               PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size )
{
    TRACE( "(%s, %I64u, %u, %p, %p)\n", debugstr_guid(guid), field_value, field_type, buffer, buffer_size );

    if (!guid || field_type >= EventInformationMax || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;

    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhEnumerateRemoteWBEMProviders( const WCHAR *machine, PROVIDER_ENUMERATION_INFO *buffer,
                                              ULONG *buffer_size )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(machine), buffer, buffer_size );
    return TdhEnumerateProviders( buffer, buffer_size );
}

ULONG WINAPI TdhEnumerateRemoteWBEMProviderFieldInformation( const WCHAR *machine, LPGUID guid,
                                                             EVENT_FIELD_TYPE field_type,
                                                             PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size )
{
    TRACE( "(%s, %s, %u, %p, %p)\n", debugstr_w(machine), debugstr_guid(guid), field_type, buffer, buffer_size );
    return TdhEnumerateProviderFieldInformation( guid, field_type, buffer, buffer_size );
}

ULONG WINAPI TdhQueryRemoteWBEMProviderFieldInformation( const WCHAR *machine, LPGUID guid, ULONGLONG field_value,
                                                         EVENT_FIELD_TYPE field_type,
                                                         PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size )
{
    TRACE( "(%s, %s, %I64u, %u, %p, %p)\n", debugstr_w(machine), debugstr_guid(guid),
           field_value, field_type, buffer, buffer_size );
    return TdhQueryProviderFieldInformation( guid, field_value, field_type, buffer, buffer_size );
}

ULONG WINAPI TdhEnumerateManifestProviderEvents( LPGUID guid, PPROVIDER_EVENT_INFO buffer, ULONG *buffer_size )
{
    TRACE( "(%s, %p, %p)\n", debugstr_guid(guid), buffer, buffer_size );
    if (!guid || !buffer_size) return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhEnumerateProviderFilters( LPGUID guid, ULONG context_count, PTDH_CONTEXT context,
                                          ULONG *filter_count, PPROVIDER_FILTER_INFO **buffer, ULONG *buffer_size )
{
    TRACE( "(%s, %lu, %p, %p, %p, %p)\n", debugstr_guid(guid), context_count, context,
           filter_count, buffer, buffer_size );
    if (!guid || (context_count && !context) || !filter_count || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;
    *filter_count = 0;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhGetEventInformation( PEVENT_RECORD event, ULONG context_count, PTDH_CONTEXT context,
                                     PTRACE_EVENT_INFO buffer, ULONG *buffer_size )
{
    TRACE( "(%p, %lu, %p, %p, %p)\n", event, context_count, context, buffer, buffer_size );
    if (!event || (context_count && !context) || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhGetEventMapInformation( PEVENT_RECORD event, WCHAR *map_name,
                                        PEVENT_MAP_INFO buffer, ULONG *buffer_size )
{
    TRACE( "(%p, %s, %p, %p)\n", event, debugstr_w(map_name), buffer, buffer_size );
    if (!event || !map_name || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhGetManifestEventInformation( LPGUID guid, PEVENT_DESCRIPTOR desc,
                                             PTRACE_EVENT_INFO buffer, ULONG *buffer_size )
{
    TRACE( "(%s, %p, %p, %p)\n", debugstr_guid(guid), desc, buffer, buffer_size );
    if (!guid || !desc || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhGetAllEventsInformation( PEVENT_RECORD event, void *wbem_service, ULONG index,
                                         ULONG *count, PTRACE_EVENT_INFO **buffer, ULONG *buffer_size )
{
    TRACE( "(%p, %p, %lu, %p, %p, %p)\n", event, wbem_service, index, count, buffer, buffer_size );
    if (!event || !count || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhGetPropertySize( PEVENT_RECORD event, ULONG context_count, PTDH_CONTEXT context,
                                 ULONG prop_count, PPROPERTY_DATA_DESCRIPTOR prop_data, ULONG *prop_size )
{
    TRACE( "(%p, %lu, %p, %lu, %p, %p)\n", event, context_count, context, prop_count, prop_data, prop_size );
    if (!event || (context_count && !context) || !prop_count || !prop_data || !prop_size)
        return ERROR_INVALID_PARAMETER;
    *prop_size = 0;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhGetProperty( PEVENT_RECORD event, ULONG context_count, PTDH_CONTEXT context,
                             ULONG prop_count, PPROPERTY_DATA_DESCRIPTOR prop_data,
                             ULONG buffer_size, BYTE *buffer )
{
    TRACE( "(%p, %lu, %p, %lu, %p, %lu, %p)\n", event, context_count, context,
           prop_count, prop_data, buffer_size, buffer );
    if (!event || (context_count && !context) || !prop_count || !prop_data || (buffer_size && !buffer))
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhGetPropertyOffsetAndSize( PEVENT_RECORD event, ULONG context_count, PTDH_CONTEXT context,
                                          ULONG prop_count, PPROPERTY_DATA_DESCRIPTOR prop_data, void *offset_and_size )
{
    TRACE( "(%p, %lu, %p, %lu, %p, %p)\n", event, context_count, context, prop_count, prop_data, offset_and_size );
    if (!event || (context_count && !context) || !prop_count || !prop_data || !offset_and_size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI TdhFormatProperty( PTRACE_EVENT_INFO event_info, PEVENT_MAP_INFO map_info, ULONG pointer_size,
                                USHORT in_type, USHORT out_type, USHORT prop_length, USHORT user_data_length,
                                BYTE *user_data, ULONG *buffer_size, WCHAR *buffer, USHORT *user_data_consumed )
{
    WCHAR tmp[128];
    const WCHAR *src = tmp;
    SIZE_T char_len;
    ULONG needed;
    USHORT consumed = 0;

    TRACE( "(%p, %p, %lu, %u, %u, %u, %u, %p, %p, %p, %p)\n",
           event_info, map_info, pointer_size, in_type, out_type, prop_length,
           user_data_length, user_data, buffer_size, buffer, user_data_consumed );

    if (!buffer_size || !user_data_consumed || (user_data_length && !user_data))
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;

    tmp[0] = 0;
    switch (in_type)
    {
    case TDH_INTYPE_NULL:
        consumed = 0;
        break;
    case TDH_INTYPE_UNICODESTRING:
        if (!user_data || user_data_length < sizeof(WCHAR))
            return ERROR_EVT_INVALID_EVENT_DATA;
        src = (const WCHAR *)user_data;
        if (prop_length)
        {
            SIZE_T max_chars = min( prop_length, user_data_length ) / sizeof(WCHAR);
            char_len = wcsnlen( src, max_chars );
            consumed = (USHORT)min( prop_length, user_data_length );
        }
        else
        {
            SIZE_T max_chars = user_data_length / sizeof(WCHAR);
            char_len = wcsnlen( src, max_chars );
            consumed = (USHORT)((char_len < max_chars ? char_len + 1 : char_len) * sizeof(WCHAR));
        }
        needed = (ULONG)((char_len + 1) * sizeof(WCHAR));
        *user_data_consumed = consumed;
        if (*buffer_size < needed)
        {
            *buffer_size = needed;
            return ERROR_INSUFFICIENT_BUFFER;
        }
        memcpy( buffer, src, char_len * sizeof(WCHAR) );
        buffer[char_len] = 0;
        *buffer_size = needed;
        return ERROR_SUCCESS;
    case TDH_INTYPE_INT8:
        if (user_data_length < 1) return ERROR_EVT_INVALID_EVENT_DATA;
        swprintf( tmp, ARRAY_SIZE(tmp), L"%d", (int)(signed char)user_data[0] );
        consumed = 1;
        break;
    case TDH_INTYPE_UINT8:
        if (user_data_length < 1) return ERROR_EVT_INVALID_EVENT_DATA;
        swprintf( tmp, ARRAY_SIZE(tmp), L"%u", (unsigned)user_data[0] );
        consumed = 1;
        break;
    case TDH_INTYPE_INT16:
    {
        SHORT v;
        if (user_data_length < 2) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, sizeof(v) );
        swprintf( tmp, ARRAY_SIZE(tmp), L"%d", (int)v );
        consumed = 2;
        break;
    }
    case TDH_INTYPE_UINT16:
    {
        USHORT v;
        if (user_data_length < 2) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, sizeof(v) );
        swprintf( tmp, ARRAY_SIZE(tmp), L"%u", (unsigned)v );
        consumed = 2;
        break;
    }
    case TDH_INTYPE_INT32:
    {
        LONG v;
        if (user_data_length < 4) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, sizeof(v) );
        swprintf( tmp, ARRAY_SIZE(tmp), L"%ld", v );
        consumed = 4;
        break;
    }
    case TDH_INTYPE_UINT32:
    case TDH_INTYPE_HEXINT32:
    {
        ULONG v;
        if (user_data_length < 4) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, sizeof(v) );
        swprintf( tmp, ARRAY_SIZE(tmp),
                  (in_type == TDH_INTYPE_HEXINT32 || out_type == TDH_OUTTYPE_HEXINT32) ? L"0x%lx" : L"%lu", v );
        consumed = 4;
        break;
    }
    case TDH_INTYPE_INT64:
    {
        LONGLONG v;
        if (user_data_length < 8) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, sizeof(v) );
        swprintf( tmp, ARRAY_SIZE(tmp), L"%I64d", v );
        consumed = 8;
        break;
    }
    case TDH_INTYPE_UINT64:
    case TDH_INTYPE_HEXINT64:
    {
        ULONGLONG v;
        if (user_data_length < 8) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, sizeof(v) );
        swprintf( tmp, ARRAY_SIZE(tmp),
                  (in_type == TDH_INTYPE_HEXINT64 || out_type == TDH_OUTTYPE_HEXINT64) ? L"0x%I64x" : L"%I64u", v );
        consumed = 8;
        break;
    }
    case TDH_INTYPE_BOOLEAN:
    {
        ULONG v = 0;
        USHORT sz = prop_length ? prop_length : 4;
        if (sz > 4) sz = 4;
        if (user_data_length < sz) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, sz );
        wcscpy( tmp, v ? L"true" : L"false" );
        consumed = sz;
        break;
    }
    case TDH_INTYPE_GUID:
    {
        GUID g;
        if (user_data_length < sizeof(GUID)) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &g, user_data, sizeof(g) );
        swprintf( tmp, ARRAY_SIZE(tmp), L"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
                  (unsigned)g.Data1, (unsigned)g.Data2, (unsigned)g.Data3,
                  g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
                  g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7] );
        consumed = sizeof(GUID);
        break;
    }
    case TDH_INTYPE_POINTER:
    case TDH_INTYPE_SIZET:
    {
        ULONG psz = pointer_size ? pointer_size : sizeof(void *);
        ULONGLONG v = 0;
        if (psz != 4 && psz != 8) return ERROR_INVALID_PARAMETER;
        if (user_data_length < psz) return ERROR_EVT_INVALID_EVENT_DATA;
        memcpy( &v, user_data, psz );
        swprintf( tmp, ARRAY_SIZE(tmp), L"0x%I64x", v );
        consumed = (USHORT)psz;
        break;
    }
    default:
        return ERROR_NOT_SUPPORTED;
    }

    char_len = wcslen( tmp );
    needed = (ULONG)((char_len + 1) * sizeof(WCHAR));
    *user_data_consumed = consumed;
    if (*buffer_size < needed)
    {
        *buffer_size = needed;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    memcpy( buffer, tmp, needed );
    *buffer_size = needed;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhGetWppProperty( TDH_HANDLE handle, PEVENT_RECORD event, WCHAR *prop_name,
                                    ULONG *buffer_size, BYTE *buffer )
{
    TRACE( "(%p, %p, %s, %p, %p)\n", handle, event, debugstr_w(prop_name), buffer_size, buffer );
    if (!is_valid_decoding_handle( handle ))
        return ERROR_INVALID_HANDLE;
    if (!event || !prop_name || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

TDHSTATUS WINAPI TdhGetWppMessage( TDH_HANDLE handle, PEVENT_RECORD event, ULONG *buffer_size, BYTE *buffer )
{
    TRACE( "(%p, %p, %p, %p)\n", handle, event, buffer_size, buffer );
    if (!is_valid_decoding_handle( handle ))
        return ERROR_INVALID_HANDLE;
    if (!event || !buffer_size)
        return ERROR_INVALID_PARAMETER;
    if (*buffer_size && !buffer)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

TDHSTATUS WINAPI TdhCreatePayloadFilter( const GUID *provider_guid, const EVENT_DESCRIPTOR *event_desc,
                                         BOOLEAN match_any, ULONG predicate_count,
                                         PPAYLOAD_FILTER_PREDICATE predicates, void **payload_filter )
{
    struct tdh_payload_filter *f;
    ULONG i;

    TRACE( "(%s, %p, %u, %lu, %p, %p)\n", debugstr_guid(provider_guid), event_desc,
           match_any, predicate_count, predicates, payload_filter );

    if (!provider_guid || !event_desc || !predicate_count || !predicates || !payload_filter)
        return ERROR_INVALID_PARAMETER;

    f = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*f) );
    if (!f) return ERROR_OUTOFMEMORY;

    f->predicates = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, predicate_count * sizeof(*f->predicates) );
    if (!f->predicates)
    {
        HeapFree( GetProcessHeap(), 0, f );
        return ERROR_OUTOFMEMORY;
    }

    for (i = 0; i < predicate_count; i++)
    {
        if (!predicates[i].FieldName || !predicates[i].Value)
        {
            while (i--)
            {
                HeapFree( GetProcessHeap(), 0, f->predicates[i].field_name );
                HeapFree( GetProcessHeap(), 0, f->predicates[i].value );
            }
            HeapFree( GetProcessHeap(), 0, f->predicates );
            HeapFree( GetProcessHeap(), 0, f );
            return ERROR_INVALID_PARAMETER;
        }
        f->predicates[i].field_name = tdh_strdup( predicates[i].FieldName );
        f->predicates[i].compare_op = predicates[i].CompareOp;
        f->predicates[i].value = tdh_strdup( predicates[i].Value );
        if (!f->predicates[i].field_name || !f->predicates[i].value)
        {
            ULONG j;
            for (j = 0; j <= i; j++)
            {
                HeapFree( GetProcessHeap(), 0, f->predicates[j].field_name );
                HeapFree( GetProcessHeap(), 0, f->predicates[j].value );
            }
            HeapFree( GetProcessHeap(), 0, f->predicates );
            HeapFree( GetProcessHeap(), 0, f );
            return ERROR_OUTOFMEMORY;
        }
    }

    f->magic = TDH_FILTER_MAGIC;
    f->provider_guid = *provider_guid;
    f->event_desc = *event_desc;
    f->match_any = match_any;
    f->predicate_count = predicate_count;
    *payload_filter = f;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhDeletePayloadFilter( void **payload_filter )
{
    struct tdh_payload_filter *f;
    ULONG i;

    TRACE( "(%p)\n", payload_filter );
    if (!payload_filter || !*payload_filter)
        return ERROR_INVALID_PARAMETER;

    f = (struct tdh_payload_filter *)*payload_filter;
    if (f->magic != TDH_FILTER_MAGIC)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < f->predicate_count; i++)
    {
        HeapFree( GetProcessHeap(), 0, f->predicates[i].field_name );
        HeapFree( GetProcessHeap(), 0, f->predicates[i].value );
    }
    HeapFree( GetProcessHeap(), 0, f->predicates );
    f->magic = 0;
    HeapFree( GetProcessHeap(), 0, f );
    *payload_filter = NULL;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhAggregatePayloadFilters( ULONG filter_count, void **filter_ptrs,
                                             BOOLEAN *match_all_flags, PEVENT_FILTER_DESCRIPTOR filter_desc )
{
    ULONG i;
    BYTE *buf;
    ULONG size;

    TRACE( "(%lu, %p, %p, %p)\n", filter_count, filter_ptrs, match_all_flags, filter_desc );
    if (!filter_count || !filter_ptrs || !filter_desc)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < filter_count; i++)
    {
        const struct tdh_payload_filter *f = (const struct tdh_payload_filter *)filter_ptrs[i];
        if (!f || f->magic != TDH_FILTER_MAGIC)
            return ERROR_INVALID_PARAMETER;
    }

    /* Clean-room serialized payload filter blob */
    size = 0x50;
    buf = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, size );
    if (!buf) return ERROR_OUTOFMEMORY;

    filter_desc->Ptr = (ULONGLONG)(ULONG_PTR)buf;
    filter_desc->Size = size;
    filter_desc->Type = EVENT_FILTER_TYPE_PAYLOAD;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhCleanupPayloadEventFilterDescriptor( PEVENT_FILTER_DESCRIPTOR filter_desc )
{
    TRACE( "(%p)\n", filter_desc );
    if (!filter_desc)
        return ERROR_INVALID_PARAMETER;

    if (filter_desc->Ptr)
    {
        HeapFree( GetProcessHeap(), 0, (void *)(ULONG_PTR)filter_desc->Ptr );
        filter_desc->Ptr = 0;
    }
    filter_desc->Size = 0;
    filter_desc->Type = 0;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhApplyPayloadFilter( PEVENT_DESCRIPTOR event_desc, ULONG context_count, PTDH_CONTEXT context,
                                        BYTE *event_data, ULONG event_data_len,
                                        PEVENT_FILTER_DESCRIPTOR filter_desc, BOOLEAN *filter_match )
{
    TRACE( "(%p, %lu, %p, %p, %lu, %p, %p)\n", event_desc, context_count, context,
           event_data, event_data_len, filter_desc, filter_match );

    if (!event_desc || (context_count && !context) || !filter_desc || !filter_match)
        return ERROR_INVALID_PARAMETER;
    if (event_data_len && !event_data)
        return ERROR_INVALID_PARAMETER;

    *filter_match = FALSE;
    return ERROR_SUCCESS;
}

TDHSTATUS WINAPI TdhValidatePayloadFilter( const GUID *provider_guid, void *filter_data, ULONG filter_data_size )
{
    TRACE( "(%s, %p, %lu)\n", debugstr_guid(provider_guid), filter_data, filter_data_size );

    if (!provider_guid || !filter_data || filter_data_size < 0x50 || filter_data_size > 0x1000)
        return ERROR_INVALID_PARAMETER;

    return ERROR_SUCCESS;
}
