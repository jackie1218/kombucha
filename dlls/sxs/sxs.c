/*
 * sxs main
 *
 * Copyright 2007 EA Durbin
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

#include "windef.h"
#include "winbase.h"
#include "oleauto.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(sxs);

typedef struct _SXS_GUID_INFORMATION_CLR
{
    DWORD cbSize;
    DWORD dwFlags;
    PCWSTR pcwszRuntimeVersion;
    PCWSTR pcwszTypeName;
    PCWSTR pcwszAssemblyIdentity;
} SXS_GUID_INFORMATION_CLR, *PSXS_GUID_INFORMATION_CLR;

#define SXS_GUID_INFORMATION_CLR_FLAG_IS_SURROGATE 0x1
#define SXS_GUID_INFORMATION_CLR_FLAG_IS_CLASS     0x2

#define SXS_LOOKUP_CLR_GUID_USE_ACTCTX     0x00000001
#define SXS_LOOKUP_CLR_GUID_FIND_SURROGATE 0x00010000
#define SXS_LOOKUP_CLR_GUID_FIND_CLR_CLASS 0x00020000
#define SXS_LOOKUP_CLR_GUID_FIND_ANY       (SXS_LOOKUP_CLR_GUID_FIND_SURROGATE | SXS_LOOKUP_CLR_GUID_FIND_CLR_CLASS)

struct comclassredirect_data
{
    ULONG size;
    ULONG flags;
    DWORD model;
    GUID  clsid;
    GUID  alias;
    GUID  clsid2;
    GUID  tlbid;
    ULONG name_len;
    ULONG name_offset;
    ULONG progid_len;
    ULONG progid_offset;
    ULONG clrdata_len;
    ULONG clrdata_offset;
    DWORD miscstatus;
    DWORD miscstatuscontent;
    DWORD miscstatusthumbnail;
    DWORD miscstatusicon;
    DWORD miscstatusdocprint;
};

struct clrclass_data
{
    ULONG size;
    DWORD res[2];
    ULONG module_len;
    ULONG module_offset;
    ULONG name_len;
    ULONG name_offset;
    ULONG version_len;
    ULONG version_offset;
    DWORD res2[2];
};

struct clrsurrogate_data
{
    ULONG size;
    DWORD res;
    GUID  clsid;
    ULONG version_offset;
    ULONG version_len;
    ULONG name_offset;
    ULONG name_len;
};

BOOL WINAPI SxsLookupClrGuid(DWORD flags, GUID *clsid, HANDLE actctx, void *buffer, SIZE_T buffer_len,
                             SIZE_T *buffer_len_required)
{
    ACTCTX_SECTION_KEYED_DATA guid_info = { sizeof(ACTCTX_SECTION_KEYED_DATA) };
    ACTIVATION_CONTEXT_ASSEMBLY_DETAILED_INFORMATION *assembly_info = NULL;
    SIZE_T bytes_assembly_info;
    unsigned int len_version = 0, len_name, len_identity;
    const void *ptr_name, *ptr_version, *ptr_identity;
    SXS_GUID_INFORMATION_CLR *ret = buffer;
    BOOL retval = FALSE;
    char *ret_strings;
    ULONG_PTR cookie;

    TRACE("%#lx, %s, %p, %p, %Ix, %p.\n", flags, wine_dbgstr_guid(clsid), actctx,
          buffer, buffer_len, buffer_len_required);

    if (flags & SXS_LOOKUP_CLR_GUID_USE_ACTCTX)
    {
        if (!ActivateActCtx(actctx, &cookie))
        {
            WARN("Failed to activate context.\n");
            return FALSE;
        }
    }

    if (flags & SXS_LOOKUP_CLR_GUID_FIND_SURROGATE)
    {
        if ((retval = FindActCtxSectionGuid(FIND_ACTCTX_SECTION_KEY_RETURN_HACTCTX, NULL,
                ACTIVATION_CONTEXT_SECTION_CLR_SURROGATES, clsid, &guid_info)))
        {
            flags &= ~SXS_LOOKUP_CLR_GUID_FIND_CLR_CLASS;
        }
    }

    if (!retval && (flags & SXS_LOOKUP_CLR_GUID_FIND_CLR_CLASS))
    {
        if ((retval = FindActCtxSectionGuid(FIND_ACTCTX_SECTION_KEY_RETURN_HACTCTX, NULL,
                ACTIVATION_CONTEXT_SECTION_COM_SERVER_REDIRECTION, clsid, &guid_info)))
        {
            flags &= ~SXS_LOOKUP_CLR_GUID_FIND_SURROGATE;
        }
    }

    if (!retval)
    {
        SetLastError(ERROR_NOT_FOUND);
        goto out;
    }

    retval = QueryActCtxW(0, guid_info.hActCtx, &guid_info.ulAssemblyRosterIndex,
            AssemblyDetailedInformationInActivationContext, NULL, 0, &bytes_assembly_info);
    if (!retval && GetLastError() != ERROR_INSUFFICIENT_BUFFER)
    {
        goto out;
    }

    assembly_info = malloc(bytes_assembly_info);
    if (!(retval = QueryActCtxW(0, guid_info.hActCtx, &guid_info.ulAssemblyRosterIndex,
            AssemblyDetailedInformationInActivationContext, assembly_info,
            bytes_assembly_info, &bytes_assembly_info)))
    {
        goto out;
    }

    if (flags & SXS_LOOKUP_CLR_GUID_FIND_CLR_CLASS)
    {
        const struct comclassredirect_data *redirect_data = guid_info.lpData;
        const struct clrclass_data *class_data;

        class_data = (void *)((char *)redirect_data + redirect_data->clrdata_offset);
        ptr_name = (char *)class_data + class_data->name_offset;
        ptr_version = (char *)class_data + class_data->version_offset;
        len_name = class_data->name_len + sizeof(WCHAR);
        if (class_data->version_len)
            len_version = class_data->version_len + sizeof(WCHAR);
    }
    else
    {
        const struct clrsurrogate_data *surrogate = guid_info.lpData;
        ptr_name = (char *)surrogate + surrogate->name_offset;
        ptr_version = (char *)surrogate + surrogate->version_offset;
        len_name = surrogate->name_len + sizeof(WCHAR);
        if (surrogate->version_len)
            len_version = surrogate->version_len + sizeof(WCHAR);
    }

    ptr_identity = assembly_info->lpAssemblyEncodedAssemblyIdentity;
    len_identity = assembly_info->ulEncodedAssemblyIdentityLength + sizeof(WCHAR);

    *buffer_len_required = sizeof(*ret) + len_identity + len_version + len_name;
    if (!buffer || buffer_len < *buffer_len_required)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        retval = FALSE;
        goto out;
    }

    ret->cbSize = sizeof(*ret);
    ret->dwFlags = flags & SXS_LOOKUP_CLR_GUID_FIND_CLR_CLASS ? SXS_GUID_INFORMATION_CLR_FLAG_IS_CLASS :
            SXS_GUID_INFORMATION_CLR_FLAG_IS_SURROGATE;

    /* Copy strings into buffer */
    ret_strings = (char *)ret + sizeof(*ret);

    memcpy(ret_strings, ptr_identity, len_identity);
    ret->pcwszAssemblyIdentity = (WCHAR *)ret_strings;
    ret_strings += len_identity;

    memcpy(ret_strings, ptr_name, len_name);
    ret->pcwszTypeName = (WCHAR *)ret_strings;
    ret_strings += len_name;

    if (len_version > 0)
    {
        memcpy(ret_strings, ptr_version, len_version);
        ret->pcwszRuntimeVersion = (WCHAR *)ret_strings;
    }
    else
        ret->pcwszRuntimeVersion = NULL;

    SetLastError(0);

