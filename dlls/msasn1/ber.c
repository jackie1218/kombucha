/*
 * Clean-room ASN.1 BER / DER / CER encoder and decoder
 *
 * Copyright 2024 Wine Project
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

#include <stdio.h>
#include "msasn1_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msasn1);

#define ASN1_IMPL_MAGIC 0x41534e31

static ASN1uint32_t ber_length_size(ASN1uint32_t len)
{
    if (len < 0x80) return 1;
    if (len <= 0xff) return 2;
    if (len <= 0xffff) return 3;
    if (len <= 0xffffff) return 4;
    return 5;
}

static void ber_write_length(ASN1octet_t *p, ASN1uint32_t len)
{
    if (len < 0x80)
    {
        p[0] = (ASN1octet_t)len;
    }
    else if (len <= 0xff)
    {
        p[0] = 0x81;
        p[1] = (ASN1octet_t)len;
    }
    else if (len <= 0xffff)
    {
        p[0] = 0x82;
        p[1] = (ASN1octet_t)(len >> 8);
        p[2] = (ASN1octet_t)len;
    }
    else if (len <= 0xffffff)
    {
        p[0] = 0x83;
        p[1] = (ASN1octet_t)(len >> 16);
        p[2] = (ASN1octet_t)(len >> 8);
        p[3] = (ASN1octet_t)len;
    }
    else
    {
        p[0] = 0x84;
        p[1] = (ASN1octet_t)(len >> 24);
        p[2] = (ASN1octet_t)(len >> 16);
        p[3] = (ASN1octet_t)(len >> 8);
        p[4] = (ASN1octet_t)len;
    }
}

int WINAPI ASN1BEREncCheck(ASN1encoding_t enc, ASN1uint32_t len)
{
    struct asn1_encoding_impl *impl = (struct asn1_encoding_impl *)enc;
    ASN1uint32_t used, needed, newsize;
    ASN1octet_t *newbuf;

    if (!enc)
        return 0;

    used = (enc->buf && enc->pos >= enc->buf) ? (ASN1uint32_t)(enc->pos - enc->buf) : 0;
    if (len > 0xffffffffu - used)
    {
        ASN1EncSetError(enc, ASN1_ERR_OVERFLOW);
        return 0;
    }

    needed = used + len;
    if (enc->buf && needed <= enc->size)
        return 1;

    if ((enc->dwFlags & ASN1ENCODE_SETBUFFER) && !(enc->dwFlags & ASN1ENCODE_ALLOCATEBUFFER))
    {
        ASN1EncSetError(enc, ASN1_ERR_OVERFLOW);
        return 0;
    }

    newsize = enc->size ? enc->size * 2 : ASN1_DEFAULT_ENC_BUF;
    while (newsize < needed)
    {
        if (newsize > 0x40000000u)
        {
            newsize = needed;
            break;
        }
        newsize *= 2;
    }

    newbuf = enc->buf ? asn1_realloc(enc->buf, newsize) : asn1_alloc(newsize);
    if (!newbuf)
    {
        ASN1EncSetError(enc, ASN1_ERR_MEMORY);
        return 0;
    }

    enc->buf = newbuf;
    enc->pos = newbuf + used;
    enc->size = newsize;
    if (impl->magic_ext == ASN1_IMPL_MAGIC)
        impl->owns_buf = TRUE;
    return 1;
}

int WINAPI ASN1BEREncTag(ASN1encoding_t enc, ASN1uint32_t tag)
{
    ASN1octet_t first = (ASN1octet_t)((tag >> 24) & 0xe0u);
    ASN1uint32_t num = tag & ASN1_TAG_NUMBER_MASK;
    ASN1octet_t tmp[6];
    ASN1uint32_t n = 0;

    if (!enc)
        return 0;

    if (num < 31)
    {
        if (!ASN1BEREncCheck(enc, 1))
            return 0;
        *enc->pos++ = (ASN1octet_t)(first | num);
        return 1;
    }

    tmp[n++] = (ASN1octet_t)(num & 0x7fu);
    num >>= 7;
    while (num)
    {
        tmp[n++] = (ASN1octet_t)((num & 0x7fu) | 0x80u);
        num >>= 7;
    }

    if (!ASN1BEREncCheck(enc, 1 + n))
        return 0;

    *enc->pos++ = (ASN1octet_t)(first | 0x1fu);
    while (n > 0)
        *enc->pos++ = tmp[--n];
    return 1;
}

int WINAPI ASN1BEREncLength(ASN1encoding_t enc, ASN1uint32_t len)
{
    ASN1uint32_t lsz;

    if (!enc)
        return 0;

    lsz = ber_length_size(len);
    if (!ASN1BEREncCheck(enc, lsz + len))
        return 0;

    ber_write_length(enc->pos, len);
    enc->pos += lsz;
    return 1;
}

int WINAPI ASN1BEREncExplicitTag(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t *lenoffset)
{
    if (!enc || !lenoffset)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    if (!ASN1BEREncTag(enc, tag | ASN1_TAG_CONSTRUCTED))
        return 0;

    if (!ASN1BEREncCheck(enc, 1))
        return 0;

    *lenoffset = (ASN1uint32_t)(enc->pos - enc->buf);
    *enc->pos++ = (enc->eRule == ASN1_BER_RULE_CER) ? 0x80 : 0x00;
    return 1;
}

int WINAPI ASN1BEREncEndOfContents(ASN1encoding_t enc, ASN1uint32_t lenoffset)
{
    ASN1uint32_t used, content_len, lsz, extra;

    if (!enc || !enc->buf)
        return 0;

    used = (ASN1uint32_t)(enc->pos - enc->buf);
    if (lenoffset >= used)
    {
        ASN1EncSetError(enc, ASN1_ERR_INTERNAL);
        return 0;
    }

    if (enc->eRule == ASN1_BER_RULE_CER && enc->buf[lenoffset] == 0x80)
    {
        if (!ASN1BEREncCheck(enc, 2))
            return 0;
        *enc->pos++ = 0x00;
        *enc->pos++ = 0x00;
        return 1;
    }

    content_len = used - lenoffset - 1;
    lsz = ber_length_size(content_len);
    extra = lsz - 1;

    if (extra > 0)
    {
        if (!ASN1BEREncCheck(enc, extra))
            return 0;
        memmove(enc->buf + lenoffset + lsz, enc->buf + lenoffset + 1, content_len);
        enc->pos += extra;
    }

    ber_write_length(enc->buf + lenoffset, content_len);
    return 1;
}

int WINAPI ASN1BEREncFlush(ASN1encoding_t enc)
{
    if (!enc)
        return 0;

    if (!enc->buf || enc->pos == enc->buf)
    {
        enc->len = 0;
        return 1;
    }

    enc->len = (ASN1uint32_t)(enc->pos - enc->buf);
    return 1;
}

int WINAPI ASN1BEREncNull(ASN1encoding_t enc, ASN1uint32_t tag)
{
    if (!ASN1BEREncTag(enc, tag))
        return 0;
    return ASN1BEREncLength(enc, 0);
}

int WINAPI ASN1BEREncBool(ASN1encoding_t enc, ASN1uint32_t tag, ASN1bool_t val)
{
    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, 1))
        return 0;
    *enc->pos++ = val ? 0xff : 0x00;
    return 1;
}

int WINAPI ASN1BEREncS32(ASN1encoding_t enc, ASN1uint32_t tag, ASN1int32_t val)
{
    ASN1octet_t bytes[4];
    ASN1uint32_t len;

    if (val >= -128 && val <= 127)
    {
        bytes[0] = (ASN1octet_t)val;
        len = 1;
    }
    else if (val >= -32768 && val <= 32767)
    {
        bytes[0] = (ASN1octet_t)(val >> 8);
        bytes[1] = (ASN1octet_t)val;
        len = 2;
    }
    else if (val >= -8388608 && val <= 8388607)
    {
        bytes[0] = (ASN1octet_t)(val >> 16);
        bytes[1] = (ASN1octet_t)(val >> 8);
        bytes[2] = (ASN1octet_t)val;
        len = 3;
    }
    else
    {
        bytes[0] = (ASN1octet_t)(val >> 24);
        bytes[1] = (ASN1octet_t)(val >> 16);
        bytes[2] = (ASN1octet_t)(val >> 8);
        bytes[3] = (ASN1octet_t)val;
        len = 4;
    }

    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, len))
        return 0;
    memcpy(enc->pos, bytes, len);
    enc->pos += len;
    return 1;
}

int WINAPI ASN1BEREncU32(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t val)
{
    ASN1octet_t bytes[5];
    ASN1uint32_t len;

    if (val < 0x80)
    {
        bytes[0] = (ASN1octet_t)val;
        len = 1;
    }
    else if (val < 0x8000)
    {
        bytes[0] = (ASN1octet_t)(val >> 8);
        bytes[1] = (ASN1octet_t)val;
        len = 2;
    }
    else if (val < 0x800000)
    {
        bytes[0] = (ASN1octet_t)(val >> 16);
        bytes[1] = (ASN1octet_t)(val >> 8);
        bytes[2] = (ASN1octet_t)val;
        len = 3;
    }
    else if (val < 0x80000000u)
    {
        bytes[0] = (ASN1octet_t)(val >> 24);
        bytes[1] = (ASN1octet_t)(val >> 16);
        bytes[2] = (ASN1octet_t)(val >> 8);
        bytes[3] = (ASN1octet_t)val;
        len = 4;
    }
    else
    {
        bytes[0] = 0x00;
        bytes[1] = (ASN1octet_t)(val >> 24);
        bytes[2] = (ASN1octet_t)(val >> 16);
        bytes[3] = (ASN1octet_t)(val >> 8);
        bytes[4] = (ASN1octet_t)val;
        len = 5;
    }

    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, len))
        return 0;
    memcpy(enc->pos, bytes, len);
    enc->pos += len;
    return 1;
}

int WINAPI ASN1BEREncSX(ASN1encoding_t enc, ASN1uint32_t tag, ASN1intx_t *val)
{
    ASN1uint32_t start = 0, len;

    if (!enc || !val)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    if (!val->length || !val->value)
        return ASN1BEREncS32(enc, tag, 0);

    while (start + 1 < val->length)
    {
        if (val->value[start] == 0x00 && !(val->value[start + 1] & 0x80))
            start++;
        else if (val->value[start] == 0xff && (val->value[start + 1] & 0x80))
            start++;
        else
            break;
    }

    len = val->length - start;
    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, len))
        return 0;
    memcpy(enc->pos, val->value + start, len);
    enc->pos += len;
    return 1;
}

int WINAPI ASN1BEREncDouble(ASN1encoding_t enc, ASN1uint32_t tag, double val)
{
    FIXME("(%p %08lx %f) not implemented\n", enc, tag, val);
    if (enc)
        ASN1EncSetError(enc, ASN1_ERR_NYI);
    return ASN1_ERR_NYI;
}

int WINAPI ASN1BEREncBitString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t bitlen, ASN1octet_t *val)
{
    ASN1uint32_t nbytes = (bitlen + 7) >> 3;
    ASN1octet_t unused = (ASN1octet_t)((8 - (bitlen & 7)) & 7);

    if (!enc)
        return 0;

    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, nbytes + 1))
        return 0;

    *enc->pos++ = unused;
    if (nbytes && val)
    {
        memcpy(enc->pos, val, nbytes);
        if (unused)
            enc->pos[nbytes - 1] &= (ASN1octet_t)(0xffu << unused);
        enc->pos += nbytes;
    }
    return 1;
}

int WINAPI ASN1CEREncBitString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t bitlen, ASN1octet_t *val)
{
    return ASN1BEREncBitString(enc, tag, bitlen, val);
}

int WINAPI ASN1DEREncBitString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t bitlen, ASN1octet_t *val)
{
    return ASN1BEREncBitString(enc, tag, bitlen, val);
}

int WINAPI ASN1BEREncOctetString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1octet_t *val)
{
    if (!enc)
        return 0;

    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, len))
        return 0;
    if (len && val)
    {
        memcpy(enc->pos, val, len);
        enc->pos += len;
    }
    return 1;
}

int WINAPI ASN1CEREncOctetString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1octet_t *val)
{
    return ASN1BEREncOctetString(enc, tag, len, val);
}

int WINAPI ASN1DEREncOctetString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1octet_t *val)
{
    return ASN1BEREncOctetString(enc, tag, len, val);
}

int WINAPI ASN1BEREncCharString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char_t *val)
{
    return ASN1BEREncOctetString(enc, tag, len, (ASN1octet_t *)val);
}

int WINAPI ASN1CEREncCharString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char_t *val)
{
    return ASN1BEREncCharString(enc, tag, len, val);
}

int WINAPI ASN1DEREncCharString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char_t *val)
{
    return ASN1BEREncCharString(enc, tag, len, val);
}

int WINAPI ASN1BEREncChar16String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char16_t *val)
{
    ASN1uint32_t i;

    if (!enc)
        return 0;
    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, len * 2))
        return 0;

    for (i = 0; i < len; i++)
    {
        ASN1char16_t c = val ? val[i] : 0;
        *enc->pos++ = (ASN1octet_t)(c >> 8);
        *enc->pos++ = (ASN1octet_t)(c & 0xff);
    }
    return 1;
}

int WINAPI ASN1CEREncChar16String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char16_t *val)
{
    return ASN1BEREncChar16String(enc, tag, len, val);
}

int WINAPI ASN1DEREncChar16String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char16_t *val)
{
    return ASN1BEREncChar16String(enc, tag, len, val);
}

int WINAPI ASN1BEREncChar32String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char32_t *val)
{
    ASN1uint32_t i;

    if (!enc)
        return 0;
    if (!ASN1BEREncTag(enc, tag))
        return 0;
    if (!ASN1BEREncLength(enc, len * 4))
        return 0;

    for (i = 0; i < len; i++)
    {
        ASN1char32_t c = val ? val[i] : 0;
        *enc->pos++ = (ASN1octet_t)(c >> 24);
        *enc->pos++ = (ASN1octet_t)(c >> 16);
        *enc->pos++ = (ASN1octet_t)(c >> 8);
        *enc->pos++ = (ASN1octet_t)(c & 0xff);
    }
    return 1;
}

int WINAPI ASN1CEREncChar32String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char32_t *val)
{
    return ASN1BEREncChar32String(enc, tag, len, val);
}

int WINAPI ASN1DEREncChar32String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, ASN1char32_t *val)
{
    return ASN1BEREncChar32String(enc, tag, len, val);
}

int WINAPI ASN1BEREncMultibyteString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1charstring_t *val)
{
    if (!val)
        return ASN1BEREncCharString(enc, tag, 0, NULL);
    return ASN1BEREncCharString(enc, tag, val->length, val->value);
}

int WINAPI ASN1CEREncMultibyteString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1charstring_t *val)
{
    return ASN1BEREncMultibyteString(enc, tag, val);
}

int WINAPI ASN1DEREncMultibyteString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1charstring_t *val)
{
    return ASN1BEREncMultibyteString(enc, tag, val);
}

int WINAPI ASN1BEREncZeroMultibyteString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1ztcharstring_t val)
{
    ASN1uint32_t len = val ? (ASN1uint32_t)strlen(val) : 0;
    return ASN1BEREncCharString(enc, tag, len, val);
}

int WINAPI ASN1CEREncZeroMultibyteString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1ztcharstring_t val)
{
    return ASN1BEREncZeroMultibyteString(enc, tag, val);
}

int WINAPI ASN1DEREncZeroMultibyteString(ASN1encoding_t enc, ASN1uint32_t tag, ASN1ztcharstring_t val)
{
    return ASN1BEREncZeroMultibyteString(enc, tag, val);
}

int WINAPI ASN1BEREncUTF8String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, WCHAR *val)
{
    int utf8_len;
    char *utf8_buf;
    int ret;

    if (!enc)
        return 0;
    if (!len || !val)
        return ASN1BEREncOctetString(enc, tag, 0, NULL);

    utf8_len = WideCharToMultiByte(CP_UTF8, 0, val, (int)len, NULL, 0, NULL, NULL);
    if (utf8_len <= 0)
    {
        ASN1EncSetError(enc, ASN1_ERR_UTF8);
        return 0;
    }

    utf8_buf = asn1_alloc(utf8_len);
    if (!utf8_buf)
    {
        ASN1EncSetError(enc, ASN1_ERR_MEMORY);
        return 0;
    }

    WideCharToMultiByte(CP_UTF8, 0, val, (int)len, utf8_buf, utf8_len, NULL, NULL);
    ret = ASN1BEREncOctetString(enc, tag, (ASN1uint32_t)utf8_len, (ASN1octet_t *)utf8_buf);
    asn1_free(utf8_buf);
    return ret;
}

int WINAPI ASN1DEREncUTF8String(ASN1encoding_t enc, ASN1uint32_t tag, ASN1uint32_t len, WCHAR *val)
{
    return ASN1BEREncUTF8String(enc, tag, len, val);
}

int WINAPI ASN1BEREncEoid(ASN1encoding_t enc, ASN1uint32_t tag, ASN1encodedOID_t *val)
{
    if (!enc || !val)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }
    return ASN1BEREncOctetString(enc, tag, val->length, val->value);
}

static int ber_enc_oid_components(ASN1encoding_t enc, ASN1uint32_t tag, const ASN1uint32_t *comps, ASN1uint32_t count)
{
    ASN1octet_t stack_buf[128];
    ASN1octet_t *buf = stack_buf;
    ASN1uint32_t cap = sizeof(stack_buf), pos = 0, i;
    int ret;

    if (!enc || !comps || count < 2 || comps[0] > 2 || (comps[0] < 2 && comps[1] >= 40))
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_CORRUPT);
        return 0;
    }

    if (count * 5 > cap)
    {
        cap = count * 5;
        buf = asn1_alloc(cap);
        if (!buf)
        {
            ASN1EncSetError(enc, ASN1_ERR_MEMORY);
            return 0;
        }
    }

    for (i = 1; i < count; i++)
    {
        ASN1uint32_t sub = (i == 1) ? (comps[0] * 40u + comps[1]) : comps[i];
        ASN1octet_t tmp[5];
        int n = 0;

        tmp[n++] = (ASN1octet_t)(sub & 0x7fu);
        sub >>= 7;
        while (sub)
        {
            tmp[n++] = (ASN1octet_t)((sub & 0x7fu) | 0x80u);
            sub >>= 7;
        }
        while (n > 0)
            buf[pos++] = tmp[--n];
    }

    ret = ASN1BEREncOctetString(enc, tag, pos, buf);
    if (buf != stack_buf)
        asn1_free(buf);
    return ret;
}

int WINAPI ASN1BEREncObjectIdentifier(ASN1encoding_t enc, ASN1uint32_t tag, ASN1objectidentifier_t *val)
{
    ASN1uint32_t comps[64];
    ASN1uint32_t count = 0;
    ASN1objectidentifier_t node;

    if (!enc || !val)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    node = *val;
    while (node && count < ARRAY_SIZE(comps))
    {
        comps[count++] = node->value;
        node = node->next;
    }

    return ber_enc_oid_components(enc, tag, comps, count);
}

int WINAPI ASN1BEREncObjectIdentifier2(ASN1encoding_t enc, ASN1uint32_t tag, ASN1objectidentifier2_t *val)
{
    if (!enc || !val)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }
    return ber_enc_oid_components(enc, tag, val->value, val->count);
}

int WINAPI ASN1BEREncOpenType(ASN1encoding_t enc, ASN1open_t *val)
{
    if (!enc || !val)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    if (!val->length)
        return 1;
    if (!val->encoded)
    {
        ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    if (!ASN1BEREncCheck(enc, val->length))
        return 0;
    memcpy(enc->pos, val->encoded, val->length);
    enc->pos += val->length;
    return 1;
}

int WINAPI ASN1BEREncUTCTime(ASN1encoding_t enc, ASN1uint32_t tag, ASN1utctime_t *val)
{
    char buf[32];
    int n;

    if (!enc || !val)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    if (val->universal || val->diff == 0)
    {
        n = snprintf(buf, sizeof(buf), "%02u%02u%02u%02u%02u%02uZ",
                     val->year % 100, val->month, val->day,
                     val->hour, val->minute, val->second);
    }
    else
    {
        int d = val->diff;
        char sign = '+';
        if (d < 0) { sign = '-'; d = -d; }
        n = snprintf(buf, sizeof(buf), "%02u%02u%02u%02u%02u%02u%c%02d%02d",
                     val->year % 100, val->month, val->day,
                     val->hour, val->minute, val->second,
                     sign, d / 60, d % 60);
    }

    return ASN1BEREncCharString(enc, tag, (ASN1uint32_t)n, buf);
}

int WINAPI ASN1CEREncUTCTime(ASN1encoding_t enc, ASN1uint32_t tag, ASN1utctime_t *val)
{
    return ASN1BEREncUTCTime(enc, tag, val);
}

int WINAPI ASN1DEREncUTCTime(ASN1encoding_t enc, ASN1uint32_t tag, ASN1utctime_t *val)
{
    return ASN1BEREncUTCTime(enc, tag, val);
}

int WINAPI ASN1BEREncGeneralizedTime(ASN1encoding_t enc, ASN1uint32_t tag, ASN1generalizedtime_t *val)
{
    char buf[40];
    int n;

    if (!enc || !val)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    n = snprintf(buf, sizeof(buf), "%04u%02u%02u%02u%02u%02u",
                 val->year, val->month, val->day,
                 val->hour, val->minute, val->second);
    if (val->millisecond)
    {
        char frac[8];
        int flen = snprintf(frac, sizeof(frac), ".%03u", val->millisecond % 1000);
        while (flen > 1 && frac[flen - 1] == '0')
            flen--;
        memcpy(buf + n, frac, flen);
        n += flen;
    }

    if (val->universal || val->diff == 0)
    {
        buf[n++] = 'Z';
        buf[n] = '\0';
    }
    else
    {
        int d = val->diff;
        char sign = '+';
        if (d < 0) { sign = '-'; d = -d; }
        n += snprintf(buf + n, sizeof(buf) - n, "%c%02d%02d", sign, d / 60, d % 60);
    }

    return ASN1BEREncCharString(enc, tag, (ASN1uint32_t)n, buf);
}

int WINAPI ASN1CEREncGeneralizedTime(ASN1encoding_t enc, ASN1uint32_t tag, ASN1generalizedtime_t *val)
{
    return ASN1BEREncGeneralizedTime(enc, tag, val);
}

int WINAPI ASN1DEREncGeneralizedTime(ASN1encoding_t enc, ASN1uint32_t tag, ASN1generalizedtime_t *val)
{
    return ASN1BEREncGeneralizedTime(enc, tag, val);
}

/* DER / CER sorted SET OF block encoding */
int WINAPI ASN1DEREncBeginBlk(ASN1encoding_t enc, ASN1blocktype_e blktype, void **blk_out)
{
    struct asn1_der_blk *blk;

    if (!enc || !blk_out)
        return 0;

    blk = asn1_alloc(sizeof(*blk));
    if (!blk)
    {
        ASN1EncSetError(enc, ASN1_ERR_MEMORY);
        return 0;
    }

    blk->type = blktype;
    blk->parent = enc;
    blk->current = NULL;
    blk->elems = NULL;
    blk->count = 0;
    blk->capacity = 0;
    *blk_out = blk;
    return 1;
}

