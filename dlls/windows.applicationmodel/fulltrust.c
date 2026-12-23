/* WinRT Windows.ApplicationModel.FullTrustProcessLauncher Implementation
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

/* =====================================================================
 * Minimal XML scan for <desktop:Extension Category="windows.fullTrustProcess">
 * ===================================================================== */
static char *ft_read_utf8_file(const WCHAR *path, DWORD *out_size)
{
    HANDLE hf;
    LARGE_INTEGER li;
    DWORD rd = 0;
    char *buf;

    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                     OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(hf, &li) || li.QuadPart <= 0 || li.QuadPart > 4 * 1024 * 1024)
    {
        CloseHandle(hf);
        return NULL;
    }
    if (!(buf = malloc((size_t)li.QuadPart + 1)))
    {
        CloseHandle(hf);
        return NULL;
    }
    if (!ReadFile(hf, buf, (DWORD)li.QuadPart, &rd, NULL))
    {
        free(buf);
        CloseHandle(hf);
        return NULL;
    }
    CloseHandle(hf);
    buf[rd] = '\0';
    if (out_size) *out_size = rd;
    return buf;
}

static BOOL ft_is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static BOOL ft_is_namech(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ':';
}

static const char *ft_local_name(const char *s, size_t len, size_t *out_len)
{
    const char *c = memchr(s, ':', len);
    if (c) { *out_len = len - (size_t)(c - s) - 1; return c + 1; }
    *out_len = len;
    return s;
}

static WCHAR *ft_utf8_dup(const char *src, size_t src_len)
{
    int wlen;
    WCHAR *w;

    if (!src || !src_len) return wcsdup(L"");
    wlen = MultiByteToWideChar(CP_UTF8, 0, src, (int)src_len, NULL, 0);
    if (wlen <= 0) return wcsdup(L"");
    if (!(w = malloc(((size_t)wlen + 1) * sizeof(WCHAR)))) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, src, (int)src_len, w, wlen);
    w[wlen] = 0;
    return w;
}

static WCHAR *ft_xml_attr_dup(const char *tag_s, const char *tag_e, const char *attr)
{
    size_t alen = strlen(attr);
    const char *p = tag_s;

    while (p < tag_e && !ft_is_space(*p)) p++;
    while (p < tag_e)
    {
        const char *ns, *vs, *ve, *loc;
        size_t nl, ll;
        char q;
        while (p < tag_e && ft_is_space(*p)) p++;
        if (p >= tag_e || *p == '/' || *p == '>') break;
        ns = p;
        while (p < tag_e && ft_is_namech(*p)) p++;
        nl = (size_t)(p - ns);
        while (p < tag_e && ft_is_space(*p)) p++;
        if (p >= tag_e || *p != '=') continue;
        p++;
        while (p < tag_e && ft_is_space(*p)) p++;
        if (p >= tag_e || (*p != '"' && *p != '\'')) break;
        q = *p++;
        vs = p;
        while (p < tag_e && *p != q) p++;
        ve = p;
        if (p < tag_e) p++;
        loc = ft_local_name(ns, nl, &ll);
        if (ll == alen && !memcmp(loc, attr, alen))
            return ft_utf8_dup(vs, (size_t)(ve - vs));
    }
    return NULL;
}

