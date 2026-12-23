/*
 * Unit tests for usermgrproxy.dll (Windows.System.User, KnownUserProperties, UserPicker)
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

#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System
#include "windows.system.h"

#include "wine/test.h"

static const IID iid_reference_tracker =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

static const IID iid_init_with_window =
    {0x3e68d4bd, 0x7135, 0x4d10, {0x80, 0x18, 0x9f, 0xb6, 0xd9, 0xf3, 0x3f, 0xa1}};

struct test_added_handler
{
    ITypedEventHandler_UserWatcher_UserChangedEventArgs ITypedEventHandler_iface;
    LONG ref;
    LONG count;
    BOOL got_user;
    BOOL got_kinds;
};

static inline struct test_added_handler *impl_from_added(
        ITypedEventHandler_UserWatcher_UserChangedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct test_added_handler, ITypedEventHandler_iface);
}

static HRESULT WINAPI test_added_QI(
        ITypedEventHandler_UserWatcher_UserChangedEventArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ITypedEventHandler_UserWatcher_UserChangedEventArgs))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_added_AddRef(ITypedEventHandler_UserWatcher_UserChangedEventArgs *iface)
{
    return InterlockedIncrement(&impl_from_added(iface)->ref);
}

static ULONG WINAPI test_added_Release(ITypedEventHandler_UserWatcher_UserChangedEventArgs *iface)
{
    return InterlockedDecrement(&impl_from_added(iface)->ref);
}

static HRESULT WINAPI test_added_Invoke(
        ITypedEventHandler_UserWatcher_UserChangedEventArgs *iface,
        IUserWatcher *sender, IUserChangedEventArgs *args)
{
    struct test_added_handler *impl = impl_from_added(iface);
    IUser *u = NULL;
    IUserChangedEventArgs2 *args2 = NULL;
    IVectorView_UserWatcherUpdateKind *kinds = NULL;

    InterlockedIncrement(&impl->count);
    if (args)
    {
        if (SUCCEEDED(IUserChangedEventArgs_get_User(args, &u)) && u)
        {
            impl->got_user = TRUE;
            IUser_Release(u);
        }
        if (SUCCEEDED(IUserChangedEventArgs_QueryInterface(args, &IID_IUserChangedEventArgs2, (void **)&args2)) && args2)
        {
            if (SUCCEEDED(IUserChangedEventArgs2_get_ChangedPropertyKinds(args2, &kinds)) && kinds)
            {
                impl->got_kinds = TRUE;
                IVectorView_UserWatcherUpdateKind_Release(kinds);
            }
            IUserChangedEventArgs2_Release(args2);
        }
    }
    return S_OK;
}

static const ITypedEventHandler_UserWatcher_UserChangedEventArgsVtbl test_added_vtbl =
{
    test_added_QI, test_added_AddRef, test_added_Release, test_added_Invoke,
};

struct test_watcher_insp_handler
{
    ITypedEventHandler_UserWatcher_IInspectable ITypedEventHandler_iface;
    LONG ref;
    LONG count;
};

static inline struct test_watcher_insp_handler *impl_from_wi(
        ITypedEventHandler_UserWatcher_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct test_watcher_insp_handler, ITypedEventHandler_iface);
}

static HRESULT WINAPI test_wi_QI(
        ITypedEventHandler_UserWatcher_IInspectable *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ITypedEventHandler_UserWatcher_IInspectable))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_wi_AddRef(ITypedEventHandler_UserWatcher_IInspectable *iface)
{
    return InterlockedIncrement(&impl_from_wi(iface)->ref);
}

static ULONG WINAPI test_wi_Release(ITypedEventHandler_UserWatcher_IInspectable *iface)
{
    return InterlockedDecrement(&impl_from_wi(iface)->ref);
}

static HRESULT WINAPI test_wi_Invoke(
        ITypedEventHandler_UserWatcher_IInspectable *iface, IUserWatcher *sender, IInspectable *args)
{
    InterlockedIncrement(&impl_from_wi(iface)->count);
    return S_OK;
}

static const ITypedEventHandler_UserWatcher_IInspectableVtbl test_wi_vtbl =
{
    test_wi_QI, test_wi_AddRef, test_wi_Release, test_wi_Invoke,
};

static void check_hstring_eq(HSTRING hstr, const WCHAR *expected, const char *label)
{
    const WCHAR *buf = WindowsGetStringRawBuffer(hstr, NULL);
    ok(buf != NULL && !wcscmp(buf, expected), "%s: got %s, expected %s\n",
       label, wine_dbgstr_w(buf), wine_dbgstr_w(expected));
}

static void test_known_user_properties(void)
{
    static const WCHAR class_name[] = L"Windows.System.KnownUserProperties";
    IActivationFactory *factory = NULL;
    IKnownUserPropertiesStatics *s1 = NULL;
    IKnownUserPropertiesStatics2 *s2 = NULL;
    IUnknown *unk = NULL;
    HSTRING cls = NULL, val = NULL;
    HRESULT hr;

    hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &cls);
    ok(hr == S_OK, "WindowsCreateString hr %#lx\n", hr);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(cls);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("Windows.System.KnownUserProperties not registered, skipping.\n");
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &iid_reference_tracker, (void **)&unk);
    ok(hr == E_NOINTERFACE && unk == NULL, "IReferenceTracker hr %#lx\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IKnownUserPropertiesStatics, (void **)&s1);
    ok(hr == S_OK && s1 != NULL, "QI IKnownUserPropertiesStatics hr %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IKnownUserPropertiesStatics2, (void **)&s2);
    ok(hr == S_OK && s2 != NULL, "QI IKnownUserPropertiesStatics2 hr %#lx\n", hr);

    ok(IKnownUserPropertiesStatics_get_DisplayName(s1, &val) == S_OK, "DisplayName\n");
    check_hstring_eq(val, L"DisplayName", "DisplayName");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_FirstName(s1, &val) == S_OK, "FirstName\n");
    check_hstring_eq(val, L"FirstName", "FirstName");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_LastName(s1, &val) == S_OK, "LastName\n");
    check_hstring_eq(val, L"LastName", "LastName");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_ProviderName(s1, &val) == S_OK, "ProviderName\n");
    check_hstring_eq(val, L"ProviderName", "ProviderName");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_AccountName(s1, &val) == S_OK, "AccountName\n");
    check_hstring_eq(val, L"AccountName", "AccountName");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_GuestHost(s1, &val) == S_OK, "GuestHost\n");
    check_hstring_eq(val, L"GuestHost", "GuestHost");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_PrincipalName(s1, &val) == S_OK, "PrincipalName\n");
    check_hstring_eq(val, L"PrincipalName", "PrincipalName");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_DomainName(s1, &val) == S_OK, "DomainName\n");
    check_hstring_eq(val, L"DomainName", "DomainName");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics_get_SessionInitiationProtocolUri(s1, &val) == S_OK, "SIP\n");
    check_hstring_eq(val, L"SessionInitiationProtocolUri", "SessionInitiationProtocolUri");
    WindowsDeleteString(val);

    ok(IKnownUserPropertiesStatics2_get_AgeEnforcementRegion(s2, &val) == S_OK, "AgeEnforcementRegion\n");
    check_hstring_eq(val, L"AgeEnforcementRegion", "AgeEnforcementRegion");
    WindowsDeleteString(val);

    IKnownUserPropertiesStatics2_Release(s2);
    IKnownUserPropertiesStatics_Release(s1);
    IActivationFactory_Release(factory);
}

static void test_user_and_watcher(void)
{
    static const WCHAR class_name[] = L"Windows.System.User";
    IActivationFactory *factory = NULL;
    IUserStatics *statics = NULL;
    IUserStatics2 *statics2 = NULL;
    IUser *user = NULL, *from_id = NULL;
    IUser2 *user2 = NULL;
    IUser3 *user3 = NULL;
    IUser4 *user4 = NULL;
    IUserWatcher *watcher = NULL;
    IUnknown *unk = NULL;
    HSTRING cls = NULL, sid = NULL, bad_id = NULL, prop_key = NULL, prop_str = NULL;
    UserType utype = (UserType)-1;
    UserAuthenticationStatus ustatus = (UserAuthenticationStatus)-1;
    IAsyncOperation_IInspectable *op_prop = NULL;
    IAsyncOperation_IRandomAccessStreamReference *op_pic = NULL;
    IAsyncOperation_IVectorView_User *op_find = NULL;
    IAsyncOperation_UserAgeConsentResult *op_consent = NULL;
    IAsyncOperation_UserAgeRange *op_range = NULL;
    IAsyncOperation_UserAgeVerificationStatus *op_verify = NULL;
    IInspectable *boxed = NULL;
    IPropertyValue *pv = NULL;
    IRandomAccessStreamReference *pic = (void *)0xdeadbeef;
    IVectorView_User *users = NULL;
    IUserAgeRange *range = NULL;
    UserAgeConsentResult consent = (UserAgeConsentResult)-1;
    UserAgeVerificationStatus verify = (UserAgeVerificationStatus)-1;
    UserWatcherStatus wstatus = (UserWatcherStatus)-1;
    EventRegistrationToken tok_added = {0}, tok_enum = {0}, tok_stop = {0};
    struct test_added_handler added_h;
    struct test_watcher_insp_handler enum_h, stop_h;
    UINT32 count = 0;
    INT32 lower = 0, upper = 0;
    HRESULT hr;

    hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &cls);
    ok(hr == S_OK, "WindowsCreateString hr %#lx\n", hr);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(cls);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("Windows.System.User not registered, skipping.\n");
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &iid_reference_tracker, (void **)&unk);
    ok(hr == E_NOINTERFACE && unk == NULL, "IReferenceTracker hr %#lx\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IUserStatics, (void **)&statics);
    ok(hr == S_OK && statics != NULL, "QI IUserStatics hr %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IUserStatics2, (void **)&statics2);
    ok(hr == S_OK && statics2 != NULL, "QI IUserStatics2 hr %#lx\n", hr);

    hr = IUserStatics2_GetDefault(statics2, &user);
    ok(hr == S_OK && user != NULL, "GetDefault hr %#lx\n", hr);

    hr = IUser_QueryInterface(user, &iid_reference_tracker, (void **)&unk);
    ok(hr == E_NOINTERFACE && unk == NULL, "User IReferenceTracker hr %#lx\n", hr);

    hr = IUser_get_NonRoamableId(user, &sid);
    ok(hr == S_OK && sid != NULL, "get_NonRoamableId hr %#lx\n", hr);
    ok(WindowsGetStringLen(sid) > 0, "NonRoamableId should be non-empty\n");

    hr = IUser_get_Type(user, &utype);
    ok(hr == S_OK && utype == UserType_LocalUser, "get_Type hr %#lx, type %d\n", hr, utype);

    hr = IUser_get_AuthenticationStatus(user, &ustatus);
    ok(hr == S_OK && ustatus == UserAuthenticationStatus_LocallyAuthenticated,
       "get_AuthenticationStatus hr %#lx, status %d\n", hr, ustatus);

    hr = IUserStatics_GetFromId(statics, sid, &from_id);
    ok(hr == S_OK && from_id != NULL, "GetFromId hr %#lx\n", hr);
    if (from_id) IUser_Release(from_id);
    WindowsDeleteString(sid);

    WindowsCreateString(L"S-1-0-0-invalid", 15, &bad_id);
    hr = IUserStatics_GetFromId(statics, bad_id, &from_id);
    ok(hr == E_INVALIDARG && from_id == NULL, "GetFromId(bad) hr %#lx\n", hr);
    WindowsDeleteString(bad_id);

    /* GetPropertyAsync(ProviderName) -> "Local" */
    WindowsCreateString(L"ProviderName", 12, &prop_key);
    hr = IUser_GetPropertyAsync(user, prop_key, &op_prop);
    WindowsDeleteString(prop_key);
    ok(hr == S_OK && op_prop != NULL, "GetPropertyAsync hr %#lx\n", hr);
    hr = IAsyncOperation_IInspectable_GetResults(op_prop, &boxed);
    ok(hr == S_OK && boxed != NULL, "GetPropertyAsync GetResults hr %#lx\n", hr);
    hr = IInspectable_QueryInterface(boxed, &IID_IPropertyValue, (void **)&pv);
    ok(hr == S_OK && pv != NULL, "QI IPropertyValue hr %#lx\n", hr);
    hr = IPropertyValue_GetString(pv, &prop_str);
    ok(hr == S_OK, "GetString hr %#lx\n", hr);
    check_hstring_eq(prop_str, L"Local", "ProviderName value");
    WindowsDeleteString(prop_str);
    IPropertyValue_Release(pv);
    IInspectable_Release(boxed);
    IAsyncOperation_IInspectable_Release(op_prop);

    /* GetPictureAsync -> NULL */
    hr = IUser_GetPictureAsync(user, UserPictureSize_Size64x64, &op_pic);
    ok(hr == S_OK && op_pic != NULL, "GetPictureAsync hr %#lx\n", hr);
    hr = IAsyncOperation_IRandomAccessStreamReference_GetResults(op_pic, &pic);
    ok(hr == S_OK && pic == NULL, "GetPictureAsync GetResults hr %#lx, pic %p\n", hr, pic);
    IAsyncOperation_IRandomAccessStreamReference_Release(op_pic);

    /* FindAllAsync */
    hr = IUserStatics_FindAllAsync(statics, &op_find);
    ok(hr == S_OK && op_find != NULL, "FindAllAsync hr %#lx\n", hr);
    hr = IAsyncOperation_IVectorView_User_GetResults(op_find, &users);
    ok(hr == S_OK && users != NULL, "FindAllAsync GetResults hr %#lx\n", hr);
    hr = IVectorView_User_get_Size(users, &count);
    ok(hr == S_OK && count == 1, "FindAllAsync size %u\n", count);
    IVectorView_User_Release(users);
    IAsyncOperation_IVectorView_User_Release(op_find);

    /* IUser2 / IUser3 / IUser4 */
    hr = IUser_QueryInterface(user, &IID_IUser2, (void **)&user2);
    ok(hr == S_OK && user2 != NULL, "QI IUser2 hr %#lx\n", hr);
    hr = IUser2_CheckUserAgeConsentGroupAsync(user2, UserAgeConsentGroup_Adult, &op_consent);
    ok(hr == S_OK && op_consent != NULL, "CheckUserAgeConsentGroupAsync hr %#lx\n", hr);
    hr = IAsyncOperation_UserAgeConsentResult_GetResults(op_consent, &consent);
    ok(hr == S_OK && consent == UserAgeConsentResult_NotEnforced, "consent %d\n", consent);
    IAsyncOperation_UserAgeConsentResult_Release(op_consent);
    IUser2_Release(user2);

    hr = IUser_QueryInterface(user, &IID_IUser3, (void **)&user3);
    ok(hr == S_OK && user3 != NULL, "QI IUser3 hr %#lx\n", hr);
    hr = IUser3_GetUserAgeRangeAsync(user3, &op_range);
    ok(hr == S_OK && op_range != NULL, "GetUserAgeRangeAsync hr %#lx\n", hr);
    hr = IAsyncOperation_UserAgeRange_GetResults(op_range, &range);
    ok(hr == S_OK && range != NULL, "GetUserAgeRangeAsync GetResults hr %#lx\n", hr);
    ok(IUserAgeRange_get_Lower(range, &lower) == S_OK && lower >= 18, "lower %d\n", lower);
    ok(IUserAgeRange_get_Upper(range, &upper) == S_OK && upper >= lower, "upper %d\n", upper);
    IUserAgeRange_Release(range);
    IAsyncOperation_UserAgeRange_Release(op_range);

    hr = IUser3_GetAgeVerificationStatusAsync(user3, &op_verify);
    ok(hr == S_OK && op_verify != NULL, "GetAgeVerificationStatusAsync hr %#lx\n", hr);
    hr = IAsyncOperation_UserAgeVerificationStatus_GetResults(op_verify, &verify);
    ok(hr == S_OK && verify == UserAgeVerificationStatus_NotApplicable, "verify %d\n", verify);
    IAsyncOperation_UserAgeVerificationStatus_Release(op_verify);
    IUser3_Release(user3);

    hr = IUser_QueryInterface(user, &IID_IUser4, (void **)&user4);
    ok(hr == S_OK && user4 != NULL, "QI IUser4 hr %#lx\n", hr);
    hr = IUser4_CheckAgeStatusAsync(user4, UserAgeConsentGroup_Adult, &op_consent);
    ok(hr == S_OK && op_consent != NULL, "CheckAgeStatusAsync hr %#lx\n", hr);
    IAsyncOperation_UserAgeConsentResult_Release(op_consent);
    IUser4_Release(user4);

    /* UserWatcher */
    hr = IUserStatics_CreateWatcher(statics, &watcher);
    ok(hr == S_OK && watcher != NULL, "CreateWatcher hr %#lx\n", hr);
    hr = IUserWatcher_get_Status(watcher, &wstatus);
    ok(hr == S_OK && wstatus == UserWatcherStatus_Created, "initial status %d\n", wstatus);

    memset(&added_h, 0, sizeof(added_h));
    added_h.ITypedEventHandler_iface.lpVtbl = &test_added_vtbl;
    added_h.ref = 1;
    memset(&enum_h, 0, sizeof(enum_h));
    enum_h.ITypedEventHandler_iface.lpVtbl = &test_wi_vtbl;
    enum_h.ref = 1;
    memset(&stop_h, 0, sizeof(stop_h));
    stop_h.ITypedEventHandler_iface.lpVtbl = &test_wi_vtbl;
    stop_h.ref = 1;

    ok(IUserWatcher_add_Added(watcher, &added_h.ITypedEventHandler_iface, &tok_added) == S_OK, "add_Added\n");
    ok(IUserWatcher_add_EnumerationCompleted(watcher, &enum_h.ITypedEventHandler_iface, &tok_enum) == S_OK, "add_Enum\n");
    ok(IUserWatcher_add_Stopped(watcher, &stop_h.ITypedEventHandler_iface, &tok_stop) == S_OK, "add_Stopped\n");

    hr = IUserWatcher_Start(watcher);
    ok(hr == S_OK, "Start hr %#lx\n", hr);
    ok(added_h.count == 1 && added_h.got_user && added_h.got_kinds, "Added callback count %ld\n", added_h.count);
    ok(enum_h.count == 1, "EnumerationCompleted count %ld\n", enum_h.count);
    hr = IUserWatcher_get_Status(watcher, &wstatus);
    ok(hr == S_OK && wstatus == UserWatcherStatus_EnumerationCompleted, "status after Start %d\n", wstatus);

    hr = IUserWatcher_Stop(watcher);
    ok(hr == S_OK, "Stop hr %#lx\n", hr);
    ok(stop_h.count == 1, "Stopped count %ld\n", stop_h.count);
    hr = IUserWatcher_get_Status(watcher, &wstatus);
    ok(hr == S_OK && wstatus == UserWatcherStatus_Stopped, "status after Stop %d\n", wstatus);

    IUserWatcher_remove_Added(watcher, tok_added);
    IUserWatcher_remove_EnumerationCompleted(watcher, tok_enum);
    IUserWatcher_remove_Stopped(watcher, tok_stop);
    IUserWatcher_Release(watcher);

    IUser_Release(user);
    IUserStatics2_Release(statics2);
    IUserStatics_Release(statics);
    IActivationFactory_Release(factory);
}

