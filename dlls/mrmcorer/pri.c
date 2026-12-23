/*
 * WinRT Modern Resource Technology (mrmcorer.dll) PRI parser, store & qualifier scoring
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

#include <wctype.h>
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mrmcorer);

/* ==== Built-in qualifier names ==== */
static const WCHAR *const qual_type_names[MRM_QUAL_COUNT] =
{
    L"Language",
    L"Contrast",
    L"Scale",
    L"HomeRegion",
    L"TargetSize",
    L"LayoutDirection",
    L"Theme",
    L"AlternateForm",
    L"DXFeatureLevel",
    L"Configuration",
    L"DeviceFamily",
    L"Custom",
};

const WCHAR *mrm_qualifier_type_name(UINT16 type)
{
    if (type < MRM_QUAL_COUNT) return qual_type_names[type];
    return L"Custom";
}

BOOL mrm_is_not_found_hr(HRESULT hr)
{
    return hr == HRESULT_FROM_WIN32(ERROR_MRM_NO_CANDIDATE) ||
           hr == HRESULT_FROM_WIN32(ERROR_MRM_NO_MATCH_OR_DEFAULT_CANDIDATE) ||
           hr == HRESULT_FROM_WIN32(ERROR_MRM_NAMED_RESOURCE_NOT_FOUND) ||
           hr == HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND) ||
           hr == HRESULT_FROM_WIN32(ERROR_NOT_READY);
}

/* ==== Bounds-checked little-endian binary reader ==== */
struct pri_reader
{
    const BYTE *base;
    SIZE_T size;
    SIZE_T pos;
};

static inline void pri_reader_init(struct pri_reader *r, const BYTE *base, SIZE_T size)
{
    r->base = base;
    r->size = size;
    r->pos = 0;
}

static inline BOOL pri_read_bytes(struct pri_reader *r, void *dst, SIZE_T n)
{
    if (n > r->size - r->pos) return FALSE;
    if (n && dst) memcpy(dst, r->base + r->pos, n);
    r->pos += n;
    return TRUE;
}

static inline BOOL pri_read_u8(struct pri_reader *r, BYTE *v)
{
    return pri_read_bytes(r, v, 1);
}

static inline BOOL pri_read_u16(struct pri_reader *r, UINT16 *v)
{
    BYTE b[2];
    if (!pri_read_bytes(r, b, 2)) return FALSE;
    *v = (UINT16)((UINT16)b[0] | ((UINT16)b[1] << 8));
    return TRUE;
}

static inline BOOL pri_read_u32(struct pri_reader *r, UINT32 *v)
{
    BYTE b[4];
    if (!pri_read_bytes(r, b, 4)) return FALSE;
    *v = (UINT32)b[0] | ((UINT32)b[1] << 8) | ((UINT32)b[2] << 16) | ((UINT32)b[3] << 24);
    return TRUE;
}

static inline BOOL pri_skip(struct pri_reader *r, SIZE_T n)
{
    if (n > r->size - r->pos) return FALSE;
    r->pos += n;
    return TRUE;
}

static inline BOOL pri_align4(struct pri_reader *r)
{
    SIZE_T rem = r->pos & 3;
    if (!rem) return TRUE;
    return pri_skip(r, 4 - rem);
}

static BOOL sec_tag_equals(const char tag[16], const char *expected)
{
    size_t elen = strlen(expected);
    size_t tlen = 16;

    while (tlen > 0 && (tag[tlen - 1] == '\0' || tag[tlen - 1] == ' ')) tlen--;
    return tlen == elen && !memcmp(tag, expected, elen);
}

/* ==== Candidate memory management ==== */
void pri_candidate_free_fields(struct pri_candidate *cand)
{
    UINT32 i;
    if (!cand) return;
    free(cand->value_str);
    free(cand->data);
    free(cand->pri_dir);
    for (i = 0; i < cand->num_qualifiers; i++)
        free(cand->qualifiers[i].value);
    free(cand->qualifiers);
    memset(cand, 0, sizeof(*cand));
}

HRESULT pri_candidate_clone(const struct pri_candidate *src, struct pri_candidate *dst)
{
    UINT32 i;
    memset(dst, 0, sizeof(*dst));
    dst->kind = src->kind;
    dst->decl_order = src->decl_order;
    if (src->value_str && !(dst->value_str = wcsdup(src->value_str))) goto oom;
    if (src->pri_dir && !(dst->pri_dir = wcsdup(src->pri_dir))) goto oom;
    if (src->data && src->data_len)
    {
        if (!(dst->data = malloc(src->data_len))) goto oom;
        memcpy(dst->data, src->data, src->data_len);
        dst->data_len = src->data_len;
    }
    if (src->num_qualifiers)
    {
        if (!(dst->qualifiers = calloc(src->num_qualifiers, sizeof(*dst->qualifiers)))) goto oom;
        dst->num_qualifiers = src->num_qualifiers;
        for (i = 0; i < src->num_qualifiers; i++)
        {
            dst->qualifiers[i].type = src->qualifiers[i].type;
            dst->qualifiers[i].priority = src->qualifiers[i].priority;
            dst->qualifiers[i].fallback_score = src->qualifiers[i].fallback_score;
            if (src->qualifiers[i].value && !(dst->qualifiers[i].value = wcsdup(src->qualifiers[i].value)))
                goto oom;
        }
    }
    return S_OK;
oom:
    pri_candidate_free_fields(dst);
    return E_OUTOFMEMORY;
}

void pri_loaded_file_free(struct pri_loaded_file *file)
{
    UINT32 m, i, c;
    if (!file) return;
    for (m = 0; m < file->num_maps; m++)
    {
        struct pri_resource_map *rm = &file->maps[m];
        free(rm->simple_name);
        free(rm->unique_name);
        for (i = 0; i < rm->num_items; i++)
        {
            free(rm->items[i].name);
            for (c = 0; c < rm->items[i].num_candidates; c++)
                pri_candidate_free_fields(&rm->items[i].candidates[c]);
            free(rm->items[i].candidates);
        }
        free(rm->items);
        free(rm->item_buckets);
    }
    free(file->maps);
    free(file->file_path);
    free(file->pri_dir);
    free(file);
}

/* ==== Intermediate parsed section structs ==== */
struct raw_section
{
    char section_id[16];
    const BYTE *payload;
    SIZE_T payload_size;
};

struct parsed_decn
{
    UINT16 num_base_qualifiers;
    UINT16 num_qualifiers;
    UINT16 num_qualifier_sets;
    UINT16 num_decisions;
    UINT16 num_index_entries;
    UINT16 data_length_chars;
    struct { UINT16 first_qset_pos, num_qsets; } *decisions;
    struct { UINT16 first_qual_pos, num_quals; } *qsets;
    struct { UINT16 base_idx, priority, fallback_x1000; } *quals;
    struct { UINT16 qual_type; UINT16 val_off; BOOL is_empty; } *base_quals;
    UINT16 *indices;
    WCHAR *pool;
};

struct parsed_hschema
{
    WCHAR *unique_name;
    WCHAR *simple_name;
    UINT32 major_ver, minor_ver, checksum, num_scopes, num_items;
    WCHAR **item_paths; /* [num_items] */
};

struct parsed_dataitem
{
    UINT16 num_small;
    UINT16 num_large;
    UINT32 raw_size;
    struct { UINT32 off, len; } *spans; /* num_small + num_large */
    const BYTE *raw_data;
};

static void parsed_decn_free(struct parsed_decn *d)
{
    if (!d) return;
    free(d->decisions);
    free(d->qsets);
    free(d->quals);
    free(d->base_quals);
    free(d->indices);
    free(d->pool);
    memset(d, 0, sizeof(*d));
}

static void parsed_hschema_free(struct parsed_hschema *s)
{
    UINT32 i;
    if (!s) return;
    free(s->unique_name);
    free(s->simple_name);
    if (s->item_paths)
    {
        for (i = 0; i < s->num_items; i++) free(s->item_paths[i]);
        free(s->item_paths);
    }
    memset(s, 0, sizeof(*s));
}

static void parsed_dataitem_free(struct parsed_dataitem *di)
{
    if (!di) return;
    free(di->spans);
    memset(di, 0, sizeof(*di));
}

/* Parse [mrm_decn_info] per spec §3.4.2.2 */
static HRESULT parse_decn_section(const struct raw_section *sec, struct parsed_decn *out)
{
    struct pri_reader r;
    UINT32 i;

    memset(out, 0, sizeof(*out));
    pri_reader_init(&r, sec->payload, sec->payload_size);

    if (!pri_read_u16(&r, &out->num_base_qualifiers) ||
        !pri_read_u16(&r, &out->num_qualifiers) ||
        !pri_read_u16(&r, &out->num_qualifier_sets) ||
        !pri_read_u16(&r, &out->num_decisions) ||
        !pri_read_u16(&r, &out->num_index_entries) ||
        !pri_read_u16(&r, &out->data_length_chars))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    /* Validate total size before allocations */
    {
        UINT64 need = (UINT64)out->num_decisions * 4 +
                      (UINT64)out->num_qualifier_sets * 4 +
                      (UINT64)out->num_qualifiers * 8 +
                      (UINT64)out->num_base_qualifiers * 12 +
                      (UINT64)out->num_index_entries * 2 +
                      (UINT64)out->data_length_chars * 2;
        if (need > r.size - r.pos)
            return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
    }

    if (out->num_decisions && !(out->decisions = calloc(out->num_decisions, sizeof(*out->decisions)))) goto oom;
    if (out->num_qualifier_sets && !(out->qsets = calloc(out->num_qualifier_sets, sizeof(*out->qsets)))) goto oom;
    if (out->num_qualifiers && !(out->quals = calloc(out->num_qualifiers, sizeof(*out->quals)))) goto oom;
    if (out->num_base_qualifiers && !(out->base_quals = calloc(out->num_base_qualifiers, sizeof(*out->base_quals)))) goto oom;
    if (out->num_index_entries && !(out->indices = calloc(out->num_index_entries, sizeof(*out->indices)))) goto oom;
    if (out->data_length_chars && !(out->pool = calloc((size_t)out->data_length_chars + 1, sizeof(WCHAR)))) goto oom;

    /* 1. decisions[num_decisions] (4B) */
    for (i = 0; i < out->num_decisions; i++)
    {
        if (!pri_read_u16(&r, &out->decisions[i].first_qset_pos) ||
            !pri_read_u16(&r, &out->decisions[i].num_qsets))
            goto bad;
    }
    /* 2. qualifier_sets[num_qualifier_sets] (4B) */
    for (i = 0; i < out->num_qualifier_sets; i++)
    {
        if (!pri_read_u16(&r, &out->qsets[i].first_qual_pos) ||
            !pri_read_u16(&r, &out->qsets[i].num_quals))
            goto bad;
    }
    /* 3. qualifiers[num_qualifiers] (8B) */
    for (i = 0; i < out->num_qualifiers; i++)
    {
        UINT16 resv;
        if (!pri_read_u16(&r, &out->quals[i].base_idx) ||
            !pri_read_u16(&r, &out->quals[i].priority) ||
            !pri_read_u16(&r, &out->quals[i].fallback_x1000) ||
            !pri_read_u16(&r, &resv))
            goto bad;
    }
    /* 4. base_qualifiers[num_base_qualifiers] (12B: op1, qtype, opid, op2, val_off_u16, reserved_u16) */
    for (i = 0; i < out->num_base_qualifiers; i++)
    {
        UINT16 op1, qtype, opid, op2, val_off, reserved;
        if (!pri_read_u16(&r, &op1) || !pri_read_u16(&r, &qtype) ||
            !pri_read_u16(&r, &opid) || !pri_read_u16(&r, &op2) ||
            !pri_read_u16(&r, &val_off) || !pri_read_u16(&r, &reserved))
            goto bad;
        out->base_quals[i].qual_type = qtype;
        out->base_quals[i].val_off = val_off;
        out->base_quals[i].is_empty = (op2 == 1);
    }
    /* 5. index_table[num_index_entries] (UINT16) */
    for (i = 0; i < out->num_index_entries; i++)
    {
        if (!pri_read_u16(&r, &out->indices[i])) goto bad;
    }
    /* 6. UTF-16LE string_pool[data_length_chars] */
    if (out->data_length_chars)
    {
        if (!pri_read_bytes(&r, out->pool, (SIZE_T)out->data_length_chars * sizeof(WCHAR))) goto bad;
        out->pool[out->data_length_chars] = 0;
    }
    return S_OK;

bad:
    parsed_decn_free(out);
    return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
oom:
    parsed_decn_free(out);
    return E_OUTOFMEMORY;
}

