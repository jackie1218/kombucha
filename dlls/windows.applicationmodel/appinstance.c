/* WinRT Windows.ApplicationModel.AppInstance Implementation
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

/* =====================================================================
 * LaunchActivatedEventArgs (IActivatedEventArgs + ILaunchActivatedEventArgs)
 * ===================================================================== */
struct launch_activated_args
{
    ILaunchActivatedEventArgs ILaunchActivatedEventArgs_iface;
    IActivatedEventArgs IActivatedEventArgs_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING arguments;
    HSTRING tile_id;
};

static inline struct launch_activated_args *launch_args_from_ILaunchActivatedEventArgs(ILaunchActivatedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct launch_activated_args, ILaunchActivatedEventArgs_iface);
}

static HRESULT WINAPI launch_args_QueryInterface(ILaunchActivatedEventArgs *iface, REFIID iid, void **out)
{
    struct launch_activated_args *impl = launch_args_from_ILaunchActivatedEventArgs(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ILaunchActivatedEventArgs))
    {
        *out = &impl->ILaunchActivatedEventArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IActivatedEventArgs))
    {
        *out = &impl->IActivatedEventArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    if (!appmodel_is_reference_tracker(iid))
        FIXME("unsupported interface %s.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI launch_args_AddRef(ILaunchActivatedEventArgs *iface)
{
    struct launch_activated_args *impl = launch_args_from_ILaunchActivatedEventArgs(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI launch_args_Release(ILaunchActivatedEventArgs *iface)
{
    struct launch_activated_args *impl = launch_args_from_ILaunchActivatedEventArgs(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->arguments) WindowsDeleteString(impl->arguments);
        if (impl->tile_id) WindowsDeleteString(impl->tile_id);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI launch_args_GetIids(ILaunchActivatedEventArgs *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_ILaunchActivatedEventArgs, IID_IActivatedEventArgs };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI launch_args_GetRuntimeClassName(ILaunchActivatedEventArgs *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.ApplicationModel.Activation.LaunchActivatedEventArgs";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI launch_args_GetTrustLevel(ILaunchActivatedEventArgs *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI launch_args_get_Arguments(ILaunchActivatedEventArgs *iface, HSTRING *value)
{
    struct launch_activated_args *impl = launch_args_from_ILaunchActivatedEventArgs(iface);
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString(impl->arguments, value);
}

static HRESULT WINAPI launch_args_get_TileId(ILaunchActivatedEventArgs *iface, HSTRING *value)
{
    struct launch_activated_args *impl = launch_args_from_ILaunchActivatedEventArgs(iface);
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString(impl->tile_id, value);
}

static const struct ILaunchActivatedEventArgsVtbl launch_args_vtbl =
{
    launch_args_QueryInterface,
    launch_args_AddRef,
    launch_args_Release,
    launch_args_GetIids,
    launch_args_GetRuntimeClassName,
    launch_args_GetTrustLevel,
    launch_args_get_Arguments,
    launch_args_get_TileId,
};

DEFINE_IINSPECTABLE(launch_args_act, IActivatedEventArgs, struct launch_activated_args, ILaunchActivatedEventArgs_iface)

static HRESULT WINAPI launch_args_act_get_Kind(IActivatedEventArgs *iface, ActivationKind *value)
{
    if (!value) return E_INVALIDARG;
    *value = ActivationKind_Launch;
    return S_OK;
}

static HRESULT WINAPI launch_args_act_get_PreviousExecutionState(IActivatedEventArgs *iface, ApplicationExecutionState *value)
{
    if (!value) return E_INVALIDARG;
    *value = ApplicationExecutionState_NotRunning;
    return S_OK;
}

static HRESULT WINAPI launch_args_act_get_SplashScreen(IActivatedEventArgs *iface, ISplashScreen **value)
{
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return S_OK;
}

static const struct IActivatedEventArgsVtbl launch_args_act_vtbl =
{
    launch_args_act_QueryInterface,
    launch_args_act_AddRef,
    launch_args_act_Release,
    launch_args_act_GetIids,
    launch_args_act_GetRuntimeClassName,
    launch_args_act_GetTrustLevel,
    launch_args_act_get_Kind,
    launch_args_act_get_PreviousExecutionState,
    launch_args_act_get_SplashScreen,
};

static const WCHAR *extract_cmdline_arguments(const WCHAR *cmdline)
{
    const WCHAR *p = cmdline;
    if (!p) return L"";
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"')
    {
        p++;
        while (*p && *p != '"') p++;
        if (*p == '"') p++;
    }
    else
    {
        while (*p && *p != ' ' && *p != '\t') p++;
    }
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

struct protocol_activated_args
{
    IProtocolActivatedEventArgs IProtocolActivatedEventArgs_iface;
    IActivatedEventArgs IActivatedEventArgs_iface;
    IUnknown *ftm;
    LONG ref;
    IUriRuntimeClass *uri;
};

static inline struct protocol_activated_args *proto_args_from_IProtocolActivatedEventArgs(IProtocolActivatedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct protocol_activated_args, IProtocolActivatedEventArgs_iface);
}

static HRESULT WINAPI proto_args_QueryInterface(IProtocolActivatedEventArgs *iface, REFIID iid, void **out)
{
    struct protocol_activated_args *impl = proto_args_from_IProtocolActivatedEventArgs(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IProtocolActivatedEventArgs))
    {
        *out = &impl->IProtocolActivatedEventArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IActivatedEventArgs))
    {
        *out = &impl->IActivatedEventArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI proto_args_AddRef(IProtocolActivatedEventArgs *iface)
{
    return InterlockedIncrement(&proto_args_from_IProtocolActivatedEventArgs(iface)->ref);
}

static ULONG WINAPI proto_args_Release(IProtocolActivatedEventArgs *iface)
{
    struct protocol_activated_args *impl = proto_args_from_IProtocolActivatedEventArgs(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->uri) IUriRuntimeClass_Release(impl->uri);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI proto_args_GetIids(IProtocolActivatedEventArgs *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IProtocolActivatedEventArgs, IID_IActivatedEventArgs };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI proto_args_GetRuntimeClassName(IProtocolActivatedEventArgs *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.ApplicationModel.Activation.ProtocolActivatedEventArgs";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI proto_args_GetTrustLevel(IProtocolActivatedEventArgs *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI proto_args_get_Uri(IProtocolActivatedEventArgs *iface, IUriRuntimeClass **value)
{
    struct protocol_activated_args *impl = proto_args_from_IProtocolActivatedEventArgs(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->uri;
    if (*value) IUriRuntimeClass_AddRef(*value);
    return S_OK;
}

static const struct IProtocolActivatedEventArgsVtbl proto_args_vtbl =
{
    proto_args_QueryInterface,
    proto_args_AddRef,
    proto_args_Release,
    proto_args_GetIids,
    proto_args_GetRuntimeClassName,
    proto_args_GetTrustLevel,
    proto_args_get_Uri,
};

DEFINE_IINSPECTABLE_(proto_args_act, IActivatedEventArgs, struct protocol_activated_args,
                     impl_from_proto_act, IActivatedEventArgs_iface, &impl->IProtocolActivatedEventArgs_iface)

static HRESULT WINAPI proto_args_act_get_Kind(IActivatedEventArgs *iface, ActivationKind *value)
{
    if (!value) return E_INVALIDARG;
    *value = ActivationKind_Protocol;
    return S_OK;
}

static HRESULT WINAPI proto_args_act_get_PreviousExecutionState(IActivatedEventArgs *iface, ApplicationExecutionState *value)
{
    if (!value) return E_INVALIDARG;
    *value = ApplicationExecutionState_NotRunning;
    return S_OK;
}

static HRESULT WINAPI proto_args_act_get_SplashScreen(IActivatedEventArgs *iface, ISplashScreen **value)
{
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return S_OK;
}

static const struct IActivatedEventArgsVtbl proto_args_act_vtbl =
{
    proto_args_act_QueryInterface,
    proto_args_act_AddRef,
    proto_args_act_Release,
    proto_args_act_GetIids,
    proto_args_act_GetRuntimeClassName,
    proto_args_act_GetTrustLevel,
    proto_args_act_get_Kind,
    proto_args_act_get_PreviousExecutionState,
    proto_args_act_get_SplashScreen,
};

static BOOL is_cmdline_protocol_uri(const WCHAR *s, WCHAR *uri_buf, size_t uri_cap)
{
    const WCHAR *q = s, *p;
    size_t i = 0, slen;

    if (!s || !*s || !uri_buf || !uri_cap) return FALSE;
    if (*q == '"')
    {
        q++;
        while (*q && *q != '"' && i + 1 < uri_cap) uri_buf[i++] = *q++;
    }
    else
    {
        while (*q && *q != ' ' && *q != '\t' && i + 1 < uri_cap) uri_buf[i++] = *q++;
    }
    uri_buf[i] = 0;

    if (!((uri_buf[0] >= 'A' && uri_buf[0] <= 'Z') || (uri_buf[0] >= 'a' && uri_buf[0] <= 'z')))
        return FALSE;
    p = uri_buf + 1;
    while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
           (*p >= '0' && *p <= '9') || *p == '+' || *p == '-' || *p == '.')
        p++;
    slen = (size_t)(p - uri_buf);
    if (*p != ':' || slen < 2) return FALSE;
    if (slen == 4 && !_wcsnicmp(uri_buf, L"file", 4)) return FALSE;
    return (p[1] == '/' && p[2] == '/');
}

static HRESULT create_protocol_activated_event_args(const WCHAR *uri_str, IActivatedEventArgs **out)
{
    HSTRING ucls = NULL, raw = NULL;
    IUriRuntimeClassFactory *uf = NULL;
    IUriRuntimeClass *uri = NULL;
    struct protocol_activated_args *impl;
    HRESULT hr;

    hr = WindowsCreateString(RuntimeClass_Windows_Foundation_Uri,
                             wcslen(RuntimeClass_Windows_Foundation_Uri), &ucls);
    if (SUCCEEDED(hr))
        hr = WindowsCreateString(uri_str, wcslen(uri_str), &raw);
    if (SUCCEEDED(hr))
        hr = RoGetActivationFactory(ucls, &IID_IUriRuntimeClassFactory, (void **)&uf);
    if (SUCCEEDED(hr) && uf)
        hr = IUriRuntimeClassFactory_CreateUri(uf, raw, &uri);
    if (uf) IUriRuntimeClassFactory_Release(uf);
    WindowsDeleteString(raw);
    WindowsDeleteString(ucls);
    if (FAILED(hr) || !uri) return FAILED(hr) ? hr : E_FAIL;

    if (!(impl = calloc(1, sizeof(*impl))))
    {
        IUriRuntimeClass_Release(uri);
        return E_OUTOFMEMORY;
    }
    impl->IProtocolActivatedEventArgs_iface.lpVtbl = &proto_args_vtbl;
    impl->IActivatedEventArgs_iface.lpVtbl = &proto_args_act_vtbl;
    impl->ref = 1;
    impl->uri = uri;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IProtocolActivatedEventArgs_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);

    *out = &impl->IActivatedEventArgs_iface;
    return S_OK;
}

static HRESULT create_launch_activated_event_args(IActivatedEventArgs **out)
{
    struct launch_activated_args *impl;
    const WCHAR *args_str;
    WCHAR uri_buf[2048];
    WCHAR tile_buf[256] = L"App";
    struct appmodel_package_data pkg = {0};

    if (!out) return E_INVALIDARG;
    *out = NULL;

    args_str = extract_cmdline_arguments(GetCommandLineW());
    if (is_cmdline_protocol_uri(args_str, uri_buf, ARRAY_SIZE(uri_buf)))
    {
        if (SUCCEEDED(create_protocol_activated_event_args(uri_buf, out)))
            return S_OK;
    }

    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->ILaunchActivatedEventArgs_iface.lpVtbl = &launch_args_vtbl;
    impl->IActivatedEventArgs_iface.lpVtbl = &launch_args_act_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->ILaunchActivatedEventArgs_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);

    WindowsCreateString(args_str, wcslen(args_str), &impl->arguments);

    if (SUCCEEDED(appmodel_load_current_package(&pkg)))
    {
        if (pkg.app_id && pkg.app_id[0])
            lstrcpynW(tile_buf, pkg.app_id, ARRAY_SIZE(tile_buf));
        appmodel_package_data_free(&pkg);
    }
    WindowsCreateString(tile_buf, wcslen(tile_buf), &impl->tile_id);

    *out = &impl->IActivatedEventArgs_iface;
    return S_OK;
}

/* =====================================================================
 * AppInstance (IAppInstance)
 * ===================================================================== */
struct app_instance
{
    IAppInstance IAppInstance_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct appmodel_weak_ref *weak_ref;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    boolean is_current;
};

static inline struct app_instance *impl_from_IAppInstance(IAppInstance *iface)
{
    return CONTAINING_RECORD(iface, struct app_instance, IAppInstance_iface);
}

static HRESULT WINAPI app_instance_QueryInterface(IAppInstance *iface, REFIID iid, void **out)
{
    struct app_instance *impl = impl_from_IAppInstance(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppInstance))
    {
        *out = &impl->IAppInstance_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    if (!appmodel_is_reference_tracker(iid))
        FIXME("unsupported interface %s.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI app_instance_AddRef(IAppInstance *iface)
{
    struct app_instance *impl = impl_from_IAppInstance(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI app_instance_Release(IAppInstance *iface)
{
    struct app_instance *impl = impl_from_IAppInstance(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        appmodel_weak_ref_invalidate(&impl->weak_ref);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->key) WindowsDeleteString(impl->key);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI app_instance_GetIids(IAppInstance *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAppInstance };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI app_instance_GetRuntimeClassName(IAppInstance *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.ApplicationModel.AppInstance";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI app_instance_GetTrustLevel(IAppInstance *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI app_instance_get_Key(IAppInstance *iface, HSTRING *value)
{
    struct app_instance *impl = impl_from_IAppInstance(iface);
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString(impl->key, value);
}

static HRESULT WINAPI app_instance_get_IsCurrentInstance(IAppInstance *iface, boolean *value)
{
    struct app_instance *impl = impl_from_IAppInstance(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->is_current;
    return S_OK;
}

static HRESULT WINAPI app_instance_RedirectActivationTo(IAppInstance *iface)
{
    struct app_instance *impl = impl_from_IAppInstance(iface);
    FIXME("iface %p, key %s stub!\n", iface, debugstr_hstring(impl->key));
    return S_OK;
}

static const struct IAppInstanceVtbl app_instance_vtbl =
{
    app_instance_QueryInterface,
    app_instance_AddRef,
    app_instance_Release,
    app_instance_GetIids,
    app_instance_GetRuntimeClassName,
    app_instance_GetTrustLevel,
    app_instance_get_Key,
    app_instance_get_IsCurrentInstance,
    app_instance_RedirectActivationTo,
};

DEFINE_APPMODEL_WEAK_REF_SOURCE(app_instance, struct app_instance, IAppInstance_iface)

static HRESULT app_instance_create(HSTRING key, boolean is_current, IAppInstance **out)
{
    struct app_instance *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IAppInstance_iface.lpVtbl = &app_instance_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &app_instance_weak_vtbl;
    impl->ref = 1;
    impl->is_current = is_current;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAppInstance_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);

    if (key)
    {
        if (FAILED(hr = WindowsDuplicateString(key, &impl->key)))
        {
            IAppInstance_Release(&impl->IAppInstance_iface);
            return hr;
        }
    }

    *out = &impl->IAppInstance_iface;
    return S_OK;
}

/* =====================================================================
 * Mutable IVector<AppInstance *> + IIterable + IIterator
 * ===================================================================== */
struct app_instance_vec
{
    IVector_AppInstance IVector_iface;
    IIterable_AppInstance IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    IAppInstance **items;
    UINT32 count;
    UINT32 cap;
};

struct app_instance_iter
{
    IIterator_AppInstance IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    IAppInstance **items;
    UINT32 count;
    UINT32 pos;
};

static inline struct app_instance_iter *ai_iter_from_iface(IIterator_AppInstance *iface)
{
    return CONTAINING_RECORD(iface, struct app_instance_iter, IIterator_iface);
}

static HRESULT WINAPI ai_iter_QueryInterface(IIterator_AppInstance *iface, REFIID iid, void **out)
{
    struct app_instance_iter *impl = ai_iter_from_iface(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_AppInstance))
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

static ULONG WINAPI ai_iter_AddRef(IIterator_AppInstance *iface)
{
    return InterlockedIncrement(&ai_iter_from_iface(iface)->ref);
}

static ULONG WINAPI ai_iter_Release(IIterator_AppInstance *iface)
{
    struct app_instance_iter *impl = ai_iter_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IAppInstance_Release(impl->items[i]);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI ai_iter_GetIids(IIterator_AppInstance *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IIterator_AppInstance };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI ai_iter_GetRuntimeClassName(IIterator_AppInstance *iface, HSTRING *name)
{
    static const WCHAR n[] = L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.AppInstance>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(n, ARRAY_SIZE(n) - 1, name);
}

static HRESULT WINAPI ai_iter_GetTrustLevel(IIterator_AppInstance *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ai_iter_get_Current(IIterator_AppInstance *iface, IAppInstance **value)
{
    struct app_instance_iter *impl = ai_iter_from_iface(iface);
    if (!value) return E_INVALIDARG;
    if (impl->pos >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[impl->pos];
    if (*value) IAppInstance_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI ai_iter_get_HasCurrent(IIterator_AppInstance *iface, boolean *value)
{
    struct app_instance_iter *impl = ai_iter_from_iface(iface);
    if (!value) return E_INVALIDARG;
    *value = (impl->pos < impl->count);
    return S_OK;
}

static HRESULT WINAPI ai_iter_MoveNext(IIterator_AppInstance *iface, boolean *value)
{
    struct app_instance_iter *impl = ai_iter_from_iface(iface);
    if (!value) return E_INVALIDARG;
    if (impl->pos < impl->count) impl->pos++;
    *value = (impl->pos < impl->count);
    return S_OK;
}

static HRESULT WINAPI ai_iter_GetMany(IIterator_AppInstance *iface, UINT32 cap, IAppInstance **items, UINT32 *actual)
{
    struct app_instance_iter *impl = ai_iter_from_iface(iface);
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (cap && !items) return E_INVALIDARG;
    while (n < cap && impl->pos < impl->count)
    {
        items[n] = impl->items[impl->pos];
        if (items[n]) IAppInstance_AddRef(items[n]);
        impl->pos++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct IIterator_AppInstanceVtbl ai_iter_vtbl =
{
    ai_iter_QueryInterface,
    ai_iter_AddRef,
    ai_iter_Release,
    ai_iter_GetIids,
    ai_iter_GetRuntimeClassName,
    ai_iter_GetTrustLevel,
    ai_iter_get_Current,
    ai_iter_get_HasCurrent,
    ai_iter_MoveNext,
    ai_iter_GetMany,
};

static inline struct app_instance_vec *ai_vec_from_iface(IVector_AppInstance *iface)
{
    return CONTAINING_RECORD(iface, struct app_instance_vec, IVector_iface);
}

static HRESULT WINAPI ai_vec_QueryInterface(IVector_AppInstance *iface, REFIID iid, void **out)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVector_AppInstance))
    {
        *out = &impl->IVector_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_AppInstance))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ai_vec_AddRef(IVector_AppInstance *iface)
{
    return InterlockedIncrement(&ai_vec_from_iface(iface)->ref);
}

static ULONG WINAPI ai_vec_Release(IVector_AppInstance *iface)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IAppInstance_Release(impl->items[i]);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI ai_vec_GetIids(IVector_AppInstance *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IVector_AppInstance, IID_IIterable_AppInstance };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI ai_vec_GetRuntimeClassName(IVector_AppInstance *iface, HSTRING *name)
{
    static const WCHAR n[] = L"Windows.Foundation.Collections.IVector`1<Windows.ApplicationModel.AppInstance>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(n, ARRAY_SIZE(n) - 1, name);
}

static HRESULT WINAPI ai_vec_GetTrustLevel(IVector_AppInstance *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ai_vec_GetAt(IVector_AppInstance *iface, UINT32 index, IAppInstance **item)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (!item) return E_INVALIDARG;
    if (index >= impl->count) { *item = NULL; return E_BOUNDS; }
    *item = impl->items[index];
    if (*item) IAppInstance_AddRef(*item);
    return S_OK;
}

static HRESULT WINAPI ai_vec_get_Size(IVector_AppInstance *iface, UINT32 *size)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (!size) return E_INVALIDARG;
    *size = impl->count;
    return S_OK;
}

static HRESULT WINAPI ai_vec_GetView(IVector_AppInstance *iface, IVectorView_AppInstance **view)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (!view) return E_INVALIDARG;
    return appmodel_vec_create(&IID_IVectorView_AppInstance, &IID_IIterable_AppInstance,
                               &IID_IIterator_AppInstance, (IUnknown **)impl->items,
                               impl->count, (void **)view);
}

static HRESULT WINAPI ai_vec_IndexOf(IVector_AppInstance *iface, IAppInstance *value, UINT32 *index, boolean *found)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    UINT32 i;
    if (!index || !found) return E_INVALIDARG;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == value)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    *index = 0;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI ai_vec_SetAt(IVector_AppInstance *iface, UINT32 index, IAppInstance *item)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (index >= impl->count) return E_BOUNDS;
    if (item) IAppInstance_AddRef(item);
    if (impl->items[index]) IAppInstance_Release(impl->items[index]);
    impl->items[index] = item;
    return S_OK;
}

static HRESULT WINAPI ai_vec_InsertAt(IVector_AppInstance *iface, UINT32 index, IAppInstance *item)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (index > impl->count) return E_BOUNDS;
    if (impl->count == impl->cap)
    {
        UINT32 new_cap = impl->cap ? impl->cap * 2 : 4;
        IAppInstance **na = realloc(impl->items, new_cap * sizeof(*na));
        if (!na) return E_OUTOFMEMORY;
        impl->items = na;
        impl->cap = new_cap;
    }
    if (index < impl->count)
        memmove(&impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(*impl->items));
    if (item) IAppInstance_AddRef(item);
    impl->items[index] = item;
    impl->count++;
    return S_OK;
}

static HRESULT WINAPI ai_vec_RemoveAt(IVector_AppInstance *iface, UINT32 index)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (index >= impl->count) return E_BOUNDS;
    if (impl->items[index]) IAppInstance_Release(impl->items[index]);
    if (index + 1 < impl->count)
        memmove(&impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(*impl->items));
    impl->count--;
    return S_OK;
}

static HRESULT WINAPI ai_vec_Append(IVector_AppInstance *iface, IAppInstance *item)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    return ai_vec_InsertAt(iface, impl->count, item);
}

static HRESULT WINAPI ai_vec_RemoveAtEnd(IVector_AppInstance *iface)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    if (!impl->count) return E_BOUNDS;
    return ai_vec_RemoveAt(iface, impl->count - 1);
}

static HRESULT WINAPI ai_vec_Clear(IVector_AppInstance *iface)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    UINT32 i;
    for (i = 0; i < impl->count; i++)
        if (impl->items[i]) IAppInstance_Release(impl->items[i]);
    impl->count = 0;
    return S_OK;
}

static HRESULT WINAPI ai_vec_GetMany(IVector_AppInstance *iface, UINT32 start, UINT32 cap, IAppInstance **items, UINT32 *actual)
{
    struct app_instance_vec *impl = ai_vec_from_iface(iface);
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (cap && !items) return E_INVALIDARG;
    if (start > impl->count) return E_BOUNDS;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IAppInstance_AddRef(items[n]);
        n++;
    }
    *actual = n;
    return S_OK;
}

static HRESULT WINAPI ai_vec_ReplaceAll(IVector_AppInstance *iface, UINT32 count, IAppInstance **items)
{
    UINT32 i;
    HRESULT hr;
    if (count && !items) return E_INVALIDARG;
    ai_vec_Clear(iface);
    for (i = 0; i < count; i++)
    {
        if (FAILED(hr = ai_vec_Append(iface, items[i])))
            return hr;
    }
    return S_OK;
}

static const struct IVector_AppInstanceVtbl ai_vec_vtbl =
{
    ai_vec_QueryInterface,
    ai_vec_AddRef,
    ai_vec_Release,
    ai_vec_GetIids,
    ai_vec_GetRuntimeClassName,
    ai_vec_GetTrustLevel,
    ai_vec_GetAt,
    ai_vec_get_Size,
    ai_vec_GetView,
    ai_vec_IndexOf,
    ai_vec_SetAt,
    ai_vec_InsertAt,
    ai_vec_RemoveAt,
    ai_vec_Append,
    ai_vec_RemoveAtEnd,
    ai_vec_Clear,
    ai_vec_GetMany,
    ai_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_(ai_iterable, IIterable_AppInstance, struct app_instance_vec,
                     impl_from_IIterable_AppInstance, IIterable_iface, &impl->IVector_iface)

static HRESULT WINAPI ai_iterable_First(IIterable_AppInstance *iface, IIterator_AppInstance **first)
{
    struct app_instance_vec *vec = impl_from_IIterable_AppInstance(iface);
    struct app_instance_iter *iter;
    UINT32 i;

    if (!first) return E_INVALIDARG;
    *first = NULL;

    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->IIterator_iface.lpVtbl = &ai_iter_vtbl;
    iter->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&iter->IIterator_iface, &iter->ftm);
    InterlockedIncrement(&model_module_ref);

    if (vec->count)
    {
        if (!(iter->items = calloc(vec->count, sizeof(*iter->items))))
        {
            IIterator_AppInstance_Release(&iter->IIterator_iface);
            return E_OUTOFMEMORY;
        }
        iter->count = vec->count;
        for (i = 0; i < vec->count; i++)
        {
            iter->items[i] = vec->items[i];
            if (iter->items[i]) IAppInstance_AddRef(iter->items[i]);
        }
    }

    *first = &iter->IIterator_iface;
    return S_OK;
}

static const struct IIterable_AppInstanceVtbl ai_iterable_vtbl =
{
    ai_iterable_QueryInterface,
    ai_iterable_AddRef,
    ai_iterable_Release,
    ai_iterable_GetIids,
    ai_iterable_GetRuntimeClassName,
    ai_iterable_GetTrustLevel,
    ai_iterable_First,
};

static HRESULT app_instance_vec_create(IAppInstance **items, UINT32 count, IVector_AppInstance **out)
{
    struct app_instance_vec *vec;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!(vec = calloc(1, sizeof(*vec)))) return E_OUTOFMEMORY;
    vec->IVector_iface.lpVtbl = &ai_vec_vtbl;
    vec->IIterable_iface.lpVtbl = &ai_iterable_vtbl;
    vec->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&vec->IVector_iface, &vec->ftm);
    InterlockedIncrement(&model_module_ref);

    if (count)
    {
        if (!(vec->items = calloc(count, sizeof(*vec->items))))
        {
            IVector_AppInstance_Release(&vec->IVector_iface);
            return E_OUTOFMEMORY;
        }
        vec->count = count;
        vec->cap = count;
        for (i = 0; i < count; i++)
        {
            vec->items[i] = items[i];
            if (vec->items[i]) IAppInstance_AddRef(vec->items[i]);
        }
    }

    *out = &vec->IVector_iface;
    return S_OK;
}

/* =====================================================================
 * AppInstanceStatics (IActivationFactory + IAppInstanceStatics)
 * ===================================================================== */
static CRITICAL_SECTION app_instance_cs;
static CRITICAL_SECTION_DEBUG app_instance_cs_debug =
{
    0, 0, &app_instance_cs,
    { &app_instance_cs_debug.ProcessLocksList, &app_instance_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": app_instance_cs") }
};
static CRITICAL_SECTION app_instance_cs = { &app_instance_cs_debug, -1, 0, 0, 0, 0 };

static IAppInstance *registered_instance = NULL;

struct app_instance_statics
{
    IActivationFactory IActivationFactory_iface;
    IAppInstanceStatics IAppInstanceStatics_iface;
    LONG ref;
};

static inline struct app_instance_statics *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct app_instance_statics, IActivationFactory_iface);
}

