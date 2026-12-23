/*
 * Unit tests for windows.applicationmodel.datatransfer.dll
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

#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winstring.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Security_EnterpriseData
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_ApplicationModel_DataTransfer
#include "windows.foundation.h"
#include "windows.security.enterprisedata.h"
#include "windows.storage.h"
#include "windows.storage.streams.h"
#include "windows.ui.h"
#include "windows.applicationmodel.datatransfer.h"

#include "wine/test.h"

DEFINE_GUID(IID_TestReferenceTracker, 0x11d3b13a, 0x180e, 0x4789, 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6);

static void check_no_reference_tracker(IUnknown *unk, const char *name)
{
    void *obj = (void *)0xdeadbeef;
    HRESULT hr = IUnknown_QueryInterface(unk, &IID_TestReferenceTracker, &obj);
    ok(hr == E_NOINTERFACE && obj == NULL, "%s: IReferenceTracker returned hr %#lx, obj %p.\n", name, hr, obj);
}

static HSTRING make_hstring(const WCHAR *s)
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString(s, (UINT32)wcslen(s), &h);
    ok(hr == S_OK, "WindowsCreateString failed: %#lx.\n", hr);
    return h;
}

/* =====================================================================
 * Test helpers: delegates
 * ===================================================================== */

struct test_provider_handler
{
    IDataProviderHandler IDataProviderHandler_iface;
    LONG ref;
    int invoke_count;
    const WCHAR *reply_text;
};

static inline struct test_provider_handler *tph_from_iface(IDataProviderHandler *iface)
{
    return CONTAINING_RECORD(iface, struct test_provider_handler, IDataProviderHandler_iface);
}

static HRESULT WINAPI tph_QueryInterface(IDataProviderHandler *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDataProviderHandler))
    {
        *out = iface;
        IDataProviderHandler_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tph_AddRef(IDataProviderHandler *iface)
{
    return InterlockedIncrement(&tph_from_iface(iface)->ref);
}

static ULONG WINAPI tph_Release(IDataProviderHandler *iface)
{
    return InterlockedDecrement(&tph_from_iface(iface)->ref);
}

static HRESULT WINAPI tph_Invoke(IDataProviderHandler *iface, IDataProviderRequest *req)
{
    struct test_provider_handler *impl = tph_from_iface(iface);
    IPropertyValueStatics *pvs = NULL;
    IInspectable *boxed = NULL;
    HSTRING cls, val;
    HRESULT hr;

    impl->invoke_count++;

    cls = make_hstring(RuntimeClass_Windows_Foundation_PropertyValue);
    hr = RoGetActivationFactory(cls, &IID_IPropertyValueStatics, (void **)&pvs);
    WindowsDeleteString(cls);
    if (SUCCEEDED(hr) && pvs)
    {
        val = make_hstring(impl->reply_text);
        hr = IPropertyValueStatics_CreateString(pvs, val, &boxed);
        WindowsDeleteString(val);
        IPropertyValueStatics_Release(pvs);
        if (SUCCEEDED(hr) && boxed)
        {
            IDataProviderRequest_SetData(req, boxed);
            IInspectable_Release(boxed);
        }
    }
    return S_OK;
}

static const IDataProviderHandlerVtbl tph_vtbl =
{
    tph_QueryInterface,
    tph_AddRef,
    tph_Release,
    tph_Invoke,
};

struct test_op_completed_handler
{
    ITypedEventHandler_DataPackage_OperationCompletedEventArgs iface;
    LONG ref;
    int invoke_count;
    DataPackageOperation last_op;
    WCHAR last_format[64];
};

static inline struct test_op_completed_handler *toch_from_iface(
    ITypedEventHandler_DataPackage_OperationCompletedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct test_op_completed_handler, iface);
}

