/*
 * Clean-room BCP-47 core parser, formatter, scorer, and user-language engine
 * Shared between bcp47langs.dll and bcp47mrm.dll (via PARENTSRC).
 *
 * Copyright 2025 Wine contributors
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

#ifndef __BCP47_CORE_H__
#define __BCP47_CORE_H__

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winstring.h"
#include "bcp47_data.h"

#define BCP47_MAX_TAG_LEN (LOCALE_NAME_MAX_LENGTH - 1) /* 84 */
#define BCP47_MAX_EXTS 16

/* FormatLanguageTag / FormatLanguageList bitmask */
#define BCP47_FMT_LANGUAGE     0x0001
#define BCP47_FMT_EXTLANG      0x0002
#define BCP47_FMT_SCRIPT       0x0004
#define BCP47_FMT_REGION       0x0008
#define BCP47_FMT_VARIANT      0x0010
#define BCP47_FMT_EXTENSION    0x0020
#define BCP47_FMT_PRIVATE_USE  0x0040
#define BCP47_FMT_FULL         0x0080
#define BCP47_FMT_FORCE_SCRIPT 0x0100
#define BCP47_FMT_MUI          0x0400

struct bcp47_ext
{
    char singleton;
    char value[LOCALE_NAME_MAX_LENGTH];
};

struct bcp47_tag
{
    BOOL well_formed;
    BOOL valid;
    BOOL grandfathered;
    BOOL is_private_use_only;
    BOOL is_pseudo;
    BOOL has_dup_singleton;
    BOOL script_suppressed;
    UINT32 subtag_mask;
    int pseudo_idx;

    char lang[8];
    char extlang[8];
    char script[8];
    char region[8];
    char variants[LOCALE_NAME_MAX_LENGTH];
    struct bcp47_ext exts[BCP47_MAX_EXTS];
    size_t ext_count;
    char private_use[LOCALE_NAME_MAX_LENGTH];
    char irregular[LOCALE_NAME_MAX_LENGTH];

    UINT16 lang_id;
    UINT16 script_id;
    UINT16 region_id;
    USHORT region_m49;
    BOOL region_is_macro;
    UINT8 variant_id;
    INT directionality;
};

struct bcp47_strlist
{
    WCHAR **items;
    size_t count;
    size_t capacity;
};

/* Dynamic wide string list helpers */
void bcp47_strlist_init(struct bcp47_strlist *list);
void bcp47_strlist_free(struct bcp47_strlist *list);
BOOL bcp47_strlist_push(struct bcp47_strlist *list, const WCHAR *str);
BOOL bcp47_strlist_push_unique(struct bcp47_strlist *list, const WCHAR *str);
BOOL bcp47_strlist_split(struct bcp47_strlist *list, const WCHAR *str, WCHAR delim);
BOOL bcp47_strlist_split_n(struct bcp47_strlist *list, const WCHAR *str, size_t total_len, WCHAR delim);
HRESULT bcp47_strlist_join_hstring(const struct bcp47_strlist *list, WCHAR delim, HSTRING *out);
HRESULT bcp47_strlist_join_alloc(const struct bcp47_strlist *list, WCHAR delim, WCHAR **out, size_t *cch_out);

/* Core parsing, formatting, compact tag, directionality, UN M.49, distance, comparison */
void bcp47_parse_w(const WCHAR *str, size_t len, struct bcp47_tag *tag);
HRESULT bcp47_parse_hstring(HSTRING hstr, struct bcp47_tag *tag, BOOL reject_invalid_hstr);
HRESULT bcp47_format_tag(const struct bcp47_tag *tag, UINT32 flags, WCHAR *out, size_t cch_out, size_t *req_out);
BOOL bcp47_get_mui_form(const struct bcp47_tag *tag, WCHAR *out, size_t cch_out);
HRESULT bcp47_compact_encode(const struct bcp47_tag *tag, UINT64 *compact_out);
HRESULT bcp47_compact_decode(UINT64 compact, WCHAR *out, size_t cch_out);

BOOLEAN bcp47_region_is_valid(const WCHAR *region_tag);
USHORT bcp47_region_get_code(const WCHAR *region_tag);
USHORT bcp47_region_get_parent(UINT32 region_code);
HRESULT bcp47_region_get_closeness(const WCHAR *region1, const WCHAR *region2, double *closeness);

HRESULT bcp47_get_similarity(const struct bcp47_tag *a, const struct bcp47_tag *b, double *sim);
INT bcp47_get_distance_parsed(const struct bcp47_tag *a, const struct bcp47_tag *b);
INT bcp47_compare_tags(const WCHAR *tag1, const WCHAR *tag2);

/* Shared process / user-language helpers */
BOOL bcp47_is_packaged_process(void);
HRESULT bcp47_get_user_languages_from_hkey(HKEY root_key, struct bcp47_strlist *out);
HRESULT bcp47_get_current_user_languages(struct bcp47_strlist *out);
HRESULT bcp47_get_ui_languages(DWORD flags, struct bcp47_strlist *out);
HRESULT bcp47_resolve_languages_list(const struct bcp47_strlist *candidates,
                                     const struct bcp47_strlist *preferred,
                                     struct bcp47_strlist *out);

#endif /* __BCP47_CORE_H__ */
