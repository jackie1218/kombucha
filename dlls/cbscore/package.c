/*
 * Component-Based Servicing Core Engine - ICbsPackage, ICbsUpdate, ICbsCapability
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

#include "cbscore_private.h"

struct cbs_package
{
    ICbsPackage ICbsPackage_iface;
    LONG ref;
    struct cbs_session_impl *session;
    struct cbs_package_data *data;
    WCHAR **sources;
    UINT source_count;
    HRESULT last_error;
};

struct cbs_update
{
    ICbsUpdate ICbsUpdate_iface;
    LONG ref;
    struct cbs_package *pkg;
    struct cbs_update_data *data;
};

struct cbs_capability
{
    ICbsCapability2 ICbsCapability2_iface;
    LONG ref;
    struct cbs_session_impl *session;
    WCHAR *cap_name;
    WCHAR *display_name;
    WCHAR *description;
    WCHAR *feature_name;
    ULONG download_size;
    ULONG install_size;
    CbsInstallState target_state;
    BOOL has_pending_change;
    HRESULT last_error;
};

static inline struct cbs_package *impl_from_ICbsPackage(ICbsPackage *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_package, ICbsPackage_iface);
}

static inline struct cbs_update *impl_from_ICbsUpdate(ICbsUpdate *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_update, ICbsUpdate_iface);
}

static inline struct cbs_capability *impl_from_ICbsCapability2(ICbsCapability2 *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_capability, ICbsCapability2_iface);
}

/* ======================== IEnumCbsUpdate ======================== */

struct cbs_enum_update
{
    IEnumCbsUpdate IEnumCbsUpdate_iface;
    LONG ref;
    ICbsUpdate **items;
    UINT count;
    UINT pos;
};

static inline struct cbs_enum_update *impl_from_IEnumCbsUpdate(IEnumCbsUpdate *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_enum_update, IEnumCbsUpdate_iface);
}

