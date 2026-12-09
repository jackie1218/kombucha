/*
 * Credential Vault Client Library (vaultcli.dll) - Internal definitions
 *
 * Copyright (C) 2026 Kombucha Contributors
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

#ifndef __VAULTCLI_PRIVATE_H
#define __VAULTCLI_PRIVATE_H

#include "windef.h"
#include "winbase.h"
#include "vaultcli.h"

extern const GUID VAULT_GUID_NULL;
extern const GUID VAULT_GUID_WEB;
extern const GUID VAULT_GUID_WEB_TYPE;
extern const GUID VAULT_GUID_WINDOWS;
extern const GUID VAULT_GUID_WINDOWS_TYPE;

extern const GUID VAULT_SCHEMA_WEB_PASSWORD;
extern const GUID VAULT_SCHEMA_SECURE_NOTE;
extern const GUID VAULT_SCHEMA_CRED_PICKER;
extern const GUID VAULT_SCHEMA_WINDOWS_PASSWORD;
extern const GUID VAULT_SCHEMA_WINDOWS_CERTIFICATE;
extern const GUID VAULT_SCHEMA_WINDOWS_EXTENDED;

struct vault_schema_def
{
    GUID                       schema_id;
    WCHAR                     *friendly_name;
    BOOL                       has_resource;
    VAULT_ITEM_ELEMENT_SCHEMA  resource;
    VAULT_ITEM_ELEMENT_SCHEMA  identity;
    VAULT_ITEM_ELEMENT_SCHEMA  authenticator;
    DWORD                      properties_count;
    VAULT_ITEM_ELEMENT_SCHEMA *properties;
};

struct vault_elem_val
{
    VAULT_SCHEMA_ELEMENT_ID id;
    VAULT_ELEMENT_TYPE      type;
    union
    {
        BOOLEAN boolean_val;
        SHORT   short_val;
        USHORT  ushort_val;
        LONG    int_val;
        ULONG   uint_val;
        double  double_val;
        GUID    guid_val;
        WCHAR  *str_val;
        struct
        {
            DWORD len;
            BYTE *data;
        } bytes_val;
        struct
        {
            WCHAR *name;
            DWORD  flags;
            DWORD  len;
            BYTE  *data;
        } attr_val;
        struct
        {
            DWORD len;
            BYTE *data;
        } sid_val;
    } u;
};

struct vault_item_rec
{
    GUID                   schema_id;
    WCHAR                 *friendly_name;
    BOOL                   has_resource;
    struct vault_elem_val  resource;
    struct vault_elem_val  identity;
    struct vault_elem_val  authenticator;
    BOOL                   has_package_sid;
    struct vault_elem_val  package_sid;
    FILETIME               last_modified;
    DWORD                  flags;
    DWORD                  properties_count;
    struct vault_elem_val *properties;
};

/* Helpers in store.c */
BOOL vault_is_known_vault(const GUID *guid);
BOOL vault_is_windows_vault(const GUID *guid);
BOOL vault_is_builtin_schema(const GUID *schema_id);
BOOL vault_valid_schema_elem_type(VAULT_ELEMENT_TYPE type);

void vault_schema_def_free(struct vault_schema_def *s);
void vault_elem_val_free(struct vault_elem_val *e);
void vault_item_rec_free(struct vault_item_rec *rec);

BOOL vault_elem_from_api(const VAULT_ITEM_ELEMENT *src, VAULT_SCHEMA_ELEMENT_ID canonical_id,
                         struct vault_elem_val *dst);
BOOL vault_elem_copy(const struct vault_elem_val *src, struct vault_elem_val *dst);
BOOL vault_elem_equals(const struct vault_elem_val *a, const struct vault_elem_val *b,
                       BOOL case_sensitive);

DWORD vault_store_get_path(const GUID *vault_guid, WCHAR **path_out);

DWORD vault_store_find_schema(const GUID *vault_guid, const GUID *schema_id,
                              struct vault_schema_def *out);
DWORD vault_store_create_schema(const GUID *vault_guid, BOOL is_system,
                                const struct vault_schema_def *def);
DWORD vault_store_delete_schema(const GUID *vault_guid, BOOL is_system,
                                const GUID *schema_id);
DWORD vault_store_enum_schemas(const GUID *vault_guid, BOOL is_system,
                               struct vault_schema_def **out_arr, DWORD *out_count);

DWORD vault_store_put_item(const GUID *vault_guid, const struct vault_schema_def *schema,
                           const struct vault_item_rec *rec);
DWORD vault_store_get_item(const GUID *vault_guid, const struct vault_schema_def *schema,
                           const struct vault_elem_val *resource,
                           const struct vault_elem_val *identity,
                           const struct vault_elem_val *package_sid,
                           struct vault_item_rec *out);
DWORD vault_store_remove_item(const GUID *vault_guid, const struct vault_schema_def *schema,
                              const struct vault_elem_val *resource,
                              const struct vault_elem_val *identity,
                              const struct vault_elem_val *package_sid);
DWORD vault_store_enum_items(const GUID *vault_guid, struct vault_item_rec **out_arr,
                             DWORD *out_count);

#endif /* __VAULTCLI_PRIVATE_H */
