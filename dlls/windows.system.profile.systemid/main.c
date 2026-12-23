/* WinRT Windows.System.Profile.SystemIdentification & HardwareIdentification Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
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
#include <stdio.h>

WINE_DEFAULT_DEBUG_CHANNEL(systemid);

static SRWLOCK machine_guid_lock = SRWLOCK_INIT;
static BOOL machine_guid_loaded = FALSE;
static GUID cached_machine_guid;

static HRESULT alloc_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc( count * sizeof(IID) );
    if (!*iids) return E_OUTOFMEMORY;
    memcpy( *iids, src, count * sizeof(IID) );
    return S_OK;
}

static int hex_nibble( WCHAR c )
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static BOOL parse_guid_w( const WCHAR *str, GUID *guid )
{
    BYTE bytes[16];
    int count = 0;
    const WCHAR *p = str;

    if (!str || !guid) return FALSE;
    if (*p == '{') p++;

    while (*p && count < 16)
    {
        int hi, lo;
        if (*p == '-') { p++; continue; }
        hi = hex_nibble( p[0] );
        lo = p[1] ? hex_nibble( p[1] ) : -1;
        if (hi < 0 || lo < 0) return FALSE;
        bytes[count++] = (BYTE)((hi << 4) | lo);
        p += 2;
    }
    if (count != 16) return FALSE;

    guid->Data1 = ((DWORD)bytes[0] << 24) | ((DWORD)bytes[1] << 16) | ((DWORD)bytes[2] << 8) | bytes[3];
    guid->Data2 = ((WORD)bytes[4] << 8) | bytes[5];
    guid->Data3 = ((WORD)bytes[6] << 8) | bytes[7];
    memcpy( guid->Data4, bytes + 8, 8 );
    return TRUE;
}

static HRESULT get_machine_guid( GUID *out )
{
    static const WCHAR reg_path[] = L"SOFTWARE\\Microsoft\\Cryptography";
    static const WCHAR reg_val[] = L"MachineGuid";
    WCHAR buf[64] = {0};
    DWORD type = 0, size = sizeof(buf) - sizeof(WCHAR);
    HKEY hkey = NULL;
    GUID g;

    AcquireSRWLockExclusive( &machine_guid_lock );
    if (machine_guid_loaded)
    {
        *out = cached_machine_guid;
        ReleaseSRWLockExclusive( &machine_guid_lock );
        return S_OK;
    }

    if (RegOpenKeyExW( HKEY_LOCAL_MACHINE, reg_path, 0, KEY_READ | KEY_WOW64_64KEY, &hkey ) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW( hkey, reg_val, NULL, &type, (BYTE *)buf, &size ) == ERROR_SUCCESS &&
            type == REG_SZ && size >= sizeof(WCHAR))
        {
            DWORD wchars = size / sizeof(WCHAR);
            if (wchars >= ARRAY_SIZE(buf)) wchars = ARRAY_SIZE(buf) - 1;
            buf[wchars] = 0;
            if (parse_guid_w( buf, &g ))
            {
                RegCloseKey( hkey );
                cached_machine_guid = g;
                machine_guid_loaded = TRUE;
                *out = g;
                ReleaseSRWLockExclusive( &machine_guid_lock );
                return S_OK;
            }
        }
        RegCloseKey( hkey );
    }

    if (FAILED( CoCreateGuid( &g ) ))
    {
        ReleaseSRWLockExclusive( &machine_guid_lock );
        return E_FAIL;
    }

    /* Best-effort persistence into HKLM\SOFTWARE\Microsoft\Cryptography\MachineGuid */
    if (RegCreateKeyExW( HKEY_LOCAL_MACHINE, reg_path, 0, NULL, 0,
                         KEY_WRITE | KEY_WOW64_64KEY, NULL, &hkey, NULL ) == ERROR_SUCCESS)
    {
        swprintf( buf, ARRAY_SIZE(buf),
                  L"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                  g.Data1, g.Data2, g.Data3,
                  g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
                  g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7] );
        RegSetValueExW( hkey, reg_val, 0, REG_SZ, (const BYTE *)buf, (DWORD)((wcslen( buf ) + 1) * sizeof(WCHAR)) );
        RegCloseKey( hkey );
    }

    cached_machine_guid = g;
    machine_guid_loaded = TRUE;
    *out = g;
    ReleaseSRWLockExclusive( &machine_guid_lock );
    return S_OK;
}

