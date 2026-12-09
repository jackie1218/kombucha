/*
 * BCP-47 static subtag registry and UN M.49 hierarchy tables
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

#ifndef __BCP47_DATA_H__
#define __BCP47_DATA_H__

#include "windef.h"

struct bcp47_lang_entry
{
    const char *tag;            /* lowercase ISO 639 code (sorted) */
    const char *preferred;      /* Preferred-Value replacement or NULL */
    const char *default_script; /* 4-char Titlecase script or NULL */
    BOOL suppress_script;       /* TRUE if default_script is suppressible */
};

struct bcp47_script_entry
{
    const char *code;           /* 4-char Titlecase ISO 15924 code (sorted) */
    INT directionality;         /* 0=LTR, 1=RTL, 2=TTB_LTR, 3=TTB_RTL */
    const WCHAR *english_name;  /* localized/English script name */
};

struct bcp47_region_entry
{
    const char *tag;            /* UPPERCASE alpha-2 or 3-digit M.49 (sorted) */
    const char *preferred;      /* Preferred-Value replacement or NULL */
    USHORT m49_code;            /* numeric UN M.49 code */
    USHORT parent_code;         /* immediate parent UN M.49 code (0 for World) */
    BOOL is_macro;              /* TRUE for UN M.49 composite macro-region (>= 2) */
};

struct bcp47_grandfathered_entry
{
    const char *tag;            /* RFC 5646 grandfathered tag (lowercase, sorted) */
    const char *preferred;      /* Preferred-Value replacement or NULL if irregular */
};

struct bcp47_extlang_entry
{
    const char *extlang;        /* 3-letter extlang (lowercase, sorted) */
    const char *prefix;         /* required primary language prefix */
};

struct bcp47_likely_script_entry
{
    const char *lang;           /* primary language (lowercase) */
    const char *region;         /* region (UPPERCASE) */
    const char *script;         /* resolved 4-letter Titlecase script */
};

struct bcp47_pseudo_entry
{
    const char *canonical;      /* canonical literal spelling */
    const char *sem_lang;       /* semantic primary language */
    const char *sem_script;     /* semantic script */
    const char *sem_region;     /* semantic region or NULL */
    LCID lcid;                  /* explicit LCID override or 0 */
};

struct bcp47_mui_entry
{
    const char *lang;           /* primary language */
    const char *script;         /* script or NULL (wildcard) */
    const char *region;         /* region or NULL (wildcard) */
    const char *variant;        /* variant or NULL (wildcard) */
    const char *mui_tag;        /* target Windows MUI tag */
};

struct bcp47_abbrev_entry
{
    const char *lang;
    const char *script;         /* optional or NULL */
    const WCHAR *abbrev;
};

struct bcp47_variant_entry
{
    const char *variant;        /* lowercase variant */
    UINT8 compact_id;           /* 1..0x54 (0x4B = tarask, 0x51 = valencia) */
};

extern const struct bcp47_lang_entry bcp47_langs[];
extern const size_t bcp47_langs_count;

extern const struct bcp47_script_entry bcp47_scripts[];
extern const size_t bcp47_scripts_count;

extern const struct bcp47_region_entry bcp47_regions[];
extern const size_t bcp47_regions_count;

extern const struct bcp47_grandfathered_entry bcp47_grandfathered[];
extern const size_t bcp47_grandfathered_count;

extern const struct bcp47_extlang_entry bcp47_extlangs[];
extern const size_t bcp47_extlangs_count;

extern const struct bcp47_likely_script_entry bcp47_likely_scripts[];
extern const size_t bcp47_likely_scripts_count;

extern const struct bcp47_pseudo_entry bcp47_pseudo_locales[];
extern const size_t bcp47_pseudo_locales_count;

extern const struct bcp47_mui_entry bcp47_mui_table[];
extern const size_t bcp47_mui_table_count;

extern const struct bcp47_abbrev_entry bcp47_abbrev_table[];
extern const size_t bcp47_abbrev_table_count;

extern const struct bcp47_variant_entry bcp47_variants[];
extern const size_t bcp47_variants_count;

/* Compact tag limits (38-bit layout) */
#define BCP47_MAX_LANG_ID    0x21C5
#define BCP47_MAX_SCRIPT_ID  0x00ED
#define BCP47_MAX_REGION_ID  0x0155
#define BCP47_MAX_VARIANT_ID 0x0054

/* Private-use primary languages qaa..qtz occupy 520 contiguous IDs after bcp47_langs_count */
#define BCP47_PRIVATE_LANG_BASE 0x1000
#define BCP47_PRIVATE_LANG_COUNT (20 * 26)

const struct bcp47_lang_entry *bcp47_find_lang(const char *tag, UINT16 *id_out);
const struct bcp47_script_entry *bcp47_find_script(const char *code, UINT16 *id_out);
const struct bcp47_region_entry *bcp47_find_region(const char *tag, UINT16 *id_out);
const struct bcp47_region_entry *bcp47_find_region_by_m49(USHORT m49_code);
const struct bcp47_grandfathered_entry *bcp47_find_grandfathered(const char *tag);
const struct bcp47_extlang_entry *bcp47_find_extlang(const char *extlang);
const char *bcp47_find_likely_script(const char *lang, const char *region);
const struct bcp47_pseudo_entry *bcp47_find_pseudo(const char *tag, int *idx_out);
UINT8 bcp47_find_variant_id(const char *variant);
const char *bcp47_variant_from_id(UINT8 id);
BOOL bcp47_lang_from_id(UINT16 id, char *out, size_t out_len);

#endif /* __BCP47_DATA_H__ */
