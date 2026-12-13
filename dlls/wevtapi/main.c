/*
 * Windows Event Log API (wevtapi.dll)
 *
 * Copyright 2012 Austin English
 * Copyright 2012 André Hentschel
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
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winnls.h"
#include "winerror.h"
#include "winevt.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wevtapi);

static const WCHAR classic_eventlog_keyW[] = L"System\\CurrentControlSet\\Services\\EventLog";
static const WCHAR crimson_channels_keyW[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WINEVT\\Channels";
static const WCHAR crimson_publishers_keyW[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WINEVT\\Publishers";
static const WCHAR default_channel_sddlW[] =
    L"O:BAG:SYD:(A;;0xf0007;;;SY)(A;;0x7;;;BA)(A;;0x3;;;BO)(A;;0x5;;;SO)"
    L"(A;;0x1;;;IU)(A;;0x3;;;SU)(A;;0x1;;;S-1-5-3)(A;;0x2;;;S-1-5-33)(A;;0x1;;;S-1-5-32-573)";

/* =========================================================================
 * Allocation & String Helpers
 * ========================================================================= */

static void *evt_alloc(SIZE_T size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size ? size : 1);
}

static void *evt_realloc(void *ptr, SIZE_T size)
{
    if (!ptr)
        return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size ? size : 1);
    return HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ptr, size ? size : 1);
}

