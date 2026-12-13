/*
 * Implementation of the Printer User Interface Dialogs
 *
 * Copyright 2006-2007 Detlef Riekenberg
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "winreg.h"
#include "winver.h"
#include "winnls.h"
#include "shellapi.h"
#include "winspool.h"
#include "prsht.h"
#include "objbase.h"

#include "wine/debug.h"
#include "printui_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(printui);

/* ################################# */

/* Must be in order with OPT_*      */
static const WCHAR optionsW[OPT_MAX+1]={'a','b','c','f','h','j','l','m','n','t','r','v',0};

/* Must be in order with FLAG_*     */
static const WCHAR flagsW[FLAG_MAX+1]={'q','w','y','z','Z',0};


/* ################################
 * get_next_wstr() [Internal]
 *
 * Get the next WSTR, when available
 *
 */

static LPWSTR get_next_wstr(context_t * cx)
{
    LPWSTR  ptr;

    ptr = cx->pNextCharW;
    if (ptr && ptr[0]) {
        cx->pNextCharW = NULL;
        return ptr;
    }

    /* Get the next Parameter, when available */
    if (cx->next_arg < cx->argc) {
        ptr = cx->argv[cx->next_arg];
        cx->next_arg++;
        cx->pNextCharW = NULL;
        return ptr;
    }
    return NULL;
}


/* ################################
 * get_next_wchar() [Internal]
 *
 * Get the next WCHAR from the Commandline or from the File (@ Filename)
 *
 * ToDo: Support Parameter from a File ( "@Filename" )
 *
 */

static WCHAR get_next_wchar(context_t * cx, BOOL use_next_parameter)
{
    WCHAR   c;

    /* Try the next WCHAR in the actual Parameter */
    if (cx->pNextCharW) {
        c = *cx->pNextCharW;
        if (c) {
            cx->pNextCharW++;
            return c;
        }
        /* We reached the end of the Parameter */
        cx->pNextCharW = NULL;
    }

    /* Get the next Parameter, when available and allowed */
    if ((cx->pNextCharW == NULL) && (cx->next_arg < cx->argc) && (use_next_parameter)) {
        cx->pNextCharW = cx->argv[cx->next_arg];
        cx->next_arg++;
    }

    if (cx->pNextCharW) {
        c = *cx->pNextCharW;
        if (c) {
            cx->pNextCharW++;
        }
        else
        {
            /* We reached the end of the Parameter */
            cx->pNextCharW = NULL;
        }
        return c;
    }
    return '\0';
}

/* ################################ */
static BOOL parse_rundll(context_t * cx)
{
    LPWSTR  ptr;
    DWORD   index;
    WCHAR   txtW[2];
    WCHAR   c;


    c = get_next_wchar(cx, TRUE);
    txtW[1] = '\0';

    while (c)
    {

        while ( (c == ' ') || (c == '\t'))
        {
            c = get_next_wchar(cx, TRUE);
        }
        txtW[0] = c;

        if (c == '@') {
            /* read commands from a File */
            ptr = get_next_wstr(cx);
            FIXME("redir not supported: %s\n", debugstr_w(ptr));
            return FALSE;
        }
        else if (c == '/') {
            c = get_next_wchar(cx, FALSE);
            while ( c )
            {
                txtW[0] = c;
                ptr = wcschr(optionsW, c);
                if (ptr) {
                    index = ptr - optionsW;
                    cx->options[index] = get_next_wstr(cx);
                    TRACE(" opt: %s  %s\n", debugstr_w(txtW), debugstr_w(cx->options[index]));
                    c = 0;
                }
                else
                {
                    ptr = wcschr(flagsW, c);
                    if (ptr) {
                        index = ptr - flagsW;
                        cx->flags[index] = TRUE;
                        TRACE("flag: %s\n", debugstr_w(txtW));
                    }
                    else
                    {
                        cx->command = c;
                        cx->subcommand = '\0';
                        TRACE(" cmd: %s\n", debugstr_w(txtW));
                    }

                    /* help has priority over all commands */
                    if (c == '?') {
                        return TRUE;
                    }

                    c = get_next_wchar(cx, FALSE);

                    /* Some commands use two wchar */
                    if ((cx->command == 'd') || (cx->command == 'g') || (cx->command == 'i') ||
                        (cx->command == 'S') || (cx->command == 'X') ){
                        cx->subcommand = c;
                        txtW[0] = c;
                        TRACE(" sub: %s\n", debugstr_w(txtW));
                        c = get_next_wchar(cx, FALSE);
                    }
                }
            }
            c = get_next_wchar(cx, TRUE);

        }
        else
        {
            /* The commands 'S' and 'X' have additional Parameter */
            if ((cx->command == 'S') || (cx->command == 'X')) {

                /* the actual WCHAR is the start from the extra Parameter */
                cx->pNextCharW--;
                TRACE("%d extra Parameter, starting with %s\n", 1 + (cx->argc - cx->next_arg), debugstr_w(cx->pNextCharW));
                return TRUE;
            }
            FIXME("0x%x: %s is unknown\n", c, debugstr_wn(&c, 1));
            return FALSE;
        }

    }
    return TRUE;
}

