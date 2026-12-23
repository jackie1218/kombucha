/* WinRT InputHost.dll Implementation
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

#include <stdarg.h>
#include <stdlib.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "wine/list.h"
#include "wine/debug.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI_WindowManagement
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_Input_Preview
#include "windows.foundation.h"
#include "windows.system.h"
#include "windows.ui.windowmanagement.h"
#include "windows.ui.input.h"

WINE_DEFAULT_DEBUG_CHANNEL(inputhost);

static const GUID IID_IReferenceTracker_ih =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }
#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

/* ============================================================================
 * Generic handler list entry
 * ============================================================================ */

struct handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    IUnknown *handler;
};

static HRESULT handler_list_add( CRITICAL_SECTION *cs, struct list *head, INT64 *next_token,
                                 IUnknown *handler, EventRegistrationToken *token )
{
    struct handler_entry *e;
    if (!handler || !token) return E_INVALIDARG;
    if (!(e = calloc( 1, sizeof(*e) ))) return E_OUTOFMEMORY;
    EnterCriticalSection( cs );
    e->token.value = ++(*next_token);
    e->handler = handler;
    IUnknown_AddRef( handler );
    list_add_tail( head, &e->entry );
    *token = e->token;
    LeaveCriticalSection( cs );
    return S_OK;
}

static void handler_list_remove( CRITICAL_SECTION *cs, struct list *head, EventRegistrationToken token )
{
    struct handler_entry *e, *next;
    EnterCriticalSection( cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, head, struct handler_entry, entry )
    {
        if (e->token.value == token.value)
        {
            list_remove( &e->entry );
            if (e->handler) IUnknown_Release( e->handler );
            free( e );
            break;
        }
    }
    LeaveCriticalSection( cs );
}

static void handler_list_clear( CRITICAL_SECTION *cs, struct list *head )
{
    struct handler_entry *e, *next;
    EnterCriticalSection( cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, head, struct handler_entry, entry )
    {
        list_remove( &e->entry );
        if (e->handler) IUnknown_Release( e->handler );
        free( e );
    }
    LeaveCriticalSection( cs );
}

/* ============================================================================
 * InputActivationListener (extends AttachableInputObject : IClosable)
 * ============================================================================ */

struct activation_listener
{
    IInputActivationListener IInputActivationListener_iface;
    IAttachableInputObject IAttachableInputObject_iface;
    IClosable IClosable_iface;
    LONG ref;
    BOOL closed;
    IAppWindow *app_window;
    CRITICAL_SECTION cs;
    struct list handlers;
    INT64 next_token;
};

static inline struct activation_listener *impl_from_IInputActivationListener( IInputActivationListener *iface )
{
    return CONTAINING_RECORD( iface, struct activation_listener, IInputActivationListener_iface );
}

