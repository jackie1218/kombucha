/*
 * In-memory property store, MS-PROPSTORE (1SPS) serialization,
 * and IPropertySetStorage adapter implementation
 *
 * Copyright 2012 Vincent Povirk for CodeWeavers
 * Copyright 2026 Kombucha contributors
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

#define COBJMACROS

#include <stdarg.h>
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "objbase.h"
#include "oleauto.h"
#include "rpcproxy.h"
#include "propsys.h"
#include "propkey.h"
#include "propvarutil.h"
#include "wine/debug.h"
#include "wine/list.h"

#include "initguid.h"
#include "propsys_private.h"

DEFINE_GUID(FMTID_NamedProperties, 0xd5cdd505, 0x2e9c, 0x101b, 0x93, 0x97, 0x08, 0x00, 0x2b, 0x2c, 0xf9, 0xae);

WINE_DEFAULT_DEBUG_CHANNEL(propsys);

#define SPS_VERSION_1SPS    0x53505331u
#define SPS_MAX_STORAGE_LEN 0x08000000u

typedef struct
{
    struct list entry;
    GUID fmtid;
    DWORD pid;
    PROPVARIANT propvar;
    PSC_STATE state;
} propstore_value;

typedef struct
{
    struct list entry;
    GUID fmtid;
    struct list values; /* list of propstore_value */
    DWORD count;
} propstore_format;

typedef struct
{
    struct list entry;
    WCHAR *name;
    PROPVARIANT propvar;
} propstore_named_value;

/*
 * COM identity note:
 * IPersistSerializedPropStorage2 is placed at offset 0 so it acts as the
 * canonical IUnknown pointer, while IPropertyStoreCache/IPropertyStore sits at
 * a secondary offset (matching native COM identity rules).
 */
typedef struct
{
    IPersistSerializedPropStorage2 IPersistSerializedPropStorage2_iface;
    IPropertyStoreCache IPropertyStoreCache_iface;
    INamedPropertyStore INamedPropertyStore_iface;
    IPersistStream IPersistStream_iface;
    IPropertyBag IPropertyBag_iface;
    IMarshal IMarshal_iface;
    LONG ref;
    CRITICAL_SECTION lock;
    PERSIST_SPROPSTORE_FLAGS flags;
    BOOL marshal_by_value;
    BOOL dirty;
    struct list formats; /* list of propstore_format */
    DWORD total_count;
    DWORD format_count;
    propstore_value **val_ht;
    DWORD val_ht_size;
    propstore_format **fmt_ht;
    DWORD fmt_ht_size;
    PROPERTYKEY *index_keys;
    DWORD index_cap;
    BOOL index_valid;
    struct list named;   /* list of propstore_named_value */
    DWORD named_count;
} PropertyStore;

static inline DWORD propstore_hash_guid(const GUID *guid)
{
    DWORD parts[4];
    DWORD h;
    memcpy(parts, guid, sizeof(parts));
    h = parts[0] ^ (parts[1] * 0x9e3779b1u) ^ (parts[2] * 0x85ebca77u) ^ (parts[3] * 0xc2b2ae3du);
    h ^= h >> 16;
    h *= 0x45d9f3bu;
    h ^= h >> 16;
    return h;
}

static inline DWORD propstore_hash_key(REFPROPERTYKEY key)
{
    DWORD h = propstore_hash_guid(&key->fmtid) ^ (key->pid * 0x9e3779b1u);
    h ^= h >> 16;
    h *= 0x45d9f3bu;
    h ^= h >> 16;
    return h;
}

static void propstore_val_ht_insert(PropertyStore *This, propstore_value *val)
{
    PROPERTYKEY key;
    DWORD mask, slot;

    if (!This->val_ht || (This->total_count + 1) * 4 >= This->val_ht_size * 3)
    {
        DWORD new_size = This->val_ht_size ? This->val_ht_size * 2 : 32;
        propstore_value **new_ht;
        propstore_format *fmt;
        propstore_value *v;

        while (new_size < (This->total_count + 1) * 2) new_size *= 2;
        new_ht = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, new_size * sizeof(*new_ht));
        if (!new_ht)
        {
            HeapFree(GetProcessHeap(), 0, This->val_ht);
            This->val_ht = NULL;
            This->val_ht_size = 0;
            return;
        }

        mask = new_size - 1;
        LIST_FOR_EACH_ENTRY(fmt, &This->formats, propstore_format, entry)
        {
            LIST_FOR_EACH_ENTRY(v, &fmt->values, propstore_value, entry)
            {
                key.fmtid = v->fmtid;
                key.pid = v->pid;
                slot = propstore_hash_key(&key) & mask;
                while (new_ht[slot]) slot = (slot + 1) & mask;
                new_ht[slot] = v;
            }
        }
        HeapFree(GetProcessHeap(), 0, This->val_ht);
        This->val_ht = new_ht;
        This->val_ht_size = new_size;
        return;
    }

    key.fmtid = val->fmtid;
    key.pid = val->pid;
    mask = This->val_ht_size - 1;
    slot = propstore_hash_key(&key) & mask;
    while (This->val_ht[slot])
    {
        if (This->val_ht[slot] == val) return;
        slot = (slot + 1) & mask;
    }
    This->val_ht[slot] = val;
}

static void propstore_fmt_ht_insert(PropertyStore *This, propstore_format *fmt_new)
{
    DWORD mask, slot;

    if (!This->fmt_ht || (This->format_count + 1) * 4 >= This->fmt_ht_size * 3)
    {
        DWORD new_size = This->fmt_ht_size ? This->fmt_ht_size * 2 : 16;
        propstore_format **new_ht;
        propstore_format *f;

        while (new_size < (This->format_count + 1) * 2) new_size *= 2;
        new_ht = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, new_size * sizeof(*new_ht));
        if (!new_ht)
        {
            HeapFree(GetProcessHeap(), 0, This->fmt_ht);
            This->fmt_ht = NULL;
            This->fmt_ht_size = 0;
            return;
        }

        mask = new_size - 1;
        LIST_FOR_EACH_ENTRY(f, &This->formats, propstore_format, entry)
        {
            slot = propstore_hash_guid(&f->fmtid) & mask;
            while (new_ht[slot]) slot = (slot + 1) & mask;
            new_ht[slot] = f;
        }
        HeapFree(GetProcessHeap(), 0, This->fmt_ht);
        This->fmt_ht = new_ht;
        This->fmt_ht_size = new_size;
        return;
    }

    mask = This->fmt_ht_size - 1;
    slot = propstore_hash_guid(&fmt_new->fmtid) & mask;
    while (This->fmt_ht[slot])
    {
        if (This->fmt_ht[slot] == fmt_new) return;
        slot = (slot + 1) & mask;
    }
    This->fmt_ht[slot] = fmt_new;
}

static void propstore_rebuild_indices_locked(PropertyStore *This)
{
    propstore_format *fmt;
    propstore_value *val;

    HeapFree(GetProcessHeap(), 0, This->val_ht);
    This->val_ht = NULL;
    This->val_ht_size = 0;
    HeapFree(GetProcessHeap(), 0, This->fmt_ht);
    This->fmt_ht = NULL;
    This->fmt_ht_size = 0;
    This->index_valid = FALSE;
    This->total_count = 0;
    This->format_count = 0;

    LIST_FOR_EACH_ENTRY(fmt, &This->formats, propstore_format, entry)
    {
        This->format_count++;
        LIST_FOR_EACH_ENTRY(val, &fmt->values, propstore_value, entry)
        {
            val->fmtid = fmt->fmtid;
            This->total_count++;
        }
    }

    if (This->format_count)
        propstore_fmt_ht_insert(This, LIST_ENTRY(list_head(&This->formats), propstore_format, entry));
    if (This->total_count)
    {
        LIST_FOR_EACH_ENTRY(fmt, &This->formats, propstore_format, entry)
        {
            if (!list_empty(&fmt->values))
            {
                propstore_val_ht_insert(This, LIST_ENTRY(list_head(&fmt->values), propstore_value, entry));
                break;
            }
        }
    }
}

static inline PropertyStore *impl_from_IPersistSerializedPropStorage2(IPersistSerializedPropStorage2 *iface)
{
    return CONTAINING_RECORD(iface, PropertyStore, IPersistSerializedPropStorage2_iface);
}

static inline PropertyStore *impl_from_IPropertyStoreCache(IPropertyStoreCache *iface)
{
    return CONTAINING_RECORD(iface, PropertyStore, IPropertyStoreCache_iface);
}

static inline PropertyStore *impl_from_INamedPropertyStore(INamedPropertyStore *iface)
{
    return CONTAINING_RECORD(iface, PropertyStore, INamedPropertyStore_iface);
}

static inline PropertyStore *impl_from_IPersistStream(IPersistStream *iface)
{
    return CONTAINING_RECORD(iface, PropertyStore, IPersistStream_iface);
}

static inline PropertyStore *impl_from_IPropertyBag(IPropertyBag *iface)
{
    return CONTAINING_RECORD(iface, PropertyStore, IPropertyBag_iface);
}

static inline PropertyStore *impl_from_IMarshal(IMarshal *iface)
{
    return CONTAINING_RECORD(iface, PropertyStore, IMarshal_iface);
}

static void destroy_format(propstore_format *format)
{
    propstore_value *cursor, *cursor2;
    LIST_FOR_EACH_ENTRY_SAFE(cursor, cursor2, &format->values, propstore_value, entry)
    {
        PropVariantClear(&cursor->propvar);
        HeapFree(GetProcessHeap(), 0, cursor);
    }
    HeapFree(GetProcessHeap(), 0, format);
}

static void destroy_formats_list(struct list *formats)
{
    propstore_format *cursor, *cursor2;
    LIST_FOR_EACH_ENTRY_SAFE(cursor, cursor2, formats, propstore_format, entry)
    {
        list_remove(&cursor->entry);
        destroy_format(cursor);
    }
}

static void destroy_named_list(struct list *named)
{
    propstore_named_value *cursor, *cursor2;
    LIST_FOR_EACH_ENTRY_SAFE(cursor, cursor2, named, propstore_named_value, entry)
    {
        list_remove(&cursor->entry);
        PropVariantClear(&cursor->propvar);
        HeapFree(GetProcessHeap(), 0, cursor->name);
        HeapFree(GetProcessHeap(), 0, cursor);
    }
}

