/*
 * WinRT Windows.ApplicationModel.DataTransfer Clipboard & ClipboardContentOptions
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(datatransfer);

/* =====================================================================
 * ClipboardContentOptions (default-activatable)
 * ===================================================================== */

struct clipboard_content_options
{
    IClipboardContentOptions IClipboardContentOptions_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    boolean is_roamable;
    boolean is_allowed_in_history;
    IVector_HSTRING *roaming_formats;
    IVector_HSTRING *history_formats;
};

static inline struct clipboard_content_options *cco_from_iface(IClipboardContentOptions *iface)
{
    return CONTAINING_RECORD(iface, struct clipboard_content_options, IClipboardContentOptions_iface);
}

static HRESULT WINAPI cco_QueryInterface(IClipboardContentOptions *iface, REFIID iid, void **out)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IClipboardContentOptions))
    {
        *out = &impl->IClipboardContentOptions_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cco_AddRef(IClipboardContentOptions *iface)
{
    return InterlockedIncrement(&cco_from_iface(iface)->ref);
}

static ULONG WINAPI cco_Release(IClipboardContentOptions *iface)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->roaming_formats) IVector_HSTRING_Release(impl->roaming_formats);
        if (impl->history_formats) IVector_HSTRING_Release(impl->history_formats);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI cco_GetIids(IClipboardContentOptions *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IClipboardContentOptions };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI cco_GetRuntimeClassName(IClipboardContentOptions *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_ClipboardContentOptions, name);
}

static HRESULT WINAPI cco_GetTrustLevel(IClipboardContentOptions *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cco_get_IsRoamable(IClipboardContentOptions *iface, boolean *value)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->is_roamable;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI cco_put_IsRoamable(IClipboardContentOptions *iface, boolean value)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->is_roamable = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI cco_get_IsAllowedInHistory(IClipboardContentOptions *iface, boolean *value)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->is_allowed_in_history;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI cco_put_IsAllowedInHistory(IClipboardContentOptions *iface, boolean value)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->is_allowed_in_history = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI cco_get_RoamingFormats(IClipboardContentOptions *iface, IVector_HSTRING **value)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->roaming_formats;
    if (*value) IVector_HSTRING_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI cco_get_HistoryFormats(IClipboardContentOptions *iface, IVector_HSTRING **value)
{
    struct clipboard_content_options *impl = cco_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->history_formats;
    if (*value) IVector_HSTRING_AddRef(*value);
    return S_OK;
}

static const IClipboardContentOptionsVtbl cco_vtbl =
{
    cco_QueryInterface,
    cco_AddRef,
    cco_Release,
    cco_GetIids,
    cco_GetRuntimeClassName,
    cco_GetTrustLevel,
    cco_get_IsRoamable,
    cco_put_IsRoamable,
    cco_get_IsAllowedInHistory,
    cco_put_IsAllowedInHistory,
    cco_get_RoamingFormats,
    cco_get_HistoryFormats,
};

struct cco_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct cco_factory *ccof_from_iface(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct cco_factory, IActivationFactory_iface);
}

static HRESULT WINAPI ccof_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct cco_factory *impl = ccof_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ccof_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&ccof_from_iface(iface)->ref);
}

static ULONG WINAPI ccof_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&ccof_from_iface(iface)->ref);
}

static HRESULT WINAPI ccof_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IActivationFactory };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI ccof_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI ccof_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ccof_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct clipboard_content_options *impl;
    HRESULT hr;

    TRACE("iface %p, instance %p.\n", iface, instance);

    if (!instance) return E_INVALIDARG;
    *instance = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    hr = dt_create_hstring_vector(&impl->roaming_formats);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    hr = dt_create_hstring_vector(&impl->history_formats);
    if (FAILED(hr))
    {
        IVector_HSTRING_Release(impl->roaming_formats);
        free(impl);
        return hr;
    }

    impl->IClipboardContentOptions_iface.lpVtbl = &cco_vtbl;
    impl->ref = 1;
    impl->is_roamable = TRUE;
    impl->is_allowed_in_history = TRUE;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IClipboardContentOptions_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);

    hr = IClipboardContentOptions_QueryInterface(&impl->IClipboardContentOptions_iface,
                                                 &IID_IInspectable, (void **)instance);
    IClipboardContentOptions_Release(&impl->IClipboardContentOptions_iface);
    return hr;
}

