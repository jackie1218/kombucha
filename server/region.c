/*
 * Server-side region objects. Based on the X11 implementation.
 *
 * Copyright 1993, 1994, 1995, 2004 Alexandre Julliard
 * Modifications and additions: Copyright 1998 Huw Davies
 *					  1999 Alex Korobka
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
 *
 * Note:
 *  This is a simplified version of the code, without all the explanations.
 *  Check the equivalent GDI code to make sense of it.
 */

/************************************************************************

Copyright (c) 1987, 1988  X Consortium

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE
X CONSORTIUM BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

Except as contained in this notice, the name of the X Consortium shall not be
used in advertising or otherwise to promote the sale, use or other dealings
in this Software without prior written authorization from the X Consortium.


Copyright 1987, 1988 by Digital Equipment Corporation, Maynard, Massachusetts.

			All Rights Reserved

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose and without fee is hereby granted,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation, and that the name of Digital not be
used in advertising or publicity pertaining to distribution of the
software without specific, written prior permission.

DIGITAL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL
DIGITAL BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.

************************************************************************/

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "ntstatus.h"
#include "winternl.h"
#include "request.h"
#include "user.h"

#define RGN_DEFAULT_RECTS 2

struct region
{
    int size;
    int num_rects;
    struct rectangle *rects;
    struct rectangle extents;
    struct rectangle rects_buf[RGN_DEFAULT_RECTS];
};

#define EXTENTCHECK(r1, r2) \
    ((r1)->right > (r2)->left && \
    (r1)->left < (r2)->right && \
    (r1)->bottom > (r2)->top && \
    (r1)->top < (r2)->bottom)

typedef int (*overlap_func_t)( struct region *reg, const struct rectangle *r1, const struct rectangle *r1End,
                               const struct rectangle *r2, const struct rectangle *r2End, int top, int bottom );
typedef int (*non_overlap_func_t)( struct region *reg, const struct rectangle *r,
                                   const struct rectangle *rEnd, int top, int bottom );

static const struct rectangle empty_rect;  /* all-zero rectangle for empty regions */

/* add a rectangle to a region */
static inline struct rectangle *add_rect( struct region *reg )
{
    if (reg->num_rects >= reg->size)
    {
        struct rectangle *new_rect;
        int new_size = reg->size * 2;
        if (reg->rects == reg->rects_buf)
        {
            if (!(new_rect = mem_alloc( new_size * sizeof(*new_rect) ))) return NULL;
            memcpy( new_rect, reg->rects_buf, reg->num_rects * sizeof(*new_rect) );
        }
        else
        {
            if (!(new_rect = realloc( reg->rects, new_size * sizeof(*new_rect) )))
            {
                set_error( STATUS_NO_MEMORY );
                return NULL;
            }
        }
        reg->rects = new_rect;
        reg->size = new_size;
    }
    return reg->rects + reg->num_rects++;
}

/* make sure all the rectangles are valid and that the region is properly y-x-banded */
static inline int validate_rectangles( const struct rectangle *rects, unsigned int nb_rects )
{
    const struct rectangle *ptr, *end;

    for (ptr = rects, end = rects + nb_rects; ptr < end; ptr++)
    {
        if (is_rect_empty( ptr )) return 0;  /* empty rectangle */
        if (ptr == end - 1) break;
        if (ptr[0].top == ptr[1].top)  /* same band */
        {
            if (ptr[0].bottom != ptr[1].bottom) return 0;  /* not same y extent */
            if (ptr[0].right >= ptr[1].left) return 0;  /* not properly x ordered */
        }
        else  /* new band */
        {
            if (ptr[0].bottom > ptr[1].top) return 0;  /* not properly y ordered */
        }
    }
    return 1;
}

