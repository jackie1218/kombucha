/*
 * Copyright 2021 Rémi Bernon for CodeWeavers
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
#include <limits.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"

#include "initguid.h"
#include "objbase.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Globalization
#define WIDL_using_Windows_Globalization_DateTimeFormatting
#define WIDL_using_Windows_Globalization_NumberFormatting
#include "windows.globalization.h"
#include "windows.globalization.datetimeformatting.h"
#include "windows.globalization.numberformatting.h"
#define WIDL_using_Windows_System_UserProfile
#include "windows.system.userprofile.h"

#include "wine/test.h"

/* kernel32.dll */
static INT (WINAPI *pGetUserDefaultGeoName)(LPWSTR, int);

#define check_interface( obj, iid ) check_interface_( __LINE__, obj, iid )
static void check_interface_( unsigned int line, void *obj, const IID *iid )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    IUnknown_Release( unk );
}

static void test_GlobalizationPreferences(void)
{
    static const WCHAR *class_name = L"Windows.System.UserProfile.GlobalizationPreferences";

    IGlobalizationPreferencesStatics *preferences_statics = NULL;
    IVectorView_HSTRING *languages = NULL, *calendars, *clocks, *currencies;
    IActivationFactory *factory = NULL;
    IInspectable *inspectable = NULL, *tmp_inspectable = NULL;
    IAgileObject *agile_object = NULL, *tmp_agile_object = NULL;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    HSTRING str, tmp_str;
    const WCHAR *buf;
    BOOLEAN found;
    HRESULT hr;
    UINT32 len;
    UINT32 i, size;

    GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH);

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "WindowsCreateString failed, hr %#lx\n", hr);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory failed, hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w(class_name));
        WindowsDeleteString(str);
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &IID_IInspectable, (void **)&inspectable);
    ok(hr == S_OK, "IActivationFactory_QueryInterface IID_IInspectable failed, hr %#lx\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IAgileObject, (void **)&agile_object);
    ok(hr == S_OK, "IActivationFactory_QueryInterface IID_IAgileObject failed, hr %#lx\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IGlobalizationPreferencesStatics, (void **)&preferences_statics);
    ok(hr == S_OK, "IActivationFactory_QueryInterface IID_IGlobalizationPreferencesStatics failed, hr %#lx\n", hr);

    hr = IGlobalizationPreferencesStatics_QueryInterface(preferences_statics, &IID_IInspectable, (void **)&tmp_inspectable);
    ok(hr == S_OK, "IGlobalizationPreferencesStatics_QueryInterface IID_IInspectable failed, hr %#lx\n", hr);
    ok(tmp_inspectable == inspectable, "IGlobalizationPreferencesStatics_QueryInterface IID_IInspectable returned %p, expected %p\n", tmp_inspectable, inspectable);
    IInspectable_Release(tmp_inspectable);

    hr = IGlobalizationPreferencesStatics_QueryInterface(preferences_statics, &IID_IAgileObject, (void **)&tmp_agile_object);
    ok(hr == S_OK, "IGlobalizationPreferencesStatics_QueryInterface IID_IAgileObject failed, hr %#lx\n", hr);
    ok(tmp_agile_object == agile_object, "IGlobalizationPreferencesStatics_QueryInterface IID_IAgileObject returned %p, expected %p\n", tmp_agile_object, agile_object);
    IAgileObject_Release(tmp_agile_object);

    hr = IGlobalizationPreferencesStatics_get_HomeGeographicRegion(preferences_statics, &tmp_str);
    ok(hr == S_OK, "IGlobalizationPreferencesStatics_get_HomeGeographicRegion failed, hr %#lx\n", hr);

    buf = WindowsGetStringRawBuffer(tmp_str, &len);
    ok(buf != NULL && len > 0, "WindowsGetStringRawBuffer returned buf %p, len %u\n", buf, len);
    if (pGetUserDefaultGeoName)
    {
        WCHAR country[16];
        DWORD geolen;
        geolen = pGetUserDefaultGeoName(country, ARRAY_SIZE(country));
        ok(broken(geolen == 1) || /* Win10 1709 */
           (wcslen(country) == len && !memcmp(buf, country, len)),
           "IGlobalizationPreferencesStatics_get_HomeGeographicRegion returned len %u, str %s, expected %s\n",
           len, wine_dbgstr_w(buf), wine_dbgstr_w(country));
    }

    WindowsDeleteString(tmp_str);

    hr = IGlobalizationPreferencesStatics_get_Languages(preferences_statics, &languages);
    ok(hr == S_OK, "IGlobalizationPreferencesStatics_get_Languages failed, hr %#lx\n", hr);

    hr = IVectorView_HSTRING_QueryInterface(languages, &IID_IInspectable, (void **)&tmp_inspectable);
    ok(hr == S_OK, "IVectorView_HSTRING_QueryInterface failed, hr %#lx\n", hr);
    ok(tmp_inspectable != inspectable, "IVectorView_HSTRING_QueryInterface returned %p, expected %p\n", tmp_inspectable, inspectable);
    IInspectable_Release(tmp_inspectable);

    hr = IVectorView_HSTRING_QueryInterface(languages, &IID_IAgileObject, (void **)&tmp_agile_object);
    ok(hr == S_OK, "IVectorView_HSTRING_QueryInterface failed, hr %#lx\n", hr);
    ok(tmp_agile_object != agile_object, "IVectorView_HSTRING_QueryInterface IID_IAgileObject returned agile_object\n");
    IAgileObject_Release(tmp_agile_object);

    size = 0xdeadbeef;
    hr = IVectorView_HSTRING_get_Size(languages, &size);
    ok(hr == S_OK, "IVectorView_HSTRING_get_Size failed, hr %#lx\n", hr);
    ok(size != 0 && size != 0xdeadbeef, "IVectorView_HSTRING_get_Size returned %u\n", size);

    hr = IVectorView_HSTRING_GetAt(languages, 0, &tmp_str);
    ok(hr == S_OK, "IVectorView_HSTRING_GetAt failed, hr %#lx\n", hr);
    buf = WindowsGetStringRawBuffer(tmp_str, &len);
    ok(buf != NULL && len > 0, "WindowsGetStringRawBuffer returned buf %p, len %u\n", buf, len);

    ok(wcslen(locale) == len && !memcmp(buf, locale, len),
       "IGlobalizationPreferencesStatics_get_Languages 0 returned len %u, str %s, expected %s\n",
       len, wine_dbgstr_w(buf), wine_dbgstr_w(locale));

    i = 0xdeadbeef;
    found = FALSE;
    hr = IVectorView_HSTRING_IndexOf(languages, tmp_str, &i, &found);
    ok(hr == S_OK, "IVectorView_HSTRING_IndexOf failed, hr %#lx\n", hr);
    ok(i == 0 && found == TRUE, "IVectorView_HSTRING_IndexOf returned size %d, found %d\n", size, found);

    WindowsDeleteString(tmp_str);

    hr = WindowsCreateString(L"deadbeef", 8, &tmp_str);
    ok(hr == S_OK, "WindowsCreateString failed, hr %#lx\n", hr);

    i = 0xdeadbeef;
    found = TRUE;
    hr = IVectorView_HSTRING_IndexOf(languages, tmp_str, &i, &found);
    ok(hr == S_OK, "IVectorView_HSTRING_IndexOf failed, hr %#lx\n", hr);
    ok(i == 0 && found == FALSE, "IVectorView_HSTRING_IndexOf returned size %d, found %d\n", size, found);

    WindowsDeleteString(tmp_str);

    tmp_str = (HSTRING)0xdeadbeef;
    hr = IVectorView_HSTRING_GetAt(languages, size, &tmp_str);
    ok(hr == E_BOUNDS, "IVectorView_HSTRING_GetAt failed, hr %#lx\n", hr);
    ok(tmp_str == NULL, "IVectorView_HSTRING_GetAt returned %p\n", tmp_str);

    tmp_str = (HSTRING)0xdeadbeef;
    hr = IVectorView_HSTRING_GetMany(languages, size, 1, &tmp_str, &i);
    ok(hr == S_OK, "IVectorView_HSTRING_GetAt failed, hr %#lx\n", hr);
    ok(i == 0 && tmp_str == NULL, "IVectorView_HSTRING_GetMany returned count %u, str %p\n", i, tmp_str);

    hr = IVectorView_HSTRING_GetMany(languages, 0, 1, &tmp_str, &i);
    ok(hr == S_OK, "IVectorView_HSTRING_GetAt failed, hr %#lx\n", hr);
    ok(i == 1, "IVectorView_HSTRING_GetMany returned count %u, expected 1\n", i);

    buf = WindowsGetStringRawBuffer(tmp_str, &len);
    ok(buf != NULL && len > 0, "WindowsGetStringRawBuffer returned buf %p, len %u\n", buf, len);

    ok(wcslen(locale) == len && !memcmp(buf, locale, len),
       "IGlobalizationPreferencesStatics_get_Languages 0 returned len %u, str %s, expected %s\n",
       len, wine_dbgstr_w(buf), wine_dbgstr_w(locale));

    WindowsDeleteString(tmp_str);

    IVectorView_HSTRING_Release(languages);


    hr = IGlobalizationPreferencesStatics_get_Calendars(preferences_statics, &calendars);
    ok(hr == S_OK, "IGlobalizationPreferencesStatics_get_Calendars failed, hr %#lx\n", hr);

    size = 0xdeadbeef;
    hr = IVectorView_HSTRING_get_Size(calendars, &size);
    ok(hr == S_OK, "IVectorView_HSTRING_get_Size failed, hr %#lx\n", hr);
    ok(size != 0 && size != 0xdeadbeef, "IVectorView_HSTRING_get_Size returned %u\n", size);

    IVectorView_HSTRING_Release(calendars);


    hr = IGlobalizationPreferencesStatics_get_Clocks(preferences_statics, &clocks);
    ok(hr == S_OK, "IGlobalizationPreferencesStatics_get_Clocks failed, hr %#lx\n", hr);

    size = 0xdeadbeef;
    hr = IVectorView_HSTRING_get_Size(clocks, &size);
    ok(hr == S_OK, "IVectorView_HSTRING_get_Size failed, hr %#lx\n", hr);
    ok(size != 0 && size != 0xdeadbeef, "IVectorView_HSTRING_get_Size returned %u\n", size);

    IVectorView_HSTRING_Release(clocks);


    hr = IGlobalizationPreferencesStatics_get_Currencies(preferences_statics, &currencies);
    ok(hr == S_OK, "IGlobalizationPreferencesStatics_get_Currencies failed, hr %#lx\n", hr);

    size = 0xdeadbeef;
    hr = IVectorView_HSTRING_get_Size(currencies, &size);
    ok(hr == S_OK, "IVectorView_HSTRING_get_Size failed, hr %#lx\n", hr);
    ok(size != 0 && size != 0xdeadbeef, "IVectorView_HSTRING_get_Size returned %u\n", size);

    IVectorView_HSTRING_Release(currencies);

    /* WeekStartsOn must match (LOCALE_IFIRSTDAYOFWEEK + 1) % 7 */
    {
        enum DayOfWeek dow = 99;
        DWORD win32_first = 6;
        hr = IGlobalizationPreferencesStatics_get_WeekStartsOn(preferences_statics, NULL);
        ok(hr == E_INVALIDARG, "get_WeekStartsOn(NULL) got %#lx\n", hr);
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
                        (WCHAR *)&win32_first, sizeof(win32_first) / sizeof(WCHAR));
        hr = IGlobalizationPreferencesStatics_get_WeekStartsOn(preferences_statics, &dow);
        ok(hr == S_OK, "get_WeekStartsOn got %#lx\n", hr);
        ok(dow == (enum DayOfWeek)((win32_first + 1) % 7),
           "WeekStartsOn %u != expected %lu\n", dow, (win32_first + 1) % 7);
    }


    IGlobalizationPreferencesStatics_Release(preferences_statics);

    IAgileObject_Release(agile_object);
    IInspectable_Release(inspectable);
    IActivationFactory_Release(factory);

    WindowsDeleteString(str);
}

