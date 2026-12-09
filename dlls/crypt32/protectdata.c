/*
 * Copyright 2005 Kees Cook <kees@outflux.net>
 * Copyright 2026 Kombucha Contributors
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
#include "wincrypt.h"
#include "dpapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypt);

/***************************************************************************
 * CryptProtectData     [CRYPT32.@]
 *
 * Generate Cipher data from given Plain and Entropy data.
 */
BOOL WINAPI CryptProtectData(DATA_BLOB *pDataIn,
                             LPCWSTR szDataDescr,
                             DATA_BLOB *pOptionalEntropy,
                             PVOID pvReserved,
                             CRYPTPROTECT_PROMPTSTRUCT *pPromptStruct,
                             DWORD dwFlags,
                             DATA_BLOB *pDataOut)
{
    BOOL ret;

    TRACE("(%p, %s, %p, %p, %p, %#lx, %p)\n", pDataIn, debugstr_w(szDataDescr),
          pOptionalEntropy, pvReserved, pPromptStruct, dwFlags, pDataOut);

    ret = CryptProtectDataNoUI(pDataIn, szDataDescr, pOptionalEntropy, pvReserved,
                               pPromptStruct, dwFlags, NULL, 0, pDataOut);
    if (ret)
        SetLastError(ERROR_SUCCESS);
    return ret;
}

/***************************************************************************
 * CryptUnprotectData   [CRYPT32.@]
 *
 * Generate Plain data and Description from given Cipher and Entropy data.
 */
BOOL WINAPI CryptUnprotectData(DATA_BLOB *pDataIn,
                               LPWSTR *ppszDataDescr,
                               DATA_BLOB *pOptionalEntropy,
                               PVOID pvReserved,
                               CRYPTPROTECT_PROMPTSTRUCT *pPromptStruct,
                               DWORD dwFlags,
                               DATA_BLOB *pDataOut)
{
    TRACE("(%p, %p, %p, %p, %p, %#lx, %p)\n", pDataIn, ppszDataDescr,
          pOptionalEntropy, pvReserved, pPromptStruct, dwFlags, pDataOut);

    return CryptUnprotectDataNoUI(pDataIn, ppszDataDescr, pOptionalEntropy, pvReserved,
                                  pPromptStruct, dwFlags, NULL, 0, pDataOut);
}
