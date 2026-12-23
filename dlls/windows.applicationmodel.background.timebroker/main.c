/*
 * WinRT Windows.ApplicationModel.Background.TimeTrigger Implementation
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
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_ApplicationModel_Background
#include "windows.foundation.h"
#include "windows.applicationmodel.background.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(timebroker);

static LONG module_ref = 0;

static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

static HRESULT create_hstring(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!str || !str[0])
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

/* =====================================================================
 * TimeTrigger
 * ===================================================================== */
struct time_trigger
{
    ITimeTrigger ITimeTrigger_iface;
    IBackgroundTrigger IBackgroundTrigger_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 freshness_time;
    boolean one_shot;
};

static inline struct time_trigger *tt_from_trigger(ITimeTrigger *iface)
{
    return CONTAINING_RECORD(iface, struct time_trigger, ITimeTrigger_iface);
}

static inline struct time_trigger *tt_from_bg(IBackgroundTrigger *iface)
{
    return CONTAINING_RECORD(iface, struct time_trigger, IBackgroundTrigger_iface);
}

static HRESULT WINAPI tt_QueryInterface(ITimeTrigger *iface, REFIID iid, void **out)
{
    struct time_trigger *impl = tt_from_trigger(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ITimeTrigger))
    {
        *out = &impl->ITimeTrigger_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTrigger))
    {
        *out = &impl->IBackgroundTrigger_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tt_AddRef(ITimeTrigger *iface)
{
    return InterlockedIncrement(&tt_from_trigger(iface)->ref);
}

static ULONG WINAPI tt_Release(ITimeTrigger *iface)
{
    struct time_trigger *impl = tt_from_trigger(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI tt_GetIids(ITimeTrigger *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_ITimeTrigger, IID_IBackgroundTrigger };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI tt_GetRuntimeClassName(ITimeTrigger *iface, HSTRING *name)
{
    return create_hstring(RuntimeClass_Windows_ApplicationModel_Background_TimeTrigger, name);
}

static HRESULT WINAPI tt_GetTrustLevel(ITimeTrigger *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI tt_get_FreshnessTime(ITimeTrigger *iface, UINT32 *value)
{
    struct time_trigger *impl = tt_from_trigger(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->freshness_time;
    return S_OK;
}

static HRESULT WINAPI tt_get_OneShot(ITimeTrigger *iface, boolean *value)
{
    struct time_trigger *impl = tt_from_trigger(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->one_shot;
    return S_OK;
}

static const ITimeTriggerVtbl tt_vtbl =
{
    tt_QueryInterface,
    tt_AddRef,
    tt_Release,
    tt_GetIids,
    tt_GetRuntimeClassName,
    tt_GetTrustLevel,
    tt_get_FreshnessTime,
    tt_get_OneShot,
};

static HRESULT WINAPI tt_bg_QueryInterface(IBackgroundTrigger *iface, REFIID iid, void **out)
{
    return tt_QueryInterface(&tt_from_bg(iface)->ITimeTrigger_iface, iid, out);
}

static ULONG WINAPI tt_bg_AddRef(IBackgroundTrigger *iface)
{
    return tt_AddRef(&tt_from_bg(iface)->ITimeTrigger_iface);
}

static ULONG WINAPI tt_bg_Release(IBackgroundTrigger *iface)
{
    return tt_Release(&tt_from_bg(iface)->ITimeTrigger_iface);
}

static HRESULT WINAPI tt_bg_GetIids(IBackgroundTrigger *iface, ULONG *count, IID **iids)
{
    return tt_GetIids(&tt_from_bg(iface)->ITimeTrigger_iface, count, iids);
}

static HRESULT WINAPI tt_bg_GetRuntimeClassName(IBackgroundTrigger *iface, HSTRING *name)
{
    return tt_GetRuntimeClassName(&tt_from_bg(iface)->ITimeTrigger_iface, name);
}

static HRESULT WINAPI tt_bg_GetTrustLevel(IBackgroundTrigger *iface, TrustLevel *level)
{
    return tt_GetTrustLevel(&tt_from_bg(iface)->ITimeTrigger_iface, level);
}

static const IBackgroundTriggerVtbl tt_bg_vtbl =
{
    tt_bg_QueryInterface,
    tt_bg_AddRef,
    tt_bg_Release,
    tt_bg_GetIids,
    tt_bg_GetRuntimeClassName,
    tt_bg_GetTrustLevel,
};

struct time_trigger_factory
{
    IActivationFactory IActivationFactory_iface;
    ITimeTriggerFactory ITimeTriggerFactory_iface;
    LONG ref;
};

static inline struct time_trigger_factory *ttf_from_activation(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct time_trigger_factory, IActivationFactory_iface);
}

static inline struct time_trigger_factory *ttf_from_factory(ITimeTriggerFactory *iface)
{
    return CONTAINING_RECORD(iface, struct time_trigger_factory, ITimeTriggerFactory_iface);
}

static HRESULT WINAPI ttf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct time_trigger_factory *impl = ttf_from_activation(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ITimeTriggerFactory))
    {
        *out = &impl->ITimeTriggerFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ttf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&ttf_from_activation(iface)->ref);
}

static ULONG WINAPI ttf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&ttf_from_activation(iface)->ref);
}

static HRESULT WINAPI ttf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IActivationFactory, IID_ITimeTriggerFactory };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI ttf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI ttf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ttf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl ttf_activation_vtbl =
{
    ttf_QueryInterface,
    ttf_AddRef,
    ttf_Release,
    ttf_GetIids,
    ttf_GetRuntimeClassName,
    ttf_GetTrustLevel,
    ttf_ActivateInstance,
};

