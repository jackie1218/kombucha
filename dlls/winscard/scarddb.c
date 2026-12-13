/*
 * Smart Card database, reader/group management, card location, and cache APIs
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

#include <stdlib.h>
#include <string.h>
#include "winscard_private.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(winscard);

static CRITICAL_SECTION scard_db_cs;
static CRITICAL_SECTION_DEBUG scard_db_cs_debug =
{
    0, 0, &scard_db_cs,
    { &scard_db_cs_debug.ProcessLocksList, &scard_db_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": scard_db_cs") }
};
static CRITICAL_SECTION scard_db_cs = { &scard_db_cs_debug, -1, 0, 0, 0, 0 };

struct scard_provider_entry
{
    struct list entry;
    DWORD id;
    WCHAR *name;
};

struct scard_card_entry
{
    struct list entry;
    WCHAR *name;
    BOOL has_primary_provider;
    GUID primary_provider;
    GUID *interfaces;
    DWORD interface_count;
    BYTE atr[36];
    BYTE mask[36];
    DWORD atr_len;
    struct list providers; /* struct scard_provider_entry */
};

struct scard_reader_entry
{
    struct list entry;
    WCHAR *name;
    WCHAR *device_name;
    WCHAR *device_instance_id;
    DWORD device_type_id;
};

struct scard_group_member
{
    struct list entry;
    WCHAR *reader_name;
};

struct scard_group_entry
{
    struct list entry;
    WCHAR *name;
    struct list readers; /* struct scard_group_member */
};

struct scard_cache_entry
{
    struct list entry;
    UUID card_id;
    WCHAR *lookup_name;
    DWORD freshness;
    BYTE *data;
    DWORD data_len;
};

static struct list scard_cards = LIST_INIT(scard_cards);
static struct list scard_readers = LIST_INIT(scard_readers);
static struct list scard_groups = LIST_INIT(scard_groups);
static struct list scard_cache = LIST_INIT(scard_cache);

static WCHAR *dup_wstr(const WCHAR *s)
{
    SIZE_T size;
    WCHAR *copy;

    if (!s) return NULL;
    size = (wcslen(s) + 1) * sizeof(WCHAR);
    copy = malloc(size);
    if (copy) memcpy(copy, s, size);
    return copy;
}

static WCHAR *ansi_to_wstr(const char *s)
{
    int len;
    WCHAR *out;

    if (!s) return NULL;
    len = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
    if (len <= 0) return NULL;
    out = malloc((SIZE_T)len * sizeof(WCHAR));
    if (!out) return NULL;
    MultiByteToWideChar(CP_ACP, 0, s, -1, out, len);
    return out;
}

static WCHAR *multisz_ansi_to_wstr(const char *msz)
{
    const char *p = msz;
    SIZE_T total_wchars = 0;
    WCHAR *out, *dst;

    if (!msz) return NULL;
    while (*p)
    {
        int wlen = MultiByteToWideChar(CP_ACP, 0, p, -1, NULL, 0);
        if (wlen <= 0) return NULL;
        total_wchars += (SIZE_T)wlen;
        p += strlen(p) + 1;
    }
    total_wchars++; /* final double null */

    out = malloc(total_wchars * sizeof(WCHAR));
    if (!out) return NULL;

    dst = out;
    p = msz;
    while (*p)
    {
        int wlen = MultiByteToWideChar(CP_ACP, 0, p, -1, dst, (int)(total_wchars - (SIZE_T)(dst - out)));
        if (wlen <= 0)
        {
            free(out);
            return NULL;
        }
        dst += wlen;
        p += strlen(p) + 1;
    }
    *dst = 0;
    return out;
}

static LONG output_wstr(const WCHAR *src, LPWSTR dst, LPDWORD pcch)
{
    DWORD needed;
    WCHAR *buf;

    if (!pcch) return SCARD_E_INVALID_PARAMETER;
    needed = (DWORD)wcslen(src) + 1;

    if (*pcch == SCARD_AUTOALLOCATE)
    {
        if (!dst) return SCARD_E_INVALID_PARAMETER;
        buf = malloc(needed * sizeof(WCHAR));
        if (!buf) return SCARD_E_NO_MEMORY;
        memcpy(buf, src, needed * sizeof(WCHAR));
        *(WCHAR **)dst = buf;
        *pcch = needed;
        return SCARD_S_SUCCESS;
    }
    if (!dst)
    {
        *pcch = needed;
        return SCARD_S_SUCCESS;
    }
    if (*pcch < needed)
    {
        *pcch = needed;
        return SCARD_E_INSUFFICIENT_BUFFER;
    }
    memcpy(dst, src, needed * sizeof(WCHAR));
    *pcch = needed;
    return SCARD_S_SUCCESS;
}

static LONG output_astr_from_wstr(const WCHAR *src, LPSTR dst, LPDWORD pcch)
{
    int len;
    DWORD needed;
    char *buf;

    if (!pcch) return SCARD_E_INVALID_PARAMETER;
    len = WideCharToMultiByte(CP_ACP, 0, src, -1, NULL, 0, NULL, NULL);
    if (len <= 0) return SCARD_F_INTERNAL_ERROR;
    needed = (DWORD)len;

    if (*pcch == SCARD_AUTOALLOCATE)
    {
        if (!dst) return SCARD_E_INVALID_PARAMETER;
        buf = malloc(needed);
        if (!buf) return SCARD_E_NO_MEMORY;
        WideCharToMultiByte(CP_ACP, 0, src, -1, buf, len, NULL, NULL);
        *(char **)dst = buf;
        *pcch = needed;
        return SCARD_S_SUCCESS;
    }
    if (!dst)
    {
        *pcch = needed;
        return SCARD_S_SUCCESS;
    }
    if (*pcch < needed)
    {
        *pcch = needed;
        return SCARD_E_INSUFFICIENT_BUFFER;
    }
    WideCharToMultiByte(CP_ACP, 0, src, -1, dst, len, NULL, NULL);
    *pcch = needed;
    return SCARD_S_SUCCESS;
}

static LONG output_multisz_w(const WCHAR *src, DWORD src_chars, LPWSTR dst, LPDWORD pcch)
{
    WCHAR *buf;

    if (!pcch) return SCARD_E_INVALID_PARAMETER;
    if (*pcch == SCARD_AUTOALLOCATE)
    {
        if (!dst) return SCARD_E_INVALID_PARAMETER;
        buf = malloc(src_chars * sizeof(WCHAR));
        if (!buf) return SCARD_E_NO_MEMORY;
        memcpy(buf, src, src_chars * sizeof(WCHAR));
        *(WCHAR **)dst = buf;
        *pcch = src_chars;
        return SCARD_S_SUCCESS;
    }
    if (!dst)
    {
        *pcch = src_chars;
        return SCARD_S_SUCCESS;
    }
    if (*pcch < src_chars)
    {
        *pcch = src_chars;
        return SCARD_E_INSUFFICIENT_BUFFER;
    }
    memcpy(dst, src, src_chars * sizeof(WCHAR));
    *pcch = src_chars;
    return SCARD_S_SUCCESS;
}