static const IActivationFactoryVtbl ccof_vtbl =
{
    ccof_QueryInterface,
    ccof_AddRef,
    ccof_Release,
    ccof_GetIids,
    ccof_GetRuntimeClassName,
    ccof_GetTrustLevel,
    ccof_ActivateInstance,
};

static struct cco_factory cco_factory_singleton =
{
    { &ccof_vtbl },
    1,
};

IActivationFactory *clipboard_content_options_factory = &cco_factory_singleton.IActivationFactory_iface;

/* =====================================================================
 * ClipboardHistoryItemsResult
 * ===================================================================== */

struct clipboard_history_result
{
    IClipboardHistoryItemsResult IClipboardHistoryItemsResult_iface;
    IUnknown *ftm;
    LONG ref;
    ClipboardHistoryItemsResultStatus status;
    IVectorView_ClipboardHistoryItem *items;
};

static inline struct clipboard_history_result *chr_from_iface(IClipboardHistoryItemsResult *iface)
{
    return CONTAINING_RECORD(iface, struct clipboard_history_result, IClipboardHistoryItemsResult_iface);
}

static HRESULT WINAPI chr_QueryInterface(IClipboardHistoryItemsResult *iface, REFIID iid, void **out)
{
    struct clipboard_history_result *impl = chr_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IClipboardHistoryItemsResult))
    {
        *out = &impl->IClipboardHistoryItemsResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI chr_AddRef(IClipboardHistoryItemsResult *iface)
{
    return InterlockedIncrement(&chr_from_iface(iface)->ref);
}

static ULONG WINAPI chr_Release(IClipboardHistoryItemsResult *iface)
{
    struct clipboard_history_result *impl = chr_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->items) IVectorView_ClipboardHistoryItem_Release(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI chr_GetIids(IClipboardHistoryItemsResult *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IClipboardHistoryItemsResult };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI chr_GetRuntimeClassName(IClipboardHistoryItemsResult *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_ClipboardHistoryItemsResult, name);
}

static HRESULT WINAPI chr_GetTrustLevel(IClipboardHistoryItemsResult *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI chr_get_Status(IClipboardHistoryItemsResult *iface,
                                     ClipboardHistoryItemsResultStatus *value)
{
    if (!value) return E_INVALIDARG;
    *value = chr_from_iface(iface)->status;
    return S_OK;
}

static HRESULT WINAPI chr_get_Items(IClipboardHistoryItemsResult *iface,
                                    IVectorView_ClipboardHistoryItem **value)
{
    struct clipboard_history_result *impl = chr_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->items;
    if (*value) IVectorView_ClipboardHistoryItem_AddRef(*value);
    return S_OK;
}

static const IClipboardHistoryItemsResultVtbl chr_vtbl =
{
    chr_QueryInterface,
    chr_AddRef,
    chr_Release,
    chr_GetIids,
    chr_GetRuntimeClassName,
    chr_GetTrustLevel,
    chr_get_Status,
    chr_get_Items,
};

static HRESULT clipboard_history_result_create(ClipboardHistoryItemsResultStatus status,
                                               IClipboardHistoryItemsResult **out)
{
    struct clipboard_history_result *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    hr = dt_create_history_item_vector_view(&impl->items);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    impl->IClipboardHistoryItemsResult_iface.lpVtbl = &chr_vtbl;
    impl->ref = 1;
    impl->status = status;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IClipboardHistoryItemsResult_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IClipboardHistoryItemsResult_iface;
    return S_OK;
}

/* =====================================================================
 * Clipboard Statics & Win32 Bridge
 * ===================================================================== */

struct cb_event_slot
{
    INT64 token;
    IUnknown *handler;
};

struct cb_event_list
{
    struct cb_event_slot *slots;
    UINT32 count;
    UINT32 cap;
};

static SRWLOCK clipboard_lock = SRWLOCK_INIT;
static LONG64 clipboard_next_token = 0;
static IDataPackage *clipboard_active_pkg = NULL;
static DWORD clipboard_active_seq = 0;
static UINT clipboard_cf_html = 0;
static UINT clipboard_cf_rtf = 0;

static struct cb_event_list cb_content_changed = { NULL, 0, 0 };
static struct cb_event_list cb_history_changed = { NULL, 0, 0 };
static struct cb_event_list cb_roaming_enabled_changed = { NULL, 0, 0 };
static struct cb_event_list cb_history_enabled_changed = { NULL, 0, 0 };

static void clipboard_ensure_formats(void)
{
    if (!clipboard_cf_html)
        clipboard_cf_html = RegisterClipboardFormatW(DT_FMT_HTML);
    if (!clipboard_cf_rtf)
        clipboard_cf_rtf = RegisterClipboardFormatW(DT_FMT_RTF);
}

static HRESULT cb_event_add(struct cb_event_list *list, IUnknown *handler, EventRegistrationToken *token)
{
    if (!handler || !token) return E_INVALIDARG;

    AcquireSRWLockExclusive(&clipboard_lock);
    if (list->count == list->cap)
    {
        UINT32 new_cap = list->cap ? list->cap * 2 : 4;
        struct cb_event_slot *new_slots = realloc(list->slots, new_cap * sizeof(*new_slots));
        if (!new_slots)
        {
            ReleaseSRWLockExclusive(&clipboard_lock);
            return E_OUTOFMEMORY;
        }
        list->slots = new_slots;
        list->cap = new_cap;
    }
    token->value = InterlockedIncrement64(&clipboard_next_token);
    IUnknown_AddRef(handler);
    list->slots[list->count].token = token->value;
    list->slots[list->count].handler = handler;
    list->count++;
    ReleaseSRWLockExclusive(&clipboard_lock);
    return S_OK;
}

static void cb_event_remove(struct cb_event_list *list, EventRegistrationToken token)
{
    UINT32 i;

    AcquireSRWLockExclusive(&clipboard_lock);
    for (i = 0; i < list->count; i++)
    {
        if (list->slots[i].token == token.value)
        {
            if (list->slots[i].handler) IUnknown_Release(list->slots[i].handler);
            if (i + 1 < list->count)
                memmove(&list->slots[i], &list->slots[i + 1],
                        (list->count - i - 1) * sizeof(*list->slots));
            list->count--;
            break;
        }
    }
    ReleaseSRWLockExclusive(&clipboard_lock);
}

static void cb_fire_content_changed(void)
{
    IUnknown **handlers = NULL;
    UINT32 count = 0, i;

    AcquireSRWLockShared(&clipboard_lock);
    count = cb_content_changed.count;
    if (count)
    {
        handlers = calloc(count, sizeof(IUnknown *));
        if (handlers)
        {
            for (i = 0; i < count; i++)
            {
                handlers[i] = cb_content_changed.slots[i].handler;
                IUnknown_AddRef(handlers[i]);
            }
        }
    }
    ReleaseSRWLockShared(&clipboard_lock);

    if (!handlers || !count)
    {
        free(handlers);
        return;
    }

    for (i = 0; i < count; i++)
    {
        IEventHandler_IInspectable *h = (IEventHandler_IInspectable *)handlers[i];
        IEventHandler_IInspectable_Invoke(h, NULL, NULL);
        IUnknown_Release(handlers[i]);
    }
    free(handlers);
}

static void win32_set_unicode_text(HSTRING text)
{
    const WCHAR *raw;
    UINT32 len = 0;
    SIZE_T bytes;
    HGLOBAL hmem;
    WCHAR *dst;

    raw = text ? WindowsGetStringRawBuffer(text, &len) : L"";
    bytes = ((SIZE_T)len + 1) * sizeof(WCHAR);
    hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hmem) return;

    dst = GlobalLock(hmem);
    if (!dst)
    {
        GlobalFree(hmem);
        return;
    }
    if (len) memcpy(dst, raw, (SIZE_T)len * sizeof(WCHAR));
    dst[len] = 0;
    GlobalUnlock(hmem);

    if (!SetClipboardData(CF_UNICODETEXT, hmem))
        GlobalFree(hmem);
}

static void win32_set_utf8_format(UINT cf, HSTRING str)
{
    const WCHAR *raw;
    UINT32 len = 0;
    int utf8_len = 0;
    HGLOBAL hmem;
    char *dst;

    if (!cf) return;
    raw = str ? WindowsGetStringRawBuffer(str, &len) : L"";
    if (len)
    {
        utf8_len = WideCharToMultiByte(CP_UTF8, 0, raw, (int)len, NULL, 0, NULL, NULL);
        if (utf8_len < 0) return;
    }

    hmem = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)utf8_len + 1);
    if (!hmem) return;

    dst = GlobalLock(hmem);
    if (!dst)
    {
        GlobalFree(hmem);
        return;
    }
    if (utf8_len > 0)
        WideCharToMultiByte(CP_UTF8, 0, raw, (int)len, dst, utf8_len, NULL, NULL);
    dst[utf8_len] = '\0';
    GlobalUnlock(hmem);

    if (!SetClipboardData(cf, hmem))
        GlobalFree(hmem);
}

