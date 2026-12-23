/*
 * Copyright 2022-2025 Zhiyi Zhang for CodeWeavers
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

#include "initguid.h"
#include "private.h"
#include "pathcch.h"
#include "cor.h"
#include "rometadataapi.h"
#include "appmodel.h"
#define PSAPI_VERSION 2
#include "psapi.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintypes);

static const struct
{
    const WCHAR *name;
    UINT16 major;
    UINT16 minor;
}
present_contracts[] =
{
    { L"Windows.Foundation.UniversalApiContract", 19, 0 },
    { L"Windows.Foundation.FoundationContract", 4, 0 },
    { L"Windows.Networking.Connectivity.WwanContract", 2, 0 },
    { L"Windows.ApplicationModel.Calls.CallsPhoneContract", 6, 0 },
    { L"Windows.UI.ViewManagement.ViewManagementViewScalingContract", 1, 0 },
    { L"Windows.Gaming.XboxLive.StorageApiContract", 1, 0 },
    { L"Windows.Services.Store.StoreContract", 4, 0 },
    { L"Windows.System.Profile.SystemManufacturers.SystemManufacturersContract", 3, 0 },
    { L"Windows.Devices.Printers.PrintersContract", 1, 0 },
    { L"Windows.ApplicationModel.FullTrustAppContract", 2, 0 },
    { L"Windows.Management.Deployment.Preview.DeploymentPreviewContract", 1, 0 },
    { L"Windows.ApplicationModel.StartupTaskContract", 3, 0 },
    { L"Windows.ApplicationModel.SocialInfo.SocialInfoContract", 2, 0 },
    { L"Windows.Devices.Custom.CustomDeviceContract", 1, 0 },
    { L"Windows.Devices.Portable.PortableDeviceContract", 1, 0 },
    { L"Windows.Devices.Scanners.ScannerDeviceContract", 1, 0 },
    { L"Windows.Devices.SmartCards.SmartCardBackgroundTriggerContract", 3, 0 },
    { L"Windows.Devices.SmartCards.SmartCardEmulatorContract", 6, 0 },
    { L"Windows.Gaming.Preview.GamingPreviewContract", 1, 0 },
    { L"Windows.Globalization.GlobalizationJapanesePhoneticAnalyzerContract", 1, 0 },
    { L"Windows.Media.AppBroadcasting.AppBroadcastingContract", 1, 0 },
    { L"Windows.Media.AppRecording.AppRecordingContract", 1, 0 },
    { L"Windows.Media.Capture.AppBroadcastContract", 2, 0 },
    { L"Windows.Media.Capture.AppCaptureContract", 4, 0 },
    { L"Windows.Media.Capture.AppCaptureMetadataContract", 1, 0 },
    { L"Windows.Media.Capture.CameraCaptureUIContract", 1, 0 },
    { L"Windows.Media.Capture.GameBarContract", 1, 0 },
    { L"Windows.Media.Devices.CallControlContract", 1, 0 },
    { L"Windows.Media.MediaControlContract", 1, 0 },
    { L"Windows.Media.Playlists.PlaylistsContract", 1, 0 },
    { L"Windows.Media.Protection.ProtectionRenewalContract", 1, 0 },
    { L"Windows.Networking.NetworkOperators.LegacyNetworkOperatorsContract", 1, 0 },
    { L"Windows.Networking.Sockets.ControlChannelTriggerContract", 3, 0 },
    { L"Windows.Networking.Vpn.VpnContract", 5, 0 },
    { L"Windows.Perception.Automation.Core.PerceptionAutomationCoreContract", 1, 0 },
    { L"Windows.Phone.PhoneContract", 1, 0 },
    { L"Windows.Security.EnterpriseData.EnterpriseDataContract", 5, 0 },
    { L"Windows.Security.ExchangeActiveSyncProvisioning.EasContract", 1, 0 },
    { L"Windows.Services.Maps.GuidanceContract", 3, 0 },
    { L"Windows.Services.Maps.LocalSearchContract", 4, 0 },
    { L"Windows.Storage.Provider.CloudFilesContract", 7, 0 },
    { L"Windows.System.Profile.ProfileHardwareTokenContract", 1, 0 },
    { L"Windows.System.Profile.ProfileRetailInfoContract", 1, 0 },
    { L"Windows.System.Profile.ProfileSharedModeContract", 2, 0 },
    { L"Windows.System.SystemManagementContract", 7, 0 },
    { L"Windows.System.UserProfile.UserProfileContract", 2, 0 },
    { L"Windows.System.UserProfile.UserProfileLockScreenContract", 1, 0 },
    { L"Windows.UI.Core.AnimationMetrics.AnimationMetricsContract", 1, 0 },
    { L"Windows.UI.Core.CoreWindowDialogsContract", 1, 0 },
    { L"Windows.UI.WebUI.Core.WebUICommandBarContract", 1, 0 },
    { L"Windows.UI.Xaml.Hosting.HostingContract", 5, 0 },
    { L"Windows.Web.Http.Diagnostics.HttpDiagnosticsContract", 2, 0 },
};

typedef HRESULT (WINAPI *pfn_MetaDataGetDispenser)(REFCLSID, REFIID, void **);
typedef LONG (WINAPI *pfn_GetCurrentPackageInfo)(const UINT32, UINT32 *, BYTE *, UINT32 *);

#ifndef ofReadOnly
#define ofReadOnly 0x00000010
#endif

#ifndef PACKAGE_FILTER_HEAD
#define PACKAGE_FILTER_HEAD     0x00000010
#define PACKAGE_FILTER_DIRECT   0x00000020
#define PACKAGE_FILTER_RESOURCE 0x00000040
#define PACKAGE_FILTER_BUNDLE   0x00000080
#define PACKAGE_FILTER_OPTIONAL 0x00020000
#endif

struct winrt_package_info
{
    UINT32 reserved;
    UINT32 flags;
    WCHAR *path;
    WCHAR *package_full_name;
    WCHAR *package_family_name;
    PACKAGE_ID package_id;
};

static HMODULE rometadata_module;

static HRESULT get_default_metadata_dispenser(IMetaDataDispenserEx **out)
{
    pfn_MetaDataGetDispenser pMetaDataGetDispenser;
    HMODULE mod;

    *out = NULL;
    mod = (HMODULE)InterlockedCompareExchangePointer((void *volatile *)&rometadata_module, NULL, NULL);
    if (!mod)
    {
        mod = LoadLibraryW(L"rometadata.dll");
        if (!mod) return HRESULT_FROM_WIN32(GetLastError());
        if (InterlockedCompareExchangePointer((void *volatile *)&rometadata_module, mod, NULL))
            FreeLibrary(mod);
        mod = (HMODULE)InterlockedCompareExchangePointer((void *volatile *)&rometadata_module, NULL, NULL);
    }

    pMetaDataGetDispenser = (pfn_MetaDataGetDispenser)GetProcAddress(mod, "MetaDataGetDispenser");
    if (!pMetaDataGetDispenser)
        return HRESULT_FROM_WIN32(GetLastError());

    return pMetaDataGetDispenser(&CLSID_CorMetaDataDispenser, &IID_IMetaDataDispenserEx, (void **)out);
}

static BOOL is_valid_winrt_ident_char(WCHAR ch)
{
    return (ch >= 'a' && ch <= 'z')
        || (ch >= 'A' && ch <= 'Z')
        || (ch >= '0' && ch <= '9')
        || ch == '_' || ch == '`';
}

static BOOL validate_winrt_type_name(const WCHAR *name, UINT32 len)
{
    BOOL has_dot = FALSE, prev_dot = TRUE;
    UINT32 i;

    if (!name || !len) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR ch = name[i];
        if (ch == '.')
        {
            if (prev_dot) return FALSE;
            has_dot = TRUE;
            prev_dot = TRUE;
        }
        else if (is_valid_winrt_ident_char(ch))
        {
            prev_dot = FALSE;
        }
        else
        {
            return FALSE;
        }
    }
    return has_dot && !prev_dot;
}

static BOOL validate_winrt_namespace_name(const WCHAR *name, UINT32 len)
{
    BOOL prev_dot = TRUE;
    UINT32 i;

    if (!name || !len) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR ch = name[i];
        if (ch == '.')
        {
            if (prev_dot) return FALSE;
            prev_dot = TRUE;
        }
        else if (is_valid_winrt_ident_char(ch))
        {
            prev_dot = FALSE;
        }
        else
        {
            return FALSE;
        }
    }
    return !prev_dot;
}

static HRESULT get_windows_metadata_dir(WCHAR *dir, size_t dir_len)
{
    WCHAR system_path[MAX_PATH];
    BOOL is_wow64 = FALSE;
    HRESULT hr;

    if (!IsWow64Process(GetCurrentProcess(), &is_wow64))
        return HRESULT_FROM_WIN32(GetLastError());

    if (is_wow64)
    {
        WCHAR windows_path[MAX_PATH];
        GetWindowsDirectoryW(windows_path, ARRAY_SIZE(windows_path));
        if (FAILED(hr = PathCchCombine(system_path, ARRAY_SIZE(system_path), windows_path, L"Sysnative")))
            return hr;
        if (FAILED(hr = PathCchCombine(dir, dir_len, system_path, L"WinMetaData")))
            return hr;
        if (GetFileAttributesW(dir) != INVALID_FILE_ATTRIBUTES)
            return S_OK;
    }

    GetSystemDirectoryW(system_path, ARRAY_SIZE(system_path));
    return PathCchCombine(dir, dir_len, system_path, L"WinMetaData");
}

static BOOL scope_has_namespace(IMetaDataImport *import, const WCHAR *ns_name, UINT32 ns_len)
{
    HCORENUM henum = NULL;
    mdTypeDef tds[32];
    ULONG count = 0, i;
    BOOL found = FALSE;

    while (!found && SUCCEEDED(IMetaDataImport_EnumTypeDefs(import, &henum, tds, ARRAY_SIZE(tds), &count)) && count)
    {
        for (i = 0; i < count; i++)
        {
            WCHAR tname[512];
            ULONG tlen = 0;
            if (SUCCEEDED(IMetaDataImport_GetTypeDefProps(import, tds[i], tname, ARRAY_SIZE(tname), &tlen, NULL, NULL)))
            {
                if (tlen > ns_len + 1 && !wcsncmp(tname, ns_name, ns_len) && tname[ns_len] == '.')
                {
                    found = TRUE;
                    break;
                }
            }
        }
    }
    if (henum) IMetaDataImport_CloseEnum(import, henum);
    return found;
}

static HRESULT probe_winmd_dir(const WCHAR *dir, const WCHAR *type_name, UINT32 type_len,
        IMetaDataDispenserEx *dispenser, BOOL require_import2,
        HSTRING *path_out, IMetaDataImport **import_out, mdTypeDef *td_out, BOOL *is_namespace)
{
    WCHAR candidate[MAX_PATH], filename[MAX_PATH];
    const WCHAR *dot;
    HRESULT hr;

    /* Check if <type_name>.winmd exists directly — if so, type_name is a namespace */
    if (type_len + 6 < ARRAY_SIZE(filename))
    {
        memcpy(filename, type_name, type_len * sizeof(WCHAR));
        wcscpy(filename + type_len, L".winmd");
        if (SUCCEEDED(PathCchCombine(candidate, ARRAY_SIZE(candidate), dir, filename)) &&
            GetFileAttributesW(candidate) != INVALID_FILE_ATTRIBUTES)
        {
            *is_namespace = TRUE;
        }
    }

    /* Try progressive prefixes from longest to shortest */
    dot = type_name + type_len;
    while (dot > type_name)
    {
        UINT32 prefix_len;
        IUnknown *unk = NULL;
        IMetaDataImport *import = NULL;
        mdTypeDef td = mdTypeDefNil;

        do { dot--; } while (dot > type_name && *dot != '.');
        if (dot == type_name) break;

        prefix_len = (UINT32)(dot - type_name);
        if (prefix_len + 6 >= ARRAY_SIZE(filename))
            continue;

        memcpy(filename, type_name, prefix_len * sizeof(WCHAR));
        wcscpy(filename + prefix_len, L".winmd");

        if (FAILED(PathCchCombine(candidate, ARRAY_SIZE(candidate), dir, filename)))
            continue;
        if (GetFileAttributesW(candidate) == INVALID_FILE_ATTRIBUTES)
            continue;

        hr = IMetaDataDispenserEx_OpenScope(dispenser, candidate, ofReadOnly,
                require_import2 ? &IID_IMetaDataImport2 : &IID_IMetaDataImport, &unk);
        if (FAILED(hr) && require_import2 && !import_out)
            hr = IMetaDataDispenserEx_OpenScope(dispenser, candidate, ofReadOnly, &IID_IMetaDataImport, &unk);
        if (FAILED(hr) || !unk)
            continue;

        import = (IMetaDataImport *)unk;
        hr = IMetaDataImport_FindTypeDefByName(import, type_name, mdTokenNil, &td);
        if (SUCCEEDED(hr) && td != mdTypeDefNil)
        {
            if (path_out)
            {
                hr = WindowsCreateString(candidate, wcslen(candidate), path_out);
                if (FAILED(hr))
                {
                    IMetaDataImport_Release(import);
                    return hr;
                }
            }
            if (import_out)
                *import_out = import;
            else
                IMetaDataImport_Release(import);
            if (td_out)
                *td_out = td;
            return S_OK;
        }

        if (scope_has_namespace(import, type_name, type_len))
            *is_namespace = TRUE;

        IMetaDataImport_Release(import);
    }

    return RO_E_METADATA_NAME_NOT_FOUND;
}

static HRESULT ro_get_metadata_file_internal(const WCHAR *nameW, UINT32 name_len,
        IMetaDataDispenserEx *meta_data_dispenser, BOOL require_import2,
        HSTRING *meta_data_file_path, IMetaDataImport **meta_data_import, mdTypeDef *type_def_token)
{
    IMetaDataDispenserEx *dispenser = meta_data_dispenser;
    BOOL own_dispenser = FALSE, is_namespace = FALSE;
    HRESULT hr;

    if (!dispenser)
    {
        if (FAILED(hr = get_default_metadata_dispenser(&dispenser)))
            return hr;
        own_dispenser = TRUE;
    }

    if (name_len > 8 && !wcsnicmp(nameW, L"Windows.", 8))
    {
        WCHAR dir[MAX_PATH];
        if (SUCCEEDED(hr = get_windows_metadata_dir(dir, ARRAY_SIZE(dir))))
            hr = probe_winmd_dir(dir, nameW, name_len, dispenser, require_import2,
                    meta_data_file_path, meta_data_import, type_def_token, &is_namespace);
    }
    else
    {
        HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
        pfn_GetCurrentPackageInfo pGetCurrentPackageInfo =
            kb ? (pfn_GetCurrentPackageInfo)GetProcAddress(kb, "GetCurrentPackageInfo") : NULL;
        BOOL packaged = FALSE;

        hr = RO_E_METADATA_NAME_NOT_FOUND;

        if (pGetCurrentPackageInfo)
        {
            UINT32 flags = PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT | PACKAGE_FILTER_OPTIONAL
                         | PACKAGE_FILTER_RESOURCE | PACKAGE_FILTER_BUNDLE;
            UINT32 buf_len = 0, pkg_count = 0;
            LONG err = pGetCurrentPackageInfo(flags, &buf_len, NULL, &pkg_count);
            if (err == ERROR_INSUFFICIENT_BUFFER && buf_len)
            {
                BYTE *buf = malloc(buf_len);
                packaged = TRUE;
                if (buf)
                {
                    if (pGetCurrentPackageInfo(flags, &buf_len, buf, &pkg_count) == ERROR_SUCCESS)
                    {
                        const struct winrt_package_info *pkgs = (const struct winrt_package_info *)buf;
                        UINT32 max_pkgs = buf_len / sizeof(*pkgs);
                        UINT32 i;
                        if (pkg_count > max_pkgs) pkg_count = max_pkgs;
                        for (i = 0; i < pkg_count; i++)
                        {
                            WCHAR sub[MAX_PATH];
                            if (!pkgs[i].path || !pkgs[i].path[0]) continue;
                            hr = probe_winmd_dir(pkgs[i].path, nameW, name_len, dispenser, require_import2,
                                    meta_data_file_path, meta_data_import, type_def_token, &is_namespace);
                            if (SUCCEEDED(hr)) break;
                            if (SUCCEEDED(PathCchCombine(sub, ARRAY_SIZE(sub), pkgs[i].path, L"WinMetadata")))
                            {
                                hr = probe_winmd_dir(sub, nameW, name_len, dispenser, require_import2,
                                        meta_data_file_path, meta_data_import, type_def_token, &is_namespace);
                                if (SUCCEEDED(hr)) break;
                            }
                        }
                    }
                    free(buf);
                }
            }
        }

        if (FAILED(hr) && !packaged)
        {
            WCHAR exe_dir[MAX_PATH], *slash;
            if (GetModuleFileNameW(NULL, exe_dir, ARRAY_SIZE(exe_dir)))
            {
                slash = wcsrchr(exe_dir, '\\');
                if (slash)
                {
                    *slash = 0;
                    hr = probe_winmd_dir(exe_dir, nameW, name_len, dispenser, require_import2,
                            meta_data_file_path, meta_data_import, type_def_token, &is_namespace);
                }
            }
            if (FAILED(hr))
                hr = is_namespace ? RO_E_METADATA_NAME_IS_NAMESPACE
                                  : HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE);
        }
    }

    if (own_dispenser)
        IMetaDataDispenserEx_Release(dispenser);

    if (hr == RO_E_METADATA_NAME_NOT_FOUND && is_namespace)
        hr = RO_E_METADATA_NAME_IS_NAMESPACE;

    return hr;
}

HRESULT WINAPI RoGetMetaDataFile(const HSTRING name, IMetaDataDispenserEx *meta_data_dispenser,
        HSTRING *meta_data_file_path, IMetaDataImport2 **meta_data_import, mdTypeDef *type_def_token)
{
    const WCHAR *nameW;
    UINT32 name_len = 0;
    BOOL has_null = FALSE;

    TRACE("name %s, dispenser %p, path %p, import %p, token %p.\n",
            debugstr_hstring(name), meta_data_dispenser, meta_data_file_path,
            meta_data_import, type_def_token);

    if (meta_data_file_path) *meta_data_file_path = NULL;
    if (meta_data_import) *meta_data_import = NULL;
    if (type_def_token) *type_def_token = mdTypeDefNil;

    if (!!meta_data_import != !!type_def_token)
        return E_INVALIDARG;
    if (WindowsIsStringEmpty(name))
        return E_INVALIDARG;
    WindowsStringHasEmbeddedNull(name, &has_null);
    if (has_null)
        return E_INVALIDARG;

    nameW = WindowsGetStringRawBuffer(name, &name_len);
    if (!validate_winrt_type_name(nameW, name_len))
        return E_INVALIDARG;

    return ro_get_metadata_file_internal(nameW, name_len, meta_data_dispenser,
            meta_data_import != NULL, meta_data_file_path,
            (IMetaDataImport **)meta_data_import, type_def_token);
}

static BOOL lookup_builtin_contract(const WCHAR *name, UINT16 *act_major, UINT16 *act_minor)
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(present_contracts); ++i)
    {
        if (!wcsicmp(name, present_contracts[i].name))
        {
            *act_major = present_contracts[i].major;
            *act_minor = present_contracts[i].minor;
            return TRUE;
        }
    }
    return FALSE;
}

HRESULT WINAPI RoIsApiContractPresent(const WCHAR *name, UINT16 major, UINT16 minor, BOOL *present)
{
    IMetaDataImport *import = NULL;
    mdTypeDef td = mdTypeDefNil;
    UINT16 act_major = 0, act_minor = 0;

    TRACE("name %s, major %u, minor %u, present %p.\n", debugstr_w(name), major, minor, present);

    if (!present)
        return E_INVALIDARG;
    *present = FALSE;
    if (!name || !name[0])
        return E_INVALIDARG;

    if (lookup_builtin_contract(name, &act_major, &act_minor))
    {
        *present = (major < act_major) || (major == act_major && minor <= act_minor);
        return S_OK;
    }

    if (validate_winrt_type_name(name, wcslen(name)) &&
        SUCCEEDED(ro_get_metadata_file_internal(name, wcslen(name), NULL, FALSE, NULL, &import, &td)))
    {
        const BYTE *blob = NULL;
        ULONG blob_len = 0;

        if (IMetaDataImport_GetCustomAttributeByName(import, td,
                L"Windows.Foundation.Metadata.ApiContractAttribute", &blob, &blob_len) == S_OK)
        {
            blob = NULL;
            blob_len = 0;
            if (IMetaDataImport_GetCustomAttributeByName(import, td,
                    L"Windows.Foundation.Metadata.ContractVersionAttribute", &blob, &blob_len) == S_OK &&
                blob && blob_len >= 6 && blob[0] == 0x01 && blob[1] == 0x00)
            {
                UINT32 packed = (UINT32)blob[2] | ((UINT32)blob[3] << 8)
                              | ((UINT32)blob[4] << 16) | ((UINT32)blob[5] << 24);
                act_major = (UINT16)(packed >> 16);
                act_minor = (UINT16)(packed & 0xffffu);
                *present = (major < act_major) || (major == act_major && minor <= act_minor);
            }
        }
        IMetaDataImport_Release(import);
    }

    return S_OK;
}

HRESULT WINAPI RoIsApiContractMajorVersionPresent(const WCHAR *name, UINT16 major, BOOL *result)
{
    TRACE("name %s, major %u, result %p.\n", debugstr_w(name), major, result);
    return RoIsApiContractPresent(name, major, 0, result);
}

/* Built-in WinRT metadata fallback tables for standard types not always shipped as .winmd in Wine */
static const WCHAR *const builtin_winrt_types[] =
{
    L"Windows.Foundation.AsyncStatus",
    L"Windows.Foundation.Deferral",
    L"Windows.Foundation.IDeferral",
    L"Windows.Foundation.IMemoryBuffer",
    L"Windows.Foundation.IMemoryBufferReference",
    L"Windows.Foundation.IPropertyValue",
    L"Windows.Foundation.IStringable",
    L"Windows.Foundation.IUriEscapeStatics",
    L"Windows.Foundation.IUriRuntimeClass",
    L"Windows.Foundation.IUriRuntimeClassWithAbsoluteCanonicalUri",
    L"Windows.Foundation.IWwwFormUrlDecoderEntry",
    L"Windows.Foundation.IWwwFormUrlDecoderRuntimeClass",
    L"Windows.Foundation.MemoryBuffer",
    L"Windows.Foundation.PropertyType",
    L"Windows.Foundation.PropertyValue",
    L"Windows.Foundation.Uri",
    L"Windows.Foundation.WwwFormUrlDecoder",
    L"Windows.Foundation.Collections.IPropertySet",
    L"Windows.Foundation.Collections.PropertySet",
    L"Windows.Foundation.Collections.StringMap",
    L"Windows.Foundation.Collections.ValueSet",
    L"Windows.Foundation.Metadata.ApiInformation",
    L"Windows.Foundation.Metadata.GCPressureAmount",
    L"Windows.Foundation.Metadata.IApiInformationStatics",
    L"Windows.Devices.Enumeration.DeviceWatcher",
    L"Windows.Devices.Enumeration.DeviceWatcherStatus",
    L"Windows.Devices.Enumeration.IDeviceWatcher",
    L"Windows.Gaming.Input.ForceFeedback.ForceFeedbackEffectState",
    L"Windows.Gaming.Input.ForceFeedback.IForceFeedbackEffect",
    L"Windows.Storage.ApplicationData",
    L"Windows.Storage.ApplicationDataContainer",
    L"Windows.Storage.StorageFile",
    L"Windows.Storage.StorageFolder",
    L"Windows.Storage.Streams.Buffer",
    L"Windows.Storage.Streams.ByteOrder",
    L"Windows.Storage.Streams.DataReader",
    L"Windows.Storage.Streams.DataWriter",
    L"Windows.Storage.Streams.IBuffer",
    L"Windows.Storage.Streams.IDataReader",
    L"Windows.Storage.Streams.IDataWriter",
    L"Windows.Storage.Streams.IInputStream",
    L"Windows.Storage.Streams.IOutputStream",
    L"Windows.Storage.Streams.IRandomAccessStream",
    L"Windows.Storage.Streams.InMemoryRandomAccessStream",
    L"Windows.Storage.Streams.InputStreamOptions",
    L"Windows.Storage.Streams.RandomAccessStream",
    L"Windows.Storage.Streams.UnicodeEncoding",
    L"Windows.ApplicationModel.Package",
    L"Windows.ApplicationModel.PackageId",
    L"Windows.ApplicationModel.DesignMode",
    L"Windows.ApplicationModel.Core.CoreApplication",
    L"Windows.ApplicationModel.Core.CoreApplicationView",
    L"Windows.System.DispatcherQueue",
    L"Windows.System.DispatcherQueueController",
    L"Windows.System.DispatcherQueueTimer",
    L"Windows.UI.Core.CoreDispatcher",
    L"Windows.UI.Core.CoreWindow",
    L"Windows.UI.Core.ICoreWindow",
    L"Windows.UI.ViewManagement.ApplicationView",
    L"Windows.UI.ViewManagement.UISettings",
    L"Windows.Graphics.Display.DisplayInformation",
    L"Windows.Globalization.Language",
    L"Windows.Globalization.ApplicationLanguages",
};

static const struct
{
    const WCHAR *type_name;
    const WCHAR *method_name;
    UINT32 arity;
}
builtin_winrt_methods[] =
{
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsTypePresent", 1 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsMethodPresent", 2 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsMethodPresent", 3 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsEventPresent", 2 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsPropertyPresent", 2 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsReadOnlyPropertyPresent", 2 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsWriteablePropertyPresent", 2 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsEnumNamedValuePresent", 2 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsApiContractPresent", 2 },
    { L"Windows.Foundation.Metadata.IApiInformationStatics", L"IsApiContractPresent", 3 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsTypePresent", 1 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsMethodPresent", 2 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsMethodPresent", 3 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsEventPresent", 2 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsPropertyPresent", 2 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsReadOnlyPropertyPresent", 2 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsWriteablePropertyPresent", 2 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsEnumNamedValuePresent", 2 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsApiContractPresent", 2 },
    { L"Windows.Foundation.Metadata.ApiInformation", L"IsApiContractPresent", 3 },
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"Start", 0 },
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"Stop", 0 },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"Start", 0 },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"Stop", 0 },
    { L"Windows.Gaming.Input.ForceFeedback.IForceFeedbackEffect", L"Start", 0 },
    { L"Windows.Gaming.Input.ForceFeedback.IForceFeedbackEffect", L"Stop", 0 },
    { L"Windows.Foundation.Uri", L"Equals", 1 },
    { L"Windows.Foundation.Uri", L"CombineUri", 1 },
    { L"Windows.Foundation.Uri", L"EscapeComponent", 1 },
    { L"Windows.Foundation.Uri", L"UnescapeComponent", 1 },
    { L"Windows.Foundation.MemoryBuffer", L"CreateReference", 0 },
    { L"Windows.Foundation.Deferral", L"Complete", 0 },
    { L"Windows.Storage.Streams.Buffer", L"CreateCopyFromMemoryBuffer", 1 },
    { L"Windows.Storage.Streams.Buffer", L"CreateMemoryBufferOverIBuffer", 1 },
    { L"Windows.Storage.Streams.DataReader", L"FromBuffer", 1 },
    { L"Windows.Storage.Streams.DataReader", L"LoadAsync", 1 },
    { L"Windows.Storage.Streams.DataReader", L"ReadByte", 0 },
    { L"Windows.Storage.Streams.DataReader", L"ReadString", 1 },
    { L"Windows.Storage.Streams.DataWriter", L"StoreAsync", 0 },
    { L"Windows.Storage.Streams.DataWriter", L"FlushAsync", 0 },
    { L"Windows.Storage.Streams.DataWriter", L"WriteString", 1 },
    { L"Windows.System.DispatcherQueue", L"GetForCurrentThread", 0 },
    { L"Windows.System.DispatcherQueue", L"TryEnqueue", 1 },
    { L"Windows.System.DispatcherQueue", L"TryEnqueue", 2 },
    { L"Windows.System.DispatcherQueue", L"CreateTimer", 0 },
    { L"Windows.UI.Core.CoreWindow", L"GetForCurrentThread", 0 },
    { L"Windows.UI.Core.CoreWindow", L"Activate", 0 },
    { L"Windows.UI.Core.CoreWindow", L"Close", 0 },
};

