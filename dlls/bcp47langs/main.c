/*
 * Clean-room implementation of bcp47langs.dll
 *
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "winnls.h"
#include "objbase.h"
#include "sddl.h"
#include "winstring.h"
#include "roerrorapi.h"
#include "activation.h"
#include "bcp47langs.h"

#include "wine/debug.h"
#include "bcp47_core.h"

WINE_DEFAULT_DEBUG_CHANNEL(bcp47langs);

static const WCHAR user_profile_key_path[] = L"Control Panel\\International\\User Profile";
static const WCHAR desktop_key_path[]      = L"Control Panel\\Desktop";
static const WCHAR app_overrides_prefix[]  = L"Control Panel\\International\\User Profile\\AppOverrides\\";

/* ---- Internal helpers ---- */

static HRESULT create_hstring_from_wstr(const WCHAR *str, HSTRING *out)
{
    *out = NULL;
    if (!str || !str[0]) return S_OK;
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

static HRESULT format_hstring_api(HSTRING bcp47_tag, UINT32 flags, HSTRING *out)
{
    struct bcp47_tag tag;
    WCHAR buf[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    hr = bcp47_format_tag(&tag, flags, buf, ARRAY_SIZE(buf), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    return create_hstring_from_wstr(buf, out);
}

static HRESULT write_reg_multi_sz(HKEY hkey, const WCHAR *val_name, const struct bcp47_strlist *list)
{
    WCHAR *buf;
    size_t cch;
    LONG err;
    HRESULT hr;

    hr = bcp47_strlist_join_alloc(list, 0, &buf, &cch);
    if (FAILED(hr)) return hr;

    err = RegSetValueExW(hkey, val_name, 0, REG_MULTI_SZ, (const BYTE *)buf, (DWORD)(cch * sizeof(WCHAR)));
    HeapFree(GetProcessHeap(), 0, buf);
    return err == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(err);
}

static HRESULT read_reg_first_tag(HKEY root, const WCHAR *subkey, const WCHAR *val_name, HSTRING *out)
{
    HKEY hkey;
    DWORD type = 0, size = 0;
    WCHAR *buf;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hkey) != ERROR_SUCCESS)
        return S_OK;

    if (RegQueryValueExW(hkey, val_name, NULL, &type, NULL, &size) == ERROR_SUCCESS &&
        (type == REG_MULTI_SZ || type == REG_SZ) && size >= sizeof(WCHAR))
    {
        buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size + 2 * sizeof(WCHAR));
        if (!buf)
        {
            RegCloseKey(hkey);
            return E_OUTOFMEMORY;
        }
        if (RegQueryValueExW(hkey, val_name, NULL, &type, (BYTE *)buf, &size) == ERROR_SUCCESS && buf[0])
        {
            struct bcp47_tag tag;
            WCHAR norm[LOCALE_NAME_MAX_LENGTH];
            bcp47_parse_w(buf, wcslen(buf), &tag);
            if (tag.well_formed && !tag.has_dup_singleton &&
                SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
                hr = create_hstring_from_wstr(norm, out);
            else
                hr = create_hstring_from_wstr(buf, out);
        }
        HeapFree(GetProcessHeap(), 0, buf);
    }

    RegCloseKey(hkey);
    return hr;
}

static BOOL is_sid_current_user(PSID sid)
{
    HANDLE token;
    DWORD size = 0;
    TOKEN_USER *tu;
    BOOL match = FALSE;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return FALSE;

    GetTokenInformation(token, TokenUser, NULL, 0, &size);
    if (size && (tu = HeapAlloc(GetProcessHeap(), 0, size)))
    {
        if (GetTokenInformation(token, TokenUser, tu, size, &size))
            match = EqualSid(sid, tu->User.Sid);
        HeapFree(GetProcessHeap(), 0, tu);
    }
    CloseHandle(token);
    return match;
}

static HRESULT open_user_hive_for_sid(PSID sid, HKEY *hkey_out, BOOL *should_close)
{
    LPWSTR sid_str = NULL;
    LONG err;

    *hkey_out = NULL;
    *should_close = FALSE;

    if (!sid)
    {
        *hkey_out = HKEY_CURRENT_USER;
        return S_OK;
    }

    if (!IsValidSid(sid))
        return E_INVALIDARG;

    if (ConvertSidToStringSidW(sid, &sid_str))
    {
        err = RegOpenKeyExW(HKEY_USERS, sid_str, 0, KEY_READ, hkey_out);
        LocalFree(sid_str);
        if (err == ERROR_SUCCESS)
        {
            *should_close = TRUE;
            return S_OK;
        }
    }

    if (is_sid_current_user(sid))
    {
        *hkey_out = HKEY_CURRENT_USER;
        return S_OK;
    }

    if (IsWellKnownSid(sid, WinLocalSystemSid))
        return S_FALSE;

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

static HRESULT resolve_package_family_name(PCWSTR package_family_name, WCHAR *out, size_t cch_out)
{
    typedef LONG (WINAPI *pGetCurrentPackageFamilyName)(UINT32 *, PWSTR);

    if (package_family_name)
    {
        size_t len = wcslen(package_family_name);
        if (len == 0 || len >= cch_out) return E_INVALIDARG;
        memcpy(out, package_family_name, (len + 1) * sizeof(WCHAR));
        return S_OK;
    }

    if (!bcp47_is_packaged_process())
        return HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE);

    {
        HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
        pGetCurrentPackageFamilyName fn = k32 ? (pGetCurrentPackageFamilyName)GetProcAddress(k32, "GetCurrentPackageFamilyName") : NULL;
        UINT32 len = (UINT32)cch_out;
        LONG err;

        if (!fn) return HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE);
        err = fn(&len, out);
        if (err != ERROR_SUCCESS) return HRESULT_FROM_WIN32(err);
    }
    return S_OK;
}

static HRESULT open_app_override_key(PCWSTR pfn, REGSAM access, BOOL create, HKEY *hkey_out)
{
    WCHAR path[256];
    LONG err;

    if (wcslen(app_overrides_prefix) + wcslen(pfn) >= ARRAY_SIZE(path))
        return E_INVALIDARG;

    wcscpy(path, app_overrides_prefix);
    wcscat(path, pfn);

    if (create)
        err = RegCreateKeyExW(HKEY_CURRENT_USER, path, 0, NULL, 0, access, NULL, hkey_out, NULL);
    else
        err = RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, access, hkey_out);
    return err == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(err);
}

static BOOL is_transient_lcid_val(LCID lcid)
{
    return lcid >= 0x2000 && lcid <= 0x4C00 && (lcid & 0x3FF) == 0;
}

static HRESULT bcp47_from_lcid_buf(LCID lcid, WCHAR *out, size_t cch_out)
{
    WCHAR loc_buf[LOCALE_NAME_MAX_LENGTH];
    struct bcp47_tag tag;
    WCHAR *underscore;

    if (!out || !cch_out) return E_INVALIDARG;
    out[0] = 0;

    if (lcid == 0 || lcid == LOCALE_INVARIANT || lcid == 0x1400)
        return E_INVALIDARG;

    /* Transient LCID resolution */
    if (is_transient_lcid_val(lcid))
    {
        HKEY hkey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
        {
            DWORD idx = 0;
            WCHAR subname[LOCALE_NAME_MAX_LENGTH];
            DWORD sublen = ARRAY_SIZE(subname);
            while (RegEnumKeyExW(hkey, idx++, subname, &sublen, NULL, NULL, NULL, NULL) == ERROR_SUCCESS)
            {
                HKEY subkey;
                if (RegOpenKeyExW(hkey, subname, 0, KEY_READ, &subkey) == ERROR_SUCCESS)
                {
                    DWORD val = 0, type = 0, sz = sizeof(val);
                    if (RegQueryValueExW(subkey, L"TransientLangId", NULL, &type, (BYTE *)&val, &sz) == ERROR_SUCCESS &&
                        type == REG_DWORD && (WORD)val == (WORD)lcid)
                    {
                        RegCloseKey(subkey);
                        RegCloseKey(hkey);
                        bcp47_parse_w(subname, wcslen(subname), &tag);
                        if (tag.well_formed && !tag.has_dup_singleton)
                            return bcp47_format_tag(&tag, BCP47_FMT_FULL, out, cch_out, NULL);
                        lstrcpynW(out, subname, (int)cch_out);
                        return wcslen(subname) < cch_out ? S_OK : HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
                    }
                    RegCloseKey(subkey);
                }
                sublen = ARRAY_SIZE(subname);
            }
            RegCloseKey(hkey);
        }

        /* Fallback transient private-use tags */
        {
            static const WCHAR * const fallbacks[] = { L"qaa-Latn", L"qab-Latn", L"qac-Latn", L"qad-Latn" };
            DWORD slot = (lcid - 0x2000) / 0x400;
            if (slot < ARRAY_SIZE(fallbacks))
            {
                size_t flen = wcslen(fallbacks[slot]);
                lstrcpynW(out, fallbacks[slot], (int)cch_out);
                return flen < cch_out ? S_OK : HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
            }
            return E_INVALIDARG;
        }
    }

    if (LCIDToLocaleName((WORD)lcid, loc_buf, ARRAY_SIZE(loc_buf), LOCALE_ALLOW_NEUTRAL_NAMES) <= 0)
        return E_INVALIDARG;

    if ((underscore = wcschr(loc_buf, L'_')))
        *underscore = 0;

    /* Chinese LCID special script matching against user preferred languages */
    if ((lcid & 0x3FF) == LANG_CHINESE)
    {
        const char *want_script = (lcid == 0x0404 || lcid == 0x0C04 || lcid == 0x1404 || lcid == 0x7C04) ? "Hant" : "Hans";
        struct bcp47_strlist user_langs;
        size_t i;

        bcp47_strlist_init(&user_langs);
        bcp47_get_user_languages_from_hkey(HKEY_CURRENT_USER, &user_langs);
        for (i = 0; i < user_langs.count; i++)
        {
            struct bcp47_tag ut;
            bcp47_parse_w(user_langs.items[i], wcslen(user_langs.items[i]), &ut);
            if (ut.valid && !strcmp(ut.lang, "zh") && !strcmp(ut.script, want_script))
            {
                size_t ulen = wcslen(user_langs.items[i]);
                lstrcpynW(out, user_langs.items[i], (int)cch_out);
                bcp47_strlist_free(&user_langs);
                return ulen < cch_out ? S_OK : HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
            }
        }
        bcp47_strlist_free(&user_langs);
    }

    bcp47_parse_w(loc_buf, wcslen(loc_buf), &tag);
    if (!tag.well_formed) return E_INVALIDARG;
    {
        WCHAR norm[LOCALE_NAME_MAX_LENGTH];
        HRESULT hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
        if (FAILED(hr)) return E_INVALIDARG;
        lstrcpynW(out, norm, (int)cch_out);
        return wcslen(norm) < cch_out ? S_OK : HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
}

static HRESULT bcp47_get_nls_form_buf(const struct bcp47_tag *tag, WCHAR *out, size_t cch_out)
{
    WCHAR norm[LOCALE_NAME_MAX_LENGTH], resolved[LOCALE_NAME_MAX_LENGTH];
    DWORD is_neutral = 0;
    BOOL got_info;
    HRESULT hr;

    hr = bcp47_format_tag(tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    got_info = GetLocaleInfoEx(norm, LOCALE_INEUTRAL | LOCALE_RETURN_NUMBER,
                               (WCHAR *)&is_neutral, sizeof(is_neutral) / sizeof(WCHAR)) > 0;

    if (ResolveLocaleName(norm, resolved, ARRAY_SIZE(resolved)) > 0 && resolved[0])
    {
        struct bcp47_tag res_tag;
        bcp47_parse_w(resolved, wcslen(resolved), &res_tag);
        if ((got_info && is_neutral == 1) || bcp47_get_distance_parsed(tag, &res_tag) == 0)
        {
            lstrcpynW(out, resolved, (int)cch_out);
            return wcslen(resolved) < cch_out ? S_OK : HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        }
    }

    lstrcpynW(out, norm, (int)cch_out);
    return wcslen(norm) < cch_out ? S_OK : HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
}

/* ---- Core BCP-47 Public Exports ---- */

HRESULT WINAPI Bcp47IsWellFormed(HSTRING bcp47_tag, BOOL *is_well_formed)
{
    struct bcp47_tag tag;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), is_well_formed);

    if (!is_well_formed) return E_POINTER;
    *is_well_formed = FALSE;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, FALSE);
    if (FAILED(hr)) return hr;

    *is_well_formed = tag.well_formed;
    return S_OK;
}

