/*
 * Legacy ASN.1 PER (Packed Encoding Rules) entry points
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

#include "msasn1_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msasn1);

/* PER was deprecated and removed from msasn1 on Vista+; implement basic bit-level
 * helpers and clean NYI error handling for legacy callers. */

int WINAPI ASN1PEREncAlignment(ASN1encoding_t enc)
{
    if (!enc) return 0;
    if (enc->bit)
    {
        if (!ASN1BEREncCheck(enc, 1)) return 0;
        enc->pos++;
        enc->bit = 0;
    }
    return 1;
}

int WINAPI ASN1PERDecAlignment(ASN1decoding_t dec)
{
    if (!dec) return 0;
    if (dec->bit)
    {
        if (!ASN1BERDecCheck(dec, 1)) return 0;
        dec->pos++;
        dec->bit = 0;
    }
    return 1;
}

int WINAPI ASN1PEREncFlush(ASN1encoding_t enc)
{
    if (!ASN1PEREncAlignment(enc)) return 0;
    return ASN1BEREncFlush(enc);
}

int WINAPI ASN1PERDecFlush(ASN1decoding_t dec)
{
    if (!ASN1PERDecAlignment(dec)) return 0;
    return ASN1BERDecFlush(dec);
}

int WINAPI ASN1PEREncBit(ASN1encoding_t enc, ASN1uint32_t bit)
{
    if (!enc || !ASN1BEREncCheck(enc, 1)) return 0;
    if (enc->bit == 0) *enc->pos = 0;
    if (bit) *enc->pos |= (ASN1octet_t)(0x80u >> enc->bit);
    enc->bit++;
    if (enc->bit == 8) { enc->pos++; enc->bit = 0; }
    return 1;
}

int WINAPI ASN1PERDecBit(ASN1decoding_t dec, ASN1uint32_t *bit)
{
    if (!dec || !bit || !ASN1BERDecCheck(dec, 1)) return 0;
    *bit = (*dec->pos & (0x80u >> dec->bit)) ? 1 : 0;
    dec->bit++;
    if (dec->bit == 8) { dec->pos++; dec->bit = 0; }
    return 1;
}

int WINAPI ASN1PEREncBits(ASN1encoding_t enc, ASN1uint32_t nbits, ASN1uint32_t val)
{
    ASN1uint32_t i;
    for (i = nbits; i > 0; i--)
    {
        if (!ASN1PEREncBit(enc, (val >> (i - 1)) & 1u))
            return 0;
    }
    return 1;
}

int WINAPI ASN1PERDecBits(ASN1decoding_t dec, ASN1uint32_t nbits, ASN1uint32_t *val)
{
    ASN1uint32_t i, out = 0, b = 0;
    if (!val) return 0;
    for (i = 0; i < nbits; i++)
    {
        if (!ASN1PERDecBit(dec, &b)) return 0;
        out = (out << 1) | b;
    }
    *val = out;
    return 1;
}

int WINAPI ASN1PEREncBoolean(ASN1encoding_t enc, ASN1bool_t val)
{
    return ASN1PEREncBit(enc, val ? 1 : 0);
}

int WINAPI ASN1PERDecBoolean(ASN1decoding_t dec, ASN1bool_t *val)
{
    ASN1uint32_t b = 0;
    if (!val || !ASN1PERDecBit(dec, &b)) return 0;
    *val = (ASN1bool_t)b;
    return 1;
}

int WINAPI ASN1PEREncZero(ASN1encoding_t enc, ASN1uint32_t nbits)
{
    ASN1uint32_t i;
    for (i = 0; i < nbits; i++)
        if (!ASN1PEREncBit(enc, 0)) return 0;
    return 1;
}

int WINAPI ASN1PERDecSkipBits(ASN1decoding_t dec, ASN1uint32_t nbits)
{
    ASN1uint32_t i, b = 0;
    for (i = 0; i < nbits; i++)
        if (!ASN1PERDecBit(dec, &b)) return 0;
    return 1;
}

int WINAPI ASN1PEREncRemoveZeroBits(ASN1uint32_t *nbits, ASN1octet_t *val)
{
    return ASN1BEREncRemoveZeroBits(nbits, val);
}

int WINAPI ASN1PEREncExtensionBitSet(ASN1encoding_t enc) { return ASN1PEREncBit(enc, 1); }
int WINAPI ASN1PEREncExtensionBitClear(ASN1encoding_t enc) { return ASN1PEREncBit(enc, 0); }

int WINAPI ASN1PEREncOctets(ASN1encoding_t enc, ASN1uint32_t len, ASN1octet_t *val)
{
    if (!ASN1PEREncAlignment(enc)) return 0;
    if (!ASN1BEREncCheck(enc, len)) return 0;
    if (len && val) memcpy(enc->pos, val, len);
    enc->pos += len;
    return 1;
}

void WINAPI ASN1PERFreeSeqOf(void *val, ASN1FreeFun_t freefn)
{
    if (val && freefn) freefn(val);
    asn1_free(val);
}