static HRESULT WINAPI listener_QueryInterface( IInputActivationListener *iface, REFIID iid, void **out )
{
    struct activation_listener *impl = impl_from_IInputActivationListener( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_ih )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IInputActivationListener ))
    {
        *out = &impl->IInputActivationListener_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAttachableInputObject ))
    {
        *out = &impl->IAttachableInputObject_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI listener_AddRef( IInputActivationListener *iface )
{
    return InterlockedIncrement( &impl_from_IInputActivationListener( iface )->ref );
}

static ULONG WINAPI listener_Release( IInputActivationListener *iface )
{
    struct activation_listener *impl = impl_from_IInputActivationListener( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        handler_list_clear( &impl->cs, &impl->handlers );
        if (impl->app_window) IAppWindow_Release( impl->app_window );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI listener_GetIids( IInputActivationListener *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IInputActivationListener;
    arr[1] = IID_IAttachableInputObject;
    arr[2] = IID_IClosable;
    *count = 3;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI listener_GetRuntimeClassName( IInputActivationListener *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Input_InputActivationListener,
                                wcslen( RuntimeClass_Windows_UI_Input_InputActivationListener ),
                                name );
}

static HRESULT WINAPI listener_GetTrustLevel( IInputActivationListener *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI listener_get_State( IInputActivationListener *iface, InputActivationState *value )
{
    struct activation_listener *impl = impl_from_IInputActivationListener( iface );

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_INVALIDARG;
    if (impl->closed)
    {
        *value = InputActivationState_Deactivated;
        return S_OK;
    }
    *value = InputActivationState_ActivatedInForeground;
    return S_OK;
}

static HRESULT WINAPI listener_add_InputActivationChanged( IInputActivationListener *iface,
    ITypedEventHandler_InputActivationListener_InputActivationListenerActivationChangedEventArgs *handler,
    EventRegistrationToken *token )
{
    struct activation_listener *impl = impl_from_IInputActivationListener( iface );
    TRACE( "iface %p, handler %p, token %p.\n", iface, handler, token );
    if (impl->closed) return RO_E_CLOSED;
    return handler_list_add( &impl->cs, &impl->handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI listener_remove_InputActivationChanged( IInputActivationListener *iface,
    EventRegistrationToken token )
{
    struct activation_listener *impl = impl_from_IInputActivationListener( iface );
    TRACE( "iface %p, token %I64d.\n", iface, token.value );
    handler_list_remove( &impl->cs, &impl->handlers, token );
    return S_OK;
}

static const struct IInputActivationListenerVtbl listener_vtbl =
{
    listener_QueryInterface,
    listener_AddRef,
    listener_Release,
    listener_GetIids,
    listener_GetRuntimeClassName,
    listener_GetTrustLevel,
    listener_get_State,
    listener_add_InputActivationChanged,
    listener_remove_InputActivationChanged,
};

DEFINE_IINSPECTABLE( listener_attachable, IAttachableInputObject, struct activation_listener, IInputActivationListener_iface )

static const struct IAttachableInputObjectVtbl listener_attachable_vtbl =
{
    listener_attachable_QueryInterface,
    listener_attachable_AddRef,
    listener_attachable_Release,
    listener_attachable_GetIids,
    listener_attachable_GetRuntimeClassName,
    listener_attachable_GetTrustLevel,
};

DEFINE_IINSPECTABLE( listener_closable, IClosable, struct activation_listener, IInputActivationListener_iface )

static HRESULT WINAPI listener_closable_Close( IClosable *iface )
{
    struct activation_listener *impl = impl_from_IClosable( iface );
    TRACE( "iface %p.\n", iface );
    impl->closed = TRUE;
    handler_list_clear( &impl->cs, &impl->handlers );
    return S_OK;
}

static const struct IClosableVtbl listener_closable_vtbl =
{
    listener_closable_QueryInterface,
    listener_closable_AddRef,
    listener_closable_Release,
    listener_closable_GetIids,
    listener_closable_GetRuntimeClassName,
    listener_closable_GetTrustLevel,
    listener_closable_Close,
};

static HRESULT activation_listener_create( IAppWindow *window, IInputActivationListener **out )
{
    struct activation_listener *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IInputActivationListener_iface.lpVtbl = &listener_vtbl;
    impl->IAttachableInputObject_iface.lpVtbl = &listener_attachable_vtbl;
    impl->IClosable_iface.lpVtbl = &listener_closable_vtbl;
    impl->ref = 1;
    impl->app_window = window;
    if (window) IAppWindow_AddRef( window );
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->handlers );
    *out = &impl->IInputActivationListener_iface;
    return S_OK;
}

/* ============================================================================
 * SystemButtonEventController (extends AttachableInputObject : IClosable)
 * ============================================================================ */

struct sys_button_controller
{
    ISystemButtonEventController ISystemButtonEventController_iface;
    IAttachableInputObject IAttachableInputObject_iface;
    IClosable IClosable_iface;
    LONG ref;
    BOOL closed;
    IDispatcherQueue *queue;
    CRITICAL_SECTION cs;
    struct list pressed_handlers;
    struct list released_handlers;
    struct list lock_handlers;
    struct list indicator_handlers;
    INT64 next_token;
};

static inline struct sys_button_controller *impl_from_ISystemButtonEventController( ISystemButtonEventController *iface )
{
    return CONTAINING_RECORD( iface, struct sys_button_controller, ISystemButtonEventController_iface );
}

static HRESULT WINAPI sysbtn_QueryInterface( ISystemButtonEventController *iface, REFIID iid, void **out )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_ih )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ISystemButtonEventController ))
    {
        *out = &impl->ISystemButtonEventController_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAttachableInputObject ))
    {
        *out = &impl->IAttachableInputObject_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI sysbtn_AddRef( ISystemButtonEventController *iface )
{
    return InterlockedIncrement( &impl_from_ISystemButtonEventController( iface )->ref );
}

static ULONG WINAPI sysbtn_Release( ISystemButtonEventController *iface )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        handler_list_clear( &impl->cs, &impl->pressed_handlers );
        handler_list_clear( &impl->cs, &impl->released_handlers );
        handler_list_clear( &impl->cs, &impl->lock_handlers );
        handler_list_clear( &impl->cs, &impl->indicator_handlers );
        if (impl->queue) IDispatcherQueue_Release( impl->queue );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sysbtn_GetIids( ISystemButtonEventController *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ISystemButtonEventController;
    arr[1] = IID_IAttachableInputObject;
    arr[2] = IID_IClosable;
    *count = 3;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI sysbtn_GetRuntimeClassName( ISystemButtonEventController *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Input_SystemButtonEventController,
                                wcslen( RuntimeClass_Windows_UI_Input_SystemButtonEventController ),
                                name );
}

static HRESULT WINAPI sysbtn_GetTrustLevel( ISystemButtonEventController *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sysbtn_add_SystemFunctionButtonPressed( ISystemButtonEventController *iface,
    ITypedEventHandler_SystemButtonEventController_SystemFunctionButtonEventArgs *handler,
    EventRegistrationToken *token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    if (impl->closed) return RO_E_CLOSED;
    return handler_list_add( &impl->cs, &impl->pressed_handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI sysbtn_remove_SystemFunctionButtonPressed( ISystemButtonEventController *iface,
    EventRegistrationToken token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    handler_list_remove( &impl->cs, &impl->pressed_handlers, token );
    return S_OK;
}

static HRESULT WINAPI sysbtn_add_SystemFunctionButtonReleased( ISystemButtonEventController *iface,
    ITypedEventHandler_SystemButtonEventController_SystemFunctionButtonEventArgs *handler,
    EventRegistrationToken *token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    if (impl->closed) return RO_E_CLOSED;
    return handler_list_add( &impl->cs, &impl->released_handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI sysbtn_remove_SystemFunctionButtonReleased( ISystemButtonEventController *iface,
    EventRegistrationToken token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    handler_list_remove( &impl->cs, &impl->released_handlers, token );
    return S_OK;
}

static HRESULT WINAPI sysbtn_add_SystemFunctionLockChanged( ISystemButtonEventController *iface,
    ITypedEventHandler_SystemButtonEventController_SystemFunctionLockChangedEventArgs *handler,
    EventRegistrationToken *token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    if (impl->closed) return RO_E_CLOSED;
    return handler_list_add( &impl->cs, &impl->lock_handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI sysbtn_remove_SystemFunctionLockChanged( ISystemButtonEventController *iface,
    EventRegistrationToken token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    handler_list_remove( &impl->cs, &impl->lock_handlers, token );
    return S_OK;
}

static HRESULT WINAPI sysbtn_add_SystemFunctionLockIndicatorChanged( ISystemButtonEventController *iface,
    ITypedEventHandler_SystemButtonEventController_SystemFunctionLockIndicatorChangedEventArgs *handler,
    EventRegistrationToken *token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    if (impl->closed) return RO_E_CLOSED;
    return handler_list_add( &impl->cs, &impl->indicator_handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI sysbtn_remove_SystemFunctionLockIndicatorChanged( ISystemButtonEventController *iface,
    EventRegistrationToken token )
{
    struct sys_button_controller *impl = impl_from_ISystemButtonEventController( iface );
    handler_list_remove( &impl->cs, &impl->indicator_handlers, token );
    return S_OK;
}

static const struct ISystemButtonEventControllerVtbl sysbtn_vtbl =
{
    sysbtn_QueryInterface,
    sysbtn_AddRef,
    sysbtn_Release,
    sysbtn_GetIids,
    sysbtn_GetRuntimeClassName,
    sysbtn_GetTrustLevel,
    sysbtn_add_SystemFunctionButtonPressed,
    sysbtn_remove_SystemFunctionButtonPressed,
    sysbtn_add_SystemFunctionButtonReleased,
    sysbtn_remove_SystemFunctionButtonReleased,
    sysbtn_add_SystemFunctionLockChanged,
    sysbtn_remove_SystemFunctionLockChanged,
    sysbtn_add_SystemFunctionLockIndicatorChanged,
    sysbtn_remove_SystemFunctionLockIndicatorChanged,
};

DEFINE_IINSPECTABLE_( sysbtn_attachable, IAttachableInputObject, struct sys_button_controller,
                      impl_from_sysbtn_attachable, IAttachableInputObject_iface, &impl->ISystemButtonEventController_iface )

static const struct IAttachableInputObjectVtbl sysbtn_attachable_vtbl =
{
    sysbtn_attachable_QueryInterface,
    sysbtn_attachable_AddRef,
    sysbtn_attachable_Release,
    sysbtn_attachable_GetIids,
    sysbtn_attachable_GetRuntimeClassName,
    sysbtn_attachable_GetTrustLevel,
};

DEFINE_IINSPECTABLE_( sysbtn_closable, IClosable, struct sys_button_controller,
                      impl_from_sysbtn_closable, IClosable_iface, &impl->ISystemButtonEventController_iface )

static HRESULT WINAPI sysbtn_closable_Close( IClosable *iface )
{
    struct sys_button_controller *impl = impl_from_sysbtn_closable( iface );
    impl->closed = TRUE;
    handler_list_clear( &impl->cs, &impl->pressed_handlers );
    handler_list_clear( &impl->cs, &impl->released_handlers );
    handler_list_clear( &impl->cs, &impl->lock_handlers );
    handler_list_clear( &impl->cs, &impl->indicator_handlers );
    return S_OK;
}

static const struct IClosableVtbl sysbtn_closable_vtbl =
{
    sysbtn_closable_QueryInterface,
    sysbtn_closable_AddRef,
    sysbtn_closable_Release,
    sysbtn_closable_GetIids,
    sysbtn_closable_GetRuntimeClassName,
    sysbtn_closable_GetTrustLevel,
    sysbtn_closable_Close,
};

/* ============================================================================
 * Factories
 * ============================================================================ */

/* InputActivationListener factory */
struct listener_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct listener_factory *impl_from_listener_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct listener_factory, IActivationFactory_iface );
}

static HRESULT WINAPI lf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct listener_factory *impl = impl_from_listener_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ih )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI lf_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_listener_factory( iface )->ref );
}

static ULONG WINAPI lf_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_listener_factory( iface )->ref );
}

static HRESULT WINAPI lf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI lf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Input_InputActivationListener,
                                wcslen( RuntimeClass_Windows_UI_Input_InputActivationListener ), name );
}

static HRESULT WINAPI lf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    IInputActivationListener *listener = NULL;
    HRESULT hr;
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    hr = activation_listener_create( NULL, &listener );
    if (SUCCEEDED(hr)) *instance = (IInspectable *)listener;
    return hr;
}

static const struct IActivationFactoryVtbl listener_factory_vtbl =
{
    lf_QueryInterface, lf_AddRef, lf_Release,
    lf_GetIids, lf_GetRuntimeClassName, lf_GetTrustLevel,
    lf_ActivateInstance,
};

static struct listener_factory listener_factory_impl = { {&listener_factory_vtbl}, 1 };

/* InputActivationListenerPreview statics */
struct preview_statics
{
    IActivationFactory IActivationFactory_iface;
    IInputActivationListenerPreviewStatics IInputActivationListenerPreviewStatics_iface;
    LONG ref;
};

static inline struct preview_statics *impl_from_preview_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct preview_statics, IActivationFactory_iface );
}

