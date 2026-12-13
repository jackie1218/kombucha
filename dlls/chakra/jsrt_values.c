/*
 * Chakra JavaScript Engine - JsRT Values, Objects, Buffers, Functions, Scripts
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

#include <math.h>
#include <stdio.h>
#include "chakra_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(chakra);

static BOOLEAN is_object_like(JsValueType t)
{
    return t == JsObject || t == JsFunction || t == JsError || t == JsArray ||
           t == JsArrayBuffer || t == JsTypedArray || t == JsDataView;
}

static UINT typed_array_elem_size(JsTypedArrayType type)
{
    switch (type)
    {
    case JsArrayTypeInt8:
    case JsArrayTypeUint8:
    case JsArrayTypeUint8Clamped:
        return 1;
    case JsArrayTypeInt16:
    case JsArrayTypeUint16:
        return 2;
    case JsArrayTypeInt32:
    case JsArrayTypeUint32:
    case JsArrayTypeFloat32:
        return 4;
    case JsArrayTypeFloat64:
        return 8;
    default:
        return 0;
    }
}

static BOOLEAN value_to_bool_internal(struct chakra_value *v)
{
    switch (v->type)
    {
    case JsUndefined:
    case JsNull:
        return FALSE;
    case JsBoolean:
        return v->bool_val;
    case JsNumber:
        return v->num_val != 0.0 && !isnan(v->num_val);
    case JsString:
        return v->str_len != 0;
    default:
        return TRUE;
    }
}

static double value_to_double_internal(struct chakra_value *v)
{
    switch (v->type)
    {
    case JsUndefined: return NAN;
    case JsNull:      return 0.0;
    case JsBoolean:   return v->bool_val ? 1.0 : 0.0;
    case JsNumber:    return v->num_val;
    case JsString:
        if (!v->str_val || !v->str_len) return 0.0;
        return wcstod(v->str_val, NULL);
    default:
        return NAN;
    }
}

static struct chakra_value *make_string_val(struct chakra_context *ctx, const WCHAR *str, SIZE_T len)
{
    struct chakra_value *v = chakra_alloc_value(ctx, JsString);
    if (!v) return NULL;
    v->str_val = chakra_alloc((len + 1) * sizeof(WCHAR));
    if (!v->str_val) return NULL;
    if (len && str) memcpy(v->str_val, str, len * sizeof(WCHAR));
    v->str_val[len] = 0;
    v->str_len = len;
    return v;
}

/* Primitive Values */

JsErrorCode WINAPI JsGetUndefinedValue(JsValueRef *val)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!val) return JsErrorNullArgument;
    *val = ctx->val_undefined;
    return JsNoError;
}

JsErrorCode WINAPI JsGetNullValue(JsValueRef *val)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!val) return JsErrorNullArgument;
    *val = ctx->val_null;
    return JsNoError;
}

JsErrorCode WINAPI JsGetTrueValue(JsValueRef *val)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!val) return JsErrorNullArgument;
    *val = ctx->val_true;
    return JsNoError;
}

JsErrorCode WINAPI JsGetFalseValue(JsValueRef *val)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!val) return JsErrorNullArgument;
    *val = ctx->val_false;
    return JsNoError;
}

JsErrorCode WINAPI JsBoolToBoolean(BOOLEAN value, JsValueRef *boolean_val)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!boolean_val) return JsErrorNullArgument;
    *boolean_val = value ? ctx->val_true : ctx->val_false;
    return JsNoError;
}

JsErrorCode WINAPI JsBooleanToBool(JsValueRef value, BOOLEAN *bool_val)
{
    struct chakra_value *v = value;
    if (!v || !bool_val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsBoolean) return JsErrorInvalidArgument;
    *bool_val = v->bool_val;
    return JsNoError;
}

JsErrorCode WINAPI JsIntToNumber(int int_val, JsValueRef *value)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!value) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsNumber);
    if (!v) return JsErrorOutOfMemory;
    v->num_val = (double)int_val;
    *value = v;
    return JsNoError;
}

JsErrorCode WINAPI JsDoubleToNumber(double double_val, JsValueRef *value)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!value) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsNumber);
    if (!v) return JsErrorOutOfMemory;
    v->num_val = double_val;
    *value = v;
    return JsNoError;
}

JsErrorCode WINAPI JsNumberToInt(JsValueRef value, int *int_val)
{
    struct chakra_value *v = value;
    if (!v || !int_val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsNumber) return JsErrorInvalidArgument;
    *int_val = (int)v->num_val;
    return JsNoError;
}

JsErrorCode WINAPI JsNumberToDouble(JsValueRef value, double *double_val)
{
    struct chakra_value *v = value;
    if (!v || !double_val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsNumber) return JsErrorInvalidArgument;
    *double_val = v->num_val;
    return JsNoError;
}

JsErrorCode WINAPI JsPointerToString(const WCHAR *string_val, SIZE_T string_len, JsValueRef *value)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!value || (string_len && !string_val)) return JsErrorNullArgument;
    v = make_string_val(ctx, string_val, string_len);
    if (!v) return JsErrorOutOfMemory;
    *value = v;
    return JsNoError;
}