/* Parse [mrm_hschemaex] / [mrm_hschema] + [def_hnamesx] / [def_hnames] */
static HRESULT parse_hschema_section(const struct raw_section *sec, struct parsed_hschema *out)
{
    struct pri_reader r;
    UINT16 num_versions, unique_len, simple_len, resv;
    char inner_tag[16];
    BOOL is_hnamesx;
    UINT32 max_path_len, num_nodes, num_scopes, num_items, uni_chars, total_hbytes, ascii_bytes = 0;
    struct hnode { UINT16 parent, full_len, up_first, flags_len, off_lo, payload; } *nodes = NULL;
    UINT16 *item_to_node = NULL;
    const WCHAR *uni_pool = NULL;
    const char *ascii_pool = NULL;
    UINT32 i;

    memset(out, 0, sizeof(*out));
    pri_reader_init(&r, sec->payload, sec->payload_size);

    /* Prefix (24B) */
    if (!pri_read_u16(&r, &num_versions) || !pri_read_u16(&r, &unique_len) ||
        !pri_read_u16(&r, &simple_len) || !pri_read_u16(&r, &resv) ||
        !pri_read_bytes(&r, inner_tag, 16))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    if (!num_versions || !unique_len || !simple_len)
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    /* versions[num_versions] (20B each) */
    for (i = 0; i < num_versions; i++)
    {
        UINT16 maj, min;
        UINT32 r2, csum, ns, ni;
        if (!pri_read_u16(&r, &maj) || !pri_read_u16(&r, &min) ||
            !pri_read_u32(&r, &r2) || !pri_read_u32(&r, &csum) ||
            !pri_read_u32(&r, &ns) || !pri_read_u32(&r, &ni))
            return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
        if (i == 0)
        {
            out->major_ver = maj;
            out->minor_ver = min;
            out->checksum = csum;
            out->num_scopes = ns;
            out->num_items = ni;
        }
    }

    if ((UINT64)unique_len * 2 + (UINT64)simple_len * 2 > r.size - r.pos)
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    out->unique_name = calloc((size_t)unique_len + 1, sizeof(WCHAR));
    out->simple_name = calloc((size_t)simple_len + 1, sizeof(WCHAR));
    if (!out->unique_name || !out->simple_name) goto oom;

    if (!pri_read_bytes(&r, out->unique_name, (SIZE_T)unique_len * sizeof(WCHAR)) ||
        !pri_read_bytes(&r, out->simple_name, (SIZE_T)simple_len * sizeof(WCHAR)))
        goto bad;
    out->unique_name[unique_len] = 0;
    out->simple_name[simple_len] = 0;

    if (!pri_align4(&r)) goto bad;

    is_hnamesx = sec_tag_equals(inner_tag, "[def_hnamesx]");
    if (!is_hnamesx && !sec_tag_equals(inner_tag, "[def_hnames]"))
        goto bad;

    /* [def_hnamesx] header (28B; 24B for [def_hnames]) */
    if (!pri_read_u32(&r, &max_path_len) || !pri_read_u32(&r, &num_nodes) ||
        !pri_read_u32(&r, &num_scopes) || !pri_read_u32(&r, &num_items) ||
        !pri_read_u32(&r, &uni_chars) || !pri_read_u32(&r, &total_hbytes))
        goto bad;
    if (is_hnamesx && !pri_read_u32(&r, &ascii_bytes))
        goto bad;

    /* Validate array sizes against remaining payload */
    {
        UINT64 need = (UINT64)num_nodes * 12 +
                      (UINT64)num_scopes * 8 +
                      (UINT64)num_items * 2 +
                      (UINT64)uni_chars * 2 +
                      (UINT64)ascii_bytes;
        if (need > r.size - r.pos) goto bad;
    }

    if (num_nodes)
    {
        if (!(nodes = calloc(num_nodes, sizeof(*nodes)))) goto oom;
        for (i = 0; i < num_nodes; i++)
        {
            if (!pri_read_u16(&r, &nodes[i].parent) ||
                !pri_read_u16(&r, &nodes[i].full_len) ||
                !pri_read_u16(&r, &nodes[i].up_first) ||
                !pri_read_u16(&r, &nodes[i].flags_len) ||
                !pri_read_u16(&r, &nodes[i].off_lo) ||
                !pri_read_u16(&r, &nodes[i].payload))
                goto bad;
        }
    }

    /* Skip scopes[num_scopes] (8B each) */
    if (!pri_skip(&r, (SIZE_T)num_scopes * 8)) goto bad;

    if (num_items)
    {
        if (!(item_to_node = calloc(num_items, sizeof(*item_to_node)))) goto oom;
        for (i = 0; i < num_items; i++)
        {
            if (!pri_read_u16(&r, &item_to_node[i])) goto bad;
        }
    }

    uni_pool = (const WCHAR *)(r.base + r.pos);
    if (!pri_skip(&r, (SIZE_T)uni_chars * sizeof(WCHAR))) goto bad;
    ascii_pool = (const char *)(r.base + r.pos);
    if (!pri_skip(&r, ascii_bytes)) goto bad;

    out->num_scopes = num_scopes;
    out->num_items = num_items;
    if (num_items)
    {
        if (!(out->item_paths = calloc(num_items, sizeof(*out->item_paths)))) goto oom;
        for (i = 0; i < num_items; i++)
        {
            UINT16 chain[64];
            UINT32 depth = 0, k;
            UINT16 cur = item_to_node[i];
            size_t total_len = 0;
            WCHAR *path, *dst;

            while (cur != 0 && depth < ARRAY_SIZE(chain))
            {
                if (cur == 0xFFFF || cur >= num_nodes) goto bad;
                for (k = 0; k < depth; k++)
                    if (chain[k] == cur) goto bad;
                chain[depth++] = cur;
                cur = nodes[cur].parent;
            }
            if (cur != 0) goto bad;

            for (k = 0; k < depth; k++)
            {
                struct hnode *nd = &nodes[chain[k]];
                UINT32 slen = nd->flags_len & 0xFF;
                UINT32 off = (((UINT32)(nd->flags_len >> 8) & 0xF) << 16) | nd->off_lo;
                BOOL is_ascii = (nd->flags_len & 0x2000) != 0;
                if (is_ascii)
                {
                    if ((UINT64)off + slen > ascii_bytes) goto bad;
                }
                else
                {
                    if ((UINT64)off + slen > uni_chars) goto bad;
                }
                if (slen > 0) total_len += slen + 1;
            }

            if (!(path = malloc((total_len + 1) * sizeof(WCHAR)))) goto oom;
            dst = path;
            for (k = depth; k-- > 0; )
            {
                struct hnode *nd = &nodes[chain[k]];
                UINT32 slen = nd->flags_len & 0xFF;
                UINT32 off = (((UINT32)(nd->flags_len >> 8) & 0xF) << 16) | nd->off_lo;
                BOOL is_ascii = (nd->flags_len & 0x2000) != 0;
                UINT32 j;
                if (!slen) continue;
                if (dst != path) *dst++ = L'/';
                if (is_ascii)
                {
                    for (j = 0; j < slen; j++)
                        *dst++ = (WCHAR)(unsigned char)ascii_pool[off + j];
                }
                else
                {
                    memcpy(dst, uni_pool + off, slen * sizeof(WCHAR));
                    dst += slen;
                }
            }
            *dst = 0;
            out->item_paths[i] = path;
        }
    }

    free(nodes);
    free(item_to_node);
    return S_OK;

bad:
    free(nodes);
    free(item_to_node);
    parsed_hschema_free(out);
    return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
oom:
    free(nodes);
    free(item_to_node);
    parsed_hschema_free(out);
    return E_OUTOFMEMORY;
}

/* Parse [mrm_dataitem] per spec §3.4.2.5 */
static HRESULT parse_dataitem_section(const struct raw_section *sec, struct parsed_dataitem *out)
{
    struct pri_reader r;
    UINT32 resv, i, total;

    memset(out, 0, sizeof(*out));
    pri_reader_init(&r, sec->payload, sec->payload_size);

    if (!pri_read_u32(&r, &resv) ||
        !pri_read_u16(&r, &out->num_small) ||
        !pri_read_u16(&r, &out->num_large) ||
        !pri_read_u32(&r, &out->raw_size))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    total = (UINT32)out->num_small + (UINT32)out->num_large;
    {
        UINT64 need = (UINT64)out->num_small * 4 + (UINT64)out->num_large * 8 + (UINT64)out->raw_size;
        if (need > r.size - r.pos)
            return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
    }

    if (total)
    {
        if (!(out->spans = calloc(total, sizeof(*out->spans))))
            return E_OUTOFMEMORY;
        for (i = 0; i < out->num_small; i++)
        {
            UINT16 off, len;
            if (!pri_read_u16(&r, &off) || !pri_read_u16(&r, &len) ||
                (UINT64)off + len > out->raw_size)
                goto bad;
            out->spans[i].off = off;
            out->spans[i].len = len;
        }
        for (i = 0; i < out->num_large; i++)
        {
            UINT32 off, len;
            if (!pri_read_u32(&r, &off) || !pri_read_u32(&r, &len) ||
                (UINT64)off + len > out->raw_size)
                goto bad;
            out->spans[out->num_small + i].off = off;
            out->spans[out->num_small + i].len = len;
        }
    }

    out->raw_data = r.base + r.pos;
    return S_OK;

bad:
    parsed_dataitem_free(out);
    return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
}

static HRESULT decode_candidate_payload(UINT32 value_type, const BYTE *data, UINT32 len,
                                        const WCHAR *pri_dir, struct pri_candidate *cand)
{
    memset(cand, 0, sizeof(*cand));
    if (pri_dir && !(cand->pri_dir = wcsdup(pri_dir))) return E_OUTOFMEMORY;

    switch (value_type)
    {
    case 0: /* Utf16String */
    case 1: /* Utf16Path */
    {
        UINT32 wchars = len / 2;
        cand->kind = (value_type == 1) ? ResourceCandidateKind_File : ResourceCandidateKind_String;
        if (!(cand->value_str = malloc(((size_t)wchars + 1) * sizeof(WCHAR)))) goto oom;
        if (wchars) memcpy(cand->value_str, data, wchars * sizeof(WCHAR));
        cand->value_str[wchars] = 0;
        while (wchars > 0 && cand->value_str[wchars - 1] == 0) wchars--;
        cand->value_str[wchars] = 0;
        return S_OK;
    }
    case 2: /* EmbeddedData */
        cand->kind = ResourceCandidateKind_EmbeddedData;
        if (len)
        {
            if (!(cand->data = malloc(len))) goto oom;
            memcpy(cand->data, data, len);
            cand->data_len = len;
        }
        return S_OK;
    case 3: /* AsciiString */
    case 5: /* AsciiPath */
    {
        UINT32 n = len, i;
        cand->kind = (value_type == 5) ? ResourceCandidateKind_File : ResourceCandidateKind_String;
        while (n > 0 && data[n - 1] == 0) n--;
        if (!(cand->value_str = malloc(((size_t)n + 1) * sizeof(WCHAR)))) goto oom;
        for (i = 0; i < n; i++) cand->value_str[i] = (WCHAR)data[i];
        cand->value_str[n] = 0;
        return S_OK;
    }
    case 4: /* Utf8String */
    case 6: /* Utf8Path */
    {
        UINT32 n = len;
        int wlen;
        cand->kind = (value_type == 6) ? ResourceCandidateKind_File : ResourceCandidateKind_String;
        while (n > 0 && data[n - 1] == 0) n--;
        if (!n)
        {
            if (!(cand->value_str = wcsdup(L""))) goto oom;
            return S_OK;
        }
        if (n > (UINT32)INT_MAX)
        {
            pri_candidate_free_fields(cand);
            return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
        }
        wlen = MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)n, NULL, 0);
        if (wlen <= 0)
        {
            if (!(cand->value_str = wcsdup(L""))) goto oom;
            return S_OK;
        }
        if (!(cand->value_str = malloc(((size_t)wlen + 1) * sizeof(WCHAR)))) goto oom;
        MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)n, cand->value_str, wlen);
        cand->value_str[wlen] = 0;
        return S_OK;
    }
    default:
        pri_candidate_free_fields(cand);
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
    }

oom:
    pri_candidate_free_fields(cand);
    return E_OUTOFMEMORY;
}

