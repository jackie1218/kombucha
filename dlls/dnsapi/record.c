/*
 * DNS support
 *
 * Copyright (C) 2006 Hans Leidekker
 * Copyright (C) 2021 Alexandre Julliard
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
#include "winnls.h"
#include "windns.h"

#include "wine/asm.h"
#include "wine/debug.h"
#include "dnsapi.h"

WINE_DEFAULT_DEBUG_CHANNEL(dnsapi);

const char *debugstr_type( unsigned short type )
{
    switch (type)
    {
#define X(x)    case (x): return #x;
    X(DNS_TYPE_ZERO)
    X(DNS_TYPE_A)
    X(DNS_TYPE_NS)
    X(DNS_TYPE_MD)
    X(DNS_TYPE_MF)
    X(DNS_TYPE_CNAME)
    X(DNS_TYPE_SOA)
    X(DNS_TYPE_MB)
    X(DNS_TYPE_MG)
    X(DNS_TYPE_MR)
    X(DNS_TYPE_NULL)
    X(DNS_TYPE_WKS)
    X(DNS_TYPE_PTR)
    X(DNS_TYPE_HINFO)
    X(DNS_TYPE_MINFO)
    X(DNS_TYPE_MX)
    X(DNS_TYPE_TEXT)
    X(DNS_TYPE_RP)
    X(DNS_TYPE_AFSDB)
    X(DNS_TYPE_X25)
    X(DNS_TYPE_ISDN)
    X(DNS_TYPE_RT)
    X(DNS_TYPE_NSAP)
    X(DNS_TYPE_NSAPPTR)
    X(DNS_TYPE_SIG)
    X(DNS_TYPE_KEY)
    X(DNS_TYPE_PX)
    X(DNS_TYPE_GPOS)
    X(DNS_TYPE_AAAA)
    X(DNS_TYPE_LOC)
    X(DNS_TYPE_NXT)
    X(DNS_TYPE_EID)
    X(DNS_TYPE_NIMLOC)
    X(DNS_TYPE_SRV)
    X(DNS_TYPE_ATMA)
    X(DNS_TYPE_NAPTR)
    X(DNS_TYPE_KX)
    X(DNS_TYPE_CERT)
    X(DNS_TYPE_A6)
    X(DNS_TYPE_DNAME)
    X(DNS_TYPE_SINK)
    X(DNS_TYPE_OPT)
    X(DNS_TYPE_UINFO)
    X(DNS_TYPE_UID)
    X(DNS_TYPE_GID)
    X(DNS_TYPE_UNSPEC)
    X(DNS_TYPE_ADDRS)
    X(DNS_TYPE_TKEY)
    X(DNS_TYPE_TSIG)
    X(DNS_TYPE_IXFR)
    X(DNS_TYPE_AXFR)
    X(DNS_TYPE_MAILB)
    X(DNS_TYPE_MAILA)
    X(DNS_TYPE_ANY)
    X(DNS_TYPE_WINS)
    X(DNS_TYPE_WINSR)
#undef X
    default: return wine_dbg_sprintf( "0x%04x", type );
    }
}

static const char *debugstr_section( DNS_SECTION section )
{
    switch (section)
    {
    case DnsSectionQuestion:  return "Question";
    case DnsSectionAnswer:    return "Answer";
    case DnsSectionAuthority: return "Authority";
    case DnsSectionAddtional: return "Additional";
    default: return "??";
    }
}

static int strcmpX( const void *str1, const void *str2, BOOL wide )
{
    if (str1 == str2) return 0;
    if (!str1 || !str2) return 1;
    if (wide)
        return lstrcmpiW( str1, str2 );
    else
        return lstrcmpiA( str1, str2 );
}

static WORD get_word( const BYTE **ptr )
{
    WORD ret = ((*ptr)[0] << 8) + (*ptr)[1];
    *ptr += sizeof(WORD);
    return ret;
}

static DWORD get_dword( const BYTE **ptr )
{
    DWORD ret = ((*ptr)[0] << 24) + ((*ptr)[1] << 16) + ((*ptr)[2] << 8) + (*ptr)[3];
    *ptr += sizeof(DWORD);
    return ret;
}

static const BYTE *skip_name( const BYTE *ptr, const BYTE *end )
{
    BYTE len;

    while (ptr < end && (len = *ptr++))
    {
        switch (len & 0xc0)
        {
        case 0:
            ptr += len;
            continue;
        case 0xc0:
            ptr++;
            break;
        default:
            return NULL;
        }
        break;
    }
    if (ptr < end) return ptr;
    return NULL;
}

static const BYTE *skip_record( const BYTE *ptr, const BYTE *end, DNS_SECTION section )
{
    WORD len;

    if (!(ptr = skip_name( ptr, end ))) return NULL;
    ptr += 2;  /* type */
    ptr += 2;  /* class */
    if (section != DnsSectionQuestion)
    {
        ptr += 4;  /* ttl */
        if (ptr + 2 > end) return NULL;
        len = get_word( &ptr );
        ptr += len;
    }
    if (ptr > end) return NULL;
    return ptr;
}

static const BYTE *get_name( const BYTE *base, const BYTE *end, const BYTE *ptr,
                             char name[DNS_MAX_NAME_BUFFER_LENGTH] )
{
    BYTE len;
    char *out = name;
    const BYTE *next = NULL;
    int loop = 0;

    while (ptr < end && (len = *ptr++))
    {
        switch (len & 0xc0)
        {
        case 0:
            if (out + len + 1 >= name + DNS_MAX_NAME_BUFFER_LENGTH) return NULL;
            if (out > name) *out++ = '.';
            memcpy( out, ptr, len );
            out += len;
            ptr += len;
            continue;
        case 0xc0:
            if (!next) next = ptr + 1;
            if (++loop >= end - base) return NULL;
            if (ptr < end) ptr = base + ((len & 0x3f) << 8) + *ptr;
            break;
        default:
            return NULL;
        }
    }
    if (ptr > end) return NULL;
    if (out == name) *out++ = '.';
    *out = 0;
    return next ? next : ptr;
}

/******************************************************************************
 * DnsRecordCompare                        [DNSAPI.@]
 *
 */