static HRESULT WINAPI toch_QueryInterface(ITypedEventHandler_DataPackage_OperationCompletedEventArgs *iface,
                                          REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_ITypedEventHandler_DataPackage_OperationCompletedEventArgs))
    {
        *out = iface;
        InterlockedIncrement(&toch_from_iface(iface)->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI toch_AddRef(ITypedEventHandler_DataPackage_OperationCompletedEventArgs *iface)
{
    return InterlockedIncrement(&toch_from_iface(iface)->ref);
}

static ULONG WINAPI toch_Release(ITypedEventHandler_DataPackage_OperationCompletedEventArgs *iface)
{
    return InterlockedDecrement(&toch_from_iface(iface)->ref);
}

static HRESULT WINAPI toch_Invoke(ITypedEventHandler_DataPackage_OperationCompletedEventArgs *iface,
                                  IDataPackage *sender, IOperationCompletedEventArgs *args)
{
    struct test_op_completed_handler *impl = toch_from_iface(iface);
    IOperationCompletedEventArgs2 *args2 = NULL;
    HSTRING fmt = NULL;

    impl->invoke_count++;
    IOperationCompletedEventArgs_get_Operation(args, &impl->last_op);
    if (SUCCEEDED(IOperationCompletedEventArgs_QueryInterface(
            args, &IID_IOperationCompletedEventArgs2, (void **)&args2)))
    {
        if (SUCCEEDED(IOperationCompletedEventArgs2_get_AcceptedFormatId(args2, &fmt)) && fmt)
        {
            lstrcpynW(impl->last_format, WindowsGetStringRawBuffer(fmt, NULL), ARRAY_SIZE(impl->last_format));
            WindowsDeleteString(fmt);
        }
        IOperationCompletedEventArgs2_Release(args2);
    }
    return S_OK;
}

static const ITypedEventHandler_DataPackage_OperationCompletedEventArgsVtbl toch_vtbl =
{
    toch_QueryInterface,
    toch_AddRef,
    toch_Release,
    toch_Invoke,
};

struct test_event_handler
{
    IEventHandler_IInspectable iface;
    LONG ref;
    int invoke_count;
};

static inline struct test_event_handler *teh_from_iface(IEventHandler_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct test_event_handler, iface);
}

static HRESULT WINAPI teh_QueryInterface(IEventHandler_IInspectable *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IEventHandler_IInspectable))
    {
        *out = iface;
        InterlockedIncrement(&teh_from_iface(iface)->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI teh_AddRef(IEventHandler_IInspectable *iface)
{
    return InterlockedIncrement(&teh_from_iface(iface)->ref);
}

static ULONG WINAPI teh_Release(IEventHandler_IInspectable *iface)
{
    return InterlockedDecrement(&teh_from_iface(iface)->ref);
}

static HRESULT WINAPI teh_Invoke(IEventHandler_IInspectable *iface, IInspectable *sender, IInspectable *args)
{
    teh_from_iface(iface)->invoke_count++;
    return S_OK;
}

static const IEventHandler_IInspectableVtbl teh_vtbl =
{
    teh_QueryInterface,
    teh_AddRef,
    teh_Release,
    teh_Invoke,
};

/* =====================================================================
 * Tests
 * ===================================================================== */

static void test_StandardDataFormats(void)
{
    IActivationFactory *factory = NULL;
    IStandardDataFormatsStatics *s1 = NULL;
    IStandardDataFormatsStatics2 *s2 = NULL;
    IStandardDataFormatsStatics3 *s3 = NULL;
    HSTRING cls, val = NULL;
    HRESULT hr;

    cls = make_hstring(RuntimeClass_Windows_ApplicationModel_DataTransfer_StandardDataFormats);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(cls);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("StandardDataFormats not registered.\n");
        return;
    }
    ok(hr == S_OK && factory != NULL, "RoGetActivationFactory failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)factory, "StandardDataFormats");

    hr = IActivationFactory_QueryInterface(factory, &IID_IStandardDataFormatsStatics, (void **)&s1);
    ok(hr == S_OK, "QI IStandardDataFormatsStatics failed: %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IStandardDataFormatsStatics2, (void **)&s2);
    ok(hr == S_OK, "QI IStandardDataFormatsStatics2 failed: %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IStandardDataFormatsStatics3, (void **)&s3);
    ok(hr == S_OK, "QI IStandardDataFormatsStatics3 failed: %#lx.\n", hr);

    hr = IStandardDataFormatsStatics_get_Text(s1, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"Text"), "Text got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics_get_Uri(s1, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"UniformResourceIdentifier"), "Uri got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics_get_Html(s1, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"HTML Format"), "Html got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics_get_Rtf(s1, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"Rich Text Format"), "Rtf got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics_get_Bitmap(s1, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"Bitmap"), "Bitmap got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics_get_StorageItems(s1, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"Shell IDList Array"), "StorageItems got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics2_get_WebLink(s2, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"UniformResourceLocatorW"), "WebLink got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics2_get_ApplicationLink(s2, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"ApplicationLink"), "AppLink got %#lx.\n", hr);
    WindowsDeleteString(val);

    hr = IStandardDataFormatsStatics3_get_UserActivityJsonArray(s3, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"UserActivityJsonArray"), "UserActivityJsonArray got %#lx.\n", hr);
    WindowsDeleteString(val);

    IStandardDataFormatsStatics3_Release(s3);
    IStandardDataFormatsStatics2_Release(s2);
    IStandardDataFormatsStatics_Release(s1);
    IActivationFactory_Release(factory);
}

static void test_HtmlFormatHelper(void)
{
    IHtmlFormatHelperStatics *helper = NULL;
    HSTRING cls, frag, cf_html = NULL, extracted = NULL;
    const WCHAR *raw;
    HRESULT hr;

    cls = make_hstring(RuntimeClass_Windows_ApplicationModel_DataTransfer_HtmlFormatHelper);
    hr = RoGetActivationFactory(cls, &IID_IHtmlFormatHelperStatics, (void **)&helper);
    WindowsDeleteString(cls);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("HtmlFormatHelper not registered.\n");
        return;
    }
    ok(hr == S_OK && helper != NULL, "RoGetActivationFactory failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)helper, "HtmlFormatHelper");

    frag = make_hstring(L"<p>Hello <b>World</b></p>");
    hr = IHtmlFormatHelperStatics_CreateHtmlFormat(helper, frag, &cf_html);
    WindowsDeleteString(frag);
    ok(hr == S_OK && cf_html != NULL, "CreateHtmlFormat failed: %#lx.\n", hr);

    raw = WindowsGetStringRawBuffer(cf_html, NULL);
    ok(wcsstr(raw, L"Version:0.9\r\n") == raw, "missing Version:0.9 header.\n");
    ok(wcsstr(raw, L"StartHTML:0000000105\r\n") != NULL, "missing StartHTML:0000000105.\n");
    ok(wcsstr(raw, L"StartFragment:0000000141\r\n") != NULL, "missing StartFragment:0000000141.\n");
    ok(wcsstr(raw, L"EndFragment:0000000166\r\n") != NULL, "missing EndFragment:0000000166.\n");
    ok(wcsstr(raw, L"EndHTML:0000000202\r\n") != NULL, "missing EndHTML:0000000202.\n");

    hr = IHtmlFormatHelperStatics_GetStaticFragment(helper, cf_html, &extracted);
    ok(hr == S_OK && extracted != NULL, "GetStaticFragment failed: %#lx.\n", hr);
    ok(!wcscmp(WindowsGetStringRawBuffer(extracted, NULL), L"<p>Hello <b>World</b></p>"),
       "unexpected fragment: %s.\n", wine_dbgstr_w(WindowsGetStringRawBuffer(extracted, NULL)));
    WindowsDeleteString(extracted);
    WindowsDeleteString(cf_html);

    /* Test script stripping */
    frag = make_hstring(L"<div>Safe<SCRIPT type=\"text/javascript\">alert(1)</SCRIPT>Text<script>x()</script></div>");
    hr = IHtmlFormatHelperStatics_CreateHtmlFormat(helper, frag, &cf_html);
    WindowsDeleteString(frag);
    ok(hr == S_OK, "CreateHtmlFormat failed: %#lx.\n", hr);

    hr = IHtmlFormatHelperStatics_GetStaticFragment(helper, cf_html, &extracted);
    ok(hr == S_OK && extracted != NULL, "GetStaticFragment failed: %#lx.\n", hr);
    ok(!wcscmp(WindowsGetStringRawBuffer(extracted, NULL), L"<div>SafeText</div>"),
       "script not stripped: %s.\n", wine_dbgstr_w(WindowsGetStringRawBuffer(extracted, NULL)));
    WindowsDeleteString(extracted);
    WindowsDeleteString(cf_html);

    /* Test byte-offset fallback without markers */
    cf_html = make_hstring(
        L"Version:0.9\r\n"
        L"StartHTML:0000000105\r\n"
        L"EndHTML:0000000140\r\n"
        L"StartFragment:0000000117\r\n"
        L"EndFragment:0000000126\r\n"
        L"<html><body><b>Hi</b></body></html>");
    hr = IHtmlFormatHelperStatics_GetStaticFragment(helper, cf_html, &extracted);
    ok(hr == S_OK && extracted != NULL, "GetStaticFragment offset fallback failed: %#lx.\n", hr);
    ok(!wcscmp(WindowsGetStringRawBuffer(extracted, NULL), L"<b>Hi</b>"),
       "unexpected offset slice: %s.\n", wine_dbgstr_w(WindowsGetStringRawBuffer(extracted, NULL)));
    WindowsDeleteString(extracted);
    WindowsDeleteString(cf_html);

    IHtmlFormatHelperStatics_Release(helper);
}

static void test_ClipboardContentOptions(void)
{
    IInspectable *inst = NULL;
    IClipboardContentOptions *opts = NULL;
    IVector_HSTRING *roaming = NULL, *history = NULL;
    HSTRING cls, fmt, out_fmt = NULL;
    boolean flag = FALSE;
    UINT32 size = 99;
    HRESULT hr;

    cls = make_hstring(RuntimeClass_Windows_ApplicationModel_DataTransfer_ClipboardContentOptions);
    hr = RoActivateInstance(cls, &inst);
    WindowsDeleteString(cls);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("ClipboardContentOptions not registered.\n");
        return;
    }
    ok(hr == S_OK && inst != NULL, "RoActivateInstance failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)inst, "ClipboardContentOptions");

    hr = IInspectable_QueryInterface(inst, &IID_IClipboardContentOptions, (void **)&opts);
    IInspectable_Release(inst);
    ok(hr == S_OK && opts != NULL, "QI IClipboardContentOptions failed: %#lx.\n", hr);

    hr = IClipboardContentOptions_get_IsRoamable(opts, &flag);
    ok(hr == S_OK && flag == TRUE, "default IsRoamable got hr %#lx, flag %d.\n", hr, flag);
    hr = IClipboardContentOptions_put_IsRoamable(opts, FALSE);
    ok(hr == S_OK, "put_IsRoamable failed: %#lx.\n", hr);
    hr = IClipboardContentOptions_get_IsRoamable(opts, &flag);
    ok(hr == S_OK && flag == FALSE, "updated IsRoamable got hr %#lx, flag %d.\n", hr, flag);

    hr = IClipboardContentOptions_get_IsAllowedInHistory(opts, &flag);
    ok(hr == S_OK && flag == TRUE, "default IsAllowedInHistory got hr %#lx, flag %d.\n", hr, flag);
    hr = IClipboardContentOptions_put_IsAllowedInHistory(opts, FALSE);
    ok(hr == S_OK, "put_IsAllowedInHistory failed: %#lx.\n", hr);
    hr = IClipboardContentOptions_get_IsAllowedInHistory(opts, &flag);
    ok(hr == S_OK && flag == FALSE, "updated IsAllowedInHistory got hr %#lx, flag %d.\n", hr, flag);

    hr = IClipboardContentOptions_get_RoamingFormats(opts, &roaming);
    ok(hr == S_OK && roaming != NULL, "get_RoamingFormats failed: %#lx.\n", hr);
    fmt = make_hstring(L"Text");
    hr = IVector_HSTRING_Append(roaming, fmt);
    ok(hr == S_OK, "Append failed: %#lx.\n", hr);
    hr = IVector_HSTRING_get_Size(roaming, &size);
    ok(hr == S_OK && size == 1, "get_Size got %u.\n", size);
    hr = IVector_HSTRING_GetAt(roaming, 0, &out_fmt);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out_fmt, NULL), L"Text"), "GetAt failed.\n");
    WindowsDeleteString(out_fmt);
    WindowsDeleteString(fmt);
    IVector_HSTRING_Release(roaming);

    hr = IClipboardContentOptions_get_HistoryFormats(opts, &history);
    ok(hr == S_OK && history != NULL, "get_HistoryFormats failed: %#lx.\n", hr);
    hr = IVector_HSTRING_get_Size(history, &size);
    ok(hr == S_OK && size == 0, "HistoryFormats initial size %u.\n", size);
    IVector_HSTRING_Release(history);

    IClipboardContentOptions_Release(opts);
}