JsErrorCode WINAPI JsStringToPointer(JsValueRef value, const WCHAR **string_val, SIZE_T *string_len)
{
    struct chakra_value *v = value;
    if (!v || !string_val || !string_len) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsString) return JsErrorInvalidArgument;
    *string_val = v->str_val ? v->str_val : L"";
    *string_len = v->str_len;
    return JsNoError;
}

JsErrorCode WINAPI JsGetStringLength(JsValueRef string_val, int *length)
{
    struct chakra_value *v = string_val;
    if (!v || !length) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsString) return JsErrorInvalidArgument;
    *length = (int)v->str_len;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateSymbol(JsValueRef description, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!result) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsSymbol);
    if (!v) return JsErrorOutOfMemory;
    if (description)
    {
        struct chakra_value *d = description;
        if (d->magic == CHAKRA_MAGIC_VALUE && d->type == JsString && d->str_val)
        {
            v->str_val = chakra_alloc((d->str_len + 1) * sizeof(WCHAR));
            if (v->str_val)
            {
                memcpy(v->str_val, d->str_val, (d->str_len + 1) * sizeof(WCHAR));
                v->str_len = d->str_len;
            }
        }
    }
    *result = v;
    return JsNoError;
}

JsErrorCode WINAPI JsGetValueType(JsValueRef value, JsValueType *type)
{
    struct chakra_value *v = value;
    if (!v || !type) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    *type = v->type;
    return JsNoError;
}

/* Conversions & Equality */

JsErrorCode WINAPI JsConvertValueToBoolean(JsValueRef value, JsValueRef *boolean_val)
{
    struct chakra_context *ctx;
    struct chakra_value *v = value;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !boolean_val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    *boolean_val = value_to_bool_internal(v) ? ctx->val_true : ctx->val_false;
    return JsNoError;
}

JsErrorCode WINAPI JsConvertValueToNumber(JsValueRef value, JsValueRef *number_val)
{
    struct chakra_context *ctx;
    struct chakra_value *v = value, *out;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !number_val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    out = chakra_alloc_value(ctx, JsNumber);
    if (!out) return JsErrorOutOfMemory;
    out->num_val = value_to_double_internal(v);
    *number_val = out;
    return JsNoError;
}

JsErrorCode WINAPI JsConvertValueToString(JsValueRef value, JsValueRef *string_val)
{
    struct chakra_context *ctx;
    struct chakra_value *v = value;
    WCHAR buf[64];
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !string_val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;

    switch (v->type)
    {
    case JsString:
        *string_val = v;
        return JsNoError;
    case JsUndefined:
        *string_val = make_string_val(ctx, L"undefined", 9);
        return *string_val ? JsNoError : JsErrorOutOfMemory;
    case JsNull:
        *string_val = make_string_val(ctx, L"null", 4);
        return *string_val ? JsNoError : JsErrorOutOfMemory;
    case JsBoolean:
        *string_val = v->bool_val ? make_string_val(ctx, L"true", 4) : make_string_val(ctx, L"false", 5);
        return *string_val ? JsNoError : JsErrorOutOfMemory;
    case JsNumber:
        swprintf(buf, ARRAY_SIZE(buf), L"%.15g", v->num_val);
        *string_val = make_string_val(ctx, buf, lstrlenW(buf));
        return *string_val ? JsNoError : JsErrorOutOfMemory;
    default:
        *string_val = make_string_val(ctx, L"[object Object]", 15);
        return *string_val ? JsNoError : JsErrorOutOfMemory;
    }
}

JsErrorCode WINAPI JsConvertValueToObject(JsValueRef value, JsValueRef *object)
{
    struct chakra_context *ctx;
    struct chakra_value *v = value, *obj;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !object) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    if (v->type == JsUndefined || v->type == JsNull) return JsErrorScriptException;
    if (is_object_like(v->type))
    {
        *object = v;
        return JsNoError;
    }
    obj = chakra_alloc_value(ctx, JsObject);
    if (!obj) return JsErrorOutOfMemory;
    *object = obj;
    return JsNoError;
}

