/*
 * Copyright (c) 2018 Alistair Leslie-Hughes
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
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "winternl.h"

#include "ctxtcall.h"
#include "initguid.h"
#include "roapi.h"
#include "roerrorapi.h"
#include "roparameterizediid.h"

#include "wine/test.h"

#define EXPECT_REF(obj,ref) _expect_ref((IUnknown*)obj, ref, __LINE__)
static void _expect_ref(IUnknown* obj, ULONG ref, int line)
{
    ULONG rc;
    IUnknown_AddRef(obj);
    rc = IUnknown_Release(obj);
    ok_(__FILE__,line)(rc == ref, "expected refcount %ld, got %ld\n", ref, rc);
}

static void flush_events(void)
{
    int diff = 200;
    DWORD time;
    MSG msg;

    time = GetTickCount() + diff;
    while (diff > 0)
    {
        if (MsgWaitForMultipleObjects(0, NULL, FALSE, 100, QS_ALLINPUT) == WAIT_TIMEOUT)
            break;
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE))
            DispatchMessageA(&msg);
        diff = time - GetTickCount();
    }
}

static void load_resource(const WCHAR *filename)
{
    DWORD written;
    HANDLE file;
    HRSRC res;
    void *ptr;

    file = CreateFileW(filename, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0);
    ok(file != INVALID_HANDLE_VALUE, "failed to create %s, error %lu\n", debugstr_w(filename), GetLastError());

    res = FindResourceW(NULL, filename, L"TESTDLL");
    ok(res != 0, "couldn't find resource\n");
    ptr = LockResource(LoadResource(GetModuleHandleW(NULL), res));
    WriteFile(file, ptr, SizeofResource(GetModuleHandleW(NULL), res), &written, NULL);
    ok(written == SizeofResource(GetModuleHandleW(NULL), res), "couldn't write resource\n");
    CloseHandle(file);
}

static void test_ActivationFactories(void)
{
    HRESULT hr;
    HSTRING str, str2;
    IActivationFactory *factory = NULL;
    IInspectable *inspect = NULL;
    ULONG ref;

    hr = WindowsCreateString(L"Windows.Data.Xml.Dom.XmlDocument",
                              ARRAY_SIZE(L"Windows.Data.Xml.Dom.XmlDocument") - 1, &str);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    hr = WindowsCreateString(L"Does.Not.Exist", ARRAY_SIZE(L"Does.Not.Exist") - 1, &str2);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    hr = RoGetActivationFactory(str2, &IID_IActivationFactory, (void **)&factory);
    ok(hr == REGDB_E_CLASSNOTREG, "Unexpected hr %#lx.\n", hr);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    todo_wine ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    if(factory)
        IActivationFactory_Release(factory);

    hr = RoActivateInstance(str2, &inspect);
    ok(hr == REGDB_E_CLASSNOTREG, "Unexpected hr %#lx.\n", hr);

    hr = RoActivateInstance(str, &inspect);
    todo_wine ok(hr == S_OK, "UNexpected hr %#lx.\n", hr);
    if(inspect)
        IInspectable_Release(inspect);

    WindowsDeleteString(str2);
    WindowsDeleteString(str);

    hr = WindowsCreateString(L"Wine.Test.Missing", ARRAY_SIZE(L"Wine.Test.Missing") - 1, &str);
    ok(hr == S_OK, "WindowsCreateString returned %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == REGDB_E_CLASSNOTREG, "RoGetActivationFactory returned %#lx.\n", hr);
    ok(factory == NULL, "got factory %p.\n", factory);
    WindowsDeleteString(str);
    hr = WindowsCreateString(L"Wine.Test.Class", ARRAY_SIZE(L"Wine.Test.Class") - 1, &str);
    ok(hr == S_OK, "WindowsCreateString returned %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == E_NOTIMPL || broken(hr == REGDB_E_CLASSNOTREG) /* <= w1064v1809 */,
            "RoGetActivationFactory returned %#lx.\n", hr);
    ok(factory == NULL, "got factory %p.\n", factory);
    if (factory) IActivationFactory_Release(factory);
    WindowsDeleteString(str);
    hr = WindowsCreateString(L"Wine.Test.Trusted", ARRAY_SIZE(L"Wine.Test.Trusted") - 1, &str);
    ok(hr == S_OK, "WindowsCreateString returned %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG) /* <= w1064v1809 */,
            "RoGetActivationFactory returned %#lx.\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
        ok(!factory, "got factory %p.\n", factory);
    else
        ok(!!factory, "got factory %p.\n", factory);
    if (!factory) ref = 0;
    else ref = IActivationFactory_Release(factory);
    ok(ref == 0, "Release returned %lu\n", ref);
    WindowsDeleteString(str);

    RoUninitialize();
}

static APTTYPE check_thread_apttype;
static APTTYPEQUALIFIER check_thread_aptqualifier;
static HRESULT check_thread_hr;

static DWORD WINAPI check_apartment_thread(void *dummy)
{
    check_thread_apttype = 0xdeadbeef;
    check_thread_aptqualifier = 0xdeadbeef;
    check_thread_hr = CoGetApartmentType(&check_thread_apttype, &check_thread_aptqualifier);
    return 0;
}

#define check_thread_apartment(a) check_thread_apartment_(__LINE__, FALSE, a)
#define check_thread_apartment_broken(a) check_thread_apartment_(__LINE__, TRUE, a)
static void check_thread_apartment_(unsigned int line, BOOL broken_fail, HRESULT expected_hr_thread)
{
    HANDLE thread;

    check_thread_hr = 0xdeadbeef;
    thread = CreateThread(NULL, 0, check_apartment_thread, NULL, 0, NULL);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    ok_(__FILE__, line)(check_thread_hr == expected_hr_thread
            || broken(broken_fail && expected_hr_thread == S_OK && check_thread_hr == CO_E_NOTINITIALIZED),
            "got %#lx, expected %#lx.\n", check_thread_hr, expected_hr_thread);
    if (SUCCEEDED(check_thread_hr))
    {
        ok_(__FILE__, line)(check_thread_apttype == APTTYPE_MTA, "got %d.\n", check_thread_apttype);
        ok_(__FILE__, line)(check_thread_aptqualifier == APTTYPEQUALIFIER_IMPLICIT_MTA, "got %d.\n", check_thread_aptqualifier);
    }
}

static HANDLE mta_init_thread_init_done_event, mta_init_thread_done_event;

static DWORD WINAPI mta_init_thread(void *dummy)
{
    HRESULT hr;

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ok(hr == S_OK, "got %#lx.\n", hr);
    SetEvent(mta_init_thread_init_done_event);

    WaitForSingleObject(mta_init_thread_done_event, INFINITE);
    CoUninitialize();
    return 0;
}

static DWORD WINAPI mta_init_implicit_thread(void *dummy)
{
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ok(hr == S_OK, "got %#lx.\n", hr);

    hr = WindowsCreateString(L"Does.Not.Exist", ARRAY_SIZE(L"Does.Not.Exist") - 1, &str);
    ok(hr == S_OK, "got %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == REGDB_E_CLASSNOTREG, "got %#lx.\n", hr);
    WindowsDeleteString(str);

    SetEvent(mta_init_thread_init_done_event);
    WaitForSingleObject(mta_init_thread_done_event, INFINITE);

    /* No CoUninitialize(), testing cleanup on thread exit. */
    return 0;
}

enum oletlsflags
{
    OLETLS_UUIDINITIALIZED = 0x2,
    OLETLS_DISABLE_OLE1DDE = 0x40,
    OLETLS_APARTMENTTHREADED = 0x80,
    OLETLS_MULTITHREADED = 0x100,
};

struct oletlsdata
{
    void *threadbase;
    void *smallocator;
    DWORD id;
    DWORD flags;
};

static DWORD get_oletlsflags(void)
{
    struct oletlsdata *data = NtCurrentTeb()->ReservedForOle;
    return data ? data->flags : 0;
}

static void test_implicit_mta(void)
{
    static const struct
    {
        BOOL ro_init;
        BOOL mta;
    }
    tests[] =
    {
        { FALSE, FALSE },
        { FALSE, TRUE },
        { TRUE, FALSE },
        { TRUE, TRUE },
    };
    APTTYPEQUALIFIER aptqualifier;
    IActivationFactory *factory;
    APTTYPE apttype;
    unsigned int i;
    HANDLE thread;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString(L"Does.Not.Exist", ARRAY_SIZE(L"Does.Not.Exist") - 1, &str);
    ok(hr == S_OK, "got %#lx.\n", hr);
    /* RoGetActivationFactory doesn't implicitly initialize COM. */
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == CO_E_NOTINITIALIZED, "got %#lx.\n", hr);

    check_thread_apartment(CO_E_NOTINITIALIZED);

    /* RoGetActivationFactory initializes implicit MTA. */
    for (i = 0; i < ARRAY_SIZE(tests); ++i)
    {
        winetest_push_context("test %u", i);
        if (tests[i].ro_init)
        {
            DWORD flags = tests[i].mta ? OLETLS_MULTITHREADED : OLETLS_APARTMENTTHREADED;

            hr = RoInitialize(tests[i].mta ? RO_INIT_MULTITHREADED : RO_INIT_SINGLETHREADED);

            flags |= OLETLS_DISABLE_OLE1DDE;
            ok((get_oletlsflags() & flags) == flags, "get_oletlsflags() = %lx\n", get_oletlsflags());
        }
        else
            hr = CoInitializeEx(NULL, tests[i].mta ? COINIT_MULTITHREADED : COINIT_APARTMENTTHREADED);
        ok(hr == S_OK, "got %#lx.\n", hr);
        check_thread_apartment(tests[i].mta ? S_OK : CO_E_NOTINITIALIZED);
        hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
        ok(hr == REGDB_E_CLASSNOTREG, "got %#lx.\n", hr);
        check_thread_apartment_broken(S_OK); /* Broken on Win8. */
        hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
        ok(hr == REGDB_E_CLASSNOTREG, "got %#lx.\n", hr);
        check_thread_apartment_broken(S_OK); /* Broken on Win8. */
        if (tests[i].ro_init)
            RoUninitialize();
        else
            CoUninitialize();
        check_thread_apartment(CO_E_NOTINITIALIZED);
        winetest_pop_context();
    }

    mta_init_thread_init_done_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    mta_init_thread_done_event = CreateEventW(NULL, FALSE, FALSE, NULL);

    /* RoGetActivationFactory references implicit MTA in a current thread
     * even if implicit MTA was already initialized: check with STA init
     * after RoGetActivationFactory(). */
    thread = CreateThread(NULL, 0, mta_init_thread, NULL, 0, NULL);
    ok(!!thread, "failed.\n");
    WaitForSingleObject(mta_init_thread_init_done_event, INFINITE);
    check_thread_apartment(S_OK);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == REGDB_E_CLASSNOTREG, "got %#lx.\n", hr);
    check_thread_apartment(S_OK);

    hr = CoGetApartmentType(&apttype, &aptqualifier);
    ok(hr == S_OK, "got %#lx.\n", hr);
    ok(apttype == APTTYPE_MTA, "got %d.\n", apttype);
    ok(aptqualifier == APTTYPEQUALIFIER_IMPLICIT_MTA, "got %d.\n", aptqualifier);

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ok(hr == S_OK, "got %#lx.\n", hr);

    hr = CoGetApartmentType(&apttype, &aptqualifier);
    ok(hr == S_OK, "got %#lx.\n", hr);
    ok(apttype == APTTYPE_MAINSTA, "got %d.\n", apttype);
    ok(aptqualifier == APTTYPEQUALIFIER_NONE, "got %d.\n", aptqualifier);

    SetEvent(mta_init_thread_done_event);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    check_thread_apartment_broken(S_OK); /* Broken on Win8. */
    CoUninitialize();
    check_thread_apartment(CO_E_NOTINITIALIZED);

    /* RoGetActivationFactory references implicit MTA in a current thread
     * even if implicit MTA was already initialized: check with STA init
     * before RoGetActivationFactory(). */
    thread = CreateThread(NULL, 0, mta_init_thread, NULL, 0, NULL);
    ok(!!thread, "failed.\n");
    WaitForSingleObject(mta_init_thread_init_done_event, INFINITE);
    check_thread_apartment(S_OK);

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ok(hr == S_OK, "got %#lx.\n", hr);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == REGDB_E_CLASSNOTREG, "got %#lx.\n", hr);
    check_thread_apartment(S_OK);

    SetEvent(mta_init_thread_done_event);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    check_thread_apartment_broken(S_OK); /* Broken on Win8. */
    CoUninitialize();
    check_thread_apartment(CO_E_NOTINITIALIZED);

    /* Test implicit MTA apartment thread exit. */
    thread = CreateThread(NULL, 0, mta_init_implicit_thread, NULL, 0, NULL);
    ok(!!thread, "failed.\n");
    WaitForSingleObject(mta_init_thread_init_done_event, INFINITE);
    check_thread_apartment_broken(S_OK); /* Broken on Win8. */
    SetEvent(mta_init_thread_done_event);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    check_thread_apartment(CO_E_NOTINITIALIZED);

    CloseHandle(mta_init_thread_init_done_event);
    CloseHandle(mta_init_thread_done_event);
    WindowsDeleteString(str);
}

