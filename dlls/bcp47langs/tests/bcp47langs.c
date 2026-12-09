/*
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

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include "winstring.h"
#include "activation.h"
#include "bcp47langs.h"

#include "wine/test.h"

static HSTRING make_hstr(const WCHAR *s)
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString(s, (UINT32)wcslen(s), &h);
    ok(hr == S_OK, "WindowsCreateString(%s) failed %#lx\n", wine_dbgstr_w(s), hr);
    return h;
}

static void check_hstr(HSTRING h, const WCHAR *expected, const char *ctx)
{
    const WCHAR *raw = WindowsGetStringRawBuffer(h, NULL);
    ok(raw && !wcscmp(raw, expected), "%s: got %s, expected %s\n",
       ctx, wine_dbgstr_w(raw), wine_dbgstr_w(expected));
}

static void test_GetFontFallbackLanguageList(void)
{
    size_t required_size, req2;
    WCHAR buffer[256];
    HRESULT hr;

    /* Parameter checks */
    required_size = 0xdeadbeef;
    hr = GetFontFallbackLanguageList(NULL, ARRAY_SIZE(buffer), buffer, &required_size);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(required_size != 0xdeadbeef && required_size > 1, "Got unexpected size %Iu.\n", required_size);

    required_size = 0xdeadbeef;
    hr = GetFontFallbackLanguageList(L"", ARRAY_SIZE(buffer), buffer, &required_size);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(required_size > 1, "Got unexpected size %Iu.\n", required_size);

    /* Size probe with (0, NULL) returns E_NOT_SUFFICIENT_BUFFER and sets required_size */
    required_size = 0;
    hr = GetFontFallbackLanguageList(L"en-US", 0, NULL, &required_size);
    ok(hr == E_NOT_SUFFICIENT_BUFFER, "Got unexpected hr %#lx.\n", hr);
    ok(required_size >= wcslen(L"en-US") + 1, "Got unexpected size %Iu.\n", required_size);

    hr = GetFontFallbackLanguageList(L"en-US", 0, buffer, &required_size);
    ok(hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr);

    required_size = 0;
    hr = GetFontFallbackLanguageList(L"en-US", 1, buffer, &required_size);
    ok(hr == E_NOT_SUFFICIENT_BUFFER, "Got unexpected hr %#lx.\n", hr);
    ok(required_size > 1, "Got unexpected size %Iu.\n", required_size);

    hr = GetFontFallbackLanguageList(L"en-US", ARRAY_SIZE(buffer), NULL, &required_size);
    ok(hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr);

    if (0) /* Crashes on Windows */
    {
        hr = GetFontFallbackLanguageList(L"en-US", ARRAY_SIZE(buffer), buffer, NULL);
        ok(hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr);
    }

    hr = GetFontFallbackLanguageList(L"deadbeef", ARRAY_SIZE(buffer), buffer, &required_size);
    ok(hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr);

    /* Normal call */
    required_size = 0;
    hr = GetFontFallbackLanguageList(L"en-US", ARRAY_SIZE(buffer), buffer, &required_size);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(!wcsncmp(buffer, L"en-US", wcslen(L"en-US")), "Got unexpected %s.\n", wine_dbgstr_w(buffer));
    ok(required_size >= (wcslen(L"en-US") + 1), "Got unexpected size %Iu.\n", required_size);

    /* Exact buffer size succeeds */
    req2 = 0;
    hr = GetFontFallbackLanguageList(L"en-US", required_size, buffer, &req2);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(req2 == required_size, "Got %Iu expected %Iu.\n", req2, required_size);
}

static void test_GetUserLanguages(void)
{
    HSTRING usrlangs = NULL;
    const WCHAR *langs;
    WCHAR *copy, *p;
    int count = 0;
    HRESULT hr;

    hr = GetUserLanguages(';', NULL);
    ok(hr == E_POINTER, "Got unexpected hr %#lx.\n", hr);

    hr = GetUserLanguages(';', &usrlangs);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(!!usrlangs, "Unexpected NULL HSTRING.\n");
    if (!usrlangs) return;

    langs = WindowsGetStringRawBuffer(usrlangs, NULL);
    copy = wcsdup(langs);
    for (p = wcstok(copy, L";"); p; p = wcstok(NULL, L";"))
    {
        HSTRING tag = make_hstr(p);
        BOOL wf = FALSE;
        ok(Bcp47IsWellFormed(tag, &wf) == S_OK && wf, "Entry %s not well-formed\n", wine_dbgstr_w(p));
        WindowsDeleteString(tag);
        count++;
    }
    free(copy);
    ok(count > 0, "Got count=%d.\n", count);
    WindowsDeleteString(usrlangs);
}