JsErrorCode WINAPI JsStrictEquals(JsValueRef obj1, JsValueRef obj2, BOOLEAN *result)
{
    struct chakra_value *a = obj1, *b = obj2;
    if (!a || !b || !result) return JsErrorNullArgument;
    if (a->magic != CHAKRA_MAGIC_VALUE || b->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    if (a->type != b->type)
    {
        *result = FALSE;
        return JsNoError;
    }
    switch (a->type)
    {
    case JsUndefined:
    case JsNull:
        *result = TRUE;
        break;
    case JsBoolean:
        *result = (a->bool_val == b->bool_val);
        break;
    case JsNumber:
        *result = (a->num_val == b->num_val);
        break;
    case JsString:
        *result = (a->str_len == b->str_len &&
                   (!a->str_len || !memcmp(a->str_val, b->str_val, a->str_len * sizeof(WCHAR))));
        break;
    default:
        *result = (a == b);
        break;
    }
    return JsNoError;
}

JsErrorCode WINAPI JsEquals(JsValueRef obj1, JsValueRef obj2, BOOLEAN *result)
{
    struct chakra_value *a = obj1, *b = obj2;
    if (!a || !b || !result) return JsErrorNullArgument;
    if (a->magic != CHAKRA_MAGIC_VALUE || b->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    if ((a->type == JsUndefined && b->type == JsNull) || (a->type == JsNull && b->type == JsUndefined))
    {
        *result = TRUE;
        return JsNoError;
    }
    if (a->type == b->type) return JsStrictEquals(obj1, obj2, result);
    if ((a->type == JsNumber || a->type == JsString || a->type == JsBoolean) &&
        (b->type == JsNumber || b->type == JsString || b->type == JsBoolean))
    {
        *result = (value_to_double_internal(a) == value_to_double_internal(b));
        return JsNoError;
    }
    *result = FALSE;
    return JsNoError;
}

JsErrorCode WINAPI JsInstanceOf(JsValueRef object, JsValueRef constructor, BOOLEAN *result)
{
    if (!object || !constructor || !result) return JsErrorNullArgument;
    *result = FALSE;
    return JsNoError;
}

/* Property IDs */

JsErrorCode WINAPI JsGetPropertyIdFromName(LPCWSTR name, JsPropertyIdRef *prop_id)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!name || !prop_id) return JsErrorNullArgument;
    return chakra_get_prop_id_for_name(ctx->rt, name, (struct chakra_prop_id **)prop_id);
}

JsErrorCode WINAPI JsGetPropertyNameFromId(JsPropertyIdRef prop_id, LPCWSTR *name)
{
    struct chakra_prop_id *p = prop_id;
    if (!p || !name) return JsErrorNullArgument;
    if (p->magic != CHAKRA_MAGIC_PROPID) return JsErrorInvalidArgument;
    if (p->type != JsPropertyIdTypeString) return JsErrorPropertyNotString;
    *name = p->name;
    return JsNoError;
}

JsErrorCode WINAPI JsGetPropertyIdFromSymbol(JsValueRef symbol, JsPropertyIdRef *prop_id)
{
    struct chakra_context *ctx;
    struct chakra_value *sym = symbol;
    struct chakra_prop_id *p;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!sym || !prop_id) return JsErrorNullArgument;
    if (sym->magic != CHAKRA_MAGIC_VALUE || sym->type != JsSymbol) return JsErrorInvalidArgument;

    for (p = ctx->rt->prop_ids; p; p = p->next)
    {
        if (p->type == JsPropertyIdTypeSymbol && p->symbol == sym)
        {
            *prop_id = p;
            return JsNoError;
        }
    }
    p = chakra_alloc(sizeof(*p));
    if (!p) return JsErrorOutOfMemory;
    p->magic = CHAKRA_MAGIC_PROPID;
    p->refcount = 1;
    p->type = JsPropertyIdTypeSymbol;
    p->symbol = sym;
    p->next = ctx->rt->prop_ids;
    ctx->rt->prop_ids = p;
    *prop_id = p;
    return JsNoError;
}

JsErrorCode WINAPI JsGetSymbolFromPropertyId(JsPropertyIdRef prop_id, JsValueRef *symbol)
{
    struct chakra_prop_id *p = prop_id;
    if (!p || !symbol) return JsErrorNullArgument;
    if (p->magic != CHAKRA_MAGIC_PROPID) return JsErrorInvalidArgument;
    if (p->type != JsPropertyIdTypeSymbol) return JsErrorPropertyNotSymbol;
    *symbol = p->symbol;
    return JsNoError;
}

JsErrorCode WINAPI JsGetPropertyIdType(JsPropertyIdRef prop_id, JsPropertyIdType *type)
{
    struct chakra_prop_id *p = prop_id;
    if (!p || !type) return JsErrorNullArgument;
    if (p->magic != CHAKRA_MAGIC_PROPID) return JsErrorInvalidArgument;
    *type = p->type;
    return JsNoError;
}

/* Objects & Properties */

JsErrorCode WINAPI JsGetGlobalObject(JsValueRef *global_object)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!global_object) return JsErrorNullArgument;
    *global_object = ctx->global_obj;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateObject(JsValueRef *object)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!object) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsObject);
    if (!v) return JsErrorOutOfMemory;
    *object = v;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateExternalObject(void *data, JsFinalizeCallback finalize_cb, JsValueRef *object)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!object) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsObject);
    if (!v) return JsErrorOutOfMemory;
    v->has_ext_data = TRUE;
    v->ext_data = data;
    v->finalize_cb = finalize_cb;
    *object = v;
    return JsNoError;
}

JsErrorCode WINAPI JsHasExternalData(JsValueRef object, BOOLEAN *value)
{
    struct chakra_value *v = object;
    if (!v || !value) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    *value = v->has_ext_data;
    return JsNoError;
}

JsErrorCode WINAPI JsGetExternalData(JsValueRef object, void **data)
{
    struct chakra_value *v = object;
    if (!v || !data) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (!v->has_ext_data) return JsErrorInvalidArgument;
    *data = v->ext_data;
    return JsNoError;
}

JsErrorCode WINAPI JsSetExternalData(JsValueRef object, void *data)
{
    struct chakra_value *v = object;
    if (!v) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (!v->has_ext_data) return JsErrorInvalidArgument;
    v->ext_data = data;
    return JsNoError;
}