static BOOL ft_xml_find_tag(const char *start, const char *end, const char *tag,
                            const char **out_os, const char **out_oe,
                            const char **out_is, const char **out_ie,
                            const char **out_next)
{
    size_t tlen = strlen(tag);
    const char *p = start;

    while (p < end)
    {
        const char *lt = memchr(p, '<', (size_t)(end - p));
        const char *gt, *ns, *loc;
        size_t nl, ll;
        BOOL self_close = FALSE;

        if (!lt) return FALSE;
        p = lt + 1;
        if (p >= end) return FALSE;
        if (end - p >= 3 && !memcmp(p, "!--", 3))
        {
            const char *ce = strstr(p + 3, "-->");
            if (!ce || ce >= end) return FALSE;
            p = ce + 3;
            continue;
        }
        if (*p == '?' || *p == '!' || *p == '/')
        {
            gt = memchr(p, '>', (size_t)(end - p));
            if (!gt) return FALSE;
            p = gt + 1;
            continue;
        }
        ns = p;
        while (p < end && ft_is_namech(*p)) p++;
        nl = (size_t)(p - ns);
        gt = p;
        while (gt < end && *gt != '>')
        {
            if (*gt == '"' || *gt == '\'')
            {
                char q = *gt++;
                while (gt < end && *gt != q) gt++;
            }
            if (gt < end) gt++;
        }
        if (gt >= end) return FALSE;
        if (gt > ns && *(gt - 1) == '/') self_close = TRUE;

        loc = ft_local_name(ns, nl, &ll);
        if (ll == tlen && !memcmp(loc, tag, tlen))
        {
            const char *in_s = self_close ? gt : gt + 1;
            const char *in_e = in_s;
            const char *after = gt + 1;
            if (!self_close)
            {
                const char *q = gt + 1;
                while (q < end)
                {
                    const char *clt = memchr(q, '<', (size_t)(end - q));
                    if (!clt) break;
                    if (clt + 1 < end && clt[1] == '/')
                    {
                        const char *cn = clt + 2, *ce = cn, *cloc;
                        size_t cll;
                        while (ce < end && ft_is_namech(*ce)) ce++;
                        cloc = ft_local_name(cn, (size_t)(ce - cn), &cll);
                        if (cll == tlen && !memcmp(cloc, tag, tlen))
                        {
                            const char *cgt = memchr(ce, '>', (size_t)(end - ce));
                            in_e = clt;
                            after = cgt ? cgt + 1 : ce;
                            break;
                        }
                    }
                    q = clt + 1;
                }
            }
            if (out_os) *out_os = ns;
            if (out_oe) *out_oe = gt;
            if (out_is) *out_is = in_s;
            if (out_ie) *out_ie = in_e;
            if (out_next) *out_next = after;
            return TRUE;
        }
        p = gt + 1;
    }
    return FALSE;
}

static BOOL ft_find_extension_in_range(const char *start, const char *end,
                                       const WCHAR *param_group_id,
                                       WCHAR **out_exe, WCHAR **out_params)
{
    const char *p = start, *os, *oe, *is, *ie, *next;

    while (ft_xml_find_tag(p, end, "Extension", &os, &oe, &is, &ie, &next))
    {
        WCHAR *cat = ft_xml_attr_dup(os, oe, "Category");
        if (cat && !_wcsicmp(cat, L"windows.fullTrustProcess"))
        {
            WCHAR *exe = ft_xml_attr_dup(os, oe, "Executable");
            WCHAR *params = NULL;

            if (param_group_id && param_group_id[0] && is < ie)
            {
                const char *pp = is, *pos, *poe, *pnext;
                while (ft_xml_find_tag(pp, ie, "ParameterGroup", &pos, &poe, NULL, NULL, &pnext))
                {
                    WCHAR *gid = ft_xml_attr_dup(pos, poe, "GroupId");
                    if (!gid) gid = ft_xml_attr_dup(pos, poe, "Id");
                    if (gid && !_wcsicmp(gid, param_group_id))
                    {
                        params = ft_xml_attr_dup(pos, poe, "Parameters");
                        free(gid);
                        break;
                    }
                    free(gid);
                    pp = pnext;
                }
            }
            free(cat);
            if (exe && exe[0])
            {
                *out_exe = exe;
                *out_params = params;
                return TRUE;
            }
            free(exe);
            free(params);
        }
        else
        {
            free(cat);
        }
        p = next;
    }
    return FALSE;
}

