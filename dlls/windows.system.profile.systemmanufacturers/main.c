/* WinRT Windows.System.Profile.SystemManufacturers Implementation
 *
 * Copyright (C) 2022 Mohamad Al-Jaf
 * Copyright (C) 2026 Wine contributors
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

#include "initguid.h"
#include "private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(smbios);

#define RSMB_SIGNATURE (('R' << 24) | ('S' << 16) | ('M' << 8) | 'B')

struct smbios_statics
{
    IActivationFactory IActivationFactory_iface;
    ISmbiosInformationStatics ISmbiosInformationStatics_iface;
    LONG ref;
};

static inline struct smbios_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct smbios_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct smbios_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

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

    if (IsEqualGUID( iid, &IID_ISmbiosInformationStatics ))
    {
        *out = &impl->ISmbiosInformationStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct smbios_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct smbios_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_ISmbiosInformationStatics };

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(list);
    *iids = CoTaskMemAlloc( sizeof(list) );
    if (!*iids) return E_OUTOFMEMORY;
    memcpy( *iids, list, sizeof(list) );
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( statics, ISmbiosInformationStatics, struct smbios_statics, IActivationFactory_iface )

static HRESULT get_smbios_type1_serial( HSTRING *value )
{
    UINT size, read_size;
    BYTE *buf;
    DWORD table_len;
    const BYTE *table, *pos, *end;
    HRESULT hr = S_FALSE;

    *value = NULL;
    size = GetSystemFirmwareTable( RSMB_SIGNATURE, 0, NULL, 0 );
    if (size < 8) return S_FALSE;

    buf = malloc( size );
    if (!buf) return E_OUTOFMEMORY;

    read_size = GetSystemFirmwareTable( RSMB_SIGNATURE, 0, buf, size );
    if (read_size < 8 || read_size > size)
    {
        free( buf );
        return S_FALSE;
    }

    /* RawSMBIOSData header: 4 bytes version/rev + DWORD Length at offset 4 */
    memcpy( &table_len, buf + 4, sizeof(table_len) );
    if (table_len > read_size - 8) table_len = read_size - 8;

    table = buf + 8;
    pos = table;
    end = table + table_len;

    while (pos + 4 <= end)
    {
        BYTE type = pos[0];
        BYTE slen = pos[1];
        const BYTE *str_start, *cur;

        if (slen < 4 || pos + slen > end) break;

        str_start = pos + slen;

        if (type == 1 && slen >= 8)
        {
            BYTE serial_idx = pos[7];
            if (serial_idx > 0)
            {
                UINT32 idx = 1;
                cur = str_start;
                while (cur < end && *cur != 0)
                {
                    const BYTE *s_begin = cur;
                    while (cur < end && *cur != 0) cur++;
                    if (idx == serial_idx)
                    {
                        SIZE_T alen = (SIZE_T)(cur - s_begin);
                        if (alen > 0)
                        {
                            int wlen = MultiByteToWideChar( CP_UTF8, 0, (const char *)s_begin, (int)alen, NULL, 0 );
                            if (wlen > 0)
                            {
                                WCHAR *wbuf = malloc( wlen * sizeof(WCHAR) );
                                if (!wbuf) { free( buf ); return E_OUTOFMEMORY; }
                                MultiByteToWideChar( CP_UTF8, 0, (const char *)s_begin, (int)alen, wbuf, wlen );
                                hr = WindowsCreateString( wbuf, wlen, value );
                                free( wbuf );
                            }
                            else
                                hr = S_OK;
                        }
                        else
                            hr = S_OK;
                        free( buf );
                        return hr;
                    }
                    if (cur < end) cur++; /* skip NUL */
                    idx++;
                }
            }
            /* Type-1 found but serial index 0 or empty string */
            free( buf );
            return S_FALSE;
        }

        if (type == 127) break;

        /* Advance past string section terminated by \0\0 */
        cur = str_start;
        if (cur < end && *cur == 0)
        {
            cur++;
            if (cur < end && *cur == 0) cur++;
            else break;
        }
        else
        {
            while (cur + 1 < end && !(cur[0] == 0 && cur[1] == 0)) cur++;
            if (cur + 1 >= end) break;
            cur += 2;
        }
        pos = cur;
    }

    free( buf );
    return S_FALSE;
}