static HRESULT WINAPI enum_upd_QueryInterface(IEnumCbsUpdate *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IEnumCbsUpdate))
    {
        *ppv = iface;
        IEnumCbsUpdate_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI enum_upd_AddRef(IEnumCbsUpdate *iface)
{
    return InterlockedIncrement(&impl_from_IEnumCbsUpdate(iface)->ref);
}

static ULONG WINAPI enum_upd_Release(IEnumCbsUpdate *iface)
{
    struct cbs_enum_update *This = impl_from_IEnumCbsUpdate(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        UINT i;
        for (i = 0; i < This->count; i++)
            ICbsUpdate_Release(This->items[i]);
        free(This->items);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI enum_upd_Next(IEnumCbsUpdate *iface, UINT celt, ICbsUpdate **rgpCol, UINT *pbFetched)
{
    struct cbs_enum_update *This = impl_from_IEnumCbsUpdate(iface);
    UINT fetched = 0;

    if (!rgpCol) return E_POINTER;
    if (celt != 1 && !pbFetched) return E_INVALIDARG;

    while (fetched < celt && This->pos < This->count)
    {
        rgpCol[fetched] = This->items[This->pos++];
        ICbsUpdate_AddRef(rgpCol[fetched]);
        fetched++;
    }
    if (pbFetched) *pbFetched = fetched;
    return fetched == celt ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_upd_Skip(IEnumCbsUpdate *iface, UINT celt)
{
    struct cbs_enum_update *This = impl_from_IEnumCbsUpdate(iface);
    if (celt <= This->count - This->pos)
    {
        This->pos += celt;
        return S_OK;
    }
    This->pos = This->count;
    return S_FALSE;
}

static HRESULT WINAPI enum_upd_Reset(IEnumCbsUpdate *iface)
{
    impl_from_IEnumCbsUpdate(iface)->pos = 0;
    return S_OK;
}

static HRESULT WINAPI enum_upd_Clone(IEnumCbsUpdate *iface, IEnumCbsUpdate **ppEnum)
{
    struct cbs_enum_update *This = impl_from_IEnumCbsUpdate(iface);
    HRESULT hr = cbs_enum_update_create(This->items, This->count, ppEnum);
    if (SUCCEEDED(hr))
        impl_from_IEnumCbsUpdate(*ppEnum)->pos = This->pos;
    return hr;
}

static const IEnumCbsUpdateVtbl cbs_enum_update_vtbl =
{
    enum_upd_QueryInterface,
    enum_upd_AddRef,
    enum_upd_Release,
    enum_upd_Next,
    enum_upd_Skip,
    enum_upd_Reset,
    enum_upd_Clone,
};

HRESULT cbs_enum_update_create(ICbsUpdate **items, UINT count, IEnumCbsUpdate **out)
{
    struct cbs_enum_update *obj;
    UINT i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->IEnumCbsUpdate_iface.lpVtbl = &cbs_enum_update_vtbl;
    obj->ref = 1;
    if (count)
    {
        if (!(obj->items = calloc(count, sizeof(*obj->items))))
        {
            free(obj);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            obj->items[i] = items[i];
            ICbsUpdate_AddRef(obj->items[i]);
        }
        obj->count = count;
    }
    *out = &obj->IEnumCbsUpdate_iface;
    return S_OK;
}

/* ======================== ICbsUpdate ======================== */

static HRESULT WINAPI update_QueryInterface(ICbsUpdate *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICbsUpdate))
    {
        *ppv = iface;
        ICbsUpdate_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI update_AddRef(ICbsUpdate *iface)
{
    return InterlockedIncrement(&impl_from_ICbsUpdate(iface)->ref);
}

static ULONG WINAPI update_Release(ICbsUpdate *iface)
{
    struct cbs_update *This = impl_from_ICbsUpdate(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        ICbsPackage_Release(&This->pkg->ICbsPackage_iface);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI update_GetProperty(ICbsUpdate *iface, CbsUpdateProperty prop, LPWSTR *pValue)
{
    struct cbs_update *This = impl_from_ICbsUpdate(iface);
    const WCHAR *val = NULL;

    if (!pValue) return E_POINTER;
    *pValue = NULL;

    switch (prop)
    {
    case CbsUpdatePropertyName:         val = This->data->name ? This->data->name : L""; break;
    case CbsUpdatePropertyDisplayName:  val = This->data->display_name ? This->data->display_name : This->data->name; break;
    case CbsUpdatePropertyDescription:  val = This->data->description ? This->data->description : L""; break;
    case CbsUpdatePropertyDisplayFile:  val = This->data->display_file ? This->data->display_file : L""; break;
    case CbsUpdatePropertyRestart:      val = This->data->restart ? This->data->restart : L"Possible"; break;
    case CbsUpdatePropertyPsfName:      val = L""; break;
    case CbsUpdatePropertyDownloadSize: val = L"0"; break;
    default:
        return E_INVALIDARG;
    }
    *pValue = cbs_alloc_str(val ? val : L"");
    return *pValue ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI update_GetPackage(ICbsUpdate *iface, ICbsPackage **pPackage)
{
    struct cbs_update *This = impl_from_ICbsUpdate(iface);
    if (!pPackage) return E_POINTER;
    *pPackage = &This->pkg->ICbsPackage_iface;
    ICbsPackage_AddRef(*pPackage);
    return S_OK;
}

static HRESULT WINAPI update_GetParentUpdate(ICbsUpdate *iface, UINT index, LPWSTR *pParent, LPWSTR *pSet)
{
    struct cbs_update *This = impl_from_ICbsUpdate(iface);

    if (!pParent || !pSet) return E_POINTER;
    *pParent = NULL;
    *pSet = NULL;

    if (index != 0 || !This->data->parent || !This->data->parent[0])
        return S_FALSE;

    *pParent = cbs_alloc_str(This->data->parent);
    *pSet = cbs_alloc_str(This->data->parent_set ? This->data->parent_set : L"");
    if (!*pParent || !*pSet)
    {
        cbs_free_str(*pParent);
        cbs_free_str(*pSet);
        *pParent = *pSet = NULL;
        return E_OUTOFMEMORY;
    }
    return S_OK;
}

static HRESULT WINAPI update_GetCapability(ICbsUpdate *iface, CbsApplicability *pApplicability,
                                           CbsSelectability *pSelectability)
{
    struct cbs_update *This = impl_from_ICbsUpdate(iface);
    if (!pApplicability || !pSelectability) return E_POINTER;
    *pApplicability = This->data->applicability;
    *pSelectability = This->data->selectability;
    return S_OK;
}

static HRESULT WINAPI update_GetDeclaredSet(ICbsUpdate *iface, UINT index, LPWSTR *pSet,
                                            CbsCardinality *pCardinality)
{
    if (pSet) *pSet = NULL;
    if (pCardinality) *pCardinality = CbsCardinalityNone;
    return E_NOTIMPL;
}

static HRESULT WINAPI update_GetInstallState(ICbsUpdate *iface, CbsInstallState *pCurrentState,
                                             CbsInstallState *pIntendedState, CbsInstallState *pRequestState)
{
    struct cbs_update *This = impl_from_ICbsUpdate(iface);
    CbsInstallState intended;

    if (!pCurrentState || !pIntendedState || !pRequestState) return E_POINTER;

    *pCurrentState = This->data->current_state;
    if (This->data->has_pending_change)
    {
        *pRequestState = This->data->requested_state;
        if (This->data->requested_state == CbsInstallStateInstallRequested)
            intended = CbsInstallStateInstalled;
        else if (This->data->requested_state == CbsInstallStateUninstallRequested)
            intended = (This->data->requested_options & 1) ? CbsInstallStateAbsent : CbsInstallStateStaged;
        else
            intended = This->data->current_state;
    }
    else
    {
        *pRequestState = This->data->current_state;
        intended = This->data->current_state;
    }
    *pIntendedState = intended;
    return S_OK;
}

static HRESULT WINAPI update_SetInstallState(ICbsUpdate *iface, UINT options, CbsInstallState eTargetState)
{
    struct cbs_update *This = impl_from_ICbsUpdate(iface);
    HRESULT hr = S_OK;

    if (options & ~1u)
        return E_INVALIDARG;

    cbs_session_lock(This->pkg->session);
    if (cbs_session_is_finalized(This->pkg->session))
    {
        cbs_session_unlock(This->pkg->session);
        return CBS_E_SESSION_FINALIZED;
    }
    if (cbs_session_is_readonly(This->pkg->session))
    {
        cbs_session_unlock(This->pkg->session);
        return CBS_E_SESSION_READONLY;
    }

    switch (eTargetState)
    {
    case CbsInstallStateCancel:
        This->data->has_pending_change = FALSE;
        This->data->requested_state = This->data->current_state;
        This->data->requested_options = 0;
        break;
    case CbsInstallStateDefault:
    case CbsInstallStateUninstallRequested:
    case CbsInstallStateInstallRequested:
        hr = cbs_session_register_package(This->pkg->session, This->pkg->data, NULL);
        if (SUCCEEDED(hr))
        {
            This->data->has_pending_change = TRUE;
            This->data->requested_state = eTargetState;
            This->data->requested_options = options;
        }
        break;
    default:
        hr = CBS_E_INVALID_INSTALL_STATE;
        break;
    }
    cbs_session_unlock(This->pkg->session);
    return hr;
}

static const ICbsUpdateVtbl cbs_update_vtbl =
{
    update_QueryInterface,
    update_AddRef,
    update_Release,
    update_GetProperty,
    update_GetPackage,
    update_GetParentUpdate,
    update_GetCapability,
    update_GetDeclaredSet,
    update_GetInstallState,
    update_SetInstallState,
};

static HRESULT cbs_update_create(struct cbs_package *pkg, struct cbs_update_data *data, ICbsUpdate **out)
{
    struct cbs_update *obj;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->ICbsUpdate_iface.lpVtbl = &cbs_update_vtbl;
    obj->ref = 1;
    obj->pkg = pkg;
    obj->data = data;
    ICbsPackage_AddRef(&pkg->ICbsPackage_iface);
    *out = &obj->ICbsUpdate_iface;
    return S_OK;
}

/* ======================== ICbsPackage ======================== */

static HRESULT WINAPI package_QueryInterface(ICbsPackage *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICbsPackage))
    {
        *ppv = iface;
        ICbsPackage_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI package_AddRef(ICbsPackage *iface)
{
    return InterlockedIncrement(&impl_from_ICbsPackage(iface)->ref);
}

static ULONG WINAPI package_Release(ICbsPackage *iface)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        UINT i;
        if (This->session)
            cbs_session_release(This->session);
        for (i = 0; i < This->source_count; i++)
            free(This->sources[i]);
        free(This->sources);
        cbs_package_data_free(This->data);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI package_GetIdentity(ICbsPackage *iface, ICbsIdentity **pIdentity)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    if (!pIdentity) return E_POINTER;
    return cbs_identity_create_from_string(This->data->identity_str, pIdentity);
}

static void format_filetime_timestamp(UINT64 ft64, WCHAR *buf, SIZE_T cch)
{
    FILETIME ft;
    SYSTEMTIME st;
    if (!ft64)
    {
        buf[0] = 0;
        return;
    }
    ft.dwLowDateTime = (DWORD)(ft64 & 0xffffffffu);
    ft.dwHighDateTime = (DWORD)(ft64 >> 32);
    if (FileTimeToSystemTime(&ft, &st))
        swprintf(buf, cch, L"%04u/%02u/%02u/%02u:%02u:%02u",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    else
        buf[0] = 0;
}

static HRESULT WINAPI package_GetProperty(ICbsPackage *iface, CbsPackageProperty prop, LPWSTR *pValue)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    const WCHAR *val = NULL;
    WCHAR numbuf[64];

    if (!pValue) return E_POINTER;
    *pValue = NULL;

    switch (prop)
    {
    case CbsPackagePropertyIdentityString:           val = This->data->identity_str; break;
    case CbsPackagePropertyDisplayName:              val = This->data->display_name ? This->data->display_name : This->data->name; break;
    case CbsPackagePropertyDescription:              val = This->data->description ? This->data->description : L""; break;
    case CbsPackagePropertyRestart:                  val = This->data->restart ? This->data->restart : L"Possible"; break;
    case CbsPackagePropertyInstallGroup:             val = L""; break;
    case CbsPackagePropertyHidden:                   val = (This->data->visibility == 2) ? L"true" : L"false"; break;
    case CbsPackagePropertyKeyword:                  val = L""; break;
    case CbsPackagePropertyReleaseType:              val = This->data->release_type ? This->data->release_type : L"Update"; break;
    case CbsPackagePropertyProductName:              val = This->data->product_name ? This->data->product_name : L"Microsoft-Windows-Foundation"; break;
    case CbsPackagePropertyProductVersion:           val = This->data->product_version ? This->data->product_version : (This->data->version ? This->data->version : L""); break;
    case CbsPackagePropertyPermanence:               val = This->data->permanence ? This->data->permanence : L"removable"; break;
    case CbsPackagePropertyCompany:                  val = This->data->company ? This->data->company : L"Microsoft Corporation"; break;
    case CbsPackagePropertyCopyright:                val = This->data->copyright ? This->data->copyright : L""; break;
    case CbsPackagePropertySupportInformation:       val = This->data->support_info ? This->data->support_info : L""; break;
    case CbsPackagePropertyCreationTimeStamp:
    case CbsPackagePropertyLastUpdateTimeStamp:
    case CbsPackagePropertyInstallTimeStamp:
        format_filetime_timestamp(This->data->install_time, numbuf, ARRAY_SIZE(numbuf));
        val = numbuf;
        break;
    case CbsPackagePropertyInstallPackageName:       val = This->data->install_name ? This->data->install_name : L""; break;
    case CbsPackagePropertyInstallLocation:          val = This->data->install_location ? This->data->install_location : L""; break;
    case CbsPackagePropertyInstallClient:            val = This->data->install_client ? This->data->install_client : L""; break;
    case CbsPackagePropertyInstallUserName:          val = This->data->install_user ? This->data->install_user : L"S-1-5-18"; break;
    case CbsPackagePropertyExtendedError:            val = L""; break;
    case CbsPackagePropertyPended:                   val = L"false"; break;
    case CbsPackagePropertyHotpatch:                 val = L"false"; break;
    case CbsPackagePropertyExclusive:                val = L"false"; break;
    case CbsPackagePropertyAllowedOffline:           val = L"true"; break;
    case CbsPackagePropertyCompletelyOfflineCapable: val = L"Yes"; break;
    case CbsPackagePropertyScavengeSequence:         val = L"0"; break;
    case CbsPackagePropertyPackageSize:
        swprintf(numbuf, ARRAY_SIZE(numbuf), L"%llu", (unsigned long long)This->data->package_size);
        val = numbuf;
        break;
    case CbsPackagePropertySupersededTime:           val = L""; break;
    case CbsPackagePropertyStackUpdate:              val = L"false"; break;
    case CbsPackagePropertyReleaseQuality:           val = L""; break;
    case CbsPackagePropertyCapabilityIdentity:       val = This->data->capability_id ? This->data->capability_id : L""; break;
    case CbsPackagePropertyRequiresPriorReboot:      val = L"false"; break;
    case CbsPackagePropertyOSUpgradePackage:         val = L"false"; break;
    case CbsPackagePropertyIsSelfOwned:              val = L"false"; break;
    default:
        return E_INVALIDARG;
    }

    *pValue = cbs_alloc_str(val ? val : L"");
    return *pValue ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI package_EnumerateUpdates(ICbsPackage *iface, CbsApplicability eApplicability,
                                               CbsSelectability eSelectability, IEnumCbsUpdate **ppUpdateList)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    struct cbs_update_data *u;
    ICbsUpdate **arr = NULL;
    UINT count = 0, cap = 0, i;
    HRESULT hr;

    if (!ppUpdateList) return E_POINTER;
    *ppUpdateList = NULL;

    LIST_FOR_EACH_ENTRY(u, &This->data->updates, struct cbs_update_data, entry)
    {
        ICbsUpdate *upd;
        if (eApplicability && !(u->applicability & eApplicability)) continue;
        if (eSelectability && !(u->selectability & eSelectability)) continue;

        if (count == cap)
        {
            UINT new_cap = cap ? cap * 2 : 16;
            ICbsUpdate **tmp = realloc(arr, new_cap * sizeof(*arr));
            if (!tmp) { hr = E_OUTOFMEMORY; goto fail; }
            arr = tmp;
            cap = new_cap;
        }
        hr = cbs_update_create(This, u, &upd);
        if (FAILED(hr)) goto fail;
        arr[count++] = upd;
    }

    hr = cbs_enum_update_create(arr, count, ppUpdateList);
fail:
    for (i = 0; i < count; i++)
        ICbsUpdate_Release(arr[i]);
    free(arr);
    return hr;
}

static HRESULT WINAPI package_GetUpdate(ICbsPackage *iface, LPCWSTR szUpdateName, ICbsUpdate **pUpdate)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    struct cbs_update_data *u;

    if (!szUpdateName || !pUpdate) return E_POINTER;
    *pUpdate = NULL;
    if (!szUpdateName[0]) return CBS_E_UNKNOWN_UPDATE;

    LIST_FOR_EACH_ENTRY(u, &This->data->updates, struct cbs_update_data, entry)
    {
        if (!wcsicmp(u->name, szUpdateName))
            return cbs_update_create(This, u, pUpdate);
    }
    return CBS_E_UNKNOWN_UPDATE;
}

static HRESULT WINAPI package_AddSource(ICbsPackage *iface, LPCWSTR basePath)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    WCHAR **tmp, *copy;

    if (!basePath) return E_POINTER;
    if (!basePath[0]) return E_INVALIDARG;
    if (!(copy = wcsdup(basePath))) return E_OUTOFMEMORY;
    if (!(tmp = realloc(This->sources, (This->source_count + 1) * sizeof(*tmp))))
    {
        free(copy);
        return E_OUTOFMEMORY;
    }
    This->sources = tmp;
    This->sources[This->source_count++] = copy;
    return S_OK;
}

static HRESULT WINAPI package_RemoveSource(ICbsPackage *iface, LPCWSTR basePath)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    UINT i;

    if (!basePath) return E_POINTER;
    for (i = 0; i < This->source_count; i++)
    {
        if (!wcsicmp(This->sources[i], basePath))
        {
            free(This->sources[i]);
            memmove(&This->sources[i], &This->sources[i + 1],
                    (This->source_count - i - 1) * sizeof(*This->sources));
            This->source_count--;
            return S_OK;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

static HRESULT WINAPI package_EnumerateSources(ICbsPackage *iface, IEnumString **pSourceList)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    if (!pSourceList) return E_POINTER;
    return cbs_enum_string_create(This->sources, This->source_count, pSourceList);
}

static HRESULT WINAPI package_EvaluateApplicability(ICbsPackage *iface, UINT option,
                                                    CbsInstallState *pApplicabilityState,
                                                    CbsInstallState *pCurrentState)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    CbsInstallState applicable = CbsInstallStateInstalled;

    if (!pApplicabilityState || !pCurrentState) return E_POINTER;

#ifdef __i386__
    if (This->data->arch && !wcsicmp(This->data->arch, L"amd64"))
        applicable = CbsInstallStateAbsent;
#endif

    *pApplicabilityState = applicable;
    *pCurrentState = This->data->current_state;
    return S_OK;
}

static HRESULT WINAPI package_InitiateChanges(ICbsPackage *iface, UINT installOptions,
                                              CbsInstallState targetState, ICbsUIHandler *pUIHandler)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);
    HRESULT hr;

    if (This->data->manifest_only)
        return CBS_E_INVALID_PACKAGE;

    switch (targetState)
    {
    case CbsInstallStateDefault:
    case CbsInstallStateAbsent:
    case CbsInstallStateResolved:
    case CbsInstallStateStaged:
    case CbsInstallStateUninstallRequested:
    case CbsInstallStateInstalled:
    case CbsInstallStatePermanent:
        break;
    default:
        return CBS_E_INVALID_INSTALL_STATE;
    }

    if ((This->data->current_state == CbsInstallStatePermanent ||
         (This->data->permanence && !wcsicmp(This->data->permanence, L"permanent"))) &&
        (targetState == CbsInstallStateAbsent || targetState == CbsInstallStateUninstallRequested))
        return CBS_E_CANNOT_REMOVE;

    cbs_session_lock(This->session);
    if (cbs_session_is_finalized(This->session))
    {
        cbs_session_unlock(This->session);
        return CBS_E_SESSION_FINALIZED;
    }
    if (cbs_session_is_readonly(This->session))
    {
        cbs_session_unlock(This->session);
        return CBS_E_SESSION_READONLY;
    }

    hr = cbs_session_register_package(This->session, This->data, pUIHandler);
    if (SUCCEEDED(hr))
    {
        This->data->target_state = targetState;
        This->data->has_pending_change = TRUE;
    }
    cbs_session_unlock(This->session);
    return hr;
}

static HRESULT WINAPI package_Status(ICbsPackage *iface, CbsInstallState *pProgressState, HRESULT *pLastError)
{
    struct cbs_package *This = impl_from_ICbsPackage(iface);

    if (!pProgressState || !pLastError) return E_POINTER;
    if (This->data->manifest_only) return CBS_E_INVALID_PACKAGE;
    *pProgressState = This->data->current_state;
    *pLastError = This->last_error;
    return S_OK;
}

static HRESULT WINAPI package_ResourcesToCheck(ICbsPackage *iface, CbsResourceType resourceType,
                                               IEnumString **pResourceList)
{
    if (!pResourceList) return E_POINTER;
    *pResourceList = NULL;
    if (resourceType != CbsResourceTypeProcess && resourceType != CbsResourceTypeService)
        return E_INVALIDARG;
    return cbs_enum_string_create(NULL, 0, pResourceList);
}

static const ICbsPackageVtbl cbs_package_vtbl =
{
    package_QueryInterface,
    package_AddRef,
    package_Release,
    package_GetIdentity,
    package_GetProperty,
    package_EnumerateUpdates,
    package_GetUpdate,
    package_AddSource,
    package_RemoveSource,
    package_EnumerateSources,
    package_EvaluateApplicability,
    package_InitiateChanges,
    package_Status,
    package_ResourcesToCheck,
};

HRESULT cbs_package_create(struct cbs_session_impl *session, struct cbs_package_data *data, IUnknown **out)
{
    struct cbs_package *obj;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->ICbsPackage_iface.lpVtbl = &cbs_package_vtbl;
    obj->ref = 1;
    obj->session = session;
    if (session) cbs_session_addref(session);
    obj->data = data;
    *out = (IUnknown *)&obj->ICbsPackage_iface;
    return S_OK;
}

/* ======================== IEnumCbsCapability ======================== */

struct cbs_enum_capability
{
    IEnumCbsCapability IEnumCbsCapability_iface;
    LONG ref;
    ICbsCapability **items;
    UINT count;
    UINT pos;
};

static inline struct cbs_enum_capability *impl_from_IEnumCbsCapability(IEnumCbsCapability *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_enum_capability, IEnumCbsCapability_iface);
}

static HRESULT WINAPI enum_cap_QueryInterface(IEnumCbsCapability *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IEnumCbsCapability))
    {
        *ppv = iface;
        IEnumCbsCapability_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI enum_cap_AddRef(IEnumCbsCapability *iface)
{
    return InterlockedIncrement(&impl_from_IEnumCbsCapability(iface)->ref);
}

static ULONG WINAPI enum_cap_Release(IEnumCbsCapability *iface)
{
    struct cbs_enum_capability *This = impl_from_IEnumCbsCapability(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        UINT i;
        for (i = 0; i < This->count; i++)
            ICbsCapability_Release(This->items[i]);
        free(This->items);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI enum_cap_Next(IEnumCbsCapability *iface, UINT celt, ICbsCapability **rgpCol, UINT *pbFetched)
{
    struct cbs_enum_capability *This = impl_from_IEnumCbsCapability(iface);
    UINT fetched = 0;

    if (!rgpCol) return E_POINTER;
    if (celt != 1 && !pbFetched) return E_INVALIDARG;

    while (fetched < celt && This->pos < This->count)
    {
        rgpCol[fetched] = This->items[This->pos++];
        ICbsCapability_AddRef(rgpCol[fetched]);
        fetched++;
    }
    if (pbFetched) *pbFetched = fetched;
    return fetched == celt ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_cap_Skip(IEnumCbsCapability *iface, UINT celt)
{
    struct cbs_enum_capability *This = impl_from_IEnumCbsCapability(iface);
    if (celt <= This->count - This->pos)
    {
        This->pos += celt;
        return S_OK;
    }
    This->pos = This->count;
    return S_FALSE;
}

static HRESULT WINAPI enum_cap_Reset(IEnumCbsCapability *iface)
{
    impl_from_IEnumCbsCapability(iface)->pos = 0;
    return S_OK;
}

static HRESULT WINAPI enum_cap_Clone(IEnumCbsCapability *iface, IEnumCbsCapability **ppEnum)
{
    struct cbs_enum_capability *This = impl_from_IEnumCbsCapability(iface);
    HRESULT hr = cbs_enum_capability_create(This->items, This->count, ppEnum);
    if (SUCCEEDED(hr))
        impl_from_IEnumCbsCapability(*ppEnum)->pos = This->pos;
    return hr;
}

static const IEnumCbsCapabilityVtbl cbs_enum_capability_vtbl =
{
    enum_cap_QueryInterface,
    enum_cap_AddRef,
    enum_cap_Release,
    enum_cap_Next,
    enum_cap_Skip,
    enum_cap_Reset,
    enum_cap_Clone,
};

HRESULT cbs_enum_capability_create(ICbsCapability **items, UINT count, IEnumCbsCapability **out)
{
    struct cbs_enum_capability *obj;
    UINT i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->IEnumCbsCapability_iface.lpVtbl = &cbs_enum_capability_vtbl;
    obj->ref = 1;
    if (count)
    {
        if (!(obj->items = calloc(count, sizeof(*obj->items))))
        {
            free(obj);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            obj->items[i] = items[i];
            ICbsCapability_AddRef(obj->items[i]);
        }
        obj->count = count;
    }
    *out = &obj->IEnumCbsCapability_iface;
    return S_OK;
}

/* ======================== ICbsCapability / ICbsCapability2 ======================== */

static CbsInstallState query_feature_state_in_foundation(const WCHAR *feature_name)
{
    WCHAR *found_id = cbs_get_foundation_identity();
    HKEY hroot, hpkg, hupd;
    CbsInstallState st = CbsInstallStateStaged;

    if (!found_id) return st;
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_READ, &hroot))
    {
        if (!RegOpenKeyExW(hroot, found_id, 0, KEY_READ, &hpkg))
        {
            if (!RegOpenKeyExW(hpkg, L"Updates", 0, KEY_READ, &hupd))
            {
                DWORD val = CbsStateStaged, type = 0, sz = sizeof(val);
                if (!RegQueryValueExW(hupd, feature_name, NULL, &type, (BYTE *)&val, &sz) &&
                    type == REG_DWORD && sz == sizeof(val))
                    st = cbs_state_to_install_state((CbsState)val);
                RegCloseKey(hupd);
            }
            RegCloseKey(hpkg);
        }
        RegCloseKey(hroot);
    }
    free(found_id);
    return st;
}

static HRESULT WINAPI cap_QueryInterface(ICbsCapability2 *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICbsPackage) ||
        IsEqualIID(riid, &IID_ICbsCapability) || IsEqualIID(riid, &IID_ICbsCapability2))
    {
        *ppv = iface;
        ICbsCapability2_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cap_AddRef(ICbsCapability2 *iface)
{
    return InterlockedIncrement(&impl_from_ICbsCapability2(iface)->ref);
}

static ULONG WINAPI cap_Release(ICbsCapability2 *iface)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        if (This->session) cbs_session_release(This->session);
        free(This->cap_name);
        free(This->display_name);
        free(This->description);
        free(This->feature_name);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI cap_GetIdentity(ICbsCapability2 *iface, ICbsIdentity **pIdentity)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    return cbs_identity_create_from_string(This->cap_name, pIdentity);
}

static HRESULT WINAPI cap_GetProperty(ICbsCapability2 *iface, CbsPackageProperty prop, LPWSTR *pValue)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    const WCHAR *val = L"";
    if (!pValue) return E_POINTER;
    *pValue = NULL;
    switch (prop)
    {
    case CbsPackagePropertyIdentityString:
    case CbsPackagePropertyCapabilityIdentity: val = This->cap_name; break;
    case CbsPackagePropertyDisplayName:        val = This->display_name; break;
    case CbsPackagePropertyDescription:        val = This->description; break;
    case CbsPackagePropertyReleaseType:        val = L"OnDemand Pack"; break;
    case CbsPackagePropertyRestart:            val = L"Possible"; break;
    default: return E_INVALIDARG;
    }
    *pValue = cbs_alloc_str(val);
    return *pValue ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI cap_EnumerateUpdates(ICbsCapability2 *iface, CbsApplicability app,
                                           CbsSelectability sel, IEnumCbsUpdate **ppList)
{
    return cbs_enum_update_create(NULL, 0, ppList);
}

static HRESULT WINAPI cap_GetUpdate(ICbsCapability2 *iface, LPCWSTR name, ICbsUpdate **ppUpdate)
{
    if (!name || !ppUpdate) return E_POINTER;
    *ppUpdate = NULL;
    return CBS_E_UNKNOWN_UPDATE;
}

static HRESULT WINAPI cap_AddSource(ICbsCapability2 *iface, LPCWSTR basePath)
{
    if (!basePath) return E_POINTER;
    return S_OK;
}

static HRESULT WINAPI cap_RemoveSource(ICbsCapability2 *iface, LPCWSTR basePath)
{
    if (!basePath) return E_POINTER;
    return S_OK;
}

static HRESULT WINAPI cap_EnumerateSources(ICbsCapability2 *iface, IEnumString **pSourceList)
{
    return cbs_enum_string_create(NULL, 0, pSourceList);
}

static HRESULT WINAPI cap_EvaluateApplicability(ICbsCapability2 *iface, UINT option,
                                                CbsInstallState *pApp, CbsInstallState *pCur)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    if (!pApp || !pCur) return E_POINTER;
    *pApp = CbsInstallStateInstalled;
    *pCur = This->feature_name ? query_feature_state_in_foundation(This->feature_name) : CbsInstallStateStaged;
    return S_OK;
}

