/*
 * Clean-room implementation of winlangdb.dll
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
#include "objbase.h"
#include "winstring.h"
#include "bcp47langs.h"

#include "wine/debug.h"
#include "bcp47_data.h"

WINE_DEFAULT_DEBUG_CHANNEL(winlangdb);

/* Import from bcp47mrm.dll (delay-loaded) */
HRESULT WINAPI Bcp47IsValid(HSTRING bcp47_tag, BOOL *is_valid);

/* Forward declarations within winlangdb.dll */
HRESULT WINAPI IsoScriptGetLocalizedName(HSTRING script_tag, HSTRING *localized_script_name);
HRESULT WINAPI LanguagesDatabaseGetChildLanguages(HSTRING parent_tag, INT sort_order,
                                                  HSTRING filter_text, WCHAR delimiter, HSTRING *child_languages);
HRESULT WINAPI LanguagesDatabaseHasLocalizedContent(PCWSTR bcp47_tag, BOOL *has_localized_content);

static const WCHAR user_profile_key_path[] = L"Control Panel\\International\\User Profile";

/* ---- Local wide string list helper ---- */

struct wlist
{
    WCHAR **items;
    size_t count;
    size_t cap;
};

static void wlist_init(struct wlist *l)
{
    l->items = NULL;
    l->count = 0;
    l->cap = 0;
}

static void wlist_free(struct wlist *l)
{
    size_t i;
    for (i = 0; i < l->count; i++)
        HeapFree(GetProcessHeap(), 0, l->items[i]);
    HeapFree(GetProcessHeap(), 0, l->items);
    l->items = NULL;
    l->count = 0;
    l->cap = 0;
}

static BOOL wlist_push(struct wlist *l, const WCHAR *s)
{
    WCHAR *dup;
    size_t len;

    if (!s || !s[0]) return TRUE;
    if (l->count == l->cap)
    {
        size_t ncap = l->cap ? l->cap * 2 : 16;
        WCHAR **nitems = l->items ? HeapReAlloc(GetProcessHeap(), 0, l->items, ncap * sizeof(WCHAR *))
                                  : HeapAlloc(GetProcessHeap(), 0, ncap * sizeof(WCHAR *));
        if (!nitems) return FALSE;
        l->items = nitems;
        l->cap = ncap;
    }
    len = wcslen(s);
    dup = HeapAlloc(GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR));
    if (!dup) return FALSE;
    memcpy(dup, s, (len + 1) * sizeof(WCHAR));
    l->items[l->count++] = dup;
    return TRUE;
}

static BOOL wlist_push_unique(struct wlist *l, const WCHAR *s)
{
    size_t i;
    if (!s || !s[0]) return TRUE;
    for (i = 0; i < l->count; i++)
        if (!_wcsicmp(l->items[i], s)) return TRUE;
    return wlist_push(l, s);
}

static void wlist_split_unique(struct wlist *l, const WCHAR *str, WCHAR delim)
{
    const WCHAR *p = str;
    if (!str || !str[0]) return;
    while (*p)
    {
        const WCHAR *sep = wcschr(p, delim);
        size_t len = sep ? (size_t)(sep - p) : wcslen(p);
        if (len > 0)
        {
            WCHAR *part = HeapAlloc(GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR));
            if (part)
            {
                memcpy(part, p, len * sizeof(WCHAR));
                part[len] = 0;
                wlist_push_unique(l, part);
                HeapFree(GetProcessHeap(), 0, part);
            }
        }
        if (!sep) break;
        p = sep + 1;
    }
}

