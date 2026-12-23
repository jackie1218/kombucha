/* WinRT Windows.Networking.BackgroundTransfer CompletionGroup, ContentPart, Uploader & Prefetcher
 *
 * Copyright 2026 Kombucha contributors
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

/* ======================== BackgroundTransferCompletionGroup ======================== */

struct completion_group
{
    IBackgroundTransferCompletionGroup iface;
    IUnknown *ftm;
    LONG ref;
    boolean enabled;
};
static inline struct completion_group *impl_from_cg( IBackgroundTransferCompletionGroup *i )
{ return CONTAINING_RECORD( i, struct completion_group, iface ); }
static HRESULT WINAPI cg_QI( IBackgroundTransferCompletionGroup *iface, REFIID iid, void **out )
{
    struct completion_group *impl = impl_from_cg( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBackgroundTransferCompletionGroup ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cg_AddRef( IBackgroundTransferCompletionGroup *i ) { return InterlockedIncrement( &impl_from_cg( i )->ref ); }
static ULONG WINAPI cg_Release( IBackgroundTransferCompletionGroup *i )
{
    struct completion_group *impl = impl_from_cg( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI cg_GetIids( IBackgroundTransferCompletionGroup *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IBackgroundTransferCompletionGroup }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cg_GetRuntimeClassName( IBackgroundTransferCompletionGroup *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferCompletionGroup, n ); }
static HRESULT WINAPI cg_GetTrustLevel( IBackgroundTransferCompletionGroup *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cg_get_Trigger( IBackgroundTransferCompletionGroup *i, IBackgroundTrigger **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI cg_get_IsEnabled( IBackgroundTransferCompletionGroup *i, boolean *v ) { *v = impl_from_cg( i )->enabled; return S_OK; }
static HRESULT WINAPI cg_Enable( IBackgroundTransferCompletionGroup *i ) { impl_from_cg( i )->enabled = TRUE; return S_OK; }
static const IBackgroundTransferCompletionGroupVtbl cg_vtbl =
{ cg_QI, cg_AddRef, cg_Release, cg_GetIids, cg_GetRuntimeClassName, cg_GetTrustLevel, cg_get_Trigger, cg_get_IsEnabled, cg_Enable };

static HRESULT WINAPI cg_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cg_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI cg_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI cg_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cg_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferCompletionGroup, n ); }
static HRESULT WINAPI cg_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cg_af_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{
    struct completion_group *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &cg_vtbl; impl->ref = 1;
    *inst = (IInspectable *)&impl->iface;
    return S_OK;
}
static const IActivationFactoryVtbl cg_af_vtbl =
{ cg_af_QI, cg_af_AddRef, cg_af_Release, cg_af_GetIids, cg_af_GetRuntimeClassName, cg_af_GetTrustLevel, cg_af_ActivateInstance };
static IActivationFactory cg_af_singleton = { &cg_af_vtbl };
IActivationFactory *bg_completion_group_factory = &cg_af_singleton;

/* ======================== BackgroundTransferContentPart ======================== */

struct content_part
{
    IBackgroundTransferContentPart iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING name;
    HSTRING filename;
    HSTRING text;
    IStorageFile *file;
};
static inline struct content_part *impl_from_cp( IBackgroundTransferContentPart *i )
{ return CONTAINING_RECORD( i, struct content_part, iface ); }
static HRESULT WINAPI cp_QI( IBackgroundTransferContentPart *iface, REFIID iid, void **out )
{
    struct content_part *impl = impl_from_cp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBackgroundTransferContentPart ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cp_AddRef( IBackgroundTransferContentPart *i ) { return InterlockedIncrement( &impl_from_cp( i )->ref ); }
static ULONG WINAPI cp_Release( IBackgroundTransferContentPart *i )
{
    struct content_part *impl = impl_from_cp( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name ); WindowsDeleteString( impl->filename ); WindowsDeleteString( impl->text );
        if (impl->file) IStorageFile_Release( impl->file );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cp_GetIids( IBackgroundTransferContentPart *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IBackgroundTransferContentPart }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cp_GetRuntimeClassName( IBackgroundTransferContentPart *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferContentPart, n ); }
static HRESULT WINAPI cp_GetTrustLevel( IBackgroundTransferContentPart *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cp_SetHeader( IBackgroundTransferContentPart *i, HSTRING n, HSTRING v ) { return S_OK; }
static HRESULT WINAPI cp_SetText( IBackgroundTransferContentPart *i, HSTRING v )
{
    struct content_part *impl = impl_from_cp( i );
    HSTRING dup = NULL;
    if (v) WindowsDuplicateString( v, &dup );
    WindowsDeleteString( impl->text ); impl->text = dup;
    return S_OK;
}
static HRESULT WINAPI cp_SetFile( IBackgroundTransferContentPart *i, IStorageFile *v )
{
    struct content_part *impl = impl_from_cp( i );
    if (impl->file) IStorageFile_Release( impl->file );
    impl->file = v; if (v) IStorageFile_AddRef( v );
    return S_OK;
}
static const IBackgroundTransferContentPartVtbl cp_vtbl =
{ cp_QI, cp_AddRef, cp_Release, cp_GetIids, cp_GetRuntimeClassName, cp_GetTrustLevel, cp_SetHeader, cp_SetText, cp_SetFile };

static HRESULT content_part_create( HSTRING name, HSTRING filename, IBackgroundTransferContentPart **out )
{
    struct content_part *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &cp_vtbl; impl->ref = 1;
    if (name) WindowsDuplicateString( name, &impl->name );
    if (filename) WindowsDuplicateString( filename, &impl->filename );
    *out = &impl->iface;
    return S_OK;
}

struct cp_af
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundTransferContentPartFactory IBackgroundTransferContentPartFactory_iface;
};
static inline struct cp_af *impl_from_cp_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cp_af, IActivationFactory_iface ); }
static HRESULT WINAPI cp_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct cp_af *impl = impl_from_cp_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundTransferContentPartFactory ))
    { *out = &impl->IBackgroundTransferContentPartFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cp_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI cp_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI cp_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory, IID_IBackgroundTransferContentPartFactory }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cp_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferContentPart, n ); }