static void test_user_picker(void)
{
    static const WCHAR class_name[] = L"Windows.System.UserPicker";
    IActivationFactory *factory = NULL;
    IUserPickerStatics *statics = NULL;
    IInspectable *inst = NULL;
    IUserPicker *picker = NULL;
    IUnknown *init_win = NULL, *unk = NULL;
    IAsyncOperation_User *op = NULL;
    IUser *picked = NULL;
    HSTRING cls = NULL;
    boolean supported = TRUE, allow_guest = FALSE;
    HRESULT hr;

    hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &cls);
    ok(hr == S_OK, "WindowsCreateString hr %#lx\n", hr);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(cls);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("Windows.System.UserPicker not registered, skipping.\n");
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &IID_IUserPickerStatics, (void **)&statics);
    ok(hr == S_OK && statics != NULL, "QI IUserPickerStatics hr %#lx\n", hr);
    hr = IUserPickerStatics_IsSupported(statics, &supported);
    ok(hr == S_OK && supported == FALSE, "IsSupported hr %#lx, supported %d\n", hr, supported);

    hr = IActivationFactory_ActivateInstance(factory, &inst);
    ok(hr == S_OK && inst != NULL, "ActivateInstance hr %#lx\n", hr);

    hr = IInspectable_QueryInterface(inst, &iid_reference_tracker, (void **)&unk);
    ok(hr == E_NOINTERFACE && unk == NULL, "UserPicker IReferenceTracker hr %#lx\n", hr);

    hr = IInspectable_QueryInterface(inst, &iid_init_with_window, (void **)&init_win);
    ok(hr == S_OK && init_win != NULL, "UserPicker IInitializeWithWindow hr %#lx\n", hr);
    if (init_win) IUnknown_Release(init_win);

    hr = IInspectable_QueryInterface(inst, &IID_IUserPicker, (void **)&picker);
    ok(hr == S_OK && picker != NULL, "QI IUserPicker hr %#lx\n", hr);

    ok(IUserPicker_put_AllowGuestAccounts(picker, TRUE) == S_OK, "put_AllowGuestAccounts\n");
    ok(IUserPicker_get_AllowGuestAccounts(picker, &allow_guest) == S_OK && allow_guest == TRUE,
       "get_AllowGuestAccounts %d\n", allow_guest);

    hr = IUserPicker_PickSingleUserAsync(picker, &op);
    ok(hr == S_OK && op != NULL, "PickSingleUserAsync hr %#lx\n", hr);
    hr = IAsyncOperation_User_GetResults(op, &picked);
    ok(hr == S_OK && picked != NULL, "PickSingleUserAsync GetResults hr %#lx\n", hr);
    if (picked) IUser_Release(picked);
    IAsyncOperation_User_Release(op);

    IUserPicker_Release(picker);
    IInspectable_Release(inst);
    IUserPickerStatics_Release(statics);
    IActivationFactory_Release(factory);
}