/* attempt to merge the rects in the current band with those in the */
/* previous one. Used only by region_op. */
static int coalesce_region( struct region *pReg, int prevStart, int curStart )
{
    int curNumRects;
    struct rectangle *pRegEnd = &pReg->rects[pReg->num_rects];
    struct rectangle *pPrevRect = &pReg->rects[prevStart];
    struct rectangle *pCurRect = &pReg->rects[curStart];
    int prevNumRects = curStart - prevStart;
    int bandtop = pCurRect->top;

    for (curNumRects = 0;
         (pCurRect != pRegEnd) && (pCurRect->top == bandtop);
         curNumRects++)
    {
        pCurRect++;
    }

    if (pCurRect != pRegEnd)
    {
        pRegEnd--;
        while (pRegEnd[-1].top == pRegEnd->top) pRegEnd--;
        curStart = pRegEnd - pReg->rects;
        pRegEnd = pReg->rects + pReg->num_rects;
    }

    if ((curNumRects == prevNumRects) && (curNumRects != 0))
    {
        pCurRect -= curNumRects;
        if (pPrevRect->bottom == pCurRect->top)
        {
            do
            {
                if ((pPrevRect->left != pCurRect->left) ||
                    (pPrevRect->right != pCurRect->right)) return curStart;
                pPrevRect++;
                pCurRect++;
                prevNumRects -= 1;
            } while (prevNumRects != 0);

            pReg->num_rects -= curNumRects;
            pCurRect -= curNumRects;
            pPrevRect -= curNumRects;

            do
            {
                pPrevRect->bottom = pCurRect->bottom;
                pPrevRect++;
                pCurRect++;
                curNumRects -= 1;
            } while (curNumRects != 0);

            if (pCurRect == pRegEnd) curStart = prevStart;
            else do { *pPrevRect++ = *pCurRect++; } while (pCurRect != pRegEnd);

        }
    }
    return curStart;
}

/* apply an operation to two regions */
/* check the GDI version of the code for explanations */
static int region_op( struct region *newReg, const struct region *reg1, const struct region *reg2,
                      overlap_func_t overlap_func,
                      non_overlap_func_t non_overlap1_func,
                      non_overlap_func_t non_overlap2_func )
{
    int ybot, ytop, top, bot, prevBand, curBand;
    const struct rectangle *r1BandEnd, *r2BandEnd;

    const struct rectangle *r1 = reg1->rects;
    const struct rectangle *r2 = reg2->rects;
    const struct rectangle *r1End = r1 + reg1->num_rects;
    const struct rectangle *r2End = r2 + reg2->num_rects;

    struct rectangle *new_rects, *old_rects = newReg->rects;
    int new_size, ret = 0;

    new_size = max( reg1->num_rects, reg2->num_rects ) * 2;
    if (new_size <= RGN_DEFAULT_RECTS && newReg != reg1 && newReg != reg2)
    {
        new_rects = newReg->rects_buf;
        new_size = RGN_DEFAULT_RECTS;
    }
    else if (!(new_rects = mem_alloc( new_size * sizeof(*newReg->rects) ))) return 0;

    newReg->size = new_size;
    newReg->rects = new_rects;
    newReg->num_rects = 0;

    if (reg1->extents.top < reg2->extents.top)
        ybot = reg1->extents.top;
    else
        ybot = reg2->extents.top;

    prevBand = 0;

    do
    {
        curBand = newReg->num_rects;

        r1BandEnd = r1;
        while ((r1BandEnd != r1End) && (r1BandEnd->top == r1->top)) r1BandEnd++;

        r2BandEnd = r2;
        while ((r2BandEnd != r2End) && (r2BandEnd->top == r2->top)) r2BandEnd++;

        if (r1->top < r2->top)
        {
            top = max(r1->top,ybot);
            bot = min(r1->bottom,r2->top);

            if ((top != bot) && non_overlap1_func)
            {
                if (!non_overlap1_func( newReg, r1, r1BandEnd, top, bot )) goto done;
            }

            ytop = r2->top;
        }
        else if (r2->top < r1->top)
        {
            top = max(r2->top,ybot);
            bot = min(r2->bottom,r1->top);

            if ((top != bot) && non_overlap2_func)
            {
                if (!non_overlap2_func( newReg, r2, r2BandEnd, top, bot )) goto done;
            }

            ytop = r1->top;
        }
        else
        {
            ytop = r1->top;
        }

        if (newReg->num_rects != curBand)
            prevBand = coalesce_region(newReg, prevBand, curBand);

        ybot = min(r1->bottom, r2->bottom);
        curBand = newReg->num_rects;
        if (ybot > ytop)
        {
            if (!overlap_func( newReg, r1, r1BandEnd, r2, r2BandEnd, ytop, ybot )) goto done;
        }

        if (newReg->num_rects != curBand)
            prevBand = coalesce_region(newReg, prevBand, curBand);

        if (r1->bottom == ybot) r1 = r1BandEnd;
        if (r2->bottom == ybot) r2 = r2BandEnd;
    } while ((r1 != r1End) && (r2 != r2End));

    curBand = newReg->num_rects;
    if (r1 != r1End)
    {
        if (non_overlap1_func)
        {
            do
            {
                r1BandEnd = r1;
                while ((r1BandEnd < r1End) && (r1BandEnd->top == r1->top)) r1BandEnd++;
                if (!non_overlap1_func( newReg, r1, r1BandEnd, max(r1->top,ybot), r1->bottom ))
                    goto done;
                r1 = r1BandEnd;
            } while (r1 != r1End);
        }
    }
    else if ((r2 != r2End) && non_overlap2_func)
    {
        do
        {
            r2BandEnd = r2;
            while ((r2BandEnd < r2End) && (r2BandEnd->top == r2->top)) r2BandEnd++;
            if (!non_overlap2_func( newReg, r2, r2BandEnd, max(r2->top,ybot), r2->bottom ))
                goto done;
            r2 = r2BandEnd;
        } while (r2 != r2End);
    }

    if (newReg->num_rects != curBand) coalesce_region(newReg, prevBand, curBand);

    if (newReg->rects != newReg->rects_buf)
    {
        if (newReg->num_rects <= RGN_DEFAULT_RECTS)
        {
            memcpy( newReg->rects_buf, newReg->rects, newReg->num_rects * sizeof(*newReg->rects) );
            free( newReg->rects );
            newReg->rects = newReg->rects_buf;
            newReg->size = RGN_DEFAULT_RECTS;
        }
        else if ((newReg->num_rects < (newReg->size / 2)) && (newReg->size > RGN_DEFAULT_RECTS))
        {
            new_size = newReg->num_rects;
            if ((new_rects = realloc( newReg->rects, sizeof(*newReg->rects) * new_size )))
            {
                newReg->rects = new_rects;
                newReg->size = new_size;
            }
        }
    }
    ret = 1;
done:
    if (old_rects != newReg->rects_buf) free( old_rects );
    return ret;
}

