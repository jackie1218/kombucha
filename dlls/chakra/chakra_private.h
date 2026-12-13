/*
 * Chakra JavaScript Engine - Internal Header
 *
 * Copyright 2026 Wine Contributors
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

#ifndef __WINE_CHAKRA_PRIVATE_H
#define __WINE_CHAKRA_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "oaidl.h"
#include "oleauto.h"
#include "wine/debug.h"

typedef unsigned int JsErrorCode;

enum
{
    JsNoError = 0,
    JsErrorCategoryUsage = 0x10000,
    JsErrorInvalidArgument = 0x10001,
    JsErrorNullArgument = 0x10002,
    JsErrorNoCurrentContext = 0x10003,
    JsErrorInExceptionState = 0x10004,
    JsErrorNotImplemented = 0x10005,
    JsErrorWrongThread = 0x10006,
    JsErrorRuntimeInUse = 0x10007,
    JsErrorBadSerializedScript = 0x10008,
    JsErrorInDisabledState = 0x10009,
    JsErrorCannotDisableExecution = 0x1000a,
    JsErrorHeapEnumInProgress = 0x1000b,
    JsErrorArgumentNotObject = 0x1000c,
    JsErrorInProfileCallback = 0x1000d,
    JsErrorInThreadServiceCallback = 0x1000e,
    JsErrorCannotSerializeDebugScript = 0x1000f,
    JsErrorAlreadyDebuggingContext = 0x10010,
    JsErrorAlreadyProfilingContext = 0x10011,
    JsErrorIdleNotEnabled = 0x10012,
    JsErrorPropertyNotSymbol = 0x10019,
    JsErrorPropertyNotString = 0x1001a,
    JsErrorCategoryEngine = 0x20000,
    JsErrorOutOfMemory = 0x20001,
    JsErrorCategoryScript = 0x30000,
    JsErrorScriptException = 0x30001,
    JsErrorScriptCompile = 0x30002,
    JsErrorScriptTerminated = 0x30003,
    JsErrorScriptEvalDisabled = 0x30004,
    JsErrorCategoryFatal = 0x40000,
    JsErrorFatal = 0x40001,
};

typedef enum _JsValueType
{
    JsUndefined = 0,
    JsNull = 1,
    JsNumber = 2,
    JsString = 3,
    JsBoolean = 4,
    JsObject = 5,
    JsFunction = 6,
    JsError = 7,
    JsArray = 8,
    JsSymbol = 9,
    JsArrayBuffer = 10,
    JsTypedArray = 11,
    JsDataView = 12,
} JsValueType;

typedef enum _JsTypedArrayType
{
    JsArrayTypeInt8 = 0,
    JsArrayTypeUint8 = 1,
    JsArrayTypeUint8Clamped = 2,
    JsArrayTypeInt16 = 3,
    JsArrayTypeUint16 = 4,
    JsArrayTypeInt32 = 5,
    JsArrayTypeUint32 = 6,
    JsArrayTypeFloat32 = 7,
    JsArrayTypeFloat64 = 8,
} JsTypedArrayType;

typedef enum _JsPropertyIdType
{
    JsPropertyIdTypeString = 0,
    JsPropertyIdTypeSymbol = 1,
} JsPropertyIdType;

typedef void *JsRuntimeHandle;
typedef void *JsRef;
typedef JsRef JsContextRef;
typedef JsRef JsValueRef;
typedef JsRef JsPropertyIdRef;
typedef DWORD_PTR JsSourceContext;

typedef JsValueRef (CALLBACK *JsNativeFunction)(JsValueRef callee, BOOLEAN is_construct,
    JsValueRef *arguments, unsigned short arg_count, void *callback_state);
typedef void (CALLBACK *JsFinalizeCallback)(void *data);
typedef void (CALLBACK *JsObjectBeforeCollectCallback)(JsRef ref, void *callback_state);
typedef void (CALLBACK *JsBeforeCollectCallback)(void *callback_state);
typedef BOOLEAN (CALLBACK *JsMemoryAllocationCallback)(void *callback_state, unsigned int event_type, SIZE_T size);
typedef void (CALLBACK *JsPromiseContinuationCallback)(JsValueRef task, void *callback_state);

#define CHAKRA_MAGIC_RUNTIME 0x43485254u
#define CHAKRA_MAGIC_CONTEXT 0x43484358u
#define CHAKRA_MAGIC_VALUE   0x4348564cu
#define CHAKRA_MAGIC_PROPID  0x43485049u

struct chakra_prop_id
{
    DWORD magic;
    LONG refcount;
    JsPropertyIdType type;
    WCHAR *name;
    struct chakra_value *symbol;
    struct chakra_prop_id *next;
};

struct chakra_prop_entry
{
    struct chakra_prop_id *id;
    struct chakra_value *value;
};

struct chakra_value
{
    DWORD magic;
    LONG refcount;
    JsValueType type;
    struct chakra_context *ctx;
    struct chakra_value *next_in_rt;

    /* Primitive payloads */
    BOOLEAN bool_val;
    double num_val;
    WCHAR *str_val;
    SIZE_T str_len;

    /* Object / Function / Array / Buffer / View payloads */
    struct chakra_value *prototype;
    BOOLEAN extensible;
    struct chakra_prop_entry *props;
    UINT prop_count;

    BOOLEAN has_ext_data;
    void *ext_data;
    JsFinalizeCallback finalize_cb;
    JsObjectBeforeCollectCallback before_collect_cb;
    void *before_collect_state;

    /* Indexed properties / Array */
    struct chakra_value **elements;
    UINT element_count;
    BOOLEAN has_ext_indexed;
    void *ext_indexed_data;
    JsTypedArrayType ext_indexed_type;
    UINT ext_indexed_len;

    /* ArrayBuffer / TypedArray / DataView */
    BYTE *buf_data;
    UINT buf_len;
    BOOLEAN buf_external;
    JsTypedArrayType typed_array_type;
    struct chakra_value *backing_buffer;
    UINT byte_offset;
    UINT element_size;

    /* Function */
    JsNativeFunction native_fn;
    void *fn_state;
    struct chakra_value *fn_name;
};