static void clipboard_sync_pkg_to_win32(IDataPackage *content)
{
    HSTRING text = NULL, html = NULL, rtf = NULL;
    BOOL has_text, has_html, has_rtf;

    clipboard_ensure_formats();

    has_text = (dt_data_package_extract_text(content, &text) == S_OK);
    has_html = (dt_data_package_extract_html(content, &html) == S_OK);
    has_rtf = (dt_data_package_extract_rtf(content, &rtf) == S_OK);

    if (OpenClipboard(NULL))
    {
        EmptyClipboard();
        if (has_text) win32_set_unicode_text(text);
        if (has_html && clipboard_cf_html) win32_set_utf8_format(clipboard_cf_html, html);
        if (has_rtf && clipboard_cf_rtf) win32_set_utf8_format(clipboard_cf_rtf, rtf);
        CloseClipboard();
    }
    else
    {
        WARN("OpenClipboard(NULL) failed: %lu.\n", GetLastError());
    }

    WindowsDeleteString(text);
    WindowsDeleteString(html);
    WindowsDeleteString(rtf);
}

static HRESULT clipboard_read_win32_utf8_format(UINT cf, HSTRING *out)
{
    HANDLE hmem;
    const char *src;
    SIZE_T max_bytes, slen = 0;
    int wlen;
    WCHAR *wbuf;
    HRESULT hr;

    *out = NULL;
    if (!cf || !IsClipboardFormatAvailable(cf)) return S_FALSE;

    hmem = GetClipboardData(cf);
    if (!hmem) return S_FALSE;

    max_bytes = GlobalSize(hmem);
    src = GlobalLock(hmem);
    if (!src) return S_FALSE;

    while (slen < max_bytes && src[slen] != '\0') slen++;

    if (!slen)
    {
        GlobalUnlock(hmem);
        return S_OK;
    }

    wlen = MultiByteToWideChar(CP_UTF8, 0, src, (int)slen, NULL, 0);
    if (wlen <= 0)
        wlen = MultiByteToWideChar(CP_ACP, 0, src, (int)slen, NULL, 0);

    if (wlen <= 0)
    {
        GlobalUnlock(hmem);
        return S_FALSE;
    }

    wbuf = malloc((size_t)wlen * sizeof(WCHAR));
    if (!wbuf)
    {
        GlobalUnlock(hmem);
        return E_OUTOFMEMORY;
    }

    if (MultiByteToWideChar(CP_UTF8, 0, src, (int)slen, wbuf, wlen) <= 0)
        MultiByteToWideChar(CP_ACP, 0, src, (int)slen, wbuf, wlen);
    GlobalUnlock(hmem);

    hr = WindowsCreateString(wbuf, (UINT32)wlen, out);
    free(wbuf);
    return hr;
}

