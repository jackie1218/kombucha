/*
 * Component-Based Servicing Core Engine - ICbsIdentity & Enumerators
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

struct cbs_identity
{
    ICbsIdentity ICbsIdentity_iface;
    LONG ref;
    BOOL is_null;
    BOOL is_literal;
    WCHAR *name;
    WCHAR *pubkey;
    WCHAR *arch;
    WCHAR *lang;
    WCHAR *version;
};

static inline struct cbs_identity *impl_from_ICbsIdentity(ICbsIdentity *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_identity, ICbsIdentity_iface);
}

static void identity_reset(struct cbs_identity *This)
{
    free(This->name);
    free(This->pubkey);
    free(This->arch);
    free(This->lang);
    free(This->version);
    This->name = This->pubkey = This->arch = This->lang = This->version = NULL;
    This->is_null = TRUE;
    This->is_literal = FALSE;
}

static BOOL validate_identity_name(const WCHAR *name, SIZE_T len)
{
    SIZE_T i;
    if (!name || !len) return FALSE;
    for (i = 0; i < len; i++)
    {
        if (name[i] < 0x20 || name[i] > 0x7f || name[i] == '~')
            return FALSE;
    }
    return TRUE;
}

static HRESULT WINAPI identity_QueryInterface(ICbsIdentity *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICbsIdentity))
    {
        *ppv = iface;
        ICbsIdentity_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI identity_AddRef(ICbsIdentity *iface)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI identity_Release(ICbsIdentity *iface)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        identity_reset(This);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI identity_Clear(ICbsIdentity *iface)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    identity_reset(This);
    return S_OK;
}

static HRESULT WINAPI identity_IsNull(ICbsIdentity *iface, BOOL *pbIsNull)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    if (!pbIsNull) return E_POINTER;
    *pbIsNull = This->is_null;
    return S_OK;
}

static HRESULT WINAPI identity_IsEqual(ICbsIdentity *iface, ICbsIdentity *pIdentity, BOOL *pbIsEqual)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    BOOL other_null = TRUE;
    LPWSTR s1 = NULL, s2 = NULL;
    HRESULT hr;

    if (!pIdentity || !pbIsEqual) return E_POINTER;
    *pbIsEqual = FALSE;

    if (This->is_null)
        return S_OK;

    hr = ICbsIdentity_IsNull(pIdentity, &other_null);
    if (FAILED(hr) || other_null)
        return hr;

    hr = ICbsIdentity_SaveAsStringId(iface, &s1);
    if (FAILED(hr)) return hr;
    hr = ICbsIdentity_SaveAsStringId(pIdentity, &s2);
    if (SUCCEEDED(hr))
        *pbIsEqual = (s1 && s2 && !wcsicmp(s1, s2));

    cbs_free_str(s1);
    cbs_free_str(s2);
    return hr;
}

static HRESULT WINAPI identity_LoadFromAttributes(ICbsIdentity *iface, LPCWSTR szName,
                                                  LPCWSTR szPublicKeyToken, LPCWSTR szProcessorArchitecture,
                                                  LPCWSTR szLanguage, LPCWSTR szVersion)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    WCHAR *name, *pubkey, *arch, *lang, *ver;

    if (!szName) return E_POINTER;
    if (!validate_identity_name(szName, wcslen(szName))) return E_INVALIDARG;

    name = wcsdup(szName);
    pubkey = wcsdup(szPublicKeyToken ? szPublicKeyToken : L"");
    arch = wcsdup(szProcessorArchitecture ? szProcessorArchitecture : L"");
    lang = wcsdup(szLanguage ? szLanguage : L"");
    ver = wcsdup(szVersion ? szVersion : L"");
    if (!name || !pubkey || !arch || !lang || !ver)
    {
        free(name); free(pubkey); free(arch); free(lang); free(ver);
        return E_OUTOFMEMORY;
    }

    identity_reset(This);
    This->name = name;
    This->pubkey = pubkey;
    This->arch = arch;
    This->lang = lang;
    This->version = ver;
    This->is_null = FALSE;
    This->is_literal = FALSE;
    return S_OK;
}

static HRESULT WINAPI identity_LoadFromStringId(ICbsIdentity *iface, LPCWSTR szIdentity)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    const WCHAR *p, *parts[5];
    SIZE_T lens[5];
    int idx;
    WCHAR *vals[5] = { NULL };

    if (!szIdentity) return E_POINTER;
    if (!szIdentity[0]) return E_INVALIDARG;

    if (szIdentity[0] == '@')
    {
        WCHAR *lit = wcsdup(szIdentity);
        if (!lit) return E_OUTOFMEMORY;
        identity_reset(This);
        This->name = lit;
        This->is_null = FALSE;
        This->is_literal = TRUE;
        return S_OK;
    }

    p = szIdentity;
    for (idx = 0; idx < 4; idx++)
    {
        const WCHAR *tilde = wcschr(p, '~');
        if (!tilde) return E_INVALIDARG;
        parts[idx] = p;
        lens[idx] = tilde - p;
        p = tilde + 1;
    }
    if (wcschr(p, '~')) return E_INVALIDARG;
    parts[4] = p;
    lens[4] = wcslen(p);

    if (!validate_identity_name(parts[0], lens[0]))
        return E_INVALIDARG;

    for (idx = 0; idx < 5; idx++)
    {
        vals[idx] = malloc((lens[idx] + 1) * sizeof(WCHAR));
        if (!vals[idx])
        {
            while (idx--) free(vals[idx]);
            return E_OUTOFMEMORY;
        }
        memcpy(vals[idx], parts[idx], lens[idx] * sizeof(WCHAR));
        vals[idx][lens[idx]] = 0;
    }

    identity_reset(This);
    This->name = vals[0];
    This->pubkey = vals[1];
    This->arch = vals[2];
    This->lang = vals[3];
    This->version = vals[4];
    This->is_null = FALSE;
    This->is_literal = FALSE;
    return S_OK;
}

static HRESULT WINAPI identity_SaveAsStringId(ICbsIdentity *iface, LPWSTR *pszIdentity)
{
    struct cbs_identity *This = impl_from_ICbsIdentity(iface);
    SIZE_T total;
    WCHAR *buf;

    if (!pszIdentity) return E_POINTER;
    *pszIdentity = NULL;

    if (This->is_null)
    {
        *pszIdentity = cbs_alloc_str(L"");
        return *pszIdentity ? S_OK : E_OUTOFMEMORY;
    }

    if (This->is_literal)
    {
        *pszIdentity = cbs_alloc_str(This->name);
        return *pszIdentity ? S_OK : E_OUTOFMEMORY;
    }

    total = wcslen(This->name) + wcslen(This->pubkey) + wcslen(This->arch) +
            wcslen(This->lang) + wcslen(This->version) + 5;
    if (!(buf = malloc(total * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    swprintf(buf, total, L"%s~%s~%s~%s~%s", This->name, This->pubkey, This->arch, This->lang, This->version);
    *pszIdentity = cbs_alloc_str(buf);
    free(buf);
    return *pszIdentity ? S_OK : E_OUTOFMEMORY;
}

static const ICbsIdentityVtbl cbs_identity_vtbl =
{
    identity_QueryInterface,
    identity_AddRef,
    identity_Release,
    identity_Clear,
    identity_IsNull,
    identity_IsEqual,
    identity_LoadFromAttributes,
    identity_LoadFromStringId,
    identity_SaveAsStringId,
};

HRESULT cbs_identity_create(ICbsIdentity **out)
{
    struct cbs_identity *obj;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->ICbsIdentity_iface.lpVtbl = &cbs_identity_vtbl;
    obj->ref = 1;
    obj->is_null = TRUE;
    *out = &obj->ICbsIdentity_iface;
    return S_OK;
}

HRESULT cbs_identity_create_from_string(const WCHAR *str, ICbsIdentity **out)
{
    ICbsIdentity *id;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    hr = cbs_identity_create(&id);
    if (FAILED(hr)) return hr;
    hr = ICbsIdentity_LoadFromStringId(id, str);
    if (FAILED(hr))
    {
        ICbsIdentity_Release(id);
        return hr;
    }
    *out = id;
    return S_OK;
}

/* ======================== IEnumCbsIdentity ======================== */

