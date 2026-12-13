/*
 * Proof-of-Possession Key Client Library
 *
 * Copyright 2026 Wine contributors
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
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(popkeycli);

HRESULT WINAPI NgcCreateTokenBindingAik(LPCWSTR key_name, void *arg2, void *arg3,
        void *arg4, void *arg5, void *arg6)
{
    FIXME("(%s, %p, %p, %p, %p, %p) stub\n", debugstr_w(key_name), arg2, arg3, arg4, arg5, arg6);
    if (!key_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcDecryptWithSymmetricGcmPopKey(LPCWSTR key_name, const BYTE *key_blob,
        DWORD key_blob_len, const BYTE *iv, DWORD iv_len, const BYTE *aad, DWORD aad_len,
        const BYTE *tag, DWORD tag_len, const BYTE *ciphertext, DWORD ciphertext_len,
        void *arg12, DWORD arg13, BYTE **plaintext, DWORD *plaintext_len, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p, %#lx) stub\n",
          debugstr_w(key_name), key_blob, key_blob_len, iv, iv_len, aad, aad_len,
          tag, tag_len, ciphertext, ciphertext_len, arg12, arg13, plaintext, plaintext_len, flags);
    if (plaintext) *plaintext = NULL;
    if (plaintext_len) *plaintext_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcDecryptWithSymmetricPopKey(LPCWSTR key_name, const BYTE *key_blob,
        DWORD key_blob_len, const BYTE *iv, DWORD iv_len, const BYTE *ciphertext,
        DWORD ciphertext_len, void *arg8, DWORD arg9, BYTE **plaintext,
        DWORD *plaintext_len, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p, %#lx) stub\n",
          debugstr_w(key_name), key_blob, key_blob_len, iv, iv_len, ciphertext,
          ciphertext_len, arg8, arg9, plaintext, plaintext_len, flags);
    if (plaintext) *plaintext = NULL;
    if (plaintext_len) *plaintext_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcDeleteSymmetricPopKeyTransportKey(LPCWSTR name, LPCWSTR arg2, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(name), debugstr_w(arg2), flags);
    if (!name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcDeleteTokenBindingAik(LPCWSTR name, LPCWSTR arg2, DWORD flags, DWORD arg4)
{
    FIXME("(%s, %s, %#lx, %#lx) stub\n", debugstr_w(name), debugstr_w(arg2), flags, arg4);
    if (!name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcEncryptWithSymmetricGcmPopKey(LPCWSTR key_name, const BYTE *key_blob,
        DWORD key_blob_len, const BYTE *iv, DWORD iv_len, const BYTE *aad, DWORD aad_len,
        const BYTE *plaintext, DWORD plaintext_len, BYTE *tag, DWORD tag_len,
        void *arg12, DWORD arg13, BYTE **ciphertext, DWORD *ciphertext_len, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p, %#lx) stub\n",
          debugstr_w(key_name), key_blob, key_blob_len, iv, iv_len, aad, aad_len,
          plaintext, plaintext_len, tag, tag_len, arg12, arg13, ciphertext, ciphertext_len, flags);
    if (ciphertext) *ciphertext = NULL;
    if (ciphertext_len) *ciphertext_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcEncryptWithSymmetricPopKey(LPCWSTR key_name, const BYTE *key_blob,
        DWORD key_blob_len, const BYTE *iv, DWORD iv_len, const BYTE *plaintext,
        DWORD plaintext_len, void *arg8, DWORD arg9, BYTE **ciphertext,
        DWORD *ciphertext_len, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p, %#lx) stub\n",
          debugstr_w(key_name), key_blob, key_blob_len, iv, iv_len, plaintext,
          plaintext_len, arg8, arg9, ciphertext, ciphertext_len, flags);
    if (ciphertext) *ciphertext = NULL;
    if (ciphertext_len) *ciphertext_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetPkcs7ChainBlobFromCertificateBlob(const BYTE *cert_blob, DWORD cert_len,
        BYTE **chain_blob, DWORD *chain_len, DWORD flags)
{
    FIXME("(%p, %lu, %p, %p, %#lx) stub\n", cert_blob, cert_len, chain_blob, chain_len, flags);
    if (!cert_blob || !cert_len || !chain_blob || !chain_len) return E_INVALIDARG;
    *chain_blob = NULL;
    *chain_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetSymmetricPopKeyTransportKey(LPCWSTR name, LPCWSTR arg2, void *arg3,
        DWORD arg4, void *arg5, void *arg6, void *arg7, void *arg8, void *arg9,
        void *arg10, DWORD flags)
{
    FIXME("(%s, %s, %p, %lu, %p, %p, %p, %p, %p, %p, %#lx) stub\n",
          debugstr_w(name), debugstr_w(arg2), arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetSymmetricPopKeyTransportKeyName(LPCWSTR arg1, LPCWSTR arg2, LPWSTR *out_name,
        void *arg4, DWORD arg5, DWORD flags)
{
    FIXME("(%s, %s, %p, %p, %lu, %#lx) stub\n", debugstr_w(arg1), debugstr_w(arg2), out_name, arg4, arg5, flags);
    if (out_name) *out_name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcGetTokenBindingAikName(LPCWSTR arg1, LPWSTR *out_name, void *arg3,
        DWORD arg4, DWORD flags)
{
    FIXME("(%s, %p, %p, %lu, %#lx) stub\n", debugstr_w(arg1), out_name, arg3, arg4, flags);
    if (out_name) *out_name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcImportSymmetricPopKey(LPCWSTR name, const BYTE *in_blob, DWORD in_len,
        const BYTE *arg4, DWORD arg5, BYTE **out_blob, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %#lx) stub\n",
          debugstr_w(name), in_blob, in_len, arg4, arg5, out_blob, flags);
    if (out_blob) *out_blob = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcRenewKeyAttestation(LPCWSTR key_name, void *arg2, void *arg3, DWORD flags)
{
    FIXME("(%s, %p, %p, %#lx) stub\n", debugstr_w(key_name), arg2, arg3, flags);
    if (!key_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcSignWithSymmetricPopKey(LPCWSTR key_name, const BYTE *key_blob,
        DWORD key_blob_len, const BYTE *data, DWORD data_len, void *arg6, DWORD arg7,
        BYTE **sig, DWORD *sig_len, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %lu, %p, %p, %#lx) stub\n",
          debugstr_w(key_name), key_blob, key_blob_len, data, data_len, arg6, arg7, sig, sig_len, flags);
    if (sig) *sig = NULL;
    if (sig_len) *sig_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI NgcVerifyWithSymmetricPopKey(LPCWSTR key_name, const BYTE *key_blob,
        DWORD key_blob_len, const BYTE *data, DWORD data_len, const BYTE *sig, DWORD sig_len,
        void *arg8, DWORD arg9, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %#lx) stub\n",
          debugstr_w(key_name), key_blob, key_blob_len, data, data_len, sig, sig_len, arg8, arg9, flags);
    return E_NOTIMPL;
}
