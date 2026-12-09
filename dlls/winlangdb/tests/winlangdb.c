/*
 * Conformance tests for winlangdb.dll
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

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include "winstring.h"
#include "bcp47langs.h"

#include "wine/test.h"

HRESULT WINAPI Bcp47GetEnglishName(HSTRING, HSTRING *);
HRESULT WINAPI Bcp47GetLocalizedName(HSTRING, HSTRING *);
HRESULT WINAPI Bcp47GetLocalizedScript(HSTRING, HSTRING *);
HRESULT WINAPI Bcp47GetNativeName(HSTRING, HSTRING *);
HRESULT WINAPI EnsureLanguageProfileExists(void);
HRESULT WINAPI GetLanguageNames(PCWSTR, PWSTR, PWSTR, PWSTR, PWSTR);
HRESULT WINAPI GetLocaleFromLanguageAndRegion(PCWSTR, PCWSTR, UINT32, PWSTR *);
HRESULT WINAPI GetRegionalFormatList(PCWSTR, PCWSTR, PCWSTR, WCHAR, UINT32, BOOL, PWSTR *);
HRESULT WINAPI IsoScriptGetLocalizedName(HSTRING, HSTRING *);
HRESULT WINAPI LanguagesDatabaseGetChildLanguages(HSTRING, INT, HSTRING, WCHAR, HSTRING *);
HRESULT WINAPI LanguagesDatabaseGetLeafLanguages(INT, HSTRING, WCHAR, HSTRING *);
HRESULT WINAPI LanguagesDatabaseHasChildren(HSTRING, BOOL *);
HRESULT WINAPI LanguagesDatabaseHasLocalizedContent(PCWSTR, BOOL *);
HRESULT WINAPI SetUserLanguages(WCHAR, HSTRING);
HRESULT WINAPI SetUserLanguagesCore(WCHAR, HSTRING);
HRESULT WINAPI SetUserLanguagesNoSpeller(WCHAR, HSTRING);

static HSTRING make_hstr(const WCHAR *s)
{
    HSTRING h = NULL;
    ok(WindowsCreateString(s, (UINT32)wcslen(s), &h) == S_OK, "WindowsCreateString failed\n");
    return h;
}

static void check_hstr(HSTRING h, const WCHAR *expected, const char *ctx)
{
    const WCHAR *raw = WindowsGetStringRawBuffer(h, NULL);
    ok(raw && !wcscmp(raw, expected), "%s: got %s, expected %s\n",
       ctx, wine_dbgstr_w(raw), wine_dbgstr_w(expected));
}

static void test_display_names(void)
{
    HSTRING in, out;
    WCHAR nat[256], eng[256], loc[256], scr[256];
    HRESULT hr;

    /* Bcp47GetEnglishName */
    ok(Bcp47GetEnglishName(NULL, NULL) == E_POINTER, "eng NULL out\n");
    in = make_hstr(L"de-DE");
    out = NULL;
    ok(Bcp47GetEnglishName(in, &out) == S_OK, "eng de-DE failed\n");
    check_hstr(out, L"German (Germany)", "EnglishName de-DE");
    WindowsDeleteString(out);

    /* Bcp47GetNativeName */
    out = NULL;
    ok(Bcp47GetNativeName(in, &out) == S_OK, "nat de-DE failed\n");
    check_hstr(out, L"Deutsch (Deutschland)", "NativeName de-DE");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    /* Bcp47GetLocalizedName */
    in = make_hstr(L"en-US");
    out = NULL;
    ok(Bcp47GetLocalizedName(in, &out) == S_OK && !WindowsIsStringEmpty(out), "loc en-US\n");
    WindowsDeleteString(out);

    /* Bcp47GetLocalizedScript */
    out = NULL;
    ok(Bcp47GetLocalizedScript(in, &out) == S_OK, "scr en-US\n");
    check_hstr(out, L"Latin", "Script en-US");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    in = make_hstr(L"ar-SA");
    out = NULL;
    ok(Bcp47GetLocalizedScript(in, &out) == S_OK, "scr ar-SA\n");
    check_hstr(out, L"Arabic", "Script ar-SA");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    /* IsoScriptGetLocalizedName */
    in = make_hstr(L"Cyrl");
    out = NULL;
    ok(IsoScriptGetLocalizedName(in, &out) == S_OK, "Cyrl\n");
    check_hstr(out, L"Cyrillic", "IsoScript Cyrl");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    in = make_hstr(L"arab");
    out = NULL;
    ok(IsoScriptGetLocalizedName(in, &out) == S_OK, "arab case-insensitive\n");
    check_hstr(out, L"Arabic", "IsoScript arab");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    in = make_hstr(L"xxxx");
    out = (HSTRING)0xdead;
    ok(IsoScriptGetLocalizedName(in, &out) == E_INVALIDARG && out == NULL, "xxxx should fail\n");
    WindowsDeleteString(in);

    /* GetLanguageNames */
    ok(GetLanguageNames(NULL, nat, eng, loc, scr) == E_POINTER, "NULL tag\n");
    ok(GetLanguageNames(L"de-DE", NULL, eng, loc, scr) == E_POINTER, "NULL nat\n");
    ok(GetLanguageNames(L"deadbeef", nat, eng, loc, scr) == E_INVALIDARG, "bad tag\n");

    /* Parent node "en" has children -> must fail with E_INVALIDARG */
    hr = GetLanguageNames(L"en", nat, eng, loc, scr);
    ok(hr == E_INVALIDARG && nat[0] == 0 && eng[0] == 0, "parent node en: hr %#lx\n", hr);

    /* Leaf node "de-DE" -> succeeds and populates all 4 buffers */
    hr = GetLanguageNames(L"de-DE", nat, eng, loc, scr);
    ok(hr == S_OK, "GetLanguageNames(de-DE) hr %#lx\n", hr);
    ok(!wcscmp(nat, L"Deutsch (Deutschland)"), "nat %s\n", wine_dbgstr_w(nat));
    ok(!wcscmp(eng, L"German (Germany)"), "eng %s\n", wine_dbgstr_w(eng));
    ok(loc[0] != 0, "loc empty\n");
    ok(!wcscmp(scr, L"Latin"), "scr %s\n", wine_dbgstr_w(scr));

    /* Pseudo-locale leaf */
    hr = GetLanguageNames(L"qps-ploc", nat, eng, loc, scr);
    ok(hr == S_OK && nat[0] && eng[0] && loc[0] && !wcscmp(scr, L"Latin"),
       "qps-ploc hr %#lx scr %s\n", hr, wine_dbgstr_w(scr));

    /* Additional display names & script names */
    {
        static const struct { const WCHAR *tag; const WCHAR *eng; const WCHAR *nat; const WCHAR *scr; } extra[] = {
            { L"fr-FR", L"French (France)", L"fran\x00e7" L"ais (France)", L"Latin" },
            { L"ja-JP", L"Japanese (Japan)", L"\x65e5\x672c\x8a9e (\x65e5\x672c)", L"Japanese" },
            { L"zh-Hans", L"Chinese (Simplified)", L"\x4e2d\x6587 (\x7b80\x4f53)", L"Simplified Chinese" },
            { L"zh-Hant", L"Chinese (Traditional)", L"\x4e2d\x6587 (\x7e41\x9ad4)", L"Traditional Chinese" },
            { L"ko-KR", L"Korean (Korea)", L"\xd55c\xad6d\xc5b4 (\xb300\xd55c\xbbfc\xad6d)", L"Korean" },
        };
        size_t i;
        for (i = 0; i < ARRAY_SIZE(extra); i++)
        {
            in = make_hstr(extra[i].tag);
            ok(Bcp47GetEnglishName(in, &out) == S_OK, "eng %s\n", wine_dbgstr_w(extra[i].tag));
            check_hstr(out, extra[i].eng, "EnglishName");
            WindowsDeleteString(out);

            ok(Bcp47GetNativeName(in, &out) == S_OK, "nat %s\n", wine_dbgstr_w(extra[i].tag));
            check_hstr(out, extra[i].nat, "NativeName");
            WindowsDeleteString(out);

            ok(Bcp47GetLocalizedScript(in, &out) == S_OK, "scr %s\n", wine_dbgstr_w(extra[i].tag));
            check_hstr(out, extra[i].scr, "LocalizedScript");
            WindowsDeleteString(out);
            WindowsDeleteString(in);
        }
    }

    /* Private-use language fallback */
    in = make_hstr(L"qaa-Latn");
    out = NULL;
    ok(Bcp47GetEnglishName(in, &out) == S_OK && out != NULL, "private use eng\n");
    check_hstr(out, L"Private Use (qaa-Latn)", "PrivateUse");
    WindowsDeleteString(out);
    WindowsDeleteString(in);
}