static void test_Language(void)
{
    static const WCHAR *class_name = L"Windows.Globalization.Language";
    static const struct
    {
        const WCHAR *tag;
        enum LanguageLayoutDirection direction;
    }
    lang_layout_direction_tests[] =
    {
        {L"en-US", LanguageLayoutDirection_Ltr},
        {L"ar-SA", LanguageLayoutDirection_Rtl},
    };
    IAgileObject *agile_object, *tmp_agile_object;
    IInspectable *inspectable, *tmp_inspectable;
    enum LanguageLayoutDirection direction;
    WCHAR buffer[LOCALE_NAME_MAX_LENGTH];
    ILanguageFactory *language_factory;
    IActivationFactory *factory;
    ILanguage2 *language2;
    ILanguage *language;
    HSTRING tag, str;
    const WCHAR *buf;
    unsigned int i;
    HRESULT hr;

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "Unexpected hr %#lx.\n", hr);
    WindowsDeleteString(str);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w(class_name));
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &IID_IInspectable, (void **)&inspectable);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IAgileObject, (void **)&agile_object);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_ILanguageFactory, (void **)&language_factory);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    hr = ILanguageFactory_QueryInterface(language_factory, &IID_IInspectable, (void **)&tmp_inspectable);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    ok(tmp_inspectable == inspectable, "Unexpected interface pointer %p, expected %p.\n", tmp_inspectable, inspectable);
    IInspectable_Release(tmp_inspectable);

    hr = ILanguageFactory_QueryInterface(language_factory, &IID_IAgileObject, (void **)&tmp_agile_object);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    ok(tmp_agile_object == agile_object, "Unexpected interface pointer %p, expected %p.\n", tmp_agile_object, agile_object);
    IAgileObject_Release(tmp_agile_object);

    /* Invalid language tag */
    hr = WindowsCreateString(L"test-tag", 8, &str);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    hr = ILanguageFactory_CreateLanguage(language_factory, str, &language);
    ok(hr == E_INVALIDARG, "Unexpected hr %#lx.\n", hr);
    if (SUCCEEDED(hr))
        ILanguage_Release(language);
    WindowsDeleteString(str);

    hr = WindowsCreateString(L"en-us", 5, &str);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    hr = ILanguageFactory_CreateLanguage(language_factory, str, &language);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    WindowsDeleteString(str);

    hr = ILanguage_get_LanguageTag(language, &tag);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    buf = WindowsGetStringRawBuffer(tag, NULL);
    ok(!wcscmp(buf, L"en-US"), "Unexpected tag %s.\n", debugstr_w(buf));
    GetLocaleInfoEx(L"en-us", LOCALE_SNAME, buffer, ARRAY_SIZE(buffer));
    ok(!wcscmp(buf, buffer), "Unexpected tag %s, locale name %s.\n", debugstr_w(buf), debugstr_w(buffer));

    WindowsDeleteString(tag);

    ILanguage_Release(language);

    /* ILanguage2 */
    for (i = 0; i < ARRAY_SIZE(lang_layout_direction_tests); i++)
    {
        winetest_push_context("%s", wine_dbgstr_w(lang_layout_direction_tests[i].tag));

        hr = WindowsCreateString(lang_layout_direction_tests[i].tag, wcslen(lang_layout_direction_tests[i].tag), &str);
        ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
        hr = ILanguageFactory_CreateLanguage(language_factory, str, &language);
        ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
        WindowsDeleteString(str);

        hr = ILanguage_QueryInterface(language, &IID_ILanguage2, (void **)&language2);
        ok(hr == S_OK || broken(hr == E_NOINTERFACE) /* <= Windows 10 1507 */, "Unexpected hr %#lx.\n", hr);
        if (FAILED(hr))
        {
            ILanguage_Release(language);
            winetest_pop_context();
            break;
        }

        hr = ILanguage2_get_LayoutDirection(language2, &direction);
        ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
        ok(direction == lang_layout_direction_tests[i].direction, "Expected direction %d, got %d.\n",
           lang_layout_direction_tests[i].direction, direction);

        ILanguage2_Release(language2);
        ILanguage_Release(language);
        winetest_pop_context();
    }

    /* Extended Language tests: ILanguageStatics, ILanguage, ILanguage3, ILanguageExtensionSubtags */
    {
        ILanguageStatics *lang_statics = NULL;
        ILanguageStatics2 *lang_statics2 = NULL;
        ILanguage3 *lang3 = NULL;
        ILanguageExtensionSubtags *lang_ext = NULL;
        IVectorView_HSTRING *subtags = NULL;
        BOOLEAN wf = FALSE;
        UINT32 count = 0;

        hr = IActivationFactory_QueryInterface(factory, &IID_ILanguageStatics, (void **)&lang_statics);
        ok(hr == S_OK, "QI ILanguageStatics hr %#lx\n", hr);

        hr = WindowsCreateString(L"en-US", 5, &str);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = ILanguageStatics_IsWellFormed(lang_statics, str, &wf);
        ok(hr == S_OK && wf == TRUE, "IsWellFormed(en-US) hr %#lx wf %u\n", hr, wf);
        WindowsDeleteString(str);

        hr = WindowsCreateString(L"invalid--tag", 12, &str);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = ILanguageStatics_IsWellFormed(lang_statics, str, &wf);
        ok(hr == S_OK && wf == FALSE, "IsWellFormed(invalid--tag) hr %#lx wf %u\n", hr, wf);
        WindowsDeleteString(str);

        hr = ILanguageStatics_get_CurrentInputMethodLanguageTag(lang_statics, &str);
        ok(hr == S_OK && WindowsGetStringLen(str) > 0, "CurrentInputMethodLanguageTag hr %#lx\n", hr);
        WindowsDeleteString(str);
        ILanguageStatics_Release(lang_statics);

        hr = IActivationFactory_QueryInterface(factory, &IID_ILanguageStatics2, (void **)&lang_statics2);
        ok(hr == S_OK, "QI ILanguageStatics2 hr %#lx\n", hr);
        hr = WindowsCreateString(L"en-US", 5, &str);
        hr = ILanguageStatics2_TrySetInputMethodLanguageTag(lang_statics2, str, &wf);
        ok(hr == S_OK && wf == FALSE, "TrySetInputMethodLanguageTag hr %#lx wf %u\n", hr, wf);
        WindowsDeleteString(str);
        ILanguageStatics2_Release(lang_statics2);

        /* Empty tag rejected */
        hr = WindowsCreateString(L"", 0, &str);
        hr = ILanguageFactory_CreateLanguage(language_factory, str, &language);
        ok(hr == E_INVALIDARG, "CreateLanguage(\"\") got %#lx\n", hr);
        WindowsDeleteString(str);

        /* en-US Script/DisplayName/NativeName/AbbreviatedName */
        hr = WindowsCreateString(L"en-US", 5, &str);
        hr = ILanguageFactory_CreateLanguage(language_factory, str, &language);
        WindowsDeleteString(str);
        ok(hr == S_OK, "CreateLanguage(en-US) hr %#lx\n", hr);
        hr = ILanguage_get_Script(language, &str);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(str, NULL), L"Latn"),
           "en-US Script got %s\n", debugstr_hstring(str));
        WindowsDeleteString(str);
        hr = ILanguage_get_DisplayName(language, &str);
        ok(hr == S_OK && WindowsGetStringLen(str) > 0, "DisplayName hr %#lx\n", hr);
        WindowsDeleteString(str);
        hr = ILanguage_get_NativeName(language, &str);
        ok(hr == S_OK && WindowsGetStringLen(str) > 0, "NativeName hr %#lx\n", hr);
        WindowsDeleteString(str);
        hr = ILanguage_QueryInterface(language, &IID_ILanguage3, (void **)&lang3);
        ok(hr == S_OK, "QI ILanguage3 hr %#lx\n", hr);
        hr = ILanguage3_get_AbbreviatedName(lang3, &str);
        ok(hr == S_OK && WindowsGetStringLen(str) > 0, "AbbreviatedName hr %#lx\n", hr);
        WindowsDeleteString(str);
        ILanguage3_Release(lang3);
        check_interface(language, &IID_IMarshal);
        ILanguage_Release(language);

        /* "qaa" -> Script MUST fall back to "Zyyy" */
        hr = WindowsCreateString(L"qaa", 3, &str);
        hr = ILanguageFactory_CreateLanguage(language_factory, str, &language);
        WindowsDeleteString(str);
        ok(hr == S_OK, "CreateLanguage(qaa) hr %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = ILanguage_get_Script(language, &str);
            ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(str, NULL), L"Zyyy"),
               "qaa Script got %s, expected Zyyy\n", debugstr_hstring(str));
            WindowsDeleteString(str);
            ILanguage_Release(language);
        }

        /* Extension subtags on "en-US-u-ca-gregory" */
        hr = WindowsCreateString(L"en-US-u-ca-gregory", 18, &str);
        hr = ILanguageFactory_CreateLanguage(language_factory, str, &language);
        WindowsDeleteString(str);
        ok(hr == S_OK, "CreateLanguage(en-US-u-ca-gregory) hr %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            HSTRING s_u, s_bad, elem;
            hr = ILanguage_QueryInterface(language, &IID_ILanguageExtensionSubtags, (void **)&lang_ext);
            ok(hr == S_OK, "QI ILanguageExtensionSubtags hr %#lx\n", hr);

            WindowsCreateString(L"uu", 2, &s_bad);
            hr = ILanguageExtensionSubtags_GetExtensionSubtags(lang_ext, s_bad, &subtags);
            ok(hr == E_INVALIDARG, "bad singleton hr %#lx\n", hr);
            WindowsDeleteString(s_bad);

            WindowsCreateString(L"u", 1, &s_u);
            hr = ILanguageExtensionSubtags_GetExtensionSubtags(lang_ext, s_u, &subtags);
            WindowsDeleteString(s_u);
            ok(hr == S_OK && subtags != NULL, "GetExtensionSubtags(u) hr %#lx\n", hr);
            hr = IVectorView_HSTRING_get_Size(subtags, &count);
            ok(hr == S_OK && count == 2, "subtags count hr %#lx count %u\n", hr, count);
            if (count == 2)
            {
                IVectorView_HSTRING_GetAt(subtags, 0, &elem);
                ok(!wcscmp(WindowsGetStringRawBuffer(elem, NULL), L"ca"), "subtag[0]=%s\n", debugstr_hstring(elem));
                WindowsDeleteString(elem);
                IVectorView_HSTRING_GetAt(subtags, 1, &elem);
                ok(!wcscmp(WindowsGetStringRawBuffer(elem, NULL), L"gregory"), "subtag[1]=%s\n", debugstr_hstring(elem));
                WindowsDeleteString(elem);
            }
            IVectorView_HSTRING_Release(subtags);
            ILanguageExtensionSubtags_Release(lang_ext);
            ILanguage_Release(language);
        }
    }

    ILanguageFactory_Release(language_factory);

    IAgileObject_Release(agile_object);
    IInspectable_Release(inspectable);
    IActivationFactory_Release(factory);
}

