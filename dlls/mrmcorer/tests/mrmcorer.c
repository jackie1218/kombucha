/*
 * Conformance tests for mrmcorer.dll (MRT .pri parser, C exports & WinRT classes)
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

#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "roapi.h"
#include "robuffer.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.h"
#define WIDL_using_Windows_ApplicationModel_Resources
#include "windows.applicationmodel.resources.h"
#define WIDL_using_Windows_ApplicationModel_Resources_Core
#include "windows.applicationmodel.resources.core.h"

#include "wine/test.h"

/* Direct declarations for mrmcorer.dll C exports */
HRESULT WINAPI GetInternalReferenceBlobForManifestValue(UINT32, PCWSTR, PCWSTR, UINT32, SIZE_T, BYTE *, SIZE_T *);
HRESULT WINAPI GetMergedSystemPri(PCWSTR, void *, PWSTR, SIZE_T *);
HRESULT WINAPI GetMergedSystemPriEx(UINT32, PCWSTR, void *, PWSTR, SIZE_T *);
HRESULT WINAPI GetStringValueForManifestField(INT32, UINT32, SIZE_T, PWSTR, SIZE_T *);
HRESULT WINAPI MergeResourcePackPri(UINT32, void *, UINT32, void *, void *, void *);
HRESULT WINAPI MergeSystemPriFiles(void);
HRESULT WINAPI ResourceManagerQueueGetCurrentDepth(UINT32 *);
HRESULT WINAPI ResourceManagerQueueGetGlobalFlags(UINT32 *);
HRESULT WINAPI ResourceManagerQueueGetMrtCachePathForPackage(SIZE_T, PWSTR, PCWSTR);
HRESULT WINAPI ResourceManagerQueueGetString(PCWSTR, PCWSTR, PCWSTR, PWSTR, SIZE_T, SIZE_T *);
HRESULT WINAPI ResourceManagerQueueGetStringDirect(PCWSTR, PCWSTR, PCWSTR, PWSTR, SIZE_T, SIZE_T *);
HRESULT WINAPI ResourceManagerQueueIsResourceReference(PCWSTR);
HRESULT WINAPI ResourceManagerQueueReset(UINT32);
HRESULT WINAPI ResourceManagerQueueSetGlobalFlags(UINT32);
BOOL    WINAPI ShouldMergeInproc(void);

/* ==== Synthetic mrm_pri2 builder ==== */
struct byte_buf
{
    BYTE *data;
    size_t len;
    size_t cap;
};

static void bb_init(struct byte_buf *b) { memset(b, 0, sizeof(*b)); }
static void bb_free(struct byte_buf *b) { free(b->data); memset(b, 0, sizeof(*b)); }

static void bb_append(struct byte_buf *b, const void *src, size_t n)
{
    if (b->len + n > b->cap)
    {
        size_t ncap = b->cap ? b->cap * 2 : 256;
        while (ncap < b->len + n) ncap *= 2;
        b->data = realloc(b->data, ncap);
        b->cap = ncap;
    }
    if (n) memcpy(b->data + b->len, src, n);
    b->len += n;
}

static void bb_u8(struct byte_buf *b, BYTE v) { bb_append(b, &v, 1); }
static void bb_u16(struct byte_buf *b, UINT16 v)
{
    BYTE x[2] = { (BYTE)(v & 0xFF), (BYTE)(v >> 8) };
    bb_append(b, x, 2);
}
static void bb_u32(struct byte_buf *b, UINT32 v)
{
    BYTE x[4] = { (BYTE)(v & 0xFF), (BYTE)((v >> 8) & 0xFF), (BYTE)((v >> 16) & 0xFF), (BYTE)(v >> 24) };
    bb_append(b, x, 4);
}
static void bb_pad4(struct byte_buf *b)
{
    while (b->len & 3) bb_u8(b, 0);
}
static void bb_pad8(struct byte_buf *b)
{
    while (b->len & 7) bb_u8(b, 0);
}

static void build_section_envelope(struct byte_buf *out, const char tag[16], const struct byte_buf *payload)
{
    struct byte_buf padded;
    UINT32 full_size;

    bb_init(&padded);
    bb_append(&padded, payload->data, payload->len);
    bb_pad8(&padded);
    full_size = 32 + (UINT32)padded.len + 8;

    /* 32B header */
    bb_append(out, tag, 16);
    bb_u32(out, 0);         /* qualifier */
    bb_u16(out, 0);         /* flags */
    bb_u16(out, 0);         /* section_flags */
    bb_u32(out, full_size); /* full_size */
    bb_u32(out, 0);         /* reserved */
    /* payload */
    bb_append(out, padded.data, padded.len);
    /* 8B footer */
    bb_u32(out, 0xDEF5FADEu);
    bb_u32(out, full_size);

    bb_free(&padded);
}

/*
 * Builds a complete valid mrm_pri2 file with:
 *   Map: "TestApp" (unique "ms-resource://TestApp")
 *   Items (4 items, exercising both grouped and singleton i2g):
 *     0: "Resources/Greeting"      -> en-US="Hello US", fr-FR="Bonjour", neutral="Hello Default"
 *     1: "Resources/Button/Content"-> neutral UTF-8="Click Me" (dot-to-slash test + singleton!)
 *     2: "Files/Assets/Logo.png"   -> Scale=100 "Assets\Logo.scale-100.png", Scale=200 "Assets\Logo.scale-200.png"
 *     3: "Resources/RawBlob"       -> neutral EmbeddedData {0xDE, 0xAD, 0xBE, 0xEF}
 */