JsErrorCode WINAPI JsSetObjectBeforeCollectCallback(JsRef ref, void *state, JsObjectBeforeCollectCallback cb)
{
    struct chakra_value *v = ref;
    if (!v) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    v->before_collect_cb = cb;
    v->before_collect_state = state;
    return JsNoError;
}

JsErrorCode WINAPI JsGetPrototype(JsValueRef object, JsValueRef *prototype)
{
    struct chakra_context *ctx;
    struct chakra_value *v = object;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !prototype) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    *prototype = v->prototype ? v->prototype : ctx->val_null;
    return JsNoError;
}

JsErrorCode WINAPI JsSetPrototype(JsValueRef object, JsValueRef prototype)
{
    struct chakra_value *v = object, *p = prototype;
    if (!v || !p) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (p->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    v->prototype = (p->type == JsNull) ? NULL : p;
    return JsNoError;
}

JsErrorCode WINAPI JsGetExtensionAllowed(JsValueRef object, BOOLEAN *value)
{
    struct chakra_value *v = object;
    if (!v || !value) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    *value = v->extensible;
    return JsNoError;
}

JsErrorCode WINAPI JsPreventExtension(JsValueRef object)
{
    struct chakra_value *v = object;
    if (!v) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    v->extensible = FALSE;
    return JsNoError;
}

JsErrorCode WINAPI JsGetProperty(JsValueRef object, JsPropertyIdRef prop_id, JsValueRef *value)
{
    struct chakra_context *ctx;
    struct chakra_value *v = object, *cur;
    struct chakra_prop_id *p = prop_id;
    UINT i;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !p || !value) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (p->magic != CHAKRA_MAGIC_PROPID) return JsErrorInvalidArgument;

    for (cur = v; cur; cur = cur->prototype)
    {
        for (i = 0; i < cur->prop_count; i++)
        {
            if (cur->props[i].id == p)
            {
                *value = cur->props[i].value;
                return JsNoError;
            }
        }
    }
    *value = ctx->val_undefined;
    return JsNoError;
}

JsErrorCode WINAPI JsSetProperty(JsValueRef object, JsPropertyIdRef prop_id, JsValueRef value, BOOLEAN strict)
{
    struct chakra_value *v = object, *val = value;
    struct chakra_prop_id *p = prop_id;
    struct chakra_prop_entry *arr;
    UINT i;
    if (!v || !p || !val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (p->magic != CHAKRA_MAGIC_PROPID || val->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;

    for (i = 0; i < v->prop_count; i++)
    {
        if (v->props[i].id == p)
        {
            v->props[i].value = val;
            return JsNoError;
        }
    }
    if (!v->extensible) return strict ? JsErrorScriptException : JsNoError;
    arr = chakra_realloc(v->props, (v->prop_count + 1) * sizeof(*arr));
    if (!arr) return JsErrorOutOfMemory;
    v->props = arr;
    v->props[v->prop_count].id = p;
    v->props[v->prop_count].value = val;
    v->prop_count++;
    return JsNoError;
}

JsErrorCode WINAPI JsHasProperty(JsValueRef object, JsPropertyIdRef prop_id, BOOLEAN *has_prop)
{
    struct chakra_value *v = object, *cur;
    struct chakra_prop_id *p = prop_id;
    UINT i;
    if (!v || !p || !has_prop) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (p->magic != CHAKRA_MAGIC_PROPID) return JsErrorInvalidArgument;

    *has_prop = FALSE;
    for (cur = v; cur; cur = cur->prototype)
    {
        for (i = 0; i < cur->prop_count; i++)
        {
            if (cur->props[i].id == p)
            {
                *has_prop = TRUE;
                return JsNoError;
            }
        }
    }
    return JsNoError;
}

JsErrorCode WINAPI JsDeleteProperty(JsValueRef object, JsPropertyIdRef prop_id, BOOLEAN strict, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *v = object;
    struct chakra_prop_id *p = prop_id;
    UINT i;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !p || !result) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (p->magic != CHAKRA_MAGIC_PROPID) return JsErrorInvalidArgument;

    for (i = 0; i < v->prop_count; i++)
    {
        if (v->props[i].id == p)
        {
            memmove(&v->props[i], &v->props[i + 1], (v->prop_count - i - 1) * sizeof(*v->props));
            v->prop_count--;
            break;
        }
    }
    *result = ctx->val_true;
    return JsNoError;
}

JsErrorCode WINAPI JsDefineProperty(JsValueRef object, JsPropertyIdRef prop_id,
                                    JsValueRef descriptor, BOOLEAN *result)
{
    struct chakra_context *ctx;
    struct chakra_prop_id *val_id = NULL;
    JsValueRef prop_val = NULL;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!object || !prop_id || !descriptor || !result) return JsErrorNullArgument;

    chakra_get_prop_id_for_name(ctx->rt, L"value", &val_id);
    if (val_id && JsGetProperty(descriptor, val_id, &prop_val) == JsNoError && prop_val)
        JsSetProperty(object, prop_id, prop_val, FALSE);
    *result = TRUE;
    return JsNoError;
}

