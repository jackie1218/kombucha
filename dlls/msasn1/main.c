/*
 * Copyright 2014 Austin English
 * Copyright 2020 Vijay Kiran Kamuju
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

#define ASN1_IMPL_MAGIC 0x41534e31

ASN1module_t WINAPI ASN1_CreateModule(ASN1uint32_t ver, ASN1encodingrule_e rule, ASN1uint32_t flags,
                                      ASN1uint32_t pdu, const ASN1GenericFun_t encoder[],
                                      const ASN1GenericFun_t decoder[], const ASN1FreeFun_t freemem[],
                                      const ASN1uint32_t size[], ASN1magic_t magic)
{
    ASN1module_t module = NULL;

    TRACE("(%08lx %08x %08lx %lu %p %p %p %p %lu)\n", ver, rule, flags, pdu, encoder, decoder, freemem, size, magic);

    if (!encoder || !decoder || !freemem || !size)
        return NULL;

    module = asn1_alloc(sizeof(*module));
    if (module)
    {
        module->nModuleName = magic;
        module->eRule = rule;
        module->dwFlags = flags;
        module->cPDUs = pdu;
        module->apfnFreeMemory = freemem;
        module->acbStructSize = size;

        if (rule & ASN1_PER_RULE)
        {
            module->PER.apfnEncoder = (const ASN1PerEncFun_t *)encoder;
            module->PER.apfnDecoder = (const ASN1PerDecFun_t *)decoder;
        }
        else if (rule & ASN1_BER_RULE)
        {
            module->BER.apfnEncoder = (const ASN1BerEncFun_t *)encoder;
            module->BER.apfnDecoder = (const ASN1BerDecFun_t *)decoder;
        }
        else
        {
            module->PER.apfnEncoder = NULL;
            module->PER.apfnDecoder = NULL;
        }
    }

    return module;
}

void WINAPI ASN1_CloseModule(ASN1module_t module)
{
    TRACE("(%p)\n", module);

    asn1_free(module);
}

ASN1error_e WINAPI ASN1_CreateEncoder(ASN1module_t module, ASN1encoding_t *encoder, ASN1octet_t *buf,
                                      ASN1uint32_t bufsize, ASN1encoding_t parent)
{
    struct asn1_encoding_impl *impl;
    ASN1encoding_t enc;

    TRACE("(%p %p %p %lu %p)\n", module, encoder, buf, bufsize, parent);

    if (!module || !encoder)
        return ASN1_ERR_BADARGS;

    impl = asn1_alloc(sizeof(*impl));
    if (!impl)
        return ASN1_ERR_MEMORY;

    enc = &impl->pub;
    impl->magic_ext = ASN1_IMPL_MAGIC;
    impl->parent = (struct asn1_encoding_impl *)parent;
    impl->child = NULL;
    impl->owns_buf = FALSE;

    enc->magic = ASN1_MAGIC_ENCODER;
    enc->version = 0;
    enc->module = module;
    enc->buf = NULL;
    enc->size = 0;
    enc->len = 0;
    enc->err = ASN1_SUCCESS;
    enc->bit = 0;
    enc->pos = NULL;
    enc->cbExtraHeader = 0;
    enc->eRule = module->eRule;
    enc->dwFlags = module->dwFlags;

    if (parent)
    {
        struct asn1_encoding_impl *pimpl = (struct asn1_encoding_impl *)parent;
        if (pimpl->magic_ext == ASN1_IMPL_MAGIC)
            pimpl->child = impl;
        enc->eRule = parent->eRule;
        enc->dwFlags = parent->dwFlags;
    }

    if (buf && bufsize)
    {
        enc->buf = buf;
        enc->pos = buf;
        enc->size = bufsize;
        enc->dwFlags |= ASN1ENCODE_SETBUFFER;
    }

    *encoder = enc;
    return ASN1_SUCCESS;
}

void WINAPI ASN1_CloseEncoder(ASN1encoding_t encoder)
{
    struct asn1_encoding_impl *impl = (struct asn1_encoding_impl *)encoder;

    TRACE("(%p)\n", encoder);

    if (!impl)
        return;

    if (impl->magic_ext == ASN1_IMPL_MAGIC)
    {
        if (impl->child)
        {
            ASN1_CloseEncoder(&impl->child->pub);
            impl->child = NULL;
        }
        if (impl->parent && impl->parent->magic_ext == ASN1_IMPL_MAGIC && impl->parent->child == impl)
            impl->parent->child = NULL;
        if (impl->owns_buf && impl->pub.buf)
            asn1_free(impl->pub.buf);
    }

    asn1_free(impl);
}

void WINAPI ASN1_CloseEncoder2(ASN1encoding_t encoder)
{
    struct asn1_encoding_impl *impl = (struct asn1_encoding_impl *)encoder;

    TRACE("(%p)\n", encoder);

    if (!impl)
        return;

    if (impl->magic_ext == ASN1_IMPL_MAGIC)
    {
        /* CloseEncoder2 releases the encoder without freeing the caller's output buffer */
        impl->owns_buf = FALSE;
        if (impl->child)
        {
            ASN1_CloseEncoder(&impl->child->pub);
            impl->child = NULL;
        }
        if (impl->parent && impl->parent->magic_ext == ASN1_IMPL_MAGIC && impl->parent->child == impl)
            impl->parent->child = NULL;
    }

    asn1_free(impl);
}