static void test_well_formed(void)
{
    static const WCHAR * const good[] = {
        L"en", L"en-US", L"zh-Hans-CN", L"es-419", L"ca-ES-valencia",
        L"en-US-u-ca-gregory-x-priv", L"x-private", L"i-klingon", L"zz-ZZ",
        L"qps-ploc", L"qps-plocm", L"qps-Latn-x-sh", L"ar-ploc-SA",
        L"en-GB-oed", L"art-lojban", L"cel-gaulish", L"i-default",
    };
    static const WCHAR * const bad[] = {
        L"", L"e", L"deadbeef", L"Latn", L"en-", L"-en", L"en--US",
        L"en_US", L"en-123456789", L"en-u", L"en-u-a", L"x-",
        L"en-12345678-12345678-12345678-12345678-12345678-12345678-12345678-12345678-12345678-12345",
    };
    size_t i;
    BOOL wf;
    HSTRING h;
    HRESULT hr;

    hr = Bcp47IsWellFormed(NULL, NULL);
    ok(hr == E_POINTER, "got %#lx\n", hr);

    wf = TRUE;
    hr = Bcp47IsWellFormed(NULL, &wf);
    ok(hr == S_OK && !wf, "NULL hstr: hr %#lx wf %d\n", hr, wf);

    for (i = 0; i < ARRAY_SIZE(good); i++)
    {
        h = make_hstr(good[i]);
        wf = FALSE;
        hr = Bcp47IsWellFormed(h, &wf);
        ok(hr == S_OK && wf, "%s: hr %#lx wf %d\n", wine_dbgstr_w(good[i]), hr, wf);
        WindowsDeleteString(h);
    }

    for (i = 0; i < ARRAY_SIZE(bad); i++)
    {
        h = make_hstr(bad[i]);
        wf = TRUE;
        hr = Bcp47IsWellFormed(h, &wf);
        ok(hr == S_OK && !wf, "%s: hr %#lx wf %d\n", wine_dbgstr_w(bad[i]), hr, wf);
        WindowsDeleteString(h);
    }

    /* Embedded NUL */
    hr = WindowsCreateString(L"en\0US", 5, &h);
    ok(hr == S_OK, "got %#lx\n", hr);
    wf = TRUE;
    hr = Bcp47IsWellFormed(h, &wf);
    ok(hr == E_INVALIDARG && !wf, "embedded NUL: hr %#lx wf %d\n", hr, wf);
    WindowsDeleteString(h);
}

static void test_normalize_and_subtags(void)
{
    static const struct { const WCHAR *in; const WCHAR *out; } norm_cases[] = {
        { L"EN-us", L"en-US" },
        { L"en-Latn-US", L"en-US" },
        { L"zh-hans-cn", L"zh-Hans-CN" },
        { L"i-klingon", L"tlh" },
        { L"art-lojban", L"jbo" },
        { L"en-GB-oed", L"en-GB-oxendict" },
        { L"iw-IL", L"he-IL" },
        { L"de-DD", L"de-DE" },
        { L"qut-GT", L"quc-GT" },
        { L"en-US-z-bb-a-aa-x-priv", L"en-US-a-aa-z-bb-x-priv" },
        { L"X-Priv", L"x-priv" },
        { L"ZZ-zz", L"zz-ZZ" },
        { L"zh-cmn-Hans-CN", L"cmn-CN" },
        { L"QPS-PLOC", L"qps-ploc" },
    };
    static const WCHAR * const norm_bad[] = {
        L"", L"deadbeef", L"Latn", L"en-u-aa-u-bb",
    };
    size_t i;
    HSTRING in, out;
    HRESULT hr;

    ok(Bcp47Normalize(NULL, NULL) == E_POINTER, "expected E_POINTER\n");
    out = (HSTRING)0xdead;
    ok(Bcp47Normalize(NULL, &out) == E_INVALIDARG && out == NULL, "expected E_INVALIDARG\n");

    for (i = 0; i < ARRAY_SIZE(norm_cases); i++)
    {
        in = make_hstr(norm_cases[i].in);
        out = NULL;
        hr = Bcp47Normalize(in, &out);
        ok(hr == S_OK, "Bcp47Normalize(%s) hr %#lx\n", wine_dbgstr_w(norm_cases[i].in), hr);
        if (hr == S_OK) check_hstr(out, norm_cases[i].out, "Bcp47Normalize");
        WindowsDeleteString(out);
        WindowsDeleteString(in);
    }

    for (i = 0; i < ARRAY_SIZE(norm_bad); i++)
    {
        in = make_hstr(norm_bad[i]);
        out = (HSTRING)0xdead;
        hr = Bcp47Normalize(in, &out);
        ok(hr == E_INVALIDARG && out == NULL, "Bcp47Normalize(%s) hr %#lx\n", wine_dbgstr_w(norm_bad[i]), hr);
        WindowsDeleteString(in);
    }

    /* Subtag extractions */
    in = make_hstr(L"zh-Hans-CN");
    hr = Bcp47GetIsoLanguageCode(in, &out);
    ok(hr == S_OK, "hr %#lx\n", hr);
    check_hstr(out, L"zh", "IsoLang");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    {
        static const struct { const WCHAR *in; const WCHAR *script; } script_cases[] = {
            { L"en-US", L"Latn" }, { L"zh-CN", L"Hans" }, { L"zh-TW", L"Hant" },
            { L"ar-SA", L"Arab" }, { L"sr-Latn-RS", L"Latn" }, { L"sr-RS", L"Cyrl" },
            { L"ja-JP", L"Jpan" }, { L"ko-KR", L"Kore" }, { L"he-IL", L"Hebr" },
            { L"qps-plocm", L"Arab" },
        };
        for (i = 0; i < ARRAY_SIZE(script_cases); i++)
        {
            in = make_hstr(script_cases[i].in);
            out = NULL;
            hr = Bcp47GetIsoScriptCode(in, &out);
            ok(hr == S_OK, "Script(%s) hr %#lx\n", wine_dbgstr_w(script_cases[i].in), hr);
            if (hr == S_OK) check_hstr(out, script_cases[i].script, "IsoScript");
            WindowsDeleteString(out);
            WindowsDeleteString(in);
        }
    }

    /* Region extraction */
    in = make_hstr(L"en-us");
    ok(Bcp47GetUnIsoRegionCode(in, &out) == S_OK, "region failed\n");
    check_hstr(out, L"US", "Region US");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    in = make_hstr(L"es-419");
    ok(Bcp47GetUnIsoRegionCode(in, &out) == S_OK, "region 419 failed\n");
    check_hstr(out, L"419", "Region 419");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    in = make_hstr(L"en");
    out = (HSTRING)0xdead;
    ok(Bcp47GetUnIsoRegionCode(in, &out) == S_OK && out == NULL, "neutral region should be NULL\n");
    WindowsDeleteString(in);

    /* Extensions */
    in = make_hstr(L"en-US-u-ca-gregory-a-foo-x-bar");
    ok(Bcp47GetExtensionSingletons(in, &out) == S_OK, "singletons failed\n");
    check_hstr(out, L"aux", "Singletons");
    WindowsDeleteString(out);

    ok(Bcp47GetExtensionSubstring(in, 'U', &out) == S_OK, "ext U failed\n");
    check_hstr(out, L"ca-gregory", "Ext U");
    WindowsDeleteString(out);

    ok(Bcp47GetExtensionSubstring(in, 'x', &out) == S_OK, "ext x failed\n");
    check_hstr(out, L"bar", "Ext x");
    WindowsDeleteString(out);

    out = (HSTRING)0xdead;
    ok(Bcp47GetExtensionSubstring(in, 't', &out) == S_OK && out == NULL, "missing ext should be NULL\n");
    WindowsDeleteString(in);

    in = make_hstr(L"en-u-aa-u-bb");
    ok(Bcp47GetExtensionSingletons(in, &out) == E_INVALIDARG, "dup singleton should fail\n");
    ok(Bcp47GetExtensionSubstring(in, 'u', &out) == E_INVALIDARG, "dup singleton substr should fail\n");
    WindowsDeleteString(in);
}