static HRESULT launch_fulltrust_process(const WCHAR *app_id, const WCHAR *param_group_id,
                                        const WCHAR *explicit_args, FullTrustLaunchResult *out_res)
{
    struct appmodel_package_data pkg = {0};
    WCHAR manifest_path[MAX_PATH * 2];
    WCHAR exe_full_path[MAX_PATH * 2];
    WCHAR *exe_rel = NULL, *manifest_params = NULL;
    WCHAR *cmdline = NULL;
    const WCHAR *args_use = NULL;
    char *xml = NULL;
    DWORD xml_len = 0;
    BOOL found = FALSE;
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {0};
    HRESULT hr;

    if (out_res) *out_res = FullTrustLaunchResult_FileNotFound;

    if (FAILED(hr = appmodel_load_current_package(&pkg)) || !pkg.installed_path || !pkg.installed_path[0])
    {
        appmodel_package_data_free(&pkg);
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }

    if (wcslen(pkg.installed_path) + 20 >= ARRAY_SIZE(manifest_path))
    {
        appmodel_package_data_free(&pkg);
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }

    wcscpy(manifest_path, pkg.installed_path);
    if (manifest_path[wcslen(manifest_path) - 1] != '\\')
        wcscat(manifest_path, L"\\");
    wcscat(manifest_path, L"AppxManifest.xml");

    xml = ft_read_utf8_file(manifest_path, &xml_len);
    if (!xml)
    {
        appmodel_package_data_free(&pkg);
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }

    if (app_id && app_id[0])
    {
        const char *p = xml, *end = xml + xml_len, *os, *oe, *is, *ie, *next;
        while (ft_xml_find_tag(p, end, "Application", &os, &oe, &is, &ie, &next))
        {
            WCHAR *id = ft_xml_attr_dup(os, oe, "Id");
            if (id && !_wcsicmp(id, app_id))
            {
                found = ft_find_extension_in_range(is, ie, param_group_id, &exe_rel, &manifest_params);
                free(id);
                break;
            }
            free(id);
            p = next;
        }
    }
    if (!found)
        found = ft_find_extension_in_range(xml, xml + xml_len, param_group_id, &exe_rel, &manifest_params);

    free(xml);

    if (!found || !exe_rel || !exe_rel[0])
    {
        free(exe_rel);
        free(manifest_params);
        appmodel_package_data_free(&pkg);
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }

    if (wcslen(pkg.installed_path) + wcslen(exe_rel) + 4 >= ARRAY_SIZE(exe_full_path))
    {
        free(exe_rel);
        free(manifest_params);
        appmodel_package_data_free(&pkg);
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }

    wcscpy(exe_full_path, pkg.installed_path);
    if (exe_full_path[wcslen(exe_full_path) - 1] != '\\' && exe_rel[0] != '\\')
        wcscat(exe_full_path, L"\\");
    wcscat(exe_full_path, exe_rel);

    args_use = (explicit_args && explicit_args[0]) ? explicit_args : manifest_params;
    if (args_use && args_use[0])
    {
        size_t len = wcslen(exe_full_path) + wcslen(args_use) + 8;
        cmdline = malloc(len * sizeof(WCHAR));
        if (cmdline) swprintf(cmdline, len, L"\"%ls\" %ls", exe_full_path, args_use);
    }
    else
    {
        size_t len = wcslen(exe_full_path) + 4;
        cmdline = malloc(len * sizeof(WCHAR));
        if (cmdline) swprintf(cmdline, len, L"\"%ls\"", exe_full_path);
    }

    if (!cmdline)
    {
        hr = E_OUTOFMEMORY;
        if (out_res) *out_res = FullTrustLaunchResult_Unknown;
    }
    else if (CreateProcessW(exe_full_path, cmdline, NULL, NULL, FALSE, 0, NULL, pkg.installed_path, &si, &pi))
    {
        TRACE("Launched full-trust process %s (pid %lu).\n", debugstr_w(exe_full_path), pi.dwProcessId);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        hr = S_OK;
        if (out_res) *out_res = FullTrustLaunchResult_Success;
    }
    else
    {
        DWORD err = GetLastError();
        WARN("CreateProcessW(%s) failed: %lu.\n", debugstr_w(exe_full_path), err);
        hr = HRESULT_FROM_WIN32(err);
        if (out_res)
        {
            if (err == ERROR_ACCESS_DENIED) *out_res = FullTrustLaunchResult_AccessDenied;
            else if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) *out_res = FullTrustLaunchResult_FileNotFound;
            else *out_res = FullTrustLaunchResult_Unknown;
        }
    }

    free(cmdline);
    free(exe_rel);
    free(manifest_params);
    appmodel_package_data_free(&pkg);
    return hr;
}