static HRESULT get_wmi_bios_serial( HSTRING *value )
{
    IEnumWbemClassObject *wbem_enum = NULL;
    IWbemClassObject *wbem_class = NULL;
    IWbemServices *wbem_service = NULL;
    IWbemLocator *wbem_locator = NULL;
    VARIANT serial;
    ULONG count = 0;
    HRESULT hr;
    BSTR bstr;

    *value = NULL;
    VariantInit( &serial );

    hr = CoCreateInstance( &CLSID_WbemLocator, NULL, CLSCTX_INPROC_SERVER, &IID_IWbemLocator, (void **)&wbem_locator );
    if (FAILED(hr)) return hr;

    bstr = SysAllocString( L"ROOT\\CIMV2" );
    if (!bstr)
    {
        IWbemLocator_Release( wbem_locator );
        return E_OUTOFMEMORY;
    }
    hr = IWbemLocator_ConnectServer( wbem_locator, bstr, NULL, NULL, NULL, 0, NULL, NULL, &wbem_service );
    IWbemLocator_Release( wbem_locator );
    SysFreeString( bstr );
    if (FAILED(hr)) return hr;

    bstr = SysAllocString( L"Win32_BIOS" );
    if (!bstr)
    {
        IWbemServices_Release( wbem_service );
        return E_OUTOFMEMORY;
    }
    hr = IWbemServices_CreateInstanceEnum( wbem_service, bstr, WBEM_FLAG_SYSTEM_ONLY, NULL, &wbem_enum );
    IWbemServices_Release( wbem_service );
    SysFreeString( bstr );
    if (FAILED(hr)) return hr;

    hr = IEnumWbemClassObject_Next( wbem_enum, 1000, 1, &wbem_class, &count );
    IEnumWbemClassObject_Release( wbem_enum );
    if (hr != WBEM_S_NO_ERROR || count == 0 || !wbem_class) return S_FALSE;

    hr = IWbemClassObject_Get( wbem_class, L"SerialNumber", 0, &serial, NULL, NULL );
    IWbemClassObject_Release( wbem_class );
    if (FAILED(hr)) return hr;

    /* Create HSTRING BEFORE VariantClear so the BSTR is never read after free! */
    if (V_VT(&serial) == VT_BSTR && V_BSTR(&serial) != NULL)
        hr = WindowsCreateString( V_BSTR(&serial), SysStringLen( V_BSTR(&serial) ), value );
    else
        hr = S_OK;

    VariantClear( &serial );
    return hr;
}

static HRESULT WINAPI statics_get_SerialNumber( ISmbiosInformationStatics *iface, HSTRING *value )
{
    HRESULT hr;

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_INVALIDARG;
    *value = NULL;

    hr = get_smbios_type1_serial( value );
    if (hr == S_OK)
    {
        TRACE( "Returning SMBIOS Type-1 serial number: %s.\n", debugstr_hstring( *value ) );
        return S_OK;
    }
    if (FAILED(hr)) return hr;

    hr = get_wmi_bios_serial( value );
    if (SUCCEEDED(hr))
    {
        TRACE( "Returning WMI serial number: %s.\n", debugstr_hstring( *value ) );
        return S_OK;
    }

    /* Unavailable serial returns empty string with S_OK rather than failing */
    *value = NULL;
    return S_OK;
}

static const struct ISmbiosInformationStaticsVtbl statics_vtbl =
{
    statics_QueryInterface,
    statics_AddRef,
    statics_Release,
    /* IInspectable methods */
    statics_GetIids,
    statics_GetRuntimeClassName,
    statics_GetTrustLevel,
    /* ISmbiosInformationStatics methods */
    statics_get_SerialNumber,
};

static struct smbios_statics smbios_statics =
{
    {&factory_vtbl},
    {&statics_vtbl},
    1,
};

static IActivationFactory *smbios_factory = &smbios_statics.IActivationFactory_iface;

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name;
    BOOL has_null = FALSE;

    TRACE( "classid %s, factory %p.\n", debugstr_hstring(classid), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid || WindowsIsStringEmpty( classid )) return E_INVALIDARG;
    if (FAILED( WindowsStringHasEmbeddedNull( classid, &has_null ) ) || has_null) return E_INVALIDARG;

    name = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( name, RuntimeClass_Windows_System_Profile_SystemManufacturers_SmbiosInformation ))
        return IActivationFactory_QueryInterface( smbios_factory, &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
