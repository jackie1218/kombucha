/*
 * Clean-room ASN.1 primitive value comparison, memory, OID, integer & time helpers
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

int WINAPI ASN1BEREncRemoveZeroBits2(ASN1uint32_t *nbits, ASN1octet_t *val, ASN1uint32_t minbits)
{
    ASN1uint32_t n;

    if (!nbits)
        return 0;

    n = *nbits;
    if (!val || n <= minbits)
        return 1;

    while (n > minbits)
    {
        ASN1uint32_t idx = (n - 1) >> 3;
        ASN1octet_t mask = (ASN1octet_t)(0x80u >> ((n - 1) & 7));
        if (val[idx] & mask)
            break;
        n--;
    }

    *nbits = n;
    return 1;
}

int WINAPI ASN1BEREncRemoveZeroBits(ASN1uint32_t *nbits, ASN1octet_t *val)
{
    return ASN1BEREncRemoveZeroBits2(nbits, val, 0);
}

/* Windows ABI takes 3 arguments: (a, b, ignore_trailing_zeros) */
int WINAPI msasn1_bitstring_cmp(ASN1bitstring_t *a, ASN1bitstring_t *b, ASN1uint32_t ignore_zeros)
{
    ASN1uint32_t len_a, len_b, common, full_bytes, rem_bits, i;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    len_a = a->length;
    len_b = b->length;
    common = (len_a < len_b) ? len_a : len_b;

    if (ignore_zeros)
    {
        if (len_a > common)
            ASN1BEREncRemoveZeroBits2(&len_a, a->value, common);
        if (len_b > common)
            ASN1BEREncRemoveZeroBits2(&len_b, b->value, common);
    }

    common = (len_a < len_b) ? len_a : len_b;
    full_bytes = common >> 3;
    for (i = 0; i < full_bytes; i++)
    {
        if (a->value[i] != b->value[i])
            return (int)a->value[i] - (int)b->value[i];
    }

    rem_bits = common & 7;
    if (rem_bits)
    {
        ASN1octet_t mask = (ASN1octet_t)(0xffu << (8 - rem_bits));
        ASN1octet_t ba = a->value[full_bytes] & mask;
        ASN1octet_t bb = b->value[full_bytes] & mask;
        if (ba != bb)
            return (int)ba - (int)bb;
    }

    if (len_a < len_b) return -1;
    if (len_a > len_b) return 1;
    return 0;
}

void WINAPI ASN1bitstring_free(ASN1bitstring_t *val)
{
    if (val)
    {
        asn1_free(val->value);
        val->value = NULL;
        val->length = 0;
    }
}

int WINAPI ASN1octetstring_cmp(ASN1octetstring_t *a, ASN1octetstring_t *b)
{
    ASN1uint32_t minlen;
    int r;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    minlen = (a->length < b->length) ? a->length : b->length;
    if (minlen && a->value && b->value)
    {
        r = memcmp(a->value, b->value, minlen);
        if (r)
            return r;
    }

    if (a->length < b->length) return -1;
    if (a->length > b->length) return 1;
    return 0;
}

void WINAPI ASN1octetstring_free(ASN1octetstring_t *val)
{
    if (val)
    {
        asn1_free(val->value);
        val->value = NULL;
        val->length = 0;
    }
}

int WINAPI ASN1charstring_cmp(ASN1charstring_t *a, ASN1charstring_t *b)
{
    ASN1uint32_t minlen;
    int r;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    minlen = (a->length < b->length) ? a->length : b->length;
    if (minlen && a->value && b->value)
    {
        r = memcmp(a->value, b->value, minlen);
        if (r)
            return r;
    }

    if (a->length < b->length) return -1;
    if (a->length > b->length) return 1;
    return 0;
}

void WINAPI ASN1charstring_free(ASN1charstring_t *val)
{
    if (val)
    {
        asn1_free(val->value);
        val->value = NULL;
        val->length = 0;
    }
}

int WINAPI ASN1char16string_cmp(ASN1char16string_t *a, ASN1char16string_t *b)
{
    ASN1uint32_t i, minlen;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    minlen = (a->length < b->length) ? a->length : b->length;
    for (i = 0; i < minlen; i++)
    {
        if (a->value[i] != b->value[i])
            return (a->value[i] < b->value[i]) ? -1 : 1;
    }

    if (a->length < b->length) return -1;
    if (a->length > b->length) return 1;
    return 0;
}

