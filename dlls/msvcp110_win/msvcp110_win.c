/*
 * Microsoft C++ 11.0 Windows Runtime Support Library (msvcp110_win.dll)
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
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <wctype.h>
#include <locale.h>

#include "windef.h"
#include "winbase.h"
#include "wine/asm.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msvcp110_win);

#define CODECVT_OK       0
#define CODECVT_PARTIAL  1
#define CODECVT_ERROR    2
#define CODECVT_NOCONV   3

#define CODECVT_LITTLE_ENDIAN    1
#define CODECVT_GENERATE_HEADER  2
#define CODECVT_CONSUME_HEADER   4
#define CODECVT_MAX_UCSCHAR      0x10ffffu

#define LOCALE_CTYPE_CAT         2

typedef void (*vtable_ptr)(void);

typedef struct
{
    const vtable_ptr *vtable;
    LONG refs;
} msvcp_facet_base;

typedef struct
{
    msvcp_facet_base base;
    unsigned int max_code;
    int convert_mode;
} msvcp_codecvt_utf;

#ifdef _WIN64
C_ASSERT(offsetof(msvcp_codecvt_utf, base.refs) == 0x08);
C_ASSERT(offsetof(msvcp_codecvt_utf, max_code) == 0x10);
C_ASSERT(offsetof(msvcp_codecvt_utf, convert_mode) == 0x14);
#else
C_ASSERT(offsetof(msvcp_codecvt_utf, base.refs) == 0x04);
C_ASSERT(offsetof(msvcp_codecvt_utf, max_code) == 0x08);
C_ASSERT(offsetof(msvcp_codecvt_utf, convert_mode) == 0x0c);
#endif

extern const vtable_ptr codecvt_char16_vtable;
extern const vtable_ptr codecvt_char32_vtable;

/* Empty move-assignment for _Container_base0 */
DEFINE_THISCALL_WRAPPER(container_base0_op_assign, 8)
void * __thiscall container_base0_op_assign(void *this, void *other)
{
    return this;
}

/* Reference counting for facet base */
DEFINE_THISCALL_WRAPPER(utf_facet_incref, 4)
void __thiscall utf_facet_incref(msvcp_facet_base *this)
{
    InterlockedIncrement(&this->refs);
}

DEFINE_THISCALL_WRAPPER(utf_facet_decref, 4)
msvcp_facet_base * __thiscall utf_facet_decref(msvcp_facet_base *this)
{
    if (!InterlockedDecrement(&this->refs))
        return this;
    return NULL;
}

/* UTF-8 decoding helper: returns number of bytes consumed, 0 if partial, -1 if invalid */
static int utf8_decode_one(const char *from, const char *from_end, uint32_t *out_cp)
{
    unsigned char b0, b1, b2, b3;
    uint32_t cp;

    if (from >= from_end)
        return 0;

    b0 = (unsigned char)from[0];
    if (b0 < 0x80)
    {
        *out_cp = b0;
        return 1;
    }
    if ((b0 & 0xe0) == 0xc0)
    {
        if (from_end - from < 2) return 0;
        b1 = (unsigned char)from[1];
        if ((b1 & 0xc0) != 0x80) return -1;
        cp = ((uint32_t)(b0 & 0x1f) << 6) | (b1 & 0x3f);
        if (cp < 0x80) return -1;
        *out_cp = cp;
        return 2;
    }
    if ((b0 & 0xf0) == 0xe0)
    {
        if (from_end - from < 3) return 0;
        b1 = (unsigned char)from[1];
        b2 = (unsigned char)from[2];
        if ((b1 & 0xc0) != 0x80 || (b2 & 0xc0) != 0x80) return -1;
        cp = ((uint32_t)(b0 & 0x0f) << 12) | ((uint32_t)(b1 & 0x3f) << 6) | (b2 & 0x3f);
        if (cp < 0x800 || (cp >= 0xd800 && cp <= 0xdfff)) return -1;
        *out_cp = cp;
        return 3;
    }
    if ((b0 & 0xf8) == 0xf0)
    {
        if (from_end - from < 4) return 0;
        b1 = (unsigned char)from[1];
        b2 = (unsigned char)from[2];
        b3 = (unsigned char)from[3];
        if ((b1 & 0xc0) != 0x80 || (b2 & 0xc0) != 0x80 || (b3 & 0xc0) != 0x80) return -1;
        cp = ((uint32_t)(b0 & 0x07) << 18) | ((uint32_t)(b1 & 0x3f) << 12) |
             ((uint32_t)(b2 & 0x3f) << 6) | (b3 & 0x3f);
        if (cp < 0x10000 || cp > 0x10ffff) return -1;
        *out_cp = cp;
        return 4;
    }
    return -1;
}

