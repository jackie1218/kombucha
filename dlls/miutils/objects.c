/*
 * Management Infrastructure Utilities (miutils.dll) - MI/WMI object & conversion helpers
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
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "oleauto.h"
#include "wine/debug.h"

#include "miutils_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(miutils);

/* ============================================================================
 * CIMTYPE / MI_Type and Qualifier Flavor conversions
 * ============================================================================ */

HRESULT WINAPI CimTypeToType(LONG cim_type, MI_Type *mi_type)
{
    BOOL is_array = (cim_type & CIM_FLAG_ARRAY) != 0;
    MI_Type base;

    TRACE("(%#lx, %p)\n", cim_type, mi_type);
    if (!mi_type) return E_INVALIDARG;

    switch (cim_type & ~CIM_FLAG_ARRAY)
    {
    case CIM_BOOLEAN:   base = MI_BOOLEAN; break;
    case CIM_UINT8:     base = MI_UINT8; break;
    case CIM_SINT8:     base = MI_SINT8; break;
    case CIM_UINT16:    base = MI_UINT16; break;
    case CIM_SINT16:    base = MI_SINT16; break;
    case CIM_UINT32:    base = MI_UINT32; break;
    case CIM_SINT32:    base = MI_SINT32; break;
    case CIM_UINT64:    base = MI_UINT64; break;
    case CIM_SINT64:    base = MI_SINT64; break;
    case CIM_REAL32:    base = MI_REAL32; break;
    case CIM_REAL64:    base = MI_REAL64; break;
    case CIM_CHAR16:    base = MI_CHAR16; break;
    case CIM_DATETIME:  base = MI_DATETIME; break;
    case CIM_STRING:    base = MI_STRING; break;
    case CIM_REFERENCE: base = MI_REFERENCE; break;
    case CIM_OBJECT:    base = MI_INSTANCE; break;
    default:            return WBEM_E_TYPE_MISMATCH;
    }

    *mi_type = is_array ? (MI_Type)(base + 16) : base;
    return S_OK;
}

LONG WINAPI TypeToCimType(MI_Type mi_type)
{
    BOOL is_array = (mi_type >= MI_BOOLEANA && mi_type <= MI_INSTANCEA);
    MI_Type base = is_array ? (MI_Type)(mi_type - 16) : mi_type;
    LONG cim;

    TRACE("(%u)\n", mi_type);
    switch (base)
    {
    case MI_BOOLEAN:    cim = CIM_BOOLEAN; break;
    case MI_UINT8:      cim = CIM_UINT8; break;
    case MI_SINT8:      cim = CIM_SINT8; break;
    case MI_UINT16:     cim = CIM_UINT16; break;
    case MI_SINT16:     cim = CIM_SINT16; break;
    case MI_UINT32:     cim = CIM_UINT32; break;
    case MI_SINT32:     cim = CIM_SINT32; break;
    case MI_UINT64:     cim = CIM_UINT64; break;
    case MI_SINT64:     cim = CIM_SINT64; break;
    case MI_REAL32:     cim = CIM_REAL32; break;
    case MI_REAL64:     cim = CIM_REAL64; break;
    case MI_CHAR16:     cim = CIM_CHAR16; break;
    case MI_DATETIME:   cim = CIM_DATETIME; break;
    case MI_STRING:     cim = CIM_STRING; break;
    case MI_REFERENCE:  cim = CIM_REFERENCE; break;
    case MI_INSTANCE:   cim = CIM_OBJECT; break;
    default:            return 0;
    }

    return is_array ? (cim | CIM_FLAG_ARRAY) : cim;
}

LONG WINAPI QualifierFlavorToWMI(MI_Uint32 mi_flags)
{
    LONG wmi = 0;

    TRACE("(%#x)\n", mi_flags);
    if (mi_flags & 0x00000100) wmi |= 0x01; /* PROPAGATED / TOINSTANCE */
    if (mi_flags & 0x00000200) wmi |= 0x02; /* TOSUBCLASS */
    if (mi_flags & 0x00000040) wmi |= 0x10; /* DISABLEOVERRIDE */
    if (mi_flags & 0x00000080) wmi |= 0x80; /* AMENDED */
    return wmi;
}

