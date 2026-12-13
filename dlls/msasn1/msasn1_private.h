/*
 * Internal definitions for msasn1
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

#ifndef __MSASN1_PRIVATE_H__
#define __MSASN1_PRIVATE_H__

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "msasn1.h"

#define ASN1_MAGIC_ENCODER 0x44434e45 /* 'ENCD' */
#define ASN1_MAGIC_DECODER 0x44434544 /* 'DECD' */

#define ASN1_TAG_CLASS_MASK   0xc0000000
#define ASN1_TAG_CONSTRUCTED  0x20000000
#define ASN1_TAG_NUMBER_MASK  0x1fffffff

#define ASN1_DEFAULT_ENC_BUF  256

struct asn1_encoding_impl
{
    struct ASN1encoding_s pub;
    ASN1uint32_t magic_ext;
    struct asn1_encoding_impl *parent;
    struct asn1_encoding_impl *child;
    BOOL owns_buf;
};

struct asn1_decoding_impl
{
    struct ASN1decoding_s pub;
    ASN1uint32_t magic_ext;
    struct asn1_decoding_impl *parent;
    struct asn1_decoding_impl *child;
    ASN1octet_t *decoded_buf;
    ASN1uint32_t decoded_buf_size;
    ASN1uint32_t decoded_buf_used;
    ASN1uint32_t decoded_buf_required;
    BOOL owns_buf;
};

struct asn1_der_blk_elem
{
    ASN1octet_t *data;
    ASN1uint32_t len;
};

struct asn1_der_blk
{
    ASN1blocktype_e type;
    ASN1encoding_t parent;
    ASN1encoding_t current;
    struct asn1_der_blk_elem *elems;
    ASN1uint32_t count;
    ASN1uint32_t capacity;
};

static inline void *asn1_alloc(SIZE_T size)
{
    return LocalAlloc(LPTR, size ? size : 1);
}

static inline void *asn1_realloc(void *ptr, SIZE_T size)
{
    if (!ptr)
        return asn1_alloc(size);
    return LocalReAlloc(ptr, size ? size : 1, LMEM_MOVEABLE | LMEM_ZEROINIT);
}

static inline void asn1_free(void *ptr)
{
    if (ptr)
        LocalFree(ptr);
}

int WINAPI ASN1BEREncCheck(ASN1encoding_t enc, ASN1uint32_t len);
int WINAPI ASN1BEREncTag(ASN1encoding_t enc, ASN1uint32_t tag);
int WINAPI ASN1BEREncLength(ASN1encoding_t enc, ASN1uint32_t len);
int WINAPI ASN1BEREncFlush(ASN1encoding_t enc);
int WINAPI ASN1BERDecCheck(ASN1decoding_t dec, ASN1uint32_t len);
int WINAPI ASN1BERDecTag(ASN1decoding_t dec, ASN1uint32_t tag, ASN1uint32_t *constructed);
int WINAPI ASN1BERDecLength(ASN1decoding_t dec, ASN1uint32_t *len, ASN1uint32_t *infinite);
int WINAPI ASN1BERDecFlush(ASN1decoding_t dec);
int WINAPI ASN1BERDecSkip(ASN1decoding_t dec);
int WINAPI ASN1BEREncRemoveZeroBits(ASN1uint32_t *nbits, ASN1octet_t *val);
int WINAPI ASN1BEREncRemoveZeroBits2(ASN1uint32_t *nbits, ASN1octet_t *val, ASN1uint32_t minbits);

#endif /* __MSASN1_PRIVATE_H__ */