struct unk_impl
{
    IUnknown IUnknown_iface;
    LONG ref;
};

static inline struct unk_impl *impl_from_IUnknown(IUnknown *iface)
{
    return CONTAINING_RECORD(iface, struct unk_impl, IUnknown_iface);
}

static HRESULT WINAPI unk_QueryInterface(IUnknown *iface, REFIID riid, void **ppv)
{
    if (IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }

    return E_NOINTERFACE;
}

static HRESULT WINAPI unk_no_marshal_QueryInterface(IUnknown *iface, REFIID riid, void **ppv)
{
    if (IsEqualGUID(riid, &IID_IUnknown)
        || IsEqualGUID(riid, &IID_INoMarshal))
    {
        *ppv = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }

    return E_NOINTERFACE;
}

static HRESULT WINAPI unk_agile_QueryInterface(IUnknown *iface, REFIID riid, void **ppv)
{
    if (IsEqualGUID(riid, &IID_IUnknown)
        || IsEqualGUID(riid, &IID_IAgileObject))
    {
        *ppv = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG WINAPI unk_AddRef(IUnknown *iface)
{
    struct unk_impl *impl = impl_from_IUnknown(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI unk_Release(IUnknown *iface)
{
    struct unk_impl *impl = impl_from_IUnknown(iface);
    return InterlockedDecrement(&impl->ref);
}

static const IUnknownVtbl unk_vtbl =
{
    unk_QueryInterface,
    unk_AddRef,
    unk_Release
};

static const IUnknownVtbl unk_no_marshal_vtbl =
{
    unk_no_marshal_QueryInterface,
    unk_AddRef,
    unk_Release
};

static const IUnknownVtbl unk_agile_vtbl =
{
    unk_agile_QueryInterface,
    unk_AddRef,
    unk_Release
};

/* IUnknown implementation that has affinity to the STA it was created in. */
struct unk_ctx_impl
{
    IUnknown IUnknown_iface;
    BOOL todo;
    UINT64 apt_id; /* Identifier of the apartment this object belongs to. */
    ULONG_PTR context; /* The COM context this object belongs to. */
    APTTYPE type; /* APTTYPE of the apartment this object belongs to. */
    DWORD thread_id;
    GUID com_thread_id;
    LONG ref;
};

static inline struct unk_ctx_impl *impl_unk_ctx_impl_from_IUnknown(IUnknown *iface)
{
    return CONTAINING_RECORD(iface, struct unk_ctx_impl, IUnknown_iface);
}

/* If true, the method call is being made from the test thread. */
static BOOL caller_test_thread;

#define test_apartment_context(impl) test_apartment_context_(__LINE__, impl)
static void test_apartment_context_(int line, const struct unk_ctx_impl *impl)
{
    APTTYPEQUALIFIER qualifier;
    ULONG_PTR cur_ctx;
    UINT64 cur_id;
    APTTYPE type;
    HRESULT hr;

    hr = CoGetContextToken(&cur_ctx);
    ok_(__FILE__, line)(hr == S_OK, "CoGetContextToken failed, got hr %#lx\n", hr);
    /* As this object has apartment-affinity, its methods can only be called from the apartment and context it was
     * created in. */
    ok_(__FILE__, line)(cur_ctx == impl->context, "got cur_ctx %#Ix != %#Ix\n", cur_ctx, impl->context);

    hr = CoGetApartmentType(&type, &qualifier);
    ok_(__FILE__, line)(hr == S_OK, "CoGetApartmentType failed, got hr %#lx\n", hr);
    ok_(__FILE__, line)(type == impl->type, "got type %d\n", type);

    hr = RoGetApartmentIdentifier(&cur_id);
    /* win10 and below fail with ERROR_API_UNAVAILABLE */
    ok_(__FILE__, line)(hr == S_OK || broken(hr == HRESULT_FROM_WIN32(ERROR_API_UNAVAILABLE)),
                        "RoGetApartmentIdentifier failed, got hr %#lx\n", hr);
    if (SUCCEEDED(hr))
        ok_(__FILE__, line)(cur_id == impl->apt_id, "got cur_id %#I64x != %#I64x\n", cur_id, impl->apt_id);

    if (caller_test_thread)
    {
        DWORD cur_tid = GetCurrentThreadId();
        IUnknown *unk = (IUnknown *)cur_ctx;
        GUID ctx_com_tid, cur_com_tid;
        IComThreadingInfo *info;

        hr = IUnknown_QueryInterface(unk, &IID_IComThreadingInfo, (void **)&info);
        ok_(__FILE__, line)(hr == S_OK, "QueryInterface failed, got hr %#lx\n", hr);

        hr = IComThreadingInfo_GetCurrentLogicalThreadId(info, &ctx_com_tid);
        ok_(__FILE__, line)(hr == S_OK, "GetCurrentLogicalThreadId failed, got hr %#lx\n", hr);

        hr = CoGetCurrentLogicalThreadId(&cur_com_tid);
        ok_(__FILE__, line)(hr == S_OK, "CoGetCurrentLogicalThreadId failed, got hr %#lx\n", hr);
        ok_(__FILE__, line)(IsEqualGUID(&cur_com_tid, &ctx_com_tid), "Got cur_com_tid %s != %s.\n",
                            debugstr_guid(&cur_com_tid), debugstr_guid(&ctx_com_tid));
        IComThreadingInfo_Release(info);

        /* If this object belongs to an STA, we should now be in the same thread that the object was created in. */
        if (impl->type == APTTYPE_STA || impl->type == APTTYPE_MAINSTA)
        {
            ok(cur_tid == impl->thread_id, "Got cur_tid %lu != %lu\n", cur_tid, impl->thread_id);
            ok(!IsEqualGUID(&ctx_com_tid, &impl->com_thread_id), "Got cur_com_tid %s != %s\n",
               debugstr_guid(&ctx_com_tid), debugstr_guid(&impl->com_thread_id));
        }
        else
            /* If this object belongs to a MTA, then the method call will be made from the same thread as that of the
             * caller. */
            ok(cur_tid != impl->thread_id, "Got cur_tid %lu\n", cur_tid);
    }
}

static HRESULT WINAPI unk_ctx_impl_QueryInterface(IUnknown *iface, const GUID *iid, void **out)
{
    struct unk_ctx_impl *impl = impl_unk_ctx_impl_from_IUnknown(iface);

    if (winetest_debug > 1)
        trace("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);

    test_apartment_context(impl);
    if (IsEqualGUID(iid, &IID_IUnknown))
    {
        *out = &impl->IUnknown_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }

    *out = NULL;
    if (winetest_debug > 1)
        trace("%s not implemeneted, returning E_NOINTERFACE\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI unk_ctx_impl_AddRef(IUnknown *iface)
{
    struct unk_ctx_impl *impl = impl_unk_ctx_impl_from_IUnknown(iface);

    test_apartment_context(impl);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI unk_ctx_impl_Release(IUnknown *iface)
{
    struct unk_ctx_impl *impl = impl_unk_ctx_impl_from_IUnknown(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    test_apartment_context(impl);
    if (!ref) free(impl);
    return ref;
}

static const IUnknownVtbl unk_ctx_impl_IUnknown_vtbl =
{
    unk_ctx_impl_QueryInterface,
    unk_ctx_impl_AddRef,
    unk_ctx_impl_Release,
};

static IUnknown *unk_ctx_impl_create(void)
{
    APTTYPEQUALIFIER qualifier;
    struct unk_ctx_impl *impl;
    UINT64 apt_id = 0;
    ULONG_PTR context;
    APTTYPE type;
    HRESULT hr;
    GUID id;

    hr = CoGetApartmentType(&type, &qualifier);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    hr = CoGetContextToken(&context);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    hr = RoGetApartmentIdentifier(&apt_id);
    /* win10 and below fail with ERROR_API_UNAVAILABLE */
    ok(hr == S_OK || broken(hr == HRESULT_FROM_WIN32(ERROR_API_UNAVAILABLE)), "got hr %#lx\n", hr);

    hr = CoGetCurrentLogicalThreadId(&id);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    if (!(impl = calloc(1, sizeof(*impl)))) return NULL;
    impl->IUnknown_iface.lpVtbl = &unk_ctx_impl_IUnknown_vtbl;
    impl->context = context;
    impl->type = type;
    impl->apt_id = apt_id;
    impl->com_thread_id = id;
    impl->thread_id = GetCurrentThreadId();
    impl->ref = 1;
    return &impl->IUnknown_iface;
}

struct test_RoGetAgileReference_thread_param
{
    enum AgileReferenceOptions option;
    RO_INIT_TYPE from_type;
    RO_INIT_TYPE to_type;
    IAgileReference *agile_reference;
    IUnknown *unk_obj;
    BOOLEAN obj_is_agile;
};

static DWORD CALLBACK test_RoGetAgileReference_thread_proc(void *arg)
{
    struct test_RoGetAgileReference_thread_param *param = (struct test_RoGetAgileReference_thread_param *)arg;
    IUnknown *unknown;
    HRESULT hr;

    winetest_push_context("%d %d %d", param->option, param->from_type, param->to_type);

    RoInitialize(param->to_type);

    unknown = NULL;
    hr = IAgileReference_Resolve(param->agile_reference, &IID_IUnknown, (void **)&unknown);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(!!unknown, "Expected pointer not NULL.\n");
    if (param->obj_is_agile)
    {
        ok(unknown == param->unk_obj, "Expected the same object.\n");
        EXPECT_REF(param->unk_obj, 4);
    }
    else if (param->from_type == RO_INIT_MULTITHREADED && param->to_type == RO_INIT_MULTITHREADED)
    {
        ok(unknown == param->unk_obj, "Expected the same object.\n");
        EXPECT_REF(param->unk_obj, param->option == AGILEREFERENCE_DEFAULT ? 5 : 6);
    }
    else
    {
        ok(unknown != param->unk_obj, "Expected a different object pointer.\n");
        EXPECT_REF(param->unk_obj, param->option == AGILEREFERENCE_DEFAULT ? 4 : 5);
        EXPECT_REF(unknown, 1);
    }
    IUnknown_Release(unknown);

    RoUninitialize();
    winetest_pop_context();
    return 0;
}

struct test_agile_resolve_context_params
{
    RO_INIT_TYPE from_type;
    RO_INIT_TYPE to_type;
    IAgileReference *ref;
};

static DWORD CALLBACK test_agile_resolve_context(void *arg)
{
    struct test_agile_resolve_context_params *params = arg;
    IUnknown *unknown;
    HRESULT hr;

    caller_test_thread = TRUE;
    hr = RoInitialize(params->to_type);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    winetest_push_context("from_type=%d, to_type=%d", params->from_type, params->to_type);
    hr = IAgileReference_Resolve(params->ref, &IID_IUnknown, (void **)&unknown);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    if (SUCCEEDED(hr))
        IUnknown_Release(unknown);
    winetest_pop_context();

    RoUninitialize();
    caller_test_thread = FALSE;
    return 0;
}

static void test_RoGetAgileReference(void)
{
    struct test_RoGetAgileReference_thread_param param;
    struct unk_impl unk_no_marshal_obj = {{&unk_no_marshal_vtbl}, 1};
    struct unk_impl unk_obj = {{&unk_vtbl}, 1};
    struct unk_impl unk_agile_obj = {{&unk_agile_vtbl}, 1};
    struct unk_ctx_impl *unk_ctx_impl;
    enum AgileReferenceOptions option;
    IAgileReference *agile_reference;
    RO_INIT_TYPE from_type, to_type;
    IUnknown *unknown, *unknown2;
    IAgileObject *agile_object;
    HANDLE thread;
    HRESULT hr;
    DWORD ret;

    for (option = AGILEREFERENCE_DEFAULT; option <= AGILEREFERENCE_DELAYEDMARSHAL; option++)
    {
        for (from_type = RO_INIT_SINGLETHREADED; from_type <= RO_INIT_MULTITHREADED; from_type++)
        {
            winetest_push_context("%d %d", option, from_type);

            hr = RoGetAgileReference(option, &IID_IUnknown, &unk_obj.IUnknown_iface, &agile_reference);
            ok(hr == CO_E_NOTINITIALIZED, "Got unexpected hr %#lx.\n", hr);

            RoInitialize(from_type);

            agile_reference = NULL;
            EXPECT_REF(&unk_obj, 1);

            /* Invalid option */
            hr = RoGetAgileReference(AGILEREFERENCE_DELAYEDMARSHAL + 1, &IID_IUnknown, &unk_obj.IUnknown_iface, &agile_reference);
            ok(hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr);

            /* Non-existent interface for the object */
            hr = RoGetAgileReference(option, &IID_IActivationFactory, &unk_obj.IUnknown_iface, &agile_reference);
            ok(hr == E_NOINTERFACE, "Got unexpected hr %#lx.\n", hr);

            /* Objects that implements INoMarshal */
            hr = RoGetAgileReference(option, &IID_IUnknown, &unk_no_marshal_obj.IUnknown_iface, &agile_reference);
            ok(hr == CO_E_NOT_SUPPORTED, "Got unexpected hr %#lx.\n", hr);

            /* Create agile reference object */
            hr = RoGetAgileReference(option, &IID_IUnknown, &unk_obj.IUnknown_iface, &agile_reference);
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
            ok(!!agile_reference, "Got unexpected agile_reference.\n");
            EXPECT_REF(&unk_obj, 2);

            /* Check the created agile reference object has IAgileObject */
            hr = IAgileReference_QueryInterface(agile_reference, &IID_IAgileObject, (void **)&agile_object);
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
            IAgileObject_Release(agile_object);

            /* Resolve once */
            unknown = NULL;
            hr = IAgileReference_Resolve(agile_reference, &IID_IUnknown, (void **)&unknown);
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
            ok(!!unknown, "Expected pointer not NULL.\n");
            ok(unknown == &unk_obj.IUnknown_iface, "Expected the same object.\n");
            EXPECT_REF(&unk_obj, 3);

            /* Resolve twice */
            unknown2 = NULL;
            hr = IAgileReference_Resolve(agile_reference, &IID_IUnknown, (void **)&unknown2);
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
            ok(!!unknown2, "Expected pointer not NULL.\n");
            ok(unknown2 == &unk_obj.IUnknown_iface, "Expected the same object.\n");
            EXPECT_REF(&unk_obj, 4);

            /* Resolve in another apartment */
            for (to_type = RO_INIT_SINGLETHREADED; to_type <= RO_INIT_MULTITHREADED; to_type++)
            {
                param.option = option;
                param.from_type = from_type;
                param.to_type = to_type;
                param.agile_reference = agile_reference;
                param.unk_obj = &unk_obj.IUnknown_iface;
                param.obj_is_agile = FALSE;
                thread = CreateThread(NULL, 0, test_RoGetAgileReference_thread_proc, &param, 0, NULL);
                flush_events();
                ret = WaitForSingleObject(thread, 100);
                ok(!ret, "WaitForSingleObject failed, error %ld.\n", GetLastError());
            }

            IUnknown_Release(unknown2);
            IUnknown_Release(unknown);
            IAgileReference_Release(agile_reference);
            EXPECT_REF(&unk_obj, 1);

            hr = RoGetAgileReference(option, &IID_IUnknown, &unk_agile_obj.IUnknown_iface, &agile_reference);
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
            ok(!!agile_reference, "Got unexpected agile_reference.\n");
            EXPECT_REF(&unk_agile_obj, 2);

            unknown = NULL;
            hr = IAgileReference_Resolve(agile_reference, &IID_IUnknown, (void **)&unknown);
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
            ok(!!unknown, "Expected pointer not NULL.\n");
            ok(unknown == &unk_agile_obj.IUnknown_iface, "Expected the same object.\n");
            EXPECT_REF(&unk_agile_obj, 3);

            for (to_type = RO_INIT_SINGLETHREADED; to_type <= RO_INIT_MULTITHREADED; to_type++)
            {
                param.option = option;
                param.from_type = from_type;
                param.to_type = to_type;
                param.agile_reference = agile_reference;
                param.unk_obj = &unk_agile_obj.IUnknown_iface;
                param.obj_is_agile = TRUE;
                thread = CreateThread(NULL, 0, test_RoGetAgileReference_thread_proc, &param, 0, NULL);
                flush_events();
                ret = WaitForSingleObject(thread, 100);
                ok(!ret, "WaitForSingleObject failed, error %ld.\n", GetLastError());
            }

            IUnknown_Release(unknown);
            IAgileReference_Release(agile_reference);
            EXPECT_REF(&unk_obj, 1);

            RoUninitialize();
            winetest_pop_context();
        }
    }

    /* Tests specific to delayed marshaling */
    for (from_type = RO_INIT_SINGLETHREADED; from_type <= RO_INIT_MULTITHREADED; from_type++)
    {
        winetest_push_context("from_type=%d", from_type);
        hr = RoInitialize(from_type);
        ok(hr == S_OK, "got hr %#lx.\n", hr);

        unknown = unk_ctx_impl_create();
        ok(unknown != NULL, "got unknown %p.\n", unknown);

        unk_ctx_impl = impl_unk_ctx_impl_from_IUnknown(unknown);
        hr = RoGetAgileReference(AGILEREFERENCE_DELAYEDMARSHAL, &IID_IUnknown, unknown, &agile_reference);
        ok(hr == S_OK, "got hr %#lx\n", hr);
        EXPECT_REF(unknown, 2);

        for (to_type = RO_INIT_SINGLETHREADED; to_type <= RO_INIT_MULTITHREADED; to_type++)
        {
            struct test_agile_resolve_context_params params = {from_type, to_type, agile_reference};

            winetest_push_context("to_type=%d", to_type);
            unk_ctx_impl->todo = TRUE;
            thread = CreateThread(NULL, 0, test_agile_resolve_context, &params, 0, NULL);
            flush_events();
            ret = WaitForSingleObject(thread, INFINITE);
            ok(!ret, "got ret %lu\n", ret);
            CloseHandle(thread);
            unk_ctx_impl->todo = FALSE;
            winetest_pop_context();
        }

        IAgileReference_Release(agile_reference);
        EXPECT_REF(unknown, 1);
        IUnknown_Release(unknown);
        RoUninitialize();
        winetest_pop_context();
    }
}

static void test_RoGetErrorReportingFlags(void)
{
    UINT32 flags;
    HRESULT hr;

    hr = RoGetErrorReportingFlags(NULL);
    ok(hr == E_POINTER, "Got unexpected hr %#lx.\n", hr);

    hr = RoGetErrorReportingFlags(&flags);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(flags == RO_ERROR_REPORTING_USESETERRORINFO, "Got unexpected flag %#x.\n", flags);

    hr = RoSetErrorReportingFlags(0x100);
    ok(hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr);

    hr = RoSetErrorReportingFlags(RO_ERROR_REPORTING_NONE);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    hr = RoGetErrorReportingFlags(&flags);
    ok(hr == S_OK && flags == RO_ERROR_REPORTING_NONE, "Got hr %#lx, flags %#x.\n", hr, flags);

    hr = RoSetErrorReportingFlags(RO_ERROR_REPORTING_USESETERRORINFO);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
}

/* Custom factory for RoRegisterActivationFactories tests */
struct custom_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static HRESULT WINAPI custom_factory_QI(IActivationFactory *iface, REFIID riid, void **ppv)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IInspectable) ||
        IsEqualIID(riid, &IID_IActivationFactory) || IsEqualIID(riid, &IID_IAgileObject))
    {
        *ppv = iface;
        IActivationFactory_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI custom_factory_AddRef(IActivationFactory *iface)
{
    struct custom_factory *f = CONTAINING_RECORD(iface, struct custom_factory, IActivationFactory_iface);
    return InterlockedIncrement(&f->ref);
}

static ULONG WINAPI custom_factory_Release(IActivationFactory *iface)
{
    struct custom_factory *f = CONTAINING_RECORD(iface, struct custom_factory, IActivationFactory_iface);
    return InterlockedDecrement(&f->ref);
}

static HRESULT WINAPI custom_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI custom_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI custom_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI custom_factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst)
{
    *inst = (IInspectable *)iface;
    IInspectable_AddRef(*inst);
    return S_OK;
}

static const IActivationFactoryVtbl custom_factory_vtbl =
{
    custom_factory_QI,
    custom_factory_AddRef,
    custom_factory_Release,
    custom_factory_GetIids,
    custom_factory_GetRuntimeClassName,
    custom_factory_GetTrustLevel,
    custom_factory_ActivateInstance,
};

static struct custom_factory g_custom_factory = { { &custom_factory_vtbl }, 1 };

static HRESULT WINAPI custom_get_factory_cb(HSTRING classid, IActivationFactory **factory)
{
    *factory = &g_custom_factory.IActivationFactory_iface;
    IActivationFactory_AddRef(*factory);
    return S_OK;
}

static void test_RoRegisterActivationFactories(void)
{
    HSTRING cls;
    PFNGETACTIVATIONFACTORY cb = custom_get_factory_cb;
    RO_REGISTRATION_COOKIE cookie = (RO_REGISTRATION_COOKIE)0xdeadbeef;
    IActivationFactory *factory = NULL;
    IInspectable *inst = NULL;
    HRESULT hr;

    hr = WindowsCreateString(L"Wine.Dynamic.TestClass", 22, &cls);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    /* Uninitialized apartment */
    hr = RoRegisterActivationFactories(&cls, &cb, 1, &cookie);
    ok(hr == CO_E_NOTINITIALIZED, "got hr %#lx\n", hr);
    ok(cookie == NULL, "got cookie %p\n", cookie);

    /* Invalid RO_INIT_TYPE */
    hr = RoInitialize((RO_INIT_TYPE)99);
    ok(hr == E_INVALIDARG, "got hr %#lx\n", hr);

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    /* Invalid args */
    hr = RoRegisterActivationFactories(&cls, &cb, 1, NULL);
    ok(hr == E_INVALIDARG, "got hr %#lx\n", hr);
    hr = RoRegisterActivationFactories(&cls, &cb, 0, &cookie);
    ok(hr == E_INVALIDARG, "got hr %#lx\n", hr);
    hr = RoRegisterActivationFactories(NULL, &cb, 1, &cookie);
    ok(hr == E_INVALIDARG, "got hr %#lx\n", hr);
    hr = RoRegisterActivationFactories(&cls, NULL, 1, &cookie);
    ok(hr == E_INVALIDARG, "got hr %#lx\n", hr);

    /* Register, resolve, duplicate check, revoke */
    hr = RoRegisterActivationFactories(&cls, &cb, 1, &cookie);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    ok(cookie != NULL, "expected non-NULL cookie\n");

    {
        RO_REGISTRATION_COOKIE dup_cookie = (RO_REGISTRATION_COOKIE)0xdeadbeef;
        hr = RoRegisterActivationFactories(&cls, &cb, 1, &dup_cookie);
        ok(hr == CO_E_OBJISREG, "got hr %#lx\n", hr);
        ok(dup_cookie == NULL, "expected NULL dup_cookie\n");
    }

    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    ok(factory == &g_custom_factory.IActivationFactory_iface, "got %p\n", factory);
    if (factory) IActivationFactory_Release(factory);

    hr = RoActivateInstance(cls, &inst);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    if (inst) IInspectable_Release(inst);

    /* Revoke NULL, invalid, and already-revoked cookies are safe no-ops */
    RoRevokeActivationFactories(NULL);
    RoRevokeActivationFactories((RO_REGISTRATION_COOKIE)(ULONG_PTR)0xdeadbeef);
    RoRevokeActivationFactories(cookie);
    RoRevokeActivationFactories(cookie);

    factory = (IActivationFactory *)0xdeadbeef;
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    ok(hr == REGDB_E_CLASSNOTREG, "got hr %#lx\n", hr);
    ok(factory == NULL, "expected NULL factory, got %p\n", factory);

    WindowsDeleteString(cls);
    RoUninitialize();
}

static void test_winrt_errors(void)
{
    typedef void (WINAPI *pSysFreeString)(BSTR);
    HMODULE oleaut32 = LoadLibraryA("oleaut32.dll");
    pSysFreeString fn_free_bstr = oleaut32 ? (void *)GetProcAddress(oleaut32, "SysFreeString") : NULL;
    IRestrictedErrorInfo *rei = NULL, *rei2 = NULL;
    BSTR desc = NULL, rdesc = NULL, sid = NULL;
    HSTRING msg, msg2;
    HRESULT hr, stored_hr = S_OK;
    BOOL ret;

    ok(IsErrorPropagationEnabled() == TRUE, "expected TRUE\n");

    RoClearError();
    hr = GetRestrictedErrorInfo(NULL);
    ok(hr == E_POINTER, "got hr %#lx\n", hr);
    hr = GetRestrictedErrorInfo(&rei);
    ok(hr == S_FALSE && rei == NULL, "got hr %#lx, rei %p\n", hr, rei);

    /* S_OK origination is a no-op */
    WindowsCreateString(L"ignored", 7, &msg);
    ret = RoOriginateError(S_OK, msg);
    ok(!ret, "expected FALSE for S_OK\n");
    hr = GetRestrictedErrorInfo(&rei);
    ok(hr == S_FALSE && rei == NULL, "got hr %#lx\n", hr);
    WindowsDeleteString(msg);

    /* Originate E_FAIL */
    WindowsCreateString(L"first error", 11, &msg);
    ret = RoOriginateError(E_FAIL, msg);
    ok(ret == TRUE, "expected TRUE\n");
    WindowsDeleteString(msg);

    hr = GetRestrictedErrorInfo(&rei);
    ok(hr == S_OK && rei != NULL, "got hr %#lx, rei %p\n", hr, rei);
    if (rei)
    {
        hr = IRestrictedErrorInfo_GetErrorDetails(rei, &desc, &stored_hr, &rdesc, &sid);
        ok(hr == S_OK, "got hr %#lx\n", hr);
        ok(stored_hr == E_FAIL, "got stored_hr %#lx\n", stored_hr);
        ok(rdesc && !wcscmp(rdesc, L"first error"), "got rdesc %s\n", debugstr_w(rdesc));
        if (fn_free_bstr) { fn_free_bstr(desc); fn_free_bstr(rdesc); fn_free_bstr(sid); }
        desc = rdesc = sid = NULL;

        /* GetRestrictedErrorInfo cleared TLS */
        hr = GetRestrictedErrorInfo(&rei2);
        ok(hr == S_FALSE && rei2 == NULL, "got hr %#lx\n", hr);

        /* SetRestrictedErrorInfo restores it */
        hr = SetRestrictedErrorInfo(rei);
        ok(hr == S_OK, "got hr %#lx\n", hr);
        IRestrictedErrorInfo_Release(rei);
        rei = NULL;
    }

    /* RoTransformError chains error */
    WindowsCreateString(L"transformed", 11, &msg2);
    ret = RoTransformError(E_FAIL, E_FAIL, msg2);
    ok(!ret, "same error should return FALSE\n");
    ret = RoTransformError(S_OK, S_FALSE, msg2);
    ok(!ret, "both succeeded should return FALSE\n");
    ret = RoTransformError(E_FAIL, E_INVALIDARG, msg2);
    ok(ret == TRUE, "expected TRUE\n");
    WindowsDeleteString(msg2);

    /* RoCaptureErrorContext preserves matching error */
    hr = RoCaptureErrorContext(E_INVALIDARG);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    /* RoGetMatchingRestrictedErrorInfo returns existing on match */
    hr = RoGetMatchingRestrictedErrorInfo(E_INVALIDARG, &rei);
    ok(hr == S_OK && rei != NULL, "got hr %#lx\n", hr);
    if (rei)
    {
        hr = IRestrictedErrorInfo_GetErrorDetails(rei, &desc, &stored_hr, &rdesc, &sid);
        ok(hr == S_OK && stored_hr == E_INVALIDARG, "got hr %#lx, stored %#lx\n", hr, stored_hr);
        ok(rdesc && !wcscmp(rdesc, L"transformed"), "got rdesc %s\n", debugstr_w(rdesc));
        if (fn_free_bstr) { fn_free_bstr(desc); fn_free_bstr(rdesc); fn_free_bstr(sid); }
        desc = rdesc = sid = NULL;
        IRestrictedErrorInfo_Release(rei);
        rei = NULL;
    }

    /* RoGetMatchingRestrictedErrorInfo originates fresh on mismatch */
    RoOriginateErrorW(E_FAIL, 0, L"origW");
    hr = RoGetMatchingRestrictedErrorInfo(E_ACCESSDENIED, &rei);
    ok(hr == S_OK && rei != NULL, "got hr %#lx\n", hr);
    if (rei)
    {
        hr = IRestrictedErrorInfo_GetErrorDetails(rei, &desc, &stored_hr, &rdesc, &sid);
        ok(hr == S_OK && stored_hr == E_ACCESSDENIED, "got hr %#lx, stored %#lx\n", hr, stored_hr);
        if (fn_free_bstr) { fn_free_bstr(desc); fn_free_bstr(rdesc); fn_free_bstr(sid); }
        IRestrictedErrorInfo_Release(rei);
        rei = NULL;
    }

    /* RoTransformErrorW(FAILED -> S_OK) clears TLS */
    RoOriginateErrorW(E_FAIL, 4, L"abcdEFGH");
    ret = RoTransformErrorW(E_FAIL, S_OK, 0, L"cleared");
    ok(ret == TRUE, "expected TRUE\n");
    hr = GetRestrictedErrorInfo(&rei);
    ok(hr == S_FALSE && rei == NULL, "got hr %#lx\n", hr);

    if (oleaut32) FreeLibrary(oleaut32);
}

/* Apartment ID & shutdown callback tests */
struct test_apt_shutdown
{
    IApartmentShutdown IApartmentShutdown_iface;
    LONG ref;
    int call_count;
    UINT64 received_id;
    BOOL try_reenter;
    HRESULT reenter_hr;
};

static HRESULT WINAPI shutdown_cb_QI(IApartmentShutdown *iface, REFIID riid, void **ppv)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IApartmentShutdown))
    {
        *ppv = iface;
        IApartmentShutdown_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI shutdown_cb_AddRef(IApartmentShutdown *iface)
{
    struct test_apt_shutdown *cb = CONTAINING_RECORD(iface, struct test_apt_shutdown, IApartmentShutdown_iface);
    return InterlockedIncrement(&cb->ref);
}

static ULONG WINAPI shutdown_cb_Release(IApartmentShutdown *iface)
{
    struct test_apt_shutdown *cb = CONTAINING_RECORD(iface, struct test_apt_shutdown, IApartmentShutdown_iface);
    return InterlockedDecrement(&cb->ref);
}

static void WINAPI shutdown_cb_OnUninitialize(IApartmentShutdown *iface, UINT64 apt_id)
{
    struct test_apt_shutdown *cb = CONTAINING_RECORD(iface, struct test_apt_shutdown, IApartmentShutdown_iface);
    cb->call_count++;
    cb->received_id = apt_id;
    if (cb->try_reenter)
    {
        UINT64 dummy_id = 0;
        APARTMENT_SHUTDOWN_REGISTRATION_COOKIE dummy_cookie = NULL;
        cb->reenter_hr = RoRegisterForApartmentShutdown(iface, &dummy_id, &dummy_cookie);
    }
}

static const IApartmentShutdownVtbl shutdown_cb_vtbl =
{
    shutdown_cb_QI,
    shutdown_cb_AddRef,
    shutdown_cb_Release,
    shutdown_cb_OnUninitialize,
};

struct apt_id_thread_param
{
    UINT64 apt_id;
};

static DWORD WINAPI sta_apt_id_thread(void *arg)
{
    struct apt_id_thread_param *p = arg;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_SINGLETHREADED);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    hr = RoGetApartmentIdentifier(&p->apt_id);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    RoUninitialize();
    return 0;
}

static void test_apartment_shutdown(void)
{
    struct test_apt_shutdown cb1 = { { &shutdown_cb_vtbl }, 1, 0, 0, TRUE, S_OK };
    struct test_apt_shutdown cb2 = { { &shutdown_cb_vtbl }, 1, 0, 0, FALSE, S_OK };
    APARTMENT_SHUTDOWN_REGISTRATION_COOKIE cookie1 = NULL, cookie2 = NULL;
    struct apt_id_thread_param tp = { 0 };
    UINT64 id1 = 0, id_reg = 0, id_reg2 = 0;
    HANDLE thread;
    HRESULT hr;

    hr = RoGetApartmentIdentifier(NULL);
    ok(hr == E_INVALIDARG, "got hr %#lx\n", hr);
    hr = RoGetApartmentIdentifier(&id1);
    ok(hr == CO_E_NOTINITIALIZED && id1 == 0, "got hr %#lx, id %I64u\n", hr, id1);

    hr = RoInitialize(RO_INIT_SINGLETHREADED);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    hr = RoGetApartmentIdentifier(&id1);
    ok(hr == S_OK && id1 != 0, "got hr %#lx, id %I64u\n", hr, id1);

    thread = CreateThread(NULL, 0, sta_apt_id_thread, &tp, 0, NULL);
    ok(thread != NULL, "CreateThread failed\n");
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    ok(tp.apt_id != 0 && tp.apt_id != id1, "expected distinct STA IDs: %I64u vs %I64u\n", tp.apt_id, id1);

    hr = RoRegisterForApartmentShutdown(&cb1.IApartmentShutdown_iface, &id_reg, &cookie1);
    ok(hr == S_OK && id_reg == id1 && cookie1 != NULL, "got hr %#lx\n", hr);
    hr = RoRegisterForApartmentShutdown(&cb2.IApartmentShutdown_iface, &id_reg2, &cookie2);
    ok(hr == S_OK && id_reg2 == id1 && cookie2 != NULL, "got hr %#lx\n", hr);

    /* Unregister cb2 before shutdown */
    hr = RoUnregisterForApartmentShutdown(cookie2);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    hr = RoUnregisterForApartmentShutdown(cookie2);
    ok(hr == E_INVALIDARG, "got hr %#lx\n", hr);

    RoUninitialize();

    ok(cb1.call_count == 1, "expected 1 shutdown call, got %d\n", cb1.call_count);
    ok(cb1.received_id == id1, "expected id %I64u, got %I64u\n", id1, cb1.received_id);
    ok(cb1.reenter_hr == E_UNEXPECTED, "expected E_UNEXPECTED on re-entry, got %#lx\n", cb1.reenter_hr);
    ok(cb2.call_count == 0, "unregistered callback should not fire, got %d\n", cb2.call_count);
    ok(cb1.ref == 1 && cb2.ref == 1, "refcounts leaked: %ld, %ld\n", cb1.ref, cb2.ref);
}

/* Parameterized IID tests (COM-05) */
static HRESULT WINAPI mock_locator_Locate(IRoMetaDataLocator *iface, const WCHAR *typename,
        IRoSimpleMetaDataBuilder *builder)
{
    static const GUID piid_IVector = {0x913337e9, 0x11a1, 0x4345, {0xa3, 0xa2, 0x4e, 0x7f, 0x95, 0x6e, 0x22, 0x2d}};
    static const GUID piid_IAsyncOperation = {0x9fc2b0bb, 0xe446, 0x44e2, {0xaa, 0x61, 0x9c, 0xab, 0x8f, 0x63, 0x6a, 0xf2}};
    static const GUID piid_TypedEventHandler = {0x9de1c534, 0x6ae1, 0x11e0, {0x84, 0xe1, 0x18, 0xa9, 0x05, 0xbc, 0xc5, 0x3f}};

    if (!wcscmp(typename, L"Windows.Foundation.Collections.IVector`1"))
        return IRoSimpleMetaDataBuilder_SetParameterizedInterface(builder, piid_IVector, 1);
    if (!wcscmp(typename, L"Windows.Foundation.IAsyncOperation`1"))
        return IRoSimpleMetaDataBuilder_SetParameterizedInterface(builder, piid_IAsyncOperation, 1);
    if (!wcscmp(typename, L"Windows.Foundation.TypedEventHandler`2"))
        return IRoSimpleMetaDataBuilder_SetParameterizedDelegate(builder, piid_TypedEventHandler, 2);
    return RO_E_METADATA_NAME_NOT_FOUND;
}

static const IRoMetaDataLocatorVtbl mock_locator_vtbl = { mock_locator_Locate };

static void test_parameterized_iid(void)
{
    static const GUID exp_IVector_HSTRING =
        {0x98b9acc1, 0x4b56, 0x532e, {0xac, 0x73, 0x03, 0xd5, 0x29, 0x1c, 0xca, 0x90}};
    static const GUID exp_IAsyncOp_bool =
        {0xcdb5efb3, 0x5788, 0x509d, {0x9b, 0xe1, 0x71, 0xcc, 0xb8, 0xa3, 0x36, 0x2a}};
    static const GUID exp_TypedEvent_Obj_Obj =
        {0xc7e65ce2, 0xfad5, 0x5e3b, {0x9c, 0x58, 0x18, 0x6c, 0xa8, 0xc1, 0xdd, 0x57}};
    IRoMetaDataLocator locator = { &mock_locator_vtbl };
    const WCHAR *elems1[] = { L"Windows.Foundation.Collections.IVector`1", L"String" };
    const WCHAR *elems2[] = { L"Windows.Foundation.IAsyncOperation`1", L"Boolean" };
    const WCHAR *elems3[] = { L"Windows.Foundation.TypedEventHandler`2", L"Object", L"Object" };
    ROPARAMIIDHANDLE extra = NULL;
    const char *sig;
    GUID iid;
    HRESULT hr;

    hr = RoGetParameterizedTypeInstanceIID(0, elems1, &locator, &iid, &extra);
    ok(hr == E_INVALIDARG && IsEqualGUID(&iid, &GUID_NULL) && extra == NULL, "got hr %#lx\n", hr);
    RoFreeParameterizedTypeExtra(NULL);

    hr = RoGetParameterizedTypeInstanceIID(ARRAY_SIZE(elems1), elems1, &locator, &iid, &extra);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    ok(IsEqualGUID(&iid, &exp_IVector_HSTRING), "got %s\n", debugstr_guid(&iid));
    ok(extra != NULL, "expected extra handle\n");
    sig = RoParameterizedTypeExtraGetTypeSignature(extra);
    ok(sig && !strcmp(sig, "pinterface({913337e9-11a1-4345-a3a2-4e7f956e222d};string)"), "got sig %s\n", debugstr_a(sig));
    RoFreeParameterizedTypeExtra(extra);

    hr = RoGetParameterizedTypeInstanceIID(ARRAY_SIZE(elems2), elems2, &locator, &iid, NULL);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    ok(IsEqualGUID(&iid, &exp_IAsyncOp_bool), "got %s\n", debugstr_guid(&iid));

    hr = RoGetParameterizedTypeInstanceIID(ARRAY_SIZE(elems3), elems3, &locator, &iid, &extra);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    ok(IsEqualGUID(&iid, &exp_TypedEvent_Obj_Obj), "got %s\n", debugstr_guid(&iid));
    sig = RoParameterizedTypeExtraGetTypeSignature(extra);
    ok(sig && !strcmp(sig, "pinterface({9de1c534-6ae1-11e0-84e1-18a905bcc53f};cinterface(IInspectable);cinterface(IInspectable))"),
       "got sig %s\n", debugstr_a(sig));
    RoFreeParameterizedTypeExtra(extra);
}

static void test_clrhost_szarray_return(void)
{
    static const IID iid_test_array =
        { 0x12345678, 0x9abc, 0xdef0, { 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0 } };
    static const char manifest_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\">\n"
        "  <Identity Name=\"WineClrHostTest\" Publisher=\"CN=Test\" Version=\"1.0.0.0\" />\n"
        "  <Extensions>\n"
        "    <Extension Category=\"windows.activatableClass.inProcessServer\">\n"
        "      <InProcessServer>\n"
        "        <Path>CLRHost.dll</Path>\n"
        "        <ActivatableClass ActivatableClassId=\"Wine.Test.ClrArrayObj\" ThreadingModel=\"both\" />\n"
        "      </InProcessServer>\n"
        "    </Extension>\n"
        "  </Extensions>\n"
        "</Package>\n";
    typedef HRESULT (WINAPI *get_values_fn)(void *iface, INT32 id, UINT32 *len, float **arr);
    BYTE winmd[0x600];
    WCHAR exe_dir[MAX_PATH], winmd_path[MAX_PATH], manifest_path[MAX_PATH], *slash;
    IActivationFactory *factory = NULL;
    IInspectable *inst = NULL;
    void *arr_iface = NULL;
    HANDLE file;
    DWORD written = 0;
    HSTRING cls = NULL;
    UINT32 arr_len = 0xdeadbeef;
    float *arr_data = (float *)(UINT_PTR)0xdeadbeef;
    HRESULT hr;
    BYTE *p, *md;
    UINT32 str_off, blob_off, tbl_off;
    UINT16 ns_meta, nm_guid, nm_ctor, ns_wine, nm_iface, nm_meth;
    UINT16 blob_guid, blob_sig;

    if (!GetModuleFileNameW(NULL, exe_dir, ARRAY_SIZE(exe_dir))) return;
    slash = wcsrchr(exe_dir, '\\');
    if (!slash) return;
    *slash = 0;

    lstrcpyW(winmd_path, exe_dir);
    lstrcatW(winmd_path, L"\\wine_clrhost_szarray_test.winmd");
    lstrcpyW(manifest_path, exe_dir);
    lstrcatW(manifest_path, L"\\TestClrHostManifest.xml");

    /* Build a minimal valid PE + ECMA-335 metadata .winmd declaring interface
     * Wine.Test.ITestArray with [Guid(iid_test_array)] and method:
     *   float[] GetValues(int id)  ->  HRESULT GetValues(INT32, UINT32*, float**) */
    memset(winmd, 0, sizeof(winmd));
    winmd[0] = 'M'; winmd[1] = 'Z';
    *(UINT32 *)(winmd + 0x3c) = 0x40;
    memcpy(winmd + 0x40, "PE\0\0", 4);
    *(UINT16 *)(winmd + 0x40 + 4) = 0x014c; /* i386 */
    *(UINT16 *)(winmd + 0x40 + 6) = 1;      /* NumberOfSections */
    *(UINT16 *)(winmd + 0x40 + 20) = 0xe0;  /* SizeOfOptionalHeader */
    *(UINT16 *)(winmd + 0x40 + 24) = 0x10b; /* PE32 magic */
    *(UINT32 *)(winmd + 0x40 + 24 + 96 + 14 * 8) = 0x1000;     /* CLI RVA */
    *(UINT32 *)(winmd + 0x40 + 24 + 96 + 14 * 8 + 4) = 0x48;   /* CLI Size */
    /* Section header at 0x40 + 24 + 0xe0 = 0x138 */
    memcpy(winmd + 0x138, ".text\0\0\0", 8);
    *(UINT32 *)(winmd + 0x138 + 8) = 0x400;   /* VirtualSize */
    *(UINT32 *)(winmd + 0x138 + 12) = 0x1000; /* VirtualAddress */
    *(UINT32 *)(winmd + 0x138 + 16) = 0x400;  /* SizeOfRawData */
    *(UINT32 *)(winmd + 0x138 + 20) = 0x200;  /* PointerToRawData */
    /* CLI header at file offset 0x200 (RVA 0x1000) */
    *(UINT32 *)(winmd + 0x200) = 0x48;
    *(UINT32 *)(winmd + 0x208) = 0x1050; /* MetaData RVA -> file offset 0x250 */
    *(UINT32 *)(winmd + 0x20c) = 0x300;  /* MetaData Size */

    /* BSJB metadata root at file offset 0x250 */
    md = winmd + 0x250;
    memcpy(md, "BSJB", 4);
    *(UINT32 *)(md + 12) = 4;
    memcpy(md + 16, "v4.0", 4);
    *(UINT16 *)(md + 22) = 3; /* 3 streams: #Strings, #Blob, #~ */

    /* Stream headers start at md + 24:
     *   #Strings: 8 + 12 = 20 bytes (md + 24..43)
     *   #Blob:    8 + 8  = 16 bytes (md + 44..59)
     *   #~:       8 + 4  = 12 bytes (md + 60..71) */
    str_off = 0x50;
    p = md + str_off;
    *p++ = 0;
    ns_meta  = (UINT16)(p - (md + str_off)); memcpy(p, "Windows.Foundation.Metadata", 28); p += 28;
    nm_guid  = (UINT16)(p - (md + str_off)); memcpy(p, "GuidAttribute", 14); p += 14;
    nm_ctor  = (UINT16)(p - (md + str_off)); memcpy(p, ".ctor", 6); p += 6;
    ns_wine  = (UINT16)(p - (md + str_off)); memcpy(p, "Wine.Test", 10); p += 10;
    nm_iface = (UINT16)(p - (md + str_off)); memcpy(p, "ITestArray", 11); p += 11;
    nm_meth  = (UINT16)(p - (md + str_off)); memcpy(p, "GetValues", 10); p += 10;

    blob_off = 0xc0;
    p = md + blob_off;
    *p++ = 0;
    blob_guid = (UINT16)(p - (md + blob_off));
    *p++ = 18;
    *p++ = 0x01; *p++ = 0x00;
    *(UINT32 *)p = iid_test_array.Data1; p += 4;
    *(UINT16 *)p = iid_test_array.Data2; p += 2;
    *(UINT16 *)p = iid_test_array.Data3; p += 2;
    memcpy(p, iid_test_array.Data4, 8); p += 8;
    blob_sig = (UINT16)(p - (md + blob_off));
    *p++ = 5;
    *p++ = 0x20; /* HASTHIS */
    *p++ = 0x01; /* 1 param */
    *p++ = 0x1d; /* SZARRAY */
    *p++ = 0x0c; /* R4 (float) */
    *p++ = 0x08; /* I4 (INT32 id) */

    tbl_off = 0x100;
    p = md + tbl_off;
    /* #~ header (24 bytes): valid = TypeRef(1) | TypeDef(2) | MethodDef(6) | MemberRef(10) | CustomAttribute(12) */
    *(UINT64 *)(p + 8) = ((UINT64)1 << 0x01) | ((UINT64)1 << 0x02) | ((UINT64)1 << 0x06) |
                         ((UINT64)1 << 0x0a) | ((UINT64)1 << 0x0c);
    p += 24;
    *(UINT32 *)p = 1; p += 4; /* TypeRef */
    *(UINT32 *)p = 1; p += 4; /* TypeDef */
    *(UINT32 *)p = 1; p += 4; /* MethodDef */
    *(UINT32 *)p = 1; p += 4; /* MemberRef */
    *(UINT32 *)p = 1; p += 4; /* CustomAttribute */
    /* TypeRef[1]: res_scope(2), name(2), ns(2) */
    *(UINT16 *)p = 0; p += 2;
    *(UINT16 *)p = nm_guid; p += 2;
    *(UINT16 *)p = ns_meta; p += 2;
    /* TypeDef[1]: flags(4), name(2), ns(2), extends(2), field_list(2), method_list(2) */
    *(UINT32 *)p = 0x000000a1; p += 4; /* Public | Interface | Abstract */
    *(UINT16 *)p = nm_iface; p += 2;
    *(UINT16 *)p = ns_wine; p += 2;
    *(UINT16 *)p = 0; p += 2;
    *(UINT16 *)p = 1; p += 2;
    *(UINT16 *)p = 1; p += 2;
    /* MethodDef[1]: rva(4), implflags(2), flags(2), name(2), sig(2), param_list(2) */
    *(UINT32 *)p = 0; p += 4;
    *(UINT16 *)p = 0; p += 2;
    *(UINT16 *)p = 0; p += 2;
    *(UINT16 *)p = nm_meth; p += 2;
    *(UINT16 *)p = blob_sig; p += 2;
    *(UINT16 *)p = 1; p += 2;
    /* MemberRef[1]: parent(2) = (1<<3)|1 (TypeRef 1), name(2), sig(2) */
    *(UINT16 *)p = (1 << 3) | 1; p += 2;
    *(UINT16 *)p = nm_ctor; p += 2;
    *(UINT16 *)p = 0; p += 2;
    /* CustomAttribute[1]: parent(2) = (1<<5)|3 (TypeDef 1), type(2) = (1<<3)|3 (MemberRef 1), val(2) */
    *(UINT16 *)p = (1 << 5) | 3; p += 2;
    *(UINT16 *)p = (1 << 3) | 3; p += 2;
    *(UINT16 *)p = blob_guid; p += 2;

    /* Fill stream headers */
    *(UINT32 *)(md + 24) = str_off; *(UINT32 *)(md + 28) = 0x70; strcpy((char *)(md + 32), "#Strings");
    *(UINT32 *)(md + 44) = blob_off; *(UINT32 *)(md + 48) = 0x40; strcpy((char *)(md + 52), "#Blob");
    *(UINT32 *)(md + 60) = tbl_off; *(UINT32 *)(md + 64) = 0x100; strcpy((char *)(md + 68), "#~");

    file = CreateFileW(winmd_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        skip("Could not write temporary winmd at %s (err %lu)\n", wine_dbgstr_w(winmd_path), GetLastError());
        return;
    }
    WriteFile(file, winmd, sizeof(winmd), &written, NULL);
    CloseHandle(file);

    file = CreateFileW(manifest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    ok(file != INVALID_HANDLE_VALUE, "CreateFileW manifest failed %lu\n", GetLastError());
    WriteFile(file, manifest_xml, sizeof(manifest_xml) - 1, &written, NULL);
    CloseHandle(file);

    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", manifest_path);

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize failed: %#lx\n", hr);

    hr = WindowsCreateString(L"Wine.Test.ClrArrayObj", 21, &cls);
    ok(hr == S_OK, "WindowsCreateString failed: %#lx\n", hr);

    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK && factory != NULL, "CLRHost RoGetActivationFactory failed: %#lx\n", hr);
    if (factory)
    {
        hr = IActivationFactory_ActivateInstance(factory, &inst);
        ok(hr == S_OK && inst != NULL, "CLRHost ActivateInstance failed: %#lx\n", hr);
        if (inst)
        {
            hr = IInspectable_QueryInterface(inst, &iid_test_array, &arr_iface);
            ok(hr == S_OK && arr_iface != NULL, "CLRHost QI(ITestArray) failed: %#lx\n", hr);
            if (arr_iface)
            {
                get_values_fn get_values = (get_values_fn)(*(void ***)arr_iface)[6];
                hr = get_values(arr_iface, 42, &arr_len, &arr_data);
                ok(hr == S_OK, "ITestArray::GetValues failed: %#lx\n", hr);
                ok(arr_len == 4, "expected array length 4, got %u\n", arr_len);
                ok(arr_data != NULL, "expected non-NULL CoTaskMemAlloc array\n");
                if (arr_data && arr_len >= 4)
                {
                    ok(arr_data[0] == 0.0f && arr_data[1] == 0.0f &&
                       arr_data[2] == 0.0f && arr_data[3] == 0.0f,
                       "expected zeroed float elements\n");
                    CoTaskMemFree(arr_data);
                }
                IUnknown_Release((IUnknown *)arr_iface);
            }
            IInspectable_Release(inst);
        }
        IActivationFactory_Release(factory);
    }

    WindowsDeleteString(cls);
    RoUninitialize();
    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", NULL);
    DeleteFileW(manifest_path);
    DeleteFileW(winmd_path);
}

static void test_appx_manifest_activation(void)
{
    static const char manifest_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\">\n"
        "  <Identity Name=\"WineTestApp\" Publisher=\"CN=Test\" Version=\"1.0.0.0\" />\n"
        "  <Extensions>\n"
        "    <Extension Category=\"windows.activatableClass.inProcessServer\">\n"
        "      <InProcessServer>\n"
        "        <Path>wine.combase.test.dll</Path>\n"
        "        <ActivatableClass ActivatableClassId=\"Wine.Test.Trusted\" ThreadingModel=\"both\" />\n"
        "      </InProcessServer>\n"
        "    </Extension>\n"
        "    <Extension Category=\"windows.activatableClass.inProcessServer\">\n"
        "      <InProcessServer>\n"
        "        <Path>..\\wine.combase.test.dll</Path>\n"
        "        <ActivatableClass ActivatableClassId=\"Wine.Test.Traversal\" ThreadingModel=\"both\" />\n"
        "      </InProcessServer>\n"
        "    </Extension>\n"
        "  </Extensions>\n"
        "</Package>\n";
    WCHAR cwd[MAX_PATH], manifest_path[MAX_PATH];
    IActivationFactory *factory = NULL;
    HANDLE file;
    DWORD written = 0;
    HSTRING cls;
    HRESULT hr;

    GetCurrentDirectoryW(ARRAY_SIZE(cwd), cwd);
    lstrcpyW(manifest_path, cwd);
    lstrcatW(manifest_path, L"\\TestAppxManifest.xml");

    file = CreateFileW(manifest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    ok(file != INVALID_HANDLE_VALUE, "CreateFileW failed %lu\n", GetLastError());
    WriteFile(file, manifest_xml, sizeof(manifest_xml) - 1, &written, NULL);
    CloseHandle(file);

    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", manifest_path);

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "got hr %#lx\n", hr);

    hr = WindowsCreateString(L"Wine.Test.Trusted", 17, &cls);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK && factory != NULL, "got hr %#lx, factory %p\n", hr, factory);
    if (factory) IActivationFactory_Release(factory);

    /* Also test RoGetActivatableClassRegistration on manifest-declared class */
    {
        typedef HRESULT (WINAPI *pRoGetActivatableClassRegistration)(HSTRING, IInspectable **);
        pRoGetActivatableClassRegistration fn_reg =
            (void *)GetProcAddress(GetModuleHandleA("combase.dll"), "RoGetActivatableClassRegistration");
        IInspectable *reg = NULL;
        ok(fn_reg != NULL, "missing RoGetActivatableClassRegistration\n");
        if (fn_reg)
        {
            hr = fn_reg(cls, &reg);
            ok(hr == S_OK && reg != NULL, "got hr %#lx, reg %p\n", hr, reg);
            if (reg) IInspectable_Release(reg);
            hr = fn_reg(NULL, &reg);
            ok(hr == E_INVALIDARG && reg == NULL, "got hr %#lx\n", hr);
        }
    }
    WindowsDeleteString(cls);

    /* Path traversal must be rejected */
    factory = NULL;
    hr = WindowsCreateString(L"Wine.Test.Traversal", 19, &cls);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    ok(hr == REGDB_E_CLASSNOTREG && factory == NULL, "got hr %#lx, factory %p\n", hr, factory);
    WindowsDeleteString(cls);

    /* Extensionless symlink escaping package root must be rejected */
    {
        static const char escape_manifest_xml[] =
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\">\n"
            "  <Identity Name=\"WineTestEscape\" Publisher=\"CN=Test\" Version=\"1.0.0.0\" />\n"
            "  <Extensions>\n"
            "    <Extension Category=\"windows.activatableClass.inProcessServer\">\n"
            "      <InProcessServer>\n"
            "        <Path>escape_link</Path>\n"
            "        <ActivatableClass ActivatableClassId=\"Wine.Test.SymlinkEscape\" ThreadingModel=\"both\" />\n"
            "      </InProcessServer>\n"
            "    </Extension>\n"
            "  </Extensions>\n"
            "</Package>\n";
        WCHAR sub_dir[MAX_PATH], sub_manifest[MAX_PATH], link_path[MAX_PATH], target_path[MAX_PATH];
        BOOL linked;

        swprintf(sub_dir, ARRAY_SIZE(sub_dir), L"%s\\appx_pkg_test_%lu", cwd, GetCurrentProcessId());
        swprintf(sub_manifest, ARRAY_SIZE(sub_manifest), L"%s\\AppxManifest.xml", sub_dir);
        swprintf(link_path, ARRAY_SIZE(link_path), L"%s\\escape_link.dll", sub_dir);
        swprintf(target_path, ARRAY_SIZE(target_path), L"%s\\wine.combase.test.dll", cwd);

        if (CreateDirectoryW(sub_dir, NULL))
        {
            file = CreateFileW(sub_manifest, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (file != INVALID_HANDLE_VALUE)
            {
                WriteFile(file, escape_manifest_xml, sizeof(escape_manifest_xml) - 1, &written, NULL);
                CloseHandle(file);
            }

            linked = CreateSymbolicLinkW(link_path, target_path, 0);
            if (!linked)
                linked = CreateSymbolicLinkW(link_path, target_path, 0x2);
            if (linked)
            {
                SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", sub_manifest);
                factory = NULL;
                hr = WindowsCreateString(L"Wine.Test.SymlinkEscape", 23, &cls);
                ok(hr == S_OK, "got hr %#lx\n", hr);
                hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
                ok(hr == REGDB_E_CLASSNOTREG && factory == NULL,
                   "symlink escape should be rejected, got hr %#lx, factory %p\n", hr, factory);
                if (factory) IActivationFactory_Release(factory);
                WindowsDeleteString(cls);
                DeleteFileW(link_path);
            }
            else
            {
                win_skip("CreateSymbolicLinkW unavailable (%lu), skipping symlink escape test\n", GetLastError());
            }

            DeleteFileW(sub_manifest);
            RemoveDirectoryW(sub_dir);
        }
    }

    /* UTF-16BE BOM manifest must decode and activate cleanly */
    {
        WCHAR be_manifest_path[MAX_PATH];
        BYTE be_buf[2 + sizeof(manifest_xml) * 2];
        size_t i, be_len = 2;

        be_buf[0] = 0xfe;
        be_buf[1] = 0xff;
        for (i = 0; i < sizeof(manifest_xml) - 1; i++)
        {
            be_buf[be_len++] = 0;
            be_buf[be_len++] = (BYTE)manifest_xml[i];
        }
        swprintf(be_manifest_path, ARRAY_SIZE(be_manifest_path), L"%s\\TestAppxManifestBE.xml", cwd);
        file = CreateFileW(be_manifest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        ok(file != INVALID_HANDLE_VALUE, "CreateFileW BE failed %lu\n", GetLastError());
        WriteFile(file, be_buf, (DWORD)be_len, &written, NULL);
        CloseHandle(file);

        SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", be_manifest_path);
        factory = NULL;
        hr = WindowsCreateString(L"Wine.Test.Trusted", 17, &cls);
        ok(hr == S_OK, "got hr %#lx\n", hr);
        hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
        ok(hr == S_OK && factory != NULL, "UTF-16BE manifest failed: hr %#lx, factory %p\n", hr, factory);
        if (factory) IActivationFactory_Release(factory);
        WindowsDeleteString(cls);
        DeleteFileW(be_manifest_path);
    }

    RoUninitialize();
    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", NULL);
    DeleteFileW(manifest_path);
}

static void test_context_switcher_and_calling_process_info(void)
{
    static const CLSID clsid_context_switcher = {0x0000034e, 0x0000, 0x0000, {0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
    static const IID iid_context_callback = {0x000001da, 0x0000, 0x0000, {0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
    static const IID iid_calling_process_info = {0x68c6a1b9, 0xde39, 0x42c3, {0x8d,0x28,0xbf,0x40,0xa5,0x12,0x65,0x41}};
    typedef struct ICallingProcessInfoTest ICallingProcessInfoTest;
    typedef struct
    {
        HRESULT (WINAPI *QueryInterface)(ICallingProcessInfoTest *iface, REFIID riid, void **ppv);
        ULONG   (WINAPI *AddRef)(ICallingProcessInfoTest *iface);
        ULONG   (WINAPI *Release)(ICallingProcessInfoTest *iface);
        HRESULT (WINAPI *OpenCallerProcessHandle)(ICallingProcessInfoTest *iface, DWORD access, HANDLE *hp);
    } ICallingProcessInfoTestVtbl;
    struct ICallingProcessInfoTest { const ICallingProcessInfoTestVtbl *lpVtbl; };
    HRESULT (WINAPI *pCoGetCallContextOfObject)(IUnknown *, REFIID, void **);
    HMODULE hcombase;
    IUnknown *cb = NULL;
    ICallingProcessInfoTest *info = NULL;
    HANDLE hp = NULL;
    HRESULT hr;

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ok(hr == S_OK, "CoInitializeEx failed: %#lx\n", hr);

    hr = CoCreateInstance(&clsid_context_switcher, NULL, CLSCTX_INPROC_SERVER, &iid_context_callback, (void **)&cb);
    ok(hr == S_OK && cb != NULL, "CLSID_ContextSwitcher failed: hr %#lx cb %p\n", hr, cb);
    if (cb) IUnknown_Release(cb);

    hr = CoGetCallContext(&iid_calling_process_info, (void **)&info);
    ok(hr == RPC_E_CALL_COMPLETE && info == NULL,
       "CoGetCallContext outside call got hr %#lx info %p\n", hr, info);

    hcombase = GetModuleHandleW(L"combase.dll");
    ok(hcombase != NULL, "GetModuleHandleW(combase.dll) failed\n");
    pCoGetCallContextOfObject = (void *)GetProcAddress(hcombase, (LPCSTR)(ULONG_PTR)167);
    ok(pCoGetCallContextOfObject != NULL, "combase!167 not exported\n");
    if (pCoGetCallContextOfObject)
    {
        hr = pCoGetCallContextOfObject(NULL, &iid_calling_process_info, (void **)&info);
        ok(hr == S_OK && info != NULL, "CoGetCallContextOfObject failed: hr %#lx info %p\n", hr, info);
        if (info)
        {
            hr = info->lpVtbl->OpenCallerProcessHandle(info, PROCESS_QUERY_LIMITED_INFORMATION, &hp);
            ok(hr == S_OK && hp != NULL, "OpenCallerProcessHandle failed: hr %#lx hp %p\n", hr, hp);
            if (hp)
            {
                ok(GetProcessId(hp) == GetCurrentProcessId(), "got pid %lu expected %lu\n",
                   GetProcessId(hp), GetCurrentProcessId());
                CloseHandle(hp);
            }
            info->lpVtbl->Release(info);
        }
    }

    CoUninitialize();
}

struct sta_ctx_test
{
    HANDLE ready_ev;
    HANDLE done_ev;
    IContextCallback *ctx;
    DWORD sta_tid;
    DWORD cb_tid;
    LONG cb_called;
};

static HRESULT WINAPI sta_ctx_callback(ComCallData *data)
{
    struct sta_ctx_test *t = (struct sta_ctx_test *)data->pUserDefined;
    t->cb_tid = GetCurrentThreadId();
    InterlockedIncrement(&t->cb_called);
    return S_OK;
}

static DWORD WINAPI sta_ctx_thread_proc(void *param)
{
    struct sta_ctx_test *t = param;
    HRESULT hr;
    MSG msg;

    t->sta_tid = GetCurrentThreadId();
    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ok(hr == S_OK, "STA CoInitializeEx failed: %#lx\n", hr);

    /* Capture IContextCallback without ever calling ContextCallback on this STA first */
    hr = CoGetObjectContext(&IID_IContextCallback, (void **)&t->ctx);
    ok(hr == S_OK && t->ctx != NULL, "CoGetObjectContext(IID_IContextCallback) failed: %#lx\n", hr);

    SetEvent(t->ready_ev);

    while (MsgWaitForMultipleObjects(1, &t->done_ev, FALSE, 5000, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (t->ctx) IContextCallback_Release(t->ctx);
    CoUninitialize();
    return 0;
}

static void test_cross_thread_sta_context_callback(void)
{
    struct sta_ctx_test t;
    HANDLE thread;
    ComCallData data;
    HRESULT hr;

    memset(&t, 0, sizeof(t));
    t.ready_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    t.done_ev = CreateEventW(NULL, TRUE, FALSE, NULL);

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ok(hr == S_OK, "MTA CoInitializeEx failed: %#lx\n", hr);

    thread = CreateThread(NULL, 0, sta_ctx_thread_proc, &t, 0, NULL);
    ok(thread != NULL, "CreateThread failed\n");
    ok(WaitForSingleObject(t.ready_ev, 5000) == WAIT_OBJECT_0, "STA ready wait failed\n");

    if (t.ctx)
    {
        memset(&data, 0, sizeof(data));
        data.pUserDefined = &t;
        hr = IContextCallback_ContextCallback(t.ctx, sta_ctx_callback, &data, &IID_ICallbackWithNoReentrancyToApplicationSTA, 5, NULL);
        ok(hr == S_OK, "Cross-thread STA ContextCallback failed: %#lx\n", hr);
        ok(t.cb_called == 1, "Expected callback called once, got %ld\n", t.cb_called);
        ok(t.cb_tid == t.sta_tid, "Expected callback on STA tid %lu, got %lu\n", t.sta_tid, t.cb_tid);
    }

    SetEvent(t.done_ev);
    ok(WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0, "STA thread exit wait failed\n");
    CloseHandle(thread);
    CloseHandle(t.ready_ev);
    CloseHandle(t.done_ev);
    CoUninitialize();
}

static void test_server_security_and_ordinals(void)
{
    typedef HRESULT (WINAPI *pCoCreateInstanceAsUser)(REFCLSID, LPUNKNOWN, DWORD, UINT64, REFIID, void **);
    typedef HRESULT (WINAPI *pCoGetCallContextOfObject)(IUnknown *, REFIID, void **);
    typedef HRESULT (WINAPI *pCoImpersonateClientOfObject)(IUnknown *, BOOL *);
    pCoCreateInstanceAsUser fn_create_as_user;
    pCoGetCallContextOfObject fn_get_call_ctx;
    pCoImpersonateClientOfObject fn_impersonate;
    IServerSecurity *sec = (void *)0xdeadbeef;
    IUnknown *unk = NULL;
    HMODULE combase;
    BOOL found_call = TRUE;
    HRESULT hr;

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ok(hr == S_OK, "CoInitializeEx failed: %#lx\n", hr);

    hr = CoGetCallContext(&IID_IServerSecurity, NULL);
    ok(hr == E_INVALIDARG, "CoGetCallContext NULL out got %#lx\n", hr);

    hr = CoGetCallContext(&IID_IServerSecurity, (void **)&sec);
    ok(hr == RPC_E_CALL_COMPLETE && sec == NULL, "CoGetCallContext outside RPC got %#lx, %p\n", hr, sec);

    combase = GetModuleHandleW(L"combase.dll");
    ok(combase != NULL, "GetModuleHandleW(combase.dll) failed\n");
    if (combase)
    {
        fn_create_as_user = (pCoCreateInstanceAsUser)GetProcAddress(combase, MAKEINTRESOURCEA(154));
        ok(fn_create_as_user != NULL, "combase ordinal 154 (CoCreateInstanceAsUser) missing\n");
        if (fn_create_as_user)
        {
            hr = fn_create_as_user(&CLSID_GlobalOptions, NULL, CLSCTX_INPROC_SERVER, 0, &IID_IGlobalOptions, (void **)&unk);
            ok(hr == S_OK && unk != NULL, "CoCreateInstanceAsUser(CLSID_GlobalOptions) got %#lx, %p\n", hr, unk);
            if (unk) IUnknown_Release(unk);
        }

        fn_get_call_ctx = (pCoGetCallContextOfObject)GetProcAddress(combase, MAKEINTRESOURCEA(167));
        ok(fn_get_call_ctx != NULL, "combase ordinal 167 (CoGetCallContextOfObject) missing\n");
        if (fn_get_call_ctx)
        {
            hr = fn_get_call_ctx(NULL, &IID_IServerSecurity, NULL);
            ok(hr == E_INVALIDARG, "CoGetCallContextOfObject NULL out got %#lx\n", hr);

            sec = (void *)0xdeadbeef;
            hr = fn_get_call_ctx(NULL, &IID_IServerSecurity, (void **)&sec);
            ok(hr == RPC_E_CALL_COMPLETE && sec == NULL, "CoGetCallContextOfObject outside RPC got %#lx, %p\n", hr, sec);
        }

        fn_impersonate = (pCoImpersonateClientOfObject)GetProcAddress(combase, MAKEINTRESOURCEA(168));
        ok(fn_impersonate != NULL, "combase ordinal 168 (CoImpersonateClientOfObject) missing\n");
        if (fn_impersonate)
        {
            hr = fn_impersonate(NULL, NULL);
            ok(hr == E_INVALIDARG, "CoImpersonateClientOfObject NULL found_call got %#lx\n", hr);

            found_call = TRUE;
            hr = fn_impersonate(NULL, &found_call);
            ok(hr == S_OK && !found_call, "CoImpersonateClientOfObject outside RPC got %#lx, found_call=%d\n", hr, found_call);
        }
    }

    CoUninitialize();
}

START_TEST(roapi)
{
    BOOL ret;

    load_resource(L"wine.combase.test.dll");

    test_implicit_mta();
    test_ActivationFactories();
    test_RoGetAgileReference();
    test_RoGetErrorReportingFlags();
    test_RoRegisterActivationFactories();
    test_winrt_errors();
    test_apartment_shutdown();
    test_parameterized_iid();
    test_clrhost_szarray_return();
    test_appx_manifest_activation();
    test_context_switcher_and_calling_process_info();
    test_cross_thread_sta_context_callback();
    test_server_security_and_ordinals();

    SetLastError(0xdeadbeef);
    ret = DeleteFileW(L"wine.combase.test.dll");
    ok(ret, "Failed to delete file, error %lu\n", GetLastError());
}
