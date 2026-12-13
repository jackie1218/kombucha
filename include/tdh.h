/*
 * Copyright (C) 2025 Paul Gofman for CodeWeavers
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

#ifndef __WINE_TDH_H
#define __WINE_TDH_H

#include <evntprov.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef EVENT_FILTER_TYPE_PAYLOAD
#define EVENT_FILTER_TYPE_PAYLOAD 0x80000100
#endif

#ifndef _EVENT_RECORD_DEFINED
#define _EVENT_RECORD_DEFINED
typedef struct _EVENT_HEADER
{
    USHORT Size;
    USHORT HeaderType;
    USHORT Flags;
    USHORT EventProperty;
    ULONG ThreadId;
    ULONG ProcessId;
    LARGE_INTEGER TimeStamp;
    GUID ProviderId;
    EVENT_DESCRIPTOR EventDescriptor;
    union
    {
        struct
        {
            ULONG KernelTime;
            ULONG UserTime;
        } DUMMYSTRUCTNAME;
        ULONG64 ProcessorTime;
    } DUMMYUNIONNAME;
    GUID ActivityId;
} EVENT_HEADER, *PEVENT_HEADER;

typedef struct _ETW_BUFFER_CONTEXT
{
    union
    {
        struct
        {
            UCHAR ProcessorNumber;
            UCHAR Alignment;
        } DUMMYSTRUCTNAME;
        USHORT ProcessorIndex;
    } DUMMYUNIONNAME;
    USHORT LoggerId;
} ETW_BUFFER_CONTEXT, *PETW_BUFFER_CONTEXT;

typedef struct _EVENT_RECORD
{
    EVENT_HEADER EventHeader;
    ETW_BUFFER_CONTEXT BufferContext;
    USHORT ExtendedDataCount;
    USHORT UserDataLength;
    void *ExtendedData;
    void *UserData;
    void *UserContext;
} EVENT_RECORD, *PEVENT_RECORD;
#endif

typedef ULONG TDHSTATUS;
typedef HANDLE TDH_HANDLE, *PTDH_HANDLE;

typedef enum _DECODING_SOURCE
{
    DecodingSourceXMLFile,
    DecodingSourceWbem,
    DecodingSourceWPP,
    DecodingSourceTlg,
    DecodingSourceMax
} DECODING_SOURCE;

typedef enum _TDH_CONTEXT_TYPE
{
    TDH_CONTEXT_WPP_TMFFILE,
    TDH_CONTEXT_WPP_TMFSEARCHPATH,
    TDH_CONTEXT_WPP_GMT,
    TDH_CONTEXT_POINTERSIZE,
    TDH_CONTEXT_PDB_PATH,
    TDH_CONTEXT_MAXIMUM
} TDH_CONTEXT_TYPE;

typedef struct _TDH_CONTEXT
{
    ULONGLONG ParameterValue;
    TDH_CONTEXT_TYPE ParameterType;
    ULONG ParameterSize;
} TDH_CONTEXT, *PTDH_CONTEXT;

typedef enum _EVENT_FIELD_TYPE
{
    EventKeywordInformation = 0,
    EventLevelInformation,
    EventChannelInformation,
    EventTaskInformation,
    EventOpcodeInformation,
    EventInformationMax
} EVENT_FIELD_TYPE;

typedef enum _TDH_IN_TYPE
{
    TDH_INTYPE_NULL,
    TDH_INTYPE_UNICODESTRING,
    TDH_INTYPE_ANSISTRING,
    TDH_INTYPE_INT8,
    TDH_INTYPE_UINT8,
    TDH_INTYPE_INT16,
    TDH_INTYPE_UINT16,
    TDH_INTYPE_INT32,
    TDH_INTYPE_UINT32,
    TDH_INTYPE_INT64,
    TDH_INTYPE_UINT64,
    TDH_INTYPE_FLOAT,
    TDH_INTYPE_DOUBLE,
    TDH_INTYPE_BOOLEAN,
    TDH_INTYPE_BINARY,
    TDH_INTYPE_GUID,
    TDH_INTYPE_POINTER,
    TDH_INTYPE_FILETIME,
    TDH_INTYPE_SYSTEMTIME,
    TDH_INTYPE_SID,
    TDH_INTYPE_HEXINT32,
    TDH_INTYPE_HEXINT64,
    TDH_INTYPE_COUNTEDSTRING = 300,
    TDH_INTYPE_COUNTEDANSISTRING,
    TDH_INTYPE_REVERSEDCOUNTEDSTRING,
    TDH_INTYPE_REVERSEDCOUNTEDANSISTRING,
    TDH_INTYPE_NONNULLTERMINATEDSTRING,
    TDH_INTYPE_NONNULLTERMINATEDANSISTRING,
    TDH_INTYPE_UNICODECHAR,
    TDH_INTYPE_ANSICHAR,
    TDH_INTYPE_SIZET,
    TDH_INTYPE_HEXDUMP,
    TDH_INTYPE_WBEMSID
} TDH_IN_TYPE;

typedef enum _TDH_OUT_TYPE
{
    TDH_OUTTYPE_NULL,
    TDH_OUTTYPE_STRING,
    TDH_OUTTYPE_DATETIME,
    TDH_OUTTYPE_BYTE,
    TDH_OUTTYPE_UNSIGNEDBYTE,
    TDH_OUTTYPE_SHORT,
    TDH_OUTTYPE_UNSIGNEDSHORT,
    TDH_OUTTYPE_INT,
    TDH_OUTTYPE_UNSIGNEDINT,
    TDH_OUTTYPE_LONG,
    TDH_OUTTYPE_UNSIGNEDLONG,
    TDH_OUTTYPE_FLOAT,
    TDH_OUTTYPE_DOUBLE,
    TDH_OUTTYPE_BOOLEAN,
    TDH_OUTTYPE_GUID,
    TDH_OUTTYPE_HEXBINARY,
    TDH_OUTTYPE_HEXINT8,
    TDH_OUTTYPE_HEXINT16,
    TDH_OUTTYPE_HEXINT32,
    TDH_OUTTYPE_HEXINT64,
    TDH_OUTTYPE_PID,
    TDH_OUTTYPE_TID,
    TDH_OUTTYPE_PORT,
    TDH_OUTTYPE_IPV4,
    TDH_OUTTYPE_IPV6,
    TDH_OUTTYPE_SOCKETADDRESS,
    TDH_OUTTYPE_CIMDATETIME,
    TDH_OUTTYPE_ETWTIME,
    TDH_OUTTYPE_XML,
    TDH_OUTTYPE_ERRORCODE,
    TDH_OUTTYPE_WIN32ERROR,
    TDH_OUTTYPE_NTSTATUS,
    TDH_OUTTYPE_HRESULT,
    TDH_OUTTYPE_CULTURE_INSENSITIVE_DATETIME,
    TDH_OUTTYPE_JSON,
    TDH_OUTTYPE_UTF8,
    TDH_OUTTYPE_PKCS7_WITH_TYPE_INFO,
    TDH_OUTTYPE_CODE_POINTER,
    TDH_OUTTYPE_DATETIME_UTC
} TDH_OUT_TYPE;

typedef struct _TRACE_PROVIDER_INFO
{
    GUID ProviderGuid;
    ULONG SchemaSource;
    ULONG ProviderNameOffset;
} TRACE_PROVIDER_INFO;

typedef struct _PROVIDER_ENUMERATION_INFO
{
    ULONG NumberOfProviders;
    ULONG Reserved;
    TRACE_PROVIDER_INFO TraceProviderInfoArray[ANYSIZE_ARRAY];
} PROVIDER_ENUMERATION_INFO, *PPROVIDER_ENUMERATION_INFO;

typedef struct _PROVIDER_FIELD_INFO
{
    ULONG NameOffset;
    ULONG DescriptionOffset;
    ULONGLONG Value;
} PROVIDER_FIELD_INFO, *PPROVIDER_FIELD_INFO;

typedef struct _PROVIDER_FIELD_INFOARRAY
{
    ULONG NumberOfElements;
    EVENT_FIELD_TYPE FieldType;
    PROVIDER_FIELD_INFO FieldInfoArray[ANYSIZE_ARRAY];
} PROVIDER_FIELD_INFOARRAY, *PPROVIDER_FIELD_INFOARRAY;

typedef struct _PROVIDER_EVENT_INFO
{
    ULONG NumberOfEvents;
    ULONG Reserved;
    EVENT_DESCRIPTOR EventDescriptorsArray[ANYSIZE_ARRAY];
} PROVIDER_EVENT_INFO, *PPROVIDER_EVENT_INFO;

typedef struct _EVENT_PROPERTY_INFO
{
    ULONG Flags;
    ULONG NameOffset;
    union
    {
        struct
        {
            USHORT InType;
            USHORT OutType;
            ULONG MapNameOffset;
        } nonStructType;
        struct
        {
            USHORT StructStartIndex;
            USHORT NumOfStructMembers;
            ULONG padding;
        } structType;
    } DUMMYUNIONNAME;
    union
    {
        USHORT count;
        USHORT countPropertyIndex;
    } DUMMYUNIONNAME2;
    union
    {
        USHORT length;
        USHORT lengthPropertyIndex;
    } DUMMYUNIONNAME3;
    ULONG Reserved;
} EVENT_PROPERTY_INFO, *PEVENT_PROPERTY_INFO;

typedef struct _TRACE_EVENT_INFO
{
    GUID ProviderGuid;
    GUID EventGuid;
    EVENT_DESCRIPTOR EventDescriptor;
    DECODING_SOURCE DecodingSource;
    ULONG ProviderNameOffset;
    ULONG LevelNameOffset;
    ULONG ChannelNameOffset;
    ULONG KeywordsNameOffset;
    ULONG TaskNameOffset;
    ULONG OpcodeNameOffset;
    ULONG EventMessageOffset;
    ULONG ProviderMessageOffset;
    ULONG BinaryXMLOffset;
    ULONG BinaryXMLSize;
    ULONG ActivityIDNameOffset;
    ULONG RelatedActivityIDNameOffset;
    ULONG PropertyCount;
    ULONG TopLevelPropertyCount;
    ULONG Flags;
    EVENT_PROPERTY_INFO EventPropertyInfoArray[ANYSIZE_ARRAY];
} TRACE_EVENT_INFO, *PTRACE_EVENT_INFO;

typedef struct _EVENT_MAP_ENTRY
{
    ULONG OutputOffset;
    union
    {
        ULONG Value;
        ULONG InputOffset;
    } DUMMYUNIONNAME;
} EVENT_MAP_ENTRY, *PEVENT_MAP_ENTRY;

typedef struct _EVENT_MAP_INFO
{
    ULONG NameOffset;
    ULONG Flag;
    ULONG EntryCount;
    union
    {
        ULONG MapEntryValueType;
        ULONG FormatStringOffset;
    } DUMMYUNIONNAME;
    EVENT_MAP_ENTRY MapEntryArray[ANYSIZE_ARRAY];
} EVENT_MAP_INFO, *PEVENT_MAP_INFO;

typedef struct _PROPERTY_DATA_DESCRIPTOR
{
    ULONGLONG PropertyName;
    ULONG ArrayIndex;
    ULONG Reserved;
} PROPERTY_DATA_DESCRIPTOR, *PPROPERTY_DATA_DESCRIPTOR;

typedef struct _PROVIDER_FILTER_INFO
{
    UCHAR Id;
    UCHAR Version;
    ULONG MessageOffset;
    ULONG Reserved;
    ULONG PropertyCount;
    EVENT_PROPERTY_INFO EventPropertyInfoArray[ANYSIZE_ARRAY];
} PROVIDER_FILTER_INFO, *PPROVIDER_FILTER_INFO;

typedef struct _PAYLOAD_FILTER_PREDICATE
{
    LPWSTR FieldName;
    USHORT CompareOp;
    LPWSTR Value;
} PAYLOAD_FILTER_PREDICATE, *PPAYLOAD_FILTER_PREDICATE;

TDHSTATUS WINAPI TdhOpenDecodingHandle( PTDH_HANDLE handle );
TDHSTATUS WINAPI TdhCloseDecodingHandle( TDH_HANDLE handle );
TDHSTATUS WINAPI TdhSetDecodingParameter( TDH_HANDLE handle, PTDH_CONTEXT context );
TDHSTATUS WINAPI TdhGetDecodingParameter( TDH_HANDLE handle, PTDH_CONTEXT context );
ULONG WINAPI TdhLoadManifest( WCHAR *manifest );
ULONG WINAPI TdhUnloadManifest( WCHAR *manifest );
ULONG WINAPI TdhLoadManifestFromBinary( WCHAR *binary );
ULONG WINAPI TdhLoadManifestFromMemory( const void *data, ULONG size );
ULONG WINAPI TdhUnloadManifestFromMemory( const void *data, ULONG size );
ULONG WINAPI TdhEnumerateProviders( PROVIDER_ENUMERATION_INFO *buffer, ULONG *buffer_size );
ULONG WINAPI TdhEnumerateProvidersForDecodingSource( DECODING_SOURCE filter, PROVIDER_ENUMERATION_INFO *buffer, ULONG buffer_size, ULONG *buffer_required );
ULONG WINAPI TdhEnumerateProviderFieldInformation( LPGUID guid, EVENT_FIELD_TYPE type, PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size );
ULONG WINAPI TdhQueryProviderFieldInformation( LPGUID guid, ULONGLONG value, EVENT_FIELD_TYPE type, PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size );
ULONG WINAPI TdhEnumerateRemoteWBEMProviders( const WCHAR *machine, PROVIDER_ENUMERATION_INFO *buffer, ULONG *buffer_size );
ULONG WINAPI TdhEnumerateRemoteWBEMProviderFieldInformation( const WCHAR *machine, LPGUID guid, EVENT_FIELD_TYPE type, PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size );
ULONG WINAPI TdhQueryRemoteWBEMProviderFieldInformation( const WCHAR *machine, LPGUID guid, ULONGLONG value, EVENT_FIELD_TYPE type, PPROVIDER_FIELD_INFOARRAY buffer, ULONG *buffer_size );
ULONG WINAPI TdhEnumerateManifestProviderEvents( LPGUID guid, PPROVIDER_EVENT_INFO buffer, ULONG *buffer_size );
ULONG WINAPI TdhEnumerateProviderFilters( LPGUID guid, ULONG context_count, PTDH_CONTEXT context, ULONG *filter_count, PPROVIDER_FILTER_INFO **buffer, ULONG *buffer_size );
ULONG WINAPI TdhGetEventInformation( PEVENT_RECORD event, ULONG context_count, PTDH_CONTEXT context, PTRACE_EVENT_INFO buffer, ULONG *buffer_size );
ULONG WINAPI TdhGetEventMapInformation( PEVENT_RECORD event, WCHAR *map_name, PEVENT_MAP_INFO buffer, ULONG *buffer_size );
ULONG WINAPI TdhGetManifestEventInformation( LPGUID guid, PEVENT_DESCRIPTOR desc, PTRACE_EVENT_INFO buffer, ULONG *buffer_size );
ULONG WINAPI TdhGetAllEventsInformation( PEVENT_RECORD event, void *wbem_service, ULONG index, ULONG *count, PTRACE_EVENT_INFO **buffer, ULONG *buffer_size );
ULONG WINAPI TdhGetPropertySize( PEVENT_RECORD event, ULONG context_count, PTDH_CONTEXT context, ULONG prop_count, PPROPERTY_DATA_DESCRIPTOR prop_data, ULONG *prop_size );
ULONG WINAPI TdhGetProperty( PEVENT_RECORD event, ULONG context_count, PTDH_CONTEXT context, ULONG prop_count, PPROPERTY_DATA_DESCRIPTOR prop_data, ULONG buffer_size, BYTE *buffer );
ULONG WINAPI TdhFormatProperty( PTRACE_EVENT_INFO event_info, PEVENT_MAP_INFO map_info, ULONG pointer_size, USHORT in_type, USHORT out_type, USHORT prop_length, USHORT user_data_length, BYTE *user_data, ULONG *buffer_size, WCHAR *buffer, USHORT *user_data_consumed );
TDHSTATUS WINAPI TdhGetWppProperty( TDH_HANDLE handle, PEVENT_RECORD event, WCHAR *prop_name, ULONG *buffer_size, BYTE *buffer );
TDHSTATUS WINAPI TdhGetWppMessage( TDH_HANDLE handle, PEVENT_RECORD event, ULONG *buffer_size, BYTE *buffer );
TDHSTATUS WINAPI TdhCreatePayloadFilter( const GUID *provider_guid, const EVENT_DESCRIPTOR *event_desc, BOOLEAN match_any, ULONG predicate_count, PPAYLOAD_FILTER_PREDICATE predicates, void **payload_filter );
TDHSTATUS WINAPI TdhDeletePayloadFilter( void **payload_filter );
TDHSTATUS WINAPI TdhAggregatePayloadFilters( ULONG filter_count, void **filter_ptrs, BOOLEAN *match_all_flags, PEVENT_FILTER_DESCRIPTOR filter_desc );
TDHSTATUS WINAPI TdhCleanupPayloadEventFilterDescriptor( PEVENT_FILTER_DESCRIPTOR filter_desc );

#ifdef __cplusplus
}
#endif

#endif