#define PER_ENC_STUB1(name) int WINAPI name(ASN1encoding_t enc) { FIXME("(%p) stub\n", enc); if (enc) ASN1EncSetError(enc, ASN1_ERR_NYI); return 0; }
#define PER_ENC_STUB2(name) int WINAPI name(ASN1encoding_t enc, void *a) { FIXME("(%p %p) stub\n", enc, a); if (enc) ASN1EncSetError(enc, ASN1_ERR_NYI); return 0; }
#define PER_ENC_STUB3(name) int WINAPI name(ASN1encoding_t enc, void *a, void *b) { FIXME("(%p %p %p) stub\n", enc, a, b); if (enc) ASN1EncSetError(enc, ASN1_ERR_NYI); return 0; }
#define PER_ENC_STUB4(name) int WINAPI name(ASN1encoding_t enc, void *a, void *b, void *c) { FIXME("(%p %p %p %p) stub\n", enc, a, b, c); if (enc) ASN1EncSetError(enc, ASN1_ERR_NYI); return 0; }
#define PER_DEC_STUB1(name) int WINAPI name(ASN1decoding_t dec) { FIXME("(%p) stub\n", dec); if (dec) ASN1DecSetError(dec, ASN1_ERR_NYI); return 0; }
#define PER_DEC_STUB2(name) int WINAPI name(ASN1decoding_t dec, void *a) { FIXME("(%p %p) stub\n", dec, a); if (dec) ASN1DecSetError(dec, ASN1_ERR_NYI); return 0; }
#define PER_DEC_STUB3(name) int WINAPI name(ASN1decoding_t dec, void *a, void *b) { FIXME("(%p %p %p) stub\n", dec, a, b); if (dec) ASN1DecSetError(dec, ASN1_ERR_NYI); return 0; }
#define PER_DEC_STUB4(name) int WINAPI name(ASN1decoding_t dec, void *a, void *b, void *c) { FIXME("(%p %p %p %p) stub\n", dec, a, b, c); if (dec) ASN1DecSetError(dec, ASN1_ERR_NYI); return 0; }

PER_DEC_STUB2(ASN1PERDecChar16String)
PER_DEC_STUB2(ASN1PERDecChar32String)
PER_DEC_STUB2(ASN1PERDecCharString)
PER_DEC_STUB3(ASN1PERDecCharStringNoAlloc)
PER_DEC_STUB3(ASN1PERDecComplexChoice)
PER_DEC_STUB2(ASN1PERDecDouble)
PER_DEC_STUB2(ASN1PERDecExtension)
PER_DEC_STUB3(ASN1PERDecFragmented)
PER_DEC_STUB3(ASN1PERDecFragmentedChar16String)
PER_DEC_STUB3(ASN1PERDecFragmentedChar32String)
PER_DEC_STUB3(ASN1PERDecFragmentedCharString)
PER_DEC_STUB3(ASN1PERDecFragmentedExtension)
PER_DEC_STUB2(ASN1PERDecFragmentedIntx)
PER_DEC_STUB2(ASN1PERDecFragmentedLength)
PER_DEC_STUB4(ASN1PERDecFragmentedTableChar16String)
PER_DEC_STUB4(ASN1PERDecFragmentedTableChar32String)
PER_DEC_STUB4(ASN1PERDecFragmentedTableCharString)
PER_DEC_STUB2(ASN1PERDecFragmentedUIntx)
PER_DEC_STUB2(ASN1PERDecFragmentedZeroChar16String)
PER_DEC_STUB2(ASN1PERDecFragmentedZeroChar32String)
PER_DEC_STUB2(ASN1PERDecFragmentedZeroCharString)
PER_DEC_STUB3(ASN1PERDecFragmentedZeroTableChar16String)
PER_DEC_STUB3(ASN1PERDecFragmentedZeroTableChar32String)
PER_DEC_STUB3(ASN1PERDecFragmentedZeroTableCharString)
PER_DEC_STUB2(ASN1PERDecGeneralizedTime)
PER_DEC_STUB2(ASN1PERDecInteger)
PER_DEC_STUB2(ASN1PERDecMultibyteString)
PER_DEC_STUB2(ASN1PERDecN16Val)
PER_DEC_STUB2(ASN1PERDecN32Val)
PER_DEC_STUB2(ASN1PERDecN8Val)
PER_DEC_STUB2(ASN1PERDecNormallySmallExtension)
PER_DEC_STUB2(ASN1PERDecObjectIdentifier)
PER_DEC_STUB2(ASN1PERDecObjectIdentifier2)
PER_DEC_STUB3(ASN1PERDecOctetString_FixedSize)
PER_DEC_STUB4(ASN1PERDecOctetString_FixedSizeEx)
PER_DEC_STUB2(ASN1PERDecOctetString_NoSize)
PER_DEC_STUB3(ASN1PERDecOctetString_VarSize)
PER_DEC_STUB4(ASN1PERDecOctetString_VarSizeEx)
PER_DEC_STUB2(ASN1PERDecS16Val)
PER_DEC_STUB2(ASN1PERDecS32Val)
PER_DEC_STUB2(ASN1PERDecS8Val)
PER_DEC_STUB2(ASN1PERDecSXVal)
PER_DEC_STUB3(ASN1PERDecSeqOf_NoSize)
PER_DEC_STUB4(ASN1PERDecSeqOf_VarSize)
PER_DEC_STUB3(ASN1PERDecSimpleChoice)
PER_DEC_STUB4(ASN1PERDecSimpleChoiceEx)
PER_DEC_STUB2(ASN1PERDecSkipFragmented)
PER_DEC_STUB1(ASN1PERDecSkipNormallySmall)
PER_DEC_STUB1(ASN1PERDecSkipNormallySmallExtension)
PER_DEC_STUB1(ASN1PERDecSkipNormallySmallExtensionFragmented)
PER_DEC_STUB3(ASN1PERDecTableChar16String)
PER_DEC_STUB3(ASN1PERDecTableChar32String)
PER_DEC_STUB3(ASN1PERDecTableCharString)
PER_DEC_STUB4(ASN1PERDecTableCharStringNoAlloc)
PER_DEC_STUB2(ASN1PERDecU16Val)
PER_DEC_STUB2(ASN1PERDecU32Val)
PER_DEC_STUB2(ASN1PERDecU8Val)
PER_DEC_STUB2(ASN1PERDecUTCTime)
PER_DEC_STUB2(ASN1PERDecUXVal)
PER_DEC_STUB2(ASN1PERDecUnsignedInteger)
PER_DEC_STUB2(ASN1PERDecUnsignedShort)
PER_DEC_STUB2(ASN1PERDecZeroChar16String)
PER_DEC_STUB2(ASN1PERDecZeroChar32String)
PER_DEC_STUB2(ASN1PERDecZeroCharString)
PER_DEC_STUB3(ASN1PERDecZeroCharStringNoAlloc)
PER_DEC_STUB3(ASN1PERDecZeroTableChar16String)
PER_DEC_STUB3(ASN1PERDecZeroTableChar32String)
PER_DEC_STUB3(ASN1PERDecZeroTableCharString)
PER_DEC_STUB4(ASN1PERDecZeroTableCharStringNoAlloc)

