/* WinRT Windows.UI.ApplicationSettings Command Classes
 *
 * Copyright (C) 2026 Wine contributors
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(accounts);

/* ============================================================================
 * WebAccountCommand
 * ============================================================================ */

struct web_account_cmd
{
    IWebAccountCommand IWebAccountCommand_iface;
    LONG ref;
    IWebAccount *account;
    IWebAccountCommandInvokedHandler *invoked;
    SupportedWebAccountActions actions;
};

static inline struct web_account_cmd *impl_from_IWebAccountCommand( IWebAccountCommand *iface )
{
    return CONTAINING_RECORD( iface, struct web_account_cmd, IWebAccountCommand_iface );
}

static HRESULT WINAPI wac_QueryInterface( IWebAccountCommand *iface, REFIID iid, void **out )
{
    struct web_account_cmd *impl = impl_from_IWebAccountCommand( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IWebAccountCommand ))
    {
        *out = &impl->IWebAccountCommand_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI wac_AddRef( IWebAccountCommand *iface )
{
    return InterlockedIncrement( &impl_from_IWebAccountCommand( iface )->ref );
}

static ULONG WINAPI wac_Release( IWebAccountCommand *iface )
{
    struct web_account_cmd *impl = impl_from_IWebAccountCommand( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->account) IWebAccount_Release( impl->account );
        if (impl->invoked) IWebAccountCommandInvokedHandler_Release( impl->invoked );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI wac_GetIids( IWebAccountCommand *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IWebAccountCommand;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI wac_GetRuntimeClassName( IWebAccountCommand *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountCommand ), name );
}

static HRESULT WINAPI wac_GetTrustLevel( IWebAccountCommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wac_get_WebAccount( IWebAccountCommand *iface, IWebAccount **value )
{
    struct web_account_cmd *impl = impl_from_IWebAccountCommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->account;
    if (*value) IWebAccount_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wac_get_Invoked( IWebAccountCommand *iface, IWebAccountCommandInvokedHandler **value )
{
    struct web_account_cmd *impl = impl_from_IWebAccountCommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->invoked;
    if (*value) IWebAccountCommandInvokedHandler_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wac_get_Actions( IWebAccountCommand *iface, SupportedWebAccountActions *value )
{
    struct web_account_cmd *impl = impl_from_IWebAccountCommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->actions;
    return S_OK;
}

static const struct IWebAccountCommandVtbl wac_vtbl =
{
    wac_QueryInterface, wac_AddRef, wac_Release,
    wac_GetIids, wac_GetRuntimeClassName, wac_GetTrustLevel,
    wac_get_WebAccount, wac_get_Invoked, wac_get_Actions,
};

struct wac_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebAccountCommandFactory IWebAccountCommandFactory_iface;
    LONG ref;
};

static inline struct wac_factory *impl_from_wac_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct wac_factory, IActivationFactory_iface );
}

static HRESULT WINAPI wacf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct wac_factory *impl = impl_from_wac_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAccountCommandFactory ))
    {
        *out = &impl->IWebAccountCommandFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI wacf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_wac_factory( iface )->ref ); }
static ULONG WINAPI wacf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_wac_factory( iface )->ref ); }

static HRESULT WINAPI wacf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IWebAccountCommandFactory;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI wacf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountCommand ), name );
}

static HRESULT WINAPI wacf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wacf_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl wacf_vtbl =
{
    wacf_QueryInterface, wacf_AddRef, wacf_Release,
    wacf_GetIids, wacf_GetRuntimeClassName, wacf_GetTrustLevel,
    wacf_ActivateInstance,
};

DEFINE_IINSPECTABLE( wacf_create, IWebAccountCommandFactory, struct wac_factory, IActivationFactory_iface )

