/* WinRT Windows.Globalization.DateTimeFormatting & NumberFormatting implementation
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

#include "private.h"
#include <math.h>
#include <errno.h>

WINE_DEFAULT_DEBUG_CHANNEL(locale);

/*
 * =========================================================================
 * Windows.Globalization.DateTimeFormatting.DateTimeFormatter
 * =========================================================================
 */

struct dt_formatter
{
    IDateTimeFormatter IDateTimeFormatter_iface;
    IDateTimeFormatter2 IDateTimeFormatter2_iface;
    IUnknown *ftm;
    LONG ref;

    WCHAR tpl[128];
    WCHAR geo[16];
    WCHAR calendar[64];
    WCHAR clock[32];
    WCHAR numeral_system[32];
    WCHAR resolved_lang[LOCALE_NAME_MAX_LENGTH];
    HSTRING *languages;
    UINT32 lang_count;

    enum YearFormat inc_year;
    enum MonthFormat inc_month;
    enum DayFormat inc_day;
    enum DayOfWeekFormat inc_dow;
    enum HourFormat inc_hour;
    enum MinuteFormat inc_minute;
    enum SecondFormat inc_second;
};

static inline struct dt_formatter *dtf_from_IDateTimeFormatter( IDateTimeFormatter *i )
{
    return CONTAINING_RECORD( i, struct dt_formatter, IDateTimeFormatter_iface );
}

static HRESULT dtf_format_internal( const struct dt_formatter *impl, DateTime dt,
                                    const WCHAR *tz_override, HSTRING *result )
{
    FILETIME ft, lft;
    SYSTEMTIME st, utc_st;
    WCHAR date_buf[128] = {0}, time_buf[128] = {0}, combined[256] = {0};
    BOOL want_date = FALSE, want_time = FALSE;
    DWORD date_flags = DATE_SHORTDATE, time_flags = 0;

    if (!result) return E_INVALIDARG;
    *result = NULL;

    ft.dwLowDateTime = (DWORD)(dt.UniversalTime & 0xFFFFFFFFULL);
    ft.dwHighDateTime = (DWORD)((UINT64)dt.UniversalTime >> 32);

    if (tz_override && (!wcsicmp( tz_override, L"UTC" ) || !wcsicmp( tz_override, L"Etc/UTC" ) || !wcsicmp( tz_override, L"GMT" )))
    {
        if (!FileTimeToSystemTime( &ft, &st )) return E_INVALIDARG;
    }
    else
    {
        if (!FileTimeToSystemTime( &ft, &utc_st )) return E_INVALIDARG;
        if (!FileTimeToLocalFileTime( &ft, &lft ) || !FileTimeToSystemTime( &lft, &st ))
            st = utc_st;
    }

    if (!wcsicmp( impl->tpl, L"shortdate" ))
    {
        want_date = TRUE;
        date_flags = DATE_SHORTDATE;
    }
    else if (!wcsicmp( impl->tpl, L"longdate" ))
    {
        want_date = TRUE;
        date_flags = DATE_LONGDATE;
    }
    else if (!wcsicmp( impl->tpl, L"shorttime" ))
    {
        want_time = TRUE;
        time_flags = TIME_NOSECONDS;
    }
    else if (!wcsicmp( impl->tpl, L"longtime" ))
    {
        want_time = TRUE;
        time_flags = 0;
    }
    else
    {
        if (impl->inc_year != YearFormat_None || impl->inc_month != MonthFormat_None ||
            impl->inc_day != DayFormat_None || impl->inc_dow != DayOfWeekFormat_None)
        {
            want_date = TRUE;
            date_flags = (impl->inc_month == MonthFormat_Full || impl->inc_dow == DayOfWeekFormat_Full)
                         ? DATE_LONGDATE : DATE_SHORTDATE;
        }
        if (impl->inc_hour != HourFormat_None || impl->inc_minute != MinuteFormat_None ||
            impl->inc_second != SecondFormat_None)
        {
            want_time = TRUE;
            time_flags = (impl->inc_second == SecondFormat_None) ? TIME_NOSECONDS : 0;
        }
        if (!want_date && !want_time)
        {
            /* Custom template string fallback: inspect keywords */
            if (wcsstr( impl->tpl, L"year" ) || wcsstr( impl->tpl, L"month" ) || wcsstr( impl->tpl, L"day" ))
                want_date = TRUE;
            if (wcsstr( impl->tpl, L"hour" ) || wcsstr( impl->tpl, L"minute" ) || wcsstr( impl->tpl, L"second" ))
                want_time = TRUE;
            if (!want_date && !want_time)
                want_date = TRUE;
        }
    }

    if (want_date)
    {
        if (!GetDateFormatEx( impl->resolved_lang, date_flags, &st, NULL, date_buf, ARRAY_SIZE(date_buf), NULL ))
            swprintf( date_buf, ARRAY_SIZE(date_buf), L"%04u-%02u-%02u", st.wYear, st.wMonth, st.wDay );
    }
    if (want_time)
    {
        if (!GetTimeFormatEx( impl->resolved_lang, time_flags, &st, NULL, time_buf, ARRAY_SIZE(time_buf) ))
            swprintf( time_buf, ARRAY_SIZE(time_buf),
                      (time_flags & TIME_NOSECONDS) ? L"%02u:%02u" : L"%02u:%02u:%02u",
                      st.wHour, st.wMinute, st.wSecond );
    }

    if (want_date && want_time)
        swprintf( combined, ARRAY_SIZE(combined), L"%s %s", date_buf, time_buf );
    else if (want_date)
        lstrcpynW( combined, date_buf, ARRAY_SIZE(combined) );
    else
        lstrcpynW( combined, time_buf, ARRAY_SIZE(combined) );

    return WindowsCreateString( combined, wcslen( combined ), result );
}

static HRESULT WINAPI dtf_QueryInterface( IDateTimeFormatter *iface, REFIID iid, void **out )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IDateTimeFormatter ))
    { *out = &impl->IDateTimeFormatter_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDateTimeFormatter2 ))
    { *out = &impl->IDateTimeFormatter2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dtf_AddRef( IDateTimeFormatter *i ) { return InterlockedIncrement( &dtf_from_IDateTimeFormatter( i )->ref ); }
static ULONG WINAPI dtf_Release( IDateTimeFormatter *i )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (k = 0; k < impl->lang_count; k++) WindowsDeleteString( impl->languages[k] );
        free( impl->languages );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI dtf_GetIids( IDateTimeFormatter *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IDateTimeFormatter, IID_IDateTimeFormatter2 };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI dtf_GetRCN( IDateTimeFormatter *i, HSTRING *n )
{
    static const WCHAR name[] = L"Windows.Globalization.DateTimeFormatting.DateTimeFormatter";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, n );
}

static HRESULT WINAPI dtf_GetTL( IDateTimeFormatter *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI dtf_get_Languages( IDateTimeFormatter *iface, IVectorView_HSTRING **value )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( iface );
    HSTRING *copy;
    UINT32 k;
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!impl->lang_count) return hstring_vector_create( NULL, 0, value );
    copy = calloc( impl->lang_count, sizeof(HSTRING) );
    if (!copy) return E_OUTOFMEMORY;
    for (k = 0; k < impl->lang_count; k++) WindowsDuplicateString( impl->languages[k], &copy[k] );
    hr = hstring_vector_create( copy, impl->lang_count, value );
    if (FAILED(hr)) for (k = 0; k < impl->lang_count; k++) WindowsDeleteString( copy[k] );
    free( copy );
    return hr;
}

static HRESULT WINAPI dtf_get_GeographicRegion( IDateTimeFormatter *i, HSTRING *v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->geo, wcslen( impl->geo ), v );
}

static HRESULT WINAPI dtf_get_Calendar( IDateTimeFormatter *i, HSTRING *v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->calendar, wcslen( impl->calendar ), v );
}

static HRESULT WINAPI dtf_get_Clock( IDateTimeFormatter *i, HSTRING *v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->clock, wcslen( impl->clock ), v );
}

static HRESULT WINAPI dtf_get_NumeralSystem( IDateTimeFormatter *i, HSTRING *v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->numeral_system, wcslen( impl->numeral_system ), v );
}

static HRESULT WINAPI dtf_put_NumeralSystem( IDateTimeFormatter *i, HSTRING v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    if (!v || WindowsIsStringEmpty( v )) return E_INVALIDARG;
    lstrcpynW( impl->numeral_system, WindowsGetStringRawBuffer( v, NULL ), ARRAY_SIZE(impl->numeral_system) );
    return S_OK;
}

