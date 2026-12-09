/* WinRT Windows.Globalization.Calendar implementation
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

WINE_DEFAULT_DEBUG_CHANNEL(locale);

#define TICKS_PER_SECOND  10000000LL
#define TICKS_PER_MINUTE  (60LL * TICKS_PER_SECOND)
#define TICKS_PER_HOUR    (60LL * TICKS_PER_MINUTE)
#define TICKS_PER_DAY     (24LL * TICKS_PER_HOUR)
#define MIN_WINRT_TICKS   0LL
#define MAX_WINRT_TICKS   2650467743999999999LL /* 9999-12-31T23:59:59.9999999Z */

struct calendar_impl
{
    ICalendar ICalendar_iface;
    ITimeZoneOnCalendar ITimeZoneOnCalendar_iface;
    IUnknown *ftm;
    LONG ref;

    INT64 utc_ticks;
    BOOL use_utc;
    LONG tz_bias_min; /* minutes west of UTC, matching TIME_ZONE_INFORMATION.Bias */
    WCHAR tz_id[128];
    WCHAR calendar_system[64];
    WCHAR clock[32];
    WCHAR numeral_system[32];
    WCHAR resolved_lang[LOCALE_NAME_MAX_LENGTH];
    HSTRING *languages;
    UINT32 lang_count;
};

static inline struct calendar_impl *impl_from_ICalendar( ICalendar *iface )
{
    return CONTAINING_RECORD( iface, struct calendar_impl, ICalendar_iface );
}

static BOOL is_leap_year( INT32 y )
{
    return (y % 4 == 0) && (y % 100 != 0 || y % 400 == 0);
}

static INT32 days_in_month( INT32 y, INT32 m )
{
    static const INT32 d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m < 1 || m > 12) return 30;
    if (m == 2 && is_leap_year( y )) return 29;
    return d[m - 1];
}

static void cal_get_local_st( const struct calendar_impl *c, SYSTEMTIME *st, INT32 *sub_ns )
{
    INT64 local_ticks = c->utc_ticks - (INT64)c->tz_bias_min * TICKS_PER_MINUTE;
    FILETIME ft;

    if (local_ticks < MIN_WINRT_TICKS) local_ticks = MIN_WINRT_TICKS;
    if (local_ticks > MAX_WINRT_TICKS) local_ticks = MAX_WINRT_TICKS;

    ft.dwLowDateTime = (DWORD)(local_ticks & 0xFFFFFFFFULL);
    ft.dwHighDateTime = (DWORD)((UINT64)local_ticks >> 32);
    FileTimeToSystemTime( &ft, st );
    if (sub_ns) *sub_ns = (INT32)((local_ticks % TICKS_PER_SECOND) * 100LL);
}

static HRESULT cal_set_local_st( struct calendar_impl *c, const SYSTEMTIME *st, INT32 ns )
{
    FILETIME ft;
    INT64 local_ticks, utc_ticks;
    SYSTEMTIME adj = *st;

    adj.wMilliseconds = 0;
    if (!SystemTimeToFileTime( &adj, &ft ))
        return E_INVALIDARG;

    local_ticks = (INT64)(((UINT64)ft.dwHighDateTime << 32) | ft.dwLowDateTime);
    local_ticks += (INT64)(ns / 100);
    utc_ticks = local_ticks + (INT64)c->tz_bias_min * TICKS_PER_MINUTE;
    if (utc_ticks < MIN_WINRT_TICKS || utc_ticks > MAX_WINRT_TICKS)
        return E_INVALIDARG;

    c->utc_ticks = utc_ticks;
    return S_OK;
}

static void cal_apply_tz( struct calendar_impl *c, const WCHAR *tz_id )
{
    DYNAMIC_TIME_ZONE_INFORMATION dtzi;

    if (!tz_id || !tz_id[0] || !wcsicmp( tz_id, L"UTC" ) ||
        !wcsicmp( tz_id, L"Etc/UTC" ) || !wcsicmp( tz_id, L"Etc/GMT" ) ||
        !wcsicmp( tz_id, L"GMT" ))
    {
        lstrcpynW( c->tz_id, tz_id && tz_id[0] ? tz_id : L"UTC", ARRAY_SIZE(c->tz_id) );
        c->use_utc = TRUE;
        c->tz_bias_min = 0;
        return;
    }

    /* Check current system timezone first */
    if (GetDynamicTimeZoneInformation( &dtzi ) != TIME_ZONE_ID_INVALID)
    {
        if (!wcsicmp( tz_id, dtzi.TimeZoneKeyName ) || !wcsicmp( tz_id, dtzi.StandardName ))
        {
            lstrcpynW( c->tz_id, tz_id, ARRAY_SIZE(c->tz_id) );
            c->use_utc = FALSE;
            c->tz_bias_min = dtzi.Bias;
            return;
        }
    }

    /* Default fallback: accept requested timezone ID with UTC bias */
    lstrcpynW( c->tz_id, tz_id, ARRAY_SIZE(c->tz_id) );
    c->use_utc = FALSE;
    c->tz_bias_min = 0;
}

static HRESULT cal_format_int_padded( INT32 val, INT32 min_digits, HSTRING *out )
{
    WCHAR buf[32];
    if (!out) return E_INVALIDARG;
    if (min_digits < 1) min_digits = 1;
    if (min_digits > 16) min_digits = 16;
    swprintf( buf, ARRAY_SIZE(buf), L"%0*d", min_digits, val );
    return WindowsCreateString( buf, wcslen( buf ), out );
}

static HRESULT create_calendar_obj( IIterable_HSTRING *langs, const WCHAR *cal_sys,
                                    const WCHAR *clock_str, const WCHAR *tz_id,
                                    ICalendar **out );