static HRESULT WINAPI wacf_create_CreateWebAccountCommand( IWebAccountCommandFactory *iface,
    IWebAccount *web_account, IWebAccountCommandInvokedHandler *invoked,
    SupportedWebAccountActions actions, IWebAccountCommand **instance )
{
    struct web_account_cmd *impl;
    TRACE( "web_account %p, invoked %p, actions %#x, instance %p.\n", web_account, invoked, actions, instance );
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebAccountCommand_iface.lpVtbl = &wac_vtbl;
    impl->ref = 1;
    impl->account = web_account;
    if (web_account) IWebAccount_AddRef( web_account );
    impl->invoked = invoked;
    if (invoked) IWebAccountCommandInvokedHandler_AddRef( invoked );
    impl->actions = actions;
    *instance = &impl->IWebAccountCommand_iface;
    return S_OK;
}

static const struct IWebAccountCommandFactoryVtbl wacf_create_vtbl =
{
    wacf_create_QueryInterface, wacf_create_AddRef, wacf_create_Release,
    wacf_create_GetIids, wacf_create_GetRuntimeClassName, wacf_create_GetTrustLevel,
    wacf_create_CreateWebAccountCommand,
};

static struct wac_factory wac_factory_impl = { {&wacf_vtbl}, {&wacf_create_vtbl}, 1 };

/* ============================================================================
 * WebAccountProviderCommand
 * ============================================================================ */

struct web_account_provider_cmd
{
    IWebAccountProviderCommand IWebAccountProviderCommand_iface;
    LONG ref;
    IWebAccountProvider *provider;
    IWebAccountProviderCommandInvokedHandler *invoked;
};

static inline struct web_account_provider_cmd *impl_from_IWebAccountProviderCommand( IWebAccountProviderCommand *iface )
{
    return CONTAINING_RECORD( iface, struct web_account_provider_cmd, IWebAccountProviderCommand_iface );
}

static HRESULT WINAPI wapc_QueryInterface( IWebAccountProviderCommand *iface, REFIID iid, void **out )
{
    struct web_account_provider_cmd *impl = impl_from_IWebAccountProviderCommand( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IWebAccountProviderCommand ))
    {
        *out = &impl->IWebAccountProviderCommand_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI wapc_AddRef( IWebAccountProviderCommand *iface )
{
    return InterlockedIncrement( &impl_from_IWebAccountProviderCommand( iface )->ref );
}

static ULONG WINAPI wapc_Release( IWebAccountProviderCommand *iface )
{
    struct web_account_provider_cmd *impl = impl_from_IWebAccountProviderCommand( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->provider) IWebAccountProvider_Release( impl->provider );
        if (impl->invoked) IWebAccountProviderCommandInvokedHandler_Release( impl->invoked );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI wapc_GetIids( IWebAccountProviderCommand *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IWebAccountProviderCommand;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI wapc_GetRuntimeClassName( IWebAccountProviderCommand *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountProviderCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountProviderCommand ), name );
}

static HRESULT WINAPI wapc_GetTrustLevel( IWebAccountProviderCommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wapc_get_WebAccountProvider( IWebAccountProviderCommand *iface, IWebAccountProvider **value )
{
    struct web_account_provider_cmd *impl = impl_from_IWebAccountProviderCommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->provider;
    if (*value) IWebAccountProvider_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wapc_get_Invoked( IWebAccountProviderCommand *iface, IWebAccountProviderCommandInvokedHandler **value )
{
    struct web_account_provider_cmd *impl = impl_from_IWebAccountProviderCommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->invoked;
    if (*value) IWebAccountProviderCommandInvokedHandler_AddRef( *value );
    return S_OK;
}

static const struct IWebAccountProviderCommandVtbl wapc_vtbl =
{
    wapc_QueryInterface, wapc_AddRef, wapc_Release,
    wapc_GetIids, wapc_GetRuntimeClassName, wapc_GetTrustLevel,
    wapc_get_WebAccountProvider, wapc_get_Invoked,
};

struct wapc_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebAccountProviderCommandFactory IWebAccountProviderCommandFactory_iface;
    LONG ref;
};

static inline struct wapc_factory *impl_from_wapc_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct wapc_factory, IActivationFactory_iface );
}