PER_ENC_STUB2(ASN1PEREncBitIntx)
PER_ENC_STUB3(ASN1PEREncBitVal)
PER_ENC_STUB3(ASN1PEREncChar16String)
PER_ENC_STUB3(ASN1PEREncChar32String)
PER_ENC_STUB3(ASN1PEREncCharString)
PER_ENC_STUB2(ASN1PEREncCheckExtensions)
PER_ENC_STUB3(ASN1PEREncComplexChoice)
PER_ENC_STUB2(ASN1PEREncDouble)
PER_ENC_STUB2(ASN1PEREncFlushFragmentedToParent)
PER_ENC_STUB3(ASN1PEREncFragmented)
PER_ENC_STUB3(ASN1PEREncFragmentedChar16String)
PER_ENC_STUB3(ASN1PEREncFragmentedChar32String)
PER_ENC_STUB3(ASN1PEREncFragmentedCharString)
PER_ENC_STUB2(ASN1PEREncFragmentedIntx)
PER_ENC_STUB2(ASN1PEREncFragmentedLength)
PER_ENC_STUB4(ASN1PEREncFragmentedTableChar16String)
PER_ENC_STUB4(ASN1PEREncFragmentedTableChar32String)
PER_ENC_STUB4(ASN1PEREncFragmentedTableCharString)
PER_ENC_STUB2(ASN1PEREncFragmentedUIntx)
PER_ENC_STUB2(ASN1PEREncGeneralizedTime)
PER_ENC_STUB2(ASN1PEREncInteger)
PER_ENC_STUB2(ASN1PEREncMultibyteString)
PER_ENC_STUB2(ASN1PEREncNormallySmall)
PER_ENC_STUB3(ASN1PEREncNormallySmallBits)
PER_ENC_STUB2(ASN1PEREncObjectIdentifier)
PER_ENC_STUB2(ASN1PEREncObjectIdentifier2)
PER_ENC_STUB3(ASN1PEREncOctetString_FixedSize)
PER_ENC_STUB4(ASN1PEREncOctetString_FixedSizeEx)
PER_ENC_STUB2(ASN1PEREncOctetString_NoSize)
PER_ENC_STUB4(ASN1PEREncOctetString_VarSize)
PER_ENC_STUB4(ASN1PEREncOctetString_VarSizeEx)
PER_ENC_STUB3(ASN1PEREncSeqOf_NoSize)
PER_ENC_STUB4(ASN1PEREncSeqOf_VarSize)
PER_ENC_STUB3(ASN1PEREncSimpleChoice)
PER_ENC_STUB4(ASN1PEREncSimpleChoiceEx)
PER_ENC_STUB4(ASN1PEREncTableChar16String)
PER_ENC_STUB4(ASN1PEREncTableChar32String)
PER_ENC_STUB4(ASN1PEREncTableCharString)
PER_ENC_STUB2(ASN1PEREncUTCTime)
PER_ENC_STUB2(ASN1PEREncUnsignedInteger)
PER_ENC_STUB2(ASN1PEREncUnsignedShort)