static HRESULT WINAPI cp_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cp_af_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{
    IBackgroundTransferContentPart *cp = NULL;
    HRESULT hr = content_part_create( NULL, NULL, &cp );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)cp;
    return hr;
}
static const IActivationFactoryVtbl cp_af_vtbl =
{ cp_af_QI, cp_af_AddRef, cp_af_Release, cp_af_GetIids, cp_af_GetRuntimeClassName, cp_af_GetTrustLevel, cp_af_ActivateInstance };

DEFINE_IINSPECTABLE( cp_fac, IBackgroundTransferContentPartFactory, struct cp_af, IActivationFactory_iface )
static HRESULT WINAPI cp_fac_CreateWithName( IBackgroundTransferContentPartFactory *i, HSTRING n, IBackgroundTransferContentPart **out )
{ return content_part_create( n, NULL, out ); }
static HRESULT WINAPI cp_fac_CreateWithNameAndFileName( IBackgroundTransferContentPartFactory *i, HSTRING n, HSTRING f, IBackgroundTransferContentPart **out )
{ return content_part_create( n, f, out ); }
static const IBackgroundTransferContentPartFactoryVtbl cp_fac_vtbl =
{ cp_fac_QueryInterface, cp_fac_AddRef, cp_fac_Release, cp_fac_GetIids, cp_fac_GetRuntimeClassName, cp_fac_GetTrustLevel, cp_fac_CreateWithName, cp_fac_CreateWithNameAndFileName };
static struct cp_af cp_af_singleton = { { &cp_af_vtbl }, { &cp_fac_vtbl } };
IActivationFactory *bg_content_part_factory = &cp_af_singleton.IActivationFactory_iface;