static HRESULT WINAPI dtf_get_Patterns( IDateTimeFormatter *i, IVectorView_HSTRING **v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    HSTRING pat = NULL;
    HRESULT hr;
    if (!v) return E_INVALIDARG;
    hr = WindowsCreateString( impl->tpl, wcslen( impl->tpl ), &pat );
    if (FAILED(hr)) return hr;
    hr = hstring_vector_create( &pat, 1, v );
    if (FAILED(hr)) WindowsDeleteString( pat );
    return hr;
}

static HRESULT WINAPI dtf_get_Template( IDateTimeFormatter *i, HSTRING *v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->tpl, wcslen( impl->tpl ), v );
}

static HRESULT WINAPI dtf_Format( IDateTimeFormatter *i, DateTime value, HSTRING *r )
{
    return dtf_format_internal( dtf_from_IDateTimeFormatter( i ), value, NULL, r );
}

static HRESULT WINAPI dtf_get_IncludeYear( IDateTimeFormatter *i, enum YearFormat *v ) { if (!v) return E_INVALIDARG; *v = dtf_from_IDateTimeFormatter( i )->inc_year; return S_OK; }
static HRESULT WINAPI dtf_get_IncludeMonth( IDateTimeFormatter *i, enum MonthFormat *v ) { if (!v) return E_INVALIDARG; *v = dtf_from_IDateTimeFormatter( i )->inc_month; return S_OK; }
static HRESULT WINAPI dtf_get_IncludeDayOfWeek( IDateTimeFormatter *i, enum DayOfWeekFormat *v ) { if (!v) return E_INVALIDARG; *v = dtf_from_IDateTimeFormatter( i )->inc_dow; return S_OK; }
static HRESULT WINAPI dtf_get_IncludeDay( IDateTimeFormatter *i, enum DayFormat *v ) { if (!v) return E_INVALIDARG; *v = dtf_from_IDateTimeFormatter( i )->inc_day; return S_OK; }
static HRESULT WINAPI dtf_get_IncludeHour( IDateTimeFormatter *i, enum HourFormat *v ) { if (!v) return E_INVALIDARG; *v = dtf_from_IDateTimeFormatter( i )->inc_hour; return S_OK; }
static HRESULT WINAPI dtf_get_IncludeMinute( IDateTimeFormatter *i, enum MinuteFormat *v ) { if (!v) return E_INVALIDARG; *v = dtf_from_IDateTimeFormatter( i )->inc_minute; return S_OK; }
static HRESULT WINAPI dtf_get_IncludeSecond( IDateTimeFormatter *i, enum SecondFormat *v ) { if (!v) return E_INVALIDARG; *v = dtf_from_IDateTimeFormatter( i )->inc_second; return S_OK; }

static HRESULT WINAPI dtf_get_ResolvedLanguage( IDateTimeFormatter *i, HSTRING *v )
{
    struct dt_formatter *impl = dtf_from_IDateTimeFormatter( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->resolved_lang, wcslen( impl->resolved_lang ), v );
}

static HRESULT WINAPI dtf_get_ResolvedGeographicRegion( IDateTimeFormatter *i, HSTRING *v )
{
    return dtf_get_GeographicRegion( i, v );
}

static const IDateTimeFormatterVtbl dtf_vtbl =
{
    dtf_QueryInterface, dtf_AddRef, dtf_Release,
    dtf_GetIids, dtf_GetRCN, dtf_GetTL,
    dtf_get_Languages, dtf_get_GeographicRegion, dtf_get_Calendar, dtf_get_Clock,
    dtf_get_NumeralSystem, dtf_put_NumeralSystem, dtf_get_Patterns, dtf_get_Template,
    dtf_Format, dtf_get_IncludeYear, dtf_get_IncludeMonth, dtf_get_IncludeDayOfWeek,
    dtf_get_IncludeDay, dtf_get_IncludeHour, dtf_get_IncludeMinute, dtf_get_IncludeSecond,
    dtf_get_ResolvedLanguage, dtf_get_ResolvedGeographicRegion,
};

DEFINE_IINSPECTABLE( dtf2, IDateTimeFormatter2, struct dt_formatter, IDateTimeFormatter_iface )

static HRESULT WINAPI dtf2_FormatUsingTimeZone( IDateTimeFormatter2 *i, DateTime dt, HSTRING tz, HSTRING *r )
{
    return dtf_format_internal( impl_from_IDateTimeFormatter2( i ), dt,
                                tz ? WindowsGetStringRawBuffer( tz, NULL ) : NULL, r );
}

static const IDateTimeFormatter2Vtbl dtf2_vtbl =
{
    dtf2_QueryInterface, dtf2_AddRef, dtf2_Release,
    dtf2_GetIids, dtf2_GetRuntimeClassName, dtf2_GetTrustLevel,
    dtf2_FormatUsingTimeZone,
};

static HRESULT create_dt_formatter( const WCHAR *tpl, IIterable_HSTRING *langs,
                                    const WCHAR *geo, const WCHAR *cal, const WCHAR *clk,
                                    enum YearFormat y, enum MonthFormat m, enum DayFormat d, enum DayOfWeekFormat dow,
                                    enum HourFormat h, enum MinuteFormat min, enum SecondFormat s,
                                    IDateTimeFormatter **out )
{
    struct dt_formatter *impl;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], geo_buf[16];

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDateTimeFormatter_iface.lpVtbl = &dtf_vtbl;
    impl->IDateTimeFormatter2_iface.lpVtbl = &dtf2_vtbl;
    impl->ref = 1;

    lstrcpynW( impl->tpl, tpl ? tpl : L"shortdate", ARRAY_SIZE(impl->tpl) );
    lstrcpynW( impl->calendar, (cal && cal[0]) ? cal : L"GregorianCalendar", ARRAY_SIZE(impl->calendar) );
    lstrcpynW( impl->clock, (clk && clk[0]) ? clk : L"24HourClock", ARRAY_SIZE(impl->clock) );
    lstrcpynW( impl->numeral_system, L"Latn", ARRAY_SIZE(impl->numeral_system) );

    if (geo && geo[0])
        lstrcpynW( impl->geo, geo, ARRAY_SIZE(impl->geo) );
    else if (GetUserDefaultGeoName( geo_buf, ARRAY_SIZE(geo_buf) ))
        lstrcpynW( impl->geo, geo_buf, ARRAY_SIZE(impl->geo) );
    else
        lstrcpynW( impl->geo, L"US", ARRAY_SIZE(impl->geo) );

    impl->inc_year = y; impl->inc_month = m; impl->inc_day = d; impl->inc_dow = dow;
    impl->inc_hour = h; impl->inc_minute = min; impl->inc_second = s;

    if (langs)
    {
        IIterator_HSTRING *it = NULL;
        if (SUCCEEDED( IIterable_HSTRING_First( langs, &it ) ) && it)
        {
            UINT32 cap = 4;
            boolean has = FALSE;
            impl->languages = calloc( cap, sizeof(HSTRING) );
            while (impl->languages && SUCCEEDED( IIterator_HSTRING_get_HasCurrent( it, &has ) ) && has)
            {
                HSTRING cur = NULL;
                if (SUCCEEDED( IIterator_HSTRING_get_Current( it, &cur ) ) && cur)
                {
                    if (impl->lang_count == cap)
                    {
                        HSTRING *g = realloc( impl->languages, cap * 2 * sizeof(HSTRING) );
                        if (!g) { WindowsDeleteString( cur ); break; }
                        impl->languages = g;
                        cap *= 2;
                    }
                    impl->languages[impl->lang_count++] = cur;
                }
                if (FAILED( IIterator_HSTRING_MoveNext( it, &has ) ) || !has) break;
            }
            IIterator_HSTRING_Release( it );
        }
    }

    if (impl->lang_count > 0)
        lstrcpynW( impl->resolved_lang, WindowsGetStringRawBuffer( impl->languages[0], NULL ), ARRAY_SIZE(impl->resolved_lang) );
    else
    {
        if (!GetUserDefaultLocaleName( locale, ARRAY_SIZE(locale) ))
            lstrcpynW( locale, L"en-US", ARRAY_SIZE(locale) );
        lstrcpynW( impl->resolved_lang, locale, ARRAY_SIZE(impl->resolved_lang) );
        free( impl->languages );
        impl->languages = calloc( 1, sizeof(HSTRING) );
        if (impl->languages && SUCCEEDED( WindowsCreateString( locale, wcslen( locale ), &impl->languages[0] ) ))
            impl->lang_count = 1;
    }

    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IDateTimeFormatter_iface, &impl->ftm );
    *out = &impl->IDateTimeFormatter_iface;
    return S_OK;
}

