/*
 * Clean-room BCP-47 core parser, formatter, scorer, and user-language engine
 *
 * Copyright 2025 Wine contributors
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
#include <string.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "winnls.h"
#include "winstring.h"
#include "bcp47_core.h"

/* ---- Dynamic wide string list helpers ---- */

void bcp47_strlist_init(struct bcp47_strlist *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

void bcp47_strlist_free(struct bcp47_strlist *list)
{
    size_t i;

    for (i = 0; i < list->count; i++)
        HeapFree(GetProcessHeap(), 0, list->items[i]);
    HeapFree(GetProcessHeap(), 0, list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

BOOL bcp47_strlist_push(struct bcp47_strlist *list, const WCHAR *str)
{
    WCHAR *dup;
    size_t len;

    if (!str) return FALSE;
    if (list->count == list->capacity)
    {
        size_t new_cap = list->capacity ? list->capacity * 2 : 8;
        WCHAR **new_items;
        if (list->items)
            new_items = HeapReAlloc(GetProcessHeap(), 0, list->items, new_cap * sizeof(WCHAR *));
        else
            new_items = HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(WCHAR *));
        if (!new_items) return FALSE;
        list->items = new_items;
        list->capacity = new_cap;
    }

    len = wcslen(str);
    dup = HeapAlloc(GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR));
    if (!dup) return FALSE;
    memcpy(dup, str, (len + 1) * sizeof(WCHAR));
    list->items[list->count++] = dup;
    return TRUE;
}

BOOL bcp47_strlist_push_unique(struct bcp47_strlist *list, const WCHAR *str)
{
    size_t i;

    if (!str || !str[0]) return TRUE;
    for (i = 0; i < list->count; i++)
    {
        if (!_wcsicmp(list->items[i], str))
            return TRUE;
    }
    return bcp47_strlist_push(list, str);
}

BOOL bcp47_strlist_split(struct bcp47_strlist *list, const WCHAR *str, WCHAR delim)
{
    const WCHAR *p;

    if (!str || !str[0]) return TRUE;

    if (delim == 0)
    {
        /* Double-NUL-terminated multi-string */
        p = str;
        while (*p)
        {
            if (!bcp47_strlist_push(list, p)) return FALSE;
            p += wcslen(p) + 1;
        }
        return TRUE;
    }

    p = str;
    while (*p)
    {
        const WCHAR *sep = wcschr(p, delim);
        size_t len = sep ? (size_t)(sep - p) : wcslen(p);
        if (len > 0)
        {
            WCHAR *part = HeapAlloc(GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR));
            if (!part) return FALSE;
            memcpy(part, p, len * sizeof(WCHAR));
            part[len] = 0;
            if (!bcp47_strlist_push(list, part))
            {
                HeapFree(GetProcessHeap(), 0, part);
                return FALSE;
            }
            HeapFree(GetProcessHeap(), 0, part);
        }
        if (!sep) break;
        p = sep + 1;
    }
    return TRUE;
}

BOOL bcp47_strlist_split_n(struct bcp47_strlist *list, const WCHAR *str, size_t total_len, WCHAR delim)
{
    size_t pos = 0;

    if (!str || total_len == 0) return TRUE;

    while (pos < total_len)
    {
        size_t end = pos;
        while (end < total_len && str[end] != delim) end++;
        if (end > pos)
        {
            size_t len = end - pos;
            WCHAR *part = HeapAlloc(GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR));
            if (!part) return FALSE;
            memcpy(part, str + pos, len * sizeof(WCHAR));
            part[len] = 0;
            if (!bcp47_strlist_push(list, part))
            {
                HeapFree(GetProcessHeap(), 0, part);
                return FALSE;
            }
            HeapFree(GetProcessHeap(), 0, part);
        }
        pos = (end < total_len) ? end + 1 : total_len;
    }
    return TRUE;
}

HRESULT bcp47_strlist_join_alloc(const struct bcp47_strlist *list, WCHAR delim, WCHAR **out, size_t *cch_out)
{
    size_t i, total = 0;
    WCHAR *buf, *p;

    *out = NULL;
    if (cch_out) *cch_out = 0;

    if (list->count == 0)
    {
        size_t term = (delim == 0) ? 2 : 1;
        buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, term * sizeof(WCHAR));
        if (!buf) return E_OUTOFMEMORY;
        *out = buf;
        if (cch_out) *cch_out = term;
        return S_OK;
    }

    for (i = 0; i < list->count; i++)
    {
        total += wcslen(list->items[i]);
        if (i + 1 < list->count) total += 1;
    }
    total += (delim == 0) ? 2 : 1;

    buf = HeapAlloc(GetProcessHeap(), 0, total * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;

    p = buf;
    for (i = 0; i < list->count; i++)
    {
        size_t len = wcslen(list->items[i]);
        memcpy(p, list->items[i], len * sizeof(WCHAR));
        p += len;
        if (i + 1 < list->count) *p++ = delim;
    }
    *p++ = 0;
    if (delim == 0) *p++ = 0;

    *out = buf;
    if (cch_out) *cch_out = total;
    return S_OK;
}

HRESULT bcp47_strlist_join_hstring(const struct bcp47_strlist *list, WCHAR delim, HSTRING *out)
{
    WCHAR *buf;
    size_t cch;
    HRESULT hr;

    *out = NULL;
    if (list->count == 0) return S_OK;

    hr = bcp47_strlist_join_alloc(list, delim, &buf, &cch);
    if (FAILED(hr)) return hr;

    /* Exclude the trailing NUL(s) — WindowsCreateString appends its own NUL */
    hr = WindowsCreateString(buf, (UINT32)(cch - (delim == 0 ? 2 : 1)), out);
    HeapFree(GetProcessHeap(), 0, buf);
    return hr;
}

/* ---- ASCII helpers ---- */

