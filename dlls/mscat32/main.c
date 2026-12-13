/*
 * Microsoft Catalog API (mscat32.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(wintrust);

BOOL WINAPI CryptCATVerifyMember(HANDLE catalog, void *member, HANDLE file)
{
    FIXME("(%p, %p, %p) stub\n", catalog, member, file);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI CatalogCompactHashDatabase(LPCWSTR db_path, LPCWSTR arg2, LPCWSTR arg3, LPCWSTR arg4)
{
    FIXME("(%s, %s, %s, %s) stub\n", debugstr_w(db_path), debugstr_w(arg2), debugstr_w(arg3), debugstr_w(arg4));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

void * WINAPI CryptCATCDFEnumAttributes(void *cdf, void *member, void *prev_attr, void *parse_error)
{
    FIXME("(%p, %p, %p, %p) stub\n", cdf, member, prev_attr, parse_error);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

void * WINAPI CryptCATCDFEnumMembers(void *cdf, void *prev_member, void *parse_error)
{
    FIXME("(%p, %p, %p) stub\n", cdf, prev_member, parse_error);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

void * WINAPI CryptCATCDFEnumAttributesWithCDFTag(void *cdf, LPWSTR member_tag, void *member,
        void *prev_attr, void *parse_error)
{
    FIXME("(%p, %s, %p, %p, %p) stub\n", cdf, debugstr_w(member_tag), member, prev_attr, parse_error);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

LPWSTR WINAPI CryptCATCDFEnumMembersByCDFTag(void *cdf, LPWSTR prev_member_tag,
        void *parse_error, void **member, BOOL continue_on_error)
{
    FIXME("(%p, %s, %p, %p, %d) stub\n", cdf, debugstr_w(prev_member_tag),
            parse_error, member, continue_on_error);
    if (member) *member = NULL;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}