/* recalculate the extents of a region */
static void set_region_extents( struct region *region )
{
    struct rectangle *pRect, *pRectEnd;

    if (region->num_rects == 0)
    {
        region->extents.left = 0;
        region->extents.top = 0;
        region->extents.right = 0;
        region->extents.bottom = 0;
        return;
    }

    pRect = region->rects;
    pRectEnd = &pRect[region->num_rects - 1];

    region->extents.left = pRect->left;
    region->extents.top = pRect->top;
    region->extents.right = pRectEnd->right;
    region->extents.bottom = pRectEnd->bottom;

    while (pRect <= pRectEnd)
    {
        if (pRect->left < region->extents.left) region->extents.left = pRect->left;
        if (pRect->right > region->extents.right) region->extents.right = pRect->right;
        pRect++;
    }
}

/* handle an overlapping band for intersect_region */
static int intersect_overlapping( struct region *pReg,
                                  const struct rectangle *r1, const struct rectangle *r1End,
                                  const struct rectangle *r2, const struct rectangle *r2End,
                                  int top, int bottom )

{
    int left, right;

    while ((r1 != r1End) && (r2 != r2End))
    {
        left = max(r1->left, r2->left);
        right = min(r1->right, r2->right);

        if (left < right)
        {
            struct rectangle *rect = add_rect( pReg );
            if (!rect) return 0;
            rect->left = left;
            rect->top = top;
            rect->right = right;
            rect->bottom = bottom;
        }

        if (r1->right < r2->right) r1++;
        else if (r2->right < r1->right) r2++;
        else
        {
            r1++;
            r2++;
        }
    }
    return 1;
}