static BOOL write_synthetic_pri(const WCHAR *path)
{
    static const char tag_desc[16]   = "[mrm_pridescex]";
    static const char tag_hsch[16]   = "[mrm_hschemaex]";
    static const char tag_decn[16]   = "[mrm_decn_info]";
    static const char tag_rmap[16]   = "[mrm_res_map2_]";
    static const char tag_data[16]   = "[mrm_dataitem]\0";
    static const char tag_hnames[16] = "[def_hnamesx]  ";

    struct byte_buf s_desc, s_hsch, s_decn, s_rmap, s_data;
    struct byte_buf env[5], file_buf;
    const char *tags[5] = { tag_desc, tag_hsch, tag_decn, tag_rmap, tag_data };
    UINT32 rel_off[5], data_off, total_size, i;
    HANDLE hfile;
    DWORD written = 0;

    bb_init(&s_desc); bb_init(&s_hsch); bb_init(&s_decn); bb_init(&s_rmap); bb_init(&s_data);
    for (i = 0; i < 5; i++) bb_init(&env[i]);
    bb_init(&file_buf);

    /* ---- Section 0: [mrm_pridescex] (20B header + index arrays) ---- */
    bb_u16(&s_desc, 0);      /* flags */
    bb_u16(&s_desc, 0xFFFF); /* included_file_list_idx */
    bb_u16(&s_desc, 0);      /* reserved */
    bb_u16(&s_desc, 1);      /* num_schemas */
    bb_u16(&s_desc, 1);      /* num_decision_infos */
    bb_u16(&s_desc, 1);      /* num_resource_maps */
    bb_u16(&s_desc, 3);      /* primary_resource_map_idx (section 3) */
    bb_u16(&s_desc, 0);      /* num_referenced_files */
    bb_u16(&s_desc, 1);      /* num_data_item_sections */
    bb_u16(&s_desc, 0);      /* num_target_os_entries */
    bb_u16(&s_desc, 1);      /* schema[0] = section 1 */
    bb_u16(&s_desc, 2);      /* decn[0] = section 2 */
    bb_u16(&s_desc, 3);      /* resmap[0] = section 3 */
    bb_u16(&s_desc, 4);      /* dataitem[0] = section 4 */

    /* ---- Section 1: [mrm_hschemaex] + [def_hnamesx] ---- */
    {
        const WCHAR unique_name[] = L"ms-resource://TestApp";
        const WCHAR simple_name[] = L"TestApp";
        /* ASCII pool for segments:
         * node 0: root (scope 0) ""
         * node 1: scope 1 "Resources" (off=0, len=9)
         * node 2: scope 2 "Files"     (off=9, len=5)
         * node 3: scope 3 "Button"    (off=14, len=6) parent=1
         * node 4: scope 4 "Assets"    (off=20, len=6) parent=2
         * node 5: item 0  "Greeting"  (off=26, len=8) parent=1
         * node 6: item 1  "Content"   (off=34, len=7) parent=3
         * node 7: item 2  "Logo.png"  (off=41, len=8) parent=4
         * node 8: item 3  "RawBlob"   (off=49, len=7) parent=1
         */
        const char ascii_pool[] = "ResourcesFilesButtonAssetsGreetingContentLogo.pngRawBlob";
        UINT32 ascii_len = (UINT32)strlen(ascii_pool);
        struct { UINT16 parent, full_len, up, flen, off, payload; } nodes[9] =
        {
            { 0, 0,  0,   0x1000,       0,  0 },
            { 0, 9,  'R', 0x3000 | 9,   0,  1 },
            { 0, 5,  'F', 0x3000 | 5,   9,  2 },
            { 1, 16, 'B', 0x3000 | 6,   14, 3 },
            { 2, 12, 'A', 0x3000 | 6,   20, 4 },
            { 1, 18, 'G', 0x2000 | 8,   26, 0 },
            { 3, 24, 'C', 0x2000 | 7,   34, 1 },
            { 4, 21, 'L', 0x2000 | 8,   41, 2 },
            { 1, 17, 'R', 0x2000 | 7,   49, 3 },
        };

        /* 24B prefix */
        bb_u16(&s_hsch, 1);                         /* num_versions */
        bb_u16(&s_hsch, ARRAY_SIZE(unique_name));   /* unique_name_len incl NUL */
        bb_u16(&s_hsch, ARRAY_SIZE(simple_name));   /* simple_name_len incl NUL */
        bb_u16(&s_hsch, 0);                         /* reserved */
        bb_append(&s_hsch, tag_hnames, 16);
        /* 20B version[0] */
        bb_u16(&s_hsch, 1);     /* major_ver */
        bb_u16(&s_hsch, 0);     /* minor_ver */
        bb_u32(&s_hsch, 0);     /* reserved */
        bb_u32(&s_hsch, 0x1234);/* checksum */
        bb_u32(&s_hsch, 5);     /* num_scopes */
        bb_u32(&s_hsch, 4);     /* num_items */
        /* names + 4-byte align */
        bb_append(&s_hsch, unique_name, sizeof(unique_name));
        bb_append(&s_hsch, simple_name, sizeof(simple_name));
        bb_pad4(&s_hsch);
        /* 28B [def_hnamesx] header */
        bb_u32(&s_hsch, 24);        /* max_full_path_len */
        bb_u32(&s_hsch, 9);         /* num_nodes */
        bb_u32(&s_hsch, 5);         /* num_scopes */
        bb_u32(&s_hsch, 4);         /* num_items */
        bb_u32(&s_hsch, 0);         /* unicode_pool_chars */
        bb_u32(&s_hsch, 28 + 9*12 + 5*8 + 4*2 + ascii_len); /* total_hnames_bytes */
        bb_u32(&s_hsch, ascii_len); /* ascii_pool_bytes */
        /* 9 x 12B nodes */
        for (i = 0; i < 9; i++)
        {
            bb_u16(&s_hsch, nodes[i].parent);
            bb_u16(&s_hsch, nodes[i].full_len);
            bb_u16(&s_hsch, nodes[i].up);
            bb_u16(&s_hsch, nodes[i].flen);
            bb_u16(&s_hsch, nodes[i].off);
            bb_u16(&s_hsch, nodes[i].payload);
        }
        /* 5 x 8B scopes */
        for (i = 0; i < 5; i++) { bb_u16(&s_hsch, (UINT16)i); bb_u16(&s_hsch, 0); bb_u16(&s_hsch, 0); bb_u16(&s_hsch, 0); }
        /* 4 x UINT16 item_to_node */
        bb_u16(&s_hsch, 5); /* item 0 -> node 5 (Resources/Greeting) */
        bb_u16(&s_hsch, 6); /* item 1 -> node 6 (Resources/Button/Content) */
        bb_u16(&s_hsch, 7); /* item 2 -> node 7 (Files/Assets/Logo.png) */
        bb_u16(&s_hsch, 8); /* item 3 -> node 8 (Resources/RawBlob) */
        /* ascii pool */
        bb_append(&s_hsch, ascii_pool, ascii_len);
    }

    /* ---- Section 2: [mrm_decn_info] ---- */
    {
        /* String pool: "en-US\0" (off=0, 6), "fr-FR\0" (off=6, 6), "100\0" (off=12, 4), "200\0" (off=16, 4) -> 20 WCHARs */
        static const WCHAR spool[] = L"en-US\0fr-FR\0" L"100\0" L"200";
        UINT16 spool_chars = ARRAY_SIZE(spool); /* 20 */

        /* 12B header: nbq=4, nq=4, nqs=5 (qset 0=neutral, 1=en-US, 2=fr-FR, 3=Scale100, 4=Scale200),
         * nd=3 (d0: [1,2,0], d1: [0], d2: [3,4]), ni=10 */
        bb_u16(&s_decn, 4);           /* num_base_qualifiers */
        bb_u16(&s_decn, 4);           /* num_qualifiers */
        bb_u16(&s_decn, 5);           /* num_qualifier_sets */
        bb_u16(&s_decn, 3);           /* num_decisions */
        bb_u16(&s_decn, 10);          /* num_index_entries */
        bb_u16(&s_decn, spool_chars); /* data_length_chars */

        /* 1. decisions[3] (4B each) */
        bb_u16(&s_decn, 4); bb_u16(&s_decn, 3); /* d0: indices[4..6] = {qset 1, 2, 0} */
        bb_u16(&s_decn, 7); bb_u16(&s_decn, 1); /* d1: indices[7]    = {qset 0} */
        bb_u16(&s_decn, 8); bb_u16(&s_decn, 2); /* d2: indices[8..9] = {qset 3, 4} */

        /* 2. qualifier_sets[5] (4B each) */
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 0); /* qset 0: neutral */
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 1); /* qset 1: qual 0 (en-US) */
        bb_u16(&s_decn, 1); bb_u16(&s_decn, 1); /* qset 2: qual 1 (fr-FR) */
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 1); /* qset 3: qual 2 (Scale 100) */
        bb_u16(&s_decn, 3); bb_u16(&s_decn, 1); /* qset 4: qual 3 (Scale 200) */

        /* 3. qualifiers[4] (8B each: base_idx, priority, fallback_x1000, reserved) */
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 900); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0);
        bb_u16(&s_decn, 1); bb_u16(&s_decn, 900); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0);
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 500); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0);
        bb_u16(&s_decn, 3); bb_u16(&s_decn, 500); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0);

        /* 4. base_qualifiers[4] (12B each: op1=2, qual_type, op_id=0, op2=10(literal), val_off_u16, resv_u16) */
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0); bb_u16(&s_decn, 10); bb_u16(&s_decn, 0);  bb_u16(&s_decn, 0); /* Language=en-US */
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0); bb_u16(&s_decn, 10); bb_u16(&s_decn, 6);  bb_u16(&s_decn, 0); /* Language=fr-FR */
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 2); bb_u16(&s_decn, 0); bb_u16(&s_decn, 10); bb_u16(&s_decn, 12); bb_u16(&s_decn, 0); /* Scale=100 */
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 2); bb_u16(&s_decn, 0); bb_u16(&s_decn, 10); bb_u16(&s_decn, 16); bb_u16(&s_decn, 0); /* Scale=200 */

        /* 5. index_table[10] */
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 1); bb_u16(&s_decn, 2); bb_u16(&s_decn, 3); /* qset -> qual */
        bb_u16(&s_decn, 1); bb_u16(&s_decn, 2); bb_u16(&s_decn, 0);                     /* d0 -> qsets 1,2,0 */
        bb_u16(&s_decn, 0);                                                             /* d1 -> qset 0 */
        bb_u16(&s_decn, 3); bb_u16(&s_decn, 4);                                         /* d2 -> qsets 3,4 */

        /* 6. string pool */
        bb_append(&s_decn, spool, sizeof(spool));
    }

    /* ---- Section 4: [mrm_dataitem] ---- */
    {
        const WCHAR d0[] = L"Hello US";
        const WCHAR d1[] = L"Bonjour";
        const WCHAR d2[] = L"Hello Default";
        const char  d3[] = "Click Me"; /* UTF-8 */
        const WCHAR d4[] = L"Assets\\Logo.scale-100.png";
        const WCHAR d5[] = L"Assets\\Logo.scale-200.png";
        const BYTE  d6[] = { 0xDE, 0xAD, 0xBE, 0xEF };
        struct byte_buf raw;
        UINT16 offs[7], lens[7];

        bb_init(&raw);
        offs[0] = (UINT16)raw.len; lens[0] = sizeof(d0); bb_append(&raw, d0, sizeof(d0));
        offs[1] = (UINT16)raw.len; lens[1] = sizeof(d1); bb_append(&raw, d1, sizeof(d1));
        offs[2] = (UINT16)raw.len; lens[2] = sizeof(d2); bb_append(&raw, d2, sizeof(d2));
        offs[3] = (UINT16)raw.len; lens[3] = sizeof(d3); bb_append(&raw, d3, sizeof(d3));
        offs[4] = (UINT16)raw.len; lens[4] = sizeof(d4); bb_append(&raw, d4, sizeof(d4));
        offs[5] = (UINT16)raw.len; lens[5] = sizeof(d5); bb_append(&raw, d5, sizeof(d5));
        offs[6] = (UINT16)raw.len; lens[6] = sizeof(d6); bb_append(&raw, d6, sizeof(d6));

        bb_u32(&s_data, 0);                /* reserved */
        bb_u16(&s_data, 7);                /* num_small_items */
        bb_u16(&s_data, 0);                /* num_large_items */
        bb_u32(&s_data, (UINT32)raw.len);  /* raw_data_size */
        for (i = 0; i < 7; i++) { bb_u16(&s_data, offs[i]); bb_u16(&s_data, lens[i]); }
        bb_append(&s_data, raw.data, raw.len);
        bb_free(&raw);
    }

    /* ---- Section 3: [mrm_res_map2_] (32B header + tables) ---- */
    /* Value types: vt0=0(Utf16String), vt1=1(Utf16Path), vt2=2(EmbeddedData), vt3=4(Utf8String)
     * Group 0: items 0..0 (size 1, first_ii=0) -> item 0 (d0, cands 0..2)
     * Singleton i2g: item 1 -> ig_idx = num_ig(1) + 1 = 2 -> ii[1] (d1, cand 3)
     * Singleton i2g: item 2 -> ig_idx = num_ig(1) + 2 = 3 -> ii[2] (d2, cands 4..5)
     * Singleton i2g: item 3 -> ig_idx = num_ig(1) + 3 = 4 -> ii[3] (d1, cand 6)
     */
    bb_u16(&s_rmap, 0); /* env_refs_size */
    bb_u16(&s_rmap, 0); /* num_env_refs */
    bb_u16(&s_rmap, 1); /* schema_section_idx = 1 */
    bb_u16(&s_rmap, 0); /* schema_ref_size */
    bb_u16(&s_rmap, 2); /* decn_section_idx = 2 */
    bb_u16(&s_rmap, 4); /* num_value_types */
    bb_u16(&s_rmap, 4); /* num_i2g */
    bb_u16(&s_rmap, 1); /* num_ig */
    bb_u16(&s_rmap, 4); /* num_ii */
    bb_u16(&s_rmap, 0); /* flags (8B candidates) */
    bb_u32(&s_rmap, 7); /* num_candidates */
    bb_u32(&s_rmap, 0); /* internal_data_size */
    bb_u32(&s_rmap, 0); /* large_table_size */

    /* value_types[4] (8B each) */
    bb_u32(&s_rmap, 4); bb_u32(&s_rmap, 0); /* vt0: Utf16String */
    bb_u32(&s_rmap, 4); bb_u32(&s_rmap, 1); /* vt1: Utf16Path */
    bb_u32(&s_rmap, 4); bb_u32(&s_rmap, 2); /* vt2: EmbeddedData */
    bb_u32(&s_rmap, 4); bb_u32(&s_rmap, 4); /* vt3: Utf8String */

    /* i2g[4] */
    bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 0); /* grouped: ig[0] -> item 0 */
    bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 2); /* singleton: 2 - num_ig(1) = ii[1] -> item 1 */
    bb_u16(&s_rmap, 2); bb_u16(&s_rmap, 3); /* singleton: 3 - num_ig(1) = ii[2] -> item 2 */
    bb_u16(&s_rmap, 3); bb_u16(&s_rmap, 4); /* singleton: 4 - num_ig(1) = ii[3] -> item 3 */

    /* ig[1] */
    bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 0); /* group_size=1, first_ii=0 */

    /* ii[4]: { decision_idx, first_candidate_idx } */
    bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 0); /* item 0: d0 (3 cands: 0..2) */
    bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 3); /* item 1: d1 (1 cand: 3) */
    bb_u16(&s_rmap, 2); bb_u16(&s_rmap, 4); /* item 2: d2 (2 cands: 4..5) */
    bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 6); /* item 3: d1 (1 cand: 6) */

    /* candidates[7] (8B: type=1, vt_idx, src_file=0, data_item_idx, data_section_idx=4) */
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 0); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 4);
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 0); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 4);
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 0); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 2); bb_u16(&s_rmap, 4);
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 3); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 3); bb_u16(&s_rmap, 4);
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 1); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 4); bb_u16(&s_rmap, 4);
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 1); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 5); bb_u16(&s_rmap, 4);
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 2); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 6); bb_u16(&s_rmap, 4);

    /* Wrap all 5 sections in envelopes */
    build_section_envelope(&env[0], tags[0], &s_desc);
    build_section_envelope(&env[1], tags[1], &s_hsch);
    build_section_envelope(&env[2], tags[2], &s_decn);
    build_section_envelope(&env[3], tags[3], &s_rmap);
    build_section_envelope(&env[4], tags[4], &s_data);

    data_off = 32 + 5 * 32;
    total_size = data_off;
    for (i = 0; i < 5; i++)
    {
        rel_off[i] = total_size - data_off;
        total_size += (UINT32)env[i].len;
    }
    total_size += 16; /* file footer */

    /* File Header (32B) */
    bb_append(&file_buf, "mrm_pri2", 8);
    bb_u16(&file_buf, 0);          /* version_flags */
    bb_u16(&file_buf, 1);          /* header_version */
    bb_u32(&file_buf, total_size); /* total_file_size */
    bb_u32(&file_buf, 32);         /* toc_offset */
    bb_u32(&file_buf, data_off);   /* data_offset */
    bb_u16(&file_buf, 5);          /* num_sections */
    bb_u16(&file_buf, 0);          /* content_index = section 0 ([mrm_pridescex]) */
    bb_u32(&file_buf, 0);          /* reserved */

    /* TOC (5 x 32B) */
    for (i = 0; i < 5; i++)
    {
        bb_append(&file_buf, tags[i], 16);
        bb_u16(&file_buf, 0);
        bb_u16(&file_buf, 0);
        bb_u32(&file_buf, 0);
        bb_u32(&file_buf, rel_off[i]);
        bb_u32(&file_buf, (UINT32)env[i].len);
    }

    /* Section data */
    for (i = 0; i < 5; i++)
        bb_append(&file_buf, env[i].data, env[i].len);

    /* File Footer (16B) */
    bb_u32(&file_buf, 0xDEFFFADEu);
    bb_u32(&file_buf, total_size);
    bb_append(&file_buf, "mrm_pri2", 8);

    hfile = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile != INVALID_HANDLE_VALUE)
    {
        WriteFile(hfile, file_buf.data, (DWORD)file_buf.len, &written, NULL);
        CloseHandle(hfile);
    }

    bb_free(&s_desc); bb_free(&s_hsch); bb_free(&s_decn); bb_free(&s_rmap); bb_free(&s_data);
    for (i = 0; i < 5; i++) bb_free(&env[i]);
    bb_free(&file_buf);
    return hfile != INVALID_HANDLE_VALUE && written == total_size;
}