static HRESULT propstore_qi_common(PropertyStore *This, REFIID iid, void **ppv)
{
    TRACE("(%p, %s, %p)\n", This, debugstr_guid(iid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;

    if (IsEqualIID(&IID_IUnknown, iid) ||
        IsEqualIID(&IID_IPersistSerializedPropStorage, iid) ||
        IsEqualIID(&IID_IPersistSerializedPropStorage2, iid))
    {
        *ppv = &This->IPersistSerializedPropStorage2_iface;
    }
    else if (IsEqualIID(&IID_IPropertyStore, iid) ||
             IsEqualIID(&IID_IPropertyStoreCache, iid))
    {
        *ppv = &This->IPropertyStoreCache_iface;
    }
    else if (IsEqualIID(&IID_INamedPropertyStore, iid))
    {
        *ppv = &This->INamedPropertyStore_iface;
    }
    else if (IsEqualIID(&IID_IPersist, iid) ||
             IsEqualIID(&IID_IPersistStream, iid))
    {
        *ppv = &This->IPersistStream_iface;
    }
    else if (IsEqualIID(&IID_IPropertyBag, iid))
    {
        *ppv = &This->IPropertyBag_iface;
    }
    else if (This->marshal_by_value && IsEqualIID(&IID_IMarshal, iid))
    {
        *ppv = &This->IMarshal_iface;
    }
    else if (!This->marshal_by_value && IsEqualIID(&IID_IAgileObject, iid))
    {
        *ppv = &This->IPersistSerializedPropStorage2_iface;
    }
    else
    {
        TRACE("No interface for %s\n", debugstr_guid(iid));
        return E_NOINTERFACE;
    }

    IUnknown_AddRef((IUnknown *)*ppv);
    return S_OK;
}

static ULONG propstore_addref_common(PropertyStore *This)
{
    ULONG ref = InterlockedIncrement(&This->ref);
    TRACE("(%p) refcount=%lu\n", This, ref);
    return ref;
}

static ULONG propstore_release_common(PropertyStore *This)
{
    ULONG ref = InterlockedDecrement(&This->ref);
    TRACE("(%p) refcount=%lu\n", This, ref);

    if (ref == 0)
    {
        This->lock.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection(&This->lock);
        destroy_formats_list(&This->formats);
        destroy_named_list(&This->named);
        HeapFree(GetProcessHeap(), 0, This->val_ht);
        HeapFree(GetProcessHeap(), 0, This->fmt_ht);
        HeapFree(GetProcessHeap(), 0, This->index_keys);
        HeapFree(GetProcessHeap(), 0, This);
    }
    return ref;
}

/* =========================================================================
 * MS-PROPSTORE (1SPS) Serialization & Validation
 * ========================================================================= */

static HRESULT sps_validate_buffer(const BYTE *buf, DWORD cb)
{
    DWORD pos = 0;
    BOOL saw_terminator = FALSE;

    if (cb == 0)
        return S_OK;
    if (!buf)
        return E_POINTER;
    if (cb > SPS_MAX_STORAGE_LEN)
        return HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT);
    if (cb < sizeof(DWORD))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    while (pos <= cb - sizeof(DWORD))
    {
        DWORD storage_size, version, vpos, vend;
        GUID fmtid;
        BOOL is_named;
        BOOL saw_val_term = FALSE;

        memcpy(&storage_size, buf + pos, sizeof(DWORD));
        if (storage_size == 0)
        {
            saw_terminator = TRUE;
            break;
        }
        if (storage_size < 28 || storage_size > cb - pos)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

        memcpy(&version, buf + pos + 4, sizeof(DWORD));
        if (version != SPS_VERSION_1SPS)
            return STG_E_OLDFORMAT;

        memcpy(&fmtid, buf + pos + 8, sizeof(GUID));
        is_named = IsEqualGUID(&fmtid, &FMTID_NamedProperties);

        vpos = pos + 24;
        vend = pos + storage_size;

        while (vpos <= vend - sizeof(DWORD))
        {
            DWORD val_size;
            memcpy(&val_size, buf + vpos, sizeof(DWORD));
            if (val_size == 0)
            {
                saw_val_term = TRUE;
                vpos += sizeof(DWORD);
                break;
            }
            if (val_size < 9 || val_size > vend - vpos)
                return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

            if (is_named)
            {
                DWORD cb_name;
                WCHAR term = 1;
                memcpy(&cb_name, buf + vpos + 4, sizeof(DWORD));
                if (cb_name < sizeof(WCHAR) || (cb_name & 1) || cb_name > val_size - 9)
                    return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
                memcpy(&term, buf + vpos + 9 + cb_name - sizeof(WCHAR), sizeof(WCHAR));
                if (term != 0)
                    return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
                if (val_size - 9 - cb_name < sizeof(DWORD))
                    return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
            }
            else
            {
                if (val_size - 9 < sizeof(DWORD))
                    return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
            }

            vpos += val_size;
        }

        if (!saw_val_term)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

        pos += storage_size;
    }

    if (!saw_terminator)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    return S_OK;
}

static HRESULT deserialize_aligned_propvar(const BYTE *src, ULONG cb, PROPVARIANT *out)
{
    BYTE *aligned;
    HRESULT hr;

    if (cb < sizeof(DWORD))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    if (((ULONG_PTR)src & 3) == 0)
        return StgDeserializePropVariant((const SERIALIZEDPROPERTYVALUE *)src, cb, out);

    aligned = malloc(cb);
    if (!aligned)
        return E_OUTOFMEMORY;
    memcpy(aligned, src, cb);
    hr = StgDeserializePropVariant((const SERIALIZEDPROPERTYVALUE *)aligned, cb, out);
    free(aligned);
    return hr;
}

static HRESULT sps_deserialize_into_lists(const BYTE *buf, DWORD cb,
                                          struct list *formats, struct list *named, DWORD *named_count)
{
    DWORD pos = 0;
    HRESULT hr;

    hr = sps_validate_buffer(buf, cb);
    if (FAILED(hr))
        return hr;

    if (cb == 0)
        return S_OK;

    while (pos <= cb - sizeof(DWORD))
    {
        DWORD storage_size, vpos, vend;
        GUID fmtid;
        BOOL is_named;
        propstore_format *fmt = NULL;

        memcpy(&storage_size, buf + pos, sizeof(DWORD));
        if (storage_size == 0)
            break;

        memcpy(&fmtid, buf + pos + 8, sizeof(GUID));
        is_named = IsEqualGUID(&fmtid, &FMTID_NamedProperties);

        if (!is_named)
        {
            propstore_format *cursor;
            LIST_FOR_EACH_ENTRY(cursor, formats, propstore_format, entry)
            {
                if (IsEqualGUID(&cursor->fmtid, &fmtid))
                {
                    fmt = cursor;
                    break;
                }
            }
            if (!fmt)
            {
                fmt = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*fmt));
                if (!fmt) return E_OUTOFMEMORY;
                fmt->fmtid = fmtid;
                list_init(&fmt->values);
                list_add_tail(formats, &fmt->entry);
            }
        }

        vpos = pos + 24;
        vend = pos + storage_size;

        while (vpos <= vend - sizeof(DWORD))
        {
            DWORD val_size;
            memcpy(&val_size, buf + vpos, sizeof(DWORD));
            if (val_size == 0)
                break;

            if (is_named)
            {
                DWORD cb_name;
                PROPVARIANT pv;
                propstore_named_value *nv;

                memcpy(&cb_name, buf + vpos + 4, sizeof(DWORD));
                hr = deserialize_aligned_propvar(buf + vpos + 9 + cb_name, val_size - 9 - cb_name, &pv);
                if (FAILED(hr)) return hr;

                nv = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*nv));
                if (!nv) { PropVariantClear(&pv); return E_OUTOFMEMORY; }
                nv->name = HeapAlloc(GetProcessHeap(), 0, cb_name);
                if (!nv->name) { PropVariantClear(&pv); HeapFree(GetProcessHeap(), 0, nv); return E_OUTOFMEMORY; }
                memcpy(nv->name, buf + vpos + 9, cb_name);
                nv->propvar = pv;
                list_add_tail(named, &nv->entry);
                (*named_count)++;
            }
            else
            {
                DWORD pid;
                PROPVARIANT pv;
                propstore_value *val;

                memcpy(&pid, buf + vpos + 4, sizeof(DWORD));
                hr = deserialize_aligned_propvar(buf + vpos + 9, val_size - 9, &pv);
                if (FAILED(hr)) return hr;

                val = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*val));
                if (!val) { PropVariantClear(&pv); return E_OUTOFMEMORY; }
                val->pid = pid;
                val->propvar = pv;
                val->state = PSC_NORMAL;
                list_add_tail(&fmt->values, &val->entry);
                fmt->count++;
            }

            vpos += val_size;
        }

        pos += storage_size;
    }

    return S_OK;
}

struct sps_writer
{
    BYTE *data;
    DWORD size;
    DWORD cap;
};

static HRESULT sps_write_append(struct sps_writer *w, const void *src, DWORD len)
{
    if (len == 0) return S_OK;
    if (len > SPS_MAX_STORAGE_LEN || w->size > SPS_MAX_STORAGE_LEN - len)
        return HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT);
    if (w->size + len > w->cap)
    {
        DWORD new_cap = w->cap ? w->cap * 2 : 128;
        BYTE *new_data;
        while (new_cap < w->size + len)
            new_cap = (new_cap > SPS_MAX_STORAGE_LEN / 2) ? (w->size + len) : (new_cap * 2);
        new_data = CoTaskMemRealloc(w->data, new_cap);
        if (!new_data)
            return E_OUTOFMEMORY;
        w->data = new_data;
        w->cap = new_cap;
    }
    memcpy(w->data + w->size, src, len);
    w->size += len;
    return S_OK;
}

