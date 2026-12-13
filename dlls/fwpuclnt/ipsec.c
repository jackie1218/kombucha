/*
 * IPsec, IKEext, Fwps, Fwpi, Fwpp, WSA socket security, and WfpRIO APIs for fwpuclnt.dll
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "mstcpip.h"
#include "ws2tcpip.h"
#include "wine/debug.h"

#include "fwpuclnt_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwpuclnt);

/* WSA Socket Security APIs */

int WINAPI WSASetSocketSecurity(SOCKET socket, const SOCKET_SECURITY_SETTINGS *settings, ULONG len,
                                LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE completion)
{
    FIXME("(%Ix, %p, %lu, %p, %p) semi-stub\n", socket, settings, len, overlapped, completion);
    return 0;
}

int WINAPI WSAQuerySocketSecurity(SOCKET socket, const void *query, ULONG query_len,
                                  void *info, ULONG *info_len,
                                  LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE completion)
{
    FIXME("(%Ix, %p, %lu, %p, %p, %p, %p) semi-stub\n",
          socket, query, query_len, info, info_len, overlapped, completion);
    if (!info || !info_len || !*info_len)
    {
        SetLastError(WSAEINVAL);
        return SOCKET_ERROR;
    }
    memset(info, 0, *info_len);
    return 0;
}

int WINAPI WSASetSocketPeerTargetName(SOCKET socket, const void *peer_target_name,
                                      ULONG len, LPWSAOVERLAPPED overlapped,
                                      LPWSAOVERLAPPED_COMPLETION_ROUTINE completion)
{
    FIXME("(%Ix, %p, %lu, %p, %p) semi-stub\n", socket, peer_target_name, len, overlapped, completion);
    return 0;
}

int WINAPI WSADeleteSocketPeerTargetName(SOCKET socket, const struct sockaddr *peer_addr, ULONG peer_addr_len,
                                         LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE completion)
{
    FIXME("(%Ix, %p, %lu, %p, %p) semi-stub\n", socket, peer_addr, peer_addr_len, overlapped, completion);
    return 0;
}

int WINAPI WSAImpersonateSocketPeer(SOCKET socket, const struct sockaddr *peer_addr, ULONG peer_addr_len)
{
    FIXME("(%Ix, %p, %lu) stub\n", socket, peer_addr, peer_addr_len);
    SetLastError(WSAENOPROTOOPT);
    return SOCKET_ERROR;
}

int WINAPI WSARevertImpersonation(void)
{
    TRACE("()\n");
    return 0;
}

/* Fwps APIs */

DWORD WINAPI FwpsOpenToken0(HANDLE engine, LUID modified_id, DWORD desired_access, HANDLE *access_token)
{
    TRACE("(%p, %lu:%ld, 0x%lx, %p)\n", engine, modified_id.LowPart, modified_id.HighPart, desired_access, access_token);
    if (!access_token) return FWP_E_NULL_POINTER;
    *access_token = NULL;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}