struct dtf_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IDateTimeFormatterFactory IDateTimeFormatterFactory_iface;
    IDateTimeFormatterStatics IDateTimeFormatterStatics_iface;
    LONG ref;
};

static inline struct dtf_factory_impl *dtff_from_AF( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct dtf_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI dtf_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct dtf_factory_impl *impl = dtff_from_AF( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDateTimeFormatterFactory ))
    { *out = &impl->IDateTimeFormatterFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDateTimeFormatterStatics ))
    { *out = &impl->IDateTimeFormatterStatics_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dtf_af_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &dtff_from_AF( i )->ref ); }
static ULONG WINAPI dtf_af_Release( IActivationFactory *i ) { return InterlockedDecrement( &dtff_from_AF( i )->ref ); }
static HRESULT WINAPI dtf_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_IDateTimeFormatterFactory, IID_IDateTimeFormatterStatics };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI dtf_af_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI dtf_af_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI dtf_af_Activate( IActivationFactory *i, IInspectable **o ) { if (o) *o = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl dtff_af_vtbl =
{
    dtf_af_QI, dtf_af_AddRef, dtf_af_Release, dtf_af_GetIids, dtf_af_GetRCN, dtf_af_GetTL, dtf_af_Activate,
};

DEFINE_IINSPECTABLE( dtff, IDateTimeFormatterFactory, struct dtf_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI dtff_CreateDateTimeFormatter( IDateTimeFormatterFactory *i, HSTRING tpl, IDateTimeFormatter **r )
{
    if (!tpl || WindowsIsStringEmpty( tpl )) return E_INVALIDARG;
    return create_dt_formatter( WindowsGetStringRawBuffer( tpl, NULL ), NULL, NULL, NULL, NULL,
                                YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None,
                                HourFormat_None, MinuteFormat_None, SecondFormat_None, r );
}

static HRESULT WINAPI dtff_CreateDateTimeFormatterLanguages( IDateTimeFormatterFactory *i, HSTRING tpl,
                                                             IIterable_HSTRING *langs, IDateTimeFormatter **r )
{
    if (!tpl || WindowsIsStringEmpty( tpl )) return E_INVALIDARG;
    return create_dt_formatter( WindowsGetStringRawBuffer( tpl, NULL ), langs, NULL, NULL, NULL,
                                YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None,
                                HourFormat_None, MinuteFormat_None, SecondFormat_None, r );
}

static HRESULT WINAPI dtff_CreateDateTimeFormatterContext( IDateTimeFormatterFactory *i, HSTRING tpl,
                                                           IIterable_HSTRING *langs, HSTRING geo,
                                                           HSTRING cal, HSTRING clk, IDateTimeFormatter **r )
{
    if (!tpl || WindowsIsStringEmpty( tpl )) return E_INVALIDARG;
    return create_dt_formatter( WindowsGetStringRawBuffer( tpl, NULL ), langs,
                                geo ? WindowsGetStringRawBuffer( geo, NULL ) : NULL,
                                cal ? WindowsGetStringRawBuffer( cal, NULL ) : NULL,
                                clk ? WindowsGetStringRawBuffer( clk, NULL ) : NULL,
                                YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None,
                                HourFormat_None, MinuteFormat_None, SecondFormat_None, r );
}

static HRESULT WINAPI dtff_CreateDateTimeFormatterDate( IDateTimeFormatterFactory *i,
                                                        enum YearFormat y, enum MonthFormat m,
                                                        enum DayFormat d, enum DayOfWeekFormat dow,
                                                        IDateTimeFormatter **r )
{
    return create_dt_formatter( L"", NULL, NULL, NULL, NULL,
                                y, m, d, dow, HourFormat_None, MinuteFormat_None, SecondFormat_None, r );
}

static HRESULT WINAPI dtff_CreateDateTimeFormatterTime( IDateTimeFormatterFactory *i,
                                                        enum HourFormat h, enum MinuteFormat min,
                                                        enum SecondFormat s, IDateTimeFormatter **r )
{
    return create_dt_formatter( L"", NULL, NULL, NULL, NULL,
                                YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None,
                                h, min, s, r );
}

static HRESULT WINAPI dtff_CreateDateTimeFormatterDateTimeLanguages( IDateTimeFormatterFactory *i,
                                                                     enum YearFormat y, enum MonthFormat m,
                                                                     enum DayFormat d, enum DayOfWeekFormat dow,
                                                                     enum HourFormat h, enum MinuteFormat min,
                                                                     enum SecondFormat s, IIterable_HSTRING *langs,
                                                                     IDateTimeFormatter **r )
{
    return create_dt_formatter( L"", langs, NULL, NULL, NULL, y, m, d, dow, h, min, s, r );
}

static HRESULT WINAPI dtff_CreateDateTimeFormatterDateTimeContext( IDateTimeFormatterFactory *i,
                                                                   enum YearFormat y, enum MonthFormat m,
                                                                   enum DayFormat d, enum DayOfWeekFormat dow,
                                                                   enum HourFormat h, enum MinuteFormat min,
                                                                   enum SecondFormat s, IIterable_HSTRING *langs,
                                                                   HSTRING geo, HSTRING cal, HSTRING clk,
                                                                   IDateTimeFormatter **r )
{
    return create_dt_formatter( L"", langs,
                                geo ? WindowsGetStringRawBuffer( geo, NULL ) : NULL,
                                cal ? WindowsGetStringRawBuffer( cal, NULL ) : NULL,
                                clk ? WindowsGetStringRawBuffer( clk, NULL ) : NULL,
                                y, m, d, dow, h, min, s, r );
}

static const IDateTimeFormatterFactoryVtbl dtff_vtbl =
{
    dtff_QueryInterface, dtff_AddRef, dtff_Release,
    dtff_GetIids, dtff_GetRuntimeClassName, dtff_GetTrustLevel,
    dtff_CreateDateTimeFormatter,
    dtff_CreateDateTimeFormatterLanguages,
    dtff_CreateDateTimeFormatterContext,
    dtff_CreateDateTimeFormatterDate,
    dtff_CreateDateTimeFormatterTime,
    dtff_CreateDateTimeFormatterDateTimeLanguages,
    dtff_CreateDateTimeFormatterDateTimeContext,
};

DEFINE_IINSPECTABLE( dtfs, IDateTimeFormatterStatics, struct dtf_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI dtfs_get_LongDate( IDateTimeFormatterStatics *i, IDateTimeFormatter **v )
{
    return create_dt_formatter( L"longdate", NULL, NULL, NULL, NULL,
                                YearFormat_Full, MonthFormat_Full, DayFormat_Default, DayOfWeekFormat_Full,
                                HourFormat_None, MinuteFormat_None, SecondFormat_None, v );
}

static HRESULT WINAPI dtfs_get_LongTime( IDateTimeFormatterStatics *i, IDateTimeFormatter **v )
{
    return create_dt_formatter( L"longtime", NULL, NULL, NULL, NULL,
                                YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None,
                                HourFormat_Default, MinuteFormat_Default, SecondFormat_Default, v );
}

static HRESULT WINAPI dtfs_get_ShortDate( IDateTimeFormatterStatics *i, IDateTimeFormatter **v )
{
    return create_dt_formatter( L"shortdate", NULL, NULL, NULL, NULL,
                                YearFormat_Default, MonthFormat_Numeric, DayFormat_Default, DayOfWeekFormat_None,
                                HourFormat_None, MinuteFormat_None, SecondFormat_None, v );
}

static HRESULT WINAPI dtfs_get_ShortTime( IDateTimeFormatterStatics *i, IDateTimeFormatter **v )
{
    return create_dt_formatter( L"shorttime", NULL, NULL, NULL, NULL,
                                YearFormat_None, MonthFormat_None, DayFormat_None, DayOfWeekFormat_None,
                                HourFormat_Default, MinuteFormat_Default, SecondFormat_None, v );
}

static const IDateTimeFormatterStaticsVtbl dtfs_vtbl =
{
    dtfs_QueryInterface, dtfs_AddRef, dtfs_Release,
    dtfs_GetIids, dtfs_GetRuntimeClassName, dtfs_GetTrustLevel,
    dtfs_get_LongDate, dtfs_get_LongTime, dtfs_get_ShortDate, dtfs_get_ShortTime,
};

static struct dtf_factory_impl dtf_factory_obj =
{
    { &dtff_af_vtbl }, { &dtff_vtbl }, { &dtfs_vtbl }, 1,
};
IActivationFactory *datetime_formatter_factory = &dtf_factory_obj.IActivationFactory_iface;

/*
 * =========================================================================
 * Lightweight IReference<INT64/UINT64/DOUBLE> for INumberParser
 * =========================================================================
 */

#define DEFINE_NUM_REF(name, iface_t, val_t, rcn) \
    struct ref_##name { iface_t iface; IUnknown *ftm; LONG ref; val_t val; }; \
    static HRESULT WINAPI ref_##name##_QI( iface_t *i, REFIID iid, void **o ) { \
        struct ref_##name *impl = CONTAINING_RECORD( i, struct ref_##name, iface ); \
        if (!o) return E_POINTER; \
        if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || \
            IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_##iface_t )) \
        { *o = i; IInspectable_AddRef( *o ); return S_OK; } \
        if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm) \
            return IUnknown_QueryInterface( impl->ftm, iid, o ); \
        *o = NULL; return E_NOINTERFACE; \
    } \
    static ULONG WINAPI ref_##name##_AddRef( iface_t *i ) { \
        return InterlockedIncrement( &CONTAINING_RECORD( i, struct ref_##name, iface )->ref ); \
    } \
    static ULONG WINAPI ref_##name##_Release( iface_t *i ) { \
        struct ref_##name *impl = CONTAINING_RECORD( i, struct ref_##name, iface ); \
        ULONG r = InterlockedDecrement( &impl->ref ); \
        if (!r) { if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); } \
        return r; \
    } \
    static HRESULT WINAPI ref_##name##_GetIids( iface_t *i, ULONG *c, IID **id ) { \
        const IID list[] = { IID_##iface_t }; return glob_alloc_iids( list, 1, c, id ); \
    } \
    static HRESULT WINAPI ref_##name##_GetRCN( iface_t *i, HSTRING *n ) { \
        if (!n) return E_INVALIDARG; return WindowsCreateString( rcn, wcslen( rcn ), n ); \
    } \
    static HRESULT WINAPI ref_##name##_GetTL( iface_t *i, TrustLevel *l ) { \
        if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; \
    } \
    static HRESULT WINAPI ref_##name##_get_Value( iface_t *i, val_t *v ) { \
        if (!v) return E_INVALIDARG; *v = CONTAINING_RECORD( i, struct ref_##name, iface )->val; return S_OK; \
    } \
    static const iface_t##Vtbl ref_##name##_vtbl = { \
        ref_##name##_QI, ref_##name##_AddRef, ref_##name##_Release, \
        ref_##name##_GetIids, ref_##name##_GetRCN, ref_##name##_GetTL, \
        ref_##name##_get_Value \
    }; \
    static HRESULT ref_##name##_create( val_t val, iface_t **out ) { \
        struct ref_##name *impl = calloc( 1, sizeof(*impl) ); \
        if (!impl) return E_OUTOFMEMORY; \
        impl->iface.lpVtbl = &ref_##name##_vtbl; impl->ref = 1; impl->val = val; \
        CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->iface, &impl->ftm ); \
        *out = &impl->iface; return S_OK; \
    }