/* handle a non-overlapping band for subtract_region */
static int subtract_non_overlapping( struct region *pReg, const struct rectangle *r,
                                     const struct rectangle *rEnd, int top, int bottom )
{
    while (r != rEnd)
    {
        struct rectangle *rect = add_rect( pReg );
        if (!rect) return 0;
        rect->left = r->left;
        rect->top = top;
        rect->right = r->right;
        rect->bottom = bottom;
        r++;
    }
    return 1;
}

/* handle an overlapping band for subtract_region */
static int subtract_overlapping( struct region *pReg,
                                 const struct rectangle *r1, const struct rectangle *r1End,
                                 const struct rectangle *r2, const struct rectangle *r2End,
                                 int top, int bottom )
{
    int left = r1->left;

    while ((r1 != r1End) && (r2 != r2End))
    {
        if (r2->right <= left) r2++;
        else if (r2->left <= left)
        {
            left = r2->right;
            if (left >= r1->right)
            {
                r1++;
                if (r1 != r1End)
                    left = r1->left;
            }
            else r2++;
        }
        else if (r2->left < r1->right)
        {
            struct rectangle *rect = add_rect( pReg );
            if (!rect) return 0;
            rect->left = left;
            rect->top = top;
            rect->right = r2->left;
            rect->bottom = bottom;
            left = r2->right;
            if (left >= r1->right)
            {
                r1++;
                if (r1 != r1End)
                    left = r1->left;
            }
            else r2++;
        }
        else
        {
            if (r1->right > left)
            {
                struct rectangle *rect = add_rect( pReg );
                if (!rect) return 0;
                rect->left = left;
                rect->top = top;
                rect->right = r1->right;
                rect->bottom = bottom;
            }
            r1++;
            if (r1 != r1End)
                left = r1->left;
        }
    }

    while (r1 != r1End)
    {
        struct rectangle *rect = add_rect( pReg );
        if (!rect) return 0;
        rect->left = left;
        rect->top = top;
        rect->right = r1->right;
        rect->bottom = bottom;
        r1++;
        if (r1 != r1End) left = r1->left;
    }
    return 1;
}

/* handle a non-overlapping band for union_region */
static int union_non_overlapping( struct region *pReg, const struct rectangle *r,
                                  const struct rectangle *rEnd, int top, int bottom )
{
    while (r != rEnd)
    {
        struct rectangle *rect = add_rect( pReg );
        if (!rect) return 0;
        rect->left = r->left;
        rect->top = top;
        rect->right = r->right;
        rect->bottom = bottom;
        r++;
    }
    return 1;
}

/* handle an overlapping band for union_region */
static int union_overlapping( struct region *pReg,
                              const struct rectangle *r1, const struct rectangle *r1End,
                              const struct rectangle *r2, const struct rectangle *r2End,
                              int top, int bottom )
{
#define MERGERECT(r) \
    if ((pReg->num_rects != 0) &&  \
        (pReg->rects[pReg->num_rects-1].top == top) &&  \
        (pReg->rects[pReg->num_rects-1].bottom == bottom) &&  \
        (pReg->rects[pReg->num_rects-1].right >= r->left))  \
    {  \
        if (pReg->rects[pReg->num_rects-1].right < r->right)  \
        {  \
            pReg->rects[pReg->num_rects-1].right = r->right;  \
        }  \
    }  \
    else  \
    {  \
        struct rectangle *rect = add_rect( pReg ); \
        if (!rect) return 0; \
        rect->top = top;  \
        rect->bottom = bottom;  \
        rect->left = r->left;  \
        rect->right = r->right;  \
    }  \
    r++;

    while ((r1 != r1End) && (r2 != r2End))
    {
        if (r1->left < r2->left)
        {
            MERGERECT(r1);
        }
        else
        {
            MERGERECT(r2);
        }
    }

    if (r1 != r1End)
    {
        do
        {
            MERGERECT(r1);
        } while (r1 != r1End);
    }
    else while (r2 != r2End)
    {
        MERGERECT(r2);
    }
    return 1;
#undef MERGERECT
}


/* create an empty region */
struct region *create_empty_region(void)
{
    struct region *region;

    if (!(region = mem_alloc( sizeof(*region) ))) return NULL;
    region->rects = region->rects_buf;
    region->size = RGN_DEFAULT_RECTS;
    region->num_rects = 0;
    region->extents.left = 0;
    region->extents.top = 0;
    region->extents.right = 0;
    region->extents.bottom = 0;
    return region;
}

