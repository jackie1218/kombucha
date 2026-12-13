/*
 * Microsoft Line Services 3.1 (msls31.dll)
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
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msls31);

typedef LONG LSERR;
typedef DWORD LSTFLOW;
typedef LONG LSCP;
typedef LONG LSDCP;

#define lserrNone                  0
#define lserrInvalidParameter    (-1)
#define lserrOutOfMemory         (-2)
#define lserrNullOutputParameter (-3)
#define lserrInvalidContext      (-4)
#define lserrInvalidLine         (-5)
#define lserrInvalidDnode        (-6)
#define lserrInvalidDeviceResolution (-7)
#define lserrInvalidJob          (-8)
#define lserrInvalidSubline      (-9)
#define lserrContextInUse        (-10)
#define lserrInvalidMethod       (-16)
#define lserrNotImplemented      (-200)

#define LS_MAGIC_CONTEXT  0x3a43534c /* "LSC:" */
#define LS_MAGIC_LINE     0x4e4c534c /* "LSLN" */
#define LS_MAGIC_SUBLINE  0x4c53534c /* "LSSL" */
#define LS_MAGIC_DNODE    0x4e44534c /* "LSDN" */

enum
{
    lstflowES = 0,
    lstflowEN = 1,
    lstflowSE = 2,
    lstflowSW = 3,
    lstflowWS = 4,
    lstflowWN = 5,
    lstflowNE = 6,
    lstflowNW = 7,
};

typedef struct
{
    LONG u;
    LONG v;
} POINTUV;

typedef struct
{
    LONG dxpInch;
    LONG dypInch;
    LONG dxrInch;
    LONG dyrInch;
} LSDEVRES;

typedef struct
{
    void *methods[23];
} LSIMETHODS;

struct ls_context
{
    DWORD magic;
    BOOL display_mode;
    BOOL is_equal_dev;
    LSDEVRES devres;
    LONG format_depth;
};

struct ls_line
{
    DWORD magic;
    struct ls_context *ctx;
    BOOL is_empty;
    LONG dup;
    LONG dur_incl_trailing;
    LONG dur_excl_trailing;
};

struct ls_subline
{
    DWORD magic;
    struct ls_context *ctx;
    LSTFLOW flow;
    BOOL is_empty;
    BOOL done_pres;
    BOOL done_display;
    LONG dup;
    LONG dur_trail;
    LONG dur_trail_pens;
    LONG num_dnodes;
    LSDCP visible_dcp;
};

struct ls_dnode
{
    DWORD magic;
    struct ls_context *ctx;
    LONG dup;
    LONG dvp_pen;
    LONG dup_pen;
    LONG dvr_pen;
    LONG dur_pen;
};

static BOOL valid_context(const struct ls_context *ctx)
{
    return ctx && ctx->magic == LS_MAGIC_CONTEXT;
}

static BOOL valid_line(const struct ls_line *line)
{
    return line && line->magic == LS_MAGIC_LINE;
}

static BOOL valid_subline(const struct ls_subline *subl)
{
    return subl && subl->magic == LS_MAGIC_SUBLINE;
}

static BOOL valid_dnode(const struct ls_dnode *dn)
{
    return dn && dn->magic == LS_MAGIC_DNODE;
}

/* Default stub method implementations for installed object handlers */
static LSERR WINAPI ls_obj_stub_method(void)
{
    return lserrNotImplemented;
}

static LSERR fill_default_lsimethods(LSIMETHODS *methods)
{
    unsigned int i;

    if (!methods) return lserrNullOutputParameter;
    for (i = 0; i < ARRAY_SIZE(methods->methods); i++)
        methods->methods[i] = (void *)ls_obj_stub_method;
    return lserrNone;
}

LONG WINAPI LsLwMultDivR(LONG a, LONG b, LONG c)
{
    INT64 prod, round_val, res;
    int neg;

    TRACE("(%ld, %ld, %ld)\n", a, b, c);
    if (!c) return 0;
    if (!a) return 0;
    if (b == c) return a;

    prod = (INT64)a * (INT64)b;
    round_val = (INT64)(c / 2);
    neg = ((a ^ b ^ c) < 0);
    if (neg)
        res = (prod - round_val) / c;
    else
        res = (prod + round_val) / c;
    return (LONG)res;
}