int WINAPI ASN1DEREncNewBlkElement(void *blk_ptr, ASN1encoding_t *enc_out)
{
    struct asn1_der_blk *blk = blk_ptr;
    ASN1error_e err;

    if (!blk || !enc_out)
        return 0;

    if (!blk->current)
    {
        err = ASN1_CreateEncoder(blk->parent->module, &blk->current, NULL, 0, blk->parent);
        if (err != ASN1_SUCCESS)
        {
            ASN1EncSetError(blk->parent, err);
            return 0;
        }
    }
    else
    {
        blk->current->pos = blk->current->buf;
        blk->current->len = 0;
        blk->current->err = ASN1_SUCCESS;
    }

    *enc_out = blk->current;
    return 1;
}

int WINAPI ASN1DEREncFlushBlkElement(void *blk_ptr)
{
    struct asn1_der_blk *blk = blk_ptr;
    ASN1encoding_t cur;
    ASN1octet_t *copy;

    if (!blk || !blk->current)
        return 0;

    cur = blk->current;
    if (!ASN1BEREncFlush(cur))
        return 0;

    if (blk->count >= blk->capacity)
    {
        ASN1uint32_t newcap = blk->capacity ? blk->capacity * 2 : 8;
        struct asn1_der_blk_elem *ne = asn1_realloc(blk->elems, newcap * sizeof(*ne));
        if (!ne)
        {
            ASN1EncSetError(blk->parent, ASN1_ERR_MEMORY);
            return 0;
        }
        blk->elems = ne;
        blk->capacity = newcap;
    }

    copy = asn1_alloc(cur->len ? cur->len : 1);
    if (!copy)
    {
        ASN1EncSetError(blk->parent, ASN1_ERR_MEMORY);
        return 0;
    }
    if (cur->len && cur->buf)
        memcpy(copy, cur->buf, cur->len);

    blk->elems[blk->count].data = copy;
    blk->elems[blk->count].len = cur->len;
    blk->count++;

    cur->pos = cur->buf;
    cur->len = 0;
    return 1;
}

