/* WinRT Windows.UI.Core.CoreWindow & CoreCursor Implementation
 *
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
 * Copyright 2026 Wine Contributors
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

WINE_DEFAULT_DEBUG_CHANNEL(ui);

static DWORD cw_tls_index = TLS_OUT_OF_INDEXES;
static INIT_ONCE cw_wndclass_once = INIT_ONCE_STATIC_INIT;
static const WCHAR cw_wnd_class[] = L"WineCoreWindow";

BOOL corewindow_tls_init( void )
{
    cw_tls_index = TlsAlloc();
    return cw_tls_index != TLS_OUT_OF_INDEXES;
}

void corewindow_tls_free( void )
{
    if (cw_tls_index != TLS_OUT_OF_INDEXES)
    {
        TlsFree( cw_tls_index );
        cw_tls_index = TLS_OUT_OF_INDEXES;
    }
}

static HRESULT cw_copy_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
{
    IID *buf;

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = 0;
    *iids = NULL;
    if (!(buf = CoTaskMemAlloc( count * sizeof(*buf) ))) return E_OUTOFMEMORY;
    memcpy( buf, src, count * sizeof(*buf) );
    *iid_count = count;
    *iids = buf;
    return S_OK;
}

static HRESULT cw_create_class_name( const WCHAR *name, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString( name, wcslen( name ), out );
}

static UINT cw_get_dpi( HWND hwnd )
{
    UINT dpi = 0;
    if (hwnd) dpi = GetDpiForWindow( hwnd );
    return dpi ? dpi : 96;
}

/* =========================================================================
 * CoreCursor
 * ========================================================================= */

struct core_cursor
{
    ICoreCursor ICoreCursor_iface;
    LONG ref;
    CoreCursorType type;
    UINT32 id;
};

static inline struct core_cursor *impl_from_ICoreCursor( ICoreCursor *iface )
{
    return CONTAINING_RECORD( iface, struct core_cursor, ICoreCursor_iface );
}

static HRESULT WINAPI core_cursor_QueryInterface( ICoreCursor *iface, REFIID iid, void **out )
{
    struct core_cursor *impl = impl_from_ICoreCursor( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ICoreCursor ))
    {
        *out = &impl->ICoreCursor_iface;
        ICoreCursor_AddRef( &impl->ICoreCursor_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI core_cursor_AddRef( ICoreCursor *iface )
{
    return InterlockedIncrement( &impl_from_ICoreCursor( iface )->ref );
}

static ULONG WINAPI core_cursor_Release( ICoreCursor *iface )
{
    struct core_cursor *impl = impl_from_ICoreCursor( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI core_cursor_GetIids( ICoreCursor *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_ICoreCursor };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI core_cursor_GetRuntimeClassName( ICoreCursor *iface, HSTRING *class_name )
{
    return cw_create_class_name( RuntimeClass_Windows_UI_Core_CoreCursor, class_name );
}

static HRESULT WINAPI core_cursor_GetTrustLevel( ICoreCursor *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI core_cursor_get_Id( ICoreCursor *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreCursor( iface )->id;
    return S_OK;
}

static HRESULT WINAPI core_cursor_get_Type( ICoreCursor *iface, CoreCursorType *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreCursor( iface )->type;
    return S_OK;
}

static const struct ICoreCursorVtbl core_cursor_vtbl =
{
    core_cursor_QueryInterface,
    core_cursor_AddRef,
    core_cursor_Release,
    core_cursor_GetIids,
    core_cursor_GetRuntimeClassName,
    core_cursor_GetTrustLevel,
    core_cursor_get_Id,
    core_cursor_get_Type,
};

HRESULT core_cursor_create( CoreCursorType type, UINT32 id, ICoreCursor **out )
{
    struct core_cursor *impl;

    if (!out) return E_POINTER;
    *out = NULL;

    if (type < CoreCursorType_Arrow || type > CoreCursorType_Person)
        return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ICoreCursor_iface.lpVtbl = &core_cursor_vtbl;
    impl->ref = 1;
    impl->type = type;
    impl->id = id;
    *out = &impl->ICoreCursor_iface;
    return S_OK;
}

HCURSOR core_cursor_get_hcursor( ICoreCursor *cursor )
{
    CoreCursorType type = CoreCursorType_Arrow;
    const WCHAR *idc;

    if (!cursor) return NULL;
    if (FAILED(ICoreCursor_get_Type( cursor, &type ))) return LoadCursorW( NULL, (const WCHAR *)IDC_ARROW );

    switch (type)
    {
    case CoreCursorType_Arrow:                  idc = (const WCHAR *)IDC_ARROW; break;
    case CoreCursorType_Cross:                  idc = (const WCHAR *)IDC_CROSS; break;
    case CoreCursorType_Hand:                   idc = (const WCHAR *)IDC_HAND; break;
    case CoreCursorType_Help:                   idc = (const WCHAR *)IDC_HELP; break;
    case CoreCursorType_IBeam:                  idc = (const WCHAR *)IDC_IBEAM; break;
    case CoreCursorType_SizeAll:                idc = (const WCHAR *)IDC_SIZEALL; break;
    case CoreCursorType_SizeNortheastSouthwest: idc = (const WCHAR *)IDC_SIZENESW; break;
    case CoreCursorType_SizeNorthSouth:         idc = (const WCHAR *)IDC_SIZENS; break;
    case CoreCursorType_SizeNorthwestSoutheast: idc = (const WCHAR *)IDC_SIZENWSE; break;
    case CoreCursorType_SizeWestEast:           idc = (const WCHAR *)IDC_SIZEWE; break;
    case CoreCursorType_UniversalNo:            idc = (const WCHAR *)IDC_NO; break;
    case CoreCursorType_UpArrow:                idc = (const WCHAR *)IDC_UPARROW; break;
    case CoreCursorType_Wait:                   idc = (const WCHAR *)IDC_WAIT; break;
    default:                                    idc = (const WCHAR *)IDC_ARROW; break;
    }

    return LoadCursorW( NULL, idc );
}

struct corecursor_statics
{
    IActivationFactory IActivationFactory_iface;
    ICoreCursorFactory ICoreCursorFactory_iface;
    LONG ref;
};

static inline struct corecursor_statics *impl_from_cursor_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct corecursor_statics, IActivationFactory_iface );
}

static HRESULT WINAPI cursor_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct corecursor_statics *impl = impl_from_cursor_factory( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreCursorFactory ))
    {
        *out = &impl->ICoreCursorFactory_iface;
        ICoreCursorFactory_AddRef( &impl->ICoreCursorFactory_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cursor_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_cursor_factory( iface )->ref );
}

static ULONG WINAPI cursor_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_cursor_factory( iface )->ref );
}

static HRESULT WINAPI cursor_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IActivationFactory, IID_ICoreCursorFactory };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI cursor_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return cw_create_class_name( RuntimeClass_Windows_UI_Core_CoreCursor, class_name );
}

static HRESULT WINAPI cursor_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cursor_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl cursor_factory_vtbl =
{
    cursor_factory_QueryInterface,
    cursor_factory_AddRef,
    cursor_factory_Release,
    cursor_factory_GetIids,
    cursor_factory_GetRuntimeClassName,
    cursor_factory_GetTrustLevel,
    cursor_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( cursor_cf, ICoreCursorFactory, struct corecursor_statics, IActivationFactory_iface )

static HRESULT WINAPI cursor_cf_CreateCursor( ICoreCursorFactory *iface, CoreCursorType type, UINT32 id,
                                              ICoreCursor **cursor )
{
    return core_cursor_create( type, id, cursor );
}

static const struct ICoreCursorFactoryVtbl cursor_cf_vtbl =
{
    cursor_cf_QueryInterface,
    cursor_cf_AddRef,
    cursor_cf_Release,
    cursor_cf_GetIids,
    cursor_cf_GetRuntimeClassName,
    cursor_cf_GetTrustLevel,
    cursor_cf_CreateCursor,
};

static struct corecursor_statics corecursor_statics =
{
    {&cursor_factory_vtbl},
    {&cursor_cf_vtbl},
    1,
};

IActivationFactory *corecursor_factory = &corecursor_statics.IActivationFactory_iface;

/* =========================================================================
 * Event Args: CoreWindowEventArgs, WindowActivatedEventArgs,
 * WindowSizeChangedEventArgs, VisibilityChangedEventArgs,
 * InputEnabledEventArgs, KeyEventArgs, CharacterReceivedEventArgs
 * ========================================================================= */

struct cw_event_args
{
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    boolean handled;
};

static inline struct cw_event_args *impl_from_cw_event_args( ICoreWindowEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct cw_event_args, ICoreWindowEventArgs_iface );
}

static HRESULT WINAPI cw_event_args_QueryInterface( ICoreWindowEventArgs *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = iface;
        ICoreWindowEventArgs_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cw_event_args_AddRef( ICoreWindowEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_cw_event_args( iface )->ref );
}

