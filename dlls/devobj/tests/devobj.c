/*
 * Device Object API (devobj.dll) conformance tests
 *
 * Copyright (C) 2026 Wine Project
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
#include <stddef.h>

#define INITGUID
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "guiddef.h"
#include "devguid.h"
#include "devpropdef.h"
#include "devpkey.h"
#include "cfgmgr32.h"
#include "devobj.h"
#include "wine/test.h"

static const GUID zero_guid;
static const GUID TEST_CLASS_GUID  = { 0xd0d1d2d3, 0x1111, 0x2222, { 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0x01 } };
static const GUID TEST_CLASS_GUID2 = { 0xd0d1d2d3, 0x1111, 0x2222, { 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0x02 } };
static const GUID TEST_IFACE_GUID1 = { 0xe0e1e2e3, 0x1111, 0x2222, { 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0x11 } };
static const GUID TEST_IFACE_GUID2 = { 0xe0e1e2e3, 0x1111, 0x2222, { 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0x12 } };
static const GUID TEST_MISSING_GUID = { 0xf0f1f2f3, 0xdead, 0xbeef, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 } };
static const DEVPROPKEY TEST_PROP_KEY = { { 0xc0c1c2c3, 0x2222, 0x3333, { 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0x01 } }, 7 };

/* 1. Struct ABI & Packing */
static void test_struct_layouts(void)
{
#ifdef _WIN64
    C_ASSERT( sizeof(DO_DEVINFO_DATA) == 0x30 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, cbSize) == 0x00 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, ClassGuid) == 0x04 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, DevInst) == 0x14 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, Flags) == 0x18 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, Reserved) == 0x20 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, Context) == 0x28 );

    C_ASSERT( sizeof(DO_DEVICE_INFO_DETAIL_DATA) == 0x10 );
    C_ASSERT( offsetof(DO_DEVICE_INFO_DETAIL_DATA, Context) == 0x08 );

    C_ASSERT( sizeof(DO_DEVINFO_LIST_DETAIL_DATA) == 0x230 );
    C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, ClassGuid) == 0x04 );
    C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineHandle) == 0x18 );
    C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineName) == 0x20 );

    C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DATA) == 0x20 );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, InterfaceClassGuid) == 0x04 );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, Flags) == 0x14 );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, Reserved) == 0x18 );

    C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DETAIL_DATA) == 0x08 );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DETAIL_DATA, DevicePath) == 0x04 );
#else
    C_ASSERT( sizeof(DO_DEVINFO_DATA) == 0x24 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, cbSize) == 0x00 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, ClassGuid) == 0x04 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, DevInst) == 0x14 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, Flags) == 0x18 );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, Reserved) == 0x1c );
    C_ASSERT( offsetof(DO_DEVINFO_DATA, Context) == 0x20 );

    C_ASSERT( sizeof(DO_DEVICE_INFO_DETAIL_DATA) == 0x08 );
    C_ASSERT( offsetof(DO_DEVICE_INFO_DETAIL_DATA, Context) == 0x04 );

    C_ASSERT( sizeof(DO_DEVINFO_LIST_DETAIL_DATA) == 0x226 );
    C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, ClassGuid) == 0x04 );
    C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineHandle) == 0x14 );
    C_ASSERT( offsetof(DO_DEVINFO_LIST_DETAIL_DATA, RemoteMachineName) == 0x18 );

    C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DATA) == 0x1c );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, InterfaceClassGuid) == 0x04 );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, Flags) == 0x14 );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DATA, Reserved) == 0x18 );

    C_ASSERT( sizeof(DO_DEVICE_INTERFACE_DETAIL_DATA) == 0x06 );
    C_ASSERT( offsetof(DO_DEVICE_INTERFACE_DETAIL_DATA, DevicePath) == 0x04 );
#endif
    C_ASSERT( sizeof(DO_CHANGE_STATE_PARAMS) == 0x0c );
    ok( offsetof(DO_DEVICE_INTERFACE_DETAIL_DATA, DevicePath) == 4, "unexpected offset\n" );
}