LSERR WINAPI LsPointXYFromPointUV(const POINT *pt_org, LSTFLOW flow, const POINTUV *pt_uv, POINT *pt_xy)
{
    LONG x, y;

    TRACE("(%p, %lu, %p, %p)\n", pt_org, flow, pt_uv, pt_xy);
    if (!pt_org || !pt_uv) return lserrInvalidParameter;
    if (!pt_xy) return lserrNullOutputParameter;

    switch (flow)
    {
    case lstflowES: x = pt_org->x + pt_uv->u; y = pt_org->y - pt_uv->v; break;
    case lstflowEN: x = pt_org->x + pt_uv->u; y = pt_org->y + pt_uv->v; break;
    case lstflowSE: x = pt_org->x + pt_uv->v; y = pt_org->y + pt_uv->u; break;
    case lstflowSW: x = pt_org->x - pt_uv->v; y = pt_org->y + pt_uv->u; break;
    case lstflowWS: x = pt_org->x - pt_uv->u; y = pt_org->y - pt_uv->v; break;
    case lstflowWN: x = pt_org->x - pt_uv->u; y = pt_org->y + pt_uv->v; break;
    case lstflowNE: x = pt_org->x + pt_uv->v; y = pt_org->y - pt_uv->u; break;
    case lstflowNW: x = pt_org->x - pt_uv->v; y = pt_org->y - pt_uv->u; break;
    default:
        return lserrInvalidParameter;
    }

    pt_xy->x = x;
    pt_xy->y = y;
    return lserrNone;
}

LSERR WINAPI LsPointUV2FromPointUV1(LSTFLOW flow1, const POINTUV *pt_org1, const POINTUV *pt_uv1,
        LSTFLOW flow2, POINTUV *pt_uv2)
{
    LONG du, dv, dx, dy;

    TRACE("(%lu, %p, %p, %lu, %p)\n", flow1, pt_org1, pt_uv1, flow2, pt_uv2);
    if (!pt_org1 || !pt_uv1 || flow1 > lstflowNW || flow2 > lstflowNW)
        return lserrInvalidParameter;
    if (!pt_uv2) return lserrNullOutputParameter;

    du = pt_uv1->u - pt_org1->u;
    dv = pt_uv1->v - pt_org1->v;

    switch (flow1)
    {
    case lstflowES: dx =  du; dy = -dv; break;
    case lstflowEN: dx =  du; dy =  dv; break;
    case lstflowSE: dx =  dv; dy =  du; break;
    case lstflowSW: dx = -dv; dy =  du; break;
    case lstflowWS: dx = -du; dy = -dv; break;
    case lstflowWN: dx = -du; dy =  dv; break;
    case lstflowNE: dx =  dv; dy = -du; break;
    case lstflowNW: dx = -dv; dy = -du; break;
    default: return lserrInvalidParameter;
    }

    switch (flow2)
    {
    case lstflowES: pt_uv2->u =  dx; pt_uv2->v = -dy; break;
    case lstflowEN: pt_uv2->u =  dx; pt_uv2->v =  dy; break;
    case lstflowSE: pt_uv2->u =  dy; pt_uv2->v =  dx; break;
    case lstflowSW: pt_uv2->u =  dy; pt_uv2->v = -dx; break;
    case lstflowWS: pt_uv2->u = -dx; pt_uv2->v = -dy; break;
    case lstflowWN: pt_uv2->u = -dx; pt_uv2->v =  dy; break;
    case lstflowNE: pt_uv2->u = -dy; pt_uv2->v =  dx; break;
    case lstflowNW: pt_uv2->u = -dy; pt_uv2->v = -dx; break;
    default: return lserrInvalidParameter;
    }

    return lserrNone;
}

LSERR WINAPI LsCreateContext(const void *info, void **out_ctx)
{
    struct ls_context *ctx;

    TRACE("(%p, %p)\n", info, out_ctx);
    if (!out_ctx) return lserrNullOutputParameter;
    *out_ctx = NULL;
    if (!info) return lserrInvalidParameter;

    ctx = calloc(1, sizeof(*ctx));
    if (!ctx) return lserrOutOfMemory;
    ctx->magic = LS_MAGIC_CONTEXT;
    *out_ctx = ctx;
    return lserrNone;
}

