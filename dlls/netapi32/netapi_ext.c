/*
 * Extended NetAPI32 functions: DFS, Access, Alert, Audit, Config, ErrorLog,
 * Message, Replicator, Service, Forest Trust Info, and Remote API helpers.
 *
 * Clean-room implementation for netapi32.dll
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "lmcons.h"
#include "lmerr.h"
#include "lmapibuf.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(netapi32);

/* ==================== DFS & Server Service Bits ==================== */

NET_API_STATUS WINAPI I_NetDfsGetVersion( const WCHAR *server, DWORD *version )
{
    TRACE( "(%s, %p)\n", debugstr_w(server), version );
    if (!version) return ERROR_INVALID_PARAMETER;
    *version = 4;
    return NERR_Success;
}

NET_API_STATUS WINAPI I_NetDfsIsThisADomainName( const WCHAR *name )
{
    TRACE( "(%s)\n", debugstr_w(name) );
    if (!name) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

NET_API_STATUS WINAPI I_NetServerSetServiceBits( const WCHAR *server, const WCHAR *transport,
                                                 DWORD service_bits, DWORD update_immediately )
{
    TRACE( "(%s, %s, %#lx, %lu)\n", debugstr_w(server), debugstr_w(transport), service_bits, update_immediately );
    return NERR_Success;
}

NET_API_STATUS WINAPI I_NetServerSetServiceBitsEx( const WCHAR *server, const WCHAR *emulated_server,
                                                   const WCHAR *transport, DWORD service_bits_of_interest,
                                                   DWORD service_bits, DWORD update_immediately )
{
    TRACE( "(%s, %s, %s, %#lx, %#lx, %lu)\n", debugstr_w(server), debugstr_w(emulated_server),
           debugstr_w(transport), service_bits_of_interest, service_bits, update_immediately );
    return NERR_Success;
}

NET_API_STATUS WINAPI NetDfsManagerGetConfigInfo( DWORD reserved1, DWORD reserved2, const WCHAR *entry_path,
                                                  GUID *id, void *relations, DWORD *size, void *reserved3 )
{
    TRACE( "(%lu, %lu, %s, %s, %p, %p, %p)\n", reserved1, reserved2, debugstr_w(entry_path),
           debugstr_guid(id), relations, size, reserved3 );
    if (!entry_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetDfsAddFtRoot( WCHAR *server, WCHAR *root_share, WCHAR *ft_dfs,
                                       WCHAR *comment, DWORD flags )
{
    TRACE( "(%s, %s, %s, %s, %#lx)\n", debugstr_w(server), debugstr_w(root_share),
           debugstr_w(ft_dfs), debugstr_w(comment), flags );
    if (!server || !root_share || !ft_dfs) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetDfsAddRootTarget( WCHAR *dfs_path, WCHAR *target_path, DWORD major_ver,
                                           WCHAR *comment, DWORD flags )
{
    TRACE( "(%s, %s, %lu, %s, %#lx)\n", debugstr_w(dfs_path), debugstr_w(target_path),
           major_ver, debugstr_w(comment), flags );
    if (!dfs_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetDfsAddStdRoot( WCHAR *server, WCHAR *root_share, WCHAR *comment, DWORD flags )
{
    TRACE( "(%s, %s, %s, %#lx)\n", debugstr_w(server), debugstr_w(root_share), debugstr_w(comment), flags );
    if (!server || !root_share) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetDfsAddStdRootForced( WCHAR *server, WCHAR *root_share, WCHAR *comment, WCHAR *store )
{
    TRACE( "(%s, %s, %s, %s)\n", debugstr_w(server), debugstr_w(root_share), debugstr_w(comment), debugstr_w(store) );
    if (!server || !root_share) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetDfsGetDcAddress( WCHAR *server, WCHAR **dc_ip, BOOL *is_root, ULONG *timeout )
{
    TRACE( "(%s, %p, %p, %p)\n", debugstr_w(server), dc_ip, is_root, timeout );
    if (!server || !dc_ip) return ERROR_INVALID_PARAMETER;
    *dc_ip = NULL;
    if (is_root) *is_root = FALSE;
    if (timeout) *timeout = 0;
    return ERROR_NO_SUCH_DOMAIN;
}

NET_API_STATUS WINAPI NetDfsGetFtContainerSecurity( WCHAR *domain, SECURITY_INFORMATION sec_info,
                                                    PSECURITY_DESCRIPTOR *sd_out, DWORD *sd_len )
{
    TRACE( "(%s, %#lx, %p, %p)\n", debugstr_w(domain), sec_info, sd_out, sd_len );
    if (!domain || !sd_out || !sd_len) return ERROR_INVALID_PARAMETER;
    *sd_out = NULL;
    *sd_len = 0;
    return ERROR_NO_SUCH_DOMAIN;
}

NET_API_STATUS WINAPI NetDfsGetSecurity( WCHAR *dfs_entry_path, SECURITY_INFORMATION sec_info,
                                         PSECURITY_DESCRIPTOR *sd_out, DWORD *sd_len )
{
    TRACE( "(%s, %#lx, %p, %p)\n", debugstr_w(dfs_entry_path), sec_info, sd_out, sd_len );
    if (!dfs_entry_path || !sd_out || !sd_len) return ERROR_INVALID_PARAMETER;
    *sd_out = NULL;
    *sd_len = 0;
    return ERROR_NOT_FOUND;
}

NET_API_STATUS WINAPI NetDfsGetStdContainerSecurity( WCHAR *machine, SECURITY_INFORMATION sec_info,
                                                     PSECURITY_DESCRIPTOR *sd_out, DWORD *sd_len )
{
    TRACE( "(%s, %#lx, %p, %p)\n", debugstr_w(machine), sec_info, sd_out, sd_len );
    if (!machine || !sd_out || !sd_len) return ERROR_INVALID_PARAMETER;
    *sd_out = NULL;
    *sd_len = 0;
    return ERROR_NOT_FOUND;
}

NET_API_STATUS WINAPI NetDfsGetSupportedNamespaceVersion( DWORD origin, WCHAR *name, void **version_info )
{
    TRACE( "(%lu, %s, %p)\n", origin, debugstr_w(name), version_info );
    if (!version_info) return ERROR_INVALID_PARAMETER;
    *version_info = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetDfsManagerInitialize( WCHAR *server, DWORD flags )
{
    TRACE( "(%s, %#lx)\n", debugstr_w(server), flags );
    return NERR_Success;
}

NET_API_STATUS WINAPI NetDfsManagerSendSiteInfo( WCHAR *server, WCHAR *site_name, void *site_info )
{
    TRACE( "(%s, %s, %p)\n", debugstr_w(server), debugstr_w(site_name), site_info );
    return NERR_Success;
}

NET_API_STATUS WINAPI NetDfsRemoveFtRoot( WCHAR *server, WCHAR *root_share, WCHAR *ft_dfs, DWORD flags )
{
    TRACE( "(%s, %s, %s, %#lx)\n", debugstr_w(server), debugstr_w(root_share), debugstr_w(ft_dfs), flags );
    if (!server || !root_share || !ft_dfs) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

NET_API_STATUS WINAPI NetDfsRemoveFtRootForced( WCHAR *domain, WCHAR *server, WCHAR *root_share,
                                                WCHAR *ft_dfs, DWORD flags )
{
    TRACE( "(%s, %s, %s, %s, %#lx)\n", debugstr_w(domain), debugstr_w(server),
           debugstr_w(root_share), debugstr_w(ft_dfs), flags );
    if (!domain || !server || !root_share || !ft_dfs) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

NET_API_STATUS WINAPI NetDfsRemoveRootTarget( WCHAR *dfs_path, WCHAR *target_path, DWORD flags )
{
    TRACE( "(%s, %s, %#lx)\n", debugstr_w(dfs_path), debugstr_w(target_path), flags );
    if (!dfs_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

NET_API_STATUS WINAPI NetDfsRemoveStdRoot( WCHAR *server, WCHAR *root_share, DWORD flags )
{
    TRACE( "(%s, %s, %#lx)\n", debugstr_w(server), debugstr_w(root_share), flags );
    if (!server || !root_share) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

NET_API_STATUS WINAPI NetDfsSetFtContainerSecurity( WCHAR *domain, SECURITY_INFORMATION sec_info,
                                                    PSECURITY_DESCRIPTOR sd )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(domain), sec_info, sd );
    if (!domain || !sd) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

NET_API_STATUS WINAPI NetDfsSetSecurity( WCHAR *dfs_entry_path, SECURITY_INFORMATION sec_info,
                                         PSECURITY_DESCRIPTOR sd )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(dfs_entry_path), sec_info, sd );
    if (!dfs_entry_path || !sd) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

NET_API_STATUS WINAPI NetDfsSetStdContainerSecurity( WCHAR *machine, SECURITY_INFORMATION sec_info,
                                                     PSECURITY_DESCRIPTOR sd )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(machine), sec_info, sd );
    if (!machine || !sd) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

/* ==================== Legacy NetAccess & RxNet* ==================== */

NET_API_STATUS WINAPI NetAccessAdd( const WCHAR *server, DWORD level, BYTE *buf, DWORD *parm_err )
{
    TRACE( "(%s, %lu, %p, %p)\n", debugstr_w(server), level, buf, parm_err );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAccessDel( const WCHAR *server, const WCHAR *resource )
{
    TRACE( "(%s, %s)\n", debugstr_w(server), debugstr_w(resource) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAccessEnum( const WCHAR *server, const WCHAR *base_path, DWORD recursive,
                                     DWORD level, BYTE **bufptr, DWORD prefmaxlen,
                                     DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle )
{
    TRACE( "(%s, %s, %lu, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(server), debugstr_w(base_path),
           recursive, level, bufptr, prefmaxlen, entriesread, totalentries, resume_handle );
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAccessGetInfo( const WCHAR *server, const WCHAR *resource, DWORD level, BYTE **bufptr )
{
    TRACE( "(%s, %s, %lu, %p)\n", debugstr_w(server), debugstr_w(resource), level, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAccessGetUserPerms( const WCHAR *server, const WCHAR *user_name,
                                             const WCHAR *resource, DWORD *perms )
{
    TRACE( "(%s, %s, %s, %p)\n", debugstr_w(server), debugstr_w(user_name), debugstr_w(resource), perms );
    if (perms) *perms = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAccessSetInfo( const WCHAR *server, const WCHAR *resource, DWORD level,
                                        BYTE *buf, DWORD *parm_err )
{
    TRACE( "(%s, %s, %lu, %p, %p)\n", debugstr_w(server), debugstr_w(resource), level, buf, parm_err );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI RxNetAccessAdd( const WCHAR *server, DWORD level, BYTE *buf, DWORD *parm_err )
{
    return NetAccessAdd( server, level, buf, parm_err );
}

NET_API_STATUS WINAPI RxNetAccessDel( const WCHAR *server, const WCHAR *resource )
{
    return NetAccessDel( server, resource );
}

NET_API_STATUS WINAPI RxNetAccessEnum( const WCHAR *server, const WCHAR *base_path, DWORD recursive,
                                       DWORD level, BYTE **bufptr, DWORD prefmaxlen,
                                       DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle )
{
    return NetAccessEnum( server, base_path, recursive, level, bufptr, prefmaxlen,
                          entriesread, totalentries, resume_handle );
}

NET_API_STATUS WINAPI RxNetAccessGetInfo( const WCHAR *server, const WCHAR *resource, DWORD level, BYTE **bufptr )
{
    return NetAccessGetInfo( server, resource, level, bufptr );
}

NET_API_STATUS WINAPI RxNetAccessGetUserPerms( const WCHAR *server, const WCHAR *user_name,
                                               const WCHAR *resource, DWORD *perms )
{
    return NetAccessGetUserPerms( server, user_name, resource, perms );
}

NET_API_STATUS WINAPI RxNetAccessSetInfo( const WCHAR *server, const WCHAR *resource, DWORD level,
                                          BYTE *buf, DWORD *parm_err )
{
    return NetAccessSetInfo( server, resource, level, buf, parm_err );
}

NET_API_STATUS WINAPI RxNetServerEnum( const WCHAR *server, const WCHAR *transport, DWORD level,
                                       BYTE **bufptr, DWORD prefmaxlen, DWORD *entriesread,
                                       DWORD *totalentries, DWORD servertype, const WCHAR *domain,
                                       DWORD *resume_handle )
{
    TRACE( "(%s, %s, %lu, %p, %lu, %p, %p, %#lx, %s, %p)\n", debugstr_w(server), debugstr_w(transport),
           level, bufptr, prefmaxlen, entriesread, totalentries, servertype, debugstr_w(domain), resume_handle );
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI RxNetUserPasswordSet( const WCHAR *server, const WCHAR *username,
                                            const WCHAR *oldpassword, const WCHAR *newpassword )
{
    TRACE( "(%s, %s, %p, %p)\n", debugstr_w(server), debugstr_w(username), oldpassword, newpassword );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPIV RxRemoteApi( DWORD api_num, const WCHAR *server, const char *parm_desc,
                                    const char *data_desc16, const char *data_desc32,
                                    const char *data_desc_smb, const char *aux_desc16,
                                    const char *aux_desc32, const char *aux_desc_smb,
                                    DWORD flags, ... )
{
    TRACE( "(%lu, %s, %s, %#lx)\n", api_num, debugstr_w(server), debugstr_a(parm_desc), flags );
    return ERROR_NOT_SUPPORTED;
}

/* ==================== Alert, Audit, Config, ErrorLog, Message ==================== */

NET_API_STATUS WINAPI NetAlertRaise( const WCHAR *event_name, void *buf, DWORD buf_size )
{
    TRACE( "(%s, %p, %lu)\n", debugstr_w(event_name), buf, buf_size );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAlertRaiseEx( const WCHAR *event_name, void *var_info, DWORD var_info_size,
                                       const WCHAR *service_name )
{
    TRACE( "(%s, %p, %lu, %s)\n", debugstr_w(event_name), var_info, var_info_size, debugstr_w(service_name) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAuditClear( const WCHAR *server, const WCHAR *backup_file, const WCHAR *service )
{
    TRACE( "(%s, %s, %s)\n", debugstr_w(server), debugstr_w(backup_file), debugstr_w(service) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAuditRead( const WCHAR *server, const WCHAR *service, void *log_handle,
                                    DWORD offset, DWORD *reserved1, DWORD reserved2, DWORD offset_flag,
                                    BYTE **bufptr, DWORD prefmaxlen, DWORD *bytes_read, DWORD *total_avail )
{
    TRACE( "(%s, %s, %p, %lu)\n", debugstr_w(server), debugstr_w(service), log_handle, offset );
    if (bufptr) *bufptr = NULL;
    if (bytes_read) *bytes_read = 0;
    if (total_avail) *total_avail = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAuditWrite( DWORD type, BYTE *buf, DWORD num_bytes, const WCHAR *service, BYTE *reserved )
{
    TRACE( "(%lu, %p, %lu, %s, %p)\n", type, buf, num_bytes, debugstr_w(service), reserved );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetConfigGet( const WCHAR *server, const WCHAR *component, const WCHAR *param, BYTE **bufptr )
{
    TRACE( "(%s, %s, %s, %p)\n", debugstr_w(server), debugstr_w(component), debugstr_w(param), bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetConfigGetAll( const WCHAR *server, const WCHAR *component, BYTE **bufptr )
{
    TRACE( "(%s, %s, %p)\n", debugstr_w(server), debugstr_w(component), bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetConfigSet( const WCHAR *server, const WCHAR *reserved1, const WCHAR *component,
                                    DWORD level, DWORD reserved2, BYTE *buf, DWORD reserved3 )
{
    TRACE( "(%s, %s, %lu, %p)\n", debugstr_w(server), debugstr_w(component), level, buf );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetErrorLogClear( const WCHAR *server, const WCHAR *backup_file, BYTE *reserved )
{
    TRACE( "(%s, %s, %p)\n", debugstr_w(server), debugstr_w(backup_file), reserved );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetErrorLogRead( const WCHAR *server, const WCHAR *reserved1, void *log_handle,
                                       DWORD offset, DWORD *reserved2, DWORD reserved3, DWORD offset_flag,
                                       BYTE **bufptr, DWORD prefmaxlen, DWORD *bytes_read, DWORD *total_avail )
{
    TRACE( "(%s, %p, %lu)\n", debugstr_w(server), log_handle, offset );
    if (bufptr) *bufptr = NULL;
    if (bytes_read) *bytes_read = 0;
    if (total_avail) *total_avail = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetErrorLogWrite( BYTE *reserved1, DWORD code, const WCHAR *component, BYTE *buf,
                                        DWORD num_bytes, BYTE *msg_buf, DWORD str_count, BYTE *reserved2 )
{
    TRACE( "(%lu, %s, %p, %lu, %p, %lu)\n", code, debugstr_w(component), buf, num_bytes, msg_buf, str_count );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetMessageBufferSend( const WCHAR *server, const WCHAR *msgname,
                                            const WCHAR *fromname, BYTE *buf, DWORD buflen )
{
    TRACE( "(%s, %s, %s, %p, %lu)\n", debugstr_w(server), debugstr_w(msgname), debugstr_w(fromname), buf, buflen );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetMessageNameAdd( const WCHAR *server, const WCHAR *msgname )
{
    TRACE( "(%s, %s)\n", debugstr_w(server), debugstr_w(msgname) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetMessageNameDel( const WCHAR *server, const WCHAR *msgname )
{
    TRACE( "(%s, %s)\n", debugstr_w(server), debugstr_w(msgname) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetMessageNameEnum( const WCHAR *server, DWORD level, BYTE **bufptr, DWORD prefmaxlen,
                                          DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle )
{
    TRACE( "(%s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(server), level, bufptr, prefmaxlen,
           entriesread, totalentries, resume_handle );
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetMessageNameGetInfo( const WCHAR *server, const WCHAR *msgname, DWORD level, BYTE **bufptr )
{
    TRACE( "(%s, %s, %lu, %p)\n", debugstr_w(server), debugstr_w(msgname), level, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

/* ==================== Replicator & Legacy NetService ==================== */

NET_API_STATUS WINAPI NetReplExportDirAdd( const WCHAR *server, DWORD level, const BYTE *buf, DWORD *parm_err )
{
    TRACE( "(%s, %lu, %p, %p)\n", debugstr_w(server), level, buf, parm_err );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplExportDirDel( const WCHAR *server, const WCHAR *dirname )
{
    TRACE( "(%s, %s)\n", debugstr_w(server), debugstr_w(dirname) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplExportDirEnum( const WCHAR *server, DWORD level, BYTE **bufptr, DWORD prefmaxlen,
                                            DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle )
{
    TRACE( "(%s, %lu)\n", debugstr_w(server), level );
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplExportDirGetInfo( const WCHAR *server, const WCHAR *dirname, DWORD level, BYTE **bufptr )
{
    TRACE( "(%s, %s, %lu, %p)\n", debugstr_w(server), debugstr_w(dirname), level, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplExportDirLock( const WCHAR *server, const WCHAR *dirname )
{
    TRACE( "(%s, %s)\n", debugstr_w(server), debugstr_w(dirname) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplExportDirSetInfo( const WCHAR *server, const WCHAR *dirname, DWORD level,
                                               const BYTE *buf, DWORD *parm_err )
{
    TRACE( "(%s, %s, %lu, %p, %p)\n", debugstr_w(server), debugstr_w(dirname), level, buf, parm_err );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplExportDirUnlock( const WCHAR *server, const WCHAR *dirname, DWORD unlock_force )
{
    TRACE( "(%s, %s, %lu)\n", debugstr_w(server), debugstr_w(dirname), unlock_force );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplGetInfo( const WCHAR *server, DWORD level, BYTE **bufptr )
{
    TRACE( "(%s, %lu, %p)\n", debugstr_w(server), level, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplSetInfo( const WCHAR *server, DWORD level, const BYTE *buf, DWORD *parm_err )
{
    TRACE( "(%s, %lu, %p, %p)\n", debugstr_w(server), level, buf, parm_err );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplImportDirAdd( const WCHAR *server, DWORD level, const BYTE *buf, DWORD *parm_err )
{
    TRACE( "(%s, %lu, %p, %p)\n", debugstr_w(server), level, buf, parm_err );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplImportDirDel( const WCHAR *server, const WCHAR *dirname )
{
    TRACE( "(%s, %s)\n", debugstr_w(server), debugstr_w(dirname) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplImportDirEnum( const WCHAR *server, DWORD level, BYTE **bufptr, DWORD prefmaxlen,
                                            DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle )
{
    TRACE( "(%s, %lu)\n", debugstr_w(server), level );
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplImportDirGetInfo( const WCHAR *server, const WCHAR *dirname, DWORD level, BYTE **bufptr )
{
    TRACE( "(%s, %s, %lu, %p)\n", debugstr_w(server), debugstr_w(dirname), level, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplImportDirLock( const WCHAR *server, const WCHAR *dirname )
{
    TRACE( "(%s, %s)\n", debugstr_w(server), debugstr_w(dirname) );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetReplImportDirUnlock( const WCHAR *server, const WCHAR *dirname, DWORD unlock_force )
{
    TRACE( "(%s, %s, %lu)\n", debugstr_w(server), debugstr_w(dirname), unlock_force );
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetServiceControl( const WCHAR *server, const WCHAR *service, DWORD opcode,
                                         DWORD arg, BYTE **bufptr )
{
    TRACE( "(%s, %s, %lu, %lu, %p)\n", debugstr_w(server), debugstr_w(service), opcode, arg, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetServiceEnum( const WCHAR *server, DWORD level, BYTE **bufptr, DWORD prefmaxlen,
                                      DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle )
{
    TRACE( "(%s, %lu)\n", debugstr_w(server), level );
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetServiceGetInfo( const WCHAR *server, const WCHAR *service, DWORD level, BYTE **bufptr )
{
    TRACE( "(%s, %s, %lu, %p)\n", debugstr_w(server), debugstr_w(service), level, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetServiceInstall( const WCHAR *server, const WCHAR *service, DWORD argc,
                                         const WCHAR **argv, BYTE **bufptr )
{
    TRACE( "(%s, %s, %lu, %p, %p)\n", debugstr_w(server), debugstr_w(service), argc, argv, bufptr );
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

/* ==================== Netp* Config, Security, Diagnostics & Ftinfo ==================== */

void WINAPI NetpAssertFailed( const char *expr, const char *file, DWORD line, const char *msg )
{
    ERR( "NetpAssertFailed: %s (%s:%lu) %s\n", debugstr_a(expr), debugstr_a(file), line, debugstr_a(msg) );
}

void WINAPIV NetpDbgPrint( const char *fmt, ... )
{
    TRACE( "(%s)\n", debugstr_a(fmt) );
}

void WINAPI NetpHexDump( BYTE *buf, DWORD len )
{
    TRACE( "(%p, %lu)\n", buf, len );
}

NET_API_STATUS WINAPI NetpOpenConfigData( void **handle_out, const WCHAR *server, const WCHAR *section )
{
    TRACE( "(%p, %s, %s)\n", handle_out, debugstr_w(server), debugstr_w(section) );
    if (!handle_out || !section) return ERROR_INVALID_PARAMETER;
    *handle_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

NET_API_STATUS WINAPI NetpCloseConfigData( void *handle )
{
    TRACE( "(%p)\n", handle );
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpGetConfigBool( void *handle, const WCHAR *keyword, BOOL default_val, BOOL *val_out )
{
    TRACE( "(%p, %s, %d, %p)\n", handle, debugstr_w(keyword), default_val, val_out );
    if (!val_out) return ERROR_INVALID_PARAMETER;
    *val_out = default_val;
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpGetConfigDword( void *handle, const WCHAR *keyword, DWORD default_val, DWORD *val_out )
{
    TRACE( "(%p, %s, %lu, %p)\n", handle, debugstr_w(keyword), default_val, val_out );
    if (!val_out) return ERROR_INVALID_PARAMETER;
    *val_out = default_val;
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpGetConfigTStrArray( void *handle, const WCHAR *keyword, WCHAR **array_out )
{
    TRACE( "(%p, %s, %p)\n", handle, debugstr_w(keyword), array_out );
    if (!array_out) return ERROR_INVALID_PARAMETER;
    *array_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

NET_API_STATUS WINAPI NetpGetConfigValue( void *handle, const WCHAR *keyword, WCHAR **val_out )
{
    TRACE( "(%p, %s, %p)\n", handle, debugstr_w(keyword), val_out );
    if (!val_out) return ERROR_INVALID_PARAMETER;
    *val_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

NET_API_STATUS WINAPI NetpGetFileSecurity( const WCHAR *filename, SECURITY_INFORMATION sec_info,
                                           PSECURITY_DESCRIPTOR *sd_out, DWORD *sd_len )
{
    DWORD needed = 0;
    PSECURITY_DESCRIPTOR sd;

    TRACE( "(%s, %#lx, %p, %p)\n", debugstr_w(filename), sec_info, sd_out, sd_len );
    if (!filename || !sd_out) return ERROR_INVALID_PARAMETER;
    *sd_out = NULL;
    if (sd_len) *sd_len = 0;

    if (!GetFileSecurityW( filename, sec_info, NULL, 0, &needed ) && GetLastError() != ERROR_INSUFFICIENT_BUFFER)
        return GetLastError();
    if (!needed) return ERROR_FILE_NOT_FOUND;
    if (NetApiBufferAllocate( needed, (void **)&sd ) != NERR_Success)
        return ERROR_NOT_ENOUGH_MEMORY;
    if (!GetFileSecurityW( filename, sec_info, sd, needed, &needed ))
    {
        DWORD err = GetLastError();
        NetApiBufferFree( sd );
        return err;
    }
    *sd_out = sd;
    if (sd_len) *sd_len = needed;
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpSetFileSecurity( const WCHAR *filename, SECURITY_INFORMATION sec_info,
                                           PSECURITY_DESCRIPTOR sd )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(filename), sec_info, sd );
    if (!filename || !sd) return ERROR_INVALID_PARAMETER;
    if (!SetFileSecurityW( filename, sec_info, sd ))
        return GetLastError();
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpNetBiosReset( DWORD lana_num )
{
    TRACE( "(%lu)\n", lana_num );
    return NERR_Success;
}

BOOL WINAPI NetpInitFtinfoContext( void *ctx )
{
    TRACE( "(%p)\n", ctx );
    if (!ctx) return FALSE;
    return TRUE;
}

void WINAPI NetpCleanFtinfoContext( void *ctx )
{
    TRACE( "(%p)\n", ctx );
}

void * WINAPI NetpCopyFtinfoContext( void *ctx )
{
    TRACE( "(%p)\n", ctx );
    return NULL;
}

BOOL WINAPI NetpAddTlnFtinfoEntry( void *ctx, void *entry )
{
    TRACE( "(%p, %p)\n", ctx, entry );
    if (!ctx || !entry) return FALSE;
    return TRUE;
}

void * WINAPI NetpAllocFtinfoEntry( void *ctx, DWORD type, DWORD flags, LARGE_INTEGER *time,
                                    void *data1, void *data2, void *data3 )
{
    TRACE( "(%p, %lu, %#lx, %p, %p, %p, %p)\n", ctx, type, flags, time, data1, data2, data3 );
    return NULL;
}

DWORD WINAPI NetpMergeFtinfo( void *domain_name, void *old_ftinfo, void *new_ftinfo, void **merged_out )
{
    TRACE( "(%p, %p, %p, %p)\n", domain_name, old_ftinfo, new_ftinfo, merged_out );
    if (merged_out) *merged_out = NULL;
    return ERROR_NOT_SUPPORTED;
}
