/* WinRT Windows.Devices.Input Implementation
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
#include "weakref.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

static const GUID IID_IReferenceTracker_ui =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

/* ============================================================================
 * MouseCapabilities
 * ============================================================================ */

struct mouse_capabilities
{
    IMouseCapabilities IMouseCapabilities_iface;
    LONG ref;
};

static inline struct mouse_capabilities *impl_from_IMouseCapabilities( IMouseCapabilities *iface )
{
    return CONTAINING_RECORD( iface, struct mouse_capabilities, IMouseCapabilities_iface );
}

static HRESULT WINAPI mouse_cap_QueryInterface( IMouseCapabilities *iface, REFIID iid, void **out )
{
    struct mouse_capabilities *impl = impl_from_IMouseCapabilities( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMouseCapabilities ))
    {
        *out = &impl->IMouseCapabilities_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI mouse_cap_AddRef( IMouseCapabilities *iface )
{
    struct mouse_capabilities *impl = impl_from_IMouseCapabilities( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI mouse_cap_Release( IMouseCapabilities *iface )
{
    struct mouse_capabilities *impl = impl_from_IMouseCapabilities( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI mouse_cap_GetIids( IMouseCapabilities *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IMouseCapabilities;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI mouse_cap_GetRuntimeClassName( IMouseCapabilities *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Devices_Input_MouseCapabilities,
                                wcslen( RuntimeClass_Windows_Devices_Input_MouseCapabilities ),
                                class_name );
}

static HRESULT WINAPI mouse_cap_GetTrustLevel( IMouseCapabilities *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mouse_cap_get_MousePresent( IMouseCapabilities *iface, INT32 *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = GetSystemMetrics( SM_MOUSEPRESENT ) ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI mouse_cap_get_VerticalWheelPresent( IMouseCapabilities *iface, INT32 *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = GetSystemMetrics( SM_MOUSEWHEELPRESENT ) ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI mouse_cap_get_HorizontalWheelPresent( IMouseCapabilities *iface, INT32 *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = GetSystemMetrics( SM_MOUSEHORIZONTALWHEELPRESENT ) ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI mouse_cap_get_SwapButtons( IMouseCapabilities *iface, INT32 *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = GetSystemMetrics( SM_SWAPBUTTON ) ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI mouse_cap_get_NumberOfButtons( IMouseCapabilities *iface, UINT32 *value )
{
    INT32 buttons;
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    buttons = GetSystemMetrics( SM_CMOUSEBUTTONS );
    if (buttons <= 0 && GetSystemMetrics( SM_MOUSEPRESENT )) buttons = 3;
    *value = (UINT32)buttons;
    return S_OK;
}

static const struct IMouseCapabilitiesVtbl mouse_cap_vtbl =
{
    mouse_cap_QueryInterface,
    mouse_cap_AddRef,
    mouse_cap_Release,
    mouse_cap_GetIids,
    mouse_cap_GetRuntimeClassName,
    mouse_cap_GetTrustLevel,
    mouse_cap_get_MousePresent,
    mouse_cap_get_VerticalWheelPresent,
    mouse_cap_get_HorizontalWheelPresent,
    mouse_cap_get_SwapButtons,
    mouse_cap_get_NumberOfButtons,
};

/* ============================================================================
 * KeyboardCapabilities
 * ============================================================================ */

struct keyboard_capabilities
{
    IKeyboardCapabilities IKeyboardCapabilities_iface;
    LONG ref;
};

static inline struct keyboard_capabilities *impl_from_IKeyboardCapabilities( IKeyboardCapabilities *iface )
{
    return CONTAINING_RECORD( iface, struct keyboard_capabilities, IKeyboardCapabilities_iface );
}

static HRESULT WINAPI kbd_cap_QueryInterface( IKeyboardCapabilities *iface, REFIID iid, void **out )
{
    struct keyboard_capabilities *impl = impl_from_IKeyboardCapabilities( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IKeyboardCapabilities ))
    {
        *out = &impl->IKeyboardCapabilities_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI kbd_cap_AddRef( IKeyboardCapabilities *iface )
{
    struct keyboard_capabilities *impl = impl_from_IKeyboardCapabilities( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI kbd_cap_Release( IKeyboardCapabilities *iface )
{
    struct keyboard_capabilities *impl = impl_from_IKeyboardCapabilities( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI kbd_cap_GetIids( IKeyboardCapabilities *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IKeyboardCapabilities;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI kbd_cap_GetRuntimeClassName( IKeyboardCapabilities *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Devices_Input_KeyboardCapabilities,
                                wcslen( RuntimeClass_Windows_Devices_Input_KeyboardCapabilities ),
                                class_name );
}

static HRESULT WINAPI kbd_cap_GetTrustLevel( IKeyboardCapabilities *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kbd_cap_get_KeyboardPresent( IKeyboardCapabilities *iface, INT32 *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = 1;
    return S_OK;
}

static const struct IKeyboardCapabilitiesVtbl kbd_cap_vtbl =
{
    kbd_cap_QueryInterface,
    kbd_cap_AddRef,
    kbd_cap_Release,
    kbd_cap_GetIids,
    kbd_cap_GetRuntimeClassName,
    kbd_cap_GetTrustLevel,
    kbd_cap_get_KeyboardPresent,
};

/* ============================================================================
 * TouchCapabilities
 * ============================================================================ */

struct touch_capabilities
{
    ITouchCapabilities ITouchCapabilities_iface;
    LONG ref;
};

static inline struct touch_capabilities *impl_from_ITouchCapabilities( ITouchCapabilities *iface )
{
    return CONTAINING_RECORD( iface, struct touch_capabilities, ITouchCapabilities_iface );
}

static HRESULT WINAPI touch_cap_QueryInterface( ITouchCapabilities *iface, REFIID iid, void **out )
{
    struct touch_capabilities *impl = impl_from_ITouchCapabilities( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ITouchCapabilities ))
    {
        *out = &impl->ITouchCapabilities_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI touch_cap_AddRef( ITouchCapabilities *iface )
{
    struct touch_capabilities *impl = impl_from_ITouchCapabilities( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI touch_cap_Release( ITouchCapabilities *iface )
{
    struct touch_capabilities *impl = impl_from_ITouchCapabilities( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI touch_cap_GetIids( ITouchCapabilities *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_ITouchCapabilities;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI touch_cap_GetRuntimeClassName( ITouchCapabilities *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Devices_Input_TouchCapabilities,
                                wcslen( RuntimeClass_Windows_Devices_Input_TouchCapabilities ),
                                class_name );
}

static HRESULT WINAPI touch_cap_GetTrustLevel( ITouchCapabilities *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI touch_cap_get_TouchPresent( ITouchCapabilities *iface, INT32 *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = (GetSystemMetrics( SM_DIGITIZER ) & NID_READY) ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI touch_cap_get_Contacts( ITouchCapabilities *iface, UINT32 *value )
{
    INT32 contacts;
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    contacts = GetSystemMetrics( SM_MAXIMUMTOUCHES );
    *value = contacts > 0 ? (UINT32)contacts : 0;
    return S_OK;
}

static const struct ITouchCapabilitiesVtbl touch_cap_vtbl =
{
    touch_cap_QueryInterface,
    touch_cap_AddRef,
    touch_cap_Release,
    touch_cap_GetIids,
    touch_cap_GetRuntimeClassName,
    touch_cap_GetTrustLevel,
    touch_cap_get_TouchPresent,
    touch_cap_get_Contacts,
};

/* ============================================================================
 * Empty IVectorView<PointerDeviceUsage> / IIterable<PointerDeviceUsage> / IIterator<PointerDeviceUsage>
 * ============================================================================ */

struct usage_iterator
{
    IIterator_PointerDeviceUsage IIterator_iface;
    LONG ref;
};

static inline struct usage_iterator *impl_from_usage_iter( IIterator_PointerDeviceUsage *iface )
{
    return CONTAINING_RECORD( iface, struct usage_iterator, IIterator_iface );
}

static HRESULT WINAPI usage_iter_QueryInterface( IIterator_PointerDeviceUsage *iface, REFIID iid, void **out )
{
    struct usage_iterator *impl = impl_from_usage_iter( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_PointerDeviceUsage ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI usage_iter_AddRef( IIterator_PointerDeviceUsage *iface )
{
    return InterlockedIncrement( &impl_from_usage_iter( iface )->ref );
}

static ULONG WINAPI usage_iter_Release( IIterator_PointerDeviceUsage *iface )
{
    struct usage_iterator *impl = impl_from_usage_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI usage_iter_GetIids( IIterator_PointerDeviceUsage *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_INVALIDARG;
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI usage_iter_GetRuntimeClassName( IIterator_PointerDeviceUsage *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI usage_iter_GetTrustLevel( IIterator_PointerDeviceUsage *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI usage_iter_get_Current( IIterator_PointerDeviceUsage *iface, PointerDeviceUsage *value )
{
    return E_BOUNDS;
}

static HRESULT WINAPI usage_iter_get_HasCurrent( IIterator_PointerDeviceUsage *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI usage_iter_MoveNext( IIterator_PointerDeviceUsage *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI usage_iter_GetMany( IIterator_PointerDeviceUsage *iface, UINT32 capacity, PointerDeviceUsage *items, UINT32 *actual )
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const struct IIterator_PointerDeviceUsageVtbl usage_iter_vtbl =
{
    usage_iter_QueryInterface,
    usage_iter_AddRef,
    usage_iter_Release,
    usage_iter_GetIids,
    usage_iter_GetRuntimeClassName,
    usage_iter_GetTrustLevel,
    usage_iter_get_Current,
    usage_iter_get_HasCurrent,
    usage_iter_MoveNext,
    usage_iter_GetMany,
};

struct usage_vector_view
{
    IVectorView_PointerDeviceUsage IVectorView_iface;
    IIterable_PointerDeviceUsage IIterable_iface;
    LONG ref;
};

static inline struct usage_vector_view *impl_from_usage_vv( IVectorView_PointerDeviceUsage *iface )
{
    return CONTAINING_RECORD( iface, struct usage_vector_view, IVectorView_iface );
}

static HRESULT WINAPI usage_vv_QueryInterface( IVectorView_PointerDeviceUsage *iface, REFIID iid, void **out )
{
    struct usage_vector_view *impl = impl_from_usage_vv( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_PointerDeviceUsage ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_PointerDeviceUsage ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI usage_vv_AddRef( IVectorView_PointerDeviceUsage *iface )
{
    return InterlockedIncrement( &impl_from_usage_vv( iface )->ref );
}

static ULONG WINAPI usage_vv_Release( IVectorView_PointerDeviceUsage *iface )
{
    struct usage_vector_view *impl = impl_from_usage_vv( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI usage_vv_GetIids( IVectorView_PointerDeviceUsage *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IVectorView_PointerDeviceUsage;
    arr[1] = IID_IIterable_PointerDeviceUsage;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI usage_vv_GetRuntimeClassName( IVectorView_PointerDeviceUsage *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI usage_vv_GetTrustLevel( IVectorView_PointerDeviceUsage *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI usage_vv_GetAt( IVectorView_PointerDeviceUsage *iface, UINT32 index, PointerDeviceUsage *value )
{
    return E_BOUNDS;
}

static HRESULT WINAPI usage_vv_get_Size( IVectorView_PointerDeviceUsage *iface, UINT32 *value )
{
    if (!value) return E_INVALIDARG;
    *value = 0;
    return S_OK;
}

static HRESULT WINAPI usage_vv_IndexOf( IVectorView_PointerDeviceUsage *iface, PointerDeviceUsage element, UINT32 *index, boolean *found )
{
    if (index) *index = 0;
    if (found) *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI usage_vv_GetMany( IVectorView_PointerDeviceUsage *iface, UINT32 start, UINT32 capacity, PointerDeviceUsage *items, UINT32 *actual )
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const struct IVectorView_PointerDeviceUsageVtbl usage_vv_vtbl =
{
    usage_vv_QueryInterface,
    usage_vv_AddRef,
    usage_vv_Release,
    usage_vv_GetIids,
    usage_vv_GetRuntimeClassName,
    usage_vv_GetTrustLevel,
    usage_vv_GetAt,
    usage_vv_get_Size,
    usage_vv_IndexOf,
    usage_vv_GetMany,
};

DEFINE_IINSPECTABLE_( usage_iterable, IIterable_PointerDeviceUsage, struct usage_vector_view,
                      impl_from_usage_iterable, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI usage_iterable_First( IIterable_PointerDeviceUsage *iface, IIterator_PointerDeviceUsage **first )
{
    struct usage_iterator *iter;
    if (!first) return E_INVALIDARG;
    if (!(iter = calloc( 1, sizeof(*iter) ))) return E_OUTOFMEMORY;
    iter->IIterator_iface.lpVtbl = &usage_iter_vtbl;
    iter->ref = 1;
    *first = &iter->IIterator_iface;
    return S_OK;
}

static const struct IIterable_PointerDeviceUsageVtbl usage_iterable_vtbl =
{
    usage_iterable_QueryInterface,
    usage_iterable_AddRef,
    usage_iterable_Release,
    usage_iterable_GetIids,
    usage_iterable_GetRuntimeClassName,
    usage_iterable_GetTrustLevel,
    usage_iterable_First,
};

/* ============================================================================
 * PointerDevice
 * ============================================================================ */

struct pointer_device
{
    IPointerDevice IPointerDevice_iface;
    IPointerDevice2 IPointerDevice2_iface;
    LONG ref;
    PointerDeviceType type;
};

static inline struct pointer_device *impl_from_IPointerDevice( IPointerDevice *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_device, IPointerDevice_iface );
}

static HRESULT WINAPI pointer_dev_QueryInterface( IPointerDevice *iface, REFIID iid, void **out )
{
    struct pointer_device *impl = impl_from_IPointerDevice( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IPointerDevice ))
    {
        *out = &impl->IPointerDevice_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPointerDevice2 ))
    {
        *out = &impl->IPointerDevice2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI pointer_dev_AddRef( IPointerDevice *iface )
{
    return InterlockedIncrement( &impl_from_IPointerDevice( iface )->ref );
}

static ULONG WINAPI pointer_dev_Release( IPointerDevice *iface )
{
    struct pointer_device *impl = impl_from_IPointerDevice( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI pointer_dev_GetIids( IPointerDevice *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IPointerDevice;
    arr[1] = IID_IPointerDevice2;
    *iid_count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI pointer_dev_GetRuntimeClassName( IPointerDevice *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Devices_Input_PointerDevice,
                                wcslen( RuntimeClass_Windows_Devices_Input_PointerDevice ),
                                class_name );
}

static HRESULT WINAPI pointer_dev_GetTrustLevel( IPointerDevice *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pointer_dev_get_PointerDeviceType( IPointerDevice *iface, PointerDeviceType *value )
{
    struct pointer_device *impl = impl_from_IPointerDevice( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->type;
    return S_OK;
}

static HRESULT WINAPI pointer_dev_get_IsIntegrated( IPointerDevice *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI pointer_dev_get_MaxContacts( IPointerDevice *iface, UINT32 *value )
{
    if (!value) return E_INVALIDARG;
    *value = 1;
    return S_OK;
}

static void get_screen_rect( Rect *rc )
{
    INT32 w = GetSystemMetrics( SM_CXVIRTUALSCREEN );
    INT32 h = GetSystemMetrics( SM_CYVIRTUALSCREEN );
    if (w <= 0) w = GetSystemMetrics( SM_CXSCREEN );
    if (h <= 0) h = GetSystemMetrics( SM_CYSCREEN );
    if (w <= 0) w = 1920;
    if (h <= 0) h = 1080;
    rc->X = (FLOAT)GetSystemMetrics( SM_XVIRTUALSCREEN );
    rc->Y = (FLOAT)GetSystemMetrics( SM_YVIRTUALSCREEN );
    rc->Width = (FLOAT)w;
    rc->Height = (FLOAT)h;
}

static HRESULT WINAPI pointer_dev_get_PhysicalDeviceRect( IPointerDevice *iface, Rect *value )
{
    if (!value) return E_INVALIDARG;
    get_screen_rect( value );
    return S_OK;
}

static HRESULT WINAPI pointer_dev_get_ScreenRect( IPointerDevice *iface, Rect *value )
{
    if (!value) return E_INVALIDARG;
    get_screen_rect( value );
    return S_OK;
}

static HRESULT WINAPI pointer_dev_get_SupportedUsages( IPointerDevice *iface, IVectorView_PointerDeviceUsage **value )
{
    struct usage_vector_view *vv;
    if (!value) return E_INVALIDARG;
    if (!(vv = calloc( 1, sizeof(*vv) ))) return E_OUTOFMEMORY;
    vv->IVectorView_iface.lpVtbl = &usage_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &usage_iterable_vtbl;
    vv->ref = 1;
    *value = &vv->IVectorView_iface;
    return S_OK;
}

static const struct IPointerDeviceVtbl pointer_dev_vtbl =
{
    pointer_dev_QueryInterface,
    pointer_dev_AddRef,
    pointer_dev_Release,
    pointer_dev_GetIids,
    pointer_dev_GetRuntimeClassName,
    pointer_dev_GetTrustLevel,
    pointer_dev_get_PointerDeviceType,
    pointer_dev_get_IsIntegrated,
    pointer_dev_get_MaxContacts,
    pointer_dev_get_PhysicalDeviceRect,
    pointer_dev_get_ScreenRect,
    pointer_dev_get_SupportedUsages,
};

DEFINE_IINSPECTABLE( pointer_dev2, IPointerDevice2, struct pointer_device, IPointerDevice_iface )

static HRESULT WINAPI pointer_dev2_get_MaxPointersWithZDistance( IPointerDevice2 *iface, UINT32 *value )
{
    if (!value) return E_INVALIDARG;
    *value = 0;
    return S_OK;
}

static const struct IPointerDevice2Vtbl pointer_dev2_vtbl =
{
    pointer_dev2_QueryInterface,
    pointer_dev2_AddRef,
    pointer_dev2_Release,
    pointer_dev2_GetIids,
    pointer_dev2_GetRuntimeClassName,
    pointer_dev2_GetTrustLevel,
    pointer_dev2_get_MaxPointersWithZDistance,
};

HRESULT pointer_device_create( PointerDeviceType type, IPointerDevice **out )
{
    struct pointer_device *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IPointerDevice_iface.lpVtbl = &pointer_dev_vtbl;
    impl->IPointerDevice2_iface.lpVtbl = &pointer_dev2_vtbl;
    impl->ref = 1;
    impl->type = type;
    *out = &impl->IPointerDevice_iface;
    return S_OK;
}

/* IVectorView<PointerDevice*> / IIterable<PointerDevice*> / IIterator<PointerDevice*> */

struct pdev_iterator
{
    IIterator_PointerDevice IIterator_iface;
    LONG ref;
    IPointerDevice *item;
    UINT32 index;
};

static inline struct pdev_iterator *impl_from_pdev_iter( IIterator_PointerDevice *iface )
{
    return CONTAINING_RECORD( iface, struct pdev_iterator, IIterator_iface );
}

static HRESULT WINAPI pdev_iter_QueryInterface( IIterator_PointerDevice *iface, REFIID iid, void **out )
{
    struct pdev_iterator *impl = impl_from_pdev_iter( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_PointerDevice ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI pdev_iter_AddRef( IIterator_PointerDevice *iface )
{
    return InterlockedIncrement( &impl_from_pdev_iter( iface )->ref );
}

static ULONG WINAPI pdev_iter_Release( IIterator_PointerDevice *iface )
{
    struct pdev_iterator *impl = impl_from_pdev_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->item) IPointerDevice_Release( impl->item );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI pdev_iter_GetIids( IIterator_PointerDevice *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_INVALIDARG;
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI pdev_iter_GetRuntimeClassName( IIterator_PointerDevice *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI pdev_iter_GetTrustLevel( IIterator_PointerDevice *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdev_iter_get_Current( IIterator_PointerDevice *iface, IPointerDevice **value )
{
    struct pdev_iterator *impl = impl_from_pdev_iter( iface );
    if (!value) return E_INVALIDARG;
    if (impl->index != 0 || !impl->item)
    {
        *value = NULL;
        return E_BOUNDS;
    }
    IPointerDevice_AddRef( impl->item );
    *value = impl->item;
    return S_OK;
}

static HRESULT WINAPI pdev_iter_get_HasCurrent( IIterator_PointerDevice *iface, boolean *value )
{
    struct pdev_iterator *impl = impl_from_pdev_iter( iface );
    if (!value) return E_INVALIDARG;
    *value = (impl->index == 0 && impl->item != NULL) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI pdev_iter_MoveNext( IIterator_PointerDevice *iface, boolean *value )
{
    struct pdev_iterator *impl = impl_from_pdev_iter( iface );
    if (!value) return E_INVALIDARG;
    if (impl->index == 0) impl->index = 1;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI pdev_iter_GetMany( IIterator_PointerDevice *iface, UINT32 capacity, IPointerDevice **items, UINT32 *actual )
{
    struct pdev_iterator *impl = impl_from_pdev_iter( iface );
    if (!actual) return E_INVALIDARG;
    if (impl->index == 0 && capacity > 0 && items && impl->item)
    {
        IPointerDevice_AddRef( impl->item );
        items[0] = impl->item;
        impl->index = 1;
        *actual = 1;
    }
    else
    {
        *actual = 0;
    }
    return S_OK;
}

static const struct IIterator_PointerDeviceVtbl pdev_iter_vtbl =
{
    pdev_iter_QueryInterface,
    pdev_iter_AddRef,
    pdev_iter_Release,
    pdev_iter_GetIids,
    pdev_iter_GetRuntimeClassName,
    pdev_iter_GetTrustLevel,
    pdev_iter_get_Current,
    pdev_iter_get_HasCurrent,
    pdev_iter_MoveNext,
    pdev_iter_GetMany,
};

struct pdev_vector_view
{
    IVectorView_PointerDevice IVectorView_iface;
    IIterable_PointerDevice IIterable_iface;
    LONG ref;
    IPointerDevice *item;
};

static inline struct pdev_vector_view *impl_from_pdev_vv( IVectorView_PointerDevice *iface )
{
    return CONTAINING_RECORD( iface, struct pdev_vector_view, IVectorView_iface );
}

static HRESULT WINAPI pdev_vv_QueryInterface( IVectorView_PointerDevice *iface, REFIID iid, void **out )
{
    struct pdev_vector_view *impl = impl_from_pdev_vv( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_PointerDevice ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_PointerDevice ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI pdev_vv_AddRef( IVectorView_PointerDevice *iface )
{
    return InterlockedIncrement( &impl_from_pdev_vv( iface )->ref );
}

static ULONG WINAPI pdev_vv_Release( IVectorView_PointerDevice *iface )
{
    struct pdev_vector_view *impl = impl_from_pdev_vv( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->item) IPointerDevice_Release( impl->item );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI pdev_vv_GetIids( IVectorView_PointerDevice *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IVectorView_PointerDevice;
    arr[1] = IID_IIterable_PointerDevice;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI pdev_vv_GetRuntimeClassName( IVectorView_PointerDevice *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI pdev_vv_GetTrustLevel( IVectorView_PointerDevice *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdev_vv_GetAt( IVectorView_PointerDevice *iface, UINT32 index, IPointerDevice **value )
{
    struct pdev_vector_view *impl = impl_from_pdev_vv( iface );
    if (!value) return E_INVALIDARG;
    if (index != 0 || !impl->item)
    {
        *value = NULL;
        return E_BOUNDS;
    }
    IPointerDevice_AddRef( impl->item );
    *value = impl->item;
    return S_OK;
}

static HRESULT WINAPI pdev_vv_get_Size( IVectorView_PointerDevice *iface, UINT32 *value )
{
    struct pdev_vector_view *impl = impl_from_pdev_vv( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->item ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI pdev_vv_IndexOf( IVectorView_PointerDevice *iface, IPointerDevice *element, UINT32 *index, boolean *found )
{
    struct pdev_vector_view *impl = impl_from_pdev_vv( iface );
    if (index) *index = 0;
    if (found) *found = (element && element == impl->item) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI pdev_vv_GetMany( IVectorView_PointerDevice *iface, UINT32 start, UINT32 capacity, IPointerDevice **items, UINT32 *actual )
{
    struct pdev_vector_view *impl = impl_from_pdev_vv( iface );
    if (!actual) return E_INVALIDARG;
    if (start == 0 && capacity > 0 && items && impl->item)
    {
        IPointerDevice_AddRef( impl->item );
        items[0] = impl->item;
        *actual = 1;
    }
    else
    {
        *actual = 0;
    }
    return S_OK;
}

static const struct IVectorView_PointerDeviceVtbl pdev_vv_vtbl =
{
    pdev_vv_QueryInterface,
    pdev_vv_AddRef,
    pdev_vv_Release,
    pdev_vv_GetIids,
    pdev_vv_GetRuntimeClassName,
    pdev_vv_GetTrustLevel,
    pdev_vv_GetAt,
    pdev_vv_get_Size,
    pdev_vv_IndexOf,
    pdev_vv_GetMany,
};

DEFINE_IINSPECTABLE_( pdev_iterable, IIterable_PointerDevice, struct pdev_vector_view,
                      impl_from_pdev_iterable, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI pdev_iterable_First( IIterable_PointerDevice *iface, IIterator_PointerDevice **first )
{
    struct pdev_vector_view *impl = impl_from_pdev_iterable( iface );
    struct pdev_iterator *iter;
    if (!first) return E_INVALIDARG;
    if (!(iter = calloc( 1, sizeof(*iter) ))) return E_OUTOFMEMORY;
    iter->IIterator_iface.lpVtbl = &pdev_iter_vtbl;
    iter->ref = 1;
    iter->item = impl->item;
    if (iter->item) IPointerDevice_AddRef( iter->item );
    iter->index = 0;
    *first = &iter->IIterator_iface;
    return S_OK;
}

static const struct IIterable_PointerDeviceVtbl pdev_iterable_vtbl =
{
    pdev_iterable_QueryInterface,
    pdev_iterable_AddRef,
    pdev_iterable_Release,
    pdev_iterable_GetIids,
    pdev_iterable_GetRuntimeClassName,
    pdev_iterable_GetTrustLevel,
    pdev_iterable_First,
};

/* ============================================================================
 * MouseDevice
 * ============================================================================ */

struct mouse_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_MouseDevice_MouseEventArgs *handler;
};

struct mouse_device
{
    IMouseDevice IMouseDevice_iface;
    struct weak_reference_source weak_reference_source;
    CRITICAL_SECTION cs;
    struct list handlers;
    INT64 next_token;
};

static inline struct mouse_device *impl_from_IMouseDevice( IMouseDevice *iface )
{
    return CONTAINING_RECORD( iface, struct mouse_device, IMouseDevice_iface );
}

static HRESULT WINAPI mouse_dev_QueryInterface( IMouseDevice *iface, REFIID iid, void **out )
{
    struct mouse_device *impl = impl_from_IMouseDevice( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMouseDevice ))
    {
        *out = &impl->IMouseDevice_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->weak_reference_source.IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef( &impl->weak_reference_source.IWeakReferenceSource_iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI mouse_dev_AddRef( IMouseDevice *iface )
{
    return weak_reference_strong_add_ref( &impl_from_IMouseDevice( iface )->weak_reference_source );
}

static ULONG WINAPI mouse_dev_Release( IMouseDevice *iface )
{
    struct mouse_device *impl = impl_from_IMouseDevice( iface );
    ULONG ref = weak_reference_strong_release( &impl->weak_reference_source );
    if (!ref)
    {
        struct mouse_handler_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->handlers, struct mouse_handler_entry, entry )
        {
            list_remove( &e->entry );
            if (e->handler) ITypedEventHandler_MouseDevice_MouseEventArgs_Release( e->handler );
            free( e );
        }
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI mouse_dev_GetIids( IMouseDevice *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IMouseDevice;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI mouse_dev_GetRuntimeClassName( IMouseDevice *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Devices_Input_MouseDevice,
                                wcslen( RuntimeClass_Windows_Devices_Input_MouseDevice ),
                                class_name );
}

static HRESULT WINAPI mouse_dev_GetTrustLevel( IMouseDevice *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mouse_dev_add_MouseMoved( IMouseDevice *iface,
    ITypedEventHandler_MouseDevice_MouseEventArgs *handler, EventRegistrationToken *cookie )
{
    struct mouse_device *impl = impl_from_IMouseDevice( iface );
    struct mouse_handler_entry *e;

    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );

    if (!handler || !cookie) return E_INVALIDARG;
    if (!(e = calloc( 1, sizeof(*e) ))) return E_OUTOFMEMORY;

    EnterCriticalSection( &impl->cs );
    e->token.value = ++impl->next_token;
    e->handler = handler;
    ITypedEventHandler_MouseDevice_MouseEventArgs_AddRef( handler );
    list_add_tail( &impl->handlers, &e->entry );
    *cookie = e->token;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI mouse_dev_remove_MouseMoved( IMouseDevice *iface, EventRegistrationToken cookie )
{
    struct mouse_device *impl = impl_from_IMouseDevice( iface );
    struct mouse_handler_entry *e, *next;

    TRACE( "iface %p, cookie %I64d.\n", iface, cookie.value );

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->handlers, struct mouse_handler_entry, entry )
    {
        if (e->token.value == cookie.value)
        {
            list_remove( &e->entry );
            if (e->handler) ITypedEventHandler_MouseDevice_MouseEventArgs_Release( e->handler );
            free( e );
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const struct IMouseDeviceVtbl mouse_dev_vtbl =
{
    mouse_dev_QueryInterface,
    mouse_dev_AddRef,
    mouse_dev_Release,
    mouse_dev_GetIids,
    mouse_dev_GetRuntimeClassName,
    mouse_dev_GetTrustLevel,
    mouse_dev_add_MouseMoved,
    mouse_dev_remove_MouseMoved,
};

/* ============================================================================
 * Activation Factories
 * ============================================================================ */

struct simple_cap_factory
{
    IActivationFactory IActivationFactory_iface;
    const WCHAR *class_name;
    HRESULT (*create_fn)( IInspectable **instance );
    LONG ref;
};

static inline struct simple_cap_factory *impl_from_cap_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct simple_cap_factory, IActivationFactory_iface );
}

static HRESULT WINAPI cap_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct simple_cap_factory *impl = impl_from_cap_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI cap_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_cap_factory( iface )->ref );
}

static ULONG WINAPI cap_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_cap_factory( iface )->ref );
}

static HRESULT WINAPI cap_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI cap_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    struct simple_cap_factory *impl = impl_from_cap_factory( iface );
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( impl->class_name, wcslen( impl->class_name ), name );
}

static HRESULT WINAPI cap_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cap_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct simple_cap_factory *impl = impl_from_cap_factory( iface );
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    return impl->create_fn( instance );
}

static const struct IActivationFactoryVtbl cap_factory_vtbl =
{
    cap_factory_QueryInterface,
    cap_factory_AddRef,
    cap_factory_Release,
    cap_factory_GetIids,
    cap_factory_GetRuntimeClassName,
    cap_factory_GetTrustLevel,
    cap_factory_ActivateInstance,
};

static HRESULT create_mouse_capabilities( IInspectable **out )
{
    struct mouse_capabilities *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMouseCapabilities_iface.lpVtbl = &mouse_cap_vtbl;
    impl->ref = 1;
    *out = (IInspectable *)&impl->IMouseCapabilities_iface;
    return S_OK;
}

static HRESULT create_keyboard_capabilities( IInspectable **out )
{
    struct keyboard_capabilities *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IKeyboardCapabilities_iface.lpVtbl = &kbd_cap_vtbl;
    impl->ref = 1;
    *out = (IInspectable *)&impl->IKeyboardCapabilities_iface;
    return S_OK;
}

static HRESULT create_touch_capabilities( IInspectable **out )
{
    struct touch_capabilities *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ITouchCapabilities_iface.lpVtbl = &touch_cap_vtbl;
    impl->ref = 1;
    *out = (IInspectable *)&impl->ITouchCapabilities_iface;
    return S_OK;
}

static struct simple_cap_factory mouse_cap_factory_impl =
{
    {&cap_factory_vtbl},
    RuntimeClass_Windows_Devices_Input_MouseCapabilities,
    create_mouse_capabilities,
    1,
};

static struct simple_cap_factory kbd_cap_factory_impl =
{
    {&cap_factory_vtbl},
    RuntimeClass_Windows_Devices_Input_KeyboardCapabilities,
    create_keyboard_capabilities,
    1,
};

static struct simple_cap_factory touch_cap_factory_impl =
{
    {&cap_factory_vtbl},
    RuntimeClass_Windows_Devices_Input_TouchCapabilities,
    create_touch_capabilities,
    1,
};

/* PointerDevice Statics Factory */

struct pointer_device_statics
{
    IActivationFactory IActivationFactory_iface;
    IPointerDeviceStatics IPointerDeviceStatics_iface;
    LONG ref;
};

static inline struct pointer_device_statics *impl_from_pdev_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_device_statics, IActivationFactory_iface );
}

static HRESULT WINAPI pdev_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct pointer_device_statics *impl = impl_from_pdev_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPointerDeviceStatics ))
    {
        *out = &impl->IPointerDeviceStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI pdev_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_pdev_factory( iface )->ref );
}

static ULONG WINAPI pdev_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_pdev_factory( iface )->ref );
}

static HRESULT WINAPI pdev_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IPointerDeviceStatics;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI pdev_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Devices_Input_PointerDevice,
                                wcslen( RuntimeClass_Windows_Devices_Input_PointerDevice ),
                                name );
}

static HRESULT WINAPI pdev_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdev_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl pdev_factory_vtbl =
{
    pdev_factory_QueryInterface,
    pdev_factory_AddRef,
    pdev_factory_Release,
    pdev_factory_GetIids,
    pdev_factory_GetRuntimeClassName,
    pdev_factory_GetTrustLevel,
    pdev_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( pdev_statics, IPointerDeviceStatics, struct pointer_device_statics, IActivationFactory_iface )

static HRESULT WINAPI pdev_statics_GetPointerDevice( IPointerDeviceStatics *iface, UINT32 pointer_id, IPointerDevice **pointer_device )
{
    TRACE( "iface %p, pointer_id %u, pointer_device %p.\n", iface, pointer_id, pointer_device );
    if (!pointer_device) return E_INVALIDARG;
    return pointer_device_create( PointerDeviceType_Mouse, pointer_device );
}

static HRESULT WINAPI pdev_statics_GetPointerDevices( IPointerDeviceStatics *iface, IVectorView_PointerDevice **pointer_devices )
{
    struct pdev_vector_view *vv;
    IPointerDevice *dev = NULL;
    HRESULT hr;

    TRACE( "iface %p, pointer_devices %p.\n", iface, pointer_devices );

    if (!pointer_devices) return E_INVALIDARG;
    *pointer_devices = NULL;

    hr = pointer_device_create( PointerDeviceType_Mouse, &dev );
    if (FAILED(hr)) return hr;

    if (!(vv = calloc( 1, sizeof(*vv) )))
    {
        IPointerDevice_Release( dev );
        return E_OUTOFMEMORY;
    }

    vv->IVectorView_iface.lpVtbl = &pdev_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &pdev_iterable_vtbl;
    vv->ref = 1;
    vv->item = dev;
    *pointer_devices = &vv->IVectorView_iface;
    return S_OK;
}

static const struct IPointerDeviceStaticsVtbl pdev_statics_vtbl =
{
    pdev_statics_QueryInterface,
    pdev_statics_AddRef,
    pdev_statics_Release,
    pdev_statics_GetIids,
    pdev_statics_GetRuntimeClassName,
    pdev_statics_GetTrustLevel,
    pdev_statics_GetPointerDevice,
    pdev_statics_GetPointerDevices,
};

static struct pointer_device_statics pointer_device_statics_impl =
{
    {&pdev_factory_vtbl},
    {&pdev_statics_vtbl},
    1,
};

/* MouseDevice Statics Factory */

struct mouse_device_statics
{
    IActivationFactory IActivationFactory_iface;
    IMouseDeviceStatics IMouseDeviceStatics_iface;
    LONG ref;
};

static inline struct mouse_device_statics *impl_from_mdev_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct mouse_device_statics, IActivationFactory_iface );
}

static HRESULT WINAPI mdev_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct mouse_device_statics *impl = impl_from_mdev_factory( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_ui )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMouseDeviceStatics ))
    {
        *out = &impl->IMouseDeviceStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI mdev_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_mdev_factory( iface )->ref );
}

static ULONG WINAPI mdev_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_mdev_factory( iface )->ref );
}

static HRESULT WINAPI mdev_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IMouseDeviceStatics;
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI mdev_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Devices_Input_MouseDevice,
                                wcslen( RuntimeClass_Windows_Devices_Input_MouseDevice ),
                                name );
}

static HRESULT WINAPI mdev_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mdev_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl mdev_factory_vtbl =
{
    mdev_factory_QueryInterface,
    mdev_factory_AddRef,
    mdev_factory_Release,
    mdev_factory_GetIids,
    mdev_factory_GetRuntimeClassName,
    mdev_factory_GetTrustLevel,
    mdev_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( mdev_statics, IMouseDeviceStatics, struct mouse_device_statics, IActivationFactory_iface )

static HRESULT WINAPI mdev_statics_GetForCurrentView( IMouseDeviceStatics *iface, IMouseDevice **mouse_device )
{
    struct mouse_device *impl;
    HRESULT hr;

    TRACE( "iface %p, mouse_device %p.\n", iface, mouse_device );

    if (!mouse_device) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMouseDevice_iface.lpVtbl = &mouse_dev_vtbl;
    if (FAILED(hr = weak_reference_source_init( &impl->weak_reference_source, (IUnknown *)&impl->IMouseDevice_iface )))
    {
        free( impl );
        return hr;
    }
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->handlers );
    *mouse_device = &impl->IMouseDevice_iface;
    return S_OK;
}

static const struct IMouseDeviceStaticsVtbl mdev_statics_vtbl =
{
    mdev_statics_QueryInterface,
    mdev_statics_AddRef,
    mdev_statics_Release,
    mdev_statics_GetIids,
    mdev_statics_GetRuntimeClassName,
    mdev_statics_GetTrustLevel,
    mdev_statics_GetForCurrentView,
};

static struct mouse_device_statics mouse_device_statics_impl =
{
    {&mdev_factory_vtbl},
    {&mdev_statics_vtbl},
    1,
};

IActivationFactory *mouse_capabilities_factory = &mouse_cap_factory_impl.IActivationFactory_iface;
IActivationFactory *keyboard_capabilities_factory = &kbd_cap_factory_impl.IActivationFactory_iface;
IActivationFactory *touch_capabilities_factory = &touch_cap_factory_impl.IActivationFactory_iface;
IActivationFactory *pointer_device_factory = &pointer_device_statics_impl.IActivationFactory_iface;
IActivationFactory *mouse_device_factory = &mouse_device_statics_impl.IActivationFactory_iface;