static void test_DataPackage(void)
{
    IInspectable *inst = NULL;
    IDataPackage *dp = NULL;
    IDataPackage2 *dp2 = NULL;
    IDataPackage3 *dp3 = NULL;
    IDataPackage4 *dp4 = NULL;
    IDataPackagePropertySet *props = NULL;
    IDataPackagePropertySet2 *props2 = NULL;
    IDataPackagePropertySet3 *props3 = NULL;
    IDataPackagePropertySet4 *props4 = NULL;
    IMap_HSTRING_IInspectable *props_map = NULL;
    IMap_HSTRING_RandomAccessStreamReference *res_map = NULL;
    IDataPackageView *view = NULL;
    IDataPackageView2 *view2 = NULL;
    IDataPackageView3 *view3 = NULL;
    IDataPackageView4 *view4 = NULL;
    IDataPackagePropertySetView *pview = NULL;
    IDataPackagePropertySetView5 *pview5 = NULL;
    IVectorView_HSTRING *fmts = NULL;
    IAsyncOperation_HSTRING *str_op = NULL;
    IAsyncOperation_ProtectionPolicyEvaluationResult *prot_op = NULL;
    HSTRING cls, s, out_s = NULL;
    DataPackageOperation op = DataPackageOperation_None;
    ProtectionPolicyEvaluationResult prot_res = ProtectionPolicyEvaluationResult_Blocked;
    EventRegistrationToken tok = { 0 };
    boolean flag = FALSE;
    UINT32 count = 0;
    struct test_provider_handler provider = { { &tph_vtbl }, 1, 0, L"LazyText" };
    struct test_op_completed_handler op_handler = { { &toch_vtbl }, 1, 0, DataPackageOperation_None, { 0 } };
    HRESULT hr;

    cls = make_hstring(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackage);
    hr = RoActivateInstance(cls, &inst);
    WindowsDeleteString(cls);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("DataPackage not registered.\n");
        return;
    }
    ok(hr == S_OK && inst != NULL, "RoActivateInstance(DataPackage) failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)inst, "DataPackage");

    hr = IInspectable_QueryInterface(inst, &IID_IDataPackage, (void **)&dp);
    ok(hr == S_OK, "QI IDataPackage failed: %#lx.\n", hr);
    hr = IInspectable_QueryInterface(inst, &IID_IDataPackage2, (void **)&dp2);
    ok(hr == S_OK, "QI IDataPackage2 failed: %#lx.\n", hr);
    hr = IInspectable_QueryInterface(inst, &IID_IDataPackage3, (void **)&dp3);
    ok(hr == S_OK, "QI IDataPackage3 failed: %#lx.\n", hr);
    hr = IInspectable_QueryInterface(inst, &IID_IDataPackage4, (void **)&dp4);
    ok(hr == S_OK, "QI IDataPackage4 failed: %#lx.\n", hr);
    IInspectable_Release(inst);

    hr = IDataPackage_put_RequestedOperation(dp, DataPackageOperation_Copy);
    ok(hr == S_OK, "put_RequestedOperation failed: %#lx.\n", hr);
    hr = IDataPackage_get_RequestedOperation(dp, &op);
    ok(hr == S_OK && op == DataPackageOperation_Copy, "get_RequestedOperation got %d.\n", op);

    s = make_hstring(L"Hello DataPackage");
    hr = IDataPackage_SetText(dp, s);
    WindowsDeleteString(s);
    ok(hr == S_OK, "SetText failed: %#lx.\n", hr);

    s = make_hstring(L"{\\rtf1 Hello}");
    hr = IDataPackage_SetRtf(dp, s);
    WindowsDeleteString(s);
    ok(hr == S_OK, "SetRtf failed: %#lx.\n", hr);

    s = make_hstring(L"CustomDelayed");
    hr = IDataPackage_SetDataProvider(dp, s, &provider.IDataProviderHandler_iface);
    WindowsDeleteString(s);
    ok(hr == S_OK, "SetDataProvider failed: %#lx.\n", hr);

    /* Properties */
    hr = IDataPackage_get_Properties(dp, &props);
    ok(hr == S_OK && props != NULL, "get_Properties failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)props, "DataPackagePropertySet");

    s = make_hstring(L"My Title");
    hr = IDataPackagePropertySet_put_Title(props, s);
    WindowsDeleteString(s);
    ok(hr == S_OK, "put_Title failed: %#lx.\n", hr);

    hr = IDataPackagePropertySet_QueryInterface(props, &IID_IDataPackagePropertySet2, (void **)&props2);
    ok(hr == S_OK, "QI PropertySet2 failed: %#lx.\n", hr);
    hr = IDataPackagePropertySet_QueryInterface(props, &IID_IDataPackagePropertySet3, (void **)&props3);
    ok(hr == S_OK, "QI PropertySet3 failed: %#lx.\n", hr);
    hr = IDataPackagePropertySet_QueryInterface(props, &IID_IDataPackagePropertySet4, (void **)&props4);
    ok(hr == S_OK, "QI PropertySet4 failed: %#lx.\n", hr);
    hr = IDataPackagePropertySet_QueryInterface(props, &IID_IMap_HSTRING_IInspectable, (void **)&props_map);
    ok(hr == S_OK, "QI IMap failed: %#lx.\n", hr);

    IDataPackagePropertySet2_Release(props2);
    IDataPackagePropertySet3_Release(props3);
    IDataPackagePropertySet4_Release(props4);
    IMap_HSTRING_IInspectable_Release(props_map);
    IDataPackagePropertySet_Release(props);

    /* ResourceMap */
    hr = IDataPackage_get_ResourceMap(dp, &res_map);
    ok(hr == S_OK && res_map != NULL, "get_ResourceMap failed: %#lx.\n", hr);
    IMap_HSTRING_RandomAccessStreamReference_Release(res_map);

    /* OperationCompleted event */
    hr = IDataPackage_add_OperationCompleted(dp, &op_handler.iface, &tok);
    ok(hr == S_OK && tok.value != 0, "add_OperationCompleted failed: %#lx.\n", hr);

    /* View */
    hr = IDataPackage_GetView(dp, &view);
    ok(hr == S_OK && view != NULL, "GetView failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)view, "DataPackageView");

    hr = IDataPackageView_QueryInterface(view, &IID_IDataPackageView2, (void **)&view2);
    ok(hr == S_OK, "QI View2 failed: %#lx.\n", hr);
    hr = IDataPackageView_QueryInterface(view, &IID_IDataPackageView3, (void **)&view3);
    ok(hr == S_OK, "QI View3 failed: %#lx.\n", hr);
    hr = IDataPackageView_QueryInterface(view, &IID_IDataPackageView4, (void **)&view4);
    ok(hr == S_OK, "QI View4 failed: %#lx.\n", hr);

    hr = IDataPackageView_get_AvailableFormats(view, &fmts);
    ok(hr == S_OK && fmts != NULL, "get_AvailableFormats failed: %#lx.\n", hr);
    hr = IVectorView_HSTRING_get_Size(fmts, &count);
    ok(hr == S_OK && count == 3, "expected 3 formats, got %u.\n", count);
    IVectorView_HSTRING_Release(fmts);

    s = make_hstring(L"Text");
    hr = IDataPackageView_Contains(view, s, &flag);
    WindowsDeleteString(s);
    ok(hr == S_OK && flag == TRUE, "Contains(Text) failed.\n");

    hr = IDataPackageView_GetTextAsync(view, &str_op);
    ok(hr == S_OK && str_op != NULL, "GetTextAsync failed: %#lx.\n", hr);
    hr = IAsyncOperation_HSTRING_GetResults(str_op, &out_s);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out_s, NULL), L"Hello DataPackage"),
       "GetTextAsync result mismatch.\n");
    WindowsDeleteString(out_s);
    IAsyncOperation_HSTRING_Release(str_op);

    /* Delayed provider */
    s = make_hstring(L"CustomDelayed");
    hr = IDataPackageView_GetCustomTextAsync(view, s, &str_op);
    WindowsDeleteString(s);
    ok(hr == S_OK && str_op != NULL, "GetCustomTextAsync failed: %#lx.\n", hr);
    hr = IAsyncOperation_HSTRING_GetResults(str_op, &out_s);
    ok(hr == S_OK && provider.invoke_count == 1 &&
       !wcscmp(WindowsGetStringRawBuffer(out_s, NULL), L"LazyText"),
       "provider returned hr %#lx, count %d.\n", hr, provider.invoke_count);
    WindowsDeleteString(out_s);
    IAsyncOperation_HSTRING_Release(str_op);

    /* PropertySetView */
    hr = IDataPackageView_get_Properties(view, &pview);
    ok(hr == S_OK && pview != NULL, "view.get_Properties failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)pview, "DataPackagePropertySetView");
    hr = IDataPackagePropertySetView_get_Title(pview, &out_s);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out_s, NULL), L"My Title"), "Title mismatch.\n");
    WindowsDeleteString(out_s);
    hr = IDataPackagePropertySetView_QueryInterface(pview, &IID_IDataPackagePropertySetView5, (void **)&pview5);
    ok(hr == S_OK, "QI PropertySetView5 failed: %#lx.\n", hr);
    flag = TRUE;
    hr = IDataPackagePropertySetView5_get_IsFromRoamingClipboard(pview5, &flag);
    ok(hr == S_OK && flag == FALSE, "IsFromRoamingClipboard got %d.\n", flag);
    IDataPackagePropertySetView5_Release(pview5);
    IDataPackagePropertySetView_Release(pview);

    /* ProtectionPolicy */
    hr = IDataPackageView3_RequestAccessAsync(view3, &prot_op);
    ok(hr == S_OK && prot_op != NULL, "RequestAccessAsync failed: %#lx.\n", hr);
    hr = IAsyncOperation_ProtectionPolicyEvaluationResult_GetResults(prot_op, &prot_res);
    ok(hr == S_OK && prot_res == ProtectionPolicyEvaluationResult_Allowed,
       "RequestAccessAsync result got %d.\n", prot_res);
    IAsyncOperation_ProtectionPolicyEvaluationResult_Release(prot_op);

    /* SetAcceptedFormatId + ReportOperationCompleted */
    s = make_hstring(L"Text");
    hr = IDataPackageView4_SetAcceptedFormatId(view4, s);
    WindowsDeleteString(s);
    ok(hr == S_OK, "SetAcceptedFormatId failed: %#lx.\n", hr);

    hr = IDataPackageView_ReportOperationCompleted(view, DataPackageOperation_Copy);
    ok(hr == S_OK, "ReportOperationCompleted failed: %#lx.\n", hr);
    ok(op_handler.invoke_count == 1 && op_handler.last_op == DataPackageOperation_Copy &&
       !wcscmp(op_handler.last_format, L"Text"),
       "OperationCompleted mismatch: count=%d op=%d fmt=%s.\n",
       op_handler.invoke_count, op_handler.last_op, wine_dbgstr_w(op_handler.last_format));

    IDataPackage_remove_OperationCompleted(dp, tok);
    IDataPackageView4_Release(view4);
    IDataPackageView3_Release(view3);
    IDataPackageView2_Release(view2);
    IDataPackageView_Release(view);
    IDataPackage4_Release(dp4);
    IDataPackage3_Release(dp3);
    IDataPackage2_Release(dp2);
    IDataPackage_Release(dp);
}