/*****************************************************
 *  PrintUIEntryW                [printui.@]
 *  Commandline-Interface for using printui.dll with rundll32.exe
 *
 */
void WINAPI PrintUIEntryW(HWND hWnd, HINSTANCE hInst, LPCWSTR pCommand, DWORD nCmdShow)
{
    context_t cx;
    BOOL  res = FALSE;

    TRACE("(%p, %p, %s, 0x%lx)\n", hWnd, hInst, debugstr_w(pCommand), nCmdShow);

    memset(&cx, 0, sizeof(context_t));
    cx.hWnd = hWnd;
    cx.nCmdShow = nCmdShow;

    if ((pCommand) && (pCommand[0])) {
        /* result is allocated with LocalAlloc() */
        cx.argv = CommandLineToArgvW(pCommand, &cx.argc);
        TRACE("got %d args at %p\n", cx.argc, cx.argv);

        res = parse_rundll(&cx);
    }

    if (res && cx.command) {
        switch (cx.command)
        {

            default:
            {
                WCHAR   txtW[3];
                txtW[0] = cx.command;
                txtW[1] = cx.subcommand;
                txtW[2] = '\0';
                FIXME("command not implemented: %s\n", debugstr_w(txtW));
            }
        }
    }

    if ((res == FALSE) || (cx.command == '\0')) {
        FIXME("dialog: Printer / The operation was not successful\n");
    }

    LocalFree(cx.argv);

}

/*****************************************************
 *  DllMain  [printui.@]
 */
BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

/*****************************************************
 *  DllCanUnloadNow  [printui.@]
 */
HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_FALSE;
}

/*****************************************************
 *  DllGetClassObject  [printui.@]
 */
HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

/*****************************************************
 *  DllRegisterServer  [printui.@]
 */
