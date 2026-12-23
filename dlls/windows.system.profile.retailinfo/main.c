/*
 * WinRT Windows.System.Profile.RetailInfo & KnownRetailInfoProperties Implementation
 * (windows.system.profile.retailinfo.dll)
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

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(retailinfo);

static LONG module_ref = 0;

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

static HRESULT create_hstring_const(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

/* =====================================================================
 * Empty IIterator<IKeyValuePair<HSTRING, IInspectable*>*>
 * ===================================================================== */
struct empty_kv_iter
{
    IIterator_IKeyValuePair_HSTRING_IInspectable IIterator_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_kv_iter *impl_from_kv_iter(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct empty_kv_iter, IIterator_iface);
}

static HRESULT WINAPI kv_iter_QueryInterface(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        REFIID iid, void **out)
{
    struct empty_kv_iter *impl = impl_from_kv_iter(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IIterator_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI kv_iter_AddRef(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return InterlockedIncrement(&impl_from_kv_iter(iface)->ref);
}

static ULONG WINAPI kv_iter_Release(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    struct empty_kv_iter *impl = impl_from_kv_iter(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI kv_iter_GetIids(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        ULONG *count, IID **iids)
{
    const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_IInspectable };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI kv_iter_GetRuntimeClassName(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        HSTRING *name)
{
    return create_hstring_const(
            L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Object>>",
            name);
}

static HRESULT WINAPI kv_iter_GetTrustLevel(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kv_iter_get_Current(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        IKeyValuePair_HSTRING_IInspectable **value)
{
    if (value) *value = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI kv_iter_get_HasCurrent(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI kv_iter_MoveNext(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI kv_iter_GetMany(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        UINT32 capacity, IKeyValuePair_HSTRING_IInspectable **items, UINT32 *actual)
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_IInspectableVtbl kv_iter_vtbl =
{
    kv_iter_QueryInterface,
    kv_iter_AddRef,
    kv_iter_Release,
    kv_iter_GetIids,
    kv_iter_GetRuntimeClassName,
    kv_iter_GetTrustLevel,
    kv_iter_get_Current,
    kv_iter_get_HasCurrent,
    kv_iter_MoveNext,
    kv_iter_GetMany,
};

/* =====================================================================
 * Empty IMapView<HSTRING, IInspectable*> + IIterable<IKeyValuePair<...>>
 * Exact PIID: {bb78502a-f79d-54fa-92c9-90c5039fdf7e}
 * ===================================================================== */
struct empty_map_view
{
    IMapView_HSTRING_IInspectable IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_map_view *impl_from_map_view(IMapView_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct empty_map_view, IMapView_iface);
}

static inline struct empty_map_view *impl_from_map_iterable(IIterable_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct empty_map_view, IIterable_iface);
}

static HRESULT WINAPI map_view_QueryInterface(IMapView_HSTRING_IInspectable *iface, REFIID iid, void **out)
{
    struct empty_map_view *impl = impl_from_map_view(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapView_HSTRING_IInspectable))
    {
        *out = &impl->IMapView_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI map_view_AddRef(IMapView_HSTRING_IInspectable *iface)
{
    return InterlockedIncrement(&impl_from_map_view(iface)->ref);
}

static ULONG WINAPI map_view_Release(IMapView_HSTRING_IInspectable *iface)
{
    struct empty_map_view *impl = impl_from_map_view(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI map_view_GetIids(IMapView_HSTRING_IInspectable *iface, ULONG *count, IID **iids)
{
    const IID list[] =
    {
        IID_IMapView_HSTRING_IInspectable,
        IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
    };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI map_view_GetRuntimeClassName(IMapView_HSTRING_IInspectable *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IMapView`2<String, Object>", name);
}

static HRESULT WINAPI map_view_GetTrustLevel(IMapView_HSTRING_IInspectable *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI map_view_Lookup(IMapView_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value)
{
    if (value) *value = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI map_view_get_Size(IMapView_HSTRING_IInspectable *iface, unsigned int *size)
{
    if (!size) return E_INVALIDARG;
    *size = 0;
    return S_OK;
}

static HRESULT WINAPI map_view_HasKey(IMapView_HSTRING_IInspectable *iface, HSTRING key, boolean *found)
{
    if (!found) return E_INVALIDARG;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI map_view_Split(IMapView_HSTRING_IInspectable *iface,
        IMapView_HSTRING_IInspectable **first, IMapView_HSTRING_IInspectable **second)
{
    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    return S_OK;
}

static const IMapView_HSTRING_IInspectableVtbl map_view_vtbl =
{
    map_view_QueryInterface,
    map_view_AddRef,
    map_view_Release,
    map_view_GetIids,
    map_view_GetRuntimeClassName,
    map_view_GetTrustLevel,
    map_view_Lookup,
    map_view_get_Size,
    map_view_HasKey,
    map_view_Split,
};

static HRESULT WINAPI map_iterable_QueryInterface(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        REFIID iid, void **out)
{
    return map_view_QueryInterface(&impl_from_map_iterable(iface)->IMapView_iface, iid, out);
}

static ULONG WINAPI map_iterable_AddRef(IIterable_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return map_view_AddRef(&impl_from_map_iterable(iface)->IMapView_iface);
}

static ULONG WINAPI map_iterable_Release(IIterable_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return map_view_Release(&impl_from_map_iterable(iface)->IMapView_iface);
}

static HRESULT WINAPI map_iterable_GetIids(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        ULONG *count, IID **iids)
{
    return map_view_GetIids(&impl_from_map_iterable(iface)->IMapView_iface, count, iids);
}

static HRESULT WINAPI map_iterable_GetRuntimeClassName(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        HSTRING *name)
{
    return map_view_GetRuntimeClassName(&impl_from_map_iterable(iface)->IMapView_iface, name);
}

static HRESULT WINAPI map_iterable_GetTrustLevel(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        TrustLevel *level)
{
    return map_view_GetTrustLevel(&impl_from_map_iterable(iface)->IMapView_iface, level);
}

static HRESULT WINAPI map_iterable_First(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        IIterator_IKeyValuePair_HSTRING_IInspectable **out)
{
    struct empty_kv_iter *iter;

    if (!out) return E_INVALIDARG;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;

    iter->IIterator_iface.lpVtbl = &kv_iter_vtbl;
    iter->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&iter->IIterator_iface, &iter->ftm);
    InterlockedIncrement(&module_ref);

    *out = &iter->IIterator_iface;
    return S_OK;
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl map_iterable_vtbl =
{
    map_iterable_QueryInterface,
    map_iterable_AddRef,
    map_iterable_Release,
    map_iterable_GetIids,
    map_iterable_GetRuntimeClassName,
    map_iterable_GetTrustLevel,
    map_iterable_First,
};

static HRESULT empty_map_view_create(IMapView_HSTRING_IInspectable **out)
{
    struct empty_map_view *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IMapView_iface.lpVtbl = &map_view_vtbl;
    impl->IIterable_iface.lpVtbl = &map_iterable_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IMapView_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *out = &impl->IMapView_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.Profile.RetailInfo
 * ===================================================================== */
struct retail_info_statics
{
    IActivationFactory IActivationFactory_iface;
    IRetailInfoStatics IRetailInfoStatics_iface;
    IRetailInfoStatics2 IRetailInfoStatics2_iface;
    LONG ref;
};

static inline struct retail_info_statics *impl_from_retail_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct retail_info_statics, IActivationFactory_iface);
}

static inline struct retail_info_statics *impl_from_retail_statics(IRetailInfoStatics *iface)
{
    return CONTAINING_RECORD(iface, struct retail_info_statics, IRetailInfoStatics_iface);
}

static inline struct retail_info_statics *impl_from_retail_statics2(IRetailInfoStatics2 *iface)
{
    return CONTAINING_RECORD(iface, struct retail_info_statics, IRetailInfoStatics2_iface);
}

static HRESULT WINAPI retail_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct retail_info_statics *impl = impl_from_retail_factory(iface);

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
    if (IsEqualGUID(iid, &IID_IRetailInfoStatics))
    {
        *out = &impl->IRetailInfoStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IRetailInfoStatics2))
    {
        *out = &impl->IRetailInfoStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI retail_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_retail_factory(iface)->ref);
}

static ULONG WINAPI retail_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_retail_factory(iface)->ref);
}

static HRESULT WINAPI retail_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_IRetailInfoStatics,
        IID_IRetailInfoStatics2,
    };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI retail_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.System.Profile.RetailInfo", name);
}

static HRESULT WINAPI retail_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI retail_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl retail_factory_vtbl =
{
    retail_factory_QueryInterface,
    retail_factory_AddRef,
    retail_factory_Release,
    retail_factory_GetIids,
    retail_factory_GetRuntimeClassName,
    retail_factory_GetTrustLevel,
    retail_factory_ActivateInstance,
};

static HRESULT WINAPI retail_statics_QueryInterface(IRetailInfoStatics *iface, REFIID iid, void **out)
{
    return retail_factory_QueryInterface(&impl_from_retail_statics(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI retail_statics_AddRef(IRetailInfoStatics *iface)
{
    return retail_factory_AddRef(&impl_from_retail_statics(iface)->IActivationFactory_iface);
}

static ULONG WINAPI retail_statics_Release(IRetailInfoStatics *iface)
{
    return retail_factory_Release(&impl_from_retail_statics(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI retail_statics_GetIids(IRetailInfoStatics *iface, ULONG *count, IID **iids)
{
    return retail_factory_GetIids(&impl_from_retail_statics(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI retail_statics_GetRuntimeClassName(IRetailInfoStatics *iface, HSTRING *name)
{
    return retail_factory_GetRuntimeClassName(&impl_from_retail_statics(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI retail_statics_GetTrustLevel(IRetailInfoStatics *iface, TrustLevel *level)
{
    return retail_factory_GetTrustLevel(&impl_from_retail_statics(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI retail_statics_get_IsDemoModeEnabled(IRetailInfoStatics *iface, boolean *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI retail_statics_get_Properties(IRetailInfoStatics *iface,
        IMapView_HSTRING_IInspectable **value)
{
    TRACE("(%p, %p)\n", iface, value);
    return empty_map_view_create(value);
}

static const IRetailInfoStaticsVtbl retail_statics_vtbl =
{
    retail_statics_QueryInterface,
    retail_statics_AddRef,
    retail_statics_Release,
    retail_statics_GetIids,
    retail_statics_GetRuntimeClassName,
    retail_statics_GetTrustLevel,
    retail_statics_get_IsDemoModeEnabled,
    retail_statics_get_Properties,
};

static HRESULT WINAPI retail_statics2_QueryInterface(IRetailInfoStatics2 *iface, REFIID iid, void **out)
{
    return retail_factory_QueryInterface(&impl_from_retail_statics2(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI retail_statics2_AddRef(IRetailInfoStatics2 *iface)
{
    return retail_factory_AddRef(&impl_from_retail_statics2(iface)->IActivationFactory_iface);
}

static ULONG WINAPI retail_statics2_Release(IRetailInfoStatics2 *iface)
{
    return retail_factory_Release(&impl_from_retail_statics2(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI retail_statics2_GetIids(IRetailInfoStatics2 *iface, ULONG *count, IID **iids)
{
    return retail_factory_GetIids(&impl_from_retail_statics2(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI retail_statics2_GetRuntimeClassName(IRetailInfoStatics2 *iface, HSTRING *name)
{
    return retail_factory_GetRuntimeClassName(&impl_from_retail_statics2(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI retail_statics2_GetTrustLevel(IRetailInfoStatics2 *iface, TrustLevel *level)
{
    return retail_factory_GetTrustLevel(&impl_from_retail_statics2(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI retail_statics2_get_IsDemoModeEnabledEx(IRetailInfoStatics2 *iface, boolean *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static const IRetailInfoStatics2Vtbl retail_statics2_vtbl =
{
    retail_statics2_QueryInterface,
    retail_statics2_AddRef,
    retail_statics2_Release,
    retail_statics2_GetIids,
    retail_statics2_GetRuntimeClassName,
    retail_statics2_GetTrustLevel,
    retail_statics2_get_IsDemoModeEnabledEx,
};

static struct retail_info_statics retail_info_factory =
{
    { &retail_factory_vtbl },
    { &retail_statics_vtbl },
    { &retail_statics2_vtbl },
    1,
};

/* =====================================================================
 * Windows.System.Profile.KnownRetailInfoProperties
 * ===================================================================== */
struct known_retail_statics
{
    IActivationFactory IActivationFactory_iface;
    IKnownRetailInfoPropertiesStatics IKnownStatics_iface;
    LONG ref;
};

static inline struct known_retail_statics *impl_from_known_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct known_retail_statics, IActivationFactory_iface);
}

static inline struct known_retail_statics *impl_from_known_statics(IKnownRetailInfoPropertiesStatics *iface)
{
    return CONTAINING_RECORD(iface, struct known_retail_statics, IKnownStatics_iface);
}

static HRESULT WINAPI known_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct known_retail_statics *impl = impl_from_known_factory(iface);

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
    if (IsEqualGUID(iid, &IID_IKnownRetailInfoPropertiesStatics))
    {
        *out = &impl->IKnownStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI known_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_known_factory(iface)->ref);
}

static ULONG WINAPI known_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_known_factory(iface)->ref);
}

static HRESULT WINAPI known_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_IKnownRetailInfoPropertiesStatics,
    };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI known_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.System.Profile.KnownRetailInfoProperties", name);
}

static HRESULT WINAPI known_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI known_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl known_factory_vtbl =
{
    known_factory_QueryInterface,
    known_factory_AddRef,
    known_factory_Release,
    known_factory_GetIids,
    known_factory_GetRuntimeClassName,
    known_factory_GetTrustLevel,
    known_factory_ActivateInstance,
};

static HRESULT WINAPI known_statics_QueryInterface(IKnownRetailInfoPropertiesStatics *iface,
        REFIID iid, void **out)
{
    return known_factory_QueryInterface(&impl_from_known_statics(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI known_statics_AddRef(IKnownRetailInfoPropertiesStatics *iface)
{
    return known_factory_AddRef(&impl_from_known_statics(iface)->IActivationFactory_iface);
}

static ULONG WINAPI known_statics_Release(IKnownRetailInfoPropertiesStatics *iface)
{
    return known_factory_Release(&impl_from_known_statics(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI known_statics_GetIids(IKnownRetailInfoPropertiesStatics *iface, ULONG *count, IID **iids)
{
    return known_factory_GetIids(&impl_from_known_statics(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI known_statics_GetRuntimeClassName(IKnownRetailInfoPropertiesStatics *iface, HSTRING *name)
{
    return known_factory_GetRuntimeClassName(&impl_from_known_statics(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI known_statics_GetTrustLevel(IKnownRetailInfoPropertiesStatics *iface, TrustLevel *level)
{
    return known_factory_GetTrustLevel(&impl_from_known_statics(iface)->IActivationFactory_iface, level);
}

#define DEFINE_RETAIL_PROP_GETTER(name, str) \
static HRESULT WINAPI known_statics_get_##name(IKnownRetailInfoPropertiesStatics *iface, HSTRING *value) \
{ \
    return create_hstring_const(L##str, value); \
}

DEFINE_RETAIL_PROP_GETTER(RetailAccessCode, "RetailAccessCode")
DEFINE_RETAIL_PROP_GETTER(ManufacturerName, "ManufacturerName")
DEFINE_RETAIL_PROP_GETTER(ModelName, "ModelName")
DEFINE_RETAIL_PROP_GETTER(DisplayModelName, "DisplayModelName")
DEFINE_RETAIL_PROP_GETTER(Price, "Price")
DEFINE_RETAIL_PROP_GETTER(IsFeatured, "IsFeatured")
DEFINE_RETAIL_PROP_GETTER(FormFactor, "FormFactor")
DEFINE_RETAIL_PROP_GETTER(ScreenSize, "ScreenSize")
DEFINE_RETAIL_PROP_GETTER(Weight, "Weight")
DEFINE_RETAIL_PROP_GETTER(DisplayDescription, "DisplayDescription")
DEFINE_RETAIL_PROP_GETTER(BatteryLifeDescription, "BatteryLifeDescription")
DEFINE_RETAIL_PROP_GETTER(ProcessorDescription, "ProcessorDescription")
DEFINE_RETAIL_PROP_GETTER(Memory, "Memory")
DEFINE_RETAIL_PROP_GETTER(StorageDescription, "StorageDescription")
DEFINE_RETAIL_PROP_GETTER(GraphicsDescription, "GraphicsDescription")
DEFINE_RETAIL_PROP_GETTER(FrontCameraDescription, "FrontCameraDescription")
DEFINE_RETAIL_PROP_GETTER(RearCameraDescription, "RearCameraDescription")
DEFINE_RETAIL_PROP_GETTER(HasNfc, "HasNfc")
DEFINE_RETAIL_PROP_GETTER(HasSdSlot, "HasSdSlot")
DEFINE_RETAIL_PROP_GETTER(HasOpticalDrive, "HasOpticalDrive")
DEFINE_RETAIL_PROP_GETTER(IsOfficeInstalled, "IsOfficeInstalled")
DEFINE_RETAIL_PROP_GETTER(WindowsEdition, "WindowsEdition")

#undef DEFINE_RETAIL_PROP_GETTER

static const IKnownRetailInfoPropertiesStaticsVtbl known_statics_vtbl =
{
    known_statics_QueryInterface,
    known_statics_AddRef,
    known_statics_Release,
    known_statics_GetIids,
    known_statics_GetRuntimeClassName,
    known_statics_GetTrustLevel,
    known_statics_get_RetailAccessCode,
    known_statics_get_ManufacturerName,
    known_statics_get_ModelName,
    known_statics_get_DisplayModelName,
    known_statics_get_Price,
    known_statics_get_IsFeatured,
    known_statics_get_FormFactor,
    known_statics_get_ScreenSize,
    known_statics_get_Weight,
    known_statics_get_DisplayDescription,
    known_statics_get_BatteryLifeDescription,
    known_statics_get_ProcessorDescription,
    known_statics_get_Memory,
    known_statics_get_StorageDescription,
    known_statics_get_GraphicsDescription,
    known_statics_get_FrontCameraDescription,
    known_statics_get_RearCameraDescription,
    known_statics_get_HasNfc,
    known_statics_get_HasSdSlot,
    known_statics_get_HasOpticalDrive,
    known_statics_get_IsOfficeInstalled,
    known_statics_get_WindowsEdition,
};

static struct known_retail_statics known_retail_factory =
{
    { &known_factory_vtbl },
    { &known_statics_vtbl },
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

    if (!wcscmp(buffer, RuntimeClass_Windows_System_Profile_RetailInfo))
    {
        *factory = &retail_info_factory.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }
    if (!wcscmp(buffer, RuntimeClass_Windows_System_Profile_KnownRetailInfoProperties))
    {
        *factory = &known_retail_factory.IActivationFactory_iface;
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
    return module_ref ? S_FALSE : S_OK;
}
