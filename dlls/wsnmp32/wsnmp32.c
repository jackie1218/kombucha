/*
 * Copyright 2012 Stefan Leichter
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "windef.h"
#include "winbase.h"
#include "winsnmp.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wsnmp32);

typedef HANDLE HSNMP_ENTITY;
typedef HANDLE HSNMP_CONTEXT;
typedef HANDLE HSNMP_PDU;
typedef HANDLE HSNMP_VBL;
typedef smiUINT32 smiTIMETICKS;

typedef struct
{
    smiUINT32 len;
    smiUINT32 *ptr;
} smiOID, *smiLPOID;

typedef struct
{
    smiUINT32 len;
    unsigned char *ptr;
} smiOCTETS, *smiLPOCTETS;

#define SNMPAPI_OTHER_ERROR 99
#define SNMPAPI_ALLOC_ERROR 2
#define SNMPAPI_OID_INVALID 7
#define SNMPAPI_SYNTAX_OPAQUE 0x44

static smiUINT32 g_translate_mode = SNMPAPI_UNTRANSLATED_V1;
static smiUINT32 g_retransmit_mode = SNMPAPI_ON;
static smiUINT32 g_last_error = SNMPAPI_SUCCESS;

SNMPAPI_STATUS WINAPI SnmpCleanup( void )
{
    TRACE( "()\n" );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpCleanupEx( void )
{
    TRACE( "()\n" );
    return SNMPAPI_SUCCESS;
}

HSNMP_SESSION WINAPI SnmpOpen( HWND hwnd, UINT msg )
{
    FIXME( "%p %u\n", hwnd, msg );
    g_last_error = SNMPAPI_OTHER_ERROR;
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpGetRetransmitMode( smiLPUINT32 retransmit_mode )
{
    TRACE( "(%p)\n", retransmit_mode );
    if (!retransmit_mode) return SNMPAPI_FAILURE;
    *retransmit_mode = g_retransmit_mode;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpSetRetransmitMode( smiUINT32 retransmit_mode )
{
    TRACE( "%u\n", retransmit_mode );
    g_retransmit_mode = retransmit_mode;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpGetTranslateMode( smiLPUINT32 translate_mode )
{
    TRACE( "(%p)\n", translate_mode );
    if (!translate_mode) return SNMPAPI_FAILURE;
    *translate_mode = g_translate_mode;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpSetTranslateMode( smiUINT32 translate_mode )
{
    TRACE( "%u\n", translate_mode );
    g_translate_mode = translate_mode;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpStartup( smiLPUINT32 major, smiLPUINT32 minor, smiLPUINT32 level,
                                   smiLPUINT32 translate_mode, smiLPUINT32 retransmit_mode )
{
    TRACE( "%p, %p, %p, %p, %p\n", major, minor, level, translate_mode, retransmit_mode );

    if (major) *major = 2;
    if (minor) *minor = 0;
    if (level) *level = SNMPAPI_V2_SUPPORT;
    if (translate_mode) *translate_mode = g_translate_mode;
    if (retransmit_mode) *retransmit_mode = g_retransmit_mode;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpStartupEx( smiLPUINT32 major, smiLPUINT32 minor, smiLPUINT32 level,
                                     smiLPUINT32 translate_mode, smiLPUINT32 retransmit_mode )
{
    return SnmpStartup( major, minor, level, translate_mode, retransmit_mode );
}

SNMPAPI_STATUS WINAPI SnmpGetTimeout( HSNMP_ENTITY entity, smiTIMETICKS *policy_timeout,
                                      smiTIMETICKS *actual_timeout )
{
    FIXME( "(%p, %p, %p) stub\n", entity, policy_timeout, actual_timeout );
    if (policy_timeout) *policy_timeout = 100;
    if (actual_timeout) *actual_timeout = 100;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpSetTimeout( HSNMP_ENTITY entity, smiTIMETICKS policy_timeout )
{
    FIXME( "(%p, %u) stub\n", entity, policy_timeout );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpGetRetry( HSNMP_ENTITY entity, smiLPUINT32 policy_retry,
                                    smiLPUINT32 actual_retry )
{
    FIXME( "(%p, %p, %p) stub\n", entity, policy_retry, actual_retry );
    if (policy_retry) *policy_retry = 3;
    if (actual_retry) *actual_retry = 3;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpSetRetry( HSNMP_ENTITY entity, smiUINT32 policy_retry )
{
    FIXME( "(%p, %u) stub\n", entity, policy_retry );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpConveyAgentAddress( smiUINT32 mode )
{
    FIXME( "(%u) stub\n", mode );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpSetAgentAddress( const char *addr )
{
    FIXME( "(%s) stub\n", debugstr_a(addr) );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpGetVendorInfo( void *vendor_info )
{
    FIXME( "(%p) stub\n", vendor_info );
    if (!vendor_info) return SNMPAPI_FAILURE;
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpClose( HSNMP_SESSION session )
{
    FIXME( "(%p) stub\n", session );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpSendMsg( HSNMP_SESSION session, HSNMP_ENTITY src_entity,
                                   HSNMP_ENTITY dst_entity, HSNMP_CONTEXT context, HSNMP_PDU pdu )
{
    FIXME( "(%p, %p, %p, %p, %p) stub\n", session, src_entity, dst_entity, context, pdu );
    g_last_error = SNMPAPI_OTHER_ERROR;
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpRecvMsg( HSNMP_SESSION session, HSNMP_ENTITY *src_entity,
                                   HSNMP_ENTITY *dst_entity, HSNMP_CONTEXT *context, HSNMP_PDU *pdu )
{
    FIXME( "(%p, %p, %p, %p, %p) stub\n", session, src_entity, dst_entity, context, pdu );
    g_last_error = SNMPAPI_OTHER_ERROR;
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpRegister( HSNMP_SESSION session, HSNMP_ENTITY src_entity,
                                    HSNMP_ENTITY dst_entity, HSNMP_CONTEXT context,
                                    const smiOID *notification, smiUINT32 state )
{
    FIXME( "(%p, %p, %p, %p, %p, %u) stub\n",
           session, src_entity, dst_entity, context, notification, state );
    g_last_error = SNMPAPI_OTHER_ERROR;
    return SNMPAPI_FAILURE;
}

HSNMP_SESSION WINAPI SnmpCreateSession( HWND hwnd, UINT msg, void *callback, void *client_data )
{
    FIXME( "(%p, %u, %p, %p) stub\n", hwnd, msg, callback, client_data );
    g_last_error = SNMPAPI_OTHER_ERROR;
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpListen( HSNMP_ENTITY entity, SNMPAPI_STATUS status )
{
    FIXME( "(%p, %u) stub\n", entity, status );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpListenEx( HSNMP_ENTITY entity, SNMPAPI_STATUS status, smiUINT32 use_entity_addr )
{
    FIXME( "(%p, %u, %u) stub\n", entity, status, use_entity_addr );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpCancelMsg( HSNMP_SESSION session, smiINT32 req_id )
{
    FIXME( "(%p, %d) stub\n", session, req_id );
    return SNMPAPI_FAILURE;
}

HSNMP_ENTITY WINAPI SnmpStrToEntity( HSNMP_SESSION session, LPCSTR string )
{
    FIXME( "(%p, %s) stub\n", session, debugstr_a(string) );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpEntityToStr( HSNMP_ENTITY entity, smiUINT32 size, LPSTR string )
{
    FIXME( "(%p, %u, %p) stub\n", entity, size, string );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpFreeEntity( HSNMP_ENTITY entity )
{
    FIXME( "(%p) stub\n", entity );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpSetPort( HSNMP_ENTITY entity, UINT port )
{
    FIXME( "(%p, %u) stub\n", entity, port );
    return SNMPAPI_SUCCESS;
}

HSNMP_CONTEXT WINAPI SnmpStrToContext( HSNMP_SESSION session, const smiOCTETS *string )
{
    FIXME( "(%p, %p) stub\n", session, string );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpContextToStr( HSNMP_CONTEXT context, smiLPOCTETS string )
{
    FIXME( "(%p, %p) stub\n", context, string );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpFreeContext( HSNMP_CONTEXT context )
{
    FIXME( "(%p) stub\n", context );
    return SNMPAPI_SUCCESS;
}

HSNMP_PDU WINAPI SnmpCreatePdu( HSNMP_SESSION session, smiINT pdu_type, smiINT32 req_id,
                                smiINT err_status, smiINT err_index, HSNMP_VBL varbindlist )
{
    FIXME( "(%p, %d, %d, %d, %d, %p) stub\n",
           session, pdu_type, req_id, err_status, err_index, varbindlist );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpGetPduData( HSNMP_PDU pdu, smiLPINT pdu_type, smiLPINT32 req_id,
                                      smiLPINT err_status, smiLPINT err_index, HSNMP_VBL *varbindlist )
{
    FIXME( "(%p, %p, %p, %p, %p, %p) stub\n",
           pdu, pdu_type, req_id, err_status, err_index, varbindlist );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpSetPduData( HSNMP_PDU pdu, const smiINT *pdu_type, const smiINT32 *req_id,
                                      const smiINT *non_repeaters, const smiINT *max_repetitions,
                                      const HSNMP_VBL *varbindlist )
{
    FIXME( "(%p, %p, %p, %p, %p, %p) stub\n",
           pdu, pdu_type, req_id, non_repeaters, max_repetitions, varbindlist );
    return SNMPAPI_FAILURE;
}

HSNMP_PDU WINAPI SnmpDuplicatePdu( HSNMP_SESSION session, HSNMP_PDU pdu )
{
    FIXME( "(%p, %p) stub\n", session, pdu );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpFreePdu( HSNMP_PDU pdu )
{
    FIXME( "(%p) stub\n", pdu );
    return SNMPAPI_SUCCESS;
}

HSNMP_VBL WINAPI SnmpCreateVbl( HSNMP_SESSION session, const smiOID *name, const void *value )
{
    FIXME( "(%p, %p, %p) stub\n", session, name, value );
    return SNMPAPI_FAILURE;
}

HSNMP_VBL WINAPI SnmpDuplicateVbl( HSNMP_SESSION session, HSNMP_VBL vbl )
{
    FIXME( "(%p, %p) stub\n", session, vbl );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpFreeVbl( HSNMP_VBL vbl )
{
    FIXME( "(%p) stub\n", vbl );
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpCountVbl( HSNMP_VBL vbl )
{
    FIXME( "(%p) stub\n", vbl );
    return 0;
}

SNMPAPI_STATUS WINAPI SnmpGetVb( HSNMP_VBL vbl, smiUINT32 index, smiLPOID name, void *value )
{
    FIXME( "(%p, %u, %p, %p) stub\n", vbl, index, name, value );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpSetVb( HSNMP_VBL vbl, smiUINT32 index, const smiOID *name, const void *value )
{
    FIXME( "(%p, %u, %p, %p) stub\n", vbl, index, name, value );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpDeleteVb( HSNMP_VBL vbl, smiUINT32 index )
{
    FIXME( "(%p, %u) stub\n", vbl, index );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpFreeDescriptor( smiUINT32 syntax, smiLPOCTETS descriptor )
{
    TRACE( "(%#x, %p)\n", syntax, descriptor );
    if (!descriptor) return SNMPAPI_FAILURE;
    HeapFree( GetProcessHeap(), 0, descriptor->ptr );
    descriptor->ptr = NULL;
    descriptor->len = 0;
    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpEncodeMsg( HSNMP_SESSION session, HSNMP_ENTITY src_entity,
                                     HSNMP_ENTITY dst_entity, HSNMP_CONTEXT context,
                                     HSNMP_PDU pdu, smiLPOCTETS msg_buf_desc )
{
    FIXME( "(%p, %p, %p, %p, %p, %p) stub\n",
           session, src_entity, dst_entity, context, pdu, msg_buf_desc );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpDecodeMsg( HSNMP_SESSION session, HSNMP_ENTITY *src_entity,
                                     HSNMP_ENTITY *dst_entity, HSNMP_CONTEXT *context,
                                     HSNMP_PDU *pdu, const smiOCTETS *msg_buf_desc )
{
    FIXME( "(%p, %p, %p, %p, %p, %p) stub\n",
           session, src_entity, dst_entity, context, pdu, msg_buf_desc );
    return SNMPAPI_FAILURE;
}

SNMPAPI_STATUS WINAPI SnmpStrToOid( LPCSTR string, smiLPOID dst_oid )
{
    const char *p;
    smiUINT32 count = 0, i = 0;
    smiUINT32 *ids;

    TRACE( "(%s, %p)\n", debugstr_a(string), dst_oid );

    if (!string || !*string || !dst_oid)
    {
        g_last_error = SNMPAPI_OID_INVALID;
        return SNMPAPI_FAILURE;
    }

    p = string;
    while (*p)
    {
        char *end;
        strtoul( p, &end, 10 );
        if (end == p || (*end && *end != '.'))
        {
            g_last_error = SNMPAPI_OID_INVALID;
            return SNMPAPI_FAILURE;
        }
        count++;
        p = *end ? end + 1 : end;
    }

    ids = HeapAlloc( GetProcessHeap(), 0, count * sizeof(smiUINT32) );
    if (!ids)
    {
        g_last_error = SNMPAPI_ALLOC_ERROR;
        return SNMPAPI_FAILURE;
    }

    p = string;
    while (*p && i < count)
    {
        char *end;
        ids[i++] = strtoul( p, &end, 10 );
        p = *end ? end + 1 : end;
    }

    dst_oid->len = count;
    dst_oid->ptr = ids;
    return count;
}

SNMPAPI_STATUS WINAPI SnmpOidToStr( const smiOID *src_oid, smiUINT32 size, LPSTR string )
{
    smiUINT32 i, pos = 0;

    TRACE( "(%p, %u, %p)\n", src_oid, size, string );

    if (!src_oid || !src_oid->ptr || !src_oid->len || !string || !size)
        return SNMPAPI_FAILURE;

    for (i = 0; i < src_oid->len; i++)
    {
        int n = snprintf( string + pos, size - pos, i ? ".%u" : "%u", src_oid->ptr[i] );
        if (n < 0 || pos + (smiUINT32)n >= size)
            return SNMPAPI_FAILURE;
        pos += n;
    }
    return pos + 1;
}

SNMPAPI_STATUS WINAPI SnmpOidCopy( const smiOID *src_oid, smiLPOID dst_oid )
{
    smiUINT32 *ids;

    TRACE( "(%p, %p)\n", src_oid, dst_oid );

    if (!src_oid || !src_oid->ptr || !src_oid->len || !dst_oid)
        return SNMPAPI_FAILURE;

    ids = HeapAlloc( GetProcessHeap(), 0, src_oid->len * sizeof(smiUINT32) );
    if (!ids) return SNMPAPI_FAILURE;

    memcpy( ids, src_oid->ptr, src_oid->len * sizeof(smiUINT32) );
    dst_oid->len = src_oid->len;
    dst_oid->ptr = ids;
    return src_oid->len;
}

SNMPAPI_STATUS WINAPI SnmpOidCompare( const smiOID *oid1, const smiOID *oid2,
                                      smiUINT32 maxlen, smiLPINT result )
{
    smiUINT32 i, limit;

    TRACE( "(%p, %p, %u, %p)\n", oid1, oid2, maxlen, result );

    if (!oid1 || !oid2 || !result) return SNMPAPI_FAILURE;

    limit = oid1->len < oid2->len ? oid1->len : oid2->len;
    if (maxlen && maxlen < limit) limit = maxlen;

    for (i = 0; i < limit; i++)
    {
        if (oid1->ptr[i] < oid2->ptr[i])
        {
            *result = -1;
            return SNMPAPI_SUCCESS;
        }
        if (oid1->ptr[i] > oid2->ptr[i])
        {
            *result = 1;
            return SNMPAPI_SUCCESS;
        }
    }

    if (maxlen && limit == maxlen)
        *result = 0;
    else if (oid1->len < oid2->len)
        *result = -1;
    else if (oid1->len > oid2->len)
        *result = 1;
    else
        *result = 0;

    return SNMPAPI_SUCCESS;
}

SNMPAPI_STATUS WINAPI SnmpGetLastError( HSNMP_SESSION session )
{
    TRACE( "(%p)\n", session );
    return g_last_error;
}