static HRESULT attach_qset_qualifiers(const struct parsed_decn *decn, UINT16 qset_idx,
                                      struct pri_candidate *cand)
{
    UINT32 first_pos, count, i;

    if (qset_idx >= decn->num_qualifier_sets)
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    first_pos = decn->qsets[qset_idx].first_qual_pos;
    count = decn->qsets[qset_idx].num_quals;
    if (!count) return S_OK;
    if ((UINT64)first_pos + count > decn->num_index_entries)
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    cand->qualifiers = calloc(count, sizeof(*cand->qualifiers));
    if (!cand->qualifiers) return E_OUTOFMEMORY;
    cand->num_qualifiers = count;

    for (i = 0; i < count; i++)
    {
        UINT16 qidx = decn->indices[first_pos + i];
        UINT16 bidx;
        UINT32 voff;
        if (qidx >= decn->num_qualifiers)
            return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
        bidx = decn->quals[qidx].base_idx;
        if (bidx >= decn->num_base_qualifiers)
            return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
        voff = decn->base_quals[bidx].val_off;
        cand->qualifiers[i].type = decn->base_quals[bidx].qual_type;
        cand->qualifiers[i].priority = decn->quals[qidx].priority;
        cand->qualifiers[i].fallback_score = decn->quals[qidx].fallback_x1000 / 1000.0;
        if (decn->base_quals[bidx].is_empty)
            cand->qualifiers[i].value = wcsdup(L"");
        else
        {
            if (voff >= decn->data_length_chars)
                return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
            cand->qualifiers[i].value = wcsdup(decn->pool + voff);
        }
        if (!cand->qualifiers[i].value) return E_OUTOFMEMORY;
    }
    return S_OK;
}

static UINT32 resmap_hash_ci(const WCHAR *s)
{
    UINT32 h = 2166136261u;
    for (; *s; s++)
    {
        WCHAR c = *s;
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        else if (c >= 0x80) c = towlower(c);
        h ^= (UINT32)c;
        h *= 16777619u;
    }
    return h;
}

static HRESULT resmap_rehash(struct pri_resource_map *rm, UINT32 new_cap)
{
    UINT32 *buckets = malloc(new_cap * sizeof(*buckets));
    UINT32 mask = new_cap - 1;
    UINT32 i;

    if (!buckets) return E_OUTOFMEMORY;
    memset(buckets, 0xFF, new_cap * sizeof(*buckets));

    for (i = 0; i < rm->num_items; i++)
    {
        UINT32 slot = resmap_hash_ci(rm->items[i].name) & mask;
        while (buckets[slot] != 0xFFFFFFFFu)
            slot = (slot + 1) & mask;
        buckets[slot] = i;
    }

    free(rm->item_buckets);
    rm->item_buckets = buckets;
    rm->item_bucket_cap = new_cap;
    return S_OK;
}

static struct pri_named_resource *resmap_find_item(struct pri_resource_map *rm, const WCHAR *item_name)
{
    UINT32 mask, slot;

    if (!rm->item_buckets || !rm->item_bucket_cap) return NULL;
    mask = rm->item_bucket_cap - 1;
    slot = resmap_hash_ci(item_name) & mask;
    while (rm->item_buckets[slot] != 0xFFFFFFFFu)
    {
        UINT32 idx = rm->item_buckets[slot];
        if (!_wcsicmp(rm->items[idx].name, item_name))
            return &rm->items[idx];
        slot = (slot + 1) & mask;
    }
    return NULL;
}

static HRESULT resmap_add_item_candidate(struct pri_resource_map *rm, const WCHAR *item_name,
                                         struct pri_candidate *cand_in)
{
    struct pri_named_resource *item;

    item = resmap_find_item(rm, item_name);
    if (!item)
    {
        UINT32 idx, mask, slot;

        if (!rm->item_bucket_cap || (UINT64)(rm->num_items + 1) * 10 >= (UINT64)rm->item_bucket_cap * 7)
        {
            UINT32 ncap = rm->item_bucket_cap ? rm->item_bucket_cap * 2 : 64;
            HRESULT hr = resmap_rehash(rm, ncap);
            if (FAILED(hr)) return hr;
        }
        if (rm->num_items == rm->cap_items)
        {
            UINT32 ncap = rm->cap_items ? rm->cap_items * 2 : 16;
            struct pri_named_resource *narr = realloc(rm->items, ncap * sizeof(*narr));
            if (!narr) return E_OUTOFMEMORY;
            rm->items = narr;
            rm->cap_items = ncap;
        }
        idx = rm->num_items;
        item = &rm->items[idx];
        memset(item, 0, sizeof(*item));
        if (!(item->name = wcsdup(item_name))) return E_OUTOFMEMORY;
        rm->num_items++;

        mask = rm->item_bucket_cap - 1;
        slot = resmap_hash_ci(item->name) & mask;
        while (rm->item_buckets[slot] != 0xFFFFFFFFu)
            slot = (slot + 1) & mask;
        rm->item_buckets[slot] = idx;
    }

    if (item->num_candidates == item->cap_candidates)
    {
        UINT32 ncap = item->cap_candidates ? item->cap_candidates * 2 : 4;
        struct pri_candidate *narr = realloc(item->candidates, ncap * sizeof(*narr));
        if (!narr) return E_OUTOFMEMORY;
        item->candidates = narr;
        item->cap_candidates = ncap;
    }

    cand_in->decl_order = item->num_candidates;
    item->candidates[item->num_candidates++] = *cand_in;
    memset(cand_in, 0, sizeof(*cand_in));
    return S_OK;
}

/* Parse [mrm_res_map2_] per verified #142 layout */
static HRESULT parse_resmap_section(const struct raw_section *sections, UINT32 num_sections,
                                    UINT32 resmap_sec_idx, const WCHAR *pri_dir,
                                    struct pri_resource_map *out_rm)
{
    struct pri_reader r;
    UINT16 env_refs_size, num_env_refs, schema_sec_idx, schema_ref_size, decn_sec_idx;
    UINT16 num_vtypes, num_i2g, num_ig, num_ii, flags;
    UINT32 num_cands, internal_data_size, large_table_size;
    UINT32 *vtypes = NULL;
    struct pair32 { UINT32 a, b; } *i2g = NULL, *ig = NULL, *ii = NULL;
    UINT32 total_i2g = 0, total_ig = 0, total_ii = 0;
    struct raw_cand { BYTE type, vt_idx; UINT16 src_file, data_sec; UINT32 data_item; } *cands = NULL;
    const BYTE *internal_data = NULL;
    struct parsed_hschema schema;
    struct parsed_decn decn;
    struct parsed_dataitem *data_cache = NULL;
    BOOL *data_loaded = NULL;
    UINT32 first_data_sec = 0xFFFFFFFFu;
    UINT32 i;
    HRESULT hr = S_OK;

    memset(out_rm, 0, sizeof(*out_rm));
    memset(&schema, 0, sizeof(schema));
    memset(&decn, 0, sizeof(decn));

    if (resmap_sec_idx >= num_sections ||
        (!sec_tag_equals(sections[resmap_sec_idx].section_id, "[mrm_res_map2_]") &&
         !sec_tag_equals(sections[resmap_sec_idx].section_id, "[mrm_res_map__]")))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    pri_reader_init(&r, sections[resmap_sec_idx].payload, sections[resmap_sec_idx].payload_size);