static HRESULT propstore_serialize_locked(PropertyStore *This, SERIALIZEDPROPSTORAGE **ppsps, DWORD *pcb)
{
    struct sps_writer w = {0};
    propstore_format *fmt;
    propstore_value *val;
    propstore_named_value *nv;
    BOOL any_nonempty = FALSE;
    DWORD zero = 0;
    HRESULT hr = S_OK;

    LIST_FOR_EACH_ENTRY(fmt, &This->formats, propstore_format, entry)
    {
        LIST_FOR_EACH_ENTRY(val, &fmt->values, propstore_value, entry)
        {
            if (val->propvar.vt != VT_EMPTY) { any_nonempty = TRUE; break; }
        }
        if (any_nonempty) break;
    }
    if (!any_nonempty)
    {
        LIST_FOR_EACH_ENTRY(nv, &This->named, propstore_named_value, entry)
        {
            if (nv->propvar.vt != VT_EMPTY) { any_nonempty = TRUE; break; }
        }
    }

    if (!any_nonempty)
    {
        *ppsps = CoTaskMemAlloc(0);
        *pcb = 0;
        return *ppsps ? S_OK : E_OUTOFMEMORY;
    }

    /* Serialize keyed property blocks */
    LIST_FOR_EACH_ENTRY(fmt, &This->formats, propstore_format, entry)
    {
        BOOL fmt_has_nonempty = FALSE;
        DWORD block_start, version = SPS_VERSION_1SPS, block_size;

        LIST_FOR_EACH_ENTRY(val, &fmt->values, propstore_value, entry)
        {
            if (val->propvar.vt != VT_EMPTY) { fmt_has_nonempty = TRUE; break; }
        }
        if (!fmt_has_nonempty) continue;

        block_start = w.size;
        hr = sps_write_append(&w, &zero, sizeof(DWORD)); /* placeholder dwStorageSize */
        if (SUCCEEDED(hr)) hr = sps_write_append(&w, &version, sizeof(DWORD));
        if (SUCCEEDED(hr)) hr = sps_write_append(&w, &fmt->fmtid, sizeof(GUID));
        if (FAILED(hr)) goto fail;

        LIST_FOR_EACH_ENTRY(val, &fmt->values, propstore_value, entry)
        {
            SERIALIZEDPROPERTYVALUE *spv = NULL;
            ULONG cb_spv = 0;
            DWORD val_size;
            BYTE reserved = 0;

            if (val->propvar.vt == VT_EMPTY) continue;

            hr = StgSerializePropVariant(&val->propvar, &spv, &cb_spv);
            if (FAILED(hr)) goto fail;

            if (cb_spv > SPS_MAX_STORAGE_LEN - 9)
            {
                CoTaskMemFree(spv);
                hr = HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT);
                goto fail;
            }
            val_size = 9 + cb_spv;
            hr = sps_write_append(&w, &val_size, sizeof(DWORD));
            if (SUCCEEDED(hr)) hr = sps_write_append(&w, &val->pid, sizeof(DWORD));
            if (SUCCEEDED(hr)) hr = sps_write_append(&w, &reserved, 1);
            if (SUCCEEDED(hr)) hr = sps_write_append(&w, spv, cb_spv);
            CoTaskMemFree(spv);
            if (FAILED(hr)) goto fail;
        }

        hr = sps_write_append(&w, &zero, sizeof(DWORD)); /* value list terminator */
        if (FAILED(hr)) goto fail;

        block_size = w.size - block_start;
        memcpy(w.data + block_start, &block_size, sizeof(DWORD));
    }

    /* Serialize named property block under FMTID_NamedProperties */
    {
        BOOL has_named = FALSE;
        LIST_FOR_EACH_ENTRY(nv, &This->named, propstore_named_value, entry)
        {
            if (nv->propvar.vt != VT_EMPTY) { has_named = TRUE; break; }
        }

        if (has_named)
        {
            DWORD block_start = w.size, version = SPS_VERSION_1SPS, block_size;
            hr = sps_write_append(&w, &zero, sizeof(DWORD));
            if (SUCCEEDED(hr)) hr = sps_write_append(&w, &version, sizeof(DWORD));
            if (SUCCEEDED(hr)) hr = sps_write_append(&w, &FMTID_NamedProperties, sizeof(GUID));
            if (FAILED(hr)) goto fail;

            LIST_FOR_EACH_ENTRY(nv, &This->named, propstore_named_value, entry)
            {
                SERIALIZEDPROPERTYVALUE *spv = NULL;
                ULONG cb_spv = 0;
                DWORD cb_name, val_size;
                BYTE reserved = 0;

                if (nv->propvar.vt == VT_EMPTY) continue;

                hr = StgSerializePropVariant(&nv->propvar, &spv, &cb_spv);
                if (FAILED(hr)) goto fail;

                {
                    SIZE_T name_len = wcslen(nv->name);
                    if (name_len > (SPS_MAX_STORAGE_LEN - 9) / sizeof(WCHAR) - 1)
                    {
                        CoTaskMemFree(spv);
                        hr = HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT);
                        goto fail;
                    }
                    cb_name = (DWORD)((name_len + 1) * sizeof(WCHAR));
                    if (cb_spv > SPS_MAX_STORAGE_LEN - 9 - cb_name)
                    {
                        CoTaskMemFree(spv);
                        hr = HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT);
                        goto fail;
                    }
                    val_size = 9 + cb_name + cb_spv;
                }
                hr = sps_write_append(&w, &val_size, sizeof(DWORD));
                if (SUCCEEDED(hr)) hr = sps_write_append(&w, &cb_name, sizeof(DWORD));
                if (SUCCEEDED(hr)) hr = sps_write_append(&w, &reserved, 1);
                if (SUCCEEDED(hr)) hr = sps_write_append(&w, nv->name, cb_name);
                if (SUCCEEDED(hr)) hr = sps_write_append(&w, spv, cb_spv);
                CoTaskMemFree(spv);
                if (FAILED(hr)) goto fail;
            }

            hr = sps_write_append(&w, &zero, sizeof(DWORD));
            if (FAILED(hr)) goto fail;

            block_size = w.size - block_start;
            memcpy(w.data + block_start, &block_size, sizeof(DWORD));
        }
    }

    /* Final stream terminator */
    hr = sps_write_append(&w, &zero, sizeof(DWORD));
    if (FAILED(hr)) goto fail;

    *ppsps = (SERIALIZEDPROPSTORAGE *)w.data;
    *pcb = w.size;
    return S_OK;

fail:
    CoTaskMemFree(w.data);
    return hr;
}

/* =========================================================================
 * IPersistSerializedPropStorage2 implementation (offset 0 = canonical IUnknown)
 * ========================================================================= */

static HRESULT WINAPI PersistSPS_QueryInterface(IPersistSerializedPropStorage2 *iface, REFIID iid, void **ppv)
{
    return propstore_qi_common(impl_from_IPersistSerializedPropStorage2(iface), iid, ppv);
}

static ULONG WINAPI PersistSPS_AddRef(IPersistSerializedPropStorage2 *iface)
{
    return propstore_addref_common(impl_from_IPersistSerializedPropStorage2(iface));
}

static ULONG WINAPI PersistSPS_Release(IPersistSerializedPropStorage2 *iface)
{
    return propstore_release_common(impl_from_IPersistSerializedPropStorage2(iface));
}

static HRESULT WINAPI PersistSPS_SetFlags(IPersistSerializedPropStorage2 *iface, PERSIST_SPROPSTORE_FLAGS flags)
{
    PropertyStore *This = impl_from_IPersistSerializedPropStorage2(iface);

    TRACE("(%p, %#x)\n", iface, flags);

    EnterCriticalSection(&This->lock);
    This->flags = flags;
    LeaveCriticalSection(&This->lock);
    return S_OK;
}

static HRESULT WINAPI PersistSPS_SetPropertyStorage(IPersistSerializedPropStorage2 *iface,
                                                    PCUSERIALIZEDPROPSTORAGE psps, DWORD cb)
{
    PropertyStore *This = impl_from_IPersistSerializedPropStorage2(iface);
    struct list new_formats, new_named;
    DWORD new_named_count = 0;
    HRESULT hr;

    TRACE("(%p, %p, %lu)\n", iface, psps, cb);

    if (cb != 0 && !psps)
        return E_POINTER;

    list_init(&new_formats);
    list_init(&new_named);

    if (cb > 0)
    {
        hr = sps_deserialize_into_lists((const BYTE *)psps, cb, &new_formats, &new_named, &new_named_count);
        if (FAILED(hr))
        {
            destroy_formats_list(&new_formats);
            destroy_named_list(&new_named);
            return hr;
        }
    }

    EnterCriticalSection(&This->lock);
    destroy_formats_list(&This->formats);
    destroy_named_list(&This->named);
    list_move_tail(&This->formats, &new_formats);
    list_move_tail(&This->named, &new_named);
    This->named_count = new_named_count;
    This->dirty = FALSE;
    propstore_rebuild_indices_locked(This);
    LeaveCriticalSection(&This->lock);

    return S_OK;
}

static HRESULT WINAPI PersistSPS_GetPropertyStorage(IPersistSerializedPropStorage2 *iface,
                                                    SERIALIZEDPROPSTORAGE **ppsps, DWORD *pcb)
{
    PropertyStore *This = impl_from_IPersistSerializedPropStorage2(iface);
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", iface, ppsps, pcb);

    if (!ppsps || !pcb)
        return E_POINTER;

    *ppsps = NULL;
    *pcb = 0;

    EnterCriticalSection(&This->lock);
    hr = propstore_serialize_locked(This, ppsps, pcb);
    LeaveCriticalSection(&This->lock);

    return hr;
}

static HRESULT WINAPI PersistSPS_GetPropertyStorageSize(IPersistSerializedPropStorage2 *iface, DWORD *pcb)
{
    SERIALIZEDPROPSTORAGE *psps = NULL;
    DWORD cb = 0;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, pcb);

    if (!pcb)
        return E_POINTER;
    *pcb = 0;

    hr = PersistSPS_GetPropertyStorage(iface, &psps, &cb);
    if (SUCCEEDED(hr))
    {
        *pcb = cb;
        CoTaskMemFree(psps);
    }
    return hr;
}