static void evt_free(void *ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

static WCHAR *evt_strdup(const WCHAR *s)
{
    SIZE_T len;
    WCHAR *copy;

    if (!s)
        return NULL;
    len = wcslen(s) + 1;
    copy = evt_alloc(len * sizeof(WCHAR));
    if (copy)
        memcpy(copy, s, len * sizeof(WCHAR));
    return copy;
}

static WCHAR *evt_strndup(const WCHAR *s, SIZE_T chars)
{
    WCHAR *copy;

    if (!s)
        return NULL;
    copy = evt_alloc((chars + 1) * sizeof(WCHAR));
    if (copy)
    {
        memcpy(copy, s, chars * sizeof(WCHAR));
        copy[chars] = L'\0';
    }
    return copy;
}

struct wstr_builder
{
    WCHAR *buf;
    SIZE_T len;
    SIZE_T cap;
    BOOL failed;
};

static BOOL sb_reserve(struct wstr_builder *sb, SIZE_T extra)
{
    const SIZE_T max_chars = SIZE_MAX / sizeof(WCHAR);
    SIZE_T needed, new_cap;
    WCHAR *new_buf;

    if (sb->failed)
        return FALSE;
    if (extra >= max_chars || sb->len >= max_chars - extra)
    {
        sb->failed = TRUE;
        return FALSE;
    }
    needed = sb->len + extra + 1;
    if (needed <= sb->cap)
        return TRUE;
    new_cap = sb->cap ? sb->cap : 256;
    while (new_cap < needed)
    {
        if (new_cap > max_chars / 2)
        {
            new_cap = needed;
            break;
        }
        new_cap *= 2;
    }
    new_buf = evt_realloc(sb->buf, new_cap * sizeof(WCHAR));
    if (!new_buf)
    {
        sb->failed = TRUE;
        return FALSE;
    }
    sb->buf = new_buf;
    sb->cap = new_cap;
    return TRUE;
}

static WCHAR *evt_full_path(const WCHAR *path)
{
    DWORD len, len2;
    WCHAR *buf;

    if (!path || !path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    len = GetFullPathNameW(path, 0, NULL, NULL);
    if (!len || (SIZE_T)len >= SIZE_MAX / sizeof(WCHAR))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    buf = evt_alloc((SIZE_T)(len + 1) * sizeof(WCHAR));
    if (!buf)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    len2 = GetFullPathNameW(path, len + 1, buf, NULL);
    if (!len2 || len2 >= len + 1)
    {
        evt_free(buf);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return NULL;
    }
    return buf;
}

static BOOL sb_append_n(struct wstr_builder *sb, const WCHAR *s, SIZE_T n)
{
    if (!sb_reserve(sb, n))
        return FALSE;
    memcpy(sb->buf + sb->len, s, n * sizeof(WCHAR));
    sb->len += n;
    sb->buf[sb->len] = L'\0';
    return TRUE;
}

static BOOL sb_append(struct wstr_builder *sb, const WCHAR *s)
{
    if (!s)
        return TRUE;
    return sb_append_n(sb, s, wcslen(s));
}

static BOOL sb_append_escaped(struct wstr_builder *sb, const WCHAR *s)
{
    const WCHAR *p;

    if (!s)
        return TRUE;
    for (p = s; *p; p++)
    {
        switch (*p)
        {
        case L'&':  if (!sb_append(sb, L"&amp;")) return FALSE; break;
        case L'<':  if (!sb_append(sb, L"&lt;")) return FALSE; break;
        case L'>':  if (!sb_append(sb, L"&gt;")) return FALSE; break;
        case L'\'': if (!sb_append(sb, L"&apos;")) return FALSE; break;
        case L'"':  if (!sb_append(sb, L"&quot;")) return FALSE; break;
        default:    if (!sb_append_n(sb, p, 1)) return FALSE; break;
        }
    }
    return TRUE;
}

static BOOL parse_hex_nibble(WCHAR c, BYTE *out)
{
    if (c >= L'0' && c <= L'9') { *out = (BYTE)(c - L'0'); return TRUE; }
    if (c >= L'a' && c <= L'f') { *out = (BYTE)(c - L'a' + 10); return TRUE; }
    if (c >= L'A' && c <= L'F') { *out = (BYTE)(c - L'A' + 10); return TRUE; }
    return FALSE;
}

static BOOL parse_hex_bytes(const WCHAR *s, BYTE *dst, SIZE_T count)
{
    SIZE_T i;
    for (i = 0; i < count; i++)
    {
        BYTE hi, lo;
        if (!parse_hex_nibble(s[2 * i], &hi) || !parse_hex_nibble(s[2 * i + 1], &lo))
            return FALSE;
        dst[i] = (BYTE)((hi << 4) | lo);
    }
    return TRUE;
}

static BOOL parse_guid_w(const WCHAR *s, GUID *guid)
{
    BYTE b[16];
    BOOL braced = FALSE;

    if (!s || !guid)
        return FALSE;
    if (*s == L'{')
    {
        braced = TRUE;
        s++;
    }
    /* XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX */
    if (wcslen(s) < 36)
        return FALSE;
    if (s[8] != L'-' || s[13] != L'-' || s[18] != L'-' || s[23] != L'-')
        return FALSE;
    if (braced && (s[36] != L'}' || s[37] != L'\0'))
        return FALSE;
    if (!braced && s[36] != L'\0')
        return FALSE;

    if (!parse_hex_bytes(s, b, 4) ||
        !parse_hex_bytes(s + 9, b + 4, 2) ||
        !parse_hex_bytes(s + 14, b + 6, 2) ||
        !parse_hex_bytes(s + 19, b + 8, 2) ||
        !parse_hex_bytes(s + 24, b + 10, 6))
        return FALSE;

    guid->Data1 = ((DWORD)b[0] << 24) | ((DWORD)b[1] << 16) | ((DWORD)b[2] << 8) | b[3];
    guid->Data2 = ((WORD)b[4] << 8) | b[5];
    guid->Data3 = ((WORD)b[6] << 8) | b[7];
    memcpy(guid->Data4, b + 8, 8);
    return TRUE;
}

static void format_guid_w(const GUID *g, WCHAR out[40])
{
    swprintf(out, 40, L"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
             (unsigned)g->Data1, (unsigned)g->Data2, (unsigned)g->Data3,
             g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3],
             g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

/* =========================================================================
 * Thread-Local Extended Status
 * ========================================================================= */

static DWORD evt_tls_index = TLS_OUT_OF_INDEXES;

static void evt_clear_ext_status(void)
{
    WCHAR *msg;
    if (evt_tls_index == TLS_OUT_OF_INDEXES)
        return;
    msg = TlsGetValue(evt_tls_index);
    if (msg)
    {
        evt_free(msg);
        TlsSetValue(evt_tls_index, NULL);
    }
}

/* =========================================================================
 * Typed Ref-Counted Handle Table (15 Handle Types)
 * ========================================================================= */

enum evt_handle_type
{
    EVT_HANDLE_SESSION             = 1,
    EVT_HANDLE_QUERY               = 2,
    EVT_HANDLE_SUBSCRIPTION_PULL   = 3,
    EVT_HANDLE_SUBSCRIPTION_PUSH   = 4,
    EVT_HANDLE_EVENT               = 5,
    EVT_HANDLE_BOOKMARK            = 6,
    EVT_HANDLE_RENDER_CONTEXT      = 7,
    EVT_HANDLE_CHANNEL_ENUM        = 8,
    EVT_HANDLE_CHANNEL_CONFIG      = 9,
    EVT_HANDLE_PUBLISHER_ENUM      = 10,
    EVT_HANDLE_PUBLISHER_METADATA  = 11,
    EVT_HANDLE_EVENT_METADATA_ENUM = 12,
    EVT_HANDLE_EVENT_METADATA      = 13,
    EVT_HANDLE_LOG                 = 14,
    EVT_HANDLE_OBJECT_ARRAY        = 15
};

#define EVT_TYPE_MASK(t) (1u << (t))

struct evt_object
{
    enum evt_handle_type type;
    LONG refcount;
    BOOL read_only;
    LONG cancelled;
    CRITICAL_SECTION lock;
    BOOL lock_init;
    void (*destroy)(struct evt_object *obj);
};

struct evt_handle_slot
{
    struct evt_object *obj;
    BYTE gen;
};

static CRITICAL_SECTION evt_cs;
static CRITICAL_SECTION_DEBUG evt_cs_debug =
{
    0, 0, &evt_cs,
    { &evt_cs_debug.ProcessLocksList, &evt_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": evt_cs") }
};
static CRITICAL_SECTION evt_cs = { &evt_cs_debug, -1, 0, 0, 0, 0 };

static struct evt_handle_slot *handle_table;
static SIZE_T handle_table_cap;

static void evt_release_obj(struct evt_object *obj)
{
    if (!obj)
        return;
    if (InterlockedDecrement(&obj->refcount) == 0)
    {
        if (obj->destroy)
            obj->destroy(obj);
        if (obj->lock_init)
            DeleteCriticalSection(&obj->lock);
        evt_free(obj);
    }
}

static EVT_HANDLE evt_alloc_handle(struct evt_object *obj)
{
    SIZE_T i, new_cap;
    struct evt_handle_slot *new_tbl;
    EVT_HANDLE h;

    obj->refcount = 1;
    if (!obj->lock_init)
    {
        InitializeCriticalSection(&obj->lock);
        obj->lock_init = TRUE;
    }

    EnterCriticalSection(&evt_cs);
    for (i = 0; i < handle_table_cap; i++)
    {
        if (!handle_table[i].obj)
            break;
    }
    if (i >= handle_table_cap)
    {
        if (handle_table_cap >= 0xfffffeu)
        {
            LeaveCriticalSection(&evt_cs);
            evt_release_obj(obj);
            SetLastError(ERROR_OUTOFMEMORY);
            return NULL;
        }
        new_cap = handle_table_cap ? handle_table_cap * 2 : 64;
        if (new_cap > 0xfffffeu)
            new_cap = 0xfffffeu;
        new_tbl = evt_realloc(handle_table, new_cap * sizeof(*new_tbl));
        if (!new_tbl)
        {
            LeaveCriticalSection(&evt_cs);
            evt_release_obj(obj);
            SetLastError(ERROR_OUTOFMEMORY);
            return NULL;
        }
        handle_table = new_tbl;
        handle_table_cap = new_cap;
    }

    if (handle_table[i].gen == 0)
        handle_table[i].gen = 1;
    handle_table[i].obj = obj;
    h = (EVT_HANDLE)(ULONG_PTR)(((ULONG_PTR)handle_table[i].gen << 24) | (ULONG_PTR)(i + 1));
    LeaveCriticalSection(&evt_cs);
    return h;
}

static struct evt_object *evt_lookup_mask(EVT_HANDLE h, DWORD type_mask)
{
    UINT64 raw = (ULONG_PTR)h;
    SIZE_T slot;
    BYTE gen;
    struct evt_object *obj = NULL;

    if (!h)
        return NULL;
    slot = (SIZE_T)(raw & 0xffffffu);
    if (slot == 0)
        return NULL;
    slot -= 1;
    gen = (BYTE)((raw >> 24) & 0xffu);
    if ((raw >> 32) != 0 || gen == 0)
        return NULL;

    EnterCriticalSection(&evt_cs);
    if (slot < handle_table_cap && handle_table[slot].obj && handle_table[slot].gen == gen)
    {
        if (!type_mask || (EVT_TYPE_MASK(handle_table[slot].obj->type) & type_mask))
        {
            obj = handle_table[slot].obj;
            InterlockedIncrement(&obj->refcount);
        }
    }
    LeaveCriticalSection(&evt_cs);
    return obj;
}

static struct evt_object *evt_lookup(EVT_HANDLE h, enum evt_handle_type type)
{
    return evt_lookup_mask(h, EVT_TYPE_MASK(type));
}

static BOOL evt_validate_session(EVT_HANDLE session)
{
    struct evt_object *obj;

    if (!session)
        return TRUE;
    obj = evt_lookup(session, EVT_HANDLE_SESSION);
    if (!obj)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    evt_release_obj(obj);
    return TRUE;
}

/* =========================================================================
 * EVT_VARIANT Serialization Helpers (Scalar Count Preserved!)
 * ========================================================================= */

static BOOL write_var_null(DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    *used = sizeof(EVT_VARIANT);
    if (buf_size < sizeof(EVT_VARIANT) || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    buf->UInt64Val = 0;
    buf->Type = EvtVarTypeNull;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static BOOL write_var_bool(BOOL val, DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    *used = sizeof(EVT_VARIANT);
    if (buf_size < sizeof(EVT_VARIANT) || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    buf->UInt64Val = 0;
    buf->BooleanVal = val ? TRUE : FALSE;
    buf->Type = EvtVarTypeBoolean;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static BOOL write_var_u32(UINT32 val, DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    *used = sizeof(EVT_VARIANT);
    if (buf_size < sizeof(EVT_VARIANT) || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    buf->UInt64Val = 0;
    buf->UInt32Val = val;
    buf->Type = EvtVarTypeUInt32;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static BOOL write_var_u64(UINT64 val, DWORD type, DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    *used = sizeof(EVT_VARIANT);
    if (buf_size < sizeof(EVT_VARIANT) || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    buf->UInt64Val = val;
    buf->Type = type;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static BOOL write_var_string(const WCHAR *str, DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    SIZE_T slen, str_bytes, needed;

    if (!str)
        return write_var_null(buf_size, buf, used);

    slen = wcslen(str);
    if (slen >= ((SIZE_T)MAXDWORD - sizeof(EVT_VARIANT)) / sizeof(WCHAR))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }
    str_bytes = (slen + 1) * sizeof(WCHAR);
    needed = sizeof(EVT_VARIANT) + str_bytes;
    *used = (DWORD)needed;
    if ((SIZE_T)buf_size < needed || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    buf->UInt64Val = 0;
    buf->StringVal = (LPWSTR)(buf + 1);
    memcpy((LPWSTR)buf->StringVal, str, str_bytes);
    buf->Type = EvtVarTypeString;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static BOOL write_var_guid(const GUID *guid, DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    DWORD needed = sizeof(EVT_VARIANT) + sizeof(GUID);

    if (!guid)
        return write_var_null(buf_size, buf, used);

    *used = needed;
    if (buf_size < needed || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    buf->UInt64Val = 0;
    buf->GuidVal = (GUID *)(buf + 1);
    *buf->GuidVal = *guid;
    buf->Type = EvtVarTypeGuid;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static BOOL write_var_u32_array(const UINT32 *vals, DWORD count, DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    SIZE_T needed;

    if ((SIZE_T)count > ((SIZE_T)MAXDWORD - sizeof(EVT_VARIANT)) / sizeof(UINT32))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }
    needed = sizeof(EVT_VARIANT) + (SIZE_T)count * sizeof(UINT32);
    *used = (DWORD)needed;
    if ((SIZE_T)buf_size < needed || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    buf->UInt64Val = 0;
    if (count > 0)
    {
        buf->UInt32Arr = (UINT32 *)(buf + 1);
        memcpy(buf->UInt32Arr, vals, (SIZE_T)count * sizeof(UINT32));
    }
    else
    {
        buf->UInt32Arr = NULL;
    }
    buf->Count = count;
    buf->Type = EvtVarTypeUInt32 | EVT_VARIANT_TYPE_ARRAY;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static BOOL write_var_string_array(WCHAR *const *strs, DWORD count, DWORD buf_size, PEVT_VARIANT buf, PDWORD used)
{
    SIZE_T needed;
    DWORD i;
    BYTE *cursor;
    LPWSTR *ptrs;

    if ((SIZE_T)count > ((SIZE_T)MAXDWORD - sizeof(EVT_VARIANT)) / sizeof(LPWSTR))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }
    needed = sizeof(EVT_VARIANT) + (SIZE_T)count * sizeof(LPWSTR);

    for (i = 0; i < count; i++)
    {
        SIZE_T slen = wcslen(strs[i] ? strs[i] : L"");
        SIZE_T sbytes;
        if (slen >= ((SIZE_T)MAXDWORD - needed) / sizeof(WCHAR))
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        sbytes = (slen + 1) * sizeof(WCHAR);
        needed += sbytes;
    }

    *used = (DWORD)needed;
    if ((SIZE_T)buf_size < needed || !buf)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    buf->UInt64Val = 0;
    if (count > 0)
    {
        ptrs = (LPWSTR *)(buf + 1);
        cursor = (BYTE *)(ptrs + count);
        for (i = 0; i < count; i++)
        {
            const WCHAR *s = strs[i] ? strs[i] : L"";
            SIZE_T bytes = (wcslen(s) + 1) * sizeof(WCHAR);
            ptrs[i] = (LPWSTR)cursor;
            memcpy(cursor, s, bytes);
            cursor += bytes;
        }
        buf->StringArr = ptrs;
    }
    else
    {
        buf->StringArr = NULL;
    }
    buf->Count = count;
    buf->Type = EvtVarTypeString | EVT_VARIANT_TYPE_ARRAY;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

/* =========================================================================
 * Object Structures
 * ========================================================================= */

struct evt_session_obj
{
    struct evt_object hdr;
    WCHAR *server;
};

struct evt_string_enum_obj
{
    struct evt_object hdr;
    WCHAR **items;
    DWORD count;
    DWORD cursor;
};

struct evt_channel_config_obj
{
    struct evt_object hdr;
    WCHAR *channel_path;
    BOOL is_classic;

    BOOL enabled;
    UINT32 isolation;
    UINT32 type;
    WCHAR *owning_publisher;
    WCHAR *access;
    BOOL retention;
    BOOL auto_backup;
    UINT64 max_size;
    WCHAR *log_file_path;

    BOOL has_level;    UINT32 level;
    BOOL has_keywords; UINT64 keywords;
    BOOL has_ctrl_guid; GUID ctrl_guid;
    BOOL has_buf_size; UINT32 buf_size;
    BOOL has_min_bufs; UINT32 min_bufs;
    BOOL has_max_bufs; UINT32 max_bufs;
    BOOL has_latency;  UINT32 latency;
    BOOL has_clock;    UINT32 clock_type;
    BOOL has_sid_type; UINT32 sid_type;
    BOOL has_file_max; UINT32 file_max;

    WCHAR **publishers;
    DWORD publisher_count;

    BOOL dirty[EvtChannelConfigPropertyIdEND];
};

struct evt_chan_ref_item
{
    WCHAR *path;
    UINT32 index;
    UINT32 id;
    UINT32 flags;
    UINT32 msg_id;
};

struct evt_level_item
{
    WCHAR *name;
    UINT32 value;
    UINT32 msg_id;
};

struct evt_task_item
{
    WCHAR *name;
    BOOL has_guid;
    GUID event_guid;
    UINT32 value;
    UINT32 msg_id;
};

struct evt_opcode_item
{
    WCHAR *name;
    UINT32 value;
    UINT32 msg_id;
};

struct evt_keyword_item
{
    WCHAR *name;
    UINT64 value;
    UINT32 msg_id;
};

struct evt_event_meta_item
{
    UINT32 event_id;
    UINT32 version;
    UINT32 channel;
    UINT32 level;
    UINT32 opcode;
    UINT32 task;
    UINT64 keyword;
    UINT32 msg_id;
    WCHAR *tmpl;
};

struct evt_publisher_meta_obj
{
    struct evt_object hdr;
    WCHAR *publisher_id;
    LCID locale;
    BOOL has_guid;
    GUID guid;
    WCHAR *resource_file;
    WCHAR *param_file;
    WCHAR *message_file;
    WCHAR *help_link;
    UINT32 publisher_msg_id;

    struct evt_chan_ref_item *chan_refs;
    DWORD chan_ref_count;
    struct evt_level_item *levels;
    DWORD level_count;
    struct evt_task_item *tasks;
    DWORD task_count;
    struct evt_opcode_item *opcodes;
    DWORD opcode_count;
    struct evt_keyword_item *keywords;
    DWORD keyword_count;
    struct evt_event_meta_item *events;
    DWORD event_count;
};

struct evt_object_array_obj
{
    struct evt_object hdr;
    EVT_PUBLISHER_METADATA_PROPERTY_ID kind;
    DWORD count;
    struct evt_chan_ref_item *chan_refs;
    struct evt_level_item *levels;
    struct evt_task_item *tasks;
    struct evt_opcode_item *opcodes;
    struct evt_keyword_item *keywords;
};

struct evt_event_meta_enum_obj
{
    struct evt_object hdr;
    struct evt_publisher_meta_obj *pub;
    DWORD cursor;
};

struct evt_event_meta_obj
{
    struct evt_object hdr;
    struct evt_event_meta_item item;
};

struct evt_event_data_item
{
    WCHAR *name;
    WCHAR *value;
};

struct evt_event_record
{
    WCHAR *channel;
    WCHAR *source_path;
    WCHAR *provider_name;
    BOOL has_provider_guid;
    GUID provider_guid;
    UINT32 event_id;
    UINT32 qualifiers;
    UINT32 version;
    UINT32 level;
    UINT32 task;
    UINT32 opcode;
    UINT64 keywords;
    UINT64 time_created;
    UINT64 record_id;
    UINT32 process_id;
    UINT32 thread_id;
    WCHAR *computer;
    struct evt_event_data_item *data;
    DWORD data_count;
    UINT32 query_id;
};

struct evt_event_obj
{
    struct evt_object hdr;
    struct evt_event_record rec;
};

struct evt_bookmark_entry
{
    WCHAR *channel;
    UINT64 record_id;
    BOOL is_current;
};

struct evt_bookmark_obj
{
    struct evt_object hdr;
    struct evt_bookmark_entry *entries;
    DWORD count;
    WCHAR *cached_xml;
};

struct evt_render_ctx_obj
{
    struct evt_object hdr;
    DWORD flags;
    WCHAR **paths;
    DWORD path_count;
};

struct evt_log_obj
{
    struct evt_object hdr;
    BOOL is_file;
    WCHAR *path;
};

struct evt_query_obj
{
    struct evt_object hdr;
    struct evt_event_record *records;
    DWORD count;
    LONGLONG cursor; /* 0..count, next record to return */
    WCHAR **query_names;
    UINT32 *query_statuses;
    DWORD query_name_count;
    HANDLE signal_event;
    EVT_SUBSCRIBE_CALLBACK callback;
    void *callback_ctx;
};

/* =========================================================================
 * In-Memory Channel Event Store
 * ========================================================================= */

struct evt_channel_store
{
    WCHAR *channel;
    struct evt_event_record *records;
    DWORD count;
    DWORD cap;
    UINT64 next_record_id;
    FILETIME create_time;
    FILETIME write_time;
};

static struct evt_channel_store *channel_stores;
static DWORD channel_store_count;

static void free_event_record_contents(struct evt_event_record *r)
{
    DWORD i;
    evt_free(r->channel);
    evt_free(r->source_path);
    evt_free(r->provider_name);
    evt_free(r->computer);
    for (i = 0; i < r->data_count; i++)
    {
        evt_free(r->data[i].name);
        evt_free(r->data[i].value);
    }
    evt_free(r->data);
    memset(r, 0, sizeof(*r));
}

static BOOL clone_event_record(const struct evt_event_record *src, struct evt_event_record *dst)
{
    DWORD i;

    memset(dst, 0, sizeof(*dst));
    if (src->channel && !(dst->channel = evt_strdup(src->channel))) goto oom;
    if (src->source_path && !(dst->source_path = evt_strdup(src->source_path))) goto oom;
    if (src->provider_name && !(dst->provider_name = evt_strdup(src->provider_name))) goto oom;
    dst->has_provider_guid = src->has_provider_guid;
    dst->provider_guid = src->provider_guid;
    dst->event_id = src->event_id;
    dst->qualifiers = src->qualifiers;
    dst->version = src->version;
    dst->level = src->level;
    dst->task = src->task;
    dst->opcode = src->opcode;
    dst->keywords = src->keywords;
    dst->time_created = src->time_created;
    dst->record_id = src->record_id;
    dst->process_id = src->process_id;
    dst->thread_id = src->thread_id;
    if (src->computer && !(dst->computer = evt_strdup(src->computer))) goto oom;
    dst->query_id = src->query_id;
    if (src->data_count > 0)
    {
        dst->data = evt_alloc(src->data_count * sizeof(*dst->data));
        if (!dst->data)
            goto oom;
        dst->data_count = src->data_count;
        for (i = 0; i < src->data_count; i++)
        {
            if (src->data[i].name && !(dst->data[i].name = evt_strdup(src->data[i].name))) goto oom;
            if (src->data[i].value && !(dst->data[i].value = evt_strdup(src->data[i].value))) goto oom;
        }
    }
    return TRUE;

oom:
    free_event_record_contents(dst);
    return FALSE;
}

static struct evt_channel_store *find_or_create_channel_store_locked(const WCHAR *channel, BOOL create)
{
    DWORD i;
    struct evt_channel_store *new_arr;
    WCHAR *ch_copy;

    for (i = 0; i < channel_store_count; i++)
    {
        if (!_wcsicmp(channel_stores[i].channel, channel))
            return &channel_stores[i];
    }
    if (!create)
        return NULL;

    ch_copy = evt_strdup(channel);
    if (!ch_copy)
        return NULL;

    new_arr = evt_realloc(channel_stores, (channel_store_count + 1) * sizeof(*new_arr));
    if (!new_arr)
    {
        evt_free(ch_copy);
        return NULL;
    }
    channel_stores = new_arr;
    memset(&channel_stores[channel_store_count], 0, sizeof(channel_stores[0]));
    channel_stores[channel_store_count].channel = ch_copy;
    channel_stores[channel_store_count].next_record_id = 1;
    GetSystemTimeAsFileTime(&channel_stores[channel_store_count].create_time);
    channel_stores[channel_store_count].write_time = channel_stores[channel_store_count].create_time;
    return &channel_stores[channel_store_count++];
}

/* =========================================================================
 * Object Destructors
 * ========================================================================= */

static void destroy_session(struct evt_object *obj)
{
    struct evt_session_obj *s = (struct evt_session_obj *)obj;
    evt_free(s->server);
}

static void destroy_string_enum(struct evt_object *obj)
{
    struct evt_string_enum_obj *e = (struct evt_string_enum_obj *)obj;
    DWORD i;
    for (i = 0; i < e->count; i++)
        evt_free(e->items[i]);
    evt_free(e->items);
}

static void destroy_channel_config(struct evt_object *obj)
{
    struct evt_channel_config_obj *c = (struct evt_channel_config_obj *)obj;
    DWORD i;
    evt_free(c->channel_path);
    evt_free(c->owning_publisher);
    evt_free(c->access);
    evt_free(c->log_file_path);
    for (i = 0; i < c->publisher_count; i++)
        evt_free(c->publishers[i]);
    evt_free(c->publishers);
}

static void destroy_publisher_meta(struct evt_object *obj)
{
    struct evt_publisher_meta_obj *p = (struct evt_publisher_meta_obj *)obj;
    DWORD i;
    evt_free(p->publisher_id);
    evt_free(p->resource_file);
    evt_free(p->param_file);
    evt_free(p->message_file);
    evt_free(p->help_link);
    for (i = 0; i < p->chan_ref_count; i++) evt_free(p->chan_refs[i].path);
    evt_free(p->chan_refs);
    for (i = 0; i < p->level_count; i++) evt_free(p->levels[i].name);
    evt_free(p->levels);
    for (i = 0; i < p->task_count; i++) evt_free(p->tasks[i].name);
    evt_free(p->tasks);
    for (i = 0; i < p->opcode_count; i++) evt_free(p->opcodes[i].name);
    evt_free(p->opcodes);
    for (i = 0; i < p->keyword_count; i++) evt_free(p->keywords[i].name);
    evt_free(p->keywords);
    for (i = 0; i < p->event_count; i++) evt_free(p->events[i].tmpl);
    evt_free(p->events);
}

static void destroy_object_array(struct evt_object *obj)
{
    struct evt_object_array_obj *a = (struct evt_object_array_obj *)obj;
    DWORD i;
    for (i = 0; i < a->count; i++)
    {
        if (a->chan_refs) evt_free(a->chan_refs[i].path);
        if (a->levels) evt_free(a->levels[i].name);
        if (a->tasks) evt_free(a->tasks[i].name);
        if (a->opcodes) evt_free(a->opcodes[i].name);
        if (a->keywords) evt_free(a->keywords[i].name);
    }
    evt_free(a->chan_refs);
    evt_free(a->levels);
    evt_free(a->tasks);
    evt_free(a->opcodes);
    evt_free(a->keywords);
}

static void destroy_event_meta_enum(struct evt_object *obj)
{
    struct evt_event_meta_enum_obj *e = (struct evt_event_meta_enum_obj *)obj;
    evt_release_obj(&e->pub->hdr);
}

static void destroy_event_meta(struct evt_object *obj)
{
    struct evt_event_meta_obj *m = (struct evt_event_meta_obj *)obj;
    evt_free(m->item.tmpl);
}

static void destroy_event(struct evt_object *obj)
{
    struct evt_event_obj *ev = (struct evt_event_obj *)obj;
    free_event_record_contents(&ev->rec);
}

static void destroy_bookmark(struct evt_object *obj)
{
    struct evt_bookmark_obj *bm = (struct evt_bookmark_obj *)obj;
    DWORD i;
    for (i = 0; i < bm->count; i++)
        evt_free(bm->entries[i].channel);
    evt_free(bm->entries);
    evt_free(bm->cached_xml);
}

static void destroy_render_ctx(struct evt_object *obj)
{
    struct evt_render_ctx_obj *ctx = (struct evt_render_ctx_obj *)obj;
    DWORD i;
    for (i = 0; i < ctx->path_count; i++)
        evt_free(ctx->paths[i]);
    evt_free(ctx->paths);
}

static void destroy_log(struct evt_object *obj)
{
    struct evt_log_obj *l = (struct evt_log_obj *)obj;
    evt_free(l->path);
}

static void destroy_query(struct evt_object *obj)
{
    struct evt_query_obj *q = (struct evt_query_obj *)obj;
    DWORD i;
    for (i = 0; i < q->count; i++)
        free_event_record_contents(&q->records[i]);
    evt_free(q->records);
    for (i = 0; i < q->query_name_count; i++)
        evt_free(q->query_names[i]);
    evt_free(q->query_names);
    evt_free(q->query_statuses);
}

/* =========================================================================
 * Registry Discovery & Channel/Publisher Helpers
 * ========================================================================= */

static BOOL reg_read_string(HKEY hkey, const WCHAR *name, WCHAR **out)
{
    DWORD type = 0, size = 0;
    WCHAR *buf;

    if (RegQueryValueExW(hkey, name, NULL, &type, NULL, &size) != ERROR_SUCCESS)
        return FALSE;
    if ((type != REG_SZ && type != REG_EXPAND_SZ) || size == 0 ||
        (SIZE_T)size > SIZE_MAX - sizeof(WCHAR))
        return FALSE;

    buf = evt_alloc((SIZE_T)size + sizeof(WCHAR));
    if (!buf)
        return FALSE;
    if (RegQueryValueExW(hkey, name, NULL, &type, (BYTE *)buf, &size) != ERROR_SUCCESS)
    {
        evt_free(buf);
        return FALSE;
    }
    buf[size / sizeof(WCHAR)] = L'\0';
    *out = buf;
    return TRUE;
}

static BOOL reg_read_dword(HKEY hkey, const WCHAR *name, DWORD *out)
{
    DWORD type = 0, size = sizeof(DWORD), val = 0;
    if (RegQueryValueExW(hkey, name, NULL, &type, (BYTE *)&val, &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == sizeof(DWORD))
    {
        *out = val;
        return TRUE;
    }
    return FALSE;
}

static BOOL reg_read_u64(HKEY hkey, const WCHAR *name, UINT64 *out)
{
    DWORD type = 0, size = sizeof(UINT64);
    UINT64 val = 0;

    if (RegQueryValueExW(hkey, name, NULL, &type, (BYTE *)&val, &size) == ERROR_SUCCESS)
    {
        if (type == REG_QWORD && size == sizeof(UINT64))
        {
            *out = val;
            return TRUE;
        }
        if (type == REG_DWORD && size == sizeof(DWORD))
        {
            *out = (DWORD)val;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL string_list_contains(WCHAR *const *list, DWORD count, const WCHAR *s)
{
    DWORD i;
    for (i = 0; i < count; i++)
    {
        if (!_wcsicmp(list[i], s))
            return TRUE;
    }
    return FALSE;
}

static BOOL string_list_add_unique(WCHAR ***list, DWORD *count, const WCHAR *s)
{
    WCHAR **new_list;
    WCHAR *copy;

    if (!s || !s[0] || string_list_contains(*list, *count, s))
        return TRUE;

    copy = evt_strdup(s);
    if (!copy)
        return FALSE;

    new_list = evt_realloc(*list, (*count + 1) * sizeof(*new_list));
    if (!new_list)
    {
        evt_free(copy);
        return FALSE;
    }
    *list = new_list;
    (*list)[(*count)++] = copy;
    return TRUE;
}

static HKEY open_channel_reg_key(const WCHAR *channel_path, REGSAM sam, BOOL *is_classic)
{
    HKEY root = NULL, sub = NULL;

    if (!channel_path || !channel_path[0])
        return NULL;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, crimson_channels_keyW, 0, KEY_READ, &root) == ERROR_SUCCESS)
    {
        if (RegOpenKeyExW(root, channel_path, 0, sam, &sub) == ERROR_SUCCESS)
        {
            RegCloseKey(root);
            if (is_classic) *is_classic = FALSE;
            return sub;
        }
        RegCloseKey(root);
    }

    if (_wcsicmp(channel_path, L"Parameters") != 0 &&
        RegOpenKeyExW(HKEY_LOCAL_MACHINE, classic_eventlog_keyW, 0, KEY_READ, &root) == ERROR_SUCCESS)
    {
        if (RegOpenKeyExW(root, channel_path, 0, sam, &sub) == ERROR_SUCCESS)
        {
            RegCloseKey(root);
            if (is_classic) *is_classic = TRUE;
            return sub;
        }
        RegCloseKey(root);
    }

    return NULL;
}

static BOOL channel_exists(const WCHAR *channel_path)
{
    HKEY hkey = open_channel_reg_key(channel_path, KEY_READ, NULL);
    if (!hkey)
        return FALSE;
    RegCloseKey(hkey);
    return TRUE;
}

static WCHAR *make_default_log_file_path(const WCHAR *channel_path)
{
    struct wstr_builder sb;
    const WCHAR *p;

    memset(&sb, 0, sizeof(sb));
    sb_append(&sb, L"%SystemRoot%\\System32\\Winevt\\Logs\\");
    for (p = channel_path; *p; p++)
    {
        if (*p == L'/')
            sb_append(&sb, L"%4");
        else
            sb_append_n(&sb, p, 1);
    }
    sb_append(&sb, L".evtx");
    if (sb.failed)
    {
        evt_free(sb.buf);
        return NULL;
    }
    return sb.buf;
}

/* =========================================================================
 * Event XML Formatting & Parsing
 * ========================================================================= */

static void format_iso8601_utc(UINT64 ft_u64, WCHAR out[40])
{
    FILETIME ft;
    SYSTEMTIME st;
    UINT64 ticks_in_sec = ft_u64 % 10000000ULL;

    ft.dwLowDateTime = (DWORD)(ft_u64 & 0xffffffffu);
    ft.dwHighDateTime = (DWORD)(ft_u64 >> 32);
    if (!FileTimeToSystemTime(&ft, &st))
        memset(&st, 0, sizeof(st));

    swprintf(out, 40, L"%04u-%02u-%02uT%02u:%02u:%02u.%07lluZ",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
             (unsigned long long)ticks_in_sec);
}

static UINT64 parse_iso8601_utc(const WCHAR *s)
{
    SYSTEMTIME st;
    FILETIME ft;
    unsigned y = 0, mo = 0, d = 0, h = 0, mi = 0, sec = 0;
    unsigned long long frac = 0;
    const WCHAR *dot;

    if (!s)
        return 0;
    memset(&st, 0, sizeof(st));
    if (swscanf(s, L"%u-%u-%uT%u:%u:%u", &y, &mo, &d, &h, &mi, &sec) < 6)
        return 0;

    st.wYear = (WORD)y;
    st.wMonth = (WORD)mo;
    st.wDay = (WORD)d;
    st.wHour = (WORD)h;
    st.wMinute = (WORD)mi;
    st.wSecond = (WORD)sec;

    dot = wcschr(s, L'.');
    if (dot)
    {
        int digits = 0;
        dot++;
        while (*dot >= L'0' && *dot <= L'9' && digits < 7)
        {
            frac = frac * 10 + (*dot - L'0');
            digits++;
            dot++;
        }
        while (digits < 7)
        {
            frac *= 10;
            digits++;
        }
    }

    if (!SystemTimeToFileTime(&st, &ft))
        return 0;
    return (((UINT64)ft.dwHighDateTime << 32) | ft.dwLowDateTime) + frac;
}

static WCHAR *format_event_xml(const struct evt_event_record *rec)
{
    struct wstr_builder sb;
    WCHAR num[64], iso[40], guid_buf[40];
    DWORD i;

    memset(&sb, 0, sizeof(sb));
    sb_append(&sb, L"<Event xmlns='http://schemas.microsoft.com/win/2004/08/events/event'><System><Provider Name='");
    sb_append_escaped(&sb, rec->provider_name ? rec->provider_name : L"");
    if (rec->has_provider_guid)
    {
        format_guid_w(&rec->provider_guid, guid_buf);
        sb_append(&sb, L"' Guid='");
        sb_append(&sb, guid_buf);
    }
    sb_append(&sb, L"'/>");

    swprintf(num, ARRAY_SIZE(num), L"<EventID>%lu</EventID>", (unsigned long)rec->event_id);
    sb_append(&sb, num);
    swprintf(num, ARRAY_SIZE(num), L"<Version>%lu</Version>", (unsigned long)rec->version);
    sb_append(&sb, num);
    swprintf(num, ARRAY_SIZE(num), L"<Level>%lu</Level>", (unsigned long)rec->level);
    sb_append(&sb, num);
    swprintf(num, ARRAY_SIZE(num), L"<Task>%lu</Task>", (unsigned long)rec->task);
    sb_append(&sb, num);
    swprintf(num, ARRAY_SIZE(num), L"<Opcode>%lu</Opcode>", (unsigned long)rec->opcode);
    sb_append(&sb, num);
    swprintf(num, ARRAY_SIZE(num), L"<Keywords>0x%llx</Keywords>", (unsigned long long)rec->keywords);
    sb_append(&sb, num);

    format_iso8601_utc(rec->time_created, iso);
    sb_append(&sb, L"<TimeCreated SystemTime='");
    sb_append(&sb, iso);
    sb_append(&sb, L"'/>");

    swprintf(num, ARRAY_SIZE(num), L"<EventRecordID>%llu</EventRecordID>", (unsigned long long)rec->record_id);
    sb_append(&sb, num);
    sb_append(&sb, L"<Correlation/>");
    swprintf(num, ARRAY_SIZE(num), L"<Execution ProcessID='%lu' ThreadID='%lu'/>",
             (unsigned long)rec->process_id, (unsigned long)rec->thread_id);
    sb_append(&sb, num);

    sb_append(&sb, L"<Channel>");
    sb_append_escaped(&sb, rec->channel ? rec->channel : L"");
    sb_append(&sb, L"</Channel><Computer>");
    sb_append_escaped(&sb, rec->computer ? rec->computer : L"");
    sb_append(&sb, L"</Computer><Security/></System><EventData>");

    for (i = 0; i < rec->data_count; i++)
    {
        if (rec->data[i].name && rec->data[i].name[0])
        {
            sb_append(&sb, L"<Data Name='");
            sb_append_escaped(&sb, rec->data[i].name);
            sb_append(&sb, L"'>");
        }
        else
        {
            sb_append(&sb, L"<Data>");
        }
        sb_append_escaped(&sb, rec->data[i].value ? rec->data[i].value : L"");
        sb_append(&sb, L"</Data>");
    }

    sb_append(&sb, L"</EventData></Event>");
    if (sb.failed)
    {
        evt_free(sb.buf);
        return NULL;
    }
    return sb.buf;
}

static WCHAR *extract_xml_attr(const WCHAR *tag_start, const WCHAR *tag_end, const WCHAR *attr_name)
{
    SIZE_T name_len = wcslen(attr_name);
    const WCHAR *p = tag_start;

    while (p < tag_end)
    {
        if ((SIZE_T)(tag_end - p) > name_len + 2 &&
            !_wcsnicmp(p, attr_name, name_len) &&
            p[name_len] == L'=' &&
            (p == tag_start || p[-1] == L' ' || p[-1] == L'\t' || p[-1] == L'\r' || p[-1] == L'\n'))
        {
            WCHAR quote = p[name_len + 1];
            if (quote == L'\'' || quote == L'"')
            {
                const WCHAR *val_start = p + name_len + 2;
                const WCHAR *val_end = wcschr(val_start, quote);
                if (val_end && val_end < tag_end)
                    return evt_strndup(val_start, (SIZE_T)(val_end - val_start));
            }
        }
        p++;
    }
    return NULL;
}

static WCHAR *extract_xml_elem_text(const WCHAR *start, const WCHAR *end, const WCHAR *tag)
{
    WCHAR open_pat[64], close_pat[64];
    const WCHAR *p, *gt, *close;

    swprintf(open_pat, ARRAY_SIZE(open_pat), L"<%s", tag);
    swprintf(close_pat, ARRAY_SIZE(close_pat), L"</%s>", tag);

    p = wcsstr(start, open_pat);
    if (!p || p >= end)
        return NULL;
    gt = wcschr(p, L'>');
    if (!gt || gt >= end || gt[-1] == L'/')
        return NULL;
    close = wcsstr(gt + 1, close_pat);
    if (!close || close > end)
        return NULL;
    return evt_strndup(gt + 1, (SIZE_T)(close - (gt + 1)));
}

static BOOL parse_single_event_xml(const WCHAR *start, const WCHAR *end,
                                   const WCHAR *source_path, struct evt_event_record *rec)
{
    const WCHAR *p, *tag_end;
    WCHAR *tmp;

    memset(rec, 0, sizeof(*rec));
    rec->source_path = evt_strdup(source_path);

    /* Provider */
    p = wcsstr(start, L"<Provider");
    if (p && p < end && (tag_end = wcschr(p, L'>')) != NULL && tag_end < end)
    {
        rec->provider_name = extract_xml_attr(p, tag_end, L"Name");
        tmp = extract_xml_attr(p, tag_end, L"Guid");
        if (tmp)
        {
            if (parse_guid_w(tmp, &rec->provider_guid))
                rec->has_provider_guid = TRUE;
            evt_free(tmp);
        }
    }

    tmp = extract_xml_elem_text(start, end, L"EventID");
    if (tmp) { rec->event_id = wcstoul(tmp, NULL, 0); evt_free(tmp); }
    tmp = extract_xml_elem_text(start, end, L"Version");
    if (tmp) { rec->version = wcstoul(tmp, NULL, 0); evt_free(tmp); }
    tmp = extract_xml_elem_text(start, end, L"Level");
    if (tmp) { rec->level = wcstoul(tmp, NULL, 0); evt_free(tmp); }
    tmp = extract_xml_elem_text(start, end, L"Task");
    if (tmp) { rec->task = wcstoul(tmp, NULL, 0); evt_free(tmp); }
    tmp = extract_xml_elem_text(start, end, L"Opcode");
    if (tmp) { rec->opcode = wcstoul(tmp, NULL, 0); evt_free(tmp); }
    tmp = extract_xml_elem_text(start, end, L"Keywords");
    if (tmp) { rec->keywords = _wcstoui64(tmp, NULL, 0); evt_free(tmp); }
    tmp = extract_xml_elem_text(start, end, L"EventRecordID");
    if (tmp) { rec->record_id = _wcstoui64(tmp, NULL, 0); evt_free(tmp); }

    p = wcsstr(start, L"<TimeCreated");
    if (p && p < end && (tag_end = wcschr(p, L'>')) != NULL && tag_end < end)
    {
        tmp = extract_xml_attr(p, tag_end, L"SystemTime");
        if (tmp)
        {
            rec->time_created = parse_iso8601_utc(tmp);
            evt_free(tmp);
        }
    }

    p = wcsstr(start, L"<Execution");
    if (p && p < end && (tag_end = wcschr(p, L'>')) != NULL && tag_end < end)
    {
        tmp = extract_xml_attr(p, tag_end, L"ProcessID");
        if (tmp) { rec->process_id = wcstoul(tmp, NULL, 0); evt_free(tmp); }
        tmp = extract_xml_attr(p, tag_end, L"ThreadID");
        if (tmp) { rec->thread_id = wcstoul(tmp, NULL, 0); evt_free(tmp); }
    }

    rec->channel = extract_xml_elem_text(start, end, L"Channel");
    rec->computer = extract_xml_elem_text(start, end, L"Computer");

    /* Parse <Data ...>...</Data> items inside EventData */
    p = wcsstr(start, L"<EventData");
    if (p && p < end)
    {
        const WCHAR *ed_end = wcsstr(p, L"</EventData>");
        if (!ed_end || ed_end > end) ed_end = end;
        while ((p = wcsstr(p, L"<Data")) != NULL && p < ed_end)
        {
            const WCHAR *gt;
            const WCHAR *close;
            struct evt_event_data_item *new_arr;
            WCHAR *dname, *dval;

            if (p[5] != L' ' && p[5] != L'>' && p[5] != L'/' &&
                p[5] != L'\t' && p[5] != L'\r' && p[5] != L'\n')
            {
                p += 5;
                continue;
            }
            gt = wcschr(p, L'>');
            if (!gt || gt >= ed_end)
                break;
            dname = extract_xml_attr(p, gt, L"Name");
            if (gt[-1] == L'/')
            {
                dval = evt_strdup(L"");
                p = gt + 1;
            }
            else
            {
                close = wcsstr(gt + 1, L"</Data>");
                if (!close || close > ed_end)
                {
                    evt_free(dname);
                    break;
                }
                dval = evt_strndup(gt + 1, (SIZE_T)(close - (gt + 1)));
                p = close + 7;
            }
            new_arr = evt_realloc(rec->data, (rec->data_count + 1) * sizeof(*new_arr));
            if (new_arr)
            {
                rec->data = new_arr;
                rec->data[rec->data_count].name = dname;
                rec->data[rec->data_count].value = dval;
                rec->data_count++;
            }
            else
            {
                evt_free(dname);
                evt_free(dval);
            }
        }
    }

    return TRUE;
}

static BOOL load_events_from_file(const WCHAR *path, struct evt_event_record **out_recs, DWORD *out_count)
{
    HANDLE hfile;
    LARGE_INTEGER fsize;
    BYTE *raw = NULL;
    DWORD bytes_read = 0;
    WCHAR *xml = NULL;
    const WCHAR *p, *ev_end;
    struct evt_event_record *recs = NULL;
    DWORD count = 0;

    *out_recs = NULL;
    *out_count = 0;

    hfile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return FALSE;

    if (!GetFileSizeEx(hfile, &fsize) || fsize.QuadPart <= 0)
    {
        CloseHandle(hfile);
        return TRUE;
    }
    if (fsize.QuadPart > 64 * 1024 * 1024)
    {
        CloseHandle(hfile);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    raw = evt_alloc((SIZE_T)fsize.QuadPart + 4);
    if (!raw)
    {
        CloseHandle(hfile);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }
    if (!ReadFile(hfile, raw, (DWORD)fsize.QuadPart, &bytes_read, NULL))
    {
        evt_free(raw);
        CloseHandle(hfile);
        return FALSE;
    }
    CloseHandle(hfile);

    /* Detect UTF-16LE (BOM or NUL second byte) vs UTF-8 */
    if (bytes_read >= 2 && raw[0] == 0xff && raw[1] == 0xfe)
    {
        SIZE_T wlen = (bytes_read - 2) / sizeof(WCHAR);
        xml = evt_alloc((wlen + 1) * sizeof(WCHAR));
        if (xml)
        {
            memcpy(xml, raw + 2, wlen * sizeof(WCHAR));
            xml[wlen] = L'\0';
        }
    }
    else if (bytes_read >= 2 && raw[1] == 0x00)
    {
        SIZE_T wlen = bytes_read / sizeof(WCHAR);
        xml = evt_alloc((wlen + 1) * sizeof(WCHAR));
        if (xml)
        {
            memcpy(xml, raw, wlen * sizeof(WCHAR));
            xml[wlen] = L'\0';
        }
    }
    else
    {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, (const char *)raw, bytes_read, NULL, 0);
        if (wlen > 0)
        {
            xml = evt_alloc((wlen + 1) * sizeof(WCHAR));
            if (xml)
            {
                MultiByteToWideChar(CP_UTF8, 0, (const char *)raw, bytes_read, xml, wlen);
                xml[wlen] = L'\0';
            }
        }
    }
    evt_free(raw);

    if (!xml)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    p = xml;
    while ((p = wcsstr(p, L"<Event")) != NULL)
    {
        if (p[6] != L' ' && p[6] != L'>')
        {
            p += 6;
            continue;
        }
        ev_end = wcsstr(p, L"</Event>");
        if (!ev_end)
            break;
        ev_end += 8;

        {
            struct evt_event_record *new_arr = evt_realloc(recs, (count + 1) * sizeof(*new_arr));
            if (!new_arr)
            {
                DWORD i;
                for (i = 0; i < count; i++)
                    free_event_record_contents(&recs[i]);
                evt_free(recs);
                evt_free(xml);
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
            recs = new_arr;
            parse_single_event_xml(p, ev_end, path, &recs[count]);
            if (recs[count].record_id == 0)
                recs[count].record_id = count + 1;
            count++;
        }
        p = ev_end;
    }

    evt_free(xml);
    *out_recs = recs;
    *out_count = count;
    return TRUE;
}

static BOOL write_events_to_file(const WCHAR *target_path, BOOL overwrite,
                                 const struct evt_event_record *recs, DWORD count)
{
    HANDLE hfile;
    struct wstr_builder sb;
    DWORD i, written = 0;
    WORD bom = 0xfeff;
    BOOL ok;

    hfile = CreateFileW(target_path, GENERIC_WRITE, 0, NULL,
                        overwrite ? CREATE_ALWAYS : CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return FALSE;

    memset(&sb, 0, sizeof(sb));
    sb_append(&sb, L"<Events>");
    for (i = 0; i < count; i++)
    {
        WCHAR *ev_xml = format_event_xml(&recs[i]);
        if (!ev_xml)
        {
            sb.failed = TRUE;
            break;
        }
        sb_append(&sb, ev_xml);
        evt_free(ev_xml);
    }
    sb_append(&sb, L"</Events>");

    if (sb.failed || (sb.len > (SIZE_T)MAXDWORD / sizeof(WCHAR)))
    {
        CloseHandle(hfile);
        evt_free(sb.buf);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    ok = WriteFile(hfile, &bom, sizeof(bom), &written, NULL);
    if (ok && sb.buf && sb.len > 0)
        ok = WriteFile(hfile, sb.buf, (DWORD)(sb.len * sizeof(WCHAR)), &written, NULL);

    CloseHandle(hfile);
    evt_free(sb.buf);
    return ok;
}

/* =========================================================================
 * DllMain
 * ========================================================================= */

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        evt_tls_index = TlsAlloc();
    }
    else if (reason == DLL_THREAD_DETACH)
    {
        evt_clear_ext_status();
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        evt_clear_ext_status();
        if (evt_tls_index != TLS_OUT_OF_INDEXES)
        {
            TlsFree(evt_tls_index);
            evt_tls_index = TLS_OUT_OF_INDEXES;
        }
    }
    return TRUE;
}

/* =========================================================================
 * A. Sessions, Lifecycle & Diagnostics
 * ========================================================================= */

EVT_HANDLE WINAPI EvtOpenSession(EVT_LOGIN_CLASS login_class, void *login, DWORD timeout, DWORD flags)
{
    const EVT_RPC_LOGIN *rpc = (const EVT_RPC_LOGIN *)login;
    WCHAR comp_name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD comp_len = ARRAY_SIZE(comp_name);
    struct evt_session_obj *obj;
    EVT_HANDLE h;

    TRACE("(%u, %p, %lu, %#lx)\n", login_class, login, timeout, flags);
    evt_clear_ext_status();

    if (login_class != EvtRpcLogin || !rpc || flags != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    if (timeout != 0)
    {
        SetLastError(ERROR_NOT_SUPPORTED);
        return NULL;
    }

    if (rpc->Server && rpc->Server[0])
    {
        BOOL is_local = FALSE;
        if (!wcscmp(rpc->Server, L".") ||
            !_wcsicmp(rpc->Server, L"localhost") ||
            !wcscmp(rpc->Server, L"127.0.0.1"))
        {
            is_local = TRUE;
        }
        else if (GetComputerNameW(comp_name, &comp_len) && !_wcsicmp(rpc->Server, comp_name))
        {
            is_local = TRUE;
        }

        if (!is_local)
        {
            SetLastError(RPC_S_SERVER_UNAVAILABLE);
            return NULL;
        }
    }

    obj = evt_alloc(sizeof(*obj));
    if (!obj)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    obj->hdr.type = EVT_HANDLE_SESSION;
    obj->hdr.destroy = destroy_session;
    obj->server = evt_strdup(rpc->Server);

    h = evt_alloc_handle(&obj->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

BOOL WINAPI EvtClose(EVT_HANDLE handle)
{
    UINT64 raw = (ULONG_PTR)handle;
    SIZE_T slot;
    BYTE gen;
    struct evt_object *obj = NULL;

    TRACE("(%p)\n", handle);
    evt_clear_ext_status();

    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    slot = (SIZE_T)(raw & 0xffffffu);
    gen = (BYTE)((raw >> 24) & 0xffu);
    if (slot == 0 || (raw >> 32) != 0 || gen == 0)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    slot -= 1;

    EnterCriticalSection(&evt_cs);
    if (slot >= handle_table_cap || !handle_table[slot].obj || handle_table[slot].gen != gen)
    {
        LeaveCriticalSection(&evt_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (handle_table[slot].obj->read_only)
    {
        LeaveCriticalSection(&evt_cs);
        SetLastError(ERROR_INVALID_OPERATION);
        return FALSE;
    }
    obj = handle_table[slot].obj;
    handle_table[slot].obj = NULL;
    handle_table[slot].gen++;
    if (handle_table[slot].gen == 0)
        handle_table[slot].gen = 1;
    LeaveCriticalSection(&evt_cs);

    evt_release_obj(obj);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtCancel(EVT_HANDLE handle)
{
    struct evt_object *obj;

    TRACE("(%p)\n", handle);
    evt_clear_ext_status();

    if (!handle)
    {
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    }

    obj = evt_lookup_mask(handle, 0);
    if (!obj)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    InterlockedExchange(&obj->cancelled, 1);
    evt_release_obj(obj);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtGetExtendedStatus(DWORD buffer_size, LPWSTR buffer, PDWORD buffer_used)
{
    const WCHAR *msg = NULL;
    DWORD needed;

    TRACE("(%lu, %p, %p)\n", buffer_size, buffer, buffer_used);

    if (!buffer || !buffer_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (buffer_size > 0)
        buffer[0] = L'\0';
    *buffer_used = 0;

    if (evt_tls_index != TLS_OUT_OF_INDEXES)
        msg = TlsGetValue(evt_tls_index);

    if (!msg || !msg[0])
    {
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    }

    needed = (DWORD)(wcslen(msg) + 1);
    *buffer_used = needed;
    if (buffer_size < needed)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memcpy(buffer, msg, needed * sizeof(WCHAR));
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

/* =========================================================================
 * B. Channel Enumeration & Configuration
 * ========================================================================= */

static void collect_reg_subkeys(const WCHAR *reg_path, BOOL skip_parameters,
                                WCHAR ***items, DWORD *count)
{
    HKEY root;
    DWORD idx = 0;
    WCHAR name[256];
    DWORD name_len;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, reg_path, 0, KEY_READ, &root) != ERROR_SUCCESS)
        return;

    for (;;)
    {
        name_len = ARRAY_SIZE(name);
        if (RegEnumKeyExW(root, idx++, name, &name_len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        if (skip_parameters && !_wcsicmp(name, L"Parameters"))
            continue;
        string_list_add_unique(items, count, name);
    }

    RegCloseKey(root);
}

EVT_HANDLE WINAPI EvtOpenChannelEnum(EVT_HANDLE session, DWORD flags)
{
    struct evt_string_enum_obj *obj;
    EVT_HANDLE h;

    TRACE("(%p, %#lx)\n", session, flags);
    evt_clear_ext_status();

    if (flags != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!evt_validate_session(session))
        return NULL;

    obj = evt_alloc(sizeof(*obj));
    if (!obj)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    obj->hdr.type = EVT_HANDLE_CHANNEL_ENUM;
    obj->hdr.destroy = destroy_string_enum;

    collect_reg_subkeys(classic_eventlog_keyW, TRUE, &obj->items, &obj->count);
    collect_reg_subkeys(crimson_channels_keyW, FALSE, &obj->items, &obj->count);

    h = evt_alloc_handle(&obj->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

static BOOL next_string_enum_item(EVT_HANDLE handle, enum evt_handle_type expected_type,
                                  DWORD buffer_len, WCHAR *buffer, DWORD *used)
{
    struct evt_string_enum_obj *e;
    DWORD needed;

    evt_clear_ext_status();

    if (!used || (buffer_len != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    e = (struct evt_string_enum_obj *)evt_lookup(handle, expected_type);
    if (!e)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    EnterCriticalSection(&e->hdr.lock);
    if (e->cursor >= e->count)
    {
        LeaveCriticalSection(&e->hdr.lock);
        evt_release_obj(&e->hdr);
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }

    needed = (DWORD)(wcslen(e->items[e->cursor]) + 1);
    *used = needed;
    if (buffer_len < needed)
    {
        LeaveCriticalSection(&e->hdr.lock);
        evt_release_obj(&e->hdr);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memcpy(buffer, e->items[e->cursor], needed * sizeof(WCHAR));
    e->cursor++;
    LeaveCriticalSection(&e->hdr.lock);
    evt_release_obj(&e->hdr);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtNextChannelPath(EVT_HANDLE channel_enum, DWORD buffer_len, WCHAR *buffer, DWORD *used)
{
    TRACE("(%p, %lu, %p, %p)\n", channel_enum, buffer_len, buffer, used);
    return next_string_enum_item(channel_enum, EVT_HANDLE_CHANNEL_ENUM, buffer_len, buffer, used);
}

EVT_HANDLE WINAPI EvtOpenChannelConfig(EVT_HANDLE session, LPCWSTR channel_path, DWORD flags)
{
    HKEY hkey;
    BOOL is_classic = FALSE;
    struct evt_channel_config_obj *c;
    DWORD dw = 0, idx = 0;
    UINT64 u64 = 0;
    WCHAR *str = NULL;
    EVT_HANDLE h;

    TRACE("(%p, %s, %#lx)\n", session, debugstr_w(channel_path), flags);
    evt_clear_ext_status();

    if (flags != 0 || !channel_path || !channel_path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!evt_validate_session(session))
        return NULL;

    hkey = open_channel_reg_key(channel_path, KEY_READ, &is_classic);
    if (!hkey)
    {
        SetLastError(ERROR_EVT_CHANNEL_NOT_FOUND);
        return NULL;
    }

    c = evt_alloc(sizeof(*c));
    if (!c)
    {
        RegCloseKey(hkey);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    c->hdr.type = EVT_HANDLE_CHANNEL_CONFIG;
    c->hdr.destroy = destroy_channel_config;
    c->channel_path = evt_strdup(channel_path);
    c->is_classic = is_classic;

    /* Defaults */
    c->enabled = TRUE;
    if (!_wcsicmp(channel_path, L"System"))
        c->isolation = EvtChannelIsolationTypeSystem;
    else if (!_wcsicmp(channel_path, L"Security"))
        c->isolation = EvtChannelIsolationTypeCustom;
    else
        c->isolation = EvtChannelIsolationTypeApplication;
    c->type = EvtChannelTypeAdmin;
    c->access = evt_strdup(default_channel_sddlW);
    c->retention = FALSE;
    c->auto_backup = FALSE;
    c->max_size = 20u * 1024u * 1024u;
    c->log_file_path = make_default_log_file_path(channel_path);

    /* Load overrides from registry */
    if (reg_read_dword(hkey, L"Enabled", &dw)) c->enabled = (dw != 0);
    if (reg_read_dword(hkey, L"Isolation", &dw)) c->isolation = dw;
    if (reg_read_dword(hkey, L"Type", &dw)) c->type = dw;
    if (reg_read_string(hkey, L"OwningPublisher", &str)) c->owning_publisher = str;
    if (reg_read_string(hkey, L"ChannelAccess", &str)) { evt_free(c->access); c->access = str; }
    if (reg_read_dword(hkey, L"Retention", &dw)) c->retention = (dw != 0);
    if (reg_read_dword(hkey, L"AutoBackupLogFiles", &dw)) c->auto_backup = (dw != 0);
    if (reg_read_u64(hkey, L"MaxSize", &u64)) c->max_size = u64;
    if (reg_read_string(hkey, L"File", &str)) { evt_free(c->log_file_path); c->log_file_path = str; }
    if (reg_read_dword(hkey, L"Level", &dw)) { c->has_level = TRUE; c->level = dw; }
    if (reg_read_u64(hkey, L"Keywords", &u64)) { c->has_keywords = TRUE; c->keywords = u64; }
    if (reg_read_string(hkey, L"ControlGuid", &str))
    {
        if (parse_guid_w(str, &c->ctrl_guid))
            c->has_ctrl_guid = TRUE;
        evt_free(str);
    }
    if (reg_read_dword(hkey, L"BufferSize", &dw)) { c->has_buf_size = TRUE; c->buf_size = dw; }
    if (reg_read_dword(hkey, L"MinBuffers", &dw)) { c->has_min_bufs = TRUE; c->min_bufs = dw; }
    if (reg_read_dword(hkey, L"MaxBuffers", &dw)) { c->has_max_bufs = TRUE; c->max_bufs = dw; }
    if (reg_read_dword(hkey, L"Latency", &dw)) { c->has_latency = TRUE; c->latency = dw; }
    if (reg_read_dword(hkey, L"ClockType", &dw)) { c->has_clock = TRUE; c->clock_type = dw; }
    if (reg_read_dword(hkey, L"SidType", &dw)) { c->has_sid_type = TRUE; c->sid_type = dw; }
    if (reg_read_dword(hkey, L"FileMax", &dw)) { c->has_file_max = TRUE; c->file_max = dw; }

    /* Classic publisher subkeys */
    if (is_classic)
    {
        WCHAR subname[256];
        DWORD sublen;
        for (;;)
        {
            sublen = ARRAY_SIZE(subname);
            if (RegEnumKeyExW(hkey, idx++, subname, &sublen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            string_list_add_unique(&c->publishers, &c->publisher_count, subname);
        }
    }

    RegCloseKey(hkey);

    h = evt_alloc_handle(&c->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

BOOL WINAPI EvtGetChannelConfigProperty(EVT_HANDLE channel_config,
                                        EVT_CHANNEL_CONFIG_PROPERTY_ID property_id,
                                        DWORD flags,
                                        DWORD buffer_size,
                                        PEVT_VARIANT buffer,
                                        DWORD *buffer_used)
{
    struct evt_channel_config_obj *c;
    BOOL ok;

    TRACE("(%p, %d, %#lx, %lu, %p, %p)\n", channel_config, property_id, flags,
          buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (flags != 0 || !buffer_used || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    c = (struct evt_channel_config_obj *)evt_lookup(channel_config, EVT_HANDLE_CHANNEL_CONFIG);
    if (!c)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if ((DWORD)property_id >= EvtChannelConfigPropertyIdEND)
    {
        evt_release_obj(&c->hdr);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&c->hdr.lock);
    switch (property_id)
    {
    case EvtChannelConfigEnabled:
        ok = write_var_bool(c->enabled, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelConfigIsolation:
        ok = write_var_u32(c->isolation, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelConfigType:
        ok = write_var_u32(c->type, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelConfigOwningPublisher:
        ok = write_var_string(c->owning_publisher, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelConfigClassicEventlog:
        ok = write_var_bool(c->is_classic, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelConfigAccess:
        ok = write_var_string(c->access, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelLoggingConfigRetention:
        ok = write_var_bool(c->retention, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelLoggingConfigAutoBackup:
        ok = write_var_bool(c->auto_backup, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelLoggingConfigMaxSize:
        ok = write_var_u64(c->max_size, EvtVarTypeUInt64, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelLoggingConfigLogFilePath:
        ok = write_var_string(c->log_file_path, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigLevel:
        ok = c->has_level ? write_var_u32(c->level, buffer_size, buffer, buffer_used)
                          : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigKeywords:
        ok = c->has_keywords ? write_var_u64(c->keywords, EvtVarTypeUInt64, buffer_size, buffer, buffer_used)
                             : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigControlGuid:
        ok = c->has_ctrl_guid ? write_var_guid(&c->ctrl_guid, buffer_size, buffer, buffer_used)
                              : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigBufferSize:
        ok = c->has_buf_size ? write_var_u32(c->buf_size, buffer_size, buffer, buffer_used)
                             : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigMinBuffers:
        ok = c->has_min_bufs ? write_var_u32(c->min_bufs, buffer_size, buffer, buffer_used)
                             : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigMaxBuffers:
        ok = c->has_max_bufs ? write_var_u32(c->max_bufs, buffer_size, buffer, buffer_used)
                             : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigLatency:
        ok = c->has_latency ? write_var_u32(c->latency, buffer_size, buffer, buffer_used)
                            : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigClockType:
        ok = c->has_clock ? write_var_u32(c->clock_type, buffer_size, buffer, buffer_used)
                          : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigSidType:
        ok = c->has_sid_type ? write_var_u32(c->sid_type, buffer_size, buffer, buffer_used)
                             : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublisherList:
        ok = write_var_string_array(c->publishers, c->publisher_count, buffer_size, buffer, buffer_used);
        break;
    case EvtChannelPublishingConfigFileMax:
        ok = c->has_file_max ? write_var_u32(c->file_max, buffer_size, buffer, buffer_used)
                             : write_var_null(buffer_size, buffer, buffer_used);
        break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        ok = FALSE;
        break;
    }

    LeaveCriticalSection(&c->hdr.lock);
    evt_release_obj(&c->hdr);
    return ok;
}

BOOL WINAPI EvtSetChannelConfigProperty(EVT_HANDLE channel_config,
                                        EVT_CHANNEL_CONFIG_PROPERTY_ID property_id,
                                        DWORD flags,
                                        PEVT_VARIANT prop)
{
    struct evt_channel_config_obj *c;

    TRACE("(%p, %d, %#lx, %p)\n", channel_config, property_id, flags, prop);
    evt_clear_ext_status();

    if (flags != 0 || !prop)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    c = (struct evt_channel_config_obj *)evt_lookup(channel_config, EVT_HANDLE_CHANNEL_CONFIG);
    if (!c)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (property_id == EvtChannelPublisherList)
    {
        evt_release_obj(&c->hdr);
        SetLastError(ERROR_INVALID_OPERATION);
        return FALSE;
    }

    if ((DWORD)property_id >= EvtChannelConfigPropertyIdEND)
    {
        evt_release_obj(&c->hdr);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    /* Validate variant type & pointers */
    switch (prop->Type)
    {
    case EvtVarTypeNull:
    case EvtVarTypeBoolean:
    case EvtVarTypeUInt32:
    case EvtVarTypeUInt64:
        break;
    case EvtVarTypeString:
        if (!prop->StringVal)
        {
            evt_release_obj(&c->hdr);
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        break;
    case EvtVarTypeGuid:
        if (!prop->GuidVal)
        {
            evt_release_obj(&c->hdr);
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        break;
    default:
        evt_release_obj(&c->hdr);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&c->hdr.lock);
    switch (property_id)
    {
    case EvtChannelConfigEnabled:
        if (prop->Type != EvtVarTypeBoolean) goto bad_param;
        c->enabled = prop->BooleanVal ? TRUE : FALSE;
        break;
    case EvtChannelConfigIsolation:
        if (prop->Type != EvtVarTypeUInt32) goto bad_param;
        c->isolation = prop->UInt32Val;
        break;
    case EvtChannelConfigType:
        if (prop->Type != EvtVarTypeUInt32) goto bad_param;
        c->type = prop->UInt32Val;
        break;
    case EvtChannelConfigOwningPublisher:
        if (prop->Type != EvtVarTypeString && prop->Type != EvtVarTypeNull) goto bad_param;
        evt_free(c->owning_publisher);
        c->owning_publisher = (prop->Type == EvtVarTypeString) ? evt_strdup(prop->StringVal) : NULL;
        break;
    case EvtChannelConfigClassicEventlog:
        if (prop->Type != EvtVarTypeBoolean) goto bad_param;
        c->is_classic = prop->BooleanVal ? TRUE : FALSE;
        break;
    case EvtChannelConfigAccess:
        if (prop->Type != EvtVarTypeString && prop->Type != EvtVarTypeNull) goto bad_param;
        evt_free(c->access);
        c->access = (prop->Type == EvtVarTypeString) ? evt_strdup(prop->StringVal) : NULL;
        break;
    case EvtChannelLoggingConfigRetention:
        if (prop->Type != EvtVarTypeBoolean) goto bad_param;
        c->retention = prop->BooleanVal ? TRUE : FALSE;
        break;
    case EvtChannelLoggingConfigAutoBackup:
        if (prop->Type != EvtVarTypeBoolean) goto bad_param;
        c->auto_backup = prop->BooleanVal ? TRUE : FALSE;
        break;
    case EvtChannelLoggingConfigMaxSize:
        if (prop->Type == EvtVarTypeUInt64) c->max_size = prop->UInt64Val;
        else if (prop->Type == EvtVarTypeUInt32) c->max_size = prop->UInt32Val;
        else goto bad_param;
        break;
    case EvtChannelLoggingConfigLogFilePath:
        if (prop->Type != EvtVarTypeString && prop->Type != EvtVarTypeNull) goto bad_param;
        evt_free(c->log_file_path);
        c->log_file_path = (prop->Type == EvtVarTypeString) ? evt_strdup(prop->StringVal) : NULL;
        break;
    case EvtChannelPublishingConfigLevel:
        if (prop->Type == EvtVarTypeNull) { c->has_level = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_level = TRUE; c->level = prop->UInt32Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigKeywords:
        if (prop->Type == EvtVarTypeNull) { c->has_keywords = FALSE; }
        else if (prop->Type == EvtVarTypeUInt64) { c->has_keywords = TRUE; c->keywords = prop->UInt64Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigControlGuid:
        if (prop->Type == EvtVarTypeNull) { c->has_ctrl_guid = FALSE; }
        else if (prop->Type == EvtVarTypeGuid) { c->has_ctrl_guid = TRUE; c->ctrl_guid = *prop->GuidVal; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigBufferSize:
        if (prop->Type == EvtVarTypeNull) { c->has_buf_size = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_buf_size = TRUE; c->buf_size = prop->UInt32Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigMinBuffers:
        if (prop->Type == EvtVarTypeNull) { c->has_min_bufs = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_min_bufs = TRUE; c->min_bufs = prop->UInt32Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigMaxBuffers:
        if (prop->Type == EvtVarTypeNull) { c->has_max_bufs = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_max_bufs = TRUE; c->max_bufs = prop->UInt32Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigLatency:
        if (prop->Type == EvtVarTypeNull) { c->has_latency = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_latency = TRUE; c->latency = prop->UInt32Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigClockType:
        if (prop->Type == EvtVarTypeNull) { c->has_clock = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_clock = TRUE; c->clock_type = prop->UInt32Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigSidType:
        if (prop->Type == EvtVarTypeNull) { c->has_sid_type = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_sid_type = TRUE; c->sid_type = prop->UInt32Val; }
        else goto bad_param;
        break;
    case EvtChannelPublishingConfigFileMax:
        if (prop->Type == EvtVarTypeNull) { c->has_file_max = FALSE; }
        else if (prop->Type == EvtVarTypeUInt32) { c->has_file_max = TRUE; c->file_max = prop->UInt32Val; }
        else goto bad_param;
        break;
    default:
        goto bad_param;
    }

    c->dirty[property_id] = TRUE;
    LeaveCriticalSection(&c->hdr.lock);
    evt_release_obj(&c->hdr);
    SetLastError(ERROR_SUCCESS);
    return TRUE;

bad_param:
    LeaveCriticalSection(&c->hdr.lock);
    evt_release_obj(&c->hdr);
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

static void reg_write_dword(HKEY hkey, const WCHAR *name, DWORD val)
{
    RegSetValueExW(hkey, name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
}

static void reg_write_string_or_delete(HKEY hkey, const WCHAR *name, const WCHAR *val)
{
    if (val)
        RegSetValueExW(hkey, name, 0, REG_SZ, (const BYTE *)val, (DWORD)((wcslen(val) + 1) * sizeof(WCHAR)));
    else
        RegDeleteValueW(hkey, name);
}

BOOL WINAPI EvtSaveChannelConfig(EVT_HANDLE channel_config, DWORD flags)
{
    struct evt_channel_config_obj *c;
    HKEY hkey;

    TRACE("(%p, %#lx)\n", channel_config, flags);
    evt_clear_ext_status();

    if (flags != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    c = (struct evt_channel_config_obj *)evt_lookup(channel_config, EVT_HANDLE_CHANNEL_CONFIG);
    if (!c)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    EnterCriticalSection(&c->hdr.lock);
    hkey = open_channel_reg_key(c->channel_path, KEY_SET_VALUE, NULL);
    if (!hkey)
    {
        LeaveCriticalSection(&c->hdr.lock);
        evt_release_obj(&c->hdr);
        SetLastError(ERROR_EVT_CHANNEL_NOT_FOUND);
        return FALSE;
    }

    if (c->dirty[EvtChannelConfigEnabled])
        reg_write_dword(hkey, L"Enabled", c->enabled ? 1 : 0);
    if (c->dirty[EvtChannelConfigIsolation])
        reg_write_dword(hkey, L"Isolation", c->isolation);
    if (c->dirty[EvtChannelConfigType])
        reg_write_dword(hkey, L"Type", c->type);
    if (c->dirty[EvtChannelConfigOwningPublisher])
        reg_write_string_or_delete(hkey, L"OwningPublisher", c->owning_publisher);
    if (c->dirty[EvtChannelConfigAccess])
        reg_write_string_or_delete(hkey, L"ChannelAccess", c->access);
    if (c->dirty[EvtChannelLoggingConfigRetention])
        reg_write_dword(hkey, L"Retention", c->retention ? 1 : 0);
    if (c->dirty[EvtChannelLoggingConfigAutoBackup])
        reg_write_dword(hkey, L"AutoBackupLogFiles", c->auto_backup ? 1 : 0);
    if (c->dirty[EvtChannelLoggingConfigMaxSize])
        RegSetValueExW(hkey, L"MaxSize", 0, REG_QWORD, (const BYTE *)&c->max_size, sizeof(c->max_size));
    if (c->dirty[EvtChannelLoggingConfigLogFilePath])
        reg_write_string_or_delete(hkey, L"File", c->log_file_path);
    if (c->dirty[EvtChannelPublishingConfigLevel])
    {
        if (c->has_level) reg_write_dword(hkey, L"Level", c->level);
        else RegDeleteValueW(hkey, L"Level");
    }
    if (c->dirty[EvtChannelPublishingConfigKeywords])
    {
        if (c->has_keywords)
            RegSetValueExW(hkey, L"Keywords", 0, REG_QWORD, (const BYTE *)&c->keywords, sizeof(c->keywords));
        else
            RegDeleteValueW(hkey, L"Keywords");
    }
    if (c->dirty[EvtChannelPublishingConfigControlGuid])
    {
        if (c->has_ctrl_guid)
        {
            WCHAR gbuf[40];
            format_guid_w(&c->ctrl_guid, gbuf);
            reg_write_string_or_delete(hkey, L"ControlGuid", gbuf);
        }
        else
            RegDeleteValueW(hkey, L"ControlGuid");
    }
    if (c->dirty[EvtChannelPublishingConfigBufferSize])
    {
        if (c->has_buf_size) reg_write_dword(hkey, L"BufferSize", c->buf_size);
        else RegDeleteValueW(hkey, L"BufferSize");
    }
    if (c->dirty[EvtChannelPublishingConfigMinBuffers])
    {
        if (c->has_min_bufs) reg_write_dword(hkey, L"MinBuffers", c->min_bufs);
        else RegDeleteValueW(hkey, L"MinBuffers");
    }
    if (c->dirty[EvtChannelPublishingConfigMaxBuffers])
    {
        if (c->has_max_bufs) reg_write_dword(hkey, L"MaxBuffers", c->max_bufs);
        else RegDeleteValueW(hkey, L"MaxBuffers");
    }
    if (c->dirty[EvtChannelPublishingConfigLatency])
    {
        if (c->has_latency) reg_write_dword(hkey, L"Latency", c->latency);
        else RegDeleteValueW(hkey, L"Latency");
    }
    if (c->dirty[EvtChannelPublishingConfigClockType])
    {
        if (c->has_clock) reg_write_dword(hkey, L"ClockType", c->clock_type);
        else RegDeleteValueW(hkey, L"ClockType");
    }
    if (c->dirty[EvtChannelPublishingConfigSidType])
    {
        if (c->has_sid_type) reg_write_dword(hkey, L"SidType", c->sid_type);
        else RegDeleteValueW(hkey, L"SidType");
    }
    if (c->dirty[EvtChannelPublishingConfigFileMax])
    {
        if (c->has_file_max) reg_write_dword(hkey, L"FileMax", c->file_max);
        else RegDeleteValueW(hkey, L"FileMax");
    }

    memset(c->dirty, 0, sizeof(c->dirty));
    RegCloseKey(hkey);
    LeaveCriticalSection(&c->hdr.lock);
    evt_release_obj(&c->hdr);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

/* =========================================================================
 * C. Publisher Enumeration, Metadata & Object Arrays
 * ========================================================================= */

EVT_HANDLE WINAPI EvtOpenPublisherEnum(EVT_HANDLE session, DWORD flags)
{
    struct evt_string_enum_obj *obj;
    HKEY root, sub, chan_key;
    DWORD idx, sidx;
    WCHAR name[256], sname[256];
    DWORD nlen, slen;
    EVT_HANDLE h;

    TRACE("(%p, %#lx)\n", session, flags);
    evt_clear_ext_status();

    if (flags != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!evt_validate_session(session))
        return NULL;

    obj = evt_alloc(sizeof(*obj));
    if (!obj)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    obj->hdr.type = EVT_HANDLE_PUBLISHER_ENUM;
    obj->hdr.destroy = destroy_string_enum;

    /* 1. Crimson WINEVT\Publishers\{GUID} (default value = publisher name) */
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, crimson_publishers_keyW, 0, KEY_READ, &root) == ERROR_SUCCESS)
    {
        idx = 0;
        for (;;)
        {
            nlen = ARRAY_SIZE(name);
            if (RegEnumKeyExW(root, idx++, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (RegOpenKeyExW(root, name, 0, KEY_READ, &sub) == ERROR_SUCCESS)
            {
                WCHAR *pub_name = NULL;
                if (reg_read_string(sub, NULL, &pub_name) && pub_name[0])
                    string_list_add_unique(&obj->items, &obj->count, pub_name);
                evt_free(pub_name);
                RegCloseKey(sub);
            }
        }
        RegCloseKey(root);
    }

    /* 2. Classic Services\EventLog\<Channel>\<Source> */
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, classic_eventlog_keyW, 0, KEY_READ, &root) == ERROR_SUCCESS)
    {
        idx = 0;
        for (;;)
        {
            nlen = ARRAY_SIZE(name);
            if (RegEnumKeyExW(root, idx++, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (!_wcsicmp(name, L"Parameters"))
                continue;
            if (RegOpenKeyExW(root, name, 0, KEY_READ, &chan_key) == ERROR_SUCCESS)
            {
                sidx = 0;
                for (;;)
                {
                    slen = ARRAY_SIZE(sname);
                    if (RegEnumKeyExW(chan_key, sidx++, sname, &slen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                        break;
                    string_list_add_unique(&obj->items, &obj->count, sname);
                }
                RegCloseKey(chan_key);
            }
        }
        RegCloseKey(root);
    }

    h = evt_alloc_handle(&obj->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

BOOL WINAPI EvtNextPublisherId(EVT_HANDLE publisher_enum, DWORD buffer_len, WCHAR *buffer, DWORD *used)
{
    TRACE("(%p, %lu, %p, %p)\n", publisher_enum, buffer_len, buffer, used);
    return next_string_enum_item(publisher_enum, EVT_HANDLE_PUBLISHER_ENUM, buffer_len, buffer, used);
}

static void init_default_publisher_levels(struct evt_publisher_meta_obj *p)
{
    static const struct { const WCHAR *name; UINT32 val; } std_levels[] =
    {
        { L"win:Critical",      1 },
        { L"win:Error",         2 },
        { L"win:Warning",       3 },
        { L"win:Informational", 4 },
        { L"win:Verbose",       5 }
    };
    DWORD i;

    p->levels = evt_alloc(ARRAY_SIZE(std_levels) * sizeof(*p->levels));
    if (!p->levels)
        return;
    p->level_count = ARRAY_SIZE(std_levels);
    for (i = 0; i < p->level_count; i++)
    {
        p->levels[i].name = evt_strdup(std_levels[i].name);
        p->levels[i].value = std_levels[i].val;
        p->levels[i].msg_id = 0xffffffffu;
    }
}

static void add_publisher_channel_ref(struct evt_publisher_meta_obj *p, const WCHAR *path,
                                      UINT32 id, UINT32 flags)
{
    struct evt_chan_ref_item *new_arr;
    new_arr = evt_realloc(p->chan_refs, (p->chan_ref_count + 1) * sizeof(*new_arr));
    if (!new_arr)
        return;
    p->chan_refs = new_arr;
    p->chan_refs[p->chan_ref_count].path = evt_strdup(path);
    p->chan_refs[p->chan_ref_count].index = p->chan_ref_count;
    p->chan_refs[p->chan_ref_count].id = id;
    p->chan_refs[p->chan_ref_count].flags = flags;
    p->chan_refs[p->chan_ref_count].msg_id = 0xffffffffu;
    p->chan_ref_count++;
}

EVT_HANDLE WINAPI EvtOpenPublisherMetadata(EVT_HANDLE session, LPCWSTR publisher_id,
                                           LPCWSTR log_file_path, LCID locale, DWORD flags)
{
    struct evt_publisher_meta_obj *p = NULL;
    HKEY root, sub, chan_key, src_key;
    DWORD idx, nlen;
    WCHAR name[256];
    BOOL found = FALSE;
    EVT_HANDLE h;

    TRACE("(%p, %s, %s, %#lx, %#lx)\n", session, debugstr_w(publisher_id),
          debugstr_w(log_file_path), locale, flags);
    evt_clear_ext_status();

    if (flags != 0 || !publisher_id || !publisher_id[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!evt_validate_session(session))
        return NULL;

    if (log_file_path != NULL)
    {
        WCHAR *full = evt_full_path(log_file_path);
        if (!full)
            return NULL;
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
        {
            evt_free(full);
            SetLastError(ERROR_FILE_NOT_FOUND);
            return NULL;
        }
        evt_free(full);
    }

    if (locale == 0)
    {
        locale = GetThreadUILanguage();
        if (!locale)
            locale = GetThreadLocale();
    }

    p = evt_alloc(sizeof(*p));
    if (!p)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    p->hdr.type = EVT_HANDLE_PUBLISHER_METADATA;
    p->hdr.destroy = destroy_publisher_meta;
    p->publisher_id = evt_strdup(publisher_id);
    p->locale = locale;
    p->publisher_msg_id = 0xffffffffu;

    /* 1. Search Crimson WINEVT\Publishers\{GUID} */
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, crimson_publishers_keyW, 0, KEY_READ, &root) == ERROR_SUCCESS)
    {
        idx = 0;
        for (;;)
        {
            nlen = ARRAY_SIZE(name);
            if (RegEnumKeyExW(root, idx++, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (RegOpenKeyExW(root, name, 0, KEY_READ, &sub) == ERROR_SUCCESS)
            {
                WCHAR *def_val = NULL;
                if (reg_read_string(sub, NULL, &def_val) && !_wcsicmp(def_val, publisher_id))
                {
                    HKEY cref_root;
                    found = TRUE;
                    if (parse_guid_w(name, &p->guid))
                        p->has_guid = TRUE;
                    reg_read_string(sub, L"ResourceFileName", &p->resource_file);
                    reg_read_string(sub, L"MessageFileName", &p->message_file);
                    reg_read_string(sub, L"ParameterFileName", &p->param_file);
                    reg_read_string(sub, L"HelpLink", &p->help_link);

                    if (RegOpenKeyExW(sub, L"ChannelReferences", 0, KEY_READ, &cref_root) == ERROR_SUCCESS)
                    {
                        DWORD cidx = 0;
                        WCHAR cname[64];
                        for (;;)
                        {
                            HKEY csub;
                            DWORD clen = ARRAY_SIZE(cname);
                            if (RegEnumKeyExW(cref_root, cidx++, cname, &clen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                                break;
                            if (RegOpenKeyExW(cref_root, cname, 0, KEY_READ, &csub) == ERROR_SUCCESS)
                            {
                                WCHAR *cpath = NULL;
                                DWORD cid = 0, cflags = 0;
                                reg_read_string(csub, NULL, &cpath);
                                reg_read_dword(csub, L"Id", &cid);
                                reg_read_dword(csub, L"Flags", &cflags);
                                if (cpath)
                                {
                                    add_publisher_channel_ref(p, cpath, cid, cflags);
                                    evt_free(cpath);
                                }
                                RegCloseKey(csub);
                            }
                        }
                        RegCloseKey(cref_root);
                    }
                    evt_free(def_val);
                    RegCloseKey(sub);
                    break;
                }
                evt_free(def_val);
                RegCloseKey(sub);
            }
        }
        RegCloseKey(root);
    }

    /* 2. Search Classic Services\EventLog\<Channel>\<PublisherId> */
    if (!found && RegOpenKeyExW(HKEY_LOCAL_MACHINE, classic_eventlog_keyW, 0, KEY_READ, &root) == ERROR_SUCCESS)
    {
        idx = 0;
        for (;;)
        {
            nlen = ARRAY_SIZE(name);
            if (RegEnumKeyExW(root, idx++, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (!_wcsicmp(name, L"Parameters"))
                continue;
            if (RegOpenKeyExW(root, name, 0, KEY_READ, &chan_key) == ERROR_SUCCESS)
            {
                if (RegOpenKeyExW(chan_key, publisher_id, 0, KEY_READ, &src_key) == ERROR_SUCCESS)
                {
                    found = TRUE;
                    reg_read_string(src_key, L"EventMessageFile", &p->message_file);
                    reg_read_string(src_key, L"ParameterMessageFile", &p->param_file);
                    add_publisher_channel_ref(p, name, 0, EvtChannelReferenceImported);
                    RegCloseKey(src_key);
                    RegCloseKey(chan_key);
                    break;
                }
                RegCloseKey(chan_key);
            }
        }
        RegCloseKey(root);
    }

    if (!found)
    {
        destroy_publisher_meta(&p->hdr);
        evt_free(p);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return NULL;
    }

    init_default_publisher_levels(p);

    h = evt_alloc_handle(&p->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

static EVT_HANDLE create_publisher_object_array(const struct evt_publisher_meta_obj *p,
                                                EVT_PUBLISHER_METADATA_PROPERTY_ID kind)
{
    struct evt_object_array_obj *a;
    DWORD i;

    a = evt_alloc(sizeof(*a));
    if (!a)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    a->hdr.type = EVT_HANDLE_OBJECT_ARRAY;
    a->hdr.destroy = destroy_object_array;
    a->kind = kind;

    switch (kind)
    {
    case EvtPublisherMetadataChannelReferences:
        if (p->chan_ref_count > 0)
        {
            a->chan_refs = evt_alloc(p->chan_ref_count * sizeof(*a->chan_refs));
            if (!a->chan_refs) goto oom;
            a->count = p->chan_ref_count;
            for (i = 0; i < a->count; i++)
            {
                a->chan_refs[i] = p->chan_refs[i];
                a->chan_refs[i].path = NULL;
                if (p->chan_refs[i].path && !(a->chan_refs[i].path = evt_strdup(p->chan_refs[i].path)))
                    goto oom;
            }
        }
        break;
    case EvtPublisherMetadataLevels:
        if (p->level_count > 0)
        {
            a->levels = evt_alloc(p->level_count * sizeof(*a->levels));
            if (!a->levels) goto oom;
            a->count = p->level_count;
            for (i = 0; i < a->count; i++)
            {
                a->levels[i] = p->levels[i];
                a->levels[i].name = NULL;
                if (p->levels[i].name && !(a->levels[i].name = evt_strdup(p->levels[i].name)))
                    goto oom;
            }
        }
        break;
    case EvtPublisherMetadataTasks:
        if (p->task_count > 0)
        {
            a->tasks = evt_alloc(p->task_count * sizeof(*a->tasks));
            if (!a->tasks) goto oom;
            a->count = p->task_count;
            for (i = 0; i < a->count; i++)
            {
                a->tasks[i] = p->tasks[i];
                a->tasks[i].name = NULL;
                if (p->tasks[i].name && !(a->tasks[i].name = evt_strdup(p->tasks[i].name)))
                    goto oom;
            }
        }
        break;
    case EvtPublisherMetadataOpcodes:
        if (p->opcode_count > 0)
        {
            a->opcodes = evt_alloc(p->opcode_count * sizeof(*a->opcodes));
            if (!a->opcodes) goto oom;
            a->count = p->opcode_count;
            for (i = 0; i < a->count; i++)
            {
                a->opcodes[i] = p->opcodes[i];
                a->opcodes[i].name = NULL;
                if (p->opcodes[i].name && !(a->opcodes[i].name = evt_strdup(p->opcodes[i].name)))
                    goto oom;
            }
        }
        break;
    case EvtPublisherMetadataKeywords:
        if (p->keyword_count > 0)
        {
            a->keywords = evt_alloc(p->keyword_count * sizeof(*a->keywords));
            if (!a->keywords) goto oom;
            a->count = p->keyword_count;
            for (i = 0; i < a->count; i++)
            {
                a->keywords[i] = p->keywords[i];
                a->keywords[i].name = NULL;
                if (p->keywords[i].name && !(a->keywords[i].name = evt_strdup(p->keywords[i].name)))
                    goto oom;
            }
        }
        break;
    default:
        break;
    }

    return evt_alloc_handle(&a->hdr);

oom:
    destroy_object_array(&a->hdr);
    evt_free(a);
    SetLastError(ERROR_OUTOFMEMORY);
    return NULL;
}

BOOL WINAPI EvtGetPublisherMetadataProperty(EVT_HANDLE publisher_metadata,
                                            EVT_PUBLISHER_METADATA_PROPERTY_ID property_id,
                                            DWORD flags,
                                            DWORD buffer_size,
                                            PEVT_VARIANT buffer,
                                            PDWORD buffer_used)
{
    struct evt_publisher_meta_obj *p;
    BOOL ok = FALSE;

    TRACE("(%p, %d, %#lx, %lu, %p, %p)\n", publisher_metadata, property_id, flags,
          buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (flags != 0 || !buffer_used || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    p = (struct evt_publisher_meta_obj *)evt_lookup(publisher_metadata, EVT_HANDLE_PUBLISHER_METADATA);
    if (!p)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    /* Reject child-item IDs (0x1DDEEF80) and out-of-range IDs */
    if ((DWORD)property_id >= EvtPublisherMetadataPropertyIdEND ||
        ((1u << (DWORD)property_id) & 0x1DDEEF80u) != 0)
    {
        evt_release_obj(&p->hdr);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (property_id)
    {
    case EvtPublisherMetadataPublisherGuid:
        ok = p->has_guid ? write_var_guid(&p->guid, buffer_size, buffer, buffer_used)
                         : write_var_null(buffer_size, buffer, buffer_used);
        break;
    case EvtPublisherMetadataResourceFilePath:
        ok = write_var_string(p->resource_file, buffer_size, buffer, buffer_used);
        break;
    case EvtPublisherMetadataParameterFilePath:
        ok = write_var_string(p->param_file, buffer_size, buffer, buffer_used);
        break;
    case EvtPublisherMetadataMessageFilePath:
        ok = write_var_string(p->message_file, buffer_size, buffer, buffer_used);
        break;
    case EvtPublisherMetadataHelpLink:
        ok = write_var_string(p->help_link, buffer_size, buffer, buffer_used);
        break;
    case EvtPublisherMetadataPublisherMessageID:
        ok = write_var_u32(p->publisher_msg_id, buffer_size, buffer, buffer_used);
        break;
    case EvtPublisherMetadataChannelReferences:
    case EvtPublisherMetadataLevels:
    case EvtPublisherMetadataTasks:
    case EvtPublisherMetadataOpcodes:
    case EvtPublisherMetadataKeywords:
    {
        EVT_HANDLE arr_h;
        *buffer_used = sizeof(EVT_VARIANT);
        if (buffer_size < sizeof(EVT_VARIANT) || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            ok = FALSE;
            break;
        }
        arr_h = create_publisher_object_array(p, property_id);
        if (!arr_h)
        {
            ok = FALSE;
            break;
        }
        buffer->UInt64Val = 0;
        buffer->EvtHandleVal = arr_h;
        buffer->Type = EvtVarTypeEvtHandle;
        SetLastError(ERROR_SUCCESS);
        ok = TRUE;
        break;
    }
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        ok = FALSE;
        break;
    }

    evt_release_obj(&p->hdr);
    return ok;
}

EVT_HANDLE WINAPI EvtOpenEventMetadataEnum(EVT_HANDLE publisher_metadata, DWORD flags)
{
    struct evt_publisher_meta_obj *p;
    struct evt_event_meta_enum_obj *e;
    EVT_HANDLE h;

    TRACE("(%p, %#lx)\n", publisher_metadata, flags);
    evt_clear_ext_status();

    if (flags != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    p = (struct evt_publisher_meta_obj *)evt_lookup(publisher_metadata, EVT_HANDLE_PUBLISHER_METADATA);
    if (!p)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }

    e = evt_alloc(sizeof(*e));
    if (!e)
    {
        evt_release_obj(&p->hdr);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    e->hdr.type = EVT_HANDLE_EVENT_METADATA_ENUM;
    e->hdr.destroy = destroy_event_meta_enum;
    e->pub = p; /* transfers ref */

    h = evt_alloc_handle(&e->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

EVT_HANDLE WINAPI EvtNextEventMetadata(EVT_HANDLE event_meta_enum, DWORD flags)
{
    struct evt_event_meta_enum_obj *e;
    struct evt_event_meta_obj *m;
    EVT_HANDLE h;

    TRACE("(%p, %#lx)\n", event_meta_enum, flags);
    evt_clear_ext_status();

    if (flags != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    e = (struct evt_event_meta_enum_obj *)evt_lookup(event_meta_enum, EVT_HANDLE_EVENT_METADATA_ENUM);
    if (!e)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }

    EnterCriticalSection(&e->hdr.lock);
    if (e->cursor >= e->pub->event_count)
    {
        LeaveCriticalSection(&e->hdr.lock);
        evt_release_obj(&e->hdr);
        SetLastError(ERROR_NO_MORE_ITEMS);
        return NULL;
    }

    m = evt_alloc(sizeof(*m));
    if (!m)
    {
        LeaveCriticalSection(&e->hdr.lock);
        evt_release_obj(&e->hdr);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    m->hdr.type = EVT_HANDLE_EVENT_METADATA;
    m->hdr.destroy = destroy_event_meta;
    m->item = e->pub->events[e->cursor];
    m->item.tmpl = NULL;
    if (e->pub->events[e->cursor].tmpl && !(m->item.tmpl = evt_strdup(e->pub->events[e->cursor].tmpl)))
    {
        LeaveCriticalSection(&e->hdr.lock);
        evt_free(m);
        evt_release_obj(&e->hdr);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    e->cursor++;
    LeaveCriticalSection(&e->hdr.lock);

    evt_release_obj(&e->hdr);
    h = evt_alloc_handle(&m->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

BOOL WINAPI EvtGetEventMetadataProperty(EVT_HANDLE event_metadata,
                                        EVT_EVENT_METADATA_PROPERTY_ID property_id,
                                        DWORD flags,
                                        DWORD buffer_size,
                                        PEVT_VARIANT buffer,
                                        PDWORD buffer_used)
{
    struct evt_event_meta_obj *m;
    BOOL ok = FALSE;

    TRACE("(%p, %d, %#lx, %lu, %p, %p)\n", event_metadata, property_id, flags,
          buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (flags != 0 || !buffer_used || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    m = (struct evt_event_meta_obj *)evt_lookup(event_metadata, EVT_HANDLE_EVENT_METADATA);
    if (!m)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    switch (property_id)
    {
    case EventMetadataEventID:
        ok = write_var_u32(m->item.event_id, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventVersion:
        ok = write_var_u32(m->item.version, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventChannel:
        ok = write_var_u32(m->item.channel, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventLevel:
        ok = write_var_u32(m->item.level, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventOpcode:
        ok = write_var_u32(m->item.opcode, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventTask:
        ok = write_var_u32(m->item.task, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventKeyword:
        ok = write_var_u64(m->item.keyword, EvtVarTypeUInt64, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventMessageID:
        ok = write_var_u32(m->item.msg_id, buffer_size, buffer, buffer_used);
        break;
    case EventMetadataEventTemplate:
        ok = write_var_string(m->item.tmpl, buffer_size, buffer, buffer_used);
        break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        ok = FALSE;
        break;
    }

    evt_release_obj(&m->hdr);
    return ok;
}

BOOL WINAPI EvtGetObjectArraySize(EVT_OBJECT_ARRAY_PROPERTY_HANDLE object_array, PDWORD size)
{
    struct evt_object_array_obj *a;

    TRACE("(%p, %p)\n", object_array, size);
    evt_clear_ext_status();

    if (!size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    a = (struct evt_object_array_obj *)evt_lookup(object_array, EVT_HANDLE_OBJECT_ARRAY);
    if (!a)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    *size = a->count;
    evt_release_obj(&a->hdr);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtGetObjectArrayProperty(EVT_OBJECT_ARRAY_PROPERTY_HANDLE object_array,
                                      DWORD property_id,
                                      DWORD array_index,
                                      DWORD flags,
                                      DWORD buffer_size,
                                      PEVT_VARIANT buffer,
                                      PDWORD buffer_used)
{
    struct evt_object_array_obj *a;
    BOOL ok = FALSE;

    TRACE("(%p, %lu, %lu, %#lx, %lu, %p, %p)\n", object_array, property_id, array_index,
          flags, buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (flags != 0 || !buffer_used || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    a = (struct evt_object_array_obj *)evt_lookup(object_array, EVT_HANDLE_OBJECT_ARRAY);
    if (!a)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (array_index >= a->count)
    {
        evt_release_obj(&a->hdr);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (a->kind)
    {
    case EvtPublisherMetadataChannelReferences:
        switch (property_id)
        {
        case EvtPublisherMetadataChannelReferencePath:
            ok = write_var_string(a->chan_refs[array_index].path, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataChannelReferenceIndex:
            ok = write_var_u32(a->chan_refs[array_index].index, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataChannelReferenceID:
            ok = write_var_u32(a->chan_refs[array_index].id, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataChannelReferenceFlags:
            ok = write_var_u32(a->chan_refs[array_index].flags, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataChannelReferenceMessageID:
            ok = write_var_u32(a->chan_refs[array_index].msg_id, buffer_size, buffer, buffer_used);
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            ok = FALSE;
            break;
        }
        break;

    case EvtPublisherMetadataLevels:
        switch (property_id)
        {
        case EvtPublisherMetadataLevelName:
            ok = write_var_string(a->levels[array_index].name, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataLevelValue:
            ok = write_var_u32(a->levels[array_index].value, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataLevelMessageID:
            ok = write_var_u32(a->levels[array_index].msg_id, buffer_size, buffer, buffer_used);
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            ok = FALSE;
            break;
        }
        break;

    case EvtPublisherMetadataTasks:
        switch (property_id)
        {
        case EvtPublisherMetadataTaskName:
            ok = write_var_string(a->tasks[array_index].name, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataTaskEventGuid:
            ok = a->tasks[array_index].has_guid
                 ? write_var_guid(&a->tasks[array_index].event_guid, buffer_size, buffer, buffer_used)
                 : write_var_null(buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataTaskValue:
            ok = write_var_u32(a->tasks[array_index].value, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataTaskMessageID:
            ok = write_var_u32(a->tasks[array_index].msg_id, buffer_size, buffer, buffer_used);
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            ok = FALSE;
            break;
        }
        break;

    case EvtPublisherMetadataOpcodes:
        switch (property_id)
        {
        case EvtPublisherMetadataOpcodeName:
            ok = write_var_string(a->opcodes[array_index].name, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataOpcodeValue:
            ok = write_var_u32(a->opcodes[array_index].value, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataOpcodeMessageID:
            ok = write_var_u32(a->opcodes[array_index].msg_id, buffer_size, buffer, buffer_used);
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            ok = FALSE;
            break;
        }
        break;

    case EvtPublisherMetadataKeywords:
        switch (property_id)
        {
        case EvtPublisherMetadataKeywordName:
            ok = write_var_string(a->keywords[array_index].name, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataKeywordValue:
            ok = write_var_u64(a->keywords[array_index].value, EvtVarTypeUInt64, buffer_size, buffer, buffer_used);
            break;
        case EvtPublisherMetadataKeywordMessageID:
            ok = write_var_u32(a->keywords[array_index].msg_id, buffer_size, buffer, buffer_used);
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            ok = FALSE;
            break;
        }
        break;

    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        ok = FALSE;
        break;
    }

    evt_release_obj(&a->hdr);
    return ok;
}

/* =========================================================================
 * D. Log Information & Maintenance
 * ========================================================================= */

EVT_HANDLE WINAPI EvtOpenLog(EVT_HANDLE session, LPCWSTR path, DWORD flags)
{
    struct evt_log_obj *l;
    WCHAR *full = NULL;
    EVT_HANDLE h;

    TRACE("(%p, %s, %#lx)\n", session, debugstr_w(path), flags);
    evt_clear_ext_status();

    if ((flags != EvtOpenChannelPath && flags != EvtOpenFilePath) || !path || !path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!evt_validate_session(session))
        return NULL;

    if (flags == EvtOpenChannelPath)
    {
        if (!channel_exists(path))
        {
            SetLastError(ERROR_EVT_CHANNEL_NOT_FOUND);
            return NULL;
        }
    }
    else
    {
        full = evt_full_path(path);
        if (!full)
            return NULL;
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
        {
            evt_free(full);
            SetLastError(ERROR_FILE_NOT_FOUND);
            return NULL;
        }
    }

    l = evt_alloc(sizeof(*l));
    if (!l)
    {
        evt_free(full);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    l->hdr.type = EVT_HANDLE_LOG;
    l->hdr.destroy = destroy_log;
    l->is_file = (flags == EvtOpenFilePath);
    l->path = full ? full : evt_strdup(path);
    if (!l->path)
    {
        evt_free(l);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    h = evt_alloc_handle(&l->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

BOOL WINAPI EvtGetLogInfo(EVT_HANDLE log, EVT_LOG_PROPERTY_ID property_id,
                          DWORD buffer_size, PEVT_VARIANT buffer, PDWORD buffer_used)
{
    struct evt_log_obj *l;
    FILETIME create_t, access_t, write_t;
    UINT64 file_size = 0, num_records = 0, oldest_rec = 0;
    DWORD attrs = FILE_ATTRIBUTE_ARCHIVE;
    BOOL ok = FALSE;

    TRACE("(%p, %d, %lu, %p, %p)\n", log, property_id, buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (!buffer_used ||
        (buffer_size != 0 && !buffer) ||
        (buffer_size == 0 && buffer != NULL))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    l = (struct evt_log_obj *)evt_lookup(log, EVT_HANDLE_LOG);
    if (!l)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if ((DWORD)property_id > 8)
    {
        evt_release_obj(&l->hdr);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *buffer_used = sizeof(EVT_VARIANT);
    if (buffer_size < sizeof(EVT_VARIANT))
    {
        evt_release_obj(&l->hdr);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    GetSystemTimeAsFileTime(&create_t);
    access_t = create_t;
    write_t = create_t;

    if (l->is_file)
    {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesExW(l->path, GetFileExInfoStandard, &fad))
        {
            create_t = fad.ftCreationTime;
            access_t = fad.ftLastAccessTime;
            write_t = fad.ftLastWriteTime;
            file_size = ((UINT64)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            attrs = fad.dwFileAttributes;
        }
        if (property_id == EvtLogNumberOfLogRecords || property_id == EvtLogOldestRecordNumber)
        {
            struct evt_event_record *recs = NULL;
            DWORD count = 0, i;
            if (load_events_from_file(l->path, &recs, &count))
            {
                num_records = count;
                if (count > 0)
                    oldest_rec = recs[0].record_id;
                for (i = 0; i < count; i++)
                    free_event_record_contents(&recs[i]);
                evt_free(recs);
            }
        }
    }
    else
    {
        struct evt_channel_store *st;
        EnterCriticalSection(&evt_cs);
        st = find_or_create_channel_store_locked(l->path, TRUE);
        if (st)
        {
            create_t = st->create_time;
            write_t = st->write_time;
            access_t = st->write_time;
            num_records = st->count;
            if (st->count > 0)
                oldest_rec = st->records[0].record_id;
        }
        LeaveCriticalSection(&evt_cs);
    }

    switch ((DWORD)property_id)
    {
    case EvtLogCreationTime:
        ok = write_var_u64(((UINT64)create_t.dwHighDateTime << 32) | create_t.dwLowDateTime,
                           EvtVarTypeFileTime, buffer_size, buffer, buffer_used);
        break;
    case EvtLogLastAccessTime:
        ok = write_var_u64(((UINT64)access_t.dwHighDateTime << 32) | access_t.dwLowDateTime,
                           EvtVarTypeFileTime, buffer_size, buffer, buffer_used);
        break;
    case EvtLogLastWriteTime:
        ok = write_var_u64(((UINT64)write_t.dwHighDateTime << 32) | write_t.dwLowDateTime,
                           EvtVarTypeFileTime, buffer_size, buffer, buffer_used);
        break;
    case EvtLogFileSize:
        ok = write_var_u64(file_size, EvtVarTypeUInt64, buffer_size, buffer, buffer_used);
        break;
    case EvtLogAttributes:
        ok = write_var_u32(attrs, buffer_size, buffer, buffer_used);
        break;
    case EvtLogNumberOfLogRecords:
        ok = write_var_u64(num_records, EvtVarTypeUInt64, buffer_size, buffer, buffer_used);
        break;
    case EvtLogOldestRecordNumber:
        ok = write_var_u64(oldest_rec, EvtVarTypeUInt64, buffer_size, buffer, buffer_used);
        break;
    case EvtLogFull:
        ok = write_var_bool(FALSE, buffer_size, buffer, buffer_used);
        break;
    case 8:
        ok = write_var_null(buffer_size, buffer, buffer_used);
        break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        ok = FALSE;
        break;
    }

    evt_release_obj(&l->hdr);
    return ok;
}

BOOL WINAPI EvtClearLog(EVT_HANDLE session, LPCWSTR channel_path, LPCWSTR target_file_path, DWORD flags)
{
    struct evt_channel_store *st;
    struct evt_event_record *snapshot = NULL;
    DWORD count = 0, i;

    TRACE("(%p, %s, %s, %#lx)\n", session, debugstr_w(channel_path),
          debugstr_w(target_file_path), flags);
    evt_clear_ext_status();

    if (flags != 0 || !channel_path || !channel_path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!evt_validate_session(session))
        return FALSE;

    if (!channel_exists(channel_path))
    {
        SetLastError(ERROR_EVT_CHANNEL_NOT_FOUND);
        return FALSE;
    }

    EnterCriticalSection(&evt_cs);
    st = find_or_create_channel_store_locked(channel_path, FALSE);
    if (st && st->count > 0 && target_file_path)
    {
        snapshot = evt_alloc(st->count * sizeof(*snapshot));
        if (snapshot)
        {
            count = st->count;
            for (i = 0; i < count; i++)
                clone_event_record(&st->records[i], &snapshot[i]);
        }
    }
    LeaveCriticalSection(&evt_cs);

    if (target_file_path)
    {
        if (!target_file_path[0])
        {
            for (i = 0; i < count; i++) free_event_record_contents(&snapshot[i]);
            evt_free(snapshot);
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        if (!write_events_to_file(target_file_path, FALSE, snapshot, count))
        {
            DWORD err = GetLastError();
            for (i = 0; i < count; i++) free_event_record_contents(&snapshot[i]);
            evt_free(snapshot);
            SetLastError(err);
            return FALSE;
        }
    }

    for (i = 0; i < count; i++)
        free_event_record_contents(&snapshot[i]);
    evt_free(snapshot);

    EnterCriticalSection(&evt_cs);
    st = find_or_create_channel_store_locked(channel_path, FALSE);
    if (st)
    {
        for (i = 0; i < st->count; i++)
            free_event_record_contents(&st->records[i]);
        evt_free(st->records);
        st->records = NULL;
        st->count = 0;
        st->cap = 0;
        GetSystemTimeAsFileTime(&st->write_time);
    }
    LeaveCriticalSection(&evt_cs);

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtExportLog(EVT_HANDLE session, LPCWSTR path, LPCWSTR query,
                         LPCWSTR target_file_path, DWORD flags)
{
    struct evt_event_record *recs = NULL;
    DWORD count = 0, i;
    BOOL overwrite = (flags & EvtExportLogOverwrite) != 0;

    TRACE("(%p, %s, %s, %s, %#lx)\n", session, debugstr_w(path), debugstr_w(query),
          debugstr_w(target_file_path), flags);
    evt_clear_ext_status();

    if (flags == 0 || (flags & ~0x3103u) != 0 || (flags & 3u) == 3u || (flags & 3u) == 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!target_file_path || !target_file_path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if ((flags & EvtExportLogFilePath) && (!path || !path[0]))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!evt_validate_session(session))
        return FALSE;

    if (flags & EvtExportLogFilePath)
    {
        WCHAR *full = evt_full_path(path);
        if (!full)
            return FALSE;
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
        {
            evt_free(full);
            SetLastError(ERROR_FILE_NOT_FOUND);
            return FALSE;
        }
        if (!load_events_from_file(full, &recs, &count))
        {
            DWORD err = GetLastError();
            evt_free(full);
            SetLastError(err);
            return FALSE;
        }
        evt_free(full);
    }
    else
    {
        if (path && path[0])
        {
            if (!channel_exists(path) && !(flags & EvtExportLogTolerateQueryErrors))
            {
                SetLastError(ERROR_EVT_CHANNEL_NOT_FOUND);
                return FALSE;
            }
            EnterCriticalSection(&evt_cs);
            {
                struct evt_channel_store *st = find_or_create_channel_store_locked(path, FALSE);
                if (st && st->count > 0)
                {
                    recs = evt_alloc(st->count * sizeof(*recs));
                    if (recs)
                    {
                        count = st->count;
                        for (i = 0; i < count; i++)
                            clone_event_record(&st->records[i], &recs[i]);
                    }
                }
            }
            LeaveCriticalSection(&evt_cs);
        }
    }

    if (!write_events_to_file(target_file_path, overwrite, recs, count))
    {
        DWORD err = GetLastError();
        for (i = 0; i < count; i++) free_event_record_contents(&recs[i]);
        evt_free(recs);
        SetLastError(err);
        return FALSE;
    }

    for (i = 0; i < count; i++)
        free_event_record_contents(&recs[i]);
    evt_free(recs);

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtArchiveExportedLog(EVT_HANDLE session, LPCWSTR log_file_path, LCID locale, DWORD flags)
{
    WCHAR *full;

    TRACE("(%p, %s, %#lx, %#lx)\n", session, debugstr_w(log_file_path), locale, flags);
    evt_clear_ext_status();

    if (flags != 0 || !log_file_path || !log_file_path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!evt_validate_session(session))
        return FALSE;

    full = evt_full_path(log_file_path);
    if (!full)
        return FALSE;
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
    {
        evt_free(full);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }
    evt_free(full);

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

/* =========================================================================
 * E. Queries, Iteration, Seeking & Bookmarks
 * ========================================================================= */

static void reverse_records(struct evt_event_record *recs, DWORD count)
{
    DWORD i;
    for (i = 0; i < count / 2; i++)
    {
        struct evt_event_record tmp = recs[i];
        recs[i] = recs[count - 1 - i];
        recs[count - 1 - i] = tmp;
    }
}

EVT_HANDLE WINAPI EvtQuery(EVT_HANDLE session, LPCWSTR path, LPCWSTR query, DWORD flags)
{
    struct evt_query_obj *q;
    struct evt_event_record *recs = NULL;
    DWORD count = 0, i;
    WCHAR *full = NULL;
    const WCHAR *source_name = path;
    UINT32 status_code = ERROR_SUCCESS;
    EVT_HANDLE h;

    TRACE("(%p, %s, %s, %#lx)\n", session, debugstr_w(path), debugstr_w(query), flags);
    evt_clear_ext_status();

    if (flags == 0 || (flags & ~0x1303u) != 0 ||
        (flags & 3u) == 3u || (flags & 0x300u) == 0x300u)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!evt_validate_session(session))
        return NULL;

    if (!query)
        query = L"*";

    if (flags & EvtQueryFilePath)
    {
        full = evt_full_path(path);
        if (!full)
            return NULL;
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
        {
            evt_free(full);
            SetLastError(ERROR_FILE_NOT_FOUND);
            return NULL;
        }
        source_name = full;
        if (!load_events_from_file(full, &recs, &count))
        {
            DWORD err = GetLastError();
            evt_free(full);
            SetLastError(err);
            return NULL;
        }
    }
    else if (flags & EvtQueryChannelPath)
    {
        if (path && path[0])
        {
            if (!channel_exists(path))
            {
                if (!(flags & EvtQueryTolerateQueryErrors))
                {
                    SetLastError(ERROR_EVT_CHANNEL_NOT_FOUND);
                    return NULL;
                }
                status_code = ERROR_EVT_CHANNEL_NOT_FOUND;
            }
            else
            {
                BOOL oom = FALSE;
                EnterCriticalSection(&evt_cs);
                {
                    struct evt_channel_store *st = find_or_create_channel_store_locked(path, FALSE);
                    if (st && st->count > 0)
                    {
                        recs = evt_alloc(st->count * sizeof(*recs));
                        if (!recs)
                        {
                            oom = TRUE;
                        }
                        else
                        {
                            for (i = 0; i < st->count; i++)
                            {
                                if (!clone_event_record(&st->records[i], &recs[count]))
                                {
                                    oom = TRUE;
                                    break;
                                }
                                count++;
                            }
                        }
                    }
                }
                LeaveCriticalSection(&evt_cs);
                if (oom)
                {
                    for (i = 0; i < count; i++) free_event_record_contents(&recs[i]);
                    evt_free(recs);
                    SetLastError(ERROR_OUTOFMEMORY);
                    return NULL;
                }
            }
        }
        else
        {
            if (!wcsstr(query, L"<QueryList"))
            {
                SetLastError(ERROR_INVALID_PARAMETER);
                return NULL;
            }
            source_name = L"";
        }
    }
    else
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    if ((flags & EvtQueryReverseDirection) && count > 1)
        reverse_records(recs, count);

    q = evt_alloc(sizeof(*q));
    if (!q)
    {
        evt_free(full);
        for (i = 0; i < count; i++) free_event_record_contents(&recs[i]);
        evt_free(recs);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    q->hdr.type = EVT_HANDLE_QUERY;
    q->hdr.destroy = destroy_query;
    q->records = recs;
    q->count = count;
    q->cursor = 0;
    q->query_names = evt_alloc(sizeof(WCHAR *));
    q->query_statuses = evt_alloc(sizeof(UINT32));
    if (!q->query_names || !q->query_statuses ||
        !(q->query_names[0] = evt_strdup(source_name ? source_name : L"")))
    {
        evt_free(full);
        destroy_query(&q->hdr);
        evt_free(q);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    q->query_name_count = 1;
    q->query_statuses[0] = status_code;
    evt_free(full);

    h = evt_alloc_handle(&q->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

BOOL WINAPI EvtNext(EVT_HANDLE result_set, DWORD events_size, PEVT_HANDLE events,
                    DWORD timeout, DWORD flags, PDWORD returned)
{
    struct evt_query_obj *q;
    DWORD n = 0;
    BOOL oom = FALSE;

    TRACE("(%p, %lu, %p, %lu, %#lx, %p)\n", result_set, events_size, events, timeout, flags, returned);
    evt_clear_ext_status();

    if (flags != 0 || !returned || (events_size != 0 && !events))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    q = (struct evt_query_obj *)evt_lookup_mask(result_set,
            EVT_TYPE_MASK(EVT_HANDLE_QUERY) | EVT_TYPE_MASK(EVT_HANDLE_SUBSCRIPTION_PULL));
    if (!q)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (InterlockedCompareExchange(&q->hdr.cancelled, 0, 0))
    {
        *returned = 0;
        evt_release_obj(&q->hdr);
        SetLastError(ERROR_CANCELLED);
        return FALSE;
    }

    EnterCriticalSection(&q->hdr.lock);
    if (events_size == 0 || q->cursor >= (LONGLONG)q->count)
    {
        BOOL is_sub = (q->hdr.type == EVT_HANDLE_SUBSCRIPTION_PULL);
        LeaveCriticalSection(&q->hdr.lock);
        *returned = 0;
        evt_release_obj(&q->hdr);
        SetLastError(is_sub ? ERROR_TIMEOUT : ERROR_NO_MORE_ITEMS);
        return FALSE;
    }

    while (n < events_size && q->cursor < (LONGLONG)q->count)
    {
        struct evt_event_obj *ev = evt_alloc(sizeof(*ev));
        EVT_HANDLE ev_h;
        if (!ev)
        {
            oom = TRUE;
            break;
        }
        ev->hdr.type = EVT_HANDLE_EVENT;
        ev->hdr.destroy = destroy_event;
        if (!clone_event_record(&q->records[q->cursor], &ev->rec))
        {
            evt_free(ev);
            oom = TRUE;
            break;
        }
        ev_h = evt_alloc_handle(&ev->hdr);
        if (!ev_h)
        {
            oom = TRUE;
            break;
        }
        events[n++] = ev_h;
        q->cursor++;
    }
    LeaveCriticalSection(&q->hdr.lock);

    *returned = n;
    evt_release_obj(&q->hdr);
    if (n == 0)
    {
        SetLastError(oom ? ERROR_OUTOFMEMORY : ERROR_NO_MORE_ITEMS);
        return FALSE;
    }
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static int add_i64_saturate(LONGLONG base, LONGLONG delta, LONGLONG *out)
{
    if (delta > 0 && base > LLONG_MAX - delta)
    {
        *out = LLONG_MAX;
        return 1; /* positive overflow */
    }
    if (delta < 0 && base < LLONG_MIN - delta)
    {
        *out = LLONG_MIN;
        return -1; /* negative overflow */
    }
    *out = base + delta;
    return 0;
}

BOOL WINAPI EvtSeek(EVT_HANDLE result_set, LONGLONG position, EVT_HANDLE bookmark,
                    DWORD timeout, DWORD flags)
{
    struct evt_query_obj *q;
    struct evt_bookmark_obj *bm = NULL;
    DWORD origin = flags & EvtSeekOriginMask;
    LONGLONG new_idx = 0;
    int ovf = 0;

    TRACE("(%p, %I64d, %p, %lu, %#lx)\n", result_set, position, bookmark, timeout, flags);
    evt_clear_ext_status();

    if (flags == 0 || (flags & ~0x10007u) != 0 || timeout != 0 || origin < 1 || origin > 4)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    q = (struct evt_query_obj *)evt_lookup(result_set, EVT_HANDLE_QUERY);
    if (!q)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (origin == EvtSeekRelativeToBookmark)
    {
        bm = (struct evt_bookmark_obj *)evt_lookup(bookmark, EVT_HANDLE_BOOKMARK);
        if (!bm)
        {
            evt_release_obj(&q->hdr);
            SetLastError(ERROR_INVALID_HANDLE);
            return FALSE;
        }
    }
    else if (bookmark != NULL)
    {
        evt_release_obj(&q->hdr);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&q->hdr.lock);
    switch (origin)
    {
    case EvtSeekRelativeToFirst:
        new_idx = position;
        break;
    case EvtSeekRelativeToLast:
        ovf = add_i64_saturate((LONGLONG)q->count - 1, position, &new_idx);
        break;
    case EvtSeekRelativeToCurrent:
        ovf = add_i64_saturate(q->cursor, position, &new_idx);
        break;
    case EvtSeekRelativeToBookmark:
    {
        LONGLONG bm_idx = -1;
        DWORD i, j;

        EnterCriticalSection(&bm->hdr.lock);
        for (j = 0; j < bm->count && bm_idx < 0; j++)
        {
            for (i = 0; i < q->count; i++)
            {
                if (q->records[i].record_id == bm->entries[j].record_id &&
                    (!bm->entries[j].channel || !q->records[i].channel ||
                     !_wcsicmp(q->records[i].channel, bm->entries[j].channel)))
                {
                    bm_idx = (LONGLONG)i;
                    break;
                }
            }
        }
        LeaveCriticalSection(&bm->hdr.lock);

        if (bm_idx < 0)
        {
            if (flags & EvtSeekStrict)
            {
                LeaveCriticalSection(&q->hdr.lock);
                evt_release_obj(&bm->hdr);
                evt_release_obj(&q->hdr);
                SetLastError(ERROR_NO_MORE_ITEMS);
                return FALSE;
            }
            bm_idx = 0;
        }
        ovf = add_i64_saturate(bm_idx, position, &new_idx);
        break;
    }
    }

    if ((flags & EvtSeekStrict) && (ovf != 0 || new_idx < 0 || new_idx > (LONGLONG)q->count))
    {
        LeaveCriticalSection(&q->hdr.lock);
        if (bm) evt_release_obj(&bm->hdr);
        evt_release_obj(&q->hdr);
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }

    if (ovf < 0 || new_idx < 0) new_idx = 0;
    else if (ovf > 0 || new_idx > (LONGLONG)q->count) new_idx = (LONGLONG)q->count;
    q->cursor = new_idx;
    LeaveCriticalSection(&q->hdr.lock);

    if (bm)
        evt_release_obj(&bm->hdr);
    evt_release_obj(&q->hdr);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtGetQueryInfo(EVT_HANDLE query_or_sub, EVT_QUERY_PROPERTY_ID property_id,
                            DWORD buffer_size, PEVT_VARIANT buffer, PDWORD buffer_used)
{
    struct evt_object *obj;
    BOOL ok = FALSE;

    TRACE("(%p, %d, %lu, %p, %p)\n", query_or_sub, property_id, buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (!buffer_used || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    obj = evt_lookup_mask(query_or_sub,
            EVT_TYPE_MASK(EVT_HANDLE_QUERY) |
            EVT_TYPE_MASK(EVT_HANDLE_SUBSCRIPTION_PULL) |
            EVT_TYPE_MASK(EVT_HANDLE_SUBSCRIPTION_PUSH) |
            EVT_TYPE_MASK(EVT_HANDLE_EVENT));
    if (!obj)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (obj->type == EVT_HANDLE_EVENT)
    {
        struct evt_event_obj *ev = (struct evt_event_obj *)obj;
        WCHAR emptyW[] = L"";
        WCHAR *name = ev->rec.channel ? ev->rec.channel : (ev->rec.source_path ? ev->rec.source_path : emptyW);
        UINT32 st = ERROR_SUCCESS;
        if (property_id == EvtQueryNames)
            ok = write_var_string_array(&name, 1, buffer_size, buffer, buffer_used);
        else if (property_id == EvtQueryStatuses)
            ok = write_var_u32_array(&st, 1, buffer_size, buffer, buffer_used);
        else
            SetLastError(ERROR_INVALID_PARAMETER);
    }
    else
    {
        struct evt_query_obj *q = (struct evt_query_obj *)obj;
        if (property_id == EvtQueryNames)
            ok = write_var_string_array(q->query_names, q->query_name_count, buffer_size, buffer, buffer_used);
        else if (property_id == EvtQueryStatuses)
            ok = write_var_u32_array(q->query_statuses, q->query_name_count, buffer_size, buffer, buffer_used);
        else
            SetLastError(ERROR_INVALID_PARAMETER);
    }

    evt_release_obj(obj);
    return ok;
}

BOOL WINAPI EvtGetEventInfo(EVT_HANDLE event, EVT_EVENT_PROPERTY_ID property_id,
                            DWORD buffer_size, PEVT_VARIANT buffer, PDWORD buffer_used)
{
    struct evt_event_obj *ev;
    BOOL ok = FALSE;

    TRACE("(%p, %d, %lu, %p, %p)\n", event, property_id, buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (!buffer_used || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    ev = (struct evt_event_obj *)evt_lookup(event, EVT_HANDLE_EVENT);
    if (!ev)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    switch (property_id)
    {
    case EvtEventQueryIDs:
        ok = write_var_u32_array(&ev->rec.query_id, 1, buffer_size, buffer, buffer_used);
        break;
    case EvtEventPath:
        ok = write_var_string(ev->rec.channel ? ev->rec.channel : ev->rec.source_path,
                              buffer_size, buffer, buffer_used);
        break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        ok = FALSE;
        break;
    }

    evt_release_obj(&ev->hdr);
    return ok;
}

EVT_HANDLE WINAPI EvtCreateBookmark(LPCWSTR bookmark_xml)
{
    struct evt_bookmark_obj *bm;
    EVT_HANDLE h;

    TRACE("(%s)\n", debugstr_w(bookmark_xml));
    evt_clear_ext_status();

    bm = evt_alloc(sizeof(*bm));
    if (!bm)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    bm->hdr.type = EVT_HANDLE_BOOKMARK;
    bm->hdr.destroy = destroy_bookmark;

    if (bookmark_xml != NULL)
    {
        const WCHAR *list_start = wcsstr(bookmark_xml, L"<BookmarkList");
        const WCHAR *list_gt;
        const WCHAR *list_end = wcsstr(bookmark_xml, L"</BookmarkList>");
        const WCHAR *p;

        if (!list_start || !list_end || list_end < list_start ||
            (list_start[13] != L'>' && list_start[13] != L' ' &&
             list_start[13] != L'\t' && list_start[13] != L'\r' && list_start[13] != L'\n') ||
            (list_gt = wcschr(list_start, L'>')) == NULL || list_gt >= list_end)
        {
            destroy_bookmark(&bm->hdr);
            evt_free(bm);
            SetLastError(ERROR_EVT_INVALID_EVENT_DATA);
            return NULL;
        }

        p = list_gt + 1;
        while ((p = wcsstr(p, L"<Bookmark")) != NULL && p < list_end)
        {
            const WCHAR *gt;
            WCHAR *ch, *rec_str, *cur_str;
            struct evt_bookmark_entry *new_arr;

            if (p[9] != L' ' && p[9] != L'\t' && p[9] != L'\r' && p[9] != L'\n')
            {
                p += 9;
                continue;
            }
            gt = wcschr(p, L'>');
            if (!gt || gt >= list_end)
                break;

            ch = extract_xml_attr(p, gt, L"Channel");
            rec_str = extract_xml_attr(p, gt, L"RecordId");
            cur_str = extract_xml_attr(p, gt, L"IsCurrent");
            if (ch && rec_str)
            {
                new_arr = evt_realloc(bm->entries, (bm->count + 1) * sizeof(*new_arr));
                if (new_arr)
                {
                    bm->entries = new_arr;
                    bm->entries[bm->count].channel = ch;
                    bm->entries[bm->count].record_id = _wcstoui64(rec_str, NULL, 10);
                    bm->entries[bm->count].is_current = (cur_str && !_wcsicmp(cur_str, L"true"));
                    bm->count++;
                    ch = NULL;
                }
            }
            evt_free(ch);
            evt_free(rec_str);
            evt_free(cur_str);
            p = gt + 1;
        }
    }

    h = evt_alloc_handle(&bm->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

BOOL WINAPI EvtUpdateBookmark(EVT_HANDLE bookmark, EVT_HANDLE event)
{
    struct evt_bookmark_obj *bm;
    struct evt_event_obj *ev;
    const WCHAR *ch;
    DWORD i;
    BOOL found = FALSE;

    TRACE("(%p, %p)\n", bookmark, event);
    evt_clear_ext_status();

    bm = (struct evt_bookmark_obj *)evt_lookup(bookmark, EVT_HANDLE_BOOKMARK);
    if (!bm)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    ev = (struct evt_event_obj *)evt_lookup(event, EVT_HANDLE_EVENT);
    if (!ev)
    {
        evt_release_obj(&bm->hdr);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    EnterCriticalSection(&bm->hdr.lock);
    ch = ev->rec.channel ? ev->rec.channel : (ev->rec.source_path ? ev->rec.source_path : L"");
    for (i = 0; i < bm->count; i++)
    {
        if (!_wcsicmp(bm->entries[i].channel, ch))
        {
            bm->entries[i].record_id = ev->rec.record_id;
            bm->entries[i].is_current = TRUE;
            found = TRUE;
        }
        else
        {
            bm->entries[i].is_current = FALSE;
        }
    }

    if (!found)
    {
        WCHAR *ch_copy = evt_strdup(ch);
        struct evt_bookmark_entry *new_arr;
        if (!ch_copy)
        {
            LeaveCriticalSection(&bm->hdr.lock);
            evt_release_obj(&ev->hdr);
            evt_release_obj(&bm->hdr);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        new_arr = evt_realloc(bm->entries, (bm->count + 1) * sizeof(*new_arr));
        if (!new_arr)
        {
            evt_free(ch_copy);
            LeaveCriticalSection(&bm->hdr.lock);
            evt_release_obj(&ev->hdr);
            evt_release_obj(&bm->hdr);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        bm->entries = new_arr;
        bm->entries[bm->count].channel = ch_copy;
        bm->entries[bm->count].record_id = ev->rec.record_id;
        bm->entries[bm->count].is_current = TRUE;
        bm->count++;
    }

    evt_free(bm->cached_xml);
    bm->cached_xml = NULL;
    LeaveCriticalSection(&bm->hdr.lock);

    evt_release_obj(&ev->hdr);
    evt_release_obj(&bm->hdr);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

static WCHAR *render_bookmark_xml_locked(struct evt_bookmark_obj *bm)
{
    struct wstr_builder sb;
    WCHAR num[32];
    DWORD i;

    if (bm->cached_xml)
        return bm->cached_xml;

    memset(&sb, 0, sizeof(sb));
    sb_append(&sb, L"<BookmarkList>");
    for (i = 0; i < bm->count; i++)
    {
        sb_append(&sb, L"<Bookmark Channel='");
        sb_append_escaped(&sb, bm->entries[i].channel);
        swprintf(num, ARRAY_SIZE(num), L"' RecordId='%llu'", (unsigned long long)bm->entries[i].record_id);
        sb_append(&sb, num);
        if (bm->entries[i].is_current)
            sb_append(&sb, L" IsCurrent='true'");
        sb_append(&sb, L"/>");
    }
    sb_append(&sb, L"</BookmarkList>");
    if (sb.failed)
    {
        evt_free(sb.buf);
        return NULL;
    }
    bm->cached_xml = sb.buf;
    return bm->cached_xml;
}

/* =========================================================================
 * F. Rendering, Formatting & Subscriptions
 * ========================================================================= */

EVT_HANDLE WINAPI EvtCreateRenderContext(DWORD path_count, LPCWSTR *value_paths, DWORD flags)
{
    struct evt_render_ctx_obj *ctx;
    DWORD i;
    EVT_HANDLE h;

    TRACE("(%lu, %p, %#lx)\n", path_count, value_paths, flags);
    evt_clear_ext_status();

    if (flags == EvtRenderContextValues)
    {
        if (path_count == 0 || !value_paths || path_count > 65536)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return NULL;
        }
        for (i = 0; i < path_count; i++)
        {
            if (!value_paths[i] || !value_paths[i][0])
            {
                SetLastError(ERROR_INVALID_PARAMETER);
                return NULL;
            }
        }
    }
    else if (flags == EvtRenderContextSystem || flags == EvtRenderContextUser)
    {
        if (value_paths != NULL)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return NULL;
        }
        path_count = 0;
    }
    else
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    ctx = evt_alloc(sizeof(*ctx));
    if (!ctx)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    ctx->hdr.type = EVT_HANDLE_RENDER_CONTEXT;
    ctx->hdr.destroy = destroy_render_ctx;
    ctx->flags = flags;
    if (path_count > 0)
    {
        ctx->paths = evt_alloc(path_count * sizeof(WCHAR *));
        if (!ctx->paths)
        {
            evt_free(ctx);
            SetLastError(ERROR_OUTOFMEMORY);
            return NULL;
        }
        ctx->path_count = path_count;
        for (i = 0; i < path_count; i++)
        {
            ctx->paths[i] = evt_strdup(value_paths[i]);
            if (!ctx->paths[i])
            {
                destroy_render_ctx(&ctx->hdr);
                evt_free(ctx);
                SetLastError(ERROR_OUTOFMEMORY);
                return NULL;
            }
        }
    }

    h = evt_alloc_handle(&ctx->hdr);
    if (h)
        SetLastError(ERROR_SUCCESS);
    return h;
}

struct rendered_val
{
    DWORD type;
    UINT64 scalar;
    const WCHAR *str;
    const GUID *guid;
};

static void eval_xpath_value(const struct evt_event_record *rec, const WCHAR *xpath,
                             struct rendered_val *out)
{
    memset(out, 0, sizeof(*out));
    out->type = EvtVarTypeNull;

    if (!_wcsicmp(xpath, L"Event/System/Provider/@Name"))
    {
        if (rec->provider_name) { out->type = EvtVarTypeString; out->str = rec->provider_name; }
    }
    else if (!_wcsicmp(xpath, L"Event/System/Provider/@Guid"))
    {
        if (rec->has_provider_guid) { out->type = EvtVarTypeGuid; out->guid = &rec->provider_guid; }
    }
    else if (!_wcsicmp(xpath, L"Event/System/EventID"))
    {
        out->type = EvtVarTypeUInt16; out->scalar = rec->event_id;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Version"))
    {
        out->type = EvtVarTypeByte; out->scalar = rec->version;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Level"))
    {
        out->type = EvtVarTypeByte; out->scalar = rec->level;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Task"))
    {
        out->type = EvtVarTypeUInt16; out->scalar = rec->task;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Opcode"))
    {
        out->type = EvtVarTypeByte; out->scalar = rec->opcode;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Keywords"))
    {
        out->type = EvtVarTypeHexInt64; out->scalar = rec->keywords;
    }
    else if (!_wcsicmp(xpath, L"Event/System/TimeCreated/@SystemTime"))
    {
        out->type = EvtVarTypeFileTime; out->scalar = rec->time_created;
    }
    else if (!_wcsicmp(xpath, L"Event/System/EventRecordID"))
    {
        out->type = EvtVarTypeUInt64; out->scalar = rec->record_id;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Execution/@ProcessID"))
    {
        out->type = EvtVarTypeUInt32; out->scalar = rec->process_id;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Execution/@ThreadID"))
    {
        out->type = EvtVarTypeUInt32; out->scalar = rec->thread_id;
    }
    else if (!_wcsicmp(xpath, L"Event/System/Channel"))
    {
        if (rec->channel) { out->type = EvtVarTypeString; out->str = rec->channel; }
    }
    else if (!_wcsicmp(xpath, L"Event/System/Computer"))
    {
        if (rec->computer) { out->type = EvtVarTypeString; out->str = rec->computer; }
    }
    else if (!_wcsnicmp(xpath, L"Event/EventData/Data[@Name=", 27))
    {
        WCHAR quote = xpath[27];
        if (quote == L'\'' || quote == L'"')
        {
            const WCHAR *nstart = xpath + 28;
            const WCHAR *nend = wcschr(nstart, quote);
            if (nend)
            {
                SIZE_T nlen = (SIZE_T)(nend - nstart);
                DWORD i;
                for (i = 0; i < rec->data_count; i++)
                {
                    if (rec->data[i].name && wcslen(rec->data[i].name) == nlen &&
                        !_wcsnicmp(rec->data[i].name, nstart, nlen))
                    {
                        out->type = EvtVarTypeString;
                        out->str = rec->data[i].value ? rec->data[i].value : L"";
                        break;
                    }
                }
            }
        }
    }
}

static BOOL render_event_values(const struct evt_render_ctx_obj *ctx, const struct evt_event_record *rec,
                                DWORD buffer_size, void *buffer, DWORD *buffer_used, DWORD *property_count)
{
    struct rendered_val *vals = NULL;
    DWORD count = 0, i;
    DWORD total_bytes;

    if (ctx->flags == EvtRenderContextSystem)
    {
        count = EvtSystemPropertyIdEND;
        vals = evt_alloc(count * sizeof(*vals));
        if (!vals) { SetLastError(ERROR_OUTOFMEMORY); return FALSE; }

        if (rec->provider_name) { vals[EvtSystemProviderName].type = EvtVarTypeString; vals[EvtSystemProviderName].str = rec->provider_name; }
        if (rec->has_provider_guid) { vals[EvtSystemProviderGuid].type = EvtVarTypeGuid; vals[EvtSystemProviderGuid].guid = &rec->provider_guid; }
        vals[EvtSystemEventID].type = EvtVarTypeUInt16; vals[EvtSystemEventID].scalar = rec->event_id;
        if (rec->qualifiers) { vals[EvtSystemQualifiers].type = EvtVarTypeUInt16; vals[EvtSystemQualifiers].scalar = rec->qualifiers; }
        vals[EvtSystemLevel].type = EvtVarTypeByte; vals[EvtSystemLevel].scalar = rec->level;
        vals[EvtSystemTask].type = EvtVarTypeUInt16; vals[EvtSystemTask].scalar = rec->task;
        vals[EvtSystemOpcode].type = EvtVarTypeByte; vals[EvtSystemOpcode].scalar = rec->opcode;
        vals[EvtSystemKeywords].type = EvtVarTypeHexInt64; vals[EvtSystemKeywords].scalar = rec->keywords;
        vals[EvtSystemTimeCreated].type = EvtVarTypeFileTime; vals[EvtSystemTimeCreated].scalar = rec->time_created;
        vals[EvtSystemEventRecordId].type = EvtVarTypeUInt64; vals[EvtSystemEventRecordId].scalar = rec->record_id;
        vals[EvtSystemProcessID].type = EvtVarTypeUInt32; vals[EvtSystemProcessID].scalar = rec->process_id;
        vals[EvtSystemThreadID].type = EvtVarTypeUInt32; vals[EvtSystemThreadID].scalar = rec->thread_id;
        if (rec->channel) { vals[EvtSystemChannel].type = EvtVarTypeString; vals[EvtSystemChannel].str = rec->channel; }
        if (rec->computer) { vals[EvtSystemComputer].type = EvtVarTypeString; vals[EvtSystemComputer].str = rec->computer; }
        vals[EvtSystemVersion].type = EvtVarTypeByte; vals[EvtSystemVersion].scalar = rec->version;
    }
    else if (ctx->flags == EvtRenderContextUser)
    {
        count = rec->data_count;
        if (count > 0)
        {
            vals = evt_alloc(count * sizeof(*vals));
            if (!vals) { SetLastError(ERROR_OUTOFMEMORY); return FALSE; }
            for (i = 0; i < count; i++)
            {
                vals[i].type = EvtVarTypeString;
                vals[i].str = rec->data[i].value ? rec->data[i].value : L"";
            }
        }
    }
    else
    {
        count = ctx->path_count;
        vals = evt_alloc(count * sizeof(*vals));
        if (!vals) { SetLastError(ERROR_OUTOFMEMORY); return FALSE; }
        for (i = 0; i < count; i++)
            eval_xpath_value(rec, ctx->paths[i], &vals[i]);
    }

    {
        SIZE_T total_sz;
        if ((SIZE_T)count > (SIZE_T)MAXDWORD / sizeof(EVT_VARIANT))
        {
            evt_free(vals);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        total_sz = (SIZE_T)count * sizeof(EVT_VARIANT);
        for (i = 0; i < count; i++)
        {
            if (vals[i].type == EvtVarTypeString && vals[i].str)
            {
                SIZE_T slen = wcslen(vals[i].str);
                if (slen >= ((SIZE_T)MAXDWORD - total_sz) / sizeof(WCHAR))
                {
                    evt_free(vals);
                    SetLastError(ERROR_OUTOFMEMORY);
                    return FALSE;
                }
                total_sz += (slen + 1) * sizeof(WCHAR);
            }
            else if (vals[i].type == EvtVarTypeGuid && vals[i].guid)
            {
                if (sizeof(GUID) > (SIZE_T)MAXDWORD - total_sz)
                {
                    evt_free(vals);
                    SetLastError(ERROR_OUTOFMEMORY);
                    return FALSE;
                }
                total_sz += sizeof(GUID);
            }
        }
        total_bytes = (DWORD)total_sz;
    }

    *buffer_used = total_bytes;
    if (property_count)
        *property_count = count;

    if (buffer_size < total_bytes)
    {
        evt_free(vals);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    if (total_bytes > 0)
    {
        EVT_VARIANT *out_vars = (EVT_VARIANT *)buffer;
        BYTE *inline_ptr = (BYTE *)(out_vars + count);
        memset(buffer, 0, total_bytes);

        for (i = 0; i < count; i++)
        {
            out_vars[i].Type = vals[i].type;
            if (vals[i].type == EvtVarTypeString && vals[i].str)
            {
                DWORD bytes = (DWORD)((wcslen(vals[i].str) + 1) * sizeof(WCHAR));
                out_vars[i].StringVal = (LPCWSTR)inline_ptr;
                memcpy(inline_ptr, vals[i].str, bytes);
                inline_ptr += bytes;
            }
            else if (vals[i].type == EvtVarTypeGuid && vals[i].guid)
            {
                out_vars[i].GuidVal = (GUID *)inline_ptr;
                memcpy(inline_ptr, vals[i].guid, sizeof(GUID));
                inline_ptr += sizeof(GUID);
            }
            else if (vals[i].type != EvtVarTypeNull)
            {
                out_vars[i].UInt64Val = vals[i].scalar;
            }
        }
    }

    evt_free(vals);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtRender(EVT_HANDLE context, EVT_HANDLE fragment, DWORD flags, DWORD buffer_size,
                      void *buffer, DWORD *buffer_used, DWORD *property_count)
{
    TRACE("(%p, %p, %#lx, %lu, %p, %p, %p)\n", context, fragment, flags,
          buffer_size, buffer, buffer_used, property_count);
    evt_clear_ext_status();

    if (!buffer_used || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (flags)
    {
    case EvtRenderEventValues:
    {
        struct evt_render_ctx_obj *ctx;
        struct evt_event_obj *ev;
        BOOL ok;

        if (!context)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        ctx = (struct evt_render_ctx_obj *)evt_lookup(context, EVT_HANDLE_RENDER_CONTEXT);
        if (!ctx)
        {
            SetLastError(ERROR_INVALID_HANDLE);
            return FALSE;
        }
        ev = (struct evt_event_obj *)evt_lookup(fragment, EVT_HANDLE_EVENT);
        if (!ev)
        {
            evt_release_obj(&ctx->hdr);
            SetLastError(ERROR_INVALID_HANDLE);
            return FALSE;
        }
        ok = render_event_values(ctx, &ev->rec, buffer_size, buffer, buffer_used, property_count);
        evt_release_obj(&ev->hdr);
        evt_release_obj(&ctx->hdr);
        return ok;
    }

    case EvtRenderEventXml:
    {
        struct evt_event_obj *ev;
        WCHAR *xml;
        SIZE_T bytes_sz;
        DWORD bytes;

        if (context != NULL)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        ev = (struct evt_event_obj *)evt_lookup(fragment, EVT_HANDLE_EVENT);
        if (!ev)
        {
            SetLastError(ERROR_INVALID_HANDLE);
            return FALSE;
        }
        xml = format_event_xml(&ev->rec);
        evt_release_obj(&ev->hdr);
        if (!xml)
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        {
            SIZE_T slen = wcslen(xml);
            if (slen >= (SIZE_T)MAXDWORD / sizeof(WCHAR))
            {
                evt_free(xml);
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
            bytes_sz = (slen + 1) * sizeof(WCHAR);
        }
        bytes = (DWORD)bytes_sz;
        *buffer_used = bytes;
        if (property_count)
            *property_count = 1;
        if (buffer_size < bytes)
        {
            evt_free(xml);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        memcpy(buffer, xml, bytes);
        evt_free(xml);
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    }

    case EvtRenderBookmark:
    {
        struct evt_bookmark_obj *bm;
        const WCHAR *xml;
        SIZE_T bytes_sz;
        DWORD bytes;

        if (context != NULL)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        bm = (struct evt_bookmark_obj *)evt_lookup(fragment, EVT_HANDLE_BOOKMARK);
        if (!bm)
        {
            SetLastError(ERROR_INVALID_HANDLE);
            return FALSE;
        }
        EnterCriticalSection(&bm->hdr.lock);
        xml = render_bookmark_xml_locked(bm);
        if (!xml)
        {
            LeaveCriticalSection(&bm->hdr.lock);
            evt_release_obj(&bm->hdr);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        {
            SIZE_T slen = wcslen(xml);
            if (slen >= (SIZE_T)MAXDWORD / sizeof(WCHAR))
            {
                LeaveCriticalSection(&bm->hdr.lock);
                evt_release_obj(&bm->hdr);
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
            bytes_sz = (slen + 1) * sizeof(WCHAR);
        }
        bytes = (DWORD)bytes_sz;
        *buffer_used = bytes;
        if (buffer_size < bytes)
        {
            LeaveCriticalSection(&bm->hdr.lock);
            evt_release_obj(&bm->hdr);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        if (property_count)
            *property_count = 1;
        memcpy(buffer, xml, bytes);
        LeaveCriticalSection(&bm->hdr.lock);
        evt_release_obj(&bm->hdr);
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    }

    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
}

static const WCHAR *std_level_name(UINT32 level)
{
    switch (level)
    {
    case 1: return L"Critical";
    case 2: return L"Error";
    case 3: return L"Warning";
    case 4: return L"Information";
    case 5: return L"Verbose";
    default: return L"";
    }
}

BOOL WINAPI EvtFormatMessage(EVT_HANDLE publisher_metadata, EVT_HANDLE event, DWORD message_id,
                             DWORD value_count, PEVT_VARIANT values, DWORD flags,
                             DWORD buffer_size, LPWSTR buffer, PDWORD buffer_used)
{
    struct evt_publisher_meta_obj *pub = NULL;
    struct evt_event_obj *ev = NULL;
    WCHAR *allocated = NULL;
    const WCHAR *out_str = NULL;
    DWORD needed;

    TRACE("(%p, %p, %#lx, %lu, %p, %#lx, %lu, %p, %p)\n", publisher_metadata, event,
          message_id, value_count, values, flags, buffer_size, buffer, buffer_used);
    evt_clear_ext_status();

    if (flags < EvtFormatMessageEvent || flags > EvtFormatMessageXml)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if ((!buffer && !buffer_used) || (buffer_size != 0 && !buffer))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (flags == EvtFormatMessageId)
    {
        if (message_id != 0xffffffffu && event != NULL)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        if (event != NULL)
        {
            ev = (struct evt_event_obj *)evt_lookup(event, EVT_HANDLE_EVENT);
            if (!ev)
            {
                SetLastError(ERROR_INVALID_HANDLE);
                return FALSE;
            }
        }
    }
    else
    {
        if (event == NULL)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        ev = (struct evt_event_obj *)evt_lookup(event, EVT_HANDLE_EVENT);
        if (!ev)
        {
            SetLastError(ERROR_INVALID_HANDLE);
            return FALSE;
        }
    }

    if (publisher_metadata != NULL)
    {
        pub = (struct evt_publisher_meta_obj *)evt_lookup(publisher_metadata, EVT_HANDLE_PUBLISHER_METADATA);
        if (!pub)
        {
            if (ev) evt_release_obj(&ev->hdr);
            SetLastError(ERROR_INVALID_HANDLE);
            return FALSE;
        }
    }

    switch (flags)
    {
    case EvtFormatMessageXml:
        allocated = format_event_xml(&ev->rec);
        out_str = allocated;
        break;
    case EvtFormatMessageLevel:
        out_str = std_level_name(ev->rec.level);
        break;
    case EvtFormatMessageOpcode:
        out_str = (ev->rec.opcode == 0) ? L"Info" : L"";
        break;
    case EvtFormatMessageTask:
        out_str = L"";
        break;
    case EvtFormatMessageKeyword:
        out_str = L"";
        break;
    case EvtFormatMessageChannel:
        out_str = ev->rec.channel ? ev->rec.channel : L"";
        break;
    case EvtFormatMessageProvider:
        out_str = ev->rec.provider_name ? ev->rec.provider_name : (pub ? pub->publisher_id : L"");
        break;
    case EvtFormatMessageEvent:
    case EvtFormatMessageId:
    {
        DWORD msg_id = (flags == EvtFormatMessageId) ? message_id : ev->rec.event_id;
        HMODULE hmod = NULL;
        WCHAR *fmt_buf = NULL;

        if (pub && pub->message_file && pub->message_file[0])
        {
            DWORD exp_len = ExpandEnvironmentStringsW(pub->message_file, NULL, 0);
            if (exp_len > 0 && (SIZE_T)exp_len <= SIZE_MAX / sizeof(WCHAR))
            {
                WCHAR *expanded = evt_alloc((SIZE_T)exp_len * sizeof(WCHAR));
                if (expanded)
                {
                    DWORD exp_len2 = ExpandEnvironmentStringsW(pub->message_file, expanded, exp_len);
                    if (exp_len2 > 0 && exp_len2 <= exp_len)
                        hmod = LoadLibraryExW(expanded, NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
                    evt_free(expanded);
                }
            }
        }
        if (hmod)
        {
            DWORD len = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_HMODULE |
                                       FORMAT_MESSAGE_IGNORE_INSERTS,
                                       hmod, msg_id, pub ? pub->locale : 0,
                                       (LPWSTR)&fmt_buf, 0, NULL);
            FreeLibrary(hmod);
            if (len > 0 && fmt_buf)
            {
                allocated = evt_strdup(fmt_buf);
                LocalFree(fmt_buf);
                out_str = allocated;
            }
        }
        if (!out_str)
        {
            if (pub) evt_release_obj(&pub->hdr);
            if (ev) evt_release_obj(&ev->hdr);
            SetLastError(flags == EvtFormatMessageId ? ERROR_EVT_MESSAGE_ID_NOT_FOUND : ERROR_EVT_MESSAGE_NOT_FOUND);
            return FALSE;
        }
        break;
    }
    }

    if (!out_str)
    {
        evt_free(allocated);
        if (pub) evt_release_obj(&pub->hdr);
        if (ev) evt_release_obj(&ev->hdr);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    {
        SIZE_T slen = wcslen(out_str);
        if (slen >= (SIZE_T)MAXDWORD)
        {
            evt_free(allocated);
            if (pub) evt_release_obj(&pub->hdr);
            if (ev) evt_release_obj(&ev->hdr);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        needed = (DWORD)(slen + 1); /* WCHARs including NUL */
    }
    if (buffer_used)
        *buffer_used = needed;
    if (buffer_size < needed)
    {
        evt_free(allocated);
        if (pub) evt_release_obj(&pub->hdr);
        if (ev) evt_release_obj(&ev->hdr);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memcpy(buffer, out_str, needed * sizeof(WCHAR));
    evt_free(allocated);
    if (pub) evt_release_obj(&pub->hdr);
    if (ev) evt_release_obj(&ev->hdr);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

EVT_HANDLE WINAPI EvtSubscribe(EVT_HANDLE session, HANDLE signal_event, LPCWSTR channel_path,
                               LPCWSTR query, EVT_HANDLE bookmark, PVOID context,
                               EVT_SUBSCRIBE_CALLBACK callback, DWORD flags)
{
    DWORD origin = flags & EvtSubscribeOriginMask;
    struct evt_bookmark_obj *bm = NULL;
    struct evt_query_obj *sub;
    struct evt_event_record *recs = NULL;
    DWORD count = 0, i;
    UINT32 status_code = ERROR_SUCCESS;
    EVT_HANDLE h;

    TRACE("(%p, %p, %s, %s, %p, %p, %p, %#lx)\n", session, signal_event, debugstr_w(channel_path),
          debugstr_w(query), bookmark, context, callback, flags);
    evt_clear_ext_status();

    if (flags == 0 || (flags & ~0x11003u) != 0 || origin == 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    /* Pull vs Push exclusivity */
    if ((signal_event == NULL && callback == NULL) || (signal_event != NULL && callback != NULL))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    /* Bookmark exclusivity */
    if (origin == EvtSubscribeStartAfterBookmark)
    {
        if (!bookmark)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return NULL;
        }
        bm = (struct evt_bookmark_obj *)evt_lookup(bookmark, EVT_HANDLE_BOOKMARK);
        if (!bm)
        {
            SetLastError(ERROR_INVALID_HANDLE);
            return NULL;
        }
    }
    else if (bookmark != NULL)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    if (!evt_validate_session(session))
    {
        if (bm) evt_release_obj(&bm->hdr);
        return NULL;
    }

    if (!query)
        query = L"*";

    if (channel_path && channel_path[0])
    {
        if (!channel_exists(channel_path))
        {
            if (!(flags & EvtSubscribeTolerateQueryErrors))
            {
                if (bm) evt_release_obj(&bm->hdr);
                SetLastError(ERROR_EVT_CHANNEL_NOT_FOUND);
                return NULL;
            }
            status_code = ERROR_EVT_CHANNEL_NOT_FOUND;
        }
        else if (origin == EvtSubscribeStartAtOldestRecord || origin == EvtSubscribeStartAfterBookmark)
        {
            BOOL has_bm_cutoff = FALSE;
            UINT64 bm_cutoff = 0;
            BOOL oom = FALSE;

            if (bm)
            {
                DWORD j;
                EnterCriticalSection(&bm->hdr.lock);
                for (j = 0; j < bm->count; j++)
                {
                    if (bm->entries[j].channel && !_wcsicmp(bm->entries[j].channel, channel_path))
                    {
                        has_bm_cutoff = TRUE;
                        bm_cutoff = bm->entries[j].record_id;
                        break;
                    }
                }
                LeaveCriticalSection(&bm->hdr.lock);
            }

            EnterCriticalSection(&evt_cs);
            {
                struct evt_channel_store *st = find_or_create_channel_store_locked(channel_path, FALSE);
                if (st && st->count > 0)
                {
                    recs = evt_alloc(st->count * sizeof(*recs));
                    if (!recs)
                    {
                        oom = TRUE;
                    }
                    else
                    {
                        for (i = 0; i < st->count; i++)
                        {
                            if (has_bm_cutoff && st->records[i].record_id <= bm_cutoff)
                                continue;
                            if (!clone_event_record(&st->records[i], &recs[count]))
                            {
                                oom = TRUE;
                                break;
                            }
                            count++;
                        }
                    }
                }
            }
            LeaveCriticalSection(&evt_cs);

            if (oom)
            {
                if (bm) evt_release_obj(&bm->hdr);
                for (i = 0; i < count; i++) free_event_record_contents(&recs[i]);
                evt_free(recs);
                SetLastError(ERROR_OUTOFMEMORY);
                return NULL;
            }
        }
    }

    if (bm)
        evt_release_obj(&bm->hdr);

    sub = evt_alloc(sizeof(*sub));
    if (!sub)
    {
        for (i = 0; i < count; i++) free_event_record_contents(&recs[i]);
        evt_free(recs);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    sub->hdr.type = signal_event ? EVT_HANDLE_SUBSCRIPTION_PULL : EVT_HANDLE_SUBSCRIPTION_PUSH;
    sub->hdr.destroy = destroy_query;
    sub->records = recs;
    sub->count = count;
    sub->cursor = 0;
    sub->signal_event = signal_event;
    sub->callback = callback;
    sub->callback_ctx = context;
    sub->query_names = evt_alloc(sizeof(WCHAR *));
    sub->query_statuses = evt_alloc(sizeof(UINT32));
    if (!sub->query_names || !sub->query_statuses ||
        !(sub->query_names[0] = evt_strdup(channel_path ? channel_path : L"")))
    {
        destroy_query(&sub->hdr);
        evt_free(sub);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    sub->query_name_count = 1;
    sub->query_statuses[0] = status_code;

    h = evt_alloc_handle(&sub->hdr);
    if (!h)
        return NULL;

    if (signal_event && count > 0)
    {
        SetEvent(signal_event);
    }
    else if (callback && count > 0)
    {
        for (i = 0; i < count; i++)
        {
            struct evt_event_obj *ev = evt_alloc(sizeof(*ev));
            EVT_HANDLE ev_h;
            if (!ev) break;
            ev->hdr.type = EVT_HANDLE_EVENT;
            ev->hdr.destroy = destroy_event;
            clone_event_record(&sub->records[i], &ev->rec);
            ev_h = evt_alloc_handle(&ev->hdr);
            if (ev_h)
            {
                callback(EvtSubscribeActionDeliver, context, ev_h);
                EvtClose(ev_h);
            }
        }
    }

    SetLastError(ERROR_SUCCESS);
    return h;
}

/* =========================================================================
 * Internal Event Log Helpers (EvtInt*)
 * ========================================================================= */

BOOL WINAPI EvtIntAssertConfig(EVT_HANDLE session, LPCWSTR path, DWORD flags)
{
    TRACE("(%p, %s, %#lx)\n", session, debugstr_w(path), flags);

    evt_clear_ext_status();
    if ((flags & ~1u) || !path || !path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!evt_validate_session(session))
        return FALSE;

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtIntRetractConfig(EVT_HANDLE session, LPCWSTR path, DWORD flags)
{
    TRACE("(%p, %s, %#lx)\n", session, debugstr_w(path), flags);

    evt_clear_ext_status();
    if ((flags & ~1u) || !path || !path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!evt_validate_session(session))
        return FALSE;

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtIntSysprepCleanup(void)
{
    TRACE("()\n");
    evt_clear_ext_status();
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtIntGetClassicLogDisplayName(EVT_HANDLE session, LPCWSTR channel_name, LCID locale,
                                           DWORD flags, DWORD buffer_size, LPWSTR buffer,
                                           PDWORD buffer_used)
{
    SIZE_T needed;

    TRACE("(%p, %s, %#lx, %#lx, %lu, %p, %p)\n",
          session, debugstr_w(channel_name), locale, flags, buffer_size, buffer, buffer_used);

    evt_clear_ext_status();
    if (!channel_name || !channel_name[0] || !buffer_used || flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!evt_validate_session(session))
        return FALSE;

    needed = wcslen(channel_name) + 1;
    *buffer_used = (DWORD)needed;
    if (buffer_size < needed || !buffer)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memcpy(buffer, channel_name, needed * sizeof(WCHAR));
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

EVT_HANDLE WINAPI EvtIntCreateLocalLogfile(LPCWSTR path, DWORD flags)
{
    WCHAR *full_path;
    HANDLE file;

    TRACE("(%s, %#lx)\n", debugstr_w(path), flags);

    evt_clear_ext_status();
    if (flags || !path || !path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    full_path = evt_full_path(path);
    if (!full_path)
        return NULL;

    file = CreateFileW(full_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                       NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        evt_free(full_path);
        return NULL;
    }
    CloseHandle(file);
    evt_free(full_path);

    return EvtOpenLog(NULL, path, EvtOpenFilePath);
}

BOOL WINAPI EvtIntWriteXmlEventToLocalLogfile(EVT_HANDLE log, LPCWSTR xml, DWORD flags)
{
    struct evt_object *obj;

    TRACE("(%p, %s, %#lx)\n", log, debugstr_w(xml), flags);

    evt_clear_ext_status();
    if (!log || !xml || !xml[0] || flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    obj = evt_lookup(log, EVT_HANDLE_LOG);
    if (!obj)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    evt_release_obj(obj);

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI EvtIntCreateBinXMLFromCustomXML(LPCWSTR xml, DWORD xml_len, DWORD flags,
                                            PDWORD buffer_used, DWORD buffer_size, PVOID buffer,
                                            PDWORD err_code, PDWORD err_line)
{
    TRACE("(%s, %lu, %#lx, %p, %lu, %p, %p, %p)\n",
          debugstr_w(xml), xml_len, flags, buffer_used, buffer_size, buffer, err_code, err_line);

    evt_clear_ext_status();
    if (err_code) *err_code = 0;
    if (err_line) *err_line = 0;
    if (!xml || !buffer_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *buffer_used = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI EvtIntRenderResourceEventTemplate(LPCWSTR xml, DWORD flags, DWORD buffer_size,
                                              LPWSTR buffer, PDWORD buffer_used,
                                              PDWORD err_code, PDWORD err_pos, PVOID reserved)
{
    SIZE_T needed;

    TRACE("(%s, %#lx, %lu, %p, %p, %p, %p, %p)\n",
          debugstr_w(xml), flags, buffer_size, buffer, buffer_used, err_code, err_pos, reserved);

    evt_clear_ext_status();
    if (err_code) *err_code = 0;
    if (err_pos) *err_pos = 0;
    if (!xml || !buffer_used)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    needed = wcslen(xml) + 1;
    *buffer_used = (DWORD)needed;
    if (buffer_size < needed || !buffer)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    memcpy(buffer, xml, needed * sizeof(WCHAR));
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

ULONG WINAPI EvtIntReportEventAndSourceAsync(HANDLE handle, LPCWSTR source, WORD type,
                                             WORD category, DWORD event_id, PSID user_sid,
                                             WORD num_strings, DWORD data_size,
                                             LPCWSTR *strings, PVOID raw_data, PDWORD task_id)
{
    TRACE("(%p, %s, %u, %u, %lu, %p, %u, %lu, %p, %p, %p)\n",
          handle, debugstr_w(source), type, category, event_id, user_sid,
          num_strings, data_size, strings, raw_data, task_id);

    if (!source || (num_strings && !strings) || (data_size && !raw_data))
        return ERROR_INVALID_PARAMETER;
    if (task_id)
        *task_id = 0;
    return ERROR_SUCCESS;
}

ULONG WINAPI EvtIntReportAuthzEventAndSourceAsync(HANDLE handle, LPCWSTR source, WORD type,
                                                  WORD category, DWORD event_id, PSID user_sid,
                                                  WORD num_strings, DWORD data_size,
                                                  LPCWSTR *strings, PVOID raw_data, PDWORD task_id)
{
    TRACE("(%p, %s, %u, %u, %lu, %p, %u, %lu, %p, %p, %p)\n",
          handle, debugstr_w(source), type, category, event_id, user_sid,
          num_strings, data_size, strings, raw_data, task_id);

    if (!source || (num_strings && !strings) || (data_size && !raw_data))
        return ERROR_INVALID_PARAMETER;
    if (task_id)
        *task_id = 0;
    return ERROR_SUCCESS;
}