static inline BOOL is_ascii_alpha(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static inline BOOL is_ascii_digit(char c)
{
    return c >= '0' && c <= '9';
}

static inline BOOL is_ascii_alnum(char c)
{
    return is_ascii_alpha(c) || is_ascii_digit(c);
}

static inline char ascii_tolower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static inline char ascii_toupper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static BOOL is_all_alpha(const char *s, size_t len)
{
    size_t i;
    for (i = 0; i < len; i++)
        if (!is_ascii_alpha(s[i])) return FALSE;
    return len > 0;
}

static BOOL is_all_digit(const char *s, size_t len)
{
    size_t i;
    for (i = 0; i < len; i++)
        if (!is_ascii_digit(s[i])) return FALSE;
    return len > 0;
}

/* ---- Core BCP-47 parser ---- */

static void bcp47_parse_ascii(const char *src, size_t len, struct bcp47_tag *tag);

static void populate_pseudo_tag(const struct bcp47_pseudo_entry *pe, int idx, struct bcp47_tag *tag)
{
    const struct bcp47_script_entry *script_e;
    const struct bcp47_region_entry *reg_e = NULL;

    memset(tag, 0, sizeof(*tag));
    tag->well_formed = TRUE;
    tag->valid = TRUE;
    tag->is_pseudo = TRUE;
    tag->pseudo_idx = idx;
    tag->directionality = -1;

    /* Semantic IDs used for distance scoring, script extraction, and directionality */
    bcp47_find_lang(pe->sem_lang, &tag->lang_id);
    script_e = bcp47_find_script(pe->sem_script, &tag->script_id);
    if (pe->sem_region)
    {
        reg_e = bcp47_find_region(pe->sem_region, &tag->region_id);
        if (reg_e)
        {
            tag->region_m49 = reg_e->m49_code;
            tag->region_is_macro = reg_e->is_macro;
        }
    }
    if (script_e)
    {
        strcpy(tag->script, script_e->code);
        tag->directionality = script_e->directionality;
    }

    /* Literal subtag components for extraction APIs */
    if (!strcmp(pe->canonical, "qps-ploc"))
    {
        strcpy(tag->lang, "qps");
        tag->subtag_mask = 0x05;
    }
    else if (!strcmp(pe->canonical, "qps-Latn-x-sh"))
    {
        strcpy(tag->lang, "qps");
        strcpy(tag->private_use, "sh");
        tag->subtag_mask = 0x45;
    }
    else if (!strcmp(pe->canonical, "qps-plocm"))
    {
        strcpy(tag->lang, "qps");
        strcpy(tag->variants, "plocm");
        tag->subtag_mask = 0x15;
    }
    else if (!strcmp(pe->canonical, "qps-ploca"))
    {
        strcpy(tag->lang, "qps");
        strcpy(tag->variants, "ploca");
        tag->subtag_mask = 0x15;
    }
    else if (!strcmp(pe->canonical, "ar-ploc-SA"))
    {
        strcpy(tag->lang, "ar");
        strcpy(tag->region, "SA");
        tag->subtag_mask = 0x0D;
    }
    else if (!strcmp(pe->canonical, "ja-ploc-JP"))
    {
        strcpy(tag->lang, "ja");
        strcpy(tag->region, "JP");
        tag->subtag_mask = 0x0D;
    }
    else if (!strcmp(pe->canonical, "en-locr-US"))
    {
        strcpy(tag->lang, "en");
        strcpy(tag->region, "US");
        tag->subtag_mask = 0x0D;
    }
}

static int cmp_ext_entry(const void *a, const void *b)
{
    return (unsigned char)((const struct bcp47_ext *)a)->singleton -
           (unsigned char)((const struct bcp47_ext *)b)->singleton;
}

static void bcp47_parse_ascii(const char *src, size_t len, struct bcp47_tag *tag)
{
    char lower[LOCALE_NAME_MAX_LENGTH];
    char *toks[48];
    size_t tok_lens[48];
    size_t ntoks = 0, i, idx;
    const struct bcp47_pseudo_entry *pe;
    const struct bcp47_grandfathered_entry *gf;
    const struct bcp47_lang_entry *lang_e = NULL;
    const struct bcp47_script_entry *script_e = NULL;
    const struct bcp47_region_entry *reg_e = NULL;
    BOOL explicit_script = FALSE;
    BOOL extlang_invalid = FALSE, script_invalid = FALSE, region_invalid = FALSE;
    UINT64 seen_singletons = 0;
    int pidx = -1;

    memset(tag, 0, sizeof(*tag));
    tag->pseudo_idx = -1;
    tag->directionality = -1;

    if (!src || len < 2 || len > BCP47_MAX_TAG_LEN) return;

    for (i = 0; i < len; i++)
    {
        char c = src[i];
        if (c == '-')
        {
            if (i == 0 || i + 1 == len || src[i - 1] == '-') return;
            lower[i] = '-';
        }
        else if (is_ascii_alnum(c))
        {
            lower[i] = ascii_tolower(c);
        }
        else
        {
            return;
        }
    }
    lower[len] = '\0';

    /* 1. Windows pseudo-locales */
    if ((pe = bcp47_find_pseudo(lower, &pidx)))
    {
        populate_pseudo_tag(pe, pidx, tag);
        return;
    }

    /* 2. RFC 5646 grandfathered tags */
    if ((gf = bcp47_find_grandfathered(lower)))
    {
        if (gf->preferred)
        {
            bcp47_parse_ascii(gf->preferred, strlen(gf->preferred), tag);
            return;
        }
        tag->well_formed = TRUE;
        tag->valid = FALSE;
        tag->grandfathered = TRUE;
        strcpy(tag->irregular, lower);
        return;
    }

    /* Tokenize on '-' */
    i = 0;
    while (i < len)
    {
        size_t start = i;
        while (i < len && lower[i] != '-') i++;
        if (i - start == 0 || i - start > 8 || ntoks >= ARRAY_SIZE(toks)) return;
        lower[i] = '\0';
        toks[ntoks] = &lower[start];
        tok_lens[ntoks] = i - start;
        ntoks++;
        if (i < len) i++;
    }
    if (ntoks == 0) return;

    /* 3. Private-use whole tag: x-... */
    if (tok_lens[0] == 1 && toks[0][0] == 'x')
    {
        if (ntoks < 2) return;
        tag->well_formed = TRUE;
        tag->valid = FALSE;
        tag->is_private_use_only = TRUE;
        tag->subtag_mask = 0x40;
        for (i = 1; i < ntoks; i++)
        {
            if (i > 1) strcat(tag->private_use, "-");
            strcat(tag->private_use, toks[i]);
        }
        return;
    }

    /* 4. Primary language: strictly 2 or 3 ASCII letters */
    if ((tok_lens[0] != 2 && tok_lens[0] != 3) || !is_all_alpha(toks[0], tok_lens[0]))
        return;

    strcpy(tag->lang, toks[0]);
    tag->subtag_mask |= 0x01;
    idx = 1;

    /* Optional extlang: at most one 3-letter ASCII subtag */
    if (idx < ntoks && tok_lens[idx] == 3 && is_all_alpha(toks[idx], 3))
    {
        strcpy(tag->extlang, toks[idx]);
        tag->subtag_mask |= 0x02;
        idx++;
    }

    /* Optional script: 4 ASCII letters */
    if (idx < ntoks && tok_lens[idx] == 4 && is_all_alpha(toks[idx], 4))
    {
        tag->script[0] = ascii_toupper(toks[idx][0]);
        tag->script[1] = toks[idx][1];
        tag->script[2] = toks[idx][2];
        tag->script[3] = toks[idx][3];
        tag->script[4] = '\0';
        tag->subtag_mask |= 0x04;
        explicit_script = TRUE;
        idx++;
    }

    /* Optional region: 2 ASCII letters or 3 ASCII digits */
    if (idx < ntoks &&
        ((tok_lens[idx] == 2 && is_all_alpha(toks[idx], 2)) ||
         (tok_lens[idx] == 3 && is_all_digit(toks[idx], 3))))
    {
        size_t k;
        for (k = 0; k < tok_lens[idx]; k++)
            tag->region[k] = ascii_toupper(toks[idx][k]);
        tag->region[tok_lens[idx]] = '\0';
        tag->subtag_mask |= 0x08;
        idx++;
    }

    /* Optional variant(s): 5..8 alnum or [0-9][alnum]{3} */
    while (idx < ntoks &&
           ((tok_lens[idx] >= 5 && tok_lens[idx] <= 8) ||
            (tok_lens[idx] == 4 && is_ascii_digit(toks[idx][0]))))
    {
        if (tag->variants[0]) strcat(tag->variants, "-");
        strcat(tag->variants, toks[idx]);
        if (!tag->variant_id)
            tag->variant_id = bcp47_find_variant_id(toks[idx]);
        tag->subtag_mask |= 0x10;
        idx++;
    }

    /* Optional extension(s): singleton != 'x' followed by 1+ subtags of length 2..8 */
    while (idx < ntoks && tok_lens[idx] == 1 && toks[idx][0] != 'x')
    {
        char s = toks[idx][0];
        UINT64 bit = is_ascii_digit(s) ? ((UINT64)1 << (s - '0')) : ((UINT64)1 << (10 + (s - 'a')));
        size_t sub_count = 0;
        struct bcp47_ext *ext = NULL;

        if (seen_singletons & bit)
            tag->has_dup_singleton = TRUE;
        seen_singletons |= bit;

        if (tag->ext_count < BCP47_MAX_EXTS)
        {
            ext = &tag->exts[tag->ext_count++];
            ext->singleton = s;
            ext->value[0] = '\0';
        }

        idx++;
        while (idx < ntoks && tok_lens[idx] >= 2 && tok_lens[idx] <= 8)
        {
            if (ext)
            {
                if (sub_count > 0) strcat(ext->value, "-");
                strcat(ext->value, toks[idx]);
            }
            sub_count++;
            idx++;
        }
        if (sub_count == 0) return; /* singleton without subtags -> not well-formed */
        tag->subtag_mask |= 0x20;
    }

    /* Optional private-use suffix: 'x' followed by 1+ subtags of length 1..8 */
    if (idx < ntoks && tok_lens[idx] == 1 && toks[idx][0] == 'x')
    {
        size_t sub_count = 0;
        idx++;
        while (idx < ntoks)
        {
            if (sub_count > 0) strcat(tag->private_use, "-");
            strcat(tag->private_use, toks[idx]);
            sub_count++;
            idx++;
        }
        if (sub_count == 0) return;
        tag->subtag_mask |= 0x40;
    }

    if (idx != ntoks) return; /* trailing unconsumed tokens -> not well-formed */

    if (tag->ext_count > 1 && !tag->has_dup_singleton)
        qsort(tag->exts, tag->ext_count, sizeof(tag->exts[0]), cmp_ext_entry);

    tag->well_formed = TRUE;

    /* ---- Registry canonicalization & validation ---- */

    /* Extlang promotion */
    if (tag->extlang[0])
    {
        const struct bcp47_extlang_entry *ext_e = bcp47_find_extlang(tag->extlang);
        if (ext_e && !strcmp(ext_e->prefix, tag->lang))
        {
            strcpy(tag->lang, tag->extlang);
            tag->extlang[0] = '\0';
            tag->subtag_mask &= ~0x02;
        }
        else
        {
            extlang_invalid = TRUE;
        }
    }

    /* Primary language lookup & Preferred-Value */
    lang_e = bcp47_find_lang(tag->lang, &tag->lang_id);
    if (lang_e && lang_e->preferred)
    {
        strcpy(tag->lang, lang_e->preferred);
        lang_e = bcp47_find_lang(tag->lang, &tag->lang_id);
    }

    /* Region lookup & Preferred-Value */
    if (tag->region[0])
    {
        reg_e = bcp47_find_region(tag->region, &tag->region_id);
        if (reg_e && reg_e->preferred)
        {
            strcpy(tag->region, reg_e->preferred);
            reg_e = bcp47_find_region(tag->region, &tag->region_id);
        }
        if (reg_e)
        {
            tag->region_m49 = reg_e->m49_code;
            tag->region_is_macro = reg_e->is_macro;
        }
        else
        {
            region_invalid = TRUE;
        }
    }

    /* Script validation / Likely-Subtags / Suppress-Script */
    if (explicit_script)
    {
        script_e = bcp47_find_script(tag->script, &tag->script_id);
        if (!script_e)
            script_invalid = TRUE;
        else if (lang_e && lang_e->suppress_script && lang_e->default_script &&
                 !strcmp(tag->script, lang_e->default_script))
            tag->script_suppressed = TRUE;
    }
    else
    {
        const char *inferred = bcp47_find_likely_script(tag->lang, tag->region);
        if (!inferred && lang_e) inferred = lang_e->default_script;
        if (inferred)
        {
            strcpy(tag->script, inferred);
            script_e = bcp47_find_script(tag->script, &tag->script_id);
            tag->subtag_mask |= 0x04;
            if (lang_e && lang_e->suppress_script && lang_e->default_script &&
                !strcmp(tag->script, lang_e->default_script))
                tag->script_suppressed = TRUE;
        }
    }

    tag->valid = (lang_e != NULL) && !extlang_invalid && !region_invalid &&
                 !script_invalid && !tag->has_dup_singleton && (script_e != NULL);
    tag->directionality = (tag->valid && script_e) ? script_e->directionality : -1;
}

void bcp47_parse_w(const WCHAR *str, size_t len, struct bcp47_tag *tag)
{
    char ascii[LOCALE_NAME_MAX_LENGTH];
    size_t i;

    memset(tag, 0, sizeof(*tag));
    tag->pseudo_idx = -1;
    tag->directionality = -1;

    if (!str || len < 2 || len > BCP47_MAX_TAG_LEN) return;

    for (i = 0; i < len; i++)
    {
        if (str[i] == 0 || str[i] > 0x7F) return;
        ascii[i] = (char)str[i];
    }
    ascii[len] = '\0';
    bcp47_parse_ascii(ascii, len, tag);
}

HRESULT bcp47_parse_hstring(HSTRING hstr, struct bcp47_tag *tag, BOOL reject_invalid_hstr)
{
    BOOL has_nul = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;

    memset(tag, 0, sizeof(*tag));
    tag->pseudo_idx = -1;
    tag->directionality = -1;

    if (hstr)
    {
        WindowsStringHasEmbeddedNull(hstr, &has_nul);
        if (has_nul) return E_INVALIDARG;
    }

    raw = WindowsGetStringRawBuffer(hstr, &len);
    if (!raw || len == 0)
        return reject_invalid_hstr ? E_INVALIDARG : S_OK;

    if (len > BCP47_MAX_TAG_LEN)
        return reject_invalid_hstr ? E_INVALIDARG : S_OK;

    bcp47_parse_w(raw, len, tag);
    if (reject_invalid_hstr && !tag->well_formed)
        return E_INVALIDARG;
    return S_OK;
}

/* ---- MUI FallbackConfiguration registry lookup ---- */

static BOOL check_mui_fallback_list(const WCHAR *value_name, const WCHAR *norm_tag)
{
    HKEY hkey;
    WCHAR buf[1024];
    DWORD type = 0, size = sizeof(buf);
    BOOL found = FALSE;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"SYSTEM\\CurrentControlSet\\Control\\MUI\\LanguageSettings\\FallbackConfiguration",
                      0, KEY_READ, &hkey) != ERROR_SUCCESS)
        return FALSE;

    buf[0] = 0;
    if (RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)buf, &size) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && size >= sizeof(WCHAR))
    {
        struct bcp47_strlist list;
        size_t i, cch = size / sizeof(WCHAR);
        if (cch >= ARRAY_SIZE(buf)) cch = ARRAY_SIZE(buf) - 1;
        buf[cch] = 0;
        if (buf[0])
        {
            bcp47_strlist_init(&list);
            bcp47_strlist_split(&list, buf, L';');
            for (i = 0; i < list.count; i++)
            {
                if (!_wcsicmp(list.items[i], norm_tag))
                {
                    found = TRUE;
                    break;
                }
            }
            bcp47_strlist_free(&list);
        }
    }

    RegCloseKey(hkey);
    return found;
}