/* =====================================================================
 * FullTrustProcessLaunchResult
 * ===================================================================== */
struct fulltrust_launch_result
{
    IFullTrustProcessLaunchResult IFullTrustProcessLaunchResult_iface;
    IUnknown *ftm;
    LONG ref;
    FullTrustLaunchResult result;
    HRESULT extended_error;
};

static inline struct fulltrust_launch_result *impl_from_ftlr(IFullTrustProcessLaunchResult *i)
{
    return CONTAINING_RECORD(i, struct fulltrust_launch_result, IFullTrustProcessLaunchResult_iface);
}

static HRESULT WINAPI ftlr_QI(IFullTrustProcessLaunchResult *iface, REFIID iid, void **out)
{
    struct fulltrust_launch_result *impl = impl_from_ftlr(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IFullTrustProcessLaunchResult))
    {
        *out = &impl->IFullTrustProcessLaunchResult_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ftlr_AddRef(IFullTrustProcessLaunchResult *i)
{
    return InterlockedIncrement(&impl_from_ftlr(i)->ref);
}

static ULONG WINAPI ftlr_Release(IFullTrustProcessLaunchResult *i)
{
    struct fulltrust_launch_result *impl = impl_from_ftlr(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI ftlr_GetIids(IFullTrustProcessLaunchResult *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IFullTrustProcessLaunchResult };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI ftlr_GetRCN(IFullTrustProcessLaunchResult *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_FullTrustProcessLaunchResult,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_FullTrustProcessLaunchResult), n);
}

static HRESULT WINAPI ftlr_GetTL(IFullTrustProcessLaunchResult *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ftlr_get_LaunchResult(IFullTrustProcessLaunchResult *i, FullTrustLaunchResult *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_ftlr(i)->result;
    return S_OK;
}

static HRESULT WINAPI ftlr_get_ExtendedError(IFullTrustProcessLaunchResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_ftlr(i)->extended_error;
    return S_OK;
}

static const IFullTrustProcessLaunchResultVtbl ftlr_vtbl =
{
    ftlr_QI, ftlr_AddRef, ftlr_Release, ftlr_GetIids, ftlr_GetRCN, ftlr_GetTL,
    ftlr_get_LaunchResult, ftlr_get_ExtendedError,
};

static HRESULT fulltrust_launch_result_create(FullTrustLaunchResult res, HRESULT ext_err,
                                              IFullTrustProcessLaunchResult **out)
{
    struct fulltrust_launch_result *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IFullTrustProcessLaunchResult_iface.lpVtbl = &ftlr_vtbl;
    impl->ref = 1;
    impl->result = res;
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IFullTrustProcessLaunchResult_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IFullTrustProcessLaunchResult_iface;
    return S_OK;
}

/* =====================================================================
 * FullTrustProcessLauncher Statics & ActivationFactory
 * ===================================================================== */
struct fulltrust_launcher_statics
{
    IActivationFactory IActivationFactory_iface;
    IFullTrustProcessLauncherStatics IFullTrustProcessLauncherStatics_iface;
    IFullTrustProcessLauncherStatics2 IFullTrustProcessLauncherStatics2_iface;
    LONG ref;
};

static inline struct fulltrust_launcher_statics *impl_from_ftl_factory(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct fulltrust_launcher_statics, IActivationFactory_iface);
}

static HRESULT WINAPI ftl_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct fulltrust_launcher_statics *impl = impl_from_ftl_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IFullTrustProcessLauncherStatics))
    {
        *out = &impl->IFullTrustProcessLauncherStatics_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IFullTrustProcessLauncherStatics2))
    {
        *out = &impl->IFullTrustProcessLauncherStatics2_iface; IInspectable_AddRef(*out); return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ftl_factory_AddRef(IActivationFactory *i)
{
    return InterlockedIncrement(&impl_from_ftl_factory(i)->ref);
}

static ULONG WINAPI ftl_factory_Release(IActivationFactory *i)
{
    return InterlockedDecrement(&impl_from_ftl_factory(i)->ref);
}

static HRESULT WINAPI ftl_factory_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] =
    {
        IID_IActivationFactory, IID_IFullTrustProcessLauncherStatics, IID_IFullTrustProcessLauncherStatics2,
    };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI ftl_factory_GetRCN(IActivationFactory *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_FullTrustProcessLauncher,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_FullTrustProcessLauncher), n);
}