static void test_forms_and_compact(void)
{
    static const struct { const WCHAR *in; const WCHAR *neutral; } neutral_cases[] = {
        { L"en-US", L"en" }, { L"zh-CN", L"zh-Hans" }, { L"zh-TW", L"zh-Hant" },
        { L"sr-Latn-RS", L"sr-Latn" }, { L"sr-Cyrl-RS", L"sr-Cyrl" },
    };
    static const struct { const WCHAR *in; const WCHAR *mui; } mui_cases[] = {
        { L"de-AT", L"de-DE" }, { L"zh-Hans", L"zh-CN" }, { L"zh-Hant", L"zh-TW" },
        { L"en-AU", L"en-GB" }, { L"en-US", L"en-US" }, { L"es-AR", L"es-MX" },
    };
    static const struct { const WCHAR *in; const WCHAR *nls; } nls_cases[] = {
        { L"en", L"en-US" }, { L"fr", L"fr-FR" }, { L"en-GB", L"en-GB" },
    };
    static const WCHAR * const compact_cases[] = {
        L"en-US", L"zh-Hans-CN", L"ca-ES-valencia", L"be-BY-tarask",
    };
    size_t i;
    HSTRING in, out;
    UINT32 mask;
    UINT64 compact;
    HRESULT hr;

    for (i = 0; i < ARRAY_SIZE(neutral_cases); i++)
    {
        in = make_hstr(neutral_cases[i].in);
        ok(Bcp47GetNeutralForm(in, &out) == S_OK, "Neutral(%s)\n", wine_dbgstr_w(neutral_cases[i].in));
        check_hstr(out, neutral_cases[i].neutral, "NeutralForm");
        WindowsDeleteString(out);
        WindowsDeleteString(in);
    }

    for (i = 0; i < ARRAY_SIZE(mui_cases); i++)
    {
        in = make_hstr(mui_cases[i].in);
        ok(Bcp47GetMuiForm(in, &out) == S_OK, "Mui(%s)\n", wine_dbgstr_w(mui_cases[i].in));
        check_hstr(out, mui_cases[i].mui, "MuiForm");
        WindowsDeleteString(out);
        WindowsDeleteString(in);
    }

    for (i = 0; i < ARRAY_SIZE(nls_cases); i++)
    {
        in = make_hstr(nls_cases[i].in);
        ok(Bcp47GetNlsForm(in, &out) == S_OK, "Nls(%s)\n", wine_dbgstr_w(nls_cases[i].in));
        check_hstr(out, nls_cases[i].nls, "NlsForm");
        WindowsDeleteString(out);
        WindowsDeleteString(in);
    }

    /* Abbreviation & Language Name */
    in = make_hstr(L"en-US");
    ok(Bcp47GetAbbreviation(in, &out) == S_OK, "Abbrev failed\n");
    check_hstr(out, L"ENG", "Abbrev en-US");
    WindowsDeleteString(out);

    ok(Bcp47GetLanguageName(in, &out) == S_OK && out != NULL, "LanguageName failed\n");
    WindowsDeleteString(out);
    WindowsDeleteString(in);

    /* Subtag map */
    in = make_hstr(L"en-US");
    mask = 0;
    ok(Bcp47GetSubtagMapInternal(in, &mask) == S_OK && mask == 0x0D, "mask %#x expected 0x0D\n", mask);
    WindowsDeleteString(in);

    in = make_hstr(L"en-US-u-ca-gregory-x-foo");
    mask = 0;
    ok(Bcp47GetSubtagMapInternal(in, &mask) == S_OK && mask == 0x6D, "mask %#x expected 0x6D\n", mask);
    WindowsDeleteString(in);

    /* Compact tag round-trip */
    for (i = 0; i < ARRAY_SIZE(compact_cases); i++)
    {
        in = make_hstr(compact_cases[i]);
        compact = 0;
        hr = CompactTagFromBcp47Internal(in, &compact);
        ok(hr == S_OK && compact != 0, "Compact(%s) hr %#lx tag %I64x\n",
           wine_dbgstr_w(compact_cases[i]), hr, compact);
        out = NULL;
        hr = Bcp47FromCompactTagInternal(compact, &out);
        ok(hr == S_OK, "FromCompact(%s) hr %#lx\n", wine_dbgstr_w(compact_cases[i]), hr);
        if (hr == S_OK) check_hstr(out, compact_cases[i], "CompactRoundTrip");
        WindowsDeleteString(out);
        WindowsDeleteString(in);
    }

    out = (HSTRING)0xdead;
    ok(Bcp47FromCompactTagInternal(0, &out) == E_INVALIDARG && out == NULL, "compact 0 should fail\n");
    ok(Bcp47FromCompactTagInternal(((UINT64)1 << 40), &out) == E_INVALIDARG, "compact >38-bit should fail\n");
}

