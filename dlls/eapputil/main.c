/*
 * EAP Peer Utility Library
 *
 * Copyright 2026 Wine contributors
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
#include "winreg.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(eapputil);

static LONG winre_refcount;
static BYTE winre_shared_context[256];

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetActivationFactory(void *class_id, void **factory)
{
    TRACE("(%p, %p)\n", class_id, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

void WINAPI EapConvertHostToWireFormat16(WORD value, BYTE *wire)
{
    TRACE("(%u, %p)\n", value, wire);
    if (!wire)
        return;
    wire[0] = (BYTE)(value >> 8);
    wire[1] = (BYTE)(value & 0xff);
}

void WINAPI EapConvertHostToWireFormat24(DWORD value, BYTE *wire)
{
    TRACE("(%lu, %p)\n", value, wire);
    if (!wire)
        return;
    wire[0] = (BYTE)((value >> 16) & 0xff);
    wire[1] = (BYTE)((value >> 8) & 0xff);
    wire[2] = (BYTE)(value & 0xff);
}

void WINAPI EapConvertHostToWireFormat32(DWORD value, BYTE *wire)
{
    TRACE("(%lu, %p)\n", value, wire);
    if (!wire)
        return;
    wire[0] = (BYTE)((value >> 24) & 0xff);
    wire[1] = (BYTE)((value >> 16) & 0xff);
    wire[2] = (BYTE)((value >> 8) & 0xff);
    wire[3] = (BYTE)(value & 0xff);
}

WORD WINAPI EapConvertWireToHostFormat16(const BYTE *wire)
{
    TRACE("(%p)\n", wire);
    if (!wire)
        return 0;
    return ((WORD)wire[0] << 8) | (WORD)wire[1];
}

DWORD WINAPI EapConvertWireToHostFormat24(const BYTE *wire)
{
    TRACE("(%p)\n", wire);
    if (!wire)
        return 0;
    return ((DWORD)wire[0] << 16) | ((DWORD)wire[1] << 8) | (DWORD)wire[2];
}

DWORD WINAPI EapConvertWireToHostFormat32(const BYTE *wire)
{
    TRACE("(%p)\n", wire);
    if (!wire)
        return 0;
    return ((DWORD)wire[0] << 24) | ((DWORD)wire[1] << 16) |
           ((DWORD)wire[2] << 8) | (DWORD)wire[3];
}

void WINAPI EapHostWinREAcquire(void)
{
    TRACE("()\n");
    InterlockedIncrement(&winre_refcount);
}

void WINAPI EapHostWinRECleanup(void)
{
    TRACE("()\n");
    InterlockedExchange(&winre_refcount, 0);
}

void * WINAPI EapHostWinREGetSharedContext(void)
{
    TRACE("()\n");
    return winre_shared_context;
}

void WINAPI EapHostWinREReleaseAndArmIdle(void)
{
    TRACE("()\n");
    if (InterlockedDecrement(&winre_refcount) < 0)
        InterlockedExchange(&winre_refcount, 0);
}

BOOL WINAPI EapUseLegacyTlsStack(void)
{
    DWORD val = 0, size = sizeof(val);
    LSTATUS st;

    TRACE("()\n");
    st = RegGetValueW(HKEY_LOCAL_MACHINE,
                      L"SYSTEM\\CurrentControlSet\\Services\\EapHost\\Configuration",
                      L"UseLegacyTlsStack", RRF_RT_REG_DWORD, NULL, &val, &size);
    return (st == ERROR_SUCCESS && val != 0);
}
