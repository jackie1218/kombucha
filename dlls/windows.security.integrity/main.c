/*
 * WinRT Windows.System.Profile.WindowsIntegrityPolicy Implementation
 * (windows.security.integrity.dll)
 *
 * Copyright (C) 2026 Wine contributors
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
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_System_Profile
#include "windows.system.profile.h"

#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(integrity);

static SRWLOCK policy_lock = SRWLOCK_INIT;
static INT64 next_token = 0;

struct policy_handler_entry
{
    struct list entry;
    INT64 token;
    IEventHandler_IInspectable *handler;
};

static struct list policy_changed_handlers = LIST_INIT(policy_changed_handlers);

static BOOL is_reference_tracker(REFIID iid)
{
    static const IID iid_ref_tracker = {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};
    return IsEqualGUID(iid, &iid_ref_tracker);
}

static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

/* =====================================================================
 * Windows.System.Profile.WindowsIntegrityPolicy
 * ===================================================================== */
struct integrity_policy_statics
{
    IActivationFactory IActivationFactory_iface;
    IWindowsIntegrityPolicyStatics IStatics_iface;
    LONG ref;
};

static inline struct integrity_policy_statics *impl_from_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct integrity_policy_statics, IActivationFactory_iface);
}

static inline struct integrity_policy_statics *impl_from_statics(IWindowsIntegrityPolicyStatics *iface)
{
    return CONTAINING_RECORD(iface, struct integrity_policy_statics, IStatics_iface);
}

static HRESULT WINAPI policy_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct integrity_policy_statics *impl = impl_from_factory(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWindowsIntegrityPolicyStatics))
    {
        *out = &impl->IStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI policy_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_factory(iface)->ref);
}

static ULONG WINAPI policy_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_factory(iface)->ref);
}

static HRESULT WINAPI policy_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_IWindowsIntegrityPolicyStatics,
    };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI policy_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR s[] = L"Windows.System.Profile.WindowsIntegrityPolicy";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, name);
}

static HRESULT WINAPI policy_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI policy_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl policy_factory_vtbl =
{
    policy_factory_QueryInterface,
    policy_factory_AddRef,
    policy_factory_Release,
    policy_factory_GetIids,
    policy_factory_GetRuntimeClassName,
    policy_factory_GetTrustLevel,
    policy_factory_ActivateInstance,
};

static HRESULT WINAPI policy_statics_QueryInterface(IWindowsIntegrityPolicyStatics *iface,
        REFIID iid, void **out)
{
    return policy_factory_QueryInterface(&impl_from_statics(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI policy_statics_AddRef(IWindowsIntegrityPolicyStatics *iface)
{
    return policy_factory_AddRef(&impl_from_statics(iface)->IActivationFactory_iface);
}

static ULONG WINAPI policy_statics_Release(IWindowsIntegrityPolicyStatics *iface)
{
    return policy_factory_Release(&impl_from_statics(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI policy_statics_GetIids(IWindowsIntegrityPolicyStatics *iface, ULONG *count, IID **iids)
{
    return policy_factory_GetIids(&impl_from_statics(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI policy_statics_GetRuntimeClassName(IWindowsIntegrityPolicyStatics *iface, HSTRING *name)
{
    return policy_factory_GetRuntimeClassName(&impl_from_statics(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI policy_statics_GetTrustLevel(IWindowsIntegrityPolicyStatics *iface, TrustLevel *level)
{
    return policy_factory_GetTrustLevel(&impl_from_statics(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI policy_statics_get_IsEnabled(IWindowsIntegrityPolicyStatics *iface, boolean *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI policy_statics_get_IsEnabledForTrial(IWindowsIntegrityPolicyStatics *iface, boolean *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI policy_statics_get_CanDisable(IWindowsIntegrityPolicyStatics *iface, boolean *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI policy_statics_get_IsDisableSupported(IWindowsIntegrityPolicyStatics *iface, boolean *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI policy_statics_add_PolicyChanged(IWindowsIntegrityPolicyStatics *iface,
        IEventHandler_IInspectable *handler, EventRegistrationToken *token)
{
    struct policy_handler_entry *entry;

    TRACE("(%p, %p, %p)\n", iface, handler, token);
    if (!handler || !token) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;

    entry->handler = handler;
    IEventHandler_IInspectable_AddRef(handler);

    AcquireSRWLockExclusive(&policy_lock);
    entry->token = ++next_token;
    list_add_tail(&policy_changed_handlers, &entry->entry);
    ReleaseSRWLockExclusive(&policy_lock);

    token->value = entry->token;
    return S_OK;
}

static HRESULT WINAPI policy_statics_remove_PolicyChanged(IWindowsIntegrityPolicyStatics *iface,
        EventRegistrationToken token)
{
    struct policy_handler_entry *entry, *next;
    IEventHandler_IInspectable *to_release = NULL;

    TRACE("(%p, %I64d)\n", iface, token.value);
    AcquireSRWLockExclusive(&policy_lock);
    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &policy_changed_handlers, struct policy_handler_entry, entry)
    {
        if (entry->token == token.value)
        {
            list_remove(&entry->entry);
            to_release = entry->handler;
            free(entry);
            break;
        }
    }
    ReleaseSRWLockExclusive(&policy_lock);

    if (to_release) IEventHandler_IInspectable_Release(to_release);
    return S_OK;
}

static const IWindowsIntegrityPolicyStaticsVtbl policy_statics_vtbl =
{
    policy_statics_QueryInterface,
    policy_statics_AddRef,
    policy_statics_Release,
    policy_statics_GetIids,
    policy_statics_GetRuntimeClassName,
    policy_statics_GetTrustLevel,
    policy_statics_get_IsEnabled,
    policy_statics_get_IsEnabledForTrial,
    policy_statics_get_CanDisable,
    policy_statics_get_IsDisableSupported,
    policy_statics_add_PolicyChanged,
    policy_statics_remove_PolicyChanged,
};

static struct integrity_policy_statics policy_factory =
{
    { &policy_factory_vtbl },
    { &policy_statics_vtbl },
    1,
};

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;

    TRACE("(%s, %p)\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);
    if (!buffer) return CLASS_E_CLASSNOTAVAILABLE;

    if (!wcscmp(buffer, RuntimeClass_Windows_System_Profile_WindowsIntegrityPolicy))
    {
        *factory = &policy_factory.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }

    FIXME("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **out)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), out);
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_FALSE;
}
