/* WinRT Windows.Globalization.GeographicRegion implementation
 *
 * Copyright 2021 Rémi Bernon for CodeWeavers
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

struct region_info
{
    WCHAR code[8];
    WCHAR iso2[4];
    WCHAR iso3[4];
    WCHAR un_m49[4];
    WCHAR display_name[128];
    WCHAR native_name[128];
    WCHAR currency[8];
};

struct macro_region_entry
{
    const WCHAR *code;
    const WCHAR *name;
};

static const struct macro_region_entry un_macro_regions[] =
{
    { L"001", L"World" },
    { L"002", L"Africa" },
    { L"003", L"North America" },
    { L"005", L"South America" },
    { L"009", L"Oceania" },
    { L"011", L"Western Africa" },
    { L"013", L"Central America" },
    { L"014", L"Eastern Africa" },
    { L"015", L"Northern Africa" },
    { L"017", L"Middle Africa" },
    { L"018", L"Southern Africa" },
    { L"019", L"Americas" },
    { L"021", L"Northern America" },
    { L"029", L"Caribbean" },
    { L"030", L"Eastern Asia" },
    { L"034", L"Southern Asia" },
    { L"035", L"Southeast Asia" },
    { L"039", L"Southern Europe" },
    { L"053", L"Australasia" },
    { L"054", L"Melanesia" },
    { L"057", L"Micronesian Region" },
    { L"061", L"Polynesia" },
    { L"142", L"Asia" },
    { L"143", L"Central Asia" },
    { L"145", L"Western Asia" },
    { L"150", L"Europe" },
    { L"151", L"Eastern Europe" },
    { L"154", L"Northern Europe" },
    { L"155", L"Western Europe" },
    { L"202", L"Sub-Saharan Africa" },
    { L"419", L"Latin America" },
};

static BOOL populate_from_geoid( GEOID id, struct region_info *info )
{
    WCHAR iso2[8] = {0}, iso3[8] = {0}, un[8] = {0}, name[128] = {0}, curr[8] = {0};

    if (!GetGeoInfoW( id, GEO_ISO2, iso2, ARRAY_SIZE(iso2), 0 ) || !iso2[0])
        return FALSE;

    GetGeoInfoW( id, GEO_ISO3, iso3, ARRAY_SIZE(iso3), 0 );
    GetGeoInfoW( id, GEO_ISO_UN_NUMBER, un, ARRAY_SIZE(un), 0 );
    GetGeoInfoW( id, GEO_FRIENDLYNAME, name, ARRAY_SIZE(name), 0 );
    GetGeoInfoW( id, GEO_CURRENCYCODE, curr, ARRAY_SIZE(curr), 0 );

    memset( info, 0, sizeof(*info) );
    lstrcpynW( info->code, iso2, ARRAY_SIZE(info->code) );
    lstrcpynW( info->iso2, iso2, ARRAY_SIZE(info->iso2) );
    lstrcpynW( info->iso3, iso3[0] ? iso3 : L"ZZZ", ARRAY_SIZE(info->iso3) );
    lstrcpynW( info->un_m49, un[0] ? un : L"000", ARRAY_SIZE(info->un_m49) );
    lstrcpynW( info->display_name, name[0] ? name : iso2, ARRAY_SIZE(info->display_name) );
    lstrcpynW( info->native_name, info->display_name, ARRAY_SIZE(info->native_name) );
    lstrcpynW( info->currency, curr, ARRAY_SIZE(info->currency) );
    return TRUE;
}

static BOOL populate_from_geo_name( const WCHAR *iso2_in, struct region_info *info )
{
    WCHAR loc[8];
    WCHAR iso2[8] = {0}, iso3[8] = {0}, un[8] = {0}, name[128] = {0}, curr[8] = {0};

    lstrcpynW( loc, iso2_in, ARRAY_SIZE(loc) );
    if (!GetGeoInfoEx( loc, GEO_ISO2, iso2, ARRAY_SIZE(iso2) ) || !iso2[0])
        return FALSE;

    GetGeoInfoEx( loc, GEO_ISO3, iso3, ARRAY_SIZE(iso3) );
    GetGeoInfoEx( loc, GEO_ISO_UN_NUMBER, un, ARRAY_SIZE(un) );
    GetGeoInfoEx( loc, GEO_FRIENDLYNAME, name, ARRAY_SIZE(name) );
    GetGeoInfoEx( loc, GEO_CURRENCYCODE, curr, ARRAY_SIZE(curr) );

    memset( info, 0, sizeof(*info) );
    lstrcpynW( info->code, iso2, ARRAY_SIZE(info->code) );
    lstrcpynW( info->iso2, iso2, ARRAY_SIZE(info->iso2) );
    lstrcpynW( info->iso3, iso3[0] ? iso3 : L"ZZZ", ARRAY_SIZE(info->iso3) );
    lstrcpynW( info->un_m49, un[0] ? un : L"000", ARRAY_SIZE(info->un_m49) );
    lstrcpynW( info->display_name, name[0] ? name : iso2, ARRAY_SIZE(info->display_name) );
    lstrcpynW( info->native_name, info->display_name, ARRAY_SIZE(info->native_name) );
    lstrcpynW( info->currency, curr, ARRAY_SIZE(info->currency) );
    return TRUE;
}

/* Thread-local search state for EnumSystemGeoID callback */
static SRWLOCK geo_search_lock = SRWLOCK_INIT;
static const WCHAR *geo_search_key;
static GEOTYPE geo_search_type;
static GEOID geo_search_result;

