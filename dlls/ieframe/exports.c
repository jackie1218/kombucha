/*
 * Clean-room Win11 ieframe.dll exports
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

#include <stdlib.h>
#include <string.h>

#include "ieframe.h"
#include "shlobj.h"
#include "shlwapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ieframe);

/***********************************************************************
 *      AddUrlToFavorites (ieframe.@)
 */
HRESULT WINAPI AddUrlToFavorites(HWND hwnd, LPCWSTR url, LPCWSTR title, BOOL display_ui)
{
    FIXME("(%p, %s, %s, %d)\n", hwnd, debugstr_w(url), debugstr_w(title), display_ui);
    if (!url) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      CORLockDownProvider (ieframe.@)
 */
LONG WINAPI CORLockDownProvider(void *prov_data)
{
    FIXME("(%p)\n", prov_data);
    if (!prov_data) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      CreateExtensionGuidEnumerator (ieframe.@)
 */
HRESULT WINAPI CreateExtensionGuidEnumerator(void **enum_out, DWORD flags)
{
    FIXME("(%p, %#lx)\n", enum_out, flags);
    if (!enum_out) return E_POINTER;
    *enum_out = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      DllGetVersion (ieframe.@)
 */
HRESULT WINAPI DllGetVersion(DLLVERSIONINFO *info)
{
    TRACE("(%p)\n", info);

    if (!info) return E_INVALIDARG;
    if (info->cbSize != sizeof(DLLVERSIONINFO) && info->cbSize != sizeof(DLLVERSIONINFO2))
        return E_INVALIDARG;

    info->dwMajorVersion = 11;
    info->dwMinorVersion = 0;
    info->dwBuildNumber = 26100;
    info->dwPlatformID = DLLVER_PLATFORM_NT;
    if (info->cbSize == sizeof(DLLVERSIONINFO2))
    {
        DLLVERSIONINFO2 *info2 = (DLLVERSIONINFO2 *)info;
        info2->dwFlags = 0;
        info2->ullVersion = MAKEDLLVERULL(11, 0, 26100, 0);
    }
    return S_OK;
}

/***********************************************************************
 *      DllInstall (ieframe.@)
 */
HRESULT WINAPI DllInstall(BOOL install, LPCWSTR cmdline)
{
    TRACE("(%d, %s)\n", install, debugstr_w(cmdline));
    return S_OK;
}

/***********************************************************************
 *      DoAddToFavDlg (ieframe.@)
 */
BOOL WINAPI DoAddToFavDlg(HWND hwnd, LPSTR path_buf, UINT path_len, LPSTR title_buf,
        UINT title_len, LPITEMIDLIST pidl)
{
    FIXME("(%p, %p, %u, %p, %u, %p)\n", hwnd, path_buf, path_len, title_buf, title_len, pidl);
    return FALSE;
}

/***********************************************************************
 *      DoAddToFavDlgW (ieframe.@)
 */
BOOL WINAPI DoAddToFavDlgW(HWND hwnd, LPWSTR path_buf, UINT path_len, LPWSTR title_buf,
        UINT title_len, LPITEMIDLIST pidl)
{
    FIXME("(%p, %p, %u, %p, %u, %p)\n", hwnd, path_buf, path_len, title_buf, title_len, pidl);
    return FALSE;
}

/***********************************************************************
 *      DoBlobDownload (ieframe.@)
 */
HRESULT WINAPI DoBlobDownload(void *arg1, void *arg2, DWORD arg3, DWORD arg4, DWORD arg5)
{
    FIXME("(%p, %p, %#lx, %#lx, %#lx)\n", arg1, arg2, arg3, arg4, arg5);
    return E_NOTIMPL;
}

/***********************************************************************
 *      DoFileDownload (ieframe.@)
 */
BOOL WINAPI DoFileDownload(LPCWSTR url)
{
    FIXME("(%s)\n", debugstr_w(url));
    return FALSE;
}

/***********************************************************************
 *      DoFileDownloadEx (ieframe.@)
 */
BOOL WINAPI DoFileDownloadEx(LPCWSTR url, BOOL save_as, DWORD flags, DWORD reserved)
{
    FIXME("(%s, %d, %#lx, %#lx)\n", debugstr_w(url), save_as, flags, reserved);
    return FALSE;
}

/***********************************************************************
 *      DoOrganizeFavDlg (ieframe.@)
 */
BOOL WINAPI DoOrganizeFavDlg(HWND hwnd, LPCSTR init_dir)
{
    FIXME("(%p, %s)\n", hwnd, debugstr_a(init_dir));
    return FALSE;
}

/***********************************************************************
 *      DoOrganizeFavDlgW (ieframe.@)
 */
BOOL WINAPI DoOrganizeFavDlgW(HWND hwnd, LPCWSTR init_dir)
{
    FIXME("(%p, %s)\n", hwnd, debugstr_w(init_dir));
    return FALSE;
}

/***********************************************************************
 *      DoPrivacyDlg (ieframe.@)
 */
HRESULT WINAPI DoPrivacyDlg(HWND hwnd, LPCWSTR url, IUnknown *records, BOOL show_all)
{
    FIXME("(%p, %s, %p, %d)\n", hwnd, debugstr_w(url), records, show_all);
    return E_NOTIMPL;
}

/***********************************************************************
 *      ExportCookieFileByProcessW (ieframe.@)
 */
BOOL WINAPI ExportCookieFileByProcessW(LPCWSTR filename, DWORD flags, DWORD pid, DWORD reserved)
{
    FIXME("(%s, %#lx, %lu, %#lx)\n", debugstr_w(filename), flags, pid, reserved);
    return FALSE;
}

/***********************************************************************
 *      ImportCookieFileByProcessW (ieframe.@)
 */
BOOL WINAPI ImportCookieFileByProcessW(LPCWSTR filename, DWORD flags, DWORD pid, DWORD reserved)
{
    FIXME("(%s, %#lx, %lu, %#lx)\n", debugstr_w(filename), flags, pid, reserved);
    return FALSE;
}

/***********************************************************************
 *      HlinkFindFrame (ieframe.@)
 */
HRESULT WINAPI HlinkFindFrame(LPCWSTR frame_name, IUnknown **frame_out)
{
    FIXME("(%s, %p)\n", debugstr_w(frame_name), frame_out);
    if (!frame_out) return E_POINTER;
    *frame_out = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      HlinkFrameNavigate (ieframe.@)
 */
HRESULT WINAPI HlinkFrameNavigate(DWORD flags, IBindCtx *pbc, IBindStatusCallback *pbsc,
        void *hlink, void *browse_ctx)
{
    FIXME("(%#lx, %p, %p, %p, %p)\n", flags, pbc, pbsc, hlink, browse_ctx);
    return E_NOTIMPL;
}

/***********************************************************************
 *      HlinkFrameNavigateNHL (ieframe.@)
 */
HRESULT WINAPI HlinkFrameNavigateNHL(DWORD flags, IBindCtx *pbc, IBindStatusCallback *pbsc,
        void *browse_ctx, LPCWSTR target_frame, LPCWSTR location)
{
    FIXME("(%#lx, %p, %p, %p, %s, %s)\n", flags, pbc, pbsc, browse_ctx,
            debugstr_w(target_frame), debugstr_w(location));
    return E_NOTIMPL;
}

/***********************************************************************
 *      IEAssociateThreadWithTab (ieframe.@)
 */
HRESULT WINAPI IEAssociateThreadWithTab(DWORD tab_thread_id, DWORD flags)
{
    TRACE("(%lu, %#lx)\n", tab_thread_id, flags);
    return S_OK;
}

/***********************************************************************
 *      IEDisassociateThreadWithTab (ieframe.@)
 */
HRESULT WINAPI IEDisassociateThreadWithTab(DWORD tab_thread_id, DWORD flags)
{
    TRACE("(%lu, %#lx)\n", tab_thread_id, flags);
    return S_OK;
}

/***********************************************************************
 *      IECancelSaveFile (ieframe.@)
 */
HRESULT WINAPI IECancelSaveFile(HANDLE state)
{
    TRACE("(%p)\n", state);
    if (!state) return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *      IESaveFile (ieframe.@)
 */
HRESULT WINAPI IESaveFile(HANDLE state, LPCWSTR source_file)
{
    FIXME("(%p, %s)\n", state, debugstr_w(source_file));
    if (!state || !source_file) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      IEGetProtectedModeCookie (ieframe.@)
 */
HRESULT WINAPI IEGetProtectedModeCookie(LPCWSTR url, LPCWSTR cookie_name, LPWSTR cookie_data,
        DWORD *size, DWORD flags)
{
    FIXME("(%s, %s, %p, %p, %#lx)\n", debugstr_w(url), debugstr_w(cookie_name), cookie_data, size, flags);
    if (!url || !size) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/***********************************************************************
 *      IESetProtectedModeCookie (ieframe.@)
 */
HRESULT WINAPI IESetProtectedModeCookie(LPCWSTR url, LPCWSTR cookie_name, LPCWSTR cookie_data,
        DWORD flags)
{
    FIXME("(%s, %s, %s, %#lx)\n", debugstr_w(url), debugstr_w(cookie_name),
            debugstr_w(cookie_data), flags);
    if (!url) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      IESetProtectedModeCookieEx (ieframe.@)
 */
HRESULT WINAPI IESetProtectedModeCookieEx(LPCWSTR url, LPCWSTR cookie_name, LPCWSTR cookie_data,
        DWORD flags, DWORD reserved)
{
    FIXME("(%s, %s, %s, %#lx, %#lx)\n", debugstr_w(url), debugstr_w(cookie_name),
            debugstr_w(cookie_data), flags, reserved);
    if (!url) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      IEGetWriteableFolderPath (ieframe.@)
 */
HRESULT WINAPI IEGetWriteableFolderPath(const GUID *folder_id, LPWSTR *path_out)
{
    TRACE("(%s, %p)\n", debugstr_guid(folder_id), path_out);

    if (!path_out) return E_POINTER;
    *path_out = NULL;
    if (!folder_id) return E_INVALIDARG;

    return SHGetKnownFolderPath(folder_id, 0, NULL, path_out);
}

/***********************************************************************
 *      IEInPrivateFilteringEnabled (ieframe.@)
 */
BOOL WINAPI IEInPrivateFilteringEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

/***********************************************************************
 *      IEIsInPrivateBrowsing (ieframe.@)
 */
BOOL WINAPI IEIsInPrivateBrowsing(void)
{
    TRACE("()\n");
    return FALSE;
}

/***********************************************************************
 *      IETrackingProtectionEnabled (ieframe.@)
 */
BOOL WINAPI IETrackingProtectionEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

/***********************************************************************
 *      IEIsProtectedModeProcess (ieframe.@)
 */
HRESULT WINAPI IEIsProtectedModeProcess(BOOL *result)
{
    TRACE("(%p)\n", result);
    if (!result) return E_INVALIDARG;
    *result = FALSE;
    return S_OK;
}

/***********************************************************************
 *      IEIsProtectedModeURL (ieframe.@)
 */
HRESULT WINAPI IEIsProtectedModeURL(LPCWSTR url)
{
    TRACE("(%s)\n", debugstr_w(url));
    if (!url) return E_INVALIDARG;
    return S_FALSE;
}

/***********************************************************************
 *      IELaunchManageAddOnsUI (ieframe.@)
 */
HRESULT WINAPI IELaunchManageAddOnsUI(HWND hwnd, DWORD arg2, DWORD arg3, DWORD arg4,
        DWORD arg5, DWORD arg6)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %#lx)\n", hwnd, arg2, arg3, arg4, arg5, arg6);
    return E_NOTIMPL;
}

/***********************************************************************
 *      IELaunchURL (ieframe.@)
 */
HRESULT WINAPI IELaunchURL(LPCWSTR url, PROCESS_INFORMATION *proc_info, void *launch_info)
{
    FIXME("(%s, %p, %p)\n", debugstr_w(url), proc_info, launch_info);
    if (!url || !proc_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      IERegCreateKeyEx (ieframe.@)
 */
HRESULT WINAPI IERegCreateKeyEx(LPCWSTR subkey, LPCWSTR class_name, DWORD options,
        REGSAM sam, LPSECURITY_ATTRIBUTES sa, PHKEY key_out, LPDWORD disposition, DWORD reserved)
{
    LSTATUS err;

    TRACE("(%s, %s, %#lx, %#lx, %p, %p, %p, %#lx)\n", debugstr_w(subkey), debugstr_w(class_name),
            options, sam, sa, key_out, disposition, reserved);

    if (!subkey || !key_out) return E_INVALIDARG;
    err = RegCreateKeyExW(HKEY_CURRENT_USER, subkey, 0, (LPWSTR)class_name, options, sam, sa,
            key_out, disposition);
    return HRESULT_FROM_WIN32(err);
}

/***********************************************************************
 *      IERegSetValueEx (ieframe.@)
 */
HRESULT WINAPI IERegSetValueEx(LPCWSTR subkey, LPCWSTR value_name, DWORD reserved,
        DWORD type, const BYTE *data, DWORD data_len)
{
    HKEY hkey;
    LSTATUS err;

    TRACE("(%s, %s, %#lx, %lu, %p, %lu)\n", debugstr_w(subkey), debugstr_w(value_name),
            reserved, type, data, data_len);

    if (!subkey) return E_INVALIDARG;
    err = RegCreateKeyExW(HKEY_CURRENT_USER, subkey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
    if (err) return HRESULT_FROM_WIN32(err);
    err = RegSetValueExW(hkey, value_name, 0, type, data, data_len);
    RegCloseKey(hkey);
    return HRESULT_FROM_WIN32(err);
}

/***********************************************************************
 *      IERegisterWritableRegistryKey (ieframe.@)
 */
HRESULT WINAPI IERegisterWritableRegistryKey(const GUID *guid, LPCWSTR subkey,
        LPCWSTR path, DWORD arg4, DWORD arg5, DWORD arg6)
{
    FIXME("(%s, %s, %s, %#lx, %#lx, %#lx)\n", debugstr_guid(guid), debugstr_w(subkey),
            debugstr_w(path), arg4, arg5, arg6);
    if (!guid || !subkey) return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *      IERegisterWritableRegistryValue (ieframe.@)
 */
HRESULT WINAPI IERegisterWritableRegistryValue(const GUID *guid, LPCWSTR subkey,
        LPCWSTR path, LPCWSTR value_name, DWORD type, const BYTE *data, DWORD data_len,
        DWORD arg8, DWORD arg9)
{
    FIXME("(%s, %s, %s, %s, %lu, %p, %lu, %#lx, %#lx)\n", debugstr_guid(guid), debugstr_w(subkey),
            debugstr_w(path), debugstr_w(value_name), type, data, data_len, arg8, arg9);
    if (!guid || !subkey) return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *      IEUnregisterWritableRegistry (ieframe.@)
 */
HRESULT WINAPI IEUnregisterWritableRegistry(const GUID *guid, DWORD arg2, DWORD arg3, DWORD arg4)
{
    FIXME("(%s, %#lx, %#lx, %#lx)\n", debugstr_guid(guid), arg2, arg3, arg4);
    if (!guid) return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *      IEShowOpenFileDialog (ieframe.@)
 */
HRESULT WINAPI IEShowOpenFileDialog(HWND hwnd, LPCWSTR init_file, LPCWSTR init_dir,
        LPCWSTR filter, LPCWSTR def_ext, DWORD filter_index, DWORD flags,
        LPWSTR *dest_path, HANDLE *state)
{
    FIXME("(%p, %s, %s, %s, %s, %lu, %#lx, %p, %p)\n", hwnd, debugstr_w(init_file),
            debugstr_w(init_dir), debugstr_w(filter), debugstr_w(def_ext), filter_index,
            flags, dest_path, state);
    if (dest_path) *dest_path = NULL;
    if (state) *state = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      IEShowSaveFileDialog (ieframe.@)
 */
HRESULT WINAPI IEShowSaveFileDialog(HWND hwnd, LPCWSTR init_file, LPCWSTR init_dir,
        LPCWSTR filter, LPCWSTR def_ext, DWORD filter_index, DWORD flags,
        LPWSTR *dest_path, HANDLE *state)
{
    FIXME("(%p, %s, %s, %s, %s, %lu, %#lx, %p, %p)\n", hwnd, debugstr_w(init_file),
            debugstr_w(init_dir), debugstr_w(filter), debugstr_w(def_ext), filter_index,
            flags, dest_path, state);
    if (dest_path) *dest_path = NULL;
    if (state) *state = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      ImportPrivacySettings (ieframe.@)
 */
BOOL WINAPI ImportPrivacySettings(LPCWSTR filename, BOOL *parse_privacy, BOOL *parse_per_site)
{
    FIXME("(%s, %p, %p)\n", debugstr_w(filename), parse_privacy, parse_per_site);
    if (!filename) return FALSE;
    return FALSE;
}

/***********************************************************************
 *      SHAddSubscribeFavorite (ieframe.@)
 */
HRESULT WINAPI SHAddSubscribeFavorite(HWND hwnd, LPCWSTR url, LPCWSTR title,
        DWORD flags, DWORD type, void *task_trigger)
{
    FIXME("(%p, %s, %s, %#lx, %lu, %p)\n", hwnd, debugstr_w(url), debugstr_w(title),
            flags, type, task_trigger);
    return E_NOTIMPL;
}

/***********************************************************************
 *      SoftwareUpdateMessageBox (ieframe.@)
 */
DWORD WINAPI SoftwareUpdateMessageBox(HWND hwnd, LPCWSTR dist_unit, DWORD flags, void *dist_info)
{
    TRACE("(%p, %s, %#lx, %p)\n", hwnd, debugstr_w(dist_unit), flags, dist_info);
    return 3;
}

/***********************************************************************
 *      TriggerFileDownload (ieframe.@)
 */
HRESULT WINAPI TriggerFileDownload(LPCWSTR url)
{
    FIXME("(%s)\n", debugstr_w(url));
    if (!url) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      URLQualifyW (ieframe.@)
 */
HRESULT WINAPI URLQualifyW(LPCWSTR url, DWORD flags, LPWSTR *out_url)
{
    WCHAR buf[INTERNET_MAX_URL_LENGTH];
    DWORD len = ARRAY_SIZE(buf);
    HRESULT hr;

    TRACE("(%s, %#lx, %p)\n", debugstr_w(url), flags, out_url);

    if (!url || !out_url) return E_INVALIDARG;
    *out_url = NULL;

    hr = UrlApplySchemeW(url, buf, &len, URL_APPLY_DEFAULT | URL_APPLY_GUESSSCHEME | URL_APPLY_GUESSFILE);
    if (hr == S_FALSE)
    {
        len = (DWORD)wcslen(url);
        if (len >= ARRAY_SIZE(buf)) return E_INVALIDARG;
        memcpy(buf, url, (len + 1) * sizeof(WCHAR));
        hr = S_OK;
    }
    if (FAILED(hr)) return hr;

    if (!(*out_url = CoTaskMemAlloc((wcslen(buf) + 1) * sizeof(WCHAR))))
        return E_OUTOFMEMORY;
    wcscpy(*out_url, buf);
    return S_OK;
}

/***********************************************************************
 *      URLQualifyA (ieframe.@)
 */
HRESULT WINAPI URLQualifyA(LPCSTR url, DWORD flags, LPSTR *out_url)
{
    WCHAR *url_w, *res_w = NULL;
    int len;
    HRESULT hr;

    TRACE("(%s, %#lx, %p)\n", debugstr_a(url), flags, out_url);

    if (!url || !out_url) return E_INVALIDARG;
    *out_url = NULL;

    len = MultiByteToWideChar(CP_ACP, 0, url, -1, NULL, 0);
    if (len <= 0) return HRESULT_FROM_WIN32(GetLastError());
    if (!(url_w = malloc((size_t)len * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    MultiByteToWideChar(CP_ACP, 0, url, -1, url_w, len);

    hr = URLQualifyW(url_w, flags, &res_w);
    free(url_w);
    if (FAILED(hr)) return hr;

    len = WideCharToMultiByte(CP_ACP, 0, res_w, -1, NULL, 0, NULL, NULL);
    if (len <= 0 || !(*out_url = CoTaskMemAlloc((size_t)len)))
    {
        CoTaskMemFree(res_w);
        return E_OUTOFMEMORY;
    }
    WideCharToMultiByte(CP_ACP, 0, res_w, -1, *out_url, len, NULL, NULL);
    CoTaskMemFree(res_w);
    return S_OK;
}
