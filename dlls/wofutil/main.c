/*
 * Copyright 2022 Hans Leidekker for CodeWeavers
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
#include "wofapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wofutil);

HRESULT WINAPI WofIsExternalFile( const WCHAR *path, BOOL *result, ULONG *provider, void *ptr, ULONG *length )
{
    FIXME( "%s, %p, %p, %p, %p\n", debugstr_w(path), result, provider, ptr, length );
    if (result) *result = FALSE;
    if (provider) *provider = 0;
    if (length) *length = 0;
    return S_OK;
}

BOOL WINAPI WofShouldCompressBinaries( const WCHAR *volume, ULONG *alg )
{
    FIXME( "%s, %p\n", debugstr_w(volume), alg );
    return FALSE;
}

HRESULT WINAPI WofEnumEntries( const WCHAR *volume, ULONG provider, void *callback, void *user_data )
{
    FIXME( "%s, %lu, %p, %p stub\n", debugstr_w(volume), provider, callback, user_data );
    if (!volume || !callback) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WofFileEnumFiles( const WCHAR *volume, ULONG algorithm, void *callback, void *user_data )
{
    FIXME( "%s, %lu, %p, %p stub\n", debugstr_w(volume), algorithm, callback, user_data );
    if (!volume || !callback) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WofGetDriverVersion( HANDLE file_or_volume, ULONG provider, ULONG *wof_version )
{
    FIXME( "%p, %lu, %p stub\n", file_or_volume, provider, wof_version );
    if (!wof_version) return E_INVALIDARG;
    *wof_version = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WofSetFileDataLocation( HANDLE file, ULONG provider, void *external_file_info, ULONG length )
{
    FIXME( "%p, %lu, %p, %lu stub\n", file, provider, external_file_info, length );
    return E_NOTIMPL;
}

HRESULT WINAPI WofWimAddEntry( const WCHAR *volume, const WCHAR *wim_path, DWORD wim_type,
        DWORD image_index, LARGE_INTEGER *data_source_id )
{
    FIXME( "%s, %s, %lu, %lu, %p stub\n", debugstr_w(volume), debugstr_w(wim_path),
            wim_type, image_index, data_source_id );
    if (data_source_id) data_source_id->QuadPart = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WofWimEnumFiles( const WCHAR *volume, LARGE_INTEGER data_source_id,
        void *callback, void *user_data )
{
    FIXME( "%s, %I64x, %p, %p stub\n", debugstr_w(volume), data_source_id.QuadPart, callback, user_data );
    if (!volume || !callback) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WofWimRemoveEntry( const WCHAR *volume, LARGE_INTEGER data_source_id )
{
    FIXME( "%s, %I64x stub\n", debugstr_w(volume), data_source_id.QuadPart );
    return E_NOTIMPL;
}

HRESULT WINAPI WofWimSuspendEntry( const WCHAR *volume, LARGE_INTEGER data_source_id )
{
    FIXME( "%s, %I64x stub\n", debugstr_w(volume), data_source_id.QuadPart );
    return E_NOTIMPL;
}

HRESULT WINAPI WofWimUpdateEntry( const WCHAR *volume, LARGE_INTEGER data_source_id, const WCHAR *new_wim_path )
{
    FIXME( "%s, %I64x, %s stub\n", debugstr_w(volume), data_source_id.QuadPart, debugstr_w(new_wim_path) );
    return E_NOTIMPL;
}