static HRESULT WINAPI cap_InitiateChanges(ICbsCapability2 *iface, UINT installOptions,
                                          CbsInstallState targetState, ICbsUIHandler *pUIHandler)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    CbsInstallState mapped = targetState;
    HRESULT hr = S_OK;

    if (targetState == CbsInstallStateInstallRequested || targetState == CbsInstallStateInstalled)
        mapped = CbsInstallStateInstalled;
    else if (targetState == CbsInstallStateUninstallRequested || targetState == CbsInstallStateAbsent ||
             targetState == CbsInstallStateStaged)
        mapped = CbsInstallStateStaged;
    else
        return CBS_E_INVALID_INSTALL_STATE;

    cbs_session_lock(This->session);
    if (cbs_session_is_finalized(This->session))
    {
        cbs_session_unlock(This->session);
        return CBS_E_SESSION_FINALIZED;
    }
    if (cbs_session_is_readonly(This->session))
    {
        cbs_session_unlock(This->session);
        return CBS_E_SESSION_READONLY;
    }
    if (This->feature_name)
        hr = cbs_session_register_capability_change(This->session, This->feature_name, mapped, pUIHandler);
    cbs_session_unlock(This->session);
    return hr;
}

static HRESULT WINAPI cap_Status(ICbsCapability2 *iface, CbsInstallState *pProg, HRESULT *pLastErr)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    if (!pProg || !pLastErr) return E_POINTER;
    *pProg = This->feature_name ? query_feature_state_in_foundation(This->feature_name) : CbsInstallStateStaged;
    *pLastErr = This->last_error;
    return S_OK;
}