/* ==== Lightweight test IStorageFile & IIterable<IStorageFile*> for LoadPriFiles ==== */
struct test_file
{
    IStorageFile IStorageFile_iface;
    IStorageItem IStorageItem_iface;
    LONG ref;
    WCHAR path[MAX_PATH];
};

static inline struct test_file *tf_from_sf(IStorageFile *i) { return CONTAINING_RECORD(i, struct test_file, IStorageFile_iface); }
static inline struct test_file *tf_from_si(IStorageItem *i) { return CONTAINING_RECORD(i, struct test_file, IStorageItem_iface); }

static HRESULT WINAPI tf_QI(IStorageFile *i, REFIID iid, void **out)
{
    struct test_file *impl = tf_from_sf(i);
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IStorageFile))
    {
        *out = &impl->IStorageFile_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorageItem))
    {
        *out = &impl->IStorageItem_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI tf_AddRef(IStorageFile *i) { return InterlockedIncrement(&tf_from_sf(i)->ref); }
static ULONG WINAPI tf_Release(IStorageFile *i)
{
    struct test_file *impl = tf_from_sf(i);
    ULONG r = InterlockedDecrement(&impl->ref);
    if (!r) free(impl);
    return r;
}
static HRESULT WINAPI tf_GetIids(IStorageFile *i, ULONG *c, IID **id) { return E_NOTIMPL; }
static HRESULT WINAPI tf_GetRCN(IStorageFile *i, HSTRING *n) { return E_NOTIMPL; }
static HRESULT WINAPI tf_GetTL(IStorageFile *i, TrustLevel *l) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI tf_stub_hstr(IStorageFile *i, HSTRING *v) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_open(IStorageFile *i, FileAccessMode m, IAsyncOperation_IRandomAccessStream **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_tw(IStorageFile *i, IAsyncOperation_StorageStreamTransaction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_c1(IStorageFile *i, IStorageFolder *f, IAsyncOperation_StorageFile **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_c2(IStorageFile *i, IStorageFolder *f, HSTRING n, IAsyncOperation_StorageFile **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_c3(IStorageFile *i, IStorageFolder *f, HSTRING n, NameCollisionOption op, IAsyncOperation_StorageFile **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_cr(IStorageFile *i, IStorageFile *f, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_m1(IStorageFile *i, IStorageFolder *f, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_m2(IStorageFile *i, IStorageFolder *f, HSTRING n, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_m3(IStorageFile *i, IStorageFolder *f, HSTRING n, NameCollisionOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tf_stub_mr(IStorageFile *i, IStorageFile *f, IAsyncAction **o) { return E_NOTIMPL; }

static const IStorageFileVtbl tf_sf_vtbl =
{
    tf_QI, tf_AddRef, tf_Release, tf_GetIids, tf_GetRCN, tf_GetTL,
    tf_stub_hstr, tf_stub_hstr, tf_stub_open, tf_stub_tw,
    tf_stub_c1, tf_stub_c2, tf_stub_c3, tf_stub_cr,
    tf_stub_m1, tf_stub_m2, tf_stub_m3, tf_stub_mr,
};

static HRESULT WINAPI tfi_QI(IStorageItem *i, REFIID iid, void **out) { return tf_QI(&tf_from_si(i)->IStorageFile_iface, iid, out); }
static ULONG WINAPI tfi_AddRef(IStorageItem *i) { return tf_AddRef(&tf_from_si(i)->IStorageFile_iface); }
static ULONG WINAPI tfi_Release(IStorageItem *i) { return tf_Release(&tf_from_si(i)->IStorageFile_iface); }
static HRESULT WINAPI tfi_GetIids(IStorageItem *i, ULONG *c, IID **id) { return E_NOTIMPL; }
static HRESULT WINAPI tfi_GetRCN(IStorageItem *i, HSTRING *n) { return E_NOTIMPL; }
static HRESULT WINAPI tfi_GetTL(IStorageItem *i, TrustLevel *l) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI tfi_r1(IStorageItem *i, HSTRING n, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tfi_r2(IStorageItem *i, HSTRING n, NameCollisionOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tfi_d1(IStorageItem *i, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tfi_d2(IStorageItem *i, StorageDeleteOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI tfi_bp(IStorageItem *i, IAsyncOperation_BasicProperties **o) { return E_NOTIMPL; }
static HRESULT WINAPI tfi_name(IStorageItem *i, HSTRING *v) { return WindowsCreateString(L"test.pri", 8, v); }
static HRESULT WINAPI tfi_path(IStorageItem *i, HSTRING *v)
{
    const WCHAR *p = tf_from_si(i)->path;
    return WindowsCreateString(p, (UINT32)wcslen(p), v);
}
static HRESULT WINAPI tfi_attr(IStorageItem *i, FileAttributes *v) { *v = FileAttributes_Normal; return S_OK; }
static HRESULT WINAPI tfi_dc(IStorageItem *i, DateTime *v) { v->UniversalTime = 0; return S_OK; }
static HRESULT WINAPI tfi_iot(IStorageItem *i, StorageItemTypes t, boolean *v) { *v = (t == StorageItemTypes_File); return S_OK; }

static const IStorageItemVtbl tf_si_vtbl =
{
    tfi_QI, tfi_AddRef, tfi_Release, tfi_GetIids, tfi_GetRCN, tfi_GetTL,
    tfi_r1, tfi_r2, tfi_d1, tfi_d2, tfi_bp, tfi_name, tfi_path, tfi_attr, tfi_dc, tfi_iot,
};

struct single_file_iter
{
    IIterator_IStorageFile IIterator_iface;
    LONG ref;
    IStorageFile *file;
    BOOL done;
};

static HRESULT WINAPI sfi_QI(IIterator_IStorageFile *i, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IIterator_IStorageFile))
    {
        *out = i;
        IIterator_IStorageFile_AddRef(i);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sfi_AddRef(IIterator_IStorageFile *i) { return InterlockedIncrement(&((struct single_file_iter *)i)->ref); }
static ULONG WINAPI sfi_Release(IIterator_IStorageFile *i)
{
    struct single_file_iter *impl = (struct single_file_iter *)i;
    ULONG r = InterlockedDecrement(&impl->ref);
    if (!r) { if (impl->file) IStorageFile_Release(impl->file); free(impl); }
    return r;
}
static HRESULT WINAPI sfi_GetIids(IIterator_IStorageFile *i, ULONG *c, IID **id) { return E_NOTIMPL; }
static HRESULT WINAPI sfi_GetRCN(IIterator_IStorageFile *i, HSTRING *n) { return E_NOTIMPL; }
static HRESULT WINAPI sfi_GetTL(IIterator_IStorageFile *i, TrustLevel *l) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sfi_Current(IIterator_IStorageFile *i, IStorageFile **v)
{
    struct single_file_iter *impl = (struct single_file_iter *)i;
    if (impl->done) return E_BOUNDS;
    *v = impl->file;
    IStorageFile_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI sfi_HasCurrent(IIterator_IStorageFile *i, boolean *v)
{
    *v = !((struct single_file_iter *)i)->done;
    return S_OK;
}
static HRESULT WINAPI sfi_MoveNext(IIterator_IStorageFile *i, boolean *v)
{
    ((struct single_file_iter *)i)->done = TRUE;
    *v = FALSE;
    return S_OK;
}
static HRESULT WINAPI sfi_GetMany(IIterator_IStorageFile *i, UINT32 c, IStorageFile **arr, UINT32 *a) { return E_NOTIMPL; }

static const IIterator_IStorageFileVtbl sfi_vtbl =
{
    sfi_QI, sfi_AddRef, sfi_Release, sfi_GetIids, sfi_GetRCN, sfi_GetTL,
    sfi_Current, sfi_HasCurrent, sfi_MoveNext, sfi_GetMany,
};

struct single_file_iterable
{
    IIterable_IStorageFile IIterable_iface;
    LONG ref;
    IStorageFile *file;
};

static HRESULT WINAPI sfa_QI(IIterable_IStorageFile *i, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IIterable_IStorageFile))
    {
        *out = i;
        IIterable_IStorageFile_AddRef(i);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sfa_AddRef(IIterable_IStorageFile *i) { return InterlockedIncrement(&((struct single_file_iterable *)i)->ref); }
static ULONG WINAPI sfa_Release(IIterable_IStorageFile *i)
{
    struct single_file_iterable *impl = (struct single_file_iterable *)i;
    ULONG r = InterlockedDecrement(&impl->ref);
    if (!r) { if (impl->file) IStorageFile_Release(impl->file); free(impl); }
    return r;
}
static HRESULT WINAPI sfa_GetIids(IIterable_IStorageFile *i, ULONG *c, IID **id) { return E_NOTIMPL; }
static HRESULT WINAPI sfa_GetRCN(IIterable_IStorageFile *i, HSTRING *n) { return E_NOTIMPL; }
static HRESULT WINAPI sfa_GetTL(IIterable_IStorageFile *i, TrustLevel *l) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sfa_First(IIterable_IStorageFile *i, IIterator_IStorageFile **out)
{
    struct single_file_iterable *impl = (struct single_file_iterable *)i;
    struct single_file_iter *it = calloc(1, sizeof(*it));
    it->IIterator_iface.lpVtbl = &sfi_vtbl;
    it->ref = 1;
    it->file = impl->file;
    IStorageFile_AddRef(it->file);
    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_IStorageFileVtbl sfa_vtbl =
{
    sfa_QI, sfa_AddRef, sfa_Release, sfa_GetIids, sfa_GetRCN, sfa_GetTL, sfa_First,
};

static IIterable_IStorageFile *create_single_file_list(const WCHAR *path)
{
    struct test_file *tf = calloc(1, sizeof(*tf));
    struct single_file_iterable *list = calloc(1, sizeof(*list));
    tf->IStorageFile_iface.lpVtbl = &tf_sf_vtbl;
    tf->IStorageItem_iface.lpVtbl = &tf_si_vtbl;
    tf->ref = 1;
    wcscpy(tf->path, path);

    list->IIterable_iface.lpVtbl = &sfa_vtbl;
    list->ref = 1;
    list->file = &tf->IStorageFile_iface;
    return &list->IIterable_iface;
}

static HRESULT create_uri_helper(const WCHAR *uri_s, IUriRuntimeClass **out)
{
    IActivationFactory *af = NULL;
    IUriRuntimeClassFactory *uf = NULL;
    HSTRING cls, huri;
    HRESULT hr;

    WindowsCreateString(RuntimeClass_Windows_Foundation_Uri,
                        (UINT32)wcslen(RuntimeClass_Windows_Foundation_Uri), &cls);
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(cls);
    if (FAILED(hr)) return hr;
    hr = IActivationFactory_QueryInterface(af, &IID_IUriRuntimeClassFactory, (void **)&uf);
    IActivationFactory_Release(af);
    if (FAILED(hr)) return hr;
    WindowsCreateString(uri_s, (UINT32)wcslen(uri_s), &huri);
    hr = IUriRuntimeClassFactory_CreateUri(uf, huri, out);
    WindowsDeleteString(huri);
    IUriRuntimeClassFactory_Release(uf);
    return hr;
}

static void test_c_exports(void)
{
    UINT32 flags = 0xdeadbeef, depth = 0xdeadbeef;
    WCHAR buf[256];
    BYTE blob[256];
    SIZE_T out_len = 0;
    HMODULE apiset;
    HRESULT (WINAPI *pGetStringValueForManifestField)(INT32, UINT32, SIZE_T, PWSTR, SIZE_T *);
    HRESULT hr;
    BOOL b;

    /* ResourceManagerQueueIsResourceReference */
    hr = ResourceManagerQueueIsResourceReference(L"ms-resource:///Resources/Hello");
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = ResourceManagerQueueIsResourceReference(L"ms-resource:Hello");
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = ResourceManagerQueueIsResourceReference(L"@{Pkg_1.0.0.0_x64__abc?ms-resource://Pkg/Resources/Hello}");
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = ResourceManagerQueueIsResourceReference(L"PlainText");
    ok(hr == E_FAIL, "got %#lx\n", hr);
    hr = ResourceManagerQueueIsResourceReference(L"");
    ok(hr == E_FAIL, "got %#lx\n", hr);
    hr = ResourceManagerQueueIsResourceReference(NULL);
    ok(hr == E_FAIL, "got %#lx\n", hr);

    /* Global flags */
    hr = ResourceManagerQueueGetGlobalFlags(NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetGlobalFlags(&flags);
    ok(hr == S_OK && flags == 0, "got %#lx flags %u\n", hr, flags);
    hr = ResourceManagerQueueSetGlobalFlags(1);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetGlobalFlags(&flags);
    ok(hr == S_OK && flags == 1, "got %#lx flags %u\n", hr, flags);
    hr = ResourceManagerQueueSetGlobalFlags(2);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueSetGlobalFlags(0xFFFFFFFFu);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetGlobalFlags(&flags);
    ok(hr == S_OK && flags == 1, "invalid flag modified stored flags: %u\n", flags);
    hr = ResourceManagerQueueSetGlobalFlags(0);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* Depth & Reset */
    hr = ResourceManagerQueueGetCurrentDepth(NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetCurrentDepth(&depth);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = ResourceManagerQueueReset(0);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = ResourceManagerQueueReset(99);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* ShouldMergeInproc & MergeSystemPriFiles & MergeResourcePackPri */
    b = ShouldMergeInproc();
    ok(b == FALSE || b == TRUE, "got %d\n", b);
    hr = MergeSystemPriFiles();
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = MergeResourcePackPri(0, NULL, 0, NULL, NULL, NULL);
    ok(hr == E_NOTIMPL, "got %#lx\n", hr);

    /* GetMergedSystemPri / Ex */
    hr = GetMergedSystemPri(NULL, NULL, buf, &out_len);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = GetMergedSystemPri(L"C:\\nonexistent.pri", NULL, buf, &out_len);
    ok(hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), "got %#lx\n", hr);
    hr = GetMergedSystemPriEx(0, L"C:\\nonexistent.pri", NULL, buf, &out_len);
    ok(hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), "got %#lx\n", hr);

    /* GetInternalReferenceBlobForManifestValue */
    hr = GetInternalReferenceBlobForManifestValue(1, NULL, NULL, 0, sizeof(blob), blob, &out_len);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = GetInternalReferenceBlobForManifestValue(1, L"TestPkg", L"ms-resource:Title", 0, 0, NULL, &out_len);
    ok(hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) && out_len > 0, "got %#lx len %Iu\n", hr, out_len);
    hr = GetInternalReferenceBlobForManifestValue(1, L"TestPkg", L"ms-resource:Title", 0, sizeof(blob), blob, &out_len);
    ok(hr == S_OK && out_len > 0, "got %#lx len %Iu\n", hr, out_len);

    /* ResourceManagerQueueGetMrtCachePathForPackage */
    hr = ResourceManagerQueueGetMrtCachePathForPackage(0, buf, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetMrtCachePathForPackage(ARRAY_SIZE(buf), NULL, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetMrtCachePathForPackage(ARRAY_SIZE(buf), buf, NULL);
    ok(hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE), "got %#lx\n", hr);

    /* ResourceManagerQueueGetString / Direct validation */
    hr = ResourceManagerQueueGetString(NULL, NULL, NULL, buf, ARRAY_SIZE(buf), &out_len);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetString(L"ms-resource:///Resources/X", NULL, NULL, NULL, 0, &out_len);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = ResourceManagerQueueGetStringDirect(NULL, NULL, NULL, buf, ARRAY_SIZE(buf), &out_len);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* GetStringValueForManifestField directly and via ext-ms-win-mrmcorer-resmanager-l1-1-0.dll */
    hr = GetStringValueForManifestField(1, 1, ARRAY_SIZE(buf), buf, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = GetStringValueForManifestField(1, 1, ARRAY_SIZE(buf), buf, &out_len);
    ok(hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE), "got %#lx\n", hr);
    hr = GetStringValueForManifestField(2, 1, ARRAY_SIZE(buf), buf, &out_len);
    ok(hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_APPLICATION), "scope 2 unpackaged got %#lx\n", hr);

    apiset = LoadLibraryW(L"ext-ms-win-mrmcorer-resmanager-l1-1-0.dll");
    ok(apiset != NULL, "LoadLibrary(ext-ms-win-mrmcorer-resmanager-l1-1-0.dll) failed, err %lu\n", GetLastError());
    if (apiset)
    {
        pGetStringValueForManifestField = (void *)GetProcAddress(apiset, "GetStringValueForManifestField");
        ok(pGetStringValueForManifestField != NULL, "GetStringValueForManifestField missing on apiset\n");
        if (pGetStringValueForManifestField)
        {
            hr = pGetStringValueForManifestField(1, 1, ARRAY_SIZE(buf), buf, &out_len);
            ok(hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE), "apiset call got %#lx\n", hr);
        }
        FreeLibrary(apiset);
    }
}

static void test_pri_and_winrt(void)
{
    WCHAR tmp_dir[MAX_PATH], pri_path[MAX_PATH], bad_path[MAX_PATH], assets_dir[MAX_PATH], logo_path[MAX_PATH];
    IActivationFactory *af = NULL;
    IResourceManagerStatics *rm_stat = NULL;
    IResourceManager *rm = NULL;
    IResourceMap *main_map = NULL, *sub_map = NULL, *missing_sub = NULL;
    IMapView_HSTRING_ResourceMap *all_maps = NULL;
    IMapView_HSTRING_NamedResource *map_view = NULL;
    IResourceContextStatics2 *rc_stat2 = NULL;
    IResourceContext *ctx = NULL, *cloned = NULL;
    IObservableMap_HSTRING_HSTRING *qobs = NULL;
    IMap_HSTRING_HSTRING *qmap = NULL;
    IResourceCandidate *cand = NULL;
    IResourceCandidate2 *cand2 = NULL;
    IResourceCandidate3 *cand3 = NULL;
    INamedResource *nres = NULL;
    IResourceLoaderStatics *rl_s1 = NULL;
    IResourceLoaderStatics2 *rl_s2 = NULL;
    IResourceLoaderStatics4 *rl_s4 = NULL;
    IResourceLoader *ldr = NULL, *bad_ldr = NULL;
    IResourceLoader2 *ldr2 = NULL;
    IIterable_IStorageFile *pri_list = NULL, *bad_list = NULL;
    HSTRING hcls, hkey, hval;
    boolean bval, replaced;
    UINT32 sz;
    HRESULT hr;

    GetTempPathW(ARRAY_SIZE(tmp_dir), tmp_dir);
    GetTempFileNameW(tmp_dir, L"mrm", 0, tmp_dir);
    DeleteFileW(tmp_dir);
    ok(CreateDirectoryW(tmp_dir, NULL), "CreateDirectoryW failed\n");

    swprintf(pri_path, ARRAY_SIZE(pri_path), L"%s\\resources.pri", tmp_dir);
    swprintf(bad_path, ARRAY_SIZE(bad_path), L"%s\\corrupt.pri", tmp_dir);
    swprintf(assets_dir, ARRAY_SIZE(assets_dir), L"%s\\Assets", tmp_dir);
    CreateDirectoryW(assets_dir, NULL);
    swprintf(logo_path, ARRAY_SIZE(logo_path), L"%s\\Assets\\Logo.scale-200.png", tmp_dir);
    {
        HANDLE hf = CreateFileW(logo_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD wr;
        WriteFile(hf, "PNGDATA", 7, &wr, NULL);
        CloseHandle(hf);

        hf = CreateFileW(bad_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        WriteFile(hf, "NOT_A_VALID_PRI_FILE_CONTENT_123456789012345678901234567890", 59, &wr, NULL);
        CloseHandle(hf);
    }

    ok(write_synthetic_pri(pri_path), "write_synthetic_pri failed\n");

    /* Activate ResourceManager */
    WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceManager,
                        (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceManager), &hcls);
    hr = RoGetActivationFactory(hcls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(hcls);
    ok(hr == S_OK, "RoGetActivationFactory(ResourceManager) got %#lx\n", hr);

    hr = IActivationFactory_QueryInterface(af, &IID_IResourceManagerStatics, (void **)&rm_stat);
    ok(hr == S_OK, "QI IResourceManagerStatics got %#lx\n", hr);
    IActivationFactory_Release(af);

    hr = IResourceManagerStatics_get_Current(rm_stat, NULL);
    ok(hr == E_INVALIDARG, "get_Current(NULL) got %#lx\n", hr);

    /* Unpackaged ResourceManager::Current MUST succeed */
    hr = IResourceManagerStatics_get_Current(rm_stat, &rm);
    ok(hr == S_OK && rm != NULL, "get_Current unpackaged got %#lx\n", hr);

    /* IsResourceReference */
    WindowsCreateString(L"ms-resource:///Resources/Greeting", 33, &hkey);
    hr = IResourceManagerStatics_IsResourceReference(rm_stat, hkey, &bval);
    ok(hr == S_OK && bval == TRUE, "IsResourceReference got %#lx b=%d\n", hr, bval);
    WindowsDeleteString(hkey);

    WindowsCreateString(L"NotAResource", 12, &hkey);
    hr = IResourceManagerStatics_IsResourceReference(rm_stat, hkey, &bval);
    ok(hr == S_OK && bval == FALSE, "IsResourceReference plain got %#lx b=%d\n", hr, bval);
    WindowsDeleteString(hkey);

    /* Corrupt PRI -> ERROR_MRM_INVALID_PRI_FILE (0x80073B16) */
    bad_list = create_single_file_list(bad_path);
    hr = IResourceManager_LoadPriFiles(rm, bad_list);
    ok(hr == HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE), "corrupt PRI got %#lx\n", hr);
    IIterable_IStorageFile_Release(bad_list);

    /* Load valid synthetic PRI */
    pri_list = create_single_file_list(pri_path);
    hr = IResourceManager_LoadPriFiles(rm, pri_list);
    ok(hr == S_OK, "LoadPriFiles valid got %#lx\n", hr);

    /* Check AllResourceMaps */
    hr = IResourceManager_get_AllResourceMaps(rm, &all_maps);
    ok(hr == S_OK && all_maps != NULL, "get_AllResourceMaps got %#lx\n", hr);
    hr = IMapView_HSTRING_ResourceMap_get_Size(all_maps, &sz);
    ok(hr == S_OK && sz >= 1, "AllResourceMaps size=%u hr=%#lx\n", sz, hr);
    WindowsCreateString(L"TestApp", 7, &hkey);
    hr = IMapView_HSTRING_ResourceMap_HasKey(all_maps, hkey, &bval);
    ok(hr == S_OK && bval == TRUE, "HasKey(TestApp) got %#lx b=%d\n", hr, bval);
    WindowsDeleteString(hkey);
    IMapView_HSTRING_ResourceMap_Release(all_maps);

    /* MainResourceMap + Subtree + IMapView */
    hr = IResourceManager_get_MainResourceMap(rm, &main_map);
    ok(hr == S_OK && main_map != NULL, "get_MainResourceMap got %#lx\n", hr);

    WindowsCreateString(L"Resources", 9, &hkey);
    hr = IResourceMap_GetSubtree(main_map, hkey, &sub_map);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && sub_map != NULL, "GetSubtree(Resources) got %#lx\n", hr);

    WindowsCreateString(L"DoesNotExist", 12, &hkey);
    hr = IResourceMap_GetSubtree(main_map, hkey, &missing_sub);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && missing_sub == NULL, "GetSubtree(missing) got %#lx map=%p\n", hr, missing_sub);

    /* IMapView::Lookup missing -> E_BOUNDS, existing -> NamedResource */
    hr = IResourceMap_QueryInterface(main_map, &IID_IMapView_HSTRING_NamedResource, (void **)&map_view);
    ok(hr == S_OK, "QI IMapView got %#lx\n", hr);
    WindowsCreateString(L"Resources/NoSuchKey", 19, &hkey);
    hr = IMapView_HSTRING_NamedResource_Lookup(map_view, hkey, &nres);
    WindowsDeleteString(hkey);
    ok(hr == E_BOUNDS && nres == NULL, "IMapView Lookup missing got %#lx\n", hr);

    WindowsCreateString(L"Resources/Greeting", 18, &hkey);
    hr = IMapView_HSTRING_NamedResource_Lookup(map_view, hkey, &nres);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && nres != NULL, "IMapView Lookup Greeting got %#lx\n", hr);
    if (nres)
    {
        IVectorView_ResourceCandidate *all_c = NULL;
        hr = INamedResource_get_Candidates(nres, &all_c);
        ok(hr == S_OK && all_c != NULL, "get_Candidates got %#lx\n", hr);
        if (all_c)
        {
            hr = IVectorView_ResourceCandidate_get_Size(all_c, &sz);
            ok(hr == S_OK && sz == 3, "Greeting candidates=%u (expected 3)\n", sz);
            IVectorView_ResourceCandidate_Release(all_c);
        }
        INamedResource_Release(nres);
    }
    IMapView_HSTRING_NamedResource_Release(map_view);

    /* ResourceContext qualifier overrides & scoring */
    WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceContext,
                        (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceContext), &hcls);
    hr = RoGetActivationFactory(hcls, &IID_IResourceContextStatics2, (void **)&rc_stat2);
    WindowsDeleteString(hcls);
    ok(hr == S_OK, "RoGetActivationFactory(ResourceContext) got %#lx\n", hr);

    hr = IResourceContextStatics2_GetForViewIndependentUse(rc_stat2, &ctx);
    ok(hr == S_OK && ctx != NULL, "GetForViewIndependentUse got %#lx\n", hr);
    hr = IResourceContext_get_QualifierValues(ctx, &qobs);
    ok(hr == S_OK && qobs != NULL, "get_QualifierValues got %#lx\n", hr);
    hr = IObservableMap_HSTRING_HSTRING_QueryInterface(qobs, &IID_IMap_HSTRING_HSTRING, (void **)&qmap);
    ok(hr == S_OK, "QI IMap<HSTRING,HSTRING> got %#lx\n", hr);

    /* Test Language=fr-FR -> "Bonjour" */
    WindowsCreateString(L"Language", 8, &hkey);
    WindowsCreateString(L"fr-FR", 5, &hval);
    hr = IMap_HSTRING_HSTRING_Insert(qmap, hkey, hval, &replaced);
    ok(hr == S_OK, "Insert Language=fr-FR got %#lx\n", hr);
    WindowsDeleteString(hkey);
    WindowsDeleteString(hval);

    WindowsCreateString(L"Resources/Greeting", 18, &hkey);
    hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
    ok(hr == S_OK && cand != NULL, "GetValueForContext fr-FR got %#lx\n", hr);
    if (cand)
    {
        hr = IResourceCandidate_get_ValueAsString(cand, &hval);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Bonjour"),
           "fr-FR expected Bonjour, got %s\n", debugstr_hstring(hval));
        WindowsDeleteString(hval);
        IResourceCandidate_Release(cand);
        cand = NULL;
    }

    /* Test Language=en-GB -> scores en-US ("Hello US") over neutral */
    WindowsCreateString(L"Language", 8, &hval);
    {
        HSTRING hgb;
        WindowsCreateString(L"en-GB", 5, &hgb);
        IMap_HSTRING_HSTRING_Insert(qmap, hval, hgb, &replaced);
        WindowsDeleteString(hgb);
    }
    WindowsDeleteString(hval);

    hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
    ok(hr == S_OK && cand != NULL, "GetValueForContext en-GB got %#lx\n", hr);
    if (cand)
    {
        hr = IResourceCandidate_get_ValueAsString(cand, &hval);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Hello US"),
           "en-GB expected Hello US, got %s\n", debugstr_hstring(hval));
        WindowsDeleteString(hval);
        IResourceCandidate_Release(cand);
        cand = NULL;
    }

    /* Test Language=ja-JP -> falls back to neutral ("Hello Default") */
    WindowsCreateString(L"Language", 8, &hval);
    {
        HSTRING hjp;
        WindowsCreateString(L"ja-JP", 5, &hjp);
        IMap_HSTRING_HSTRING_Insert(qmap, hval, hjp, &replaced);
        WindowsDeleteString(hjp);
    }
    WindowsDeleteString(hval);

    hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
    ok(hr == S_OK && cand != NULL, "GetValueForContext ja-JP got %#lx\n", hr);
    if (cand)
    {
        hr = IResourceCandidate_get_ValueAsString(cand, &hval);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Hello Default"),
           "ja-JP expected Hello Default, got %s\n", debugstr_hstring(hval));
        WindowsDeleteString(hval);
        IResourceCandidate_Release(cand);
        cand = NULL;
    }
    WindowsDeleteString(hkey);

    /* Test Scale=200 -> Files/Assets/Logo.png resolves to Assets\Logo.scale-200.png */
    WindowsCreateString(L"Scale", 5, &hkey);
    WindowsCreateString(L"200", 3, &hval);
    IMap_HSTRING_HSTRING_Insert(qmap, hkey, hval, &replaced);
    WindowsDeleteString(hkey);
    WindowsDeleteString(hval);

    WindowsCreateString(L"Files/Assets/Logo.png", 21, &hkey);
    hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && cand != NULL, "GetValueForContext Scale=200 got %#lx\n", hr);
    if (cand)
    {
        ResourceCandidateKind kind = 99;
        IAsyncOperation_StorageFile *fop = NULL;
        hr = IResourceCandidate_QueryInterface(cand, &IID_IResourceCandidate3, (void **)&cand3);
        ok(hr == S_OK, "QI IResourceCandidate3 got %#lx\n", hr);
        hr = IResourceCandidate3_get_Kind(cand3, &kind);
        ok(hr == S_OK && kind == ResourceCandidateKind_File, "Kind=%d\n", kind);
        IResourceCandidate3_Release(cand3);

        hr = IResourceCandidate_get_ValueAsString(cand, &hval);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Assets\\Logo.scale-200.png"),
           "Scale=200 got %s\n", debugstr_hstring(hval));
        WindowsDeleteString(hval);

        hr = IResourceCandidate_GetValueAsFileAsync(cand, &fop);
        ok(hr == S_OK && fop != NULL, "GetValueAsFileAsync got %#lx\n", hr);
        if (fop)
        {
            IStorageFile *sf = NULL;
            hr = IAsyncOperation_StorageFile_GetResults(fop, &sf);
            ok(hr == S_OK && sf != NULL, "GetValueAsFileAsync GetResults got %#lx\n", hr);
            if (sf) IStorageFile_Release(sf);
            IAsyncOperation_StorageFile_Release(fop);
        }
        IResourceCandidate_Release(cand);
        cand = NULL;
    }

    /* Test ms-appx:/// and ms-appx://<pkg>/ and ms-appx-web:/// URI resolution */
    {
        static const WCHAR *const appx_uris[] =
        {
            L"ms-appx:///Assets/Logo.png",
            L"ms-appx://TestApp/Assets/Logo.png",
            L"ms-appx-web:///Assets/Logo.png",
        };
        UINT32 ui;
        for (ui = 0; ui < ARRAY_SIZE(appx_uris); ui++)
        {
            WindowsCreateString(appx_uris[ui], (UINT32)wcslen(appx_uris[ui]), &hkey);
            hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
            WindowsDeleteString(hkey);
            ok(hr == S_OK && cand != NULL, "ms-appx URI[%u] got %#lx cand=%p\n", ui, hr, cand);
            if (cand)
            {
                hr = IResourceCandidate_get_ValueAsString(cand, &hval);
                ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Assets\\Logo.scale-200.png"),
                   "ms-appx URI[%u] value got %s\n", ui, debugstr_hstring(hval));
                WindowsDeleteString(hval);
                IResourceCandidate_Release(cand);
                cand = NULL;
            }
        }
    }

    /* Test ms-appx:/// disk fallback inside package root */
    {
        WCHAR disk_path[MAX_PATH];
        HANDLE hdf;
        DWORD dwr = 0;
        static const char disk_payload[] = "XBF_DISK_FALLBACK";

        swprintf(disk_path, ARRAY_SIZE(disk_path), L"%s\\DiskOnly.txt", tmp_dir);
        hdf = CreateFileW(disk_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        ok(hdf != INVALID_HANDLE_VALUE, "CreateFile DiskOnly.txt failed\n");
        if (hdf != INVALID_HANDLE_VALUE)
        {
            WriteFile(hdf, disk_payload, (DWORD)strlen(disk_payload), &dwr, NULL);
            CloseHandle(hdf);
        }

        WindowsCreateString(L"ms-appx:///DiskOnly.txt", 23, &hkey);
        hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
        WindowsDeleteString(hkey);
        ok(hr == S_OK && cand != NULL, "ms-appx disk fallback got %#lx cand=%p\n", hr, cand);
        if (cand)
        {
            ResourceCandidateKind kind = 99;
            IAsyncOperation_IRandomAccessStream *sop = NULL;
            hr = IResourceCandidate_QueryInterface(cand, &IID_IResourceCandidate3, (void **)&cand3);
            ok(hr == S_OK, "QI cand3 disk got %#lx\n", hr);
            hr = IResourceCandidate3_get_Kind(cand3, &kind);
            ok(hr == S_OK && kind == ResourceCandidateKind_File, "disk fallback kind=%d\n", kind);
            IResourceCandidate3_Release(cand3);

            hr = IResourceCandidate_QueryInterface(cand, &IID_IResourceCandidate2, (void **)&cand2);
            ok(hr == S_OK, "QI cand2 disk got %#lx\n", hr);
            hr = IResourceCandidate2_GetValueAsStreamAsync(cand2, &sop);
            ok(hr == S_OK && sop != NULL, "disk fallback stream op got %#lx\n", hr);
            if (sop)
            {
                IRandomAccessStream *ras = NULL;
                UINT64 stream_sz = 0;
                hr = IAsyncOperation_IRandomAccessStream_GetResults(sop, &ras);
                ok(hr == S_OK && ras != NULL, "disk fallback GetResults got %#lx\n", hr);
                if (ras)
                {
                    hr = IRandomAccessStream_get_Size(ras, &stream_sz);
                    ok(hr == S_OK && stream_sz == strlen(disk_payload),
                       "disk fallback stream size=%I64u\n", stream_sz);
                    IRandomAccessStream_Release(ras);
                }
                IAsyncOperation_IRandomAccessStream_Release(sop);
            }
            IResourceCandidate2_Release(cand2);
            IResourceCandidate_Release(cand);
            cand = NULL;
        }
        DeleteFileW(disk_path);
    }

    /* Test EmbeddedData candidate: Kind==EmbeddedData, ValueAsString->0x80073B15, GetValueAsStreamAsync reads 4 bytes */
    WindowsCreateString(L"Resources/RawBlob", 17, &hkey);
    hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && cand != NULL, "GetValue RawBlob got %#lx\n", hr);
    if (cand)
    {
        ResourceCandidateKind kind = 99;
        IAsyncOperation_IRandomAccessStream *sop = NULL;
        hr = IResourceCandidate_QueryInterface(cand, &IID_IResourceCandidate3, (void **)&cand3);
        ok(hr == S_OK, "QI cand3 got %#lx\n", hr);
        hr = IResourceCandidate3_get_Kind(cand3, &kind);
        ok(hr == S_OK && kind == ResourceCandidateKind_EmbeddedData, "Kind=%d\n", kind);
        IResourceCandidate3_Release(cand3);

        hr = IResourceCandidate_get_ValueAsString(cand, &hval);
        ok(hr == HRESULT_FROM_WIN32(ERROR_MRM_RESOURCE_TYPE_MISMATCH), "EmbeddedData ValueAsString got %#lx\n", hr);

        hr = IResourceCandidate_QueryInterface(cand, &IID_IResourceCandidate2, (void **)&cand2);
        ok(hr == S_OK, "QI cand2 got %#lx\n", hr);
        hr = IResourceCandidate2_GetValueAsStreamAsync(cand2, &sop);
        ok(hr == S_OK && sop != NULL, "GetValueAsStreamAsync got %#lx\n", hr);
        if (sop)
        {
            IRandomAccessStream *ras = NULL;
            UINT64 stream_sz = 0;
            hr = IAsyncOperation_IRandomAccessStream_GetResults(sop, &ras);
            ok(hr == S_OK && ras != NULL, "GetValueAsStreamAsync GetResults got %#lx\n", hr);
            if (ras)
            {
                hr = IRandomAccessStream_get_Size(ras, &stream_sz);
                ok(hr == S_OK && stream_sz == 4, "EmbeddedData stream size=%I64u\n", stream_sz);
                IRandomAccessStream_Release(ras);
            }
            IAsyncOperation_IRandomAccessStream_Release(sop);
        }
        IResourceCandidate2_Release(cand2);
        IResourceCandidate_Release(cand);
        cand = NULL;
    }

    /* Clone & Reset context */
    hr = IResourceContext_Clone(ctx, &cloned);
    ok(hr == S_OK && cloned != NULL, "Clone got %#lx\n", hr);
    if (cloned) IResourceContext_Release(cloned);
    hr = IResourceContext_Reset(ctx);
    ok(hr == S_OK, "Reset got %#lx\n", hr);

    /* Test ResourceManagerQueueGetString with qualifier override & insufficient buffer */
    {
        WCHAR qbuf[64];
        SIZE_T req = 0;
        hr = ResourceManagerQueueGetString(L"ms-resource:///Resources/Greeting", NULL, L"Language=fr-FR",
                                           qbuf, 2, &req);
        ok(hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) && req == 8, "small buf got %#lx req=%Iu\n", hr, req);
        hr = ResourceManagerQueueGetString(L"ms-resource:///Resources/Greeting", NULL, L"Language=fr-FR",
                                           qbuf, ARRAY_SIZE(qbuf), &req);
        ok(hr == S_OK && !wcscmp(qbuf, L"Bonjour"), "QueueGetString fr-FR got %#lx %s\n", hr, debugstr_w(qbuf));
    }

    /* Test ResourceLoader */
    WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_ResourceLoader,
                        (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_ResourceLoader), &hcls);
    hr = RoGetActivationFactory(hcls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(hcls);
    ok(hr == S_OK, "RoGetActivationFactory(ResourceLoader) got %#lx\n", hr);

    hr = IActivationFactory_QueryInterface(af, &IID_IResourceLoaderStatics, (void **)&rl_s1);
    ok(hr == S_OK, "QI rl_s1 got %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(af, &IID_IResourceLoaderStatics2, (void **)&rl_s2);
    ok(hr == S_OK, "QI rl_s2 got %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(af, &IID_IResourceLoaderStatics4, (void **)&rl_s4);
    ok(hr == S_OK, "QI rl_s4 got %#lx\n", hr);
    IActivationFactory_Release(af);

    /* Invalid subtree -> ERROR_MRM_MAP_NOT_FOUND (0x80073B1F) */
    WindowsCreateString(L"NoSuchSubtree", 13, &hkey);
    hr = IResourceLoaderStatics2_GetForViewIndependentUseWithName(rl_s2, hkey, &bad_ldr);
    WindowsDeleteString(hkey);
    ok(hr == HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND) && bad_ldr == NULL,
       "bad subtree got %#lx\n", hr);

    hr = IResourceLoaderStatics2_GetForViewIndependentUse(rl_s2, &ldr);
    ok(hr == S_OK && ldr != NULL, "GetForViewIndependentUse got %#lx\n", hr);

    /* Dot-to-slash rule: "Button.Content" -> "Resources/Button/Content" -> "Click Me" */
    WindowsCreateString(L"Button.Content", 14, &hkey);
    hr = IResourceLoader_GetString(ldr, hkey, &hval);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Click Me"),
       "Button.Content got %#lx %s\n", hr, debugstr_hstring(hval));
    WindowsDeleteString(hval);

    /* Missing key -> S_OK + empty string "" (5 not-found HRESULTs normalization) */
    WindowsCreateString(L"NonExistentKey", 14, &hkey);
    hr = IResourceLoader_GetString(ldr, hkey, &hval);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && WindowsIsStringEmpty(hval), "missing key got %#lx %s\n", hr, debugstr_hstring(hval));
    WindowsDeleteString(hval);

    /* GetStringForUri & GetStringForReference */
    hr = IResourceLoader_QueryInterface(ldr, &IID_IResourceLoader2, (void **)&ldr2);
    ok(hr == S_OK, "QI IResourceLoader2 got %#lx\n", hr);
    {
        IUriRuntimeClass *uri = NULL, *bad_uri = NULL;
        hr = create_uri_helper(L"ms-resource:///Resources/Button/Content", &uri);
        ok(hr == S_OK && uri != NULL, "create_uri got %#lx\n", hr);
        if (uri)
        {
            hr = IResourceLoader2_GetStringForUri(ldr2, uri, &hval);
            ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Click Me"),
               "GetStringForUri got %#lx %s\n", hr, debugstr_hstring(hval));
            WindowsDeleteString(hval);

            hr = IResourceLoaderStatics_GetStringForReference(rl_s1, uri, &hval);
            ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Click Me"),
               "GetStringForReference got %#lx %s\n", hr, debugstr_hstring(hval));
            WindowsDeleteString(hval);
            IUriRuntimeClass_Release(uri);
        }
        hr = create_uri_helper(L"http://example.com/test", &bad_uri);
        if (SUCCEEDED(hr) && bad_uri)
        {
            hr = IResourceLoader2_GetStringForUri(ldr2, bad_uri, &hval);
            ok(hr == E_INVALIDARG, "non-ms-resource URI got %#lx\n", hr);
            IUriRuntimeClass_Release(bad_uri);
        }
        hr = IResourceLoader2_GetStringForUri(ldr2, NULL, &hval);
        ok(hr == E_INVALIDARG, "NULL URI got %#lx\n", hr);
    }

    /* GetDefaultPriPath(NULL) unpackaged -> APPMODEL_ERROR_NO_PACKAGE */
    hr = IResourceLoaderStatics4_GetDefaultPriPath(rl_s4, NULL, &hval);
    ok(hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE), "GetDefaultPriPath unpackaged got %#lx\n", hr);

    /* UnloadPriFiles */
    hr = IResourceManager_UnloadPriFiles(rm, pri_list);
    ok(hr == S_OK, "UnloadPriFiles got %#lx\n", hr);

    IResourceLoader2_Release(ldr2);
    IResourceLoader_Release(ldr);
    IResourceLoaderStatics4_Release(rl_s4);
    IResourceLoaderStatics2_Release(rl_s2);
    IResourceLoaderStatics_Release(rl_s1);
    IMap_HSTRING_HSTRING_Release(qmap);
    IObservableMap_HSTRING_HSTRING_Release(qobs);
    IResourceContext_Release(ctx);
    IResourceContextStatics2_Release(rc_stat2);
    IResourceMap_Release(sub_map);
    IResourceMap_Release(main_map);
    IResourceManager_Release(rm);
    IResourceManagerStatics_Release(rm_stat);
    IIterable_IStorageFile_Release(pri_list);

    DeleteFileW(logo_path);
    RemoveDirectoryW(assets_dir);
    DeleteFileW(bad_path);
    DeleteFileW(pri_path);
    RemoveDirectoryW(tmp_dir);
}