static BOOL ascii_to_wide_copy(const char *src, WCHAR *dst, size_t cch_dst)
{
    size_t len = strlen(src), i;
    if (cch_dst <= len) return FALSE;
    for (i = 0; i <= len; i++) dst[i] = (WCHAR)(unsigned char)src[i];
    return TRUE;
}

BOOL bcp47_get_mui_form(const struct bcp47_tag *tag, WCHAR *out, size_t cch_out)
{
    WCHAR norm[LOCALE_NAME_MAX_LENGTH];
    size_t i;

    if (!tag || !tag->well_formed || !out || cch_out == 0) return FALSE;
    out[0] = 0;

    if (tag->is_pseudo)
        return ascii_to_wide_copy(bcp47_pseudo_locales[tag->pseudo_idx].canonical, out, cch_out);

    /* Special en / es FallbackConfiguration logic */
    if (!strcmp(tag->lang, "en") && (!tag->script[0] || !strcmp(tag->script, "Latn")))
    {
        if (!tag->region[0] || !strcmp(tag->region, "US"))
            return ascii_to_wide_copy("en-US", out, cch_out);
        if (!strcmp(tag->region, "GB"))
            return ascii_to_wide_copy("en-GB", out, cch_out);

        if (SUCCEEDED(bcp47_format_tag(tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)) &&
            check_mui_fallback_list(L"en-US", norm))
            return ascii_to_wide_copy("en-US", out, cch_out);

        if (!strcmp(tag->region, "PH") || !strcmp(tag->region, "LR") ||
            !strcmp(tag->region, "PR") || !strcmp(tag->region, "AS") ||
            !strcmp(tag->region, "GU") || !strcmp(tag->region, "MP") ||
            !strcmp(tag->region, "VI") || !strcmp(tag->region, "UM"))
            return ascii_to_wide_copy("en-US", out, cch_out);

        return ascii_to_wide_copy("en-GB", out, cch_out);
    }

    if (!strcmp(tag->lang, "es") && (!tag->script[0] || !strcmp(tag->script, "Latn")))
    {
        if (!tag->region[0] || !strcmp(tag->region, "ES"))
            return ascii_to_wide_copy("es-ES", out, cch_out);
        if (!strcmp(tag->region, "MX"))
            return ascii_to_wide_copy("es-MX", out, cch_out);

        if (SUCCEEDED(bcp47_format_tag(tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)) &&
            check_mui_fallback_list(L"es-ES", norm))
            return ascii_to_wide_copy("es-ES", out, cch_out);

        return ascii_to_wide_copy("es-MX", out, cch_out);
    }

    for (i = 0; i < bcp47_mui_table_count; i++)
    {
        const struct bcp47_mui_entry *e = &bcp47_mui_table[i];
        if (strcmp(e->lang, tag->lang)) continue;
        if (e->script && strcmp(e->script, tag->script)) continue;
        if (e->region && strcmp(e->region, tag->region)) continue;
        if (e->variant && !strstr(tag->variants, e->variant)) continue;
        return ascii_to_wide_copy(e->mui_tag, out, cch_out);
    }

    return FALSE;
}