static HRESULT WINAPI calendar_QueryInterface( ICalendar *iface, REFIID iid, void **out )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ICalendar ))
    {
        *out = &impl->ICalendar_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ITimeZoneOnCalendar ))
    {
        *out = &impl->ITimeZoneOnCalendar_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI calendar_AddRef( ICalendar *iface )
{
    return InterlockedIncrement( &impl_from_ICalendar( iface )->ref );
}

static ULONG WINAPI calendar_Release( ICalendar *iface )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->lang_count; i++)
            WindowsDeleteString( impl->languages[i] );
        free( impl->languages );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI calendar_GetIids( ICalendar *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_ICalendar, IID_ITimeZoneOnCalendar };
    return glob_alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI calendar_GetRuntimeClassName( ICalendar *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Globalization.Calendar";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI calendar_GetTrustLevel( ICalendar *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI calendar_Clone( ICalendar *iface, ICalendar **value )
{
    struct calendar_impl *src = impl_from_ICalendar( iface );
    struct calendar_impl *dst;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!(dst = calloc( 1, sizeof(*dst) ))) return E_OUTOFMEMORY;

    *dst = *src;
    dst->ftm = NULL;
    dst->ref = 1;
    dst->languages = NULL;
    dst->lang_count = 0;
    if (src->lang_count > 0)
    {
        dst->languages = calloc( src->lang_count, sizeof(HSTRING) );
        if (!dst->languages) { free( dst ); return E_OUTOFMEMORY; }
        for (i = 0; i < src->lang_count; i++)
        {
            if (FAILED( WindowsDuplicateString( src->languages[i], &dst->languages[i] ) ))
            {
                dst->lang_count = i;
                ICalendar_Release( &dst->ICalendar_iface );
                return E_OUTOFMEMORY;
            }
        }
        dst->lang_count = src->lang_count;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&dst->ICalendar_iface, &dst->ftm );

    *value = &dst->ICalendar_iface;
    return S_OK;
}

static HRESULT WINAPI calendar_SetToMin( ICalendar *iface )
{
    impl_from_ICalendar( iface )->utc_ticks = MIN_WINRT_TICKS;
    return S_OK;
}

static HRESULT WINAPI calendar_SetToMax( ICalendar *iface )
{
    impl_from_ICalendar( iface )->utc_ticks = MAX_WINRT_TICKS;
    return S_OK;
}

static HRESULT WINAPI calendar_get_Languages( ICalendar *iface, IVectorView_HSTRING **value )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    HSTRING *copy;
    UINT32 i;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->lang_count == 0)
        return hstring_vector_create( NULL, 0, value );

    copy = calloc( impl->lang_count, sizeof(HSTRING) );
    if (!copy) return E_OUTOFMEMORY;
    for (i = 0; i < impl->lang_count; i++)
        WindowsDuplicateString( impl->languages[i], &copy[i] );

    hr = hstring_vector_create( copy, impl->lang_count, value );
    if (FAILED(hr))
        for (i = 0; i < impl->lang_count; i++) WindowsDeleteString( copy[i] );
    free( copy );
    return hr;
}

static HRESULT WINAPI calendar_get_NumeralSystem( ICalendar *iface, HSTRING *value )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->numeral_system, wcslen( impl->numeral_system ), value );
}

static HRESULT WINAPI calendar_put_NumeralSystem( ICalendar *iface, HSTRING value )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    if (!value || WindowsIsStringEmpty( value )) return E_INVALIDARG;
    lstrcpynW( impl->numeral_system, WindowsGetStringRawBuffer( value, NULL ), ARRAY_SIZE(impl->numeral_system) );
    return S_OK;
}

static HRESULT WINAPI calendar_GetCalendarSystem( ICalendar *iface, HSTRING *value )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->calendar_system, wcslen( impl->calendar_system ), value );
}

static HRESULT WINAPI calendar_ChangeCalendarSystem( ICalendar *iface, HSTRING value )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    if (!value || WindowsIsStringEmpty( value )) return E_INVALIDARG;
    lstrcpynW( impl->calendar_system, WindowsGetStringRawBuffer( value, NULL ), ARRAY_SIZE(impl->calendar_system) );
    return S_OK;
}

static HRESULT WINAPI calendar_GetClock( ICalendar *iface, HSTRING *value )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->clock, wcslen( impl->clock ), value );
}

static HRESULT WINAPI calendar_ChangeClock( ICalendar *iface, HSTRING value )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    const WCHAR *s;
    if (!value || WindowsIsStringEmpty( value )) return E_INVALIDARG;
    s = WindowsGetStringRawBuffer( value, NULL );
    if (wcsicmp( s, L"12HourClock" ) && wcsicmp( s, L"24HourClock" )) return E_INVALIDARG;
    lstrcpynW( impl->clock, !wcsicmp( s, L"12HourClock" ) ? L"12HourClock" : L"24HourClock", ARRAY_SIZE(impl->clock) );
    return S_OK;
}

static HRESULT WINAPI calendar_GetDateTime( ICalendar *iface, DateTime *result )
{
    if (!result) return E_INVALIDARG;
    result->UniversalTime = impl_from_ICalendar( iface )->utc_ticks;
    return S_OK;
}

static HRESULT WINAPI calendar_SetDateTime( ICalendar *iface, DateTime value )
{
    if (value.UniversalTime < MIN_WINRT_TICKS || value.UniversalTime > MAX_WINRT_TICKS)
        return E_INVALIDARG;
    impl_from_ICalendar( iface )->utc_ticks = value.UniversalTime;
    return S_OK;
}

static HRESULT WINAPI calendar_SetToNow( ICalendar *iface )
{
    FILETIME ft;
    GetSystemTimeAsFileTime( &ft );
    impl_from_ICalendar( iface )->utc_ticks = (INT64)(((UINT64)ft.dwHighDateTime << 32) | ft.dwLowDateTime);
    return S_OK;
}