/*
 * Builds a minimal 1-item PRI ("Resources/FallbackTest") with optional corruption mode:
 *   mode 0: valid PRI testing fallback_score=1.0 exact match (en-US="US Exact") vs fallback_score=0.0 partial (en-GB="GB Partial")
 *   mode 1: [def_hnamesx] parent 2-node cycle (node 1 <-> node 2)
 *   mode 2: [def_hnamesx] parent self-loop (node 1 -> node 1)
 *   mode 3: [mrm_res_map2_] invalid large_table_size = 4 (< 12)
 *   mode 4: [mrm_res_map2_] OOB first_item_idx + group_size > num_items
 *   mode 5: [mrm_dataitem] OOB candidate data_item_idx >= num_small_items
 */
static BOOL write_custom_pri(const WCHAR *path, int mode)
{
    static const char tag_desc[16]   = "[mrm_pridescex]";
    static const char tag_hsch[16]   = "[mrm_hschemaex]";
    static const char tag_decn[16]   = "[mrm_decn_info]";
    static const char tag_rmap[16]   = "[mrm_res_map2_]";
    static const char tag_data[16]   = "[mrm_dataitem]\0";
    static const char tag_hnames[16] = "[def_hnamesx]  ";

    struct byte_buf s_desc, s_hsch, s_decn, s_rmap, s_data;
    struct byte_buf env[5], file_buf;
    const char *tags[5] = { tag_desc, tag_hsch, tag_decn, tag_rmap, tag_data };
    UINT32 rel_off[5], data_off, total_size, i;
    HANDLE hfile;
    DWORD written = 0;

    bb_init(&s_desc); bb_init(&s_hsch); bb_init(&s_decn); bb_init(&s_rmap); bb_init(&s_data);
    for (i = 0; i < 5; i++) bb_init(&env[i]);
    bb_init(&file_buf);

    /* Section 0: [mrm_pridescex] */
    bb_u16(&s_desc, 0); bb_u16(&s_desc, 0xFFFF); bb_u16(&s_desc, 0);
    bb_u16(&s_desc, 1); bb_u16(&s_desc, 1); bb_u16(&s_desc, 1);
    bb_u16(&s_desc, 3); bb_u16(&s_desc, 0); bb_u16(&s_desc, 1); bb_u16(&s_desc, 0);
    bb_u16(&s_desc, 1); bb_u16(&s_desc, 2); bb_u16(&s_desc, 3); bb_u16(&s_desc, 4);

    /* Section 1: [mrm_hschemaex] + [def_hnamesx] */
    {
        const WCHAR unique_name[] = L"ms-resource://FallbackApp";
        const WCHAR simple_name[] = L"FallbackApp";
        const char ascii_pool[] = "ResourcesFallbackTest";
        UINT32 ascii_len = (UINT32)strlen(ascii_pool);
        UINT16 p1 = (mode == 1) ? 2 : (mode == 2 ? 1 : 0);
        UINT16 p2 = 1;
        struct { UINT16 parent, full_len, up, flen, off, payload; } nodes[3] =
        {
            { 0,  0,  0,   0x1000,      0, 0 },
            { p1, 9,  'R', 0x3000 | 9,  0, 1 },
            { p2, 22, 'F', 0x2000 | 12, 9, 0 },
        };

        bb_u16(&s_hsch, 1); bb_u16(&s_hsch, ARRAY_SIZE(unique_name)); bb_u16(&s_hsch, ARRAY_SIZE(simple_name)); bb_u16(&s_hsch, 0);
        bb_append(&s_hsch, tag_hnames, 16);
        bb_u16(&s_hsch, 1); bb_u16(&s_hsch, 0); bb_u32(&s_hsch, 0); bb_u32(&s_hsch, 0x5678); bb_u32(&s_hsch, 2); bb_u32(&s_hsch, 1);
        bb_append(&s_hsch, unique_name, sizeof(unique_name));
        bb_append(&s_hsch, simple_name, sizeof(simple_name));
        bb_pad4(&s_hsch);
        bb_u32(&s_hsch, 22); bb_u32(&s_hsch, 3); bb_u32(&s_hsch, 2); bb_u32(&s_hsch, 1);
        bb_u32(&s_hsch, 0); bb_u32(&s_hsch, 28 + 3*12 + 2*8 + 1*2 + ascii_len); bb_u32(&s_hsch, ascii_len);
        for (i = 0; i < 3; i++)
        {
            bb_u16(&s_hsch, nodes[i].parent); bb_u16(&s_hsch, nodes[i].full_len);
            bb_u16(&s_hsch, nodes[i].up);     bb_u16(&s_hsch, nodes[i].flen);
            bb_u16(&s_hsch, nodes[i].off);    bb_u16(&s_hsch, nodes[i].payload);
        }
        for (i = 0; i < 2; i++) { bb_u16(&s_hsch, (UINT16)i); bb_u16(&s_hsch, 0); bb_u16(&s_hsch, 0); bb_u16(&s_hsch, 0); }
        bb_u16(&s_hsch, 2);
        bb_append(&s_hsch, ascii_pool, ascii_len);
    }

    /* Section 2: [mrm_decn_info] (en-US with fallback=1000 vs en-GB with fallback=0) */
    {
        static const WCHAR spool[] = L"en-US\0en-GB";
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 2); bb_u16(&s_decn, 2); bb_u16(&s_decn, 1); bb_u16(&s_decn, 4); bb_u16(&s_decn, ARRAY_SIZE(spool));
        /* decisions[1] */
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 2); /* d0: indices[2..3] = {qset 0, qset 1} */
        /* qsets[2] */
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 1); /* qset 0: qual 0 (en-US, fallback=1000) */
        bb_u16(&s_decn, 1); bb_u16(&s_decn, 1); /* qset 1: qual 1 (en-GB, fallback=0) */
        /* qualifiers[2] */
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 900); bb_u16(&s_decn, 1000); bb_u16(&s_decn, 0);
        bb_u16(&s_decn, 1); bb_u16(&s_decn, 900); bb_u16(&s_decn, 0);    bb_u16(&s_decn, 0);
        /* base_qualifiers[2] */
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0); bb_u16(&s_decn, 10); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0);
        bb_u16(&s_decn, 2); bb_u16(&s_decn, 0); bb_u16(&s_decn, 0); bb_u16(&s_decn, 10); bb_u16(&s_decn, 6); bb_u16(&s_decn, 0);
        /* index_table[4] */
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 1);
        bb_u16(&s_decn, 0); bb_u16(&s_decn, 1);
        bb_append(&s_decn, spool, sizeof(spool));
    }

    /* Section 4: [mrm_dataitem] */
    {
        const WCHAR d0[] = L"US Exact";
        const WCHAR d1[] = L"GB Partial";
        struct byte_buf raw;
        bb_init(&raw);
        bb_append(&raw, d0, sizeof(d0));
        bb_append(&raw, d1, sizeof(d1));
        bb_u32(&s_data, 0); bb_u16(&s_data, 2); bb_u16(&s_data, 0); bb_u32(&s_data, (UINT32)raw.len);
        bb_u16(&s_data, 0); bb_u16(&s_data, sizeof(d0));
        bb_u16(&s_data, sizeof(d0)); bb_u16(&s_data, sizeof(d1));
        bb_append(&s_data, raw.data, raw.len);
        bb_free(&raw);
    }

    /* Section 3: [mrm_res_map2_] */
    bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 0);
    bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 2);
    bb_u16(&s_rmap, 1); /* num_value_types */
    bb_u16(&s_rmap, 1); /* num_i2g */
    bb_u16(&s_rmap, 1); /* num_ig */
    bb_u16(&s_rmap, 1); /* num_ii */
    bb_u16(&s_rmap, 0); /* flags */
    bb_u32(&s_rmap, 2); /* num_candidates */
    bb_u32(&s_rmap, 0); /* internal_data_size */
    bb_u32(&s_rmap, mode == 3 ? 4 : 0); /* large_table_size */
    /* vt[1] */
    bb_u32(&s_rmap, 4); bb_u32(&s_rmap, 0);
    /* i2g[1] */
    bb_u16(&s_rmap, mode == 4 ? 1 : 0); bb_u16(&s_rmap, 0);
    /* ig[1] */
    bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 0);
    /* ii[1] */
    bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 0);
    /* optional 4-byte corrupt large table */
    if (mode == 3) bb_u32(&s_rmap, 0);
    /* candidates[2] */
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 0); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, mode == 5 ? 99 : 0); bb_u16(&s_rmap, 4);
    bb_u8(&s_rmap, 1); bb_u8(&s_rmap, 0); bb_u16(&s_rmap, 0); bb_u16(&s_rmap, 1); bb_u16(&s_rmap, 4);

    build_section_envelope(&env[0], tags[0], &s_desc);
    build_section_envelope(&env[1], tags[1], &s_hsch);
    build_section_envelope(&env[2], tags[2], &s_decn);
    build_section_envelope(&env[3], tags[3], &s_rmap);
    build_section_envelope(&env[4], tags[4], &s_data);

    data_off = 32 + 5 * 32;
    total_size = data_off;
    for (i = 0; i < 5; i++)
    {
        rel_off[i] = total_size - data_off;
        total_size += (UINT32)env[i].len;
    }
    total_size += 16;

    bb_append(&file_buf, "mrm_pri2", 8);
    bb_u16(&file_buf, 0); bb_u16(&file_buf, 1);
    bb_u32(&file_buf, total_size); bb_u32(&file_buf, 32); bb_u32(&file_buf, data_off);
    bb_u16(&file_buf, 5); bb_u16(&file_buf, 0); bb_u32(&file_buf, 0);
    for (i = 0; i < 5; i++)
    {
        bb_append(&file_buf, tags[i], 16);
        bb_u16(&file_buf, 0); bb_u16(&file_buf, 0); bb_u32(&file_buf, 0);
        bb_u32(&file_buf, rel_off[i]); bb_u32(&file_buf, (UINT32)env[i].len);
    }
    for (i = 0; i < 5; i++) bb_append(&file_buf, env[i].data, env[i].len);
    bb_u32(&file_buf, 0xDEFFFADEu); bb_u32(&file_buf, total_size); bb_append(&file_buf, "mrm_pri2", 8);

    hfile = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile != INVALID_HANDLE_VALUE)
    {
        WriteFile(hfile, file_buf.data, (DWORD)file_buf.len, &written, NULL);
        CloseHandle(hfile);
    }

    bb_free(&s_desc); bb_free(&s_hsch); bb_free(&s_decn); bb_free(&s_rmap); bb_free(&s_data);
    for (i = 0; i < 5; i++) bb_free(&env[i]);
    bb_free(&file_buf);
    return hfile != INVALID_HANDLE_VALUE && written == total_size;
}