HRESULT WINAPI Bcp47Normalize(HSTRING bcp47_tag, HSTRING *normalized_tag)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), normalized_tag);
    return format_hstring_api(bcp47_tag, BCP47_FMT_FULL, normalized_tag);
}

HRESULT WINAPI Bcp47GetIsoLanguageCode(HSTRING bcp47_tag, HSTRING *language_code)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), language_code);
    return format_hstring_api(bcp47_tag, BCP47_FMT_LANGUAGE, language_code);
}

HRESULT WINAPI Bcp47GetIsoScriptCode(HSTRING bcp47_tag, HSTRING *script_code)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), script_code);
    return format_hstring_api(bcp47_tag, BCP47_FMT_SCRIPT | BCP47_FMT_FORCE_SCRIPT, script_code);
}

HRESULT WINAPI Bcp47GetUnIsoRegionCode(HSTRING bcp47_tag, HSTRING *region_code)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), region_code);
    return format_hstring_api(bcp47_tag, BCP47_FMT_REGION, region_code);
}

void * WINAPI bcp47_get_un_iso_region_code_32(void *ret_buf)
{
    FIXME("(%p): stub\n", ret_buf);
    if (ret_buf) memset(ret_buf, 0, 24);
    return ret_buf;
}

void * WINAPI bcp47_get_un_iso_region_code_64(void *tag_obj, void *ret_buf)
{
    FIXME("(%p, %p): stub\n", tag_obj, ret_buf);
    if (ret_buf) memset(ret_buf, 0, 32);
    return ret_buf;
}

HRESULT WINAPI Bcp47GetNeutralForm(HSTRING bcp47_tag, HSTRING *neutral_tag)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), neutral_tag);
    return format_hstring_api(bcp47_tag, BCP47_FMT_LANGUAGE | BCP47_FMT_EXTLANG | BCP47_FMT_SCRIPT, neutral_tag);
}

HRESULT WINAPI Bcp47GetMuiForm(HSTRING bcp47_tag, HSTRING *mui_tag)
{
    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), mui_tag);
    return format_hstring_api(bcp47_tag, BCP47_FMT_MUI, mui_tag);
}

HRESULT WINAPI Bcp47GetNlsForm(HSTRING bcp47_tag, HSTRING *nls_tag)
{
    struct bcp47_tag tag;
    WCHAR buf[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), nls_tag);

    if (!nls_tag) return E_POINTER;
    *nls_tag = NULL;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    hr = bcp47_get_nls_form_buf(&tag, buf, ARRAY_SIZE(buf));
    if (FAILED(hr)) return hr;
    return create_hstring_from_wstr(buf, nls_tag);
}

HRESULT WINAPI Bcp47GetExtensionSingletons(HSTRING bcp47_tag, HSTRING *singletons)
{
    struct bcp47_tag tag;
    WCHAR buf[BCP47_MAX_EXTS + 2];
    size_t i, n = 0;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), singletons);

    if (!singletons) return E_POINTER;
    *singletons = NULL;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    for (i = 0; i < tag.ext_count; i++)
        buf[n++] = (WCHAR)(unsigned char)tag.exts[i].singleton;
    if (tag.private_use[0])
        buf[n++] = L'x';
    buf[n] = 0;

    return create_hstring_from_wstr(buf, singletons);
}

HRESULT WINAPI Bcp47GetExtensionSubstring(HSTRING bcp47_tag, WCHAR singleton, HSTRING *substring)
{
    struct bcp47_tag tag;
    WCHAR buf[LOCALE_NAME_MAX_LENGTH];
    char s;
    size_t i;
    HRESULT hr;

    TRACE("(%s, %lc, %p)\n", debugstr_hstring(bcp47_tag), singleton, substring);

    if (!substring) return E_POINTER;
    *substring = NULL;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    if (singleton > 0x7F) return S_OK;
    s = (singleton >= 'A' && singleton <= 'Z') ? (char)(singleton - 'A' + 'a') : (char)singleton;

    if (s == 'x')
    {
        if (!tag.private_use[0]) return S_OK;
        for (i = 0; tag.private_use[i]; i++) buf[i] = (WCHAR)(unsigned char)tag.private_use[i];
        buf[i] = 0;
        return create_hstring_from_wstr(buf, substring);
    }

    for (i = 0; i < tag.ext_count; i++)
    {
        if (tag.exts[i].singleton == s)
        {
            size_t j;
            for (j = 0; tag.exts[i].value[j]; j++) buf[j] = (WCHAR)(unsigned char)tag.exts[i].value[j];
            buf[j] = 0;
            return create_hstring_from_wstr(buf, substring);
        }
    }

    return S_OK;
}

HRESULT WINAPI Bcp47GetAbbreviation(HSTRING bcp47_tag, HSTRING *abbreviation)
{
    struct bcp47_tag tag;
    WCHAR nls[LOCALE_NAME_MAX_LENGTH], buf[16];
    size_t i;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), abbreviation);

    if (!abbreviation) return E_POINTER;
    *abbreviation = NULL;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    /* 1. Exact (lang, script) lookup */
    for (i = 0; i < bcp47_abbrev_table_count; i++)
    {
        if (bcp47_abbrev_table[i].script &&
            !strcmp(bcp47_abbrev_table[i].lang, tag.lang) &&
            !strcmp(bcp47_abbrev_table[i].script, tag.script))
            return create_hstring_from_wstr(bcp47_abbrev_table[i].abbrev, abbreviation);
    }

    /* 2. Language-only lookup */
    for (i = 0; i < bcp47_abbrev_table_count; i++)
    {
        if (!bcp47_abbrev_table[i].script && !strcmp(bcp47_abbrev_table[i].lang, tag.lang))
            return create_hstring_from_wstr(bcp47_abbrev_table[i].abbrev, abbreviation);
    }

    /* 3. NLS LOCALE_SISO639LANGNAME2 uppercased */
    if (SUCCEEDED(bcp47_get_nls_form_buf(&tag, nls, ARRAY_SIZE(nls))) &&
        GetLocaleInfoEx(nls, LOCALE_SISO639LANGNAME2, buf, ARRAY_SIZE(buf)) > 0 && buf[0])
    {
        for (i = 0; buf[i]; i++)
            if (buf[i] >= 'a' && buf[i] <= 'z') buf[i] -= 'a' - 'A';
        return create_hstring_from_wstr(buf, abbreviation);
    }

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI Bcp47GetLanguageName(HSTRING bcp47_tag, HSTRING *display_name)
{
    struct bcp47_tag tag;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH], nls[LOCALE_NAME_MAX_LENGTH], name[256], path[256];
    HKEY hkey;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), display_name);

    if (!display_name) return E_POINTER;
    *display_name = NULL;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    /* Check CachedLanguageName in User Profile */
    if (wcslen(user_profile_key_path) + 1 + wcslen(norm) < ARRAY_SIZE(path))
    {
        wcscpy(path, user_profile_key_path);
        wcscat(path, L"\\");
        wcscat(path, norm);
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
        {
            DWORD type = 0, sz = sizeof(name);
            name[0] = 0;
            if (RegQueryValueExW(hkey, L"CachedLanguageName", NULL, &type, (BYTE *)name, &sz) == ERROR_SUCCESS &&
                type == REG_SZ && sz >= sizeof(WCHAR))
            {
                size_t cch = sz / sizeof(WCHAR);
                if (cch >= ARRAY_SIZE(name)) cch = ARRAY_SIZE(name) - 1;
                name[cch] = 0;
            }
            RegCloseKey(hkey);
            if (name[0])
            {
                if (name[0] == L'@')
                {
                    typedef HRESULT (WINAPI *pSHLoadIndirectString)(PCWSTR, PWSTR, UINT, void **);
                    HMODULE shlw = LoadLibraryW(L"shlwapi.dll");
                    if (shlw)
                    {
                        pSHLoadIndirectString fn = (pSHLoadIndirectString)GetProcAddress(shlw, "SHLoadIndirectString");
                        WCHAR resolved[256];
                        if (fn && SUCCEEDED(fn(name, resolved, ARRAY_SIZE(resolved), NULL)) && resolved[0])
                        {
                            FreeLibrary(shlw);
                            return create_hstring_from_wstr(resolved, display_name);
                        }
                        FreeLibrary(shlw);
                    }
                }
                else
                {
                    return create_hstring_from_wstr(name, display_name);
                }
            }
        }
    }

    if (GetLocaleInfoEx(norm, LOCALE_SLOCALIZEDDISPLAYNAME, name, ARRAY_SIZE(name)) > 0 && name[0])
        return create_hstring_from_wstr(name, display_name);

    if (SUCCEEDED(bcp47_get_nls_form_buf(&tag, nls, ARRAY_SIZE(nls))) &&
        GetLocaleInfoEx(nls, LOCALE_SLOCALIZEDDISPLAYNAME, name, ARRAY_SIZE(name)) > 0 && name[0])
        return create_hstring_from_wstr(name, display_name);

    return E_INVALIDARG;
}