DEFINE_NUM_REF( int64, IReference_INT64, INT64, L"Windows.Foundation.IReference`1<Int64>" )
DEFINE_NUM_REF( uint64, IReference_UINT64, UINT64, L"Windows.Foundation.IReference`1<UInt64>" )
DEFINE_NUM_REF( double, IReference_DOUBLE, DOUBLE, L"Windows.Foundation.IReference`1<Double>" )

/*
 * =========================================================================
 * Windows.Globalization.NumberFormatting.*
 *   DecimalFormatter, PercentFormatter, PermilleFormatter, CurrencyFormatter
 * =========================================================================
 */

enum numfmt_kind
{
    NUMFMT_DECIMAL = 0,
    NUMFMT_PERCENT = 1,
    NUMFMT_PERMILLE = 2,
    NUMFMT_CURRENCY = 3,
};

struct num_formatter
{
    INumberFormatter INumberFormatter_iface;
    INumberFormatter2 INumberFormatter2_iface;
    INumberFormatterOptions INumberFormatterOptions_iface;
    INumberParser INumberParser_iface;
    ISignificantDigitsOption ISignificantDigitsOption_iface;
    ISignedZeroOption ISignedZeroOption_iface;
    INumberRounderOption INumberRounderOption_iface;
    ICurrencyFormatter ICurrencyFormatter_iface;
    ICurrencyFormatter2 ICurrencyFormatter2_iface;
    IUnknown *ftm;
    LONG ref;

    enum numfmt_kind kind;
    INT32 integer_digits;
    INT32 fraction_digits;
    INT32 significant_digits;
    boolean is_grouped;
    boolean is_decimal_always;
    boolean is_zero_signed;
    INumberRounder *rounder;
    WCHAR numeral_system[32];
    WCHAR geo[16];
    WCHAR resolved_lang[LOCALE_NAME_MAX_LENGTH];
    HSTRING *languages;
    UINT32 lang_count;
    WCHAR currency_code[8];
    enum CurrencyFormatterMode currency_mode;
};

static inline struct num_formatter *nf_from_INumberFormatter( INumberFormatter *i )
{
    return CONTAINING_RECORD( i, struct num_formatter, INumberFormatter_iface );
}

static HRESULT nf_format_number_str( const struct num_formatter *impl, const WCHAR *raw_num,
                                     BOOL is_negative, HSTRING *result )
{
    WCHAR formatted[512] = {0}, final_buf[544] = {0};
    NUMBERFMTW nfmt;
    WCHAR dec_sep[8] = L".", thou_sep[8] = L",";
    int n;

    if (!result) return E_INVALIDARG;
    *result = NULL;

    GetLocaleInfoEx( impl->resolved_lang, LOCALE_SDECIMAL, dec_sep, ARRAY_SIZE(dec_sep) );
    GetLocaleInfoEx( impl->resolved_lang, LOCALE_STHOUSAND, thou_sep, ARRAY_SIZE(thou_sep) );

    memset( &nfmt, 0, sizeof(nfmt) );
    nfmt.NumDigits = (UINT)(impl->fraction_digits >= 0 ? impl->fraction_digits : 0);
    nfmt.LeadingZero = (impl->integer_digits > 0) ? 1 : 0;
    nfmt.Grouping = impl->is_grouped ? 3 : 0;
    nfmt.lpDecimalSep = dec_sep;
    nfmt.lpThousandSep = thou_sep;
    nfmt.NegativeOrder = 1; /* -1.1 */

    n = GetNumberFormatEx( impl->resolved_lang, 0, raw_num, &nfmt, formatted, ARRAY_SIZE(formatted) );
    if (n <= 0)
        lstrcpynW( formatted, raw_num, ARRAY_SIZE(formatted) );

    if (impl->is_decimal_always && impl->fraction_digits == 0 && !wcschr( formatted, dec_sep[0] ))
    {
        SIZE_T flen = wcslen( formatted );
        if (flen + wcslen( dec_sep ) + 1 < ARRAY_SIZE(formatted))
            wcscat( formatted, dec_sep );
    }

    switch (impl->kind)
    {
    case NUMFMT_DECIMAL:
        lstrcpynW( final_buf, formatted, ARRAY_SIZE(final_buf) );
        break;
    case NUMFMT_PERCENT:
        swprintf( final_buf, ARRAY_SIZE(final_buf), L"%s%%", formatted );
        break;
    case NUMFMT_PERMILLE:
        swprintf( final_buf, ARRAY_SIZE(final_buf), L"%s\x2030", formatted );
        break;
    case NUMFMT_CURRENCY:
        if (impl->currency_mode == CurrencyFormatterMode_UseCurrencyCode)
        {
            if (is_negative && formatted[0] == '-')
                swprintf( final_buf, ARRAY_SIZE(final_buf), L"-%s %s", impl->currency_code, formatted + 1 );
            else
                swprintf( final_buf, ARRAY_SIZE(final_buf), L"%s %s", impl->currency_code, formatted );
        }
        else
        {
            const WCHAR *sym = impl->currency_code;
            if (!wcsicmp( impl->currency_code, L"USD" )) sym = L"$";
            else if (!wcsicmp( impl->currency_code, L"EUR" )) sym = L"\x20AC";
            else if (!wcsicmp( impl->currency_code, L"GBP" )) sym = L"\x00A3";
            else if (!wcsicmp( impl->currency_code, L"JPY" ) || !wcsicmp( impl->currency_code, L"CNY" )) sym = L"\x00A5";

            if (is_negative && formatted[0] == '-')
                swprintf( final_buf, ARRAY_SIZE(final_buf), L"-%s%s", sym, formatted + 1 );
            else
                swprintf( final_buf, ARRAY_SIZE(final_buf), L"%s%s", sym, formatted );
        }
        break;
    }

    return WindowsCreateString( final_buf, wcslen( final_buf ), result );
}