ASN1error_e WINAPI ASN1_CreateDecoderEx(ASN1module_t module, ASN1decoding_t *decoder, ASN1octet_t *buf,
                                        ASN1uint32_t bufsize, ASN1decoding_t parent, ASN1uint32_t flags)
{
    struct asn1_decoding_impl *impl;
    ASN1decoding_t dec;

    TRACE("(%p %p %p %lu %p %08lx)\n", module, decoder, buf, bufsize, parent, flags);

    if (!module || !decoder)
        return ASN1_ERR_BADARGS;

    impl = asn1_alloc(sizeof(*impl));
    if (!impl)
        return ASN1_ERR_MEMORY;

    dec = &impl->pub;
    impl->magic_ext = ASN1_IMPL_MAGIC;
    impl->parent = (struct asn1_decoding_impl *)parent;
    impl->child = NULL;
    impl->owns_buf = FALSE;

    dec->magic = ASN1_MAGIC_DECODER;
    dec->version = 0;
    dec->module = module;
    dec->buf = NULL;
    dec->size = bufsize;
    dec->len = 0;
    dec->err = ASN1_SUCCESS;
    dec->bit = 0;
    dec->pos = NULL;
    dec->eRule = module->eRule;
    dec->dwFlags = module->dwFlags | flags;

    if (parent)
    {
        struct asn1_decoding_impl *pimpl = (struct asn1_decoding_impl *)parent;
        if (pimpl->magic_ext == ASN1_IMPL_MAGIC)
            pimpl->child = impl;
        dec->eRule = parent->eRule;
        dec->dwFlags = parent->dwFlags | flags;
    }

    if (buf)
    {
        dec->buf = buf;
        dec->pos = buf;
        dec->dwFlags |= ASN1DECODE_SETBUFFER;
    }

    *decoder = dec;
    return ASN1_SUCCESS;
}

ASN1error_e WINAPI ASN1_CreateDecoder(ASN1module_t module, ASN1decoding_t *decoder, ASN1octet_t *buf,
                                      ASN1uint32_t bufsize, ASN1decoding_t parent)
{
    TRACE("(%p %p %p %lu %p)\n", module, decoder, buf, bufsize, parent);
    return ASN1_CreateDecoderEx(module, decoder, buf, bufsize, parent, 0);
}