static HRESULT WINAPI wapcf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct wapc_factory *impl = impl_from_wapc_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAccountProviderCommandFactory ))
    {
        *out = &impl->IWebAccountProviderCommandFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI wapcf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_wapc_factory( iface )->ref ); }
static ULONG WINAPI wapcf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_wapc_factory( iface )->ref ); }

static HRESULT WINAPI wapcf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IWebAccountProviderCommandFactory;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI wapcf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountProviderCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountProviderCommand ), name );
}

static HRESULT WINAPI wapcf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wapcf_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl wapcf_vtbl =
{
    wapcf_QueryInterface, wapcf_AddRef, wapcf_Release,
    wapcf_GetIids, wapcf_GetRuntimeClassName, wapcf_GetTrustLevel,
    wapcf_ActivateInstance,
};

DEFINE_IINSPECTABLE( wapcf_create, IWebAccountProviderCommandFactory, struct wapc_factory, IActivationFactory_iface )

static HRESULT WINAPI wapcf_create_CreateWebAccountProviderCommand( IWebAccountProviderCommandFactory *iface,
    IWebAccountProvider *provider, IWebAccountProviderCommandInvokedHandler *invoked,
    IWebAccountProviderCommand **instance )
{
    struct web_account_provider_cmd *impl;
    TRACE( "provider %p, invoked %p, instance %p.\n", provider, invoked, instance );
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebAccountProviderCommand_iface.lpVtbl = &wapc_vtbl;
    impl->ref = 1;
    impl->provider = provider;
    if (provider) IWebAccountProvider_AddRef( provider );
    impl->invoked = invoked;
    if (invoked) IWebAccountProviderCommandInvokedHandler_AddRef( invoked );
    *instance = &impl->IWebAccountProviderCommand_iface;
    return S_OK;
}

static const struct IWebAccountProviderCommandFactoryVtbl wapcf_create_vtbl =
{
    wapcf_create_QueryInterface, wapcf_create_AddRef, wapcf_create_Release,
    wapcf_create_GetIids, wapcf_create_GetRuntimeClassName, wapcf_create_GetTrustLevel,
    wapcf_create_CreateWebAccountProviderCommand,
};

static struct wapc_factory wapc_factory_impl = { {&wapcf_vtbl}, {&wapcf_create_vtbl}, 1 };

/* ============================================================================
 * CredentialCommand
 * ============================================================================ */

struct cred_cmd
{
    ICredentialCommand ICredentialCommand_iface;
    LONG ref;
    IPasswordCredential *cred;
    ICredentialCommandCredentialDeletedHandler *deleted;
};

static inline struct cred_cmd *impl_from_ICredentialCommand( ICredentialCommand *iface )
{
    return CONTAINING_RECORD( iface, struct cred_cmd, ICredentialCommand_iface );
}