/* ======================== BackgroundUploader (Clean Minimal) ======================== */

struct bg_uploader
{
    IBackgroundUploader IBackgroundUploader_iface;
    IBackgroundTransferBase IBackgroundTransferBase_iface;
    IBackgroundUploader2 IBackgroundUploader2_iface;
    IBackgroundUploader3 IBackgroundUploader3_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING method;
    HSTRING group;
    BackgroundTransferCostPolicy cost_policy;
    IBackgroundTransferGroup *transfer_group;
    IBackgroundTransferCompletionGroup *completion_group;
};
static inline struct bg_uploader *impl_from_bu( IBackgroundUploader *i )
{ return CONTAINING_RECORD( i, struct bg_uploader, IBackgroundUploader_iface ); }
static HRESULT WINAPI bu_QI( IBackgroundUploader *iface, REFIID iid, void **out )
{
    struct bg_uploader *impl = impl_from_bu( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBackgroundUploader ))
    { *out = &impl->IBackgroundUploader_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundTransferBase ))
    { *out = &impl->IBackgroundTransferBase_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundUploader2 ))
    { *out = &impl->IBackgroundUploader2_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundUploader3 ))
    { *out = &impl->IBackgroundUploader3_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->IBackgroundUploader_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bu_AddRef( IBackgroundUploader *i ) { return InterlockedIncrement( &impl_from_bu( i )->ref ); }
static ULONG WINAPI bu_Release( IBackgroundUploader *i )
{
    struct bg_uploader *impl = impl_from_bu( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->method ); WindowsDeleteString( impl->group );
        if (impl->transfer_group) IBackgroundTransferGroup_Release( impl->transfer_group );
        if (impl->completion_group) IBackgroundTransferCompletionGroup_Release( impl->completion_group );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI bu_GetIids( IBackgroundUploader *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IBackgroundUploader, IID_IBackgroundTransferBase, IID_IBackgroundUploader2, IID_IBackgroundUploader3 }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI bu_GetRuntimeClassName( IBackgroundUploader *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundUploader, n ); }
static HRESULT WINAPI bu_GetTrustLevel( IBackgroundUploader *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bu_CreateUpload( IBackgroundUploader *i, IUriRuntimeClass *u, IStorageFile *f, IUploadOperation **o ) { *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI bu_CreateUploadFromStreamAsync( IBackgroundUploader *i, IUriRuntimeClass *u, IInputStream *s, IAsyncOperation_UploadOperation **o ) { *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI bu_CreateUploadForm( IBackgroundUploader *i, IUriRuntimeClass *u, IIterable_BackgroundTransferContentPart *p, IAsyncOperation_UploadOperation **o ) { *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI bu_CreateUploadSub( IBackgroundUploader *i, IUriRuntimeClass *u, IIterable_BackgroundTransferContentPart *p, HSTRING st, IAsyncOperation_UploadOperation **o ) { *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI bu_CreateUploadSubB( IBackgroundUploader *i, IUriRuntimeClass *u, IIterable_BackgroundTransferContentPart *p, HSTRING st, HSTRING b, IAsyncOperation_UploadOperation **o ) { *o = NULL; return E_NOTIMPL; }
static const IBackgroundUploaderVtbl bu_vtbl =
{ bu_QI, bu_AddRef, bu_Release, bu_GetIids, bu_GetRuntimeClassName, bu_GetTrustLevel, bu_CreateUpload, bu_CreateUploadFromStreamAsync, bu_CreateUploadForm, bu_CreateUploadSub, bu_CreateUploadSubB };

DEFINE_IINSPECTABLE( bu_base, IBackgroundTransferBase, struct bg_uploader, IBackgroundUploader_iface )
static HRESULT WINAPI bu_base_SetRequestHeader( IBackgroundTransferBase *i, HSTRING n, HSTRING v ) { return S_OK; }
static HRESULT WINAPI bu_base_get_ServerCredential( IBackgroundTransferBase *i, IPasswordCredential **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI bu_base_put_ServerCredential( IBackgroundTransferBase *i, IPasswordCredential *v ) { return S_OK; }
static HRESULT WINAPI bu_base_get_ProxyCredential( IBackgroundTransferBase *i, IPasswordCredential **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI bu_base_put_ProxyCredential( IBackgroundTransferBase *i, IPasswordCredential *v ) { return S_OK; }
static HRESULT WINAPI bu_base_get_Method( IBackgroundTransferBase *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IBackgroundTransferBase( i )->method, v ); }
static HRESULT WINAPI bu_base_put_Method( IBackgroundTransferBase *i, HSTRING v )
{ struct bg_uploader *impl = impl_from_IBackgroundTransferBase( i ); HSTRING d = NULL; if (v) WindowsDuplicateString( v, &d ); WindowsDeleteString( impl->method ); impl->method = d; return S_OK; }
static HRESULT WINAPI bu_base_get_Group( IBackgroundTransferBase *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IBackgroundTransferBase( i )->group, v ); }
static HRESULT WINAPI bu_base_put_Group( IBackgroundTransferBase *i, HSTRING v )
{ struct bg_uploader *impl = impl_from_IBackgroundTransferBase( i ); HSTRING d = NULL; if (v) WindowsDuplicateString( v, &d ); WindowsDeleteString( impl->group ); impl->group = d; return S_OK; }
static HRESULT WINAPI bu_base_get_CostPolicy( IBackgroundTransferBase *i, BackgroundTransferCostPolicy *v ) { *v = impl_from_IBackgroundTransferBase( i )->cost_policy; return S_OK; }
static HRESULT WINAPI bu_base_put_CostPolicy( IBackgroundTransferBase *i, BackgroundTransferCostPolicy v ) { impl_from_IBackgroundTransferBase( i )->cost_policy = v; return S_OK; }
static const IBackgroundTransferBaseVtbl bu_base_vtbl =
{ bu_base_QueryInterface, bu_base_AddRef, bu_base_Release, bu_base_GetIids, bu_base_GetRuntimeClassName, bu_base_GetTrustLevel, bu_base_SetRequestHeader, bu_base_get_ServerCredential, bu_base_put_ServerCredential, bu_base_get_ProxyCredential, bu_base_put_ProxyCredential, bu_base_get_Method, bu_base_put_Method, bu_base_get_Group, bu_base_put_Group, bu_base_get_CostPolicy, bu_base_put_CostPolicy };

DEFINE_IINSPECTABLE( bu2, IBackgroundUploader2, struct bg_uploader, IBackgroundUploader_iface )
static HRESULT WINAPI bu2_get_TransferGroup( IBackgroundUploader2 *i, IBackgroundTransferGroup **v ) { *v = impl_from_IBackgroundUploader2( i )->transfer_group; if (*v) IBackgroundTransferGroup_AddRef( *v ); return S_OK; }
static HRESULT WINAPI bu2_put_TransferGroup( IBackgroundUploader2 *i, IBackgroundTransferGroup *v ) { struct bg_uploader *impl = impl_from_IBackgroundUploader2( i ); if (impl->transfer_group) IBackgroundTransferGroup_Release( impl->transfer_group ); impl->transfer_group = v; if (v) IBackgroundTransferGroup_AddRef( v ); return S_OK; }
static HRESULT WINAPI bu2_get_SuccToast( IBackgroundUploader2 *i, IToastNotification **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI bu2_put_SuccToast( IBackgroundUploader2 *i, IToastNotification *v ) { return S_OK; }
static HRESULT WINAPI bu2_get_FailToast( IBackgroundUploader2 *i, IToastNotification **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI bu2_put_FailToast( IBackgroundUploader2 *i, IToastNotification *v ) { return S_OK; }
static HRESULT WINAPI bu2_get_SuccTile( IBackgroundUploader2 *i, ITileNotification **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI bu2_put_SuccTile( IBackgroundUploader2 *i, ITileNotification *v ) { return S_OK; }
static HRESULT WINAPI bu2_get_FailTile( IBackgroundUploader2 *i, ITileNotification **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI bu2_put_FailTile( IBackgroundUploader2 *i, ITileNotification *v ) { return S_OK; }
static const IBackgroundUploader2Vtbl bu2_vtbl =
{ bu2_QueryInterface, bu2_AddRef, bu2_Release, bu2_GetIids, bu2_GetRuntimeClassName, bu2_GetTrustLevel, bu2_get_TransferGroup, bu2_put_TransferGroup, bu2_get_SuccToast, bu2_put_SuccToast, bu2_get_FailToast, bu2_put_FailToast, bu2_get_SuccTile, bu2_put_SuccTile, bu2_get_FailTile, bu2_put_FailTile };

DEFINE_IINSPECTABLE( bu3, IBackgroundUploader3, struct bg_uploader, IBackgroundUploader_iface )
static HRESULT WINAPI bu3_get_CompletionGroup( IBackgroundUploader3 *i, IBackgroundTransferCompletionGroup **v )
{ *v = impl_from_IBackgroundUploader3( i )->completion_group; if (*v) IBackgroundTransferCompletionGroup_AddRef( *v ); return S_OK; }
static const IBackgroundUploader3Vtbl bu3_vtbl =
{ bu3_QueryInterface, bu3_AddRef, bu3_Release, bu3_GetIids, bu3_GetRuntimeClassName, bu3_GetTrustLevel, bu3_get_CompletionGroup };

static HRESULT bg_uploader_create( IBackgroundTransferCompletionGroup *cg, IBackgroundUploader **out )
{
    struct bg_uploader *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IBackgroundUploader_iface.lpVtbl = &bu_vtbl;
    impl->IBackgroundTransferBase_iface.lpVtbl = &bu_base_vtbl;
    impl->IBackgroundUploader2_iface.lpVtbl = &bu2_vtbl;
    impl->IBackgroundUploader3_iface.lpVtbl = &bu3_vtbl;
    impl->ref = 1;
    bg_make_hstring( L"POST", &impl->method );
    if (cg) { impl->completion_group = cg; IBackgroundTransferCompletionGroup_AddRef( cg ); }
    *out = &impl->IBackgroundUploader_iface;
    return S_OK;
}

struct bu_af
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundUploaderFactory IBackgroundUploaderFactory_iface;
    IBackgroundUploaderStaticMethods IBackgroundUploaderStaticMethods_iface;
    IBackgroundUploaderStaticMethods2 IBackgroundUploaderStaticMethods2_iface;
    IBackgroundUploaderUserConsent IBackgroundUploaderUserConsent_iface;
};
static inline struct bu_af *impl_from_bu_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bu_af, IActivationFactory_iface ); }
static HRESULT WINAPI bu_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct bu_af *impl = impl_from_bu_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundUploaderFactory )) { *out = &impl->IBackgroundUploaderFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundUploaderStaticMethods )) { *out = &impl->IBackgroundUploaderStaticMethods_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundUploaderStaticMethods2 )) { *out = &impl->IBackgroundUploaderStaticMethods2_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundUploaderUserConsent )) { *out = &impl->IBackgroundUploaderUserConsent_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bu_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI bu_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI bu_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory, IID_IBackgroundUploaderFactory, IID_IBackgroundUploaderStaticMethods, IID_IBackgroundUploaderStaticMethods2, IID_IBackgroundUploaderUserConsent }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI bu_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundUploader, n ); }
static HRESULT WINAPI bu_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bu_af_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{ IBackgroundUploader *u = NULL; HRESULT hr = bg_uploader_create( NULL, &u ); if (SUCCEEDED(hr)) *inst = (IInspectable *)u; return hr; }
static const IActivationFactoryVtbl bu_af_vtbl =
{ bu_af_QI, bu_af_AddRef, bu_af_Release, bu_af_GetIids, bu_af_GetRuntimeClassName, bu_af_GetTrustLevel, bu_af_ActivateInstance };