static void test_lcid_hkl_directionality(void)
{
    static const struct { const WCHAR *tag; LCID lcid; } lcid_cases[] = {
        { L"en-US", 0x0409 },
        { L"fr-FR", 0x040C },
        { L"zh-Hant-HK", 0x0404 },
        { L"zh-Hans-SG", 0x0804 },
        { L"ar-ploc-SA", 0x09FF },
        { L"ja-ploc-JP", 0x05FE },
        { L"en-locr-US", 0x0501 },
        { L"qps-Latn-x-sh", 0x0901 },
    };
    static const struct { const WCHAR *tag; INT dir; HRESULT hr; } dir_cases[] = {
        { L"en-US", 0, S_OK }, { L"ja-JP", 0, S_OK }, { L"qps-ploc", 0, S_OK },
        { L"ar-SA", 1, S_OK }, { L"he-IL", 1, S_OK }, { L"fa-IR", 1, S_OK },
        { L"ur-PK", 1, S_OK }, { L"dv-MV", 1, S_OK }, { L"syr-SY", 1, S_OK },
        { L"qps-plocm", 1, S_OK }, { L"ar-ploc-SA", 1, S_OK },
        { L"mn-Mong-CN", 2, S_OK }, { L"en-Kits", 3, S_OK },
        { L"zz-ZZ", -1, S_OK },
        { L"", -1, E_INVALIDARG }, { L"deadbeef", -1, E_INVALIDARG },
    };
    size_t i;
    LCID lcid;
    BOOL trans;
    HSTRING in, out;
    WCHAR buf[16];
    INT dir;
    HRESULT hr;

    for (i = 0; i < ARRAY_SIZE(lcid_cases); i++)
    {
        in = make_hstr(lcid_cases[i].tag);
        lcid = 0;
        hr = LcidFromBcp47(in, &lcid);
        ok(hr == S_OK && lcid == lcid_cases[i].lcid, "LcidFromBcp47(%s): hr %#lx lcid %#lx expected %#lx\n",
           wine_dbgstr_w(lcid_cases[i].tag), hr, lcid, lcid_cases[i].lcid);
        WindowsDeleteString(in);
    }

    ok(Bcp47FromLcid(0x0409, &out) == S_OK, "Bcp47FromLcid(0x0409) failed\n");
    check_hstr(out, L"en-US", "FromLcid 0x0409");
    WindowsDeleteString(out);

    ok(Bcp47FromLcid(0, &out) == E_INVALIDARG, "lcid 0\n");
    ok(Bcp47FromLcid(0x7F, &out) == E_INVALIDARG, "lcid 0x7F\n");
    ok(Bcp47FromLcid(0x1400, &out) == E_INVALIDARG, "lcid 0x1400\n");

    ok(Bcp47BufferFromLcid(0x0409, buf, 3) == E_NOT_SUFFICIENT_BUFFER, "small buf\n");
    ok(Bcp47BufferFromLcid(0x0409, buf, ARRAY_SIZE(buf)) == S_OK && !wcscmp(buf, L"en-US"), "buf ok\n");

    ok(Bcp47FromHkl((HKL)(ULONG_PTR)0x04090409, &out) == S_OK, "FromHkl failed\n");
    check_hstr(out, L"en-US", "FromHkl");
    WindowsDeleteString(out);
    ok(Bcp47FromHkl(NULL, &out) == E_INVALIDARG, "FromHkl(NULL)\n");

    for (lcid = 0x2000; lcid <= 0x4C00; lcid += 0x400)
    {
        trans = FALSE;
        ok(IsTransientLcid(lcid, &trans) == S_OK && trans, "lcid %#lx should be transient\n", lcid);
    }
    ok(IsTransientLcid(0x0409, &trans) == S_OK && !trans, "0x0409 not transient\n");
    ok(IsTransientLcid(0x1000, &trans) == S_OK && !trans, "0x1000 not transient\n");
    ok(IsTransientLcid(0x2001, &trans) == S_OK && !trans, "0x2001 not transient\n");
    ok(IsTransientLcid(0x5000, &trans) == S_OK && !trans, "0x5000 not transient\n");

    for (i = 0; i < ARRAY_SIZE(dir_cases); i++)
    {
        in = make_hstr(dir_cases[i].tag);
        dir = 99;
        hr = Bcp47GetDirectionality(in, &dir);
        ok(hr == dir_cases[i].hr && dir == dir_cases[i].dir, "Dir(%s): hr %#lx dir %d expected %#lx/%d\n",
           wine_dbgstr_w(dir_cases[i].tag), hr, dir, dir_cases[i].hr, dir_cases[i].dir);
        WindowsDeleteString(in);
    }
}

