/*
 * Conformance tests for wusa.exe and .NET Framework servicing preflight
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <windows.h>
#include <winsvc.h>
#include <objbase.h>
#include <sddl.h>
#include <fci.h>
#include <initguid.h>
#include <cbsapi.h>

#include "wine/test.h"

#define WU_S_ALREADY_INSTALLED    0x00240006u
#define WU_S_ALREADY_UNINSTALLED  0x00240007u

#ifndef SERVICE_CONFIG_SERVICE_SID_INFO
#define SERVICE_CONFIG_SERVICE_SID_INFO 5
#endif
#ifndef SERVICE_SID_TYPE_UNRESTRICTED
#define SERVICE_SID_TYPE_UNRESTRICTED 0x00000001
#endif

/* ======================== Minimal FCI CAB/MSU Builder ======================== */

static FNFCIALLOC(fci_alloc) { return malloc(cb); }
static FNFCIFREE(fci_free) { free(memory); }

static FNFCIOPEN(fci_open)
{
    HANDLE h;
    DWORD access = 0, disp = OPEN_EXISTING;

    if ((oflag & (_O_RDONLY | _O_WRONLY | _O_RDWR)) == _O_RDONLY)
        access = GENERIC_READ;
    else if (oflag & _O_WRONLY)
        access = GENERIC_WRITE;
    else
        access = GENERIC_READ | GENERIC_WRITE;

    if ((oflag & (_O_CREAT | _O_TRUNC)) == (_O_CREAT | _O_TRUNC))
        disp = CREATE_ALWAYS;
    else if (oflag & _O_CREAT)
        disp = OPEN_ALWAYS;
    else if (oflag & _O_TRUNC)
        disp = TRUNCATE_EXISTING;

    h = CreateFileA(pszFile, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, disp,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        *err = GetLastError();
        return -1;
    }
    return (INT_PTR)h;
}

static FNFCIREAD(fci_read)
{
    DWORD rd = 0;
    if (!ReadFile((HANDLE)hf, memory, cb, &rd, NULL))
    {
        *err = GetLastError();
        return (UINT)-1;
    }
    return rd;
}

static FNFCIWRITE(fci_write)
{
    DWORD wr = 0;
    if (!WriteFile((HANDLE)hf, memory, cb, &wr, NULL))
    {
        *err = GetLastError();
        return (UINT)-1;
    }
    return wr;
}

static FNFCICLOSE(fci_close)
{
    if (!CloseHandle((HANDLE)hf))
    {
        *err = GetLastError();
        return -1;
    }
    return 0;
}

static FNFCISEEK(fci_seek)
{
    DWORD method = (seektype == SEEK_CUR) ? FILE_CURRENT :
                   (seektype == SEEK_END) ? FILE_END : FILE_BEGIN;
    DWORD pos = SetFilePointer((HANDLE)hf, dist, NULL, method);
    if (pos == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR)
    {
        *err = GetLastError();
        return -1;
    }
    return (LONG)pos;
}

static FNFCIDELETE(fci_delete)
{
    if (!DeleteFileA(pszFile))
    {
        *err = GetLastError();
        return -1;
    }
    return 0;
}

static FNFCIGETTEMPFILE(fci_get_temp_file)
{
    char tmp_dir[MAX_PATH], tmp_file[MAX_PATH];
    if (!GetTempPathA(sizeof(tmp_dir), tmp_dir)) return FALSE;
    if (!GetTempFileNameA(tmp_dir, "wus", 0, tmp_file)) return FALSE;
    DeleteFileA(tmp_file);
    if ((int)strlen(tmp_file) + 1 > cbTempName) return FALSE;
    strcpy(pszTempName, tmp_file);
    return TRUE;
}

static FNFCIFILEPLACED(fci_file_placed) { return 0; }
static FNFCIGETNEXTCABINET(fci_next_cab) { return FALSE; }
static FNFCISTATUS(fci_status) { return 0; }