static LONG output_multisz_a_from_w(const WCHAR *src_w, LPSTR dst, LPDWORD pcch)
{
    const WCHAR *p = src_w;
    DWORD total = 0;
    char *buf, *out;

    if (!pcch) return SCARD_E_INVALID_PARAMETER;

    while (*p)
    {
        int len = WideCharToMultiByte(CP_ACP, 0, p, -1, NULL, 0, NULL, NULL);
        if (len <= 0) return SCARD_F_INTERNAL_ERROR;
        total += (DWORD)len;
        p += wcslen(p) + 1;
    }
    total++; /* trailing double null */

    if (*pcch == SCARD_AUTOALLOCATE)
    {
        if (!dst) return SCARD_E_INVALID_PARAMETER;
        buf = malloc(total);
        if (!buf) return SCARD_E_NO_MEMORY;
    }
    else
    {
        if (!dst)
        {
            *pcch = total;
            return SCARD_S_SUCCESS;
        }
        if (*pcch < total)
        {
            *pcch = total;
            return SCARD_E_INSUFFICIENT_BUFFER;
        }
        buf = dst;
    }

    out = buf;
    p = src_w;
    while (*p)
    {
        int len = WideCharToMultiByte(CP_ACP, 0, p, -1, out, (int)(total - (DWORD)(out - buf)), NULL, NULL);
        if (len <= 0)
        {
            if (buf != dst) free(buf);
            return SCARD_F_INTERNAL_ERROR;
        }
        out += len;
        p += wcslen(p) + 1;
    }
    *out = 0;

    if (buf != dst)
        *(char **)dst = buf;
    *pcch = total;
    return SCARD_S_SUCCESS;
}

static LONG validate_optional_context(SCARDCONTEXT context)
{
    if (!context) return SCARD_S_SUCCESS;
    return scard_is_context_valid(context) ? SCARD_S_SUCCESS : ERROR_INVALID_HANDLE;
}

static struct scard_card_entry *find_card_locked(const WCHAR *name)
{
    struct scard_card_entry *c;

    LIST_FOR_EACH_ENTRY(c, &scard_cards, struct scard_card_entry, entry)
    {
        if (!_wcsicmp(c->name, name))
            return c;
    }
    return NULL;
}

static void free_card_entry(struct scard_card_entry *c)
{
    struct scard_provider_entry *p, *next;

    if (!c) return;
    LIST_FOR_EACH_ENTRY_SAFE(p, next, &c->providers, struct scard_provider_entry, entry)
    {
        list_remove(&p->entry);
        free(p->name);
        free(p);
    }
    free(c->name);
    free(c->interfaces);
    free(c);
}

static struct scard_reader_entry *find_reader_locked(const WCHAR *name)
{
    struct scard_reader_entry *r;

    LIST_FOR_EACH_ENTRY(r, &scard_readers, struct scard_reader_entry, entry)
    {
        if (!_wcsicmp(r->name, name))
            return r;
    }
    return NULL;
}

static void free_reader_entry(struct scard_reader_entry *r)
{
    if (!r) return;
    free(r->name);
    free(r->device_name);
    free(r->device_instance_id);
    free(r);
}

static struct scard_group_entry *find_group_locked(const WCHAR *name)
{
    struct scard_group_entry *g;

    LIST_FOR_EACH_ENTRY(g, &scard_groups, struct scard_group_entry, entry)
    {
        if (!_wcsicmp(g->name, name))
            return g;
    }
    return NULL;
}

static void free_group_entry(struct scard_group_entry *g)
{
    struct scard_group_member *m, *next;

    if (!g) return;
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &g->readers, struct scard_group_member, entry)
    {
        list_remove(&m->entry);
        free(m->reader_name);
        free(m);
    }
    free(g->name);
    free(g);
}

static struct scard_group_entry *ensure_group_locked(const WCHAR *name)
{
    struct scard_group_entry *g = find_group_locked(name);
    if (g) return g;

    g = calloc(1, sizeof(*g));
    if (!g) return NULL;
    list_init(&g->readers);
    g->name = dup_wstr(name);
    if (!g->name)
    {
        free(g);
        return NULL;
    }
    list_add_tail(&scard_groups, &g->entry);
    return g;
}

static BOOL atr_matches(const BYTE *atr, DWORD atr_len, const BYTE *pattern, const BYTE *mask, DWORD pat_len)
{
    DWORD i;

    if (!atr || !pat_len) return FALSE;
    if (atr_len != pat_len) return FALSE;
    for (i = 0; i < pat_len; i++)
    {
        BYTE m = mask ? mask[i] : 0xFF;
        if ((atr[i] & m) != (pattern[i] & m))
            return FALSE;
    }
    return TRUE;
}

static BOOL is_reader_active_in_context(SCARDCONTEXT context, const WCHAR *reader_name)
{
    WCHAR *readers = NULL;
    DWORD len = SCARD_AUTOALLOCATE;
    const WCHAR *p;
    BOOL found = FALSE;

    if (!context || !reader_name) return FALSE;
    if (SCardListReadersW(context, NULL, (WCHAR *)&readers, &len) != SCARD_S_SUCCESS || !readers)
        return FALSE;

    p = readers;
    while (*p)
    {
        if (!_wcsicmp(p, reader_name))
        {
            found = TRUE;
            break;
        }
        p += wcslen(p) + 1;
    }
    SCardFreeMemory(context, readers);
    return found;
}

static WCHAR *make_synthetic_instance_id(const WCHAR *reader_name)
{
    static const WCHAR prefix[] = L"USB\\VID_0000&PID_0000\\";
    SIZE_T plen = wcslen(prefix), rlen = wcslen(reader_name);
    WCHAR *out = malloc((plen + rlen + 1) * sizeof(WCHAR));
    SIZE_T i;

    if (!out) return NULL;
    memcpy(out, prefix, plen * sizeof(WCHAR));
    for (i = 0; i < rlen; i++)
    {
        WCHAR ch = reader_name[i];
        out[plen + i] = (ch == '\\' || ch == '/') ? '_' : ch;
    }
    out[plen + rlen] = 0;
    return out;
}

void scard_db_cleanup(void)
{
    struct scard_card_entry *c, *c_next;
    struct scard_reader_entry *r, *r_next;
    struct scard_group_entry *g, *g_next;
    struct scard_cache_entry *e, *e_next;

    EnterCriticalSection(&scard_db_cs);
    LIST_FOR_EACH_ENTRY_SAFE(c, c_next, &scard_cards, struct scard_card_entry, entry)
    {
        list_remove(&c->entry);
        free_card_entry(c);
    }
    LIST_FOR_EACH_ENTRY_SAFE(r, r_next, &scard_readers, struct scard_reader_entry, entry)
    {
        list_remove(&r->entry);
        free_reader_entry(r);
    }
    LIST_FOR_EACH_ENTRY_SAFE(g, g_next, &scard_groups, struct scard_group_entry, entry)
    {
        list_remove(&g->entry);
        free_group_entry(g);
    }
    LIST_FOR_EACH_ENTRY_SAFE(e, e_next, &scard_cache, struct scard_cache_entry, entry)
    {
        list_remove(&e->entry);
        free(e->lookup_name);
        free(e->data);
        free(e);
    }
    LeaveCriticalSection(&scard_db_cs);
}