void WINAPI ASN1_CloseDecoder(ASN1decoding_t decoder)
{
    struct asn1_decoding_impl *impl = (struct asn1_decoding_impl *)decoder;

    TRACE("(%p)\n", decoder);

    if (!impl)
        return;

    if (impl->magic_ext == ASN1_IMPL_MAGIC)
    {
        if (impl->child)
        {
            ASN1_CloseDecoder(&impl->child->pub);
            impl->child = NULL;
        }
        if (impl->parent && impl->parent->magic_ext == ASN1_IMPL_MAGIC && impl->parent->child == impl)
            impl->parent->child = NULL;
        if (impl->owns_buf && impl->pub.buf)
            asn1_free(impl->pub.buf);
    }

    asn1_free(impl);
}

ASN1error_e WINAPI ASN1_Encode(ASN1encoding_t encoder, void *indata, ASN1uint32_t pdunum,
                               ASN1uint32_t flags, ASN1octet_t *buf, ASN1uint32_t bufsize)
{
    struct asn1_encoding_impl *impl = (struct asn1_encoding_impl *)encoder;
    ASN1module_t mod;
    int ok = 0;

    TRACE("(%p %p %lu %08lx %p %lu)\n", encoder, indata, pdunum, flags, buf, bufsize);

    if (!encoder || !indata || !encoder->module)
        return ASN1_ERR_BADARGS;

    mod = encoder->module;
    if (pdunum >= mod->cPDUs)
        return ASN1EncSetError(encoder, ASN1_ERR_BADPDU);

    encoder->err = ASN1_SUCCESS;
    encoder->bit = 0;

    if (flags & ASN1ENCODE_SETBUFFER)
    {
        if (!buf || !bufsize)
            return ASN1EncSetError(encoder, ASN1_ERR_BADARGS);
        if (impl->magic_ext == ASN1_IMPL_MAGIC && impl->owns_buf && encoder->buf)
        {
            asn1_free(encoder->buf);
            impl->owns_buf = FALSE;
        }
        encoder->buf = buf;
        encoder->pos = buf;
        encoder->size = bufsize;
        encoder->len = 0;
        encoder->dwFlags |= ASN1ENCODE_SETBUFFER;
        encoder->dwFlags &= ~ASN1ENCODE_ALLOCATEBUFFER;
    }
    else if (flags & ASN1ENCODE_ALLOCATEBUFFER)
    {
        if (impl->magic_ext == ASN1_IMPL_MAGIC)
            impl->owns_buf = FALSE;
        encoder->buf = NULL;
        encoder->pos = NULL;
        encoder->size = 0;
        encoder->len = 0;
        encoder->dwFlags |= ASN1ENCODE_ALLOCATEBUFFER;
        encoder->dwFlags &= ~ASN1ENCODE_SETBUFFER;
    }
    else if (flags & ASN1ENCODE_REUSEBUFFER)
    {
        encoder->pos = encoder->buf;
        encoder->len = 0;
    }
    else if (!(flags & ASN1ENCODE_APPEND))
    {
        encoder->pos = encoder->buf;
        encoder->len = 0;
    }

    if (encoder->eRule & ASN1_BER_RULE)
    {
        ASN1BerEncFun_t fn = mod->BER.apfnEncoder ? mod->BER.apfnEncoder[pdunum] : NULL;
        if (!fn)
            return ASN1EncSetError(encoder, ASN1_ERR_BADPDU);
        ok = fn(encoder, 0, indata);
        if (ok)
            ok = ASN1BEREncFlush(encoder);
    }
    else if (encoder->eRule & ASN1_PER_RULE)
    {
        ASN1PerEncFun_t fn = mod->PER.apfnEncoder ? mod->PER.apfnEncoder[pdunum] : NULL;
        if (!fn)
            return ASN1EncSetError(encoder, ASN1_ERR_BADPDU);
        ok = fn(encoder, indata);
    }
    else
    {
        return ASN1EncSetError(encoder, ASN1_ERR_RULE);
    }

    if (!ok)
    {
        if (encoder->err == ASN1_SUCCESS)
            encoder->err = ASN1_ERR_INTERNAL;
        return encoder->err;
    }

    return encoder->err;
}