HRESULT WINAPI WMIQualifierFlavorToMI(LONG wmi_flavor, MI_Uint32 *mi_flags)
{
    MI_Uint32 flags = 0;

    TRACE("(%#lx, %p)\n", wmi_flavor, mi_flags);
    if (!mi_flags) return E_INVALIDARG;
    if (wmi_flavor & 0x01) flags |= 0x00000100;
    if (wmi_flavor & 0x02) flags |= 0x00000200;
    if (wmi_flavor & 0x10) flags |= 0x00000040;
    if (wmi_flavor & 0x80) flags |= 0x00000080;
    *mi_flags = flags;
    return S_OK;
}

/* ============================================================================
 * Value / Variant / Comparison helpers
 * ============================================================================ */

void WINAPI ValueClear(MI_Type type, MI_Value *value)
{
    TRACE("(%u, %p)\n", type, value);
    if (!value) return;
    memset(value, 0, sizeof(*value));
}

MI_Boolean WINAPI CompareValue(const MI_Value *v1, const MI_Value *v2, MI_Type type)
{
    TRACE("(%p, %p, %u)\n", v1, v2, type);
    if (!v1 || !v2) return v1 == v2;
    switch (type)
    {
    case MI_BOOLEAN:    return v1->boolean == v2->boolean;
    case MI_UINT8:      return v1->uint8 == v2->uint8;
    case MI_SINT8:      return v1->sint8 == v2->sint8;
    case MI_UINT16:     return v1->uint16 == v2->uint16;
    case MI_SINT16:     return v1->sint16 == v2->sint16;
    case MI_UINT32:     return v1->uint32 == v2->uint32;
    case MI_SINT32:     return v1->sint32 == v2->sint32;
    case MI_UINT64:     return v1->uint64 == v2->uint64;
    case MI_SINT64:     return v1->sint64 == v2->sint64;
    case MI_REAL32:     return v1->real32 == v2->real32;
    case MI_REAL64:     return v1->real64 == v2->real64;
    case MI_CHAR16:     return v1->char16 == v2->char16;
    case MI_STRING:
        if (!v1->string || !v2->string) return v1->string == v2->string;
        return !wcscmp(v1->string, v2->string);
    default:
        return !memcmp(v1, v2, sizeof(*v1));
    }
}

HRESULT WINAPI CompareInstance(const void *inst1, const void *inst2, MI_Boolean *equal)
{
    FIXME("(%p, %p, %p)\n", inst1, inst2, equal);
    if (!equal) return E_INVALIDARG;
    *equal = (inst1 == inst2);
    return S_OK;
}

HRESULT WINAPI ValueToVariant(const MI_Value *value, MI_Type type, void *schema, VARIANT *variant,
        const WCHAR *ns, void *conv_ctx)
{
    TRACE("(%p, %u, %p, %p, %s, %p)\n", value, type, schema, variant, debugstr_w(ns), conv_ctx);
    if (!variant) return E_INVALIDARG;
    VariantInit(variant);
    if (!value)
    {
        V_VT(variant) = VT_NULL;
        return S_OK;
    }
    switch (type)
    {
    case MI_BOOLEAN:
        V_VT(variant) = VT_BOOL;
        V_BOOL(variant) = value->boolean ? VARIANT_TRUE : VARIANT_FALSE;
        return S_OK;
    case MI_UINT8:
        V_VT(variant) = VT_UI1;
        V_UI1(variant) = value->uint8;
        return S_OK;
    case MI_SINT8:
        V_VT(variant) = VT_I2;
        V_I2(variant) = value->sint8;
        return S_OK;
    case MI_UINT16:
        V_VT(variant) = VT_I4;
        V_I4(variant) = value->uint16;
        return S_OK;
    case MI_SINT16:
        V_VT(variant) = VT_I2;
        V_I2(variant) = value->sint16;
        return S_OK;
    case MI_UINT32:
    case MI_SINT32:
        V_VT(variant) = VT_I4;
        V_I4(variant) = value->sint32;
        return S_OK;
    case MI_REAL32:
        V_VT(variant) = VT_R4;
        V_R4(variant) = value->real32;
        return S_OK;
    case MI_REAL64:
        V_VT(variant) = VT_R8;
        V_R8(variant) = value->real64;
        return S_OK;
    case MI_STRING:
        V_VT(variant) = VT_BSTR;
        V_BSTR(variant) = value->string ? SysAllocString(value->string) : NULL;
        return S_OK;
    default:
        FIXME("unsupported MI_Type %u\n", type);
        return E_NOTIMPL;
    }
}