static void test_locale_pairing_and_regional(void)
{
    PWSTR loc = NULL, reglist = NULL;
    WCHAR def_loc[LOCALE_NAME_MAX_LENGTH];
    HRESULT hr;

    /* GetLocaleFromLanguageAndRegion */
    ok(GetLocaleFromLanguageAndRegion(L"en", L"GB", 0, NULL) == E_POINTER, "NULL out\n");
    ok(GetLocaleFromLanguageAndRegion(NULL, L"GB", 0, &loc) == E_INVALIDARG, "NULL lang\n");
    ok(GetLocaleFromLanguageAndRegion(L"", L"GB", 0, &loc) == E_INVALIDARG, "empty lang\n");
    ok(GetLocaleFromLanguageAndRegion(L"en", NULL, 0, &loc) == E_INVALIDARG, "NULL region\n");

    hr = GetLocaleFromLanguageAndRegion(L"en", L"GB", 0, &loc);
    ok(hr == S_OK && loc && !wcscmp(loc, L"en-GB"), "en+GB: hr %#lx loc %s\n", hr, wine_dbgstr_w(loc));
    CoTaskMemFree(loc);

    /* Recursive parent fallback: en-US + GB -> parent en -> en-GB */
    loc = NULL;
    hr = GetLocaleFromLanguageAndRegion(L"en-US", L"GB", 0, &loc);
    ok(hr == S_OK && loc && !wcscmp(loc, L"en-GB"), "en-US+GB: hr %#lx loc %s\n", hr, wine_dbgstr_w(loc));
    CoTaskMemFree(loc);

    /* Flags 0x02 | 0x04 | 0x08 */
    loc = NULL;
    hr = GetLocaleFromLanguageAndRegion(L"fr", L"FR", 0x02 | 0x04 | 0x08, &loc);
    ok(hr == S_OK && loc && !wcscmp(loc, L"fr-FR"), "fr+FR flags: hr %#lx loc %s\n", hr, wine_dbgstr_w(loc));
    CoTaskMemFree(loc);

    /* Unmatched without fallback -> ERROR_NO_MATCH */
    loc = (PWSTR)0xdead;
    hr = GetLocaleFromLanguageAndRegion(L"ja", L"ZZ", 0, &loc);
    ok(hr == HRESULT_FROM_WIN32(ERROR_NO_MATCH) && loc == NULL, "ja+ZZ: hr %#lx\n", hr);

    /* Unmatched WITH fallback flag 0x01 -> S_FALSE + "ja-JP" */
    loc = NULL;
    hr = GetLocaleFromLanguageAndRegion(L"ja", L"ZZ", 0x01, &loc);
    ok(hr == S_FALSE && loc && !wcscmp(loc, L"ja-JP"), "ja+ZZ fallback: hr %#lx loc %s\n", hr, wine_dbgstr_w(loc));
    CoTaskMemFree(loc);

    /* GetRegionalFormatList */
    ok(GetRegionalFormatList(L"en", L"US", L"en-US", ';', 0, FALSE, NULL) == E_POINTER, "NULL out\n");
    ok(GetRegionalFormatList(L"en", L"US", L"en-US", '-', 0, FALSE, &reglist) == E_INVALIDARG, "bad delim -\n");
    ok(GetRegionalFormatList(L"en", L"US", L"en-US", 'a', 0, FALSE, &reglist) == E_INVALIDARG, "bad delim a\n");

    hr = GetRegionalFormatList(L"en", L"US", L"en-US;fr-FR", ';', 0, FALSE, &reglist);
    ok(hr == S_OK && reglist != NULL, "GetRegionalFormatList hr %#lx\n", hr);
    if (reglist)
    {
        if (GetUserDefaultLocaleName(def_loc, ARRAY_SIZE(def_loc)) > 0 && def_loc[0])
            ok(!_wcsnicmp(reglist, def_loc, wcslen(def_loc)), "expected prefix %s in %s\n",
               wine_dbgstr_w(def_loc), wine_dbgstr_w(reglist));
        ok(wcsstr(reglist, L"en-US") != NULL, "missing en-US\n");
        ok(wcsstr(reglist, L"fr-FR") != NULL, "missing fr-FR\n");
        CoTaskMemFree(reglist);
    }
}