/* ==================== Reader & Group Database APIs ==================== */

LONG WINAPI SCardIntroduceReaderGroupW(SCARDCONTEXT context, LPCWSTR group_name)
{
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_w(group_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!group_name || !*group_name) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    ret = ensure_group_locked(group_name) ? SCARD_S_SUCCESS : SCARD_E_NO_MEMORY;
    LeaveCriticalSection(&scard_db_cs);
    return ret;
}

LONG WINAPI SCardIntroduceReaderGroupA(SCARDCONTEXT context, LPCSTR group_name)
{
    WCHAR *group_w;
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_a(group_name));

    if (!group_name) return SCARD_E_INVALID_PARAMETER;
    if (!(group_w = ansi_to_wstr(group_name))) return SCARD_E_NO_MEMORY;
    ret = SCardIntroduceReaderGroupW(context, group_w);
    free(group_w);
    return ret;
}

LONG WINAPI SCardForgetReaderGroupW(SCARDCONTEXT context, LPCWSTR group_name)
{
    struct scard_group_entry *g;
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_w(group_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!group_name || !*group_name) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    g = find_group_locked(group_name);
    if (g)
    {
        list_remove(&g->entry);
        free_group_entry(g);
    }
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardForgetReaderGroupA(SCARDCONTEXT context, LPCSTR group_name)
{
    WCHAR *group_w;
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_a(group_name));

    if (!group_name) return SCARD_E_INVALID_PARAMETER;
    if (!(group_w = ansi_to_wstr(group_name))) return SCARD_E_NO_MEMORY;
    ret = SCardForgetReaderGroupW(context, group_w);
    free(group_w);
    return ret;
}

LONG WINAPI SCardIntroduceReaderW(SCARDCONTEXT context, LPCWSTR reader_name, LPCWSTR device_name)
{
    struct scard_reader_entry *r;
    LONG ret;

    TRACE("(%Ix, %s, %s)\n", context, debugstr_w(reader_name), debugstr_w(device_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!reader_name || !*reader_name || !device_name || !*device_name)
        return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    if (find_reader_locked(reader_name))
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_DUPLICATE_READER;
    }

    r = calloc(1, sizeof(*r));
    if (!r)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_NO_MEMORY;
    }
    r->name = dup_wstr(reader_name);
    r->device_name = dup_wstr(device_name);
    r->device_instance_id = make_synthetic_instance_id(device_name);
    r->device_type_id = SCARD_READER_TYPE_USB;
    if (!r->name || !r->device_name || !r->device_instance_id)
    {
        free_reader_entry(r);
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_NO_MEMORY;
    }

    list_add_tail(&scard_readers, &r->entry);
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardIntroduceReaderA(SCARDCONTEXT context, LPCSTR reader_name, LPCSTR device_name)
{
    WCHAR *reader_w, *device_w;
    LONG ret;

    TRACE("(%Ix, %s, %s)\n", context, debugstr_a(reader_name), debugstr_a(device_name));

    if (!reader_name || !device_name) return SCARD_E_INVALID_PARAMETER;
    reader_w = ansi_to_wstr(reader_name);
    device_w = ansi_to_wstr(device_name);
    if (!reader_w || !device_w)
    {
        free(reader_w);
        free(device_w);
        return SCARD_E_NO_MEMORY;
    }
    ret = SCardIntroduceReaderW(context, reader_w, device_w);
    free(reader_w);
    free(device_w);
    return ret;
}

LONG WINAPI SCardForgetReaderW(SCARDCONTEXT context, LPCWSTR reader_name)
{
    struct scard_reader_entry *r;
    struct scard_group_entry *g;
    struct scard_group_member *m, *m_next;
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_w(reader_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!reader_name || !*reader_name) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    r = find_reader_locked(reader_name);
    if (r)
    {
        list_remove(&r->entry);
        free_reader_entry(r);
    }
    LIST_FOR_EACH_ENTRY(g, &scard_groups, struct scard_group_entry, entry)
    {
        LIST_FOR_EACH_ENTRY_SAFE(m, m_next, &g->readers, struct scard_group_member, entry)
        {
            if (!_wcsicmp(m->reader_name, reader_name))
            {
                list_remove(&m->entry);
                free(m->reader_name);
                free(m);
            }
        }
    }
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardForgetReaderA(SCARDCONTEXT context, LPCSTR reader_name)
{
    WCHAR *reader_w;
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_a(reader_name));

    if (!reader_name) return SCARD_E_INVALID_PARAMETER;
    if (!(reader_w = ansi_to_wstr(reader_name))) return SCARD_E_NO_MEMORY;
    ret = SCardForgetReaderW(context, reader_w);
    free(reader_w);
    return ret;
}

