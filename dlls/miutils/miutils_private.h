/*
 * Management Infrastructure Utilities (miutils.dll) private header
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

#ifndef MIUTILS_PRIVATE_H
#define MIUTILS_PRIVATE_H

#include <stddef.h>
#include <stdint.h>
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "guiddef.h"
#include "oaidl.h"

typedef unsigned char MI_Boolean;
typedef unsigned char MI_Uint8;
typedef signed char MI_Sint8;
typedef unsigned short MI_Uint16;
typedef signed short MI_Sint16;
typedef unsigned int MI_Uint32;
typedef int MI_Sint32;
typedef uint64_t MI_Uint64;
typedef int64_t MI_Sint64;
typedef float MI_Real32;
typedef double MI_Real64;
typedef WCHAR MI_Char16;
typedef WCHAR MI_Char;

typedef enum _MI_Result
{
    MI_RESULT_OK = 0,
    MI_RESULT_FAILED = 1,
    MI_RESULT_ACCESS_DENIED = 2,
    MI_RESULT_INVALID_NAMESPACE = 3,
    MI_RESULT_INVALID_PARAMETER = 4,
    MI_RESULT_INVALID_CLASS = 5,
    MI_RESULT_NOT_FOUND = 6,
    MI_RESULT_NOT_SUPPORTED = 7,
    MI_RESULT_CLASS_HAS_CHILDREN = 8,
    MI_RESULT_CLASS_HAS_INSTANCES = 9,
    MI_RESULT_INVALID_SUPERCLASS = 10,
    MI_RESULT_ALREADY_EXISTS = 11,
    MI_RESULT_NO_SUCH_PROPERTY = 12,
    MI_RESULT_TYPE_MISMATCH = 13,
    MI_RESULT_QUERY_LANGUAGE_NOT_SUPPORTED = 14,
    MI_RESULT_INVALID_QUERY = 15,
    MI_RESULT_METHOD_NOT_AVAILABLE = 16,
    MI_RESULT_METHOD_NOT_FOUND = 17,
    MI_RESULT_NAMESPACE_NOT_EMPTY = 20,
    MI_RESULT_INVALID_ENUMERATION_CONTEXT = 21,
    MI_RESULT_INVALID_OPERATION_TIMEOUT = 22,
    MI_RESULT_PULL_HAS_BEEN_ABANDONED = 23,
    MI_RESULT_PULL_CANNOT_BE_ABANDONED = 24,
    MI_RESULT_FILTERED_ENUMERATION_NOT_SUPPORTED = 25,
    MI_RESULT_CONTINUATION_ON_ERROR_NOT_SUPPORTED = 26,
    MI_RESULT_SERVER_LIMITS_EXCEEDED = 27,
    MI_RESULT_SERVER_IS_SHUTTING_DOWN = 28,
} MI_Result;

typedef enum _MI_Type
{
    MI_BOOLEAN = 0,
    MI_UINT8 = 1,
    MI_SINT8 = 2,
    MI_UINT16 = 3,
    MI_SINT16 = 4,
    MI_UINT32 = 5,
    MI_SINT32 = 6,
    MI_UINT64 = 7,
    MI_SINT64 = 8,
    MI_REAL32 = 9,
    MI_REAL64 = 10,
    MI_CHAR16 = 11,
    MI_DATETIME = 12,
    MI_STRING = 13,
    MI_REFERENCE = 14,
    MI_INSTANCE = 15,
    MI_BOOLEANA = 16,
    MI_UINT8A = 17,
    MI_SINT8A = 18,
    MI_UINT16A = 19,
    MI_SINT16A = 20,
    MI_UINT32A = 21,
    MI_SINT32A = 22,
    MI_UINT64A = 23,
    MI_SINT64A = 24,
    MI_REAL32A = 25,
    MI_REAL64A = 26,
    MI_CHAR16A = 27,
    MI_DATETIMEA = 28,
    MI_STRINGA = 29,
    MI_REFERENCEA = 30,
    MI_INSTANCEA = 31,
} MI_Type;

typedef struct _MI_Timestamp
{
    MI_Uint32 year;
    MI_Uint32 month;
    MI_Uint32 day;
    MI_Uint32 hour;
    MI_Uint32 minute;
    MI_Uint32 second;
    MI_Uint32 microseconds;
    MI_Sint32 utc;
} MI_Timestamp;

typedef struct _MI_Interval
{
    MI_Uint32 days;
    MI_Uint32 hours;
    MI_Uint32 minutes;
    MI_Uint32 seconds;
    MI_Uint32 microseconds;
    MI_Uint32 __padding1;
    MI_Uint32 __padding2;
    MI_Uint32 __padding3;
} MI_Interval;

typedef struct _MI_Datetime
{
    MI_Uint32 isTimestamp;
    union
    {
        MI_Timestamp timestamp;
        MI_Interval interval;
    } u;
} MI_Datetime;

typedef struct _MI_Array
{
    void *data;
    MI_Uint32 size;
} MI_Array;

typedef union _MI_Value
{
    MI_Boolean boolean;
    MI_Uint8 uint8;
    MI_Sint8 sint8;
    MI_Uint16 uint16;
    MI_Sint16 sint16;
    MI_Uint32 uint32;
    MI_Sint32 sint32;
    MI_Uint64 uint64;
    MI_Sint64 sint64;
    MI_Real32 real32;
    MI_Real64 real64;
    MI_Char16 char16;
    MI_Datetime datetime;
    MI_Char *string;
    void *instance;
    void *reference;
    MI_Array array;
    BYTE raw[40];
} MI_Value;

C_ASSERT(sizeof(MI_Value) == 40);

/* WBEM HRESULT constants */
#define WBEM_E_FAILED                     ((HRESULT)0x80041001)
#define WBEM_E_NOT_FOUND                  ((HRESULT)0x80041002)
#define WBEM_E_ACCESS_DENIED              ((HRESULT)0x80041003)
#define WBEM_E_TYPE_MISMATCH              ((HRESULT)0x80041005)
#define WBEM_E_INVALID_PARAMETER          ((HRESULT)0x80041008)
#define WBEM_E_NOT_SUPPORTED              ((HRESULT)0x8004100c)
#define WBEM_E_INVALID_SUPERCLASS         ((HRESULT)0x8004100d)
#define WBEM_E_INVALID_NAMESPACE          ((HRESULT)0x8004100e)
#define WBEM_E_INVALID_CLASS              ((HRESULT)0x80041010)
#define WBEM_E_INVALID_QUERY              ((HRESULT)0x80041017)
#define WBEM_E_INVALID_QUERY_TYPE         ((HRESULT)0x80041018)
#define WBEM_E_ALREADY_EXISTS             ((HRESULT)0x80041019)
#define WBEM_E_CLASS_HAS_CHILDREN         ((HRESULT)0x80041025)
#define WBEM_E_CLASS_HAS_INSTANCES        ((HRESULT)0x80041026)
#define WBEM_E_NO_SUCH_PROPERTY           ((HRESULT)0x80041002)
#define WBEM_E_METHOD_NOT_IMPLEMENTED     ((HRESULT)0x80041055)
#define WBEM_E_INVALID_METHOD             ((HRESULT)0x8004102e)