static HRESULT WINAPI aif_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct app_instance_statics *impl = impl_from_IActivationFactory(iface);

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
    if (IsEqualGUID(iid, &IID_IAppInstanceStatics))
    {
        *out = &impl->IAppInstanceStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    if (!appmodel_is_reference_tracker(iid))
        FIXME("unsupported interface %s.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI aif_AddRef(IActivationFactory *iface)
{
    struct app_instance_statics *impl = impl_from_IActivationFactory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI aif_Release(IActivationFactory *iface)
{
    struct app_instance_statics *impl = impl_from_IActivationFactory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI aif_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IActivationFactory, IID_IAppInstanceStatics };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI aif_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.ApplicationModel.AppInstance";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI aif_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI aif_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl aif_vtbl =
{
    aif_QueryInterface,
    aif_AddRef,
    aif_Release,
    aif_GetIids,
    aif_GetRuntimeClassName,
    aif_GetTrustLevel,
    aif_ActivateInstance,
};

DEFINE_IINSPECTABLE(ais, IAppInstanceStatics, struct app_instance_statics, IActivationFactory_iface)

static HRESULT WINAPI ais_get_RecommendedInstance(IAppInstanceStatics *iface, IAppInstance **value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI ais_GetActivatedEventArgs(IAppInstanceStatics *iface, IActivatedEventArgs **result)
{
    TRACE("iface %p, result %p.\n", iface, result);
    return create_launch_activated_event_args(result);
}

static HRESULT WINAPI ais_FindOrRegisterInstanceForKey(IAppInstanceStatics *iface, HSTRING key, IAppInstance **result)
{
    HRESULT hr;

    TRACE("iface %p, key %s, result %p.\n", iface, debugstr_hstring(key), result);
    if (!result) return E_INVALIDARG;
    *result = NULL;

    EnterCriticalSection(&app_instance_cs);
    if (registered_instance)
    {
        struct app_instance *cur = impl_from_IAppInstance(registered_instance);
        INT32 cmp = 0;
        if (SUCCEEDED(WindowsCompareStringOrdinal(cur->key, key, &cmp)) && cmp == 0)
        {
            *result = registered_instance;
            IAppInstance_AddRef(*result);
            LeaveCriticalSection(&app_instance_cs);
            return S_OK;
        }
        IAppInstance_Release(registered_instance);
        registered_instance = NULL;
    }

    hr = app_instance_create(key, TRUE, &registered_instance);
    if (SUCCEEDED(hr))
    {
        *result = registered_instance;
        IAppInstance_AddRef(*result);
    }
    LeaveCriticalSection(&app_instance_cs);
    return hr;
}

static HRESULT WINAPI ais_Unregister(IAppInstanceStatics *iface)
{
    TRACE("iface %p.\n", iface);
    EnterCriticalSection(&app_instance_cs);
    if (registered_instance)
    {
        IAppInstance_Release(registered_instance);
        registered_instance = NULL;
    }
    LeaveCriticalSection(&app_instance_cs);
    return S_OK;
}

static HRESULT WINAPI ais_GetInstances(IAppInstanceStatics *iface, IVector_AppInstance **result)
{
    IAppInstance *item = NULL;
    HRESULT hr;

    TRACE("iface %p, result %p.\n", iface, result);
    if (!result) return E_INVALIDARG;

    EnterCriticalSection(&app_instance_cs);
    if (registered_instance)
    {
        item = registered_instance;
        IAppInstance_AddRef(item);
    }
    LeaveCriticalSection(&app_instance_cs);

    if (item)
    {
        hr = app_instance_vec_create(&item, 1, result);
        IAppInstance_Release(item);
    }
    else
    {
        hr = app_instance_vec_create(NULL, 0, result);
    }
    return hr;
}

static const struct IAppInstanceStaticsVtbl ais_vtbl =
{
    ais_QueryInterface,
    ais_AddRef,
    ais_Release,
    ais_GetIids,
    ais_GetRuntimeClassName,
    ais_GetTrustLevel,
    ais_get_RecommendedInstance,
    ais_GetActivatedEventArgs,
    ais_FindOrRegisterInstanceForKey,
    ais_Unregister,
    ais_GetInstances,
};

static struct app_instance_statics app_instance_statics =
{
    { &aif_vtbl },
    { &ais_vtbl },
    1,
};

IActivationFactory *app_instance_factory = &app_instance_statics.IActivationFactory_iface;
