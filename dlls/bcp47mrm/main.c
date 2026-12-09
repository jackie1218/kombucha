/*
 * Clean-room implementation of bcp47mrm.dll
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

#include "wine/debug.h"
#include "bcp47_core.h"

WINE_DEFAULT_DEBUG_CHANNEL(bcp47mrm);

static const WCHAR desktop_key_path[]     = L"Control Panel\\Desktop";
static const WCHAR app_overrides_prefix[] = L"Control Panel\\International\\User Profile\\AppOverrides\\";

HRESULT WINAPI Bcp47GetDistanceCString(PCWSTR tag1, PCWSTR tag2, INT *distance)
{
    struct bcp47_tag t1, t2;

    TRACE("(%s, %s, %p)\n", debugstr_w(tag1), debugstr_w(tag2), distance);

    if (!tag1 || !tag2 || !distance) return E_POINTER;
    *distance = 0;

    bcp47_parse_w(tag1, wcslen(tag1), &t1);
    bcp47_parse_w(tag2, wcslen(tag2), &t2);
    *distance = bcp47_get_distance_parsed(&t1, &t2);
    return S_OK;
}

HRESULT WINAPI Bcp47GetNeutralFormCString(PCWSTR bcp47_tag, PWSTR neutral_tag85)
{
    struct bcp47_tag tag;

    TRACE("(%s, %p)\n", debugstr_w(bcp47_tag), neutral_tag85);

    if (!bcp47_tag || !neutral_tag85) return E_POINTER;
    neutral_tag85[0] = 0;

    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    if (!tag.well_formed || tag.has_dup_singleton)
        return E_INVALIDARG;

    return bcp47_format_tag(&tag, BCP47_FMT_LANGUAGE | BCP47_FMT_EXTLANG | BCP47_FMT_SCRIPT,
                            neutral_tag85, LOCALE_NAME_MAX_LENGTH, NULL);
}

HRESULT WINAPI Bcp47IsValid(HSTRING bcp47_tag, BOOL *is_valid)
{
    struct bcp47_tag tag;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), is_valid);

    if (!is_valid) return E_POINTER;
    *is_valid = FALSE;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, FALSE);
    if (FAILED(hr)) return S_OK; /* embedded NUL -> S_OK with *is_valid = FALSE */

    *is_valid = tag.valid;
    return S_OK;
}

INT WINAPI CompareBcp47Tags(PCWSTR tag1, PCWSTR tag2)
{
    TRACE("(%s, %s)\n", debugstr_w(tag1), debugstr_w(tag2));
    return bcp47_compare_tags(tag1, tag2);
}

HRESULT WINAPI FormatLanguageTag(PCWSTR bcp47_tag, UINT32 flags, SIZE_T cch_out, PWSTR out_buf)
{
    struct bcp47_tag tag;

    TRACE("(%s, %#x, %Iu, %p)\n", debugstr_w(bcp47_tag), flags, cch_out, out_buf);

    if (!bcp47_tag || !out_buf) return E_POINTER;
    if (cch_out > 0) out_buf[0] = 0;

    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    if (!tag.well_formed || tag.has_dup_singleton)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    return bcp47_format_tag(&tag, flags, out_buf, cch_out, NULL);
}