static HRESULT WINAPI calendar_get_FirstEra( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1; return S_OK; }
static HRESULT WINAPI calendar_get_LastEra( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1; return S_OK; }
static HRESULT WINAPI calendar_get_NumberOfEras( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1; return S_OK; }
static HRESULT WINAPI calendar_get_Era( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1; return S_OK; }
static HRESULT WINAPI calendar_put_Era( ICalendar *iface, INT32 v ) { return (v == 1) ? S_OK : E_INVALIDARG; }
static HRESULT WINAPI calendar_AddEras( ICalendar *iface, INT32 eras ) { return (eras == 0) ? S_OK : E_INVALIDARG; }
static HRESULT WINAPI calendar_EraAsFullString( ICalendar *iface, HSTRING *r ) { if (!r) return E_INVALIDARG; return WindowsCreateString( L"A.D.", 4, r ); }
static HRESULT WINAPI calendar_EraAsString( ICalendar *iface, INT32 ideal, HSTRING *r ) { return calendar_EraAsFullString( iface, r ); }

static HRESULT WINAPI calendar_get_FirstYearInThisEra( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1601; return S_OK; }
static HRESULT WINAPI calendar_get_LastYearInThisEra( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 9999; return S_OK; }
static HRESULT WINAPI calendar_get_NumberOfYearsInThisEra( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 9999 - 1601 + 1; return S_OK; }

static HRESULT WINAPI calendar_get_Year( ICalendar *iface, INT32 *v )
{
    SYSTEMTIME st;
    if (!v) return E_INVALIDARG;
    cal_get_local_st( impl_from_ICalendar( iface ), &st, NULL );
    *v = st.wYear;
    return S_OK;
}

static HRESULT WINAPI calendar_put_Year( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns, dim;
    if (v < 1601 || v > 9999) return E_INVALIDARG;
    cal_get_local_st( impl, &st, &ns );
    st.wYear = (WORD)v;
    dim = days_in_month( st.wYear, st.wMonth );
    if (st.wDay > dim) st.wDay = (WORD)dim;
    return cal_set_local_st( impl, &st, ns );
}

static HRESULT WINAPI calendar_AddYears( ICalendar *iface, INT32 years )
{
    SYSTEMTIME st;
    INT32 ns, dim;
    INT64 ny;
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    cal_get_local_st( impl, &st, &ns );
    ny = (INT64)st.wYear + (INT64)years;
    if (ny < 1601 || ny > 9999) return E_INVALIDARG;
    st.wYear = (WORD)ny;
    dim = days_in_month( st.wYear, st.wMonth );
    if (st.wDay > dim) st.wDay = (WORD)dim;
    return cal_set_local_st( impl, &st, ns );
}

static HRESULT WINAPI calendar_YearAsString( ICalendar *iface, HSTRING *r )
{
    INT32 y;
    calendar_get_Year( iface, &y );
    return cal_format_int_padded( y, 1, r );
}

static HRESULT WINAPI calendar_YearAsTruncatedString( ICalendar *iface, INT32 rem, HSTRING *r )
{
    INT32 y, mod = 1, i;
    if (!r) return E_INVALIDARG;
    calendar_get_Year( iface, &y );
    if (rem <= 0 || rem >= 4) return cal_format_int_padded( y, 1, r );
    for (i = 0; i < rem; i++) mod *= 10;
    return cal_format_int_padded( y % mod, rem, r );
}

static HRESULT WINAPI calendar_YearAsPaddedString( ICalendar *iface, INT32 min_digits, HSTRING *r )
{
    INT32 y;
    calendar_get_Year( iface, &y );
    return cal_format_int_padded( y, min_digits, r );
}

static HRESULT WINAPI calendar_get_FirstMonthInThisYear( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1; return S_OK; }
static HRESULT WINAPI calendar_get_LastMonthInThisYear( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 12; return S_OK; }
static HRESULT WINAPI calendar_get_NumberOfMonthsInThisYear( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 12; return S_OK; }

static HRESULT WINAPI calendar_get_Month( ICalendar *iface, INT32 *v )
{
    SYSTEMTIME st;
    if (!v) return E_INVALIDARG;
    cal_get_local_st( impl_from_ICalendar( iface ), &st, NULL );
    *v = st.wMonth;
    return S_OK;
}

static HRESULT WINAPI calendar_put_Month( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns, dim;
    if (v < 1 || v > 12) return E_INVALIDARG;
    cal_get_local_st( impl, &st, &ns );
    st.wMonth = (WORD)v;
    dim = days_in_month( st.wYear, st.wMonth );
    if (st.wDay > dim) st.wDay = (WORD)dim;
    return cal_set_local_st( impl, &st, ns );
}

static HRESULT WINAPI calendar_AddMonths( ICalendar *iface, INT32 months )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns, dim;
    INT64 total, ny, nm;
    cal_get_local_st( impl, &st, &ns );
    total = ((INT64)st.wYear * 12 + ((INT64)st.wMonth - 1)) + (INT64)months;
    ny = total / 12;
    nm = total % 12;
    if (nm < 0) { nm += 12; ny--; }
    nm += 1;
    if (ny < 1601 || ny > 9999) return E_INVALIDARG;
    st.wYear = (WORD)ny;
    st.wMonth = (WORD)nm;
    dim = days_in_month( st.wYear, st.wMonth );
    if (st.wDay > dim) st.wDay = (WORD)dim;
    return cal_set_local_st( impl, &st, ns );
}

static HRESULT WINAPI calendar_MonthAsString( ICalendar *iface, INT32 ideal, HSTRING *r )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    WCHAR buf[64];
    const WCHAR *fmt = (ideal > 0 && ideal <= 3) ? L"MMM" : L"MMMM";
    if (!r) return E_INVALIDARG;
    cal_get_local_st( impl, &st, NULL );
    if (GetDateFormatEx( impl->resolved_lang, 0, &st, fmt, buf, ARRAY_SIZE(buf), NULL ) > 0)
        return WindowsCreateString( buf, wcslen( buf ), r );
    return cal_format_int_padded( st.wMonth, 1, r );
}

