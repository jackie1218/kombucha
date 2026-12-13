/*
 * Clean-room Win11 urlmon.dll exports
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "urlmon_main.h"
#include "hlink.h"
#include "exdisp.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(urlmon);

extern HRESULT WINAPI PrivateCoInternetCanonicalizeIUri(IUri *uri, DWORD flags, IUri **out,
        DWORD_PTR reserved, IUnknown *protocol_info);

static CRITICAL_SECTION urlmon_exports_cs;
static CRITICAL_SECTION_DEBUG urlmon_exports_cs_debug =
{
    0, 0, &urlmon_exports_cs,
    { &urlmon_exports_cs_debug.ProcessLocksList, &urlmon_exports_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": urlmon_exports_cs") }
};
static CRITICAL_SECTION urlmon_exports_cs = { &urlmon_exports_cs_debug, -1, 0, 0, 0, 0 };

static DWORD mobile_app_compat_mode = 0;
static BOOL mobile_force_desktop_mode = FALSE;
static LONG restrict_http2_flags = 0;
static IInternetSecurityManager *permanent_sec_mgr = NULL;

/***********************************************************************
 *      CDLGetLongPathNameA (urlmon.1)
 */
DWORD WINAPI CDLGetLongPathNameA(LPSTR out_buf, LPCSTR short_path, DWORD buf_len)
{
    TRACE("(%p, %s, %lu)\n", out_buf, debugstr_a(short_path), buf_len);
    return GetLongPathNameA(short_path, out_buf, buf_len);
}

/***********************************************************************
 *      CDLGetLongPathNameW (urlmon.2)
 */
DWORD WINAPI CDLGetLongPathNameW(LPWSTR out_buf, LPCWSTR short_path, DWORD buf_len)
{
    TRACE("(%p, %s, %lu)\n", out_buf, debugstr_w(short_path), buf_len);
    return GetLongPathNameW(short_path, out_buf, buf_len);
}

/***********************************************************************
 *      CAuthenticateHostUI_CreateInstance (urlmon.@)
 */
