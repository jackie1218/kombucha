/*
 * WinRT Windows.Security.Cryptography.Core Implementation
 *
 * Copyright 2026 Kombucha contributors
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

#include <stdlib.h>
#include <string.h>

#include "wine/debug.h"
#include "objbase.h"
#include "ntstatus.h"
#include "bcrypt.h"
#include "wincrypt.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypto);

#ifndef BCRYPT_ECCFULLPRIVATE_BLOB
#define BCRYPT_ECCFULLPRIVATE_BLOB L"ECCFULLPRIVATEBLOB"
#endif
#ifndef BCRYPT_ECCFULLPUBLIC_BLOB
#define BCRYPT_ECCFULLPUBLIC_BLOB  L"ECCFULLPUBLICBLOB"
#endif
#ifndef BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO_VERSION
#define BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO_VERSION 1
#endif
#ifndef BCRYPT_INIT_AUTH_MODE_INFO
#define BCRYPT_INIT_AUTH_MODE_INFO(info) \
    do { \
        memset(&(info), 0, sizeof(info)); \
        (info).cbSize = sizeof(info); \
        (info).dwInfoVersion = BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO_VERSION; \
    } while (0)
#endif

static HRESULT create_hstring_const(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

static HRESULT hr_from_ntstatus(NTSTATUS status)
{
    if (!status) return S_OK;
    if (status == STATUS_INVALID_PARAMETER) return E_INVALIDARG;
    if (status == STATUS_NO_MEMORY) return E_OUTOFMEMORY;
    return HRESULT_FROM_NT(status);
}

static void reverse_bytes(BYTE *dst, const BYTE *src, ULONG len)
{
    ULONG i;
    for (i = 0; i < len; ++i)
        dst[i] = src[len - 1 - i];
}

/* =========================================================================
 * Helper: Simple IVectorView<HSTRING> for EccCurveNames::get_AllEccCurves
 * ========================================================================= */

struct hstring_vector_view
{
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    LONG ref;
    const WCHAR *const *items;
    UINT32 count;
};

static inline struct hstring_vector_view *impl_from_IVectorView_HSTRING(IVectorView_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_vector_view, IVectorView_HSTRING_iface);
}

