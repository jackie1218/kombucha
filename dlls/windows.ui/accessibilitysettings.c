/* WinRT Windows.UI.ViewManagement.AccessibilitySettings Implementation
 *
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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
#include "weakref.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

struct hc_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_AccessibilitySettings_IInspectable *handler;
};

struct accessibilitysettings
{
    IAccessibilitySettings IAccessibilitySettings_iface;
    struct weak_reference_source weak_reference_source;
    SRWLOCK lock;
    struct list hc_handlers;
    LONG64 next_token;
};

static inline struct accessibilitysettings *impl_from_IAccessibilitySettings(IAccessibilitySettings *iface)
{
    return CONTAINING_RECORD(iface, struct accessibilitysettings, IAccessibilitySettings_iface);
}

static HRESULT WINAPI accessibilitysettings_QueryInterface(IAccessibilitySettings *iface,
                                                           REFIID iid, void **out)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
        || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IAccessibilitySettings))
    {
        *out = &impl->IAccessibilitySettings_iface;
        IAccessibilitySettings_AddRef(&impl->IAccessibilitySettings_iface);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        *out = &impl->weak_reference_source.IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef(&impl->weak_reference_source.IWeakReferenceSource_iface);
        return S_OK;
    }

    *out = NULL;
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI accessibilitysettings_AddRef(IAccessibilitySettings *iface)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    ULONG ref = weak_reference_strong_add_ref(&impl->weak_reference_source);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI accessibilitysettings_Release(IAccessibilitySettings *iface)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    ULONG ref = weak_reference_strong_release(&impl->weak_reference_source);

    TRACE("iface %p, ref %lu.\n", iface, ref);

    if (!ref)
    {
        struct hc_handler_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE(e, next, &impl->hc_handlers, struct hc_handler_entry, entry)
        {
            list_remove(&e->entry);
            if (e->handler) IUnknown_Release((IUnknown *)e->handler);
            free(e);
        }
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI accessibilitysettings_GetIids(IAccessibilitySettings *iface, ULONG *iid_count,
                                                    IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc(sizeof(*arr)))) return E_OUTOFMEMORY;
    arr[0] = IID_IAccessibilitySettings;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI accessibilitysettings_GetRuntimeClassName(IAccessibilitySettings *iface,
                                                                HSTRING *class_name)
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_AccessibilitySettings,
                               wcslen(RuntimeClass_Windows_UI_ViewManagement_AccessibilitySettings),
                               class_name);
}

static HRESULT WINAPI accessibilitysettings_GetTrustLevel(IAccessibilitySettings *iface,
                                                          TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI accessibilitysettings_get_HighContrast(IAccessibilitySettings *iface,
                                                             boolean *value)
{
    HIGHCONTRASTW high_contrast = {.cbSize = sizeof(high_contrast)};

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;

    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(high_contrast), &high_contrast, 0))
        return E_FAIL;

    *value = !!(high_contrast.dwFlags & HCF_HIGHCONTRASTON);
    return S_OK;
}

static HRESULT WINAPI accessibilitysettings_get_HighContrastScheme(IAccessibilitySettings *iface,
                                                                   HSTRING *value)
{
    HIGHCONTRASTW high_contrast = {.cbSize = sizeof(high_contrast)};

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(high_contrast), &high_contrast, 0) &&
        (high_contrast.dwFlags & HCF_HIGHCONTRASTON) &&
        high_contrast.lpszDefaultScheme && high_contrast.lpszDefaultScheme[0])
    {
        return WindowsCreateString(high_contrast.lpszDefaultScheme,
                                   wcslen(high_contrast.lpszDefaultScheme), value);
    }

    return WindowsCreateString(L"", 0, value);
}

static HRESULT WINAPI accessibilitysettings_add_HighContrastChanged(IAccessibilitySettings *iface,
                                                                    ITypedEventHandler_AccessibilitySettings_IInspectable *handler,
                                                                    EventRegistrationToken *cookie)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    struct hc_handler_entry *e;

    TRACE("iface %p, handler %p, cookie %p.\n", iface, handler, cookie);
    if (!handler || !cookie) return E_INVALIDARG;
    cookie->value = 0;

    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->token.value = InterlockedIncrement64(&impl->next_token);
    e->handler = handler;
    IUnknown_AddRef((IUnknown *)handler);

    AcquireSRWLockExclusive(&impl->lock);
    list_add_tail(&impl->hc_handlers, &e->entry);
    ReleaseSRWLockExclusive(&impl->lock);

    *cookie = e->token;
    return S_OK;
}

static HRESULT WINAPI accessibilitysettings_remove_HighContrastChanged(IAccessibilitySettings *iface,
                                                                       EventRegistrationToken cookie)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    struct hc_handler_entry *e, *found = NULL;

    TRACE("iface %p, cookie %I64x.\n", iface, cookie.value);

    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY(e, &impl->hc_handlers, struct hc_handler_entry, entry)
    {
        if (e->token.value == cookie.value)
        {
            list_remove(&e->entry);
            found = e;
            break;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (found)
    {
        if (found->handler) IUnknown_Release((IUnknown *)found->handler);
        free(found);
    }
    return S_OK;
}

static const struct IAccessibilitySettingsVtbl accessibilitysettings_vtbl =
{
    accessibilitysettings_QueryInterface,
    accessibilitysettings_AddRef,
    accessibilitysettings_Release,
    /* IInspectable methods */
    accessibilitysettings_GetIids,
    accessibilitysettings_GetRuntimeClassName,
    accessibilitysettings_GetTrustLevel,
    /* IAccessibilitySettings methods */
    accessibilitysettings_get_HighContrast,
    accessibilitysettings_get_HighContrastScheme,
    accessibilitysettings_add_HighContrastChanged,
    accessibilitysettings_remove_HighContrastChanged,
};

struct factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct factory *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct factory, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct factory *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
        || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    struct factory *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    struct factory *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc(sizeof(*arr)))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_AccessibilitySettings,
                               wcslen(RuntimeClass_Windows_UI_ViewManagement_AccessibilitySettings),
                               class_name);
}

static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct accessibilitysettings *impl;

    TRACE("iface %p, instance %p.\n", iface, instance);

    if (!(impl = calloc(1, sizeof(*impl))))
    {
        *instance = NULL;
        return E_OUTOFMEMORY;
    }

    impl->IAccessibilitySettings_iface.lpVtbl = &accessibilitysettings_vtbl;
    if (FAILED(weak_reference_source_init(&impl->weak_reference_source, (IUnknown *)&impl->IAccessibilitySettings_iface)))
    {
        free(impl);
        *instance = NULL;
        return E_OUTOFMEMORY;
    }
    InitializeSRWLock(&impl->lock);
    list_init(&impl->hc_handlers);
    impl->next_token = 0;

    *instance = (IInspectable *)&impl->IAccessibilitySettings_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

static struct factory factory =
{
    {&factory_vtbl},
    1,
};

IActivationFactory *accessibilitysettings_factory = &factory.IActivationFactory_iface;
