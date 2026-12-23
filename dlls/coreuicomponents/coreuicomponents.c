/*
 * CoreUI Components Client/Host (coreuicomponents.dll)
 *
 * Copyright 2026 Kombucha Contributors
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

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "weakreference.h"

#define WIDL_using_Windows_Foundation
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Core_Preview
#include "windows.ui.core.h"

#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(coreui);

typedef __FIEventHandler_1_Windows__CUI__CCore__CBackRequestedEventArgs IBackRequestedHandler;
typedef __FIEventHandler_1_Windows__CUI__CCore__CPreview__CSystemNavigationCloseRequestedPreviewEventArgs ICloseRequestedHandler;

static LONG module_ref;
static SRWLOCK nav_mgr_lock = SRWLOCK_INIT;
static struct list back_mgr_list = LIST_INIT(back_mgr_list);
static struct list preview_mgr_list = LIST_INIT(preview_mgr_list);
static LONG64 next_event_token = 1;

static HRESULT create_hstring_from_wstr(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

struct coreui_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IInspectable *target;
    LONG *target_ref;
};

static inline struct coreui_weak_ref *impl_from_IWeakReference(IWeakReference *iface)
{
    return CONTAINING_RECORD(iface, struct coreui_weak_ref, IWeakReference_iface);
}

static HRESULT WINAPI coreui_weak_ref_QueryInterface(IWeakReference *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IWeakReference))
    {
        *out = iface;
        IWeakReference_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI coreui_weak_ref_AddRef(IWeakReference *iface)
{
    struct coreui_weak_ref *impl = impl_from_IWeakReference(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI coreui_weak_ref_Release(IWeakReference *iface)
{
    struct coreui_weak_ref *impl = impl_from_IWeakReference(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI coreui_weak_ref_Resolve(IWeakReference *iface, REFIID riid, IInspectable **out)
{
    struct coreui_weak_ref *impl = impl_from_IWeakReference(iface);
    IInspectable *target = NULL;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared(&impl->lock);
    if (impl->target && impl->target_ref)
    {
        LONG cur = *impl->target_ref;
        while (cur > 0)
        {
            LONG prev = InterlockedCompareExchange(impl->target_ref, cur + 1, cur);
            if (prev == cur)
            {
                target = impl->target;
                break;
            }
            cur = prev;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (!target) return S_OK;

    hr = IInspectable_QueryInterface(target, riid, (void **)out);
    IInspectable_Release(target);
    return hr;
}

static const IWeakReferenceVtbl coreui_weak_ref_vtbl =
{
    coreui_weak_ref_QueryInterface,
    coreui_weak_ref_AddRef,
    coreui_weak_ref_Release,
    coreui_weak_ref_Resolve,
};

static HRESULT coreui_weak_ref_get(struct coreui_weak_ref **slot, IInspectable *target, LONG *target_ref,
                                   IWeakReference **out)
{
    struct coreui_weak_ref *wr;

    if (!out) return E_POINTER;
    *out = NULL;

    wr = *slot;
    if (!wr)
    {
        struct coreui_weak_ref *created = calloc(1, sizeof(*created));
        if (!created) return E_OUTOFMEMORY;
        created->IWeakReference_iface.lpVtbl = &coreui_weak_ref_vtbl;
        created->ref = 1;
        InitializeSRWLock(&created->lock);
        created->target = target;
        created->target_ref = target_ref;
        wr = InterlockedCompareExchangePointer((void *volatile *)slot, created, NULL);
        if (wr)
            free(created);
        else
            wr = created;
    }

    IWeakReference_AddRef(&wr->IWeakReference_iface);
    *out = &wr->IWeakReference_iface;
    return S_OK;
}

static void coreui_weak_ref_invalidate(struct coreui_weak_ref **slot)
{
    struct coreui_weak_ref *wr = InterlockedExchangePointer((void *volatile *)slot, NULL);
    if (!wr) return;
    AcquireSRWLockExclusive(&wr->lock);
    wr->target = NULL;
    wr->target_ref = NULL;
    ReleaseSRWLockExclusive(&wr->lock);
    IWeakReference_Release(&wr->IWeakReference_iface);
}

/* =========================================================================
 * Windows.Foundation.Deferral (for CloseRequestedPreviewEventArgs)
 * ========================================================================= */
struct nav_deferral
{
    IDeferral IDeferral_iface;
    IClosable IClosable_iface;
    LONG ref;
    LONG completed;
};

static inline struct nav_deferral *impl_from_IDeferral(IDeferral *iface)
{
    return CONTAINING_RECORD(iface, struct nav_deferral, IDeferral_iface);
}

static inline struct nav_deferral *impl_from_nav_deferral_IClosable(IClosable *iface)
{
    return CONTAINING_RECORD(iface, struct nav_deferral, IClosable_iface);
}