static void test_distance_and_resolution(void)
{
    static const struct { const WCHAR *a; const WCHAR *b; INT dist; } dist_cases[] = {
        { L"en-US", L"en-US", 0 },
        { L"en-Latn-US", L"en-us", 0 },
        { L"en-US", L"en-US-u-ca-gregory", 10 },
        { L"es-MX", L"es-013", 12 },
        { L"es-MX", L"es-419", 14 },
        { L"en-US", L"en", 20 },
        { L"en-US", L"en-001", 20 },
        { L"en-GB", L"en-AU", 23 },
        { L"en-US", L"en-PH", 23 },
        { L"en-US", L"en-GB", 24 },
        { L"de-AT", L"de-DE", 24 },
        { L"de-AT", L"de-CH", 25 },
        { L"zh-CN", L"zh-TW", 50 },
        { L"sr-Cyrl-RS", L"sr-Latn-RS", 50 },
        { L"en-US", L"fr-FR", 60 },
        { L"en-US", L"qps-ploc", 60 },
        { L"en-US", L"ar-SA", 100 },
        { L"en-US", L"ja-US", 90 },
        { L"und-Latn", L"en-US", 35 },
    };
    size_t i;
    HSTRING ha, hb, out;
    INT dist;
    HRESULT hr;

    for (i = 0; i < ARRAY_SIZE(dist_cases); i++)
    {
        ha = make_hstr(dist_cases[i].a);
        hb = make_hstr(dist_cases[i].b);
        dist = -1;
        hr = Bcp47GetDistance(ha, hb, &dist);
        ok(hr == S_OK && dist == dist_cases[i].dist, "Dist(%s, %s): hr %#lx dist %d expected %d\n",
           wine_dbgstr_w(dist_cases[i].a), wine_dbgstr_w(dist_cases[i].b), hr, dist, dist_cases[i].dist);
        WindowsDeleteString(ha);
        WindowsDeleteString(hb);
    }

    /* ResolveLanguages */
    hr = ResolveLanguages(';', L"de-DE;fr-FR;en-GB", ';', L"en-US;fr-CA", ';', &out);
    ok(hr == S_OK, "ResolveLanguages hr %#lx\n", hr);
    check_hstr(out, L"en-GB;fr-FR", "ResolveLanguages match");
    WindowsDeleteString(out);

    hr = ResolveLanguages(';', L"de-DE;ja-JP", ';', L"ar-SA", ';', &out);
    ok(hr == S_OK, "ResolveLanguages fallback hr %#lx\n", hr);
    check_hstr(out, L"de-DE", "ResolveLanguages fallback");
    WindowsDeleteString(out);

    /* Bcp47FindClosestLanguage */
    ha = make_hstr(L"fr-FR;en-GB;en-US");
    hb = make_hstr(L"en-AU");
    hr = Bcp47FindClosestLanguage(ha, hb, 75, &out);
    ok(hr == S_OK, "FindClosest hr %#lx\n", hr);
    check_hstr(out, L"en-GB", "FindClosest en-AU");
    WindowsDeleteString(out);
    WindowsDeleteString(ha);
    WindowsDeleteString(hb);

    /* LanguageListAsMuiForm */
    ha = make_hstr(L"de-AT;de-CH;en-US");
    hr = LanguageListAsMuiForm(';', ha, ',', &out);
    ok(hr == S_OK, "LanguageListAsMuiForm hr %#lx\n", hr);
    check_hstr(out, L"de-DE,en-US", "LanguageListAsMuiForm");
    WindowsDeleteString(out);
    WindowsDeleteString(ha);

    /* LanguageListAsMuiForm with delimiter == 0 (single-NUL-terminated HSTRING) */
    ok(WindowsCreateString(L"de-AT\0en-US", 11, &ha) == S_OK, "create NUL-delimited HSTRING\n");
    hr = LanguageListAsMuiForm(0, ha, ',', &out);
    ok(hr == S_OK, "LanguageListAsMuiForm(0) hr %#lx\n", hr);
    check_hstr(out, L"de-DE,en-US", "LanguageListAsMuiForm(0)");
    WindowsDeleteString(out);
    WindowsDeleteString(ha);
}