/* ---- Tag Formatting ---- */

static void append_part(char *buf, size_t cap, const char *part)
{
    size_t blen, plen;
    if (!part || !part[0]) return;
    blen = strlen(buf);
    plen = strlen(part);
    if (blen > 0)
    {
        if (blen + 1 + plen >= cap) return;
        buf[blen++] = '-';
    }
    else if (plen >= cap) return;
    memcpy(buf + blen, part, plen + 1);
}

HRESULT bcp47_format_tag(const struct bcp47_tag *tag, UINT32 flags, WCHAR *out, size_t cch_out, size_t *req_out)
{
    char tmp[LOCALE_NAME_MAX_LENGTH];
    size_t len, i;

    if (req_out) *req_out = 0;
    if (out && cch_out > 0) out[0] = 0;

    if (!tag || !tag->well_formed)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    if (flags == BCP47_FMT_SCRIPT)
        flags = BCP47_FMT_SCRIPT | BCP47_FMT_FORCE_SCRIPT;

    if (flags & BCP47_FMT_MUI)
    {
        WCHAR mui[LOCALE_NAME_MAX_LENGTH];
        if (bcp47_get_mui_form(tag, mui, ARRAY_SIZE(mui)))
        {
            len = wcslen(mui);
            if (req_out) *req_out = len + 1;
            if (!out || cch_out <= len)
                return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
            memcpy(out, mui, (len + 1) * sizeof(WCHAR));
            return S_OK;
        }
        flags = (flags ^ BCP47_FMT_MUI) | 0x007F;
    }

    if (flags & BCP47_FMT_FULL)
        flags = (flags ^ BCP47_FMT_FULL) | 0x007F;

    tmp[0] = '\0';

    if (tag->is_pseudo)
    {
        if (flags == BCP47_FMT_LANGUAGE)
            append_part(tmp, sizeof(tmp), tag->lang);
        else if (flags == (BCP47_FMT_SCRIPT | BCP47_FMT_FORCE_SCRIPT))
            append_part(tmp, sizeof(tmp), tag->script[0] ? tag->script : "Zyyy");
        else if (flags == BCP47_FMT_REGION)
            append_part(tmp, sizeof(tmp), tag->region);
        else if (flags == (BCP47_FMT_LANGUAGE | BCP47_FMT_EXTLANG | BCP47_FMT_SCRIPT))
        {
            /* Neutral form for pseudo-locale */
            const char *can = bcp47_pseudo_locales[tag->pseudo_idx].canonical;
            if (!strncmp(can, "qps-", 4))
                append_part(tmp, sizeof(tmp), can);
            else
            {
                /* ar-ploc-SA -> ar-ploc, ja-ploc-JP -> ja-ploc, en-locr-US -> en-locr */
                const char *last = strrchr(can, '-');
                size_t n = last ? (size_t)(last - can) : strlen(can);
                if (n < sizeof(tmp))
                {
                    memcpy(tmp, can, n);
                    tmp[n] = '\0';
                }
            }
        }
        else
            append_part(tmp, sizeof(tmp), bcp47_pseudo_locales[tag->pseudo_idx].canonical);
    }
    else if (tag->is_private_use_only)
    {
        if (flags & BCP47_FMT_PRIVATE_USE)
        {
            append_part(tmp, sizeof(tmp), "x");
            append_part(tmp, sizeof(tmp), tag->private_use);
        }
        else if (flags == (BCP47_FMT_SCRIPT | BCP47_FMT_FORCE_SCRIPT))
        {
            append_part(tmp, sizeof(tmp), "Zyyy");
        }
    }
    else if (tag->grandfathered)
    {
        if (flags == (BCP47_FMT_SCRIPT | BCP47_FMT_FORCE_SCRIPT))
            append_part(tmp, sizeof(tmp), "Zyyy");
        else if (flags & BCP47_FMT_LANGUAGE)
            append_part(tmp, sizeof(tmp), tag->irregular);
    }
    else
    {
        if ((flags & BCP47_FMT_LANGUAGE) && tag->lang[0])
            append_part(tmp, sizeof(tmp), tag->lang);
        if ((flags & BCP47_FMT_EXTLANG) && tag->extlang[0])
            append_part(tmp, sizeof(tmp), tag->extlang);
        if (flags & BCP47_FMT_SCRIPT)
        {
            if (flags & BCP47_FMT_FORCE_SCRIPT)
                append_part(tmp, sizeof(tmp), tag->script[0] ? tag->script : "Zyyy");
            else if (tag->script[0] && !tag->script_suppressed)
                append_part(tmp, sizeof(tmp), tag->script);
        }
        if ((flags & BCP47_FMT_REGION) && tag->region[0])
            append_part(tmp, sizeof(tmp), tag->region);
        if ((flags & BCP47_FMT_VARIANT) && tag->variants[0])
            append_part(tmp, sizeof(tmp), tag->variants);
        if ((flags & BCP47_FMT_EXTENSION) && tag->ext_count > 0)
        {
            for (i = 0; i < tag->ext_count; i++)
            {
                char sbuf[2] = { tag->exts[i].singleton, '\0' };
                append_part(tmp, sizeof(tmp), sbuf);
                append_part(tmp, sizeof(tmp), tag->exts[i].value);
            }
        }
        if ((flags & BCP47_FMT_PRIVATE_USE) && tag->private_use[0])
        {
            append_part(tmp, sizeof(tmp), "x");
            append_part(tmp, sizeof(tmp), tag->private_use);
        }
    }

    len = strlen(tmp);
    if (req_out) *req_out = len + 1;
    if (!out || cch_out <= len)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    for (i = 0; i <= len; i++)
        out[i] = (WCHAR)(unsigned char)tmp[i];
    return S_OK;
}