static int CDECL cmp_der_blk_elem(const void *a, const void *b)
{
    const struct asn1_der_blk_elem *ea = a;
    const struct asn1_der_blk_elem *eb = b;
    ASN1uint32_t minlen = (ea->len < eb->len) ? ea->len : eb->len;
    int r = minlen ? memcmp(ea->data, eb->data, minlen) : 0;
    if (r) return r;
    if (ea->len < eb->len) return -1;
    if (ea->len > eb->len) return 1;
    return 0;
}

int WINAPI ASN1DEREncEndBlk(void *blk_ptr)
{
    struct asn1_der_blk *blk = blk_ptr;
    ASN1uint32_t i, total = 0;
    int ret = 1;

    if (!blk)
        return 0;

    if (blk->type == ASN1_DER_SET_OF_BLOCK && blk->count > 1)
        qsort(blk->elems, blk->count, sizeof(*blk->elems), cmp_der_blk_elem);

    for (i = 0; i < blk->count; i++)
        total += blk->elems[i].len;

    if (total && !ASN1BEREncCheck(blk->parent, total))
    {
        ret = 0;
    }
    else
    {
        for (i = 0; i < blk->count; i++)
        {
            if (blk->elems[i].len)
            {
                memcpy(blk->parent->pos, blk->elems[i].data, blk->elems[i].len);
                blk->parent->pos += blk->elems[i].len;
            }
        }
    }

    for (i = 0; i < blk->count; i++)
        asn1_free(blk->elems[i].data);
    asn1_free(blk->elems);
    if (blk->current)
        ASN1_CloseEncoder(blk->current);
    asn1_free(blk);
    return ret;
}