void WINAPI ASN1char16string_free(ASN1char16string_t *val)
{
    if (val)
    {
        asn1_free(val->value);
        val->value = NULL;
        val->length = 0;
    }
}

int WINAPI ASN1char32string_cmp(ASN1char32string_t *a, ASN1char32string_t *b)
{
    ASN1uint32_t i, minlen;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    minlen = (a->length < b->length) ? a->length : b->length;
    for (i = 0; i < minlen; i++)
    {
        if (a->value[i] != b->value[i])
            return (a->value[i] < b->value[i]) ? -1 : 1;
    }

    if (a->length < b->length) return -1;
    if (a->length > b->length) return 1;
    return 0;
}

void WINAPI ASN1char32string_free(ASN1char32string_t *val)
{
    if (val)
    {
        asn1_free(val->value);
        val->value = NULL;
        val->length = 0;
    }
}

int WINAPI msasn1_ztcharstring_cmp(ASN1ztcharstring_t a, ASN1ztcharstring_t b)
{
    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);
    return strcmp(a, b);
}

void WINAPI msasn1_ztcharstring_free(ASN1ztcharstring_t val)
{
    asn1_free(val);
}

int WINAPI msasn1_ztchar16string_cmp(ASN1ztchar16string_t a, ASN1ztchar16string_t b)
{
    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);
    while (*a && *a == *b)
    {
        a++;
        b++;
    }
    return (*a == *b) ? 0 : ((*a < *b) ? -1 : 1);
}

void WINAPI msasn1_ztchar16string_free(ASN1ztchar16string_t val)
{
    asn1_free(val);
}

int WINAPI msasn1_ztchar32string_cmp(ASN1ztchar32string_t a, ASN1ztchar32string_t b)
{
    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);
    while (*a && *a == *b)
    {
        a++;
        b++;
    }
    return (*a == *b) ? 0 : ((*a < *b) ? -1 : 1);
}

void WINAPI msasn1_ztchar32string_free(ASN1ztchar32string_t val)
{
    asn1_free(val);
}

void WINAPI ASN1utf8string_free(ASN1wstring_t *val)
{
    if (val)
    {
        asn1_free(val->value);
        val->value = NULL;
        val->length = 0;
    }
}

int WINAPI ASN1open_cmp(ASN1open_t *a, ASN1open_t *b)
{
    ASN1uint32_t minlen;
    int r;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    minlen = (a->length < b->length) ? a->length : b->length;
    if (minlen && a->encoded && b->encoded)
    {
        r = memcmp(a->encoded, b->encoded, minlen);
        if (r)
            return r;
    }

    if (a->length < b->length) return -1;
    if (a->length > b->length) return 1;
    return 0;
}

void WINAPI ASN1open_free(ASN1open_t *val)
{
    if (val)
    {
        asn1_free(val->encoded);
        val->encoded = NULL;
        val->length = 0;
    }
}

int WINAPI ASN1objectidentifier_cmp(ASN1objectidentifier_t *a, ASN1objectidentifier_t *b)
{
    ASN1objectidentifier_t pa, pb;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    pa = *a;
    pb = *b;
    while (pa && pb)
    {
        if (pa->value != pb->value)
            return (pa->value < pb->value) ? -1 : 1;
        pa = pa->next;
        pb = pb->next;
    }
    if (pa) return 1;
    if (pb) return -1;
    return 0;
}

void WINAPI ASN1objectidentifier_free(ASN1objectidentifier_t *val)
{
    if (val && *val)
    {
        asn1_free(*val);
        *val = NULL;
    }
}

int WINAPI ASN1objectidentifier2_cmp(ASN1objectidentifier2_t *a, ASN1objectidentifier2_t *b)
{
    ASN1uint16_t i, mincnt;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    mincnt = (a->count < b->count) ? a->count : b->count;
    for (i = 0; i < mincnt; i++)
    {
        if (a->value[i] != b->value[i])
            return (a->value[i] < b->value[i]) ? -1 : 1;
    }

    if (a->count < b->count) return -1;
    if (a->count > b->count) return 1;
    return 0;
}

/* Arbitrary-precision signed big-endian two's-complement integer (ASN1intx_t) */
static int intx_is_neg(const ASN1intx_t *v)
{
    return v && v->length && v->value && (v->value[0] & 0x80);
}