static HRESULT wlist_join_hstring(const struct wlist *l, WCHAR delim, HSTRING *out)
{
    size_t i, total = 0;
    WCHAR *buf, *p;
    HRESULT hr;

    *out = NULL;
    if (l->count == 0) return S_OK;

    for (i = 0; i < l->count; i++)
    {
        total += wcslen(l->items[i]);
        if (i + 1 < l->count) total++;
    }
    buf = HeapAlloc(GetProcessHeap(), 0, (total + 1) * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;

    p = buf;
    for (i = 0; i < l->count; i++)
    {
        size_t len = wcslen(l->items[i]);
        memcpy(p, l->items[i], len * sizeof(WCHAR));
        p += len;
        if (i + 1 < l->count) *p++ = delim;
    }
    *p = 0;

    hr = WindowsCreateString(buf, (UINT32)total, out);
    HeapFree(GetProcessHeap(), 0, buf);
    return hr;
}

static HRESULT wlist_join_cotask(const struct wlist *l, WCHAR delim, PWSTR *out)
{
    size_t i, total = 0;
    WCHAR *buf, *p;

    *out = NULL;
    for (i = 0; i < l->count; i++)
    {
        total += wcslen(l->items[i]);
        if (i + 1 < l->count) total++;
    }
    buf = CoTaskMemAlloc((total + 1) * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;

    p = buf;
    for (i = 0; i < l->count; i++)
    {
        size_t len = wcslen(l->items[i]);
        memcpy(p, l->items[i], len * sizeof(WCHAR));
        p += len;
        if (i + 1 < l->count) *p++ = delim;
    }
    *p = 0;
    *out = buf;
    return S_OK;
}

/* ---- Pseudo-locale & Private-Use display name helpers ---- */

static const WCHAR *get_pseudo_display_name(const WCHAR *norm)
{
    if (!_wcsicmp(norm, L"qps-ploc") || !_wcsicmp(norm, L"qps-Latn-x-sh"))
        return L"Pseudo (Pseudo)";
    if (!_wcsicmp(norm, L"qps-plocm") || !_wcsicmp(norm, L"ar-ploc-SA"))
        return L"Pseudo (Mirrored)";
    if (!_wcsicmp(norm, L"qps-ploca") || !_wcsicmp(norm, L"ja-ploc-JP"))
        return L"Pseudo (Asia)";
    if (!_wcsicmp(norm, L"en-locr-US"))
        return L"Pseudo (Localized)";
    return NULL;
}

static BOOL is_private_use_lang(const WCHAR *norm)
{
    WCHAR c0, c1, c2;
    if (!norm || wcslen(norm) < 3) return FALSE;
    c0 = norm[0]; c1 = norm[1]; c2 = norm[2];
    if (c0 >= 'A' && c0 <= 'Z') c0 += 'a' - 'A';
    if (c1 >= 'A' && c1 <= 'Z') c1 += 'a' - 'A';
    if (c2 >= 'A' && c2 <= 'Z') c2 += 'a' - 'A';
    return c0 == 'q' && c1 >= 'a' && c1 <= 't' && c2 >= 'a' && c2 <= 'z' &&
           (norm[3] == 0 || norm[3] == '-');
}

static HRESULT lookup_locale_display_name(HSTRING bcp47_tag, LCTYPE lctype, HSTRING *out)
{
    HSTRING h_norm = NULL, h_nls = NULL;
    const WCHAR *norm, *pseudo;
    WCHAR buf[256];
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    hr = Bcp47Normalize(bcp47_tag, &h_norm);
    if (FAILED(hr) || !h_norm)
    {
        if (h_norm) WindowsDeleteString(h_norm);
        return E_INVALIDARG;
    }

    norm = WindowsGetStringRawBuffer(h_norm, NULL);

    if ((pseudo = get_pseudo_display_name(norm)))
    {
        hr = WindowsCreateString(pseudo, (UINT32)wcslen(pseudo), out);
        WindowsDeleteString(h_norm);
        return hr;
    }

    if (GetLocaleInfoEx(norm, lctype, buf, ARRAY_SIZE(buf)) > 0 && buf[0])
    {
        hr = WindowsCreateString(buf, (UINT32)wcslen(buf), out);
        WindowsDeleteString(h_norm);
        return hr;
    }

    if (SUCCEEDED(Bcp47GetNlsForm(bcp47_tag, &h_nls)) && h_nls)
    {
        const WCHAR *nls = WindowsGetStringRawBuffer(h_nls, NULL);
        if (nls && nls[0] && GetLocaleInfoEx(nls, lctype, buf, ARRAY_SIZE(buf)) > 0 && buf[0])
        {
            hr = WindowsCreateString(buf, (UINT32)wcslen(buf), out);
            WindowsDeleteString(h_nls);
            WindowsDeleteString(h_norm);
            return hr;
        }
        WindowsDeleteString(h_nls);
    }

    if (is_private_use_lang(norm))
    {
        swprintf(buf, ARRAY_SIZE(buf), L"Private Use (%s)", norm);
        hr = WindowsCreateString(buf, (UINT32)wcslen(buf), out);
        WindowsDeleteString(h_norm);
        return hr;
    }

    WindowsDeleteString(h_norm);
    return E_INVALIDARG;
}

/* ---- Language & Script Name Exports ---- */

HRESULT WINAPI Bcp47GetEnglishName(HSTRING bcp47_tag, HSTRING *english_name)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), english_name);
    return lookup_locale_display_name(bcp47_tag, LOCALE_SENGLISHDISPLAYNAME, english_name);
}

HRESULT WINAPI Bcp47GetLocalizedName(HSTRING bcp47_tag, HSTRING *localized_name)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), localized_name);
    return lookup_locale_display_name(bcp47_tag, LOCALE_SLOCALIZEDDISPLAYNAME, localized_name);
}