LONG WINAPI SCardAddReaderToGroupW(SCARDCONTEXT context, LPCWSTR reader_name, LPCWSTR group_name)
{
    struct scard_group_entry *g;
    struct scard_group_member *m;
    LONG ret;

    TRACE("(%Ix, %s, %s)\n", context, debugstr_w(reader_name), debugstr_w(group_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!reader_name || !*reader_name || !group_name || !*group_name)
        return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    g = ensure_group_locked(group_name);
    if (!g)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_NO_MEMORY;
    }

    LIST_FOR_EACH_ENTRY(m, &g->readers, struct scard_group_member, entry)
    {
        if (!_wcsicmp(m->reader_name, reader_name))
        {
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_S_SUCCESS;
        }
    }

    m = calloc(1, sizeof(*m));
    if (!m || !(m->reader_name = dup_wstr(reader_name)))
    {
        free(m);
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_NO_MEMORY;
    }
    list_add_tail(&g->readers, &m->entry);
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardAddReaderToGroupA(SCARDCONTEXT context, LPCSTR reader_name, LPCSTR group_name)
{
    WCHAR *reader_w, *group_w;
    LONG ret;

    TRACE("(%Ix, %s, %s)\n", context, debugstr_a(reader_name), debugstr_a(group_name));

    if (!reader_name || !group_name) return SCARD_E_INVALID_PARAMETER;
    reader_w = ansi_to_wstr(reader_name);
    group_w = ansi_to_wstr(group_name);
    if (!reader_w || !group_w)
    {
        free(reader_w);
        free(group_w);
        return SCARD_E_NO_MEMORY;
    }
    ret = SCardAddReaderToGroupW(context, reader_w, group_w);
    free(reader_w);
    free(group_w);
    return ret;
}

LONG WINAPI SCardRemoveReaderFromGroupW(SCARDCONTEXT context, LPCWSTR reader_name, LPCWSTR group_name)
{
    struct scard_group_entry *g;
    struct scard_group_member *m, *m_next;
    LONG ret;

    TRACE("(%Ix, %s, %s)\n", context, debugstr_w(reader_name), debugstr_w(group_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!reader_name || !*reader_name || !group_name || !*group_name)
        return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    g = find_group_locked(group_name);
    if (g)
    {
        LIST_FOR_EACH_ENTRY_SAFE(m, m_next, &g->readers, struct scard_group_member, entry)
        {
            if (!_wcsicmp(m->reader_name, reader_name))
            {
                list_remove(&m->entry);
                free(m->reader_name);
                free(m);
            }
        }
    }
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardRemoveReaderFromGroupA(SCARDCONTEXT context, LPCSTR reader_name, LPCSTR group_name)
{
    WCHAR *reader_w, *group_w;
    LONG ret;

    TRACE("(%Ix, %s, %s)\n", context, debugstr_a(reader_name), debugstr_a(group_name));

    if (!reader_name || !group_name) return SCARD_E_INVALID_PARAMETER;
    reader_w = ansi_to_wstr(reader_name);
    group_w = ansi_to_wstr(group_name);
    if (!reader_w || !group_w)
    {
        free(reader_w);
        free(group_w);
        return SCARD_E_NO_MEMORY;
    }
    ret = SCardRemoveReaderFromGroupW(context, reader_w, group_w);
    free(reader_w);
    free(group_w);
    return ret;
}

/* ==================== Card Type & Provider Database APIs ==================== */

LONG WINAPI SCardIntroduceCardTypeW(SCARDCONTEXT context, LPCWSTR card_name,
                                    LPCGUID primary_provider, LPCGUID interfaces,
                                    DWORD interface_count, LPCBYTE atr,
                                    LPCBYTE atr_mask, DWORD atr_len)
{
    struct scard_card_entry *c;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p, %lu, %p, %p, %lu)\n", context, debugstr_w(card_name),
          primary_provider, interfaces, interface_count, atr, atr_mask, atr_len);

    if ((ret = validate_optional_context(context))) return ret;
    if (!card_name || !*card_name) return SCARD_E_INVALID_PARAMETER;
    if (atr_len > sizeof(c->atr)) return SCARD_E_INVALID_ATR;
    if (atr_len && !atr) return SCARD_E_INVALID_PARAMETER;
    if (interface_count && !interfaces) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    c = find_card_locked(card_name);
    if (!c)
    {
        c = calloc(1, sizeof(*c));
        if (!c || !(c->name = dup_wstr(card_name)))
        {
            free(c);
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_E_NO_MEMORY;
        }
        list_init(&c->providers);
        list_add_tail(&scard_cards, &c->entry);
    }

    if (primary_provider)
    {
        c->has_primary_provider = TRUE;
        c->primary_provider = *primary_provider;
    }
    else
    {
        c->has_primary_provider = FALSE;
        memset(&c->primary_provider, 0, sizeof(c->primary_provider));
    }

    free(c->interfaces);
    c->interfaces = NULL;
    c->interface_count = 0;
    if (interface_count)
    {
        c->interfaces = malloc(interface_count * sizeof(GUID));
        if (!c->interfaces)
        {
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_E_NO_MEMORY;
        }
        memcpy(c->interfaces, interfaces, interface_count * sizeof(GUID));
        c->interface_count = interface_count;
    }

    c->atr_len = atr_len;
    if (atr_len)
    {
        memcpy(c->atr, atr, atr_len);
        if (atr_mask)
            memcpy(c->mask, atr_mask, atr_len);
        else
            memset(c->mask, 0xFF, atr_len);
    }

    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardIntroduceCardTypeA(SCARDCONTEXT context, LPCSTR card_name,
                                    LPCGUID primary_provider, LPCGUID interfaces,
                                    DWORD interface_count, LPCBYTE atr,
                                    LPCBYTE atr_mask, DWORD atr_len)
{
    WCHAR *name_w;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p, %lu, %p, %p, %lu)\n", context, debugstr_a(card_name),
          primary_provider, interfaces, interface_count, atr, atr_mask, atr_len);

    if (!card_name) return SCARD_E_INVALID_PARAMETER;
    if (!(name_w = ansi_to_wstr(card_name))) return SCARD_E_NO_MEMORY;
    ret = SCardIntroduceCardTypeW(context, name_w, primary_provider, interfaces,
                                  interface_count, atr, atr_mask, atr_len);
    free(name_w);
    return ret;
}

LONG WINAPI SCardForgetCardTypeW(SCARDCONTEXT context, LPCWSTR card_name)
{
    struct scard_card_entry *c;
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_w(card_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!card_name || !*card_name) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    c = find_card_locked(card_name);
    if (!c)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_UNKNOWN_CARD;
    }
    list_remove(&c->entry);
    free_card_entry(c);
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardForgetCardTypeA(SCARDCONTEXT context, LPCSTR card_name)
{
    WCHAR *name_w;
    LONG ret;

    TRACE("(%Ix, %s)\n", context, debugstr_a(card_name));

    if (!card_name) return SCARD_E_INVALID_PARAMETER;
    if (!(name_w = ansi_to_wstr(card_name))) return SCARD_E_NO_MEMORY;
    ret = SCardForgetCardTypeW(context, name_w);
    free(name_w);
    return ret;
}

static BOOL card_matches_filter(const struct scard_card_entry *c, LPCBYTE atr,
                                LPCGUID interfaces, DWORD interface_count)
{
    DWORD i, j;

    if (atr)
    {
        if (!c->atr_len) return FALSE;
        for (i = 0; i < c->atr_len; i++)
        {
            if ((atr[i] & c->mask[i]) != (c->atr[i] & c->mask[i]))
                return FALSE;
        }
    }

    if (interface_count && interfaces)
    {
        for (i = 0; i < interface_count; i++)
        {
            BOOL found = FALSE;
            for (j = 0; j < c->interface_count; j++)
            {
                if (!memcmp(&interfaces[i], &c->interfaces[j], sizeof(GUID)))
                {
                    found = TRUE;
                    break;
                }
            }
            if (!found) return FALSE;
        }
    }
    return TRUE;
}

LONG WINAPI SCardListCardsW(SCARDCONTEXT context, LPCBYTE atr, LPCGUID interfaces,
                            DWORD interface_count, LPWSTR cards, LPDWORD cards_len)
{
    struct scard_card_entry *c;
    DWORD total_chars = 1; /* double null */
    WCHAR *buf, *p;
    LONG ret;

    TRACE("(%Ix, %p, %p, %lu, %p, %p)\n", context, atr, interfaces, interface_count, cards, cards_len);

    if ((ret = validate_optional_context(context))) return ret;
    if (!cards_len) return SCARD_E_INVALID_PARAMETER;
    if (interface_count && !interfaces) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    LIST_FOR_EACH_ENTRY(c, &scard_cards, struct scard_card_entry, entry)
    {
        if (card_matches_filter(c, atr, interfaces, interface_count))
            total_chars += (DWORD)wcslen(c->name) + 1;
    }

    if (total_chars == 1) total_chars = 2; /* empty multi-sz is "\0\0" */

    buf = calloc(total_chars, sizeof(WCHAR));
    if (!buf)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_NO_MEMORY;
    }

    p = buf;
    LIST_FOR_EACH_ENTRY(c, &scard_cards, struct scard_card_entry, entry)
    {
        if (card_matches_filter(c, atr, interfaces, interface_count))
        {
            SIZE_T len = wcslen(c->name) + 1;
            memcpy(p, c->name, len * sizeof(WCHAR));
            p += len;
        }
    }
    LeaveCriticalSection(&scard_db_cs);

    ret = output_multisz_w(buf, total_chars, cards, cards_len);
    free(buf);
    return ret;
}