int WINAPI ASN1CEREncBeginBlk(ASN1encoding_t enc, ASN1blocktype_e blktype, void **blk_out)
{
    return ASN1DEREncBeginBlk(enc, blktype, blk_out);
}

int WINAPI ASN1CEREncNewBlkElement(void *blk_ptr, ASN1encoding_t *enc_out)
{
    return ASN1DEREncNewBlkElement(blk_ptr, enc_out);
}

int WINAPI ASN1CEREncFlushBlkElement(void *blk_ptr)
{
    return ASN1DEREncFlushBlkElement(blk_ptr);
}

int WINAPI ASN1CEREncEndBlk(void *blk_ptr)
{
    return ASN1DEREncEndBlk(blk_ptr);
}

/* ==================== BER / DER DECODING ==================== */

static ASN1uint32_t dec_remaining(ASN1decoding_t dec)
{
    ASN1octet_t *end;
    if (!dec || !dec->buf || !dec->pos)
        return 0;
    end = dec->buf + dec->size;
    if (dec->pos >= end)
        return 0;
    return (ASN1uint32_t)(end - dec->pos);
}

int WINAPI ASN1BERDecCheck(ASN1decoding_t dec, ASN1uint32_t len)
{
    if (!dec)
        return 0;
    if (dec_remaining(dec) < len)
    {
        ASN1DecSetError(dec, ASN1_ERR_EOD);
        return 0;
    }
    return 1;
}