static void test_relevant_locales_and_profile(void)
{
    PWSTR locales = NULL;
    HSTRING out = NULL;
    BOOLEAN orig_http = 0, orig_loc = 0, val = 0;
    IActivationFactory *factory = NULL;
    HRESULT hr;

    /* GetRelevantLocalesFromLanguageTags */
    ok(GetRelevantLocalesFromLanguageTags(L"en-US", '-', FALSE, &locales) == E_INVALIDARG, "delim -\n");
    ok(GetRelevantLocalesFromLanguageTags(L"en-US", 'a', FALSE, &locales) == E_INVALIDARG, "delim a\n");
    ok(GetRelevantLocalesFromLanguageTags(L"en-US", '0', FALSE, &locales) == E_INVALIDARG, "delim 0\n");
    ok(GetRelevantLocalesFromLanguageTags(L"en-US", 0, FALSE, &locales) == E_INVALIDARG, "delim 0\n");
    ok(GetRelevantLocalesFromLanguageTags(L"deadbeef", ';', FALSE, &locales) == E_INVALIDARG, "bad tag\n");

    hr = GetRelevantLocalesFromLanguageTags(L"en-US;fr-FR", ';', FALSE, &locales);
    ok(hr == S_OK && locales != NULL, "RelevantLocales hr %#lx\n", hr);
    if (locales)
    {
        ok(wcsstr(locales, L"en-US") != NULL, "missing en-US in %s\n", wine_dbgstr_w(locales));
        ok(wcsstr(locales, L"fr-FR") != NULL, "missing fr-FR in %s\n", wine_dbgstr_w(locales));
        CoTaskMemFree(locales);
    }

    /* Unpackaged GetApplicationLanguages */
    hr = GetApplicationLanguages(NULL, ';', &out);
    ok(hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE), "unpackaged app langs hr %#lx\n", hr);

    /* Opt-outs (save & restore) */
    ok(GetHttpAcceptLanguageOptOut(&orig_http) == S_OK, "get http opt-out\n");
    ok(SetHttpAcceptLanguageOptOut() == S_OK, "set http opt-out\n");
    val = 0x55;
    ok(GetHttpAcceptLanguageOptOut(&val) == S_OK && val == 1, "http opt-out %u\n", val);
    ok(ClearHttpAcceptLanguageOptOut() == S_OK, "clear http opt-out\n");
    ok(GetHttpAcceptLanguageOptOut(&val) == S_OK && val == 0, "http opt-out cleared %u\n", val);
    if (orig_http) SetHttpAcceptLanguageOptOut();

    ok(GetUserLocaleFromLanguageProfileOptOut(&orig_loc) == S_OK, "get loc opt-out\n");
    ok(SetUserLocaleFromLanguageProfileOptOut() == S_OK, "set loc opt-out\n");
    val = 0x55;
    ok(GetUserLocaleFromLanguageProfileOptOut(&val) == S_OK && val == 1, "loc opt-out %u\n", val);
    ok(ClearUserLocaleFromLanguageProfileOptOut() == S_OK, "clear loc opt-out\n");
    ok(GetUserLocaleFromLanguageProfileOptOut(&val) == S_OK && val == 0, "loc opt-out cleared %u\n", val);
    if (orig_loc) SetUserLocaleFromLanguageProfileOptOut();

    /* Appropriate locale & closest user language */
    ok(GetAppropriateUserLocaleForUserLanguages(&out) == S_OK && out != NULL, "appropriate locale failed\n");
    WindowsDeleteString(out);

    {
        WCHAR closest[LOCALE_NAME_MAX_LENGTH];
        ok(GetClosestMatchingUserLanguage(L"en-US", 0, closest) == S_OK && closest[0] != 0, "closest user lang failed\n");
    }

    /* DllGetActivationFactory & DllGetClassObject */
    {
        typedef HRESULT (WINAPI *pDllGetActivationFactory)(HSTRING, IActivationFactory **);
        typedef HRESULT (WINAPI *pDllGetClassObject)(REFCLSID, REFIID, void **);
        HMODULE mod = GetModuleHandleW(L"bcp47langs.dll");
        pDllGetActivationFactory fn = (pDllGetActivationFactory)GetProcAddress(mod, "DllGetActivationFactory");
        pDllGetClassObject fn_co = (pDllGetClassObject)GetProcAddress(mod, "DllGetClassObject");
        HSTRING cid = make_hstr(L"Windows.Globalization.Language");
        void *ppv = (void *)0xdead;

        ok(fn != NULL, "DllGetActivationFactory missing\n");
        if (fn)
        {
            hr = fn(cid, &factory);
            ok(hr == CLASS_E_CLASSNOTAVAILABLE && factory == NULL, "activation factory hr %#lx\n", hr);
            hr = fn(NULL, &factory);
            ok(hr == E_INVALIDARG && factory == NULL, "activation factory NULL hr %#lx\n", hr);
        }
        ok(fn_co != NULL, "DllGetClassObject missing\n");
        if (fn_co)
        {
            static const GUID dummy_clsid = { 0x11111111, 0x2222, 0x3333, { 0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb } };
            static const GUID iid_unk = { 0x00000000, 0x0000, 0x0000, { 0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46 } };
            hr = fn_co(&dummy_clsid, &iid_unk, &ppv);
            ok(hr == CLASS_E_CLASSNOTAVAILABLE && ppv == NULL, "DllGetClassObject hr %#lx\n", hr);
        }
        WindowsDeleteString(cid);
    }
}