static void test_pri_corrupt_and_fallback(void)
{
    WCHAR tmp_dir[MAX_PATH], pri_path[MAX_PATH];
    IResourceManagerStatics *rm_stat = NULL;
    IResourceManager *rm = NULL;
    IResourceMap *main_map = NULL;
    IResourceContextStatics2 *rc_stat2 = NULL;
    IResourceContext *ctx = NULL;
    IObservableMap_HSTRING_HSTRING *qobs = NULL;
    IMap_HSTRING_HSTRING *qmap = NULL;
    IResourceCandidate *cand = NULL;
    IIterable_IStorageFile *list = NULL;
    HSTRING hcls, hkey, hval;
    boolean replaced = FALSE, is_match = FALSE, is_default = FALSE;
    HRESULT hr;
    int mode;

    GetTempPathW(ARRAY_SIZE(tmp_dir), tmp_dir);
    GetTempFileNameW(tmp_dir, L"mrc", 0, tmp_dir);
    DeleteFileW(tmp_dir);
    ok(CreateDirectoryW(tmp_dir, NULL), "CreateDirectoryW failed\n");
    swprintf(pri_path, ARRAY_SIZE(pri_path), L"%s\\custom.pri", tmp_dir);

    WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceManager,
                        (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceManager), &hcls);
    hr = RoGetActivationFactory(hcls, &IID_IResourceManagerStatics, (void **)&rm_stat);
    WindowsDeleteString(hcls);
    ok(hr == S_OK, "RoGetActivationFactory(ResourceManager) got %#lx\n", hr);
    hr = IResourceManagerStatics_get_Current(rm_stat, &rm);
    ok(hr == S_OK && rm != NULL, "get_Current got %#lx\n", hr);

    /* Corrupt PRI negative tests (modes 1..5) -> ERROR_MRM_INVALID_PRI_FILE */
    for (mode = 1; mode <= 5; mode++)
    {
        ok(write_custom_pri(pri_path, mode), "write_custom_pri mode %d failed\n", mode);
        list = create_single_file_list(pri_path);
        hr = IResourceManager_LoadPriFiles(rm, list);
        ok(hr == HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE),
           "corrupt PRI mode %d got %#lx (expected %#lx)\n",
           mode, hr, HRESULT_FROM_WIN32(ERROR_MRM_INVALID_PRI_FILE));
        IIterable_IStorageFile_Release(list);
        DeleteFileW(pri_path);
    }

    /* Fallback score > 0 exact match ranking test (mode 0) */
    ok(write_custom_pri(pri_path, 0), "write_custom_pri mode 0 failed\n");
    list = create_single_file_list(pri_path);
    hr = IResourceManager_LoadPriFiles(rm, list);
    ok(hr == S_OK, "LoadPriFiles fallback PRI got %#lx\n", hr);

    WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceContext,
                        (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceContext), &hcls);
    hr = RoGetActivationFactory(hcls, &IID_IResourceContextStatics2, (void **)&rc_stat2);
    WindowsDeleteString(hcls);
    ok(hr == S_OK, "ResourceContext factory got %#lx\n", hr);
    hr = IResourceContextStatics2_GetForViewIndependentUse(rc_stat2, &ctx);
    ok(hr == S_OK && ctx != NULL, "GetForViewIndependentUse got %#lx\n", hr);
    hr = IResourceContext_get_QualifierValues(ctx, &qobs);
    ok(hr == S_OK, "get_QualifierValues got %#lx\n", hr);
    hr = IObservableMap_HSTRING_HSTRING_QueryInterface(qobs, &IID_IMap_HSTRING_HSTRING, (void **)&qmap);
    ok(hr == S_OK, "QI IMap got %#lx\n", hr);

    WindowsCreateString(L"Language", 8, &hkey);
    WindowsCreateString(L"en-US", 5, &hval);
    IMap_HSTRING_HSTRING_Insert(qmap, hkey, hval, &replaced);
    WindowsDeleteString(hkey);
    WindowsDeleteString(hval);

    hr = IResourceManager_get_MainResourceMap(rm, &main_map);
    ok(hr == S_OK && main_map != NULL, "get_MainResourceMap got %#lx\n", hr);
    WindowsCreateString(L"Resources/FallbackTest", 22, &hkey);
    hr = IResourceMap_GetValueForContext(main_map, hkey, ctx, &cand);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && cand != NULL, "GetValueForContext FallbackTest got %#lx\n", hr);
    if (cand)
    {
        hr = IResourceCandidate_get_ValueAsString(cand, &hval);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"US Exact"),
           "fallback=1.0 exact en-US should beat partial en-GB, got %s\n", debugstr_hstring(hval));
        WindowsDeleteString(hval);
        hr = IResourceCandidate_get_IsMatch(cand, &is_match);
        ok(hr == S_OK && is_match == TRUE, "IsMatch got %#lx %d\n", hr, is_match);
        hr = IResourceCandidate_get_IsDefault(cand, &is_default);
        ok(hr == S_OK && is_default == TRUE, "IsDefault got %#lx %d\n", hr, is_default);
        IResourceCandidate_Release(cand);
    }

    hr = IResourceManager_UnloadPriFiles(rm, list);
    ok(hr == S_OK, "UnloadPriFiles fallback PRI got %#lx\n", hr);

    IResourceMap_Release(main_map);
    IMap_HSTRING_HSTRING_Release(qmap);
    IObservableMap_HSTRING_HSTRING_Release(qobs);
    IResourceContext_Release(ctx);
    IResourceContextStatics2_Release(rc_stat2);
    IIterable_IStorageFile_Release(list);
    IResourceManager_Release(rm);
    IResourceManagerStatics_Release(rm_stat);
    DeleteFileW(pri_path);
    RemoveDirectoryW(tmp_dir);
}

