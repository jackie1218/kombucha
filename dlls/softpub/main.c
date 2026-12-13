/*
 * Softpub Trust Provider Helpers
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(softpub);

BOOL WINAPI SoftpubFreeDefUsageCallData(const char *usage_oid, void *def_usage)
{
    FIXME("(%s, %p): stub\n", debugstr_a(usage_oid), def_usage);
    return TRUE;
}

BOOL WINAPI SoftpubLoadDefUsageCallData(const char *usage_oid, void *def_usage)
{
    FIXME("(%s, %p): stub\n", debugstr_a(usage_oid), def_usage);
    return FALSE;
}

BOOL WINAPI AddPersonalTrustDBPages(void *lparam, DWORD flags, void *add_page_fn)
{
    FIXME("(%p, %#lx, %p): stub\n", lparam, flags, add_page_fn);
    return TRUE;
}

HRESULT WINAPI OfficeCleanupPolicy(void *provdata)
{
    FIXME("(%p): stub\n", provdata);
    return S_OK;
}

HRESULT WINAPI OfficeInitializePolicy(void *provdata)
{
    FIXME("(%p): stub\n", provdata);
    return S_OK;
}

HRESULT WINAPI SoftpubDumpStructure(void *provdata)
{
    FIXME("(%p): stub\n", provdata);
    return S_OK;
}