/* create a region from request data */
struct region *create_region_from_req_data( const void *data, data_size_t size )
{
    struct region *region;
    const struct rectangle *rects = data;
    int nb_rects = size / sizeof(struct rectangle);

    /* special case: empty region can be specified by a single all-zero rectangle */
    if (nb_rects == 1 && !memcmp( rects, &empty_rect, sizeof(empty_rect) )) nb_rects = 0;

    if (!validate_rectangles( rects, nb_rects ))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return NULL;
    }

    if (!(region = mem_alloc( sizeof(*region) ))) return NULL;

    if (nb_rects <= RGN_DEFAULT_RECTS)
    {
        region->rects = region->rects_buf;
        region->size = RGN_DEFAULT_RECTS;
    }
    else
    {
        if (!(region->rects = mem_alloc( nb_rects * sizeof(*region->rects) )))
        {
            free( region );
            return NULL;
        }
        region->size = nb_rects;
    }
    region->num_rects = nb_rects;
    memcpy( region->rects, rects, nb_rects * sizeof(*rects) );
    set_region_extents( region );
    return region;
}

/* free a region */
void free_region( struct region *region )
{
    if (region->rects != region->rects_buf) free( region->rects );
    free( region );
}

/* set region to a simple rectangle */
void set_region_rect( struct region *region, const struct rectangle *rect )
{
    if (!is_rect_empty( rect ))
    {
        region->num_rects = 1;
        region->rects[0] = region->extents = *rect;
    }
    else
    {
        region->num_rects = 0;
        region->extents = empty_rect;
    }
}

/* retrieve the region data for sending to the client */
struct rectangle *get_region_data( const struct region *region, data_size_t max_size, data_size_t *total_size )
{
    const struct rectangle *data = region->rects;

    if (!(*total_size = region->num_rects * sizeof(struct rectangle)))
    {
        /* return a single empty rect for empty regions */
        *total_size = sizeof(empty_rect);
        data = &empty_rect;
    }
    if (max_size >= *total_size) return memdup( data, *total_size );
    set_error( STATUS_BUFFER_OVERFLOW );
    return NULL;
}

/* retrieve the region data for sending to the client and free the region at the same time */
struct rectangle *get_region_data_and_free( struct region *region, data_size_t max_size, data_size_t *total_size )
{
    struct rectangle *ret;

    if (!(*total_size = region->num_rects * sizeof(struct rectangle)))
    {
        /* return a single empty rect for empty regions */
        *total_size = sizeof(empty_rect);
        if (max_size >= sizeof(empty_rect))
            ret = memdup( &empty_rect, sizeof(empty_rect) );
        else
        {
            set_error( STATUS_BUFFER_OVERFLOW );
            ret = NULL;
        }
        if (region->rects != region->rects_buf) free( region->rects );
    }
    else if (max_size < *total_size)
    {
        if (region->rects != region->rects_buf) free( region->rects );
        set_error( STATUS_BUFFER_OVERFLOW );
        ret = NULL;
    }
    else if (region->rects == region->rects_buf)
    {
        ret = memdup( region->rects, *total_size );
    }
    else
    {
        ret = region->rects;
    }

    free( region );
    return ret;
}

/* check if a given region is empty */
int is_region_empty( const struct region *region )
{
    return region->num_rects == 0;
}


/* checks if two regions are identical */
int is_region_equal( const struct region *region1, const struct region *region2 )
{
    int i;

    if (region1->num_rects != region2->num_rects) return 0;
    if (region1->num_rects == 0) return 1;
    if (!is_rect_equal( &region1->extents, &region2->extents )) return 0;
    for (i = 0; i < region1->num_rects; i++)
    {
        if (!is_rect_equal( &region1->rects[i], &region2->rects[i] )) return 0;
    }

    return 1;
}


/* get the extents rect of a region */
void get_region_extents( const struct region *region, struct rectangle *rect )
{
    *rect = region->extents;
}

