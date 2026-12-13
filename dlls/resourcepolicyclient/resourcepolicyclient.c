/*
 * Resource Policy Client (resourcepolicyclient.dll)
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
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(respolicy);

#define SUBSCRIPTION_MAGIC 0x52504353U /* 'RPCS' */

struct interruptive_ui_subscription
{
    DWORD magic;
    void *callback;
    void *context;
};

HRESULT WINAPI CreateGameConfigStoreClient(void **client)
{
    TRACE("(%p)\n", client);

    if (!client)
        return E_INVALIDARG;

    *client = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateResourcePolicyEngineClient(void *param, void **client)
{
    TRACE("(%p, %p)\n", param, client);

    if (!client)
        return E_INVALIDARG;

    *client = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateResourcePolicyStoreClient(void **client)
{
    TRACE("(%p)\n", client);

    if (!client)
        return E_INVALIDARG;

    *client = NULL;
    return E_NOTIMPL;
}

void WINAPI FreeGameConfigStoreClient(BOOL force)
{
    TRACE("(%d)\n", force);
}

void WINAPI FreeResourcePolicyStoreClient(BOOL force)
{
    TRACE("(%d)\n", force);
}

HRESULT WINAPI InterruptiveUIStateChanged_Subscribe(void *callback, void *context, void **subscription)
{
    struct interruptive_ui_subscription *sub;

    TRACE("(%p, %p, %p)\n", callback, context, subscription);

    if (!callback || !subscription)
        return E_INVALIDARG;

    *subscription = NULL;

    sub = calloc(1, sizeof(*sub));
    if (!sub)
        return E_OUTOFMEMORY;

    sub->magic = SUBSCRIPTION_MAGIC;
    sub->callback = callback;
    sub->context = context;
    *subscription = sub;
    return S_OK;
}

HRESULT WINAPI InterruptiveUIStateChanged_Unsubscribe(void *subscription)
{
    struct interruptive_ui_subscription *sub = subscription;

    TRACE("(%p)\n", subscription);

    if (!sub || sub->magic != SUBSCRIPTION_MAGIC)
        return E_INVALIDARG;

    sub->magic = 0;
    free(sub);
    return S_OK;
}

HRESULT WINAPI QueryApplicationInterruptiveUIState(void *app_id, void *param2, DWORD flags, DWORD *state)
{
    TRACE("(%p, %p, %#lx, %p)\n", app_id, param2, flags, state);

    if (!app_id || !state)
        return E_INVALIDARG;

    *state = 0;
    return S_OK;
}

HRESULT WINAPI QueryApplicationInterruptiveUIStateByPsmKey(LPCWSTR psm_key, void *param2, DWORD flags, DWORD *state)
{
    TRACE("(%s, %p, %#lx, %p)\n", debugstr_w(psm_key), param2, flags, state);

    if (!psm_key || !state)
        return E_INVALIDARG;

    *state = 0;
    return S_OK;
}

HRESULT WINAPI QueryPackageInterruptiveUIState(LPCWSTR package_name, void *param2, DWORD flags, DWORD *state)
{
    TRACE("(%s, %p, %#lx, %p)\n", debugstr_w(package_name), param2, flags, state);

    if (!package_name || !state)
        return E_INVALIDARG;

    *state = 0;
    return S_OK;
}

HRESULT WINAPI ResourcePolicy_GetGlobalProcessAffinityMask(DWORD type, void *mask, void *reserved)
{
    TRACE("(%lu, %p, %p)\n", type, mask, reserved);
    return E_NOTIMPL;
}

HRESULT WINAPI ResourcePolicy_GetProcessAffinityMask(HANDLE process, DWORD type, void *mask, void *reserved)
{
    TRACE("(%p, %lu, %p, %p)\n", process, type, mask, reserved);
    return E_NOTIMPL;
}

HRESULT WINAPI ResourcePolicy_RevertProcessAffinityMask(HANDLE process)
{
    TRACE("(%p)\n", process);
    return E_NOTIMPL;
}

HRESULT WINAPI ResourcePolicy_SetGlobalProcessAffinityMask(DWORD type, void *mask, DWORD flags)
{
    TRACE("(%lu, %p, %#lx)\n", type, mask, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI ResourcePolicy_SetProcessAffinityMask(HANDLE process, DWORD type, void *mask, DWORD flags)
{
    TRACE("(%p, %lu, %p, %#lx)\n", process, type, mask, flags);
    return E_NOTIMPL;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);

    return TRUE;
}
