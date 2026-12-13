/*
 * Clean-room Crypt32 Async Handles, Default Contexts, Server OCSP Responses,
 * CryptObjectLocator, and TimeStamp APIs.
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

#include "windef.h"
#include "winbase.h"
#include "wincrypt.h"
#include "crypt32_private.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypt);

/* =========================================================================
 * Async Handle API
 * ========================================================================= */

struct async_param
{
    struct list entry;
    LPSTR oid;
    BOOL is_int_oid;
    void *value;
    PFN_CRYPT_ASYNC_PARAM_FREE_FUNC free_func;
};

struct crypt_async_handle
{
    DWORD flags;
    CRITICAL_SECTION cs;
    struct list params;
};

static BOOL async_oid_matches(const struct async_param *p, LPCSTR oid)
{
    if (p->is_int_oid || IS_INTOID(oid))
        return p->oid == oid;
    return !strcmp(p->oid, oid);
}

BOOL WINAPI CryptCreateAsyncHandle(DWORD dwFlags, PHCRYPTASYNC phAsync)
{
    struct crypt_async_handle *async;

    TRACE("(%#lx, %p)\n", dwFlags, phAsync);

    if (!phAsync || dwFlags)
    {
        if (phAsync) *phAsync = NULL;
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    async = CryptMemAlloc(sizeof(*async));
    if (!async)
    {
        *phAsync = NULL;
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    async->flags = dwFlags;
    InitializeCriticalSection(&async->cs);
    list_init(&async->params);

    *phAsync = async;
    return TRUE;
}

BOOL WINAPI CryptCloseAsyncHandle(HCRYPTASYNC hAsync)
{
    struct crypt_async_handle *async = hAsync;
    struct async_param *param, *next;

    TRACE("(%p)\n", hAsync);

    if (!async)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    EnterCriticalSection(&async->cs);
    LIST_FOR_EACH_ENTRY_SAFE(param, next, &async->params, struct async_param, entry)
    {
        list_remove(&param->entry);
        if (param->free_func && param->value)
            param->free_func(param->oid, param->value);
        if (!param->is_int_oid)
            CryptMemFree(param->oid);
        CryptMemFree(param);
    }
    LeaveCriticalSection(&async->cs);

    DeleteCriticalSection(&async->cs);
    CryptMemFree(async);
    return TRUE;
}

BOOL WINAPI CryptSetAsyncParam(HCRYPTASYNC hAsync, LPSTR pszParamOid, LPVOID pvParam,
                               PFN_CRYPT_ASYNC_PARAM_FREE_FUNC pfnFree)
{
    struct crypt_async_handle *async = hAsync;
    struct async_param *param;

    TRACE("(%p, %s, %p, %p)\n", hAsync, debugstr_a(pszParamOid), pvParam, pfnFree);

    if (!async || !pszParamOid)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    EnterCriticalSection(&async->cs);
    LIST_FOR_EACH_ENTRY(param, &async->params, struct async_param, entry)
    {
        if (async_oid_matches(param, pszParamOid))
        {
            if (param->free_func && param->value)
                param->free_func(param->oid, param->value);
            if (!pvParam)
            {
                list_remove(&param->entry);
                if (!param->is_int_oid)
                    CryptMemFree(param->oid);
                CryptMemFree(param);
            }
            else
            {
                param->value = pvParam;
                param->free_func = pfnFree;
            }
            LeaveCriticalSection(&async->cs);
            return TRUE;
        }
    }

    if (!pvParam)
    {
        LeaveCriticalSection(&async->cs);
        return TRUE;
    }

    param = CryptMemAlloc(sizeof(*param));
    if (!param)
    {
        LeaveCriticalSection(&async->cs);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    if (IS_INTOID(pszParamOid))
    {
        param->oid = pszParamOid;
        param->is_int_oid = TRUE;
    }
    else
    {
        size_t len = strlen(pszParamOid) + 1;
        param->oid = CryptMemAlloc(len);
        if (!param->oid)
        {
            CryptMemFree(param);
            LeaveCriticalSection(&async->cs);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        memcpy(param->oid, pszParamOid, len);
        param->is_int_oid = FALSE;
    }
    param->value = pvParam;
    param->free_func = pfnFree;
    list_add_tail(&async->params, &param->entry);
    LeaveCriticalSection(&async->cs);
    return TRUE;
}

BOOL WINAPI CryptGetAsyncParam(HCRYPTASYNC hAsync, LPSTR pszParamOid, LPVOID *ppvParam,
                               PFN_CRYPT_ASYNC_PARAM_FREE_FUNC *ppfnFree)
{
    struct crypt_async_handle *async = hAsync;
    struct async_param *param;

    TRACE("(%p, %s, %p, %p)\n", hAsync, debugstr_a(pszParamOid), ppvParam, ppfnFree);

    if (!async || !pszParamOid)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (ppvParam) *ppvParam = NULL;
    if (ppfnFree) *ppfnFree = NULL;

    EnterCriticalSection(&async->cs);
    LIST_FOR_EACH_ENTRY(param, &async->params, struct async_param, entry)
    {
        if (async_oid_matches(param, pszParamOid))
        {
            if (ppvParam) *ppvParam = param->value;
            if (ppfnFree) *ppfnFree = param->free_func;
            LeaveCriticalSection(&async->cs);
            return TRUE;
        }
    }
    LeaveCriticalSection(&async->cs);
    SetLastError(CRYPT_E_NOT_FOUND);
    return FALSE;
}

/* =========================================================================
 * Default Context API
 * ========================================================================= */

struct default_context
{
    struct list entry;
    HCRYPTPROV prov;
    DWORD default_type;
    DWORD flags;
    LPSTR oid;
};

static CRITICAL_SECTION default_ctx_cs;
static CRITICAL_SECTION_DEBUG default_ctx_cs_debug =
{
    0, 0, &default_ctx_cs,
    { &default_ctx_cs_debug.ProcessLocksList, &default_ctx_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": default_ctx_cs") }
};
static CRITICAL_SECTION default_ctx_cs = { &default_ctx_cs_debug, -1, 0, 0, 0, 0 };
static struct list default_ctx_list = LIST_INIT(default_ctx_list);

BOOL WINAPI CryptInstallDefaultContext(HCRYPTPROV hCryptProv, DWORD dwDefaultType,
                                       const void *pvDefaultPara, DWORD dwFlags,
                                       void *pvReserved, HCRYPTDEFAULTCONTEXT *phDefaultContext)
{
    struct default_context *ctx;

    TRACE("(%Ix, %#lx, %p, %#lx, %p, %p)\n", hCryptProv, dwDefaultType, pvDefaultPara,
          dwFlags, pvReserved, phDefaultContext);

    if (!hCryptProv || pvReserved)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (dwDefaultType != CRYPT_DEFAULT_CONTEXT_CERT_SIGN_OID &&
        dwDefaultType != CRYPT_DEFAULT_CONTEXT_MULTI_CERT_SIGN_OID)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    ctx = CryptMemAlloc(sizeof(*ctx));
    if (!ctx)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    memset(ctx, 0, sizeof(*ctx));
    ctx->prov = hCryptProv;
    ctx->default_type = dwDefaultType;
    ctx->flags = dwFlags;

    if (dwDefaultType == CRYPT_DEFAULT_CONTEXT_CERT_SIGN_OID && pvDefaultPara)
    {
        const char *oid = pvDefaultPara;
        size_t len = strlen(oid) + 1;
        ctx->oid = CryptMemAlloc(len);
        if (!ctx->oid)
        {
            CryptMemFree(ctx);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        memcpy(ctx->oid, oid, len);
    }

    EnterCriticalSection(&default_ctx_cs);
    list_add_head(&default_ctx_list, &ctx->entry);
    LeaveCriticalSection(&default_ctx_cs);

    if (phDefaultContext)
        *phDefaultContext = ctx;
    return TRUE;
}

BOOL WINAPI CryptUninstallDefaultContext(HCRYPTDEFAULTCONTEXT hDefaultContext, DWORD dwFlags,
                                         void *pvReserved)
{
    struct default_context *ctx, *next;
    BOOL found = FALSE;

    TRACE("(%p, %#lx, %p)\n", hDefaultContext, dwFlags, pvReserved);

    if (!hDefaultContext || pvReserved)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    EnterCriticalSection(&default_ctx_cs);
    LIST_FOR_EACH_ENTRY_SAFE(ctx, next, &default_ctx_list, struct default_context, entry)
    {
        if (ctx == hDefaultContext)
        {
            list_remove(&ctx->entry);
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&default_ctx_cs);

    if (!found)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (ctx->flags & CRYPT_DEFAULT_CONTEXT_AUTO_RELEASE_FLAG)
        CryptReleaseContext(ctx->prov, 0);
    CryptMemFree(ctx->oid);
    CryptMemFree(ctx);
    return TRUE;
}

/* =========================================================================
 * Server OCSP Response API
 * ========================================================================= */

struct server_ocsp_response
{
    LONG ref;
    PCCERT_CHAIN_CONTEXT chain;
    DWORD flags;
};

struct server_ocsp_response_context
{
    LONG ref;
    CERT_SERVER_OCSP_RESPONSE_CONTEXT ctx;
};

HCERT_SERVER_OCSP_RESPONSE WINAPI CertOpenServerOcspResponse(PCCERT_CHAIN_CONTEXT pChainContext,
                                                             DWORD dwFlags, void *pvReserved)
{
    struct server_ocsp_response *resp;

    TRACE("(%p, %#lx, %p)\n", pChainContext, dwFlags, pvReserved);

    if (!pChainContext || pvReserved)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    resp = CryptMemAlloc(sizeof(*resp));
    if (!resp)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    resp->ref = 1;
    resp->chain = CertDuplicateCertificateChain(pChainContext);
    resp->flags = dwFlags;
    return resp;
}

void WINAPI CertAddRefServerOcspResponse(HCERT_SERVER_OCSP_RESPONSE hServerOcspResponse)
{
    struct server_ocsp_response *resp = hServerOcspResponse;

    TRACE("(%p)\n", hServerOcspResponse);
    if (resp)
        InterlockedIncrement(&resp->ref);
}

void WINAPI CertCloseServerOcspResponse(HCERT_SERVER_OCSP_RESPONSE hServerOcspResponse,
                                        DWORD dwFlags)
{
    struct server_ocsp_response *resp = hServerOcspResponse;

    TRACE("(%p, %#lx)\n", hServerOcspResponse, dwFlags);
    if (!resp)
        return;

    if (InterlockedDecrement(&resp->ref) == 0)
    {
        if (resp->chain)
            CertFreeCertificateChain(resp->chain);
        CryptMemFree(resp);
    }
}

PCCERT_SERVER_OCSP_RESPONSE_CONTEXT WINAPI CertGetServerOcspResponseContext(
    HCERT_SERVER_OCSP_RESPONSE hServerOcspResponse, DWORD dwFlags, void *pvReserved)
{
    TRACE("(%p, %#lx, %p)\n", hServerOcspResponse, dwFlags, pvReserved);

    if (!hServerOcspResponse || pvReserved)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    SetLastError(CRYPT_E_REVOCATION_OFFLINE);
    return NULL;
}

void WINAPI CertAddRefServerOcspResponseContext(
    PCCERT_SERVER_OCSP_RESPONSE_CONTEXT pServerOcspResponseContext)
{
    struct server_ocsp_response_context *obj;

    TRACE("(%p)\n", pServerOcspResponseContext);
    if (!pServerOcspResponseContext)
        return;

    obj = CONTAINING_RECORD(pServerOcspResponseContext, struct server_ocsp_response_context, ctx);
    InterlockedIncrement(&obj->ref);
}

void WINAPI CertFreeServerOcspResponseContext(
    PCCERT_SERVER_OCSP_RESPONSE_CONTEXT pServerOcspResponseContext)
{
    struct server_ocsp_response_context *obj;

    TRACE("(%p)\n", pServerOcspResponseContext);
    if (!pServerOcspResponseContext)
        return;

    obj = CONTAINING_RECORD(pServerOcspResponseContext, struct server_ocsp_response_context, ctx);
    if (InterlockedDecrement(&obj->ref) == 0)
    {
        CryptMemFree(obj->ctx.pbEncodedOcspResponse);
        CryptMemFree(obj);
    }
}

/* =========================================================================
 * CryptObjectLocator API
 * ========================================================================= */

typedef void (WINAPI *PFN_CRYPT_OBJECT_LOCATOR_FREE_DATA)(void *pvPluginContext, BYTE *pbData);
typedef BOOL (WINAPI *PFN_CRYPT_OBJECT_LOCATOR_GET)(void *pvPluginContext, CRYPT_DATA_BLOB *pIdentifier,
    DWORD dwNameType, CRYPT_DATA_BLOB *pHashSlug, BYTE **ppbData, DWORD *pcbData,
    void **ppvContent, BOOL *pfIsChanged);
typedef void (WINAPI *PFN_CRYPT_OBJECT_LOCATOR_RELEASE)(DWORD dwReason, void *pvPluginContext);

struct crypt_object_locator
{
    LONG ref;
    void *plugin_ctx;
    void *content;
    BYTE *data;
    DWORD data_len;
    BOOL changed;
    PFN_CRYPT_OBJECT_LOCATOR_FREE_DATA free_data;
    PFN_CRYPT_OBJECT_LOCATOR_GET get_func;
    PFN_CRYPT_OBJECT_LOCATOR_RELEASE release_func;
};

BOOL WINAPI CryptObjectLocatorInitialize(void *pfnTable, void *pvReserved, void *pCallback,
                                         void *pvCallbackContext, void **ppvLocator)
{
    struct crypt_object_locator *loc;

    TRACE("(%p, %p, %p, %p, %p)\n", pfnTable, pvReserved, pCallback, pvCallbackContext, ppvLocator);

    if (!ppvLocator)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    loc = CryptMemAlloc(sizeof(*loc));
    if (!loc)
    {
        *ppvLocator = NULL;
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    memset(loc, 0, sizeof(*loc));
    loc->ref = 1;
    loc->plugin_ctx = pvCallbackContext;
    *ppvLocator = loc;
    return TRUE;
}

void WINAPI CryptObjectLocatorFree(void *pvLocator)
{
    struct crypt_object_locator *loc = pvLocator;

    TRACE("(%p)\n", pvLocator);
    if (!loc)
        return;

    if (InterlockedDecrement(&loc->ref) == 0)
    {
        if (loc->data && loc->free_data)
            loc->free_data(loc->plugin_ctx, loc->data);
        else
            CryptMemFree(loc->data);
        CryptMemFree(loc);
    }
}

BOOL WINAPI CryptObjectLocatorGet(void *pvLocator, CRYPT_DATA_BLOB *pIdentifier, void **ppvContent)
{
    struct crypt_object_locator *loc = pvLocator;

    TRACE("(%p, %p, %p)\n", pvLocator, pIdentifier, ppvContent);

    if (!loc || !pIdentifier || !ppvContent)
    {
        if (ppvContent) *ppvContent = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *ppvContent = loc->content;
    if (!loc->content)
    {
        SetLastError(CRYPT_E_NOT_FOUND);
        return FALSE;
    }
    return TRUE;
}

void *WINAPI CryptObjectLocatorGetContent(void *pvLocator)
{
    struct crypt_object_locator *loc = pvLocator;

    TRACE("(%p)\n", pvLocator);
    return loc ? loc->content : NULL;
}

BOOL WINAPI CryptObjectLocatorGetUpdated(void *pvLocator)
{
    struct crypt_object_locator *loc = pvLocator;

    TRACE("(%p)\n", pvLocator);
    if (!loc)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI CryptObjectLocatorIsChanged(void *pvLocator)
{
    struct crypt_object_locator *loc = pvLocator;

    TRACE("(%p)\n", pvLocator);
    return loc ? loc->changed : FALSE;
}

void WINAPI CryptObjectLocatorRelease(DWORD dwReason, void *pvLocator)
{
    struct crypt_object_locator *loc = pvLocator;

    TRACE("(%#lx, %p)\n", dwReason, pvLocator);
    if (!loc)
        return;

    if (loc->release_func)
        loc->release_func(dwReason, loc->plugin_ctx);
    CryptObjectLocatorFree(loc);
}

/* =========================================================================
 * TimeStamp API
 * ========================================================================= */

BOOL WINAPI CryptRetrieveTimeStamp(LPCWSTR wszUrl, DWORD dwRetrievalFlags, DWORD dwTimeout,
                                   LPCSTR pszHashId, const CRYPT_TIMESTAMP_PARA *pPara,
                                   const BYTE *pbData, DWORD cbData,
                                   PCRYPT_TIMESTAMP_CONTEXT *ppTsContext,
                                   PCCERT_CONTEXT *ppTsSigner, HCERTSTORE *phStore)
{
    TRACE("(%s, %#lx, %lu, %s, %p, %p, %lu, %p, %p, %p)\n", debugstr_w(wszUrl),
          dwRetrievalFlags, dwTimeout, debugstr_a(pszHashId), pPara, pbData, cbData,
          ppTsContext, ppTsSigner, phStore);

    if (ppTsContext) *ppTsContext = NULL;
    if (ppTsSigner) *ppTsSigner = NULL;
    if (phStore) *phStore = NULL;

    if (!wszUrl || !pbData || !cbData || !ppTsContext)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    SetLastError(CRYPT_E_NO_PROVIDER);
    return FALSE;
}

BOOL WINAPI CryptVerifyTimeStampSignature(const BYTE *pbTSContentInfo, DWORD cbTSContentInfo,
                                          const BYTE *pbData, DWORD cbData,
                                          HCERTSTORE hAdditionalStore,
                                          PCRYPT_TIMESTAMP_CONTEXT *ppTsContext,
                                          PCCERT_CONTEXT *ppTsSigner, HCERTSTORE *phStore)
{
    HCRYPTMSG msg;
    DWORD msg_type = 0, size = sizeof(msg_type);
    HCERTSTORE msg_store = NULL;
    PCCERT_CONTEXT signer = NULL;
    BOOL ret = FALSE;

    TRACE("(%p, %lu, %p, %lu, %p, %p, %p, %p)\n", pbTSContentInfo, cbTSContentInfo,
          pbData, cbData, hAdditionalStore, ppTsContext, ppTsSigner, phStore);

    if (ppTsContext) *ppTsContext = NULL;
    if (ppTsSigner) *ppTsSigner = NULL;
    if (phStore) *phStore = NULL;

    if (!pbTSContentInfo || !cbTSContentInfo)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    msg = CryptMsgOpenToDecode(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, 0, 0, NULL, NULL);
    if (!msg)
        return FALSE;

    if (!CryptMsgUpdate(msg, pbTSContentInfo, cbTSContentInfo, TRUE))
    {
        CryptMsgClose(msg);
        return FALSE;
    }

    if (!CryptMsgGetParam(msg, CMSG_TYPE_PARAM, 0, &msg_type, &size) || msg_type != CMSG_SIGNED)
    {
        CryptMsgClose(msg);
        SetLastError(CRYPT_E_ASN1_BADTAG);
        return FALSE;
    }

    msg_store = CertOpenStore(CERT_STORE_PROV_MSG, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                              0, 0, msg);
    if (msg_store)
    {
        HCERTSTORE stores[2];
        DWORD store_count = 1;
        stores[0] = msg_store;
        if (hAdditionalStore)
            stores[store_count++] = hAdditionalStore;

        if (CryptMsgGetAndVerifySigner(msg, store_count, stores, 0, &signer, NULL))
        {
            if (ppTsContext)
            {
                DWORD content_len = 0;
                if (CryptMsgGetParam(msg, CMSG_CONTENT_PARAM, 0, NULL, &content_len))
                {
                    PCRYPT_TIMESTAMP_CONTEXT ts = LocalAlloc(LPTR, sizeof(*ts) + content_len + sizeof(CRYPT_TIMESTAMP_INFO));
                    if (ts)
                    {
                        ts->pbEncoded = (BYTE *)(ts + 1);
                        ts->cbEncoded = content_len;
                        ts->pTimeStamp = (PCRYPT_TIMESTAMP_INFO)(ts->pbEncoded + content_len);
                        if (CryptMsgGetParam(msg, CMSG_CONTENT_PARAM, 0, ts->pbEncoded, &ts->cbEncoded))
                        {
                            *ppTsContext = ts;
                            ret = TRUE;
                        }
                        else
                            LocalFree(ts);
                    }
                    else
                        SetLastError(ERROR_OUTOFMEMORY);
                }
            }
            else
                ret = TRUE;

            if (ret && ppTsSigner)
            {
                *ppTsSigner = signer;
                signer = NULL;
            }
        }

        if (signer)
            CertFreeCertificateContext(signer);

        if (ret && phStore)
        {
            *phStore = msg_store;
            msg_store = NULL;
        }
        if (msg_store)
            CertCloseStore(msg_store, 0);
    }

    CryptMsgClose(msg);
    return ret;
}