    /* 32B header */
    if (!pri_read_u16(&r, &env_refs_size) || !pri_read_u16(&r, &num_env_refs) ||
        !pri_read_u16(&r, &schema_sec_idx) || !pri_read_u16(&r, &schema_ref_size) ||
        !pri_read_u16(&r, &decn_sec_idx) || !pri_read_u16(&r, &num_vtypes) ||
        !pri_read_u16(&r, &num_i2g) || !pri_read_u16(&r, &num_ig) ||
        !pri_read_u16(&r, &num_ii) || !pri_read_u16(&r, &flags) ||
        !pri_read_u32(&r, &num_cands) || !pri_read_u32(&r, &internal_data_size) ||
        !pri_read_u32(&r, &large_table_size))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    if (schema_sec_idx >= num_sections || decn_sec_idx >= num_sections)
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
    if ((!sec_tag_equals(sections[schema_sec_idx].section_id, "[mrm_hschemaex]") &&
         !sec_tag_equals(sections[schema_sec_idx].section_id, "[mrm_hschema]")) ||
        !sec_tag_equals(sections[decn_sec_idx].section_id, "[mrm_decn_info]"))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    if (!pri_skip(&r, env_refs_size) || !pri_skip(&r, schema_ref_size))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    /* value_types[num_vtypes] (8B each: { UINT32 flags; UINT32 value_type; }) */
    if ((UINT64)num_vtypes * 8 > r.size - r.pos)
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
    if (num_vtypes)
    {
        if (!(vtypes = calloc(num_vtypes, sizeof(*vtypes)))) { hr = E_OUTOFMEMORY; goto done; }
        for (i = 0; i < num_vtypes; i++)
        {
            UINT32 vtf, vt;
            if (!pri_read_u32(&r, &vtf) || !pri_read_u32(&r, &vt)) { hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE); goto done; }
            vtypes[i] = vt;
        }
    }

    /* 16-bit tables: i2g, ig, ii (4B each) */
    if ((UINT64)num_i2g * 4 + (UINT64)num_ig * 4 + (UINT64)num_ii * 4 > r.size - r.pos)
    {
        hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
        goto done;
    }

    /* Peek large_table counts (if present) so we allocate concatenated arrays once */
    {
        SIZE_T tables_16_pos = r.pos;
        UINT32 n_li2g = 0, n_lig = 0, n_lii = 0;
        SIZE_T lt_start;

        if (!pri_skip(&r, (SIZE_T)num_i2g * 4 + (SIZE_T)num_ig * 4 + (SIZE_T)num_ii * 4))
        {
            hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
            goto done;
        }
        lt_start = r.pos;
        if (large_table_size > r.size - lt_start ||
            (large_table_size > 0 && large_table_size < 12))
        {
            hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
            goto done;
        }
        if (large_table_size >= 12)
        {
            struct pri_reader lr;
            pri_reader_init(&lr, r.base + lt_start, large_table_size);
            if (!pri_read_u32(&lr, &n_li2g) || !pri_read_u32(&lr, &n_lig) || !pri_read_u32(&lr, &n_lii) ||
                (UINT64)n_li2g * 8 + (UINT64)n_lig * 8 + (UINT64)n_lii * 8 > lr.size - lr.pos)
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto done;
            }
        }
        total_i2g = (UINT32)num_i2g + n_li2g;
        total_ig = (UINT32)num_ig + n_lig;
        total_ii = (UINT32)num_ii + n_lii;

        if (total_i2g && !(i2g = calloc(total_i2g, sizeof(*i2g)))) { hr = E_OUTOFMEMORY; goto done; }
        if (total_ig && !(ig = calloc(total_ig, sizeof(*ig)))) { hr = E_OUTOFMEMORY; goto done; }
        if (total_ii && !(ii = calloc(total_ii, sizeof(*ii)))) { hr = E_OUTOFMEMORY; goto done; }

        /* Read 16-bit tables */
        r.pos = tables_16_pos;
        for (i = 0; i < num_i2g; i++)
        {
            UINT16 a, b;
            pri_read_u16(&r, &a); pri_read_u16(&r, &b);
            i2g[i].a = a; i2g[i].b = b;
        }
        for (i = 0; i < num_ig; i++)
        {
            UINT16 a, b;
            pri_read_u16(&r, &a); pri_read_u16(&r, &b);
            ig[i].a = a; ig[i].b = b;
        }
        for (i = 0; i < num_ii; i++)
        {
            UINT16 a, b;
            pri_read_u16(&r, &a); pri_read_u16(&r, &b);
            ii[i].a = a; ii[i].b = b;
        }

        /* Read 32-bit large tables (if present) */
        if (large_table_size >= 12)
        {
            struct pri_reader lr;
            pri_reader_init(&lr, r.base + lt_start + 12, large_table_size - 12);
            for (i = 0; i < n_li2g; i++) { pri_read_u32(&lr, &i2g[num_i2g + i].a); pri_read_u32(&lr, &i2g[num_i2g + i].b); }
            for (i = 0; i < n_lig; i++)  { pri_read_u32(&lr, &ig[num_ig + i].a);   pri_read_u32(&lr, &ig[num_ig + i].b); }
            for (i = 0; i < n_lii; i++)  { pri_read_u32(&lr, &ii[num_ii + i].a);   pri_read_u32(&lr, &ii[num_ii + i].b); }
        }
        r.pos = lt_start + large_table_size;
    }

    /* candidates[num_candidates] (8B standard or 10B if flags & 1) */
    {
        UINT32 cand_stride = (flags & 1) ? 10 : 8;
        if ((UINT64)num_cands * cand_stride + (UINT64)internal_data_size > r.size - r.pos)
        {
            hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
            goto done;
        }
        if (num_cands)
        {
            if (!(cands = calloc(num_cands, sizeof(*cands)))) { hr = E_OUTOFMEMORY; goto done; }
            for (i = 0; i < num_cands; i++)
            {
                pri_read_u8(&r, &cands[i].type);
                pri_read_u8(&r, &cands[i].vt_idx);
                pri_read_u16(&r, &cands[i].src_file);
                if (cands[i].type == 0)
                {
                    /* Embedded in internal_data: src_file holds length (UINT16), next UINT32 holds offset */
                    pri_read_u32(&r, &cands[i].data_item);
                    if (flags & 1) pri_read_u16(&r, &cands[i].data_sec);
                }
                else if (flags & 1)
                {
                    pri_read_u32(&r, &cands[i].data_item);
                    pri_read_u16(&r, &cands[i].data_sec);
                }
                else
                {
                    UINT16 di16;
                    pri_read_u16(&r, &di16);
                    pri_read_u16(&r, &cands[i].data_sec);
                    cands[i].data_item = di16;
                }
            }
        }
        internal_data = r.base + r.pos;
    }

    /* Parse referenced schema & decision sections */
    hr = parse_hschema_section(&sections[schema_sec_idx], &schema);
    if (FAILED(hr)) goto done;
    hr = parse_decn_section(&sections[decn_sec_idx], &decn);
    if (FAILED(hr)) goto done;

    out_rm->simple_name = wcsdup(schema.simple_name ? schema.simple_name : L"");
    out_rm->unique_name = wcsdup(schema.unique_name ? schema.unique_name : L"");
    if (!out_rm->simple_name || !out_rm->unique_name) { hr = E_OUTOFMEMORY; goto done; }
    out_rm->major_ver = schema.major_ver;
    out_rm->minor_ver = schema.minor_ver;
    out_rm->checksum = schema.checksum;
    out_rm->num_scopes = schema.num_scopes;

    if (!(data_cache = calloc(num_sections, sizeof(*data_cache))) ||
        !(data_loaded = calloc(num_sections, sizeof(*data_loaded))))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    for (i = 0; i < num_sections; i++)
    {
        if (sec_tag_equals(sections[i].section_id, "[mrm_dataitem]"))
        {
            if (first_data_sec == 0xFFFFFFFFu) first_data_sec = i;
        }
    }

    /* Resolve item-to-group mappings (including CRITICAL singleton rule: ig_idx >= total_ig) */
    {
        UINT64 total_emitted = 0;
        UINT64 max_emitted = (UINT64)num_cands * 4 + 65536;

    for (i = 0; i < total_i2g; i++)
    {
        UINT32 first_item = i2g[i].a;
        UINT32 ig_idx = i2g[i].b;
        UINT32 group_size, first_ii_idx, k;

        if (ig_idx < total_ig)
        {
            group_size = ig[ig_idx].a;
            first_ii_idx = ig[ig_idx].b;
        }
        else
        {
            /* Direct singleton reference into ii[] */
            group_size = 1;
            first_ii_idx = ig_idx - total_ig;
        }

        if ((UINT64)first_ii_idx + group_size > total_ii ||
            (UINT64)first_item + group_size > schema.num_items)
        {
            hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
            goto done;
        }

        for (k = 0; k < group_size; k++)
        {
            UINT32 item_id = first_item + k;
            UINT32 decn_idx = ii[first_ii_idx + k].a;
            UINT32 first_cand_idx = ii[first_ii_idx + k].b;
            UINT32 num_qsets, first_qset_pos, q;

            if (item_id >= schema.num_items || decn_idx >= decn.num_decisions)
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto done;
            }
            num_qsets = decn.decisions[decn_idx].num_qsets;
            first_qset_pos = decn.decisions[decn_idx].first_qset_pos;
            if ((UINT64)first_qset_pos + num_qsets > decn.num_index_entries ||
                (UINT64)first_cand_idx + num_qsets > num_cands)
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto done;
            }
            total_emitted += num_qsets;
            if (total_emitted > max_emitted)
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto done;
            }

            for (q = 0; q < num_qsets; q++)
            {
                const struct raw_cand *rc = &cands[first_cand_idx + q];
                UINT16 qset_idx = decn.indices[first_qset_pos + q];
                UINT32 vtype;
                const BYTE *payload_ptr = NULL;
                UINT32 payload_len = 0;
                struct pri_candidate cand;

                if (rc->vt_idx >= num_vtypes)
                {
                    hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                    goto done;
                }
                vtype = vtypes[rc->vt_idx];

                if (rc->type == 1)
                {
                    UINT32 dsec = rc->data_sec;
                    if (dsec >= num_sections || !sec_tag_equals(sections[dsec].section_id, "[mrm_dataitem]"))
                    {
                        if (dsec == 0 && first_data_sec != 0xFFFFFFFFu) dsec = first_data_sec;
                        else { hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE); goto done; }
                    }
                    if (!data_loaded[dsec])
                    {
                        hr = parse_dataitem_section(&sections[dsec], &data_cache[dsec]);
                        if (FAILED(hr)) goto done;
                        data_loaded[dsec] = TRUE;
                    }
                    {
                        struct parsed_dataitem *di = &data_cache[dsec];
                        UINT32 max_items = (UINT32)di->num_small + (UINT32)di->num_large;
                        if (rc->data_item >= max_items)
                        {
                            hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                            goto done;
                        }
                        payload_ptr = di->raw_data + di->spans[rc->data_item].off;
                        payload_len = di->spans[rc->data_item].len;
                    }
                }
                else if (rc->type == 0)
                {
                    UINT32 dlen = rc->src_file;
                    UINT32 doff = rc->data_item;
                    if ((UINT64)doff + dlen > internal_data_size)
                    {
                        hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                        goto done;
                    }
                    payload_ptr = internal_data + doff;
                    payload_len = dlen;
                }
                else
                {
                    /* External file or unsupported candidate type: skip gracefully */
                    continue;
                }

                hr = decode_candidate_payload(vtype, payload_ptr, payload_len, pri_dir, &cand);
                if (FAILED(hr)) goto done;
                hr = attach_qset_qualifiers(&decn, qset_idx, &cand);
                if (FAILED(hr)) { pri_candidate_free_fields(&cand); goto done; }
                hr = resmap_add_item_candidate(out_rm, schema.item_paths[item_id], &cand);
                if (FAILED(hr)) { pri_candidate_free_fields(&cand); goto done; }
            }
        }
    }
    }

done:
    if (data_cache)
    {
        for (i = 0; i < num_sections; i++)
            if (data_loaded && data_loaded[i]) parsed_dataitem_free(&data_cache[i]);
        free(data_cache);
    }
    free(data_loaded);
    parsed_hschema_free(&schema);
    parsed_decn_free(&decn);
    free(vtypes);
    free(i2g);
    free(ig);
    free(ii);
    free(cands);
    return hr;
}

static WCHAR *dirname_dup(const WCHAR *path)
{
    const WCHAR *s1, *s2, *s;
    size_t len;
    WCHAR *out;

    if (!path) return wcsdup(L"");
    s1 = wcsrchr(path, L'\\');
    s2 = wcsrchr(path, L'/');
    s = (s1 && s2) ? (s1 > s2 ? s1 : s2) : (s1 ? s1 : s2);
    if (!s) return wcsdup(L"");
    len = (size_t)(s - path);
    if (len == 2 && path[1] == L':') len = 3;
    if (!(out = malloc((len + 1) * sizeof(WCHAR)))) return NULL;
    memcpy(out, path, len * sizeof(WCHAR));
    out[len] = 0;
    return out;
}

HRESULT pri_parse_buffer(const BYTE *buf, SIZE_T size, const WCHAR *file_path, struct pri_loaded_file **out)
{
    struct pri_reader r;
    char magic[8], ftr_magic[8];
    UINT16 ver_flags, hdr_ver, num_sections, content_idx;
    UINT32 total_file_size, toc_offset, data_offset, resv, ftr_sentinel, ftr_total;
    struct raw_section *sections = NULL;
    struct pri_loaded_file *loaded = NULL;
    UINT16 *resmap_indices = NULL;
    UINT32 num_resmaps = 0, primary_map_sec = 0xFFFF;
    UINT32 i;
    HRESULT hr = S_OK;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    TRACE("(%p, %Iu, %s)\n", buf, size, debugstr_w(file_path));
    if (!buf || size < 48) return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    pri_reader_init(&r, buf, size);
    if (!pri_read_bytes(&r, magic, 8) ||
        !pri_read_u16(&r, &ver_flags) || !pri_read_u16(&r, &hdr_ver) ||
        !pri_read_u32(&r, &total_file_size) || !pri_read_u32(&r, &toc_offset) ||
        !pri_read_u32(&r, &data_offset) || !pri_read_u16(&r, &num_sections) ||
        !pri_read_u16(&r, &content_idx) || !pri_read_u32(&r, &resv))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    if (memcmp(magic, "mrm_pri2", 8) && memcmp(magic, "mrm_pri1", 8) &&
        memcmp(magic, "mrm_pri0", 8) && memcmp(magic, "mrm_prif", 8))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    if (total_file_size < 48 || total_file_size > size ||
        toc_offset < 32 || data_offset > total_file_size - 16 ||
        (UINT64)toc_offset + (UINT64)num_sections * 32 > data_offset)
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    /* Validate 16B file footer */
    r.pos = total_file_size - 16;
    if (!pri_read_u32(&r, &ftr_sentinel) || !pri_read_u32(&r, &ftr_total) ||
        !pri_read_bytes(&r, ftr_magic, 8) ||
        ftr_sentinel != 0xDEFFFADEu || ftr_total != total_file_size ||
        memcmp(ftr_magic, magic, 8))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);

    if (num_sections)
    {
        if (!(sections = calloc(num_sections, sizeof(*sections))))
            return E_OUTOFMEMORY;

        r.pos = toc_offset;
        for (i = 0; i < num_sections; i++)
        {
            char sec_id[16], hdr_id[16];
            UINT16 tflags, tsflags, hflags, hsflags;
            UINT32 tqual, rel_off, sec_size, hqual, hfull, hresv, sf_sent, sf_size;
            UINT64 sec_start;
            struct pri_reader sr;

            if (!pri_read_bytes(&r, sec_id, 16) ||
                !pri_read_u16(&r, &tflags) || !pri_read_u16(&r, &tsflags) ||
                !pri_read_u32(&r, &tqual) || !pri_read_u32(&r, &rel_off) ||
                !pri_read_u32(&r, &sec_size))
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto fail;
            }

            sec_start = (UINT64)data_offset + rel_off;
            if (sec_size < 40 || sec_start > total_file_size - 16 ||
                sec_size > (total_file_size - 16) - sec_start)
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto fail;
            }

            pri_reader_init(&sr, buf + (SIZE_T)sec_start, sec_size);
            if (!pri_read_bytes(&sr, hdr_id, 16) ||
                !pri_read_u32(&sr, &hqual) || !pri_read_u16(&sr, &hflags) ||
                !pri_read_u16(&sr, &hsflags) || !pri_read_u32(&sr, &hfull) ||
                !pri_read_u32(&sr, &hresv) ||
                memcmp(hdr_id, sec_id, 16) || hfull != sec_size)
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto fail;
            }

            sr.pos = sec_size - 8;
            if (!pri_read_u32(&sr, &sf_sent) || !pri_read_u32(&sr, &sf_size) ||
                sf_sent != 0xDEF5FADEu || sf_size != sec_size)
            {
                hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                goto fail;
            }

            memcpy(sections[i].section_id, sec_id, 16);
            sections[i].payload = buf + (SIZE_T)sec_start + 32;
            sections[i].payload_size = sec_size - 40;
        }
    }

    /* Check [mrm_pridescex] (20B header) if present */
    if (content_idx < num_sections &&
        (sec_tag_equals(sections[content_idx].section_id, "[mrm_pridescex]") ||
         sec_tag_equals(sections[content_idx].section_id, "[mrm_pridescex2]")))
    {
        struct pri_reader dr;
        UINT16 dflags, inc_idx, dresv, n_sch, n_decn, n_rm, prim_rm, n_ref, n_di, n_tos;

        pri_reader_init(&dr, sections[content_idx].payload, sections[content_idx].payload_size);
        if (!pri_read_u16(&dr, &dflags) || !pri_read_u16(&dr, &inc_idx) ||
            !pri_read_u16(&dr, &dresv) || !pri_read_u16(&dr, &n_sch) ||
            !pri_read_u16(&dr, &n_decn) || !pri_read_u16(&dr, &n_rm) ||
            !pri_read_u16(&dr, &prim_rm) || !pri_read_u16(&dr, &n_ref) ||
            !pri_read_u16(&dr, &n_di) || !pri_read_u16(&dr, &n_tos))
        {
            hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
            goto fail;
        }
        primary_map_sec = prim_rm;
        if (!pri_skip(&dr, ((SIZE_T)n_sch + (SIZE_T)n_decn) * 2))
        {
            hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
            goto fail;
        }
        if (n_rm)
        {
            if (!(resmap_indices = calloc(n_rm, sizeof(*resmap_indices)))) { hr = E_OUTOFMEMORY; goto fail; }
            for (i = 0; i < n_rm; i++)
            {
                if (!pri_read_u16(&dr, &resmap_indices[i]))
                {
                    hr = HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
                    goto fail;
                }
            }
            num_resmaps = n_rm;
        }
    }
    else
    {
        /* Fallback: scan TOC for all [mrm_res_map2_] sections */
        resmap_indices = calloc(num_sections ? num_sections : 1, sizeof(*resmap_indices));
        if (!resmap_indices) { hr = E_OUTOFMEMORY; goto fail; }
        for (i = 0; i < num_sections; i++)
        {
            if (sec_tag_equals(sections[i].section_id, "[mrm_res_map2_]"))
            {
                if (primary_map_sec == 0xFFFF) primary_map_sec = i;
                resmap_indices[num_resmaps++] = (UINT16)i;
            }
        }
    }

    if (!(loaded = calloc(1, sizeof(*loaded)))) { hr = E_OUTOFMEMORY; goto fail; }
    loaded->file_path = wcsdup(file_path ? file_path : L"");
    loaded->pri_dir = dirname_dup(file_path);
    if (!loaded->file_path || !loaded->pri_dir) { hr = E_OUTOFMEMORY; goto fail; }

    if (num_resmaps)
    {
        if (!(loaded->maps = calloc(num_resmaps, sizeof(*loaded->maps)))) { hr = E_OUTOFMEMORY; goto fail; }
        loaded->num_maps = num_resmaps;
        loaded->primary_map_idx = 0;
        for (i = 0; i < num_resmaps; i++)
        {
            if (resmap_indices[i] == primary_map_sec) loaded->primary_map_idx = i;
            hr = parse_resmap_section(sections, num_sections, resmap_indices[i],
                                      loaded->pri_dir, &loaded->maps[i]);
            if (FAILED(hr)) goto fail;
        }
    }

    free(resmap_indices);
    free(sections);
    *out = loaded;
    return S_OK;

