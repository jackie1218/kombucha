/*
 * WinRT Windows.Security.Authentication.Web.Core - Private declarations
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

#ifndef __WINE_WEBCORE_PRIVATE_H
#define __WINE_WEBCORE_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roerrorapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_Security_Credentials
#include "windows.security.credentials.h"
#define WIDL_using_Windows_Security_Authentication_Web_Core
#include "windows.security.authentication.web.core.h"

extern LONG webcore_module_ref;

extern IActivationFactory *web_auth_core_manager_factory;
extern IActivationFactory *web_token_request_factory;
extern IActivationFactory *web_token_response_factory;
extern IActivationFactory *web_provider_error_factory;

HRESULT webcore_alloc_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids );
HRESULT webcore_dup_hstring_or_empty( HSTRING src, HSTRING *dst );

HRESULT webcore_string_map_create( IMap_HSTRING_HSTRING **out );
HRESULT webcore_vector_view_create( REFIID iid_vec, REFIID iid_iterable, REFIID iid_iterator,
                                    IUnknown **items, UINT32 count, void **out );
HRESULT webcore_async_op_create( REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out );
HRESULT webcore_async_op_create_pending( REFIID iid_op, void **out );
void webcore_async_op_complete( void *op, HRESULT hr_res, IUnknown *result );
HRESULT webcore_async_action_create( HRESULT hr_res, IAsyncAction **out );

HRESULT web_token_request_result_create( WebTokenRequestStatus status, IWebProviderError *error,
                                         IWebTokenResponse **responses, UINT32 count,
                                         IWebTokenRequestResult **out );
HRESULT web_token_response_create( HSTRING token, IWebAccount *account, IWebProviderError *error,
                                   IWebTokenResponse **out );
HRESULT webcore_web_account_create( IWebAccountProvider *provider, const WCHAR *account_id,
                                    const WCHAR *user_name, const WCHAR *display_name,
                                    const WCHAR *authority, IWebAccount **out );
HRESULT find_all_accounts_result_create( FindAllWebAccountsStatus status, IWebProviderError *error,
                                         IWebAccount **accounts, UINT32 count,
                                         IFindAllAccountsResult **out );
HRESULT web_account_monitor_create( IWebAccountMonitor **out );

struct webcore_device_code
{
    WCHAR user_code[64];
    char device_code[1024];
    WCHAR verification_uri[512];
    char client_id[128];
    char authority[128];
    BOOL is_msa;
    DWORD interval_sec;
    DWORD expires_in;
};

struct webcore_oauth_token
{
    WCHAR *access_token;
    WCHAR *refresh_token;
    WCHAR *id_token;
    WCHAR account_id[128];
    WCHAR user_name[256];
    WCHAR display_name[256];
    DWORD expires_in;
};

struct webcore_stored_account
{
    WCHAR provider_id[256];
    WCHAR authority[128];
    WCHAR account_id[128];
    WCHAR user_name[256];
    WCHAR display_name[256];
    WCHAR client_id[128];
    WCHAR *refresh_token;
    WCHAR *cached_scope;
    WCHAR *cached_token;
    ULONGLONG cached_expires_at;
};

void webcore_oauth_token_free( struct webcore_oauth_token *tok );
void webcore_stored_account_free( struct webcore_stored_account *acct );

HRESULT webcore_oauth_start_device_code( const WCHAR *provider_id, const WCHAR *authority,
                                         const WCHAR *client_id, const WCHAR *scope,
                                         struct webcore_device_code *out,
                                         WCHAR *err_buf, SIZE_T err_len );
HRESULT webcore_oauth_poll_device_code( const struct webcore_device_code *dc,
                                        struct webcore_oauth_token *tok,
                                        char *oauth_err, SIZE_T oauth_err_len,
                                        WCHAR *err_desc, SIZE_T err_desc_len );
HRESULT webcore_oauth_refresh_token( const WCHAR *authority, const WCHAR *client_id,
                                     const WCHAR *refresh_token, const WCHAR *scope,
                                     struct webcore_oauth_token *tok );

HRESULT webcore_store_save_account( const WCHAR *provider_id, const WCHAR *authority,
                                    const WCHAR *client_id, const WCHAR *scope,
                                    const struct webcore_oauth_token *tok );
BOOL webcore_store_load_account( const WCHAR *provider_id, const WCHAR *authority,
                                 const WCHAR *account_id, struct webcore_stored_account *out );
UINT32 webcore_store_list_accounts( const WCHAR *provider_id, const WCHAR *authority,
                                    struct webcore_stored_account **out_list );
void webcore_store_delete_account( const WCHAR *account_id );

#endif /* __WINE_WEBCORE_PRIVATE_H */