static void run_packaged_child(void)
{
    WCHAR buf[256];
    SIZE_T out_len = 0;
    HSTRING hcls, hkey, hval;
    IResourceLoaderStatics2 *rl_s2 = NULL;
    IResourceLoaderStatics4 *rl_s4 = NULL;
    IResourceLoader *ldr = NULL;
    HRESULT hr;

    /* Auto-loaded resources.pri from WINE_APPX_MANIFEST directory */
    WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_ResourceLoader,
                        (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_ResourceLoader), &hcls);
    hr = RoGetActivationFactory(hcls, &IID_IResourceLoaderStatics2, (void **)&rl_s2);
    ok(hr == S_OK, "child RoGetActivationFactory got %#lx\n", hr);
    hr = RoGetActivationFactory(hcls, &IID_IResourceLoaderStatics4, (void **)&rl_s4);
    WindowsDeleteString(hcls);
    ok(hr == S_OK, "child RoGetActivationFactory s4 got %#lx\n", hr);

    hr = IResourceLoaderStatics2_GetForViewIndependentUse(rl_s2, &ldr);
    ok(hr == S_OK && ldr != NULL, "child GetForViewIndependentUse got %#lx\n", hr);
    WindowsCreateString(L"Button.Content", 14, &hkey);
    hr = IResourceLoader_GetString(ldr, hkey, &hval);
    WindowsDeleteString(hkey);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hval, NULL), L"Click Me"),
       "child auto-loaded Button.Content got %#lx %s\n", hr, debugstr_hstring(hval));
    WindowsDeleteString(hval);

    /* GetDefaultPriPath(NULL) succeeds when packaged */
    hr = IResourceLoaderStatics4_GetDefaultPriPath(rl_s4, NULL, &hval);
    ok(hr == S_OK && wcsstr(WindowsGetStringRawBuffer(hval, NULL), L"resources.pri") != NULL,
       "child GetDefaultPriPath got %#lx %s\n", hr, debugstr_hstring(hval));
    WindowsDeleteString(hval);

    /* GetStringValueForManifestField resolves ms-resource:Button/Content from DisplayName */
    hr = GetStringValueForManifestField(1, 1, 2, buf, &out_len);
    ok(hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) && out_len == 9,
       "child GetStringValueForManifestField small got %#lx len=%Iu\n", hr, out_len);
    hr = GetStringValueForManifestField(1, 1, ARRAY_SIZE(buf), buf, &out_len);
    ok(hr == S_OK && !wcscmp(buf, L"Click Me"),
       "child GetStringValueForManifestField(1,1) got %#lx %s\n", hr, debugstr_w(buf));

    IResourceLoader_Release(ldr);
    IResourceLoaderStatics4_Release(rl_s4);
    IResourceLoaderStatics2_Release(rl_s2);
}

