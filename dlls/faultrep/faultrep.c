/* Fault report handling
 *
 * Copyright 2007 Peter Dons Tychsen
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

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winreg.h"
#include "objbase.h"
#include "wine/debug.h"

#include "errorrep.h"

WINE_DEFAULT_DEBUG_CHANNEL(faultrep);

/*************************************************************************
 * AddERExcludedApplicationW  [FAULTREP.@]
 *
 * Adds an application to a list of applications for which fault reports
 * shouldn't be generated
 *
 * PARAMS
 * lpAppFileName  [I] The filename of the application executable
 *
 * RETURNS
 * TRUE on success, FALSE of failure
 *
 * NOTES
 * Wine doesn't use this data but stores it in the registry (in the same place
 * as Windows would) in case it will be useful in a future version
 *
 */
BOOL WINAPI AddERExcludedApplicationW(LPCWSTR lpAppFileName)
{
    WCHAR *bslash;
    DWORD value = 1;
    HKEY hkey;
    LONG res;

    TRACE("(%s)\n", wine_dbgstr_w(lpAppFileName));
    bslash = wcsrchr(lpAppFileName, '\\');
    if (bslash != NULL)
        lpAppFileName = bslash + 1;
    if (*lpAppFileName == '\0')
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    res = RegCreateKeyW(HKEY_LOCAL_MACHINE,
            L"Software\\Microsoft\\PCHealth\\ErrorReporting\\ExclusionList", &hkey);
    if (!res)
    {
        RegSetValueExW(hkey, lpAppFileName, 0, REG_DWORD, (LPBYTE)&value, sizeof(value));
        RegCloseKey(hkey);
    }

    return !res;
}

/*************************************************************************
 * AddERExcludedApplicationA  [FAULTREP.@]
 *
 * See AddERExcludedApplicationW
 */
BOOL WINAPI AddERExcludedApplicationA(LPCSTR lpAppFileName)
{
    int len = MultiByteToWideChar(CP_ACP, 0, lpAppFileName, -1, NULL, 0);
    WCHAR *wstr;
    BOOL ret;

    TRACE("(%s)\n", wine_dbgstr_a(lpAppFileName));
    if (len == 0)
        return FALSE;
    wstr = HeapAlloc(GetProcessHeap(), 0, sizeof(WCHAR)*len);
    MultiByteToWideChar(CP_ACP, 0, lpAppFileName, -1, wstr, len);
    ret = AddERExcludedApplicationW(wstr);
    HeapFree(GetProcessHeap(), 0, wstr);
    return ret;
}

/*************************************************************************
 * ReportFault  [FAULTREP.@]
 */
EFaultRepRetVal WINAPI ReportFault(LPEXCEPTION_POINTERS pep, DWORD dwOpt)
{
    FIXME("%p 0x%lx stub\n", pep, dwOpt);
    return frrvOk;
}

/*************************************************************************
 * BasepReportFault  [FAULTREP.@]
 */
EFaultRepRetVal WINAPI BasepReportFault(LPEXCEPTION_POINTERS pep, DWORD dwOpt)
{
    FIXME("(%p, %#lx) stub\n", pep, dwOpt);
    if (!pep)
        return frrvErrAnotherInstance;
    return frrvOk;
}

/*************************************************************************
 * CancelHangReporting  [FAULTREP.@]
 */
HRESULT WINAPI CancelHangReporting(HANDLE hang_handle)
{
    FIXME("(%p) stub\n", hang_handle);
    if (!hang_handle)
        return E_INVALIDARG;
    return S_OK;
}

/*************************************************************************
 * CheckForReadOnlyResourceFilter  [FAULTREP.@]
 */
BOOL WINAPI CheckForReadOnlyResourceFilter(void *param)
{
    TRACE("(%p)\n", param);
    return FALSE;
}

/*************************************************************************
 * CheckPerUserCrossProcessThrottle  [FAULTREP.@]
 */
BOOL WINAPI CheckPerUserCrossProcessThrottle(DWORD *interval)
{
    TRACE("(%p)\n", interval);
    if (interval)
        *interval = 0;
    return FALSE;
}

/*************************************************************************
 * UpdatePerUserLastCrossProcessCollectionTime  [FAULTREP.@]
 */
HRESULT WINAPI UpdatePerUserLastCrossProcessCollectionTime(void)
{
    TRACE("()\n");
    return S_OK;
}

/*************************************************************************
 * ReportHang  [FAULTREP.@]
 */
HRESULT WINAPI ReportHang(HWND hwnd, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", hwnd, flags);
    if (!hwnd)
        return E_INVALIDARG;
    return S_OK;
}

/*************************************************************************
 * ReportCoreHang  [FAULTREP.@]
 */
HRESULT WINAPI ReportCoreHang(HANDLE process, DWORD flags, const WCHAR *app_name, DWORD options)
{
    FIXME("(%p, %#lx, %s, %#lx) stub\n", process, flags, wine_dbgstr_w(app_name), options);
    if (!process)
        return E_INVALIDARG;
    return S_OK;
}

/*************************************************************************
 * WerReportHang  [FAULTREP.@]
 */
HRESULT WINAPI WerReportHang(HWND hwnd, const WCHAR *app_name)
{
    FIXME("(%p, %s) stub\n", hwnd, wine_dbgstr_w(app_name));
    if (!hwnd)
        return E_INVALIDARG;
    return S_OK;
}

/*************************************************************************
 * WerpGetDebugger  [FAULTREP.@]
 */
HRESULT WINAPI WerpGetDebugger(HANDLE process, void *debugger_info)
{
    FIXME("(%p, %p) stub\n", process, debugger_info);
    if (!process || !debugger_info)
        return E_INVALIDARG;
    memset(debugger_info, 0, 0x250);
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

/*************************************************************************
 * WerpInitiateCrashReporting  [FAULTREP.@]
 */
HRESULT WINAPI WerpInitiateCrashReporting(void *context, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n",
            context, arg2, arg3, arg4, arg5, arg6, arg7, arg8);
    if (!context)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*************************************************************************
 * WerpLaunchAeDebug  [FAULTREP.@]
 */
HRESULT WINAPI WerpLaunchAeDebug(HANDLE process, HANDLE thread, void *exception_info,
        void *context, void *debugger_info)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", process, thread, exception_info, context, debugger_info);
    if (!process)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*************************************************************************
 * DllCanUnloadNow  [FAULTREP.@]
 */
HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

/*************************************************************************
 * DllGetClassObject  [FAULTREP.@]
 */
HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", wine_dbgstr_guid(rclsid), wine_dbgstr_guid(riid), ppv);
    if (ppv)
        *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
