/*
 * Smart Card Common Dialogs (scarddlg.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(scarddlg);

LONG WINAPI GetOpenCardNameA(void *dlg)
{
    FIXME("(%p) stub\n", dlg);

    if (!dlg)
        return SCARD_E_INVALID_PARAMETER;
    return SCARD_E_NO_READERS_AVAILABLE;
}

LONG WINAPI GetOpenCardNameW(void *dlg)
{
    FIXME("(%p) stub\n", dlg);

    if (!dlg)
        return SCARD_E_INVALID_PARAMETER;
    return SCARD_E_NO_READERS_AVAILABLE;
}

LONG WINAPI SCardDlgExtendedError(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

LONG WINAPI SCardUIDlgSelectCardA(void *dlg)
{
    FIXME("(%p) stub\n", dlg);

    if (!dlg)
        return SCARD_E_INVALID_PARAMETER;
    return SCARD_E_NO_READERS_AVAILABLE;
}

LONG WINAPI SCardUIDlgSelectCardW(void *dlg)
{
    FIXME("(%p) stub\n", dlg);

    if (!dlg)
        return SCARD_E_INVALID_PARAMETER;
    return SCARD_E_NO_READERS_AVAILABLE;
}