LONG WINAPI SCardListCardsA(SCARDCONTEXT context, LPCBYTE atr, LPCGUID interfaces,
                            DWORD interface_count, LPSTR cards, LPDWORD cards_len)
{
    WCHAR *cards_w = NULL;
    DWORD len_w = SCARD_AUTOALLOCATE;
    LONG ret;

    TRACE("(%Ix, %p, %p, %lu, %p, %p)\n", context, atr, interfaces, interface_count, cards, cards_len);

    if (!cards_len) return SCARD_E_INVALID_PARAMETER;
    ret = SCardListCardsW(context, atr, interfaces, interface_count, (WCHAR *)&cards_w, &len_w);
    if (ret != SCARD_S_SUCCESS) return ret;

    ret = output_multisz_a_from_w(cards_w, cards, cards_len);
    free(cards_w);
    return ret;
}

LONG WINAPI SCardListInterfacesW(SCARDCONTEXT context, LPCWSTR card_name,
                                 LPGUID interfaces, LPDWORD interface_count)
{
    struct scard_card_entry *c;
    DWORD count;
    GUID *copy = NULL;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_w(card_name), interfaces, interface_count);

    if ((ret = validate_optional_context(context))) return ret;
    if (!card_name || !*card_name || !interface_count) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    c = find_card_locked(card_name);
    if (!c)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_UNKNOWN_CARD;
    }

    count = c->interface_count;
    if (count)
    {
        copy = malloc(count * sizeof(GUID));
        if (!copy)
        {
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_E_NO_MEMORY;
        }
        memcpy(copy, c->interfaces, count * sizeof(GUID));
    }
    LeaveCriticalSection(&scard_db_cs);

    if (*interface_count == SCARD_AUTOALLOCATE)
    {
        if (!interfaces)
        {
            free(copy);
            return SCARD_E_INVALID_PARAMETER;
        }
        if (!copy)
            copy = calloc(1, sizeof(GUID));
        *(GUID **)interfaces = copy;
        *interface_count = count;
        return SCARD_S_SUCCESS;
    }

    if (!interfaces)
    {
        *interface_count = count;
        free(copy);
        return SCARD_S_SUCCESS;
    }

    if (*interface_count < count)
    {
        *interface_count = count;
        free(copy);
        return SCARD_E_INSUFFICIENT_BUFFER;
    }

    if (count)
        memcpy(interfaces, copy, count * sizeof(GUID));
    *interface_count = count;
    free(copy);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardListInterfacesA(SCARDCONTEXT context, LPCSTR card_name,
                                 LPGUID interfaces, LPDWORD interface_count)
{
    WCHAR *name_w;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_a(card_name), interfaces, interface_count);

    if (!card_name) return SCARD_E_INVALID_PARAMETER;
    if (!(name_w = ansi_to_wstr(card_name))) return SCARD_E_NO_MEMORY;
    ret = SCardListInterfacesW(context, name_w, interfaces, interface_count);
    free(name_w);
    return ret;
}

LONG WINAPI SCardGetProviderIdW(SCARDCONTEXT context, LPCWSTR card_name, LPGUID provider_id)
{
    struct scard_card_entry *c;
    LONG ret;

    TRACE("(%Ix, %s, %p)\n", context, debugstr_w(card_name), provider_id);

    if ((ret = validate_optional_context(context))) return ret;
    if (!card_name || !*card_name || !provider_id) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    c = find_card_locked(card_name);
    if (!c)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_UNKNOWN_CARD;
    }
    if (!c->has_primary_provider)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_INVALID_VALUE;
    }
    *provider_id = c->primary_provider;
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardGetProviderIdA(SCARDCONTEXT context, LPCSTR card_name, LPGUID provider_id)
{
    WCHAR *name_w;
    LONG ret;

    TRACE("(%Ix, %s, %p)\n", context, debugstr_a(card_name), provider_id);

    if (!card_name) return SCARD_E_INVALID_PARAMETER;
    if (!(name_w = ansi_to_wstr(card_name))) return SCARD_E_NO_MEMORY;
    ret = SCardGetProviderIdW(context, name_w, provider_id);
    free(name_w);
    return ret;
}

LONG WINAPI SCardSetCardTypeProviderNameW(SCARDCONTEXT context, LPCWSTR card_name,
                                          DWORD provider_id, LPCWSTR provider_name)
{
    struct scard_card_entry *c;
    struct scard_provider_entry *p;
    LONG ret;

    TRACE("(%Ix, %s, %lu, %s)\n", context, debugstr_w(card_name), provider_id, debugstr_w(provider_name));

    if ((ret = validate_optional_context(context))) return ret;
    if (!card_name || !*card_name) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    c = find_card_locked(card_name);
    if (!c)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_UNKNOWN_CARD;
    }

    LIST_FOR_EACH_ENTRY(p, &c->providers, struct scard_provider_entry, entry)
    {
        if (p->id == provider_id)
        {
            if (!provider_name || !*provider_name)
            {
                list_remove(&p->entry);
                free(p->name);
                free(p);
            }
            else
            {
                WCHAR *copy = dup_wstr(provider_name);
                if (!copy)
                {
                    LeaveCriticalSection(&scard_db_cs);
                    return SCARD_E_NO_MEMORY;
                }
                free(p->name);
                p->name = copy;
            }
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_S_SUCCESS;
        }
    }

    if (provider_name && *provider_name)
    {
        p = calloc(1, sizeof(*p));
        if (!p || !(p->name = dup_wstr(provider_name)))
        {
            free(p);
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_E_NO_MEMORY;
        }
        p->id = provider_id;
        list_add_tail(&c->providers, &p->entry);
    }

    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardSetCardTypeProviderNameA(SCARDCONTEXT context, LPCSTR card_name,
                                          DWORD provider_id, LPCSTR provider_name)
{
    WCHAR *card_w, *prov_w = NULL;
    LONG ret;

    TRACE("(%Ix, %s, %lu, %s)\n", context, debugstr_a(card_name), provider_id, debugstr_a(provider_name));

    if (!card_name) return SCARD_E_INVALID_PARAMETER;
    if (!(card_w = ansi_to_wstr(card_name))) return SCARD_E_NO_MEMORY;
    if (provider_name && !(prov_w = ansi_to_wstr(provider_name)))
    {
        free(card_w);
        return SCARD_E_NO_MEMORY;
    }
    ret = SCardSetCardTypeProviderNameW(context, card_w, provider_id, prov_w);
    free(card_w);
    free(prov_w);
    return ret;
}

