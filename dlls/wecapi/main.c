/*
 * Windows Event Collector API (wecapi.dll)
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
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(wecapi);

typedef HANDLE EC_HANDLE;
typedef HANDLE EC_OBJECT_ARRAY_PROPERTY_HANDLE;

#define EC_OPEN_EXISTING 0
#define EC_CREATE_NEW    1
#define EC_OPEN_ALWAYS   2

#define EC_VARIANT_TYPE_MASK  0x7f
#define EC_VARIANT_TYPE_ARRAY 0x80

typedef enum _EC_VARIANT_TYPE
{
    EcVarTypeNull = 0,
    EcVarTypeBoolean = 1,
    EcVarTypeUInt32 = 2,
    EcVarTypeDateTime = 3,
    EcVarTypeString = 4,
    EcVarObjectArrayPropertyHandle = 5,
} EC_VARIANT_TYPE;

typedef struct _EC_VARIANT
{
    union
    {
        BOOL BooleanVal;
        UINT32 UInt32Val;
        ULONGLONG DateTimeVal;
        LPCWSTR StringVal;
        PBYTE BinaryVal;
        BOOL *BooleanArr;
        INT32 *Int32Arr;
        LPWSTR *StringArr;
        EC_OBJECT_ARRAY_PROPERTY_HANDLE PropertyHandleVal;
    };
    DWORD Count;
    DWORD Type;
} EC_VARIANT, *PEC_VARIANT;

#define EC_SUBSCRIPTION_PROPERTY_MAX 32

#define EC_MAGIC_SUBSCRIPTION 0x45435342u /* 'ECSB' */
#define EC_MAGIC_ENUM         0x4543454Eu /* 'ECEN' */
#define EC_MAGIC_OBJARRAY     0x45434F41u /* 'ECOA' */

struct ec_handle_header
{
    DWORD magic;
};

struct ec_prop_slot
{
    BOOL present;
    DWORD type;
    DWORD count;
    BOOL bool_val;
    UINT32 uint32_val;
    ULONGLONG datetime_val;
    LPWSTR string_val;
};

struct ec_objarray_elem
{
    struct ec_prop_slot props[EC_SUBSCRIPTION_PROPERTY_MAX];
};

struct ec_objarray
{
    struct ec_handle_header hdr;
    struct ec_objarray_elem *elems;
    DWORD count;
    DWORD capacity;
};

struct ec_subscription_record
{
    struct list entry;
    LPWSTR name;
    struct ec_prop_slot props[EC_SUBSCRIPTION_PROPERTY_MAX];
    struct ec_objarray *event_sources;
};

struct ec_subscription_handle
{
    struct ec_handle_header hdr;
    LPWSTR name;
    DWORD access_mask;
    BOOL dirty;
    struct ec_prop_slot props[EC_SUBSCRIPTION_PROPERTY_MAX];
    struct ec_objarray *event_sources;
};

struct ec_enum_handle
{
    struct ec_handle_header hdr;
    LPWSTR *names;
    DWORD count;
    DWORD index;
};

static CRITICAL_SECTION wec_cs;
static CRITICAL_SECTION_DEBUG wec_cs_debug =
{
    0, 0, &wec_cs,
    { &wec_cs_debug.ProcessLocksList, &wec_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": wec_cs") }
};
static CRITICAL_SECTION wec_cs = { &wec_cs_debug, -1, 0, 0, 0, 0 };

static struct list subscription_store = LIST_INIT(subscription_store);

static LPWSTR ec_strdup_w(LPCWSTR src)
{
    SIZE_T len;
    LPWSTR dst;

    if (!src)
        return NULL;
    len = (lstrlenW(src) + 1) * sizeof(WCHAR);
    dst = HeapAlloc(GetProcessHeap(), 0, len);
    if (dst)
        memcpy(dst, src, len);
    return dst;
}

static void ec_prop_clear(struct ec_prop_slot *slot)
{
    if (slot->string_val)
    {
        HeapFree(GetProcessHeap(), 0, slot->string_val);
        slot->string_val = NULL;
    }
    memset(slot, 0, sizeof(*slot));
}

