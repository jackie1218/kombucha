/*
 * Windows ICU Grouping & Sort Helpers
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

WINE_DEFAULT_DEBUG_CHANNEL(icu);

BOOL WINAPI CloseDefaultICUGroupingLetters(void *handle, void *reserved)
{
    FIXME("(%p, %p): stub\n", handle, reserved);
    return TRUE;
}

HRESULT WINAPI GetDefaultICUGroupingLetters(LPCWSTR locale, void **letters, DWORD *count)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(locale), letters, count);
    if (letters) *letters = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI GetICUGroupingLetter(void *handle, LPCWSTR str, int len, void *out_letter)
{
    FIXME("(%p, %s, %d, %p): stub\n", handle, debugstr_wn(str, len), len, out_letter);
    return E_NOTIMPL;
}

BOOL WINAPI SortCloseHandle(HANDLE handle)
{
    FIXME("(%p): stub\n", handle);
    return TRUE;
}

HRESULT WINAPI SortGetHandle(LPCWSTR locale, DWORD flags, HANDLE *handle)
{
    FIXME("(%s, %#lx, %p): stub\n", debugstr_w(locale), flags, handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

int WINAPI SortGetSearchKey(HANDLE handle, DWORD flags, LPCWSTR src, int src_len, BYTE *dst, int dst_len)
{
    FIXME("(%p, %#lx, %s, %d, %p, %d): stub\n", handle, flags, debugstr_wn(src, src_len), src_len, dst, dst_len);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}