ASN1error_e WINAPI ASN1_Decode(ASN1decoding_t decoder, void **outdata, ASN1uint32_t pdunum,
                               ASN1uint32_t flags, ASN1octet_t *buf, ASN1uint32_t bufsize)
{
    ASN1module_t mod;
    void *val = NULL;
    ASN1uint32_t struct_size;
    int ok = 0;

    TRACE("(%p %p %lu %08lx %p %lu)\n", decoder, outdata, pdunum, flags, buf, bufsize);

    if (!decoder || !outdata)
        return ASN1_ERR_BADARGS;

    *outdata = NULL;
    decoder->err = ASN1_SUCCESS;
    decoder->bit = 0;

    if (flags & ASN1DECODE_SETBUFFER)
    {
        if (!buf || !bufsize)
            return ASN1DecSetError(decoder, ASN1_ERR_BADARGS);
        decoder->buf = buf;
        decoder->pos = buf;
        decoder->size = bufsize;
        decoder->len = 0;
    }
    else if (flags & ASN1DECODE_REWINDBUFFER)
    {
        decoder->pos = decoder->buf;
        decoder->len = 0;
    }
    else if (buf && bufsize)
    {
        decoder->buf = buf;
        decoder->pos = buf;
        decoder->size = bufsize;
        decoder->len = 0;
    }

    if (!decoder->buf || !decoder->size)
        return ASN1DecSetError(decoder, ASN1_ERR_BADARGS);

    mod = decoder->module;
    if (!mod || pdunum >= mod->cPDUs)
        return ASN1DecSetError(decoder, ASN1_ERR_BADPDU);

    struct_size = mod->acbStructSize ? mod->acbStructSize[pdunum] : 0;
    if (!struct_size)
        return ASN1DecSetError(decoder, ASN1_ERR_BADPDU);

    val = ASN1DecAlloc(decoder, struct_size);
    if (!val)
        return ASN1DecSetError(decoder, ASN1_ERR_MEMORY);

    if (decoder->eRule & ASN1_BER_RULE)
    {
        ASN1BerDecFun_t fn = mod->BER.apfnDecoder ? mod->BER.apfnDecoder[pdunum] : NULL;
        if (!fn)
        {
            ASN1Free(val);
            return ASN1DecSetError(decoder, ASN1_ERR_BADPDU);
        }
        ok = fn(decoder, 0, val);
        if (ok)
            ASN1BERDecFlush(decoder);
    }
    else if (decoder->eRule & ASN1_PER_RULE)
    {
        ASN1PerDecFun_t fn = mod->PER.apfnDecoder ? mod->PER.apfnDecoder[pdunum] : NULL;
        if (!fn)
        {
            ASN1Free(val);
            return ASN1DecSetError(decoder, ASN1_ERR_BADPDU);
        }
        ok = fn(decoder, val);
    }
    else
    {
        ASN1Free(val);
        return ASN1DecSetError(decoder, ASN1_ERR_RULE);
    }

    if (!ok)
    {
        ASN1_FreeDecoded(decoder, val, pdunum);
        if (decoder->err == ASN1_SUCCESS)
            decoder->err = ASN1_ERR_CORRUPT;
        return decoder->err;
    }

    *outdata = val;
    return decoder->err;
}

void WINAPI ASN1_FreeEncoded(ASN1encoding_t encoder, void *val)
{
    struct asn1_encoding_impl *impl = (struct asn1_encoding_impl *)encoder;

    TRACE("(%p %p)\n", encoder, val);

    if (!val)
        return;

    if (encoder && encoder->buf == val)
    {
        encoder->buf = NULL;
        encoder->pos = NULL;
        encoder->size = 0;
        encoder->len = 0;
        if (impl->magic_ext == ASN1_IMPL_MAGIC)
            impl->owns_buf = FALSE;
    }

    asn1_free(val);
}