static HRESULT nf_format_int( struct num_formatter *impl, INT64 val, HSTRING *result )
{
    WCHAR raw[64];
    if (impl->rounder) INumberRounder_RoundInt64( impl->rounder, val, &val );
    swprintf( raw, ARRAY_SIZE(raw), L"%I64d", val );
    if (val != 0)
    {
        if (impl->kind == NUMFMT_PERCENT) wcscat( raw, L"00" );
        else if (impl->kind == NUMFMT_PERMILLE) wcscat( raw, L"000" );
    }
    return nf_format_number_str( impl, raw, val < 0, result );
}

static HRESULT nf_format_uint( struct num_formatter *impl, UINT64 val, HSTRING *result )
{
    WCHAR raw[64];
    if (impl->rounder) INumberRounder_RoundUInt64( impl->rounder, val, &val );
    swprintf( raw, ARRAY_SIZE(raw), L"%I64u", val );
    if (val != 0)
    {
        if (impl->kind == NUMFMT_PERCENT) wcscat( raw, L"00" );
        else if (impl->kind == NUMFMT_PERMILLE) wcscat( raw, L"000" );
    }
    return nf_format_number_str( impl, raw, FALSE, result );
}

static HRESULT nf_format_double( struct num_formatter *impl, DOUBLE val, HSTRING *result )
{
    WCHAR raw[512] = {0};
    BOOL neg;
    int frac, n;
    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (isnan( val )) return WindowsCreateString( L"NaN", 3, result );
    if (isinf( val )) return WindowsCreateString( val < 0 ? L"-\x221E" : L"\x221E", val < 0 ? 2 : 1, result );
    if (impl->rounder) INumberRounder_RoundDouble( impl->rounder, val, &val );
    if (val == 0.0 && !impl->is_zero_signed) val = 0.0;
    neg = signbit( val ) ? TRUE : FALSE;
    if (impl->kind == NUMFMT_PERCENT) val *= 100.0;
    else if (impl->kind == NUMFMT_PERMILLE) val *= 1000.0;
    if (isinf( val )) return WindowsCreateString( val < 0 ? L"-\x221E" : L"\x221E", val < 0 ? 2 : 1, result );
    frac = impl->fraction_digits >= 0 ? impl->fraction_digits : 0;
    if (frac > 32) frac = 32;
    n = swprintf( raw, ARRAY_SIZE(raw), L"%.*f", frac, val );
    if (n < 0 || (SIZE_T)n >= ARRAY_SIZE(raw))
        swprintf( raw, ARRAY_SIZE(raw), L"%.15g", val );
    return nf_format_number_str( impl, raw, neg, result );
}