DWORD WINAPI FwpsAleEndpointCreateEnumHandle0(HANDLE engine, const void *tmpl, HANDLE *eh)
{
    HANDLE h;
    if (!eh) return FWP_E_NULL_POINTER;
    *eh = NULL;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    h = fwp_alloc_handle(FWP_HANDLE_ENUM, engine);
    if (!h) return FWP_E_OUT_OF_MEMORY;
    *eh = h;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsAleEndpointDestroyEnumHandle0(HANDLE engine, HANDLE eh)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    if (!fwp_free_handle(FWP_HANDLE_ENUM, eh)) return FWP_E_INVALID_ENUMERATOR;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsAleEndpointEnum0(HANDLE engine, HANDLE eh, UINT32 req, void ***entries, UINT32 *ret)
{
    if (!entries || !ret) return FWP_E_NULL_POINTER;
    *entries = NULL;
    *ret = 0;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    if (!fwp_handle_is_valid(FWP_HANDLE_ENUM, eh)) return FWP_E_INVALID_ENUMERATOR;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsAleEndpointGetById0(HANDLE engine, UINT64 id, void **endpoint)
{
    if (!endpoint) return FWP_E_NULL_POINTER;
    *endpoint = NULL;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}

DWORD WINAPI FwpsAleEndpointGetSecurityInfo0(HANDLE engine, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    if (o) *o = NULL;
    if (g) *g = NULL;
    if (d) *d = NULL;
    if (s) *s = NULL;
    if (sd) *sd = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsAleEndpointSetSecurityInfo0(HANDLE engine, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsAleExplicitCredentialsQuery0(HANDLE engine, void *a2, void *a3, void *a4)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}

DWORD WINAPI FwpsAleGetPortStatus0(HANDLE engine, void *a2, void *a3)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FwpsClassifyUser0(HANDLE engine, UINT16 layer_id, const void *in_fixed, const void *in_meta,
                               void *layer_data, void *classify_out, UINT32 flags)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FwpsGetInProcReplicaOffset0(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FwpsLayerCreateInProcReplica0(void *a1, HANDLE *replica)
{
    HANDLE h;
    if (!replica) return FWP_E_NULL_POINTER;
    h = fwp_alloc_handle(FWP_HANDLE_REPLICA, NULL);
    if (!h) return FWP_E_OUT_OF_MEMORY;
    *replica = h;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsLayerReleaseInProcReplica0(void *a1, HANDLE replica)
{
    if (!fwp_free_handle(FWP_HANDLE_REPLICA, replica)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsQueryIPsecDosFWUsed0(HANDLE engine, BOOL *used)
{
    if (!used) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    *used = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpsQueryIPsecOffloadDone0(HANDLE engine, BOOL *done)
{
    if (!done) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    *done = FALSE;
    return ERROR_SUCCESS;
}

/* IPsec APIs */

static UINT64 next_sa_context_id = 0x30000;

DWORD WINAPI IPsecSaContextCreate0(HANDLE engine, const void *traffic, UINT64 *inbound_luid, UINT64 *id)
{
    if (!traffic || !id) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    *id = next_sa_context_id++;
    if (inbound_luid) *inbound_luid = *id;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextCreate1(HANDLE engine, const void *traffic, UINT32 flags, UINT64 *inbound_luid, UINT64 *id)
{
    return IPsecSaContextCreate0(engine, traffic, inbound_luid, id);
}

DWORD WINAPI IPsecSaContextDeleteById0(HANDLE engine, UINT64 id)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextExpire0(HANDLE engine, UINT64 id)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextGetById0(HANDLE engine, UINT64 id, void **ctx)
{
    if (!ctx) return FWP_E_NULL_POINTER;
    *ctx = NULL;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}

DWORD WINAPI IPsecSaContextGetById1(HANDLE engine, UINT64 id, void **ctx)
{
    return IPsecSaContextGetById0(engine, id, ctx);
}

DWORD WINAPI IPsecSaContextAddInbound0(HANDLE engine, UINT64 id, const void *bundle)
{
    if (!bundle) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextAddInbound1(HANDLE engine, UINT64 id, const void *bundle)
{
    return IPsecSaContextAddInbound0(engine, id, bundle);
}

DWORD WINAPI IPsecSaContextAddOutbound0(HANDLE engine, UINT64 id, const void *bundle)
{
    if (!bundle) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextAddOutbound1(HANDLE engine, UINT64 id, const void *bundle)
{
    return IPsecSaContextAddOutbound0(engine, id, bundle);
}

DWORD WINAPI IPsecSaContextAddInboundAndTrackConnection(HANDLE engine, UINT64 id, void *a3, void *a4, void *a5, void *a6)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextAddOutboundAndTrackConnection(HANDLE engine, UINT64 id, void *a3, void *a4, void *a5, void *a6)
{
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextGetSpi0(HANDLE engine, UINT64 id, const void *get_spi, UINT32 *spi)
{
    if (!get_spi || !spi) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    *spi = 0x100;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextGetSpi1(HANDLE engine, UINT64 id, const void *get_spi, UINT32 *spi)
{
    return IPsecSaContextGetSpi0(engine, id, get_spi, spi);
}

DWORD WINAPI IPsecSaContextSetSpi0(HANDLE engine, UINT64 id, const void *get_spi, UINT32 spi)
{
    if (!get_spi) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextUpdate0(HANDLE engine, UINT64 id, const void *bundle)
{
    if (!bundle) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IPsecSaContextCreateEnumHandle0(HANDLE engine, const void *t, HANDLE *eh) { return FwpsAleEndpointCreateEnumHandle0(engine, t, eh); }
DWORD WINAPI IPsecSaContextDestroyEnumHandle0(HANDLE engine, HANDLE eh) { return FwpsAleEndpointDestroyEnumHandle0(engine, eh); }
DWORD WINAPI IPsecSaContextEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IPsecSaContextEnum1(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IPsecSaContextSubscribe0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h)
{
    HANDLE sub;
    if (!s || !cb || !h) return FWP_E_NULL_POINTER;
    *h = NULL;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    sub = fwp_alloc_handle(FWP_HANDLE_SUB, e);
    if (!sub) return FWP_E_OUT_OF_MEMORY;
    *h = sub;
    return ERROR_SUCCESS;
}
DWORD WINAPI IPsecSaContextUnsubscribe0(HANDLE e, HANDLE h)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return fwp_free_handle(FWP_HANDLE_SUB, h) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE;
}
DWORD WINAPI IPsecSaContextSubscriptionsGet0(HANDLE e, void ***ent, UINT32 *n)
{
    if (!ent || !n) return FWP_E_NULL_POINTER;
    *ent = NULL;
    *n = 0;
    return fwp_engine_is_valid(e) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE;
}

DWORD WINAPI IPsecSaCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return FwpsAleEndpointCreateEnumHandle0(e, t, eh); }
DWORD WINAPI IPsecSaDestroyEnumHandle0(HANDLE e, HANDLE eh) { return FwpsAleEndpointDestroyEnumHandle0(e, eh); }
DWORD WINAPI IPsecSaEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IPsecSaEnum1(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IPsecSaDbGetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return FwpsAleEndpointGetSecurityInfo0(e, si, o, g, d, s, sd); }
DWORD WINAPI IPsecSaDbSetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return FwpsAleEndpointSetSecurityInfo0(e, si, o, g, d, s); }

DWORD WINAPI IPsecDospStateCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return FwpsAleEndpointCreateEnumHandle0(e, t, eh); }
DWORD WINAPI IPsecDospStateDestroyEnumHandle0(HANDLE e, HANDLE eh) { return FwpsAleEndpointDestroyEnumHandle0(e, eh); }
DWORD WINAPI IPsecDospStateEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IPsecDospGetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return FwpsAleEndpointGetSecurityInfo0(e, si, o, g, d, s, sd); }
DWORD WINAPI IPsecDospSetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return FwpsAleEndpointSetSecurityInfo0(e, si, o, g, d, s); }
DWORD WINAPI IPsecDospGetStatistics0(HANDLE e, void **stats)
{
    if (!stats) return FWP_E_NULL_POINTER;
    *stats = NULL;
    return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE;
}

DWORD WINAPI IPsecGetStatistics0(HANDLE e, void **stats) { return IPsecDospGetStatistics0(e, stats); }
DWORD WINAPI IPsecGetStatistics1(HANDLE e, void **stats) { return IPsecDospGetStatistics0(e, stats); }
DWORD WINAPI IPsecKeyModuleAdd0(HANDLE e, const void *km, PSECURITY_DESCRIPTOR sd) { return fwp_engine_is_valid(e) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecKeyModuleDelete0(HANDLE e, const GUID *k) { return fwp_engine_is_valid(e) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecKeyModuleCompleteAcquire0(HANDLE e, void *a2, void *a3) { return fwp_engine_is_valid(e) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecKeyModuleUpdateAcquire0(HANDLE e, void *a2, void *a3, void *a4, void *a5) { return fwp_engine_is_valid(e) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecKeyManagerAddAndRegister0(HANDLE e, void *a2, void *a3, void *a4) { return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecKeyManagerUnregisterAndDelete0(HANDLE e, const GUID *k) { return fwp_engine_is_valid(e) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecKeyManagersGet0(HANDLE e, void ***ent, UINT32 *n) { return IPsecSaContextSubscriptionsGet0(e, ent, n); }
DWORD WINAPI IPsecKeyManagerGetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return FwpsAleEndpointGetSecurityInfo0(e, si, o, g, d, s, sd); }
DWORD WINAPI IPsecKeyManagerSetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return FwpsAleEndpointSetSecurityInfo0(e, si, o, g, d, s); }
DWORD WINAPI IPsecKeyNotification0(HANDLE e, void *a2, void *a3) { return fwp_engine_is_valid(e) ? ERROR_SUCCESS : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecSaInitiateAsync0(HANDLE e, void *a2, void *a3, void *a4) { return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IPsecGetKeyFromDictator0(void *a1, void *a2, void *a3, void *a4) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI IPsecKeyDictationCheck0(void *a1, void *a2, void *a3, void *a4) { return ERROR_NOT_SUPPORTED; }

/* IKEext APIs */

DWORD WINAPI IkeextGetConfigParameters0(void *params)
{
    if (!params) return FWP_E_NULL_POINTER;
    return ERROR_NOT_SUPPORTED;
}
DWORD WINAPI IkeextSetConfigParameters0(const void *params)
{
    if (!params) return FWP_E_NULL_POINTER;
    return ERROR_NOT_SUPPORTED;
}
DWORD WINAPI IkeextGetStatistics0(HANDLE e, void *stats) { return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IkeextGetStatistics1(HANDLE e, void *stats) { return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IkeextSaCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return FwpsAleEndpointCreateEnumHandle0(e, t, eh); }
DWORD WINAPI IkeextSaDestroyEnumHandle0(HANDLE e, HANDLE eh) { return FwpsAleEndpointDestroyEnumHandle0(e, eh); }
DWORD WINAPI IkeextSaEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IkeextSaEnum1(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IkeextSaEnum2(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return FwpsAleEndpointEnum0(e, eh, r, ent, n); }
DWORD WINAPI IkeextSaDeleteById0(HANDLE e, UINT64 id) { return fwp_engine_is_valid(e) ? FWP_E_NOT_FOUND : FWP_E_INVALID_HANDLE; }
DWORD WINAPI IkeextSaGetById0(HANDLE e, UINT64 id, void **sa)
{
    if (!sa) return FWP_E_NULL_POINTER;
    *sa = NULL;
    return fwp_engine_is_valid(e) ? FWP_E_NOT_FOUND : FWP_E_INVALID_HANDLE;
}
DWORD WINAPI IkeextSaGetById1(HANDLE e, UINT64 id, const GUID *sa_lookup_ctx, void **sa)
{
    if (!sa) return FWP_E_NULL_POINTER;
    *sa = NULL;
    return fwp_engine_is_valid(e) ? FWP_E_NOT_FOUND : FWP_E_INVALID_HANDLE;
}
DWORD WINAPI IkeextSaGetById2(HANDLE e, UINT64 id, const GUID *sa_lookup_ctx, void **sa)
{
    return IkeextSaGetById1(e, id, sa_lookup_ctx, sa);
}
DWORD WINAPI IkeextSaDbGetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return FwpsAleEndpointGetSecurityInfo0(e, si, o, g, d, s, sd); }
DWORD WINAPI IkeextSaDbSetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return FwpsAleEndpointSetSecurityInfo0(e, si, o, g, d, s); }
DWORD WINAPI IkeextSaUpdateAdditionalAddressesByTunnelId0(HANDLE e, UINT64 tunnel_id, void *a3, void *a4, void *a5)
{
    return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE;
}
DWORD WINAPI IkeextSaUpdatePreferredAddressesByTunnelId0(HANDLE e, UINT64 tunnel_id, void *a3, void *a4, void *a5)
{
    return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE;
}

/* Fwpp / Fwpi / WfpRIO / Trace / Legacy Wfp helpers */

DWORD WINAPI FwppConnectionGetByIPsecInfo(HANDLE e, void *a2, void *a3, void *a4, void **conn)
{
    if (!conn) return FWP_E_NULL_POINTER;
    *conn = NULL;
    return fwp_engine_is_valid(e) ? FWP_E_NOT_FOUND : FWP_E_INVALID_HANDLE;
}

DWORD WINAPI FwppConnectionGetByS2STunnelId(HANDLE e, UINT64 id, void **conn)
{
    if (!conn) return FWP_E_NULL_POINTER;
    *conn = NULL;
    return fwp_engine_is_valid(e) ? FWP_E_NOT_FOUND : FWP_E_INVALID_HANDLE;
}

DWORD WINAPI FwppConnectionGetS2STunnelId(HANDLE e, UINT64 id, void *out)
{
    if (!out) return FWP_E_NULL_POINTER;
    return fwp_engine_is_valid(e) ? FWP_E_NOT_FOUND : FWP_E_INVALID_HANDLE;
}

DWORD WINAPI FwppGetMD5HashBytes(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FwppIPsecSaContextCreate(HANDLE e, UINT64 a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    return fwp_engine_is_valid(e) ? ERROR_NOT_SUPPORTED : FWP_E_INVALID_HANDLE;
}

DWORD WINAPI FwpiExpandCriteria0(void *a1, void *a2, void *a3, void *a4, void *a5) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI FwpiFreeCriteria0(void *a1, void *a2) { return ERROR_SUCCESS; }
DWORD WINAPI FwpiVpnTriggerAddAppSids(void *a1, void *a2, void *a3) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI FwpiVpnTriggerAddFilePaths(void *a1, void *a2, void *a3) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI FwpiVpnTriggerAddSecurityDescriptor(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI FwpiVpnTriggerConfigureParameters(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI FwpiVpnTriggerEventSubscribe0(void *a1, void *a2, void *a3, void *a4, void *a5) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI FwpiVpnTriggerEventUnsubscribe0(void *a1, void *a2) { return ERROR_SUCCESS; }
DWORD WINAPI FwpiVpnTriggerInitializeNrptTriggering(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI FwpiVpnTriggerRemoveAppSids(void *a1) { return ERROR_SUCCESS; }
DWORD WINAPI FwpiVpnTriggerRemoveFilePaths(void *a1) { return ERROR_SUCCESS; }
DWORD WINAPI FwpiVpnTriggerRemoveSecurityDescriptor(void *a1) { return ERROR_SUCCESS; }
DWORD WINAPI FwpiVpnTriggerResetNrptTriggering(void *a1) { return ERROR_SUCCESS; }
DWORD WINAPI FwpiVpnTriggerSetStateDisconnected(void *a1, void *a2) { return ERROR_SUCCESS; }
DWORD WINAPI FwpiVpnTriggerUninitializeNrptTriggering(void *a1) { return ERROR_SUCCESS; }

DWORD WINAPI GetUnifiedTraceHandle(void *a1) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI NamespaceCallout(void *a1, void *a2, void *a3) { return ERROR_NOT_SUPPORTED; }

DWORD WINAPI WfpCloseDPConfigureHandle(HANDLE h)
{
    if (h && h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    return ERROR_SUCCESS;
}

DWORD WINAPI WfpConfigureDPSecurityDescriptor(void *a1, void *a2, void *a3) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpCreateDPConfigureHandle(HANDLE *h)
{
    if (!h) return FWP_E_NULL_POINTER;
    *h = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WfpRIOChannelClose(HANDLE h)
{
    if (h && h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    return ERROR_SUCCESS;
}

DWORD WINAPI WFPRIODequeueCompletion(void *a1, void *a2, void *a3) { return 0; }
DWORD WINAPI WfpRIOCleanupRequestQueue(void *a1, void *a2) { return ERROR_SUCCESS; }
DWORD WINAPI WfpRIOCloseCompletionQueue(void *a1, void *a2) { return ERROR_SUCCESS; }
DWORD WINAPI WfpRIOCreateChannel(void *a1, void *a2, void *a3) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIOCreateCompletionQueue(void *a1, void *a2, void *a3, void *a4) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIOCreateRequestQueue(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIODeregisterBuffer(void *a1, void *a2, void *a3) { return ERROR_SUCCESS; }
DWORD WINAPI WfpRIOIndicateActivityThreshold(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIONotify(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIOReceive(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIORegisterBuffer(void *a1, void *a2, void *a3, void *a4) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIOResume(void *a1) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIOSend(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpRIOSuspend(void *a1) { return ERROR_NOT_SUPPORTED; }

/* Legacy Wine spec exports (not present on modern Win64, kept resolved for compatibility) */
DWORD WINAPI WfpClearIpsecProposal(void *a1) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpFillIkeProposal(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpFillIpsecProposal(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpFilterListDestroy(void *a1) { return ERROR_SUCCESS; }
DWORD WINAPI WfpFilterListIpsecTransportV4Create(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpFilterListIpsecTransportV6Create(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
DWORD WINAPI WfpGetV4TransportSaSelectors(void *a1, void *a2) { return ERROR_NOT_SUPPORTED; }
void WINAPI wfpdiagW(HWND hwnd, HINSTANCE hinst, LPWSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, hinst, debugstr_w(cmdline), show);
}