static void test_packaged_autoload(const char *argv0)
{
    static const char manifest_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\"\n"
        "         xmlns:uap=\"http://schemas.microsoft.com/appx/manifest/uap/windows10\">\n"
        "  <Identity Name=\"TestApp\" Publisher=\"CN=Test\" Version=\"1.0.0.0\" ProcessorArchitecture=\"neutral\" />\n"
        "  <Properties>\n"
        "    <DisplayName>ms-resource:Button/Content</DisplayName>\n"
        "    <PublisherDisplayName>Test Publisher</PublisherDisplayName>\n"
        "    <Logo>Assets\\Logo.png</Logo>\n"
        "  </Properties>\n"
        "  <Applications>\n"
        "    <Application Id=\"App\" Executable=\"app.exe\" EntryPoint=\"TestApp.App\">\n"
        "      <uap:VisualElements DisplayName=\"ms-resource:Button/Content\" Description=\"Test Desc\" Square150x150Logo=\"Assets\\Logo.png\" />\n"
        "    </Application>\n"
        "  </Applications>\n"
        "</Package>\n";
    WCHAR tmp_dir[MAX_PATH], manifest_path[MAX_PATH], pri_path[MAX_PATH];
    char cmd[MAX_PATH * 2];
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD exit_code = 1, wr;
    HANDLE hf;

    GetTempPathW(ARRAY_SIZE(tmp_dir), tmp_dir);
    GetTempFileNameW(tmp_dir, L"mrmp", 0, tmp_dir);
    DeleteFileW(tmp_dir);
    ok(CreateDirectoryW(tmp_dir, NULL), "CreateDirectoryW failed\n");

    swprintf(manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", tmp_dir);
    swprintf(pri_path, ARRAY_SIZE(pri_path), L"%s\\resources.pri", tmp_dir);

    hf = CreateFileW(manifest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(hf != INVALID_HANDLE_VALUE, "CreateFile manifest failed\n");
    WriteFile(hf, manifest_xml, (DWORD)strlen(manifest_xml), &wr, NULL);
    CloseHandle(hf);

    ok(write_synthetic_pri(pri_path), "write_synthetic_pri failed\n");

    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", manifest_path);
    snprintf(cmd, sizeof(cmd), "\"%s\" mrmcorer child", argv0);
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        WaitForSingleObject(pi.hProcess, 15000);
        GetExitCodeProcess(pi.hProcess, &exit_code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        ok(exit_code == 0, "packaged child exited with %lu\n", exit_code);
    }
    else
    {
        ok(0, "CreateProcessA failed, err %lu\n", GetLastError());
    }
    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", NULL);

    DeleteFileW(pri_path);
    DeleteFileW(manifest_path);
    RemoveDirectoryW(tmp_dir);
}

START_TEST(mrmcorer)
{
    char **argv;
    int argc = winetest_get_mainargs(&argv);
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize failed: %#lx\n", hr);

    if (argc >= 3 && !strcmp(argv[2], "child"))
    {
        run_packaged_child();
    }
    else
    {
        test_c_exports();
        test_pri_and_winrt();
        test_pri_corrupt_and_fallback();
        test_packaged_autoload(argv[0]);
    }

    RoUninitialize();
}