static void clean_numeric_input( const WCHAR *src, WCHAR *dst, SIZE_T cap, enum numfmt_kind kind, BOOL *had_pct, BOOL *had_pm )
{
    SIZE_T j = 0;
    *had_pct = FALSE;
    *had_pm = FALSE;
    while (*src && j + 1 < cap)
    {
        WCHAR c = *src++;
        if (c == ' ' || c == '\t' || c == ',' || c == '$' || c == 0x20AC || c == 0x00A3 || c == 0x00A5)
            continue;
        if (c == '%') { *had_pct = TRUE; continue; }
        if (c == 0x2030) { *had_pm = TRUE; continue; }
        if (kind == NUMFMT_CURRENCY && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')))
            continue;
        dst[j++] = c;
    }
    dst[j] = 0;
}

static HRESULT WINAPI nf_QueryInterface( INumberFormatter *iface, REFIID iid, void **out )
{
    struct num_formatter *impl = nf_from_INumberFormatter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_INumberFormatter ))
    { *out = &impl->INumberFormatter_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_INumberFormatter2 ))
    { *out = &impl->INumberFormatter2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_INumberFormatterOptions ))
    { *out = &impl->INumberFormatterOptions_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_INumberParser ))
    { *out = &impl->INumberParser_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ISignificantDigitsOption ))
    { *out = &impl->ISignificantDigitsOption_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ISignedZeroOption ))
    { *out = &impl->ISignedZeroOption_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_INumberRounderOption ))
    { *out = &impl->INumberRounderOption_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (impl->kind == NUMFMT_CURRENCY)
    {
        if (IsEqualGUID( iid, &IID_ICurrencyFormatter ))
        { *out = &impl->ICurrencyFormatter_iface; IInspectable_AddRef( *out ); return S_OK; }
        if (IsEqualGUID( iid, &IID_ICurrencyFormatter2 ))
        { *out = &impl->ICurrencyFormatter2_iface; IInspectable_AddRef( *out ); return S_OK; }
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI nf_AddRef( INumberFormatter *i ) { return InterlockedIncrement( &nf_from_INumberFormatter( i )->ref ); }
static ULONG WINAPI nf_Release( INumberFormatter *i )
{
    struct num_formatter *impl = nf_from_INumberFormatter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->rounder) INumberRounder_Release( impl->rounder );
        for (k = 0; k < impl->lang_count; k++) WindowsDeleteString( impl->languages[k] );
        free( impl->languages );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI nf_GetIids( INumberFormatter *i, ULONG *c, IID **id )
{
    struct num_formatter *impl = nf_from_INumberFormatter( i );
    const IID list_curr[] = { IID_ICurrencyFormatter, IID_INumberFormatter, IID_INumberFormatterOptions,
                              IID_INumberFormatter2, IID_INumberParser, IID_ICurrencyFormatter2,
                              IID_ISignificantDigitsOption, IID_INumberRounderOption, IID_ISignedZeroOption };
    const IID list_std[] = { IID_INumberFormatter, IID_INumberFormatterOptions, IID_INumberFormatter2,
                             IID_INumberParser, IID_ISignificantDigitsOption, IID_INumberRounderOption,
                             IID_ISignedZeroOption };
    if (impl->kind == NUMFMT_CURRENCY)
        return glob_alloc_iids( list_curr, ARRAY_SIZE(list_curr), c, id );
    return glob_alloc_iids( list_std, ARRAY_SIZE(list_std), c, id );
}

static HRESULT WINAPI nf_GetRCN( INumberFormatter *i, HSTRING *n )
{
    static const WCHAR *const names[] =
    {
        L"Windows.Globalization.NumberFormatting.DecimalFormatter",
        L"Windows.Globalization.NumberFormatting.PercentFormatter",
        L"Windows.Globalization.NumberFormatting.PermilleFormatter",
        L"Windows.Globalization.NumberFormatting.CurrencyFormatter",
    };
    const WCHAR *s = names[nf_from_INumberFormatter( i )->kind];
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( s, wcslen( s ), n );
}

static HRESULT WINAPI nf_GetTL( INumberFormatter *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI nf_FormatInt( INumberFormatter *i, INT64 v, HSTRING *r ) { return nf_format_int( nf_from_INumberFormatter( i ), v, r ); }
static HRESULT WINAPI nf_FormatUInt( INumberFormatter *i, UINT64 v, HSTRING *r ) { return nf_format_uint( nf_from_INumberFormatter( i ), v, r ); }
static HRESULT WINAPI nf_FormatDouble( INumberFormatter *i, DOUBLE v, HSTRING *r ) { return nf_format_double( nf_from_INumberFormatter( i ), v, r ); }

static const INumberFormatterVtbl nf_vtbl =
{
    nf_QueryInterface, nf_AddRef, nf_Release,
    nf_GetIids, nf_GetRCN, nf_GetTL,
    nf_FormatInt, nf_FormatUInt, nf_FormatDouble,
};

DEFINE_IINSPECTABLE( nf2, INumberFormatter2, struct num_formatter, INumberFormatter_iface )
static HRESULT WINAPI nf2_FormatInt( INumberFormatter2 *i, INT64 v, HSTRING *r ) { return nf_format_int( impl_from_INumberFormatter2( i ), v, r ); }
static HRESULT WINAPI nf2_FormatUInt( INumberFormatter2 *i, UINT64 v, HSTRING *r ) { return nf_format_uint( impl_from_INumberFormatter2( i ), v, r ); }
static HRESULT WINAPI nf2_FormatDouble( INumberFormatter2 *i, DOUBLE v, HSTRING *r ) { return nf_format_double( impl_from_INumberFormatter2( i ), v, r ); }

static const INumberFormatter2Vtbl nf2_vtbl =
{
    nf2_QueryInterface, nf2_AddRef, nf2_Release,
    nf2_GetIids, nf2_GetRuntimeClassName, nf2_GetTrustLevel,
    nf2_FormatInt, nf2_FormatUInt, nf2_FormatDouble,
};

DEFINE_IINSPECTABLE( nfo, INumberFormatterOptions, struct num_formatter, INumberFormatter_iface )

static HRESULT WINAPI nfo_get_Languages( INumberFormatterOptions *iface, IVectorView_HSTRING **v )
{
    struct num_formatter *impl = impl_from_INumberFormatterOptions( iface );
    HSTRING *copy;
    UINT32 k;
    HRESULT hr;
    if (!v) return E_INVALIDARG;
    *v = NULL;
    if (!impl->lang_count) return hstring_vector_create( NULL, 0, v );
    copy = calloc( impl->lang_count, sizeof(HSTRING) );
    if (!copy) return E_OUTOFMEMORY;
    for (k = 0; k < impl->lang_count; k++) WindowsDuplicateString( impl->languages[k], &copy[k] );
    hr = hstring_vector_create( copy, impl->lang_count, v );
    if (FAILED(hr)) for (k = 0; k < impl->lang_count; k++) WindowsDeleteString( copy[k] );
    free( copy );
    return hr;
}

static HRESULT WINAPI nfo_get_GeographicRegion( INumberFormatterOptions *i, HSTRING *v )
{
    struct num_formatter *impl = impl_from_INumberFormatterOptions( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->geo, wcslen( impl->geo ), v );
}
static HRESULT WINAPI nfo_get_IntegerDigits( INumberFormatterOptions *i, INT32 *v ) { if (!v) return E_INVALIDARG; *v = impl_from_INumberFormatterOptions( i )->integer_digits; return S_OK; }
static HRESULT WINAPI nfo_put_IntegerDigits( INumberFormatterOptions *i, INT32 v ) { if (v < 0) return E_INVALIDARG; impl_from_INumberFormatterOptions( i )->integer_digits = v; return S_OK; }
static HRESULT WINAPI nfo_get_FractionDigits( INumberFormatterOptions *i, INT32 *v ) { if (!v) return E_INVALIDARG; *v = impl_from_INumberFormatterOptions( i )->fraction_digits; return S_OK; }
static HRESULT WINAPI nfo_put_FractionDigits( INumberFormatterOptions *i, INT32 v ) { if (v < 0) return E_INVALIDARG; impl_from_INumberFormatterOptions( i )->fraction_digits = v; return S_OK; }
static HRESULT WINAPI nfo_get_IsGrouped( INumberFormatterOptions *i, boolean *v ) { if (!v) return E_INVALIDARG; *v = impl_from_INumberFormatterOptions( i )->is_grouped; return S_OK; }
static HRESULT WINAPI nfo_put_IsGrouped( INumberFormatterOptions *i, boolean v ) { impl_from_INumberFormatterOptions( i )->is_grouped = v ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI nfo_get_IsDecimalPointAlwaysDisplayed( INumberFormatterOptions *i, boolean *v ) { if (!v) return E_INVALIDARG; *v = impl_from_INumberFormatterOptions( i )->is_decimal_always; return S_OK; }
static HRESULT WINAPI nfo_put_IsDecimalPointAlwaysDisplayed( INumberFormatterOptions *i, boolean v ) { impl_from_INumberFormatterOptions( i )->is_decimal_always = v ? TRUE : FALSE; return S_OK; }
static HRESULT WINAPI nfo_get_NumeralSystem( INumberFormatterOptions *i, HSTRING *v )
{
    struct num_formatter *impl = impl_from_INumberFormatterOptions( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->numeral_system, wcslen( impl->numeral_system ), v );
}
static HRESULT WINAPI nfo_put_NumeralSystem( INumberFormatterOptions *i, HSTRING v )
{
    if (!v || WindowsIsStringEmpty( v )) return E_INVALIDARG;
    lstrcpynW( impl_from_INumberFormatterOptions( i )->numeral_system, WindowsGetStringRawBuffer( v, NULL ), 32 );
    return S_OK;
}
static HRESULT WINAPI nfo_get_ResolvedLanguage( INumberFormatterOptions *i, HSTRING *v )
{
    struct num_formatter *impl = impl_from_INumberFormatterOptions( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->resolved_lang, wcslen( impl->resolved_lang ), v );
}
static HRESULT WINAPI nfo_get_ResolvedGeographicRegion( INumberFormatterOptions *i, HSTRING *v )
{
    return nfo_get_GeographicRegion( i, v );
}

static const INumberFormatterOptionsVtbl nfo_vtbl =
{
    nfo_QueryInterface, nfo_AddRef, nfo_Release,
    nfo_GetIids, nfo_GetRuntimeClassName, nfo_GetTrustLevel,
    nfo_get_Languages, nfo_get_GeographicRegion,
    nfo_get_IntegerDigits, nfo_put_IntegerDigits,
    nfo_get_FractionDigits, nfo_put_FractionDigits,
    nfo_get_IsGrouped, nfo_put_IsGrouped,
    nfo_get_IsDecimalPointAlwaysDisplayed, nfo_put_IsDecimalPointAlwaysDisplayed,
    nfo_get_NumeralSystem, nfo_put_NumeralSystem,
    nfo_get_ResolvedLanguage, nfo_get_ResolvedGeographicRegion,
};

DEFINE_IINSPECTABLE( np, INumberParser, struct num_formatter, INumberFormatter_iface )

static HRESULT WINAPI np_ParseInt( INumberParser *iface, HSTRING text, IReference_INT64 **result )
{
    struct num_formatter *impl = impl_from_INumberParser( iface );
    WCHAR cleaned[128], *end = NULL;
    BOOL had_pct, had_pm;
    INT64 val;

    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!text || WindowsIsStringEmpty( text )) return S_OK;

    clean_numeric_input( WindowsGetStringRawBuffer( text, NULL ), cleaned, ARRAY_SIZE(cleaned), impl->kind, &had_pct, &had_pm );
    if (!cleaned[0]) return S_OK;

    errno = 0;
    val = wcstoll( cleaned, &end, 10 );
    if (errno == ERANGE || !end || *end != 0) return S_OK;
    return ref_int64_create( val, result );
}

static HRESULT WINAPI np_ParseUInt( INumberParser *iface, HSTRING text, IReference_UINT64 **result )
{
    struct num_formatter *impl = impl_from_INumberParser( iface );
    WCHAR cleaned[128], *end = NULL;
    BOOL had_pct, had_pm;
    UINT64 val;

    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!text || WindowsIsStringEmpty( text )) return S_OK;

    clean_numeric_input( WindowsGetStringRawBuffer( text, NULL ), cleaned, ARRAY_SIZE(cleaned), impl->kind, &had_pct, &had_pm );
    if (!cleaned[0] || cleaned[0] == '-') return S_OK;

    errno = 0;
    val = wcstoull( cleaned, &end, 10 );
    if (errno == ERANGE || !end || *end != 0) return S_OK;
    return ref_uint64_create( val, result );
}

static HRESULT WINAPI np_ParseDouble( INumberParser *iface, HSTRING text, IReference_DOUBLE **result )
{
    struct num_formatter *impl = impl_from_INumberParser( iface );
    WCHAR cleaned[128], *end = NULL;
    BOOL had_pct, had_pm;
    DOUBLE val;

    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!text || WindowsIsStringEmpty( text )) return S_OK;

    clean_numeric_input( WindowsGetStringRawBuffer( text, NULL ), cleaned, ARRAY_SIZE(cleaned), impl->kind, &had_pct, &had_pm );
    if (!cleaned[0]) return S_OK;

    errno = 0;
    val = wcstod( cleaned, &end );
    if (errno == ERANGE || !end || *end != 0) return S_OK;
    if (impl->kind == NUMFMT_PERCENT && had_pct) val /= 100.0;
    else if (impl->kind == NUMFMT_PERMILLE && had_pm) val /= 1000.0;
    return ref_double_create( val, result );
}

static const INumberParserVtbl np_vtbl =
{
    np_QueryInterface, np_AddRef, np_Release,
    np_GetIids, np_GetRuntimeClassName, np_GetTrustLevel,
    np_ParseInt, np_ParseUInt, np_ParseDouble,
};

DEFINE_IINSPECTABLE( sig, ISignificantDigitsOption, struct num_formatter, INumberFormatter_iface )
static HRESULT WINAPI sig_get_SignificantDigits( ISignificantDigitsOption *i, INT32 *v ) { if (!v) return E_INVALIDARG; *v = impl_from_ISignificantDigitsOption( i )->significant_digits; return S_OK; }
static HRESULT WINAPI sig_put_SignificantDigits( ISignificantDigitsOption *i, INT32 v ) { if (v < 0) return E_INVALIDARG; impl_from_ISignificantDigitsOption( i )->significant_digits = v; return S_OK; }
static const ISignificantDigitsOptionVtbl sig_vtbl =
{
    sig_QueryInterface, sig_AddRef, sig_Release, sig_GetIids, sig_GetRuntimeClassName, sig_GetTrustLevel,
    sig_get_SignificantDigits, sig_put_SignificantDigits,
};

DEFINE_IINSPECTABLE( sz, ISignedZeroOption, struct num_formatter, INumberFormatter_iface )
static HRESULT WINAPI sz_get_IsZeroSigned( ISignedZeroOption *i, boolean *v ) { if (!v) return E_INVALIDARG; *v = impl_from_ISignedZeroOption( i )->is_zero_signed; return S_OK; }
static HRESULT WINAPI sz_put_IsZeroSigned( ISignedZeroOption *i, boolean v ) { impl_from_ISignedZeroOption( i )->is_zero_signed = v ? TRUE : FALSE; return S_OK; }
static const ISignedZeroOptionVtbl sz_vtbl =
{
    sz_QueryInterface, sz_AddRef, sz_Release, sz_GetIids, sz_GetRuntimeClassName, sz_GetTrustLevel,
    sz_get_IsZeroSigned, sz_put_IsZeroSigned,
};

DEFINE_IINSPECTABLE( rnd, INumberRounderOption, struct num_formatter, INumberFormatter_iface )
static HRESULT WINAPI rnd_get_NumberRounder( INumberRounderOption *i, INumberRounder **v )
{
    struct num_formatter *impl = impl_from_INumberRounderOption( i );
    if (!v) return E_INVALIDARG;
    *v = impl->rounder;
    if (*v) INumberRounder_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI rnd_put_NumberRounder( INumberRounderOption *i, INumberRounder *v )
{
    struct num_formatter *impl = impl_from_INumberRounderOption( i );
    if (v) INumberRounder_AddRef( v );
    if (impl->rounder) INumberRounder_Release( impl->rounder );
    impl->rounder = v;
    return S_OK;
}
static const INumberRounderOptionVtbl rnd_vtbl =
{
    rnd_QueryInterface, rnd_AddRef, rnd_Release, rnd_GetIids, rnd_GetRuntimeClassName, rnd_GetTrustLevel,
    rnd_get_NumberRounder, rnd_put_NumberRounder,
};

DEFINE_IINSPECTABLE( cf1, ICurrencyFormatter, struct num_formatter, INumberFormatter_iface )
static HRESULT WINAPI cf1_get_Currency( ICurrencyFormatter *i, HSTRING *v )
{
    struct num_formatter *impl = impl_from_ICurrencyFormatter( i );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->currency_code, wcslen( impl->currency_code ), v );
}
static HRESULT WINAPI cf1_put_Currency( ICurrencyFormatter *i, HSTRING v )
{
    const WCHAR *s;
    if (!v || WindowsIsStringEmpty( v )) return E_INVALIDARG;
    s = WindowsGetStringRawBuffer( v, NULL );
    if (wcslen( s ) != 3) return E_INVALIDARG;
    lstrcpynW( impl_from_ICurrencyFormatter( i )->currency_code, s, 8 );
    return S_OK;
}
static const ICurrencyFormatterVtbl cf1_vtbl =
{
    cf1_QueryInterface, cf1_AddRef, cf1_Release, cf1_GetIids, cf1_GetRuntimeClassName, cf1_GetTrustLevel,
    cf1_get_Currency, cf1_put_Currency,
};

DEFINE_IINSPECTABLE( cf2, ICurrencyFormatter2, struct num_formatter, INumberFormatter_iface )
static HRESULT WINAPI cf2_get_Mode( ICurrencyFormatter2 *i, enum CurrencyFormatterMode *v ) { if (!v) return E_INVALIDARG; *v = impl_from_ICurrencyFormatter2( i )->currency_mode; return S_OK; }
static HRESULT WINAPI cf2_put_Mode( ICurrencyFormatter2 *i, enum CurrencyFormatterMode v ) { impl_from_ICurrencyFormatter2( i )->currency_mode = v; return S_OK; }
static HRESULT WINAPI cf2_ApplyRoundingForCurrency( ICurrencyFormatter2 *i, enum RoundingAlgorithm alg ) { return S_OK; }
static const ICurrencyFormatter2Vtbl cf2_vtbl =
{
    cf2_QueryInterface, cf2_AddRef, cf2_Release, cf2_GetIids, cf2_GetRuntimeClassName, cf2_GetTrustLevel,
    cf2_get_Mode, cf2_put_Mode, cf2_ApplyRoundingForCurrency,
};

static HRESULT create_num_formatter( enum numfmt_kind kind, const WCHAR *currency_code,
                                     IIterable_HSTRING *langs, const WCHAR *geo, void **out )
{
    struct num_formatter *impl;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], geo_buf[16];

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (kind == NUMFMT_CURRENCY && (!currency_code || wcslen( currency_code ) != 3))
        return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->INumberFormatter_iface.lpVtbl = &nf_vtbl;
    impl->INumberFormatter2_iface.lpVtbl = &nf2_vtbl;
    impl->INumberFormatterOptions_iface.lpVtbl = &nfo_vtbl;
    impl->INumberParser_iface.lpVtbl = &np_vtbl;
    impl->ISignificantDigitsOption_iface.lpVtbl = &sig_vtbl;
    impl->ISignedZeroOption_iface.lpVtbl = &sz_vtbl;
    impl->INumberRounderOption_iface.lpVtbl = &rnd_vtbl;
    impl->ICurrencyFormatter_iface.lpVtbl = &cf1_vtbl;
    impl->ICurrencyFormatter2_iface.lpVtbl = &cf2_vtbl;
    impl->ref = 1;
    impl->kind = kind;
    impl->integer_digits = 1;
    impl->fraction_digits = (kind == NUMFMT_CURRENCY) ? 2 : 0;
    impl->is_grouped = (kind == NUMFMT_CURRENCY) ? TRUE : FALSE;
    lstrcpynW( impl->numeral_system, L"Latn", ARRAY_SIZE(impl->numeral_system) );
    if (currency_code) lstrcpynW( impl->currency_code, currency_code, ARRAY_SIZE(impl->currency_code) );

    if (geo && geo[0])
        lstrcpynW( impl->geo, geo, ARRAY_SIZE(impl->geo) );
    else if (GetUserDefaultGeoName( geo_buf, ARRAY_SIZE(geo_buf) ))
        lstrcpynW( impl->geo, geo_buf, ARRAY_SIZE(impl->geo) );
    else
        lstrcpynW( impl->geo, L"US", ARRAY_SIZE(impl->geo) );

    if (langs)
    {
        IIterator_HSTRING *it = NULL;
        if (SUCCEEDED( IIterable_HSTRING_First( langs, &it ) ) && it)
        {
            UINT32 cap = 4;
            boolean has = FALSE;
            impl->languages = calloc( cap, sizeof(HSTRING) );
            while (impl->languages && SUCCEEDED( IIterator_HSTRING_get_HasCurrent( it, &has ) ) && has)
            {
                HSTRING cur = NULL;
                if (SUCCEEDED( IIterator_HSTRING_get_Current( it, &cur ) ) && cur)
                {
                    if (impl->lang_count == cap)
                    {
                        HSTRING *g = realloc( impl->languages, cap * 2 * sizeof(HSTRING) );
                        if (!g) { WindowsDeleteString( cur ); break; }
                        impl->languages = g;
                        cap *= 2;
                    }
                    impl->languages[impl->lang_count++] = cur;
                }
                if (FAILED( IIterator_HSTRING_MoveNext( it, &has ) ) || !has) break;
            }
            IIterator_HSTRING_Release( it );
        }
    }

    if (impl->lang_count > 0)
        lstrcpynW( impl->resolved_lang, WindowsGetStringRawBuffer( impl->languages[0], NULL ), ARRAY_SIZE(impl->resolved_lang) );
    else
    {
        if (!GetUserDefaultLocaleName( locale, ARRAY_SIZE(locale) ))
            lstrcpynW( locale, L"en-US", ARRAY_SIZE(locale) );
        lstrcpynW( impl->resolved_lang, locale, ARRAY_SIZE(impl->resolved_lang) );
        free( impl->languages );
        impl->languages = calloc( 1, sizeof(HSTRING) );
        if (impl->languages && SUCCEEDED( WindowsCreateString( locale, wcslen( locale ), &impl->languages[0] ) ))
            impl->lang_count = 1;
    }

    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->INumberFormatter_iface, &impl->ftm );
    TRACE( "created number formatter kind=%d lang=%s\n", kind, debugstr_w( impl->resolved_lang ) );
    *out = (kind == NUMFMT_CURRENCY) ? (void *)&impl->ICurrencyFormatter_iface : (void *)&impl->INumberFormatter_iface;
    return S_OK;
}