HRESULT WINAPI Bcp47GetNativeName(HSTRING bcp47_tag, HSTRING *native_name)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), native_name);
    return lookup_locale_display_name(bcp47_tag, LOCALE_SNATIVEDISPLAYNAME, native_name);
}

HRESULT WINAPI IsoScriptGetLocalizedName(HSTRING script_tag, HSTRING *localized_script_name)
{
    BOOL has_nul = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;
    char code[5];
    const struct bcp47_script_entry *se;
    size_t i;

    TRACE("(%s, %p)\n", debugstr_hstring(script_tag), localized_script_name);

    if (!localized_script_name) return E_POINTER;
    *localized_script_name = NULL;

    if (!script_tag) return E_INVALIDARG;
    WindowsStringHasEmbeddedNull(script_tag, &has_nul);
    if (has_nul) return E_INVALIDARG;

    raw = WindowsGetStringRawBuffer(script_tag, &len);
    if (!raw || len != 4) return E_INVALIDARG;

    for (i = 0; i < 4; i++)
    {
        WCHAR c = raw[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')))
            return E_INVALIDARG;
        if (i == 0)
            code[i] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : (char)c;
        else
            code[i] = (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : (char)c;
    }
    code[4] = '\0';

    se = bcp47_find_script(code, NULL);
    if (!se) return E_INVALIDARG;

    return WindowsCreateString(se->english_name, (UINT32)wcslen(se->english_name), localized_script_name);
}

HRESULT WINAPI Bcp47GetLocalizedScript(HSTRING bcp47_tag, HSTRING *localized_script)
{
    HSTRING h_script = NULL;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), localized_script);

    if (!localized_script) return E_POINTER;
    *localized_script = NULL;

    hr = Bcp47GetIsoScriptCode(bcp47_tag, &h_script);
    if (FAILED(hr) || !h_script)
    {
        if (h_script) WindowsDeleteString(h_script);
        return E_INVALIDARG;
    }

    hr = IsoScriptGetLocalizedName(h_script, localized_script);
    WindowsDeleteString(h_script);
    return hr;
}

HRESULT WINAPI GetLanguageNames(PCWSTR bcp47_tag, PWSTR native256, PWSTR english256,
                                PWSTR localized256, PWSTR script256)
{
    HSTRING h_tag = NULL, h_children = NULL;
    HSTRING h_nat = NULL, h_eng = NULL, h_loc = NULL, h_scr = NULL;
    BOOL valid = FALSE;
    HRESULT hr;

    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_w(bcp47_tag), native256, english256, localized256, script256);

    if (native256) native256[0] = 0;
    if (english256) english256[0] = 0;
    if (localized256) localized256[0] = 0;
    if (script256) script256[0] = 0;

    if (!bcp47_tag || !native256 || !english256 || !localized256 || !script256)
        return E_POINTER;

    if (!bcp47_tag[0]) return E_INVALIDARG;

    hr = WindowsCreateString(bcp47_tag, (UINT32)wcslen(bcp47_tag), &h_tag);
    if (FAILED(hr)) return hr;

    if (FAILED(Bcp47IsValid(h_tag, &valid)) || !valid)
    {
        WindowsDeleteString(h_tag);
        return E_INVALIDARG;
    }

    /* Leaf check: parent nodes with children are rejected with E_INVALIDARG */
    hr = LanguagesDatabaseGetChildLanguages(h_tag, 2, NULL, L';', &h_children);
    if (SUCCEEDED(hr) && !WindowsIsStringEmpty(h_children))
    {
        WindowsDeleteString(h_children);
        WindowsDeleteString(h_tag);
        return E_INVALIDARG;
    }
    if (h_children) WindowsDeleteString(h_children);

    hr = Bcp47GetNativeName(h_tag, &h_nat);
    if (SUCCEEDED(hr)) hr = Bcp47GetEnglishName(h_tag, &h_eng);
    if (SUCCEEDED(hr)) hr = Bcp47GetLocalizedName(h_tag, &h_loc);
    if (SUCCEEDED(hr)) hr = Bcp47GetLocalizedScript(h_tag, &h_scr);

    if (SUCCEEDED(hr))
    {
        lstrcpynW(native256, WindowsGetStringRawBuffer(h_nat, NULL), 256);
        lstrcpynW(english256, WindowsGetStringRawBuffer(h_eng, NULL), 256);
        lstrcpynW(localized256, WindowsGetStringRawBuffer(h_loc, NULL), 256);
        lstrcpynW(script256, WindowsGetStringRawBuffer(h_scr, NULL), 256);
    }

    if (h_nat) WindowsDeleteString(h_nat);
    if (h_eng) WindowsDeleteString(h_eng);
    if (h_loc) WindowsDeleteString(h_loc);
    if (h_scr) WindowsDeleteString(h_scr);
    WindowsDeleteString(h_tag);
    return hr;
}