void WINAPI ASN1_FreeDecoded(ASN1decoding_t decoder, void *val, ASN1uint32_t pdunum)
{
    struct asn1_decoding_impl *impl = (struct asn1_decoding_impl *)decoder;

    TRACE("(%p %p %lu)\n", decoder, val, pdunum);

    if (!val)
        return;

    if (decoder && decoder->module && pdunum != ASN1DECFREE_NON_PDU_ID && pdunum < decoder->module->cPDUs)
    {
        if (decoder->module->apfnFreeMemory && decoder->module->apfnFreeMemory[pdunum])
            decoder->module->apfnFreeMemory[pdunum](val);
    }

    /* Do not individually free if it came from a caller-provided decoded buffer */
    if (impl && impl->magic_ext == ASN1_IMPL_MAGIC && impl->decoded_buf &&
        (ASN1octet_t *)val >= impl->decoded_buf &&
        (ASN1octet_t *)val < impl->decoded_buf + impl->decoded_buf_size)
    {
        return;
    }

    asn1_free(val);
}

ASN1error_e WINAPI ASN1_GetEncoderOption(ASN1encoding_t encoder, ASN1optionparam_t *opt)
{
    TRACE("(%p %p)\n", encoder, opt);

    if (!encoder || !opt)
        return ASN1_ERR_BADARGS;

    switch (opt->eOption)
    {
    case ASN1OPT_GET_RULE:
        opt->eRule = encoder->eRule;
        return ASN1_SUCCESS;
    default:
        return ASN1_ERR_BADARGS;
    }
}

ASN1error_e WINAPI ASN1_SetEncoderOption(ASN1encoding_t encoder, ASN1optionparam_t *opt)
{
    TRACE("(%p %p)\n", encoder, opt);

    if (!encoder || !opt)
        return ASN1_ERR_BADARGS;

    switch (opt->eOption)
    {
    case ASN1OPT_CHANGE_RULE:
        encoder->eRule = opt->eRule;
        return ASN1_SUCCESS;
    case ASN1OPT_NOT_REUSE_BUFFER:
        encoder->dwFlags &= ~ASN1ENCODE_REUSEBUFFER;
        return ASN1_SUCCESS;
    case ASN1OPT_REWIND_BUFFER:
        encoder->pos = encoder->buf;
        encoder->len = 0;
        encoder->bit = 0;
        return ASN1_SUCCESS;
    default:
        return ASN1_ERR_BADARGS;
    }
}

ASN1error_e WINAPI ASN1_GetDecoderOption(ASN1decoding_t decoder, ASN1optionparam_t *opt)
{
    struct asn1_decoding_impl *impl = (struct asn1_decoding_impl *)decoder;

    TRACE("(%p %p)\n", decoder, opt);

    if (!decoder || !opt)
        return ASN1_ERR_BADARGS;

    switch (opt->eOption)
    {
    case ASN1OPT_GET_RULE:
        opt->eRule = decoder->eRule;
        return ASN1_SUCCESS;
    case ASN1OPT_GET_DECODED_BUFFER_SIZE:
        opt->cbRequiredDecodedBufSize = (impl->magic_ext == ASN1_IMPL_MAGIC) ? impl->decoded_buf_required : 0;
        return ASN1_SUCCESS;
    default:
        return ASN1_ERR_BADARGS;
    }
}

ASN1error_e WINAPI ASN1_SetDecoderOption(ASN1decoding_t decoder, ASN1optionparam_t *opt)
{
    struct asn1_decoding_impl *impl = (struct asn1_decoding_impl *)decoder;

    TRACE("(%p %p)\n", decoder, opt);

    if (!decoder || !opt)
        return ASN1_ERR_BADARGS;

    switch (opt->eOption)
    {
    case ASN1OPT_CHANGE_RULE:
        decoder->eRule = opt->eRule;
        return ASN1_SUCCESS;
    case ASN1OPT_REWIND_BUFFER:
        decoder->pos = decoder->buf;
        decoder->len = 0;
        decoder->bit = 0;
        return ASN1_SUCCESS;
    case ASN1OPT_SET_DECODED_BUFFER:
        if (impl->magic_ext != ASN1_IMPL_MAGIC)
            return ASN1_ERR_INTERNAL;
        impl->decoded_buf = opt->Buffer.pbBuf;
        impl->decoded_buf_size = opt->Buffer.cbBufSize;
        impl->decoded_buf_used = 0;
        impl->decoded_buf_required = 0;
        return ASN1_SUCCESS;
    case ASN1OPT_DEL_DECODED_BUFFER:
        if (impl->magic_ext != ASN1_IMPL_MAGIC)
            return ASN1_ERR_INTERNAL;
        impl->decoded_buf = NULL;
        impl->decoded_buf_size = 0;
        impl->decoded_buf_used = 0;
        impl->decoded_buf_required = 0;
        return ASN1_SUCCESS;
    default:
        return ASN1_ERR_BADARGS;
    }
}