/* UTF-8 encoding helper: returns bytes written, 0 if not enough space, -1 if invalid cp */
static int utf8_encode_one(uint32_t cp, char *to, char *to_end)
{
    if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
        return -1;

    if (cp < 0x80)
    {
        if (to_end - to < 1) return 0;
        to[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800)
    {
        if (to_end - to < 2) return 0;
        to[0] = (char)(0xc0 | (cp >> 6));
        to[1] = (char)(0x80 | (cp & 0x3f));
        return 2;
    }
    if (cp < 0x10000)
    {
        if (to_end - to < 3) return 0;
        to[0] = (char)(0xe0 | (cp >> 12));
        to[1] = (char)(0x80 | ((cp >> 6) & 0x3f));
        to[2] = (char)(0x80 | (cp & 0x3f));
        return 3;
    }
    if (to_end - to < 4) return 0;
    to[0] = (char)(0xf0 | (cp >> 18));
    to[1] = (char)(0x80 | ((cp >> 12) & 0x3f));
    to[2] = (char)(0x80 | ((cp >> 6) & 0x3f));
    to[3] = (char)(0x80 | (cp & 0x3f));
    return 4;
}

/* =========================================================================
 * std::codecvt<char16_t, char, int>  (??*$codecvt@_SDH@std@@)
 * ========================================================================= */

DEFINE_THISCALL_WRAPPER(codecvt_char16__Init, 8)
void __thiscall codecvt_char16__Init(msvcp_codecvt_utf *this, const void *locinfo)
{
    TRACE("(%p %p)\n", this, locinfo);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_ctor_mode, 20)
msvcp_codecvt_utf * __thiscall codecvt_char16_ctor_mode(msvcp_codecvt_utf *this,
        const void *locinfo, ULONG max_code, int mode, size_t refs)
{
    this->base.vtable = &codecvt_char16_vtable;
    this->base.refs = (LONG)refs;
    this->max_code = max_code;
    this->convert_mode = mode;
    return this;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_ctor_locinfo, 12)
msvcp_codecvt_utf * __thiscall codecvt_char16_ctor_locinfo(msvcp_codecvt_utf *this,
        const void *locinfo, size_t refs)
{
    return codecvt_char16_ctor_mode(this, locinfo, CODECVT_MAX_UCSCHAR, CODECVT_CONSUME_HEADER, refs);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_ctor_refs, 8)
msvcp_codecvt_utf * __thiscall codecvt_char16_ctor_refs(msvcp_codecvt_utf *this, size_t refs)
{
    return codecvt_char16_ctor_mode(this, NULL, CODECVT_MAX_UCSCHAR, CODECVT_CONSUME_HEADER, refs);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_ctor, 4)
msvcp_codecvt_utf * __thiscall codecvt_char16_ctor(msvcp_codecvt_utf *this)
{
    return codecvt_char16_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_dtor, 4)
void __thiscall codecvt_char16_dtor(msvcp_codecvt_utf *this)
{
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_vector_dtor, 8)
msvcp_codecvt_utf * __thiscall codecvt_char16_vector_dtor(msvcp_codecvt_utf *this, unsigned int flags)
{
    if (flags & 2)
    {
        size_t *p = (size_t *)this - 1;
        size_t i, count = *p;
        for (i = count; i > 0; i--)
            codecvt_char16_dtor(this + i - 1);
        if (flags & 1)
            free(p);
    }
    else
    {
        codecvt_char16_dtor(this);
        if (flags & 1)
            free(this);
    }
    return this;
}

size_t __cdecl codecvt_char16__Getcat(const msvcp_facet_base **facet, const void *loc)
{
    if (facet && !*facet)
    {
        msvcp_codecvt_utf *obj = malloc(sizeof(*obj));
        if (obj)
        {
            codecvt_char16_ctor_refs(obj, 0);
            *facet = &obj->base;
        }
    }
    return LOCALE_CTYPE_CAT;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_do_always_noconv, 4)
unsigned char __thiscall codecvt_char16_do_always_noconv(const msvcp_codecvt_utf *this)
{
    return 0;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_do_encoding, 4)
int __thiscall codecvt_char16_do_encoding(const msvcp_codecvt_utf *this)
{
    return 0;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_do_max_length, 4)
int __thiscall codecvt_char16_do_max_length(const msvcp_codecvt_utf *this)
{
    return (this->convert_mode & CODECVT_CONSUME_HEADER) ? 6 : 4;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_do_in, 32)
int __thiscall codecvt_char16_do_in(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, const char **from_next,
        uint16_t *to, uint16_t *to_end, uint16_t **to_next)
{
    int res = CODECVT_OK;

    *from_next = from;
    *to_next = to;

    if (*state == 0 && (this->convert_mode & CODECVT_CONSUME_HEADER))
    {
        if (from_end - *from_next >= 3 &&
            (unsigned char)(*from_next)[0] == 0xef &&
            (unsigned char)(*from_next)[1] == 0xbb &&
            (unsigned char)(*from_next)[2] == 0xbf)
        {
            *from_next += 3;
        }
        *state = 1;
    }

    while (*from_next < from_end)
    {
        uint32_t cp;
        int n = utf8_decode_one(*from_next, from_end, &cp);
        if (n == 0)
        {
            res = CODECVT_PARTIAL;
            break;
        }
        if (n < 0 || cp > this->max_code)
        {
            res = CODECVT_ERROR;
            break;
        }
        if (cp <= 0xffff)
        {
            if (*to_next >= to_end)
            {
                res = CODECVT_PARTIAL;
                break;
            }
            *(*to_next)++ = (uint16_t)cp;
        }
        else
        {
            if (to_end - *to_next < 2)
            {
                res = CODECVT_PARTIAL;
                break;
            }
            cp -= 0x10000;
            *(*to_next)++ = (uint16_t)(0xd800 | (cp >> 10));
            *(*to_next)++ = (uint16_t)(0xdc00 | (cp & 0x3ff));
        }
        *from_next += n;
    }

    return res;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_do_out, 32)
int __thiscall codecvt_char16_do_out(const msvcp_codecvt_utf *this, int *state,
        const uint16_t *from, const uint16_t *from_end, const uint16_t **from_next,
        char *to, char *to_end, char **to_next)
{
    int res = CODECVT_OK;

    *from_next = from;
    *to_next = to;

    if (*state == 0 && (this->convert_mode & CODECVT_GENERATE_HEADER))
    {
        if (to_end - *to_next < 3)
            return CODECVT_PARTIAL;
        (*to_next)[0] = (char)0xef;
        (*to_next)[1] = (char)0xbb;
        (*to_next)[2] = (char)0xbf;
        *to_next += 3;
        *state = 1;
    }

    while (*from_next < from_end)
    {
        uint32_t cp = (*from_next)[0];
        int src_units = 1;
        int n;

        if (cp >= 0xd800 && cp <= 0xdbff)
        {
            uint16_t low;
            if (from_end - *from_next < 2)
            {
                res = CODECVT_PARTIAL;
                break;
            }
            low = (*from_next)[1];
            if (low < 0xdc00 || low > 0xdfff)
            {
                res = CODECVT_ERROR;
                break;
            }
            cp = 0x10000 + (((cp - 0xd800) << 10) | (low - 0xdc00));
            src_units = 2;
        }
        else if (cp >= 0xdc00 && cp <= 0xdfff)
        {
            res = CODECVT_ERROR;
            break;
        }

        if (cp > this->max_code)
        {
            res = CODECVT_ERROR;
            break;
        }

        n = utf8_encode_one(cp, *to_next, to_end);
        if (n == 0)
        {
            res = CODECVT_PARTIAL;
            break;
        }
        if (n < 0)
        {
            res = CODECVT_ERROR;
            break;
        }
        *from_next += src_units;
        *to_next += n;
    }

    return res;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_do_unshift, 20)
int __thiscall codecvt_char16_do_unshift(const msvcp_codecvt_utf *this, int *state,
        char *to, char *to_end, char **to_next)
{
    *to_next = to;
    return CODECVT_OK;
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_do_length, 20)
int __thiscall codecvt_char16_do_length(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, size_t max)
{
    const char *p = from;
    size_t count = 0;
    int st = state ? *state : 0;

    if (st == 0 && (this->convert_mode & CODECVT_CONSUME_HEADER))
    {
        if (from_end - p >= 3 &&
            (unsigned char)p[0] == 0xef &&
            (unsigned char)p[1] == 0xbb &&
            (unsigned char)p[2] == 0xbf)
        {
            p += 3;
        }
        st = 1;
    }

    while (count < max && p < from_end)
    {
        uint32_t cp;
        int n = utf8_decode_one(p, from_end, &cp);
        if (n <= 0 || cp > this->max_code)
            break;
        if (cp > 0xffff)
        {
            if (count + 2 > max)
                break;
            count += 2;
        }
        else
        {
            count += 1;
        }
        p += n;
    }

    return (int)(p - from);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_in, 32)
int __thiscall codecvt_char16_in(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, const char **from_next,
        uint16_t *to, uint16_t *to_end, uint16_t **to_next)
{
    return codecvt_char16_do_in(this, state, from, from_end, from_next, to, to_end, to_next);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_out, 32)
int __thiscall codecvt_char16_out(const msvcp_codecvt_utf *this, int *state,
        const uint16_t *from, const uint16_t *from_end, const uint16_t **from_next,
        char *to, char *to_end, char **to_next)
{
    return codecvt_char16_do_out(this, state, from, from_end, from_next, to, to_end, to_next);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_unshift, 20)
int __thiscall codecvt_char16_unshift(const msvcp_codecvt_utf *this, int *state,
        char *to, char *to_end, char **to_next)
{
    return codecvt_char16_do_unshift(this, state, to, to_end, to_next);
}

DEFINE_THISCALL_WRAPPER(codecvt_char16_length, 20)
int __thiscall codecvt_char16_length(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, size_t max)
{
    return codecvt_char16_do_length(this, state, from, from_end, max);
}

/* =========================================================================
 * std::codecvt<char32_t, char, int>  (??*$codecvt@_UDH@std@@)
 * ========================================================================= */

DEFINE_THISCALL_WRAPPER(codecvt_char32__Init, 8)
void __thiscall codecvt_char32__Init(msvcp_codecvt_utf *this, const void *locinfo)
{
    TRACE("(%p %p)\n", this, locinfo);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_ctor_mode, 20)
msvcp_codecvt_utf * __thiscall codecvt_char32_ctor_mode(msvcp_codecvt_utf *this,
        const void *locinfo, ULONG max_code, int mode, size_t refs)
{
    this->base.vtable = &codecvt_char32_vtable;
    this->base.refs = (LONG)refs;
    this->max_code = max_code;
    this->convert_mode = mode;
    return this;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_ctor_locinfo, 12)
msvcp_codecvt_utf * __thiscall codecvt_char32_ctor_locinfo(msvcp_codecvt_utf *this,
        const void *locinfo, size_t refs)
{
    return codecvt_char32_ctor_mode(this, locinfo, CODECVT_MAX_UCSCHAR, CODECVT_CONSUME_HEADER, refs);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_ctor_refs, 8)
msvcp_codecvt_utf * __thiscall codecvt_char32_ctor_refs(msvcp_codecvt_utf *this, size_t refs)
{
    return codecvt_char32_ctor_mode(this, NULL, CODECVT_MAX_UCSCHAR, CODECVT_CONSUME_HEADER, refs);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_ctor, 4)
msvcp_codecvt_utf * __thiscall codecvt_char32_ctor(msvcp_codecvt_utf *this)
{
    return codecvt_char32_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_dtor, 4)
void __thiscall codecvt_char32_dtor(msvcp_codecvt_utf *this)
{
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_vector_dtor, 8)
msvcp_codecvt_utf * __thiscall codecvt_char32_vector_dtor(msvcp_codecvt_utf *this, unsigned int flags)
{
    if (flags & 2)
    {
        size_t *p = (size_t *)this - 1;
        size_t i, count = *p;
        for (i = count; i > 0; i--)
            codecvt_char32_dtor(this + i - 1);
        if (flags & 1)
            free(p);
    }
    else
    {
        codecvt_char32_dtor(this);
        if (flags & 1)
            free(this);
    }
    return this;
}

size_t __cdecl codecvt_char32__Getcat(const msvcp_facet_base **facet, const void *loc)
{
    if (facet && !*facet)
    {
        msvcp_codecvt_utf *obj = malloc(sizeof(*obj));
        if (obj)
        {
            codecvt_char32_ctor_refs(obj, 0);
            *facet = &obj->base;
        }
    }
    return LOCALE_CTYPE_CAT;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_do_always_noconv, 4)
unsigned char __thiscall codecvt_char32_do_always_noconv(const msvcp_codecvt_utf *this)
{
    return 0;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_do_encoding, 4)
int __thiscall codecvt_char32_do_encoding(const msvcp_codecvt_utf *this)
{
    return 0;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_do_max_length, 4)
int __thiscall codecvt_char32_do_max_length(const msvcp_codecvt_utf *this)
{
    return (this->convert_mode & CODECVT_CONSUME_HEADER) ? 6 : 4;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_do_in, 32)
int __thiscall codecvt_char32_do_in(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, const char **from_next,
        uint32_t *to, uint32_t *to_end, uint32_t **to_next)
{
    int res = CODECVT_OK;

    *from_next = from;
    *to_next = to;

    if (*state == 0 && (this->convert_mode & CODECVT_CONSUME_HEADER))
    {
        if (from_end - *from_next >= 3 &&
            (unsigned char)(*from_next)[0] == 0xef &&
            (unsigned char)(*from_next)[1] == 0xbb &&
            (unsigned char)(*from_next)[2] == 0xbf)
        {
            *from_next += 3;
        }
        *state = 1;
    }

    while (*from_next < from_end)
    {
        uint32_t cp;
        int n = utf8_decode_one(*from_next, from_end, &cp);
        if (n == 0)
        {
            res = CODECVT_PARTIAL;
            break;
        }
        if (n < 0 || cp > this->max_code)
        {
            res = CODECVT_ERROR;
            break;
        }
        if (*to_next >= to_end)
        {
            res = CODECVT_PARTIAL;
            break;
        }
        *(*to_next)++ = cp;
        *from_next += n;
    }

    return res;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_do_out, 32)
int __thiscall codecvt_char32_do_out(const msvcp_codecvt_utf *this, int *state,
        const uint32_t *from, const uint32_t *from_end, const uint32_t **from_next,
        char *to, char *to_end, char **to_next)
{
    int res = CODECVT_OK;

    *from_next = from;
    *to_next = to;

    if (*state == 0 && (this->convert_mode & CODECVT_GENERATE_HEADER))
    {
        if (to_end - *to_next < 3)
            return CODECVT_PARTIAL;
        (*to_next)[0] = (char)0xef;
        (*to_next)[1] = (char)0xbb;
        (*to_next)[2] = (char)0xbf;
        *to_next += 3;
        *state = 1;
    }

    while (*from_next < from_end)
    {
        uint32_t cp = *(*from_next);
        int n;

        if (cp > this->max_code)
        {
            res = CODECVT_ERROR;
            break;
        }
        n = utf8_encode_one(cp, *to_next, to_end);
        if (n == 0)
        {
            res = CODECVT_PARTIAL;
            break;
        }
        if (n < 0)
        {
            res = CODECVT_ERROR;
            break;
        }
        (*from_next)++;
        *to_next += n;
    }

    return res;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_do_unshift, 20)
int __thiscall codecvt_char32_do_unshift(const msvcp_codecvt_utf *this, int *state,
        char *to, char *to_end, char **to_next)
{
    *to_next = to;
    return CODECVT_OK;
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_do_length, 20)
int __thiscall codecvt_char32_do_length(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, size_t max)
{
    const char *p = from;
    size_t count = 0;
    int st = state ? *state : 0;

    if (st == 0 && (this->convert_mode & CODECVT_CONSUME_HEADER))
    {
        if (from_end - p >= 3 &&
            (unsigned char)p[0] == 0xef &&
            (unsigned char)p[1] == 0xbb &&
            (unsigned char)p[2] == 0xbf)
        {
            p += 3;
        }
        st = 1;
    }

    while (count < max && p < from_end)
    {
        uint32_t cp;
        int n = utf8_decode_one(p, from_end, &cp);
        if (n <= 0 || cp > this->max_code)
            break;
        count++;
        p += n;
    }

    return (int)(p - from);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_in, 32)
int __thiscall codecvt_char32_in(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, const char **from_next,
        uint32_t *to, uint32_t *to_end, uint32_t **to_next)
{
    return codecvt_char32_do_in(this, state, from, from_end, from_next, to, to_end, to_next);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_out, 32)
int __thiscall codecvt_char32_out(const msvcp_codecvt_utf *this, int *state,
        const uint32_t *from, const uint32_t *from_end, const uint32_t **from_next,
        char *to, char *to_end, char **to_next)
{
    return codecvt_char32_do_out(this, state, from, from_end, from_next, to, to_end, to_next);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_unshift, 20)
int __thiscall codecvt_char32_unshift(const msvcp_codecvt_utf *this, int *state,
        char *to, char *to_end, char **to_next)
{
    return codecvt_char32_do_unshift(this, state, to, to_end, to_next);
}

DEFINE_THISCALL_WRAPPER(codecvt_char32_length, 20)
int __thiscall codecvt_char32_length(const msvcp_codecvt_utf *this, int *state,
        const char *from, const char *from_end, size_t max)
{
    return codecvt_char32_do_length(this, state, from, from_end, max);
}

/* Vtables (matching msvcp110 codecvt virtual slot order) */
#ifdef _WIN64
#define VTABLE_PTR_DIR "\t.quad "
#define VTABLE_ALIGN   "\t.balign 8\n"
#else
#define VTABLE_PTR_DIR "\t.long "
#define VTABLE_ALIGN   "\t.balign 4\n"
#endif

#define VTABLE_ADD(name) VTABLE_PTR_DIR THISCALL_NAME(name) "\n"

#define DEFINE_SIMPLE_VTABLE(name, funcs) \
    __asm__(".data\n" \
            VTABLE_ALIGN \
            VTABLE_PTR_DIR "0\n" \
            __ASM_GLOBL(__ASM_NAME(#name "_vtable")) "\n" \
            funcs "\t.text\n")

DEFINE_SIMPLE_VTABLE(codecvt_char16,
        VTABLE_ADD(codecvt_char16_vector_dtor)
        VTABLE_ADD(utf_facet_incref)
        VTABLE_ADD(utf_facet_decref)
        VTABLE_ADD(codecvt_char16_do_always_noconv)
        VTABLE_ADD(codecvt_char16_do_max_length)
        VTABLE_ADD(codecvt_char16_do_encoding)
        VTABLE_ADD(codecvt_char16_do_in)
        VTABLE_ADD(codecvt_char16_do_out)
        VTABLE_ADD(codecvt_char16_do_unshift)
        VTABLE_ADD(codecvt_char16_do_length));

DEFINE_SIMPLE_VTABLE(codecvt_char32,
        VTABLE_ADD(codecvt_char32_vector_dtor)
        VTABLE_ADD(utf_facet_incref)
        VTABLE_ADD(utf_facet_decref)
        VTABLE_ADD(codecvt_char32_do_always_noconv)
        VTABLE_ADD(codecvt_char32_do_max_length)
        VTABLE_ADD(codecvt_char32_do_encoding)
        VTABLE_ADD(codecvt_char32_do_in)
        VTABLE_ADD(codecvt_char32_do_out)
        VTABLE_ADD(codecvt_char32_do_unshift)
        VTABLE_ADD(codecvt_char32_do_length));

/* =========================================================================
 * Wide floating-point parsing helpers (_WStopfx, _WStoflt, _WStoxflt)
 * ========================================================================= */

#define WFL_ERR 0
#define WFL_DEC 1
#define WFL_HEX 2
#define WFL_INF 3
#define WFL_NAN 4
#define WFL_NEG 8

int __cdecl msvcp110_win_WStopfx(const WCHAR **ps, WCHAR **endptr)
{
    const WCHAR *s = *ps;
    int code = 0;

    while (iswspace(*s))
        s++;

    if (*s == '-')
    {
        code = WFL_NEG;
        s++;
    }
    else if (*s == '+')
    {
        s++;
    }

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    {
        *ps = s + 2;
        return code | WFL_HEX;
    }

    if ((s[0] == 'i' || s[0] == 'I') &&
        (s[1] == 'n' || s[1] == 'N') &&
        (s[2] == 'f' || s[2] == 'F'))
    {
        s += 3;
        if ((s[0] == 'i' || s[0] == 'I') &&
            (s[1] == 'n' || s[1] == 'N') &&
            (s[2] == 'i' || s[2] == 'I') &&
            (s[3] == 't' || s[3] == 'T') &&
            (s[4] == 'y' || s[4] == 'Y'))
            s += 5;
        if (endptr) *endptr = (WCHAR *)s;
        *ps = s;
        return code | WFL_INF;
    }

    if ((s[0] == 'n' || s[0] == 'N') &&
        (s[1] == 'a' || s[1] == 'A') &&
        (s[2] == 'n' || s[2] == 'N'))
    {
        s += 3;
        if (*s == '(')
        {
            const WCHAR *p = s + 1;
            while (iswalnum(*p) || *p == '_')
                p++;
            if (*p == ')')
                s = p + 1;
        }
        if (endptr) *endptr = (WCHAR *)s;
        *ps = s;
        return code | WFL_NAN;
    }

    *ps = s;
    return code | WFL_DEC;
}

int __cdecl msvcp110_win_WStoflt(const WCHAR *s0, const WCHAR *s, WCHAR **endptr, LONG lo[], int maxsig)
{
    const WCHAR *p = s;
    int seen = 0, sig = 0, lo_idx = 1;
    LONG exp_adj = 0;
    WCHAR point = (WCHAR)(unsigned char)*localeconv()->decimal_point;
    int i;

    for (i = 0; i <= maxsig; i++)
        lo[i] = 0;

    while (*p == '0')
    {
        seen = 1;
        p++;
    }

    while (*p >= '0' && *p <= '9')
    {
        seen = 1;
        if (sig < maxsig * 9)
        {
            lo[lo_idx] = lo[lo_idx] * 10 + (*p - '0');
            sig++;
            if (sig % 9 == 0 && lo_idx < maxsig)
                lo_idx++;
        }
        else
        {
            exp_adj++;
        }
        p++;
    }

    if (*p == point)
    {
        p++;
        while (*p >= '0' && *p <= '9')
        {
            seen = 1;
            if (sig == 0 && *p == '0')
            {
                exp_adj--;
            }
            else if (sig < maxsig * 9)
            {
                lo[lo_idx] = lo[lo_idx] * 10 + (*p - '0');
                sig++;
                exp_adj--;
                if (sig % 9 == 0 && lo_idx < maxsig)
                    lo_idx++;
            }
            p++;
        }
    }

    if (!seen)
    {
        if (endptr) *endptr = (WCHAR *)s0;
        return 0;
    }

    if (*p == 'e' || *p == 'E')
    {
        const WCHAR *ep = p + 1;
        int neg = 0;
        LONG exp_val = 0;

        if (*ep == '-') { neg = 1; ep++; }
        else if (*ep == '+') { ep++; }

        if (*ep >= '0' && *ep <= '9')
        {
            while (*ep >= '0' && *ep <= '9')
            {
                if (exp_val < 1000000)
                    exp_val = exp_val * 10 + (*ep - '0');
                ep++;
            }
            exp_adj += neg ? -exp_val : exp_val;
            p = ep;
        }
    }

    if (endptr) *endptr = (WCHAR *)p;
    lo[0] = exp_adj;
    return (sig > 0) ? ((sig + 8) / 9) : 0;
}

static int hex_val(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

int __cdecl msvcp110_win_WStoxflt(const WCHAR *s0, const WCHAR *s, WCHAR **endptr, LONG lo[], int maxsig)
{
    const WCHAR *p = s;
    int seen = 0, sig = 0, lo_idx = 1;
    LONG exp_adj = 0;
    WCHAR point = (WCHAR)(unsigned char)*localeconv()->decimal_point;
    int i, d;

    for (i = 0; i <= maxsig; i++)
        lo[i] = 0;

    while (*p == '0')
    {
        seen = 1;
        p++;
    }

    while ((d = hex_val(*p)) >= 0)
    {
        seen = 1;
        if (sig < maxsig * 7)
        {
            lo[lo_idx] = (lo[lo_idx] << 4) | d;
            sig++;
            if (sig % 7 == 0 && lo_idx < maxsig)
                lo_idx++;
        }
        else
        {
            exp_adj += 4;
        }
        p++;
    }

    if (*p == point)
    {
        p++;
        while ((d = hex_val(*p)) >= 0)
        {
            seen = 1;
            if (sig == 0 && d == 0)
            {
                exp_adj -= 4;
            }
            else if (sig < maxsig * 7)
            {
                lo[lo_idx] = (lo[lo_idx] << 4) | d;
                sig++;
                exp_adj -= 4;
                if (sig % 7 == 0 && lo_idx < maxsig)
                    lo_idx++;
            }
            p++;
        }
    }

    if (!seen)
    {
        if (endptr) *endptr = (WCHAR *)s0;
        return 0;
    }

    if (*p == 'p' || *p == 'P')
    {
        const WCHAR *ep = p + 1;
        int neg = 0;
        LONG exp_val = 0;

        if (*ep == '-') { neg = 1; ep++; }
        else if (*ep == '+') { ep++; }

        if (*ep >= '0' && *ep <= '9')
        {
            while (*ep >= '0' && *ep <= '9')
            {
                if (exp_val < 1000000)
                    exp_val = exp_val * 10 + (*ep - '0');
                ep++;
            }
            exp_adj += neg ? -exp_val : exp_val;
            p = ep;
        }
    }

    if (endptr) *endptr = (WCHAR *)p;
    lo[0] = exp_adj;
    return (sig > 0) ? ((sig + 6) / 7) : 0;
}