struct cbs_enum_identity
{
    IEnumCbsIdentity IEnumCbsIdentity_iface;
    LONG ref;
    ICbsIdentity **items;
    UINT count;
    UINT pos;
};

static inline struct cbs_enum_identity *impl_from_IEnumCbsIdentity(IEnumCbsIdentity *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_enum_identity, IEnumCbsIdentity_iface);
}

static HRESULT WINAPI enum_id_QueryInterface(IEnumCbsIdentity *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IEnumCbsIdentity))
    {
        *ppv = iface;
        IEnumCbsIdentity_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI enum_id_AddRef(IEnumCbsIdentity *iface)
{
    struct cbs_enum_identity *This = impl_from_IEnumCbsIdentity(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI enum_id_Release(IEnumCbsIdentity *iface)
{
    struct cbs_enum_identity *This = impl_from_IEnumCbsIdentity(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        UINT i;
        for (i = 0; i < This->count; i++)
            ICbsIdentity_Release(This->items[i]);
        free(This->items);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI enum_id_Next(IEnumCbsIdentity *iface, UINT celt, ICbsIdentity **rgpCol, UINT *pbFetched)
{
    struct cbs_enum_identity *This = impl_from_IEnumCbsIdentity(iface);
    UINT fetched = 0;

    if (!rgpCol) return E_POINTER;
    if (celt != 1 && !pbFetched) return E_INVALIDARG;

    while (fetched < celt && This->pos < This->count)
    {
        rgpCol[fetched] = This->items[This->pos++];
        ICbsIdentity_AddRef(rgpCol[fetched]);
        fetched++;
    }
    if (pbFetched) *pbFetched = fetched;
    return fetched == celt ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_id_Skip(IEnumCbsIdentity *iface, UINT celt)
{
    struct cbs_enum_identity *This = impl_from_IEnumCbsIdentity(iface);
    if (celt <= This->count - This->pos)
    {
        This->pos += celt;
        return S_OK;
    }
    This->pos = This->count;
    return S_FALSE;
}

static HRESULT WINAPI enum_id_Reset(IEnumCbsIdentity *iface)
{
    struct cbs_enum_identity *This = impl_from_IEnumCbsIdentity(iface);
    This->pos = 0;
    return S_OK;
}

static HRESULT WINAPI enum_id_Clone(IEnumCbsIdentity *iface, IEnumCbsIdentity **ppEnum)
{
    struct cbs_enum_identity *This = impl_from_IEnumCbsIdentity(iface);
    HRESULT hr = cbs_enum_identity_create(This->items, This->count, ppEnum);
    if (SUCCEEDED(hr))
        impl_from_IEnumCbsIdentity(*ppEnum)->pos = This->pos;
    return hr;
}

static const IEnumCbsIdentityVtbl cbs_enum_identity_vtbl =
{
    enum_id_QueryInterface,
    enum_id_AddRef,
    enum_id_Release,
    enum_id_Next,
    enum_id_Skip,
    enum_id_Reset,
    enum_id_Clone,
};

HRESULT cbs_enum_identity_create(ICbsIdentity **items, UINT count, IEnumCbsIdentity **out)
{
    struct cbs_enum_identity *obj;
    UINT i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->IEnumCbsIdentity_iface.lpVtbl = &cbs_enum_identity_vtbl;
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
            ICbsIdentity_AddRef(obj->items[i]);
        }
        obj->count = count;
    }
    *out = &obj->IEnumCbsIdentity_iface;
    return S_OK;
}

/* ======================== IEnumString ======================== */

struct cbs_enum_string
{
    IEnumString IEnumString_iface;
    LONG ref;
    WCHAR **items;
    UINT count;
    UINT pos;
};

static inline struct cbs_enum_string *impl_from_IEnumString(IEnumString *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_enum_string, IEnumString_iface);
}

static HRESULT WINAPI enum_str_QueryInterface(IEnumString *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IEnumString))
    {
        *ppv = iface;
        IEnumString_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI enum_str_AddRef(IEnumString *iface)
{
    struct cbs_enum_string *This = impl_from_IEnumString(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI enum_str_Release(IEnumString *iface)
{
    struct cbs_enum_string *This = impl_from_IEnumString(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        UINT i;
        for (i = 0; i < This->count; i++)
            free(This->items[i]);
        free(This->items);
        free(This);
    }
    return ref;
}

static HRESULT WINAPI enum_str_Next(IEnumString *iface, ULONG celt, LPOLESTR *rgelt, ULONG *pceltFetched)
{
    struct cbs_enum_string *This = impl_from_IEnumString(iface);
    ULONG fetched = 0;
    UINT orig_pos = This->pos;

    if (!rgelt) return E_POINTER;
    if (celt != 1 && !pceltFetched) return E_INVALIDARG;

    while (fetched < celt && This->pos < This->count)
    {
        rgelt[fetched] = cbs_alloc_str(This->items[This->pos++]);
        if (!rgelt[fetched])
        {
            while (fetched--)
            {
                cbs_free_str(rgelt[fetched]);
                rgelt[fetched] = NULL;
            }
            This->pos = orig_pos;
            if (pceltFetched) *pceltFetched = 0;
            return E_OUTOFMEMORY;
        }
        fetched++;
    }
    if (pceltFetched) *pceltFetched = fetched;
    return fetched == celt ? S_OK : S_FALSE;
}

static HRESULT WINAPI enum_str_Skip(IEnumString *iface, ULONG celt)
{
    struct cbs_enum_string *This = impl_from_IEnumString(iface);
    if (celt <= (ULONG)(This->count - This->pos))
    {
        This->pos += (UINT)celt;
        return S_OK;
    }
    This->pos = This->count;
    return S_FALSE;
}

static HRESULT WINAPI enum_str_Reset(IEnumString *iface)
{
    struct cbs_enum_string *This = impl_from_IEnumString(iface);
    This->pos = 0;
    return S_OK;
}

static HRESULT WINAPI enum_str_Clone(IEnumString *iface, IEnumString **ppenum)
{
    struct cbs_enum_string *This = impl_from_IEnumString(iface);
    HRESULT hr = cbs_enum_string_create(This->items, This->count, ppenum);
    if (SUCCEEDED(hr))
        impl_from_IEnumString(*ppenum)->pos = This->pos;
    return hr;
}

static const IEnumStringVtbl cbs_enum_string_vtbl =
{
    enum_str_QueryInterface,
    enum_str_AddRef,
    enum_str_Release,
    enum_str_Next,
    enum_str_Skip,
    enum_str_Reset,
    enum_str_Clone,
};

HRESULT cbs_enum_string_create(WCHAR **items, UINT count, IEnumString **out)
{
    struct cbs_enum_string *obj;
    UINT i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->IEnumString_iface.lpVtbl = &cbs_enum_string_vtbl;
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
            if (!(obj->items[i] = wcsdup(items[i])))
            {
                while (i--) free(obj->items[i]);
                free(obj->items);
                free(obj);
                return E_OUTOFMEMORY;
            }
        }
        obj->count = count;
    }
    *out = &obj->IEnumString_iface;
    return S_OK;
}