static HRESULT WINAPI PersistSPS_GetPropertyStorageBuffer(IPersistSerializedPropStorage2 *iface,
                                                          SERIALIZEDPROPSTORAGE *psps, DWORD cb,
                                                          DWORD *pcbWritten)
{
    SERIALIZEDPROPSTORAGE *tmp = NULL;
    DWORD needed = 0;
    HRESULT hr;

    TRACE("(%p, %p, %lu, %p)\n", iface, psps, cb, pcbWritten);

    if (!psps || !pcbWritten)
        return E_POINTER;

    memset(psps, 0, cb);
    *pcbWritten = 0;

    hr = PersistSPS_GetPropertyStorage(iface, &tmp, &needed);
    if (FAILED(hr))
        return hr;

    if (cb < needed)
    {
        CoTaskMemFree(tmp);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    if (needed > 0)
        memcpy(psps, tmp, needed);
    *pcbWritten = needed;
    CoTaskMemFree(tmp);
    return S_OK;
}

static const IPersistSerializedPropStorage2Vtbl PersistSPS_Vtbl =
{
    PersistSPS_QueryInterface,
    PersistSPS_AddRef,
    PersistSPS_Release,
    PersistSPS_SetFlags,
    PersistSPS_SetPropertyStorage,
    PersistSPS_GetPropertyStorage,
    PersistSPS_GetPropertyStorageSize,
    PersistSPS_GetPropertyStorageBuffer
};

/* =========================================================================
 * IPropertyStoreCache / IPropertyStore implementation
 * ========================================================================= */

static HRESULT WINAPI PropertyStore_QueryInterface(IPropertyStoreCache *iface, REFIID iid, void **ppv)
{
    return propstore_qi_common(impl_from_IPropertyStoreCache(iface), iid, ppv);
}

static ULONG WINAPI PropertyStore_AddRef(IPropertyStoreCache *iface)
{
    return propstore_addref_common(impl_from_IPropertyStoreCache(iface));
}

static ULONG WINAPI PropertyStore_Release(IPropertyStoreCache *iface)
{
    return propstore_release_common(impl_from_IPropertyStoreCache(iface));
}

static HRESULT WINAPI PropertyStore_GetCount(IPropertyStoreCache *iface, DWORD *cProps)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);

    TRACE("(%p, %p)\n", iface, cProps);

    if (!cProps)
        return E_POINTER;

    EnterCriticalSection(&This->lock);
    *cProps = This->total_count;
    LeaveCriticalSection(&This->lock);

    return S_OK;
}

static BOOL propstore_ensure_index_locked(PropertyStore *This)
{
    propstore_format *format;
    propstore_value *value;
    DWORD idx = 0;

    if (This->index_valid)
        return TRUE;

    if (This->total_count > This->index_cap)
    {
        DWORD new_cap = This->index_cap ? This->index_cap * 2 : 32;
        PROPERTYKEY *new_keys;

        while (new_cap < This->total_count) new_cap *= 2;
        new_keys = HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(*new_keys));
        if (!new_keys)
            return FALSE;
        HeapFree(GetProcessHeap(), 0, This->index_keys);
        This->index_keys = new_keys;
        This->index_cap = new_cap;
    }

    LIST_FOR_EACH_ENTRY(format, &This->formats, propstore_format, entry)
    {
        LIST_FOR_EACH_ENTRY(value, &format->values, propstore_value, entry)
        {
            This->index_keys[idx].fmtid = format->fmtid;
            This->index_keys[idx].pid = value->pid;
            idx++;
        }
    }
    This->index_valid = TRUE;
    return TRUE;
}

static HRESULT WINAPI PropertyStore_GetAt(IPropertyStoreCache *iface, DWORD iProp, PROPERTYKEY *pkey)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", iface, iProp, pkey);

    if (!pkey)
        return E_POINTER;

    *pkey = PKEY_Null;

    EnterCriticalSection(&This->lock);

    if (iProp >= This->total_count)
    {
        hr = E_INVALIDARG;
    }
    else if (propstore_ensure_index_locked(This))
    {
        *pkey = This->index_keys[iProp];
        hr = S_OK;
    }
    else
    {
        propstore_format *format = NULL, *format_candidate;
        propstore_value *value;

        LIST_FOR_EACH_ENTRY(format_candidate, &This->formats, propstore_format, entry)
        {
            if (format_candidate->count > iProp)
            {
                format = format_candidate;
                pkey->fmtid = format->fmtid;
                break;
            }
            iProp -= format_candidate->count;
        }

        if (format)
        {
            LIST_FOR_EACH_ENTRY(value, &format->values, propstore_value, entry)
            {
                if (iProp == 0)
                {
                    pkey->pid = value->pid;
                    break;
                }
                iProp--;
            }
            hr = S_OK;
        }
        else
            hr = E_INVALIDARG;
    }

    LeaveCriticalSection(&This->lock);

    return hr;
}

static HRESULT PropertyStore_LookupValue(PropertyStore *This, REFPROPERTYKEY key,
                                         BOOL insert, propstore_value **result, BOOL *created)
{
    propstore_format *format = NULL, *format_candidate;
    propstore_value *value = NULL, *value_candidate;

    if (created) *created = FALSE;

    if (IsEqualGUID(&key->fmtid, &FMTID_NamedProperties))
        return E_FAIL;

    if (This->val_ht)
    {
        DWORD mask = This->val_ht_size - 1;
        DWORD slot = propstore_hash_key(key) & mask;
        while (This->val_ht[slot])
        {
            value_candidate = This->val_ht[slot];
            if (value_candidate->pid == key->pid && IsEqualGUID(&value_candidate->fmtid, &key->fmtid))
            {
                *result = value_candidate;
                return S_OK;
            }
            slot = (slot + 1) & mask;
        }
        if (!insert)
            return TYPE_E_ELEMENTNOTFOUND;
    }

    if (This->fmt_ht)
    {
        DWORD mask = This->fmt_ht_size - 1;
        DWORD slot = propstore_hash_guid(&key->fmtid) & mask;
        while (This->fmt_ht[slot])
        {
            format_candidate = This->fmt_ht[slot];
            if (IsEqualGUID(&format_candidate->fmtid, &key->fmtid))
            {
                format = format_candidate;
                break;
            }
            slot = (slot + 1) & mask;
        }
    }
    else
    {
        LIST_FOR_EACH_ENTRY(format_candidate, &This->formats, propstore_format, entry)
        {
            if (IsEqualGUID(&format_candidate->fmtid, &key->fmtid))
            {
                format = format_candidate;
                break;
            }
        }
    }

    if (!format)
    {
        if (!insert)
            return TYPE_E_ELEMENTNOTFOUND;

        format = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*format));
        if (!format)
            return E_OUTOFMEMORY;

        format->fmtid = key->fmtid;
        list_init(&format->values);
        list_add_tail(&This->formats, &format->entry);
        This->format_count++;
        propstore_fmt_ht_insert(This, format);
    }

    if (!This->val_ht)
    {
        LIST_FOR_EACH_ENTRY(value_candidate, &format->values, propstore_value, entry)
        {
            if (value_candidate->pid == key->pid)
            {
                value = value_candidate;
                break;
            }
        }
    }

    if (!value)
    {
        if (!insert)
            return TYPE_E_ELEMENTNOTFOUND;

        value = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*value));
        if (!value)
            return E_OUTOFMEMORY;

        value->fmtid = key->fmtid;
        value->pid = key->pid;
        list_add_tail(&format->values, &value->entry);
        format->count++;
        This->total_count++;
        propstore_val_ht_insert(This, value);
        if (This->index_valid)
        {
            if (list_tail(&This->formats) == &format->entry && This->total_count <= This->index_cap)
            {
                This->index_keys[This->total_count - 1].fmtid = key->fmtid;
                This->index_keys[This->total_count - 1].pid = key->pid;
            }
            else
                This->index_valid = FALSE;
        }
        if (created) *created = TRUE;
    }

    *result = value;
    return S_OK;
}

static HRESULT WINAPI PropertyStore_GetValue(IPropertyStoreCache *iface, REFPROPERTYKEY key, PROPVARIANT *pv)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);
    propstore_value *value;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", iface, key, pv);

    if (!pv)
        return E_POINTER;

    PropVariantInit(pv);

    EnterCriticalSection(&This->lock);

    hr = PropertyStore_LookupValue(This, key, FALSE, &value, NULL);
    if (SUCCEEDED(hr))
        hr = PropVariantCopy(pv, &value->propvar);
    else if (hr == TYPE_E_ELEMENTNOTFOUND)
        hr = S_OK;

    LeaveCriticalSection(&This->lock);

    return hr;
}

static HRESULT WINAPI PropertyStore_SetValue(IPropertyStoreCache *iface, REFPROPERTYKEY key, REFPROPVARIANT propvar)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);
    propstore_value *value;
    PROPVARIANT temp;
    BOOL created = FALSE;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", iface, key, propvar);

    EnterCriticalSection(&This->lock);

    if (This->flags & FPSPS_READONLY)
    {
        LeaveCriticalSection(&This->lock);
        return STG_E_ACCESSDENIED;
    }

    hr = PropVariantCopy(&temp, propvar);
    if (SUCCEEDED(hr))
        hr = PropertyStore_LookupValue(This, key, TRUE, &value, &created);

    if (SUCCEEDED(hr))
    {
        PropVariantClear(&value->propvar);
        value->propvar = temp;
        if (created && (This->flags & FPSPS_TREAT_NEW_VALUES_AS_DIRTY) && temp.vt != VT_EMPTY)
            value->state = PSC_DIRTY;
        This->dirty = TRUE;
    }
    else
    {
        PropVariantClear(&temp);
    }

    LeaveCriticalSection(&This->lock);

    return hr;
}

static HRESULT WINAPI PropertyStore_Commit(IPropertyStoreCache *iface)
{
    TRACE("(%p)\n", iface);
    return S_OK;
}

static HRESULT WINAPI PropertyStore_GetState(IPropertyStoreCache *iface, REFPROPERTYKEY key, PSC_STATE *pstate)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);
    propstore_value *value;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", iface, key, pstate);

    EnterCriticalSection(&This->lock);

    hr = PropertyStore_LookupValue(This, key, FALSE, &value, NULL);
    if (SUCCEEDED(hr))
        *pstate = value->state;

    LeaveCriticalSection(&This->lock);

    if (FAILED(hr))
        *pstate = PSC_NORMAL;

    return hr;
}

static HRESULT WINAPI PropertyStore_GetValueAndState(IPropertyStoreCache *iface,
    REFPROPERTYKEY key, PROPVARIANT *ppropvar, PSC_STATE *pstate)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);
    propstore_value *value;
    HRESULT hr;

    TRACE("(%p, %p, %p, %p)\n", iface, key, ppropvar, pstate);

    EnterCriticalSection(&This->lock);

    hr = PropertyStore_LookupValue(This, key, FALSE, &value, NULL);
    if (SUCCEEDED(hr))
        hr = PropVariantCopy(ppropvar, &value->propvar);
    if (SUCCEEDED(hr))
        *pstate = value->state;

    LeaveCriticalSection(&This->lock);

    if (FAILED(hr))
    {
        PropVariantInit(ppropvar);
        *pstate = PSC_NORMAL;
    }

    return hr;
}