BOOL WINAPI DnsRecordCompare( DNS_RECORD *r1, DNS_RECORD *r2 )
{
    BOOL wide;
    unsigned int i;

    TRACE( "(%p,%p)\n", r1, r2 );

    if (r1->wType            != r2->wType            ||
        r1->wDataLength      != r2->wDataLength      ||
        r1->Flags.S.Section  != r2->Flags.S.Section  ||
        r1->Flags.S.Delete   != r2->Flags.S.Delete   ||
        r1->Flags.S.Unused   != r2->Flags.S.Unused   ||
        (r1->Flags.S.Reserved & ~0x30) != (r2->Flags.S.Reserved & ~0x30) ||
        r1->dwReserved       != r2->dwReserved) return FALSE;

    wide = (r1->Flags.S.CharSet == DnsCharSetUnicode || r1->Flags.S.CharSet == DnsCharSetUnknown);
    if (strcmpX( r1->pName, r2->pName, wide )) return FALSE;

    switch (r1->wType)
    {
    case DNS_TYPE_A:
    {
        if (r1->Data.A.IpAddress != r2->Data.A.IpAddress) return FALSE;
        break;
    }
    case DNS_TYPE_SOA:
    {
        if (r1->Data.SOA.dwSerialNo   != r2->Data.SOA.dwSerialNo ||
            r1->Data.SOA.dwRefresh    != r2->Data.SOA.dwRefresh  ||
            r1->Data.SOA.dwRetry      != r2->Data.SOA.dwRetry    ||
            r1->Data.SOA.dwExpire     != r2->Data.SOA.dwExpire   ||
            r1->Data.SOA.dwDefaultTtl != r2->Data.SOA.dwDefaultTtl)
            return FALSE;
        if (strcmpX( r1->Data.SOA.pNamePrimaryServer, r2->Data.SOA.pNamePrimaryServer, wide ) ||
            strcmpX( r1->Data.SOA.pNameAdministrator, r2->Data.SOA.pNameAdministrator, wide ))
            return FALSE;
        break;
    }
    case DNS_TYPE_PTR:
    case DNS_TYPE_NS:
    case DNS_TYPE_CNAME:
    case DNS_TYPE_DNAME:
    case DNS_TYPE_MB:
    case DNS_TYPE_MD:
    case DNS_TYPE_MF:
    case DNS_TYPE_MG:
    case DNS_TYPE_MR:
    {
        if (strcmpX( r1->Data.PTR.pNameHost, r2->Data.PTR.pNameHost, wide )) return FALSE;
        break;
    }
    case DNS_TYPE_MINFO:
    case DNS_TYPE_RP:
    {
        if (strcmpX( r1->Data.MINFO.pNameMailbox, r2->Data.MINFO.pNameMailbox, wide ) ||
            strcmpX( r1->Data.MINFO.pNameErrorsMailbox, r2->Data.MINFO.pNameErrorsMailbox, wide ))
            return FALSE;
        break;
    }
    case DNS_TYPE_MX:
    case DNS_TYPE_AFSDB:
    case DNS_TYPE_RT:
    {
        if (r1->Data.MX.wPreference != r2->Data.MX.wPreference)
            return FALSE;
        if (strcmpX( r1->Data.MX.pNameExchange, r2->Data.MX.pNameExchange, wide ))
            return FALSE;
        break;
    }
    case DNS_TYPE_HINFO:
    case DNS_TYPE_ISDN:
    case DNS_TYPE_TEXT:
    case DNS_TYPE_X25:
    {
        if (r1->Data.TXT.dwStringCount != r2->Data.TXT.dwStringCount)
            return FALSE;
        for (i = 0; i < r1->Data.TXT.dwStringCount; i++)
        {
            if (strcmpX( r1->Data.TXT.pStringArray[i], r2->Data.TXT.pStringArray[i], wide ))
                return FALSE;
        }
        break;
    }
    case DNS_TYPE_NULL:
    {
        if (r1->Data.Null.dwByteCount != r2->Data.Null.dwByteCount)
            return FALSE;
        if (memcmp( r1->Data.Null.Data,
                    r2->Data.Null.Data, r1->Data.Null.dwByteCount ))
            return FALSE;
        break;
    }
    case DNS_TYPE_OPT:
    {
        if (r1->Data.Opt.wDataLength != r2->Data.Opt.wDataLength)
            return FALSE;
        /* ignore wPad */
        if (memcmp( r1->Data.Opt.Data,
                    r2->Data.Opt.Data, r1->Data.Opt.wDataLength ))
            return FALSE;
        break;
    }
    case DNS_TYPE_AAAA:
    {
        for (i = 0; i < sizeof(IP6_ADDRESS)/sizeof(DWORD); i++)
        {
            if (r1->Data.AAAA.Ip6Address.IP6Dword[i] !=
                r2->Data.AAAA.Ip6Address.IP6Dword[i]) return FALSE;
        }
        break;
    }
    case DNS_TYPE_KEY:
    case DNS_TYPE_DNSKEY:
    {
        if (r1->Data.KEY.wFlags      != r2->Data.KEY.wFlags      ||
            r1->Data.KEY.chProtocol  != r2->Data.KEY.chProtocol  ||
            r1->Data.KEY.chAlgorithm != r2->Data.KEY.chAlgorithm ||
            r1->Data.KEY.wKeyLength  != r2->Data.KEY.wKeyLength)
            return FALSE;
        if (memcmp( r1->Data.KEY.Key, r2->Data.KEY.Key, r1->Data.KEY.wKeyLength ))
            return FALSE;
        break;
    }
    case DNS_TYPE_DS:
    {
        if (r1->Data.DS.wKeyTag       != r2->Data.DS.wKeyTag       ||
            r1->Data.DS.chAlgorithm   != r2->Data.DS.chAlgorithm   ||
            r1->Data.DS.chDigestType  != r2->Data.DS.chDigestType  ||
            r1->Data.DS.wDigestLength != r2->Data.DS.wDigestLength)
            return FALSE;
        if (memcmp( r1->Data.DS.Digest, r2->Data.DS.Digest, r1->Data.DS.wDigestLength ))
            return FALSE;
        break;
    }
    case DNS_TYPE_SIG:
    case DNS_TYPE_RRSIG:
    {
        if (strcmpX( r1->Data.SIG.pNameSigner, r2->Data.SIG.pNameSigner, wide ))
            return FALSE;
        if (r1->Data.SIG.wTypeCovered  != r2->Data.SIG.wTypeCovered  ||
            r1->Data.SIG.chAlgorithm   != r2->Data.SIG.chAlgorithm   ||
            r1->Data.SIG.chLabelCount  != r2->Data.SIG.chLabelCount  ||
            r1->Data.SIG.dwOriginalTtl != r2->Data.SIG.dwOriginalTtl ||
            r1->Data.SIG.dwExpiration  != r2->Data.SIG.dwExpiration  ||
            r1->Data.SIG.dwTimeSigned  != r2->Data.SIG.dwTimeSigned  ||
            r1->Data.SIG.wKeyTag       != r2->Data.SIG.wKeyTag       ||
            r1->Data.SIG.wSignatureLength != r2->Data.SIG.wSignatureLength)
            return FALSE;
        if (memcmp( r1->Data.SIG.Signature, r2->Data.SIG.Signature, r1->Data.SIG.wSignatureLength ))
            return FALSE;
        break;
    }
    case DNS_TYPE_NSEC:
    {
        if (strcmpX( r1->Data.NSEC.pNextDomainName, r2->Data.NSEC.pNextDomainName, wide ))
            return FALSE;
        if (r1->Data.NSEC.wTypeBitMapsLength != r2->Data.NSEC.wTypeBitMapsLength)
            return FALSE;
        if (memcmp( r1->Data.NSEC.TypeBitMaps, r2->Data.NSEC.TypeBitMaps, r1->Data.NSEC.wTypeBitMapsLength ))
            return FALSE;
        break;
    }
    case DNS_TYPE_NAPTR:
    {
        if (r1->Data.NAPTR.wOrder      != r2->Data.NAPTR.wOrder ||
            r1->Data.NAPTR.wPreference != r2->Data.NAPTR.wPreference)
            return FALSE;
        if (strcmpX( r1->Data.NAPTR.pFlags, r2->Data.NAPTR.pFlags, wide ) ||
            strcmpX( r1->Data.NAPTR.pService, r2->Data.NAPTR.pService, wide ) ||
            strcmpX( r1->Data.NAPTR.pRegularExpression, r2->Data.NAPTR.pRegularExpression, wide ) ||
            strcmpX( r1->Data.NAPTR.pReplacement, r2->Data.NAPTR.pReplacement, wide ))
            return FALSE;
        break;
    }
    case DNS_TYPE_ATMA:
    {
        if (r1->Data.ATMA.AddressType != r2->Data.ATMA.AddressType)
            return FALSE;
        for (i = 0; i < DNS_ATMA_MAX_ADDR_LENGTH; i++)
        {
            if (r1->Data.ATMA.Address[i] != r2->Data.ATMA.Address[i])
                return FALSE;
        }
        break;
    }
    case DNS_TYPE_NXT:
    {
        if (strcmpX( r1->Data.NXT.pNameNext, r2->Data.NXT.pNameNext, wide )) return FALSE;
        if (r1->Data.NXT.wNumTypes != r2->Data.NXT.wNumTypes) return FALSE;
        if (memcmp( r1->Data.NXT.wTypes, r2->Data.NXT.wTypes,
                    r1->wDataLength - sizeof(DNS_NXT_DATAA) + sizeof(WORD) ))
            return FALSE;
        break;
    }
    case DNS_TYPE_SRV:
    {
        if (strcmpX( r1->Data.SRV.pNameTarget, r2->Data.SRV.pNameTarget, wide )) return FALSE;
        if (r1->Data.SRV.wPriority != r2->Data.SRV.wPriority ||
            r1->Data.SRV.wWeight   != r2->Data.SRV.wWeight   ||
            r1->Data.SRV.wPort     != r2->Data.SRV.wPort)
            return FALSE;
        break;
    }
    case DNS_TYPE_TKEY:
    {
        if (strcmpX( r1->Data.TKEY.pNameAlgorithm, r2->Data.TKEY.pNameAlgorithm, wide ))
            return FALSE;
        if (r1->Data.TKEY.dwCreateTime    != r2->Data.TKEY.dwCreateTime     ||
            r1->Data.TKEY.dwExpireTime    != r2->Data.TKEY.dwExpireTime     ||
            r1->Data.TKEY.wMode           != r2->Data.TKEY.wMode            ||
            r1->Data.TKEY.wError          != r2->Data.TKEY.wError           ||
            r1->Data.TKEY.wKeyLength      != r2->Data.TKEY.wKeyLength       ||
            r1->Data.TKEY.wOtherLength    != r2->Data.TKEY.wOtherLength     ||
            r1->Data.TKEY.cAlgNameLength  != r2->Data.TKEY.cAlgNameLength   ||
            r1->Data.TKEY.bPacketPointers != r2->Data.TKEY.bPacketPointers)
            return FALSE;

        /* FIXME: ignoring pAlgorithmPacket field */
        if (memcmp( r1->Data.TKEY.pKey, r2->Data.TKEY.pKey,
                    r1->Data.TKEY.wKeyLength ) ||
            memcmp( r1->Data.TKEY.pOtherData, r2->Data.TKEY.pOtherData,
                    r1->Data.TKEY.wOtherLength )) return FALSE;
        break;
    }
    case DNS_TYPE_TSIG:
    {
        if (strcmpX( r1->Data.TSIG.pNameAlgorithm, r2->Data.TSIG.pNameAlgorithm, wide ))
            return FALSE;
        if (r1->Data.TSIG.i64CreateTime   != r2->Data.TSIG.i64CreateTime    ||
            r1->Data.TSIG.wFudgeTime      != r2->Data.TSIG.wFudgeTime       ||
            r1->Data.TSIG.wOriginalXid    != r2->Data.TSIG.wOriginalXid     ||
            r1->Data.TSIG.wError          != r2->Data.TSIG.wError           ||
            r1->Data.TSIG.wSigLength      != r2->Data.TSIG.wSigLength       ||
            r1->Data.TSIG.wOtherLength    != r2->Data.TSIG.wOtherLength     ||
            r1->Data.TSIG.cAlgNameLength  != r2->Data.TSIG.cAlgNameLength   ||
            r1->Data.TSIG.bPacketPointers != r2->Data.TSIG.bPacketPointers)
            return FALSE;

        /* FIXME: ignoring pAlgorithmPacket field */
        if (memcmp( r1->Data.TSIG.pSignature, r2->Data.TSIG.pSignature,
                    r1->Data.TSIG.wSigLength ) ||
            memcmp( r1->Data.TSIG.pOtherData, r2->Data.TSIG.pOtherData,
                    r1->Data.TSIG.wOtherLength )) return FALSE;
        break;
    }
    case DNS_TYPE_WINS:
    {
        if (r1->Data.WINS.dwMappingFlag    != r2->Data.WINS.dwMappingFlag   ||
            r1->Data.WINS.dwLookupTimeout  != r2->Data.WINS.dwLookupTimeout ||
            r1->Data.WINS.dwCacheTimeout   != r2->Data.WINS.dwCacheTimeout  ||
            r1->Data.WINS.cWinsServerCount != r2->Data.WINS.cWinsServerCount)
            return FALSE;
        if (memcmp( r1->Data.WINS.WinsServers, r2->Data.WINS.WinsServers,
                    r1->wDataLength - sizeof(DNS_WINS_DATA) + sizeof(IP4_ADDRESS) ))
            return FALSE;
        break;
    }
    case DNS_TYPE_WINSR:
    {
        if (r1->Data.WINSR.dwMappingFlag   != r2->Data.WINSR.dwMappingFlag   ||
            r1->Data.WINSR.dwLookupTimeout != r2->Data.WINSR.dwLookupTimeout ||
            r1->Data.WINSR.dwCacheTimeout  != r2->Data.WINSR.dwCacheTimeout)
            return FALSE;
        if (strcmpX( r1->Data.WINSR.pNameResultDomain, r2->Data.WINSR.pNameResultDomain, wide ))
            return FALSE;
        break;
    }
    default:
        FIXME( "unknown type: %s\n", debugstr_type( r1->wType ) );
        return FALSE;
    }
    return TRUE;
}