static void test_database_queries(void)
{
    HSTRING in, filt, out;
    BOOL b;
    HRESULT hr;

    /* LanguagesDatabaseHasChildren */
    ok(LanguagesDatabaseHasChildren(NULL, NULL) == E_POINTER, "NULL out\n");

    b = FALSE;
    ok(LanguagesDatabaseHasChildren(NULL, &b) == S_OK && b, "root has children\n");

    in = make_hstr(L"en");
    b = FALSE;
    ok(LanguagesDatabaseHasChildren(in, &b) == S_OK && b, "en has children\n");
    WindowsDeleteString(in);

    in = make_hstr(L"en-US");
    b = TRUE;
    ok(LanguagesDatabaseHasChildren(in, &b) == S_OK && !b, "en-US has no children\n");
    WindowsDeleteString(in);

    /* LanguagesDatabaseHasLocalizedContent */
    ok(LanguagesDatabaseHasLocalizedContent(NULL, &b) == E_POINTER, "NULL tag\n");
    ok(LanguagesDatabaseHasLocalizedContent(L"en-US", NULL) == E_POINTER, "NULL out\n");
    ok(LanguagesDatabaseHasLocalizedContent(L"deadbeef", &b) == E_INVALIDARG, "invalid tag\n");
    b = FALSE;
    ok(LanguagesDatabaseHasLocalizedContent(L"en-US", &b) == S_OK && b, "en-US has content\n");

    /* LanguagesDatabaseGetChildLanguages */
    in = make_hstr(L"en");
    ok(LanguagesDatabaseGetChildLanguages(in, 0, NULL, ';', &out) == E_INVALIDARG, "sortOrder 0\n");
    ok(LanguagesDatabaseGetChildLanguages(in, 1, NULL, ';', &out) == E_INVALIDARG, "sortOrder 1\n");
    ok(LanguagesDatabaseGetChildLanguages(in, 3, NULL, ';', &out) == E_INVALIDARG, "sortOrder 3\n");

    out = NULL;
    hr = LanguagesDatabaseGetChildLanguages(in, 2, NULL, ';', &out);
    ok(hr == S_OK && out != NULL, "children(en) hr %#lx\n", hr);
    if (out)
    {
        const WCHAR *raw = WindowsGetStringRawBuffer(out, NULL);
        ok(wcsstr(raw, L"en-US") != NULL, "missing en-US in %s\n", wine_dbgstr_w(raw));
        ok(wcsstr(raw, L"en-GB") != NULL, "missing en-GB in %s\n", wine_dbgstr_w(raw));
        WindowsDeleteString(out);
    }
    WindowsDeleteString(in);

    /* LanguagesDatabaseGetChildLanguages for root & zh-Hans */
    out = NULL;
    hr = LanguagesDatabaseGetChildLanguages(NULL, 2, NULL, ';', &out);
    ok(hr == S_OK && out != NULL && wcsstr(WindowsGetStringRawBuffer(out, NULL), L"en") != NULL,
       "root children hr %#lx\n", hr);
    WindowsDeleteString(out);

    in = make_hstr(L"zh-Hans");
    out = NULL;
    hr = LanguagesDatabaseGetChildLanguages(in, 2, NULL, ';', &out);
    ok(hr == S_OK && out != NULL && wcsstr(WindowsGetStringRawBuffer(out, NULL), L"zh-CN") != NULL,
       "zh-Hans children hr %#lx\n", hr);
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    /* LanguagesDatabaseGetLeafLanguages */
    ok(LanguagesDatabaseGetLeafLanguages(1, NULL, ';', &out) == E_INVALIDARG, "leaf sortOrder 1\n");

    filt = make_hstr(L"fr-");
    out = NULL;
    hr = LanguagesDatabaseGetLeafLanguages(4, filt, ';', &out);
    ok(hr == S_OK && out != NULL, "leaf(fr-) hr %#lx\n", hr);
    if (out)
    {
        const WCHAR *raw = WindowsGetStringRawBuffer(out, NULL);
        ok(wcsstr(raw, L"fr-FR") != NULL, "missing fr-FR in %s\n", wine_dbgstr_w(raw));
        ok(wcsstr(raw, L"de-DE") == NULL, "unexpected de-DE in filtered list\n");
        WindowsDeleteString(out);
    }
    WindowsDeleteString(filt);
}