/* Factories for DecimalFormatter, PercentFormatter, PermilleFormatter, CurrencyFormatter */

#define DEFINE_STD_NUMFMT_FACTORY(pfx, iface_t, method_name, kind_val) \
    struct pfx##_factory { IActivationFactory IActivationFactory_iface; iface_t factory_iface; LONG ref; }; \
    static inline struct pfx##_factory *pfx##_from_AF( IActivationFactory *i ) { \
        return CONTAINING_RECORD( i, struct pfx##_factory, IActivationFactory_iface ); \
    } \
    static HRESULT WINAPI pfx##_af_QI( IActivationFactory *i, REFIID iid, void **o ) { \
        struct pfx##_factory *impl = pfx##_from_AF( i ); \
        if (!o) return E_POINTER; \
        if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || \
            IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory )) \
        { *o = &impl->IActivationFactory_iface; IInspectable_AddRef( *o ); return S_OK; } \
        if (IsEqualGUID( iid, &IID_##iface_t )) \
        { *o = &impl->factory_iface; IInspectable_AddRef( *o ); return S_OK; } \
        *o = NULL; return E_NOINTERFACE; \
    } \
    static ULONG WINAPI pfx##_af_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &pfx##_from_AF( i )->ref ); } \
    static ULONG WINAPI pfx##_af_Release( IActivationFactory *i ) { return InterlockedDecrement( &pfx##_from_AF( i )->ref ); } \
    static HRESULT WINAPI pfx##_af_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { \
        const IID list[] = { IID_IActivationFactory, IID_##iface_t }; \
        return glob_alloc_iids( list, 2, c, id ); \
    } \
    static HRESULT WINAPI pfx##_af_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; } \
    static HRESULT WINAPI pfx##_af_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; } \
    static HRESULT WINAPI pfx##_af_Activate( IActivationFactory *i, IInspectable **o ) { \
        return create_num_formatter( kind_val, NULL, NULL, NULL, (void **)o ); \
    } \
    static const IActivationFactoryVtbl pfx##_af_vtbl = { \
        pfx##_af_QI, pfx##_af_AddRef, pfx##_af_Release, \
        pfx##_af_GetIids, pfx##_af_GetRCN, pfx##_af_GetTL, pfx##_af_Activate \
    }; \
    DEFINE_IINSPECTABLE_( pfx##_f, iface_t, struct pfx##_factory, pfx##_from_f, factory_iface, &impl->IActivationFactory_iface ) \
    static HRESULT WINAPI pfx##_f_##method_name( iface_t *i, IIterable_HSTRING *langs, HSTRING geo, INumberFormatter **r ) { \
        return create_num_formatter( kind_val, NULL, langs, geo ? WindowsGetStringRawBuffer( geo, NULL ) : NULL, (void **)r ); \
    } \
    static const iface_t##Vtbl pfx##_f_vtbl = { \
        pfx##_f_QueryInterface, pfx##_f_AddRef, pfx##_f_Release, \
        pfx##_f_GetIids, pfx##_f_GetRuntimeClassName, pfx##_f_GetTrustLevel, \
        pfx##_f_##method_name \
    }; \
    static struct pfx##_factory pfx##_obj = { { &pfx##_af_vtbl }, { &pfx##_f_vtbl }, 1 }; \
    IActivationFactory *pfx##_formatter_factory = &pfx##_obj.IActivationFactory_iface;

