/*
 * Conformance tests for bcp47mrm.dll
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
#include <math.h>
#include <windows.h>
#include "winstring.h"

#include "wine/test.h"

HRESULT WINAPI Bcp47GetDistanceCString(PCWSTR, PCWSTR, INT *);
HRESULT WINAPI Bcp47GetNeutralFormCString(PCWSTR, PWSTR);
HRESULT WINAPI Bcp47IsValid(HSTRING, BOOL *);
INT WINAPI CompareBcp47Tags(PCWSTR, PCWSTR);
HRESULT WINAPI FormatLanguageList(PCWSTR, WCHAR, UINT32, WCHAR, SIZE_T *, PWSTR);
HRESULT WINAPI FormatLanguageTag(PCWSTR, UINT32, SIZE_T, PWSTR);
HRESULT WINAPI GetApplicationLanguagesWithUserLanguagesFallback(PCWSTR, SIZE_T *, PWSTR);
HRESULT WINAPI GetApplicationLayoutDirection(PCWSTR, INT *);
HRESULT WINAPI GetClosenessOfUnIsoRegionTags(PCWSTR, PCWSTR, double *);
USHORT WINAPI GetCompositeRegionCode(PCWSTR);
HRESULT WINAPI GetDistanceOfClosestLanguageInList(PCWSTR, PCWSTR, WCHAR, double *);
HRESULT WINAPI GetLanguageDirectionality(PCWSTR, INT *);
HRESULT WINAPI GetMrtDisplayLanguageList(WCHAR, HSTRING *);
USHORT WINAPI GetParentCompositeRegionCode(UINT32);
BOOLEAN WINAPI IsValidTag(PCWSTR);
BOOLEAN WINAPI IsValidUnIsoRegionTag(PCWSTR);
BOOLEAN WINAPI IsWellFormedTag(PCWSTR);

static HSTRING make_hstr(const WCHAR *s)
{
    HSTRING h = NULL;
    ok(WindowsCreateString(s, (UINT32)wcslen(s), &h) == S_OK, "WindowsCreateString failed\n");
    return h;
}

static BOOL approx_eq(double a, double b)
{
    return fabs(a - b) < 1e-6;
}

static void test_predicates(void)
{
    HSTRING h;
    BOOL valid;
    HRESULT hr;

    ok(IsWellFormedTag(L"zz-ZZ") == TRUE, "zz-ZZ well-formed\n");
    ok(IsValidTag(L"zz-ZZ") == FALSE, "zz-ZZ not valid\n");
    ok(IsWellFormedTag(L"deadbeef") == FALSE, "deadbeef not well-formed\n");
    ok(IsValidTag(L"deadbeef") == FALSE, "deadbeef not valid\n");
    ok(IsWellFormedTag(L"Latn") == FALSE, "Latn not well-formed\n");
    ok(IsWellFormedTag(L"x-priv") == TRUE, "x-priv well-formed\n");
    ok(IsValidTag(L"x-priv") == FALSE, "x-priv not valid\n");
    ok(IsWellFormedTag(L"cel-gaulish") == TRUE, "cel-gaulish well-formed\n");
    ok(IsValidTag(L"cel-gaulish") == FALSE, "cel-gaulish not valid\n");
    ok(IsValidTag(L"en-US") == TRUE, "en-US valid\n");
    ok(IsValidTag(L"zh-Hans-CN") == TRUE, "zh-Hans-CN valid\n");
    ok(IsValidTag(L"qps-ploc") == TRUE, "qps-ploc valid\n");
    ok(IsValidTag(L"und") == FALSE, "und without script not valid\n");
    ok(IsValidTag(L"und-Latn") == TRUE, "und-Latn valid\n");
    ok(IsValidTag(NULL) == FALSE, "NULL not valid\n");
    ok(IsWellFormedTag(NULL) == FALSE, "NULL not well-formed\n");

    ok(Bcp47IsValid(NULL, NULL) == E_POINTER, "E_POINTER expected\n");

    h = make_hstr(L"deadbeef");
    valid = TRUE;
    hr = Bcp47IsValid(h, &valid);
    ok(hr == S_OK && !valid, "deadbeef: hr %#lx valid %d\n", hr, valid);
    WindowsDeleteString(h);

    h = make_hstr(L"en-US");
    valid = FALSE;
    hr = Bcp47IsValid(h, &valid);
    ok(hr == S_OK && valid, "en-US: hr %#lx valid %d\n", hr, valid);
    WindowsDeleteString(h);

    h = make_hstr(L"en-u-aa-u-bb");
    valid = TRUE;
    hr = Bcp47IsValid(h, &valid);
    ok(hr == S_OK && !valid, "dup singleton: hr %#lx valid %d\n", hr, valid);
    WindowsDeleteString(h);

    /* Embedded NUL returns S_OK with FALSE */
    ok(WindowsCreateString(L"en\0US", 5, &h) == S_OK, "create embedded NUL\n");
    valid = TRUE;
    hr = Bcp47IsValid(h, &valid);
    ok(hr == S_OK && !valid, "embedded NUL: hr %#lx valid %d\n", hr, valid);
    WindowsDeleteString(h);
}