static void test_all_scripts_and_grandfathered(void)
{
    static const WCHAR * const rtl_scripts[] = {
        L"Adlm", L"Arab", L"Aran", L"Armi", L"Avst", L"Cprt", L"Egyd", L"Egyh", L"Hatr",
        L"Hebr", L"Ital", L"Khar", L"Linb", L"Mand", L"Merc", L"Nkoo", L"Orkh", L"Phli",
        L"Phlp", L"Phlv", L"Phnx", L"Prti", L"Samr", L"Sarb", L"Syrc", L"Syre", L"Syrj",
        L"Syrn", L"Thaa",
    };
    static const struct { const WCHAR *gf; const WCHAR *pref; } gf_cases[] = {
        { L"art-lojban", L"jbo" }, { L"en-GB-oed", L"en-GB-oxendict" },
        { L"i-ami", L"ami" }, { L"i-bnn", L"bnn" }, { L"i-hak", L"hak" },
        { L"i-klingon", L"tlh" }, { L"i-lux", L"lb" }, { L"i-navajo", L"nv" },
        { L"i-pwn", L"pwn" }, { L"i-tao", L"tao" }, { L"i-tay", L"tay" },
        { L"i-tsu", L"tsu" }, { L"no-bok", L"nb" }, { L"no-nyn", L"nn" },
        { L"sgn-BE-FR", L"sfb" }, { L"sgn-BE-NL", L"vgt" }, { L"sgn-CH-DE", L"sgg" },
        { L"zh-guoyu", L"cmn" }, { L"zh-hakka", L"hak" }, { L"zh-min-nan", L"nan" },
        { L"zh-xiang", L"hsn" },
    };
    size_t i;
    WCHAR buf[32];
    HSTRING in, out;
    INT dir;

    for (i = 0; i < ARRAY_SIZE(rtl_scripts); i++)
    {
        swprintf(buf, ARRAY_SIZE(buf), L"en-%s", rtl_scripts[i]);
        in = make_hstr(buf);
        dir = -1;
        ok(Bcp47GetDirectionality(in, &dir) == S_OK && dir == 1, "%s: dir %d expected 1\n", wine_dbgstr_w(buf), dir);
        WindowsDeleteString(in);
    }

    in = make_hstr(L"en-Phag");
    ok(Bcp47GetDirectionality(in, &dir) == S_OK && dir == 2, "Phag dir %d\n", dir);
    WindowsDeleteString(in);

    in = make_hstr(L"en-Mero");
    ok(Bcp47GetDirectionality(in, &dir) == S_OK && dir == 3, "Mero dir %d\n", dir);
    WindowsDeleteString(in);

    for (i = 0; i < ARRAY_SIZE(gf_cases); i++)
    {
        in = make_hstr(gf_cases[i].gf);
        out = NULL;
        ok(Bcp47Normalize(in, &out) == S_OK, "gf %s\n", wine_dbgstr_w(gf_cases[i].gf));
        if (out) check_hstr(out, gf_cases[i].pref, "grandfathered");
        WindowsDeleteString(out);
        WindowsDeleteString(in);
    }

    /* Transient LCID fallbacks */
    ok(Bcp47FromLcid(0x2000, &out) == S_OK, "0x2000\n");
    check_hstr(out, L"qaa-Latn", "transient 0x2000");
    WindowsDeleteString(out);

    ok(Bcp47FromLcid(0x2C00, &out) == S_OK, "0x2C00\n");
    check_hstr(out, L"qad-Latn", "transient 0x2C00");
    WindowsDeleteString(out);
}