static HRESULT WINAPI ftl_factory_GetTL(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ftl_factory_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl ftl_factory_vtbl =
{
    ftl_factory_QI, ftl_factory_AddRef, ftl_factory_Release,
    ftl_factory_GetIids, ftl_factory_GetRCN, ftl_factory_GetTL,
    ftl_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(ftl_s1, IFullTrustProcessLauncherStatics, struct fulltrust_launcher_statics, IActivationFactory_iface)
static HRESULT WINAPI ftl_s1_LaunchCurrent(IFullTrustProcessLauncherStatics *i, IAsyncAction **action)
{
    HRESULT launch_hr;
    TRACE("iface %p, action %p.\n", i, action);
    if (!action) return E_INVALIDARG;
    *action = NULL;
    launch_hr = launch_fulltrust_process(NULL, NULL, NULL, NULL);
    return appmodel_async_action_create(launch_hr, action);
}

static HRESULT WINAPI ftl_s1_LaunchCurrentWithParams(IFullTrustProcessLauncherStatics *i,
    HSTRING param_group_id, IAsyncAction **action)
{
    const WCHAR *gid = param_group_id ? WindowsGetStringRawBuffer(param_group_id, NULL) : NULL;
    HRESULT launch_hr;
    TRACE("iface %p, param_group_id %s, action %p.\n", i, debugstr_hstring(param_group_id), action);
    if (!action) return E_INVALIDARG;
    *action = NULL;
    launch_hr = launch_fulltrust_process(NULL, gid, NULL, NULL);
    return appmodel_async_action_create(launch_hr, action);
}

static HRESULT WINAPI ftl_s1_LaunchForApp(IFullTrustProcessLauncherStatics *i,
    HSTRING app_id, IAsyncAction **action)
{
    const WCHAR *aid = app_id ? WindowsGetStringRawBuffer(app_id, NULL) : NULL;
    HRESULT launch_hr;
    TRACE("iface %p, app_id %s, action %p.\n", i, debugstr_hstring(app_id), action);
    if (!action) return E_INVALIDARG;
    *action = NULL;
    launch_hr = launch_fulltrust_process(aid, NULL, NULL, NULL);
    return appmodel_async_action_create(launch_hr, action);
}

static HRESULT WINAPI ftl_s1_LaunchForAppWithParams(IFullTrustProcessLauncherStatics *i,
    HSTRING app_id, HSTRING param_group_id, IAsyncAction **action)
{
    const WCHAR *aid = app_id ? WindowsGetStringRawBuffer(app_id, NULL) : NULL;
    const WCHAR *gid = param_group_id ? WindowsGetStringRawBuffer(param_group_id, NULL) : NULL;
    HRESULT launch_hr;
    TRACE("iface %p, app_id %s, param_group_id %s, action %p.\n",
          i, debugstr_hstring(app_id), debugstr_hstring(param_group_id), action);
    if (!action) return E_INVALIDARG;
    *action = NULL;
    launch_hr = launch_fulltrust_process(aid, gid, NULL, NULL);
    return appmodel_async_action_create(launch_hr, action);
}

static const IFullTrustProcessLauncherStaticsVtbl ftl_s1_vtbl =
{
    ftl_s1_QueryInterface, ftl_s1_AddRef, ftl_s1_Release,
    ftl_s1_GetIids, ftl_s1_GetRuntimeClassName, ftl_s1_GetTrustLevel,
    ftl_s1_LaunchCurrent, ftl_s1_LaunchCurrentWithParams,
    ftl_s1_LaunchForApp, ftl_s1_LaunchForAppWithParams,
};

DEFINE_IINSPECTABLE(ftl_s2, IFullTrustProcessLauncherStatics2, struct fulltrust_launcher_statics, IActivationFactory_iface)
static HRESULT WINAPI ftl_s2_LaunchCurrentWithArgs(IFullTrustProcessLauncherStatics2 *i,
    HSTRING command_line, IAsyncOperation_FullTrustProcessLaunchResult **op)
{
    const WCHAR *args = command_line ? WindowsGetStringRawBuffer(command_line, NULL) : NULL;
    FullTrustLaunchResult lres = FullTrustLaunchResult_FileNotFound;
    IFullTrustProcessLaunchResult *res = NULL;
    HRESULT launch_hr, hr;

    TRACE("iface %p, command_line %s, op %p.\n", i, debugstr_hstring(command_line), op);
    if (!op) return E_INVALIDARG;
    *op = NULL;

    launch_hr = launch_fulltrust_process(NULL, NULL, args, &lres);
    hr = fulltrust_launch_result_create(lres, launch_hr, &res);
    return appmodel_async_obj_create(&IID_IAsyncOperation_FullTrustProcessLaunchResult,
                                     hr, (IUnknown *)res, (void **)op);
}

static HRESULT WINAPI ftl_s2_LaunchForAppWithArgs(IFullTrustProcessLauncherStatics2 *i,
    HSTRING app_id, HSTRING command_line, IAsyncOperation_FullTrustProcessLaunchResult **op)
{
    const WCHAR *aid = app_id ? WindowsGetStringRawBuffer(app_id, NULL) : NULL;
    const WCHAR *args = command_line ? WindowsGetStringRawBuffer(command_line, NULL) : NULL;
    FullTrustLaunchResult lres = FullTrustLaunchResult_FileNotFound;
    IFullTrustProcessLaunchResult *res = NULL;
    HRESULT launch_hr, hr;

    TRACE("iface %p, app_id %s, command_line %s, op %p.\n",
          i, debugstr_hstring(app_id), debugstr_hstring(command_line), op);
    if (!op) return E_INVALIDARG;
    *op = NULL;

    launch_hr = launch_fulltrust_process(aid, NULL, args, &lres);
    hr = fulltrust_launch_result_create(lres, launch_hr, &res);
    return appmodel_async_obj_create(&IID_IAsyncOperation_FullTrustProcessLaunchResult,
                                     hr, (IUnknown *)res, (void **)op);
}

static const IFullTrustProcessLauncherStatics2Vtbl ftl_s2_vtbl =
{
    ftl_s2_QueryInterface, ftl_s2_AddRef, ftl_s2_Release,
    ftl_s2_GetIids, ftl_s2_GetRuntimeClassName, ftl_s2_GetTrustLevel,
    ftl_s2_LaunchCurrentWithArgs, ftl_s2_LaunchForAppWithArgs,
};

static struct fulltrust_launcher_statics ftl_statics_singleton =
{
    { &ftl_factory_vtbl },
    { &ftl_s1_vtbl },
    { &ftl_s2_vtbl },
    1,
};

IActivationFactory *fulltrust_launcher_factory = &ftl_statics_singleton.IActivationFactory_iface;