HRESULT WINAPI FormatLanguageList(PCWSTR in_list, WCHAR in_delim, UINT32 flags, WCHAR out_delim,
                                  SIZE_T *pcch_out, PWSTR out_buf)
{
    struct bcp47_strlist raw_list, fmt_list;
    WCHAR *joined = NULL;
    size_t i, required = 0;
    HRESULT hr;

    TRACE("(%s, %lc, %#x, %lc, %p, %p)\n", debugstr_w(in_list), in_delim, flags, out_delim, pcch_out, out_buf);

    if (!in_list || !pcch_out) return E_POINTER;

    if (out_buf)
    {
        if (out_delim == 0 && *pcch_out < 2) return E_INVALIDARG;
        if (out_delim != 0 && *pcch_out == 0) return E_INVALIDARG;
    }

    bcp47_strlist_init(&raw_list);
    bcp47_strlist_init(&fmt_list);
    bcp47_strlist_split(&raw_list, in_list, in_delim);

    for (i = 0; i < raw_list.count; i++)
    {
        struct bcp47_tag tag;
        WCHAR buf[LOCALE_NAME_MAX_LENGTH];
        bcp47_parse_w(raw_list.items[i], wcslen(raw_list.items[i]), &tag);
        if (!tag.well_formed || tag.has_dup_singleton)
        {
            bcp47_strlist_free(&fmt_list);
            bcp47_strlist_free(&raw_list);
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        }
        hr = bcp47_format_tag(&tag, flags, buf, ARRAY_SIZE(buf), NULL);
        if (SUCCEEDED(hr) && buf[0])
            bcp47_strlist_push(&fmt_list, buf);
    }
    bcp47_strlist_free(&raw_list);

    hr = bcp47_strlist_join_alloc(&fmt_list, out_delim, &joined, &required);
    bcp47_strlist_free(&fmt_list);
    if (FAILED(hr)) return hr;

    if (!out_buf)
    {
        *pcch_out = required;
        HeapFree(GetProcessHeap(), 0, joined);
        return S_OK;
    }

    if (*pcch_out < required)
    {
        *pcch_out = required;
        out_buf[0] = 0;
        if (out_delim == 0) out_buf[1] = 0;
        HeapFree(GetProcessHeap(), 0, joined);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    memcpy(out_buf, joined, required * sizeof(WCHAR));
    *pcch_out = required;
    HeapFree(GetProcessHeap(), 0, joined);
    return S_OK;
}

static void extract_package_family_name(PCWSTR package_name, WCHAR *out, size_t cch_out)
{
    const WCHAR *first_us, *last_us;

    out[0] = 0;
    if (!package_name || !package_name[0]) return;

    /* Full name has 4 underscores: Name_Version_Arch_ResourceId_PublisherId -> Name_PublisherId */
    first_us = wcschr(package_name, L'_');
    last_us = wcsrchr(package_name, L'_');
    if (first_us && last_us && first_us != last_us)
    {
        size_t name_len = (size_t)(first_us - package_name);
        size_t pub_len = wcslen(last_us); /* includes leading '_' */
        if (name_len + pub_len < cch_out)
        {
            memcpy(out, package_name, name_len * sizeof(WCHAR));
            memcpy(out + name_len, last_us, (pub_len + 1) * sizeof(WCHAR));
            return;
        }
    }

    lstrcpynW(out, package_name, (int)cch_out);
}

static void get_app_or_user_languages(PCWSTR package_name, struct bcp47_strlist *out)
{
    WCHAR pfn[128], path[256];
    HKEY hkey;
    struct bcp47_strlist manifest_list, user_list, resolved_list;
    size_t i;

    pfn[0] = 0;
    if (package_name && package_name[0])
    {
        extract_package_family_name(package_name, pfn, ARRAY_SIZE(pfn));
    }
    else if (bcp47_is_packaged_process())
    {
        typedef LONG (WINAPI *pGetCurrentPackageFamilyName)(UINT32 *, PWSTR);
        HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
        pGetCurrentPackageFamilyName fn = k32 ? (pGetCurrentPackageFamilyName)GetProcAddress(k32, "GetCurrentPackageFamilyName") : NULL;
        UINT32 len = ARRAY_SIZE(pfn);
        if (fn && fn(&len, pfn) != ERROR_SUCCESS) pfn[0] = 0;
    }

    bcp47_strlist_init(&manifest_list);
    bcp47_strlist_init(&user_list);
    bcp47_strlist_init(&resolved_list);

    if (pfn[0] && wcslen(app_overrides_prefix) + wcslen(pfn) < ARRAY_SIZE(path))
    {
        wcscpy(path, app_overrides_prefix);
        wcscat(path, pfn);
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
        {
            WCHAR ov[LOCALE_NAME_MAX_LENGTH];
            DWORD type = 0, sz = sizeof(ov);
            ov[0] = 0;
            if (RegQueryValueExW(hkey, L"LanguageOverride", NULL, &type, (BYTE *)ov, &sz) == ERROR_SUCCESS &&
                type == REG_SZ && sz >= sizeof(WCHAR))
            {
                size_t cch = sz / sizeof(WCHAR);
                if (cch >= ARRAY_SIZE(ov)) cch = ARRAY_SIZE(ov) - 1;
                ov[cch] = 0;
                if (ov[0])
                    bcp47_strlist_push_unique(out, ov);
            }
            type = 0;
            sz = 0;
            if (RegQueryValueExW(hkey, L"ManifestLanguages", NULL, &type, NULL, &sz) == ERROR_SUCCESS &&
                type == REG_MULTI_SZ && sz >= sizeof(WCHAR))
            {
                WCHAR *buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sz + 2 * sizeof(WCHAR));
                if (buf)
                {
                    if (RegQueryValueExW(hkey, L"ManifestLanguages", NULL, &type, (BYTE *)buf, &sz) == ERROR_SUCCESS)
                        bcp47_strlist_split(&manifest_list, buf, 0);
                    HeapFree(GetProcessHeap(), 0, buf);
                }
            }
            RegCloseKey(hkey);
        }
    }

    bcp47_get_current_user_languages(&user_list);
    if (manifest_list.count > 0)
    {
        bcp47_resolve_languages_list(&manifest_list, &user_list, &resolved_list);
        for (i = 0; i < resolved_list.count; i++)
            bcp47_strlist_push_unique(out, resolved_list.items[i]);
    }
    else
    {
        for (i = 0; i < user_list.count; i++)
            bcp47_strlist_push_unique(out, user_list.items[i]);
    }

    bcp47_strlist_free(&resolved_list);
    bcp47_strlist_free(&user_list);
    bcp47_strlist_free(&manifest_list);
}