/* ---- Locale Pairing & Regional Format List ---- */

static BOOL try_pair_language_region(PCWSTR lang, PCWSTR region, UINT32 flags, WCHAR *out85, int depth)
{
    WCHAR cand[LOCALE_NAME_MAX_LENGTH], resolved[LOCALE_NAME_MAX_LENGTH], parent[LOCALE_NAME_MAX_LENGTH];

    if (!lang || !lang[0] || depth > 4) return FALSE;

    if (!_wcsnicmp(lang, L"qps-", 4))
    {
        lstrcpynW(out85, lang, LOCALE_NAME_MAX_LENGTH);
        return TRUE;
    }

    if (region && region[0])
    {
        if (wcslen(lang) + 1 + wcslen(region) >= ARRAY_SIZE(cand))
            return FALSE;
        wcscpy(cand, lang);
        wcscat(cand, L"-");
        wcscat(cand, region);
    }
    else
    {
        lstrcpynW(cand, lang, ARRAY_SIZE(cand));
    }

    if (flags & 0x02)
    {
        LCID lcid = LocaleNameToLCID(cand, 0);
        if (lcid != 0 && (lcid & 0x3FF) != 0 && (lcid & 0x3FF) != 0x7F)
        {
            if (ResolveLocaleName(cand, resolved, ARRAY_SIZE(resolved)) > 0 && !_wcsicmp(cand, resolved))
                lstrcpynW(out85, resolved, LOCALE_NAME_MAX_LENGTH);
            else
                lstrcpynW(out85, cand, LOCALE_NAME_MAX_LENGTH);
            return TRUE;
        }
    }
    else
    {
        if (ResolveLocaleName(cand, resolved, ARRAY_SIZE(resolved)) > 0 && !_wcsicmp(cand, resolved))
        {
            lstrcpynW(out85, resolved, LOCALE_NAME_MAX_LENGTH);
            return TRUE;
        }
    }

    /* Fall back through LOCALE_SPARENT */
    if (region && region[0] &&
        GetLocaleInfoEx(lang, LOCALE_SPARENT, parent, ARRAY_SIZE(parent)) > 0 &&
        parent[0] && _wcsicmp(parent, lang) != 0)
    {
        return try_pair_language_region(parent, region, flags, out85, depth + 1);
    }

    return FALSE;
}

