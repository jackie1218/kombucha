/* CryptXML Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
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
#include "cryptxml.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(cryptxml);

#define DOC_MAGIC 0x584d4c44
#define SIG_MAGIC 0x5349474e

struct object
{
    ULONG magic;
    CRYPT_XML_STATUS status;
};

struct xmldoc
{
    struct object hdr;
    CRYPT_XML_DOC_CTXT ctx;
};

struct signature
{
    struct object hdr;
    CRYPT_XML_SIGNATURE sig;
    CRYPT_XML_KEY_INFO key_info;
    struct xmldoc *doc;
};

struct xmldoc *alloc_doc( void )
{
    struct xmldoc *doc;

    if (!(doc = calloc( 1, sizeof( *doc ) + sizeof( *doc->ctx.rgpSignature ) ))) return NULL;

    doc->hdr.magic                = DOC_MAGIC;
    doc->hdr.status.cbSize        = sizeof( doc->hdr.status );
    doc->hdr.status.dwErrorStatus = CRYPT_XML_STATUS_ERROR_NOT_RESOLVED;

    doc->ctx.cbSize               = sizeof( doc->ctx );
    doc->ctx.hDocCtxt             = (HCRYPTXML)doc;
    doc->ctx.rgpSignature         = (CRYPT_XML_SIGNATURE **)(doc + 1);
    return doc;
}

struct signature *alloc_sig( const CRYPT_XML_BLOB *blob )
{
    struct signature *sig;

    if (!(sig = calloc( 1, sizeof( *sig ) + blob->cbData ))) return NULL;

    sig->hdr.magic                 = SIG_MAGIC;
    sig->hdr.status.cbSize         = sizeof( sig->hdr.status );
    sig->hdr.status.dwErrorStatus  = CRYPT_XML_STATUS_ERROR_NOT_RESOLVED;

    sig->sig.cbSize                = sizeof( sig->sig );
    sig->sig.hSignature            = (HCRYPTXML)sig;
    sig->sig.SignatureValue.pbData = (BYTE *)(sig + 1);
    memcpy( sig->sig.SignatureValue.pbData, blob->pbData, blob->cbData );
    sig->sig.SignatureValue.cbData = blob->cbData;

    sig->sig.pKeyInfo              = &sig->key_info;
    return sig;
}

HRESULT WINAPI CryptXmlOpenToDecode( const CRYPT_XML_TRANSFORM_CHAIN_CONFIG *config, DWORD flags,
                                     const CRYPT_XML_PROPERTY *property, ULONG property_count,
                                     const CRYPT_XML_BLOB *blob, HCRYPTXML *handle )
{
    struct xmldoc *doc;
    struct signature *sig;

    FIXME( "config %p, flags %lx, property %p, property_count %lu, blob %p, handle %p stub!\n",
            config, flags, property, property_count, blob, handle );

    if (!blob || !handle) return E_INVALIDARG;

    if (!(sig = alloc_sig( blob ))) return E_OUTOFMEMORY;
    if (!(doc = alloc_doc()))
    {
        free( sig );
        return E_OUTOFMEMORY;
    }

    doc->ctx.cSignature      = 1;
    doc->ctx.rgpSignature[0] = &sig->sig;
    sig->doc = doc;

    *handle = (HCRYPTXML)doc;
    return S_OK;
}

HRESULT WINAPI CryptXmlClose( HCRYPTXML handle )
{
    struct object *obj = (struct object *)handle;

    TRACE( "handle %p\n", handle );

    if (!obj) return E_INVALIDARG;

    switch (obj->magic)
    {
    case DOC_MAGIC:
    {
        struct xmldoc *doc = (struct xmldoc *)obj;
        const CRYPT_XML_SIGNATURE *sig = doc->ctx.rgpSignature[0];
        struct signature *sig_obj = CONTAINING_RECORD( sig, struct signature, sig );

        free( sig_obj );
        break;
    }
    case SIG_MAGIC:
        return S_FALSE;
    default:
        FIXME( "unhandled object magic %lx\n", obj->magic );
        return E_NOTIMPL;
    }

    free( obj );
    return S_OK;
}

HRESULT WINAPI CryptXmlGetDocContext( HCRYPTXML handle, const CRYPT_XML_DOC_CTXT **ctx )
{
    struct xmldoc *doc = (struct xmldoc *)handle;

    TRACE( "handle %p, ctx %p\n", handle, ctx );

    if (!doc || !ctx) return E_INVALIDARG;
    if (doc->hdr.magic != DOC_MAGIC)
    {
        *ctx = NULL;
        return CRYPT_XML_E_HANDLE;
    }

    *ctx = &doc->ctx;
    return S_OK;
}

HRESULT WINAPI CryptXmlGetSignature( HCRYPTXML handle, const CRYPT_XML_SIGNATURE **ret_sig )
{
    struct signature *sig = (struct signature *)handle;

    TRACE( "handle %p, ret_sig %p\n", handle, ret_sig );

    if (!sig || !ret_sig) return E_INVALIDARG;
    if (sig->hdr.magic != SIG_MAGIC)
    {
        *ret_sig = NULL;
        return CRYPT_XML_E_HANDLE;
    }

    *ret_sig = &sig->sig;
    return S_OK;
}

HRESULT WINAPI CryptXmlGetStatus( HCRYPTXML handle, CRYPT_XML_STATUS *status )
{
    struct object *obj = (struct object *)handle;

    TRACE( "handle %p, status %p\n", handle, status );

    if (!obj || !status) return E_INVALIDARG;

    *status = obj->status;
    return S_OK;
}

HRESULT WINAPI CryptXmlVerifySignature( HCRYPTXML handle, BCRYPT_KEY_HANDLE key, DWORD flags )
{
    struct signature *sig = (struct signature *)handle;

    FIXME( "handle %p, key %p, flags %lx stub!\n", handle, key, flags );

    if (!sig) return E_INVALIDARG;
    if (sig->hdr.magic != SIG_MAGIC) return CRYPT_XML_E_HANDLE;

    sig->hdr.status.dwErrorStatus = sig->doc->hdr.status.dwErrorStatus = CRYPT_XML_STATUS_NO_ERROR;
    sig->hdr.status.dwInfoStatus  = sig->doc->hdr.status.dwInfoStatus  = CRYPT_XML_STATUS_SIGNATURE_VALID;
    return S_OK;
}

HRESULT WINAPI CryptXmlAddObject(HCRYPTXML signature_or_obj, DWORD flags, const CRYPT_XML_PROPERTY *props,
                                 ULONG prop_count, const CRYPT_XML_BLOB *encoded, const void **out_obj)
{
    FIXME("(%p, %#lx, %p, %lu, %p, %p): stub\n", signature_or_obj, flags, props, prop_count, encoded, out_obj);
    if (out_obj) *out_obj = NULL;
    if (!signature_or_obj || !encoded) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlCreateReference(HCRYPTXML handle, DWORD flags, LPCWSTR id, LPCWSTR uri, LPCWSTR type,
                                       const void *digest_method, const void *transform_chain,
                                       ULONG transform_count, HCRYPTXML *reference)
{
    FIXME("(%p, %#lx, %s, %s, %s, %p, %p, %lu, %p): stub\n",
          handle, flags, debugstr_w(id), debugstr_w(uri), debugstr_w(type),
          digest_method, transform_chain, transform_count, reference);
    if (reference) *reference = NULL;
    if (!handle || !reference) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlDigestReference(HCRYPTXML reference, DWORD flags, void *data_provider)
{
    FIXME("(%p, %#lx, %p): stub\n", reference, flags, data_provider);
    if (!reference) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlEncode(HCRYPTXML handle, DWORD charset, const CRYPT_XML_PROPERTY *props,
                              ULONG prop_count, void *callback_state, void *write_callback)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p): stub\n", handle, charset, props, prop_count, callback_state, write_callback);
    if (!handle || !write_callback) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlEnumAlgorithmInfo(DWORD uri_group_id, DWORD flags, void *arg, void *enum_callback)
{
    FIXME("(%lu, %#lx, %p, %p): stub\n", uri_group_id, flags, arg, enum_callback);
    if (!enum_callback) return E_INVALIDARG;
    return S_OK;
}

const void * WINAPI CryptXmlFindAlgorithmInfo(DWORD find_by_type, const void *find_by, DWORD group_id, DWORD flags)
{
    FIXME("(%lu, %p, %lu, %#lx): stub\n", find_by_type, find_by, group_id, flags);
    return NULL;
}

HRESULT WINAPI CryptXmlGetAlgorithmInfo(const void *xml_algo, DWORD flags, void **algo_info)
{
    FIXME("(%p, %#lx, %p): stub\n", xml_algo, flags, algo_info);
    if (algo_info) *algo_info = NULL;
    if (!xml_algo || !algo_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlGetReference(HCRYPTXML reference, const void **ref_struct)
{
    FIXME("(%p, %p): stub\n", reference, ref_struct);
    if (ref_struct) *ref_struct = NULL;
    if (!reference || !ref_struct) return E_INVALIDARG;
    return CRYPT_XML_E_HANDLE;
}

HRESULT WINAPI CryptXmlGetTransforms(const CRYPT_XML_TRANSFORM_CHAIN_CONFIG **config)
{
    FIXME("(%p): stub\n", config);
    if (!config) return E_INVALIDARG;
    *config = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlImportPublicKey(DWORD flags, const void *key_value, BCRYPT_KEY_HANDLE *key)
{
    FIXME("(%#lx, %p, %p): stub\n", flags, key_value, key);
    if (key) *key = NULL;
    if (!key_value || !key) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlOpenToEncode(const CRYPT_XML_TRANSFORM_CHAIN_CONFIG *config, DWORD flags,
                                    LPCWSTR id, const CRYPT_XML_PROPERTY *props, ULONG prop_count,
                                    const CRYPT_XML_BLOB *encoded, HCRYPTXML *signature)
{
    FIXME("(%p, %#lx, %s, %p, %lu, %p, %p): stub\n",
          config, flags, debugstr_w(id), props, prop_count, encoded, signature);
    if (signature) *signature = NULL;
    if (!signature) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlSetHMACSecret(HCRYPTXML signature, const BYTE *secret, ULONG secret_len)
{
    FIXME("(%p, %p, %lu): stub\n", signature, secret, secret_len);
    if (!signature || !secret) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CryptXmlSign(HCRYPTXML signature, void *key, DWORD key_spec, DWORD flags,
                            DWORD key_info_spec, const void *key_info_param,
                            const void *signature_method, const void *canonicalization)
{
    FIXME("(%p, %p, %lu, %#lx, %lu, %p, %p, %p): stub\n",
          signature, key, key_spec, flags, key_info_spec, key_info_param, signature_method, canonicalization);
    if (!signature) return E_INVALIDARG;
    return E_NOTIMPL;
}