static void *strdupX( const void *src, DNS_CHARSET in, DNS_CHARSET out )
{
    switch (in)
    {
    case DnsCharSetUnicode:
    {
        switch (out)
        {
        case DnsCharSetUnicode: return wcsdup( src );
        case DnsCharSetUtf8:    return strdup_wu( src );
        case DnsCharSetAnsi:    return strdup_wa( src );
        default:
            WARN( "unhandled target charset: %d\n", out );
            break;
        }
        break;
    }
    case DnsCharSetUtf8:
        switch (out)
        {
        case DnsCharSetUnicode: return strdup_uw( src );
        case DnsCharSetUtf8:    return strdup( src );
        case DnsCharSetAnsi:    return strdup_ua( src );
        default:
            WARN( "unhandled target charset: %d\n", out );
            break;
        }
        break;
    case DnsCharSetAnsi:
        switch (out)
        {
        case DnsCharSetUnicode: return strdup_aw( src );
        case DnsCharSetUtf8:    return strdup_au( src );
        case DnsCharSetAnsi:    return strdup( src );
        default:
            WARN( "unhandled target charset: %d\n", out );
            break;
        }
        break;
    default:
        WARN( "unhandled source charset: %d\n", in );
        break;
    }
    return NULL;
}

static void *strdupX_opt( const void *src, DNS_CHARSET in, DNS_CHARSET out, BOOL *ok )
{
    void *ret;
    if (!src) return NULL;
    ret = strdupX( src, in, out );
    if (!ret) *ok = FALSE;
    return ret;
}

static BOOL get_copy_data_size( const DNS_RECORD *src, size_t *out_size )
{
    size_t sz;

    switch (src->wType)
    {
    case DNS_TYPE_A:
        sz = sizeof(src->Data.A);
        break;
    case DNS_TYPE_AAAA:
        sz = sizeof(src->Data.AAAA);
        break;
    case DNS_TYPE_CNAME:
    case DNS_TYPE_DNAME:
    case DNS_TYPE_MB:
    case DNS_TYPE_MD:
    case DNS_TYPE_MF:
    case DNS_TYPE_MG:
    case DNS_TYPE_MR:
    case DNS_TYPE_NS:
    case DNS_TYPE_PTR:
        sz = sizeof(src->Data.PTR);
        break;
    case DNS_TYPE_SOA:
        sz = sizeof(src->Data.SOA);
        break;
    case DNS_TYPE_MINFO:
    case DNS_TYPE_RP:
        sz = sizeof(src->Data.MINFO);
        break;
    case DNS_TYPE_AFSDB:
    case DNS_TYPE_RT:
    case DNS_TYPE_MX:
        sz = sizeof(src->Data.MX);
        break;
    case DNS_TYPE_HINFO:
    case DNS_TYPE_ISDN:
    case DNS_TYPE_TEXT:
    case DNS_TYPE_X25:
        if (src->Data.TXT.dwStringCount >
            (0xffff - offsetof( DNS_TXT_DATAW, pStringArray[0] )) / sizeof(src->Data.TXT.pStringArray[0]))
            return FALSE;
        sz = offsetof( DNS_TXT_DATAW, pStringArray[0] ) +
             (size_t)src->Data.TXT.dwStringCount * sizeof(src->Data.TXT.pStringArray[0]);
        break;
    case DNS_TYPE_NULL:
        if (src->Data.Null.dwByteCount > 0xffff - offsetof( DNS_NULL_DATA, Data[0] ))
            return FALSE;
        sz = offsetof( DNS_NULL_DATA, Data[0] ) + (size_t)src->Data.Null.dwByteCount;
        break;
    case DNS_TYPE_OPT:
        if (src->Data.OPT.wDataLength > 0xffff - offsetof( DNS_OPT_DATA, Data[0] ))
            return FALSE;
        sz = offsetof( DNS_OPT_DATA, Data[0] ) + (size_t)src->Data.OPT.wDataLength;
        break;
    case DNS_TYPE_WKS:
        sz = src->wDataLength >= offsetof( DNS_WKS_DATA, BitMask ) ? src->wDataLength : sizeof(src->Data.WKS);
        break;
    case DNS_TYPE_KEY:
    case DNS_TYPE_DNSKEY:
        if (src->Data.KEY.wKeyLength > 0xffff - offsetof( DNS_KEY_DATA, Key[0] ))
            return FALSE;
        sz = offsetof( DNS_KEY_DATA, Key[0] ) + (size_t)src->Data.KEY.wKeyLength;
        break;
    case DNS_TYPE_DS:
        if (src->Data.DS.wDigestLength > 0xffff - offsetof( DNS_DS_DATA, Digest[0] ))
            return FALSE;
        sz = offsetof( DNS_DS_DATA, Digest[0] ) + (size_t)src->Data.DS.wDigestLength;
        break;
    case DNS_TYPE_SIG:
    case DNS_TYPE_RRSIG:
        if (src->Data.SIG.wSignatureLength > 0xffff - offsetof( DNS_SIG_DATAW, Signature[0] ))
            return FALSE;
        sz = offsetof( DNS_SIG_DATAW, Signature[0] ) + (size_t)src->Data.SIG.wSignatureLength;
        break;
    case DNS_TYPE_NSEC:
        if (src->Data.NSEC.wTypeBitMapsLength > 0xffff - offsetof( DNS_NSEC_DATAW, TypeBitMaps[0] ))
            return FALSE;
        sz = offsetof( DNS_NSEC_DATAW, TypeBitMaps[0] ) + (size_t)src->Data.NSEC.wTypeBitMapsLength;
        break;
    case DNS_TYPE_NSEC3:
    {
        size_t total = (size_t)src->Data.NSEC3.bSaltLength +
                       (size_t)src->Data.NSEC3.bHashLength +
                       (size_t)src->Data.NSEC3.wTypeBitMapsLength;
        if (total > 0xffff - offsetof( DNS_NSEC3_DATA, chData[0] ))
            return FALSE;
        sz = offsetof( DNS_NSEC3_DATA, chData[0] ) + total;
        break;
    }
    case DNS_TYPE_NSEC3PARAM:
        sz = offsetof( DNS_NSEC3PARAM_DATA, pbSalt[0] ) + (size_t)src->Data.NSEC3PARAM.bSaltLength;
        break;
    case DNS_TYPE_DHCID:
        if (src->Data.DHCID.dwByteCount > 0xffff - offsetof( DNS_DHCID_DATA, DHCID[0] ))
            return FALSE;
        sz = offsetof( DNS_DHCID_DATA, DHCID[0] ) + (size_t)src->Data.DHCID.dwByteCount;
        break;
    case DNS_TYPE_TLSA:
        if (src->Data.TLSA.bCertificateAssociationDataLength >
            0xffff - offsetof( DNS_TLSA_DATA, bCertificateAssociationData[0] ))
            return FALSE;
        sz = offsetof( DNS_TLSA_DATA, bCertificateAssociationData[0] ) +
             (size_t)src->Data.TLSA.bCertificateAssociationDataLength;
        break;
    case DNS_TYPE_ATMA:
        sz = sizeof(src->Data.ATMA);
        break;
    case DNS_TYPE_LOC:
        sz = sizeof(DNS_LOC_DATA);
        break;
    case DNS_TYPE_NXT:
        sz = src->wDataLength >= sizeof(src->Data.NXT) ? src->wDataLength : sizeof(src->Data.NXT);
        break;
    case DNS_TYPE_SRV:
        sz = sizeof(src->Data.SRV);
        break;
    case DNS_TYPE_NAPTR:
        sz = sizeof(src->Data.NAPTR);
        break;
    case DNS_TYPE_WINS:
        if (src->Data.WINS.cWinsServerCount >
            (0xffff - offsetof( DNS_WINS_DATA, WinsServers[0] )) / sizeof(src->Data.WINS.WinsServers[0]))
            return FALSE;
        sz = offsetof( DNS_WINS_DATA, WinsServers[0] ) +
             (size_t)src->Data.WINS.cWinsServerCount * sizeof(src->Data.WINS.WinsServers[0]);
        break;
    case DNS_TYPE_WINSR:
        sz = sizeof(src->Data.WINSR);
        break;
    case DNS_TYPE_TKEY:
        sz = sizeof(src->Data.TKEY);
        break;
    case DNS_TYPE_TSIG:
        sz = sizeof(src->Data.TSIG);
        break;
    default:
        sz = src->wDataLength;
        break;
    }

    if (sz > 0xffff) return FALSE;
    *out_size = sz;
    return TRUE;
}