static HRESULT WINAPI PropertyStore_SetState(IPropertyStoreCache *iface, REFPROPERTYKEY key, PSC_STATE pstate)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);
    propstore_value *value;
    HRESULT hr;

    TRACE("(%p, %p, %d)\n", iface, key, pstate);

    EnterCriticalSection(&This->lock);

    if (This->flags & FPSPS_READONLY)
    {
        LeaveCriticalSection(&This->lock);
        return STG_E_ACCESSDENIED;
    }

    hr = PropertyStore_LookupValue(This, key, FALSE, &value, NULL);
    if (SUCCEEDED(hr))
        value->state = pstate;

    LeaveCriticalSection(&This->lock);

    return hr;
}

static HRESULT WINAPI PropertyStore_SetValueAndState(IPropertyStoreCache *iface,
    REFPROPERTYKEY key, const PROPVARIANT *ppropvar, PSC_STATE state)
{
    PropertyStore *This = impl_from_IPropertyStoreCache(iface);
    propstore_value *value;
    PROPVARIANT temp;
    HRESULT hr;

    TRACE("(%p, %p, %p, %d)\n", iface, key, ppropvar, state);

    EnterCriticalSection(&This->lock);

    if (This->flags & FPSPS_READONLY)
    {
        LeaveCriticalSection(&This->lock);
        return STG_E_ACCESSDENIED;
    }

    hr = PropVariantCopy(&temp, ppropvar);
    if (SUCCEEDED(hr))
        hr = PropertyStore_LookupValue(This, key, TRUE, &value, NULL);

    if (SUCCEEDED(hr))
    {
        PropVariantClear(&value->propvar);
        value->propvar = temp;
        value->state = state;
        This->dirty = TRUE;
    }
    else
    {
        PropVariantClear(&temp);
    }

    LeaveCriticalSection(&This->lock);

    return hr;
}

static const IPropertyStoreCacheVtbl PropertyStore_Vtbl =
{
    PropertyStore_QueryInterface,
    PropertyStore_AddRef,
    PropertyStore_Release,
    PropertyStore_GetCount,
    PropertyStore_GetAt,
    PropertyStore_GetValue,
    PropertyStore_SetValue,
    PropertyStore_Commit,
    PropertyStore_GetState,
    PropertyStore_GetValueAndState,
    PropertyStore_SetState,
    PropertyStore_SetValueAndState
};

/* =========================================================================
 * INamedPropertyStore implementation
 * ========================================================================= */

static propstore_named_value *propstore_find_named_locked(PropertyStore *This, LPCWSTR name)
{
    propstore_named_value *nv;
    LIST_FOR_EACH_ENTRY(nv, &This->named, propstore_named_value, entry)
    {
        if (CompareStringOrdinal(nv->name, -1, name, -1, TRUE) == CSTR_EQUAL)
            return nv;
    }
    return NULL;
}

static HRESULT WINAPI NamedPropStore_QueryInterface(INamedPropertyStore *iface, REFIID iid, void **ppv)
{
    return propstore_qi_common(impl_from_INamedPropertyStore(iface), iid, ppv);
}

static ULONG WINAPI NamedPropStore_AddRef(INamedPropertyStore *iface)
{
    return propstore_addref_common(impl_from_INamedPropertyStore(iface));
}

static ULONG WINAPI NamedPropStore_Release(INamedPropertyStore *iface)
{
    return propstore_release_common(impl_from_INamedPropertyStore(iface));
}

static HRESULT WINAPI NamedPropStore_GetNamedValue(INamedPropertyStore *iface, LPCWSTR pszName, PROPVARIANT *ppropvar)
{
    PropertyStore *This = impl_from_INamedPropertyStore(iface);
    propstore_named_value *nv;
    HRESULT hr = S_OK;

    TRACE("(%p, %s, %p)\n", iface, debugstr_w(pszName), ppropvar);

    if (!pszName || !ppropvar)
        return E_POINTER;

    PropVariantInit(ppropvar);
    if (!*pszName)
        return E_INVALIDARG;

    EnterCriticalSection(&This->lock);
    nv = propstore_find_named_locked(This, pszName);
    if (nv)
        hr = PropVariantCopy(ppropvar, &nv->propvar);
    LeaveCriticalSection(&This->lock);

    return hr;
}

static HRESULT WINAPI NamedPropStore_SetNamedValue(INamedPropertyStore *iface, LPCWSTR pszName, REFPROPVARIANT propvar)
{
    PropertyStore *This = impl_from_INamedPropertyStore(iface);
    propstore_named_value *nv;
    PROPVARIANT temp;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_w(pszName), propvar);

    if (!pszName || !propvar)
        return E_POINTER;
    if (!*pszName)
        return E_INVALIDARG;

    EnterCriticalSection(&This->lock);

    if (This->flags & FPSPS_READONLY)
    {
        LeaveCriticalSection(&This->lock);
        return STG_E_ACCESSDENIED;
    }

    nv = propstore_find_named_locked(This, pszName);
    if (propvar->vt == VT_EMPTY)
    {
        if (nv)
        {
            list_remove(&nv->entry);
            PropVariantClear(&nv->propvar);
            HeapFree(GetProcessHeap(), 0, nv->name);
            HeapFree(GetProcessHeap(), 0, nv);
            This->named_count--;
            This->dirty = TRUE;
        }
        LeaveCriticalSection(&This->lock);
        return S_OK;
    }

    hr = PropVariantCopy(&temp, propvar);
    if (FAILED(hr))
    {
        LeaveCriticalSection(&This->lock);
        return hr;
    }

    if (nv)
    {
        PropVariantClear(&nv->propvar);
        nv->propvar = temp;
    }
    else
    {
        SIZE_T cb = (wcslen(pszName) + 1) * sizeof(WCHAR);
        nv = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*nv));
        if (!nv)
        {
            PropVariantClear(&temp);
            LeaveCriticalSection(&This->lock);
            return E_OUTOFMEMORY;
        }
        nv->name = HeapAlloc(GetProcessHeap(), 0, cb);
        if (!nv->name)
        {
            HeapFree(GetProcessHeap(), 0, nv);
            PropVariantClear(&temp);
            LeaveCriticalSection(&This->lock);
            return E_OUTOFMEMORY;
        }
        memcpy(nv->name, pszName, cb);
        nv->propvar = temp;
        list_add_tail(&This->named, &nv->entry);
        This->named_count++;
    }
    This->dirty = TRUE;

    LeaveCriticalSection(&This->lock);
    return S_OK;
}

static HRESULT WINAPI NamedPropStore_GetNameCount(INamedPropertyStore *iface, DWORD *pdwCount)
{
    PropertyStore *This = impl_from_INamedPropertyStore(iface);

    TRACE("(%p, %p)\n", iface, pdwCount);

    if (!pdwCount)
        return E_POINTER;

    EnterCriticalSection(&This->lock);
    *pdwCount = This->named_count;
    LeaveCriticalSection(&This->lock);
    return S_OK;
}

static HRESULT WINAPI NamedPropStore_GetNameAt(INamedPropertyStore *iface, DWORD iProp, BSTR *pbstrName)
{
    PropertyStore *This = impl_from_INamedPropertyStore(iface);
    propstore_named_value *nv;
    DWORD idx = 0;
    HRESULT hr = E_INVALIDARG;

    TRACE("(%p, %lu, %p)\n", iface, iProp, pbstrName);

    if (!pbstrName)
        return E_POINTER;
    *pbstrName = NULL;

    EnterCriticalSection(&This->lock);
    LIST_FOR_EACH_ENTRY(nv, &This->named, propstore_named_value, entry)
    {
        if (idx == iProp)
        {
            *pbstrName = SysAllocString(nv->name);
            hr = *pbstrName ? S_OK : E_OUTOFMEMORY;
            break;
        }
        idx++;
    }
    LeaveCriticalSection(&This->lock);

    return hr;
}

static const INamedPropertyStoreVtbl NamedPropStore_Vtbl =
{
    NamedPropStore_QueryInterface,
    NamedPropStore_AddRef,
    NamedPropStore_Release,
    NamedPropStore_GetNamedValue,
    NamedPropStore_SetNamedValue,
    NamedPropStore_GetNameCount,
    NamedPropStore_GetNameAt
};

/* =========================================================================
 * IPersistStream implementation
 * ========================================================================= */

static HRESULT WINAPI PersistStream_QueryInterface(IPersistStream *iface, REFIID iid, void **ppv)
{
    return propstore_qi_common(impl_from_IPersistStream(iface), iid, ppv);
}

static ULONG WINAPI PersistStream_AddRef(IPersistStream *iface)
{
    return propstore_addref_common(impl_from_IPersistStream(iface));
}

static ULONG WINAPI PersistStream_Release(IPersistStream *iface)
{
    return propstore_release_common(impl_from_IPersistStream(iface));
}

static HRESULT WINAPI PersistStream_GetClassID(IPersistStream *iface, CLSID *pClassID)
{
    PropertyStore *This = impl_from_IPersistStream(iface);
    if (!pClassID) return E_POINTER;
    *pClassID = This->marshal_by_value ? CLSID_InMemoryPropertyStoreMarshalByValue : CLSID_InMemoryPropertyStore;
    return S_OK;
}

static HRESULT WINAPI PersistStream_IsDirty(IPersistStream *iface)
{
    PropertyStore *This = impl_from_IPersistStream(iface);
    BOOL dirty;
    EnterCriticalSection(&This->lock);
    dirty = This->dirty;
    LeaveCriticalSection(&This->lock);
    return dirty ? S_OK : S_FALSE;
}

static HRESULT WINAPI PersistStream_Load(IPersistStream *iface, IStream *pStm)
{
    PropertyStore *This = impl_from_IPersistStream(iface);
    DWORD cb = 0;
    ULONG read = 0;
    BYTE *buf = NULL;
    HRESULT hr;

    if (!pStm) return E_INVALIDARG;

    hr = IStream_Read(pStm, &cb, sizeof(cb), &read);
    if (FAILED(hr) || read != sizeof(cb))
        return FAILED(hr) ? hr : STG_E_READFAULT;

    if (cb > SPS_MAX_STORAGE_LEN)
        return HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT);

    if (cb > 0)
    {
        buf = malloc(cb);
        if (!buf) return E_OUTOFMEMORY;
        hr = IStream_Read(pStm, buf, cb, &read);
        if (FAILED(hr) || read != cb)
        {
            free(buf);
            return FAILED(hr) ? hr : STG_E_READFAULT;
        }
    }

    hr = PersistSPS_SetPropertyStorage(&This->IPersistSerializedPropStorage2_iface,
                                       (PCUSERIALIZEDPROPSTORAGE)buf, cb);
    free(buf);
    return hr;
}