static void test_compare(void)
{
    ok(CompareBcp47Tags(L"en-US", L"en-US") == 0, "equal\n");
    ok(CompareBcp47Tags(L"en-Latn-US", L"en-us") == 0, "canonical equal\n");
    ok(CompareBcp47Tags(L"en-US", L"en-US-u-ca-gregory") == 0, "extensions ignored\n");
    ok(CompareBcp47Tags(L"en-US", L"en") == -1, "neutral sorts greater\n");
    ok(CompareBcp47Tags(L"en", L"en-US") == 1, "neutral sorts greater reversed\n");
    ok(CompareBcp47Tags(NULL, L"en") == -1, "NULL < valid\n");
    ok(CompareBcp47Tags(L"en", NULL) == 1, "valid > NULL\n");
    ok(CompareBcp47Tags(NULL, NULL) == 0, "NULL == NULL\n");
    ok(CompareBcp47Tags(L"deadbeef", L"en") == -1, "invalid < valid\n");
    ok(CompareBcp47Tags(L"deadbeef", L"zzzz") == 0, "invalid == invalid\n");
    ok(CompareBcp47Tags(L"en-US", L"fr-FR") < 0, "en < fr\n");
    ok(CompareBcp47Tags(L"fr-FR", L"en-US") > 0, "fr > en\n");
}

