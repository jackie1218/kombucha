/* WinRT Windows.Networking.BackgroundTransfer Entry Point & Helpers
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

#include "initguid.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(bgtransfer);

const GUID IID_IReferenceTracker_bg =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

HRESULT bg_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out )
{
    if (!*ftm)
    {
        IUnknown *marshaler = NULL;
        HRESULT hr = CoCreateFreeThreadedMarshaler( outer, &marshaler );
        if (FAILED(hr)) return hr;
        if (InterlockedCompareExchangePointer( (void **)ftm, marshaler, NULL ))
            IUnknown_Release( marshaler );
    }
    return IUnknown_QueryInterface( *ftm, iid, out );
}

HRESULT bg_make_hstring( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_POINTER;
    if (!str || !*str) { *out = NULL; return S_OK; }
    return WindowsCreateString( str, wcslen( str ), out );
}

HRESULT bg_copy_iids( const IID *list, ULONG count, ULONG *iid_count, IID **iids )
{
    IID *copy;
    if (!iid_count || !iids) return E_POINTER;
    copy = CoTaskMemAlloc( count * sizeof(*copy) );
    if (!copy) return E_OUTOFMEMORY;
    memcpy( copy, list, count * sizeof(*copy) );
    *iid_count = count;
    *iids = copy;
    return S_OK;
}

HRESULT bg_map_winhttp_error( DWORD err )
{
    if (!err) return S_OK;
    if (err == ERROR_OPERATION_ABORTED || err == ERROR_CANCELLED || err == ERROR_WINHTTP_OPERATION_CANCELLED)
        return HRESULT_FROM_WIN32( ERROR_CANCELLED );
    if (err >= 12000 && err < 13000)
        return MAKE_HRESULT( SEVERITY_ERROR, FACILITY_WIN32, err );
    return HRESULT_FROM_WIN32( err );
}

WebErrorStatus bg_map_hresult_to_web_error( INT32 hr )
{
    DWORD code = (DWORD)hr & 0xFFFF;
    if ((DWORD)hr == (DWORD)E_ABORT || code == ERROR_CANCELLED || code == ERROR_WINHTTP_OPERATION_CANCELLED)
        return WebErrorStatus_OperationCanceled;
    if (((DWORD)hr & 0xFFFF0000) == 0x80190000)
    {
        switch (code)
        {
        case 300: return WebErrorStatus_MultipleChoices;
        case 301: return WebErrorStatus_MovedPermanently;
        case 302: return WebErrorStatus_Found;
        case 303: return WebErrorStatus_SeeOther;
        case 304: return WebErrorStatus_NotModified;
        case 305: return WebErrorStatus_UseProxy;
        case 307: return WebErrorStatus_TemporaryRedirect;
        case 400: return WebErrorStatus_BadRequest;
        case 401: return WebErrorStatus_Unauthorized;
        case 402: return WebErrorStatus_PaymentRequired;
        case 403: return WebErrorStatus_Forbidden;
        case 404: return WebErrorStatus_NotFound;
        case 405: return WebErrorStatus_MethodNotAllowed;
        case 406: return WebErrorStatus_NotAcceptable;
        case 407: return WebErrorStatus_ProxyAuthenticationRequired;
        case 408: return WebErrorStatus_RequestTimeout;
        case 409: return WebErrorStatus_Conflict;
        case 410: return WebErrorStatus_Gone;
        case 411: return WebErrorStatus_LengthRequired;
        case 412: return WebErrorStatus_PreconditionFailed;
        case 413: return WebErrorStatus_RequestEntityTooLarge;
        case 414: return WebErrorStatus_RequestUriTooLong;
        case 415: return WebErrorStatus_UnsupportedMediaType;
        case 416: return WebErrorStatus_RequestedRangeNotSatisfiable;
        case 417: return WebErrorStatus_ExpectationFailed;
        case 500: return WebErrorStatus_InternalServerError;
        case 501: return WebErrorStatus_NotImplemented;
        case 502: return WebErrorStatus_BadGateway;
        case 503: return WebErrorStatus_ServiceUnavailable;
        case 504: return WebErrorStatus_GatewayTimeout;
        case 505: return WebErrorStatus_HttpVersionNotSupported;
        default: break;
        }
    }
    switch (code)
    {
    case ERROR_WINHTTP_NAME_NOT_RESOLVED: return WebErrorStatus_HostNameNotResolved;
    case ERROR_WINHTTP_TIMEOUT: return WebErrorStatus_Timeout;
    case ERROR_WINHTTP_CANNOT_CONNECT: return WebErrorStatus_CannotConnect;
    case ERROR_WINHTTP_CONNECTION_ERROR: return WebErrorStatus_ConnectionReset;
    case ERROR_WINHTTP_INVALID_SERVER_RESPONSE: return WebErrorStatus_ErrorHttpInvalidServerResponse;
    case ERROR_WINHTTP_REDIRECT_FAILED: return WebErrorStatus_RedirectFailed;
    case ERROR_WINHTTP_SECURE_CERT_CN_INVALID: return WebErrorStatus_CertificateCommonNameIsIncorrect;
    case ERROR_WINHTTP_SECURE_CERT_DATE_INVALID: return WebErrorStatus_CertificateExpired;
    case ERROR_WINHTTP_SECURE_CERT_REVOKED: return WebErrorStatus_CertificateRevoked;
    case ERROR_WINHTTP_SECURE_INVALID_CERT: return WebErrorStatus_CertificateIsInvalid;
    case ERROR_WINHTTP_SECURE_FAILURE: return WebErrorStatus_CertificateContainsErrors;
    default: return WebErrorStatus_Unknown;
    }
}

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    TRACE( "hinst %p, reason %lu, reserved %p.\n", hinst, reason, reserved );
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls( hinst );
    return TRUE;
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    static const struct
    {
        const WCHAR *name;
        IActivationFactory **factory;
    }
    factories[] =
    {
        { RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundDownloader, &bg_downloader_factory },
        { RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferGroup, &bg_transfer_group_factory },
        { RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferError, &bg_transfer_error_factory },
        { RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferCompletionGroup, &bg_completion_group_factory },
        { RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferContentPart, &bg_content_part_factory },
        { RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundUploader, &bg_uploader_factory },
        { RuntimeClass_Windows_Networking_BackgroundTransfer_ContentPrefetcher, &bg_content_prefetcher_factory },
    };
    const WCHAR *buffer;
    unsigned int i;

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer( classid, NULL );
    for (i = 0; i < ARRAY_SIZE(factories); i++)
    {
        if (!wcscmp( buffer, factories[i].name ))
            return IActivationFactory_QueryInterface( *factories[i].factory, &IID_IActivationFactory, (void **)factory );
    }

    WARN( "class %s not available.\n", debugstr_hstring( classid ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}