/* ---- 38-bit Compact Tag ---- */

HRESULT bcp47_compact_encode(const struct bcp47_tag *tag, UINT64 *compact_out)
{
    UINT64 val;

    *compact_out = 0;
    if (!tag || !tag->well_formed || !tag->lang_id)
        return E_INVALIDARG;

    val = ((UINT64)(tag->lang_id & 0x3FFF) << 24) |
          ((UINT64)(tag->script_id & 0xFF) << 16) |
          ((UINT64)(tag->region_id & 0x1FF) << 7) |
          ((UINT64)(tag->variant_id & 0x7F));
    *compact_out = val;
    return S_OK;
}

HRESULT bcp47_compact_decode(UINT64 compact, WCHAR *out, size_t cch_out)
{
    UINT16 lang_id, script_id, region_id;
    UINT8 variant_id;
    char raw[LOCALE_NAME_MAX_LENGTH];
    char lbuf[8];
    struct bcp47_tag tag;

    if (out && cch_out) out[0] = 0;
    if (!compact || (compact >> 38) != 0)
        return E_INVALIDARG;

    variant_id = (UINT8)(compact & 0x7F);
    region_id = (UINT16)((compact >> 7) & 0x1FF);
    script_id = (UINT16)((compact >> 16) & 0xFF);
    lang_id = (UINT16)((compact >> 24) & 0x3FFF);

    if (lang_id == 0 || lang_id > BCP47_MAX_LANG_ID ||
        script_id > BCP47_MAX_SCRIPT_ID ||
        region_id > BCP47_MAX_REGION_ID ||
        variant_id > BCP47_MAX_VARIANT_ID)
        return E_INVALIDARG;

    if (!bcp47_lang_from_id(lang_id, lbuf, sizeof(lbuf)))
        return E_INVALIDARG;

    raw[0] = '\0';
    append_part(raw, sizeof(raw), lbuf);

    if (script_id)
    {
        if (script_id > bcp47_scripts_count) return E_INVALIDARG;
        append_part(raw, sizeof(raw), bcp47_scripts[script_id - 1].code);
    }

    if (region_id)
    {
        if (region_id > bcp47_regions_count) return E_INVALIDARG;
        append_part(raw, sizeof(raw), bcp47_regions[region_id - 1].tag);
    }

    if (variant_id)
    {
        const char *v = bcp47_variant_from_id(variant_id);
        if (!v) return E_INVALIDARG;
        append_part(raw, sizeof(raw), v);
    }

    bcp47_parse_ascii(raw, strlen(raw), &tag);
    if (!tag.well_formed) return E_INVALIDARG;
    return bcp47_format_tag(&tag, BCP47_FMT_FULL, out, cch_out, NULL);
}

