/*
 * Certificate Authority & Certificate Templates API (certca.dll)
 * CA info, OID, auto-enrollment, and certificate filter functions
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

/* =========================================================================
 * Certification Authority (HCAINFO) APIs (ordinals 401..432)
 * ========================================================================= */

HRESULT WINAPI CAFindByName(const WCHAR *ca_name, const WCHAR *scope, DWORD flags, HCAINFO *ca_info)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", debugstr_w(ca_name), debugstr_w(scope), flags, ca_info);
    if (!ca_info) return E_POINTER;
    *ca_info = NULL;
    if (!ca_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI CAFindByCertType(const WCHAR *cert_type, const WCHAR *scope, DWORD flags,
                                HCAINFO *ca_info)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", debugstr_w(cert_type), debugstr_w(scope), flags, ca_info);
    if (!ca_info) return E_POINTER;
    *ca_info = NULL;
    if (!cert_type) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI CAFindByIssuerDN(const CERT_NAME_BLOB *issuer_dn, const WCHAR *scope, DWORD flags,
                                HCAINFO *ca_info)
{
    FIXME("(%p, %s, %#lx, %p) stub\n", issuer_dn, debugstr_w(scope), flags, ca_info);
    if (!ca_info) return E_POINTER;
    *ca_info = NULL;
    if (!issuer_dn) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI CAEnumFirstCA(const WCHAR *scope, DWORD flags, HCAINFO *ca_info)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(scope), flags, ca_info);
    if (!ca_info) return E_POINTER;
    *ca_info = NULL;
    return S_OK;
}

HRESULT WINAPI CAEnumNextCA(HCAINFO prev_ca, HCAINFO *ca_info)
{
    struct certca_info *ca = prev_ca;

    TRACE("(%p, %p)\n", prev_ca, ca_info);
    if (!ca_info) return E_POINTER;
    *ca_info = NULL;
    if (!ca || ca->magic != CERTCA_INFO_MAGIC) return E_HANDLE;
    *ca_info = ca->next;
    return S_OK;
}