HRESULT WINAPI VariantToValue(void *batch, const VARIANT *variant, MI_Type type, void *schema,
        MI_Value *value, MI_Type *out_type, void *conv_ctx)
{
    TRACE("(%p, %p, %u, %p, %p, %p, %p)\n", batch, variant, type, schema, value, out_type, conv_ctx);
    if (!variant || !value) return E_INVALIDARG;
    memset(value, 0, sizeof(*value));
    if (out_type) *out_type = type;

    switch (V_VT(variant))
    {
    case VT_EMPTY:
    case VT_NULL:
        return S_OK;
    case VT_BOOL:
        value->boolean = (V_BOOL(variant) != VARIANT_FALSE) ? 1 : 0;
        if (out_type) *out_type = MI_BOOLEAN;
        return S_OK;
    case VT_UI1:
        value->uint8 = V_UI1(variant);
        if (out_type) *out_type = MI_UINT8;
        return S_OK;
    case VT_I2:
        value->sint16 = V_I2(variant);
        if (out_type) *out_type = MI_SINT16;
        return S_OK;
    case VT_I4:
        value->sint32 = V_I4(variant);
        if (out_type) *out_type = MI_SINT32;
        return S_OK;
    case VT_R4:
        value->real32 = V_R4(variant);
        if (out_type) *out_type = MI_REAL32;
        return S_OK;
    case VT_R8:
        value->real64 = V_R8(variant);
        if (out_type) *out_type = MI_REAL64;
        return S_OK;
    case VT_BSTR:
        value->string = V_BSTR(variant) ? OSC_Batch_Strdup((OSC_Batch *)batch, V_BSTR(variant)) : NULL;
        if (out_type) *out_type = MI_STRING;
        return S_OK;
    default:
        FIXME("unsupported VARTYPE %u\n", V_VT(variant));
        return E_NOTIMPL;
    }
}

HRESULT WINAPI VariantArrayToSafeArray(const VARIANT *arr, DWORD count, SAFEARRAY **out_sa)
{
    FIXME("(%p, %lu, %p)\n", arr, count, out_sa);
    if (out_sa) *out_sa = NULL;
    if (!out_sa) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI PropertyToVariant(const MI_Value *value, MI_Type type, void *schema, VARIANT *variant, void *conv_ctx)
{
    return ValueToVariant(value, type, schema, variant, NULL, conv_ctx);
}

/* ============================================================================
 * ClassCache, Class, RCClass, Instance & PropertySet helpers
 * ============================================================================ */

struct class_cache
{
    DWORD max_entries;
    DWORD flags;
};

MI_Result WINAPI ClassCache_New(DWORD max_entries, DWORD flags, void **out_cache)
{
    struct class_cache *cc;

    TRACE("(%lu, %#lx, %p)\n", max_entries, flags, out_cache);
    if (!out_cache) return MI_RESULT_INVALID_PARAMETER;
    *out_cache = NULL;

    cc = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*cc));
    if (!cc) return MI_RESULT_FAILED;
    cc->max_entries = max_entries;
    cc->flags = flags;
    *out_cache = cc;
    return MI_RESULT_OK;
}

void WINAPI ClassCache_Delete(void *cache)
{
    TRACE("(%p)\n", cache);
    if (cache) HeapFree(GetProcessHeap(), 0, cache);
}