out:
    ReleaseActCtx(guid_info.hActCtx);

    if (flags & SXS_LOOKUP_CLR_GUID_USE_ACTCTX)
        DeactivateActCtx(0, cookie);

    free(assembly_info);
    return retval;
}

BOOL WINAPI SxsFindClrClassInformation(DWORD flags, GUID *clsid, HANDLE actctx,
                                       void *buffer, SIZE_T buffer_len, SIZE_T *buffer_len_required)
{
    return SxsLookupClrGuid(flags | SXS_LOOKUP_CLR_GUID_FIND_CLR_CLASS, clsid, actctx,
                            buffer, buffer_len, buffer_len_required);
}

BOOL WINAPI SxsFindClrSurrogateInformation(DWORD flags, GUID *clsid, HANDLE actctx,
                                           void *buffer, SIZE_T buffer_len, SIZE_T *buffer_len_required)
{
    return SxsLookupClrGuid(flags | SXS_LOOKUP_CLR_GUID_FIND_SURROGATE, clsid, actctx,
                            buffer, buffer_len, buffer_len_required);
}

BOOL WINAPI SxsBeginAssemblyInstall(DWORD flags, void *callback, void *context,
                                    void *impersonation_cb, void *impersonation_ctx, void **install_cookie)
{
    FIXME("(%#lx, %p, %p, %p, %p, %p) stub\n", flags, callback, context,
          impersonation_cb, impersonation_ctx, install_cookie);
    if (callback || context || impersonation_cb || !install_cookie)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *install_cookie = (void *)(ULONG_PTR)1;
    return TRUE;
}