LSERR WINAPI LsDestroyContext(void *ctx_ptr)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p)\n", ctx);
    if (!valid_context(ctx)) return lserrInvalidContext;
    ctx->magic = 0;
    free(ctx);
    return lserrNone;
}

LSERR WINAPI LsSetDoc(void *ctx_ptr, BOOL display, BOOL is_equal_dev, const LSDEVRES *devres)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %d, %d, %p)\n", ctx, display, is_equal_dev, devres);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!devres) return lserrInvalidParameter;
    if (devres->dxpInch <= 0 || devres->dypInch <= 0 || devres->dxrInch <= 0 || devres->dyrInch <= 0)
        return lserrInvalidDeviceResolution;

    ctx->display_mode = display;
    ctx->is_equal_dev = is_equal_dev;
    ctx->devres = *devres;
    return lserrNone;
}

LSERR WINAPI LsSetBreaking(void *ctx_ptr, const void *brk_info, DWORD count, const void *brk_classes, DWORD class_count)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %p, %lu, %p, %lu)\n", ctx, brk_info, count, brk_classes, class_count);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsSetCompression(void *ctx_ptr, DWORD priority_max, DWORD mod_count, const void *mod_info,
        const void *classes, DWORD class_count)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %lu, %lu, %p, %p, %lu)\n", ctx, priority_max, mod_count, mod_info, classes, class_count);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsSetExpansion(void *ctx_ptr, DWORD exp_count, const void *exp_info, const void *classes, DWORD class_count)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %lu, %p, %p, %lu)\n", ctx, exp_count, exp_info, classes, class_count);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsSetModWidthPairs(void *ctx_ptr, DWORD pair_count, const void *pairs, const void *classes, DWORD class_count)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %lu, %p, %p, %lu)\n", ctx, pair_count, pairs, classes, class_count);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsGetHihLsimethods(LSIMETHODS *methods)
{
    TRACE("(%p)\n", methods);
    return fill_default_lsimethods(methods);
}

LSERR WINAPI LsGetReverseLsimethods(LSIMETHODS *methods)
{
    TRACE("(%p)\n", methods);
    return fill_default_lsimethods(methods);
}

LSERR WINAPI LsGetRubyLsimethods(LSIMETHODS *methods)
{
    TRACE("(%p)\n", methods);
    return fill_default_lsimethods(methods);
}

LSERR WINAPI LsGetTatenakayokoLsimethods(LSIMETHODS *methods)
{
    TRACE("(%p)\n", methods);
    return fill_default_lsimethods(methods);
}

LSERR WINAPI LsGetWarichuLsimethods(LSIMETHODS *methods)
{
    TRACE("(%p)\n", methods);
    return fill_default_lsimethods(methods);
}

LSERR WINAPI LsCreateLine(void *ctx_ptr, LSCP cp_first, LONG dur_column, const void *break_rec_in,
        DWORD break_rec_count, void *break_rec_out, DWORD break_rec_out_max, DWORD *break_rec_out_count,
        void *lslinfo, void **out_line)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld, %ld, %p, %lu, %p, %lu, %p, %p, %p): stub\n",
            ctx, cp_first, dur_column, break_rec_in, break_rec_count,
            break_rec_out, break_rec_out_max, break_rec_out_count, lslinfo, out_line);
    if (out_line) *out_line = NULL;
    if (break_rec_out_count) *break_rec_out_count = 0;
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!out_line || !lslinfo) return lserrNullOutputParameter;
    return lserrNotImplemented;
}

LSERR WINAPI LsDestroyLine(void *ctx_ptr, void *line_ptr)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_line *line = line_ptr;

    TRACE("(%p, %p)\n", ctx, line);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_line(line)) return lserrInvalidLine;
    line->magic = 0;
    free(line);
    return lserrNone;
}

LSERR WINAPI LsDisplayLine(void *line_ptr, const POINT *pt_start, UINT display_mode, const RECT *clip_rect)
{
    struct ls_line *line = line_ptr;

    FIXME("(%p, %p, %u, %p): stub\n", line, pt_start, display_mode, clip_rect);
    if (!valid_line(line)) return lserrInvalidLine;
    return lserrNotImplemented;
}