HRESULT WINAPI CACreateNewCA(const WCHAR *ca_name, const WCHAR *scope, DWORD flags, HCAINFO *ca_info)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", debugstr_w(ca_name), debugstr_w(scope), flags, ca_info);
    if (!ca_info) return E_POINTER;
    *ca_info = NULL;
    if (!ca_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAUpdateCA(HCAINFO ca_info)
{
    FIXME("(%p) stub\n", ca_info);
    if (!ca_info) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAUpdateCAEx(HCAINFO ca_info, DWORD flags, void *reserved)
{
    FIXME("(%p, %#lx, %p) stub\n", ca_info, flags, reserved);
    if (!ca_info) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CADeleteCA(HCAINFO ca_info)
{
    FIXME("(%p) stub\n", ca_info);
    if (!ca_info) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CADeleteCAEx(HCAINFO ca_info, DWORD flags, void *reserved)
{
    FIXME("(%p, %#lx, %p) stub\n", ca_info, flags, reserved);
    if (!ca_info) return E_HANDLE;
    return E_NOTIMPL;
}

DWORD WINAPI CACountCAs(HCAINFO ca_info)
{
    struct certca_info *ca = ca_info;
    DWORD count = 0;

    TRACE("(%p)\n", ca_info);
    while (ca && ca->magic == CERTCA_INFO_MAGIC)
    {
        count++;
        ca = ca->next;
    }
    return count;
}

HRESULT WINAPI CACloseCA(HCAINFO ca_info)
{
    struct certca_info *ca = ca_info;

    TRACE("(%p)\n", ca_info);
    if (!ca) return E_HANDLE;
    if (ca->magic != CERTCA_INFO_MAGIC) return E_HANDLE;
    ca->magic = 0;
    LocalFree(ca->dn);
    LocalFree(ca);
    return S_OK;
}

HRESULT WINAPI CAGetCAProperty(HCAINFO ca_info, const WCHAR *prop_name, WCHAR ***values)
{
    FIXME("(%p, %s, %p) stub\n", ca_info, debugstr_w(prop_name), values);
    if (!values) return E_POINTER;
    *values = NULL;
    if (!ca_info) return E_HANDLE;
    if (!prop_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAFreeCAProperty(HCAINFO ca_info, WCHAR **values)
{
    TRACE("(%p, %p)\n", ca_info, values);
    if (values)
        LocalFree(values);
    return S_OK;
}

HRESULT WINAPI CASetCAProperty(HCAINFO ca_info, const WCHAR *prop_name, WCHAR **values)
{
    FIXME("(%p, %s, %p) stub\n", ca_info, debugstr_w(prop_name), values);
    if (!ca_info) return E_HANDLE;
    if (!prop_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCACertificate(HCAINFO ca_info, PCCERT_CONTEXT *cert)
{
    FIXME("(%p, %p) stub\n", ca_info, cert);
    if (!cert) return E_POINTER;
    *cert = NULL;
    if (!ca_info) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CASetCACertificate(HCAINFO ca_info, PCCERT_CONTEXT cert)
{
    FIXME("(%p, %p) stub\n", ca_info, cert);
    if (!ca_info) return E_HANDLE;
    if (!cert) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCAExpiration(HCAINFO ca_info, DWORD *expiration, DWORD *units)
{
    FIXME("(%p, %p, %p) stub\n", ca_info, expiration, units);
    if (!ca_info) return E_HANDLE;
    if (!expiration || !units) return E_POINTER;
    *expiration = 0;
    *units = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI CASetCAExpiration(HCAINFO ca_info, DWORD expiration, DWORD units)
{
    FIXME("(%p, %lu, %lu) stub\n", ca_info, expiration, units);
    if (!ca_info) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCASecurity(HCAINFO ca_info, PSECURITY_DESCRIPTOR *sd)
{
    FIXME("(%p, %p) stub\n", ca_info, sd);
    if (!sd) return E_POINTER;
    *sd = NULL;
    if (!ca_info) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CASetCASecurity(HCAINFO ca_info, PSECURITY_DESCRIPTOR sd)
{
    FIXME("(%p, %p) stub\n", ca_info, sd);
    if (!ca_info) return E_HANDLE;
    if (!sd) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAAccessCheck(HCAINFO ca_info, HANDLE client_token)
{
    FIXME("(%p, %p) stub\n", ca_info, client_token);
    if (!ca_info) return E_HANDLE;
    return E_ACCESSDENIED;
}

HRESULT WINAPI CAAccessCheckEx(HCAINFO ca_info, HANDLE client_token, DWORD option)
{
    FIXME("(%p, %p, %#lx) stub\n", ca_info, client_token, option);
    if (!ca_info) return E_HANDLE;
    return E_ACCESSDENIED;
}

HRESULT WINAPI CAEnumCertTypesForCA(HCAINFO ca_info, DWORD flags, HCERTTYPE *cert_type)
{
    FIXME("(%p, %#lx, %p) stub\n", ca_info, flags, cert_type);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    return S_OK;
}

HRESULT WINAPI CAEnumCertTypesForCAEx(HCAINFO ca_info, const WCHAR *scope, DWORD flags,
                                      HCERTTYPE *cert_type)
{
    FIXME("(%p, %s, %#lx, %p) stub\n", ca_info, debugstr_w(scope), flags, cert_type);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    return S_OK;
}

HRESULT WINAPI CAAddCACertificateType(HCAINFO ca_info, HCERTTYPE cert_type)
{
    FIXME("(%p, %p) stub\n", ca_info, cert_type);
    if (!ca_info || !cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAAddCACertificateTypeEx(HCAINFO ca_info, HCERTTYPE cert_type, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", ca_info, cert_type, flags);
    if (!ca_info || !cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CARemoveCACertificateType(HCAINFO ca_info, HCERTTYPE cert_type)
{
    FIXME("(%p, %p) stub\n", ca_info, cert_type);
    if (!ca_info || !cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CARemoveCACertificateTypeEx(HCAINFO ca_info, HCERTTYPE cert_type, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", ca_info, cert_type, flags);
    if (!ca_info || !cert_type) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CAGetCAFlags(HCAINFO ca_info, DWORD *flags)
{
    struct certca_info *ca = ca_info;

    TRACE("(%p, %p)\n", ca_info, flags);
    if (!flags) return E_POINTER;
    *flags = 0;
    if (!ca || ca->magic != CERTCA_INFO_MAGIC) return E_HANDLE;
    *flags = ca->flags;
    return S_OK;
}

HRESULT WINAPI CASetCAFlags(HCAINFO ca_info, DWORD flags)
{
    struct certca_info *ca = ca_info;

    TRACE("(%p, %#lx)\n", ca_info, flags);
    if (!ca || ca->magic != CERTCA_INFO_MAGIC) return E_HANDLE;
    ca->flags = flags;
    return S_OK;
}

const WCHAR *WINAPI CAGetDN(HCAINFO ca_info)
{
    struct certca_info *ca = ca_info;

    TRACE("(%p)\n", ca_info);
    if (!ca || ca->magic != CERTCA_INFO_MAGIC) return NULL;
    return ca->dn;
}

/* =========================================================================
 * OID, Query, and Auto-Enrollment APIs (ordinals 472..492)
 * ========================================================================= */

HRESULT WINAPI CAOIDCreateNew(DWORD type, DWORD flag, WCHAR **new_oid)
{
    FIXME("(%lu, %#lx, %p) stub\n", type, flag, new_oid);
    if (!new_oid) return E_POINTER;
    *new_oid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDCreateNewEx(DWORD type, DWORD flag, const WCHAR *scope, WCHAR **new_oid)
{
    FIXME("(%lu, %#lx, %s, %p) stub\n", type, flag, debugstr_w(scope), new_oid);
    if (!new_oid) return E_POINTER;
    *new_oid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDSetProperty(const WCHAR *oid, DWORD prop_id, void *prop_val)
{
    FIXME("(%s, %lu, %p) stub\n", debugstr_w(oid), prop_id, prop_val);
    if (!oid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDSetPropertyEx(const WCHAR *oid, DWORD prop_id, void *prop_val,
                                  const WCHAR *scope, DWORD flags)
{
    FIXME("(%s, %lu, %p, %s, %#lx) stub\n", debugstr_w(oid), prop_id, prop_val,
          debugstr_w(scope), flags);
    if (!oid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDAdd(DWORD type, DWORD flag, const WCHAR *oid)
{
    FIXME("(%lu, %#lx, %s) stub\n", type, flag, debugstr_w(oid));
    if (!oid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDAddEx(DWORD type, DWORD flag, const WCHAR *oid, const WCHAR *scope)
{
    FIXME("(%lu, %#lx, %s, %s) stub\n", type, flag, debugstr_w(oid), debugstr_w(scope));
    if (!oid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDDelete(const WCHAR *oid)
{
    FIXME("(%s) stub\n", debugstr_w(oid));
    if (!oid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDDeleteEx(const WCHAR *oid, const WCHAR *scope, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(oid), debugstr_w(scope), flags);
    if (!oid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDGetProperty(const WCHAR *oid, DWORD prop_id, void *prop_val)
{
    FIXME("(%s, %lu, %p) stub\n", debugstr_w(oid), prop_id, prop_val);
    if (!oid || !prop_val) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI CAOIDGetPropertyEx(const WCHAR *oid, DWORD prop_id, void *prop_val,
                                  const WCHAR *scope, DWORD flags)
{
    FIXME("(%s, %lu, %p, %s, %#lx) stub\n", debugstr_w(oid), prop_id, prop_val,
          debugstr_w(scope), flags);
    if (!oid || !prop_val) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI CAOIDFreeProperty(void *prop_val)
{
    TRACE("(%p)\n", prop_val);
    if (prop_val)
        LocalFree(prop_val);
    return S_OK;
}

HRESULT WINAPI CAOIDGetLdapURL(DWORD type, DWORD flag, WCHAR **url)
{
    FIXME("(%lu, %#lx, %p) stub\n", type, flag, url);
    if (!url) return E_POINTER;
    *url = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CAOIDFreeLdapURL(const WCHAR *url)
{
    TRACE("(%s)\n", debugstr_w(url));
    if (url)
        LocalFree((void *)url);
    return S_OK;
}

HRESULT WINAPI CACertTypeRegisterQuery(DWORD flags, void *reserved, HCERTTYPE *query)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, reserved, query);
    if (!query) return E_POINTER;
    *query = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CACertTypeQuery(HCERTTYPE query, DWORD *change_seq)
{
    FIXME("(%p, %p) stub\n", query, change_seq);
    if (change_seq) *change_seq = 0;
    if (!query) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI CACertTypeUnregisterQuery(HCERTTYPE query)
{
    FIXME("(%p) stub\n", query);
    if (!query) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI CACreateLocalAutoEnrollmentObject(const WCHAR *cert_type, WCHAR **ca_list,
                                                 const CERT_SYSTEM_STORE_RELOCATE_PARA *store_info,
                                                 DWORD flags)
{
    FIXME("(%s, %p, %p, %#lx) stub\n", debugstr_w(cert_type), ca_list, store_info, flags);
    if (!cert_type) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CADeleteLocalAutoEnrollmentObject(const WCHAR *cert_type, WCHAR **ca_list,
                                                 const CERT_SYSTEM_STORE_RELOCATE_PARA *store_info,
                                                 DWORD flags)
{
    FIXME("(%s, %p, %p, %#lx) stub\n", debugstr_w(cert_type), ca_list, store_info, flags);
    if (!cert_type) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CACreateAutoEnrollmentObjectEx(const WCHAR *type, const WCHAR *object,
                                              void *info, void *store_info,
                                              DWORD store_flags, DWORD flags, void *reserved)
{
    FIXME("(%s, %s, %p, %p, %#lx, %#lx, %p) stub\n", debugstr_w(type), debugstr_w(object),
          info, store_info, store_flags, flags, reserved);
    return E_NOTIMPL;
}

HRESULT WINAPI CAEnumCertTypesEx2(const WCHAR *scope, DWORD flags, void *ldap_handle,
                                  HCERTTYPE *cert_type, void *reserved)
{
    FIXME("(%s, %#lx, %p, %p, %p) stub\n", debugstr_w(scope), flags, ldap_handle,
          cert_type, reserved);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    return S_OK;
}

HRESULT WINAPI CAFindCertTypeByName2(const WCHAR *cert_type_name, HCAINFO ca_info, DWORD flags,
                                     void *ldap_handle, HCERTTYPE *cert_type, void *reserved)
{
    FIXME("(%s, %p, %#lx, %p, %p, %p) stub\n", debugstr_w(cert_type_name), ca_info,
          flags, ldap_handle, cert_type, reserved);
    if (!cert_type) return E_POINTER;
    *cert_type = NULL;
    if (!cert_type_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

/* =========================================================================
 * CC Certificate Filter & Name List APIs (ordinals 860..864)
 * ========================================================================= */

HRESULT WINAPI CCFindCertificateBuildFilter(const void *criteria, void **filter)
{
    FIXME("(%p, %p) stub\n", criteria, filter);
    if (!filter) return E_POINTER;
    *filter = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CCFindCertificateFreeFilter(void *filter)
{
    TRACE("(%p)\n", filter);
    if (filter)
        LocalFree(filter);
    return S_OK;
}

HRESULT WINAPI CCFindCertificateFromFilter(HCERTSTORE store, const void *filter,
                                           PCCERT_CONTEXT *cert)
{
    FIXME("(%p, %p, %p) stub\n", store, filter, cert);
    if (!cert) return E_POINTER;
    *cert = NULL;
    return HRESULT_FROM_WIN32(CRYPT_E_NOT_FOUND);
}

HRESULT WINAPI CCGetCertNameList(PCCERT_CONTEXT cert, DWORD flags, DWORD name_type,
                                 WCHAR ***name_list, DWORD *count)
{
    FIXME("(%p, %#lx, %lu, %p, %p) stub\n", cert, flags, name_type, name_list, count);
    if (name_list) *name_list = NULL;
    if (count) *count = 0;
    if (!cert) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CCFreeStringArray(WCHAR **strings)
{
    TRACE("(%p)\n", strings);
    if (strings)
        LocalFree(strings);
    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
