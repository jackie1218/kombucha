/* WinRT Windows.UI.StartScreen JumpList & JumpListItem implementation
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

#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(twinapi);

/* Local WinRT ABI definitions for Windows.UI.StartScreen.JumpList & JumpListItem
 * (kept self-contained with zero dependency on windows.ui.startscreen.h).
 */

enum jump_list_system_group_kind
{
    JL_SYSTEM_GROUP_NONE     = 0,
    JL_SYSTEM_GROUP_FREQUENT = 1,
    JL_SYSTEM_GROUP_RECENT   = 2,
};

enum jump_list_item_kind
{
    JL_ITEM_KIND_ARGUMENTS = 0,
    JL_ITEM_KIND_SEPARATOR = 1,
};

static const IID IID_IJumpListStatics_local =
    { 0xa7e0c681, 0xe67e, 0x4b74, { 0x82, 0x50, 0x3f, 0x32, 0x2c, 0x4d, 0x92, 0xc3 } };
static const IID IID_IJumpList_local =
    { 0xb0234c3e, 0xcd6f, 0x4cb6, { 0xa6, 0x11, 0x61, 0xfd, 0x50, 0x5f, 0x3e, 0xd1 } };
static const IID IID_IJumpListItemStatics_local =
    { 0xf1bfc4e8, 0xc7aa, 0x49cb, { 0x8d, 0xde, 0xec, 0xfc, 0xcd, 0x7a, 0xd7, 0xe4 } };
static const IID IID_IJumpListItem_local =
    { 0x7adb6717, 0x8b5d, 0x4820, { 0x99, 0x5b, 0x9b, 0x41, 0x8d, 0xbe, 0x48, 0xb0 } };
static const IID IID_IAsyncOperation_JumpList_local =
    { 0x1c008c58, 0x733b, 0x5b42, { 0x96, 0x2a, 0xb3, 0x33, 0x28, 0x23, 0x6c, 0xd3 } };
static const IID IID_IAsyncOperationCompletedHandler_JumpList_local =
    { 0x3c047c6a, 0xc55b, 0x5485, { 0xb6, 0x73, 0x8d, 0x4b, 0xd7, 0xc3, 0x42, 0xe2 } };
static const IID IID_IVector_JumpListItem_local =
    { 0xaf8f3fb2, 0xf179, 0x5f0a, { 0xaa, 0x09, 0x28, 0x94, 0x2e, 0xed, 0xf6, 0x25 } };
static const IID IID_IVectorView_JumpListItem_local =
    { 0xbe418be9, 0xab72, 0x56b0, { 0xb6, 0xd3, 0xec, 0x70, 0xef, 0x11, 0xf6, 0x63 } };
static const IID IID_IIterable_JumpListItem_local =
    { 0x130a7274, 0x1afb, 0x5c10, { 0xab, 0xea, 0x61, 0xd8, 0x16, 0x92, 0xa4, 0x96 } };
static const IID IID_IIterator_JumpListItem_local =
    { 0xf69f5cc4, 0x004f, 0x53eb, { 0x89, 0xe6, 0x78, 0x6e, 0x46, 0x05, 0x88, 0xa4 } };

typedef struct IJumpList_local IJumpList_local;
typedef struct IJumpListStatics_local IJumpListStatics_local;
typedef struct IJumpListItem_local IJumpListItem_local;
typedef struct IJumpListItemStatics_local IJumpListItemStatics_local;
typedef struct IAsyncOperation_JumpList_local IAsyncOperation_JumpList_local;
typedef struct IAsyncOperationCompletedHandler_JumpList_local IAsyncOperationCompletedHandler_JumpList_local;
typedef struct IVector_JumpListItem_local IVector_JumpListItem_local;
typedef struct IVectorView_JumpListItem_local IVectorView_JumpListItem_local;
typedef struct IIterable_JumpListItem_local IIterable_JumpListItem_local;
typedef struct IIterator_JumpListItem_local IIterator_JumpListItem_local;

typedef struct IJumpListItem_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IJumpListItem_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IJumpListItem_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IJumpListItem_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IJumpListItem_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IJumpListItem_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IJumpListItem_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *get_Kind)( IJumpListItem_local *This, INT32 *value );
    HRESULT (STDMETHODCALLTYPE *get_Arguments)( IJumpListItem_local *This, HSTRING *value );
    HRESULT (STDMETHODCALLTYPE *get_RemovedByUser)( IJumpListItem_local *This, boolean *value );
    HRESULT (STDMETHODCALLTYPE *get_Description)( IJumpListItem_local *This, HSTRING *value );
    HRESULT (STDMETHODCALLTYPE *put_Description)( IJumpListItem_local *This, HSTRING value );
    HRESULT (STDMETHODCALLTYPE *get_DisplayName)( IJumpListItem_local *This, HSTRING *value );
    HRESULT (STDMETHODCALLTYPE *put_DisplayName)( IJumpListItem_local *This, HSTRING value );
    HRESULT (STDMETHODCALLTYPE *get_GroupName)( IJumpListItem_local *This, HSTRING *value );
    HRESULT (STDMETHODCALLTYPE *put_GroupName)( IJumpListItem_local *This, HSTRING value );
    HRESULT (STDMETHODCALLTYPE *get_Logo)( IJumpListItem_local *This, IUriRuntimeClass **value );
    HRESULT (STDMETHODCALLTYPE *put_Logo)( IJumpListItem_local *This, IUriRuntimeClass *value );
} IJumpListItem_localVtbl;

struct IJumpListItem_local
{
    const IJumpListItem_localVtbl *lpVtbl;
};

typedef struct IJumpListItemStatics_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IJumpListItemStatics_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IJumpListItemStatics_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IJumpListItemStatics_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IJumpListItemStatics_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IJumpListItemStatics_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IJumpListItemStatics_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *CreateWithArguments)( IJumpListItemStatics_local *This, HSTRING arguments, HSTRING display_name, IJumpListItem_local **result );
    HRESULT (STDMETHODCALLTYPE *CreateSeparator)( IJumpListItemStatics_local *This, IJumpListItem_local **result );
} IJumpListItemStatics_localVtbl;

struct IJumpListItemStatics_local
{
    const IJumpListItemStatics_localVtbl *lpVtbl;
};

typedef struct IIterator_JumpListItem_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IIterator_JumpListItem_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IIterator_JumpListItem_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IIterator_JumpListItem_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IIterator_JumpListItem_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IIterator_JumpListItem_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IIterator_JumpListItem_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *get_Current)( IIterator_JumpListItem_local *This, IJumpListItem_local **value );
    HRESULT (STDMETHODCALLTYPE *get_HasCurrent)( IIterator_JumpListItem_local *This, boolean *value );
    HRESULT (STDMETHODCALLTYPE *MoveNext)( IIterator_JumpListItem_local *This, boolean *value );
    HRESULT (STDMETHODCALLTYPE *GetMany)( IIterator_JumpListItem_local *This, UINT32 items_size, IJumpListItem_local **items, UINT32 *value );
} IIterator_JumpListItem_localVtbl;

struct IIterator_JumpListItem_local
{
    const IIterator_JumpListItem_localVtbl *lpVtbl;
};

typedef struct IIterable_JumpListItem_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IIterable_JumpListItem_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IIterable_JumpListItem_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IIterable_JumpListItem_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IIterable_JumpListItem_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IIterable_JumpListItem_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IIterable_JumpListItem_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *First)( IIterable_JumpListItem_local *This, IIterator_JumpListItem_local **value );
} IIterable_JumpListItem_localVtbl;

