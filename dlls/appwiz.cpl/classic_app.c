/* WinRT Windows.Management.Deployment.Preview.ClassicAppManager Implementation (appwiz.cpl)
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

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "initguid.h"
#include "activation.h"

#define WIDL_using_Windows_Foundation
#include "windows.foundation.h"
#define WIDL_using_Windows_Management_Deployment_Preview
#include "windows.management.deployment.preview.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appwizcpl);

static LONG classic_app_module_ref = 0;

static BOOL is_reference_tracker(REFIID iid)
{
    static const IID iid_ref_tracker = {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};
    return IsEqualGUID(iid, &iid_ref_tracker);
}

static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

/* =====================================================================
 * InstalledClassicAppInfo
 * ===================================================================== */
struct installed_classic_app_info
{
    IInstalledClassicAppInfo IInstalledClassicAppInfo_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING display_name;
    HSTRING display_version;
};

static inline struct installed_classic_app_info *impl_from_info(IInstalledClassicAppInfo *i)
{
    return CONTAINING_RECORD(i, struct installed_classic_app_info, IInstalledClassicAppInfo_iface);
}

static HRESULT WINAPI info_QI(IInstalledClassicAppInfo *iface, REFIID iid, void **out)
{
    struct installed_classic_app_info *impl = impl_from_info(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IInstalledClassicAppInfo))
    {
        *out = &impl->IInstalledClassicAppInfo_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI info_AddRef(IInstalledClassicAppInfo *i)
{
    return InterlockedIncrement(&impl_from_info(i)->ref);
}

static ULONG WINAPI info_Release(IInstalledClassicAppInfo *i)
{
    struct installed_classic_app_info *impl = impl_from_info(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        WindowsDeleteString(impl->display_name);
        WindowsDeleteString(impl->display_version);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&classic_app_module_ref);
    }
    return ref;
}

static HRESULT WINAPI info_GetIids(IInstalledClassicAppInfo *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IInstalledClassicAppInfo };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI info_GetRCN(IInstalledClassicAppInfo *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_Management_Deployment_Preview_InstalledClassicAppInfo,
                               (UINT32)wcslen(RuntimeClass_Windows_Management_Deployment_Preview_InstalledClassicAppInfo), n);
}

static HRESULT WINAPI info_GetTL(IInstalledClassicAppInfo *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI info_get_DisplayName(IInstalledClassicAppInfo *i, HSTRING *v)
{
    if (!v) return E_INVALIDARG;
    return WindowsDuplicateString(impl_from_info(i)->display_name, v);
}

static HRESULT WINAPI info_get_DisplayVersion(IInstalledClassicAppInfo *i, HSTRING *v)
{
    if (!v) return E_INVALIDARG;
    return WindowsDuplicateString(impl_from_info(i)->display_version, v);
}

static const IInstalledClassicAppInfoVtbl info_vtbl =
{
    info_QI, info_AddRef, info_Release, info_GetIids, info_GetRCN, info_GetTL,
    info_get_DisplayName, info_get_DisplayVersion,
};

static HRESULT read_reg_hstring(HKEY hkey, const WCHAR *value_name, HSTRING *out)
{
    DWORD type = 0, cb = 0;
    WCHAR *buf;
    LONG res;

    *out = NULL;
    res = RegQueryValueExW(hkey, value_name, NULL, &type, NULL, &cb);
    if (res != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || cb == 0)
        return WindowsCreateString(L"", 0, out);

    if (!(buf = calloc(1, cb + sizeof(WCHAR)))) return E_OUTOFMEMORY;
    res = RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)buf, &cb);
    if (res != ERROR_SUCCESS)
    {
        free(buf);
        return WindowsCreateString(L"", 0, out);
    }
    buf[cb / sizeof(WCHAR)] = 0;
    res = (LONG)WindowsCreateString(buf, (UINT32)wcslen(buf), out);
    free(buf);
    return (HRESULT)res;
}