static HRESULT WINAPI calendar_MonthAsFullString( ICalendar *iface, HSTRING *r ) { return calendar_MonthAsString( iface, 0, r ); }
static HRESULT WINAPI calendar_MonthAsFullSoloString( ICalendar *iface, HSTRING *r ) { return calendar_MonthAsString( iface, 0, r ); }
static HRESULT WINAPI calendar_MonthAsSoloString( ICalendar *iface, INT32 ideal, HSTRING *r ) { return calendar_MonthAsString( iface, ideal, r ); }
static HRESULT WINAPI calendar_MonthAsNumericString( ICalendar *iface, HSTRING *r ) { INT32 m; calendar_get_Month( iface, &m ); return cal_format_int_padded( m, 1, r ); }
static HRESULT WINAPI calendar_MonthAsPaddedNumericString( ICalendar *iface, INT32 d, HSTRING *r ) { INT32 m; calendar_get_Month( iface, &m ); return cal_format_int_padded( m, d, r ); }

static HRESULT cal_add_ticks( struct calendar_impl *impl, INT64 delta )
{
    if (delta > 0)
    {
        if (delta > MAX_WINRT_TICKS - impl->utc_ticks) return E_INVALIDARG;
    }
    else if (delta < 0)
    {
        if (delta == INT64_MIN || (-delta) > impl->utc_ticks - MIN_WINRT_TICKS) return E_INVALIDARG;
    }
    impl->utc_ticks += delta;
    return S_OK;
}

static HRESULT cal_add_scaled_ticks( struct calendar_impl *impl, INT32 count, INT64 unit_ticks )
{
    INT64 max_count = MAX_WINRT_TICKS / unit_ticks;
    INT64 c = (INT64)count;
    if (c > max_count || c < -max_count) return E_INVALIDARG;
    return cal_add_ticks( impl, c * unit_ticks );
}

static HRESULT WINAPI calendar_AddWeeks( ICalendar *iface, INT32 w ) { return cal_add_scaled_ticks( impl_from_ICalendar( iface ), w, 7LL * TICKS_PER_DAY ); }
static HRESULT WINAPI calendar_get_FirstDayInThisMonth( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1; return S_OK; }

static HRESULT WINAPI calendar_get_LastDayInThisMonth( ICalendar *iface, INT32 *v )
{
    SYSTEMTIME st;
    if (!v) return E_INVALIDARG;
    cal_get_local_st( impl_from_ICalendar( iface ), &st, NULL );
    *v = days_in_month( st.wYear, st.wMonth );
    return S_OK;
}

static HRESULT WINAPI calendar_get_NumberOfDaysInThisMonth( ICalendar *iface, INT32 *v ) { return calendar_get_LastDayInThisMonth( iface, v ); }

static HRESULT WINAPI calendar_get_Day( ICalendar *iface, INT32 *v )
{
    SYSTEMTIME st;
    if (!v) return E_INVALIDARG;
    cal_get_local_st( impl_from_ICalendar( iface ), &st, NULL );
    *v = st.wDay;
    return S_OK;
}

static HRESULT WINAPI calendar_put_Day( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns;
    cal_get_local_st( impl, &st, &ns );
    if (v < 1 || v > days_in_month( st.wYear, st.wMonth )) return E_INVALIDARG;
    st.wDay = (WORD)v;
    return cal_set_local_st( impl, &st, ns );
}

static HRESULT WINAPI calendar_AddDays( ICalendar *iface, INT32 d ) { return cal_add_scaled_ticks( impl_from_ICalendar( iface ), d, TICKS_PER_DAY ); }
static HRESULT WINAPI calendar_DayAsString( ICalendar *iface, HSTRING *r ) { INT32 d; calendar_get_Day( iface, &d ); return cal_format_int_padded( d, 1, r ); }
static HRESULT WINAPI calendar_DayAsPaddedString( ICalendar *iface, INT32 m, HSTRING *r ) { INT32 d; calendar_get_Day( iface, &d ); return cal_format_int_padded( d, m, r ); }

static HRESULT WINAPI calendar_get_DayOfWeek( ICalendar *iface, enum DayOfWeek *v )
{
    SYSTEMTIME st;
    if (!v) return E_INVALIDARG;
    cal_get_local_st( impl_from_ICalendar( iface ), &st, NULL );
    *v = (enum DayOfWeek)st.wDayOfWeek; /* SYSTEMTIME: 0=Sunday..6=Saturday == WinRT DayOfWeek! */
    return S_OK;
}

static HRESULT WINAPI calendar_DayOfWeekAsString( ICalendar *iface, INT32 ideal, HSTRING *r )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    WCHAR buf[64];
    const WCHAR *fmt = (ideal > 0 && ideal <= 3) ? L"ddd" : L"dddd";
    if (!r) return E_INVALIDARG;
    cal_get_local_st( impl, &st, NULL );
    if (GetDateFormatEx( impl->resolved_lang, 0, &st, fmt, buf, ARRAY_SIZE(buf), NULL ) > 0)
        return WindowsCreateString( buf, wcslen( buf ), r );
    return cal_format_int_padded( st.wDayOfWeek, 1, r );
}

static HRESULT WINAPI calendar_DayOfWeekAsFullString( ICalendar *iface, HSTRING *r ) { return calendar_DayOfWeekAsString( iface, 0, r ); }
static HRESULT WINAPI calendar_DayOfWeekAsFullSoloString( ICalendar *iface, HSTRING *r ) { return calendar_DayOfWeekAsString( iface, 0, r ); }
static HRESULT WINAPI calendar_DayOfWeekAsSoloString( ICalendar *iface, INT32 ideal, HSTRING *r ) { return calendar_DayOfWeekAsString( iface, ideal, r ); }