LSERR WINAPI LsEnumLine(void *line_ptr, BOOL reverse_order, BOOL geometry_needed, const POINT *pt_start)
{
    struct ls_line *line = line_ptr;

    FIXME("(%p, %d, %d, %p): stub\n", line, reverse_order, geometry_needed, pt_start);
    if (!valid_line(line)) return lserrInvalidLine;
    return lserrNotImplemented;
}

LSERR WINAPI LsModifyLineHeight(void *ctx_ptr, void *line_ptr, LONG dvp_above, LONG dvp_ascent,
        LONG dvp_descent, LONG dvp_below)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_line *line = line_ptr;

    FIXME("(%p, %p, %ld, %ld, %ld, %ld): stub\n", ctx, line, dvp_above, dvp_ascent, dvp_descent, dvp_below);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_line(line)) return lserrInvalidLine;
    return lserrNone;
}

LSERR WINAPI LsQueryFLineEmpty(void *line_ptr, BOOL *is_empty)
{
    struct ls_line *line = line_ptr;

    TRACE("(%p, %p)\n", line, is_empty);
    if (!valid_line(line)) return lserrInvalidLine;
    if (!is_empty) return lserrNullOutputParameter;
    *is_empty = line->is_empty;
    return lserrNone;
}

LSERR WINAPI LsQueryLineDup(void *line_ptr, LONG *up_start_autonum, LONG *up_lim_autonum,
        LONG *up_start_text, LONG *up_start_trailing, LONG *up_lim_line)
{
    struct ls_line *line = line_ptr;

    TRACE("(%p, %p, %p, %p, %p, %p)\n", line, up_start_autonum, up_lim_autonum,
            up_start_text, up_start_trailing, up_lim_line);
    if (!valid_line(line)) return lserrInvalidLine;
    if (up_start_autonum) *up_start_autonum = 0;
    if (up_lim_autonum) *up_lim_autonum = 0;
    if (up_start_text) *up_start_text = 0;
    if (up_start_trailing) *up_start_trailing = line->dup;
    if (up_lim_line) *up_lim_line = line->dup;
    return lserrNone;
}

LSERR WINAPI LsGetLineDur(void *ctx_ptr, void *line_ptr, LONG *dur_incl_trailing, LONG *dur_excl_trailing)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_line *line = line_ptr;

    TRACE("(%p, %p, %p, %p)\n", ctx, line, dur_incl_trailing, dur_excl_trailing);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_line(line)) return lserrInvalidLine;
    if (dur_incl_trailing) *dur_incl_trailing = line->dur_incl_trailing;
    if (dur_excl_trailing) *dur_excl_trailing = line->dur_excl_trailing;
    return lserrNone;
}

LSERR WINAPI LsGetMinDurBreaks(void *ctx_ptr, void *line_ptr, LONG *dur_min_incl, LONG *dur_min_excl)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_line *line = line_ptr;

    TRACE("(%p, %p, %p, %p)\n", ctx, line, dur_min_incl, dur_min_excl);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_line(line)) return lserrInvalidLine;
    if (dur_min_incl) *dur_min_incl = line->dur_incl_trailing;
    if (dur_min_excl) *dur_min_excl = line->dur_excl_trailing;
    return lserrNone;
}

LSERR WINAPI LsQueryLineCpPpoint(void *line_ptr, LSCP cp, DWORD depth_max, void *qout,
        DWORD *actual_depth, void *text_cell)
{
    struct ls_line *line = line_ptr;

    FIXME("(%p, %ld, %lu, %p, %p, %p): stub\n", line, cp, depth_max, qout, actual_depth, text_cell);
    if (actual_depth) *actual_depth = 0;
    if (!valid_line(line)) return lserrInvalidLine;
    return lserrNotImplemented;
}

LSERR WINAPI LsQueryLinePointPcp(void *line_ptr, const POINTUV *pt, DWORD depth_max, void *qout,
        DWORD *actual_depth, void *text_cell)
{
    struct ls_line *line = line_ptr;

    FIXME("(%p, %p, %lu, %p, %p, %p): stub\n", line, pt, depth_max, qout, actual_depth, text_cell);
    if (actual_depth) *actual_depth = 0;
    if (!valid_line(line)) return lserrInvalidLine;
    return lserrNotImplemented;
}

