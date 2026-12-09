/* WinRT Windows.Globalization Identifiers & CurrencyAmount implementation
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

WINE_DEFAULT_DEBUG_CHANNEL(locale);

static HRESULT ret_const_hstr( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString( str, wcslen( str ), out );
}

/*
 * CalendarIdentifiers
 */

struct calendar_ids_statics
{
    IActivationFactory IActivationFactory_iface;
    ICalendarIdentifiersStatics ICalendarIdentifiersStatics_iface;
    ICalendarIdentifiersStatics2 ICalendarIdentifiersStatics2_iface;
    ICalendarIdentifiersStatics3 ICalendarIdentifiersStatics3_iface;
    LONG ref;
};

static inline struct calendar_ids_statics *calids_from_AF( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct calendar_ids_statics, IActivationFactory_iface );
}

static HRESULT WINAPI calids_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct calendar_ids_statics *impl = calids_from_AF( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICalendarIdentifiersStatics ))
    { *out = &impl->ICalendarIdentifiersStatics_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICalendarIdentifiersStatics2 ))
    { *out = &impl->ICalendarIdentifiersStatics2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICalendarIdentifiersStatics3 ))
    { *out = &impl->ICalendarIdentifiersStatics3_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI calids_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &calids_from_AF( i )->ref ); }
static ULONG WINAPI calids_Release( IActivationFactory *i ) { return InterlockedDecrement( &calids_from_AF( i )->ref ); }
static HRESULT WINAPI calids_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_ICalendarIdentifiersStatics, IID_ICalendarIdentifiersStatics2, IID_ICalendarIdentifiersStatics3 };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI calids_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI calids_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI calids_Activate( IActivationFactory *i, IInspectable **o ) { if (o) *o = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl calids_af_vtbl =
{
    calids_QI, calids_AddRef, calids_Release, calids_GetIids, calids_GetRCN, calids_GetTL, calids_Activate,
};

#define DEFINE_CAL_GETTER(iface_t, pfx, prop, lit) \
    static HRESULT WINAPI pfx##_get_##prop( iface_t *i, HSTRING *v ) { return ret_const_hstr( lit, v ); }

DEFINE_IINSPECTABLE( calids1, ICalendarIdentifiersStatics, struct calendar_ids_statics, IActivationFactory_iface )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Gregorian, L"GregorianCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Hebrew, L"HebrewCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Hijri, L"HijriCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Japanese, L"JapaneseCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Julian, L"JulianCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Korean, L"KoreanCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Taiwan, L"TaiwanCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, Thai, L"ThaiCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics, calids1, UmAlQura, L"UmAlQuraCalendar" )

static const ICalendarIdentifiersStaticsVtbl calids1_vtbl =
{
    calids1_QueryInterface, calids1_AddRef, calids1_Release,
    calids1_GetIids, calids1_GetRuntimeClassName, calids1_GetTrustLevel,
    calids1_get_Gregorian, calids1_get_Hebrew, calids1_get_Hijri,
    calids1_get_Japanese, calids1_get_Julian, calids1_get_Korean,
    calids1_get_Taiwan, calids1_get_Thai, calids1_get_UmAlQura,
};

DEFINE_IINSPECTABLE( calids2, ICalendarIdentifiersStatics2, struct calendar_ids_statics, IActivationFactory_iface )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics2, calids2, Persian, L"PersianCalendar" )
static const ICalendarIdentifiersStatics2Vtbl calids2_vtbl =
{
    calids2_QueryInterface, calids2_AddRef, calids2_Release,
    calids2_GetIids, calids2_GetRuntimeClassName, calids2_GetTrustLevel,
    calids2_get_Persian,
};