fail:
    pri_loaded_file_free(loaded);
    free(resmap_indices);
    free(sections);
    return hr;
}

HRESULT pri_load_file(const WCHAR *file_path, struct pri_loaded_file **out)
{
    HANDLE hfile;
    LARGE_INTEGER li;
    BYTE *buf;
    DWORD rd = 0;
    HRESULT hr;

    if (!file_path || !file_path[0] || !out) return E_INVALIDARG;
    *out = NULL;

    hfile = CreateFileW(file_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!GetFileSizeEx(hfile, &li) || li.QuadPart < 48 || li.QuadPart > 128 * 1024 * 1024)
    {
        CloseHandle(hfile);
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
    }

    buf = malloc((size_t)li.QuadPart);
    if (!buf)
    {
        CloseHandle(hfile);
        return E_OUTOFMEMORY;
    }

    if (!ReadFile(hfile, buf, (DWORD)li.QuadPart, &rd, NULL) || rd != (DWORD)li.QuadPart)
    {
        DWORD err = GetLastError();
        free(buf);
        CloseHandle(hfile);
        return err ? HRESULT_FROM_WIN32(err) : HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE);
    }
    CloseHandle(hfile);

    hr = pri_parse_buffer(buf, rd, file_path, out);
    free(buf);
    return hr;
}

/* ==== Resource Store ==== */
void mrm_store_init(struct mrm_store *store)
{
    memset(store, 0, sizeof(*store));
    InitializeSRWLock(&store->lock);
}

void mrm_store_destroy(struct mrm_store *store)
{
    UINT32 i;
    if (!store) return;
    for (i = 0; i < store->num_files; i++)
        pri_loaded_file_free(store->files[i]);
    free(store->files);
    for (i = 0; i < store->num_pkg_roots; i++)
    {
        free(store->pkg_roots[i].name);
        free(store->pkg_roots[i].full_name);
        free(store->pkg_roots[i].root_dir);
    }
    free(store->pkg_roots);
    free(store->primary_map_name);
    memset(store, 0, sizeof(*store));
}

HRESULT mrm_store_register_package_root(struct mrm_store *store, const WCHAR *name,
                                        const WCHAR *full_name, const WCHAR *root_dir)
{
    UINT32 i;
    if (!store || !root_dir || !root_dir[0]) return E_INVALIDARG;

    AcquireSRWLockExclusive(&store->lock);
    for (i = 0; i < store->num_pkg_roots; i++)
    {
        if (name && name[0] && store->pkg_roots[i].name && !_wcsicmp(store->pkg_roots[i].name, name))
        {
            WCHAR *ndir = wcsdup(root_dir);
            if (!ndir) { ReleaseSRWLockExclusive(&store->lock); return E_OUTOFMEMORY; }
            free(store->pkg_roots[i].root_dir);
            store->pkg_roots[i].root_dir = ndir;
            if (full_name && full_name[0] && (!store->pkg_roots[i].full_name || !store->pkg_roots[i].full_name[0]))
            {
                WCHAR *nfull = wcsdup(full_name);
                if (nfull) { free(store->pkg_roots[i].full_name); store->pkg_roots[i].full_name = nfull; }
            }
            ReleaseSRWLockExclusive(&store->lock);
            return S_OK;
        }
    }

    if (store->num_pkg_roots == store->cap_pkg_roots)
    {
        UINT32 ncap = store->cap_pkg_roots ? store->cap_pkg_roots * 2 : 8;
        struct mrm_package_root *narr = realloc(store->pkg_roots, ncap * sizeof(*narr));
        if (!narr) { ReleaseSRWLockExclusive(&store->lock); return E_OUTOFMEMORY; }
        store->pkg_roots = narr;
        store->cap_pkg_roots = ncap;
    }

    {
        struct mrm_package_root *pr = &store->pkg_roots[store->num_pkg_roots];
        memset(pr, 0, sizeof(*pr));
        pr->name = name ? wcsdup(name) : wcsdup(L"");
        pr->full_name = full_name ? wcsdup(full_name) : wcsdup(L"");
        pr->root_dir = wcsdup(root_dir);
        if (!pr->name || !pr->full_name || !pr->root_dir)
        {
            free(pr->name);
            free(pr->full_name);
            free(pr->root_dir);
            ReleaseSRWLockExclusive(&store->lock);
            return E_OUTOFMEMORY;
        }
        store->num_pkg_roots++;
    }
    ReleaseSRWLockExclusive(&store->lock);
    return S_OK;
}

BOOL mrm_store_find_package_root(struct mrm_store *store, const WCHAR *map_name,
                                 WCHAR *out_dir, UINT32 cap)
{
    UINT32 i, f, m;
    const WCHAR *target;

    if (!store || !out_dir || !cap) return FALSE;
    out_dir[0] = 0;

    AcquireSRWLockShared(&store->lock);
    target = (map_name && map_name[0]) ? map_name : store->primary_map_name;

    if (target && target[0])
    {
        for (i = 0; i < store->num_pkg_roots; i++)
        {
            if ((store->pkg_roots[i].name && !_wcsicmp(store->pkg_roots[i].name, target)) ||
                (store->pkg_roots[i].full_name && !_wcsicmp(store->pkg_roots[i].full_name, target)))
            {
                lstrcpynW(out_dir, store->pkg_roots[i].root_dir, cap);
                ReleaseSRWLockShared(&store->lock);
                return out_dir[0] != 0;
            }
        }
    }
    else if (store->num_pkg_roots > 0)
    {
        lstrcpynW(out_dir, store->pkg_roots[0].root_dir, cap);
        ReleaseSRWLockShared(&store->lock);
        return out_dir[0] != 0;
    }

    /* Fallback: match pri_dir of any loaded PRI file whose map simple_name matches */
    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        if (!lf->pri_dir || !lf->pri_dir[0]) continue;
        for (m = 0; m < lf->num_maps; m++)
        {
            if (!target || !target[0] || !_wcsicmp(lf->maps[m].simple_name, target))
            {
                lstrcpynW(out_dir, lf->pri_dir, cap);
                ReleaseSRWLockShared(&store->lock);
                return out_dir[0] != 0;
            }
        }
    }

    ReleaseSRWLockShared(&store->lock);
    return FALSE;
}

HRESULT mrm_store_load_file(struct mrm_store *store, const WCHAR *file_path)
{
    struct pri_loaded_file *parsed = NULL;
    HRESULT hr;
    UINT32 i;

    if (!store || !file_path || !file_path[0]) return E_INVALIDARG;
    hr = pri_load_file(file_path, &parsed);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&store->lock);
    /* Replace if same path was already loaded */
    for (i = 0; i < store->num_files; i++)
    {
        if (!_wcsicmp(store->files[i]->file_path, file_path))
        {
            pri_loaded_file_free(store->files[i]);
            store->files[i] = parsed;
            if ((!store->primary_map_name || !store->primary_map_name[0]) && parsed->num_maps)
            {
                free(store->primary_map_name);
                store->primary_map_name = wcsdup(parsed->maps[parsed->primary_map_idx].simple_name);
            }
            ReleaseSRWLockExclusive(&store->lock);
            return S_OK;
        }
    }

    if (store->num_files == store->cap_files)
    {
        UINT32 ncap = store->cap_files ? store->cap_files * 2 : 4;
        struct pri_loaded_file **narr = realloc(store->files, ncap * sizeof(*narr));
        if (!narr)
        {
            ReleaseSRWLockExclusive(&store->lock);
            pri_loaded_file_free(parsed);
            return E_OUTOFMEMORY;
        }
        store->files = narr;
        store->cap_files = ncap;
    }

    store->files[store->num_files++] = parsed;
    if ((!store->primary_map_name || !store->primary_map_name[0]) && parsed->num_maps)
    {
        free(store->primary_map_name);
        store->primary_map_name = wcsdup(parsed->maps[parsed->primary_map_idx].simple_name);
    }
    ReleaseSRWLockExclusive(&store->lock);
    return S_OK;
}

HRESULT mrm_store_unload_file(struct mrm_store *store, const WCHAR *file_path)
{
    UINT32 i;
    if (!store || !file_path || !file_path[0]) return E_INVALIDARG;

    AcquireSRWLockExclusive(&store->lock);
    for (i = 0; i < store->num_files; i++)
    {
        if (!_wcsicmp(store->files[i]->file_path, file_path))
        {
            pri_loaded_file_free(store->files[i]);
            if (i + 1 < store->num_files)
                memmove(&store->files[i], &store->files[i + 1],
                        (store->num_files - i - 1) * sizeof(*store->files));
            store->num_files--;
            free(store->primary_map_name);
            store->primary_map_name = NULL;
            for (i = 0; i < store->num_files; i++)
            {
                if (store->files[i]->num_maps)
                {
                    store->primary_map_name = wcsdup(
                        store->files[i]->maps[store->files[i]->primary_map_idx].simple_name);
                    break;
                }
            }
            break;
        }
    }
    ReleaseSRWLockExclusive(&store->lock);
    return S_OK;
}

/* ==== Context Snapshot & Default Qualifiers ==== */
void mrm_context_snapshot_init(struct mrm_context_snapshot *snap)
{
    memset(snap, 0, sizeof(*snap));
}

void mrm_context_snapshot_free(struct mrm_context_snapshot *snap)
{
    UINT32 i;
    if (!snap) return;
    for (i = 0; i < snap->count; i++)
    {
        free(snap->entries[i].key);
        free(snap->entries[i].value);
    }
    free(snap->entries);
    memset(snap, 0, sizeof(*snap));
}