static HRESULT clipboard_clear_internal(void)
{
    IDataPackage *old_pkg;
    DWORD seq;

    if (OpenClipboard(NULL))
    {
        EmptyClipboard();
        CloseClipboard();
    }
    seq = GetClipboardSequenceNumber();

    AcquireSRWLockExclusive(&clipboard_lock);
    old_pkg = clipboard_active_pkg;
    clipboard_active_pkg = NULL;
    clipboard_active_seq = seq;
    ReleaseSRWLockExclusive(&clipboard_lock);

    if (old_pkg)
    {
        dt_data_package_notify_destroyed(old_pkg);
        IDataPackage_Release(old_pkg);
    }

    cb_fire_content_changed();
    return S_OK;
}

static HRESULT clipboard_set_content_internal(IDataPackage *content)
{
    IDataPackage *old_pkg;
    DWORD seq;

    if (!content)
        return clipboard_clear_internal();

    clipboard_sync_pkg_to_win32(content);
    seq = GetClipboardSequenceNumber();

    IDataPackage_AddRef(content);
    AcquireSRWLockExclusive(&clipboard_lock);
    old_pkg = clipboard_active_pkg;
    clipboard_active_pkg = content;
    clipboard_active_seq = seq;
    ReleaseSRWLockExclusive(&clipboard_lock);

    if (old_pkg && old_pkg != content)
        dt_data_package_notify_destroyed(old_pkg);
    if (old_pkg)
        IDataPackage_Release(old_pkg);

    cb_fire_content_changed();
    return S_OK;
}