static void test_GeographicRegion(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_Globalization_GeographicRegion;
    IGeographicRegionFactory *geographic_region_factory;
    IGeographicRegion *geographic_region;
    IActivationFactory *factory;
    HSTRING str, expect_str;
    HRESULT hr;
    INT32 res;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );

    hr = IActivationFactory_ActivateInstance( factory, (IInspectable **)&geographic_region );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( geographic_region, &IID_IUnknown );
    check_interface( geographic_region, &IID_IInspectable );
    check_interface( geographic_region, &IID_IAgileObject );

    hr = IGeographicRegion_get_CodeTwoLetter( geographic_region, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    WindowsDeleteString( str );

    ref = IGeographicRegion_Release( geographic_region );
    ok( ref == 0, "got ref %ld.\n", ref );

    hr = IActivationFactory_QueryInterface( factory, &IID_IGeographicRegionFactory, (void **)&geographic_region_factory );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = WindowsCreateString( L"US", wcslen( L"US" ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IGeographicRegionFactory_CreateGeographicRegion( geographic_region_factory, str, &geographic_region );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    WindowsDeleteString( str );

    if (hr == S_OK)
    {
        IVectorView_HSTRING *currs = NULL;
        UINT32 csize = 0;

        hr = WindowsCreateString( L"US", wcslen( L"US" ), &expect_str );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        hr = IGeographicRegion_get_CodeTwoLetter( geographic_region, &str );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        hr = WindowsCompareStringOrdinal( str, expect_str, &res );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        ok( !res, "got unexpected string %s.\n", debugstr_hstring(str) );
        WindowsDeleteString( str );
        WindowsDeleteString( expect_str );

        hr = IGeographicRegion_get_Code( geographic_region, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"US" ), "Code=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );

        hr = IGeographicRegion_get_CodeThreeLetter( geographic_region, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"USA" ), "CodeThreeLetter=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );

        hr = IGeographicRegion_get_CodeThreeDigit( geographic_region, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"840" ), "CodeThreeDigit=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );

        hr = IGeographicRegion_get_DisplayName( geographic_region, &str );
        ok( hr == S_OK && WindowsGetStringLen( str ) > 0, "DisplayName hr %#lx\n", hr );
        WindowsDeleteString( str );

        hr = IGeographicRegion_get_NativeName( geographic_region, &str );
        ok( hr == S_OK && WindowsGetStringLen( str ) > 0, "NativeName hr %#lx\n", hr );
        WindowsDeleteString( str );

        hr = IGeographicRegion_get_CurrenciesInUse( geographic_region, &currs );
        ok( hr == S_OK && currs != NULL, "CurrenciesInUse hr %#lx\n", hr );
        hr = IVectorView_HSTRING_get_Size( currs, &csize );
        ok( hr == S_OK && csize >= 1, "CurrenciesInUse size %u\n", csize );
        if (csize >= 1)
        {
            IVectorView_HSTRING_GetAt( currs, 0, &str );
            ok( !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"USD" ), "US currency=%s\n", debugstr_hstring( str ) );
            WindowsDeleteString( str );
        }
        IVectorView_HSTRING_Release( currs );

        ref = IGeographicRegion_Release( geographic_region );
        ok( ref == 0, "got ref %ld.\n", ref );
    }

    /* IGeographicRegionStatics::IsSupported + UN M.49 macro-region "001" + invalid "ZZ99" */
    {
        IGeographicRegionStatics *geo_statics = NULL;
        boolean sup = FALSE;

        hr = IActivationFactory_QueryInterface( factory, &IID_IGeographicRegionStatics, (void **)&geo_statics );
        ok( hr == S_OK, "QI IGeographicRegionStatics hr %#lx\n", hr );

        WindowsCreateString( L"US", 2, &str );
        hr = IGeographicRegionStatics_IsSupported( geo_statics, str, &sup );
        ok( hr == S_OK && sup == TRUE, "IsSupported(US) hr %#lx sup %u\n", hr, sup );
        WindowsDeleteString( str );

        WindowsCreateString( L"001", 3, &str );
        hr = IGeographicRegionStatics_IsSupported( geo_statics, str, &sup );
        ok( hr == S_OK && sup == TRUE, "IsSupported(001) hr %#lx sup %u\n", hr, sup );
        WindowsDeleteString( str );

        WindowsCreateString( L"XX99", 4, &str );
        hr = IGeographicRegionStatics_IsSupported( geo_statics, str, &sup );
        ok( hr == S_OK && sup == FALSE, "IsSupported(XX99) hr %#lx sup %u\n", hr, sup );
        WindowsDeleteString( str );

        IGeographicRegionStatics_Release( geo_statics );

        WindowsCreateString( L"ZZ99", 4, &str );
        hr = IGeographicRegionFactory_CreateGeographicRegion( geographic_region_factory, str, &geographic_region );
        ok( hr == E_INVALIDARG, "CreateGeographicRegion(ZZ99) hr %#lx\n", hr );
        WindowsDeleteString( str );

        WindowsCreateString( L"001", 3, &str );
        hr = IGeographicRegionFactory_CreateGeographicRegion( geographic_region_factory, str, &geographic_region );
        WindowsDeleteString( str );
        ok( hr == S_OK && geographic_region != NULL, "CreateGeographicRegion(001) hr %#lx\n", hr );
        if (SUCCEEDED( hr ))
        {
            IGeographicRegion_get_Code( geographic_region, &str );
            ok( !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"001" ), "001 Code=%s\n", debugstr_hstring( str ) );
            WindowsDeleteString( str );
            IGeographicRegion_get_CodeTwoLetter( geographic_region, &str );
            ok( !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"ZZ" ), "001 CodeTwoLetter=%s\n", debugstr_hstring( str ) );
            WindowsDeleteString( str );
            IGeographicRegion_get_CodeThreeLetter( geographic_region, &str );
            ok( !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"ZZZ" ), "001 CodeThreeLetter=%s\n", debugstr_hstring( str ) );
            WindowsDeleteString( str );
            IGeographicRegion_get_CodeThreeDigit( geographic_region, &str );
            ok( !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"001" ), "001 CodeThreeDigit=%s\n", debugstr_hstring( str ) );
            WindowsDeleteString( str );
            check_interface( geographic_region, &IID_IMarshal );
            IGeographicRegion_Release( geographic_region );
        }
    }

    ref = IGeographicRegionFactory_Release( geographic_region_factory );
    ok( ref == 2, "got ref %ld.\n", ref );

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_ApplicationLanguages(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_Globalization_ApplicationLanguages;
    IApplicationLanguagesStatics *application_languages_statics;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    IVectorView_HSTRING *languages;
    IActivationFactory *factory;
    BOOL found = FALSE;
    const WCHAR *ptr;
    UINT32 size, i;
    HSTRING str;
    HRESULT hr;
    LONG ref;
    int ret;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not found, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );
    check_interface( factory, &IID_IActivationFactory );
    check_interface( factory, &IID_IApplicationLanguagesStatics );

    hr = IActivationFactory_QueryInterface( factory, &IID_IApplicationLanguagesStatics, (void **)&application_languages_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IApplicationLanguagesStatics_get_Languages( application_languages_statics, &languages );
    ok( hr == S_OK || broken( hr == 0x80073d54 ) /* Win8 */, "got hr %#lx.\n", hr );
    if (FAILED( hr ))
        goto done;

    hr = IVectorView_HSTRING_get_Size( languages, &size );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( size > 0, "Got unexpected %u.\n", size );

    ret = GetUserDefaultLocaleName( locale, LOCALE_NAME_MAX_LENGTH );
    ok( ret > 0, "GetUserDefaultLocaleName failed, error %lu.\n", GetLastError() );

    for (i = 0; i < size; i++)
    {
        hr = IVectorView_HSTRING_GetAt( languages, i, &str );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        ptr = WindowsGetStringRawBuffer( str, NULL );
        found = !wcscmp( ptr, locale );
        WindowsDeleteString( str );
        if (found)
            break;
    }
    ok( found, "Language not found.\n" );
    IVectorView_HSTRING_Release( languages );

    /* PrimaryLanguageOverride get/put/clear/invalid & unpackaged ManifestLanguages == 0 */
    {
        HSTRING ov = NULL;
        IVectorView_HSTRING *mlangs = NULL, *langs2 = NULL;
        UINT32 msize = 99;

        hr = IApplicationLanguagesStatics_get_ManifestLanguages( application_languages_statics, &mlangs );
        ok( hr == S_OK && mlangs != NULL, "ManifestLanguages hr %#lx\n", hr );
        hr = IVectorView_HSTRING_get_Size( mlangs, &msize );
        ok( hr == S_OK && msize == 0, "unpackaged ManifestLanguages size %u\n", msize );
        IVectorView_HSTRING_Release( mlangs );

        hr = IApplicationLanguagesStatics_get_PrimaryLanguageOverride( application_languages_statics, &ov );
        ok( hr == S_OK && WindowsIsStringEmpty( ov ), "initial override %s\n", debugstr_hstring( ov ) );
        WindowsDeleteString( ov );

        WindowsCreateString( L"invalid--tag", 12, &str );
        hr = IApplicationLanguagesStatics_put_PrimaryLanguageOverride( application_languages_statics, str );
        ok( hr == E_INVALIDARG, "invalid override hr %#lx\n", hr );
        WindowsDeleteString( str );

        WindowsCreateString( L"fr-FR", 5, &str );
        hr = IApplicationLanguagesStatics_put_PrimaryLanguageOverride( application_languages_statics, str );
        ok( hr == S_OK, "put override fr-FR hr %#lx\n", hr );
        WindowsDeleteString( str );

        hr = IApplicationLanguagesStatics_get_PrimaryLanguageOverride( application_languages_statics, &ov );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( ov, NULL ), L"fr-FR" ), "override=%s\n", debugstr_hstring( ov ) );
        WindowsDeleteString( ov );

        hr = IApplicationLanguagesStatics_get_Languages( application_languages_statics, &langs2 );
        ok( hr == S_OK && langs2 != NULL, "get_Languages with override hr %#lx\n", hr );
        hr = IVectorView_HSTRING_GetAt( langs2, 0, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"fr-FR" ), "Languages[0]=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        IVectorView_HSTRING_Release( langs2 );

        /* Clear override */
        hr = IApplicationLanguagesStatics_put_PrimaryLanguageOverride( application_languages_statics, NULL );
        ok( hr == S_OK, "clear override hr %#lx\n", hr );
        hr = IApplicationLanguagesStatics_get_PrimaryLanguageOverride( application_languages_statics, &ov );
        ok( hr == S_OK && WindowsIsStringEmpty( ov ), "cleared override=%s\n", debugstr_hstring( ov ) );
        WindowsDeleteString( ov );
    }