HRESULT mrm_context_snapshot_set(struct mrm_context_snapshot *snap, const WCHAR *key, const WCHAR *value)
{
    UINT32 i;
    WCHAR *vdup;

    if (!snap || !key || !key[0]) return E_INVALIDARG;
    if (!(vdup = wcsdup(value ? value : L""))) return E_OUTOFMEMORY;

    for (i = 0; i < snap->count; i++)
    {
        if (!_wcsicmp(snap->entries[i].key, key))
        {
            free(snap->entries[i].value);
            snap->entries[i].value = vdup;
            return S_OK;
        }
    }

    if (snap->count == snap->cap)
    {
        UINT32 ncap = snap->cap ? snap->cap * 2 : 16;
        struct mrm_qual_kv *narr = realloc(snap->entries, ncap * sizeof(*narr));
        if (!narr) { free(vdup); return E_OUTOFMEMORY; }
        snap->entries = narr;
        snap->cap = ncap;
    }

    if (!(snap->entries[snap->count].key = wcsdup(key)))
    {
        free(vdup);
        return E_OUTOFMEMORY;
    }
    snap->entries[snap->count].value = vdup;
    snap->count++;
    return S_OK;
}

const WCHAR *mrm_context_snapshot_get(const struct mrm_context_snapshot *snap, const WCHAR *key)
{
    UINT32 i;
    if (!snap || !key) return NULL;
    for (i = 0; i < snap->count; i++)
    {
        if (!_wcsicmp(snap->entries[i].key, key))
            return snap->entries[i].value;
    }
    return NULL;
}

HRESULT mrm_context_snapshot_populate_defaults(struct mrm_context_snapshot *snap)
{
    HSTRING hlangs = NULL;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH] = {0};
    WCHAR region[16] = {0};
    const WCHAR *lang_list = L"en-US";
    const WCHAR *theme = L"light";
    const WCHAR *layout = L"LTR";
    DWORD light_theme = 1, sz = sizeof(light_theme);
    INT dir = 0;

    if (SUCCEEDED(GetUserLanguages(L';', &hlangs)) && hlangs && !WindowsIsStringEmpty(hlangs))
        lang_list = WindowsGetStringRawBuffer(hlangs, NULL);
    else if (GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)) > 0 && locale[0])
        lang_list = locale;

    if (!GetUserDefaultGeoName(region, ARRAY_SIZE(region)) || !region[0])
        wcscpy(region, L"US");

    if (RegGetValueW(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light_theme, &sz) == ERROR_SUCCESS)
    {
        theme = light_theme ? L"light" : L"dark";
    }

    if (SUCCEEDED(GetApplicationLayoutDirection(NULL, &dir)) && dir == 1)
        layout = L"RTL";

    mrm_context_snapshot_set(snap, L"Language", lang_list);
    mrm_context_snapshot_set(snap, L"Contrast", L"standard");
    mrm_context_snapshot_set(snap, L"Scale", L"100");
    mrm_context_snapshot_set(snap, L"HomeRegion", region);
    mrm_context_snapshot_set(snap, L"TargetSize", L"");
    mrm_context_snapshot_set(snap, L"LayoutDirection", layout);
    mrm_context_snapshot_set(snap, L"Theme", theme);
    mrm_context_snapshot_set(snap, L"AlternateForm", L"");
    mrm_context_snapshot_set(snap, L"DXFeatureLevel", L"DX11");
    mrm_context_snapshot_set(snap, L"Configuration", L"");
    mrm_context_snapshot_set(snap, L"DeviceFamily", L"Desktop");
    mrm_context_snapshot_set(snap, L"Custom", L"");

    if (hlangs) WindowsDeleteString(hlangs);
    return S_OK;
}

/* ==== Qualifier Scoring & Candidate Ranking (spec §3.4.2.5) ==== */
static double score_single_qualifier(const struct pri_qualifier *q, const struct mrm_context_snapshot *ctx)
{
    const WCHAR *qname = mrm_qualifier_type_name(q->type);
    const WCHAR *cval = mrm_context_snapshot_get(ctx, qname);
    const WCHAR *qval = q->value ? q->value : L"";

    if (!cval || !cval[0]) return 0.0;

    switch (q->type)
    {
    case MRM_QUAL_LANGUAGE:
    {
        double sc = 0.0;
        if (SUCCEEDED(GetDistanceOfClosestLanguageInList(qval, cval, L';', &sc)))
        {
            if (sc < 0.0) sc = 0.0;
            if (sc > 1.0) sc = 1.0;
            return sc;
        }
        return !_wcsicmp(qval, cval) ? 1.0 : 0.0;
    }
    case MRM_QUAL_SCALE:
    {
        long c_scale = wcstol(qval, NULL, 10);
        long s_scale = wcstol(cval, NULL, 10);
        if (c_scale <= 0 || s_scale <= 0) return !_wcsicmp(qval, cval) ? 1.0 : 0.0;
        if (c_scale == s_scale) return 1.0;
        if (c_scale > s_scale)
            return 0.5 + 0.49 * ((double)s_scale / (double)c_scale);
        return 0.5 * ((double)c_scale / (double)s_scale);
    }
    case MRM_QUAL_HOME_REGION:
    {
        double close = 0.0;
        if (!_wcsicmp(qval, cval)) return 1.0;
        if (SUCCEEDED(GetClosenessOfUnIsoRegionTags(qval, cval, &close)) && close > 0.0)
            return close > 1.0 ? 1.0 : close;
        return 0.0;
    }
    case MRM_QUAL_TARGET_SIZE:
    {
        long c_sz = wcstol(qval, NULL, 10);
        long s_sz = wcstol(cval, NULL, 10);
        if (c_sz <= 0 || s_sz <= 0) return !_wcsicmp(qval, cval) ? 1.0 : 0.0;
        if (c_sz == s_sz) return 1.0;
        if (c_sz > s_sz) return 0.5 + 0.49 * ((double)s_sz / (double)c_sz);
        return 0.5 * ((double)c_sz / (double)s_sz);
    }
    default:
        return !_wcsicmp(qval, cval) ? 1.0 : 0.0;
    }
}

static int compare_eval_scores(const struct mrm_eval_candidate *a, UINT32 a_order,
                               const struct mrm_eval_candidate *b, UINT32 b_order)
{
    int a_qualified_match = (a->is_match && a->cand->num_qualifiers > 0) ? 1 : 0;
    int b_qualified_match = (b->is_match && b->cand->num_qualifiers > 0) ? 1 : 0;

    /* 1. Qualified match beats neutral default, which beats match-as-default, which beats non-match */
    if (a->is_match != b->is_match) return b->is_match - a->is_match;
    if (a_qualified_match != b_qualified_match) return b_qualified_match - a_qualified_match;

    if (a_qualified_match && b_qualified_match)
    {
        if (a->top_priority != b->top_priority)
            return (a->top_priority < b->top_priority) ? 1 : -1;
        if (a->top_score != b->top_score)
            return (a->top_score < b->top_score) ? 1 : -1;
    }

    if (a->is_match_as_default != b->is_match_as_default)
        return b->is_match_as_default - a->is_match_as_default;
    if (a->fallback_score != b->fallback_score)
        return (a->fallback_score < b->fallback_score) ? 1 : -1;
    if (a->is_default != b->is_default)
        return b->is_default - a->is_default;

    /* Original PRI declaration order */
    if (a_order != b_order)
        return (a_order < b_order) ? -1 : 1;
    return 0;
}

static int compare_eval_candidates(const void *pa, const void *pb)
{
    const struct mrm_eval_candidate *a = pa;
    const struct mrm_eval_candidate *b = pb;
    return compare_eval_scores(a, a->cand->decl_order, b, b->cand->decl_order);
}

static void evaluate_candidate_score(const struct pri_candidate *c,
                                     const struct mrm_context_snapshot *ctx,
                                     struct mrm_eval_candidate *ev)
{
    UINT32 j;
    BOOL all_matched = TRUE;
    BOOL used_fallback = FALSE;
    BOOL all_default = TRUE;
    UINT16 best_prio = 0;
    double best_sc = 0.0;
    double min_fb = 1.0;

    memset(ev, 0, sizeof(*ev));
    ev->cand = (struct pri_candidate *)c;

    if (c->num_qualifiers == 0)
    {
        ev->is_default = TRUE;
        ev->is_match = TRUE;
        ev->is_match_as_default = FALSE;
        ev->top_priority = 0;
        ev->top_score = 0.0;
        return;
    }

    for (j = 0; j < c->num_qualifiers; j++)
    {
        const struct pri_qualifier *q = &c->qualifiers[j];
        double sc = score_single_qualifier(q, ctx);
        BOOL qmatch = (sc > 0.0);
        BOOL qdef = (q->fallback_score > 0.0);

        if (!qdef) all_default = FALSE;
        if (qmatch)
        {
            if (q->priority > best_prio || (q->priority == best_prio && sc > best_sc))
            {
                best_prio = q->priority;
                best_sc = sc;
            }
        }
        else if (qdef)
        {
            used_fallback = TRUE;
            if (q->fallback_score < min_fb) min_fb = q->fallback_score;
        }
        else
        {
            all_matched = FALSE;
        }
    }

    ev->is_default = all_default;
    if (all_matched && !used_fallback)
    {
        ev->is_match = TRUE;
        ev->is_match_as_default = FALSE;
        ev->top_priority = best_prio;
        ev->top_score = best_sc;
    }
    else if (all_matched && used_fallback)
    {
        ev->is_match = FALSE;
        ev->is_match_as_default = TRUE;
        ev->fallback_score = min_fb;
    }
    else
    {
        ev->is_match = FALSE;
        ev->is_match_as_default = FALSE;
    }
}

void mrm_eval_candidates_free(struct mrm_eval_candidate *evals, UINT32 count)
{
    UINT32 i, j;
    if (!evals) return;
    for (i = 0; i < count; i++)
    {
        for (j = 0; j < evals[i].num_quals; j++)
            free(evals[i].quals[j].value);
        free(evals[i].quals);
    }
    free(evals);
}

HRESULT mrm_evaluate_candidates(const struct pri_candidate *cands, UINT32 num_cands,
                                const struct mrm_context_snapshot *ctx,
                                struct mrm_eval_candidate **out_evals, UINT32 *out_count)
{
    struct mrm_eval_candidate *evals;
    UINT32 i, j;

    *out_evals = NULL;
    *out_count = 0;
    if (!num_cands) return S_OK;

    if (!(evals = calloc(num_cands, sizeof(*evals)))) return E_OUTOFMEMORY;

    for (i = 0; i < num_cands; i++)
    {
        const struct pri_candidate *c = &cands[i];
        struct mrm_eval_candidate *ev = &evals[i];
        ev->cand = (struct pri_candidate *)c;

        if (c->num_qualifiers == 0)
        {
            ev->is_default = TRUE;
            ev->is_match = TRUE;
            ev->is_match_as_default = FALSE;
            ev->top_priority = 0;
            ev->top_score = 0.0;
            continue;
        }

        ev->quals = calloc(c->num_qualifiers, sizeof(*ev->quals));
        if (!ev->quals)
        {
            mrm_eval_candidates_free(evals, num_cands);
            return E_OUTOFMEMORY;
        }
        ev->num_quals = c->num_qualifiers;

        {
            BOOL all_matched = TRUE;
            BOOL used_fallback = FALSE;
            BOOL all_default = TRUE;
            UINT16 best_prio = 0;
            double best_sc = 0.0;
            double min_fb = 1.0;

            for (j = 0; j < c->num_qualifiers; j++)
            {
                const struct pri_qualifier *q = &c->qualifiers[j];
                double sc = score_single_qualifier(q, ctx);
                BOOL qmatch = (sc > 0.0);
                BOOL qdef = (q->fallback_score > 0.0);

                ev->quals[j].name = mrm_qualifier_type_name(q->type);
                ev->quals[j].value = wcsdup(q->value ? q->value : L"");
                if (!ev->quals[j].value)
                {
                    mrm_eval_candidates_free(evals, num_cands);
                    return E_OUTOFMEMORY;
                }
                ev->quals[j].priority = q->priority;
                ev->quals[j].is_default = qdef;
                ev->quals[j].is_match = qmatch;
                ev->quals[j].score = qmatch ? sc : q->fallback_score;

                if (!qdef) all_default = FALSE;
                if (qmatch)
                {
                    if (q->priority > best_prio || (q->priority == best_prio && sc > best_sc))
                    {
                        best_prio = q->priority;
                        best_sc = sc;
                    }
                }
                else if (qdef)
                {
                    used_fallback = TRUE;
                    if (q->fallback_score < min_fb) min_fb = q->fallback_score;
                }
                else
                {
                    all_matched = FALSE;
                }
            }

            ev->is_default = all_default;
            if (all_matched && !used_fallback)
            {
                ev->is_match = TRUE;
                ev->is_match_as_default = FALSE;
                ev->top_priority = best_prio;
                ev->top_score = best_sc;
            }
            else if (all_matched && used_fallback)
            {
                ev->is_match = FALSE;
                ev->is_match_as_default = TRUE;
                ev->fallback_score = min_fb;
            }
            else
            {
                ev->is_match = FALSE;
                ev->is_match_as_default = FALSE;
            }
        }
    }