static void test_Clipboard(void)
{
    IActivationFactory *factory = NULL;
    IClipboardStatics *cb1 = NULL;
    IClipboardStatics2 *cb2 = NULL;
    IInspectable *inst = NULL;
    IDataPackage *dp = NULL;
    IDataPackageView *view = NULL;
    IAsyncOperation_HSTRING *str_op = NULL;
    IAsyncOperation_ClipboardHistoryItemsResult *hist_op = NULL;
    IClipboardHistoryItemsResult *hist_res = NULL;
    IVectorView_ClipboardHistoryItem *hist_items = NULL;
    ClipboardHistoryItemsResultStatus hist_status = ClipboardHistoryItemsResultStatus_Success;
    struct test_event_handler changed_handler = { { &teh_vtbl }, 1, 0 };
    EventRegistrationToken tok = { 0 };
    HSTRING cls, s, out_s = NULL;
    boolean flag = TRUE;
    UINT32 count = 99;
    HRESULT hr;

    cls = make_hstring(RuntimeClass_Windows_ApplicationModel_DataTransfer_Clipboard);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(cls);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("Clipboard not registered.\n");
        return;
    }
    ok(hr == S_OK && factory != NULL, "RoGetActivationFactory(Clipboard) failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)factory, "Clipboard");

    hr = IActivationFactory_QueryInterface(factory, &IID_IClipboardStatics, (void **)&cb1);
    ok(hr == S_OK, "QI IClipboardStatics failed: %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IClipboardStatics2, (void **)&cb2);
    ok(hr == S_OK, "QI IClipboardStatics2 failed: %#lx.\n", hr);

    hr = IClipboardStatics_add_ContentChanged(cb1, &changed_handler.iface, &tok);
    ok(hr == S_OK && tok.value != 0, "add_ContentChanged failed: %#lx.\n", hr);

    cls = make_hstring(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackage);
    hr = RoActivateInstance(cls, &inst);
    WindowsDeleteString(cls);
    ok(hr == S_OK, "activate DataPackage failed: %#lx.\n", hr);
    hr = IInspectable_QueryInterface(inst, &IID_IDataPackage, (void **)&dp);
    IInspectable_Release(inst);
    ok(hr == S_OK, "QI IDataPackage failed: %#lx.\n", hr);

    s = make_hstring(L"Clipboard RoundTrip");
    IDataPackage_SetText(dp, s);
    WindowsDeleteString(s);

    hr = IClipboardStatics_SetContent(cb1, dp);
    ok(hr == S_OK, "SetContent failed: %#lx.\n", hr);
    ok(changed_handler.invoke_count == 1, "expected ContentChanged once, got %d.\n", changed_handler.invoke_count);

    /* Verify WinRT GetContent */
    hr = IClipboardStatics_GetContent(cb1, &view);
    ok(hr == S_OK && view != NULL, "GetContent failed: %#lx.\n", hr);
    hr = IDataPackageView_GetTextAsync(view, &str_op);
    ok(hr == S_OK, "GetTextAsync failed: %#lx.\n", hr);
    hr = IAsyncOperation_HSTRING_GetResults(str_op, &out_s);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out_s, NULL), L"Clipboard RoundTrip"),
       "GetContent text mismatch.\n");
    WindowsDeleteString(out_s);
    IAsyncOperation_HSTRING_Release(str_op);
    IDataPackageView_Release(view);

    /* Verify Win32 clipboard bridge */
    if (OpenClipboard(NULL))
    {
        HANDLE hmem = GetClipboardData(CF_UNICODETEXT);
        if (hmem)
        {
            const WCHAR *wtxt = GlobalLock(hmem);
            ok(wtxt && !wcscmp(wtxt, L"Clipboard RoundTrip"),
               "Win32 clipboard text mismatch: %s.\n", wine_dbgstr_w(wtxt));
            GlobalUnlock(hmem);
        }

        /* Now overwrite from Win32 side and verify WinRT GetContent picks it up */
        EmptyClipboard();
        {
            static const WCHAR win32_str[] = L"FromWin32Clipboard";
            HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, sizeof(win32_str));
            if (g)
            {
                WCHAR *p = GlobalLock(g);
                memcpy(p, win32_str, sizeof(win32_str));
                GlobalUnlock(g);
                SetClipboardData(CF_UNICODETEXT, g);
            }
        }
        CloseClipboard();

        hr = IClipboardStatics_GetContent(cb1, &view);
        ok(hr == S_OK && view != NULL, "GetContent after Win32 write failed: %#lx.\n", hr);
        hr = IDataPackageView_GetTextAsync(view, &str_op);
        ok(hr == S_OK, "GetTextAsync after Win32 write failed: %#lx.\n", hr);
        hr = IAsyncOperation_HSTRING_GetResults(str_op, &out_s);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out_s, NULL), L"FromWin32Clipboard"),
           "Win32->WinRT sync mismatch: %s.\n", wine_dbgstr_w(WindowsGetStringRawBuffer(out_s, NULL)));
        WindowsDeleteString(out_s);
        IAsyncOperation_HSTRING_Release(str_op);
        IDataPackageView_Release(view);
    }

    /* IClipboardStatics2 */
    hr = IClipboardStatics2_IsHistoryEnabled(cb2, &flag);
    ok(hr == S_OK && flag == FALSE, "IsHistoryEnabled got hr %#lx, flag %d.\n", hr, flag);

    flag = TRUE;
    hr = IClipboardStatics2_IsRoamingEnabled(cb2, &flag);
    ok(hr == S_OK && flag == FALSE, "IsRoamingEnabled got hr %#lx, flag %d.\n", hr, flag);

    flag = FALSE;
    hr = IClipboardStatics2_ClearHistory(cb2, &flag);
    ok(hr == S_OK && flag == TRUE, "ClearHistory got hr %#lx, flag %d.\n", hr, flag);

    flag = FALSE;
    hr = IClipboardStatics2_SetContentWithOptions(cb2, dp, NULL, &flag);
    ok(hr == S_OK && flag == TRUE, "SetContentWithOptions got hr %#lx, flag %d.\n", hr, flag);

    hr = IClipboardStatics2_GetHistoryItemsAsync(cb2, &hist_op);
    ok(hr == S_OK && hist_op != NULL, "GetHistoryItemsAsync failed: %#lx.\n", hr);
    hr = IAsyncOperation_ClipboardHistoryItemsResult_GetResults(hist_op, &hist_res);
    ok(hr == S_OK && hist_res != NULL, "GetHistoryItemsAsync GetResults failed: %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)hist_res, "ClipboardHistoryItemsResult");
    hr = IClipboardHistoryItemsResult_get_Status(hist_res, &hist_status);
    ok(hr == S_OK && hist_status == ClipboardHistoryItemsResultStatus_ClipboardHistoryDisabled,
       "history status got %d.\n", hist_status);
    hr = IClipboardHistoryItemsResult_get_Items(hist_res, &hist_items);
    ok(hr == S_OK && hist_items != NULL, "get_Items failed: %#lx.\n", hr);
    hr = IVectorView_ClipboardHistoryItem_get_Size(hist_items, &count);
    ok(hr == S_OK && count == 0, "expected 0 history items, got %u.\n", count);
    IVectorView_ClipboardHistoryItem_Release(hist_items);
    IClipboardHistoryItemsResult_Release(hist_res);
    IAsyncOperation_ClipboardHistoryItemsResult_Release(hist_op);

    hr = IClipboardStatics_Flush(cb1);
    ok(hr == S_OK, "Flush failed: %#lx.\n", hr);

    hr = IClipboardStatics_Clear(cb1);
    ok(hr == S_OK, "Clear failed: %#lx.\n", hr);

    IClipboardStatics_remove_ContentChanged(cb1, tok);
    IDataPackage_Release(dp);
    IClipboardStatics2_Release(cb2);
    IClipboardStatics_Release(cb1);
    IActivationFactory_Release(factory);
}

START_TEST(datatransfer)
{
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize failed: %#lx.\n", hr);

    test_StandardDataFormats();
    test_HtmlFormatHelper();
    test_ClipboardContentOptions();
    test_DataPackage();
    test_Clipboard();

    RoUninitialize();
}