HRESULT WINAPI Bcp47GetSubtagMapInternal(HSTRING bcp47_tag, UINT32 *subtag_mask)
{
    struct bcp47_tag tag;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), subtag_mask);

    if (!subtag_mask) return E_POINTER;
    *subtag_mask = 0;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    *subtag_mask = tag.subtag_mask & 0x7F;
    return S_OK;
}

HRESULT WINAPI CompactTagFromBcp47Internal(HSTRING bcp47_tag, UINT64 *compact_tag)
{
    struct bcp47_tag tag;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), compact_tag);

    if (!compact_tag) return E_POINTER;
    *compact_tag = 0;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    return bcp47_compact_encode(&tag, compact_tag);
}

HRESULT WINAPI Bcp47FromCompactTagInternal(UINT64 compact_tag, HSTRING *bcp47_tag)
{
    WCHAR buf[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    TRACE("(%I64x, %p)\n", compact_tag, bcp47_tag);

    if (!bcp47_tag) return E_POINTER;
    *bcp47_tag = NULL;

    hr = bcp47_compact_decode(compact_tag, buf, ARRAY_SIZE(buf));
    if (FAILED(hr)) return E_INVALIDARG;

    return create_hstring_from_wstr(buf, bcp47_tag);
}

/* ---- LCID, HKL & Directionality ---- */

HRESULT WINAPI IsTransientLcid(LCID lcid, BOOL *is_transient)
{
    TRACE("(%#lx, %p)\n", lcid, is_transient);

    if (!is_transient) return E_POINTER;
    *is_transient = is_transient_lcid_val(lcid);
    return S_OK;
}

HRESULT WINAPI LcidFromBcp47(HSTRING bcp47_tag, LCID *lcid)
{
    struct bcp47_tag tag;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH], path[256];
    DWORD val = 0;
    HKEY hkey;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), lcid);

    if (!lcid) return E_POINTER;
    *lcid = 0;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    /* 1. Pseudo-locale explicit LCID overrides */
    if (tag.is_pseudo && bcp47_pseudo_locales[tag.pseudo_idx].lcid)
    {
        *lcid = bcp47_pseudo_locales[tag.pseudo_idx].lcid;
        return S_OK;
    }

    /* 2. Chinese script overrides */
    if (!strcmp(tag.lang, "zh"))
    {
        if (!strcmp(tag.script, "Hant"))
        {
            *lcid = 0x0404;
            return S_OK;
        }
        if (!strcmp(tag.script, "Hans"))
        {
            *lcid = 0x0804;
            return S_OK;
        }
    }

    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    /* 3. NLS lookup */
    if (GetLocaleInfoEx(norm, LOCALE_ILANGUAGE | LOCALE_RETURN_NUMBER,
                        (WCHAR *)&val, sizeof(val) / sizeof(WCHAR)) > 0 &&
        (val & 0x3FF) != 0)
    {
        *lcid = val;
        return S_OK;
    }

    /* 4. User Profile TransientLangId lookup */
    if (wcslen(user_profile_key_path) + 1 + wcslen(norm) < ARRAY_SIZE(path))
    {
        wcscpy(path, user_profile_key_path);
        wcscat(path, L"\\");
        wcscat(path, norm);
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
        {
            DWORD type = 0, sz = sizeof(val);
            if (RegQueryValueExW(hkey, L"TransientLangId", NULL, &type, (BYTE *)&val, &sz) == ERROR_SUCCESS &&
                type == REG_DWORD && val != 0)
            {
                RegCloseKey(hkey);
                *lcid = val;
                return S_OK;
            }
            RegCloseKey(hkey);
        }
    }

    return E_INVALIDARG;
}

HRESULT WINAPI Bcp47FromLcid(LCID lcid, HSTRING *bcp47_tag)
{
    WCHAR buf[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    TRACE("(%#lx, %p)\n", lcid, bcp47_tag);

    if (!bcp47_tag) return E_POINTER;
    *bcp47_tag = NULL;

    hr = bcp47_from_lcid_buf(lcid, buf, ARRAY_SIZE(buf));
    if (FAILED(hr)) return hr;

    return create_hstring_from_wstr(buf, bcp47_tag);
}

HRESULT WINAPI Bcp47BufferFromLcid(LCID lcid, PWSTR buffer, ULONG cch_buffer)
{
    TRACE("(%#lx, %p, %lu)\n", lcid, buffer, cch_buffer);

    if (cch_buffer == 0 || cch_buffer >= 0x80000000)
        return E_INVALIDARG;
    if (!buffer)
        return E_POINTER;

    return bcp47_from_lcid_buf(lcid, buffer, cch_buffer);
}

HRESULT WINAPI Bcp47FromHkl(HKL hkl, HSTRING *bcp47_tag)
{
    TRACE("(%p, %p)\n", hkl, bcp47_tag);

    if (!bcp47_tag) return E_POINTER;
    *bcp47_tag = NULL;
    if (!hkl) return E_INVALIDARG;

    return Bcp47FromLcid((LCID)LOWORD((ULONG_PTR)hkl), bcp47_tag);
}

HRESULT WINAPI Bcp47GetDirectionality(HSTRING bcp47_tag, INT *directionality)
{
    struct bcp47_tag tag;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(bcp47_tag), directionality);

    if (!directionality) return E_POINTER;
    *directionality = BCP47_DIRECTIONALITY_INVALID;

    hr = bcp47_parse_hstring(bcp47_tag, &tag, TRUE);
    if (FAILED(hr)) return hr;
    if (tag.has_dup_singleton) return E_INVALIDARG;

    *directionality = tag.valid ? tag.directionality : BCP47_DIRECTIONALITY_INVALID;
    return S_OK;
}

/* ---- Distance & Closest Language ---- */

HRESULT WINAPI Bcp47GetDistance(HSTRING tag1, HSTRING tag2, INT *distance)
{
    struct bcp47_tag t1, t2;
    HRESULT hr;

    TRACE("(%s, %s, %p)\n", debugstr_hstring(tag1), debugstr_hstring(tag2), distance);

    if (!distance) return E_POINTER;
    *distance = 0;

    hr = bcp47_parse_hstring(tag1, &t1, FALSE);
    if (FAILED(hr)) return hr;
    hr = bcp47_parse_hstring(tag2, &t2, FALSE);
    if (FAILED(hr)) return hr;

    *distance = bcp47_get_distance_parsed(&t1, &t2);
    return S_OK;
}

HRESULT WINAPI Bcp47FindClosestLanguage(HSTRING candidate_list, HSTRING target_tag,
                                        INT min_similarity, HSTRING *closest_tag)
{
    struct bcp47_tag target;
    struct bcp47_strlist cands;
    const WCHAR *raw_cands;
    BOOL has_nul = FALSE;
    INT best_sim = -1;
    const WCHAR *best_str = NULL;
    size_t i;
    HRESULT hr;

    TRACE("(%s, %s, %d, %p)\n", debugstr_hstring(candidate_list), debugstr_hstring(target_tag),
          min_similarity, closest_tag);

    if (!closest_tag) return E_POINTER;
    *closest_tag = NULL;

    hr = bcp47_parse_hstring(target_tag, &target, FALSE);
    if (FAILED(hr)) return hr;

    if (candidate_list)
    {
        WindowsStringHasEmbeddedNull(candidate_list, &has_nul);
        if (has_nul) return E_INVALIDARG;
    }

    raw_cands = WindowsGetStringRawBuffer(candidate_list, NULL);
    if (!raw_cands || !raw_cands[0]) return S_OK;

    bcp47_strlist_init(&cands);
    bcp47_strlist_split(&cands, raw_cands, L';');

    for (i = 0; i < cands.count; i++)
    {
        struct bcp47_tag cand;
        INT dist, sim;

        bcp47_parse_w(cands.items[i], wcslen(cands.items[i]), &cand);
        dist = bcp47_get_distance_parsed(&target, &cand);
        sim = 100 - dist;
        if (sim >= min_similarity && sim > best_sim)
        {
            best_sim = sim;
            best_str = cands.items[i];
        }
    }

    if (best_str)
        hr = create_hstring_from_wstr(best_str, closest_tag);
    else
        hr = S_OK;

    bcp47_strlist_free(&cands);
    return hr;
}

/* ---- Language Lists, Font Fallback, Resolution & Relevant Locales ---- */

HRESULT WINAPI GetUserLanguages(WCHAR delimiter, HSTRING *languages)
{
    struct bcp47_strlist list;
    HRESULT hr;

    TRACE("(%lc, %p)\n", delimiter, languages);

    if (!languages) return E_POINTER;
    *languages = NULL;

    bcp47_strlist_init(&list);
    bcp47_get_current_user_languages(&list);
    hr = bcp47_strlist_join_hstring(&list, delimiter, languages);
    bcp47_strlist_free(&list);
    return hr;
}