JsErrorCode WINAPI JsGetOwnPropertyDescriptor(JsValueRef object, JsPropertyIdRef prop_id, JsValueRef *descriptor)
{
    struct chakra_context *ctx;
    struct chakra_value *v = object, *desc;
    struct chakra_prop_id *p = prop_id, *val_id = NULL;
    UINT i;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !p || !descriptor) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;

    for (i = 0; i < v->prop_count; i++)
    {
        if (v->props[i].id == p)
        {
            desc = chakra_alloc_value(ctx, JsObject);
            if (!desc) return JsErrorOutOfMemory;
            if (chakra_get_prop_id_for_name(ctx->rt, L"value", &val_id) == JsNoError)
                JsSetProperty(desc, val_id, v->props[i].value, FALSE);
            *descriptor = desc;
            return JsNoError;
        }
    }
    *descriptor = ctx->val_undefined;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateArray(unsigned int length, JsValueRef *result);

JsErrorCode WINAPI JsGetOwnPropertyNames(JsValueRef object, JsValueRef *property_names)
{
    struct chakra_context *ctx;
    struct chakra_value *v = object, *arr;
    UINT i, count = 0;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !property_names) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;

    for (i = 0; i < v->prop_count; i++)
        if (v->props[i].id->type == JsPropertyIdTypeString) count++;

    err = JsCreateArray(count, (JsValueRef *)&arr);
    if (err != JsNoError) return err;
    count = 0;
    for (i = 0; i < v->prop_count; i++)
    {
        if (v->props[i].id->type == JsPropertyIdTypeString)
            arr->elements[count++] = make_string_val(ctx, v->props[i].id->name, lstrlenW(v->props[i].id->name));
    }
    *property_names = arr;
    return JsNoError;
}

JsErrorCode WINAPI JsGetOwnPropertySymbols(JsValueRef object, JsValueRef *property_symbols)
{
    struct chakra_context *ctx;
    struct chakra_value *v = object, *arr;
    UINT i, count = 0;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !property_symbols) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;

    for (i = 0; i < v->prop_count; i++)
        if (v->props[i].id->type == JsPropertyIdTypeSymbol) count++;

    err = JsCreateArray(count, (JsValueRef *)&arr);
    if (err != JsNoError) return err;
    count = 0;
    for (i = 0; i < v->prop_count; i++)
    {
        if (v->props[i].id->type == JsPropertyIdTypeSymbol)
            arr->elements[count++] = v->props[i].id->symbol;
    }
    *property_symbols = arr;
    return JsNoError;
}

/* Arrays & Indexed Properties */

JsErrorCode WINAPI JsCreateArray(unsigned int length, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!result) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsArray);
    if (!v) return JsErrorOutOfMemory;
    if (length)
    {
        v->elements = chakra_alloc(length * sizeof(*v->elements));
        if (!v->elements) return JsErrorOutOfMemory;
        v->element_count = length;
    }
    *result = v;
    return JsNoError;
}

static BOOLEAN extract_index(struct chakra_value *idx_val, UINT *idx)
{
    double d = value_to_double_internal(idx_val);
    if (isnan(d) || d < 0.0 || d > (double)0x7fffffff) return FALSE;
    *idx = (UINT)d;
    return TRUE;
}

JsErrorCode WINAPI JsGetIndexedProperty(JsValueRef object, JsValueRef index, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *v = object, *iv = index;
    UINT idx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!v || !iv || !result) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (extract_index(iv, &idx) && idx < v->element_count && v->elements[idx])
        *result = v->elements[idx];
    else
        *result = ctx->val_undefined;
    return JsNoError;
}

JsErrorCode WINAPI JsSetIndexedProperty(JsValueRef object, JsValueRef index, JsValueRef value)
{
    struct chakra_value *v = object, *iv = index, *val = value;
    UINT idx;
    if (!v || !iv || !val) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (!extract_index(iv, &idx)) return JsErrorInvalidArgument;
    if (idx >= v->element_count)
    {
        struct chakra_value **arr = chakra_realloc(v->elements, (idx + 1) * sizeof(*arr));
        if (!arr) return JsErrorOutOfMemory;
        v->elements = arr;
        v->element_count = idx + 1;
    }
    v->elements[idx] = val;
    return JsNoError;
}

JsErrorCode WINAPI JsHasIndexedProperty(JsValueRef object, JsValueRef index, BOOLEAN *result)
{
    struct chakra_value *v = object, *iv = index;
    UINT idx;
    if (!v || !iv || !result) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    *result = (extract_index(iv, &idx) && idx < v->element_count && v->elements[idx] != NULL);
    return JsNoError;
}

JsErrorCode WINAPI JsDeleteIndexedProperty(JsValueRef object, JsValueRef index)
{
    struct chakra_value *v = object, *iv = index;
    UINT idx;
    if (!v || !iv) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (extract_index(iv, &idx) && idx < v->element_count)
        v->elements[idx] = NULL;
    return JsNoError;
}

