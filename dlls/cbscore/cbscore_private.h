/*
 * Component-Based Servicing Core Engine (CbsCore.dll) - Internal Header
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

#ifndef __WINE_CBSCORE_PRIVATE_H
#define __WINE_CBSCORE_PRIVATE_H

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <objbase.h>
#include <shlwapi.h>

#include "wine/debug.h"
#include "wine/list.h"
#include "cbsapi.h"

#define CBS_REG_BASE      L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing"
#define CBS_REG_PACKAGES  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\Packages"
#define CBS_REG_INTERFACE L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\Interface"

struct cbs_feature_def
{
    const WCHAR *name;
    const WCHAR *parent;
    const WCHAR *display_name;
    const WCHAR *description;
    CbsState default_state;
};

struct cbs_link_op
{
    struct list entry;
    WCHAR *destination;
};

struct cbs_file_op
{
    struct list entry;
    WCHAR *component_dir;
    WCHAR *arch;
    WCHAR *asm_name;
    WCHAR *asm_lang;
    WCHAR *asm_pubkey;
    WCHAR *name;
    WCHAR *source_name;
    WCHAR *dest_path;
    struct list links;
    BOOL has_gac;
    WCHAR *gac_clrarch;
    WCHAR *gac_clrversion;
    WCHAR *gac_managedver;
};

struct cbs_reg_op
{
    struct list entry;
    WCHAR *arch;
    WCHAR *key_name;
    WCHAR *value_name;
    WCHAR *value_type;
    WCHAR *value_data;
};

struct cbs_update_data
{
    struct list entry;
    WCHAR *name;
    WCHAR *display_name;
    WCHAR *description;
    WCHAR *display_file;
    WCHAR *restart;
    WCHAR *parent;
    WCHAR *parent_set;
    CbsApplicability applicability;
    CbsSelectability selectability;
    CbsInstallState current_state;
    CbsInstallState requested_state;
    UINT requested_options;
    BOOL has_pending_change;
};

struct cbs_package_data
{
    LONG ref;
    WCHAR *identity_str;
    WCHAR *name;
    WCHAR *pubkey;
    WCHAR *arch;
    WCHAR *lang;
    WCHAR *version;
    WCHAR *display_name;
    WCHAR *description;
    WCHAR *release_type;
    WCHAR *restart;
    WCHAR *permanence;
    WCHAR *company;
    WCHAR *copyright;
    WCHAR *product_name;
    WCHAR *product_version;
    WCHAR *support_info;
    WCHAR *install_name;
    WCHAR *install_location;
    WCHAR *install_client;
    WCHAR *install_user;
    WCHAR *capability_id;
    WCHAR *sandbox_dir;
    BOOL own_sandbox;
    BOOL manifest_only;
    BOOL is_foundation;
    CbsPackageType package_type;
    CbsInstallState current_state;
    CbsInstallState target_state;
    BOOL has_pending_change;
    UINT visibility;
    UINT64 install_time;
    UINT64 package_size;
    struct list updates;
    struct list file_ops;
    struct list reg_ops;
};

struct cbs_session_impl;

/* Host callbacks & global state in cbscore.c */
extern CRITICAL_SECTION cbs_global_cs;
extern IMalloc *cbs_global_malloc;
extern ICbsSession *cbs_active_offline_session;
extern LONG cbs_executing_count;

void cbs_host_lock_process(void);
void cbs_host_unlock_process(void);
void cbs_host_instance_created(void);
void cbs_host_instance_destroyed(void);
void cbs_host_require_shutdown_processing(void);

LPWSTR cbs_alloc_str(const WCHAR *src);
LPWSTR cbs_alloc_strn(const WCHAR *src, SIZE_T len);
void cbs_free_str(void *ptr);
CbsInstallState cbs_state_to_install_state(CbsState state);
CbsState cbs_install_state_to_state(CbsInstallState state);

const struct cbs_feature_def *cbs_get_builtin_features(UINT *count);
const struct cbs_feature_def *cbs_find_builtin_feature(const WCHAR *name);
WCHAR *cbs_get_foundation_identity(void);

/* identity.c */
HRESULT cbs_identity_create(ICbsIdentity **out);
HRESULT cbs_identity_create_from_string(const WCHAR *str, ICbsIdentity **out);
HRESULT cbs_enum_identity_create(ICbsIdentity **items, UINT count, IEnumCbsIdentity **out);
HRESULT cbs_enum_string_create(WCHAR **items, UINT count, IEnumString **out);

/* manifest.c */
void cbs_package_data_addref(struct cbs_package_data *data);
void cbs_package_data_free(struct cbs_package_data *data);
HRESULT cbs_load_package_from_source(CbsPackageType pkg_type, const WCHAR *source_path,
                                     const WCHAR *sandbox_path, struct cbs_package_data **out);
HRESULT cbs_load_package_from_registry(const WCHAR *identity_str, struct cbs_package_data **out);
HRESULT cbs_save_package_to_registry(const struct cbs_package_data *data, const WCHAR *client_id);
HRESULT cbs_delete_package_from_registry(const WCHAR *identity_str);
HRESULT cbs_apply_package_payload(const struct cbs_package_data *data);

/* package.c */
HRESULT cbs_package_create(struct cbs_session_impl *session, struct cbs_package_data *data,
                           IUnknown **out);
HRESULT cbs_capability_create(struct cbs_session_impl *session, const WCHAR *cap_name,
                              const WCHAR *display_name, const WCHAR *description,
                              const WCHAR *feature_name, ULONG download_size, ULONG install_size,
                              ICbsCapability **out);
HRESULT cbs_enum_capability_create(ICbsCapability **items, UINT count, IEnumCbsCapability **out);
HRESULT cbs_enum_update_create(ICbsUpdate **items, UINT count, IEnumCbsUpdate **out);

/* session.c */
HRESULT cbs_session_create(REFIID riid, void **ppv);
HRESULT cbs_class_factory_create(IClassFactory **out);
BOOL cbs_session_try_addref(ICbsSession *iface);

BOOL cbs_session_is_initialized(struct cbs_session_impl *session);
BOOL cbs_session_is_readonly(struct cbs_session_impl *session);
BOOL cbs_session_is_finalized(struct cbs_session_impl *session);
void cbs_session_lock(struct cbs_session_impl *session);
void cbs_session_unlock(struct cbs_session_impl *session);
const WCHAR *cbs_session_get_client_id(struct cbs_session_impl *session);
HRESULT cbs_session_register_package(struct cbs_session_impl *session, struct cbs_package_data *data,
                                     ICbsUIHandler *handler);
HRESULT cbs_session_register_capability_change(struct cbs_session_impl *session,
                                               const WCHAR *feature_name,
                                               CbsInstallState target_state,
                                               ICbsUIHandler *handler);
void cbs_session_addref(struct cbs_session_impl *session);
void cbs_session_release(struct cbs_session_impl *session);

#endif /* __WINE_CBSCORE_PRIVATE_H */