struct IIterable_JumpListItem_local
{
    const IIterable_JumpListItem_localVtbl *lpVtbl;
};

typedef struct IVectorView_JumpListItem_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IVectorView_JumpListItem_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IVectorView_JumpListItem_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IVectorView_JumpListItem_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IVectorView_JumpListItem_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IVectorView_JumpListItem_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IVectorView_JumpListItem_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *GetAt)( IVectorView_JumpListItem_local *This, UINT32 index, IJumpListItem_local **value );
    HRESULT (STDMETHODCALLTYPE *get_Size)( IVectorView_JumpListItem_local *This, UINT32 *value );
    HRESULT (STDMETHODCALLTYPE *IndexOf)( IVectorView_JumpListItem_local *This, IJumpListItem_local *element, UINT32 *index, boolean *value );
    HRESULT (STDMETHODCALLTYPE *GetMany)( IVectorView_JumpListItem_local *This, UINT32 start_index, UINT32 items_size, IJumpListItem_local **items, UINT32 *value );
} IVectorView_JumpListItem_localVtbl;

struct IVectorView_JumpListItem_local
{
    const IVectorView_JumpListItem_localVtbl *lpVtbl;
};

typedef struct IVector_JumpListItem_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IVector_JumpListItem_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IVector_JumpListItem_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IVector_JumpListItem_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IVector_JumpListItem_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IVector_JumpListItem_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IVector_JumpListItem_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *GetAt)( IVector_JumpListItem_local *This, UINT32 index, IJumpListItem_local **value );
    HRESULT (STDMETHODCALLTYPE *get_Size)( IVector_JumpListItem_local *This, UINT32 *value );
    HRESULT (STDMETHODCALLTYPE *GetView)( IVector_JumpListItem_local *This, IVectorView_JumpListItem_local **value );
    HRESULT (STDMETHODCALLTYPE *IndexOf)( IVector_JumpListItem_local *This, IJumpListItem_local *element, UINT32 *index, boolean *value );
    HRESULT (STDMETHODCALLTYPE *SetAt)( IVector_JumpListItem_local *This, UINT32 index, IJumpListItem_local *value );
    HRESULT (STDMETHODCALLTYPE *InsertAt)( IVector_JumpListItem_local *This, UINT32 index, IJumpListItem_local *value );
    HRESULT (STDMETHODCALLTYPE *RemoveAt)( IVector_JumpListItem_local *This, UINT32 index );
    HRESULT (STDMETHODCALLTYPE *Append)( IVector_JumpListItem_local *This, IJumpListItem_local *value );
    HRESULT (STDMETHODCALLTYPE *RemoveAtEnd)( IVector_JumpListItem_local *This );
    HRESULT (STDMETHODCALLTYPE *Clear)( IVector_JumpListItem_local *This );
    HRESULT (STDMETHODCALLTYPE *GetMany)( IVector_JumpListItem_local *This, UINT32 start_index, UINT32 items_size, IJumpListItem_local **items, UINT32 *value );
    HRESULT (STDMETHODCALLTYPE *ReplaceAll)( IVector_JumpListItem_local *This, UINT32 count, IJumpListItem_local **items );
} IVector_JumpListItem_localVtbl;

struct IVector_JumpListItem_local
{
    const IVector_JumpListItem_localVtbl *lpVtbl;
};

typedef struct IJumpList_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IJumpList_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IJumpList_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IJumpList_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IJumpList_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IJumpList_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IJumpList_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *get_Items)( IJumpList_local *This, IVector_JumpListItem_local **value );
    HRESULT (STDMETHODCALLTYPE *get_SystemGroupKind)( IJumpList_local *This, INT32 *value );
    HRESULT (STDMETHODCALLTYPE *put_SystemGroupKind)( IJumpList_local *This, INT32 value );
    HRESULT (STDMETHODCALLTYPE *SaveAsync)( IJumpList_local *This, IAsyncAction **result );
} IJumpList_localVtbl;

struct IJumpList_local
{
    const IJumpList_localVtbl *lpVtbl;
};

typedef struct IAsyncOperationCompletedHandler_JumpList_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAsyncOperationCompletedHandler_JumpList_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAsyncOperationCompletedHandler_JumpList_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IAsyncOperationCompletedHandler_JumpList_local *This );
    HRESULT (STDMETHODCALLTYPE *Invoke)( IAsyncOperationCompletedHandler_JumpList_local *This, IAsyncOperation_JumpList_local *info, AsyncStatus status );
} IAsyncOperationCompletedHandler_JumpList_localVtbl;

struct IAsyncOperationCompletedHandler_JumpList_local
{
    const IAsyncOperationCompletedHandler_JumpList_localVtbl *lpVtbl;
};

typedef struct IAsyncOperation_JumpList_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAsyncOperation_JumpList_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAsyncOperation_JumpList_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IAsyncOperation_JumpList_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IAsyncOperation_JumpList_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IAsyncOperation_JumpList_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IAsyncOperation_JumpList_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *put_Completed)( IAsyncOperation_JumpList_local *This, IAsyncOperationCompletedHandler_JumpList_local *handler );
    HRESULT (STDMETHODCALLTYPE *get_Completed)( IAsyncOperation_JumpList_local *This, IAsyncOperationCompletedHandler_JumpList_local **handler );
    HRESULT (STDMETHODCALLTYPE *GetResults)( IAsyncOperation_JumpList_local *This, IJumpList_local **results );
} IAsyncOperation_JumpList_localVtbl;

struct IAsyncOperation_JumpList_local
{
    const IAsyncOperation_JumpList_localVtbl *lpVtbl;
};

typedef struct IJumpListStatics_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IJumpListStatics_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IJumpListStatics_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( IJumpListStatics_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IJumpListStatics_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IJumpListStatics_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IJumpListStatics_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *LoadCurrentAsync)( IJumpListStatics_local *This, IAsyncOperation_JumpList_local **result );
    HRESULT (STDMETHODCALLTYPE *IsSupported)( IJumpListStatics_local *This, boolean *result );
} IJumpListStatics_localVtbl;

struct IJumpListStatics_local
{
    const IJumpListStatics_localVtbl *lpVtbl;
};

/* =========================================================================
 * JumpListItem instance
 * ========================================================================= */

struct jumplist_item
{
    IJumpListItem_local IJumpListItem_iface;
    LONG ref;
    SRWLOCK lock;
    INT32 kind;
    boolean removed_by_user;
    HSTRING arguments;
    HSTRING description;
    HSTRING display_name;
    HSTRING group_name;
    IUriRuntimeClass *logo;
};

static inline struct jumplist_item *impl_from_IJumpListItem_local( IJumpListItem_local *iface )
{
    return CONTAINING_RECORD( iface, struct jumplist_item, IJumpListItem_iface );
}

