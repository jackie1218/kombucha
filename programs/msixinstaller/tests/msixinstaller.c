/*
 * Unit tests for msixinstaller.exe and MSIX/MSIXBundle installation & association
 *
 * Copyright 2026 Kombucha Project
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include <windows.h>
#include <winsvc.h>
#include <shlobj.h>
#include <appmodel.h>
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Management_Deployment
#define WIDL_using_Windows_ApplicationModel
#include "windows.management.deployment.h"

#include "wine/test.h"

struct zip_build_item
{
    const char *name;
    const BYTE *data;
    size_t      size;
    BOOL        compress;
};

static void put_le16(BYTE *p, uint16_t v)
{
    p[0] = (BYTE)(v & 0xFF);
    p[1] = (BYTE)((v >> 8) & 0xFF);
}

static void put_le32(BYTE *p, uint32_t v)
{
    p[0] = (BYTE)(v & 0xFF);
    p[1] = (BYTE)((v >> 8) & 0xFF);
    p[2] = (BYTE)((v >> 16) & 0xFF);
    p[3] = (BYTE)((v >> 24) & 0xFF);
}

struct dynbuf
{
    BYTE  *data;
    size_t len;
    size_t cap;
};

static void db_append(struct dynbuf *b, const void *src, size_t n)
{
    if (b->len + n > b->cap)
    {
        size_t ncap = b->cap ? b->cap * 2 : 4096;
        while (ncap < b->len + n) ncap *= 2;
        b->data = realloc(b->data, ncap);
        b->cap = ncap;
    }
    memcpy(b->data + b->len, src, n);
    b->len += n;
}

static voidpf test_zalloc(voidpf opaque, uInt items, uInt size)
{
    return calloc(items, size);
}

static void test_zfree(voidpf opaque, voidpf address)
{
    free(address);
}

static BOOL build_zip_buffer(const struct zip_build_item *items, size_t count,
                             BYTE **out_data, size_t *out_size)
{
    struct dynbuf out = {0}, cd = {0};
    size_t i;

    for (i = 0; i < count; i++)
    {
        const struct zip_build_item *it = &items[i];
        uint32_t crc = crc32(0, Z_NULL, 0);
        uint32_t local_off = (uint32_t)out.len;
        uint16_t name_len = (uint16_t)strlen(it->name);
        uint16_t method = 0;
        BYTE *comp_buf = NULL;
        const BYTE *payload = it->data;
        size_t payload_len = it->size;
        BYTE lfh[30], cdh[46];

        if (it->size > 0)
            crc = crc32(crc, it->data, (uInt)it->size);

        if (it->compress && it->size > 0)
        {
            z_stream zs;
            size_t cap = it->size + 128;
            comp_buf = malloc(cap);
            memset(&zs, 0, sizeof(zs));
            zs.zalloc = test_zalloc;
            zs.zfree = test_zfree;
            if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) == Z_OK)
            {
                zs.next_in = (Bytef *)it->data;
                zs.avail_in = (uInt)it->size;
                zs.next_out = comp_buf;
                zs.avail_out = (uInt)cap;
                if (deflate(&zs, Z_FINISH) == Z_STREAM_END)
                {
                    method = 8;
                    payload = comp_buf;
                    payload_len = zs.total_out;
                }
                deflateEnd(&zs);
            }
        }

        memset(lfh, 0, sizeof(lfh));
        put_le32(lfh + 0,  0x04034b50u);
        put_le16(lfh + 4,  20);
        put_le16(lfh + 8,  method);
        put_le32(lfh + 14, crc);
        put_le32(lfh + 18, (uint32_t)payload_len);
        put_le32(lfh + 22, (uint32_t)it->size);
        put_le16(lfh + 26, name_len);
        db_append(&out, lfh, sizeof(lfh));
        db_append(&out, it->name, name_len);
        if (payload_len > 0)
            db_append(&out, payload, payload_len);

        memset(cdh, 0, sizeof(cdh));
        put_le32(cdh + 0,  0x02014b50u);
        put_le16(cdh + 4,  20);
        put_le16(cdh + 6,  20);
        put_le16(cdh + 10, method);
        put_le32(cdh + 16, crc);
        put_le32(cdh + 20, (uint32_t)payload_len);
        put_le32(cdh + 24, (uint32_t)it->size);
        put_le16(cdh + 28, name_len);
        put_le32(cdh + 42, local_off);
        db_append(&cd, cdh, sizeof(cdh));
        db_append(&cd, it->name, name_len);

        free(comp_buf);
    }

    {
        uint32_t cd_off = (uint32_t)out.len;
        uint32_t cd_sz  = (uint32_t)cd.len;
        BYTE eocd[22];

        db_append(&out, cd.data, cd.len);
        memset(eocd, 0, sizeof(eocd));
        put_le32(eocd + 0,  0x06054b50u);
        put_le16(eocd + 8,  (uint16_t)count);
        put_le16(eocd + 10, (uint16_t)count);
        put_le32(eocd + 12, cd_sz);
        put_le32(eocd + 16, cd_off);
        db_append(&out, eocd, sizeof(eocd));
    }

    free(cd.data);
    *out_data = out.data;
    *out_size = out.len;
    return TRUE;
}

static BOOL write_all(const WCHAR *path, const BYTE *data, size_t size)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    BOOL ret;
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    ret = WriteFile(h, data, (DWORD)size, &written, NULL) && written == (DWORD)size;
    CloseHandle(h);
    return ret;
}

static DWORD run_msixinstaller(const WCHAR *args)
{
    WCHAR cmd[2048];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD code = 0xdeadbeef;

    swprintf(cmd, ARRAY_SIZE(cmd), L"msixinstaller.exe %s", args);
    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return 0xdeadbeef;
    WaitForSingleObject(pi.hProcess, 30000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code;
}

static void test_file_associations(void)
{
    static const struct
    {
        const WCHAR *ext;
        const WCHAR *progid;
        const WCHAR *mime;
    }
    cases[] =
    {
        { L".msixbundle", L"Msix.Bundle",  L"application/msixbundle" },
        { L".msix",       L"Msix.Package", L"application/msix" },
        { L".appxbundle", L"Appx.Bundle",  L"application/appxbundle" },
        { L".appx",       L"Appx.Package", L"application/appx" },
    };
    size_t i;

    for (i = 0; i < ARRAY_SIZE(cases); i++)
    {
        HKEY hk = NULL;
        WCHAR buf[256];
        DWORD cb;
        LSTATUS rc;

        rc = RegOpenKeyExW(HKEY_CLASSES_ROOT, cases[i].ext, 0, KEY_READ, &hk);
        ok(rc == ERROR_SUCCESS, "Expected HKCR\\%s to exist, got %ld\n", wine_dbgstr_w(cases[i].ext), rc);
        if (rc != ERROR_SUCCESS) continue;

        cb = sizeof(buf);
        buf[0] = 0;
        rc = RegQueryValueExW(hk, NULL, NULL, NULL, (BYTE *)buf, &cb);
        ok(rc == ERROR_SUCCESS && !wcsicmp(buf, cases[i].progid),
           "%s default=%s expected %s\n", wine_dbgstr_w(cases[i].ext), wine_dbgstr_w(buf), wine_dbgstr_w(cases[i].progid));

        cb = sizeof(buf);
        buf[0] = 0;
        rc = RegQueryValueExW(hk, L"Content Type", NULL, NULL, (BYTE *)buf, &cb);
        ok(rc == ERROR_SUCCESS && !wcsicmp(buf, cases[i].mime),
           "%s Content Type=%s expected %s\n", wine_dbgstr_w(cases[i].ext), wine_dbgstr_w(buf), wine_dbgstr_w(cases[i].mime));
        RegCloseKey(hk);

        swprintf(buf, ARRAY_SIZE(buf), L"%s\\shell\\Open\\command", cases[i].progid);
        rc = RegOpenKeyExW(HKEY_CLASSES_ROOT, buf, 0, KEY_READ, &hk);
        ok(rc == ERROR_SUCCESS, "Expected HKCR\\%s to exist, got %ld\n", wine_dbgstr_w(buf), rc);
        if (rc == ERROR_SUCCESS)
        {
            cb = sizeof(buf);
            buf[0] = 0;
            rc = RegQueryValueExW(hk, NULL, NULL, NULL, (BYTE *)buf, &cb);
            ok(rc == ERROR_SUCCESS && wcsstr(buf, L"msixinstaller.exe") != NULL,
               "Expected msixinstaller.exe in Open command, got %s\n", wine_dbgstr_w(buf));
            RegCloseKey(hk);
        }
    }
}

static void test_msixbundle_install_uninstall(void)
{
    static const char x64_manifest[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\"\r\n"
        "         xmlns:uap=\"http://schemas.microsoft.com/appx/manifest/uap/windows10\"\r\n"
        "         xmlns:desktop6=\"http://schemas.microsoft.com/appx/manifest/desktop/windows10/6\">\r\n"
        "  <Identity Name=\"Kombucha.TestBundleApp\" Publisher=\"CN=KombuchaTest\" Version=\"1.2.3.4\" ProcessorArchitecture=\"x64\" />\r\n"
        "  <Properties>\r\n"
        "    <DisplayName>Kombucha Test Bundle App</DisplayName>\r\n"
        "    <PublisherDisplayName>Kombucha Tests</PublisherDisplayName>\r\n"
        "  </Properties>\r\n"
        "  <Applications>\r\n"
        "    <Application Id=\"App\" Executable=\"testapp.exe\" EntryPoint=\"Windows.FullTrustApplication\">\r\n"
        "      <uap:VisualElements DisplayName=\"Kombucha Test Bundle App\" Description=\"Test\" BackgroundColor=\"transparent\" Square44x44Logo=\"logo.png\" Square150x150Logo=\"logo.png\" />\r\n"
        "      <Extensions>\r\n"
        "        <desktop6:Extension Category=\"windows.service\" Executable=\"testsvc1.exe\">\r\n"
        "          <desktop6:Service Name=\"KombuchaTestSvc1\" StartupType=\"manual\" StartAccount=\"localSystem\" />\r\n"
        "        </desktop6:Extension>\r\n"
        "        <desktop6:Extension Category=\"windows.service\" Executable=\"testsvc2.exe\">\r\n"
        "          <desktop6:Service Name=\"KombuchaTestSvc2\" StartupType=\"manual\" StartAccount=\"localService\" />\r\n"
        "        </desktop6:Extension>\r\n"
        "      </Extensions>\r\n"
        "    </Application>\r\n"
        "  </Applications>\r\n"
        "</Package>\r\n";

    static const char x86_manifest[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\"\r\n"
        "         xmlns:uap=\"http://schemas.microsoft.com/appx/manifest/uap/windows10\"\r\n"
        "         xmlns:desktop6=\"http://schemas.microsoft.com/appx/manifest/desktop/windows10/6\">\r\n"
        "  <Identity Name=\"Kombucha.TestBundleApp\" Publisher=\"CN=KombuchaTest\" Version=\"1.2.3.4\" ProcessorArchitecture=\"x86\" />\r\n"
        "  <Properties>\r\n"
        "    <DisplayName>Kombucha Test Bundle App</DisplayName>\r\n"
        "    <PublisherDisplayName>Kombucha Tests</PublisherDisplayName>\r\n"
        "  </Properties>\r\n"
        "  <Applications>\r\n"
        "    <Application Id=\"App\" Executable=\"testapp.exe\" EntryPoint=\"Windows.FullTrustApplication\">\r\n"
        "      <uap:VisualElements DisplayName=\"Kombucha Test Bundle App\" Description=\"Test\" BackgroundColor=\"transparent\" Square44x44Logo=\"logo.png\" Square150x150Logo=\"logo.png\" />\r\n"
        "      <Extensions>\r\n"
        "        <desktop6:Extension Category=\"windows.service\" Executable=\"testsvc1.exe\">\r\n"
        "          <desktop6:Service Name=\"KombuchaTestSvc1\" StartupType=\"manual\" StartAccount=\"localSystem\" />\r\n"
        "        </desktop6:Extension>\r\n"
        "        <desktop6:Extension Category=\"windows.service\" Executable=\"testsvc2.exe\">\r\n"
        "          <desktop6:Service Name=\"KombuchaTestSvc2\" StartupType=\"manual\" StartAccount=\"localService\" />\r\n"
        "        </desktop6:Extension>\r\n"
        "      </Extensions>\r\n"
        "    </Application>\r\n"
        "  </Applications>\r\n"
        "</Package>\r\n";

    static const char bundle_manifest[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n"
        "<Bundle SchemaVersion=\"5.0\" xmlns=\"http://schemas.microsoft.com/appx/2013/bundle\">\r\n"
        "  <Identity Name=\"Kombucha.TestBundleApp\" Publisher=\"CN=KombuchaTest\" Version=\"1.2.3.4\"/>\r\n"
        "  <Packages>\r\n"
        "    <Package Type=\"application\" Version=\"1.2.3.4\" Architecture=\"x64\" FileName=\"TestApp_x64.msix\"/>\r\n"
        "    <Package Type=\"application\" Version=\"1.2.3.4\" Architecture=\"x86\" FileName=\"TestApp_x86.msix\"/>\r\n"
        "  </Packages>\r\n"
        "</Bundle>\r\n";

    static const char payload_txt[] = "Hello from Kombucha MSIXBundle!";
    BYTE *x64_zip = NULL, *x86_zip = NULL, *bundle_zip = NULL;
    size_t x64_sz = 0, x86_sz = 0, bundle_sz = 0;
    WCHAR tmp_dir[MAX_PATH], bundle_path[MAX_PATH], args[MAX_PATH + 64];
    WCHAR pub_id[32] = {0}, full_name[256] = {0}, expected_path[MAX_PATH] = {0};
    UINT32 len;
    DWORD exit_code;
    SYSTEM_INFO si;
    const WCHAR *arch_str;
    LONG rc;
    HRESULT hr;

    GetNativeSystemInfo(&si);
    arch_str = (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) ? L"x64" : L"x86";

    {
        struct zip_build_item items_x64[] =
        {
            { "AppxManifest.xml", (const BYTE *)x64_manifest, sizeof(x64_manifest) - 1, TRUE },
            { "data/hello.txt",   (const BYTE *)payload_txt,  sizeof(payload_txt) - 1,  TRUE },
            { "testapp.exe",      (const BYTE *)"MZ",         2,                        FALSE },
        };
        struct zip_build_item items_x86[] =
        {
            { "AppxManifest.xml", (const BYTE *)x86_manifest, sizeof(x86_manifest) - 1, TRUE },
            { "data/hello.txt",   (const BYTE *)payload_txt,  sizeof(payload_txt) - 1,  TRUE },
            { "testapp.exe",      (const BYTE *)"MZ",         2,                        FALSE },
        };
        ok(build_zip_buffer(items_x64, ARRAY_SIZE(items_x64), &x64_zip, &x64_sz), "build x64 zip\n");
        ok(build_zip_buffer(items_x86, ARRAY_SIZE(items_x86), &x86_zip, &x86_sz), "build x86 zip\n");
    }

    {
        struct zip_build_item bundle_items[] =
        {
            { "TestApp_x64.msix",                    x64_zip,                       x64_sz,                     FALSE },
            { "TestApp_x86.msix",                    x86_zip,                       x86_sz,                     TRUE  },
            { "AppxMetadata/AppxBundleManifest.xml", (const BYTE *)bundle_manifest, sizeof(bundle_manifest) - 1, TRUE },
        };
        ok(build_zip_buffer(bundle_items, ARRAY_SIZE(bundle_items), &bundle_zip, &bundle_sz), "build bundle zip\n");
    }

    GetTempPathW(ARRAY_SIZE(tmp_dir), tmp_dir);
    swprintf(bundle_path, ARRAY_SIZE(bundle_path), L"%sKombuchaTest.msixbundle", tmp_dir);
    ok(write_all(bundle_path, bundle_zip, bundle_sz), "write bundle file\n");

    free(x64_zip);
    free(x86_zip);
    free(bundle_zip);

    /* Compute expected PackageFullName */
    len = ARRAY_SIZE(pub_id);
    rc = PackagePublisherIdFromPublisher(L"CN=KombuchaTest", &len, pub_id);
    ok(rc == ERROR_SUCCESS, "PackagePublisherIdFromPublisher failed: %ld\n", rc);
    swprintf(full_name, ARRAY_SIZE(full_name), L"Kombucha.TestBundleApp_1.2.3.4_%s__%s", arch_str, pub_id);

    /* Test /info */
    swprintf(args, ARRAY_SIZE(args), L"/info \"%s\"", bundle_path);
    exit_code = run_msixinstaller(args);
    ok(exit_code == 0, "msixinstaller /info failed with %lu\n", exit_code);

    /* Test /q /i */
    swprintf(args, ARRAY_SIZE(args), L"/q /i \"%s\"", bundle_path);
    exit_code = run_msixinstaller(args);
    ok(exit_code == 0, "msixinstaller /q /i failed with %lu\n", exit_code);

    /* Verify AppModel APIs discover the installed package */
    len = ARRAY_SIZE(expected_path);
    rc = GetPackagePathByFullName(full_name, &len, expected_path);
    ok(rc == ERROR_SUCCESS, "GetPackagePathByFullName(%s) failed: %ld\n", wine_dbgstr_w(full_name), rc);
    if (rc == ERROR_SUCCESS)
    {
        WCHAR hello_path[MAX_PATH];
        swprintf(hello_path, ARRAY_SIZE(hello_path), L"%s\\data\\hello.txt", expected_path);
        ok(GetFileAttributesW(hello_path) != INVALID_FILE_ATTRIBUTES,
           "Expected extracted file %s to exist\n", wine_dbgstr_w(hello_path));
    }

    /* Verify CheckIsMSIXPackage */
    {
        HRESULT (WINAPI *pCheckIsMSIXPackage)(const WCHAR *, BOOL *);
        BOOL is_msix = FALSE;
        pCheckIsMSIXPackage = (void *)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "CheckIsMSIXPackage");
        if (pCheckIsMSIXPackage)
        {
            hr = pCheckIsMSIXPackage(full_name, &is_msix);
            ok(hr == S_OK && is_msix, "CheckIsMSIXPackage returned hr=%#lx, is_msix=%d\n", hr, is_msix);
        }
    }

    /* Verify appxdeploymentclient IsPackageInstalled */
    {
        HMODULE happx = LoadLibraryW(L"appxdeploymentclient.dll");
        if (happx)
        {
            HRESULT (WINAPI *pIsPackageInstalled)(const WCHAR *, BOOL *);
            BOOL installed = FALSE;
            pIsPackageInstalled = (void *)GetProcAddress(happx, "IsPackageInstalled");
            if (pIsPackageInstalled)
            {
                hr = pIsPackageInstalled(full_name, &installed);
                ok(hr == S_OK && installed, "IsPackageInstalled returned hr=%#lx, installed=%d\n", hr, installed);
            }
            FreeLibrary(happx);
        }
    }

    /* Verify packaged <desktop6:Service> extensions were registered in SCM */
    {
        static const WCHAR * const svc_names[2] = { L"KombuchaTestSvc1", L"KombuchaTestSvc2" };
        SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
        ok(scm != NULL, "OpenSCManagerW failed: %lu\n", GetLastError());
        if (scm)
        {
            size_t s;
            for (s = 0; s < ARRAY_SIZE(svc_names); s++)
            {
                SC_HANDLE hsvc = OpenServiceW(scm, svc_names[s], SERVICE_QUERY_CONFIG);
                ok(hsvc != NULL, "Expected packaged service %s to exist in SCM, err=%lu\n",
                   wine_dbgstr_w(svc_names[s]), GetLastError());
                if (hsvc)
                {
                    DWORD needed = 0;
                    QUERY_SERVICE_CONFIGW *cfg;
                    QueryServiceConfigW(hsvc, NULL, 0, &needed);
                    cfg = needed ? malloc(needed) : NULL;
                    ok(cfg && QueryServiceConfigW(hsvc, cfg, needed, &needed),
                       "QueryServiceConfigW(%s) failed: %lu\n", wine_dbgstr_w(svc_names[s]), GetLastError());
                    if (cfg)
                    {
                        ok(cfg->dwStartType == SERVICE_DEMAND_START,
                           "Expected SERVICE_DEMAND_START, got %lu\n", cfg->dwStartType);
                        ok(cfg->lpBinaryPathName && wcsstr(cfg->lpBinaryPathName, expected_path) != NULL,
                           "Expected binary path %s to contain %s\n",
                           wine_dbgstr_w(cfg->lpBinaryPathName), wine_dbgstr_w(expected_path));
                        free(cfg);
                    }
                    CloseServiceHandle(hsvc);
                }
            }
            CloseServiceHandle(scm);
        }
    }

    /* Test /l */
    exit_code = run_msixinstaller(L"/l");
    ok(exit_code == 0, "msixinstaller /l failed with %lu\n", exit_code);

    /* Test /q /u */
    swprintf(args, ARRAY_SIZE(args), L"/q /u \"%s\"", full_name);
    exit_code = run_msixinstaller(args);
    ok(exit_code == 0, "msixinstaller /q /u failed with %lu\n", exit_code);

    len = ARRAY_SIZE(expected_path);
    rc = GetPackagePathByFullName(full_name, &len, expected_path);
    ok(rc != ERROR_SUCCESS, "Expected package to be removed after uninstall, got %ld\n", rc);

    /* Verify packaged services were unregistered from SCM */
    {
        static const WCHAR * const svc_names[2] = { L"KombuchaTestSvc1", L"KombuchaTestSvc2" };
        SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
        if (scm)
        {
            size_t s;
            for (s = 0; s < ARRAY_SIZE(svc_names); s++)
            {
                SC_HANDLE hsvc = OpenServiceW(scm, svc_names[s], SERVICE_QUERY_CONFIG);
                ok(hsvc == NULL && GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST,
                   "Expected %s to be deleted after uninstall, hsvc=%p err=%lu\n",
                   wine_dbgstr_w(svc_names[s]), hsvc, GetLastError());
                if (hsvc) CloseServiceHandle(hsvc);
            }
            CloseServiceHandle(scm);
        }
    }

    /* Test WinRT Windows.Management.Deployment.PackageManager AddPackageAsync / RemovePackageAsync */
    hr = RoInitialize(RO_INIT_MULTITHREADED);
    if (SUCCEEDED(hr) || hr == S_FALSE)
    {
        HSTRING hcls = NULL, huri_cls = NULL, huri_str = NULL, hfull = NULL;
        IActivationFactory *pm_af = NULL, *uri_af = NULL;
        IInspectable *pm_insp = NULL;
        IPackageManager *pm = NULL;
        IUriRuntimeClassFactory *uri_fac = NULL;
        IUriRuntimeClass *uri = NULL;
        WCHAR uri_buf[MAX_PATH * 2];
        WCHAR *p;

        swprintf(uri_buf, ARRAY_SIZE(uri_buf), L"file:///%s", bundle_path);
        for (p = uri_buf; *p; p++)
            if (*p == '\\') *p = '/';

        WindowsCreateString(RuntimeClass_Windows_Foundation_Uri,
                            wcslen(RuntimeClass_Windows_Foundation_Uri), &huri_cls);
        WindowsCreateString(uri_buf, wcslen(uri_buf), &huri_str);
        WindowsCreateString(RuntimeClass_Windows_Management_Deployment_PackageManager,
                            wcslen(RuntimeClass_Windows_Management_Deployment_PackageManager), &hcls);

        hr = RoGetActivationFactory(huri_cls, &IID_IActivationFactory, (void **)&uri_af);
        ok(hr == S_OK, "RoGetActivationFactory(Uri) failed: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = IActivationFactory_QueryInterface(uri_af, &IID_IUriRuntimeClassFactory, (void **)&uri_fac);
            ok(hr == S_OK, "QI IUriRuntimeClassFactory failed: %#lx\n", hr);
            if (SUCCEEDED(hr))
            {
                hr = IUriRuntimeClassFactory_CreateUri(uri_fac, huri_str, &uri);
                ok(hr == S_OK, "CreateUri failed: %#lx\n", hr);
                IUriRuntimeClassFactory_Release(uri_fac);
            }
            IActivationFactory_Release(uri_af);
        }

        hr = RoGetActivationFactory(hcls, &IID_IActivationFactory, (void **)&pm_af);
        ok(hr == S_OK, "RoGetActivationFactory(PackageManager) failed: %#lx\n", hr);
        if (SUCCEEDED(hr) && uri)
        {
            hr = IActivationFactory_ActivateInstance(pm_af, &pm_insp);
            ok(hr == S_OK, "ActivateInstance(PackageManager) failed: %#lx\n", hr);
            if (SUCCEEDED(hr))
            {
                hr = IInspectable_QueryInterface(pm_insp, &IID_IPackageManager, (void **)&pm);
                ok(hr == S_OK, "QI IPackageManager failed: %#lx\n", hr);
                if (SUCCEEDED(hr))
                {
                    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *op = NULL;
                    IDeploymentResult *res = NULL;
                    HRESULT ext_hr = E_FAIL;

                    hr = IPackageManager_AddPackageAsync(pm, uri, NULL, DeploymentOptions_None, &op);
                    ok(hr == S_OK && op != NULL, "AddPackageAsync failed: %#lx\n", hr);
                    if (SUCCEEDED(hr) && op)
                    {
                        hr = IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_GetResults(op, &res);
                        ok(hr == S_OK && res != NULL, "GetResults failed: %#lx\n", hr);
                        if (SUCCEEDED(hr) && res)
                        {
                            hr = IDeploymentResult_get_ExtendedErrorCode(res, &ext_hr);
                            ok(hr == S_OK && SUCCEEDED(ext_hr), "AddPackageAsync extended error: %#lx\n", ext_hr);
                            IDeploymentResult_Release(res);
                        }
                        IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_Release(op);
                    }

                    len = ARRAY_SIZE(expected_path);
                    rc = GetPackagePathByFullName(full_name, &len, expected_path);
                    ok(rc == ERROR_SUCCESS, "Package should be installed after AddPackageAsync, got %ld\n", rc);

                    WindowsCreateString(full_name, wcslen(full_name), &hfull);
                    op = NULL;
                    hr = IPackageManager_RemovePackageAsync(pm, hfull, &op);
                    ok(hr == S_OK && op != NULL, "RemovePackageAsync failed: %#lx\n", hr);
                    if (SUCCEEDED(hr) && op)
                    {
                        res = NULL;
                        hr = IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_GetResults(op, &res);
                        ok(hr == S_OK && res != NULL, "Remove GetResults failed: %#lx\n", hr);
                        if (SUCCEEDED(hr) && res)
                        {
                            ext_hr = E_FAIL;
                            hr = IDeploymentResult_get_ExtendedErrorCode(res, &ext_hr);
                            ok(hr == S_OK && SUCCEEDED(ext_hr), "RemovePackageAsync extended error: %#lx\n", ext_hr);
                            IDeploymentResult_Release(res);
                        }
                        IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_Release(op);
                    }
                    WindowsDeleteString(hfull);

                    len = ARRAY_SIZE(expected_path);
                    rc = GetPackagePathByFullName(full_name, &len, expected_path);
                    ok(rc != ERROR_SUCCESS, "Package should be removed after RemovePackageAsync, got %ld\n", rc);

                    IPackageManager_Release(pm);
                }
                IInspectable_Release(pm_insp);
            }
            IActivationFactory_Release(pm_af);
        }

        if (uri) IUriRuntimeClass_Release(uri);
        if (hcls) WindowsDeleteString(hcls);
        if (huri_cls) WindowsDeleteString(huri_cls);
        if (huri_str) WindowsDeleteString(huri_str);
        RoUninitialize();
    }

    DeleteFileW(bundle_path);
}

START_TEST(msixinstaller)
{
    test_file_associations();
    test_msixbundle_install_uninstall();
}