static HRESULT WINAPI cap_ResourcesToCheck(ICbsCapability2 *iface, CbsResourceType type, IEnumString **pList)
{
    if (!pList) return E_POINTER;
    *pList = NULL;
    if (type != CbsResourceTypeProcess && type != CbsResourceTypeService) return E_INVALIDARG;
    return cbs_enum_string_create(NULL, 0, pList);
}

static HRESULT WINAPI cap_GetCapability(ICbsCapability2 *iface, LPWSTR *ppszNamespace, LPWSTR *ppszLang,
                                        LPWSTR *ppszArch, ULONG *pdwMajor, ULONG *pdwMinor)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    const WCHAR *tilde;

    if (!ppszNamespace || !ppszLang || !ppszArch || !pdwMajor || !pdwMinor) return E_POINTER;
    *ppszNamespace = *ppszLang = *ppszArch = NULL;
    *pdwMajor = *pdwMinor = 0;

    tilde = wcschr(This->cap_name, '~');
    *ppszNamespace = tilde ? cbs_alloc_strn(This->cap_name, tilde - This->cap_name) : cbs_alloc_str(This->cap_name);
    *ppszLang = cbs_alloc_str(L"");
    *ppszArch = cbs_alloc_str(L"");
    if (!*ppszNamespace || !*ppszLang || !*ppszArch)
    {
        cbs_free_str(*ppszNamespace);
        cbs_free_str(*ppszLang);
        cbs_free_str(*ppszArch);
        *ppszNamespace = *ppszLang = *ppszArch = NULL;
        return E_OUTOFMEMORY;
    }
    return S_OK;
}