static void test_formatting(void)
{
    WCHAR buf[128];
    SIZE_T n;
    HRESULT hr;

    /* FormatLanguageTag */
    ok(FormatLanguageTag(NULL, 0x80, ARRAY_SIZE(buf), buf) == E_POINTER, "NULL tag\n");
    ok(FormatLanguageTag(L"en-US", 0x80, ARRAY_SIZE(buf), NULL) == E_POINTER, "NULL buf\n");
    ok(FormatLanguageTag(L"deadbeef", 0x80, ARRAY_SIZE(buf), buf) == HRESULT_FROM_WIN32(ERROR_INVALID_DATA), "invalid tag\n");

    ok(FormatLanguageTag(L"en-Latn-US", 0x80, ARRAY_SIZE(buf), buf) == S_OK && !wcscmp(buf, L"en-US"), "0x80: %s\n", wine_dbgstr_w(buf));
    ok(FormatLanguageTag(L"en-US", 0x04, ARRAY_SIZE(buf), buf) == S_OK && !wcscmp(buf, L"Latn"), "0x04 -> 0x0104: %s\n", wine_dbgstr_w(buf));
    ok(FormatLanguageTag(L"en-US", 0x07, ARRAY_SIZE(buf), buf) == S_OK && !wcscmp(buf, L"en"), "0x07: %s\n", wine_dbgstr_w(buf));
    ok(FormatLanguageTag(L"zh-CN", 0x07, ARRAY_SIZE(buf), buf) == S_OK && !wcscmp(buf, L"zh-Hans"), "zh-CN 0x07: %s\n", wine_dbgstr_w(buf));
    ok(FormatLanguageTag(L"en-US", 0x08, ARRAY_SIZE(buf), buf) == S_OK && !wcscmp(buf, L"US"), "0x08: %s\n", wine_dbgstr_w(buf));
    ok(FormatLanguageTag(L"de-AT", 0x400, ARRAY_SIZE(buf), buf) == S_OK && !wcscmp(buf, L"de-DE"), "0x400: %s\n", wine_dbgstr_w(buf));
    ok(FormatLanguageTag(L"en-US", 0x80, 3, buf) == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), "small buf\n");

    /* Bcp47GetNeutralFormCString */
    ok(Bcp47GetNeutralFormCString(NULL, buf) == E_POINTER, "neutral NULL\n");
    ok(Bcp47GetNeutralFormCString(L"en-US", NULL) == E_POINTER, "neutral NULL out\n");
    ok(Bcp47GetNeutralFormCString(L"deadbeef", buf) == E_INVALIDARG, "neutral invalid\n");
    ok(Bcp47GetNeutralFormCString(L"en-US", buf) == S_OK && !wcscmp(buf, L"en"), "neutral en-US: %s\n", wine_dbgstr_w(buf));
    ok(Bcp47GetNeutralFormCString(L"zh-TW", buf) == S_OK && !wcscmp(buf, L"zh-Hant"), "neutral zh-TW: %s\n", wine_dbgstr_w(buf));

    /* FormatLanguageList */
    n = 0;
    hr = FormatLanguageList(L"en-Latn-US;zh-CN", ';', 0x07, ',', &n, NULL);
    ok(hr == S_OK && n == 11, "probe hr %#lx n %Iu\n", hr, n);

    n = 5;
    hr = FormatLanguageList(L"en-Latn-US;zh-CN", ';', 0x07, ',', &n, buf);
    ok(hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) && n == 11 && buf[0] == 0, "small list hr %#lx n %Iu\n", hr, n);

    hr = FormatLanguageList(L"en-Latn-US;zh-CN", ';', 0x07, ',', &n, buf);
    ok(hr == S_OK && n == 11 && !wcscmp(buf, L"en,zh-Hans"), "list hr %#lx n %Iu buf %s\n", hr, n, wine_dbgstr_w(buf));

    /* Double-NUL outDelim == 0 */
    n = 1;
    ok(FormatLanguageList(L"en-US;fr-FR", ';', 0x07, 0, &n, buf) == E_INVALIDARG, "double-nul cap < 2\n");

    n = 0;
    hr = FormatLanguageList(L"en-US;fr-FR", ';', 0x07, 0, &n, NULL);
    ok(hr == S_OK && n == 7, "double-nul probe hr %#lx n %Iu\n", hr, n);

    hr = FormatLanguageList(L"en-US;fr-FR", ';', 0x07, 0, &n, buf);
    ok(hr == S_OK && !wcscmp(buf, L"en") && !wcscmp(buf + 3, L"fr") && buf[6] == 0, "double-nul out\n");

    /* Double-NUL inDelim == 0 */
    n = ARRAY_SIZE(buf);
    hr = FormatLanguageList(L"en-Latn-US\0fr-Latn-FR\0", 0, 0x80, ';', &n, buf);
    ok(hr == S_OK && !wcscmp(buf, L"en-US;fr-FR"), "double-nul in: %s\n", wine_dbgstr_w(buf));

    /* Invalid tag in list returns ERROR_INVALID_DATA */
    n = ARRAY_SIZE(buf);
    hr = FormatLanguageList(L"en-US;deadbeef", ';', 0x80, ';', &n, buf);
    ok(hr == HRESULT_FROM_WIN32(ERROR_INVALID_DATA), "bad list tag hr %#lx\n", hr);

    /* Force-script on private-use emits Zyyy */
    ok(FormatLanguageTag(L"x-priv", 0x0104, ARRAY_SIZE(buf), buf) == S_OK && !wcscmp(buf, L"Zyyy"),
       "x-priv 0x0104: %s\n", wine_dbgstr_w(buf));
}