static int ber_read_tag(ASN1decoding_t dec, ASN1uint32_t *tag_out, ASN1uint32_t *constructed_out, BOOL advance)
{
    ASN1octet_t *p;
    ASN1uint32_t rem, cls, num;
    ASN1octet_t first;

    if (!dec)
        return 0;

    rem = dec_remaining(dec);
    if (rem < 1)
    {
        ASN1DecSetError(dec, ASN1_ERR_EOD);
        return 0;
    }

    p = dec->pos;
    first = *p++;
    rem--;

    cls = ((ASN1uint32_t)(first & 0xc0u)) << 24;
    if (constructed_out)
        *constructed_out = (first & 0x20u) ? 1 : 0;

    num = first & 0x1fu;
    if (num == 0x1fu)
    {
        ASN1uint32_t count = 0;
        num = 0;
        for (;;)
        {
            ASN1octet_t b;
            if (!rem)
            {
                ASN1DecSetError(dec, ASN1_ERR_EOD);
                return 0;
            }
            b = *p++;
            rem--;
            if (count >= 4 || (num & 0xfe000000u))
            {
                ASN1DecSetError(dec, ASN1_ERR_LARGE);
                return 0;
            }
            num = (num << 7) | (b & 0x7fu);
            count++;
            if (!(b & 0x80u))
                break;
        }
    }

    if (tag_out)
        *tag_out = cls | num;
    if (advance)
        dec->pos = p;
    return 1;
}

int WINAPI ASN1BERDecPeekTag(ASN1decoding_t dec, ASN1uint32_t *tag)
{
    if (!dec || !tag)
        return 0;
    return ber_read_tag(dec, tag, NULL, FALSE);
}

int WINAPI ASN1BERDecTag(ASN1decoding_t dec, ASN1uint32_t expected_tag, ASN1uint32_t *constructed)
{
    ASN1uint32_t actual = 0;
    ASN1octet_t *saved;

    if (!dec)
        return 0;

    saved = dec->pos;
    if (!ber_read_tag(dec, &actual, constructed, TRUE))
        return 0;

    if (expected_tag != 0 && (actual & (ASN1_TAG_CLASS_MASK | ASN1_TAG_NUMBER_MASK)) !=
                             (expected_tag & (ASN1_TAG_CLASS_MASK | ASN1_TAG_NUMBER_MASK)))
    {
        dec->pos = saved;
        ASN1DecSetError(dec, ASN1_ERR_BADTAG);
        return 0;
    }

    return 1;
}

int WINAPI ASN1BERDecLength(ASN1decoding_t dec, ASN1uint32_t *len, ASN1uint32_t *infinite)
{
    ASN1octet_t b;
    ASN1uint32_t nbytes, val, i;

    if (!dec || !len)
        return 0;

    if (infinite)
        *infinite = 0;

    if (!ASN1BERDecCheck(dec, 1))
        return 0;

    b = *dec->pos++;
    if (!(b & 0x80u))
    {
        *len = b;
        return 1;
    }

    if (b == 0x80u)
    {
        if (!infinite)
        {
            ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
            return 0;
        }
        *len = 0;
        *infinite = 1;
        return 1;
    }

    nbytes = b & 0x7fu;
    if (nbytes > 4)
    {
        ASN1DecSetError(dec, ASN1_ERR_LARGE);
        return 0;
    }

    if (!ASN1BERDecCheck(dec, nbytes))
        return 0;

    val = 0;
    for (i = 0; i < nbytes; i++)
        val = (val << 8) | *dec->pos++;

    if (dec_remaining(dec) < val)
    {
        ASN1DecSetError(dec, ASN1_ERR_EOD);
        return 0;
    }

    *len = val;
    return 1;
}

int WINAPI ASN1BERDecExplicitTag(ASN1decoding_t dec, ASN1uint32_t tag, ASN1decoding_t *dd, ASN1octet_t **di)
{
    ASN1uint32_t constructed = 0, len = 0, infinite = 0;

    if (!dec)
        return 0;

    if (dd)
        *dd = dec;

    if (!ASN1BERDecTag(dec, tag, &constructed))
        return 0;

    if (!ASN1BERDecLength(dec, &len, &infinite))
        return 0;

    if (infinite)
    {
        if (di) *di = NULL;
    }
    else
    {
        if (dec_remaining(dec) < len)
        {
            ASN1DecSetError(dec, ASN1_ERR_EOD);
            return 0;
        }
        if (di) *di = dec->pos + len;
    }

    return 1;
}

int WINAPI ASN1BERDecNotEndOfContents(ASN1decoding_t dec, ASN1octet_t *di)
{
    if (!dec)
        return 0;

    if (di)
        return dec->pos < di;

    if (dec_remaining(dec) >= 2 && dec->pos[0] == 0x00 && dec->pos[1] == 0x00)
        return 0;

    return dec_remaining(dec) > 0;
}

int WINAPI ASN1BERDecEndOfContents(ASN1decoding_t dec, ASN1decoding_t dd, ASN1octet_t *di)
{
    ASN1decoding_t cur = dd ? dd : dec;

    if (!dec || !cur)
        return 0;

    if (di)
    {
        if (cur->pos != di)
        {
            ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
            return 0;
        }
        dec->pos = di;
    }
    else
    {
        if (dec_remaining(cur) < 2 || cur->pos[0] != 0x00 || cur->pos[1] != 0x00)
        {
            ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
            return 0;
        }
        cur->pos += 2;
        dec->pos = cur->pos;
    }

    if (dd && dd != dec)
        ASN1_CloseDecoder(dd);

    return 1;
}

int WINAPI ASN1BERDecFlush(ASN1decoding_t dec)
{
    if (!dec)
        return 0;

    if (dec->buf && dec->pos >= dec->buf)
    {
        dec->len = (ASN1uint32_t)(dec->pos - dec->buf);
        if (dec->len < dec->size)
            ASN1DecSetError(dec, ASN1_WRN_NOEOD);
    }
    return 1;
}

int WINAPI ASN1BERDecSkip(ASN1decoding_t dec)
{
    ASN1uint32_t tag = 0, constructed = 0, len = 0, infinite = 0;

    if (!dec)
        return 0;

    if (!ber_read_tag(dec, &tag, &constructed, TRUE))
        return 0;
    if (!ASN1BERDecLength(dec, &len, &infinite))
        return 0;

    if (!infinite)
    {
        if (!ASN1BERDecCheck(dec, len))
            return 0;
        dec->pos += len;
        return 1;
    }

    while (ASN1BERDecNotEndOfContents(dec, NULL))
    {
        if (!ASN1BERDecSkip(dec))
            return 0;
    }
    return ASN1BERDecEndOfContents(dec, dec, NULL);
}

int WINAPI ASN1BERDecNull(ASN1decoding_t dec, ASN1uint32_t tag)
{
    ASN1uint32_t len = 0;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len != 0)
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }
    return 1;
}

int WINAPI ASN1BERDecBool(ASN1decoding_t dec, ASN1uint32_t tag, ASN1bool_t *val)
{
    ASN1uint32_t len = 0;

    if (!dec || !val)
        return 0;
    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len != 1 || !ASN1BERDecCheck(dec, 1))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }
    *val = (*dec->pos++ != 0) ? 1 : 0;
    return 1;
}