static HRESULT WINAPI cap_GetDependencies(ICbsCapability2 *iface, IEnumCbsCapability **ppEnumDependencies)
{
    return cbs_enum_capability_create(NULL, 0, ppEnumDependencies);
}

static HRESULT WINAPI cap_GetSources(ICbsCapability2 *iface, UINT *pdwSourceFilter)
{
    if (!pdwSourceFilter) return E_POINTER;
    *pdwSourceFilter = 0;
    return S_OK;
}

static HRESULT WINAPI cap_GetDownloadSize(ICbsCapability2 *iface, ULONG *pdwDownloadSize)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    if (!pdwDownloadSize) return E_POINTER;
    *pdwDownloadSize = This->download_size;
    return S_OK;
}

static HRESULT WINAPI cap_GetInstallSize(ICbsCapability2 *iface, ULONG *pdwInstallSize)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    if (!pdwInstallSize) return E_POINTER;
    *pdwInstallSize = This->install_size;
    return S_OK;
}

static HRESULT WINAPI cap_GetState(ICbsCapability2 *iface, CbsInstallState *peState)
{
    struct cbs_capability *This = impl_from_ICbsCapability2(iface);
    if (!peState) return E_POINTER;
    *peState = This->feature_name ? query_feature_state_in_foundation(This->feature_name) : CbsInstallStateStaged;
    return S_OK;
}