/* add an offset to a region */
void offset_region( struct region *region, int x, int y )
{
    struct rectangle *rect, *end;

    if (!region->num_rects) return;
    for (rect = region->rects, end = rect + region->num_rects; rect < end; rect++)
        offset_rect( rect, x, y );
    offset_rect( &region->extents, x, y );
}

/* mirror a region relative to a window client rect */
void mirror_region( const struct rectangle *client_rect, struct region *region )
{
    int start, end, i, j;

    for (start = 0; start < region->num_rects; start = end + 1)
    {
        for (end = start; end < region->num_rects - 1; end++)
            if (region->rects[end + 1].top != region->rects[end].top) break;
        for (i = start, j = end; i < j; i++, j--)
        {
            struct rectangle rect = region->rects[j];
            region->rects[i] = region->rects[j];
            region->rects[j] = rect;
            mirror_rect( client_rect, &region->rects[j] );
            mirror_rect( client_rect, &region->rects[i] );
        }
        if (i == j) mirror_rect( client_rect, &region->rects[i] );
    }
    mirror_rect( client_rect, &region->extents );
}


/* scale a region for a given dpi factor */
void scale_region( struct region *region, unsigned int dpi_from, unsigned int dpi_to )
{
    struct rectangle *rect, *end;

    if (!region->num_rects) return;
    for (rect = region->rects, end = rect + region->num_rects; rect < end; rect++)
        scale_dpi_rect( rect, dpi_from, dpi_to );
    scale_dpi_rect( &region->extents, dpi_from, dpi_to );
}


/* make a copy of a region; returns dst or NULL on error */
struct region *copy_region( struct region *dst, const struct region *src )
{
    if (dst == src) return dst;

    if (dst->size < src->num_rects)
    {
        struct rectangle *rect;
        if (dst->rects == dst->rects_buf)
            rect = mem_alloc( src->num_rects * sizeof(*rect) );
        else
        {
            rect = realloc( dst->rects, src->num_rects * sizeof(*rect) );
            if (!rect) set_error( STATUS_NO_MEMORY );
        }
        if (!rect) return NULL;
        dst->rects = rect;
        dst->size = src->num_rects;
    }
    dst->num_rects = src->num_rects;
    dst->extents = src->extents;
    memcpy( dst->rects, src->rects, src->num_rects * sizeof(*dst->rects) );
    return dst;
}

/* compute the intersection of two regions into dst, which can be one of the source regions */
struct region *intersect_region( struct region *dst, const struct region *src1,
                                 const struct region *src2 )
{
    if (!src1->num_rects || !src2->num_rects || !EXTENTCHECK(&src1->extents, &src2->extents))
    {
        dst->num_rects = 0;
        dst->extents.left = 0;
        dst->extents.top = 0;
        dst->extents.right = 0;
        dst->extents.bottom = 0;
        return dst;
    }

    if (src1 == src2) return copy_region( dst, src1 );

    if ((src1->num_rects == 1) &&
        (src1->extents.left <= src2->extents.left) &&
        (src1->extents.top <= src2->extents.top) &&
        (src1->extents.right >= src2->extents.right) &&
        (src1->extents.bottom >= src2->extents.bottom))
        return copy_region( dst, src2 );

    if ((src2->num_rects == 1) &&
        (src2->extents.left <= src1->extents.left) &&
        (src2->extents.top <= src1->extents.top) &&
        (src2->extents.right >= src1->extents.right) &&
        (src2->extents.bottom >= src1->extents.bottom))
        return copy_region( dst, src1 );

    if (src1->num_rects == 1 && src2->num_rects == 1)
    {
        struct rectangle rect;
        rect.left   = max( src1->extents.left, src2->extents.left );
        rect.top    = max( src1->extents.top, src2->extents.top );
        rect.right  = min( src1->extents.right, src2->extents.right );
        rect.bottom = min( src1->extents.bottom, src2->extents.bottom );
        dst->num_rects = 1;
        dst->rects[0] = dst->extents = rect;
        return dst;
    }

    if (!region_op( dst, src1, src2, intersect_overlapping, NULL, NULL )) return NULL;
    set_region_extents( dst );
    return dst;
}