static const struct
{
    const WCHAR *type_name;
    const WCHAR *event_name;
}
builtin_winrt_events[] =
{
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"Added" },
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"Updated" },
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"Removed" },
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"EnumerationCompleted" },
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"Stopped" },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"Added" },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"Updated" },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"Removed" },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"EnumerationCompleted" },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"Stopped" },
    { L"Windows.Foundation.IMemoryBufferReference", L"Closed" },
    { L"Windows.UI.Core.ICoreWindow", L"Activated" },
    { L"Windows.UI.Core.ICoreWindow", L"Closed" },
    { L"Windows.UI.Core.ICoreWindow", L"SizeChanged" },
    { L"Windows.UI.Core.CoreWindow", L"Activated" },
    { L"Windows.UI.Core.CoreWindow", L"Closed" },
    { L"Windows.UI.Core.CoreWindow", L"SizeChanged" },
};

static const struct
{
    const WCHAR *type_name;
    const WCHAR *prop_name;
    BOOL has_get;
    BOOL has_put;
}
builtin_winrt_properties[] =
{
    { L"Windows.Devices.Enumeration.IDeviceWatcher", L"Status", TRUE, FALSE },
    { L"Windows.Devices.Enumeration.DeviceWatcher", L"Status", TRUE, FALSE },
    { L"Windows.Gaming.Input.ForceFeedback.IForceFeedbackEffect", L"Gain", TRUE, TRUE },
    { L"Windows.Gaming.Input.ForceFeedback.IForceFeedbackEffect", L"State", TRUE, FALSE },
    { L"Windows.Foundation.IMemoryBufferReference", L"Capacity", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"AbsoluteUri", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"AbsoluteCanonicalUri", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"DisplayUri", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"DisplayIri", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Domain", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Extension", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Fragment", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Host", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Password", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Path", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Port", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Query", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"QueryParsed", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"RawUri", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"SchemeName", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"Suspicious", TRUE, FALSE },
    { L"Windows.Foundation.Uri", L"UserName", TRUE, FALSE },
    { L"Windows.Storage.Streams.Buffer", L"Capacity", TRUE, FALSE },
    { L"Windows.Storage.Streams.Buffer", L"Length", TRUE, TRUE },
    { L"Windows.Storage.Streams.IBuffer", L"Capacity", TRUE, FALSE },
    { L"Windows.Storage.Streams.IBuffer", L"Length", TRUE, TRUE },
    { L"Windows.Storage.Streams.DataReader", L"UnconsumedBufferLength", TRUE, FALSE },
    { L"Windows.Storage.Streams.DataReader", L"UnicodeEncoding", TRUE, TRUE },
    { L"Windows.Storage.Streams.DataReader", L"ByteOrder", TRUE, TRUE },
    { L"Windows.Storage.Streams.DataReader", L"InputStreamOptions", TRUE, TRUE },
    { L"Windows.Storage.Streams.DataWriter", L"UnstoredBufferLength", TRUE, FALSE },
    { L"Windows.Storage.Streams.DataWriter", L"UnicodeEncoding", TRUE, TRUE },
    { L"Windows.Storage.Streams.DataWriter", L"ByteOrder", TRUE, TRUE },
    { L"Windows.System.DispatcherQueue", L"HasThreadAccess", TRUE, FALSE },
};

static const struct
{
    const WCHAR *enum_type;
    const WCHAR *value_name;
}
builtin_winrt_enum_values[] =
{
    { L"Windows.Foundation.Metadata.GCPressureAmount", L"Low" },
    { L"Windows.Foundation.Metadata.GCPressureAmount", L"Medium" },
    { L"Windows.Foundation.Metadata.GCPressureAmount", L"High" },
    { L"Windows.Storage.Streams.ByteOrder", L"LittleEndian" },
    { L"Windows.Storage.Streams.ByteOrder", L"BigEndian" },
    { L"Windows.Storage.Streams.UnicodeEncoding", L"Utf8" },
    { L"Windows.Storage.Streams.UnicodeEncoding", L"Utf16LE" },
    { L"Windows.Storage.Streams.UnicodeEncoding", L"Utf16BE" },
    { L"Windows.Storage.Streams.InputStreamOptions", L"None" },
    { L"Windows.Storage.Streams.InputStreamOptions", L"Partial" },
    { L"Windows.Storage.Streams.InputStreamOptions", L"ReadAhead" },
    { L"Windows.Foundation.AsyncStatus", L"Started" },
    { L"Windows.Foundation.AsyncStatus", L"Completed" },
    { L"Windows.Foundation.AsyncStatus", L"Canceled" },
    { L"Windows.Foundation.AsyncStatus", L"Error" },
    { L"Windows.Foundation.PropertyType", L"Empty" },
    { L"Windows.Foundation.PropertyType", L"UInt8" },
    { L"Windows.Foundation.PropertyType", L"Int16" },
    { L"Windows.Foundation.PropertyType", L"UInt16" },
    { L"Windows.Foundation.PropertyType", L"Int32" },
    { L"Windows.Foundation.PropertyType", L"UInt32" },
    { L"Windows.Foundation.PropertyType", L"Int64" },
    { L"Windows.Foundation.PropertyType", L"UInt64" },
    { L"Windows.Foundation.PropertyType", L"Single" },
    { L"Windows.Foundation.PropertyType", L"Double" },
    { L"Windows.Foundation.PropertyType", L"Char16" },
    { L"Windows.Foundation.PropertyType", L"Boolean" },
    { L"Windows.Foundation.PropertyType", L"String" },
    { L"Windows.Foundation.PropertyType", L"Inspectable" },
    { L"Windows.Foundation.PropertyType", L"DateTime" },
    { L"Windows.Foundation.PropertyType", L"TimeSpan" },
    { L"Windows.Foundation.PropertyType", L"Guid" },
    { L"Windows.Foundation.PropertyType", L"Point" },
    { L"Windows.Foundation.PropertyType", L"Size" },
    { L"Windows.Foundation.PropertyType", L"Rect" },
    { L"Windows.Foundation.PropertyType", L"OtherType" },
};

static BOOL decode_compressed_uint(const BYTE *sig, ULONG len, ULONG *pos, ULONG *val)
{
    BYTE b0;
    if (*pos >= len) return FALSE;
    b0 = sig[(*pos)++];
    if ((b0 & 0x80) == 0)
    {
        *val = b0;
        return TRUE;
    }
    if ((b0 & 0xc0) == 0x80)
    {
        if (*pos >= len) return FALSE;
        *val = ((ULONG)(b0 & 0x3f) << 8) | sig[(*pos)++];
        return TRUE;
    }
    if ((b0 & 0xe0) == 0xc0)
    {
        if (*pos + 3 > len) return FALSE;
        *val = ((ULONG)(b0 & 0x1f) << 24)
             | ((ULONG)sig[*pos] << 16)
             | ((ULONG)sig[*pos + 1] << 8)
             | sig[*pos + 2];
        *pos += 3;
        return TRUE;
    }
    return FALSE;
}

static BOOL get_method_sig_param_count(const COR_SIGNATURE *sig, ULONG sig_len, ULONG *param_count)
{
    ULONG pos = 0, dummy;
    BYTE callconv;

    if (!sig || !sig_len) return FALSE;
    callconv = sig[pos++];
    if (callconv & 0x10 /* IMAGE_CEE_CS_CALLCONV_GENERIC */)
    {
        if (!decode_compressed_uint(sig, sig_len, &pos, &dummy))
            return FALSE;
    }
    return decode_compressed_uint(sig, sig_len, &pos, param_count);
}

static BOOL meta_typedef_has_method(IMetaDataImport *import, mdTypeDef td,
        const WCHAR *method_name, BOOL check_arity, UINT32 arity, unsigned int depth)
{
    HCORENUM henum = NULL;
    mdMethodDef methods[32];
    ULONG count = 0, i;
    BOOL found = FALSE;

    if (depth > 4) return FALSE;

    while (!found && SUCCEEDED(IMetaDataImport_EnumMethodsWithName(import, &henum, td,
            method_name, methods, ARRAY_SIZE(methods), &count)) && count)
    {
        if (!check_arity)
        {
            found = TRUE;
            break;
        }
        for (i = 0; i < count; i++)
        {
            const COR_SIGNATURE *sig = NULL;
            ULONG sig_len = 0, pcount = 0;
            if (SUCCEEDED(IMetaDataImport_GetMethodProps(import, methods[i], NULL, NULL, 0, NULL,
                    NULL, &sig, &sig_len, NULL, NULL)) &&
                get_method_sig_param_count(sig, sig_len, &pcount) &&
                pcount == arity)
            {
                found = TRUE;
                break;
            }
        }
    }
    if (henum) IMetaDataImport_CloseEnum(import, henum);
    if (found) return TRUE;

    /* Also inspect implemented interfaces */
    henum = NULL;
    while (!found)
    {
        mdInterfaceImpl impls[16];
        if (FAILED(IMetaDataImport_EnumInterfaceImpls(import, &henum, td, impls, ARRAY_SIZE(impls), &count)) || !count)
            break;
        for (i = 0; i < count && !found; i++)
        {
            mdToken iface_tok = mdTokenNil;
            if (FAILED(IMetaDataImport_GetInterfaceImplProps(import, impls[i], NULL, &iface_tok)))
                continue;
            if (TypeFromToken(iface_tok) == mdtTypeDef)
            {
                found = meta_typedef_has_method(import, iface_tok, method_name, check_arity, arity, depth + 1);
            }
            else if (TypeFromToken(iface_tok) == mdtTypeRef)
            {
                WCHAR ref_name[512];
                ULONG ref_len = 0;
                if (SUCCEEDED(IMetaDataImport_GetTypeRefProps(import, iface_tok, NULL, ref_name,
                        ARRAY_SIZE(ref_name), &ref_len)) && ref_len > 1 && ref_len <= ARRAY_SIZE(ref_name))
                {
                    IMetaDataImport *ref_import = NULL;
                    mdTypeDef ref_td = mdTypeDefNil;
                    if (SUCCEEDED(ro_get_metadata_file_internal(ref_name, ref_len - 1, NULL, FALSE,
                            NULL, &ref_import, &ref_td)))
                    {
                        found = meta_typedef_has_method(ref_import, ref_td, method_name, check_arity, arity, depth + 1);
                        IMetaDataImport_Release(ref_import);
                    }
                }
            }
        }
    }
    if (henum) IMetaDataImport_CloseEnum(import, henum);
    if (found) return TRUE;

    /* Also inspect StaticAttribute interfaces on runtime classes */
    henum = NULL;
    while (!found)
    {
        mdCustomAttribute attrs[16];
        if (FAILED(IMetaDataImport_EnumCustomAttributes(import, &henum, td, mdTokenNil,
                attrs, ARRAY_SIZE(attrs), &count)) || !count)
            break;
        for (i = 0; i < count && !found; i++)
        {
            mdToken attr_type = mdTokenNil, parent_tok = mdTokenNil;
            const BYTE *blob = NULL;
            ULONG blob_len = 0, pos = 2, str_len = 0, type_len = 0;
            WCHAR type_name[512], static_name[512];
            int wlen;

            if (FAILED(IMetaDataImport_GetCustomAttributeProps(import, attrs[i], NULL, &attr_type, &blob, &blob_len)))
                continue;
            if (!blob || blob_len < 4 || blob[0] != 0x01 || blob[1] != 0x00)
                continue;

            if (TypeFromToken(attr_type) == mdtMemberRef)
            {
                if (FAILED(IMetaDataImport_GetMemberRefProps(import, attr_type, &parent_tok, NULL, 0, NULL, NULL, NULL)))
                    continue;
            }
            else if (TypeFromToken(attr_type) == mdtMethodDef)
            {
                if (FAILED(IMetaDataImport_GetMethodProps(import, attr_type, &parent_tok, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL)))
                    continue;
            }
            else
                continue;

            if (TypeFromToken(parent_tok) == mdtTypeRef)
            {
                if (FAILED(IMetaDataImport_GetTypeRefProps(import, parent_tok, NULL, type_name,
                        ARRAY_SIZE(type_name), &type_len)) || type_len <= 1 || type_len > ARRAY_SIZE(type_name))
                    continue;
            }
            else if (TypeFromToken(parent_tok) == mdtTypeDef)
            {
                if (FAILED(IMetaDataImport_GetTypeDefProps(import, parent_tok, type_name,
                        ARRAY_SIZE(type_name), &type_len, NULL, NULL)) || type_len <= 1 || type_len > ARRAY_SIZE(type_name))
                    continue;
            }
            else
                continue;

            if (wcscmp(type_name, L"Windows.Foundation.Metadata.StaticAttribute"))
                continue;

            if (!decode_compressed_uint(blob, blob_len, &pos, &str_len) ||
                !str_len || str_len > blob_len - pos)
                continue;

            wlen = MultiByteToWideChar(CP_UTF8, 0, (const char *)(blob + pos), (int)str_len,
                                       static_name, ARRAY_SIZE(static_name) - 1);
            if (wlen <= 0) continue;
            static_name[wlen] = 0;

            {
                mdTypeDef static_td = mdTypeDefNil;
                if (SUCCEEDED(IMetaDataImport_FindTypeDefByName(import, static_name, mdTokenNil, &static_td)))
                {
                    found = meta_typedef_has_method(import, static_td, method_name, check_arity, arity, depth + 1);
                }
                else
                {
                    IMetaDataImport *ref_import = NULL;
                    if (SUCCEEDED(ro_get_metadata_file_internal(static_name, (UINT32)wlen, NULL, FALSE,
                            NULL, &ref_import, &static_td)))
                    {
                        found = meta_typedef_has_method(ref_import, static_td, method_name, check_arity, arity, depth + 1);
                        IMetaDataImport_Release(ref_import);
                    }
                }
            }
        }
    }
    if (henum) IMetaDataImport_CloseEnum(import, henum);
    return found;
}

static BOOL check_type_present_registry(const WCHAR *type_name)
{
    WCHAR key_path[512];
    HKEY hkey;

    if (wcslen(type_name) + 64 >= ARRAY_SIZE(key_path))
        return FALSE;
    wcscpy(key_path, L"Software\\Microsoft\\WindowsRuntime\\ActivatableClassId\\");
    wcscat(key_path, type_name);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key_path, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        RegCloseKey(hkey);
        return TRUE;
    }
    return FALSE;
}

static BOOL check_type_present(const WCHAR *nameW, UINT32 len)
{
    IMetaDataImport *import = NULL;
    mdTypeDef td = mdTypeDefNil;
    UINT16 maj, min;
    unsigned int i;

    if (lookup_builtin_contract(nameW, &maj, &min))
        return TRUE;

    for (i = 0; i < ARRAY_SIZE(builtin_winrt_types); i++)
        if (!wcscmp(nameW, builtin_winrt_types[i]))
            return TRUE;

    if (validate_winrt_type_name(nameW, len) &&
        SUCCEEDED(ro_get_metadata_file_internal(nameW, len, NULL, FALSE, NULL, &import, &td)))
    {
        IMetaDataImport_Release(import);
        return TRUE;
    }

    return check_type_present_registry(nameW);
}

static BOOL check_method_present(const WCHAR *typeW, UINT32 type_len,
        const WCHAR *methodW, BOOL check_arity, UINT32 arity)
{
    IMetaDataImport *import = NULL;
    mdTypeDef td = mdTypeDefNil;
    unsigned int i;
    BOOL found = FALSE;

    for (i = 0; i < ARRAY_SIZE(builtin_winrt_methods); i++)
    {
        if (!wcscmp(typeW, builtin_winrt_methods[i].type_name) &&
            !wcscmp(methodW, builtin_winrt_methods[i].method_name) &&
            (!check_arity || builtin_winrt_methods[i].arity == arity))
            return TRUE;
    }

    if (validate_winrt_type_name(typeW, type_len) &&
        SUCCEEDED(ro_get_metadata_file_internal(typeW, type_len, NULL, FALSE, NULL, &import, &td)))
    {
        found = meta_typedef_has_method(import, td, methodW, check_arity, arity, 0);
        IMetaDataImport_Release(import);
    }

    return found;
}

static void check_property_access(const WCHAR *typeW, UINT32 type_len,
        const WCHAR *propW, BOOL *has_get, BOOL *has_put)
{
    IMetaDataImport *import = NULL;
    mdTypeDef td = mdTypeDefNil;
    WCHAR accessor[256];
    unsigned int i;

    *has_get = FALSE;
    *has_put = FALSE;

    for (i = 0; i < ARRAY_SIZE(builtin_winrt_properties); i++)
    {
        if (!wcscmp(typeW, builtin_winrt_properties[i].type_name) &&
            !wcscmp(propW, builtin_winrt_properties[i].prop_name))
        {
            *has_get = builtin_winrt_properties[i].has_get;
            *has_put = builtin_winrt_properties[i].has_put;
            return;
        }
    }

    if (wcslen(propW) + 5 >= ARRAY_SIZE(accessor))
        return;

    if (validate_winrt_type_name(typeW, type_len) &&
        SUCCEEDED(ro_get_metadata_file_internal(typeW, type_len, NULL, FALSE, NULL, &import, &td)))
    {
        wcscpy(accessor, L"get_");
        wcscat(accessor, propW);
        *has_get = meta_typedef_has_method(import, td, accessor, FALSE, 0, 0);

        wcscpy(accessor, L"put_");
        wcscat(accessor, propW);
        *has_put = meta_typedef_has_method(import, td, accessor, FALSE, 0, 0);

        IMetaDataImport_Release(import);
    }
}

static BOOL check_event_present(const WCHAR *typeW, UINT32 type_len, const WCHAR *eventW)
{
    IMetaDataImport *import = NULL;
    mdTypeDef td = mdTypeDefNil;
    WCHAR add_name[256], rem_name[256];
    unsigned int i;
    BOOL found = FALSE;

    for (i = 0; i < ARRAY_SIZE(builtin_winrt_events); i++)
    {
        if (!wcscmp(typeW, builtin_winrt_events[i].type_name) &&
            !wcscmp(eventW, builtin_winrt_events[i].event_name))
            return TRUE;
    }

    if (wcslen(eventW) + 8 >= ARRAY_SIZE(rem_name))
        return FALSE;

    if (validate_winrt_type_name(typeW, type_len) &&
        SUCCEEDED(ro_get_metadata_file_internal(typeW, type_len, NULL, FALSE, NULL, &import, &td)))
    {
        wcscpy(add_name, L"add_");
        wcscat(add_name, eventW);
        wcscpy(rem_name, L"remove_");
        wcscat(rem_name, eventW);
        found = meta_typedef_has_method(import, td, add_name, FALSE, 0, 0)
             && meta_typedef_has_method(import, td, rem_name, FALSE, 0, 0);
        IMetaDataImport_Release(import);
    }

    return found;
}

static BOOL check_enum_value_present(const WCHAR *enumW, UINT32 enum_len, const WCHAR *valW)
{
    IMetaDataImport *import = NULL;
    mdTypeDef td = mdTypeDefNil;
    unsigned int i;
    BOOL found = FALSE;

    for (i = 0; i < ARRAY_SIZE(builtin_winrt_enum_values); i++)
    {
        if (!wcscmp(enumW, builtin_winrt_enum_values[i].enum_type) &&
            !wcscmp(valW, builtin_winrt_enum_values[i].value_name))
            return TRUE;
    }

    if (validate_winrt_type_name(enumW, enum_len) &&
        SUCCEEDED(ro_get_metadata_file_internal(enumW, enum_len, NULL, FALSE, NULL, &import, &td)))
    {
        mdToken extends = mdTokenNil;
        BOOL is_enum = FALSE;

        if (SUCCEEDED(IMetaDataImport_GetTypeDefProps(import, td, NULL, 0, NULL, NULL, &extends)))
        {
            WCHAR base_name[128];
            ULONG base_len = 0;
            if (TypeFromToken(extends) == mdtTypeRef &&
                SUCCEEDED(IMetaDataImport_GetTypeRefProps(import, extends, NULL, base_name,
                        ARRAY_SIZE(base_name), &base_len)) &&
                !wcscmp(base_name, L"System.Enum"))
            {
                is_enum = TRUE;
            }
            else if (TypeFromToken(extends) == mdtTypeDef &&
                SUCCEEDED(IMetaDataImport_GetTypeDefProps(import, extends, base_name,
                        ARRAY_SIZE(base_name), &base_len, NULL, NULL)) &&
                !wcscmp(base_name, L"System.Enum"))
            {
                is_enum = TRUE;
            }
        }

        if (is_enum)
        {
            HCORENUM henum = NULL;
            mdFieldDef fields[16];
            ULONG count = 0;

            while (!found && SUCCEEDED(IMetaDataImport_EnumFieldsWithName(import, &henum, td,
                    valW, fields, ARRAY_SIZE(fields), &count)) && count)
            {
                for (i = 0; i < count; i++)
                {
                    ULONG flags = 0;
                    if (SUCCEEDED(IMetaDataImport_GetFieldProps(import, fields[i], NULL, NULL, 0,
                            NULL, &flags, NULL, NULL, NULL, NULL, NULL)) &&
                        (flags & (fdStatic | fdLiteral)) == (fdStatic | fdLiteral))
                    {
                        found = TRUE;
                        break;
                    }
                }
            }
            if (henum) IMetaDataImport_CloseEnum(import, henum);
        }

        IMetaDataImport_Release(import);
    }

    return found;
}

struct api_information_statics
{
    IActivationFactory IActivationFactory_iface;
    IApiInformationStatics IApiInformationStatics_iface;
    LONG ref;
};