static HRESULT WINAPI credc_QueryInterface( ICredentialCommand *iface, REFIID iid, void **out )
{
    struct cred_cmd *impl = impl_from_ICredentialCommand( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ICredentialCommand ))
    {
        *out = &impl->ICredentialCommand_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI credc_AddRef( ICredentialCommand *iface ) { return InterlockedIncrement( &impl_from_ICredentialCommand( iface )->ref ); }

static ULONG WINAPI credc_Release( ICredentialCommand *iface )
{
    struct cred_cmd *impl = impl_from_ICredentialCommand( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->cred) IPasswordCredential_Release( impl->cred );
        if (impl->deleted) ICredentialCommandCredentialDeletedHandler_Release( impl->deleted );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI credc_GetIids( ICredentialCommand *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ICredentialCommand;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI credc_GetRuntimeClassName( ICredentialCommand *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_CredentialCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_CredentialCommand ), name );
}

static HRESULT WINAPI credc_GetTrustLevel( ICredentialCommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI credc_get_PasswordCredential( ICredentialCommand *iface, IPasswordCredential **value )
{
    struct cred_cmd *impl = impl_from_ICredentialCommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->cred;
    if (*value) IPasswordCredential_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI credc_get_CredentialDeleted( ICredentialCommand *iface, ICredentialCommandCredentialDeletedHandler **value )
{
    struct cred_cmd *impl = impl_from_ICredentialCommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->deleted;
    if (*value) ICredentialCommandCredentialDeletedHandler_AddRef( *value );
    return S_OK;
}

static const struct ICredentialCommandVtbl credc_vtbl =
{
    credc_QueryInterface, credc_AddRef, credc_Release,
    credc_GetIids, credc_GetRuntimeClassName, credc_GetTrustLevel,
    credc_get_PasswordCredential, credc_get_CredentialDeleted,
};

struct credc_factory
{
    IActivationFactory IActivationFactory_iface;
    ICredentialCommandFactory ICredentialCommandFactory_iface;
    LONG ref;
};

static inline struct credc_factory *impl_from_credc_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct credc_factory, IActivationFactory_iface );
}

static HRESULT WINAPI credcf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct credc_factory *impl = impl_from_credc_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICredentialCommandFactory ))
    {
        *out = &impl->ICredentialCommandFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI credcf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_credc_factory( iface )->ref ); }
static ULONG WINAPI credcf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_credc_factory( iface )->ref ); }

static HRESULT WINAPI credcf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_ICredentialCommandFactory;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI credcf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_CredentialCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_CredentialCommand ), name );
}

static HRESULT WINAPI credcf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI credcf_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl credcf_vtbl =
{
    credcf_QueryInterface, credcf_AddRef, credcf_Release,
    credcf_GetIids, credcf_GetRuntimeClassName, credcf_GetTrustLevel,
    credcf_ActivateInstance,
};

DEFINE_IINSPECTABLE( credcf_create, ICredentialCommandFactory, struct credc_factory, IActivationFactory_iface )

static HRESULT WINAPI credcf_create_CreateCredentialCommandWithHandler( ICredentialCommandFactory *iface,
    IPasswordCredential *cred, ICredentialCommandCredentialDeletedHandler *deleted, ICredentialCommand **instance )
{
    struct cred_cmd *impl;
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ICredentialCommand_iface.lpVtbl = &credc_vtbl;
    impl->ref = 1;
    impl->cred = cred;
    if (cred) IPasswordCredential_AddRef( cred );
    impl->deleted = deleted;
    if (deleted) ICredentialCommandCredentialDeletedHandler_AddRef( deleted );
    *instance = &impl->ICredentialCommand_iface;
    return S_OK;
}

static HRESULT WINAPI credcf_create_CreateCredentialCommand( ICredentialCommandFactory *iface,
    IPasswordCredential *cred, ICredentialCommand **instance )
{
    return credcf_create_CreateCredentialCommandWithHandler( iface, cred, NULL, instance );
}

static const struct ICredentialCommandFactoryVtbl credcf_create_vtbl =
{
    credcf_create_QueryInterface, credcf_create_AddRef, credcf_create_Release,
    credcf_create_GetIids, credcf_create_GetRuntimeClassName, credcf_create_GetTrustLevel,
    credcf_create_CreateCredentialCommand,
    credcf_create_CreateCredentialCommandWithHandler,
};

static struct credc_factory credc_factory_impl = { {&credcf_vtbl}, {&credcf_create_vtbl}, 1 };

/* ============================================================================
 * SettingsCommand (default interface Windows.UI.Popups.IUICommand)
 * ============================================================================ */

struct settings_cmd
{
    IUICommand IUICommand_iface;
    LONG ref;
    HSTRING label;
    IUICommandInvokedHandler *invoked;
    IInspectable *id;
};