static BOOL CALLBACK enum_geo_match_cb( GEOID id )
{
    WCHAR buf[16];
    if (GetGeoInfoW( id, geo_search_type, buf, ARRAY_SIZE(buf), 0 ) &&
        !wcsicmp( buf, geo_search_key ))
    {
        geo_search_result = id;
        return FALSE;
    }
    return TRUE;
}

static BOOL lookup_region_code( const WCHAR *raw_code, struct region_info *info )
{
    WCHAR norm[16];
    SIZE_T len, i;
    BOOL all_alpha = TRUE, all_digit = TRUE;

    if (!raw_code || !raw_code[0]) return FALSE;
    len = wcslen( raw_code );
    if (len < 2 || len > 3) return FALSE;

    for (i = 0; i < len; i++)
    {
        WCHAR c = raw_code[i];
        if (c >= 'a' && c <= 'z')
        {
            norm[i] = c - 'a' + 'A';
            all_digit = FALSE;
        }
        else if (c >= 'A' && c <= 'Z')
        {
            norm[i] = c;
            all_digit = FALSE;
        }
        else if (c >= '0' && c <= '9')
        {
            norm[i] = c;
            all_alpha = FALSE;
        }
        else
            return FALSE;
    }
    norm[len] = 0;

    /* 1. 2-letter ISO 3166-1 alpha-2 */
    if (len == 2)
    {
        if (!all_alpha) return FALSE;
        if (!wcscmp( norm, L"ZZ" )) return FALSE;
        return populate_from_geo_name( norm, info );
    }

    /* 2. 3-digit UN M.49 (macro-regions first, then country UN codes) */
    if (len == 3 && all_digit)
    {
        GEOID found = GEOID_NOT_AVAILABLE;
        for (i = 0; i < ARRAY_SIZE(un_macro_regions); i++)
        {
            if (!wcscmp( norm, un_macro_regions[i].code ))
            {
                memset( info, 0, sizeof(*info) );
                lstrcpynW( info->code, norm, ARRAY_SIZE(info->code) );
                lstrcpynW( info->iso2, L"ZZ", ARRAY_SIZE(info->iso2) );
                lstrcpynW( info->iso3, L"ZZZ", ARRAY_SIZE(info->iso3) );
                lstrcpynW( info->un_m49, norm, ARRAY_SIZE(info->un_m49) );
                lstrcpynW( info->display_name, un_macro_regions[i].name, ARRAY_SIZE(info->display_name) );
                lstrcpynW( info->native_name, un_macro_regions[i].name, ARRAY_SIZE(info->native_name) );
                info->currency[0] = 0;
                return TRUE;
            }
        }

        AcquireSRWLockExclusive( &geo_search_lock );
        geo_search_key = norm;
        geo_search_type = GEO_ISO_UN_NUMBER;
        geo_search_result = GEOID_NOT_AVAILABLE;
        EnumSystemGeoID( GEOCLASS_NATION, 0, enum_geo_match_cb );
        found = geo_search_result;
        ReleaseSRWLockExclusive( &geo_search_lock );

        if (found != GEOID_NOT_AVAILABLE)
            return populate_from_geoid( found, info );
        return FALSE;
    }

    /* 3. 3-letter ISO 3166-1 alpha-3 */
    if (len == 3 && all_alpha)
    {
        GEOID found = GEOID_NOT_AVAILABLE;
        if (!wcscmp( norm, L"ZZZ" )) return FALSE;

        AcquireSRWLockExclusive( &geo_search_lock );
        geo_search_key = norm;
        geo_search_type = GEO_ISO3;
        geo_search_result = GEOID_NOT_AVAILABLE;
        EnumSystemGeoID( GEOCLASS_NATION, 0, enum_geo_match_cb );
        found = geo_search_result;
        ReleaseSRWLockExclusive( &geo_search_lock );

        if (found != GEOID_NOT_AVAILABLE)
            return populate_from_geoid( found, info );
        return FALSE;
    }

    return FALSE;
}