    qsort(evals, num_cands, sizeof(*evals), compare_eval_candidates);
    *out_evals = evals;
    *out_count = num_cands;
    return S_OK;
}

/* ==== ms-resource:// & @{Pkg?ms-resource://...} URI Parser (spec §3.4.3) ==== */
BOOL mrm_is_resource_reference_str(const WCHAR *ref)
{
    size_t len;
    if (!ref || !ref[0]) return FALSE;

    if (!_wcsnicmp(ref, L"ms-resource:", 12))
    {
        const WCHAR *rest = ref + 12;
        if (!rest[0]) return FALSE;
        /* Either ms-resource://[auth]/<path> or shorthand ms-resource:<key> */
        if (rest[0] == L'/' && rest[1] == L'/')
        {
            const WCHAR *slash = wcschr(rest + 2, L'/');
            return slash && slash[1] != 0;
        }
        return TRUE;
    }

    /* Indirect reference: @{PackageOrPri?ms-resource://...} */
    len = wcslen(ref);
    if (len >= 6 && ref[0] == L'@' && ref[1] == L'{' && ref[len - 1] == L'}')
    {
        const WCHAR *q = wcschr(ref + 2, L'?');
        if (q && q > ref + 2 && q + 1 < ref + len - 1)
            return TRUE;
    }
    return FALSE;
}

BOOL mrm_parse_resource_uri(const WCHAR *input, WCHAR **out_pkg, WCHAR **out_map, WCHAR **out_path)
{
    WCHAR *inner = NULL;
    const WCHAR *uri = input;
    size_t len;

    if (out_pkg) *out_pkg = NULL;
    if (out_map) *out_map = NULL;
    if (out_path) *out_path = NULL;
    if (!input || !input[0]) return FALSE;

    /* Unwrap @{Package?ms-resource:...} */
    len = wcslen(input);
    if (len >= 6 && input[0] == L'@' && input[1] == L'{' && input[len - 1] == L'}')
    {
        const WCHAR *q = wcschr(input + 2, L'?');
        if (!q || q == input + 2) return FALSE;
        if (out_pkg)
        {
            size_t pkglen = (size_t)(q - (input + 2));
            if (!(*out_pkg = malloc((pkglen + 1) * sizeof(WCHAR)))) return FALSE;
            memcpy(*out_pkg, input + 2, pkglen * sizeof(WCHAR));
            (*out_pkg)[pkglen] = 0;
        }
        {
            size_t ilen = (size_t)((input + len - 1) - (q + 1));
            if (!(inner = malloc((ilen + 1) * sizeof(WCHAR)))) { if (out_pkg) { free(*out_pkg); *out_pkg = NULL; } return FALSE; }
            memcpy(inner, q + 1, ilen * sizeof(WCHAR));
            inner[ilen] = 0;
            uri = inner;
        }
    }

    if (!_wcsnicmp(uri, L"ms-appx://", 10) || !_wcsnicmp(uri, L"ms-appx-web://", 14))
    {
        const WCHAR *auth = uri + (!_wcsnicmp(uri, L"ms-appx-web://", 14) ? 14 : 10);
        const WCHAR *slash = wcschr(auth, L'/');
        const WCHAR *path, *end;
        size_t plen;

        if (!slash) goto fail;
        if (slash > auth && out_map)
        {
            size_t mlen = (size_t)(slash - auth);
            *out_map = malloc((mlen + 1) * sizeof(WCHAR));
            if (!*out_map) goto fail;
            memcpy(*out_map, auth, mlen * sizeof(WCHAR));
            (*out_map)[mlen] = 0;
        }
        path = slash + 1;
        while (*path == L'/' || *path == L'\\') path++;
        end = path;
        while (*end && *end != L'?' && *end != L'#') end++;
        plen = (size_t)(end - path);
        if (!plen) goto fail;
        if (out_path)
        {
            WCHAR *c;
            *out_path = malloc((6 + plen + 1) * sizeof(WCHAR));
            if (!*out_path) goto fail;
            memcpy(*out_path, L"Files/", 6 * sizeof(WCHAR));
            memcpy(*out_path + 6, path, plen * sizeof(WCHAR));
            (*out_path)[6 + plen] = 0;
            for (c = *out_path; *c; c++) if (*c == L'\\') *c = L'/';
        }
        free(inner);
        return TRUE;
    }

    if (!_wcsnicmp(uri, L"ms-resource:", 12))
    {
        const WCHAR *p = uri + 12;
        if (p[0] == L'/' && p[1] == L'/')
        {
            const WCHAR *auth = p + 2;
            const WCHAR *slash = wcschr(auth, L'/');
            const WCHAR *path;
            if (!slash || !slash[1]) goto fail;
            if (slash > auth && out_map)
            {
                size_t mlen = (size_t)(slash - auth);
                *out_map = malloc((mlen + 1) * sizeof(WCHAR));
                if (!*out_map) goto fail;
                memcpy(*out_map, auth, mlen * sizeof(WCHAR));
                (*out_map)[mlen] = 0;
            }
            path = slash + 1;
            while (*path == L'/') path++;
            if (!*path) goto fail;
            if (out_path && !(*out_path = wcsdup(path))) goto fail;
        }
        else
        {
            /* Shorthand ms-resource:AppDisplayName, ms-resource:Button/Content, or ms-resource:/Resources/Key */
            BOOL rooted = (*p == L'/');
            while (*p == L'/') p++;
            if (!*p) goto fail;
            if (out_path)
            {
                if (rooted || !_wcsnicmp(p, L"Resources/", 10) || !_wcsnicmp(p, L"Files/", 6))
                    *out_path = wcsdup(p);
                else
                {
                    size_t nlen = 10 + wcslen(p) + 1;
                    *out_path = malloc(nlen * sizeof(WCHAR));
                    if (*out_path) swprintf(*out_path, nlen, L"Resources/%s", p);
                }
                if (!*out_path) goto fail;
            }
        }
        if (out_path && *out_path)
        {
            WCHAR *c;
            for (c = *out_path; *c; c++) if (*c == L'\\') *c = L'/';
        }
        free(inner);
        return TRUE;
    }

    /* Plain relative key (for direct queue queries) */
    if (out_path)
    {
        const WCHAR *p = uri;
        while (*p == L'/' || *p == L'\\') p++;
        if (!*p) goto fail;
        if (!(*out_path = wcsdup(p))) goto fail;
        {
            WCHAR *c;
            for (c = *out_path; *c; c++) if (*c == L'\\') *c = L'/';
        }
    }
    free(inner);
    return TRUE;

fail:
    free(inner);
    if (out_pkg) { free(*out_pkg); *out_pkg = NULL; }
    if (out_map) { free(*out_map); *out_map = NULL; }
    if (out_path) { free(*out_path); *out_path = NULL; }
    return FALSE;
}

/* ==== Store Query Helpers ==== */
static BOOL map_matches_name(const struct mrm_store *store, const struct pri_resource_map *rm,
                             const WCHAR *map_name)
{
    if (!map_name || !map_name[0])
    {
        if (store->primary_map_name && store->primary_map_name[0])
            return !_wcsicmp(rm->simple_name, store->primary_map_name);
        return TRUE;
    }
    return !_wcsicmp(rm->simple_name, map_name);
}

HRESULT mrm_store_collect_candidates(struct mrm_store *store, const WCHAR *map_name,
                                     const WCHAR *resource_path,
                                     struct pri_candidate **out_cands, UINT32 *out_count,
                                     WCHAR **out_resolved_map)
{
    struct pri_candidate *arr = NULL;
    UINT32 count = 0, cap = 0;
    UINT32 f, m, c;
    BOOL map_found = FALSE;
    const WCHAR *resolved_map = NULL;

    *out_cands = NULL;
    *out_count = 0;
    if (out_resolved_map) *out_resolved_map = NULL;
    if (!store || !resource_path || !resource_path[0])
        return HRESULT_FROM_WIN32(ERROR_MRM_NAMED_RESOURCE_NOT_FOUND);

    AcquireSRWLockShared(&store->lock);
    if (!store->num_files)
    {
        ReleaseSRWLockShared(&store->lock);
        return HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND);
    }

    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            struct pri_resource_map *rm = &lf->maps[m];
            struct pri_named_resource *item;
            if (!map_matches_name(store, rm, map_name)) continue;
            map_found = TRUE;
            if (!resolved_map) resolved_map = rm->simple_name;

            item = resmap_find_item(rm, resource_path);
            if (item)
            {
                for (c = 0; c < item->num_candidates; c++)
                {
                    if (count == cap)
                    {
                        UINT32 ncap = cap ? cap * 2 : 4;
                        struct pri_candidate *narr = realloc(arr, ncap * sizeof(*narr));
                        if (!narr)
                        {
                            UINT32 k;
                            for (k = 0; k < count; k++) pri_candidate_free_fields(&arr[k]);
                            free(arr);
                            ReleaseSRWLockShared(&store->lock);
                            return E_OUTOFMEMORY;
                        }
                        arr = narr;
                        cap = ncap;
                    }
                    if (FAILED(pri_candidate_clone(&item->candidates[c], &arr[count])))
                    {
                        UINT32 k;
                        for (k = 0; k < count; k++) pri_candidate_free_fields(&arr[k]);
                        free(arr);
                        ReleaseSRWLockShared(&store->lock);
                        return E_OUTOFMEMORY;
                    }
                    arr[count].decl_order = count;
                    count++;
                }
            }
        }
    }

    if (out_resolved_map && resolved_map)
        *out_resolved_map = wcsdup(resolved_map);
    ReleaseSRWLockShared(&store->lock);

    if (!map_found)
        return HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND);
    if (!count)
        return HRESULT_FROM_WIN32(ERROR_MRM_NAMED_RESOURCE_NOT_FOUND);

    *out_cands = arr;
    *out_count = count;
    return S_OK;
}

HRESULT mrm_store_resolve_string(struct mrm_store *store, const WCHAR *map_name,
                                 const WCHAR *resource_path, const struct mrm_context_snapshot *ctx,
                                 WCHAR **out_str)
{
    struct mrm_eval_candidate best;
    UINT32 best_order = 0, cand_count = 0;
    UINT32 f, m, c;
    BOOL map_found = FALSE;
    HRESULT hr = S_OK;

    *out_str = NULL;
    if (!store || !resource_path || !resource_path[0])
        return HRESULT_FROM_WIN32(ERROR_MRM_NAMED_RESOURCE_NOT_FOUND);

    memset(&best, 0, sizeof(best));
    AcquireSRWLockShared(&store->lock);
    if (!store->num_files)
    {
        ReleaseSRWLockShared(&store->lock);
        return HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND);
    }

    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            struct pri_resource_map *rm = &lf->maps[m];
            struct pri_named_resource *item;
            if (!map_matches_name(store, rm, map_name)) continue;
            map_found = TRUE;

            item = resmap_find_item(rm, resource_path);
            if (item)
            {
                for (c = 0; c < item->num_candidates; c++)
                {
                    struct mrm_eval_candidate cur;
                    evaluate_candidate_score(&item->candidates[c], ctx, &cur);
                    if (!cand_count || compare_eval_scores(&cur, cand_count, &best, best_order) < 0)
                    {
                        best = cur;
                        best_order = cand_count;
                    }
                    cand_count++;
                }
            }
        }
    }

    if (!map_found)
        hr = HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND);
    else if (!cand_count)
        hr = HRESULT_FROM_WIN32(ERROR_MRM_NAMED_RESOURCE_NOT_FOUND);
    else if (!best.is_match && !best.is_match_as_default && !best.is_default)
        hr = HRESULT_FROM_WIN32(ERROR_MRM_NO_MATCH_OR_DEFAULT_CANDIDATE);
    else if (best.cand->kind == ResourceCandidateKind_EmbeddedData)
        hr = HRESULT_FROM_WIN32(ERROR_MRM_RESOURCE_TYPE_MISMATCH);
    else
    {
        *out_str = wcsdup(best.cand->value_str ? best.cand->value_str : L"");
        if (!*out_str) hr = E_OUTOFMEMORY;
    }

    ReleaseSRWLockShared(&store->lock);
    return hr;
}