static void test_profile_writers(void)
{
    HSTRING orig_langs = NULL, in, out = NULL;
    HRESULT hr;

    GetUserLanguages(';', &orig_langs);

    /* EnsureLanguageProfileExists (idempotent) */
    ok(EnsureLanguageProfileExists() == S_OK, "EnsureLanguageProfileExists 1\n");
    ok(EnsureLanguageProfileExists() == S_OK, "EnsureLanguageProfileExists 2\n");

    /* SetUserLanguagesNoSpeller -> GetUserLanguages round-trip */
    in = make_hstr(L"en-US;fr-FR");
    hr = SetUserLanguagesNoSpeller(';', in);
    ok(hr == S_OK, "SetUserLanguagesNoSpeller hr %#lx\n", hr);
    WindowsDeleteString(in);

    ok(GetUserLanguages(';', &out) == S_OK, "GetUserLanguages failed\n");
    check_hstr(out, L"en-US;fr-FR", "UserLanguages after SetUserLanguagesNoSpeller");
    WindowsDeleteString(out);

    /* SetUserLanguagesCore & SetUserLanguages */
    in = make_hstr(L"de-DE;en-US");
    ok(SetUserLanguagesCore(';', in) == S_OK, "SetUserLanguagesCore failed\n");
    ok(GetUserLanguages(';', &out) == S_OK, "GetUserLanguages after Core\n");
    check_hstr(out, L"de-DE;en-US", "UserLanguages after Core");
    WindowsDeleteString(out);

    ok(SetUserLanguages(';', in) == S_OK, "SetUserLanguages failed\n");
    WindowsDeleteString(in);

    /* delimiter == 0 multi-tag HSTRING round-trip (single-NUL HSTRING buffer) */
    ok(WindowsCreateString(L"en-US\0fr-FR", 11, &in) == S_OK, "create NUL-delim HSTRING\n");
    ok(SetUserLanguages(0, in) == S_OK, "SetUserLanguages(0) failed\n");
    WindowsDeleteString(in);
    ok(GetUserLanguages(';', &out) == S_OK, "GetUserLanguages after delim 0\n");
    check_hstr(out, L"en-US;fr-FR", "UserLanguages after SetUserLanguages(0)");
    WindowsDeleteString(out);

    /* Round-trip GetUserLanguages(0, ...) directly back into SetUserLanguagesNoSpeller(0, ...) */
    ok(GetUserLanguages(0, &in) == S_OK && in != NULL, "GetUserLanguages(0) failed\n");
    ok(SetUserLanguagesNoSpeller(0, in) == S_OK, "SetUserLanguagesNoSpeller(0) failed\n");
    WindowsDeleteString(in);
    ok(GetUserLanguages(';', &out) == S_OK, "GetUserLanguages after round-trip\n");
    check_hstr(out, L"en-US;fr-FR", "UserLanguages after delim 0 round-trip");
    WindowsDeleteString(out);

    /* Negative tests for SetUserLanguages* */
    ok(SetUserLanguages(';', NULL) == E_INVALIDARG, "NULL list\n");
    ok(SetUserLanguagesCore(';', NULL) == E_INVALIDARG, "NULL core\n");
    ok(SetUserLanguagesNoSpeller(';', NULL) == E_INVALIDARG, "NULL nospeller\n");

    /* Restore original user languages */
    if (orig_langs)
    {
        SetUserLanguagesNoSpeller(';', orig_langs);
        WindowsDeleteString(orig_langs);
    }
}

START_TEST(winlangdb)
{
    test_display_names();
    test_locale_pairing_and_regional();
    test_database_queries();
    test_profile_writers();
}