HRESULT WINAPI GetApplicationLanguagesWithUserLanguagesFallback(PCWSTR package_name, SIZE_T *pcch_out, PWSTR out_buf)
{
    struct bcp47_strlist list;
    WCHAR *joined = NULL;
    HRESULT hr;

    TRACE("(%s, %p, %p)\n", debugstr_w(package_name), pcch_out, out_buf);

    if (!pcch_out) return E_POINTER;

    bcp47_strlist_init(&list);
    get_app_or_user_languages(package_name, &list);

    hr = bcp47_strlist_join_alloc(&list, L';', &joined, NULL);
    bcp47_strlist_free(&list);
    if (FAILED(hr)) return hr;

    hr = FormatLanguageList(joined, L';', BCP47_FMT_FULL, L';', pcch_out, out_buf);
    HeapFree(GetProcessHeap(), 0, joined);
    return hr;
}

HRESULT WINAPI GetLanguageDirectionality(PCWSTR bcp47_tag, INT *directionality)
{
    struct bcp47_tag tag;

    TRACE("(%s, %p)\n", debugstr_w(bcp47_tag), directionality);

    if (!bcp47_tag || !directionality) return E_POINTER;
    *directionality = -1;

    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    if (!tag.well_formed || tag.has_dup_singleton)
        return E_INVALIDARG;

    *directionality = tag.valid ? tag.directionality : -1;
    return S_OK;
}

HRESULT WINAPI GetApplicationLayoutDirection(PCWSTR package_name, INT *directionality)
{
    struct bcp47_strlist langs;
    size_t i;

    TRACE("(%s, %p)\n", debugstr_w(package_name), directionality);

    if (!directionality) return E_POINTER;
    *directionality = -1;

    if (!package_name && !bcp47_is_packaged_process())
        return HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE);

    bcp47_strlist_init(&langs);
    get_app_or_user_languages(package_name, &langs);

    for (i = 0; i < langs.count; i++)
    {
        struct bcp47_tag tag;
        bcp47_parse_w(langs.items[i], wcslen(langs.items[i]), &tag);
        if (tag.valid && tag.directionality >= 0)
        {
            *directionality = tag.directionality;
            break;
        }
    }

    bcp47_strlist_free(&langs);
    return (*directionality >= 0) ? S_OK : E_FAIL;
}

HRESULT WINAPI GetClosenessOfUnIsoRegionTags(PCWSTR region1, PCWSTR region2, double *closeness)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(region1), debugstr_w(region2), closeness);
    return bcp47_region_get_closeness(region1, region2, closeness);
}