static HRESULT WINAPI PersistStream_Save(IPersistStream *iface, IStream *pStm, BOOL fClearDirty)
{
    PropertyStore *This = impl_from_IPersistStream(iface);
    SERIALIZEDPROPSTORAGE *psps = NULL;
    DWORD cb = 0;
    ULONG written = 0;
    HRESULT hr;

    if (!pStm) return E_INVALIDARG;

    hr = PersistSPS_GetPropertyStorage(&This->IPersistSerializedPropStorage2_iface, &psps, &cb);
    if (FAILED(hr)) return hr;

    hr = IStream_Write(pStm, &cb, sizeof(cb), &written);
    if (SUCCEEDED(hr) && cb > 0)
        hr = IStream_Write(pStm, psps, cb, &written);
    CoTaskMemFree(psps);

    if (SUCCEEDED(hr) && fClearDirty)
    {
        EnterCriticalSection(&This->lock);
        This->dirty = FALSE;
        LeaveCriticalSection(&This->lock);
    }
    return hr;
}

static HRESULT WINAPI PersistStream_GetSizeMax(IPersistStream *iface, ULARGE_INTEGER *pcbSize)
{
    PropertyStore *This = impl_from_IPersistStream(iface);
    DWORD cb = 0;
    HRESULT hr;

    if (!pcbSize) return E_POINTER;

    hr = PersistSPS_GetPropertyStorageSize(&This->IPersistSerializedPropStorage2_iface, &cb);
    if (SUCCEEDED(hr))
        pcbSize->QuadPart = sizeof(DWORD) + cb;
    return hr;
}

static const IPersistStreamVtbl PersistStream_Vtbl =
{
    PersistStream_QueryInterface,
    PersistStream_AddRef,
    PersistStream_Release,
    PersistStream_GetClassID,
    PersistStream_IsDirty,
    PersistStream_Load,
    PersistStream_Save,
    PersistStream_GetSizeMax
};

/* =========================================================================
 * IPropertyBag implementation on InMemoryPropertyStore
 * ========================================================================= */

static HRESULT WINAPI PropBag_QueryInterface(IPropertyBag *iface, REFIID iid, void **ppv)
{
    return propstore_qi_common(impl_from_IPropertyBag(iface), iid, ppv);
}

static ULONG WINAPI PropBag_AddRef(IPropertyBag *iface)
{
    return propstore_addref_common(impl_from_IPropertyBag(iface));
}

static ULONG WINAPI PropBag_Release(IPropertyBag *iface)
{
    return propstore_release_common(impl_from_IPropertyBag(iface));
}

static HRESULT WINAPI PropBag_Read(IPropertyBag *iface, LPCOLESTR pszPropName, VARIANT *pVar, IErrorLog *pErrorLog)
{
    PropertyStore *This = impl_from_IPropertyBag(iface);
    PROPVARIANT pv;
    VARIANT tmp;
    VARTYPE req_vt;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_w(pszPropName), pVar, pErrorLog);

    if (!pszPropName || !pVar)
        return E_INVALIDARG;

    req_vt = V_VT(pVar);
    PropVariantInit(&pv);
    hr = NamedPropStore_GetNamedValue(&This->INamedPropertyStore_iface, pszPropName, &pv);
    if (FAILED(hr))
        return hr;

    if (pv.vt == VT_EMPTY)
        return E_FAIL;

    hr = PropVariantToVariant(&pv, &tmp);
    PropVariantClear(&pv);
    if (FAILED(hr))
        return hr;

    if (req_vt != VT_EMPTY && V_VT(&tmp) != req_vt)
    {
        VARIANT coerced;
        VariantInit(&coerced);
        if (SUCCEEDED(VariantChangeType(&coerced, &tmp, 0, req_vt)))
        {
            VariantClear(&tmp);
            *pVar = coerced;
            return S_OK;
        }
    }

    *pVar = tmp;
    return S_OK;
}

static HRESULT WINAPI PropBag_Write(IPropertyBag *iface, LPCOLESTR pszPropName, VARIANT *pVar)
{
    PropertyStore *This = impl_from_IPropertyBag(iface);
    PROPVARIANT pv;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_w(pszPropName), pVar);

    if (!pszPropName || !pVar)
        return E_INVALIDARG;

    if (V_VT(pVar) == VT_EMPTY)
    {
        PropVariantInit(&pv);
        return NamedPropStore_SetNamedValue(&This->INamedPropertyStore_iface, pszPropName, &pv);
    }

    hr = VariantToPropVariant(pVar, &pv);
    if (FAILED(hr))
        return hr;

    hr = NamedPropStore_SetNamedValue(&This->INamedPropertyStore_iface, pszPropName, &pv);
    PropVariantClear(&pv);
    return hr;
}

static const IPropertyBagVtbl PropBag_Vtbl =
{
    PropBag_QueryInterface,
    PropBag_AddRef,
    PropBag_Release,
    PropBag_Read,
    PropBag_Write
};

/* =========================================================================
 * IMarshal implementation (only for CLSID_InMemoryPropertyStoreMarshalByValue)
 * ========================================================================= */

static HRESULT WINAPI MarshalByVal_QueryInterface(IMarshal *iface, REFIID iid, void **ppv)
{
    return propstore_qi_common(impl_from_IMarshal(iface), iid, ppv);
}

static ULONG WINAPI MarshalByVal_AddRef(IMarshal *iface)
{
    return propstore_addref_common(impl_from_IMarshal(iface));
}

static ULONG WINAPI MarshalByVal_Release(IMarshal *iface)
{
    return propstore_release_common(impl_from_IMarshal(iface));
}

static HRESULT WINAPI MarshalByVal_GetUnmarshalClass(IMarshal *iface, REFIID riid, void *pv,
    DWORD dwDestContext, void *pvDestContext, DWORD mshlflags, CLSID *pCid)
{
    if (!pCid) return E_POINTER;
    *pCid = CLSID_InMemoryPropertyStoreMarshalByValue;
    return S_OK;
}

static HRESULT WINAPI MarshalByVal_GetMarshalSizeMax(IMarshal *iface, REFIID riid, void *pv,
    DWORD dwDestContext, void *pvDestContext, DWORD mshlflags, DWORD *pSize)
{
    PropertyStore *This = impl_from_IMarshal(iface);
    ULARGE_INTEGER sz = {{0}};
    HRESULT hr;

    if (!pSize) return E_POINTER;
    hr = PersistStream_GetSizeMax(&This->IPersistStream_iface, &sz);
    if (SUCCEEDED(hr)) *pSize = sz.LowPart;
    return hr;
}

static HRESULT WINAPI MarshalByVal_MarshalInterface(IMarshal *iface, IStream *pStm, REFIID riid,
    void *pv, DWORD dwDestContext, void *pvDestContext, DWORD mshlflags)
{
    PropertyStore *This = impl_from_IMarshal(iface);
    return PersistStream_Save(&This->IPersistStream_iface, pStm, FALSE);
}

static HRESULT WINAPI MarshalByVal_UnmarshalInterface(IMarshal *iface, IStream *pStm, REFIID riid, void **ppv)
{
    PropertyStore *This = impl_from_IMarshal(iface);
    HRESULT hr = PersistStream_Load(&This->IPersistStream_iface, pStm);
    if (SUCCEEDED(hr))
        hr = propstore_qi_common(This, riid, ppv);
    return hr;
}

static HRESULT WINAPI MarshalByVal_ReleaseMarshalData(IMarshal *iface, IStream *pStm)
{
    DWORD cb = 0;
    ULONG read = 0;
    HRESULT hr;

    if (!pStm)
        return E_INVALIDARG;

    hr = IStream_Read(pStm, &cb, sizeof(cb), &read);
    if (FAILED(hr))
        return hr;
    if (read != sizeof(cb))
        return STG_E_READFAULT;
    if (cb > SPS_MAX_STORAGE_LEN)
        return HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT);
    if (cb > 0)
    {
        LARGE_INTEGER skip;
        skip.QuadPart = cb;
        hr = IStream_Seek(pStm, skip, STREAM_SEEK_CUR, NULL);
    }
    return hr;
}

static HRESULT WINAPI MarshalByVal_DisconnectObject(IMarshal *iface, DWORD dwReserved)
{
    return S_OK;
}

static const IMarshalVtbl MarshalByVal_Vtbl =
{
    MarshalByVal_QueryInterface,
    MarshalByVal_AddRef,
    MarshalByVal_Release,
    MarshalByVal_GetUnmarshalClass,
    MarshalByVal_GetMarshalSizeMax,
    MarshalByVal_MarshalInterface,
    MarshalByVal_UnmarshalInterface,
    MarshalByVal_ReleaseMarshalData,
    MarshalByVal_DisconnectObject
};

static HRESULT propstore_create(IUnknown *pUnkOuter, REFIID iid, void **ppv, BOOL marshal_by_value)
{
    PropertyStore *This;
    HRESULT ret;

    TRACE("(%p, %s, %p, %d)\n", pUnkOuter, debugstr_guid(iid), ppv, marshal_by_value);

    *ppv = NULL;

    if (pUnkOuter)
        return CLASS_E_NOAGGREGATION;

    This = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PropertyStore));
    if (!This)
        return E_OUTOFMEMORY;

    This->IPersistSerializedPropStorage2_iface.lpVtbl = &PersistSPS_Vtbl;
    This->IPropertyStoreCache_iface.lpVtbl = &PropertyStore_Vtbl;
    This->INamedPropertyStore_iface.lpVtbl = &NamedPropStore_Vtbl;
    This->IPersistStream_iface.lpVtbl = &PersistStream_Vtbl;
    This->IPropertyBag_iface.lpVtbl = &PropBag_Vtbl;
    This->IMarshal_iface.lpVtbl = &MarshalByVal_Vtbl;
    This->ref = 1;
    This->marshal_by_value = marshal_by_value;
    InitializeCriticalSectionEx(&This->lock, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);
    This->lock.DebugInfo->Spare[0] = (DWORD_PTR)(__FILE__ ": PropertyStore.lock");
    list_init(&This->formats);
    list_init(&This->named);

    ret = propstore_qi_common(This, iid, ppv);
    propstore_release_common(This);
    return ret;
}

HRESULT PropertyStore_CreateInstance(IUnknown *pUnkOuter, REFIID iid, void **ppv)
{
    return propstore_create(pUnkOuter, iid, ppv, FALSE);
}

HRESULT PropertyStoreMarshalByValue_CreateInstance(IUnknown *pUnkOuter, REFIID iid, void **ppv)
{
    return propstore_create(pUnkOuter, iid, ppv, TRUE);
}

