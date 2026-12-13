/*
 * Copyright 2019 Hans Leidekker for CodeWeavers
 * Copyright 2026 Kombucha Contributors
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
#include <string.h>
#include <wchar.h>
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "amsi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(amsi);

#define AMSI_CTX_MAGIC     0x414d5349u
#define AMSI_UAC_CTX_MAGIC 0x49534d4fu
#define AMSI_SESSION_MAGIC 0x53455353u

struct amsi_context
{
    DWORD magic;
    WCHAR *app_name;
    LONG next_session_id;
};

struct amsi_session
{
    DWORD magic;
    struct amsi_context *ctx;
    LONG id;
};

static BOOL is_valid_amsi_context( HAMSICONTEXT context )
{
    const struct amsi_context *ctx = (const struct amsi_context *)context;
    return ctx && ctx->magic == AMSI_CTX_MAGIC;
}

static BOOL is_valid_uac_context( HAMSICONTEXT context )
{
    const struct amsi_context *ctx = (const struct amsi_context *)context;
    return ctx && ctx->magic == AMSI_UAC_CTX_MAGIC;
}

HRESULT WINAPI AmsiInitialize( const WCHAR *appname, HAMSICONTEXT *context )
{
    struct amsi_context *ctx;
    SIZE_T len;

    TRACE( "%s, %p\n", debugstr_w(appname), context );

    if (!appname || !appname[0] || !context)
        return E_INVALIDARG;

    ctx = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx) );
    if (!ctx)
        return E_OUTOFMEMORY;

    len = wcslen( appname ) + 1;
    ctx->app_name = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (!ctx->app_name)
    {
        HeapFree( GetProcessHeap(), 0, ctx );
        return E_OUTOFMEMORY;
    }
    memcpy( ctx->app_name, appname, len * sizeof(WCHAR) );
    ctx->magic = AMSI_CTX_MAGIC;
    ctx->next_session_id = 0;

    *context = (HAMSICONTEXT)ctx;
    return S_OK;
}

void WINAPI AmsiUninitialize( HAMSICONTEXT context )
{
    struct amsi_context *ctx = (struct amsi_context *)context;

    TRACE( "%p\n", context );

    if (!is_valid_amsi_context( context ))
        return;

    ctx->magic = 0;
    HeapFree( GetProcessHeap(), 0, ctx->app_name );
    HeapFree( GetProcessHeap(), 0, ctx );
}

HRESULT WINAPI AmsiOpenSession( HAMSICONTEXT context, HAMSISESSION *session )
{
    struct amsi_context *ctx = (struct amsi_context *)context;
    struct amsi_session *sess;

    TRACE( "%p, %p\n", context, session );

    if (!is_valid_amsi_context( context ) || !session)
        return E_INVALIDARG;

    sess = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sess) );
    if (!sess)
        return E_OUTOFMEMORY;

    sess->magic = AMSI_SESSION_MAGIC;
    sess->ctx = ctx;
    sess->id = InterlockedIncrement( &ctx->next_session_id );
    *session = (HAMSISESSION)sess;
    return S_OK;
}

void WINAPI AmsiCloseSession( HAMSICONTEXT context, HAMSISESSION session )
{
    struct amsi_session *sess = (struct amsi_session *)session;

    TRACE( "%p, %p\n", context, session );

    if (!is_valid_amsi_context( context ) || !sess || sess->magic != AMSI_SESSION_MAGIC)
        return;

    sess->magic = 0;
    HeapFree( GetProcessHeap(), 0, sess );
}

HRESULT WINAPI AmsiScanBuffer( HAMSICONTEXT context, void *buffer, ULONG length, const WCHAR *name,
                               HAMSISESSION session, AMSI_RESULT *result )
{
    TRACE( "%p, %p, %lu, %s, %p, %p\n", context, buffer, length, debugstr_w(name), session, result );

    if (!is_valid_amsi_context( context ) || !buffer || !length || !result)
        return E_INVALIDARG;

    *result = AMSI_RESULT_NOT_DETECTED;
    return S_OK;
}

HRESULT WINAPI AmsiScanString( HAMSICONTEXT context, const WCHAR *string, const WCHAR *name,
                               HAMSISESSION session, AMSI_RESULT *result )
{
    TRACE( "%p, %s, %s, %p, %p\n", context, debugstr_w(string), debugstr_w(name), session, result );

    if (!is_valid_amsi_context( context ) || !string || !result)
        return E_INVALIDARG;

    *result = AMSI_RESULT_NOT_DETECTED;
    return S_OK;
}

HRESULT WINAPI AmsiNotifyOperation( HAMSICONTEXT context, void *buffer, ULONG length,
                                    const WCHAR *content_name, AMSI_RESULT *result )
{
    TRACE( "%p, %p, %lu, %s, %p\n", context, buffer, length, debugstr_w(content_name), result );

    if (!is_valid_amsi_context( context ) || !buffer || !length || !result)
        return E_INVALIDARG;

    *result = AMSI_RESULT_NOT_DETECTED;
    return S_OK;
}

HRESULT WINAPI AmsiUacInitialize( HAMSICONTEXT *context )
{
    struct amsi_context *ctx;

    TRACE( "%p\n", context );

    if (!context)
        return E_INVALIDARG;

    ctx = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx) );
    if (!ctx)
        return E_OUTOFMEMORY;

    ctx->magic = AMSI_UAC_CTX_MAGIC;
    *context = (HAMSICONTEXT)ctx;
    return S_OK;
}

void WINAPI AmsiUacUninitialize( HAMSICONTEXT context )
{
    struct amsi_context *ctx = (struct amsi_context *)context;

    TRACE( "%p\n", context );

    if (!is_valid_uac_context( context ))
        return;

    ctx->magic = 0;
    HeapFree( GetProcessHeap(), 0, ctx );
}

HRESULT WINAPI AmsiUacScan( HAMSICONTEXT context, void *request_context, AMSI_RESULT *result,
                            void **provider )
{
    TRACE( "%p, %p, %p, %p\n", context, request_context, result, provider );

    if (!is_valid_uac_context( context ) || !request_context || !result || !provider)
        return E_INVALIDARG;

    *result = AMSI_RESULT_NOT_DETECTED;
    *provider = NULL;
    return S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv )
{
    TRACE( "%s, %s, %p\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv );

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