USHORT WINAPI GetCompositeRegionCode(PCWSTR region_tag)
{
    TRACE("(%s)\n", debugstr_w(region_tag));
    return bcp47_region_get_code(region_tag);
}

USHORT WINAPI GetParentCompositeRegionCode(UINT32 region_code)
{
    TRACE("(%u)\n", region_code);
    return bcp47_region_get_parent(region_code);
}

HRESULT WINAPI GetDistanceOfClosestLanguageInList(PCWSTR target_tag, PCWSTR language_list,
                                                  WCHAR delimiter, double *score)
{
    struct bcp47_tag target;
    struct bcp47_strlist entries;
    size_t i;
    int best_idx = -1;
    double best_sim = -1.0;
    BOOL any_valid = FALSE;
    BOOL target_is_und;

    TRACE("(%s, %s, %lc, %p)\n", debugstr_w(target_tag), debugstr_w(language_list), delimiter, score);

    if (!target_tag || !language_list || !score) return E_POINTER;
    *score = 0.0;

    if (wcslen(target_tag) >= LOCALE_NAME_MAX_LENGTH)
        return E_INVALIDARG;

    bcp47_parse_w(target_tag, wcslen(target_tag), &target);
    target_is_und = target.valid && !strcmp(target.lang, "und");

    bcp47_strlist_init(&entries);
    bcp47_strlist_split(&entries, language_list, delimiter);

    for (i = 0; i < entries.count; i++)
    {
        if (wcslen(entries.items[i]) >= LOCALE_NAME_MAX_LENGTH)
        {
            bcp47_strlist_free(&entries);
            return E_INVALIDARG;
        }
    }

    for (i = 0; i < entries.count; i++)
    {
        struct bcp47_tag cand;
        double sim = 0.0;
        bcp47_parse_w(entries.items[i], wcslen(entries.items[i]), &cand);
        if (SUCCEEDED(bcp47_get_similarity(&target, &cand, &sim)))
        {
            any_valid = TRUE;
            if (sim > best_sim)
            {
                best_sim = sim;
                best_idx = (int)i;
            }
            if (best_sim >= 0.80 || target_is_und)
                break;
        }
    }

    bcp47_strlist_free(&entries);

    if (!any_valid)
        return HRESULT_FROM_WIN32(ERROR_NO_MATCH);

    if (best_sim >= 0.50)
    {
        if (best_idx < 7)
            *score = (9 - best_idx) * 0.1 + best_sim / 10.0;
        else if (best_idx < 12)
            *score = (12 - best_idx) * 0.05 + best_sim / 20.0;
        else
            *score = best_sim / 20.0;
    }

    return S_OK;
}