static ASN1octet_t intx_byte_at(const ASN1intx_t *v, ASN1uint32_t from_lsb)
{
    if (!v || !v->length || !v->value || from_lsb >= v->length)
        return intx_is_neg(v) ? 0xff : 0x00;
    return v->value[v->length - 1 - from_lsb];
}

int WINAPI ASN1intx_cmp(ASN1intx_t *a, ASN1intx_t *b)
{
    int neg_a, neg_b;
    ASN1uint32_t maxlen, i;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    neg_a = intx_is_neg(a);
    neg_b = intx_is_neg(b);
    if (neg_a != neg_b)
        return neg_a ? -1 : 1;

    maxlen = (a->length > b->length) ? a->length : b->length;
    for (i = maxlen; i > 0; i--)
    {
        ASN1octet_t ba = intx_byte_at(a, i - 1);
        ASN1octet_t bb = intx_byte_at(b, i - 1);
        if (ba != bb)
            return (ba < bb) ? -1 : 1;
    }
    return 0;
}

void WINAPI ASN1intx_free(ASN1intx_t *val)
{
    if (val)
    {
        asn1_free(val->value);
        val->value = NULL;
        val->length = 0;
    }
}

void WINAPI ASN1intx_setuint32(ASN1intx_t *dst, ASN1uint32_t val)
{
    ASN1octet_t tmp[5];
    ASN1uint32_t len = 0;

    if (!dst)
        return;

    if (val < 0x80)
    {
        tmp[0] = (ASN1octet_t)val;
        len = 1;
    }
    else if (val < 0x8000)
    {
        tmp[0] = (ASN1octet_t)(val >> 8);
        tmp[1] = (ASN1octet_t)val;
        len = 2;
    }
    else if (val < 0x800000)
    {
        tmp[0] = (ASN1octet_t)(val >> 16);
        tmp[1] = (ASN1octet_t)(val >> 8);
        tmp[2] = (ASN1octet_t)val;
        len = 3;
    }
    else if (val < 0x80000000u)
    {
        tmp[0] = (ASN1octet_t)(val >> 24);
        tmp[1] = (ASN1octet_t)(val >> 16);
        tmp[2] = (ASN1octet_t)(val >> 8);
        tmp[3] = (ASN1octet_t)val;
        len = 4;
    }
    else
    {
        tmp[0] = 0;
        tmp[1] = (ASN1octet_t)(val >> 24);
        tmp[2] = (ASN1octet_t)(val >> 16);
        tmp[3] = (ASN1octet_t)(val >> 8);
        tmp[4] = (ASN1octet_t)val;
        len = 5;
    }

    dst->value = asn1_alloc(len);
    if (dst->value)
    {
        memcpy(dst->value, tmp, len);
        dst->length = len;
    }
    else
    {
        dst->length = 0;
    }
}

ASN1uint32_t WINAPI ASN1uint32_uoctets(ASN1uint32_t val)
{
    if (val <= 0xff) return 1;
    if (val <= 0xffff) return 2;
    if (val <= 0xffffff) return 3;
    return 4;
}

ASN1uint32_t WINAPI ASN1intx_uoctets(ASN1intx_t *val)
{
    ASN1uint32_t off = 0;

    if (!val || !val->length || !val->value)
        return 1;

    while (off + 1 < val->length && val->value[off] == 0)
        off++;
    return val->length - off;
}

ASN1int32_t WINAPI ASN1intx2int32(ASN1intx_t *val)
{
    ASN1uint32_t res, i;

    if (!val || !val->length || !val->value)
        return 0;

    res = intx_is_neg(val) ? ~0u : 0u;
    for (i = 0; i < val->length; i++)
        res = (res << 8) | val->value[i];
    return (ASN1int32_t)res;
}

ASN1uint32_t WINAPI ASN1intx2uint32(ASN1intx_t *val)
{
    ASN1uint32_t res = 0, i;

    if (!val || !val->length || !val->value)
        return 0;

    for (i = 0; i < val->length; i++)
        res = (res << 8) | val->value[i];
    return res;
}

int WINAPI ASN1intxisuint32(ASN1intx_t *val)
{
    ASN1uint32_t off = 0;

    if (!val || !val->length || !val->value)
        return 1;
    if (intx_is_neg(val))
        return 0;

    while (off < val->length && val->value[off] == 0)
        off++;
    return (val->length - off) <= 4;
}

