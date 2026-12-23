/*
 * WinRT Modern Resource Technology (mrmcorer.dll) private definitions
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

#ifndef __WINE_MRMCORER_PRIVATE_H
#define __WINE_MRMCORER_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "winnls.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "appmodel.h"
#include "bcp47langs.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.h"
#include "robuffer.h"
#define WIDL_using_Windows_UI
#include "windows.ui.h"
#define WIDL_using_Windows_ApplicationModel_Resources
#include "windows.applicationmodel.resources.h"
#define WIDL_using_Windows_ApplicationModel_Resources_Core
#include "windows.applicationmodel.resources.core.h"

/* bcp47mrm.dll imports */
HRESULT WINAPI GetDistanceOfClosestLanguageInList(PCWSTR target_tag, PCWSTR language_list,
                                                  WCHAR delimiter, double *score);
HRESULT WINAPI GetClosenessOfUnIsoRegionTags(PCWSTR region1, PCWSTR region2, double *closeness);
HRESULT WINAPI GetApplicationLayoutDirection(PCWSTR package_name, INT *directionality);

/* Built-in MRT qualifier types */
enum mrm_qualifier_type
{
    MRM_QUAL_LANGUAGE        = 0,
    MRM_QUAL_CONTRAST        = 1,
    MRM_QUAL_SCALE           = 2,
    MRM_QUAL_HOME_REGION     = 3,
    MRM_QUAL_TARGET_SIZE     = 4,
    MRM_QUAL_LAYOUT_DIR      = 5,
    MRM_QUAL_THEME           = 6,
    MRM_QUAL_ALTERNATE_FORM  = 7,
    MRM_QUAL_DX_FEATURE      = 8,
    MRM_QUAL_CONFIGURATION   = 9,
    MRM_QUAL_DEVICE_FAMILY   = 10,
    MRM_QUAL_CUSTOM          = 11,
    MRM_QUAL_COUNT           = 12,
};

struct pri_qualifier
{
    UINT16 type;
    UINT16 priority;
    double fallback_score;
    WCHAR *value;
};

struct pri_candidate
{
    ResourceCandidateKind kind;
    WCHAR *value_str;
    BYTE  *data;
    UINT32 data_len;
    WCHAR *pri_dir;
    struct pri_qualifier *qualifiers;
    UINT32 num_qualifiers;
    UINT32 decl_order;
};

struct pri_named_resource
{
    WCHAR *name; /* '/' separated path relative to map root */
    struct pri_candidate *candidates;
    UINT32 num_candidates;
    UINT32 cap_candidates;
};

struct pri_resource_map
{
    WCHAR *simple_name;
    WCHAR *unique_name;
    UINT32 major_ver;
    UINT32 minor_ver;
    UINT32 checksum;
    UINT32 num_scopes;
    struct pri_named_resource *items;
    UINT32 num_items;
    UINT32 cap_items;
    UINT32 *item_buckets;
    UINT32 item_bucket_cap;
};

struct pri_loaded_file
{
    WCHAR *file_path;
    WCHAR *pri_dir;
    struct pri_resource_map *maps;
    UINT32 num_maps;
    UINT32 primary_map_idx;
};

struct mrm_qual_kv
{
    WCHAR *key;
    WCHAR *value;
};

struct mrm_context_snapshot
{
    struct mrm_qual_kv *entries;
    UINT32 count;
    UINT32 cap;
};

struct mrm_eval_qualifier
{
    const WCHAR *name;
    WCHAR *value;
    boolean is_default;
    boolean is_match;
    double score;
    UINT16 priority;
};

struct mrm_eval_candidate
{
    struct pri_candidate *cand; /* borrowed during evaluation or copied */
    boolean is_match;
    boolean is_match_as_default;
    boolean is_default;
    UINT16 top_priority;
    double top_score;
    double fallback_score;
    struct mrm_eval_qualifier *quals;
    UINT32 num_quals;
};

struct mrm_package_root
{
    WCHAR *name;
    WCHAR *full_name;
    WCHAR *root_dir;
};

struct mrm_store
{
    SRWLOCK lock;
    struct pri_loaded_file **files;
    UINT32 num_files;
    UINT32 cap_files;
    struct mrm_package_root *pkg_roots;
    UINT32 num_pkg_roots;
    UINT32 cap_pkg_roots;
    WCHAR *primary_map_name;
};

extern LONG mrm_module_ref;

/* pri.c */
const WCHAR *mrm_qualifier_type_name(UINT16 type);
HRESULT pri_parse_buffer(const BYTE *buf, SIZE_T size, const WCHAR *file_path, struct pri_loaded_file **out);
HRESULT pri_load_file(const WCHAR *file_path, struct pri_loaded_file **out);
void pri_loaded_file_free(struct pri_loaded_file *file);
HRESULT pri_candidate_clone(const struct pri_candidate *src, struct pri_candidate *dst);
void pri_candidate_free_fields(struct pri_candidate *cand);

void mrm_store_init(struct mrm_store *store);
void mrm_store_destroy(struct mrm_store *store);
HRESULT mrm_store_load_file(struct mrm_store *store, const WCHAR *file_path);
HRESULT mrm_store_unload_file(struct mrm_store *store, const WCHAR *file_path);
HRESULT mrm_store_register_package_root(struct mrm_store *store, const WCHAR *name,
                                        const WCHAR *full_name, const WCHAR *root_dir);