static BOOL is_12hr( const struct calendar_impl *impl )
{
    return !wcsicmp( impl->clock, L"12HourClock" );
}

static HRESULT WINAPI calendar_get_FirstPeriodInThisDay( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 1; return S_OK; }
static HRESULT WINAPI calendar_get_LastPeriodInThisDay( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = is_12hr( impl_from_ICalendar( iface ) ) ? 2 : 1; return S_OK; }
static HRESULT WINAPI calendar_get_NumberOfPeriodsInThisDay( ICalendar *iface, INT32 *v ) { return calendar_get_LastPeriodInThisDay( iface, v ); }

static HRESULT WINAPI calendar_get_Period( ICalendar *iface, INT32 *v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    if (!v) return E_INVALIDARG;
    if (!is_12hr( impl )) { *v = 1; return S_OK; }
    cal_get_local_st( impl, &st, NULL );
    *v = (st.wHour >= 12) ? 2 : 1;
    return S_OK;
}

static HRESULT WINAPI calendar_put_Period( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns;
    if (!is_12hr( impl )) return (v == 1) ? S_OK : E_INVALIDARG;
    if (v != 1 && v != 2) return E_INVALIDARG;
    cal_get_local_st( impl, &st, &ns );
    if (v == 1 && st.wHour >= 12) st.wHour -= 12;
    else if (v == 2 && st.wHour < 12) st.wHour += 12;
    return cal_set_local_st( impl, &st, ns );
}

static HRESULT WINAPI calendar_AddPeriods( ICalendar *iface, INT32 p )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    return cal_add_scaled_ticks( impl, p, (is_12hr( impl ) ? 12LL : 24LL) * TICKS_PER_HOUR );
}

static HRESULT WINAPI calendar_PeriodAsString( ICalendar *iface, INT32 ideal, HSTRING *r )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    if (!r) return E_INVALIDARG;
    if (!is_12hr( impl )) return WindowsCreateString( L"", 0, r );
    cal_get_local_st( impl, &st, NULL );
    return WindowsCreateString( st.wHour >= 12 ? L"PM" : L"AM", 2, r );
}

static HRESULT WINAPI calendar_PeriodAsFullString( ICalendar *iface, HSTRING *r ) { return calendar_PeriodAsString( iface, 0, r ); }

static HRESULT WINAPI calendar_get_FirstHourInThisPeriod( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = is_12hr( impl_from_ICalendar( iface ) ) ? 12 : 0; return S_OK; }
static HRESULT WINAPI calendar_get_LastHourInThisPeriod( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = is_12hr( impl_from_ICalendar( iface ) ) ? 11 : 23; return S_OK; }
static HRESULT WINAPI calendar_get_NumberOfHoursInThisPeriod( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = is_12hr( impl_from_ICalendar( iface ) ) ? 12 : 24; return S_OK; }

static HRESULT WINAPI calendar_get_Hour( ICalendar *iface, INT32 *v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    if (!v) return E_INVALIDARG;
    cal_get_local_st( impl, &st, NULL );
    if (is_12hr( impl ))
    {
        INT32 h = st.wHour % 12;
        *v = (h == 0) ? 12 : h;
    }
    else
        *v = st.wHour;
    return S_OK;
}

static HRESULT WINAPI calendar_put_Hour( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns;
    cal_get_local_st( impl, &st, &ns );
    if (is_12hr( impl ))
    {
        BOOL pm = st.wHour >= 12;
        if (v < 1 || v > 12) return E_INVALIDARG;
        st.wHour = (WORD)((v % 12) + (pm ? 12 : 0));
    }
    else
    {
        if (v < 0 || v > 23) return E_INVALIDARG;
        st.wHour = (WORD)v;
    }
    return cal_set_local_st( impl, &st, ns );
}

static HRESULT WINAPI calendar_AddHours( ICalendar *iface, INT32 h ) { return cal_add_scaled_ticks( impl_from_ICalendar( iface ), h, TICKS_PER_HOUR ); }
static HRESULT WINAPI calendar_HourAsString( ICalendar *iface, HSTRING *r ) { INT32 h; calendar_get_Hour( iface, &h ); return cal_format_int_padded( h, 1, r ); }
static HRESULT WINAPI calendar_HourAsPaddedString( ICalendar *iface, INT32 m, HSTRING *r ) { INT32 h; calendar_get_Hour( iface, &h ); return cal_format_int_padded( h, m, r ); }

static HRESULT WINAPI calendar_get_Minute( ICalendar *iface, INT32 *v ) { SYSTEMTIME st; if (!v) return E_INVALIDARG; cal_get_local_st( impl_from_ICalendar( iface ), &st, NULL ); *v = st.wMinute; return S_OK; }
static HRESULT WINAPI calendar_put_Minute( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns;
    if (v < 0 || v > 59) return E_INVALIDARG;
    cal_get_local_st( impl, &st, &ns );
    st.wMinute = (WORD)v;
    return cal_set_local_st( impl, &st, ns );
}
static HRESULT WINAPI calendar_AddMinutes( ICalendar *iface, INT32 m ) { return cal_add_scaled_ticks( impl_from_ICalendar( iface ), m, TICKS_PER_MINUTE ); }
static HRESULT WINAPI calendar_MinuteAsString( ICalendar *iface, HSTRING *r ) { INT32 m; calendar_get_Minute( iface, &m ); return cal_format_int_padded( m, 1, r ); }
static HRESULT WINAPI calendar_MinuteAsPaddedString( ICalendar *iface, INT32 d, HSTRING *r ) { INT32 m; calendar_get_Minute( iface, &m ); return cal_format_int_padded( m, d, r ); }