HRESULT WINAPI GetMrtDisplayLanguageList(WCHAR delimiter, HSTRING *display_languages)
{
    ULONG num_langs = 0, cch = 86;
    WCHAR *buf;
    struct bcp47_strlist list;
    HKEY hkey;
    HRESULT hr;

    TRACE("(%lc, %p)\n", delimiter, display_languages);

    if (!display_languages) return E_POINTER;
    *display_languages = NULL;

    buf = HeapAlloc(GetProcessHeap(), 0, cch * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;

    if (!GetThreadPreferredUILanguages(MUI_LANGUAGE_NAME | MUI_MERGE_USER_FALLBACK | MUI_MERGE_SYSTEM_FALLBACK,
                                       &num_langs, buf, &cch))
    {
        if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && cch > 0)
        {
            WCHAR *nbuf = HeapReAlloc(GetProcessHeap(), 0, buf, cch * sizeof(WCHAR));
            if (!nbuf)
            {
                HeapFree(GetProcessHeap(), 0, buf);
                return E_OUTOFMEMORY;
            }
            buf = nbuf;
            if (!GetThreadPreferredUILanguages(MUI_LANGUAGE_NAME | MUI_MERGE_USER_FALLBACK | MUI_MERGE_SYSTEM_FALLBACK,
                                               &num_langs, buf, &cch))
            {
                HeapFree(GetProcessHeap(), 0, buf);
                return E_UNEXPECTED;
            }
        }
        else
        {
            HeapFree(GetProcessHeap(), 0, buf);
            return E_UNEXPECTED;
        }
    }

    bcp47_strlist_init(&list);
    {
        const WCHAR *p = buf;
        while (*p)
        {
            struct bcp47_tag tag;
            WCHAR norm[LOCALE_NAME_MAX_LENGTH];
            bcp47_parse_w(p, wcslen(p), &tag);
            if (tag.well_formed && !tag.has_dup_singleton &&
                SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
                bcp47_strlist_push_unique(&list, norm);
            p += wcslen(p) + 1;
        }
    }
    HeapFree(GetProcessHeap(), 0, buf);

    if (list.count == 0)
    {
        bcp47_strlist_free(&list);
        return E_UNEXPECTED;
    }

    /* Check HKCU\Control Panel\Desktop\PreviousPreferredUILanguages */
    if (RegOpenKeyExW(HKEY_CURRENT_USER, desktop_key_path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        DWORD type = 0, sz = 0;
        if (RegQueryValueExW(hkey, L"PreviousPreferredUILanguages", NULL, &type, NULL, &sz) == ERROR_SUCCESS &&
            (type == REG_MULTI_SZ || type == REG_SZ) && sz >= sizeof(WCHAR))
        {
            WCHAR *pbuf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sz + 2 * sizeof(WCHAR));
            if (pbuf)
            {
                if (RegQueryValueExW(hkey, L"PreviousPreferredUILanguages", NULL, &type, (BYTE *)pbuf, &sz) == ERROR_SUCCESS &&
                    pbuf[0])
                {
                    struct bcp47_tag ptag, first_tag;
                    WCHAR pnorm[LOCALE_NAME_MAX_LENGTH];
                    bcp47_parse_w(pbuf, wcslen(pbuf), &ptag);
                    if (ptag.well_formed && !ptag.has_dup_singleton &&
                        SUCCEEDED(bcp47_format_tag(&ptag, BCP47_FMT_FULL, pnorm, ARRAY_SIZE(pnorm), NULL)))
                    {
                        BOOL exists = FALSE;
                        size_t i, insert_pos = list.count;
                        for (i = 0; i < list.count; i++)
                            if (!_wcsicmp(list.items[i], pnorm)) { exists = TRUE; break; }
                        if (!exists)
                        {
                            bcp47_parse_w(list.items[0], wcslen(list.items[0]), &first_tag);
                            for (i = 0; i < list.count; i++)
                            {
                                struct bcp47_tag cur;
                                bcp47_parse_w(list.items[i], wcslen(list.items[i]), &cur);
                                if (bcp47_get_distance_parsed(&first_tag, &cur) >= 26)
                                {
                                    insert_pos = i;
                                    break;
                                }
                            }
                            if (bcp47_strlist_push(&list, pnorm))
                            {
                                WCHAR *added = list.items[list.count - 1];
                                memmove(&list.items[insert_pos + 1], &list.items[insert_pos],
                                        (list.count - 1 - insert_pos) * sizeof(WCHAR *));
                                list.items[insert_pos] = added;
                            }
                        }
                    }
                }
                HeapFree(GetProcessHeap(), 0, pbuf);
            }
        }
        RegCloseKey(hkey);
    }

    hr = bcp47_strlist_join_hstring(&list, delimiter, display_languages);
    bcp47_strlist_free(&list);
    return hr;
}

BOOLEAN WINAPI IsValidTag(PCWSTR bcp47_tag)
{
    struct bcp47_tag tag;

    TRACE("(%s)\n", debugstr_w(bcp47_tag));

    if (!bcp47_tag) return FALSE;
    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    return tag.valid ? TRUE : FALSE;
}

BOOLEAN WINAPI IsValidUnIsoRegionTag(PCWSTR region_tag)
{
    TRACE("(%s)\n", debugstr_w(region_tag));
    return bcp47_region_is_valid(region_tag);
}

BOOLEAN WINAPI IsWellFormedTag(PCWSTR bcp47_tag)
{
    struct bcp47_tag tag;

    TRACE("(%s)\n", debugstr_w(bcp47_tag));

    if (!bcp47_tag) return FALSE;
    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    return tag.well_formed ? TRUE : FALSE;
}