static HRESULT WINAPI pf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct preview_statics *impl = impl_from_preview_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ih )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IInputActivationListenerPreviewStatics ))
    {
        *out = &impl->IInputActivationListenerPreviewStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI pf_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_preview_factory( iface )->ref );
}

static ULONG WINAPI pf_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_preview_factory( iface )->ref );
}

static HRESULT WINAPI pf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IInputActivationListenerPreviewStatics;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI pf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Input_Preview_InputActivationListenerPreview,
                                wcslen( RuntimeClass_Windows_UI_Input_Preview_InputActivationListenerPreview ), name );
}

static HRESULT WINAPI pf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl preview_factory_vtbl =
{
    pf_QueryInterface, pf_AddRef, pf_Release,
    pf_GetIids, pf_GetRuntimeClassName, pf_GetTrustLevel,
    pf_ActivateInstance,
};

DEFINE_IINSPECTABLE( preview_statics_if, IInputActivationListenerPreviewStatics, struct preview_statics, IActivationFactory_iface )

static HRESULT WINAPI preview_statics_CreateForApplicationWindow( IInputActivationListenerPreviewStatics *iface,
    IAppWindow *window, IInputActivationListener **result )
{
    TRACE( "iface %p, window %p, result %p.\n", iface, window, result );
    if (!result) return E_INVALIDARG;
    *result = NULL;
    return activation_listener_create( window, result );
}