HRESULT WINAPI GetFontFallbackLanguageList(PCWSTR bcp47_tag, SIZE_T cch_fallback_list,
                                           PWSTR fallback_list, SIZE_T *cch_required)
{
    struct bcp47_strlist list, user_langs, ui_langs;
    WCHAR req_norm[LOCALE_NAME_MAX_LENGTH];
    WCHAR *joined = NULL;
    size_t required = 0, i;
    HRESULT hr;

    TRACE("(%s, %Iu, %p, %p)\n", debugstr_w(bcp47_tag), cch_fallback_list, fallback_list, cch_required);

    if (!cch_required) return E_POINTER;
    if ((cch_fallback_list == 0) != (fallback_list == NULL))
        return E_INVALIDARG;

    req_norm[0] = 0;
    if (bcp47_tag && bcp47_tag[0])
    {
        struct bcp47_tag tag;
        bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
        if (!tag.well_formed || tag.has_dup_singleton)
            return E_INVALIDARG;
        hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, req_norm, ARRAY_SIZE(req_norm), NULL);
        if (FAILED(hr) || !req_norm[0])
            return E_INVALIDARG;
    }

    bcp47_strlist_init(&list);
    bcp47_strlist_init(&user_langs);
    bcp47_strlist_init(&ui_langs);

    if (req_norm[0])
        bcp47_strlist_push_unique(&list, req_norm);

    bcp47_get_current_user_languages(&user_langs);
    for (i = 0; i < user_langs.count; i++)
        bcp47_strlist_push_unique(&list, user_langs.items[i]);

    bcp47_get_ui_languages(0, &ui_langs);
    for (i = 0; i < ui_langs.count; i++)
        bcp47_strlist_push_unique(&list, ui_langs.items[i]);

    if (list.count == 0)
        bcp47_strlist_push_unique(&list, L"en-US");

    hr = bcp47_strlist_join_alloc(&list, L';', &joined, &required);
    bcp47_strlist_free(&ui_langs);
    bcp47_strlist_free(&user_langs);
    bcp47_strlist_free(&list);
    if (FAILED(hr)) return hr;

    *cch_required = required;
    if (cch_fallback_list < required)
    {
        HeapFree(GetProcessHeap(), 0, joined);
        return E_NOT_SUFFICIENT_BUFFER;
    }

    memcpy(fallback_list, joined, required * sizeof(WCHAR));
    HeapFree(GetProcessHeap(), 0, joined);
    return S_OK;
}

HRESULT WINAPI ResolveLanguages(WCHAR cand_delim, PCWSTR candidate_list,
                                WCHAR pref_delim, PCWSTR preferred_list,
                                WCHAR out_delim, HSTRING *resolved_list)
{
    struct bcp47_strlist cands, prefs, out;
    HRESULT hr;

    TRACE("(%lc, %s, %lc, %s, %lc, %p)\n", cand_delim, debugstr_w(candidate_list),
          pref_delim, debugstr_w(preferred_list), out_delim, resolved_list);

    if (!resolved_list) return E_POINTER;
    *resolved_list = NULL;

    bcp47_strlist_init(&cands);
    bcp47_strlist_init(&prefs);
    bcp47_strlist_init(&out);

    if (candidate_list && candidate_list[0])
        bcp47_strlist_split(&cands, candidate_list, cand_delim);
    if (preferred_list && preferred_list[0])
        bcp47_strlist_split(&prefs, preferred_list, pref_delim);

    hr = bcp47_resolve_languages_list(&cands, &prefs, &out);
    if (SUCCEEDED(hr))
        hr = bcp47_strlist_join_hstring(&out, out_delim, resolved_list);

    bcp47_strlist_free(&out);
    bcp47_strlist_free(&prefs);
    bcp47_strlist_free(&cands);
    return hr;
}

HRESULT WINAPI LanguageListAsMuiForm(WCHAR in_delimiter, HSTRING in_list,
                                     WCHAR out_delimiter, HSTRING *out_list)
{
    struct bcp47_strlist in_items, out_items;
    const WCHAR *raw;
    UINT32 raw_len = 0;
    BOOL has_nul = FALSE;
    size_t i;
    HRESULT hr;

    TRACE("(%lc, %s, %lc, %p)\n", in_delimiter, debugstr_hstring(in_list), out_delimiter, out_list);

    if (!out_list) return E_POINTER;
    *out_list = NULL;

    if (!in_list) return S_OK;
    WindowsStringHasEmbeddedNull(in_list, &has_nul);
    if (has_nul && in_delimiter != 0) return E_INVALIDARG;

    raw = WindowsGetStringRawBuffer(in_list, &raw_len);
    if (!raw || raw_len == 0) return S_OK;

    bcp47_strlist_init(&in_items);
    bcp47_strlist_init(&out_items);
    bcp47_strlist_split_n(&in_items, raw, raw_len, in_delimiter);

    for (i = 0; i < in_items.count; i++)
    {
        struct bcp47_tag tag;
        WCHAR mui[LOCALE_NAME_MAX_LENGTH];
        bcp47_parse_w(in_items.items[i], wcslen(in_items.items[i]), &tag);
        if (tag.well_formed && !tag.has_dup_singleton &&
            SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_MUI, mui, ARRAY_SIZE(mui), NULL)) &&
            mui[0])
            bcp47_strlist_push_unique(&out_items, mui);
    }

    hr = bcp47_strlist_join_hstring(&out_items, out_delimiter, out_list);
    bcp47_strlist_free(&out_items);
    bcp47_strlist_free(&in_items);
    return hr;
}

struct relevant_locales_ctx
{
    struct bcp47_strlist neutrals;
    struct bcp47_strlist *buckets;
    BOOL include_unsupported;
};

static BOOL CALLBACK enum_relevant_locales_cb(LPWSTR loc_name, DWORD flags, LPARAM lparam)
{
    struct relevant_locales_ctx *ctx = (struct relevant_locales_ctx *)lparam;
    struct bcp47_tag tag;
    WCHAR neutral[LOCALE_NAME_MAX_LENGTH];
    size_t i;

    if (!loc_name || !loc_name[0]) return TRUE;
    bcp47_parse_w(loc_name, wcslen(loc_name), &tag);
    if (!ctx->include_unsupported && !tag.valid) return TRUE;
    if (!tag.well_formed) return TRUE;

    if (FAILED(bcp47_format_tag(&tag, BCP47_FMT_LANGUAGE | BCP47_FMT_EXTLANG | BCP47_FMT_SCRIPT,
                                neutral, ARRAY_SIZE(neutral), NULL)))
        return TRUE;

    for (i = 0; i < ctx->neutrals.count; i++)
    {
        if (!_wcsicmp(ctx->neutrals.items[i], neutral))
        {
            bcp47_strlist_push_unique(&ctx->buckets[i], loc_name);
            break;
        }
    }
    return TRUE;
}

static BOOL is_invalid_list_delimiter(WCHAR d)
{
    return d == 0 || d == L'-' ||
           (d >= '0' && d <= '9') ||
           (d >= 'A' && d <= 'Z') ||
           (d >= 'a' && d <= 'z');
}

HRESULT WINAPI GetRelevantLocalesFromLanguageTags(PCWSTR language_list, WCHAR delimiter,
                                                  BOOL include_unsupported, PWSTR *locales_out)
{
    struct bcp47_strlist in_tags, combined;
    struct relevant_locales_ctx ctx;
    WCHAR *joined = NULL, *co_buf;
    size_t i, j, cch = 0;
    HRESULT hr;

    TRACE("(%s, %lc, %d, %p)\n", debugstr_w(language_list), delimiter, include_unsupported, locales_out);

    if (!locales_out) return E_POINTER;
    *locales_out = NULL;

    if (!language_list || !language_list[0] || is_invalid_list_delimiter(delimiter))
        return E_INVALIDARG;

    bcp47_strlist_init(&in_tags);
    bcp47_strlist_init(&ctx.neutrals);
    ctx.buckets = NULL;
    ctx.include_unsupported = include_unsupported;

    bcp47_strlist_split(&in_tags, language_list, delimiter);
    if (in_tags.count == 0)
    {
        bcp47_strlist_free(&in_tags);
        return E_INVALIDARG;
    }

    for (i = 0; i < in_tags.count; i++)
    {
        struct bcp47_tag tag;
        WCHAR neutral[LOCALE_NAME_MAX_LENGTH];
        bcp47_parse_w(in_tags.items[i], wcslen(in_tags.items[i]), &tag);
        if (!tag.valid)
        {
            bcp47_strlist_free(&ctx.neutrals);
            bcp47_strlist_free(&in_tags);
            return E_INVALIDARG;
        }
        if (SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_LANGUAGE | BCP47_FMT_EXTLANG | BCP47_FMT_SCRIPT,
                                       neutral, ARRAY_SIZE(neutral), NULL)))
            bcp47_strlist_push_unique(&ctx.neutrals, neutral);
    }
    bcp47_strlist_free(&in_tags);

    if (ctx.neutrals.count == 0)
    {
        bcp47_strlist_free(&ctx.neutrals);
        return HRESULT_FROM_WIN32(ERROR_NO_MATCH);
    }

    ctx.buckets = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ctx.neutrals.count * sizeof(*ctx.buckets));
    if (!ctx.buckets)
    {
        bcp47_strlist_free(&ctx.neutrals);
        return E_OUTOFMEMORY;
    }

    EnumSystemLocalesEx(enum_relevant_locales_cb, LOCALE_SPECIFICDATA, (LPARAM)&ctx, NULL);

    bcp47_strlist_init(&combined);
    for (i = 0; i < ctx.neutrals.count; i++)
    {
        for (j = 0; j < ctx.buckets[i].count; j++)
            bcp47_strlist_push_unique(&combined, ctx.buckets[i].items[j]);
        bcp47_strlist_free(&ctx.buckets[i]);
    }
    HeapFree(GetProcessHeap(), 0, ctx.buckets);
    bcp47_strlist_free(&ctx.neutrals);

    if (combined.count == 0)
    {
        bcp47_strlist_free(&combined);
        return HRESULT_FROM_WIN32(ERROR_NO_MATCH);
    }

    hr = bcp47_strlist_join_alloc(&combined, delimiter, &joined, &cch);
    bcp47_strlist_free(&combined);
    if (FAILED(hr)) return hr;

    co_buf = CoTaskMemAlloc(cch * sizeof(WCHAR));
    if (!co_buf)
    {
        HeapFree(GetProcessHeap(), 0, joined);
        return E_OUTOFMEMORY;
    }
    memcpy(co_buf, joined, cch * sizeof(WCHAR));
    HeapFree(GetProcessHeap(), 0, joined);
    *locales_out = co_buf;
    return S_OK;
}