static HRESULT sha256_hash_parts( const void *p1, DWORD len1,
                                  const void *p2, DWORD len2,
                                  const void *p3, DWORD len3,
                                  BYTE digest[32] )
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    NTSTATUS status;

    status = BCryptOpenAlgorithmProvider( &alg, BCRYPT_SHA256_ALGORITHM, NULL, 0 );
    if (status < 0) return HRESULT_FROM_NT( status );

    status = BCryptCreateHash( alg, &hash, NULL, 0, NULL, 0, 0 );
    if (status >= 0 && len1 > 0) status = BCryptHashData( hash, (PUCHAR)p1, len1, 0 );
    if (status >= 0 && len2 > 0) status = BCryptHashData( hash, (PUCHAR)p2, len2, 0 );
    if (status >= 0 && len3 > 0) status = BCryptHashData( hash, (PUCHAR)p3, len3, 0 );
    if (status >= 0) status = BCryptFinishHash( hash, digest, 32, 0 );

    if (hash) BCryptDestroyHash( hash );
    BCryptCloseAlgorithmProvider( alg, 0 );

    return (status < 0) ? HRESULT_FROM_NT( status ) : S_OK;
}

static HRESULT create_buffer_from_bytes( const BYTE *data, UINT32 len, IBuffer **out )
{
    static const WCHAR buffer_class[] = L"Windows.Storage.Streams.Buffer";
    IBufferFactory *buffer_factory = NULL;
    IActivationFactory *factory = NULL;
    IBuffer *buf = NULL;
    HSTRING str = NULL;
    HRESULT hr;

    *out = NULL;
    hr = WindowsCreateString( buffer_class, ARRAY_SIZE(buffer_class) - 1, &str );
    if (FAILED(hr)) return hr;

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    if (FAILED(hr)) return hr;

    hr = IActivationFactory_QueryInterface( factory, &IID_IBufferFactory, (void **)&buffer_factory );
    IActivationFactory_Release( factory );
    if (FAILED(hr)) return hr;

    hr = IBufferFactory_Create( buffer_factory, len, &buf );
    IBufferFactory_Release( buffer_factory );
    if (FAILED(hr)) return hr;

    if (len > 0 && data)
    {
        IBufferByteAccess *access = NULL;
        BYTE *dst = NULL;

        hr = IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&access );
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer( access, &dst );
            if (SUCCEEDED(hr) && dst)
            {
                memcpy( dst, data, len );
                hr = IBuffer_put_Length( buf, len );
            }
            IBufferByteAccess_Release( access );
        }
        if (FAILED(hr))
        {
            IBuffer_Release( buf );
            return hr;
        }
    }

    *out = buf;
    return S_OK;
}

/*
 * SystemIdentificationInfo
 */

struct system_identification_info
{
    ISystemIdentificationInfo ISystemIdentificationInfo_iface;
    IUnknown *ftm;
    LONG ref;

    IBuffer *system_id;
    SystemIdentificationSource system_id_source;
};

static inline struct system_identification_info *impl_from_ISystemIdentificationInfo( ISystemIdentificationInfo *iface )
{
    return CONTAINING_RECORD( iface, struct system_identification_info, ISystemIdentificationInfo_iface );
}