static FNFCIGETOPENINFO(fci_get_open_info)
{
    HANDLE h = CreateFileA(pszName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        *err = GetLastError();
        return -1;
    }
    *pdate = 0;
    *ptime = 0;
    *pattribs = 0;
    return (INT_PTR)h;
}

struct cab_item
{
    const char *disk_path;
    const char *cab_name;
};

static BOOL build_cab_items(const char *cab_dir, const char *cab_name,
                            const struct cab_item *items, UINT count)
{
    CCAB ccab;
    ERF erf;
    HFCI hfci;
    UINT i;
    BOOL ok_all = TRUE;

    memset(&ccab, 0, sizeof(ccab));
    memset(&erf, 0, sizeof(erf));
    ccab.cb = CB_MAX_DISK;
    ccab.cbFolderThresh = CB_MAX_DISK;
    ccab.iCab = 1;
    ccab.iDisk = 1;
    ccab.setID = 4321;
    strcpy(ccab.szDisk, "Disk1");
    strcpy(ccab.szCab, cab_name);
    snprintf(ccab.szCabPath, sizeof(ccab.szCabPath), "%s\\", cab_dir);

    hfci = FCICreate(&erf, fci_file_placed, fci_alloc, fci_free,
                     fci_open, fci_read, fci_write, fci_close,
                     fci_seek, fci_delete, fci_get_temp_file, &ccab, NULL);
    if (!hfci) return FALSE;

    for (i = 0; i < count && ok_all; i++)
    {
        ok_all = FCIAddFile(hfci, (char *)items[i].disk_path, (char *)items[i].cab_name,
                            FALSE, fci_next_cab, fci_status, fci_get_open_info, tcompTYPE_MSZIP);
    }
    if (ok_all)
        ok_all = FCIFlushCabinet(hfci, FALSE, fci_next_cab, fci_status);
    FCIDestroy(hfci);
    return ok_all;
}

static BOOL write_text_file(const char *path, const char *content)
{
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD wr = 0;
    BOOL ret;

    if (h == INVALID_HANDLE_VALUE) return FALSE;
    ret = WriteFile(h, content, (DWORD)strlen(content), &wr, NULL);
    CloseHandle(h);
    return ret && wr == strlen(content);
}