HRESULT WINAPI GetAppropriateUserLocaleForUserLanguages(HSTRING *locale_name)
{
    struct bcp47_strlist user_langs, ui_langs;
    struct bcp47_tag disp_tag;
    WCHAR fallback_nls[LOCALE_NAME_MAX_LENGTH];
    const WCHAR *primary_disp;
    size_t i;
    HRESULT hr = S_OK;

    TRACE("(%p)\n", locale_name);

    if (!locale_name) return E_POINTER;
    *locale_name = NULL;

    bcp47_strlist_init(&user_langs);
    bcp47_strlist_init(&ui_langs);
    bcp47_get_current_user_languages(&user_langs);
    bcp47_get_ui_languages(0, &ui_langs);

    primary_disp = ui_langs.count > 0 ? ui_langs.items[0] : (user_langs.count > 0 ? user_langs.items[0] : L"en-US");
    bcp47_parse_w(primary_disp, wcslen(primary_disp), &disp_tag);

    for (i = 0; i < user_langs.count; i++)
    {
        struct bcp47_tag ut, nt;
        WCHAR nls[LOCALE_NAME_MAX_LENGTH];
        bcp47_parse_w(user_langs.items[i], wcslen(user_langs.items[i]), &ut);
        if (ut.well_formed && SUCCEEDED(bcp47_get_nls_form_buf(&ut, nls, ARRAY_SIZE(nls))) &&
            IsValidLocaleName(nls))
        {
            bcp47_parse_w(nls, wcslen(nls), &nt);
            if (bcp47_get_distance_parsed(&nt, &disp_tag) < 26)
            {
                hr = create_hstring_from_wstr(nls, locale_name);
                goto done;
            }
        }
    }

    if (disp_tag.well_formed && SUCCEEDED(bcp47_get_nls_form_buf(&disp_tag, fallback_nls, ARRAY_SIZE(fallback_nls))))
        hr = create_hstring_from_wstr(fallback_nls, locale_name);
    else
        hr = create_hstring_from_wstr(L"en-US", locale_name);

done:
    bcp47_strlist_free(&ui_langs);
    bcp47_strlist_free(&user_langs);
    return hr;
}

HRESULT WINAPI GetClosestMatchingUserLanguage(PCWSTR target_tag, INT min_similarity, PWSTR closest_tag85)
{
    struct bcp47_tag target;
    struct bcp47_strlist user_langs;
    INT best_sim = -1;
    const WCHAR *best_str = NULL;
    size_t i;

    TRACE("(%s, %d, %p)\n", debugstr_w(target_tag), min_similarity, closest_tag85);

    if (!closest_tag85) return E_POINTER;
    closest_tag85[0] = 0;
    if (!target_tag || !target_tag[0]) return S_OK;

    bcp47_parse_w(target_tag, wcslen(target_tag), &target);
    bcp47_strlist_init(&user_langs);
    bcp47_get_current_user_languages(&user_langs);

    for (i = 0; i < user_langs.count; i++)
    {
        struct bcp47_tag ut;
        INT sim;
        bcp47_parse_w(user_langs.items[i], wcslen(user_langs.items[i]), &ut);
        sim = 100 - bcp47_get_distance_parsed(&target, &ut);
        if (sim >= min_similarity && sim > best_sim)
        {
            best_sim = sim;
            best_str = user_langs.items[i];
        }
    }

    if (best_str)
        lstrcpynW(closest_tag85, best_str, LOCALE_NAME_MAX_LENGTH);

    bcp47_strlist_free(&user_langs);
    return S_OK;
}

/* ---- Application Language APIs ---- */

HRESULT WINAPI GetApplicationManifestLanguages(PCWSTR package_family_name, WCHAR delimiter, HSTRING *languages)
{
    WCHAR pfn[128];
    HKEY hkey;
    struct bcp47_strlist list;
    HRESULT hr;

    TRACE("(%s, %lc, %p)\n", debugstr_w(package_family_name), delimiter, languages);

    if (!languages) return E_POINTER;
    *languages = NULL;

    hr = resolve_package_family_name(package_family_name, pfn, ARRAY_SIZE(pfn));
    if (FAILED(hr)) return hr;

    bcp47_strlist_init(&list);
    if (SUCCEEDED(open_app_override_key(pfn, KEY_READ, FALSE, &hkey)))
    {
        DWORD type = 0, size = 0;
        if (RegQueryValueExW(hkey, L"ManifestLanguages", NULL, &type, NULL, &size) == ERROR_SUCCESS &&
            type == REG_MULTI_SZ && size >= sizeof(WCHAR))
        {
            WCHAR *buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size + 2 * sizeof(WCHAR));
            if (buf)
            {
                if (RegQueryValueExW(hkey, L"ManifestLanguages", NULL, &type, (BYTE *)buf, &size) == ERROR_SUCCESS)
                    bcp47_strlist_split(&list, buf, 0);
                HeapFree(GetProcessHeap(), 0, buf);
            }
        }
        RegCloseKey(hkey);
    }

    hr = bcp47_strlist_join_hstring(&list, delimiter, languages);
    bcp47_strlist_free(&list);
    return hr;
}

HRESULT WINAPI SetApplicationManifestLanguages(PCWSTR package_family_name, WCHAR delimiter, PCWSTR language_list)
{
    WCHAR pfn[128];
    HKEY hkey;
    struct bcp47_strlist raw_list, clean_list;
    size_t i;
    HRESULT hr;

    TRACE("(%s, %lc, %s)\n", debugstr_w(package_family_name), delimiter, debugstr_w(language_list));

    hr = resolve_package_family_name(package_family_name, pfn, ARRAY_SIZE(pfn));
    if (FAILED(hr)) return hr;
    if (!language_list) return E_POINTER;

    bcp47_strlist_init(&raw_list);
    bcp47_strlist_init(&clean_list);
    bcp47_strlist_split(&raw_list, language_list, delimiter);
    for (i = 0; i < raw_list.count; i++)
    {
        struct bcp47_tag tag;
        WCHAR norm[LOCALE_NAME_MAX_LENGTH];
        bcp47_parse_w(raw_list.items[i], wcslen(raw_list.items[i]), &tag);
        if (tag.well_formed && !tag.has_dup_singleton &&
            SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
            bcp47_strlist_push_unique(&clean_list, norm);
    }
    bcp47_strlist_free(&raw_list);

    if (clean_list.count == 0)
    {
        bcp47_strlist_free(&clean_list);
        return E_INVALIDARG;
    }

    hr = open_app_override_key(pfn, KEY_WRITE, TRUE, &hkey);
    if (SUCCEEDED(hr))
    {
        hr = write_reg_multi_sz(hkey, L"ManifestLanguages", &clean_list);
        RegCloseKey(hkey);
    }
    bcp47_strlist_free(&clean_list);
    return hr;
}

HRESULT WINAPI ClearApplicationManifestLanguages(PCWSTR package_family_name)
{
    WCHAR pfn[128];
    HKEY hkey;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_w(package_family_name));

    hr = resolve_package_family_name(package_family_name, pfn, ARRAY_SIZE(pfn));
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(open_app_override_key(pfn, KEY_WRITE, FALSE, &hkey)))
    {
        RegDeleteValueW(hkey, L"ManifestLanguages");
        RegCloseKey(hkey);
    }
    return S_OK;
}

HRESULT WINAPI GetApplicationLanguageOverride(PCWSTR package_family_name, HSTRING *override_tag)
{
    WCHAR pfn[128];
    HKEY hkey;
    WCHAR buf[LOCALE_NAME_MAX_LENGTH];
    DWORD type = 0, sz = sizeof(buf);
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_w(package_family_name), override_tag);

    if (!override_tag) return E_POINTER;
    *override_tag = NULL;

    hr = resolve_package_family_name(package_family_name, pfn, ARRAY_SIZE(pfn));
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(open_app_override_key(pfn, KEY_READ, FALSE, &hkey)))
    {
        buf[0] = 0;
        if (RegQueryValueExW(hkey, L"LanguageOverride", NULL, &type, (BYTE *)buf, &sz) == ERROR_SUCCESS &&
            type == REG_SZ && sz >= sizeof(WCHAR))
        {
            size_t cch = sz / sizeof(WCHAR);
            if (cch >= ARRAY_SIZE(buf)) cch = ARRAY_SIZE(buf) - 1;
            buf[cch] = 0;
            if (buf[0])
                hr = create_hstring_from_wstr(buf, override_tag);
        }
        RegCloseKey(hkey);
    }
    return hr;
}

HRESULT WINAPI SetApplicationLanguageOverride(PCWSTR package_family_name, PCWSTR override_tag)
{
    WCHAR pfn[128];
    WCHAR norm[LOCALE_NAME_MAX_LENGTH];
    HKEY hkey;
    HRESULT hr;

    TRACE("(%s, %s)\n", debugstr_w(package_family_name), debugstr_w(override_tag));

    hr = resolve_package_family_name(package_family_name, pfn, ARRAY_SIZE(pfn));
    if (FAILED(hr)) return hr;

    if (!override_tag || !override_tag[0])
        return ClearApplicationLanguageOverride(pfn);

    {
        struct bcp47_tag tag;
        bcp47_parse_w(override_tag, wcslen(override_tag), &tag);
        if (!tag.valid) return E_INVALIDARG;
        hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
        if (FAILED(hr)) return E_INVALIDARG;
    }

    hr = open_app_override_key(pfn, KEY_WRITE, TRUE, &hkey);
    if (SUCCEEDED(hr))
    {
        LONG err = RegSetValueExW(hkey, L"LanguageOverride", 0, REG_SZ,
                                  (const BYTE *)norm, (DWORD)((wcslen(norm) + 1) * sizeof(WCHAR)));
        RegCloseKey(hkey);
        hr = err == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(err);
    }
    return hr;
}

HRESULT WINAPI ClearApplicationLanguageOverride(PCWSTR package_family_name)
{
    WCHAR pfn[128];
    HKEY hkey;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_w(package_family_name));

    hr = resolve_package_family_name(package_family_name, pfn, ARRAY_SIZE(pfn));
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(open_app_override_key(pfn, KEY_WRITE, FALSE, &hkey)))
    {
        RegDeleteValueW(hkey, L"LanguageOverride");
        RegCloseKey(hkey);
    }
    return S_OK;
}