static HKEY open_uninstall_subkey(const WCHAR *app_key)
{
    static const struct
    {
        HKEY root;
        const WCHAR *prefix;
        REGSAM sam;
    } locations[] =
    {
        { HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\", KEY_READ | KEY_WOW64_64KEY },
        { HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\", KEY_READ | KEY_WOW64_32KEY },
        { HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\", KEY_READ },
    };
    size_t i, klen;

    if (!app_key || !app_key[0]) return NULL;
    klen = wcslen(app_key);

    for (i = 0; i < ARRAY_SIZE(locations); i++)
    {
        size_t plen = wcslen(locations[i].prefix);
        WCHAR *path = malloc((plen + klen + 1) * sizeof(WCHAR));
        HKEY hkey = NULL;
        LONG res;

        if (!path) continue;
        memcpy(path, locations[i].prefix, plen * sizeof(WCHAR));
        memcpy(path + plen, app_key, (klen + 1) * sizeof(WCHAR));
        res = RegOpenKeyExW(locations[i].root, path, 0, locations[i].sam, &hkey);
        free(path);
        if (res == ERROR_SUCCESS) return hkey;
    }
    return NULL;
}

/* =====================================================================
 * ClassicAppManager Statics & ActivationFactory
 * ===================================================================== */
struct classic_app_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IClassicAppManagerStatics IClassicAppManagerStatics_iface;
    LONG ref;
};

static inline struct classic_app_manager_statics *impl_from_fac(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct classic_app_manager_statics, IActivationFactory_iface);
}

static inline struct classic_app_manager_statics *impl_from_statics(IClassicAppManagerStatics *i)
{
    return CONTAINING_RECORD(i, struct classic_app_manager_statics, IClassicAppManagerStatics_iface);
}

static HRESULT WINAPI fac_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct classic_app_manager_statics *impl = impl_from_fac(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClassicAppManagerStatics))
    {
        *out = &impl->IClassicAppManagerStatics_iface; IInspectable_AddRef(*out); return S_OK;
    }
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI fac_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_fac(i)->ref); }
static ULONG WINAPI fac_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_fac(i)->ref); }
static HRESULT WINAPI fac_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IClassicAppManagerStatics };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI fac_GetRCN(IActivationFactory *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_Management_Deployment_Preview_ClassicAppManager,
                               (UINT32)wcslen(RuntimeClass_Windows_Management_Deployment_Preview_ClassicAppManager), n);
}
static HRESULT WINAPI fac_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI fac_ActivateInstance(IActivationFactory *i, IInspectable **inst) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl fac_vtbl =
{
    fac_QI, fac_AddRef, fac_Release, fac_GetIids, fac_GetRCN, fac_GetTL, fac_ActivateInstance,
};

static HRESULT WINAPI statics_QI(IClassicAppManagerStatics *i, REFIID iid, void **out) { return fac_QI(&impl_from_statics(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI statics_AddRef(IClassicAppManagerStatics *i) { return fac_AddRef(&impl_from_statics(i)->IActivationFactory_iface); }
static ULONG WINAPI statics_Release(IClassicAppManagerStatics *i) { return fac_Release(&impl_from_statics(i)->IActivationFactory_iface); }
static HRESULT WINAPI statics_GetIids(IClassicAppManagerStatics *i, ULONG *c, IID **id) { return fac_GetIids(&impl_from_statics(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI statics_GetRCN(IClassicAppManagerStatics *i, HSTRING *n) { return fac_GetRCN(&impl_from_statics(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI statics_GetTL(IClassicAppManagerStatics *i, TrustLevel *l) { return fac_GetTL(&impl_from_statics(i)->IActivationFactory_iface, l); }

static HRESULT WINAPI statics_FindInstalledApp(IClassicAppManagerStatics *i, HSTRING app_uninstall_key,
                                               IInstalledClassicAppInfo **result)
{
    const WCHAR *key_str;
    HKEY hkey;
    struct installed_classic_app_info *info;
    HRESULT hr;

    TRACE("iface %p, key %s, result %p.\n", i, debugstr_hstring(app_uninstall_key), result);
    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!app_uninstall_key || WindowsIsStringEmpty(app_uninstall_key)) return E_INVALIDARG;

    key_str = WindowsGetStringRawBuffer(app_uninstall_key, NULL);
    hkey = open_uninstall_subkey(key_str);
    if (!hkey) return S_OK;

    if (!(info = calloc(1, sizeof(*info))))
    {
        RegCloseKey(hkey);
        return E_OUTOFMEMORY;
    }
    info->IInstalledClassicAppInfo_iface.lpVtbl = &info_vtbl;
    info->ref = 1;

    hr = read_reg_hstring(hkey, L"DisplayName", &info->display_name);
    if (SUCCEEDED(hr))
        hr = read_reg_hstring(hkey, L"DisplayVersion", &info->display_version);
    RegCloseKey(hkey);

    if (FAILED(hr))
    {
        WindowsDeleteString(info->display_name);
        WindowsDeleteString(info->display_version);
        free(info);
        return hr;
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&info->IInstalledClassicAppInfo_iface, &info->ftm);
    InterlockedIncrement(&classic_app_module_ref);
    *result = &info->IInstalledClassicAppInfo_iface;
    return S_OK;
}

static const IClassicAppManagerStaticsVtbl statics_vtbl =
{
    statics_QI, statics_AddRef, statics_Release, statics_GetIids, statics_GetRCN, statics_GetTL,
    statics_FindInstalledApp,
};

static struct classic_app_manager_statics classic_app_statics =
{
    { &fac_vtbl },
    { &statics_vtbl },
    1,
};

HRESULT WINAPI DllCanUnloadNow(void)
{
    return classic_app_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;

    TRACE("class %s, factory %p.\n", debugstr_hstring(classid), factory);
    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);
    if (!wcscmp(buffer, RuntimeClass_Windows_Management_Deployment_Preview_ClassicAppManager))
        return IActivationFactory_QueryInterface(&classic_app_statics.IActivationFactory_iface,
                                                 &IID_IActivationFactory, (void **)factory);

    return CLASS_E_CLASSNOTAVAILABLE;
}