/******************************************************************************
 * DnsRecordCopyEx                         [DNSAPI.@]
 *
 */
DNS_RECORD * WINAPI DnsRecordCopyEx( DNS_RECORD *src, DNS_CHARSET in, DNS_CHARSET out )
{
    DNS_RECORD *dst;
    unsigned int i;
    size_t data_size, size;
    BOOL ok = TRUE;

    TRACE( "(%p,%d,%d)\n", src, in, out );

    if (!src) return NULL;

    if (src->Flags.S.CharSet != DnsCharSetUnknown)
        in = src->Flags.S.CharSet;
    if (in == DnsCharSetUnknown) return NULL;
    if (out == DnsCharSetUnknown) out = in;
    if (in > DnsCharSetAnsi || out > DnsCharSetAnsi) return NULL;

    if (!get_copy_data_size( src, &data_size )) return NULL;
    size = FIELD_OFFSET( DNS_RECORD, Data ) + data_size;
    if (!(dst = calloc( 1, size ))) return NULL;

    memcpy( dst, src, FIELD_OFFSET( DNS_RECORD, Data ) );
    dst->pNext = NULL;
    dst->wDataLength = (WORD)data_size;
    dst->Flags.S.CharSet = out;
    dst->Flags.DW &= ~0x3000;

    if (src->pName)
    {
        dst->pName = strdupX( src->pName, in, out );
        if (!dst->pName) goto error;
        dst->Flags.DW |= 0x2000;
    }
    else dst->pName = NULL;

    switch (src->wType)
    {
    case DNS_TYPE_HINFO:
    case DNS_TYPE_ISDN:
    case DNS_TYPE_TEXT:
    case DNS_TYPE_X25:
        dst->Data.TXT.dwStringCount = src->Data.TXT.dwStringCount;
        dst->Flags.DW |= 0x1000;
        for (i = 0; i < src->Data.TXT.dwStringCount; i++)
        {
            dst->Data.TXT.pStringArray[i] = strdupX_opt( src->Data.TXT.pStringArray[i], in, out, &ok );
            if (!ok)
            {
                while (i > 0) free( dst->Data.TXT.pStringArray[--i] );
                goto error;
            }
        }
        break;

    case DNS_TYPE_MINFO:
    case DNS_TYPE_RP:
        dst->Flags.DW |= 0x1000;
        dst->Data.MINFO.pNameMailbox = strdupX_opt( src->Data.MINFO.pNameMailbox, in, out, &ok );
        dst->Data.MINFO.pNameErrorsMailbox = strdupX_opt( src->Data.MINFO.pNameErrorsMailbox, in, out, &ok );
        if (!ok)
        {
            free( dst->Data.MINFO.pNameMailbox );
            free( dst->Data.MINFO.pNameErrorsMailbox );
            goto error;
        }
        break;

    case DNS_TYPE_AFSDB:
    case DNS_TYPE_RT:
    case DNS_TYPE_MX:
        dst->Flags.DW |= 0x1000;
        dst->Data.MX.wPreference = src->Data.MX.wPreference;
        dst->Data.MX.Pad = src->Data.MX.Pad;
        dst->Data.MX.pNameExchange = strdupX_opt( src->Data.MX.pNameExchange, in, out, &ok );
        if (!ok) goto error;
        break;

    case DNS_TYPE_NXT:
        dst->Flags.DW |= 0x1000;
        memcpy( &dst->Data.NXT, &src->Data.NXT, data_size );
        dst->Data.NXT.pNameNext = strdupX_opt( src->Data.NXT.pNameNext, in, out, &ok );
        if (!ok) goto error;
        break;

    case DNS_TYPE_CNAME:
    case DNS_TYPE_DNAME:
    case DNS_TYPE_MB:
    case DNS_TYPE_MD:
    case DNS_TYPE_MF:
    case DNS_TYPE_MG:
    case DNS_TYPE_MR:
    case DNS_TYPE_NS:
    case DNS_TYPE_PTR:
        dst->Flags.DW |= 0x1000;
        dst->Data.PTR.pNameHost = strdupX_opt( src->Data.PTR.pNameHost, in, out, &ok );
        if (!ok) goto error;
        break;

    case DNS_TYPE_SIG:
    case DNS_TYPE_RRSIG:
        dst->Flags.DW |= 0x1000;
        memcpy( &dst->Data.SIG, &src->Data.SIG, data_size );
        dst->Data.SIG.pNameSigner = strdupX_opt( src->Data.SIG.pNameSigner, in, out, &ok );
        if (!ok) goto error;
        break;

    case DNS_TYPE_NSEC:
        dst->Flags.DW |= 0x1000;
        memcpy( &dst->Data.NSEC, &src->Data.NSEC, data_size );
        dst->Data.NSEC.pNextDomainName = strdupX_opt( src->Data.NSEC.pNextDomainName, in, out, &ok );
        if (!ok) goto error;
        break;

    case DNS_TYPE_SOA:
        dst->Flags.DW |= 0x1000;
        dst->Data.SOA = src->Data.SOA;
        dst->Data.SOA.pNamePrimaryServer = strdupX_opt( src->Data.SOA.pNamePrimaryServer, in, out, &ok );
        dst->Data.SOA.pNameAdministrator = strdupX_opt( src->Data.SOA.pNameAdministrator, in, out, &ok );
        if (!ok)
        {
            free( dst->Data.SOA.pNamePrimaryServer );
            free( dst->Data.SOA.pNameAdministrator );
            goto error;
        }
        break;

    case DNS_TYPE_SRV:
        dst->Flags.DW |= 0x1000;
        dst->Data.SRV = src->Data.SRV;
        dst->Data.SRV.pNameTarget = strdupX_opt( src->Data.SRV.pNameTarget, in, out, &ok );
        if (!ok) goto error;
        break;

    case DNS_TYPE_NAPTR:
        dst->Flags.DW |= 0x1000;
        dst->Data.NAPTR.wOrder = src->Data.NAPTR.wOrder;
        dst->Data.NAPTR.wPreference = src->Data.NAPTR.wPreference;
        dst->Data.NAPTR.pFlags = strdupX_opt( src->Data.NAPTR.pFlags, in, out, &ok );
        dst->Data.NAPTR.pService = strdupX_opt( src->Data.NAPTR.pService, in, out, &ok );
        dst->Data.NAPTR.pRegularExpression = strdupX_opt( src->Data.NAPTR.pRegularExpression, in, out, &ok );
        dst->Data.NAPTR.pReplacement = strdupX_opt( src->Data.NAPTR.pReplacement, in, out, &ok );
        if (!ok)
        {
            free( dst->Data.NAPTR.pFlags );
            free( dst->Data.NAPTR.pService );
            free( dst->Data.NAPTR.pRegularExpression );
            free( dst->Data.NAPTR.pReplacement );
            goto error;
        }
        break;

    case DNS_TYPE_WINSR:
        dst->Flags.DW |= 0x1000;
        dst->Data.WINSR = src->Data.WINSR;
        dst->Data.WINSR.pNameResultDomain = strdupX_opt( src->Data.WINSR.pNameResultDomain, in, out, &ok );
        if (!ok) goto error;
        break;

    case DNS_TYPE_TKEY:
        dst->Flags.DW |= 0x1000;
        dst->Data.TKEY = src->Data.TKEY;
        dst->Data.TKEY.pNameAlgorithm = NULL;
        dst->Data.TKEY.pAlgorithmPacket = NULL;
        dst->Data.TKEY.pKey = NULL;
        dst->Data.TKEY.pOtherData = NULL;
        dst->Data.TKEY.bPacketPointers = FALSE;
        dst->Data.TKEY.pNameAlgorithm = strdupX_opt( src->Data.TKEY.pNameAlgorithm, in, out, &ok );
        if (src->Data.TKEY.pKey && src->Data.TKEY.wKeyLength)
        {
            if (!(dst->Data.TKEY.pKey = malloc( src->Data.TKEY.wKeyLength ))) ok = FALSE;
            else memcpy( dst->Data.TKEY.pKey, src->Data.TKEY.pKey, src->Data.TKEY.wKeyLength );
        }
        if (src->Data.TKEY.pOtherData && src->Data.TKEY.wOtherLength)
        {
            if (!(dst->Data.TKEY.pOtherData = malloc( src->Data.TKEY.wOtherLength ))) ok = FALSE;
            else memcpy( dst->Data.TKEY.pOtherData, src->Data.TKEY.pOtherData, src->Data.TKEY.wOtherLength );
        }
        if (!ok)
        {
            free( dst->Data.TKEY.pNameAlgorithm );
            free( dst->Data.TKEY.pKey );
            free( dst->Data.TKEY.pOtherData );
            goto error;
        }
        break;

    case DNS_TYPE_TSIG:
        dst->Flags.DW |= 0x1000;
        dst->Data.TSIG = src->Data.TSIG;
        dst->Data.TSIG.pNameAlgorithm = NULL;
        dst->Data.TSIG.pAlgorithmPacket = NULL;
        dst->Data.TSIG.pSignature = NULL;
        dst->Data.TSIG.pOtherData = NULL;
        dst->Data.TSIG.bPacketPointers = FALSE;
        dst->Data.TSIG.pNameAlgorithm = strdupX_opt( src->Data.TSIG.pNameAlgorithm, in, out, &ok );
        if (src->Data.TSIG.pSignature && src->Data.TSIG.wSigLength)
        {
            if (!(dst->Data.TSIG.pSignature = malloc( src->Data.TSIG.wSigLength ))) ok = FALSE;
            else memcpy( dst->Data.TSIG.pSignature, src->Data.TSIG.pSignature, src->Data.TSIG.wSigLength );
        }
        if (src->Data.TSIG.pOtherData && src->Data.TSIG.wOtherLength)
        {
            if (!(dst->Data.TSIG.pOtherData = malloc( src->Data.TSIG.wOtherLength ))) ok = FALSE;
            else memcpy( dst->Data.TSIG.pOtherData, src->Data.TSIG.pOtherData, src->Data.TSIG.wOtherLength );
        }
        if (!ok)
        {
            free( dst->Data.TSIG.pNameAlgorithm );
            free( dst->Data.TSIG.pSignature );
            free( dst->Data.TSIG.pOtherData );
            goto error;
        }
        break;

    default:
        if (data_size) memcpy( &dst->Data, &src->Data, data_size );
        break;
    }
    return dst;

error:
    free( dst->pName );
    free( dst );
    return NULL;
}