static HRESULT WINAPI ttf_typed_QueryInterface(ITimeTriggerFactory *iface, REFIID iid, void **out)
{
    return ttf_QueryInterface(&ttf_from_factory(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI ttf_typed_AddRef(ITimeTriggerFactory *iface)
{
    return ttf_AddRef(&ttf_from_factory(iface)->IActivationFactory_iface);
}

static ULONG WINAPI ttf_typed_Release(ITimeTriggerFactory *iface)
{
    return ttf_Release(&ttf_from_factory(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI ttf_typed_GetIids(ITimeTriggerFactory *iface, ULONG *count, IID **iids)
{
    return ttf_GetIids(&ttf_from_factory(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI ttf_typed_GetRuntimeClassName(ITimeTriggerFactory *iface, HSTRING *name)
{
    return ttf_GetRuntimeClassName(&ttf_from_factory(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI ttf_typed_GetTrustLevel(ITimeTriggerFactory *iface, TrustLevel *level)
{
    return ttf_GetTrustLevel(&ttf_from_factory(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI ttf_Create(ITimeTriggerFactory *iface, UINT32 freshness_time,
        boolean one_shot, ITimeTrigger **trigger)
{
    struct time_trigger *impl;

    TRACE("iface %p, freshness_time %u, one_shot %d, trigger %p.\n",
            iface, freshness_time, one_shot, trigger);

    if (!trigger) return E_INVALIDARG;
    *trigger = NULL;

    if (freshness_time < 15)
        return E_INVALIDARG;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->ITimeTrigger_iface.lpVtbl = &tt_vtbl;
    impl->IBackgroundTrigger_iface.lpVtbl = &tt_bg_vtbl;
    impl->ref = 1;
    impl->freshness_time = freshness_time;
    impl->one_shot = !!one_shot;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->ITimeTrigger_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *trigger = &impl->ITimeTrigger_iface;
    return S_OK;
}

static const ITimeTriggerFactoryVtbl ttf_factory_vtbl =
{
    ttf_typed_QueryInterface,
    ttf_typed_AddRef,
    ttf_typed_Release,
    ttf_typed_GetIids,
    ttf_typed_GetRuntimeClassName,
    ttf_typed_GetTrustLevel,
    ttf_Create,
};

static struct time_trigger_factory time_trigger_factory =
{
    { &ttf_activation_vtbl },
    { &ttf_factory_vtbl },
    1,
};

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("module_ref=%ld.\n", module_ref);
    return module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE("class %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);

    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Background_TimeTrigger))
        return IActivationFactory_QueryInterface(&time_trigger_factory.IActivationFactory_iface,
                &IID_IActivationFactory, (void **)factory);

    WARN("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}