JsErrorCode WINAPI JsSetIndexedPropertiesToExternalData(JsValueRef object, void *data,
                                                        JsTypedArrayType type, unsigned int elem_len)
{
    struct chakra_value *v = object;
    if (!v) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (!typed_array_elem_size(type)) return JsErrorInvalidArgument;
    v->has_ext_indexed = TRUE;
    v->ext_indexed_data = data;
    v->ext_indexed_type = type;
    v->ext_indexed_len = elem_len;
    return JsNoError;
}

JsErrorCode WINAPI JsGetIndexedPropertiesExternalData(JsValueRef object, void **data,
                                                      JsTypedArrayType *type, unsigned int *elem_len)
{
    struct chakra_value *v = object;
    if (!v) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    if (!v->has_ext_indexed) return JsErrorInvalidArgument;
    if (data) *data = v->ext_indexed_data;
    if (type) *type = v->ext_indexed_type;
    if (elem_len) *elem_len = v->ext_indexed_len;
    return JsNoError;
}

JsErrorCode WINAPI JsHasIndexedPropertiesExternalData(JsValueRef object, BOOLEAN *value)
{
    struct chakra_value *v = object;
    if (!v || !value) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || !is_object_like(v->type)) return JsErrorArgumentNotObject;
    *value = v->has_ext_indexed;
    return JsNoError;
}

/* ArrayBuffer, TypedArray, DataView */

JsErrorCode WINAPI JsCreateArrayBuffer(unsigned int byte_len, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!result) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsArrayBuffer);
    if (!v) return JsErrorOutOfMemory;
    v->buf_data = chakra_alloc(byte_len ? byte_len : 1);
    if (!v->buf_data) return JsErrorOutOfMemory;
    v->buf_len = byte_len;
    v->buf_external = FALSE;
    *result = v;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateExternalArrayBuffer(void *data, unsigned int byte_len,
                                               JsFinalizeCallback finalize_cb, void *cb_state,
                                               JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!result || (byte_len && !data)) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsArrayBuffer);
    if (!v) return JsErrorOutOfMemory;
    v->buf_data = data;
    v->buf_len = byte_len;
    v->buf_external = TRUE;
    v->finalize_cb = finalize_cb;
    v->ext_data = cb_state;
    *result = v;
    return JsNoError;
}

JsErrorCode WINAPI JsGetArrayBufferStorage(JsValueRef array_buffer, BYTE **buffer, unsigned int *buf_len)
{
    struct chakra_value *v = array_buffer;
    if (!v || !buffer || !buf_len) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsArrayBuffer) return JsErrorInvalidArgument;
    *buffer = v->buf_data;
    *buf_len = v->buf_len;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateTypedArray(JsTypedArrayType type, JsValueRef base_array,
                                      unsigned int byte_offset, unsigned int elem_len,
                                      JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *v, *buf = base_array;
    UINT esize = typed_array_elem_size(type);
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!result) return JsErrorNullArgument;
    if (!esize) return JsErrorInvalidArgument;

    if (!buf)
    {
        err = JsCreateArrayBuffer(elem_len * esize, (JsValueRef *)&buf);
        if (err != JsNoError) return err;
        byte_offset = 0;
    }
    else if (buf->magic != CHAKRA_MAGIC_VALUE || buf->type != JsArrayBuffer)
        return JsErrorInvalidArgument;

    v = chakra_alloc_value(ctx, JsTypedArray);
    if (!v) return JsErrorOutOfMemory;
    v->typed_array_type = type;
    v->backing_buffer = buf;
    v->byte_offset = byte_offset;
    v->element_size = esize;
    v->buf_len = elem_len * esize;
    v->buf_data = buf->buf_data + byte_offset;
    v->buf_external = TRUE;
    *result = v;
    return JsNoError;
}

JsErrorCode WINAPI JsGetTypedArrayInfo(JsValueRef typed_array, JsTypedArrayType *type,
                                       JsValueRef *array_buffer, unsigned int *byte_offset,
                                       unsigned int *byte_len)
{
    struct chakra_value *v = typed_array;
    if (!v) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsTypedArray) return JsErrorInvalidArgument;
    if (type) *type = v->typed_array_type;
    if (array_buffer) *array_buffer = v->backing_buffer;
    if (byte_offset) *byte_offset = v->byte_offset;
    if (byte_len) *byte_len = v->buf_len;
    return JsNoError;
}

JsErrorCode WINAPI JsGetTypedArrayStorage(JsValueRef typed_array, BYTE **buffer, unsigned int *buf_len,
                                          JsTypedArrayType *type, int *elem_size)
{
    struct chakra_value *v = typed_array;
    if (!v || !buffer || !buf_len) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsTypedArray) return JsErrorInvalidArgument;
    *buffer = v->buf_data;
    *buf_len = v->buf_len;
    if (type) *type = v->typed_array_type;
    if (elem_size) *elem_size = (int)v->element_size;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateDataView(JsValueRef array_buffer, unsigned int byte_offset,
                                    unsigned int byte_len, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *buf = array_buffer, *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!buf || !result) return JsErrorNullArgument;
    if (buf->magic != CHAKRA_MAGIC_VALUE || buf->type != JsArrayBuffer) return JsErrorInvalidArgument;
    if (byte_offset > buf->buf_len || byte_len > buf->buf_len - byte_offset) return JsErrorInvalidArgument;

    v = chakra_alloc_value(ctx, JsDataView);
    if (!v) return JsErrorOutOfMemory;
    v->backing_buffer = buf;
    v->byte_offset = byte_offset;
    v->buf_len = byte_len;
    v->buf_data = buf->buf_data + byte_offset;
    v->buf_external = TRUE;
    *result = v;
    return JsNoError;
}