DEFINE_STD_NUMFMT_FACTORY( decimal, IDecimalFormatterFactory, CreateDecimalFormatter, NUMFMT_DECIMAL )
DEFINE_STD_NUMFMT_FACTORY( percent, IPercentFormatterFactory, CreatePercentFormatter, NUMFMT_PERCENT )
DEFINE_STD_NUMFMT_FACTORY( permille, IPermilleFormatterFactory, CreatePermilleFormatter, NUMFMT_PERMILLE )

/* CurrencyFormatter factory */
struct curr_fmt_factory
{
    IActivationFactory IActivationFactory_iface;
    ICurrencyFormatterFactory ICurrencyFormatterFactory_iface;
    LONG ref;
};

static inline struct curr_fmt_factory *currff_from_AF( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct curr_fmt_factory, IActivationFactory_iface );
}

static HRESULT WINAPI currff_QI( IActivationFactory *i, REFIID iid, void **o )
{
    struct curr_fmt_factory *impl = currff_from_AF( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; IInspectable_AddRef( *o ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICurrencyFormatterFactory ))
    { *o = &impl->ICurrencyFormatterFactory_iface; IInspectable_AddRef( *o ); return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI currff_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &currff_from_AF( i )->ref ); }
static ULONG WINAPI currff_Release( IActivationFactory *i ) { return InterlockedDecrement( &currff_from_AF( i )->ref ); }
static HRESULT WINAPI currff_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_ICurrencyFormatterFactory };
    return glob_alloc_iids( list, 2, c, id );
}
static HRESULT WINAPI currff_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI currff_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI currff_Activate( IActivationFactory *i, IInspectable **o ) { if (o) *o = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl currff_af_vtbl =
{
    currff_QI, currff_AddRef, currff_Release, currff_GetIids, currff_GetRCN, currff_GetTL, currff_Activate,
};

DEFINE_IINSPECTABLE( currff_f, ICurrencyFormatterFactory, struct curr_fmt_factory, IActivationFactory_iface )

static HRESULT WINAPI currff_f_CreateCurrencyFormatterCode( ICurrencyFormatterFactory *i, HSTRING code, ICurrencyFormatter **r )
{
    return create_num_formatter( NUMFMT_CURRENCY, code ? WindowsGetStringRawBuffer( code, NULL ) : NULL, NULL, NULL, (void **)r );
}

static HRESULT WINAPI currff_f_CreateCurrencyFormatterCodeContext( ICurrencyFormatterFactory *i, HSTRING code,
                                                                   IIterable_HSTRING *langs, HSTRING geo,
                                                                   ICurrencyFormatter **r )
{
    return create_num_formatter( NUMFMT_CURRENCY, code ? WindowsGetStringRawBuffer( code, NULL ) : NULL,
                                 langs, geo ? WindowsGetStringRawBuffer( geo, NULL ) : NULL, (void **)r );
}

static const ICurrencyFormatterFactoryVtbl currff_f_vtbl =
{
    currff_f_QueryInterface, currff_f_AddRef, currff_f_Release,
    currff_f_GetIids, currff_f_GetRuntimeClassName, currff_f_GetTrustLevel,
    currff_f_CreateCurrencyFormatterCode,
    currff_f_CreateCurrencyFormatterCodeContext,
};

static struct curr_fmt_factory currff_obj =
{
    { &currff_af_vtbl }, { &currff_f_vtbl }, 1,
};
IActivationFactory *currency_formatter_factory = &currff_obj.IActivationFactory_iface;