static const struct IInputActivationListenerPreviewStaticsVtbl preview_statics_vtbl =
{
    preview_statics_if_QueryInterface,
    preview_statics_if_AddRef,
    preview_statics_if_Release,
    preview_statics_if_GetIids,
    preview_statics_if_GetRuntimeClassName,
    preview_statics_if_GetTrustLevel,
    preview_statics_CreateForApplicationWindow,
};

static struct preview_statics preview_statics_impl =
{
    {&preview_factory_vtbl},
    {&preview_statics_vtbl},
    1,
};

/* SystemButtonEventController statics */
struct sysbtn_statics
{
    IActivationFactory IActivationFactory_iface;
    ISystemButtonEventControllerStatics ISystemButtonEventControllerStatics_iface;
    LONG ref;
};

static inline struct sysbtn_statics *impl_from_sysbtn_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sysbtn_statics, IActivationFactory_iface );
}

static HRESULT WINAPI sbf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sysbtn_statics *impl = impl_from_sysbtn_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ih )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISystemButtonEventControllerStatics ))
    {
        *out = &impl->ISystemButtonEventControllerStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sbf_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_sysbtn_factory( iface )->ref );
}

static ULONG WINAPI sbf_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_sysbtn_factory( iface )->ref );
}

static HRESULT WINAPI sbf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_ISystemButtonEventControllerStatics;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI sbf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Input_SystemButtonEventController,
                                wcslen( RuntimeClass_Windows_UI_Input_SystemButtonEventController ), name );
}

static HRESULT WINAPI sbf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sbf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl sysbtn_factory_vtbl =
{
    sbf_QueryInterface, sbf_AddRef, sbf_Release,
    sbf_GetIids, sbf_GetRuntimeClassName, sbf_GetTrustLevel,
    sbf_ActivateInstance,
};

DEFINE_IINSPECTABLE( sysbtn_statics_if, ISystemButtonEventControllerStatics, struct sysbtn_statics, IActivationFactory_iface )

static HRESULT WINAPI sysbtn_statics_CreateForDispatcherQueue( ISystemButtonEventControllerStatics *iface,
    IDispatcherQueue *queue, ISystemButtonEventController **result )
{
    struct sys_button_controller *impl;

    TRACE( "iface %p, queue %p, result %p.\n", iface, queue, result );

    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->ISystemButtonEventController_iface.lpVtbl = &sysbtn_vtbl;
    impl->IAttachableInputObject_iface.lpVtbl = &sysbtn_attachable_vtbl;
    impl->IClosable_iface.lpVtbl = &sysbtn_closable_vtbl;
    impl->ref = 1;
    impl->queue = queue;
    if (queue) IDispatcherQueue_AddRef( queue );
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->pressed_handlers );
    list_init( &impl->released_handlers );
    list_init( &impl->lock_handlers );
    list_init( &impl->indicator_handlers );
    *result = &impl->ISystemButtonEventController_iface;
    return S_OK;
}

static const struct ISystemButtonEventControllerStaticsVtbl sysbtn_statics_vtbl =
{
    sysbtn_statics_if_QueryInterface,
    sysbtn_statics_if_AddRef,
    sysbtn_statics_if_Release,
    sysbtn_statics_if_GetIids,
    sysbtn_statics_if_GetRuntimeClassName,
    sysbtn_statics_if_GetTrustLevel,
    sysbtn_statics_CreateForDispatcherQueue,
};

