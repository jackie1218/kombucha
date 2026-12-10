/*
 * Copyright 2018 Nikolay Sivov for CodeWeavers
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

#include <windows.h>
#include "initguid.h"
#include "objidl.h"
#include "objbase.h"
#include "shlwapi.h"
#include "shcore.h"
#include "winternl.h"
#include "appmodel.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#include "robuffer.h"

#include "wine/test.h"

static HRESULT (WINAPI *pSetCurrentProcessExplicitAppUserModelID)(const WCHAR *);
static HRESULT (WINAPI *pGetCurrentProcessExplicitAppUserModelID)(WCHAR **);
static HRESULT (WINAPI *pGetProcessReference)(IUnknown **);
static void (WINAPI *pSetProcessReference)(IUnknown *);
static HRESULT (WINAPI *pSHGetInstanceExplorer)(IUnknown **);
static int (WINAPI *pSHUnicodeToAnsi)(const WCHAR *, char *, int);
static int (WINAPI *pSHAnsiToUnicode)(const char *, WCHAR *, int);
static int (WINAPI *pSHAnsiToAnsi)(const char *, char *, int);
static int (WINAPI *pSHUnicodeToUnicode)(const WCHAR *, WCHAR *, int);
static HKEY (WINAPI *pSHRegDuplicateHKey)(HKEY);
static DWORD (WINAPI *pSHDeleteKeyA)(HKEY, const char *);
static DWORD (WINAPI *pSHGetValueA)(HKEY, const char *, const char *, DWORD *, void *, DWORD *);
static LSTATUS (WINAPI *pSHRegGetValueA)(HKEY, const char *, const char *, SRRF, DWORD *, void *, DWORD *);
static DWORD (WINAPI *pSHQueryValueExA)(HKEY, const char *, DWORD *, DWORD *, void *buff, DWORD *buff_len);
static DWORD (WINAPI *pSHRegGetPathA)(HKEY, const char *, const char *, char *, DWORD);
static DWORD (WINAPI *pSHCopyKeyA)(HKEY, const char *, HKEY, DWORD);
static HRESULT (WINAPI *pSHCreateStreamOnFileA)(const char *path, DWORD mode, IStream **stream);
static HRESULT (WINAPI *pIStream_Size)(IStream *stream, ULARGE_INTEGER *size);
static IStream *(WINAPI *pSHCreateMemStream)(const BYTE *data, UINT data_len);
static HRESULT (WINAPI *pCreateRandomAccessStreamOnFile)(PCWSTR filePath, DWORD accessMode, REFIID riid, void **ppv);
static HRESULT (WINAPI *pCreateRandomAccessStreamOverStream)(IStream *stream, BSOS_OPTIONS options, REFIID riid, void **ppv);
static HRESULT (WINAPI *pCreateStreamOverRandomAccessStream)(IUnknown *ras, REFIID riid, void **ppv);

/* Keys used for testing */
#define REG_TEST_KEY        "Software\\Wine\\Test"
#define REG_CURRENT_VERSION "Software\\Microsoft\\Windows\\CurrentVersion\\explorer"

static const char test_path1[] = "%LONGSYSTEMVAR%\\subdir1";
static const char test_path2[] = "%FOO%\\subdir1";

static const char * test_envvar1 = "bar";
static const char * test_envvar2 = "ImARatherLongButIndeedNeededString";
static char test_exp_path1[MAX_PATH];
static char test_exp_path2[MAX_PATH];
static DWORD exp_len2;
static const char * initial_buffer ="0123456789";

static void init(HMODULE hshcore)
{
#define X(f) p##f = (void*)GetProcAddress(hshcore, #f)
    X(SetCurrentProcessExplicitAppUserModelID);
    X(GetCurrentProcessExplicitAppUserModelID);
    X(GetProcessReference);
    X(SetProcessReference);
    X(SHUnicodeToAnsi);
    X(SHAnsiToUnicode);
    X(SHAnsiToAnsi);
    X(SHUnicodeToUnicode);
    X(SHRegDuplicateHKey);
    X(SHDeleteKeyA);
    X(SHGetValueA);
    X(SHRegGetValueA);
    X(SHQueryValueExA);
    X(SHRegGetPathA);
    X(SHCopyKeyA);
    X(SHCreateStreamOnFileA);
    X(IStream_Size);
    X(SHCreateMemStream);
    X(CreateRandomAccessStreamOnFile);
    X(CreateRandomAccessStreamOverStream);
    X(CreateStreamOverRandomAccessStream);
#undef X
}

static HRESULT WINAPI unk_QI(IUnknown *iface, REFIID riid, void **obj)
{
    if (IsEqualIID(riid, &IID_IUnknown))
    {
        *obj = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }

    *obj = NULL;
    return E_NOINTERFACE;
}

struct test_unk
{
    IUnknown IUnknown_iface;
    LONG refcount;
};

static struct test_unk *impl_from_IUnknown(IUnknown *iface)
{
    return CONTAINING_RECORD(iface, struct test_unk, IUnknown_iface);
}

static ULONG WINAPI unk_AddRef(IUnknown *iface)
{
    struct test_unk *obj = impl_from_IUnknown(iface);
    return InterlockedIncrement(&obj->refcount);
}

static ULONG WINAPI unk_Release(IUnknown *iface)
{
    struct test_unk *obj = impl_from_IUnknown(iface);
    return InterlockedDecrement(&obj->refcount);
}

static const IUnknownVtbl testunkvtbl =
{
    unk_QI,
    unk_AddRef,
    unk_Release,
};

static void test_unk_init(struct test_unk *testunk)
{
    testunk->IUnknown_iface.lpVtbl = &testunkvtbl;
    testunk->refcount = 1;
}

static void test_process_reference(void)
{
    struct test_unk test_unk, test_unk2;
    IUnknown *obj;
    HMODULE hmod;
    HRESULT hr;

    obj = (void *)0xdeadbeef;
    hr = pGetProcessReference(&obj);
    ok(hr == E_FAIL, "Unexpected hr %#lx.\n", hr);
    ok(obj == NULL, "Unexpected pointer.\n");

    test_unk_init(&test_unk);
    test_unk_init(&test_unk2);

    pSetProcessReference(&test_unk.IUnknown_iface);
    ok(test_unk.refcount == 1, "Unexpected refcount %lu.\n", test_unk.refcount);
    pSetProcessReference(&test_unk2.IUnknown_iface);
    ok(test_unk.refcount == 1, "Unexpected refcount %lu.\n", test_unk.refcount);
    ok(test_unk2.refcount == 1, "Unexpected refcount %lu.\n", test_unk2.refcount);

    hr = pGetProcessReference(&obj);
    ok(hr == S_OK, "Failed to get reference, hr %#lx.\n", hr);
    ok(obj == &test_unk2.IUnknown_iface, "Unexpected pointer.\n");
    ok(test_unk2.refcount == 2, "Unexpected refcount %lu.\n", test_unk2.refcount);

    hmod = LoadLibraryA("shell32.dll");

    pSHGetInstanceExplorer = (void *)GetProcAddress(hmod, "SHGetInstanceExplorer");
    hr = pSHGetInstanceExplorer(&obj);
    ok(hr == S_OK, "Failed to get reference, hr %#lx.\n", hr);
    ok(obj == &test_unk2.IUnknown_iface, "Unexpected pointer.\n");
    ok(test_unk2.refcount == 3, "Unexpected refcount %lu.\n", test_unk2.refcount);
}