static HRESULT alloc_cotask_str(PCWSTR src, PWSTR *out)
{
    size_t len = wcslen(src);
    PWSTR buf = CoTaskMemAlloc((len + 1) * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;
    memcpy(buf, src, (len + 1) * sizeof(WCHAR));
    *out = buf;
    return S_OK;
}

HRESULT WINAPI GetLocaleFromLanguageAndRegion(PCWSTR language_tag, PCWSTR region_tag,
                                              UINT32 flags, PWSTR *locale_cotaskmem)
{
    WCHAR paired[LOCALE_NAME_MAX_LENGTH], resolved[LOCALE_NAME_MAX_LENGTH];
    BOOL ok = FALSE;

    TRACE("(%s, %s, %#x, %p)\n", debugstr_w(language_tag), debugstr_w(region_tag), flags, locale_cotaskmem);

    if (!locale_cotaskmem) return E_POINTER;
    *locale_cotaskmem = NULL;

    if (!language_tag || !language_tag[0] || !region_tag)
        return E_INVALIDARG;

    if (try_pair_language_region(language_tag, region_tag, flags, paired, 0))
    {
        ok = TRUE;
        if (ok && (flags & 0x04))
        {
            HSTRING hp = NULL;
            BOOL valid = FALSE;
            if (SUCCEEDED(WindowsCreateString(paired, (UINT32)wcslen(paired), &hp)))
            {
                Bcp47IsValid(hp, &valid);
                WindowsDeleteString(hp);
            }
            if (!valid) ok = FALSE;
        }
        if (ok && (flags & 0x08))
        {
            BOOL has_content = FALSE;
            if (FAILED(LanguagesDatabaseHasLocalizedContent(paired, &has_content)) || !has_content)
                ok = FALSE;
        }
    }

    if (ok)
        return alloc_cotask_str(paired, locale_cotaskmem);

    if (flags & 0x01)
    {
        if (ResolveLocaleName(language_tag, resolved, ARRAY_SIZE(resolved)) > 0 && resolved[0])
        {
            HRESULT hr = alloc_cotask_str(resolved, locale_cotaskmem);
            return SUCCEEDED(hr) ? S_FALSE : hr;
        }
    }

    return HRESULT_FROM_WIN32(ERROR_NO_MATCH);
}

static BOOL is_invalid_delim(WCHAR d)
{
    return d == 0 || d == L'-' ||
           (d >= '0' && d <= '9') ||
           (d >= 'A' && d <= 'Z') ||
           (d >= 'a' && d <= 'z');
}

static BOOL CALLBACK enum_regional_locales_cb(LPWSTR name, DWORD flags, LPARAM lparam)
{
    struct wlist *list = (struct wlist *)lparam;
    if (name && name[0] && !wcschr(name, L'_'))
        wlist_push_unique(list, name);
    return TRUE;
}

HRESULT WINAPI GetRegionalFormatList(PCWSTR language_tag, PCWSTR region_tag, PCWSTR language_tags,
                                     WCHAR delimiter, UINT32 flags, BOOL include_unsupported,
                                     PWSTR *format_list_cotaskmem)
{
    struct wlist list;
    WCHAR def_loc[LOCALE_NAME_MAX_LENGTH];
    PWSTR paired = NULL, relevant = NULL;
    HRESULT hr;

    TRACE("(%s, %s, %s, %lc, %#x, %d, %p)\n", debugstr_w(language_tag), debugstr_w(region_tag),
          debugstr_w(language_tags), delimiter, flags, include_unsupported, format_list_cotaskmem);

    if (!format_list_cotaskmem) return E_POINTER;
    *format_list_cotaskmem = NULL;

    if (is_invalid_delim(delimiter)) return E_INVALIDARG;

    wlist_init(&list);

    /* 1. Current user default locale */
    if (GetUserDefaultLocaleName(def_loc, ARRAY_SIZE(def_loc)) > 0 && def_loc[0])
        wlist_push_unique(&list, def_loc);

    /* 2. Paired locale (without fallback flag 0x01) */
    if (language_tag && language_tag[0] && region_tag)
    {
        if (GetLocaleFromLanguageAndRegion(language_tag, region_tag, flags & ~1u, &paired) == S_OK && paired)
        {
            wlist_push_unique(&list, paired);
            CoTaskMemFree(paired);
        }
    }

    /* 3. Supported system specific locales */
    EnumSystemLocalesEx(enum_regional_locales_cb, LOCALE_SPECIFICDATA, (LPARAM)&list, NULL);

    /* 4. Relevant locales from language_tags */
    if (language_tags && language_tags[0])
    {
        if (SUCCEEDED(GetRelevantLocalesFromLanguageTags(language_tags, delimiter, include_unsupported, &relevant)) &&
            relevant)
        {
            wlist_split_unique(&list, relevant, delimiter);
            CoTaskMemFree(relevant);
        }
    }

    hr = wlist_join_cotask(&list, delimiter, format_list_cotaskmem);
    wlist_free(&list);
    return hr;
}

/* ---- Languages Database Hierarchy Queries ---- */

struct db_has_children_ctx
{
    WCHAR target[LOCALE_NAME_MAX_LENGTH];
    BOOL found;
};

static BOOL CALLBACK enum_has_children_cb(LPWSTR name, DWORD flags, LPARAM lparam)
{
    struct db_has_children_ctx *ctx = (struct db_has_children_ctx *)lparam;
    WCHAR parent[LOCALE_NAME_MAX_LENGTH];

    if (!name || !name[0] || wcschr(name, L'_')) return TRUE;
    if (GetLocaleInfoEx(name, LOCALE_SPARENT, parent, ARRAY_SIZE(parent)) > 0 &&
        !_wcsicmp(parent, ctx->target))
    {
        ctx->found = TRUE;
        return FALSE;
    }
    return TRUE;
}

HRESULT WINAPI LanguagesDatabaseHasChildren(HSTRING bcp47_tag, BOOL *has_children)
{
    BOOL has_nul = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;
    struct db_has_children_ctx ctx;
    HSTRING h_norm = NULL;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), has_children);

    if (!has_children) return E_POINTER;
    *has_children = FALSE;

    if (bcp47_tag)
    {
        WindowsStringHasEmbeddedNull(bcp47_tag, &has_nul);
        if (has_nul) return E_INVALIDARG;
    }

    raw = WindowsGetStringRawBuffer(bcp47_tag, &len);
    if (!raw || len == 0)
    {
        *has_children = TRUE; /* root node has top-level children */
        return S_OK;
    }

    if (SUCCEEDED(Bcp47Normalize(bcp47_tag, &h_norm)) && h_norm)
    {
        lstrcpynW(ctx.target, WindowsGetStringRawBuffer(h_norm, NULL), ARRAY_SIZE(ctx.target));
        WindowsDeleteString(h_norm);
    }
    else
    {
        lstrcpynW(ctx.target, raw, ARRAY_SIZE(ctx.target));
    }

    ctx.found = FALSE;
    EnumSystemLocalesEx(enum_has_children_cb, LOCALE_WINDOWS, (LPARAM)&ctx, NULL);
    *has_children = ctx.found;
    return S_OK;
}