HRESULT WINAPI GetApplicationLanguages(PCWSTR package_family_name, WCHAR delimiter, HSTRING *languages)
{
    WCHAR pfn[128];
    HSTRING h_manifest = NULL, h_override = NULL;
    struct bcp47_strlist manifest_list, user_list, resolved_list, final_list;
    size_t i;
    HRESULT hr;

    TRACE("(%s, %lc, %p)\n", debugstr_w(package_family_name), delimiter, languages);

    if (!languages) return E_POINTER;
    *languages = NULL;

    hr = resolve_package_family_name(package_family_name, pfn, ARRAY_SIZE(pfn));
    if (FAILED(hr)) return hr;

    bcp47_strlist_init(&manifest_list);
    bcp47_strlist_init(&user_list);
    bcp47_strlist_init(&resolved_list);
    bcp47_strlist_init(&final_list);

    if (SUCCEEDED(GetApplicationLanguageOverride(pfn, &h_override)) && h_override)
    {
        const WCHAR *ov = WindowsGetStringRawBuffer(h_override, NULL);
        if (ov && ov[0]) bcp47_strlist_push_unique(&final_list, ov);
        WindowsDeleteString(h_override);
    }

    if (SUCCEEDED(GetApplicationManifestLanguages(pfn, L';', &h_manifest)) && h_manifest)
    {
        const WCHAR *man = WindowsGetStringRawBuffer(h_manifest, NULL);
        if (man && man[0]) bcp47_strlist_split(&manifest_list, man, L';');
        WindowsDeleteString(h_manifest);
    }

    bcp47_get_current_user_languages(&user_list);
    if (manifest_list.count > 0)
    {
        bcp47_resolve_languages_list(&manifest_list, &user_list, &resolved_list);
        for (i = 0; i < resolved_list.count; i++)
            bcp47_strlist_push_unique(&final_list, resolved_list.items[i]);
    }
    else
    {
        for (i = 0; i < user_list.count; i++)
            bcp47_strlist_push_unique(&final_list, user_list.items[i]);
    }

    hr = bcp47_strlist_join_hstring(&final_list, delimiter, languages);
    bcp47_strlist_free(&final_list);
    bcp47_strlist_free(&resolved_list);
    bcp47_strlist_free(&user_list);
    bcp47_strlist_free(&manifest_list);
    return hr;
}

/* ---- User Profile, Opt-Out, Display Override & Multi-User APIs ---- */

static HRESULT get_profile_opt_out(const WCHAR *value_name, BOOLEAN *opt_out)
{
    HKEY hkey;
    DWORD val = 0, type = 0, sz = sizeof(val);

    if (!opt_out) return E_POINTER;
    *opt_out = 0;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)&val, &sz) == ERROR_SUCCESS &&
            type == REG_DWORD)
            *opt_out = val ? 1 : 0;
        RegCloseKey(hkey);
    }
    return S_OK;
}

static HRESULT set_profile_opt_out(const WCHAR *value_name, DWORD val)
{
    HKEY hkey;
    LONG err;

    err = RegCreateKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS) return HRESULT_FROM_WIN32(err);

    err = RegSetValueExW(hkey, value_name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
    RegCloseKey(hkey);
    return err == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(err);
}

HRESULT WINAPI GetHttpAcceptLanguageOptOut(BOOLEAN *opt_out)
{
    TRACE("(%p)\n", opt_out);
    return get_profile_opt_out(L"HttpAcceptLanguageOptOut", opt_out);
}

HRESULT WINAPI SetHttpAcceptLanguageOptOut(void)
{
    TRACE("()\n");
    return set_profile_opt_out(L"HttpAcceptLanguageOptOut", 1);
}

HRESULT WINAPI ClearHttpAcceptLanguageOptOut(void)
{
    TRACE("()\n");
    return set_profile_opt_out(L"HttpAcceptLanguageOptOut", 0);
}

HRESULT WINAPI GetUserLocaleFromLanguageProfileOptOut(BOOLEAN *opt_out)
{
    TRACE("(%p)\n", opt_out);
    return get_profile_opt_out(L"UserLocaleFromLanguageProfileOptOut", opt_out);
}

HRESULT WINAPI SetUserLocaleFromLanguageProfileOptOut(void)
{
    TRACE("()\n");
    return set_profile_opt_out(L"UserLocaleFromLanguageProfileOptOut", 1);
}

HRESULT WINAPI ClearUserLocaleFromLanguageProfileOptOut(void)
{
    TRACE("()\n");
    return set_profile_opt_out(L"UserLocaleFromLanguageProfileOptOut", 0);
}

HRESULT WINAPI GetUserDisplayLanguageOverride(HSTRING *language)
{
    TRACE("(%p)\n", language);
    return read_reg_first_tag(HKEY_CURRENT_USER, desktop_key_path, L"PreferredUILanguages", language);
}

HRESULT WINAPI SetUserDisplayLanguageOverride(PCWSTR language_tag)
{
    struct bcp47_tag tag;
    struct bcp47_strlist list;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH];
    HKEY hkey;
    LONG err;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_w(language_tag));

    if (!language_tag || !language_tag[0]) return E_INVALIDARG;
    bcp47_parse_w(language_tag, wcslen(language_tag), &tag);
    if (!tag.valid) return E_INVALIDARG;

    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    err = RegCreateKeyExW(HKEY_CURRENT_USER, desktop_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS) return HRESULT_FROM_WIN32(err);

    bcp47_strlist_init(&list);
    bcp47_strlist_push(&list, norm);
    hr = write_reg_multi_sz(hkey, L"PreferredUILanguages", &list);
    bcp47_strlist_free(&list);
    RegCloseKey(hkey);
    return hr;
}

HRESULT WINAPI ClearUserDisplayLanguageOverride(void)
{
    HKEY hkey;

    TRACE("()\n");

    if (RegOpenKeyExW(HKEY_CURRENT_USER, desktop_key_path, 0, KEY_WRITE, &hkey) == ERROR_SUCCESS)
    {
        RegDeleteValueW(hkey, L"PreferredUILanguages");
        RegCloseKey(hkey);
    }
    return S_OK;
}

HRESULT WINAPI GetPendingUserDisplayLanguage(HSTRING *language)
{
    TRACE("(%p)\n", language);
    return read_reg_first_tag(HKEY_CURRENT_USER, desktop_key_path, L"PreferredUILanguagesPending", language);
}

HRESULT WINAPI GetStartingUserDisplayLanguage(HSTRING *language)
{
    TRACE("(%p)\n", language);
    return read_reg_first_tag(HKEY_CURRENT_USER, desktop_key_path, L"StartingPreferredUILanguage", language);
}

HRESULT WINAPI SetStartingUserDisplayLanguage(PCWSTR language_tag)
{
    struct bcp47_tag tag;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH];
    HKEY hkey;
    LONG err;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_w(language_tag));

    if (!language_tag || !language_tag[0]) return E_INVALIDARG;
    bcp47_parse_w(language_tag, wcslen(language_tag), &tag);
    if (!tag.valid) return E_INVALIDARG;

    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    err = RegCreateKeyExW(HKEY_CURRENT_USER, desktop_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS) return HRESULT_FROM_WIN32(err);

    err = RegSetValueExW(hkey, L"StartingPreferredUILanguage", 0, REG_SZ,
                         (const BYTE *)norm, (DWORD)((wcslen(norm) + 1) * sizeof(WCHAR)));
    RegCloseKey(hkey);
    return err == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(err);
}

HRESULT WINAPI SetPreviousUserDisplayLanguages(void)
{
    struct bcp47_strlist ui_langs;
    HKEY hkey;
    LONG err;
    HRESULT hr;

    TRACE("()\n");

    bcp47_strlist_init(&ui_langs);
    bcp47_get_ui_languages(0, &ui_langs);
    if (ui_langs.count == 0)
        bcp47_get_current_user_languages(&ui_langs);

    err = RegCreateKeyExW(HKEY_CURRENT_USER, desktop_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS)
    {
        bcp47_strlist_free(&ui_langs);
        return HRESULT_FROM_WIN32(err);
    }

    hr = write_reg_multi_sz(hkey, L"PreviousPreferredUILanguages", &ui_langs);
    RegCloseKey(hkey);
    bcp47_strlist_free(&ui_langs);
    return hr;
}

HRESULT WINAPI SetUserLanguagesInternalCore(WCHAR delimiter, PCWSTR language_list, BOOL skip_speller_sync)
{
    struct bcp47_strlist raw_list, clean_list;
    HKEY hkey;
    size_t i;
    LONG err;
    HRESULT hr;

    TRACE("(%lc, %s, %d)\n", delimiter, debugstr_w(language_list), skip_speller_sync);

    if (!language_list) return E_POINTER;

    bcp47_strlist_init(&raw_list);
    bcp47_strlist_init(&clean_list);
    bcp47_strlist_split(&raw_list, language_list, delimiter);

    for (i = 0; i < raw_list.count; i++)
    {
        struct bcp47_tag tag;
        WCHAR norm[LOCALE_NAME_MAX_LENGTH];
        bcp47_parse_w(raw_list.items[i], wcslen(raw_list.items[i]), &tag);
        if (tag.well_formed && !tag.has_dup_singleton &&
            SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
            bcp47_strlist_push_unique(&clean_list, norm);
    }
    bcp47_strlist_free(&raw_list);

    if (clean_list.count == 0)
    {
        bcp47_strlist_free(&clean_list);
        return E_INVALIDARG;
    }

    err = RegCreateKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS)
    {
        bcp47_strlist_free(&clean_list);
        return HRESULT_FROM_WIN32(err);
    }

    hr = write_reg_multi_sz(hkey, L"Languages", &clean_list);
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < clean_list.count; i++)
        {
            HKEY sub;
            if (RegCreateKeyExW(hkey, clean_list.items[i], 0, NULL, 0, KEY_WRITE, NULL, &sub, NULL) == ERROR_SUCCESS)
                RegCloseKey(sub);
        }
    }

    RegCloseKey(hkey);
    bcp47_strlist_free(&clean_list);
    return hr;
}

HRESULT WINAPI SetUserLanguagesInternal(WCHAR delimiter, PCWSTR language_list)
{
    TRACE("(%lc, %s)\n", delimiter, debugstr_w(language_list));
    return SetUserLanguagesInternalCore(delimiter, language_list, FALSE);
}