DEFINE_IINSPECTABLE( calids3, ICalendarIdentifiersStatics3, struct calendar_ids_statics, IActivationFactory_iface )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics3, calids3, ChineseLunar, L"ChineseLunarCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics3, calids3, JapaneseLunar, L"JapaneseLunarCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics3, calids3, KoreanLunar, L"KoreanLunarCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics3, calids3, TaiwanLunar, L"TaiwanLunarCalendar" )
DEFINE_CAL_GETTER( ICalendarIdentifiersStatics3, calids3, VietnameseLunar, L"VietnameseLunarCalendar" )
static const ICalendarIdentifiersStatics3Vtbl calids3_vtbl =
{
    calids3_QueryInterface, calids3_AddRef, calids3_Release,
    calids3_GetIids, calids3_GetRuntimeClassName, calids3_GetTrustLevel,
    calids3_get_ChineseLunar, calids3_get_JapaneseLunar, calids3_get_KoreanLunar,
    calids3_get_TaiwanLunar, calids3_get_VietnameseLunar,
};

static struct calendar_ids_statics calids_obj =
{
    { &calids_af_vtbl }, { &calids1_vtbl }, { &calids2_vtbl }, { &calids3_vtbl }, 1,
};
IActivationFactory *calendar_identifiers_factory = &calids_obj.IActivationFactory_iface;

/*
 * ClockIdentifiers
 */

struct clock_ids_statics
{
    IActivationFactory IActivationFactory_iface;
    IClockIdentifiersStatics IClockIdentifiersStatics_iface;
    LONG ref;
};

static inline struct clock_ids_statics *clkids_from_AF( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct clock_ids_statics, IActivationFactory_iface );
}

static HRESULT WINAPI clkids_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct clock_ids_statics *impl = clkids_from_AF( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IClockIdentifiersStatics ))
    { *out = &impl->IClockIdentifiersStatics_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI clkids_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &clkids_from_AF( i )->ref ); }
static ULONG WINAPI clkids_Release( IActivationFactory *i ) { return InterlockedDecrement( &clkids_from_AF( i )->ref ); }
static HRESULT WINAPI clkids_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_IClockIdentifiersStatics };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI clkids_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI clkids_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI clkids_Activate( IActivationFactory *i, IInspectable **o ) { if (o) *o = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl clkids_af_vtbl =
{
    clkids_QI, clkids_AddRef, clkids_Release, clkids_GetIids, clkids_GetRCN, clkids_GetTL, clkids_Activate,
};

DEFINE_IINSPECTABLE( clkids1, IClockIdentifiersStatics, struct clock_ids_statics, IActivationFactory_iface )
static HRESULT WINAPI clkids1_get_TwelveHour( IClockIdentifiersStatics *i, HSTRING *v ) { return ret_const_hstr( L"12HourClock", v ); }
static HRESULT WINAPI clkids1_get_TwentyFourHour( IClockIdentifiersStatics *i, HSTRING *v ) { return ret_const_hstr( L"24HourClock", v ); }

static const IClockIdentifiersStaticsVtbl clkids1_vtbl =
{
    clkids1_QueryInterface, clkids1_AddRef, clkids1_Release,
    clkids1_GetIids, clkids1_GetRuntimeClassName, clkids1_GetTrustLevel,
    clkids1_get_TwelveHour, clkids1_get_TwentyFourHour,
};

static struct clock_ids_statics clkids_obj =
{
    { &clkids_af_vtbl }, { &clkids1_vtbl }, 1,
};
IActivationFactory *clock_identifiers_factory = &clkids_obj.IActivationFactory_iface;

/*
 * CurrencyIdentifiers (157 + 1 + 4 ISO 4217 codes)
 */

struct currency_ids_statics
{
    IActivationFactory IActivationFactory_iface;
    ICurrencyIdentifiersStatics ICurrencyIdentifiersStatics_iface;
    ICurrencyIdentifiersStatics2 ICurrencyIdentifiersStatics2_iface;
    ICurrencyIdentifiersStatics3 ICurrencyIdentifiersStatics3_iface;
    LONG ref;
};

static inline struct currency_ids_statics *currids_from_AF( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct currency_ids_statics, IActivationFactory_iface );
}