static inline struct api_information_statics *impl_ais_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct api_information_statics, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE api_information_statics_factory_QueryInterface(IActivationFactory *iface, REFIID iid,
        void **out)
{
    struct api_information_statics *impl = impl_ais_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IApiInformationStatics))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IApiInformationStatics_iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE api_information_statics_factory_AddRef(IActivationFactory *iface)
{
    struct api_information_statics *impl = impl_ais_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE api_information_statics_factory_Release(IActivationFactory *iface)
{
    struct api_information_statics *impl = impl_ais_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_factory_GetIids(IActivationFactory *iface, ULONG *iid_count,
        IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_factory_GetRuntimeClassName(IActivationFactory *iface,
        HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Metadata.ApiInformation";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE api_information_statics_factory_GetTrustLevel(IActivationFactory *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_factory_ActivateInstance(IActivationFactory *iface,
        IInspectable **instance)
{
    FIXME("iface %p, instance %p stub!\n", iface, instance);
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl api_information_statics_factory_vtbl =
{
    api_information_statics_factory_QueryInterface,
    api_information_statics_factory_AddRef,
    api_information_statics_factory_Release,
    /* IInspectable methods */
    api_information_statics_factory_GetIids,
    api_information_statics_factory_GetRuntimeClassName,
    api_information_statics_factory_GetTrustLevel,
    /* IActivationFactory methods */
    api_information_statics_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(api_information_statics, IApiInformationStatics, struct api_information_statics, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE api_information_statics_IsTypePresent(
        IApiInformationStatics *iface, HSTRING type_name, BOOLEAN *value)
{
    const WCHAR *nameW;
    UINT32 len = 0;

    TRACE("iface %p, type_name %s, value %p.\n", iface, debugstr_hstring(type_name), value);

    if (!type_name || !value)
        return E_INVALIDARG;

    nameW = WindowsGetStringRawBuffer(type_name, &len);
    *value = check_type_present(nameW, len) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsMethodPresent(
        IApiInformationStatics *iface, HSTRING type_name, HSTRING method_name, BOOLEAN *value)
{
    const WCHAR *typeW, *methodW;
    UINT32 type_len = 0, method_len = 0;

    TRACE("iface %p, type_name %s, method_name %s, value %p.\n", iface,
            debugstr_hstring(type_name), debugstr_hstring(method_name), value);

    if (!type_name || !value)
        return E_INVALIDARG;

    *value = FALSE;
    if (!method_name)
        return S_OK;

    typeW = WindowsGetStringRawBuffer(type_name, &type_len);
    methodW = WindowsGetStringRawBuffer(method_name, &method_len);
    if (method_len)
        *value = check_method_present(typeW, type_len, methodW, FALSE, 0) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsMethodPresentWithArity(
        IApiInformationStatics *iface, HSTRING type_name, HSTRING method_name,
        UINT32 input_parameter_count, BOOLEAN *value)
{
    const WCHAR *typeW, *methodW;
    UINT32 type_len = 0, method_len = 0;

    TRACE("iface %p, type_name %s, method_name %s, input_parameter_count %u, value %p.\n",
            iface, debugstr_hstring(type_name), debugstr_hstring(method_name),
            input_parameter_count, value);

    if (!type_name || !value)
        return E_INVALIDARG;

    *value = FALSE;
    if (!method_name)
        return S_OK;

    typeW = WindowsGetStringRawBuffer(type_name, &type_len);
    methodW = WindowsGetStringRawBuffer(method_name, &method_len);
    if (method_len)
        *value = check_method_present(typeW, type_len, methodW, TRUE, input_parameter_count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsEventPresent(
        IApiInformationStatics *iface, HSTRING type_name, HSTRING event_name, BOOLEAN *value)
{
    const WCHAR *typeW, *eventW;
    UINT32 type_len = 0, event_len = 0;

    TRACE("iface %p, type_name %s, event_name %s, value %p.\n", iface,
            debugstr_hstring(type_name), debugstr_hstring(event_name), value);

    if (!type_name || !value)
        return E_INVALIDARG;

    *value = FALSE;
    if (!event_name)
        return S_OK;

    typeW = WindowsGetStringRawBuffer(type_name, &type_len);
    eventW = WindowsGetStringRawBuffer(event_name, &event_len);
    if (event_len)
        *value = check_event_present(typeW, type_len, eventW) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsPropertyPresent(
        IApiInformationStatics *iface, HSTRING type_name, HSTRING property_name, BOOLEAN *value)
{
    const WCHAR *typeW, *propW;
    UINT32 type_len = 0, prop_len = 0;
    BOOL has_get = FALSE, has_put = FALSE;

    TRACE("iface %p, type_name %s, property_name %s, value %p.\n", iface,
            debugstr_hstring(type_name), debugstr_hstring(property_name), value);

    if (!type_name || !value)
        return E_INVALIDARG;

    *value = FALSE;
    if (!property_name)
        return S_OK;

    typeW = WindowsGetStringRawBuffer(type_name, &type_len);
    propW = WindowsGetStringRawBuffer(property_name, &prop_len);
    if (prop_len)
    {
        check_property_access(typeW, type_len, propW, &has_get, &has_put);
        *value = (has_get || has_put) ? TRUE : FALSE;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsReadOnlyPropertyPresent(
        IApiInformationStatics *iface, HSTRING type_name, HSTRING property_name,
        BOOLEAN *value)
{
    const WCHAR *typeW, *propW;
    UINT32 type_len = 0, prop_len = 0;
    BOOL has_get = FALSE, has_put = FALSE;

    TRACE("iface %p, type_name %s, property_name %s, value %p.\n", iface,
            debugstr_hstring(type_name), debugstr_hstring(property_name), value);

    if (!type_name || !value)
        return E_INVALIDARG;

    *value = FALSE;
    if (!property_name)
        return S_OK;

    typeW = WindowsGetStringRawBuffer(type_name, &type_len);
    propW = WindowsGetStringRawBuffer(property_name, &prop_len);
    if (prop_len)
    {
        check_property_access(typeW, type_len, propW, &has_get, &has_put);
        *value = (has_get && !has_put) ? TRUE : FALSE;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsWriteablePropertyPresent(
        IApiInformationStatics *iface, HSTRING type_name, HSTRING property_name, BOOLEAN *value)
{
    const WCHAR *typeW, *propW;
    UINT32 type_len = 0, prop_len = 0;
    BOOL has_get = FALSE, has_put = FALSE;

    TRACE("iface %p, type_name %s, property_name %s, value %p.\n", iface,
            debugstr_hstring(type_name), debugstr_hstring(property_name), value);

    if (!type_name || !value)
        return E_INVALIDARG;

    *value = FALSE;
    if (!property_name)
        return S_OK;

    typeW = WindowsGetStringRawBuffer(type_name, &type_len);
    propW = WindowsGetStringRawBuffer(property_name, &prop_len);
    if (prop_len)
    {
        check_property_access(typeW, type_len, propW, &has_get, &has_put);
        *value = has_put ? TRUE : FALSE;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsEnumNamedValuePresent(
        IApiInformationStatics *iface, HSTRING enum_type_name, HSTRING value_name, BOOLEAN *value)
{
    const WCHAR *enumW, *valW;
    UINT32 enum_len = 0, val_len = 0;

    TRACE("iface %p, enum_type_name %s, value_name %s, value %p.\n", iface,
            debugstr_hstring(enum_type_name), debugstr_hstring(value_name), value);

    if (!enum_type_name || !value)
        return E_INVALIDARG;

    *value = FALSE;
    if (!value_name)
        return S_OK;

    enumW = WindowsGetStringRawBuffer(enum_type_name, &enum_len);
    valW = WindowsGetStringRawBuffer(value_name, &val_len);
    if (val_len)
        *value = check_enum_value_present(enumW, enum_len, valW) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsApiContractPresentByMajor(
        IApiInformationStatics *iface, HSTRING contract_name, UINT16 major_version, BOOLEAN *value)
{
    BOOL present = FALSE;
    HRESULT hr;

    TRACE("iface %p, contract_name %s, major_version %u, value %p.\n", iface,
            debugstr_hstring(contract_name), major_version, value);

    if (!contract_name || !value)
        return E_INVALIDARG;

    hr = RoIsApiContractMajorVersionPresent(WindowsGetStringRawBuffer(contract_name, NULL), major_version, &present);
    *value = present ? TRUE : FALSE;
    return hr;
}

static HRESULT STDMETHODCALLTYPE api_information_statics_IsApiContractPresentByMajorAndMinor(
        IApiInformationStatics *iface, HSTRING contract_name, UINT16 major_version,
        UINT16 minor_version, BOOLEAN *value)
{
    BOOL present = FALSE;
    HRESULT hr;

    TRACE("iface %p, contract_name %s, major_version %u, minor_version %u, value %p.\n", iface,
            debugstr_hstring(contract_name), major_version, minor_version, value);

    if (!contract_name || !value)
        return E_INVALIDARG;

    hr = RoIsApiContractPresent(WindowsGetStringRawBuffer(contract_name, NULL), major_version, minor_version, &present);
    *value = present ? TRUE : FALSE;
    return hr;
}

static const struct IApiInformationStaticsVtbl api_information_statics_vtbl =
{
    api_information_statics_QueryInterface,
    api_information_statics_AddRef,
    api_information_statics_Release,
    /* IInspectable methods */
    api_information_statics_GetIids,
    api_information_statics_GetRuntimeClassName,
    api_information_statics_GetTrustLevel,
    /* IApiInformationStatics methods */
    api_information_statics_IsTypePresent,
    api_information_statics_IsMethodPresent,
    api_information_statics_IsMethodPresentWithArity,
    api_information_statics_IsEventPresent,
    api_information_statics_IsPropertyPresent,
    api_information_statics_IsReadOnlyPropertyPresent,
    api_information_statics_IsWriteablePropertyPresent,
    api_information_statics_IsEnumNamedValuePresent,
    api_information_statics_IsApiContractPresentByMajor,
    api_information_statics_IsApiContractPresentByMajorAndMinor
};

static struct api_information_statics api_information_statics =
{
    {&api_information_statics_factory_vtbl},
    {&api_information_statics_vtbl},
    1
};

struct property_value_statics
{
    IActivationFactory IActivationFactory_iface;
    IPropertyValueStatics IPropertyValueStatics_iface;
    LONG ref;
};

static inline struct property_value_statics *impl_pvs_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct property_value_statics, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_factory_QueryInterface(IActivationFactory *iface, REFIID iid,
        void **out)
{
    struct property_value_statics *impl = impl_pvs_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IPropertyValueStatics))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IPropertyValueStatics_iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE property_value_statics_factory_AddRef(IActivationFactory *iface)
{
    struct property_value_statics *impl = impl_pvs_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE property_value_statics_factory_Release(IActivationFactory *iface)
{
    struct property_value_statics *impl = impl_pvs_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT STDMETHODCALLTYPE property_value_statics_factory_GetIids(IActivationFactory *iface, ULONG *iid_count,
        IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE property_value_statics_factory_GetRuntimeClassName(IActivationFactory *iface,
        HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE property_value_statics_factory_GetTrustLevel(IActivationFactory *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_value_statics_factory_ActivateInstance(IActivationFactory *iface,
        IInspectable **instance)
{
    FIXME("iface %p, instance %p stub!\n", iface, instance);
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl property_value_statics_factory_vtbl =
{
    property_value_statics_factory_QueryInterface,
    property_value_statics_factory_AddRef,
    property_value_statics_factory_Release,
    /* IInspectable methods */
    property_value_statics_factory_GetIids,
    property_value_statics_factory_GetRuntimeClassName,
    property_value_statics_factory_GetTrustLevel,
    /* IActivationFactory methods */
    property_value_statics_factory_ActivateInstance,
};

struct property_value
{
    IPropertyValue IPropertyValue_iface;
    union
    {
        IReference_BYTE byte_iface;
        IReference_INT16 int16_iface;
        IReference_INT32 int32_iface;
        IReference_UINT32 uint32_iface;
        IReference_INT64 int64_iface;
        IReference_UINT64 uint64_iface;
        IReference_boolean boolean_iface;
        IReference_FLOAT float_iface;
        IReference_DOUBLE double_iface;
        IReference_DateTime datetime_iface;
        IReference_TimeSpan timespan_iface;
        IReference_GUID guid_iface;
        IReference_Point point_iface;
        IReference_Size size_iface;
        IReference_Rect rect_iface;
        IReference_HSTRING hstring_iface;
    } irefs;
    PropertyType type;
    unsigned int value_size;
    void *value;
    LONG ref;
};

static inline struct property_value *impl_from_IPropertyValue(IPropertyValue *iface)
{
    return CONTAINING_RECORD(iface, struct property_value, IPropertyValue_iface);
}

static inline struct property_value *impl_from_IInspectable(IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct property_value, IPropertyValue_iface);
}

#define property_value_get_primitive(type) _property_value_get_primitive(iface, type, value, sizeof(*value))
static HRESULT _property_value_get_primitive(IPropertyValue *iface, PropertyType type, void *value, size_t size)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);

    if (!value)
        return E_POINTER;

    if (impl->type != type)
        return TYPE_E_TYPEMISMATCH;

    memcpy(value, impl->value, size);
    return S_OK;
}

#define property_value_get_primitive_array(type) _property_value_get_primitive_array(iface, type, sizeof(**value), value_size, (void **)value)
static HRESULT _property_value_get_primitive_array(IPropertyValue *iface, PropertyType type, size_t unit_size,
        unsigned int *value_size, void **value)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);
    void *copy;

    if (!value_size || !value)
        return E_POINTER;

    if (impl->type != type)
        return TYPE_E_TYPEMISMATCH;

    if (!impl->value_size)
    {
        *value_size = 0;
        *value = NULL;
        return S_OK;
    }

    copy = CoTaskMemAlloc(unit_size * impl->value_size);
    if (!copy)
        return E_OUTOFMEMORY;
    memcpy(copy, impl->value, unit_size * impl->value_size);
    *value_size = impl->value_size;
    *value = copy;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_value_QueryInterface(IPropertyValue *iface, REFIID riid, void **out)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);

    TRACE("%p, %s, %p\n", impl, debugstr_guid(riid), out);

    if (IsEqualIID(riid, &IID_IUnknown)
        || IsEqualIID(riid, &IID_IInspectable)
        || IsEqualIID(riid, &IID_IAgileObject)
        || IsEqualIID(riid, &IID_IPropertyValue))
    {
        IPropertyValue_AddRef(iface);
        *out = &impl->IPropertyValue_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_BYTE) && impl->type == PropertyType_UInt8)
    {
        IReference_BYTE_AddRef(&impl->irefs.byte_iface);
        *out = &impl->irefs.byte_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_INT16) && impl->type == PropertyType_Int16)
    {
        IReference_INT16_AddRef(&impl->irefs.int16_iface);
        *out = &impl->irefs.int16_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_INT32) && impl->type == PropertyType_Int32)
    {
        IReference_INT32_AddRef(&impl->irefs.int32_iface);
        *out = &impl->irefs.int32_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_UINT32) && impl->type == PropertyType_UInt32)
    {
        IReference_UINT32_AddRef(&impl->irefs.uint32_iface);
        *out = &impl->irefs.uint32_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_INT64) && impl->type == PropertyType_Int64)
    {
        IReference_INT64_AddRef(&impl->irefs.int64_iface);
        *out = &impl->irefs.int64_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_UINT64) && impl->type == PropertyType_UInt64)
    {
        IReference_UINT64_AddRef(&impl->irefs.uint64_iface);
        *out = &impl->irefs.uint64_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_boolean) && impl->type == PropertyType_Boolean)
    {
        IReference_boolean_AddRef(&impl->irefs.boolean_iface);
        *out = &impl->irefs.boolean_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_FLOAT) && impl->type == PropertyType_Single)
    {
        IReference_FLOAT_AddRef(&impl->irefs.float_iface);
        *out = &impl->irefs.float_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_DOUBLE) && impl->type == PropertyType_Double)
    {
        IReference_DOUBLE_AddRef(&impl->irefs.double_iface);
        *out = &impl->irefs.double_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_DateTime) && impl->type == PropertyType_DateTime)
    {
        IReference_DateTime_AddRef(&impl->irefs.datetime_iface);
        *out = &impl->irefs.datetime_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_TimeSpan) && impl->type == PropertyType_TimeSpan)
    {
        IReference_TimeSpan_AddRef(&impl->irefs.timespan_iface);
        *out = &impl->irefs.timespan_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_GUID) && impl->type == PropertyType_Guid)
    {
        IReference_GUID_AddRef(&impl->irefs.guid_iface);
        *out = &impl->irefs.guid_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_Point) && impl->type == PropertyType_Point)
    {
        IReference_Point_AddRef(&impl->irefs.point_iface);
        *out = &impl->irefs.point_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_Size) && impl->type == PropertyType_Size)
    {
        IReference_Size_AddRef(&impl->irefs.size_iface);
        *out = &impl->irefs.size_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_Rect) && impl->type == PropertyType_Rect)
    {
        IReference_Rect_AddRef(&impl->irefs.rect_iface);
        *out = &impl->irefs.rect_iface;
        return S_OK;
    }
    else if (IsEqualIID(riid, &IID_IReference_HSTRING) && impl->type == PropertyType_String)
    {
        IReference_HSTRING_AddRef(&impl->irefs.hstring_iface);
        *out = &impl->irefs.hstring_iface;
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(riid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE property_value_AddRef(IPropertyValue *iface)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);
    ULONG refcount = InterlockedIncrement(&impl->ref);

    TRACE("%p, refcount %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE property_value_Release(IPropertyValue *iface)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);
    ULONG refcount = InterlockedDecrement(&impl->ref);

    TRACE("%p, refcount %lu.\n", iface, refcount);

    if (!refcount)
    {
        if (impl->value)
        {
            if (impl->type == PropertyType_String)
            {
                WindowsDeleteString(*(HSTRING *)impl->value);
            }
            else if (impl->type == PropertyType_StringArray)
            {
                HSTRING *string_array = impl->value;
                unsigned int i;

                for (i = 0; i < impl->value_size; i++)
                    WindowsDeleteString(string_array[i]);
            }
            free(impl->value);
        }
        free(impl);
    }

    return refcount;
}

static HRESULT STDMETHODCALLTYPE property_value_GetIids(IPropertyValue *iface, ULONG *iid_count, IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE property_value_GetRuntimeClassName(IPropertyValue *iface, HSTRING *class_name)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);
    const WCHAR *name;

    TRACE("iface %p, class_name %p.\n", iface, class_name);

    if (!class_name)
        return E_POINTER;

    switch (impl->type)
    {
    case PropertyType_UInt8:        name = L"Windows.Foundation.IReference`1<Byte>"; break;
    case PropertyType_Int16:        name = L"Windows.Foundation.IReference`1<Int16>"; break;
    case PropertyType_UInt16:       name = L"Windows.Foundation.IReference`1<UInt16>"; break;
    case PropertyType_Int32:        name = L"Windows.Foundation.IReference`1<Int32>"; break;
    case PropertyType_UInt32:       name = L"Windows.Foundation.IReference`1<UInt32>"; break;
    case PropertyType_Int64:        name = L"Windows.Foundation.IReference`1<Int64>"; break;
    case PropertyType_UInt64:       name = L"Windows.Foundation.IReference`1<UInt64>"; break;
    case PropertyType_Single:       name = L"Windows.Foundation.IReference`1<Single>"; break;
    case PropertyType_Double:       name = L"Windows.Foundation.IReference`1<Double>"; break;
    case PropertyType_Char16:       name = L"Windows.Foundation.IReference`1<Char16>"; break;
    case PropertyType_Boolean:      name = L"Windows.Foundation.IReference`1<Boolean>"; break;
    case PropertyType_String:       name = L"Windows.Foundation.IReference`1<String>"; break;
    case PropertyType_Guid:         name = L"Windows.Foundation.IReference`1<Guid>"; break;
    case PropertyType_DateTime:     name = L"Windows.Foundation.IReference`1<Windows.Foundation.DateTime>"; break;
    case PropertyType_TimeSpan:     name = L"Windows.Foundation.IReference`1<Windows.Foundation.TimeSpan>"; break;
    case PropertyType_Point:        name = L"Windows.Foundation.IReference`1<Windows.Foundation.Point>"; break;
    case PropertyType_Size:         name = L"Windows.Foundation.IReference`1<Windows.Foundation.Size>"; break;
    case PropertyType_Rect:         name = L"Windows.Foundation.IReference`1<Windows.Foundation.Rect>"; break;
    case PropertyType_UInt8Array:   name = L"Windows.Foundation.IReferenceArray`1<Byte>"; break;
    case PropertyType_Int16Array:   name = L"Windows.Foundation.IReferenceArray`1<Int16>"; break;
    case PropertyType_UInt16Array:  name = L"Windows.Foundation.IReferenceArray`1<UInt16>"; break;
    case PropertyType_Int32Array:   name = L"Windows.Foundation.IReferenceArray`1<Int32>"; break;
    case PropertyType_UInt32Array:  name = L"Windows.Foundation.IReferenceArray`1<UInt32>"; break;
    case PropertyType_Int64Array:   name = L"Windows.Foundation.IReferenceArray`1<Int64>"; break;
    case PropertyType_UInt64Array:  name = L"Windows.Foundation.IReferenceArray`1<UInt64>"; break;
    case PropertyType_SingleArray:  name = L"Windows.Foundation.IReferenceArray`1<Single>"; break;
    case PropertyType_DoubleArray:  name = L"Windows.Foundation.IReferenceArray`1<Double>"; break;
    case PropertyType_Char16Array:  name = L"Windows.Foundation.IReferenceArray`1<Char16>"; break;
    case PropertyType_BooleanArray: name = L"Windows.Foundation.IReferenceArray`1<Boolean>"; break;
    case PropertyType_StringArray:  name = L"Windows.Foundation.IReferenceArray`1<String>"; break;
    case PropertyType_GuidArray:    name = L"Windows.Foundation.IReferenceArray`1<Guid>"; break;
    case PropertyType_DateTimeArray:name = L"Windows.Foundation.IReferenceArray`1<Windows.Foundation.DateTime>"; break;
    case PropertyType_TimeSpanArray:name = L"Windows.Foundation.IReferenceArray`1<Windows.Foundation.TimeSpan>"; break;
    case PropertyType_PointArray:   name = L"Windows.Foundation.IReferenceArray`1<Windows.Foundation.Point>"; break;
    case PropertyType_SizeArray:    name = L"Windows.Foundation.IReferenceArray`1<Windows.Foundation.Size>"; break;
    case PropertyType_RectArray:    name = L"Windows.Foundation.IReferenceArray`1<Windows.Foundation.Rect>"; break;
    default:                        name = L"Windows.Foundation.IPropertyValue"; break;
    }

    return WindowsCreateString(name, wcslen(name), class_name);
}

static HRESULT STDMETHODCALLTYPE property_value_GetTrustLevel(IPropertyValue *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_value_get_Type(IPropertyValue *iface, enum PropertyType *type)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);

    TRACE("iface %p, type %p.\n", iface, type);

    if (!type)
        return E_POINTER;

    *type = impl->type;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_value_get_IsNumericScalar(IPropertyValue *iface, boolean *value)
{
    TRACE("iface %p, value %p.\n", iface, value);

    *value = FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt8(IPropertyValue *iface, BYTE *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_UInt8);
}

static HRESULT STDMETHODCALLTYPE property_value_GetInt16(IPropertyValue *iface, INT16 *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Int16);
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt16(IPropertyValue *iface, UINT16 *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_UInt16);
}

static HRESULT STDMETHODCALLTYPE property_value_GetInt32(IPropertyValue *iface, INT32 *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Int32);
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt32(IPropertyValue *iface, UINT32 *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_UInt32);
}

static HRESULT STDMETHODCALLTYPE property_value_GetInt64(IPropertyValue *iface, INT64 *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Int64);
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt64(IPropertyValue *iface, UINT64 *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_UInt64);
}

static HRESULT STDMETHODCALLTYPE property_value_GetSingle(IPropertyValue *iface, FLOAT *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Single);
}

static HRESULT STDMETHODCALLTYPE property_value_GetDouble(IPropertyValue *iface, DOUBLE *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Double);
}

static HRESULT STDMETHODCALLTYPE property_value_GetChar16(IPropertyValue *iface, WCHAR *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Char16);
}

static HRESULT STDMETHODCALLTYPE property_value_GetBoolean(IPropertyValue *iface, boolean *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Boolean);
}

static HRESULT STDMETHODCALLTYPE property_value_GetString(IPropertyValue *iface, HSTRING *value)
{
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);

    hr = property_value_get_primitive(PropertyType_String);
    if (SUCCEEDED(hr))
        WindowsDuplicateString(*value, value);
    return hr;
}

static HRESULT STDMETHODCALLTYPE property_value_GetGuid(IPropertyValue *iface, GUID *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Guid);
}

static HRESULT STDMETHODCALLTYPE property_value_GetDateTime(IPropertyValue *iface,
                                                            struct DateTime *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_DateTime);
}

static HRESULT STDMETHODCALLTYPE property_value_GetTimeSpan(IPropertyValue *iface, struct TimeSpan *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_TimeSpan);
}

static HRESULT STDMETHODCALLTYPE property_value_GetPoint(IPropertyValue *iface, struct Point *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Point);
}

static HRESULT STDMETHODCALLTYPE property_value_GetSize(IPropertyValue *iface, struct Size *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Size);
}