struct chakra_context
{
    DWORD magic;
    LONG refcount;
    struct chakra_runtime *rt;
    void *context_data;
    struct chakra_value *global_obj;
    struct chakra_value *exception;
    struct chakra_value *val_undefined;
    struct chakra_value *val_null;
    struct chakra_value *val_true;
    struct chakra_value *val_false;
    JsPromiseContinuationCallback promise_cb;
    void *promise_state;
    BOOLEAN debugging;
    BOOLEAN profiling;
    struct chakra_context *next;
};

struct chakra_runtime
{
    DWORD magic;
    DWORD attributes;
    SIZE_T memory_limit;
    SIZE_T memory_usage;
    BOOLEAN execution_disabled;
    JsBeforeCollectCallback before_collect_cb;
    void *before_collect_state;
    JsMemoryAllocationCallback mem_alloc_cb;
    void *mem_alloc_state;
    struct chakra_prop_id *prop_ids;
    struct chakra_value *values;
    struct chakra_context *contexts;
};

void *chakra_alloc(SIZE_T size);
void *chakra_realloc(void *ptr, SIZE_T size);
void chakra_free(void *ptr);
struct chakra_context *chakra_current_context(void);
struct chakra_value *chakra_alloc_value(struct chakra_context *ctx, JsValueType type);
void chakra_destroy_value(struct chakra_value *v);
JsErrorCode chakra_require_context(struct chakra_context **out_ctx);
JsErrorCode chakra_get_prop_id_for_name(struct chakra_runtime *rt, LPCWSTR name, struct chakra_prop_id **out);

#endif /* __WINE_CHAKRA_PRIVATE_H */