static void remove_dir_tree_a(const char *dir)
{
    WIN32_FIND_DATAA fd;
    char pat[MAX_PATH], child[MAX_PATH];
    HANDLE h;

    snprintf(pat, sizeof(pat), "%s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            snprintf(child, sizeof(child), "%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                remove_dir_tree_a(child);
            else
                DeleteFileA(child);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

static BOOL build_synthetic_msu(const char *work_dir, const char *kb_digits,
                                const char *reg_subkey, const char *arch,
                                char *out_msu_path, size_t out_len)
{
    char mum_path[MAX_PATH], comp_path[MAX_PATH], xml_path[MAX_PATH];
    char cab_name[128], xml_name[128], msu_name[128], cab_path[MAX_PATH];
    char mum_buf[2048], comp_buf[2048], xml_buf[2048];
    struct cab_item inner_items[2], outer_items[2];

    snprintf(mum_path, sizeof(mum_path), "%s\\update.mum", work_dir);
    snprintf(comp_path, sizeof(comp_path), "%s\\component.manifest", work_dir);
    snprintf(xml_name, sizeof(xml_name), "Windows10.0-KB%s.xml", kb_digits);
    snprintf(cab_name, sizeof(cab_name), "Windows10.0-KB%s.cab", kb_digits);
    snprintf(msu_name, sizeof(msu_name), "Windows10.0-KB%s.msu", kb_digits);
    snprintf(xml_path, sizeof(xml_path), "%s\\%s", work_dir, xml_name);
    snprintf(cab_path, sizeof(cab_path), "%s\\%s", work_dir, cab_name);
    snprintf(out_msu_path, out_len, "%s\\%s", work_dir, msu_name);

    snprintf(mum_buf, sizeof(mum_buf),
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v3\" manifestVersion=\"1.0\"\r\n"
        "          displayName=\"Wine Test KB%s\">\r\n"
        "  <assemblyIdentity name=\"Package_for_KB%s\" version=\"10.0.1.0\"\r\n"
        "                    processorArchitecture=\"%s\" language=\"neutral\"\r\n"
        "                    publicKeyToken=\"31bf3856ad364e35\"/>\r\n"
        "  <package identifier=\"KB%s\" releaseType=\"Update\">\r\n"
        "    <update name=\"KB%s_Update\">\r\n"
        "      <component>\r\n"
        "        <assemblyIdentity name=\"WineWusaTestComp_%s\" version=\"10.0.1.0\"\r\n"
        "                          processorArchitecture=\"%s\" language=\"neutral\"\r\n"
        "                          publicKeyToken=\"31bf3856ad364e35\"/>\r\n"
        "      </component>\r\n"
        "    </update>\r\n"
        "  </package>\r\n"
        "</assembly>\r\n",
        kb_digits, kb_digits, arch, kb_digits, kb_digits, kb_digits, arch);

    snprintf(comp_buf, sizeof(comp_buf),
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v3\" manifestVersion=\"1.0\">\r\n"
        "  <assemblyIdentity name=\"WineWusaTestComp_%s\" version=\"10.0.1.0\"\r\n"
        "                    processorArchitecture=\"%s\" language=\"neutral\"\r\n"
        "                    publicKeyToken=\"31bf3856ad364e35\"/>\r\n"
        "  <registryKeys>\r\n"
        "    <registryKey keyName=\"HKEY_LOCAL_MACHINE\\%s\">\r\n"
        "      <registryValue name=\"TestString\" valueType=\"REG_SZ\" value=\"WusaWorks_%s\"/>\r\n"
        "      <registryValue name=\"TestDword\" valueType=\"REG_DWORD\" value=\"12345678\"/>\r\n"
        "    </registryKey>\r\n"
        "  </registryKeys>\r\n"
        "</assembly>\r\n",
        kb_digits, arch, reg_subkey, kb_digits);

    snprintf(xml_buf, sizeof(xml_buf),
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<unattend xmlns=\"urn:schemas-microsoft-com:unattend\">\r\n"
        "  <servicing>\r\n"
        "    <package action=\"install\">\r\n"
        "      <assemblyIdentity name=\"Package_for_KB%s\" version=\"10.0.1.0\"\r\n"
        "                        processorArchitecture=\"%s\" language=\"neutral\"\r\n"
        "                        publicKeyToken=\"31bf3856ad364e35\"/>\r\n"
        "      <source location=\"%%configsetroot%%\\%s\"/>\r\n"
        "    </package>\r\n"
        "  </servicing>\r\n"
        "</unattend>\r\n",
        kb_digits, arch, cab_name);

    if (!write_text_file(mum_path, mum_buf)) return FALSE;
    if (!write_text_file(comp_path, comp_buf)) return FALSE;
    if (!write_text_file(xml_path, xml_buf)) return FALSE;

    inner_items[0].disk_path = mum_path;
    inner_items[0].cab_name = "update.mum";
    inner_items[1].disk_path = comp_path;
    inner_items[1].cab_name = "component.manifest";
    if (!build_cab_items(work_dir, cab_name, inner_items, 2)) return FALSE;

    outer_items[0].disk_path = cab_path;
    outer_items[0].cab_name = cab_name;
    outer_items[1].disk_path = xml_path;
    outer_items[1].cab_name = xml_name;
    return build_cab_items(work_dir, msu_name, outer_items, 2);
}

static BOOL run_wusa(const WCHAR *args, DWORD *exit_code)
{
    WCHAR sysdir[MAX_PATH], cmd[1024];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    DWORD wait_res;

    GetSystemDirectoryW(sysdir, ARRAY_SIZE(sysdir));
    if (args && args[0])
        swprintf(cmd, ARRAY_SIZE(cmd), L"\"%s\\wusa.exe\" %s", sysdir, args);
    else
        swprintf(cmd, ARRAY_SIZE(cmd), L"\"%s\\wusa.exe\"", sysdir);

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));

    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        ok(0, "CreateProcessW(%s) failed: %lu\n", wine_dbgstr_w(cmd), GetLastError());
        return FALSE;
    }

    wait_res = WaitForSingleObject(pi.hProcess, 30000);
    ok(wait_res == WAIT_OBJECT_0, "wusa.exe timed out (%lu) for %s\n", wait_res, wine_dbgstr_w(args));
    if (wait_res != WAIT_OBJECT_0)
        TerminateProcess(pi.hProcess, 1);

    *exit_code = 0xdeadbeef;
    GetExitCodeProcess(pi.hProcess, exit_code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return wait_res == WAIT_OBJECT_0;
}