static struct sysbtn_statics sysbtn_statics_impl =
{
    {&sysbtn_factory_vtbl},
    {&sysbtn_statics_vtbl},
    1,
};

/* ============================================================================
 * Windows.UI.Internal.Input.InputSite (IInputSiteStatics {73f80911-7a51-5b0f-906b-f6402ea6c3cb})
 * ============================================================================ */

static const GUID IID_IInputSiteStatics =
        {0x73f80911, 0x7a51, 0x5b0f, {0x90, 0x6b, 0xf6, 0x40, 0x2e, 0xa6, 0xc3, 0xcb}};

struct input_site_statics
{
    IActivationFactory IActivationFactory_iface;
    IInspectable IInputSiteStatics_iface;
    LONG ref;
};

static inline struct input_site_statics *impl_from_input_site_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct input_site_statics, IActivationFactory_iface );
}

static inline struct input_site_statics *impl_from_input_site_statics( IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct input_site_statics, IInputSiteStatics_iface );
}

static HRESULT WINAPI input_site_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct input_site_statics *impl = impl_from_input_site_factory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IInputSiteStatics ))
    {
        *out = &impl->IInputSiteStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI input_site_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_input_site_factory( iface )->ref );
}

static ULONG WINAPI input_site_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_input_site_factory( iface )->ref );
}

static HRESULT WINAPI input_site_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI input_site_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return WindowsCreateString( L"Windows.UI.Internal.Input.InputSite", 35, class_name );
}

static HRESULT WINAPI input_site_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI input_site_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    FIXME( "iface %p, instance %p stub!\n", iface, instance );
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl input_site_factory_vtbl =
{
    input_site_factory_QueryInterface,
    input_site_factory_AddRef,
    input_site_factory_Release,
    input_site_factory_GetIids,
    input_site_factory_GetRuntimeClassName,
    input_site_factory_GetTrustLevel,
    input_site_factory_ActivateInstance,
};