LONG WINAPI SCardGetCardTypeProviderNameW(SCARDCONTEXT context, LPCWSTR card_name,
                                          DWORD provider_id, LPWSTR provider, LPDWORD provider_len)
{
    struct scard_card_entry *c;
    struct scard_provider_entry *p;
    WCHAR *name_copy = NULL;
    LONG ret;

    TRACE("(%Ix, %s, %lu, %p, %p)\n", context, debugstr_w(card_name), provider_id, provider, provider_len);

    if ((ret = validate_optional_context(context))) return ret;
    if (!card_name || !*card_name || !provider_len) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    c = find_card_locked(card_name);
    if (!c)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_UNKNOWN_CARD;
    }

    LIST_FOR_EACH_ENTRY(p, &c->providers, struct scard_provider_entry, entry)
    {
        if (p->id == provider_id)
        {
            name_copy = dup_wstr(p->name);
            break;
        }
    }
    LeaveCriticalSection(&scard_db_cs);

    if (!name_copy) return SCARD_E_INVALID_VALUE;
    ret = output_wstr(name_copy, provider, provider_len);
    free(name_copy);
    return ret;
}

LONG WINAPI SCardGetCardTypeProviderNameA(SCARDCONTEXT context, LPCSTR card_name,
                                          DWORD provider_id, LPSTR provider, LPDWORD provider_len)
{
    WCHAR *card_w, *prov_w = NULL;
    DWORD len_w = SCARD_AUTOALLOCATE;
    LONG ret;

    TRACE("(%Ix, %s, %lu, %p, %p)\n", context, debugstr_a(card_name), provider_id, provider, provider_len);

    if (!card_name || !provider_len) return SCARD_E_INVALID_PARAMETER;
    if (!(card_w = ansi_to_wstr(card_name))) return SCARD_E_NO_MEMORY;

    ret = SCardGetCardTypeProviderNameW(context, card_w, provider_id, (WCHAR *)&prov_w, &len_w);
    free(card_w);
    if (ret != SCARD_S_SUCCESS) return ret;

    ret = output_astr_from_wstr(prov_w, provider, provider_len);
    free(prov_w);
    return ret;
}

/* ==================== Card Location APIs ==================== */

LONG WINAPI SCardLocateCardsByATRW(SCARDCONTEXT context, LPSCARD_ATRMASK atr_masks, DWORD atr_count,
                                   LPSCARD_READERSTATEW reader_states, DWORD reader_count)
{
    DWORD i, j;
    LONG ret;

    TRACE("(%Ix, %p, %lu, %p, %lu)\n", context, atr_masks, atr_count, reader_states, reader_count);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if ((atr_count && !atr_masks) || (reader_count && !reader_states))
        return SCARD_E_INVALID_PARAMETER;

    ret = SCardGetStatusChangeW(context, 0, reader_states, reader_count);
    if (ret != SCARD_S_SUCCESS) return ret;

    for (i = 0; i < reader_count; i++)
    {
        reader_states[i].dwEventState &= ~SCARD_STATE_ATRMATCH;
        if (!(reader_states[i].dwEventState & SCARD_STATE_PRESENT) || !reader_states[i].cbAtr)
            continue;
        for (j = 0; j < atr_count; j++)
        {
            if (atr_matches(reader_states[i].rgbAtr, reader_states[i].cbAtr,
                            atr_masks[j].rgbAtr, atr_masks[j].rgbMask, atr_masks[j].cbAtr))
            {
                reader_states[i].dwEventState |= SCARD_STATE_ATRMATCH;
                break;
            }
        }
    }
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardLocateCardsByATRA(SCARDCONTEXT context, LPSCARD_ATRMASK atr_masks, DWORD atr_count,
                                   LPSCARD_READERSTATEA reader_states, DWORD reader_count)
{
    DWORD i, j;
    LONG ret;

    TRACE("(%Ix, %p, %lu, %p, %lu)\n", context, atr_masks, atr_count, reader_states, reader_count);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if ((atr_count && !atr_masks) || (reader_count && !reader_states))
        return SCARD_E_INVALID_PARAMETER;

    ret = SCardGetStatusChangeA(context, 0, reader_states, reader_count);
    if (ret != SCARD_S_SUCCESS) return ret;

    for (i = 0; i < reader_count; i++)
    {
        reader_states[i].dwEventState &= ~SCARD_STATE_ATRMATCH;
        if (!(reader_states[i].dwEventState & SCARD_STATE_PRESENT) || !reader_states[i].cbAtr)
            continue;
        for (j = 0; j < atr_count; j++)
        {
            if (atr_matches(reader_states[i].rgbAtr, reader_states[i].cbAtr,
                            atr_masks[j].rgbAtr, atr_masks[j].rgbMask, atr_masks[j].cbAtr))
            {
                reader_states[i].dwEventState |= SCARD_STATE_ATRMATCH;
                break;
            }
        }
    }
    return SCARD_S_SUCCESS;
}

static void match_reader_against_cards_w(const WCHAR *msz_cards, const BYTE *atr, DWORD atr_len, DWORD *event_state)
{
    const WCHAR *p;

    *event_state &= ~SCARD_STATE_ATRMATCH;
    if (!(*event_state & SCARD_STATE_PRESENT) || !atr_len || !msz_cards)
        return;

    EnterCriticalSection(&scard_db_cs);
    p = msz_cards;
    while (*p)
    {
        struct scard_card_entry *c = find_card_locked(p);
        if (c && atr_matches(atr, atr_len, c->atr, c->mask, c->atr_len))
        {
            *event_state |= SCARD_STATE_ATRMATCH;
            break;
        }
        p += wcslen(p) + 1;
    }
    LeaveCriticalSection(&scard_db_cs);
}

LONG WINAPI SCardLocateCardsW(SCARDCONTEXT context, LPCWSTR cards,
                              LPSCARD_READERSTATEW reader_states, DWORD reader_count)
{
    DWORD i;
    LONG ret;

    TRACE("(%Ix, %p, %p, %lu)\n", context, cards, reader_states, reader_count);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!cards || (reader_count && !reader_states)) return SCARD_E_INVALID_PARAMETER;

    ret = SCardGetStatusChangeW(context, 0, reader_states, reader_count);
    if (ret != SCARD_S_SUCCESS) return ret;

    for (i = 0; i < reader_count; i++)
        match_reader_against_cards_w(cards, reader_states[i].rgbAtr, reader_states[i].cbAtr,
                                     &reader_states[i].dwEventState);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardLocateCardsA(SCARDCONTEXT context, LPCSTR cards,
                              LPSCARD_READERSTATEA reader_states, DWORD reader_count)
{
    WCHAR *cards_w;
    DWORD i;
    LONG ret;

    TRACE("(%Ix, %p, %p, %lu)\n", context, cards, reader_states, reader_count);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!cards || (reader_count && !reader_states)) return SCARD_E_INVALID_PARAMETER;

    if (!(cards_w = multisz_ansi_to_wstr(cards)))
        return SCARD_E_NO_MEMORY;

    ret = SCardGetStatusChangeA(context, 0, reader_states, reader_count);
    if (ret == SCARD_S_SUCCESS)
    {
        for (i = 0; i < reader_count; i++)
            match_reader_against_cards_w(cards_w, reader_states[i].rgbAtr, reader_states[i].cbAtr,
                                         &reader_states[i].dwEventState);
    }
    free(cards_w);
    return ret;
}