static HRESULT WINAPI cap_GetOwnerInformation(ICbsCapability2 *iface, UINT dwFlags, UINT *pdwOwnerCount,
                                              UINT *pdwState, LPWSTR *ppszOwnerInfo)
{
    if (pdwOwnerCount) *pdwOwnerCount = 0;
    if (pdwState) *pdwState = 0;
    if (ppszOwnerInfo)
    {
        *ppszOwnerInfo = cbs_alloc_str(L"");
        if (!*ppszOwnerInfo) return E_OUTOFMEMORY;
    }
    return S_OK;
}

static HRESULT WINAPI cap_GetFeaturePackages(ICbsCapability2 *iface, IEnumCbsFeaturePackage **ppEnumFeaturePackages)
{
    if (ppEnumFeaturePackages) *ppEnumFeaturePackages = NULL;
    return E_NOTIMPL;
}

static const ICbsCapability2Vtbl cbs_capability2_vtbl =
{
    cap_QueryInterface,
    cap_AddRef,
    cap_Release,
    cap_GetIdentity,
    cap_GetProperty,
    cap_EnumerateUpdates,
    cap_GetUpdate,
    cap_AddSource,
    cap_RemoveSource,
    cap_EnumerateSources,
    cap_EvaluateApplicability,
    cap_InitiateChanges,
    cap_Status,
    cap_ResourcesToCheck,
    cap_GetCapability,
    cap_GetDependencies,
    cap_GetSources,
    cap_GetDownloadSize,
    cap_GetInstallSize,
    cap_GetState,
    cap_GetOwnerInformation,
    cap_GetFeaturePackages,
};

HRESULT cbs_capability_create(struct cbs_session_impl *session, const WCHAR *cap_name,
                              const WCHAR *display_name, const WCHAR *description,
                              const WCHAR *feature_name, ULONG download_size, ULONG install_size,
                              ICbsCapability **out)
{
    struct cbs_capability *obj;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->ICbsCapability2_iface.lpVtbl = &cbs_capability2_vtbl;
    obj->ref = 1;
    obj->session = session;
    if (session) cbs_session_addref(session);
    obj->cap_name = wcsdup(cap_name);
    obj->display_name = wcsdup(display_name);
    obj->description = wcsdup(description);
    obj->feature_name = feature_name ? wcsdup(feature_name) : NULL;
    if (!obj->cap_name || !obj->display_name || !obj->description ||
        (feature_name && !obj->feature_name))
    {
        ICbsCapability2_Release(&obj->ICbsCapability2_iface);
        return E_OUTOFMEMORY;
    }
    obj->download_size = download_size;
    obj->install_size = install_size;
    *out = (ICbsCapability *)&obj->ICbsCapability2_iface;
    return S_OK;
}