static inline struct settings_cmd *impl_from_IUICommand( IUICommand *iface )
{
    return CONTAINING_RECORD( iface, struct settings_cmd, IUICommand_iface );
}

static HRESULT WINAPI setc_QueryInterface( IUICommand *iface, REFIID iid, void **out )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IUICommand ))
    {
        *out = &impl->IUICommand_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI setc_AddRef( IUICommand *iface ) { return InterlockedIncrement( &impl_from_IUICommand( iface )->ref ); }

static ULONG WINAPI setc_Release( IUICommand *iface )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->label );
        if (impl->invoked) IUICommandInvokedHandler_Release( impl->invoked );
        if (impl->id) IInspectable_Release( impl->id );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI setc_GetIids( IUICommand *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IUICommand;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI setc_GetRuntimeClassName( IUICommand *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_SettingsCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_SettingsCommand ), name );
}

static HRESULT WINAPI setc_GetTrustLevel( IUICommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI setc_get_Label( IUICommand *iface, HSTRING *value )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString( impl->label, value );
}

static HRESULT WINAPI setc_put_Label( IUICommand *iface, HSTRING value )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    HSTRING dup = NULL;
    HRESULT hr = WindowsDuplicateString( value, &dup );
    if (FAILED(hr)) return hr;
    WindowsDeleteString( impl->label );
    impl->label = dup;
    return S_OK;
}

static HRESULT WINAPI setc_get_Invoked( IUICommand *iface, IUICommandInvokedHandler **value )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->invoked;
    if (*value) IUICommandInvokedHandler_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI setc_put_Invoked( IUICommand *iface, IUICommandInvokedHandler *value )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    if (value) IUICommandInvokedHandler_AddRef( value );
    if (impl->invoked) IUICommandInvokedHandler_Release( impl->invoked );
    impl->invoked = value;
    return S_OK;
}

static HRESULT WINAPI setc_get_Id( IUICommand *iface, IInspectable **value )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->id;
    if (*value) IInspectable_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI setc_put_Id( IUICommand *iface, IInspectable *value )
{
    struct settings_cmd *impl = impl_from_IUICommand( iface );
    if (value) IInspectable_AddRef( value );
    if (impl->id) IInspectable_Release( impl->id );
    impl->id = value;
    return S_OK;
}

static const struct IUICommandVtbl setc_vtbl =
{
    setc_QueryInterface, setc_AddRef, setc_Release,
    setc_GetIids, setc_GetRuntimeClassName, setc_GetTrustLevel,
    setc_get_Label, setc_put_Label, setc_get_Invoked, setc_put_Invoked, setc_get_Id, setc_put_Id,
};

static HRESULT settings_cmd_create( IInspectable *id, HSTRING label, IUICommandInvokedHandler *handler, IUICommand **out )
{
    struct settings_cmd *impl;
    HRESULT hr;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IUICommand_iface.lpVtbl = &setc_vtbl;
    impl->ref = 1;
    if (label && FAILED(hr = WindowsDuplicateString( label, &impl->label )))
    {
        free( impl );
        return hr;
    }
    impl->id = id;
    if (id) IInspectable_AddRef( id );
    impl->invoked = handler;
    if (handler) IUICommandInvokedHandler_AddRef( handler );
    *out = &impl->IUICommand_iface;
    return S_OK;
}

struct setc_factory
{
    IActivationFactory IActivationFactory_iface;
    ISettingsCommandFactory ISettingsCommandFactory_iface;
    ISettingsCommandStatics ISettingsCommandStatics_iface;
    LONG ref;
};

static inline struct setc_factory *impl_from_setc_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct setc_factory, IActivationFactory_iface );
}

static HRESULT WINAPI setcf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct setc_factory *impl = impl_from_setc_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISettingsCommandFactory ))
    {
        *out = &impl->ISettingsCommandFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISettingsCommandStatics ))
    {
        *out = &impl->ISettingsCommandStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI setcf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_setc_factory( iface )->ref ); }