static HRESULT WINAPI system_identification_info_QueryInterface( ISystemIdentificationInfo *iface, REFIID iid, void **out )
{
    struct system_identification_info *impl = impl_from_ISystemIdentificationInfo( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ISystemIdentificationInfo ))
    {
        *out = &impl->ISystemIdentificationInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI system_identification_info_AddRef( ISystemIdentificationInfo *iface )
{
    struct system_identification_info *impl = impl_from_ISystemIdentificationInfo( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI system_identification_info_Release( ISystemIdentificationInfo *iface )
{
    struct system_identification_info *impl = impl_from_ISystemIdentificationInfo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->system_id) IBuffer_Release( impl->system_id );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI system_identification_info_GetIids( ISystemIdentificationInfo *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_ISystemIdentificationInfo };
    return alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI system_identification_info_GetRuntimeClassName( ISystemIdentificationInfo *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.System.Profile.SystemIdentificationInfo";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI system_identification_info_GetTrustLevel( ISystemIdentificationInfo *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI system_identification_info_get_Id( ISystemIdentificationInfo *iface, IBuffer **value )
{
    struct system_identification_info *impl = impl_from_ISystemIdentificationInfo( iface );

    TRACE( "iface %p, value %p\n", iface, value );

    if (!value) return E_INVALIDARG;

    *value = impl->system_id;
    IBuffer_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI system_identification_info_get_Source( ISystemIdentificationInfo *iface, SystemIdentificationSource *value )
{
    struct system_identification_info *impl = impl_from_ISystemIdentificationInfo( iface );

    TRACE( "iface %p, value %p\n", iface, value );

    if (!value) return E_INVALIDARG;

    *value = impl->system_id_source;
    return S_OK;
}

static const struct ISystemIdentificationInfoVtbl system_identification_info_vtbl =
{
    system_identification_info_QueryInterface,
    system_identification_info_AddRef,
    system_identification_info_Release,
    /* IInspectable methods */
    system_identification_info_GetIids,
    system_identification_info_GetRuntimeClassName,
    system_identification_info_GetTrustLevel,
    /* ISystemIdentificationInfo methods */
    system_identification_info_get_Id,
    system_identification_info_get_Source,
};

static HRESULT create_system_id_info( const BYTE digest[32], SystemIdentificationSource source,
                                      ISystemIdentificationInfo **result )
{
    struct system_identification_info *impl;
    HRESULT hr;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ISystemIdentificationInfo_iface.lpVtbl = &system_identification_info_vtbl;
    impl->ref = 1;
    impl->system_id_source = source;

    hr = create_buffer_from_bytes( digest, 32, &impl->system_id );
    if (FAILED(hr))
    {
        free( impl );
        return hr;
    }

    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->ISystemIdentificationInfo_iface, &impl->ftm );
    *result = &impl->ISystemIdentificationInfo_iface;
    return S_OK;
}

/*
 * SystemIdentification Statics
 */

struct system_id_statics
{
    IActivationFactory IActivationFactory_iface;
    ISystemIdentificationStatics ISystemIdentificationStatics_iface;
    LONG ref;
};

static inline struct system_id_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct system_id_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct system_id_statics *impl = impl_from_IActivationFactory( iface );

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

    if (IsEqualGUID( iid, &IID_ISystemIdentificationStatics ))
    {
        *out = &impl->ISystemIdentificationStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct system_id_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct system_id_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_ISystemIdentificationStatics };
    return alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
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

DEFINE_IINSPECTABLE( system_id_statics, ISystemIdentificationStatics, struct system_id_statics, IActivationFactory_iface )

static void get_current_publisher_id( WCHAR pub_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 1] )
{
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    WCHAR pkg_name[PACKAGE_NAME_MAX_LENGTH + 1];
    UINT32 flen = ARRAY_SIZE(full_name);
    UINT32 famlen = ARRAY_SIZE(family_name);
    UINT32 nlen = ARRAY_SIZE(pkg_name);
    UINT32 plen = PACKAGE_PUBLISHERID_MAX_LENGTH + 1;

    pub_id[0] = 0;

    if (GetPackageFullName( GetCurrentProcess(), &flen, full_name ) == ERROR_SUCCESS &&
        PackageFamilyNameFromFullName( full_name, &famlen, family_name ) == ERROR_SUCCESS &&
        PackageNameAndPublisherIdFromFamilyName( family_name, &nlen, pkg_name, &plen, pub_id ) == ERROR_SUCCESS)
    {
        return;
    }

    /* Unpackaged process: empty publisher ID salt (does NOT fail!) */
    pub_id[0] = 0;
}

static HRESULT compute_publisher_system_id( BYTE digest[32] )
{
    static const WCHAR domain[] = L"Publisher";
    WCHAR pub_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 1];
    GUID machine_guid;
    HRESULT hr;

    hr = get_machine_guid( &machine_guid );
    if (FAILED(hr)) return hr;

    get_current_publisher_id( pub_id );
    return sha256_hash_parts( &machine_guid, sizeof(machine_guid),
                              domain, (DWORD)((ARRAY_SIZE(domain) - 1) * sizeof(WCHAR)),
                              pub_id, (DWORD)(wcslen( pub_id ) * sizeof(WCHAR)),
                              digest );
}

static HRESULT WINAPI system_id_statics_GetSystemIdForPublisher( ISystemIdentificationStatics *iface,
                                                                 ISystemIdentificationInfo **result )
{
    BYTE digest[32];
    HRESULT hr;

    TRACE( "iface %p, result %p.\n", iface, result );

    if (!result) return E_INVALIDARG;
    *result = NULL;

    hr = compute_publisher_system_id( digest );
    if (FAILED(hr)) return hr;

    return create_system_id_info( digest, SystemIdentificationSource_Registry, result );
}

static HRESULT WINAPI system_id_statics_GetSystemIdForUser( ISystemIdentificationStatics *iface,
                                                            __x_ABI_CWindows_CSystem_CIUser *user,
                                                            ISystemIdentificationInfo **result )
{
    static const WCHAR domain[] = L"User";
    GUID machine_guid;
    BYTE digest[32];
    HRESULT hr;

    TRACE( "iface %p, user %p, result %p.\n", iface, user, result );

    if (!result) return E_INVALIDARG;
    *result = NULL;

    hr = get_machine_guid( &machine_guid );
    if (FAILED(hr)) return hr;

    if (user)
    {
        HSTRING non_roamable = NULL;
        const WCHAR *id_buf = NULL;
        UINT32 id_len = 0;

        hr = __x_ABI_CWindows_CSystem_CIUser_get_NonRoamableId( user, &non_roamable );
        if (FAILED(hr)) return hr;

        id_buf = WindowsGetStringRawBuffer( non_roamable, &id_len );
        hr = sha256_hash_parts( &machine_guid, sizeof(machine_guid),
                                domain, (DWORD)((ARRAY_SIZE(domain) - 1) * sizeof(WCHAR)),
                                id_buf, id_len * sizeof(WCHAR),
                                digest );
        WindowsDeleteString( non_roamable );
        if (FAILED(hr)) return hr;
    }
    else
    {
        HANDLE tok = NULL;
        BYTE *tu_buf = NULL;
        DWORD needed = 0;
        const BYTE *sid_bytes = NULL;
        DWORD sid_len = 0;

        if (!OpenThreadToken( GetCurrentThread(), TOKEN_QUERY, TRUE, &tok ))
            OpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &tok );

        if (tok)
        {
            GetTokenInformation( tok, TokenUser, NULL, 0, &needed );
            if (needed > 0 && (tu_buf = malloc( needed )))
            {
                if (GetTokenInformation( tok, TokenUser, tu_buf, needed, &needed ))
                {
                    TOKEN_USER *tu = (TOKEN_USER *)tu_buf;
                    if (tu->User.Sid && IsValidSid( tu->User.Sid ))
                    {
                        sid_bytes = (const BYTE *)tu->User.Sid;
                        sid_len = GetLengthSid( tu->User.Sid );
                    }
                }
            }
            CloseHandle( tok );
        }

        hr = sha256_hash_parts( &machine_guid, sizeof(machine_guid),
                                domain, (DWORD)((ARRAY_SIZE(domain) - 1) * sizeof(WCHAR)),
                                sid_bytes, sid_len,
                                digest );
        free( tu_buf );
        if (FAILED(hr)) return hr;
    }

    return create_system_id_info( digest, SystemIdentificationSource_Registry, result );
}

static const struct ISystemIdentificationStaticsVtbl system_id_statics_vtbl =
{
    system_id_statics_QueryInterface,
    system_id_statics_AddRef,
    system_id_statics_Release,
    /* IInspectable methods */
    system_id_statics_GetIids,
    system_id_statics_GetRuntimeClassName,
    system_id_statics_GetTrustLevel,
    /* ISystemIdentificationStatics methods */
    system_id_statics_GetSystemIdForPublisher,
    system_id_statics_GetSystemIdForUser,
};

static struct system_id_statics system_id_statics =
{
    {&factory_vtbl},
    {&system_id_statics_vtbl},
    1,
};

static IActivationFactory *system_id_factory = &system_id_statics.IActivationFactory_iface;

/*
 * HardwareToken
 */

struct hardware_token
{
    IHardwareToken IHardwareToken_iface;
    IUnknown *ftm;
    LONG ref;
    IBuffer *id;
    IBuffer *signature;
    IBuffer *certificate;
};

static inline struct hardware_token *impl_from_IHardwareToken( IHardwareToken *iface )
{
    return CONTAINING_RECORD( iface, struct hardware_token, IHardwareToken_iface );
}

static HRESULT WINAPI hardware_token_QueryInterface( IHardwareToken *iface, REFIID iid, void **out )
{
    struct hardware_token *impl = impl_from_IHardwareToken( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IHardwareToken ))
    {
        *out = &impl->IHardwareToken_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hardware_token_AddRef( IHardwareToken *iface )
{
    return InterlockedIncrement( &impl_from_IHardwareToken( iface )->ref );
}

static ULONG WINAPI hardware_token_Release( IHardwareToken *iface )
{
    struct hardware_token *impl = impl_from_IHardwareToken( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->id) IBuffer_Release( impl->id );
        if (impl->signature) IBuffer_Release( impl->signature );
        if (impl->certificate) IBuffer_Release( impl->certificate );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI hardware_token_GetIids( IHardwareToken *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IHardwareToken };
    return alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI hardware_token_GetRuntimeClassName( IHardwareToken *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.System.Profile.HardwareToken";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI hardware_token_GetTrustLevel( IHardwareToken *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hardware_token_get_Id( IHardwareToken *iface, IBuffer **value )
{
    struct hardware_token *impl = impl_from_IHardwareToken( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->id;
    if (*value) IBuffer_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI hardware_token_get_Signature( IHardwareToken *iface, IBuffer **value )
{
    struct hardware_token *impl = impl_from_IHardwareToken( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->signature;
    if (*value) IBuffer_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI hardware_token_get_Certificate( IHardwareToken *iface, IBuffer **value )
{
    struct hardware_token *impl = impl_from_IHardwareToken( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->certificate;
    if (*value) IBuffer_AddRef( *value );
    return S_OK;
}

static const struct IHardwareTokenVtbl hardware_token_vtbl =
{
    hardware_token_QueryInterface,
    hardware_token_AddRef,
    hardware_token_Release,
    hardware_token_GetIids,
    hardware_token_GetRuntimeClassName,
    hardware_token_GetTrustLevel,
    hardware_token_get_Id,
    hardware_token_get_Signature,
    hardware_token_get_Certificate,
};

/*
 * HardwareIdentification Statics
 */

struct hardware_id_statics
{
    IActivationFactory IActivationFactory_iface;
    IHardwareIdentificationStatics IHardwareIdentificationStatics_iface;
    LONG ref;
};

static inline struct hardware_id_statics *hw_impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct hardware_id_statics, IActivationFactory_iface );
}

static HRESULT WINAPI hw_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct hardware_id_statics *impl = hw_impl_from_IActivationFactory( iface );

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

    if (IsEqualGUID( iid, &IID_IHardwareIdentificationStatics ))
    {
        *out = &impl->IHardwareIdentificationStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hw_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &hw_impl_from_IActivationFactory( iface )->ref );
}

static ULONG WINAPI hw_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &hw_impl_from_IActivationFactory( iface )->ref );
}

static HRESULT WINAPI hw_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHardwareIdentificationStatics };
    return alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI hw_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI hw_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hw_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl hw_factory_vtbl =
{
    hw_factory_QueryInterface,
    hw_factory_AddRef,
    hw_factory_Release,
    hw_factory_GetIids,
    hw_factory_GetRuntimeClassName,
    hw_factory_GetTrustLevel,
    hw_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( hw_statics, IHardwareIdentificationStatics, struct hardware_id_statics, IActivationFactory_iface )

static HRESULT WINAPI hw_statics_GetPackageSpecificToken( IHardwareIdentificationStatics *iface,
                                                          IBuffer *nonce,
                                                          IHardwareToken **package_specific_hardware_token )
{
    static const BYTE ashwid_types[8] = { 1, 2, 3, 4, 5, 7, 8, 9 };
    BYTE sys_digest[32];
    BYTE ashwid[64];
    struct hardware_token *tok;
    UINT32 k;
    HRESULT hr;

    TRACE( "iface %p, nonce %p, out %p.\n", iface, nonce, package_specific_hardware_token );

    if (!package_specific_hardware_token) return E_INVALIDARG;
    *package_specific_hardware_token = NULL;

    hr = compute_publisher_system_id( sys_digest );
    if (FAILED(hr)) return hr;

    /* Encode each 2-byte pair into a 4-byte ASHWID record: [type_id, 0x00, b0, b1] */
    for (k = 0; k < 16; k++)
    {
        ashwid[k * 4 + 0] = ashwid_types[k % ARRAY_SIZE(ashwid_types)];
        ashwid[k * 4 + 1] = 0x00;
        ashwid[k * 4 + 2] = sys_digest[k * 2 + 0];
        ashwid[k * 4 + 3] = sys_digest[k * 2 + 1];
    }

    if (!(tok = calloc( 1, sizeof(*tok) ))) return E_OUTOFMEMORY;
    tok->IHardwareToken_iface.lpVtbl = &hardware_token_vtbl;
    tok->ref = 1;

    hr = create_buffer_from_bytes( ashwid, sizeof(ashwid), &tok->id );
    if (SUCCEEDED(hr)) hr = create_buffer_from_bytes( NULL, 0, &tok->signature );
    if (SUCCEEDED(hr)) hr = create_buffer_from_bytes( NULL, 0, &tok->certificate );

    if (FAILED(hr))
    {
        IHardwareToken_Release( &tok->IHardwareToken_iface );
        return hr;
    }

    CoCreateFreeThreadedMarshaler( (IUnknown *)&tok->IHardwareToken_iface, &tok->ftm );
    *package_specific_hardware_token = &tok->IHardwareToken_iface;
    return S_OK;
}

static const struct IHardwareIdentificationStaticsVtbl hw_statics_vtbl =
{
    hw_statics_QueryInterface,
    hw_statics_AddRef,
    hw_statics_Release,
    hw_statics_GetIids,
    hw_statics_GetRuntimeClassName,
    hw_statics_GetTrustLevel,
    hw_statics_GetPackageSpecificToken,
};

static struct hardware_id_statics hardware_id_statics =
{
    {&hw_factory_vtbl},
    {&hw_statics_vtbl},
    1,
};

static IActivationFactory *hardware_id_factory = &hardware_id_statics.IActivationFactory_iface;

struct diag_settings_statics
{
    IActivationFactory IActivationFactory_iface;
    IPlatformDiagnosticsAndUsageDataSettingsStatics IPlatformDiagnosticsAndUsageDataSettingsStatics_iface;
    LONG ref;
    LONG next_token;
};

static inline struct diag_settings_statics *impl_from_diag_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct diag_settings_statics, IActivationFactory_iface );
}

static inline struct diag_settings_statics *impl_from_diag_statics( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface )
{
    return CONTAINING_RECORD( iface, struct diag_settings_statics, IPlatformDiagnosticsAndUsageDataSettingsStatics_iface );
}

static HRESULT WINAPI diag_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct diag_settings_statics *impl = impl_from_diag_factory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPlatformDiagnosticsAndUsageDataSettingsStatics ))
    {
        *out = &impl->IPlatformDiagnosticsAndUsageDataSettingsStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI diag_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_diag_factory( iface )->ref ); }