static void intx_addsub(ASN1intx_t *dst, const ASN1intx_t *a, const ASN1intx_t *b, int is_sub)
{
    ASN1uint32_t maxlen, outlen, i, start;
    ASN1octet_t *buf;
    ASN1uint32_t carry = is_sub ? 1u : 0u;

    if (!dst || !a || !b)
        return;

    maxlen = (a->length > b->length) ? a->length : b->length;
    outlen = maxlen + 1;
    buf = asn1_alloc(outlen);
    if (!buf)
    {
        dst->value = NULL;
        dst->length = 0;
        return;
    }

    for (i = 0; i < outlen; i++)
    {
        ASN1uint32_t ba = intx_byte_at(a, i);
        ASN1uint32_t bb = intx_byte_at(b, i);
        ASN1uint32_t sum;
        if (is_sub)
            bb ^= 0xffu;
        sum = ba + bb + carry;
        buf[outlen - 1 - i] = (ASN1octet_t)(sum & 0xffu);
        carry = sum >> 8;
    }

    /* Strip redundant sign-extension bytes */
    start = 0;
    while (start + 1 < outlen)
    {
        if (buf[start] == 0x00 && !(buf[start + 1] & 0x80))
            start++;
        else if (buf[start] == 0xff && (buf[start + 1] & 0x80))
            start++;
        else
            break;
    }

    if (start > 0)
    {
        memmove(buf, buf + start, outlen - start);
        outlen -= start;
    }

    dst->value = buf;
    dst->length = outlen;
}

void WINAPI ASN1intx_add(ASN1intx_t *dst, ASN1intx_t *a, ASN1intx_t *b)
{
    intx_addsub(dst, a, b, 0);
}

void WINAPI ASN1intx_sub(ASN1intx_t *dst, ASN1intx_t *a, ASN1intx_t *b)
{
    intx_addsub(dst, a, b, 1);
}

static int compare_fields(int a, int b)
{
    return (a < b) ? -1 : ((a > b) ? 1 : 0);
}

int WINAPI ASN1utctime_cmp(ASN1utctime_t *a, ASN1utctime_t *b)
{
    int r, ya, yb;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    ya = (a->year >= 50) ? (1900 + a->year) : (2000 + a->year);
    yb = (b->year >= 50) ? (1900 + b->year) : (2000 + b->year);
    if ((r = compare_fields(ya, yb))) return r;
    if ((r = compare_fields(a->month, b->month))) return r;
    if ((r = compare_fields(a->day, b->day))) return r;
    if ((r = compare_fields(a->hour, b->hour))) return r;
    if ((r = compare_fields(a->minute, b->minute))) return r;
    if ((r = compare_fields(a->second, b->second))) return r;
    return compare_fields(a->universal ? 0 : a->diff, b->universal ? 0 : b->diff);
}

int WINAPI ASN1generalizedtime_cmp(ASN1generalizedtime_t *a, ASN1generalizedtime_t *b)
{
    int r;

    if (!a || !b)
        return (a == b) ? 0 : (a ? 1 : -1);

    if ((r = compare_fields(a->year, b->year))) return r;
    if ((r = compare_fields(a->month, b->month))) return r;
    if ((r = compare_fields(a->day, b->day))) return r;
    if ((r = compare_fields(a->hour, b->hour))) return r;
    if ((r = compare_fields(a->minute, b->minute))) return r;
    if ((r = compare_fields(a->second, b->second))) return r;
    if ((r = compare_fields(a->millisecond, b->millisecond))) return r;
    return compare_fields(a->universal ? 0 : a->diff, b->universal ? 0 : b->diff);
}

/* Dotted OID string <-> encoded OID (BER OID content bytes) */
static int encode_oid_subid(ASN1uint32_t subid, ASN1octet_t *out, ASN1uint32_t *pos, ASN1uint32_t cap)
{
    ASN1octet_t tmp[5];
    int n = 0;

    tmp[n++] = (ASN1octet_t)(subid & 0x7fu);
    subid >>= 7;
    while (subid)
    {
        tmp[n++] = (ASN1octet_t)((subid & 0x7fu) | 0x80u);
        subid >>= 7;
    }

    if (*pos + n > cap)
        return 0;

    while (n > 0)
        out[(*pos)++] = tmp[--n];
    return 1;
}