static HRESULT WINAPI nav_deferral_QueryInterface(IDeferral *iface, REFIID iid, void **out)
{
    struct nav_deferral *impl = impl_from_IDeferral(iface);

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IDeferral))
    {
        *out = &impl->IDeferral_iface;
        IInspectable_AddRef((IInspectable *)*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface;
        IInspectable_AddRef((IInspectable *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI nav_deferral_AddRef(IDeferral *iface)
{
    struct nav_deferral *impl = impl_from_IDeferral(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI nav_deferral_Release(IDeferral *iface)
{
    struct nav_deferral *impl = impl_from_IDeferral(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI nav_deferral_GetIids(IDeferral *iface, ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    arr = CoTaskMemAlloc(2 * sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;
    arr[0] = IID_IDeferral;
    arr[1] = IID_IClosable;
    *iid_count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI nav_deferral_GetRuntimeClassName(IDeferral *iface, HSTRING *class_name)
{
    return create_hstring_from_wstr(RuntimeClass_Windows_Foundation_Deferral, class_name);
}

static HRESULT WINAPI nav_deferral_GetTrustLevel(IDeferral *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI nav_deferral_Complete(IDeferral *iface)
{
    struct nav_deferral *impl = impl_from_IDeferral(iface);
    InterlockedExchange(&impl->completed, 1);
    return S_OK;
}

static const IDeferralVtbl nav_deferral_vtbl =
{
    nav_deferral_QueryInterface,
    nav_deferral_AddRef,
    nav_deferral_Release,
    nav_deferral_GetIids,
    nav_deferral_GetRuntimeClassName,
    nav_deferral_GetTrustLevel,
    nav_deferral_Complete,
};

static HRESULT WINAPI nav_deferral_closable_QueryInterface(IClosable *iface, REFIID iid, void **out)
{
    struct nav_deferral *impl = impl_from_nav_deferral_IClosable(iface);
    return IDeferral_QueryInterface(&impl->IDeferral_iface, iid, out);
}

static ULONG WINAPI nav_deferral_closable_AddRef(IClosable *iface)
{
    struct nav_deferral *impl = impl_from_nav_deferral_IClosable(iface);
    return IDeferral_AddRef(&impl->IDeferral_iface);
}

static ULONG WINAPI nav_deferral_closable_Release(IClosable *iface)
{
    struct nav_deferral *impl = impl_from_nav_deferral_IClosable(iface);
    return IDeferral_Release(&impl->IDeferral_iface);
}

static HRESULT WINAPI nav_deferral_closable_GetIids(IClosable *iface, ULONG *iid_count, IID **iids)
{
    struct nav_deferral *impl = impl_from_nav_deferral_IClosable(iface);
    return IDeferral_GetIids(&impl->IDeferral_iface, iid_count, iids);
}

static HRESULT WINAPI nav_deferral_closable_GetRuntimeClassName(IClosable *iface, HSTRING *class_name)
{
    struct nav_deferral *impl = impl_from_nav_deferral_IClosable(iface);
    return IDeferral_GetRuntimeClassName(&impl->IDeferral_iface, class_name);
}

static HRESULT WINAPI nav_deferral_closable_GetTrustLevel(IClosable *iface, TrustLevel *trust_level)
{
    struct nav_deferral *impl = impl_from_nav_deferral_IClosable(iface);
    return IDeferral_GetTrustLevel(&impl->IDeferral_iface, trust_level);
}

static HRESULT WINAPI nav_deferral_closable_Close(IClosable *iface)
{
    struct nav_deferral *impl = impl_from_nav_deferral_IClosable(iface);
    return nav_deferral_Complete(&impl->IDeferral_iface);
}

static const IClosableVtbl nav_deferral_closable_vtbl =
{
    nav_deferral_closable_QueryInterface,
    nav_deferral_closable_AddRef,
    nav_deferral_closable_Release,
    nav_deferral_closable_GetIids,
    nav_deferral_closable_GetRuntimeClassName,
    nav_deferral_closable_GetTrustLevel,
    nav_deferral_closable_Close,
};

static HRESULT nav_deferral_create(IDeferral **out)
{
    struct nav_deferral *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IDeferral_iface.lpVtbl = &nav_deferral_vtbl;
    impl->IClosable_iface.lpVtbl = &nav_deferral_closable_vtbl;
    impl->ref = 1;
    InterlockedIncrement(&module_ref);
    *out = &impl->IDeferral_iface;
    return S_OK;
}

/* =========================================================================
 * Windows.UI.Core.BackRequestedEventArgs
 * ========================================================================= */
struct back_requested_args
{
    IBackRequestedEventArgs IBackRequestedEventArgs_iface;
    LONG ref;
    boolean handled;
};

static inline struct back_requested_args *impl_from_IBackRequestedEventArgs(IBackRequestedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct back_requested_args, IBackRequestedEventArgs_iface);
}

static HRESULT WINAPI back_args_QueryInterface(IBackRequestedEventArgs *iface, REFIID iid, void **out)
{
    struct back_requested_args *impl = impl_from_IBackRequestedEventArgs(iface);

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackRequestedEventArgs))
    {
        *out = &impl->IBackRequestedEventArgs_iface;
        IInspectable_AddRef((IInspectable *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI back_args_AddRef(IBackRequestedEventArgs *iface)
{
    struct back_requested_args *impl = impl_from_IBackRequestedEventArgs(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI back_args_Release(IBackRequestedEventArgs *iface)
{
    struct back_requested_args *impl = impl_from_IBackRequestedEventArgs(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI back_args_GetIids(IBackRequestedEventArgs *iface, ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    arr = CoTaskMemAlloc(sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;
    arr[0] = IID_IBackRequestedEventArgs;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI back_args_GetRuntimeClassName(IBackRequestedEventArgs *iface, HSTRING *class_name)
{
    return create_hstring_from_wstr(RuntimeClass_Windows_UI_Core_BackRequestedEventArgs, class_name);
}

static HRESULT WINAPI back_args_GetTrustLevel(IBackRequestedEventArgs *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI back_args_get_Handled(IBackRequestedEventArgs *iface, boolean *value)
{
    struct back_requested_args *impl = impl_from_IBackRequestedEventArgs(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->handled;
    return S_OK;
}

static HRESULT WINAPI back_args_put_Handled(IBackRequestedEventArgs *iface, boolean value)
{
    struct back_requested_args *impl = impl_from_IBackRequestedEventArgs(iface);
    impl->handled = !!value;
    return S_OK;
}

static const IBackRequestedEventArgsVtbl back_args_vtbl =
{
    back_args_QueryInterface,
    back_args_AddRef,
    back_args_Release,
    back_args_GetIids,
    back_args_GetRuntimeClassName,
    back_args_GetTrustLevel,
    back_args_get_Handled,
    back_args_put_Handled,
};

/* =========================================================================
 * Windows.UI.Core.SystemNavigationManager
 * ========================================================================= */
struct back_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    IBackRequestedHandler *handler;
};

struct system_nav_mgr
{
    ISystemNavigationManager ISystemNavigationManager_iface;
    ISystemNavigationManager2 ISystemNavigationManager2_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    LONG ref;
    struct coreui_weak_ref *weak_ref;
    DWORD tid;
    struct list view_entry;
    SRWLOCK lock;
    struct list back_handlers;
    AppViewBackButtonVisibility back_button_visibility;
};

static inline struct system_nav_mgr *impl_from_ISystemNavigationManager(ISystemNavigationManager *iface)
{
    return CONTAINING_RECORD(iface, struct system_nav_mgr, ISystemNavigationManager_iface);
}

static inline struct system_nav_mgr *impl_from_ISystemNavigationManager2(ISystemNavigationManager2 *iface)
{
    return CONTAINING_RECORD(iface, struct system_nav_mgr, ISystemNavigationManager2_iface);
}

static HRESULT WINAPI sysnav_QueryInterface(ISystemNavigationManager *iface, REFIID iid, void **out)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);
    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ISystemNavigationManager))
    {
        *out = &impl->ISystemNavigationManager_iface;
        IInspectable_AddRef((IInspectable *)*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ISystemNavigationManager2))
    {
        *out = &impl->ISystemNavigationManager2_iface;
        IInspectable_AddRef((IInspectable *)*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef(&impl->IWeakReferenceSource_iface);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sysnav_AddRef(ISystemNavigationManager *iface)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI sysnav_Release(ISystemNavigationManager *iface)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager(iface);
    ULONG ref;

    AcquireSRWLockExclusive(&nav_mgr_lock);
    ref = InterlockedDecrement(&impl->ref);
    if (!ref)
        list_remove(&impl->view_entry);
    ReleaseSRWLockExclusive(&nav_mgr_lock);

    if (!ref)
    {
        struct back_handler_entry *e, *next;
        coreui_weak_ref_invalidate(&impl->weak_ref);
        LIST_FOR_EACH_ENTRY_SAFE(e, next, &impl->back_handlers, struct back_handler_entry, entry)
        {
            list_remove(&e->entry);
            if (e->handler) IUnknown_Release((IUnknown *)e->handler);
            free(e);
        }
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI sysnav_GetIids(ISystemNavigationManager *iface, ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    arr = CoTaskMemAlloc(2 * sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;
    arr[0] = IID_ISystemNavigationManager;
    arr[1] = IID_ISystemNavigationManager2;
    *iid_count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI sysnav_GetRuntimeClassName(ISystemNavigationManager *iface, HSTRING *class_name)
{
    return create_hstring_from_wstr(RuntimeClass_Windows_UI_Core_SystemNavigationManager, class_name);
}

static HRESULT WINAPI sysnav_GetTrustLevel(ISystemNavigationManager *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sysnav_add_BackRequested(ISystemNavigationManager *iface,
                                               IBackRequestedHandler *handler,
                                               EventRegistrationToken *token)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager(iface);
    struct back_handler_entry *e;

    TRACE("(%p, %p, %p)\n", iface, handler, token);
    if (!handler || !token) return E_INVALIDARG;
    token->value = 0;

    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->token.value = InterlockedIncrement64(&next_event_token);
    e->handler = handler;
    IUnknown_AddRef((IUnknown *)handler);

    AcquireSRWLockExclusive(&impl->lock);
    list_add_tail(&impl->back_handlers, &e->entry);
    ReleaseSRWLockExclusive(&impl->lock);

    *token = e->token;
    return S_OK;
}

static HRESULT WINAPI sysnav_remove_BackRequested(ISystemNavigationManager *iface,
                                                  EventRegistrationToken token)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager(iface);
    struct back_handler_entry *e, *found = NULL;

    TRACE("(%p, %I64d)\n", iface, token.value);
    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY(e, &impl->back_handlers, struct back_handler_entry, entry)
    {
        if (e->token.value == token.value)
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

static const ISystemNavigationManagerVtbl sysnav_vtbl =
{
    sysnav_QueryInterface,
    sysnav_AddRef,
    sysnav_Release,
    sysnav_GetIids,
    sysnav_GetRuntimeClassName,
    sysnav_GetTrustLevel,
    sysnav_add_BackRequested,
    sysnav_remove_BackRequested,
};

static HRESULT WINAPI sysnav2_QueryInterface(ISystemNavigationManager2 *iface, REFIID iid, void **out)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);
    return ISystemNavigationManager_QueryInterface(&impl->ISystemNavigationManager_iface, iid, out);
}

static ULONG WINAPI sysnav2_AddRef(ISystemNavigationManager2 *iface)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);
    return ISystemNavigationManager_AddRef(&impl->ISystemNavigationManager_iface);
}

static ULONG WINAPI sysnav2_Release(ISystemNavigationManager2 *iface)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);
    return ISystemNavigationManager_Release(&impl->ISystemNavigationManager_iface);
}

static HRESULT WINAPI sysnav2_GetIids(ISystemNavigationManager2 *iface, ULONG *iid_count, IID **iids)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);
    return ISystemNavigationManager_GetIids(&impl->ISystemNavigationManager_iface, iid_count, iids);
}

static HRESULT WINAPI sysnav2_GetRuntimeClassName(ISystemNavigationManager2 *iface, HSTRING *class_name)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);
    return ISystemNavigationManager_GetRuntimeClassName(&impl->ISystemNavigationManager_iface, class_name);
}

static HRESULT WINAPI sysnav2_GetTrustLevel(ISystemNavigationManager2 *iface, TrustLevel *trust_level)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);
    return ISystemNavigationManager_GetTrustLevel(&impl->ISystemNavigationManager_iface, trust_level);
}

static HRESULT WINAPI sysnav2_get_AppViewBackButtonVisibility(ISystemNavigationManager2 *iface,
                                                              AppViewBackButtonVisibility *value)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);

    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->back_button_visibility;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI sysnav2_put_AppViewBackButtonVisibility(ISystemNavigationManager2 *iface,
                                                              AppViewBackButtonVisibility value)
{
    struct system_nav_mgr *impl = impl_from_ISystemNavigationManager2(iface);

    TRACE("(%p, %d)\n", iface, value);
    if (value != AppViewBackButtonVisibility_Visible &&
        value != AppViewBackButtonVisibility_Collapsed &&
        value != AppViewBackButtonVisibility_Disabled)
        return E_INVALIDARG;

    AcquireSRWLockExclusive(&impl->lock);
    impl->back_button_visibility = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const ISystemNavigationManager2Vtbl sysnav2_vtbl =
{
    sysnav2_QueryInterface,
    sysnav2_AddRef,
    sysnav2_Release,
    sysnav2_GetIids,
    sysnav2_GetRuntimeClassName,
    sysnav2_GetTrustLevel,
    sysnav2_get_AppViewBackButtonVisibility,
    sysnav2_put_AppViewBackButtonVisibility,
};

static inline struct system_nav_mgr *sysnav_from_IWeakReferenceSource(IWeakReferenceSource *iface)
{
    return CONTAINING_RECORD(iface, struct system_nav_mgr, IWeakReferenceSource_iface);
}

static HRESULT WINAPI sysnav_weak_QueryInterface(IWeakReferenceSource *iface, REFIID iid, void **out)
{
    struct system_nav_mgr *impl = sysnav_from_IWeakReferenceSource(iface);
    return ISystemNavigationManager_QueryInterface(&impl->ISystemNavigationManager_iface, iid, out);
}

static ULONG WINAPI sysnav_weak_AddRef(IWeakReferenceSource *iface)
{
    struct system_nav_mgr *impl = sysnav_from_IWeakReferenceSource(iface);
    return ISystemNavigationManager_AddRef(&impl->ISystemNavigationManager_iface);
}

static ULONG WINAPI sysnav_weak_Release(IWeakReferenceSource *iface)
{
    struct system_nav_mgr *impl = sysnav_from_IWeakReferenceSource(iface);
    return ISystemNavigationManager_Release(&impl->ISystemNavigationManager_iface);
}

static HRESULT WINAPI sysnav_weak_GetWeakReference(IWeakReferenceSource *iface, IWeakReference **weak_ref)
{
    struct system_nav_mgr *impl = sysnav_from_IWeakReferenceSource(iface);
    return coreui_weak_ref_get(&impl->weak_ref, (IInspectable *)&impl->ISystemNavigationManager_iface,
                               &impl->ref, weak_ref);
}

static const IWeakReferenceSourceVtbl sysnav_weak_vtbl =
{
    sysnav_weak_QueryInterface,
    sysnav_weak_AddRef,
    sysnav_weak_Release,
    sysnav_weak_GetWeakReference,
};

/* SystemNavigationManager Activation Factory & Statics */
struct sysnav_factory
{
    IActivationFactory IActivationFactory_iface;
    ISystemNavigationManagerStatics ISystemNavigationManagerStatics_iface;
};

static struct sysnav_factory sysnav_factory_singleton;

static HRESULT WINAPI sysnav_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &sysnav_factory_singleton.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ISystemNavigationManagerStatics))
    {
        *out = &sysnav_factory_singleton.ISystemNavigationManagerStatics_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sysnav_factory_AddRef(IActivationFactory *iface)
{
    return 2;
}

static ULONG WINAPI sysnav_factory_Release(IActivationFactory *iface)
{
    return 1;
}

static HRESULT WINAPI sysnav_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    arr = CoTaskMemAlloc(2 * sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_ISystemNavigationManagerStatics;
    *iid_count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI sysnav_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    return create_hstring_from_wstr(RuntimeClass_Windows_UI_Core_SystemNavigationManager, class_name);
}

static HRESULT WINAPI sysnav_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sysnav_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl sysnav_factory_vtbl =
{
    sysnav_factory_QueryInterface,
    sysnav_factory_AddRef,
    sysnav_factory_Release,
    sysnav_factory_GetIids,
    sysnav_factory_GetRuntimeClassName,
    sysnav_factory_GetTrustLevel,
    sysnav_factory_ActivateInstance,
};

static HRESULT WINAPI sysnav_statics_QueryInterface(ISystemNavigationManagerStatics *iface, REFIID iid, void **out)
{
    return sysnav_factory_QueryInterface(&sysnav_factory_singleton.IActivationFactory_iface, iid, out);
}

static ULONG WINAPI sysnav_statics_AddRef(ISystemNavigationManagerStatics *iface)
{
    return 2;
}

static ULONG WINAPI sysnav_statics_Release(ISystemNavigationManagerStatics *iface)
{
    return 1;
}

static HRESULT WINAPI sysnav_statics_GetIids(ISystemNavigationManagerStatics *iface, ULONG *iid_count, IID **iids)
{
    return sysnav_factory_GetIids(&sysnav_factory_singleton.IActivationFactory_iface, iid_count, iids);
}

static HRESULT WINAPI sysnav_statics_GetRuntimeClassName(ISystemNavigationManagerStatics *iface, HSTRING *class_name)
{
    return sysnav_factory_GetRuntimeClassName(&sysnav_factory_singleton.IActivationFactory_iface, class_name);
}

static HRESULT WINAPI sysnav_statics_GetTrustLevel(ISystemNavigationManagerStatics *iface, TrustLevel *trust_level)
{
    return sysnav_factory_GetTrustLevel(&sysnav_factory_singleton.IActivationFactory_iface, trust_level);
}

static HRESULT WINAPI sysnav_statics_GetForCurrentView(ISystemNavigationManagerStatics *iface,
                                                       ISystemNavigationManager **result)
{
    DWORD tid = GetCurrentThreadId();
    struct system_nav_mgr *mgr;

    TRACE("(%p, %p) tid=%lu\n", iface, result, tid);
    if (!result) return E_INVALIDARG;
    *result = NULL;

    AcquireSRWLockExclusive(&nav_mgr_lock);
    LIST_FOR_EACH_ENTRY(mgr, &back_mgr_list, struct system_nav_mgr, view_entry)
    {
        if (mgr->tid == tid)
        {
            InterlockedIncrement(&mgr->ref);
            ReleaseSRWLockExclusive(&nav_mgr_lock);
            *result = &mgr->ISystemNavigationManager_iface;
            return S_OK;
        }
    }

    if (!(mgr = calloc(1, sizeof(*mgr))))
    {
        ReleaseSRWLockExclusive(&nav_mgr_lock);
        return E_OUTOFMEMORY;
    }
    mgr->ISystemNavigationManager_iface.lpVtbl = &sysnav_vtbl;
    mgr->ISystemNavigationManager2_iface.lpVtbl = &sysnav2_vtbl;
    mgr->IWeakReferenceSource_iface.lpVtbl = &sysnav_weak_vtbl;
    mgr->ref = 1;
    mgr->tid = tid;
    InitializeSRWLock(&mgr->lock);
    list_init(&mgr->back_handlers);
    mgr->back_button_visibility = AppViewBackButtonVisibility_Collapsed;
    list_add_tail(&back_mgr_list, &mgr->view_entry);
    InterlockedIncrement(&module_ref);
    ReleaseSRWLockExclusive(&nav_mgr_lock);

    *result = &mgr->ISystemNavigationManager_iface;
    return S_OK;
}

static const ISystemNavigationManagerStaticsVtbl sysnav_statics_vtbl =
{
    sysnav_statics_QueryInterface,
    sysnav_statics_AddRef,
    sysnav_statics_Release,
    sysnav_statics_GetIids,
    sysnav_statics_GetRuntimeClassName,
    sysnav_statics_GetTrustLevel,
    sysnav_statics_GetForCurrentView,
};

static struct sysnav_factory sysnav_factory_singleton =
{
    { &sysnav_factory_vtbl },
    { &sysnav_statics_vtbl },
};

/* =========================================================================
 * Windows.UI.Core.Preview.SystemNavigationCloseRequestedPreviewEventArgs
 * ========================================================================= */
struct close_requested_args
{
    ISystemNavigationCloseRequestedPreviewEventArgs ISystemNavigationCloseRequestedPreviewEventArgs_iface;
    LONG ref;
    boolean handled;
};

static inline struct close_requested_args *impl_from_ICloseRequestedArgs(
    ISystemNavigationCloseRequestedPreviewEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct close_requested_args,
                             ISystemNavigationCloseRequestedPreviewEventArgs_iface);
}

static HRESULT WINAPI close_args_QueryInterface(ISystemNavigationCloseRequestedPreviewEventArgs *iface,
                                                REFIID iid, void **out)
{
    struct close_requested_args *impl = impl_from_ICloseRequestedArgs(iface);

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ISystemNavigationCloseRequestedPreviewEventArgs))
    {
        *out = &impl->ISystemNavigationCloseRequestedPreviewEventArgs_iface;
        IInspectable_AddRef((IInspectable *)*out);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI close_args_AddRef(ISystemNavigationCloseRequestedPreviewEventArgs *iface)
{
    struct close_requested_args *impl = impl_from_ICloseRequestedArgs(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI close_args_Release(ISystemNavigationCloseRequestedPreviewEventArgs *iface)
{
    struct close_requested_args *impl = impl_from_ICloseRequestedArgs(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI close_args_GetIids(ISystemNavigationCloseRequestedPreviewEventArgs *iface,
                                         ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    arr = CoTaskMemAlloc(sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;
    arr[0] = IID_ISystemNavigationCloseRequestedPreviewEventArgs;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI close_args_GetRuntimeClassName(ISystemNavigationCloseRequestedPreviewEventArgs *iface,
                                                     HSTRING *class_name)
{
    return create_hstring_from_wstr(
        RuntimeClass_Windows_UI_Core_Preview_SystemNavigationCloseRequestedPreviewEventArgs, class_name);
}

static HRESULT WINAPI close_args_GetTrustLevel(ISystemNavigationCloseRequestedPreviewEventArgs *iface,
                                               TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI close_args_get_Handled(ISystemNavigationCloseRequestedPreviewEventArgs *iface,
                                             boolean *value)
{
    struct close_requested_args *impl = impl_from_ICloseRequestedArgs(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->handled;
    return S_OK;
}

static HRESULT WINAPI close_args_put_Handled(ISystemNavigationCloseRequestedPreviewEventArgs *iface,
                                             boolean value)
{
    struct close_requested_args *impl = impl_from_ICloseRequestedArgs(iface);
    impl->handled = !!value;
    return S_OK;
}

static HRESULT WINAPI close_args_GetDeferral(ISystemNavigationCloseRequestedPreviewEventArgs *iface,
                                             IDeferral **result)
{
    return nav_deferral_create(result);
}

static const ISystemNavigationCloseRequestedPreviewEventArgsVtbl close_args_vtbl =
{
    close_args_QueryInterface,
    close_args_AddRef,
    close_args_Release,
    close_args_GetIids,
    close_args_GetRuntimeClassName,
    close_args_GetTrustLevel,
    close_args_get_Handled,
    close_args_put_Handled,
    close_args_GetDeferral,
};

/* =========================================================================
 * Windows.UI.Core.Preview.SystemNavigationManagerPreview
 * ========================================================================= */
struct close_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ICloseRequestedHandler *handler;
};

struct system_nav_mgr_preview
{
    ISystemNavigationManagerPreview ISystemNavigationManagerPreview_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    LONG ref;
    struct coreui_weak_ref *weak_ref;
    DWORD tid;
    struct list view_entry;
    SRWLOCK lock;
    struct list close_handlers;
};

static inline struct system_nav_mgr_preview *impl_from_ISystemNavigationManagerPreview(
    ISystemNavigationManagerPreview *iface)
{
    return CONTAINING_RECORD(iface, struct system_nav_mgr_preview, ISystemNavigationManagerPreview_iface);
}

static HRESULT WINAPI sysnav_preview_QueryInterface(ISystemNavigationManagerPreview *iface,
                                                    REFIID iid, void **out)
{
    struct system_nav_mgr_preview *impl = impl_from_ISystemNavigationManagerPreview(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);
    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ISystemNavigationManagerPreview))
    {
        *out = &impl->ISystemNavigationManagerPreview_iface;
        IInspectable_AddRef((IInspectable *)*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef(&impl->IWeakReferenceSource_iface);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sysnav_preview_AddRef(ISystemNavigationManagerPreview *iface)
{
    struct system_nav_mgr_preview *impl = impl_from_ISystemNavigationManagerPreview(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI sysnav_preview_Release(ISystemNavigationManagerPreview *iface)
{
    struct system_nav_mgr_preview *impl = impl_from_ISystemNavigationManagerPreview(iface);
    ULONG ref;

    AcquireSRWLockExclusive(&nav_mgr_lock);
    ref = InterlockedDecrement(&impl->ref);
    if (!ref)
        list_remove(&impl->view_entry);
    ReleaseSRWLockExclusive(&nav_mgr_lock);

    if (!ref)
    {
        struct close_handler_entry *e, *next;
        coreui_weak_ref_invalidate(&impl->weak_ref);
        LIST_FOR_EACH_ENTRY_SAFE(e, next, &impl->close_handlers, struct close_handler_entry, entry)
        {
            list_remove(&e->entry);
            if (e->handler) IUnknown_Release((IUnknown *)e->handler);
            free(e);
        }
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI sysnav_preview_GetIids(ISystemNavigationManagerPreview *iface,
                                             ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    arr = CoTaskMemAlloc(sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;
    arr[0] = IID_ISystemNavigationManagerPreview;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI sysnav_preview_GetRuntimeClassName(ISystemNavigationManagerPreview *iface,
                                                         HSTRING *class_name)
{
    return create_hstring_from_wstr(RuntimeClass_Windows_UI_Core_Preview_SystemNavigationManagerPreview,
                                    class_name);
}

static HRESULT WINAPI sysnav_preview_GetTrustLevel(ISystemNavigationManagerPreview *iface,
                                                   TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sysnav_preview_add_CloseRequested(ISystemNavigationManagerPreview *iface,
                                                        ICloseRequestedHandler *handler,
                                                        EventRegistrationToken *token)
{
    struct system_nav_mgr_preview *impl = impl_from_ISystemNavigationManagerPreview(iface);
    struct close_handler_entry *e;

    TRACE("(%p, %p, %p)\n", iface, handler, token);
    if (!handler || !token) return E_INVALIDARG;
    token->value = 0;

    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->token.value = InterlockedIncrement64(&next_event_token);
    e->handler = handler;
    IUnknown_AddRef((IUnknown *)handler);

    AcquireSRWLockExclusive(&impl->lock);
    list_add_tail(&impl->close_handlers, &e->entry);
    ReleaseSRWLockExclusive(&impl->lock);

    *token = e->token;
    return S_OK;
}

static HRESULT WINAPI sysnav_preview_remove_CloseRequested(ISystemNavigationManagerPreview *iface,
                                                           EventRegistrationToken token)
{
    struct system_nav_mgr_preview *impl = impl_from_ISystemNavigationManagerPreview(iface);
    struct close_handler_entry *e, *found = NULL;

    TRACE("(%p, %I64d)\n", iface, token.value);
    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY(e, &impl->close_handlers, struct close_handler_entry, entry)
    {
        if (e->token.value == token.value)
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

static const ISystemNavigationManagerPreviewVtbl sysnav_preview_vtbl =
{
    sysnav_preview_QueryInterface,
    sysnav_preview_AddRef,
    sysnav_preview_Release,
    sysnav_preview_GetIids,
    sysnav_preview_GetRuntimeClassName,
    sysnav_preview_GetTrustLevel,
    sysnav_preview_add_CloseRequested,
    sysnav_preview_remove_CloseRequested,
};

static inline struct system_nav_mgr_preview *sysnav_preview_from_IWeakReferenceSource(IWeakReferenceSource *iface)
{
    return CONTAINING_RECORD(iface, struct system_nav_mgr_preview, IWeakReferenceSource_iface);
}

static HRESULT WINAPI sysnav_preview_weak_QueryInterface(IWeakReferenceSource *iface, REFIID iid, void **out)
{
    struct system_nav_mgr_preview *impl = sysnav_preview_from_IWeakReferenceSource(iface);
    return ISystemNavigationManagerPreview_QueryInterface(&impl->ISystemNavigationManagerPreview_iface, iid, out);
}

static ULONG WINAPI sysnav_preview_weak_AddRef(IWeakReferenceSource *iface)
{
    struct system_nav_mgr_preview *impl = sysnav_preview_from_IWeakReferenceSource(iface);
    return ISystemNavigationManagerPreview_AddRef(&impl->ISystemNavigationManagerPreview_iface);
}

static ULONG WINAPI sysnav_preview_weak_Release(IWeakReferenceSource *iface)
{
    struct system_nav_mgr_preview *impl = sysnav_preview_from_IWeakReferenceSource(iface);
    return ISystemNavigationManagerPreview_Release(&impl->ISystemNavigationManagerPreview_iface);
}

static HRESULT WINAPI sysnav_preview_weak_GetWeakReference(IWeakReferenceSource *iface, IWeakReference **weak_ref)
{
    struct system_nav_mgr_preview *impl = sysnav_preview_from_IWeakReferenceSource(iface);
    return coreui_weak_ref_get(&impl->weak_ref, (IInspectable *)&impl->ISystemNavigationManagerPreview_iface,
                               &impl->ref, weak_ref);
}

static const IWeakReferenceSourceVtbl sysnav_preview_weak_vtbl =
{
    sysnav_preview_weak_QueryInterface,
    sysnav_preview_weak_AddRef,
    sysnav_preview_weak_Release,
    sysnav_preview_weak_GetWeakReference,
};

/* SystemNavigationManagerPreview Activation Factory & Statics */
struct sysnav_preview_factory
{
    IActivationFactory IActivationFactory_iface;
    ISystemNavigationManagerPreviewStatics ISystemNavigationManagerPreviewStatics_iface;
};

static struct sysnav_preview_factory sysnav_preview_factory_singleton;

static HRESULT WINAPI sysnav_preview_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &sysnav_preview_factory_singleton.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ISystemNavigationManagerPreviewStatics))
    {
        *out = &sysnav_preview_factory_singleton.ISystemNavigationManagerPreviewStatics_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sysnav_preview_factory_AddRef(IActivationFactory *iface)
{
    return 2;
}

static ULONG WINAPI sysnav_preview_factory_Release(IActivationFactory *iface)
{
    return 1;
}

static HRESULT WINAPI sysnav_preview_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    arr = CoTaskMemAlloc(2 * sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_ISystemNavigationManagerPreviewStatics;
    *iid_count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI sysnav_preview_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    return create_hstring_from_wstr(RuntimeClass_Windows_UI_Core_Preview_SystemNavigationManagerPreview,
                                    class_name);
}

static HRESULT WINAPI sysnav_preview_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sysnav_preview_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl sysnav_preview_factory_vtbl =
{
    sysnav_preview_factory_QueryInterface,
    sysnav_preview_factory_AddRef,
    sysnav_preview_factory_Release,
    sysnav_preview_factory_GetIids,
    sysnav_preview_factory_GetRuntimeClassName,
    sysnav_preview_factory_GetTrustLevel,
    sysnav_preview_factory_ActivateInstance,
};

static HRESULT WINAPI sysnav_preview_statics_QueryInterface(ISystemNavigationManagerPreviewStatics *iface,
                                                            REFIID iid, void **out)
{
    return sysnav_preview_factory_QueryInterface(&sysnav_preview_factory_singleton.IActivationFactory_iface,
                                                 iid, out);
}

static ULONG WINAPI sysnav_preview_statics_AddRef(ISystemNavigationManagerPreviewStatics *iface)
{
    return 2;
}

static ULONG WINAPI sysnav_preview_statics_Release(ISystemNavigationManagerPreviewStatics *iface)
{
    return 1;
}

static HRESULT WINAPI sysnav_preview_statics_GetIids(ISystemNavigationManagerPreviewStatics *iface,
                                                     ULONG *iid_count, IID **iids)
{
    return sysnav_preview_factory_GetIids(&sysnav_preview_factory_singleton.IActivationFactory_iface,
                                          iid_count, iids);
}

static HRESULT WINAPI sysnav_preview_statics_GetRuntimeClassName(ISystemNavigationManagerPreviewStatics *iface,
                                                                 HSTRING *class_name)
{
    return sysnav_preview_factory_GetRuntimeClassName(&sysnav_preview_factory_singleton.IActivationFactory_iface,
                                                      class_name);
}

static HRESULT WINAPI sysnav_preview_statics_GetTrustLevel(ISystemNavigationManagerPreviewStatics *iface,
                                                           TrustLevel *trust_level)
{
    return sysnav_preview_factory_GetTrustLevel(&sysnav_preview_factory_singleton.IActivationFactory_iface,
                                                trust_level);
}

static HRESULT WINAPI sysnav_preview_statics_GetForCurrentView(ISystemNavigationManagerPreviewStatics *iface,
                                                               ISystemNavigationManagerPreview **result)
{
    DWORD tid = GetCurrentThreadId();
    struct system_nav_mgr_preview *mgr;

    TRACE("(%p, %p) tid=%lu\n", iface, result, tid);
    if (!result) return E_INVALIDARG;
    *result = NULL;

    AcquireSRWLockExclusive(&nav_mgr_lock);
    LIST_FOR_EACH_ENTRY(mgr, &preview_mgr_list, struct system_nav_mgr_preview, view_entry)
    {
        if (mgr->tid == tid)
        {
            InterlockedIncrement(&mgr->ref);
            ReleaseSRWLockExclusive(&nav_mgr_lock);
            *result = &mgr->ISystemNavigationManagerPreview_iface;
            return S_OK;
        }
    }

    if (!(mgr = calloc(1, sizeof(*mgr))))
    {
        ReleaseSRWLockExclusive(&nav_mgr_lock);
        return E_OUTOFMEMORY;
    }
    mgr->ISystemNavigationManagerPreview_iface.lpVtbl = &sysnav_preview_vtbl;
    mgr->IWeakReferenceSource_iface.lpVtbl = &sysnav_preview_weak_vtbl;
    mgr->ref = 1;
    mgr->tid = tid;
    InitializeSRWLock(&mgr->lock);
    list_init(&mgr->close_handlers);
    list_add_tail(&preview_mgr_list, &mgr->view_entry);
    InterlockedIncrement(&module_ref);
    ReleaseSRWLockExclusive(&nav_mgr_lock);

    *result = &mgr->ISystemNavigationManagerPreview_iface;
    return S_OK;
}

static const ISystemNavigationManagerPreviewStaticsVtbl sysnav_preview_statics_vtbl =
{
    sysnav_preview_statics_QueryInterface,
    sysnav_preview_statics_AddRef,
    sysnav_preview_statics_Release,
    sysnav_preview_statics_GetIids,
    sysnav_preview_statics_GetRuntimeClassName,
    sysnav_preview_statics_GetTrustLevel,
    sysnav_preview_statics_GetForCurrentView,
};

static struct sysnav_preview_factory sysnav_preview_factory_singleton =
{
    { &sysnav_preview_factory_vtbl },
    { &sysnav_preview_statics_vtbl },
};

/* Keep event args vtables referenced so clean helpers remain ready for CoreWindow close/back dispatch */
static HRESULT __attribute__((unused)) back_args_create(IBackRequestedEventArgs **out)
{
    struct back_requested_args *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IBackRequestedEventArgs_iface.lpVtbl = &back_args_vtbl;
    impl->ref = 1;
    InterlockedIncrement(&module_ref);
    *out = &impl->IBackRequestedEventArgs_iface;
    return S_OK;
}

static HRESULT __attribute__((unused)) close_args_create(ISystemNavigationCloseRequestedPreviewEventArgs **out)
{
    struct close_requested_args *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->ISystemNavigationCloseRequestedPreviewEventArgs_iface.lpVtbl = &close_args_vtbl;
    impl->ref = 1;
    InterlockedIncrement(&module_ref);
    *out = &impl->ISystemNavigationCloseRequestedPreviewEventArgs_iface;
    return S_OK;
}

/* =========================================================================
 * DLL Exports
 * ========================================================================= */
BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI CoreUIClientCreate(void **client)
{
    FIXME("(%p) stub\n", client);
    if (!client)
        return E_POINTER;
    *client = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIClientTestCreate(void **client)
{
    FIXME("(%p) stub\n", client);
    if (!client)
        return E_POINTER;
    *client = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIConfigureTestHost(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CoreUICreateDuplicateWindowFactory(void *p1, void *p2, void *p3, void *p4, void *p5, void **factory)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUICreateICoreWindowFactory(void *p1, void *p2, void *p3, void *p4, void *p5, void **factory)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUICreateICoreWindowFactoryEx(void *p1, GUID desc, ULONGLONG p3, void *p4, void *p5,
                                                ULONGLONG p6, ULONGLONG p7, DWORD p8, void **factory)
{
    FIXME("(%p, %s, %I64x, %p, %p, %I64x, %I64x, %#lx, %p) stub\n",
          p1, debugstr_guid(&desc), p3, p4, p5, p6, p7, p8, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIFactoryCreate(void **factory)
{
    FIXME("(%p) stub\n", factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIServerCreate(void **server)
{
    FIXME("(%p) stub\n", server);
    if (!server)
        return E_POINTER;
    *server = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIServerTestCreate(void **server)
{
    FIXME("(%p) stub\n", server);
    if (!server)
        return E_POINTER;
    *server = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateNavigationClientWindowAdapter(void *p1, void *p2, void **adapter)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, adapter);
    if (!adapter)
        return E_INVALIDARG;
    *adapter = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("() module_ref=%ld\n", module_ref);
    return module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING class_id, IActivationFactory **factory)
{
    const WCHAR *name;
    BOOL has_null = FALSE;

    TRACE("(%s, %p)\n", debugstr_hstring(class_id), factory);
    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!class_id || WindowsIsStringEmpty(class_id)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(class_id, &has_null)) || has_null)
        return E_INVALIDARG;

    name = WindowsGetStringRawBuffer(class_id, NULL);
    if (!wcscmp(name, RuntimeClass_Windows_UI_Core_SystemNavigationManager))
    {
        *factory = &sysnav_factory_singleton.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }
    if (!wcscmp(name, RuntimeClass_Windows_UI_Core_Preview_SystemNavigationManagerPreview))
    {
        *factory = &sysnav_preview_factory_singleton.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }

    WARN("class %s not available\n", debugstr_w(name));
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI MinUserGetInputHost(void **host)
{
    FIXME("(%p) stub\n", host);
    if (!host)
        return E_POINTER;
    *host = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserGetInputRoutingInfo(void *info)
{
    FIXME("(%p) stub\n", info);
    if (!info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserInputInitialize(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI MinUserNotifyOneCoreTransformMode(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserRegisterPointerInputTarget(void *p1, void *p2, void *p3, void *p4, void *p5,
                                                 void *p6, void *p7, void *p8, void *p9, void *p10,
                                                 void *p11, void *p12, void *p13)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13);
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserRequestViewHitTest(void *p1, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, p3);
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserReregisterPointerInputTargets(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI MinUserUnregisterPointerInputTarget(void *p1, void *p2, void *p3, void *p4, void *p5,
                                                   void *p6, void *p7, void *p8, void *p9, void *p10,
                                                   void *p11, void *p12)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12);
    return E_NOTIMPL;
}

HRESULT WINAPI RegisterNavigationClientWindowAdapter(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    if (!p2)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    FIXME("(%lu, %p) stub\n", argc, argv);
}

void WINAPI SvchostPushServiceGlobals(void *globals)
{
    TRACE("(%p)\n", globals);
}