LSERR WINAPI LsQueryTextCellDetails(void *line_ptr, const void *cell_ref, LSCP cp, DWORD char_count,
        DWORD glyph_count, void *chars, void *glyphs, void *widths, void *offsets, void *props)
{
    struct ls_line *line = line_ptr;

    FIXME("(%p, %p, %ld, %lu, %lu, %p, %p, %p, %p, %p): stub\n",
            line, cell_ref, cp, char_count, glyph_count, chars, glyphs, widths, offsets, props);
    if (!valid_line(line)) return lserrInvalidLine;
    if (!cell_ref) return lserrInvalidParameter;
    return lserrNotImplemented;
}

LSERR WINAPI LsCreateSubline(void *ctx_ptr, LSCP cp_first, LONG dur_column, LSTFLOW flow, BOOL cont)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld, %ld, %lu, %d): stub\n", ctx, cp_first, dur_column, flow, cont);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsDestroySubline(void *subl_ptr)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p)\n", subl);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    subl->magic = 0;
    free(subl);
    return lserrNone;
}

LSERR WINAPI LsFinishCurrentSubline(void *ctx_ptr, void **out_subl)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %p): stub\n", ctx, out_subl);
    if (out_subl) *out_subl = NULL;
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!out_subl) return lserrNullOutputParameter;
    return lserrNotImplemented;
}

LSERR WINAPI LsAppendRunToCurrentSubline(void *ctx_ptr, const void *run_info, const void *obj_dim,
        LONG dur, void *res, void **out_dnode)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %p, %p, %ld, %p, %p): stub\n", ctx, run_info, obj_dim, dur, res, out_dnode);
    if (out_dnode) *out_dnode = NULL;
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsFetchAppendToCurrentSubline(void *ctx_ptr, const void *esc, DWORD esc_count,
        const void *stop_chars, DWORD stop_count, void *res, void *end_res, void *cp_lim, void *dnode)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %p, %lu, %p, %lu, %p, %p, %p, %p): stub\n",
            ctx, esc, esc_count, stop_chars, stop_count, res, end_res, cp_lim, dnode);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsFetchAppendToCurrentSublineResume(void *ctx_ptr, const void *break_rec, DWORD break_count,
        const void *esc, DWORD esc_count, const void *stop_chars, DWORD stop_count,
        void *res, void *end_res, void *cp_lim, void *dnode)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %p, %lu, %p, %lu, %p, %lu, %p, %p, %p, %p): stub\n",
            ctx, break_rec, break_count, esc, esc_count, stop_chars, stop_count, res, end_res, cp_lim, dnode);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsResetRMInCurrentSubline(void *ctx_ptr, LONG dur_column)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %ld)\n", ctx, dur_column);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsDisplaySubline(void *subl_ptr, const POINT *pt_start, UINT display_mode, const RECT *clip_rect)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %p, %u, %p): stub\n", subl, pt_start, display_mode, clip_rect);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNotImplemented;
}

LSERR WINAPI LsEnumSubline(void *subl_ptr, BOOL reverse_order, BOOL geometry_needed, const POINT *pt_start)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %d, %d, %p): stub\n", subl, reverse_order, geometry_needed, pt_start);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNotImplemented;
}

LSERR WINAPI LsCompressSubline(void *subl_ptr, LONG kashida, LONG dur_target)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %ld, %ld): stub\n", subl, kashida, dur_target);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNone;
}

LSERR WINAPI LsExpandSubline(void *subl_ptr, LONG kashida, LONG dur_target)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %ld, %ld): stub\n", subl, kashida, dur_target);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNone;
}

LSERR WINAPI LsSqueezeSubline(void *subl_ptr, LONG dur_target, BOOL *successful, LONG *dur_actual)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %ld, %p, %p): stub\n", subl, dur_target, successful, dur_actual);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (successful) *successful = FALSE;
    if (dur_actual) *dur_actual = 0;
    return lserrNone;
}