static ULONG WINAPI cw_event_args_Release( ICoreWindowEventArgs *iface )
{
    struct cw_event_args *impl = impl_from_cw_event_args( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI cw_event_args_GetIids( ICoreWindowEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI cw_event_args_GetRuntimeClassName( ICoreWindowEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.CoreWindowEventArgs", class_name );
}

static HRESULT WINAPI cw_event_args_GetTrustLevel( ICoreWindowEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cw_event_args_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_cw_event_args( iface )->handled;
    return S_OK;
}

static HRESULT WINAPI cw_event_args_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_cw_event_args( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}

static const struct ICoreWindowEventArgsVtbl cw_event_args_vtbl =
{
    cw_event_args_QueryInterface,
    cw_event_args_AddRef,
    cw_event_args_Release,
    cw_event_args_GetIids,
    cw_event_args_GetRuntimeClassName,
    cw_event_args_GetTrustLevel,
    cw_event_args_get_Handled,
    cw_event_args_put_Handled,
};

/* WindowActivatedEventArgs */
struct activated_args
{
    IWindowActivatedEventArgs IWindowActivatedEventArgs_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    CoreWindowActivationState state;
    boolean handled;
};

static inline struct activated_args *impl_from_IWindowActivatedEventArgs( IWindowActivatedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct activated_args, IWindowActivatedEventArgs_iface );
}

static HRESULT WINAPI act_args_QueryInterface( IWindowActivatedEventArgs *iface, REFIID iid, void **out )
{
    struct activated_args *impl = impl_from_IWindowActivatedEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IWindowActivatedEventArgs ))
    {
        *out = &impl->IWindowActivatedEventArgs_iface;
        IWindowActivatedEventArgs_AddRef( &impl->IWindowActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI act_args_AddRef( IWindowActivatedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IWindowActivatedEventArgs( iface )->ref );
}

static ULONG WINAPI act_args_Release( IWindowActivatedEventArgs *iface )
{
    struct activated_args *impl = impl_from_IWindowActivatedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI act_args_GetIids( IWindowActivatedEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IWindowActivatedEventArgs, IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI act_args_GetRuntimeClassName( IWindowActivatedEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.WindowActivatedEventArgs", class_name );
}

static HRESULT WINAPI act_args_GetTrustLevel( IWindowActivatedEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI act_args_get_WindowActivationState( IWindowActivatedEventArgs *iface,
                                                          CoreWindowActivationState *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IWindowActivatedEventArgs( iface )->state;
    return S_OK;
}

static const struct IWindowActivatedEventArgsVtbl act_args_vtbl =
{
    act_args_QueryInterface, act_args_AddRef, act_args_Release,
    act_args_GetIids, act_args_GetRuntimeClassName, act_args_GetTrustLevel,
    act_args_get_WindowActivationState,
};

DEFINE_IINSPECTABLE( act_cw, ICoreWindowEventArgs, struct activated_args, IWindowActivatedEventArgs_iface )
static HRESULT WINAPI act_cw_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreWindowEventArgs( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI act_cw_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_ICoreWindowEventArgs( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}
static const struct ICoreWindowEventArgsVtbl act_cw_vtbl =
{
    act_cw_QueryInterface, act_cw_AddRef, act_cw_Release,
    act_cw_GetIids, act_cw_GetRuntimeClassName, act_cw_GetTrustLevel,
    act_cw_get_Handled, act_cw_put_Handled,
};

/* WindowSizeChangedEventArgs */
struct size_args
{
    IWindowSizeChangedEventArgs IWindowSizeChangedEventArgs_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    Size size;
    boolean handled;
};

static inline struct size_args *impl_from_IWindowSizeChangedEventArgs( IWindowSizeChangedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct size_args, IWindowSizeChangedEventArgs_iface );
}

static HRESULT WINAPI size_args_QueryInterface( IWindowSizeChangedEventArgs *iface, REFIID iid, void **out )
{
    struct size_args *impl = impl_from_IWindowSizeChangedEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IWindowSizeChangedEventArgs ))
    {
        *out = &impl->IWindowSizeChangedEventArgs_iface;
        IWindowSizeChangedEventArgs_AddRef( &impl->IWindowSizeChangedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI size_args_AddRef( IWindowSizeChangedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IWindowSizeChangedEventArgs( iface )->ref );
}

static ULONG WINAPI size_args_Release( IWindowSizeChangedEventArgs *iface )
{
    struct size_args *impl = impl_from_IWindowSizeChangedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI size_args_GetIids( IWindowSizeChangedEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IWindowSizeChangedEventArgs, IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI size_args_GetRuntimeClassName( IWindowSizeChangedEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.WindowSizeChangedEventArgs", class_name );
}

static HRESULT WINAPI size_args_GetTrustLevel( IWindowSizeChangedEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI size_args_get_Size( IWindowSizeChangedEventArgs *iface, Size *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IWindowSizeChangedEventArgs( iface )->size;
    return S_OK;
}

static const struct IWindowSizeChangedEventArgsVtbl size_args_vtbl =
{
    size_args_QueryInterface, size_args_AddRef, size_args_Release,
    size_args_GetIids, size_args_GetRuntimeClassName, size_args_GetTrustLevel,
    size_args_get_Size,
};

DEFINE_IINSPECTABLE_( size_cw, ICoreWindowEventArgs, struct size_args, impl_from_size_cw,
                      ICoreWindowEventArgs_iface, &impl->IWindowSizeChangedEventArgs_iface )
static HRESULT WINAPI size_cw_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_size_cw( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI size_cw_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_size_cw( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}
static const struct ICoreWindowEventArgsVtbl size_cw_vtbl =
{
    size_cw_QueryInterface, size_cw_AddRef, size_cw_Release,
    size_cw_GetIids, size_cw_GetRuntimeClassName, size_cw_GetTrustLevel,
    size_cw_get_Handled, size_cw_put_Handled,
};

/* VisibilityChangedEventArgs */
struct vis_args
{
    IVisibilityChangedEventArgs IVisibilityChangedEventArgs_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    boolean visible;
    boolean handled;
};

static inline struct vis_args *impl_from_IVisibilityChangedEventArgs( IVisibilityChangedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct vis_args, IVisibilityChangedEventArgs_iface );
}

static HRESULT WINAPI vis_args_QueryInterface( IVisibilityChangedEventArgs *iface, REFIID iid, void **out )
{
    struct vis_args *impl = impl_from_IVisibilityChangedEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IVisibilityChangedEventArgs ))
    {
        *out = &impl->IVisibilityChangedEventArgs_iface;
        IVisibilityChangedEventArgs_AddRef( &impl->IVisibilityChangedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI vis_args_AddRef( IVisibilityChangedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IVisibilityChangedEventArgs( iface )->ref );
}

static ULONG WINAPI vis_args_Release( IVisibilityChangedEventArgs *iface )
{
    struct vis_args *impl = impl_from_IVisibilityChangedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI vis_args_GetIids( IVisibilityChangedEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IVisibilityChangedEventArgs, IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI vis_args_GetRuntimeClassName( IVisibilityChangedEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.VisibilityChangedEventArgs", class_name );
}

static HRESULT WINAPI vis_args_GetTrustLevel( IVisibilityChangedEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI vis_args_get_Visible( IVisibilityChangedEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IVisibilityChangedEventArgs( iface )->visible;
    return S_OK;
}

static const struct IVisibilityChangedEventArgsVtbl vis_args_vtbl =
{
    vis_args_QueryInterface, vis_args_AddRef, vis_args_Release,
    vis_args_GetIids, vis_args_GetRuntimeClassName, vis_args_GetTrustLevel,
    vis_args_get_Visible,
};

DEFINE_IINSPECTABLE_( vis_cw, ICoreWindowEventArgs, struct vis_args, impl_from_vis_cw,
                      ICoreWindowEventArgs_iface, &impl->IVisibilityChangedEventArgs_iface )
static HRESULT WINAPI vis_cw_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_vis_cw( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI vis_cw_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_vis_cw( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}
static const struct ICoreWindowEventArgsVtbl vis_cw_vtbl =
{
    vis_cw_QueryInterface, vis_cw_AddRef, vis_cw_Release,
    vis_cw_GetIids, vis_cw_GetRuntimeClassName, vis_cw_GetTrustLevel,
    vis_cw_get_Handled, vis_cw_put_Handled,
};

/* InputEnabledEventArgs */
struct input_enabled_args
{
    IInputEnabledEventArgs IInputEnabledEventArgs_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    boolean enabled;
    boolean handled;
};

static inline struct input_enabled_args *impl_from_IInputEnabledEventArgs( IInputEnabledEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct input_enabled_args, IInputEnabledEventArgs_iface );
}

static HRESULT WINAPI ie_args_QueryInterface( IInputEnabledEventArgs *iface, REFIID iid, void **out )
{
    struct input_enabled_args *impl = impl_from_IInputEnabledEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IInputEnabledEventArgs ))
    {
        *out = &impl->IInputEnabledEventArgs_iface;
        IInputEnabledEventArgs_AddRef( &impl->IInputEnabledEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ie_args_AddRef( IInputEnabledEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IInputEnabledEventArgs( iface )->ref );
}

static ULONG WINAPI ie_args_Release( IInputEnabledEventArgs *iface )
{
    struct input_enabled_args *impl = impl_from_IInputEnabledEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI ie_args_GetIids( IInputEnabledEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IInputEnabledEventArgs, IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI ie_args_GetRuntimeClassName( IInputEnabledEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.InputEnabledEventArgs", class_name );
}

static HRESULT WINAPI ie_args_GetTrustLevel( IInputEnabledEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ie_args_get_InputEnabled( IInputEnabledEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IInputEnabledEventArgs( iface )->enabled;
    return S_OK;
}

static const struct IInputEnabledEventArgsVtbl ie_args_vtbl =
{
    ie_args_QueryInterface, ie_args_AddRef, ie_args_Release,
    ie_args_GetIids, ie_args_GetRuntimeClassName, ie_args_GetTrustLevel,
    ie_args_get_InputEnabled,
};

DEFINE_IINSPECTABLE_( ie_cw, ICoreWindowEventArgs, struct input_enabled_args, impl_from_ie_cw,
                      ICoreWindowEventArgs_iface, &impl->IInputEnabledEventArgs_iface )
static HRESULT WINAPI ie_cw_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ie_cw( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI ie_cw_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_ie_cw( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}
static const struct ICoreWindowEventArgsVtbl ie_cw_vtbl =
{
    ie_cw_QueryInterface, ie_cw_AddRef, ie_cw_Release,
    ie_cw_GetIids, ie_cw_GetRuntimeClassName, ie_cw_GetTrustLevel,
    ie_cw_get_Handled, ie_cw_put_Handled,
};

/* KeyEventArgs */
struct key_args
{
    IKeyEventArgs IKeyEventArgs_iface;
    IKeyEventArgs2 IKeyEventArgs2_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    VirtualKey virtual_key;
    CorePhysicalKeyStatus status;
    boolean handled;
};

static inline struct key_args *impl_from_IKeyEventArgs( IKeyEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct key_args, IKeyEventArgs_iface );
}

static HRESULT WINAPI key_args_QueryInterface( IKeyEventArgs *iface, REFIID iid, void **out )
{
    struct key_args *impl = impl_from_IKeyEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IKeyEventArgs ))
    {
        *out = &impl->IKeyEventArgs_iface;
        IKeyEventArgs_AddRef( &impl->IKeyEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IKeyEventArgs2 ))
    {
        *out = &impl->IKeyEventArgs2_iface;
        IKeyEventArgs2_AddRef( &impl->IKeyEventArgs2_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI key_args_AddRef( IKeyEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IKeyEventArgs( iface )->ref );
}

static ULONG WINAPI key_args_Release( IKeyEventArgs *iface )
{
    struct key_args *impl = impl_from_IKeyEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI key_args_GetIids( IKeyEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IKeyEventArgs, IID_IKeyEventArgs2, IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI key_args_GetRuntimeClassName( IKeyEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.KeyEventArgs", class_name );
}

static HRESULT WINAPI key_args_GetTrustLevel( IKeyEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI key_args_get_VirtualKey( IKeyEventArgs *iface, VirtualKey *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IKeyEventArgs( iface )->virtual_key;
    return S_OK;
}

static HRESULT WINAPI key_args_get_KeyStatus( IKeyEventArgs *iface, CorePhysicalKeyStatus *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IKeyEventArgs( iface )->status;
    return S_OK;
}

static const struct IKeyEventArgsVtbl key_args_vtbl =
{
    key_args_QueryInterface, key_args_AddRef, key_args_Release,
    key_args_GetIids, key_args_GetRuntimeClassName, key_args_GetTrustLevel,
    key_args_get_VirtualKey, key_args_get_KeyStatus,
};

DEFINE_IINSPECTABLE( key_args2, IKeyEventArgs2, struct key_args, IKeyEventArgs_iface )
static HRESULT WINAPI key_args2_get_DeviceId( IKeyEventArgs2 *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static const struct IKeyEventArgs2Vtbl key_args2_vtbl =
{
    key_args2_QueryInterface, key_args2_AddRef, key_args2_Release,
    key_args2_GetIids, key_args2_GetRuntimeClassName, key_args2_GetTrustLevel,
    key_args2_get_DeviceId,
};

DEFINE_IINSPECTABLE_( key_cw, ICoreWindowEventArgs, struct key_args, impl_from_key_cw,
                      ICoreWindowEventArgs_iface, &impl->IKeyEventArgs_iface )
static HRESULT WINAPI key_cw_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_key_cw( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI key_cw_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_key_cw( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}
static const struct ICoreWindowEventArgsVtbl key_cw_vtbl =
{
    key_cw_QueryInterface, key_cw_AddRef, key_cw_Release,
    key_cw_GetIids, key_cw_GetRuntimeClassName, key_cw_GetTrustLevel,
    key_cw_get_Handled, key_cw_put_Handled,
};

/* CharacterReceivedEventArgs */
struct char_args
{
    ICharacterReceivedEventArgs ICharacterReceivedEventArgs_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    UINT32 key_code;
    CorePhysicalKeyStatus status;
    boolean handled;
};

static inline struct char_args *impl_from_ICharacterReceivedEventArgs( ICharacterReceivedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct char_args, ICharacterReceivedEventArgs_iface );
}

static HRESULT WINAPI char_args_QueryInterface( ICharacterReceivedEventArgs *iface, REFIID iid, void **out )
{
    struct char_args *impl = impl_from_ICharacterReceivedEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICharacterReceivedEventArgs ))
    {
        *out = &impl->ICharacterReceivedEventArgs_iface;
        ICharacterReceivedEventArgs_AddRef( &impl->ICharacterReceivedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI char_args_AddRef( ICharacterReceivedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_ICharacterReceivedEventArgs( iface )->ref );
}

static ULONG WINAPI char_args_Release( ICharacterReceivedEventArgs *iface )
{
    struct char_args *impl = impl_from_ICharacterReceivedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI char_args_GetIids( ICharacterReceivedEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_ICharacterReceivedEventArgs, IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI char_args_GetRuntimeClassName( ICharacterReceivedEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.CharacterReceivedEventArgs", class_name );
}

static HRESULT WINAPI char_args_GetTrustLevel( ICharacterReceivedEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI char_args_get_KeyCode( ICharacterReceivedEventArgs *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICharacterReceivedEventArgs( iface )->key_code;
    return S_OK;
}

static HRESULT WINAPI char_args_get_KeyStatus( ICharacterReceivedEventArgs *iface, CorePhysicalKeyStatus *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICharacterReceivedEventArgs( iface )->status;
    return S_OK;
}

static const struct ICharacterReceivedEventArgsVtbl char_args_vtbl =
{
    char_args_QueryInterface, char_args_AddRef, char_args_Release,
    char_args_GetIids, char_args_GetRuntimeClassName, char_args_GetTrustLevel,
    char_args_get_KeyCode, char_args_get_KeyStatus,
};

DEFINE_IINSPECTABLE_( char_cw, ICoreWindowEventArgs, struct char_args, impl_from_char_cw,
                      ICoreWindowEventArgs_iface, &impl->ICharacterReceivedEventArgs_iface )
static HRESULT WINAPI char_cw_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_char_cw( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI char_cw_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_char_cw( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}
static const struct ICoreWindowEventArgsVtbl char_cw_vtbl =
{
    char_cw_QueryInterface, char_cw_AddRef, char_cw_Release,
    char_cw_GetIids, char_cw_GetRuntimeClassName, char_cw_GetTrustLevel,
    char_cw_get_Handled, char_cw_put_Handled,
};

/* =========================================================================
 * PointerPointProperties, PointerPoint, PointerEventArgs
 * ========================================================================= */

struct pointer_props
{
    IPointerPointProperties IPointerPointProperties_iface;
    IPointerPointProperties2 IPointerPointProperties2_iface;
    LONG ref;
    boolean left_pressed;
    boolean right_pressed;
    boolean middle_pressed;
    boolean x1_pressed;
    boolean x2_pressed;
    INT32 wheel_delta;
    boolean horizontal_wheel;
    PointerUpdateKind update_kind;
    Point position;
};

static inline struct pointer_props *impl_from_IPointerPointProperties( IPointerPointProperties *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_props, IPointerPointProperties_iface );
}

static HRESULT WINAPI pprops_QueryInterface( IPointerPointProperties *iface, REFIID iid, void **out )
{
    struct pointer_props *impl = impl_from_IPointerPointProperties( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IPointerPointProperties ))
    {
        *out = &impl->IPointerPointProperties_iface;
        IPointerPointProperties_AddRef( &impl->IPointerPointProperties_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPointerPointProperties2 ))
    {
        *out = &impl->IPointerPointProperties2_iface;
        IPointerPointProperties2_AddRef( &impl->IPointerPointProperties2_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pprops_AddRef( IPointerPointProperties *iface )
{
    return InterlockedIncrement( &impl_from_IPointerPointProperties( iface )->ref );
}

static ULONG WINAPI pprops_Release( IPointerPointProperties *iface )
{
    struct pointer_props *impl = impl_from_IPointerPointProperties( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI pprops_GetIids( IPointerPointProperties *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IPointerPointProperties, IID_IPointerPointProperties2 };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI pprops_GetRuntimeClassName( IPointerPointProperties *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Input.PointerPointProperties", class_name );
}

static HRESULT WINAPI pprops_GetTrustLevel( IPointerPointProperties *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pprops_get_Pressure( IPointerPointProperties *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 0.5f;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsInverted( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsEraser( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI pprops_get_Orientation( IPointerPointProperties *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}
static HRESULT WINAPI pprops_get_XTilt( IPointerPointProperties *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}
static HRESULT WINAPI pprops_get_YTilt( IPointerPointProperties *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}
static HRESULT WINAPI pprops_get_Twist( IPointerPointProperties *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}
static HRESULT WINAPI pprops_get_ContactRect( IPointerPointProperties *iface, Rect *value )
{
    struct pointer_props *impl = impl_from_IPointerPointProperties( iface );
    if (!value) return E_POINTER;
    value->X = impl->position.X;
    value->Y = impl->position.Y;
    value->Width = 1.0f;
    value->Height = 1.0f;
    return S_OK;
}
static HRESULT WINAPI pprops_get_ContactRectRaw( IPointerPointProperties *iface, Rect *value )
{
    return pprops_get_ContactRect( iface, value );
}
static HRESULT WINAPI pprops_get_TouchConfidence( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsLeftButtonPressed( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->left_pressed;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsRightButtonPressed( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->right_pressed;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsMiddleButtonPressed( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->middle_pressed;
    return S_OK;
}
static HRESULT WINAPI pprops_get_MouseWheelDelta( IPointerPointProperties *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->wheel_delta;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsHorizontalMouseWheel( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->horizontal_wheel;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsPrimary( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsInRange( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsCanceled( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsBarrelButtonPressed( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsXButton1Pressed( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->x1_pressed;
    return S_OK;
}
static HRESULT WINAPI pprops_get_IsXButton2Pressed( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->x2_pressed;
    return S_OK;
}
static HRESULT WINAPI pprops_get_PointerUpdateKind( IPointerPointProperties *iface, PointerUpdateKind *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties( iface )->update_kind;
    return S_OK;
}
static HRESULT WINAPI pprops_HasUsage( IPointerPointProperties *iface, UINT32 usage_page, UINT32 usage_id, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI pprops_GetUsageValue( IPointerPointProperties *iface, UINT32 usage_page, UINT32 usage_id, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = 0;
    return S_OK;
}

static const struct IPointerPointPropertiesVtbl pointer_props_vtbl =
{
    pprops_QueryInterface, pprops_AddRef, pprops_Release,
    pprops_GetIids, pprops_GetRuntimeClassName, pprops_GetTrustLevel,
    pprops_get_Pressure, pprops_get_IsInverted, pprops_get_IsEraser,
    pprops_get_Orientation, pprops_get_XTilt, pprops_get_YTilt, pprops_get_Twist,
    pprops_get_ContactRect, pprops_get_ContactRectRaw, pprops_get_TouchConfidence,
    pprops_get_IsLeftButtonPressed, pprops_get_IsRightButtonPressed, pprops_get_IsMiddleButtonPressed,
    pprops_get_MouseWheelDelta, pprops_get_IsHorizontalMouseWheel, pprops_get_IsPrimary,
    pprops_get_IsInRange, pprops_get_IsCanceled, pprops_get_IsBarrelButtonPressed,
    pprops_get_IsXButton1Pressed, pprops_get_IsXButton2Pressed, pprops_get_PointerUpdateKind,
    pprops_HasUsage, pprops_GetUsageValue,
};

DEFINE_IINSPECTABLE( pprops2, IPointerPointProperties2, struct pointer_props, IPointerPointProperties_iface )
static HRESULT WINAPI pprops2_get_ZDistance( IPointerPointProperties2 *iface, IReference_FLOAT **value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static const struct IPointerPointProperties2Vtbl pointer_props2_vtbl =
{
    pprops2_QueryInterface, pprops2_AddRef, pprops2_Release,
    pprops2_GetIids, pprops2_GetRuntimeClassName, pprops2_GetTrustLevel,
    pprops2_get_ZDistance,
};

struct pointer_point
{
    IPointerPoint IPointerPoint_iface;
    LONG ref;
    Point position;
    UINT32 pointer_id;
    UINT32 frame_id;
    UINT64 timestamp;
    boolean is_in_contact;
    IPointerPointProperties *properties;
};

static inline struct pointer_point *impl_from_IPointerPoint( IPointerPoint *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_point, IPointerPoint_iface );
}

static HRESULT WINAPI ppoint_QueryInterface( IPointerPoint *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IPointerPoint ))
    {
        *out = iface;
        IPointerPoint_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ppoint_AddRef( IPointerPoint *iface )
{
    return InterlockedIncrement( &impl_from_IPointerPoint( iface )->ref );
}

static ULONG WINAPI ppoint_Release( IPointerPoint *iface )
{
    struct pointer_point *impl = impl_from_IPointerPoint( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->properties) IPointerPointProperties_Release( impl->properties );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ppoint_GetIids( IPointerPoint *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IPointerPoint };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI ppoint_GetRuntimeClassName( IPointerPoint *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Input.PointerPoint", class_name );
}

static HRESULT WINAPI ppoint_GetTrustLevel( IPointerPoint *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ppoint_get_PointerDevice( IPointerPoint *iface, __x_ABI_CWindows_CDevices_CInput_CIPointerDevice **value )
{
    if (!value) return E_POINTER;
    return pointer_device_create( PointerDeviceType_Mouse, value );
}

static HRESULT WINAPI ppoint_get_Position( IPointerPoint *iface, Point *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPoint( iface )->position;
    return S_OK;
}

static HRESULT WINAPI ppoint_get_RawPosition( IPointerPoint *iface, Point *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPoint( iface )->position;
    return S_OK;
}

static HRESULT WINAPI ppoint_get_pointer_id( IPointerPoint *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPoint( iface )->pointer_id;
    return S_OK;
}

static HRESULT WINAPI ppoint_get_FrameId( IPointerPoint *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPoint( iface )->frame_id;
    return S_OK;
}

static HRESULT WINAPI ppoint_get_Timestamp( IPointerPoint *iface, UINT64 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPoint( iface )->timestamp;
    return S_OK;
}

static HRESULT WINAPI ppoint_get_IsInContact( IPointerPoint *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPoint( iface )->is_in_contact;
    return S_OK;
}

static HRESULT WINAPI ppoint_get_Properties( IPointerPoint *iface, IPointerPointProperties **value )
{
    struct pointer_point *impl = impl_from_IPointerPoint( iface );
    if (!value) return E_POINTER;
    *value = impl->properties;
    if (*value) IPointerPointProperties_AddRef( *value );
    return S_OK;
}

static const struct IPointerPointVtbl pointer_point_vtbl =
{
    ppoint_QueryInterface, ppoint_AddRef, ppoint_Release,
    ppoint_GetIids, ppoint_GetRuntimeClassName, ppoint_GetTrustLevel,
    ppoint_get_PointerDevice, ppoint_get_Position, ppoint_get_RawPosition,
    ppoint_get_pointer_id, ppoint_get_FrameId, ppoint_get_Timestamp,
    ppoint_get_IsInContact, ppoint_get_Properties,
};

struct pointer_args
{
    IPointerEventArgs IPointerEventArgs_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;
    IPointerPoint *point;
    VirtualKeyModifiers modifiers;
    boolean handled;
};

static inline struct pointer_args *impl_from_IPointerEventArgs( IPointerEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_args, IPointerEventArgs_iface );
}

static HRESULT WINAPI ptr_args_QueryInterface( IPointerEventArgs *iface, REFIID iid, void **out )
{
    struct pointer_args *impl = impl_from_IPointerEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IPointerEventArgs ))
    {
        *out = &impl->IPointerEventArgs_iface;
        IPointerEventArgs_AddRef( &impl->IPointerEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ptr_args_AddRef( IPointerEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IPointerEventArgs( iface )->ref );
}

static ULONG WINAPI ptr_args_Release( IPointerEventArgs *iface )
{
    struct pointer_args *impl = impl_from_IPointerEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->point) IPointerPoint_Release( impl->point );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ptr_args_GetIids( IPointerEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IPointerEventArgs, IID_ICoreWindowEventArgs };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI ptr_args_GetRuntimeClassName( IPointerEventArgs *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.UI.Core.PointerEventArgs", class_name );
}

static HRESULT WINAPI ptr_args_GetTrustLevel( IPointerEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ptr_args_get_CurrentPoint( IPointerEventArgs *iface, IPointerPoint **value )
{
    struct pointer_args *impl = impl_from_IPointerEventArgs( iface );
    if (!value) return E_POINTER;
    *value = impl->point;
    if (*value) IPointerPoint_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ptr_args_get_KeyModifiers( IPointerEventArgs *iface, VirtualKeyModifiers *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerEventArgs( iface )->modifiers;
    return S_OK;
}

/* =========================================================================
 * PointerPoint IVector / IVectorView (for PointerEventArgs::GetIntermediatePoints)
 * ========================================================================= */
struct pointer_point_vec
{
    IVector_PointerPoint IVector_iface;
    IVectorView_PointerPoint IVectorView_iface;
    LONG ref;
    IPointerPoint **items;
    UINT32 count;
    UINT32 cap;
};

static inline struct pointer_point_vec *impl_from_IVector_PointerPoint( IVector_PointerPoint *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_point_vec, IVector_iface );
}

static inline struct pointer_point_vec *impl_from_IVectorView_PointerPoint( IVectorView_PointerPoint *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_point_vec, IVectorView_iface );
}

static HRESULT WINAPI ppv_QueryInterface( IVector_PointerPoint *iface, REFIID iid, void **out )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IVector_PointerPoint ))
    {
        *out = &impl->IVector_iface;
        IVector_PointerPoint_AddRef( &impl->IVector_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IVectorView_PointerPoint ))
    {
        *out = &impl->IVectorView_iface;
        IVectorView_PointerPoint_AddRef( &impl->IVectorView_iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI ppv_AddRef( IVector_PointerPoint *iface )
{
    return InterlockedIncrement( &impl_from_IVector_PointerPoint( iface )->ref );
}

static ULONG WINAPI ppv_Release( IVector_PointerPoint *iface )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IPointerPoint_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ppv_GetIids( IVector_PointerPoint *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IVector_PointerPoint, IID_IVectorView_PointerPoint };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI ppv_GetRuntimeClassName( IVector_PointerPoint *iface, HSTRING *class_name )
{
    return cw_create_class_name( L"Windows.Foundation.Collections.IVector`1<Windows.UI.Input.PointerPoint>", class_name );
}

static HRESULT WINAPI ppv_GetTrustLevel( IVector_PointerPoint *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ppv_GetAt( IVector_PointerPoint *iface, UINT32 index, IPointerPoint **value )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    if (!value) return E_POINTER;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *value = impl->items[index];
    if (*value) IPointerPoint_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ppv_get_Size( IVector_PointerPoint *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IVector_PointerPoint( iface )->count;
    return S_OK;
}

static HRESULT WINAPI ppv_GetView( IVector_PointerPoint *iface, IVectorView_PointerPoint **value )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    if (!value) return E_POINTER;
    *value = &impl->IVectorView_iface;
    IVectorView_PointerPoint_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ppv_IndexOf( IVector_PointerPoint *iface, IPointerPoint *element, UINT32 *index, BOOLEAN *found )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI ppv_SetAt( IVector_PointerPoint *iface, UINT32 index, IPointerPoint *value )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    if (index >= impl->count) return E_BOUNDS;
    if (value) IPointerPoint_AddRef( value );
    if (impl->items[index]) IPointerPoint_Release( impl->items[index] );
    impl->items[index] = value;
    return S_OK;
}

static HRESULT ppv_ensure_cap( struct pointer_point_vec *impl, UINT32 needed )
{
    UINT32 ncap;
    IPointerPoint **narr;
    if (needed <= impl->cap) return S_OK;
    ncap = impl->cap ? impl->cap * 2 : 4;
    while (ncap < needed) ncap *= 2;
    if (!(narr = realloc( impl->items, ncap * sizeof(*narr) ))) return E_OUTOFMEMORY;
    impl->items = narr;
    impl->cap = ncap;
    return S_OK;
}

static HRESULT WINAPI ppv_InsertAt( IVector_PointerPoint *iface, UINT32 index, IPointerPoint *value )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    HRESULT hr;
    if (index > impl->count) return E_BOUNDS;
    if (FAILED(hr = ppv_ensure_cap( impl, impl->count + 1 ))) return hr;
    if (index < impl->count)
        memmove( &impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(*impl->items) );
    impl->items[index] = value;
    if (value) IPointerPoint_AddRef( value );
    impl->count++;
    return S_OK;
}

static HRESULT WINAPI ppv_RemoveAt( IVector_PointerPoint *iface, UINT32 index )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    if (index >= impl->count) return E_BOUNDS;
    if (impl->items[index]) IPointerPoint_Release( impl->items[index] );
    if (index + 1 < impl->count)
        memmove( &impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(*impl->items) );
    impl->count--;
    return S_OK;
}

static HRESULT WINAPI ppv_Append( IVector_PointerPoint *iface, IPointerPoint *value )
{
    return ppv_InsertAt( iface, impl_from_IVector_PointerPoint( iface )->count, value );
}

static HRESULT WINAPI ppv_RemoveAtEnd( IVector_PointerPoint *iface )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    if (!impl->count) return E_BOUNDS;
    return ppv_RemoveAt( iface, impl->count - 1 );
}

static HRESULT WINAPI ppv_Clear( IVector_PointerPoint *iface )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    UINT32 i;
    for (i = 0; i < impl->count; i++)
        if (impl->items[i]) IPointerPoint_Release( impl->items[i] );
    impl->count = 0;
    return S_OK;
}

static HRESULT WINAPI ppv_GetMany( IVector_PointerPoint *iface, UINT32 start_index, UINT32 items_size,
                                   IPointerPoint **items, UINT32 *value )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    UINT32 n = 0, i;
    if (!value) return E_POINTER;
    *value = 0;
    if (start_index >= impl->count || !items_size || !items) return S_OK;
    n = impl->count - start_index;
    if (n > items_size) n = items_size;
    for (i = 0; i < n; i++)
    {
        items[i] = impl->items[start_index + i];
        if (items[i]) IPointerPoint_AddRef( items[i] );
    }
    *value = n;
    return S_OK;
}

static HRESULT WINAPI ppv_ReplaceAll( IVector_PointerPoint *iface, UINT32 count, IPointerPoint **items )
{
    struct pointer_point_vec *impl = impl_from_IVector_PointerPoint( iface );
    UINT32 i;
    HRESULT hr;
    ppv_Clear( iface );
    if (!count) return S_OK;
    if (!items) return E_POINTER;
    if (FAILED(hr = ppv_ensure_cap( impl, count ))) return hr;
    for (i = 0; i < count; i++)
    {
        impl->items[i] = items[i];
        if (items[i]) IPointerPoint_AddRef( items[i] );
    }
    impl->count = count;
    return S_OK;
}

static const IVector_PointerPointVtbl ppv_vtbl =
{
    ppv_QueryInterface, ppv_AddRef, ppv_Release,
    ppv_GetIids, ppv_GetRuntimeClassName, ppv_GetTrustLevel,
    ppv_GetAt, ppv_get_Size, ppv_GetView, ppv_IndexOf,
    ppv_SetAt, ppv_InsertAt, ppv_RemoveAt, ppv_Append,
    ppv_RemoveAtEnd, ppv_Clear, ppv_GetMany, ppv_ReplaceAll,
};

static HRESULT WINAPI ppvv_QueryInterface( IVectorView_PointerPoint *iface, REFIID iid, void **out )
{
    return ppv_QueryInterface( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, iid, out );
}
static ULONG WINAPI ppvv_AddRef( IVectorView_PointerPoint *iface )
{
    return ppv_AddRef( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface );
}
static ULONG WINAPI ppvv_Release( IVectorView_PointerPoint *iface )
{
    return ppv_Release( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface );
}
static HRESULT WINAPI ppvv_GetIids( IVectorView_PointerPoint *iface, ULONG *iid_count, IID **iids )
{
    return ppv_GetIids( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, iid_count, iids );
}
static HRESULT WINAPI ppvv_GetRuntimeClassName( IVectorView_PointerPoint *iface, HSTRING *class_name )
{
    return ppv_GetRuntimeClassName( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, class_name );
}
static HRESULT WINAPI ppvv_GetTrustLevel( IVectorView_PointerPoint *iface, TrustLevel *trust_level )
{
    return ppv_GetTrustLevel( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, trust_level );
}
static HRESULT WINAPI ppvv_GetAt( IVectorView_PointerPoint *iface, UINT32 index, IPointerPoint **value )
{
    return ppv_GetAt( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, index, value );
}
static HRESULT WINAPI ppvv_get_Size( IVectorView_PointerPoint *iface, UINT32 *value )
{
    return ppv_get_Size( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, value );
}
static HRESULT WINAPI ppvv_IndexOf( IVectorView_PointerPoint *iface, IPointerPoint *element, UINT32 *index, BOOLEAN *found )
{
    return ppv_IndexOf( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, element, index, found );
}
static HRESULT WINAPI ppvv_GetMany( IVectorView_PointerPoint *iface, UINT32 start_index, UINT32 items_size,
                                    IPointerPoint **items, UINT32 *value )
{
    return ppv_GetMany( &impl_from_IVectorView_PointerPoint( iface )->IVector_iface, start_index, items_size, items, value );
}

static const IVectorView_PointerPointVtbl ppvv_vtbl =
{
    ppvv_QueryInterface, ppvv_AddRef, ppvv_Release,
    ppvv_GetIids, ppvv_GetRuntimeClassName, ppvv_GetTrustLevel,
    ppvv_GetAt, ppvv_get_Size, ppvv_IndexOf, ppvv_GetMany,
};

static HRESULT WINAPI ptr_args_GetIntermediatePoints( IPointerEventArgs *iface, IVector_PointerPoint **value )
{
    struct pointer_args *impl = impl_from_IPointerEventArgs( iface );
    struct pointer_point_vec *vec;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(vec = calloc( 1, sizeof(*vec) ))) return E_OUTOFMEMORY;
    vec->IVector_iface.lpVtbl = &ppv_vtbl;
    vec->IVectorView_iface.lpVtbl = &ppvv_vtbl;
    vec->ref = 1;
    if (impl->point)
    {
        if (FAILED(ppv_Append( &vec->IVector_iface, impl->point )))
        {
            IVector_PointerPoint_Release( &vec->IVector_iface );
            return E_OUTOFMEMORY;
        }
    }
    *value = &vec->IVector_iface;
    return S_OK;
}

static const struct IPointerEventArgsVtbl ptr_args_vtbl =
{
    ptr_args_QueryInterface, ptr_args_AddRef, ptr_args_Release,
    ptr_args_GetIids, ptr_args_GetRuntimeClassName, ptr_args_GetTrustLevel,
    ptr_args_get_CurrentPoint, ptr_args_get_KeyModifiers, ptr_args_GetIntermediatePoints,
};

DEFINE_IINSPECTABLE_( ptr_cw, ICoreWindowEventArgs, struct pointer_args, impl_from_ptr_cw,
                      ICoreWindowEventArgs_iface, &impl->IPointerEventArgs_iface )
static HRESULT WINAPI ptr_cw_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ptr_cw( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI ptr_cw_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_ptr_cw( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}
static const struct ICoreWindowEventArgsVtbl ptr_cw_vtbl =
{
    ptr_cw_QueryInterface, ptr_cw_AddRef, ptr_cw_Release,
    ptr_cw_GetIids, ptr_cw_GetRuntimeClassName, ptr_cw_GetTrustLevel,
    ptr_cw_get_Handled, ptr_cw_put_Handled,
};

/* =========================================================================
 * CoreWindow Instance
 * ========================================================================= */

enum cw_event_kind
{
    CW_EVT_ACTIVATED = 0,
    CW_EVT_AUTOMATION,
    CW_EVT_CHAR_RECEIVED,
    CW_EVT_CLOSED,
    CW_EVT_INPUT_ENABLED,
    CW_EVT_KEY_DOWN,
    CW_EVT_KEY_UP,
    CW_EVT_POINTER_CAPTURE_LOST,
    CW_EVT_POINTER_ENTERED,
    CW_EVT_POINTER_EXITED,
    CW_EVT_POINTER_MOVED,
    CW_EVT_POINTER_PRESSED,
    CW_EVT_POINTER_RELEASED,
    CW_EVT_TOUCH_HIT_TESTING,
    CW_EVT_POINTER_WHEEL,
    CW_EVT_SIZE_CHANGED,
    CW_EVT_VISIBILITY_CHANGED,
    CW_EVT_CLOSEST_BOUNDS,
    CW_EVT_RESIZE_STARTED,
    CW_EVT_RESIZE_COMPLETED,
    CW_EVT_POINTER_ROUTED_AWAY,
    CW_EVT_POINTER_ROUTED_TO,
    CW_EVT_POINTER_ROUTED_RELEASED,
    CW_EVT_COUNT
};

struct cw_event_entry
{
    struct list entry;
    EventRegistrationToken token;
    IUnknown *handler;
};

typedef HRESULT (STDMETHODCALLTYPE *cw_typed_handler_invoke_fn)( IUnknown *handler, ICoreWindow *sender, IInspectable *args );

struct cw_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IUnknown *target;
};

static inline struct cw_weak_ref *cwwr_from( IWeakReference *i )
{ return CONTAINING_RECORD( i, struct cw_weak_ref, IWeakReference_iface ); }
static HRESULT WINAPI cwwr_QI( IWeakReference *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IWeakReference ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = i; IWeakReference_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cwwr_AddRef( IWeakReference *i ) { return InterlockedIncrement( &cwwr_from( i )->ref ); }
static ULONG WINAPI cwwr_Release( IWeakReference *i )
{ struct cw_weak_ref *w = cwwr_from( i ); ULONG ref = InterlockedDecrement( &w->ref ); if (!ref) free( w ); return ref; }
static HRESULT WINAPI cwwr_Resolve( IWeakReference *i, REFIID r, IInspectable **o )
{
    struct cw_weak_ref *w = cwwr_from( i );
    HRESULT hr = S_OK;
    if (!o) return E_POINTER;
    *o = NULL;
    AcquireSRWLockShared( &w->lock );
    if (w->target)
    {
        hr = IUnknown_QueryInterface( w->target, r, (void **)o );
        if (hr == E_NOINTERFACE) hr = S_OK;
    }
    ReleaseSRWLockShared( &w->lock );
    return hr;
}
static const IWeakReferenceVtbl cwwr_vtbl = { cwwr_QI, cwwr_AddRef, cwwr_Release, cwwr_Resolve };

struct core_window
{
    ICoreWindow ICoreWindow_iface;
    ICoreWindow2 ICoreWindow2_iface;
    ICoreWindow3 ICoreWindow3_iface;
    ICoreWindow4 ICoreWindow4_iface;
    ICoreWindow5 ICoreWindow5_iface;
    ICoreWindowWithContext ICoreWindowWithContext_iface;
    ICorePointerRedirector ICorePointerRedirector_iface;
    ICoreWindowInterop ICoreWindowInterop_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct cw_weak_ref *weak_ref;
    LONG ref;

    CRITICAL_SECTION cs;
    DWORD owner_tid;
    HWND hwnd;
    HWND reg_hwnd;
    BOOL in_registry;
    struct list registry_entry;
    struct core_dispatcher *dispatcher;
    IDispatcherQueue *dispatcher_queue;
    IPropertySet *custom_properties;
    ICoreCursor *pointer_cursor;
    IUIContext *ui_context;

    CoreWindowFlowDirection flow_direction;
    CoreWindowActivationMode activation_mode;
    boolean is_input_enabled;
    boolean message_handled;
    BOOL mouse_inside;
    BOOL pointer_captured;
    BOOL minimized;
    BOOL closing;
    BOOL in_activate;
    BOOL activate_saw_wm_activate;
    BOOL activate_saw_wm_show;
    Point last_pointer_pos;
    UINT32 frame_counter;

    struct list events[CW_EVT_COUNT];
    INT64 next_token;
};

static CRITICAL_SECTION cw_registry_cs;
static CRITICAL_SECTION_DEBUG cw_registry_cs_debug =
{
    0, 0, &cw_registry_cs,
    { &cw_registry_cs_debug.ProcessLocksList, &cw_registry_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": cw_registry_cs") }
};
static CRITICAL_SECTION cw_registry_cs = { &cw_registry_cs_debug, -1, 0, 0, 0, 0 };
static struct list cw_active_list = LIST_INIT( cw_active_list );

static BOOL cw_try_addref( LONG *ref )
{
    LONG cur = *ref;
    while (cur > 0)
    {
        LONG prev = InterlockedCompareExchange( ref, cur + 1, cur );
        if (prev == cur) return TRUE;
        cur = prev;
    }
    return FALSE;
}

static void cw_registry_add( struct core_window *cw, HWND hwnd )
{
    EnterCriticalSection( &cw_registry_cs );
    cw->reg_hwnd = hwnd;
    cw->in_registry = TRUE;
    list_add_tail( &cw_active_list, &cw->registry_entry );
    LeaveCriticalSection( &cw_registry_cs );
}

static void cw_registry_clear_hwnd( struct core_window *cw )
{
    EnterCriticalSection( &cw_registry_cs );
    cw->reg_hwnd = NULL;
    LeaveCriticalSection( &cw_registry_cs );
}

static void cw_registry_remove( struct core_window *cw )
{
    EnterCriticalSection( &cw_registry_cs );
    if (cw->in_registry)
    {
        list_remove( &cw->registry_entry );
        cw->in_registry = FALSE;
    }
    cw->reg_hwnd = NULL;
    LeaveCriticalSection( &cw_registry_cs );
}

static struct core_window *cw_lookup_by_tid( DWORD tid )
{
    struct core_window *cw;

    EnterCriticalSection( &cw_registry_cs );
    LIST_FOR_EACH_ENTRY( cw, &cw_active_list, struct core_window, registry_entry )
    {
        if (cw->owner_tid == tid && cw->reg_hwnd && cw_try_addref( &cw->ref ))
        {
            LeaveCriticalSection( &cw_registry_cs );
            return cw;
        }
    }
    LeaveCriticalSection( &cw_registry_cs );
    return NULL;
}

static struct core_window *cw_lookup_by_hwnd( HWND hwnd )
{
    struct core_window *cw;

    if (!hwnd) return NULL;
    EnterCriticalSection( &cw_registry_cs );
    LIST_FOR_EACH_ENTRY( cw, &cw_active_list, struct core_window, registry_entry )
    {
        if (cw->reg_hwnd == hwnd && cw_try_addref( &cw->ref ))
        {
            LeaveCriticalSection( &cw_registry_cs );
            return cw;
        }
    }
    LeaveCriticalSection( &cw_registry_cs );
    return NULL;
}

static HRESULT cw_add_event( struct core_window *cw, enum cw_event_kind kind, IUnknown *handler,
                             EventRegistrationToken *cookie )
{
    struct cw_event_entry *entry;

    if (!handler) return E_INVALIDARG;
    if (!cookie) return E_POINTER;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    IUnknown_AddRef( handler );

    EnterCriticalSection( &cw->cs );
    entry->token.value = ++cw->next_token;
    list_add_tail( &cw->events[kind], &entry->entry );
    *cookie = entry->token;
    LeaveCriticalSection( &cw->cs );
    return S_OK;
}

static HRESULT cw_remove_event( struct core_window *cw, enum cw_event_kind kind, EventRegistrationToken cookie )
{
    struct cw_event_entry *entry;
    IUnknown *removed = NULL;

    EnterCriticalSection( &cw->cs );
    LIST_FOR_EACH_ENTRY( entry, &cw->events[kind], struct cw_event_entry, entry )
    {
        if (entry->token.value == cookie.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    LeaveCriticalSection( &cw->cs );

    if (removed) IUnknown_Release( removed );
    return S_OK;
}

static void cw_fire_event( struct core_window *cw, enum cw_event_kind kind, IInspectable *args )
{
    struct cw_event_entry *entry;
    IUnknown **handlers = NULL;
    size_t count = 0, i = 0;

    EnterCriticalSection( &cw->cs );
    LIST_FOR_EACH_ENTRY( entry, &cw->events[kind], struct cw_event_entry, entry )
        count++;
    if (count && (handlers = malloc( count * sizeof(*handlers) )))
    {
        LIST_FOR_EACH_ENTRY( entry, &cw->events[kind], struct cw_event_entry, entry )
        {
            IUnknown_AddRef( entry->handler );
            handlers[i++] = entry->handler;
        }
    }
    else
    {
        count = 0;
    }
    LeaveCriticalSection( &cw->cs );

    for (i = 0; i < count; i++)
    {
        ITypedEventHandler_CoreWindow_IInspectable *h = (ITypedEventHandler_CoreWindow_IInspectable *)handlers[i];
        ITypedEventHandler_CoreWindow_IInspectable_Invoke( h, &cw->ICoreWindow_iface, args );
        IUnknown_Release( handlers[i] );
    }
    free( handlers );
}

static CorePhysicalKeyStatus cw_decode_key_status( LPARAM lparam, BOOL is_keyup )
{
    CorePhysicalKeyStatus st;
    st.RepeatCount   = (UINT32)(lparam & 0xFFFF);
    st.ScanCode      = (UINT32)((lparam >> 16) & 0xFF);
    st.IsExtendedKey = (lparam & (1U << 24)) ? TRUE : FALSE;
    st.IsMenuKeyDown = (lparam & (1U << 29)) ? TRUE : FALSE;
    st.WasKeyDown    = (lparam & (1U << 30)) ? TRUE : FALSE;
    st.IsKeyReleased = ((lparam & (1U << 31)) || is_keyup) ? TRUE : FALSE;
    return st;
}

static VirtualKeyModifiers cw_get_key_modifiers( void )
{
    UINT32 mod = VirtualKeyModifiers_None;
    if (GetKeyState( VK_CONTROL ) < 0) mod |= VirtualKeyModifiers_Control;
    if (GetKeyState( VK_MENU ) < 0)    mod |= VirtualKeyModifiers_Menu;
    if (GetKeyState( VK_SHIFT ) < 0)   mod |= VirtualKeyModifiers_Shift;
    if (GetKeyState( VK_LWIN ) < 0 || GetKeyState( VK_RWIN ) < 0) mod |= VirtualKeyModifiers_Windows;
    return (VirtualKeyModifiers)mod;
}

static IPointerEventArgs *cw_create_pointer_args( struct core_window *cw, Point pos, boolean in_contact,
                                                  WPARAM wparam, INT32 wheel_delta, boolean horiz_wheel,
                                                  PointerUpdateKind update_kind )
{
    struct pointer_props *props;
    struct pointer_point *pt;
    struct pointer_args *args;

    if (!(props = calloc( 1, sizeof(*props) ))) return NULL;
    props->IPointerPointProperties_iface.lpVtbl = &pointer_props_vtbl;
    props->IPointerPointProperties2_iface.lpVtbl = &pointer_props2_vtbl;
    props->ref = 1;
    props->left_pressed   = (wparam & MK_LBUTTON) || update_kind == PointerUpdateKind_LeftButtonPressed ? TRUE : FALSE;
    props->right_pressed  = (wparam & MK_RBUTTON) || update_kind == PointerUpdateKind_RightButtonPressed ? TRUE : FALSE;
    props->middle_pressed = (wparam & MK_MBUTTON) || update_kind == PointerUpdateKind_MiddleButtonPressed ? TRUE : FALSE;
    props->x1_pressed     = (wparam & MK_XBUTTON1) || update_kind == PointerUpdateKind_XButton1Pressed ? TRUE : FALSE;
    props->x2_pressed     = (wparam & MK_XBUTTON2) || update_kind == PointerUpdateKind_XButton2Pressed ? TRUE : FALSE;
    props->wheel_delta    = wheel_delta;
    props->horizontal_wheel = horiz_wheel;
    props->update_kind    = update_kind;
    props->position       = pos;

    if (!(pt = calloc( 1, sizeof(*pt) )))
    {
        IPointerPointProperties_Release( &props->IPointerPointProperties_iface );
        return NULL;
    }
    pt->IPointerPoint_iface.lpVtbl = &pointer_point_vtbl;
    pt->ref = 1;
    pt->position = pos;
    pt->pointer_id = 1;
    pt->frame_id = ++cw->frame_counter;
    pt->timestamp = (UINT64)GetTickCount64() * 1000;
    pt->is_in_contact = in_contact;
    pt->properties = &props->IPointerPointProperties_iface;

    if (!(args = calloc( 1, sizeof(*args) )))
    {
        IPointerPoint_Release( &pt->IPointerPoint_iface );
        return NULL;
    }
    args->IPointerEventArgs_iface.lpVtbl = &ptr_args_vtbl;
    args->ICoreWindowEventArgs_iface.lpVtbl = &ptr_cw_vtbl;
    args->ref = 1;
    args->point = &pt->IPointerPoint_iface;
    args->modifiers = cw_get_key_modifiers();
    return &args->IPointerEventArgs_iface;
}

static void cw_fire_activated( struct core_window *cw, CoreWindowActivationState state )
{
    struct activated_args *args;

    if (!(args = calloc( 1, sizeof(*args) ))) return;
    args->IWindowActivatedEventArgs_iface.lpVtbl = &act_args_vtbl;
    args->ICoreWindowEventArgs_iface.lpVtbl = &act_cw_vtbl;
    args->ref = 1;
    args->state = state;
    cw_fire_event( cw, CW_EVT_ACTIVATED, (IInspectable *)&args->IWindowActivatedEventArgs_iface );
    IWindowActivatedEventArgs_Release( &args->IWindowActivatedEventArgs_iface );
}

static void cw_fire_visibility( struct core_window *cw, boolean visible )
{
    struct vis_args *args;

    if (!(args = calloc( 1, sizeof(*args) ))) return;
    args->IVisibilityChangedEventArgs_iface.lpVtbl = &vis_args_vtbl;
    args->ICoreWindowEventArgs_iface.lpVtbl = &vis_cw_vtbl;
    args->ref = 1;
    args->visible = visible;
    cw_fire_event( cw, CW_EVT_VISIBILITY_CHANGED, (IInspectable *)&args->IVisibilityChangedEventArgs_iface );
    IVisibilityChangedEventArgs_Release( &args->IVisibilityChangedEventArgs_iface );
}

static void cw_fire_size_changed( struct core_window *cw, FLOAT width, FLOAT height )
{
    struct size_args *args;

    if (!(args = calloc( 1, sizeof(*args) ))) return;
    args->IWindowSizeChangedEventArgs_iface.lpVtbl = &size_args_vtbl;
    args->ICoreWindowEventArgs_iface.lpVtbl = &size_cw_vtbl;
    args->ref = 1;
    args->size.Width = width;
    args->size.Height = height;
    cw_fire_event( cw, CW_EVT_SIZE_CHANGED, (IInspectable *)&args->IWindowSizeChangedEventArgs_iface );
    IWindowSizeChangedEventArgs_Release( &args->IWindowSizeChangedEventArgs_iface );
}

static Point cw_lparam_to_dips( HWND hwnd, LPARAM lparam, BOOL screen_coords )
{
    UINT dpi = cw_get_dpi( hwnd );
    POINT pt;
    Point dip;

    pt.x = (short)LOWORD( lparam );
    pt.y = (short)HIWORD( lparam );
    if (screen_coords) ScreenToClient( hwnd, &pt );
    dip.X = (FLOAT)pt.x * 96.0f / (FLOAT)dpi;
    dip.Y = (FLOAT)pt.y * 96.0f / (FLOAT)dpi;
    return dip;
}

static LRESULT CALLBACK cw_wnd_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    struct core_window *cw;
    LRESULT res = 0;

    if (msg == WM_CREATE)
    {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lparam;
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams );
        return 0;
    }

    cw = cw_lookup_by_hwnd( hwnd );
    if (!cw)
    {
        if (msg == WM_CLOSE)
        {
            DestroyWindow( hwnd );
            return 0;
        }
        if (msg == WM_NCDESTROY)
        {
            SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
            return 0;
        }
        return DefWindowProcW( hwnd, msg, wparam, lparam );
    }

    cw->message_handled = FALSE;

    switch (msg)
    {
    case WM_CW_DISPATCH_WORK:
        core_dispatcher_process_pending( cw->dispatcher );
        break;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN:
    {
        Point pos = cw_lparam_to_dips( hwnd, lparam, FALSE );
        PointerUpdateKind kind = PointerUpdateKind_LeftButtonPressed;
        IPointerEventArgs *args;

        if (msg == WM_RBUTTONDOWN) kind = PointerUpdateKind_RightButtonPressed;
        else if (msg == WM_MBUTTONDOWN) kind = PointerUpdateKind_MiddleButtonPressed;
        else if (msg == WM_XBUTTONDOWN)
            kind = (HIWORD(wparam) == XBUTTON1) ? PointerUpdateKind_XButton1Pressed : PointerUpdateKind_XButton2Pressed;

        cw->last_pointer_pos = pos;
        if ((args = cw_create_pointer_args( cw, pos, TRUE, wparam, 0, FALSE, kind )))
        {
            cw_fire_event( cw, CW_EVT_POINTER_PRESSED, (IInspectable *)args );
            IPointerEventArgs_Release( args );
        }
        break;
    }

    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    case WM_XBUTTONUP:
    {
        Point pos = cw_lparam_to_dips( hwnd, lparam, FALSE );
        PointerUpdateKind kind = PointerUpdateKind_LeftButtonReleased;
        IPointerEventArgs *args;

        if (msg == WM_RBUTTONUP) kind = PointerUpdateKind_RightButtonReleased;
        else if (msg == WM_MBUTTONUP) kind = PointerUpdateKind_MiddleButtonReleased;
        else if (msg == WM_XBUTTONUP)
            kind = (HIWORD(wparam) == XBUTTON1) ? PointerUpdateKind_XButton1Released : PointerUpdateKind_XButton2Released;

        cw->last_pointer_pos = pos;
        if ((args = cw_create_pointer_args( cw, pos, FALSE, wparam, 0, FALSE, kind )))
        {
            cw_fire_event( cw, CW_EVT_POINTER_RELEASED, (IInspectable *)args );
            IPointerEventArgs_Release( args );
        }
        break;
    }

    case WM_MOUSEMOVE:
    {
        Point pos = cw_lparam_to_dips( hwnd, lparam, FALSE );
        boolean in_contact = (wparam & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2)) ? TRUE : FALSE;
        IPointerEventArgs *args;

        cw->last_pointer_pos = pos;
        if (!cw->mouse_inside)
        {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            cw->mouse_inside = TRUE;
            TrackMouseEvent( &tme );
            if ((args = cw_create_pointer_args( cw, pos, in_contact, wparam, 0, FALSE, PointerUpdateKind_Other )))
            {
                cw_fire_event( cw, CW_EVT_POINTER_ENTERED, (IInspectable *)args );
                IPointerEventArgs_Release( args );
            }
        }
        if ((args = cw_create_pointer_args( cw, pos, in_contact, wparam, 0, FALSE, PointerUpdateKind_Other )))
        {
            cw_fire_event( cw, CW_EVT_POINTER_MOVED, (IInspectable *)args );
            IPointerEventArgs_Release( args );
        }
        break;
    }

    case WM_MOUSELEAVE:
    {
        IPointerEventArgs *args;
        cw->mouse_inside = FALSE;
        if ((args = cw_create_pointer_args( cw, cw->last_pointer_pos, FALSE, 0, 0, FALSE, PointerUpdateKind_Other )))
        {
            cw_fire_event( cw, CW_EVT_POINTER_EXITED, (IInspectable *)args );
            IPointerEventArgs_Release( args );
        }
        break;
    }

    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    {
        Point pos = cw_lparam_to_dips( hwnd, lparam, TRUE );
        INT32 delta = GET_WHEEL_DELTA_WPARAM( wparam );
        boolean horiz = (msg == WM_MOUSEHWHEEL) ? TRUE : FALSE;
        IPointerEventArgs *args;

        cw->last_pointer_pos = pos;
        if ((args = cw_create_pointer_args( cw, pos, FALSE, LOWORD(wparam), delta, horiz, PointerUpdateKind_Other )))
        {
            cw_fire_event( cw, CW_EVT_POINTER_WHEEL, (IInspectable *)args );
            IPointerEventArgs_Release( args );
        }
        break;
    }

    case WM_CAPTURECHANGED:
    {
        if (cw->pointer_captured)
        {
            IPointerEventArgs *args;
            cw->pointer_captured = FALSE;
            if ((args = cw_create_pointer_args( cw, cw->last_pointer_pos, FALSE, 0, 0, FALSE, PointerUpdateKind_Other )))
            {
                cw_fire_event( cw, CW_EVT_POINTER_CAPTURE_LOST, (IInspectable *)args );
                IPointerEventArgs_Release( args );
            }
        }
        break;
    }

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP:
    {
        BOOL is_up = (msg == WM_KEYUP || msg == WM_SYSKEYUP);
        BOOL is_sys = (msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP);
        CorePhysicalKeyStatus st = cw_decode_key_status( lparam, is_up );
        struct key_args *args;
        CoreAcceleratorKeyEventType accel_type;

        if ((args = calloc( 1, sizeof(*args) )))
        {
            args->IKeyEventArgs_iface.lpVtbl = &key_args_vtbl;
            args->IKeyEventArgs2_iface.lpVtbl = &key_args2_vtbl;
            args->ICoreWindowEventArgs_iface.lpVtbl = &key_cw_vtbl;
            args->ref = 1;
            args->virtual_key = (VirtualKey)wparam;
            args->status = st;
            cw_fire_event( cw, is_up ? CW_EVT_KEY_UP : CW_EVT_KEY_DOWN, (IInspectable *)&args->IKeyEventArgs_iface );
            IKeyEventArgs_Release( &args->IKeyEventArgs_iface );
        }

        if (is_sys)
            accel_type = is_up ? CoreAcceleratorKeyEventType_SystemKeyUp : CoreAcceleratorKeyEventType_SystemKeyDown;
        else
            accel_type = is_up ? CoreAcceleratorKeyEventType_KeyUp : CoreAcceleratorKeyEventType_KeyDown;
        core_dispatcher_fire_accelerator_key( cw->dispatcher, accel_type, (VirtualKey)wparam, &st );
        if (is_sys) res = DefWindowProcW( hwnd, msg, wparam, lparam );
        break;
    }

    case WM_CHAR:
    case WM_SYSCHAR:
    {
        CorePhysicalKeyStatus st = cw_decode_key_status( lparam, FALSE );
        struct char_args *args;

        if ((args = calloc( 1, sizeof(*args) )))
        {
            args->ICharacterReceivedEventArgs_iface.lpVtbl = &char_args_vtbl;
            args->ICoreWindowEventArgs_iface.lpVtbl = &char_cw_vtbl;
            args->ref = 1;
            args->key_code = (UINT32)wparam;
            args->status = st;
            cw_fire_event( cw, CW_EVT_CHAR_RECEIVED, (IInspectable *)&args->ICharacterReceivedEventArgs_iface );
            ICharacterReceivedEventArgs_Release( &args->ICharacterReceivedEventArgs_iface );
        }
        core_dispatcher_fire_accelerator_key( cw->dispatcher,
                                              msg == WM_SYSCHAR ? CoreAcceleratorKeyEventType_SystemCharacter
                                                                : CoreAcceleratorKeyEventType_Character,
                                              (VirtualKey)wparam, &st );
        break;
    }

    case WM_SIZE:
    {
        UINT dpi = cw_get_dpi( hwnd );
        if (wparam == SIZE_MINIMIZED)
        {
            cw->minimized = TRUE;
            cw_fire_size_changed( cw, 0.0f, 0.0f );
            cw_fire_visibility( cw, FALSE );
        }
        else
        {
            FLOAT w = (FLOAT)LOWORD( lparam ) * 96.0f / (FLOAT)dpi;
            FLOAT h = (FLOAT)HIWORD( lparam ) * 96.0f / (FLOAT)dpi;
            cw_fire_size_changed( cw, w, h );
            if (cw->minimized)
            {
                cw->minimized = FALSE;
                cw_fire_visibility( cw, TRUE );
            }
        }
        break;
    }

    case WM_ENTERSIZEMOVE:
        cw_fire_event( cw, CW_EVT_RESIZE_STARTED, NULL );
        break;

    case WM_EXITSIZEMOVE:
        cw_fire_event( cw, CW_EVT_RESIZE_COMPLETED, NULL );
        break;

    case WM_DPICHANGED:
    {
        const RECT *suggested = (const RECT *)lparam;
        RECT rc;
        UINT dpi = HIWORD( wparam );
        if (suggested)
        {
            SetWindowPos( hwnd, NULL, suggested->left, suggested->top,
                          suggested->right - suggested->left, suggested->bottom - suggested->top,
                          SWP_NOZORDER | SWP_NOACTIVATE );
        }
        if (!dpi) dpi = cw_get_dpi( hwnd );
        if (GetClientRect( hwnd, &rc ))
        {
            cw_fire_size_changed( cw,
                                  (FLOAT)(rc.right - rc.left) * 96.0f / (FLOAT)dpi,
                                  (FLOAT)(rc.bottom - rc.top) * 96.0f / (FLOAT)dpi );
        }
        break;
    }

    case WM_ACTIVATE:
    {
        WORD active = LOWORD( wparam );
        CoreWindowActivationState state;

        if (active == WA_INACTIVE)
        {
            state = CoreWindowActivationState_Deactivated;
            cw->activation_mode = CoreWindowActivationMode_Deactivated;
        }
        else if (active == WA_CLICKACTIVE)
        {
            state = CoreWindowActivationState_PointerActivated;
            cw->activation_mode = CoreWindowActivationMode_ActivatedInForeground;
        }
        else
        {
            state = CoreWindowActivationState_CodeActivated;
            cw->activation_mode = CoreWindowActivationMode_ActivatedInForeground;
        }

        if (cw->in_activate) cw->activate_saw_wm_activate = TRUE;
        cw_fire_activated( cw, state );
        break;
    }

    case WM_SHOWWINDOW:
        if (cw->in_activate) cw->activate_saw_wm_show = TRUE;
        if (wparam) cw->minimized = FALSE;
        cw_fire_visibility( cw, wparam ? TRUE : FALSE );
        break;

    case WM_SETCURSOR:
        if (LOWORD( lparam ) == HTCLIENT)
        {
            ICoreCursor *cursor;

            EnterCriticalSection( &cw->cs );
            cursor = cw->pointer_cursor;
            if (cursor) ICoreCursor_AddRef( cursor );
            LeaveCriticalSection( &cw->cs );

            SetCursor( core_cursor_get_hcursor( cursor ) );
            if (cursor) ICoreCursor_Release( cursor );
            res = TRUE;
        }
        else
        {
            res = DefWindowProcW( hwnd, msg, wparam, lparam );
        }
        break;

    case WM_CLOSE:
    {
        struct cw_event_args *args;

        if (!cw->closing)
        {
            cw->closing = TRUE;
            if ((args = calloc( 1, sizeof(*args) )))
            {
                args->ICoreWindowEventArgs_iface.lpVtbl = &cw_event_args_vtbl;
                args->ref = 1;
                cw_fire_event( cw, CW_EVT_CLOSED, (IInspectable *)&args->ICoreWindowEventArgs_iface );
                ICoreWindowEventArgs_Release( &args->ICoreWindowEventArgs_iface );
            }
            core_dispatcher_stop( cw->dispatcher );
            DestroyWindow( hwnd );
        }
        break;
    }

    case WM_NCDESTROY:
        cw_registry_clear_hwnd( cw );
        if (TlsGetValue( cw_tls_index ) == cw)
            TlsSetValue( cw_tls_index, NULL );
        cw->hwnd = NULL;
        core_dispatcher_set_hwnd( cw->dispatcher, NULL );
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
        break;

    default:
        res = DefWindowProcW( hwnd, msg, wparam, lparam );
        break;
    }

    ICoreWindow_Release( &cw->ICoreWindow_iface );
    return res;
}

static BOOL CALLBACK register_cw_wnd_class( INIT_ONCE *once, void *param, void **ctx )
{
    WNDCLASSEXW wc = { sizeof(wc) };

    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = cw_wnd_proc;
    wc.hInstance = windows_ui_hinst;
    wc.hCursor = LoadCursorW( NULL, (const WCHAR *)IDC_ARROW );
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = cw_wnd_class;

    if (!RegisterClassExW( &wc ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return FALSE;
    return TRUE;
}

static inline struct core_window *impl_from_ICoreWindow( ICoreWindow *iface )
{
    return CONTAINING_RECORD( iface, struct core_window, ICoreWindow_iface );
}

static HRESULT WINAPI cw_QueryInterface( ICoreWindow *iface, REFIID iid, void **out )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICoreWindow ))
    {
        *out = &impl->ICoreWindow_iface;
        ICoreWindow_AddRef( &impl->ICoreWindow_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindow2 ))
    {
        *out = &impl->ICoreWindow2_iface;
        ICoreWindow2_AddRef( &impl->ICoreWindow2_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindow3 ))
    {
        *out = &impl->ICoreWindow3_iface;
        ICoreWindow3_AddRef( &impl->ICoreWindow3_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindow4 ))
    {
        *out = &impl->ICoreWindow4_iface;
        ICoreWindow4_AddRef( &impl->ICoreWindow4_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindow5 ))
    {
        *out = &impl->ICoreWindow5_iface;
        ICoreWindow5_AddRef( &impl->ICoreWindow5_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowWithContext ))
    {
        *out = &impl->ICoreWindowWithContext_iface;
        ICoreWindowWithContext_AddRef( &impl->ICoreWindowWithContext_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICorePointerRedirector ))
    {
        *out = &impl->ICorePointerRedirector_iface;
        ICorePointerRedirector_AddRef( &impl->ICorePointerRedirector_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowInterop ))
    {
        *out = &impl->ICoreWindowInterop_iface;
        ICoreWindowInterop_AddRef( &impl->ICoreWindowInterop_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        ICoreWindow_AddRef( &impl->ICoreWindow_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cw_AddRef( ICoreWindow *iface )
{
    return InterlockedIncrement( &impl_from_ICoreWindow( iface )->ref );
}

static ULONG WINAPI cw_Release( ICoreWindow *iface )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        HWND hwnd;
        int i;

        if (impl->weak_ref)
        {
            struct cw_weak_ref *w = impl->weak_ref;
            impl->weak_ref = NULL;
            AcquireSRWLockExclusive( &w->lock );
            w->target = NULL;
            ReleaseSRWLockExclusive( &w->lock );
            IWeakReference_Release( &w->IWeakReference_iface );
        }

        cw_registry_remove( impl );

        if (TlsGetValue( cw_tls_index ) == impl)
            TlsSetValue( cw_tls_index, NULL );

        hwnd = impl->hwnd;
        impl->hwnd = NULL;
        if (hwnd)
        {
            SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
            if (GetCurrentThreadId() == impl->owner_tid)
                DestroyWindow( hwnd );
            else
                PostMessageW( hwnd, WM_CLOSE, 0, 0 );
        }

        if (impl->dispatcher)
        {
            core_dispatcher_close( impl->dispatcher );
            ICoreDispatcher_Release( core_dispatcher_iface( impl->dispatcher ) );
            impl->dispatcher = NULL;
        }
        if (impl->dispatcher_queue) IDispatcherQueue_Release( impl->dispatcher_queue );
        if (impl->custom_properties) IPropertySet_Release( impl->custom_properties );
        if (impl->pointer_cursor) ICoreCursor_Release( impl->pointer_cursor );
        if (impl->ui_context) IUIContext_Release( impl->ui_context );

        for (i = 0; i < CW_EVT_COUNT; i++)
        {
            struct cw_event_entry *entry, *next;
            LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->events[i], struct cw_event_entry, entry )
            {
                list_remove( &entry->entry );
                IUnknown_Release( entry->handler );
                free( entry );
            }
        }

        DeleteCriticalSection( &impl->cs );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI cw_GetIids( ICoreWindow *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_ICoreWindow, IID_ICoreWindow2, IID_ICoreWindow3, IID_ICoreWindow4, IID_ICoreWindow5,
        IID_ICoreWindowWithContext, IID_ICorePointerRedirector
    };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI cw_GetRuntimeClassName( ICoreWindow *iface, HSTRING *class_name )
{
    return cw_create_class_name( RuntimeClass_Windows_UI_Core_CoreWindow, class_name );
}

static HRESULT WINAPI cw_GetTrustLevel( ICoreWindow *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cw_get_AutomationHostProvider( ICoreWindow *iface, IInspectable **value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI cw_get_Bounds( ICoreWindow *iface, Rect *value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    RECT rc = { 0 };
    UINT dpi;

    if (!value) return E_POINTER;
    if (!impl->hwnd)
    {
        memset( value, 0, sizeof(*value) );
        return S_OK;
    }

    GetClientRect( impl->hwnd, &rc );
    MapWindowPoints( impl->hwnd, NULL, (POINT *)&rc, 2 );
    dpi = cw_get_dpi( impl->hwnd );
    value->X = (FLOAT)rc.left * 96.0f / (FLOAT)dpi;
    value->Y = (FLOAT)rc.top * 96.0f / (FLOAT)dpi;
    value->Width = (FLOAT)(rc.right - rc.left) * 96.0f / (FLOAT)dpi;
    value->Height = (FLOAT)(rc.bottom - rc.top) * 96.0f / (FLOAT)dpi;
    return S_OK;
}

static HRESULT WINAPI cw_get_CustomProperties( ICoreWindow *iface, IPropertySet **value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );

    if (!value) return E_POINTER;
    *value = NULL;

    EnterCriticalSection( &impl->cs );
    if (!impl->custom_properties)
    {
        IInspectable *insp = NULL;
        HSTRING name;
        HRESULT hr;

        LeaveCriticalSection( &impl->cs );
        hr = WindowsCreateString( RuntimeClass_Windows_Foundation_Collections_PropertySet,
                                  wcslen( RuntimeClass_Windows_Foundation_Collections_PropertySet ), &name );
        if (SUCCEEDED(hr))
        {
            hr = RoActivateInstance( name, &insp );
            WindowsDeleteString( name );
        }
        if (FAILED(hr)) return hr;

        EnterCriticalSection( &impl->cs );
        if (!impl->custom_properties)
            IInspectable_QueryInterface( insp, &IID_IPropertySet, (void **)&impl->custom_properties );
        IInspectable_Release( insp );
    }
    if (impl->custom_properties)
    {
        *value = impl->custom_properties;
        IPropertySet_AddRef( *value );
    }
    LeaveCriticalSection( &impl->cs );

    return *value ? S_OK : E_FAIL;
}

static HRESULT WINAPI cw_get_Dispatcher( ICoreWindow *iface, ICoreDispatcher **value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );

    if (!value) return E_POINTER;
    *value = core_dispatcher_iface( impl->dispatcher );
    ICoreDispatcher_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI cw_get_FlowDirection( ICoreWindow *iface, CoreWindowFlowDirection *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreWindow( iface )->flow_direction;
    return S_OK;
}

static HRESULT WINAPI cw_put_FlowDirection( ICoreWindow *iface, CoreWindowFlowDirection value )
{
    impl_from_ICoreWindow( iface )->flow_direction = value;
    return S_OK;
}

static HRESULT WINAPI cw_get_IsInputEnabled( ICoreWindow *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreWindow( iface )->is_input_enabled;
    return S_OK;
}

static HRESULT WINAPI cw_put_IsInputEnabled( ICoreWindow *iface, boolean value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    struct input_enabled_args *args;

    impl->is_input_enabled = value ? TRUE : FALSE;
    if (impl->hwnd) EnableWindow( impl->hwnd, impl->is_input_enabled );

    if ((args = calloc( 1, sizeof(*args) )))
    {
        args->IInputEnabledEventArgs_iface.lpVtbl = &ie_args_vtbl;
        args->ICoreWindowEventArgs_iface.lpVtbl = &ie_cw_vtbl;
        args->ref = 1;
        args->enabled = impl->is_input_enabled;
        cw_fire_event( impl, CW_EVT_INPUT_ENABLED, (IInspectable *)&args->IInputEnabledEventArgs_iface );
        IInputEnabledEventArgs_Release( &args->IInputEnabledEventArgs_iface );
    }
    return S_OK;
}

static HRESULT WINAPI cw_get_PointerCursor( ICoreWindow *iface, ICoreCursor **value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );

    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->pointer_cursor;
    if (*value) ICoreCursor_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI cw_put_PointerCursor( ICoreWindow *iface, ICoreCursor *value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    ICoreCursor *old;

    if (value) ICoreCursor_AddRef( value );
    EnterCriticalSection( &impl->cs );
    old = impl->pointer_cursor;
    impl->pointer_cursor = value;
    LeaveCriticalSection( &impl->cs );
    if (old) ICoreCursor_Release( old );

    if (impl->hwnd) SetCursor( core_cursor_get_hcursor( value ) );
    return S_OK;
}

static HRESULT WINAPI cw_get_PointerPosition( ICoreWindow *iface, Point *value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    POINT pt = { 0 };
    UINT dpi;

    if (!value) return E_POINTER;
    GetCursorPos( &pt );
    dpi = cw_get_dpi( impl->hwnd );
    value->X = (FLOAT)pt.x * 96.0f / (FLOAT)dpi;
    value->Y = (FLOAT)pt.y * 96.0f / (FLOAT)dpi;
    return S_OK;
}

static HRESULT WINAPI cw_get_Visible( ICoreWindow *iface, boolean *value )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );

    if (!value) return E_POINTER;
    *value = (impl->hwnd && IsWindowVisible( impl->hwnd )) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI cw_Activate( ICoreWindow *iface )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    BOOL was_visible;

    if (!impl->hwnd) return E_FAIL;

    ICoreWindow_AddRef( iface );

    was_visible = IsWindowVisible( impl->hwnd );
    impl->in_activate = TRUE;
    impl->activate_saw_wm_activate = FALSE;
    impl->activate_saw_wm_show = FALSE;

    ShowWindow( impl->hwnd, SW_SHOWNORMAL );
    if (impl->hwnd) SetForegroundWindow( impl->hwnd );
    if (impl->hwnd) UpdateWindow( impl->hwnd );

    impl->in_activate = FALSE;
    impl->activation_mode = CoreWindowActivationMode_ActivatedInForeground;

    if (!was_visible && !impl->activate_saw_wm_show)
        cw_fire_visibility( impl, TRUE );
    if (!impl->activate_saw_wm_activate)
        cw_fire_activated( impl, CoreWindowActivationState_CodeActivated );

    ICoreWindow_Release( iface );
    return S_OK;
}

static HRESULT WINAPI cw_Close( ICoreWindow *iface )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );

    ICoreWindow_AddRef( iface );
    if (impl->hwnd && !impl->closing)
        SendMessageW( impl->hwnd, WM_CLOSE, 0, 0 );
    else if (impl->dispatcher)
        core_dispatcher_stop( impl->dispatcher );
    ICoreWindow_Release( iface );
    return S_OK;
}

static HRESULT WINAPI cw_GetAsyncKeyState( ICoreWindow *iface, VirtualKey key, CoreVirtualKeyStates *state )
{
    SHORT ks;

    if (!state) return E_POINTER;
    ks = GetAsyncKeyState( (int)key );
    *state = (CoreVirtualKeyStates)(((ks & 0x8000) ? CoreVirtualKeyStates_Down : 0) |
                                    ((ks & 0x0001) ? CoreVirtualKeyStates_Locked : 0));
    return S_OK;
}

static HRESULT WINAPI cw_GetKeyState( ICoreWindow *iface, VirtualKey key, CoreVirtualKeyStates *state )
{
    SHORT ks;

    if (!state) return E_POINTER;
    ks = GetKeyState( (int)key );
    *state = (CoreVirtualKeyStates)(((ks & 0x8000) ? CoreVirtualKeyStates_Down : 0) |
                                    ((ks & 0x0001) ? CoreVirtualKeyStates_Locked : 0));
    return S_OK;
}

static HRESULT WINAPI cw_ReleasePointerCapture( ICoreWindow *iface )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    impl->pointer_captured = FALSE;
    ReleaseCapture();
    return S_OK;
}

static HRESULT WINAPI cw_SetPointerCapture( ICoreWindow *iface )
{
    struct core_window *impl = impl_from_ICoreWindow( iface );
    if (impl->hwnd)
    {
        impl->pointer_captured = TRUE;
        SetCapture( impl->hwnd );
    }
    return S_OK;
}

#define DEFINE_CW_EVENT_PAIR( name, handler_type, kind ) \
static HRESULT WINAPI cw_add_##name( ICoreWindow *iface, handler_type *handler, EventRegistrationToken *cookie ) \
{ \
    return cw_add_event( impl_from_ICoreWindow( iface ), kind, (IUnknown *)handler, cookie ); \
} \
static HRESULT WINAPI cw_remove_##name( ICoreWindow *iface, EventRegistrationToken cookie ) \
{ \
    return cw_remove_event( impl_from_ICoreWindow( iface ), kind, cookie ); \
}

DEFINE_CW_EVENT_PAIR( Activated, ITypedEventHandler_CoreWindow_WindowActivatedEventArgs, CW_EVT_ACTIVATED )
DEFINE_CW_EVENT_PAIR( AutomationProviderRequested, ITypedEventHandler_CoreWindow_AutomationProviderRequestedEventArgs, CW_EVT_AUTOMATION )
DEFINE_CW_EVENT_PAIR( CharacterReceived, ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs, CW_EVT_CHAR_RECEIVED )
DEFINE_CW_EVENT_PAIR( Closed, ITypedEventHandler_CoreWindow_CoreWindowEventArgs, CW_EVT_CLOSED )
DEFINE_CW_EVENT_PAIR( InputEnabled, ITypedEventHandler_CoreWindow_InputEnabledEventArgs, CW_EVT_INPUT_ENABLED )
DEFINE_CW_EVENT_PAIR( KeyDown, ITypedEventHandler_CoreWindow_KeyEventArgs, CW_EVT_KEY_DOWN )
DEFINE_CW_EVENT_PAIR( KeyUp, ITypedEventHandler_CoreWindow_KeyEventArgs, CW_EVT_KEY_UP )
DEFINE_CW_EVENT_PAIR( PointerCaptureLost, ITypedEventHandler_CoreWindow_PointerEventArgs, CW_EVT_POINTER_CAPTURE_LOST )
DEFINE_CW_EVENT_PAIR( PointerEntered, ITypedEventHandler_CoreWindow_PointerEventArgs, CW_EVT_POINTER_ENTERED )
DEFINE_CW_EVENT_PAIR( PointerExited, ITypedEventHandler_CoreWindow_PointerEventArgs, CW_EVT_POINTER_EXITED )
DEFINE_CW_EVENT_PAIR( PointerMoved, ITypedEventHandler_CoreWindow_PointerEventArgs, CW_EVT_POINTER_MOVED )
DEFINE_CW_EVENT_PAIR( PointerPressed, ITypedEventHandler_CoreWindow_PointerEventArgs, CW_EVT_POINTER_PRESSED )
DEFINE_CW_EVENT_PAIR( PointerReleased, ITypedEventHandler_CoreWindow_PointerEventArgs, CW_EVT_POINTER_RELEASED )
DEFINE_CW_EVENT_PAIR( TouchHitTesting, ITypedEventHandler_CoreWindow_TouchHitTestingEventArgs, CW_EVT_TOUCH_HIT_TESTING )
DEFINE_CW_EVENT_PAIR( PointerWheelChanged, ITypedEventHandler_CoreWindow_PointerEventArgs, CW_EVT_POINTER_WHEEL )
DEFINE_CW_EVENT_PAIR( SizeChanged, ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs, CW_EVT_SIZE_CHANGED )
DEFINE_CW_EVENT_PAIR( VisibilityChanged, ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs, CW_EVT_VISIBILITY_CHANGED )

static const struct ICoreWindowVtbl core_window_vtbl =
{
    cw_QueryInterface,
    cw_AddRef,
    cw_Release,
    cw_GetIids,
    cw_GetRuntimeClassName,
    cw_GetTrustLevel,
    cw_get_AutomationHostProvider,
    cw_get_Bounds,
    cw_get_CustomProperties,
    cw_get_Dispatcher,
    cw_get_FlowDirection,
    cw_put_FlowDirection,
    cw_get_IsInputEnabled,
    cw_put_IsInputEnabled,
    cw_get_PointerCursor,
    cw_put_PointerCursor,
    cw_get_PointerPosition,
    cw_get_Visible,
    cw_Activate,
    cw_Close,
    cw_GetAsyncKeyState,
    cw_GetKeyState,
    cw_ReleasePointerCapture,
    cw_SetPointerCapture,
    cw_add_Activated,
    cw_remove_Activated,
    cw_add_AutomationProviderRequested,
    cw_remove_AutomationProviderRequested,
    cw_add_CharacterReceived,
    cw_remove_CharacterReceived,
    cw_add_Closed,
    cw_remove_Closed,
    cw_add_InputEnabled,
    cw_remove_InputEnabled,
    cw_add_KeyDown,
    cw_remove_KeyDown,
    cw_add_KeyUp,
    cw_remove_KeyUp,
    cw_add_PointerCaptureLost,
    cw_remove_PointerCaptureLost,
    cw_add_PointerEntered,
    cw_remove_PointerEntered,
    cw_add_PointerExited,
    cw_remove_PointerExited,
    cw_add_PointerMoved,
    cw_remove_PointerMoved,
    cw_add_PointerPressed,
    cw_remove_PointerPressed,
    cw_add_PointerReleased,
    cw_remove_PointerReleased,
    cw_add_TouchHitTesting,
    cw_remove_TouchHitTesting,
    cw_add_PointerWheelChanged,
    cw_remove_PointerWheelChanged,
    cw_add_SizeChanged,
    cw_remove_SizeChanged,
    cw_add_VisibilityChanged,
    cw_remove_VisibilityChanged,
};

DEFINE_IINSPECTABLE( cw2, ICoreWindow2, struct core_window, ICoreWindow_iface )
static HRESULT WINAPI cw2_put_PointerPosition( ICoreWindow2 *iface, Point value )
{
    struct core_window *impl = impl_from_ICoreWindow2( iface );
    UINT dpi = cw_get_dpi( impl->hwnd );
    SetCursorPos( (int)(value.X * (FLOAT)dpi / 96.0f + 0.5f), (int)(value.Y * (FLOAT)dpi / 96.0f + 0.5f) );
    return S_OK;
}
static const struct ICoreWindow2Vtbl core_window2_vtbl =
{
    cw2_QueryInterface, cw2_AddRef, cw2_Release,
    cw2_GetIids, cw2_GetRuntimeClassName, cw2_GetTrustLevel,
    cw2_put_PointerPosition,
};

DEFINE_IINSPECTABLE( cw3, ICoreWindow3, struct core_window, ICoreWindow_iface )
static HRESULT WINAPI cw3_add_ClosestInteractiveBoundsRequested(
    ICoreWindow3 *iface, ITypedEventHandler_CoreWindow_ClosestInteractiveBoundsRequestedEventArgs *handler,
    EventRegistrationToken *cookie )
{
    return cw_add_event( impl_from_ICoreWindow3( iface ), CW_EVT_CLOSEST_BOUNDS, (IUnknown *)handler, cookie );
}
static HRESULT WINAPI cw3_remove_ClosestInteractiveBoundsRequested( ICoreWindow3 *iface, EventRegistrationToken cookie )
{
    return cw_remove_event( impl_from_ICoreWindow3( iface ), CW_EVT_CLOSEST_BOUNDS, cookie );
}
static HRESULT WINAPI cw3_GetCurrentKeyEventDeviceId( ICoreWindow3 *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static const struct ICoreWindow3Vtbl core_window3_vtbl =
{
    cw3_QueryInterface, cw3_AddRef, cw3_Release,
    cw3_GetIids, cw3_GetRuntimeClassName, cw3_GetTrustLevel,
    cw3_add_ClosestInteractiveBoundsRequested,
    cw3_remove_ClosestInteractiveBoundsRequested,
    cw3_GetCurrentKeyEventDeviceId,
};

DEFINE_IINSPECTABLE( cw4, ICoreWindow4, struct core_window, ICoreWindow_iface )
static HRESULT WINAPI cw4_add_ResizeStarted( ICoreWindow4 *iface,
                                             ITypedEventHandler_CoreWindow_IInspectable *handler,
                                             EventRegistrationToken *cookie )
{
    return cw_add_event( impl_from_ICoreWindow4( iface ), CW_EVT_RESIZE_STARTED, (IUnknown *)handler, cookie );
}
static HRESULT WINAPI cw4_remove_ResizeStarted( ICoreWindow4 *iface, EventRegistrationToken cookie )
{
    return cw_remove_event( impl_from_ICoreWindow4( iface ), CW_EVT_RESIZE_STARTED, cookie );
}
static HRESULT WINAPI cw4_add_ResizeCompleted( ICoreWindow4 *iface,
                                               ITypedEventHandler_CoreWindow_IInspectable *handler,
                                               EventRegistrationToken *cookie )
{
    return cw_add_event( impl_from_ICoreWindow4( iface ), CW_EVT_RESIZE_COMPLETED, (IUnknown *)handler, cookie );
}
static HRESULT WINAPI cw4_remove_ResizeCompleted( ICoreWindow4 *iface, EventRegistrationToken cookie )
{
    return cw_remove_event( impl_from_ICoreWindow4( iface ), CW_EVT_RESIZE_COMPLETED, cookie );
}
static const struct ICoreWindow4Vtbl core_window4_vtbl =
{
    cw4_QueryInterface, cw4_AddRef, cw4_Release,
    cw4_GetIids, cw4_GetRuntimeClassName, cw4_GetTrustLevel,
    cw4_add_ResizeStarted, cw4_remove_ResizeStarted,
    cw4_add_ResizeCompleted, cw4_remove_ResizeCompleted,
};

DEFINE_IINSPECTABLE( cw5, ICoreWindow5, struct core_window, ICoreWindow_iface )
static HRESULT WINAPI cw5_get_DispatcherQueue( ICoreWindow5 *iface, IDispatcherQueue **value )
{
    struct core_window *impl = impl_from_ICoreWindow5( iface );

    if (!value) return E_POINTER;
    *value = impl->dispatcher_queue;
    if (*value) IDispatcherQueue_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI cw5_get_ActivationMode( ICoreWindow5 *iface, CoreWindowActivationMode *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreWindow5( iface )->activation_mode;
    return S_OK;
}
static const struct ICoreWindow5Vtbl core_window5_vtbl =
{
    cw5_QueryInterface, cw5_AddRef, cw5_Release,
    cw5_GetIids, cw5_GetRuntimeClassName, cw5_GetTrustLevel,
    cw5_get_DispatcherQueue, cw5_get_ActivationMode,
};

/* Windows.UI.UIContext minimal implementation for CoreWindow::UIContext */
struct cw_uicontext
{
    IUIContext IUIContext_iface;
    LONG ref;
};

static inline struct cw_uicontext *impl_from_IUIContext( IUIContext *iface )
{
    return CONTAINING_RECORD( iface, struct cw_uicontext, IUIContext_iface );
}

static HRESULT WINAPI cw_uictx_QueryInterface( IUIContext *iface, REFIID iid, void **out )
{
    struct cw_uicontext *impl = impl_from_IUIContext( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUIContext ))
    {
        *out = &impl->IUIContext_iface;
        IUIContext_AddRef( &impl->IUIContext_iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI cw_uictx_AddRef( IUIContext *iface )
{
    return InterlockedIncrement( &impl_from_IUIContext( iface )->ref );
}

static ULONG WINAPI cw_uictx_Release( IUIContext *iface )
{
    struct cw_uicontext *impl = impl_from_IUIContext( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI cw_uictx_GetIids( IUIContext *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IUIContext };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI cw_uictx_GetRuntimeClassName( IUIContext *iface, HSTRING *class_name )
{
    return cw_create_class_name( RuntimeClass_Windows_UI_UIContext, class_name );
}

static HRESULT WINAPI cw_uictx_GetTrustLevel( IUIContext *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static const IUIContextVtbl cw_uictx_vtbl =
{
    cw_uictx_QueryInterface, cw_uictx_AddRef, cw_uictx_Release,
    cw_uictx_GetIids, cw_uictx_GetRuntimeClassName, cw_uictx_GetTrustLevel,
};

static HRESULT cw_uictx_create( IUIContext **out )
{
    struct cw_uicontext *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IUIContext_iface.lpVtbl = &cw_uictx_vtbl;
    impl->ref = 1;
    *out = &impl->IUIContext_iface;
    return S_OK;
}

DEFINE_IINSPECTABLE( cw_ctx, ICoreWindowWithContext, struct core_window, ICoreWindow_iface )
static HRESULT WINAPI cw_ctx_get_UIContext( ICoreWindowWithContext *iface, IUIContext **value )
{
    struct core_window *impl = impl_from_ICoreWindowWithContext( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    *value = NULL;

    EnterCriticalSection( &impl->cs );
    if (!impl->ui_context)
        hr = cw_uictx_create( &impl->ui_context );
    if (SUCCEEDED(hr) && impl->ui_context)
    {
        *value = impl->ui_context;
        IUIContext_AddRef( *value );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const struct ICoreWindowWithContextVtbl core_window_with_context_vtbl =
{
    cw_ctx_QueryInterface, cw_ctx_AddRef, cw_ctx_Release,
    cw_ctx_GetIids, cw_ctx_GetRuntimeClassName, cw_ctx_GetTrustLevel,
    cw_ctx_get_UIContext,
};

DEFINE_IINSPECTABLE( cw_redir, ICorePointerRedirector, struct core_window, ICoreWindow_iface )
static HRESULT WINAPI cw_redir_add_PointerRoutedAway( ICorePointerRedirector *iface,
        ITypedEventHandler_ICorePointerRedirector_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return cw_add_event( impl_from_ICorePointerRedirector( iface ), CW_EVT_POINTER_ROUTED_AWAY, (IUnknown *)handler, cookie );
}
static HRESULT WINAPI cw_redir_remove_PointerRoutedAway( ICorePointerRedirector *iface, EventRegistrationToken cookie )
{
    return cw_remove_event( impl_from_ICorePointerRedirector( iface ), CW_EVT_POINTER_ROUTED_AWAY, cookie );
}
static HRESULT WINAPI cw_redir_add_PointerRoutedTo( ICorePointerRedirector *iface,
        ITypedEventHandler_ICorePointerRedirector_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return cw_add_event( impl_from_ICorePointerRedirector( iface ), CW_EVT_POINTER_ROUTED_TO, (IUnknown *)handler, cookie );
}
static HRESULT WINAPI cw_redir_remove_PointerRoutedTo( ICorePointerRedirector *iface, EventRegistrationToken cookie )
{
    return cw_remove_event( impl_from_ICorePointerRedirector( iface ), CW_EVT_POINTER_ROUTED_TO, cookie );
}
static HRESULT WINAPI cw_redir_add_PointerRoutedReleased( ICorePointerRedirector *iface,
        ITypedEventHandler_ICorePointerRedirector_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return cw_add_event( impl_from_ICorePointerRedirector( iface ), CW_EVT_POINTER_ROUTED_RELEASED, (IUnknown *)handler, cookie );
}
static HRESULT WINAPI cw_redir_remove_PointerRoutedReleased( ICorePointerRedirector *iface, EventRegistrationToken cookie )
{
    return cw_remove_event( impl_from_ICorePointerRedirector( iface ), CW_EVT_POINTER_ROUTED_RELEASED, cookie );
}

static const struct ICorePointerRedirectorVtbl core_pointer_redirector_vtbl =
{
    cw_redir_QueryInterface, cw_redir_AddRef, cw_redir_Release,
    cw_redir_GetIids, cw_redir_GetRuntimeClassName, cw_redir_GetTrustLevel,
    cw_redir_add_PointerRoutedAway, cw_redir_remove_PointerRoutedAway,
    cw_redir_add_PointerRoutedTo, cw_redir_remove_PointerRoutedTo,
    cw_redir_add_PointerRoutedReleased, cw_redir_remove_PointerRoutedReleased,
};

/* ICoreWindowInterop */
static inline struct core_window *impl_from_ICoreWindowInterop( ICoreWindowInterop *iface )
{
    return CONTAINING_RECORD( iface, struct core_window, ICoreWindowInterop_iface );
}

static HRESULT WINAPI cw_interop_QueryInterface( ICoreWindowInterop *iface, REFIID iid, void **out )
{
    struct core_window *impl = impl_from_ICoreWindowInterop( iface );
    return ICoreWindow_QueryInterface( &impl->ICoreWindow_iface, iid, out );
}

static ULONG WINAPI cw_interop_AddRef( ICoreWindowInterop *iface )
{
    struct core_window *impl = impl_from_ICoreWindowInterop( iface );
    return ICoreWindow_AddRef( &impl->ICoreWindow_iface );
}

static ULONG WINAPI cw_interop_Release( ICoreWindowInterop *iface )
{
    struct core_window *impl = impl_from_ICoreWindowInterop( iface );
    return ICoreWindow_Release( &impl->ICoreWindow_iface );
}

static HRESULT WINAPI cw_interop_get_WindowHandle( ICoreWindowInterop *iface, HWND *hwnd )
{
    struct core_window *impl = impl_from_ICoreWindowInterop( iface );
    if (!hwnd) return E_POINTER;
    *hwnd = impl->hwnd;
    return S_OK;
}

static HRESULT WINAPI cw_interop_put_MessageHandled( ICoreWindowInterop *iface, boolean value )
{
    impl_from_ICoreWindowInterop( iface )->message_handled = value ? TRUE : FALSE;
    return S_OK;
}

static const ICoreWindowInteropVtbl core_window_interop_vtbl =
{
    cw_interop_QueryInterface,
    cw_interop_AddRef,
    cw_interop_Release,
    cw_interop_get_WindowHandle,
    cw_interop_put_MessageHandled,
};

static HRESULT WINAPI cw_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return cw_QueryInterface( &CONTAINING_RECORD( i, struct core_window, IWeakReferenceSource_iface )->ICoreWindow_iface, r, o ); }
static ULONG WINAPI cw_wrs_AddRef( IWeakReferenceSource *i )
{ return cw_AddRef( &CONTAINING_RECORD( i, struct core_window, IWeakReferenceSource_iface )->ICoreWindow_iface ); }
static ULONG WINAPI cw_wrs_Release( IWeakReferenceSource *i )
{ return cw_Release( &CONTAINING_RECORD( i, struct core_window, IWeakReferenceSource_iface )->ICoreWindow_iface ); }
static HRESULT WINAPI cw_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **out )
{
    struct core_window *impl = CONTAINING_RECORD( i, struct core_window, IWeakReferenceSource_iface );
    struct cw_weak_ref *w;
    if (!out) return E_POINTER;
    *out = NULL;
    w = impl->weak_ref;
    if (!w)
    {
        struct cw_weak_ref *nw = calloc( 1, sizeof(*nw) );
        if (!nw) return E_OUTOFMEMORY;
        nw->IWeakReference_iface.lpVtbl = &cwwr_vtbl;
        nw->ref = 1;
        InitializeSRWLock( &nw->lock );
        nw->target = (IUnknown *)&impl->ICoreWindow_iface;
        w = InterlockedCompareExchangePointer( (void **)&impl->weak_ref, nw, NULL );
        if (w) free( nw );
        else w = nw;
    }
    *out = &w->IWeakReference_iface;
    IWeakReference_AddRef( *out );
    return S_OK;
}
static const IWeakReferenceSourceVtbl core_window_wrs_vtbl =
{ cw_wrs_QI, cw_wrs_AddRef, cw_wrs_Release, cw_wrs_GetWeakReference };

static HRESULT core_window_create_for_current_thread( INT32 dip_w, INT32 dip_h, ICoreWindow **out )
{
    struct core_window *impl, *existing;
    RECT rc;
    DWORD style = WS_OVERLAPPEDWINDOW;
    int i;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if ((existing = cw_lookup_by_tid( GetCurrentThreadId() )))
    {
        ICoreWindow_Release( &existing->ICoreWindow_iface );
        return RPC_E_WRONG_THREAD;
    }

    if (!InitOnceExecuteOnce( &cw_wndclass_once, register_cw_wnd_class, NULL, NULL ))
        return HRESULT_FROM_WIN32( GetLastError() );

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ICoreWindow_iface.lpVtbl = &core_window_vtbl;
    impl->ICoreWindow2_iface.lpVtbl = &core_window2_vtbl;
    impl->ICoreWindow3_iface.lpVtbl = &core_window3_vtbl;
    impl->ICoreWindow4_iface.lpVtbl = &core_window4_vtbl;
    impl->ICoreWindow5_iface.lpVtbl = &core_window5_vtbl;
    impl->ICoreWindowWithContext_iface.lpVtbl = &core_window_with_context_vtbl;
    impl->ICorePointerRedirector_iface.lpVtbl = &core_pointer_redirector_vtbl;
    impl->ICoreWindowInterop_iface.lpVtbl = &core_window_interop_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &core_window_wrs_vtbl;
    impl->ref = 1;
    impl->owner_tid = GetCurrentThreadId();
    impl->is_input_enabled = TRUE;
    impl->flow_direction = CoreWindowFlowDirection_LeftToRight;
    impl->activation_mode = CoreWindowActivationMode_None;

    InitializeCriticalSection( &impl->cs );
    for (i = 0; i < CW_EVT_COUNT; i++) list_init( &impl->events[i] );

    core_cursor_create( CoreCursorType_Arrow, 0, &impl->pointer_cursor );

    if (FAILED(hr = core_dispatcher_create( impl->owner_tid, NULL, &impl->dispatcher )))
    {
        ICoreWindow_Release( &impl->ICoreWindow_iface );
        return hr;
    }

    CreateDispatcherQueueForCurrentThread( &impl->dispatcher_queue );

    if (dip_w <= 0) dip_w = 1024;
    if (dip_h <= 0) dip_h = 768;
    rc.left = 0;
    rc.top = 0;
    rc.right = dip_w;
    rc.bottom = dip_h;
    AdjustWindowRectEx( &rc, style, FALSE, 0 );

    impl->hwnd = CreateWindowExW( 0, cw_wnd_class, L"", style,
                                  CW_USEDEFAULT, CW_USEDEFAULT,
                                  rc.right - rc.left, rc.bottom - rc.top,
                                  NULL, NULL, windows_ui_hinst, impl );
    if (!impl->hwnd)
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        ICoreWindow_Release( &impl->ICoreWindow_iface );
        return hr;
    }

    core_dispatcher_set_hwnd( impl->dispatcher, impl->hwnd );
    cw_registry_add( impl, impl->hwnd );
    TlsSetValue( cw_tls_index, impl );

    *out = &impl->ICoreWindow_iface;
    return S_OK;
}

/* =========================================================================
 * CoreWindow Activation Factory
 * ========================================================================= */

struct corewindow_statics
{
    IActivationFactory IActivationFactory_iface;
    ICoreWindowStatic ICoreWindowStatic_iface;
    IWineCoreWindowFactory IWineCoreWindowFactory_iface;
    LONG ref;
};

static inline struct corewindow_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct corewindow_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct corewindow_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowStatic ))
    {
        *out = &impl->ICoreWindowStatic_iface;
        ICoreWindowStatic_AddRef( &impl->ICoreWindowStatic_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWineCoreWindowFactory ))
    {
        *out = &impl->IWineCoreWindowFactory_iface;
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct corewindow_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct corewindow_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IActivationFactory, IID_ICoreWindowStatic };
    return cw_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return cw_create_class_name( RuntimeClass_Windows_UI_Core_CoreWindow, class_name );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( corewindow_static, ICoreWindowStatic, struct corewindow_statics, IActivationFactory_iface )

static HRESULT STDMETHODCALLTYPE corewindow_static_GetForCurrentThread( ICoreWindowStatic *iface, ICoreWindow **windows )
{
    struct core_window *cw;

    TRACE( "iface %p, windows %p.\n", iface, windows );

    if (!windows) return E_POINTER;
    *windows = NULL;

    if ((cw = cw_lookup_by_tid( GetCurrentThreadId() )))
        *windows = &cw->ICoreWindow_iface;
    return S_OK;
}

static const struct ICoreWindowStaticVtbl corewindow_static_vtbl =
{
    corewindow_static_QueryInterface,
    corewindow_static_AddRef,
    corewindow_static_Release,
    corewindow_static_GetIids,
    corewindow_static_GetRuntimeClassName,
    corewindow_static_GetTrustLevel,
    corewindow_static_GetForCurrentThread,
};

static inline struct corewindow_statics *impl_from_IWineCoreWindowFactory( IWineCoreWindowFactory *iface )
{
    return CONTAINING_RECORD( iface, struct corewindow_statics, IWineCoreWindowFactory_iface );
}

static HRESULT WINAPI wine_cw_factory_QueryInterface( IWineCoreWindowFactory *iface, REFIID iid, void **out )
{
    return factory_QueryInterface( &impl_from_IWineCoreWindowFactory( iface )->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI wine_cw_factory_AddRef( IWineCoreWindowFactory *iface )
{
    return factory_AddRef( &impl_from_IWineCoreWindowFactory( iface )->IActivationFactory_iface );
}

static ULONG WINAPI wine_cw_factory_Release( IWineCoreWindowFactory *iface )
{
    return factory_Release( &impl_from_IWineCoreWindowFactory( iface )->IActivationFactory_iface );
}

static HRESULT WINAPI wine_cw_factory_CreateForCurrentThread( IWineCoreWindowFactory *iface,
                                                              INT32 width, INT32 height, ICoreWindow **window )
{
    return core_window_create_for_current_thread( width, height, window );
}

static const IWineCoreWindowFactoryVtbl wine_cw_factory_vtbl =
{
    wine_cw_factory_QueryInterface,
    wine_cw_factory_AddRef,
    wine_cw_factory_Release,
    wine_cw_factory_CreateForCurrentThread,
};

static struct corewindow_statics corewindow_statics =
{
    {&factory_vtbl},
    {&corewindow_static_vtbl},
    {&wine_cw_factory_vtbl},
    1,
};

IActivationFactory *corewindow_factory = &corewindow_statics.IActivationFactory_iface;