struct geographic_region
{
    IGeographicRegion IGeographicRegion_iface;
    IUnknown *ftm;
    LONG ref;
    struct region_info info;
};

static inline struct geographic_region *impl_from_IGeographicRegion( IGeographicRegion *iface )
{
    return CONTAINING_RECORD( iface, struct geographic_region, IGeographicRegion_iface );
}

static HRESULT WINAPI geographic_region_QueryInterface( IGeographicRegion *iface, REFIID iid, void **out )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IGeographicRegion ))
    {
        IInspectable_AddRef( (*out = &impl->IGeographicRegion_iface) );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI geographic_region_AddRef( IGeographicRegion *iface )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI geographic_region_Release( IGeographicRegion *iface )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI geographic_region_GetIids( IGeographicRegion *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IGeographicRegion };
    return glob_alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI geographic_region_GetRuntimeClassName( IGeographicRegion *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Globalization.GeographicRegion";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI geographic_region_GetTrustLevel( IGeographicRegion *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI geographic_region_get_Code( IGeographicRegion *iface, HSTRING *value )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->info.code, wcslen( impl->info.code ), value );
}

static HRESULT WINAPI geographic_region_get_CodeTwoLetter( IGeographicRegion *iface, HSTRING *value )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->info.iso2, wcslen( impl->info.iso2 ), value );
}

static HRESULT WINAPI geographic_region_get_CodeThreeLetter( IGeographicRegion *iface, HSTRING *value )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->info.iso3, wcslen( impl->info.iso3 ), value );
}

static HRESULT WINAPI geographic_region_get_CodeThreeDigit( IGeographicRegion *iface, HSTRING *value )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->info.un_m49, wcslen( impl->info.un_m49 ), value );
}

static HRESULT WINAPI geographic_region_get_DisplayName( IGeographicRegion *iface, HSTRING *value )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->info.display_name, wcslen( impl->info.display_name ), value );
}

static HRESULT WINAPI geographic_region_get_NativeName( IGeographicRegion *iface, HSTRING *value )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    if (!value) return E_INVALIDARG;
    return WindowsCreateString( impl->info.native_name, wcslen( impl->info.native_name ), value );
}

static HRESULT WINAPI geographic_region_get_CurrenciesInUse( IGeographicRegion *iface, IVectorView_HSTRING **value )
{
    struct geographic_region *impl = impl_from_IGeographicRegion( iface );
    HSTRING curr = NULL;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (!impl->info.currency[0])
        return hstring_vector_create( NULL, 0, value );

    hr = WindowsCreateString( impl->info.currency, wcslen( impl->info.currency ), &curr );
    if (FAILED(hr)) return hr;

    hr = hstring_vector_create( &curr, 1, value );
    if (FAILED(hr)) WindowsDeleteString( curr );
    return hr;
}

static const struct IGeographicRegionVtbl geographic_region_vtbl =
{
    geographic_region_QueryInterface,
    geographic_region_AddRef,
    geographic_region_Release,
    /* IInspectable methods */
    geographic_region_GetIids,
    geographic_region_GetRuntimeClassName,
    geographic_region_GetTrustLevel,
    /* IGeographicRegion methods */
    geographic_region_get_Code,
    geographic_region_get_CodeTwoLetter,
    geographic_region_get_CodeThreeLetter,
    geographic_region_get_CodeThreeDigit,
    geographic_region_get_DisplayName,
    geographic_region_get_NativeName,
    geographic_region_get_CurrenciesInUse,
};

static HRESULT create_geographic_region_from_info( const struct region_info *info, IGeographicRegion **out )
{
    struct geographic_region *region;
    if (!(region = calloc( 1, sizeof(*region) ))) return E_OUTOFMEMORY;
    region->IGeographicRegion_iface.lpVtbl = &geographic_region_vtbl;
    region->ref = 1;
    region->info = *info;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&region->IGeographicRegion_iface, &region->ftm );
    *out = &region->IGeographicRegion_iface;
    return S_OK;
}

struct geographic_region_factory
{
    IActivationFactory IActivationFactory_iface;
    IGeographicRegionFactory IGeographicRegionFactory_iface;
    IGeographicRegionStatics IGeographicRegionStatics_iface;
    LONG ref;
};