static HRESULT WINAPI calendar_get_Second( ICalendar *iface, INT32 *v ) { SYSTEMTIME st; if (!v) return E_INVALIDARG; cal_get_local_st( impl_from_ICalendar( iface ), &st, NULL ); *v = st.wSecond; return S_OK; }
static HRESULT WINAPI calendar_put_Second( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    INT32 ns;
    if (v < 0 || v > 59) return E_INVALIDARG;
    cal_get_local_st( impl, &st, &ns );
    st.wSecond = (WORD)v;
    return cal_set_local_st( impl, &st, ns );
}
static HRESULT WINAPI calendar_AddSeconds( ICalendar *iface, INT32 s ) { return cal_add_scaled_ticks( impl_from_ICalendar( iface ), s, TICKS_PER_SECOND ); }
static HRESULT WINAPI calendar_SecondAsString( ICalendar *iface, HSTRING *r ) { INT32 s; calendar_get_Second( iface, &s ); return cal_format_int_padded( s, 1, r ); }
static HRESULT WINAPI calendar_SecondAsPaddedString( ICalendar *iface, INT32 d, HSTRING *r ) { INT32 s; calendar_get_Second( iface, &s ); return cal_format_int_padded( s, d, r ); }

static HRESULT WINAPI calendar_get_Nanosecond( ICalendar *iface, INT32 *v )
{
    SYSTEMTIME st;
    INT32 ns;
    if (!v) return E_INVALIDARG;
    cal_get_local_st( impl_from_ICalendar( iface ), &st, &ns );
    *v = ns;
    return S_OK;
}

static HRESULT WINAPI calendar_put_Nanosecond( ICalendar *iface, INT32 v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    SYSTEMTIME st;
    if (v < 0 || v > 999999999) return E_INVALIDARG;
    cal_get_local_st( impl, &st, NULL );
    return cal_set_local_st( impl, &st, v );
}

static HRESULT WINAPI calendar_AddNanoseconds( ICalendar *iface, INT32 ns ) { return cal_add_ticks( impl_from_ICalendar( iface ), (INT64)(ns / 100) ); }
static HRESULT WINAPI calendar_NanosecondAsString( ICalendar *iface, HSTRING *r ) { INT32 ns; calendar_get_Nanosecond( iface, &ns ); return cal_format_int_padded( ns, 1, r ); }
static HRESULT WINAPI calendar_NanosecondAsPaddedString( ICalendar *iface, INT32 d, HSTRING *r ) { INT32 ns; calendar_get_Nanosecond( iface, &ns ); return cal_format_int_padded( ns, d, r ); }

static HRESULT WINAPI calendar_Compare( ICalendar *iface, ICalendar *other, INT32 *result )
{
    DateTime other_dt;
    HRESULT hr;
    if (!other || !result) return E_INVALIDARG;
    hr = ICalendar_GetDateTime( other, &other_dt );
    if (FAILED(hr)) return hr;
    return ICalendar_CompareDateTime( iface, other_dt, result );
}

static HRESULT WINAPI calendar_CompareDateTime( ICalendar *iface, DateTime other, INT32 *result )
{
    INT64 self = impl_from_ICalendar( iface )->utc_ticks;
    if (!result) return E_INVALIDARG;
    if (self < other.UniversalTime) *result = -1;
    else if (self > other.UniversalTime) *result = 1;
    else *result = 0;
    return S_OK;
}

static HRESULT WINAPI calendar_CopyTo( ICalendar *iface, ICalendar *other )
{
    DateTime dt;
    if (!other) return E_INVALIDARG;
    dt.UniversalTime = impl_from_ICalendar( iface )->utc_ticks;
    return ICalendar_SetDateTime( other, dt );
}

static HRESULT WINAPI calendar_get_FirstMinuteInThisHour( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 0; return S_OK; }
static HRESULT WINAPI calendar_get_LastMinuteInThisHour( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 59; return S_OK; }
static HRESULT WINAPI calendar_get_NumberOfMinutesInThisHour( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 60; return S_OK; }
static HRESULT WINAPI calendar_get_FirstSecondInThisMinute( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 0; return S_OK; }
static HRESULT WINAPI calendar_get_LastSecondInThisMinute( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 59; return S_OK; }
static HRESULT WINAPI calendar_get_NumberOfSecondsInThisMinute( ICalendar *iface, INT32 *v ) { if (!v) return E_INVALIDARG; *v = 60; return S_OK; }

static HRESULT WINAPI calendar_get_ResolvedLanguage( ICalendar *iface, HSTRING *v )
{
    struct calendar_impl *impl = impl_from_ICalendar( iface );
    if (!v) return E_INVALIDARG;
    return WindowsCreateString( impl->resolved_lang, wcslen( impl->resolved_lang ), v );
}

static HRESULT WINAPI calendar_get_IsDaylightSavingTime( ICalendar *iface, boolean *v )
{
    if (!v) return E_INVALIDARG;
    *v = FALSE;
    return S_OK;
}