/* compute the subtraction of two regions into dst, which can be one of the source regions */
struct region *subtract_region( struct region *dst, const struct region *src1,
                                const struct region *src2 )
{
    if (!src1->num_rects || !src2->num_rects || !EXTENTCHECK(&src1->extents, &src2->extents))
        return copy_region( dst, src1 );

    if (src1 == src2 ||
        ((src2->num_rects == 1) &&
         (src2->extents.left <= src1->extents.left) &&
         (src2->extents.top <= src1->extents.top) &&
         (src2->extents.right >= src1->extents.right) &&
         (src2->extents.bottom >= src1->extents.bottom)))
    {
        dst->num_rects = 0;
        dst->extents = empty_rect;
        return dst;
    }

    if (src1->num_rects == 1 && src2->num_rects == 1)
    {
        struct rectangle r1 = src1->extents, r2 = src2->extents;
        struct rectangle rects[4];
        int mid_top = max( r1.top, r2.top );
        int mid_bot = min( r1.bottom, r2.bottom );
        int n = 0;

        if (r1.top < r2.top)
        {
            rects[n].left   = r1.left;
            rects[n].top    = r1.top;
            rects[n].right  = r1.right;
            rects[n].bottom = r2.top;
            n++;
        }
        if (r1.left < r2.left)
        {
            rects[n].left   = r1.left;
            rects[n].top    = mid_top;
            rects[n].right  = r2.left;
            rects[n].bottom = mid_bot;
            n++;
        }
        if (r2.right < r1.right)
        {
            rects[n].left   = r2.right;
            rects[n].top    = mid_top;
            rects[n].right  = r1.right;
            rects[n].bottom = mid_bot;
            n++;
        }
        if (r2.bottom < r1.bottom)
        {
            rects[n].left   = r1.left;
            rects[n].top    = r2.bottom;
            rects[n].right  = r1.right;
            rects[n].bottom = r1.bottom;
            n++;
        }

        if (dst->size < n)
        {
            struct rectangle *new_rects;
            if (dst->rects == dst->rects_buf)
                new_rects = mem_alloc( n * sizeof(*new_rects) );
            else
            {
                new_rects = realloc( dst->rects, n * sizeof(*new_rects) );
                if (!new_rects) set_error( STATUS_NO_MEMORY );
            }
            if (!new_rects) return NULL;
            dst->rects = new_rects;
            dst->size = n;
        }
        dst->num_rects = n;
        memcpy( dst->rects, rects, n * sizeof(*rects) );
        if (n == 1) dst->extents = rects[0];
        else set_region_extents( dst );
        return dst;
    }

    if (!region_op( dst, src1, src2, subtract_overlapping,
                    subtract_non_overlapping, NULL )) return NULL;
    set_region_extents( dst );
    return dst;
}