MI_Result WINAPI ClassCache_AddClass(void *cache, const WCHAR *ns, const WCHAR *class_name, const void *cls)
{
    FIXME("(%p, %s, %s, %p)\n", cache, debugstr_w(ns), debugstr_w(class_name), cls);
    if (!cache || !class_name || !cls) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

MI_Result WINAPI ClassCache_GetClass(void *cache, const WCHAR *ns, const WCHAR *class_name,
        void **out_cls, void *reserved)
{
    FIXME("(%p, %s, %s, %p, %p)\n", cache, debugstr_w(ns), debugstr_w(class_name), out_cls, reserved);
    if (out_cls) *out_cls = NULL;
    if (!cache || !class_name || !out_cls) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

MI_Result WINAPI Class_New(const void *class_decl, const WCHAR *ns, const WCHAR *server,
        void *batch, void **out_class)
{
    FIXME("(%p, %s, %s, %p, %p)\n", class_decl, debugstr_w(ns), debugstr_w(server), batch, out_class);
    if (out_class) *out_class = NULL;
    if (!class_decl || !out_class) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_New(void *batch, const WCHAR *class_name, const WCHAR *super_class,
        const WCHAR *ns, DWORD flags, DWORD reserved, void *arg7, void **out_rc)
{
    FIXME("(%p, %s, %s, %s, %#lx, %#lx, %p, %p)\n", batch, debugstr_w(class_name),
            debugstr_w(super_class), debugstr_w(ns), flags, reserved, arg7, out_rc);
    if (out_rc) *out_rc = NULL;
    if (!class_name || !out_rc) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddClassQualifier(void *rc, const WCHAR *name, MI_Type type, MI_Value value, DWORD flavor)
{
    FIXME("(%p, %s, %u, ..., %#lx)\n", rc, debugstr_w(name), type, flavor);
    if (!rc || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddClassQualifierArray(void *rc, const WCHAR *name, MI_Type type,
        const void *arr, DWORD count, DWORD flavor)
{
    FIXME("(%p, %s, %u, %p, %lu, %#lx)\n", rc, debugstr_w(name), type, arr, count, flavor);
    if (!rc || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddClassQualifierArrayItem(void *rc, const WCHAR *name, MI_Value value)
{
    FIXME("(%p, %s, ...)\n", rc, debugstr_w(name));
    if (!rc || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddElement(void *rc, const WCHAR *name, MI_Type type, MI_Value value,
        DWORD value_exists, DWORD flags, const WCHAR *ref_class, const WCHAR *origin,
        const WCHAR *propagator, DWORD subscript)
{
    FIXME("(%p, %s, %u, ..., %lu, %#lx, %s, %s, %s, %lu)\n", rc, debugstr_w(name), type,
            value_exists, flags, debugstr_w(ref_class), debugstr_w(origin), debugstr_w(propagator), subscript);
    if (!rc || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddElementArray(void *rc, const WCHAR *name, MI_Type type, const void *arr,
        DWORD value_exists, DWORD flags, const WCHAR *ref_class, const WCHAR *origin,
        const WCHAR *propagator, DWORD subscript, void *arg11)
{
    FIXME("(%p, %s, %u, %p, %lu, %#lx, %s, %s, %s, %lu, %p)\n", rc, debugstr_w(name), type, arr,
            value_exists, flags, debugstr_w(ref_class), debugstr_w(origin), debugstr_w(propagator), subscript, arg11);
    if (!rc || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddElementArrayItem(void *rc, const WCHAR *name, MI_Value value)
{
    FIXME("(%p, %s, ...)\n", rc, debugstr_w(name));
    if (!rc || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddElementQualifier(void *rc, const WCHAR *elem_name, const WCHAR *qual_name,
        MI_Type type, MI_Value value, DWORD flavor)
{
    FIXME("(%p, %s, %s, %u, ..., %#lx)\n", rc, debugstr_w(elem_name), debugstr_w(qual_name), type, flavor);
    if (!rc || !elem_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddElementQualifierArray(void *rc, const WCHAR *elem_name, const WCHAR *qual_name,
        MI_Type type, const void *arr, DWORD count, DWORD flavor)
{
    FIXME("(%p, %s, %s, %u, %p, %lu, %#lx)\n", rc, debugstr_w(elem_name), debugstr_w(qual_name),
            type, arr, count, flavor);
    if (!rc || !elem_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddElementQualifierArrayItem(void *rc, const WCHAR *elem_name,
        const WCHAR *qual_name, MI_Value value)
{
    FIXME("(%p, %s, %s, ...)\n", rc, debugstr_w(elem_name), debugstr_w(qual_name));
    if (!rc || !elem_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethod(void *rc, const WCHAR *name, DWORD flags, const WCHAR *origin,
        const WCHAR *propagator, void *reserved)
{
    FIXME("(%p, %s, %#lx, %s, %s, %p)\n", rc, debugstr_w(name), flags, debugstr_w(origin),
            debugstr_w(propagator), reserved);
    if (!rc || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethodParameter(void *rc, const WCHAR *method_name, const WCHAR *param_name,
        MI_Type type, DWORD flags, const WCHAR *ref_class, const WCHAR *origin, void *arg8, DWORD arg9)
{
    FIXME("(%p, %s, %s, %u, %#lx, %s, %s, %p, %lu)\n", rc, debugstr_w(method_name),
            debugstr_w(param_name), type, flags, debugstr_w(ref_class), debugstr_w(origin), arg8, arg9);
    if (!rc || !method_name || !param_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethodParameterQualifier(void *rc, const WCHAR *method_name,
        const WCHAR *param_name, const WCHAR *qual_name, MI_Type type, MI_Value value, DWORD flavor)
{
    FIXME("(%p, %s, %s, %s, %u, ..., %#lx)\n", rc, debugstr_w(method_name), debugstr_w(param_name),
            debugstr_w(qual_name), type, flavor);
    if (!rc || !method_name || !param_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethodParameterQualifierArray(void *rc, const WCHAR *method_name,
        const WCHAR *param_name, const WCHAR *qual_name, MI_Type type, const void *arr, DWORD count, DWORD flavor)
{
    FIXME("(%p, %s, %s, %s, %u, %p, %lu, %#lx)\n", rc, debugstr_w(method_name), debugstr_w(param_name),
            debugstr_w(qual_name), type, arr, count, flavor);
    if (!rc || !method_name || !param_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethodParameterQualifierArrayItem(void *rc, const WCHAR *method_name,
        const WCHAR *param_name, const WCHAR *qual_name, MI_Value value)
{
    FIXME("(%p, %s, %s, %s, ...)\n", rc, debugstr_w(method_name), debugstr_w(param_name), debugstr_w(qual_name));
    if (!rc || !method_name || !param_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethodQualifier(void *rc, const WCHAR *method_name, const WCHAR *qual_name,
        MI_Type type, MI_Value value, DWORD flavor)
{
    FIXME("(%p, %s, %s, %u, ..., %#lx)\n", rc, debugstr_w(method_name), debugstr_w(qual_name), type, flavor);
    if (!rc || !method_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethodQualifierArray(void *rc, const WCHAR *method_name, const WCHAR *qual_name,
        MI_Type type, const void *arr, DWORD count, DWORD flavor)
{
    FIXME("(%p, %s, %s, %u, %p, %lu, %#lx)\n", rc, debugstr_w(method_name), debugstr_w(qual_name),
            type, arr, count, flavor);
    if (!rc || !method_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI RCClass_AddMethodQualifierArrayItem(void *rc, const WCHAR *method_name,
        const WCHAR *qual_name, MI_Value value)
{
    FIXME("(%p, %s, %s, ...)\n", rc, debugstr_w(method_name), debugstr_w(qual_name));
    if (!rc || !method_name || !qual_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI Instance_Construct(const void *class_decl, void *instance)
{
    FIXME("(%p, %p)\n", class_decl, instance);
    if (!class_decl || !instance) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI Instance_New(const void *class_decl, void **out_instance)
{
    FIXME("(%p, %p)\n", class_decl, out_instance);
    if (out_instance) *out_instance = NULL;
    if (!class_decl || !out_instance) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI Instance_Clone(const void *src, void **dst)
{
    FIXME("(%p, %p)\n", src, dst);
    if (dst) *dst = NULL;
    if (!src || !dst) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI Instance_InitDynamic(void **out_instance, const WCHAR *class_name, DWORD flags)
{
    FIXME("(%p, %s, %#lx)\n", out_instance, debugstr_w(class_name), flags);
    if (out_instance) *out_instance = NULL;
    if (!out_instance || !class_name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Boolean WINAPI Instance_IsDynamic(const void *instance)
{
    TRACE("(%p)\n", instance);
    return 0;
}

MI_Boolean WINAPI Instance_MatchKeys(const void *inst1, const void *inst2)
{
    TRACE("(%p, %p)\n", inst1, inst2);
    return inst1 && inst1 == inst2;
}

MI_Result WINAPI Instance_GetResourceURI(const void *instance, const WCHAR **uri)
{
    TRACE("(%p, %p)\n", instance, uri);
    if (uri) *uri = NULL;
    if (!instance || !uri) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

MI_Result WINAPI Instance_SetResourceURI(void *instance, const WCHAR *uri)
{
    FIXME("(%p, %s)\n", instance, debugstr_w(uri));
    if (!instance) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

MI_Result WINAPI Instance_SetServerName(void *instance, const WCHAR *server_name)
{
    FIXME("(%p, %s)\n", instance, debugstr_w(server_name));
    if (!instance) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

MI_Result WINAPI Instance_SetElementArray(void *instance, const WCHAR *name, MI_Type type,
        const void *arr, DWORD count, DWORD flags)
{
    FIXME("(%p, %s, %u, %p, %lu, %#lx)\n", instance, debugstr_w(name), type, arr, count, flags);
    if (!instance || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI Instance_SetElementArrayItem(void *instance, const WCHAR *name, MI_Value value)
{
    FIXME("(%p, %s, ...)\n", instance, debugstr_w(name));
    if (!instance || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI PropertySet_New(void **out_prop_set)
{
    FIXME("(%p)\n", out_prop_set);
    if (out_prop_set) *out_prop_set = NULL;
    if (!out_prop_set) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI CimError_Construct(void *instance)
{
    FIXME("(%p)\n", instance);
    if (!instance) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI CimErrorFromErrorCode(DWORD err_code, const WCHAR *err_type, const WCHAR *err_msg,
        void **out_cim_error)
{
    FIXME("(%#lx, %s, %s, %p)\n", err_code, debugstr_w(err_type), debugstr_w(err_msg), out_cim_error);
    if (out_cim_error) *out_cim_error = NULL;
    if (!out_cim_error) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

/* ============================================================================
 * Options, Config, Correlation, Schema & WMI conversion helpers
 * ============================================================================ */

MI_Result WINAPI Config_GetRegString(const WCHAR *subkey, const WCHAR *value_name, WCHAR **out_str)
{
    HKEY hkey;
    DWORD type = 0, size = 0;
    WCHAR *buf;
    LSTATUS st;

    TRACE("(%s, %s, %p)\n", debugstr_w(subkey), debugstr_w(value_name), out_str);
    if (out_str) *out_str = NULL;
    if (!subkey || !value_name || !out_str) return MI_RESULT_INVALID_PARAMETER;

    st = RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey, 0, KEY_READ, &hkey);
    if (st != ERROR_SUCCESS) return MI_RESULT_NOT_FOUND;

    st = RegQueryValueExW(hkey, value_name, NULL, &type, NULL, &size);
    if (st != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || !size)
    {
        RegCloseKey(hkey);
        return MI_RESULT_NOT_FOUND;
    }

    buf = HeapAlloc(GetProcessHeap(), 0, size + sizeof(WCHAR));
    if (!buf)
    {
        RegCloseKey(hkey);
        return MI_RESULT_FAILED;
    }
    st = RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)buf, &size);
    RegCloseKey(hkey);
    if (st != ERROR_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, buf);
        return MI_RESULT_NOT_FOUND;
    }
    buf[size / sizeof(WCHAR)] = 0;
    *out_str = buf;
    return MI_RESULT_OK;
}

MI_Result WINAPI Config_GetProtocolHandlerDetails(const WCHAR *protocol, void *arg2, void *arg3,
        void *arg4, void *arg5)
{
    FIXME("(%s, %p, %p, %p, %p)\n", debugstr_w(protocol), arg2, arg3, arg4, arg5);
    if (!protocol) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

HRESULT WINAPI CreateConversionContext(void *arg1, void **out_ctx)
{
    FIXME("(%p, %p)\n", arg1, out_ctx);
    if (out_ctx) *out_ctx = NULL;
    if (!out_ctx) return E_INVALIDARG;
    return E_NOTIMPL;
}

MI_Result WINAPI DestinationOptions_Create(void *arg1, void *options)
{
    FIXME("(%p, %p)\n", arg1, options);
    if (!options) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI DestinationOptions_Duplicate(const void *src, void *dst)
{
    FIXME("(%p, %p)\n", src, dst);
    if (!src || !dst) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI DestinationOptions_MigrateOptions(void *arg1, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p)\n", arg1, arg2, arg3, arg4);
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI OperationOptions_Create(void *arg1, DWORD must_understand, void *options)
{
    FIXME("(%p, %lu, %p)\n", arg1, must_understand, options);
    if (!options) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI OperationOptions_CopyOptions(const void *src, void *dst)
{
    FIXME("(%p, %p)\n", src, dst);
    if (!src || !dst) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI OperationOptions_MigrateOptions(void *src, void *dst)
{
    FIXME("(%p, %p)\n", src, dst);
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI SubscriptionDeliveryOptions_Create(void *arg1, DWORD delivery_type, void *options)
{
    FIXME("(%p, %lu, %p)\n", arg1, delivery_type, options);
    if (!options) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

MI_Result WINAPI SubscriptionDeliveryOptions_MigrateOptions(void *src, void *dst)
{
    FIXME("(%p, %p)\n", src, dst);
    return MI_RESULT_NOT_SUPPORTED;
}

void * WINAPI Options_FindValue(const void *options, const WCHAR *name)
{
    TRACE("(%p, %s)\n", options, debugstr_w(name));
    return NULL;
}

HRESULT WINAPI OptionsValueToContextValue(void *wbem_ctx, const WCHAR *name, const MI_Value *value,
        MI_Type type, void *arg5, void *arg6)
{
    FIXME("(%p, %s, %p, %u, %p, %p)\n", wbem_ctx, debugstr_w(name), value, type, arg5, arg6);
    if (!wbem_ctx || !name) return E_INVALIDARG;
    return E_NOTIMPL;
}

const void * WINAPI FindClassDecl(const void *schema_decl, const WCHAR *class_name)
{
    TRACE("(%p, %s)\n", schema_decl, debugstr_w(class_name));
    return NULL;
}

const void * WINAPI FindMethodDecl(const void *class_decl, const WCHAR *method_name)
{
    TRACE("(%p, %s)\n", class_decl, debugstr_w(method_name));
    return NULL;
}

HRESULT WINAPI FindQualifierInWMIObject(void *wbem_obj, const WCHAR *qual_name, VARIANT *value, LONG *flavor)
{
    FIXME("(%p, %s, %p, %p)\n", wbem_obj, debugstr_w(qual_name), value, flavor);
    if (!wbem_obj || !qual_name) return E_INVALIDARG;
    return WBEM_E_NOT_FOUND;
}

HRESULT WINAPI GetCorrelationId(WCHAR **out_id)
{
    TRACE("(%p)\n", out_id);
    if (!out_id) return E_INVALIDARG;
    *out_id = NULL;
    return S_OK;
}

HRESULT WINAPI SetCorrelationIdToWbemContext(void *wbem_ctx, const WCHAR *corr_id)
{
    FIXME("(%p, %s)\n", wbem_ctx, debugstr_w(corr_id));
    if (!wbem_ctx || !corr_id) return WBEM_E_INVALID_PARAMETER;
    return S_OK;
}

HRESULT WINAPI SetModifiedPropertyNamesToContext(void *wbem_ctx, const void *inst)
{
    FIXME("(%p, %p)\n", wbem_ctx, inst);
    if (!wbem_ctx || !inst) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI GetMethodParameters(void *wbem_class, const WCHAR *method_name, const WCHAR *param_type,
        void *arg4, void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%p, %s, %s, %p, %p, %p, %p, %p)\n", wbem_class, debugstr_w(method_name),
            debugstr_w(param_type), arg4, arg5, arg6, arg7, arg8);
    if (!wbem_class || !method_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI GetReferenceFromWMIObjectPath(void *schema, const WCHAR *obj_path, void **out_inst, void *conv_ctx)
{
    FIXME("(%p, %s, %p, %p)\n", schema, debugstr_w(obj_path), out_inst, conv_ctx);
    if (out_inst) *out_inst = NULL;
    if (!obj_path || !out_inst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI InstanceToWMIEvent(const void *inst, void *schema, void **out_wbem_obj, void *conv_ctx)
{
    FIXME("(%p, %p, %p, %p)\n", inst, schema, out_wbem_obj, conv_ctx);
    if (out_wbem_obj) *out_wbem_obj = NULL;
    if (!inst || !out_wbem_obj) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI InstanceToWMIExtendedStatus(const void *inst, void *schema, void **out_wbem_obj, void *conv_ctx)
{
    FIXME("(%p, %p, %p, %p)\n", inst, schema, out_wbem_obj, conv_ctx);
    if (out_wbem_obj) *out_wbem_obj = NULL;
    if (!inst || !out_wbem_obj) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI InstanceToWMIObject(const void *inst, void *schema, void **out_wbem_obj,
        void *arg4, void *arg5, DWORD flags)
{
    FIXME("(%p, %p, %p, %p, %p, %#lx)\n", inst, schema, out_wbem_obj, arg4, arg5, flags);
    if (out_wbem_obj) *out_wbem_obj = NULL;
    if (!inst || !out_wbem_obj) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI IsLifeCycleIndicationQuery(const WCHAR *dialect, const WCHAR *query, BOOL *is_lifecycle)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(dialect), debugstr_w(query), is_lifecycle);
    if (!is_lifecycle) return E_INVALIDARG;
    *is_lifecycle = FALSE;
    if (!query) return E_INVALIDARG;
    if (wcsstr(query, L"__InstanceCreationEvent") ||
        wcsstr(query, L"__InstanceDeletionEvent") ||
        wcsstr(query, L"__InstanceModificationEvent") ||
        wcsstr(query, L"__InstanceOperationEvent"))
    {
        *is_lifecycle = TRUE;
    }
    return S_OK;
}

HRESULT WINAPI ParametersToWMIObject(void *arg1, const WCHAR *arg2, const WCHAR *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7, void *arg8, void *arg9, void *arg10)
{
    FIXME("(%p, %s, %s, %p, %p, %p, %p, %p, %p, %p)\n", arg1, debugstr_w(arg2), debugstr_w(arg3),
            arg4, arg5, arg6, arg7, arg8, arg9, arg10);
    return E_NOTIMPL;
}

HRESULT WINAPI SetProperties(const void *inst, void *wbem_obj, void *schema, void *arg4, void *arg5, DWORD flags)
{
    FIXME("(%p, %p, %p, %p, %p, %#lx)\n", inst, wbem_obj, schema, arg4, arg5, flags);
    if (!inst || !wbem_obj) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WMIEventToCIMIndication(void *wbem_obj, void *schema, void **out_inst)
{
    FIXME("(%p, %p, %p)\n", wbem_obj, schema, out_inst);
    if (out_inst) *out_inst = NULL;
    if (!wbem_obj || !out_inst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WMIExtendedObjectToInstance(void *wbem_obj, void *schema, void **out_inst,
        void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p)\n", wbem_obj, schema, out_inst, arg4, arg5);
    if (out_inst) *out_inst = NULL;
    if (!wbem_obj || !out_inst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WMIObjectToClass(void *wbem_obj, void *schema, void **out_class, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p)\n", wbem_obj, schema, out_class, arg4, arg5);
    if (out_class) *out_class = NULL;
    if (!wbem_obj || !out_class) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WMIObjectToInstance(void *wbem_obj, void *schema, void **out_inst, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p)\n", wbem_obj, schema, out_inst, arg4, arg5, arg6, arg7);
    if (out_inst) *out_inst = NULL;
    if (!wbem_obj || !out_inst) return E_INVALIDARG;
    return E_NOTIMPL;
}