int WINAPI ASN1BERDotVal2Eoid(ASN1encoding_t enc, const char *dotval, ASN1encodedOID_t *eoid)
{
    const char *p;
    ASN1uint32_t comps[64];
    ASN1uint32_t count = 0, i, pos = 0, cap;
    ASN1octet_t *buf;

    TRACE("(%p %s %p)\n", enc, debugstr_a(dotval), eoid);

    if (!dotval || !eoid)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_BADARGS);
        return 0;
    }

    eoid->length = 0;
    eoid->value = NULL;

    p = dotval;
    while (*p)
    {
        ASN1uint32_t val = 0;
        if (*p < '0' || *p > '9')
            goto bad;
        while (*p >= '0' && *p <= '9')
        {
            if (val > (0xffffffffu - (ASN1uint32_t)(*p - '0')) / 10u)
                goto bad;
            val = val * 10u + (ASN1uint32_t)(*p - '0');
            p++;
        }
        if (count >= ARRAY_SIZE(comps))
            goto bad;
        comps[count++] = val;
        if (*p == '.')
        {
            p++;
            if (!*p) goto bad;
        }
        else if (*p != '\0')
            goto bad;
    }

    if (count < 2 || comps[0] > 2 || (comps[0] < 2 && comps[1] >= 40))
        goto bad;

    cap = count * 5;
    buf = asn1_alloc(cap);
    if (!buf)
    {
        if (enc) ASN1EncSetError(enc, ASN1_ERR_MEMORY);
        return 0;
    }

    if (!encode_oid_subid(comps[0] * 40u + comps[1], buf, &pos, cap))
    {
        asn1_free(buf);
        goto bad;
    }
    for (i = 2; i < count; i++)
    {
        if (!encode_oid_subid(comps[i], buf, &pos, cap))
        {
            asn1_free(buf);
            goto bad;
        }
    }

    eoid->length = (ASN1uint16_t)pos;
    eoid->value = buf;
    return 1;

bad:
    if (enc) ASN1EncSetError(enc, ASN1_ERR_CORRUPT);
    return 0;
}

int WINAPI ASN1BEREoid2DotVal(ASN1decoding_t dec, ASN1encodedOID_t *eoid, char **dotval)
{
    char tmp[512];
    int off = 0;
    ASN1uint16_t idx = 0;
    ASN1uint32_t first, c0, c1;
    char *out;

    TRACE("(%p %p %p)\n", dec, eoid, dotval);

    if (!eoid || !dotval)
    {
        if (dec) ASN1DecSetError(dec, ASN1_ERR_BADARGS);
        return 0;
    }

    *dotval = NULL;
    if (!eoid->length || !eoid->value)
    {
        if (dec) ASN1DecSetError(dec, ASN1_ERR_CORRUPT);
        return 0;
    }

    /* Decode first subidentifier */
    first = 0;
    while (idx < eoid->length)
    {
        ASN1octet_t b = eoid->value[idx++];
        first = (first << 7) | (b & 0x7fu);
        if (!(b & 0x80u))
            break;
    }

    if (first < 40) { c0 = 0; c1 = first; }
    else if (first < 80) { c0 = 1; c1 = first - 40; }
    else { c0 = 2; c1 = first - 80; }

    off = snprintf(tmp, sizeof(tmp), "%lu.%lu", (unsigned long)c0, (unsigned long)c1);
    if (off < 0 || off >= (int)sizeof(tmp))
        return 0;

    while (idx < eoid->length)
    {
        ASN1uint32_t sub = 0;
        int n;
        while (idx < eoid->length)
        {
            ASN1octet_t b = eoid->value[idx++];
            sub = (sub << 7) | (b & 0x7fu);
            if (!(b & 0x80u))
                break;
        }
        n = snprintf(tmp + off, sizeof(tmp) - off, ".%lu", (unsigned long)sub);
        if (n < 0 || off + n >= (int)sizeof(tmp))
            return 0;
        off += n;
    }

    out = dec ? ASN1DecAlloc(dec, off + 1) : asn1_alloc(off + 1);
    if (!out)
        return 0;
    memcpy(out, tmp, off + 1);
    *dotval = out;
    return 1;
}

void WINAPI ASN1BEREoid_free(ASN1encodedOID_t *eoid)
{
    if (eoid)
    {
        asn1_free(eoid->value);
        eoid->value = NULL;
        eoid->length = 0;
    }
}