HRESULT WINAPI AppendUserLanguages(WCHAR delimiter, PCWSTR language_list)
{
    struct bcp47_strlist existing, additions;
    WCHAR *joined = NULL;
    size_t i;
    HRESULT hr;

    TRACE("(%lc, %s)\n", delimiter, debugstr_w(language_list));

    if (!language_list) return E_POINTER;

    bcp47_strlist_init(&existing);
    bcp47_strlist_init(&additions);
    bcp47_get_user_languages_from_hkey(HKEY_CURRENT_USER, &existing);
    bcp47_strlist_split(&additions, language_list, delimiter);

    for (i = 0; i < additions.count; i++)
    {
        struct bcp47_tag tag;
        WCHAR norm[LOCALE_NAME_MAX_LENGTH];
        bcp47_parse_w(additions.items[i], wcslen(additions.items[i]), &tag);
        if (tag.well_formed && !tag.has_dup_singleton &&
            SUCCEEDED(bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL)))
            bcp47_strlist_push_unique(&existing, norm);
    }
    bcp47_strlist_free(&additions);

    if (existing.count == 0)
    {
        bcp47_strlist_free(&existing);
        return E_INVALIDARG;
    }

    hr = bcp47_strlist_join_alloc(&existing, L';', &joined, NULL);
    bcp47_strlist_free(&existing);
    if (FAILED(hr)) return hr;

    hr = SetUserLanguagesInternal(L';', joined);
    HeapFree(GetProcessHeap(), 0, joined);
    return hr;
}

HRESULT WINAPI AppendUserLanguageInternal(LCID lcid)
{
    WCHAR tag[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    TRACE("(%#lx)\n", lcid);

    hr = bcp47_from_lcid_buf(lcid, tag, ARRAY_SIZE(tag));
    if (FAILED(hr)) return hr;
    return AppendUserLanguages(L';', tag);
}

/* ---- Input Methods ---- */

static BOOL is_metadata_value_name(const WCHAR *name)
{
    return !_wcsicmp(name, L"CachedLanguageName") ||
           !_wcsicmp(name, L"TransientLangId") ||
           !_wcsicmp(name, L"FeaturesToInstall");
}

static HRESULT get_input_methods_from_hive(HKEY root, PCWSTR bcp47_tag, WCHAR delimiter, HSTRING *input_methods)
{
    struct bcp47_tag tag;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH], path[256];
    struct bcp47_strlist methods;
    HKEY hkey;
    HRESULT hr;

    if (!input_methods) return E_POINTER;
    *input_methods = NULL;
    if (!bcp47_tag || !bcp47_tag[0]) return E_INVALIDARG;

    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    if (!tag.well_formed || tag.has_dup_singleton) return E_INVALIDARG;
    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    if (wcslen(user_profile_key_path) + 1 + wcslen(norm) >= ARRAY_SIZE(path))
        return E_INVALIDARG;
    wcscpy(path, user_profile_key_path);
    wcscat(path, L"\\");
    wcscat(path, norm);

    bcp47_strlist_init(&methods);
    if (root && RegOpenKeyExW(root, path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        DWORD idx = 0, name_len, type;
        WCHAR val_name[128];
        for (;;)
        {
            name_len = ARRAY_SIZE(val_name);
            if (RegEnumValueW(hkey, idx++, val_name, &name_len, NULL, &type, NULL, NULL) != ERROR_SUCCESS)
                break;
            if ((type == REG_SZ || type == REG_DWORD) && val_name[0] && !is_metadata_value_name(val_name))
                bcp47_strlist_push_unique(&methods, val_name);
        }
        RegCloseKey(hkey);
    }

    hr = bcp47_strlist_join_hstring(&methods, delimiter, input_methods);
    bcp47_strlist_free(&methods);
    return hr;
}

HRESULT WINAPI GetUserLanguageInputMethods(PCWSTR bcp47_tag, WCHAR delimiter, HSTRING *input_methods)
{
    TRACE("(%s, %lc, %p)\n", debugstr_w(bcp47_tag), delimiter, input_methods);
    return get_input_methods_from_hive(HKEY_CURRENT_USER, bcp47_tag, delimiter, input_methods);
}

HRESULT WINAPI GetUserLanguageInputMethodsForUser(PSID user_sid, PCWSTR bcp47_tag,
                                                  WCHAR delimiter, HSTRING *input_methods)
{
    HKEY root = NULL;
    BOOL should_close = FALSE;
    HRESULT hr;

    TRACE("(%p, %s, %lc, %p)\n", user_sid, debugstr_w(bcp47_tag), delimiter, input_methods);

    if (!input_methods) return E_POINTER;
    *input_methods = NULL;

    hr = open_user_hive_for_sid(user_sid, &root, &should_close);
    if (FAILED(hr)) return hr;

    hr = get_input_methods_from_hive(root, bcp47_tag, delimiter, input_methods);
    if (should_close && root) RegCloseKey(root);
    return hr;
}

HRESULT WINAPI SetUserLanguageInputMethods(PCWSTR bcp47_tag, WCHAR delimiter, PCWSTR input_methods)
{
    struct bcp47_tag tag;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH], path[256];
    struct bcp47_strlist methods, existing_vals;
    HKEY hkey;
    LONG err;
    size_t i;
    HRESULT hr;

    TRACE("(%s, %lc, %s)\n", debugstr_w(bcp47_tag), delimiter, debugstr_w(input_methods));

    if (!bcp47_tag || !bcp47_tag[0]) return E_INVALIDARG;
    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    if (!tag.well_formed || tag.has_dup_singleton) return E_INVALIDARG;
    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    if (wcslen(user_profile_key_path) + 1 + wcslen(norm) >= ARRAY_SIZE(path))
        return E_INVALIDARG;
    wcscpy(path, user_profile_key_path);
    wcscat(path, L"\\");
    wcscat(path, norm);

    err = RegCreateKeyExW(HKEY_CURRENT_USER, path, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS) return HRESULT_FROM_WIN32(err);

    /* Remove previous input method values (preserving metadata values) */
    bcp47_strlist_init(&existing_vals);
    {
        DWORD idx = 0, name_len;
        WCHAR val_name[128];
        for (;;)
        {
            name_len = ARRAY_SIZE(val_name);
            if (RegEnumValueW(hkey, idx++, val_name, &name_len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (val_name[0] && !is_metadata_value_name(val_name))
                bcp47_strlist_push(&existing_vals, val_name);
        }
    }
    for (i = 0; i < existing_vals.count; i++)
        RegDeleteValueW(hkey, existing_vals.items[i]);
    bcp47_strlist_free(&existing_vals);

    bcp47_strlist_init(&methods);
    if (input_methods && input_methods[0])
        bcp47_strlist_split(&methods, input_methods, delimiter);

    for (i = 0; i < methods.count; i++)
    {
        DWORD order = (DWORD)(i + 1);
        RegSetValueExW(hkey, methods.items[i], 0, REG_DWORD, (const BYTE *)&order, sizeof(order));
    }

    bcp47_strlist_free(&methods);
    RegCloseKey(hkey);
    return S_OK;
}

HRESULT WINAPI AppendUserLanguageInputMethods(PCWSTR bcp47_tag, WCHAR delimiter, PCWSTR input_methods)
{
    struct bcp47_tag tag;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH], path[256];
    struct bcp47_strlist methods;
    HKEY hkey;
    LONG err;
    size_t i;
    HRESULT hr;

    TRACE("(%s, %lc, %s)\n", debugstr_w(bcp47_tag), delimiter, debugstr_w(input_methods));

    if (!bcp47_tag || !bcp47_tag[0]) return E_INVALIDARG;
    if (!input_methods || !input_methods[0]) return S_OK;

    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    if (!tag.well_formed || tag.has_dup_singleton) return E_INVALIDARG;
    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    if (wcslen(user_profile_key_path) + 1 + wcslen(norm) >= ARRAY_SIZE(path))
        return E_INVALIDARG;
    wcscpy(path, user_profile_key_path);
    wcscat(path, L"\\");
    wcscat(path, norm);

    err = RegCreateKeyExW(HKEY_CURRENT_USER, path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS) return HRESULT_FROM_WIN32(err);

    bcp47_strlist_init(&methods);
    bcp47_strlist_split(&methods, input_methods, delimiter);
    for (i = 0; i < methods.count; i++)
    {
        DWORD order = (DWORD)(i + 1);
        RegSetValueExW(hkey, methods.items[i], 0, REG_DWORD, (const BYTE *)&order, sizeof(order));
    }

    bcp47_strlist_free(&methods);
    RegCloseKey(hkey);
    return S_OK;
}

HRESULT WINAPI RemoveUserLanguageInputMethods(PCWSTR bcp47_tag, WCHAR delimiter, PCWSTR input_methods)
{
    struct bcp47_tag tag;
    WCHAR norm[LOCALE_NAME_MAX_LENGTH], path[256];
    struct bcp47_strlist methods;
    HKEY hkey;
    size_t i;
    HRESULT hr;

    TRACE("(%s, %lc, %s)\n", debugstr_w(bcp47_tag), delimiter, debugstr_w(input_methods));

    if (!bcp47_tag || !bcp47_tag[0]) return E_INVALIDARG;
    if (!input_methods || !input_methods[0]) return S_OK;

    bcp47_parse_w(bcp47_tag, wcslen(bcp47_tag), &tag);
    if (!tag.well_formed || tag.has_dup_singleton) return E_INVALIDARG;
    hr = bcp47_format_tag(&tag, BCP47_FMT_FULL, norm, ARRAY_SIZE(norm), NULL);
    if (FAILED(hr)) return E_INVALIDARG;

    if (wcslen(user_profile_key_path) + 1 + wcslen(norm) >= ARRAY_SIZE(path))
        return E_INVALIDARG;
    wcscpy(path, user_profile_key_path);
    wcscat(path, L"\\");
    wcscat(path, norm);

    if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_WRITE, &hkey) == ERROR_SUCCESS)
    {
        bcp47_strlist_init(&methods);
        bcp47_strlist_split(&methods, input_methods, delimiter);
        for (i = 0; i < methods.count; i++)
            RegDeleteValueW(hkey, methods.items[i]);
        bcp47_strlist_free(&methods);
        RegCloseKey(hkey);
    }
    return S_OK;
}