/* ==================== Device Info & Icon APIs ==================== */

LONG WINAPI SCardGetDeviceTypeIdW(SCARDCONTEXT context, LPCWSTR reader_name, LPDWORD device_type_id)
{
    struct scard_reader_entry *r;
    DWORD type_id = 0;
    BOOL found = FALSE;

    TRACE("(%Ix, %s, %p)\n", context, debugstr_w(reader_name), device_type_id);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!reader_name || !*reader_name || !device_type_id) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    r = find_reader_locked(reader_name);
    if (r)
    {
        type_id = r->device_type_id;
        found = TRUE;
    }
    LeaveCriticalSection(&scard_db_cs);

    if (!found && is_reader_active_in_context(context, reader_name))
    {
        type_id = SCARD_READER_TYPE_USB;
        found = TRUE;
    }

    if (!found) return SCARD_E_UNKNOWN_READER;
    *device_type_id = type_id;
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardGetDeviceTypeIdA(SCARDCONTEXT context, LPCSTR reader_name, LPDWORD device_type_id)
{
    WCHAR *reader_w;
    LONG ret;

    TRACE("(%Ix, %s, %p)\n", context, debugstr_a(reader_name), device_type_id);

    if (!reader_name || !device_type_id) return SCARD_E_INVALID_PARAMETER;
    if (!(reader_w = ansi_to_wstr(reader_name))) return SCARD_E_NO_MEMORY;
    ret = SCardGetDeviceTypeIdW(context, reader_w, device_type_id);
    free(reader_w);
    return ret;
}

LONG WINAPI SCardGetReaderDeviceInstanceIdW(SCARDCONTEXT context, LPCWSTR reader_name,
                                            LPWSTR device_instance_id, LPDWORD device_instance_id_len)
{
    struct scard_reader_entry *r;
    WCHAR *id_copy = NULL;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_w(reader_name), device_instance_id, device_instance_id_len);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!reader_name || !*reader_name || !device_instance_id_len) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    r = find_reader_locked(reader_name);
    if (r && r->device_instance_id)
        id_copy = dup_wstr(r->device_instance_id);
    LeaveCriticalSection(&scard_db_cs);

    if (!id_copy && is_reader_active_in_context(context, reader_name))
        id_copy = make_synthetic_instance_id(reader_name);

    if (!id_copy) return SCARD_E_UNKNOWN_READER;

    ret = output_wstr(id_copy, device_instance_id, device_instance_id_len);
    free(id_copy);
    return ret;
}

LONG WINAPI SCardGetReaderDeviceInstanceIdA(SCARDCONTEXT context, LPCSTR reader_name,
                                            LPSTR device_instance_id, LPDWORD device_instance_id_len)
{
    WCHAR *reader_w, *id_w = NULL;
    DWORD len_w = SCARD_AUTOALLOCATE;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_a(reader_name), device_instance_id, device_instance_id_len);

    if (!reader_name || !device_instance_id_len) return SCARD_E_INVALID_PARAMETER;
    if (!(reader_w = ansi_to_wstr(reader_name))) return SCARD_E_NO_MEMORY;

    ret = SCardGetReaderDeviceInstanceIdW(context, reader_w, (WCHAR *)&id_w, &len_w);
    free(reader_w);
    if (ret != SCARD_S_SUCCESS) return ret;

    ret = output_astr_from_wstr(id_w, device_instance_id, device_instance_id_len);
    free(id_w);
    return ret;
}

LONG WINAPI SCardListReadersWithDeviceInstanceIdW(SCARDCONTEXT context, LPCWSTR device_instance_id,
                                                  LPWSTR readers, LPDWORD readers_len)
{
    struct scard_reader_entry *r;
    WCHAR *active_readers = NULL;
    DWORD active_len = SCARD_AUTOALLOCATE;
    DWORD total_chars = 1;
    WCHAR *buf, *dst;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_w(device_instance_id), readers, readers_len);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!device_instance_id || !*device_instance_id || !readers_len)
        return SCARD_E_INVALID_PARAMETER;

    /* Count introduced readers matching instance ID */
    EnterCriticalSection(&scard_db_cs);
    LIST_FOR_EACH_ENTRY(r, &scard_readers, struct scard_reader_entry, entry)
    {
        if (r->device_instance_id && !_wcsicmp(r->device_instance_id, device_instance_id))
            total_chars += (DWORD)wcslen(r->name) + 1;
    }
    LeaveCriticalSection(&scard_db_cs);

    /* Also check active pcsc-lite readers */
    if (SCardListReadersW(context, NULL, (WCHAR *)&active_readers, &active_len) == SCARD_S_SUCCESS && active_readers)
    {
        const WCHAR *p = active_readers;
        while (*p)
        {
            WCHAR *synth = make_synthetic_instance_id(p);
            if (synth && !_wcsicmp(synth, device_instance_id))
                total_chars += (DWORD)wcslen(p) + 1;
            free(synth);
            p += wcslen(p) + 1;
        }
    }

    if (total_chars == 1)
    {
        if (active_readers) SCardFreeMemory(context, active_readers);
        return SCARD_E_UNKNOWN_READER;
    }

    buf = calloc(total_chars, sizeof(WCHAR));
    if (!buf)
    {
        if (active_readers) SCardFreeMemory(context, active_readers);
        return SCARD_E_NO_MEMORY;
    }
    dst = buf;

    EnterCriticalSection(&scard_db_cs);
    LIST_FOR_EACH_ENTRY(r, &scard_readers, struct scard_reader_entry, entry)
    {
        if (r->device_instance_id && !_wcsicmp(r->device_instance_id, device_instance_id))
        {
            SIZE_T len = wcslen(r->name) + 1;
            memcpy(dst, r->name, len * sizeof(WCHAR));
            dst += len;
        }
    }
    LeaveCriticalSection(&scard_db_cs);

    if (active_readers)
    {
        const WCHAR *p = active_readers;
        while (*p)
        {
            WCHAR *synth = make_synthetic_instance_id(p);
            if (synth && !_wcsicmp(synth, device_instance_id))
            {
                SIZE_T len = wcslen(p) + 1;
                memcpy(dst, p, len * sizeof(WCHAR));
                dst += len;
            }
            free(synth);
            p += wcslen(p) + 1;
        }
        SCardFreeMemory(context, active_readers);
    }

    ret = output_multisz_w(buf, total_chars, readers, readers_len);
    free(buf);
    return ret;
}