/* Standard CIMTYPE values */
#define CIM_SINT8       16
#define CIM_UINT8       17
#define CIM_SINT16      2
#define CIM_UINT16      18
#define CIM_SINT32      3
#define CIM_UINT32      19
#define CIM_SINT64      20
#define CIM_UINT64      21
#define CIM_REAL32      4
#define CIM_REAL64      5
#define CIM_BOOLEAN     11
#define CIM_STRING      8
#define CIM_DATETIME    101
#define CIM_REFERENCE   102
#define CIM_CHAR16      103
#define CIM_OBJECT      13
#define CIM_FLAG_ARRAY  0x2000

/* OSC_Batch allocator (used by miutils) */
struct osc_batch_chunk
{
    struct osc_batch_chunk *next;
    size_t size;
};

typedef struct _OSC_Batch
{
    struct osc_batch_chunk *chunks;
    size_t total_allocated;
} OSC_Batch;

MI_Result WINAPI ResultFromHRESULT(HRESULT hr);
HRESULT WINAPI ResultToHRESULT(MI_Result result);
void * WINAPI OSC_Batch_Get(OSC_Batch *batch, size_t size);
WCHAR * WINAPI OSC_Batch_Strdup(OSC_Batch *batch, const WCHAR *str);
void WINAPI OSC_Batch_Destroy(OSC_Batch *batch);
size_t WINAPI OSC_Type_GetSize(MI_Type type);

#endif /* MIUTILS_PRIVATE_H */