BOOL mrm_store_has_item(struct mrm_store *store, const WCHAR *map_name, const WCHAR *resource_path);
BOOL mrm_store_has_item(struct mrm_store *store, const WCHAR *map_name, const WCHAR *resource_path)
{
    UINT32 f, m;
    BOOL found = FALSE;

    if (!store || !resource_path || !resource_path[0]) return FALSE;

    AcquireSRWLockShared(&store->lock);
    for (f = 0; f < store->num_files && !found; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            struct pri_resource_map *rm = &lf->maps[m];
            struct pri_named_resource *item;
            if (!map_matches_name(store, rm, map_name)) continue;
            item = resmap_find_item(rm, resource_path);
            if (item && item->num_candidates)
            {
                found = TRUE;
                break;
            }
        }
    }
    ReleaseSRWLockShared(&store->lock);
    return found;
}

BOOL mrm_store_has_subtree(struct mrm_store *store, const WCHAR *map_name, const WCHAR *prefix)
{
    UINT32 f, m, i;
    size_t plen;
    BOOL found = FALSE;

    if (!store) return FALSE;
    plen = prefix ? wcslen(prefix) : 0;

    AcquireSRWLockShared(&store->lock);
    for (f = 0; f < store->num_files && !found; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps && !found; m++)
        {
            struct pri_resource_map *rm = &lf->maps[m];
            if (!map_matches_name(store, rm, map_name)) continue;
            if (!plen) { found = TRUE; break; }
            for (i = 0; i < rm->num_items; i++)
            {
                if (!_wcsnicmp(rm->items[i].name, prefix, plen) &&
                    rm->items[i].name[plen] == L'/')
                {
                    found = TRUE;
                    break;
                }
            }
        }
    }
    ReleaseSRWLockShared(&store->lock);
    return found;
}

HRESULT mrm_store_count_items(struct mrm_store *store, const WCHAR *map_name, const WCHAR *prefix,
                              UINT32 *out_count);
HRESULT mrm_store_count_items(struct mrm_store *store, const WCHAR *map_name, const WCHAR *prefix,
                              UINT32 *out_count)
{
    const struct pri_resource_map *single_rm = NULL;
    const WCHAR **seen = NULL;
    UINT32 seen_cap = 0, matching_maps = 0, count = 0;
    UINT32 f, m, i;
    size_t plen = prefix ? wcslen(prefix) : 0;

    if (!out_count) return E_INVALIDARG;
    *out_count = 0;
    if (!store) return S_OK;

    AcquireSRWLockShared(&store->lock);
    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            if (map_matches_name(store, &lf->maps[m], map_name))
            {
                matching_maps++;
                single_rm = &lf->maps[m];
            }
        }
    }

    if (!matching_maps)
    {
        ReleaseSRWLockShared(&store->lock);
        return S_OK;
    }

    if (matching_maps == 1)
    {
        for (i = 0; i < single_rm->num_items; i++)
        {
            const WCHAR *name = single_rm->items[i].name;
            const WCHAR *rel = name;
            if (plen)
            {
                if (_wcsnicmp(name, prefix, plen) || name[plen] != L'/') continue;
                rel = name + plen + 1;
            }
            if (!rel[0]) continue;
            count++;
        }
        ReleaseSRWLockShared(&store->lock);
        *out_count = count;
        return S_OK;
    }

    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            struct pri_resource_map *rm = &lf->maps[m];
            if (!map_matches_name(store, rm, map_name)) continue;
            for (i = 0; i < rm->num_items; i++)
            {
                const WCHAR *name = rm->items[i].name;
                const WCHAR *rel = name;
                UINT32 h, mask, slot;
                BOOL dup = FALSE;

                if (plen)
                {
                    if (_wcsnicmp(name, prefix, plen) || name[plen] != L'/') continue;
                    rel = name + plen + 1;
                }
                if (!rel[0]) continue;

                h = resmap_hash_ci(rel);
                if (seen_cap)
                {
                    mask = seen_cap - 1;
                    slot = h & mask;
                    while (seen[slot])
                    {
                        if (!_wcsicmp(seen[slot], rel)) { dup = TRUE; break; }
                        slot = (slot + 1) & mask;
                    }
                }
                if (dup) continue;

                if (!seen_cap || (UINT64)(count + 1) * 10 >= (UINT64)seen_cap * 7)
                {
                    UINT32 ncap = seen_cap ? seen_cap * 2 : 64;
                    const WCHAR **nb = calloc(ncap, sizeof(*nb));
                    UINT32 k;
                    if (!nb)
                    {
                        free(seen);
                        ReleaseSRWLockShared(&store->lock);
                        return E_OUTOFMEMORY;
                    }
                    for (k = 0; k < seen_cap; k++)
                    {
                        if (seen[k])
                        {
                            UINT32 s = resmap_hash_ci(seen[k]) & (ncap - 1);
                            while (nb[s]) s = (s + 1) & (ncap - 1);
                            nb[s] = seen[k];
                        }
                    }
                    free(seen);
                    seen = nb;
                    seen_cap = ncap;
                }

                mask = seen_cap - 1;
                slot = h & mask;
                while (seen[slot]) slot = (slot + 1) & mask;
                seen[slot] = rel;
                count++;
            }
        }
    }

    free(seen);
    ReleaseSRWLockShared(&store->lock);
    *out_count = count;
    return S_OK;
}

HRESULT mrm_store_list_items(struct mrm_store *store, const WCHAR *map_name, const WCHAR *prefix,
                             WCHAR ***out_keys, WCHAR ***out_full_paths, UINT32 *out_count)
{
    WCHAR **keys = NULL, **paths = NULL;
    UINT32 *seen_buckets = NULL;
    UINT32 seen_cap = 0, matching_maps = 0;
    const struct pri_resource_map *single_rm = NULL;
    UINT32 count = 0, cap = 0;
    UINT32 f, m, i, k;
    BOOL need_dedup;
    size_t plen = prefix ? wcslen(prefix) : 0;

    *out_keys = NULL;
    *out_full_paths = NULL;
    *out_count = 0;

    AcquireSRWLockShared(&store->lock);
    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            if (map_matches_name(store, &lf->maps[m], map_name))
            {
                matching_maps++;
                single_rm = &lf->maps[m];
            }
        }
    }

    if (!matching_maps)
    {
        ReleaseSRWLockShared(&store->lock);
        return S_OK;
    }

    need_dedup = (matching_maps > 1);
    if (!need_dedup && !plen && single_rm->num_items)
    {
        keys = malloc(single_rm->num_items * sizeof(*keys));
        paths = malloc(single_rm->num_items * sizeof(*paths));
        if (!keys || !paths) goto oom;
        cap = single_rm->num_items;
    }

    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            struct pri_resource_map *rm = &lf->maps[m];
            if (!map_matches_name(store, rm, map_name)) continue;
            for (i = 0; i < rm->num_items; i++)
            {
                const WCHAR *name = rm->items[i].name;
                const WCHAR *rel = name;
                UINT32 h = 0;

                if (plen)
                {
                    if (_wcsnicmp(name, prefix, plen) || name[plen] != L'/') continue;
                    rel = name + plen + 1;
                }
                if (!rel[0]) continue;

                if (need_dedup)
                {
                    BOOL dup = FALSE;
                    h = resmap_hash_ci(rel);
                    if (seen_cap)
                    {
                        UINT32 mask = seen_cap - 1;
                        UINT32 slot = h & mask;
                        while (seen_buckets[slot] != 0xFFFFFFFFu)
                        {
                            if (!_wcsicmp(keys[seen_buckets[slot]], rel)) { dup = TRUE; break; }
                            slot = (slot + 1) & mask;
                        }
                    }
                    if (dup) continue;

                    if (!seen_cap || (UINT64)(count + 1) * 10 >= (UINT64)seen_cap * 7)
                    {
                        UINT32 ncap = seen_cap ? seen_cap * 2 : 64;
                        UINT32 *nb = malloc(ncap * sizeof(*nb));
                        if (!nb) goto oom;
                        memset(nb, 0xFF, ncap * sizeof(*nb));
                        for (k = 0; k < count; k++)
                        {
                            UINT32 s = resmap_hash_ci(keys[k]) & (ncap - 1);
                            while (nb[s] != 0xFFFFFFFFu) s = (s + 1) & (ncap - 1);
                            nb[s] = k;
                        }
                        free(seen_buckets);
                        seen_buckets = nb;
                        seen_cap = ncap;
                    }
                }

                if (count == cap)
                {
                    UINT32 ncap = cap ? cap * 2 : 16;
                    WCHAR **nk = realloc(keys, ncap * sizeof(*nk));
                    WCHAR **np = realloc(paths, ncap * sizeof(*np));
                    if (!nk || !np)
                    {
                        if (nk) keys = nk;
                        if (np) paths = np;
                        goto oom;
                    }
                    keys = nk;
                    paths = np;
                    cap = ncap;
                }

                keys[count] = wcsdup(rel);
                paths[count] = wcsdup(name);
                if (!keys[count] || !paths[count])
                {
                    free(keys[count]);
                    free(paths[count]);
                    goto oom;
                }

                if (need_dedup)
                {
                    UINT32 mask = seen_cap - 1;
                    UINT32 slot = h & mask;
                    while (seen_buckets[slot] != 0xFFFFFFFFu) slot = (slot + 1) & mask;
                    seen_buckets[slot] = count;
                }
                count++;
            }
        }
    }
    free(seen_buckets);
    ReleaseSRWLockShared(&store->lock);

    *out_keys = keys;
    *out_full_paths = paths;
    *out_count = count;
    return S_OK;

oom:
    free(seen_buckets);
    for (k = 0; k < count; k++) { free(keys[k]); free(paths[k]); }
    free(keys);
    free(paths);
    ReleaseSRWLockShared(&store->lock);
    return E_OUTOFMEMORY;
}

HRESULT mrm_store_list_maps(struct mrm_store *store, WCHAR ***out_maps, UINT32 *out_count)
{
    WCHAR **maps = NULL;
    UINT32 count = 0, cap = 0;
    UINT32 f, m, k;

    *out_maps = NULL;
    *out_count = 0;

    AcquireSRWLockShared(&store->lock);
    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            const WCHAR *sname = lf->maps[m].simple_name;
            BOOL dup = FALSE;
            if (!sname || !sname[0]) continue;
            for (k = 0; k < count; k++)
            {
                if (!_wcsicmp(maps[k], sname)) { dup = TRUE; break; }
            }
            if (dup) continue;

            if (count == cap)
            {
                UINT32 ncap = cap ? cap * 2 : 8;
                WCHAR **nm = realloc(maps, ncap * sizeof(*nm));
                if (!nm)
                {
                    for (k = 0; k < count; k++) free(maps[k]);
                    free(maps);
                    ReleaseSRWLockShared(&store->lock);
                    return E_OUTOFMEMORY;
                }
                maps = nm;
                cap = ncap;
            }
            if (!(maps[count] = wcsdup(sname)))
            {
                for (k = 0; k < count; k++) free(maps[k]);
                free(maps);
                ReleaseSRWLockShared(&store->lock);
                return E_OUTOFMEMORY;
            }
            count++;
        }
    }
    ReleaseSRWLockShared(&store->lock);

    *out_maps = maps;
    *out_count = count;
    return S_OK;
}

HRESULT mrm_store_get_layout_info(struct mrm_store *store, const WCHAR *map_name,
                                  ResourceLayoutInfo *info)
{
    UINT32 f, m;
    memset(info, 0, sizeof(*info));

    AcquireSRWLockShared(&store->lock);
    for (f = 0; f < store->num_files; f++)
    {
        struct pri_loaded_file *lf = store->files[f];
        for (m = 0; m < lf->num_maps; m++)
        {
            struct pri_resource_map *rm = &lf->maps[m];
            if (!map_matches_name(store, rm, map_name)) continue;
            info->MajorVersion = rm->major_ver;
            info->MinorVersion = rm->minor_ver;
            info->ResourceSubtreeCount = rm->num_scopes;
            info->NamedResourceCount = rm->num_items;
            info->Checksum = (INT32)rm->checksum;
            ReleaseSRWLockShared(&store->lock);
            return S_OK;
        }
    }
    ReleaseSRWLockShared(&store->lock);
    return HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND);
}
