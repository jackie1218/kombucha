/*
 * Kombucha MSIX / AppX / MSIXBundle Installer (msixinstaller.exe)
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

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <objbase.h>

#include "install.h"
#include "resource.h"
#include "wine/debug.h"

#define WM_INSTALL_PROGRESS (WM_APP + 1)
#define WM_INSTALL_DONE     (WM_APP + 2)

enum cli_action
{
    ACT_INSTALL = 0,
    ACT_UNINSTALL,
    ACT_LIST,
    ACT_INFO,
    ACT_HELP,
};

struct gui_state
{
    HWND                        hwnd;
    struct msix_package_summary summary;
    UINT32                      target_arch;
    BOOL                        exact_arch;
    BOOL                        installing;
    BOOL                        installed_ok;
    HRESULT                     install_hr;
    HFONT                       title_font;
};

static void write_stdout(const WCHAR *msg)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written;
    int wlen;

    if (!msg || !*msg) return;
    wlen = lstrlenW(msg);
    if (h != INVALID_HANDLE_VALUE && h != NULL)
    {
        if (WriteConsoleW(h, msg, (DWORD)wlen, &written, NULL))
            return;
        {
            int ulen = WideCharToMultiByte(CP_UTF8, 0, msg, wlen, NULL, 0, NULL, NULL);
            if (ulen > 0)
            {
                char *utf8 = malloc((size_t)ulen);
                if (utf8)
                {
                    WideCharToMultiByte(CP_UTF8, 0, msg, wlen, utf8, ulen, NULL, NULL);
                    if (WriteFile(h, utf8, (DWORD)ulen, &written, NULL))
                    {
                        free(utf8);
                        return;
                    }
                    free(utf8);
                }
            }
        }
    }
    MESSAGE("%ls", msg);
}

static void print_fmt(const WCHAR *fmt, ...)
{
    WCHAR buf[2048];
    va_list args;

    va_start(args, fmt);
    vswprintf(buf, ARRAY_SIZE(buf), fmt, args);
    va_end(args);
    write_stdout(buf);
}

static void print_usage(BOOL quiet)
{
    static const WCHAR usage[] =
        L"Kombucha MSIX / AppX Package Installer\n\n"
        L"Usage:\n"
        L"  msixinstaller.exe [/i] <package> [/q] [/arch <arch>]\n"
        L"  msixinstaller.exe /u <PackageFullName> [/q] [/preserve-data]\n"
        L"  msixinstaller.exe /info <package> [/arch <arch>]\n"
        L"  msixinstaller.exe /l\n\n"
        L"Options:\n"
        L"  /i <path>         Install .msixbundle, .msix, .appxbundle, .appx, or AppxManifest.xml\n"
        L"  /u <full_name>    Uninstall an installed package by PackageFullName\n"
        L"  /info <path>      Inspect package or bundle metadata without installing\n"
        L"  /l, /list         List installed AppX/MSIX packages\n"
        L"  /q, /quiet        Quiet / unattended mode (no GUI)\n"
        L"  /arch <arch>      Target architecture (x64, x86, arm64, arm, neutral)\n"
        L"  /preserve-data    Keep application data when uninstalling\n"
        L"  /?, /h            Show this help message\n";

    if (quiet || GetStdHandle(STD_OUTPUT_HANDLE) != INVALID_HANDLE_VALUE)
        write_stdout(usage);
    if (!quiet)
        MessageBoxW(NULL, usage, L"Kombucha MSIX Installer", MB_OK | MB_ICONINFORMATION);
}

static void format_hr_message(HRESULT hr, WCHAR *out, size_t cap)
{
    WCHAR *sysmsg = NULL;
    DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;

    if (FormatMessageW(flags, NULL, (DWORD)hr, 0, (LPWSTR)&sysmsg, 0, NULL) && sysmsg)
    {
        size_t len = wcslen(sysmsg);
        while (len > 0 && (sysmsg[len - 1] == '\r' || sysmsg[len - 1] == '\n'))
            sysmsg[--len] = 0;
        swprintf(out, cap, L"%s (0x%08lx)", sysmsg, (unsigned long)hr);
        LocalFree(sysmsg);
    }
    else
    {
        swprintf(out, cap, L"Error 0x%08lx", (unsigned long)hr);
    }
}

static void gui_progress_cb(void *ctx, const WCHAR *status, int percent)
{
    struct gui_state *st = ctx;
    WCHAR *copy = status ? wcsdup(status) : NULL;
    PostMessageW(st->hwnd, WM_INSTALL_PROGRESS, (WPARAM)percent, (LPARAM)copy);
}

static DWORD WINAPI install_worker_thread(LPVOID param)
{
    struct gui_state *st = param;
    struct msix_package_summary installed;
    HRESULT hr;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    memset(&installed, 0, sizeof(installed));
    hr = msix_install_package(st->summary.source_path, st->target_arch, st->exact_arch,
                              gui_progress_cb, st, &installed);
    if (SUCCEEDED(hr))
    {
        msix_free_summary(&st->summary);
        st->summary = installed;
    }
    st->install_hr = hr;
    CoUninitialize();

    PostMessageW(st->hwnd, WM_INSTALL_DONE, (WPARAM)hr, 0);
    return 0;
}

static void populate_dialog(HWND hwnd, struct gui_state *st)
{
    WCHAR ver_arch[128];
    WCHAR pkg_type[320];

    SetDlgItemTextW(hwnd, IDC_APP_TITLE, st->summary.display_name);
    SetDlgItemTextW(hwnd, IDC_PUBLISHER_VALUE,
                    st->summary.publisher_display_name[0] ? st->summary.publisher_display_name : L"Unknown");

    swprintf(ver_arch, ARRAY_SIZE(ver_arch), L"%s (%s)",
             st->summary.version_str, st->summary.arch_str);
    SetDlgItemTextW(hwnd, IDC_VERSION_VALUE, ver_arch);

    if (st->summary.is_bundle)
    {
        swprintf(pkg_type, ARRAY_SIZE(pkg_type), L"%s Bundle (%s)",
                 st->summary.is_msix ? L"MSIX" : L"AppX", st->summary.selected_inner_name);
    }
    else
    {
        swprintf(pkg_type, ARRAY_SIZE(pkg_type), L"%s Package",
                 st->summary.is_msix ? L"MSIX" : L"AppX");
    }
    SetDlgItemTextW(hwnd, IDC_TYPE_VALUE, pkg_type);
    SetDlgItemTextW(hwnd, IDC_LOCATION_VALUE, st->summary.install_dir);

    if (st->summary.already_installed)
    {
        SetDlgItemTextW(hwnd, IDC_BTN_INSTALL, L"Reinstall");
        SetDlgItemTextW(hwnd, IDC_STATUS_TEXT, L"Package is already installed. Click Reinstall to update.");
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_LAUNCH), st->summary.primary_exe[0] != 0);
    }
    else
    {
        SetDlgItemTextW(hwnd, IDC_BTN_INSTALL, L"Install");
        SetDlgItemTextW(hwnd, IDC_STATUS_TEXT, L"Ready to install.");
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_LAUNCH), FALSE);
    }
    SendDlgItemMessageW(hwnd, IDC_PROGRESS_BAR, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    SendDlgItemMessageW(hwnd, IDC_PROGRESS_BAR, PBM_SETPOS, 0, 0);
}

static INT_PTR CALLBACK install_dlg_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    struct gui_state *st = (struct gui_state *)GetWindowLongPtrW(hwnd, DWLP_USER);

    switch (msg)
    {
    case WM_INITDIALOG:
    {
        LOGFONTW lf;
        HFONT base_font;
        HICON hicon;

        st = (struct gui_state *)lp;
        st->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, DWLP_USER, (LONG_PTR)st);

        hicon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_MSIXINSTALLER));
        if (hicon)
        {
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hicon);
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hicon);
        }

        base_font = (HFONT)SendDlgItemMessageW(hwnd, IDC_APP_TITLE, WM_GETFONT, 0, 0);
        if (base_font && GetObjectW(base_font, sizeof(lf), &lf))
        {
            lf.lfWeight = FW_BOLD;
            lf.lfHeight = (lf.lfHeight * 4) / 3;
            st->title_font = CreateFontIndirectW(&lf);
            if (st->title_font)
                SendDlgItemMessageW(hwnd, IDC_APP_TITLE, WM_SETFONT, (WPARAM)st->title_font, TRUE);
        }

        populate_dialog(hwnd, st);
        return TRUE;
    }

    case WM_INSTALL_PROGRESS:
    {
        WCHAR *text = (WCHAR *)lp;
        SendDlgItemMessageW(hwnd, IDC_PROGRESS_BAR, PBM_SETPOS, wp, 0);
        if (text)
        {
            SetDlgItemTextW(hwnd, IDC_STATUS_TEXT, text);
            free(text);
        }
        return TRUE;
    }

    case WM_INSTALL_DONE:
    {
        HRESULT hr = (HRESULT)wp;
        st->installing = FALSE;
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_CLOSE), TRUE);
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_INSTALL), TRUE);

        if (SUCCEEDED(hr))
        {
            st->installed_ok = TRUE;
            SendDlgItemMessageW(hwnd, IDC_PROGRESS_BAR, PBM_SETPOS, 100, 0);
            SetDlgItemTextW(hwnd, IDC_STATUS_TEXT, L"Installation completed successfully.");
            SetDlgItemTextW(hwnd, IDC_BTN_INSTALL, L"Reinstall");
            EnableWindow(GetDlgItem(hwnd, IDC_BTN_LAUNCH), st->summary.primary_exe[0] != 0);
        }
        else
        {
            WCHAR errmsg[512];
            format_hr_message(hr, errmsg, ARRAY_SIZE(errmsg));
            SetDlgItemTextW(hwnd, IDC_STATUS_TEXT, errmsg);
            MessageBoxW(hwnd, errmsg, L"MSIX Installation Failed", MB_OK | MB_ICONERROR);
        }
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wp))
        {
        case IDC_BTN_INSTALL:
            if (!st->installing)
            {
                HANDLE ht;
                st->installing = TRUE;
                EnableWindow(GetDlgItem(hwnd, IDC_BTN_INSTALL), FALSE);
                EnableWindow(GetDlgItem(hwnd, IDC_BTN_LAUNCH), FALSE);
                EnableWindow(GetDlgItem(hwnd, IDC_BTN_CLOSE), FALSE);
                SetDlgItemTextW(hwnd, IDC_STATUS_TEXT, L"Starting installation...");
                ht = CreateThread(NULL, 0, install_worker_thread, st, 0, NULL);
                if (ht) CloseHandle(ht);
                else
                {
                    st->installing = FALSE;
                    EnableWindow(GetDlgItem(hwnd, IDC_BTN_INSTALL), TRUE);
                    EnableWindow(GetDlgItem(hwnd, IDC_BTN_CLOSE), TRUE);
                }
            }
            return TRUE;

        case IDC_BTN_LAUNCH:
            if (!st->installing)
            {
                HRESULT hr = msix_launch_installed_app(&st->summary);
                if (FAILED(hr))
                    MessageBoxW(hwnd, L"Unable to launch the installed application.",
                                L"Kombucha MSIX Installer", MB_OK | MB_ICONWARNING);
                else
                    EndDialog(hwnd, 0);
            }
            return TRUE;

        case IDC_BTN_CLOSE:
        case IDCANCEL:
            if (!st->installing)
                EndDialog(hwnd, st->installed_ok ? 0 : 0);
            return TRUE;
        }
        break;

    case WM_DESTROY:
        if (st && st->title_font)
        {
            DeleteObject(st->title_font);
            st->title_font = NULL;
        }
        break;
    }

    return FALSE;
}

static int run_info(const WCHAR *path, UINT32 target_arch, BOOL exact_arch)
{
    struct msix_package_summary sum;
    HRESULT hr;
    size_t i;

    hr = msix_inspect_package(path, target_arch, exact_arch, &sum);
    if (FAILED(hr))
    {
        WCHAR errmsg[512];
        format_hr_message(hr, errmsg, ARRAY_SIZE(errmsg));
        print_fmt(L"Failed to inspect %s: %s\n", path, errmsg);
        return 1;
    }

    print_fmt(L"DisplayName:       %s\n", sum.display_name);
    print_fmt(L"Publisher:         %s\n", sum.publisher_display_name);
    print_fmt(L"PackageFullName:   %s\n", sum.full_name);
    print_fmt(L"PackageFamilyName: %s\n", sum.family_name);
    print_fmt(L"Version:           %s\n", sum.version_str);
    print_fmt(L"Architecture:      %s\n", sum.arch_str);
    print_fmt(L"Type:              %s%s\n",
              sum.is_msix ? L"MSIX" : L"AppX",
              sum.is_bundle ? L" Bundle" : L" Package");
    if (sum.is_bundle)
    {
        print_fmt(L"BundleFullName:    %s\n", sum.bundle_full_name);
        print_fmt(L"SelectedPackage:   %s\n", sum.selected_inner_name);
        print_fmt(L"BundleEntries (%u):\n", (unsigned)sum.bundle.package_count);
        for (i = 0; i < sum.bundle.package_count; i++)
        {
            const struct bundle_package_item *p = &sum.bundle.packages[i];
            print_fmt(L"  - [%s] %s (%s, %s)\n",
                      p->type ? p->type : L"?",
                      p->filename ? p->filename : L"?",
                      p->arch_str ? p->arch_str : L"neutral",
                      p->version ? p->version : L"?");
        }
    }
    print_fmt(L"InstallLocation:   %s\n", sum.install_dir);
    print_fmt(L"Installed:         %s\n", sum.already_installed ? L"Yes" : L"No");
    if (sum.manifest.app_count > 0)
    {
        print_fmt(L"Applications (%u):\n", (unsigned)sum.manifest.app_count);
        for (i = 0; i < sum.manifest.app_count; i++)
        {
            const struct appx_application *a = &sum.manifest.apps[i];
            print_fmt(L"  - Id=%s Executable=%s%s\n",
                      a->id ? a->id : L"App",
                      a->executable ? a->executable : L"(none)",
                      a->hide_in_app_list ? L" [hidden]" : L"");
        }
    }
    msix_free_summary(&sum);
    return 0;
}

static int run_list(void)
{
    struct msix_installed_entry *entries = NULL;
    size_t count = 0, i;
    HRESULT hr = msix_list_installed_packages(&entries, &count);

    if (FAILED(hr))
    {
        print_fmt(L"Failed to list installed packages (0x%08lx)\n", (unsigned long)hr);
        return 1;
    }

    if (count == 0)
    {
        write_stdout(L"No AppX/MSIX packages installed.\n");
        return 0;
    }

    for (i = 0; i < count; i++)
    {
        print_fmt(L"%s | %s | %s | %s | %s\n",
                  entries[i].full_name,
                  entries[i].display_name[0] ? entries[i].display_name : L"-",
                  entries[i].version[0] ? entries[i].version : L"-",
                  entries[i].arch[0] ? entries[i].arch : L"-",
                  entries[i].install_dir);
    }
    free(entries);
    return 0;
}

static BOOL is_flag(const WCHAR *arg, const WCHAR *a, const WCHAR *b)
{
    if (!arg || (arg[0] != '/' && arg[0] != '-')) return FALSE;
    if (a && !wcsicmp(arg + 1, a)) return TRUE;
    if (b && !wcsicmp(arg + 1, b)) return TRUE;
    if (arg[0] == '-' && arg[1] == '-')
    {
        if (a && !wcsicmp(arg + 2, a)) return TRUE;
        if (b && !wcsicmp(arg + 2, b)) return TRUE;
    }
    return FALSE;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    int argc = 0, i;
    WCHAR **argv;
    enum cli_action action = ACT_INSTALL;
    const WCHAR *target = NULL;
    BOOL quiet = FALSE;
    BOOL preserve_data = FALSE;
    UINT32 target_arch = PROCESSOR_ARCHITECTURE_UNKNOWN;
    BOOL exact_arch = FALSE;
    int exit_code = 0;

    InitCommonControls();
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc <= 1)
    {
        print_usage(FALSE);
        if (argv) LocalFree(argv);
        CoUninitialize();
        return 0;
    }

    for (i = 1; i < argc; i++)
    {
        if (is_flag(argv[i], L"?", L"h") || is_flag(argv[i], L"help", NULL))
        {
            action = ACT_HELP;
        }
        else if (is_flag(argv[i], L"q", L"quiet") || is_flag(argv[i], L"silent", NULL))
        {
            quiet = TRUE;
        }
        else if (is_flag(argv[i], L"l", L"list"))
        {
            action = ACT_LIST;
        }
        else if (is_flag(argv[i], L"info", L"inspect"))
        {
            action = ACT_INFO;
            if (i + 1 < argc && argv[i + 1][0] != '/' && argv[i + 1][0] != '-')
                target = argv[++i];
        }
        else if (is_flag(argv[i], L"i", L"install"))
        {
            action = ACT_INSTALL;
            if (i + 1 < argc && argv[i + 1][0] != '/' && argv[i + 1][0] != '-')
                target = argv[++i];
        }
        else if (is_flag(argv[i], L"u", L"uninstall") || is_flag(argv[i], L"remove", NULL))
        {
            action = ACT_UNINSTALL;
            if (i + 1 < argc && argv[i + 1][0] != '/' && argv[i + 1][0] != '-')
                target = argv[++i];
        }
        else if (is_flag(argv[i], L"preserve-data", L"preservedata"))
        {
            preserve_data = TRUE;
        }
        else if (is_flag(argv[i], L"arch", NULL))
        {
            if (i + 1 < argc)
            {
                target_arch = msix_arch_from_string(argv[++i]);
                exact_arch = TRUE;
            }
        }
        else if (!target)
        {
            target = argv[i];
        }
    }

    switch (action)
    {
    case ACT_HELP:
        print_usage(quiet);
        exit_code = 0;
        break;

    case ACT_LIST:
        exit_code = run_list();
        break;

    case ACT_INFO:
        if (!target)
        {
            print_usage(TRUE);
            exit_code = 1;
        }
        else
        {
            exit_code = run_info(target, target_arch, exact_arch);
        }
        break;

    case ACT_UNINSTALL:
        if (!target)
        {
            print_usage(quiet);
            exit_code = 1;
        }
        else
        {
            HRESULT hr;
            if (!quiet)
            {
                WCHAR prompt[512];
                swprintf(prompt, ARRAY_SIZE(prompt),
                         L"Uninstall MSIX/AppX package:\n\n%s?", target);
                if (MessageBoxW(NULL, prompt, L"Kombucha MSIX Installer",
                                MB_YESNO | MB_ICONQUESTION) != IDYES)
                {
                    exit_code = 0;
                    break;
                }
            }
            hr = msix_uninstall_package(target, preserve_data);
            if (FAILED(hr))
            {
                WCHAR errmsg[512];
                format_hr_message(hr, errmsg, ARRAY_SIZE(errmsg));
                print_fmt(L"Uninstall failed: %s\n", errmsg);
                if (!quiet)
                    MessageBoxW(NULL, errmsg, L"Uninstall Failed", MB_OK | MB_ICONERROR);
                exit_code = 1;
            }
            else
            {
                print_fmt(L"Uninstalled %s\n", target);
                if (!quiet)
                    MessageBoxW(NULL, L"Package uninstalled successfully.",
                                L"Kombucha MSIX Installer", MB_OK | MB_ICONINFORMATION);
                exit_code = 0;
            }
        }
        break;

    case ACT_INSTALL:
    default:
        if (!target)
        {
            print_usage(quiet);
            exit_code = 1;
            break;
        }

        if (quiet)
        {
            struct msix_package_summary installed;
            HRESULT hr = msix_install_package(target, target_arch, exact_arch,
                                              NULL, NULL, &installed);
            if (FAILED(hr))
            {
                WCHAR errmsg[512];
                format_hr_message(hr, errmsg, ARRAY_SIZE(errmsg));
                print_fmt(L"Installation failed: %s\n", errmsg);
                exit_code = 1;
            }
            else
            {
                print_fmt(L"Installed %s (%s) -> %s\n",
                          installed.display_name, installed.full_name, installed.install_dir);
                msix_free_summary(&installed);
                exit_code = 0;
            }
        }
        else
        {
            struct gui_state st;
            HRESULT hr;

            memset(&st, 0, sizeof(st));
            st.target_arch = target_arch;
            st.exact_arch = exact_arch;

            hr = msix_inspect_package(target, target_arch, exact_arch, &st.summary);
            if (FAILED(hr))
            {
                WCHAR errmsg[512], fullmsg[1024];
                format_hr_message(hr, errmsg, ARRAY_SIZE(errmsg));
                swprintf(fullmsg, ARRAY_SIZE(fullmsg),
                         L"Cannot open MSIX/AppX package:\n%s\n\n%s", target, errmsg);
                MessageBoxW(NULL, fullmsg, L"Kombucha MSIX Installer", MB_OK | MB_ICONERROR);
                exit_code = 1;
            }
            else
            {
                DialogBoxParamW(hInstance, MAKEINTRESOURCEW(IDD_INSTALL_DIALOG),
                                NULL, install_dlg_proc, (LPARAM)&st);
                exit_code = FAILED(st.install_hr) ? 1 : 0;
                msix_free_summary(&st.summary);
            }
        }
        break;
    }

    LocalFree(argv);
    CoUninitialize();
    return exit_code;
}