static void test_SHUnicodeToAnsi(void)
{
    char buff[16];
    int ret;

    ret = pSHUnicodeToAnsi(NULL, NULL, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);

    strcpy(buff, "abc");
    ret = pSHUnicodeToAnsi(NULL, buff, 2);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(buff[0] == 0 && buff[1] == 'b', "Unexpected buffer contents.\n");

    buff[0] = 1;
    ret = pSHUnicodeToAnsi(NULL, buff, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(buff[0] == 1, "Unexpected buffer contents.\n");

    buff[0] = 1;
    strcpy(buff, "test");
    ret = pSHUnicodeToAnsi(L"", buff, 1);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(*buff == 0, "Unexpected buffer contents.\n");

    buff[0] = 1;
    ret = pSHUnicodeToAnsi(L"test", buff, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(buff[0] == 1, "Unexpected buffer contents.\n");

    buff[0] = 1;
    ret = pSHUnicodeToAnsi(L"test", buff, 1);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(*buff == 0, "Unexpected buffer contents.\n");

    ret = pSHUnicodeToAnsi(L"test", buff, 16);
    ok(ret == 5, "Unexpected return value %d.\n", ret);
    ok(!strcmp(buff, "test"), "Unexpected buffer contents.\n");

    ret = pSHUnicodeToAnsi(L"test", buff, 2);
    ok(ret == 2, "Unexpected return value %d.\n", ret);
    ok(!strcmp(buff, "t"), "Unexpected buffer contents.\n");
}

static void test_SHAnsiToUnicode(void)
{
    WCHAR buffW[16];
    int ret;

    ret = pSHAnsiToUnicode(NULL, NULL, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);

    buffW[0] = 1;
    buffW[1] = 2;
    ret = pSHAnsiToUnicode(NULL, buffW, 2);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(buffW[0] == 0 && buffW[1] == 2, "Unexpected buffer contents.\n");

    buffW[0] = 1;
    ret = pSHAnsiToUnicode(NULL, buffW, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(buffW[0] == 1, "Unexpected buffer contents.\n");

    buffW[0] = 1;
    ret = pSHAnsiToUnicode("", buffW, 1);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(*buffW == 0, "Unexpected buffer contents.\n");

    buffW[0] = 1;
    ret = pSHAnsiToUnicode("test", buffW, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(buffW[0] == 1, "Unexpected buffer contents.\n");

    buffW[0] = 1;
    ret = pSHAnsiToUnicode("test", buffW, 1);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(*buffW == 0, "Unexpected buffer contents.\n");

    ret = pSHAnsiToUnicode("test", buffW, 16);
    ok(ret == 5, "Unexpected return value %d.\n", ret);
    ok(!lstrcmpW(buffW, L"test"), "Unexpected buffer contents.\n");

    ret = pSHAnsiToUnicode("test", buffW, 2);
    ok(ret == 2, "Unexpected return value %d.\n", ret);
    ok(buffW[0] == 't' && buffW[1] == 0, "Unexpected buffer contents.\n");
}

static void test_SHAnsiToAnsi(void)
{
    char buff[16];
    int ret;

    ret = pSHAnsiToAnsi(NULL, NULL, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);

    strcpy(buff, "abcdefghijklm");
    ret = pSHAnsiToAnsi("test", buff, 3);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(!strcmp(buff, "te"), "Unexpected buffer contents.\n");
    ok(buff[3] == 'd', "Unexpected buffer contents.\n");

    strcpy(buff, "abcdefghijklm");
    ret = pSHAnsiToAnsi("", buff, 3);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(!*buff, "Unexpected buffer contents.\n");
    ok(buff[3] == 'd', "Unexpected buffer contents.\n");

    strcpy(buff, "abcdefghijklm");
    ret = pSHAnsiToAnsi("test", buff, 4);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(!strcmp(buff, "tes"), "Unexpected buffer contents.\n");
    ok(buff[4] == 'e', "Unexpected buffer contents.\n");

    strcpy(buff, "abcdefghijklm");
    ret = pSHAnsiToAnsi("test", buff, 5);
    ok(ret == 5, "Unexpected return value %d.\n", ret);
    ok(!strcmp(buff, "test"), "Unexpected buffer contents.\n");
    ok(buff[5] == 'f', "Unexpected buffer contents.\n");

    strcpy(buff, "abcdefghijklm");
    ret = pSHAnsiToAnsi("test", buff, 6);
    ok(ret == 5, "Unexpected return value %d.\n", ret);
    ok(!strcmp(buff, "test"), "Unexpected buffer contents.\n");
    ok(buff[5] == 'f', "Unexpected buffer contents.\n");
}

static void test_SHUnicodeToUnicode(void)
{
    WCHAR buff[16];
    int ret;

    ret = pSHUnicodeToUnicode(NULL, NULL, 0);
    ok(ret == 0, "Unexpected return value %d.\n", ret);

    lstrcpyW(buff, L"abcdefghiklm");
    ret = pSHUnicodeToUnicode(L"test", buff, 3);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(!memcmp(buff, L"test", 2 * sizeof(WCHAR)) && !buff[2], "Unexpected buffer contents.\n");
    ok(buff[3] == 'd', "Unexpected buffer contents.\n");

    lstrcpyW(buff, L"abcdefghiklm");
    ret = pSHUnicodeToUnicode(L"", buff, 3);
    ok(ret == 1, "Unexpected return value %d.\n", ret);
    ok(!*buff, "Unexpected buffer contents.\n");
    ok(buff[3] == 'd', "Unexpected buffer contents.\n");

    lstrcpyW(buff, L"abcdefghiklm");
    ret = pSHUnicodeToUnicode(L"test", buff, 4);
    ok(ret == 0, "Unexpected return value %d.\n", ret);
    ok(!memcmp(buff, L"test", 3 * sizeof(WCHAR)) && !buff[3], "Unexpected buffer contents.\n");
    ok(buff[4] == 'e', "Unexpected buffer contents.\n");

    lstrcpyW(buff, L"abcdefghiklm");
    ret = pSHUnicodeToUnicode(L"test", buff, 5);
    ok(ret == 5, "Unexpected return value %d.\n", ret);
    ok(!lstrcmpW(buff, L"test"), "Unexpected buffer contents.\n");
    ok(buff[5] == 'f', "Unexpected buffer contents.\n");

    lstrcpyW(buff, L"abcdefghiklm");
    ret = pSHUnicodeToUnicode(L"test", buff, 6);
    ok(ret == 5, "Unexpected return value %d.\n", ret);
    ok(!lstrcmpW(buff, L"test"), "Unexpected buffer contents.\n");
    ok(buff[5] == 'f', "Unexpected buffer contents.\n");
}

static void test_SHRegDuplicateHKey(void)
{
    HKEY hkey, hkey2;
    DWORD ret;

    ret = RegCreateKeyA(HKEY_CURRENT_USER, "Software\\Wine\\Test", &hkey);
    ok(!ret, "Failed to create test key, ret %ld.\n", ret);

    hkey2 = pSHRegDuplicateHKey(hkey);
    ok(hkey2 != NULL && hkey2 != hkey, "Unexpected duplicate key.\n");

    RegCloseKey(hkey2);
    RegCloseKey(hkey);

    RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\Wine\\Test");
}

static void test_SHDeleteKey(void)
{
    HKEY hkey, hkey2;
    DWORD ret;

    ret = RegCreateKeyA(HKEY_CURRENT_USER, "Software\\Wine\\Test", &hkey);
    ok(!ret, "Failed to create test key, %ld.\n", ret);

    ret = RegCreateKeyA(hkey, "delete_key", &hkey2);
    ok(!ret, "Failed to create test key, %ld.\n", ret);
    RegCloseKey(hkey2);

    ret = RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\Wine\\Test");
    ok(ret == ERROR_ACCESS_DENIED, "Unexpected return value %ld.\n", ret);

    ret = pSHDeleteKeyA(HKEY_CURRENT_USER, "Software\\Wine\\Test");
    ok(!ret, "Unexpected retval %lu.\n", ret);

    ret = RegCloseKey(hkey);
    ok(!ret, "Unexpected retval %lu.\n", ret);
}

static HKEY create_test_entries(void)
{
    HKEY hKey;
    DWORD ret;

    SetEnvironmentVariableA("LONGSYSTEMVAR", test_envvar1);
    SetEnvironmentVariableA("FOO", test_envvar2);

    ret = RegCreateKeyA(HKEY_CURRENT_USER, REG_TEST_KEY, &hKey);
    ok(!ret, "Unexpected retval %lu.\n", ret);

    if (hKey)
    {
        ok(!RegSetValueExA(hKey, "Test1", 0, REG_EXPAND_SZ, (BYTE *)test_path1, strlen(test_path1)+1), "RegSetValueExA failed\n");
        ok(!RegSetValueExA(hKey, "Test2", 0, REG_SZ, (BYTE *)test_path1, strlen(test_path1)+1), "RegSetValueExA failed\n");
        ok(!RegSetValueExA(hKey, "Test3", 0, REG_EXPAND_SZ, (BYTE *)test_path2, strlen(test_path2)+1), "RegSetValueExA failed\n");
    }

    ExpandEnvironmentStringsA(test_path1, test_exp_path1, sizeof(test_exp_path1));
    ExpandEnvironmentStringsA(test_path2, test_exp_path2, sizeof(test_exp_path2));

    exp_len2 = strlen(test_path2) - strlen("%FOO%") + strlen(test_envvar2) + 1;

    return hKey;
}

/* delete key and all its subkeys */
static DWORD delete_key( HKEY hkey, LPCSTR parent, LPCSTR keyname )
{
    HKEY parentKey;
    DWORD ret;

    RegCloseKey(hkey);

    /* open the parent of the key to close */
    ret = RegOpenKeyExA( HKEY_CURRENT_USER, parent, 0, KEY_ALL_ACCESS, &parentKey);
    if (ret != ERROR_SUCCESS)
        return ret;

    ret = pSHDeleteKeyA( parentKey, keyname );
    RegCloseKey(parentKey);

    return ret;
}

static void test_SHGetValue(void)
{
    DWORD size;
    DWORD type;
    DWORD ret;
    char buf[MAX_PATH];

    HKEY hkey = create_test_entries();

    strcpy(buf, initial_buffer);
    size = MAX_PATH;
    type = -1;
    ret = pSHGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test1", &type, buf, &size);
    ok(!ret, "Failed to get value, ret %lu.\n", ret);

    ok(!strcmp(test_exp_path1, buf), "Unexpected value %s.\n", buf);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    strcpy(buf, initial_buffer);
    size = MAX_PATH;
    type = -1;
    ret = pSHGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test2", &type, buf, &size);
    ok(!ret, "Failed to get value, ret %lu.\n", ret);
    ok(!strcmp(test_path1, buf), "Unexpected value %s.\n", buf);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    delete_key(hkey, "Software\\Wine", "Test");
}

static void test_SHRegGetValue(void)
{
    LSTATUS ret;
    DWORD size, type;
    char data[MAX_PATH];

    HKEY hkey = create_test_entries();

    size = MAX_PATH;
    ret = pSHRegGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test1", SRRF_RT_REG_EXPAND_SZ, &type, data, &size);
    ok(ret == ERROR_INVALID_PARAMETER, "Unexpected retval %lu.\n", ret);

    size = MAX_PATH;
    ret = pSHRegGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test1", SRRF_RT_REG_SZ, &type, data, &size);
    ok(!ret, "Unexpected retval %lu.\n", ret);
    ok(!strcmp(data, test_exp_path1), "data = %s, expected %s\n", data, test_exp_path1);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    size = MAX_PATH;
    ret = pSHRegGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test1", SRRF_RT_REG_DWORD, &type, data, &size);
    ok(ret == ERROR_UNSUPPORTED_TYPE, "Unexpected retval %lu.\n", ret);

    size = MAX_PATH;
    ret = pSHRegGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test2", SRRF_RT_REG_EXPAND_SZ, &type, data, &size);
    ok(ret == ERROR_INVALID_PARAMETER, "Unexpected retval %lu.\n", ret);

    size = MAX_PATH;
    ret = pSHRegGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test2", SRRF_RT_REG_SZ, &type, data, &size);
    ok(!ret, "Unexpected retval %lu.\n", ret);
    ok(!strcmp(data, test_path1), "data = %s, expected %s\n", data, test_path1);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    size = MAX_PATH;
    ret = pSHRegGetValueA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test2", SRRF_RT_REG_QWORD, &type, data, &size);
    ok(ret == ERROR_UNSUPPORTED_TYPE, "Unexpected retval %lu.\n", ret);

    delete_key(hkey, "Software\\Wine", "Test");
}

static void test_SHQueryValueEx(void)
{
    DWORD buffer_len1,buffer_len2;
    DWORD ret, type, size;
    char buf[MAX_PATH];
    HKEY hKey, testkey;

    testkey = create_test_entries();

    ret = RegOpenKeyExA(HKEY_CURRENT_USER, REG_TEST_KEY, 0,  KEY_QUERY_VALUE, &hKey);
    ok(!ret, "Failed to open a key, ret %lu.\n", ret);

    /****** SHQueryValueExA ******/

    buffer_len1 = max(strlen(test_exp_path1)+1, strlen(test_path1)+1);
    buffer_len2 = max(strlen(test_exp_path2)+1, strlen(test_path2)+1);

    /*
     * Case 1.1 All arguments are NULL
     */
    ret = pSHQueryValueExA( hKey, "Test1", NULL, NULL, NULL, NULL);
    ok(!ret, "Failed to query value, ret %lu.\n", ret);

    /*
     * Case 1.2 dwType is set
     */
    type = -1;
    ret = pSHQueryValueExA( hKey, "Test1", NULL, &type, NULL, NULL);
    ok(!ret, "Failed to query value, ret %lu.\n", ret);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    size = 6;
    ret = pSHQueryValueExA( hKey, "Test1", NULL, NULL, NULL, &size);
    ok(!ret, "Failed to query value, ret %lu.\n", ret);
    ok(size == buffer_len1, "Buffer sizes %lu and %lu are not equal\n", size, buffer_len1);

    /*
     * Expanded > unexpanded
     */
    size = 6;
    ret = pSHQueryValueExA( hKey, "Test3", NULL, NULL, NULL, &size);
    ok(!ret, "Failed to query value, ret %lu.\n", ret);
    ok(size >= buffer_len2, "Buffer size %lu should be >= %lu.\n", size, buffer_len2);

    /*
     * Case 1 string shrinks during expanding
     */
    strcpy(buf, initial_buffer);
    size = 6;
    type = -1;
    ret = pSHQueryValueExA( hKey, "Test1", NULL, &type, buf, &size);
    ok(ret == ERROR_MORE_DATA, "Unexpected retval %ld.\n", ret);
    ok(!strcmp(initial_buffer, buf), "Comparing (%s) with (%s) failed\n", buf, initial_buffer);
    ok(size == buffer_len1, "Buffer sizes %lu and %lu are not equal\n", size, buffer_len1);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    /*
    * string grows during expanding
    * dwSize is smaller than the size of the unexpanded string
    */
    strcpy(buf, initial_buffer);
    size = 6;
    type = -1;
    ret = pSHQueryValueExA( hKey, "Test3", NULL, &type, buf, &size);
    ok(ret == ERROR_MORE_DATA, "Unexpected retval %ld.\n", ret);
    ok(!strcmp(initial_buffer, buf), "Comparing (%s) with (%s) failed\n", buf, initial_buffer);
    ok(size >= buffer_len2, "Buffer size %lu should be >= %lu.\n", size, buffer_len2);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    /*
    * string grows during expanding
    * dwSize is larger than the size of the unexpanded string, but
    * smaller than the part before the backslash. If the unexpanded
    * string fits into the buffer, it can get cut when expanded.
    */
    strcpy(buf, initial_buffer);
    size = strlen(test_envvar2) - 2;
    type = -1;
    ret = pSHQueryValueExA(hKey, "Test3", NULL, &type, buf, &size);
    ok(ret == ERROR_MORE_DATA, "Unexpected retval %ld.\n", ret);

    ok(!strcmp("", buf), "Unexpanded string %s.\n", buf);

    ok(size >= buffer_len2, "Buffer size %lu should be >= %lu.\n", size, buffer_len2);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    /*
    * string grows during expanding
    * dwSize is larger than the size of the part before the backslash,
    * but smaller than the expanded string. If the unexpanded string fits
    * into the buffer, it can get cut when expanded.
    */
    strcpy(buf, initial_buffer);
    size = exp_len2 - 4;
    type = -1;
    ret = pSHQueryValueExA( hKey, "Test3", NULL, &type, buf, &size);
    ok(ret == ERROR_MORE_DATA, "Unexpected retval %ld.\n", ret);

    ok( !strcmp("", buf) || !strcmp(test_envvar2, buf),
    "Expected empty or first part of the string \"%s\", got \"%s\"\n", test_envvar2, buf);

    ok(size >= buffer_len2, "Buffer size %lu should be >= %lu.\n", size, buffer_len2);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    /*
    * The buffer is NULL but the size is set
    */
    strcpy(buf, initial_buffer);
    size = 6;
    type = -1;
    ret = pSHQueryValueExA( hKey, "Test3", NULL, &type, NULL, &size);
    ok(!ret, "Failed to query value, ret %lu.\n", ret);
    ok(size >= buffer_len2, "Buffer size %lu should be >= %lu.\n", size, buffer_len2);
    ok(type == REG_SZ, "Unexpected type %ld.\n", type);

    RegCloseKey(hKey);

    delete_key(testkey, "Software\\Wine", "Test");
}

static void test_SHRegGetPath(void)
{
    char buf[MAX_PATH];
    DWORD ret;
    HKEY hkey;

    hkey = create_test_entries();

    strcpy(buf, initial_buffer);
    ret = pSHRegGetPathA(HKEY_CURRENT_USER, REG_TEST_KEY, "Test1", buf, 0);
    ok(!ret, "Failed to get path, ret %lu.\n", ret);
    ok(!strcmp(test_exp_path1, buf), "Unexpected path %s.\n", buf);

    delete_key(hkey, "Software\\Wine", "Test");
}

static void test_SHCopyKey(void)
{
    HKEY hKeySrc, hKeyDst;
    DWORD ret;

    HKEY hkey = create_test_entries();

    /* Delete existing destination sub keys */
    hKeyDst = NULL;
    if (!RegOpenKeyA(HKEY_CURRENT_USER, REG_TEST_KEY "\\CopyDestination", &hKeyDst) && hKeyDst)
    {
        pSHDeleteKeyA(hKeyDst, NULL);
        RegCloseKey(hKeyDst);
    }

    hKeyDst = NULL;
    ret = RegCreateKeyA(HKEY_CURRENT_USER, REG_TEST_KEY "\\CopyDestination", &hKeyDst);
    ok(!ret, "Failed to create a test key, ret %ld.\n", ret);

    hKeySrc = NULL;
    ret = RegOpenKeyA(HKEY_LOCAL_MACHINE, REG_CURRENT_VERSION, &hKeySrc);
    ok(!ret, "Failed to open a test key, ret %ld.\n", ret);

    ret = pSHCopyKeyA(hKeySrc, NULL, hKeyDst, 0);
    ok(!ret, "Copy failed, ret %lu.\n", ret);

    RegCloseKey(hKeySrc);
    RegCloseKey(hKeyDst);

    /* Check we copied the sub keys, i.e. something that's on every windows system (including Wine) */
    hKeyDst = NULL;
    ret = RegOpenKeyA(HKEY_CURRENT_USER, REG_TEST_KEY "\\CopyDestination\\Shell Folders", &hKeyDst);
    ok(!ret, "Failed to open a test key, ret %ld.\n", ret);

    /* And the we copied the values too */
    ok(!pSHQueryValueExA(hKeyDst, "Common AppData", NULL, NULL, NULL, NULL), "SHQueryValueExA failed\n");

    RegCloseKey(hKeyDst);
    delete_key( hkey, "Software\\Wine", "Test" );
}

#define CHECK_FILE_SIZE(filename,exp_size) _check_file_size(filename, exp_size, __LINE__)
static void _check_file_size(const CHAR *filename, LONG exp_size, int line)
{
    HANDLE handle;
    DWORD file_size = 0xdeadbeef;
    handle = CreateFileA(filename, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0);
    file_size = GetFileSize(handle, NULL);
    ok_(__FILE__,line)(file_size == exp_size, "got wrong file size: %ld.\n", file_size);
    CloseHandle(handle);
}

#define CHECK_STREAM_SIZE(obj,exp_size) _check_stream_size(obj, exp_size, __LINE__)
static void _check_stream_size(IStream *obj, LONG exp_size, int line)
{
    ULARGE_INTEGER stream_size;
    STATSTG stat;
    HRESULT hr;
    stream_size.QuadPart = 0xdeadbeef;
    hr = pIStream_Size(obj, &stream_size);
    ok_(__FILE__,line)(hr == S_OK, "IStream_Size failed: hr %#lx.\n", hr);
    ok_(__FILE__,line)(stream_size.QuadPart == exp_size, "Size(): got wrong size of stream: %s.\n",
                       wine_dbgstr_longlong(stream_size.QuadPart));
    hr = IStream_Stat(obj, &stat, STATFLAG_NONAME);
    ok_(__FILE__,line)(hr == S_OK, "IStream_Stat failed: hr %#lx.\n", hr);
    ok_(__FILE__,line)(stat.cbSize.QuadPart == exp_size, "Stat(): got wrong size of stream: %s.\n",
                       wine_dbgstr_longlong(stat.cbSize.QuadPart));
}

#define CHECK_STREAM_POS(obj,exp_pos) _check_stream_pos(obj, exp_pos, __LINE__)
static void _check_stream_pos(IStream *obj, LONG exp_pos, int line)
{
    LARGE_INTEGER move;
    ULARGE_INTEGER pos;
    HRESULT hr;
    move.QuadPart = 0;
    pos.QuadPart = 0xdeadbeef;
    hr = IStream_Seek(obj, move, STREAM_SEEK_CUR, &pos);
    ok_(__FILE__,line)(hr == S_OK, "IStream_Seek failed: hr %#lx.\n", hr);
    ok_(__FILE__,line)(pos.QuadPart == exp_pos, "got wrong position: %s.\n",
                       wine_dbgstr_longlong(pos.QuadPart));
}

static void test_stream_size(void)
{
    static const byte test_data[] = {0x1,0x2,0x3,0x4,0x5,0x6};
    static const CHAR filename[] = "test_file";
    IStream *stream, *stream2;
    HANDLE handle;
    DWORD written = 0;
    ULARGE_INTEGER stream_size;
    HRESULT hr;

    handle = CreateFileA(filename, GENERIC_READ|GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0);
    ok(handle != INVALID_HANDLE_VALUE, "File creation failed: %lu.\n", GetLastError());
    WriteFile(handle, test_data, sizeof(test_data), &written, NULL);
    ok(written == sizeof(test_data), "Failed to write data into file.\n");
    CloseHandle(handle);

    /* in read-only mode, SetSize() will success but it has no effect on Size() and the file */
    hr = pSHCreateStreamOnFileA(filename, STGM_FAILIFTHERE|STGM_READ, &stream);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    CHECK_STREAM_SIZE(stream, sizeof(test_data));
    stream_size.QuadPart = 0;
    hr = IStream_SetSize(stream, stream_size);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    CHECK_STREAM_SIZE(stream, sizeof(test_data));
    CHECK_STREAM_POS(stream, 0);
    stream_size.QuadPart = 100;
    hr = IStream_SetSize(stream, stream_size);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    CHECK_STREAM_SIZE(stream, sizeof(test_data));
    CHECK_STREAM_POS(stream, 100);
    IStream_Release(stream);
    CHECK_FILE_SIZE(filename, sizeof(test_data));

    hr = pSHCreateStreamOnFileA(filename, STGM_FAILIFTHERE|STGM_WRITE, &stream);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    hr = pSHCreateStreamOnFileA(filename, STGM_FAILIFTHERE|STGM_READ, &stream2);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    CHECK_STREAM_SIZE(stream, sizeof(test_data));
    CHECK_STREAM_SIZE(stream2, sizeof(test_data));
    CHECK_STREAM_POS(stream, 0);
    CHECK_STREAM_POS(stream2, 0);

    stream_size.QuadPart = 0;
    hr = IStream_SetSize(stream, stream_size);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    CHECK_STREAM_SIZE(stream, 0);
    CHECK_STREAM_SIZE(stream2, 0);
    CHECK_STREAM_POS(stream, 0);
    CHECK_STREAM_POS(stream2, 0);

    stream_size.QuadPart = 100;
    hr = IStream_SetSize(stream, stream_size);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    CHECK_STREAM_SIZE(stream, 100);
    CHECK_STREAM_SIZE(stream2, 100);
    CHECK_STREAM_POS(stream, 0);
    CHECK_STREAM_POS(stream2, 0);

    stream_size.QuadPart = 90;
    hr = IStream_SetSize(stream2, stream_size);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    CHECK_STREAM_SIZE(stream, 100);
    CHECK_STREAM_SIZE(stream2, 100);
    CHECK_STREAM_POS(stream, 0);
    CHECK_STREAM_POS(stream2, 90);
    IStream_Release(stream);
    IStream_Release(stream2);
    CHECK_FILE_SIZE(filename, 100);

    DeleteFileA(filename);
}

static void test_AppUserModelID(void)
{
    WCHAR *appid;
    HRESULT hr;
    WCHAR long_id[APPLICATION_USER_MODEL_ID_MAX_LENGTH + 10];
    PEB *peb = NtCurrentTeb()->Peb;
    RTL_USER_PROCESS_PARAMETERS *params = peb->ProcessParameters;

    if (!pSetCurrentProcessExplicitAppUserModelID || !pGetCurrentProcessExplicitAppUserModelID)
    {
        win_skip("AppUserModelID functions not available.\n");
        return;
    }

    appid = NULL;
    hr = pGetCurrentProcessExplicitAppUserModelID(&appid);
    ok(hr == E_FAIL, "Got hr %#lx.\n", hr);

    params->dwFlags |= STARTF_TITLEISAPPID;
    appid = NULL;
    hr = pGetCurrentProcessExplicitAppUserModelID(&appid);
    ok(hr == S_OK, "Got hr %#lx.\n", hr);
    ok( !wcscmp( appid, params->WindowTitle.Buffer ), "got %s / %s\n",
        debugstr_w(appid), debugstr_w(params->WindowTitle.Buffer) );
    CoTaskMemFree(appid);

    /* Set a valid ID */
    params->dwFlags = STARTF_TITLEISLINKNAME;
    hr = pSetCurrentProcessExplicitAppUserModelID(L"Wine.Test.AppId");
    ok(hr == S_OK, "Got hr %#lx.\n", hr);
    ok( params->dwFlags == (STARTF_TITLEISAPPID | 0x4000), "wrong flags %lx\n", params->dwFlags );
    ok( !wcscmp( params->WindowTitle.Buffer, L"Wine.Test.AppId" ), "got %s\n",
        debugstr_w(params->WindowTitle.Buffer) );

    /* Get should return the ID we set */
    appid = NULL;
    hr = pGetCurrentProcessExplicitAppUserModelID(&appid);
    ok(hr == S_OK, "Got hr %#lx.\n", hr);
    ok(appid != NULL, "Expected non-NULL appid.\n");
    ok(!lstrcmpW(appid, L"Wine.Test.AppId"), "Got %s.\n", wine_dbgstr_w(appid));
    CoTaskMemFree(appid);

    /* String length validation. Native rejects strings with 128+ characters. */
    memset(long_id, 'A', sizeof(long_id));

    /* 128 chars — should fail */
    long_id[128] = 0;
    hr = pSetCurrentProcessExplicitAppUserModelID(long_id);
    ok(hr == E_INVALIDARG, "Got hr %#lx for 128-char string.\n", hr);

    /* 127 chars — should succeed */
    long_id[127] = 0;
    hr = pSetCurrentProcessExplicitAppUserModelID(long_id);
    ok(hr == S_OK, "Got hr %#lx for 127-char string.\n", hr);

    /* Set a different ID */
    hr = pSetCurrentProcessExplicitAppUserModelID(L"Wine.Test.AppId2");
    ok(hr == S_OK, "Got hr %#lx.\n", hr);

    appid = NULL;
    hr = pGetCurrentProcessExplicitAppUserModelID(&appid);
    ok(hr == S_OK, "Got hr %#lx.\n", hr);
    ok(!lstrcmpW(appid, L"Wine.Test.AppId2"), "Got %s.\n", wine_dbgstr_w(appid));
    CoTaskMemFree(appid);
}

struct test_completed_handler
{
    IUnknown IUnknown_iface;
    LONG ref;
    HANDLE event;
    IID iid;
    AsyncStatus status;
};

static HRESULT WINAPI test_ch_QueryInterface(IUnknown *iface, REFIID riid, void **out)
{
    struct test_completed_handler *impl = CONTAINING_RECORD(iface, struct test_completed_handler, IUnknown_iface);
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IAgileObject) || IsEqualIID(riid, &impl->iid))
    {
        *out = iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_ch_AddRef(IUnknown *iface)
{
    struct test_completed_handler *impl = CONTAINING_RECORD(iface, struct test_completed_handler, IUnknown_iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI test_ch_Release(IUnknown *iface)
{
    struct test_completed_handler *impl = CONTAINING_RECORD(iface, struct test_completed_handler, IUnknown_iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        CloseHandle(impl->event);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI test_ch_Invoke(IUnknown *iface, IInspectable *op, AsyncStatus status)
{
    struct test_completed_handler *impl = CONTAINING_RECORD(iface, struct test_completed_handler, IUnknown_iface);
    impl->status = status;
    SetEvent(impl->event);
    return S_OK;
}

struct test_ch_vtbl
{
    HRESULT (WINAPI *QueryInterface)(IUnknown *, REFIID, void **);
    ULONG (WINAPI *AddRef)(IUnknown *);
    ULONG (WINAPI *Release)(IUnknown *);
    HRESULT (WINAPI *Invoke)(IUnknown *, IInspectable *, AsyncStatus);
};

static const struct test_ch_vtbl test_ch_vtbl =
{
    test_ch_QueryInterface,
    test_ch_AddRef,
    test_ch_Release,
    test_ch_Invoke,
};

static struct test_completed_handler *test_ch_create(REFIID iid)
{
    struct test_completed_handler *h = calloc(1, sizeof(*h));
    h->IUnknown_iface.lpVtbl = (const IUnknownVtbl *)&test_ch_vtbl;
    h->ref = 1;
    h->iid = *iid;
    h->event = CreateEventW(NULL, TRUE, FALSE, NULL);
    return h;
}

struct test_progress_u64
{
    IAsyncOperationProgressHandler_UINT64_UINT64 iface;
    LONG ref;
    UINT32 calls;
    UINT64 last_value;
};

static HRESULT WINAPI test_prog_QueryInterface(IAsyncOperationProgressHandler_UINT64_UINT64 *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IAgileObject) ||
        IsEqualIID(riid, &IID_IAsyncOperationProgressHandler_UINT64_UINT64))
    {
        *out = iface;
        IAsyncOperationProgressHandler_UINT64_UINT64_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_prog_AddRef(IAsyncOperationProgressHandler_UINT64_UINT64 *iface)
{
    struct test_progress_u64 *impl = CONTAINING_RECORD(iface, struct test_progress_u64, iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI test_prog_Release(IAsyncOperationProgressHandler_UINT64_UINT64 *iface)
{
    struct test_progress_u64 *impl = CONTAINING_RECORD(iface, struct test_progress_u64, iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI test_prog_Invoke(IAsyncOperationProgressHandler_UINT64_UINT64 *iface,
        IAsyncOperationWithProgress_UINT64_UINT64 *info, UINT64 progress)
{
    struct test_progress_u64 *impl = CONTAINING_RECORD(iface, struct test_progress_u64, iface);
    impl->calls++;
    impl->last_value = progress;
    return S_OK;
}

static const IAsyncOperationProgressHandler_UINT64_UINT64Vtbl test_prog_vtbl =
{
    test_prog_QueryInterface,
    test_prog_AddRef,
    test_prog_Release,
    test_prog_Invoke,
};

static IBuffer *create_test_buffer(UINT32 cap, const void *init_data, UINT32 init_len)
{
    IActivationFactory *factory = NULL;
    IBufferFactory *bf = NULL;
    IBuffer *buf = NULL;
    IBufferByteAccess *acc = NULL;
    BYTE *ptr = NULL;
    HSTRING name;
    HRESULT hr;

    hr = WindowsCreateString(L"Windows.Storage.Streams.Buffer", 30, &name);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    hr = RoGetActivationFactory(name, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(name);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IBufferFactory, (void **)&bf);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    hr = IBufferFactory_Create(bf, cap, &buf);
    ok(hr == S_OK, "got hr %#lx\n", hr);
    if (init_data && init_len)
    {
        hr = IBuffer_QueryInterface(buf, &IID_IBufferByteAccess, (void **)&acc);
        ok(hr == S_OK, "got hr %#lx\n", hr);
        hr = IBufferByteAccess_Buffer(acc, &ptr);
        ok(hr == S_OK, "got hr %#lx\n", hr);
        memcpy(ptr, init_data, init_len);
        IBufferByteAccess_Release(acc);
        hr = IBuffer_put_Length(buf, init_len);
        ok(hr == S_OK, "got hr %#lx\n", hr);
    }
    IBufferFactory_Release(bf);
    IActivationFactory_Release(factory);
    return buf;
}

static HRESULT ras_write_sync(IOutputStream *out, IBuffer *buf, UINT32 *written)
{
    IAsyncOperationWithProgress_UINT32_UINT32 *op = NULL;
    struct test_completed_handler *h;
    HRESULT hr;

    hr = IOutputStream_WriteAsync(out, buf, &op);
    if (FAILED(hr)) return hr;
    h = test_ch_create(&IID_IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32);
    hr = IAsyncOperationWithProgress_UINT32_UINT32_put_Completed(
        op, (IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32 *)&h->IUnknown_iface);
    ok(hr == S_OK, "put_Completed failed %#lx\n", hr);
    ok(WaitForSingleObject(h->event, 5000) == WAIT_OBJECT_0, "wait failed\n");
    hr = IAsyncOperationWithProgress_UINT32_UINT32_GetResults(op, written);
    IUnknown_Release(&h->IUnknown_iface);
    IAsyncOperationWithProgress_UINT32_UINT32_Release(op);
    return hr;
}

static HRESULT ras_read_sync(IInputStream *in, IBuffer *buf, UINT32 count, IBuffer **res)
{
    IAsyncOperationWithProgress_IBuffer_UINT32 *op = NULL;
    struct test_completed_handler *h;
    HRESULT hr;

    hr = IInputStream_ReadAsync(in, buf, count, InputStreamOptions_None, &op);
    if (FAILED(hr)) return hr;
    h = test_ch_create(&IID_IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32);
    hr = IAsyncOperationWithProgress_IBuffer_UINT32_put_Completed(
        op, (IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *)&h->IUnknown_iface);
    ok(hr == S_OK, "put_Completed failed %#lx\n", hr);
    ok(WaitForSingleObject(h->event, 5000) == WAIT_OBJECT_0, "wait failed\n");
    hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults(op, res);
    IUnknown_Release(&h->IUnknown_iface);
    IAsyncOperationWithProgress_IBuffer_UINT32_Release(op);
    return hr;
}

static HRESULT ras_flush_sync(IOutputStream *out, boolean *flushed)
{
    IAsyncOperation_boolean *op = NULL;
    struct test_completed_handler *h;
    HRESULT hr;

    hr = IOutputStream_FlushAsync(out, &op);
    if (FAILED(hr)) return hr;
    h = test_ch_create(&IID_IAsyncOperationCompletedHandler_boolean);
    hr = IAsyncOperation_boolean_put_Completed(
        op, (IAsyncOperationCompletedHandler_boolean *)&h->IUnknown_iface);
    ok(hr == S_OK, "put_Completed failed %#lx\n", hr);
    ok(WaitForSingleObject(h->event, 5000) == WAIT_OBJECT_0, "wait failed\n");
    hr = IAsyncOperation_boolean_GetResults(op, flushed);
    IUnknown_Release(&h->IUnknown_iface);
    IAsyncOperation_boolean_Release(op);
    return hr;
}

static void test_random_access_stream_on_file(void)
{
    WCHAR temp_dir[MAX_PATH], path[MAX_PATH];
    IRandomAccessStream *ras = NULL, *clone = NULL;
    IInputStream *in = NULL, *in_at = NULL;
    IOutputStream *out = NULL, *out_at = NULL;
    IClosable *closable = NULL;
    IBuffer *wbuf, *rbuf, *res = NULL;
    IBufferByteAccess *acc = NULL;
    BYTE *ptr = NULL;
    HANDLE hfile;
    DWORD written_win32 = 0;
    UINT32 len = 0, written = 0;
    UINT64 val64 = 0;
    boolean bval = FALSE;
    HRESULT hr;

    ok(pCreateRandomAccessStreamOnFile != NULL, "CreateRandomAccessStreamOnFile missing\n");
    if (!pCreateRandomAccessStreamOnFile) return;

    /* Invalid parameter checks */
    hr = pCreateRandomAccessStreamOnFile(L"C:\\nonexistent.bin", 0, &IID_IRandomAccessStream, NULL);
    ok(hr == E_POINTER, "got hr %#lx\n", hr);
    hr = pCreateRandomAccessStreamOnFile(NULL, 0, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == E_INVALIDARG && !ras, "got hr %#lx, ras %p\n", hr, ras);
    hr = pCreateRandomAccessStreamOnFile(L"", 0, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == E_INVALIDARG && !ras, "got hr %#lx\n", hr);
    hr = pCreateRandomAccessStreamOnFile(L"C:\\nonexistent.bin", 2, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == E_INVALIDARG && !ras, "got hr %#lx\n", hr);

    GetTempPathW(ARRAY_SIZE(temp_dir), temp_dir);
    GetTempFileNameW(temp_dir, L"shc", 0, path);
    DeleteFileW(path);

    /* Missing file -> ERROR_FILE_NOT_FOUND */
    hr = pCreateRandomAccessStreamOnFile(path, 0, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), "got hr %#lx\n", hr);

    hfile = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(hfile != INVALID_HANDLE_VALUE, "CreateFileW failed\n");
    WriteFile(hfile, "HelloFile!", 10, &written_win32, NULL);
    CloseHandle(hfile);

    /* Read-only mode */
    hr = pCreateRandomAccessStreamOnFile(path, 0, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == S_OK && ras != NULL, "got hr %#lx\n", hr);

    hr = IRandomAccessStream_get_CanRead(ras, &bval);
    ok(hr == S_OK && bval == TRUE, "CanRead got %#lx %d\n", hr, bval);
    hr = IRandomAccessStream_get_CanWrite(ras, &bval);
    ok(hr == S_OK && bval == FALSE, "CanWrite got %#lx %d\n", hr, bval);
    hr = IRandomAccessStream_get_Size(ras, &val64);
    ok(hr == S_OK && val64 == 10, "Size got %#lx %I64u\n", hr, val64);

    /* Write operations fail with E_ACCESSDENIED */
    hr = IRandomAccessStream_put_Size(ras, 5);
    ok(hr == E_ACCESSDENIED, "put_Size on RO got %#lx\n", hr);
    hr = IRandomAccessStream_GetOutputStreamAt(ras, 0, &out_at);
    ok(hr == E_ACCESSDENIED && !out_at, "GetOutputStreamAt on RO got %#lx\n", hr);

    hr = IRandomAccessStream_QueryInterface(ras, &IID_IOutputStream, (void **)&out);
    ok(hr == S_OK, "QI IOutputStream failed %#lx\n", hr);
    wbuf = create_test_buffer(16, "ABC", 3);
    hr = ras_write_sync(out, wbuf, &written);
    ok(hr == E_ACCESSDENIED, "WriteAsync on RO got %#lx\n", hr);
    IOutputStream_Release(out);

    /* Read from position 5 via GetInputStreamAt */
    hr = IRandomAccessStream_GetInputStreamAt(ras, 5, &in_at);
    ok(hr == S_OK && in_at != NULL, "GetInputStreamAt failed %#lx\n", hr);
    rbuf = create_test_buffer(16, NULL, 0);
    hr = ras_read_sync(in_at, rbuf, 5, &res);
    ok(hr == S_OK && res == rbuf, "ReadAsync failed %#lx\n", hr);
    IBuffer_get_Length(res, &len);
    ok(len == 5, "got len %u\n", len);
    IBuffer_QueryInterface(res, &IID_IBufferByteAccess, (void **)&acc);
    IBufferByteAccess_Buffer(acc, &ptr);
    ok(!memcmp(ptr, "File!", 5), "got %.5s\n", ptr);
    IBufferByteAccess_Release(acc);
    IBuffer_Release(res);
    IInputStream_Release(in_at);

    /* Parent cursor should still be 0 */
    hr = IRandomAccessStream_get_Position(ras, &val64);
    ok(hr == S_OK && val64 == 0, "parent pos %I64u\n", val64);

    IRandomAccessStream_QueryInterface(ras, &IID_IClosable, (void **)&closable);
    hr = IClosable_Close(closable);
    ok(hr == S_OK, "Close got %#lx\n", hr);
    hr = IRandomAccessStream_get_Size(ras, &val64);
    ok(hr == RO_E_CLOSED, "get_Size after close got %#lx\n", hr);
    IClosable_Release(closable);
    IRandomAccessStream_Release(ras);

    /* ReadWrite mode + CloneStream independent close */
    hr = pCreateRandomAccessStreamOnFile(path, 1, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == S_OK && ras != NULL, "RW open got %#lx\n", hr);
    hr = IRandomAccessStream_get_CanWrite(ras, &bval);
    ok(hr == S_OK && bval == TRUE, "RW CanWrite got %#lx %d\n", hr, bval);

    hr = IRandomAccessStream_CloneStream(ras, &clone);
    ok(hr == S_OK && clone != NULL, "CloneStream got %#lx\n", hr);

    hr = IRandomAccessStream_Seek(ras, 10);
    ok(hr == S_OK, "Seek got %#lx\n", hr);
    hr = IRandomAccessStream_QueryInterface(ras, &IID_IOutputStream, (void **)&out);
    ok(hr == S_OK, "QI out got %#lx\n", hr);
    hr = ras_write_sync(out, wbuf, &written);
    ok(hr == S_OK && written == 3, "write got %#lx %u\n", hr, written);
    hr = ras_flush_sync(out, &bval);
    ok(hr == S_OK && bval == TRUE, "flush got %#lx %d\n", hr, bval);
    IOutputStream_Release(out);

    /* Close original; clone MUST stay open and read all 13 bytes from pos 0 */
    IRandomAccessStream_QueryInterface(ras, &IID_IClosable, (void **)&closable);
    IClosable_Close(closable);
    IClosable_Release(closable);
    IRandomAccessStream_Release(ras);

    hr = IRandomAccessStream_get_Size(clone, &val64);
    ok(hr == S_OK && val64 == 13, "clone size %I64u\n", val64);
    hr = IRandomAccessStream_QueryInterface(clone, &IID_IInputStream, (void **)&in);
    ok(hr == S_OK, "QI in got %#lx\n", hr);
    hr = ras_read_sync(in, rbuf, 13, &res);
    ok(hr == S_OK, "clone read got %#lx\n", hr);
    IBuffer_get_Length(res, &len);
    ok(len == 13, "got len %u\n", len);
    IBuffer_QueryInterface(res, &IID_IBufferByteAccess, (void **)&acc);
    IBufferByteAccess_Buffer(acc, &ptr);
    ok(!memcmp(ptr, "HelloFile!ABC", 13), "got %.13s\n", ptr);
    IBufferByteAccess_Release(acc);
    IBuffer_Release(res);
    IInputStream_Release(in);

    IRandomAccessStream_QueryInterface(clone, &IID_IClosable, (void **)&closable);
    IClosable_Close(closable);
    IClosable_Release(closable);
    IRandomAccessStream_Release(clone);

    IBuffer_Release(wbuf);
    IBuffer_Release(rbuf);
    ok(DeleteFileW(path), "DeleteFileW failed after close, err %lu\n", GetLastError());
}

static void test_stream_interop_and_winrt_streams(void)
{
    static const BYTE init_bytes[] = "0123456789";
    IStream *mem_stm = NULL, *com_stm = NULL, *hglob_stm = NULL, *com_clone = NULL;
    IRandomAccessStream *ras = NULL, *ras2 = NULL, *clone = NULL;
    IInputStream *in = NULL, *in_at = NULL;
    IOutputStream *out = NULL, *out_at = NULL;
    IClosable *closable = NULL;
    IActivationFactory *factory = NULL;
    IRandomAccessStreamStatics *ras_statics = NULL;
    IInspectable *insp = NULL;
    IMarshal *marshal = NULL;
    IBuffer *wbuf = NULL, *rbuf = NULL, *res = NULL;
    IBufferByteAccess *acc = NULL;
    BYTE *ptr = NULL;
    BYTE buf[64];
    ULONG cb = 0;
    UINT32 len = 0, written = 0;
    UINT64 val64 = 0;
    LARGE_INTEGER li;
    ULARGE_INTEGER uli;
    STATSTG stg;
    boolean bval = FALSE;
    HSTRING hstr;
    HRESULT hr;

    /* 1. CreateRandomAccessStreamOverStream over SHCreateMemStream */
    hr = pCreateRandomAccessStreamOverStream(NULL, BSOS_DEFAULT, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == E_INVALIDARG, "NULL stream got %#lx\n", hr);
    mem_stm = pSHCreateMemStream(init_bytes, 10);
    ok(mem_stm != NULL, "SHCreateMemStream failed\n");
    hr = pCreateRandomAccessStreamOverStream(mem_stm, BSOS_DEFAULT, &IID_IRandomAccessStream, NULL);
    ok(hr == E_POINTER, "NULL ppv got %#lx\n", hr);
    hr = pCreateRandomAccessStreamOverStream(mem_stm, (BSOS_OPTIONS)99, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == E_INVALIDARG, "bad opts got %#lx\n", hr);

    hr = pCreateRandomAccessStreamOverStream(mem_stm, BSOS_DEFAULT, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == S_OK && ras != NULL, "CreateRandomAccessStreamOverStream got %#lx\n", hr);
    hr = IRandomAccessStream_QueryInterface(ras, &IID_IMarshal, (void **)&marshal);
    ok(hr == S_OK && marshal != NULL, "IMarshal QI got %#lx\n", hr);
    if (marshal) IMarshal_Release(marshal);

    hr = IRandomAccessStream_get_Size(ras, &val64);
    ok(hr == S_OK && val64 == 10, "size got %I64u\n", val64);
    hr = IRandomAccessStream_Seek(ras, 10);
    ok(hr == S_OK, "Seek got %#lx\n", hr);
    wbuf = create_test_buffer(32, "XYZ", 3);
    IRandomAccessStream_QueryInterface(ras, &IID_IOutputStream, (void **)&out);
    hr = ras_write_sync(out, wbuf, &written);
    ok(hr == S_OK && written == 3, "write got %#lx %u\n", hr, written);
    IOutputStream_Release(out);

    /* Read back via original COM IStream */
    li.QuadPart = 0;
    hr = IStream_Seek(mem_stm, li, STREAM_SEEK_SET, &uli);
    ok(hr == S_OK && uli.QuadPart == 0, "IStream_Seek got %#lx\n", hr);
    memset(buf, 0, sizeof(buf));
    hr = IStream_Read(mem_stm, buf, 13, &cb);
    ok(hr == S_OK && cb == 13, "IStream_Read got %#lx %lu\n", hr, cb);
    ok(!memcmp(buf, "0123456789XYZ", 13), "got %.13s\n", buf);

    /* put_Size & CloneStream fallback on SHCreateMemStream */
    hr = IRandomAccessStream_put_Size(ras, 15);
    ok(hr == S_OK, "put_Size got %#lx\n", hr);
    hr = IRandomAccessStream_get_Size(ras, &val64);
    ok(hr == S_OK && val64 == 15, "size got %I64u\n", val64);
    hr = IRandomAccessStream_CloneStream(ras, &clone);
    ok(hr == S_OK && clone != NULL, "CloneStream over SHCreateMemStream got %#lx\n", hr);
    rbuf = create_test_buffer(32, NULL, 0);
    IRandomAccessStream_QueryInterface(clone, &IID_IInputStream, (void **)&in);
    hr = ras_read_sync(in, rbuf, 13, &res);
    ok(hr == S_OK, "clone read got %#lx\n", hr);
    IBuffer_get_Length(res, &len);
    ok(len == 13, "got len %u\n", len);
    IBuffer_Release(res);
    IInputStream_Release(in);
    IRandomAccessStream_Release(clone);

    IRandomAccessStream_QueryInterface(ras, &IID_IClosable, (void **)&closable);
    IClosable_Close(closable);
    hr = IRandomAccessStream_get_Size(ras, &val64);
    ok(hr == RO_E_CLOSED, "closed get_Size got %#lx\n", hr);
    IClosable_Release(closable);
    IRandomAccessStream_Release(ras);
    IStream_Release(mem_stm);

    /* Fast-path unwrap over CreateStreamOnHGlobal */
    hr = CreateStreamOnHGlobal(NULL, TRUE, &hglob_stm);
    ok(hr == S_OK, "CreateStreamOnHGlobal got %#lx\n", hr);
    IStream_Write(hglob_stm, "FASTPATH", 8, &cb);
    hr = pCreateRandomAccessStreamOverStream(hglob_stm, BSOS_DEFAULT, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = pCreateStreamOverRandomAccessStream((IUnknown *)ras, &IID_IStream, (void **)&com_stm);
    ok(hr == S_OK && com_stm != NULL, "unwrap got %#lx\n", hr);
    memset(buf, 0, sizeof(buf));
    hr = IStream_Read(com_stm, buf, 8, &cb);
    ok(hr == S_OK && cb == 8 && !memcmp(buf, "FASTPATH", 8), "unwrap read got %#lx %lu\n", hr, cb);
    IStream_Release(com_stm);
    IRandomAccessStream_Release(ras);
    IStream_Release(hglob_stm);

    /* 2. InMemoryRandomAccessStream via shcore + CreateStreamOverRandomAccessStream */
    hr = pCreateStreamOverRandomAccessStream(NULL, &IID_IStream, (void **)&com_stm);
    ok(hr == E_INVALIDARG, "NULL ras got %#lx\n", hr);
    {
        struct test_unk unk;
        test_unk_init(&unk);
        hr = pCreateStreamOverRandomAccessStream(&unk.IUnknown_iface, &IID_IStream, (void **)&com_stm);
        ok(hr == E_NOINTERFACE && !com_stm, "non-RAS unk got %#lx\n", hr);
    }

    WindowsCreateString(L"Windows.Storage.Streams.InMemoryRandomAccessStream", 50, &hstr);
    hr = RoGetActivationFactory(hstr, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(hstr);
    ok(hr == S_OK, "RoGetActivationFactory(InMemoryRandomAccessStream) got %#lx\n", hr);
    hr = IActivationFactory_ActivateInstance(factory, &insp);
    ok(hr == S_OK, "ActivateInstance got %#lx\n", hr);
    IActivationFactory_Release(factory);
    hr = IInspectable_QueryInterface(insp, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == S_OK, "QI IRAS got %#lx\n", hr);
    IInspectable_Release(insp);

    /* GetRuntimeClassName & TrustLevel */
    hstr = NULL;
    hr = IRandomAccessStream_GetRuntimeClassName(ras, &hstr);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hstr, NULL), L"Windows.Storage.Streams.InMemoryRandomAccessStream"),
       "class name hr %#lx\n", hr);
    WindowsDeleteString(hstr);

    /* Wrap InMemoryRandomAccessStream in COM IStream */
    hr = pCreateStreamOverRandomAccessStream((IUnknown *)ras, &IID_IStream, (void **)&com_stm);
    ok(hr == S_OK && com_stm != NULL, "CreateStreamOverRandomAccessStream got %#lx\n", hr);
    hr = IStream_Write(com_stm, "WinRT<->COM!", 12, &cb);
    ok(hr == S_OK && cb == 12, "Write got %#lx %lu\n", hr, cb);
    hr = IStream_Stat(com_stm, &stg, STATFLAG_NONAME);
    ok(hr == S_OK && stg.cbSize.QuadPart == 12, "Stat got %#lx %I64u\n", hr, stg.cbSize.QuadPart);
    hr = IStream_Commit(com_stm, STGC_DEFAULT);
    ok(hr == S_OK, "Commit got %#lx\n", hr);

    li.QuadPart = -4;
    hr = IStream_Seek(com_stm, li, STREAM_SEEK_END, &uli);
    ok(hr == S_OK && uli.QuadPart == 8, "Seek END got %#lx %I64u\n", hr, uli.QuadPart);
    hr = IStream_Clone(com_stm, &com_clone);
    ok(hr == S_OK && com_clone != NULL, "IStream_Clone got %#lx\n", hr);
    memset(buf, 0, sizeof(buf));
    hr = IStream_Read(com_clone, buf, 4, &cb);
    ok(hr == S_OK && cb == 4 && !memcmp(buf, "COM!", 4), "clone read got %#lx %lu %.4s\n", hr, cb, buf);
    IStream_Release(com_clone);
    IStream_Release(com_stm);

    /* Test GetInputStreamAt / GetOutputStreamAt / CloneStream / FlushAsync / shrink */
    hr = IRandomAccessStream_GetOutputStreamAt(ras, 5, &out_at);
    ok(hr == S_OK && out_at != NULL, "GetOutputStreamAt got %#lx\n", hr);
    hr = ras_write_sync(out_at, wbuf, &written);
    ok(hr == S_OK && written == 3, "out_at write got %#lx %u\n", hr, written);
    hr = ras_flush_sync(out_at, &bval);
    ok(hr == S_OK && bval == TRUE, "out_at flush got %#lx\n", hr);
    IOutputStream_QueryInterface(out_at, &IID_IClosable, (void **)&closable);
    IClosable_Close(closable);
    IClosable_Release(closable);
    IOutputStream_Release(out_at);

    /* Closing child output stream MUST NOT close parent */
    hr = IRandomAccessStream_GetInputStreamAt(ras, 0, &in_at);
    ok(hr == S_OK, "GetInputStreamAt got %#lx\n", hr);
    hr = ras_read_sync(in_at, rbuf, 12, &res);
    ok(hr == S_OK, "in_at read got %#lx\n", hr);
    IBuffer_QueryInterface(res, &IID_IBufferByteAccess, (void **)&acc);
    IBufferByteAccess_Buffer(acc, &ptr);
    ok(!memcmp(ptr, "WinRTXYZCOM!", 12), "got %.12s\n", ptr);
    IBufferByteAccess_Release(acc);
    IBuffer_Release(res);
    IInputStream_Release(in_at);

    /* CloneStream independent close */
    hr = IRandomAccessStream_CloneStream(ras, &clone);
    ok(hr == S_OK && clone != NULL, "CloneStream got %#lx\n", hr);
    IRandomAccessStream_QueryInterface(clone, &IID_IClosable, (void **)&closable);
    IClosable_Close(closable);
    IClosable_Release(closable);
    IRandomAccessStream_Release(clone);

    /* Shrink does not move Position */
    IRandomAccessStream_Seek(ras, 10);
    hr = IRandomAccessStream_put_Size(ras, 5);
    ok(hr == S_OK, "shrink got %#lx\n", hr);
    IRandomAccessStream_get_Position(ras, &val64);
    ok(val64 == 10, "pos moved to %I64u after shrink\n", val64);
    IRandomAccessStream_get_Size(ras, &val64);
    ok(val64 == 5, "size %I64u\n", val64);

    /* 3. RandomAccessStream statics: CopyAsync, CopySizeAsync, CopyAndCloseAsync */
    WindowsCreateString(L"Windows.Storage.Streams.RandomAccessStream", 42, &hstr);
    hr = RoGetActivationFactory(hstr, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(hstr);
    ok(hr == S_OK, "RoGetActivationFactory(RandomAccessStream) got %#lx\n", hr);
    hr = IActivationFactory_ActivateInstance(factory, &insp);
    ok(hr == E_NOTIMPL, "ActivateInstance on static class got %#lx\n", hr);
    hr = IActivationFactory_GetRuntimeClassName(factory, &hstr);
    ok(hr == E_ILLEGAL_METHOD_CALL, "factory GetRuntimeClassName got %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IRandomAccessStreamStatics, (void **)&ras_statics);
    ok(hr == S_OK, "QI IRandomAccessStreamStatics got %#lx\n", hr);
    IActivationFactory_Release(factory);

    /* Prepare 100KB source stream */
    {
        IAsyncOperationWithProgress_UINT64_UINT64 *copy_op = NULL;
        struct test_completed_handler *ch;
        struct test_progress_u64 *prog;
        IBuffer *big = create_test_buffer(100000, NULL, 0);
        BYTE *bptr = NULL;
        UINT64 copied = 0;
        UINT32 i;

        IBuffer_QueryInterface(big, &IID_IBufferByteAccess, (void **)&acc);
        IBufferByteAccess_Buffer(acc, &bptr);
        for (i = 0; i < 100000; i++) bptr[i] = (BYTE)(i & 0xFF);
        IBufferByteAccess_Release(acc);
        IBuffer_put_Length(big, 100000);

        IRandomAccessStream_Seek(ras, 0);
        IRandomAccessStream_put_Size(ras, 0);
        IRandomAccessStream_QueryInterface(ras, &IID_IOutputStream, (void **)&out);
        hr = ras_write_sync(out, big, &written);
        ok(hr == S_OK && written == 100000, "big write got %#lx %u\n", hr, written);
        IOutputStream_Release(out);
        IBuffer_Release(big);

        /* NULL arg check */
        hr = IRandomAccessStreamStatics_CopyAsync(ras_statics, NULL, NULL, &copy_op);
        ok(hr == E_INVALIDARG && !copy_op, "NULL CopyAsync got %#lx\n", hr);

        /* Create dest stream */
        WindowsCreateString(L"Windows.Storage.Streams.InMemoryRandomAccessStream", 50, &hstr);
        RoActivateInstance(hstr, &insp);
        WindowsDeleteString(hstr);
        IInspectable_QueryInterface(insp, &IID_IRandomAccessStream, (void **)&ras2);
        IInspectable_Release(insp);

        IRandomAccessStream_Seek(ras, 0);
        IRandomAccessStream_QueryInterface(ras, &IID_IInputStream, (void **)&in);
        IRandomAccessStream_QueryInterface(ras2, &IID_IOutputStream, (void **)&out);

        /* CopySizeAsync 70000 bytes */
        hr = IRandomAccessStreamStatics_CopySizeAsync(ras_statics, in, out, 70000, &copy_op);
        ok(hr == S_OK && copy_op != NULL, "CopySizeAsync got %#lx\n", hr);
        prog = calloc(1, sizeof(*prog));
        prog->iface.lpVtbl = &test_prog_vtbl;
        prog->ref = 1;
        IAsyncOperationWithProgress_UINT64_UINT64_put_Progress(copy_op, &prog->iface);
        ch = test_ch_create(&IID_IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64);
        hr = IAsyncOperationWithProgress_UINT64_UINT64_put_Completed(
            copy_op, (IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64 *)&ch->IUnknown_iface);
        ok(hr == S_OK, "put_Completed got %#lx\n", hr);
        ok(WaitForSingleObject(ch->event, 5000) == WAIT_OBJECT_0, "CopySizeAsync wait failed\n");
        hr = IAsyncOperationWithProgress_UINT64_UINT64_GetResults(copy_op, &copied);
        ok(hr == S_OK && copied == 70000, "CopySizeAsync got %#lx %I64u\n", hr, copied);
        IUnknown_Release(&ch->IUnknown_iface);
        IAsyncOperationProgressHandler_UINT64_UINT64_Release(&prog->iface);
        IAsyncOperationWithProgress_UINT64_UINT64_Release(copy_op);

        IRandomAccessStream_get_Size(ras2, &val64);
        ok(val64 == 70000, "dest size %I64u\n", val64);

        /* CopyAndCloseAsync remaining 30000 bytes */
        hr = IRandomAccessStreamStatics_CopyAndCloseAsync(ras_statics, in, out, &copy_op);
        ok(hr == S_OK, "CopyAndCloseAsync got %#lx\n", hr);
        ch = test_ch_create(&IID_IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64);
        IAsyncOperationWithProgress_UINT64_UINT64_put_Completed(
            copy_op, (IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64 *)&ch->IUnknown_iface);
        ok(WaitForSingleObject(ch->event, 5000) == WAIT_OBJECT_0, "CopyAndCloseAsync wait failed\n");
        hr = IAsyncOperationWithProgress_UINT64_UINT64_GetResults(copy_op, &copied);
        ok(hr == S_OK && copied == 30000, "CopyAndCloseAsync got %#lx %I64u\n", hr, copied);
        IUnknown_Release(&ch->IUnknown_iface);
        IAsyncOperationWithProgress_UINT64_UINT64_Release(copy_op);

        /* Both source and dest MUST be closed now */
        hr = IRandomAccessStream_get_Size(ras, &val64);
        ok(hr == RO_E_CLOSED, "source not closed: %#lx\n", hr);
        hr = IRandomAccessStream_get_Size(ras2, &val64);
        ok(hr == RO_E_CLOSED, "dest not closed: %#lx\n", hr);

        IInputStream_Release(in);
        IOutputStream_Release(out);
        IRandomAccessStream_Release(ras2);
    }

    IRandomAccessStreamStatics_Release(ras_statics);
    IRandomAccessStream_Release(ras);
    IBuffer_Release(wbuf);
    IBuffer_Release(rbuf);
}

struct ros_close_race_ctx
{
    IRandomAccessStream *ras;
    HANDLE start_event;
    BOOL do_close;
    LONG bad_hr;
};

static DWORD WINAPI ros_close_race_thread(void *arg)
{
    struct ros_close_race_ctx *ctx = arg;
    IClosable *closable = NULL;
    UINT64 val64 = 0;
    boolean bval = FALSE;
    HRESULT hr;

    WaitForSingleObject(ctx->start_event, 5000);
    if (ctx->do_close)
    {
        hr = IRandomAccessStream_QueryInterface(ctx->ras, &IID_IClosable, (void **)&closable);
        if (hr != S_OK)
        {
            InterlockedIncrement(&ctx->bad_hr);
            return 0;
        }
        hr = IClosable_Close(closable);
        if (hr != S_OK) InterlockedIncrement(&ctx->bad_hr);
        IClosable_Release(closable);
    }
    else
    {
        hr = IRandomAccessStream_get_Size(ctx->ras, &val64);
        if (hr != S_OK && hr != RO_E_CLOSED) InterlockedIncrement(&ctx->bad_hr);
        hr = IRandomAccessStream_Seek(ctx->ras, 2);
        if (hr != S_OK && hr != RO_E_CLOSED) InterlockedIncrement(&ctx->bad_hr);
        hr = IRandomAccessStream_get_CanRead(ctx->ras, &bval);
        if (hr != S_OK && hr != RO_E_CLOSED) InterlockedIncrement(&ctx->bad_hr);
    }
    return 0;
}

static void test_ros_concurrent_close_and_bounds(void)
{
    static const BYTE data[] = "ConcurrentTest!";
    WCHAR temp_dir[MAX_PATH], path[MAX_PATH];
    IRandomAccessStream *ras = NULL;
    IInputStream *in = NULL;
    IStream *com_stm = NULL;
    IClosable *closable = NULL;
    IAsyncOperationWithProgress_IBuffer_UINT32 *op = NULL;
    IBuffer *rbuf = NULL;
    HANDLE hfile;
    DWORD written_win32 = 0;
    LARGE_INTEGER li;
    ULARGE_INTEGER uli;
    boolean bval = TRUE;
    HRESULT hr;
    int iter;

    /* Concurrent RandomAccessStreamOverStream::Close stress test */
    for (iter = 0; iter < 50; iter++)
    {
        struct ros_close_race_ctx ctx[4];
        HANDLE threads[4];
        HANDLE start_ev;
        IStream *mem_stm;
        int i;

        mem_stm = pSHCreateMemStream(data, sizeof(data) - 1);
        ok(mem_stm != NULL, "SHCreateMemStream failed\n");
        hr = pCreateRandomAccessStreamOverStream(mem_stm, BSOS_DEFAULT, &IID_IRandomAccessStream, (void **)&ras);
        ok(hr == S_OK && ras != NULL, "CreateRandomAccessStreamOverStream got %#lx\n", hr);
        IStream_Release(mem_stm);

        start_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        for (i = 0; i < 4; i++)
        {
            ctx[i].ras = ras;
            ctx[i].start_event = start_ev;
            ctx[i].do_close = (i < 2);
            ctx[i].bad_hr = 0;
            IRandomAccessStream_AddRef(ras);
            threads[i] = CreateThread(NULL, 0, ros_close_race_thread, &ctx[i], 0, NULL);
            ok(threads[i] != NULL, "CreateThread failed\n");
        }
        SetEvent(start_ev);
        WaitForMultipleObjects(4, threads, TRUE, 10000);
        for (i = 0; i < 4; i++)
        {
            CloseHandle(threads[i]);
            ok(ctx[i].bad_hr == 0, "iter %d thread %d saw unexpected hr\n", iter, i);
            IRandomAccessStream_Release(ras);
        }
        CloseHandle(start_ev);

        /* Must be cleanly closed now */
        bval = TRUE;
        hr = IRandomAccessStream_get_CanRead(ras, &bval);
        ok(hr == RO_E_CLOSED && bval == FALSE, "closed ros CanRead got %#lx %d\n", hr, bval);
        bval = TRUE;
        hr = IRandomAccessStream_get_CanWrite(ras, &bval);
        ok(hr == RO_E_CLOSED && bval == FALSE, "closed ros CanWrite got %#lx %d\n", hr, bval);
        IRandomAccessStream_Release(ras);
    }

    /* FileRandomAccessStream > INT64_MAX put_Size, sync count > cap, and closed CanRead/CanWrite */
    GetTempPathW(ARRAY_SIZE(temp_dir), temp_dir);
    GetTempFileNameW(temp_dir, L"shb", 0, path);
    hfile = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(hfile != INVALID_HANDLE_VALUE, "CreateFileW failed\n");
    WriteFile(hfile, "01234567", 8, &written_win32, NULL);
    CloseHandle(hfile);

    hr = pCreateRandomAccessStreamOnFile(path, 1, &IID_IRandomAccessStream, (void **)&ras);
    ok(hr == S_OK && ras != NULL, "open got %#lx\n", hr);
    hr = IRandomAccessStream_put_Size(ras, ((UINT64)1 << 63));
    ok(hr == E_INVALIDARG, "put_Size > INT64_MAX got %#lx\n", hr);

    rbuf = create_test_buffer(4, NULL, 0);
    IRandomAccessStream_QueryInterface(ras, &IID_IInputStream, (void **)&in);
    op = (void *)0xdeadbeef;
    hr = IInputStream_ReadAsync(in, rbuf, 10, InputStreamOptions_None, &op);
    ok(hr == E_INVALIDARG && !op, "file ReadAsync count>cap got %#lx %p\n", hr, op);
    IInputStream_Release(in);
    IBuffer_Release(rbuf);

    /* CreateStreamOverRandomAccessStream Seek signed/unsigned boundary checks */
    hr = pCreateStreamOverRandomAccessStream((IUnknown *)ras, &IID_IStream, (void **)&com_stm);
    ok(hr == S_OK && com_stm != NULL, "CreateStreamOverRandomAccessStream got %#lx\n", hr);
    li.QuadPart = (LONGLONG)((UINT64)1 << 63); /* INT64_MIN */
    hr = IStream_Seek(com_stm, li, STREAM_SEEK_SET, &uli);
    ok(hr == HRESULT_FROM_WIN32(ERROR_NEGATIVE_SEEK), "INT64_MIN seek got %#lx\n", hr);
    hr = IRandomAccessStream_Seek(ras, ~(UINT64)0 - 10);
    ok(hr == S_OK, "Seek near UINT64_MAX got %#lx\n", hr);
    li.QuadPart = 100;
    hr = IStream_Seek(com_stm, li, STREAM_SEEK_CUR, &uli);
    ok(hr == STG_E_SEEKERROR, "overflow seek got %#lx\n", hr);
    IStream_Release(com_stm);

    IRandomAccessStream_QueryInterface(ras, &IID_IClosable, (void **)&closable);
    IClosable_Close(closable);
    IClosable_Release(closable);
    bval = TRUE;
    hr = IRandomAccessStream_get_CanRead(ras, &bval);
    ok(hr == RO_E_CLOSED && bval == FALSE, "closed file CanRead got %#lx %d\n", hr, bval);
    bval = TRUE;
    hr = IRandomAccessStream_get_CanWrite(ras, &bval);
    ok(hr == RO_E_CLOSED && bval == FALSE, "closed file CanWrite got %#lx %d\n", hr, bval);
    IRandomAccessStream_Release(ras);

    DeleteFileW(path);
}

START_TEST(shcore)
{
    HMODULE hshcore = LoadLibraryA("shcore.dll");
    HRESULT hr;

    if (!hshcore)
    {
        win_skip("Shcore.dll is not available.\n");
        return;
    }

    init(hshcore);

    test_AppUserModelID();
    test_process_reference();
    test_SHUnicodeToAnsi();
    test_SHAnsiToUnicode();
    test_SHAnsiToAnsi();
    test_SHUnicodeToUnicode();
    test_SHRegDuplicateHKey();
    test_SHDeleteKey();
    test_SHGetValue();
    test_SHRegGetValue();
    test_SHQueryValueEx();
    test_SHRegGetPath();
    test_SHCopyKey();
    test_stream_size();

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize failed %#lx\n", hr);
    test_random_access_stream_on_file();
    test_stream_interop_and_winrt_streams();
    test_ros_concurrent_close_and_bounds();
    RoUninitialize();
}