LSERR WINAPI LsTruncateSubline(void *subl_ptr, LONG dur_target, LSCP *cp_trunc)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %ld, %p): stub\n", subl, dur_target, cp_trunc);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!cp_trunc) return lserrNullOutputParameter;
    *cp_trunc = 0;
    return lserrNone;
}

LSERR WINAPI LsFindNextBreakSubline(void *subl_ptr, BOOL first_on_line, LSCP cp_trunc, LONG dur_target,
        BOOL *successful, LSCP *cp_break, void *obj_dim, DWORD *brk_cond)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %d, %ld, %ld, %p, %p, %p, %p): stub\n",
            subl, first_on_line, cp_trunc, dur_target, successful, cp_break, obj_dim, brk_cond);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (successful) *successful = FALSE;
    return lserrNone;
}

LSERR WINAPI LsFindPrevBreakSubline(void *subl_ptr, BOOL first_on_line, LSCP cp_trunc, LONG dur_target,
        BOOL *successful, LSCP *cp_break, void *obj_dim, DWORD *brk_cond)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %d, %ld, %ld, %p, %p, %p, %p): stub\n",
            subl, first_on_line, cp_trunc, dur_target, successful, cp_break, obj_dim, brk_cond);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (successful) *successful = FALSE;
    return lserrNone;
}

LSERR WINAPI LsForceBreakSubline(void *subl_ptr, BOOL first_on_line, LSCP cp_trunc,
        LSCP *cp_break, void *obj_dim, DWORD *brk_cond, void *pos_in_chunk)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %d, %ld, %p, %p, %p, %p): stub\n",
            subl, first_on_line, cp_trunc, cp_break, obj_dim, brk_cond, pos_in_chunk);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNotImplemented;
}

LSERR WINAPI LsSetBreakSubline(void *subl_ptr, DWORD brk_just, DWORD count, void *break_rec, DWORD *actual_count)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %lu, %lu, %p, %p): stub\n", subl, brk_just, count, break_rec, actual_count);
    if (actual_count) *actual_count = 0;
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNone;
}

LSERR WINAPI LsMatchPresSubline(void *subl_ptr)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p)\n", subl);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    subl->done_pres = TRUE;
    return lserrNone;
}

LSERR WINAPI LsGetSpecialEffectsSubline(void *subl_ptr, UINT *effects)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, effects);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!effects) return lserrNullOutputParameter;
    *effects = 0;
    return lserrNone;
}

LSERR WINAPI LsQueryCpPpointSubline(void *subl_ptr, LSCP cp, DWORD depth_max, void *qout,
        DWORD *actual_depth, void *text_cell)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %ld, %lu, %p, %p, %p): stub\n", subl, cp, depth_max, qout, actual_depth, text_cell);
    if (actual_depth) *actual_depth = 0;
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNotImplemented;
}

LSERR WINAPI LsQueryPointPcpSubline(void *subl_ptr, const POINTUV *pt, DWORD depth_max, void *qout,
        DWORD *actual_depth, void *text_cell)
{
    struct ls_subline *subl = subl_ptr;

    FIXME("(%p, %p, %lu, %p, %p, %p): stub\n", subl, pt, depth_max, qout, actual_depth, text_cell);
    if (actual_depth) *actual_depth = 0;
    if (!valid_subline(subl)) return lserrInvalidSubline;
    return lserrNotImplemented;
}

LSERR WINAPI LssbFDoneDisplay(void *subl_ptr, BOOL *done)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, done);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!done) return lserrNullOutputParameter;
    *done = subl->done_display;
    return lserrNone;
}

LSERR WINAPI LssbFDonePresSubline(void *subl_ptr, BOOL *done)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, done);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!done) return lserrNullOutputParameter;
    *done = subl->done_pres;
    return lserrNone;
}

LSERR WINAPI LssbFIsSublineEmpty(void *subl_ptr, BOOL *is_empty)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, is_empty);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!is_empty) return lserrNullOutputParameter;
    *is_empty = subl->is_empty;
    return lserrNone;
}

LSERR WINAPI LssbGetDupSubline(void *subl_ptr, LSTFLOW *flow, LONG *dup)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p, %p)\n", subl, flow, dup);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (flow) *flow = subl->flow;
    if (dup) *dup = subl->dup;
    return lserrNone;
}