static int ber_dec_signed(ASN1decoding_t dec, ASN1uint32_t tag, ASN1int32_t *out, ASN1int32_t minv, ASN1int32_t maxv)
{
    ASN1uint32_t len = 0, i;
    ASN1int32_t val;

    if (!dec || !out)
        return 0;
    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len == 0 || len > 4 || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, len > 4 ? ASN1_ERR_LARGE : ASN1_ERR_CORRUPT);
        return 0;
    }

    val = (dec->pos[0] & 0x80u) ? -1 : 0;
    for (i = 0; i < len; i++)
        val = (ASN1int32_t)(((ASN1uint32_t)val << 8) | *dec->pos++);

    if (val < minv || val > maxv)
    {
        ASN1DecSetError(dec, ASN1_ERR_LARGE);
        return 0;
    }

    *out = val;
    return 1;
}

static int ber_dec_unsigned(ASN1decoding_t dec, ASN1uint32_t tag, ASN1uint32_t *out, ASN1uint32_t maxv)
{
    ASN1uint32_t len = 0, i, val = 0;

    if (!dec || !out)
        return 0;
    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len == 0 || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }
    if (dec->pos[0] & 0x80u)
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    if (len == 5 && dec->pos[0] == 0)
    {
        dec->pos++;
        len--;
    }
    if (len > 4)
    {
        ASN1DecSetError(dec, ASN1_ERR_LARGE);
        return 0;
    }

    for (i = 0; i < len; i++)
        val = (val << 8) | *dec->pos++;

    if (val > maxv)
    {
        ASN1DecSetError(dec, ASN1_ERR_LARGE);
        return 0;
    }

    *out = val;
    return 1;
}

int WINAPI ASN1BERDecS8Val(ASN1decoding_t dec, ASN1uint32_t tag, ASN1int8_t *val)
{
    ASN1int32_t v = 0;
    if (!val || !ber_dec_signed(dec, tag, &v, -128, 127))
        return 0;
    *val = (ASN1int8_t)v;
    return 1;
}

int WINAPI ASN1BERDecS16Val(ASN1decoding_t dec, ASN1uint32_t tag, ASN1int16_t *val)
{
    ASN1int32_t v = 0;
    if (!val || !ber_dec_signed(dec, tag, &v, -32768, 32767))
        return 0;
    *val = (ASN1int16_t)v;
    return 1;
}

int WINAPI ASN1BERDecS32Val(ASN1decoding_t dec, ASN1uint32_t tag, ASN1int32_t *val)
{
    return ber_dec_signed(dec, tag, val, (-2147483647 - 1), 2147483647);
}

int WINAPI ASN1BERDecU8Val(ASN1decoding_t dec, ASN1uint32_t tag, ASN1uint8_t *val)
{
    ASN1uint32_t v = 0;
    if (!val || !ber_dec_unsigned(dec, tag, &v, 0xffu))
        return 0;
    *val = (ASN1uint8_t)v;
    return 1;
}

int WINAPI ASN1BERDecU16Val(ASN1decoding_t dec, ASN1uint32_t tag, ASN1uint16_t *val)
{
    ASN1uint32_t v = 0;
    if (!val || !ber_dec_unsigned(dec, tag, &v, 0xffffu))
        return 0;
    *val = (ASN1uint16_t)v;
    return 1;
}

int WINAPI ASN1BERDecU32Val(ASN1decoding_t dec, ASN1uint32_t tag, ASN1uint32_t *val)
{
    return ber_dec_unsigned(dec, tag, val, 0xffffffffu);
}

