/*
 * Netlogon Service Library (netlogon.dll)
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(netlogon);

DWORD WINAPI DsrGetDcNameEx2(const WCHAR *computer_name, const WCHAR *account_name,
        ULONG allowable_account_control_bits, const WCHAR *domain_name, const GUID *domain_guid,
        const WCHAR *site_name, ULONG flags, void **dc_info)
{
    FIXME("(%s, %s, %#lx, %s, %s, %s, %#lx, %p) stub\n", debugstr_w(computer_name),
          debugstr_w(account_name), allowable_account_control_bits, debugstr_w(domain_name),
          debugstr_guid(domain_guid), debugstr_w(site_name), flags, dc_info);
    if (dc_info) *dc_info = NULL;
    return ERROR_NO_SUCH_DOMAIN;
}

NTSTATUS WINAPI I_NetLogonAddressToSiteName(void *socket_address, WCHAR **site_name)
{
    FIXME("(%p, %p) stub\n", socket_address, site_name);
    if (site_name) *site_name = NULL;
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonAppendChangeLog(void *handle, void *buffer, DWORD buffer_size)
{
    FIXME("(%p, %p, %lu) stub\n", handle, buffer, buffer_size);
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonCloseChangeLog(void *handle, BOOL commit)
{
    FIXME("(%p, %d) stub\n", handle, commit);
    return STATUS_NETLOGON_NOT_STARTED;
}

void WINAPI I_NetLogonFree(void *buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer) HeapFree(GetProcessHeap(), 0, buffer);
}

NTSTATUS WINAPI I_NetLogonGetAuthDataEx(const WCHAR *domain_name, const WCHAR *account_name,
        DWORD flags, const WCHAR *computer_name, const WCHAR *reserved, void *p6, void *p7,
        void *p8, void *p9, void *p10, void *p11)
{
    FIXME("(%s, %s, %#lx, %s, ...) stub\n", debugstr_w(domain_name), debugstr_w(account_name),
          flags, debugstr_w(computer_name));
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonGetSerialNumber(DWORD db_index, void *domain_sid,
        LARGE_INTEGER *serial_number)
{
    FIXME("(%lu, %p, %p) stub\n", db_index, domain_sid, serial_number);
    if (serial_number) serial_number->QuadPart = 0;
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonLdapLookupEx(void *filter, void *sock_addr, void **response,
        DWORD *response_size)
{
    FIXME("(%p, %p, %p, %p) stub\n", filter, sock_addr, response, response_size);
    if (response) *response = NULL;
    if (response_size) *response_size = 0;
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonMixedDomain(BOOL *mixed_domain)
{
    FIXME("(%p) stub\n", mixed_domain);
    if (mixed_domain) *mixed_domain = FALSE;
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonNewChangeLog(void **handle)
{
    FIXME("(%p) stub\n", handle);
    if (handle) *handle = NULL;
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonReadChangeLog(void *in_ctx, void *out_ctx, DWORD preferred_max_size,
        void *changelog_buf, DWORD *changelog_bytes, void *new_ctx, DWORD *flags)
{
    FIXME("(%p, %p, %lu, %p, %p, %p, %p) stub\n", in_ctx, out_ctx, preferred_max_size,
          changelog_buf, changelog_bytes, new_ctx, flags);
    if (changelog_bytes) *changelog_bytes = 0;
    if (flags) *flags = 0;
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetLogonSendToSamOnDc(const WCHAR *domain, const WCHAR *computer,
        BYTE *opaque_buffer, DWORD buffer_size)
{
    FIXME("(%s, %s, %p, %lu) stub\n", debugstr_w(domain), debugstr_w(computer),
          opaque_buffer, buffer_size);
    return STATUS_NETLOGON_NOT_STARTED;
}

BOOL WINAPI I_NetLogonSetServiceBits(DWORD service_bits_of_interest, DWORD service_bits)
{
    FIXME("(%#lx, %#lx) stub\n", service_bits_of_interest, service_bits);
    return TRUE;
}

NTSTATUS WINAPI I_NetNotifyDelta(DWORD db_type, DWORD serial_low, DWORD serial_high,
        DWORD delta_type, void *object_rid, void *object_sid, DWORD object_name_len,
        void *object_name, DWORD replicate_immediately, void *delta_data)
{
    FIXME("(%lu, %lu, %lu, %lu, ...) stub\n", db_type, serial_low, serial_high, delta_type);
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetNotifyDsChange(DWORD change_type)
{
    FIXME("(%lu) stub\n", change_type);
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetNotifyMachineAccount(DWORD object_rid, void *account_name,
        DWORD old_uac, DWORD new_uac, void *domain_sid)
{
    FIXME("(%lu, %p, %#lx, %#lx, %p) stub\n", object_rid, account_name, old_uac, new_uac, domain_sid);
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetNotifyNetlogonDllHandle(HMODULE *dll_handle)
{
    FIXME("(%p) stub\n", dll_handle);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI I_NetNotifyNtdsDsaDeletion(const WCHAR *dns_host_name, const GUID *dsa_guid,
        const GUID *domain_guid, BOOL force)
{
    FIXME("(%s, %s, %s, %d) stub\n", debugstr_w(dns_host_name), debugstr_guid(dsa_guid),
          debugstr_guid(domain_guid), force);
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetNotifyRole(DWORD role)
{
    FIXME("(%lu) stub\n", role);
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI I_NetNotifyTrustedDomain(void *domain_sid, void *domain_name, BOOL deleted)
{
    FIXME("(%p, %p, %d) stub\n", domain_sid, domain_name, deleted);
    return STATUS_NETLOGON_NOT_STARTED;
}

void * WINAPI InitSecurityInterfaceW(void)
{
    FIXME("() stub\n");
    return NULL;
}

NTSTATUS WINAPI NetIGetEncTypes(DWORD *enc_types)
{
    TRACE("(%p)\n", enc_types);
    if (!enc_types) return STATUS_INVALID_PARAMETER;
    *enc_types = 0;
    return STATUS_NETLOGON_NOT_STARTED;
}

NTSTATUS WINAPI NetILogonSamLogon(const WCHAR *logon_server, const WCHAR *computer_name,
        void *authenticator, void *return_authenticator, DWORD logon_level, void *logon_info,
        DWORD validation_level, void **validation_info, BOOLEAN *authoritative)
{
    FIXME("(%s, %s, %p, %p, %lu, %p, %lu, %p, %p) stub\n", debugstr_w(logon_server),
          debugstr_w(computer_name), authenticator, return_authenticator, logon_level,
          logon_info, validation_level, validation_info, authoritative);
    if (validation_info) *validation_info = NULL;
    if (authoritative) *authoritative = FALSE;
    return STATUS_NETLOGON_NOT_STARTED;
}

void WINAPI NlNetlogonMain(DWORD argc, WCHAR **argv)
{
    FIXME("(%lu, %p) stub\n", argc, argv);
}
