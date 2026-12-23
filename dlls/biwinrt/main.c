/*
 * Background Infrastructure WinRT Client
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

#include "initguid.h"
#include "private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(biwinrt);

LONG biwinrt_module_ref = 0;

HRESULT biwinrt_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

HRESULT biwinrt_create_hstring(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!str || !str[0])
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

HRESULT biwinrt_dup_hstring(HSTRING src, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!src)
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsDuplicateString(src, out);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);

    return TRUE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("module_ref=%ld.\n", biwinrt_module_ref);
    return biwinrt_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING class_id, IActivationFactory **factory)
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE("class %s, factory %p.\n", debugstr_hstring(class_id), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!class_id || WindowsIsStringEmpty(class_id)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(class_id, &has_null)) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(class_id, NULL);

    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskBuilder))
        return IActivationFactory_QueryInterface(background_task_builder_factory,
                &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistration))
        return IActivationFactory_QueryInterface(background_task_registration_factory,
                &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistrationGroup))
        return IActivationFactory_QueryInterface(background_task_registration_group_factory,
                &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, L"Windows.ApplicationModel.Background.PushNotificationTrigger"))
        return IActivationFactory_QueryInterface(push_notification_trigger_factory,
                &IID_IActivationFactory, (void **)factory);

    WARN("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI BiRtCreateEventForApp(const GUID *event_id, void *app_info, DWORD flags,
        void *result)
{
    FIXME("(%s, %p, %#lx, %p) stub\n", debugstr_guid(event_id), app_info, flags, result);

    if (!app_info)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI BiRtDeleteEventForApp(const GUID *event_id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_guid(event_id), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI BiRtEnumerateBrokeredEvents(void *app_id, DWORD flags, DWORD *count, void **events)
{
    FIXME("(%p, %#lx, %p, %p) stub\n", app_id, flags, count, events);

    if (count)
        *count = 0;
    if (events)
        *events = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI BiRtIsValidActivationTypeForEventType(DWORD event_type, DWORD activation_type)
{
    FIXME("(%lu, %lu) stub\n", event_type, activation_type);
    return E_NOTIMPL;
}

HRESULT WINAPI BiRtQueryBrokerEventId(const GUID *work_item_id, GUID *event_id)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(work_item_id), event_id);

    if (!event_id)
        return E_INVALIDARG;

    memset(event_id, 0, sizeof(*event_id));
    return E_NOTIMPL;
}

HRESULT WINAPI BiRtRegisterWorkItem(void *a1, void *a2, DWORD a3, void *a4, void *a5, void *a6,
        void *a7, void *a8, void *a9, DWORD a10, DWORD a11, void *a12, DWORD a13)
{
    FIXME("(%p, %p, %#lx, %p, %p, %p, %p, %p, %p, %#lx, %#lx, %p, %#lx) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13);
    return E_NOTIMPL;
}

HRESULT WINAPI BiRtRegisterWorkItemClsid(void *a1, GUID clsid, void *a3, DWORD a4,
        const GUID *a5, void *a6, void *a7, void *a8, DWORD a9, DWORD a10, void *a11, DWORD a12)
{
    FIXME("(%p, %s, %p, %#lx, %s, %p, %p, %p, %#lx, %#lx, %p, %#lx) stub\n",
            a1, debugstr_guid(&clsid), a3, a4, debugstr_guid(a5), a6, a7, a8, a9, a10, a11, a12);
    return E_NOTIMPL;
}