LSERR WINAPI LssbGetDurTrailInSubline(void *subl_ptr, LONG *dur_trail)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, dur_trail);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!dur_trail) return lserrNullOutputParameter;
    *dur_trail = subl->dur_trail;
    return lserrNone;
}

LSERR WINAPI LssbGetDurTrailWithPensInSubline(void *subl_ptr, LONG *dur_trail)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, dur_trail);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!dur_trail) return lserrNullOutputParameter;
    *dur_trail = subl->dur_trail_pens;
    return lserrNone;
}

LSERR WINAPI LssbGetNumberDnodesInSubline(void *subl_ptr, DWORD *count)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, count);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!count) return lserrNullOutputParameter;
    *count = subl->num_dnodes;
    return lserrNone;
}

LSERR WINAPI LssbGetObjDimSubline(void *subl_ptr, LSTFLOW *flow, void *obj_dim)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p, %p)\n", subl, flow, obj_dim);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (flow) *flow = subl->flow;
    if (obj_dim) memset(obj_dim, 0, 20);
    return lserrNone;
}

LSERR WINAPI LssbGetPlsrunsFromSubline(void *subl_ptr, DWORD count, void **plsruns)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %lu, %p)\n", subl, count, plsruns);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (plsruns && count) memset(plsruns, 0, count * sizeof(void *));
    return lserrNone;
}

LSERR WINAPI LssbGetVisibleDcpInSubline(void *subl_ptr, LSDCP *dcp)
{
    struct ls_subline *subl = subl_ptr;

    TRACE("(%p, %p)\n", subl, dcp);
    if (!valid_subline(subl)) return lserrInvalidSubline;
    if (!dcp) return lserrNullOutputParameter;
    *dcp = subl->visible_dcp;
    return lserrNone;
}

LSERR WINAPI LsdnDistribute(void *ctx_ptr, void *dn_first, void *dn_last, LONG dup_to_dist)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %p, %p, %ld): stub\n", ctx, dn_first, dn_last, dup_to_dist);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn_first) || !valid_dnode(dn_last)) return lserrInvalidDnode;
    return lserrNone;
}

LSERR WINAPI LsdnFinishByOneChar(void *ctx_ptr, LSDCP dcp, WCHAR ch, const void *chp, void *plsrun, const void *obj_dim)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld, %#x, %p, %p, %p): stub\n", ctx, dcp, ch, chp, plsrun, obj_dim);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsdnFinishByPen(void *ctx_ptr, LSDCP dcp, void *plsrun, void *dobj, LONG dur, LONG dvr, LONG dvp)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld, %p, %p, %ld, %ld, %ld): stub\n", ctx, dcp, plsrun, dobj, dur, dvr, dvp);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsdnFinishBySubline(void *ctx_ptr, LSDCP dcp, void *subl_ptr)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld, %p): stub\n", ctx, dcp, subl_ptr);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_subline(subl_ptr)) return lserrInvalidSubline;
    return lserrNotImplemented;
}

LSERR WINAPI LsdnFinishDelete(void *ctx_ptr, LSDCP dcp)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld): stub\n", ctx, dcp);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsdnFinishDeleteAll(void *ctx_ptr, LSDCP dcp)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld): stub\n", ctx, dcp);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsdnFinishRegular(void *ctx_ptr, LSDCP dcp, void *plsrun, const void *chp, void *dobj, const void *obj_dim)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld, %p, %p, %p, %p): stub\n", ctx, dcp, plsrun, chp, dobj, obj_dim);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsdnFinishRegularAddAdvancePen(void *ctx_ptr, LSDCP dcp, void *plsrun, const void *chp,
        void *dobj, const void *obj_dim, LONG dur, LONG dvr, LONG dvp)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %ld, %p, %p, %p, %p, %ld, %ld, %ld): stub\n",
            ctx, dcp, plsrun, chp, dobj, obj_dim, dur, dvr, dvp);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNotImplemented;
}

LSERR WINAPI LsdnGetCurTabInfo(void *ctx_ptr, void *tab_info)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %p)\n", ctx, tab_info);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!tab_info) return lserrNullOutputParameter;
    return lserrNotImplemented;
}

