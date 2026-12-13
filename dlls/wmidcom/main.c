/*
 * WMI DCOM protocol handler for Management Infrastructure (MI)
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
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "guiddef.h"
#include "wine/asm.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wmidcom);

struct CCritSec
{
    CRITICAL_SECTION cs;
};

struct CAutoSetActivityId
{
    GUID prev_activity_id;
    BOOL is_set;
};

typedef struct _MI_Application
{
    uint64_t reserved1;
    ptrdiff_t reserved2;
    const void *ft;
} MI_Application;

DEFINE_THISCALL_WRAPPER(WMIDCOM_CCritSec_ctor, 4)
struct CCritSec * __thiscall WMIDCOM_CCritSec_ctor(struct CCritSec *this)
{
    TRACE("(%p)\n", this);
    if (this) InitializeCriticalSection(&this->cs);
    return this;
}

DEFINE_THISCALL_WRAPPER(WMIDCOM_CCritSec_dtor, 4)
void __thiscall WMIDCOM_CCritSec_dtor(struct CCritSec *this)
{
    TRACE("(%p)\n", this);
    if (this) DeleteCriticalSection(&this->cs);
}

DEFINE_THISCALL_WRAPPER(WMIDCOM_CAutoSetActivityId_assign, 8)
struct CAutoSetActivityId * __thiscall WMIDCOM_CAutoSetActivityId_assign(struct CAutoSetActivityId *this,
        const struct CAutoSetActivityId *other)
{
    TRACE("(%p, %p)\n", this, other);
    if (this && other && this != other)
        memcpy(this, other, sizeof(*this));
    return this;
}

DEFINE_THISCALL_WRAPPER(WMIDCOM_CCritSec_assign, 8)
struct CCritSec * __thiscall WMIDCOM_CCritSec_assign(struct CCritSec *this, const struct CCritSec *other)
{
    TRACE("(%p, %p)\n", this, other);
    if (this && other && this != other)
        memcpy(this, other, sizeof(*this));
    return this;
}

unsigned int __cdecl MI_Application_InitializeV1(unsigned int flags, const WCHAR *application_id,
        void **extended_error, MI_Application *application)
{
    FIXME("(%#x, %s, %p, %p)\n", flags, debugstr_w(application_id), extended_error, application);
    if (extended_error) *extended_error = NULL;
    if (!application) return 4; /* MI_RESULT_INVALID_PARAMETER */
    memset(application, 0, sizeof(*application));
    if (flags != 0) return 4;
    return 7; /* MI_RESULT_NOT_SUPPORTED */
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
