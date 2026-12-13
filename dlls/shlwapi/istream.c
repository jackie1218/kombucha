/*
 * SHLWAPI IStream functions
 *
 * Copyright 2002 Jon Griffiths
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
#include <string.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnls.h"
#define NO_SHLWAPI_REG
#define NO_SHLWAPI_PATH
#include "shlwapi.h"
#include "shlobj.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(shell);

/*************************************************************************
 * @       [SHLWAPI.166]
 *
 * Determine if a stream has 0 length.
 *
 * PARAMS
 *  lpStream [I] IStream object
 *
 * RETURNS
 *  TRUE:  If the stream has 0 length
 *  FALSE: Otherwise.
 */
BOOL WINAPI SHIsEmptyStream(IStream *lpStream)
{
  STATSTG statstg;
  BOOL bRet = TRUE;

  TRACE("(%p)\n", lpStream);

  memset(&statstg, 0, sizeof(statstg));

  if(SUCCEEDED(IStream_Stat(lpStream, &statstg, 1)))
  {
    if(statstg.cbSize.QuadPart)
      bRet = FALSE; /* Non-Zero */
  }
  else
  {
    DWORD dummy, read_len;

    /* Try to read from the stream */
    if (SUCCEEDED(IStream_Read(lpStream, &dummy, sizeof(dummy), &read_len)) && read_len == sizeof(dummy))
    {
      LARGE_INTEGER zero;
      zero.QuadPart = 0;

      IStream_Seek(lpStream, zero, 0, NULL);
      bRet = FALSE; /* Non-Zero */
    }
  }
  return bRet;
}

/*************************************************************************
 * IStream_ReadPidl    [SHLWAPI.512]
 */
HRESULT WINAPI IStream_ReadPidl(IStream *pstm, LPITEMIDLIST *ppidlOut)
{
    DWORD cb = 0, read = 0;
    LPITEMIDLIST pidl;
    HRESULT hr;

    TRACE("(%p, %p)\n", pstm, ppidlOut);

    if (!pstm || !ppidlOut)
        return E_INVALIDARG;

    *ppidlOut = NULL;
    hr = IStream_Read(pstm, &cb, sizeof(cb), &read);
    if (FAILED(hr))
        return hr;
    if (read != sizeof(cb) || cb < sizeof(USHORT))
        return E_FAIL;

    pidl = CoTaskMemAlloc(cb);
    if (!pidl)
        return E_OUTOFMEMORY;

    hr = IStream_Read(pstm, pidl, cb, &read);
    if (FAILED(hr) || read != cb)
    {
        CoTaskMemFree(pidl);
        return FAILED(hr) ? hr : E_FAIL;
    }

    *ppidlOut = pidl;
    return S_OK;
}

/*************************************************************************
 * IStream_WritePidl    [SHLWAPI.513]
 */
HRESULT WINAPI IStream_WritePidl(IStream *pstm, PCUIDLIST_RELATIVE pidl)
{
    const SHITEMID *item;
    DWORD cb = sizeof(USHORT);
    HRESULT hr;

    TRACE("(%p, %p)\n", pstm, pidl);

    if (!pstm || !pidl)
        return E_INVALIDARG;

    item = &pidl->mkid;
    while (item->cb)
    {
        cb += item->cb;
        item = (const SHITEMID *)((const BYTE *)item + item->cb);
    }

    hr = IStream_Write(pstm, &cb, sizeof(cb), NULL);
    if (FAILED(hr))
        return hr;

    return IStream_Write(pstm, pidl, cb, NULL);
}