static void test_user_client_security(void)
{
    static const WCHAR class_name[] = L"Windows.System.User";
    IActivationFactory *factory = NULL;
    HSTRING cls = NULL;
    DWORD authn_svc = 0, authz_svc = 0, authn_level = 0, imp_level = 0, caps = 0;
    OLECHAR *principal = NULL;
    RPC_AUTH_IDENTITY_HANDLE auth_info = NULL;
    HRESULT hr;

    hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &cls);
    ok(hr == S_OK, "WindowsCreateString hr %#lx\n", hr);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(cls);
    ok(hr == S_OK && factory != NULL, "RoGetActivationFactory hr %#lx\n", hr);
    if (FAILED(hr) || !factory) return;

    hr = CoQueryProxyBlanket((IUnknown *)factory, &authn_svc, &authz_svc, &principal,
                             &authn_level, &imp_level, &auth_info, &caps);
    ok(hr == S_OK, "CoQueryProxyBlanket failed: %#lx\n", hr);
    if (principal) CoTaskMemFree(principal);

    hr = CoSetProxyBlanket((IUnknown *)factory, authn_svc, authz_svc, COLE_DEFAULT_PRINCIPAL,
                           authn_level, RPC_C_IMP_LEVEL_IMPERSONATE, auth_info, EOAC_DYNAMIC_CLOAKING);
    ok(hr == S_OK, "CoSetProxyBlanket failed: %#lx\n", hr);

    IActivationFactory_Release(factory);
}

START_TEST(usermgrproxy)
{
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize hr %#lx\n", hr);

    test_known_user_properties();
    test_user_and_watcher();
    test_user_client_security();
    test_user_picker();

    RoUninitialize();
}