/* ---- UN M.49 Region Hierarchy ---- */

static const struct bcp47_region_entry *lookup_region_w(const WCHAR *region_tag)
{
    char buf[8];
    size_t len, i;
    const struct bcp47_region_entry *e;

    if (!region_tag) return NULL;
    len = wcslen(region_tag);
    if (len != 2 && len != 3) return NULL;

    for (i = 0; i < len; i++)
    {
        if (region_tag[i] > 0x7F) return NULL;
        buf[i] = ascii_toupper((char)region_tag[i]);
    }
    buf[len] = '\0';

    if (len == 2 && !is_all_alpha(buf, 2)) return NULL;
    if (len == 3 && !is_all_digit(buf, 3)) return NULL;

    e = bcp47_find_region(buf, NULL);
    if (e && e->preferred)
        e = bcp47_find_region(e->preferred, NULL);
    return e;
}

BOOLEAN bcp47_region_is_valid(const WCHAR *region_tag)
{
    return lookup_region_w(region_tag) != NULL ? TRUE : FALSE;
}

USHORT bcp47_region_get_code(const WCHAR *region_tag)
{
    const struct bcp47_region_entry *e = lookup_region_w(region_tag);
    return e ? e->m49_code : 0;
}

USHORT bcp47_region_get_parent(UINT32 region_code)
{
    const struct bcp47_region_entry *e;

    if (region_code < 2) return 0;
    if (region_code > 0xFFFF) return 1;
    e = bcp47_find_region_by_m49((USHORT)region_code);
    return e ? e->parent_code : 1;
}

static double region_closeness_codes(USHORT code1, USHORT code2)
{
    USHORT ancestor;
    double score;

    if (code1 == 0 || code2 == 0) return 0.0;
    if (code1 == code2) return 1.0;

    ancestor = bcp47_region_get_parent(code1);
    score = 0.75;
    while (score > 0.0)
    {
        if (ancestor == code2) return score;
        if (ancestor == 0) break;
        score -= 0.25;
        ancestor = bcp47_region_get_parent(ancestor);
    }
    return 0.0;
}

HRESULT bcp47_region_get_closeness(const WCHAR *region1, const WCHAR *region2, double *closeness)
{
    const struct bcp47_region_entry *e1, *e2;

    if (!region1 || !region2 || !closeness) return E_POINTER;
    *closeness = 0.0;

    e1 = lookup_region_w(region1);
    e2 = lookup_region_w(region2);
    if (!e1 || !e2) return E_INVALIDARG;

    if (!strcmp(e1->tag, e2->tag))
    {
        *closeness = 1.0;
        return S_OK;
    }

    *closeness = region_closeness_codes(e1->m49_code, e2->m49_code);
    return S_OK;
}

/* ---- Distance Scoring & Tag Comparison ---- */

static BOOL is_us_affinity_region(USHORT m49)
{
    return m49 == 608 /* PH */ || m49 == 430 /* LR */;
}

HRESULT bcp47_get_similarity(const struct bcp47_tag *a, const struct bcp47_tag *b, double *sim_out)
{
    int pts = 0;
    double sim;
    WCHAR norm_a[LOCALE_NAME_MAX_LENGTH], norm_b[LOCALE_NAME_MAX_LENGTH];
    UINT16 und_id = 0, zyyy_id = 0, en_id = 0;

    *sim_out = 0.0;
    if (!a || !b || !a->valid || !b->valid)
        return HRESULT_FROM_WIN32(ERROR_NO_MATCH);

    bcp47_format_tag(a, BCP47_FMT_FULL, norm_a, ARRAY_SIZE(norm_a), NULL);
    bcp47_format_tag(b, BCP47_FMT_FULL, norm_b, ARRAY_SIZE(norm_b), NULL);

    /* Step 2: Base language & script */
    if (a->lang_id == b->lang_id)
        pts = 50;

    if (a->script_id != 0 && a->script_id == b->script_id)
        pts = (pts == 50) ? 75 : 40;

    /* Step 3: Region matching */
    if (a->region_id == b->region_id)
    {
        if (pts == 75)
            pts = 90;
        else if (pts == 0 && a->region_id != 0)
            pts = 10;
    }
    else if (pts == 75)
    {
        if (a->region_id == 0 || b->region_id == 0 || a->region_m49 == 1 || b->region_m49 == 1)
        {
            pts = 80;
        }
        else if (a->region_is_macro || b->region_is_macro)
        {
            double c1 = region_closeness_codes(a->region_m49, b->region_m49);
            double c2 = region_closeness_codes(b->region_m49, a->region_m49);
            double c = (c1 > c2) ? c1 : c2;
            if (c > 0.7) pts = 88;
            else if (c > 0.4) pts = 86;
            else if (c > 0.2) pts = 84;
        }

        /* English regional affinity */
        bcp47_find_lang("en", &en_id);
        if (pts < 80 && a->lang_id == en_id)
        {
            USHORT r1 = a->region_m49, r2 = b->region_m49;
            if ((r1 == 840 && is_us_affinity_region(r2)) ||
                (r2 == 840 && is_us_affinity_region(r1)))
                pts = 77;
            else if ((r1 == 826 && r2 != 840 && !is_us_affinity_region(r2)) ||
                     (r2 == 826 && r1 != 840 && !is_us_affinity_region(r1)))
                pts = 77;
            else if (r1 == 840 || r2 == 840)
                pts = 76;
            else if ((r1 == 826 && is_us_affinity_region(r2)) ||
                     (r2 == 826 && is_us_affinity_region(r1)))
                pts = 76;
        }

        /* MUI form match bonus */
        if (pts < 76)
        {
            WCHAR mui_a[LOCALE_NAME_MAX_LENGTH], mui_b[LOCALE_NAME_MAX_LENGTH];
            WCHAR nmui_a[LOCALE_NAME_MAX_LENGTH], nmui_b[LOCALE_NAME_MAX_LENGTH];
            struct bcp47_tag ta_mui, tb_mui;
            BOOL has_a = bcp47_get_mui_form(a, mui_a, ARRAY_SIZE(mui_a));
            BOOL has_b = bcp47_get_mui_form(b, mui_b, ARRAY_SIZE(mui_b));
            nmui_a[0] = nmui_b[0] = 0;
            if (has_a)
            {
                bcp47_parse_w(mui_a, wcslen(mui_a), &ta_mui);
                bcp47_format_tag(&ta_mui, BCP47_FMT_FULL, nmui_a, ARRAY_SIZE(nmui_a), NULL);
            }
            if (has_b)
            {
                bcp47_parse_w(mui_b, wcslen(mui_b), &tb_mui);
                bcp47_format_tag(&tb_mui, BCP47_FMT_FULL, nmui_b, ARRAY_SIZE(nmui_b), NULL);
            }
            if ((has_b && (!_wcsicmp(norm_a, mui_b) || !_wcsicmp(norm_a, nmui_b))) ||
                (has_a && (!_wcsicmp(mui_a, norm_b) || !_wcsicmp(nmui_a, norm_b))))
                pts = 76;
        }
    }

    /* Step 4: Variant & exact tag bonus */
    if (pts == 90)
    {
        if (a->variant_id == b->variant_id)
        {
            if ((a->subtag_mask & 0x10) && (b->subtag_mask & 0x10))
                pts = 97;
            if (!_wcsicmp(norm_a, norm_b))
                pts = 100;
        }
    }

    /* Step 5: Pseudo-locale penalty */
    if ((a->is_pseudo != b->is_pseudo) ||
        (a->is_pseudo && b->is_pseudo && _wcsicmp(norm_a, norm_b) != 0))
    {
        if (pts >= 75) pts = 40;
        else if (pts > 0) pts = 10;
    }

    sim = pts / 100.0;

    /* Step 6: und (Undetermined language) boost */
    bcp47_find_lang("und", &und_id);
    if (sim <= 0.65 && (a->lang_id == und_id || b->lang_id == und_id))
    {
        bcp47_find_script("Zyyy", &zyyy_id);
        if (pts == 40)
            sim = 0.65;
        else if ((a->script_id == 0 || a->script_id == zyyy_id ||
                  b->script_id == 0 || b->script_id == zyyy_id) && sim < 0.60)
            sim = 0.60;
    }

    *sim_out = sim;
    return S_OK;
}