static void test_region_hierarchy(void)
{
    double c;

    ok(IsValidUnIsoRegionTag(L"US") == TRUE, "US\n");
    ok(IsValidUnIsoRegionTag(L"us") == TRUE, "us\n");
    ok(IsValidUnIsoRegionTag(L"419") == TRUE, "419\n");
    ok(IsValidUnIsoRegionTag(L"001") == TRUE, "001\n");
    ok(IsValidUnIsoRegionTag(L"ZZZ") == FALSE, "ZZZ\n");
    ok(IsValidUnIsoRegionTag(L"ZZ") == FALSE, "ZZ\n");
    ok(IsValidUnIsoRegionTag(NULL) == FALSE, "NULL\n");

    ok(GetCompositeRegionCode(L"US") == 840, "US -> 840\n");
    ok(GetCompositeRegionCode(L"CA") == 124, "CA -> 124\n");
    ok(GetCompositeRegionCode(L"GB") == 826, "GB -> 826\n");
    ok(GetCompositeRegionCode(L"JP") == 392, "JP -> 392\n");
    ok(GetCompositeRegionCode(L"MX") == 484, "MX -> 484\n");
    ok(GetCompositeRegionCode(L"001") == 1, "001 -> 1\n");
    ok(GetCompositeRegionCode(L"419") == 419, "419 -> 419\n");
    ok(GetCompositeRegionCode(L"??") == 0, "?? -> 0\n");
    ok(GetCompositeRegionCode(NULL) == 0, "NULL -> 0\n");

    ok(GetParentCompositeRegionCode(840) == 21, "840 -> 21\n");
    ok(GetParentCompositeRegionCode(21) == 19, "21 -> 19\n");
    ok(GetParentCompositeRegionCode(19) == 1, "19 -> 1\n");
    ok(GetParentCompositeRegionCode(1) == 0, "1 -> 0\n");
    ok(GetParentCompositeRegionCode(0) == 0, "0 -> 0\n");
    ok(GetParentCompositeRegionCode(826) == 154, "826 -> 154\n");
    ok(GetParentCompositeRegionCode(154) == 150, "154 -> 150\n");
    ok(GetParentCompositeRegionCode(150) == 1, "150 -> 1\n");
    ok(GetParentCompositeRegionCode(484) == 13, "484 -> 13\n");
    ok(GetParentCompositeRegionCode(13) == 419, "13 -> 419\n");
    ok(GetParentCompositeRegionCode(419) == 19, "419 -> 19\n");
    ok(GetParentCompositeRegionCode(392) == 30, "392 -> 30\n");
    ok(GetParentCompositeRegionCode(30) == 142, "30 -> 142\n");
    ok(GetParentCompositeRegionCode(9999) == 1, "unknown -> 1\n");

    /* Asymmetric closeness */
    ok(GetClosenessOfUnIsoRegionTags(L"US", L"US", &c) == S_OK && approx_eq(c, 1.0), "US/US %.2f\n", c);
    ok(GetClosenessOfUnIsoRegionTags(L"US", L"021", &c) == S_OK && approx_eq(c, 0.75), "US/021 %.2f\n", c);
    ok(GetClosenessOfUnIsoRegionTags(L"US", L"019", &c) == S_OK && approx_eq(c, 0.50), "US/019 %.2f\n", c);
    ok(GetClosenessOfUnIsoRegionTags(L"US", L"001", &c) == S_OK && approx_eq(c, 0.25), "US/001 %.2f\n", c);
    ok(GetClosenessOfUnIsoRegionTags(L"021", L"US", &c) == S_OK && approx_eq(c, 0.0), "021/US %.2f\n", c);
    ok(GetClosenessOfUnIsoRegionTags(L"US", L"CA", &c) == S_OK && approx_eq(c, 0.0), "US/CA %.2f\n", c);
    ok(GetClosenessOfUnIsoRegionTags(L"ZZ", L"US", &c) == E_INVALIDARG, "ZZ invalid\n");
    ok(GetClosenessOfUnIsoRegionTags(NULL, L"US", &c) == E_POINTER, "NULL ptr\n");
}