struct dns_parsed_message_fields
{
    void       *pName;
    DNS_RECORD *pAnswerRecords;
    DNS_RECORD *pAuthorityRecords;
    DNS_RECORD *pAdditionalRecords;
    DNS_RECORD *pQuestionRecords;
    DNS_RECORD *pOptRecords;
    void       *reserved[3];
};

/******************************************************************************
 * DnsRecordListFree                       [DNSAPI.@]
 *
 */
void WINAPI DnsRecordListFree( DNS_RECORD *list, DNS_FREE_TYPE type )
{
    DNS_RECORD *r, *next;
    unsigned int i;

    TRACE( "(%p,%d)\n", list, type );

    if (!list) return;

    switch (type)
    {
    case DnsFreeRecordList:
        for (r = list; (list = r); r = next)
        {
            free( r->pName );

            switch (r->wType)
            {
            case DNS_TYPE_HINFO:
            case DNS_TYPE_ISDN:
            case DNS_TYPE_TEXT:
            case DNS_TYPE_X25:
                for (i = 0; i < r->Data.TXT.dwStringCount; i++)
                    free( r->Data.TXT.pStringArray[i] );
                break;

            case DNS_TYPE_MINFO:
            case DNS_TYPE_RP:
                free( r->Data.MINFO.pNameMailbox );
                free( r->Data.MINFO.pNameErrorsMailbox );
                break;

            case DNS_TYPE_AFSDB:
            case DNS_TYPE_RT:
            case DNS_TYPE_MX:
                free( r->Data.MX.pNameExchange );
                break;

            case DNS_TYPE_NXT:
                free( r->Data.NXT.pNameNext );
                break;

            case DNS_TYPE_CNAME:
            case DNS_TYPE_DNAME:
            case DNS_TYPE_MB:
            case DNS_TYPE_MD:
            case DNS_TYPE_MF:
            case DNS_TYPE_MG:
            case DNS_TYPE_MR:
            case DNS_TYPE_NS:
            case DNS_TYPE_PTR:
                free( r->Data.PTR.pNameHost );
                break;

            case DNS_TYPE_SIG:
            case DNS_TYPE_RRSIG:
                free( r->Data.SIG.pNameSigner );
                break;

            case DNS_TYPE_NSEC:
                free( r->Data.NSEC.pNextDomainName );
                break;

            case DNS_TYPE_SOA:
                free( r->Data.SOA.pNamePrimaryServer );
                free( r->Data.SOA.pNameAdministrator );
                break;

            case DNS_TYPE_SRV:
                free( r->Data.SRV.pNameTarget );
                break;

            case DNS_TYPE_NAPTR:
                free( r->Data.NAPTR.pFlags );
                free( r->Data.NAPTR.pService );
                free( r->Data.NAPTR.pRegularExpression );
                free( r->Data.NAPTR.pReplacement );
                break;

            case DNS_TYPE_WINSR:
                free( r->Data.WINSR.pNameResultDomain );
                break;

            case DNS_TYPE_TKEY:
                if (!r->Data.TKEY.bPacketPointers)
                {
                    free( r->Data.TKEY.pNameAlgorithm );
                    free( r->Data.TKEY.pAlgorithmPacket );
                    free( r->Data.TKEY.pKey );
                    free( r->Data.TKEY.pOtherData );
                }
                break;

            case DNS_TYPE_TSIG:
                if (!r->Data.TSIG.bPacketPointers)
                {
                    free( r->Data.TSIG.pNameAlgorithm );
                    free( r->Data.TSIG.pAlgorithmPacket );
                    free( r->Data.TSIG.pSignature );
                    free( r->Data.TSIG.pOtherData );
                }
                break;
            }
            next = r->pNext;
            free( r );
        }
        break;

    case DnsFreeFlat:
        free( list );
        break;

    case DnsFreeParsedMessageFields:
    {
        struct dns_parsed_message_fields *fields = (struct dns_parsed_message_fields *)list;
        free( fields->pName );
        DnsRecordListFree( fields->pAnswerRecords, DnsFreeRecordList );
        DnsRecordListFree( fields->pAuthorityRecords, DnsFreeRecordList );
        DnsRecordListFree( fields->pAdditionalRecords, DnsFreeRecordList );
        DnsRecordListFree( fields->pQuestionRecords, DnsFreeRecordList );
        DnsRecordListFree( fields->pOptRecords, DnsFreeRecordList );
        memset( fields, 0, sizeof(*fields) );
        break;
    }

    default:
        WARN( "unknown free type: %d\n", type );
        break;
    }
}

/******************************************************************************
 * DnsFree                     [DNSAPI.@]
 *
 */
void WINAPI DnsFree( void *data, DNS_FREE_TYPE type )
{
    TRACE( "(%p,%d)\n", data, type );
    DnsRecordListFree( data, type );
}

/******************************************************************************
 * DnsRecordSetCompare                     [DNSAPI.@]
 *
 */
BOOL WINAPI DnsRecordSetCompare( DNS_RECORD *set1, DNS_RECORD *set2, DNS_RECORD **diff1, DNS_RECORD **diff2 )
{
    BOOL ret = TRUE;
    DNS_RECORD *r, *t, *u;
    DNS_RRSET rr1, rr2;

    TRACE( "(%p,%p,%p,%p)\n", set1, set2, diff1, diff2 );

    if (!set1 && !set2) return FALSE;

    if (diff1) *diff1 = NULL;
    if (diff2) *diff2 = NULL;

    if (set1 && !set2)
    {
        if (diff1) *diff1 = DnsRecordSetCopyEx( set1, 0, set1->Flags.S.CharSet );
        return FALSE;
    }
    if (!set1 && set2)
    {
        if (diff2) *diff2 = DnsRecordSetCopyEx( set2, 0, set2->Flags.S.CharSet );
        return FALSE;
    }

    DNS_RRSET_INIT( rr1 );
    DNS_RRSET_INIT( rr2 );

    for (r = set1; r; r = r->pNext)
    {
        for (t = set2; t; t = t->pNext)
        {
            u = DnsRecordCopyEx( r, r->Flags.S.CharSet, t->Flags.S.CharSet );
            if (!u) goto error;

            if (!DnsRecordCompare( t, u ))
            {
                DNS_RRSET_ADD( rr1, u );
                ret = FALSE;
            }
            else DnsRecordListFree( u, DnsFreeRecordList );
        }
    }

    for (t = set2; t; t = t->pNext)
    {
        for (r = set1; r; r = r->pNext)
        {
            u = DnsRecordCopyEx( t, t->Flags.S.CharSet, r->Flags.S.CharSet );
            if (!u) goto error;

            if (!DnsRecordCompare( r, u ))
            {
                DNS_RRSET_ADD( rr2, u );
                ret = FALSE;
            }
            else DnsRecordListFree( u, DnsFreeRecordList );
        }
    }

    DNS_RRSET_TERMINATE( rr1 );
    DNS_RRSET_TERMINATE( rr2 );

    if (diff1) *diff1 = rr1.pFirstRR;
    else DnsRecordListFree( rr1.pFirstRR, DnsFreeRecordList );

    if (diff2) *diff2 = rr2.pFirstRR;
    else DnsRecordListFree( rr2.pFirstRR, DnsFreeRecordList );

    return ret;

error:
    DNS_RRSET_TERMINATE( rr1 );
    DNS_RRSET_TERMINATE( rr2 );

    DnsRecordListFree( rr1.pFirstRR, DnsFreeRecordList );
    DnsRecordListFree( rr2.pFirstRR, DnsFreeRecordList );

    return FALSE;
}

/******************************************************************************
 * DnsRecordSetCopyEx                      [DNSAPI.@]
 *
 */
DNS_RECORD * WINAPI DnsRecordSetCopyEx( DNS_RECORD *src_set, DNS_CHARSET in, DNS_CHARSET out )
{
    DNS_RRSET dst_set;
    DNS_RECORD *src, *dst;

    TRACE( "(%p,%d,%d)\n", src_set, in, out );

    DNS_RRSET_INIT( dst_set );

    for (src = src_set; (src_set = src); src = src_set->pNext)
    {
        dst = DnsRecordCopyEx( src, in, out );
        if (!dst)
        {
            DNS_RRSET_TERMINATE( dst_set );
            DnsRecordListFree( dst_set.pFirstRR, DnsFreeRecordList );
            return NULL;
        }
        DNS_RRSET_ADD( dst_set, dst );
    }

    DNS_RRSET_TERMINATE( dst_set );
    return dst_set.pFirstRR;
}