INT bcp47_get_distance_parsed(const struct bcp47_tag *a, const struct bcp47_tag *b)
{
    double sim = 0.0;

    if (SUCCEEDED(bcp47_get_similarity(a, b, &sim)))
        return 100 - (int)(sim * 100.0 + 0.5);

    /* Non-valid well-formed fallback: compare normalized forms */
    if (a && b && a->well_formed && b->well_formed &&
        !a->has_dup_singleton && !b->has_dup_singleton)
    {
        WCHAR norm_a[LOCALE_NAME_MAX_LENGTH], norm_b[LOCALE_NAME_MAX_LENGTH];
        if (SUCCEEDED(bcp47_format_tag(a, BCP47_FMT_FULL, norm_a, ARRAY_SIZE(norm_a), NULL)) &&
            SUCCEEDED(bcp47_format_tag(b, BCP47_FMT_FULL, norm_b, ARRAY_SIZE(norm_b), NULL)) &&
            !wcscmp(norm_a, norm_b))
            return 0;
    }

    return 100;
}

INT bcp47_compare_tags(const WCHAR *tag1, const WCHAR *tag2)
{
    struct bcp47_tag t1, t2;

    if (!tag1 && !tag2) return 0;
    if (!tag1) return -1;
    if (!tag2) return 1;

    bcp47_parse_w(tag1, wcslen(tag1), &t1);
    bcp47_parse_w(tag2, wcslen(tag2), &t2);

    if (!t1.valid && !t2.valid) return 0;
    if (!t1.valid) return -1;
    if (!t2.valid) return 1;

    if (t1.lang_id != t2.lang_id)
        return (t1.lang_id < t2.lang_id) ? -1 : 1;
    if (t1.script_id != t2.script_id)
        return (t1.script_id < t2.script_id) ? -1 : 1;
    if (t1.region_id == t2.region_id)
        return 0;
    if (t1.region_id == 0) return 1;   /* neutral sorts greater: en-US < en */
    if (t2.region_id == 0) return -1;
    return (t1.region_id < t2.region_id) ? -1 : 1;
}

/* ---- Shared Process / User Language Helpers ---- */

typedef LONG (WINAPI *pGetCurrentPackageId)(UINT32 *, BYTE *);

BOOL bcp47_is_packaged_process(void)
{
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    pGetCurrentPackageId fn;
    UINT32 len = 0;

    if (!k32) return FALSE;
    fn = (pGetCurrentPackageId)GetProcAddress(k32, "GetCurrentPackageId");
    if (!fn) return FALSE;
    return fn(&len, NULL) == ERROR_INSUFFICIENT_BUFFER;
}