/* 2. Handle & List Lifecycle */
static void test_list_lifecycle(void)
{
    WCHAR comp_name[MAX_COMPUTERNAME_LENGTH + 4];
    WCHAR unc_name[MAX_COMPUTERNAME_LENGTH + 8];
    DWORD comp_len = ARRAY_SIZE(comp_name);
    DO_DEVINFO_LIST_DETAIL_DATA detail;
    HDEVINFO list;
    GUID guid;
    BOOL ret;

    SetLastError( 0xdeadbeef );
    list = DevObjCreateDeviceInfoList( NULL, NULL, NULL, NULL, (void *)1 );
    ok( list == INVALID_HANDLE_VALUE, "expected INVALID_HANDLE_VALUE\n" );
    ok( GetLastError() == ERROR_INVALID_PARAMETER, "got %#lx\n", GetLastError() );

    /* Invalid machine name */
    list = DevObjCreateDeviceInfoList( NULL, L"\\SINGLE_SLASH", NULL, NULL, NULL );
    ok( list == INVALID_HANDLE_VALUE, "expected INVALID_HANDLE_VALUE\n" );
    ok( GetLastError() == ERROR_INVALID_MACHINENAME, "got %#lx\n", GetLastError() );

    /* Remote machine unsupported */
    list = DevObjCreateDeviceInfoList( NULL, L"\\\\NONEXISTENT_REMOTE_PC_XYZ", NULL, NULL, NULL );
    ok( list == INVALID_HANDLE_VALUE, "expected INVALID_HANDLE_VALUE\n" );
    ok( GetLastError() == ERROR_CALL_NOT_IMPLEMENTED, "got %#lx\n", GetLastError() );

    /* Local empty machine name */
    SetLastError( 0xdeadbeef );
    list = DevObjCreateDeviceInfoList( NULL, L"", NULL, NULL, NULL );
    ok( list != INVALID_HANDLE_VALUE, "got error %#lx\n", GetLastError() );
    ok( GetLastError() == ERROR_SUCCESS, "got %#lx\n", GetLastError() );

    detail.cbSize = sizeof(detail) - 1;
    ret = DevObjGetDeviceInfoListDetail( list, &detail );
    ok( !ret && GetLastError() == ERROR_INVALID_USER_BUFFER, "ret %d, err %#lx\n", ret, GetLastError() );

    memset( &detail, 0xaa, sizeof(detail) );
    detail.cbSize = sizeof(detail);
    SetLastError( 0xdeadbeef );
    ret = DevObjGetDeviceInfoListDetail( list, &detail );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( IsEqualGUID( &detail.ClassGuid, &zero_guid ), "expected GUID_NULL\n" );
    ok( detail.RemoteMachineHandle == NULL, "got %p\n", detail.RemoteMachineHandle );
    ok( detail.RemoteMachineName[0] == 0, "got %s\n", wine_dbgstr_w(detail.RemoteMachineName) );

    ret = DevObjGetDeviceInfoListClass( list, &guid );
    ok( !ret && GetLastError() == ERROR_NO_ASSOCIATED_CLASS, "ret %d, err %#lx\n", ret, GetLastError() );

    SetLastError( 0xdeadbeef );
    ret = DevObjDestroyDeviceInfoList( list );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Destroy invalid / already-destroyed handles */
    ret = DevObjDestroyDeviceInfoList( NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_HANDLE, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjDestroyDeviceInfoList( INVALID_HANDLE_VALUE );
    ok( !ret && GetLastError() == ERROR_INVALID_HANDLE, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjDestroyDeviceInfoList( list );
    ok( !ret && GetLastError() == ERROR_INVALID_HANDLE, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Class-associated list + local computer name */
    if (GetComputerNameExW( ComputerNamePhysicalNetBIOS, comp_name, &comp_len ))
    {
        swprintf( unc_name, ARRAY_SIZE(unc_name), L"\\\\%s", comp_name );
        list = DevObjCreateDeviceInfoList( &GUID_DEVCLASS_DISPLAY, unc_name, NULL, NULL, NULL );
        ok( list != INVALID_HANDLE_VALUE, "got error %#lx\n", GetLastError() );
        if (list != INVALID_HANDLE_VALUE)
        {
            memset( &guid, 0, sizeof(guid) );
            ret = DevObjGetDeviceInfoListClass( list, &guid );
            ok( ret && IsEqualGUID( &guid, &GUID_DEVCLASS_DISPLAY ), "ret %d, err %#lx\n", ret, GetLastError() );

            detail.cbSize = sizeof(detail);
            ret = DevObjGetDeviceInfoListDetail( list, &detail );
            ok( ret, "err %#lx\n", GetLastError() );
            ok( IsEqualGUID( &detail.ClassGuid, &GUID_DEVCLASS_DISPLAY ), "wrong class\n" );
            ok( detail.RemoteMachineHandle != NULL, "expected non-NULL handle\n" );
            ok( !wcsicmp( detail.RemoteMachineName, unc_name ), "got %s\n", wine_dbgstr_w(detail.RemoteMachineName) );
            DevObjDestroyDeviceInfoList( list );
        }
    }
}

/* 3. Callback & Element Detail + Recursive Destroy Lock Check */
struct cb_state
{
    DWORD delete_calls;
    DWORD update_calls;
    ULONG_PTR last_ctx;
    BOOL try_destroy_in_cb;
    DWORD destroy_err;
};

static DWORD CALLBACK test_list_cb( DWORD reason, HDEVINFO list, PDO_DEVINFO_DATA data, PVOID ctx )
{
    struct cb_state *st = ctx;

    st->last_ctx = data->Context;
    if (reason == DO_CALLBACK_REASON_DELETE)
    {
        st->delete_calls++;
        if (st->try_destroy_in_cb)
        {
            BOOL r = DevObjDestroyDeviceInfoList( list );
            ok( !r, "expected recursive destroy to fail\n" );
            st->destroy_err = GetLastError();
        }
        return ERROR_SUCCESS;
    }
    if (reason == DO_CALLBACK_REASON_UPDATE)
    {
        st->update_calls++;
        data->Context = 0x55aa1234;
        return ERROR_SUCCESS;
    }
    return ERROR_SUCCESS;
}

static void test_callback_and_detail(void)
{
    struct cb_state st = { 0 };
    HDEVINFO list;
    DO_DEVINFO_DATA dev;
    DO_DEVICE_INFO_DETAIL_DATA det;
    BOOL ret;

    list = DevObjCreateDeviceInfoList( NULL, NULL, test_list_cb, &st, NULL );
    ok( list != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );

    dev.cbSize = sizeof(dev);
    ret = DevObjOpenDeviceInfo( list, L"HTREE\\ROOT\\0", 0, NULL, &dev );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Detail cbSize checks */
    det.cbSize = 0;
    ret = DevObjSetDeviceInfoDetail( list, &dev, &det );
    ok( !ret && GetLastError() == ERROR_INVALID_USER_BUFFER, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjGetDeviceInfoDetail( list, &dev, &det );
    ok( !ret && GetLastError() == ERROR_INVALID_USER_BUFFER, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Detail round-trip */
    det.cbSize = sizeof(det);
    det.Context = 0x1234abcd;
    ret = DevObjSetDeviceInfoDetail( list, &dev, &det );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );

    det.Context = 0;
    ret = DevObjGetDeviceInfoDetail( list, &dev, &det );
    ok( ret && det.Context == 0x1234abcd, "ret %d, ctx %Ix, err %#lx\n", ret, det.Context, GetLastError() );

    /* LocateDevice invokes Reason == 2 and writes back Context */
    ret = DevObjLocateDevice( list, L"HTREE\\ROOT\\0", &dev, 0 );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( st.update_calls == 1, "got %lu\n", st.update_calls );
    ok( st.last_ctx == 0x1234abcd, "got %Ix\n", st.last_ctx );
    ok( dev.Context == 0x55aa1234, "got %Ix\n", dev.Context );

    det.cbSize = sizeof(det);
    det.Context = 0;
    ret = DevObjGetDeviceInfoDetail( list, &dev, &det );
    ok( ret && det.Context == 0x55aa1234, "got %Ix\n", det.Context );

    /* Recursive destroy inside Reason == 1 callback must fail with ERROR_DEVINFO_LIST_LOCKED */
    st.try_destroy_in_cb = TRUE;
    ret = DevObjDeleteDeviceInfo( list, &dev );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( st.delete_calls == 1, "got %lu\n", st.delete_calls );
    ok( st.destroy_err == ERROR_DEVINFO_LIST_LOCKED, "got %#lx\n", st.destroy_err );

    /* Destroy list with element still inside invokes Reason == 1 */
    st.try_destroy_in_cb = FALSE;
    dev.cbSize = sizeof(dev);
    ret = DevObjOpenDeviceInfo( list, L"HTREE\\ROOT\\0", 0, NULL, &dev );
    ok( ret, "err %#lx\n", GetLastError() );
    ret = DevObjDestroyDeviceInfoList( list );
    ok( ret, "err %#lx\n", GetLastError() );
    ok( st.delete_calls == 2, "got %lu\n", st.delete_calls );
}

/* 4. DevObjGetClassDevs & DevObjCreateClassDeviceInfoList */
static void test_class_devs(void)
{
    HDEVINFO list;
    DO_DEVINFO_DATA dev;
    DO_DEVICE_INTERFACE_DATA iface;
    GUID guid;
    DWORD count = 0;
    BOOL ret;

    list = DevObjCreateDeviceInfoList( &GUID_DEVCLASS_DISPLAY, NULL, NULL, NULL, NULL );
    ok( list != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );

    /* Validation checks */
    ret = DevObjGetClassDevs( list, &GUID_DEVCLASS_DISPLAY, NULL, 0, NULL, (void *)1 );
    ok( !ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetClassDevs( list, NULL, NULL, 0, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetClassDevs( list, &GUID_DEVCLASS_DISPLAY, NULL, DIGCF_DEFAULT, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_FLAGS, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetClassDevs( list, &GUID_DEVCLASS_DISPLAY, NULL, 0, L"\\\\LOCAL_MISMATCH", NULL );
    ok( !ret && GetLastError() == ERROR_BAD_ARGUMENTS, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetClassDevs( list, &GUID_DEVCLASS_HIDCLASS, NULL, 0, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_CLASS_MISMATCH, "ret %d, err %#lx\n", ret, GetLastError() );

    DevObjDestroyDeviceInfoList( list );

    /* Enumerate ALLCLASSES | PRESENT */
    list = DevObjCreateClassDeviceInfoList( NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT, NULL, NULL );
    ok( list != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );
    ret = DevObjGetDeviceInfoListClass( list, &guid );
    ok( !ret && GetLastError() == ERROR_NO_ASSOCIATED_CLASS, "ret %d, err %#lx\n", ret, GetLastError() );

    dev.cbSize = sizeof(dev);
    while (DevObjEnumDeviceInfo( list, count, &dev )) count++;
    ok( GetLastError() == ERROR_NO_MORE_ITEMS, "got %#lx\n", GetLastError() );
    ok( count > 0, "expected at least one present device\n" );

    /* Transactional rollback: failing DIGCF_DEFAULT | DIGCF_DEVICEINTERFACE must preserve prior devices */
    ret = DevObjGetClassDevs( list, &TEST_MISSING_GUID, NULL, DIGCF_DEVICEINTERFACE | DIGCF_DEFAULT, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_NO_DEFAULT_DEVICE_INTERFACE, "ret %d, err %#lx\n", ret, GetLastError() );

    dev.cbSize = sizeof(dev);
    ret = DevObjEnumDeviceInfo( list, count - 1, &dev );
    ok( ret, "expected prior elements preserved after rollback, err %#lx\n", GetLastError() );
    DevObjDestroyDeviceInfoList( list );

    /* Interface enumeration with DIGCF_ALLCLASSES | DIGCF_DEVICEINTERFACE */
    list = DevObjCreateClassDeviceInfoList( NULL, NULL, DIGCF_ALLCLASSES | DIGCF_DEVICEINTERFACE | DIGCF_PRESENT, NULL, NULL );
    ok( list != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );
    iface.cbSize = sizeof(iface);
    ret = DevObjEnumDeviceInterfaces( list, NULL, &TEST_MISSING_GUID, 0, &iface );
    ok( !ret && GetLastError() == ERROR_NO_MORE_ITEMS, "ret %d, err %#lx\n", ret, GetLastError() );
    DevObjDestroyDeviceInfoList( list );
}

/* 5-9. Comprehensive Device, Interface, Property, Class, RegKey, State, Delete & Uninstall Tests */
static DWORD CALLBACK dup_cmp_proc( HDEVINFO list, PDO_DEVINFO_DATA new_dev, PDO_DEVINFO_DATA existing, PVOID ctx )
{
    BOOL *called = ctx;
    *called = TRUE;
    return ERROR_DUPLICATE_FOUND;
}

static void test_device_interface_property_lifecycle(void)
{
    WCHAR test_dev_id[] = L"ROOT\\WINE_DO_TEST\\0000";
    WCHAR inst_id[MAX_DEVICE_ID_LEN], buf[256], class_guid_str[40];
    HDEVINFO list, class_list;
    DO_DEVINFO_DATA dev, dev2, dup_dev, out_dev;
    DO_DEVICE_INTERFACE_DATA iface1, iface2, alias_iface, enum_iface;
    BYTE detail_buf[512];
    DO_DEVICE_INTERFACE_DETAIL_DATA *if_det = (DO_DEVICE_INTERFACE_DETAIL_DATA *)detail_buf;
    DO_CHANGE_STATE_PARAMS cs;
    DEVPROPTYPE prop_type = 0;
    DEVPROPKEY keys[32];
    DWORD req = 0, reg_type = 0, val = 0x42424242, out_val = 0, flags = 0;
    BOOL exists = FALSE, dup_called = FALSE, need_reboot = FALSE, ret;
    HKEY hkey;
    GUID g;
    DEVINST tmp_dev;

    /* Clean up any leftover test class/device from an aborted run */
    if (CM_Locate_DevNodeW( &tmp_dev, test_dev_id, CM_LOCATE_DEVNODE_PHANTOM ) == CR_SUCCESS)
        CM_Uninstall_DevNode( tmp_dev, 0 );

    list = DevObjCreateDeviceInfoList( NULL, NULL, NULL, NULL, NULL );
    ok( list != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );

    /* CreateDeviceInfo invalid flags & cbSize */
    dev.cbSize = sizeof(dev);
    ret = DevObjCreateDeviceInfo( list, L"ROOT\\WINE_DO_TEST\\0000", &TEST_CLASS_GUID, L"DevObj Test", 2, &dev );
    ok( !ret && GetLastError() == ERROR_INVALID_FLAGS, "ret %d, err %#lx\n", ret, GetLastError() );

    dev.cbSize = sizeof(dev) - 4;
    ret = DevObjCreateDeviceInfo( list, L"ROOT\\WINE_DO_TEST\\0000", &TEST_CLASS_GUID, L"DevObj Test", 0, &dev );
    ok( !ret && GetLastError() == ERROR_INVALID_USER_BUFFER, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Create phantom device with DICD_GENERATE_ID -> auto-uninstalled on DevObjDeleteDeviceInfo! */
    dev2.cbSize = sizeof(dev2);
    ret = DevObjCreateDeviceInfo( list, L"WINE_DO_GEN", &TEST_CLASS_GUID, L"Generated Phantom", DICD_GENERATE_ID, &dev2 );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( (dev2.Flags & DODF_PHANTOM) && !(dev2.Flags & DODF_REGISTERED), "got flags %#lx\n", dev2.Flags );
    req = 0;
    ret = DevObjGetDeviceInstanceId( list, &dev2, NULL, 0, &req );
    ok( !ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER && req > 1, "ret %d, req %lu, err %#lx\n", ret, req, GetLastError() );
    ret = DevObjGetDeviceInstanceId( list, &dev2, inst_id, ARRAY_SIZE(inst_id), &req );
    ok( ret && req == wcslen( inst_id ) + 1, "ret %d, req %lu, id %s\n", ret, req, wine_dbgstr_w(inst_id) );
    ret = DevObjDeleteDeviceInfo( list, &dev2 );
    ok( ret, "err %#lx\n", GetLastError() );
    /* Unregistered phantom must be uninstalled from PnP registry */
    ok( CM_Locate_DevNodeW( &tmp_dev, inst_id, CM_LOCATE_DEVNODE_PHANTOM ) == CR_NO_SUCH_DEVNODE,
        "expected phantom uninstalled\n" );

    /* Create explicit 3-segment phantom device */
    dev.cbSize = sizeof(dev);
    ret = DevObjCreateDeviceInfo( list, L"ROOT\\WINE_DO_TEST\\0000", &TEST_CLASS_GUID, L"DevObj Test Device", 0, &dev );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( (dev.Flags & DODF_PHANTOM) && !(dev.Flags & DODF_REGISTERED), "flags %#lx\n", dev.Flags );

    /* DIREG_DRV must fail on unregistered device with ERROR_DEVINFO_NOT_REGISTERED */
    hkey = DevObjCreateDevRegKey( list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DRV, &exists );
    ok( hkey == INVALID_HANDLE_VALUE && GetLastError() == ERROR_DEVINFO_NOT_REGISTERED, "hkey %p, err %#lx\n", hkey, GetLastError() );
    hkey = DevObjOpenDevRegKey( list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_READ );
    ok( hkey == INVALID_HANDLE_VALUE && GetLastError() == ERROR_DEVINFO_NOT_REGISTERED, "hkey %p, err %#lx\n", hkey, GetLastError() );

    /* RegisterDeviceInfo with SPRDI_FIND_DUPS returning ERROR_DUPLICATE_FOUND */
    dup_dev.cbSize = sizeof(dup_dev);
    ret = DevObjRegisterDeviceInfo( list, &dev, SPRDI_FIND_DUPS, dup_cmp_proc, &dup_called, &dup_dev );
    ok( !ret && GetLastError() == ERROR_DUPLICATE_FOUND, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( dup_called, "expected CompareProc called\n" );
    DevObjDeleteDeviceInfo( list, &dup_dev );

    /* Register device properly */
    ret = DevObjRegisterDeviceInfo( list, &dev, 0, NULL, NULL, NULL );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( !(dev.Flags & DODF_PHANTOM) && (dev.Flags & DODF_REGISTERED), "flags %#lx\n", dev.Flags );

    /* OpenDeviceInfo AlreadyExists TRUE vs FALSE & nonexistent */
    dev2.cbSize = sizeof(dev2);
    exists = FALSE;
    ret = DevObjOpenDeviceInfo( list, L"ROOT\\WINE_DO_TEST\\0000", DIOD_CANCEL_REMOVE, &exists, &dev2 );
    ok( ret && exists == TRUE, "ret %d, exists %d, err %#lx\n", ret, exists, GetLastError() );

    ret = DevObjOpenDeviceInfo( list, L"ROOT\\NO_SUCH_WINE_DO_DEV\\9999", 0, &exists, &dev2 );
    ok( !ret && GetLastError() == ERROR_NO_SUCH_DEVINST, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Unified vs legacy property missing error code distinction (ERROR_NOT_FOUND vs ERROR_INVALID_DATA) */
    ret = DevObjGetDeviceProperty( list, &dev, &TEST_PROP_KEY, &prop_type, (BYTE *)&out_val, sizeof(out_val), &req, 0 );
    ok( !ret && GetLastError() == ERROR_NOT_FOUND, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetDeviceRegistryProperty( list, &dev, SPDRP_FRIENDLYNAME, &reg_type, (BYTE *)buf, sizeof(buf), &req );
    ok( !ret && GetLastError() == ERROR_INVALID_DATA, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Invalid flags on unified property, bit 31 accepted */
    ret = DevObjGetDeviceProperty( list, &dev, &DEVPKEY_Device_DeviceDesc, &prop_type, (BYTE *)buf, sizeof(buf), &req, 1 );
    ok( !ret && GetLastError() == ERROR_INVALID_FLAGS, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetDeviceProperty( list, &dev, &DEVPKEY_Device_DeviceDesc, &prop_type, (BYTE *)buf, sizeof(buf), &req, 0x80000000 );
    ok( ret && prop_type == DEVPROP_TYPE_STRING && !wcscmp( buf, L"DevObj Test Device" ), "ret %d, err %#lx\n", ret, GetLastError() );

    /* Set / Get / Keys / Delete custom unified device property */
    ret = DevObjSetDeviceProperty( list, &dev, &TEST_PROP_KEY, DEVPROP_TYPE_UINT32, (const BYTE *)&val, sizeof(val), 0 );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );

    out_val = 0;
    ret = DevObjGetDeviceProperty( list, &dev, &TEST_PROP_KEY, &prop_type, (BYTE *)&out_val, sizeof(out_val), &req, 0 );
    ok( ret && prop_type == DEVPROP_TYPE_UINT32 && out_val == val && req == 4, "ret %d, val %#lx, err %#lx\n", ret, out_val, GetLastError() );

    req = 0;
    ret = DevObjGetDevicePropertyKeys( list, &dev, keys, ARRAY_SIZE(keys), &req, 0x80000000 );
    ok( ret && req >= 2, "ret %d, req %lu, err %#lx\n", ret, req, GetLastError() );

    ret = DevObjSetDeviceProperty( list, &dev, &TEST_PROP_KEY, DEVPROP_TYPE_EMPTY, NULL, 0, 0 );
    ok( ret, "err %#lx\n", GetLastError() );
    ret = DevObjGetDeviceProperty( list, &dev, &TEST_PROP_KEY, &prop_type, (BYTE *)&out_val, sizeof(out_val), &req, 0 );
    ok( !ret && GetLastError() == ERROR_NOT_FOUND, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Legacy registry property: SPDRP_CLASS rejected, SPDRP_CLASSGUID updates DO_DEVINFO_DATA.ClassGuid */
    ret = DevObjSetDeviceRegistryProperty( list, &dev, SPDRP_CLASS, (const BYTE *)L"Foo", sizeof(L"Foo") );
    ok( !ret && GetLastError() == ERROR_INVALID_REG_PROPERTY, "ret %d, err %#lx\n", ret, GetLastError() );

    swprintf( class_guid_str, ARRAY_SIZE(class_guid_str), L"{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
              TEST_CLASS_GUID2.Data1, TEST_CLASS_GUID2.Data2, TEST_CLASS_GUID2.Data3,
              TEST_CLASS_GUID2.Data4[0], TEST_CLASS_GUID2.Data4[1], TEST_CLASS_GUID2.Data4[2], TEST_CLASS_GUID2.Data4[3],
              TEST_CLASS_GUID2.Data4[4], TEST_CLASS_GUID2.Data4[5], TEST_CLASS_GUID2.Data4[6], TEST_CLASS_GUID2.Data4[7] );
    ret = DevObjSetDeviceRegistryProperty( list, &dev, SPDRP_CLASSGUID, (const BYTE *)class_guid_str, (wcslen( class_guid_str ) + 1) * sizeof(WCHAR) );
    ok( ret && IsEqualGUID( &dev.ClassGuid, &TEST_CLASS_GUID2 ), "ret %d, err %#lx\n", ret, GetLastError() );

    /* Class-bound list rejects SPDRP_CLASSGUID change with ERROR_CLASS_MISMATCH */
    class_list = DevObjCreateDeviceInfoList( &TEST_CLASS_GUID2, NULL, NULL, NULL, NULL );
    ok( class_list != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );
    dev2.cbSize = sizeof(dev2);
    ret = DevObjOpenDeviceInfo( class_list, L"ROOT\\WINE_DO_TEST\\0000", 0, NULL, &dev2 );
    ok( ret, "err %#lx\n", GetLastError() );
    swprintf( class_guid_str, ARRAY_SIZE(class_guid_str), L"{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
              TEST_CLASS_GUID.Data1, TEST_CLASS_GUID.Data2, TEST_CLASS_GUID.Data3,
              TEST_CLASS_GUID.Data4[0], TEST_CLASS_GUID.Data4[1], TEST_CLASS_GUID.Data4[2], TEST_CLASS_GUID.Data4[3],
              TEST_CLASS_GUID.Data4[4], TEST_CLASS_GUID.Data4[5], TEST_CLASS_GUID.Data4[6], TEST_CLASS_GUID.Data4[7] );
    ret = DevObjSetDeviceRegistryProperty( class_list, &dev2, SPDRP_CLASSGUID, (const BYTE *)class_guid_str, (wcslen( class_guid_str ) + 1) * sizeof(WCHAR) );
    ok( !ret && GetLastError() == ERROR_CLASS_MISMATCH, "ret %d, err %#lx\n", ret, GetLastError() );
    DevObjDestroyDeviceInfoList( class_list );

    /* DevRegKey create / open / delete */
    exists = TRUE;
    hkey = DevObjCreateDevRegKey( list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, &exists );
    ok( hkey != INVALID_HANDLE_VALUE && exists == FALSE, "hkey %p, exists %d, err %#lx\n", hkey, exists, GetLastError() );
    RegCloseKey( hkey );
    hkey = DevObjCreateDevRegKey( list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, &exists );
    ok( hkey != INVALID_HANDLE_VALUE && exists == TRUE, "hkey %p, exists %d, err %#lx\n", hkey, exists, GetLastError() );
    RegCloseKey( hkey );
    hkey = DevObjOpenDevRegKey( list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ );
    ok( hkey != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );
    RegCloseKey( hkey );
    ret = DevObjDeleteDevRegKey( list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    hkey = DevObjOpenDevRegKey( list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ );
    ok( hkey == INVALID_HANDLE_VALUE, "expected missing after delete\n" );

    /* Device Interfaces: Create, Enum, Detail, Alias, Property, Default, RegKey, Remove, DeleteData */
    iface1.cbSize = sizeof(iface1);
    ret = DevObjCreateDeviceInterface( list, &dev, &TEST_IFACE_GUID1, L"RefA", 0, &iface1 );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );

    iface2.cbSize = sizeof(iface2);
    ret = DevObjCreateDeviceInterface( list, &dev, &TEST_IFACE_GUID2, L"RefA", 0, &iface2 );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );

    enum_iface.cbSize = sizeof(enum_iface);
    ret = DevObjEnumDeviceInterfaces( list, &dev, &TEST_IFACE_GUID1, 0, &enum_iface );
    ok( ret && IsEqualGUID( &enum_iface.InterfaceClassGuid, &TEST_IFACE_GUID1 ), "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjEnumDeviceInterfaces( list, &dev, &TEST_IFACE_GUID1, 1, &enum_iface );
    ok( !ret && GetLastError() == ERROR_NO_MORE_ITEMS, "ret %d, err %#lx\n", ret, GetLastError() );

    /* Detail validation: DetailData == NULL && Size != 0 -> 0x6f8; Size < 6 -> 0x6f8; DeviceInfoData populated even on INSUFFICIENT_BUFFER */
    memset( &out_dev, 0, sizeof(out_dev) );
    out_dev.cbSize = sizeof(out_dev);
    ret = DevObjGetDeviceInterfaceDetail( list, &iface1, NULL, 4, &req, &out_dev );
    ok( !ret && GetLastError() == ERROR_INVALID_USER_BUFFER, "ret %d, err %#lx\n", ret, GetLastError() );

    memset( &out_dev, 0, sizeof(out_dev) );
    out_dev.cbSize = sizeof(out_dev);
    req = 0;
    ret = DevObjGetDeviceInterfaceDetail( list, &iface1, NULL, 0, &req, &out_dev );
    ok( !ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( out_dev.DevInst == dev.DevInst, "expected DeviceInfoData populated on INSUFFICIENT_BUFFER\n" );

    if_det->cbSize = sizeof(*if_det);
    ret = DevObjGetDeviceInterfaceDetail( list, &iface1, if_det, 4, &req, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_USER_BUFFER, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetDeviceInterfaceDetail( list, &iface1, if_det, sizeof(detail_buf), &req, NULL );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( req == wcslen( if_det->DevicePath ) * sizeof(WCHAR) + 6, "got req %lu for len %u\n", req, (unsigned)wcslen( if_det->DevicePath ) );

    /* OpenDeviceInterface with and without DIODI_NO_ADD */
    enum_iface.cbSize = sizeof(enum_iface);
    ret = DevObjOpenDeviceInterface( list, if_det->DevicePath, DIODI_NO_ADD, &enum_iface );
    ok( ret, "err %#lx\n", GetLastError() );

    class_list = DevObjCreateDeviceInfoList( NULL, NULL, NULL, NULL, NULL );
    ret = DevObjOpenDeviceInterface( class_list, if_det->DevicePath, DIODI_NO_ADD, &enum_iface );
    ok( !ret && GetLastError() == ERROR_NO_SUCH_DEVICE_INTERFACE, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjOpenDeviceInterface( class_list, if_det->DevicePath, 0, &enum_iface );
    ok( ret, "err %#lx\n", GetLastError() );
    DevObjDestroyDeviceInfoList( class_list );

    /* Interface Alias */
    alias_iface.cbSize = sizeof(alias_iface);
    ret = DevObjGetDeviceInterfaceAlias( list, &iface1, &TEST_IFACE_GUID2, &alias_iface );
    ok( ret && IsEqualGUID( &alias_iface.InterfaceClassGuid, &TEST_IFACE_GUID2 ), "ret %d, err %#lx\n", ret, GetLastError() );

    /* Interface properties */
    ret = DevObjSetDeviceInterfaceProperty( list, &iface1, &TEST_PROP_KEY, DEVPROP_TYPE_UINT32, (const BYTE *)&val, sizeof(val), 0 );
    ok( ret, "err %#lx\n", GetLastError() );
    out_val = 0;
    ret = DevObjGetDeviceInterfaceProperty( list, &iface1, &TEST_PROP_KEY, &prop_type, (BYTE *)&out_val, sizeof(out_val), &req, 0 );
    ok( ret && out_val == val, "ret %d, val %#lx, err %#lx\n", ret, out_val, GetLastError() );
    req = 0;
    ret = DevObjGetDeviceInterfacePropertyKeys( list, &iface1, keys, ARRAY_SIZE(keys), &req, 0 );
    ok( ret && req >= 3, "ret %d, req %lu, err %#lx\n", ret, req, GetLastError() );

    /* SetDeviceInterfaceDefault clears DOINT_DEFAULT on previous default interface of same class */
    ret = DevObjSetDeviceInterfaceDefault( list, &iface1, 0, (void *)1 );
    ok( !ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjSetDeviceInterfaceDefault( list, &iface1, 1, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_FLAGS, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjSetDeviceInterfaceDefault( list, &iface1, 0, NULL );
    ok( ret && (iface1.Flags & DOINT_DEFAULT), "ret %d, flags %#lx, err %#lx\n", ret, iface1.Flags, GetLastError() );

    {
        DO_DEVICE_INTERFACE_DATA iface1b, check_if;
        iface1b.cbSize = sizeof(iface1b);
        ret = DevObjCreateDeviceInterface( list, &dev, &TEST_IFACE_GUID1, L"RefB", 0, &iface1b );
        ok( ret, "err %#lx\n", GetLastError() );
        ret = DevObjSetDeviceInterfaceDefault( list, &iface1b, 0, NULL );
        ok( ret && (iface1b.Flags & DOINT_DEFAULT), "ret %d, flags %#lx\n", ret, iface1b.Flags );
        check_if.cbSize = sizeof(check_if);
        ret = DevObjEnumDeviceInterfaces( list, &dev, &TEST_IFACE_GUID1, 0, &check_if );
        ok( ret && !(check_if.Flags & DOINT_DEFAULT), "expected DOINT_DEFAULT cleared on previous default, flags %#lx\n", check_if.Flags );
        DevObjRemoveDeviceInterface( list, &iface1b );
        DevObjDeleteDeviceInterfaceData( list, &iface1b );
    }

    /* Interface RegKey create / open / delete (3 params!) */
    exists = TRUE;
    hkey = DevObjCreateDeviceInterfaceRegKey( list, &iface1, 0, KEY_ALL_ACCESS, &exists );
    ok( hkey != INVALID_HANDLE_VALUE && exists == FALSE, "hkey %p, exists %d, err %#lx\n", hkey, exists, GetLastError() );
    RegCloseKey( hkey );
    hkey = DevObjOpenDeviceInterfaceRegKey( list, &iface1, 0, KEY_READ );
    ok( hkey != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );
    RegCloseKey( hkey );
    ret = DevObjDeleteDeviceInterfaceRegKey( list, &iface1, 0 );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );

    /* RemoveDeviceInterface marks DOINT_REMOVED -> OpenDeviceInterfaceRegKey fails with ERROR_DEVICE_INTERFACE_REMOVED */
    ret = DevObjRemoveDeviceInterface( list, &iface1 );
    ok( ret && (iface1.Flags & DOINT_REMOVED), "ret %d, flags %#lx, err %#lx\n", ret, iface1.Flags, GetLastError() );
    hkey = DevObjOpenDeviceInterfaceRegKey( list, &iface1, 0, KEY_READ );
    ok( hkey == INVALID_HANDLE_VALUE && GetLastError() == ERROR_DEVICE_INTERFACE_REMOVED, "hkey %p, err %#lx\n", hkey, GetLastError() );

    ret = DevObjDeleteDeviceInterfaceData( list, &iface1 );
    ok( ret, "err %#lx\n", GetLastError() );

    ret = DevObjDeleteAllInterfacesForDevice( list, &dev );
    ok( ret, "err %#lx\n", GetLastError() );

    /* Clean up synthetic interface class keys */
    g = TEST_IFACE_GUID1;
    CM_Delete_Class_Key( &g, CM_DELETE_CLASS_INTERFACE | CM_DELETE_CLASS_SUBKEYS );
    g = TEST_IFACE_GUID2;
    CM_Delete_Class_Key( &g, CM_DELETE_CLASS_INTERFACE | CM_DELETE_CLASS_SUBKEYS );

    /* DevObjChangeState & DevObjRestartDevices */
    cs.StateChange = 99;
    cs.Scope = DICS_FLAG_GLOBAL;
    cs.HwProfile = 0;
    ret = DevObjChangeState( list, &dev, &cs, 0 );
    ok( !ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret %d, err %#lx\n", ret, GetLastError() );

    cs.StateChange = DICS_DISABLE;
    cs.Scope = DICS_FLAG_GLOBAL;
    ret = DevObjChangeState( list, &dev, &cs, 0x80000000 );
    ok( ret, "err %#lx\n", GetLastError() );

    cs.StateChange = DICS_ENABLE;
    cs.Scope = DICS_FLAG_GLOBAL;
    ret = DevObjChangeState( list, &dev, &cs, 0 );
    ok( ret, "err %#lx\n", GetLastError() );

    cs.StateChange = DICS_DISABLE;
    cs.Scope = DICS_FLAG_CONFIGSPECIFIC;
    cs.HwProfile = 0;
    ret = DevObjChangeState( list, &dev, &cs, 0 );
    ok( ret, "err %#lx\n", GetLastError() );
    CM_Get_HW_Prof_FlagsW( test_dev_id, 0, &flags, 0 );
    ok( flags & CSCONFIGFLAG_DISABLED, "expected CSCONFIGFLAG_DISABLED, got %#lx\n", flags );

    cs.StateChange = DICS_ENABLE;
    ret = DevObjChangeState( list, &dev, &cs, 0 );
    ok( ret, "err %#lx\n", GetLastError() );
    DevObjDeleteDevRegKey( list, &dev, DICS_FLAG_CONFIGSPECIFIC, 0, DIREG_DEV );

    cs.StateChange = DICS_PROPCHANGE;
    cs.Scope = DICS_FLAG_GLOBAL;
    ret = DevObjChangeState( list, &dev, &cs, 0 );
    ok( ret, "err %#lx\n", GetLastError() );

    ret = DevObjRestartDevices( list, NULL, 0 );
    ok( !ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjRestartDevices( list, &dev, 0x80000000 );
    ok( ret, "err %#lx\n", GetLastError() );

    /* Root device cannot be deleted -> ERROR_NOT_DISABLEABLE */
    dev2.cbSize = sizeof(dev2);
    ret = DevObjOpenDeviceInfo( list, L"HTREE\\ROOT\\0", 0, NULL, &dev2 );
    ok( ret, "err %#lx\n", GetLastError() );
    ret = DevObjDeleteDevice( list, &dev2, 0, &need_reboot );
    ok( !ret && GetLastError() == ERROR_NOT_DISABLEABLE, "ret %d, err %#lx\n", ret, GetLastError() );

    /* UninstallDevice invalid flags -> ERROR_INVALID_FLAGS; valid uninstalls subtree and zeroes DevInst */
    ret = DevObjUninstallDevice( list, &dev, 1, &need_reboot );
    ok( !ret && GetLastError() == ERROR_INVALID_FLAGS, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjUninstallDevice( list, &dev, 0, &need_reboot );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( dev.DevInst == 0, "expected DevInst 0 after uninstall, got %#lx\n", dev.DevInst );
    ok( CM_Locate_DevNodeW( &tmp_dev, test_dev_id, CM_LOCATE_DEVNODE_PHANTOM ) == CR_NO_SUCH_DEVNODE,
        "expected device removed from registry\n" );

    DevObjDestroyDeviceInfoList( list );
}

static void test_class_apis(void)
{
    GUID guids[64], g;
    WCHAR buf[128];
    DEVPROPKEY keys[32];
    DEVPROPTYPE ptype = 0;
    DWORD req = 0, rtype = 0, val = 0x11223344, out_val = 0, count_all = 0, count_noinst = 0;
    HKEY hkey;
    BOOL ret;

    /* DevObjBuildClassInfoList */
    ret = DevObjBuildClassInfoList( 0, NULL, 0, &count_all, NULL, (void *)1 );
    ok( !ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjBuildClassInfoList( 0, NULL, 0, &count_all, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER && count_all > 0, "ret %d, count %lu, err %#lx\n", ret, count_all, GetLastError() );

    ret = DevObjBuildClassInfoList( DIBCI_NOINSTALLCLASS, NULL, 0, &count_noinst, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER && count_noinst < count_all,
        "expected HIDClass (NoInstallClass) filtered: all=%lu, noinst=%lu\n", count_all, count_noinst );

    /* DevObjClassGuidsFromName */
    ret = DevObjClassGuidsFromName( NULL, guids, ARRAY_SIZE(guids), &req, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret %d, err %#lx\n", ret, GetLastError() );

    req = 0;
    ret = DevObjClassGuidsFromName( L"display", guids, ARRAY_SIZE(guids), &req, NULL, NULL );
    ok( ret && req >= 1 && IsEqualGUID( &guids[0], &GUID_DEVCLASS_DISPLAY ), "ret %d, req %lu, err %#lx\n", ret, req, GetLastError() );

    /* DevObjClassNameFromGuid & DevObjGetClassDescription */
    req = 0;
    ret = DevObjClassNameFromGuid( &GUID_DEVCLASS_DISPLAY, buf, ARRAY_SIZE(buf), &req, NULL, NULL );
    ok( ret && !wcsicmp( buf, L"Display" ) && req == 8, "ret %d, buf %s, req %lu, err %#lx\n", ret, wine_dbgstr_w(buf), req, GetLastError() );

    req = 0;
    ret = DevObjGetClassDescription( &GUID_DEVCLASS_DISPLAY, buf, ARRAY_SIZE(buf), &req, NULL, NULL );
    ok( ret && req > 1 && req == wcslen( buf ) + 1, "ret %d, buf %s, req %lu, err %#lx\n", ret, wine_dbgstr_w(buf), req, GetLastError() );

    /* DevObjGetClassProperty flags strictly 1 or 2; missing class error differentiation */
    ret = DevObjGetClassProperty( &GUID_DEVCLASS_DISPLAY, &DEVPKEY_DeviceClass_ClassName, &ptype, (BYTE *)buf, sizeof(buf), &req, 0, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_FLAGS, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjGetClassProperty( &GUID_DEVCLASS_DISPLAY, &DEVPKEY_DeviceClass_ClassName, &ptype, (BYTE *)buf, sizeof(buf), &req, 3, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_FLAGS, "ret %d, err %#lx\n", ret, GetLastError() );

    ret = DevObjGetClassProperty( &TEST_MISSING_GUID, &DEVPKEY_DeviceClass_ClassName, &ptype, (BYTE *)buf, sizeof(buf), &req, DICLASSPROP_INSTALLER, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_CLASS, "ret %d, err %#lx\n", ret, GetLastError() );
    ret = DevObjGetClassProperty( &TEST_MISSING_GUID, &DEVPKEY_DeviceClass_ClassName, &ptype, (BYTE *)buf, sizeof(buf), &req, DICLASSPROP_INTERFACE, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_NO_SUCH_INTERFACE_CLASS, "ret %d, err %#lx\n", ret, GetLastError() );

    /* DevObjGetClassPropertyKeys & DevObjGetClassRegistryProperty */
    req = 0;
    ret = DevObjGetClassPropertyKeys( &GUID_DEVCLASS_DISPLAY, keys, ARRAY_SIZE(keys), &req, DICLASSPROP_INSTALLER, NULL, NULL );
    ok( ret && req >= 2, "ret %d, req %lu, err %#lx\n", ret, req, GetLastError() );

    ret = DevObjGetClassRegistryProperty( &GUID_DEVCLASS_DISPLAY, 0, &rtype, (BYTE *)&out_val, sizeof(out_val), &req, NULL, NULL );
    ok( !ret && GetLastError() == ERROR_INVALID_REG_PROPERTY, "ret %d, err %#lx\n", ret, GetLastError() );

    out_val = 0;
    ret = DevObjGetClassRegistryProperty( &GUID_DEVCLASS_DISPLAY, SPCRP_DEVTYPE, &rtype, (BYTE *)&out_val, sizeof(out_val), &req, NULL, NULL );
    ok( ret && rtype == REG_DWORD && out_val == 0x23, "ret %d, val %#lx, err %#lx\n", ret, out_val, GetLastError() );

    /* DevObjOpenClassRegKey */
    hkey = DevObjOpenClassRegKey( &GUID_DEVCLASS_DISPLAY, KEY_READ, 0, NULL, NULL );
    ok( hkey == INVALID_HANDLE_VALUE && GetLastError() == ERROR_INVALID_FLAGS, "hkey %p, err %#lx\n", hkey, GetLastError() );
    hkey = DevObjOpenClassRegKey( &TEST_MISSING_GUID, KEY_READ, DIOCR_INSTALLER, NULL, NULL );
    ok( hkey == INVALID_HANDLE_VALUE && GetLastError() == ERROR_INVALID_CLASS, "hkey %p, err %#lx\n", hkey, GetLastError() );
    hkey = DevObjOpenClassRegKey( &TEST_MISSING_GUID, KEY_READ, DIOCR_INTERFACE, NULL, NULL );
    ok( hkey == INVALID_HANDLE_VALUE && GetLastError() == ERROR_NO_SUCH_INTERFACE_CLASS, "hkey %p, err %#lx\n", hkey, GetLastError() );
    hkey = DevObjOpenClassRegKey( &GUID_DEVCLASS_DISPLAY, KEY_READ, DIOCR_INSTALLER, NULL, NULL );
    ok( hkey != INVALID_HANDLE_VALUE && GetLastError() == ERROR_SUCCESS, "hkey %p, err %#lx\n", hkey, GetLastError() );
    RegCloseKey( hkey );

    /* DevObjSetClassProperty & DevObjSetClassRegistryProperty on synthetic class + cleanup */
    g = TEST_CLASS_GUID;
    ok( CM_Open_Class_KeyW( &g, L"WineDevObjTestClass", KEY_ALL_ACCESS, RegDisposition_OpenAlways, &hkey, CM_OPEN_CLASS_KEY_INSTALLER ) == CR_SUCCESS,
        "failed to create test class\n" );
    RegCloseKey( hkey );

    ret = DevObjSetClassProperty( &TEST_CLASS_GUID, &TEST_PROP_KEY, DEVPROP_TYPE_UINT32, (const BYTE *)&val, sizeof(val), DICLASSPROP_INSTALLER, NULL, NULL );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    out_val = 0;
    ret = DevObjGetClassProperty( &TEST_CLASS_GUID, &TEST_PROP_KEY, &ptype, (BYTE *)&out_val, sizeof(out_val), &req, DICLASSPROP_INSTALLER, NULL, NULL );
    ok( ret && ptype == DEVPROP_TYPE_UINT32 && out_val == val, "ret %d, val %#lx, err %#lx\n", ret, out_val, GetLastError() );

    ret = DevObjSetClassRegistryProperty( &TEST_CLASS_GUID, SPCRP_DEVTYPE, (const BYTE *)&val, sizeof(val), NULL, NULL );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    out_val = 0;
    ret = DevObjGetClassRegistryProperty( &TEST_CLASS_GUID, SPCRP_DEVTYPE, &rtype, (BYTE *)&out_val, sizeof(out_val), &req, NULL, NULL );
    ok( ret && out_val == val, "ret %d, val %#lx, err %#lx\n", ret, out_val, GetLastError() );

    CM_Delete_Class_Key( &g, CM_DELETE_CLASS_SUBKEYS );
}

static void test_exports_and_ordinals(void)
{
    static const char * const export_names[52] =
    {
        "DevObjBuildClassInfoList",
        "DevObjChangeState",
        "DevObjClassGuidsFromName",
        "DevObjClassNameFromGuid",
        "DevObjCreateClassDeviceInfoList",
        "DevObjCreateDevRegKey",
        "DevObjCreateDeviceInfo",
        "DevObjCreateDeviceInfoList",
        "DevObjCreateDeviceInterface",
        "DevObjCreateDeviceInterfaceRegKey",
        "DevObjDeleteAllInterfacesForDevice",
        "DevObjDeleteDevRegKey",
        "DevObjDeleteDevice",
        "DevObjDeleteDeviceInfo",
        "DevObjDeleteDeviceInterfaceData",
        "DevObjDeleteDeviceInterfaceRegKey",
        "DevObjDestroyDeviceInfoList",
        "DevObjEnumDeviceInfo",
        "DevObjEnumDeviceInterfaces",
        "DevObjGetClassDescription",
        "DevObjGetClassDevs",
        "DevObjGetClassProperty",
        "DevObjGetClassPropertyKeys",
        "DevObjGetClassRegistryProperty",
        "DevObjGetDeviceInfoDetail",
        "DevObjGetDeviceInfoListClass",
        "DevObjGetDeviceInfoListDetail",
        "DevObjGetDeviceInstanceId",
        "DevObjGetDeviceInterfaceAlias",
        "DevObjGetDeviceInterfaceDetail",
        "DevObjGetDeviceInterfaceProperty",
        "DevObjGetDeviceInterfacePropertyKeys",
        "DevObjGetDeviceProperty",
        "DevObjGetDevicePropertyKeys",
        "DevObjGetDeviceRegistryProperty",
        "DevObjLocateDevice",
        "DevObjOpenClassRegKey",
        "DevObjOpenDevRegKey",
        "DevObjOpenDeviceInfo",
        "DevObjOpenDeviceInterface",
        "DevObjOpenDeviceInterfaceRegKey",
        "DevObjRegisterDeviceInfo",
        "DevObjRemoveDeviceInterface",
        "DevObjRestartDevices",
        "DevObjSetClassProperty",
        "DevObjSetClassRegistryProperty",
        "DevObjSetDeviceInfoDetail",
        "DevObjSetDeviceInterfaceDefault",
        "DevObjSetDeviceInterfaceProperty",
        "DevObjSetDeviceProperty",
        "DevObjSetDeviceRegistryProperty",
        "DevObjUninstallDevice",
    };
    HMODULE mod = GetModuleHandleW( L"devobj.dll" );
    DWORD i;

    ok( mod != NULL, "devobj.dll not loaded\n" );
    for (i = 0; i < ARRAY_SIZE(export_names); i++)
    {
        FARPROC by_name = GetProcAddress( mod, export_names[i] );
        FARPROC by_ord = GetProcAddress( mod, MAKEINTRESOURCEA(i + 1) );
        ok( by_name != NULL, "missing export %s\n", export_names[i] );
        ok( by_name == by_ord, "ordinal %lu mismatch for %s (%p != %p)\n",
            i + 1, export_names[i], by_ord, by_name );
    }
}

static void test_subtree_uninstall(void)
{
    WCHAR parent_id[] = L"ROOT\\WINE_DO_SUB_PARENT\\0000";
    WCHAR child_id[] = L"ROOT\\WINE_DO_SUB_CHILD\\0000";
    HDEVINFO list;
    DO_DEVINFO_DATA parent_dev;
    DEVINST child_inst = 0, tmp = 0;
    BOOL need_reboot = TRUE, ret;

    if (CM_Locate_DevNodeW( &tmp, child_id, CM_LOCATE_DEVNODE_PHANTOM ) == CR_SUCCESS)
        CM_Uninstall_DevNode( tmp, 0 );
    if (CM_Locate_DevNodeW( &tmp, parent_id, CM_LOCATE_DEVNODE_PHANTOM ) == CR_SUCCESS)
        CM_Uninstall_DevNode( tmp, 0 );

    list = DevObjCreateDeviceInfoList( NULL, NULL, NULL, NULL, NULL );
    ok( list != INVALID_HANDLE_VALUE, "err %#lx\n", GetLastError() );

    parent_dev.cbSize = sizeof(parent_dev);
    ret = DevObjCreateDeviceInfo( list, parent_id, &TEST_CLASS_GUID, L"Subtree Parent", 0, &parent_dev );
    ok( ret, "err %#lx\n", GetLastError() );
    ret = DevObjRegisterDeviceInfo( list, &parent_dev, 0, NULL, NULL, NULL );
    ok( ret, "err %#lx\n", GetLastError() );

    ok( CM_Create_DevNodeW( &child_inst, child_id, parent_dev.DevInst, CM_CREATE_DEVNODE_NORMAL ) == CR_SUCCESS,
        "failed to create child devnode\n" );

    ret = DevObjUninstallDevice( list, &parent_dev, 0, &need_reboot );
    ok( ret && GetLastError() == ERROR_SUCCESS, "ret %d, err %#lx\n", ret, GetLastError() );
    ok( parent_dev.DevInst == 0, "expected DevInst 0\n" );
    ok( CM_Locate_DevNodeW( &tmp, child_id, CM_LOCATE_DEVNODE_PHANTOM ) == CR_NO_SUCH_DEVNODE,
        "expected child uninstalled\n" );
    ok( CM_Locate_DevNodeW( &tmp, parent_id, CM_LOCATE_DEVNODE_PHANTOM ) == CR_NO_SUCH_DEVNODE,
        "expected parent uninstalled\n" );

    DevObjDestroyDeviceInfoList( list );
}

START_TEST(devobj)
{
    test_exports_and_ordinals();
    test_struct_layouts();
    test_list_lifecycle();
    test_callback_and_detail();
    test_class_devs();
    test_device_interface_property_lifecycle();
    test_subtree_uninstall();
    test_class_apis();
}