JsErrorCode WINAPI JsGetDataViewStorage(JsValueRef data_view, BYTE **buffer, unsigned int *buf_len)
{
    struct chakra_value *v = data_view;
    if (!v || !buffer || !buf_len) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE || v->type != JsDataView) return JsErrorInvalidArgument;
    *buffer = v->buf_data;
    *buf_len = v->buf_len;
    return JsNoError;
}

/* Functions & Errors */

JsErrorCode WINAPI JsCreateNamedFunction(JsValueRef name, JsNativeFunction native_fn,
                                         void *cb_state, JsValueRef *function)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!native_fn || !function) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsFunction);
    if (!v) return JsErrorOutOfMemory;
    v->native_fn = native_fn;
    v->fn_state = cb_state;
    v->fn_name = name;
    *function = v;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateFunction(JsNativeFunction native_fn, void *cb_state, JsValueRef *function)
{
    return JsCreateNamedFunction(NULL, native_fn, cb_state, function);
}

JsErrorCode WINAPI JsCallFunction(JsValueRef function, JsValueRef *arguments,
                                  unsigned short arg_count, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *fn = function;
    JsValueRef ret;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!fn || (arg_count && !arguments)) return JsErrorNullArgument;
    if (fn->magic != CHAKRA_MAGIC_VALUE || fn->type != JsFunction) return JsErrorInvalidArgument;
    if (!fn->native_fn) return JsErrorNotImplemented;

    ret = fn->native_fn(function, FALSE, arguments, arg_count, fn->fn_state);
    if (ctx->exception) return JsErrorScriptException;
    if (result) *result = ret ? ret : ctx->val_undefined;
    return JsNoError;
}

JsErrorCode WINAPI JsConstructObject(JsValueRef function, JsValueRef *arguments,
                                     unsigned short arg_count, JsValueRef *result)
{
    struct chakra_context *ctx;
    struct chakra_value *fn = function;
    JsValueRef ret;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!fn || !result || (arg_count && !arguments)) return JsErrorNullArgument;
    if (fn->magic != CHAKRA_MAGIC_VALUE || fn->type != JsFunction) return JsErrorInvalidArgument;
    if (!fn->native_fn) return JsErrorNotImplemented;

    ret = fn->native_fn(function, TRUE, arguments, arg_count, fn->fn_state);
    if (ctx->exception) return JsErrorScriptException;
    *result = ret ? ret : ctx->val_undefined;
    return JsNoError;
}

static JsErrorCode create_error_obj(JsValueRef message, JsValueRef *error)
{
    struct chakra_context *ctx;
    struct chakra_value *v;
    struct chakra_prop_id *msg_id = NULL;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!error) return JsErrorNullArgument;
    v = chakra_alloc_value(ctx, JsError);
    if (!v) return JsErrorOutOfMemory;
    if (message && chakra_get_prop_id_for_name(ctx->rt, L"message", &msg_id) == JsNoError)
        JsSetProperty(v, msg_id, message, FALSE);
    *error = v;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateError(JsValueRef message, JsValueRef *error)
{
    return create_error_obj(message, error);
}

JsErrorCode WINAPI JsCreateRangeError(JsValueRef message, JsValueRef *error)
{
    return create_error_obj(message, error);
}

JsErrorCode WINAPI JsCreateReferenceError(JsValueRef message, JsValueRef *error)
{
    return create_error_obj(message, error);
}

JsErrorCode WINAPI JsCreateSyntaxError(JsValueRef message, JsValueRef *error)
{
    return create_error_obj(message, error);
}

JsErrorCode WINAPI JsCreateTypeError(JsValueRef message, JsValueRef *error)
{
    return create_error_obj(message, error);
}

JsErrorCode WINAPI JsCreateURIError(JsValueRef message, JsValueRef *error)
{
    return create_error_obj(message, error);
}

/* Scripts, Serialization, Variant / WinRT Interop */