HRESULT bcp47_get_ui_languages(DWORD flags, struct bcp47_strlist *out)
{
    ULONG count = 0, cch = 0;
    WCHAR *buf;

    if (!GetUserPreferredUILanguages(flags | MUI_LANGUAGE_NAME, &count, NULL, &cch) || cch == 0)
        return S_FALSE;

    buf = HeapAlloc(GetProcessHeap(), 0, cch * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;

    if (GetUserPreferredUILanguages(flags | MUI_LANGUAGE_NAME, &count, buf, &cch))
    {
        const WCHAR *p = buf;
        while (*p)
        {
            struct bcp47_tag tag;
            WCHAR norm[LOCALE_NAME_MAX_LENGTH];
            bcp47_parse_w(p, wcslen(p), &tag);
            if (tag.well_formed && !tag.has_dup_singleton &&
                SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
                bcp47_strlist_push_unique(out, norm);
            p += wcslen(p) + 1;
        }
    }

    HeapFree(GetProcessHeap(), 0, buf);
    return S_OK;
}

static void append_reg_multi_sz_tags(HKEY hkey, const WCHAR *val_name, struct bcp47_strlist *out)
{
    DWORD type = 0, size = 0;
    WCHAR *buf;

    if (RegQueryValueExW(hkey, val_name, NULL, &type, NULL, &size) != ERROR_SUCCESS ||
        (type != REG_MULTI_SZ && type != REG_SZ) || size < sizeof(WCHAR))
        return;

    buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size + 2 * sizeof(WCHAR));
    if (!buf) return;

    if (RegQueryValueExW(hkey, val_name, NULL, &type, (BYTE *)buf, &size) == ERROR_SUCCESS)
    {
        if (type == REG_MULTI_SZ)
        {
            const WCHAR *p = buf;
            while (*p)
            {
                struct bcp47_tag tag;
                WCHAR norm[LOCALE_NAME_MAX_LENGTH];
                bcp47_parse_w(p, wcslen(p), &tag);
                if (tag.well_formed && !tag.has_dup_singleton &&
                    SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
                    bcp47_strlist_push_unique(out, norm);
                p += wcslen(p) + 1;
            }
        }
        else if (type == REG_SZ && buf[0])
        {
            struct bcp47_tag tag;
            WCHAR norm[LOCALE_NAME_MAX_LENGTH];
            bcp47_parse_w(buf, wcslen(buf), &tag);
            if (tag.well_formed && !tag.has_dup_singleton &&
                SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
                bcp47_strlist_push_unique(out, norm);
        }
    }

    HeapFree(GetProcessHeap(), 0, buf);
}

HRESULT bcp47_get_user_languages_from_hkey(HKEY root_key, struct bcp47_strlist *out)
{
    HKEY hkey;

    if (RegOpenKeyExW(root_key, L"Control Panel\\International\\User Profile",
                      0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        append_reg_multi_sz_tags(hkey, L"Languages", out);
        RegCloseKey(hkey);
    }

    if (out->count == 0)
    {
        if (RegOpenKeyExW(root_key, L"Control Panel\\Desktop",
                          0, KEY_READ, &hkey) == ERROR_SUCCESS)
        {
            append_reg_multi_sz_tags(hkey, L"PreferredUILanguages", out);
            RegCloseKey(hkey);
        }
    }

    return S_OK;
}

HRESULT bcp47_get_current_user_languages(struct bcp47_strlist *out)
{
    ULONG count = 0, cch = 0;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];

    bcp47_get_user_languages_from_hkey(HKEY_CURRENT_USER, out);

    if (out->count == 0)
        bcp47_get_ui_languages(0, out);

    if (out->count == 0)
    {
        if (GetSystemPreferredUILanguages(MUI_LANGUAGE_NAME, &count, NULL, &cch) && cch > 0)
        {
            WCHAR *buf = HeapAlloc(GetProcessHeap(), 0, cch * sizeof(WCHAR));
            if (buf)
            {
                if (GetSystemPreferredUILanguages(MUI_LANGUAGE_NAME, &count, buf, &cch))
                {
                    const WCHAR *p = buf;
                    while (*p)
                    {
                        struct bcp47_tag tag;
                        WCHAR norm[LOCALE_NAME_MAX_LENGTH];
                        bcp47_parse_w(p, wcslen(p), &tag);
                        if (tag.well_formed && !tag.has_dup_singleton &&
                            SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
                            bcp47_strlist_push_unique(out, norm);
                        p += wcslen(p) + 1;
                    }
                }
                HeapFree(GetProcessHeap(), 0, buf);
            }
        }
    }

    if (out->count == 0)
    {
        if (GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)) > 0 && locale[0])
        {
            struct bcp47_tag tag;
            WCHAR norm[LOCALE_NAME_MAX_LENGTH];
            bcp47_parse_w(locale, wcslen(locale), &tag);
            if (tag.well_formed && !tag.has_dup_singleton &&
                SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
                bcp47_strlist_push_unique(out, norm);
        }
    }

    if (out->count == 0)
        bcp47_strlist_push_unique(out, L"en-US");

    return S_OK;
}

struct cand_match
{
    size_t cand_idx;
    INT dist;
};

static int cmp_cand_match(const void *a, const void *b)
{
    const struct cand_match *ma = a, *mb = b;
    if (ma->dist != mb->dist) return ma->dist - mb->dist;
    return (ma->cand_idx < mb->cand_idx) ? -1 : (ma->cand_idx > mb->cand_idx ? 1 : 0);
}

HRESULT bcp47_resolve_languages_list(const struct bcp47_strlist *candidates,
                                     const struct bcp47_strlist *preferred,
                                     struct bcp47_strlist *out)
{
    struct bcp47_tag *cand_tags = NULL, *pref_tags = NULL;
    struct cand_match *matches = NULL;
    size_t i, j;

    if (candidates->count == 0) return S_OK;

    cand_tags = HeapAlloc(GetProcessHeap(), 0, candidates->count * sizeof(*cand_tags));
    if (!cand_tags) return E_OUTOFMEMORY;
    for (i = 0; i < candidates->count; i++)
        bcp47_parse_w(candidates->items[i], wcslen(candidates->items[i]), &cand_tags[i]);

    if (preferred->count > 0)
    {
        pref_tags = HeapAlloc(GetProcessHeap(), 0, preferred->count * sizeof(*pref_tags));
        matches = HeapAlloc(GetProcessHeap(), 0, candidates->count * sizeof(*matches));
        if (!pref_tags || !matches)
        {
            HeapFree(GetProcessHeap(), 0, cand_tags);
            HeapFree(GetProcessHeap(), 0, pref_tags);
            HeapFree(GetProcessHeap(), 0, matches);
            return E_OUTOFMEMORY;
        }
        for (j = 0; j < preferred->count; j++)
            bcp47_parse_w(preferred->items[j], wcslen(preferred->items[j]), &pref_tags[j]);

        /* For each preferred tag in priority order, collect matching candidates (< 26) sorted by distance */
        for (j = 0; j < preferred->count; j++)
        {
            size_t mcount = 0;
            for (i = 0; i < candidates->count; i++)
            {
                INT d = bcp47_get_distance_parsed(&cand_tags[i], &pref_tags[j]);
                if (d < 26)
                {
                    matches[mcount].cand_idx = i;
                    matches[mcount].dist = d;
                    mcount++;
                }
            }
            if (mcount > 1)
                qsort(matches, mcount, sizeof(matches[0]), cmp_cand_match);
            for (i = 0; i < mcount; i++)
            {
                WCHAR norm[LOCALE_NAME_MAX_LENGTH];
                if (SUCCEEDED(bcp47_format_tag(&cand_tags[matches[i].cand_idx], BCP47_FMT_FULL,
                                               norm, ARRAY_SIZE(norm), NULL)))
                    bcp47_strlist_push_unique(out, norm);
            }
        }
    }

    /* Fallback: if nothing matched < 26, keep first valid normalized candidate */
    if (out->count == 0)
    {
        for (i = 0; i < candidates->count; i++)
        {
            WCHAR norm[LOCALE_NAME_MAX_LENGTH];
            if (cand_tags[i].well_formed && !cand_tags[i].has_dup_singleton &&
                SUCCEEDED(bcp47_format_tag(&cand_tags[i], BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
            {
                bcp47_strlist_push_unique(out, norm);
                break;
            }
        }
    }

    HeapFree(GetProcessHeap(), 0, cand_tags);
    HeapFree(GetProcessHeap(), 0, pref_tags);
    HeapFree(GetProcessHeap(), 0, matches);
    return S_OK;
}
