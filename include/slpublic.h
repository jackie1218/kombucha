/*
 *
 * Copyright 2008 Alistair Leslie-Hughes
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
#ifndef __WINE_SLPUBLIC_H
#define __WINE_SLPUBLIC_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _SLC_
#define SLCAPI
#else
#define SLCAPI DECLSPEC_IMPORT
#endif

typedef GUID SLID;

typedef PVOID HSLC;

typedef enum _tagSLDATATYPE
{
    SL_DATA_NONE     = REG_NONE,
    SL_DATA_SZ       = REG_SZ,
    SL_DATA_DWORD    = REG_DWORD,
    SL_DATA_BINARY   = REG_BINARY,
    SL_DATA_MULTI_SZ = REG_MULTI_SZ,
    SL_DATA_SUM      = 100,
} SLDATATYPE;

typedef enum _tagSLLICENSINGSTATUS
{
    SL_LICENSING_STATUS_UNLICENSED,
    SL_LICENSING_STATUS_LICENSED,
    SL_LICENSING_STATUS_IN_GRACE_PERIOD,
    SL_LICENSING_STATUS_NOTIFICATION,
    SL_LICENSING_STATUS_LAST
} SLLICENSINGSTATUS;

typedef enum _tagSLIDTYPE
{
    SL_ID_APPLICATION = 0,
    SL_ID_PRODUCT_SKU,
    SL_ID_LICENSE_FILE,
    SL_ID_LICENSE,
    SL_ID_PKEY,
    SL_ID_ALL_LICENSES,
    SL_ID_ALL_LICENSE_FILES,
    SL_ID_STORE_TOKEN,
    SL_ID_LAST
} SLIDTYPE;

typedef enum _SL_GENUINE_STATE
{
    SL_GEN_STATE_IS_GENUINE = 0,
    SL_GEN_STATE_INVALID_LICENSE,
    SL_GEN_STATE_TAMPERED,
    SL_GEN_STATE_OFFLINE,
    SL_GEN_STATE_LAST
} SL_GENUINE_STATE;

typedef struct _tagSL_LICENSING_STATUS
{
    SLID SkuId;
    SLLICENSINGSTATUS eStatus;
    DWORD dwGraceTime;
    DWORD dwTotalGraceDays;
    HRESULT hrReason;
    UINT64 qwValidityExpiration;
} SL_LICENSING_STATUS;

typedef struct _tagSL_ACTIVATION_INFO_HEADER
{
    DWORD cbSize;
    DWORD type;
} SL_ACTIVATION_INFO_HEADER;

SLCAPI HRESULT WINAPI SLClose(HSLC);
SLCAPI HRESULT WINAPI SLConsumeRight(HSLC, const SLID*, const SLID*, LPCWSTR, PVOID);
SLCAPI HRESULT WINAPI SLConsumeWindowsRight(DWORD);
SLCAPI HRESULT WINAPI SLDepositOfflineConfirmationId(HSLC, const SLID*, LPCWSTR, LPCWSTR);
SLCAPI HRESULT WINAPI SLDepositOfflineConfirmationIdEx(HSLC, const SLID*, LPCWSTR, LPCWSTR, DWORD);
SLCAPI HRESULT WINAPI SLFireEvent(HSLC, LPCWSTR, const SLID*);
SLCAPI HRESULT WINAPI SLGenerateOfflineInstallationId(HSLC, const SLID*, LPWSTR*);
SLCAPI HRESULT WINAPI SLGenerateOfflineInstallationIdEx(HSLC, const SLID*, const SL_ACTIVATION_INFO_HEADER*, LPWSTR*);
SLCAPI HRESULT WINAPI SLGetApplicationInformation(HSLC, const SLID*, LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetGenuineInformation(const SLID*, LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetInstalledProductKeyIds(HSLC, const SLID*, UINT*, SLID**);
SLCAPI HRESULT WINAPI SLGetLicense(HSLC, const SLID*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetLicenseFileId(HSLC, UINT, const BYTE*, SLID*);
SLCAPI HRESULT WINAPI SLGetLicenseInformation(HSLC, const SLID*, LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetLicensingStatusInformation(HSLC, const SLID*, const SLID*, LPCWSTR, UINT*, SL_LICENSING_STATUS**);
SLCAPI HRESULT WINAPI SLGetPKeyId(HSLC, LPCWSTR, LPCWSTR, UINT, const BYTE*, SLID*);
SLCAPI HRESULT WINAPI SLGetPKeyInformation(HSLC, const SLID*, LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetPolicyInformation(HSLC, LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetPolicyInformationDWORD(HSLC, LPCWSTR, LPDWORD);
SLCAPI HRESULT WINAPI SLGetProductSkuInformation(HSLC, const SLID*, LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetSLIDList(HSLC, SLIDTYPE, const SLID*, SLIDTYPE, UINT*, SLID**);
SLCAPI HRESULT WINAPI SLGetServiceInformation(HSLC, LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetWindowsInformation(LPCWSTR, SLDATATYPE*, UINT*, LPBYTE*);
SLCAPI HRESULT WINAPI SLGetWindowsInformationDWORD(LPCWSTR, LPDWORD);
SLCAPI HRESULT WINAPI SLInstallLicense(HSLC, UINT, const BYTE*, SLID*);
SLCAPI HRESULT WINAPI SLInstallProofOfPurchase(HSLC, LPCWSTR, LPCWSTR, UINT, const BYTE*, SLID*);
SLCAPI HRESULT WINAPI SLIsWindowsGenuineLocal(SL_GENUINE_STATE*);
SLCAPI HRESULT WINAPI SLOpen(HSLC*);
SLCAPI HRESULT WINAPI SLReArmWindows(void);
SLCAPI HRESULT WINAPI SLRegisterEvent(HSLC, LPCWSTR, const SLID*, HANDLE);
SLCAPI HRESULT WINAPI SLRegisterWindowsEvent(HANDLE, BOOL);
SLCAPI HRESULT WINAPI SLSetCurrentProductKey(HSLC, const SLID*, const SLID*);
SLCAPI HRESULT WINAPI SLSetGenuineInformation(const SLID*, LPCWSTR, SLDATATYPE, UINT, const BYTE*);
SLCAPI HRESULT WINAPI SLUninstallLicense(HSLC, const SLID*);
SLCAPI HRESULT WINAPI SLUninstallProofOfPurchase(HSLC, const SLID*);
SLCAPI HRESULT WINAPI SLUnregisterEvent(HSLC, LPCWSTR, const SLID*, HANDLE);
SLCAPI HRESULT WINAPI SLUnregisterWindowsEvent(HANDLE, BOOL);

#ifdef __cplusplus
}
#endif

#endif /* __WINE_SLPUBLIC_H */