static void test_wusa_cli_validation(void)
{
    DWORD code = 0;

    if (run_wusa(L"", &code))
        ok(code == (DWORD)E_INVALIDARG, "no args: got %#lx\n", code);

    if (run_wusa(L"/? /quiet", &code))
        ok(code == 1, "/?: got %#lx\n", code);

    if (run_wusa(L"-HELP -QUIET", &code))
        ok(code == 1, "-HELP: got %#lx\n", code);

    if (run_wusa(L"C:\\nonexistent_wine_wusa_9999.msu /quiet /norestart", &code))
        ok(code == (DWORD)HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND),
           "missing msu: got %#lx\n", code);

    if (run_wusa(L"dummy.msu /forcerestart", &code))
        ok(code == (DWORD)E_INVALIDARG, "/forcerestart without /quiet: got %#lx\n", code);

    if (run_wusa(L"dummy.msu /warnrestart:30", &code))
        ok(code == (DWORD)E_INVALIDARG, "/warnrestart without /quiet: got %#lx\n", code);

    if (run_wusa(L"dummy.msu /quiet /promptrestart", &code))
        ok(code == (DWORD)E_INVALIDARG, "/quiet /promptrestart: got %#lx\n", code);

    if (run_wusa(L"dummy.msu /quiet /norestart /forcerestart", &code))
        ok(code == (DWORD)E_INVALIDARG, "/norestart /forcerestart: got %#lx\n", code);

    if (run_wusa(L"dummy.msu /quiet /norestart /norestart", &code))
        ok(code == (DWORD)E_INVALIDARG, "duplicate /norestart: got %#lx\n", code);

    if (run_wusa(L"/kb:123456", &code))
        ok(code == (DWORD)E_INVALIDARG, "/kb without /uninstall: got %#lx\n", code);

    if (run_wusa(L"/uninstall /kb:abc /quiet", &code))
        ok(code == (DWORD)E_INVALIDARG, "non-numeric /kb: got %#lx\n", code);

    if (run_wusa(L"dummy.msu /extract: /quiet", &code))
        ok(code == (DWORD)E_INVALIDARG, "empty /extract: got %#lx\n", code);

    if (run_wusa(L"dummy.msu /unknownswitch /quiet", &code))
        ok(code == (DWORD)E_INVALIDARG, "unknown switch: got %#lx\n", code);
}