static HRESULT WINAPI currids_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct currency_ids_statics *impl = currids_from_AF( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICurrencyIdentifiersStatics ))
    { *out = &impl->ICurrencyIdentifiersStatics_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICurrencyIdentifiersStatics2 ))
    { *out = &impl->ICurrencyIdentifiersStatics2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICurrencyIdentifiersStatics3 ))
    { *out = &impl->ICurrencyIdentifiersStatics3_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI currids_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &currids_from_AF( i )->ref ); }
static ULONG WINAPI currids_Release( IActivationFactory *i ) { return InterlockedDecrement( &currids_from_AF( i )->ref ); }
static HRESULT WINAPI currids_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_ICurrencyIdentifiersStatics, IID_ICurrencyIdentifiersStatics2, IID_ICurrencyIdentifiersStatics3 };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI currids_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI currids_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI currids_Activate( IActivationFactory *i, IInspectable **o ) { if (o) *o = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl currids_af_vtbl =
{
    currids_QI, currids_AddRef, currids_Release, currids_GetIids, currids_GetRCN, currids_GetTL, currids_Activate,
};

#define CURR_LIST1(X) \
    X(AED) X(AFN) X(ALL) X(AMD) X(ANG) X(AOA) X(ARS) X(AUD) X(AWG) X(AZN) \
    X(BAM) X(BBD) X(BDT) X(BGN) X(BHD) X(BIF) X(BMD) X(BND) X(BOB) X(BRL) \
    X(BSD) X(BTN) X(BWP) X(BYR) X(BZD) X(CAD) X(CDF) X(CHF) X(CLP) X(CNY) \
    X(COP) X(CRC) X(CUP) X(CVE) X(CZK) X(DJF) X(DKK) X(DOP) X(DZD) X(EGP) \
    X(ERN) X(ETB) X(EUR) X(FJD) X(FKP) X(GBP) X(GEL) X(GHS) X(GIP) X(GMD) \
    X(GNF) X(GTQ) X(GYD) X(HKD) X(HNL) X(HRK) X(HTG) X(HUF) X(IDR) X(ILS) \
    X(INR) X(IQD) X(IRR) X(ISK) X(JMD) X(JOD) X(JPY) X(KES) X(KGS) X(KHR) \
    X(KMF) X(KPW) X(KRW) X(KWD) X(KYD) X(KZT) X(LAK) X(LBP) X(LKR) X(LRD) \
    X(LSL) X(LTL) X(LVL) X(LYD) X(MAD) X(MDL) X(MGA) X(MKD) X(MMK) X(MNT) \
    X(MOP) X(MRO) X(MUR) X(MVR) X(MWK) X(MXN) X(MYR) X(MZN) X(NAD) X(NGN) \
    X(NIO) X(NOK) X(NPR) X(NZD) X(OMR) X(PAB) X(PEN) X(PGK) X(PHP) X(PKR) \
    X(PLN) X(PYG) X(QAR) X(RON) X(RSD) X(RUB) X(RWF) X(SAR) X(SBD) X(SCR) \
    X(SDG) X(SEK) X(SGD) X(SHP) X(SLL) X(SOS) X(SRD) X(STD) X(SYP) X(SZL) \
    X(THB) X(TJS) X(TMT) X(TND) X(TOP) X(TRY) X(TTD) X(TWD) X(TZS) X(UAH) \
    X(UGX) X(USD) X(UYU) X(UZS) X(VEF) X(VND) X(VUV) X(WST) X(XAF) X(XCD) \
    X(XOF) X(XPF) X(XXX) X(YER) X(ZAR) X(ZMW) X(ZWL)

DEFINE_IINSPECTABLE( currids1, ICurrencyIdentifiersStatics, struct currency_ids_statics, IActivationFactory_iface )
#define DEFINE_CURR1_FN(c) static HRESULT WINAPI currids1_get_##c( ICurrencyIdentifiersStatics *i, HSTRING *v ) { return ret_const_hstr( L## #c, v ); }
CURR_LIST1(DEFINE_CURR1_FN)

#define REF_CURR1_FN(c) currids1_get_##c,
static const ICurrencyIdentifiersStaticsVtbl currids1_vtbl =
{
    currids1_QueryInterface, currids1_AddRef, currids1_Release,
    currids1_GetIids, currids1_GetRuntimeClassName, currids1_GetTrustLevel,
    CURR_LIST1(REF_CURR1_FN)
};

DEFINE_IINSPECTABLE( currids2, ICurrencyIdentifiersStatics2, struct currency_ids_statics, IActivationFactory_iface )
static HRESULT WINAPI currids2_get_BYN( ICurrencyIdentifiersStatics2 *i, HSTRING *v ) { return ret_const_hstr( L"BYN", v ); }
static const ICurrencyIdentifiersStatics2Vtbl currids2_vtbl =
{
    currids2_QueryInterface, currids2_AddRef, currids2_Release,
    currids2_GetIids, currids2_GetRuntimeClassName, currids2_GetTrustLevel,
    currids2_get_BYN,
};

DEFINE_IINSPECTABLE( currids3, ICurrencyIdentifiersStatics3, struct currency_ids_statics, IActivationFactory_iface )
static HRESULT WINAPI currids3_get_MRU( ICurrencyIdentifiersStatics3 *i, HSTRING *v ) { return ret_const_hstr( L"MRU", v ); }
static HRESULT WINAPI currids3_get_SSP( ICurrencyIdentifiersStatics3 *i, HSTRING *v ) { return ret_const_hstr( L"SSP", v ); }
static HRESULT WINAPI currids3_get_STN( ICurrencyIdentifiersStatics3 *i, HSTRING *v ) { return ret_const_hstr( L"STN", v ); }
static HRESULT WINAPI currids3_get_VES( ICurrencyIdentifiersStatics3 *i, HSTRING *v ) { return ret_const_hstr( L"VES", v ); }
static const ICurrencyIdentifiersStatics3Vtbl currids3_vtbl =
{
    currids3_QueryInterface, currids3_AddRef, currids3_Release,
    currids3_GetIids, currids3_GetRuntimeClassName, currids3_GetTrustLevel,
    currids3_get_MRU, currids3_get_SSP, currids3_get_STN, currids3_get_VES,
};

static struct currency_ids_statics currids_obj =
{
    { &currids_af_vtbl }, { &currids1_vtbl }, { &currids2_vtbl }, { &currids3_vtbl }, 1,
};
IActivationFactory *currency_identifiers_factory = &currids_obj.IActivationFactory_iface;

/*
 * NumeralSystemIdentifiers
 */

struct numsys_ids_statics
{
    IActivationFactory IActivationFactory_iface;
    INumeralSystemIdentifiersStatics INumeralSystemIdentifiersStatics_iface;
    INumeralSystemIdentifiersStatics2 INumeralSystemIdentifiersStatics2_iface;
    LONG ref;
};

static inline struct numsys_ids_statics *numids_from_AF( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct numsys_ids_statics, IActivationFactory_iface );
}