LPVOID WINAPI ASN1DecAlloc(ASN1decoding_t dec, ASN1uint32_t size)
{
    struct asn1_decoding_impl *impl = (struct asn1_decoding_impl *)dec;
    LPVOID p;

    TRACE("(%p %lu)\n", dec, size);

    if (impl && impl->magic_ext == ASN1_IMPL_MAGIC && impl->decoded_buf)
    {
        ASN1uint32_t aligned = (size + 7) & ~7u;
        impl->decoded_buf_required += aligned;
        if (impl->decoded_buf_used + aligned <= impl->decoded_buf_size)
        {
            p = impl->decoded_buf + impl->decoded_buf_used;
            impl->decoded_buf_used += aligned;
            memset(p, 0, size);
            return p;
        }
        ASN1DecSetError(dec, ASN1_ERR_MEMORY);
        return NULL;
    }

    p = asn1_alloc(size);
    if (!p && dec)
        ASN1DecSetError(dec, ASN1_ERR_MEMORY);
    return p;
}

LPVOID WINAPI ASN1DecRealloc(ASN1decoding_t dec, LPVOID ptr, ASN1uint32_t size)
{
    LPVOID p;

    TRACE("(%p %p %lu)\n", dec, ptr, size);

    p = asn1_realloc(ptr, size);
    if (!p && dec)
        ASN1DecSetError(dec, ASN1_ERR_MEMORY);
    return p;
}

void WINAPI ASN1Free(LPVOID ptr)
{
    TRACE("(%p)\n", ptr);
    asn1_free(ptr);
}

ASN1error_e WINAPI ASN1EncSetError(ASN1encoding_t enc, ASN1error_e err)
{
    TRACE("(%p %d)\n", enc, err);
    if (enc)
    {
        if (enc->err == ASN1_SUCCESS || err == ASN1_SUCCESS)
            enc->err = err;
    }
    return err;
}

ASN1error_e WINAPI ASN1DecSetError(ASN1decoding_t dec, ASN1error_e err)
{
    TRACE("(%p %d)\n", dec, err);
    if (dec)
    {
        if (dec->err == ASN1_SUCCESS || err == ASN1_SUCCESS)
            dec->err = err;
    }
    return err;
}

void WINAPI ASN1EncAbort(ASN1encoding_t enc)
{
    TRACE("(%p)\n", enc);
    if (enc)
    {
        enc->pos = enc->buf;
        enc->len = 0;
        enc->bit = 0;
    }
}

void WINAPI ASN1EncDone(ASN1encoding_t enc)
{
    TRACE("(%p)\n", enc);
    if (enc && enc->buf && enc->pos >= enc->buf)
        enc->len = (ASN1uint32_t)(enc->pos - enc->buf);
}

void WINAPI ASN1DecAbort(ASN1decoding_t dec)
{
    TRACE("(%p)\n", dec);
    if (dec)
    {
        dec->pos = dec->buf;
        dec->len = 0;
        dec->bit = 0;
    }
}

void WINAPI ASN1DecDone(ASN1decoding_t dec)
{
    TRACE("(%p)\n", dec);
    if (dec && dec->buf && dec->pos >= dec->buf)
        dec->len = (ASN1uint32_t)(dec->pos - dec->buf);
}