DEFINE_IINSPECTABLE( bu_fac, IBackgroundUploaderFactory, struct bu_af, IActivationFactory_iface )
static HRESULT WINAPI bu_fac_CreateWithCompletionGroup( IBackgroundUploaderFactory *i, IBackgroundTransferCompletionGroup *cg, IBackgroundUploader **out )
{ return bg_uploader_create( cg, out ); }
static const IBackgroundUploaderFactoryVtbl bu_fac_vtbl =
{ bu_fac_QueryInterface, bu_fac_AddRef, bu_fac_Release, bu_fac_GetIids, bu_fac_GetRuntimeClassName, bu_fac_GetTrustLevel, bu_fac_CreateWithCompletionGroup };

static HRESULT empty_uploads_op( IAsyncOperation_IVectorView_UploadOperation **op )
{
    IVectorView_UploadOperation *view = NULL;
    HRESULT hr = bg_upload_vec_view_create( NULL, 0, &view );
    hr = bg_async_op_completed_iface( &IID_IAsyncOperation_IVectorView_UploadOperation,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Networking.BackgroundTransfer.UploadOperation>>",
            hr, (IUnknown *)view, (void **)op );
    if (view) IVectorView_UploadOperation_Release( view );
    return hr;
}

DEFINE_IINSPECTABLE( bu_sta, IBackgroundUploaderStaticMethods, struct bu_af, IActivationFactory_iface )
static HRESULT WINAPI bu_sta_GetCurrentUploadsAsync( IBackgroundUploaderStaticMethods *i, IAsyncOperation_IVectorView_UploadOperation **op )
{ return empty_uploads_op( op ); }
static HRESULT WINAPI bu_sta_GetCurrentUploadsForGroupAsync( IBackgroundUploaderStaticMethods *i, HSTRING g, IAsyncOperation_IVectorView_UploadOperation **op )
{ return empty_uploads_op( op ); }
static const IBackgroundUploaderStaticMethodsVtbl bu_sta_vtbl =
{ bu_sta_QueryInterface, bu_sta_AddRef, bu_sta_Release, bu_sta_GetIids, bu_sta_GetRuntimeClassName, bu_sta_GetTrustLevel, bu_sta_GetCurrentUploadsAsync, bu_sta_GetCurrentUploadsForGroupAsync };