JsErrorCode WINAPI JsParseScript(LPCWSTR script, JsSourceContext source_ctx, LPCWSTR source_url, JsValueRef *result)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%s, %p, %s, %p): stub\n", debugstr_w(script), (void *)source_ctx, debugstr_w(source_url), result);
    if (err != JsNoError) return err;
    if (!script || !source_url || !result) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsParseScriptWithAttributes(LPCWSTR script, JsSourceContext source_ctx, LPCWSTR source_url,
                                               unsigned int parse_attrs, JsValueRef *result)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%s, %p, %s, %#x, %p): stub\n", debugstr_w(script), (void *)source_ctx,
          debugstr_w(source_url), parse_attrs, result);
    if (err != JsNoError) return err;
    if (!script || !source_url || !result) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsRunScript(LPCWSTR script, JsSourceContext source_ctx, LPCWSTR source_url, JsValueRef *result)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%s, %p, %s, %p): stub\n", debugstr_w(script), (void *)source_ctx, debugstr_w(source_url), result);
    if (err != JsNoError) return err;
    if (!script || !source_url) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsSerializeScript(LPCWSTR script, BYTE *buffer, unsigned long *buffer_size)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%s, %p, %p): stub\n", debugstr_w(script), buffer, buffer_size);
    if (err != JsNoError) return err;
    if (!script || !buffer_size) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsParseSerializedScript(LPCWSTR script, BYTE *buffer, JsSourceContext source_ctx,
                                           LPCWSTR source_url, JsValueRef *result)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%s, %p, %p, %s, %p): stub\n", debugstr_w(script), buffer, (void *)source_ctx,
          debugstr_w(source_url), result);
    if (err != JsNoError) return err;
    if (!buffer || !result) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsParseSerializedScriptWithCallback(void *load_cb, void *unload_cb, BYTE *buffer,
                                                       JsSourceContext source_ctx, LPCWSTR source_url,
                                                       JsValueRef *result)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%p, %p, %p, %p, %s, %p): stub\n", load_cb, unload_cb, buffer, (void *)source_ctx,
          debugstr_w(source_url), result);
    if (err != JsNoError) return err;
    if (!load_cb || !buffer || !result) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsRunSerializedScript(LPCWSTR script, BYTE *buffer, JsSourceContext source_ctx,
                                         LPCWSTR source_url, JsValueRef *result)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%s, %p, %p, %s, %p): stub\n", debugstr_w(script), buffer, (void *)source_ctx,
          debugstr_w(source_url), result);
    if (err != JsNoError) return err;
    if (!buffer) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsRunSerializedScriptWithCallback(void *load_cb, void *unload_cb, BYTE *buffer,
                                                     JsSourceContext source_ctx, LPCWSTR source_url,
                                                     JsValueRef *result)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%p, %p, %p, %p, %s, %p): stub\n", load_cb, unload_cb, buffer, (void *)source_ctx,
          debugstr_w(source_url), result);
    if (err != JsNoError) return err;
    if (!load_cb || !buffer) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsValueToVariant(JsValueRef object, VARIANT *variant)
{
    struct chakra_value *v = object;
    if (!v || !variant) return JsErrorNullArgument;
    if (v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    VariantInit(variant);
    switch (v->type)
    {
    case JsUndefined:
        V_VT(variant) = VT_EMPTY;
        return JsNoError;
    case JsNull:
        V_VT(variant) = VT_NULL;
        return JsNoError;
    case JsBoolean:
        V_VT(variant) = VT_BOOL;
        V_BOOL(variant) = v->bool_val ? VARIANT_TRUE : VARIANT_FALSE;
        return JsNoError;
    case JsNumber:
        V_VT(variant) = VT_R8;
        V_R8(variant) = v->num_val;
        return JsNoError;
    case JsString:
        V_VT(variant) = VT_BSTR;
        V_BSTR(variant) = SysAllocStringLen(v->str_val, (UINT)v->str_len);
        return V_BSTR(variant) ? JsNoError : JsErrorOutOfMemory;
    default:
        return JsErrorNotImplemented;
    }
}

JsErrorCode WINAPI JsVariantToValue(VARIANT *variant, JsValueRef *value)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    if (err != JsNoError) return err;
    if (!variant || !value) return JsErrorNullArgument;

    switch (V_VT(variant))
    {
    case VT_EMPTY:
        *value = ctx->val_undefined;
        return JsNoError;
    case VT_NULL:
        *value = ctx->val_null;
        return JsNoError;
    case VT_BOOL:
        *value = V_BOOL(variant) ? ctx->val_true : ctx->val_false;
        return JsNoError;
    case VT_I4:
        return JsIntToNumber(V_I4(variant), value);
    case VT_R8:
        return JsDoubleToNumber(V_R8(variant), value);
    case VT_BSTR:
        return JsPointerToString(V_BSTR(variant) ? V_BSTR(variant) : L"",
                                 V_BSTR(variant) ? SysStringLen(V_BSTR(variant)) : 0, value);
    default:
        return JsErrorNotImplemented;
    }
}

JsErrorCode WINAPI JsInspectableToObject(void *inspectable, JsValueRef *value)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%p, %p): stub\n", inspectable, value);
    if (err != JsNoError) return err;
    if (!inspectable || !value) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsObjectToInspectable(JsValueRef value, void **inspectable)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%p, %p): stub\n", value, inspectable);
    if (err != JsNoError) return err;
    if (!value || !inspectable) return JsErrorNullArgument;
    *inspectable = NULL;
    return JsErrorNotImplemented;
}

HRESULT WINAPI JsVarAddRef(void *var)
{
    TRACE("(%p)\n", var);
    if (!var) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI JsVarRelease(void *var)
{
    TRACE("(%p)\n", var);
    if (!var) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI JsVarToExtension(void *var, void **ext)
{
    FIXME("(%p, %p): stub\n", var, ext);
    if (ext) *ext = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI JsVarToScriptDirect(void *var, void **direct)
{
    FIXME("(%p, %p): stub\n", var, direct);
    if (direct) *direct = NULL;
    return E_NOTIMPL;
}
