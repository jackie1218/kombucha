/*
 * Copyright 2008 James Hawkins for CodeWeavers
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

#ifndef __WINE_PROPVARUTIL_H
#define __WINE_PROPVARUTIL_H

#include <shtypes.h>
#include <shlwapi.h>

#ifndef WINE_NTSTATUS_DECLARED
#define WINE_NTSTATUS_DECLARED
typedef LONG NTSTATUS;
#endif

#ifndef PSSTDAPI
#ifdef _PROPSYS_
#define PSSTDAPI          STDAPI
#define PSSTDAPI_(type)   STDAPI_(type)
#else
#define PSSTDAPI          DECLSPEC_IMPORT STDAPI
#define PSSTDAPI_(type)   DECLSPEC_IMPORT STDAPI_(type)
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum tagPROPVAR_CHANGE_FLAGS
{
    PVCHF_DEFAULT           = 0x00000000,
    PVCHF_NOVALUEPROP       = 0x00000001,
    PVCHF_ALPHABOOL         = 0x00000002,
    PVCHF_NOUSEROVERRIDE    = 0x00000004,
    PVCHF_LOCALBOOL         = 0x00000008,
    PVCHF_NOHEXSTRING       = 0x00000010,
};

typedef int PROPVAR_CHANGE_FLAGS;

enum tagPROPVAR_COMPARE_UNIT
{
    PVCU_DEFAULT           = 0x00000000,
    PVCU_SECOND            = 0x00000001,
    PVCU_MINUTE            = 0x00000002,
    PVCU_HOUR              = 0x00000003,
    PVCU_DAY               = 0x00000004,
    PVCU_MONTH             = 0x00000005,
    PVCU_YEAR              = 0x00000006,
};

typedef int PROPVAR_COMPARE_UNIT;

enum tagPROPVAR_COMPARE_FLAGS
{
    PVCF_DEFAULT                        = 0x00000000,
    PVCF_TREATEMPTYASGREATERTHAN        = 0x00000001,
    PVCF_USESTRCMP                      = 0x00000002,
    PVCF_USESTRCMPC                     = 0x00000004,
    PVCF_USESTRCMPI                     = 0x00000008,
    PVCF_USESTRCMPIC                    = 0x00000010,
    PVCF_DIGITSASNUMBERS_CASESENSITIVE  = 0x00000020,
};

typedef int PROPVAR_COMPARE_FLAGS;

enum tagPSTIME_FLAGS
{
    PSTF_UTC   = 0x00000000,
    PSTF_LOCAL = 0x00000001,
};

typedef int PSTIME_FLAGS;

PSSTDAPI_(void) ClearPropVariantArray(PROPVARIANT *rgPropVar, UINT cVars);
PSSTDAPI_(void) ClearVariantArray(VARIANT *pvars, UINT cvars);

PSSTDAPI PropVariantChangeType(PROPVARIANT *ppropvarDest, REFPROPVARIANT propvarSrc,
                               PROPVAR_CHANGE_FLAGS flags, VARTYPE vt);
PSSTDAPI_(INT) PropVariantCompareEx(REFPROPVARIANT propvar1, REFPROPVARIANT propvar2,
                                    PROPVAR_COMPARE_UNIT unit, PROPVAR_COMPARE_FLAGS flags);
PSSTDAPI_(INT) VariantCompare(REFVARIANT var1, REFVARIANT var2);

PSSTDAPI InitPropVariantFromBooleanVector(const BOOL *prgf, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromBuffer(const VOID *pv, UINT cb, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromCLSID(REFCLSID clsid, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromDoubleVector(const DOUBLE *prgn, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromFileTime(const FILETIME *pftIn, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromFileTimeVector(const FILETIME *prgft, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromGUIDAsString(REFGUID guid, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromInt16Vector(const SHORT *prgn, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromInt32Vector(const LONG *prgn, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromInt64Vector(const LONGLONG *prgn, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromPropVariantVectorElem(REFPROPVARIANT propvarIn, ULONG iElem, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromResource(HINSTANCE hinst, UINT id, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromStrRet(STRRET *pstrret, PCUITEMID_CHILD pidl, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromStringAsVector(PCWSTR psz, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromStringVector(PCWSTR *strs, ULONG count, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromUInt16Vector(const USHORT *prgn, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromUInt32Vector(const ULONG *prgn, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantFromUInt64Vector(const ULONGLONG *prgn, ULONG cElems, PROPVARIANT *ppropvar);
PSSTDAPI InitPropVariantVectorFromPropVariant(REFPROPVARIANT propvarSingle, PROPVARIANT *ppropvarVector);

PSSTDAPI InitVariantFromBooleanArray(const BOOL *prgf, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromBuffer(const VOID *pv, UINT cb, VARIANT *pvar);
PSSTDAPI InitVariantFromDoubleArray(const DOUBLE *prgn, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromFileTime(const FILETIME *ft, VARIANT *var);
PSSTDAPI InitVariantFromFileTimeArray(const FILETIME *prgft, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromGUIDAsString(REFGUID guid, VARIANT *pvar);
PSSTDAPI InitVariantFromInt16Array(const SHORT *prgn, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromInt32Array(const LONG *prgn, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromInt64Array(const LONGLONG *prgn, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromResource(HINSTANCE hinst, UINT id, VARIANT *pvar);
PSSTDAPI InitVariantFromStrRet(STRRET *pstrret, PCUITEMID_CHILD pidl, VARIANT *pvar);
PSSTDAPI InitVariantFromStringArray(PCWSTR *prgsz, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromUInt16Array(const USHORT *prgn, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromUInt32Array(const ULONG *prgn, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromUInt64Array(const ULONGLONG *prgn, ULONG cElems, VARIANT *pvar);
PSSTDAPI InitVariantFromVariantArrayElem(REFVARIANT varIn, ULONG iElem, VARIANT *pvar);

PSSTDAPI_(ULONG) PropVariantGetElementCount(REFPROPVARIANT propvar);
PSSTDAPI PropVariantGetBooleanElem(REFPROPVARIANT propvar, ULONG iElem, BOOL *pfVal);
PSSTDAPI PropVariantGetDoubleElem(REFPROPVARIANT propvar, ULONG iElem, DOUBLE *pnVal);
PSSTDAPI PropVariantGetFileTimeElem(REFPROPVARIANT propvar, ULONG iElem, FILETIME *pftVal);
PSSTDAPI PropVariantGetInt16Elem(REFPROPVARIANT propvar, ULONG iElem, SHORT *pnVal);
PSSTDAPI PropVariantGetInt32Elem(REFPROPVARIANT propvar, ULONG iElem, LONG *pnVal);
PSSTDAPI PropVariantGetInt64Elem(REFPROPVARIANT propvar, ULONG iElem, LONGLONG *pnVal);
PSSTDAPI PropVariantGetStringElem(REFPROPVARIANT propvar, ULONG iElem, PWSTR *ppszVal);
PSSTDAPI PropVariantGetUInt16Elem(REFPROPVARIANT propvar, ULONG iElem, USHORT *pnVal);
PSSTDAPI PropVariantGetUInt32Elem(REFPROPVARIANT propvar, ULONG iElem, ULONG *pnVal);
PSSTDAPI PropVariantGetUInt64Elem(REFPROPVARIANT propvar, ULONG iElem, ULONGLONG *pnVal);

PSSTDAPI_(ULONG) VariantGetElementCount(REFVARIANT varIn);
PSSTDAPI VariantGetBooleanElem(REFVARIANT var, ULONG iElem, BOOL *pfVal);
PSSTDAPI VariantGetDoubleElem(REFVARIANT var, ULONG iElem, DOUBLE *pnVal);
PSSTDAPI VariantGetInt16Elem(REFVARIANT var, ULONG iElem, SHORT *pnVal);
PSSTDAPI VariantGetInt32Elem(REFVARIANT var, ULONG iElem, LONG *pnVal);
PSSTDAPI VariantGetInt64Elem(REFVARIANT var, ULONG iElem, LONGLONG *pnVal);
PSSTDAPI VariantGetStringElem(REFVARIANT var, ULONG iElem, PWSTR *ppszVal);
PSSTDAPI VariantGetUInt16Elem(REFVARIANT var, ULONG iElem, USHORT *pnVal);
PSSTDAPI VariantGetUInt32Elem(REFVARIANT var, ULONG iElem, ULONG *pnVal);
PSSTDAPI VariantGetUInt64Elem(REFVARIANT var, ULONG iElem, ULONGLONG *pnVal);

PSSTDAPI PropVariantToBSTR(REFPROPVARIANT propvar, BSTR *bstr);
PSSTDAPI PropVariantToBoolean(REFPROPVARIANT propvarIn, BOOL *ret);
PSSTDAPI PropVariantToBooleanVector(REFPROPVARIANT propvar, BOOL *prgf, ULONG crgf, ULONG *pcElem);
PSSTDAPI PropVariantToBooleanVectorAlloc(REFPROPVARIANT propvar, BOOL **pprgf, ULONG *pcElem);
PSSTDAPI_(BOOL) PropVariantToBooleanWithDefault(REFPROPVARIANT propvarIn, BOOL fDefault);
PSSTDAPI PropVariantToBuffer(REFPROPVARIANT propvarIn, void *ret, UINT cb);
PSSTDAPI PropVariantToDouble(REFPROPVARIANT propvarIn, double *ret);
PSSTDAPI PropVariantToDoubleVector(REFPROPVARIANT propvar, DOUBLE *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI PropVariantToDoubleVectorAlloc(REFPROPVARIANT propvar, DOUBLE **pprgn, ULONG *pcElem);
PSSTDAPI_(DOUBLE) PropVariantToDoubleWithDefault(REFPROPVARIANT propvarIn, DOUBLE dblDefault);
PSSTDAPI PropVariantToFileTime(REFPROPVARIANT propvar, PSTIME_FLAGS flags, FILETIME *out);
PSSTDAPI PropVariantToFileTimeVector(REFPROPVARIANT propvar, FILETIME *prgft, ULONG crgft, ULONG *pcElem);
PSSTDAPI PropVariantToFileTimeVectorAlloc(REFPROPVARIANT propvar, FILETIME **pprgft, ULONG *pcElem);
PSSTDAPI PropVariantToGUID(REFPROPVARIANT ppropvar, GUID *guid);
PSSTDAPI PropVariantToInt16(REFPROPVARIANT propvarIn, SHORT *ret);
PSSTDAPI PropVariantToInt16Vector(REFPROPVARIANT propvar, SHORT *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI PropVariantToInt16VectorAlloc(REFPROPVARIANT propvar, SHORT **pprgn, ULONG *pcElem);
PSSTDAPI_(SHORT) PropVariantToInt16WithDefault(REFPROPVARIANT propvarIn, SHORT iDefault);
PSSTDAPI PropVariantToInt32(REFPROPVARIANT propvarIn, LONG *ret);
PSSTDAPI PropVariantToInt32Vector(REFPROPVARIANT propvar, LONG *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI PropVariantToInt32VectorAlloc(REFPROPVARIANT propvar, LONG **pprgn, ULONG *pcElem);
PSSTDAPI_(LONG) PropVariantToInt32WithDefault(REFPROPVARIANT propvarIn, LONG lDefault);
PSSTDAPI PropVariantToInt64(REFPROPVARIANT propvarIn, LONGLONG *ret);
PSSTDAPI PropVariantToInt64Vector(REFPROPVARIANT propvar, LONGLONG *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI PropVariantToInt64VectorAlloc(REFPROPVARIANT propvar, LONGLONG **pprgn, ULONG *pcElem);
PSSTDAPI_(LONGLONG) PropVariantToInt64WithDefault(REFPROPVARIANT propvarIn, LONGLONG llDefault);
PSSTDAPI PropVariantToStrRet(REFPROPVARIANT propvar, STRRET *pstrret);
PSSTDAPI PropVariantToString(REFPROPVARIANT propvarIn, PWSTR ret, UINT cch);
PSSTDAPI PropVariantToStringAlloc(REFPROPVARIANT propvarIn, WCHAR **ret);
PSSTDAPI PropVariantToStringVector(REFPROPVARIANT propvar, PWSTR *prgsz, ULONG crgsz, ULONG *pcElem);
PSSTDAPI PropVariantToStringVectorAlloc(REFPROPVARIANT propvar, PWSTR **pprgsz, ULONG *pcElem);
PSSTDAPI_(PCWSTR) PropVariantToStringWithDefault(REFPROPVARIANT propvarIn, LPCWSTR pszDefault);
PSSTDAPI PropVariantToUInt16(REFPROPVARIANT propvarIn, USHORT *ret);
PSSTDAPI PropVariantToUInt16Vector(REFPROPVARIANT propvar, USHORT *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI PropVariantToUInt16VectorAlloc(REFPROPVARIANT propvar, USHORT **pprgn, ULONG *pcElem);
PSSTDAPI_(USHORT) PropVariantToUInt16WithDefault(REFPROPVARIANT propvarIn, USHORT uiDefault);
PSSTDAPI PropVariantToUInt32(REFPROPVARIANT propvarIn, ULONG *ret);
PSSTDAPI PropVariantToUInt32Vector(REFPROPVARIANT propvar, ULONG *buffer, ULONG size, ULONG *count);
PSSTDAPI PropVariantToUInt32VectorAlloc(REFPROPVARIANT propvar, ULONG **pprgn, ULONG *pcElem);
PSSTDAPI_(ULONG) PropVariantToUInt32WithDefault(REFPROPVARIANT propvarIn, ULONG uLDefault);
PSSTDAPI PropVariantToUInt64(REFPROPVARIANT propvarIn, ULONGLONG *ret);
PSSTDAPI PropVariantToUInt64Vector(REFPROPVARIANT propvar, ULONGLONG *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI PropVariantToUInt64VectorAlloc(REFPROPVARIANT propvar, ULONGLONG **pprgn, ULONG *pcElem);
PSSTDAPI_(ULONGLONG) PropVariantToUInt64WithDefault(REFPROPVARIANT propvarIn, ULONGLONG ullDefault);
PSSTDAPI PropVariantToVariant(const PROPVARIANT *propvar, VARIANT *var);

PSSTDAPI VariantToBoolean(REFVARIANT varIn, BOOL *pfRet);
PSSTDAPI VariantToBooleanArray(REFVARIANT var, BOOL *prgf, ULONG crgf, ULONG *pcElem);
PSSTDAPI VariantToBooleanArrayAlloc(REFVARIANT var, BOOL **pprgf, ULONG *pcElem);
PSSTDAPI_(BOOL) VariantToBooleanWithDefault(REFVARIANT varIn, BOOL fDefault);
PSSTDAPI VariantToBuffer(REFVARIANT varIn, void *pv, UINT cb);
PSSTDAPI VariantToDosDateTime(REFVARIANT varIn, WORD *pwDate, WORD *pwTime);
PSSTDAPI VariantToDouble(REFVARIANT varIn, DOUBLE *pdblRet);
PSSTDAPI VariantToDoubleArray(REFVARIANT var, DOUBLE *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI VariantToDoubleArrayAlloc(REFVARIANT var, DOUBLE **pprgn, ULONG *pcElem);
PSSTDAPI_(DOUBLE) VariantToDoubleWithDefault(REFVARIANT varIn, DOUBLE dblDefault);
PSSTDAPI VariantToFileTime(REFVARIANT varIn, PSTIME_FLAGS stfOut, FILETIME *pftOut);
PSSTDAPI VariantToGUID(REFVARIANT varIn, GUID *pguid);
PSSTDAPI VariantToInt16(REFVARIANT varIn, SHORT *piRet);
PSSTDAPI VariantToInt16Array(REFVARIANT var, SHORT *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI VariantToInt16ArrayAlloc(REFVARIANT var, SHORT **pprgn, ULONG *pcElem);
PSSTDAPI_(SHORT) VariantToInt16WithDefault(REFVARIANT varIn, SHORT iDefault);
PSSTDAPI VariantToInt32(REFVARIANT varIn, LONG *plRet);
PSSTDAPI VariantToInt32Array(REFVARIANT var, LONG *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI VariantToInt32ArrayAlloc(REFVARIANT var, LONG **pprgn, ULONG *pcElem);
PSSTDAPI_(LONG) VariantToInt32WithDefault(REFVARIANT varIn, LONG lDefault);
PSSTDAPI VariantToInt64(REFVARIANT varIn, LONGLONG *pllRet);
PSSTDAPI VariantToInt64Array(REFVARIANT var, LONGLONG *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI VariantToInt64ArrayAlloc(REFVARIANT var, LONGLONG **pprgn, ULONG *pcElem);
PSSTDAPI_(LONGLONG) VariantToInt64WithDefault(REFVARIANT varIn, LONGLONG llDefault);
PSSTDAPI VariantToPropVariant(const VARIANT *var, PROPVARIANT *propvar);
PSSTDAPI VariantToStrRet(REFVARIANT varIn, STRRET *pstrret);
PSSTDAPI VariantToString(REFVARIANT var, PWSTR ret, UINT cch);
PSSTDAPI VariantToStringAlloc(REFVARIANT varIn, PWSTR *ppszBuf);
PSSTDAPI VariantToStringArray(REFVARIANT var, PWSTR *prgsz, ULONG crgsz, ULONG *pcElem);
PSSTDAPI VariantToStringArrayAlloc(REFVARIANT var, PWSTR **pprgsz, ULONG *pcElem);
PSSTDAPI_(PCWSTR) VariantToStringWithDefault(REFVARIANT varIn, LPCWSTR pszDefault);
PSSTDAPI VariantToUInt16(REFVARIANT varIn, USHORT *puiRet);
PSSTDAPI VariantToUInt16Array(REFVARIANT var, USHORT *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI VariantToUInt16ArrayAlloc(REFVARIANT var, USHORT **pprgn, ULONG *pcElem);
PSSTDAPI_(USHORT) VariantToUInt16WithDefault(REFVARIANT varIn, USHORT uiDefault);
PSSTDAPI VariantToUInt32(REFVARIANT varIn, ULONG *pulRet);
PSSTDAPI VariantToUInt32Array(REFVARIANT var, ULONG *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI VariantToUInt32ArrayAlloc(REFVARIANT var, ULONG **pprgn, ULONG *pcElem);
PSSTDAPI_(ULONG) VariantToUInt32WithDefault(REFVARIANT varIn, ULONG ulDefault);
PSSTDAPI VariantToUInt64(REFVARIANT varIn, ULONGLONG *pullRet);
PSSTDAPI VariantToUInt64Array(REFVARIANT var, ULONGLONG *prgn, ULONG crgn, ULONG *pcElem);
PSSTDAPI VariantToUInt64ArrayAlloc(REFVARIANT var, ULONGLONG **pprgn, ULONG *pcElem);
PSSTDAPI_(ULONGLONG) VariantToUInt64WithDefault(REFVARIANT varIn, ULONGLONG ullDefault);

#ifdef __cplusplus

HRESULT InitPropVariantFromBoolean(BOOL fVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromInt16(SHORT nVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromUInt16(USHORT uiVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromInt32(LONG lVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromUInt32(ULONG ulVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromInt64(LONGLONG llVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromUInt64(ULONGLONG ullVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromDouble(DOUBLE dblVal, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromString(PCWSTR psz, PROPVARIANT *ppropvar);
HRESULT InitPropVariantFromGUIDAsBuffer(REFGUID guid, PROPVARIANT *ppropvar);
BOOL IsPropVariantVector(REFPROPVARIANT propvar);
BOOL IsPropVariantString(REFPROPVARIANT propvar);

#ifndef NO_PROPVAR_INLINES

inline HRESULT InitPropVariantFromBoolean(BOOL fVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_BOOL;
    ppropvar->boolVal = fVal ? VARIANT_TRUE : VARIANT_FALSE;
    return S_OK;
}

inline HRESULT InitPropVariantFromInt16(SHORT nVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_I2;
    ppropvar->iVal = nVal;
    return S_OK;
}

inline HRESULT InitPropVariantFromUInt16(USHORT uiVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_UI2;
    ppropvar->uiVal = uiVal;
    return S_OK;
}

inline HRESULT InitPropVariantFromInt32(LONG lVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_I4;
    ppropvar->lVal = lVal;
    return S_OK;
}

inline HRESULT InitPropVariantFromUInt32(ULONG ulVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_UI4;
    ppropvar->ulVal = ulVal;
    return S_OK;
}

inline HRESULT InitPropVariantFromInt64(LONGLONG llVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_I8;
    ppropvar->hVal.QuadPart = llVal;
    return S_OK;
}

inline HRESULT InitPropVariantFromUInt64(ULONGLONG ullVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_UI8;
    ppropvar->uhVal.QuadPart = ullVal;
    return S_OK;
}

inline HRESULT InitPropVariantFromDouble(DOUBLE dblVal, PROPVARIANT *ppropvar)
{
    ppropvar->vt = VT_R8;
    ppropvar->dblVal = dblVal;
    return S_OK;
}

inline HRESULT InitPropVariantFromString(PCWSTR psz, PROPVARIANT *ppropvar)
{
    HRESULT hres;

    hres = SHStrDupW(psz, &ppropvar->pwszVal);
    if(SUCCEEDED(hres))
        ppropvar->vt = VT_LPWSTR;
    else
        PropVariantInit(ppropvar);

    return hres;
}

inline HRESULT InitPropVariantFromGUIDAsBuffer(REFGUID guid, PROPVARIANT *ppropvar)
{
#ifdef __cplusplus
    return InitPropVariantFromBuffer(&guid, sizeof(GUID), ppropvar);
#else
    return InitPropVariantFromBuffer(guid, sizeof(GUID), ppropvar);
#endif
}

inline BOOL IsPropVariantVector(REFPROPVARIANT propvar)
{
    return (propvar.vt & (VT_ARRAY | VT_VECTOR));
}

inline BOOL IsPropVariantString(REFPROPVARIANT propvar)
{
    return (PropVariantToStringWithDefault(propvar, NULL) != NULL);
}

#endif /* NO_PROPVAR_INLINES */
#endif /* __cplusplus */

PSSTDAPI StgSerializePropVariant(const PROPVARIANT *ppropvar, SERIALIZEDPROPERTYVALUE **ppprop, ULONG *pcb);
PSSTDAPI StgDeserializePropVariant(const SERIALIZEDPROPERTYVALUE *pprop, ULONG cbmax, PROPVARIANT *ppropvar);

#ifdef __cplusplus
}
#endif

#endif /* __WINE_PROPVARUTIL_H */