DEFINE_IINSPECTABLE( bu_sta2, IBackgroundUploaderStaticMethods2, struct bu_af, IActivationFactory_iface )
static HRESULT WINAPI bu_sta2_GetCurrentUploadsForTransferGroupAsync( IBackgroundUploaderStaticMethods2 *i, IBackgroundTransferGroup *g, IAsyncOperation_IVectorView_UploadOperation **op )
{ return empty_uploads_op( op ); }
static const IBackgroundUploaderStaticMethods2Vtbl bu_sta2_vtbl =
{ bu_sta2_QueryInterface, bu_sta2_AddRef, bu_sta2_Release, bu_sta2_GetIids, bu_sta2_GetRuntimeClassName, bu_sta2_GetTrustLevel, bu_sta2_GetCurrentUploadsForTransferGroupAsync };

DEFINE_IINSPECTABLE( bu_uc, IBackgroundUploaderUserConsent, struct bu_af, IActivationFactory_iface )
static HRESULT WINAPI bu_uc_RequestUnconstrainedUploadsAsync( IBackgroundUploaderUserConsent *i, IIterable_UploadOperation *ops, IAsyncOperation_UnconstrainedTransferRequestResult **op )
{
    IUnconstrainedTransferRequestResult *res = NULL;
    HRESULT hr = bg_unconstrained_result_create( TRUE, &res );
    hr = bg_async_op_completed_iface( &IID_IAsyncOperation_UnconstrainedTransferRequestResult,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Networking.BackgroundTransfer.UnconstrainedTransferRequestResult>",
            hr, (IUnknown *)res, (void **)op );
    if (res) IUnconstrainedTransferRequestResult_Release( res );
    return hr;
}
static const IBackgroundUploaderUserConsentVtbl bu_uc_vtbl =
{ bu_uc_QueryInterface, bu_uc_AddRef, bu_uc_Release, bu_uc_GetIids, bu_uc_GetRuntimeClassName, bu_uc_GetTrustLevel, bu_uc_RequestUnconstrainedUploadsAsync };