static void test_wusa_msu_install_and_idempotency(void)
{
    char tmp_root[MAX_PATH], work_dir[MAX_PATH], extract_dir[MAX_PATH], msu_pathA[MAX_PATH];
    char extracted_cab[MAX_PATH], extracted_xml[MAX_PATH], log_pathA[MAX_PATH];
    WCHAR msu_pathW[MAX_PATH], extract_dirW[MAX_PATH], log_pathW[MAX_PATH], args[1024];
    DWORD code = 0, val = 0, type = 0, sz;
    WCHAR str_val[64];
    HKEY hkey;

    /* Clean any prior state */
    RegDeleteKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineWusaTest", KEY_WOW64_64KEY, 0);
    RegDeleteKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineWusaTest32", KEY_WOW64_32KEY, 0);
    run_wusa(L"/uninstall /kb:9998881 /quiet /norestart", &code);
    run_wusa(L"/uninstall /kb:9998883 /quiet /norestart", &code);

    GetTempPathA(sizeof(tmp_root), tmp_root);
    snprintf(work_dir, sizeof(work_dir), "%swusa_test_%lu", tmp_root, (unsigned long)GetCurrentProcessId());
    snprintf(extract_dir, sizeof(extract_dir), "%s\\extracted", work_dir);
    snprintf(log_pathA, sizeof(log_pathA), "%s\\wusa.log", work_dir);
    CreateDirectoryA(work_dir, NULL);

    ok(build_synthetic_msu(work_dir, "9998881", "SOFTWARE\\WineWusaTest", "msil",
                           msu_pathA, sizeof(msu_pathA)),
       "failed to build synthetic MSU\n");

    MultiByteToWideChar(CP_ACP, 0, msu_pathA, -1, msu_pathW, ARRAY_SIZE(msu_pathW));
    MultiByteToWideChar(CP_ACP, 0, extract_dir, -1, extract_dirW, ARRAY_SIZE(extract_dirW));
    MultiByteToWideChar(CP_ACP, 0, log_pathA, -1, log_pathW, ARRAY_SIZE(log_pathW));

    /* 1. /extract:<dir> */
    swprintf(args, ARRAY_SIZE(args), L"\"%s\" /extract:\"%s\" /quiet", msu_pathW, extract_dirW);
    if (run_wusa(args, &code))
    {
        ok(code == 0, "/extract exit code %#lx\n", code);
        snprintf(extracted_cab, sizeof(extracted_cab), "%s\\Windows10.0-KB9998881.cab", extract_dir);
        snprintf(extracted_xml, sizeof(extracted_xml), "%s\\Windows10.0-KB9998881.xml", extract_dir);
        ok(GetFileAttributesA(extracted_cab) != INVALID_FILE_ATTRIBUTES, "extracted .cab missing\n");
        ok(GetFileAttributesA(extracted_xml) != INVALID_FILE_ATTRIBUTES, "extracted .xml missing\n");
    }

    /* 2. Install with mixed-case switches + /log: and verify REG_DWORD fix! */
    swprintf(args, ARRAY_SIZE(args), L"\"%s\" /QUIET /NoRestart /log:\"%s\"", msu_pathW, log_pathW);
    if (run_wusa(args, &code))
    {
        ok(code == 0 || code == ERROR_SUCCESS_REBOOT_REQUIRED,
           "install msu exit code %#lx\n", code);
    }

    ok(GetFileAttributesA(log_pathA) != INVALID_FILE_ATTRIBUTES, "wusa log file not created\n");

    ok(!RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineWusaTest", 0, KEY_READ | KEY_WOW64_64KEY, &hkey),
       "HKLM\\SOFTWARE\\WineWusaTest not created\n");
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineWusaTest", 0, KEY_READ | KEY_WOW64_64KEY, &hkey))
    {
        sz = sizeof(str_val);
        ok(!RegQueryValueExW(hkey, L"TestString", NULL, &type, (BYTE *)str_val, &sz),
           "TestString missing\n");
        ok(type == REG_SZ && !wcscmp(str_val, L"WusaWorks_9998881"),
           "unexpected TestString type=%lu val=%s\n", type, wine_dbgstr_w(str_val));

        sz = sizeof(val);
        val = 0;
        ok(!RegQueryValueExW(hkey, L"TestDword", NULL, &type, (BYTE *)&val, &sz),
           "TestDword missing\n");
        ok(type == REG_DWORD && val == 0x12345678,
           "REG_DWORD bug! expected 0x12345678, got %#lx (type=%lu)\n", val, type);
        RegCloseKey(hkey);
    }

    /* 3. Idempotency: re-run must return WU_S_ALREADY_INSTALLED (2359302) */
    swprintf(args, ARRAY_SIZE(args), L"\"%s\" /quiet /norestart", msu_pathW);
    if (run_wusa(args, &code))
        ok(code == WU_S_ALREADY_INSTALLED, "re-install expected 2359302 (0x240006), got %#lx\n", code);

    /* 4. /uninstall by .msu path + already-uninstalled */
    swprintf(args, ARRAY_SIZE(args), L"/uninstall \"%s\" /quiet /norestart", msu_pathW);
    if (run_wusa(args, &code))
        ok(code == 0, "/uninstall by msu: got %#lx\n", code);

    if (run_wusa(args, &code))
        ok(code == WU_S_ALREADY_UNINSTALLED, "second /uninstall expected 2359303, got %#lx\n", code);

    /* 5. Re-install, then /uninstall by /kb:<digits> */
    swprintf(args, ARRAY_SIZE(args), L"\"%s\" /quiet /norestart", msu_pathW);
    if (run_wusa(args, &code))
        ok(code == 0 || code == ERROR_SUCCESS_REBOOT_REQUIRED, "re-install after uninstall: %#lx\n", code);

    if (run_wusa(L"/uninstall /kb:9998881 /quiet /norestart", &code))
        ok(code == 0, "/uninstall /kb:9998881: got %#lx\n", code);

    if (run_wusa(L"/uninstall /kb:9998881 /quiet /norestart", &code))
        ok(code == WU_S_ALREADY_UNINSTALLED, "second /uninstall /kb: got %#lx\n", code);

    /* 6. Verify x86 component writes to 32-bit WOW6432Node view with exact REG_DWORD */
    if (build_synthetic_msu(work_dir, "9998883", "SOFTWARE\\WineWusaTest32", "x86",
                            msu_pathA, sizeof(msu_pathA)))
    {
        MultiByteToWideChar(CP_ACP, 0, msu_pathA, -1, msu_pathW, ARRAY_SIZE(msu_pathW));
        swprintf(args, ARRAY_SIZE(args), L"\"%s\" /quiet /norestart", msu_pathW);
        if (run_wusa(args, &code))
            ok(code == 0 || code == ERROR_SUCCESS_REBOOT_REQUIRED, "x86 msu install: %#lx\n", code);

        if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineWusaTest32", 0, KEY_READ | KEY_WOW64_32KEY, &hkey))
        {
            sz = sizeof(val);
            val = 0;
            ok(!RegQueryValueExW(hkey, L"TestDword", NULL, &type, (BYTE *)&val, &sz) &&
               type == REG_DWORD && val == 0x12345678,
               "x86 TestDword mismatch: type=%lu val=%#lx\n", type, val);
            RegCloseKey(hkey);
        }
        else
            ok(0, "HKLM\\SOFTWARE\\WineWusaTest32 (WOW64_32KEY) not created\n");

        run_wusa(L"/uninstall /kb:9998883 /quiet /norestart", &code);
        ok(code == 0, "x86 cleanup uninstall: %#lx\n", code);
    }

    RegDeleteKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineWusaTest", KEY_WOW64_64KEY, 0);
    RegDeleteKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineWusaTest32", KEY_WOW64_32KEY, 0);
    remove_dir_tree_a(work_dir);
}