static ULONG WINAPI diag_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_diag_factory( iface )->ref ); }
static HRESULT WINAPI diag_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IPlatformDiagnosticsAndUsageDataSettingsStatics };
    return alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI diag_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI diag_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI diag_factory_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl diag_factory_vtbl =
{
    diag_factory_QueryInterface, diag_factory_AddRef, diag_factory_Release,
    diag_factory_GetIids, diag_factory_GetRuntimeClassName, diag_factory_GetTrustLevel,
    diag_factory_ActivateInstance,
};

static HRESULT WINAPI diag_statics_QI( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface, REFIID iid, void **out )
{
    return diag_factory_QueryInterface( &impl_from_diag_statics( iface )->IActivationFactory_iface, iid, out );
}
static ULONG WINAPI diag_statics_AddRef( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface )
{
    return diag_factory_AddRef( &impl_from_diag_statics( iface )->IActivationFactory_iface );
}
static ULONG WINAPI diag_statics_Release( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface )
{
    return diag_factory_Release( &impl_from_diag_statics( iface )->IActivationFactory_iface );
}
static HRESULT WINAPI diag_statics_GetIids( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface, ULONG *c, IID **iids )
{
    return diag_factory_GetIids( &impl_from_diag_statics( iface )->IActivationFactory_iface, c, iids );
}
static HRESULT WINAPI diag_statics_GetRuntimeClassName( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface, HSTRING *n )
{
    return diag_factory_GetRuntimeClassName( &impl_from_diag_statics( iface )->IActivationFactory_iface, n );
}
static HRESULT WINAPI diag_statics_GetTrustLevel( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface, TrustLevel *tl )
{
    return diag_factory_GetTrustLevel( &impl_from_diag_statics( iface )->IActivationFactory_iface, tl );
}
static HRESULT WINAPI diag_statics_get_CollectionLevel( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface,
                                                        PlatformDataCollectionLevel *value )
{
    if (!value) return E_POINTER;
    *value = PlatformDataCollectionLevel_Basic;
    return S_OK;
}
static HRESULT WINAPI diag_statics_add_CollectionLevelChanged( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface,
                                                               __FIEventHandler_1_IInspectable *handler,
                                                               EventRegistrationToken *token )
{
    struct diag_settings_statics *impl = impl_from_diag_statics( iface );
    if (!token) return E_POINTER;
    token->value = InterlockedIncrement( &impl->next_token );
    return S_OK;
}
static HRESULT WINAPI diag_statics_remove_CollectionLevelChanged( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface,
                                                                  EventRegistrationToken token )
{
    return S_OK;
}
static HRESULT WINAPI diag_statics_CanCollectDiagnostics( IPlatformDiagnosticsAndUsageDataSettingsStatics *iface,
                                                          PlatformDataCollectionLevel level, boolean *result )
{
    if (!result) return E_POINTER;
    *result = (level <= PlatformDataCollectionLevel_Basic) ? TRUE : FALSE;
    return S_OK;
}

