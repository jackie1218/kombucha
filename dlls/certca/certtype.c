/*
 * Certificate Authority & Certificate Templates API (certca.dll)
 * Certificate Template (HCERTTYPE) management APIs (ordinals 433..471)
 *
 * Copyright 2026 Kombucha Contributors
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

#include "certca_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(certca);

HRESULT WINAPI CAEnumCertTypes(DWORD flags, HCERTTYPE *cert_type)
{
    FIXME("(%#lx, %p) stub\n", flags, cert_type);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    return S_OK;
}

HRESULT WINAPI CAEnumCertTypesEx(const WCHAR *scope, DWORD flags, HCERTTYPE *cert_type)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(scope), flags, cert_type);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    return S_OK;
}

HRESULT WINAPI CAFindCertTypeByName(const WCHAR *name, HCAINFO ca_info, DWORD flags,
                                    HCERTTYPE *cert_type)
{
    FIXME("(%s, %p, %#lx, %p) stub\n", debugstr_w(name), ca_info, flags, cert_type);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    if (!name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI CACreateCertType(const WCHAR *name, const WCHAR *scope, DWORD flags,
                                HCERTTYPE *cert_type)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", debugstr_w(name), debugstr_w(scope), flags, cert_type);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    if (!name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAUpdateCertType(HCERTTYPE cert_type)
{
    FIXME("(%p) stub\n", cert_type);
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAUpdateCertTypeEx(HCERTTYPE cert_type, DWORD flags, void *reserved)
{
    FIXME("(%p, %#lx, %p) stub\n", cert_type, flags, reserved);
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CADeleteCertType(HCERTTYPE cert_type)
{
    FIXME("(%p) stub\n", cert_type);
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CADeleteCertTypeEx(HCERTTYPE cert_type, DWORD flags, void *reserved)
{
    FIXME("(%p, %#lx, %p) stub\n", cert_type, flags, reserved);
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CACloneCertType(HCERTTYPE src_type, const WCHAR *new_name,
                               const WCHAR *friendly_name, void *ldap_handle,
                               DWORD flags, HCERTTYPE *new_type)
{
    FIXME("(%p, %s, %s, %p, %#lx, %p) stub\n", src_type, debugstr_w(new_name),
          debugstr_w(friendly_name), ldap_handle, flags, new_type);
    if (!new_type) return E_POINTER;
    *new_type = NULL;
    if (!src_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAEnumNextCertType(HCERTTYPE prev_type, HCERTTYPE *cert_type)
{
    struct certca_type *ct = prev_type;

    TRACE("(%p, %p)\n", prev_type, cert_type);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    if (!ct || ct->magic != CERTCA_TYPE_MAGIC) return E_HANDLE;
    *cert_type = ct->next;
    return S_OK;
}

DWORD WINAPI CACountCertTypes(HCERTTYPE cert_type)
{
    struct certca_type *ct = cert_type;
    DWORD count = 0;

    TRACE("(%p)\n", cert_type);
    while (ct && ct->magic == CERTCA_TYPE_MAGIC)
    {
        count++;
        ct = ct->next;
    }
    return count;
}

HRESULT WINAPI CACloseCertType(HCERTTYPE cert_type)
{
    struct certca_type *ct = cert_type;

    TRACE("(%p)\n", cert_type);
    if (!ct || ct->magic != CERTCA_TYPE_MAGIC) return E_HANDLE;
    ct->magic = 0;
    LocalFree(ct->name);
    LocalFree(ct);
    return S_OK;
}

HRESULT WINAPI CAGetCertTypeProperty(HCERTTYPE cert_type, const WCHAR *prop_name, WCHAR ***values)
{
    FIXME("(%p, %s, %p) stub\n", cert_type, debugstr_w(prop_name), values);
    if (!values) return E_POINTER;
    *values = NULL;
    if (!cert_type) return E_HANDLE;
    if (!prop_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCertTypePropertyEx(HCERTTYPE cert_type, const WCHAR *prop_name, void *value)
{
    FIXME("(%p, %s, %p) stub\n", cert_type, debugstr_w(prop_name), value);
    if (!cert_type) return E_HANDLE;
    if (!prop_name || !value) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CASetCertTypeProperty(HCERTTYPE cert_type, const WCHAR *prop_name, WCHAR **values)
{
    FIXME("(%p, %s, %p) stub\n", cert_type, debugstr_w(prop_name), values);
    if (!cert_type) return E_HANDLE;
    if (!prop_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CASetCertTypePropertyEx(HCERTTYPE cert_type, const WCHAR *prop_name, void *value)
{
    FIXME("(%p, %s, %p) stub\n", cert_type, debugstr_w(prop_name), value);
    if (!cert_type) return E_HANDLE;
    if (!prop_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CADCSetCertTypePropertyEx(HCERTTYPE cert_type, const WCHAR *dc_name,
                                         const WCHAR *prop_name, void *value)
{
    FIXME("(%p, %s, %s, %p) stub\n", cert_type, debugstr_w(dc_name), debugstr_w(prop_name), value);
    if (!cert_type) return E_HANDLE;
    if (!prop_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAFreeCertTypeProperty(HCERTTYPE cert_type, WCHAR **values)
{
    TRACE("(%p, %p)\n", cert_type, values);
    if (values)
        LocalFree(values);
    return S_OK;
}

HRESULT WINAPI CAGetCertTypeExtensions(HCERTTYPE cert_type, PCERT_EXTENSIONS *extensions)
{
    FIXME("(%p, %p) stub\n", cert_type, extensions);
    if (!extensions) return E_POINTER;
    *extensions = NULL;
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCertTypeExtensionsEx(HCERTTYPE cert_type, DWORD flags, void *param,
                                         PCERT_EXTENSIONS *extensions)
{
    FIXME("(%p, %#lx, %p, %p) stub\n", cert_type, flags, param, extensions);
    if (!extensions) return E_POINTER;
    *extensions = NULL;
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAFreeCertTypeExtensions(HCERTTYPE cert_type, PCERT_EXTENSIONS extensions)
{
    TRACE("(%p, %p)\n", cert_type, extensions);
    if (extensions)
        LocalFree(extensions);
    return S_OK;
}

HRESULT WINAPI CASetCertTypeExtension(HCERTTYPE cert_type, const WCHAR *ext_id,
                                      DWORD flags, void *ext_val)
{
    FIXME("(%p, %s, %#lx, %p) stub\n", cert_type, debugstr_w(ext_id), flags, ext_val);
    if (!cert_type) return E_HANDLE;
    if (!ext_id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCertTypeKeySpec(HCERTTYPE cert_type, DWORD *key_spec)
{
    struct certca_type *ct = cert_type;

    TRACE("(%p, %p)\n", cert_type, key_spec);
    if (!key_spec) return E_POINTER;
    *key_spec = 0;
    if (!ct || ct->magic != CERTCA_TYPE_MAGIC) return E_HANDLE;
    *key_spec = ct->key_spec;
    return S_OK;
}

HRESULT WINAPI CASetCertTypeKeySpec(HCERTTYPE cert_type, DWORD key_spec)
{
    struct certca_type *ct = cert_type;

    TRACE("(%p, %lu)\n", cert_type, key_spec);
    if (!ct || ct->magic != CERTCA_TYPE_MAGIC) return E_HANDLE;
    ct->key_spec = key_spec;
    return S_OK;
}

HRESULT WINAPI CAGetCertTypeExpiration(HCERTTYPE cert_type, FILETIME *expiration, FILETIME *overlap)
{
    FIXME("(%p, %p, %p) stub\n", cert_type, expiration, overlap);
    if (expiration) memset(expiration, 0, sizeof(*expiration));
    if (overlap) memset(overlap, 0, sizeof(*overlap));
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CASetCertTypeExpiration(HCERTTYPE cert_type, FILETIME *expiration, FILETIME *overlap)
{
    FIXME("(%p, %p, %p) stub\n", cert_type, expiration, overlap);
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCertTypeFlags(HCERTTYPE cert_type, DWORD *flags)
{
    struct certca_type *ct = cert_type;

    TRACE("(%p, %p)\n", cert_type, flags);
    if (!flags) return E_POINTER;
    *flags = 0;
    if (!ct || ct->magic != CERTCA_TYPE_MAGIC) return E_HANDLE;
    *flags = ct->flags;
    return S_OK;
}

HRESULT WINAPI CAGetCertTypeFlagsEx(HCERTTYPE cert_type, DWORD option, DWORD *flags)
{
    FIXME("(%p, %#lx, %p) stub\n", cert_type, option, flags);
    if (!flags) return E_POINTER;
    *flags = 0;
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CASetCertTypeFlags(HCERTTYPE cert_type, DWORD flags)
{
    struct certca_type *ct = cert_type;

    TRACE("(%p, %#lx)\n", cert_type, flags);
    if (!ct || ct->magic != CERTCA_TYPE_MAGIC) return E_HANDLE;
    ct->flags = flags;
    return S_OK;
}

HRESULT WINAPI CASetCertTypeFlagsEx(HCERTTYPE cert_type, DWORD option, DWORD flags)
{
    FIXME("(%p, %#lx, %#lx) stub\n", cert_type, option, flags);
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAInstallDefaultCertType(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return E_NOTIMPL;
}

HRESULT WINAPI CAInstallDefaultCertTypeEx(const WCHAR *scope, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(scope), flags);
    return E_NOTIMPL;
}

BOOL WINAPI CAIsCertTypeCurrent(DWORD flags, const WCHAR *cert_type)
{
    FIXME("(%#lx, %s) stub\n", flags, debugstr_w(cert_type));
    return FALSE;
}

BOOL WINAPI CAIsCertTypeCurrentEx(const WCHAR *scope, DWORD flags, const WCHAR *cert_type)
{
    FIXME("(%s, %#lx, %s) stub\n", debugstr_w(scope), flags, debugstr_w(cert_type));
    return FALSE;
}

HRESULT WINAPI CACertTypeGetSecurity(HCERTTYPE cert_type, PSECURITY_DESCRIPTOR *sd)
{
    FIXME("(%p, %p) stub\n", cert_type, sd);
    if (!sd) return E_POINTER;
    *sd = NULL;
    if (!cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CACertTypeSetSecurity(HCERTTYPE cert_type, PSECURITY_DESCRIPTOR sd)
{
    FIXME("(%p, %p) stub\n", cert_type, sd);
    if (!cert_type) return E_HANDLE;
    if (!sd) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CACertTypeAccessCheck(HCERTTYPE cert_type, HANDLE client_token)
{
    FIXME("(%p, %p) stub\n", cert_type, client_token);
    if (!cert_type) return E_HANDLE;
    return E_ACCESSDENIED;
}

HRESULT WINAPI CACertTypeAccessCheckEx(HCERTTYPE cert_type, HANDLE client_token, DWORD option)
{
    FIXME("(%p, %p, %#lx) stub\n", cert_type, client_token, option);
    if (!cert_type) return E_HANDLE;
    return E_ACCESSDENIED;
}

HRESULT WINAPI CACertTypeAuthzAccessCheck(HCERTTYPE cert_type, void *authz_ctx, DWORD option)
{
    FIXME("(%p, %p, %#lx) stub\n", cert_type, authz_ctx, option);
    if (!cert_type) return E_HANDLE;
    return E_ACCESSDENIED;
}