HRESULT WINAPI DllRegisterServer(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

/*****************************************************
 *  DllUnregisterServer  [printui.@]
 */
HRESULT WINAPI DllUnregisterServer(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

/*****************************************************
 *  PrintUIEntryDPIAwareW  [printui.@]
 */
void WINAPI PrintUIEntryDPIAwareW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, DWORD cmdshow)
{
    TRACE("(%p, %p, %s, %#lx)\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
    SetProcessDPIAware();
    PrintUIEntryW(hwnd, hinst, cmdline, cmdshow);
}

/*****************************************************
 *  ConstructPrinterFriendlyName  [printui.@]
 */
BOOL WINAPI ConstructPrinterFriendlyName(LPCWSTR printer, LPWSTR buf, LPDWORD cch, BOOL flag)
{
    DWORD needed;

    TRACE("(%s, %p, %p, %d)\n", debugstr_w(printer), buf, cch, flag);

    if (buf)
        buf[0] = 0;

    if (!printer || !buf || !cch)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (printer[0] == '\\' && printer[1] == '\\')
    {
        const WCHAR *slash = wcschr(printer + 2, '\\');
        if (slash && slash[1])
        {
            DWORD server_len = slash - (printer + 2);
            const WCHAR *share = slash + 1;
            DWORD share_len = lstrlenW(share);
            /* "<share> on <server>" */
            needed = share_len + 4 + server_len + 1;
            if (*cch < needed)
            {
                *cch = needed;
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                return FALSE;
            }
            memcpy(buf, share, share_len * sizeof(WCHAR));
            memcpy(buf + share_len, L" on ", 4 * sizeof(WCHAR));
            memcpy(buf + share_len + 4, printer + 2, server_len * sizeof(WCHAR));
            buf[needed - 1] = 0;
            *cch = needed;
            return TRUE;
        }
    }

    needed = lstrlenW(printer) + 1;
    if (*cch < needed)
    {
        *cch = needed;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    memcpy(buf, printer, needed * sizeof(WCHAR));
    *cch = needed;
    return TRUE;
}

/*****************************************************
 *  DocumentPropertiesWrap  [printui.@]
 */
LONG WINAPI DocumentPropertiesWrap(HWND hwnd, HANDLE hprinter, LPWSTR device_name,
        PDEVMODEW devmode_out, PDEVMODEW devmode_in, DWORD mode, DWORD flags)
{
    TRACE("(%p, %p, %s, %p, %p, %#lx, %#lx)\n", hwnd, hprinter, debugstr_w(device_name),
          devmode_out, devmode_in, mode, flags);
    return DocumentPropertiesW(hwnd, hprinter, device_name, devmode_out, devmode_in, mode);
}

/*****************************************************
 *  ReleaseArgv  [printui.@]
 */
void WINAPI ReleaseArgv(UINT argc, LPWSTR *argv)
{
    UINT i;

    TRACE("(%u, %p)\n", argc, argv);

    if (!argv)
        return;

    for (i = 0; i < argc; i++)
        HeapFree(GetProcessHeap(), 0, argv[i]);
    HeapFree(GetProcessHeap(), 0, argv);
}

/*****************************************************
 *  StringToArgv  [printui.@]
 */
BOOL WINAPI StringToArgv(LPCWSTR cmdline, UINT *argc, LPWSTR **argv, BOOL expand_files)
{
    LPWSTR *raw_argv, *out_argv;
    int raw_argc = 0, i;

    TRACE("(%s, %p, %p, %d)\n", debugstr_w(cmdline), argc, argv, expand_files);

    if (!cmdline || !argc || !argv)
        return FALSE;

    if (!cmdline[0])
    {
        *argc = 0;
        *argv = NULL;
        return TRUE;
    }

    raw_argv = CommandLineToArgvW(cmdline, &raw_argc);
    if (!raw_argv)
        return FALSE;

    out_argv = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, raw_argc * sizeof(LPWSTR));
    if (!out_argv)
    {
        LocalFree(raw_argv);
        return FALSE;
    }

    for (i = 0; i < raw_argc; i++)
    {
        DWORD size = (lstrlenW(raw_argv[i]) + 1) * sizeof(WCHAR);
        out_argv[i] = HeapAlloc(GetProcessHeap(), 0, size);
        if (!out_argv[i])
        {
            ReleaseArgv(i, out_argv);
            LocalFree(raw_argv);
            return FALSE;
        }
        memcpy(out_argv[i], raw_argv[i], size);
    }

    LocalFree(raw_argv);
    *argc = raw_argc;
    *argv = out_argv;
    return TRUE;
}

/*****************************************************
 *  ConnectToPrinterDlg  [printui.@]
 */
HANDLE WINAPI ConnectToPrinterDlg(HWND hwnd, DWORD flags)
{
    FIXME("(%p, %#lx): stub\n", hwnd, flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/*****************************************************
 *  LaunchPlatformHelp  [printui.@]
 */
HRESULT WINAPI LaunchPlatformHelp(HWND hwnd, LPCWSTR topic)
{
    FIXME("(%p, %s): stub\n", hwnd, debugstr_w(topic));
    return E_NOTIMPL;
}

/*****************************************************
 *  PnPInterface  [printui.@]
 */
BOOL WINAPI PnPInterface(DWORD action, void *data)
{
    FIXME("(%lu, %p): stub\n", action, data);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PrintNotifyTray_Exit  [printui.@]
 */
BOOL WINAPI PrintNotifyTray_Exit(void)
{
    TRACE("()\n");
    return FALSE;
}

/*****************************************************
 *  PrintNotifyTray_Init  [printui.@]
 */
BOOL WINAPI PrintNotifyTray_Init(void)
{
    TRACE("()\n");
    return FALSE;
}

/*****************************************************
 *  PrintUIDownloadAndInstallLegacyDriver  [printui.@]
 */
HRESULT WINAPI PrintUIDownloadAndInstallLegacyDriver(HWND hwnd, LPCWSTR server, LPCWSTR driver)
{
    FIXME("(%p, %s, %s): stub\n", hwnd, debugstr_w(server), debugstr_w(driver));
    if (!server)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PrinterPropPageProvider  [printui.@]
 */
BOOL WINAPI PrinterPropPageProvider(void *info, LPFNADDPROPSHEETPAGE add_func, LPARAM lparam)
{
    FIXME("(%p, %p, %Id): stub\n", info, add_func, lparam);
    return FALSE;
}

/*****************************************************
 *  RegisterPrintNotify  [printui.@]
 */
HRESULT WINAPI RegisterPrintNotify(void *arg1, void *arg2, void *arg3, void *arg4)
{
    TRACE("(%p, %p, %p, %p)\n", arg1, arg2, arg3, arg4);
    return E_NOTIMPL;
}

/*****************************************************
 *  UnregisterPrintNotify  [printui.@]
 */
HRESULT WINAPI UnregisterPrintNotify(void *arg1, void *arg2, void *arg3)
{
    TRACE("(%p, %p, %p)\n", arg1, arg2, arg3);
    return E_NOTIMPL;
}

/*****************************************************
 *  ShowErrorMessageHR  [printui.@]
 */
INT WINAPI ShowErrorMessageHR(HWND hwnd, HINSTANCE hinst, LPCWSTR title, LPCWSTR msg,
        HRESULT hr, DWORD flags, void *reserved)
{
    FIXME("(%p, %p, %s, %s, %#lx, %#lx, %p): stub\n", hwnd, hinst, debugstr_w(title),
          debugstr_w(msg), hr, flags, reserved);
    return 0;
}

/*****************************************************
 *  ShowErrorMessageSC  [printui.@]
 */
INT WINAPI ShowErrorMessageSC(HWND hwnd, HINSTANCE hinst, LPCWSTR title, LPCWSTR msg,
        DWORD error, DWORD flags, void *reserved)
{
    FIXME("(%p, %p, %s, %s, %lu, %#lx, %p): stub\n", hwnd, hinst, debugstr_w(title),
          debugstr_w(msg), error, flags, reserved);
    return 0;
}

/*****************************************************
 *  ShowHelpLinkDialog  [printui.@]
 */
HRESULT WINAPI ShowHelpLinkDialog(HWND hwnd, HINSTANCE hinst, LPCWSTR title, LPCWSTR main_instr,
        LPCWSTR content, LPCWSTR footer, LPCWSTR link_text, LPCWSTR help_topic,
        DWORD flags, DWORD icon, void *reserved)
{
    FIXME("(%p, %p, %s, %s, %s, %s, %s, %s, %#lx, %#lx, %p): stub\n",
          hwnd, hinst, debugstr_w(title), debugstr_w(main_instr), debugstr_w(content),
          debugstr_w(footer), debugstr_w(link_text), debugstr_w(help_topic),
          flags, icon, reserved);
    return E_NOTIMPL;
}

/*****************************************************
 *  bFolderEnumPrinters  [printui.@]
 */
BOOL WINAPI bFolderEnumPrinters(void *folder, DWORD flags, void *buf, DWORD size, DWORD *needed)
{
    TRACE("(%p, %#lx, %p, %lu, %p)\n", folder, flags, buf, size, needed);
    return FALSE;
}

/*****************************************************
 *  bFolderGetPrinter  [printui.@]
 */
BOOL WINAPI bFolderGetPrinter(void *folder, LPCWSTR name, DWORD level, void *buf, DWORD size)
{
    TRACE("(%p, %s, %lu, %p, %lu)\n", folder, debugstr_w(name), level, buf, size);
    return FALSE;
}

/*****************************************************
 *  bFolderRefresh  [printui.@]
 */
BOOL WINAPI bFolderRefresh(void *folder, void *reserved)
{
    TRACE("(%p, %p)\n", folder, reserved);
    return FALSE;
}

/*****************************************************
 *  bPrinterSetup  [printui.@]
 */
BOOL WINAPI bPrinterSetup(HWND hwnd, UINT action, UINT buf_len, LPWSTR buf, UINT *needed, LPCWSTR server)
{
    FIXME("(%p, %u, %u, %p, %p, %s): stub\n", hwnd, action, buf_len, buf, needed, debugstr_w(server));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  vDocumentDefaults  [printui.@]
 */
void WINAPI vDocumentDefaults(HWND hwnd, LPCWSTR printer, int cmdshow, LPARAM lparam)
{
    FIXME("(%p, %s, %d, %Id): stub\n", hwnd, debugstr_w(printer), cmdshow, lparam);
}

/*****************************************************
 *  vPrinterPropPages  [printui.@]
 */
void WINAPI vPrinterPropPages(HWND hwnd, LPCWSTR printer, int cmdshow, LPARAM lparam)
{
    FIXME("(%p, %s, %d, %Id): stub\n", hwnd, debugstr_w(printer), cmdshow, lparam);
}

/*****************************************************
 *  vQueueCreate  [printui.@]
 */
void WINAPI vQueueCreate(HWND hwnd, LPCWSTR printer, int cmdshow, LPARAM lparam)
{
    FIXME("(%p, %s, %d, %Id): stub\n", hwnd, debugstr_w(printer), cmdshow, lparam);
}

/*****************************************************
 *  vServerPropPages  [printui.@]
 */
void WINAPI vServerPropPages(HWND hwnd, LPCWSTR server, int cmdshow, LPARAM lparam)
{
    FIXME("(%p, %s, %d, %Id): stub\n", hwnd, debugstr_w(server), cmdshow, lparam);
}