static const struct IPlatformDiagnosticsAndUsageDataSettingsStaticsVtbl diag_statics_vtbl =
{
    diag_statics_QI, diag_statics_AddRef, diag_statics_Release,
    diag_statics_GetIids, diag_statics_GetRuntimeClassName, diag_statics_GetTrustLevel,
    diag_statics_get_CollectionLevel, diag_statics_add_CollectionLevelChanged,
    diag_statics_remove_CollectionLevelChanged, diag_statics_CanCollectDiagnostics,
};

static struct diag_settings_statics diag_settings_statics =
{
    {&diag_factory_vtbl},
    {&diag_statics_vtbl},
    1,
    0,
};

static IActivationFactory *diag_settings_factory = &diag_settings_statics.IActivationFactory_iface;

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name;
    BOOL has_null = FALSE;

    TRACE( "classid %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid || WindowsIsStringEmpty( classid )) return E_INVALIDARG;
    if (FAILED( WindowsStringHasEmbeddedNull( classid, &has_null ) ) || has_null) return E_INVALIDARG;

    name = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( name, RuntimeClass_Windows_System_Profile_SystemIdentification ))
        return IActivationFactory_QueryInterface( system_id_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( name, RuntimeClass_Windows_System_Profile_HardwareIdentification ))
        return IActivationFactory_QueryInterface( hardware_id_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( name, RuntimeClass_Windows_System_Profile_PlatformDiagnosticsAndUsageDataSettings ))
        return IActivationFactory_QueryInterface( diag_settings_factory, &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
