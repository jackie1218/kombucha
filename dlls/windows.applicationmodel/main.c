/* WinRT Windows.ApplicationModel Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#include "initguid.h"
#include "private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

LONG model_module_ref = 0;

struct appmodel_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG weak_ref;
    SRWLOCK lock;
    IUnknown *target;
    LONG *target_ref;
};

static inline struct appmodel_weak_ref *weak_from_IWeakReference( IWeakReference *iface )
{
    return CONTAINING_RECORD( iface, struct appmodel_weak_ref, IWeakReference_iface );
}

static HRESULT WINAPI appmodel_weak_QueryInterface( IWeakReference *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IWeakReference ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = iface;
        IWeakReference_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI appmodel_weak_AddRef( IWeakReference *iface )
{
    return InterlockedIncrement( &weak_from_IWeakReference( iface )->weak_ref );
}

static ULONG WINAPI appmodel_weak_Release( IWeakReference *iface )
{
    struct appmodel_weak_ref *wr = weak_from_IWeakReference( iface );
    ULONG ref = InterlockedDecrement( &wr->weak_ref );
    if (!ref) free( wr );
    return ref;
}

static HRESULT WINAPI appmodel_weak_Resolve( IWeakReference *iface, REFIID iid, IInspectable **out )
{
    struct appmodel_weak_ref *wr = weak_from_IWeakReference( iface );
    IUnknown *target = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared( &wr->lock );
    if (wr->target && wr->target_ref)
    {
        LONG cur = ReadAcquire( wr->target_ref );
        while (cur > 0)
        {
            LONG prev = InterlockedCompareExchange( wr->target_ref, cur + 1, cur );
            if (prev == cur)
            {
                target = wr->target;
                break;
            }
            cur = prev;
        }
    }
    ReleaseSRWLockShared( &wr->lock );

    if (!target) return S_OK;
    hr = IUnknown_QueryInterface( target, iid, (void **)out );
    IUnknown_Release( target );
    return hr;
}

static const IWeakReferenceVtbl appmodel_weak_vtbl =
{
    appmodel_weak_QueryInterface,
    appmodel_weak_AddRef,
    appmodel_weak_Release,
    appmodel_weak_Resolve,
};

HRESULT appmodel_weak_ref_get( struct appmodel_weak_ref **slot, IUnknown *target, LONG *target_ref, IWeakReference **out )
{
    struct appmodel_weak_ref *wr;

    if (!out) return E_POINTER;
    *out = NULL;

    wr = (struct appmodel_weak_ref *)InterlockedCompareExchangePointer( (void * volatile *)slot, NULL, NULL );
    if (!wr)
    {
        struct appmodel_weak_ref *fresh = calloc( 1, sizeof(*fresh) );
        if (!fresh) return E_OUTOFMEMORY;
        fresh->IWeakReference_iface.lpVtbl = &appmodel_weak_vtbl;
        fresh->weak_ref = 2; /* 1 for slot, 1 for caller */
        InitializeSRWLock( &fresh->lock );
        fresh->target = target;
        fresh->target_ref = target_ref;
        wr = (struct appmodel_weak_ref *)InterlockedCompareExchangePointer( (void * volatile *)slot, fresh, NULL );
        if (!wr)
        {
            *out = &fresh->IWeakReference_iface;
            return S_OK;
        }
        free( fresh );
    }

    InterlockedIncrement( &wr->weak_ref );
    *out = &wr->IWeakReference_iface;
    return S_OK;
}

void appmodel_weak_ref_invalidate( struct appmodel_weak_ref **slot )
{
    struct appmodel_weak_ref *wr = (struct appmodel_weak_ref *)InterlockedExchangePointer( (void * volatile *)slot, NULL );
    if (!wr) return;
    AcquireSRWLockExclusive( &wr->lock );
    wr->target = NULL;
    wr->target_ref = NULL;
    ReleaseSRWLockExclusive( &wr->lock );
    IWeakReference_Release( &wr->IWeakReference_iface );
}

HRESULT appmodel_alloc_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc( count * sizeof(IID) );
    if (!*iids) return E_OUTOFMEMORY;
    memcpy( *iids, src, count * sizeof(IID) );
    return S_OK;
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "module_ref=%ld.\n", model_module_ref );
    return model_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE( "class %s, factory %p.\n", debugstr_hstring(classid), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty( classid )) return E_INVALIDARG;
    if (FAILED( WindowsStringHasEmbeddedNull( classid, &has_null ) ) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_Package ))
        return IActivationFactory_QueryInterface( package_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_DesignMode ))
        return IActivationFactory_QueryInterface( design_mode_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_AppInfo ))
        return IActivationFactory_QueryInterface( app_info_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_PackageCatalog ))
        return IActivationFactory_QueryInterface( package_catalog_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_PackageInstallingEventArgs ))
        return IActivationFactory_QueryInterface( package_installing_args_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_PackageUpdatingEventArgs ))
        return IActivationFactory_QueryInterface( package_updating_args_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_PackageUninstallingEventArgs ))
        return IActivationFactory_QueryInterface( package_uninstalling_args_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_PackageStatusChangedEventArgs ))
        return IActivationFactory_QueryInterface( package_status_changed_args_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_PackageStagingEventArgs ))
        return IActivationFactory_QueryInterface( package_staging_args_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_FullTrustProcessLauncher ))
        return IActivationFactory_QueryInterface( fulltrust_launcher_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_AppInstance ))
        return IActivationFactory_QueryInterface( app_instance_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_ApplicationModel_StartupTask ))
        return IActivationFactory_QueryInterface( startup_task_factory, &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