static inline struct geographic_region_factory *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct geographic_region_factory, IActivationFactory_iface );
}

static HRESULT WINAPI activation_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct geographic_region_factory *factory = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        IActivationFactory_AddRef( (*out = &factory->IActivationFactory_iface) );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IGeographicRegionFactory ))
    {
        IGeographicRegionFactory_AddRef( (*out = &factory->IGeographicRegionFactory_iface) );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IGeographicRegionStatics ))
    {
        IGeographicRegionStatics_AddRef( (*out = &factory->IGeographicRegionStatics_iface) );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI activation_factory_AddRef( IActivationFactory *iface )
{
    struct geographic_region_factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI activation_factory_Release( IActivationFactory *iface )
{
    struct geographic_region_factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI activation_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IGeographicRegionFactory, IID_IGeographicRegionStatics };
    return glob_alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI activation_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI activation_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI activation_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    WCHAR geo_name[16];
    struct region_info info;
    IGeographicRegion *region = NULL;
    HRESULT hr;

    TRACE( "iface %p, out %p.\n", iface, out );

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!GetUserDefaultGeoName( geo_name, ARRAY_SIZE(geo_name) ) ||
        !lookup_region_code( geo_name, &info ))
    {
        if (!lookup_region_code( L"US", &info ))
            return E_FAIL;
    }

    hr = create_geographic_region_from_info( &info, &region );
    if (SUCCEEDED(hr)) *out = (IInspectable *)region;
    return hr;
}

static const struct IActivationFactoryVtbl activation_factory_vtbl =
{
    activation_factory_QueryInterface,
    activation_factory_AddRef,
    activation_factory_Release,
    /* IInspectable methods */
    activation_factory_GetIids,
    activation_factory_GetRuntimeClassName,
    activation_factory_GetTrustLevel,
    /* IActivationFactory methods */
    activation_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( geographic_region_factory, IGeographicRegionFactory, struct geographic_region_factory, IActivationFactory_iface )

static HRESULT WINAPI geographic_region_factory_CreateGeographicRegion( IGeographicRegionFactory *iface, HSTRING code,
                                                                        IGeographicRegion **value )
{
    const WCHAR *raw;
    struct region_info info;

    TRACE( "iface %p, code %s, value %p.\n", iface, debugstr_hstring( code ), value );

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!code || WindowsIsStringEmpty( code )) return E_INVALIDARG;

    raw = WindowsGetStringRawBuffer( code, NULL );
    if (!lookup_region_code( raw, &info ))
        return E_INVALIDARG;

    return create_geographic_region_from_info( &info, value );
}

static const struct IGeographicRegionFactoryVtbl geographic_region_factory_vtbl =
{
    geographic_region_factory_QueryInterface,
    geographic_region_factory_AddRef,
    geographic_region_factory_Release,
    /* IInspectable methods */
    geographic_region_factory_GetIids,
    geographic_region_factory_GetRuntimeClassName,
    geographic_region_factory_GetTrustLevel,
    /* IGeographicRegionFactory methods */
    geographic_region_factory_CreateGeographicRegion,
};

DEFINE_IINSPECTABLE( geographic_region_statics, IGeographicRegionStatics, struct geographic_region_factory, IActivationFactory_iface )

static HRESULT WINAPI geographic_region_statics_IsSupported( IGeographicRegionStatics *iface, HSTRING code, boolean *result )
{
    struct region_info info;

    TRACE( "iface %p, code %s, result %p.\n", iface, debugstr_hstring( code ), result );

    if (!result) return E_INVALIDARG;
    *result = FALSE;

    if (!code || WindowsIsStringEmpty( code ))
        return S_OK;

    *result = lookup_region_code( WindowsGetStringRawBuffer( code, NULL ), &info ) ? TRUE : FALSE;
    return S_OK;
}

static const struct IGeographicRegionStaticsVtbl geographic_region_statics_vtbl =
{
    geographic_region_statics_QueryInterface,
    geographic_region_statics_AddRef,
    geographic_region_statics_Release,
    geographic_region_statics_GetIids,
    geographic_region_statics_GetRuntimeClassName,
    geographic_region_statics_GetTrustLevel,
    geographic_region_statics_IsSupported,
};

static struct geographic_region_factory factory =
{
    {&activation_factory_vtbl},
    {&geographic_region_factory_vtbl},
    {&geographic_region_statics_vtbl},
    1,
};

IActivationFactory *geographic_region_factory = &factory.IActivationFactory_iface;