struct clipboard_statics
{
    IActivationFactory IActivationFactory_iface;
    IClipboardStatics IClipboardStatics_iface;
    IClipboardStatics2 IClipboardStatics2_iface;
    LONG ref;
};

static inline struct clipboard_statics *cb_from_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct clipboard_statics, IActivationFactory_iface);
}

static HRESULT WINAPI cb_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct clipboard_statics *impl = cb_from_factory(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClipboardStatics))
    {
        *out = &impl->IClipboardStatics_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClipboardStatics2))
    {
        *out = &impl->IClipboardStatics2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cb_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&cb_from_factory(iface)->ref);
}

static ULONG WINAPI cb_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&cb_from_factory(iface)->ref);
}

static HRESULT WINAPI cb_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[3] =
    {
        IID_IActivationFactory,
        IID_IClipboardStatics,
        IID_IClipboardStatics2,
    };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI cb_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI cb_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cb_factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl cb_factory_vtbl =
{
    cb_factory_QueryInterface,
    cb_factory_AddRef,
    cb_factory_Release,
    cb_factory_GetIids,
    cb_factory_GetRuntimeClassName,
    cb_factory_GetTrustLevel,
    cb_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(cb_statics, IClipboardStatics, struct clipboard_statics, IActivationFactory_iface)

static HRESULT WINAPI cb_GetContent(IClipboardStatics *iface, IDataPackageView **result)
{
    IDataPackage *pkg = NULL;
    DWORD cur_seq;
    HRESULT hr;

    TRACE("iface %p, result %p.\n", iface, result);

    if (!result) return E_INVALIDARG;
    *result = NULL;

    cur_seq = GetClipboardSequenceNumber();

    AcquireSRWLockShared(&clipboard_lock);
    if (clipboard_active_pkg && clipboard_active_seq == cur_seq)
    {
        pkg = clipboard_active_pkg;
        IDataPackage_AddRef(pkg);
    }
    ReleaseSRWLockShared(&clipboard_lock);

    if (pkg)
    {
        hr = IDataPackage_GetView(pkg, result);
        IDataPackage_Release(pkg);
        return hr;
    }

    /* Synthesize DataPackage from Win32 clipboard */
    hr = dt_data_package_create(&pkg);
    if (FAILED(hr)) return hr;

    clipboard_ensure_formats();
    if (OpenClipboard(NULL))
    {
        if (IsClipboardFormatAvailable(CF_UNICODETEXT))
        {
            HANDLE hmem = GetClipboardData(CF_UNICODETEXT);
            if (hmem)
            {
                SIZE_T max_wchars = GlobalSize(hmem) / sizeof(WCHAR);
                const WCHAR *wsrc = GlobalLock(hmem);
                if (wsrc)
                {
                    SIZE_T wlen = 0;
                    HSTRING hstr = NULL;
                    while (wlen < max_wchars && wsrc[wlen] != 0) wlen++;
                    if (SUCCEEDED(WindowsCreateString(wsrc, (UINT32)wlen, &hstr)))
                    {
                        IDataPackage_SetText(pkg, hstr);
                        WindowsDeleteString(hstr);
                    }
                    GlobalUnlock(hmem);
                }
            }
        }

        if (clipboard_cf_html)
        {
            HSTRING html = NULL;
            if (clipboard_read_win32_utf8_format(clipboard_cf_html, &html) == S_OK)
            {
                IDataPackage_SetHtmlFormat(pkg, html);
                WindowsDeleteString(html);
            }
        }

        if (clipboard_cf_rtf)
        {
            HSTRING rtf = NULL;
            if (clipboard_read_win32_utf8_format(clipboard_cf_rtf, &rtf) == S_OK)
            {
                IDataPackage_SetRtf(pkg, rtf);
                WindowsDeleteString(rtf);
            }
        }

        CloseClipboard();
    }

    hr = IDataPackage_GetView(pkg, result);
    IDataPackage_Release(pkg);
    return hr;
}

static HRESULT WINAPI cb_SetContent(IClipboardStatics *iface, IDataPackage *content)
{
    TRACE("iface %p, content %p.\n", iface, content);
    return clipboard_set_content_internal(content);
}

static HRESULT WINAPI cb_Flush(IClipboardStatics *iface)
{
    IDataPackage *pkg = NULL;
    DWORD seq;

    TRACE("iface %p.\n", iface);

    AcquireSRWLockShared(&clipboard_lock);
    if (clipboard_active_pkg)
    {
        pkg = clipboard_active_pkg;
        IDataPackage_AddRef(pkg);
    }
    ReleaseSRWLockShared(&clipboard_lock);

    if (pkg)
    {
        dt_data_package_materialize_providers(pkg);
        clipboard_sync_pkg_to_win32(pkg);
        seq = GetClipboardSequenceNumber();

        AcquireSRWLockExclusive(&clipboard_lock);
        if (clipboard_active_pkg == pkg)
            clipboard_active_seq = seq;
        ReleaseSRWLockExclusive(&clipboard_lock);

        IDataPackage_Release(pkg);
    }
    return S_OK;
}

static HRESULT WINAPI cb_Clear(IClipboardStatics *iface)
{
    TRACE("iface %p.\n", iface);
    return clipboard_clear_internal();
}

static HRESULT WINAPI cb_add_ContentChanged(IClipboardStatics *iface,
                                            IEventHandler_IInspectable *handler,
                                            EventRegistrationToken *token)
{
    TRACE("iface %p, handler %p, token %p.\n", iface, handler, token);
    return cb_event_add(&cb_content_changed, (IUnknown *)handler, token);
}

static HRESULT WINAPI cb_remove_ContentChanged(IClipboardStatics *iface, EventRegistrationToken token)
{
    TRACE("iface %p, token %I64d.\n", iface, token.value);
    cb_event_remove(&cb_content_changed, token);
    return S_OK;
}

static const IClipboardStaticsVtbl cb_statics_vtbl =
{
    cb_statics_QueryInterface,
    cb_statics_AddRef,
    cb_statics_Release,
    cb_statics_GetIids,
    cb_statics_GetRuntimeClassName,
    cb_statics_GetTrustLevel,
    cb_GetContent,
    cb_SetContent,
    cb_Flush,
    cb_Clear,
    cb_add_ContentChanged,
    cb_remove_ContentChanged,
};

DEFINE_IINSPECTABLE(cb_statics2, IClipboardStatics2, struct clipboard_statics, IActivationFactory_iface)

static HRESULT WINAPI cb2_GetHistoryItemsAsync(IClipboardStatics2 *iface,
                                               IAsyncOperation_ClipboardHistoryItemsResult **operation)
{
    IClipboardHistoryItemsResult *res = NULL;
    HRESULT hr;

    TRACE("iface %p, operation %p.\n", iface, operation);

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = clipboard_history_result_create(ClipboardHistoryItemsResultStatus_ClipboardHistoryDisabled, &res);
    if (FAILED(hr)) return hr;

    hr = dt_create_async_op_clipboard_history(S_OK, res, operation);
    IClipboardHistoryItemsResult_Release(res);
    return hr;
}

static HRESULT WINAPI cb2_ClearHistory(IClipboardStatics2 *iface, boolean *result)
{
    TRACE("iface %p, result %p.\n", iface, result);
    if (!result) return E_INVALIDARG;
    *result = TRUE;
    return S_OK;
}

static HRESULT WINAPI cb2_DeleteItemFromHistory(IClipboardStatics2 *iface,
                                                IClipboardHistoryItem *item, boolean *result)
{
    TRACE("iface %p, item %p, result %p.\n", iface, item, result);
    if (!result) return E_INVALIDARG;
    *result = FALSE;
    return S_OK;
}

static HRESULT WINAPI cb2_SetHistoryItemAsContent(IClipboardStatics2 *iface,
                                                  IClipboardHistoryItem *item,
                                                  SetHistoryItemAsContentStatus *result)
{
    TRACE("iface %p, item %p, result %p.\n", iface, item, result);
    if (!result) return E_INVALIDARG;
    *result = SetHistoryItemAsContentStatus_ItemDeleted;
    return S_OK;
}

static HRESULT WINAPI cb2_IsHistoryEnabled(IClipboardStatics2 *iface, boolean *result)
{
    TRACE("iface %p, result %p.\n", iface, result);
    if (!result) return E_INVALIDARG;
    *result = FALSE;
    return S_OK;
}

static HRESULT WINAPI cb2_IsRoamingEnabled(IClipboardStatics2 *iface, boolean *result)
{
    TRACE("iface %p, result %p.\n", iface, result);
    if (!result) return E_INVALIDARG;
    *result = FALSE;
    return S_OK;
}

static HRESULT WINAPI cb2_SetContentWithOptions(IClipboardStatics2 *iface,
                                                IDataPackage *content,
                                                IClipboardContentOptions *options,
                                                boolean *result)
{
    HRESULT hr;

    TRACE("iface %p, content %p, options %p, result %p.\n", iface, content, options, result);

    if (!result) return E_INVALIDARG;
    *result = FALSE;

    hr = clipboard_set_content_internal(content);
    if (SUCCEEDED(hr)) *result = TRUE;
    return hr;
}

static HRESULT WINAPI cb2_add_HistoryChanged(IClipboardStatics2 *iface,
                                             IEventHandler_ClipboardHistoryChangedEventArgs *handler,
                                             EventRegistrationToken *token)
{
    TRACE("iface %p, handler %p, token %p.\n", iface, handler, token);
    return cb_event_add(&cb_history_changed, (IUnknown *)handler, token);
}

static HRESULT WINAPI cb2_remove_HistoryChanged(IClipboardStatics2 *iface, EventRegistrationToken token)
{
    TRACE("iface %p, token %I64d.\n", iface, token.value);
    cb_event_remove(&cb_history_changed, token);
    return S_OK;
}

static HRESULT WINAPI cb2_add_RoamingEnabledChanged(IClipboardStatics2 *iface,
                                                    IEventHandler_IInspectable *handler,
                                                    EventRegistrationToken *token)
{
    TRACE("iface %p, handler %p, token %p.\n", iface, handler, token);
    return cb_event_add(&cb_roaming_enabled_changed, (IUnknown *)handler, token);
}

static HRESULT WINAPI cb2_remove_RoamingEnabledChanged(IClipboardStatics2 *iface, EventRegistrationToken token)
{
    TRACE("iface %p, token %I64d.\n", iface, token.value);
    cb_event_remove(&cb_roaming_enabled_changed, token);
    return S_OK;
}

static HRESULT WINAPI cb2_add_HistoryEnabledChanged(IClipboardStatics2 *iface,
                                                    IEventHandler_IInspectable *handler,
                                                    EventRegistrationToken *token)
{
    TRACE("iface %p, handler %p, token %p.\n", iface, handler, token);
    return cb_event_add(&cb_history_enabled_changed, (IUnknown *)handler, token);
}

static HRESULT WINAPI cb2_remove_HistoryEnabledChanged(IClipboardStatics2 *iface, EventRegistrationToken token)
{
    TRACE("iface %p, token %I64d.\n", iface, token.value);
    cb_event_remove(&cb_history_enabled_changed, token);
    return S_OK;
}

static const IClipboardStatics2Vtbl cb_statics2_vtbl =
{
    cb_statics2_QueryInterface,
    cb_statics2_AddRef,
    cb_statics2_Release,
    cb_statics2_GetIids,
    cb_statics2_GetRuntimeClassName,
    cb_statics2_GetTrustLevel,
    cb2_GetHistoryItemsAsync,
    cb2_ClearHistory,
    cb2_DeleteItemFromHistory,
    cb2_SetHistoryItemAsContent,
    cb2_IsHistoryEnabled,
    cb2_IsRoamingEnabled,
    cb2_SetContentWithOptions,
    cb2_add_HistoryChanged,
    cb2_remove_HistoryChanged,
    cb2_add_RoamingEnabledChanged,
    cb2_remove_RoamingEnabledChanged,
    cb2_add_HistoryEnabledChanged,
    cb2_remove_HistoryEnabledChanged,
};

static struct clipboard_statics cb_statics_singleton =
{
    { &cb_factory_vtbl },
    { &cb_statics_vtbl },
    { &cb_statics2_vtbl },
    1,
};

IActivationFactory *clipboard_factory = &cb_statics_singleton.IActivationFactory_iface;