static HRESULT WINAPI jli_QueryInterface( IJumpListItem_local *iface, REFIID iid, void **out )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IJumpListItem_local ))
    {
        *out = &impl->IJumpListItem_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI jli_AddRef( IJumpListItem_local *iface )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI jli_Release( IJumpListItem_local *iface )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        WindowsDeleteString( impl->arguments );
        WindowsDeleteString( impl->description );
        WindowsDeleteString( impl->display_name );
        WindowsDeleteString( impl->group_name );
        if (impl->logo) IUriRuntimeClass_Release( impl->logo );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI jli_GetIids( IJumpListItem_local *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IJumpListItem_local;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI jli_GetRuntimeClassName( IJumpListItem_local *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.UI.StartScreen.JumpListItem";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI jli_GetTrustLevel( IJumpListItem_local *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI jli_get_Kind( IJumpListItem_local *iface, INT32 *value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    if (!value) return E_POINTER;
    *value = impl->kind;
    return S_OK;
}

static HRESULT WINAPI jli_get_Arguments( IJumpListItem_local *iface, HSTRING *value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->arguments, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI jli_get_RemovedByUser( IJumpListItem_local *iface, boolean *value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    if (!value) return E_POINTER;
    *value = impl->removed_by_user;
    return S_OK;
}

static HRESULT WINAPI jli_get_Description( IJumpListItem_local *iface, HSTRING *value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->description, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI jli_put_Description( IJumpListItem_local *iface, HSTRING value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->description );
    impl->description = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_get_DisplayName( IJumpListItem_local *iface, HSTRING *value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->display_name, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI jli_put_DisplayName( IJumpListItem_local *iface, HSTRING value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->display_name );
    impl->display_name = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_get_GroupName( IJumpListItem_local *iface, HSTRING *value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->group_name, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI jli_put_GroupName( IJumpListItem_local *iface, HSTRING value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    HSTRING copy = NULL;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString( value, &copy ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->group_name );
    impl->group_name = copy;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_get_Logo( IJumpListItem_local *iface, IUriRuntimeClass **value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->logo;
    if (*value) IUriRuntimeClass_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_put_Logo( IJumpListItem_local *iface, IUriRuntimeClass *value )
{
    struct jumplist_item *impl = impl_from_IJumpListItem_local( iface );
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->logo;
    impl->logo = value;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}

static const IJumpListItem_localVtbl jumplist_item_vtbl =
{
    jli_QueryInterface,
    jli_AddRef,
    jli_Release,
    jli_GetIids,
    jli_GetRuntimeClassName,
    jli_GetTrustLevel,
    jli_get_Kind,
    jli_get_Arguments,
    jli_get_RemovedByUser,
    jli_get_Description,
    jli_put_Description,
    jli_get_DisplayName,
    jli_put_DisplayName,
    jli_get_GroupName,
    jli_put_GroupName,
    jli_get_Logo,
    jli_put_Logo,
};

static HRESULT jumplist_item_create( INT32 kind, HSTRING arguments, HSTRING display_name, IJumpListItem_local **out )
{
    struct jumplist_item *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IJumpListItem_iface.lpVtbl = &jumplist_item_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->kind = kind;
    impl->removed_by_user = FALSE;

    if (arguments && FAILED(hr = WindowsDuplicateString( arguments, &impl->arguments )))
    {
        free( impl );
        return hr;
    }
    if (display_name && FAILED(hr = WindowsDuplicateString( display_name, &impl->display_name )))
    {
        WindowsDeleteString( impl->arguments );
        free( impl );
        return hr;
    }

    *out = &impl->IJumpListItem_iface;
    return S_OK;
}

/* =========================================================================
 * JumpListItem factory
 * ========================================================================= */

struct jumplist_item_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IJumpListItemStatics_local IJumpListItemStatics_iface;
    LONG ref;
};

static inline struct jumplist_item_factory_impl *jli_factory_from_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct jumplist_item_factory_impl, IActivationFactory_iface );
}

static inline struct jumplist_item_factory_impl *jli_factory_from_statics( IJumpListItemStatics_local *iface )
{
    return CONTAINING_RECORD( iface, struct jumplist_item_factory_impl, IJumpListItemStatics_iface );
}

static HRESULT WINAPI jli_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_af( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IJumpListItemStatics_local ))
    {
        *out = &impl->IJumpListItemStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI jli_af_AddRef( IActivationFactory *iface )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_af( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI jli_af_Release( IActivationFactory *iface )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_af( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI jli_af_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IActivationFactory;
    ret[1] = IID_IJumpListItemStatics_local;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI jli_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.UI.StartScreen.JumpListItem";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI jli_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI jli_af_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl jli_af_vtbl =
{
    jli_af_QueryInterface,
    jli_af_AddRef,
    jli_af_Release,
    jli_af_GetIids,
    jli_af_GetRuntimeClassName,
    jli_af_GetTrustLevel,
    jli_af_ActivateInstance,
};

static HRESULT WINAPI jli_statics_QueryInterface( IJumpListItemStatics_local *iface, REFIID iid, void **out )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_statics( iface );
    return jli_af_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI jli_statics_AddRef( IJumpListItemStatics_local *iface )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_statics( iface );
    return jli_af_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI jli_statics_Release( IJumpListItemStatics_local *iface )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_statics( iface );
    return jli_af_Release( &impl->IActivationFactory_iface );
}

static HRESULT WINAPI jli_statics_GetIids( IJumpListItemStatics_local *iface, ULONG *iid_count, IID **iids )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_statics( iface );
    return jli_af_GetIids( &impl->IActivationFactory_iface, iid_count, iids );
}

static HRESULT WINAPI jli_statics_GetRuntimeClassName( IJumpListItemStatics_local *iface, HSTRING *class_name )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_statics( iface );
    return jli_af_GetRuntimeClassName( &impl->IActivationFactory_iface, class_name );
}

static HRESULT WINAPI jli_statics_GetTrustLevel( IJumpListItemStatics_local *iface, TrustLevel *trust_level )
{
    struct jumplist_item_factory_impl *impl = jli_factory_from_statics( iface );
    return jli_af_GetTrustLevel( &impl->IActivationFactory_iface, trust_level );
}

static HRESULT WINAPI jli_statics_CreateWithArguments( IJumpListItemStatics_local *iface,
    HSTRING arguments, HSTRING display_name, IJumpListItem_local **result )
{
    TRACE( "iface %p, arguments %s, display_name %s, result %p.\n",
           iface, debugstr_hstring( arguments ), debugstr_hstring( display_name ), result );
    return jumplist_item_create( JL_ITEM_KIND_ARGUMENTS, arguments, display_name, result );
}

static HRESULT WINAPI jli_statics_CreateSeparator( IJumpListItemStatics_local *iface,
    IJumpListItem_local **result )
{
    TRACE( "iface %p, result %p.\n", iface, result );
    return jumplist_item_create( JL_ITEM_KIND_SEPARATOR, NULL, NULL, result );
}

static const IJumpListItemStatics_localVtbl jli_statics_vtbl =
{
    jli_statics_QueryInterface,
    jli_statics_AddRef,
    jli_statics_Release,
    jli_statics_GetIids,
    jli_statics_GetRuntimeClassName,
    jli_statics_GetTrustLevel,
    jli_statics_CreateWithArguments,
    jli_statics_CreateSeparator,
};

static struct jumplist_item_factory_impl jumplist_item_factory_obj =
{
    { &jli_af_vtbl },
    { &jli_statics_vtbl },
    1,
};

IActivationFactory *jumplist_item_factory = &jumplist_item_factory_obj.IActivationFactory_iface;

/* =========================================================================
 * IVector<JumpListItem*>, IVectorView<JumpListItem*>, IIterator<JumpListItem*>
 * ========================================================================= */

struct jli_iterator
{
    IIterator_JumpListItem_local IIterator_iface;
    LONG ref;
    IJumpListItem_local **items;
    UINT32 count;
    UINT32 pos;
};

static inline struct jli_iterator *impl_from_jli_iter( IIterator_JumpListItem_local *iface )
{
    return CONTAINING_RECORD( iface, struct jli_iterator, IIterator_iface );
}

static HRESULT WINAPI jli_iter_QueryInterface( IIterator_JumpListItem_local *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IIterator_JumpListItem_local ))
    {
        *out = iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI jli_iter_AddRef( IIterator_JumpListItem_local *iface )
{
    return InterlockedIncrement( &impl_from_jli_iter( iface )->ref );
}

static ULONG WINAPI jli_iter_Release( IIterator_JumpListItem_local *iface )
{
    struct jli_iterator *impl = impl_from_jli_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) impl->items[i]->lpVtbl->Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI jli_iter_GetIids( IIterator_JumpListItem_local *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IIterator_JumpListItem_local;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI jli_iter_GetRuntimeClassName( IIterator_JumpListItem_local *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IIterator`1<Windows.UI.StartScreen.JumpListItem>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI jli_iter_GetTrustLevel( IIterator_JumpListItem_local *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI jli_iter_get_Current( IIterator_JumpListItem_local *iface, IJumpListItem_local **value )
{
    struct jli_iterator *impl = impl_from_jli_iter( iface );
    if (!value) return E_POINTER;
    if (impl->pos >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[impl->pos];
    if (*value) (*value)->lpVtbl->AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI jli_iter_get_HasCurrent( IIterator_JumpListItem_local *iface, boolean *value )
{
    struct jli_iterator *impl = impl_from_jli_iter( iface );
    if (!value) return E_POINTER;
    *value = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI jli_iter_MoveNext( IIterator_JumpListItem_local *iface, boolean *value )
{
    struct jli_iterator *impl = impl_from_jli_iter( iface );
    if (!value) return E_POINTER;
    if (impl->pos < impl->count) impl->pos++;
    *value = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI jli_iter_GetMany( IIterator_JumpListItem_local *iface, UINT32 items_size,
    IJumpListItem_local **items, UINT32 *value )
{
    struct jli_iterator *impl = impl_from_jli_iter( iface );
    UINT32 n = 0;
    if (!value) return E_POINTER;
    if (items_size && !items) return E_POINTER;
    while (n < items_size && impl->pos < impl->count)
    {
        items[n] = impl->items[impl->pos++];
        if (items[n]) items[n]->lpVtbl->AddRef( items[n] );
        n++;
    }
    *value = n;
    return S_OK;
}

static const IIterator_JumpListItem_localVtbl jli_iter_vtbl =
{
    jli_iter_QueryInterface,
    jli_iter_AddRef,
    jli_iter_Release,
    jli_iter_GetIids,
    jli_iter_GetRuntimeClassName,
    jli_iter_GetTrustLevel,
    jli_iter_get_Current,
    jli_iter_get_HasCurrent,
    jli_iter_MoveNext,
    jli_iter_GetMany,
};

static HRESULT jli_iter_create( IJumpListItem_local *const *src, UINT32 count, IIterator_JumpListItem_local **out )
{
    struct jli_iterator *impl;
    UINT32 i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IIterator_iface.lpVtbl = &jli_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(*impl->items) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = src[i];
            if (src[i]) src[i]->lpVtbl->AddRef( src[i] );
        }
        impl->count = count;
    }
    *out = &impl->IIterator_iface;
    return S_OK;
}

struct jli_vector_view
{
    IVectorView_JumpListItem_local IVectorView_iface;
    IIterable_JumpListItem_local IIterable_iface;
    LONG ref;
    IJumpListItem_local **items;
    UINT32 count;
};

static inline struct jli_vector_view *impl_from_jli_vv( IVectorView_JumpListItem_local *iface )
{
    return CONTAINING_RECORD( iface, struct jli_vector_view, IVectorView_iface );
}

static inline struct jli_vector_view *impl_from_jli_vv_iter( IIterable_JumpListItem_local *iface )
{
    return CONTAINING_RECORD( iface, struct jli_vector_view, IIterable_iface );
}

static HRESULT WINAPI jli_vv_QueryInterface( IVectorView_JumpListItem_local *iface, REFIID iid, void **out )
{
    struct jli_vector_view *impl = impl_from_jli_vv( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IVectorView_JumpListItem_local ))
    {
        *out = &impl->IVectorView_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_JumpListItem_local ))
    {
        *out = &impl->IIterable_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI jli_vv_AddRef( IVectorView_JumpListItem_local *iface )
{
    return InterlockedIncrement( &impl_from_jli_vv( iface )->ref );
}

static ULONG WINAPI jli_vv_Release( IVectorView_JumpListItem_local *iface )
{
    struct jli_vector_view *impl = impl_from_jli_vv( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) impl->items[i]->lpVtbl->Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI jli_vv_GetIids( IVectorView_JumpListItem_local *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IVectorView_JumpListItem_local;
    ret[1] = IID_IIterable_JumpListItem_local;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI jli_vv_GetRuntimeClassName( IVectorView_JumpListItem_local *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.UI.StartScreen.JumpListItem>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI jli_vv_GetTrustLevel( IVectorView_JumpListItem_local *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI jli_vv_GetAt( IVectorView_JumpListItem_local *iface, UINT32 index, IJumpListItem_local **value )
{
    struct jli_vector_view *impl = impl_from_jli_vv( iface );
    if (!value) return E_POINTER;
    if (index >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[index];
    if (*value) (*value)->lpVtbl->AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI jli_vv_get_Size( IVectorView_JumpListItem_local *iface, UINT32 *value )
{
    struct jli_vector_view *impl = impl_from_jli_vv( iface );
    if (!value) return E_POINTER;
    *value = impl->count;
    return S_OK;
}

static HRESULT WINAPI jli_vv_IndexOf( IVectorView_JumpListItem_local *iface, IJumpListItem_local *element,
    UINT32 *index, boolean *value )
{
    struct jli_vector_view *impl = impl_from_jli_vv( iface );
    UINT32 i;
    if (!index || !value) return E_POINTER;
    *index = 0;
    *value = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i;
            *value = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI jli_vv_GetMany( IVectorView_JumpListItem_local *iface, UINT32 start_index,
    UINT32 items_size, IJumpListItem_local **items, UINT32 *value )
{
    struct jli_vector_view *impl = impl_from_jli_vv( iface );
    UINT32 n = 0;
    if (!value) return E_POINTER;
    if (items_size && !items) return E_POINTER;
    if (start_index >= impl->count) { *value = 0; return S_OK; }
    while (n < items_size && start_index + n < impl->count)
    {
        items[n] = impl->items[start_index + n];
        if (items[n]) items[n]->lpVtbl->AddRef( items[n] );
        n++;
    }
    *value = n;
    return S_OK;
}

static const IVectorView_JumpListItem_localVtbl jli_vv_vtbl =
{
    jli_vv_QueryInterface,
    jli_vv_AddRef,
    jli_vv_Release,
    jli_vv_GetIids,
    jli_vv_GetRuntimeClassName,
    jli_vv_GetTrustLevel,
    jli_vv_GetAt,
    jli_vv_get_Size,
    jli_vv_IndexOf,
    jli_vv_GetMany,
};

static HRESULT WINAPI jli_vv_iter_QueryInterface( IIterable_JumpListItem_local *iface, REFIID iid, void **out )
{
    return jli_vv_QueryInterface( &impl_from_jli_vv_iter( iface )->IVectorView_iface, iid, out );
}
static ULONG WINAPI jli_vv_iter_AddRef( IIterable_JumpListItem_local *iface )
{
    return jli_vv_AddRef( &impl_from_jli_vv_iter( iface )->IVectorView_iface );
}
static ULONG WINAPI jli_vv_iter_Release( IIterable_JumpListItem_local *iface )
{
    return jli_vv_Release( &impl_from_jli_vv_iter( iface )->IVectorView_iface );
}
static HRESULT WINAPI jli_vv_iter_GetIids( IIterable_JumpListItem_local *iface, ULONG *c, IID **iids )
{
    return jli_vv_GetIids( &impl_from_jli_vv_iter( iface )->IVectorView_iface, c, iids );
}
static HRESULT WINAPI jli_vv_iter_GetRuntimeClassName( IIterable_JumpListItem_local *iface, HSTRING *name )
{
    return jli_vv_GetRuntimeClassName( &impl_from_jli_vv_iter( iface )->IVectorView_iface, name );
}
static HRESULT WINAPI jli_vv_iter_GetTrustLevel( IIterable_JumpListItem_local *iface, TrustLevel *tl )
{
    return jli_vv_GetTrustLevel( &impl_from_jli_vv_iter( iface )->IVectorView_iface, tl );
}
static HRESULT WINAPI jli_vv_iter_First( IIterable_JumpListItem_local *iface, IIterator_JumpListItem_local **value )
{
    struct jli_vector_view *impl = impl_from_jli_vv_iter( iface );
    return jli_iter_create( impl->items, impl->count, value );
}

static const IIterable_JumpListItem_localVtbl jli_vv_iter_vtbl =
{
    jli_vv_iter_QueryInterface,
    jli_vv_iter_AddRef,
    jli_vv_iter_Release,
    jli_vv_iter_GetIids,
    jli_vv_iter_GetRuntimeClassName,
    jli_vv_iter_GetTrustLevel,
    jli_vv_iter_First,
};

struct jli_vector
{
    IVector_JumpListItem_local IVector_iface;
    IIterable_JumpListItem_local IIterable_iface;
    LONG ref;
    SRWLOCK lock;
    IJumpListItem_local **items;
    UINT32 count;
    UINT32 capacity;
};

static inline struct jli_vector *impl_from_jli_vec( IVector_JumpListItem_local *iface )
{
    return CONTAINING_RECORD( iface, struct jli_vector, IVector_iface );
}

static inline struct jli_vector *impl_from_jli_vec_iter( IIterable_JumpListItem_local *iface )
{
    return CONTAINING_RECORD( iface, struct jli_vector, IIterable_iface );
}

static HRESULT jli_vec_reserve( struct jli_vector *impl, UINT32 needed )
{
    IJumpListItem_local **new_items;
    UINT32 new_cap;

    if (needed <= impl->capacity) return S_OK;
    new_cap = impl->capacity ? impl->capacity * 2 : 8;
    while (new_cap < needed) new_cap *= 2;
    if (!(new_items = realloc( impl->items, new_cap * sizeof(*new_items) ))) return E_OUTOFMEMORY;
    impl->items = new_items;
    impl->capacity = new_cap;
    return S_OK;
}

static HRESULT WINAPI jli_vec_QueryInterface( IVector_JumpListItem_local *iface, REFIID iid, void **out )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IVector_JumpListItem_local ))
    {
        *out = &impl->IVector_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_JumpListItem_local ))
    {
        *out = &impl->IIterable_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI jli_vec_AddRef( IVector_JumpListItem_local *iface )
{
    return InterlockedIncrement( &impl_from_jli_vec( iface )->ref );
}

static ULONG WINAPI jli_vec_Release( IVector_JumpListItem_local *iface )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) impl->items[i]->lpVtbl->Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI jli_vec_GetIids( IVector_JumpListItem_local *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IVector_JumpListItem_local;
    ret[1] = IID_IIterable_JumpListItem_local;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI jli_vec_GetRuntimeClassName( IVector_JumpListItem_local *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IVector`1<Windows.UI.StartScreen.JumpListItem>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI jli_vec_GetTrustLevel( IVector_JumpListItem_local *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI jli_vec_GetAt( IVector_JumpListItem_local *iface, UINT32 index, IJumpListItem_local **value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    HRESULT hr = S_OK;
    if (!value) return E_POINTER;
    *value = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->count)
        hr = E_BOUNDS;
    else
    {
        *value = impl->items[index];
        if (*value) (*value)->lpVtbl->AddRef( *value );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI jli_vec_get_Size( IVector_JumpListItem_local *iface, UINT32 *value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->count;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_vec_GetView( IVector_JumpListItem_local *iface, IVectorView_JumpListItem_local **value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    struct jli_vector_view *vv;
    UINT32 i;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(vv = calloc( 1, sizeof(*vv) ))) return E_OUTOFMEMORY;
    vv->IVectorView_iface.lpVtbl = &jli_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &jli_vv_iter_vtbl;
    vv->ref = 1;

    AcquireSRWLockShared( &impl->lock );
    if (impl->count)
    {
        if (!(vv->items = calloc( impl->count, sizeof(*vv->items) )))
        {
            ReleaseSRWLockShared( &impl->lock );
            free( vv );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < impl->count; i++)
        {
            vv->items[i] = impl->items[i];
            if (vv->items[i]) vv->items[i]->lpVtbl->AddRef( vv->items[i] );
        }
        vv->count = impl->count;
    }
    ReleaseSRWLockShared( &impl->lock );

    *value = &vv->IVectorView_iface;
    return S_OK;
}

static HRESULT WINAPI jli_vec_IndexOf( IVector_JumpListItem_local *iface, IJumpListItem_local *element,
    UINT32 *index, boolean *value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    UINT32 i;
    if (!index || !value) return E_POINTER;
    *index = 0;
    *value = FALSE;
    AcquireSRWLockShared( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i;
            *value = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_vec_SetAt( IVector_JumpListItem_local *iface, UINT32 index, IJumpListItem_local *value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    IJumpListItem_local *old = NULL;
    HRESULT hr = S_OK;

    if (value) value->lpVtbl->AddRef( value );
    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count)
        hr = E_BOUNDS;
    else
    {
        old = impl->items[index];
        impl->items[index] = value;
    }
    ReleaseSRWLockExclusive( &impl->lock );
    if (FAILED(hr) && value) value->lpVtbl->Release( value );
    if (old) old->lpVtbl->Release( old );
    return hr;
}

static HRESULT WINAPI jli_vec_InsertAt( IVector_JumpListItem_local *iface, UINT32 index, IJumpListItem_local *value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    HRESULT hr;

    AcquireSRWLockExclusive( &impl->lock );
    if (index > impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    if (FAILED(hr = jli_vec_reserve( impl, impl->count + 1 )))
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return hr;
    }
    if (index < impl->count)
        memmove( &impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(*impl->items) );
    impl->items[index] = value;
    if (value) value->lpVtbl->AddRef( value );
    impl->count++;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_vec_RemoveAt( IVector_JumpListItem_local *iface, UINT32 index )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    IJumpListItem_local *old;

    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[index];
    if (index + 1 < impl->count)
        memmove( &impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(*impl->items) );
    impl->count--;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) old->lpVtbl->Release( old );
    return S_OK;
}

static HRESULT WINAPI jli_vec_Append( IVector_JumpListItem_local *iface, IJumpListItem_local *value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    HRESULT hr;

    AcquireSRWLockExclusive( &impl->lock );
    if (FAILED(hr = jli_vec_reserve( impl, impl->count + 1 )))
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return hr;
    }
    impl->items[impl->count++] = value;
    if (value) value->lpVtbl->AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jli_vec_RemoveAtEnd( IVector_JumpListItem_local *iface )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    IJumpListItem_local *old;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[--impl->count];
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) old->lpVtbl->Release( old );
    return S_OK;
}

static HRESULT WINAPI jli_vec_Clear( IVector_JumpListItem_local *iface )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    IJumpListItem_local **old_items;
    UINT32 old_count, i;

    AcquireSRWLockExclusive( &impl->lock );
    old_items = impl->items;
    old_count = impl->count;
    impl->items = NULL;
    impl->count = 0;
    impl->capacity = 0;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_count; i++)
        if (old_items[i]) old_items[i]->lpVtbl->Release( old_items[i] );
    free( old_items );
    return S_OK;
}

static HRESULT WINAPI jli_vec_GetMany( IVector_JumpListItem_local *iface, UINT32 start_index,
    UINT32 items_size, IJumpListItem_local **items, UINT32 *value )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    UINT32 n = 0;
    if (!value) return E_POINTER;
    if (items_size && !items) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    if (start_index < impl->count)
    {
        while (n < items_size && start_index + n < impl->count)
        {
            items[n] = impl->items[start_index + n];
            if (items[n]) items[n]->lpVtbl->AddRef( items[n] );
            n++;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    *value = n;
    return S_OK;
}

static HRESULT WINAPI jli_vec_ReplaceAll( IVector_JumpListItem_local *iface, UINT32 count,
    IJumpListItem_local **items )
{
    struct jli_vector *impl = impl_from_jli_vec( iface );
    IJumpListItem_local **new_items = NULL, **old_items;
    UINT32 old_count, i;

    if (count && !items) return E_POINTER;
    if (count)
    {
        if (!(new_items = calloc( count, sizeof(*new_items) ))) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
        {
            new_items[i] = items[i];
            if (items[i]) items[i]->lpVtbl->AddRef( items[i] );
        }
    }

    AcquireSRWLockExclusive( &impl->lock );
    old_items = impl->items;
    old_count = impl->count;
    impl->items = new_items;
    impl->count = count;
    impl->capacity = count;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_count; i++)
        if (old_items[i]) old_items[i]->lpVtbl->Release( old_items[i] );
    free( old_items );
    return S_OK;
}

static const IVector_JumpListItem_localVtbl jli_vec_vtbl =
{
    jli_vec_QueryInterface,
    jli_vec_AddRef,
    jli_vec_Release,
    jli_vec_GetIids,
    jli_vec_GetRuntimeClassName,
    jli_vec_GetTrustLevel,
    jli_vec_GetAt,
    jli_vec_get_Size,
    jli_vec_GetView,
    jli_vec_IndexOf,
    jli_vec_SetAt,
    jli_vec_InsertAt,
    jli_vec_RemoveAt,
    jli_vec_Append,
    jli_vec_RemoveAtEnd,
    jli_vec_Clear,
    jli_vec_GetMany,
    jli_vec_ReplaceAll,
};

static HRESULT WINAPI jli_vec_iter_QueryInterface( IIterable_JumpListItem_local *iface, REFIID iid, void **out )
{
    return jli_vec_QueryInterface( &impl_from_jli_vec_iter( iface )->IVector_iface, iid, out );
}
static ULONG WINAPI jli_vec_iter_AddRef( IIterable_JumpListItem_local *iface )
{
    return jli_vec_AddRef( &impl_from_jli_vec_iter( iface )->IVector_iface );
}
static ULONG WINAPI jli_vec_iter_Release( IIterable_JumpListItem_local *iface )
{
    return jli_vec_Release( &impl_from_jli_vec_iter( iface )->IVector_iface );
}
static HRESULT WINAPI jli_vec_iter_GetIids( IIterable_JumpListItem_local *iface, ULONG *c, IID **iids )
{
    return jli_vec_GetIids( &impl_from_jli_vec_iter( iface )->IVector_iface, c, iids );
}
static HRESULT WINAPI jli_vec_iter_GetRuntimeClassName( IIterable_JumpListItem_local *iface, HSTRING *name )
{
    return jli_vec_GetRuntimeClassName( &impl_from_jli_vec_iter( iface )->IVector_iface, name );
}
static HRESULT WINAPI jli_vec_iter_GetTrustLevel( IIterable_JumpListItem_local *iface, TrustLevel *tl )
{
    return jli_vec_GetTrustLevel( &impl_from_jli_vec_iter( iface )->IVector_iface, tl );
}
static HRESULT WINAPI jli_vec_iter_First( IIterable_JumpListItem_local *iface, IIterator_JumpListItem_local **value )
{
    struct jli_vector *impl = impl_from_jli_vec_iter( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = jli_iter_create( impl->items, impl->count, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IIterable_JumpListItem_localVtbl jli_vec_iter_vtbl =
{
    jli_vec_iter_QueryInterface,
    jli_vec_iter_AddRef,
    jli_vec_iter_Release,
    jli_vec_iter_GetIids,
    jli_vec_iter_GetRuntimeClassName,
    jli_vec_iter_GetTrustLevel,
    jli_vec_iter_First,
};

static struct jli_vector *jli_vec_create( void )
{
    struct jli_vector *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IVector_iface.lpVtbl = &jli_vec_vtbl;
    impl->IIterable_iface.lpVtbl = &jli_vec_iter_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    return impl;
}

/* =========================================================================
 * JumpList instance & process-level saved state
 * ========================================================================= */

static SRWLOCK saved_jl_lock = SRWLOCK_INIT;
static INT32 saved_jl_group_kind = JL_SYSTEM_GROUP_NONE;
static IJumpListItem_local **saved_jl_items = NULL;
static UINT32 saved_jl_count = 0;

struct jumplist_impl
{
    IJumpList_local IJumpList_iface;
    LONG ref;
    SRWLOCK lock;
    struct jli_vector *items;
    INT32 system_group_kind;
};

static inline struct jumplist_impl *impl_from_IJumpList_local( IJumpList_local *iface )
{
    return CONTAINING_RECORD( iface, struct jumplist_impl, IJumpList_iface );
}

static HRESULT WINAPI jl_QueryInterface( IJumpList_local *iface, REFIID iid, void **out )
{
    struct jumplist_impl *impl = impl_from_IJumpList_local( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IJumpList_local ))
    {
        *out = &impl->IJumpList_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI jl_AddRef( IJumpList_local *iface )
{
    return InterlockedIncrement( &impl_from_IJumpList_local( iface )->ref );
}

static ULONG WINAPI jl_Release( IJumpList_local *iface )
{
    struct jumplist_impl *impl = impl_from_IJumpList_local( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->items) impl->items->IVector_iface.lpVtbl->Release( &impl->items->IVector_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI jl_GetIids( IJumpList_local *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    *ret = IID_IJumpList_local;
    *iid_count = 1;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI jl_GetRuntimeClassName( IJumpList_local *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.UI.StartScreen.JumpList";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI jl_GetTrustLevel( IJumpList_local *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI jl_get_Items( IJumpList_local *iface, IVector_JumpListItem_local **value )
{
    struct jumplist_impl *impl = impl_from_IJumpList_local( iface );
    if (!value) return E_POINTER;
    *value = &impl->items->IVector_iface;
    (*value)->lpVtbl->AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI jl_get_SystemGroupKind( IJumpList_local *iface, INT32 *value )
{
    struct jumplist_impl *impl = impl_from_IJumpList_local( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->system_group_kind;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jl_put_SystemGroupKind( IJumpList_local *iface, INT32 value )
{
    struct jumplist_impl *impl = impl_from_IJumpList_local( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->system_group_kind = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI jl_SaveAsync( IJumpList_local *iface, IAsyncAction **result )
{
    struct jumplist_impl *impl = impl_from_IJumpList_local( iface );
    IJumpListItem_local **new_saved = NULL, **old_saved;
    UINT32 new_count = 0, old_count, i;
    INT32 kind;

    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    kind = impl->system_group_kind;
    ReleaseSRWLockShared( &impl->lock );

    AcquireSRWLockShared( &impl->items->lock );
    new_count = impl->items->count;
    if (new_count)
    {
        if ((new_saved = calloc( new_count, sizeof(*new_saved) )))
        {
            for (i = 0; i < new_count; i++)
            {
                new_saved[i] = impl->items->items[i];
                if (new_saved[i]) new_saved[i]->lpVtbl->AddRef( new_saved[i] );
            }
        }
        else
        {
            ReleaseSRWLockShared( &impl->items->lock );
            return E_OUTOFMEMORY;
        }
    }
    ReleaseSRWLockShared( &impl->items->lock );

    AcquireSRWLockExclusive( &saved_jl_lock );
    old_saved = saved_jl_items;
    old_count = saved_jl_count;
    saved_jl_items = new_saved;
    saved_jl_count = new_count;
    saved_jl_group_kind = kind;
    ReleaseSRWLockExclusive( &saved_jl_lock );

    for (i = 0; i < old_count; i++)
        if (old_saved[i]) old_saved[i]->lpVtbl->Release( old_saved[i] );
    free( old_saved );

    return twinapi_create_completed_async_action( S_OK, result );
}

static const IJumpList_localVtbl jumplist_vtbl =
{
    jl_QueryInterface,
    jl_AddRef,
    jl_Release,
    jl_GetIids,
    jl_GetRuntimeClassName,
    jl_GetTrustLevel,
    jl_get_Items,
    jl_get_SystemGroupKind,
    jl_put_SystemGroupKind,
    jl_SaveAsync,
};

static HRESULT jumplist_create_current( IJumpList_local **out )
{
    struct jumplist_impl *impl;
    UINT32 i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IJumpList_iface.lpVtbl = &jumplist_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    if (!(impl->items = jli_vec_create()))
    {
        free( impl );
        return E_OUTOFMEMORY;
    }

    AcquireSRWLockShared( &saved_jl_lock );
    impl->system_group_kind = saved_jl_group_kind;
    for (i = 0; i < saved_jl_count; i++)
        impl->items->IVector_iface.lpVtbl->Append( &impl->items->IVector_iface, saved_jl_items[i] );
    ReleaseSRWLockShared( &saved_jl_lock );

    *out = &impl->IJumpList_iface;
    return S_OK;
}

/* =========================================================================
 * Completed IAsyncOperation<JumpList*>
 * ========================================================================= */

#define JL_ASYNC_CLOSED ((AsyncStatus)4)
static LONG next_jl_async_id = 100;

struct jl_async_op
{
    IAsyncOperation_JumpList_local IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    IJumpList_local *result;
    IAsyncOperationCompletedHandler_JumpList_local *handler;
    BOOL handler_set;
};

static inline struct jl_async_op *impl_from_jl_async( IAsyncOperation_JumpList_local *iface )
{
    return CONTAINING_RECORD( iface, struct jl_async_op, IAsyncOperation_iface );
}

static inline struct jl_async_op *impl_from_jl_async_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct jl_async_op, IAsyncInfo_iface );
}

static HRESULT jl_async_qi( struct jl_async_op *impl, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_JumpList_local ))
    {
        *out = &impl->IAsyncOperation_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG jl_async_release( struct jl_async_op *impl )
{
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) impl->result->lpVtbl->Release( impl->result );
        if (impl->handler) impl->handler->lpVtbl->Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI jl_async_QueryInterface( IAsyncOperation_JumpList_local *iface, REFIID iid, void **out )
{
    return jl_async_qi( impl_from_jl_async( iface ), iid, out );
}
static ULONG WINAPI jl_async_AddRef( IAsyncOperation_JumpList_local *iface )
{
    return InterlockedIncrement( &impl_from_jl_async( iface )->ref );
}
static ULONG WINAPI jl_async_Release( IAsyncOperation_JumpList_local *iface )
{
    return jl_async_release( impl_from_jl_async( iface ) );
}
static HRESULT WINAPI jl_async_GetIids( IAsyncOperation_JumpList_local *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IAsyncOperation_JumpList_local;
    ret[1] = IID_IAsyncInfo;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}
static HRESULT WINAPI jl_async_GetRuntimeClassName( IAsyncOperation_JumpList_local *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.IAsyncOperation`1<Windows.UI.StartScreen.JumpList>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}
static HRESULT WINAPI jl_async_GetTrustLevel( IAsyncOperation_JumpList_local *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI jl_async_put_Completed( IAsyncOperation_JumpList_local *iface,
    IAsyncOperationCompletedHandler_JumpList_local *handler )
{
    struct jl_async_op *impl = impl_from_jl_async( iface );
    IAsyncOperationCompletedHandler_JumpList_local *invoke_handler = NULL;
    AsyncStatus status;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->status == JL_ASYNC_CLOSED)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (impl->handler_set)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    if (handler)
    {
        IAsyncOperationCompletedHandler_JumpList_local *qi_handler = NULL;
        if (SUCCEEDED(handler->lpVtbl->QueryInterface( handler,
                &IID_IAsyncOperationCompletedHandler_JumpList_local, (void **)&qi_handler )) && qi_handler)
            impl->handler = qi_handler;
        else
        {
            impl->handler = handler;
            handler->lpVtbl->AddRef( handler );
        }
        invoke_handler = impl->handler;
        invoke_handler->lpVtbl->AddRef( invoke_handler );
    }
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (invoke_handler)
    {
        invoke_handler->lpVtbl->Invoke( invoke_handler, iface, status );
        invoke_handler->lpVtbl->Release( invoke_handler );
    }
    return S_OK;
}
static HRESULT WINAPI jl_async_get_Completed( IAsyncOperation_JumpList_local *iface,
    IAsyncOperationCompletedHandler_JumpList_local **handler )
{
    struct jl_async_op *impl = impl_from_jl_async( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->status == JL_ASYNC_CLOSED)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    *handler = impl->handler;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI jl_async_GetResults( IAsyncOperation_JumpList_local *iface, IJumpList_local **results )
{
    struct jl_async_op *impl = impl_from_jl_async( iface );
    if (!results) return E_POINTER;
    *results = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->status == JL_ASYNC_CLOSED)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    *results = impl->result;
    if (*results) (*results)->lpVtbl->AddRef( *results );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static const IAsyncOperation_JumpList_localVtbl jl_async_vtbl =
{
    jl_async_QueryInterface,
    jl_async_AddRef,
    jl_async_Release,
    jl_async_GetIids,
    jl_async_GetRuntimeClassName,
    jl_async_GetTrustLevel,
    jl_async_put_Completed,
    jl_async_get_Completed,
    jl_async_GetResults,
};

static HRESULT WINAPI jl_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return jl_async_qi( impl_from_jl_async_info( iface ), iid, out );
}
static ULONG WINAPI jl_info_AddRef( IAsyncInfo *iface )
{
    return InterlockedIncrement( &impl_from_jl_async_info( iface )->ref );
}
static ULONG WINAPI jl_info_Release( IAsyncInfo *iface )
{
    return jl_async_release( impl_from_jl_async_info( iface ) );
}
static HRESULT WINAPI jl_info_GetIids( IAsyncInfo *iface, ULONG *c, IID **iids )
{
    return jl_async_GetIids( &impl_from_jl_async_info( iface )->IAsyncOperation_iface, c, iids );
}
static HRESULT WINAPI jl_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return jl_async_GetRuntimeClassName( &impl_from_jl_async_info( iface )->IAsyncOperation_iface, name );
}
static HRESULT WINAPI jl_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *tl )
{
    return jl_async_GetTrustLevel( &impl_from_jl_async_info( iface )->IAsyncOperation_iface, tl );
}
static HRESULT WINAPI jl_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct jl_async_op *impl = impl_from_jl_async_info( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return impl->status == JL_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI jl_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct jl_async_op *impl = impl_from_jl_async_info( iface );
    if (!status) return E_POINTER;
    *status = impl->status;
    return impl->status == JL_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI jl_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *code )
{
    struct jl_async_op *impl = impl_from_jl_async_info( iface );
    if (!code) return E_POINTER;
    if (impl->status == JL_ASYNC_CLOSED) { *code = E_ILLEGAL_METHOD_CALL; return E_ILLEGAL_METHOD_CALL; }
    *code = S_OK;
    return S_OK;
}
static HRESULT WINAPI jl_info_Cancel( IAsyncInfo *iface )
{
    return impl_from_jl_async_info( iface )->status == JL_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI jl_info_Close( IAsyncInfo *iface )
{
    struct jl_async_op *impl = impl_from_jl_async_info( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->status = JL_ASYNC_CLOSED;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IAsyncInfoVtbl jl_info_vtbl =
{
    jl_info_QueryInterface,
    jl_info_AddRef,
    jl_info_Release,
    jl_info_GetIids,
    jl_info_GetRuntimeClassName,
    jl_info_GetTrustLevel,
    jl_info_get_Id,
    jl_info_get_Status,
    jl_info_get_ErrorCode,
    jl_info_Cancel,
    jl_info_Close,
};

/* =========================================================================
 * JumpList factory
 * ========================================================================= */

struct jumplist_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IJumpListStatics_local IJumpListStatics_iface;
    LONG ref;
};

static inline struct jumplist_factory_impl *jl_factory_from_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct jumplist_factory_impl, IActivationFactory_iface );
}

static inline struct jumplist_factory_impl *jl_factory_from_statics( IJumpListStatics_local *iface )
{
    return CONTAINING_RECORD( iface, struct jumplist_factory_impl, IJumpListStatics_iface );
}

static HRESULT WINAPI jl_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct jumplist_factory_impl *impl = jl_factory_from_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IJumpListStatics_local ))
    {
        *out = &impl->IJumpListStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI jl_af_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &jl_factory_from_af( iface )->ref );
}

static ULONG WINAPI jl_af_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &jl_factory_from_af( iface )->ref );
}

static HRESULT WINAPI jl_af_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *ret;
    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    ret[0] = IID_IActivationFactory;
    ret[1] = IID_IJumpListStatics_local;
    *iid_count = 2;
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI jl_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.UI.StartScreen.JumpList";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI jl_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI jl_af_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl jl_af_vtbl =
{
    jl_af_QueryInterface,
    jl_af_AddRef,
    jl_af_Release,
    jl_af_GetIids,
    jl_af_GetRuntimeClassName,
    jl_af_GetTrustLevel,
    jl_af_ActivateInstance,
};

static HRESULT WINAPI jl_statics_QueryInterface( IJumpListStatics_local *iface, REFIID iid, void **out )
{
    return jl_af_QueryInterface( &jl_factory_from_statics( iface )->IActivationFactory_iface, iid, out );
}
static ULONG WINAPI jl_statics_AddRef( IJumpListStatics_local *iface )
{
    return jl_af_AddRef( &jl_factory_from_statics( iface )->IActivationFactory_iface );
}
static ULONG WINAPI jl_statics_Release( IJumpListStatics_local *iface )
{
    return jl_af_Release( &jl_factory_from_statics( iface )->IActivationFactory_iface );
}
static HRESULT WINAPI jl_statics_GetIids( IJumpListStatics_local *iface, ULONG *c, IID **iids )
{
    return jl_af_GetIids( &jl_factory_from_statics( iface )->IActivationFactory_iface, c, iids );
}
static HRESULT WINAPI jl_statics_GetRuntimeClassName( IJumpListStatics_local *iface, HSTRING *name )
{
    return jl_af_GetRuntimeClassName( &jl_factory_from_statics( iface )->IActivationFactory_iface, name );
}
static HRESULT WINAPI jl_statics_GetTrustLevel( IJumpListStatics_local *iface, TrustLevel *tl )
{
    return jl_af_GetTrustLevel( &jl_factory_from_statics( iface )->IActivationFactory_iface, tl );
}

static HRESULT WINAPI jl_statics_LoadCurrentAsync( IJumpListStatics_local *iface,
    IAsyncOperation_JumpList_local **result )
{
    struct jl_async_op *op;
    IJumpList_local *jl;
    HRESULT hr;

    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = NULL;

    if (FAILED(hr = jumplist_create_current( &jl ))) return hr;
    if (!(op = calloc( 1, sizeof(*op) )))
    {
        jl->lpVtbl->Release( jl );
        return E_OUTOFMEMORY;
    }
    op->IAsyncOperation_iface.lpVtbl = &jl_async_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &jl_info_vtbl;
    op->ref = 1;
    InitializeSRWLock( &op->lock );
    op->id = (UINT32)InterlockedIncrement( &next_jl_async_id );
    op->status = Completed;
    op->result = jl;
    *result = &op->IAsyncOperation_iface;
    return S_OK;
}

static HRESULT WINAPI jl_statics_IsSupported( IJumpListStatics_local *iface, boolean *result )
{
    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = TRUE;
    return S_OK;
}

static const IJumpListStatics_localVtbl jl_statics_vtbl =
{
    jl_statics_QueryInterface,
    jl_statics_AddRef,
    jl_statics_Release,
    jl_statics_GetIids,
    jl_statics_GetRuntimeClassName,
    jl_statics_GetTrustLevel,
    jl_statics_LoadCurrentAsync,
    jl_statics_IsSupported,
};

static struct jumplist_factory_impl jumplist_factory_obj =
{
    { &jl_af_vtbl },
    { &jl_statics_vtbl },
    1,
};

IActivationFactory *jumplist_factory = &jumplist_factory_obj.IActivationFactory_iface;