BOOL WINAPI SxsEndAssemblyInstall(void *install_cookie, DWORD flags, void *reserved)
{
    FIXME("(%p, %#lx, %p) stub\n", install_cookie, flags, reserved);
    if (!install_cookie)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SxsGenerateActivationContext(void *params)
{
    FIXME("(%p) stub\n", params);
    if (!params)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SxsInstallW(void *install_info)
{
    FIXME("(%p) stub\n", install_info);
    if (!install_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SxsUninstallW(void *uninstall_info, DWORD *disposition)
{
    FIXME("(%p, %p) stub\n", uninstall_info, disposition);
    if (disposition) *disposition = 0;
    if (!uninstall_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SxsProbeAssemblyInstallation(DWORD flags, const WCHAR *identity, DWORD *disposition)
{
    FIXME("(%#lx, %s, %p) stub\n", flags, debugstr_w(identity), disposition);
    if (!identity || !disposition)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *disposition = 0;
    return TRUE;
}

BOOL WINAPI SxsQueryManifestInformation(DWORD flags, const WCHAR *source, DWORD info_class,
                                        DWORD sub_flags, SIZE_T buffer_size, void *buffer,
                                        SIZE_T *written_or_required)
{
    FIXME("(%#lx, %s, %lu, %#lx, %Iu, %p, %p) stub\n", flags, debugstr_w(source),
          info_class, sub_flags, buffer_size, buffer, written_or_required);
    if (written_or_required) *written_or_required = 0;
    if (!source)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

void WINAPI SxsRunDllInstallAssembly(HWND hwnd, HINSTANCE hinst, char *cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, hinst, debugstr_a(cmdline), cmdshow);
}

void WINAPI SxsRunDllInstallAssemblyW(HWND hwnd, HINSTANCE hinst, WCHAR *cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
}

HRESULT WINAPI SxsOleAut32MapConfiguredClsidToReferenceClsid(const GUID *configured, GUID *reference)
{
    TRACE("(%s, %p)\n", debugstr_guid(configured), reference);
    if (!configured || !reference) return E_INVALIDARG;
    *reference = *configured;
    return S_OK;
}

HRESULT WINAPI SxsOleAut32MapReferenceClsidToConfiguredClsid(const GUID *reference, GUID *configured)
{
    TRACE("(%s, %p)\n", debugstr_guid(reference), configured);
    if (!reference || !configured) return E_INVALIDARG;
    *configured = *reference;
    return S_OK;
}

HRESULT WINAPI SxsOleAut32MapIIDOrCLSIDToTypeLibrary(const GUID *iid, GUID *tlbid)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(iid), tlbid);
    if (!iid || !tlbid) return E_INVALIDARG;
    return E_NOINTERFACE;
}

HRESULT WINAPI SxsOleAut32MapIIDToProxyStubCLSID(const GUID *iid, GUID *ps_clsid)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(iid), ps_clsid);
    if (!iid || !ps_clsid) return E_INVALIDARG;
    return E_NOINTERFACE;
}

HRESULT WINAPI SxsOleAut32MapIIDToTLBPath(const GUID *iid, DWORD flags, WCHAR *path, DWORD *len)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_guid(iid), flags, path, len);
    if (!iid || !len) return E_INVALIDARG;
    *len = 0;
    return TYPE_E_LIBNOTREGISTERED;
}

HRESULT WINAPI SxsOleAut32RedirectTypeLibrary(const WCHAR *filename, LCID lcid, const GUID *libid,
                                              WORD major, WORD minor, DWORD flags, BSTR *out_path)
{
    FIXME("(%s, %#lx, %s, %u.%u, %#lx, %p) stub\n", debugstr_w(filename), lcid,
          debugstr_guid(libid), major, minor, flags, out_path);
    if (out_path) *out_path = NULL;
    return TYPE_E_LIBNOTREGISTERED;
}
