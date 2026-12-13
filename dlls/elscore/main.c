/*
 * Extended Linguistic Services (elscore.dll)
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

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(elscore);

typedef struct _MAPPING_DATA_RANGE
{
    DWORD  dwStartIndex;
    DWORD  dwEndIndex;
    LPWSTR pszDescription;
    DWORD  dwDescriptionLength;
    LPVOID pData;
    DWORD  dwDataSize;
    LPWSTR pszContentType;
    LPWSTR *prgActionIds;
    DWORD  dwActionsCount;
    LPWSTR *prgActionDisplayNames;
} MAPPING_DATA_RANGE, *PMAPPING_DATA_RANGE;

typedef struct _MAPPING_PROPERTY_BAG
{
    SIZE_T              Size;
    PMAPPING_DATA_RANGE prgResultRanges;
    DWORD               dwRangesCount;
    LPVOID              pServiceData;
    DWORD               dwServiceDataSize;
    LPVOID              pCallerData;
    DWORD               dwCallerDataSize;
    LPVOID              pContext;
} MAPPING_PROPERTY_BAG, *PMAPPING_PROPERTY_BAG;

typedef struct _MAPPING_SERVICE_INFO
{
    SIZE_T Size;
    LPWSTR pszCopyright;
    WORD   wMajorVersion;
    WORD   wMinorVersion;
    WORD   wBuildVersion;
    WORD   wStepVersion;
    DWORD  dwInputContentTypesCount;
    LPWSTR *prgInputContentTypes;
    DWORD  dwOutputContentTypesCount;
    LPWSTR *prgOutputContentTypes;
    DWORD  dwInputLanguagesCount;
    LPWSTR *prgInputLanguages;
    DWORD  dwOutputLanguagesCount;
    LPWSTR *prgOutputLanguages;
    DWORD  dwInputScriptsCount;
    LPWSTR *prgInputScripts;
    DWORD  dwOutputScriptsCount;
    LPWSTR *prgOutputScripts;
    GUID   guid;
    LPWSTR pszCategory;
    LPWSTR pszDescription;
    DWORD  dwPrivateDataSize;
    LPVOID pPrivateData;
    LPVOID pContext;
    unsigned IsOneToOneLanguageMapping : 1;
    unsigned HasSubservices : 1;
    unsigned OnlineOnly : 1;
    unsigned ServiceType : 2;
} MAPPING_SERVICE_INFO, *PMAPPING_SERVICE_INFO;

/***********************************************************************
 *      MappingGetServices (elscore.@)
 */
HRESULT WINAPI MappingGetServices(void *options, PMAPPING_SERVICE_INFO *services, DWORD *count)
{
    FIXME("(%p, %p, %p) stub\n", options, services, count);

    if (!services || !count)
        return E_INVALIDARG;

    *services = NULL;
    *count = 0;
    return S_OK;
}

/***********************************************************************
 *      MappingFreeServices (elscore.@)
 */
HRESULT WINAPI MappingFreeServices(PMAPPING_SERVICE_INFO service_info)
{
    TRACE("(%p)\n", service_info);

    if (service_info)
        HeapFree(GetProcessHeap(), 0, service_info);
    return S_OK;
}

/***********************************************************************
 *      MappingRecognizeText (elscore.@)
 */
HRESULT WINAPI MappingRecognizeText(PMAPPING_SERVICE_INFO service_info, LPCWSTR text,
                                    DWORD length, DWORD index, void *options,
                                    PMAPPING_PROPERTY_BAG bag)
{
    FIXME("(%p, %s, %lu, %lu, %p, %p) stub\n", service_info, debugstr_wn(text, length),
          length, index, options, bag);

    if (!service_info || !text || !bag || bag->Size < sizeof(*bag))
        return E_INVALIDARG;

    bag->prgResultRanges = NULL;
    bag->dwRangesCount = 0;
    bag->pServiceData = NULL;
    bag->dwServiceDataSize = 0;
    return E_NOTIMPL;
}

/***********************************************************************
 *      MappingDoAction (elscore.@)
 */
HRESULT WINAPI MappingDoAction(PMAPPING_PROPERTY_BAG bag, DWORD range_index, LPCWSTR action_id)
{
    FIXME("(%p, %lu, %s) stub\n", bag, range_index, debugstr_w(action_id));

    if (!bag || !action_id)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

/***********************************************************************
 *      MappingFreePropertyBag (elscore.@)
 */
HRESULT WINAPI MappingFreePropertyBag(PMAPPING_PROPERTY_BAG bag)
{
    TRACE("(%p)\n", bag);

    if (!bag)
        return E_INVALIDARG;

    if (bag->prgResultRanges)
    {
        HeapFree(GetProcessHeap(), 0, bag->prgResultRanges);
        bag->prgResultRanges = NULL;
    }
    bag->dwRangesCount = 0;
    if (bag->pServiceData)
    {
        HeapFree(GetProcessHeap(), 0, bag->pServiceData);
        bag->pServiceData = NULL;
    }
    bag->dwServiceDataSize = 0;
    return S_OK;
}