LSERR WINAPI LsdnGetDup(void *ctx_ptr, void *dn_ptr, LONG *dup)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_dnode *dn = dn_ptr;

    TRACE("(%p, %p, %p)\n", ctx, dn, dup);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn)) return lserrInvalidDnode;
    if (!dup) return lserrNullOutputParameter;
    *dup = dn->dup;
    return lserrNone;
}

LSERR WINAPI LsdnGetFormatDepth(void *ctx_ptr, DWORD *depth)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %p)\n", ctx, depth);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!depth) return lserrNullOutputParameter;
    *depth = ctx->format_depth;
    return lserrNone;
}

LSERR WINAPI LsdnModifyParaEnding(void *ctx_ptr, DWORD end_res)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %lu)\n", ctx, end_res);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsdnQueryObjDimRange(void *ctx_ptr, void *dn_first, void *dn_last, void *obj_dim)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %p, %p, %p)\n", ctx, dn_first, dn_last, obj_dim);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn_first) || !valid_dnode(dn_last)) return lserrInvalidDnode;
    if (!obj_dim) return lserrNullOutputParameter;
    memset(obj_dim, 0, 20);
    return lserrNone;
}

LSERR WINAPI LsdnQueryPenNode(void *ctx_ptr, void *dn_ptr, LONG *dvp, LONG *dup, LONG *dvr)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_dnode *dn = dn_ptr;

    TRACE("(%p, %p, %p, %p, %p)\n", ctx, dn, dvp, dup, dvr);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn)) return lserrInvalidDnode;
    if (dvp) *dvp = dn->dvp_pen;
    if (dup) *dup = dn->dup_pen;
    if (dvr) *dvr = dn->dvr_pen;
    return lserrNone;
}

LSERR WINAPI LsdnResetObjDim(void *ctx_ptr, void *dn_ptr, const void *obj_dim)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %p, %p)\n", ctx, dn_ptr, obj_dim);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn_ptr)) return lserrInvalidDnode;
    return lserrNone;
}

LSERR WINAPI LsdnResetPenNode(void *ctx_ptr, void *dn_ptr, LONG dvp, LONG dup, LONG dvr)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_dnode *dn = dn_ptr;

    TRACE("(%p, %p, %ld, %ld, %ld)\n", ctx, dn, dvp, dup, dvr);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn)) return lserrInvalidDnode;
    dn->dvp_pen = dvp;
    dn->dup_pen = dup;
    dn->dvr_pen = dvr;
    return lserrNone;
}

LSERR WINAPI LsdnResolvePrevTab(void *ctx_ptr)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p)\n", ctx);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsdnSetAbsBaseLine(void *ctx_ptr, LONG baseline)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p, %ld)\n", ctx, baseline);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsdnSetRigidDup(void *ctx_ptr, void *dn_ptr, LONG dup)
{
    struct ls_context *ctx = ctx_ptr;
    struct ls_dnode *dn = dn_ptr;

    TRACE("(%p, %p, %ld)\n", ctx, dn, dup);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn)) return lserrInvalidDnode;
    dn->dup = dup;
    return lserrNone;
}

LSERR WINAPI LsdnSkipCurTab(void *ctx_ptr)
{
    struct ls_context *ctx = ctx_ptr;

    TRACE("(%p)\n", ctx);
    if (!valid_context(ctx)) return lserrInvalidContext;
    return lserrNone;
}

LSERR WINAPI LsdnSubmitSublines(void *ctx_ptr, void *dn_ptr, DWORD count, DWORD flags,
        void **sublines, BOOL use_for_just, BOOL use_for_comp, BOOL use_for_display, BOOL use_for_decimal_tab)
{
    struct ls_context *ctx = ctx_ptr;

    FIXME("(%p, %p, %lu, %#lx, %p, %d, %d, %d, %d): stub\n",
            ctx, dn_ptr, count, flags, sublines, use_for_just, use_for_comp, use_for_display, use_for_decimal_tab);
    if (!valid_context(ctx)) return lserrInvalidContext;
    if (!valid_dnode(dn_ptr)) return lserrInvalidDnode;
    return lserrNone;
}
