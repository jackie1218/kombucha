/*
 * MSCMS - Color Management System for Wine
 *
 * Copyright 2004, 2005 Hans Leidekker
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

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "icm.h"
#include "wine/debug.h"

#include "mscms_priv.h"

WINE_DEFAULT_DEBUG_CHANNEL(mscms);

BOOL WINAPI CheckBitmapBits( HTRANSFORM transform, PVOID srcbits, BMFORMAT format, DWORD width,
                             DWORD height, DWORD stride, PBYTE result, PBMCALLBACKFN callback,
                             LPARAM data )
{
    FIXME( "( %p, %p, %#x, %#lx, %#lx, %#lx, %p, %p, %#Ix ) stub\n",
           transform, srcbits, format, width, height, stride, result, callback, data );

    return FALSE;
}

BOOL WINAPI CheckColors( HTRANSFORM transform, PCOLOR colors, DWORD number, COLORTYPE type,
                         PBYTE result )
{
    FIXME( "( %p, %p, %#lx, %#x, %p ) stub\n", transform, colors, number, type, result );

    return FALSE;
}

BOOL WINAPI ConvertColorNameToIndex( HPROFILE profile, PCOLOR_NAME name, PDWORD index, DWORD count )
{
    FIXME( "( %p, %p, %p, %#lx ) stub\n", profile, name, index, count );

    return FALSE;
}

BOOL WINAPI ConvertIndexToColorName( HPROFILE profile, PDWORD index, PCOLOR_NAME name, DWORD count )
{
    FIXME( "( %p, %p, %p, %#lx ) stub\n", profile, index, name, count );

    return FALSE;
}

BOOL WINAPI CreateDeviceLinkProfile( PHPROFILE profiles, DWORD nprofiles, PDWORD intents,
                                     DWORD nintents, DWORD flags, PBYTE *data, DWORD index )
{
    FIXME( "( %p, %#lx, %p, %#lx, %#lx, %p, %#lx ) stub\n",
           profiles, nprofiles, intents, nintents, flags, data, index );

    return FALSE;
}

BOOL WINAPI CreateProfileFromLogColorSpaceA( LPLOGCOLORSPACEA space, PBYTE *buffer )
{
    FIXME( "( %p, %p ) stub\n", space, buffer );

    return FALSE;
}

BOOL WINAPI CreateProfileFromLogColorSpaceW( LPLOGCOLORSPACEW space, PBYTE *buffer )
{
    FIXME( "( %p, %p ) stub\n", space, buffer );

    return FALSE;
}

DWORD WINAPI GenerateCopyFilePaths( LPCWSTR printer, LPCWSTR directory, LPBYTE clientinfo,
                                    DWORD level, LPWSTR sourcedir, LPDWORD sourcedirsize,
                                    LPWSTR targetdir, LPDWORD targetdirsize, DWORD flags )
{
    FIXME( "( %s, %s, %p, %#lx, %p, %p, %p, %p, %#lx ) stub\n",
           debugstr_w(printer), debugstr_w(directory), clientinfo, level, sourcedir,
           sourcedirsize, targetdir, targetdirsize, flags );
    return ERROR_SUCCESS;
}

DWORD WINAPI GetCMMInfo( HTRANSFORM transform, DWORD info )
{
    FIXME( "( %p, %#lx ) stub\n", transform, info );

    return 0;
}

BOOL WINAPI GetNamedProfileInfo( HPROFILE profile, PNAMED_PROFILE_INFO info )
{
    FIXME( "( %p, %p ) stub\n", profile, info );

    return FALSE;
}

BOOL WINAPI GetPS2ColorRenderingDictionary( HPROFILE profile, DWORD intent, PBYTE buffer,
                                            PDWORD size, PBOOL binary )
{
    FIXME( "( %p, %#lx, %p, %p, %p ) stub\n", profile, intent, buffer, size, binary );

    return FALSE;
}

BOOL WINAPI GetPS2ColorRenderingIntent( HPROFILE profile, DWORD intent, PBYTE buffer, PDWORD size )
{
    FIXME( "( %p, %#lx, %p, %p ) stub\n", profile, intent, buffer, size );

    return FALSE;
}

BOOL WINAPI GetPS2ColorSpaceArray( HPROFILE profile, DWORD intent, DWORD type, PBYTE buffer,
                                   PDWORD size, PBOOL binary )
{
    FIXME( "( %p, %#lx, %#lx, %p, %p, %p ) stub\n", profile, intent, type, buffer, size, binary );

    return FALSE;
}

BOOL WINAPI RegisterCMMA( PCSTR machine, DWORD id, PCSTR dll )
{
    FIXME( "( %p, %s, %p ) stub\n", machine, debugstr_fourcc(id), dll );

    return TRUE;
}

BOOL WINAPI RegisterCMMW( PCWSTR machine, DWORD id, PCWSTR dll )
{
    FIXME( "( %p, %s, %p ) stub\n", machine, debugstr_fourcc(id), dll );

    return TRUE;
}

BOOL WINAPI SelectCMM( DWORD id )
{
    FIXME( "(%s) stub\n", debugstr_fourcc(id) );

    return TRUE;
}

BOOL WINAPI SetColorProfileElementReference( HPROFILE profile, TAGTYPE type, TAGTYPE ref )
{
    FIXME( "( %p, %#lx, %#lx ) stub\n", profile, type, ref );

    return TRUE;
}

BOOL WINAPI SetColorProfileElementSize( HPROFILE profile, TAGTYPE type, DWORD size )
{
    FIXME( "( %p, %#lx, %#lx ) stub\n", profile, type, size );

    return FALSE;
}

BOOL WINAPI SetStandardColorSpaceProfileA( PCSTR machine, DWORD id, PSTR profile )
{
    FIXME( "( %#lx, %p ) stub\n", id, profile );
    return TRUE;
}

BOOL WINAPI SetStandardColorSpaceProfileW( PCWSTR machine, DWORD id, PWSTR profile )
{
    FIXME( "( %#lx, %p ) stub\n", id, profile );
    return TRUE;
}

BOOL WINAPI SpoolerCopyFileEvent( LPWSTR printer, LPWSTR key, DWORD event )
{
    FIXME( "( %s, %s, %#lx ) stub\n", debugstr_w(printer), debugstr_w(key), event );
    return TRUE;
}

BOOL WINAPI UnregisterCMMA( PCSTR machine, DWORD id )
{
    FIXME( "( %p, %s ) stub\n", machine, debugstr_fourcc(id) );

    return TRUE;
}

BOOL WINAPI UnregisterCMMW( PCWSTR machine, DWORD id )
{
    FIXME( "( %p, %s ) stub\n", machine, debugstr_fourcc(id) );

    return TRUE;
}

static BOOL g_calibration_mgmt_enabled = TRUE;

BOOL WINAPI WcsGetCalibrationManagementState( BOOL *is_enabled )
{
    TRACE( "( %p )\n", is_enabled );

    if (!is_enabled)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    *is_enabled = g_calibration_mgmt_enabled;
    return TRUE;
}

BOOL WINAPI WcsSetCalibrationManagementState( BOOL is_enabled )
{
    TRACE( "( %d )\n", is_enabled );
    g_calibration_mgmt_enabled = !!is_enabled;
    return TRUE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv )
{
    TRACE( "( %s, %s, %p )\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv );
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI WcsAssociateColorProfileWithDevice( WCS_PROFILE_MANAGEMENT_SCOPE scope,
                                                PCWSTR profile_name, PCWSTR device_name )
{
    TRACE( "( %u, %s, %s )\n", scope, debugstr_w(profile_name), debugstr_w(device_name) );
    if (!profile_name || !device_name)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return AssociateColorProfileWithDeviceW( NULL, profile_name, device_name );
}

BOOL WINAPI WcsDisassociateColorProfileFromDevice( WCS_PROFILE_MANAGEMENT_SCOPE scope,
                                                   PCWSTR profile_name, PCWSTR device_name )
{
    TRACE( "( %u, %s, %s )\n", scope, debugstr_w(profile_name), debugstr_w(device_name) );
    if (!profile_name || !device_name)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return DisassociateColorProfileFromDeviceW( NULL, profile_name, device_name );
}

BOOL WINAPI WcsEnumColorProfiles( WCS_PROFILE_MANAGEMENT_SCOPE scope, PENUMTYPEW record,
                                  PBYTE buffer, DWORD size, PDWORD number )
{
    DWORD buf_size = size;

    TRACE( "( %u, %p, %p, %lu, %p )\n", scope, record, buffer, size, number );
    if (!record || !buffer)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return EnumColorProfilesW( NULL, record, buffer, &buf_size, number );
}

BOOL WINAPI WcsCheckColors( HTRANSFORM transform, DWORD count, DWORD input_channels,
                            COLORDATATYPE input_type, DWORD input_size, PVOID input_data,
                            PBYTE results )
{
    FIXME( "( %p, %lu, %lu, %u, %lu, %p, %p ) stub\n",
           transform, count, input_channels, input_type, input_size, input_data, results );
    if (!transform || !input_data || !results)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    memset( results, 0, count );
    return TRUE;
}

BOOL WINAPI WcsTranslateColors( HTRANSFORM transform, DWORD count, DWORD input_channels,
                                COLORDATATYPE input_type, DWORD input_size, PVOID input_data,
                                DWORD output_channels, COLORDATATYPE output_type,
                                DWORD output_size, PVOID output_data )
{
    FIXME( "( %p, %lu, %lu, %u, %lu, %p, %lu, %u, %lu, %p ) stub\n",
           transform, count, input_channels, input_type, input_size, input_data,
           output_channels, output_type, output_size, output_data );
    if (!transform || !input_data || !output_data)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (input_channels == output_channels && input_type == output_type && output_size >= input_size)
    {
        memcpy( output_data, input_data, input_size );
        return TRUE;
    }
    memset( output_data, 0, output_size );
    return TRUE;
}

BOOL WINAPI WcsGpCanInstallOrUninstallProfiles( BOOL *can_install )
{
    TRACE( "( %p )\n", can_install );
    if (!can_install)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *can_install = TRUE;
    return TRUE;
}

BOOL WINAPI WcsSetDefaultColorProfile( WCS_PROFILE_MANAGEMENT_SCOPE scope, PCWSTR device_name,
                                       COLORPROFILETYPE profile_type, COLORPROFILESUBTYPE profile_subtype,
                                       DWORD profile_id, LPCWSTR profile_name )
{
    FIXME( "( %u, %s, %u, %u, %#lx, %s ) stub\n", scope, debugstr_w(device_name),
           profile_type, profile_subtype, profile_id, debugstr_w(profile_name) );
    return TRUE;
}

BOOL WINAPI WcsSetDefaultRenderingIntent( WCS_PROFILE_MANAGEMENT_SCOPE scope, DWORD intent )
{
    FIXME( "( %u, %lu ) stub\n", scope, intent );
    return TRUE;
}

BOOL WINAPI WcsSetUsePerUserProfiles( LPCWSTR device_name, DWORD device_class, BOOL use_per_user )
{
    FIXME( "( %s, %#lx, %d ) stub\n", debugstr_w(device_name), device_class, use_per_user );
    if (!device_name)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

/* Windows 10/11 ColorProfile* Display Association APIs */