static void test_distance_and_lists(void)
{
    INT dist;
    double score;
    INT dir;
    SIZE_T n;
    WCHAR buf[256];
    HSTRING mrt = NULL;
    HRESULT hr;

    /* Bcp47GetDistanceCString */
    ok(Bcp47GetDistanceCString(NULL, L"en-US", &dist) == E_POINTER, "dist NULL\n");
    ok(Bcp47GetDistanceCString(L"en-US", L"en-US", &dist) == S_OK && dist == 0, "exact %d\n", dist);
    ok(Bcp47GetDistanceCString(L"en-US", L"en", &dist) == S_OK && dist == 20, "neutral %d\n", dist);
    ok(Bcp47GetDistanceCString(L"es-MX", L"es-013", &dist) == S_OK && dist == 12, "M49 1-hop %d\n", dist);
    ok(Bcp47GetDistanceCString(L"es-MX", L"es-419", &dist) == S_OK && dist == 14, "M49 2-hop %d\n", dist);
    ok(Bcp47GetDistanceCString(L"en-US", L"ar-SA", &dist) == S_OK && dist == 100, "unrelated %d\n", dist);

    /* GetDistanceOfClosestLanguageInList */
    ok(GetDistanceOfClosestLanguageInList(NULL, L"en-US", ';', &score) == E_POINTER, "NULL\n");
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"en-US;fr-FR", ';', &score) == S_OK && approx_eq(score, 1.0), "idx0 exact %.4f\n", score);
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"fr-FR;en-US", ';', &score) == S_OK && approx_eq(score, 0.9), "idx1 exact %.4f\n", score);
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"en;fr-FR", ';', &score) == S_OK && approx_eq(score, 0.98), "idx0 neutral %.4f\n", score);
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"ja-JP", ';', &score) == S_OK && approx_eq(score, 0.0), "unrelated %.4f\n", score);
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"fr-FR\0en-US\0", 0, &score) == S_OK && approx_eq(score, 0.9), "double-nul %.4f\n", score);
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"en-GB;en-US", ';', &score) == S_OK && approx_eq(score, 0.9), "later exact beats earlier 0.76 %.4f\n", score);
    /* Index 8 (7 <= idx < 12): (12 - 8) * 0.05 + 1.0 / 20.0 = 0.25 */
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"ja-JP;ko-KR;ru-RU;ar-SA;he-IL;th-TH;el-GR;hi-IN;en-US", ';', &score) == S_OK && approx_eq(score, 0.25), "idx8 %.4f\n", score);
    /* Index 12 (>= 12): 1.0 / 20.0 = 0.05 */
    ok(GetDistanceOfClosestLanguageInList(L"en-US", L"ja-JP;ko-KR;ru-RU;ar-SA;he-IL;th-TH;el-GR;hi-IN;bn-BD;ta-IN;te-IN;kn-IN;en-US", ';', &score) == S_OK && approx_eq(score, 0.05), "idx12 %.4f\n", score);
    ok(GetDistanceOfClosestLanguageInList(L"deadbeef", L"en-US", ';', &score) == HRESULT_FROM_WIN32(ERROR_NO_MATCH), "no match\n");

    /* Directionality & App Layout Direction */
    ok(GetLanguageDirectionality(NULL, &dir) == E_POINTER, "dir NULL\n");
    ok(GetLanguageDirectionality(L"deadbeef", &dir) == E_INVALIDARG && dir == -1, "dir bad\n");
    ok(GetLanguageDirectionality(L"zz-ZZ", &dir) == S_OK && dir == -1, "dir unknown valid\n");
    ok(GetLanguageDirectionality(L"en-US", &dir) == S_OK && dir == 0, "dir LTR\n");
    ok(GetLanguageDirectionality(L"ar-SA", &dir) == S_OK && dir == 1, "dir RTL\n");
    ok(GetLanguageDirectionality(L"mn-Mong-CN", &dir) == S_OK && dir == 2, "dir TTB-LTR\n");
    ok(GetLanguageDirectionality(L"en-Kits", &dir) == S_OK && dir == 3, "dir TTB-RTL\n");

    dir = 99;
    hr = GetApplicationLayoutDirection(NULL, &dir);
    ok(hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE) && dir == -1, "unpackaged layout dir %#lx %d\n", hr, dir);

    /* GetApplicationLanguagesWithUserLanguagesFallback */
    n = 0;
    hr = GetApplicationLanguagesWithUserLanguagesFallback(NULL, &n, NULL);
    ok(hr == S_OK && n > 1, "app langs fallback probe hr %#lx n %Iu\n", hr, n);
    if (n <= ARRAY_SIZE(buf))
    {
        hr = GetApplicationLanguagesWithUserLanguagesFallback(NULL, &n, buf);
        ok(hr == S_OK && buf[0] != 0, "app langs fallback hr %#lx buf %s\n", hr, wine_dbgstr_w(buf));
    }

    /* GetMrtDisplayLanguageList */
    ok(GetMrtDisplayLanguageList(';', NULL) == E_POINTER, "MRT NULL\n");
    hr = GetMrtDisplayLanguageList(';', &mrt);
    ok(hr == S_OK && mrt != NULL, "GetMrtDisplayLanguageList hr %#lx\n", hr);
    WindowsDeleteString(mrt);
}

START_TEST(bcp47mrm)
{
    test_predicates();
    test_compare();
    test_formatting();
    test_region_hierarchy();
    test_distance_and_lists();
}