HRESULT WINAPI LanguagesDatabaseHasLocalizedContent(PCWSTR bcp47_tag, BOOL *has_localized_content)
{
    HSTRING h_tag = NULL, h_norm = NULL, h_nls = NULL;
    BOOL valid = FALSE, found = FALSE;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_w(bcp47_tag), has_localized_content);

    if (!bcp47_tag || !has_localized_content) return E_POINTER;
    *has_localized_content = FALSE;

    if (!bcp47_tag[0]) return E_INVALIDARG;

    hr = WindowsCreateString(bcp47_tag, (UINT32)wcslen(bcp47_tag), &h_tag);
    if (FAILED(hr)) return hr;

    if (FAILED(Bcp47IsValid(h_tag, &valid)) || !valid)
    {
        WindowsDeleteString(h_tag);
        return E_INVALIDARG;
    }

    if (IsValidLocaleName(bcp47_tag))
        found = TRUE;
    else if (SUCCEEDED(Bcp47Normalize(h_tag, &h_norm)) && h_norm)
    {
        const WCHAR *norm = WindowsGetStringRawBuffer(h_norm, NULL);
        if (norm && IsValidLocaleName(norm)) found = TRUE;
        WindowsDeleteString(h_norm);
    }
    if (!found && SUCCEEDED(Bcp47GetNlsForm(h_tag, &h_nls)) && h_nls)
    {
        const WCHAR *nls = WindowsGetStringRawBuffer(h_nls, NULL);
        if (nls && IsValidLocaleName(nls)) found = TRUE;
        WindowsDeleteString(h_nls);
    }

    WindowsDeleteString(h_tag);
    *has_localized_content = found;
    return S_OK;
}

struct db_entry
{
    WCHAR tag[LOCALE_NAME_MAX_LENGTH];
    WCHAR sort_key[256];
};

struct db_query_ctx
{
    WCHAR parent[LOCALE_NAME_MAX_LENGTH];
    BOOL leaves_only;
    INT sort_order;
    const WCHAR *filter;
    struct db_entry *entries;
    size_t count;
    size_t cap;
};

static BOOL wcsistr_match(const WCHAR *haystack, const WCHAR *needle)
{
    size_t nlen, hlen, i;

    if (!needle || !needle[0]) return TRUE;
    if (!haystack || !haystack[0]) return FALSE;
    nlen = wcslen(needle);
    hlen = wcslen(haystack);
    if (nlen > hlen) return FALSE;
    for (i = 0; i <= hlen - nlen; i++)
    {
        if (!_wcsnicmp(haystack + i, needle, nlen))
            return TRUE;
    }
    return FALSE;
}

static BOOL matches_filter(const WCHAR *tag, const WCHAR *filter)
{
    WCHAR name[256];

    if (!filter || !filter[0]) return TRUE;
    if (wcsistr_match(tag, filter)) return TRUE;
    if (GetLocaleInfoEx(tag, LOCALE_SLOCALIZEDDISPLAYNAME, name, ARRAY_SIZE(name)) > 0 &&
        wcsistr_match(name, filter)) return TRUE;
    if (GetLocaleInfoEx(tag, LOCALE_SENGLISHDISPLAYNAME, name, ARRAY_SIZE(name)) > 0 &&
        wcsistr_match(name, filter)) return TRUE;
    if (GetLocaleInfoEx(tag, LOCALE_SNATIVEDISPLAYNAME, name, ARRAY_SIZE(name)) > 0 &&
        wcsistr_match(name, filter)) return TRUE;
    return FALSE;
}