static HRESULT STDMETHODCALLTYPE property_value_GetRect(IPropertyValue *iface, struct Rect *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return property_value_get_primitive(PropertyType_Rect);
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt8Array(IPropertyValue *iface, UINT32 *value_size, BYTE **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_UInt8Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetInt16Array(IPropertyValue *iface, UINT32 *value_size, INT16 **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_Int16Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt16Array(IPropertyValue *iface, UINT32 *value_size, UINT16 **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_UInt16Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetInt32Array(IPropertyValue *iface, UINT32 *value_size, INT32 **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_Int32Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt32Array(IPropertyValue *iface, UINT32 *value_size, UINT32 **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_UInt32Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetInt64Array(IPropertyValue *iface, UINT32 *value_size, INT64 **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_Int64Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetUInt64Array(IPropertyValue *iface, UINT32 *value_size, UINT64 **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_UInt64Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetSingleArray(IPropertyValue *iface, UINT32 *value_size, FLOAT **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_SingleArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetDoubleArray(IPropertyValue *iface, UINT32 *value_size, DOUBLE **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_DoubleArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetChar16Array(IPropertyValue *iface, UINT32 *value_size, WCHAR **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_Char16Array);
}

static HRESULT STDMETHODCALLTYPE property_value_GetBooleanArray(IPropertyValue *iface, UINT32 *value_size, boolean **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_BooleanArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetStringArray(IPropertyValue *iface, UINT32 *value_size, HSTRING **value)
{
    struct property_value *impl = impl_from_IPropertyValue(iface);
    HSTRING *src, *dst;
    unsigned int i;

    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);

    if (!value_size || !value)
        return E_POINTER;
    if (impl->type != PropertyType_StringArray)
        return TYPE_E_TYPEMISMATCH;
    if (!impl->value_size)
    {
        *value_size = 0;
        *value = NULL;
        return S_OK;
    }

    dst = CoTaskMemAlloc(sizeof(HSTRING) * impl->value_size);
    if (!dst)
        return E_OUTOFMEMORY;

    src = impl->value;
    for (i = 0; i < impl->value_size; i++)
        WindowsDuplicateString(src[i], &dst[i]);

    *value_size = impl->value_size;
    *value = dst;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_value_GetInspectableArray(IPropertyValue *iface, UINT32 *value_size, IInspectable ***value)
{
    FIXME("iface %p, value_size %p, value %p stub!\n", iface, value_size, value);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE property_value_GetGuidArray(IPropertyValue *iface, UINT32 *value_size, GUID **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_GuidArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetDateTimeArray(IPropertyValue *iface, UINT32 *value_size, struct DateTime **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_DateTimeArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetTimeSpanArray(IPropertyValue *iface, UINT32 *value_size, struct TimeSpan **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_TimeSpanArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetPointArray(IPropertyValue *iface, UINT32 *value_size, struct Point **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_PointArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetSizeArray(IPropertyValue *iface, UINT32 *value_size, struct Size **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_SizeArray);
}

static HRESULT STDMETHODCALLTYPE property_value_GetRectArray(IPropertyValue *iface, UINT32 *value_size, struct Rect **value)
{
    TRACE("iface %p, value_size %p, value %p.\n", iface, value_size, value);
    return property_value_get_primitive_array(PropertyType_RectArray);
}

static const struct IPropertyValueVtbl property_value_vtbl =
{
    property_value_QueryInterface,
    property_value_AddRef,
    property_value_Release,
    /* IInspectable methods */
    property_value_GetIids,
    property_value_GetRuntimeClassName,
    property_value_GetTrustLevel,
    /* IPropertyValue methods */
    property_value_get_Type,
    property_value_get_IsNumericScalar,
    property_value_GetUInt8,
    property_value_GetInt16,
    property_value_GetUInt16,
    property_value_GetInt32,
    property_value_GetUInt32,
    property_value_GetInt64,
    property_value_GetUInt64,
    property_value_GetSingle,
    property_value_GetDouble,
    property_value_GetChar16,
    property_value_GetBoolean,
    property_value_GetString,
    property_value_GetGuid,
    property_value_GetDateTime,
    property_value_GetTimeSpan,
    property_value_GetPoint,
    property_value_GetSize,
    property_value_GetRect,
    property_value_GetUInt8Array,
    property_value_GetInt16Array,
    property_value_GetUInt16Array,
    property_value_GetInt32Array,
    property_value_GetUInt32Array,
    property_value_GetInt64Array,
    property_value_GetUInt64Array,
    property_value_GetSingleArray,
    property_value_GetDoubleArray,
    property_value_GetChar16Array,
    property_value_GetBooleanArray,
    property_value_GetStringArray,
    property_value_GetInspectableArray,
    property_value_GetGuidArray,
    property_value_GetDateTimeArray,
    property_value_GetTimeSpanArray,
    property_value_GetPointArray,
    property_value_GetSizeArray,
    property_value_GetRectArray,
};

#define create_primitive_property_value(type) _create_primitive_property_value(type, &value, 1, sizeof(value), property_value)
#define create_primitive_property_value_array(type) _create_primitive_property_value(type, value, value_size, sizeof(*value), property_value)
static HRESULT _create_primitive_property_value(PropertyType type, void *value,
        unsigned int count, size_t unit_size, IInspectable **property_value)
{
    struct property_value *impl;

    if (!property_value || (count && !value))
        return E_POINTER;

    impl = calloc(1, sizeof(*impl));
    if (!impl)
        return E_OUTOFMEMORY;

    impl->IPropertyValue_iface.lpVtbl = &property_value_vtbl;
    impl->type = type;
    impl->ref = 1;
    if (type != PropertyType_Empty && count)
    {
        impl->value = malloc(unit_size * count);
        if (!impl->value)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        memcpy(impl->value, value, unit_size * count);
        impl->value_size = count;
    }

    *property_value = (IInspectable *)&impl->IPropertyValue_iface;
    return S_OK;
}

#define create_primitive_property_value_iref(type, iref_vtbl, vtbl)                      \
    do                                                                                   \
    {                                                                                    \
        HRESULT hr = create_primitive_property_value(type);                              \
        if (hr == S_OK)                                                                  \
        {                                                                                \
            struct property_value *value_impl = impl_from_IInspectable(*property_value); \
            value_impl->iref_vtbl = &vtbl;                                               \
        }                                                                                \
        return hr;                                                                       \
    } while (0)

DEFINE_IINSPECTABLE_(iref_byte, IReference_BYTE, struct property_value,
                     impl_from_IReference_BYTE, irefs.byte_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_byte_get_Value(IReference_BYTE *iface, UINT8 *value)
{
    struct property_value *impl = impl_from_IReference_BYTE(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetUInt8(&impl->IPropertyValue_iface, value);
}

static const struct IReference_BYTEVtbl iref_byte_vtbl =
{
    iref_byte_QueryInterface,
    iref_byte_AddRef,
    iref_byte_Release,
    /* IInspectable methods */
    iref_byte_GetIids,
    iref_byte_GetRuntimeClassName,
    iref_byte_GetTrustLevel,
    /* IReference<BYTE> methods */
    iref_byte_get_Value,
};

DEFINE_IINSPECTABLE_(iref_int16, IReference_INT16, struct property_value,
                     impl_from_IReference_INT16, irefs.int16_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_int16_get_Value(IReference_INT16 *iface, INT16 *value)
{
    struct property_value *impl = impl_from_IReference_INT16(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetInt16(&impl->IPropertyValue_iface, value);
}

static const struct IReference_INT16Vtbl iref_int16_vtbl =
{
    iref_int16_QueryInterface,
    iref_int16_AddRef,
    iref_int16_Release,
    /* IInspectable methods */
    iref_int16_GetIids,
    iref_int16_GetRuntimeClassName,
    iref_int16_GetTrustLevel,
    /* IReference<INT16> methods */
    iref_int16_get_Value,
};

DEFINE_IINSPECTABLE_(iref_int32, IReference_INT32, struct property_value,
                     impl_from_IReference_INT32, irefs.int32_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_int32_get_Value(IReference_INT32 *iface, INT32 *value)
{
    struct property_value *impl = impl_from_IReference_INT32(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetInt32(&impl->IPropertyValue_iface, value);
}

static const struct IReference_INT32Vtbl iref_int32_vtbl =
{
    iref_int32_QueryInterface,
    iref_int32_AddRef,
    iref_int32_Release,
    /* IInspectable methods */
    iref_int32_GetIids,
    iref_int32_GetRuntimeClassName,
    iref_int32_GetTrustLevel,
    /* IReference<INT32> methods */
    iref_int32_get_Value,
};

DEFINE_IINSPECTABLE_(iref_uint32, IReference_UINT32, struct property_value,
                     impl_from_IReference_UINT32, irefs.uint32_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_uint32_get_Value(IReference_UINT32 *iface, UINT32 *value)
{
    struct property_value *impl = impl_from_IReference_UINT32(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetUInt32(&impl->IPropertyValue_iface, value);
}

static const struct IReference_UINT32Vtbl iref_uint32_vtbl =
{
    iref_uint32_QueryInterface,
    iref_uint32_AddRef,
    iref_uint32_Release,
    /* IInspectable methods */
    iref_uint32_GetIids,
    iref_uint32_GetRuntimeClassName,
    iref_uint32_GetTrustLevel,
    /* IReference<UINT32> methods */
    iref_uint32_get_Value,
};

DEFINE_IINSPECTABLE_(iref_int64, IReference_INT64, struct property_value,
                     impl_from_IReference_INT64, irefs.int64_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_int64_get_Value(IReference_INT64 *iface, INT64 *value)
{
    struct property_value *impl = impl_from_IReference_INT64(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetInt64(&impl->IPropertyValue_iface, value);
}

static const struct IReference_INT64Vtbl iref_int64_vtbl =
{
    iref_int64_QueryInterface,
    iref_int64_AddRef,
    iref_int64_Release,
    /* IInspectable methods */
    iref_int64_GetIids,
    iref_int64_GetRuntimeClassName,
    iref_int64_GetTrustLevel,
    /* IReference<INT64> methods */
    iref_int64_get_Value,
};

DEFINE_IINSPECTABLE_(iref_uint64, IReference_UINT64, struct property_value,
                     impl_from_IReference_UINT64, irefs.uint64_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_uint64_get_Value(IReference_UINT64 *iface, UINT64 *value)
{
    struct property_value *impl = impl_from_IReference_UINT64(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetUInt64(&impl->IPropertyValue_iface, value);
}

static const struct IReference_UINT64Vtbl iref_uint64_vtbl =
{
    iref_uint64_QueryInterface,
    iref_uint64_AddRef,
    iref_uint64_Release,
    /* IInspectable methods */
    iref_uint64_GetIids,
    iref_uint64_GetRuntimeClassName,
    iref_uint64_GetTrustLevel,
    /* IReference<UINT64> methods */
    iref_uint64_get_Value,
};

DEFINE_IINSPECTABLE_(iref_boolean, IReference_boolean, struct property_value,
                     impl_from_IReference_boolean, irefs.boolean_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_boolean_get_Value(IReference_boolean *iface, boolean *value)
{
    struct property_value *impl = impl_from_IReference_boolean(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetBoolean(&impl->IPropertyValue_iface, value);
}

static const struct IReference_booleanVtbl iref_boolean_vtbl =
{
    iref_boolean_QueryInterface,
    iref_boolean_AddRef,
    iref_boolean_Release,
    /* IInspectable methods */
    iref_boolean_GetIids,
    iref_boolean_GetRuntimeClassName,
    iref_boolean_GetTrustLevel,
    /* IReference<boolean> methods */
    iref_boolean_get_Value,
};

DEFINE_IINSPECTABLE_(iref_hstring, IReference_HSTRING, struct property_value,
                     impl_from_IReference_HSTRING, irefs.hstring_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_hstring_get_Value(IReference_HSTRING *iface, HSTRING *value)
{
    struct property_value *impl = impl_from_IReference_HSTRING(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetString(&impl->IPropertyValue_iface, value);
}

static const struct IReference_HSTRINGVtbl iref_hstring_vtbl =
{
    iref_hstring_QueryInterface,
    iref_hstring_AddRef,
    iref_hstring_Release,
    /* IInspectable methods */
    iref_hstring_GetIids,
    iref_hstring_GetRuntimeClassName,
    iref_hstring_GetTrustLevel,
    /* IReference<HSTRING> methods */
    iref_hstring_get_Value,
};

DEFINE_IINSPECTABLE_(iref_float, IReference_FLOAT, struct property_value,
                     impl_from_IReference_FLOAT, irefs.float_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_float_get_Value(IReference_FLOAT *iface, FLOAT *value)
{
    struct property_value *impl = impl_from_IReference_FLOAT(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetSingle(&impl->IPropertyValue_iface, value);
}

static const struct IReference_FLOATVtbl iref_float_vtbl =
{
    iref_float_QueryInterface,
    iref_float_AddRef,
    iref_float_Release,
    /* IInspectable methods */
    iref_float_GetIids,
    iref_float_GetRuntimeClassName,
    iref_float_GetTrustLevel,
    /* IReference<FLOAT> methods */
    iref_float_get_Value,
};

DEFINE_IINSPECTABLE_(iref_double, IReference_DOUBLE, struct property_value,
                     impl_from_IReference_DOUBLE, irefs.double_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_double_get_Value(IReference_DOUBLE *iface, DOUBLE *value)
{
    struct property_value *impl = impl_from_IReference_DOUBLE(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetDouble(&impl->IPropertyValue_iface, value);
}

static const struct IReference_DOUBLEVtbl iref_double_vtbl =
{
    iref_double_QueryInterface,
    iref_double_AddRef,
    iref_double_Release,
    /* IInspectable methods */
    iref_double_GetIids,
    iref_double_GetRuntimeClassName,
    iref_double_GetTrustLevel,
    /* IReference<DOUBLE> methods */
    iref_double_get_Value,
};

DEFINE_IINSPECTABLE_(iref_datetime, IReference_DateTime, struct property_value,
                     impl_from_IReference_DateTime, irefs.datetime_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_datetime_get_Value(IReference_DateTime *iface, DateTime *value)
{
    struct property_value *impl = impl_from_IReference_DateTime(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetDateTime(&impl->IPropertyValue_iface, value);
}

static const struct IReference_DateTimeVtbl iref_datetime_vtbl =
{
    iref_datetime_QueryInterface,
    iref_datetime_AddRef,
    iref_datetime_Release,
    /* IInspectable methods */
    iref_datetime_GetIids,
    iref_datetime_GetRuntimeClassName,
    iref_datetime_GetTrustLevel,
    /* IReference<DateTime> methods */
    iref_datetime_get_Value,
};

DEFINE_IINSPECTABLE_(iref_timespan, IReference_TimeSpan, struct property_value,
                     impl_from_IReference_TimeSpan, irefs.timespan_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_timespan_get_Value(IReference_TimeSpan *iface, TimeSpan *value)
{
    struct property_value *impl = impl_from_IReference_TimeSpan(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetTimeSpan(&impl->IPropertyValue_iface, value);
}

static const struct IReference_TimeSpanVtbl iref_timespan_vtbl =
{
    iref_timespan_QueryInterface,
    iref_timespan_AddRef,
    iref_timespan_Release,
    /* IInspectable methods */
    iref_timespan_GetIids,
    iref_timespan_GetRuntimeClassName,
    iref_timespan_GetTrustLevel,
    /* IReference<TimeSpan> methods */
    iref_timespan_get_Value,
};

DEFINE_IINSPECTABLE_(iref_guid, IReference_GUID, struct property_value,
                     impl_from_IReference_GUID, irefs.guid_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_guid_get_Value(IReference_GUID *iface, GUID *value)
{
    struct property_value *impl = impl_from_IReference_GUID(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetGuid(&impl->IPropertyValue_iface, value);
}

static const struct IReference_GUIDVtbl iref_guid_vtbl =
{
    iref_guid_QueryInterface,
    iref_guid_AddRef,
    iref_guid_Release,
    /* IInspectable methods */
    iref_guid_GetIids,
    iref_guid_GetRuntimeClassName,
    iref_guid_GetTrustLevel,
    /* IReference<GUID> methods */
    iref_guid_get_Value,
};

DEFINE_IINSPECTABLE_(iref_point, IReference_Point, struct property_value,
                     impl_from_IReference_Point, irefs.point_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_point_get_Value(IReference_Point *iface, Point *value)
{
    struct property_value *impl = impl_from_IReference_Point(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetPoint(&impl->IPropertyValue_iface, value);
}

static const struct IReference_PointVtbl iref_point_vtbl =
{
    iref_point_QueryInterface,
    iref_point_AddRef,
    iref_point_Release,
    /* IInspectable methods */
    iref_point_GetIids,
    iref_point_GetRuntimeClassName,
    iref_point_GetTrustLevel,
    /* IReference<Point> methods */
    iref_point_get_Value,
};

DEFINE_IINSPECTABLE_(iref_size, IReference_Size, struct property_value,
                     impl_from_IReference_Size, irefs.size_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_size_get_Value(IReference_Size *iface, Size *value)
{
    struct property_value *impl = impl_from_IReference_Size(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetSize(&impl->IPropertyValue_iface, value);
}

static const struct IReference_SizeVtbl iref_size_vtbl =
{
    iref_size_QueryInterface,
    iref_size_AddRef,
    iref_size_Release,
    /* IInspectable methods */
    iref_size_GetIids,
    iref_size_GetRuntimeClassName,
    iref_size_GetTrustLevel,
    /* IReference<Size> methods */
    iref_size_get_Value,
};

DEFINE_IINSPECTABLE_(iref_rect, IReference_Rect, struct property_value,
                     impl_from_IReference_Rect, irefs.rect_iface, &impl->IPropertyValue_iface);

static HRESULT STDMETHODCALLTYPE iref_rect_get_Value(IReference_Rect *iface, Rect *value)
{
    struct property_value *impl = impl_from_IReference_Rect(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return property_value_GetRect(&impl->IPropertyValue_iface, value);
}

static const struct IReference_RectVtbl iref_rect_vtbl =
{
    iref_rect_QueryInterface,
    iref_rect_AddRef,
    iref_rect_Release,
    /* IInspectable methods */
    iref_rect_GetIids,
    iref_rect_GetRuntimeClassName,
    iref_rect_GetTrustLevel,
    /* IReference<Rect> methods */
    iref_rect_get_Value,
};

DEFINE_IINSPECTABLE(property_value_statics, IPropertyValueStatics, struct property_value_statics, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateEmpty(IPropertyValueStatics *iface,
        IInspectable **property_value)
{
    TRACE("iface %p, property_value %p.\n", iface, property_value);

    if (!property_value)
        return E_POINTER;

    *property_value = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt8(IPropertyValueStatics *iface,
        BYTE value, IInspectable **property_value)
{
    TRACE("iface %p, value %#x, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_UInt8, irefs.byte_iface.lpVtbl, iref_byte_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInt16(IPropertyValueStatics *iface,
        INT16 value, IInspectable **property_value)
{
    TRACE("iface %p, value %d, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_Int16, irefs.int16_iface.lpVtbl, iref_int16_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt16(IPropertyValueStatics *iface,
        UINT16 value, IInspectable **property_value)
{
    TRACE("iface %p, value %u, property_value %p.\n", iface, value, property_value);
    return create_primitive_property_value(PropertyType_UInt16);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInt32(IPropertyValueStatics *iface,
        INT32 value, IInspectable **property_value)
{
    TRACE("iface %p, value %d, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_Int32, irefs.int32_iface.lpVtbl, iref_int32_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt32(IPropertyValueStatics *iface,
        UINT32 value, IInspectable **property_value)
{
    TRACE("iface %p, value %u, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_UInt32, irefs.uint32_iface.lpVtbl, iref_uint32_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInt64(IPropertyValueStatics *iface,
        INT64 value, IInspectable **property_value)
{
    TRACE("iface %p, value %I64d, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_Int64, irefs.int64_iface.lpVtbl, iref_int64_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt64(IPropertyValueStatics *iface,
        UINT64 value, IInspectable **property_value)
{
    TRACE("iface %p, value %I64u, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_UInt64, irefs.uint64_iface.lpVtbl, iref_uint64_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateSingle(IPropertyValueStatics *iface,
        FLOAT value, IInspectable **property_value)
{
    TRACE("iface %p, value %f, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_Single, irefs.float_iface.lpVtbl, iref_float_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateDouble(IPropertyValueStatics *iface,
        DOUBLE value, IInspectable **property_value)
{
    TRACE("iface %p, value %f, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_Double, irefs.double_iface.lpVtbl, iref_double_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateChar16(IPropertyValueStatics *iface,
        WCHAR value, IInspectable **property_value)
{
    TRACE("iface %p, value %s, property_value %p.\n", iface, wine_dbgstr_wn(&value, 1), property_value);
    return create_primitive_property_value(PropertyType_Char16);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateBoolean(IPropertyValueStatics *iface,
        boolean value, IInspectable **property_value)
{
    TRACE("iface %p, value %d, property_value %p.\n", iface, value, property_value);
    create_primitive_property_value_iref(PropertyType_Boolean, irefs.boolean_iface.lpVtbl, iref_boolean_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateString(IPropertyValueStatics *iface,
        HSTRING value_str, IInspectable **property_value)
{
    HSTRING value;
    HRESULT hr;

    TRACE("iface %p, value %s, property_value %p.\n", iface, debugstr_hstring(value_str), property_value);

    if (!property_value)
        return E_POINTER;

    if (FAILED(hr = WindowsDuplicateString(value_str, &value)))
    {
        *property_value = NULL;
        return hr;
    }

    create_primitive_property_value_iref(PropertyType_String, irefs.hstring_iface.lpVtbl, iref_hstring_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInspectable(IPropertyValueStatics *iface,
        IInspectable *value, IInspectable **property_value)
{
    FIXME("iface %p, value %p, property_value %p stub!\n", iface, value, property_value);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateGuid(IPropertyValueStatics *iface,
        GUID value, IInspectable **property_value)
{
    TRACE("iface %p, value %s, property_value %p.\n", iface, wine_dbgstr_guid(&value), property_value);
    create_primitive_property_value_iref(PropertyType_Guid, irefs.guid_iface.lpVtbl, iref_guid_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateDateTime(IPropertyValueStatics *iface,
        DateTime value, IInspectable **property_value)
{
    TRACE("iface %p, value %I64d, property_value %p.\n", iface, value.UniversalTime, property_value);
    create_primitive_property_value_iref(PropertyType_DateTime, irefs.datetime_iface.lpVtbl, iref_datetime_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateTimeSpan(IPropertyValueStatics *iface,
        TimeSpan value, IInspectable **property_value)
{
    TRACE("iface %p, value %I64d, property_value %p.\n", iface, value.Duration, property_value);
    create_primitive_property_value_iref(PropertyType_TimeSpan, irefs.timespan_iface.lpVtbl, iref_timespan_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreatePoint(IPropertyValueStatics *iface,
        Point value, IInspectable **property_value)
{
    TRACE("iface %p, value (%f, %f), property_value %p.\n", iface, value.X, value.Y, property_value);
    create_primitive_property_value_iref(PropertyType_Point, irefs.point_iface.lpVtbl, iref_point_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateSize(IPropertyValueStatics *iface,
        Size value, IInspectable **property_value)
{
    TRACE("iface %p, value (%fx%f), property_value %p.\n", iface, value.Width, value.Height, property_value);
    create_primitive_property_value_iref(PropertyType_Size, irefs.size_iface.lpVtbl, iref_size_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateRect(IPropertyValueStatics *iface,
        Rect value, IInspectable **property_value)
{
    TRACE("iface %p, value (%f, %f %fx%f), property_value %p.\n", iface, value.X, value.Y,
            value.Width, value.Height, property_value);
    create_primitive_property_value_iref(PropertyType_Rect, irefs.rect_iface.lpVtbl, iref_rect_vtbl);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt8Array(IPropertyValueStatics *iface,
        UINT32 value_size, BYTE *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_UInt8Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInt16Array(IPropertyValueStatics *iface,
        UINT32 value_size, INT16 *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_Int16Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt16Array(IPropertyValueStatics *iface,
        UINT32 value_size, UINT16 *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_UInt16Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInt32Array(IPropertyValueStatics *iface,
        UINT32 value_size, INT32 *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_Int32Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt32Array(IPropertyValueStatics *iface,
        UINT32 value_size, UINT32 *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_UInt32Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInt64Array(IPropertyValueStatics *iface,
        UINT32 value_size, INT64 *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_Int64Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateUInt64Array(IPropertyValueStatics *iface,
        UINT32 value_size, UINT64 *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_UInt64Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateSingleArray(IPropertyValueStatics *iface,
        UINT32 value_size, FLOAT *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_SingleArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateDoubleArray(IPropertyValueStatics *iface,
        UINT32 value_size, DOUBLE *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_DoubleArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateChar16Array(IPropertyValueStatics *iface,
        UINT32 value_size, WCHAR *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_Char16Array);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateBooleanArray(IPropertyValueStatics *iface,
        UINT32 value_size, boolean *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_BooleanArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateStringArray(IPropertyValueStatics *iface,
        UINT32 value_size, HSTRING *value, IInspectable **property_value)
{
    struct property_value *impl;
    HSTRING *new_value;
    unsigned int i;

    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);

    if (!property_value || (value_size && !value))
        return E_POINTER;

    impl = calloc(1, sizeof(*impl));
    if (!impl)
        return E_OUTOFMEMORY;

    new_value = value_size ? calloc(value_size, sizeof(HSTRING)) : NULL;
    if (value_size && !new_value)
    {
        free(impl);
        return E_OUTOFMEMORY;
    }

    for (i = 0; i < value_size; i++)
        WindowsDuplicateString(value[i], &new_value[i]);

    impl->IPropertyValue_iface.lpVtbl = &property_value_vtbl;
    impl->type = PropertyType_StringArray;
    impl->ref = 1;
    impl->value = new_value;
    impl->value_size = value_size;

    *property_value = (IInspectable *)&impl->IPropertyValue_iface;
    return S_OK;

}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateInspectableArray(IPropertyValueStatics *iface,
        UINT32 value_size, IInspectable **value, IInspectable **property_value)
{
    FIXME("iface %p, value_size %u, value %p, property_value %p stub!\n", iface, value_size, value, property_value);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateGuidArray(IPropertyValueStatics *iface,
        UINT32 value_size, GUID *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_GuidArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateDateTimeArray(IPropertyValueStatics *iface,
        UINT32 value_size, DateTime *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_DateTimeArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateTimeSpanArray(IPropertyValueStatics *iface,
        UINT32 value_size, TimeSpan *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_TimeSpanArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreatePointArray(IPropertyValueStatics *iface,
        UINT32 value_size, Point *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_PointArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateSizeArray(IPropertyValueStatics *iface,
        UINT32 value_size, Size *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_SizeArray);
}

static HRESULT STDMETHODCALLTYPE property_value_statics_CreateRectArray(IPropertyValueStatics *iface,
        UINT32 value_size, Rect *value, IInspectable **property_value)
{
    TRACE("iface %p, value_size %u, value %p, property_value %p.\n", iface, value_size, value, property_value);
    return create_primitive_property_value_array(PropertyType_RectArray);
}

static const struct IPropertyValueStaticsVtbl property_value_statics_vtbl =
{
    property_value_statics_QueryInterface,
    property_value_statics_AddRef,
    property_value_statics_Release,
    /* IInspectable methods */
    property_value_statics_GetIids,
    property_value_statics_GetRuntimeClassName,
    property_value_statics_GetTrustLevel,
    /* IPropertyValueStatics methods */
    property_value_statics_CreateEmpty,
    property_value_statics_CreateUInt8,
    property_value_statics_CreateInt16,
    property_value_statics_CreateUInt16,
    property_value_statics_CreateInt32,
    property_value_statics_CreateUInt32,
    property_value_statics_CreateInt64,
    property_value_statics_CreateUInt64,
    property_value_statics_CreateSingle,
    property_value_statics_CreateDouble,
    property_value_statics_CreateChar16,
    property_value_statics_CreateBoolean,
    property_value_statics_CreateString,
    property_value_statics_CreateInspectable,
    property_value_statics_CreateGuid,
    property_value_statics_CreateDateTime,
    property_value_statics_CreateTimeSpan,
    property_value_statics_CreatePoint,
    property_value_statics_CreateSize,
    property_value_statics_CreateRect,
    property_value_statics_CreateUInt8Array,
    property_value_statics_CreateInt16Array,
    property_value_statics_CreateUInt16Array,
    property_value_statics_CreateInt32Array,
    property_value_statics_CreateUInt32Array,
    property_value_statics_CreateInt64Array,
    property_value_statics_CreateUInt64Array,
    property_value_statics_CreateSingleArray,
    property_value_statics_CreateDoubleArray,
    property_value_statics_CreateChar16Array,
    property_value_statics_CreateBooleanArray,
    property_value_statics_CreateStringArray,
    property_value_statics_CreateInspectableArray,
    property_value_statics_CreateGuidArray,
    property_value_statics_CreateDateTimeArray,
    property_value_statics_CreateTimeSpanArray,
    property_value_statics_CreatePointArray,
    property_value_statics_CreateSizeArray,
    property_value_statics_CreateRectArray,
};

static struct property_value_statics property_value_statics =
{
    {&property_value_statics_factory_vtbl},
    {&property_value_statics_vtbl},
    1
};

IPropertyValueStatics *property_value_statics_iface = &property_value_statics.IPropertyValueStatics_iface;

/* =====================================================================
 * Windows.Foundation.GuidHelper
 * ===================================================================== */
struct guid_helper_statics
{
    IActivationFactory IActivationFactory_iface;
    IGuidHelperStatics IGuidHelperStatics_iface;
    LONG ref;
};

static inline struct guid_helper_statics *impl_from_guid_helper_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct guid_helper_statics, IActivationFactory_iface);
}

static HRESULT WINAPI guid_helper_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct guid_helper_statics *impl = impl_from_guid_helper_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IGuidHelperStatics))
    {
        *out = &impl->IGuidHelperStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI guid_helper_factory_AddRef(IActivationFactory *iface)
{
    struct guid_helper_statics *impl = impl_from_guid_helper_factory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI guid_helper_factory_Release(IActivationFactory *iface)
{
    struct guid_helper_statics *impl = impl_from_guid_helper_factory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI guid_helper_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IGuidHelperStatics;
    return S_OK;
}

static HRESULT WINAPI guid_helper_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(L"Windows.Foundation.GuidHelper",
                               ARRAY_SIZE(L"Windows.Foundation.GuidHelper") - 1, class_name);
}

static HRESULT WINAPI guid_helper_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI guid_helper_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl guid_helper_factory_vtbl =
{
    guid_helper_factory_QueryInterface,
    guid_helper_factory_AddRef,
    guid_helper_factory_Release,
    guid_helper_factory_GetIids,
    guid_helper_factory_GetRuntimeClassName,
    guid_helper_factory_GetTrustLevel,
    guid_helper_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(guid_helper_statics, IGuidHelperStatics, struct guid_helper_statics, IActivationFactory_iface)

static HRESULT WINAPI guid_helper_statics_CreateNewGuid(IGuidHelperStatics *iface, GUID *result)
{
    TRACE("iface %p, result %p.\n", iface, result);
    if (!result) return E_POINTER;
    return CoCreateGuid(result);
}

static HRESULT WINAPI guid_helper_statics_get_Empty(IGuidHelperStatics *iface, GUID *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_POINTER;
    memset(value, 0, sizeof(*value));
    return S_OK;
}

static HRESULT WINAPI guid_helper_statics_Equals(IGuidHelperStatics *iface, const GUID *target,
                                                 const GUID *value, boolean *result)
{
    TRACE("iface %p, target %s, value %s, result %p.\n",
          iface, debugstr_guid(target), debugstr_guid(value), result);
    if (!result) return E_POINTER;
    if (!target || !value)
    {
        *result = FALSE;
        return E_POINTER;
    }
    *result = IsEqualGUID(target, value) ? TRUE : FALSE;
    return S_OK;
}

static const struct IGuidHelperStaticsVtbl guid_helper_statics_vtbl =
{
    guid_helper_statics_QueryInterface,
    guid_helper_statics_AddRef,
    guid_helper_statics_Release,
    guid_helper_statics_GetIids,
    guid_helper_statics_GetRuntimeClassName,
    guid_helper_statics_GetTrustLevel,
    guid_helper_statics_CreateNewGuid,
    guid_helper_statics_get_Empty,
    guid_helper_statics_Equals,
};

static struct guid_helper_statics guid_helper_statics =
{
    {&guid_helper_factory_vtbl},
    {&guid_helper_statics_vtbl},
    1,
};

/* =====================================================================
 * Windows.System.Diagnostics.ProcessDiagnosticInfo
 * ===================================================================== */
static INT64 filetime_to_int64(FILETIME ft)
{
    return ((INT64)ft.dwHighDateTime << 32) | (UINT64)ft.dwLowDateTime;
}

/* --- ProcessCpuUsageReport --- */
struct process_cpu_usage_report
{
    IProcessCpuUsageReport IProcessCpuUsageReport_iface;
    LONG ref;
    INT64 kernel_time;
    INT64 user_time;
};

static inline struct process_cpu_usage_report *impl_from_cpu_report(IProcessCpuUsageReport *iface)
{
    return CONTAINING_RECORD(iface, struct process_cpu_usage_report, IProcessCpuUsageReport_iface);
}

static HRESULT WINAPI cpu_report_QueryInterface(IProcessCpuUsageReport *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessCpuUsageReport))
    {
        *out = iface;
        IProcessCpuUsageReport_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cpu_report_AddRef(IProcessCpuUsageReport *iface)
{
    return InterlockedIncrement(&impl_from_cpu_report(iface)->ref);
}

static ULONG WINAPI cpu_report_Release(IProcessCpuUsageReport *iface)
{
    struct process_cpu_usage_report *impl = impl_from_cpu_report(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI cpu_report_GetIids(IProcessCpuUsageReport *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessCpuUsageReport;
    return S_OK;
}

static HRESULT WINAPI cpu_report_GetRuntimeClassName(IProcessCpuUsageReport *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessCpuUsageReport";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI cpu_report_GetTrustLevel(IProcessCpuUsageReport *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cpu_report_get_KernelTime(IProcessCpuUsageReport *iface, TimeSpan *value)
{
    if (!value) return E_POINTER;
    value->Duration = impl_from_cpu_report(iface)->kernel_time;
    return S_OK;
}

static HRESULT WINAPI cpu_report_get_UserTime(IProcessCpuUsageReport *iface, TimeSpan *value)
{
    if (!value) return E_POINTER;
    value->Duration = impl_from_cpu_report(iface)->user_time;
    return S_OK;
}

static const struct IProcessCpuUsageReportVtbl cpu_report_vtbl =
{
    cpu_report_QueryInterface,
    cpu_report_AddRef,
    cpu_report_Release,
    cpu_report_GetIids,
    cpu_report_GetRuntimeClassName,
    cpu_report_GetTrustLevel,
    cpu_report_get_KernelTime,
    cpu_report_get_UserTime,
};

/* --- ProcessCpuUsage --- */
struct process_cpu_usage
{
    IProcessCpuUsage IProcessCpuUsage_iface;
    LONG ref;
    DWORD pid;
};

static inline struct process_cpu_usage *impl_from_cpu_usage(IProcessCpuUsage *iface)
{
    return CONTAINING_RECORD(iface, struct process_cpu_usage, IProcessCpuUsage_iface);
}

static HRESULT WINAPI cpu_usage_QueryInterface(IProcessCpuUsage *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessCpuUsage))
    {
        *out = iface;
        IProcessCpuUsage_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cpu_usage_AddRef(IProcessCpuUsage *iface)
{
    return InterlockedIncrement(&impl_from_cpu_usage(iface)->ref);
}

static ULONG WINAPI cpu_usage_Release(IProcessCpuUsage *iface)
{
    struct process_cpu_usage *impl = impl_from_cpu_usage(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI cpu_usage_GetIids(IProcessCpuUsage *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessCpuUsage;
    return S_OK;
}

static HRESULT WINAPI cpu_usage_GetRuntimeClassName(IProcessCpuUsage *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessCpuUsage";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI cpu_usage_GetTrustLevel(IProcessCpuUsage *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cpu_usage_GetReport(IProcessCpuUsage *iface, IProcessCpuUsageReport **value)
{
    struct process_cpu_usage *impl = impl_from_cpu_usage(iface);
    struct process_cpu_usage_report *rep;
    FILETIME ct = {0}, et = {0}, kt = {0}, ut = {0};
    HANDLE proc;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(rep = calloc(1, sizeof(*rep)))) return E_OUTOFMEMORY;
    rep->IProcessCpuUsageReport_iface.lpVtbl = &cpu_report_vtbl;
    rep->ref = 1;

    if (impl->pid == GetCurrentProcessId())
        GetProcessTimes(GetCurrentProcess(), &ct, &et, &kt, &ut);
    else if ((proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, impl->pid)))
    {
        GetProcessTimes(proc, &ct, &et, &kt, &ut);
        CloseHandle(proc);
    }
    rep->kernel_time = filetime_to_int64(kt);
    rep->user_time = filetime_to_int64(ut);
    *value = &rep->IProcessCpuUsageReport_iface;
    return S_OK;
}

static const struct IProcessCpuUsageVtbl cpu_usage_vtbl =
{
    cpu_usage_QueryInterface,
    cpu_usage_AddRef,
    cpu_usage_Release,
    cpu_usage_GetIids,
    cpu_usage_GetRuntimeClassName,
    cpu_usage_GetTrustLevel,
    cpu_usage_GetReport,
};

/* --- ProcessDiskUsageReport --- */
struct process_disk_usage_report
{
    IProcessDiskUsageReport IProcessDiskUsageReport_iface;
    LONG ref;
    IO_COUNTERS counters;
};

static inline struct process_disk_usage_report *impl_from_disk_report(IProcessDiskUsageReport *iface)
{
    return CONTAINING_RECORD(iface, struct process_disk_usage_report, IProcessDiskUsageReport_iface);
}

static HRESULT WINAPI disk_report_QueryInterface(IProcessDiskUsageReport *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessDiskUsageReport))
    {
        *out = iface;
        IProcessDiskUsageReport_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI disk_report_AddRef(IProcessDiskUsageReport *iface)
{
    return InterlockedIncrement(&impl_from_disk_report(iface)->ref);
}

static ULONG WINAPI disk_report_Release(IProcessDiskUsageReport *iface)
{
    struct process_disk_usage_report *impl = impl_from_disk_report(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI disk_report_GetIids(IProcessDiskUsageReport *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessDiskUsageReport;
    return S_OK;
}

static HRESULT WINAPI disk_report_GetRuntimeClassName(IProcessDiskUsageReport *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessDiskUsageReport";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI disk_report_GetTrustLevel(IProcessDiskUsageReport *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI disk_report_get_ReadOperationCount(IProcessDiskUsageReport *iface, INT64 *v)
{
    if (!v) return E_POINTER;
    *v = (INT64)impl_from_disk_report(iface)->counters.ReadOperationCount;
    return S_OK;
}

static HRESULT WINAPI disk_report_get_WriteOperationCount(IProcessDiskUsageReport *iface, INT64 *v)
{
    if (!v) return E_POINTER;
    *v = (INT64)impl_from_disk_report(iface)->counters.WriteOperationCount;
    return S_OK;
}

static HRESULT WINAPI disk_report_get_OtherOperationCount(IProcessDiskUsageReport *iface, INT64 *v)
{
    if (!v) return E_POINTER;
    *v = (INT64)impl_from_disk_report(iface)->counters.OtherOperationCount;
    return S_OK;
}

static HRESULT WINAPI disk_report_get_BytesReadCount(IProcessDiskUsageReport *iface, INT64 *v)
{
    if (!v) return E_POINTER;
    *v = (INT64)impl_from_disk_report(iface)->counters.ReadTransferCount;
    return S_OK;
}

static HRESULT WINAPI disk_report_get_BytesWrittenCount(IProcessDiskUsageReport *iface, INT64 *v)
{
    if (!v) return E_POINTER;
    *v = (INT64)impl_from_disk_report(iface)->counters.WriteTransferCount;
    return S_OK;
}

static HRESULT WINAPI disk_report_get_OtherBytesCount(IProcessDiskUsageReport *iface, INT64 *v)
{
    if (!v) return E_POINTER;
    *v = (INT64)impl_from_disk_report(iface)->counters.OtherTransferCount;
    return S_OK;
}

static const struct IProcessDiskUsageReportVtbl disk_report_vtbl =
{
    disk_report_QueryInterface,
    disk_report_AddRef,
    disk_report_Release,
    disk_report_GetIids,
    disk_report_GetRuntimeClassName,
    disk_report_GetTrustLevel,
    disk_report_get_ReadOperationCount,
    disk_report_get_WriteOperationCount,
    disk_report_get_OtherOperationCount,
    disk_report_get_BytesReadCount,
    disk_report_get_BytesWrittenCount,
    disk_report_get_OtherBytesCount,
};

/* --- ProcessDiskUsage --- */
struct process_disk_usage
{
    IProcessDiskUsage IProcessDiskUsage_iface;
    LONG ref;
    DWORD pid;
};

static inline struct process_disk_usage *impl_from_disk_usage(IProcessDiskUsage *iface)
{
    return CONTAINING_RECORD(iface, struct process_disk_usage, IProcessDiskUsage_iface);
}

static HRESULT WINAPI disk_usage_QueryInterface(IProcessDiskUsage *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessDiskUsage))
    {
        *out = iface;
        IProcessDiskUsage_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI disk_usage_AddRef(IProcessDiskUsage *iface)
{
    return InterlockedIncrement(&impl_from_disk_usage(iface)->ref);
}

static ULONG WINAPI disk_usage_Release(IProcessDiskUsage *iface)
{
    struct process_disk_usage *impl = impl_from_disk_usage(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI disk_usage_GetIids(IProcessDiskUsage *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessDiskUsage;
    return S_OK;
}

static HRESULT WINAPI disk_usage_GetRuntimeClassName(IProcessDiskUsage *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessDiskUsage";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI disk_usage_GetTrustLevel(IProcessDiskUsage *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI disk_usage_GetReport(IProcessDiskUsage *iface, IProcessDiskUsageReport **value)
{
    struct process_disk_usage *impl = impl_from_disk_usage(iface);
    struct process_disk_usage_report *rep;
    HANDLE proc;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(rep = calloc(1, sizeof(*rep)))) return E_OUTOFMEMORY;
    rep->IProcessDiskUsageReport_iface.lpVtbl = &disk_report_vtbl;
    rep->ref = 1;

    if (impl->pid == GetCurrentProcessId())
        GetProcessIoCounters(GetCurrentProcess(), &rep->counters);
    else if ((proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, impl->pid)))
    {
        GetProcessIoCounters(proc, &rep->counters);
        CloseHandle(proc);
    }
    *value = &rep->IProcessDiskUsageReport_iface;
    return S_OK;
}

static const struct IProcessDiskUsageVtbl disk_usage_vtbl =
{
    disk_usage_QueryInterface,
    disk_usage_AddRef,
    disk_usage_Release,
    disk_usage_GetIids,
    disk_usage_GetRuntimeClassName,
    disk_usage_GetTrustLevel,
    disk_usage_GetReport,
};

/* --- ProcessMemoryUsageReport --- */
struct process_memory_usage_report
{
    IProcessMemoryUsageReport IProcessMemoryUsageReport_iface;
    LONG ref;
    PROCESS_MEMORY_COUNTERS pmc;
};

static inline struct process_memory_usage_report *impl_from_mem_report(IProcessMemoryUsageReport *iface)
{
    return CONTAINING_RECORD(iface, struct process_memory_usage_report, IProcessMemoryUsageReport_iface);
}

static HRESULT WINAPI mem_report_QueryInterface(IProcessMemoryUsageReport *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessMemoryUsageReport))
    {
        *out = iface;
        IProcessMemoryUsageReport_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mem_report_AddRef(IProcessMemoryUsageReport *iface)
{
    return InterlockedIncrement(&impl_from_mem_report(iface)->ref);
}

static ULONG WINAPI mem_report_Release(IProcessMemoryUsageReport *iface)
{
    struct process_memory_usage_report *impl = impl_from_mem_report(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI mem_report_GetIids(IProcessMemoryUsageReport *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessMemoryUsageReport;
    return S_OK;
}

static HRESULT WINAPI mem_report_GetRuntimeClassName(IProcessMemoryUsageReport *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessMemoryUsageReport";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI mem_report_GetTrustLevel(IProcessMemoryUsageReport *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_NonPagedPoolSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.QuotaNonPagedPoolUsage;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PageFaultCount(IProcessMemoryUsageReport *iface, UINT32 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.PageFaultCount;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PageFileSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.PagefileUsage;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PagedPoolSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.QuotaPagedPoolUsage;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PeakNonPagedPoolSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.QuotaPeakNonPagedPoolUsage;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PeakPageFileSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.PeakPagefileUsage;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PeakPagedPoolSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.QuotaPeakPagedPoolUsage;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PeakVirtualMemorySizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.PeakWorkingSetSize;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PeakWorkingSetSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.PeakWorkingSetSize;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_PrivatePageCount(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.PagefileUsage;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_VirtualMemorySizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.WorkingSetSize;
    return S_OK;
}

static HRESULT WINAPI mem_report_get_WorkingSetSizeInBytes(IProcessMemoryUsageReport *iface, UINT64 *v)
{
    if (!v) return E_POINTER;
    *v = impl_from_mem_report(iface)->pmc.WorkingSetSize;
    return S_OK;
}

static const struct IProcessMemoryUsageReportVtbl mem_report_vtbl =
{
    mem_report_QueryInterface,
    mem_report_AddRef,
    mem_report_Release,
    mem_report_GetIids,
    mem_report_GetRuntimeClassName,
    mem_report_GetTrustLevel,
    mem_report_get_NonPagedPoolSizeInBytes,
    mem_report_get_PageFaultCount,
    mem_report_get_PageFileSizeInBytes,
    mem_report_get_PagedPoolSizeInBytes,
    mem_report_get_PeakNonPagedPoolSizeInBytes,
    mem_report_get_PeakPageFileSizeInBytes,
    mem_report_get_PeakPagedPoolSizeInBytes,
    mem_report_get_PeakVirtualMemorySizeInBytes,
    mem_report_get_PeakWorkingSetSizeInBytes,
    mem_report_get_PrivatePageCount,
    mem_report_get_VirtualMemorySizeInBytes,
    mem_report_get_WorkingSetSizeInBytes,
};

/* --- ProcessMemoryUsage --- */
struct process_memory_usage
{
    IProcessMemoryUsage IProcessMemoryUsage_iface;
    LONG ref;
    DWORD pid;
};

static inline struct process_memory_usage *impl_from_mem_usage(IProcessMemoryUsage *iface)
{
    return CONTAINING_RECORD(iface, struct process_memory_usage, IProcessMemoryUsage_iface);
}

static HRESULT WINAPI mem_usage_QueryInterface(IProcessMemoryUsage *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessMemoryUsage))
    {
        *out = iface;
        IProcessMemoryUsage_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mem_usage_AddRef(IProcessMemoryUsage *iface)
{
    return InterlockedIncrement(&impl_from_mem_usage(iface)->ref);
}

static ULONG WINAPI mem_usage_Release(IProcessMemoryUsage *iface)
{
    struct process_memory_usage *impl = impl_from_mem_usage(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI mem_usage_GetIids(IProcessMemoryUsage *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessMemoryUsage;
    return S_OK;
}

static HRESULT WINAPI mem_usage_GetRuntimeClassName(IProcessMemoryUsage *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessMemoryUsage";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI mem_usage_GetTrustLevel(IProcessMemoryUsage *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mem_usage_GetReport(IProcessMemoryUsage *iface, IProcessMemoryUsageReport **value)
{
    struct process_memory_usage *impl = impl_from_mem_usage(iface);
    struct process_memory_usage_report *rep;
    HANDLE proc;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(rep = calloc(1, sizeof(*rep)))) return E_OUTOFMEMORY;
    rep->IProcessMemoryUsageReport_iface.lpVtbl = &mem_report_vtbl;
    rep->ref = 1;
    rep->pmc.cb = sizeof(rep->pmc);

    if (impl->pid == GetCurrentProcessId())
        GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&rep->pmc, sizeof(rep->pmc));
    else if ((proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, impl->pid)))
    {
        GetProcessMemoryInfo(proc, (PROCESS_MEMORY_COUNTERS *)&rep->pmc, sizeof(rep->pmc));
        CloseHandle(proc);
    }
    *value = &rep->IProcessMemoryUsageReport_iface;
    return S_OK;
}

static const struct IProcessMemoryUsageVtbl mem_usage_vtbl =
{
    mem_usage_QueryInterface,
    mem_usage_AddRef,
    mem_usage_Release,
    mem_usage_GetIids,
    mem_usage_GetRuntimeClassName,
    mem_usage_GetTrustLevel,
    mem_usage_GetReport,
};

/* --- ProcessDiagnosticInfo instance --- */
struct process_diagnostic_info
{
    IProcessDiagnosticInfo IProcessDiagnosticInfo_iface;
    IProcessDiagnosticInfo2 IProcessDiagnosticInfo2_iface;
    LONG ref;
    DWORD pid;
    HSTRING exe_name;
    INT64 start_time;
};

static inline struct process_diagnostic_info *impl_from_pdi(IProcessDiagnosticInfo *iface)
{
    return CONTAINING_RECORD(iface, struct process_diagnostic_info, IProcessDiagnosticInfo_iface);
}

static HRESULT WINAPI pdi_QueryInterface(IProcessDiagnosticInfo *iface, REFIID iid, void **out)
{
    struct process_diagnostic_info *impl = impl_from_pdi(iface);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessDiagnosticInfo))
    {
        *out = &impl->IProcessDiagnosticInfo_iface;
        IProcessDiagnosticInfo_AddRef(iface);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IProcessDiagnosticInfo2))
    {
        *out = &impl->IProcessDiagnosticInfo2_iface;
        IProcessDiagnosticInfo_AddRef(iface);
        return S_OK;
    }
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pdi_AddRef(IProcessDiagnosticInfo *iface)
{
    return InterlockedIncrement(&impl_from_pdi(iface)->ref);
}

static ULONG WINAPI pdi_Release(IProcessDiagnosticInfo *iface)
{
    struct process_diagnostic_info *impl = impl_from_pdi(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        WindowsDeleteString(impl->exe_name);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI pdi_GetIids(IProcessDiagnosticInfo *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 2;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessDiagnosticInfo;
    (*iids)[1] = IID_IProcessDiagnosticInfo2;
    return S_OK;
}

static HRESULT WINAPI pdi_GetRuntimeClassName(IProcessDiagnosticInfo *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessDiagnosticInfo";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI pdi_GetTrustLevel(IProcessDiagnosticInfo *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdi_get_ProcessId(IProcessDiagnosticInfo *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_pdi(iface)->pid;
    return S_OK;
}

static HRESULT WINAPI pdi_get_ExecutableFileName(IProcessDiagnosticInfo *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString(impl_from_pdi(iface)->exe_name, value);
}

static HRESULT WINAPI pdi_get_Parent(IProcessDiagnosticInfo *iface, IProcessDiagnosticInfo **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI pdi_get_ProcessStartTime(IProcessDiagnosticInfo *iface, DateTime *value)
{
    if (!value) return E_POINTER;
    value->UniversalTime = impl_from_pdi(iface)->start_time;
    return S_OK;
}

static HRESULT WINAPI pdi_get_DiskUsage(IProcessDiagnosticInfo *iface, IProcessDiskUsage **value)
{
    struct process_disk_usage *u;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(u = calloc(1, sizeof(*u)))) return E_OUTOFMEMORY;
    u->IProcessDiskUsage_iface.lpVtbl = &disk_usage_vtbl;
    u->ref = 1;
    u->pid = impl_from_pdi(iface)->pid;
    *value = &u->IProcessDiskUsage_iface;
    return S_OK;
}

static HRESULT WINAPI pdi_get_MemoryUsage(IProcessDiagnosticInfo *iface, IProcessMemoryUsage **value)
{
    struct process_memory_usage *u;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(u = calloc(1, sizeof(*u)))) return E_OUTOFMEMORY;
    u->IProcessMemoryUsage_iface.lpVtbl = &mem_usage_vtbl;
    u->ref = 1;
    u->pid = impl_from_pdi(iface)->pid;
    *value = &u->IProcessMemoryUsage_iface;
    return S_OK;
}

static HRESULT WINAPI pdi_get_CpuUsage(IProcessDiagnosticInfo *iface, IProcessCpuUsage **value)
{
    struct process_cpu_usage *u;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(u = calloc(1, sizeof(*u)))) return E_OUTOFMEMORY;
    u->IProcessCpuUsage_iface.lpVtbl = &cpu_usage_vtbl;
    u->ref = 1;
    u->pid = impl_from_pdi(iface)->pid;
    *value = &u->IProcessCpuUsage_iface;
    return S_OK;
}

static const struct IProcessDiagnosticInfoVtbl pdi_vtbl =
{
    pdi_QueryInterface,
    pdi_AddRef,
    pdi_Release,
    pdi_GetIids,
    pdi_GetRuntimeClassName,
    pdi_GetTrustLevel,
    pdi_get_ProcessId,
    pdi_get_ExecutableFileName,
    pdi_get_Parent,
    pdi_get_ProcessStartTime,
    pdi_get_DiskUsage,
    pdi_get_MemoryUsage,
    pdi_get_CpuUsage,
};

DEFINE_IINSPECTABLE(pdi2, IProcessDiagnosticInfo2, struct process_diagnostic_info, IProcessDiagnosticInfo_iface)

static HRESULT WINAPI pdi2_GetAppDiagnosticInfos(IProcessDiagnosticInfo2 *iface, IInspectable **result)
{
    FIXME("iface %p, result %p stub!\n", iface, result);
    if (!result) return E_POINTER;
    *result = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI pdi2_get_IsPackaged(IProcessDiagnosticInfo2 *iface, boolean *value)
{
    struct process_diagnostic_info *impl = impl_from_IProcessDiagnosticInfo2(iface);
    UINT32 len = 0;

    if (!value) return E_POINTER;
    *value = FALSE;
    if (impl->pid == GetCurrentProcessId())
    {
        LONG rc = GetCurrentPackageFullName(&len, NULL);
        *value = (rc == ERROR_INSUFFICIENT_BUFFER || rc == ERROR_SUCCESS);
    }
    return S_OK;
}

static const struct IProcessDiagnosticInfo2Vtbl pdi2_vtbl =
{
    pdi2_QueryInterface,
    pdi2_AddRef,
    pdi2_Release,
    pdi2_GetIids,
    pdi2_GetRuntimeClassName,
    pdi2_GetTrustLevel,
    pdi2_GetAppDiagnosticInfos,
    pdi2_get_IsPackaged,
};

static HRESULT pdi_create_for_pid(DWORD pid, IProcessDiagnosticInfo **out)
{
    struct process_diagnostic_info *impl;
    WCHAR path[MAX_PATH] = {0};
    const WCHAR *base = L"";
    FILETIME ct = {0}, et = {0}, kt = {0}, ut = {0};

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IProcessDiagnosticInfo_iface.lpVtbl = &pdi_vtbl;
    impl->IProcessDiagnosticInfo2_iface.lpVtbl = &pdi2_vtbl;
    impl->ref = 1;
    impl->pid = pid;

    if (pid == GetCurrentProcessId())
    {
        if (GetModuleFileNameW(NULL, path, ARRAY_SIZE(path)))
        {
            const WCHAR *slash = wcsrchr(path, '\\');
            base = slash ? slash + 1 : path;
        }
        GetProcessTimes(GetCurrentProcess(), &ct, &et, &kt, &ut);
    }
    else
    {
        DWORD plen = ARRAY_SIZE(path);
        HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!proc)
        {
            free(impl);
            *out = NULL;
            return S_OK;
        }
        if (QueryFullProcessImageNameW(proc, 0, path, &plen))
        {
            const WCHAR *slash = wcsrchr(path, '\\');
            base = slash ? slash + 1 : path;
        }
        GetProcessTimes(proc, &ct, &et, &kt, &ut);
        CloseHandle(proc);
    }

    WindowsCreateString(base, wcslen(base), &impl->exe_name);
    impl->start_time = filetime_to_int64(ct);
    *out = &impl->IProcessDiagnosticInfo_iface;
    return S_OK;
}

/* --- IVectorView<ProcessDiagnosticInfo*> / IIterator<ProcessDiagnosticInfo*> --- */
struct pdi_iterator
{
    IIterator_IProcessDiagnosticInfo IIterator_iface;
    LONG ref;
    IProcessDiagnosticInfo *item;
    UINT32 pos;
};

static inline struct pdi_iterator *impl_from_pdi_iter(IIterator_IProcessDiagnosticInfo *iface)
{
    return CONTAINING_RECORD(iface, struct pdi_iterator, IIterator_iface);
}

static HRESULT WINAPI pdi_iter_QueryInterface(IIterator_IProcessDiagnosticInfo *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_IProcessDiagnosticInfo))
    {
        *out = iface;
        IIterator_IProcessDiagnosticInfo_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pdi_iter_AddRef(IIterator_IProcessDiagnosticInfo *iface)
{
    return InterlockedIncrement(&impl_from_pdi_iter(iface)->ref);
}

static ULONG WINAPI pdi_iter_Release(IIterator_IProcessDiagnosticInfo *iface)
{
    struct pdi_iterator *impl = impl_from_pdi_iter(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->item) IProcessDiagnosticInfo_Release(impl->item);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI pdi_iter_GetIids(IIterator_IProcessDiagnosticInfo *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IIterator_IProcessDiagnosticInfo;
    return S_OK;
}

static HRESULT WINAPI pdi_iter_GetRuntimeClassName(IIterator_IProcessDiagnosticInfo *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.Foundation.Collections.IIterator`1<Windows.System.Diagnostics.ProcessDiagnosticInfo>";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI pdi_iter_GetTrustLevel(IIterator_IProcessDiagnosticInfo *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdi_iter_get_Current(IIterator_IProcessDiagnosticInfo *iface, IProcessDiagnosticInfo **value)
{
    struct pdi_iterator *impl = impl_from_pdi_iter(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (!impl->item || impl->pos > 0) return E_BOUNDS;
    *value = impl->item;
    IProcessDiagnosticInfo_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI pdi_iter_get_HasCurrent(IIterator_IProcessDiagnosticInfo *iface, boolean *value)
{
    struct pdi_iterator *impl = impl_from_pdi_iter(iface);
    if (!value) return E_POINTER;
    *value = (impl->item && impl->pos == 0) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI pdi_iter_MoveNext(IIterator_IProcessDiagnosticInfo *iface, boolean *value)
{
    struct pdi_iterator *impl = impl_from_pdi_iter(iface);
    if (!value) return E_POINTER;
    if (impl->item && impl->pos == 0) impl->pos = 1;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI pdi_iter_GetMany(IIterator_IProcessDiagnosticInfo *iface, UINT32 size,
                                       IProcessDiagnosticInfo **items, UINT32 *count)
{
    struct pdi_iterator *impl = impl_from_pdi_iter(iface);
    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    if (size && impl->item && impl->pos == 0)
    {
        items[0] = impl->item;
        IProcessDiagnosticInfo_AddRef(items[0]);
        impl->pos = 1;
        *count = 1;
    }
    return S_OK;
}

static const struct IIterator_IProcessDiagnosticInfoVtbl pdi_iter_vtbl =
{
    pdi_iter_QueryInterface,
    pdi_iter_AddRef,
    pdi_iter_Release,
    pdi_iter_GetIids,
    pdi_iter_GetRuntimeClassName,
    pdi_iter_GetTrustLevel,
    pdi_iter_get_Current,
    pdi_iter_get_HasCurrent,
    pdi_iter_MoveNext,
    pdi_iter_GetMany,
};

struct pdi_vector_view
{
    IVectorView_IProcessDiagnosticInfo IVectorView_iface;
    IIterable_IProcessDiagnosticInfo IIterable_iface;
    LONG ref;
    IProcessDiagnosticInfo *item;
};

static inline struct pdi_vector_view *impl_from_pdi_vv(IVectorView_IProcessDiagnosticInfo *iface)
{
    return CONTAINING_RECORD(iface, struct pdi_vector_view, IVectorView_iface);
}

static HRESULT WINAPI pdi_vv_QueryInterface(IVectorView_IProcessDiagnosticInfo *iface, REFIID iid, void **out)
{
    struct pdi_vector_view *impl = impl_from_pdi_vv(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_IProcessDiagnosticInfo))
    {
        *out = &impl->IVectorView_iface;
        IVectorView_IProcessDiagnosticInfo_AddRef(iface);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IProcessDiagnosticInfo))
    {
        *out = &impl->IIterable_iface;
        IVectorView_IProcessDiagnosticInfo_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pdi_vv_AddRef(IVectorView_IProcessDiagnosticInfo *iface)
{
    return InterlockedIncrement(&impl_from_pdi_vv(iface)->ref);
}

static ULONG WINAPI pdi_vv_Release(IVectorView_IProcessDiagnosticInfo *iface)
{
    struct pdi_vector_view *impl = impl_from_pdi_vv(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->item) IProcessDiagnosticInfo_Release(impl->item);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI pdi_vv_GetIids(IVectorView_IProcessDiagnosticInfo *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 2;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IVectorView_IProcessDiagnosticInfo;
    (*iids)[1] = IID_IIterable_IProcessDiagnosticInfo;
    return S_OK;
}

static HRESULT WINAPI pdi_vv_GetRuntimeClassName(IVectorView_IProcessDiagnosticInfo *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.System.Diagnostics.ProcessDiagnosticInfo>";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI pdi_vv_GetTrustLevel(IVectorView_IProcessDiagnosticInfo *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdi_vv_GetAt(IVectorView_IProcessDiagnosticInfo *iface, UINT32 index, IProcessDiagnosticInfo **value)
{
    struct pdi_vector_view *impl = impl_from_pdi_vv(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (!impl->item || index != 0) return E_BOUNDS;
    *value = impl->item;
    IProcessDiagnosticInfo_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI pdi_vv_get_Size(IVectorView_IProcessDiagnosticInfo *iface, UINT32 *value)
{
    struct pdi_vector_view *impl = impl_from_pdi_vv(iface);
    if (!value) return E_POINTER;
    *value = impl->item ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI pdi_vv_IndexOf(IVectorView_IProcessDiagnosticInfo *iface, IProcessDiagnosticInfo *element,
                                     UINT32 *index, boolean *found)
{
    struct pdi_vector_view *impl = impl_from_pdi_vv(iface);
    if (index) *index = 0;
    if (!found) return E_POINTER;
    *found = (impl->item && element == impl->item) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI pdi_vv_GetMany(IVectorView_IProcessDiagnosticInfo *iface, UINT32 start_index, UINT32 size,
                                     IProcessDiagnosticInfo **items, UINT32 *count)
{
    struct pdi_vector_view *impl = impl_from_pdi_vv(iface);
    if (!count) return E_POINTER;
    *count = 0;
    if (size && !items) return E_POINTER;
    if (start_index == 0 && size > 0 && impl->item)
    {
        items[0] = impl->item;
        IProcessDiagnosticInfo_AddRef(items[0]);
        *count = 1;
    }
    return S_OK;
}

static const struct IVectorView_IProcessDiagnosticInfoVtbl pdi_vv_vtbl =
{
    pdi_vv_QueryInterface,
    pdi_vv_AddRef,
    pdi_vv_Release,
    pdi_vv_GetIids,
    pdi_vv_GetRuntimeClassName,
    pdi_vv_GetTrustLevel,
    pdi_vv_GetAt,
    pdi_vv_get_Size,
    pdi_vv_IndexOf,
    pdi_vv_GetMany,
};

DEFINE_IINSPECTABLE_(pdi_vv_iterable, IIterable_IProcessDiagnosticInfo, struct pdi_vector_view,
                     impl_from_pdi_vv_iter, IIterable_iface, &impl->IVectorView_iface)

static HRESULT WINAPI pdi_vv_iterable_First(IIterable_IProcessDiagnosticInfo *iface,
                                            IIterator_IProcessDiagnosticInfo **first)
{
    struct pdi_vector_view *impl = impl_from_pdi_vv_iter(iface);
    struct pdi_iterator *iter;

    if (!first) return E_POINTER;
    *first = NULL;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->IIterator_iface.lpVtbl = &pdi_iter_vtbl;
    iter->ref = 1;
    iter->item = impl->item;
    if (iter->item) IProcessDiagnosticInfo_AddRef(iter->item);
    *first = &iter->IIterator_iface;
    return S_OK;
}

static const struct IIterable_IProcessDiagnosticInfoVtbl pdi_vv_iter_vtbl =
{
    pdi_vv_iterable_QueryInterface,
    pdi_vv_iterable_AddRef,
    pdi_vv_iterable_Release,
    pdi_vv_iterable_GetIids,
    pdi_vv_iterable_GetRuntimeClassName,
    pdi_vv_iterable_GetTrustLevel,
    pdi_vv_iterable_First,
};

/* --- ProcessDiagnosticInfo Statics --- */
struct process_diagnostic_info_statics
{
    IActivationFactory IActivationFactory_iface;
    IProcessDiagnosticInfoStatics IProcessDiagnosticInfoStatics_iface;
    IProcessDiagnosticInfoStatics2 IProcessDiagnosticInfoStatics2_iface;
    LONG ref;
};

static inline struct process_diagnostic_info_statics *impl_from_pdi_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct process_diagnostic_info_statics, IActivationFactory_iface);
}

static HRESULT WINAPI pdi_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct process_diagnostic_info_statics *impl = impl_from_pdi_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IProcessDiagnosticInfoStatics))
    {
        *out = &impl->IProcessDiagnosticInfoStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IProcessDiagnosticInfoStatics2))
    {
        *out = &impl->IProcessDiagnosticInfoStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pdi_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_pdi_factory(iface)->ref);
}

static ULONG WINAPI pdi_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_pdi_factory(iface)->ref);
}

static HRESULT WINAPI pdi_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 2;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IProcessDiagnosticInfoStatics;
    (*iids)[1] = IID_IProcessDiagnosticInfoStatics2;
    return S_OK;
}

static HRESULT WINAPI pdi_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.ProcessDiagnosticInfo";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI pdi_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdi_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl pdi_factory_vtbl =
{
    pdi_factory_QueryInterface,
    pdi_factory_AddRef,
    pdi_factory_Release,
    pdi_factory_GetIids,
    pdi_factory_GetRuntimeClassName,
    pdi_factory_GetTrustLevel,
    pdi_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(pdi_statics, IProcessDiagnosticInfoStatics, struct process_diagnostic_info_statics, IActivationFactory_iface)

static HRESULT WINAPI pdi_statics_GetForProcesses(IProcessDiagnosticInfoStatics *iface,
                                                  IVectorView_IProcessDiagnosticInfo **processes)
{
    struct pdi_vector_view *vv;
    HRESULT hr;

    TRACE("iface %p, processes %p.\n", iface, processes);
    if (!processes) return E_POINTER;
    *processes = NULL;

    if (!(vv = calloc(1, sizeof(*vv)))) return E_OUTOFMEMORY;
    vv->IVectorView_iface.lpVtbl = &pdi_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &pdi_vv_iter_vtbl;
    vv->ref = 1;
    if (FAILED(hr = pdi_create_for_pid(GetCurrentProcessId(), &vv->item)))
    {
        free(vv);
        return hr;
    }
    *processes = &vv->IVectorView_iface;
    return S_OK;
}

static HRESULT WINAPI pdi_statics_GetForCurrentProcess(IProcessDiagnosticInfoStatics *iface,
                                                       IProcessDiagnosticInfo **process)
{
    TRACE("iface %p, process %p.\n", iface, process);
    if (!process) return E_POINTER;
    *process = NULL;
    return pdi_create_for_pid(GetCurrentProcessId(), process);
}

static const struct IProcessDiagnosticInfoStaticsVtbl pdi_statics_vtbl =
{
    pdi_statics_QueryInterface,
    pdi_statics_AddRef,
    pdi_statics_Release,
    pdi_statics_GetIids,
    pdi_statics_GetRuntimeClassName,
    pdi_statics_GetTrustLevel,
    pdi_statics_GetForProcesses,
    pdi_statics_GetForCurrentProcess,
};

DEFINE_IINSPECTABLE(pdi_statics2, IProcessDiagnosticInfoStatics2, struct process_diagnostic_info_statics, IActivationFactory_iface)

static HRESULT WINAPI pdi_statics2_TryGetForProcessId(IProcessDiagnosticInfoStatics2 *iface,
                                                      UINT32 process_id, IProcessDiagnosticInfo **result)
{
    TRACE("iface %p, process_id %u, result %p.\n", iface, process_id, result);
    if (!result) return E_POINTER;
    *result = NULL;
    return pdi_create_for_pid(process_id, result);
}

static const struct IProcessDiagnosticInfoStatics2Vtbl pdi_statics2_vtbl =
{
    pdi_statics2_QueryInterface,
    pdi_statics2_AddRef,
    pdi_statics2_Release,
    pdi_statics2_GetIids,
    pdi_statics2_GetRuntimeClassName,
    pdi_statics2_GetTrustLevel,
    pdi_statics2_TryGetForProcessId,
};

static struct process_diagnostic_info_statics process_diagnostic_info_statics =
{
    {&pdi_factory_vtbl},
    {&pdi_statics_vtbl},
    {&pdi_statics2_vtbl},
    1,
};

/* =====================================================================
 * Windows.UI.ViewManagement.ApplicationViewScaling
 * ===================================================================== */
struct app_view_scaling_statics
{
    IActivationFactory IActivationFactory_iface;
    IApplicationViewScalingStatics IApplicationViewScalingStatics_iface;
    LONG ref;
    boolean disable_scaling;
};

static inline struct app_view_scaling_statics *impl_from_avs_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct app_view_scaling_statics, IActivationFactory_iface);
}

static HRESULT WINAPI avs_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct app_view_scaling_statics *impl = impl_from_avs_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IApplicationViewScalingStatics))
    {
        *out = &impl->IApplicationViewScalingStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI avs_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_avs_factory(iface)->ref);
}

static ULONG WINAPI avs_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_avs_factory(iface)->ref);
}

static HRESULT WINAPI avs_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IApplicationViewScalingStatics;
    return S_OK;
}

static HRESULT WINAPI avs_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.UI.ViewManagement.ApplicationViewScaling";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI avs_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI avs_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl avs_factory_vtbl =
{
    avs_factory_QueryInterface,
    avs_factory_AddRef,
    avs_factory_Release,
    avs_factory_GetIids,
    avs_factory_GetRuntimeClassName,
    avs_factory_GetTrustLevel,
    avs_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(avs_statics, IApplicationViewScalingStatics, struct app_view_scaling_statics, IActivationFactory_iface)

static HRESULT WINAPI avs_statics_get_DisableLayoutScaling(IApplicationViewScalingStatics *iface, boolean *value)
{
    struct app_view_scaling_statics *impl = impl_from_IApplicationViewScalingStatics(iface);
    if (!value) return E_POINTER;
    *value = impl->disable_scaling;
    return S_OK;
}

static HRESULT WINAPI avs_statics_TrySetDisableLayoutScaling(IApplicationViewScalingStatics *iface,
                                                             boolean disable_layout_scaling, boolean *succeeded)
{
    struct app_view_scaling_statics *impl = impl_from_IApplicationViewScalingStatics(iface);
    if (!succeeded) return E_POINTER;
    impl->disable_scaling = disable_layout_scaling ? TRUE : FALSE;
    *succeeded = TRUE;
    return S_OK;
}

static const struct IApplicationViewScalingStaticsVtbl avs_statics_vtbl =
{
    avs_statics_QueryInterface,
    avs_statics_AddRef,
    avs_statics_Release,
    avs_statics_GetIids,
    avs_statics_GetRuntimeClassName,
    avs_statics_GetTrustLevel,
    avs_statics_get_DisableLayoutScaling,
    avs_statics_TrySetDisableLayoutScaling,
};

static struct app_view_scaling_statics app_view_scaling_statics =
{
    {&avs_factory_vtbl},
    {&avs_statics_vtbl},
    1,
    FALSE,
};

/* =====================================================================
 * Windows.System.Power.PowerManager
 * ===================================================================== */
struct power_event_entry
{
    struct power_event_entry *next;
    EventRegistrationToken token;
    IUnknown *handler;
};

struct power_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IPowerManagerStatics IPowerManagerStatics_iface;
    IPowerManagerStatics2 IPowerManagerStatics2_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    INT64 next_token;
    struct power_event_entry *handlers;
};

static inline struct power_manager_statics *impl_from_pm_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct power_manager_statics, IActivationFactory_iface);
}

static HRESULT WINAPI pm_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct power_manager_statics *impl = impl_from_pm_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPowerManagerStatics))
    {
        *out = &impl->IPowerManagerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPowerManagerStatics2))
    {
        *out = &impl->IPowerManagerStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &impl->IAgileObject_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pm_factory_AddRef(IActivationFactory *iface)
{
    struct power_manager_statics *impl = impl_from_pm_factory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI pm_factory_Release(IActivationFactory *iface)
{
    struct power_manager_statics *impl = impl_from_pm_factory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI pm_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 2;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IPowerManagerStatics;
    (*iids)[1] = IID_IPowerManagerStatics2;
    return S_OK;
}

static HRESULT WINAPI pm_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Power.PowerManager";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI pm_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pm_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl pm_factory_vtbl =
{
    pm_factory_QueryInterface,
    pm_factory_AddRef,
    pm_factory_Release,
    pm_factory_GetIids,
    pm_factory_GetRuntimeClassName,
    pm_factory_GetTrustLevel,
    pm_factory_ActivateInstance,
};

static HRESULT WINAPI pm_agile_QueryInterface(IAgileObject *iface, REFIID iid, void **out)
{
    struct power_manager_statics *impl = CONTAINING_RECORD(iface, struct power_manager_statics, IAgileObject_iface);
    return pm_factory_QueryInterface(&impl->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI pm_agile_AddRef(IAgileObject *iface)
{
    struct power_manager_statics *impl = CONTAINING_RECORD(iface, struct power_manager_statics, IAgileObject_iface);
    return pm_factory_AddRef(&impl->IActivationFactory_iface);
}

static ULONG WINAPI pm_agile_Release(IAgileObject *iface)
{
    struct power_manager_statics *impl = CONTAINING_RECORD(iface, struct power_manager_statics, IAgileObject_iface);
    return pm_factory_Release(&impl->IActivationFactory_iface);
}

static const struct IAgileObjectVtbl pm_agile_vtbl =
{
    pm_agile_QueryInterface,
    pm_agile_AddRef,
    pm_agile_Release,
};

static HRESULT pm_add_handler(struct power_manager_statics *impl, IUnknown *handler, EventRegistrationToken *token)
{
    struct power_event_entry *entry;

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;

    IUnknown_AddRef(handler);
    entry->handler = handler;

    AcquireSRWLockExclusive(&impl->lock);
    entry->token.value = ++impl->next_token;
    entry->next = impl->handlers;
    impl->handlers = entry;
    ReleaseSRWLockExclusive(&impl->lock);

    *token = entry->token;
    return S_OK;
}

static HRESULT pm_remove_handler(struct power_manager_statics *impl, EventRegistrationToken token)
{
    struct power_event_entry **pp, *entry;
    IUnknown *handler = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    for (pp = &impl->handlers; *pp; pp = &(*pp)->next)
    {
        if ((*pp)->token.value == token.value)
        {
            entry = *pp;
            *pp = entry->next;
            handler = entry->handler;
            free(entry);
            break;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler) IUnknown_Release(handler);
    return S_OK;
}

DEFINE_IINSPECTABLE(pm_statics, IPowerManagerStatics, struct power_manager_statics, IActivationFactory_iface)

static HRESULT WINAPI pm_statics_get_EnergySaverStatus(IPowerManagerStatics *iface, INT32 *value)
{
    SYSTEM_POWER_STATUS sps;
    if (!value) return E_POINTER;
    if (GetSystemPowerStatus(&sps) && sps.SystemStatusFlag)
        *value = 2; /* EnergySaverStatus_On */
    else
        *value = 1; /* EnergySaverStatus_Off */
    return S_OK;
}

static HRESULT WINAPI pm_statics_add_EnergySaverStatusChanged(IPowerManagerStatics *iface, IUnknown *handler,
                                                              EventRegistrationToken *token)
{
    return pm_add_handler(impl_from_IPowerManagerStatics(iface), handler, token);
}

static HRESULT WINAPI pm_statics_remove_EnergySaverStatusChanged(IPowerManagerStatics *iface,
                                                                 EventRegistrationToken token)
{
    return pm_remove_handler(impl_from_IPowerManagerStatics(iface), token);
}

static HRESULT WINAPI pm_statics_get_BatteryStatus(IPowerManagerStatics *iface, INT32 *value)
{
    SYSTEM_POWER_STATUS sps;
    if (!value) return E_POINTER;
    if (!GetSystemPowerStatus(&sps) || (sps.BatteryFlag & 128) || sps.BatteryFlag == 255)
        *value = 0; /* BatteryStatus_NotPresent */
    else if (sps.BatteryFlag & 8)
        *value = 3; /* BatteryStatus_Charging */
    else if (sps.ACLineStatus == 1)
        *value = 2; /* BatteryStatus_Idle */
    else
        *value = 1; /* BatteryStatus_Discharging */
    return S_OK;
}

static HRESULT WINAPI pm_statics_add_BatteryStatusChanged(IPowerManagerStatics *iface, IUnknown *handler,
                                                          EventRegistrationToken *token)
{
    return pm_add_handler(impl_from_IPowerManagerStatics(iface), handler, token);
}

static HRESULT WINAPI pm_statics_remove_BatteryStatusChanged(IPowerManagerStatics *iface,
                                                             EventRegistrationToken token)
{
    return pm_remove_handler(impl_from_IPowerManagerStatics(iface), token);
}

static HRESULT WINAPI pm_statics_get_PowerSupplyStatus(IPowerManagerStatics *iface, INT32 *value)
{
    SYSTEM_POWER_STATUS sps;
    if (!value) return E_POINTER;
    if (!GetSystemPowerStatus(&sps) || sps.ACLineStatus == 1)
        *value = 2; /* PowerSupplyStatus_Adequate */
    else if (sps.ACLineStatus == 0)
        *value = 0; /* PowerSupplyStatus_NotPresent */
    else
        *value = 2; /* PowerSupplyStatus_Adequate */
    return S_OK;
}

static HRESULT WINAPI pm_statics_add_PowerSupplyStatusChanged(IPowerManagerStatics *iface, IUnknown *handler,
                                                              EventRegistrationToken *token)
{
    return pm_add_handler(impl_from_IPowerManagerStatics(iface), handler, token);
}

static HRESULT WINAPI pm_statics_remove_PowerSupplyStatusChanged(IPowerManagerStatics *iface,
                                                                 EventRegistrationToken token)
{
    return pm_remove_handler(impl_from_IPowerManagerStatics(iface), token);
}

static HRESULT WINAPI pm_statics_get_RemainingChargePercent(IPowerManagerStatics *iface, INT32 *value)
{
    SYSTEM_POWER_STATUS sps;
    if (!value) return E_POINTER;
    if (GetSystemPowerStatus(&sps) && sps.BatteryLifePercent <= 100)
        *value = sps.BatteryLifePercent;
    else
        *value = 100;
    return S_OK;
}

static HRESULT WINAPI pm_statics_add_RemainingChargePercentChanged(IPowerManagerStatics *iface, IUnknown *handler,
                                                                   EventRegistrationToken *token)
{
    return pm_add_handler(impl_from_IPowerManagerStatics(iface), handler, token);
}

static HRESULT WINAPI pm_statics_remove_RemainingChargePercentChanged(IPowerManagerStatics *iface,
                                                                      EventRegistrationToken token)
{
    return pm_remove_handler(impl_from_IPowerManagerStatics(iface), token);
}

static HRESULT WINAPI pm_statics_get_RemainingDischargeTime(IPowerManagerStatics *iface, TimeSpan *value)
{
    SYSTEM_POWER_STATUS sps;
    if (!value) return E_POINTER;
    if (GetSystemPowerStatus(&sps) && sps.BatteryLifeTime != (DWORD)-1)
        value->Duration = (INT64)sps.BatteryLifeTime * 10000000LL;
    else
        value->Duration = 0;
    return S_OK;
}

static HRESULT WINAPI pm_statics_add_RemainingDischargeTimeChanged(IPowerManagerStatics *iface, IUnknown *handler,
                                                                   EventRegistrationToken *token)
{
    return pm_add_handler(impl_from_IPowerManagerStatics(iface), handler, token);
}

static HRESULT WINAPI pm_statics_remove_RemainingDischargeTimeChanged(IPowerManagerStatics *iface,
                                                                      EventRegistrationToken token)
{
    return pm_remove_handler(impl_from_IPowerManagerStatics(iface), token);
}

static const struct IPowerManagerStaticsVtbl pm_statics_vtbl =
{
    pm_statics_QueryInterface,
    pm_statics_AddRef,
    pm_statics_Release,
    pm_statics_GetIids,
    pm_statics_GetRuntimeClassName,
    pm_statics_GetTrustLevel,
    pm_statics_get_EnergySaverStatus,
    pm_statics_add_EnergySaverStatusChanged,
    pm_statics_remove_EnergySaverStatusChanged,
    pm_statics_get_BatteryStatus,
    pm_statics_add_BatteryStatusChanged,
    pm_statics_remove_BatteryStatusChanged,
    pm_statics_get_PowerSupplyStatus,
    pm_statics_add_PowerSupplyStatusChanged,
    pm_statics_remove_PowerSupplyStatusChanged,
    pm_statics_get_RemainingChargePercent,
    pm_statics_add_RemainingChargePercentChanged,
    pm_statics_remove_RemainingChargePercentChanged,
    pm_statics_get_RemainingDischargeTime,
    pm_statics_add_RemainingDischargeTimeChanged,
    pm_statics_remove_RemainingDischargeTimeChanged,
};

DEFINE_IINSPECTABLE(pm_statics2, IPowerManagerStatics2, struct power_manager_statics, IActivationFactory_iface)

static HRESULT WINAPI pm_statics2_get_EnergySaverStatus2(IPowerManagerStatics2 *iface, INT32 *value)
{
    SYSTEM_POWER_STATUS sps;
    if (!value) return E_POINTER;
    if (GetSystemPowerStatus(&sps) && sps.SystemStatusFlag)
        *value = 2; /* EnergySaverStatus_On */
    else
        *value = 1; /* EnergySaverStatus_Off */
    return S_OK;
}

static HRESULT WINAPI pm_statics2_get_IsEnergySaverStatus2Supported(IPowerManagerStatics2 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI pm_statics2_add_EnergySaverStatus2Changed(IPowerManagerStatics2 *iface, IUnknown *handler,
                                                                EventRegistrationToken *token)
{
    return pm_add_handler(impl_from_IPowerManagerStatics2(iface), handler, token);
}

static HRESULT WINAPI pm_statics2_remove_EnergySaverStatus2Changed(IPowerManagerStatics2 *iface,
                                                                   EventRegistrationToken token)
{
    return pm_remove_handler(impl_from_IPowerManagerStatics2(iface), token);
}

static const struct IPowerManagerStatics2Vtbl pm_statics2_vtbl =
{
    pm_statics2_QueryInterface,
    pm_statics2_AddRef,
    pm_statics2_Release,
    pm_statics2_GetIids,
    pm_statics2_GetRuntimeClassName,
    pm_statics2_GetTrustLevel,
    pm_statics2_get_EnergySaverStatus2,
    pm_statics2_get_IsEnergySaverStatus2Supported,
    pm_statics2_add_EnergySaverStatus2Changed,
    pm_statics2_remove_EnergySaverStatus2Changed,
};

static struct power_manager_statics power_manager_statics =
{
    {&pm_factory_vtbl},
    {&pm_statics_vtbl},
    {&pm_statics2_vtbl},
    {&pm_agile_vtbl},
    1,
    SRWLOCK_INIT,
    0,
    NULL,
};

/* =====================================================================
 * Windows.Devices.Sensors.SimpleOrientationSensor / Accelerometer / Gyrometer
 * ===================================================================== */
struct null_sensor_statics
{
    IActivationFactory IActivationFactory_iface;
    ISimpleOrientationSensorStatics ISimpleOrientationSensorStatics_iface;
    IAccelerometerStatics IAccelerometerStatics_iface;
    IAccelerometerStatics2 IAccelerometerStatics2_iface;
    IGyrometerStatics IGyrometerStatics_iface;
    IAgileObject IAgileObject_iface;
    const WCHAR *class_name;
    const IID *statics_iid;
    const IID *statics2_iid;
    LONG ref;
};

static inline struct null_sensor_statics *impl_from_sensor_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct null_sensor_statics, IActivationFactory_iface);
}

static HRESULT WINAPI sensor_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct null_sensor_statics *impl = impl_from_sensor_factory(iface);

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &impl->IAgileObject_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    if (impl->statics_iid && IsEqualGUID(iid, impl->statics_iid))
    {
        if (IsEqualGUID(iid, &IID_ISimpleOrientationSensorStatics))
            *out = &impl->ISimpleOrientationSensorStatics_iface;
        else if (IsEqualGUID(iid, &IID_IAccelerometerStatics))
            *out = &impl->IAccelerometerStatics_iface;
        else if (IsEqualGUID(iid, &IID_IGyrometerStatics))
            *out = &impl->IGyrometerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (impl->statics2_iid && IsEqualGUID(iid, impl->statics2_iid))
    {
        *out = &impl->IAccelerometerStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    FIXME("%s not implemented for %s, returning E_NOINTERFACE.\n", debugstr_guid(iid), debugstr_w(impl->class_name));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sensor_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_sensor_factory(iface)->ref);
}

static ULONG WINAPI sensor_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_sensor_factory(iface)->ref);
}

static HRESULT WINAPI sensor_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    struct null_sensor_statics *impl = impl_from_sensor_factory(iface);
    ULONG n = (impl->statics_iid ? 1 : 0) + (impl->statics2_iid ? 1 : 0);
    if (!count || !iids) return E_POINTER;
    *count = n;
    if (!(*iids = CoTaskMemAlloc(n * sizeof(IID)))) return E_OUTOFMEMORY;
    if (impl->statics_iid) (*iids)[0] = *impl->statics_iid;
    if (impl->statics2_iid) (*iids)[1] = *impl->statics2_iid;
    return S_OK;
}

static HRESULT WINAPI sensor_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    struct null_sensor_statics *impl = impl_from_sensor_factory(iface);
    if (!name) return E_POINTER;
    return WindowsCreateString(impl->class_name, wcslen(impl->class_name), name);
}

static HRESULT WINAPI sensor_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sensor_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl sensor_factory_vtbl =
{
    sensor_factory_QueryInterface,
    sensor_factory_AddRef,
    sensor_factory_Release,
    sensor_factory_GetIids,
    sensor_factory_GetRuntimeClassName,
    sensor_factory_GetTrustLevel,
    sensor_factory_ActivateInstance,
};

static HRESULT WINAPI sensor_agile_QueryInterface(IAgileObject *iface, REFIID iid, void **out)
{
    struct null_sensor_statics *impl = CONTAINING_RECORD(iface, struct null_sensor_statics, IAgileObject_iface);
    return sensor_factory_QueryInterface(&impl->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI sensor_agile_AddRef(IAgileObject *iface)
{
    struct null_sensor_statics *impl = CONTAINING_RECORD(iface, struct null_sensor_statics, IAgileObject_iface);
    return sensor_factory_AddRef(&impl->IActivationFactory_iface);
}

static ULONG WINAPI sensor_agile_Release(IAgileObject *iface)
{
    struct null_sensor_statics *impl = CONTAINING_RECORD(iface, struct null_sensor_statics, IAgileObject_iface);
    return sensor_factory_Release(&impl->IActivationFactory_iface);
}

static const struct IAgileObjectVtbl sensor_agile_vtbl =
{
    sensor_agile_QueryInterface,
    sensor_agile_AddRef,
    sensor_agile_Release,
};

DEFINE_IINSPECTABLE(sos_statics, ISimpleOrientationSensorStatics, struct null_sensor_statics, IActivationFactory_iface)
static HRESULT WINAPI sos_statics_GetDefault(ISimpleOrientationSensorStatics *iface, IInspectable **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    return S_OK;
}
static const struct ISimpleOrientationSensorStaticsVtbl sos_statics_vtbl =
{
    sos_statics_QueryInterface, sos_statics_AddRef, sos_statics_Release,
    sos_statics_GetIids, sos_statics_GetRuntimeClassName, sos_statics_GetTrustLevel,
    sos_statics_GetDefault,
};

DEFINE_IINSPECTABLE(accel_statics, IAccelerometerStatics, struct null_sensor_statics, IActivationFactory_iface)
static HRESULT WINAPI accel_statics_GetDefault(IAccelerometerStatics *iface, IInspectable **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    return S_OK;
}
static const struct IAccelerometerStaticsVtbl accel_statics_vtbl =
{
    accel_statics_QueryInterface, accel_statics_AddRef, accel_statics_Release,
    accel_statics_GetIids, accel_statics_GetRuntimeClassName, accel_statics_GetTrustLevel,
    accel_statics_GetDefault,
};

DEFINE_IINSPECTABLE(accel_statics2, IAccelerometerStatics2, struct null_sensor_statics, IActivationFactory_iface)
static HRESULT WINAPI accel_statics2_GetDefaultWithReadingType(IAccelerometerStatics2 *iface, INT32 reading_type,
                                                               IInspectable **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    return S_OK;
}
static const struct IAccelerometerStatics2Vtbl accel_statics2_vtbl =
{
    accel_statics2_QueryInterface, accel_statics2_AddRef, accel_statics2_Release,
    accel_statics2_GetIids, accel_statics2_GetRuntimeClassName, accel_statics2_GetTrustLevel,
    accel_statics2_GetDefaultWithReadingType,
};

DEFINE_IINSPECTABLE(gyro_statics, IGyrometerStatics, struct null_sensor_statics, IActivationFactory_iface)
static HRESULT WINAPI gyro_statics_GetDefault(IGyrometerStatics *iface, IInspectable **result)
{
    if (!result) return E_POINTER;
    *result = NULL;
    return S_OK;
}
static const struct IGyrometerStaticsVtbl gyro_statics_vtbl =
{
    gyro_statics_QueryInterface, gyro_statics_AddRef, gyro_statics_Release,
    gyro_statics_GetIids, gyro_statics_GetRuntimeClassName, gyro_statics_GetTrustLevel,
    gyro_statics_GetDefault,
};

static struct null_sensor_statics simple_orientation_sensor_statics =
{
    {&sensor_factory_vtbl}, {&sos_statics_vtbl}, {&accel_statics_vtbl},
    {&accel_statics2_vtbl}, {&gyro_statics_vtbl}, {&sensor_agile_vtbl},
    L"Windows.Devices.Sensors.SimpleOrientationSensor",
    &IID_ISimpleOrientationSensorStatics, NULL, 1,
};

static struct null_sensor_statics accelerometer_statics =
{
    {&sensor_factory_vtbl}, {&sos_statics_vtbl}, {&accel_statics_vtbl},
    {&accel_statics2_vtbl}, {&gyro_statics_vtbl}, {&sensor_agile_vtbl},
    L"Windows.Devices.Sensors.Accelerometer",
    &IID_IAccelerometerStatics, &IID_IAccelerometerStatics2, 1,
};

static struct null_sensor_statics gyrometer_statics =
{
    {&sensor_factory_vtbl}, {&sos_statics_vtbl}, {&accel_statics_vtbl},
    {&accel_statics2_vtbl}, {&gyro_statics_vtbl}, {&sensor_agile_vtbl},
    L"Windows.Devices.Sensors.Gyrometer",
    &IID_IGyrometerStatics, NULL, 1,
};

/* =====================================================================
 * Windows.Devices.Power.Battery & BatteryReport
 * ===================================================================== */
struct battery_report_impl
{
    IBatteryReport IBatteryReport_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    INT32 status;
};

static inline struct battery_report_impl *impl_from_IBatteryReport(IBatteryReport *iface)
{
    return CONTAINING_RECORD(iface, struct battery_report_impl, IBatteryReport_iface);
}

static HRESULT WINAPI battery_report_QueryInterface(IBatteryReport *iface, REFIID iid, void **out)
{
    struct battery_report_impl *impl = impl_from_IBatteryReport(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IBatteryReport))
    {
        *out = &impl->IBatteryReport_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &impl->IAgileObject_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI battery_report_AddRef(IBatteryReport *iface)
{
    return InterlockedIncrement(&impl_from_IBatteryReport(iface)->ref);
}

static ULONG WINAPI battery_report_Release(IBatteryReport *iface)
{
    struct battery_report_impl *impl = impl_from_IBatteryReport(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI battery_report_GetIids(IBatteryReport *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IBatteryReport;
    return S_OK;
}

static HRESULT WINAPI battery_report_GetRuntimeClassName(IBatteryReport *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.Devices.Power.BatteryReport";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI battery_report_GetTrustLevel(IBatteryReport *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI battery_report_get_ChargeRateInMilliwatts(IBatteryReport *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI battery_report_get_DesignCapacityInMilliwattHours(IBatteryReport *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI battery_report_get_FullChargeCapacityInMilliwattHours(IBatteryReport *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI battery_report_get_RemainingCapacityInMilliwattHours(IBatteryReport *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI battery_report_get_Status(IBatteryReport *iface, INT32 *value)
{
    if (!value) return E_POINTER;
    *value = impl_from_IBatteryReport(iface)->status;
    return S_OK;
}

static const struct IBatteryReportVtbl battery_report_vtbl =
{
    battery_report_QueryInterface, battery_report_AddRef, battery_report_Release,
    battery_report_GetIids, battery_report_GetRuntimeClassName, battery_report_GetTrustLevel,
    battery_report_get_ChargeRateInMilliwatts,
    battery_report_get_DesignCapacityInMilliwattHours,
    battery_report_get_FullChargeCapacityInMilliwattHours,
    battery_report_get_RemainingCapacityInMilliwattHours,
    battery_report_get_Status,
};

static HRESULT WINAPI battery_report_agile_QI(IAgileObject *iface, REFIID iid, void **out)
{
    struct battery_report_impl *impl = CONTAINING_RECORD(iface, struct battery_report_impl, IAgileObject_iface);
    return battery_report_QueryInterface(&impl->IBatteryReport_iface, iid, out);
}
static ULONG WINAPI battery_report_agile_AddRef(IAgileObject *iface)
{
    struct battery_report_impl *impl = CONTAINING_RECORD(iface, struct battery_report_impl, IAgileObject_iface);
    return battery_report_AddRef(&impl->IBatteryReport_iface);
}
static ULONG WINAPI battery_report_agile_Release(IAgileObject *iface)
{
    struct battery_report_impl *impl = CONTAINING_RECORD(iface, struct battery_report_impl, IAgileObject_iface);
    return battery_report_Release(&impl->IBatteryReport_iface);
}
static const struct IAgileObjectVtbl battery_report_agile_vtbl =
{
    battery_report_agile_QI, battery_report_agile_AddRef, battery_report_agile_Release,
};

struct battery_impl
{
    IBattery IBattery_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    INT64 next_token;
    struct power_event_entry *handlers;
};

static inline struct battery_impl *impl_from_IBattery(IBattery *iface)
{
    return CONTAINING_RECORD(iface, struct battery_impl, IBattery_iface);
}

static HRESULT WINAPI battery_QueryInterface(IBattery *iface, REFIID iid, void **out)
{
    struct battery_impl *impl = impl_from_IBattery(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IBattery))
    {
        *out = &impl->IBattery_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &impl->IAgileObject_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI battery_AddRef(IBattery *iface)
{
    return InterlockedIncrement(&impl_from_IBattery(iface)->ref);
}

static ULONG WINAPI battery_Release(IBattery *iface)
{
    return InterlockedDecrement(&impl_from_IBattery(iface)->ref);
}

static HRESULT WINAPI battery_GetIids(IBattery *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IBattery;
    return S_OK;
}

static HRESULT WINAPI battery_GetRuntimeClassName(IBattery *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.Devices.Power.Battery";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}

static HRESULT WINAPI battery_GetTrustLevel(IBattery *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI battery_get_DeviceId(IBattery *iface, HSTRING *value)
{
    static const WCHAR id[] = L"AggregateBattery";
    if (!value) return E_POINTER;
    return WindowsCreateString(id, ARRAY_SIZE(id) - 1, value);
}

static HRESULT WINAPI battery_GetReport(IBattery *iface, IBatteryReport **result)
{
    struct battery_report_impl *report;
    SYSTEM_POWER_STATUS sps;

    if (!result) return E_POINTER;
    if (!(report = calloc(1, sizeof(*report)))) return E_OUTOFMEMORY;
    report->IBatteryReport_iface.lpVtbl = &battery_report_vtbl;
    report->IAgileObject_iface.lpVtbl = &battery_report_agile_vtbl;
    report->ref = 1;
    if (!GetSystemPowerStatus(&sps) || (sps.BatteryFlag & 128) || sps.BatteryFlag == 255)
        report->status = 0; /* BatteryStatus_NotPresent */
    else if (sps.BatteryFlag & 8)
        report->status = 3; /* BatteryStatus_Charging */
    else if (sps.ACLineStatus == 1)
        report->status = 2; /* BatteryStatus_Idle */
    else
        report->status = 1; /* BatteryStatus_Discharging */
    *result = &report->IBatteryReport_iface;
    return S_OK;
}

static HRESULT WINAPI battery_add_ReportUpdated(IBattery *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct battery_impl *impl = impl_from_IBattery(iface);
    struct power_event_entry *entry;
    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    IUnknown_AddRef(handler);
    entry->handler = handler;
    AcquireSRWLockExclusive(&impl->lock);
    entry->token.value = ++impl->next_token;
    entry->next = impl->handlers;
    impl->handlers = entry;
    ReleaseSRWLockExclusive(&impl->lock);
    *token = entry->token;
    return S_OK;
}

static HRESULT WINAPI battery_remove_ReportUpdated(IBattery *iface, EventRegistrationToken token)
{
    struct battery_impl *impl = impl_from_IBattery(iface);
    struct power_event_entry **pp, *entry;
    IUnknown *handler = NULL;
    AcquireSRWLockExclusive(&impl->lock);
    for (pp = &impl->handlers; *pp; pp = &(*pp)->next)
    {
        if ((*pp)->token.value == token.value)
        {
            entry = *pp;
            *pp = entry->next;
            handler = entry->handler;
            free(entry);
            break;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler) IUnknown_Release(handler);
    return S_OK;
}

static const struct IBatteryVtbl battery_vtbl =
{
    battery_QueryInterface, battery_AddRef, battery_Release,
    battery_GetIids, battery_GetRuntimeClassName, battery_GetTrustLevel,
    battery_get_DeviceId, battery_GetReport, battery_add_ReportUpdated, battery_remove_ReportUpdated,
};

static HRESULT WINAPI battery_agile_QI(IAgileObject *iface, REFIID iid, void **out)
{
    struct battery_impl *impl = CONTAINING_RECORD(iface, struct battery_impl, IAgileObject_iface);
    return battery_QueryInterface(&impl->IBattery_iface, iid, out);
}
static ULONG WINAPI battery_agile_AddRef(IAgileObject *iface)
{
    struct battery_impl *impl = CONTAINING_RECORD(iface, struct battery_impl, IAgileObject_iface);
    return battery_AddRef(&impl->IBattery_iface);
}
static ULONG WINAPI battery_agile_Release(IAgileObject *iface)
{
    struct battery_impl *impl = CONTAINING_RECORD(iface, struct battery_impl, IAgileObject_iface);
    return battery_Release(&impl->IBattery_iface);
}
static const struct IAgileObjectVtbl battery_agile_vtbl =
{
    battery_agile_QI, battery_agile_AddRef, battery_agile_Release,
};

static struct battery_impl aggregate_battery =
{
    {&battery_vtbl}, {&battery_agile_vtbl}, 1, SRWLOCK_INIT, 0, NULL,
};

struct battery_statics_impl
{
    IActivationFactory IActivationFactory_iface;
    IBatteryStatics IBatteryStatics_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};

static inline struct battery_statics_impl *impl_from_battery_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct battery_statics_impl, IActivationFactory_iface);
}

static HRESULT WINAPI battery_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct battery_statics_impl *impl = impl_from_battery_factory(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBatteryStatics))
    {
        *out = &impl->IBatteryStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &impl->IAgileObject_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI battery_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_battery_factory(iface)->ref);
}
static ULONG WINAPI battery_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_battery_factory(iface)->ref);
}
static HRESULT WINAPI battery_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IBatteryStatics;
    return S_OK;
}
static HRESULT WINAPI battery_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.Devices.Power.Battery";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI battery_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI battery_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl battery_factory_vtbl =
{
    battery_factory_QueryInterface, battery_factory_AddRef, battery_factory_Release,
    battery_factory_GetIids, battery_factory_GetRuntimeClassName, battery_factory_GetTrustLevel,
    battery_factory_ActivateInstance,
};

static HRESULT WINAPI battery_statics_agile_QI(IAgileObject *iface, REFIID iid, void **out)
{
    struct battery_statics_impl *impl = CONTAINING_RECORD(iface, struct battery_statics_impl, IAgileObject_iface);
    return battery_factory_QueryInterface(&impl->IActivationFactory_iface, iid, out);
}
static ULONG WINAPI battery_statics_agile_AddRef(IAgileObject *iface)
{
    struct battery_statics_impl *impl = CONTAINING_RECORD(iface, struct battery_statics_impl, IAgileObject_iface);
    return battery_factory_AddRef(&impl->IActivationFactory_iface);
}
static ULONG WINAPI battery_statics_agile_Release(IAgileObject *iface)
{
    struct battery_statics_impl *impl = CONTAINING_RECORD(iface, struct battery_statics_impl, IAgileObject_iface);
    return battery_factory_Release(&impl->IActivationFactory_iface);
}
static const struct IAgileObjectVtbl battery_statics_agile_vtbl =
{
    battery_statics_agile_QI, battery_statics_agile_AddRef, battery_statics_agile_Release,
};

DEFINE_IINSPECTABLE(battery_statics, IBatteryStatics, struct battery_statics_impl, IActivationFactory_iface)
static HRESULT WINAPI battery_statics_get_AggregateBattery(IBatteryStatics *iface, IBattery **result)
{
    if (!result) return E_POINTER;
    *result = &aggregate_battery.IBattery_iface;
    IBattery_AddRef(*result);
    return S_OK;
}
static HRESULT WINAPI battery_statics_FromIdAsync(IBatteryStatics *iface, HSTRING device_id, IInspectable **result)
{
    if (result) *result = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI battery_statics_GetDeviceSelector(IBatteryStatics *iface, HSTRING *result)
{
    static const WCHAR sel[] = L"System.Devices.InterfaceClassGuid:=\"{72631E54-78A4-11D0-BCF7-00AA00B7B32A}\"";
    if (!result) return E_POINTER;
    return WindowsCreateString(sel, ARRAY_SIZE(sel) - 1, result);
}
static const struct IBatteryStaticsVtbl battery_statics_vtbl =
{
    battery_statics_QueryInterface, battery_statics_AddRef, battery_statics_Release,
    battery_statics_GetIids, battery_statics_GetRuntimeClassName, battery_statics_GetTrustLevel,
    battery_statics_get_AggregateBattery, battery_statics_FromIdAsync, battery_statics_GetDeviceSelector,
};

static struct battery_statics_impl battery_statics =
{
    {&battery_factory_vtbl}, {&battery_statics_vtbl}, {&battery_statics_agile_vtbl}, 1,
};

/* =====================================================================
 * Windows.System.Display.DisplayRequest
 * ===================================================================== */
struct display_request_impl
{
    IDisplayRequest IDisplayRequest_iface;
    LONG ref;
    LONG active_count;
};

static inline struct display_request_impl *impl_from_IDisplayRequest(IDisplayRequest *iface)
{
    return CONTAINING_RECORD(iface, struct display_request_impl, IDisplayRequest_iface);
}

static HRESULT WINAPI display_req_QueryInterface(IDisplayRequest *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IDisplayRequest))
    {
        *out = iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI display_req_AddRef(IDisplayRequest *iface)
{
    return InterlockedIncrement(&impl_from_IDisplayRequest(iface)->ref);
}
static ULONG WINAPI display_req_Release(IDisplayRequest *iface)
{
    struct display_request_impl *impl = impl_from_IDisplayRequest(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}
static HRESULT WINAPI display_req_GetIids(IDisplayRequest *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IDisplayRequest;
    return S_OK;
}
static HRESULT WINAPI display_req_GetRuntimeClassName(IDisplayRequest *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Display.DisplayRequest";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI display_req_GetTrustLevel(IDisplayRequest *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI display_req_RequestActive(IDisplayRequest *iface)
{
    InterlockedIncrement(&impl_from_IDisplayRequest(iface)->active_count);
    return S_OK;
}
static HRESULT WINAPI display_req_RequestRelease(IDisplayRequest *iface)
{
    struct display_request_impl *impl = impl_from_IDisplayRequest(iface);
    if (impl->active_count > 0) InterlockedDecrement(&impl->active_count);
    return S_OK;
}
static const struct IDisplayRequestVtbl display_request_vtbl =
{
    display_req_QueryInterface, display_req_AddRef, display_req_Release,
    display_req_GetIids, display_req_GetRuntimeClassName, display_req_GetTrustLevel,
    display_req_RequestActive, display_req_RequestRelease,
};

static HRESULT WINAPI display_req_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI display_req_factory_AddRef(IActivationFactory *iface) { return 2; }
static ULONG WINAPI display_req_factory_Release(IActivationFactory *iface) { return 1; }
static HRESULT WINAPI display_req_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 0; *i = NULL;
    return S_OK;
}
static HRESULT WINAPI display_req_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Display.DisplayRequest";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI display_req_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI display_req_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct display_request_impl *impl;
    if (!instance) return E_POINTER;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IDisplayRequest_iface.lpVtbl = &display_request_vtbl;
    impl->ref = 1;
    *instance = (IInspectable *)&impl->IDisplayRequest_iface;
    return S_OK;
}
static const struct IActivationFactoryVtbl display_request_factory_vtbl =
{
    display_req_factory_QI, display_req_factory_AddRef, display_req_factory_Release,
    display_req_factory_GetIids, display_req_factory_GetRuntimeClassName,
    display_req_factory_GetTrustLevel, display_req_factory_ActivateInstance,
};
static IActivationFactory display_request_factory = { &display_request_factory_vtbl };

/* =====================================================================
 * Windows.System.Diagnostics.Telemetry.PlatformTelemetryClient & Settings
 * ===================================================================== */
struct pt_settings_impl
{
    IPlatformTelemetryRegistrationSettings IPlatformTelemetryRegistrationSettings_iface;
    LONG ref;
    UINT32 storage_size;
    UINT32 upload_quota_size;
};

static inline struct pt_settings_impl *impl_from_pt_settings(IPlatformTelemetryRegistrationSettings *iface)
{
    return CONTAINING_RECORD(iface, struct pt_settings_impl, IPlatformTelemetryRegistrationSettings_iface);
}

static HRESULT WINAPI pt_settings_QI(IPlatformTelemetryRegistrationSettings *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IPlatformTelemetryRegistrationSettings))
    {
        *out = iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pt_settings_AddRef(IPlatformTelemetryRegistrationSettings *iface)
{
    return InterlockedIncrement(&impl_from_pt_settings(iface)->ref);
}
static ULONG WINAPI pt_settings_Release(IPlatformTelemetryRegistrationSettings *iface)
{
    struct pt_settings_impl *impl = impl_from_pt_settings(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}
static HRESULT WINAPI pt_settings_GetIids(IPlatformTelemetryRegistrationSettings *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_IPlatformTelemetryRegistrationSettings;
    return S_OK;
}
static HRESULT WINAPI pt_settings_GetRuntimeClassName(IPlatformTelemetryRegistrationSettings *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.Telemetry.PlatformTelemetryRegistrationSettings";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI pt_settings_GetTrustLevel(IPlatformTelemetryRegistrationSettings *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI pt_settings_get_StorageSize(IPlatformTelemetryRegistrationSettings *iface, UINT32 *val)
{
    if (!val) return E_POINTER;
    *val = impl_from_pt_settings(iface)->storage_size;
    return S_OK;
}
static HRESULT WINAPI pt_settings_put_StorageSize(IPlatformTelemetryRegistrationSettings *iface, UINT32 val)
{
    impl_from_pt_settings(iface)->storage_size = val;
    return S_OK;
}
static HRESULT WINAPI pt_settings_get_UploadQuotaSize(IPlatformTelemetryRegistrationSettings *iface, UINT32 *val)
{
    if (!val) return E_POINTER;
    *val = impl_from_pt_settings(iface)->upload_quota_size;
    return S_OK;
}
static HRESULT WINAPI pt_settings_put_UploadQuotaSize(IPlatformTelemetryRegistrationSettings *iface, UINT32 val)
{
    impl_from_pt_settings(iface)->upload_quota_size = val;
    return S_OK;
}
static const struct IPlatformTelemetryRegistrationSettingsVtbl pt_settings_vtbl =
{
    pt_settings_QI, pt_settings_AddRef, pt_settings_Release,
    pt_settings_GetIids, pt_settings_GetRuntimeClassName, pt_settings_GetTrustLevel,
    pt_settings_get_StorageSize, pt_settings_put_StorageSize,
    pt_settings_get_UploadQuotaSize, pt_settings_put_UploadQuotaSize,
};

static HRESULT WINAPI pt_settings_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pt_settings_factory_AddRef(IActivationFactory *iface) { return 2; }
static ULONG WINAPI pt_settings_factory_Release(IActivationFactory *iface) { return 1; }
static HRESULT WINAPI pt_settings_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 0; *i = NULL;
    return S_OK;
}
static HRESULT WINAPI pt_settings_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.Telemetry.PlatformTelemetryRegistrationSettings";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI pt_settings_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI pt_settings_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct pt_settings_impl *impl;
    if (!instance) return E_POINTER;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IPlatformTelemetryRegistrationSettings_iface.lpVtbl = &pt_settings_vtbl;
    impl->ref = 1;
    *instance = (IInspectable *)&impl->IPlatformTelemetryRegistrationSettings_iface;
    return S_OK;
}
static const struct IActivationFactoryVtbl pt_settings_factory_vtbl =
{
    pt_settings_factory_QI, pt_settings_factory_AddRef, pt_settings_factory_Release,
    pt_settings_factory_GetIids, pt_settings_factory_GetRuntimeClassName,
    pt_settings_factory_GetTrustLevel, pt_settings_factory_ActivateInstance,
};
static IActivationFactory pt_settings_factory = { &pt_settings_factory_vtbl };

struct pt_result_impl
{
    IPlatformTelemetryRegistrationResult IPlatformTelemetryRegistrationResult_iface;
    LONG ref;
};
static HRESULT WINAPI pt_result_QI(IPlatformTelemetryRegistrationResult *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IPlatformTelemetryRegistrationResult))
    {
        *out = iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pt_result_AddRef(IPlatformTelemetryRegistrationResult *iface)
{
    return InterlockedIncrement(&CONTAINING_RECORD(iface, struct pt_result_impl, IPlatformTelemetryRegistrationResult_iface)->ref);
}
static ULONG WINAPI pt_result_Release(IPlatformTelemetryRegistrationResult *iface)
{
    struct pt_result_impl *impl = CONTAINING_RECORD(iface, struct pt_result_impl, IPlatformTelemetryRegistrationResult_iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}
static HRESULT WINAPI pt_result_GetIids(IPlatformTelemetryRegistrationResult *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_IPlatformTelemetryRegistrationResult;
    return S_OK;
}
static HRESULT WINAPI pt_result_GetRuntimeClassName(IPlatformTelemetryRegistrationResult *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.Telemetry.PlatformTelemetryRegistrationResult";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI pt_result_GetTrustLevel(IPlatformTelemetryRegistrationResult *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI pt_result_get_Status(IPlatformTelemetryRegistrationResult *iface, INT32 *val)
{
    if (!val) return E_POINTER;
    *val = 0; /* PlatformTelemetryRegistrationStatus_Success */
    return S_OK;
}
static const struct IPlatformTelemetryRegistrationResultVtbl pt_result_vtbl =
{
    pt_result_QI, pt_result_AddRef, pt_result_Release,
    pt_result_GetIids, pt_result_GetRuntimeClassName, pt_result_GetTrustLevel,
    pt_result_get_Status,
};

struct pt_client_statics_impl
{
    IActivationFactory IActivationFactory_iface;
    IPlatformTelemetryClientStatics IPlatformTelemetryClientStatics_iface;
    LONG ref;
};
static inline struct pt_client_statics_impl *impl_from_pt_client_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct pt_client_statics_impl, IActivationFactory_iface);
}
static HRESULT WINAPI pt_client_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct pt_client_statics_impl *impl = impl_from_pt_client_factory(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPlatformTelemetryClientStatics))
    {
        *out = &impl->IPlatformTelemetryClientStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pt_client_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_pt_client_factory(iface)->ref);
}
static ULONG WINAPI pt_client_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_pt_client_factory(iface)->ref);
}
static HRESULT WINAPI pt_client_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_IPlatformTelemetryClientStatics;
    return S_OK;
}
static HRESULT WINAPI pt_client_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Diagnostics.Telemetry.PlatformTelemetryClient";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI pt_client_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI pt_client_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl pt_client_factory_vtbl =
{
    pt_client_factory_QI, pt_client_factory_AddRef, pt_client_factory_Release,
    pt_client_factory_GetIids, pt_client_factory_GetRuntimeClassName,
    pt_client_factory_GetTrustLevel, pt_client_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(pt_client_statics, IPlatformTelemetryClientStatics, struct pt_client_statics_impl, IActivationFactory_iface)
static HRESULT WINAPI pt_client_Register(IPlatformTelemetryClientStatics *iface, HSTRING id,
                                         IPlatformTelemetryRegistrationResult **result)
{
    struct pt_result_impl *res;
    if (!result) return E_POINTER;
    if (!(res = calloc(1, sizeof(*res)))) return E_OUTOFMEMORY;
    res->IPlatformTelemetryRegistrationResult_iface.lpVtbl = &pt_result_vtbl;
    res->ref = 1;
    *result = &res->IPlatformTelemetryRegistrationResult_iface;
    return S_OK;
}
static HRESULT WINAPI pt_client_RegisterWithSettings(IPlatformTelemetryClientStatics *iface, HSTRING id,
                                                     IPlatformTelemetryRegistrationSettings *settings,
                                                     IPlatformTelemetryRegistrationResult **result)
{
    return pt_client_Register(iface, id, result);
}
static const struct IPlatformTelemetryClientStaticsVtbl pt_client_statics_vtbl =
{
    pt_client_statics_QueryInterface, pt_client_statics_AddRef, pt_client_statics_Release,
    pt_client_statics_GetIids, pt_client_statics_GetRuntimeClassName, pt_client_statics_GetTrustLevel,
    pt_client_Register, pt_client_RegisterWithSettings,
};
static struct pt_client_statics_impl pt_client_statics =
{
    {&pt_client_factory_vtbl}, {&pt_client_statics_vtbl}, 1,
};

/* =====================================================================
 * Windows.System.UserProfile.UserProfilePersonalizationSettings
 * ===================================================================== */
static HRESULT WINAPI upps_QI(IUserProfilePersonalizationSettings *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IUserProfilePersonalizationSettings))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI upps_AddRef(IUserProfilePersonalizationSettings *iface) { return 2; }
static ULONG WINAPI upps_Release(IUserProfilePersonalizationSettings *iface) { return 1; }
static HRESULT WINAPI upps_GetIids(IUserProfilePersonalizationSettings *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_IUserProfilePersonalizationSettings;
    return S_OK;
}
static HRESULT WINAPI upps_GetRuntimeClassName(IUserProfilePersonalizationSettings *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.UserProfile.UserProfilePersonalizationSettings";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI upps_GetTrustLevel(IUserProfilePersonalizationSettings *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI upps_TrySetLockScreenImageAsync(IUserProfilePersonalizationSettings *iface,
                                                      IInspectable *image_file, IInspectable **op)
{
    if (op) *op = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI upps_TrySetWallpaperImageAsync(IUserProfilePersonalizationSettings *iface,
                                                     IInspectable *image_file, IInspectable **op)
{
    if (op) *op = NULL;
    return E_NOTIMPL;
}
static const struct IUserProfilePersonalizationSettingsVtbl upps_vtbl =
{
    upps_QI, upps_AddRef, upps_Release,
    upps_GetIids, upps_GetRuntimeClassName, upps_GetTrustLevel,
    upps_TrySetLockScreenImageAsync, upps_TrySetWallpaperImageAsync,
};
static IUserProfilePersonalizationSettings upps_singleton = { &upps_vtbl };

struct upps_statics_impl
{
    IActivationFactory IActivationFactory_iface;
    IUserProfilePersonalizationSettingsStatics IUserProfilePersonalizationSettingsStatics_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};
static inline struct upps_statics_impl *impl_from_upps_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct upps_statics_impl, IActivationFactory_iface);
}
static HRESULT WINAPI upps_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct upps_statics_impl *impl = impl_from_upps_factory(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUserProfilePersonalizationSettingsStatics))
    {
        *out = &impl->IUserProfilePersonalizationSettingsStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &impl->IAgileObject_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI upps_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_upps_factory(iface)->ref);
}
static ULONG WINAPI upps_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_upps_factory(iface)->ref);
}
static HRESULT WINAPI upps_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_IUserProfilePersonalizationSettingsStatics;
    return S_OK;
}
static HRESULT WINAPI upps_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.UserProfile.UserProfilePersonalizationSettings";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI upps_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI upps_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl upps_factory_vtbl =
{
    upps_factory_QI, upps_factory_AddRef, upps_factory_Release,
    upps_factory_GetIids, upps_factory_GetRuntimeClassName, upps_factory_GetTrustLevel,
    upps_factory_ActivateInstance,
};
static HRESULT WINAPI upps_agile_QI(IAgileObject *iface, REFIID iid, void **out)
{
    struct upps_statics_impl *impl = CONTAINING_RECORD(iface, struct upps_statics_impl, IAgileObject_iface);
    return upps_factory_QI(&impl->IActivationFactory_iface, iid, out);
}
static ULONG WINAPI upps_agile_AddRef(IAgileObject *iface)
{
    struct upps_statics_impl *impl = CONTAINING_RECORD(iface, struct upps_statics_impl, IAgileObject_iface);
    return upps_factory_AddRef(&impl->IActivationFactory_iface);
}
static ULONG WINAPI upps_agile_Release(IAgileObject *iface)
{
    struct upps_statics_impl *impl = CONTAINING_RECORD(iface, struct upps_statics_impl, IAgileObject_iface);
    return upps_factory_Release(&impl->IActivationFactory_iface);
}
static const struct IAgileObjectVtbl upps_agile_vtbl =
{
    upps_agile_QI, upps_agile_AddRef, upps_agile_Release,
};
DEFINE_IINSPECTABLE(upps_statics, IUserProfilePersonalizationSettingsStatics, struct upps_statics_impl, IActivationFactory_iface)
static HRESULT WINAPI upps_statics_get_Current(IUserProfilePersonalizationSettingsStatics *iface,
                                               IUserProfilePersonalizationSettings **value)
{
    if (!value) return E_POINTER;
    *value = &upps_singleton;
    return S_OK;
}
static HRESULT WINAPI upps_statics_IsSupported(IUserProfilePersonalizationSettingsStatics *iface, boolean *result)
{
    if (!result) return E_POINTER;
    *result = FALSE;
    return S_OK;
}
static const struct IUserProfilePersonalizationSettingsStaticsVtbl upps_statics_vtbl =
{
    upps_statics_QueryInterface, upps_statics_AddRef, upps_statics_Release,
    upps_statics_GetIids, upps_statics_GetRuntimeClassName, upps_statics_GetTrustLevel,
    upps_statics_get_Current, upps_statics_IsSupported,
};
static struct upps_statics_impl upps_statics =
{
    {&upps_factory_vtbl}, {&upps_statics_vtbl}, {&upps_agile_vtbl}, 1,
};

/* =====================================================================
 * Windows.System.Profile.PlatformAutomaticAppSignInManager
 * ===================================================================== */
struct auto_signin_statics_impl
{
    IActivationFactory IActivationFactory_iface;
    IPlatformAutomaticAppSignInManagerStatics IPlatformAutomaticAppSignInManagerStatics_iface;
    LONG ref;
};
static inline struct auto_signin_statics_impl *impl_from_auto_signin_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct auto_signin_statics_impl, IActivationFactory_iface);
}
static HRESULT WINAPI auto_signin_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct auto_signin_statics_impl *impl = impl_from_auto_signin_factory(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPlatformAutomaticAppSignInManagerStatics))
    {
        *out = &impl->IPlatformAutomaticAppSignInManagerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI auto_signin_factory_AddRef(IActivationFactory *iface) { return InterlockedIncrement(&impl_from_auto_signin_factory(iface)->ref); }
static ULONG WINAPI auto_signin_factory_Release(IActivationFactory *iface) { return InterlockedDecrement(&impl_from_auto_signin_factory(iface)->ref); }
static HRESULT WINAPI auto_signin_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_IPlatformAutomaticAppSignInManagerStatics;
    return S_OK;
}
static HRESULT WINAPI auto_signin_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.Profile.PlatformAutomaticAppSignInManager";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI auto_signin_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI auto_signin_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl auto_signin_factory_vtbl =
{
    auto_signin_factory_QI, auto_signin_factory_AddRef, auto_signin_factory_Release,
    auto_signin_factory_GetIids, auto_signin_factory_GetRuntimeClassName,
    auto_signin_factory_GetTrustLevel, auto_signin_factory_ActivateInstance,
};
DEFINE_IINSPECTABLE(auto_signin_statics, IPlatformAutomaticAppSignInManagerStatics, struct auto_signin_statics_impl, IActivationFactory_iface)
static HRESULT WINAPI auto_signin_get_Policy(IPlatformAutomaticAppSignInManagerStatics *iface, INT32 *value)
{
    if (!value) return E_POINTER;
    *value = 0; /* PlatformAutomaticAppSignInPolicy_Unknown */
    return S_OK;
}
static const struct IPlatformAutomaticAppSignInManagerStaticsVtbl auto_signin_statics_vtbl =
{
    auto_signin_statics_QueryInterface, auto_signin_statics_AddRef, auto_signin_statics_Release,
    auto_signin_statics_GetIids, auto_signin_statics_GetRuntimeClassName, auto_signin_statics_GetTrustLevel,
    auto_signin_get_Policy,
};
static struct auto_signin_statics_impl auto_signin_statics =
{
    {&auto_signin_factory_vtbl}, {&auto_signin_statics_vtbl}, 1,
};

/* =====================================================================
 * Windows.System.RemoteDesktop.InteractiveSession
 * ===================================================================== */
struct interactive_session_statics_impl
{
    IActivationFactory IActivationFactory_iface;
    IInteractiveSessionStatics IInteractiveSessionStatics_iface;
    LONG ref;
};
static inline struct interactive_session_statics_impl *impl_from_is_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct interactive_session_statics_impl, IActivationFactory_iface);
}
static HRESULT WINAPI is_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct interactive_session_statics_impl *impl = impl_from_is_factory(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IInteractiveSessionStatics))
    {
        *out = &impl->IInteractiveSessionStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI is_factory_AddRef(IActivationFactory *iface) { return InterlockedIncrement(&impl_from_is_factory(iface)->ref); }
static ULONG WINAPI is_factory_Release(IActivationFactory *iface) { return InterlockedDecrement(&impl_from_is_factory(iface)->ref); }
static HRESULT WINAPI is_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_IInteractiveSessionStatics;
    return S_OK;
}
static HRESULT WINAPI is_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.System.RemoteDesktop.InteractiveSession";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI is_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI is_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl is_factory_vtbl =
{
    is_factory_QI, is_factory_AddRef, is_factory_Release,
    is_factory_GetIids, is_factory_GetRuntimeClassName, is_factory_GetTrustLevel, is_factory_ActivateInstance,
};
DEFINE_IINSPECTABLE(is_statics, IInteractiveSessionStatics, struct interactive_session_statics_impl, IActivationFactory_iface)
static HRESULT WINAPI is_get_IsRemote(IInteractiveSessionStatics *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static const struct IInteractiveSessionStaticsVtbl is_statics_vtbl =
{
    is_statics_QueryInterface, is_statics_AddRef, is_statics_Release,
    is_statics_GetIids, is_statics_GetRuntimeClassName, is_statics_GetTrustLevel,
    is_get_IsRemote,
};
static struct interactive_session_statics_impl interactive_session_statics =
{
    {&is_factory_vtbl}, {&is_statics_vtbl}, 1,
};

/* =====================================================================
 * Windows.UI.Shell.TaskbarManager
 * ===================================================================== */
static HRESULT WINAPI taskbar_mgr_QI(ITaskbarManager *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ITaskbarManager))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI taskbar_mgr_AddRef(ITaskbarManager *iface) { return 2; }
static ULONG WINAPI taskbar_mgr_Release(ITaskbarManager *iface) { return 1; }
static HRESULT WINAPI taskbar_mgr_GetIids(ITaskbarManager *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_ITaskbarManager;
    return S_OK;
}
static HRESULT WINAPI taskbar_mgr_GetRuntimeClassName(ITaskbarManager *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.UI.Shell.TaskbarManager";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI taskbar_mgr_GetTrustLevel(ITaskbarManager *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI taskbar_mgr_get_IsSupported(ITaskbarManager *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI taskbar_mgr_get_IsPinningAllowed(ITaskbarManager *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI taskbar_mgr_IsCurrentAppPinnedAsync(ITaskbarManager *iface, IInspectable **op)
{
    if (op) *op = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI taskbar_mgr_IsAppListEntryPinnedAsync(ITaskbarManager *iface, IInspectable *entry, IInspectable **op)
{
    if (op) *op = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI taskbar_mgr_RequestPinCurrentAppAsync(ITaskbarManager *iface, IInspectable **op)
{
    if (op) *op = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI taskbar_mgr_RequestPinAppListEntryAsync(ITaskbarManager *iface, IInspectable *entry, IInspectable **op)
{
    if (op) *op = NULL;
    return E_NOTIMPL;
}
static const struct ITaskbarManagerVtbl taskbar_mgr_vtbl =
{
    taskbar_mgr_QI, taskbar_mgr_AddRef, taskbar_mgr_Release,
    taskbar_mgr_GetIids, taskbar_mgr_GetRuntimeClassName, taskbar_mgr_GetTrustLevel,
    taskbar_mgr_get_IsSupported, taskbar_mgr_get_IsPinningAllowed,
    taskbar_mgr_IsCurrentAppPinnedAsync, taskbar_mgr_IsAppListEntryPinnedAsync,
    taskbar_mgr_RequestPinCurrentAppAsync, taskbar_mgr_RequestPinAppListEntryAsync,
};
static ITaskbarManager taskbar_mgr_singleton = { &taskbar_mgr_vtbl };

struct taskbar_mgr_statics_impl
{
    IActivationFactory IActivationFactory_iface;
    ITaskbarManagerStatics ITaskbarManagerStatics_iface;
    LONG ref;
};
static inline struct taskbar_mgr_statics_impl *impl_from_tm_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct taskbar_mgr_statics_impl, IActivationFactory_iface);
}
static HRESULT WINAPI tm_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct taskbar_mgr_statics_impl *impl = impl_from_tm_factory(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ITaskbarManagerStatics))
    {
        *out = &impl->ITaskbarManagerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI tm_factory_AddRef(IActivationFactory *iface) { return InterlockedIncrement(&impl_from_tm_factory(iface)->ref); }
static ULONG WINAPI tm_factory_Release(IActivationFactory *iface) { return InterlockedDecrement(&impl_from_tm_factory(iface)->ref); }
static HRESULT WINAPI tm_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)
{
    if (!c || !i) return E_POINTER;
    *c = 1;
    if (!(*i = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    (*i)[0] = IID_ITaskbarManagerStatics;
    return S_OK;
}
static HRESULT WINAPI tm_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR cls[] = L"Windows.UI.Shell.TaskbarManager";
    if (!name) return E_POINTER;
    return WindowsCreateString(cls, ARRAY_SIZE(cls) - 1, name);
}
static HRESULT WINAPI tm_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI tm_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl tm_factory_vtbl =
{
    tm_factory_QI, tm_factory_AddRef, tm_factory_Release,
    tm_factory_GetIids, tm_factory_GetRuntimeClassName, tm_factory_GetTrustLevel, tm_factory_ActivateInstance,
};
DEFINE_IINSPECTABLE(tm_statics, ITaskbarManagerStatics, struct taskbar_mgr_statics_impl, IActivationFactory_iface)
static HRESULT WINAPI tm_statics_GetDefault(ITaskbarManagerStatics *iface, ITaskbarManager **result)
{
    if (!result) return E_POINTER;
    *result = &taskbar_mgr_singleton;
    return S_OK;
}
static const struct ITaskbarManagerStaticsVtbl tm_statics_vtbl =
{
    tm_statics_QueryInterface, tm_statics_AddRef, tm_statics_Release,
    tm_statics_GetIids, tm_statics_GetRuntimeClassName, tm_statics_GetTrustLevel,
    tm_statics_GetDefault,
};
static struct taskbar_mgr_statics_impl taskbar_mgr_statics =
{
    {&tm_factory_vtbl}, {&tm_statics_vtbl}, 1,
};

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    TRACE("clsid %s, riid %s, out %p.\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    return buffer_marshaler_get_class_object(clsid, riid, out);
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer = WindowsGetStringRawBuffer(classid, NULL);

    TRACE("classid %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_POINTER;
    *factory = NULL;

    if (!wcscmp(buffer, L"Windows.Foundation.Metadata.ApiInformation"))
        IActivationFactory_AddRef((*factory = &api_information_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.Foundation.PropertyValue"))
        IActivationFactory_AddRef((*factory = &property_value_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.Foundation.Collections.PropertySet"))
        IActivationFactory_AddRef((*factory = property_set_factory));
    else if (!wcscmp(buffer, L"Windows.Foundation.Collections.ValueSet"))
        IActivationFactory_AddRef((*factory = value_set_factory));
    else if (!wcscmp(buffer, L"Windows.Foundation.Collections.StringMap"))
        IActivationFactory_AddRef((*factory = string_map_factory));
    else if (!wcscmp(buffer, L"Windows.Foundation.MemoryBuffer"))
        IActivationFactory_AddRef((*factory = memory_buffer_activation_factory));
    else if (!wcscmp(buffer, L"Windows.Foundation.Deferral"))
        IActivationFactory_AddRef((*factory = deferral_activation_factory));
    else if (!wcscmp(buffer, L"Windows.Storage.Streams.Buffer"))
        IActivationFactory_AddRef((*factory = buffer_activation_factory));
    else if (!wcscmp(buffer, L"Windows.Storage.Streams.DataWriter"))
        IActivationFactory_AddRef((*factory = data_writer_activation_factory));
    else if (!wcscmp(buffer, L"Windows.Storage.Streams.DataReader"))
        IActivationFactory_AddRef((*factory = data_reader_activation_factory));
    else if (!wcscmp(buffer, L"Windows.Foundation.GuidHelper"))
        IActivationFactory_AddRef((*factory = &guid_helper_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.System.Diagnostics.ProcessDiagnosticInfo"))
        IActivationFactory_AddRef((*factory = &process_diagnostic_info_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.UI.ViewManagement.ApplicationViewScaling"))
        IActivationFactory_AddRef((*factory = &app_view_scaling_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.System.Power.PowerManager"))
        IActivationFactory_AddRef((*factory = &power_manager_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.Devices.Sensors.SimpleOrientationSensor"))
        IActivationFactory_AddRef((*factory = &simple_orientation_sensor_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.Devices.Sensors.Accelerometer"))
        IActivationFactory_AddRef((*factory = &accelerometer_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.Devices.Sensors.Gyrometer"))
        IActivationFactory_AddRef((*factory = &gyrometer_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.Devices.Power.Battery"))
        IActivationFactory_AddRef((*factory = &battery_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.System.Display.DisplayRequest"))
        IActivationFactory_AddRef((*factory = &display_request_factory));
    else if (!wcscmp(buffer, L"Windows.System.Diagnostics.Telemetry.PlatformTelemetryClient"))
        IActivationFactory_AddRef((*factory = &pt_client_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.System.Diagnostics.Telemetry.PlatformTelemetryRegistrationSettings"))
        IActivationFactory_AddRef((*factory = &pt_settings_factory));
    else if (!wcscmp(buffer, L"Windows.System.UserProfile.UserProfilePersonalizationSettings"))
        IActivationFactory_AddRef((*factory = &upps_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.System.Profile.PlatformAutomaticAppSignInManager"))
        IActivationFactory_AddRef((*factory = &auto_signin_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.System.RemoteDesktop.InteractiveSession"))
        IActivationFactory_AddRef((*factory = &interactive_session_statics.IActivationFactory_iface));
    else if (!wcscmp(buffer, L"Windows.UI.Shell.TaskbarManager"))
        IActivationFactory_AddRef((*factory = &taskbar_mgr_statics.IActivationFactory_iface));

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}

struct resolve_ns_result
{
    HSTRING *paths;
    DWORD paths_count;
    BOOL exact_found;
    HSTRING *sub_ns;
    DWORD sub_ns_count;
    BOOL any_matched;
};

static HRESULT resolve_ns_add_sub(struct resolve_ns_result *res, const WCHAR *seg, UINT32 seg_len)
{
    DWORD i;
    void *tmp;
    HRESULT hr;

    for (i = 0; i < res->sub_ns_count; i++)
    {
        UINT32 existing_len = 0;
        const WCHAR *existing = WindowsGetStringRawBuffer(res->sub_ns[i], &existing_len);
        if (existing_len == seg_len && !wcsnicmp(existing, seg, seg_len))
            return S_OK;
    }

    tmp = CoTaskMemRealloc(res->sub_ns, sizeof(*res->sub_ns) * (res->sub_ns_count + 1));
    if (!tmp) return E_OUTOFMEMORY;
    res->sub_ns = tmp;
    if (FAILED(hr = WindowsCreateString(seg, seg_len, &res->sub_ns[res->sub_ns_count])))
        return hr;
    res->sub_ns_count++;
    return S_OK;
}

static HRESULT resolve_ns_scan_dir(const WCHAR *dir, const WCHAR *nameW, UINT32 nameW_len,
        BOOL want_paths, BOOL want_subs, struct resolve_ns_result *res)
{
    WCHAR search_pattern[MAX_PATH];
    WIN32_FIND_DATAW find_data;
    HANDLE hsearch;
    HRESULT hr = S_OK;
    DWORD i;

    if (FAILED(hr = PathCchCombine(search_pattern, ARRAY_SIZE(search_pattern), dir, L"*.winmd")))
        return hr;

    hsearch = FindFirstFileW(search_pattern, &find_data);
    if (hsearch == INVALID_HANDLE_VALUE)
        return S_OK;

    do
    {
        const WCHAR *file_name = find_data.cFileName;
        ULONG file_name_len = wcslen(file_name);
        ULONG file_ns_len;
        BOOL is_exact, is_ancestor, is_descendant;

        if ((find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || file_name_len <= 6)
            continue;
        if (wcsicmp(file_name + file_name_len - 6, L".winmd"))
            continue;

        file_ns_len = file_name_len - 6;
        is_exact = (file_ns_len == nameW_len && !wcsnicmp(file_name, nameW, nameW_len));
        is_ancestor = (file_ns_len < nameW_len && !wcsnicmp(file_name, nameW, file_ns_len)
                       && nameW[file_ns_len] == '.');
        is_descendant = (nameW_len < file_ns_len && !wcsnicmp(file_name, nameW, nameW_len)
                         && file_name[nameW_len] == '.');

        if (!is_exact && !is_ancestor && !is_descendant)
            continue;
        res->any_matched = TRUE;

        if (want_subs && is_descendant)
        {
            const WCHAR *seg = file_name + nameW_len + 1;
            const WCHAR *seg_end = seg;
            while ((ULONG)(seg_end - file_name) < file_ns_len && *seg_end != '.')
                seg_end++;
            if (seg_end > seg)
            {
                if (FAILED(hr = resolve_ns_add_sub(res, seg, (UINT32)(seg_end - seg))))
                    break;
            }
        }

        if (want_paths && !res->exact_found)
        {
            WCHAR full_path[MAX_PATH];
            void *tmp;

            if (is_exact)
            {
                for (i = 0; i < res->paths_count; i++)
                    WindowsDeleteString(res->paths[i]);
                res->paths_count = 0;
                res->exact_found = TRUE;
            }
            tmp = CoTaskMemRealloc(res->paths, sizeof(*res->paths) * (res->paths_count + 1));
            if (!tmp)
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            res->paths = tmp;
            hr = PathCchCombine(full_path, ARRAY_SIZE(full_path), dir, file_name);
            if (FAILED(hr) || FAILED(hr = WindowsCreateString(full_path, wcslen(full_path),
                    &res->paths[res->paths_count])))
                break;
            res->paths_count++;
            if (is_exact && !want_subs)
                break;
        }
    } while (FindNextFileW(hsearch, &find_data));

    FindClose(hsearch);
    return hr;
}

HRESULT WINAPI RoResolveNamespace(HSTRING name, HSTRING windowsMetaDataDir,
                                  DWORD packageGraphDirsCount, const HSTRING *packageGraphDirs,
                                  DWORD *metaDataFilePathsCount, HSTRING **metaDataFilePaths,
                                  DWORD *subNamespacesCount, HSTRING **subNamespaces)
{
    struct resolve_ns_result res = {0};
    WCHAR metadata_path[MAX_PATH];
    UINT32 nameW_len = 0;
    const WCHAR *nameW;
    BOOL has_null = FALSE;
    HRESULT hr = S_OK;
    DWORD i;

    TRACE("name %s, windowsMetaDataDir %s, packageGraphDirsCount %lu, metaDataFilePaths %p, subNamespaces %p.\n",
            debugstr_hstring(name), debugstr_hstring(windowsMetaDataDir),
            packageGraphDirsCount, metaDataFilePaths, subNamespaces);

    if (metaDataFilePathsCount)
        *metaDataFilePathsCount = 0;
    if (metaDataFilePaths)
        *metaDataFilePaths = NULL;
    if (subNamespacesCount)
        *subNamespacesCount = 0;
    if (subNamespaces)
        *subNamespaces = NULL;

    if (WindowsIsStringEmpty(name))
        return E_INVALIDARG;
    WindowsStringHasEmbeddedNull(name, &has_null);
    if (has_null)
        return E_INVALIDARG;
    if (!metaDataFilePaths && !subNamespaces)
        return E_INVALIDARG;
    if (!!metaDataFilePathsCount != !!metaDataFilePaths)
        return E_INVALIDARG;
    if (!!subNamespacesCount != !!subNamespaces)
        return E_INVALIDARG;
    if (packageGraphDirsCount && !packageGraphDirs)
        return E_INVALIDARG;

    nameW = WindowsGetStringRawBuffer(name, &nameW_len);
    if (!validate_winrt_namespace_name(nameW, nameW_len))
        return RO_E_METADATA_NAME_NOT_FOUND;

    {
        BOOL is_windows_ns = (nameW_len == 7 && !wcsicmp(nameW, L"Windows")) ||
                             (nameW_len > 8 && !wcsnicmp(nameW, L"Windows.", 8));

        if (!WindowsIsStringEmpty(windowsMetaDataDir))
        {
            const WCHAR *custom_dir = WindowsGetStringRawBuffer(windowsMetaDataDir, NULL);
            hr = resolve_ns_scan_dir(custom_dir, nameW, nameW_len,
                    metaDataFilePaths != NULL, subNamespaces != NULL, &res);
        }
        else if (is_windows_ns)
        {
            if (SUCCEEDED(hr = get_windows_metadata_dir(metadata_path, ARRAY_SIZE(metadata_path))))
                hr = resolve_ns_scan_dir(metadata_path, nameW, nameW_len,
                        metaDataFilePaths != NULL, subNamespaces != NULL, &res);
        }

        if (!is_windows_ns)
        {
            for (i = 0; i < packageGraphDirsCount && SUCCEEDED(hr); i++)
            {
                if (WindowsIsStringEmpty(packageGraphDirs[i])) continue;
                hr = resolve_ns_scan_dir(WindowsGetStringRawBuffer(packageGraphDirs[i], NULL),
                        nameW, nameW_len, metaDataFilePaths != NULL, subNamespaces != NULL, &res);
            }
        }
    }

    if (FAILED(hr))
    {
        for (i = 0; i < res.paths_count; i++)
            WindowsDeleteString(res.paths[i]);
        CoTaskMemFree(res.paths);
        for (i = 0; i < res.sub_ns_count; i++)
            WindowsDeleteString(res.sub_ns[i]);
        CoTaskMemFree(res.sub_ns);
        return hr;
    }

    if (!res.any_matched)
    {
        CoTaskMemFree(res.paths);
        CoTaskMemFree(res.sub_ns);
        return RO_E_METADATA_NAME_NOT_FOUND;
    }

    if (metaDataFilePaths)
    {
        *metaDataFilePathsCount = res.paths_count;
        *metaDataFilePaths = res.paths;
    }
    if (subNamespaces)
    {
        *subNamespacesCount = res.sub_ns_count;
        *subNamespaces = res.sub_ns;
    }
    return S_OK;
}

struct parse_type_context
{
    DWORD allocated_parts_count;
    DWORD parts_count;
    HSTRING *parts;
};

static HRESULT add_part(struct parse_type_context *context, const WCHAR *part, size_t length)
{
    DWORD new_parts_count;
    HSTRING *new_parts;
    HRESULT hr;

    if (context->parts_count == context->allocated_parts_count)
    {
        new_parts_count = context->allocated_parts_count ? context->allocated_parts_count * 2 : 4;
        new_parts = CoTaskMemRealloc(context->parts, new_parts_count * sizeof(*context->parts));
        if (!new_parts)
            return E_OUTOFMEMORY;

        context->allocated_parts_count = new_parts_count;
        context->parts = new_parts;
    }

    if (FAILED(hr = WindowsCreateString(part, length, &context->parts[context->parts_count])))
        return hr;

    context->parts_count++;
    return S_OK;
}

static HRESULT parse_part(struct parse_type_context *context, const WCHAR *input, unsigned int length)
{
    const WCHAR *start, *end, *ptr;

    start = input;
    end = start + length;

    /* Remove leading spaces */
    while (start < end && *start == ' ')
        start++;

    /* Remove trailing spaces */
    while (end - 1 >= start && end[-1] == ' ')
        end--;

    /* Only contains spaces */
    if (start == end)
        return RO_E_METADATA_INVALID_TYPE_FORMAT;

    /* Has spaces in the middle */
    for (ptr = start; ptr < end; ptr++)
    {
        if (*ptr == ' ')
            return RO_E_METADATA_INVALID_TYPE_FORMAT;
    }

    return add_part(context, start, end - start);
}

static HRESULT parse_type(struct parse_type_context *context, const WCHAR *input, unsigned int length)
{
    unsigned int i, parameter_count, nested_level;
    const WCHAR *start, *end, *part_start, *ptr;
    HRESULT hr;

    start = input;
    end = start + length;
    part_start = start;
    ptr = start;

    /* Read until the end of input or '`' or '<' or '>' or ',' */
    while (ptr < end && *ptr != '`' && *ptr != '<' && *ptr != '>' && *ptr != ',')
        ptr++;

    /* If the type name has '`' and there are characters before '`' */
    if (ptr > start && ptr < end && *ptr == '`')
    {
        /* Move past the '`' */
        ptr++;

        /* Read the number of type parameters, expecting '1' to '9' */
        if (!(ptr < end && *ptr >= '1' && *ptr <= '9'))
            return RO_E_METADATA_INVALID_TYPE_FORMAT;
        parameter_count = *ptr - '0';

        /* Move past the number of type parameters, expecting '<' */
        ptr++;
        if (!(ptr < end && *ptr == '<'))
            return RO_E_METADATA_INVALID_TYPE_FORMAT;

        /* Add the name of parameterized interface, e.g., the "interface`1" in "interface`1<parameter>" */
        if (FAILED(hr = parse_part(context, part_start, ptr - part_start)))
            return hr;

        /* Move past the '<' */
        ptr++;
        nested_level = 1;

        /* Read parameters inside brackets, e.g., the "p1" and "p2" in "interface`2<p1, p2>" */
        for (i = 0; i < parameter_count; i++)
        {
            /* Read a new parameter */
            part_start = ptr;

            /* Read until ','. The comma must be at the same nested bracket level */
            while (ptr < end)
            {
                if (*ptr == '<')
                {
                    nested_level++;
                    ptr++;
                }
                else if (*ptr == '>')
                {
                    /* The last parameter before '>' */
                    if (i == parameter_count - 1 && nested_level == 1)
                    {
                        if (FAILED(hr = parse_type(context, part_start, ptr - part_start)))
                            return hr;

                        nested_level--;
                        ptr++;

                        /* Finish reading all parameters */
                        break;
                    }

                    nested_level--;
                    ptr++;
                }
                else if (*ptr == ',' && nested_level == 1)
                {
                    /* Parse the parameter, which can be another parameterized type */
                    if (FAILED(hr = parse_type(context, part_start, ptr - part_start)))
                        return hr;

                    /* Move past the ',' */
                    ptr++;

                    /* Finish reading one parameter */
                    break;
                }
                else
                {
                    ptr++;
                }
            }
        }

        /* Mismatching brackets or not enough parameters */
        if (nested_level != 0 || i != parameter_count)
            return RO_E_METADATA_INVALID_TYPE_FORMAT;

        /* The remaining characters must be spaces */
        while (ptr < end)
        {
            if (*ptr++ != ' ')
                return RO_E_METADATA_INVALID_TYPE_FORMAT;
        }

        return S_OK;
    }
    /* Contain invalid '`', '<', '>' or ',' */
    else if (ptr != end)
    {
        return RO_E_METADATA_INVALID_TYPE_FORMAT;
    }
    /* Non-parameterized */
    else
    {
        return parse_part(context, part_start, ptr - part_start);
    }
}

HRESULT WINAPI RoParseTypeName(HSTRING type_name, DWORD *parts_count, HSTRING **parts)
{
    struct parse_type_context context = {0};
    const WCHAR *input;
    unsigned int i;
    HRESULT hr;

    TRACE("%s %p %p.\n", debugstr_hstring(type_name), parts_count, parts);

    /* Empty string */
    if (!WindowsGetStringLen(type_name))
        return E_INVALIDARG;

    input = WindowsGetStringRawBuffer(type_name, NULL);
    /* The string has a leading space */
    if (input[0] == ' ')
        return RO_E_METADATA_INVALID_TYPE_FORMAT;

    *parts_count = 0;
    *parts = NULL;
    if (FAILED(hr = parse_type(&context, input, wcslen(input))))
    {
        for (i = 0; i < context.parts_count; i++)
            WindowsDeleteString(context.parts[i]);
        CoTaskMemFree(context.parts);
        return hr;
    }

    *parts_count = context.parts_count;
    *parts = context.parts;
    return S_OK;
}