static struct bu_af bu_af_singleton = { { &bu_af_vtbl }, { &bu_fac_vtbl }, { &bu_sta_vtbl }, { &bu_sta2_vtbl }, { &bu_uc_vtbl } };
IActivationFactory *bg_uploader_factory = &bu_af_singleton.IActivationFactory_iface;

/* ======================== ContentPrefetcher ======================== */

struct pref_af
{
    IActivationFactory IActivationFactory_iface;
    IContentPrefetcher IContentPrefetcher_iface;
    IContentPrefetcherTime IContentPrefetcherTime_iface;
    IUriRuntimeClass *indirect_uri;
};
static inline struct pref_af *impl_from_pref_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pref_af, IActivationFactory_iface ); }
static HRESULT WINAPI pref_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct pref_af *impl = impl_from_pref_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IContentPrefetcher )) { *out = &impl->IContentPrefetcher_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IContentPrefetcherTime )) { *out = &impl->IContentPrefetcherTime_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI pref_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI pref_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI pref_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory, IID_IContentPrefetcher, IID_IContentPrefetcherTime }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI pref_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_ContentPrefetcher, n ); }
static HRESULT WINAPI pref_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI pref_af_ActivateInstance( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl pref_af_vtbl =
{ pref_af_QI, pref_af_AddRef, pref_af_Release, pref_af_GetIids, pref_af_GetRuntimeClassName, pref_af_GetTrustLevel, pref_af_ActivateInstance };

DEFINE_IINSPECTABLE( pref, IContentPrefetcher, struct pref_af, IActivationFactory_iface )
static HRESULT WINAPI pref_get_ContentUris( IContentPrefetcher *i, IVector_Uri **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI pref_put_IndirectContentUri( IContentPrefetcher *i, IUriRuntimeClass *v )
{
    struct pref_af *impl = impl_from_IContentPrefetcher( i );
    if (impl->indirect_uri) IUriRuntimeClass_Release( impl->indirect_uri );
    impl->indirect_uri = v; if (v) IUriRuntimeClass_AddRef( v );
    return S_OK;
}
static HRESULT WINAPI pref_get_IndirectContentUri( IContentPrefetcher *i, IUriRuntimeClass **v )
{ *v = impl_from_IContentPrefetcher( i )->indirect_uri; if (*v) IUriRuntimeClass_AddRef( *v ); return S_OK; }
static const IContentPrefetcherVtbl pref_vtbl =
{ pref_QueryInterface, pref_AddRef, pref_Release, pref_GetIids, pref_GetRuntimeClassName, pref_GetTrustLevel, pref_get_ContentUris, pref_put_IndirectContentUri, pref_get_IndirectContentUri };

DEFINE_IINSPECTABLE( preft, IContentPrefetcherTime, struct pref_af, IActivationFactory_iface )
static HRESULT WINAPI preft_get_LastSuccessfulPrefetchTime( IContentPrefetcherTime *i, IReference_DateTime **v ) { *v = NULL; return S_OK; }
static const IContentPrefetcherTimeVtbl preft_vtbl =
{ preft_QueryInterface, preft_AddRef, preft_Release, preft_GetIids, preft_GetRuntimeClassName, preft_GetTrustLevel, preft_get_LastSuccessfulPrefetchTime };

static struct pref_af pref_af_singleton = { { &pref_af_vtbl }, { &pref_vtbl }, { &preft_vtbl }, NULL };
IActivationFactory *bg_content_prefetcher_factory = &pref_af_singleton.IActivationFactory_iface;