static ULONG WINAPI setcf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_setc_factory( iface )->ref ); }

static HRESULT WINAPI setcf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_ISettingsCommandFactory;
    arr[2] = IID_ISettingsCommandStatics;
    *count = 3;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI setcf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_SettingsCommand,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_SettingsCommand ), name );
}

static HRESULT WINAPI setcf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI setcf_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl setcf_vtbl =
{
    setcf_QueryInterface, setcf_AddRef, setcf_Release,
    setcf_GetIids, setcf_GetRuntimeClassName, setcf_GetTrustLevel,
    setcf_ActivateInstance,
};

DEFINE_IINSPECTABLE( setcf_create, ISettingsCommandFactory, struct setc_factory, IActivationFactory_iface )

static HRESULT WINAPI setcf_create_CreateSettingsCommand( ISettingsCommandFactory *iface,
    IInspectable *settings_command_id, HSTRING label, IUICommandInvokedHandler *handler, IUICommand **instance )
{
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    return settings_cmd_create( settings_command_id, label, handler, instance );
}

static const struct ISettingsCommandFactoryVtbl setcf_create_vtbl =
{
    setcf_create_QueryInterface, setcf_create_AddRef, setcf_create_Release,
    setcf_create_GetIids, setcf_create_GetRuntimeClassName, setcf_create_GetTrustLevel,
    setcf_create_CreateSettingsCommand,
};

DEFINE_IINSPECTABLE( setcf_statics, ISettingsCommandStatics, struct setc_factory, IActivationFactory_iface )

static HRESULT WINAPI setcf_statics_get_AccountsCommand( ISettingsCommandStatics *iface, IUICommand **value )
{
    HSTRING label = NULL;
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    hr = WindowsCreateString( L"Accounts", 8, &label );
    if (FAILED(hr)) return hr;
    hr = settings_cmd_create( NULL, label, NULL, value );
    WindowsDeleteString( label );
    return hr;
}

static const struct ISettingsCommandStaticsVtbl setcf_statics_vtbl =
{
    setcf_statics_QueryInterface, setcf_statics_AddRef, setcf_statics_Release,
    setcf_statics_GetIids, setcf_statics_GetRuntimeClassName, setcf_statics_GetTrustLevel,
    setcf_statics_get_AccountsCommand,
};

static struct setc_factory setc_factory_impl = { {&setcf_vtbl}, {&setcf_create_vtbl}, {&setcf_statics_vtbl}, 1 };

/* ============================================================================
 * SettingsPane (Win8/8.1 Windows.UI.ApplicationSettings.SettingsPane)
 * ============================================================================ */

struct settings_pane
{
    ISettingsPane ISettingsPane_iface;
    LONG ref;
    LONG64 next_token;
};

static inline struct settings_pane *sp_from_ISettingsPane( ISettingsPane *iface )
{
    return CONTAINING_RECORD( iface, struct settings_pane, ISettingsPane_iface );
}