static HRESULT WINAPI input_site_statics_QueryInterface( IInspectable *iface, REFIID iid, void **out )
{
    return input_site_factory_QueryInterface( &impl_from_input_site_statics( iface )->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI input_site_statics_AddRef( IInspectable *iface )
{
    return input_site_factory_AddRef( &impl_from_input_site_statics( iface )->IActivationFactory_iface );
}

static ULONG WINAPI input_site_statics_Release( IInspectable *iface )
{
    return input_site_factory_Release( &impl_from_input_site_statics( iface )->IActivationFactory_iface );
}

static HRESULT WINAPI input_site_statics_GetIids( IInspectable *iface, ULONG *iid_count, IID **iids )
{
    return input_site_factory_GetIids( &impl_from_input_site_statics( iface )->IActivationFactory_iface, iid_count, iids );
}

static HRESULT WINAPI input_site_statics_GetRuntimeClassName( IInspectable *iface, HSTRING *class_name )
{
    return input_site_factory_GetRuntimeClassName( &impl_from_input_site_statics( iface )->IActivationFactory_iface, class_name );
}

static HRESULT WINAPI input_site_statics_GetTrustLevel( IInspectable *iface, TrustLevel *trust_level )
{
    return input_site_factory_GetTrustLevel( &impl_from_input_site_statics( iface )->IActivationFactory_iface, trust_level );
}

struct input_site
{
    IInspectable IInputSite_iface;
    LONG ref;
};

static inline struct input_site *impl_from_input_site( IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct input_site, IInputSite_iface );
}

static const GUID IID_IInputSite =
        {0xcfb32fa7, 0x5399, 0x5f3d, {0x82, 0xba, 0x96, 0x41, 0xf1, 0x06, 0xff, 0xcd}};

static HRESULT WINAPI input_site_QueryInterface( IInspectable *iface, REFIID iid, void **out )
{
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IInputSite ))
    {
        *out = iface;
        IInspectable_AddRef( iface );
        return S_OK;
    }

    FIXME( "input_site %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI input_site_AddRef( IInspectable *iface )
{
    return InterlockedIncrement( &impl_from_input_site( iface )->ref );
}

static ULONG WINAPI input_site_Release( IInspectable *iface )
{
    struct input_site *impl = impl_from_input_site( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI input_site_GetIids( IInspectable *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI input_site_GetRuntimeClassName( IInspectable *iface, HSTRING *class_name )
{
    return WindowsCreateString( L"Windows.UI.Internal.Input.InputSite", 35, class_name );
}

static HRESULT WINAPI input_site_GetTrustLevel( IInspectable *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

#define DEFINE_INPUT_SITE_SLOT(n) \
static HRESULT WINAPI input_site_slot##n( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 ) \
{ \
    FIXME( "input_site slot %u (%p, %p, %p, %p) stub!\n", n, a1, a2, a3, a4 ); \
    return S_OK; \
}

DEFINE_INPUT_SITE_SLOT(6)  DEFINE_INPUT_SITE_SLOT(7)  DEFINE_INPUT_SITE_SLOT(8)
DEFINE_INPUT_SITE_SLOT(9)  DEFINE_INPUT_SITE_SLOT(10) DEFINE_INPUT_SITE_SLOT(11)
DEFINE_INPUT_SITE_SLOT(12) DEFINE_INPUT_SITE_SLOT(13) DEFINE_INPUT_SITE_SLOT(14)
DEFINE_INPUT_SITE_SLOT(15) DEFINE_INPUT_SITE_SLOT(16) DEFINE_INPUT_SITE_SLOT(17)
DEFINE_INPUT_SITE_SLOT(18) DEFINE_INPUT_SITE_SLOT(19) DEFINE_INPUT_SITE_SLOT(20)
DEFINE_INPUT_SITE_SLOT(21) DEFINE_INPUT_SITE_SLOT(22) DEFINE_INPUT_SITE_SLOT(23)

static const struct
{
    HRESULT (WINAPI *QueryInterface)( IInspectable *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IInspectable *iface );
    ULONG (WINAPI *Release)( IInspectable *iface );
    HRESULT (WINAPI *GetIids)( IInspectable *iface, ULONG *iid_count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IInspectable *iface, HSTRING *class_name );
    HRESULT (WINAPI *GetTrustLevel)( IInspectable *iface, TrustLevel *trust_level );
    HRESULT (WINAPI *slots[18])( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 );
} input_site_vtbl =
{
    input_site_QueryInterface,
    input_site_AddRef,
    input_site_Release,
    input_site_GetIids,
    input_site_GetRuntimeClassName,
    input_site_GetTrustLevel,
    {
        input_site_slot6,  input_site_slot7,  input_site_slot8,
        input_site_slot9,  input_site_slot10, input_site_slot11,
        input_site_slot12, input_site_slot13, input_site_slot14,
        input_site_slot15, input_site_slot16, input_site_slot17,
        input_site_slot18, input_site_slot19, input_site_slot20,
        input_site_slot21, input_site_slot22, input_site_slot23,
    },
};

static HRESULT WINAPI input_site_statics_GetForVisual( IInspectable *iface, void *visual, void **out, void *a3, void *a4 )
{
    struct input_site *site;

    FIXME( "iface %p, visual %p, out %p stub!\n", iface, visual, out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(site = calloc( 1, sizeof(*site) ))) return E_OUTOFMEMORY;
    site->IInputSite_iface.lpVtbl = (const IInspectableVtbl *)&input_site_vtbl;
    site->ref = 1;
    *out = &site->IInputSite_iface;
    return S_OK;
}

#define DEFINE_INPUT_SITE_STATICS_SLOT(n) \
static HRESULT WINAPI input_site_statics_slot##n( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 ) \
{ \
    FIXME( "slot %u (%p, %p, %p, %p) stub!\n", n, a1, a2, a3, a4 ); \
    return S_OK; \
}

DEFINE_INPUT_SITE_STATICS_SLOT(7)  DEFINE_INPUT_SITE_STATICS_SLOT(8)
DEFINE_INPUT_SITE_STATICS_SLOT(9)  DEFINE_INPUT_SITE_STATICS_SLOT(10) DEFINE_INPUT_SITE_STATICS_SLOT(11)
DEFINE_INPUT_SITE_STATICS_SLOT(12) DEFINE_INPUT_SITE_STATICS_SLOT(13) DEFINE_INPUT_SITE_STATICS_SLOT(14)
DEFINE_INPUT_SITE_STATICS_SLOT(15) DEFINE_INPUT_SITE_STATICS_SLOT(16) DEFINE_INPUT_SITE_STATICS_SLOT(17)

static const struct
{
    HRESULT (WINAPI *QueryInterface)( IInspectable *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IInspectable *iface );
    ULONG (WINAPI *Release)( IInspectable *iface );
    HRESULT (WINAPI *GetIids)( IInspectable *iface, ULONG *iid_count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IInspectable *iface, HSTRING *class_name );
    HRESULT (WINAPI *GetTrustLevel)( IInspectable *iface, TrustLevel *trust_level );
    HRESULT (WINAPI *slots[12])( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 );
} input_site_statics_vtbl =
{
    input_site_statics_QueryInterface,
    input_site_statics_AddRef,
    input_site_statics_Release,
    input_site_statics_GetIids,
    input_site_statics_GetRuntimeClassName,
    input_site_statics_GetTrustLevel,
    {
        (void *)input_site_statics_GetForVisual, input_site_statics_slot7,  input_site_statics_slot8,
        input_site_statics_slot9,  input_site_statics_slot10, input_site_statics_slot11,
        input_site_statics_slot12, input_site_statics_slot13, input_site_statics_slot14,
        input_site_statics_slot15, input_site_statics_slot16, input_site_statics_slot17,
    },
};

static struct input_site_statics input_site_statics_impl =
{
    {&input_site_factory_vtbl},
    {(const IInspectableVtbl *)&input_site_statics_vtbl},
    1,
};

/* ============================================================================
 * Windows.UI.Internal.Input.ActivationConfigurationInputObject
 * ({4c8421ca-3863-5236-b09a-757cf68c5fa5})
 * ============================================================================ */

static const GUID IID_IActivationConfigurationInputObjectStatics =
        {0x4c8421ca, 0x3863, 0x5236, {0xb0, 0x9a, 0x75, 0x7c, 0xf6, 0x8c, 0x5f, 0xa5}};

struct act_cfg_input_obj
{
    IInspectable IInspectable_iface;
    LONG ref;
};

static inline struct act_cfg_input_obj *impl_from_act_cfg_obj( IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct act_cfg_input_obj, IInspectable_iface );
}

static HRESULT WINAPI act_cfg_obj_QueryInterface( IInspectable *iface, REFIID iid, void **out )
{
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = iface;
        IInspectable_AddRef( iface );
        return S_OK;
    }

    FIXME( "act_cfg_obj %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI act_cfg_obj_AddRef( IInspectable *iface )
{
    return InterlockedIncrement( &impl_from_act_cfg_obj( iface )->ref );
}

static ULONG WINAPI act_cfg_obj_Release( IInspectable *iface )
{
    struct act_cfg_input_obj *impl = impl_from_act_cfg_obj( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI act_cfg_obj_GetIids( IInspectable *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI act_cfg_obj_GetRuntimeClassName( IInspectable *iface, HSTRING *class_name )
{
    return WindowsCreateString( L"Windows.UI.Internal.Input.ActivationConfigurationInputObject", 60, class_name );
}

static HRESULT WINAPI act_cfg_obj_GetTrustLevel( IInspectable *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

#define DEFINE_ACT_CFG_OBJ_SLOT(n) \
static HRESULT WINAPI act_cfg_obj_slot##n( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 ) \
{ \
    FIXME( "act_cfg_obj slot %u (%p, %p, %p, %p) stub!\n", n, a1, a2, a3, a4 ); \
    return S_OK; \
}

DEFINE_ACT_CFG_OBJ_SLOT(6)  DEFINE_ACT_CFG_OBJ_SLOT(7)  DEFINE_ACT_CFG_OBJ_SLOT(8)
DEFINE_ACT_CFG_OBJ_SLOT(9)  DEFINE_ACT_CFG_OBJ_SLOT(10) DEFINE_ACT_CFG_OBJ_SLOT(11)
DEFINE_ACT_CFG_OBJ_SLOT(12) DEFINE_ACT_CFG_OBJ_SLOT(13) DEFINE_ACT_CFG_OBJ_SLOT(14)
DEFINE_ACT_CFG_OBJ_SLOT(15) DEFINE_ACT_CFG_OBJ_SLOT(16) DEFINE_ACT_CFG_OBJ_SLOT(17)

static const struct
{
    HRESULT (WINAPI *QueryInterface)( IInspectable *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IInspectable *iface );
    ULONG (WINAPI *Release)( IInspectable *iface );
    HRESULT (WINAPI *GetIids)( IInspectable *iface, ULONG *iid_count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IInspectable *iface, HSTRING *class_name );
    HRESULT (WINAPI *GetTrustLevel)( IInspectable *iface, TrustLevel *trust_level );
    HRESULT (WINAPI *slots[12])( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 );
} act_cfg_obj_vtbl =
{
    act_cfg_obj_QueryInterface,
    act_cfg_obj_AddRef,
    act_cfg_obj_Release,
    act_cfg_obj_GetIids,
    act_cfg_obj_GetRuntimeClassName,
    act_cfg_obj_GetTrustLevel,
    {
        act_cfg_obj_slot6,  act_cfg_obj_slot7,  act_cfg_obj_slot8,
        act_cfg_obj_slot9,  act_cfg_obj_slot10, act_cfg_obj_slot11,
        act_cfg_obj_slot12, act_cfg_obj_slot13, act_cfg_obj_slot14,
        act_cfg_obj_slot15, act_cfg_obj_slot16, act_cfg_obj_slot17,
    },
};

struct act_cfg_statics
{
    IActivationFactory IActivationFactory_iface;
    IInspectable IStatics_iface;
    LONG ref;
};

static inline struct act_cfg_statics *impl_from_act_cfg_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct act_cfg_statics, IActivationFactory_iface );
}

static inline struct act_cfg_statics *impl_from_act_cfg_statics( IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct act_cfg_statics, IStatics_iface );
}

static HRESULT WINAPI act_cfg_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct act_cfg_statics *impl = impl_from_act_cfg_factory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IActivationConfigurationInputObjectStatics ))
    {
        *out = &impl->IStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    FIXME( "act_cfg_factory %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI act_cfg_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_act_cfg_factory( iface )->ref );
}

static ULONG WINAPI act_cfg_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_act_cfg_factory( iface )->ref );
}

static HRESULT WINAPI act_cfg_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI act_cfg_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return WindowsCreateString( L"Windows.UI.Internal.Input.ActivationConfigurationInputObject", 60, class_name );
}

static HRESULT WINAPI act_cfg_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI act_cfg_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct act_cfg_input_obj *obj;

    if (!instance) return E_POINTER;
    if (!(obj = calloc( 1, sizeof(*obj) ))) return E_OUTOFMEMORY;
    obj->IInspectable_iface.lpVtbl = (const IInspectableVtbl *)&act_cfg_obj_vtbl;
    obj->ref = 1;
    *instance = &obj->IInspectable_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl act_cfg_factory_vtbl =
{
    act_cfg_factory_QueryInterface,
    act_cfg_factory_AddRef,
    act_cfg_factory_Release,
    act_cfg_factory_GetIids,
    act_cfg_factory_GetRuntimeClassName,
    act_cfg_factory_GetTrustLevel,
    act_cfg_factory_ActivateInstance,
};

static HRESULT WINAPI act_cfg_statics_QueryInterface( IInspectable *iface, REFIID iid, void **out )
{
    return act_cfg_factory_QueryInterface( &impl_from_act_cfg_statics( iface )->IActivationFactory_iface, iid, out );
}
static ULONG WINAPI act_cfg_statics_AddRef( IInspectable *iface )
{
    return act_cfg_factory_AddRef( &impl_from_act_cfg_statics( iface )->IActivationFactory_iface );
}
static ULONG WINAPI act_cfg_statics_Release( IInspectable *iface )
{
    return act_cfg_factory_Release( &impl_from_act_cfg_statics( iface )->IActivationFactory_iface );
}
static HRESULT WINAPI act_cfg_statics_GetIids( IInspectable *iface, ULONG *iid_count, IID **iids )
{
    return act_cfg_factory_GetIids( &impl_from_act_cfg_statics( iface )->IActivationFactory_iface, iid_count, iids );
}
static HRESULT WINAPI act_cfg_statics_GetRuntimeClassName( IInspectable *iface, HSTRING *class_name )
{
    return act_cfg_factory_GetRuntimeClassName( &impl_from_act_cfg_statics( iface )->IActivationFactory_iface, class_name );
}
static HRESULT WINAPI act_cfg_statics_GetTrustLevel( IInspectable *iface, TrustLevel *trust_level )
{
    return act_cfg_factory_GetTrustLevel( &impl_from_act_cfg_statics( iface )->IActivationFactory_iface, trust_level );
}

/* Likely GetForInputSite(IInputSite *site, IActivationConfigurationInputObject **out) at slot 6 */
static HRESULT WINAPI act_cfg_statics_slot6( IInspectable *iface, void *a1, void **out, void *a3, void *a4 )
{
    struct act_cfg_input_obj *obj;

    FIXME( "act_cfg_statics slot 6 (%p, %p, %p, %p) stub!\n", a1, out, a3, a4 );
    if (out)
    {
        if (!(obj = calloc( 1, sizeof(*obj) ))) return E_OUTOFMEMORY;
        obj->IInspectable_iface.lpVtbl = (const IInspectableVtbl *)&act_cfg_obj_vtbl;
        obj->ref = 1;
        *out = &obj->IInspectable_iface;
    }
    return S_OK;
}

#define DEFINE_ACT_CFG_STATICS_SLOT(n) \
static HRESULT WINAPI act_cfg_statics_slot##n( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 ) \
{ \
    FIXME( "act_cfg_statics slot %u (%p, %p, %p, %p) stub!\n", n, a1, a2, a3, a4 ); \
    return S_OK; \
}

DEFINE_ACT_CFG_STATICS_SLOT(7)  DEFINE_ACT_CFG_STATICS_SLOT(8)
DEFINE_ACT_CFG_STATICS_SLOT(9)  DEFINE_ACT_CFG_STATICS_SLOT(10) DEFINE_ACT_CFG_STATICS_SLOT(11)
DEFINE_ACT_CFG_STATICS_SLOT(12) DEFINE_ACT_CFG_STATICS_SLOT(13) DEFINE_ACT_CFG_STATICS_SLOT(14)

static const struct
{
    HRESULT (WINAPI *QueryInterface)( IInspectable *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IInspectable *iface );
    ULONG (WINAPI *Release)( IInspectable *iface );
    HRESULT (WINAPI *GetIids)( IInspectable *iface, ULONG *iid_count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IInspectable *iface, HSTRING *class_name );
    HRESULT (WINAPI *GetTrustLevel)( IInspectable *iface, TrustLevel *trust_level );
    HRESULT (WINAPI *slots[9])( IInspectable *iface, void *a1, void *a2, void *a3, void *a4 );
} act_cfg_statics_vtbl =
{
    act_cfg_statics_QueryInterface,
    act_cfg_statics_AddRef,
    act_cfg_statics_Release,
    act_cfg_statics_GetIids,
    act_cfg_statics_GetRuntimeClassName,
    act_cfg_statics_GetTrustLevel,
    {
        (void *)act_cfg_statics_slot6,  act_cfg_statics_slot7,  act_cfg_statics_slot8,
        act_cfg_statics_slot9,  act_cfg_statics_slot10, act_cfg_statics_slot11,
        act_cfg_statics_slot12, act_cfg_statics_slot13, act_cfg_statics_slot14,
    },
};

static struct act_cfg_statics act_cfg_statics_impl =
{
    {&act_cfg_factory_vtbl},
    {(const IInspectableVtbl *)&act_cfg_statics_vtbl},
    1,
};

/* ============================================================================
 * DLL Entrypoints
 * ============================================================================ */

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!wcscmp( buffer, RuntimeClass_Windows_UI_Input_InputActivationListener ))
        IActivationFactory_QueryInterface( &listener_factory_impl.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_Input_Preview_InputActivationListenerPreview ))
        IActivationFactory_QueryInterface( &preview_statics_impl.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_Input_SystemButtonEventController ))
        IActivationFactory_QueryInterface( &sysbtn_statics_impl.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Internal.Input.InputSite" ))
        IActivationFactory_QueryInterface( &input_site_statics_impl.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Internal.Input.ActivationConfigurationInputObject" ))
        IActivationFactory_QueryInterface( &act_cfg_statics_impl.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}
