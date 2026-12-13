/*
 * Microsoft Delta Compression Library (msdelta)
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
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msdelta);

typedef LONGLONG DELTA_FLAG_TYPE;
typedef LONGLONG DELTA_FILE_TYPE;

typedef struct _DELTA_INPUT
{
    union
    {
        LPCVOID lpcStart;
        LPVOID lpStart;
    };
    SIZE_T uSize;
    BOOL Editable;
} DELTA_INPUT;

typedef struct _DELTA_OUTPUT
{
    LPVOID lpStart;
    SIZE_T uSize;
} DELTA_OUTPUT, *LPDELTA_OUTPUT;

BOOL WINAPI DeltaFree(void *memory)
{
    TRACE("(%p)\n", memory);
    if (!memory) return TRUE;
    return HeapFree(GetProcessHeap(), 0, memory);
}

BOOL WINAPI ApplyDeltaA(DELTA_FLAG_TYPE flags, LPCSTR source_name, LPCSTR delta_name, LPCSTR target_name)
{
    FIXME("(%I64x, %s, %s, %s): stub\n", flags, debugstr_a(source_name), debugstr_a(delta_name), debugstr_a(target_name));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI ApplyDeltaW(DELTA_FLAG_TYPE flags, LPCWSTR source_name, LPCWSTR delta_name, LPCWSTR target_name)
{
    FIXME("(%I64x, %s, %s, %s): stub\n", flags, debugstr_w(source_name), debugstr_w(delta_name), debugstr_w(target_name));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI ApplyDeltaB(DELTA_FLAG_TYPE flags, DELTA_INPUT source, DELTA_INPUT delta, LPDELTA_OUTPUT target)
{
    FIXME("(%I64x, %p/%Iu, %p/%Iu, %p): stub\n", flags, source.lpcStart, source.uSize, delta.lpcStart, delta.uSize, target);
    if (target) { target->lpStart = NULL; target->uSize = 0; }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI ApplyDeltaGetReverseB(DELTA_FLAG_TYPE flags, DELTA_INPUT source, DELTA_INPUT delta,
                                  LPDELTA_OUTPUT target, LPDELTA_OUTPUT reverse, void *reserved)
{
    FIXME("(%I64x, %p/%Iu, %p/%Iu, %p, %p, %p): stub\n",
          flags, source.lpcStart, source.uSize, delta.lpcStart, delta.uSize, target, reverse, reserved);
    if (target) { target->lpStart = NULL; target->uSize = 0; }
    if (reverse) { reverse->lpStart = NULL; reverse->uSize = 0; }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI ApplyDeltaProvidedB(DELTA_FLAG_TYPE flags, DELTA_INPUT source, DELTA_INPUT delta,
                                void *target, SIZE_T target_size)
{
    FIXME("(%I64x, %p/%Iu, %p/%Iu, %p, %Iu): stub\n",
          flags, source.lpcStart, source.uSize, delta.lpcStart, delta.uSize, target, target_size);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI CreateDeltaA(DELTA_FILE_TYPE file_type_set, DELTA_FLAG_TYPE set_flags, DELTA_FLAG_TYPE reset_flags,
                         LPCSTR source_name, LPCSTR target_name, LPCSTR source_opts, LPCSTR target_opts,
                         DELTA_INPUT global_opts, const FILETIME *target_time, UINT hash_alg_id, LPCSTR delta_name)
{
    FIXME("(%I64x, %I64x, %I64x, %s, %s, %s): stub\n",
          file_type_set, set_flags, reset_flags, debugstr_a(source_name), debugstr_a(target_name), debugstr_a(delta_name));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI CreateDeltaW(DELTA_FILE_TYPE file_type_set, DELTA_FLAG_TYPE set_flags, DELTA_FLAG_TYPE reset_flags,
                         LPCWSTR source_name, LPCWSTR target_name, LPCWSTR source_opts, LPCWSTR target_opts,
                         DELTA_INPUT global_opts, const FILETIME *target_time, UINT hash_alg_id, LPCWSTR delta_name)
{
    FIXME("(%I64x, %I64x, %I64x, %s, %s, %s): stub\n",
          file_type_set, set_flags, reset_flags, debugstr_w(source_name), debugstr_w(target_name), debugstr_w(delta_name));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI CreateDeltaB(DELTA_FILE_TYPE file_type_set, DELTA_FLAG_TYPE set_flags, DELTA_FLAG_TYPE reset_flags,
                         DELTA_INPUT source, DELTA_INPUT target, DELTA_INPUT source_opts, DELTA_INPUT target_opts,
                         DELTA_INPUT global_opts, const FILETIME *target_time, UINT hash_alg_id, LPDELTA_OUTPUT delta)
{
    FIXME("(%I64x, %I64x, %I64x, %p/%Iu, %p/%Iu, %p): stub\n",
          file_type_set, set_flags, reset_flags, source.lpcStart, source.uSize, target.lpcStart, target.uSize, delta);
    if (delta) { delta->lpStart = NULL; delta->uSize = 0; }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI DeltaNormalizeProvidedB(DELTA_FILE_TYPE file_type_set, DELTA_FLAG_TYPE normalize_flags,
                                    DELTA_INPUT normalize_opts, void *source, SIZE_T source_size)
{
    FIXME("(%I64x, %I64x, %p/%Iu, %p, %Iu): stub\n",
          file_type_set, normalize_flags, normalize_opts.lpcStart, normalize_opts.uSize, source, source_size);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetDeltaInfoA(LPCSTR delta_name, void *header_info)
{
    FIXME("(%s, %p): stub\n", debugstr_a(delta_name), header_info);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetDeltaInfoW(LPCWSTR delta_name, void *header_info)
{
    FIXME("(%s, %p): stub\n", debugstr_w(delta_name), header_info);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetDeltaInfoB(DELTA_INPUT delta, void *header_info)
{
    FIXME("(%p/%Iu, %p): stub\n", delta.lpcStart, delta.uSize, header_info);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetDeltaSignatureA(DELTA_FILE_TYPE file_type_set, UINT hash_alg_id, LPCSTR source_name, void *hash)
{
    FIXME("(%I64x, %#x, %s, %p): stub\n", file_type_set, hash_alg_id, debugstr_a(source_name), hash);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetDeltaSignatureW(DELTA_FILE_TYPE file_type_set, UINT hash_alg_id, LPCWSTR source_name, void *hash)
{
    FIXME("(%I64x, %#x, %s, %p): stub\n", file_type_set, hash_alg_id, debugstr_w(source_name), hash);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetDeltaSignatureB(DELTA_FILE_TYPE file_type_set, UINT hash_alg_id, DELTA_INPUT source, void *hash)
{
    FIXME("(%I64x, %#x, %p/%Iu, %p): stub\n", file_type_set, hash_alg_id, source.lpcStart, source.uSize, hash);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