static const struct ICalendarVtbl calendar_vtbl =
{
    calendar_QueryInterface,
    calendar_AddRef,
    calendar_Release,
    calendar_GetIids,
    calendar_GetRuntimeClassName,
    calendar_GetTrustLevel,
    calendar_Clone,
    calendar_SetToMin,
    calendar_SetToMax,
    calendar_get_Languages,
    calendar_get_NumeralSystem,
    calendar_put_NumeralSystem,
    calendar_GetCalendarSystem,
    calendar_ChangeCalendarSystem,
    calendar_GetClock,
    calendar_ChangeClock,
    calendar_GetDateTime,
    calendar_SetDateTime,
    calendar_SetToNow,
    calendar_get_FirstEra,
    calendar_get_LastEra,
    calendar_get_NumberOfEras,
    calendar_get_Era,
    calendar_put_Era,
    calendar_AddEras,
    calendar_EraAsFullString,
    calendar_EraAsString,
    calendar_get_FirstYearInThisEra,
    calendar_get_LastYearInThisEra,
    calendar_get_NumberOfYearsInThisEra,
    calendar_get_Year,
    calendar_put_Year,
    calendar_AddYears,
    calendar_YearAsString,
    calendar_YearAsTruncatedString,
    calendar_YearAsPaddedString,
    calendar_get_FirstMonthInThisYear,
    calendar_get_LastMonthInThisYear,
    calendar_get_NumberOfMonthsInThisYear,
    calendar_get_Month,
    calendar_put_Month,
    calendar_AddMonths,
    calendar_MonthAsFullString,
    calendar_MonthAsString,
    calendar_MonthAsFullSoloString,
    calendar_MonthAsSoloString,
    calendar_MonthAsNumericString,
    calendar_MonthAsPaddedNumericString,
    calendar_AddWeeks,
    calendar_get_FirstDayInThisMonth,
    calendar_get_LastDayInThisMonth,
    calendar_get_NumberOfDaysInThisMonth,
    calendar_get_Day,
    calendar_put_Day,
    calendar_AddDays,
    calendar_DayAsString,
    calendar_DayAsPaddedString,
    calendar_get_DayOfWeek,
    calendar_DayOfWeekAsFullString,
    calendar_DayOfWeekAsString,
    calendar_DayOfWeekAsFullSoloString,
    calendar_DayOfWeekAsSoloString,
    calendar_get_FirstPeriodInThisDay,
    calendar_get_LastPeriodInThisDay,
    calendar_get_NumberOfPeriodsInThisDay,
    calendar_get_Period,
    calendar_put_Period,
    calendar_AddPeriods,
    calendar_PeriodAsFullString,
    calendar_PeriodAsString,
    calendar_get_FirstHourInThisPeriod,
    calendar_get_LastHourInThisPeriod,
    calendar_get_NumberOfHoursInThisPeriod,
    calendar_get_Hour,
    calendar_put_Hour,
    calendar_AddHours,
    calendar_HourAsString,
    calendar_HourAsPaddedString,
    calendar_get_Minute,
    calendar_put_Minute,
    calendar_AddMinutes,
    calendar_MinuteAsString,
    calendar_MinuteAsPaddedString,
    calendar_get_Second,
    calendar_put_Second,
    calendar_AddSeconds,
    calendar_SecondAsString,
    calendar_SecondAsPaddedString,
    calendar_get_Nanosecond,
    calendar_put_Nanosecond,
    calendar_AddNanoseconds,
    calendar_NanosecondAsString,
    calendar_NanosecondAsPaddedString,
    calendar_Compare,
    calendar_CompareDateTime,
    calendar_CopyTo,
    calendar_get_FirstMinuteInThisHour,
    calendar_get_LastMinuteInThisHour,
    calendar_get_NumberOfMinutesInThisHour,
    calendar_get_FirstSecondInThisMinute,
    calendar_get_LastSecondInThisMinute,
    calendar_get_NumberOfSecondsInThisMinute,
    calendar_get_ResolvedLanguage,
    calendar_get_IsDaylightSavingTime,
};

DEFINE_IINSPECTABLE( tzcal, ITimeZoneOnCalendar, struct calendar_impl, ICalendar_iface )

static HRESULT WINAPI tzcal_GetTimeZone( ITimeZoneOnCalendar *iface, HSTRING *value )
{
    struct calendar_impl *impl = impl_from_ITimeZoneOnCalendar( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->tz_id, wcslen( impl->tz_id ), value );
}

static HRESULT WINAPI tzcal_ChangeTimeZone( ITimeZoneOnCalendar *iface, HSTRING tz_id )
{
    if (!tz_id || WindowsIsStringEmpty( tz_id )) return E_INVALIDARG;
    cal_apply_tz( impl_from_ITimeZoneOnCalendar( iface ), WindowsGetStringRawBuffer( tz_id, NULL ) );
    return S_OK;
}

static HRESULT WINAPI tzcal_TimeZoneAsFullString( ITimeZoneOnCalendar *iface, HSTRING *r )
{
    return tzcal_GetTimeZone( iface, r );
}

static HRESULT WINAPI tzcal_TimeZoneAsString( ITimeZoneOnCalendar *iface, INT32 ideal, HSTRING *r )
{
    return tzcal_GetTimeZone( iface, r );
}

static const struct ITimeZoneOnCalendarVtbl tzcal_vtbl =
{
    tzcal_QueryInterface,
    tzcal_AddRef,
    tzcal_Release,
    tzcal_GetIids,
    tzcal_GetRuntimeClassName,
    tzcal_GetTrustLevel,
    tzcal_GetTimeZone,
    tzcal_ChangeTimeZone,
    tzcal_TimeZoneAsFullString,
    tzcal_TimeZoneAsString,
};