static HRESULT WINAPI sp_QueryInterface( ISettingsPane *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ISettingsPane ))
    {
        *out = iface;
        ISettingsPane_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sp_AddRef( ISettingsPane *iface )
{
    struct settings_pane *impl = sp_from_ISettingsPane( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sp_Release( ISettingsPane *iface )
{
    struct settings_pane *impl = sp_from_ISettingsPane( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI sp_GetIids( ISettingsPane *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ISettingsPane;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI sp_GetRuntimeClassName( ISettingsPane *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_SettingsPane,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_SettingsPane ), name );
}

static HRESULT WINAPI sp_GetTrustLevel( ISettingsPane *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sp_add_CommandsRequested( ISettingsPane *iface,
        ITypedEventHandler_SettingsPane_SettingsPaneCommandsRequestedEventArgs *handler,
        EventRegistrationToken *cookie )
{
    struct settings_pane *impl = sp_from_ISettingsPane( iface );
    if (!handler || !cookie) return E_POINTER;
    cookie->value = InterlockedIncrement64( &impl->next_token );
    return S_OK;
}

static HRESULT WINAPI sp_remove_CommandsRequested( ISettingsPane *iface, EventRegistrationToken cookie )
{
    return S_OK;
}

static const struct ISettingsPaneVtbl sp_vtbl =
{
    sp_QueryInterface, sp_AddRef, sp_Release,
    sp_GetIids, sp_GetRuntimeClassName, sp_GetTrustLevel,
    sp_add_CommandsRequested,
    sp_remove_CommandsRequested,
};

struct sp_factory
{
    IActivationFactory IActivationFactory_iface;
    ISettingsPaneStatics ISettingsPaneStatics_iface;
    LONG ref;
};

static inline struct sp_factory *spf_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sp_factory, IActivationFactory_iface );
}

static HRESULT WINAPI spf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sp_factory *impl = spf_from_IActivationFactory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ac ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ) || IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISettingsPaneStatics ))
    {
        *out = &impl->ISettingsPaneStatics_iface;
        ISettingsPaneStatics_AddRef( &impl->ISettingsPaneStatics_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI spf_AddRef( IActivationFactory *iface )
{
    struct sp_factory *impl = spf_from_IActivationFactory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI spf_Release( IActivationFactory *iface )
{
    struct sp_factory *impl = spf_from_IActivationFactory( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI spf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_ISettingsPaneStatics;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI spf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_SettingsPane,
                                wcslen( RuntimeClass_Windows_UI_ApplicationSettings_SettingsPane ), name );
}

static HRESULT WINAPI spf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI spf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (!instance) return E_POINTER;
    *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl spf_vtbl =
{
    spf_QueryInterface, spf_AddRef, spf_Release,
    spf_GetIids, spf_GetRuntimeClassName, spf_GetTrustLevel,
    spf_ActivateInstance,
};

DEFINE_IINSPECTABLE( spf_statics, ISettingsPaneStatics, struct sp_factory, IActivationFactory_iface )

static HRESULT WINAPI spf_statics_GetForCurrentView( ISettingsPaneStatics *iface, ISettingsPane **current )
{
    struct settings_pane *sp;
    if (!current) return E_POINTER;
    *current = NULL;
    if (!(sp = calloc( 1, sizeof(*sp) ))) return E_OUTOFMEMORY;
    sp->ISettingsPane_iface.lpVtbl = &sp_vtbl;
    sp->ref = 1;
    sp->next_token = 1;
    *current = &sp->ISettingsPane_iface;
    return S_OK;
}

static HRESULT WINAPI spf_statics_Show( ISettingsPaneStatics *iface )
{
    return S_OK;
}

static HRESULT WINAPI spf_statics_get_Edge( ISettingsPaneStatics *iface, SettingsEdgeLocation *value )
{
    if (!value) return E_POINTER;
    *value = SettingsEdgeLocation_Right;
    return S_OK;
}

static const struct ISettingsPaneStaticsVtbl spf_statics_vtbl =
{
    spf_statics_QueryInterface, spf_statics_AddRef, spf_statics_Release,
    spf_statics_GetIids, spf_statics_GetRuntimeClassName, spf_statics_GetTrustLevel,
    spf_statics_GetForCurrentView,
    spf_statics_Show,
    spf_statics_get_Edge,
};

static struct sp_factory sp_factory_impl = { {&spf_vtbl}, {&spf_statics_vtbl}, 1 };

IActivationFactory *web_account_command_factory = &wac_factory_impl.IActivationFactory_iface;
IActivationFactory *web_account_provider_command_factory = &wapc_factory_impl.IActivationFactory_iface;
IActivationFactory *credential_command_factory = &credc_factory_impl.IActivationFactory_iface;
IActivationFactory *settings_command_factory = &setc_factory_impl.IActivationFactory_iface;
IActivationFactory *settings_pane_factory = &sp_factory_impl.IActivationFactory_iface;