done:
    ref = IApplicationLanguagesStatics_Release( application_languages_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

/* Minimal INumberRounder to test INumberRounderOption::put_NumberRounder self-assignment */
struct test_rounder
{
    INumberRounder INumberRounder_iface;
    LONG ref;
};

static HRESULT WINAPI trnd_QI( INumberRounder *i, REFIID iid, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || IsEqualGUID( iid, &IID_INumberRounder ))
    { *o = i; INumberRounder_AddRef( i ); return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI trnd_AddRef( INumberRounder *i ) { return InterlockedIncrement( &CONTAINING_RECORD( i, struct test_rounder, INumberRounder_iface )->ref ); }
static ULONG WINAPI trnd_Release( INumberRounder *i ) { return InterlockedDecrement( &CONTAINING_RECORD( i, struct test_rounder, INumberRounder_iface )->ref ); }
static HRESULT WINAPI trnd_GetIids( INumberRounder *i, ULONG *c, IID **id ) { return E_NOTIMPL; }
static HRESULT WINAPI trnd_GetRCN( INumberRounder *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI trnd_GetTL( INumberRounder *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI trnd_RoundInt32( INumberRounder *i, INT32 v, INT32 *r ) { *r = v; return S_OK; }
static HRESULT WINAPI trnd_RoundUInt32( INumberRounder *i, UINT32 v, UINT32 *r ) { *r = v; return S_OK; }
static HRESULT WINAPI trnd_RoundInt64( INumberRounder *i, INT64 v, INT64 *r ) { *r = v; return S_OK; }
static HRESULT WINAPI trnd_RoundUInt64( INumberRounder *i, UINT64 v, UINT64 *r ) { *r = v; return S_OK; }
static HRESULT WINAPI trnd_RoundSingle( INumberRounder *i, FLOAT v, FLOAT *r ) { *r = v; return S_OK; }
static HRESULT WINAPI trnd_RoundDouble( INumberRounder *i, DOUBLE v, DOUBLE *r ) { *r = v; return S_OK; }

static const INumberRounderVtbl trnd_vtbl =
{
    trnd_QI, trnd_AddRef, trnd_Release, trnd_GetIids, trnd_GetRCN, trnd_GetTL,
    trnd_RoundInt32, trnd_RoundUInt32, trnd_RoundInt64, trnd_RoundUInt64, trnd_RoundSingle, trnd_RoundDouble,
};

static void test_Identifiers_Calendar_Formatters(void)
{
    IActivationFactory *factory = NULL;
    ICalendarIdentifiersStatics *cal_ids = NULL;
    IClockIdentifiersStatics *clk_ids = NULL;
    ICurrencyIdentifiersStatics *curr_ids = NULL;
    INumeralSystemIdentifiersStatics *num_ids = NULL;
    ICalendar *cal = NULL, *cal_clone = NULL;
    ITimeZoneOnCalendar *tz_cal = NULL;
    IDateTimeFormatterStatics *dt_statics = NULL;
    IDateTimeFormatter *dt_fmt = NULL;
    INumberFormatter *dec_fmt = NULL;
    INumberParser *dec_parser = NULL;
    ICurrencyFormatterFactory *cf_factory = NULL;
    ICurrencyFormatter *curr_fmt = NULL;
    INumberFormatter *curr_nf = NULL;
    IReference_INT64 *ref_i64 = NULL;
    IReference_DOUBLE *ref_dbl = NULL;
    DateTime dt;
    INT32 year = 0, month = 0, day = 0, cmp = 0;
    INT64 parsed_i64 = 0;
    DOUBLE parsed_dbl = 0.0;
    HSTRING cls, str;
    HRESULT hr;

    /* CalendarIdentifiers */
    WindowsCreateString( RuntimeClass_Windows_Globalization_CalendarIdentifiers,
                         wcslen( RuntimeClass_Windows_Globalization_CalendarIdentifiers ), &cls );
    hr = RoGetActivationFactory( cls, &IID_ICalendarIdentifiersStatics, (void **)&cal_ids );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "CalendarIdentifiers hr %#lx\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = ICalendarIdentifiersStatics_get_Gregorian( cal_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"GregorianCalendar" ),
            "Gregorian=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        hr = ICalendarIdentifiersStatics_get_UmAlQura( cal_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"UmAlQuraCalendar" ),
            "UmAlQura=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        ICalendarIdentifiersStatics_Release( cal_ids );
    }

    /* ClockIdentifiers */
    WindowsCreateString( RuntimeClass_Windows_Globalization_ClockIdentifiers,
                         wcslen( RuntimeClass_Windows_Globalization_ClockIdentifiers ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IClockIdentifiersStatics, (void **)&clk_ids );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "ClockIdentifiers hr %#lx\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = IClockIdentifiersStatics_get_TwelveHour( clk_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"12HourClock" ), "12h=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        hr = IClockIdentifiersStatics_get_TwentyFourHour( clk_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"24HourClock" ), "24h=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        IClockIdentifiersStatics_Release( clk_ids );
    }

    /* CurrencyIdentifiers */
    WindowsCreateString( RuntimeClass_Windows_Globalization_CurrencyIdentifiers,
                         wcslen( RuntimeClass_Windows_Globalization_CurrencyIdentifiers ), &cls );
    hr = RoGetActivationFactory( cls, &IID_ICurrencyIdentifiersStatics, (void **)&curr_ids );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "CurrencyIdentifiers hr %#lx\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = ICurrencyIdentifiersStatics_get_USD( curr_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"USD" ), "USD=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        hr = ICurrencyIdentifiersStatics_get_EUR( curr_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"EUR" ), "EUR=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        hr = ICurrencyIdentifiersStatics_get_JPY( curr_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"JPY" ), "JPY=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        ICurrencyIdentifiersStatics_Release( curr_ids );
    }

    /* NumeralSystemIdentifiers */
    WindowsCreateString( RuntimeClass_Windows_Globalization_NumeralSystemIdentifiers,
                         wcslen( RuntimeClass_Windows_Globalization_NumeralSystemIdentifiers ), &cls );
    hr = RoGetActivationFactory( cls, &IID_INumeralSystemIdentifiersStatics, (void **)&num_ids );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "NumeralSystemIdentifiers hr %#lx\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = INumeralSystemIdentifiersStatics_get_Latn( num_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"Latn" ), "Latn=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        hr = INumeralSystemIdentifiersStatics_get_Arab( num_ids, &str );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( str, NULL ), L"Arab" ), "Arab=%s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );
        INumeralSystemIdentifiersStatics_Release( num_ids );
    }

    /* Calendar round-trip */
    WindowsCreateString( RuntimeClass_Windows_Globalization_Calendar,
                         wcslen( RuntimeClass_Windows_Globalization_Calendar ), &cls );
    hr = RoActivateInstance( cls, (IInspectable **)&cal );
    WindowsDeleteString( cls );
    ok( hr == S_OK && cal != NULL, "Calendar activate hr %#lx\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = ICalendar_QueryInterface( cal, &IID_ITimeZoneOnCalendar, (void **)&tz_cal );
        ok( hr == S_OK, "QI ITimeZoneOnCalendar hr %#lx\n", hr );
        WindowsCreateString( L"UTC", 3, &str );
        hr = ITimeZoneOnCalendar_ChangeTimeZone( tz_cal, str );
        WindowsDeleteString( str );
        ok( hr == S_OK, "ChangeTimeZone hr %#lx\n", hr );
        ITimeZoneOnCalendar_Release( tz_cal );

        hr = ICalendar_put_Year( cal, 2024 ); ok( hr == S_OK, "put_Year %#lx\n", hr );
        hr = ICalendar_put_Month( cal, 2 ); ok( hr == S_OK, "put_Month %#lx\n", hr );
        hr = ICalendar_put_Day( cal, 29 ); ok( hr == S_OK, "put_Day leap %#lx\n", hr );
        hr = ICalendar_AddDays( cal, 1 ); ok( hr == S_OK, "AddDays %#lx\n", hr );
        ICalendar_get_Year( cal, &year );
        ICalendar_get_Month( cal, &month );
        ICalendar_get_Day( cal, &day );
        ok( year == 2024 && month == 3 && day == 1, "got %d-%02d-%02d, expected 2024-03-01\n", year, month, day );

        hr = ICalendar_Clone( cal, &cal_clone );
        ok( hr == S_OK && cal_clone != NULL, "Clone hr %#lx\n", hr );
        hr = ICalendar_Compare( cal, cal_clone, &cmp );
        ok( hr == S_OK && cmp == 0, "Compare hr %#lx cmp %d\n", hr, cmp );
        check_interface( cal, &IID_IMarshal );
        check_interface( cal_clone, &IID_IMarshal );

        /* Signed overflow / bounds checks */
        hr = ICalendar_AddDays( cal, INT_MAX );
        ok( hr == E_INVALIDARG, "AddDays(INT_MAX) hr %#lx\n", hr );
        hr = ICalendar_AddDays( cal, INT_MIN );
        ok( hr == E_INVALIDARG, "AddDays(INT_MIN) hr %#lx\n", hr );
        hr = ICalendar_AddWeeks( cal, INT_MAX );
        ok( hr == E_INVALIDARG, "AddWeeks(INT_MAX) hr %#lx\n", hr );
        hr = ICalendar_AddYears( cal, INT_MAX );
        ok( hr == E_INVALIDARG, "AddYears(INT_MAX) hr %#lx\n", hr );
        hr = ICalendar_AddYears( cal, INT_MIN );
        ok( hr == E_INVALIDARG, "AddYears(INT_MIN) hr %#lx\n", hr );
        hr = ICalendar_AddMonths( cal, INT_MAX );
        ok( hr == E_INVALIDARG, "AddMonths(INT_MAX) hr %#lx\n", hr );

        ICalendar_GetDateTime( cal, &dt );
        ICalendar_Release( cal_clone );
        ICalendar_Release( cal );

        /* DateTimeFormatter::ShortDate */
        WindowsCreateString( RuntimeClass_Windows_Globalization_DateTimeFormatting_DateTimeFormatter,
                             wcslen( RuntimeClass_Windows_Globalization_DateTimeFormatting_DateTimeFormatter ), &cls );
        hr = RoGetActivationFactory( cls, &IID_IDateTimeFormatterStatics, (void **)&dt_statics );
        WindowsDeleteString( cls );
        ok( hr == S_OK, "DateTimeFormatter statics hr %#lx\n", hr );
        if (SUCCEEDED( hr ))
        {
            hr = IDateTimeFormatterStatics_get_ShortDate( dt_statics, &dt_fmt );
            ok( hr == S_OK && dt_fmt != NULL, "get_ShortDate hr %#lx\n", hr );
            hr = IDateTimeFormatter_Format( dt_fmt, dt, &str );
            ok( hr == S_OK && WindowsGetStringLen( str ) > 0, "DateTimeFormatter::Format hr %#lx s=%s\n", hr, debugstr_hstring( str ) );
            WindowsDeleteString( str );
            check_interface( dt_fmt, &IID_IMarshal );
            IDateTimeFormatter_Release( dt_fmt );
            IDateTimeFormatterStatics_Release( dt_statics );
        }
    }

    /* DecimalFormatter + INumberParser round-trip */
    WindowsCreateString( RuntimeClass_Windows_Globalization_NumberFormatting_DecimalFormatter,
                         wcslen( RuntimeClass_Windows_Globalization_NumberFormatting_DecimalFormatter ), &cls );
    hr = RoActivateInstance( cls, (IInspectable **)&dec_fmt );
    WindowsDeleteString( cls );
    ok( hr == S_OK && dec_fmt != NULL, "DecimalFormatter activate hr %#lx\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = INumberFormatter_FormatInt( dec_fmt, 12345, &str );
        ok( hr == S_OK && WindowsGetStringLen( str ) > 0, "FormatInt hr %#lx s=%s\n", hr, debugstr_hstring( str ) );
        hr = INumberFormatter_QueryInterface( dec_fmt, &IID_INumberParser, (void **)&dec_parser );
        ok( hr == S_OK, "QI INumberParser hr %#lx\n", hr );
        hr = INumberParser_ParseInt( dec_parser, str, &ref_i64 );
        WindowsDeleteString( str );
        ok( hr == S_OK && ref_i64 != NULL, "ParseInt hr %#lx\n", hr );
        if (ref_i64)
        {
            IReference_INT64_get_Value( ref_i64, &parsed_i64 );
            ok( parsed_i64 == 12345, "parsed %I64d != 12345\n", parsed_i64 );
            IReference_INT64_Release( ref_i64 );
        }

        WindowsCreateString( L"42.5", 4, &str );
        hr = INumberParser_ParseDouble( dec_parser, str, &ref_dbl );
        WindowsDeleteString( str );
        ok( hr == S_OK && ref_dbl != NULL, "ParseDouble hr %#lx\n", hr );
        if (ref_dbl)
        {
            IReference_DOUBLE_get_Value( ref_dbl, &parsed_dbl );
            ok( parsed_dbl > 42.49 && parsed_dbl < 42.51, "parsed %f != 42.5\n", parsed_dbl );
            IReference_DOUBLE_Release( ref_dbl );
        }

        /* Large double formatting (no stack overflow / uninit memory) */
        hr = INumberFormatter_FormatDouble( dec_fmt, 1e200, &str );
        ok( hr == S_OK && str != NULL && WindowsGetStringLen( str ) > 0,
            "FormatDouble(1e200) hr %#lx s=%s\n", hr, debugstr_hstring( str ) );
        WindowsDeleteString( str );

        /* Self-assignment safety on put_NumberRounder + FTM IMarshal */
        {
            struct test_rounder tr = { { &trnd_vtbl }, 1 };
            INumberRounderOption *rnd_opt = NULL;
            hr = INumberFormatter_QueryInterface( dec_fmt, &IID_INumberRounderOption, (void **)&rnd_opt );
            ok( hr == S_OK && rnd_opt != NULL, "QI INumberRounderOption hr %#lx\n", hr );
            if (rnd_opt)
            {
                hr = INumberRounderOption_put_NumberRounder( rnd_opt, &tr.INumberRounder_iface );
                ok( hr == S_OK && tr.ref == 2, "put_NumberRounder hr %#lx ref %ld\n", hr, tr.ref );
                INumberRounder_Release( &tr.INumberRounder_iface ); /* now formatter owns the sole ref (ref == 1) */
                hr = INumberRounderOption_put_NumberRounder( rnd_opt, &tr.INumberRounder_iface );
                ok( hr == S_OK && tr.ref == 1, "self-assign put_NumberRounder hr %#lx ref %ld\n", hr, tr.ref );
                hr = INumberRounderOption_put_NumberRounder( rnd_opt, NULL );
                ok( hr == S_OK && tr.ref == 0, "clear put_NumberRounder hr %#lx ref %ld\n", hr, tr.ref );
                INumberRounderOption_Release( rnd_opt );
            }
        }
        check_interface( dec_fmt, &IID_IMarshal );

        INumberParser_Release( dec_parser );
        INumberFormatter_Release( dec_fmt );
    }

    /* CurrencyFormatter */
    WindowsCreateString( RuntimeClass_Windows_Globalization_NumberFormatting_CurrencyFormatter,
                         wcslen( RuntimeClass_Windows_Globalization_NumberFormatting_CurrencyFormatter ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "CurrencyFormatter factory hr %#lx\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = IActivationFactory_QueryInterface( factory, &IID_ICurrencyFormatterFactory, (void **)&cf_factory );
        ok( hr == S_OK, "QI ICurrencyFormatterFactory hr %#lx\n", hr );
        WindowsCreateString( L"USD", 3, &str );
        hr = ICurrencyFormatterFactory_CreateCurrencyFormatterCode( cf_factory, str, &curr_fmt );
        WindowsDeleteString( str );
        ok( hr == S_OK && curr_fmt != NULL, "CreateCurrencyFormatterCode(USD) hr %#lx\n", hr );
        if (SUCCEEDED( hr ))
        {
            hr = ICurrencyFormatter_QueryInterface( curr_fmt, &IID_INumberFormatter, (void **)&curr_nf );
            ok( hr == S_OK, "QI INumberFormatter hr %#lx\n", hr );
            hr = INumberFormatter_FormatDouble( curr_nf, 19.99, &str );
            ok( hr == S_OK && wcsstr( WindowsGetStringRawBuffer( str, NULL ), L"19" ) != NULL,
                "Currency FormatDouble=%s\n", debugstr_hstring( str ) );
            WindowsDeleteString( str );
            INumberFormatter_Release( curr_nf );
            ICurrencyFormatter_Release( curr_fmt );
        }
        ICurrencyFormatterFactory_Release( cf_factory );
        IActivationFactory_Release( factory );
    }
}

static void test_ManifestLanguages_packaged(void)
{
    static const char manifest_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\">\n"
        "  <Identity Name=\"Contoso.GlobTest\" Publisher=\"CN=Contoso\" Version=\"1.0.0.0\" />\n"
        "  <Resources>\n"
        "    <Resource Language=\"en-US\" />\n"
        "    <Resource Language=\"ja-JP\" />\n"
        "  </Resources>\n"
        "</Package>\n";
    WCHAR temp_root[MAX_PATH], manifest_path[MAX_PATH];
    IApplicationLanguagesStatics *statics = NULL;
    IVectorView_HSTRING *mlangs = NULL;
    HSTRING cls, elem;
    UINT32 size = 0;
    DWORD written = 0;
    HANDLE h;
    HRESULT hr;

    GetTempPathW( ARRAY_SIZE(temp_root), temp_root );
    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%swinetest_glob_manifest_%lu.xml", temp_root, GetCurrentProcessId() );
    h = CreateFileW( manifest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    ok( h != INVALID_HANDLE_VALUE, "CreateFileW failed %lu\n", GetLastError() );
    WriteFile( h, manifest_xml, sizeof(manifest_xml) - 1, &written, NULL );
    CloseHandle( h );

    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", manifest_path );
    WindowsCreateString( RuntimeClass_Windows_Globalization_ApplicationLanguages,
                         wcslen( RuntimeClass_Windows_Globalization_ApplicationLanguages ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IApplicationLanguagesStatics, (void **)&statics );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "got hr %#lx\n", hr );

    hr = IApplicationLanguagesStatics_get_ManifestLanguages( statics, &mlangs );
    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", NULL );
    DeleteFileW( manifest_path );

    ok( hr == S_OK && mlangs != NULL, "ManifestLanguages packaged hr %#lx\n", hr );
    hr = IVectorView_HSTRING_get_Size( mlangs, &size );
    ok( hr == S_OK && size == 2, "ManifestLanguages size %u\n", size );
    if (size == 2)
    {
        IVectorView_HSTRING_GetAt( mlangs, 0, &elem );
        ok( !wcscmp( WindowsGetStringRawBuffer( elem, NULL ), L"en-US" ), "mlangs[0]=%s\n", debugstr_hstring( elem ) );
        WindowsDeleteString( elem );
        IVectorView_HSTRING_GetAt( mlangs, 1, &elem );
        ok( !wcscmp( WindowsGetStringRawBuffer( elem, NULL ), L"ja-JP" ), "mlangs[1]=%s\n", debugstr_hstring( elem ) );
        WindowsDeleteString( elem );
    }
    IVectorView_HSTRING_Release( mlangs );
    IApplicationLanguagesStatics_Release( statics );
}

START_TEST(globalization)
{
    HMODULE kernel32;
    HRESULT hr;

    kernel32 = GetModuleHandleA("kernel32");
    pGetUserDefaultGeoName = (void*)GetProcAddress(kernel32, "GetUserDefaultGeoName");

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_GlobalizationPreferences();
    test_Language();
    test_GeographicRegion();
    test_ApplicationLanguages();
    test_Identifiers_Calendar_Formatters();
    test_ManifestLanguages_packaged();

    RoUninitialize();
}