LONG WINAPI SCardListReadersWithDeviceInstanceIdA(SCARDCONTEXT context, LPCSTR device_instance_id,
                                                  LPSTR readers, LPDWORD readers_len)
{
    WCHAR *id_w, *readers_w = NULL;
    DWORD len_w = SCARD_AUTOALLOCATE;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_a(device_instance_id), readers, readers_len);

    if (!device_instance_id || !readers_len) return SCARD_E_INVALID_PARAMETER;
    if (!(id_w = ansi_to_wstr(device_instance_id))) return SCARD_E_NO_MEMORY;

    ret = SCardListReadersWithDeviceInstanceIdW(context, id_w, (WCHAR *)&readers_w, &len_w);
    free(id_w);
    if (ret != SCARD_S_SUCCESS) return ret;

    ret = output_multisz_a_from_w(readers_w, readers, readers_len);
    free(readers_w);
    return ret;
}

LONG WINAPI SCardGetReaderIconW(SCARDCONTEXT context, LPCWSTR reader_name,
                                LPBYTE icon, LPDWORD icon_len)
{
    BOOL found = FALSE;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_w(reader_name), icon, icon_len);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!reader_name || !*reader_name || !icon_len) return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    if (find_reader_locked(reader_name))
        found = TRUE;
    LeaveCriticalSection(&scard_db_cs);

    if (!found && is_reader_active_in_context(context, reader_name))
        found = TRUE;

    if (!found) return SCARD_E_UNKNOWN_READER;
    return SCARD_E_UNSUPPORTED_FEATURE;
}

LONG WINAPI SCardGetReaderIconA(SCARDCONTEXT context, LPCSTR reader_name,
                                LPBYTE icon, LPDWORD icon_len)
{
    WCHAR *reader_w;
    LONG ret;

    TRACE("(%Ix, %s, %p, %p)\n", context, debugstr_a(reader_name), icon, icon_len);

    if (!reader_name || !icon_len) return SCARD_E_INVALID_PARAMETER;
    if (!(reader_w = ansi_to_wstr(reader_name))) return SCARD_E_NO_MEMORY;
    ret = SCardGetReaderIconW(context, reader_w, icon, icon_len);
    free(reader_w);
    return ret;
}

/* ==================== Smart Card Cache APIs ==================== */

static struct scard_cache_entry *find_cache_locked(const UUID *card_id, const WCHAR *lookup_name)
{
    struct scard_cache_entry *e;

    LIST_FOR_EACH_ENTRY(e, &scard_cache, struct scard_cache_entry, entry)
    {
        if (!memcmp(&e->card_id, card_id, sizeof(UUID)) && !_wcsicmp(e->lookup_name, lookup_name))
            return e;
    }
    return NULL;
}

LONG WINAPI SCardWriteCacheW(SCARDCONTEXT context, UUID *card_id, DWORD freshness,
                             LPWSTR lookup_name, PBYTE data, DWORD data_len)
{
    struct scard_cache_entry *e;
    BYTE *copy = NULL;

    TRACE("(%Ix, %p, %lu, %s, %p, %lu)\n", context, card_id, freshness,
          debugstr_w(lookup_name), data, data_len);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!card_id || !lookup_name || !*lookup_name) return SCARD_E_INVALID_PARAMETER;
    if (data_len && !data) return SCARD_E_INVALID_PARAMETER;

    if (data_len)
    {
        copy = malloc(data_len);
        if (!copy) return SCARD_E_NO_MEMORY;
        memcpy(copy, data, data_len);
    }

    EnterCriticalSection(&scard_db_cs);
    e = find_cache_locked(card_id, lookup_name);
    if (!e)
    {
        e = calloc(1, sizeof(*e));
        if (!e || !(e->lookup_name = dup_wstr(lookup_name)))
        {
            free(e);
            free(copy);
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_E_NO_MEMORY;
        }
        e->card_id = *card_id;
        list_add_tail(&scard_cache, &e->entry);
    }
    else
    {
        free(e->data);
    }
    e->freshness = freshness;
    e->data = copy;
    e->data_len = data_len;
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardWriteCacheA(SCARDCONTEXT context, UUID *card_id, DWORD freshness,
                             LPSTR lookup_name, PBYTE data, DWORD data_len)
{
    WCHAR *name_w;
    LONG ret;

    TRACE("(%Ix, %p, %lu, %s, %p, %lu)\n", context, card_id, freshness,
          debugstr_a(lookup_name), data, data_len);

    if (!lookup_name) return SCARD_E_INVALID_PARAMETER;
    if (!(name_w = ansi_to_wstr(lookup_name))) return SCARD_E_NO_MEMORY;
    ret = SCardWriteCacheW(context, card_id, freshness, name_w, data, data_len);
    free(name_w);
    return ret;
}

LONG WINAPI SCardReadCacheW(SCARDCONTEXT context, UUID *card_id, DWORD freshness,
                            LPWSTR lookup_name, PBYTE data, DWORD *data_len)
{
    struct scard_cache_entry *e;
    BYTE *buf;

    TRACE("(%Ix, %p, %lu, %s, %p, %p)\n", context, card_id, freshness,
          debugstr_w(lookup_name), data, data_len);

    if (!scard_is_context_valid(context)) return ERROR_INVALID_HANDLE;
    if (!card_id || !lookup_name || !*lookup_name || !data_len)
        return SCARD_E_INVALID_PARAMETER;

    EnterCriticalSection(&scard_db_cs);
    e = find_cache_locked(card_id, lookup_name);
    if (!e)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_W_CACHE_ITEM_NOT_FOUND;
    }
    if (e->freshness != freshness)
    {
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_W_CACHE_ITEM_STALE;
    }

    if (*data_len == SCARD_AUTOALLOCATE)
    {
        if (!data)
        {
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_E_INVALID_PARAMETER;
        }
        buf = malloc(e->data_len ? e->data_len : 1);
        if (!buf)
        {
            LeaveCriticalSection(&scard_db_cs);
            return SCARD_E_NO_MEMORY;
        }
        if (e->data_len) memcpy(buf, e->data, e->data_len);
        *(BYTE **)data = buf;
        *data_len = e->data_len;
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_S_SUCCESS;
    }

    if (!data)
    {
        *data_len = e->data_len;
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_S_SUCCESS;
    }

    if (*data_len < e->data_len)
    {
        *data_len = e->data_len;
        LeaveCriticalSection(&scard_db_cs);
        return SCARD_E_INSUFFICIENT_BUFFER;
    }

    if (e->data_len) memcpy(data, e->data, e->data_len);
    *data_len = e->data_len;
    LeaveCriticalSection(&scard_db_cs);
    return SCARD_S_SUCCESS;
}

LONG WINAPI SCardReadCacheA(SCARDCONTEXT context, UUID *card_id, DWORD freshness,
                            LPSTR lookup_name, PBYTE data, DWORD *data_len)
{
    WCHAR *name_w;
    LONG ret;

    TRACE("(%Ix, %p, %lu, %s, %p, %p)\n", context, card_id, freshness,
          debugstr_a(lookup_name), data, data_len);

    if (!lookup_name || !data_len) return SCARD_E_INVALID_PARAMETER;
    if (!(name_w = ansi_to_wstr(lookup_name))) return SCARD_E_NO_MEMORY;
    ret = SCardReadCacheW(context, card_id, freshness, name_w, data, data_len);
    free(name_w);
    return ret;
}