static void test_dotnet_preflight_e2e(void)
{
    HKEY hkey = NULL;
    LONG reg_res;
    BYTE sid_buf[SECURITY_MAX_SID_SIZE];
    DWORD sid_sz = sizeof(sid_buf), dom_sz = 64;
    WCHAR dom[64], *sid_str = NULL;
    SID_NAME_USE use = SidTypeUnknown;
    SC_HANDLE scm, svc;
    DWORD sid_type = 0;
    SERVICE_STATUS_PROCESS ssp;
    DWORD needed = 0, i, code = 0;
    ICbsSession *session = NULL;
    ICbsIdentity *id = NULL;
    IUnknown *pkg_unk = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUpdate *upd = NULL;
    CbsInstallState cur_st = CbsInstallStateAbsent, int_st = CbsInstallStateAbsent, req_st = CbsInstallStateAbsent;
    char tmp_root[MAX_PATH], work_dir[MAX_PATH], msu_pathA[MAX_PATH];
    WCHAR msu_pathW[MAX_PATH], args[1024];
    HRESULT hr;

    /* 1. CBS\RebootPending MUST NOT exist */
    reg_res = RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\RebootPending",
                            0, KEY_READ | KEY_WOW64_64KEY, &hkey);
    ok(reg_res == ERROR_FILE_NOT_FOUND, "CBS\\RebootPending should not exist, err=%ld\n", reg_res);
    if (hkey) RegCloseKey(hkey);

    /* 2. NT SERVICE\TrustedInstaller SID resolution */
    ok(LookupAccountNameW(NULL, L"NT SERVICE\\TrustedInstaller", (PSID)sid_buf, &sid_sz,
                          dom, &dom_sz, &use),
       "LookupAccountNameW(TrustedInstaller) failed: %lu\n", GetLastError());
    ok(ConvertSidToStringSidW((PSID)sid_buf, &sid_str), "ConvertSidToStringSidW failed\n");
    if (sid_str)
    {
        ok(!wcscmp(sid_str, L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464"),
           "unexpected TrustedInstaller SID %s\n", wine_dbgstr_w(sid_str));
        LocalFree(sid_str);
    }

    /* 3. SCM TrustedInstaller preflight */
    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    ok(scm != NULL, "OpenSCManagerW failed: %lu\n", GetLastError());
    if (scm)
    {
        svc = OpenServiceW(scm, L"TrustedInstaller",
                           SERVICE_QUERY_CONFIG | SERVICE_QUERY_STATUS | SERVICE_START | SERVICE_STOP);
        ok(svc != NULL, "OpenServiceW(TrustedInstaller) failed: %lu\n", GetLastError());
        if (svc)
        {
            sid_type = 0;
            ok(QueryServiceConfig2W(svc, SERVICE_CONFIG_SERVICE_SID_INFO,
                                    (BYTE *)&sid_type, sizeof(sid_type), &needed),
               "QueryServiceConfig2W(SERVICE_SID_INFO) failed: %lu\n", GetLastError());
            ok(sid_type == SERVICE_SID_TYPE_UNRESTRICTED,
               "expected SERVICE_SID_TYPE_UNRESTRICTED, got %lu\n", sid_type);

            if (!StartServiceW(svc, 0, NULL))
            {
                DWORD err = GetLastError();
                ok(err == ERROR_SERVICE_ALREADY_RUNNING, "StartServiceW failed: %lu\n", err);
            }
            for (i = 0; i < 100; i++)
            {
                if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, (BYTE *)&ssp, sizeof(ssp), &needed) &&
                    ssp.dwCurrentState == SERVICE_RUNNING)
                    break;
                Sleep(50);
            }
            ok(ssp.dwCurrentState == SERVICE_RUNNING, "TrustedInstaller not running: %lu\n", ssp.dwCurrentState);
            CloseServiceHandle(svc);
        }
        CloseServiceHandle(scm);
    }

    /* 4. COM LocalService CLSID_CbsSession + NetFx3 / NetFx4-AdvSrvs query */
    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ok(SUCCEEDED(hr), "CoInitializeEx: %#lx\n", hr);

    hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER,
                          &IID_ICbsSession, (void **)&session);
    ok(hr == S_OK, "CoCreateInstance(CLSID_CbsSession): %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = ICbsSession_Initialize(session, 0, L"DotNetPreflightTest", NULL, NULL);
        ok(hr == S_OK, "ICbsSession::Initialize: %#lx\n", hr);

        hr = ICbsSession_CreateCbsIdentity(session, &id);
        ok(hr == S_OK, "CreateCbsIdentity: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = ICbsIdentity_LoadFromStringId(id, L"@Foundation");
            ok(hr == S_OK, "LoadFromStringId(@Foundation): %#lx\n", hr);

            hr = ICbsSession_OpenPackage(session, 0, id, NULL, &pkg_unk);
            ok(hr == S_OK, "OpenPackage(@Foundation): %#lx\n", hr);
            if (SUCCEEDED(hr))
            {
                hr = IUnknown_QueryInterface(pkg_unk, &IID_ICbsPackage, (void **)&pkg);
                ok(hr == S_OK, "QI(ICbsPackage): %#lx\n", hr);
                if (SUCCEEDED(hr))
                {
                    hr = ICbsPackage_GetUpdate(pkg, L"NetFx3", &upd);
                    ok(hr == S_OK, "GetUpdate(NetFx3): %#lx\n", hr);
                    if (SUCCEEDED(hr))
                    {
                        hr = ICbsUpdate_GetInstallState(upd, &cur_st, &int_st, &req_st);
                        ok(hr == S_OK, "NetFx3 GetInstallState: %#lx\n", hr);
                        ICbsUpdate_Release(upd);
                    }

                    upd = NULL;
                    hr = ICbsPackage_GetUpdate(pkg, L"NetFx4-AdvSrvs", &upd);
                    ok(hr == S_OK, "GetUpdate(NetFx4-AdvSrvs): %#lx\n", hr);
                    if (SUCCEEDED(hr))
                    {
                        hr = ICbsUpdate_GetInstallState(upd, &cur_st, &int_st, &req_st);
                        ok(hr == S_OK, "NetFx4-AdvSrvs GetInstallState: %#lx\n", hr);
                        ICbsUpdate_Release(upd);
                    }

                    ICbsPackage_Release(pkg);
                }
                IUnknown_Release(pkg_unk);
            }
            ICbsIdentity_Release(id);
        }
        ICbsSession_Release(session);
    }
    CoUninitialize();

    /* 5. Mock prerequisite MSU install + idempotency via wusa.exe */
    run_wusa(L"/uninstall /kb:9998882 /quiet /norestart", &code);
    GetTempPathA(sizeof(tmp_root), tmp_root);
    snprintf(work_dir, sizeof(work_dir), "%sdotnet_prereq_%lu", tmp_root, (unsigned long)GetCurrentProcessId());
    CreateDirectoryA(work_dir, NULL);

    if (build_synthetic_msu(work_dir, "9998882", "SOFTWARE\\WineDotNetPrereqTest", "msil",
                            msu_pathA, sizeof(msu_pathA)))
    {
        MultiByteToWideChar(CP_ACP, 0, msu_pathA, -1, msu_pathW, ARRAY_SIZE(msu_pathW));
        swprintf(args, ARRAY_SIZE(args), L"\"%s\" /quiet /norestart", msu_pathW);
        if (run_wusa(args, &code))
            ok(code == 0 || code == ERROR_SUCCESS_REBOOT_REQUIRED, "prereq install: %#lx\n", code);
        if (run_wusa(args, &code))
            ok(code == WU_S_ALREADY_INSTALLED, "prereq re-install expected 2359302, got %#lx\n", code);

        run_wusa(L"/uninstall /kb:9998882 /quiet /norestart", &code);
        ok(code == 0, "prereq cleanup uninstall: %#lx\n", code);
    }
    else
    {
        ok(0, "failed to build prereq MSU\n");
    }

    RegDeleteKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WineDotNetPrereqTest", KEY_WOW64_64KEY, 0);
    remove_dir_tree_a(work_dir);
}

START_TEST(wusa)
{
    test_wusa_cli_validation();
    test_wusa_msu_install_and_idempotency();
    test_dotnet_preflight_e2e();
}