/* =========================================================================
 * Standalone 1SPS lookup exports
 * ========================================================================= */

HRESULT WINAPI PSGetPropertyFromPropertyStorage(PCUSERIALIZEDPROPSTORAGE psps, DWORD cb,
                                                REFPROPERTYKEY rpkey, PROPVARIANT *ppropvar)
{
    const BYTE *buf = (const BYTE *)psps;
    DWORD pos = 0;
    HRESULT hr;

    TRACE("(%p, %lu, %s, %p)\n", psps, cb, debugstr_propkey(rpkey), ppropvar);

    if (!ppropvar || !psps || !rpkey)
        return E_POINTER;

    PropVariantInit(ppropvar);

    if (IsEqualGUID(&rpkey->fmtid, &FMTID_NamedProperties))
        return E_FAIL;

    hr = sps_validate_buffer(buf, cb);
    if (FAILED(hr))
        return hr;

    if (cb == 0)
        return S_OK;

    while (pos <= cb - sizeof(DWORD))
    {
        DWORD storage_size, vpos, vend;
        GUID fmtid;

        memcpy(&storage_size, buf + pos, sizeof(DWORD));
        if (storage_size == 0)
            break;

        memcpy(&fmtid, buf + pos + 8, sizeof(GUID));
        if (IsEqualGUID(&fmtid, &rpkey->fmtid))
        {
            vpos = pos + 24;
            vend = pos + storage_size;

            while (vpos <= vend - sizeof(DWORD))
            {
                DWORD val_size, pid;
                memcpy(&val_size, buf + vpos, sizeof(DWORD));
                if (val_size == 0)
                    break;
                memcpy(&pid, buf + vpos + 4, sizeof(DWORD));
                if (pid == rpkey->pid)
                    return deserialize_aligned_propvar(buf + vpos + 9, val_size - 9, ppropvar);
                vpos += val_size;
            }
        }
        pos += storage_size;
    }

    return S_OK;
}

HRESULT WINAPI PSGetNamedPropertyFromPropertyStorage(PCUSERIALIZEDPROPSTORAGE psps, DWORD cb,
                                                     LPCWSTR pszName, PROPVARIANT *ppropvar)
{
    const BYTE *buf = (const BYTE *)psps;
    DWORD pos = 0;
    HRESULT hr;

    TRACE("(%p, %lu, %s, %p)\n", psps, cb, debugstr_w(pszName), ppropvar);

    if (!pszName || !ppropvar)
        return E_POINTER;

    PropVariantInit(ppropvar);

    if (!*pszName)
        return E_INVALIDARG;

    if (!psps)
        return cb == 0 ? S_OK : E_POINTER;

    hr = sps_validate_buffer(buf, cb);
    if (FAILED(hr))
        return hr;

    if (cb == 0)
        return S_OK;

    while (pos <= cb - sizeof(DWORD))
    {
        DWORD storage_size, vpos, vend;
        GUID fmtid;

        memcpy(&storage_size, buf + pos, sizeof(DWORD));
        if (storage_size == 0)
            break;

        memcpy(&fmtid, buf + pos + 8, sizeof(GUID));
        if (IsEqualGUID(&fmtid, &FMTID_NamedProperties))
        {
            vpos = pos + 24;
            vend = pos + storage_size;

            while (vpos <= vend - sizeof(DWORD))
            {
                DWORD val_size, cb_name;
                WCHAR *name_copy;
                int cmp;

                memcpy(&val_size, buf + vpos, sizeof(DWORD));
                if (val_size == 0)
                    break;

                memcpy(&cb_name, buf + vpos + 4, sizeof(DWORD));
                name_copy = malloc(cb_name);
                if (!name_copy) return E_OUTOFMEMORY;
                memcpy(name_copy, buf + vpos + 9, cb_name);
                cmp = CompareStringOrdinal(name_copy, -1, pszName, -1, TRUE);
                free(name_copy);

                if (cmp == CSTR_EQUAL)
                    return deserialize_aligned_propvar(buf + vpos + 9 + cb_name, val_size - 9 - cb_name, ppropvar);

                vpos += val_size;
            }
        }
        pos += storage_size;
    }

    return S_OK;
}

/* =========================================================================
 * PSCreatePropertyStoreFromPropertySetStorage adapter
 * ========================================================================= */

struct pss_propstore
{
    IPropertyStore IPropertyStore_iface;
    IPropertyStoreCapabilities IPropertyStoreCapabilities_iface;
    LONG ref;
    CRITICAL_SECTION lock;
    IPropertySetStorage *ppss;
    DWORD grfMode;
    IPropertyStoreCache *cache;
    IUnknown *ftm;
    BOOL enumerated;
};

static inline struct pss_propstore *pss_impl_from_IPropertyStore(IPropertyStore *iface)
{
    return CONTAINING_RECORD(iface, struct pss_propstore, IPropertyStore_iface);
}

static inline struct pss_propstore *pss_impl_from_IPropertyStoreCapabilities(IPropertyStoreCapabilities *iface)
{
    return CONTAINING_RECORD(iface, struct pss_propstore, IPropertyStoreCapabilities_iface);
}

static HRESULT pss_qi_common(struct pss_propstore *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = NULL;

    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IPropertyStore))
    {
        *ppv = &This->IPropertyStore_iface;
        IPropertyStore_AddRef(&This->IPropertyStore_iface);
        return S_OK;
    }
    if (IsEqualIID(riid, &IID_IPropertyStoreCapabilities))
    {
        *ppv = &This->IPropertyStoreCapabilities_iface;
        IPropertyStore_AddRef(&This->IPropertyStore_iface);
        return S_OK;
    }
    if (IsEqualIID(riid, &IID_IMarshal))
    {
        EnterCriticalSection(&This->lock);
        if (!This->ftm)
            CoCreateFreeThreadedMarshaler((IUnknown *)&This->IPropertyStore_iface, &This->ftm);
        LeaveCriticalSection(&This->lock);
        if (This->ftm)
            return IUnknown_QueryInterface(This->ftm, riid, ppv);
    }
    return E_NOINTERFACE;
}

static ULONG pss_addref_common(struct pss_propstore *This)
{
    return InterlockedIncrement(&This->ref);
}

static ULONG pss_release_common(struct pss_propstore *This)
{
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        if (This->ftm) IUnknown_Release(This->ftm);
        if (This->cache) IPropertyStoreCache_Release(This->cache);
        if (This->ppss) IPropertySetStorage_Release(This->ppss);
        This->lock.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection(&This->lock);
        free(This);
    }
    return ref;
}

static HRESULT pss_ensure_enumerated_locked(struct pss_propstore *This)
{
    IEnumSTATPROPSETSTG *enum_sets = NULL;
    STATPROPSETSTG set_stat;
    ULONG fetched_sets = 0;
    HRESULT hr;

    if (This->enumerated)
        return S_OK;

    hr = IPropertySetStorage_Enum(This->ppss, &enum_sets);
    if (FAILED(hr))
    {
        This->enumerated = TRUE;
        return S_OK;
    }

    while (IEnumSTATPROPSETSTG_Next(enum_sets, 1, &set_stat, &fetched_sets) == S_OK && fetched_sets == 1)
    {
        IPropertyStorage *pstg = NULL;
        if (IsEqualGUID(&set_stat.fmtid, &FMTID_NamedProperties))
            continue;

        hr = IPropertySetStorage_Open(This->ppss, &set_stat.fmtid,
                                      STGM_DIRECT | STGM_READ | STGM_SHARE_EXCLUSIVE, &pstg);
        if (SUCCEEDED(hr) && pstg)
        {
            IEnumSTATPROPSTG *enum_props = NULL;
            if (SUCCEEDED(IPropertyStorage_Enum(pstg, &enum_props)) && enum_props)
            {
                STATPROPSTG prop_stat;
                ULONG fetched_props = 0;
                while (IEnumSTATPROPSTG_Next(enum_props, 1, &prop_stat, &fetched_props) == S_OK && fetched_props == 1)
                {
                    PROPERTYKEY key;
                    PSC_STATE existing_state;

                    if (prop_stat.lpwstrName)
                        CoTaskMemFree(prop_stat.lpwstrName);

                    key.fmtid = set_stat.fmtid;
                    key.pid = prop_stat.propid;

                    if (FAILED(IPropertyStoreCache_GetState(This->cache, &key, &existing_state)))
                    {
                        PROPSPEC spec;
                        PROPVARIANT val;
                        spec.ulKind = PRSPEC_PROPID;
                        spec.propid = prop_stat.propid;
                        PropVariantInit(&val);
                        if (SUCCEEDED(IPropertyStorage_ReadMultiple(pstg, 1, &spec, &val)))
                        {
                            IPropertyStoreCache_SetValueAndState(This->cache, &key, &val, PSC_NORMAL);
                            PropVariantClear(&val);
                        }
                    }
                }
                IEnumSTATPROPSTG_Release(enum_props);
            }
            IPropertyStorage_Release(pstg);
        }
    }

    IEnumSTATPROPSETSTG_Release(enum_sets);
    This->enumerated = TRUE;
    return S_OK;
}

static HRESULT WINAPI pss_QueryInterface(IPropertyStore *iface, REFIID riid, void **ppv)
{
    return pss_qi_common(pss_impl_from_IPropertyStore(iface), riid, ppv);
}

static ULONG WINAPI pss_AddRef(IPropertyStore *iface)
{
    return pss_addref_common(pss_impl_from_IPropertyStore(iface));
}

static ULONG WINAPI pss_Release(IPropertyStore *iface)
{
    return pss_release_common(pss_impl_from_IPropertyStore(iface));
}

static HRESULT WINAPI pss_GetCount(IPropertyStore *iface, DWORD *cProps)
{
    struct pss_propstore *This = pss_impl_from_IPropertyStore(iface);
    DWORD total = 0, nonempty = 0, i;
    HRESULT hr;

    if (!cProps) return E_POINTER;
    *cProps = 0;

    EnterCriticalSection(&This->lock);
    hr = pss_ensure_enumerated_locked(This);
    if (SUCCEEDED(hr))
        hr = IPropertyStoreCache_GetCount(This->cache, &total);
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < total; i++)
        {
            PROPERTYKEY key;
            PROPVARIANT pv;
            if (SUCCEEDED(IPropertyStoreCache_GetAt(This->cache, i, &key)) &&
                SUCCEEDED(IPropertyStoreCache_GetValue(This->cache, &key, &pv)))
            {
                if (pv.vt != VT_EMPTY) nonempty++;
                PropVariantClear(&pv);
            }
        }
        *cProps = nonempty;
    }
    LeaveCriticalSection(&This->lock);
    return hr;
}