HRESULT WINAPI RemoveInputsForAllLanguagesInternal(void)
{
    HKEY hkey;

    TRACE("()\n");

    if (RegOpenKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        DWORD idx = 0, sublen;
        WCHAR subname[LOCALE_NAME_MAX_LENGTH];
        for (;;)
        {
            HKEY sub;
            sublen = ARRAY_SIZE(subname);
            if (RegEnumKeyExW(hkey, idx++, subname, &sublen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (!_wcsicmp(subname, L"AppOverrides")) continue;
            if (RegOpenKeyExW(hkey, subname, 0, KEY_READ | KEY_WRITE, &sub) == ERROR_SUCCESS)
            {
                struct bcp47_strlist vals;
                DWORD vidx = 0, vlen;
                WCHAR vname[128];
                size_t i;

                bcp47_strlist_init(&vals);
                for (;;)
                {
                    vlen = ARRAY_SIZE(vname);
                    if (RegEnumValueW(sub, vidx++, vname, &vlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                        break;
                    if (vname[0] && !is_metadata_value_name(vname))
                        bcp47_strlist_push(&vals, vname);
                }
                for (i = 0; i < vals.count; i++)
                    RegDeleteValueW(sub, vals.items[i]);
                bcp47_strlist_free(&vals);
                RegCloseKey(sub);
            }
        }
        RegCloseKey(hkey);
    }
    return S_OK;
}

HRESULT WINAPI GetInputMethodOverrideForUser(PSID user_sid, HSTRING *input_method)
{
    HKEY root = NULL;
    BOOL should_close = FALSE;
    HRESULT hr;

    TRACE("(%p, %p)\n", user_sid, input_method);

    if (!input_method) return E_POINTER;
    *input_method = NULL;

    hr = open_user_hive_for_sid(user_sid, &root, &should_close);
    if (FAILED(hr)) return hr;

    if (root)
        hr = read_reg_first_tag(root, user_profile_key_path, L"InputMethodOverride", input_method);
    else
        hr = S_OK;

    if (should_close && root) RegCloseKey(root);
    return hr;
}

HRESULT WINAPI SetInputMethodOverride(PCWSTR input_method)
{
    HKEY hkey;
    LONG err;

    TRACE("(%s)\n", debugstr_w(input_method));

    if (!input_method || !input_method[0])
    {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, KEY_WRITE, &hkey) == ERROR_SUCCESS)
        {
            RegDeleteValueW(hkey, L"InputMethodOverride");
            RegCloseKey(hkey);
        }
        return S_OK;
    }

    err = RegCreateKeyExW(HKEY_CURRENT_USER, user_profile_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL);
    if (err != ERROR_SUCCESS) return HRESULT_FROM_WIN32(err);

    err = RegSetValueExW(hkey, L"InputMethodOverride", 0, REG_SZ,
                         (const BYTE *)input_method, (DWORD)((wcslen(input_method) + 1) * sizeof(WCHAR)));
    RegCloseKey(hkey);
    return err == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(err);
}

/* ---- Per-User, Serialized Profile & All-Users APIs ---- */

HRESULT WINAPI GetUserLanguagesForUser(PSID user_sid, WCHAR delimiter, HSTRING *languages)
{
    HKEY root = NULL;
    BOOL should_close = FALSE;
    struct bcp47_strlist list;
    HRESULT hr;

    TRACE("(%p, %lc, %p)\n", user_sid, delimiter, languages);

    if (!languages) return E_POINTER;
    *languages = NULL;

    hr = open_user_hive_for_sid(user_sid, &root, &should_close);
    if (FAILED(hr)) return hr;

    bcp47_strlist_init(&list);
    if (root == HKEY_CURRENT_USER)
        bcp47_get_current_user_languages(&list);
    else if (root)
        bcp47_get_user_languages_from_hkey(root, &list);

    if (list.count == 0)
        bcp47_get_current_user_languages(&list);

    hr = bcp47_strlist_join_hstring(&list, delimiter, languages);
    bcp47_strlist_free(&list);
    if (should_close && root) RegCloseKey(root);
    return hr;
}

HRESULT WINAPI GetSerializedUserLanguagesForUser(PSID user_sid, WCHAR delimiter, HSTRING *languages)
{
    TRACE("(%p, %lc, %p)\n", user_sid, delimiter, languages);
    return GetUserLanguagesForUser(user_sid, delimiter, languages);
}

HRESULT WINAPI GetAppropriateUserPreferredAndDisplayLanguagesForUser(PSID user_sid, WCHAR delimiter, HSTRING *languages)
{
    HKEY root = NULL;
    BOOL should_close = FALSE;
    struct bcp47_strlist list, ui_langs;
    size_t i;
    HRESULT hr;

    TRACE("(%p, %lc, %p)\n", user_sid, delimiter, languages);

    if (!languages) return E_POINTER;
    *languages = NULL;

    hr = open_user_hive_for_sid(user_sid, &root, &should_close);
    if (FAILED(hr)) return hr;

    bcp47_strlist_init(&list);
    bcp47_strlist_init(&ui_langs);

    if (root == HKEY_CURRENT_USER)
        bcp47_get_current_user_languages(&list);
    else if (root)
        bcp47_get_user_languages_from_hkey(root, &list);

    bcp47_get_ui_languages(0, &ui_langs);
    for (i = 0; i < ui_langs.count; i++)
        bcp47_strlist_push_unique(&list, ui_langs.items[i]);

    if (list.count == 0)
        bcp47_get_current_user_languages(&list);

    hr = bcp47_strlist_join_hstring(&list, delimiter, languages);
    bcp47_strlist_free(&ui_langs);
    bcp47_strlist_free(&list);
    if (should_close && root) RegCloseKey(root);
    return hr;
}

HRESULT WINAPI GetSerializedUserLanguageProfile(HSTRING *serialized_profile)
{
    struct bcp47_strlist langs, entries;
    size_t i;
    HRESULT hr;

    TRACE("(%p)\n", serialized_profile);

    if (!serialized_profile) return E_POINTER;
    *serialized_profile = NULL;

    bcp47_strlist_init(&langs);
    bcp47_strlist_init(&entries);
    bcp47_get_current_user_languages(&langs);

    for (i = 0; i < langs.count; i++)
    {
        HSTRING h_im = NULL;
        const WCHAR *im_str = NULL;
        if (SUCCEEDED(GetUserLanguageInputMethods(langs.items[i], L',', &h_im)) && h_im)
            im_str = WindowsGetStringRawBuffer(h_im, NULL);

        if (im_str && im_str[0])
        {
            size_t len = wcslen(langs.items[i]) + 1 + wcslen(im_str) + 1;
            WCHAR *entry = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
            if (entry)
            {
                wcscpy(entry, langs.items[i]);
                wcscat(entry, L":");
                wcscat(entry, im_str);
                bcp47_strlist_push(&entries, entry);
                HeapFree(GetProcessHeap(), 0, entry);
            }
        }
        else
        {
            bcp47_strlist_push(&entries, langs.items[i]);
        }
        if (h_im) WindowsDeleteString(h_im);
    }

    hr = bcp47_strlist_join_hstring(&entries, L';', serialized_profile);
    bcp47_strlist_free(&entries);
    bcp47_strlist_free(&langs);
    return hr;
}

static void collect_all_users_languages(struct bcp47_strlist *all_langs, BOOLEAN include_display)
{
    DWORD idx = 0, name_len;
    WCHAR subname[256];

    bcp47_get_current_user_languages(all_langs);

    for (;;)
    {
        HKEY user_key;
        name_len = ARRAY_SIZE(subname);
        if (RegEnumKeyExW(HKEY_USERS, idx++, subname, &name_len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        if (RegOpenKeyExW(HKEY_USERS, subname, 0, KEY_READ, &user_key) == ERROR_SUCCESS)
        {
            bcp47_get_user_languages_from_hkey(user_key, all_langs);
            RegCloseKey(user_key);
        }
    }

    if (include_display)
    {
        struct bcp47_strlist ui;
        size_t i;
        bcp47_strlist_init(&ui);
        bcp47_get_ui_languages(0, &ui);
        for (i = 0; i < ui.count; i++)
            bcp47_strlist_push_unique(all_langs, ui.items[i]);
        bcp47_strlist_free(&ui);
    }
}

HRESULT WINAPI GetUserLanguagesForAllUsers(WCHAR delimiter, HSTRING *languages,
                                           SIZE_T *count, BOOLEAN include_display_languages)
{
    struct bcp47_strlist all_langs;
    HRESULT hr;

    TRACE("(%lc, %p, %p, %u)\n", delimiter, languages, count, include_display_languages);

    if (!languages) return E_POINTER;
    *languages = NULL;
    if (count) *count = 0;

    bcp47_strlist_init(&all_langs);
    collect_all_users_languages(&all_langs, include_display_languages);

    if (count) *count = all_langs.count;
    hr = bcp47_strlist_join_hstring(&all_langs, delimiter, languages);
    bcp47_strlist_free(&all_langs);
    return hr;
}

HRESULT WINAPI GetDisplayLanguagesForAllUsers(WCHAR delimiter, HSTRING *languages, SIZE_T *count)
{
    BYTE sid_buf[SECURITY_MAX_SID_SIZE];
    DWORD sid_size = sizeof(sid_buf);
    BOOL is_system = FALSE;
    struct bcp47_strlist all_langs;
    HRESULT hr;

    TRACE("(%lc, %p, %p)\n", delimiter, languages, count);

    if (!languages) return E_POINTER;
    *languages = NULL;
    if (count) *count = 0;

    if (!CreateWellKnownSid(WinLocalSystemSid, NULL, sid_buf, &sid_size) ||
        !CheckTokenMembership(NULL, sid_buf, &is_system) || !is_system)
        return E_ACCESSDENIED;

    bcp47_strlist_init(&all_langs);
    collect_all_users_languages(&all_langs, TRUE);

    if (count) *count = all_langs.count;
    hr = bcp47_strlist_join_hstring(&all_langs, delimiter, languages);
    bcp47_strlist_free(&all_langs);
    return hr;
}

/* ---- COM / WinRT Activation Entry Points ---- */

HRESULT WINAPI DllGetActivationFactory(HSTRING activatable_class_id, IActivationFactory **factory)
{
    BOOL has_nul = FALSE;

    TRACE("(%s, %p)\n", debugstr_hstring(activatable_class_id), factory);

    if (!factory) return E_POINTER;
    *factory = NULL;

    if (activatable_class_id)
        WindowsStringHasEmbeddedNull(activatable_class_id, &has_nul);

    if (has_nul || WindowsIsStringEmpty(activatable_class_id))
    {
        RoOriginateErrorW(E_INVALIDARG, 0, NULL);
        return E_INVALIDARG;
    }

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!rclsid || !riid) return E_INVALIDARG;

    return CLASS_E_CLASSNOTAVAILABLE;
}