HRESULT WINAPI CAuthenticateHostUI_CreateInstance(IUnknown *outer, REFIID riid, void **out)
{
    FIXME("(%p, %s, %p)\n", outer, debugstr_guid(riid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    return E_NOINTERFACE;
}

/***********************************************************************
 *      CORPolicyProvider (urlmon.@)
 */
LONG WINAPI CORPolicyProvider(void *prov_data)
{
    FIXME("(%p)\n", prov_data);
    if (!prov_data) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      CoInternetCanonicalizeIUri (urlmon.@)
 */
HRESULT WINAPI CoInternetCanonicalizeIUri(IUri *uri, DWORD flags, IUri **out)
{
    TRACE("(%p, %#lx, %p)\n", uri, flags, out);
    return PrivateCoInternetCanonicalizeIUri(uri, flags, out, 0, NULL);
}

/***********************************************************************
 *      CoInternetFeatureSettingsChanged (urlmon.@)
 */
HRESULT WINAPI CoInternetFeatureSettingsChanged(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *      CoInternetGetMobileBrowserAppCompatMode (urlmon.@)
 */
HRESULT WINAPI CoInternetGetMobileBrowserAppCompatMode(DWORD *mode)
{
    TRACE("(%p)\n", mode);
    if (!mode) return E_INVALIDARG;
    EnterCriticalSection(&urlmon_exports_cs);
    *mode = mobile_app_compat_mode;
    LeaveCriticalSection(&urlmon_exports_cs);
    return S_OK;
}

/***********************************************************************
 *      CoInternetSetMobileBrowserAppCompatMode (urlmon.@)
 */
HRESULT WINAPI CoInternetSetMobileBrowserAppCompatMode(DWORD mode)
{
    TRACE("(%lu)\n", mode);
    EnterCriticalSection(&urlmon_exports_cs);
    mobile_app_compat_mode = mode;
    LeaveCriticalSection(&urlmon_exports_cs);
    return S_OK;
}

/***********************************************************************
 *      CoInternetGetMobileBrowserForceDesktopMode (urlmon.@)
 */
HRESULT WINAPI CoInternetGetMobileBrowserForceDesktopMode(BOOL *force_desktop)
{
    TRACE("(%p)\n", force_desktop);
    if (!force_desktop) return E_INVALIDARG;
    EnterCriticalSection(&urlmon_exports_cs);
    *force_desktop = mobile_force_desktop_mode;
    LeaveCriticalSection(&urlmon_exports_cs);
    return S_OK;
}

/***********************************************************************
 *      CoInternetSetMobileBrowserForceDesktopMode (urlmon.@)
 */
HRESULT WINAPI CoInternetSetMobileBrowserForceDesktopMode(BOOL force_desktop)
{
    TRACE("(%d)\n", force_desktop);
    EnterCriticalSection(&urlmon_exports_cs);
    mobile_force_desktop_mode = !!force_desktop;
    LeaveCriticalSection(&urlmon_exports_cs);
    return S_OK;
}

/***********************************************************************
 *      CoInternetIsFeatureEnabledForIUri (urlmon.@)
 */
HRESULT WINAPI CoInternetIsFeatureEnabledForIUri(INTERNETFEATURELIST feature, DWORD flags,
        IUri *uri, IInternetSecurityManagerEx2 *sec_mgr)
{
    BSTR url = NULL;
    HRESULT hr;

    TRACE("(%d, %#lx, %p, %p)\n", feature, flags, uri, sec_mgr);

    if (uri && SUCCEEDED(IUri_GetAbsoluteUri(uri, &url)) && url)
    {
        hr = CoInternetIsFeatureEnabledForUrl(feature, flags, url, (IInternetSecurityManager *)sec_mgr);
        SysFreeString(url);
        return hr;
    }
    return CoInternetIsFeatureEnabled(feature, flags);
}

/***********************************************************************
 *      CompatFlagsFromClsid (urlmon.@)
 */
HRESULT WINAPI CompatFlagsFromClsid(const CLSID *clsid, DWORD *compat_flags, DWORD *misc_flags)
{
    WCHAR key_path[128];
    HKEY hkey;
    DWORD type, size, val = 0;

    TRACE("(%s, %p, %p)\n", debugstr_guid(clsid), compat_flags, misc_flags);

    if (!clsid || !compat_flags || !misc_flags)
        return E_INVALIDARG;

    *compat_flags = 0;
    *misc_flags = 0;

    swprintf(key_path, ARRAY_SIZE(key_path),
            L"Software\\Microsoft\\Internet Explorer\\ActiveX Compatibility\\{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
            clsid->Data1, clsid->Data2, clsid->Data3,
            clsid->Data4[0], clsid->Data4[1], clsid->Data4[2], clsid->Data4[3],
            clsid->Data4[4], clsid->Data4[5], clsid->Data4[6], clsid->Data4[7]);

    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, key_path, 0, KEY_READ, &hkey))
    {
        size = sizeof(val);
        if (!RegQueryValueExW(hkey, L"Compatibility Flags", NULL, &type, (BYTE *)&val, &size) && type == REG_DWORD)
            *compat_flags = val;
        RegCloseKey(hkey);
    }
    return S_OK;
}

/***********************************************************************
 *      FileBearsMarkOfTheWeb (urlmon.@)
 */
BOOL WINAPI FileBearsMarkOfTheWeb(LPCWSTR path, LPWSTR *url_out)
{
    TRACE("(%s, %p)\n", debugstr_w(path), url_out);
    if (url_out) *url_out = NULL;
    return FALSE;
}

/***********************************************************************
 *      GetAddSitesFileUrl (urlmon.@)
 */
HRESULT WINAPI GetAddSitesFileUrl(LPWSTR *url_out)
{
    FIXME("(%p)\n", url_out);
    if (!url_out) return E_INVALIDARG;
    *url_out = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      GetIDNFlagsForUri (urlmon.@)
 */
DWORD WINAPI GetIDNFlagsForUri(IUri *uri)
{
    TRACE("(%p)\n", uri);
    return 0;
}

/***********************************************************************
 *      GetLabelsFromNamedHost (urlmon.@)
 */
HRESULT WINAPI GetLabelsFromNamedHost(LPCWSTR host, DWORD host_len, DWORD *label_count,
        LPCWSTR *labels, DWORD *label_lens)
{
    DWORD count = 0;
    const WCHAR *p, *end;

    TRACE("(%s, %lu, %p, %p, %p)\n", debugstr_wn(host, host_len), host_len, label_count,
            labels, label_lens);

    if (!host || !label_count) return E_INVALIDARG;
    end = host + host_len;
    p = host;

    while (p < end)
    {
        const WCHAR *dot = p;
        while (dot < end && *dot != '.')
            dot++;
        if (labels && count < *label_count)
            labels[count] = p;
        if (label_lens && count < *label_count)
            label_lens[count] = (DWORD)(dot - p);
        count++;
        p = (dot < end) ? dot + 1 : end;
    }

    *label_count = count;
    return S_OK;
}

/***********************************************************************
 *      GetUrlmonThreadNotificationHwnd (urlmon.@)
 */
HWND WINAPI GetUrlmonThreadNotificationHwnd(void)
{
    TRACE("()\n");
    return NULL;
}

/***********************************************************************
 *      GetZoneFromAlternateDataStreamEx (urlmon.@)
 */
HRESULT WINAPI GetZoneFromAlternateDataStreamEx(LPCWSTR path, DWORD *zone)
{
    TRACE("(%s, %p)\n", debugstr_w(path), zone);
    if (!path || !zone) return E_INVALIDARG;
    *zone = URLZONE_LOCAL_MACHINE;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

/***********************************************************************
 *      IECompatLogCSSFix (urlmon.@)
 */
HRESULT WINAPI IECompatLogCSSFix(LPCWSTR url, LPCWSTR detail, DWORD flags)
{
    TRACE("(%s, %s, %#lx)\n", debugstr_w(url), debugstr_w(detail), flags);
    return S_OK;
}

/***********************************************************************
 *      IEGetUserPrivateNamespaceName (urlmon.@)
 */
LPCWSTR WINAPI IEGetUserPrivateNamespaceName(void)
{
    TRACE("()\n");
    return L"IEUser";
}

/***********************************************************************
 *      IsIntranetAvailable (urlmon.@)
 */
BOOL WINAPI IsIntranetAvailable(void)
{
    TRACE("()\n");
    return FALSE;
}

/***********************************************************************
 *      IsJITInProgress (urlmon.@)
 */
BOOL WINAPI IsJITInProgress(void)
{
    TRACE("()\n");
    return FALSE;
}

/***********************************************************************
 *      QueryAssociations (urlmon.@)
 */
HRESULT WINAPI QueryAssociations(DWORD flags, DWORD assoc_str, LPCWSTR extra, void *out)
{
    FIXME("(%#lx, %lu, %s, %p)\n", flags, assoc_str, debugstr_w(extra), out);
    return E_NOTIMPL;
}

/***********************************************************************
 *      QueryClsidAssociation (urlmon.@)
 */
HRESULT WINAPI QueryClsidAssociation(DWORD flags, LPCWSTR mime_or_ext, CLSID *clsid)
{
    FIXME("(%#lx, %s, %p)\n", flags, debugstr_w(mime_or_ext), clsid);
    if (!clsid) return E_INVALIDARG;
    memset(clsid, 0, sizeof(*clsid));
    return E_NOTIMPL;
}

/***********************************************************************
 *      RegisterWebPlatformPermanentSecurityManager (urlmon.@)
 */
HRESULT WINAPI RegisterWebPlatformPermanentSecurityManager(IInternetSecurityManager *sec_mgr)
{
    TRACE("(%p)\n", sec_mgr);
    if (!sec_mgr) return E_INVALIDARG;
    EnterCriticalSection(&urlmon_exports_cs);
    if (permanent_sec_mgr)
        IInternetSecurityManager_Release(permanent_sec_mgr);
    permanent_sec_mgr = sec_mgr;
    IInternetSecurityManager_AddRef(permanent_sec_mgr);
    LeaveCriticalSection(&urlmon_exports_cs);
    return S_OK;
}

/***********************************************************************
 *      UnregisterWebPlatformPermanentSecurityManager (urlmon.@)
 */
HRESULT WINAPI UnregisterWebPlatformPermanentSecurityManager(void)
{
    TRACE("()\n");
    EnterCriticalSection(&urlmon_exports_cs);
    if (permanent_sec_mgr)
    {
        IInternetSecurityManager_Release(permanent_sec_mgr);
        permanent_sec_mgr = NULL;
    }
    LeaveCriticalSection(&urlmon_exports_cs);
    return S_OK;
}

/***********************************************************************
 *      RestrictHTTP2 (urlmon.@)
 */
HRESULT WINAPI RestrictHTTP2(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
    InterlockedExchange(&restrict_http2_flags, (LONG)flags);
    return S_OK;
}

/***********************************************************************
 *      SetAccessForIEAppContainer (urlmon.@)
 */
HRESULT WINAPI SetAccessForIEAppContainer(HANDLE obj, DWORD obj_type, DWORD access_flags)
{
    FIXME("(%p, %lu, %#lx)\n", obj, obj_type, access_flags);
    return S_OK;
}

/***********************************************************************
 *      ShouldDisplayPunycodeForUri (urlmon.@)
 */
BOOL WINAPI ShouldDisplayPunycodeForUri(IUri *uri)
{
    TRACE("(%p)\n", uri);
    return FALSE;
}

/***********************************************************************
 *      ShowTrustAlertDialog (urlmon.@)
 */
HRESULT WINAPI ShowTrustAlertDialog(HWND parent, IInternetSecurityManager *sec_mgr,
        void *dialog_data, LPCWSTR url)
{
    FIXME("(%p, %p, %p, %s)\n", parent, sec_mgr, dialog_data, debugstr_w(url));
    return E_NOTIMPL;
}

/***********************************************************************
 *      UrlmonCleanupCurrentThread (urlmon.@)
 */
void WINAPI UrlmonCleanupCurrentThread(void)
{
    TRACE("()\n");
}

/***********************************************************************
 *      AsyncGetClassBits (urlmon.@)
 */
HRESULT WINAPI AsyncGetClassBits(REFCLSID rclsid, LPCWSTR mime_type, LPCWSTR file_ext,
        DWORD ver_ms, DWORD ver_ls, LPCWSTR code_base, IBindCtx *pbc, DWORD clsctx,
        REFIID riid, DWORD flags, DWORD reserved)
{
    FIXME("(%s, %s, %s, %#lx, %#lx, %s, %p, %#lx, %s, %#lx, %#lx)\n",
            debugstr_guid(rclsid), debugstr_w(mime_type), debugstr_w(file_ext),
            ver_ms, ver_ls, debugstr_w(code_base), pbc, clsctx, debugstr_guid(riid), flags, reserved);
    return E_NOTIMPL;
}

/***********************************************************************
 *      CoInstall (urlmon.@)
 */
HRESULT WINAPI CoInstall(IBindCtx *pbc, DWORD flags, uCLSSPEC *class_spec,
        QUERYCONTEXT *query, LPWSTR code_base)
{
    FIXME("(%p, %#lx, %p, %p, %s)\n", pbc, flags, class_spec, query, debugstr_w(code_base));
    return E_NOTIMPL;
}

/***********************************************************************
 *      PrivateCoInstall (urlmon.@)
 */
HRESULT WINAPI PrivateCoInstall(IBindCtx *pbc, DWORD flags, uCLSSPEC *class_spec,
        QUERYCONTEXT *query, LPWSTR code_base)
{
    FIXME("(%p, %#lx, %p, %p, %s)\n", pbc, flags, class_spec, query, debugstr_w(code_base));
    return E_NOTIMPL;
}

/***********************************************************************
 *      CoInternetGetProtocolFlags (urlmon.@)
 */
HRESULT WINAPI CoInternetGetProtocolFlags(LPCWSTR url, DWORD *flags, DWORD reserved)
{
    TRACE("(%s, %p, %#lx)\n", debugstr_w(url), flags, reserved);
    return E_NOTIMPL;
}

/***********************************************************************
 *      FindMediaType (urlmon.@)
 */
HRESULT WINAPI FindMediaType(LPCSTR media_type, CLIPFORMAT *cf_out)
{
    UINT cf;

    TRACE("(%s, %p)\n", debugstr_a(media_type), cf_out);

    if (!media_type || !cf_out) return E_INVALIDARG;
    *cf_out = 0;

    cf = RegisterClipboardFormatA(media_type);
    if (!cf) return HRESULT_FROM_WIN32(GetLastError());
    *cf_out = (CLIPFORMAT)cf;
    return S_OK;
}

/***********************************************************************
 *      FindMediaTypeClass (urlmon.@)
 */
HRESULT WINAPI FindMediaTypeClass(IBindCtx *pbc, LPCSTR media_type, CLSID *clsid, DWORD reserved)
{
    WCHAR key_path[256], clsid_str[64];
    HKEY hkey;
    DWORD type, size;
    int len;

    TRACE("(%p, %s, %p, %#lx)\n", pbc, debugstr_a(media_type), clsid, reserved);

    if (!media_type || !clsid) return E_INVALIDARG;
    memset(clsid, 0, sizeof(*clsid));

    wcscpy(key_path, L"MIME\\Database\\Content Type\\");
    len = (int)wcslen(key_path);
    if (!MultiByteToWideChar(CP_ACP, 0, media_type, -1, key_path + len, ARRAY_SIZE(key_path) - len))
        return E_INVALIDARG;

    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, key_path, 0, KEY_READ, &hkey))
        return REGDB_E_CLASSNOTREG;

    size = sizeof(clsid_str);
    if (!RegQueryValueExW(hkey, L"CLSID", NULL, &type, (BYTE *)clsid_str, &size) && type == REG_SZ)
    {
        RegCloseKey(hkey);
        return CLSIDFromString(clsid_str, clsid);
    }

    RegCloseKey(hkey);
    return REGDB_E_CLASSNOTREG;
}

/***********************************************************************
 *      RegisterMediaTypeClass (urlmon.@)
 */
HRESULT WINAPI RegisterMediaTypeClass(IBindCtx *pbc, UINT types, const LPCSTR *types_str,
        CLSID *clsids, DWORD reserved)
{
    FIXME("(%p, %u, %p, %p, %#lx)\n", pbc, types, types_str, clsids, reserved);
    if (!pbc || (types && (!types_str || !clsids))) return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *      GetClassURL (urlmon.@)
 */
HRESULT WINAPI GetClassURL(LPCWSTR url, CLSID *clsid)
{
    TRACE("(%s, %p)\n", debugstr_w(url), clsid);
    return E_NOTIMPL;
}

/***********************************************************************
 *      GetComponentIDFromCLSSPEC (urlmon.@)
 */
HRESULT WINAPI GetComponentIDFromCLSSPEC(uCLSSPEC *class_spec, LPSTR *component_id)
{
    TRACE("(%p, %p)\n", class_spec, component_id);
    if (!class_spec || !component_id) return E_INVALIDARG;
    *component_id = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      GetMarkOfTheWeb (urlmon.@)
 */
HRESULT WINAPI GetMarkOfTheWeb(LPCSTR url, LPCSTR file, DWORD flags, LPSTR *mark_out)
{
    size_t url_len, total;
    LPSTR buf;

    TRACE("(%s, %s, %#lx, %p)\n", debugstr_a(url), debugstr_a(file), flags, mark_out);

    if (!mark_out) return E_POINTER;
    *mark_out = NULL;
    if (!url) return E_INVALIDARG;

    url_len = strlen(url);
    total = url_len + 40;
    if (!(buf = CoTaskMemAlloc(total)))
        return E_OUTOFMEMORY;

    snprintf(buf, total, "<!-- saved from url=(%04u)%s -->\r\n", (unsigned int)url_len, url);
    *mark_out = buf;
    return S_OK;
}

/***********************************************************************
 *      HlinkGoBack (urlmon.@)
 */
HRESULT WINAPI HlinkGoBack(IUnknown *unk)
{
    IHlinkFrame *frame;
    HRESULT hr;

    TRACE("(%p)\n", unk);
    if (!unk) return E_INVALIDARG;

    hr = IUnknown_QueryInterface(unk, &IID_IHlinkFrame, (void **)&frame);
    if (SUCCEEDED(hr))
    {
        hr = IHlinkFrame_UpdateHlink(frame, 0, NULL, NULL, NULL);
        IHlinkFrame_Release(frame);
        return hr;
    }
    return E_NOINTERFACE;
}

/***********************************************************************
 *      HlinkGoForward (urlmon.@)
 */
HRESULT WINAPI HlinkGoForward(IUnknown *unk)
{
    IHlinkFrame *frame;
    HRESULT hr;

    TRACE("(%p)\n", unk);
    if (!unk) return E_INVALIDARG;

    hr = IUnknown_QueryInterface(unk, &IID_IHlinkFrame, (void **)&frame);
    if (SUCCEEDED(hr))
    {
        hr = IHlinkFrame_UpdateHlink(frame, 0, NULL, NULL, NULL);
        IHlinkFrame_Release(frame);
        return hr;
    }
    return E_NOINTERFACE;
}

/***********************************************************************
 *      HlinkNavigateMoniker (urlmon.@)
 */
HRESULT WINAPI HlinkNavigateMoniker(IUnknown *unk, IMoniker *moniker)
{
    TRACE("(%p, %p)\n", unk, moniker);
    if (!moniker) return E_INVALIDARG;
    return HlinkSimpleNavigateToMoniker(moniker, NULL, NULL, unk, NULL, NULL, 0, 0);
}

/***********************************************************************
 *      IEInstallScope (urlmon.@)
 */
HRESULT WINAPI IEInstallScope(DWORD *scope)
{
    TRACE("(%p)\n", scope);
    if (!scope) return E_INVALIDARG;
    *scope = 1; /* IESCOPE_USER */
    return S_OK;
}

/***********************************************************************
 *      SetSoftwareUpdateAdvertisementState (urlmon.@)
 */
HRESULT WINAPI SetSoftwareUpdateAdvertisementState(LPCWSTR dist_unit, DWORD ad_state,
        DWORD ver_ms, DWORD ver_ls)
{
    TRACE("(%s, %lu, %#lx, %#lx)\n", debugstr_w(dist_unit), ad_state, ver_ms, ver_ls);
    return E_NOTIMPL;
}

/***********************************************************************
 *      URLDownloadA (urlmon.@)
 */
HRESULT WINAPI URLDownloadA(IUnknown *caller, LPCSTR url, LPCSTR file_name,
        DWORD reserved, IBindStatusCallback *callback)
{
    TRACE("(%p, %s, %s, %#lx, %p)\n", caller, debugstr_a(url), debugstr_a(file_name), reserved, callback);
    if (!url) return E_INVALIDARG;
    if (file_name)
        return URLDownloadToFileA(caller, url, file_name, reserved, callback);
    return URLOpenStreamA(caller, url, reserved, callback);
}

/***********************************************************************
 *      URLDownloadW (urlmon.@)
 */
HRESULT WINAPI URLDownloadW(IUnknown *caller, LPCWSTR url, LPCWSTR file_name,
        DWORD reserved, IBindStatusCallback *callback)
{
    TRACE("(%p, %s, %s, %#lx, %p)\n", caller, debugstr_w(url), debugstr_w(file_name), reserved, callback);
    if (!url) return E_INVALIDARG;
    if (file_name)
        return URLDownloadToFileW(caller, url, file_name, reserved, callback);
    return URLOpenStreamW(caller, url, reserved, callback);
}

/***********************************************************************
 *      URLOpenPullStreamA (urlmon.@)
 */
HRESULT WINAPI URLOpenPullStreamA(IUnknown *caller, LPCSTR url, DWORD reserved,
        IBindStatusCallback *callback)
{
    WCHAR *url_w;
    int len;
    HRESULT hr;

    TRACE("(%p, %s, %#lx, %p)\n", caller, debugstr_a(url), reserved, callback);

    if (!url) return E_INVALIDARG;
    len = MultiByteToWideChar(CP_ACP, 0, url, -1, NULL, 0);
    if (len <= 0) return HRESULT_FROM_WIN32(GetLastError());
    if (!(url_w = malloc((size_t)len * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    MultiByteToWideChar(CP_ACP, 0, url, -1, url_w, len);
    hr = URLOpenPullStreamW(caller, url_w, reserved, callback);
    free(url_w);
    return hr;
}

/***********************************************************************
 *      UrlMkBuildVersion (urlmon.@)
 */
DWORD WINAPI UrlMkBuildVersion(void)
{
    TRACE("()\n");
    return 0x00170001;
}

/***********************************************************************
 *      WriteHitLogging (urlmon.@)
 */
BOOL WINAPI WriteHitLogging(void *logging_info)
{
    FIXME("(%p)\n", logging_info);
    if (!logging_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *      ZonesReInit (urlmon.@)
 */
HRESULT WINAPI ZonesReInit(DWORD reserved)
{
    TRACE("(%#lx)\n", reserved);
    return S_OK;
}