static HRESULT create_calendar_obj( IIterable_HSTRING *langs, const WCHAR *cal_sys,
                                    const WCHAR *clock_str, const WCHAR *tz_id,
                                    ICalendar **out )
{
    struct calendar_impl *impl;
    FILETIME ft;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ICalendar_iface.lpVtbl = &calendar_vtbl;
    impl->ITimeZoneOnCalendar_iface.lpVtbl = &tzcal_vtbl;
    impl->ref = 1;

    GetSystemTimeAsFileTime( &ft );
    impl->utc_ticks = (INT64)(((UINT64)ft.dwHighDateTime << 32) | ft.dwLowDateTime);

    lstrcpynW( impl->calendar_system, (cal_sys && cal_sys[0]) ? cal_sys : L"GregorianCalendar", ARRAY_SIZE(impl->calendar_system) );
    if (clock_str && clock_str[0])
    {
        if (wcsicmp( clock_str, L"12HourClock" ) && wcsicmp( clock_str, L"24HourClock" ))
        {
            free( impl );
            return E_INVALIDARG;
        }
        lstrcpynW( impl->clock, !wcsicmp( clock_str, L"12HourClock" ) ? L"12HourClock" : L"24HourClock", ARRAY_SIZE(impl->clock) );
    }
    else
        lstrcpynW( impl->clock, L"24HourClock", ARRAY_SIZE(impl->clock) );

    lstrcpynW( impl->numeral_system, L"Latn", ARRAY_SIZE(impl->numeral_system) );

    if (tz_id && tz_id[0])
        cal_apply_tz( impl, tz_id );
    else
    {
        DYNAMIC_TIME_ZONE_INFORMATION dtzi;
        if (GetDynamicTimeZoneInformation( &dtzi ) != TIME_ZONE_ID_INVALID && dtzi.TimeZoneKeyName[0])
        {
            lstrcpynW( impl->tz_id, dtzi.TimeZoneKeyName, ARRAY_SIZE(impl->tz_id) );
            impl->use_utc = FALSE;
            impl->tz_bias_min = dtzi.Bias;
        }
        else
            cal_apply_tz( impl, L"UTC" );
    }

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
                        HSTRING *grown = realloc( impl->languages, cap * 2 * sizeof(HSTRING) );
                        if (!grown) { WindowsDeleteString( cur ); break; }
                        impl->languages = grown;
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

    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->ICalendar_iface, &impl->ftm );
    *out = &impl->ICalendar_iface;
    TRACE( "created Calendar tz=%s lang=%s\n", debugstr_w( impl->tz_id ), debugstr_w( impl->resolved_lang ) );
    return S_OK;
}

/*
 * Calendar activation factory
 */

struct calendar_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICalendarFactory ICalendarFactory_iface;
    ICalendarFactory2 ICalendarFactory2_iface;
    LONG ref;
};

static inline struct calendar_factory_impl *cal_factory_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct calendar_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI cal_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct calendar_factory_impl *impl = cal_factory_from_IActivationFactory( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICalendarFactory ))
    {
        *out = &impl->ICalendarFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICalendarFactory2 ))
    {
        *out = &impl->ICalendarFactory2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cal_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &cal_factory_from_IActivationFactory( iface )->ref );
}

static ULONG WINAPI cal_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &cal_factory_from_IActivationFactory( iface )->ref );
}

static HRESULT WINAPI cal_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_ICalendarFactory, IID_ICalendarFactory2 };
    return glob_alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI cal_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI cal_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cal_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    ICalendar *cal = NULL;
    HRESULT hr;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    hr = create_calendar_obj( NULL, NULL, NULL, NULL, &cal );
    if (SUCCEEDED(hr)) *out = (IInspectable *)cal;
    return hr;
}

static const struct IActivationFactoryVtbl cal_activation_vtbl =
{
    cal_factory_QueryInterface,
    cal_factory_AddRef,
    cal_factory_Release,
    cal_factory_GetIids,
    cal_factory_GetRuntimeClassName,
    cal_factory_GetTrustLevel,
    cal_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( cal_f1, ICalendarFactory, struct calendar_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI cal_f1_CreateCalendarDefaultCalendarAndClock( ICalendarFactory *iface,
                                                                    IIterable_HSTRING *languages,
                                                                    ICalendar **result )
{
    return create_calendar_obj( languages, NULL, NULL, NULL, result );
}

static HRESULT WINAPI cal_f1_CreateCalendar( ICalendarFactory *iface,
                                             IIterable_HSTRING *languages,
                                             HSTRING calendar,
                                             HSTRING clock,
                                             ICalendar **result )
{
    return create_calendar_obj( languages,
                                calendar ? WindowsGetStringRawBuffer( calendar, NULL ) : NULL,
                                clock ? WindowsGetStringRawBuffer( clock, NULL ) : NULL,
                                NULL, result );
}

static const struct ICalendarFactoryVtbl cal_f1_vtbl =
{
    cal_f1_QueryInterface,
    cal_f1_AddRef,
    cal_f1_Release,
    cal_f1_GetIids,
    cal_f1_GetRuntimeClassName,
    cal_f1_GetTrustLevel,
    cal_f1_CreateCalendarDefaultCalendarAndClock,
    cal_f1_CreateCalendar,
};

DEFINE_IINSPECTABLE( cal_f2, ICalendarFactory2, struct calendar_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI cal_f2_CreateCalendarWithTimeZone( ICalendarFactory2 *iface,
                                                         IIterable_HSTRING *languages,
                                                         HSTRING calendar,
                                                         HSTRING clock,
                                                         HSTRING time_zone_id,
                                                         ICalendar **result )
{
    return create_calendar_obj( languages,
                                calendar ? WindowsGetStringRawBuffer( calendar, NULL ) : NULL,
                                clock ? WindowsGetStringRawBuffer( clock, NULL ) : NULL,
                                time_zone_id ? WindowsGetStringRawBuffer( time_zone_id, NULL ) : NULL,
                                result );
}

static const struct ICalendarFactory2Vtbl cal_f2_vtbl =
{
    cal_f2_QueryInterface,
    cal_f2_AddRef,
    cal_f2_Release,
    cal_f2_GetIids,
    cal_f2_GetRuntimeClassName,
    cal_f2_GetTrustLevel,
    cal_f2_CreateCalendarWithTimeZone,
};

static struct calendar_factory_impl calendar_factory_obj =
{
    { &cal_activation_vtbl },
    { &cal_f1_vtbl },
    { &cal_f2_vtbl },
    1,
};

IActivationFactory *calendar_factory = &calendar_factory_obj.IActivationFactory_iface;