static void test_profile_and_app_mutations(void)
{
    static const WCHAR test_pfn[] = L"WineTest.Bcp47App_1234567890abc";
    HSTRING orig_langs = NULL, out = NULL;
    SIZE_T count = 0;
    HRESULT hr;

    /* Save existing user languages */
    GetUserLanguages(';', &orig_langs);

    /* App manifest & override round-trip with explicit packageFamilyName */
    ok(SetApplicationManifestLanguages(test_pfn, ';', L"de-DE;fr-FR;en-US") == S_OK, "set manifest\n");
    ok(GetApplicationManifestLanguages(test_pfn, ';', &out) == S_OK, "get manifest\n");
    check_hstr(out, L"de-DE;fr-FR;en-US", "AppManifestLanguages");
    WindowsDeleteString(out);

    ok(SetApplicationLanguageOverride(test_pfn, L"deadbeef") == E_INVALIDARG, "bad override\n");
    ok(SetApplicationLanguageOverride(test_pfn, L"fr-FR") == S_OK, "set override\n");
    ok(GetApplicationLanguageOverride(test_pfn, &out) == S_OK, "get override\n");
    check_hstr(out, L"fr-FR", "AppOverride");
    WindowsDeleteString(out);

    ok(GetApplicationLanguages(test_pfn, ';', &out) == S_OK && out != NULL, "get app langs\n");
    ok(!wcsncmp(WindowsGetStringRawBuffer(out, NULL), L"fr-FR", 5), "override should come first\n");
    WindowsDeleteString(out);

    ok(ClearApplicationLanguageOverride(test_pfn) == S_OK, "clear override\n");
    ok(GetApplicationLanguageOverride(test_pfn, &out) == S_OK && out == NULL, "cleared override\n");
    ok(ClearApplicationManifestLanguages(test_pfn) == S_OK, "clear manifest\n");

    /* User language list mutations & input methods */
    ok(SetUserLanguagesInternal(';', L"en-US;de-DE") == S_OK, "SetUserLanguagesInternal\n");
    ok(AppendUserLanguages(';', L"fr-FR") == S_OK, "AppendUserLanguages\n");
    ok(AppendUserLanguageInternal(0x0411) == S_OK, "AppendUserLanguageInternal ja-JP\n");
    ok(GetUserLanguages(';', &out) == S_OK, "GetUserLanguages after set\n");
    check_hstr(out, L"en-US;de-DE;fr-FR;ja-JP", "UpdatedUserLanguages");
    WindowsDeleteString(out);

    ok(SetUserLanguageInputMethods(L"en-US", ';', L"0409:00000409") == S_OK, "set IM\n");
    ok(AppendUserLanguageInputMethods(L"en-US", ';', L"0409:00010409") == S_OK, "append IM\n");
    ok(GetUserLanguageInputMethods(L"en-US", ';', &out) == S_OK && out != NULL, "get IM\n");
    ok(wcsstr(WindowsGetStringRawBuffer(out, NULL), L"0409:00000409") != NULL, "missing IM 1\n");
    ok(wcsstr(WindowsGetStringRawBuffer(out, NULL), L"0409:00010409") != NULL, "missing IM 2\n");
    WindowsDeleteString(out);

    ok(RemoveUserLanguageInputMethods(L"en-US", ';', L"0409:00010409") == S_OK, "remove IM\n");
    ok(RemoveInputsForAllLanguagesInternal() == S_OK, "remove all IM\n");

    ok(SetInputMethodOverride(L"0409:00000409") == S_OK, "set IM override\n");
    ok(GetInputMethodOverrideForUser(NULL, &out) == S_OK, "get IM override\n");
    check_hstr(out, L"0409:00000409", "IM override");
    WindowsDeleteString(out);
    ok(SetInputMethodOverride(NULL) == S_OK, "clear IM override\n");

    /* Display language overrides & serialized profile & all-users */
    ok(SetUserDisplayLanguageOverride(L"en-US") == S_OK, "set disp override\n");
    ok(GetUserDisplayLanguageOverride(&out) == S_OK, "get disp override\n");
    check_hstr(out, L"en-US", "DispOverride");
    WindowsDeleteString(out);
    ok(ClearUserDisplayLanguageOverride() == S_OK, "clear disp override\n");

    ok(SetStartingUserDisplayLanguage(L"en-US") == S_OK, "set starting disp\n");
    ok(GetStartingUserDisplayLanguage(&out) == S_OK, "get starting disp\n");
    check_hstr(out, L"en-US", "StartingDisp");
    WindowsDeleteString(out);

    ok(GetPendingUserDisplayLanguage(&out) == S_OK, "get pending disp\n");
    WindowsDeleteString(out);
    ok(SetPreviousUserDisplayLanguages() == S_OK, "set prev disp\n");

    ok(GetUserLanguagesForUser(NULL, ';', &out) == S_OK && out != NULL, "user langs for user\n");
    WindowsDeleteString(out);
    ok(GetSerializedUserLanguagesForUser(NULL, ';', &out) == S_OK && out != NULL, "serialized for user\n");
    WindowsDeleteString(out);
    ok(GetAppropriateUserPreferredAndDisplayLanguagesForUser(NULL, ';', &out) == S_OK && out != NULL, "pref+disp for user\n");
    WindowsDeleteString(out);
    ok(GetSerializedUserLanguageProfile(&out) == S_OK && out != NULL, "serialized profile\n");
    WindowsDeleteString(out);

    count = 0;
    ok(GetUserLanguagesForAllUsers(';', &out, &count, TRUE) == S_OK && out != NULL && count > 0, "all users langs\n");
    WindowsDeleteString(out);

    hr = GetDisplayLanguagesForAllUsers(';', &out, &count);
    ok(hr == E_ACCESSDENIED || hr == S_OK, "GetDisplayLanguagesForAllUsers hr %#lx\n", hr);
    WindowsDeleteString(out);

    /* Restore original user languages */
    if (orig_langs)
    {
        SetUserLanguagesInternal(';', WindowsGetStringRawBuffer(orig_langs, NULL));
        WindowsDeleteString(orig_langs);
    }
}

START_TEST(bcp47langs)
{
    test_GetFontFallbackLanguageList();
    test_GetUserLanguages();
    test_well_formed();
    test_normalize_and_subtags();
    test_forms_and_compact();
    test_lcid_hkl_directionality();
    test_distance_and_resolution();
    test_relevant_locales_and_profile();
    test_all_scripts_and_grandfathered();
    test_profile_and_app_mutations();
}