static HRESULT WINAPI numids_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct numsys_ids_statics *impl = numids_from_AF( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_INumeralSystemIdentifiersStatics ))
    { *out = &impl->INumeralSystemIdentifiersStatics_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_INumeralSystemIdentifiersStatics2 ))
    { *out = &impl->INumeralSystemIdentifiersStatics2_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI numids_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &numids_from_AF( i )->ref ); }
static ULONG WINAPI numids_Release( IActivationFactory *i ) { return InterlockedDecrement( &numids_from_AF( i )->ref ); }
static HRESULT WINAPI numids_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_INumeralSystemIdentifiersStatics, IID_INumeralSystemIdentifiersStatics2 };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI numids_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI numids_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI numids_Activate( IActivationFactory *i, IInspectable **o ) { if (o) *o = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl numids_af_vtbl =
{
    numids_QI, numids_AddRef, numids_Release, numids_GetIids, numids_GetRCN, numids_GetTL, numids_Activate,
};

#define NUMSYS_LIST1(X) \
    X(Arab) X(ArabExt) X(Bali) X(Beng) X(Cham) X(Deva) X(FullWide) X(Gujr) X(Guru) \
    X(HaniDec) X(Java) X(Kali) X(Khmr) X(Knda) X(Lana) X(LanaTham) X(Laoo) X(Latn) \
    X(Lepc) X(Limb) X(Mlym) X(Mong) X(Mtei) X(Mymr) X(MymrShan) X(Nkoo) X(Olck) \
    X(Orya) X(Saur) X(Sund) X(Talu) X(TamlDec) X(Telu) X(Thai) X(Tibt) X(Vaii)

#define NUMSYS_LIST2(X) \
    X(Brah) X(Osma) X(MathBold) X(MathDbl) X(MathSans) X(MathSanb) X(MathMono) \
    X(ZmthBold) X(ZmthDbl) X(ZmthSans) X(ZmthSanb) X(ZmthMono)

DEFINE_IINSPECTABLE( numids1, INumeralSystemIdentifiersStatics, struct numsys_ids_statics, IActivationFactory_iface )
#define DEFINE_NUM1_FN(n) static HRESULT WINAPI numids1_get_##n( INumeralSystemIdentifiersStatics *i, HSTRING *v ) { return ret_const_hstr( L## #n, v ); }
NUMSYS_LIST1(DEFINE_NUM1_FN)

#define REF_NUM1_FN(n) numids1_get_##n,
static const INumeralSystemIdentifiersStaticsVtbl numids1_vtbl =
{
    numids1_QueryInterface, numids1_AddRef, numids1_Release,
    numids1_GetIids, numids1_GetRuntimeClassName, numids1_GetTrustLevel,
    NUMSYS_LIST1(REF_NUM1_FN)
};

DEFINE_IINSPECTABLE( numids2, INumeralSystemIdentifiersStatics2, struct numsys_ids_statics, IActivationFactory_iface )
#define DEFINE_NUM2_FN(n) static HRESULT WINAPI numids2_get_##n( INumeralSystemIdentifiersStatics2 *i, HSTRING *v ) { return ret_const_hstr( L## #n, v ); }
NUMSYS_LIST2(DEFINE_NUM2_FN)

#define REF_NUM2_FN(n) numids2_get_##n,
static const INumeralSystemIdentifiersStatics2Vtbl numids2_vtbl =
{
    numids2_QueryInterface, numids2_AddRef, numids2_Release,
    numids2_GetIids, numids2_GetRuntimeClassName, numids2_GetTrustLevel,
    NUMSYS_LIST2(REF_NUM2_FN)
};

static struct numsys_ids_statics numids_obj =
{
    { &numids_af_vtbl }, { &numids1_vtbl }, { &numids2_vtbl }, 1,
};
IActivationFactory *numeral_system_identifiers_factory = &numids_obj.IActivationFactory_iface;

/*
 * CurrencyAmount
 */

struct currency_amount
{
    ICurrencyAmount ICurrencyAmount_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING amount;
    HSTRING currency;
};

static inline struct currency_amount *impl_from_ICurrencyAmount( ICurrencyAmount *i )
{
    return CONTAINING_RECORD( i, struct currency_amount, ICurrencyAmount_iface );
}

static HRESULT WINAPI curramt_QI( ICurrencyAmount *iface, REFIID iid, void **out )
{
    struct currency_amount *impl = impl_from_ICurrencyAmount( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ICurrencyAmount ))
    { *out = iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI curramt_AddRef( ICurrencyAmount *i ) { return InterlockedIncrement( &impl_from_ICurrencyAmount( i )->ref ); }
static ULONG WINAPI curramt_Release( ICurrencyAmount *i )
{
    struct currency_amount *impl = impl_from_ICurrencyAmount( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->amount );
        WindowsDeleteString( impl->currency );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI curramt_GetIids( ICurrencyAmount *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_ICurrencyAmount };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI curramt_GetRCN( ICurrencyAmount *i, HSTRING *n )
{
    return ret_const_hstr( L"Windows.Globalization.CurrencyAmount", n );
}

static HRESULT WINAPI curramt_GetTL( ICurrencyAmount *i, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI curramt_get_Amount( ICurrencyAmount *i, HSTRING *v )
{
    if (!v) return E_INVALIDARG;
    return WindowsDuplicateString( impl_from_ICurrencyAmount( i )->amount, v );
}

static HRESULT WINAPI curramt_get_Currency( ICurrencyAmount *i, HSTRING *v )
{
    if (!v) return E_INVALIDARG;
    return WindowsDuplicateString( impl_from_ICurrencyAmount( i )->currency, v );
}

static const ICurrencyAmountVtbl curramt_vtbl =
{
    curramt_QI, curramt_AddRef, curramt_Release,
    curramt_GetIids, curramt_GetRCN, curramt_GetTL,
    curramt_get_Amount, curramt_get_Currency,
};

struct currency_amount_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICurrencyAmountFactory ICurrencyAmountFactory_iface;
    LONG ref;
};

static inline struct currency_amount_factory_impl *curramtf_from_AF( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct currency_amount_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI curramtf_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct currency_amount_factory_impl *impl = curramtf_from_AF( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_ICurrencyAmountFactory ))
    { *out = &impl->ICurrencyAmountFactory_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI curramtf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &curramtf_from_AF( i )->ref ); }
static ULONG WINAPI curramtf_Release( IActivationFactory *i ) { return InterlockedDecrement( &curramtf_from_AF( i )->ref ); }
static HRESULT WINAPI curramtf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_ICurrencyAmountFactory };
    return glob_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI curramtf_GetRCN( IActivationFactory *i, HSTRING *n ) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI curramtf_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI curramtf_Activate( IActivationFactory *i, IInspectable **o ) { if (o) *o = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl curramtf_af_vtbl =
{
    curramtf_QI, curramtf_AddRef, curramtf_Release, curramtf_GetIids, curramtf_GetRCN, curramtf_GetTL, curramtf_Activate,
};

DEFINE_IINSPECTABLE( curramt_fac, ICurrencyAmountFactory, struct currency_amount_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI curramt_fac_Create( ICurrencyAmountFactory *iface, HSTRING amount, HSTRING currency,
                                          ICurrencyAmount **result )
{
    struct currency_amount *obj;
    if (!result || !amount || WindowsIsStringEmpty( amount ) || !currency || WindowsIsStringEmpty( currency ))
        return E_INVALIDARG;
    *result = NULL;
    if (!(obj = calloc( 1, sizeof(*obj) ))) return E_OUTOFMEMORY;
    obj->ICurrencyAmount_iface.lpVtbl = &curramt_vtbl;
    obj->ref = 1;
    WindowsDuplicateString( amount, &obj->amount );
    WindowsDuplicateString( currency, &obj->currency );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&obj->ICurrencyAmount_iface, &obj->ftm );
    TRACE( "created CurrencyAmount %s %s\n", debugstr_hstring( amount ), debugstr_hstring( currency ) );
    *result = &obj->ICurrencyAmount_iface;
    return S_OK;
}

static const ICurrencyAmountFactoryVtbl curramt_fac_vtbl =
{
    curramt_fac_QueryInterface, curramt_fac_AddRef, curramt_fac_Release,
    curramt_fac_GetIids, curramt_fac_GetRuntimeClassName, curramt_fac_GetTrustLevel,
    curramt_fac_Create,
};

static struct currency_amount_factory_impl curramtf_obj =
{
    { &curramtf_af_vtbl }, { &curramt_fac_vtbl }, 1,
};
IActivationFactory *currency_amount_factory = &curramtf_obj.IActivationFactory_iface;