static BOOL ec_prop_copy_slot(struct ec_prop_slot *dst, const struct ec_prop_slot *src)
{
    ec_prop_clear(dst);
    *dst = *src;
    dst->string_val = NULL;
    if (src->string_val)
    {
        dst->string_val = ec_strdup_w(src->string_val);
        if (!dst->string_val)
        {
            memset(dst, 0, sizeof(*dst));
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL ec_prop_set_from_variant(struct ec_prop_slot *slot, const EC_VARIANT *var)
{
    DWORD base_type;

    if (!var)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    base_type = var->Type & EC_VARIANT_TYPE_MASK;
    ec_prop_clear(slot);
    slot->present = TRUE;
    slot->type = var->Type;
    slot->count = var->Count;

    switch (base_type)
    {
    case EcVarTypeNull:
        break;
    case EcVarTypeBoolean:
        slot->bool_val = var->BooleanVal ? TRUE : FALSE;
        break;
    case EcVarTypeUInt32:
        slot->uint32_val = var->UInt32Val;
        break;
    case EcVarTypeDateTime:
        slot->datetime_val = var->DateTimeVal;
        break;
    case EcVarTypeString:
        if (var->StringVal)
        {
            slot->string_val = ec_strdup_w(var->StringVal);
            if (!slot->string_val)
            {
                ec_prop_clear(slot);
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
        }
        break;
    default:
        break;
    }

    return TRUE;
}

static BOOL ec_prop_write_to_buffer(const struct ec_prop_slot *slot, DWORD buf_size,
                                    PEC_VARIANT buf, PDWORD buf_used)
{
    DWORD required = sizeof(EC_VARIANT);
    DWORD str_bytes = 0;

    if (!buf_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (slot->present && (slot->type & EC_VARIANT_TYPE_MASK) == EcVarTypeString && slot->string_val)
        str_bytes = (lstrlenW(slot->string_val) + 1) * sizeof(WCHAR);

    required += str_bytes;
    *buf_used = required;

    if (buf_size < required || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memset(buf, 0, required);
    if (!slot->present)
    {
        buf->Type = EcVarTypeNull;
        return TRUE;
    }

    buf->Type = slot->type;
    buf->Count = slot->count;

    switch (slot->type & EC_VARIANT_TYPE_MASK)
    {
    case EcVarTypeBoolean:
        buf->BooleanVal = slot->bool_val;
        break;
    case EcVarTypeUInt32:
        buf->UInt32Val = slot->uint32_val;
        break;
    case EcVarTypeDateTime:
        buf->DateTimeVal = slot->datetime_val;
        break;
    case EcVarTypeString:
        if (slot->string_val)
        {
            LPWSTR dst = (LPWSTR)(buf + 1);
            memcpy(dst, slot->string_val, str_bytes);
            buf->StringVal = dst;
        }
        break;
    default:
        break;
    }

    return TRUE;
}

static struct ec_objarray *ec_objarray_create(void)
{
    struct ec_objarray *arr;

    arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*arr));
    if (!arr)
        return NULL;
    arr->hdr.magic = EC_MAGIC_OBJARRAY;
    return arr;
}

static void ec_objarray_destroy(struct ec_objarray *arr)
{
    DWORD i, j;

    if (!arr)
        return;

    for (i = 0; i < arr->count; i++)
    {
        for (j = 0; j < EC_SUBSCRIPTION_PROPERTY_MAX; j++)
            ec_prop_clear(&arr->elems[i].props[j]);
    }
    HeapFree(GetProcessHeap(), 0, arr->elems);
    arr->hdr.magic = 0;
    HeapFree(GetProcessHeap(), 0, arr);
}

static struct ec_objarray *ec_objarray_clone(const struct ec_objarray *src)
{
    struct ec_objarray *dst;
    DWORD i, j;

    dst = ec_objarray_create();
    if (!dst || !src || !src->count)
        return dst;

    dst->elems = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, src->count * sizeof(*dst->elems));
    if (!dst->elems)
    {
        ec_objarray_destroy(dst);
        return NULL;
    }
    dst->count = src->count;
    dst->capacity = src->count;

    for (i = 0; i < src->count; i++)
    {
        for (j = 0; j < EC_SUBSCRIPTION_PROPERTY_MAX; j++)
        {
            if (!ec_prop_copy_slot(&dst->elems[i].props[j], &src->elems[i].props[j]))
            {
                ec_objarray_destroy(dst);
                return NULL;
            }
        }
    }
    return dst;
}

static struct ec_subscription_record *find_subscription_locked(LPCWSTR name)
{
    struct ec_subscription_record *rec;

    LIST_FOR_EACH_ENTRY(rec, &subscription_store, struct ec_subscription_record, entry)
    {
        if (!lstrcmpiW(rec->name, name))
            return rec;
    }
    return NULL;
}

static void free_subscription_record(struct ec_subscription_record *rec)
{
    DWORD i;

    if (!rec)
        return;
    for (i = 0; i < EC_SUBSCRIPTION_PROPERTY_MAX; i++)
        ec_prop_clear(&rec->props[i]);
    ec_objarray_destroy(rec->event_sources);
    HeapFree(GetProcessHeap(), 0, rec->name);
    HeapFree(GetProcessHeap(), 0, rec);
}

EC_HANDLE WINAPI EcOpenSubscriptionEnum(DWORD flags)
{
    struct ec_enum_handle *eh;
    struct ec_subscription_record *rec;
    DWORD count = 0, idx = 0;

    TRACE("(%#lx)\n", flags);

    if (flags != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    eh = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*eh));
    if (!eh)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    eh->hdr.magic = EC_MAGIC_ENUM;

    EnterCriticalSection(&wec_cs);
    LIST_FOR_EACH_ENTRY(rec, &subscription_store, struct ec_subscription_record, entry)
        count++;

    if (count)
    {
        eh->names = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(LPWSTR));
        if (!eh->names)
        {
            LeaveCriticalSection(&wec_cs);
            HeapFree(GetProcessHeap(), 0, eh);
            SetLastError(ERROR_OUTOFMEMORY);
            return NULL;
        }
        LIST_FOR_EACH_ENTRY(rec, &subscription_store, struct ec_subscription_record, entry)
        {
            eh->names[idx] = ec_strdup_w(rec->name);
            if (!eh->names[idx])
                break;
            idx++;
        }
        eh->count = idx;
    }
    LeaveCriticalSection(&wec_cs);

    return eh;
}

BOOL WINAPI EcEnumNextSubscription(EC_HANDLE subscription_enum, DWORD name_buf_size,
                                   LPWSTR name_buf, PDWORD name_buf_used)
{
    struct ec_enum_handle *eh = subscription_enum;
    DWORD needed;

    TRACE("(%p, %lu, %p, %p)\n", subscription_enum, name_buf_size, name_buf, name_buf_used);

    if (!eh || eh->hdr.magic != EC_MAGIC_ENUM || !name_buf_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (eh->index >= eh->count)
    {
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }

    needed = lstrlenW(eh->names[eh->index]) + 1;
    *name_buf_used = needed;

    if (name_buf_size < needed || !name_buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memcpy(name_buf, eh->names[eh->index], needed * sizeof(WCHAR));
    eh->index++;
    return TRUE;
}

EC_HANDLE WINAPI EcOpenSubscription(LPCWSTR subscription_name, DWORD access_mask, DWORD flags)
{
    struct ec_subscription_record *rec;
    struct ec_subscription_handle *sh;
    DWORD i;

    TRACE("(%s, %#lx, %#lx)\n", debugstr_w(subscription_name), access_mask, flags);

    if (!subscription_name || !subscription_name[0] ||
        (flags != EC_OPEN_EXISTING && flags != EC_CREATE_NEW && flags != EC_OPEN_ALWAYS))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    sh = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sh));
    if (!sh)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    sh->hdr.magic = EC_MAGIC_SUBSCRIPTION;
    sh->access_mask = access_mask;
    sh->name = ec_strdup_w(subscription_name);
    if (!sh->name)
    {
        HeapFree(GetProcessHeap(), 0, sh);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    EnterCriticalSection(&wec_cs);
    rec = find_subscription_locked(subscription_name);

    if (flags == EC_OPEN_EXISTING && !rec)
    {
        LeaveCriticalSection(&wec_cs);
        HeapFree(GetProcessHeap(), 0, sh->name);
        HeapFree(GetProcessHeap(), 0, sh);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return NULL;
    }
    if (flags == EC_CREATE_NEW && rec)
    {
        LeaveCriticalSection(&wec_cs);
        HeapFree(GetProcessHeap(), 0, sh->name);
        HeapFree(GetProcessHeap(), 0, sh);
        SetLastError(ERROR_ALREADY_EXISTS);
        return NULL;
    }

    if (rec)
    {
        for (i = 0; i < EC_SUBSCRIPTION_PROPERTY_MAX; i++)
            ec_prop_copy_slot(&sh->props[i], &rec->props[i]);
        sh->event_sources = ec_objarray_clone(rec->event_sources);
    }
    else
    {
        sh->event_sources = ec_objarray_create();
        sh->dirty = TRUE;
    }
    LeaveCriticalSection(&wec_cs);

    if (!sh->event_sources)
    {
        for (i = 0; i < EC_SUBSCRIPTION_PROPERTY_MAX; i++)
            ec_prop_clear(&sh->props[i]);
        HeapFree(GetProcessHeap(), 0, sh->name);
        HeapFree(GetProcessHeap(), 0, sh);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    return sh;
}

BOOL WINAPI EcSetSubscriptionProperty(EC_HANDLE subscription, DWORD property_id,
                                      DWORD flags, PEC_VARIANT property_value)
{
    struct ec_subscription_handle *sh = subscription;

    TRACE("(%p, %lu, %#lx, %p)\n", subscription, property_id, flags, property_value);

    if (flags != 0 || !sh || sh->hdr.magic != EC_MAGIC_SUBSCRIPTION ||
        property_id >= EC_SUBSCRIPTION_PROPERTY_MAX || !property_value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!ec_prop_set_from_variant(&sh->props[property_id], property_value))
        return FALSE;

    sh->dirty = TRUE;
    return TRUE;
}

BOOL WINAPI EcGetSubscriptionProperty(EC_HANDLE subscription, DWORD property_id, DWORD flags,
                                      DWORD buf_size, PEC_VARIANT buf, PDWORD buf_used)
{
    struct ec_subscription_handle *sh = subscription;

    TRACE("(%p, %lu, %#lx, %lu, %p, %p)\n", subscription, property_id, flags, buf_size, buf, buf_used);

    if (flags != 0 || !sh || sh->hdr.magic != EC_MAGIC_SUBSCRIPTION ||
        property_id >= EC_SUBSCRIPTION_PROPERTY_MAX || !buf_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    /* EcSubscriptionEventSources (property_id == 16) returns an object array handle */
    if (property_id == 16)
    {
        struct ec_objarray *clone;

        *buf_used = sizeof(EC_VARIANT);
        if (buf_size < sizeof(EC_VARIANT) || !buf)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        clone = ec_objarray_clone(sh->event_sources);
        if (!clone)
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        memset(buf, 0, sizeof(*buf));
        buf->Type = EcVarObjectArrayPropertyHandle;
        buf->PropertyHandleVal = clone;
        return TRUE;
    }

    return ec_prop_write_to_buffer(&sh->props[property_id], buf_size, buf, buf_used);
}

BOOL WINAPI EcSaveSubscription(EC_HANDLE subscription, DWORD flags)
{
    struct ec_subscription_handle *sh = subscription;
    struct ec_subscription_record *rec;
    DWORD i;

    TRACE("(%p, %#lx)\n", subscription, flags);

    if (flags != 0 || !sh || sh->hdr.magic != EC_MAGIC_SUBSCRIPTION)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&wec_cs);
    rec = find_subscription_locked(sh->name);
    if (!rec)
    {
        rec = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rec));
        if (!rec)
        {
            LeaveCriticalSection(&wec_cs);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        rec->name = ec_strdup_w(sh->name);
        if (!rec->name)
        {
            HeapFree(GetProcessHeap(), 0, rec);
            LeaveCriticalSection(&wec_cs);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        list_add_tail(&subscription_store, &rec->entry);
    }

    for (i = 0; i < EC_SUBSCRIPTION_PROPERTY_MAX; i++)
        ec_prop_copy_slot(&rec->props[i], &sh->props[i]);

    ec_objarray_destroy(rec->event_sources);
    rec->event_sources = ec_objarray_clone(sh->event_sources);
    sh->dirty = FALSE;
    LeaveCriticalSection(&wec_cs);

    return TRUE;
}

BOOL WINAPI EcDeleteSubscription(LPCWSTR subscription_name, DWORD flags)
{
    struct ec_subscription_record *rec;

    TRACE("(%s, %#lx)\n", debugstr_w(subscription_name), flags);

    if (flags != 0 || !subscription_name || !subscription_name[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&wec_cs);
    rec = find_subscription_locked(subscription_name);
    if (!rec)
    {
        LeaveCriticalSection(&wec_cs);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }
    list_remove(&rec->entry);
    LeaveCriticalSection(&wec_cs);

    free_subscription_record(rec);
    return TRUE;
}

BOOL WINAPI EcGetObjectArraySize(EC_OBJECT_ARRAY_PROPERTY_HANDLE object_array, PDWORD array_size)
{
    struct ec_objarray *arr = object_array;

    TRACE("(%p, %p)\n", object_array, array_size);

    if (!arr || arr->hdr.magic != EC_MAGIC_OBJARRAY || !array_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *array_size = arr->count;
    return TRUE;
}

BOOL WINAPI EcSetObjectArrayProperty(EC_OBJECT_ARRAY_PROPERTY_HANDLE object_array, DWORD property_id,
                                     DWORD array_index, DWORD flags, PEC_VARIANT property_value)
{
    struct ec_objarray *arr = object_array;

    TRACE("(%p, %lu, %lu, %#lx, %p)\n", object_array, property_id, array_index, flags, property_value);

    if (flags != 0 || !arr || arr->hdr.magic != EC_MAGIC_OBJARRAY ||
        property_id >= EC_SUBSCRIPTION_PROPERTY_MAX || array_index >= arr->count || !property_value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return ec_prop_set_from_variant(&arr->elems[array_index].props[property_id], property_value);
}

BOOL WINAPI EcGetObjectArrayProperty(EC_OBJECT_ARRAY_PROPERTY_HANDLE object_array, DWORD property_id,
                                     DWORD array_index, DWORD flags, DWORD buf_size,
                                     PEC_VARIANT buf, PDWORD buf_used)
{
    struct ec_objarray *arr = object_array;

    TRACE("(%p, %lu, %lu, %#lx, %lu, %p, %p)\n",
          object_array, property_id, array_index, flags, buf_size, buf, buf_used);

    if (flags != 0 || !arr || arr->hdr.magic != EC_MAGIC_OBJARRAY ||
        property_id >= EC_SUBSCRIPTION_PROPERTY_MAX || array_index >= arr->count || !buf_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return ec_prop_write_to_buffer(&arr->elems[array_index].props[property_id], buf_size, buf, buf_used);
}

BOOL WINAPI EcInsertObjectArrayElement(EC_OBJECT_ARRAY_PROPERTY_HANDLE object_array, DWORD array_index)
{
    struct ec_objarray *arr = object_array;
    struct ec_objarray_elem *new_elems;
    DWORD new_cap;

    TRACE("(%p, %lu)\n", object_array, array_index);

    if (!arr || arr->hdr.magic != EC_MAGIC_OBJARRAY || array_index > arr->count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (arr->count == arr->capacity)
    {
        new_cap = arr->capacity ? arr->capacity * 2 : 4;
        if (arr->elems)
            new_elems = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, arr->elems,
                                    new_cap * sizeof(*new_elems));
        else
            new_elems = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, new_cap * sizeof(*new_elems));
        if (!new_elems)
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        arr->elems = new_elems;
        arr->capacity = new_cap;
    }

    if (array_index < arr->count)
    {
        memmove(&arr->elems[array_index + 1], &arr->elems[array_index],
                (arr->count - array_index) * sizeof(*arr->elems));
    }
    memset(&arr->elems[array_index], 0, sizeof(*arr->elems));
    arr->count++;
    return TRUE;
}

BOOL WINAPI EcRemoveObjectArrayElement(EC_OBJECT_ARRAY_PROPERTY_HANDLE object_array, DWORD array_index)
{
    struct ec_objarray *arr = object_array;
    DWORD j;

    TRACE("(%p, %lu)\n", object_array, array_index);

    if (!arr || arr->hdr.magic != EC_MAGIC_OBJARRAY || array_index >= arr->count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (j = 0; j < EC_SUBSCRIPTION_PROPERTY_MAX; j++)
        ec_prop_clear(&arr->elems[array_index].props[j]);

    if (array_index + 1 < arr->count)
    {
        memmove(&arr->elems[array_index], &arr->elems[array_index + 1],
                (arr->count - array_index - 1) * sizeof(*arr->elems));
    }
    arr->count--;
    return TRUE;
}

BOOL WINAPI EcGetSubscriptionRunTimeStatus(LPCWSTR subscription_name, DWORD status_info_id,
                                           LPCWSTR event_source_name, DWORD flags,
                                           DWORD buf_size, PEC_VARIANT buf, PDWORD buf_used)
{
    struct ec_subscription_record *rec;

    FIXME("(%s, %lu, %s, %#lx, %lu, %p, %p) stub\n",
          debugstr_w(subscription_name), status_info_id, debugstr_w(event_source_name),
          flags, buf_size, buf, buf_used);

    if (flags != 0 || !subscription_name || !subscription_name[0] || !buf_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&wec_cs);
    rec = find_subscription_locked(subscription_name);
    LeaveCriticalSection(&wec_cs);

    if (!rec)
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }

    *buf_used = sizeof(EC_VARIANT);
    if (buf_size < sizeof(EC_VARIANT) || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memset(buf, 0, sizeof(*buf));
    buf->Type = EcVarTypeUInt32;
    buf->UInt32Val = 0; /* EcRuntimeStatusActiveStatusDisabled / 0 */
    return TRUE;
}

BOOL WINAPI EcRetrySubscription(LPCWSTR subscription_name, LPCWSTR event_source_name, DWORD flags)
{
    struct ec_subscription_record *rec;

    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(subscription_name), debugstr_w(event_source_name), flags);

    if (flags != 0 || !subscription_name || !subscription_name[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&wec_cs);
    rec = find_subscription_locked(subscription_name);
    LeaveCriticalSection(&wec_cs);

    if (!rec)
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI EcClose(EC_HANDLE object)
{
    struct ec_handle_header *hdr = object;
    DWORD i;

    TRACE("(%p)\n", object);

    if (!hdr)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (hdr->magic)
    {
    case EC_MAGIC_SUBSCRIPTION:
    {
        struct ec_subscription_handle *sh = object;
        for (i = 0; i < EC_SUBSCRIPTION_PROPERTY_MAX; i++)
            ec_prop_clear(&sh->props[i]);
        ec_objarray_destroy(sh->event_sources);
        HeapFree(GetProcessHeap(), 0, sh->name);
        sh->hdr.magic = 0;
        HeapFree(GetProcessHeap(), 0, sh);
        return TRUE;
    }
    case EC_MAGIC_ENUM:
    {
        struct ec_enum_handle *eh = object;
        for (i = 0; i < eh->count; i++)
            HeapFree(GetProcessHeap(), 0, eh->names[i]);
        HeapFree(GetProcessHeap(), 0, eh->names);
        eh->hdr.magic = 0;
        HeapFree(GetProcessHeap(), 0, eh);
        return TRUE;
    }
    case EC_MAGIC_OBJARRAY:
        ec_objarray_destroy(object);
        return TRUE;
    default:
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
}

BOOL WINAPI EcIsConfigRequired(PBOOL config_required)
{
    TRACE("(%p)\n", config_required);

    if (!config_required)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *config_required = FALSE;
    return TRUE;
}

BOOL WINAPI EcQuickConfig(void)
{
    FIXME("() stub\n");
    return TRUE;
}