static BOOL CALLBACK enum_db_query_cb(LPWSTR name, DWORD flags, LPARAM lparam)
{
    struct db_query_ctx *ctx = (struct db_query_ctx *)lparam;
    WCHAR parent[LOCALE_NAME_MAX_LENGTH];
    LCTYPE sort_lctype;

    if (!name || !name[0] || wcschr(name, L'_')) return TRUE;

    if (ctx->leaves_only)
    {
        if (!(flags & LOCALE_SPECIFICDATA)) return TRUE;
    }
    else
    {
        parent[0] = 0;
        GetLocaleInfoEx(name, LOCALE_SPARENT, parent, ARRAY_SIZE(parent));
        if (ctx->parent[0] == 0)
        {
            /* Top-level nodes have empty LOCALE_SPARENT */
            if (parent[0] != 0) return TRUE;
        }
        else
        {
            if (_wcsicmp(parent, ctx->parent) != 0) return TRUE;
        }
    }

    if (!matches_filter(name, ctx->filter)) return TRUE;

    if (ctx->count == ctx->cap)
    {
        size_t ncap = ctx->cap ? ctx->cap * 2 : 32;
        struct db_entry *ne = ctx->entries
            ? HeapReAlloc(GetProcessHeap(), 0, ctx->entries, ncap * sizeof(*ne))
            : HeapAlloc(GetProcessHeap(), 0, ncap * sizeof(*ne));
        if (!ne) return FALSE;
        ctx->entries = ne;
        ctx->cap = ncap;
    }

    lstrcpynW(ctx->entries[ctx->count].tag, name, ARRAY_SIZE(ctx->entries[ctx->count].tag));
    sort_lctype = (ctx->sort_order == 2) ? LOCALE_SLOCALIZEDDISPLAYNAME : LOCALE_SNATIVEDISPLAYNAME;
    if (GetLocaleInfoEx(name, sort_lctype, ctx->entries[ctx->count].sort_key,
                        ARRAY_SIZE(ctx->entries[ctx->count].sort_key)) <= 0)
        lstrcpynW(ctx->entries[ctx->count].sort_key, name, ARRAY_SIZE(ctx->entries[ctx->count].sort_key));
    ctx->count++;
    return TRUE;
}

static int cmp_db_entry(const void *a, const void *b)
{
    const struct db_entry *ea = a, *eb = b;
    int r = _wcsicmp(ea->sort_key, eb->sort_key);
    return r ? r : _wcsicmp(ea->tag, eb->tag);
}

static HRESULT run_db_query(HSTRING parent_tag, BOOL leaves_only, INT sort_order,
                            HSTRING filter_text, WCHAR delimiter, HSTRING *out)
{
    struct db_query_ctx ctx;
    struct wlist result;
    BOOL has_nul = FALSE;
    size_t i;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (sort_order != 2 && sort_order != 4)
        return E_INVALIDARG;

    if (parent_tag)
    {
        WindowsStringHasEmbeddedNull(parent_tag, &has_nul);
        if (has_nul) return E_INVALIDARG;
    }
    if (filter_text)
    {
        WindowsStringHasEmbeddedNull(filter_text, &has_nul);
        if (has_nul) return E_INVALIDARG;
    }

    memset(&ctx, 0, sizeof(ctx));
    ctx.leaves_only = leaves_only;
    ctx.sort_order = sort_order;
    ctx.filter = filter_text ? WindowsGetStringRawBuffer(filter_text, NULL) : NULL;

    if (!leaves_only && parent_tag && !WindowsIsStringEmpty(parent_tag))
    {
        HSTRING h_norm = NULL;
        if (SUCCEEDED(Bcp47Normalize(parent_tag, &h_norm)) && h_norm)
        {
            lstrcpynW(ctx.parent, WindowsGetStringRawBuffer(h_norm, NULL), ARRAY_SIZE(ctx.parent));
            WindowsDeleteString(h_norm);
        }
        else
        {
            lstrcpynW(ctx.parent, WindowsGetStringRawBuffer(parent_tag, NULL), ARRAY_SIZE(ctx.parent));
        }
    }

    EnumSystemLocalesEx(enum_db_query_cb, leaves_only ? LOCALE_SPECIFICDATA : LOCALE_WINDOWS,
                        (LPARAM)&ctx, NULL);

    if (ctx.count > 1)
        qsort(ctx.entries, ctx.count, sizeof(ctx.entries[0]), cmp_db_entry);

    wlist_init(&result);
    for (i = 0; i < ctx.count; i++)
        wlist_push_unique(&result, ctx.entries[i].tag);
    HeapFree(GetProcessHeap(), 0, ctx.entries);

    hr = wlist_join_hstring(&result, delimiter, out);
    wlist_free(&result);
    return hr;
}

HRESULT WINAPI LanguagesDatabaseGetChildLanguages(HSTRING parent_tag, INT sort_order,
                                                  HSTRING filter_text, WCHAR delimiter,
                                                  HSTRING *child_languages)
{
    TRACE("(%s, %d, %s, %lc, %p)\n", debugstr_hstring(parent_tag), sort_order,
          debugstr_hstring(filter_text), delimiter, child_languages);
    return run_db_query(parent_tag, FALSE, sort_order, filter_text, delimiter, child_languages);
}