int WINAPI ASN1BERDecSXVal(ASN1decoding_t dec, ASN1uint32_t tag, ASN1intx_t *val)
{
    ASN1uint32_t len = 0;

    if (!dec || !val)
        return 0;
    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (!len || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    val->value = ASN1DecAlloc(dec, len);
    if (!val->value)
        return 0;
    memcpy(val->value, dec->pos, len);
    val->length = len;
    dec->pos += len;
    return 1;
}

int WINAPI ASN1BERDecDouble(ASN1decoding_t dec, ASN1uint32_t tag, double *val)
{
    FIXME("(%p %08lx %p) not implemented\n", dec, tag, val);
    if (dec)
        ASN1DecSetError(dec, ASN1_ERR_NYI);
    return 0;
}

static int ber_dec_bitstring_common(ASN1decoding_t dec, ASN1uint32_t tag, ASN1bitstring_t *val, BOOL alloc_copy)
{
    ASN1uint32_t len = 0;
    ASN1octet_t unused;

    if (!dec || !val)
        return 0;

    val->length = 0;
    val->value = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len < 1 || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    unused = *dec->pos++;
    len--;
    if (unused > 7 || (len == 0 && unused != 0))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    val->length = len * 8 - unused;
    if (len)
    {
        if (alloc_copy)
        {
            val->value = ASN1DecAlloc(dec, len);
            if (!val->value)
                return 0;
            memcpy(val->value, dec->pos, len);
        }
        else
        {
            val->value = dec->pos;
        }
        dec->pos += len;
    }
    return 1;
}

int WINAPI ASN1BERDecBitString(ASN1decoding_t dec, ASN1uint32_t tag, ASN1bitstring_t *val)
{
    return ber_dec_bitstring_common(dec, tag, val, TRUE);
}

int WINAPI ASN1BERDecBitString2(ASN1decoding_t dec, ASN1uint32_t tag, ASN1bitstring_t *val)
{
    return ber_dec_bitstring_common(dec, tag, val, FALSE);
}

static int ber_dec_octetstring_common(ASN1decoding_t dec, ASN1uint32_t tag, ASN1octetstring_t *val, BOOL alloc_copy)
{
    ASN1uint32_t len = 0;

    if (!dec || !val)
        return 0;

    val->length = 0;
    val->value = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (!ASN1BERDecCheck(dec, len))
        return 0;

    val->length = len;
    if (len)
    {
        if (alloc_copy)
        {
            val->value = ASN1DecAlloc(dec, len);
            if (!val->value)
                return 0;
            memcpy(val->value, dec->pos, len);
        }
        else
        {
            val->value = dec->pos;
        }
        dec->pos += len;
    }
    return 1;
}

int WINAPI ASN1BERDecOctetString(ASN1decoding_t dec, ASN1uint32_t tag, ASN1octetstring_t *val)
{
    return ber_dec_octetstring_common(dec, tag, val, TRUE);
}

int WINAPI ASN1BERDecOctetString2(ASN1decoding_t dec, ASN1uint32_t tag, ASN1octetstring_t *val)
{
    return ber_dec_octetstring_common(dec, tag, val, FALSE);
}

int WINAPI ASN1BERDecCharString(ASN1decoding_t dec, ASN1uint32_t tag, ASN1charstring_t *val)
{
    ASN1octetstring_t oct;
    if (!val || !ASN1BERDecOctetString(dec, tag, &oct))
        return 0;
    val->length = oct.length;
    val->value = (ASN1char_t *)oct.value;
    return 1;
}

int WINAPI ASN1BERDecZeroCharString(ASN1decoding_t dec, ASN1uint32_t tag, ASN1ztcharstring_t *val)
{
    ASN1uint32_t len = 0;
    ASN1char_t *s;

    if (!dec || !val)
        return 0;
    *val = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (!ASN1BERDecCheck(dec, len))
        return 0;

    s = ASN1DecAlloc(dec, len + 1);
    if (!s)
        return 0;
    if (len)
        memcpy(s, dec->pos, len);
    s[len] = '\0';
    dec->pos += len;
    *val = s;
    return 1;
}

int WINAPI ASN1BERDecChar16String(ASN1decoding_t dec, ASN1uint32_t tag, ASN1char16string_t *val)
{
    ASN1uint32_t len = 0, count, i;

    if (!dec || !val)
        return 0;
    val->length = 0;
    val->value = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if ((len & 1) || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    count = len / 2;
    val->length = count;
    if (count)
    {
        val->value = ASN1DecAlloc(dec, count * sizeof(ASN1char16_t));
        if (!val->value)
            return 0;
        for (i = 0; i < count; i++)
        {
            ASN1uint16_t hi = dec->pos[0];
            ASN1uint16_t lo = dec->pos[1];
            val->value[i] = (ASN1char16_t)((hi << 8) | lo);
            dec->pos += 2;
        }
    }
    return 1;
}

int WINAPI ASN1BERDecZeroChar16String(ASN1decoding_t dec, ASN1uint32_t tag, ASN1ztchar16string_t *val)
{
    ASN1uint32_t len = 0, count, i;
    ASN1char16_t *s;

    if (!dec || !val)
        return 0;
    *val = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if ((len & 1) || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    count = len / 2;
    s = ASN1DecAlloc(dec, (count + 1) * sizeof(ASN1char16_t));
    if (!s)
        return 0;
    for (i = 0; i < count; i++)
    {
        ASN1uint16_t hi = dec->pos[0];
        ASN1uint16_t lo = dec->pos[1];
        s[i] = (ASN1char16_t)((hi << 8) | lo);
        dec->pos += 2;
    }
    s[count] = 0;
    *val = s;
    return 1;
}

int WINAPI ASN1BERDecChar32String(ASN1decoding_t dec, ASN1uint32_t tag, ASN1char32string_t *val)
{
    ASN1uint32_t len = 0, count, i;

    if (!dec || !val)
        return 0;
    val->length = 0;
    val->value = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if ((len & 3) || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    count = len / 4;
    val->length = count;
    if (count)
    {
        val->value = ASN1DecAlloc(dec, count * sizeof(ASN1char32_t));
        if (!val->value)
            return 0;
        for (i = 0; i < count; i++)
        {
            val->value[i] = ((ASN1uint32_t)dec->pos[0] << 24) |
                            ((ASN1uint32_t)dec->pos[1] << 16) |
                            ((ASN1uint32_t)dec->pos[2] << 8) |
                            (ASN1uint32_t)dec->pos[3];
            dec->pos += 4;
        }
    }
    return 1;
}

int WINAPI ASN1BERDecZeroChar32String(ASN1decoding_t dec, ASN1uint32_t tag, ASN1ztchar32string_t *val)
{
    ASN1uint32_t len = 0, count, i;
    ASN1char32_t *s;

    if (!dec || !val)
        return 0;
    *val = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if ((len & 3) || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    count = len / 4;
    s = ASN1DecAlloc(dec, (count + 1) * sizeof(ASN1char32_t));
    if (!s)
        return 0;
    for (i = 0; i < count; i++)
    {
        s[i] = ((ASN1uint32_t)dec->pos[0] << 24) |
               ((ASN1uint32_t)dec->pos[1] << 16) |
               ((ASN1uint32_t)dec->pos[2] << 8) |
               (ASN1uint32_t)dec->pos[3];
        dec->pos += 4;
    }
    s[count] = 0;
    *val = s;
    return 1;
}

int WINAPI ASN1BERDecMultibyteString(ASN1decoding_t dec, ASN1uint32_t tag, ASN1charstring_t *val)
{
    return ASN1BERDecCharString(dec, tag, val);
}

int WINAPI ASN1BERDecZeroMultibyteString(ASN1decoding_t dec, ASN1uint32_t tag, ASN1ztcharstring_t *val)
{
    return ASN1BERDecZeroCharString(dec, tag, val);
}

int WINAPI ASN1BERDecUTF8String(ASN1decoding_t dec, ASN1uint32_t tag, ASN1wstring_t *val)
{
    ASN1uint32_t len = 0;
    int wlen;

    if (!dec || !val)
        return 0;

    val->length = 0;
    val->value = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (!ASN1BERDecCheck(dec, len))
        return 0;

    if (!len)
        return 1;

    wlen = MultiByteToWideChar(CP_UTF8, 0, (const char *)dec->pos, (int)len, NULL, 0);
    if (wlen <= 0)
    {
        ASN1DecSetError(dec, ASN1_ERR_UTF8);
        return 0;
    }

    val->value = ASN1DecAlloc(dec, (wlen + 1) * sizeof(WCHAR));
    if (!val->value)
        return 0;

    MultiByteToWideChar(CP_UTF8, 0, (const char *)dec->pos, (int)len, val->value, wlen);
    val->value[wlen] = 0;
    val->length = (ASN1uint32_t)wlen;
    dec->pos += len;
    return 1;
}

int WINAPI ASN1BERDecEoid(ASN1decoding_t dec, ASN1uint32_t tag, ASN1encodedOID_t *val)
{
    ASN1uint32_t len = 0;

    if (!dec || !val)
        return 0;

    val->length = 0;
    val->value = NULL;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len > 0xffff || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    val->length = (ASN1uint16_t)len;
    if (len)
    {
        val->value = ASN1DecAlloc(dec, len);
        if (!val->value)
            return 0;
        memcpy(val->value, dec->pos, len);
        dec->pos += len;
    }
    return 1;
}

static int ber_dec_oid_components(ASN1decoding_t dec, ASN1uint32_t tag, ASN1uint32_t *comps, ASN1uint32_t max_comps, ASN1uint32_t *count_out)
{
    ASN1uint32_t len = 0, idx = 0, count = 0, first = 0;
    ASN1octet_t *buf;

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (!len || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    buf = dec->pos;
    dec->pos += len;

    while (idx < len)
    {
        ASN1octet_t b = buf[idx++];
        first = (first << 7) | (b & 0x7fu);
        if (!(b & 0x80u))
            break;
    }

    if (max_comps < 2)
    {
        ASN1DecSetError(dec, ASN1_ERR_OVERFLOW);
        return 0;
    }

    if (first < 40) { comps[0] = 0; comps[1] = first; }
    else if (first < 80) { comps[0] = 1; comps[1] = first - 40; }
    else { comps[0] = 2; comps[1] = first - 80; }
    count = 2;

    while (idx < len)
    {
        ASN1uint32_t sub = 0;
        while (idx < len)
        {
            ASN1octet_t b = buf[idx++];
            sub = (sub << 7) | (b & 0x7fu);
            if (!(b & 0x80u))
                break;
        }
        if (count >= max_comps)
        {
            ASN1DecSetError(dec, ASN1_ERR_OVERFLOW);
            return 0;
        }
        comps[count++] = sub;
    }

    *count_out = count;
    return 1;
}

int WINAPI ASN1BERDecObjectIdentifier(ASN1decoding_t dec, ASN1uint32_t tag, ASN1objectidentifier_t *val)
{
    ASN1uint32_t comps[64], count = 0, i;
    struct ASN1objectidentifier_s *nodes;

    if (!dec || !val)
        return 0;
    *val = NULL;

    if (!ber_dec_oid_components(dec, tag, comps, ARRAY_SIZE(comps), &count))
        return 0;

    nodes = ASN1DecAlloc(dec, count * sizeof(*nodes));
    if (!nodes)
        return 0;

    for (i = 0; i < count; i++)
    {
        nodes[i].value = comps[i];
        nodes[i].next = (i + 1 < count) ? &nodes[i + 1] : NULL;
    }
    *val = nodes;
    return 1;
}

int WINAPI ASN1BERDecObjectIdentifier2(ASN1decoding_t dec, ASN1uint32_t tag, ASN1objectidentifier2_t *val)
{
    ASN1uint32_t count = 0;

    if (!dec || !val)
        return 0;
    val->count = 0;

    if (!ber_dec_oid_components(dec, tag, val->value, ARRAY_SIZE(val->value), &count))
        return 0;

    val->count = (ASN1uint16_t)count;
    return 1;
}

static int ber_dec_opentype_common(ASN1decoding_t dec, ASN1open_t *val, BOOL alloc_copy)
{
    ASN1octet_t *start;
    ASN1uint32_t len;

    if (!dec || !val)
        return 0;

    val->length = 0;
    val->encoded = NULL;
    start = dec->pos;

    if (!ASN1BERDecSkip(dec))
        return 0;

    len = (ASN1uint32_t)(dec->pos - start);
    val->length = len;
    if (len)
    {
        if (alloc_copy)
        {
            val->encoded = ASN1DecAlloc(dec, len);
            if (!val->encoded)
                return 0;
            memcpy(val->encoded, start, len);
        }
        else
        {
            val->encoded = start;
        }
    }
    return 1;
}

int WINAPI ASN1BERDecOpenType(ASN1decoding_t dec, ASN1open_t *val)
{
    return ber_dec_opentype_common(dec, val, TRUE);
}

int WINAPI ASN1BERDecOpenType2(ASN1decoding_t dec, ASN1open_t *val)
{
    return ber_dec_opentype_common(dec, val, FALSE);
}

static int parse_2digits(const ASN1octet_t *p, int *out)
{
    if (p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9')
        return 0;
    *out = (p[0] - '0') * 10 + (p[1] - '0');
    return 1;
}

int WINAPI ASN1BERDecUTCTime(ASN1decoding_t dec, ASN1uint32_t tag, ASN1utctime_t *val)
{
    ASN1uint32_t len = 0, pos = 0;
    const ASN1octet_t *p;
    int v;

    if (!dec || !val)
        return 0;
    memset(val, 0, sizeof(*val));

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len < 11 || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    p = dec->pos;
    dec->pos += len;

    if (!parse_2digits(p + 0, &v)) goto bad; val->year = (ASN1uint8_t)v;
    if (!parse_2digits(p + 2, &v)) goto bad; val->month = (ASN1uint8_t)v;
    if (!parse_2digits(p + 4, &v)) goto bad; val->day = (ASN1uint8_t)v;
    if (!parse_2digits(p + 6, &v)) goto bad; val->hour = (ASN1uint8_t)v;
    if (!parse_2digits(p + 8, &v)) goto bad; val->minute = (ASN1uint8_t)v;
    pos = 10;

    if (pos + 2 <= len && p[pos] >= '0' && p[pos] <= '9')
    {
        if (!parse_2digits(p + pos, &v)) goto bad;
        val->second = (ASN1uint8_t)v;
        pos += 2;
    }

    if (pos < len && p[pos] == 'Z')
    {
        val->universal = 1;
        val->diff = 0;
    }
    else if (pos + 5 <= len && (p[pos] == '+' || p[pos] == '-'))
    {
        int hh = 0, mm = 0;
        if (!parse_2digits(p + pos + 1, &hh) || !parse_2digits(p + pos + 3, &mm))
            goto bad;
        val->universal = 0;
        val->diff = (ASN1int16_t)(hh * 60 + mm);
        if (p[pos] == '-')
            val->diff = -val->diff;
    }
    else
    {
        goto bad;
    }

    return 1;

bad:
    ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
    return 0;
}

int WINAPI ASN1BERDecGeneralizedTime(ASN1decoding_t dec, ASN1uint32_t tag, ASN1generalizedtime_t *val)
{
    ASN1uint32_t len = 0, pos = 0;
    const ASN1octet_t *p;
    int y1, y2, v;

    if (!dec || !val)
        return 0;
    memset(val, 0, sizeof(*val));

    if (!ASN1BERDecTag(dec, tag, NULL))
        return 0;
    if (!ASN1BERDecLength(dec, &len, NULL))
        return 0;
    if (len < 13 || !ASN1BERDecCheck(dec, len))
    {
        ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    p = dec->pos;
    dec->pos += len;

    if (!parse_2digits(p + 0, &y1) || !parse_2digits(p + 2, &y2)) goto bad;
    val->year = (ASN1uint16_t)(y1 * 100 + y2);
    if (!parse_2digits(p + 4, &v)) goto bad; val->month = (ASN1uint8_t)v;
    if (!parse_2digits(p + 6, &v)) goto bad; val->day = (ASN1uint8_t)v;
    if (!parse_2digits(p + 8, &v)) goto bad; val->hour = (ASN1uint8_t)v;
    if (!parse_2digits(p + 10, &v)) goto bad; val->minute = (ASN1uint8_t)v;
    pos = 12;

    if (pos + 2 <= len && p[pos] >= '0' && p[pos] <= '9')
    {
        if (!parse_2digits(p + pos, &v)) goto bad;
        val->second = (ASN1uint8_t)v;
        pos += 2;
    }

    if (pos < len && (p[pos] == '.' || p[pos] == ','))
    {
        int mult = 100, ms = 0;
        pos++;
        while (pos < len && p[pos] >= '0' && p[pos] <= '9')
        {
            if (mult > 0)
            {
                ms += (p[pos] - '0') * mult;
                mult /= 10;
            }
            pos++;
        }
        val->millisecond = (ASN1uint16_t)ms;
    }

    if (pos < len && p[pos] == 'Z')
    {
        val->universal = 1;
        val->diff = 0;
    }
    else if (pos + 5 <= len && (p[pos] == '+' || p[pos] == '-'))
    {
        int hh = 0, mm = 0;
        if (!parse_2digits(p + pos + 1, &hh) || !parse_2digits(p + pos + 3, &mm))
            goto bad;
        val->universal = 0;
        val->diff = (ASN1int16_t)(hh * 60 + mm);
        if (p[pos] == '-')
            val->diff = -val->diff;
    }
    else if (pos == len)
    {
        val->universal = 0;
        val->diff = 0;
    }
    else
    {
        goto bad;
    }

    return 1;

bad:
    ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
    return 0;
}