static HRESULT STDMETHODCALLTYPE hstring_vv_QueryInterface(IVectorView_HSTRING *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IVectorView_HSTRING))
    {
        IVectorView_HSTRING_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE hstring_vv_AddRef(IVectorView_HSTRING *iface)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE hstring_vv_Release(IVectorView_HSTRING *iface)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT STDMETHODCALLTYPE hstring_vv_GetIids(IVectorView_HSTRING *iface, ULONG *count, IID **iids)
{
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hstring_vv_GetRuntimeClassName(IVectorView_HSTRING *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IVectorView`1<String>", name);
}

static HRESULT STDMETHODCALLTYPE hstring_vv_GetTrustLevel(IVectorView_HSTRING *iface, TrustLevel *level)
{
    *level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hstring_vv_GetAt(IVectorView_HSTRING *iface, UINT32 index, HSTRING *value)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    if (!value) return E_INVALIDARG;
    if (index >= impl->count) return E_BOUNDS;
    return create_hstring_const(impl->items[index], value);
}

static HRESULT STDMETHODCALLTYPE hstring_vv_get_Size(IVectorView_HSTRING *iface, UINT32 *size)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    if (!size) return E_INVALIDARG;
    *size = impl->count;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hstring_vv_IndexOf(IVectorView_HSTRING *iface, HSTRING value, UINT32 *index, boolean *found)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    const WCHAR *str = WindowsGetStringRawBuffer(value, NULL);
    UINT32 i;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; ++i)
    {
        if (!wcscmp(impl->items[i], str))
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hstring_vv_GetMany(IVectorView_HSTRING *iface, UINT32 start, UINT32 capacity,
                                                    HSTRING *values, UINT32 *actual)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    UINT32 i, count = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (start >= impl->count) return S_OK;
    for (i = start; i < impl->count && count < capacity; ++i, ++count)
    {
        HRESULT hr = create_hstring_const(impl->items[i], &values[count]);
        if (FAILED(hr))
        {
            UINT32 j;
            for (j = 0; j < count; ++j) WindowsDeleteString(values[j]);
            return hr;
        }
    }
    *actual = count;
    return S_OK;
}

static const struct IVectorView_HSTRINGVtbl hstring_vv_vtbl =
{
    hstring_vv_QueryInterface,
    hstring_vv_AddRef,
    hstring_vv_Release,
    hstring_vv_GetIids,
    hstring_vv_GetRuntimeClassName,
    hstring_vv_GetTrustLevel,
    hstring_vv_GetAt,
    hstring_vv_get_Size,
    hstring_vv_IndexOf,
    hstring_vv_GetMany,
};

/* =========================================================================
 * Helper: Static factory boilerplate
 * ========================================================================= */

#define DEFINE_STATIC_FACTORY(pfx, statics_iface, iid_statics, vtbl_statics)                           \
struct pfx##_factory                                                                                    \
{                                                                                                       \
    IActivationFactory IActivationFactory_iface;                                                        \
    statics_iface statics_iface##_iface;                                                                \
    LONG ref;                                                                                           \
};                                                                                                      \
static inline struct pfx##_factory *impl_from_##pfx##_factory(IActivationFactory *iface)                \
{                                                                                                       \
    return CONTAINING_RECORD(iface, struct pfx##_factory, IActivationFactory_iface);                    \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out) \
{                                                                                                       \
    struct pfx##_factory *impl = impl_from_##pfx##_factory(iface);                                      \
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||                       \
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))               \
    {                                                                                                   \
        IActivationFactory_AddRef(iface);                                                               \
        *out = &impl->IActivationFactory_iface;                                                         \
        return S_OK;                                                                                    \
    }                                                                                                   \
    if (IsEqualGUID(iid, &iid_statics))                                                                 \
    {                                                                                                   \
        IActivationFactory_AddRef(iface);                                                               \
        *out = &impl->statics_iface##_iface;                                                            \
        return S_OK;                                                                                    \
    }                                                                                                   \
    *out = NULL;                                                                                        \
    return E_NOINTERFACE;                                                                               \
}                                                                                                       \
static ULONG STDMETHODCALLTYPE pfx##_factory_AddRef(IActivationFactory *iface) { return 2; }            \
static ULONG STDMETHODCALLTYPE pfx##_factory_Release(IActivationFactory *iface) { return 1; }           \
static HRESULT STDMETHODCALLTYPE pfx##_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)    \
{                                                                                                       \
    *c = 0; *i = NULL; return S_OK;                                                                     \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *n) \
{                                                                                                       \
    return E_ILLEGAL_METHOD_CALL;                                                                       \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *t)  \
{                                                                                                       \
    *t = BaseTrust; return S_OK;                                                                        \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst) \
{                                                                                                       \
    if (inst) *inst = NULL;                                                                             \
    return E_NOTIMPL;                                                                                   \
}                                                                                                       \
static const struct IActivationFactoryVtbl pfx##_factory_vtbl =                                         \
{                                                                                                       \
    pfx##_factory_QueryInterface, pfx##_factory_AddRef, pfx##_factory_Release,                          \
    pfx##_factory_GetIids, pfx##_factory_GetRuntimeClassName, pfx##_factory_GetTrustLevel,              \
    pfx##_factory_ActivateInstance,                                                                     \
};                                                                                                      \
static struct pfx##_factory pfx##_factory_inst =                                                        \
{                                                                                                       \
    .IActivationFactory_iface.lpVtbl = &pfx##_factory_vtbl,                                             \
    .statics_iface##_iface.lpVtbl = &vtbl_statics,                                                      \
    .ref = 1,                                                                                           \
};

#define DEFINE_STATIC_FACTORY2(pfx, s1, iid1, vtbl1, s2, iid2, vtbl2)                                   \
struct pfx##_factory                                                                                    \
{                                                                                                       \
    IActivationFactory IActivationFactory_iface;                                                        \
    s1 s1##_iface;                                                                                      \
    s2 s2##_iface;                                                                                      \
    LONG ref;                                                                                           \
};                                                                                                      \
static inline struct pfx##_factory *impl_from_##pfx##_factory(IActivationFactory *iface)                \
{                                                                                                       \
    return CONTAINING_RECORD(iface, struct pfx##_factory, IActivationFactory_iface);                    \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out) \
{                                                                                                       \
    struct pfx##_factory *impl = impl_from_##pfx##_factory(iface);                                      \
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||                       \
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))               \
    {                                                                                                   \
        IActivationFactory_AddRef(iface);                                                               \
        *out = &impl->IActivationFactory_iface;                                                         \
        return S_OK;                                                                                    \
    }                                                                                                   \
    if (IsEqualGUID(iid, &iid1))                                                                        \
    {                                                                                                   \
        IActivationFactory_AddRef(iface);                                                               \
        *out = &impl->s1##_iface;                                                                       \
        return S_OK;                                                                                    \
    }                                                                                                   \
    if (IsEqualGUID(iid, &iid2))                                                                        \
    {                                                                                                   \
        IActivationFactory_AddRef(iface);                                                               \
        *out = &impl->s2##_iface;                                                                       \
        return S_OK;                                                                                    \
    }                                                                                                   \
    *out = NULL;                                                                                        \
    return E_NOINTERFACE;                                                                               \
}                                                                                                       \
static ULONG STDMETHODCALLTYPE pfx##_factory_AddRef(IActivationFactory *iface) { return 2; }            \
static ULONG STDMETHODCALLTYPE pfx##_factory_Release(IActivationFactory *iface) { return 1; }           \
static HRESULT STDMETHODCALLTYPE pfx##_factory_GetIids(IActivationFactory *iface, ULONG *c, IID **i)    \
{                                                                                                       \
    *c = 0; *i = NULL; return S_OK;                                                                     \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *n) \
{                                                                                                       \
    return E_ILLEGAL_METHOD_CALL;                                                                       \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *t)  \
{                                                                                                       \
    *t = BaseTrust; return S_OK;                                                                        \
}                                                                                                       \
static HRESULT STDMETHODCALLTYPE pfx##_factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst) \
{                                                                                                       \
    if (inst) *inst = NULL;                                                                             \
    return E_NOTIMPL;                                                                                   \
}                                                                                                       \
static const struct IActivationFactoryVtbl pfx##_factory_vtbl =                                         \
{                                                                                                       \
    pfx##_factory_QueryInterface, pfx##_factory_AddRef, pfx##_factory_Release,                          \
    pfx##_factory_GetIids, pfx##_factory_GetRuntimeClassName, pfx##_factory_GetTrustLevel,              \
    pfx##_factory_ActivateInstance,                                                                     \
};                                                                                                      \
static struct pfx##_factory pfx##_factory_inst =                                                        \
{                                                                                                       \
    .IActivationFactory_iface.lpVtbl = &pfx##_factory_vtbl,                                             \
    .s1##_iface.lpVtbl = &vtbl1,                                                                        \
    .s2##_iface.lpVtbl = &vtbl2,                                                                        \
    .ref = 1,                                                                                           \
};

/* =========================================================================
 * 1. CryptographicHash (IHashComputation)
 * ========================================================================= */

struct crypto_hash
{
    IHashComputation IHashComputation_iface;
    LONG ref;
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_HASH_HANDLE hash;
    BYTE *hash_obj;
    DWORD hash_obj_len;
    DWORD hash_len;
    BYTE *secret;
    DWORD secret_len;
};

static inline struct crypto_hash *impl_from_IHashComputation(IHashComputation *iface)
{
    return CONTAINING_RECORD(iface, struct crypto_hash, IHashComputation_iface);
}

static HRESULT STDMETHODCALLTYPE crypto_hash_QueryInterface(IHashComputation *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IHashComputation))
    {
        IHashComputation_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE crypto_hash_AddRef(IHashComputation *iface)
{
    struct crypto_hash *impl = impl_from_IHashComputation(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE crypto_hash_Release(IHashComputation *iface)
{
    struct crypto_hash *impl = impl_from_IHashComputation(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->hash) BCryptDestroyHash(impl->hash);
        if (impl->alg) BCryptCloseAlgorithmProvider(impl->alg, 0);
        if (impl->secret)
        {
            SecureZeroMemory(impl->secret, impl->secret_len);
            free(impl->secret);
        }
        free(impl->hash_obj);
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE crypto_hash_GetIids(IHashComputation *iface, ULONG *count, IID **iids)
{
    *count = 1;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IHashComputation;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_hash_GetRuntimeClassName(IHashComputation *iface, HSTRING *name)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_CryptographicHash, name);
}

static HRESULT STDMETHODCALLTYPE crypto_hash_GetTrustLevel(IHashComputation *iface, TrustLevel *level)
{
    *level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_hash_Append(IHashComputation *iface, IBuffer *data)
{
    struct crypto_hash *impl = impl_from_IHashComputation(iface);
    const BYTE *bytes;
    UINT32 len;
    NTSTATUS status;
    HRESULT hr;

    if (FAILED(hr = crypto_buffer_get_bytes(data, &bytes, &len)))
        return hr;
    if (!len)
        return S_OK;

    status = BCryptHashData(impl->hash, (PUCHAR)bytes, len, 0);
    return hr_from_ntstatus(status);
}

static HRESULT STDMETHODCALLTYPE crypto_hash_GetValueAndReset(IHashComputation *iface, IBuffer **value)
{
    struct crypto_hash *impl = impl_from_IHashComputation(iface);
    BYTE *digest;
    NTSTATUS status;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (!(digest = malloc(impl->hash_len)))
        return E_OUTOFMEMORY;

    status = BCryptFinishHash(impl->hash, digest, impl->hash_len, 0);
    if (status)
    {
        free(digest);
        return hr_from_ntstatus(status);
    }

    hr = crypto_buffer_create(impl->hash_len, impl->hash_len, digest, value);
    free(digest);

    /* Reset hash handle for subsequent Append/GetValueAndReset calls */
    BCryptDestroyHash(impl->hash);
    impl->hash = NULL;
    status = BCryptCreateHash(impl->alg, &impl->hash, impl->hash_obj, impl->hash_obj_len,
                              impl->secret, impl->secret_len, 0);
    if (status && SUCCEEDED(hr))
    {
        IBuffer_Release(*value);
        *value = NULL;
        hr = hr_from_ntstatus(status);
    }
    return hr;
}

static const struct IHashComputationVtbl crypto_hash_vtbl =
{
    crypto_hash_QueryInterface,
    crypto_hash_AddRef,
    crypto_hash_Release,
    crypto_hash_GetIids,
    crypto_hash_GetRuntimeClassName,
    crypto_hash_GetTrustLevel,
    crypto_hash_Append,
    crypto_hash_GetValueAndReset,
};

static HRESULT crypto_hash_create(const WCHAR *bcrypt_alg, DWORD alg_flags,
                                  const BYTE *secret, DWORD secret_len,
                                  IHashComputation **out)
{
    struct crypto_hash *impl;
    DWORD cb_data;
    NTSTATUS status;

    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IHashComputation_iface.lpVtbl = &crypto_hash_vtbl;
    impl->ref = 1;

    status = BCryptOpenAlgorithmProvider(&impl->alg, bcrypt_alg, NULL, alg_flags);
    if (status) goto fail;

    status = BCryptGetProperty(impl->alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&impl->hash_obj_len,
                               sizeof(impl->hash_obj_len), &cb_data, 0);
    if (status) goto fail;

    status = BCryptGetProperty(impl->alg, BCRYPT_HASH_LENGTH, (PUCHAR)&impl->hash_len,
                               sizeof(impl->hash_len), &cb_data, 0);
    if (status) goto fail;

    if (!(impl->hash_obj = malloc(impl->hash_obj_len)))
    {
        crypto_hash_Release(&impl->IHashComputation_iface);
        return E_OUTOFMEMORY;
    }

    if (secret && secret_len)
    {
        if (!(impl->secret = malloc(secret_len)))
        {
            crypto_hash_Release(&impl->IHashComputation_iface);
            return E_OUTOFMEMORY;
        }
        memcpy(impl->secret, secret, secret_len);
        impl->secret_len = secret_len;
    }

    status = BCryptCreateHash(impl->alg, &impl->hash, impl->hash_obj, impl->hash_obj_len,
                              impl->secret, impl->secret_len, 0);
    if (status) goto fail;

    *out = &impl->IHashComputation_iface;
    return S_OK;

fail:
    crypto_hash_Release(&impl->IHashComputation_iface);
    return hr_from_ntstatus(status);
}

/* =========================================================================
 * 2. HashAlgorithmNames & HashAlgorithmProvider
 * ========================================================================= */

static HRESULT STDMETHODCALLTYPE hash_names_get_Md5(IHashAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"MD5", v); }
static HRESULT STDMETHODCALLTYPE hash_names_get_Sha1(IHashAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"SHA1", v); }
static HRESULT STDMETHODCALLTYPE hash_names_get_Sha256(IHashAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"SHA256", v); }
static HRESULT STDMETHODCALLTYPE hash_names_get_Sha384(IHashAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"SHA384", v); }
static HRESULT STDMETHODCALLTYPE hash_names_get_Sha512(IHashAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"SHA512", v); }

struct hash_names_factory;
static struct hash_names_factory hash_names_factory_inst;
static const struct IHashAlgorithmNamesStaticsVtbl hash_names_statics_vtbl;

DEFINE_STATIC_FACTORY(hash_names, IHashAlgorithmNamesStatics, IID_IHashAlgorithmNamesStatics, hash_names_statics_vtbl)
DEFINE_IINSPECTABLE(hash_names_statics, IHashAlgorithmNamesStatics, struct hash_names_factory, IActivationFactory_iface)

static const struct IHashAlgorithmNamesStaticsVtbl hash_names_statics_vtbl =
{
    hash_names_statics_QueryInterface,
    hash_names_statics_AddRef,
    hash_names_statics_Release,
    hash_names_statics_GetIids,
    hash_names_statics_GetRuntimeClassName,
    hash_names_statics_GetTrustLevel,
    hash_names_get_Md5,
    hash_names_get_Sha1,
    hash_names_get_Sha256,
    hash_names_get_Sha384,
    hash_names_get_Sha512,
};

IActivationFactory *hash_algorithm_names_factory = &hash_names_factory_inst.IActivationFactory_iface;

struct hash_provider
{
    IHashAlgorithmProvider IHashAlgorithmProvider_iface;
    LONG ref;
    const WCHAR *winrt_name;
    const WCHAR *bcrypt_alg;
    UINT32 hash_length;
};

static inline struct hash_provider *impl_from_IHashAlgorithmProvider(IHashAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct hash_provider, IHashAlgorithmProvider_iface);
}

static HRESULT STDMETHODCALLTYPE hash_provider_QueryInterface(IHashAlgorithmProvider *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IHashAlgorithmProvider))
    {
        IHashAlgorithmProvider_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE hash_provider_AddRef(IHashAlgorithmProvider *iface)
{
    struct hash_provider *impl = impl_from_IHashAlgorithmProvider(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE hash_provider_Release(IHashAlgorithmProvider *iface)
{
    struct hash_provider *impl = impl_from_IHashAlgorithmProvider(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT STDMETHODCALLTYPE hash_provider_GetIids(IHashAlgorithmProvider *iface, ULONG *c, IID **i)
{
    *c = 1;
    *i = CoTaskMemAlloc(sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_IHashAlgorithmProvider;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hash_provider_GetRuntimeClassName(IHashAlgorithmProvider *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmProvider, n);
}

static HRESULT STDMETHODCALLTYPE hash_provider_GetTrustLevel(IHashAlgorithmProvider *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hash_provider_get_AlgorithmName(IHashAlgorithmProvider *iface, HSTRING *value)
{
    struct hash_provider *impl = impl_from_IHashAlgorithmProvider(iface);
    return create_hstring_const(impl->winrt_name, value);
}

static HRESULT STDMETHODCALLTYPE hash_provider_get_HashLength(IHashAlgorithmProvider *iface, UINT32 *value)
{
    struct hash_provider *impl = impl_from_IHashAlgorithmProvider(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->hash_length;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hash_provider_HashData(IHashAlgorithmProvider *iface, IBuffer *data, IBuffer **value)
{
    struct hash_provider *impl = impl_from_IHashAlgorithmProvider(iface);
    IHashComputation *hash;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (FAILED(hr = crypto_hash_create(impl->bcrypt_alg, 0, NULL, 0, &hash)))
        return hr;
    if (SUCCEEDED(hr = IHashComputation_Append(hash, data)))
        hr = IHashComputation_GetValueAndReset(hash, value);
    IHashComputation_Release(hash);
    return hr;
}

static HRESULT STDMETHODCALLTYPE hash_provider_CreateHash(IHashAlgorithmProvider *iface, IHashComputation **value)
{
    struct hash_provider *impl = impl_from_IHashAlgorithmProvider(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return crypto_hash_create(impl->bcrypt_alg, 0, NULL, 0, value);
}

static const struct IHashAlgorithmProviderVtbl hash_provider_vtbl =
{
    hash_provider_QueryInterface,
    hash_provider_AddRef,
    hash_provider_Release,
    hash_provider_GetIids,
    hash_provider_GetRuntimeClassName,
    hash_provider_GetTrustLevel,
    hash_provider_get_AlgorithmName,
    hash_provider_get_HashLength,
    hash_provider_HashData,
    hash_provider_CreateHash,
};

static const struct
{
    const WCHAR *winrt_name;
    const WCHAR *bcrypt_alg;
    UINT32 hash_len;
} hash_alg_table[] =
{
    { L"MD5",    BCRYPT_MD5_ALGORITHM,    16 },
    { L"SHA1",   BCRYPT_SHA1_ALGORITHM,   20 },
    { L"SHA256", BCRYPT_SHA256_ALGORITHM, 32 },
    { L"SHA384", BCRYPT_SHA384_ALGORITHM, 48 },
    { L"SHA512", BCRYPT_SHA512_ALGORITHM, 64 },
};

static HRESULT STDMETHODCALLTYPE hash_provider_statics_OpenAlgorithm(
        IHashAlgorithmProviderStatics *iface, HSTRING algorithm, IHashAlgorithmProvider **provider)
{
    const WCHAR *name = WindowsGetStringRawBuffer(algorithm, NULL);
    struct hash_provider *impl;
    size_t i;

    if (!provider) return E_INVALIDARG;
    *provider = NULL;

    for (i = 0; i < ARRAY_SIZE(hash_alg_table); ++i)
    {
        if (!_wcsicmp(name, hash_alg_table[i].winrt_name))
        {
            if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
            impl->IHashAlgorithmProvider_iface.lpVtbl = &hash_provider_vtbl;
            impl->ref = 1;
            impl->winrt_name = hash_alg_table[i].winrt_name;
            impl->bcrypt_alg = hash_alg_table[i].bcrypt_alg;
            impl->hash_length = hash_alg_table[i].hash_len;
            *provider = &impl->IHashAlgorithmProvider_iface;
            return S_OK;
        }
    }

    WARN("Unknown hash algorithm %s.\n", debugstr_w(name));
    return E_INVALIDARG;
}

static const struct IHashAlgorithmProviderStaticsVtbl hash_provider_statics_vtbl;
DEFINE_STATIC_FACTORY(hash_provider, IHashAlgorithmProviderStatics, IID_IHashAlgorithmProviderStatics, hash_provider_statics_vtbl)
DEFINE_IINSPECTABLE(hash_provider_statics, IHashAlgorithmProviderStatics, struct hash_provider_factory, IActivationFactory_iface)

static const struct IHashAlgorithmProviderStaticsVtbl hash_provider_statics_vtbl =
{
    hash_provider_statics_QueryInterface,
    hash_provider_statics_AddRef,
    hash_provider_statics_Release,
    hash_provider_statics_GetIids,
    hash_provider_statics_GetRuntimeClassName,
    hash_provider_statics_GetTrustLevel,
    hash_provider_statics_OpenAlgorithm,
};

IActivationFactory *hash_algorithm_provider_factory = &hash_provider_factory_inst.IActivationFactory_iface;

/* =========================================================================
 * 3. CryptographicKey & EncryptedAndAuthenticatedData
 * ========================================================================= */

enum crypto_key_kind
{
    CRYPTO_KEY_SYMMETRIC = 1,
    CRYPTO_KEY_ASYMMETRIC = 2,
    CRYPTO_KEY_MAC = 3,
    CRYPTO_KEY_KDF = 4,
};

enum kdf_mode
{
    KDF_PBKDF2 = 1,
    KDF_SP800108_HMAC = 2,
    KDF_SP80056A_CONCAT = 3,
    KDF_CAPI1 = 4,
};

struct crypto_key
{
    ICryptographicKey ICryptographicKey_iface;
    LONG ref;
    enum crypto_key_kind kind;
    UINT32 key_size_bits;

    /* CNG handles */
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_KEY_HANDLE key;

    /* Symmetric properties */
    UINT32 block_length;
    BOOL pkcs7_padding;
    BOOL is_cbc;
    BOOL is_aead;

    /* Asymmetric properties */
    const WCHAR *bcrypt_alg_name;
    const WCHAR *hash_alg_name;
    UINT32 hash_len;
    CryptographicPadding padding;
    BOOL is_rsa;
    BOOL is_ecdsa;
    BOOL is_dsa;
    BOOL has_private;

    /* MAC / KDF raw secret material */
    BYTE *secret;
    UINT32 secret_len;
    DWORD mac_alg_flags;
    enum kdf_mode kdf_mode;
};

static inline struct crypto_key *impl_from_ICryptographicKey(ICryptographicKey *iface)
{
    return CONTAINING_RECORD(iface, struct crypto_key, ICryptographicKey_iface);
}

static HRESULT STDMETHODCALLTYPE crypto_key_QueryInterface(ICryptographicKey *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ICryptographicKey))
    {
        ICryptographicKey_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE crypto_key_AddRef(ICryptographicKey *iface)
{
    struct crypto_key *impl = impl_from_ICryptographicKey(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE crypto_key_Release(ICryptographicKey *iface)
{
    struct crypto_key *impl = impl_from_ICryptographicKey(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->key) BCryptDestroyKey(impl->key);
        if (impl->alg) BCryptCloseAlgorithmProvider(impl->alg, 0);
        if (impl->secret)
        {
            SecureZeroMemory(impl->secret, impl->secret_len);
            free(impl->secret);
        }
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE crypto_key_GetIids(ICryptographicKey *iface, ULONG *c, IID **i)
{
    *c = 1;
    *i = CoTaskMemAlloc(sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_ICryptographicKey;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_key_GetRuntimeClassName(ICryptographicKey *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_CryptographicKey, n);
}

static HRESULT STDMETHODCALLTYPE crypto_key_GetTrustLevel(ICryptographicKey *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_key_get_KeySize(ICryptographicKey *iface, UINT32 *value)
{
    struct crypto_key *impl = impl_from_ICryptographicKey(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->key_size_bits;
    return S_OK;
}

static HRESULT export_bcrypt_key_blob(BCRYPT_KEY_HANDLE key, const WCHAR *blob_type, BYTE **out_data, ULONG *out_len)
{
    ULONG len = 0;
    BYTE *buf;
    NTSTATUS status;

    status = BCryptExportKey(key, NULL, blob_type, NULL, 0, &len, 0);
    if (status) return hr_from_ntstatus(status);
    if (!(buf = malloc(len))) return E_OUTOFMEMORY;
    status = BCryptExportKey(key, NULL, blob_type, buf, len, &len, 0);
    if (status)
    {
        free(buf);
        return hr_from_ntstatus(status);
    }
    *out_data = buf;
    *out_len = len;
    return S_OK;
}

static DWORD der_len_size(DWORD len)
{
    if (len < 0x80) return 1;
    if (len <= 0xff) return 2;
    if (len <= 0xffff) return 3;
    if (len <= 0xffffff) return 4;
    return 5;
}

static BYTE *der_write_len(BYTE *p, DWORD len)
{
    if (len < 0x80)
    {
        *p++ = (BYTE)len;
    }
    else if (len <= 0xff)
    {
        *p++ = 0x81;
        *p++ = (BYTE)len;
    }
    else if (len <= 0xffff)
    {
        *p++ = 0x82;
        *p++ = (BYTE)(len >> 8);
        *p++ = (BYTE)len;
    }
    else if (len <= 0xffffff)
    {
        *p++ = 0x83;
        *p++ = (BYTE)(len >> 16);
        *p++ = (BYTE)(len >> 8);
        *p++ = (BYTE)len;
    }
    else
    {
        *p++ = 0x84;
        *p++ = (BYTE)(len >> 24);
        *p++ = (BYTE)(len >> 16);
        *p++ = (BYTE)(len >> 8);
        *p++ = (BYTE)len;
    }
    return p;
}

static BOOL der_read_tlv(const BYTE **p, const BYTE *end, BYTE expected_tag, const BYTE **val, DWORD *val_len)
{
    const BYTE *cur = *p;
    DWORD len = 0;

    if (cur + 2 > end || *cur != expected_tag) return FALSE;
    cur++;
    if (*cur < 0x80)
    {
        len = *cur++;
    }
    else
    {
        BYTE nbytes = *cur++ & 0x7f;
        BYTE i;
        if (nbytes == 0 || nbytes > 4 || cur + nbytes > end) return FALSE;
        for (i = 0; i < nbytes; ++i)
            len = (len << 8) | *cur++;
    }
    if (len > (DWORD)(end - cur)) return FALSE;
    *val = cur;
    *val_len = len;
    *p = cur + len;
    return TRUE;
}

static HRESULT encode_bcrypt_rsa_public_to_pkcs1_der(const BYTE *bcrypt_blob, ULONG bcrypt_len,
                                                     BYTE **out_der, DWORD *out_len)
{
    const BCRYPT_RSAKEY_BLOB *hdr;
    const BYTE *exp_ptr, *mod_ptr;
    DWORD exp_len, mod_len, exp_pad, mod_pad;
    DWORD exp_tlv, mod_tlv, seq_content, total;
    BYTE *buf, *p;

    if (bcrypt_len < sizeof(*hdr)) return E_INVALIDARG;
    hdr = (const BCRYPT_RSAKEY_BLOB *)bcrypt_blob;
    if (hdr->Magic != BCRYPT_RSAPUBLIC_MAGIC && hdr->Magic != BCRYPT_RSAPRIVATE_MAGIC &&
        hdr->Magic != BCRYPT_RSAFULLPRIVATE_MAGIC)
        return E_INVALIDARG;
    if (hdr->cbPublicExp == 0 || hdr->cbModulus == 0 ||
        sizeof(*hdr) + hdr->cbPublicExp + hdr->cbModulus > bcrypt_len)
        return E_INVALIDARG;

    exp_ptr = bcrypt_blob + sizeof(*hdr);
    exp_len = hdr->cbPublicExp;
    mod_ptr = exp_ptr + exp_len;
    mod_len = hdr->cbModulus;

    while (exp_len > 1 && *exp_ptr == 0) { exp_ptr++; exp_len--; }
    while (mod_len > 1 && *mod_ptr == 0) { mod_ptr++; mod_len--; }

    exp_pad = (*exp_ptr & 0x80) ? 1 : 0;
    mod_pad = (*mod_ptr & 0x80) ? 1 : 0;

    mod_tlv = 1 + der_len_size(mod_len + mod_pad) + mod_pad + mod_len;
    exp_tlv = 1 + der_len_size(exp_len + exp_pad) + exp_pad + exp_len;
    seq_content = mod_tlv + exp_tlv;
    total = 1 + der_len_size(seq_content) + seq_content;

    if (!(buf = malloc(total))) return E_OUTOFMEMORY;
    p = buf;
    *p++ = 0x30;
    p = der_write_len(p, seq_content);

    *p++ = 0x02;
    p = der_write_len(p, mod_len + mod_pad);
    if (mod_pad) *p++ = 0x00;
    memcpy(p, mod_ptr, mod_len);
    p += mod_len;

    *p++ = 0x02;
    p = der_write_len(p, exp_len + exp_pad);
    if (exp_pad) *p++ = 0x00;
    memcpy(p, exp_ptr, exp_len);
    p += exp_len;

    *out_der = buf;
    *out_len = total;
    return S_OK;
}

static HRESULT decode_pkcs1_der_to_bcrypt_rsa_public(const BYTE *der, DWORD der_len,
                                                     BYTE **out_blob, DWORD *out_len)
{
    const BYTE *p = der, *end = der + der_len;
    const BYTE *seq, *seq_end, *mod, *exp;
    DWORD seq_len, mod_len, exp_len, total;
    BCRYPT_RSAKEY_BLOB *hdr;
    BYTE *buf;

    if (!der_read_tlv(&p, end, 0x30, &seq, &seq_len)) return E_INVALIDARG;
    seq_end = seq + seq_len;
    if (!der_read_tlv(&seq, seq_end, 0x02, &mod, &mod_len)) return E_INVALIDARG;
    if (!der_read_tlv(&seq, seq_end, 0x02, &exp, &exp_len)) return E_INVALIDARG;

    while (mod_len > 1 && *mod == 0) { mod++; mod_len--; }
    while (exp_len > 1 && *exp == 0) { exp++; exp_len--; }
    if (mod_len == 0 || exp_len == 0) return E_INVALIDARG;

    total = sizeof(*hdr) + exp_len + mod_len;
    if (!(buf = calloc(1, total))) return E_OUTOFMEMORY;
    hdr = (BCRYPT_RSAKEY_BLOB *)buf;
    hdr->Magic = BCRYPT_RSAPUBLIC_MAGIC;
    hdr->BitLength = mod_len * 8;
    hdr->cbPublicExp = exp_len;
    hdr->cbModulus = mod_len;
    memcpy(buf + sizeof(*hdr), exp, exp_len);
    memcpy(buf + sizeof(*hdr) + exp_len, mod, mod_len);

    *out_blob = buf;
    *out_len = total;
    return S_OK;
}

static HRESULT export_rsa_public_spki(BCRYPT_KEY_HANDLE key, IBuffer **out)
{
    static BYTE asn1_null[] = { 0x05, 0x00 };
    BYTE *bcrypt_blob = NULL;
    ULONG bcrypt_len = 0;
    BYTE *pkcs1_der = NULL;
    DWORD pkcs1_len = 0;
    BYTE *spki_der = NULL;
    DWORD spki_len = 0;
    CERT_PUBLIC_KEY_INFO spki;
    HRESULT hr;

    if (FAILED(hr = export_bcrypt_key_blob(key, BCRYPT_RSAPUBLIC_BLOB, &bcrypt_blob, &bcrypt_len)))
        return hr;

    hr = encode_bcrypt_rsa_public_to_pkcs1_der(bcrypt_blob, bcrypt_len, &pkcs1_der, &pkcs1_len);
    free(bcrypt_blob);
    if (FAILED(hr)) return hr;

    memset(&spki, 0, sizeof(spki));
    spki.Algorithm.pszObjId = (LPSTR)szOID_RSA_RSA;
    spki.Algorithm.Parameters.cbData = sizeof(asn1_null);
    spki.Algorithm.Parameters.pbData = asn1_null;
    spki.PublicKey.cbData = pkcs1_len;
    spki.PublicKey.pbData = pkcs1_der;
    spki.PublicKey.cUnusedBits = 0;

    if (!CryptEncodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, &spki,
                             CRYPT_ENCODE_ALLOC_FLAG, NULL, &spki_der, &spki_len))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        free(pkcs1_der);
        return hr;
    }
    free(pkcs1_der);

    hr = crypto_buffer_create(spki_len, spki_len, spki_der, out);
    LocalFree(spki_der);
    return hr;
}

static HRESULT export_ecc_public_spki(BCRYPT_KEY_HANDLE key, IBuffer **out)
{
    static BYTE oid_p256[] = { 0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07 };
    static BYTE oid_p384[] = { 0x06, 0x05, 0x2b, 0x81, 0x04, 0x00, 0x22 };
    static BYTE oid_p521[] = { 0x06, 0x05, 0x2b, 0x81, 0x04, 0x00, 0x23 };
    BYTE *bcrypt_blob = NULL;
    ULONG bcrypt_len = 0;
    BCRYPT_ECCKEY_BLOB *hdr;
    BYTE *oid_der = NULL;
    DWORD oid_len = 0;
    BYTE *point = NULL;
    DWORD point_len;
    BYTE *spki_der = NULL;
    DWORD spki_len = 0;
    CERT_PUBLIC_KEY_INFO spki;
    HRESULT hr;

    if (FAILED(hr = export_bcrypt_key_blob(key, BCRYPT_ECCPUBLIC_BLOB, &bcrypt_blob, &bcrypt_len)))
        return hr;

    if (bcrypt_len < sizeof(*hdr))
    {
        free(bcrypt_blob);
        return E_FAIL;
    }
    hdr = (BCRYPT_ECCKEY_BLOB *)bcrypt_blob;
    switch (hdr->dwMagic)
    {
    case BCRYPT_ECDSA_PUBLIC_P256_MAGIC: oid_der = oid_p256; oid_len = sizeof(oid_p256); break;
    case BCRYPT_ECDSA_PUBLIC_P384_MAGIC: oid_der = oid_p384; oid_len = sizeof(oid_p384); break;
    case BCRYPT_ECDSA_PUBLIC_P521_MAGIC: oid_der = oid_p521; oid_len = sizeof(oid_p521); break;
    default:
        free(bcrypt_blob);
        return E_NOTIMPL;
    }

    if (bcrypt_len < sizeof(*hdr) + 2 * hdr->cbKey)
    {
        free(bcrypt_blob);
        return E_FAIL;
    }

    point_len = 1 + 2 * hdr->cbKey;
    if (!(point = malloc(point_len)))
    {
        free(bcrypt_blob);
        return E_OUTOFMEMORY;
    }
    point[0] = 0x04;
    memcpy(point + 1, bcrypt_blob + sizeof(*hdr), 2 * hdr->cbKey);
    free(bcrypt_blob);

    memset(&spki, 0, sizeof(spki));
    spki.Algorithm.pszObjId = (LPSTR)szOID_ECC_PUBLIC_KEY;
    spki.Algorithm.Parameters.cbData = oid_len;
    spki.Algorithm.Parameters.pbData = oid_der;
    spki.PublicKey.cbData = point_len;
    spki.PublicKey.pbData = point;
    spki.PublicKey.cUnusedBits = 0;

    if (!CryptEncodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, &spki,
                             CRYPT_ENCODE_ALLOC_FLAG, NULL, &spki_der, &spki_len))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        free(point);
        return hr;
    }

    free(point);
    hr = crypto_buffer_create(spki_len, spki_len, spki_der, out);
    LocalFree(spki_der);
    return hr;
}

static HRESULT export_rsa_private_capi(BCRYPT_KEY_HANDLE key, BYTE **capi_out, ULONG *capi_len_out)
{
    BYTE *bcrypt_blob = NULL;
    ULONG bcrypt_len = 0;
    BCRYPT_RSAKEY_BLOB *hdr;
    const BYTE *src_exp, *src_mod, *src_p1, *src_p2, *src_e1, *src_e2, *src_coeff, *src_d;
    ULONG mod_len, half_len, capi_len, pubexp_val = 0, i;
    BYTE *capi;
    BLOBHEADER *bh;
    RSAPUBKEY *rpk;
    BYTE *p;
    HRESULT hr;

    if (FAILED(hr = export_bcrypt_key_blob(key, BCRYPT_RSAFULLPRIVATE_BLOB, &bcrypt_blob, &bcrypt_len)))
        return hr;

    hdr = (BCRYPT_RSAKEY_BLOB *)bcrypt_blob;
    mod_len = hdr->cbModulus;
    half_len = mod_len / 2;
    if (hdr->cbPublicExp > 4 || hdr->cbPrime1 != half_len || hdr->cbPrime2 != half_len ||
        bcrypt_len < sizeof(*hdr) + hdr->cbPublicExp + mod_len + 5 * half_len + mod_len)
    {
        free(bcrypt_blob);
        return E_FAIL;
    }

    src_exp   = bcrypt_blob + sizeof(*hdr);
    src_mod   = src_exp + hdr->cbPublicExp;
    src_p1    = src_mod + mod_len;
    src_p2    = src_p1 + half_len;
    src_e1    = src_p2 + half_len;
    src_e2    = src_e1 + half_len;
    src_coeff = src_e2 + half_len;
    src_d     = src_coeff + half_len;

    for (i = 0; i < hdr->cbPublicExp; ++i)
        pubexp_val = (pubexp_val << 8) | src_exp[i];

    capi_len = sizeof(BLOBHEADER) + sizeof(RSAPUBKEY) + mod_len + 5 * half_len + mod_len;
    if (!(capi = calloc(1, capi_len)))
    {
        free(bcrypt_blob);
        return E_OUTOFMEMORY;
    }

    bh = (BLOBHEADER *)capi;
    bh->bType = PRIVATEKEYBLOB;
    bh->bVersion = CUR_BLOB_VERSION;
    bh->aiKeyAlg = CALG_RSA_KEYX;

    rpk = (RSAPUBKEY *)(capi + sizeof(BLOBHEADER));
    rpk->magic = 0x32415352; /* "RSA2" */
    rpk->bitlen = hdr->BitLength;
    rpk->pubexp = pubexp_val;

    p = capi + sizeof(BLOBHEADER) + sizeof(RSAPUBKEY);
    reverse_bytes(p, src_mod, mod_len);   p += mod_len;
    reverse_bytes(p, src_p1, half_len);   p += half_len;
    reverse_bytes(p, src_p2, half_len);   p += half_len;
    reverse_bytes(p, src_e1, half_len);   p += half_len;
    reverse_bytes(p, src_e2, half_len);   p += half_len;
    reverse_bytes(p, src_coeff, half_len); p += half_len;
    reverse_bytes(p, src_d, mod_len);

    free(bcrypt_blob);
    *capi_out = capi;
    *capi_len_out = capi_len;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_key_ExportPrivateKeyWithBlobType(
        ICryptographicKey *iface, CryptographicPrivateKeyBlobType blob_type, IBuffer **value)
{
    struct crypto_key *impl = impl_from_ICryptographicKey(iface);
    BYTE *data = NULL;
    ULONG len = 0;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->kind != CRYPTO_KEY_ASYMMETRIC || !impl->has_private || !impl->key)
        return E_INVALIDARG;

    switch (blob_type)
    {
    case CryptographicPrivateKeyBlobType_BCryptPrivateKey:
        if (impl->is_rsa)
            hr = export_bcrypt_key_blob(impl->key, BCRYPT_RSAPRIVATE_BLOB, &data, &len);
        else if (impl->is_ecdsa)
            hr = export_bcrypt_key_blob(impl->key, BCRYPT_ECCPRIVATE_BLOB, &data, &len);
        else if (impl->is_dsa)
            hr = export_bcrypt_key_blob(impl->key, BCRYPT_DSA_PRIVATE_BLOB, &data, &len);
        else
            return E_NOTIMPL;
        if (FAILED(hr)) return hr;
        hr = crypto_buffer_create(len, len, data, value);
        free(data);
        return hr;

    case CryptographicPrivateKeyBlobType_BCryptEccFullPrivateKey:
        if (!impl->is_ecdsa) return E_INVALIDARG;
        hr = export_bcrypt_key_blob(impl->key, BCRYPT_ECCFULLPRIVATE_BLOB, &data, &len);
        if (FAILED(hr)) return hr;
        hr = crypto_buffer_create(len, len, data, value);
        free(data);
        return hr;

    case CryptographicPrivateKeyBlobType_Capi1PrivateKey:
        if (!impl->is_rsa) return E_NOTIMPL;
        if (FAILED(hr = export_rsa_private_capi(impl->key, &data, &len))) return hr;
        hr = crypto_buffer_create(len, len, data, value);
        free(data);
        return hr;

    case CryptographicPrivateKeyBlobType_Pkcs1RsaPrivateKey:
    case CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo:
    {
        BYTE *pkcs1_der = NULL;
        DWORD pkcs1_len = 0;
        if (!impl->is_rsa) return E_NOTIMPL;
        if (FAILED(hr = export_rsa_private_capi(impl->key, &data, &len))) return hr;
        if (!CryptEncodeObjectEx(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, PKCS_RSA_PRIVATE_KEY,
                                 data, CRYPT_ENCODE_ALLOC_FLAG, NULL, &pkcs1_der, &pkcs1_len))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            free(data);
            return hr;
        }
        free(data);
        if (blob_type == CryptographicPrivateKeyBlobType_Pkcs1RsaPrivateKey)
        {
            hr = crypto_buffer_create(pkcs1_len, pkcs1_len, pkcs1_der, value);
            LocalFree(pkcs1_der);
            return hr;
        }
        else
        {
            static BYTE asn1_null[] = { 0x05, 0x00 };
            CRYPT_PRIVATE_KEY_INFO pki;
            BYTE *p8_der = NULL;
            DWORD p8_len = 0;
            memset(&pki, 0, sizeof(pki));
            pki.Version = 0;
            pki.Algorithm.pszObjId = (LPSTR)szOID_RSA_RSA;
            pki.Algorithm.Parameters.cbData = sizeof(asn1_null);
            pki.Algorithm.Parameters.pbData = asn1_null;
            pki.PrivateKey.cbData = pkcs1_len;
            pki.PrivateKey.pbData = pkcs1_der;
            if (!CryptEncodeObjectEx(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, PKCS_PRIVATE_KEY_INFO,
                                     &pki, CRYPT_ENCODE_ALLOC_FLAG, NULL, &p8_der, &p8_len))
            {
                hr = HRESULT_FROM_WIN32(GetLastError());
                LocalFree(pkcs1_der);
                return hr;
            }
            LocalFree(pkcs1_der);
            hr = crypto_buffer_create(p8_len, p8_len, p8_der, value);
            LocalFree(p8_der);
            return hr;
        }
    }
    default:
        return E_INVALIDARG;
    }
}

static HRESULT STDMETHODCALLTYPE crypto_key_ExportDefaultPrivateKeyBlobType(
        ICryptographicKey *iface, IBuffer **value)
{
    return crypto_key_ExportPrivateKeyWithBlobType(iface, CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo, value);
}

static HRESULT STDMETHODCALLTYPE crypto_key_ExportPublicKeyWithBlobType(
        ICryptographicKey *iface, CryptographicPublicKeyBlobType blob_type, IBuffer **value)
{
    struct crypto_key *impl = impl_from_ICryptographicKey(iface);
    BYTE *data = NULL;
    ULONG len = 0;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->kind != CRYPTO_KEY_ASYMMETRIC || !impl->key)
        return E_INVALIDARG;

    switch (blob_type)
    {
    case CryptographicPublicKeyBlobType_BCryptPublicKey:
        if (impl->is_rsa)
            hr = export_bcrypt_key_blob(impl->key, BCRYPT_RSAPUBLIC_BLOB, &data, &len);
        else if (impl->is_ecdsa)
            hr = export_bcrypt_key_blob(impl->key, BCRYPT_ECCPUBLIC_BLOB, &data, &len);
        else if (impl->is_dsa)
            hr = export_bcrypt_key_blob(impl->key, BCRYPT_DSA_PUBLIC_BLOB, &data, &len);
        else
            return E_NOTIMPL;
        if (FAILED(hr)) return hr;
        hr = crypto_buffer_create(len, len, data, value);
        free(data);
        return hr;

    case CryptographicPublicKeyBlobType_BCryptEccFullPublicKey:
        if (!impl->is_ecdsa) return E_INVALIDARG;
        hr = export_bcrypt_key_blob(impl->key, BCRYPT_ECCFULLPUBLIC_BLOB, &data, &len);
        if (FAILED(hr)) return hr;
        hr = crypto_buffer_create(len, len, data, value);
        free(data);
        return hr;

    case CryptographicPublicKeyBlobType_Pkcs1RsaPublicKey:
    {
        BYTE *der = NULL;
        DWORD der_len = 0;
        if (!impl->is_rsa) return E_INVALIDARG;
        if (FAILED(hr = export_bcrypt_key_blob(impl->key, BCRYPT_RSAPUBLIC_BLOB, &data, &len)))
            return hr;
        hr = encode_bcrypt_rsa_public_to_pkcs1_der(data, len, &der, &der_len);
        free(data);
        if (FAILED(hr)) return hr;
        hr = crypto_buffer_create(der_len, der_len, der, value);
        free(der);
        return hr;
    }

    case CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo:
        if (impl->is_rsa)
            return export_rsa_public_spki(impl->key, value);
        if (impl->is_ecdsa)
            return export_ecc_public_spki(impl->key, value);
        return E_NOTIMPL;

    default:
        return E_INVALIDARG;
    }
}

static HRESULT STDMETHODCALLTYPE crypto_key_ExportDefaultPublicKeyBlobType(
        ICryptographicKey *iface, IBuffer **value)
{
    return crypto_key_ExportPublicKeyWithBlobType(iface, CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo, value);
}

static const struct ICryptographicKeyVtbl crypto_key_vtbl =
{
    crypto_key_QueryInterface,
    crypto_key_AddRef,
    crypto_key_Release,
    crypto_key_GetIids,
    crypto_key_GetRuntimeClassName,
    crypto_key_GetTrustLevel,
    crypto_key_get_KeySize,
    crypto_key_ExportDefaultPrivateKeyBlobType,
    crypto_key_ExportPrivateKeyWithBlobType,
    crypto_key_ExportDefaultPublicKeyBlobType,
    crypto_key_ExportPublicKeyWithBlobType,
};

struct encrypted_auth_data
{
    IEncryptedAndAuthenticatedData IEncryptedAndAuthenticatedData_iface;
    LONG ref;
    IBuffer *encrypted_data;
    IBuffer *auth_tag;
};

static inline struct encrypted_auth_data *impl_from_IEncryptedAndAuthenticatedData(IEncryptedAndAuthenticatedData *iface)
{
    return CONTAINING_RECORD(iface, struct encrypted_auth_data, IEncryptedAndAuthenticatedData_iface);
}

static HRESULT STDMETHODCALLTYPE enc_auth_QueryInterface(IEncryptedAndAuthenticatedData *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IEncryptedAndAuthenticatedData))
    {
        IEncryptedAndAuthenticatedData_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE enc_auth_AddRef(IEncryptedAndAuthenticatedData *iface)
{
    struct encrypted_auth_data *impl = impl_from_IEncryptedAndAuthenticatedData(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE enc_auth_Release(IEncryptedAndAuthenticatedData *iface)
{
    struct encrypted_auth_data *impl = impl_from_IEncryptedAndAuthenticatedData(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->encrypted_data) IBuffer_Release(impl->encrypted_data);
        if (impl->auth_tag) IBuffer_Release(impl->auth_tag);
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE enc_auth_GetIids(IEncryptedAndAuthenticatedData *iface, ULONG *c, IID **i)
{
    *c = 1;
    *i = CoTaskMemAlloc(sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_IEncryptedAndAuthenticatedData;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE enc_auth_GetRuntimeClassName(IEncryptedAndAuthenticatedData *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_EncryptedAndAuthenticatedData, n);
}

static HRESULT STDMETHODCALLTYPE enc_auth_GetTrustLevel(IEncryptedAndAuthenticatedData *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE enc_auth_get_EncryptedData(IEncryptedAndAuthenticatedData *iface, IBuffer **value)
{
    struct encrypted_auth_data *impl = impl_from_IEncryptedAndAuthenticatedData(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->encrypted_data;
    if (*value) IBuffer_AddRef(*value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE enc_auth_get_AuthenticationTag(IEncryptedAndAuthenticatedData *iface, IBuffer **value)
{
    struct encrypted_auth_data *impl = impl_from_IEncryptedAndAuthenticatedData(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->auth_tag;
    if (*value) IBuffer_AddRef(*value);
    return S_OK;
}

static const struct IEncryptedAndAuthenticatedDataVtbl enc_auth_vtbl =
{
    enc_auth_QueryInterface,
    enc_auth_AddRef,
    enc_auth_Release,
    enc_auth_GetIids,
    enc_auth_GetRuntimeClassName,
    enc_auth_GetTrustLevel,
    enc_auth_get_EncryptedData,
    enc_auth_get_AuthenticationTag,
};

/* =========================================================================
 * 4. MacAlgorithmNames & MacAlgorithmProvider
 * ========================================================================= */

static HRESULT STDMETHODCALLTYPE mac_names_get_HmacMd5(IMacAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"HMAC_MD5", v); }
static HRESULT STDMETHODCALLTYPE mac_names_get_HmacSha1(IMacAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"HMAC_SHA1", v); }
static HRESULT STDMETHODCALLTYPE mac_names_get_HmacSha256(IMacAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"HMAC_SHA256", v); }
static HRESULT STDMETHODCALLTYPE mac_names_get_HmacSha384(IMacAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"HMAC_SHA384", v); }
static HRESULT STDMETHODCALLTYPE mac_names_get_HmacSha512(IMacAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"HMAC_SHA512", v); }
static HRESULT STDMETHODCALLTYPE mac_names_get_AesCmac(IMacAlgorithmNamesStatics *iface, HSTRING *v) { return create_hstring_const(L"AES_CMAC", v); }

static const struct IMacAlgorithmNamesStaticsVtbl mac_names_statics_vtbl;
DEFINE_STATIC_FACTORY(mac_names, IMacAlgorithmNamesStatics, IID_IMacAlgorithmNamesStatics, mac_names_statics_vtbl)
DEFINE_IINSPECTABLE(mac_names_statics, IMacAlgorithmNamesStatics, struct mac_names_factory, IActivationFactory_iface)

static const struct IMacAlgorithmNamesStaticsVtbl mac_names_statics_vtbl =
{
    mac_names_statics_QueryInterface,
    mac_names_statics_AddRef,
    mac_names_statics_Release,
    mac_names_statics_GetIids,
    mac_names_statics_GetRuntimeClassName,
    mac_names_statics_GetTrustLevel,
    mac_names_get_HmacMd5,
    mac_names_get_HmacSha1,
    mac_names_get_HmacSha256,
    mac_names_get_HmacSha384,
    mac_names_get_HmacSha512,
    mac_names_get_AesCmac,
};

IActivationFactory *mac_algorithm_names_factory = &mac_names_factory_inst.IActivationFactory_iface;

struct mac_provider
{
    IMacAlgorithmProvider IMacAlgorithmProvider_iface;
    IMacAlgorithmProvider2 IMacAlgorithmProvider2_iface;
    LONG ref;
    const WCHAR *winrt_name;
    const WCHAR *bcrypt_alg;
    DWORD alg_flags;
    UINT32 mac_length;
};

static inline struct mac_provider *impl_from_IMacAlgorithmProvider(IMacAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct mac_provider, IMacAlgorithmProvider_iface);
}

static HRESULT STDMETHODCALLTYPE mac_provider_QueryInterface(IMacAlgorithmProvider *iface, REFIID iid, void **out)
{
    struct mac_provider *impl = impl_from_IMacAlgorithmProvider(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IMacAlgorithmProvider))
    {
        IMacAlgorithmProvider_AddRef(iface);
        *out = &impl->IMacAlgorithmProvider_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMacAlgorithmProvider2))
    {
        IMacAlgorithmProvider_AddRef(iface);
        *out = &impl->IMacAlgorithmProvider2_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE mac_provider_AddRef(IMacAlgorithmProvider *iface)
{
    struct mac_provider *impl = impl_from_IMacAlgorithmProvider(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE mac_provider_Release(IMacAlgorithmProvider *iface)
{
    struct mac_provider *impl = impl_from_IMacAlgorithmProvider(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT STDMETHODCALLTYPE mac_provider_GetIids(IMacAlgorithmProvider *iface, ULONG *c, IID **i)
{
    *c = 2;
    *i = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_IMacAlgorithmProvider;
    (*i)[1] = IID_IMacAlgorithmProvider2;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE mac_provider_GetRuntimeClassName(IMacAlgorithmProvider *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_MacAlgorithmProvider, n);
}

static HRESULT STDMETHODCALLTYPE mac_provider_GetTrustLevel(IMacAlgorithmProvider *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE mac_provider_get_AlgorithmName(IMacAlgorithmProvider *iface, HSTRING *value)
{
    struct mac_provider *impl = impl_from_IMacAlgorithmProvider(iface);
    return create_hstring_const(impl->winrt_name, value);
}

static HRESULT STDMETHODCALLTYPE mac_provider_get_MacLength(IMacAlgorithmProvider *iface, UINT32 *value)
{
    struct mac_provider *impl = impl_from_IMacAlgorithmProvider(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->mac_length;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE mac_provider_CreateKey(IMacAlgorithmProvider *iface, IBuffer *key_material,
                                                        ICryptographicKey **mac_key)
{
    struct mac_provider *impl = impl_from_IMacAlgorithmProvider(iface);
    struct crypto_key *key;
    const BYTE *bytes;
    UINT32 len;
    HRESULT hr;

    if (!mac_key) return E_INVALIDARG;
    *mac_key = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(key_material, &bytes, &len)))
        return hr;

    if (!(key = calloc(1, sizeof(*key))))
        return E_OUTOFMEMORY;
    key->ICryptographicKey_iface.lpVtbl = &crypto_key_vtbl;
    key->ref = 1;
    key->kind = CRYPTO_KEY_MAC;
    key->key_size_bits = len * 8;
    key->bcrypt_alg_name = impl->bcrypt_alg;
    key->mac_alg_flags = impl->alg_flags;
    key->hash_len = impl->mac_length;
    if (len)
    {
        if (!(key->secret = malloc(len)))
        {
            free(key);
            return E_OUTOFMEMORY;
        }
        memcpy(key->secret, bytes, len);
        key->secret_len = len;
    }

    *mac_key = &key->ICryptographicKey_iface;
    return S_OK;
}

static const struct IMacAlgorithmProviderVtbl mac_provider_vtbl =
{
    mac_provider_QueryInterface,
    mac_provider_AddRef,
    mac_provider_Release,
    mac_provider_GetIids,
    mac_provider_GetRuntimeClassName,
    mac_provider_GetTrustLevel,
    mac_provider_get_AlgorithmName,
    mac_provider_get_MacLength,
    mac_provider_CreateKey,
};

DEFINE_IINSPECTABLE(mac_provider2, IMacAlgorithmProvider2, struct mac_provider, IMacAlgorithmProvider_iface)

static HRESULT STDMETHODCALLTYPE mac_provider2_CreateHash(IMacAlgorithmProvider2 *iface, IBuffer *key_material,
                                                          IHashComputation **value)
{
    struct mac_provider *impl = impl_from_IMacAlgorithmProvider2(iface);
    const BYTE *bytes;
    UINT32 len;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(key_material, &bytes, &len)))
        return hr;

    return crypto_hash_create(impl->bcrypt_alg, impl->alg_flags, bytes, len, value);
}

static const struct IMacAlgorithmProvider2Vtbl mac_provider2_vtbl =
{
    mac_provider2_QueryInterface,
    mac_provider2_AddRef,
    mac_provider2_Release,
    mac_provider2_GetIids,
    mac_provider2_GetRuntimeClassName,
    mac_provider2_GetTrustLevel,
    mac_provider2_CreateHash,
};

static const struct
{
    const WCHAR *winrt_name;
    const WCHAR *bcrypt_alg;
    DWORD alg_flags;
    UINT32 mac_len;
} mac_alg_table[] =
{
    { L"HMAC_MD5",    BCRYPT_MD5_ALGORITHM,      BCRYPT_ALG_HANDLE_HMAC_FLAG, 16 },
    { L"HMAC_SHA1",   BCRYPT_SHA1_ALGORITHM,     BCRYPT_ALG_HANDLE_HMAC_FLAG, 20 },
    { L"HMAC_SHA256", BCRYPT_SHA256_ALGORITHM,   BCRYPT_ALG_HANDLE_HMAC_FLAG, 32 },
    { L"HMAC_SHA384", BCRYPT_SHA384_ALGORITHM,   BCRYPT_ALG_HANDLE_HMAC_FLAG, 48 },
    { L"HMAC_SHA512", BCRYPT_SHA512_ALGORITHM,   BCRYPT_ALG_HANDLE_HMAC_FLAG, 64 },
    { L"AES_CMAC",    BCRYPT_AES_CMAC_ALGORITHM, 0,                           16 },
};

static HRESULT STDMETHODCALLTYPE mac_provider_statics_OpenAlgorithm(
        IMacAlgorithmProviderStatics *iface, HSTRING algorithm, IMacAlgorithmProvider **provider)
{
    const WCHAR *name = WindowsGetStringRawBuffer(algorithm, NULL);
    struct mac_provider *impl;
    size_t i;

    if (!provider) return E_INVALIDARG;
    *provider = NULL;

    for (i = 0; i < ARRAY_SIZE(mac_alg_table); ++i)
    {
        if (!_wcsicmp(name, mac_alg_table[i].winrt_name))
        {
            if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
            impl->IMacAlgorithmProvider_iface.lpVtbl = &mac_provider_vtbl;
            impl->IMacAlgorithmProvider2_iface.lpVtbl = &mac_provider2_vtbl;
            impl->ref = 1;
            impl->winrt_name = mac_alg_table[i].winrt_name;
            impl->bcrypt_alg = mac_alg_table[i].bcrypt_alg;
            impl->alg_flags = mac_alg_table[i].alg_flags;
            impl->mac_length = mac_alg_table[i].mac_len;
            *provider = &impl->IMacAlgorithmProvider_iface;
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

static const struct IMacAlgorithmProviderStaticsVtbl mac_provider_statics_vtbl;
DEFINE_STATIC_FACTORY(mac_provider, IMacAlgorithmProviderStatics, IID_IMacAlgorithmProviderStatics, mac_provider_statics_vtbl)
DEFINE_IINSPECTABLE(mac_provider_statics, IMacAlgorithmProviderStatics, struct mac_provider_factory, IActivationFactory_iface)

static const struct IMacAlgorithmProviderStaticsVtbl mac_provider_statics_vtbl =
{
    mac_provider_statics_QueryInterface,
    mac_provider_statics_AddRef,
    mac_provider_statics_Release,
    mac_provider_statics_GetIids,
    mac_provider_statics_GetRuntimeClassName,
    mac_provider_statics_GetTrustLevel,
    mac_provider_statics_OpenAlgorithm,
};

IActivationFactory *mac_algorithm_provider_factory = &mac_provider_factory_inst.IActivationFactory_iface;

/* =========================================================================
 * 5. SymmetricAlgorithmNames & SymmetricKeyAlgorithmProvider
 * ========================================================================= */

static HRESULT STDMETHODCALLTYPE sym_names_get_DesCbc(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"DES_CBC", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_DesEcb(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"DES_ECB", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_TripleDesCbc(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"3DES_CBC", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_TripleDesEcb(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"3DES_ECB", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_Rc2Cbc(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RC2_CBC", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_Rc2Ecb(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RC2_ECB", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_AesCbc(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"AES_CBC", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_AesEcb(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"AES_ECB", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_AesGcm(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"AES_GCM", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_AesCcm(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"AES_CCM", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_AesCbcPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"AES_CBC_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_AesEcbPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"AES_ECB_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_DesCbcPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"DES_CBC_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_DesEcbPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"DES_ECB_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_TripleDesCbcPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"3DES_CBC_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_TripleDesEcbPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"3DES_ECB_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_Rc2CbcPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RC2_CBC_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_Rc2EcbPkcs7(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RC2_ECB_PKCS7", v); }
static HRESULT STDMETHODCALLTYPE sym_names_get_Rc4(ISymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RC4", v); }

static const struct ISymmetricAlgorithmNamesStaticsVtbl sym_names_statics_vtbl;
DEFINE_STATIC_FACTORY(sym_names, ISymmetricAlgorithmNamesStatics, IID_ISymmetricAlgorithmNamesStatics, sym_names_statics_vtbl)
DEFINE_IINSPECTABLE(sym_names_statics, ISymmetricAlgorithmNamesStatics, struct sym_names_factory, IActivationFactory_iface)

static const struct ISymmetricAlgorithmNamesStaticsVtbl sym_names_statics_vtbl =
{
    sym_names_statics_QueryInterface,
    sym_names_statics_AddRef,
    sym_names_statics_Release,
    sym_names_statics_GetIids,
    sym_names_statics_GetRuntimeClassName,
    sym_names_statics_GetTrustLevel,
    sym_names_get_DesCbc,
    sym_names_get_DesEcb,
    sym_names_get_TripleDesCbc,
    sym_names_get_TripleDesEcb,
    sym_names_get_Rc2Cbc,
    sym_names_get_Rc2Ecb,
    sym_names_get_AesCbc,
    sym_names_get_AesEcb,
    sym_names_get_AesGcm,
    sym_names_get_AesCcm,
    sym_names_get_AesCbcPkcs7,
    sym_names_get_AesEcbPkcs7,
    sym_names_get_DesCbcPkcs7,
    sym_names_get_DesEcbPkcs7,
    sym_names_get_TripleDesCbcPkcs7,
    sym_names_get_TripleDesEcbPkcs7,
    sym_names_get_Rc2CbcPkcs7,
    sym_names_get_Rc2EcbPkcs7,
    sym_names_get_Rc4,
};

IActivationFactory *symmetric_algorithm_names_factory = &sym_names_factory_inst.IActivationFactory_iface;

struct sym_alg_desc
{
    const WCHAR *winrt_name;
    const WCHAR *bcrypt_alg;
    const WCHAR *chain_mode;
    UINT32 block_len;
    BOOL pkcs7;
    BOOL is_cbc;
    BOOL is_aead;
};

static const struct sym_alg_desc sym_alg_table[] =
{
    { L"AES_CBC",        BCRYPT_AES_ALGORITHM,  BCRYPT_CHAIN_MODE_CBC, 16, FALSE, TRUE,  FALSE },
    { L"AES_ECB",        BCRYPT_AES_ALGORITHM,  BCRYPT_CHAIN_MODE_ECB, 16, FALSE, FALSE, FALSE },
    { L"AES_GCM",        BCRYPT_AES_ALGORITHM,  BCRYPT_CHAIN_MODE_GCM, 16, FALSE, FALSE, TRUE  },
    { L"AES_CCM",        BCRYPT_AES_ALGORITHM,  BCRYPT_CHAIN_MODE_CCM, 16, FALSE, FALSE, TRUE  },
    { L"AES_CBC_PKCS7",  BCRYPT_AES_ALGORITHM,  BCRYPT_CHAIN_MODE_CBC, 16, TRUE,  TRUE,  FALSE },
    { L"AES_ECB_PKCS7",  BCRYPT_AES_ALGORITHM,  BCRYPT_CHAIN_MODE_ECB, 16, TRUE,  FALSE, FALSE },
    { L"DES_CBC",        BCRYPT_DES_ALGORITHM,  BCRYPT_CHAIN_MODE_CBC,  8, FALSE, TRUE,  FALSE },
    { L"DES_ECB",        BCRYPT_DES_ALGORITHM,  BCRYPT_CHAIN_MODE_ECB,  8, FALSE, FALSE, FALSE },
    { L"DES_CBC_PKCS7",  BCRYPT_DES_ALGORITHM,  BCRYPT_CHAIN_MODE_CBC,  8, TRUE,  TRUE,  FALSE },
    { L"DES_ECB_PKCS7",  BCRYPT_DES_ALGORITHM,  BCRYPT_CHAIN_MODE_ECB,  8, TRUE,  FALSE, FALSE },
    { L"3DES_CBC",       BCRYPT_3DES_ALGORITHM, BCRYPT_CHAIN_MODE_CBC,  8, FALSE, TRUE,  FALSE },
    { L"3DES_ECB",       BCRYPT_3DES_ALGORITHM, BCRYPT_CHAIN_MODE_ECB,  8, FALSE, FALSE, FALSE },
    { L"3DES_CBC_PKCS7", BCRYPT_3DES_ALGORITHM, BCRYPT_CHAIN_MODE_CBC,  8, TRUE,  TRUE,  FALSE },
    { L"3DES_ECB_PKCS7", BCRYPT_3DES_ALGORITHM, BCRYPT_CHAIN_MODE_ECB,  8, TRUE,  FALSE, FALSE },
    { L"RC2_CBC",        BCRYPT_RC2_ALGORITHM,  BCRYPT_CHAIN_MODE_CBC,  8, FALSE, TRUE,  FALSE },
    { L"RC2_ECB",        BCRYPT_RC2_ALGORITHM,  BCRYPT_CHAIN_MODE_ECB,  8, FALSE, FALSE, FALSE },
    { L"RC2_CBC_PKCS7",  BCRYPT_RC2_ALGORITHM,  BCRYPT_CHAIN_MODE_CBC,  8, TRUE,  TRUE,  FALSE },
    { L"RC2_ECB_PKCS7",  BCRYPT_RC2_ALGORITHM,  BCRYPT_CHAIN_MODE_ECB,  8, TRUE,  FALSE, FALSE },
    { L"RC4",            BCRYPT_RC4_ALGORITHM,  NULL,                   1, FALSE, FALSE, FALSE },
};

struct sym_provider
{
    ISymmetricKeyAlgorithmProvider ISymmetricKeyAlgorithmProvider_iface;
    LONG ref;
    const struct sym_alg_desc *desc;
};

static inline struct sym_provider *impl_from_ISymmetricKeyAlgorithmProvider(ISymmetricKeyAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct sym_provider, ISymmetricKeyAlgorithmProvider_iface);
}

static HRESULT STDMETHODCALLTYPE sym_provider_QueryInterface(ISymmetricKeyAlgorithmProvider *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ISymmetricKeyAlgorithmProvider))
    {
        ISymmetricKeyAlgorithmProvider_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE sym_provider_AddRef(ISymmetricKeyAlgorithmProvider *iface)
{
    struct sym_provider *impl = impl_from_ISymmetricKeyAlgorithmProvider(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE sym_provider_Release(ISymmetricKeyAlgorithmProvider *iface)
{
    struct sym_provider *impl = impl_from_ISymmetricKeyAlgorithmProvider(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT STDMETHODCALLTYPE sym_provider_GetIids(ISymmetricKeyAlgorithmProvider *iface, ULONG *c, IID **i)
{
    *c = 1;
    *i = CoTaskMemAlloc(sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_ISymmetricKeyAlgorithmProvider;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sym_provider_GetRuntimeClassName(ISymmetricKeyAlgorithmProvider *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_SymmetricKeyAlgorithmProvider, n);
}

static HRESULT STDMETHODCALLTYPE sym_provider_GetTrustLevel(ISymmetricKeyAlgorithmProvider *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sym_provider_get_AlgorithmName(ISymmetricKeyAlgorithmProvider *iface, HSTRING *value)
{
    struct sym_provider *impl = impl_from_ISymmetricKeyAlgorithmProvider(iface);
    return create_hstring_const(impl->desc->winrt_name, value);
}

static HRESULT STDMETHODCALLTYPE sym_provider_get_BlockLength(ISymmetricKeyAlgorithmProvider *iface, UINT32 *value)
{
    struct sym_provider *impl = impl_from_ISymmetricKeyAlgorithmProvider(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->desc->block_len;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sym_provider_CreateSymmetricKey(
        ISymmetricKeyAlgorithmProvider *iface, IBuffer *key_material, ICryptographicKey **out)
{
    struct sym_provider *impl = impl_from_ISymmetricKeyAlgorithmProvider(iface);
    struct crypto_key *key;
    const BYTE *bytes;
    UINT32 len;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(key_material, &bytes, &len)))
        return hr;
    if (!len)
        return E_INVALIDARG;

    if (!(key = calloc(1, sizeof(*key))))
        return E_OUTOFMEMORY;

    key->ICryptographicKey_iface.lpVtbl = &crypto_key_vtbl;
    key->ref = 1;
    key->kind = CRYPTO_KEY_SYMMETRIC;
    key->key_size_bits = len * 8;
    key->block_length = impl->desc->block_len;
    key->pkcs7_padding = impl->desc->pkcs7;
    key->is_cbc = impl->desc->is_cbc;
    key->is_aead = impl->desc->is_aead;
    key->bcrypt_alg_name = impl->desc->bcrypt_alg;

    status = BCryptOpenAlgorithmProvider(&key->alg, impl->desc->bcrypt_alg, NULL, 0);
    if (status) goto fail;

    if (impl->desc->chain_mode)
    {
        status = BCryptSetProperty(key->alg, BCRYPT_CHAINING_MODE, (PUCHAR)impl->desc->chain_mode,
                                   (ULONG)((wcslen(impl->desc->chain_mode) + 1) * sizeof(WCHAR)), 0);
        if (status) goto fail;
    }

    status = BCryptGenerateSymmetricKey(key->alg, &key->key, NULL, 0, (PUCHAR)bytes, len, 0);
    if (status) goto fail;

    *out = &key->ICryptographicKey_iface;
    return S_OK;

fail:
    crypto_key_Release(&key->ICryptographicKey_iface);
    return hr_from_ntstatus(status);
}

static const struct ISymmetricKeyAlgorithmProviderVtbl sym_provider_vtbl =
{
    sym_provider_QueryInterface,
    sym_provider_AddRef,
    sym_provider_Release,
    sym_provider_GetIids,
    sym_provider_GetRuntimeClassName,
    sym_provider_GetTrustLevel,
    sym_provider_get_AlgorithmName,
    sym_provider_get_BlockLength,
    sym_provider_CreateSymmetricKey,
};

static HRESULT STDMETHODCALLTYPE sym_provider_statics_OpenAlgorithm(
        ISymmetricKeyAlgorithmProviderStatics *iface, HSTRING algorithm, ISymmetricKeyAlgorithmProvider **provider)
{
    const WCHAR *name = WindowsGetStringRawBuffer(algorithm, NULL);
    struct sym_provider *impl;
    size_t i;

    if (!provider) return E_INVALIDARG;
    *provider = NULL;

    for (i = 0; i < ARRAY_SIZE(sym_alg_table); ++i)
    {
        if (!_wcsicmp(name, sym_alg_table[i].winrt_name))
        {
            if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
            impl->ISymmetricKeyAlgorithmProvider_iface.lpVtbl = &sym_provider_vtbl;
            impl->ref = 1;
            impl->desc = &sym_alg_table[i];
            *provider = &impl->ISymmetricKeyAlgorithmProvider_iface;
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

static const struct ISymmetricKeyAlgorithmProviderStaticsVtbl sym_provider_statics_vtbl;
DEFINE_STATIC_FACTORY(sym_provider, ISymmetricKeyAlgorithmProviderStatics, IID_ISymmetricKeyAlgorithmProviderStatics, sym_provider_statics_vtbl)
DEFINE_IINSPECTABLE(sym_provider_statics, ISymmetricKeyAlgorithmProviderStatics, struct sym_provider_factory, IActivationFactory_iface)

static const struct ISymmetricKeyAlgorithmProviderStaticsVtbl sym_provider_statics_vtbl =
{
    sym_provider_statics_QueryInterface,
    sym_provider_statics_AddRef,
    sym_provider_statics_Release,
    sym_provider_statics_GetIids,
    sym_provider_statics_GetRuntimeClassName,
    sym_provider_statics_GetTrustLevel,
    sym_provider_statics_OpenAlgorithm,
};

IActivationFactory *symmetric_key_provider_factory = &sym_provider_factory_inst.IActivationFactory_iface;

/* =========================================================================
 * 6. AsymmetricAlgorithmNames & AsymmetricKeyAlgorithmProvider
 * ========================================================================= */

static HRESULT STDMETHODCALLTYPE asym_names_get_RsaPkcs1(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSA_PKCS1", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaOaepSha1(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSA_OAEP_SHA1", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaOaepSha256(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSA_OAEP_SHA256", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaOaepSha384(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSA_OAEP_SHA384", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaOaepSha512(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSA_OAEP_SHA512", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_EcdsaP256Sha256(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"ECDSA_P256_SHA256", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_EcdsaP384Sha384(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"ECDSA_P384_SHA384", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_EcdsaP521Sha512(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"ECDSA_P521_SHA512", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_DsaSha1(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"DSA_SHA1", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_DsaSha256(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"DSA_SHA256", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPkcs1Sha1(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PKCS1_SHA1", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPkcs1Sha256(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PKCS1_SHA256", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPkcs1Sha384(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PKCS1_SHA384", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPkcs1Sha512(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PKCS1_SHA512", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPssSha1(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PSS_SHA1", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPssSha256(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PSS_SHA256", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPssSha384(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PSS_SHA384", v); }
static HRESULT STDMETHODCALLTYPE asym_names_get_RsaSignPssSha512(IAsymmetricAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"RSASIGN_PSS_SHA512", v); }

static HRESULT STDMETHODCALLTYPE asym_names2_get_EcdsaSha256(IAsymmetricAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"ECDSA_SHA256", v); }
static HRESULT STDMETHODCALLTYPE asym_names2_get_EcdsaSha384(IAsymmetricAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"ECDSA_SHA384", v); }
static HRESULT STDMETHODCALLTYPE asym_names2_get_EcdsaSha512(IAsymmetricAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"ECDSA_SHA512", v); }

static const struct IAsymmetricAlgorithmNamesStaticsVtbl asym_names_statics_vtbl;
static const struct IAsymmetricAlgorithmNamesStatics2Vtbl asym_names_statics2_vtbl;
DEFINE_STATIC_FACTORY2(asym_names,
    IAsymmetricAlgorithmNamesStatics, IID_IAsymmetricAlgorithmNamesStatics, asym_names_statics_vtbl,
    IAsymmetricAlgorithmNamesStatics2, IID_IAsymmetricAlgorithmNamesStatics2, asym_names_statics2_vtbl)
DEFINE_IINSPECTABLE(asym_names_statics, IAsymmetricAlgorithmNamesStatics, struct asym_names_factory, IActivationFactory_iface)
DEFINE_IINSPECTABLE(asym_names_statics2, IAsymmetricAlgorithmNamesStatics2, struct asym_names_factory, IActivationFactory_iface)

static const struct IAsymmetricAlgorithmNamesStaticsVtbl asym_names_statics_vtbl =
{
    asym_names_statics_QueryInterface,
    asym_names_statics_AddRef,
    asym_names_statics_Release,
    asym_names_statics_GetIids,
    asym_names_statics_GetRuntimeClassName,
    asym_names_statics_GetTrustLevel,
    asym_names_get_RsaPkcs1,
    asym_names_get_RsaOaepSha1,
    asym_names_get_RsaOaepSha256,
    asym_names_get_RsaOaepSha384,
    asym_names_get_RsaOaepSha512,
    asym_names_get_EcdsaP256Sha256,
    asym_names_get_EcdsaP384Sha384,
    asym_names_get_EcdsaP521Sha512,
    asym_names_get_DsaSha1,
    asym_names_get_DsaSha256,
    asym_names_get_RsaSignPkcs1Sha1,
    asym_names_get_RsaSignPkcs1Sha256,
    asym_names_get_RsaSignPkcs1Sha384,
    asym_names_get_RsaSignPkcs1Sha512,
    asym_names_get_RsaSignPssSha1,
    asym_names_get_RsaSignPssSha256,
    asym_names_get_RsaSignPssSha384,
    asym_names_get_RsaSignPssSha512,
};

static const struct IAsymmetricAlgorithmNamesStatics2Vtbl asym_names_statics2_vtbl =
{
    asym_names_statics2_QueryInterface,
    asym_names_statics2_AddRef,
    asym_names_statics2_Release,
    asym_names_statics2_GetIids,
    asym_names_statics2_GetRuntimeClassName,
    asym_names_statics2_GetTrustLevel,
    asym_names2_get_EcdsaSha256,
    asym_names2_get_EcdsaSha384,
    asym_names2_get_EcdsaSha512,
};

IActivationFactory *asymmetric_algorithm_names_factory = &asym_names_factory_inst.IActivationFactory_iface;

struct asym_alg_desc
{
    const WCHAR *winrt_name;
    const WCHAR *bcrypt_alg;
    const WCHAR *hash_alg;
    UINT32 hash_len;
    CryptographicPadding padding;
    BOOL is_rsa;
    BOOL is_ecdsa;
    BOOL is_dsa;
    UINT32 fixed_bits;
};

static const struct asym_alg_desc asym_alg_table[] =
{
    { L"RSA_PKCS1",            BCRYPT_RSA_ALGORITHM,        NULL,                   0,  CryptographicPadding_RsaPkcs1V15, TRUE,  FALSE, FALSE, 0   },
    { L"RSA_OAEP_SHA1",        BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA1_ALGORITHM,  20, CryptographicPadding_RsaOaep,     TRUE,  FALSE, FALSE, 0   },
    { L"RSA_OAEP_SHA256",      BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA256_ALGORITHM,32, CryptographicPadding_RsaOaep,     TRUE,  FALSE, FALSE, 0   },
    { L"RSA_OAEP_SHA384",      BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA384_ALGORITHM,48, CryptographicPadding_RsaOaep,     TRUE,  FALSE, FALSE, 0   },
    { L"RSA_OAEP_SHA512",      BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA512_ALGORITHM,64, CryptographicPadding_RsaOaep,     TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PKCS1_SHA1",   BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA1_ALGORITHM,  20, CryptographicPadding_RsaPkcs1V15, TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PKCS1_SHA256", BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA256_ALGORITHM,32, CryptographicPadding_RsaPkcs1V15, TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PKCS1_SHA384", BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA384_ALGORITHM,48, CryptographicPadding_RsaPkcs1V15, TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PKCS1_SHA512", BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA512_ALGORITHM,64, CryptographicPadding_RsaPkcs1V15, TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PSS_SHA1",     BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA1_ALGORITHM,  20, CryptographicPadding_RsaPss,      TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PSS_SHA256",   BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA256_ALGORITHM,32, CryptographicPadding_RsaPss,      TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PSS_SHA384",   BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA384_ALGORITHM,48, CryptographicPadding_RsaPss,      TRUE,  FALSE, FALSE, 0   },
    { L"RSASIGN_PSS_SHA512",   BCRYPT_RSA_ALGORITHM,        BCRYPT_SHA512_ALGORITHM,64, CryptographicPadding_RsaPss,      TRUE,  FALSE, FALSE, 0   },
    { L"ECDSA_P256_SHA256",    BCRYPT_ECDSA_P256_ALGORITHM, BCRYPT_SHA256_ALGORITHM,32, CryptographicPadding_None,        FALSE, TRUE,  FALSE, 256 },
    { L"ECDSA_P384_SHA384",    BCRYPT_ECDSA_P384_ALGORITHM, BCRYPT_SHA384_ALGORITHM,48, CryptographicPadding_None,        FALSE, TRUE,  FALSE, 384 },
    { L"ECDSA_P521_SHA512",    BCRYPT_ECDSA_P521_ALGORITHM, BCRYPT_SHA512_ALGORITHM,64, CryptographicPadding_None,        FALSE, TRUE,  FALSE, 521 },
    { L"ECDSA_SHA256",         BCRYPT_ECDSA_P256_ALGORITHM, BCRYPT_SHA256_ALGORITHM,32, CryptographicPadding_None,        FALSE, TRUE,  FALSE, 0   },
    { L"ECDSA_SHA384",         BCRYPT_ECDSA_P384_ALGORITHM, BCRYPT_SHA384_ALGORITHM,48, CryptographicPadding_None,        FALSE, TRUE,  FALSE, 0   },
    { L"ECDSA_SHA512",         BCRYPT_ECDSA_P521_ALGORITHM, BCRYPT_SHA512_ALGORITHM,64, CryptographicPadding_None,        FALSE, TRUE,  FALSE, 0   },
    { L"DSA_SHA1",             BCRYPT_DSA_ALGORITHM,        BCRYPT_SHA1_ALGORITHM,  20, CryptographicPadding_None,        FALSE, FALSE, TRUE,  0   },
    { L"DSA_SHA256",           BCRYPT_DSA_ALGORITHM,        BCRYPT_SHA256_ALGORITHM,32, CryptographicPadding_None,        FALSE, FALSE, TRUE,  0   },
};

struct asym_provider
{
    IAsymmetricKeyAlgorithmProvider IAsymmetricKeyAlgorithmProvider_iface;
    IAsymmetricKeyAlgorithmProvider2 IAsymmetricKeyAlgorithmProvider2_iface;
    LONG ref;
    const struct asym_alg_desc *desc;
};

static inline struct asym_provider *impl_from_IAsymmetricKeyAlgorithmProvider(IAsymmetricKeyAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct asym_provider, IAsymmetricKeyAlgorithmProvider_iface);
}

static HRESULT STDMETHODCALLTYPE asym_provider_QueryInterface(IAsymmetricKeyAlgorithmProvider *iface, REFIID iid, void **out)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsymmetricKeyAlgorithmProvider))
    {
        IAsymmetricKeyAlgorithmProvider_AddRef(iface);
        *out = &impl->IAsymmetricKeyAlgorithmProvider_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsymmetricKeyAlgorithmProvider2))
    {
        IAsymmetricKeyAlgorithmProvider_AddRef(iface);
        *out = &impl->IAsymmetricKeyAlgorithmProvider2_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE asym_provider_AddRef(IAsymmetricKeyAlgorithmProvider *iface)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE asym_provider_Release(IAsymmetricKeyAlgorithmProvider *iface)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT STDMETHODCALLTYPE asym_provider_GetIids(IAsymmetricKeyAlgorithmProvider *iface, ULONG *c, IID **i)
{
    *c = 2;
    *i = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_IAsymmetricKeyAlgorithmProvider;
    (*i)[1] = IID_IAsymmetricKeyAlgorithmProvider2;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE asym_provider_GetRuntimeClassName(IAsymmetricKeyAlgorithmProvider *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricKeyAlgorithmProvider, n);
}

static HRESULT STDMETHODCALLTYPE asym_provider_GetTrustLevel(IAsymmetricKeyAlgorithmProvider *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE asym_provider_get_AlgorithmName(IAsymmetricKeyAlgorithmProvider *iface, HSTRING *value)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider(iface);
    return create_hstring_const(impl->desc->winrt_name, value);
}

static struct crypto_key *alloc_asym_key(const struct asym_alg_desc *desc, const WCHAR *bcrypt_alg, BOOL has_private)
{
    struct crypto_key *key = calloc(1, sizeof(*key));
    if (!key) return NULL;
    key->ICryptographicKey_iface.lpVtbl = &crypto_key_vtbl;
    key->ref = 1;
    key->kind = CRYPTO_KEY_ASYMMETRIC;
    key->bcrypt_alg_name = bcrypt_alg;
    key->hash_alg_name = desc->hash_alg;
    key->hash_len = desc->hash_len;
    key->padding = desc->padding;
    key->is_rsa = desc->is_rsa;
    key->is_ecdsa = desc->is_ecdsa;
    key->is_dsa = desc->is_dsa;
    key->has_private = has_private;
    return key;
}

static void query_asym_key_size(struct crypto_key *key, UINT32 fallback_bits)
{
    DWORD strength = 0, cb = 0;
    if (!BCryptGetProperty(key->key, BCRYPT_KEY_STRENGTH, (PUCHAR)&strength, sizeof(strength), &cb, 0) && strength)
        key->key_size_bits = strength;
    else
        key->key_size_bits = fallback_bits;
}

static HRESULT STDMETHODCALLTYPE asym_provider_CreateKeyPair(
        IAsymmetricKeyAlgorithmProvider *iface, UINT32 key_size, ICryptographicKey **out)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider(iface);
    struct crypto_key *key;
    const WCHAR *bcrypt_alg = impl->desc->bcrypt_alg;
    NTSTATUS status;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (impl->desc->is_ecdsa)
    {
        if (impl->desc->fixed_bits && key_size != impl->desc->fixed_bits)
            return E_INVALIDARG;
        if (key_size == 256) bcrypt_alg = BCRYPT_ECDSA_P256_ALGORITHM;
        else if (key_size == 384) bcrypt_alg = BCRYPT_ECDSA_P384_ALGORITHM;
        else if (key_size == 521) bcrypt_alg = BCRYPT_ECDSA_P521_ALGORITHM;
        else return E_INVALIDARG;
    }

    if (!(key = alloc_asym_key(impl->desc, bcrypt_alg, TRUE)))
        return E_OUTOFMEMORY;

    status = BCryptOpenAlgorithmProvider(&key->alg, bcrypt_alg, NULL, 0);
    if (status) goto fail;

    status = BCryptGenerateKeyPair(key->alg, &key->key, key_size, 0);
    if (status) goto fail;

    status = BCryptFinalizeKeyPair(key->key, 0);
    if (status) goto fail;

    query_asym_key_size(key, key_size);
    *out = &key->ICryptographicKey_iface;
    return S_OK;

fail:
    crypto_key_Release(&key->ICryptographicKey_iface);
    return hr_from_ntstatus(status);
}

static HRESULT import_rsa_capi_private_blob(struct crypto_key *key, const BYTE *capi, ULONG capi_len)
{
    const BLOBHEADER *bh;
    const RSAPUBKEY *rpk;
    ULONG mod_len, half_len, exp_len, bcrypt_len;
    const BYTE *p_mod, *p_p1, *p_p2;
    BYTE exp_bytes[4], *bcrypt_blob, *dst;
    BCRYPT_RSAKEY_BLOB *hdr;
    NTSTATUS status;

    if (capi_len < sizeof(BLOBHEADER) + sizeof(RSAPUBKEY))
        return E_INVALIDARG;
    bh = (const BLOBHEADER *)capi;
    rpk = (const RSAPUBKEY *)(capi + sizeof(BLOBHEADER));
    if (bh->bType != PRIVATEKEYBLOB || rpk->magic != 0x32415352)
        return E_INVALIDARG;

    mod_len = rpk->bitlen / 8;
    half_len = mod_len / 2;
    if (capi_len < sizeof(BLOBHEADER) + sizeof(RSAPUBKEY) + mod_len + 2 * half_len)
        return E_INVALIDARG;

    p_mod = capi + sizeof(BLOBHEADER) + sizeof(RSAPUBKEY);
    p_p1  = p_mod + mod_len;
    p_p2  = p_p1 + half_len;

    exp_len = 0;
    if (rpk->pubexp >> 24) exp_bytes[exp_len++] = (BYTE)(rpk->pubexp >> 24);
    if (rpk->pubexp >> 16) exp_bytes[exp_len++] = (BYTE)(rpk->pubexp >> 16);
    if (rpk->pubexp >> 8)  exp_bytes[exp_len++] = (BYTE)(rpk->pubexp >> 8);
    exp_bytes[exp_len++] = (BYTE)(rpk->pubexp & 0xff);

    bcrypt_len = sizeof(*hdr) + exp_len + mod_len + 2 * half_len;
    if (!(bcrypt_blob = calloc(1, bcrypt_len)))
        return E_OUTOFMEMORY;

    hdr = (BCRYPT_RSAKEY_BLOB *)bcrypt_blob;
    hdr->Magic = BCRYPT_RSAPRIVATE_MAGIC;
    hdr->BitLength = rpk->bitlen;
    hdr->cbPublicExp = exp_len;
    hdr->cbModulus = mod_len;
    hdr->cbPrime1 = half_len;
    hdr->cbPrime2 = half_len;

    dst = bcrypt_blob + sizeof(*hdr);
    memcpy(dst, exp_bytes, exp_len);         dst += exp_len;
    reverse_bytes(dst, p_mod, mod_len);      dst += mod_len;
    reverse_bytes(dst, p_p1, half_len);      dst += half_len;
    reverse_bytes(dst, p_p2, half_len);

    status = BCryptImportKeyPair(key->alg, NULL, BCRYPT_RSAPRIVATE_BLOB, &key->key, bcrypt_blob, bcrypt_len, 0);
    SecureZeroMemory(bcrypt_blob, bcrypt_len);
    free(bcrypt_blob);
    if (status) return hr_from_ntstatus(status);
    query_asym_key_size(key, rpk->bitlen);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE asym_provider_ImportKeyPairWithBlobType(
        IAsymmetricKeyAlgorithmProvider *iface, IBuffer *key_blob,
        CryptographicPrivateKeyBlobType blob_type, ICryptographicKey **out)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider(iface);
    struct crypto_key *key;
    const BYTE *bytes;
    UINT32 len;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(key_blob, &bytes, &len)) || !len)
        return FAILED(hr) ? hr : E_INVALIDARG;

    if (!(key = alloc_asym_key(impl->desc, impl->desc->bcrypt_alg, TRUE)))
        return E_OUTOFMEMORY;

    if (blob_type == CryptographicPrivateKeyBlobType_BCryptPrivateKey && impl->desc->is_ecdsa && len >= sizeof(BCRYPT_ECCKEY_BLOB))
    {
        const BCRYPT_ECCKEY_BLOB *ehdr = (const BCRYPT_ECCKEY_BLOB *)bytes;
        if (ehdr->dwMagic == BCRYPT_ECDSA_PRIVATE_P256_MAGIC) key->bcrypt_alg_name = BCRYPT_ECDSA_P256_ALGORITHM;
        else if (ehdr->dwMagic == BCRYPT_ECDSA_PRIVATE_P384_MAGIC) key->bcrypt_alg_name = BCRYPT_ECDSA_P384_ALGORITHM;
        else if (ehdr->dwMagic == BCRYPT_ECDSA_PRIVATE_P521_MAGIC) key->bcrypt_alg_name = BCRYPT_ECDSA_P521_ALGORITHM;
    }

    status = BCryptOpenAlgorithmProvider(&key->alg, key->bcrypt_alg_name, NULL, 0);
    if (status)
    {
        hr = hr_from_ntstatus(status);
        goto fail;
    }

    switch (blob_type)
    {
    case CryptographicPrivateKeyBlobType_BCryptPrivateKey:
    {
        const WCHAR *btype = impl->desc->is_rsa ? BCRYPT_RSAPRIVATE_BLOB :
                             impl->desc->is_ecdsa ? BCRYPT_ECCPRIVATE_BLOB : BCRYPT_DSA_PRIVATE_BLOB;
        status = BCryptImportKeyPair(key->alg, NULL, btype, &key->key, (PUCHAR)bytes, len, 0);
        if (status && impl->desc->is_rsa)
            status = BCryptImportKeyPair(key->alg, NULL, BCRYPT_RSAFULLPRIVATE_BLOB, &key->key, (PUCHAR)bytes, len, 0);
        if (status) { hr = hr_from_ntstatus(status); goto fail; }
        query_asym_key_size(key, impl->desc->fixed_bits);
        break;
    }
    case CryptographicPrivateKeyBlobType_BCryptEccFullPrivateKey:
        if (!impl->desc->is_ecdsa) { hr = E_INVALIDARG; goto fail; }
        status = BCryptImportKeyPair(key->alg, NULL, BCRYPT_ECCFULLPRIVATE_BLOB, &key->key, (PUCHAR)bytes, len, 0);
        if (status) { hr = hr_from_ntstatus(status); goto fail; }
        query_asym_key_size(key, impl->desc->fixed_bits);
        break;

    case CryptographicPrivateKeyBlobType_Capi1PrivateKey:
        if (!impl->desc->is_rsa) { hr = E_INVALIDARG; goto fail; }
        if (FAILED(hr = import_rsa_capi_private_blob(key, bytes, len))) goto fail;
        break;

    case CryptographicPrivateKeyBlobType_Pkcs1RsaPrivateKey:
    {
        BYTE *capi = NULL;
        DWORD capi_len = 0;
        if (!impl->desc->is_rsa) { hr = E_INVALIDARG; goto fail; }
        if (!CryptDecodeObjectEx(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, PKCS_RSA_PRIVATE_KEY,
                                 bytes, len, CRYPT_DECODE_ALLOC_FLAG, NULL, &capi, &capi_len))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            goto fail;
        }
        hr = import_rsa_capi_private_blob(key, capi, capi_len);
        LocalFree(capi);
        if (FAILED(hr)) goto fail;
        break;
    }

    case CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo:
    {
        CRYPT_PRIVATE_KEY_INFO *pki = NULL;
        DWORD pki_len = 0;
        if (!CryptDecodeObjectEx(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, PKCS_PRIVATE_KEY_INFO,
                                 bytes, len, CRYPT_DECODE_ALLOC_FLAG, NULL, &pki, &pki_len))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            goto fail;
        }
        if (impl->desc->is_rsa && !strcmp(pki->Algorithm.pszObjId, szOID_RSA_RSA))
        {
            BYTE *capi = NULL;
            DWORD capi_len = 0;
            if (!CryptDecodeObjectEx(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, PKCS_RSA_PRIVATE_KEY,
                                     pki->PrivateKey.pbData, pki->PrivateKey.cbData,
                                     CRYPT_DECODE_ALLOC_FLAG, NULL, &capi, &capi_len))
            {
                hr = HRESULT_FROM_WIN32(GetLastError());
                LocalFree(pki);
                goto fail;
            }
            hr = import_rsa_capi_private_blob(key, capi, capi_len);
            LocalFree(capi);
            LocalFree(pki);
            if (FAILED(hr)) goto fail;
        }
        else
        {
            LocalFree(pki);
            hr = E_NOTIMPL;
            goto fail;
        }
        break;
    }

    default:
        hr = E_INVALIDARG;
        goto fail;
    }

    *out = &key->ICryptographicKey_iface;
    return S_OK;

fail:
    crypto_key_Release(&key->ICryptographicKey_iface);
    return hr;
}

static HRESULT STDMETHODCALLTYPE asym_provider_ImportDefaultPrivateKeyBlob(
        IAsymmetricKeyAlgorithmProvider *iface, IBuffer *key_blob, ICryptographicKey **out)
{
    return asym_provider_ImportKeyPairWithBlobType(iface, key_blob, CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo, out);
}

static HRESULT STDMETHODCALLTYPE asym_provider_ImportPublicKeyWithBlobType(
        IAsymmetricKeyAlgorithmProvider *iface, IBuffer *key_blob,
        CryptographicPublicKeyBlobType blob_type, ICryptographicKey **out)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider(iface);
    struct crypto_key *key;
    const BYTE *bytes;
    UINT32 len;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(key_blob, &bytes, &len)) || !len)
        return FAILED(hr) ? hr : E_INVALIDARG;

    if (!(key = alloc_asym_key(impl->desc, impl->desc->bcrypt_alg, FALSE)))
        return E_OUTOFMEMORY;

    if (blob_type == CryptographicPublicKeyBlobType_BCryptPublicKey && impl->desc->is_ecdsa && len >= sizeof(BCRYPT_ECCKEY_BLOB))
    {
        const BCRYPT_ECCKEY_BLOB *ehdr = (const BCRYPT_ECCKEY_BLOB *)bytes;
        if (ehdr->dwMagic == BCRYPT_ECDSA_PUBLIC_P256_MAGIC) key->bcrypt_alg_name = BCRYPT_ECDSA_P256_ALGORITHM;
        else if (ehdr->dwMagic == BCRYPT_ECDSA_PUBLIC_P384_MAGIC) key->bcrypt_alg_name = BCRYPT_ECDSA_P384_ALGORITHM;
        else if (ehdr->dwMagic == BCRYPT_ECDSA_PUBLIC_P521_MAGIC) key->bcrypt_alg_name = BCRYPT_ECDSA_P521_ALGORITHM;
    }

    switch (blob_type)
    {
    case CryptographicPublicKeyBlobType_BCryptPublicKey:
    {
        const WCHAR *btype = impl->desc->is_rsa ? BCRYPT_RSAPUBLIC_BLOB :
                             impl->desc->is_ecdsa ? BCRYPT_ECCPUBLIC_BLOB : BCRYPT_DSA_PUBLIC_BLOB;
        status = BCryptOpenAlgorithmProvider(&key->alg, key->bcrypt_alg_name, NULL, 0);
        if (status) { hr = hr_from_ntstatus(status); goto fail; }
        status = BCryptImportKeyPair(key->alg, NULL, btype, &key->key, (PUCHAR)bytes, len, 0);
        if (status) { hr = hr_from_ntstatus(status); goto fail; }
        query_asym_key_size(key, impl->desc->fixed_bits);
        break;
    }
    case CryptographicPublicKeyBlobType_BCryptEccFullPublicKey:
        if (!impl->desc->is_ecdsa) { hr = E_INVALIDARG; goto fail; }
        status = BCryptOpenAlgorithmProvider(&key->alg, key->bcrypt_alg_name, NULL, 0);
        if (status) { hr = hr_from_ntstatus(status); goto fail; }
        status = BCryptImportKeyPair(key->alg, NULL, BCRYPT_ECCFULLPUBLIC_BLOB, &key->key, (PUCHAR)bytes, len, 0);
        if (status) { hr = hr_from_ntstatus(status); goto fail; }
        query_asym_key_size(key, impl->desc->fixed_bits);
        break;

    case CryptographicPublicKeyBlobType_Pkcs1RsaPublicKey:
    {
        BYTE *rsa_blob = NULL;
        DWORD rsa_len = 0;
        if (!impl->desc->is_rsa) { hr = E_INVALIDARG; goto fail; }
        if (FAILED(hr = decode_pkcs1_der_to_bcrypt_rsa_public(bytes, len, &rsa_blob, &rsa_len)))
            goto fail;
        status = BCryptOpenAlgorithmProvider(&key->alg, BCRYPT_RSA_ALGORITHM, NULL, 0);
        if (!status)
            status = BCryptImportKeyPair(key->alg, NULL, BCRYPT_RSAPUBLIC_BLOB, &key->key, rsa_blob, rsa_len, 0);
        free(rsa_blob);
        if (status) { hr = hr_from_ntstatus(status); goto fail; }
        query_asym_key_size(key, 0);
        break;
    }

    case CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo:
    {
        CERT_PUBLIC_KEY_INFO *spki = NULL;
        DWORD spki_len = 0;
        if (!CryptDecodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, bytes, len,
                                 CRYPT_DECODE_ALLOC_FLAG, NULL, &spki, &spki_len))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            goto fail;
        }

        if (impl->desc->is_rsa && !strcmp(spki->Algorithm.pszObjId, szOID_RSA_RSA))
        {
            BYTE *rsa_blob = NULL;
            DWORD rsa_len = 0;
            hr = decode_pkcs1_der_to_bcrypt_rsa_public(spki->PublicKey.pbData, spki->PublicKey.cbData,
                                                       &rsa_blob, &rsa_len);
            LocalFree(spki);
            if (FAILED(hr)) goto fail;
            status = BCryptOpenAlgorithmProvider(&key->alg, BCRYPT_RSA_ALGORITHM, NULL, 0);
            if (!status)
                status = BCryptImportKeyPair(key->alg, NULL, BCRYPT_RSAPUBLIC_BLOB, &key->key, rsa_blob, rsa_len, 0);
            free(rsa_blob);
            if (status) { hr = hr_from_ntstatus(status); goto fail; }
            query_asym_key_size(key, 0);
        }
        else if (impl->desc->is_ecdsa && !strcmp(spki->Algorithm.pszObjId, szOID_ECC_PUBLIC_KEY))
        {
            DWORD pk_len = spki->PublicKey.cbData;
            const BYTE *pk = spki->PublicKey.pbData;
            ULONG coord_len, magic, bits, blob_len;
            BYTE *ecc_blob;
            BCRYPT_ECCKEY_BLOB *ehdr;

            if (pk_len < 3 || pk[0] != 0x04 || ((pk_len - 1) & 1))
            {
                LocalFree(spki);
                hr = E_INVALIDARG;
                goto fail;
            }
            coord_len = (pk_len - 1) / 2;
            if (coord_len == 32)
            {
                magic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
                key->bcrypt_alg_name = BCRYPT_ECDSA_P256_ALGORITHM;
                bits = 256;
            }
            else if (coord_len == 48)
            {
                magic = BCRYPT_ECDSA_PUBLIC_P384_MAGIC;
                key->bcrypt_alg_name = BCRYPT_ECDSA_P384_ALGORITHM;
                bits = 384;
            }
            else if (coord_len == 66)
            {
                magic = BCRYPT_ECDSA_PUBLIC_P521_MAGIC;
                key->bcrypt_alg_name = BCRYPT_ECDSA_P521_ALGORITHM;
                bits = 521;
            }
            else
            {
                LocalFree(spki);
                hr = E_NOTIMPL;
                goto fail;
            }

            blob_len = sizeof(*ehdr) + 2 * coord_len;
            if (!(ecc_blob = malloc(blob_len)))
            {
                LocalFree(spki);
                hr = E_OUTOFMEMORY;
                goto fail;
            }
            ehdr = (BCRYPT_ECCKEY_BLOB *)ecc_blob;
            ehdr->dwMagic = magic;
            ehdr->cbKey = coord_len;
            memcpy(ecc_blob + sizeof(*ehdr), pk + 1, 2 * coord_len);
            LocalFree(spki);

            status = BCryptOpenAlgorithmProvider(&key->alg, key->bcrypt_alg_name, NULL, 0);
            if (!status)
                status = BCryptImportKeyPair(key->alg, NULL, BCRYPT_ECCPUBLIC_BLOB, &key->key, ecc_blob, blob_len, 0);
            free(ecc_blob);
            if (status) { hr = hr_from_ntstatus(status); goto fail; }
            query_asym_key_size(key, bits);
        }
        else
        {
            LocalFree(spki);
            hr = E_INVALIDARG;
            goto fail;
        }
        break;
    }

    default:
        hr = E_INVALIDARG;
        goto fail;
    }

    *out = &key->ICryptographicKey_iface;
    return S_OK;

fail:
    crypto_key_Release(&key->ICryptographicKey_iface);
    return hr;
}

static HRESULT STDMETHODCALLTYPE asym_provider_ImportDefaultPublicKeyBlob(
        IAsymmetricKeyAlgorithmProvider *iface, IBuffer *key_blob, ICryptographicKey **out)
{
    return asym_provider_ImportPublicKeyWithBlobType(iface, key_blob, CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo, out);
}

static const struct IAsymmetricKeyAlgorithmProviderVtbl asym_provider_vtbl =
{
    asym_provider_QueryInterface,
    asym_provider_AddRef,
    asym_provider_Release,
    asym_provider_GetIids,
    asym_provider_GetRuntimeClassName,
    asym_provider_GetTrustLevel,
    asym_provider_get_AlgorithmName,
    asym_provider_CreateKeyPair,
    asym_provider_ImportDefaultPrivateKeyBlob,
    asym_provider_ImportKeyPairWithBlobType,
    asym_provider_ImportDefaultPublicKeyBlob,
    asym_provider_ImportPublicKeyWithBlobType,
};

DEFINE_IINSPECTABLE(asym_provider2, IAsymmetricKeyAlgorithmProvider2, struct asym_provider, IAsymmetricKeyAlgorithmProvider_iface)

static HRESULT STDMETHODCALLTYPE asym_provider2_CreateKeyPairWithCurveName(
        IAsymmetricKeyAlgorithmProvider2 *iface, HSTRING curve_name, ICryptographicKey **key)
{
    struct asym_provider *impl = impl_from_IAsymmetricKeyAlgorithmProvider2(iface);
    const WCHAR *name = WindowsGetStringRawBuffer(curve_name, NULL);

    if (!impl->desc->is_ecdsa) return E_INVALIDARG;
    if (!_wcsicmp(name, L"nistP256") || !_wcsicmp(name, L"secP256r1") || !_wcsicmp(name, L"x962P256v1"))
        return asym_provider_CreateKeyPair(&impl->IAsymmetricKeyAlgorithmProvider_iface, 256, key);
    if (!_wcsicmp(name, L"nistP384") || !_wcsicmp(name, L"secP384r1"))
        return asym_provider_CreateKeyPair(&impl->IAsymmetricKeyAlgorithmProvider_iface, 384, key);
    if (!_wcsicmp(name, L"nistP521") || !_wcsicmp(name, L"secP521r1"))
        return asym_provider_CreateKeyPair(&impl->IAsymmetricKeyAlgorithmProvider_iface, 521, key);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE asym_provider2_CreateKeyPairWithCurveParameters(
        IAsymmetricKeyAlgorithmProvider2 *iface, UINT32 parameters_size, BYTE *parameters, ICryptographicKey **key)
{
    FIXME("parameters_size %u stub!\n", parameters_size);
    return E_NOTIMPL;
}

static const struct IAsymmetricKeyAlgorithmProvider2Vtbl asym_provider2_vtbl =
{
    asym_provider2_QueryInterface,
    asym_provider2_AddRef,
    asym_provider2_Release,
    asym_provider2_GetIids,
    asym_provider2_GetRuntimeClassName,
    asym_provider2_GetTrustLevel,
    asym_provider2_CreateKeyPairWithCurveName,
    asym_provider2_CreateKeyPairWithCurveParameters,
};

static HRESULT STDMETHODCALLTYPE asym_provider_statics_OpenAlgorithm(
        IAsymmetricKeyAlgorithmProviderStatics *iface, HSTRING algorithm, IAsymmetricKeyAlgorithmProvider **provider)
{
    const WCHAR *name = WindowsGetStringRawBuffer(algorithm, NULL);
    struct asym_provider *impl;
    size_t i;

    if (!provider) return E_INVALIDARG;
    *provider = NULL;

    for (i = 0; i < ARRAY_SIZE(asym_alg_table); ++i)
    {
        if (!_wcsicmp(name, asym_alg_table[i].winrt_name))
        {
            if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
            impl->IAsymmetricKeyAlgorithmProvider_iface.lpVtbl = &asym_provider_vtbl;
            impl->IAsymmetricKeyAlgorithmProvider2_iface.lpVtbl = &asym_provider2_vtbl;
            impl->ref = 1;
            impl->desc = &asym_alg_table[i];
            *provider = &impl->IAsymmetricKeyAlgorithmProvider_iface;
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

static const struct IAsymmetricKeyAlgorithmProviderStaticsVtbl asym_provider_statics_vtbl;
DEFINE_STATIC_FACTORY(asym_provider, IAsymmetricKeyAlgorithmProviderStatics, IID_IAsymmetricKeyAlgorithmProviderStatics, asym_provider_statics_vtbl)
DEFINE_IINSPECTABLE(asym_provider_statics, IAsymmetricKeyAlgorithmProviderStatics, struct asym_provider_factory, IActivationFactory_iface)

static const struct IAsymmetricKeyAlgorithmProviderStaticsVtbl asym_provider_statics_vtbl =
{
    asym_provider_statics_QueryInterface,
    asym_provider_statics_AddRef,
    asym_provider_statics_Release,
    asym_provider_statics_GetIids,
    asym_provider_statics_GetRuntimeClassName,
    asym_provider_statics_GetTrustLevel,
    asym_provider_statics_OpenAlgorithm,
};

IActivationFactory *asymmetric_key_provider_factory = &asym_provider_factory_inst.IActivationFactory_iface;

/* =========================================================================
 * 7. KeyDerivationAlgorithmNames, Provider & Parameters
 * ========================================================================= */

static HRESULT STDMETHODCALLTYPE kdf_names_get_Pbkdf2Md5(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"PBKDF2_MD5", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Pbkdf2Sha1(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"PBKDF2_SHA1", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Pbkdf2Sha256(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"PBKDF2_SHA256", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Pbkdf2Sha384(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"PBKDF2_SHA384", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Pbkdf2Sha512(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"PBKDF2_SHA512", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp800108Md5(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_108_CTR_HMAC_MD5", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp800108Sha1(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_108_CTR_HMAC_SHA1", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp800108Sha256(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_108_CTR_HMAC_SHA256", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp800108Sha384(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_108_CTR_HMAC_SHA384", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp800108Sha512(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_108_CTR_HMAC_SHA512", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp80056aMd5(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_56A_CONCAT_MD5", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp80056aSha1(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_56A_CONCAT_SHA1", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp80056aSha256(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_56A_CONCAT_SHA256", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp80056aSha384(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_56A_CONCAT_SHA384", v); }
static HRESULT STDMETHODCALLTYPE kdf_names_get_Sp80056aSha512(IKeyDerivationAlgorithmNamesStatics *i, HSTRING *v) { return create_hstring_const(L"SP800_56A_CONCAT_SHA512", v); }

static HRESULT STDMETHODCALLTYPE kdf_names2_get_CapiMd5(IKeyDerivationAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"CAPI_KDF_MD5", v); }
static HRESULT STDMETHODCALLTYPE kdf_names2_get_CapiSha1(IKeyDerivationAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"CAPI_KDF_SHA1", v); }
static HRESULT STDMETHODCALLTYPE kdf_names2_get_CapiSha256(IKeyDerivationAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"CAPI_KDF_SHA256", v); }
static HRESULT STDMETHODCALLTYPE kdf_names2_get_CapiSha384(IKeyDerivationAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"CAPI_KDF_SHA384", v); }
static HRESULT STDMETHODCALLTYPE kdf_names2_get_CapiSha512(IKeyDerivationAlgorithmNamesStatics2 *i, HSTRING *v) { return create_hstring_const(L"CAPI_KDF_SHA512", v); }

static const struct IKeyDerivationAlgorithmNamesStaticsVtbl kdf_names_statics_vtbl;
static const struct IKeyDerivationAlgorithmNamesStatics2Vtbl kdf_names_statics2_vtbl;
DEFINE_STATIC_FACTORY2(kdf_names,
    IKeyDerivationAlgorithmNamesStatics, IID_IKeyDerivationAlgorithmNamesStatics, kdf_names_statics_vtbl,
    IKeyDerivationAlgorithmNamesStatics2, IID_IKeyDerivationAlgorithmNamesStatics2, kdf_names_statics2_vtbl)
DEFINE_IINSPECTABLE(kdf_names_statics, IKeyDerivationAlgorithmNamesStatics, struct kdf_names_factory, IActivationFactory_iface)
DEFINE_IINSPECTABLE(kdf_names_statics2, IKeyDerivationAlgorithmNamesStatics2, struct kdf_names_factory, IActivationFactory_iface)

static const struct IKeyDerivationAlgorithmNamesStaticsVtbl kdf_names_statics_vtbl =
{
    kdf_names_statics_QueryInterface, kdf_names_statics_AddRef, kdf_names_statics_Release,
    kdf_names_statics_GetIids, kdf_names_statics_GetRuntimeClassName, kdf_names_statics_GetTrustLevel,
    kdf_names_get_Pbkdf2Md5, kdf_names_get_Pbkdf2Sha1, kdf_names_get_Pbkdf2Sha256,
    kdf_names_get_Pbkdf2Sha384, kdf_names_get_Pbkdf2Sha512,
    kdf_names_get_Sp800108Md5, kdf_names_get_Sp800108Sha1, kdf_names_get_Sp800108Sha256,
    kdf_names_get_Sp800108Sha384, kdf_names_get_Sp800108Sha512,
    kdf_names_get_Sp80056aMd5, kdf_names_get_Sp80056aSha1, kdf_names_get_Sp80056aSha256,
    kdf_names_get_Sp80056aSha384, kdf_names_get_Sp80056aSha512,
};

static const struct IKeyDerivationAlgorithmNamesStatics2Vtbl kdf_names_statics2_vtbl =
{
    kdf_names_statics2_QueryInterface, kdf_names_statics2_AddRef, kdf_names_statics2_Release,
    kdf_names_statics2_GetIids, kdf_names_statics2_GetRuntimeClassName, kdf_names_statics2_GetTrustLevel,
    kdf_names2_get_CapiMd5, kdf_names2_get_CapiSha1, kdf_names2_get_CapiSha256,
    kdf_names2_get_CapiSha384, kdf_names2_get_CapiSha512,
};

IActivationFactory *kdf_algorithm_names_factory = &kdf_names_factory_inst.IActivationFactory_iface;

struct kdf_alg_desc
{
    const WCHAR *winrt_name;
    const WCHAR *hash_alg;
    UINT32 hash_len;
    enum kdf_mode mode;
};

static const struct kdf_alg_desc kdf_alg_table[] =
{
    { L"PBKDF2_MD5",               BCRYPT_MD5_ALGORITHM,    16, KDF_PBKDF2 },
    { L"PBKDF2_SHA1",              BCRYPT_SHA1_ALGORITHM,   20, KDF_PBKDF2 },
    { L"PBKDF2_SHA256",            BCRYPT_SHA256_ALGORITHM, 32, KDF_PBKDF2 },
    { L"PBKDF2_SHA384",            BCRYPT_SHA384_ALGORITHM, 48, KDF_PBKDF2 },
    { L"PBKDF2_SHA512",            BCRYPT_SHA512_ALGORITHM, 64, KDF_PBKDF2 },
    { L"SP800_108_CTR_HMAC_MD5",   BCRYPT_MD5_ALGORITHM,    16, KDF_SP800108_HMAC },
    { L"SP800_108_CTR_HMAC_SHA1",  BCRYPT_SHA1_ALGORITHM,   20, KDF_SP800108_HMAC },
    { L"SP800_108_CTR_HMAC_SHA256",BCRYPT_SHA256_ALGORITHM, 32, KDF_SP800108_HMAC },
    { L"SP800_108_CTR_HMAC_SHA384",BCRYPT_SHA384_ALGORITHM, 48, KDF_SP800108_HMAC },
    { L"SP800_108_CTR_HMAC_SHA512",BCRYPT_SHA512_ALGORITHM, 64, KDF_SP800108_HMAC },
    { L"SP800_56A_CONCAT_MD5",     BCRYPT_MD5_ALGORITHM,    16, KDF_SP80056A_CONCAT },
    { L"SP800_56A_CONCAT_SHA1",    BCRYPT_SHA1_ALGORITHM,   20, KDF_SP80056A_CONCAT },
    { L"SP800_56A_CONCAT_SHA256",  BCRYPT_SHA256_ALGORITHM, 32, KDF_SP80056A_CONCAT },
    { L"SP800_56A_CONCAT_SHA384",  BCRYPT_SHA384_ALGORITHM, 48, KDF_SP80056A_CONCAT },
    { L"SP800_56A_CONCAT_SHA512",  BCRYPT_SHA512_ALGORITHM, 64, KDF_SP80056A_CONCAT },
    { L"CAPI_KDF_MD5",             BCRYPT_MD5_ALGORITHM,    16, KDF_CAPI1 },
    { L"CAPI_KDF_SHA1",            BCRYPT_SHA1_ALGORITHM,   20, KDF_CAPI1 },
    { L"CAPI_KDF_SHA256",          BCRYPT_SHA256_ALGORITHM, 32, KDF_CAPI1 },
    { L"CAPI_KDF_SHA384",          BCRYPT_SHA384_ALGORITHM, 48, KDF_CAPI1 },
    { L"CAPI_KDF_SHA512",          BCRYPT_SHA512_ALGORITHM, 64, KDF_CAPI1 },
};

struct kdf_provider
{
    IKeyDerivationAlgorithmProvider IKeyDerivationAlgorithmProvider_iface;
    LONG ref;
    const struct kdf_alg_desc *desc;
};

static inline struct kdf_provider *impl_from_IKeyDerivationAlgorithmProvider(IKeyDerivationAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct kdf_provider, IKeyDerivationAlgorithmProvider_iface);
}

static HRESULT STDMETHODCALLTYPE kdf_provider_QueryInterface(IKeyDerivationAlgorithmProvider *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IKeyDerivationAlgorithmProvider))
    {
        IKeyDerivationAlgorithmProvider_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE kdf_provider_AddRef(IKeyDerivationAlgorithmProvider *iface)
{
    struct kdf_provider *impl = impl_from_IKeyDerivationAlgorithmProvider(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE kdf_provider_Release(IKeyDerivationAlgorithmProvider *iface)
{
    struct kdf_provider *impl = impl_from_IKeyDerivationAlgorithmProvider(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT STDMETHODCALLTYPE kdf_provider_GetIids(IKeyDerivationAlgorithmProvider *iface, ULONG *c, IID **i)
{
    *c = 1;
    *i = CoTaskMemAlloc(sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_IKeyDerivationAlgorithmProvider;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_provider_GetRuntimeClassName(IKeyDerivationAlgorithmProvider *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationAlgorithmProvider, n);
}

static HRESULT STDMETHODCALLTYPE kdf_provider_GetTrustLevel(IKeyDerivationAlgorithmProvider *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_provider_get_AlgorithmName(IKeyDerivationAlgorithmProvider *iface, HSTRING *v)
{
    struct kdf_provider *impl = impl_from_IKeyDerivationAlgorithmProvider(iface);
    return create_hstring_const(impl->desc->winrt_name, v);
}

static HRESULT STDMETHODCALLTYPE kdf_provider_CreateKey(
        IKeyDerivationAlgorithmProvider *iface, IBuffer *key_material, ICryptographicKey **out)
{
    struct kdf_provider *impl = impl_from_IKeyDerivationAlgorithmProvider(iface);
    struct crypto_key *key;
    const BYTE *bytes;
    UINT32 len;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(key_material, &bytes, &len)))
        return hr;

    if (!(key = calloc(1, sizeof(*key))))
        return E_OUTOFMEMORY;
    key->ICryptographicKey_iface.lpVtbl = &crypto_key_vtbl;
    key->ref = 1;
    key->kind = CRYPTO_KEY_KDF;
    key->key_size_bits = len * 8;
    key->hash_alg_name = impl->desc->hash_alg;
    key->hash_len = impl->desc->hash_len;
    key->kdf_mode = impl->desc->mode;
    if (len)
    {
        if (!(key->secret = malloc(len)))
        {
            free(key);
            return E_OUTOFMEMORY;
        }
        memcpy(key->secret, bytes, len);
        key->secret_len = len;
    }

    *out = &key->ICryptographicKey_iface;
    return S_OK;
}

static const struct IKeyDerivationAlgorithmProviderVtbl kdf_provider_vtbl =
{
    kdf_provider_QueryInterface, kdf_provider_AddRef, kdf_provider_Release,
    kdf_provider_GetIids, kdf_provider_GetRuntimeClassName, kdf_provider_GetTrustLevel,
    kdf_provider_get_AlgorithmName, kdf_provider_CreateKey,
};

static HRESULT STDMETHODCALLTYPE kdf_provider_statics_OpenAlgorithm(
        IKeyDerivationAlgorithmProviderStatics *iface, HSTRING algorithm, IKeyDerivationAlgorithmProvider **provider)
{
    const WCHAR *name = WindowsGetStringRawBuffer(algorithm, NULL);
    struct kdf_provider *impl;
    size_t i;

    if (!provider) return E_INVALIDARG;
    *provider = NULL;
    for (i = 0; i < ARRAY_SIZE(kdf_alg_table); ++i)
    {
        if (!_wcsicmp(name, kdf_alg_table[i].winrt_name))
        {
            if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
            impl->IKeyDerivationAlgorithmProvider_iface.lpVtbl = &kdf_provider_vtbl;
            impl->ref = 1;
            impl->desc = &kdf_alg_table[i];
            *provider = &impl->IKeyDerivationAlgorithmProvider_iface;
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

static const struct IKeyDerivationAlgorithmProviderStaticsVtbl kdf_provider_statics_vtbl;
DEFINE_STATIC_FACTORY(kdf_provider, IKeyDerivationAlgorithmProviderStatics, IID_IKeyDerivationAlgorithmProviderStatics, kdf_provider_statics_vtbl)
DEFINE_IINSPECTABLE(kdf_provider_statics, IKeyDerivationAlgorithmProviderStatics, struct kdf_provider_factory, IActivationFactory_iface)

static const struct IKeyDerivationAlgorithmProviderStaticsVtbl kdf_provider_statics_vtbl =
{
    kdf_provider_statics_QueryInterface, kdf_provider_statics_AddRef, kdf_provider_statics_Release,
    kdf_provider_statics_GetIids, kdf_provider_statics_GetRuntimeClassName, kdf_provider_statics_GetTrustLevel,
    kdf_provider_statics_OpenAlgorithm,
};

IActivationFactory *kdf_algorithm_provider_factory = &kdf_provider_factory_inst.IActivationFactory_iface;

struct kdf_params
{
    IKeyDerivationParameters IKeyDerivationParameters_iface;
    IKeyDerivationParameters2 IKeyDerivationParameters2_iface;
    LONG ref;
    IBuffer *generic_binary;
    UINT32 iteration_count;
    Capi1KdfTargetAlgorithm capi1_target;
    IBuffer *label;
    IBuffer *context;
};

static inline struct kdf_params *impl_from_IKeyDerivationParameters(IKeyDerivationParameters *iface)
{
    return CONTAINING_RECORD(iface, struct kdf_params, IKeyDerivationParameters_iface);
}

static HRESULT STDMETHODCALLTYPE kdf_params_QueryInterface(IKeyDerivationParameters *iface, REFIID iid, void **out)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters(iface);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IKeyDerivationParameters))
    {
        IKeyDerivationParameters_AddRef(iface);
        *out = &impl->IKeyDerivationParameters_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IKeyDerivationParameters2))
    {
        IKeyDerivationParameters_AddRef(iface);
        *out = &impl->IKeyDerivationParameters2_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE kdf_params_AddRef(IKeyDerivationParameters *iface)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE kdf_params_Release(IKeyDerivationParameters *iface)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->generic_binary) IBuffer_Release(impl->generic_binary);
        if (impl->label) IBuffer_Release(impl->label);
        if (impl->context) IBuffer_Release(impl->context);
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE kdf_params_GetIids(IKeyDerivationParameters *iface, ULONG *c, IID **i)
{
    *c = 2;
    *i = CoTaskMemAlloc(2 * sizeof(IID));
    if (!*i) return E_OUTOFMEMORY;
    (*i)[0] = IID_IKeyDerivationParameters;
    (*i)[1] = IID_IKeyDerivationParameters2;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params_GetRuntimeClassName(IKeyDerivationParameters *iface, HSTRING *n)
{
    return create_hstring_const(RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationParameters, n);
}

static HRESULT STDMETHODCALLTYPE kdf_params_GetTrustLevel(IKeyDerivationParameters *iface, TrustLevel *t)
{
    *t = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params_get_KdfGenericBinary(IKeyDerivationParameters *iface, IBuffer **value)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->generic_binary;
    if (*value) IBuffer_AddRef(*value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params_put_KdfGenericBinary(IKeyDerivationParameters *iface, IBuffer *value)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters(iface);
    if (impl->generic_binary) IBuffer_Release(impl->generic_binary);
    impl->generic_binary = value;
    if (value) IBuffer_AddRef(value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params_get_IterationCount(IKeyDerivationParameters *iface, UINT32 *value)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->iteration_count;
    return S_OK;
}

static const struct IKeyDerivationParametersVtbl kdf_params_vtbl =
{
    kdf_params_QueryInterface, kdf_params_AddRef, kdf_params_Release,
    kdf_params_GetIids, kdf_params_GetRuntimeClassName, kdf_params_GetTrustLevel,
    kdf_params_get_KdfGenericBinary, kdf_params_put_KdfGenericBinary, kdf_params_get_IterationCount,
};

DEFINE_IINSPECTABLE(kdf_params2, IKeyDerivationParameters2, struct kdf_params, IKeyDerivationParameters_iface)

static HRESULT STDMETHODCALLTYPE kdf_params2_get_Capi1KdfTargetAlgorithm(
        IKeyDerivationParameters2 *iface, Capi1KdfTargetAlgorithm *value)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters2(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->capi1_target;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params2_put_Capi1KdfTargetAlgorithm(
        IKeyDerivationParameters2 *iface, Capi1KdfTargetAlgorithm value)
{
    struct kdf_params *impl = impl_from_IKeyDerivationParameters2(iface);
    impl->capi1_target = value;
    return S_OK;
}

static const struct IKeyDerivationParameters2Vtbl kdf_params2_vtbl =
{
    kdf_params2_QueryInterface, kdf_params2_AddRef, kdf_params2_Release,
    kdf_params2_GetIids, kdf_params2_GetRuntimeClassName, kdf_params2_GetTrustLevel,
    kdf_params2_get_Capi1KdfTargetAlgorithm, kdf_params2_put_Capi1KdfTargetAlgorithm,
};

static struct kdf_params *alloc_kdf_params(void)
{
    struct kdf_params *impl = calloc(1, sizeof(*impl));
    if (!impl) return NULL;
    impl->IKeyDerivationParameters_iface.lpVtbl = &kdf_params_vtbl;
    impl->IKeyDerivationParameters2_iface.lpVtbl = &kdf_params2_vtbl;
    impl->ref = 1;
    return impl;
}

static HRESULT STDMETHODCALLTYPE kdf_params_statics_BuildForPbkdf2(
        IKeyDerivationParametersStatics *iface, IBuffer *salt, UINT32 iteration_count,
        IKeyDerivationParameters **value)
{
    struct kdf_params *impl;
    if (!value || !iteration_count) return E_INVALIDARG;
    *value = NULL;
    if (!(impl = alloc_kdf_params())) return E_OUTOFMEMORY;
    impl->generic_binary = salt;
    if (salt) IBuffer_AddRef(salt);
    impl->iteration_count = iteration_count;
    *value = &impl->IKeyDerivationParameters_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params_statics_BuildForSP800108(
        IKeyDerivationParametersStatics *iface, IBuffer *label, IBuffer *context,
        IKeyDerivationParameters **value)
{
    struct kdf_params *impl;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!(impl = alloc_kdf_params())) return E_OUTOFMEMORY;
    impl->label = label;
    if (label) IBuffer_AddRef(label);
    impl->context = context;
    if (context) IBuffer_AddRef(context);
    *value = &impl->IKeyDerivationParameters_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params_statics_BuildForSP80056a(
        IKeyDerivationParametersStatics *iface, IBuffer *algorithm_id, IBuffer *party_u_info,
        IBuffer *party_v_info, IBuffer *supp_pub_info, IBuffer *supp_priv_info,
        IKeyDerivationParameters **value)
{
    IBuffer *parts[5];
    const BYTE *ptrs[5];
    UINT32 lens[5], total = 0, i, off = 0;
    BYTE *concat = NULL;
    struct kdf_params *impl;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    parts[0] = algorithm_id;
    parts[1] = party_u_info;
    parts[2] = party_v_info;
    parts[3] = supp_pub_info;
    parts[4] = supp_priv_info;
    for (i = 0; i < 5; ++i)
    {
        if (FAILED(hr = crypto_buffer_get_bytes(parts[i], &ptrs[i], &lens[i])))
            return hr;
        total += lens[i];
    }
    if (!(impl = alloc_kdf_params())) return E_OUTOFMEMORY;
    if (total)
    {
        if (!(concat = malloc(total)))
        {
            kdf_params_Release(&impl->IKeyDerivationParameters_iface);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < 5; ++i)
        {
            if (lens[i]) { memcpy(concat + off, ptrs[i], lens[i]); off += lens[i]; }
        }
        hr = crypto_buffer_create(total, total, concat, &impl->generic_binary);
        free(concat);
        if (FAILED(hr))
        {
            kdf_params_Release(&impl->IKeyDerivationParameters_iface);
            return hr;
        }
    }
    *value = &impl->IKeyDerivationParameters_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE kdf_params_statics2_BuildForCapi1Kdf(
        IKeyDerivationParametersStatics2 *iface, Capi1KdfTargetAlgorithm target,
        IKeyDerivationParameters **value)
{
    struct kdf_params *impl;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!(impl = alloc_kdf_params())) return E_OUTOFMEMORY;
    impl->capi1_target = target;
    *value = &impl->IKeyDerivationParameters_iface;
    return S_OK;
}

static const struct IKeyDerivationParametersStaticsVtbl kdf_params_statics_vtbl;
static const struct IKeyDerivationParametersStatics2Vtbl kdf_params_statics2_vtbl;
DEFINE_STATIC_FACTORY2(kdf_params,
    IKeyDerivationParametersStatics, IID_IKeyDerivationParametersStatics, kdf_params_statics_vtbl,
    IKeyDerivationParametersStatics2, IID_IKeyDerivationParametersStatics2, kdf_params_statics2_vtbl)
DEFINE_IINSPECTABLE(kdf_params_statics, IKeyDerivationParametersStatics, struct kdf_params_factory, IActivationFactory_iface)
DEFINE_IINSPECTABLE(kdf_params_statics2, IKeyDerivationParametersStatics2, struct kdf_params_factory, IActivationFactory_iface)

static const struct IKeyDerivationParametersStaticsVtbl kdf_params_statics_vtbl =
{
    kdf_params_statics_QueryInterface, kdf_params_statics_AddRef, kdf_params_statics_Release,
    kdf_params_statics_GetIids, kdf_params_statics_GetRuntimeClassName, kdf_params_statics_GetTrustLevel,
    kdf_params_statics_BuildForPbkdf2, kdf_params_statics_BuildForSP800108, kdf_params_statics_BuildForSP80056a,
};

static const struct IKeyDerivationParametersStatics2Vtbl kdf_params_statics2_vtbl =
{
    kdf_params_statics2_QueryInterface, kdf_params_statics2_AddRef, kdf_params_statics2_Release,
    kdf_params_statics2_GetIids, kdf_params_statics2_GetRuntimeClassName, kdf_params_statics2_GetTrustLevel,
    kdf_params_statics2_BuildForCapi1Kdf,
};

IActivationFactory *kdf_parameters_factory = &kdf_params_factory_inst.IActivationFactory_iface;

/* =========================================================================
 * 8. EccCurveNames
 * ========================================================================= */

static const WCHAR *const all_ecc_curves[] =
{
    L"brainpoolP160r1", L"brainpoolP160t1", L"brainpoolP192r1", L"brainpoolP192t1",
    L"brainpoolP224r1", L"brainpoolP224t1", L"brainpoolP256r1", L"brainpoolP256t1",
    L"brainpoolP320r1", L"brainpoolP320t1", L"brainpoolP384r1", L"brainpoolP384t1",
    L"brainpoolP512r1", L"brainpoolP512t1", L"curve25519", L"ec192wapi",
    L"nistP192", L"nistP224", L"nistP256", L"nistP384", L"nistP521",
    L"numsP256t1", L"numsP384t1", L"numsP512t1",
    L"secP160k1", L"secP160r1", L"secP160r2", L"secP192k1", L"secP192r1",
    L"secP224k1", L"secP224r1", L"secP256k1", L"secP256r1", L"secP384r1", L"secP521r1",
    L"wtls7", L"wtls9", L"wtls12",
    L"x962P192v1", L"x962P192v2", L"x962P192v3",
    L"x962P239v1", L"x962P239v2", L"x962P239v3", L"x962P256v1",
};

#define DEFINE_ECC_GETTER(name, literal) \
    static HRESULT STDMETHODCALLTYPE ecc_get_##name(IEccCurveNamesStatics *i, HSTRING *v) { return create_hstring_const(literal, v); }

DEFINE_ECC_GETTER(BrainpoolP160r1, L"brainpoolP160r1")
DEFINE_ECC_GETTER(BrainpoolP160t1, L"brainpoolP160t1")
DEFINE_ECC_GETTER(BrainpoolP192r1, L"brainpoolP192r1")
DEFINE_ECC_GETTER(BrainpoolP192t1, L"brainpoolP192t1")
DEFINE_ECC_GETTER(BrainpoolP224r1, L"brainpoolP224r1")
DEFINE_ECC_GETTER(BrainpoolP224t1, L"brainpoolP224t1")
DEFINE_ECC_GETTER(BrainpoolP256r1, L"brainpoolP256r1")
DEFINE_ECC_GETTER(BrainpoolP256t1, L"brainpoolP256t1")
DEFINE_ECC_GETTER(BrainpoolP320r1, L"brainpoolP320r1")
DEFINE_ECC_GETTER(BrainpoolP320t1, L"brainpoolP320t1")
DEFINE_ECC_GETTER(BrainpoolP384r1, L"brainpoolP384r1")
DEFINE_ECC_GETTER(BrainpoolP384t1, L"brainpoolP384t1")
DEFINE_ECC_GETTER(BrainpoolP512r1, L"brainpoolP512r1")
DEFINE_ECC_GETTER(BrainpoolP512t1, L"brainpoolP512t1")
DEFINE_ECC_GETTER(Curve25519,      L"curve25519")
DEFINE_ECC_GETTER(Ec192wapi,       L"ec192wapi")
DEFINE_ECC_GETTER(NistP192,        L"nistP192")
DEFINE_ECC_GETTER(NistP224,        L"nistP224")
DEFINE_ECC_GETTER(NistP256,        L"nistP256")
DEFINE_ECC_GETTER(NistP384,        L"nistP384")
DEFINE_ECC_GETTER(NistP521,        L"nistP521")
DEFINE_ECC_GETTER(NumsP256t1,      L"numsP256t1")
DEFINE_ECC_GETTER(NumsP384t1,      L"numsP384t1")
DEFINE_ECC_GETTER(NumsP512t1,      L"numsP512t1")
DEFINE_ECC_GETTER(SecP160k1,       L"secP160k1")
DEFINE_ECC_GETTER(SecP160r1,       L"secP160r1")
DEFINE_ECC_GETTER(SecP160r2,       L"secP160r2")
DEFINE_ECC_GETTER(SecP192k1,       L"secP192k1")
DEFINE_ECC_GETTER(SecP192r1,       L"secP192r1")
DEFINE_ECC_GETTER(SecP224k1,       L"secP224k1")
DEFINE_ECC_GETTER(SecP224r1,       L"secP224r1")
DEFINE_ECC_GETTER(SecP256k1,       L"secP256k1")
DEFINE_ECC_GETTER(SecP256r1,       L"secP256r1")
DEFINE_ECC_GETTER(SecP384r1,       L"secP384r1")
DEFINE_ECC_GETTER(SecP521r1,       L"secP521r1")
DEFINE_ECC_GETTER(Wtls7,           L"wtls7")
DEFINE_ECC_GETTER(Wtls9,           L"wtls9")
DEFINE_ECC_GETTER(Wtls12,          L"wtls12")
DEFINE_ECC_GETTER(X962P192v1,      L"x962P192v1")
DEFINE_ECC_GETTER(X962P192v2,      L"x962P192v2")
DEFINE_ECC_GETTER(X962P192v3,      L"x962P192v3")
DEFINE_ECC_GETTER(X962P239v1,      L"x962P239v1")
DEFINE_ECC_GETTER(X962P239v2,      L"x962P239v2")
DEFINE_ECC_GETTER(X962P239v3,      L"x962P239v3")
DEFINE_ECC_GETTER(X962P256v1,      L"x962P256v1")

static HRESULT STDMETHODCALLTYPE ecc_get_AllEccCurves(IEccCurveNamesStatics *iface, IVectorView_HSTRING **value)
{
    struct hstring_vector_view *vv;
    if (!value) return E_INVALIDARG;
    if (!(vv = calloc(1, sizeof(*vv)))) return E_OUTOFMEMORY;
    vv->IVectorView_HSTRING_iface.lpVtbl = &hstring_vv_vtbl;
    vv->ref = 1;
    vv->items = all_ecc_curves;
    vv->count = ARRAY_SIZE(all_ecc_curves);
    *value = &vv->IVectorView_HSTRING_iface;
    return S_OK;
}

static const struct IEccCurveNamesStaticsVtbl ecc_names_statics_vtbl;
DEFINE_STATIC_FACTORY(ecc_names, IEccCurveNamesStatics, IID_IEccCurveNamesStatics, ecc_names_statics_vtbl)
DEFINE_IINSPECTABLE(ecc_names_statics, IEccCurveNamesStatics, struct ecc_names_factory, IActivationFactory_iface)

static const struct IEccCurveNamesStaticsVtbl ecc_names_statics_vtbl =
{
    ecc_names_statics_QueryInterface, ecc_names_statics_AddRef, ecc_names_statics_Release,
    ecc_names_statics_GetIids, ecc_names_statics_GetRuntimeClassName, ecc_names_statics_GetTrustLevel,
    ecc_get_BrainpoolP160r1, ecc_get_BrainpoolP160t1, ecc_get_BrainpoolP192r1, ecc_get_BrainpoolP192t1,
    ecc_get_BrainpoolP224r1, ecc_get_BrainpoolP224t1, ecc_get_BrainpoolP256r1, ecc_get_BrainpoolP256t1,
    ecc_get_BrainpoolP320r1, ecc_get_BrainpoolP320t1, ecc_get_BrainpoolP384r1, ecc_get_BrainpoolP384t1,
    ecc_get_BrainpoolP512r1, ecc_get_BrainpoolP512t1, ecc_get_Curve25519, ecc_get_Ec192wapi,
    ecc_get_NistP192, ecc_get_NistP224, ecc_get_NistP256, ecc_get_NistP384, ecc_get_NistP521,
    ecc_get_NumsP256t1, ecc_get_NumsP384t1, ecc_get_NumsP512t1,
    ecc_get_SecP160k1, ecc_get_SecP160r1, ecc_get_SecP160r2, ecc_get_SecP192k1, ecc_get_SecP192r1,
    ecc_get_SecP224k1, ecc_get_SecP224r1, ecc_get_SecP256k1, ecc_get_SecP256r1, ecc_get_SecP384r1,
    ecc_get_SecP521r1, ecc_get_Wtls7, ecc_get_Wtls9, ecc_get_Wtls12,
    ecc_get_X962P192v1, ecc_get_X962P192v2, ecc_get_X962P192v3,
    ecc_get_X962P239v1, ecc_get_X962P239v2, ecc_get_X962P239v3, ecc_get_X962P256v1,
    ecc_get_AllEccCurves,
};

IActivationFactory *ecc_curve_names_factory = &ecc_names_factory_inst.IActivationFactory_iface;

/* =========================================================================
 * 9. CryptographicEngine (ICryptographicEngineStatics & Statics2)
 * ========================================================================= */

static HRESULT hash_bytes_raw(const WCHAR *bcrypt_alg, const BYTE *data, UINT32 data_len,
                              BYTE *digest, UINT32 digest_len)
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    DWORD obj_len = 0, cb = 0;
    BYTE *obj = NULL;
    NTSTATUS status;

    status = BCryptOpenAlgorithmProvider(&alg, bcrypt_alg, NULL, 0);
    if (status) return hr_from_ntstatus(status);

    status = BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&obj_len, sizeof(obj_len), &cb, 0);
    if (!status && !(obj = malloc(obj_len))) status = STATUS_NO_MEMORY;
    if (!status) status = BCryptCreateHash(alg, &hash, obj, obj_len, NULL, 0, 0);
    if (!status && data_len) status = BCryptHashData(hash, (PUCHAR)data, data_len, 0);
    if (!status) status = BCryptFinishHash(hash, digest, digest_len, 0);

    if (hash) BCryptDestroyHash(hash);
    free(obj);
    BCryptCloseAlgorithmProvider(alg, 0);
    return hr_from_ntstatus(status);
}

static HRESULT compute_mac_raw(const struct crypto_key *key, const BYTE *data, UINT32 data_len, IBuffer **out)
{
    IHashComputation *hash;
    IBuffer *in_buf = NULL;
    HRESULT hr;

    if (FAILED(hr = crypto_hash_create(key->bcrypt_alg_name, key->mac_alg_flags,
                                       key->secret, key->secret_len, &hash)))
        return hr;

    if (data_len)
    {
        if (FAILED(hr = crypto_buffer_create(data_len, data_len, data, &in_buf)))
        {
            IHashComputation_Release(hash);
            return hr;
        }
        hr = IHashComputation_Append(hash, in_buf);
        IBuffer_Release(in_buf);
        if (FAILED(hr))
        {
            IHashComputation_Release(hash);
            return hr;
        }
    }

    hr = IHashComputation_GetValueAndReset(hash, out);
    IHashComputation_Release(hash);
    return hr;
}

static HRESULT engine_encrypt_decrypt(struct crypto_key *key, IBuffer *data, IBuffer *iv,
                                      BOOL encrypt, IBuffer **value)
{
    const BYTE *in_bytes, *iv_bytes = NULL;
    UINT32 in_len, iv_len = 0;
    BYTE *iv_copy = NULL, *out_buf = NULL;
    ULONG iv_copy_len = 0, out_len = 0, flags = 0;
    BCRYPT_OAEP_PADDING_INFO oaep_info;
    void *pad_info = NULL;
    NTSTATUS status;
    HRESULT hr;

    if (!key || !value) return E_INVALIDARG;
    *value = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(data, &in_bytes, &in_len)))
        return hr;
    if (iv && FAILED(hr = crypto_buffer_get_bytes(iv, &iv_bytes, &iv_len)))
        return hr;

    if (key->kind == CRYPTO_KEY_SYMMETRIC)
    {
        if (key->is_aead) return E_INVALIDARG;
        if (key->pkcs7_padding) flags |= BCRYPT_BLOCK_PADDING;

        if (key->is_cbc)
        {
            iv_copy_len = iv_len ? iv_len : key->block_length;
            if (!(iv_copy = calloc(1, iv_copy_len))) return E_OUTOFMEMORY;
            if (iv_bytes && iv_len) memcpy(iv_copy, iv_bytes, iv_len);
        }
        else if (iv_len)
        {
            iv_copy_len = iv_len;
            if (!(iv_copy = malloc(iv_copy_len))) return E_OUTOFMEMORY;
            memcpy(iv_copy, iv_bytes, iv_len);
        }
    }
    else if (key->kind == CRYPTO_KEY_ASYMMETRIC && key->is_rsa)
    {
        if (key->padding == CryptographicPadding_RsaOaep)
        {
            oaep_info.pszAlgId = key->hash_alg_name;
            oaep_info.pbLabel = NULL;
            oaep_info.cbLabel = 0;
            pad_info = &oaep_info;
            flags = BCRYPT_PAD_OAEP;
        }
        else
        {
            flags = BCRYPT_PAD_PKCS1;
        }
    }
    else
        return E_INVALIDARG;

    if (encrypt)
        status = BCryptEncrypt(key->key, (PUCHAR)in_bytes, in_len, pad_info, iv_copy, iv_copy_len, NULL, 0, &out_len, flags);
    else
        status = BCryptDecrypt(key->key, (PUCHAR)in_bytes, in_len, pad_info, iv_copy, iv_copy_len, NULL, 0, &out_len, flags);
    if (status)
    {
        free(iv_copy);
        return hr_from_ntstatus(status);
    }

    if (!(out_buf = malloc(out_len ? out_len : 1)))
    {
        free(iv_copy);
        return E_OUTOFMEMORY;
    }

    if (encrypt)
        status = BCryptEncrypt(key->key, (PUCHAR)in_bytes, in_len, pad_info, iv_copy, iv_copy_len, out_buf, out_len, &out_len, flags);
    else
        status = BCryptDecrypt(key->key, (PUCHAR)in_bytes, in_len, pad_info, iv_copy, iv_copy_len, out_buf, out_len, &out_len, flags);

    free(iv_copy);
    if (status)
    {
        free(out_buf);
        return hr_from_ntstatus(status);
    }

    hr = crypto_buffer_create(out_len, out_len, out_buf, value);
    free(out_buf);
    return hr;
}

static HRESULT STDMETHODCALLTYPE engine_Encrypt(
        ICryptographicEngineStatics *iface, ICryptographicKey *key_iface, IBuffer *data,
        IBuffer *iv, IBuffer **value)
{
    if (!key_iface) return E_INVALIDARG;
    return engine_encrypt_decrypt(impl_from_ICryptographicKey(key_iface), data, iv, TRUE, value);
}

static HRESULT STDMETHODCALLTYPE engine_Decrypt(
        ICryptographicEngineStatics *iface, ICryptographicKey *key_iface, IBuffer *data,
        IBuffer *iv, IBuffer **value)
{
    if (!key_iface) return E_INVALIDARG;
    return engine_encrypt_decrypt(impl_from_ICryptographicKey(key_iface), data, iv, FALSE, value);
}

static HRESULT STDMETHODCALLTYPE engine_EncryptAndAuthenticate(
        ICryptographicEngineStatics *iface, ICryptographicKey *key_iface, IBuffer *data,
        IBuffer *nonce, IBuffer *authenticated_data, IEncryptedAndAuthenticatedData **value)
{
    struct crypto_key *key;
    struct encrypted_auth_data *res;
    const BYTE *in_bytes, *nonce_bytes, *aad_bytes = NULL;
    UINT32 in_len, nonce_len, aad_len = 0;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth_info;
    BYTE tag[16];
    BYTE *out_buf = NULL;
    ULONG out_len = 0;
    NTSTATUS status;
    HRESULT hr;

    if (!key_iface || !value) return E_INVALIDARG;
    *value = NULL;
    key = impl_from_ICryptographicKey(key_iface);
    if (key->kind != CRYPTO_KEY_SYMMETRIC || !key->is_aead) return E_INVALIDARG;

    if (FAILED(hr = crypto_buffer_get_bytes(data, &in_bytes, &in_len))) return hr;
    if (FAILED(hr = crypto_buffer_get_bytes(nonce, &nonce_bytes, &nonce_len))) return hr;
    if (authenticated_data && FAILED(hr = crypto_buffer_get_bytes(authenticated_data, &aad_bytes, &aad_len))) return hr;

    BCRYPT_INIT_AUTH_MODE_INFO(auth_info);
    auth_info.pbNonce = (PUCHAR)nonce_bytes;
    auth_info.cbNonce = nonce_len;
    auth_info.pbAuthData = aad_len ? (PUCHAR)aad_bytes : NULL;
    auth_info.cbAuthData = aad_len;
    auth_info.pbTag = tag;
    auth_info.cbTag = sizeof(tag);

    out_len = in_len;
    if (!(out_buf = malloc(out_len ? out_len : 1))) return E_OUTOFMEMORY;

    status = BCryptEncrypt(key->key, (PUCHAR)in_bytes, in_len, &auth_info, NULL, 0, out_buf, out_len, &out_len, 0);
    if (status)
    {
        free(out_buf);
        return hr_from_ntstatus(status);
    }

    if (!(res = calloc(1, sizeof(*res))))
    {
        free(out_buf);
        return E_OUTOFMEMORY;
    }
    res->IEncryptedAndAuthenticatedData_iface.lpVtbl = &enc_auth_vtbl;
    res->ref = 1;

    hr = crypto_buffer_create(out_len, out_len, out_buf, &res->encrypted_data);
    free(out_buf);
    if (SUCCEEDED(hr))
        hr = crypto_buffer_create(sizeof(tag), sizeof(tag), tag, &res->auth_tag);
    if (FAILED(hr))
    {
        enc_auth_Release(&res->IEncryptedAndAuthenticatedData_iface);
        return hr;
    }

    *value = &res->IEncryptedAndAuthenticatedData_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE engine_DecryptAndAuthenticate(
        ICryptographicEngineStatics *iface, ICryptographicKey *key_iface, IBuffer *data,
        IBuffer *nonce, IBuffer *authentication_tag, IBuffer *authenticated_data, IBuffer **value)
{
    struct crypto_key *key;
    const BYTE *in_bytes, *nonce_bytes, *tag_bytes, *aad_bytes = NULL;
    UINT32 in_len, nonce_len, tag_len, aad_len = 0;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth_info;
    BYTE *tag_copy, *out_buf;
    ULONG out_len = 0;
    NTSTATUS status;
    HRESULT hr;

    if (!key_iface || !value) return E_INVALIDARG;
    *value = NULL;
    key = impl_from_ICryptographicKey(key_iface);
    if (key->kind != CRYPTO_KEY_SYMMETRIC || !key->is_aead) return E_INVALIDARG;

    if (FAILED(hr = crypto_buffer_get_bytes(data, &in_bytes, &in_len))) return hr;
    if (FAILED(hr = crypto_buffer_get_bytes(nonce, &nonce_bytes, &nonce_len))) return hr;
    if (FAILED(hr = crypto_buffer_get_bytes(authentication_tag, &tag_bytes, &tag_len)) || !tag_len)
        return FAILED(hr) ? hr : E_INVALIDARG;
    if (authenticated_data && FAILED(hr = crypto_buffer_get_bytes(authenticated_data, &aad_bytes, &aad_len))) return hr;

    if (!(tag_copy = malloc(tag_len))) return E_OUTOFMEMORY;
    memcpy(tag_copy, tag_bytes, tag_len);

    BCRYPT_INIT_AUTH_MODE_INFO(auth_info);
    auth_info.pbNonce = (PUCHAR)nonce_bytes;
    auth_info.cbNonce = nonce_len;
    auth_info.pbAuthData = aad_len ? (PUCHAR)aad_bytes : NULL;
    auth_info.cbAuthData = aad_len;
    auth_info.pbTag = tag_copy;
    auth_info.cbTag = tag_len;

    out_len = in_len;
    if (!(out_buf = malloc(out_len ? out_len : 1)))
    {
        free(tag_copy);
        return E_OUTOFMEMORY;
    }

    status = BCryptDecrypt(key->key, (PUCHAR)in_bytes, in_len, &auth_info, NULL, 0, out_buf, out_len, &out_len, 0);
    free(tag_copy);
    if (status)
    {
        free(out_buf);
        return hr_from_ntstatus(status);
    }

    hr = crypto_buffer_create(out_len, out_len, out_buf, value);
    free(out_buf);
    return hr;
}

static HRESULT sign_hash_with_key(struct crypto_key *key, const BYTE *hash_bytes, UINT32 hash_len, IBuffer **value)
{
    BCRYPT_PKCS1_PADDING_INFO pkcs1;
    BCRYPT_PSS_PADDING_INFO pss;
    void *pad_info = NULL;
    ULONG flags = 0, sig_len = 0;
    BYTE *sig;
    NTSTATUS status;
    HRESULT hr;

    if (key->kind != CRYPTO_KEY_ASYMMETRIC || !key->has_private || !key->key)
        return E_INVALIDARG;

    if (key->is_rsa)
    {
        if (key->padding == CryptographicPadding_RsaPss)
        {
            pss.pszAlgId = key->hash_alg_name;
            pss.cbSalt = hash_len;
            pad_info = &pss;
            flags = BCRYPT_PAD_PSS;
        }
        else
        {
            pkcs1.pszAlgId = key->hash_alg_name;
            pad_info = &pkcs1;
            flags = BCRYPT_PAD_PKCS1;
        }
    }

    status = BCryptSignHash(key->key, pad_info, (PUCHAR)hash_bytes, hash_len, NULL, 0, &sig_len, flags);
    if (status) return hr_from_ntstatus(status);
    if (!(sig = malloc(sig_len))) return E_OUTOFMEMORY;

    status = BCryptSignHash(key->key, pad_info, (PUCHAR)hash_bytes, hash_len, sig, sig_len, &sig_len, flags);
    if (status)
    {
        free(sig);
        return hr_from_ntstatus(status);
    }

    hr = crypto_buffer_create(sig_len, sig_len, sig, value);
    free(sig);
    return hr;
}

static HRESULT verify_hash_with_key(struct crypto_key *key, const BYTE *hash_bytes, UINT32 hash_len,
                                    const BYTE *sig_bytes, UINT32 sig_len, boolean *is_authenticated)
{
    BCRYPT_PKCS1_PADDING_INFO pkcs1;
    BCRYPT_PSS_PADDING_INFO pss;
    void *pad_info = NULL;
    ULONG flags = 0;
    NTSTATUS status;

    *is_authenticated = FALSE;
    if (key->kind != CRYPTO_KEY_ASYMMETRIC || !key->key)
        return E_INVALIDARG;

    if (key->is_rsa)
    {
        if (key->padding == CryptographicPadding_RsaPss)
        {
            pss.pszAlgId = key->hash_alg_name;
            pss.cbSalt = hash_len;
            pad_info = &pss;
            flags = BCRYPT_PAD_PSS;
        }
        else
        {
            pkcs1.pszAlgId = key->hash_alg_name;
            pad_info = &pkcs1;
            flags = BCRYPT_PAD_PKCS1;
        }
    }

    status = BCryptVerifySignature(key->key, pad_info, (PUCHAR)hash_bytes, hash_len,
                                   (PUCHAR)sig_bytes, sig_len, flags);
    if (!status)
    {
        *is_authenticated = TRUE;
        return S_OK;
    }
    if (status == STATUS_INVALID_SIGNATURE)
    {
        *is_authenticated = FALSE;
        return S_OK;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE engine_Sign(
        ICryptographicEngineStatics *iface, ICryptographicKey *key_iface, IBuffer *data, IBuffer **value)
{
    struct crypto_key *key;
    const BYTE *bytes;
    UINT32 len;
    BYTE digest[64];
    HRESULT hr;

    if (!key_iface || !value) return E_INVALIDARG;
    *value = NULL;
    key = impl_from_ICryptographicKey(key_iface);
    if (FAILED(hr = crypto_buffer_get_bytes(data, &bytes, &len))) return hr;

    if (key->kind == CRYPTO_KEY_MAC)
        return compute_mac_raw(key, bytes, len, value);

    if (key->kind == CRYPTO_KEY_ASYMMETRIC)
    {
        if (!key->hash_alg_name || !key->hash_len || key->hash_len > sizeof(digest))
            return E_INVALIDARG;
        if (FAILED(hr = hash_bytes_raw(key->hash_alg_name, bytes, len, digest, key->hash_len)))
            return hr;
        return sign_hash_with_key(key, digest, key->hash_len, value);
    }

    return E_INVALIDARG;
}

static HRESULT STDMETHODCALLTYPE engine_VerifySignature(
        ICryptographicEngineStatics *iface, ICryptographicKey *key_iface, IBuffer *data,
        IBuffer *signature, boolean *is_authenticated)
{
    struct crypto_key *key;
    const BYTE *data_bytes, *sig_bytes;
    UINT32 data_len, sig_len;
    BYTE digest[64];
    HRESULT hr;

    if (!key_iface || !is_authenticated) return E_INVALIDARG;
    *is_authenticated = FALSE;
    key = impl_from_ICryptographicKey(key_iface);

    if (FAILED(hr = crypto_buffer_get_bytes(data, &data_bytes, &data_len))) return hr;
    if (FAILED(hr = crypto_buffer_get_bytes(signature, &sig_bytes, &sig_len))) return hr;

    if (key->kind == CRYPTO_KEY_MAC)
    {
        IBuffer *expected = NULL;
        const BYTE *exp_bytes;
        UINT32 exp_len, i;
        BYTE diff = 0;

        if (FAILED(hr = compute_mac_raw(key, data_bytes, data_len, &expected))) return hr;
        hr = crypto_buffer_get_bytes(expected, &exp_bytes, &exp_len);
        if (SUCCEEDED(hr) && exp_len == sig_len)
        {
            for (i = 0; i < exp_len; ++i)
                diff |= (BYTE)(exp_bytes[i] ^ sig_bytes[i]);
            *is_authenticated = (diff == 0) ? TRUE : FALSE;
        }
        IBuffer_Release(expected);
        return hr;
    }

    if (key->kind == CRYPTO_KEY_ASYMMETRIC)
    {
        if (!key->hash_alg_name || !key->hash_len || key->hash_len > sizeof(digest))
            return E_INVALIDARG;
        if (FAILED(hr = hash_bytes_raw(key->hash_alg_name, data_bytes, data_len, digest, key->hash_len)))
            return hr;
        return verify_hash_with_key(key, digest, key->hash_len, sig_bytes, sig_len, is_authenticated);
    }

    return E_INVALIDARG;
}

static HRESULT STDMETHODCALLTYPE engine_DeriveKeyMaterial(
        ICryptographicEngineStatics *iface, ICryptographicKey *key_iface,
        IKeyDerivationParameters *parameters, UINT32 desired_key_size, IBuffer **value)
{
    struct crypto_key *key;
    struct kdf_params *params;
    BYTE *out_buf;
    HRESULT hr;

    if (!key_iface || !parameters || !desired_key_size || !value) return E_INVALIDARG;
    *value = NULL;
    key = impl_from_ICryptographicKey(key_iface);
    params = impl_from_IKeyDerivationParameters(parameters);
    if (key->kind != CRYPTO_KEY_KDF) return E_INVALIDARG;

    if (!(out_buf = calloc(1, desired_key_size))) return E_OUTOFMEMORY;

    if (key->kdf_mode == KDF_PBKDF2)
    {
        BCRYPT_ALG_HANDLE alg = NULL;
        const BYTE *salt = NULL;
        UINT32 salt_len = 0;
        NTSTATUS status;

        if (params->generic_binary && FAILED(hr = crypto_buffer_get_bytes(params->generic_binary, &salt, &salt_len)))
        {
            free(out_buf);
            return hr;
        }
        status = BCryptOpenAlgorithmProvider(&alg, key->hash_alg_name, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG);
        if (!status)
        {
            status = BCryptDeriveKeyPBKDF2(alg, key->secret, key->secret_len, (PUCHAR)salt, salt_len,
                                           params->iteration_count ? params->iteration_count : 1,
                                           out_buf, desired_key_size, 0);
            BCryptCloseAlgorithmProvider(alg, 0);
        }
        if (status)
        {
            free(out_buf);
            return hr_from_ntstatus(status);
        }
    }
    else if (key->kdf_mode == KDF_SP800108_HMAC)
    {
        const BYTE *label = NULL, *ctx = NULL;
        UINT32 label_len = 0, ctx_len = 0, counter = 1, produced = 0;
        UINT32 bits_be = desired_key_size * 8;
        BYTE be_ctr[4], be_len[4], zero = 0;

        if (params->label) crypto_buffer_get_bytes(params->label, &label, &label_len);
        if (params->context) crypto_buffer_get_bytes(params->context, &ctx, &ctx_len);
        be_len[0] = (BYTE)(bits_be >> 24);
        be_len[1] = (BYTE)(bits_be >> 16);
        be_len[2] = (BYTE)(bits_be >> 8);
        be_len[3] = (BYTE)(bits_be & 0xff);

        while (produced < desired_key_size)
        {
            IHashComputation *hmac = NULL;
            IBuffer *tmp = NULL, *chunk = NULL;
            const BYTE *chunk_bytes;
            UINT32 chunk_len, to_copy;

            if (FAILED(hr = crypto_hash_create(key->hash_alg_name, BCRYPT_ALG_HANDLE_HMAC_FLAG,
                                               key->secret, key->secret_len, &hmac)))
            {
                free(out_buf);
                return hr;
            }
            be_ctr[0] = (BYTE)(counter >> 24);
            be_ctr[1] = (BYTE)(counter >> 16);
            be_ctr[2] = (BYTE)(counter >> 8);
            be_ctr[3] = (BYTE)(counter & 0xff);

            crypto_buffer_create(4, 4, be_ctr, &tmp);
            IHashComputation_Append(hmac, tmp);
            IBuffer_Release(tmp);
            if (label_len)
            {
                crypto_buffer_create(label_len, label_len, label, &tmp);
                IHashComputation_Append(hmac, tmp);
                IBuffer_Release(tmp);
            }
            crypto_buffer_create(1, 1, &zero, &tmp);
            IHashComputation_Append(hmac, tmp);
            IBuffer_Release(tmp);
            if (ctx_len)
            {
                crypto_buffer_create(ctx_len, ctx_len, ctx, &tmp);
                IHashComputation_Append(hmac, tmp);
                IBuffer_Release(tmp);
            }
            crypto_buffer_create(4, 4, be_len, &tmp);
            IHashComputation_Append(hmac, tmp);
            IBuffer_Release(tmp);

            hr = IHashComputation_GetValueAndReset(hmac, &chunk);
            IHashComputation_Release(hmac);
            if (FAILED(hr)) { free(out_buf); return hr; }

            crypto_buffer_get_bytes(chunk, &chunk_bytes, &chunk_len);
            to_copy = desired_key_size - produced;
            if (to_copy > chunk_len) to_copy = chunk_len;
            memcpy(out_buf + produced, chunk_bytes, to_copy);
            produced += to_copy;
            counter++;
            IBuffer_Release(chunk);
        }
    }
    else if (key->kdf_mode == KDF_SP80056A_CONCAT)
    {
        const BYTE *other = NULL;
        UINT32 other_len = 0, counter = 1, produced = 0;
        BYTE be_ctr[4];

        if (params->generic_binary) crypto_buffer_get_bytes(params->generic_binary, &other, &other_len);
        while (produced < desired_key_size)
        {
            IHashComputation *h = NULL;
            IBuffer *tmp = NULL, *chunk = NULL;
            const BYTE *chunk_bytes;
            UINT32 chunk_len, to_copy;

            if (FAILED(hr = crypto_hash_create(key->hash_alg_name, 0, NULL, 0, &h)))
            {
                free(out_buf);
                return hr;
            }
            be_ctr[0] = (BYTE)(counter >> 24);
            be_ctr[1] = (BYTE)(counter >> 16);
            be_ctr[2] = (BYTE)(counter >> 8);
            be_ctr[3] = (BYTE)(counter & 0xff);

            crypto_buffer_create(4, 4, be_ctr, &tmp);
            IHashComputation_Append(h, tmp);
            IBuffer_Release(tmp);
            if (key->secret_len)
            {
                crypto_buffer_create(key->secret_len, key->secret_len, key->secret, &tmp);
                IHashComputation_Append(h, tmp);
                IBuffer_Release(tmp);
            }
            if (other_len)
            {
                crypto_buffer_create(other_len, other_len, other, &tmp);
                IHashComputation_Append(h, tmp);
                IBuffer_Release(tmp);
            }
            hr = IHashComputation_GetValueAndReset(h, &chunk);
            IHashComputation_Release(h);
            if (FAILED(hr)) { free(out_buf); return hr; }

            crypto_buffer_get_bytes(chunk, &chunk_bytes, &chunk_len);
            to_copy = desired_key_size - produced;
            if (to_copy > chunk_len) to_copy = chunk_len;
            memcpy(out_buf + produced, chunk_bytes, to_copy);
            produced += to_copy;
            counter++;
            IBuffer_Release(chunk);
        }
    }
    else
    {
        free(out_buf);
        return E_NOTIMPL;
    }

    hr = crypto_buffer_create(desired_key_size, desired_key_size, out_buf, value);
    SecureZeroMemory(out_buf, desired_key_size);
    free(out_buf);
    return hr;
}

static HRESULT STDMETHODCALLTYPE engine2_SignHashedData(
        ICryptographicEngineStatics2 *iface, ICryptographicKey *key_iface, IBuffer *data, IBuffer **value)
{
    const BYTE *bytes;
    UINT32 len;
    HRESULT hr;

    if (!key_iface || !value) return E_INVALIDARG;
    *value = NULL;
    if (FAILED(hr = crypto_buffer_get_bytes(data, &bytes, &len))) return hr;
    return sign_hash_with_key(impl_from_ICryptographicKey(key_iface), bytes, len, value);
}

static HRESULT STDMETHODCALLTYPE engine2_VerifySignatureWithHashInput(
        ICryptographicEngineStatics2 *iface, ICryptographicKey *key_iface, IBuffer *data,
        IBuffer *signature, boolean *is_authenticated)
{
    const BYTE *hash_bytes, *sig_bytes;
    UINT32 hash_len, sig_len;
    HRESULT hr;

    if (!key_iface || !is_authenticated) return E_INVALIDARG;
    *is_authenticated = FALSE;
    if (FAILED(hr = crypto_buffer_get_bytes(data, &hash_bytes, &hash_len))) return hr;
    if (FAILED(hr = crypto_buffer_get_bytes(signature, &sig_bytes, &sig_len))) return hr;
    return verify_hash_with_key(impl_from_ICryptographicKey(key_iface), hash_bytes, hash_len,
                                sig_bytes, sig_len, is_authenticated);
}

static HRESULT STDMETHODCALLTYPE engine2_DecryptAsync(
        ICryptographicEngineStatics2 *iface, ICryptographicKey *key, IBuffer *data, IBuffer *iv,
        IAsyncOperation_IBuffer **value)
{
    IBuffer *res = NULL;
    HRESULT hr, op_hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    op_hr = engine_Decrypt(NULL, key, data, iv, &res);
    hr = async_operation_buffer_create(res, op_hr, value);
    if (res) IBuffer_Release(res);
    return hr;
}

static HRESULT STDMETHODCALLTYPE engine2_SignAsync(
        ICryptographicEngineStatics2 *iface, ICryptographicKey *key, IBuffer *data,
        IAsyncOperation_IBuffer **value)
{
    IBuffer *res = NULL;
    HRESULT hr, op_hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    op_hr = engine_Sign(NULL, key, data, &res);
    hr = async_operation_buffer_create(res, op_hr, value);
    if (res) IBuffer_Release(res);
    return hr;
}

static HRESULT STDMETHODCALLTYPE engine2_SignHashedDataAsync(
        ICryptographicEngineStatics2 *iface, ICryptographicKey *key, IBuffer *data,
        IAsyncOperation_IBuffer **value)
{
    IBuffer *res = NULL;
    HRESULT hr, op_hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    op_hr = engine2_SignHashedData(iface, key, data, &res);
    hr = async_operation_buffer_create(res, op_hr, value);
    if (res) IBuffer_Release(res);
    return hr;
}

static const struct ICryptographicEngineStaticsVtbl engine_statics_vtbl;
static const struct ICryptographicEngineStatics2Vtbl engine_statics2_vtbl;
DEFINE_STATIC_FACTORY2(engine,
    ICryptographicEngineStatics, IID_ICryptographicEngineStatics, engine_statics_vtbl,
    ICryptographicEngineStatics2, IID_ICryptographicEngineStatics2, engine_statics2_vtbl)
DEFINE_IINSPECTABLE(engine_statics, ICryptographicEngineStatics, struct engine_factory, IActivationFactory_iface)
DEFINE_IINSPECTABLE(engine_statics2, ICryptographicEngineStatics2, struct engine_factory, IActivationFactory_iface)

static const struct ICryptographicEngineStaticsVtbl engine_statics_vtbl =
{
    engine_statics_QueryInterface,
    engine_statics_AddRef,
    engine_statics_Release,
    engine_statics_GetIids,
    engine_statics_GetRuntimeClassName,
    engine_statics_GetTrustLevel,
    engine_Encrypt,
    engine_Decrypt,
    engine_EncryptAndAuthenticate,
    engine_DecryptAndAuthenticate,
    engine_Sign,
    engine_VerifySignature,
    engine_DeriveKeyMaterial,
};

static const struct ICryptographicEngineStatics2Vtbl engine_statics2_vtbl =
{
    engine_statics2_QueryInterface,
    engine_statics2_AddRef,
    engine_statics2_Release,
    engine_statics2_GetIids,
    engine_statics2_GetRuntimeClassName,
    engine_statics2_GetTrustLevel,
    engine2_SignHashedData,
    engine2_VerifySignatureWithHashInput,
    engine2_DecryptAsync,
    engine2_SignAsync,
    engine2_SignHashedDataAsync,
};

IActivationFactory *cryptographic_engine_factory = &engine_factory_inst.IActivationFactory_iface;