/******************************************************************************
 * DnsRecordSetDetach                      [DNSAPI.@]
 *
 */
DNS_RECORD * WINAPI DnsRecordSetDetach( DNS_RECORD *set )
{
    DNS_RECORD *r, *s;

    TRACE( "(%p)\n", set );

    for (r = set; (set = r); r = set->pNext)
    {
        if (r->pNext && !r->pNext->pNext)
        {
            s = r->pNext;
            r->pNext = NULL;
            return s;
        }
    }
    return NULL;
}


static unsigned int get_record_size( WORD type, const BYTE *data, WORD len )
{
    switch (type)
    {
    case DNS_TYPE_KEY:
        return offsetof( DNS_RECORDA, Data.Key.Key[len] );

    case DNS_TYPE_SIG:
        return offsetof( DNS_RECORDA, Data.Sig.Signature[len] );

    case DNS_TYPE_HINFO:
    case DNS_TYPE_ISDN:
    case DNS_TYPE_TEXT:
    case DNS_TYPE_X25:
    {
        int i;
        const BYTE *pos = data;
        for (i = 0; pos < data + len; i++) pos += pos[0] + 1;
        return offsetof( DNS_RECORDA, Data.Txt.pStringArray[i] );
    }

    case DNS_TYPE_NULL:
    case DNS_TYPE_OPT:
        return offsetof( DNS_RECORDA, Data.Null.Data[len] );

    case DNS_TYPE_WKS:
        return offsetof( DNS_RECORDA, Data.Wks.BitMask[len / 8] );

    case DNS_TYPE_NXT:
        return offsetof( DNS_RECORDA, Data.Nxt.wTypes[len * 8] );

    case DNS_TYPE_WINS:
        return offsetof( DNS_RECORDA, Data.Wins.WinsServers[len / 4] );

    default:
        return sizeof(DNS_RECORDA);
    }
}

static DNS_STATUS extract_rdata( const BYTE *base, const BYTE *end, const BYTE *pos, WORD len, WORD type,
                                 DNS_RECORDA *r )
{
    DNS_CHARSET in = DnsCharSetUtf8, out = r->Flags.S.CharSet;
    char name[DNS_MAX_NAME_BUFFER_LENGTH];
    DNS_STATUS ret = ERROR_SUCCESS;
    const BYTE *rrend = pos + len;
    unsigned int i;

    switch (type)
    {
    case DNS_TYPE_A:
        if (pos + sizeof(DWORD) > rrend) return DNS_ERROR_BAD_PACKET;
        r->Data.A.IpAddress = *(const DWORD *)pos;
        r->wDataLength = sizeof(DNS_A_DATA);
        break;

    case DNS_TYPE_AAAA:
        if (pos + sizeof(IP6_ADDRESS) > rrend) return DNS_ERROR_BAD_PACKET;
        for (i = 0; i < sizeof(IP6_ADDRESS)/sizeof(DWORD); i++)
        {
            r->Data.AAAA.Ip6Address.IP6Dword[i] = *(const DWORD *)pos;
            pos += sizeof(DWORD);
        }
        r->wDataLength = sizeof(DNS_AAAA_DATA);
        break;

    case DNS_TYPE_KEY:
        if (pos + 4 > rrend) return DNS_ERROR_BAD_PACKET;
        r->Data.KEY.wFlags      = get_word( &pos );
        r->Data.KEY.chProtocol  = *pos++;
        r->Data.KEY.chAlgorithm = *pos++;
        r->Data.KEY.wKeyLength  = rrend - pos;
        memcpy( r->Data.KEY.Key, pos, r->Data.KEY.wKeyLength );
        r->wDataLength = offsetof( DNS_KEY_DATA, Key[r->Data.KEY.wKeyLength] );
        break;

    case DNS_TYPE_RP:
    case DNS_TYPE_MINFO:
        if (!(pos = get_name( base, end, pos, name ))) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.MINFO.pNameMailbox = strdupX( name, in, out ))) return ERROR_NOT_ENOUGH_MEMORY;
        if (!get_name( base, end, pos, name )) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.MINFO.pNameErrorsMailbox = strdupX( name, in, out )))
        {
            free( r->Data.MINFO.pNameMailbox );
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        r->wDataLength = sizeof(DNS_MINFO_DATAA);
        break;

    case DNS_TYPE_AFSDB:
    case DNS_TYPE_RT:
    case DNS_TYPE_MX:
        if (pos + sizeof(WORD) > rrend) return DNS_ERROR_BAD_PACKET;
        r->Data.MX.wPreference = get_word( &pos );
        if (!get_name( base, end, pos, name )) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.MX.pNameExchange = strdupX( name, in, out ))) return ERROR_NOT_ENOUGH_MEMORY;
        r->wDataLength = sizeof(DNS_MX_DATAA) + sizeof(DWORD);
        break;

    case DNS_TYPE_NULL:
        r->Data.Null.dwByteCount = len;
        memcpy( r->Data.Null.Data, pos, len );
        r->wDataLength = offsetof( DNS_NULL_DATA, Data[len] );
        break;

    case DNS_TYPE_OPT:
        r->Data.OPT.wDataLength = len;
        r->Data.OPT.wPad        = 0;
        memcpy( r->Data.OPT.Data, pos, len );
        r->wDataLength = offsetof( DNS_OPT_DATA, Data[len] );
        break;

    case DNS_TYPE_CNAME:
    case DNS_TYPE_NS:
    case DNS_TYPE_MB:
    case DNS_TYPE_MD:
    case DNS_TYPE_MF:
    case DNS_TYPE_MG:
    case DNS_TYPE_MR:
    case DNS_TYPE_PTR:
        if (!get_name( base, end, pos, name )) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.PTR.pNameHost = strdupX( name, in, out ))) return ERROR_NOT_ENOUGH_MEMORY;
        r->wDataLength = sizeof(DNS_PTR_DATAA) + sizeof(DWORD);
        break;

    case DNS_TYPE_SIG:
        if (pos + 18 > rrend) return DNS_ERROR_BAD_PACKET;
        r->Data.SIG.wTypeCovered  = get_word( &pos );
        r->Data.SIG.chAlgorithm   = *pos++;
        r->Data.SIG.chLabelCount  = *pos++;
        r->Data.SIG.dwOriginalTtl = get_dword( &pos );
        r->Data.SIG.dwExpiration  = get_dword( &pos );
        r->Data.SIG.dwTimeSigned  = get_dword( &pos );
        r->Data.SIG.wKeyTag       = get_word( &pos );
        if (!(pos = get_name( base, end, pos, name ))) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.SIG.pNameSigner = strdupX( name, in, out ))) return ERROR_NOT_ENOUGH_MEMORY;
        r->Data.SIG.wSignatureLength = rrend - pos;
        memcpy( r->Data.SIG.Signature, pos, r->Data.SIG.wSignatureLength );
        r->wDataLength = offsetof( DNS_SIG_DATAA, Signature[r->Data.SIG.wSignatureLength] );
        break;

    case DNS_TYPE_SOA:
        if (!(pos = get_name( base, end, pos, name ))) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.SOA.pNamePrimaryServer = strdupX( name, in, out ))) return ERROR_NOT_ENOUGH_MEMORY;
        if (!(pos = get_name( base, end, pos, name ))) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.SOA.pNameAdministrator = strdupX( name, in, out )))
        {
            free( r->Data.SOA.pNamePrimaryServer );
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        if (pos + 5 * sizeof(DWORD) > rrend) return DNS_ERROR_BAD_PACKET;
        r->Data.SOA.dwSerialNo   = get_dword( &pos );
        r->Data.SOA.dwRefresh    = get_dword( &pos );
        r->Data.SOA.dwRetry      = get_dword( &pos );
        r->Data.SOA.dwExpire     = get_dword( &pos );
        r->Data.SOA.dwDefaultTtl = get_dword( &pos );
        r->wDataLength = sizeof(DNS_SOA_DATAA);
        break;

    case DNS_TYPE_SRV:
        if (pos + 3 * sizeof(WORD) > rrend) return DNS_ERROR_BAD_PACKET;
        r->Data.SRV.wPriority = get_word( &pos );
        r->Data.SRV.wWeight   = get_word( &pos );
        r->Data.SRV.wPort     = get_word( &pos );
        if (!get_name( base, end, pos, name )) return DNS_ERROR_BAD_PACKET;
        if (!(r->Data.SRV.pNameTarget = strdupX( name, in, out ))) return ERROR_NOT_ENOUGH_MEMORY;
        r->wDataLength = sizeof(DNS_SRV_DATAA);
        if (out == DnsCharSetUnicode)
            r->wDataLength += (wcslen( (const WCHAR *)r->Data.SRV.pNameTarget ) + 1) * sizeof(WCHAR);
        else
            r->wDataLength += strlen( r->Data.SRV.pNameTarget ) + 1;
        break;

    case DNS_TYPE_HINFO:
    case DNS_TYPE_ISDN:
    case DNS_TYPE_X25:
    case DNS_TYPE_TEXT:
        for (i = 0; pos < rrend; i++)
        {
            BYTE len = pos[0];
            if (pos + len + 1 > rrend) return DNS_ERROR_BAD_PACKET;
            memcpy( name, pos + 1, len );
            name[len] = 0;
            if (!(r->Data.TXT.pStringArray[i] = strdupX( name, in, out )))
            {
                while (i > 0) free( r->Data.TXT.pStringArray[--i] );
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            pos += len + 1;
        }
        r->Data.TXT.dwStringCount = i;
        r->wDataLength = offsetof( DNS_TXT_DATAA, pStringArray[r->Data.TXT.dwStringCount] );
        break;

    case DNS_TYPE_ATMA:
    case DNS_TYPE_LOC:
    case DNS_TYPE_NXT:
    case DNS_TYPE_TSIG:
    case DNS_TYPE_WKS:
    case DNS_TYPE_TKEY:
    case DNS_TYPE_WINS:
    case DNS_TYPE_WINSR:
    default:
        FIXME( "unhandled type: %s\n", debugstr_type( type ));
        return DNS_ERROR_RCODE_NOT_IMPLEMENTED;
    }

    return ret;
}