/* compute the union of two regions into dst, which can be one of the source regions */
struct region *union_region( struct region *dst, const struct region *src1,
                             const struct region *src2 )
{
    if (src1 == src2) return copy_region( dst, src1 );
    if (!src1->num_rects) return copy_region( dst, src2 );
    if (!src2->num_rects) return copy_region( dst, src1 );

    if ((src1->num_rects == 1) &&
        (src1->extents.left <= src2->extents.left) &&
        (src1->extents.top <= src2->extents.top) &&
        (src1->extents.right >= src2->extents.right) &&
        (src1->extents.bottom >= src2->extents.bottom))
        return copy_region( dst, src1 );

    if ((src2->num_rects == 1) &&
        (src2->extents.left <= src1->extents.left) &&
        (src2->extents.top <= src1->extents.top) &&
        (src2->extents.right >= src1->extents.right) &&
        (src2->extents.bottom >= src1->extents.bottom))
        return copy_region( dst, src2 );

    if (src1->num_rects == 1 && src2->num_rects == 1)
    {
        struct rectangle r1 = src1->extents, r2 = src2->extents;

        if (r1.left == r2.left && r1.right == r2.right &&
            r1.top <= r2.bottom && r2.top <= r1.bottom)
        {
            dst->num_rects = 1;
            dst->rects[0].left   = r1.left;
            dst->rects[0].top    = min( r1.top, r2.top );
            dst->rects[0].right  = r1.right;
            dst->rects[0].bottom = max( r1.bottom, r2.bottom );
            dst->extents = dst->rects[0];
            return dst;
        }
        if (r1.top == r2.top && r1.bottom == r2.bottom)
        {
            if (r1.left <= r2.right && r2.left <= r1.right)
            {
                dst->num_rects = 1;
                dst->rects[0].left   = min( r1.left, r2.left );
                dst->rects[0].top    = r1.top;
                dst->rects[0].right  = max( r1.right, r2.right );
                dst->rects[0].bottom = r1.bottom;
                dst->extents = dst->rects[0];
                return dst;
            }
            dst->num_rects = 2;
            if (r1.left < r2.left) { dst->rects[0] = r1; dst->rects[1] = r2; }
            else                   { dst->rects[0] = r2; dst->rects[1] = r1; }
            dst->extents.left   = dst->rects[0].left;
            dst->extents.top    = r1.top;
            dst->extents.right  = dst->rects[1].right;
            dst->extents.bottom = r1.bottom;
            return dst;
        }
        if (r1.bottom <= r2.top || r2.bottom <= r1.top)
        {
            dst->num_rects = 2;
            if (r1.top < r2.top) { dst->rects[0] = r1; dst->rects[1] = r2; }
            else                 { dst->rects[0] = r2; dst->rects[1] = r1; }
            dst->extents.left   = min( r1.left, r2.left );
            dst->extents.top    = dst->rects[0].top;
            dst->extents.right  = max( r1.right, r2.right );
            dst->extents.bottom = dst->rects[1].bottom;
            return dst;
        }
    }

    if (!region_op( dst, src1, src2, union_overlapping,
                    union_non_overlapping, union_non_overlapping )) return NULL;

    dst->extents.left = min(src1->extents.left, src2->extents.left);
    dst->extents.top = min(src1->extents.top, src2->extents.top);
    dst->extents.right = max(src1->extents.right, src2->extents.right);
    dst->extents.bottom = max(src1->extents.bottom, src2->extents.bottom);
    return dst;
}

/* compute the exclusive or of two regions into dst, which can be one of the source regions */
struct region *xor_region( struct region *dst, const struct region *src1,
                           const struct region *src2 )
{
    struct region tmp;

    if (src1 == src2)
    {
        dst->num_rects = 0;
        dst->extents = empty_rect;
        return dst;
    }
    if (!src1->num_rects) return copy_region( dst, src2 );
    if (!src2->num_rects) return copy_region( dst, src1 );

    tmp.rects = tmp.rects_buf;
    tmp.size = RGN_DEFAULT_RECTS;
    tmp.num_rects = 0;
    tmp.extents = empty_rect;

    if (!subtract_region( &tmp, src1, src2 ) ||
        !subtract_region( dst, src2, src1 ) ||
        !union_region( dst, dst, &tmp ))
        dst = NULL;

    if (tmp.rects != tmp.rects_buf) free( tmp.rects );
    return dst;
}

/* check if the given point is inside the region */
int point_in_region( struct region *region, int x, int y )
{
    const struct rectangle *ptr, *end;

    if (!region->num_rects) return 0;
    if (x < region->extents.left || x >= region->extents.right ||
        y < region->extents.top || y >= region->extents.bottom) return 0;
    if (region->num_rects == 1) return 1;

    for (ptr = region->rects, end = region->rects + region->num_rects; ptr < end; ptr++)
    {
        if (ptr->top > y) return 0;
        if (ptr->bottom <= y) continue;
        /* now we are in the correct band */
        if (ptr->left > x) return 0;
        if (ptr->right <= x) continue;
        return 1;
    }
    return 0;
}

/* check if the given rectangle is (at least partially) inside the region */
int rect_in_region( struct region *region, const struct rectangle *rect )
{
    const struct rectangle *ptr, *end;

    if (!region->num_rects || !EXTENTCHECK( &region->extents, rect )) return 0;
    if (region->num_rects == 1) return 1;

    for (ptr = region->rects, end = region->rects + region->num_rects; ptr < end; ptr++)
    {
        if (ptr->top >= rect->bottom) return 0;
        if (ptr->bottom <= rect->top) continue;
        if (ptr->left >= rect->right) continue;
        if (ptr->right <= rect->left) continue;
        return 1;
    }
    return 0;
}