BOOL mrm_store_find_package_root(struct mrm_store *store, const WCHAR *map_name,
                                 WCHAR *out_dir, UINT32 cap);

void mrm_context_snapshot_init(struct mrm_context_snapshot *snap);
void mrm_context_snapshot_free(struct mrm_context_snapshot *snap);
HRESULT mrm_context_snapshot_set(struct mrm_context_snapshot *snap, const WCHAR *key, const WCHAR *value);
const WCHAR *mrm_context_snapshot_get(const struct mrm_context_snapshot *snap, const WCHAR *key);
HRESULT mrm_context_snapshot_populate_defaults(struct mrm_context_snapshot *snap);

HRESULT mrm_evaluate_candidates(const struct pri_candidate *cands, UINT32 num_cands,
                                const struct mrm_context_snapshot *ctx,
                                struct mrm_eval_candidate **out_evals, UINT32 *out_count);
void mrm_eval_candidates_free(struct mrm_eval_candidate *evals, UINT32 count);

BOOL mrm_is_resource_reference_str(const WCHAR *ref);
BOOL mrm_parse_resource_uri(const WCHAR *input, WCHAR **out_pkg, WCHAR **out_map, WCHAR **out_path);
BOOL mrm_is_not_found_hr(HRESULT hr);

/* Resolve a named resource path in store (caller does NOT hold store->lock) */
HRESULT mrm_store_resolve_string(struct mrm_store *store, const WCHAR *map_name,
                                 const WCHAR *resource_path, const struct mrm_context_snapshot *ctx,
                                 WCHAR **out_str);
HRESULT mrm_store_collect_candidates(struct mrm_store *store, const WCHAR *map_name,
                                     const WCHAR *resource_path,
                                     struct pri_candidate **out_cands, UINT32 *out_count,
                                     WCHAR **out_resolved_map);
BOOL mrm_store_has_subtree(struct mrm_store *store, const WCHAR *map_name, const WCHAR *prefix);
HRESULT mrm_store_list_items(struct mrm_store *store, const WCHAR *map_name, const WCHAR *prefix,
                             WCHAR ***out_keys, WCHAR ***out_full_paths, UINT32 *out_count);
HRESULT mrm_store_list_maps(struct mrm_store *store, WCHAR ***out_maps, UINT32 *out_count);
HRESULT mrm_store_get_layout_info(struct mrm_store *store, const WCHAR *map_name,
                                  ResourceLayoutInfo *info);

/* main.c package / manifest helpers */
BOOL mrm_get_current_package_info_helper(WCHAR *pkg_root, UINT32 pkg_root_cap,
                                         WCHAR *pkg_full_name, UINT32 full_cap,
                                         WCHAR *pkg_name, UINT32 name_cap);
BOOL mrm_read_manifest_field(const WCHAR *pkg_root, INT32 scope, UINT32 property_id,
                             WCHAR *out_buf, UINT32 out_cap);
struct mrm_store *mrm_get_process_store(void);
HRESULT WINAPI ResourceManagerQueueGetMrtCachePathForPackage(SIZE_T cap, PWSTR path_buf,
                                                             PCWSTR package_full_name);

/* winrt.c factories & global qualifier state */
extern IActivationFactory *resource_loader_factory;
extern IActivationFactory *resource_manager_factory;
extern IActivationFactory *resource_context_factory;

HRESULT mrm_global_qualifiers_apply(struct mrm_context_snapshot *snap);
HRESULT mrm_create_uri(const WCHAR *uri_str, IUriRuntimeClass **out);

/* Standard IInspectable delegator macro */
#define DEFINE_IINSPECTABLE_(pfx, iface_type, impl_type, impl_from, iface_mem, expr)               \
    static inline impl_type *impl_from(iface_type *iface)                                          \
    {                                                                                              \
        return CONTAINING_RECORD(iface, impl_type, iface_mem);                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface(iface_type *iface, REFIID iid, void **out)          \
    {                                                                                              \
        impl_type *impl = impl_from(iface);                                                        \
        return IInspectable_QueryInterface((IInspectable *)(expr), iid, out);                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef(iface_type *iface)                                            \
    {                                                                                              \
        impl_type *impl = impl_from(iface);                                                        \
        return IInspectable_AddRef((IInspectable *)(expr));                                        \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release(iface_type *iface)                                           \
    {                                                                                              \
        impl_type *impl = impl_from(iface);                                                        \
        return IInspectable_Release((IInspectable *)(expr));                                       \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)           \
    {                                                                                              \
        impl_type *impl = impl_from(iface);                                                        \
        return IInspectable_GetIids((IInspectable *)(expr), iid_count, iids);                      \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)        \
    {                                                                                              \
        impl_type *impl = impl_from(iface);                                                        \
        return IInspectable_GetRuntimeClassName((IInspectable *)(expr), class_name);               \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)          \
    {                                                                                              \
        impl_type *impl = impl_from(iface);                                                        \
        return IInspectable_GetTrustLevel((IInspectable *)(expr), trust_level);                    \
    }

#define DEFINE_IINSPECTABLE(pfx, iface_type, impl_type, base_iface)                                \
    DEFINE_IINSPECTABLE_(pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface)

#endif /* __WINE_MRMCORER_PRIVATE_H */