static DNS_STATUS extract_record( const DNS_MESSAGE_BUFFER *hdr, const BYTE *end, const BYTE **pos,
                                  DNS_SECTION section, DNS_CHARSET charset, DNS_RECORDA **recp )
{
    DNS_STATUS ret;
    DNS_RECORDA *record;
    char name[DNS_MAX_NAME_BUFFER_LENGTH];
    WORD type, rdlen;
    DWORD ttl;
    const BYTE *base = (const BYTE *)hdr;
    const BYTE *ptr = *pos;

    if (!(ptr = get_name( base, end, ptr, name ))) return DNS_ERROR_BAD_PACKET;

    if (ptr + 10 > end) return DNS_ERROR_BAD_PACKET;
    type = get_word( &ptr );
    ptr += sizeof(WORD); /* class */
    ttl = get_dword( &ptr );
    rdlen = get_word( &ptr );
    if (ptr + rdlen > end) return DNS_ERROR_BAD_PACKET;
    *pos = ptr + rdlen;

    if (!(record = calloc( 1, get_record_size( type, ptr, rdlen ) ))) return ERROR_NOT_ENOUGH_MEMORY;

    record->wType = type;
    record->Flags.S.Section = section;
    record->Flags.S.CharSet = charset;
    record->dwTtl = ttl;

    if (!(record->pName = strdupX( name, DnsCharSetUtf8, charset )))
    {
        free( record );
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    if ((ret = extract_rdata( base, end, ptr, rdlen, type, record )))
    {
        free( record->pName );
        free( record );
        return ret;
    }
    *recp = record;
    TRACE( "found %s record in %s section\n", debugstr_type( record->wType ), debugstr_section( section ) );
    return ERROR_SUCCESS;
}

static DNS_STATUS extract_message_records( const DNS_MESSAGE_BUFFER *buffer, WORD len, DNS_CHARSET charset,
                                           DNS_RRSET *rrset )
{
    DNS_STATUS ret = ERROR_SUCCESS;
    const DNS_HEADER *hdr = &buffer->MessageHead;
    DNS_RECORDA *record;
    const BYTE *base = (const BYTE *)hdr;
    const BYTE *end = base + len;
    const BYTE *ptr = (const BYTE *)buffer->MessageBody;
    unsigned int num;

    if (hdr->IsResponse && !hdr->AnswerCount) return DNS_ERROR_BAD_PACKET;

    for (num = 0; num < hdr->QuestionCount; num++)
        if (!(ptr = skip_record( ptr, end, DnsSectionQuestion ))) return DNS_ERROR_BAD_PACKET;

    for (num = 0; num < hdr->AnswerCount; num++)
    {
        if ((ret = extract_record( buffer, end, &ptr, DnsSectionAnswer, charset, &record )))
            return ret;
        DNS_RRSET_ADD( *rrset, (DNS_RECORD *)record );
    }

    for (num = 0; num < hdr->NameServerCount; num++)
        if (!(ptr = skip_record( ptr, end, DnsSectionAuthority ))) return DNS_ERROR_BAD_PACKET;

    for (num = 0; num < hdr->AdditionalCount; num++)
    {
        if ((ret = extract_record( buffer, end, &ptr, DnsSectionAddtional, charset, &record ))) return ret;
        DNS_RRSET_ADD( *rrset, (DNS_RECORD *)record );
    }

    if (ptr != end) ret = DNS_ERROR_BAD_PACKET;
    return ret;
}

/******************************************************************************
 * DnsExtractRecordsFromMessage_UTF8       [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsExtractRecordsFromMessage_UTF8( DNS_MESSAGE_BUFFER *buffer, WORD len,
                                                     DNS_RECORDA **result )
{
    DNS_STATUS ret = DNS_ERROR_BAD_PACKET;
    DNS_RRSET rrset;

    if (len < sizeof(*buffer)) return ERROR_INVALID_PARAMETER;

    DNS_RRSET_INIT( rrset );
    ret = extract_message_records( buffer, len, DnsCharSetUtf8, &rrset );
    DNS_RRSET_TERMINATE( rrset );

    if (!ret) *result = (DNS_RECORDA *)rrset.pFirstRR;
    else DnsRecordListFree( rrset.pFirstRR, DnsFreeRecordList );

    return ret;
}

/******************************************************************************
 * DnsExtractRecordsFromMessage_W          [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsExtractRecordsFromMessage_W( DNS_MESSAGE_BUFFER *buffer, WORD len,
                                                  DNS_RECORDW **result )
{
    DNS_STATUS ret = DNS_ERROR_BAD_PACKET;
    DNS_RRSET rrset;

    if (len < sizeof(*buffer)) return ERROR_INVALID_PARAMETER;

    DNS_RRSET_INIT( rrset );
    ret = extract_message_records( buffer, len, DnsCharSetUnicode, &rrset );
    DNS_RRSET_TERMINATE( rrset );

    if (!ret) *result = (DNS_RECORDW *)rrset.pFirstRR;
    else DnsRecordListFree( rrset.pFirstRR, DnsFreeRecordList );

    return ret;
}

/******************************************************************************
 * DnsStatusString                         [DNSAPI.@]
 *
 */
DEFINE_FASTCALL1_WRAPPER( DnsStatusString )
const char * FASTCALL DnsStatusString( DNS_STATUS status )
{
    TRACE( "(%ld)\n", status );

    switch (status)
    {
    case ERROR_SUCCESS: return "NO_ERROR";
#define X(x) case (x): return #x;
    X(DNS_ERROR_RCODE_FORMAT_ERROR)
    X(DNS_ERROR_RCODE_SERVER_FAILURE)
    X(DNS_ERROR_RCODE_NAME_ERROR)
    X(DNS_ERROR_RCODE_NOT_IMPLEMENTED)
    X(DNS_ERROR_RCODE_REFUSED)
    X(DNS_ERROR_RCODE_YXDOMAIN)
    X(DNS_ERROR_RCODE_YXRRSET)
    X(DNS_ERROR_RCODE_NXRRSET)
    X(DNS_ERROR_RCODE_NOTAUTH)
    X(DNS_ERROR_RCODE_NOTZONE)
    X(DNS_ERROR_RCODE_BADSIG)
    X(DNS_ERROR_RCODE_BADKEY)
    X(DNS_ERROR_RCODE_BADTIME)
    X(DNS_INFO_NO_RECORDS)
    X(DNS_ERROR_BAD_PACKET)
    X(DNS_ERROR_NO_PACKET)
    X(DNS_ERROR_RCODE)
    X(DNS_ERROR_UNSECURE_PACKET)
    X(DNS_REQUEST_PENDING)
    X(DNS_ERROR_INVALID_TYPE)
    X(DNS_ERROR_INVALID_IP_ADDRESS)
    X(DNS_ERROR_INVALID_PROPERTY)
    X(DNS_ERROR_TRY_AGAIN_LATER)
    X(DNS_ERROR_NOT_UNIQUE)
    X(DNS_ERROR_NON_RFC_NAME)
    X(DNS_STATUS_FQDN)
    X(DNS_STATUS_DOTTED_NAME)
    X(DNS_STATUS_SINGLE_PART_NAME)
    X(DNS_ERROR_INVALID_NAME_CHAR)
    X(DNS_ERROR_NUMERIC_NAME)
    X(DNS_ERROR_NOT_ALLOWED_ON_ROOT_SERVER)
    X(DNS_ERROR_NOT_ALLOWED_UNDER_DELEGATION)
    X(DNS_ERROR_CANNOT_FIND_ROOT_HINTS)
    X(DNS_ERROR_INCONSISTENT_ROOT_HINTS)
    X(DNS_ERROR_ZONE_DOES_NOT_EXIST)
    X(DNS_ERROR_NO_ZONE_INFO)
    X(DNS_ERROR_INVALID_ZONE_OPERATION)
    X(DNS_ERROR_ZONE_CONFIGURATION_ERROR)
    X(DNS_ERROR_ZONE_HAS_NO_SOA_RECORD)
    X(DNS_ERROR_ZONE_HAS_NO_NS_RECORDS)
    X(DNS_ERROR_ZONE_LOCKED)
    X(DNS_ERROR_ZONE_CREATION_FAILED)
    X(DNS_ERROR_ZONE_ALREADY_EXISTS)
    X(DNS_ERROR_AUTOZONE_ALREADY_EXISTS)
    X(DNS_ERROR_INVALID_ZONE_TYPE)
    X(DNS_ERROR_SECONDARY_REQUIRES_MASTER_IP)
    X(DNS_ERROR_ZONE_NOT_SECONDARY)
    X(DNS_ERROR_NEED_SECONDARY_ADDRESSES)
    X(DNS_ERROR_WINS_INIT_FAILED)
    X(DNS_ERROR_NEED_WINS_SERVERS)
    X(DNS_ERROR_NBSTAT_INIT_FAILED)
    X(DNS_ERROR_SOA_DELETE_INVALID)
    X(DNS_ERROR_FORWARDER_ALREADY_EXISTS)
    X(DNS_ERROR_ZONE_REQUIRES_MASTER_IP)
    X(DNS_ERROR_ZONE_IS_SHUTDOWN)
    X(DNS_ERROR_PRIMARY_REQUIRES_DATAFILE)
    X(DNS_ERROR_INVALID_DATAFILE_NAME)
    X(DNS_ERROR_DATAFILE_OPEN_FAILURE)
    X(DNS_ERROR_FILE_WRITEBACK_FAILED)
    X(DNS_ERROR_DATAFILE_PARSING)
    X(DNS_ERROR_RECORD_DOES_NOT_EXIST)
    X(DNS_ERROR_RECORD_FORMAT)
    X(DNS_ERROR_NODE_CREATION_FAILED)
    X(DNS_ERROR_UNKNOWN_RECORD_TYPE)
    X(DNS_ERROR_RECORD_TIMED_OUT)
    X(DNS_ERROR_NAME_NOT_IN_ZONE)
    X(DNS_ERROR_CNAME_LOOP)
    X(DNS_ERROR_NODE_IS_CNAME)
    X(DNS_ERROR_CNAME_COLLISION)
    X(DNS_ERROR_RECORD_ONLY_AT_ZONE_ROOT)
    X(DNS_ERROR_RECORD_ALREADY_EXISTS)
    X(DNS_ERROR_SECONDARY_DATA)
    X(DNS_ERROR_NO_CREATE_CACHE_DATA)
    X(DNS_ERROR_NAME_DOES_NOT_EXIST)
    X(DNS_WARNING_PTR_CREATE_FAILED)
    X(DNS_WARNING_DOMAIN_UNDELETED)
    X(DNS_ERROR_DS_UNAVAILABLE)
    X(DNS_ERROR_DS_ZONE_ALREADY_EXISTS)
    X(DNS_ERROR_NO_BOOTFILE_IF_DS_ZONE)
    X(DNS_INFO_AXFR_COMPLETE)
    X(DNS_ERROR_AXFR)
    X(DNS_INFO_ADDED_LOCAL_WINS)
    X(DNS_STATUS_CONTINUE_NEEDED)
    X(DNS_ERROR_NO_TCPIP)
    X(DNS_ERROR_NO_DNS_SERVERS)
    X(DNS_ERROR_DP_DOES_NOT_EXIST)
    X(DNS_ERROR_DP_ALREADY_EXISTS)
    X(DNS_ERROR_DP_NOT_ENLISTED)
    X(DNS_ERROR_DP_ALREADY_ENLISTED)
    X(DNS_ERROR_DP_NOT_AVAILABLE)
    X(DNS_ERROR_DP_FSMO_ERROR)
    X(ERROR_FILE_NOT_FOUND)
    X(ERROR_ACCESS_DENIED)
    X(ERROR_INVALID_HANDLE)
    X(ERROR_NOT_ENOUGH_MEMORY)
    X(ERROR_OUTOFMEMORY)
    X(ERROR_NOT_SUPPORTED)
    X(ERROR_INVALID_PARAMETER)
    X(ERROR_CALL_NOT_IMPLEMENTED)
    X(ERROR_INSUFFICIENT_BUFFER)
    X(ERROR_INVALID_NAME)
    X(ERROR_ALREADY_EXISTS)
    X(ERROR_MORE_DATA)
    X(ERROR_OPERATION_ABORTED)
    X(ERROR_IO_PENDING)
    X(ERROR_CANCELLED)
    X(ERROR_TIMEOUT)
    X(WSAEFAULT)
    X(WSAEINVAL)
    X(WSAEWOULDBLOCK)
    X(WSAEINPROGRESS)
    X(WSAENOTSOCK)
    X(WSAEADDRINUSE)
    X(WSAEADDRNOTAVAIL)
    X(WSAENETDOWN)
    X(WSAENETUNREACH)
    X(WSAECONNABORTED)
    X(WSAECONNRESET)
    X(WSAENOBUFS)
    X(WSAETIMEDOUT)
    X(WSAECONNREFUSED)
    X(WSANOTINITIALISED)
    X(WSAHOST_NOT_FOUND)
    X(WSATRY_AGAIN)
    X(WSANO_RECOVERY)
    X(WSANO_DATA)
#undef X
    default: return "UNKNOWN";
    }
}

/******************************************************************************
 * DnsMapRcodeToStatus                     [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
DEFINE_FASTCALL1_WRAPPER( DnsMapRcodeToStatus )
DNS_STATUS FASTCALL DnsMapRcodeToStatus( BYTE rcode )
{
    TRACE( "(%u)\n", rcode );

    if (rcode == DNS_RCODE_NOERROR) return ERROR_SUCCESS;
    if (rcode >= DNS_RCODE_FORMERR && rcode <= DNS_RCODE_NOTZONE)
        return DNS_ERROR_RCODE_FORMAT_ERROR + (rcode - 1);
    if (rcode >= DNS_RCODE_BADSIG && rcode <= DNS_RCODE_BADTIME)
        return DNS_ERROR_RCODE_BADSIG + (rcode - DNS_RCODE_BADSIG);
    return DNS_ERROR_RCODE;
}

/******************************************************************************
 * DnsIsStatusRcode                        [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
DEFINE_FASTCALL1_WRAPPER( DnsIsStatusRcode )
BOOL FASTCALL DnsIsStatusRcode( DNS_STATUS status )
{
    TRACE( "(%ld)\n", status );
    return (status >= DNS_ERROR_RCODE_FORMAT_ERROR && status <= DNS_ERROR_RCODE_BADTIME);
}

static const struct
{
    WORD        type;
    const char *name;
} record_type_table[] =
{
    { 0,      "ZERO" },
    { 1,      "A" },
    { 2,      "NS" },
    { 3,      "MD" },
    { 4,      "MF" },
    { 5,      "CNAME" },
    { 6,      "SOA" },
    { 7,      "MB" },
    { 8,      "MG" },
    { 9,      "MR" },
    { 10,     "NULL" },
    { 11,     "WKS" },
    { 12,     "PTR" },
    { 13,     "HINFO" },
    { 14,     "MINFO" },
    { 15,     "MX" },
    { 16,     "TXT" },
    { 17,     "RP" },
    { 18,     "AFSDB" },
    { 19,     "X25" },
    { 20,     "ISDN" },
    { 21,     "RT" },
    { 22,     "NSAP" },
    { 23,     "NSAPPTR" },
    { 24,     "SIG" },
    { 25,     "KEY" },
    { 26,     "PX" },
    { 27,     "GPOS" },
    { 28,     "AAAA" },
    { 29,     "LOC" },
    { 30,     "NXT" },
    { 31,     "EID" },
    { 32,     "NIMLOC" },
    { 33,     "SRV" },
    { 34,     "ATMA" },
    { 35,     "NAPTR" },
    { 36,     "KX" },
    { 37,     "CERT" },
    { 38,     "A6" },
    { 39,     "DNAME" },
    { 40,     "SINK" },
    { 41,     "OPT" },
    { 42,     "42" },
    { 43,     "DS" },
    { 44,     "44" },
    { 45,     "45" },
    { 46,     "RRSIG" },
    { 47,     "NSEC" },
    { 48,     "DNSKEY" },
    { 49,     "DHCID" },
    { 50,     "NSEC3" },
    { 51,     "NSEC3PARAM" },
    { 52,     "TLSA" },
    { 100,    "UINFO" },
    { 101,    "UID" },
    { 102,    "GID" },
    { 103,    "UNSPEC" },
    { 248,    "ADDRS" },
    { 249,    "TKEY" },
    { 250,    "TSIG" },
    { 251,    "IXFR" },
    { 252,    "AXFR" },
    { 253,    "MAILB" },
    { 254,    "MAILA" },
    { 255,    "ALL" },
    { 0xff01, "WINS" },
    { 0xff02, "WINSR" },
};

/******************************************************************************
 * DnsRecordStringForType                  [DNSAPI.@]
 *
 */
const char * WINAPI DnsRecordStringForType( WORD type )
{
    unsigned int i;

    TRACE( "(%u)\n", type );

    for (i = 0; i < ARRAY_SIZE(record_type_table); i++)
        if (record_type_table[i].type == type) return record_type_table[i].name;
    return "UNKNOWN";
}

/******************************************************************************
 * DnsRecordTypeForName                    [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
WORD WINAPI DnsRecordTypeForName( char *name, DWORD len )
{
    unsigned int i;

    TRACE( "(%s, %lu)\n", debugstr_a(name), len );

    if (!name) return 0;
    if (!len) len = strlen( name );
    if (!len) return 0;

    for (i = 0; i < ARRAY_SIZE(record_type_table); i++)
    {
        if (strlen( record_type_table[i].name ) == len &&
            !strnicmp( name, record_type_table[i].name, len ))
            return record_type_table[i].type;
    }
    if (len == 3 && !strnicmp( name, "ANY", 3 )) return DNS_TYPE_ANY;
    if (len == 6 && !strnicmp( name, "NBSTAT", 6 )) return DNS_TYPE_WINSR;
    return 0;
}