HRESULT WINAPI LanguagesDatabaseGetLeafLanguages(INT sort_order, HSTRING filter_text,
                                                 WCHAR delimiter, HSTRING *leaf_languages)
{
    TRACE("(%d, %s, %lc, %p)\n", sort_order, debugstr_hstring(filter_text), delimiter, leaf_languages);
    return run_db_query(NULL, TRUE, sort_order, filter_text, delimiter, leaf_languages);
}

/* ---- High-Level User Language Profile Writers ---- */

HRESULT WINAPI EnsureLanguageProfileExists(void)
{
    HKEY hkey;
    DWORD type = 0, size = 0;
    WCHAR loc[LOCALE_NAME_MAX_LENGTH];
    ULONG count = 0, cch = 0;
    BOOL added = FALSE;

    TRACE("()\n");

    if (RegOpenKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW(hkey, L"Languages", NULL, &type, NULL, &size) == ERROR_SUCCESS &&
            type == REG_MULTI_SZ && size > 2 * sizeof(WCHAR))
        {
            RegCloseKey(hkey);
            return S_OK;
        }
        RegCloseKey(hkey);
    }

    SetUserLocaleFromLanguageProfileOptOut();

    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, NULL, &cch) && cch > 0)
    {
        WCHAR *buf = HeapAlloc(GetProcessHeap(), 0, cch * sizeof(WCHAR));
        if (buf)
        {
            if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, buf, &cch))
            {
                const WCHAR *p = buf;
                while (*p)
                {
                    if (SUCCEEDED(AppendUserLanguages(L';', p))) added = TRUE;
                    p += wcslen(p) + 1;
                }
            }
            HeapFree(GetProcessHeap(), 0, buf);
        }
    }

    if (GetUserDefaultLocaleName(loc, ARRAY_SIZE(loc)) > 0 && loc[0])
    {
        if (SUCCEEDED(AppendUserLanguages(L';', loc))) added = TRUE;
    }

    if (!added)
        AppendUserLanguages(L';', L"en-US");

    ClearUserLocaleFromLanguageProfileOptOut();
    return S_OK;
}

static HRESULT validate_hstring_list(HSTRING language_list, WCHAR delimiter, const WCHAR **raw_out, UINT32 *len_out)
{
    BOOL has_nul = FALSE;
    const WCHAR *raw;
    UINT32 len = 0;

    if (!language_list) return E_INVALIDARG;
    WindowsStringHasEmbeddedNull(language_list, &has_nul);
    if (has_nul && delimiter != 0) return E_INVALIDARG;

    raw = WindowsGetStringRawBuffer(language_list, &len);
    if (!raw || len == 0) return E_INVALIDARG;
    *raw_out = raw;
    *len_out = len;
    return S_OK;
}

static HRESULT call_set_user_languages(WCHAR delimiter, HSTRING language_list, BOOL core, BOOL skip_speller)
{
    const WCHAR *raw;
    UINT32 len = 0;
    WCHAR *nul_buf = NULL;
    const WCHAR *arg;
    HRESULT hr;

    hr = validate_hstring_list(language_list, delimiter, &raw, &len);
    if (FAILED(hr)) return hr;

    if (delimiter == 0)
    {
        /* Guarantee double-NUL termination for delimiter == 0 multi-string */
        nul_buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ((SIZE_T)len + 2) * sizeof(WCHAR));
        if (!nul_buf) return E_OUTOFMEMORY;
        memcpy(nul_buf, raw, (SIZE_T)len * sizeof(WCHAR));
        arg = nul_buf;
    }
    else
    {
        arg = raw;
    }

    if (core)
        hr = SetUserLanguagesInternalCore(delimiter, arg, skip_speller);
    else
        hr = SetUserLanguagesInternal(delimiter, arg);

    HeapFree(GetProcessHeap(), 0, nul_buf);
    return hr;
}

HRESULT WINAPI SetUserLanguages(WCHAR delimiter, HSTRING language_list)
{
    TRACE("(%lc, %s)\n", delimiter, debugstr_hstring(language_list));
    return call_set_user_languages(delimiter, language_list, FALSE, FALSE);
}

HRESULT WINAPI SetUserLanguagesCore(WCHAR delimiter, HSTRING language_list)
{
    TRACE("(%lc, %s)\n", delimiter, debugstr_hstring(language_list));
    return call_set_user_languages(delimiter, language_list, TRUE, FALSE);
}

HRESULT WINAPI SetUserLanguagesNoSpeller(WCHAR delimiter, HSTRING language_list)
{
    TRACE("(%lc, %s)\n", delimiter, debugstr_hstring(language_list));
    return call_set_user_languages(delimiter, language_list, TRUE, TRUE);
}
