/*
 * WinRT Windows.ApplicationModel.Background.SystemTrigger & SystemCondition Implementation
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

WINE_DEFAULT_DEBUG_CHANNEL(sysevents);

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
 * SystemTrigger
 * ===================================================================== */
struct system_trigger
{
    ISystemTrigger ISystemTrigger_iface;
    IBackgroundTrigger IBackgroundTrigger_iface;
    IUnknown *ftm;
    LONG ref;
    SystemTriggerType trigger_type;
    boolean one_shot;
};

static inline struct system_trigger *st_from_trigger(ISystemTrigger *iface)
{
    return CONTAINING_RECORD(iface, struct system_trigger, ISystemTrigger_iface);
}

static inline struct system_trigger *st_from_bg(IBackgroundTrigger *iface)
{
    return CONTAINING_RECORD(iface, struct system_trigger, IBackgroundTrigger_iface);
}

static HRESULT WINAPI st_QueryInterface(ISystemTrigger *iface, REFIID iid, void **out)
{
    struct system_trigger *impl = st_from_trigger(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ISystemTrigger))
    {
        *out = &impl->ISystemTrigger_iface;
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

static ULONG WINAPI st_AddRef(ISystemTrigger *iface)
{
    return InterlockedIncrement(&st_from_trigger(iface)->ref);
}

static ULONG WINAPI st_Release(ISystemTrigger *iface)
{
    struct system_trigger *impl = st_from_trigger(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI st_GetIids(ISystemTrigger *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_ISystemTrigger, IID_IBackgroundTrigger };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI st_GetRuntimeClassName(ISystemTrigger *iface, HSTRING *name)
{
    return create_hstring(RuntimeClass_Windows_ApplicationModel_Background_SystemTrigger, name);
}

static HRESULT WINAPI st_GetTrustLevel(ISystemTrigger *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI st_get_OneShot(ISystemTrigger *iface, boolean *value)
{
    struct system_trigger *impl = st_from_trigger(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->one_shot;
    return S_OK;
}

static HRESULT WINAPI st_get_TriggerType(ISystemTrigger *iface, SystemTriggerType *value)
{
    struct system_trigger *impl = st_from_trigger(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->trigger_type;
    return S_OK;
}

static const ISystemTriggerVtbl st_vtbl =
{
    st_QueryInterface,
    st_AddRef,
    st_Release,
    st_GetIids,
    st_GetRuntimeClassName,
    st_GetTrustLevel,
    st_get_OneShot,
    st_get_TriggerType,
};

static HRESULT WINAPI st_bg_QueryInterface(IBackgroundTrigger *iface, REFIID iid, void **out)
{
    return st_QueryInterface(&st_from_bg(iface)->ISystemTrigger_iface, iid, out);
}

static ULONG WINAPI st_bg_AddRef(IBackgroundTrigger *iface)
{
    return st_AddRef(&st_from_bg(iface)->ISystemTrigger_iface);
}

static ULONG WINAPI st_bg_Release(IBackgroundTrigger *iface)
{
    return st_Release(&st_from_bg(iface)->ISystemTrigger_iface);
}

static HRESULT WINAPI st_bg_GetIids(IBackgroundTrigger *iface, ULONG *count, IID **iids)
{
    return st_GetIids(&st_from_bg(iface)->ISystemTrigger_iface, count, iids);
}

static HRESULT WINAPI st_bg_GetRuntimeClassName(IBackgroundTrigger *iface, HSTRING *name)
{
    return st_GetRuntimeClassName(&st_from_bg(iface)->ISystemTrigger_iface, name);
}

static HRESULT WINAPI st_bg_GetTrustLevel(IBackgroundTrigger *iface, TrustLevel *level)
{
    return st_GetTrustLevel(&st_from_bg(iface)->ISystemTrigger_iface, level);
}

static const IBackgroundTriggerVtbl st_bg_vtbl =
{
    st_bg_QueryInterface,
    st_bg_AddRef,
    st_bg_Release,
    st_bg_GetIids,
    st_bg_GetRuntimeClassName,
    st_bg_GetTrustLevel,
};

struct system_trigger_factory
{
    IActivationFactory IActivationFactory_iface;
    ISystemTriggerFactory ISystemTriggerFactory_iface;
    LONG ref;
};

static inline struct system_trigger_factory *stf_from_activation(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct system_trigger_factory, IActivationFactory_iface);
}

static inline struct system_trigger_factory *stf_from_factory(ISystemTriggerFactory *iface)
{
    return CONTAINING_RECORD(iface, struct system_trigger_factory, ISystemTriggerFactory_iface);
}

static HRESULT WINAPI stf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct system_trigger_factory *impl = stf_from_activation(iface);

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
    if (IsEqualGUID(iid, &IID_ISystemTriggerFactory))
    {
        *out = &impl->ISystemTriggerFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI stf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&stf_from_activation(iface)->ref);
}

static ULONG WINAPI stf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&stf_from_activation(iface)->ref);
}

static HRESULT WINAPI stf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IActivationFactory, IID_ISystemTriggerFactory };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI stf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI stf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI stf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl stf_activation_vtbl =
{
    stf_QueryInterface,
    stf_AddRef,
    stf_Release,
    stf_GetIids,
    stf_GetRuntimeClassName,
    stf_GetTrustLevel,
    stf_ActivateInstance,
};

static HRESULT WINAPI stf_typed_QueryInterface(ISystemTriggerFactory *iface, REFIID iid, void **out)
{
    return stf_QueryInterface(&stf_from_factory(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI stf_typed_AddRef(ISystemTriggerFactory *iface)
{
    return stf_AddRef(&stf_from_factory(iface)->IActivationFactory_iface);
}

static ULONG WINAPI stf_typed_Release(ISystemTriggerFactory *iface)
{
    return stf_Release(&stf_from_factory(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI stf_typed_GetIids(ISystemTriggerFactory *iface, ULONG *count, IID **iids)
{
    return stf_GetIids(&stf_from_factory(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI stf_typed_GetRuntimeClassName(ISystemTriggerFactory *iface, HSTRING *name)
{
    return stf_GetRuntimeClassName(&stf_from_factory(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI stf_typed_GetTrustLevel(ISystemTriggerFactory *iface, TrustLevel *level)
{
    return stf_GetTrustLevel(&stf_from_factory(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI stf_Create(ISystemTriggerFactory *iface, SystemTriggerType trigger_type,
        boolean one_shot, ISystemTrigger **trigger)
{
    struct system_trigger *impl;

    TRACE("iface %p, trigger_type %d, one_shot %d, trigger %p.\n",
            iface, trigger_type, one_shot, trigger);

    if (!trigger) return E_INVALIDARG;
    *trigger = NULL;

    if (trigger_type <= SystemTriggerType_Invalid)
        return E_INVALIDARG;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->ISystemTrigger_iface.lpVtbl = &st_vtbl;
    impl->IBackgroundTrigger_iface.lpVtbl = &st_bg_vtbl;
    impl->ref = 1;
    impl->trigger_type = trigger_type;
    impl->one_shot = !!one_shot;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->ISystemTrigger_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *trigger = &impl->ISystemTrigger_iface;
    return S_OK;
}

static const ISystemTriggerFactoryVtbl stf_factory_vtbl =
{
    stf_typed_QueryInterface,
    stf_typed_AddRef,
    stf_typed_Release,
    stf_typed_GetIids,
    stf_typed_GetRuntimeClassName,
    stf_typed_GetTrustLevel,
    stf_Create,
};

static struct system_trigger_factory system_trigger_factory =
{
    { &stf_activation_vtbl },
    { &stf_factory_vtbl },
    1,
};

/* =====================================================================
 * SystemCondition
 * ===================================================================== */
struct system_condition
{
    ISystemCondition ISystemCondition_iface;
    IBackgroundCondition IBackgroundCondition_iface;
    IUnknown *ftm;
    LONG ref;
    SystemConditionType condition_type;
};

static inline struct system_condition *sc_from_cond(ISystemCondition *iface)
{
    return CONTAINING_RECORD(iface, struct system_condition, ISystemCondition_iface);
}

static inline struct system_condition *sc_from_bg(IBackgroundCondition *iface)
{
    return CONTAINING_RECORD(iface, struct system_condition, IBackgroundCondition_iface);
}

static HRESULT WINAPI sc_QueryInterface(ISystemCondition *iface, REFIID iid, void **out)
{
    struct system_condition *impl = sc_from_cond(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ISystemCondition))
    {
        *out = &impl->ISystemCondition_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundCondition))
    {
        *out = &impl->IBackgroundCondition_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sc_AddRef(ISystemCondition *iface)
{
    return InterlockedIncrement(&sc_from_cond(iface)->ref);
}

static ULONG WINAPI sc_Release(ISystemCondition *iface)
{
    struct system_condition *impl = sc_from_cond(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI sc_GetIids(ISystemCondition *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_ISystemCondition, IID_IBackgroundCondition };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI sc_GetRuntimeClassName(ISystemCondition *iface, HSTRING *name)
{
    return create_hstring(RuntimeClass_Windows_ApplicationModel_Background_SystemCondition, name);
}

static HRESULT WINAPI sc_GetTrustLevel(ISystemCondition *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sc_get_ConditionType(ISystemCondition *iface, SystemConditionType *value)
{
    struct system_condition *impl = sc_from_cond(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->condition_type;
    return S_OK;
}

static const ISystemConditionVtbl sc_vtbl =
{
    sc_QueryInterface,
    sc_AddRef,
    sc_Release,
    sc_GetIids,
    sc_GetRuntimeClassName,
    sc_GetTrustLevel,
    sc_get_ConditionType,
};

static HRESULT WINAPI sc_bg_QueryInterface(IBackgroundCondition *iface, REFIID iid, void **out)
{
    return sc_QueryInterface(&sc_from_bg(iface)->ISystemCondition_iface, iid, out);
}

static ULONG WINAPI sc_bg_AddRef(IBackgroundCondition *iface)
{
    return sc_AddRef(&sc_from_bg(iface)->ISystemCondition_iface);
}

static ULONG WINAPI sc_bg_Release(IBackgroundCondition *iface)
{
    return sc_Release(&sc_from_bg(iface)->ISystemCondition_iface);
}

static HRESULT WINAPI sc_bg_GetIids(IBackgroundCondition *iface, ULONG *count, IID **iids)
{
    return sc_GetIids(&sc_from_bg(iface)->ISystemCondition_iface, count, iids);
}

static HRESULT WINAPI sc_bg_GetRuntimeClassName(IBackgroundCondition *iface, HSTRING *name)
{
    return sc_GetRuntimeClassName(&sc_from_bg(iface)->ISystemCondition_iface, name);
}

static HRESULT WINAPI sc_bg_GetTrustLevel(IBackgroundCondition *iface, TrustLevel *level)
{
    return sc_GetTrustLevel(&sc_from_bg(iface)->ISystemCondition_iface, level);
}

static const IBackgroundConditionVtbl sc_bg_vtbl =
{
    sc_bg_QueryInterface,
    sc_bg_AddRef,
    sc_bg_Release,
    sc_bg_GetIids,
    sc_bg_GetRuntimeClassName,
    sc_bg_GetTrustLevel,
};

struct system_condition_factory
{
    IActivationFactory IActivationFactory_iface;
    ISystemConditionFactory ISystemConditionFactory_iface;
    LONG ref;
};

static inline struct system_condition_factory *scf_from_activation(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct system_condition_factory, IActivationFactory_iface);
}

static inline struct system_condition_factory *scf_from_factory(ISystemConditionFactory *iface)
{
    return CONTAINING_RECORD(iface, struct system_condition_factory, ISystemConditionFactory_iface);
}

static HRESULT WINAPI scf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct system_condition_factory *impl = scf_from_activation(iface);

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
    if (IsEqualGUID(iid, &IID_ISystemConditionFactory))
    {
        *out = &impl->ISystemConditionFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI scf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&scf_from_activation(iface)->ref);
}

static ULONG WINAPI scf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&scf_from_activation(iface)->ref);
}

static HRESULT WINAPI scf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IActivationFactory, IID_ISystemConditionFactory };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI scf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI scf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI scf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl scf_activation_vtbl =
{
    scf_QueryInterface,
    scf_AddRef,
    scf_Release,
    scf_GetIids,
    scf_GetRuntimeClassName,
    scf_GetTrustLevel,
    scf_ActivateInstance,
};

static HRESULT WINAPI scf_typed_QueryInterface(ISystemConditionFactory *iface, REFIID iid, void **out)
{
    return scf_QueryInterface(&scf_from_factory(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI scf_typed_AddRef(ISystemConditionFactory *iface)
{
    return scf_AddRef(&scf_from_factory(iface)->IActivationFactory_iface);
}

static ULONG WINAPI scf_typed_Release(ISystemConditionFactory *iface)
{
    return scf_Release(&scf_from_factory(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI scf_typed_GetIids(ISystemConditionFactory *iface, ULONG *count, IID **iids)
{
    return scf_GetIids(&scf_from_factory(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI scf_typed_GetRuntimeClassName(ISystemConditionFactory *iface, HSTRING *name)
{
    return scf_GetRuntimeClassName(&scf_from_factory(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI scf_typed_GetTrustLevel(ISystemConditionFactory *iface, TrustLevel *level)
{
    return scf_GetTrustLevel(&scf_from_factory(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI scf_Create(ISystemConditionFactory *iface, SystemConditionType condition_type,
        ISystemCondition **condition)
{
    struct system_condition *impl;

    TRACE("iface %p, condition_type %d, condition %p.\n", iface, condition_type, condition);

    if (!condition) return E_INVALIDARG;
    *condition = NULL;

    if (condition_type <= SystemConditionType_Invalid)
        return E_INVALIDARG;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->ISystemCondition_iface.lpVtbl = &sc_vtbl;
    impl->IBackgroundCondition_iface.lpVtbl = &sc_bg_vtbl;
    impl->ref = 1;
    impl->condition_type = condition_type;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->ISystemCondition_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *condition = &impl->ISystemCondition_iface;
    return S_OK;
}

static const ISystemConditionFactoryVtbl scf_factory_vtbl =
{
    scf_typed_QueryInterface,
    scf_typed_AddRef,
    scf_typed_Release,
    scf_typed_GetIids,
    scf_typed_GetRuntimeClassName,
    scf_typed_GetTrustLevel,
    scf_Create,
};

static struct system_condition_factory system_condition_factory =
{
    { &scf_activation_vtbl },
    { &scf_factory_vtbl },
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

    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Background_SystemTrigger))
        return IActivationFactory_QueryInterface(&system_trigger_factory.IActivationFactory_iface,
                &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Background_SystemCondition))
        return IActivationFactory_QueryInterface(&system_condition_factory.IActivationFactory_iface,
                &IID_IActivationFactory, (void **)factory);

    WARN("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}