static HRESULT WINAPI pss_GetAt(IPropertyStore *iface, DWORD iProp, PROPERTYKEY *pkey)
{
    struct pss_propstore *This = pss_impl_from_IPropertyStore(iface);
    DWORD total = 0, idx = 0, i;
    HRESULT hr;

    if (!pkey) return E_POINTER;
    *pkey = PKEY_Null;

    EnterCriticalSection(&This->lock);
    hr = pss_ensure_enumerated_locked(This);
    if (SUCCEEDED(hr))
        hr = IPropertyStoreCache_GetCount(This->cache, &total);
    if (SUCCEEDED(hr))
    {
        hr = E_INVALIDARG;
        for (i = 0; i < total; i++)
        {
            PROPERTYKEY key;
            PROPVARIANT pv;
            if (SUCCEEDED(IPropertyStoreCache_GetAt(This->cache, i, &key)) &&
                SUCCEEDED(IPropertyStoreCache_GetValue(This->cache, &key, &pv)))
            {
                BOOL is_nonempty = (pv.vt != VT_EMPTY);
                PropVariantClear(&pv);
                if (is_nonempty)
                {
                    if (idx == iProp)
                    {
                        *pkey = key;
                        hr = S_OK;
                        break;
                    }
                    idx++;
                }
            }
        }
    }
    LeaveCriticalSection(&This->lock);
    return hr;
}

static HRESULT WINAPI pss_GetValue(IPropertyStore *iface, REFPROPERTYKEY key, PROPVARIANT *pv)
{
    struct pss_propstore *This = pss_impl_from_IPropertyStore(iface);
    PSC_STATE state;
    IPropertyStorage *pstg = NULL;
    HRESULT hr;

    if (!pv) return E_POINTER;
    PropVariantInit(pv);

    EnterCriticalSection(&This->lock);

    hr = IPropertyStoreCache_GetValueAndState(This->cache, key, pv, &state);
    if (SUCCEEDED(hr))
    {
        LeaveCriticalSection(&This->lock);
        return S_OK;
    }

    hr = IPropertySetStorage_Open(This->ppss, &key->fmtid,
                                  STGM_DIRECT | STGM_READ | STGM_SHARE_EXCLUSIVE, &pstg);
    if (FAILED(hr))
    {
        PROPVARIANT empty_pv;
        PropVariantInit(&empty_pv);
        IPropertyStoreCache_SetValueAndState(This->cache, key, &empty_pv, PSC_NORMAL);
        LeaveCriticalSection(&This->lock);
        return S_OK;
    }

    {
        PROPSPEC spec;
        spec.ulKind = PRSPEC_PROPID;
        spec.propid = key->pid;
        hr = IPropertyStorage_ReadMultiple(pstg, 1, &spec, pv);
        IPropertyStorage_Release(pstg);
        if (SUCCEEDED(hr))
        {
            IPropertyStoreCache_SetValueAndState(This->cache, key, pv, PSC_NORMAL);
            hr = S_OK;
        }
    }

    LeaveCriticalSection(&This->lock);
    return hr;
}

static HRESULT WINAPI pss_SetValue(IPropertyStore *iface, REFPROPERTYKEY key, REFPROPVARIANT propvar)
{
    struct pss_propstore *This = pss_impl_from_IPropertyStore(iface);
    HRESULT hr;

    if (!(This->grfMode & STGM_READWRITE))
        return STG_E_ACCESSDENIED;

    EnterCriticalSection(&This->lock);
    hr = IPropertyStoreCache_SetValueAndState(This->cache, key, propvar, PSC_DIRTY);
    LeaveCriticalSection(&This->lock);
    return hr;
}

static HRESULT WINAPI pss_Commit(IPropertyStore *iface)
{
    struct pss_propstore *This = pss_impl_from_IPropertyStore(iface);
    DWORD count = 0, i;
    HRESULT hr = S_OK;

    if (!(This->grfMode & STGM_READWRITE))
        return STG_E_ACCESSDENIED;

    EnterCriticalSection(&This->lock);

    hr = IPropertyStoreCache_GetCount(This->cache, &count);
    for (i = 0; SUCCEEDED(hr) && i < count; i++)
    {
        PROPERTYKEY key;
        PROPVARIANT pv;
        PSC_STATE state;

        if (FAILED(IPropertyStoreCache_GetAt(This->cache, i, &key)))
            continue;
        PropVariantInit(&pv);
        if (FAILED(IPropertyStoreCache_GetValueAndState(This->cache, &key, &pv, &state)))
            continue;

        if (state == PSC_DIRTY)
        {
            IPropertyStorage *pstg = NULL;
            PROPSPEC spec;
            spec.ulKind = PRSPEC_PROPID;
            spec.propid = key.pid;

            hr = IPropertySetStorage_Open(This->ppss, &key.fmtid,
                                          STGM_READWRITE | STGM_SHARE_EXCLUSIVE, &pstg);
            if (hr == STG_E_FILENOTFOUND && pv.vt != VT_EMPTY)
            {
                hr = IPropertySetStorage_Create(This->ppss, &key.fmtid, NULL, PROPSETFLAG_DEFAULT,
                                                STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, &pstg);
            }

            if (SUCCEEDED(hr) && pstg)
            {
                if (pv.vt == VT_EMPTY)
                    hr = IPropertyStorage_DeleteMultiple(pstg, 1, &spec);
                else
                    hr = IPropertyStorage_WriteMultiple(pstg, 1, &spec, &pv, PID_FIRST_USABLE);
                if (SUCCEEDED(hr))
                    hr = IPropertyStorage_Commit(pstg, STGC_DEFAULT);
                IPropertyStorage_Release(pstg);
                if (SUCCEEDED(hr))
                    IPropertyStoreCache_SetState(This->cache, &key, PSC_NORMAL);
            }
            else if (hr == STG_E_FILENOTFOUND && pv.vt == VT_EMPTY)
            {
                hr = S_OK;
                IPropertyStoreCache_SetState(This->cache, &key, PSC_NORMAL);
            }
        }
        PropVariantClear(&pv);
    }

    LeaveCriticalSection(&This->lock);
    return hr;
}

static const IPropertyStoreVtbl pss_propstore_vtbl =
{
    pss_QueryInterface,
    pss_AddRef,
    pss_Release,
    pss_GetCount,
    pss_GetAt,
    pss_GetValue,
    pss_SetValue,
    pss_Commit
};

static HRESULT WINAPI pss_caps_QueryInterface(IPropertyStoreCapabilities *iface, REFIID riid, void **ppv)
{
    return pss_qi_common(pss_impl_from_IPropertyStoreCapabilities(iface), riid, ppv);
}

static ULONG WINAPI pss_caps_AddRef(IPropertyStoreCapabilities *iface)
{
    return pss_addref_common(pss_impl_from_IPropertyStoreCapabilities(iface));
}

static ULONG WINAPI pss_caps_Release(IPropertyStoreCapabilities *iface)
{
    return pss_release_common(pss_impl_from_IPropertyStoreCapabilities(iface));
}

static HRESULT WINAPI pss_caps_IsPropertyWritable(IPropertyStoreCapabilities *iface, REFPROPERTYKEY key)
{
    struct pss_propstore *This = pss_impl_from_IPropertyStoreCapabilities(iface);
    IPropertyStoreCapabilities *inner = NULL;
    HRESULT hr;

    if (SUCCEEDED(IPropertySetStorage_QueryInterface(This->ppss, &IID_IPropertyStoreCapabilities, (void **)&inner)))
    {
        hr = IPropertyStoreCapabilities_IsPropertyWritable(inner, key);
        IPropertyStoreCapabilities_Release(inner);
        return hr;
    }
    return S_OK;
}

static const IPropertyStoreCapabilitiesVtbl pss_caps_vtbl =
{
    pss_caps_QueryInterface,
    pss_caps_AddRef,
    pss_caps_Release,
    pss_caps_IsPropertyWritable
};

HRESULT WINAPI PSCreatePropertyStoreFromPropertySetStorage(IPropertySetStorage *ppss, DWORD grfMode,
                                                           REFIID riid, void **ppv)
{
    struct pss_propstore *This;
    HRESULT hr;

    TRACE("(%p, %#lx, %s, %p)\n", ppss, grfMode, debugstr_guid(riid), ppv);

    if (!ppss || !ppv)
        return E_POINTER;
    *ppv = NULL;

    This = calloc(1, sizeof(*This));
    if (!This)
        return E_OUTOFMEMORY;

    This->IPropertyStore_iface.lpVtbl = &pss_propstore_vtbl;
    This->IPropertyStoreCapabilities_iface.lpVtbl = &pss_caps_vtbl;
    This->ref = 1;
    This->grfMode = grfMode;
    InitializeCriticalSectionEx(&This->lock, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);
    This->lock.DebugInfo->Spare[0] = (DWORD_PTR)(__FILE__ ": pss_propstore.lock");

    hr = IPropertySetStorage_QueryInterface(ppss, &IID_IPropertySetStorage, (void **)&This->ppss);
    if (SUCCEEDED(hr))
        hr = PSCreateMemoryPropertyStore(&IID_IPropertyStoreCache, (void **)&This->cache);
    if (SUCCEEDED(hr))
        hr = pss_qi_common(This, riid, ppv);

    pss_release_common(This);
    return hr;
}

HRESULT WINAPI PSCreatePropertyStoreFromObject(IUnknown *obj, DWORD access, REFIID riid, void **ret)
{
    IPropertyStore *pps = NULL;
    IPropertySetStorage *ppss = NULL;
    HRESULT hr;

    TRACE("(%p, %#lx, %s, %p)\n", obj, access, debugstr_guid(riid), ret);

    if (!obj || !ret)
        return E_POINTER;
    *ret = NULL;

    hr = IUnknown_QueryInterface(obj, &IID_IPropertyStore, (void **)&pps);
    if (SUCCEEDED(hr))
    {
        hr = IPropertyStore_QueryInterface(pps, riid, ret);
        IPropertyStore_Release(pps);
        return hr;
    }

    hr = IUnknown_QueryInterface(obj, &IID_IPropertySetStorage, (void **)&ppss);
    if (FAILED(hr))
        return hr;

    hr = PSCreatePropertyStoreFromPropertySetStorage(ppss, access, riid, ret);
    IPropertySetStorage_Release(ppss);
    return hr;
}