HRESULT WINAPI ColorProfileAddDisplayAssociation( WCS_PROFILE_MANAGEMENT_SCOPE scope,
        PCWSTR profile_name, LUID target_adapter_id, UINT32 source_id,
        BOOL set_as_default, BOOL associate_as_advanced_color )
{
    FIXME( "( %u, %s, %lu:%ld, %u, %d, %d ) stub\n", scope, debugstr_w(profile_name),
           target_adapter_id.LowPart, target_adapter_id.HighPart, source_id,
           set_as_default, associate_as_advanced_color );
    if (!profile_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI ColorProfileRemoveDisplayAssociation( WCS_PROFILE_MANAGEMENT_SCOPE scope,
        PCWSTR profile_name, LUID target_adapter_id, UINT32 source_id,
        BOOL dissociate_advanced_color )
{
    FIXME( "( %u, %s, %lu:%ld, %u, %d ) stub\n", scope, debugstr_w(profile_name),
           target_adapter_id.LowPart, target_adapter_id.HighPart, source_id,
           dissociate_advanced_color );
    if (!profile_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI ColorProfileSetDisplayDefaultAssociation( WCS_PROFILE_MANAGEMENT_SCOPE scope,
        PCWSTR profile_name, COLORPROFILETYPE profile_type, COLORPROFILESUBTYPE profile_subtype,
        LUID target_adapter_id, UINT32 source_id )
{
    FIXME( "( %u, %s, %u, %u, %lu:%ld, %u ) stub\n", scope, debugstr_w(profile_name),
           profile_type, profile_subtype, target_adapter_id.LowPart, target_adapter_id.HighPart,
           source_id );
    return S_OK;
}

HRESULT WINAPI ColorProfileGetDisplayDefault( WCS_PROFILE_MANAGEMENT_SCOPE scope,
        LUID target_adapter_id, UINT32 source_id, COLORPROFILETYPE profile_type,
        COLORPROFILESUBTYPE profile_subtype, PWSTR *profile_name )
{
    static const WCHAR srgb_name[] = L"sRGB Color Space Profile.icm";
    PWSTR out;

    TRACE( "( %u, %lu:%ld, %u, %u, %u, %p )\n", scope, target_adapter_id.LowPart,
           target_adapter_id.HighPart, source_id, profile_type, profile_subtype, profile_name );
    if (!profile_name)
        return E_INVALIDARG;
    *profile_name = NULL;

    if (!(out = LocalAlloc( LMEM_FIXED, sizeof(srgb_name) )))
        return E_OUTOFMEMORY;
    memcpy( out, srgb_name, sizeof(srgb_name) );
    *profile_name = out;
    return S_OK;
}

HRESULT WINAPI ColorProfileGetDisplayList( WCS_PROFILE_MANAGEMENT_SCOPE scope,
        LUID target_adapter_id, UINT32 source_id, PWSTR **profile_list, PDWORD profile_count )
{
    TRACE( "( %u, %lu:%ld, %u, %p, %p )\n", scope, target_adapter_id.LowPart,
           target_adapter_id.HighPart, source_id, profile_list, profile_count );
    if (!profile_list || !profile_count)
        return E_INVALIDARG;
    *profile_list = NULL;
    *profile_count = 0;
    return S_OK;
}

HRESULT WINAPI ColorProfileGetDisplayUserScope( LUID target_adapter_id, UINT32 source_id,
        WCS_PROFILE_MANAGEMENT_SCOPE *scope )
{
    TRACE( "( %lu:%ld, %u, %p )\n", target_adapter_id.LowPart, target_adapter_id.HighPart,
           source_id, scope );
    if (!scope)
        return E_INVALIDARG;
    *scope = WCS_PROFILE_MANAGEMENT_SCOPE_SYSTEM_WIDE;
    return S_OK;
}

HRESULT WINAPI ColorProfileGetDeviceCapabilities( LUID target_adapter_id, UINT32 source_id,
        DWORD caps_type, DWORD output_size, void *output_data )
{
    FIXME( "( %lu:%ld, %u, %lu, %lu, %p ) stub\n", target_adapter_id.LowPart,
           target_adapter_id.HighPart, source_id, caps_type, output_size, output_data );
    if (!output_data || !output_size)
        return E_INVALIDARG;
    memset( output_data, 0, output_size );
    return S_OK;
}

/* Display, ColorCpl, Dccw, and Internal calibration/PS2 helpers */

HRESULT WINAPI OpenDisplay( PCWSTR display_name, DWORD access, DWORD flags, HANDLE *handle )
{
    FIXME( "( %s, %#lx, %#lx, %p ) stub\n", debugstr_w(display_name), access, flags, handle );
    if (!handle)
        return E_INVALIDARG;
    *handle = (HANDLE)0x1;
    return S_OK;
}

HRESULT WINAPI CloseDisplay( HANDLE handle )
{
    FIXME( "( %p ) stub\n", handle );
    return S_OK;
}

HRESULT WINAPI ColorCplInitialize( void )
{
    TRACE( "()\n" );
    return S_OK;
}

void WINAPI ColorCplUninitialize( void )
{
    TRACE( "()\n" );
}

HRESULT WINAPI ColorCplGetDefaultProfileScope( PCWSTR device_name, DWORD device_class,
        DWORD profile_subtype, WCS_PROFILE_MANAGEMENT_SCOPE *scope )
{
    TRACE( "( %s, %#lx, %#lx, %p )\n", debugstr_w(device_name), device_class, profile_subtype, scope );
    if (!scope)
        return E_INVALIDARG;
    *scope = WCS_PROFILE_MANAGEMENT_SCOPE_SYSTEM_WIDE;
    return S_OK;
}

HRESULT WINAPI ColorCplGetDefaultRenderingIntentScope( WCS_PROFILE_MANAGEMENT_SCOPE *scope )
{
    TRACE( "( %p )\n", scope );
    if (!scope)
        return E_INVALIDARG;
    *scope = WCS_PROFILE_MANAGEMENT_SCOPE_SYSTEM_WIDE;
    return S_OK;
}

HRESULT WINAPI ColorCplGetProfileProperties( PCWSTR profile_name, void *properties )
{
    FIXME( "( %s, %p ) stub\n", debugstr_w(profile_name), properties );
    if (!profile_name || !properties)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI ColorCplReleaseProfileProperties( void *properties )
{
    FIXME( "( %p ) stub\n", properties );
    return S_OK;
}

HRESULT WINAPI ColorCplHasSystemWideAssociationListChanged( PCWSTR device_name, DWORD device_class,
        BOOL *changed )
{
    TRACE( "( %s, %#lx, %p )\n", debugstr_w(device_name), device_class, changed );
    if (!changed)
        return E_INVALIDARG;
    *changed = FALSE;
    return S_OK;
}

HRESULT WINAPI ColorCplLoadAssociationList( PCWSTR device_name, DWORD device_class,
        DWORD flags, DWORD scope, void *list )
{
    FIXME( "( %s, %#lx, %#lx, %#lx, %p ) stub\n", debugstr_w(device_name), device_class, flags, scope, list );
    return list ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI ColorCplSaveAssociationList( PCWSTR device_name, DWORD device_class,
        DWORD flags, DWORD scope, void *list )
{
    FIXME( "( %s, %#lx, %#lx, %#lx, %p ) stub\n", debugstr_w(device_name), device_class, flags, scope, list );
    return list ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI ColorCplMergeAssociationLists( void *list1, void *list2 )
{
    FIXME( "( %p, %p ) stub\n", list1, list2 );
    return S_OK;
}

HRESULT WINAPI ColorCplOverwritePerUserAssociationList( PCWSTR device_name, DWORD device_class )
{
    FIXME( "( %s, %#lx ) stub\n", debugstr_w(device_name), device_class );
    return S_OK;
}

HRESULT WINAPI ColorCplResetSystemWideAssociationListChangedWarning( PCWSTR device_name,
        DWORD device_class )
{
    FIXME( "( %s, %#lx ) stub\n", debugstr_w(device_name), device_class );
    return S_OK;
}

HRESULT WINAPI ColorCplSetUsePerUserProfiles( PCWSTR device_name, DWORD device_class, BOOL use_per_user )
{
    FIXME( "( %s, %#lx, %d ) stub\n", debugstr_w(device_name), device_class, use_per_user );
    return S_OK;
}

HRESULT WINAPI DccwCreateDisplayProfileAssociationList( void **list )
{
    FIXME( "( %p ) stub\n", list );
    if (!list) return E_INVALIDARG;
    *list = NULL;
    return S_OK;
}

HRESULT WINAPI DccwReleaseDisplayProfileAssociationList( void *list )
{
    FIXME( "( %p ) stub\n", list );
    return S_OK;
}

HRESULT WINAPI DccwGetDisplayProfileAssociationList( PCWSTR device_name, void *list, DWORD *count )
{
    FIXME( "( %s, %p, %p ) stub\n", debugstr_w(device_name), list, count );
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI DccwSetDisplayProfileAssociationList( PCWSTR device_name, void *list, DWORD count )
{
    FIXME( "( %s, %p, %lu ) stub\n", debugstr_w(device_name), list, count );
    return S_OK;
}

HRESULT WINAPI DccwGetGamutSize( PCWSTR profile_name, double *size )
{
    FIXME( "( %s, %p ) stub\n", debugstr_w(profile_name), size );
    if (!size) return E_INVALIDARG;
    *size = 0.0;
    return S_OK;
}

BOOL WINAPI DeviceRenameEvent( PCWSTR old_name, PCWSTR new_name, DWORD flags )
{
    FIXME( "( %s, %s, %#lx ) stub\n", debugstr_w(old_name), debugstr_w(new_name), flags );
    return TRUE;
}

HRESULT WINAPI GetCalibrationDataFromProfile( HPROFILE profile, void *buffer, DWORD *size )
{
    FIXME( "( %p, %p, %p ) stub\n", profile, buffer, size );
    if (size) *size = 0;
    return E_NOTIMPL;
}

BOOL WINAPI InternalGetAppliedGDIGammaRamp( PCWSTR device_name, void *ramp )
{
    WORD *r = ramp;
    unsigned int i;

    TRACE( "( %s, %p )\n", debugstr_w(device_name), ramp );
    if (!ramp)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    for (i = 0; i < 256; ++i)
    {
        WORD v = (WORD)(i * 257);
        r[i] = v;
        r[256 + i] = v;
        r[512 + i] = v;
    }
    return TRUE;
}

BOOL WINAPI InternalGetAppliedGammaRamp( PCWSTR device_name, void *ramp )
{
    return InternalGetAppliedGDIGammaRamp( device_name, ramp );
}

HRESULT WINAPI InternalGetChromaticAdaptationMatrixForDisplay( PCWSTR device_name,
        void *matrix, void *param3, void *param4 )
{
    FIXME( "( %s, %p, %p, %p ) stub\n", debugstr_w(device_name), matrix, param3, param4 );
    return E_NOTIMPL;
}

BOOL WINAPI InternalGetDeviceConfig( PCWSTR device_name, DWORD device_class, DWORD config_type,
        DWORD flags, void *data, DWORD *size )
{
    FIXME( "( %s, %#lx, %#lx, %#lx, %p, %p ) stub\n",
           debugstr_w(device_name), device_class, config_type, flags, data, size );
    if (size) *size = 0;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI InternalSetDeviceConfig( PCWSTR device_name, DWORD device_class, DWORD config_type,
        DWORD flags, void *data, DWORD size )
{
    FIXME( "( %s, %#lx, %#lx, %#lx, %p, %lu ) stub\n",
           debugstr_w(device_name), device_class, config_type, flags, data, size );
    return TRUE;
}

DWORD WINAPI InternalGetDeviceGammaCapability( PCWSTR device_name )
{
    TRACE( "( %s )\n", debugstr_w(device_name) );
    return 0;
}

BOOL WINAPI InternalGetPS2CSAFromLCS( LPLOGCOLORSPACEW lcs, PBYTE buffer, PDWORD size, PBOOL binary )
{
    FIXME( "( %p, %p, %p, %p ) stub\n", lcs, buffer, size, binary );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI InternalGetPS2ColorRenderingDictionary( HPROFILE profile, DWORD intent, PBYTE buffer,
        PDWORD size, PBOOL binary )
{
    return GetPS2ColorRenderingDictionary( profile, intent, buffer, size, binary );
}

BOOL WINAPI InternalGetPS2ColorRenderingDictionary2( HPROFILE profile, DWORD intent, DWORD flags,
        PBYTE buffer, PDWORD size, PBOOL binary )
{
    return GetPS2ColorRenderingDictionary( profile, intent, buffer, size, binary );
}

BOOL WINAPI InternalGetPS2ColorSpaceArray( HPROFILE profile, DWORD intent, DWORD type, PBYTE buffer,
        PDWORD size, PBOOL binary )
{
    return GetPS2ColorSpaceArray( profile, intent, type, buffer, size, binary );
}

BOOL WINAPI InternalGetPS2ColorSpaceArray2( HPROFILE profile, DWORD intent, DWORD type, DWORD flags,
        PBYTE buffer, PDWORD size, PBOOL binary )
{
    return GetPS2ColorSpaceArray( profile, intent, type, buffer, size, binary );
}

BOOL WINAPI InternalGetPS2PreviewCRD( HPROFILE src, HPROFILE dst, DWORD intent, PBYTE buffer,
        PDWORD size, PBOOL binary )
{
    FIXME( "( %p, %p, %lu, %p, %p, %p ) stub\n", src, dst, intent, buffer, size, binary );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI InternalGetPS2PreviewCRD2( HPROFILE src, HPROFILE dst, DWORD intent, DWORD flags,
        void *param5, PBYTE buffer, PDWORD size, PBOOL binary )
{
    FIXME( "( %p, %p, %lu, %#lx, %p, %p, %p, %p ) stub\n",
           src, dst, intent, flags, param5, buffer, size, binary );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI InternalRefreshCalibration( PCWSTR device_name, DWORD flags )
{
    FIXME( "( %s, %#lx ) stub\n", debugstr_w(device_name), flags );
    return TRUE;
}

HRESULT WINAPI InternalRefreshCalibrationFromColorServer( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI InternalSetAccessibilityColorMatrix( const void *matrix )
{
    FIXME( "( %p ) stub\n", matrix );
    return matrix ? S_OK : E_INVALIDARG;
}

BOOL WINAPI InternalSetDeviceGDIGammaRamp( PCWSTR device_name, DWORD flags, const void *ramp )
{
    FIXME( "( %s, %#lx, %p ) stub\n", debugstr_w(device_name), flags, ramp );
    return ramp != NULL;
}

BOOL WINAPI InternalSetDeviceGammaRamp( PCWSTR device_name, DWORD flags, const void *ramp )
{
    FIXME( "( %s, %#lx, %p ) stub\n", debugstr_w(device_name), flags, ramp );
    return ramp != NULL;
}

HRESULT WINAPI InternalSetDeviceTemperature( PCWSTR device_name, DWORD temp, DWORD flags, DWORD reserved )
{
    FIXME( "( %s, %lu, %#lx, %#lx ) stub\n", debugstr_w(device_name), temp, flags, reserved );
    return S_OK;
}

BOOL WINAPI InternalWcsAssociateColorProfileWithDevice( WCS_PROFILE_MANAGEMENT_SCOPE scope,
        PCWSTR profile_name, PCWSTR device_name, DWORD flags, BOOL set_default )
{
    TRACE( "( %u, %s, %s, %#lx, %d )\n", scope, debugstr_w(profile_name),
           debugstr_w(device_name), flags, set_default );
    return WcsAssociateColorProfileWithDevice( scope, profile_name, device_name );
}

BOOL WINAPI InternalWcsDisassociateColorProfileWithDevice( WCS_PROFILE_MANAGEMENT_SCOPE scope,
        PCWSTR profile_name, PCWSTR device_name, DWORD flags )
{
    TRACE( "( %u, %s, %s, %#lx )\n", scope, debugstr_w(profile_name),
           debugstr_w(device_name), flags );
    return WcsDisassociateColorProfileFromDevice( scope, profile_name, device_name );
}
